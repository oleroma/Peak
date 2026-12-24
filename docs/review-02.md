# Review 2: the corner rest, commit f7c297d, 2026-12-24

Based on the code, the 12 test programs (all pass) and `Tests/bar/Corner.cpp`, which rolls the real corner rules past a wall 45 cm ahead with an enemy 9 m away. A separate count of the outline checks the enemy's figure. Nothing has run in Unreal, so how it looks and feels is open.

Verdict: a real step past a key lean, but **not accepted yet**. Items 1 and 2 have to be fixed first.

| # | Finding | Evidence | Pass when |
|---|---|---|---|
| 1 | **The roll goes dead for 3 to 4 degrees, right where the sights line up.** The hips cancel up to 4.5 cm of the lean, so the eye stands still while the hand keeps rolling, and what the enemy sees even falls (edge at 15 cm: 25.5 % at 13 degrees, 21.4 % at 17). After that the eye moves up to 2.2 cm per degree instead of 1.3 | Measured at five edges, 20 degrees/s. The separate count shows the same dip. The thread's own test allows it: it only asks that the eye never goes back | Bar 1.1 and 1.10: 0.7 to 2 cm per degree everywhere past the edge |
| 2 | **Sights flicker close to the wall.** Edge 8 cm from the middle, lean held near 3.8 degrees with a trembling hand: sights go up and down 68 times in about 6 s. Up and down share one limit, 4 degrees | Measured | At most one change |
| 3 | **A free peek remains.** 0.2 s out and 1.0 s in at 19 %: no shot in 12 peeks. Slower or wider peeks are now answered on the third to fifth | Measured | Bar 1.5, together with the enemies' push or new angle |
| 4 | **An unsuspecting guard still sees in steps.** `Look()` uses five fixed points, so the opening's stealth peek doesn't get the smooth measure | Seen in the code | The same outline for noticing |
| 5 | **The gun is not part of what shows**, only the arms | Seen; the thread says so too | Bar 1.6 |
| 6 | **Cost is unknown.** One look takes 113 to 134 sight lines, up from 13, up to 25 times a second for each enemy on the corner; the player's corner search takes 48 a frame | Counted | Under 0.5 ms a frame with five enemies on the 780M |

| Bar item | State |
|---|---|
| 1.1 every degree | Fail: finding 1. The figure itself follows the real outline within 3 points |
| 1.2 roll is enough | Pass in the rules: M4 aimed 0.25 to 0.53 s after the roll starts. Play: open |
| 1.3 less body, more time | Pass, just: 1.13 s at 10 %, 0.56 s at 40 % |
| 1.4 better than stepping out | Pass, by the thread's figures of 17 to 21 % against 63 % |
| 1.5 no free peek | Fail: finding 3 |
| 1.6 no ghost peek | Open: findings 4 and 5, and pictures |
| 1.7, 1.8 lag and steadiness | Not checked in this review |
| 1.9 gun on the corner | Settling time passes in the thread's tests. Wall clipping open: a Glock up to 4 cm in for a few frames is known |
| 1.10 weight | Fail for the view, finding 1. Gun trailing and key easing pass in the rules |
| 1.11 the player knows | Knock and jolt written; open until heard and seen |
