// A watch handle for one named signal on an ISignalBus. The bus provider
// calls Refresh() once per tick (after its values are updated); the receiver
// broadcasts only when the float actually changed, so widget-scale consumers
// get change-detected push without polling. An optional ChangeTolerance
// deadband (0 = exact compare) filters ULP-scale jitter on noisy simulator
// channels: broadcasts fire only when the value moved more than the
// tolerance since the last broadcast, and the stored value snaps on
// broadcast. Handles are plain UObjects owned by their callers (a Blueprint
// UPROPERTY variable or an async proxy); the bus tracks them weakly and
// prunes dead ones, so dropping the handle on the consumer side is enough to
// disconnect.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "SignalReceiver.generated.h"

/** Fired when the watched signal's value changed between bus refreshes. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSignalValueChanged, float, NewValue);

UCLASS(BlueprintType)
class SIMCORE_API USignalReceiver : public UObject
{
	GENERATED_BODY()

public:
	/** Name of the watched signal. */
	UPROPERTY(BlueprintReadOnly, Category = "Signals")
	FName SignalName;

	/** Last value seen from the bus (the value at creation time until the
	 *  first refresh). */
	UFUNCTION(BlueprintPure, Category = "Signals")
	float GetSignalValue() const { return CurrentValue; }

	/** Change tolerance for OnSignalValueChanged: 0 (default) broadcasts on
	 *  any exact difference; > 0 broadcasts only when the value moved more
	 *  than this since the last broadcast (deadband for jittery simulator
	 *  channels). GetSignalValue snaps to the new value only on broadcast. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signals")
	float ChangeTolerance = 0.f;

	/** Set the deadband; clamped at 0 (exact compare). */
	UFUNCTION(BlueprintCallable, Category = "Signals")
	void SetChangeTolerance(float Tolerance) { ChangeTolerance = FMath::Max(Tolerance, 0.f); }

	/** Fired when the watched signal's value changed between bus refreshes. */
	UPROPERTY(BlueprintAssignable, Category = "Signals")
	FOnSignalValueChanged OnSignalValueChanged;

	/** The bus this receiver watches (weak: the bus may die first). */
	UFUNCTION(BlueprintPure, Category = "Signals")
	UObject* GetBus() const { return BusOwner.Get(); }

	/** Bind the handle to its bus. Called by the creating bus. */
	void Init(FName InSignalName, UObject* InBus, float InitialValue)
	{
		SignalName = InSignalName;
		BusOwner = InBus;
		CurrentValue = InitialValue;
	}

	/** Poll the bus for the current value and broadcast on change. Called by
	 *  the bus provider once per tick; subclasses override to use a faster
	 *  resolution path (see UJSBPropertyHandle). */
	virtual void Refresh();

protected:
	/** Bus object implementing ISignalBus; resolution goes through the
	 *  interface so any provider works. */
	TWeakObjectPtr<UObject> BusOwner;

	float CurrentValue = 0.f;
};
