// Shared combat identity/class types. Kept dependency-free so every
// SimCore header (tracks, messages, component, subsystem) can include it.

#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "CombatTypes.generated.h"

/** Stable per-session combatant id assigned by UCombatWorldSubsystem; 0 = invalid. */
USTRUCT(BlueprintType)
struct SIMCORE_API FCombatantId
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Combat")
	int32 Value = 0;

	bool IsValid() const { return Value != 0; }
	void Reset() { Value = 0; }

	bool operator==(const FCombatantId& Other) const { return Value == Other.Value; }
	bool operator!=(const FCombatantId& Other) const { return Value != Other.Value; }

	FString ToString() const { return IsValid() ? FString::FromInt(Value) : TEXT("Invalid"); }
};

/** TMap/TSet key support (track storage keys on combatant id). */
inline uint32 GetTypeHash(const FCombatantId& Id)
{
	return ::GetTypeHash(Id.Value);
}

/**
 * Broad combat class, first cut of FreeFalcon's vehicle/ACMnverClass typing
 * (entity.h VehicleClassDataType). Sensors and the tactical brain use it for
 * threat scoring and engagement gates; not for maneuver capability (the
 * maneuver-class table with capability flags arrives with the brain, M3).
 */
UENUM(BlueprintType)
enum class ECombatClass : uint8
{
	Unknown UMETA(DisplayName = "Unknown"),
	Fighter UMETA(DisplayName = "Fighter"),
	Attack UMETA(DisplayName = "Attack"),
	Bomber UMETA(DisplayName = "Bomber"),
	Helicopter UMETA(DisplayName = "Helicopter"),
	Missile UMETA(DisplayName = "Missile"),
	GroundUnit UMETA(DisplayName = "Ground Unit"),
};

/** Signature multipliers used by the sensor models in WS1. FreeFalcon keeps
 *  RCSfactor = log2(1 + RCS rel F-16) (entity.h:136) so an F-16-sized fighter
 *  is 1.0; IRFactor scales IR detection analogously. */
USTRUCT(BlueprintType)
struct SIMCORE_API FCombatSignature
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float RadarCrossSectionFactor = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float InfraredFactor = 1.0f;

	/** Size used by the visual detection model (FreeFalcon scales range by
	 *  Length*Span, eyeball.cpp:268-281). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float LengthMeters = 16.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float SpanMeters = 10.0f;
};
