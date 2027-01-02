# Review 15: movement, peeking and the gun at corners (7afab3b2, 2 January 2027)

Measured in the cloud with the game's own code (Guard.h, CornerStage.h, Motion.h) and NVIDIA's real model (fp32, on the processor). Not seen in Unreal,
not played. Tools: Tests/bar/motion, build with build.sh. Model: mmm_v6_soma_fp32.onnx from github.com/NVlabs/motionbricks.
60 frames a second; every move with the model's answer 3, 5, 7 and 9 frames late. "Takes only" is the same game without the model.

Words: *slip* is how far the ball of a foot travels while it is down. *Jolt* is how much a joint's way changes from one frame to the next,
in cm per frame, per frame.

## Invaders on flat ground
| | now | takes only | pass |
|---|---|---|---|
| run: slip a step, middle / worst | 9 / 16 cm | 4 / 18 | 3 / 7 |
| run and turn back: worst jolt | 15 cm (ball, 3.97 s) | 17 | 7 |
| run round a corner: worst jolt | 11.5 cm (ankle, 3.67 s) | 10 | 7 |
| walk and stop: a foot glides after he stands | 57 cm (5.5 to 5.7 s) | 16 | a lifted step (over 5 cm) or under 4 cm |
| turn 180 standing | both feet 3 cm over the floor for .5 s, ball glides 64 cm | glides too | one foot always down, the other lifts over 5 cm |

Aimed steps are good: slip 1 to 2 cm in the middle. Peeking in place is good: feet 0 cm, no jolts.

## Invaders on stairs and walls
| | now | takes only | pass |
|---|---|---|---|
| run up: worst jolt | 34 cm (knee, 1.82 to 1.87 s, 23 m/s) | 10 | 8, knee under 10 m/s |
| run down: worst jolt | 23 cm (knee, 1.73 s) | 8 | 8 |
| walk up / down: worst jolt | 13 / 15 cm (knee) | 5 / 6 | 5 |
| low wall from 190 cm and nearer | knee jolt up to 60 cm, 11 cm inside the wall | | 10, and 2 cm inside |
| low wall from 230 to 340 cm | 10 to 21 cm, up to 5 cm inside | | 10, and 2 cm inside |

## The player
| | now | pass |
|---|---|---|
| strafe from standing to 90 % | 167 ms | good |
| strafe stop | 217 ms, 20 cm | good |
| change of side to 90 % | 283 ms | good |
| sprint, then aim or crouch, until down to that pace | 435 ms, 165 to 177 cm | a wish of feel, see the thread |
| crouch begins with | over 5 g at 60 fps, 7 g at 144 | under 1.5 g down, still within 350 ms |
| every step kicks the eye in one frame | 2.3 g at 60 fps, 7.3 g at 144 (sprint) | the same at any rate, under 2.5 g |
| sprint on stairs, eye, without the steps' kick | 3 to 5 g | under 2 g |

## The gun at corners
| | now | pass |
|---|---|---|
| ready after the eye is past the edge | 17 to 117 ms, aiming | good |
| edge with a trembling lean | no flapping | good |
| coming back behind a post while aiming | barrel 8 to 12 cm in the post, 19 at its side | 1 cm |
| sights beside the eye with a free view | 8 to 20 cm in up to 22 of 395 places | 2 cm |
| gun turns | 1081 degrees a second going down, 18 a frame | under 700, and no frame over 10 |


## Second look: the player's legs in 593ef07 (claude/project-thread-r93a8m)
Measured with `legs.cpp` at 60, 144 and 240 fps, without Unreal.

| | before | 593ef07 | pass |
|---|---|---|---|
| sprint steps | 2.3 g at 60, 7.3 g at 144 | 1.1 g at every rate | yes |
| crouch, tapped | 5.5 to 7.1 g | 1.35 g | yes |
| sprint to aim, to crouch | 165 to 177 cm | 112 to 118 cm, 318 ms | yes |
| stairs, ground only | 3 to 5 g at a sprint | .4 slow, 1.0 jog, 2.1 to 2.2 sprint | yes, just |
| stairs at a sprint with the steps | not measured | 3.6 up, 4.2 down | no, under 2.5 |
| stairs below world height -44 | | 3.6 g, `GroundRide::Look` compares a height with itself | no; the map's lowest node is at -14 |
| links of the city at a jog, ground only | | 45 of 2,372 over 2 g | no, none |
| door frames | caught the shoulder | pass, pushed 4 to 11 cm too far | 4 cm |

## Second look: the gun at corners in 5840debb (claude/project-thread-xkf277)
`corner.cpp` at 60 and 144 fps, without Unreal. The gun is now drawn smaller about the eye, so that it looks the same and ends before the wall.

| | before | 5840debb | pass |
|---|---|---|---|
| barrel in the post, moving | 9 to 19 cm | 0 | yes |
| gun not up at a free view, standing places | up to 8 of 395 | 0 | yes |
| sights off at a free view, standing places | up to 22 of 395, 20 cm | 0 | yes |
| gun ready after the eye is free | 17 to 117 ms | 42 to 83 ms | yes |
| gun turns, degrees a second | 1081 | 675 to 726; 786 from post side to side | nearly, under 700 |
| sights off while the shoulder changes | 2.7 cm | up to 4.5 cm for a moment | nearly, 2 cm |

The 17 or 18 standing places with the barrel in the post put the eye itself in it or within 6 cm. That is this tool's fault and not the game's, if the body's collision keeps the head out. Only the game can show that, and the look of the smaller gun: its shadow, the flash, elbows in the wall.

## Third look: the player's legs in dbc306d
`legs.cpp` at 60, 144 and 240 fps. Everything that passed in 593ef07 is the same.

| | 593ef07 | dbc306d | pass |
|---|---|---|---|
| stairs at a sprint with the steps | 3.6 up, 4.2 down | 2.49 up, 2.45 down at most | yes, just |
| stairs at a sprint, ground only | 2.2 g | 1.7 g | yes |
| stairs below world height -44 | 3.6 g | the same as above it | yes |
| links of the city at a jog | 45 over 2 g | 0 of 2,377, worst 1.9 | yes |
| door frames, too far | 4 to 11 cm | 3 to 5 cm | yes, near enough |

The link at (465, -69, 594) is only there when the tool is built with -march=native, which lays the city out a little differently. What it shows is real but rare: two drops of 27 and 37 cm within 7 cm of way put the eye past the 65 cm limit, and it falls 5 cm in one frame. A point for the capsule's round foot in Unreal to soften, or for the limit to give way slowly.

## Third look: the gun at corners in 12fff9b5
`corner.cpp` gives the same as in 5840debb. `round.cpp` is new: the button for round the corner, held 1.2 s, five guns, 96 cases each.

| after the button | over 1 cm in the wall | worst | pass, 1 cm |
|---|---|---|---|
| he stays, or aims | 0 to 5 of 96, one frame, as the gun starts out | 2.2 cm (AKM, edge 19), 2.0 (870, edge 1) | nearly |
| he walks back behind the wall at 120 cm/s | 16 to 27 of 96, up to 183 ms | 10 cm, edge 22 to 25 cm out | no |

The last one: the gun is out as far as the arm goes, the edge overtakes it, and while it counts as held at the edge it is drawn in its true size.
Low cover gave 0 cm in 30 cases a gun, but the tool does not check that the gun really went over it.

## Fourth look: the gun at corners in a8868db1
`round.cpp` at 60 and 144 fps: 0.0 cm in the wall in every case, walking back too. `corner.cpp` is unchanged. Passed.

The price, measured with `pop.cpp` (new): more than a quarter of the barrel comes or goes in one frame in about 0 to 60 of 100 tries, by gun and way. The largest is 59 % (M4) and 73 % (870) going out, and 76 to 98 % when walking back. Usually once each way, at most three times in one try. It does not flicker while the button is held, also with a trembling hand or small steps. Whether the eye minds can only be seen in the game.

## Invaders on stairs and low walls in 56b55b4 (claude/project-thread-hhboxk)
`inv` with delays 3 to 9 and four starting places, `wall`, `strip`, and `knee.py`, `sink.py`, `look.py` on inv's table of frames.

| | 7afab3b2 | 56b55b4 | pass |
|---|---|---|---|
| run up, first step: jolt, knee | 34 cm, 23 m/s | on the stair at most 8 to 9 cm, 13 m/s; looks right in the strip | yes, by eye |
| run up or down, whole way | 36, 22 | 10 to 14, before the stair or at the stop after it | that is the flat ground's |
| walk up, down | 13, 15 | 6 to 13, 6 to 9 | nearly, 5 |
| aimed, onto the first step | 11 | 5 to 26, by delay: the foot jumps from the floor to above the second step in two frames and comes back | no, visible |
| low walls of 60, 80 and 105 cm, from 160 to 340 cm | 60 cm, 11 inside | 10.3 cm, 2.0 inside | yes |

Aimed on the way down the ball of the foot is up to 16 cm inside a step for a few frames when he stops at an edge. In the one case looked at it was less than 2 cm behind that edge, so small to the eye.
Picture: /mnt/project-files/quality/r15/stairs-56b55b4.jpg, above the run onto the stair, below the aimed step.

## Invaders, running and stairs joined, in 25a89db7
Flat ground from cb67b4c6, stairs from claude/project-thread-hhboxk. `inv` at delay 5, and 3 on the flat; 3, 4, 6 and 9 on stairs.

| | 7afab3b2 | 25a89db7 | pass |
|---|---|---|---|
| run, slip of a step, middle | 9 cm | 1.5 to 2.2 cm | yes (3) |
| the same, worst tenth | 12.5 | 10.5 | no (7); the worst are the first steps of a run |
| slide while down, running | 16 cm/m | 7 to 8 | |
| turn 180 standing | both feet hover and glide 64 cm | one foot stays, the other steps, but its last 30 cm are flat along the floor | nearly |
| run back 180 | 15 cm jolt | 20 to 26; in two moments of .15 s both boots are 10 to 25 cm up while he speeds up | no, visible |
| walk to run | 6.4 | 15.5 at 3.68 s: the swinging boot goes back at once | no |
| calm walk, stop | 57 cm glide at the end; 4.0 jolt | 11 to 20 cm; knee 8 to 10 at 5.45 s | nearly |
| stairs, aimed, first step | up to 26 | 5 or less in the runs looked at | yes |
| stairs, aimed, stop near the top | | 6 to 15 by start, at 7.12 s | nearly (8) |
| stairs, running | 36, 22 | 11 to 15, knee 11.6 to 14.9 m/s | the snap is gone |
| running up, hips over the slope, middle | 85 cm | 69 cm, and only 34 over the lower boot at the least (59 before) | no, he squats, visible; 80 and 50 |
| low wall | 60, 11 inside | 14.6, 4.3 inside | no (10, 2), was passed in 56b55b4 |

Picture: /mnt/project-files/quality/r15/invaders-25a89db7.jpg

The squat was already in 56b55b4 (hips 70 cm over the slope, 74 at a walk against 85). The look at that commit passed it by mistake: the numbers only asked for jolts.

## Invaders on flat ground in 927df3af (claude/project-thread-xk40vw)
`inv` at delays 3, 5 and 6, three starts each, and strips.

| | cb67b4c6 | 927df3af | pass |
|---|---|---|---|
| run back 180: jolt | 20 to 26 | 15.8 to 19.0 (start 0: about 10) | no (10) |
| the same, both boots in the air | .15 s twice, one of them while slow | delay 5: .15 s, as in any running step; delay 3: .22 s, the lower boot 25 cm up | delay 5 yes, delay 3 no |
| walk to run | 15.5 | 8.9 to 10.3 | nearly (8) |
| first steps of a run: slip, knee | 14.4 cm, 14 m/s | 10.9 cm, 12.6 m/s | nearly (7) |
| calm walk, stop: jolt, slip | 8 to 10, 11 to 20 | 5.8 to 6.8, 7 to 19 (19 is at the start, 1.32 to 1.43 s) | nearly |
| turn 180 standing | jolt 5 to 8 | 4.5 to 6.8; a step still slips 22 cm in the worst tenth | looks right in the strip |
| run, slip in the middle; slide while down | 1.5 to 2.2; 7 to 8 cm/m | 1.5 to 2.4; 6 to 7 | yes |
| aimed and crouched walking, slide while down | 14 to 37 cm/m | 8 to 23 | yes |
| run round a corner | 11.5 | 13.7 to 14.2 at 3.5 s, as he sets off the new way | no (10) |

The squat on the way up the stairs is still in this version, and running down a stair the boot is 11 to 12 cm in a step in one start.

## Invaders on flat ground in c01eadba
Three starts each at delays 3, 5 and 6, and `turns.sh` (new): a run turned back at 14 moments of the stride, at delays 3, 5 and 7.

| | 927df3af | c01eadba | pass |
|---|---|---|---|
| run back 180: jolt | 15.8 to 19.0 | 10.4 to 11.7 | yes, near enough |
| the same, both boots in the air | | over .2 s in 5 of 42 tries, the longest .35 s with the lower boot 33 cm up | no: .2 s, in none |
| run round a corner | 13.7 to 14.2 | 10.4 to 10.7 | yes, near enough |
| walk to run | 8.9 to 10.3 | 7.4, 7.4, 9.6 | yes |
| run, slip, worst tenth | 8.6 to 10.5 | 7.5 to 8.8 | yes, near enough |
| low wall | 14.6, 4.3 inside | 12.7, 4.2 inside | no (10, 2) |
| running up stairs, hips over the slope | 69 | 70 to 72 | no (80) |

Picture of the jump: /mnt/project-files/quality/r15/turn-back-c01eadba.jpg

## Invaders on flat ground in d2c03392: passed
`turns.sh`: none of 42 turns at a run has both boots in the air for over .2 s, the longest .18 s (c01eadba 5 of 42, .35 s). In three strips he brakes, sets a boot and runs off. Everything else is as in c01eadba, give or take: run back jolts 10.4 to 14.0, walk to run 9.7. A crouched walk slips 12.9 cm once as it begins (delay 5, 1.3 to 1.5 s), 6.7 before.
Picture: /mnt/project-files/quality/r15/turn-back-d2c03392.jpg
Still open on stairs and low walls, see 25a89db7: the squat going up, and the knee in the low wall.

## Invaders on stairs and low walls, joined with the flat ground, in aa208470: passed
Delays 3, 5 and 6, three starts each; low wall at three heights, several distances, delays 4 and 7.

| what | d2c03392 | aa208470 | pass |
|---|---|---|---|
| hips over the slope, running up (median) | 71 cm | 84 to 87 | 80 |
| the same, walking up | 76 cm | 84 to 86 | 80 |
| hips over the lower boot, running up (least) | 36 cm | 53 to 57, once 45 | 50 |
| low wall, worst jolt | 12.7 (25a89db7) | 10.1 | 10 |
| low wall, body inside | 4.2 cm (25a89db7) | 0.2 cm | 2 |
| aimed, stop near the top | 8.2 to 10.0 | 5.5 to 6.8 | 8 |
| turning back at a run: both boots in the air | .18 s | .18 s, 0 of 42 over .2 | .2 |
| turning back, worst jolt of 56 (mean) | 16.4 (9.9) | 18.2 (9.4) | no worse |

The figures for d2c03392 are from one start (hips) or three (jolts).
Left, none holds the build: walking up, the right knee jolts 10.1 to 12.8 on the second step in 3 of 9 runs (d2c03392: 10.3 at most), with the hips down to 65 to 67 cm over the slope in two of them. Above the stairs, as the run ends, the right ankle jolts 12.9 and 15.5 at 4.33 s (delays 6 and 3). A boot sinks 5.8 cm at most into a step, for a frame or two.
Picture: /mnt/project-files/quality/r15/stairs-aa208470.jpg
New: `hips.py` measures the hips from inv's csv, and `START=n` chooses the start that the csv holds.

## The two small jolts, fa9ce967: passed
Same runs as for aa208470. Walking up at most 7.4 (was 12.8, pass 8); running up at most 10.6 (was 15.5, pass 12), the ankle above the stairs is gone. Running down 11.9, walking down 10.6, low wall 10.1 and 0.2 cm, turning back .18 s: as before. Up aimed 8.2 in one run (was 6.8, pass 8), accepted. Run back 14.0 in one run (was 12.4; 14.0 in d2c03392), accepted. In the strip he still dips for a moment as a run reaches the first step (1.8 s, delay 3); not measured further.
The owner's 28 runs also have a left knee of 14.4 at 3.55 s running up (delay 6, start 3), not mended, not in my starts.

## The run: NOT passed (fa9ce967, same code for the run as the live version)
Olex, 2 January, 07:26 UTC: "This is bad!", "Running". The pass above was wrong: slip and jolts say nothing about the form of a run. New: `runs.cpp` makes a straight run, `runform.py` measures its form.
Real: CMU captures, 12 jogs at 2.5 to 3.6 m/s and 8 runs at 3.6 to 4.7 m/s (medians; range = 10 to 90 %). Without rifle and kit. Reference: Olex's clip, by a pose model from the side, so about; its speed from the foot on the floor.

| what | ours, 4.96 m/s | real run, 4.1 m/s | real jog, 3.3 | reference, about 2 | pass (this thread's choice) |
|---|---|---|---|---|---|
| thigh forward, most | 73 to 74 deg | 55 (49 to 63) | 51 | 34 | 45 to 62 |
| knee bend in the swing, most | 137 to 138 | 113 (109 to 121) | 117 | 75 | 90 to 120 |
| ankle lifted, share of the leg | .61 | .36 (.24 to .51) | .35 | .22 | at most .45 |
| ankle ahead of the hips at landing | 27 cm | 17 (13 to 24) | 15 | 26 | at most 20 |
| knee bend at landing | 29 to 31 | 55 (42 to 63) | 40 | 17 | at least 35 |
| knee bend in the stance, most | 47 to 49 | 65 (57 to 72) | 58 | 46 | 52 to 70 |
| steps a second | 3.6 to 4.0 | 3.0 (2.9 to 3.2) | 2.6 | 2.6 | 2.8 to 3.3 |
| time in the air | 27 to 30 % | 40 (36 to 47) | 41 | not measured | 32 to 47 |
| hips up and down | 6 cm | 9 (6 to 10) | 12 | 6 | 6 to 11 |
| trunk lean | 13 to 14 deg | 19 (6 to 23) | 8 | 8 | 8 to 20 |
| step length, legs | 1.5 to 1.6 | 1.5 (1.4 to 1.6) | 1.3 | | 1.3 to 1.65 |

The Kimodo takes of a run with a rifle that ours starts from have thighs at 40 to 50 and knees at 91 to 98 degrees at 3.7 to 4.5 m/s. The knees are lifted by what is laid on top, not by the model: with the height of the swing at the run halved (Mover.h line 1823, `.5 * kicks`, tried only here) and nothing else changed, the thigh goes to 60, the knee to 113 degrees, the ankle from 51 to 34 cm and the knee at landing to 35. At 4.2 m/s instead of 5.0 the rhythm is 3.16 steps a second and the landing 23 cm ahead. Still off then: landing, knee bend in the stance, time in the air.

### 37e089d7: much better, not passed yet
Delays 3, 5 and 6 at 4.96 m/s. Passed now: swing knee 106 to 110, ankle lift 38 to 40 cm (.47 of the leg, accepted), landing 17 to 19 cm ahead, knee at landing 39 to 49, trunk sway 3. Thigh forward 64 to 68 accepted at this speed.
New fault: the back leg. Thigh back 52 to 55 degrees (fa9ce967 35, real 20 to 35, pass 40); the boot leaves 57 to 58 cm behind the hips, .70 of the leg (fa9ce967 44 cm, real .37 to .50, pass 46 cm); stands .20 to .22 s (fastest real run, 4.6 m/s: .15); hips up and down 4.7 to 5.7 cm (pass 6).
Turning back at a run: 1 of 42 over .2 s (.23), one jolt of 15.8 (delay 6, 4.53 s). Stops, corner, stairs, low wall pass.

### 50bee120: the run passes
Delays 3, 5 and 6 at 4.96 m/s: thigh forward 61 to 63, back 36 to 41, swing knee 108 to 114, ankle lift 41 to 42 cm (.5 of the leg, accepted at this speed), landing 10 to 21 cm ahead, leaves 43 to 47 cm behind, stands .17 to .18 s, air 41 to 44 %, 3.2 steps a second, hips up and down 8 to 9 cm. Knee in the stance 47 to 51 (pass 52) is a little stiff, accepted. Steps are 1.9 legs long because he runs faster than the captures.
Jolts at most 11.4 on the flat and 11.3 on stairs at a run, low wall 9.3 and 0.3 cm. Turning back: 2 of 42 over .2 s (.22 and .23), about a second after the order, when he runs again. The 18.3 cm "slide" at 4.28 s (delays 3 and 5) is a boot that leaves the ground low, while the other one stands: about 10 cm before it is 9 cm up. Accepted.
Not seen: the real speed, as a film. Picture: /mnt/project-files/quality/run/run-50bee120.jpg

## From standing to a run to a full stop, 50bee120: NOT passed
Olex, 2 January, 08:42 UTC: "Not bad after first second, but first second is completely crazy pose", then "So now work from still to run to full stop". Measured with `startstop.py` against CMU: starts 104_53, 104_54, 104_55, 143_03, 104_06; stops 104_56, 104_57, 143_02, 127_05, 16_08, 16_57, 104_09. Ours at delays 3, 5, 6.

| start | ours | real | pass (this thread's choice) |
|---|---|---|---|
| to 90 % of the speed | .43 s, 113 cm | .98 to 1.08 s, 183 to 197 cm (4 m/s); fastest man .65 s, 170 cm (5.8 m/s) | at least .6 s |
| knee as the first step lands | 37 | 71 to 85 | at least 60 in the first full step |
| length of the first full step | 112 cm | 92 to 99 | at most 100 |
| thigh forward | 72 to 74 | 50 to 67 | at most 68 |

| stop | ours | real | pass |
|---|---|---|---|
| from 90 % to still | .48 s, 131 cm | 1.25 to 1.68 s, 170 to 277 cm; fastest .63 s, 176 cm | at least .65 s |
| foot at the braking steps | 3 to 21 cm BEHIND the hips | 10 to 30 cm ahead | at least 10 ahead, the last one free |
| trunk in the braking steps | 2 to 14 forward | mostly 0 to 9 back | at most 3 forward |
| hips, least | .81 to .87 leg | .83 to .86 | at least .83 |

Cause of the start: GuardLegs::At in Core/Motion.h gives up to 1500 cm/s2, more than legs can. With 900 falling to 250 and brakes of 620 (tried only here) the start takes .65 s and 170 cm, the first full step is 91 cm with the knee at 65, thigh 68. The stop takes .70 s and 173 cm then, but the feet still land under or behind him, so the places of the braking steps are wrong as well.
Picture: /mnt/project-files/quality/run/start-stop-50bee120.jpg

### 0342428c: the start passes, the stop not yet
Start (delays 3, 5, 6): .58 to .60 s, 151 to 159 cm, first full step 92 to 93 cm. Accepted, though the thigh goes forward to 74 to 76 (pass 68). The frames look like a man who leans and sets off.
Stop, 16 stops (delays 3 and 5, told at 8 moments): .60 to .62 s, 161 to 170 cm, accepted. First braking foot up to 20 cm ahead, but behind or under him in 4 of 16; the second one -10 to 15. Hips under .8 leg in 3 of 16 (.71, .78, .79, pass .83): at delay 3, told at 4.0 s, he nearly kneels at 4.53 to 4.62 s, the back thigh at 64 degrees.
Steady run against 50bee120: 3.5 steps a second (3.2), knee at landing 32 to 35 (35 to 44), in the stance 45 to 48 (47 to 51): a little stiffer and quicker.
Turning back: 6 of 42 over .2 s in the air, up to .27 (delay 7), lower boot 13 cm up. Low wall 11.5 and .5 cm (was 9.3). Start on the way to stairs 12.8 to 13.3 (ball, 1.53 s).
Picture: /mnt/project-files/quality/run/stop-squat-0342428c.jpg

## 130c5f8b: start, run and stop from real captures (CAP=Captured.motion in all tools): form passes, boots on the ground not yet
Run: thigh forward 45, back 44, knee at landing 43, in the stance 58, swing 123, 3.3 steps a second, air 38 %, hips up and down 8 cm: as real people. Start .62 s, 165 cm, first landing knee 76, lean 35. 24 stops (delays 3, 4, 6, 7, six moments): .75 to .82 s, 177 to 200 cm, hips never under .95 leg, trunk 10 back to 9 forward, braking feet 9 to 31 cm ahead, jolts at most 8.2. No squat any more. In the strips he runs and brakes like a person.
Wrong: (1) the boots hover. A standing boot has its ball at 4.6 cm; in the run's stance it is at 6.3 to 7.2, after the stop at 6.0 to 8.5. (2) As he sets off the right ball goes down to .3 to .7 cm, 4 cm into the floor, and slides about 11 cm (1.0 to 1.3 s). (3) Turning back at a run: both boots up for as long as .37 s (delay 7, turned at 3.15), 7 of 42 at .25 or more; 28 cm of slide at 4.48 s (delay 6). (4) Above the stairs as the run ends: slides of 25 cm (4.47 s, delay 3) and 20 cm (4.92 s, delay 6), hunched walk. Running down the hips are 78 cm over the slope, least 61 (82, 72 before). Jolts on stairs up to 13.0, low wall 8.0.
Pictures: /mnt/project-files/quality/run/captured-130c5f8b.jpg, captured-turn-back-130c5f8b.jpg

## 8b62bd6c: boots on the ground, and the aimed walk from captures: run, stop and aimed walk ahead and back pass
Standing ball 4.6 cm in the median, 5 to 95 % between 4.3 and 5.1 over 12 runs and stops: the hovering is gone, nothing is in the floor at the start (4.5); twice a ball dips to 2.0 to 2.5 as he stops. Form of run and stops as in 130c5f8b, jolts at most 8.2. Turning back: most in the air .23 s of 42 (.37 before), accepted.
Aimed walk, captured against the model: 2.0 steps a second ahead (2.7), a boot moves 1 cm while it stands (.2, worst 1.9), not to be seen: better form, accepted.
Wrong: (1) sideways at 99 cm/s the hips go up and down 12 cm (84 to 96), both balls are over 6 cm for 14 to 17 % of the time: he hops. (2) After an aimed walk he stands .6 s with the front boot on its toes (ankle 14.7 cm, flat 8), and then shuffles twice before he is still. (3) Run ending above the stairs still 12.9, running down the hips least 61 cm over the slope.
Pictures: /mnt/project-files/quality/run/captured-8b62bd6c.jpg, aimed-stop-tiptoe-8b62bd6c.jpg

## 982c33b5: feet roll from heel to toe; flat ground passes, the moment before stairs does not
Seen close up (run, aimed walk ahead and right, run stop, aimed stop): heel, flat, over bent toes; nothing tips stiffly. Run: 3.5 steps/s, thigh 44 ahead and 40 behind, swing knee 110, lean 25, hips bounce 4.4 cm. 12 stops: .75 to .82 s, 177 to 195 cm, hips at least .94 leg, jolts at most 5.7, pass. Standing ball 4.6 in the median; one dip to 2.0 is left (delay 3, stop 4.14).
Sideways right: hips 85.9 to 88.4, never both boots up, pass. Left (model): inv's runs are within limits; in runs.cpp the hips go 72 to 87. After an aimed walk both boots are flat .13 to .55 s after he stands, 1 or 2 lifts, no tiptoe left: accepted. Aimed stop ahead: one boot still slides 12 to 14 cm at 5.22 s.
Turning back: the skim is gone; 42 turns at most .23 s in the air but one, .28 s (delay 7, turn 3.45, both knees tucked at 4.4 s: a small hop).
Stairs: hips over the slope running down 81 in the median, least 63. Jolts on the stairs at most 10.6. NEW in all three delays, just before the stairs, still on the flat: aiming, the swinging right boot is put back 4 cm in one frame (3.317 s, x 221, jolt 10.9); running, the left ankle goes 8 cm and the right 5 cm sideways in one frame (1.600 s, x 151, jolt 12.4 to 13.0). The take stays the same there, so it is not a change of take. Run ending above the stairs 9.6 at most (was 12.9).
Low walls: 0 cm in the wall, jolt at most 7.7 in the twelve runs looked at: pass.
Picture: /mnt/project-files/quality/run/before-stairs-and-turn-982c33b5.jpg

## ebc8736a: stairs pass; flat ground as good or better
Stairs, seven runs of six gaits: one tread a step walking and aiming, two running; hips over the slope 89 to 94 cm in the median (was 81 to 86), least 77; jolts at most 10.7 (was 13.0), and only running; walking and aiming 8.1. The jump of the feet just before the stairs is gone. A ball is 3 to 5 cm in a step for 1 to 4 frames in some steps; one stop half way up (aim, delay 3, start 1, 7.90 s) put the left toes 13 cm into the next step for 6 frames. Running down, the shin behind him comes up level at every second step: seen, looks like a man running, left as it is.
Aim on the stairs: gun within .1 degree of the order from -32 to 32; eyes a few cm over the sights. The head is bowed 22 to 37 degrees further down than the gun in every aim (joint and picture agree); on flat ground walking 37, standing 28.
Flat: run, 6 stops (jolts at most 5.7), 42 turns (most .28 s in the air, the same one as before), standing balls 4.4 to 5.5 all as in 982c33b5. Low walls 0 cm, jolt at most 8.5 in 30 runs.
CORRECTION: my "slides" of a first step (13 to 19 cm) and of turning on the spot (19 to 30 cm) in this review were mostly a boot carried along too low, not one dragged while it stood. They are 2.4 to 3.6 cm now that the boots lift; with a stricter height (ball under 5.6 cm) no boot moves more than 4 cm when turning. Aimed stop ahead: 1.2 to 2.9 (was 12 to 14).
Still open: sidestep left on the model drops the hips to 72.6 cm.
Pictures: /mnt/project-files/quality/run/stairs-down-ebc8736a.jpg, stairs-aim-head-ebc8736a.jpg

## 52258ca0: stairs two at a time, head and stairwell: pass at 60 fps, one new fault in the peek
Head: 9 degrees under the gun at every pitch from -32 to 32, standing and on stairs (was 22 to 37): pass, seen in pictures. Two steps at a time running, up and down: seen, looks natural. Hips over the slope 87 to 93 in the median, least 79. Jolts at most 10.7 (the same knee as before, running down). Flat ground: run, stop, corner, turning back to the digit as in ebc8736a; low walls 0 cm, 8.5.
Stopping half way up aiming: both boots stay planted. Pass.
Stairwell (the owner's shock.cpp, run here with six seeds, 162 runs; list: shock-52258ca0.txt): at a steady 60 fps the boots never change their motion by more than 12.6 cm in a frame, and go more than 8 cm into a step only when he turns back running (seeds 1 and 2: 10.5 and 9.5 cm for 4 frames and 1 frame) and when shot in the leg (up to 15 cm, seed 4 walking, for more than .7 s while he limps at the first step). With hitches of .05 to .12 s toes go in up to 24 cm (run, seed 0, 2.81 to 2.90 s), at a steady 20 fps up to 19 cm, at a steady 30 fps 3.8.
NEW: peeking right while aiming, the gun goes 4.5 to 4.8 cm along its barrel in one frame while head and lean stand still (1.600 and 2.783 s, x 51.5 to 56.0, 50.2 to 55.0), and jolts again on each way in and out. In ebc8736a the gun's largest jolt there was 1.8, now 5.8. To the left 1.9. All three delays.
