// A write handle for one named signal on an ISignalBus. SetSignalValue only
// queues the write; the bus provider applies it (Flush) once per tick before
// it consumes values, mirroring the JSBSim copy-in cadence where a frame's
// worth of input writes is coalesced into one application before the
// simulation steps. As a receiver subclass, a transmitter can also watch the
// signal it drives (echoes of command values, arbiter overrides, ...).

#pragma once

#include "CoreMinimal.h"
#include "Signals/SignalReceiver.h"
#include "SignalTransmitter.generated.h"

UCLASS(BlueprintType)
class SIMCORE_API USignalTransmitter : public USignalReceiver
{
	GENERATED_BODY()

public:
	/** Queue a write; the bus applies it on its next flush (before it
	 *  consumes the value). Repeated calls within one tick overwrite. */
	UFUNCTION(BlueprintCallable, Category = "Signals")
	void SetSignalValue(float NewValue)
	{
		PendingValue = NewValue;
		bPendingWrite = true;
	}

	/** True when SetSignalValue has queued a write the bus has not applied yet. */
	UFUNCTION(BlueprintPure, Category = "Signals")
	bool HasPendingWrite() const { return bPendingWrite; }

	/** Apply the queued write to the bus. Called by the bus provider once per
	 *  tick before refreshing receivers; subclasses override to use a faster
	 *  write path (see UJSBWritablePropertyHandle). */
	virtual void Flush();

protected:
	float PendingValue = 0.f;
	bool bPendingWrite = false;
};
