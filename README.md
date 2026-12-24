# Peak

First person shooter for Unreal Engine 5.7 on Windows. Yaw, pitch and **lean** are three equal, continuous gyro axes: rolling the controller bends the torso around the waist, and the camera, the gun and the hitboxes go with it.

## Run it

1. Install Unreal 5.7 and Visual Studio Build Tools with MSVC 14.44, a Windows SDK and a .NET Framework 4.6.2+ developer pack.
2. Build:
   `"<UE_5.7>\Engine\Build\BatchFiles\Build.bat" PeakEditor Win64 Development -Project="<repo>\Peak.uproject" -WaitMutex`
3. Open `Peak.uproject` and press Play, or start it directly:
   `"<UE_5.7>\Engine\Binaries\Win64\UnrealEditor.exe" "<repo>\Peak.uproject" -game -windowed -ResX=1280 -ResY=720`

There is no level file: the game mode builds the city on Unreal's empty `Entry` map. `Content/Python/init_unreal.py` creates the materials the first time the editor opens. Without them the game uses a plain engine material.

The game opens with the story, *The Guest List*. Enter (Share on a pad) skips the party. `-PeakArena` on the command line starts in the leaning tower with every weapon and no story.

Console: `peak.Bots 0` to `peak.Bots 12` sets the number of opponents, `r.ScreenPercentage` trades sharpness for speed, `stat fps` shows the frame rate.

## Controls

| | DualSense / DualShock 4 | Keyboard and mouse |
|---|---|---|
| Look | gyro, right stick | mouse |
| Lean | roll the controller | hold Q / E, or hold Alt and move the mouse |
| Reposition hands without moving | hold L1 | |
| Recentre gyro / gyro on-off | Options / touchpad click | |
| Gyro sensitivity / lean mode | d-pad left, right / d-pad down | |
| Fire / aim | R2 / L2 | left / right button |
| Move / sprint | left stick / L3 | WASD / Shift |
| Crouch / jump | Circle / Cross | C or Ctrl / Space |
| Reload / next weapon | Square / Triangle | R / wheel, 1 to 5 |
| Treat the worst wound | d-pad up | H |
| Show controls | | F1 |

Turn off Steam Input, DS4Windows and similar tools if the game shows no controller: they can hide the pad's motion sensors. Other gamepads work without gyro; hold the left shoulder and use the right stick to lean.

## Layout

- `Source/Peak/Core` holds the rules, with no Unreal in them: gyro, lean, ballistics, anatomy, physiology, weapons and the city.
- `Source/Peak` connects them to Unreal.
- `Tests` checks the rules without Unreal: `cmake -S Tests -B Tests/build && cmake --build Tests/build --config Release && ctest --test-dir Tests/build -C Release`. Every `*Tests.cpp` is its own program. `peak_core_tests --export-map map.json` writes the city out for a viewer.

## Graphics

`Config/DefaultEngine.ini` holds a light profile for integrated graphics, with Lumen and virtual shadows off. The comment there says what to change for a discrete GPU. Weapons and bodies are blocks built from real dimensions; there are no art assets. Sounds are computed at start-up by `Core/Synth.h`.
