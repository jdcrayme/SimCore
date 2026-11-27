// Membership of an actor in the combat world: identity, team, class,
// signatures, and the damage/kill skeleton. Attach to any trackable combatant
// (aircraft pawn now, missiles and ground units later); registration with
// UCombatWorldSubsystem is automatic on BeginPlay.
//
// Damage model is deliberately minimal for M0: ApplyDamage subtracts
// hitpoints, broadcasts Combat.Damage, and on depletion marks the combatant
// dead and broadcasts Combat.Kill with the credited killer. Input degradation
// (sqrt(sqrt(pctStrength)), FreeFalcon AircraftInputs.cpp:392-403) belongs to
// the brain layer, not here.

#pragma once

#include "Combatant/CombatTypes.h"
#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "CombatantComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCombatantDamaged, float, Amount, float, PctStrengthAfter);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCombatantKilled, FCombatantId, KillerId);

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class SIMCORE_API UCombatantComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatantComponent();

	//~ Identity
	UFUNCTION(BlueprintPure, Category = "Combat")
	FCombatantId GetCombatantId() const { return CombatantId; }

	/** 0 = neutral, 1 = blue, 2 = red (convention; any team count allowed). */
	UFUNCTION(BlueprintPure, Category = "Combat")
	int32 GetTeamId() const { return TeamId; }

	UFUNCTION(BlueprintCallable, Category = "Combat")
	void SetTeamId(int32 InTeamId) { TeamId = InTeamId; }

	/** Hostile = different, non-neutral teams (FreeFalcon team relations are
	 *  richer; enough for M0 scenarios). */
	UFUNCTION(BlueprintPure, Category = "Combat")
	bool IsHostileTo(const UCombatantComponent* Other) const;

	UFUNCTION(BlueprintPure, Category = "Combat")
	ECombatClass GetCombatClass() const { return CombatClass; }

	UFUNCTION(BlueprintPure, Category = "Combat")
	const FCombatSignature& GetSignature() const { return Signature; }

	//~ State
	UFUNCTION(BlueprintPure, Category = "Combat")
	bool IsAlive() const { return bAlive; }

	UFUNCTION(BlueprintPure, Category = "Combat")
	float GetPctStrength() const;

	//~ Damage
	/** Applies damage; broadcasts Combat.Damage, and Combat.Kill when
	 *  hitpoints are depleted. Damage to a dead combatant is ignored. */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void ApplyDamage(float Amount, FCombatantId InstigatorId, FName Reason = NAME_None);

	/** Revives for repeated test runs (telemetry harness convenience). */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void ResetCombatant();

	UPROPERTY(BlueprintAssignable, Category = "Combat")
	FOnCombatantDamaged OnDamaged;

	UPROPERTY(BlueprintAssignable, Category = "Combat")
	FOnCombatantKilled OnKilled;

	//~ Velocity source
	/** Override velocity (cm/s) used instead of the actor velocity. Missiles
	 *  and kinematic test targets set this. */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void SetVelocityOverride(const FVector& VelocityCmPerSec, bool bEnable = true);

	UFUNCTION(BlueprintPure, Category = "Combat")
	FVector GetCombatVelocity() const;

	//~ Registration with UCombatWorldSubsystem (public so test rigs can
	//  register components whose BeginPlay has not run yet).
	void RegisterWithWorld();
	void UnregisterFromWorld();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Team this combatant belongs to: 0 neutral, 1 blue, 2 red (convention). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	int32 TeamId = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	ECombatClass CombatClass = ECombatClass::Fighter;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	FCombatSignature Signature;

	/** FreeFalcon VehicleClassDataType.HitPoints equivalent; pctStrength
	 *  drives later input degradation and abort logic. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat", meta = (ClampMin = "1"))
	float MaxHitPoints = 100.f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float HitPoints = 100.f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bAlive = true;

	/** Id assigned at registration; reset on unregister. */
	FCombatantId CombatantId;

	FVector VelocityOverride = FVector::ZeroVector;
	uint8 bUseVelocityOverride : 1;

	friend class UCombatWorldSubsystem;
};
