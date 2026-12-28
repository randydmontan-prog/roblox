# Graphics and performance

Target: RTX 5050, 1080p, 60 fps. **Not yet measured in Unreal.** The presets are a starting point.

## Presets (menu > Graphics)

| | Performance | Balanced | Quality |
|---|---|---|---|
| Lumen light and reflections | Medium | High | Epic |
| Shadows, foliage, effects | Medium | High | Epic |
| Render scale, then TSR | 58% | 67% | 80% |
| Volumetric fog | Off | On | On |

Epic's Lumen guide names *High* as the level for 60 fps on consoles. Lumen uses software tracing here because Epic found it cheaper when Fortnite needed 60 fps. The values are in `AApexGameMode::ApplyGraphics`.

## Measure it

**Automatic:** `Install and Play.bat` does this. The game drives itself on Apex Ridge, starting at Quality and stepping down until 95% of frames take 16.7 ms or less, then saves that preset. Results are in `Saved/Benchmark.txt`. To repeat it, run `Tools\setup_windows.ps1 -Benchmark`.

**By hand:**

1. Bake first (see [[Setup]]). Live geometry is slower and has no Nanite.
2. Editor numbers are pessimistic. Use *Platforms > Windows > Package Project*, or *Play > Standalone Game*.
3. Turn on *Frame rate readout* in the menu, choose Balanced, and drive a lap of Apex Ridge with 7 opponents.
4. Open the console and type `stat unit`. The budget is 16.7 ms.
   - **GPU highest:** type `stat gpu` and use the table below.
   - **Game highest:** reduce opponents.
   - **Draw highest:** check the bake finished.

| Expensive in `stat gpu` | Try, in this order |
|---|---|
| Lumen | `sg.GlobalIlluminationQuality 1`, `sg.ReflectionQuality 1` |
| Shadow Depths | `sg.ShadowQuality 1` |
| Base Pass, Nanite | `sg.FoliageQuality 1` |
| Volumetric Cloud or Fog | `r.VolumetricFog 0` |
| Everything | `r.ScreenPercentage 58` |

Put the winning values into the Balanced column.

To test hardware ray tracing: *Project Settings > Rendering > Support Hardware Ray Tracing* on, restart, then *Use Hardware Ray Tracing when available*. Compare `stat gpu` before keeping it.

## Check by eye after baking

- *View Mode > Nanite Visualization > Overview*: scenery and trees coloured, cars and roads not.
- *View Mode > Lumen > Lumen Scene*: buildings and terrain present, not black.
- Trees keep full crowns in the distance. If they thin out, turn on *Preserve Area* on `SM_Plant0` to `SM_Plant7`.

## Assets

**Installed** from Poly Haven, CC0, free: Boulder 01, Rock Face 03, Forest Ground 04. Credits and changes are in `Content/CREDITS.md`; `Tools/import_polyhaven.py` rebuilds them from the downloads.

**Not installed**, because Fab needs your Epic sign-in:

| Asset | Licence and cost | Use |
|---|---|---|
| [Megaplants: Black Alder](https://forums.unrealengine.com/t/quixel-megaplants-megaplants-black-alder/2674606) | Check both on Fab | Hero trees near the road. Uses experimental Nanite Foliage |
| [Megaplants: European Ash](https://forums.unrealengine.com/t/quixel-megaplants-megaplants-european-ash/2883796) | Check both on Fab | Second species |

Use one or two tree species, not many: matching light and colour matters more than variety.

**Ground texture swap:** save the colour and normal maps over `Content/Textures/T_Grass_C.jpg` and `T_Grass_N.jpg`, choosing the DirectX normal map only if bumps look inverted, then run the build script.

**Tree swap:** in the Content Browser open `/Game/Generated/Meshes`. Do not edit `SM_Plant0`; it is rebuilt by each bake. Point `SharedPath` in `ApexBridge.cpp` at your asset instead, or ask for it to be wired in.

## Undo

The visual pass is one commit. `git revert` it to return to the earlier look; physics and rules are separate files and were not changed.

## Sources

- [Lumen Performance Guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-performance-guide-for-unreal-engine)
- [Lumen in Fortnite](https://www.unrealengine.com/tech-blog/lumen-brings-real-time-global-illumination-to-fortnite-battle-royale-chapter-4?lang=en)
- [Poly Haven licence](https://polyhaven.com/faq)

## Before and after

Left: before. Right: after. Browser preview from the same viewpoints, not Unreal.

![[before-after.jpg]]
