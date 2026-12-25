# Review 10: motion and flanking (a8beae6), 2026-12-25

Seen: two sheets of 10 pictures a second, drawn outside Unreal (`preview_run`, `preview_falls`). Run by me: 23 of 23 test programs and all bar programs. K3 numbers and frame rates are the build thread's. Nothing here has been seen in the game yet.

**Verdict: people now move like people with weight. Start of the run, the gun across the chest, the fall after a chest hit and the wounded man who sits, holds his leg and still shoots are what Olex described. Two poses break it, and both are already in work.**

## Settled

| Item | Now |
|---|---|
| K3 flanking | **Pass.** Guards come round to 124, 163 and 180 degrees in the office, the bar and the lobby. In restaurant and hotel they reach 86 and 88: rooms with one way in, fair |
| Run | **Pass as preview**: he leans in, the gun comes down across the chest within 0.3 s, long strides with both feet off the ground |
| Chest hit | **Pass as preview.** Down in about 1 s, shots go up or into the floor while he cramps. Falls differ with the direction and when he runs |
| Head hit | **Pass as preview**: no reaction, he drops within 0.7 s |
| Thigh, belly | **Pass as preview** apart from R2: sits down, holds the wound, shoots again, passes out. Olex's rule is visible |
| Sprint | Stop 492 ms and 137 cm, start 662 ms: **inside the bar, at its heavy end** (350 to 500 ms, 90 to 140 cm; 450 to 700 ms). Not one step heavier |
| Corner | Shares, head on the eye, aim at a step: unchanged |

## Findings

| # | Finding | Change | Pass when |
|---|---|---|---|
| R1 | After a sprint the legs shoot forward and the waist stretches, 5.3 to 5.5 s (known, in work). In the front view he also stands on one leg, leaning | Two or three short braking steps, hips over the feet | The same sheet |
| R2 | Hit in the thigh he sits on an invisible chair at 0.3 to 0.4 s (known, in work) | The hit leg gives way first, he goes down over that side, a hand to the floor | The same sheet |
| R3 | **Walking got slower to answer, outside the bar.** 330 cm/s: to 95 % in 317 ms (was 275, bar 180 to 260); stop in 292 ms and 38 cm (was 279 ms and 34 cm, bar 160 to 220 ms and 20 to 30 cm). Out of cover and back takes 921 ms instead of 875 | Weight belongs to running. Give the walk its old values back, better the bar's; keep the sprint as it is | `Body.cpp`: 330 cm/s to 95 % within 275 ms, stop within 34 cm, side step back within 875 ms, or better |
| R4 | 5060 in single runs: 140 average and 102 worst 1 %. The bar is 144 / 100. That is 9 % lost in one build | Find what cost it before adding more: concrete, hit shapes, light on people, or falls | Three 60 s runs in a row, average 144 or more, worst 1 % at 100 or more |

R3 is the only one that touches how the game answers the player, so it comes first.

## Retest at f6fe26b (01:45 UTC)

23 of 23 test programs pass here.

- **R3 fixed, better than before the loss.** 330 cm/s: to 95 % in 213 ms, stop in 229 ms and 28.5 cm (to 5 cm/s, my measure), side step out of cover and back in 796 ms. Sprint: stop 429 ms and 130 cm, start 662 ms. Quick at the corner, heavy at speed: this is what Olex asked for. The aimed gun at a step moves 0.13 cm (was 0.11), accepted. A foot sliding up to 3 cm in the quickest step back: accepted.
- **R1 pass** as preview: he plants two feet, hips over them, no stretched waist. Turning round from a sprint reads well too.
- **R2 pass** as preview: the hit leg gives way, he goes down over a hand on the floor. Later he looks down at the wound.
- **R4 open: fails** by the build thread's own three runs (5060: 129 to 141, 92 to 97; 780M: 106 to 112, 75 to 90). What I could rule out by measuring the engine-free code here, 1876e21 against now: the gait costs 3.5 instead of 1.7 microseconds a person, so about 11 microseconds a frame for six people; ground lookups are the same, 1.5 to 1.8 a person; the city has 28,583 blocks instead of 27,541 and 17,176 props instead of 17,094. None of that is a tenth of a frame.
- A guess, not measured: the 780M lost as much as the 5060, and it is limited by drawing. So part of the loss may be in drawing (concrete, the new material input for light on people) or simply in the number of guards alive and near, since they come round now. Compare with the same number of guards in view.
