# Hub: Tidewater Row

A quay you can walk around between events. Open it from **Hub** in the main menu. It is single player: the other people are scenery.

| Place | What you do there |
| --- | --- |
| Threadline | Try on and buy tops, bottoms, shoes, hats and glasses. Trying on is free and colours are free. Anything not bought is handed back when you leave. |
| Clean Cut | Build, skin, hair, hair colour, beard. All free. |
| Night Shift Coffee | A drink adds 10, 15 or 25% to what the next event pays. One drink at a time. |
| Replay Arcade | Reaction lights: $25 a go, up to $250 back. |
| Quay Court | Five throws at the hoop: $25 a go, $20 a basket, $100 extra for all five. |
| Garage | Your car is parked at the door. Opens the garage and comes back here. |
| Race board | Pick a map and an event, then drive. |

Cash, clothes, outfit and the drink are saved.

## Controls

| Action | Keyboard and mouse | Gamepad | Touch |
| --- | --- | --- | --- |
| Walk | W A S D or arrows | Left stick | Left side of the screen |
| Run | Shift | Right trigger | Push further |
| Look | Mouse (drag in the browser) | Right stick | Right side |
| Use a shop | E | A | Tap the prompt |
| Leave | Esc | B | Done, Menu |
| Wave, dance, cheer | 1, 2, 3 | D-pad (Unreal only) | Buttons |

## Where it lives

- `Core/ApexAvatar.h`: what a person looks like. `Outfit` is the list of options, `Wardrobe` is ownership and prices, `Avatar` builds 13 rigid parts and poses them.
- `Core/ApexHub.h`: the place itself, solid blocks, walking, camera, drinks and both mini-games.
- `Private/ApexHubScene`: shows all that in Unreal. `ApexGameMode::HubInput` reads the controls.

![[avatar.jpg]]

**How clothes get their detail:** each garment has a `Fold` function (metres outwards at a height and angle) that the mesh, seams, stitches and pockets all follow. `shadeCreases` then darkens valleys and overlaps into vertex colour red, and puts denim fade into green.

**To add a garment:** add its name to the enum and to `choiceName`, raise the count in `choices`, give it a price in `Wardrobe::price`, and shape it in `Avatar::part`. Both versions of the game list it by themselves. Append new garments at the end, because saves store the position in the list.

**Walking:** the planted foot moves back exactly as fast as the body moves on, and the hip and knee are solved from it, so feet do not slide. A test measures this.

## Limits

- People are jointed from rigid parts, not a skinned skeleton. Elbows and knees overlap rather than stretch, and faces do not move.
- In Unreal, `M_Skin` lets light through and `M_Cloth` draws knit, weave, leather, shell, fleece or hair, chosen by `Outfit::fabric`. Neither has been compiled in the editor yet. Epic's *Subsurface Profile* and a strand groom would still beat them up close.
- The player is about 200,000 triangles; people in the background are built from the same code at 60 % density and shelf stock at 36 % (`Avatar::density`).
- For film-quality people, use MetaHuman (free with Unreal) and keep `Outfit` and `Wardrobe` for the shop rules.

![[hub.jpg]]
