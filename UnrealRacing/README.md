# Neon Redline

An original street racer for Unreal Engine 5.9: three circuits, four event types, police, nitrous, drift scoring and upgrades.

**Status:** the simulation, AI, rules and geometry are tested. The Unreal layer is written but has never been compiled in Unreal, so expect some fixes on the first build. See `Vault/Verification.md`.

## Open it

Install Unreal Engine 5.9 (Epic Games Launcher) and Visual Studio 2022 17.14 or newer with the C++ game workload. Then double-click `ApexGT.uproject`, let it build, wait for the first-run script, and press Play. Steps and controls: `Vault/Setup.md`.

## Bake

The first editor launch bakes the maps into `/Game/Generated`, which Nanite and Lumen need. Repeat it after changing geometry: *Tools > Execute Python Script > `Content/Python/apex_build_materials.py`*.

## Without Unreal

- `Tests/run_tests.sh` checks the simulation.
- `WebPreview/build.sh` rebuilds the browser preview (needs Emscripten).

`Vault/` is an Obsidian vault with the design notes and sources.
