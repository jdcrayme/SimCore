#include "Signals/SignalBusComponent.h"

#include "Signals/SignalReceiver.h"
#include "Signals/SignalTransmitter.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(SignalBusComponent)

USignalBusComponent::USignalBusComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

bool USignalBusComponent::DoesSignalExist_Implementation(FName SignalName)
{
	return Signals.Contains(SignalName);
}

float USignalBusComponent::GetSignalValue_Implementation(FName SignalName)
{
	const float* Value = Signals.Find(SignalName);
	return Value ? *Value : 0.f;
}

void USignalBusComponent::SetSignalValue_Implementation(FName SignalName, float NewValue)
{
	// Writing declares the signal: producers never need a separate
	// "create signal" step, matching JSBSim where FCS/ap channels exist
	// once the model defines them.
	Signals.FindOrAdd(SignalName) = NewValue;
}

USignalReceiver* USignalBusComponent::CreateSignalReceiver_Implementation(FName SignalName)
{
	const float* Value = Signals.Find(SignalName);
	if (!Value)
	{
		return nullptr;
	}

	USignalReceiver* Receiver = NewObject<USignalReceiver>(GetTransientPackage());
	Receiver->Init(SignalName, this, *Value);
	ActiveReceivers.Add(Receiver);
	return Receiver;
}

USignalTransmitter* USignalBusComponent::CreateSignalTransmitter_Implementation(FName SignalName)
{
	const float* Value = Signals.Find(SignalName);
	if (!Value)
	{
		return nullptr;
	}

	USignalTransmitter* Transmitter = NewObject<USignalTransmitter>(GetTransientPackage());
	Transmitter->Init(SignalName, this, *Value);
	ActiveTransmitters.Add(Transmitter);
	// Transmitters watch too: register for the post-flush refresh so external
	// writes to the driven signal (arbiter overrides, competing writers)
	// broadcast through the transmitter's OnSignalValueChanged. Own queued
	// writes stay silent: Flush() runs before Refresh(), stores the applied
	// value, and the read-back matches so no change is detected.
	ActiveReceivers.Add(Transmitter);
	return Transmitter;
}

void USignalBusComponent::GetSignalCatalog_Implementation(TArray<FName>& OutSignalNames)
{
	Signals.GetKeys(OutSignalNames);
}

void USignalBusComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	PruneDeadHandles();
	if (ActiveTransmitters.Num() == 0 && ActiveReceivers.Num() == 0)
	{
		return;
	}

	// Copy-in: apply every write queued this frame, once.
	for (const TWeakObjectPtr<USignalTransmitter>& Transmitter : ActiveTransmitters)
	{
		if (USignalTransmitter* Strong = Transmitter.Get())
		{
			Strong->Flush();
		}
	}

	// Copy-out: change-detect every watched signal, once.
	for (const TWeakObjectPtr<USignalReceiver>& Receiver : ActiveReceivers)
	{
		if (USignalReceiver* Strong = Receiver.Get())
		{
			Strong->Refresh();
		}
	}
}

void USignalBusComponent::PruneDeadHandles()
{
	ActiveReceivers.RemoveAll([](const TWeakObjectPtr<USignalReceiver>& Handle) { return !Handle.IsValid(); });
	ActiveTransmitters.RemoveAll([](const TWeakObjectPtr<USignalTransmitter>& Handle) { return !Handle.IsValid(); });
}
