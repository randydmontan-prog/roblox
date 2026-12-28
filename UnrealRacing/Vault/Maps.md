# Maps

All three are original designs.

| Map | Length | Character |
|---|---|---|
| Apex Ridge | 4.17 km | Flowing countryside, clear day |
| Palmera Bay | 3.35 km | Beach-city avenues in the last hour of sun, right-angle streets |
| Red Mesa | 4.62 km | Fast desert canyon, golden hour |

## Add a map

1. In `ApexTrack.h`, add a builder like the existing ones and a `case` in `Track::make`.
2. Raise `kMapCount`.
3. Set its light, fog and theme in `info`.
4. Add it to the loop in `bake()` in `apex_build_materials.py`, and to `MAPS` in `WebPreview/game.js`.
5. Run `Tests/run_tests.sh`: it checks that the loop closes, the AI can lap it and nothing floats.
6. Bake again.

## Palmera Bay streets

An original city. `ApexCity.h` holds the building kit: brick, stone, stucco and concrete-frame styles, with recessed windows, walk-in-depth shop rooms, cornices, balconies and fire escapes. `TrackMesh::city` places them in terraces along the circuit, broken by side streets with crossings and signals.

- Hidden walls stand on the kerb line, behind the bollards. Collision is unchanged.
- `crossings()` decides where side streets meet the circuit; paint, trees and furniture all keep clear of them.
- Everything around the circuit must stay under 700,000 triangles (`Tests/mesh_tests.inl`).

Top: before and after from the start line. Bottom: the new streets. Browser preview, not Unreal.

![[palmera-bay.jpg]]

![[audit-update.jpg]]
