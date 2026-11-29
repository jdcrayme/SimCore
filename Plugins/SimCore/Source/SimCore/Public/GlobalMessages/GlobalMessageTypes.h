// Shared types for the global message bus (see GlobalMessageSubsystem.h).

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

#include "GlobalMessageTypes.generated.h"

class UGlobalMessageSubsystem;

// Match rule for message listeners
UENUM(BlueprintType)
enum class EMessageMatch : uint8
{
	// An exact match will only receive messages with exactly the same channel
	// (e.g., registering for "A.B" will match a broadcast of A.B but not A.B.C)
	ExactMatch,

	// A partial match will receive any messages rooted in the same channel
	// (e.g., registering for "A.B" will match a broadcast of A.B as well as A.B.C)
	PartialMatch
};

/**
 * An opaque handle that can be used to remove a previously registered message listener
 * @see UGlobalMessageSubsystem::RegisterListener and UGlobalMessageSubsystem::UnregisterListener
 */
USTRUCT(BlueprintType)
struct FMessageListenerHandle
{
public:
	GENERATED_BODY()

	FMessageListenerHandle() {}

	SIMCORE_API void Unregister();

	bool IsValid() const { return ID != 0; }

private:
	UPROPERTY(Transient)
	TWeakObjectPtr<UGlobalMessageSubsystem> Subsystem;

	UPROPERTY(Transient)
	FGameplayTag Channel;

	UPROPERTY(Transient)
	int32 ID = 0;

	friend UGlobalMessageSubsystem;

	SIMCORE_API FMessageListenerHandle(UGlobalMessageSubsystem* InSubsystem, FGameplayTag InChannel, int32 InID);
};

/**
 * Struct used to specify advanced behavior when registering a listener for global messages
 */
template<typename FMessageStructType>
struct FMessageListenerParams
{
	/** Whether Callback should be called for broadcasts of more derived channels or if it will only be called for exact matches. */
	EMessageMatch MatchType = EMessageMatch::ExactMatch;

	/** If bound this callback will trigger when a message is broadcast on the specified channel. */
	TFunction<void(FGameplayTag, const FMessageStructType&)> OnMessageReceivedCallback;

	/** Helper to bind weak member function to OnMessageReceivedCallback */
	template<typename TOwner = UObject>
	void SetMessageReceivedCallback(TOwner* Object, void(TOwner::* Function)(FGameplayTag, const FMessageStructType&))
	{
		TWeakObjectPtr<TOwner> WeakObject(Object);
		OnMessageReceivedCallback = [WeakObject, Function](FGameplayTag Channel, const FMessageStructType& Payload)
		{
			if (TOwner* StrongObject = WeakObject.Get())
			{
				(StrongObject->*Function)(Channel, Payload);
			}
		};
	}
};
