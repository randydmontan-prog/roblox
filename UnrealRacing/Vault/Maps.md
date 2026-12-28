# Maps

All three are original designs.

| Map | Length | Character |
|---|---|---|
| Apex Ridge | 4.17 km | Flowing countryside, clear day |
| Palmera Bay | 3.35 km | Neon beach city at dusk, right-angle streets |
| Red Mesa | 4.62 km | Fast desert canyon, golden hour |

## Add a map

1. In `ApexTrack.h`, add a builder like the existing ones and a `case` in `Track::make`.
2. Raise `kMapCount`.
3. Set its light, fog and theme in `info`.
4. Add it to the loop in `bake()` in `apex_build_materials.py`, and to `MAPS` in `WebPreview/game.js`.
5. Run `Tests/run_tests.sh`: it checks that the loop closes, the AI can lap it and nothing floats.
6. Bake again.
