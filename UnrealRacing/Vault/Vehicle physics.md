# Vehicle physics

Pacejka-style tyres with load sensitivity, combined slip, relaxation length and temperature; spring, damper and anti-roll suspension; engine, clutch, gearbox and limited-slip differential; downforce, drag and slipstream.

## Measured by the tests

| Test | Result |
|---|---|
| 0 to 100 km/h | 3.6 s |
| 0 to 200 km/h | 10.3 s |
| Top speed | 278 km/h |
| 200 to 0 km/h | 92 m |
| Cornering at 80 km/h | 1.39 g |
| Cornering at 200 km/h | 1.80 g |

These are in the range expected of a GT3-type car. They are not matched to one real car.

## Tuning

Change `VehicleParams` in `ApexVehicle.h`, then run `Tests/run_tests.sh`.

- Pushes wide: soften the front anti-roll bar or add front downforce.
- Spins on power: soften the rear bar, or raise traction control.
- *Street* handling adds grip and holdable drifts. *Simulation* removes both.
