# Verification

**Tested here:** the core. `Tests/run_tests.sh` covers tyres, car performance, rules, police, audio and geometry, then runs AI laps, eight-car races and all four modes on all three maps. The browser preview runs the same core.

**Not tested:** anything in `Source/ApexGT/Private` or `Content/Python` inside Unreal. No Unreal install was available when it was written. The C++ was checked only against hand-written stand-in headers, which catches typing mistakes but not wrong assumptions about the engine.

Expect a few fixes on the first build. Most likely places:

- Property or function names in `ApexWorld.cpp` (sky, fog, post process) and `ApexBridge.cpp` (mesh building).
- Node and property names in `apex_build_materials.py`.

Then check by driving: cars rest on their wheels, walls are solid, sound plays, and the materials are not grey.
