// Blueprint async node: wait for one message on a global-message-bus channel.
// Port of the router's UAsyncAction_ListenForGameplayMessage (the dedicated
// K2 node with auto-typed payload pins was not ported - the generic async
// task node + GetPayload wildcard works without it).

#pragma once

#include "CoreMinimal.h"
#include "Engine/CancellableAsyncAction.h"
#include "GameplayTagContainer.h"
#include "GlobalMessages/GlobalMessageTypes.h"

#include "AsyncAction_ListenForMessage.generated.h"

#define UE_API SIMCORE_API

class UScriptStruct;
class UWorld;
struct FFrame;

/**
 * Proxy object pin is used to get a reference to the object triggering the
 * delegate for the follow up call of 'GetPayload'.
 *
 * @param ActualChannel		The actual message channel that we received Payload from (will always start with Channel, but may be more specific if partial matches were enabled)
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMessageReceivedDelegate, UAsyncAction_ListenForMessage*, ProxyObject, FGameplayTag, ActualChannel);

UCLASS(MinimalAPI, BlueprintType)
class UAsyncAction_ListenForMessage : public UCancellableAsyncAction
{
	GENERATED_BODY()

public:
	/**
	 * Asynchronously waits for a message to be broadcast on the specified channel.
	 *
	 * @param Channel			The message channel to listen for
	 * @param PayloadType		The kind of message structure to use (this must match the same type that the sender is broadcasting)
	 * @param MatchType			The rule used for matching the channel with broadcasted messages
	 */
	UFUNCTION(BlueprintCallable, Category = Messaging, meta = (WorldContext = "WorldContextObject", BlueprintInternalUseOnly = "true"))
	static UE_API UAsyncAction_ListenForMessage* ListenForMessages(UObject* WorldContextObject, FGameplayTag Channel, UScriptStruct* PayloadType, EMessageMatch MatchType = EMessageMatch::ExactMatch);

	/**
	 * Attempt to copy the payload received from the broadcasted message into the specified wildcard.
	 * The wildcard's type must match the type from the received message.
	 *
	 * @param OutPayload	The wildcard reference the payload should be copied into
	 * @return				If the copy was a success
	 */
	UFUNCTION(BlueprintCallable, CustomThunk, Category = "Messaging", meta = (CustomStructureParam = "OutPayload"))
	UE_API bool GetPayload(UPARAM(ref) int32& OutPayload);

	DECLARE_FUNCTION(execGetPayload);

	UE_API virtual void Activate() override;
	UE_API virtual void SetReadyToDestroy() override;

public:
	/** Called when a message is broadcast on the specified channel. Use GetPayload() to request the message payload. */
	UPROPERTY(BlueprintAssignable)
	FOnMessageReceivedDelegate OnMessageReceived;

private:
	void HandleMessageReceived(FGameplayTag Channel, const UScriptStruct* StructType, const void* Payload);

private:
	const void* ReceivedMessagePayloadPtr = nullptr;

	TWeakObjectPtr<UWorld> WorldPtr;
	FGameplayTag ChannelToRegister;
	TWeakObjectPtr<UScriptStruct> MessageStructType = nullptr;
	EMessageMatch MessageMatchType = EMessageMatch::ExactMatch;

	FMessageListenerHandle ListenerHandle;
};

#undef UE_API
