// The combat world: registry of trackable combatants plus the relative-
// geometry track service. Equivalent of FreeFalcon's sim entity list + target
// list maintenance (UpdateTargetList, SIMLIB\Simobj_new.cpp:395-600) and
// CalcRelGeom — but computed observer-pair-wide on a fixed cadence instead of
// per-brain, since in M0 every combatant is a potential observer.
//
// Tick (game thread): prune stale registrations -> every
// combat.GeometryIntervalSec seconds recompute all observer x target tracks.
// Queries are free: consumers read the latest snapshot. Runtime budget
// (roadmap WS0): 32x32 pairs < 0.3 ms; zero allocations per tick (fixed-size
// track buffers, no per-frame containers).

#pragma once

#include "Combatant/CombatTrack.h"
#include "Combatant/CombatTypes.h"
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CombatWorldSubsystem.generated.h"

class UCombatantComponent;

UCLASS()
class SIMCORE_API UCombatWorldSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	//~ Begin USubsystem
	virtual void Deinitialize() override;
	//~ End USubsystem

	//~ Begin UTickableWorldSubsystem
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UCombatWorldSubsystem, STATGROUP_Tickables); }
	//~ End UTickableWorldSubsystem

	/** Find the subsystem for a world, or nullptr outside gameplay worlds. */
	static UCombatWorldSubsystem* Get(const UObject* WorldContext);

	//~ Registry (called by UCombatantComponent; public for test rigs)
	FCombatantId RegisterCombatant(UCombatantComponent* Combatant);
	void UnregisterCombatant(UCombatantComponent* Combatant);

	/** Snapshot of all registered combatants (dead ones included; filter with IsAlive). */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void GetCombatants(TArray<UCombatantComponent*>& OutCombatants) const;

	UFUNCTION(BlueprintPure, Category = "Combat")
	UCombatantComponent* FindCombatant(FCombatantId Id) const;

	UFUNCTION(BlueprintPure, Category = "Combat")
	int32 GetCombatantCount() const { return Combatants.Num(); }

	//~ Tracks
	/** Latest geometry of every other combatant as seen by `ObserverId`.
	 *  Sorted by target id for deterministic iteration; excludes dead targets
	 *  (they drop out of the list like FreeFalcon's exploding entities). */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void GetTracks(FCombatantId ObserverId, TArray<FCombatTrack>& OutTracks) const;

	/** Convenience for one specific target; invalid (all-zero) track when the
	 *  target is not currently tracked (dead or unregistered). */
	UFUNCTION(BlueprintPure, Category = "Combat")
	FCombatTrack FindTrack(FCombatantId ObserverId, FCombatantId TargetId) const;

	/** Force an immediate track refresh (test harness; normally the cadence tick covers this). */
	void RecomputeTracksNow();

	//~ Self test (roadmap M0 exit criteria)
	/** Spawns transient test actors, validates geometry + closure + the
	 *  damage/kill message flow, logs PASS/FAIL per case, and returns the
	 *  number of failures (0 = clean). Console: Combat.GeometrySelfTest */
	int32 RunGeometrySelfTest();

private:
	void RecomputeTracks();

	/** Weak registry: membership never extends an actor's lifetime. */
	TArray<TWeakObjectPtr<UCombatantComponent>> Combatants;

	/** Latest tracks per observer, rebuilt each cadence tick. */
	TMap<FCombatantId, TArray<FCombatTrack>> TracksByObserver;

	/** Reusable compute buffer: tracks are built here then swapped in, so the
	 *  cadence tick does not allocate. */
	TArray<FCombatTrack> TrackBuildBuffer;

	float SecondsUntilGeometryUpdate = 0.f;
	int32 NextCombatantIdValue = 1;
};
