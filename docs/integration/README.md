# Wiring the new parts into PeakCharacter

Remove this folder when all of it is in the game.

1. Gait (`Core/Gait.h`): add a `Gait` member. After lean and posture, fill `GaitInput` and call `Update(Pose, In, Dt, Ground)`; `Ground(x, y, nearZ)` traces down and returns a `GroundPoint`. It replaces the old updates of `StridePhase`, `StrideAmount` and `FallDeg`. It must run on the phase of `Core/Motion.h` (right foot lands at pi/2, left at 3 pi/2) and on `Pace::StrideCm`; `BodyInMotion()` has the values.
2. `EyeLocation` uses `Pose.EyePoint()`, `HeadLocation` uses `Pose.TrunkPoint({0, 0, 166})`. For the player the smoothed eye of the movement code stays the camera; aim and camera share one point.
3. After placing the gun call `HoldGun(Pose, Grip)` every frame, then `PlaceBody`. On death the gun drops.
4. On a hit `Gait.Hit(zone, directionInTheBodyFrame, 0..1)`, on firing `Kick(degrees)`, on respawn `Reset()`.
5. Looks: `PeakShapes` caches per look and passes `LookOf(i)` to `MakeBodyModel`; colours go to the materials, `Stature` to `GaitInput`.
6. Gun handling: `character_steps.cpp` here. The member `Left` of `GunHold` (step 0) and the material `M_Gun` are in already.
7. Muzzle flash, in `Fire()` beside the shot's sound: `Game->Effects()->MuzzleFlash(Muzzle, Bore, EnergyJ(Round, Round.MuzzleVelocity) * Round.Projectiles, IsPlayerControlled())`.
8. Sound, on `Game->Sound()`: `Footstep(Feet, StepGait, Weight)` per footfall in place of `Step`; `Land(Feet, FallSpeed)`; `Handle(Weapon, GunStage, At)` from the gun handling's sound events, also for the empty click; `SetBody(Exertion, HeartRate, Hurt)` each frame for the player; `CaseDrop(Weapon, At)`; in PeakBallistics `BulletPass`, `Impact`, `Ricochet`, `ImpactBody`.
9. Reload is cancelled by firing (when a round is chambered), sprinting or switching guns; rounds count when the magazine seats.
