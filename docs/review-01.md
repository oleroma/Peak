# Review 1: commit 94d7fec, 2026-12-24

What this is based on: the code, the 11 engine-free test programs (all pass), a measuring program over the same rules (`Tests/bar/Measure.cpp`), and six preview renders. There are no in-game screenshots yet and nobody has reviewed it by playing. **Seen** means read in the code, measured or visible in a preview. **Inferred** means it needs the game or a person.

Verdict: the rules underneath (ballistics, anatomy, lean geometry) are strong. What the player sees, hears and feels is well below the bar.

| # | Gap, most noticeable first | Evidence | Pass when | Owner |
|---|---|---|---|---|
| 1 | **Firing has no muzzle flash, no light, no smoke and no ejected cases.** In a dark game this is the first thing anyone notices. | Seen: `Fire()` only plays a sound, launches the bullet and kicks the view | Flash and a short light on the walls in the frame of the shot, cases thrown right and bouncing, enemy flashes visible round corners | Build |
| 2 | **Reloading is an empty pose.** The gun dips 28 degrees for 1.7 to 2.7 s; no magazine, hand, slide or bolt moves. | Seen: `UpdateWeapon()` | Magazine out, in, bolt; ammo counts when the magazine seats; can be cancelled; works while leaning | Build, Models |
| 3 | **The gun is glued to the camera.** No lag on turning, no walking motion, no landing, no weight. | Seen: gun = view + slow sway + kick | Gun trails a flick and settles in 120 to 250 ms with one small overshoot; the bullet still goes where the sights point | Build |
| 4 | **The body has no mass.** A sprint of 6.2 m/s stops in 133 ms and 28 cm, about 4.7 g. Walk stops in 100 ms and 12 cm. No landing dip. | Measured | quality-bar.md, section 2 | Build |
| 5 | **Rooms, cars and furniture are flat coloured boxes.** The cars still read as Roblox. | Seen in the bar and car park previews | quality-bar.md, section 6 | Models |
| 6 | **Dead men tip over like a stiff pole**, always around the feet, the same way each time. | Seen: `FallDeg` | Collapse depends on where the bullet hit, body ends in contact with floor and walls | Build, Models |
| 7 | **A free peek exists.** With 19 % of the body showing, 0.30 s out and 0.30 s in draws no shot in ten tries. At 28 %, 0.30 s out and 0.60 s in, also none. Enemies never fire at the corner, never move off the line because of it. | Measured with the enemy's own rule | The same corner used three times is answered: fire at the edge, a new angle, or a push | Build (enemies), Peeking |
| 8 | **The analog lean is judged in steps.** Exposure is 13 points, so leaning from 24 to 28 degrees changes nothing (19 % both), then jumps. Arms and gun can be seen and shot but are never noticed. | Measured | Exposure rises with every degree, arms and gun included | Peeking |
| 9 | **The lean starts and stops dead.** Keys: 290 ms at one constant speed. A fast roll or the mouse: up to the body's limit, 76 ms, head at 5.9 m/s. One to one is right for the gyro; the body and gun need to show the weight. | Measured; the feel is inferred | View stays one to one with the gyro; shoulders, gun and feet follow with mass | Peeking |
| 10 | **Guards stand like shop dummies**: feet parallel, back straight, the whole body turning with the eyes; nearly black from head to toe. | Seen in previews and `SetActorRotation` | Bladed, bent stance; feet stay planted up to about 60 degrees of turn; hands, head and gun separate from the torso at 15 m in the dark | Build, Models |
| 11 | **Sounds are missing**: reload, empty click, bullet impact, near miss, landing, cases, cloth and gear, breathing, fire. | Seen: `PeakSound` has shots, steps, thud, groan, shouts, ringing, music | All present; steps differ by floor material | Build |
| 12 | **The screen reads like a hospital monitor**: heart rate, mmHg, SpO2 and ml/s are always up. | Seen: `PeakHud` | Nothing when healthy; wounds shown by breath, view, sound, blood | Build |
| 13 | **Picture is soft**: 75 % of 720p with FXAA. Whether a guard at 20 m can be read is inferred. | Seen in the settings | quality-bar.md, sections 7 and 9 | Build |
| 14 | **Frame rate is known only as an average**, from before the new models. | 141 to 262 fps on the 780M | 1 % lows during a five-man fight | Build |

Good and to be kept: at the same view past the corner a lean shows 18 % of the body, a step out 63 %. Gyro lean adds no smoothing. Bullets come from the muzzle, and what is drawn leaning out is what can be hit.
