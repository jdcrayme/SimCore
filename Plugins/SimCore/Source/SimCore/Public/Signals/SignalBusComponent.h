// Reference ISignalBus provider for projects that just need a named-value
// signal store with change detection - no simulator required. Producers
// declare signals by writing them (SetSignalValue, or a transmitter whose
// flush lands this tick) and consumers watch them through receivers; each
// tick the component applies queued writes, then refreshes receivers so
// change broadcasts happen once per tick, matching the JSBSim movement
// component's copy-in/copy-out cadence.
//
// Transmitters are refreshed like receivers: a transmitter also watches the
// signal it drives, so external writes to it (arbiter overrides, competing
// writers) broadcast through its OnSignalValueChanged, while its own queued
// writes stay silent (flush lands before the refresh reads back).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Signals/SignalBus.h"
#include "SignalBusComponent.generated.h"

class USignalReceiver;
class USignalTransmitter;

UCLASS(ClassGroup = (Simulation), meta = (BlueprintSpawnableComponent))
class SIMCORE_API USignalBusComponent : public UActorComponent, public ISignalBus
{
	GENERATED_BODY()

public:
	USignalBusComponent();

	//~ ISignalBus interface
	virtual bool DoesSignalExist_Implementation(FName SignalName) override;
	virtual float GetSignalValue_Implementation(FName SignalName) override;
	virtual void SetSignalValue_Implementation(FName SignalName, float NewValue) override;
	virtual USignalReceiver* CreateSignalReceiver_Implementation(FName SignalName) override;
	virtual USignalTransmitter* CreateSignalTransmitter_Implementation(FName SignalName) override;
	virtual void GetSignalCatalog_Implementation(TArray<FName>& OutSignalNames) override;
	//~ End of ISignalBus interface

	//~ UActorComponent interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	//~ End of UActorComponent interface

protected:
	/** Named value store. Create* return null (and reads return 0) until a
	 *  signal is declared by writing it. Seed initial values here or via
	 *  SetSignalValue; receivers created afterwards start at that value. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Signals")
	TMap<FName, float> Signals;

private:
	TArray<TWeakObjectPtr<USignalReceiver>> ActiveReceivers;
	TArray<TWeakObjectPtr<USignalTransmitter>> ActiveTransmitters;

	void PruneDeadHandles();
};
