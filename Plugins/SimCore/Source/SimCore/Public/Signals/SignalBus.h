// Generic named-value signal bus. A provider hosts named float signals;
// consumers read them on demand or watch for changes through USignalReceiver
// handles. The contract is transport-agnostic: any object that owns a named
// value store can implement it (the JSBSim movement component maps its
// property tree onto this; USignalBusComponent is the generic reference
// provider), so signal-consuming widgets and helpers never need to know which
// simulator produced the values.
//
// Delivery model (mirrors the JSBSim copy-in/copy-out cadence):
// - Writes go through USignalTransmitter handles and are queued until the
//   provider flushes them once per tick (ISignalBus::SetSignalValue applies
//   immediately for providers that want direct pokes).
// - Reads are refreshed by the provider once per tick; receivers broadcast
//   only when the value actually changed.
//
// Signals are identified by FName. Names preserve their spelling but compare
// case-insensitively, so providers whose keys are case-sensitive (JSBSim
// property paths) must not host two names differing only by case.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "SignalBus.generated.h"

class USignalReceiver;
class USignalTransmitter;

UINTERFACE(MinimalAPI, BlueprintType)
class USignalBus : public UInterface
{
	GENERATED_BODY()
};

// Exported so other modules can call ISignalBus::Execute_* (the generated
// interface thunks live in this module's generated cpp).
class SIMCORE_API ISignalBus
{
	GENERATED_BODY()

public:
	/** True when the bus hosts a signal with this name. */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "Signals")
	bool DoesSignalExist(FName SignalName);

	/** Current value of a signal (0 when the bus does not host it). */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "Signals")
	float GetSignalValue(FName SignalName);

	/** Immediate write. Declares the signal when the bus does not host it yet
	 *  (provider-specific whether that is legal; the reference component
	 *  allows it). No change broadcast until the provider refreshes. */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "Signals")
	void SetSignalValue(FName SignalName, float NewValue);

	/** Watch handle for a signal, refreshed by the bus each tick; null when
	 *  the signal does not exist. The caller owns the handle. */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "Signals")
	USignalReceiver* CreateSignalReceiver(FName SignalName);

	/** Write handle for a signal whose queued writes the bus flushes each
	 *  tick; null when the signal does not exist. The caller owns the handle. */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "Signals")
	USignalTransmitter* CreateSignalTransmitter(FName SignalName);

	/** All signal names the bus currently hosts. Debug-scale: can be large. */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "Signals")
	void GetSignalCatalog(TArray<FName>& OutSignalNames);
};
