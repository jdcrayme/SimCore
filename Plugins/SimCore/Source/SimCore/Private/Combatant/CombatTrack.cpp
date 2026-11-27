#include "Combatant/CombatTrack.h"

#include "Combatant/CombatantComponent.h"

namespace
{
	/** Signed azimuth of DirectionUnit about the world-up horizon relative to a
	 *  forward heading: + = right of the forward vector, [-180, 180]. */
	double ComputeAzimuthDeg(const FVector& DirectionUnit, const FVector& ForwardUnit)
	{
		FVector ForwardH(ForwardUnit.X, ForwardUnit.Y, 0.0);
		ForwardH = ForwardH.GetSafeNormal();
		FVector DirH(DirectionUnit.X, DirectionUnit.Y, 0.0);
		DirH = DirH.GetSafeNormal();
		if (ForwardH.IsNearlyZero() || DirH.IsNearlyZero())
		{
			return 0.0; // vertical reference (or vertical LOS): azimuth undefined, report 0
		}
		// Right of ForwardH in the horizontal plane is ForwardH rotated +90 (Cross(Z, Fwd)).
		const double SinAz = FVector::CrossProduct(FVector::UpVector, ForwardH) | DirH;
		const double CosAz = ForwardH | DirH;
		return FMath::RadiansToDegrees(FMath::Atan2(SinAz, CosAz));
	}

	double ComputeElevationDeg(const FVector& DirectionUnit)
	{
		return FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(DirectionUnit.Z, -1.0, 1.0)));
	}

	double ComputeAngleBetweenDeg(const FVector& A, const FVector& B)
	{
		const double Cos = FMath::Clamp(A | B, -1.0, 1.0);
		return FMath::RadiansToDegrees(FMath::Acos(Cos));
	}
} // namespace

namespace CombatGeometry
{
	FCombatTrack ComputeTrack(
		const FVector& ObserverLocation, const FQuat& ObserverRotation, const FVector& ObserverVelocity,
		const FVector& TargetLocation, const FQuat& TargetRotation, const FVector& TargetVelocity,
		const FCombatantId& TargetId, float WorldTimeSeconds)
	{
		FCombatTrack Track;
		Track.TargetId = TargetId;
		Track.LastUpdateTimeSeconds = WorldTimeSeconds;

		const FVector Delta = TargetLocation - ObserverLocation; // cm
		const double RangeCm = Delta.Size();
		Track.RangeMeters = static_cast<float>(RangeCm / 100.0);

		FVector LosUnit(1.0, 0.0, 0.0); // observer -> target
		if (RangeCm > SMALL_NUMBER)
		{
			LosUnit = Delta / RangeCm;
		}

		// Closure along the LOS: (target vel - observer vel) projected on the
		// observer->target direction. Negative projection = opening.
		const FVector RelVel = TargetVelocity - ObserverVelocity; // cm/s
		const double RangeRateMps = (RelVel | LosUnit) / 100.0;
		Track.ClosingSpeedKts = static_cast<float>(-RangeRateMps * 1.94384); // m/s -> knots, sign flipped so + = closing

		// Body axes
		const FVector ObsFwd = ObserverRotation.GetForwardVector();
		const FVector ObsUp = ObserverRotation.GetUpVector();
		const FVector ObsRight = ObserverRotation.GetRightVector();
		const FVector TgtFwd = TargetRotation.GetForwardVector();
		const FVector TgtUp = TargetRotation.GetUpVector();
		const FVector TgtRight = TargetRotation.GetRightVector();

		// Antenna train angle: observer nose to target LOS.
		Track.AtaDeg = static_cast<float>(ComputeAngleBetweenDeg(ObsFwd, LosUnit));

		// Aspect from the target's seat: target nose to observer LOS.
		const FVector LosToObs = -LosUnit;
		Track.AtaFromDeg = static_cast<float>(ComputeAngleBetweenDeg(TgtFwd, LosToObs));
		Track.AspectDeg = 180.0f - Track.AtaFromDeg;

		// Az/el in each side's horizon frame.
		Track.AzDeg = static_cast<float>(ComputeAzimuthDeg(LosUnit, ObsFwd));
		Track.ElDeg = static_cast<float>(ComputeElevationDeg(LosUnit));
		Track.AzFromDeg = static_cast<float>(ComputeAzimuthDeg(LosToObs, TgtFwd));
		Track.ElFromDeg = static_cast<float>(ComputeElevationDeg(LosToObs));

		// Roll to bring the lift vector onto the target: angle of the LOS in the
		// observer's right/up plane. 0 = target on the lift vector, +90 = on the
		// right wing, -90 = left wing, +/-180 = directly below.
		Track.DrollDeg = static_cast<float>(
			FMath::RadiansToDegrees(FMath::Atan2(LosUnit | ObsRight, LosUnit | ObsUp)));

		// Target pitch/roll are part of the inputs; keep TgtUp referenced so the
		// signature makes the full target frame explicit for future fields
		// (droll-from-target etc.).
		(void)TgtUp;
		(void)TgtRight;

		return Track;
	}

	FCombatTrack ComputeTrack(const UCombatantComponent& Observer, const UCombatantComponent& Target, float WorldTimeSeconds)
	{
		const AActor* ObserverActor = Observer.GetOwner();
		const AActor* TargetActor = Target.GetOwner();
		if (!ObserverActor || !TargetActor)
		{
			FCombatTrack Empty;
			Empty.TargetId = Target.GetCombatantId();
			return Empty;
		}

		const FTransform ObserverTransform = ObserverActor->GetActorTransform();
		const FTransform TargetTransform = TargetActor->GetActorTransform();

		return ComputeTrack(
			ObserverTransform.GetLocation(), ObserverTransform.GetRotation(), Observer.GetCombatVelocity(),
			TargetTransform.GetLocation(), TargetTransform.GetRotation(), Target.GetCombatVelocity(),
			Target.GetCombatantId(), WorldTimeSeconds);
	}
}
