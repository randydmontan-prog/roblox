# Neon Redline

An original street racer for Unreal Engine 5.9: three circuits, seven original cars, a customisation garage, four event types, police, nitrous, drift scoring and upgrades.

**Status:** the simulation, AI, rules and geometry are tested. The Unreal layer is written but has never been compiled in Unreal, so expect some fixes on the first build. See `Vault/Verification.md`.

## Open it

On Windows, double-click **`Install and Play.bat`**. It installs Visual Studio's C++ tools and the Epic launcher, builds the game, bakes the maps, tests the frame rate, picks a graphics preset and starts the game. You only sign in to Epic and press Install for Unreal Engine 5.9; the script waits. If something fails, the errors are copied to your clipboard.

Allow roughly 150 GB of free space. Manual steps and controls: `Vault/Setup.md`.

## Bake

The first editor launch bakes the maps into `/Game/Generated`, which Nanite and Lumen need. Repeat it after changing geometry: *Tools > Execute Python Script > `Content/Python/apex_build_materials.py`*.

## Without Unreal

- `Tests/run_tests.sh` checks the simulation.
- `WebPreview/build.sh` rebuilds the browser preview (needs Emscripten).

`Vault/` is an Obsidian vault with the design notes and sources.
