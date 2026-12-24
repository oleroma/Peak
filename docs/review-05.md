# Review 5: the first build on the PC (14ba977) and the rules at f1b3542, 2026-12-24

Seen: 39 of the game's own pictures (1280x720, High, RTX 5060) and 9 previews. Measured by me: the rules at f1b3542, 18 of 18 test programs pass. Frame rates and movement on the PC are the build thread's figures. Nobody has judged a fight by eye yet.

**Verdict: the first build that is a game. Movement passes. The corner is accepted in the rules but not yet shown on the PC. Looks do not pass: people and hands are furthest off, then the shot flash, blank walls and water on every floor.**

## Settled

| Item | Now |
|---|---|
| Movement on the PC | **Pass.** Jog 95 % after 267 ms, stop 283 ms / 32 cm; sprint 533 ms up, 400 ms / 95 cm stop. It matches the rules |
| Aim at a jog | **Pass**, within 0.2 degrees |
| H1 seeing over cover | **Fixed in the rules**: eye against drawn head 0.1 cm standing, at most 0.6 cm up and 0.2 cm sideways in the leans and speeds I ran, 3 cm forward when aiming. Not on the PC yet |
| H2 reload off screen | **Pass** in the previews: M4, AKM, Glock and 870 all read as magazine or shell out, in, bolt |
| H3 aimed hands | **Better, not done.** 14ba977 has the two knees, and a fist covering much of the lower right with the 870. The f1b3542 previews read as hands; thumbs are still lumpy |
| Radeon 780M | **Pass**: 132 average, 1 % low 105 (bar 90 / 60) |
| RTX 5060 | **Just misses**: 144 average, 1 % low 92 (bar 144 / 100) |
| Sight checks | **Pass**: 0.46 ms in the worst 1 % on the 780M |

Both frame rates are from the open arena. A fight on a furnished floor is not measured.

## Findings, most important first

| # | Finding | Evidence | Change | Pass when |
|---|---|---|---|---|
| I1 | **At 10 degrees of lean and 10 m nobody shoots within 1.5 s** | Build thread, on the PC. In the rules a waiting guard shoots after roughly 0.5 to 1.2 s | Log what the guard sees, his notice level and what holds the shot, beside the rules' numbers for the same place | The PC is within 0.15 s of the rules at 10, 20 and 32 degrees, at 5, 10 and 20 m |
| I2 | **"Half a lean" looks like a full one.** From the enemy's side the head is the same distance past the edge in both pictures (about 64 pixels). By the rules the eye moves 22 cm at 16 degrees and 43 cm at 32 | `c_r2_half_foe`, `c_r4_fullaim_foe`. Seen, cause unknown: wrong caption, or the lean fills up too early | Print the real angle in the picture. If the picture was not at 16 degrees, take it again; if it was, this is a fault in what makes Peak special | Five pictures at 6, 12, 18, 24, 32 degrees with five clearly different head positions |
| I3 | **The corner pictures do not show a good peek.** The body stands half out before leaning: 38 % seen upright, 70 to 74 % leaned | Same pictures. The rules give 0 to 4 % upright and 24 to 33 % at full lean with the edge 22 to 30 cm from the body's middle | Take them with the edge 22 and 30 cm away, in a real doorway, not at the grey test block | Hidden upright, one third or less at full lean, gun clear of the wall, enemy in the sights |
| I4 | **A shot turns the room white.** Floor, near wall and armchair lose all detail, just when the player needs to see the target | `h0_m4_1fire01` against `g0_m4_hip` | The flash light is 130 candela over 13 m. Try a quarter of it, or limit what it adds in lit rooms | In the frame of a shot, a guard 5 m away in front of a pale wall is still easy to make out |
| I5 | **Water on every floor.** The same puddles lie in offices, the hotel, the lobby and the "untouched" flats. Olex asked for places left moments ago | `s01`, `s12`, `s15`. `init_unreal.py` puts puddles on whatever lies level (`Wet` = 1.0) | `Wet` 0 indoors by default; only near broken windows, burst pipes and on the street | Untouched flats, hotel and lobby are dry |
| I6 | **Every door frame has a second, darker plank showing through it**, over the opening and at the feet | `a0`, `s01`, `s02`, `s04`, `s08`, `s14` | Two pieces share one place or one shadow is wrong; draw one | No patch on any frame |
| I7 | **Walls and high-rises are blank.** Doorway pictures are half plain cream wall; the street is a tall blank wall with glowing rectangles stuck on it | `s04`, `s08`, `s15`, `s16_street_3`. H4 is still open | The models thread's surfaces first. On the street, set windows into the wall with frames and dark ones between | Bar 6 |
| I8 | **People are still dolls.** The guard's new bladed stance and gear are right, but he is one tone of smooth plastic, with ragged edges at hips, elbows and shoulders, his stock at the chin, and his front hand flat under the gun | `after_2m_crew`, `after_2m_guest` | Real bodies and clothes from the models thread. Until then: cloth, gear and skin in clearly different tones, stock into the shoulder, fingers round the handguard | At 2 m nobody would call him a toy |
| I9 | **A guard at 10 m on the dark street is hard to find**, and at 20 m he only shows because a fire is behind him | `z_guard_10m`, `z_guard_20m`. 5 m is fine | Not brighter guards: light behind and beside the places where they stand. A guard must not see the player where the player can't see him | Found within a second at 20 m by somebody who doesn't know where to look |
| I10 | **M4 sight still too small**: opening about 40 pixels of 1280 | `g0_m4_aim` | As in review 4: eye closer, thin ring, out of focus | Opening at least 72 pixels |
| I11 | Small: flames are one smooth teardrop per car, blood is perfect discs, the rebar walls end in even saw teeth | `z_guard_05m`, `z_dead`, `g0_m4_hip` | Several flames of uneven shape, ragged stains, uneven breaks | |

## Wanted from the next PC build, in this order

1. I1 and I2 with numbers, since both touch peeking.
2. f1b3542 or later, with H1 to H3 in the game's own pictures.
3. A five-man fight on a furnished floor at 1080p on both cards, with the longest frame. On the 5060, find what the 1 % low waits for: the 780M's is higher, so it is probably not the fight's own work but something in High (my guess, not measured).
4. The tactics used in one minute of that fight, logged. Bar: at least three.

Not judged: sound, feel, a real gyro, and anything from the models branch, which is not pushed yet.

## Retest at d9c7d33 (code and previews; not built in Unreal yet)

18 of 18 test programs pass. My numbers for eye against head, movement and aim are as good as before; a player who peeks again and again is still shot at.

| # | Now |
|---|---|
| I1 | **Open, but there is a likely cause.** When only an elbow or the gun showed, the guard aimed at the hands, which could be behind the wall, so he had no free line. He now aims at a point he really sees. My reading of the code; needs the PC numbers |
| I2, I3, I8 | Open |
| I4 | **Fixed in the code**, 130 to 32 candela. Needs the picture of a shot |
| I5 | **Fixed in the code**, dry in the previews of flat, office, lobby and hotel |
| I6 | **Fixed in the code**, and the cause was found. No patch in the hotel preview |
| I7 | **Street: pass in the previews**, a real street now. Walls indoors: still blank, clearest in the hotel corridor |
| I9 | **Street: pass in the preview** at 11 m, by light behind him. 20 m and indoors open |
| I10 | About 75 pixels by the build thread's sums; bar is 72. Needs the picture |
| I11 | Walls done. Flames (still a cone on the car) and blood open |
| Long frame | The clean-up is out of the fight. Needs the frame rates again |

Cars, sofa, armchair and desk: **pass** at the distance shown.

| # | New | Change |
|---|---|---|
| J1 | Office and hotel carpets are large soft smears that read as fog or damp | Fine weave you can see at 1 to 2 m, much weaker clouds |
| J2 | The parquet's grain is wavy and too coarse, like zebra stripes, near the camera | Finer, straighter, less contrast |
| J3 | Screens of the television and computers are pure white rectangles, the brightest thing in the room | A dim picture, a lock screen or a "no signal" |
| J4 | The city layout changed a lot (pavements, house fronts, furniture) | Run the whole walk from the top floor to the street again before calling it playable |
