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
	const bool bChanged = (ChangeTolerance > 0.f)
		? FMath::Abs(NewValue - CurrentValue) > ChangeTolerance
		: (NewValue != CurrentValue);
	if (bChanged)
	{
		CurrentValue = NewValue;
		OnSignalValueChanged.Broadcast(NewValue);
	}
}
