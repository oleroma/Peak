# Review 4: the wiring (9710480) and the pictures up to 20:16 UTC, 2026-12-24

Read and measured in the rules; 18 of 18 test programs pass. The pictures are previews, partly without the game's own light. No frame rate and no picture of a fight has arrived yet, so this accepts nothing for play.

## Wiring: the build thread

| Earlier | Now |
|---|---|
| G2 two gun trails | **Fixed in the code.** `GunTrails = false`, only `WeaponMotion` trails |
| G5 wall pose against corner rest | **Fixed in the code.** No raising while the gun holds a corner. Picture still needed |
| G6 broken off empty reload | **Fixed.** No shot at the seat with an empty chamber, for all four magazine guns |
| A2 two step clocks | **Fixed in the code.** The gait takes stride and phase from the camera's walk |
| 3.1 flash, cases | **In the code**: flash, light, thrown and bouncing cases, dropped gun |

| # | Finding | Evidence | Change | Pass when |
|---|---|---|---|---|
| H1 | **The player sees over cover that hides their head.** The drawn and hit head sits lower than the eye that looks. Sideways it is right, within 0.5 cm | Measured with `Tests/bar/Head.cpp`: 3 to 4 cm low standing, 6 to 8 on average and up to 13 when stepping while leaned. Crouched it is right | Move the body so that its eyes follow the eye, by bending the knees less while a gun is held, or let the eye follow the head's slow part. The camera must not take on the step's bounce | Bar 1.6: within 2 cm standing still, 4 cm when stepping |
| H2 | **The reload happens off the screen.** In the M4's empty reload the gun stays in the lower middle; from 0.45 to 1.4 s one sees a gun and some fingers, no old magazine and only a corner of the new one | Seen, `reload_m4_empty.png` | Bring the gun 6 to 10 cm up and towards the middle and cant it, so that well and magazine are in the picture | Bar 3.4: a stranger can tell magazine out, in and bolt from six frames |
| H3 | Aimed Glock: the hands look like two knees and hide the grip | Seen, `fire_glock_akm.png` | Thumbs along the slide, wrists lower and closer together. Better: the real arms | Reads as two hands at a glance |
| H4 | Rooms are well set up, but every wall and floor is one flat colour | Seen: corridor, office, lobby, bar | Take the surfaces of the models thread first of all | Bar 6: no flat surface over a large part of the picture at eye height |

## Models: the models thread

| Item | Judgement |
|---|---|
| Surfaces at 30 cm from a corner | **Pass**, by far the best step so far. Wood and plaster hold up at arm's length. The door frame's edge has jagged bright chips; soften them |
| AKM, MP5, shotgun, side view | **Pass** |
| M4, side view | **Pass, with one fault**: the magazine is a short one. The game counts 30 rounds |
| "Glock 17" | **Fail.** It is another pistol: long bare barrel, hammer, wooden grips. The rules, slide and reload are a Glock's |
| M4 sights | **Fail.** The rear ring is about 40 pixels wide in a 1280 picture and its opening about 18, so an enemy at 10 m is hidden by the sight. The eye should be close to it: opening at least 4 times as large, ring thin and out of focus |
| AKM sights | **Pass**, notch and post are readable |
| Living room | **Pass for surfaces.** Sofa and cushions are still boxes; the generated ones in `wake.png` are better shapes. Use the best of both |
| People, arms | Nothing seen yet. The guests in `people.png` are dolls with visible balls at shoulders and knees: **fail**, and now the weakest part of the game |
