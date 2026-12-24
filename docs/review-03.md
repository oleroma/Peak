# Review 3: movement, gun handling and gait (9aa982c), corner peeking again (a6e1e5c), 2026-12-24

Measured by driving the real rules with `Tests/bar/Body.cpp` and `Tests/bar/Corner.cpp`; all 18 test programs pass. Nothing here has run in Unreal, so looks, feel and frame rate are open.

Verdict: **corner peeking accepted in the rules**, with one hole to close (P1). **Movement and the aimed gun not accepted**: M1 and G1 have to be fixed before they are wired in.

## Movement and guns: the build thread

| # | Finding | Measured | Change | Pass when |
|---|---|---|---|---|
| M1 | **The body is now too heavy to peek with.** Before it was too light, now it overshoots the bar. Whoever side-steps 60 cm out and turns the key slides on to 114 cm and is back after 1.25 s | Sprint stops in 821 ms and 208 cm (bar 350 to 500, 90 to 140). Jog 360 stops in 567 ms and 82 cm. Slow walk 317 ms to 95 % and 379 ms to stop; sprint 812 ms to 95 % | `LegDrive`: PushOff 1700, Brake 2100, Settle 0.08, PushDelay 0.02; `Pace::Jog` 330. Tried: sprint 546 ms up, 404 ms and 98 cm down; jog 275 up, 279 ms and 34 cm down; slow walk 196 up, 208 down; side step slides to 84 cm and is back after 0.88 s | Bar 2.2 and 2.3 for slow walk times and sprint; the jog stops within 280 ms and 35 cm |
| G1 | **On the sights the gun still trails the view**, although `Motion.h` rightly says it must not | Bore 0.77 degrees behind in a 90 degree flick, 0.16 behind while following at 60 degrees/s: 13 and 3 cm at 10 m | In `WeaponMotion::MoveGun`, `loose` goes to 0 at the sights, not 0.1. Show weight there with cant and shift, not with angle | 0.00 degrees of yaw and pitch from turning while aimed |
| G2 | **Two systems make the gun trail.** `BodyMotion` (up to 4.3 degrees) and `WeaponMotion` (up to 7.7) would add up to 12 | Measured one by one; the sum is inferred | Keep `WeaponMotion`'s, it has the small overshoot. From `BodyMotion` take steps, landing and the sprint pose only. The same for `LeanWeight` against `GunRollDeg` | One source for each movement |
| G3 | Rifles settle too late from the hip | 354 ms after a flick (bar 120 to 250), 2.0 degrees past it | `slow` 22 and damping 0.65. Tried: 233 ms and 1.2 degrees, Glock 121 ms and 0.7 | Bar 3.2 |
| G4 | **Rounds count long after the magazine is in** | M4: click at 1.66 s (1.36 when empty), rounds at 2.30. `WeaponAction` has no seat time and no cancel, only the wiring notes do | Give `WeaponAction` the seat time from the same script. A reload broken off after that keeps its rounds, before that keeps the old ones | Bar 3.4, with a test per gun |
| G5 | **The wall pose will fight the corner rest.** With 45 cm ahead of the eye an M4 points up by about 60 degrees, and that is where one stands at a corner | Measured pose; the clash is inferred | Measure the free way along the gun's own line after `GunSlide`, and no raising while `CornerPeek::Holding()` is above 0 | Gun stays level at the edge during the whole roll, both sides |
| A1 | Feet shuffle too often | First step after 26 degrees of turn at any speed (bar: about 60). A gyro player turns that much all the time | Threshold near 50 degrees, sooner when the turn has stopped | One step between 45 and 65 degrees |
| A2 | Camera steps and leg steps are two clocks | Strides differ by 2 to 6 % | Take one phase, as the notes say | Steps heard, seen and felt in the same frame |
| Q1 | An 8 GB RTX 5060 gets Ultra by itself, with Lumen and 100 % resolution | Read, frame rate unknown | High by default there until Ultra is measured at 100 fps 1 % low | Bar 9 |

Passes in the rules: the view never moves the aim by itself; speed changes in the first frame (4 cm/s, and 9 with the new numbers); magazine, hand and bolt move, with different work for an empty gun; the five guns differ in kick; planted feet slide less than 0.05 cm in the thread's test; falls keep their motion.

## Corner peeking and enemies: the peeking thread

| Review 2 | Now |
|---|---|
| 1 dead roll | **Fixed.** 1.1 to 1.6 cm per degree at five edges, no flat or fast degree |
| 2 flicker | **Fixed.** No change of the sights in a trembling hold |
| 3 free peek | **Mostly fixed.** 0.2 s out and 1 s in at 19 % is shot on the fifth peek, 0.3 s on the third |
| 4, 5 guard's eyes, gun | **Fixed in the code**: one outline for noticing and danger, gun included. The outline agrees with my separate count within 3 points |
| 6 cost | Open: about 100 sight lines a look. Needs the PC |

| # | Finding | Evidence | Change | Pass when |
|---|---|---|---|---|
| P1 | **Peek standing, then crouched, then standing: never answered.** Repeats count only when the head comes back within 45 cm, and crouching moves it by 48 | Distance measured. Without repeats, 0.4 s out at 40 % reaches 0.73 of the 0.85 to 1.2 needed, for ever | Count by corner, not by head: same edge within 60 cm across and any height, with half the credit for a new height | Shot at by the fifth peek however heights are mixed |
| P2 | **Very quick peeks can fall between two looks.** A guard who sees nobody looks every 0.10 to 0.15 s | Read | 0.05 s for a guard who waits at a known corner | A 0.1 s peek is seen every time by a guard who waits there |
| P3 | Repeated peeks are answered only by a quicker shot. Flank, covering fire, hiding and calls exist but nothing ties them to repeats | Read in `PeakBot.cpp` | From the third repeat on: hold fire on the edge, change place, or send a mate, by chance | Bar 1.5 and 5.3, in a logged fight |
| P4 | At a left corner the arms show earlier: 6.5 % against 2.8 % at 8 degrees, edge 30 cm | Measured, gun simplified | No change: it is how a right-handed hold looks. Just no surprise: the player should see that arm | Picture from both sides |

## Needed from the PC

Guard at 5, 10 and 20 m in the dark; gun at hip and aimed; the frame of a shot; a corner peek from both sides; a dead guard; a furnished room. Average and 1 % low frame rate in a five-man fight at 1080p on both chips. Milliseconds a frame for sight checks.

## Retest: corner peeking c2c44e4

All 18 test programs pass. `Tests/bar/Repeats.cpp` peeks 20 times at a waiting guard, 400 runs a case, with looks timed as in `PeakBot::Sense`.

| Item | Now |
|---|---|
| P1 mixed heights | **Fixed** for 0.3 s out and longer: fifth peek at 19 %, third at 40 %. At 0.2 s and 19 % it takes 8, against 5 at one height |
| P2 missed peeks | **Fixed**: none of the 0.1 s peeks fell between two looks |
| P3 answers | **In the rules and the code.** In a fight: open |
| Cost | 34 to 40 sight lines a look, was about 100. Two looks averaged stay within 3 points of my separate count. Milliseconds: open |

| # | New finding | Measured | Change | Pass when |
|---|---|---|---|---|
| P5 | **A fast jiggle is free.** Coming out counts as a repeat only after more than 0.3 s in cover. Whoever hides for 0.25 s never adds up, and `AnswerCorner` waits for 0.4 s hidden as well | 0.2 s out, 0.25 s in: no shot in 20 peeks in all 400 runs, at 12, 19, 28 and 40 % alike. With 0.35 s in cover the same peeks are shot on the third to fifth. Quick rolls are what a gyro does best, so players will find it | Count from 0.12 s hidden, with credit of hidden time / 0.3 up to 1. Keep the first place as the anchor, so that somebody who walks past posts is not counted. Tried: the same peeks are then shot on the third to fifth. The answer must also come after three looks when no pause is long enough | 0.2 s out at 19 % is shot at by the sixth peek for any time in cover |

## Retest: movement and guns 2681587

All 18 test programs pass. Measured again with `Tests/bar/Body.cpp`.

| Item | Now |
|---|---|
| M1 weight | **Accepted in the rules.** Sprint stops in 404 ms and 98 cm, jog in 279 ms and 34 cm; a 60 cm side step is back after 0.88 s, was 1.25. Feel: open |
| G1 sights | **Fixed.** 0.00 degrees from turning, side steps and leaning |
| G3 hip | **Fixed.** Rifles settle in 217 to 250 ms with 1.2 degrees past |
| G4 rounds | **Fixed for a round in the chamber.** New fault below |
| A1 feet | **Fixed.** 56 degrees, 28 when turning slowly |
| Q1 level | **Fixed.** 8 GB gets High |
| G2, G5, A2 | Open until wired and seen in the game |

| # | New finding | Measured | Change | Pass when |
|---|---|---|---|---|
| G6 | **Breaking off an empty reload skips the bolt.** Once the magazine is in, `CancelReload()` lets the gun fire at once with an open or uncocked bolt. A tap on sprint then beats the full reload | AKM fires at 1.70 s instead of 2.70, M4 at 1.38 instead of 2.30 | Remember that the chamber is empty. After such a cancel the next trigger pull or a free hand works the bolt first, for the rest of the reload time | A broken off empty reload never fires earlier than a finished one |

## Retest: corner peeking ecc08ff

**Accepted in the rules.** All 18 test programs pass, and `Tests/bar/Repeats.cpp`, now counting as `PeakBot` does, confirms the thread's figures.

- P5 fixed: 0.2 s out at 19 % is shot at on peek 4, 4, 4 and 5 with 0.15, 0.25, 0.35 and 1.0 s in cover, and no run stays free.
- Accepted as they are: mixed heights with a full second in cover take 8 peeks, still inside the ten of bar 1.5. Looks of 0.1 s at 19 % with a full second in cover stay free in 148 of 400 runs; nobody can aim in 0.1 s, so that buys a glance and no shot.
- Left corner fixed: the gun is past the edge 0 to 0.13 s after the eye, at five edges.
- Open until the PC run: milliseconds, what guards do in a real fight, the arm at a left corner, the gun against the wall.
