#include "Signals/SignalReceiver.h"

#include "Signals/SignalBus.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(SignalReceiver)

void USignalReceiver::Refresh()
{
	UObject* Bus = BusOwner.Get();
	if (!Bus)
	{
		return;
	}

	const float NewValue = ISignalBus::Execute_GetSignalValue(Bus, SignalName);
	if (NewValue != CurrentValue)
	{
		CurrentValue = NewValue;
		OnSignalValueChanged.Broadcast(NewValue);
	}
}
