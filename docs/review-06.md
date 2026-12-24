# Review 6: d9c7d33 on the PC and c057384 in the rules, 2026-12-24

Seen: 20 of the game's own pictures and 2 previews. Measured by me: the rules at c057384, 18 of 18 test programs pass. PC figures are the build thread's.

**Verdict: the corner is now shown on the PC and it works, gradually and in a real doorway. Frame rates are within a hair of the bar in a furnished fight. One new hole in the peeking rules: in the dark, short peeks are free for ever. People and hands still fail.**

## Settled

| Item | Now |
|---|---|
| I1 guard who doesn't shoot | **Fixed**: within about 0.05 s of the rules in light at 5, 10 and 20 m |
| I2 "half a lean" | **Settled**: the picture was wrong, not the lean. The head moves 9.5, 20, 25, 35, 44 cm at 7, 14, 18, 25, 32 degrees |
| I3 the peek | **Pass.** Hidden upright at 30 cm, gun round the frame first, then the eye behind the sights with the enemy in them at 25 and 32 degrees, 20 to 24 % showing. At 22 cm I accept 42 % at full lean, because the eye is already past the edge at about 16 degrees and the player chooses how far to go |
| I4 shot flash | **Pass**: the guard is easy to make out in the frame of the shot |
| I5, I6 | **Pass** in the game's own pictures |
| I7 street | **Pass.** Indoor walls still blank |
| I9 | **Pass** at 10 m. The 20 m picture has a fire in front of him, so it proves nothing |
| I10 M4 sight | **Pass**, about 80 pixels |
| J4 whole walk | **Pass**: 2 deaths, 22 kills |
| Radeon 780M, furnished fight | **Pass**: 135 average, 1 % low 101, longest frame 14.4 ms |
| RTX 5060, furnished fight | 147 average, 1 % low 98, longest 14.3 ms. **Accepted**, 2 below the bar and the longest frame is far under 33 ms. Don't let it fall further |
| Tactics in a minute | **Pass**: more than three |

J1 to J3 and the new bus and van are not judged in the game yet. The previews of bus and van are far better than the white blocks now in the street.

## Findings

| # | Finding | Evidence | Change | Pass when |
|---|---|---|---|---|
| K1 | **In the dark at 10 m or more, short peeks are free for ever.** Danger fades between looks faster than a dark figure adds it, so knowing the corner doesn't help the guard | `Tests/bar/Repeats.cpp 0.12 1000`: 0.2 s out and 1 s in, at 12, 19 and 28 % showing: no shot in 20 peeks in all 400 runs. In light the same 19 % is shot at on peek 5. At 5 m it is fine. The guards' other answers (edge fire, pushing) are not in this test | The dark should slow the first notice, not hide a corner that is known. I tried this: over the first two repeats, raise how well he stands out to at least 0.85. At 10 m the 19 % case is then shot at on peek 6, the 28 % case on peek 5 | At light 0.12 and 10 m, 0.2 s out at 19 % is shot at within 8 peeks in nearly all runs. A first look in the dark stays as safe as now |
| K2 | **The PC shows more of the player than the rules do**: 33 and 42 % at 25 and 32 degrees with the edge at 22 cm, where my test of the rules gives 23 and 31 %. At 30 cm the gap is smaller | Build thread's figures against `Tests/bar/Corner.cpp` | Find the difference: door frame thickness, where the guard stands, or his number of sight lines. If it is only the place, say so | Same place, same angle: within 4 points |
| K3 | **No flanking** in the measured minute | Build thread. In the code a man only goes round if he stands at a post that has a planned way round and a mate sees the enemy | Log which condition says no | Seen at least once in three fights of a minute |
| K4 | **Aimed Glock: still not hands.** From behind they look like crossed legs. The 870's right hand is better but has hard edges | `g3_glock_aim`, `g4_m870_aim` | The one-piece hands now in work | Reads as two hands at a glance |
| K5 | Flames are smooth blobs, also on roofs, and near surfaces beside them burn out to flat orange | `t_3`, `t_4` | Already in work. Thin, torn tongues that move; less light very near the fire | No blob outline |
| K6 | Guards still stand straight-legged and face on in the corridor and by the sofa, not in the new bladed stance | `a2_guard_close`, `f_0before` | Use that stance whenever the gun is up | |

Still first for looks: **people** (I8).

## Retest of K1 at c68bbf3

**Fixed**, measured by me: light 0.12, 0.2 s out and 1 s in. At 10 m the 12, 19 and 28 % cases are shot at on peek 6, 5 and 4, with no free run in 400. At 20 m 19 and 28 % are shot at on peek 7 and 6. 12 % at 20 m stays free, as it does in full light: that is distance, and I accept it. Peeks in light are unchanged, and a first look in the dark is as safe as before. 18 of 18 test programs pass. Not on the PC yet.
