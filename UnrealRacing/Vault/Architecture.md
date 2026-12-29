# Architecture

**The simulation knows nothing about Unreal.** `Source/ApexGT/Core` is plain C++17 in SI units. The same files run in the tests, the browser preview and the game.

| Core file | Job |
|---|---|
| `ApexTire.h` | Tyre force model |
| `ApexVehicle.h` | Suspension, drivetrain, aero, assists |
| `ApexTrack.h` | Circuits, racing line, ground surface |
| `ApexDriver.h` | Racing AI and lap rules |
| `ApexStreet.h` | Police, drift score |
| `ApexGarage.h` | Cars on sale, customisation options, upgrades |
| `ApexShowroom.h` | The garage room |
| `ApexCabin.h` | Car interiors |
| `ApexAvatar.h` | People: outfits, clothes shop rules, body parts, poses |
| `ApexHub.h` | Tidewater Row: the place, walking, mini-games |
| `ApexGame.h` | One whole event (`Session`) |
| `ApexMesh.h` | All geometry |
| `ApexSynth.h` | Engine, tyre, wind and siren sound |

| Unreal file (`Private/`) | Job |
|---|---|
| `ApexGameMode` | Input, menus, session, saving |
| `ApexCar` | Rigid body, visuals, cameras |
| `ApexWorld` | Circuit, sky, lamps, smoke, skid marks, baking |
| `ApexHubScene` | The hub, everyone in it, and its camera |
| `ApexHUD` | On-screen display |
| `ApexEngineAudio` | Plays the synth |
| `ApexBridge` | Metres to centimetres, meshes, materials |

## One frame

1. Read each car's position and velocity from Chaos.
2. `Session::think` applies rules, AI and police.
3. `Vehicle::advance` simulates the car in roughly 1 ms steps.
4. The change in velocity goes back to Chaos as an acceleration.
5. Chaos resolves collisions. Hits return through `Session::onImpact`.

Chaos gravity is off on the cars, because the core already includes it.

## Traps

- Core triangles wind the opposite way to Unreal's. `ApexBridge` flips them.
- `Mat` in `ApexMesh.h` and `Looks` in `ApexBridge.cpp` share one order.
- After changing geometry, bake again. Baked meshes replace live ones.
