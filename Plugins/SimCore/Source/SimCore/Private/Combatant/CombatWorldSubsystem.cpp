#include "Combatant/CombatWorldSubsystem.h"

#include "SimCore.h"
#include "Combatant/CombatantComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GlobalMessages/GlobalMessageSubsystem.h"
#include "Messages/CombatMessages.h"

namespace
{
	// Roadmap WS0 cadence: tracks refresh on a timer, not per query. FreeFalcon
	// recomputes geometry per brain at geomCalcRate (Dlogic.cpp:162-165); a
	// shared 10 Hz default covers M0 with margin under the runtime budget.
	TAutoConsoleVariable<float> CVarGeometryIntervalSec(
		TEXT("combat.GeometryIntervalSec"),
		0.1f,
		TEXT("Seconds between combat track recomputes (UCombatWorldSubsystem). 0 = every tick."),
		ECVF_Default);

	constexpr float SelfTest_AngleToleranceDeg = 0.5f;
	constexpr float SelfTest_RangeToleranceMeters = 0.1f;
	constexpr float SelfTest_ClosureToleranceKts = 10.f;

	void LogCase(bool bPass, const TCHAR* CaseName, const FString& Detail)
	{
		UE_LOG(LogSimCore, Display, TEXT("[%s] %s %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), CaseName, *Detail);
	}
} // namespace

UCombatWorldSubsystem* UCombatWorldSubsystem::Get(const UObject* WorldContext)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	// Editor/preview worlds have no combat world; callers must handle nullptr.
	return World ? World->GetSubsystem<UCombatWorldSubsystem>() : nullptr;
}

void UCombatWorldSubsystem::Deinitialize()
{
	Combatants.Reset();
	TracksByObserver.Empty();
	Super::Deinitialize();
}

FCombatantId UCombatWorldSubsystem::RegisterCombatant(UCombatantComponent* Combatant)
{
	if (!Combatant)
	{
		FCombatantId Invalid;
		return Invalid;
	}

	// Re-registration (e.g. BeginPlay on a repurposed component) keeps the id.
	if (Combatant->CombatantId.IsValid())
	{
		return Combatant->CombatantId;
	}

	// Prune stale entries so ids/counts stay meaningful.
	Combatants.RemoveAll([](const TWeakObjectPtr<UCombatantComponent>& Entry) { return !Entry.IsValid(); });

	FCombatantId NewId;
	NewId.Value = NextCombatantIdValue++;
	Combatant->CombatantId = NewId;
	Combatants.Add(Combatant);

	TracksByObserver.FindOrAdd(NewId);
	return NewId;
}

void UCombatWorldSubsystem::UnregisterCombatant(UCombatantComponent* Combatant)
{
	if (!Combatant || !Combatant->CombatantId.IsValid())
	{
		return;
	}

	Combatants.RemoveAll([Combatant](const TWeakObjectPtr<UCombatantComponent>& Entry) { return Entry.Get() == Combatant; });
	TracksByObserver.Remove(Combatant->CombatantId);
	Combatant->CombatantId.Reset();
}

void UCombatWorldSubsystem::GetCombatants(TArray<UCombatantComponent*>& OutCombatants) const
{
	OutCombatants.Reset();
	for (const TWeakObjectPtr<UCombatantComponent>& Entry : Combatants)
	{
		if (UCombatantComponent* Combatant = Entry.Get())
		{
			OutCombatants.Add(Combatant);
		}
	}
}

UCombatantComponent* UCombatWorldSubsystem::FindCombatant(FCombatantId Id) const
{
	if (!Id.IsValid())
	{
		return nullptr;
	}
	for (const TWeakObjectPtr<UCombatantComponent>& Entry : Combatants)
	{
		UCombatantComponent* Combatant = Entry.Get();
		if (Combatant && Combatant->CombatantId == Id)
		{
			return Combatant;
		}
	}
	return nullptr;
}

void UCombatWorldSubsystem::GetTracks(FCombatantId ObserverId, TArray<FCombatTrack>& OutTracks) const
{
	const TArray<FCombatTrack>* Tracks = TracksByObserver.Find(ObserverId);
	OutTracks = Tracks ? *Tracks : TArray<FCombatTrack>();
}

FCombatTrack UCombatWorldSubsystem::FindTrack(FCombatantId ObserverId, FCombatantId TargetId) const
{
	FCombatTrack Result;
	Result.TargetId = TargetId;

	const TArray<FCombatTrack>* Tracks = TracksByObserver.Find(ObserverId);
	if (!Tracks)
	{
		return Result;
	}
	for (const FCombatTrack& Track : *Tracks)
	{
		if (Track.TargetId == TargetId)
		{
			return Track;
		}
	}
	return Result;
}

void UCombatWorldSubsystem::RecomputeTracksNow()
{
	RecomputeTracks();
	SecondsUntilGeometryUpdate = FMath::Max(CVarGeometryIntervalSec.GetValueOnGameThread(), 0.f);
}

void UCombatWorldSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Prune stale registrations (actors destroyed without EndPlay, e.g. world teardown order).
	Combatants.RemoveAll([](const TWeakObjectPtr<UCombatantComponent>& Entry) { return !Entry.IsValid(); });

	// Recompute on the cadence timer.
	float Interval = CVarGeometryIntervalSec.GetValueOnGameThread();
	Interval = FMath::Max(Interval, 0.f);
	SecondsUntilGeometryUpdate -= DeltaTime;
	if (SecondsUntilGeometryUpdate <= 0.f)
	{
		RecomputeTracks();
		SecondsUntilGeometryUpdate = Interval;
	}
}

void UCombatWorldSubsystem::RecomputeTracks()
{
	const UWorld* World = GetWorld();
	const float WorldTimeSeconds = World ? World->GetTimeSeconds() : 0.f;

	// Dead targets drop out of every observer's list (FreeFalcon target-list
	// maintenance drops exploding/dead entities, Simobj_new.cpp:470-480).
	TArray<UCombatantComponent*> AliveTargets;
	AliveTargets.Reserve(Combatants.Num());
	for (const TWeakObjectPtr<UCombatantComponent>& Entry : Combatants)
	{
		UCombatantComponent* Combatant = Entry.Get();
		if (Combatant && Combatant->IsAlive())
		{
			AliveTargets.Add(Combatant);
		}
	}

	// Deterministic iteration: registry order can churn with registration
	// timing, tracks must not.
	AliveTargets.Sort([](const UCombatantComponent& A, const UCombatantComponent& B) {
		return A.CombatantId.Value < B.CombatantId.Value;
	});

	TrackBuildBuffer.Reset(AliveTargets.Num());
	for (const TWeakObjectPtr<UCombatantComponent>& Entry : Combatants)
	{
		UCombatantComponent* Observer = Entry.Get();
		if (!Observer || !Observer->IsAlive() || !Observer->CombatantId.IsValid())
		{
			continue;
		}

		TArray<FCombatTrack>* ObserverTracks = TracksByObserver.Find(Observer->CombatantId);
		if (!ObserverTracks)
		{
			continue;
		}

		TrackBuildBuffer.Reset(AliveTargets.Num());
		for (UCombatantComponent* Target : AliveTargets)
		{
			if (Target == Observer)
			{
				continue;
			}
			TrackBuildBuffer.Add(CombatGeometry::ComputeTrack(*Observer, *Target, WorldTimeSeconds));
		}

		// Swap (no allocation: buffers already sized).
		ObserverTracks->Reset(TrackBuildBuffer.Num());
		ObserverTracks->Append(TrackBuildBuffer);
	}
}

int32 UCombatWorldSubsystem::RunGeometrySelfTest()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogSimCore, Error, TEXT("GeometrySelfTest requires a gameplay world."));
		return 1;
	}

	int32 Failures = 0;
	const auto CheckNear = [&Failures](bool bPass, const TCHAR* CaseName, const FString& Detail) {
		LogCase(bPass, CaseName, Detail);
		if (!bPass)
		{
			++Failures;
		}
	};

	const FQuat FacingEast = FQuat::Identity; // UE yaw 0 faces +X

	// Case A: dead ahead, head-on aspect.
	{
		const FCombatTrack Track = CombatGeometry::ComputeTrack(
			FVector::ZeroVector, FacingEast, FVector::ZeroVector,
			FVector(10000, 0, 0), FQuat(FVector::UpVector, PI), FVector::ZeroVector, // target facing back at us
			FCombatantId(), 0.f);
		CheckNear(FMath::Abs(Track.RangeMeters - 100.f) <= SelfTest_RangeToleranceMeters, TEXT("HeadOn"), FString::Printf(TEXT("range=%.1fm (want 100)"), Track.RangeMeters));
		CheckNear(FMath::Abs(Track.AtaDeg) <= SelfTest_AngleToleranceDeg, TEXT("HeadOn"), FString::Printf(TEXT("ata=%.2f (want 0)"), Track.AtaDeg));
		CheckNear(FMath::Abs(FMath::FindDeltaAngleDegrees(Track.AzDeg, 0.f)) <= SelfTest_AngleToleranceDeg, TEXT("HeadOn"), FString::Printf(TEXT("az=%.2f (want 0)"), Track.AzDeg));
		CheckNear(FMath::Abs(Track.AtaFromDeg) <= SelfTest_AngleToleranceDeg, TEXT("HeadOn"), FString::Printf(TEXT("ataFrom=%.2f (want 0)"), Track.AtaFromDeg));
		CheckNear(FMath::Abs(FMath::FindDeltaAngleDegrees(Track.AspectDeg, 180.f)) <= SelfTest_AngleToleranceDeg, TEXT("HeadOn"), FString::Printf(TEXT("aspect=%.2f (want 180)"), Track.AspectDeg));
	}

	// Case B: target 90 degrees right, same heading -> Az 90, Ata 90, Droll 90.
	{
		const FCombatTrack Track = CombatGeometry::ComputeTrack(
			FVector::ZeroVector, FacingEast, FVector::ZeroVector,
			FVector(0, 10000, 0), FacingEast, FVector::ZeroVector,
			FCombatantId(), 0.f);
		CheckNear(FMath::Abs(FMath::FindDeltaAngleDegrees(Track.AzDeg, 90.f)) <= SelfTest_AngleToleranceDeg, TEXT("RightWing"), FString::Printf(TEXT("az=%.2f (want 90)"), Track.AzDeg));
		CheckNear(FMath::Abs(FMath::FindDeltaAngleDegrees(Track.AtaDeg, 90.f)) <= SelfTest_AngleToleranceDeg, TEXT("RightWing"), FString::Printf(TEXT("ata=%.2f (want 90)"), Track.AtaDeg));
		CheckNear(FMath::Abs(FMath::FindDeltaAngleDegrees(Track.DrollDeg, 90.f)) <= SelfTest_AngleToleranceDeg, TEXT("RightWing"), FString::Printf(TEXT("droll=%.2f (want 90)"), Track.DrollDeg));
	}

	// Case C: closure. Observer 50 m/s +X, target 30 m/s +X, 100 m separation
	// -> closing 20 m/s = 38.9 kts.
	{
		const FCombatTrack Track = CombatGeometry::ComputeTrack(
			FVector::ZeroVector, FacingEast, FVector(5000, 0, 0),
			FVector(10000, 0, 0), FacingEast, FVector(3000, 0, 0),
			FCombatantId(), 0.f);
		CheckNear(FMath::Abs(Track.ClosingSpeedKts - 20.f * 1.94384f) <= SelfTest_ClosureToleranceKts, TEXT("Closure"), FString::Printf(TEXT("closure=%.1fkts (want 38.9)"), Track.ClosingSpeedKts));
	}

	// Case D: opening range. Target flees faster than the observer chases -> negative closure.
	{
		const FCombatTrack Track = CombatGeometry::ComputeTrack(
			FVector::ZeroVector, FacingEast, FVector(6000, 0, 0),
			FVector(10000, 0, 0), FacingEast, FVector(12000, 0, 0),
			FCombatantId(), 0.f);
		CheckNear(Track.ClosingSpeedKts < -1.f, TEXT("Opening"), FString::Printf(TEXT("closure=%.1fkts (want negative)"), Track.ClosingSpeedKts));
	}

	// Case E: tail-on chase. Target straight ahead, same heading -> aspect 0.
	{
		const FCombatTrack Track = CombatGeometry::ComputeTrack(
			FVector::ZeroVector, FacingEast, FVector::ZeroVector,
			FVector(10000, 0, 0), FacingEast, FVector::ZeroVector,
			FCombatantId(), 0.f);
		CheckNear(FMath::Abs(FMath::FindDeltaAngleDegrees(Track.AspectDeg, 0.f)) <= SelfTest_AngleToleranceDeg, TEXT("TailOn"), FString::Printf(TEXT("aspect=%.2f (want 0)"), Track.AspectDeg));
		CheckNear(FMath::Abs(FMath::FindDeltaAngleDegrees(Track.AtaFromDeg, 180.f)) <= SelfTest_AngleToleranceDeg, TEXT("TailOn"), FString::Printf(TEXT("ataFrom=%.2f (want 180)"), Track.AtaFromDeg));
	}

	// Case F: target directly above. Wings level -> the target is on the lift
	// vector (Droll 0); banked 45 deg right -> the target is 45 deg off the
	// lift vector (Droll 45), which is exactly the roll AutoTrack rolls back.
	{
		const FCombatTrack Level = CombatGeometry::ComputeTrack(
			FVector::ZeroVector, FacingEast, FVector::ZeroVector,
			FVector(0, 0, 5000), FacingEast, FVector::ZeroVector,
			FCombatantId(), 0.f);
		CheckNear(FMath::Abs(FMath::FindDeltaAngleDegrees(Level.ElDeg, 90.f)) <= SelfTest_AngleToleranceDeg, TEXT("Overhead"), FString::Printf(TEXT("el=%.2f (want 90)"), Level.ElDeg));
		CheckNear(FMath::Abs(FMath::FindDeltaAngleDegrees(Level.DrollDeg, 0.f)) <= SelfTest_AngleToleranceDeg, TEXT("Overhead"), FString::Printf(TEXT("droll (level)=%.2f (want 0)"), Level.DrollDeg));

		const FQuat BankedRight = FacingEast * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(45.f));
		const FCombatTrack Banked = CombatGeometry::ComputeTrack(
			FVector::ZeroVector, BankedRight, FVector::ZeroVector,
			FVector(0, 0, 5000), FacingEast, FVector::ZeroVector,
			FCombatantId(), 0.f);
		CheckNear(FMath::Abs(FMath::FindDeltaAngleDegrees(Banked.DrollDeg, 45.f)) <= SelfTest_AngleToleranceDeg, TEXT("Overhead"), FString::Printf(TEXT("droll (banked 45)=%.2f (want 45)"), Banked.DrollDeg));
	}

	// Case G: damage -> Combat.Damage + Combat.Kill with kill attribution.
	{
		bool bSawDamage = false;
		bool bSawKill = false;
		FCombatantId KillerIdInMessage;

		const bool bRouterAvailable = UGlobalMessageSubsystem::HasInstance(World);

		// Dummy combatants: transient actor with combatant components, registered
		// explicitly (BeginPlay has not run for freshly spawned actors here).
		AActor* DummyActor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		UCombatantComponent* Victim = nullptr;
		UCombatantComponent* Shooter = nullptr;
		if (DummyActor)
		{
			Victim = NewObject<UCombatantComponent>(DummyActor);
			Victim->RegisterComponentWithWorld(World);
			Victim->RegisterWithWorld();
			Shooter = NewObject<UCombatantComponent>(DummyActor);
			Shooter->RegisterComponentWithWorld(World);
			Shooter->RegisterWithWorld();
			Shooter->SetTeamId(2);
		}

		if (Victim && Shooter)
		{
			if (bRouterAvailable)
			{
				UGlobalMessageSubsystem& Router = UGlobalMessageSubsystem::Get(World);
				FMessageListenerHandle DamageHandle = Router.RegisterListener<FCombatDamageMessage>(
					CombatTags::Damage, [&bSawDamage](FGameplayTag, const FCombatDamageMessage&) { bSawDamage = true; });
				FMessageListenerHandle KillHandle = Router.RegisterListener<FCombatKillMessage>(
					CombatTags::Kill, [&bSawKill, &KillerIdInMessage](FGameplayTag, const FCombatKillMessage& Message) {
						bSawKill = true;
						KillerIdInMessage = Message.KillerId;
					});

				Victim->ApplyDamage(100.f, Shooter->GetCombatantId(), TEXT("SelfTest"));

				DamageHandle.Unregister();
				KillHandle.Unregister();
			}
			else
			{
				Victim->ApplyDamage(100.f, Shooter->GetCombatantId(), TEXT("SelfTest"));
			}

			CheckNear(!Victim->IsAlive(), TEXT("DamageKill"), TEXT("victim alive after lethal damage"));
			CheckNear(FMath::IsNearlyEqual(Victim->GetPctStrength(), 0.f), TEXT("DamageKill"), FString::Printf(TEXT("pctStrength=%.2f (want 0)"), Victim->GetPctStrength()));

			if (bRouterAvailable)
			{
				CheckNear(bSawDamage, TEXT("DamageKill"), TEXT("Combat.Damage message received"));
				CheckNear(bSawKill, TEXT("DamageKill"), TEXT("Combat.Kill message received"));
				CheckNear(KillerIdInMessage == Shooter->GetCombatantId(), TEXT("DamageKill"), TEXT("kill attributed to shooter"));
			}
			else
			{
				UE_LOG(LogSimCore, Display, TEXT("[SKIP] DamageKill message check (no GlobalMessageSubsystem in this world)"));
			}
		}
		else
		{
			CheckNear(false, TEXT("DamageKill"), TEXT("could not spawn test combatants"));
		}

		if (DummyActor)
		{
			World->DestroyActor(DummyActor);
		}
	}

	// Case H: GlobalMessageSubsystem semantics - exact vs partial match up the
	// tag tree, wrong-type listeners skipped, unregister mid-dispatch. Runs for
	// real in the -game suite; editor worlds (no GameInstance) fail soft to a
	// SKIP like Case G.
	{
		if (UGlobalMessageSubsystem::HasInstance(World))
		{
			UGlobalMessageSubsystem& Router = UGlobalMessageSubsystem::Get(World);

			int32 PingExactCount = 0;    // Combat.Radar.Ping, ExactMatch
			int32 RadarPartialCount = 0; // Combat.Radar, PartialMatch
			int32 WrongTypeCount = 0;    // Combat.Radar.Ping but expects FCombatKillMessage

			FMessageListenerHandle PingExact = Router.RegisterListener<FCombatRadarPingMessage>(
				CombatTags::RadarPing, [&PingExactCount](FGameplayTag, const FCombatRadarPingMessage&) { ++PingExactCount; });
			FMessageListenerHandle RadarPartial = Router.RegisterListener<FCombatRadarPingMessage>(
				CombatTags::RadarPing, [&RadarPartialCount](FGameplayTag, const FCombatRadarPingMessage&) { ++RadarPartialCount; }, EMessageMatch::PartialMatch);
			FMessageListenerHandle WrongType = Router.RegisterListener<FCombatKillMessage>(
				CombatTags::RadarPing, [&WrongTypeCount](FGameplayTag, const FCombatKillMessage&) { ++WrongTypeCount; });

			// Child broadcast: exact fires, the parent-domain partial listener
			// catches it, the wrong-type listener is skipped (mismatch logged).
			FCombatRadarPingMessage PingMessage;
			Router.BroadcastMessage(CombatTags::RadarPing, PingMessage);
			CheckNear(PingExactCount == 1, TEXT("MessageMatch"), TEXT("ping exact fired once"));
			CheckNear(RadarPartialCount == 1, TEXT("MessageMatch"), TEXT("radar partial caught child"));
			CheckNear(WrongTypeCount == 0, TEXT("MessageMatch"), TEXT("wrong type skipped"));

			// Unregister mid-dispatch: A removes B while dispatching; B still
			// hears the in-flight broadcast (dispatch walks a copy), then goes
			// quiet on the next one.
			int32 ACount = 0;
			int32 BCount = 0;
			FMessageListenerHandle HandleB;
			FMessageListenerHandle HandleA = Router.RegisterListener<FCombatRadarPingMessage>(
				CombatTags::RadarPing, [&ACount, &HandleB](FGameplayTag, const FCombatRadarPingMessage&) {
					++ACount;
					HandleB.Unregister();
				});
			HandleB = Router.RegisterListener<FCombatRadarPingMessage>(
				CombatTags::RadarPing, [&BCount](FGameplayTag, const FCombatRadarPingMessage&) { ++BCount; });

			Router.BroadcastMessage(CombatTags::RadarPing, PingMessage);
			Router.BroadcastMessage(CombatTags::RadarPing, PingMessage);
			CheckNear(ACount == 2, TEXT("MessageMatch"), TEXT("A fired on both broadcasts"));
			CheckNear(BCount == 1, TEXT("MessageMatch"), TEXT("B caught copied dispatch then went quiet"));

			HandleA.Unregister();
			PingExact.Unregister();
			RadarPartial.Unregister();
			WrongType.Unregister();
		}
		else
		{
			UE_LOG(LogSimCore, Display, TEXT("[SKIP] MessageMatch checks (no GlobalMessageSubsystem in this world)"));
		}
	}

	UE_LOG(LogSimCore, Display, TEXT("GeometrySelfTest complete: %d failure(s)."), Failures);
	return Failures;
}
