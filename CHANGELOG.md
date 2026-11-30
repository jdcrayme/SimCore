# Changelog

## 1.1 (2025-11)

### Fixed

- **Transmitters now watch the signal they drive, as advertised.**
  `USignalBusComponent::CreateSignalTransmitter` registers the handle for the
  post-flush refresh, so external writes to the driven signal (arbiter
  overrides, competing writers) broadcast through the transmitter's
  `OnSignalValueChanged`. Own queued writes stay silent: flush runs before
  refresh and the read-back matches. Previously the advertised
  "echoes of command values" capability never fired in the reference
  provider.
- **`UListenForSignalChange` no longer leaks when its consumer dies.**
  After a broadcast, the proxy now self-destructs when `OnUpdate` is no
  longer bound (consumer Blueprint destroyed), mirroring
  `UAsyncAction_ListenForMessage::HandleMessageReceived`. Previously the
  proxy stayed registered with the game instance forever, running its
  2-second validity timer and refreshing a receiver that broadcast to
  nobody.

### Added

- **Blueprint-exposed `UCombatWorldSubsystem::GetTracks`.** The one track
  query missing a `UFUNCTION` is now `BlueprintCallable`, so HUD
  Blueprints can enumerate an observer's whole track list, matching
  `FindTrack`/`GetCombatants`.
- **Optional deadband (change tolerance) on receivers.**
  `USignalReceiver::ChangeTolerance` / `SetChangeTolerance` (plus a
  `ChangeTolerance` pin on the `ListenForSignalChange` node): 0 (default)
  keeps exact-compare broadcasts; a positive tolerance only broadcasts when
  the value moved more than the tolerance since the last broadcast, with
  the stored value snapping on broadcast. Filters ULP-scale jitter on noisy
  simulator channels (JSBSim property trees and the like).
- **Repo hygiene:** MIT `LICENSE`, this `CHANGELOG.md`, dead `docs/`
  references removed from `SimCore.h` and the `.uplugin` description,
  plugin version bumped to 1.1, README points at license/changelog.
  New regression tests: `SimCore.SignalBus.TransmitterWatchesExternalWrites`,
  `SimCore.SignalBus.ReceiverDeadband`,
  `SimCore.SignalBus.ListenForSignalChangeDeadband`.

### Notes

- The transmitter watch semantics are pinned by tests: own writes silent,
  external writes (interface `SetSignalValue` and later-flushing
  transmitters) broadcast the final value to earlier transmitters.
- The deadband is deliberately consumer-side (set on the handle after
  creation, or through the async node pin) so the `ISignalBus` interface
  surface and existing implementors (JSBSim movement component) are
  unchanged.
