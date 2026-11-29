// Regression tests for the SimCore signal bus and global message subsystem
// (the generic capability other projects consume without JSBSim).
//
// Signal bus: declare-on-write, receiver change detection, transmitter
// write coalescing (queue this frame, flush on the provider's tick, one
// broadcast per actual change).
//
// Global messages: ported router semantics - exact vs partial match up the
// tag hierarchy, wrong-type listeners skipped with an error, and unregister
// during dispatch not corrupting the in-flight broadcast. Like the combat
// message tests, delivery cases skip in editor-spawned worlds (no
// GameInstance) and run for real in the -game headless suite.

#include "DevTest/SimCoreTestListener.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GlobalMessages/GlobalMessageSubsystem.h"
#include "Messages/CombatMessages.h"
#include "Misc/AutomationTest.h"
#include "NativeGameplayTags.h"
#include "Signals/ListenForSignalChange.h"
#include "Signals/SignalBusComponent.h"
#include "Signals/SignalReceiver.h"
#include "Signals/SignalTransmitter.h"

// Test-only channels (never broadcast outside these tests).
UE_DEFINE_GAMEPLAY_TAG(TAG_TestMsg_Parent, TEXT("TestMsg.Parent"));
UE_DEFINE_GAMEPLAY_TAG(TAG_TestMsg_Child, TEXT("TestMsg.Parent.Child"));

//~ Signal bus ---------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSignalBusComponentLifecycle,
	"SimCore.SignalBus.ComponentLifecycle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);
bool FSignalBusComponentLifecycle::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("world"), World);
	if (!World)
	{
		return false;
	}

	AActor* Actor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
	USignalBusComponent* Bus = NewObject<USignalBusComponent>(Actor);
	Bus->RegisterComponentWithWorld(World);
	TestNotNull(TEXT("bus"), Bus);
	if (!Bus)
	{
		World->DestroyWorld(false);
		return false;
	}

	// Missing signal: does not exist, reads 0, and handles are refused.
	TestFalse(TEXT("missing signal"), ISignalBus::Execute_DoesSignalExist(Bus, TEXT("Alt")));
	TestEqual(TEXT("missing reads 0"), ISignalBus::Execute_GetSignalValue(Bus, TEXT("Alt")), 0.f);
	TestTrue(TEXT("no receiver for missing"), ISignalBus::Execute_CreateSignalReceiver(Bus, TEXT("Alt")) == nullptr);
	TestTrue(TEXT("no transmitter for missing"), ISignalBus::Execute_CreateSignalTransmitter(Bus, TEXT("Alt")) == nullptr);

	// Writing declares the signal (no separate "create" step for producers).
	ISignalBus::Execute_SetSignalValue(Bus, TEXT("Alt"), 100.f);
	TestTrue(TEXT("declared by write"), ISignalBus::Execute_DoesSignalExist(Bus, TEXT("Alt")));
	TestEqual(TEXT("declared value"), ISignalBus::Execute_GetSignalValue(Bus, TEXT("Alt")), 100.f);

	// Receiver starts at the current value; a tick without a change is silent.
	USignalReceiver* Receiver = ISignalBus::Execute_CreateSignalReceiver(Bus, TEXT("Alt"));
	TestNotNull(TEXT("receiver"), Receiver);
	TestEqual(TEXT("receiver initial value"), Receiver->GetSignalValue(), 100.f);

	USimCoreTestListener* Listener = NewObject<USimCoreTestListener>();
	Listener->AddToRoot();
	Receiver->OnSignalValueChanged.AddDynamic(Listener, &USimCoreTestListener::HandleSignalChanged);
	Bus->TickComponent(0.016f, LEVELTICK_All, nullptr);
	TestFalse(TEXT("no change no broadcast"), Listener->bSignalChanged);

	// Transmitter queues the write; nothing lands until the provider flushes.
	USignalTransmitter* Transmitter = ISignalBus::Execute_CreateSignalTransmitter(Bus, TEXT("Alt"));
	TestNotNull(TEXT("transmitter"), Transmitter);
	Transmitter->SetSignalValue(200.f);
	TestTrue(TEXT("write queued"), Transmitter->HasPendingWrite());
	TestEqual(TEXT("queued not applied yet"), ISignalBus::Execute_GetSignalValue(Bus, TEXT("Alt")), 100.f);

	// Flush + refresh on tick: value lands, receiver broadcasts the change.
	Bus->TickComponent(0.016f, LEVELTICK_All, nullptr);
	TestFalse(TEXT("flushed"), Transmitter->HasPendingWrite());
	TestEqual(TEXT("applied on flush"), ISignalBus::Execute_GetSignalValue(Bus, TEXT("Alt")), 200.f);
	TestTrue(TEXT("change broadcast"), Listener->bSignalChanged);
	TestEqual(TEXT("broadcast value"), Listener->SignalValueSeen, 200.f);

	// Same value again: change detection keeps the wire quiet.
	Listener->bSignalChanged = false;
	Transmitter->SetSignalValue(200.f);
	Bus->TickComponent(0.016f, LEVELTICK_All, nullptr);
	TestFalse(TEXT("unchanged no broadcast"), Listener->bSignalChanged);

	// Two writes in one frame coalesce: one flush, one broadcast, last value wins.
	Listener->bSignalChanged = false;
	Listener->SignalChangeCount = 0;
	Transmitter->SetSignalValue(300.f);
	Transmitter->SetSignalValue(400.f);
	Bus->TickComponent(0.016f, LEVELTICK_All, nullptr);
	TestEqual(TEXT("coalesced to one broadcast"), Listener->SignalChangeCount, 1);
	TestEqual(TEXT("last write wins"), Listener->SignalValueSeen, 400.f);

	// Immediate interface write bypasses the queue but lands the same place.
	ISignalBus::Execute_SetSignalValue(Bus, TEXT("Alt"), 500.f);
	TestEqual(TEXT("immediate write"), ISignalBus::Execute_GetSignalValue(Bus, TEXT("Alt")), 500.f);
	Bus->TickComponent(0.016f, LEVELTICK_All, nullptr);
	TestTrue(TEXT("receiver sees immediate write"), Listener->bSignalChanged && Listener->SignalValueSeen == 500.f);

	// Catalog reflects the declared signal.
	TArray<FName> Catalog;
	ISignalBus::Execute_GetSignalCatalog(Bus, Catalog);
	TestTrue(TEXT("catalog"), Catalog.Contains(FName(TEXT("Alt"))));

	Listener->RemoveFromRoot();
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FListenForSignalChangeLifecycle,
	"SimCore.SignalBus.ListenForSignalChangeLifecycle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);
bool FListenForSignalChangeLifecycle::RunTest(const FString& Parameters)
{
	// The proxy self-destructs when it cannot bind (invalid bus / missing
	// signal); the timer-driven dead-bus path mirrors the proven JSBSim
	// UListenForPropertyChange flow and is exercised in PIE.
	UListenForSignalChange* DeadBusProxy = UListenForSignalChange::ListenForSignalChange(nullptr, nullptr, TEXT("Anything"));
	TestNotNull(TEXT("proxy created"), DeadBusProxy);
	DeadBusProxy->Activate(); // must not crash without a bus

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	AActor* Actor = World ? World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity) : nullptr;
	USignalBusComponent* Bus = Actor ? NewObject<USignalBusComponent>(Actor) : nullptr;
	if (Bus)
	{
		ISignalBus::Execute_SetSignalValue(Bus, TEXT("Known"), 1.f);
		TScriptInterface<ISignalBus> BusIface(Bus);
		UListenForSignalChange* MissingSignalProxy = UListenForSignalChange::ListenForSignalChange(World, BusIface, TEXT("Unknown"));
		TestNotNull(TEXT("missing-signal proxy created"), MissingSignalProxy);
		MissingSignalProxy->Activate(); // receiver refused -> self-destruct, no crash
	}
	if (World)
	{
		World->DestroyWorld(false);
	}
	return true;
}

//~ Global message bus -------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlobalMessageExactAndPartialMatch,
	"SimCore.GlobalMessages.ExactAndPartialMatch",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);
bool FGlobalMessageExactAndPartialMatch::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("world"), World);
	if (!World)
	{
		return false;
	}

	if (!UGlobalMessageSubsystem::HasInstance(World))
	{
		AddWarning(TEXT("No GlobalMessageSubsystem in this world; delivery covered by the -game headless suite."));
		World->DestroyWorld(false);
		return true;
	}

	UGlobalMessageSubsystem& Bus = UGlobalMessageSubsystem::Get(World);

	int32 ParentExactCount = 0;
	int32 ParentPartialCount = 0;
	int32 ChildExactCount = 0;

	FMessageListenerHandle ParentExact = Bus.RegisterListener<FCombatDamageMessage>(
		TAG_TestMsg_Parent, [&ParentExactCount](FGameplayTag, const FCombatDamageMessage&) { ++ParentExactCount; });
	FMessageListenerHandle ParentPartial = Bus.RegisterListener<FCombatDamageMessage>(
		TAG_TestMsg_Parent, [&ParentPartialCount](FGameplayTag, const FCombatDamageMessage&) { ++ParentPartialCount; }, EMessageMatch::PartialMatch);
	FMessageListenerHandle ChildExact = Bus.RegisterListener<FCombatDamageMessage>(
		TAG_TestMsg_Child, [&ChildExactCount](FGameplayTag, const FCombatDamageMessage&) { ++ChildExactCount; });

	// Child broadcast: parent exact stays quiet, parent partial catches it.
	FCombatDamageMessage Message;
	Bus.BroadcastMessage(TAG_TestMsg_Child, Message);
	TestEqual(TEXT("child bc: parent exact"), ParentExactCount, 0);
	TestEqual(TEXT("child bc: parent partial"), ParentPartialCount, 1);
	TestEqual(TEXT("child bc: child exact"), ChildExactCount, 1);

	// Parent broadcast: only listeners on the exact channel fire.
	Bus.BroadcastMessage(TAG_TestMsg_Parent, Message);
	TestEqual(TEXT("parent bc: parent exact"), ParentExactCount, 1);
	TestEqual(TEXT("parent bc: parent partial"), ParentPartialCount, 2);
	TestEqual(TEXT("parent bc: child exact"), ChildExactCount, 1);

	ParentExact.Unregister();
	ParentPartial.Unregister();
	ChildExact.Unregister();

	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlobalMessageWrongTypeSkipped,
	"SimCore.GlobalMessages.WrongTypeSkipped",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);
bool FGlobalMessageWrongTypeSkipped::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("world"), World);
	if (!World)
	{
		return false;
	}

	if (!UGlobalMessageSubsystem::HasInstance(World))
	{
		AddWarning(TEXT("No GlobalMessageSubsystem in this world; delivery covered by the -game headless suite."));
		World->DestroyWorld(false);
		return true;
	}

	UGlobalMessageSubsystem& Bus = UGlobalMessageSubsystem::Get(World);

	int32 DamageListenerCount = 0;
	FMessageListenerHandle Handle = Bus.RegisterListener<FCombatDamageMessage>(
		TAG_TestMsg_Parent, [&DamageListenerCount](FGameplayTag, const FCombatDamageMessage&) { ++DamageListenerCount; });

	// A kill message on the same channel must not be handed to a damage
	// listener; the bus logs a struct-type-mismatch error for it.
	AddExpectedError(TEXT("Struct type mismatch"), EAutomationExpectedErrorFlags::Contains, 1);
	FCombatKillMessage KillMessage;
	Bus.BroadcastMessage(TAG_TestMsg_Parent, KillMessage);
	TestEqual(TEXT("wrong type not delivered"), DamageListenerCount, 0);

	// The bad broadcast must not have damaged the channel: a proper damage
	// message still reaches the listener.
	FCombatDamageMessage DamageMessage;
	Bus.BroadcastMessage(TAG_TestMsg_Parent, DamageMessage);
	TestEqual(TEXT("still delivers after mismatch"), DamageListenerCount, 1);

	Handle.Unregister();
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlobalMessageUnregisterMidDispatch,
	"SimCore.GlobalMessages.UnregisterMidDispatch",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);
bool FGlobalMessageUnregisterMidDispatch::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("world"), World);
	if (!World)
	{
		return false;
	}

	if (!UGlobalMessageSubsystem::HasInstance(World))
	{
		AddWarning(TEXT("No GlobalMessageSubsystem in this world; delivery covered by the -game headless suite."));
		World->DestroyWorld(false);
		return true;
	}

	UGlobalMessageSubsystem& Bus = UGlobalMessageSubsystem::Get(World);

	int32 ACount = 0;
	int32 BCount = 0;
	FMessageListenerHandle HandleB;
	FMessageListenerHandle HandleA = Bus.RegisterListener<FCombatDamageMessage>(
		TAG_TestMsg_Parent, [&ACount, &HandleB](FGameplayTag, const FCombatDamageMessage&) {
			++ACount;
			HandleB.Unregister(); // listener A removes listener B mid-dispatch
		});
	HandleB = Bus.RegisterListener<FCombatDamageMessage>(
		TAG_TestMsg_Parent, [&BCount](FGameplayTag, const FCombatDamageMessage&) { ++BCount; });

	// The dispatch iterates a copy, so B still hears the in-flight broadcast.
	FCombatDamageMessage Message;
	Bus.BroadcastMessage(TAG_TestMsg_Parent, Message);
	TestEqual(TEXT("A fired once"), ACount, 1);
	TestEqual(TEXT("B fired in copied dispatch"), BCount, 1);

	// Next broadcast only reaches A.
	Bus.BroadcastMessage(TAG_TestMsg_Parent, Message);
	TestEqual(TEXT("A fired twice"), ACount, 2);
	TestEqual(TEXT("B silent after unregister"), BCount, 1);

	HandleA.Unregister();
	World->DestroyWorld(false);
	return true;
}
