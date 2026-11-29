#include "Signals/SignalTransmitter.h"

#include "Signals/SignalBus.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(SignalTransmitter)

void USignalTransmitter::Flush()
{
	UObject* Bus = BusOwner.Get();
	if (!Bus || !bPendingWrite)
	{
		return;
	}

	ISignalBus::Execute_SetSignalValue(Bus, SignalName, PendingValue);
	CurrentValue = PendingValue;
	bPendingWrite = false;
}
