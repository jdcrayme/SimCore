// Automated regression tests for SimCore (docs/COMBAT_AI_ROADMAP.md tiers 1-2).
//
// Tier 1 (pure math, no world): relative-geometry cases mirroring
// UCombatWorldSubsystem::RunGeometrySelfTest, plus the events broadcast
// fail-soft contract.
//
// Tier 2 (transient world): registry lifecycle, track service with dead-target
// exclusion, damage/kill flow via component delegates, and message delivery
// when a GameplayMessageSubsystem exists (editor-spawned game worlds have no
// GameInstance; full message coverage runs in the -game headless suite).
//
// Run headless: UnrealEditor-Cmd.exe <project> -ExecCmds="Automation RunTests
// SimFramework.Combat.Core,Quit" -nullrhi -unattended -nosplash -stdout
// (Tools/RunHeadlessTest.ps1 in this repo wraps this).

#include "Combatant/CombatTrack.h"
#include "Combatant/CombatantComponent.h"
#include "Combatant/CombatWorldSubsystem.h"
#include "SimCore.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "Messages/CombatMessages.h"
#include "Misc/AutomationTest.h"

namespace
{
	constexpr float TestAngleToleranceDeg = 0.5f;
	constexpr float TestRangeToleranceMeters = 0.1f;
	constexpr float TestClosureToleranceKts = 10.f;

	const FQuat TestFacingEast = FQuat::Identity; // UE yaw 0 faces +X
} // namespace

//~ Tier 1: relative geometry ------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatTrackHeadOn,
	"SimCore.TrackGeometry.HeadOn",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);
bool FCombatTrackHeadOn::RunTest(const FString& Parameters)
{
	const FCombatTrack Track = CombatGeometry::ComputeTrack(
		FVector::ZeroVector, TestFacingEast, FVector::ZeroVector,
		FVector(10000, 0, 0), FQuat(FVector::UpVector, PI), FVector::ZeroVector,
		FCombatantId(), 0.f);
	TestTrue(FString::Printf(TEXT("range=%.1f want 100"), Track.RangeMeters), FMath::Abs(Track.RangeMeters - 100.f) <= TestRangeToleranceMeters);
	TestTrue(FString::Printf(TEXT("ata=%.2f want 0"), Track.AtaDeg), FMath::Abs(Track.AtaDeg) <= TestAngleToleranceDeg);
	TestTrue(FString::Printf(TEXT("az=%.2f want 0"), Track.AzDeg), FMath::Abs(FMath::FindDeltaAngleDegrees(Track.AzDeg, 0.f)) <= TestAngleToleranceDeg);
	TestTrue(FString::Printf(TEXT("ataFrom=%.2f want 0"), Track.AtaFromDeg), FMath::Abs(Track.AtaFromDeg) <= TestAngleToleranceDeg);
	TestTrue(FString::Printf(TEXT("aspect=%.2f want 180"), Track.AspectDeg), FMath::Abs(FMath::FindDeltaAngleDegrees(Track.AspectDeg, 180.f)) <= TestAngleToleranceDeg);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatTrackRightWing,
	"SimCore.TrackGeometry.RightWing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);
bool FCombatTrackRightWing::RunTest(const FString& Parameters)
{
	const FCombatTrack Track = CombatGeometry::ComputeTrack(
		FVector::ZeroVector, TestFacingEast, FVector::ZeroVector,
		FVector(0, 10000, 0), TestFacingEast, FVector::ZeroVector,
		FCombatantId(), 0.f);
	TestTrue(FString::Printf(TEXT("az=%.2f want 90"), Track.AzDeg), FMath::Abs(FMath::FindDeltaAngleDegrees(Track.AzDeg, 90.f)) <= TestAngleToleranceDeg);
	TestTrue(FString::Printf(TEXT("ata=%.2f want 90"), Track.AtaDeg), FMath::Abs(FMath::FindDeltaAngleDegrees(Track.AtaDeg, 90.f)) <= TestAngleToleranceDeg);
	TestTrue(FString::Printf(TEXT("droll=%.2f want 90"), Track.DrollDeg), FMath::Abs(FMath::FindDeltaAngleDegrees(Track.DrollDeg, 90.f)) <= TestAngleToleranceDeg);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatTrackClosure,
	"SimCore.TrackGeometry.Closure",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);
bool FCombatTrackClosure::RunTest(const FString& Parameters)
{
	// Observer 50 m/s +X chasing a 30 m/s +X target, 100 m ahead: closing 20 m/s = 38.9 kts.
	const FCombatTrack Closing = CombatGeometry::ComputeTrack(
		FVector::ZeroVector, TestFacingEast, FVector(5000, 0, 0),
		FVector(10000, 0, 0), TestFacingEast, FVector(3000, 0, 0),
		FCombatantId(), 0.f);
	TestTrue(FString::Printf(TEXT("closure=%.1f want 38.9"), Closing.ClosingSpeedKts), FMath::Abs(Closing.ClosingSpeedKts - 20.f * 1.94384f) <= TestClosureToleranceKts);

	// Target flees faster than the observer chases: negative closure.
	const FCombatTrack Opening = CombatGeometry::ComputeTrack(
		FVector::ZeroVector, TestFacingEast, FVector(6000, 0, 0),
		FVector(10000, 0, 0), TestFacingEast, FVector(12000, 0, 0),
		FCombatantId(), 0.f);
	TestTrue(FString::Printf(TEXT("closure=%.1f want negative"), Opening.ClosingSpeedKts), Opening.ClosingSpeedKts < -1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatTrackTailOn,
	"SimCore.TrackGeometry.TailOn",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);
bool FCombatTrackTailOn::RunTest(const FString& Parameters)
{
	const FCombatTrack Track = CombatGeometry::ComputeTrack(
		FVector::ZeroVector, TestFacingEast, FVector::ZeroVector,
		FVector(10000, 0, 0), TestFacingEast, FVector::ZeroVector,
		FCombatantId(), 0.f);
	TestTrue(FString::Printf(TEXT("aspect=%.2f want 0"), Track.AspectDeg), FMath::Abs(FMath::FindDeltaAngleDegrees(Track.AspectDeg, 0.f)) <= TestAngleToleranceDeg);
	TestTrue(FString::Printf(TEXT("ataFrom=%.2f want 180"), Track.AtaFromDeg), FMath::Abs(FMath::FindDeltaAngleDegrees(Track.AtaFromDeg, 180.f)) <= TestAngleToleranceDeg);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatTrackOverhead,
	"SimCore.TrackGeometry.Overhead",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);
bool FCombatTrackOverhead::RunTest(const FString& Parameters)
{
	// Wings level: a target directly above sits on the lift vector (droll 0)...
	const FCombatTrack Level = CombatGeometry::ComputeTrack(
		FVector::ZeroVector, TestFacingEast, FVector::ZeroVector,
		FVector(0, 0, 5000), TestFacingEast, FVector::ZeroVector,
		FCombatantId(), 0.f);
	TestTrue(FString::Printf(TEXT("el=%.2f want 90"), Level.ElDeg), FMath::Abs(FMath::FindDeltaAngleDegrees(Level.ElDeg, 90.f)) <= TestAngleToleranceDeg);
	TestTrue(FString::Printf(TEXT("droll level=%.2f want 0"), Level.DrollDeg), FMath::Abs(FMath::FindDeltaAngleDegrees(Level.DrollDeg, 0.f)) <= TestAngleToleranceDeg);

	// ...banked 45 deg right, the same target is 45 deg off the lift vector:
	// exactly the roll AutoTrack rolls back.
	const FQuat BankedRight = TestFacingEast * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(45.f));
	const FCombatTrack Banked = CombatGeometry::ComputeTrack(
		FVector::ZeroVector, BankedRight, FVector::ZeroVector,
		FVector(0, 0, 5000), TestFacingEast, FVector::ZeroVector,
		FCombatantId(), 0.f);
	TestTrue(FString::Printf(TEXT("droll banked=%.2f want 45"), Banked.DrollDeg), FMath::Abs(FMath::FindDeltaAngleDegrees(Banked.DrollDeg, 45.f)) <= TestAngleToleranceDeg);
	return true;
}

//~ Tier 1: events fail-soft contract ----------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatEventsNoRouterNoCrash,
	"SimCore.Events.NoRouterNoCrash",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);
bool FCombatEventsNoRouterNoCrash::RunTest(const FString& Parameters)
{
	// Broadcasting without a world (or into a world without a GameInstance
	// router) must be a silent no-op - test rigs and editor worlds rely on it.
	FCombatKillMessage Message;
	CombatEvents::BroadcastKill(nullptr, Message);

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("world"), World);
	if (World && !UGameplayMessageSubsystem::HasInstance(World))
	{
		FCombatDamageMessage DamageMessage;
		CombatEvents::BroadcastDamage(World, DamageMessage);
		TestTrue(TEXT("no router delivered nothing"), !UGameplayMessageSubsystem::HasInstance(World));
	}
	if (World)
	{
		World->DestroyWorld(false);
	}
	return true;
}

//~ Tier 2: registry + tracks + damage flow ----------------------------------

#include "DevTest/SimCoreTestListener.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatRegistryAndTracks,
	"SimCore.RegistryAndTracks",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);
bool FCombatRegistryAndTracks::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("world"), World);
	if (!World)
	{
		return false;
	}

	UCombatWorldSubsystem* Subsystem = World->GetSubsystem<UCombatWorldSubsystem>();
	TestNotNull(TEXT("subsystem"), Subsystem);
	if (!Subsystem)
	{
		World->DestroyWorld(false);
		return false;
	}

	auto SpawnCombatant = [&](const FVector& Location, int32 Team) -> UCombatantComponent*
	{
		AActor* Actor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		if (!Actor)
		{
			return nullptr;
		}
		// Bare actors are rootless: their spawn transform does not survive
		// GetActorLocation. Give each a scene root at the requested location -
		// real combatants are pawns with roots, this mirrors them.
		USceneComponent* Root = NewObject<USceneComponent>(Actor);
		Actor->SetRootComponent(Root);
		Root->SetWorldLocation(Location);
		Root->RegisterComponentWithWorld(World);

		UCombatantComponent* Combatant = NewObject<UCombatantComponent>(Actor);
		Combatant->RegisterComponentWithWorld(World);
		Combatant->RegisterWithWorld(); // BeginPlay has not run for fresh spawns
		Combatant->SetTeamId(Team);
		return Combatant;
	};

	UCombatantComponent* Observer = SpawnCombatant(FVector::ZeroVector, 1);
	UCombatantComponent* Wingman = SpawnCombatant(FVector(0, 5000, 0), 1);
	UCombatantComponent* Bandit = SpawnCombatant(FVector(10000, 0, 0), 2);
	TestNotNull(TEXT("observer"), Observer);
	TestNotNull(TEXT("wingman"), Wingman);
	TestNotNull(TEXT("bandit"), Bandit);

	if (!Observer || !Wingman || !Bandit)
	{
		World->DestroyWorld(false);
		return false;
	}

	TestTrue(TEXT("ids valid"), Observer->GetCombatantId().IsValid() && Wingman->GetCombatantId().IsValid() && Bandit->GetCombatantId().IsValid());
	TestTrue(TEXT("ids distinct"), Observer->GetCombatantId() != Wingman->GetCombatantId() && Observer->GetCombatantId() != Bandit->GetCombatantId());
	TestEqual(TEXT("combatant count"), Subsystem->GetCombatantCount(), 3);

	// Spawn-location sanity: the track math consumes actor transforms.
	const FVector ObsLoc = Observer->GetOwner()->GetActorLocation();
	const FVector BanditLoc = Bandit->GetOwner()->GetActorLocation();
	TestTrue(FString::Printf(TEXT("observer loc=%s"), *ObsLoc.ToString()), ObsLoc.Equals(FVector::ZeroVector));
	TestTrue(FString::Printf(TEXT("bandit loc=%s"), *BanditLoc.ToString()), BanditLoc.Equals(FVector(10000, 0, 0)));

	// Track service: the observer sees the two others with correct geometry.
	Subsystem->RecomputeTracksNow();
	TArray<FCombatTrack> Tracks;
	Subsystem->GetTracks(Observer->GetCombatantId(), Tracks);
	TestEqual(TEXT("track count"), Tracks.Num(), 2);
	const FCombatTrack BanditTrack = Subsystem->FindTrack(Observer->GetCombatantId(), Bandit->GetCombatantId());
	TestTrue(FString::Printf(TEXT("bandit range=%.1f want 100"), BanditTrack.RangeMeters), FMath::Abs(BanditTrack.RangeMeters - 100.f) <= TestRangeToleranceMeters);
	TestTrue(FString::Printf(TEXT("bandit ata=%.2f want 0"), BanditTrack.AtaDeg), FMath::Abs(FMath::FindDeltaAngleDegrees(BanditTrack.AtaDeg, 0.f)) <= TestAngleToleranceDeg);

	// Dead targets drop out of every observer's track list.
	USimCoreTestListener* Listener = NewObject<USimCoreTestListener>();
	Listener->AddToRoot(); // no outer; keep alive for the test duration
	Bandit->OnDamaged.AddDynamic(Listener, &USimCoreTestListener::HandleDamaged);
	Bandit->OnKilled.AddDynamic(Listener, &USimCoreTestListener::HandleKilled);
	Bandit->ApplyDamage(100.f, Observer->GetCombatantId(), TEXT("Automation")); // default MaxHitPoints
	TestTrue(TEXT("damage delegate"), Listener->bDamaged);
	TestTrue(TEXT("kill delegate"), Listener->bKilled);
	TestTrue(TEXT("kill attributed"), Listener->KillerId == Observer->GetCombatantId());
	TestTrue(TEXT("dead"), !Bandit->IsAlive());

	Subsystem->RecomputeTracksNow();
	Subsystem->GetTracks(Observer->GetCombatantId(), Tracks);
	TestEqual(TEXT("dead excluded"), Tracks.Num(), 1);
	if (Tracks.Num() == 1)
	{
		TestTrue(TEXT("survivor is wingman"), Tracks[0].TargetId == Wingman->GetCombatantId());
	}

	// Unregister prunes the registry and the observer's track buffer.
	Wingman->UnregisterFromWorld();
	TestEqual(TEXT("count after unregister"), Subsystem->GetCombatantCount(), 2);
	Subsystem->RecomputeTracksNow();
	Subsystem->GetTracks(Observer->GetCombatantId(), Tracks);
	TestEqual(TEXT("tracks after unregister"), Tracks.Num(), 0);

	Listener->RemoveFromRoot();
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatDamageMessageDelivery,
	"SimCore.DamageMessageDelivery",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);
bool FCombatDamageMessageDelivery::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("world"), World);
	if (!World)
	{
		return false;
	}

	if (!UGameplayMessageSubsystem::HasInstance(World))
	{
		// Editor-spawned game worlds have no GameInstance router; the full
		// message-delivery verification runs in the -game headless suite
		// (Combat.GeometrySelfTest, Tools/RunHeadlessTest.ps1).
		AddWarning(TEXT("No GameplayMessageSubsystem in this world; message delivery covered by the -game headless suite."));
		World->DestroyWorld(false);
		return true;
	}

	AActor* Actor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
	UCombatantComponent* Victim = NewObject<UCombatantComponent>(Actor);
	Victim->RegisterComponentWithWorld(World);
	Victim->RegisterWithWorld();
	UCombatantComponent* Shooter = NewObject<UCombatantComponent>(Actor);
	Shooter->RegisterComponentWithWorld(World);
	Shooter->RegisterWithWorld();
	Shooter->SetTeamId(2);
	TestNotNull(TEXT("victim"), Victim);

	bool bSawDamage = false;
	bool bSawKill = false;
	FCombatantId KillerIdInMessage;
	UGameplayMessageSubsystem& Router = UGameplayMessageSubsystem::Get(World);
	FGameplayMessageListenerHandle DamageHandle = Router.RegisterListener<FCombatDamageMessage>(
		CombatTags::Damage, [&bSawDamage](FGameplayTag, const FCombatDamageMessage&) { bSawDamage = true; });
	FGameplayMessageListenerHandle KillHandle = Router.RegisterListener<FCombatKillMessage>(
		CombatTags::Kill, [&bSawKill, &KillerIdInMessage](FGameplayTag, const FCombatKillMessage& Message) {
			bSawKill = true;
			KillerIdInMessage = Message.KillerId;
		});

	Victim->ApplyDamage(100.f, Shooter->GetCombatantId(), TEXT("Automation"));

	DamageHandle.Unregister();
	KillHandle.Unregister();

	TestTrue(TEXT("damage message"), bSawDamage);
	TestTrue(TEXT("kill message"), bSawKill);
	TestTrue(TEXT("attribution"), KillerIdInMessage == Shooter->GetCombatantId());

	World->DestroyWorld(false);
	return true;
}
