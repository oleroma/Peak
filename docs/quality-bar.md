# Peak: the quality bar

Rainbow Six Siege and The Finals set the level of **polish** here, not the design. Being different from them is never a fault. Copying them is a finding. Olex's wishes come first: heavy, smooth, fast and grounded movement; one-shot head and chest kills with real wounds; dark places; no plot; analog lean, never a toggle; and it has to run on an integrated Radeon 780M.

How an item is judged:

- **T** by a test or `Tests/bar/Measure.cpp`. **S** by an in-game screenshot or clip from the PC. **P** only by a person playing.
- Pass or fail, for one named commit. An item without evidence is *open*, never passed.
- Numbers marked **ref** come from the sources at the end. All others are design targets chosen for Peak. Change one with a reason, in this file.

## 1. Peeking: must beat Siege

Matching Siege fails. Siege's lean is a key with fixed positions. Peak's roll is a third aiming axis, and each item below is something a key can't do.

| | Pass when | How |
|---|---|---|
| 1.1 Every degree counts | Past the edge, each degree moves the eye outwards by 0.7 to 2 cm and never lowers what the enemy sees. The enemy's figure stays within 3 points of the real outline. Head, arms and gun included. (Changed in review 2: the first text capped the step at 2 % per degree, but a head coming round an edge really adds about 3 %) | T |
| 1.2 Roll is enough | Hidden, first sight of the enemy, shot, hidden again, with roll and trigger alone | T, P |
| 1.3 Less body, more time | Showing 10 % buys at least twice the time before the first shot of showing 40 %, on one smooth curve | T |
| 1.4 Better than stepping out | With the same view past the edge, a lean shows at most a third of what a step shows. Now 18 % against 63 % | T |
| 1.5 No free peek | The same peek three times in a row at one corner is answered: fire at the edge, a new angle, or a push. A first fast peek stays cheap. Out for 0.2 s and in for 1 s, ten times, counts too | T |
| 1.6 No ghost peek | Whoever can shoot can be seen and shot. Drawn body, hit body and noticed body agree within 2 cm, gun and arms included. Siege had to move its camera to the middle of the head for this (**ref 1**) | T, S |
| 1.7 No added lag | Roll reaches the picture in the frame its sample arrives. No smoothing on the lean itself | T |
| 1.8 Steady | A resting pad drifts less than 1 degree of lean a minute. A held half lean stays within 0.5 degrees | T |
| 1.9 Gun on the corner | Contact settles in under 200 ms, moves the aim point by less than 0.3 degrees, leaves at once. Never through the wall. Left and right alike | T, S |
| 1.10 Weight | The view follows the hands one to one. Shoulders, gun and feet follow with mass. Keys ease in and out, 200 to 300 ms to full | T, S |
| 1.11 The player knows | How much of them shows can be told without a meter: gun or shoulder on the edge, cloth on the wall, rumble | S, P |

## 2. Movement

| | Pass when | How |
|---|---|---|
| 2.1 Answers at once | Speed changes in the frame of the input | T |
| 2.2 Starts with weight | Walk to 95 % in 180 to 260 ms, sprint in 450 to 700 ms | T |
| 2.3 Stops with weight | Walk in 160 to 220 ms and 20 to 30 cm, sprint in 350 to 500 ms and 90 to 140 cm. No sliding after that | T |
| 2.4 Speed | Walk 2.8 to 3.3 m/s, sprint 5.0 to 6.2, aiming 2.0 to 2.4. Siege: 2.85 to 3.1, 4.25 to 5.0, and 2.34 (**ref 2, 3**; the first two from a player's guide) | T |
| 2.5 The view has a body | Steps, landing, and stops can be seen in view and gun, and never move the aim point by more than 0.2 degrees while aiming. A slider turns view motion down to zero | T, P |
| 2.6 Nothing catches | No snagging on door frames, steps or rubble along the whole route | T, P |
| 2.7 Never trapped | No animation takes control away. Siege's own rule: never die because of something the game did (**ref 4**) | T |

## 3. Gun feel

| | Pass when | How |
|---|---|---|
| 3.1 Shot | Sound, flash, kick and bolt in the frame of the trigger; light on nearby walls; case thrown | S |
| 3.2 Weight | Gun trails a flick, settles in 120 to 250 ms with one small overshoot. The bullet goes where the sights point at every moment | T, S |
| 3.3 Aim time | 0.15 to 0.45 s, longer for longer guns. Siege's test server values: pistol 0.20, SMG 0.30, rifle 0.40 (**ref 5**). Peak's 0.14 to 0.28 is a choice, not a fault | T |
| 3.4 Reload | Magazine, hand and bolt move; rounds count when the magazine seats; can be cancelled; works while leaning | S |
| 3.5 Each gun is itself | Five guns can be told apart by kick, sound and sight picture alone | P |

## 4. Hits and bodies

| | Pass when | How |
|---|---|---|
| 4.1 Head | Dead in the same frame, gun falls | T, S |
| 4.2 Chest | Out of the fight at once; sometimes a spasm of fire in a random direction | T, S |
| 4.3 Leg | Goes down, shoots back after the shock | T, S |
| 4.4 Told by sight | From 10 m, head, chest, arm and leg hits look different | S |
| 4.5 Collapse | Depends on the hit and the motion. Rests on floor and walls, no floating, no limbs through walls. Three deaths in a row look different | S |

## 5. Enemies

| | Pass when | How |
|---|---|---|
| 5.1 Fair | An enemy who doesn't expect the player needs 0.6 s or more from seeing to shooting. Every death can be explained | T, P |
| 5.2 Dangerous | A standing player in the open at 9 m is shot at within 0.5 s by a gun already on the spot | T |
| 5.3 They think | In a one-minute fight at least three of: hold an angle, fire at the last known edge, change place, flank, push, call out, fall back | T, S |
| 5.4 They are heard | Steps, voices and gear give direction and floor before contact | T, P |
| 5.5 Never stupid | No standing at walls, no shooting mates, no more than 2 s stuck | T |

## 6. Environment and animation

| | Pass when | How |
|---|---|---|
| 6.1 Within arm's reach | Door frames and corners hold up at 30 cm: bevels, wear, at least 5 texture pixels per cm | S |
| 6.2 No bare boxes | No large flat single-colour surface at eye height | S |
| 6.3 Left minutes ago | Each room shows what people were doing. Untouched rooms and burning ones both exist | S |
| 6.4 One style | Nothing in a picture looks like it came from another game | S |
| 6.5 Feet | Planted feet slide less than 3 cm | S |
| 6.6 Turning | Head and gun lead, feet follow after about 60 degrees. No whole-body spin | S |
| 6.7 Transitions | No visible pops | S |

## 7. Light and reading the dark

| | Pass when | How |
|---|---|---|
| 7.1 Readable | A guard at 15 m stands out from what is behind him in every fighting space, by light, rim or movement; at 5 m head, hands and gun can be told apart | S |
| 7.2 Dark on purpose | Each room has a visible light source and a darker way through. No pure black over more than a third of the picture | S |
| 7.3 Same for both | Darkness hides the player from enemies as much as enemies from the player | T |

## 8. Sound

| | Pass when | How |
|---|---|---|
| 8.1 Complete | Shot, tail, case, reload, empty click, impact by material, near miss, steps by floor, landing, gear, breath, fire | T |
| 8.2 Tells the way | Sound comes through the doorway or hole it would really come through, not straight through the wall. Siege does this with paths through nodes (**ref 6**) | T, P |
| 8.3 Same frame | A sound starts in the frame of its cause | T |

## 9. Speed and stability

| | Pass when | How |
|---|---|---|
| 9.1 Radeon 780M | 1080p output, five-man fight: average 90, 1 % low 60. The Finals averages 70 there at 1080p Low (**ref 7**) | S |
| 9.2 RTX 5060 | 1080p, full profile: average 144, 1 % low 100. For scale, The Finals averages 126 at 1080p High on a laptop RTX 4060 (**ref 7**) | S |
| 9.3 No hitches | No frame over 33 ms in ten minutes after loading | S |
| 9.4 Whole route | Three complete runs without crash, stuck state or lost input | S |

## Sources

1. PCGamesN on Siege's lean camera change: https://www.pcgamesn.com/rainbow-six-siege/rainbow-six-siege-lean-spam
2. Player guide to Siege speeds, calculated and since removed from Steam, so approximate: https://steamcommunity.com/sharedfiles/filedetails/?id=3200464877
3. Ubisoft, Y7S4 notes, aiming speed: https://www.ubisoft.com/en-gb/game/rainbow-six/siege/news-updates/1ijmpKD6RrqMiD5VrEqt1i
4. Ubisoft, cover and lean, 2014 and before release: https://www.ubisoft.com/pl-pl/game/rainbow-six/siege/news-updates/4MERFPCTtVYWfVgtrZX6iu/behind-the-wall-series-cover-and-lean
5. PC Gamer, aiming times on the test server, which may differ from today's game: https://pcgamer.com/rainbow-six-siege-is-tinkering-with-ads-times-on-all-weapons-and-other-big-changes
6. Game Developer, sound in Siege: https://gamedeveloper.com/design/game-design-deep-dive-dynamic-audio-in-destructible-levels-in-i-rainbow-six-siege-i-
7. Notebookcheck, The Finals: https://www.notebookcheck.net/The-Finals-review-Laptop-and-desktop-benchmarks.785549.0.html

Not found: a published lean time or click-to-picture delay for either game.
