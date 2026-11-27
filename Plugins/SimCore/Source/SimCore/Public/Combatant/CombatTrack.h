// Relative geometry between one observer and one target — the SimObjectLocalData
// equivalent (FreeFalcon SIM\INCLUDE\Object.h:16-120 / SIMLIB\Geometry.cpp
// CalcRelGeom). One FCombatTrack is computed per observer-per-target pair on a
// fixed cadence by UCombatWorldSubsystem; consumers (sensors, tactical brain)
// read the latest snapshot, they never recompute per query.
//
// Angle semantics follow the digi's usage:
// - AtaDeg       "antenna train angle": angle from the OBSERVER's nose to the
//                target LOS, [0, 180]. 0 = dead ahead.
// - AtaFromDeg   how hot the OBSERVER is on the TARGET's nose: angle from the
//                target's nose to the observer LOS, [0, 180]. Small = we are
//                pointing at him (hot nose).
// - AspectDeg    angle off the target's tail as seen by the observer,
//                180 - AtaFromDeg. 0 = tail-on, 180 = head-on.
// - AzDeg/ElDeg  signed azimuth/elevation of the target LOS in the observer's
//                horizontal (world-horizon) frame, [-180,180] / [-90,90].
//                Az + = right of the observer's heading.
// - AzFromDeg/ElFromDeg  the same, from the target toward the observer.
// - DrollDeg     roll the observer must apply (right positive) to bring the
//                lift vector onto the target: atan2(LOS·Right, LOS·Up) in the
//                observer's body frame. This is the roll AutoTrack rolls to
//                (FreeFalcon Mnvers.cpp AutoTrack).
// - RangeMeters / ClosingSpeedKts   LOS distance and closure rate (positive =
//                closing). Range rate is computed along the LOS from the two
//                combatant velocities.

#pragma once

#include "Combatant/CombatTypes.h"
#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "CombatTrack.generated.h"

class UCombatantComponent;

/** Latest relative-geometry snapshot of one target as seen by one observer. */
USTRUCT(BlueprintType)
struct SIMCORE_API FCombatTrack
{
	GENERATED_BODY()

	/** The target this track describes. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FCombatantId TargetId;

	/** Weak ref to the target (never keeps a dead target alive). */
	TWeakObjectPtr<UCombatantComponent> Target;

	// Geometry
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float RangeMeters = 0.f;

	/** Positive = closing on the target (knots). */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float ClosingSpeedKts = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float AtaDeg = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float AtaFromDeg = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float AspectDeg = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float AzDeg = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float ElDeg = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float AzFromDeg = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float ElFromDeg = 0.f;

	/** Roll (deg, right positive) to put the observer's lift vector on the target. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float DrollDeg = 0.f;

	/** World seconds when this track was last computed (0 = never). */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float LastUpdateTimeSeconds = 0.f;
};

/** Pure relative-geometry math (FreeFalcon CalcRelGeom port). Unit-testable
 *  without a world; the subsystem feeds it actor transforms/velocities. */
namespace CombatGeometry
{
	SIMCORE_API FCombatTrack ComputeTrack(
		const FVector& ObserverLocation, const FQuat& ObserverRotation, const FVector& ObserverVelocity,
		const FVector& TargetLocation, const FQuat& TargetRotation, const FVector& TargetVelocity,
		const FCombatantId& TargetId, float WorldTimeSeconds);

	/** Actor-based convenience overload (uses override velocity when the
	 *  component requests it). */
	SIMCORE_API FCombatTrack ComputeTrack(const UCombatantComponent& Observer, const UCombatantComponent& Target, float WorldTimeSeconds);
}
