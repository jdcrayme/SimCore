// Dynamic-delegate sink for damage/kill flow assertions in the automation
// tests (test-local UObject so AddDynamic can bind without a fixture class).

#pragma once

#include "Combatant/CombatTypes.h"
#include "CoreMinimal.h"
#include "SimCoreTestListener.generated.h"

UCLASS()
class USimCoreTestListener : public UObject
{
	GENERATED_BODY()

public:
	bool bDamaged = false;
	bool bKilled = false;
	float PctAfter = 1.f;
	FCombatantId KillerId;

	// Signal-change sink for USignalReceiver assertions
	bool bSignalChanged = false;
	float SignalValueSeen = 0.f;
	int32 SignalChangeCount = 0;

	UFUNCTION()
	void HandleDamaged(float Amount, float PctStrengthAfter)
	{
		bDamaged = true;
		PctAfter = PctStrengthAfter;
	}

	UFUNCTION()
	void HandleKilled(FCombatantId InKillerId)
	{
		bKilled = true;
		KillerId = InKillerId;
	}

	UFUNCTION()
	void HandleSignalChanged(float NewValue)
	{
		bSignalChanged = true;
		SignalValueSeen = NewValue;
		++SignalChangeCount;
	}
};
