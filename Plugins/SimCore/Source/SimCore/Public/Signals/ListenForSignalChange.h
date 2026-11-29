// Blueprint async node: watch one signal on any ISignalBus implementor for
// value changes. Generic form of the JSBSim plugin's UListenForPropertyChange:
// the proxy owns the receiver so the binding survives without the Blueprint
// graph holding the handle, keeps itself registered with the game instance to
// dodge GC while the node is live, and self-destructs (2 s validity checks)
// once the bus or receiver goes away.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "Signals/SignalReceiver.h"
#include "ListenForSignalChange.generated.h"

class ISignalBus;

UCLASS()
class SIMCORE_API UListenForSignalChange : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	// Delegate called when the watched signal changes value.
	UPROPERTY(BlueprintAssignable)
	FOnSignalValueChanged OnUpdate;

	// BlueprintCallable factory function
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject"))
	static UListenForSignalChange* ListenForSignalChange(UObject* WorldContextObject, TScriptInterface<ISignalBus> Bus, FName SignalName);

	// Called to kick off async work
	virtual void Activate() override;

protected:
	void CheckForCleanup();

	UFUNCTION()
	void ForwardSignalValue(float NewValue);

	virtual void SetReadyToDestroy() override;

private:
	/** Bus watched, held weakly: the proxy must not pin a whole vehicle
	 *  component just because a widget listens to it. */
	UPROPERTY()
	TWeakObjectPtr<UObject> BusOwner;

	FName SignalName;

	UPROPERTY()
	TObjectPtr<USignalReceiver> Receiver;

	TObjectPtr<UObject> WorldContext = nullptr;

	FTimerHandle CleanupTimerHandle; // Timer handle for validity checks
};
