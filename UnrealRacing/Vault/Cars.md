# Cars and garage

Seven cars. Each takes its layout, proportions and character from a kind of real sports car. The bodywork, names, lamps and badge are this game's own, so nothing here is a licensed car or a copy of one.

| Car | Looked to for layout and character | In the game |
| --- | --- | --- |
| Corriva GT | Front-engined GT racers, such as the AMG GT and Aston Martin Vantage | Balanced, stable |
| Pikelet RS | Turbo hot hatches, such as the Civic Type R and Golf R | Light, slowest in a straight line, best in tight corners |
| Morrow 8 | V8 muscle, such as the Mustang and Challenger | Heavy, most power, least grip |
| Ostrel S | Sports saloons, such as the BMW M3 and Giulia Quadrifoglio | Quick everywhere; also the police car |
| Zephra | Mid-engined supercars, such as the Huracán and Ferrari 296 | Fastest, sharpest |
| Kestrine R | Rear-engined coupes, such as the Porsche 911 | Light, good grip |
| Sorano Z | Straight-six coupes, such as the Toyota Supra | Strong mid-range |

The makes are named only as references. The numbers in `ApexGarage.h` are tuned for close racing, not copied from brochures. All cars share one wheelbase, track and suspension; mass, power, grip and drag differ.

## Changing things

- Stats, options, colours and names: `Core/ApexGarage.h`. Both the browser preview and Unreal read their menus from here.
- Shapes: `CarMesh::shape()` in `Core/ApexMesh.h`. Each car is a set of curves from nose to tail.
- To add a car: raise `kCarModels`, add a row to `carModel()` and a `Shape`, then run the tests.
- The garage room: `Core/ApexShowroom.h`, an old boathouse turned workshop.

## In Unreal

Choose **Garage** in the main menu. Up and down pick a row, left and right change it, Enter buys an upgrade, Esc goes back. Run `apex_build_materials.py` again after updating: it bakes the new cars, wings, kits, wheels and the room, and adds the paint-finish and window-tint settings.

![[cars-and-garage.jpg]]

## How they differ to drive

Grip at each axle, resistance to rotating and gearing vary per car (`CarModel` in `ApexGarage.h`), on top of mass, power and drag. The Pikelet and Kestrine are planted at the rear, the Morrow breaks loose first, and the Zephra changes direction fastest.

Engine voices (`CarSynth::voice`): burbling V8 (Corriva, Morrow), turbo four (Pikelet), turbo straight six (Ostrel, Sorano), flat-plane V8 (Zephra), flat six (Kestrine). Each has its own firing order, exhaust colour and redline.
