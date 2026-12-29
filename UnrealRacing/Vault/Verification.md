# Verification

**Tested here:** the core. `Tests/run_tests.sh` covers tyres, car performance, rules, police, audio and geometry, then runs AI laps, eight-car races and all four modes on all three maps. The browser preview runs the same core.

It also checks that every car's wheels, arches and springs follow its own wheelbase, that bodywork stays clear of the tyres, and the whole hub: buying and ownership, every garment, feet on the ground and not sliding, every shop reachable, camera inside the street, and mini-game payouts. A browser run then buys a hat, reloads, and checks that cash, hat and drink are still there.

**Not tested:** anything in `Source/ApexGT/Private` or `Content/Python` inside Unreal. No Unreal install was available when it was written. The C++ was checked only against hand-written stand-in headers, which catches typing mistakes but not wrong assumptions about the engine.

A line-by-line review against Epic's documentation then found and fixed two compile errors, a renamed Nanite property that would have stopped the bake, vertex colours stored in the wrong colour space, and a track rebuilt every menu frame. The stand-in headers now match the engine there (64-bit rounding results, `AActor` member names).

Raise `BAKE_VERSION` in `apex_build_materials.py` whenever meshes, material slots or material graphs change; the installer and the editor then rebuild older content.

Light strengths (lamps, headlights, beacons) are scaled to the maps' low sun and still need tuning by eye in the editor.

Expect a few fixes on the first build. Most likely places:

- Property or function names in `ApexWorld.cpp` (sky, fog, post process) and `ApexBridge.cpp` (mesh building).
- Node and property names in `apex_build_materials.py`.

Then check by driving: cars rest on their wheels, walls are solid, sound plays, and the materials are not grey.
