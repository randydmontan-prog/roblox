# Setup

**Quick way:** double-click `Install and Play.bat` in `UnrealRacing/`. The steps below do the same by hand.

1. Install the **Epic Games Launcher** and sign in. Under *Unreal Engine > Library*, install **5.9**.
2. Install **Visual Studio 2022** (17.14 or newer) with *Desktop development with C++* and *Game development with C++*.
3. Get this repository and open `UnrealRacing/`.
4. Right-click `ApexGT.uproject` > *Generate Visual Studio project files*.
5. Double-click `ApexGT.uproject` and accept the offer to build. If the build fails, open the `.sln` and build *Development Editor* to see the messages.
6. On first open, a script imports the textures, builds the materials and bakes the maps. Wait for "materials and maps are ready" in the Output Log. To repeat it: *Tools > Execute Python Script > `Content/Python/apex_build_materials.py`*.
7. Press **Play**.

## Hardware

Needs DirectX 12 and Shader Model 6. The *Balanced* graphics preset is meant for an RTX 5050 at 1080p. See [[Graphics and performance]].

## Controls

| Action | Keyboard | Gamepad |
|---|---|---|
| Steer | A D or arrows | Left stick |
| Throttle, brake and reverse | W S or arrows | Triggers |
| Handbrake | Space | A |
| Nitrous | Shift | B |
| Shift up, down | E, Q | Shoulders |
| Camera | C | X |
| Reset to road | R | Y |
| Pause | Esc or P | Menu |

In the garage, C or X sits inside the car. On foot, see [[Hub]].

In the editor, Esc ends Play; use P to pause.
