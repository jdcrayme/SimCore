// Combat event stream — the FalconTrackMessage / WeaponFireMsg / DamageMsg
// equivalents (FreeFalcon FALCLIB\MsgSrc), carried on the GameplayMessageRouter
// instead of the VU2 queue. Broadcasts are same-frame: the router dispatches
// synchronously, so a Combat.Missile.Launch fired this tick is visible to
// listeners this tick — no polling.
//
// Channels follow Combat.<Domain>.<Event>; listeners register with ExactMatch
// for a single event or PartialMatch for a whole domain (e.g. all of
// Combat.Radar.*).

#pragma once

#include "Combatant/CombatTypes.h"
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/NoExportTypes.h"
#include "CombatMessages.generated.h"

/** Radar operating state carried on lock messages (FreeFalcon digiRadarMode,
 *  radar.h:14 — the RWR distinguishes lock types by it). WS1 fills in the
 *  model behind it. */
UENUM(BlueprintType)
enum class ECombatRadarMode : uint8
{
	Off UMETA(DisplayName = "Off"),
	Search UMETA(DisplayName = "Search (RWS)"),
	TrackWhileScan UMETA(DisplayName = "TWS"),
	SingleTargetTrack UMETA(DisplayName = "STT"),
};

UENUM(BlueprintType)
enum class ECombatMissileEndReason : uint8
{
	Detonated UMETA(DisplayName = "Detonated"),
	Missed UMETA(DisplayName = "Missed"),
	Intercepted UMETA(DisplayName = "Intercepted"),
	Expired UMETA(DisplayName = "Expired"),
};

//~ Message channels (native gameplay tags, defined in CombatMessages.cpp)
namespace CombatTags
{
	SIMCORE_API extern const FGameplayTag RadarPing;        // Combat.Radar.Ping
	SIMCORE_API extern const FGameplayTag RadarLock;        // Combat.Radar.Lock
	SIMCORE_API extern const FGameplayTag RadarUnlock;      // Combat.Radar.Unlock
	SIMCORE_API extern const FGameplayTag MissileLaunch;    // Combat.Missile.Launch
	SIMCORE_API extern const FGameplayTag MissileEnded;     // Combat.Missile.Ended
	SIMCORE_API extern const FGameplayTag GunFired;         // Combat.Gun.Fire
	SIMCORE_API extern const FGameplayTag Damage;           // Combat.Damage
	SIMCORE_API extern const FGameplayTag Kill;             // Combat.Kill
}

//~ Payloads

/** A radar is painting the target without locking (RWR "ping"). */
USTRUCT(BlueprintType)
struct SIMCORE_API FCombatRadarPingMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FCombatantId SpikerId;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FCombatantId TargetId;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	ECombatRadarMode RadarMode = ECombatRadarMode::Search;
};

/** A radar has locked the target — the RWR "spike" input of the digi
 *  (FalconTrackMessage Track_Lock, TrackMsg.cpp:54-155). */
USTRUCT(BlueprintType)
struct SIMCORE_API FCombatRadarLockMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FCombatantId SpikerId;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FCombatantId TargetId;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	ECombatRadarMode RadarMode = ECombatRadarMode::SingleTargetTrack;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bLocked = true; // false = lock released (Combat.Radar.Unlock carries the same struct)
};

/** A missile is in the air — the digi's SetIncomingMissile + SetThreat input
 *  (WeaponFireMsg.cpp:173-184). */
USTRUCT(BlueprintType)
struct SIMCORE_API FCombatMissileLaunchMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FCombatantId ShooterId;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FCombatantId TargetId;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FVector LaunchLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float TimeToImpactEstimateSeconds = 0.f;
};

USTRUCT(BlueprintType)
struct SIMCORE_API FCombatMissileEndMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FCombatantId ShooterId;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FCombatantId TargetId;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	ECombatMissileEndReason Reason = ECombatMissileEndReason::Missed;
};

USTRUCT(BlueprintType)
struct SIMCORE_API FCombatWeaponFireMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FCombatantId ShooterId;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FVector MuzzleLocation = FVector::ZeroVector;
};

USTRUCT(BlueprintType)
struct SIMCORE_API FCombatDamageMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FCombatantId TargetId;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FCombatantId InstigatorId;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float Amount = 0.f;

	/** Remaining strength fraction after the hit (kill attribution checks
	 *  and the digi's abort rules read this). */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float PctStrengthAfter = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FName Reason = NAME_None;
};

USTRUCT(BlueprintType)
struct SIMCORE_API FCombatKillMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FCombatantId TargetId;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FCombatantId KillerId;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FName Reason = NAME_None;
};

/** Typed broadcast helpers so call sites never touch the router templates
 *  directly (world resolved from any context object). */
namespace CombatEvents
{
	SIMCORE_API void BroadcastRadarPing(const UObject* WorldContext, const FCombatRadarPingMessage& Message);
	SIMCORE_API void BroadcastRadarLock(const UObject* WorldContext, const FCombatRadarLockMessage& Message);
	SIMCORE_API void BroadcastMissileLaunch(const UObject* WorldContext, const FCombatMissileLaunchMessage& Message);
	SIMCORE_API void BroadcastMissileEnded(const UObject* WorldContext, const FCombatMissileEndMessage& Message);
	SIMCORE_API void BroadcastGunFired(const UObject* WorldContext, const FCombatWeaponFireMessage& Message);
	SIMCORE_API void BroadcastDamage(const UObject* WorldContext, const FCombatDamageMessage& Message);
	SIMCORE_API void BroadcastKill(const UObject* WorldContext, const FCombatKillMessage& Message);
}
