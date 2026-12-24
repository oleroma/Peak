# Review 8: real people and furniture in the game (0b6b521), 2026-12-24

Seen: 19 pictures from the PC, 1280 x 720, in `pictures/00-55`. Frame rates are the build thread's. I have seen no motion. The new stock, joints and Glock surfaces (1c52ad4) are not in this build.

**Verdict: this is the first build that looks like a shooter and not like blocks. Guard, office, flat and street hold up at 2 to 20 m. It isn't at Siege level: light burns out large surfaces, and close hands and a few poses give it away.**

## Settled

| Item | Now |
|---|---|
| L1 cost of real models | **Pass, with nothing to spare on the 5060.** 5060: 147 / 100, longest 13.2 ms, 1,116 MB. 780M: 132 / 105, 14.0 ms, 719 MB. An earlier 60 s run gave the 5060 136 / 92, below the bar of 144 / 100, so one good run doesn't close it: see M6 |
| K2 | **Closed.** Logged: the guard stands 37 cm aside at 494 cm. My 60 cm was too much, the direction was right |
| K4 one-piece hands | **Pass** on M4 and 870. Glock: see M3 |
| K6 stance | **Pass** standing: feet apart, one side back, knees soft (`guard_2m`, `guard_side`) |
| K5 flames | **Pass** at 20 m and more. Blood: not passed, too red and with scalloped edges; the build thread is on it |
| I8 / guard at 5, 10, 20 m | **Pass.** Readable at 20 m on the street beside a fire |
| L4 pictures | **Pass** in the game |
| L6 credits page | **Pass.** 41 works, names, licences, links, changes |
| L5 carpet | **Pass** in `flat`: grey weave, no smears |
| K3 flanking | **Open.** No picture or log shows it |

## Findings

| # | Finding | Change | Pass when |
|---|---|---|---|
| M1 | **Peek at 17 degrees: the player isn't looking through his sights.** In `peek_17deg_you` the rear ring is on the left and the front post a quarter of the picture to the right; the gun fills the lower left. The enemy sees only a sliver, which is excellent. I can't tell if this is a moment on the way or how it stays | Say which. If it stays, sights must come to the eye once the eye is clear of the frame, or the gun must rest lower and out of the view | The same peek held still for one second, at 10, 17, 24 and 31 degrees, both sides, player's and enemy's view |
| M2 | **Light burns out.** White without detail: pavement under the lamps, the panels in `guard_2m`, the table in `glock_aimed`. A guard in front of such a wall is a black cut-out | Lower the lamps or the exposure, keep pale surfaces under white. Some light from the side on people | No surface over 5 % of the picture is pure white, except lamps and fire |
| M3 | Aimed Glock: the wrists and one sleeve fill the lower middle, larger than the gun (known, being changed) | Hands lower and further forward, arms straighter | Gun and hands together below a quarter of the picture's width |
| M4 | **A crouching guard sits on air** (`five_men_street`): thighs level, both feet under the knees, hips far behind the feet | One knee down or near the ground, hips over the feet | Side view at 5 m |
| M5 | The top beam of door frames shows the wood in square tiles like bricks (`hotel`, `peek_17deg_enemy`) | Grain along the beam, one piece | `hotel` again |
| M6 | The 5060 has no reserve: 100 in one run, 92 in another. One frame of 58 ms on the 780M | The upscaler costs 3.0 of 7.1 ms: try the next cheaper setting and compare a still and a moving picture. Log what loaded in a frame over 33 ms | Three 60 s runs in a row at 144 / 100 or better, no frame over 33 ms |
| M7 | The server room is plain dark boxes (known, being changed) | Doors, handles, lights, vents, as in the racks in the next room | `server_room` again |

Order: M1, M2, M4, M6, then the rest. L7 (left peeks show more) is still open and comes with the models thread's fix.

## Retest of M1 at 165b289 (peeking branch, 23:18 UTC)

**M1 fixed in the rules.** It was no moment on the way: the gun stayed beside the eye until 4 cm past the edge. My own run, both sides, edges at 15, 22 and 30 cm, 10 to 31 degrees: wherever I held the eye past the edge (1.8 cm and more), the sights are exactly at it. After a fast roll they are lined up at most 0.08 s after the eye clears the edge. With the eye behind the edge the gun stays low. Eye travel per degree, trembling hold (no flicker) and time to aim are as good as before. 22 of 22 test programs pass.

Still wanted from the PC: the held peeks at 10, 17, 24 and 31 degrees, and one close look at 1 to 4 cm past the edge, where the hand may go up to 3 cm into the frame. A hand visibly inside the frame doesn't pass.

L7 (left peeks show more) isn't fixed in this branch; the numbers are the same as at 1c52ad4.

## Retest at 8e7d2a9 (models branch, 23:30 UTC)

22 of 22 test programs pass here. The pictures are from Blender, not the game.

| # | Now |
|---|---|
| L7 left peeks | **Fixed.** I get the values of 7c679d8 again (42.9 % at the 8 cm edge and 8 degrees; 20.4 % at 15 cm and 10 degrees). The right side keeps its gain. The small dip at the 30 cm edge was there before and is accepted |
| L3 stock | **Pass.** It ends beside the scarf with the head tilted to it. It reads as a man who aims |
| L8 cut-off arm, L9 shoes | **Pass** in ten falls |
| M4 crouch | **Pass**: one knee down, hips over it. The hit shapes follow |
| Movement | Unchanged |

New:

| # | Finding | Change | Pass when |
|---|---|---|---|
| N1 | **Crouched, the left side now shows clearly more than the right.** Guard straight ahead at 5 m, edge at 15 cm, 17 degrees: left 41.2 %, right 31.0 % (before the new crouch 41.1 and 37.1). Edge at 8 cm, 11 degrees: 54.8 against 40.3. The right gained, the left didn't | At a left corner kneel the other way round, so that the wide leg stays behind the wall | Crouched left within 4 points of right, and neither worse than now |
| N2 | A black notch in the left cuff (`guard_close`). It is on the player's own sleeve too, in the middle of the picture with the Glock aimed (`00-55/glock_aimed`) | Close the hole in the sleeve | Both pictures again |
| N3 | Nine of ten fallen guards lie on their back, legs together and nearly straight | More on the side and the front, a bent knee, legs apart | Ten falls: at most five on the back with straight legs. Low priority |

## Retest of N1 at 9edf447 (peeking branch, 23:36 UTC)

**N1 fixed in the rules and accepted.** My own run, crouched, 11 leans from 2 to 32 degrees at four edges: at edges of 8, 15 and 22 cm left now shows at most 3.0 points more than right, and often less (15 cm, 17 degrees: 29.9 against 31.0; it was 41.2 against 31.0). The right side is unchanged. At the 30 cm edge the gap reaches 5.1 points; standing has 4.6 there, so I accept it. It grows with every degree, standing is unchanged, the head stays on the eye, 22 of 22 test programs pass. A half crouch, passed only on the way down, still has up to 8 points at the 8 cm edge; it matters only if someone can stop there.

`Tests/bar/Sides.cpp` now takes the crouch, 0 to 1. Wanted from the PC: the crouched left peek, seen from the front and from the side, because the chest and the front knee turn in now.
