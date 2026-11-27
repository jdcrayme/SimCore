#include "Combatant/CombatantComponent.h"

#include "Combatant/CombatWorldSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Messages/CombatMessages.h"

UCombatantComponent::UCombatantComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	bUseVelocityOverride = false;
}

void UCombatantComponent::BeginPlay()
{
	Super::BeginPlay();
	RegisterWithWorld();
}

void UCombatantComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnregisterFromWorld();
	Super::EndPlay(EndPlayReason);
}

bool UCombatantComponent::IsHostileTo(const UCombatantComponent* Other) const
{
	return Other != nullptr && TeamId != 0 && Other->TeamId != 0 && TeamId != Other->TeamId;
}

float UCombatantComponent::GetPctStrength() const
{
	return (MaxHitPoints > 0.f) ? FMath::Clamp(HitPoints / MaxHitPoints, 0.f, 1.f) : 0.f;
}

void UCombatantComponent::ApplyDamage(float Amount, FCombatantId InstigatorId, FName Reason)
{
	if (!bAlive || Amount <= 0.f)
	{
		return;
	}

	HitPoints = FMath::Clamp(HitPoints - Amount, 0.f, MaxHitPoints);

	FCombatDamageMessage DamageMessage;
	DamageMessage.TargetId = CombatantId;
	DamageMessage.InstigatorId = InstigatorId;
	DamageMessage.Amount = Amount;
	DamageMessage.PctStrengthAfter = GetPctStrength();
	DamageMessage.Reason = Reason;
	CombatEvents::BroadcastDamage(this, DamageMessage);
	OnDamaged.Broadcast(Amount, DamageMessage.PctStrengthAfter);

	if (HitPoints <= 0.f)
	{
		bAlive = false;

		FCombatKillMessage KillMessage;
		KillMessage.TargetId = CombatantId;
		KillMessage.KillerId = InstigatorId;
		KillMessage.Reason = Reason;
		CombatEvents::BroadcastKill(this, KillMessage);
		OnKilled.Broadcast(InstigatorId);
	}
}

void UCombatantComponent::ResetCombatant()
{
	HitPoints = MaxHitPoints;
	bAlive = true;
}

void UCombatantComponent::SetVelocityOverride(const FVector& VelocityCmPerSec, bool bEnable)
{
	VelocityOverride = VelocityCmPerSec;
	bUseVelocityOverride = bEnable;
}

FVector UCombatantComponent::GetCombatVelocity() const
{
	if (bUseVelocityOverride)
	{
		return VelocityOverride;
	}

	const AActor* Owner = GetOwner();
	return Owner ? Owner->GetVelocity() : FVector::ZeroVector;
}

void UCombatantComponent::RegisterWithWorld()
{
	UWorld* World = GetWorld();
	UCombatWorldSubsystem* Subsystem = World ? UCombatWorldSubsystem::Get(World) : nullptr;
	if (Subsystem)
	{
		CombatantId = Subsystem->RegisterCombatant(this);
	}
}

void UCombatantComponent::UnregisterFromWorld()
{
	UWorld* World = GetWorld();
	UCombatWorldSubsystem* Subsystem = World ? UCombatWorldSubsystem::Get(World) : nullptr;
	if (Subsystem && CombatantId.IsValid())
	{
		Subsystem->UnregisterCombatant(this);
		CombatantId.Reset();
	}
}
