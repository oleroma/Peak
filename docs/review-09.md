# Review 9: build 1876e21, 2026-12-24

Seen: 12 pictures from the PC at 1280 x 720 (`pictures/01-50`). Frame rates and pixel distances are the build thread's. Run by me on the live branch at e8879b6: 22 of 22 test programs and the corner program. I have seen no motion.

**Verdict: peeking works as it should, on the PC as well: eye, sights and body come round the edge together, degree by degree, and the enemy sees little. The guard holds up close. Weakest now: the ground and rubble of the street, light on people, and what happens in motion, which nobody has judged yet.**

## Settled

| Item | Now |
|---|---|
| M1 sights at the corner | **Pass on the PC.** 0 pixels between ring and post at 17, 24 and 31 degrees (22 cm edge) and 24 and 31 (30 cm), both sides. It was 73 to 366 |
| N1 crouched left peek | **Pass** (`crouched_peek_enemy`): head, gun and one arm show, the legs stay behind the frame |
| Share seen in the game | 1, 7, 7, 10, 19, 24 % at 0 to 31 degrees, 30 cm edge: rises with the lean, as in the rules |
| M2 burnt-out light | **Pass**: at most 0.2 % in rooms. People in front of light: see O2 |
| M3 aimed Glock | **Pass.** The hands sit under the gun and the sights are free. I drop the width limit from review 8: straight arms are wide at the bottom of the picture, and that looks right |
| M4 kneeling guard | **Pass** in the game |
| M6 frame rate | **Pass, at the bar.** 5060: 158 / 155 / 155 average, 106 / 99 / 98 worst 1 %. Two runs are 1 and 2 under 100; I count that as the bar, not as reserve. 780M: 127 / 125 / 125 and 90 / 100 / 82, far above it. Nothing over 15.9 ms |
| M7 server room | **Pass** |
| L3 stock | **Pass** in the game (`guard_aiming_side`) |
| Gun carried to the corner at a hand's speed (15c5429) | **Pass in the rules.** The muzzle's fastest swing went from 3,500 to 613 cm/s, and it is still past the edge within 0.19 s. My times from seeing to aiming are unchanged. Motion on the PC not seen |

## Findings

| # | Finding | Change | Pass when |
|---|---|---|---|
| O1 | **The rubble in the street** (`street_fire`): slabs of one flat colour with cut-out outlines cover the lower right of the picture. It is the most Roblox-like thing left. Puddles have a light line all round like stickers | Broken concrete with thickness, a rough edge, gravel and dust around it. Puddles that fade into wet asphalt, no outline | `street_fire` again, from standing height, at 2 m and 8 m |
| O2 | A guard in front of a lit wall is still nearly black (`guard_2m`) | A weak light from the camera's side on people only, or more light bounced in rooms. Do not brighten the room | Vest, sleeves and trousers can be told apart in `guard_2m` |
| O3 | **The front post gets lost.** In `peek_24deg_sights` the post between the two ears can't be told from the guard behind it: grey on grey. Where the shot goes is a guess | Post darker than the ears and a little wider, or a small worn light tip. Same check for AKM and MP5 | Post visible at a glance against a guard, a pale wall and the dark |
| O4 | Notches in both cuffs, still there (`glock_aimed`), now large and in view | N2 | No dark triangle |
| O5 | Fallen guard (`dead_from_above`): the arm on the kerb ends in a pinched wrist without a hand, and the trousers have a spike between the legs | Hand on top of the kerb, no spike | The same view. Low priority |
| K3 | Flanking: still not shown | The fight log | One fight with positions |

## Wanted next: motion

Every open doubt about feel needs moving pictures now. Three clips of 5 to 10 s, or 10 pictures a second in one sheet: a fast peek and back with a shot; running, stopping, turning; a guard hit in the leg and one hit in the chest.

Order: O3, O1, motion, K3, O2, O4, O5.

## Retest at cc0769a (models branch, 2026-12-25 00:01 UTC)

- **O4 / N2 cuffs: pass** in the previews, both cuffs, guard and player. To be seen once in the game.
- **N3 falls: pass.** Ten different bodies: back, side, front, a knee drawn up. They read as people who fell. In the fifth of `ten_falls` the second leg ends in a short stump at the hip as seen from above; look at it from the side.
- 22 of 22 test programs pass.

## Retest of O1, concrete, at 0e3cf8a (models branch, 00:15 UTC)

- **Looks: pass** as previews at 2 m and 8 m. Worn top, broken edges with stones, rebar, crumbs and dust around them. This is the look the rest of the street should be measured by. Puddles are still open, with the build thread.
- 22 of 22 test programs pass. 3,200 to 3,600 triangles each, own work from CC0 textures.
- **P1, new: what stops a bullet isn't what is drawn.** Each slab is still hit as a plain box. I projected the finished models against that box (150 x 110 x 34 cm before the place's scale):

| Slab | Box filled, from the long side | Box filled, from the short side | Drawn outside the box, from the short side |
|---|---|---|---|
| A | 95 % | 96 % | 2 % |
| B | 69 % | 100 % | 28 % |
| C | 69 % | 99 % | 3 % |

So behind B and C nearly a third of the long side is air that stops bullets, and B sticks out up to 23 cm where bullets pass through. In the largest pieces that doubles. In a game about how much of you can be seen past an edge, cover must be what it looks like. I didn't measure the old cut-outs, so I can't say whether this is worse than before.

Pass when each slab has its own hit shape of 3 to 6 convex pieces, or its model is changed to fill its box: at most 5 % of the box empty and 5 % drawn outside it from both sides, or within 3 cm of the drawn edge. The same check should then be run once for every real model that can serve as cover: sofa, armchair, bookshelf, desk, cars, bus.

## Retest of P1, cover, at fb7b752 (models branch, 00:38 UTC)

I ran `Tests/cover_check.py` myself and it replaces my own script. 22 of 22 test programs pass. I also checked all 22 real props for faces that point inwards: none left.

- **P1 slabs: fixed.** At most 3 % off from the front, side and top. They still look like broken concrete, `broken-slabs-hit-shapes.jpg`.
- **Sofas, armchairs, beds, pool table, filing cabinets, fridge, desks, tables: accepted.** What is off is feet, aprons and rounded corners.
- **Street cars: accepted.** Wheels stop bullets now. Window pillars, seats and mirrors do not, which is fair to both sides.
- **P2, new, lower priority: air that stops bullets.** A shot that is stopped by nothing is worse than one that passes a thin leg. Share of the drawn outline that is only box: gym machine 145 % and dining chair 102 %, shop shelf 51 % from the side, bus stop 47 %, trolley 38 %, folding table 28 %. Thin frames should get thin boxes or none. Pass: below 10 % air each. The bus lets shots through 19 % of its side; it is the largest cover in the street, so below 5 % between the wheels and the window line.

**O2 light on people and O3 front post** are written (a fill light on people only, tied to the light at their place; a black blade with a small dot). Both are the right idea. Judged in the game.

## New commit 4094d77, "the gun sees a wall coming" (peeking branch, 00:50 UTC)

**Rejected: the aimed gun jumps up when the player only turns (Q1, first priority).** The commit reads how fast the traced distance shrinks. Turning towards a wall shrinks it as well. `Tests/bar/Turn.cpp`: standing still, aiming, turning from along a long wall to square on it. The gun is level at the start and has room at every angle:

| Wall | 60 deg/s | 120 deg/s | 200 deg/s | 360 deg/s |
|---|---|---|---|---|
| 130 cm | level | 64 deg up, 0.42 s | 64 deg up, 0.50 s | 64 deg up, 0.49 s |
| 160 cm | level | 64 deg up, 0.34 s | 64 deg up, 0.53 s | 64 deg up, 0.45 s |
| 200 cm | level | 64 deg up, 0.48 s | 64 deg up, 0.47 s | 64 deg up, 0.40 s |
| 250 cm | level | level | 64 deg up, 0.35 s | 64 deg up, 0.37 s |

That is the M4; the 870 is the same or worse. The version before it stays level in all 32 cases. In a corridor or room this takes the gun away for half a second in nearly every quick turn, which is when the player needs it.

Change: take the speed the body walks at towards the wall, not the change of the traced distance. Turning then costs nothing. Pass when `Turn.cpp` prints 0.0 everywhere and walking into walls stays as good as in 4094d77. 22 of 22 test programs pass, so the case needs a test of its own.

**P2 fixed** at 7278dbb: my run of `cover_check.py` gives at most 2 % air on the six pieces, the bus lets through 9 % and 11 % and none of it between wheels and windows. 22 of 22 pass. The office chair (17 % air from one side) is thin and small: accepted as it is.

**Q1 fixed** at 0f09352: `Turn.cpp` prints 0.0 in all 32 cases, times and exposure at the corner are unchanged, 22 of 22 pass, turning has its own test. With the wall gone an aimed M4 is level after 133 ms (it was 50): that is a hand's speed, accepted.
