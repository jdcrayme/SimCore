# SimCore dev repo

Dev repo for the SimCore plugin: combat domain core (combatant
registry, relative-geometry tracks, combat event messages, damage/kill
model). Renamed from CombatCore during the 2025-11 repo split.

## Layout

- `Plugins/SimCore/` - the plugin. This folder is the distributable that
  consumer projects (SimFramework) sync in; keep it free of project- or
  machine-specific code and of tests.
- `Source/SimCoreDev/` - dev host module. Automation tests live here
  (DevTest), never inside the plugin.

## Build & test

```bash
"E:\Unreal\UE_5.8\Engine\Build\BatchFiles\Build.bat" SimCoreDevEditor Win64 Development \
  -project="E:\Unreal\Unreal Projects\SimCore\SimCoreDev.uproject" -WaitMutex
```

Open the .uproject in the editor for interactive work; run automation
tests headless via `Tools/RunHeadlessTest.ps1` (SimCore) or the
editor's Automation tab.

## Changelog & license

Per-release notes: [CHANGELOG.md](CHANGELOG.md). License: MIT — see
[LICENSE](LICENSE).
