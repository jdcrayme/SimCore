#include "Signals/ListenForSignalChange.h"

#include "Signals/SignalBus.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(ListenForSignalChange)

UListenForSignalChange* UListenForSignalChange::ListenForSignalChange(UObject* WorldContextObject, TScriptInterface<ISignalBus> Bus, FName SignalName)
{
	UListenForSignalChange* Proxy = NewObject<UListenForSignalChange>();
	Proxy->WorldContext = WorldContextObject;
	Proxy->BusOwner = Bus.GetObject();
	Proxy->SignalName = SignalName;
	Proxy->RegisterWithGameInstance(WorldContextObject); // Prevent GC
	return Proxy;
}

void UListenForSignalChange::Activate()
{
	// Create the receiver before starting the validity timer
	if (!BusOwner.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("ListenForSignalChange: bus invalid"));
		SetReadyToDestroy();
		return;
	}

	Receiver = ISignalBus::Execute_CreateSignalReceiver(BusOwner.Get(), SignalName);
	if (!Receiver)
	{
		UE_LOG(LogTemp, Warning, TEXT("ListenForSignalChange: signal %s not found"), *SignalName.ToString());
		SetReadyToDestroy();
		return;
	}

	Receiver->OnSignalValueChanged.AddDynamic(this, &UListenForSignalChange::ForwardSignalValue);

	// Start timer for validity checks (bus may be destroyed while listening)
	UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::LogAndReturnNull);
	if (World)
	{
		World->GetTimerManager().SetTimer(CleanupTimerHandle, this, &UListenForSignalChange::CheckForCleanup, 2, true);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("ListenForSignalChange: invalid world context"));
		SetReadyToDestroy();
	}
}

void UListenForSignalChange::CheckForCleanup()
{
	if (!BusOwner.IsValid() || !Receiver)
	{
		SetReadyToDestroy();
	}
}

void UListenForSignalChange::ForwardSignalValue(float NewValue)
{
	OnUpdate.Broadcast(NewValue);
}

void UListenForSignalChange::SetReadyToDestroy()
{
	// Clear the timer when finished
	if (WorldContext)
	{
		UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::LogAndReturnNull);
		if (World)
		{
			World->GetTimerManager().ClearTimer(CleanupTimerHandle);
		}
	}

	Super::SetReadyToDestroy();
}
