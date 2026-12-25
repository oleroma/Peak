# Visual bar

25 December 2026. Replaces the look and motion parts of quality-bar.md. Olex, 07:33 UTC, about build 7c2e1a8: "game looks like shit,
animations shit, human modela shit, environment shit".

Review 12 passed that build because it only looked for faults from a list. That was the wrong question. From now on the first
question is: **shown for three seconds next to a real photo of the same thing, is it clear at once which is the game?** If yes, it
fails, whatever the list says.

## Why it looks fake, most important first

Measured in the code at caf4c0a, or seen in the pictures of 7c2e1a8.

| # | Cause | Evidence | Owner |
|---|---|---|---|
| 1 | No bounced light. The High level, which the RTX 5060 gets, has Lumen off; one even sky light of 4.1 stands in for it. Only the 4 nearest lamps throw shadows. Things do not sit on their floors, and ceilings and corners have one tone. | Core/Quality.h | Light |
| 2 | No motion from people at all. No clip, no physics: every bone comes from formulas in Gait.h. | no animation or physics class in Source/Peak | Animations |
| 3 | The places are bare boxes. 16,950 of 28,230 boxes are drawn as plain boxes. 58 % of their area is two kinds of concrete, 73 % with drywall. Rooms have one flat wall next to another, without skirting, pipes, sockets, stains or things lying about. | count over CityLayout | Rooms, Streets |
| 4 | Nothing has happened to the surfaces. The game has no decals except its own hits and blood: no soot over fires, no water runs under windows, no posters, no tyre marks, no dust in corners. | no decal in Source/Peak | Rooms, Streets |
| 5 | One guard, copied. Every guard is the same mesh of 29,295 triangles. Mask, sleeves and trousers are smooth tubes; pouches look painted on; fingers look like sausages; no strap hangs, no cloth folds where a joint bends. | Assets/Built/People/Crew | People |
| 6 | Vehicles are toys. The only cars have 32 x 32 normal maps and flat rims; bus, van and lorry are generated shapes. | Assets/Built/Props/Car* | Streets |

## What passes

### Light (Light the city like Cloverfield)
- V1 Lumen, or as good a bounced light, on what the 5060 gets by itself. Epic's budget for 60 fps at 1080p is about 4 ms.
- V2 Every lamp that lights what you look at throws a shadow. No table, chair or person without a dark contact line at the floor.
- V3 In a room with one lamp, the wall opposite is lit by the floor's colour, and a corner is darker than the wall beside it.
- V4 Bright windows and lamps have a shape inside: no pure white rectangles.
- V5 New frame limits, for maximum graphics: 5060 at least 60 fps in the worst 1 % of a five-man fight at 1080p. The 780M keeps
  its own low level, at least 60 likewise. This replaces 144 / 100 for the 5060.

### Motion (Make animations move like real people)
- M1 Walk, run, start, stop, turn, reload, hit and fall come from captured people. CMU's library allows any use and is on GitHub.
- M2 A standing guard is alive. Today, from 0.6 s after he stops, his picture changes no more from frame to frame than that of a
  corpse (1.0 to 2.1 against 0.6 to 1.7 grey levels, both noise). Breath, weight from one leg to the other, small gun and head moves.
- M3 A start has a push and a lean before the first full stride; a stop takes at least two braking steps with the hips behind the feet.
  Today a standing guard is in full stride 0.3 s later and stops upright.
- M4 Chest and hips turn against each other in a run, and the gun moves with the chest. Today the upper body is one stiff piece.
- M5 A shot man folds where he is hit, knees and hips give way one after the other, and he comes to rest on the ground he lands on:
  kerb, stairs, wall. Today he tips over with straight legs in about 1 s.
- M6 Feet do not slide: under 2 cm while a foot carries weight. The stock stays in the shoulder (stock.py).
- M7 Two guards doing the same thing at the same time do not look the same.

### People (Replace blocks with realistic models)
- P1 At 2 m, in the game's own light: weave in the cloth, folds at elbow, armpit, crotch and knee, seams with thickness.
- P2 Gear has volume and hangs: pouches with flaps, straps with buckles, a sling, cables, a radio.
- P3 Eyes and skin where they show. Gloves with seams and creased knuckles, and fingers that taper.
- P4 At least four guards you can tell apart at 10 m: build, head gear, vest, colours, wear.
- P5 Next to a photo of a real unit, the outline at 20 m is the same kind of outline.

### Rooms (Make rooms and interiors look real)
- R1 Every room answers: who lived or worked here, and what were they doing ten minutes ago?
- R2 Standing anywhere, no more than a quarter of the picture is empty wall, floor or ceiling without a detail.
- R3 Every wall meets floor and ceiling with something: skirting, a joint, a shadow gap, broken plaster. No razor edges.
- R4 At least five kinds of small things in every room that nobody placed in rows. No books, plates or chairs in a perfect grid.
- R5 Dirt where dirt gathers and wear where hands and feet go. The same wall texture does not show its repeat.
- R6 512 texture pixels per metre or more on everything within reach. That is what Siege used on every surface.

### Streets and towers (Make streets and towers look real)
- S1 Real vehicles, with reflections in the paint, glass with thickness, tyres that bulge, number plates, dirt.
- S2 Fronts with depth: window reveals, gutters, cables, signs, air units, curtains. Not two houses alike side by side.
- S3 Road with cracks, patches, tyre marks, drains and litter. Wet where water runs to, not in blots.
- S4 Broken concrete shows aggregate, bent bars, dust and hanging pieces, and lies as if it had fallen.
- S5 The view down the street has three depths: something close, the fight, the burning city behind haze.

## How a picture is judged

1. It comes with one real photo of the same thing, chosen before the work, beside it at the same size.
2. The three seconds. Then the numbers above.
3. A picture from Blender can only fail. A pass needs the game's own picture, in the game's own light, at the height of a player's eye.
4. One great picture proves little: three places chosen by the critic, not by the maker.

## Sources

- 512 pixels per metre, materials in layers: [MCV on the walls of Siege](https://mcvuk.com/development-news/breaking-down-the-right-walls-ubisoft-montreal-on-texturing-rainbow-six-sieges-destructible-world)
- Lumen's budget: [Epic's Lumen performance guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-performance-guide-for-unreal-engine)
- Captured motion: [CMU library as BVH](https://github.com/meshula/cmu-mocap), terms in its READMEFIRST.txt

## Order for the outdoors (25 December, 12:33 UTC)

Olex, 08:15 UTC: "We working now only one overall shape, you do t need scanned surfaces yet". So outdoor pictures are judged first on outline, size, proportion and layout beside a real photo. Points about surfaces, wetness and litter stay open, but don't fail a shape picture. They count again when surfaces are the topic.
