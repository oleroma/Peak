# Off Kilter

First person shooter for Unreal Engine 5.7 on Windows. Yaw, pitch and **lean** are three equal, continuous gyro axes: rolling the controller bends the torso around the waist, and the camera, the gun and the hitboxes go with it.

The game was first called Peak. The repository, the project file, the code and the switches still are.

## Run it

1. Install Unreal 5.7, best 5.7.4 or newer (before 5.7.3 Lumen and MegaLights can draw lines across the picture, before 5.7.4 traced rays can stop the game), and Visual Studio Build Tools with MSVC 14.44, a Windows SDK and a .NET Framework 4.6.2+ developer pack.
2. Build:
   `"<UE_5.7>\Engine\Build\BatchFiles\Build.bat" PeakEditor Win64 Development -Project="<repo>\Peak.uproject" -WaitMutex`
3. Open `Peak.uproject` and press Play, or start it directly:
   `"<UE_5.7>\Engine\Binaries\Win64\UnrealEditor.exe" "<repo>\Peak.uproject" -game -windowed -ResX=1280 -ResY=720`

There is no level file: the game mode builds the city on Unreal's empty `Entry` map. `Content/Python/init_unreal.py` creates the materials the first time the editor opens, and turns the walls and the generated props into models that Nanite and Lumen understand. Without them the game uses a plain engine material and builds the props itself. Start the editor once after every update, before the game.

The game opens on its start screen, above the burning city. Play begins when you wake up on the top floor. Find the pistol, cross into the fallen tower and get down to the street. Dying puts you back at most five floors; after a moment any press starts you again. `-PeakNoTitle` on the command line, or `peak.Title 0`, goes past the start screen, for tests that play by themselves. `-PeakParty` on the command line plays the party before it, which Enter (Share on a pad) skips. `-PeakArena` on the command line starts in the leaning tower with every weapon. `Play Playground.bat` (`-PeakPlayground`) starts in a small place with stairs, corners and a low wall, to look at how the invaders move.

Console: `peak.Bots 0` to `peak.Bots 12` sets the number of opponents, `peak.Quality 0` to `peak.Quality 3` tries a graphics level (-1 goes back to the one in the settings), `r.ScreenPercentage` trades sharpness for speed, `stat fps` shows the frame rate.

## Controls

| | DualSense / DualShock 4 | Keyboard and mouse |
|---|---|---|
| Look | gyro, right stick | mouse |
| Lean | roll the controller; with the gyro off hold L1 and use the right stick | hold Q / E, or hold Alt and move the mouse |
| Pause the gyro to bring your hand back (ratchet) | hold L1 | Tab, with a phone or pad in the other hand |
| Recentre gyro / gyro on-off | Options / touchpad click | T / G |
| Gyro sensitivity / lean mode | d-pad left, right / d-pad down | |
| Fire / aim | R2 / L2 | left / right button |
| Shoot round a corner | hold R1 | hold the thumb button (mouse 4) or V |
| Gun to the other hand | R3 | F |
| Move / sprint | left stick / L3 | WASD / Shift |
| Crouch / jump, or over a low wall in front of you | Circle / Cross | C or Ctrl / Space |
| Reload / next weapon | Square / Triangle | R / wheel, 1 to 5 |
| Bandage the worst wound | d-pad up | H |
| Menu: settings, last checkpoint, credits, quit | Share / Create, or View | Esc |
| Show controls | in the menu | F1 |
| Debug and tuning window | L1 and Share / Create, or LB and View | F2 |

Turn off Steam Input, DS4Windows and similar tools if the game shows no controller: they can hide the pad's motion sensors. Other gamepads work without gyro; hold the left shoulder and use the right stick to lean.

## Sensitivity

Everything is in the settings (Esc, Share / Create, or View). Arrow keys, d-pad, left stick or the mouse work them, and the line at the bottom says what the chosen setting does, in numbers. They are saved when you leave the menu. The page for sensitivity shows on its right side what your hands do at that moment, so you can try a value before you play.

- **Mouse**: the hint says how many centimetres turn you round once.
- **Stick**: degrees per second with the stick pushed all the way.
- **Gyro: Turn, Up and down, Lean**, each on its own. At x 3.00 the view turns 3 degrees for each degree your hand turns, so 120 degrees of the hand are a full turn. At x 1.00 one turn of the hand is one turn in the game.
- **While aiming**: look speed over the sights, for all of them. Leaning stays the same.
- **Lean by key**: how far Q and E lean you. In the game, the wheel changes it while you hold one of them.

The **ratchet** is for a turn that is wider than your wrist: hold L1 (LB with a phone, Tab on the keyboard), bring your hand back, let go. The view and the lean wait meanwhile, like lifting a mouse.

**Lean follows** the ground, or the ratchet. With the ground, the body is tilted as the controller really is, measured by gravity, so level is always upright; after the ratchet the body glides back to that. With the ratchet, roll works like turning: only movement counts, and the lean stays where you left it. D-pad down changes between them.

The names of keys on the screen are those of the device you used last. Hints say what to press when you first need it, and stop once you have done it. They can be turned off under Picture and sound.

## Debug and tuning window

F2, L1 and Share on a Sony pad or a phone, LB and View on other pads, or "Debug and tuning" in the menu. It floats over the running game and changes how it feels at once: lean, gyro and ratchet, movement and inertia, recoil, aiming, enemies, damage, graphics, sound, cheats such as slow motion, and views such as the numbers behind it all.

- **Mouse and keyboard**: drag the bars, right-click a line for its default, drag the title to move the window. Or the arrow keys, Page up and down for the next section, Enter, and Backspace for the default. A click beside the window plays on with the window left open; F2 takes it in hand again, and closes it when it is.
- **Pad or phone**: the d-pad chooses and changes, Cross presses, Square is the default, Circle plays on. Sticks, triggers and gyro keep playing meanwhile, so a value can be felt while it changes.
- The mark on a bar is the default. "Copy, paste and reset" at the end compares your values with the defaults, copies them as text for a message, takes such a text back, and resets all.

Values are kept in `Saved/PeakTuning.txt`. `-PeakNoTitle` starts without them, so tests always play the game as it is meant to be.

A new value is one line where it is used, and is in the window, the file and the copied text by itself:

```cpp
inline Tuned HandReach{"Corners", "Hand reach", 32.0, 10.0, 60.0, 1.0, "cm", "How far beside the eye the arms hold a gun."};
```

`Core/Tuning.h` explains it, also for switches and choices.

## Working a corner

Peeking has no button. It follows from the lean, one continuous movement from cover to full view.

1. Stand close behind an edge and roll towards it. The gun goes to the edge first and rests there while your head is still hidden. Pull the trigger now and you fire blind: wide, with a hard kick, and only your arms can be hit.
2. Roll on. The gun stays on the edge and your head comes round to the sights. Aimed at rest, the gun sways and kicks much less.
3. Roll farther to see and show more. Roll back and you are hidden again.

Holding aim near an edge or over a sill rests the gun too. Crouched behind low cover, aiming brings you up just far enough to shoot over it. Walking, reloading or being hit takes the gun off the edge.

### Only the gun

Hold **R1** (RB, mouse 4 or V) behind an edge, without aiming, and only the gun goes round it. The body leans to the edge if it has to, then the picture stands still, and what turned the view now turns your hand: yaw, pitch and the roll of your wrist. The gun goes to the far hand by itself, the left one at a right corner. A line from the barrel shows which way it points and nothing about what is there.

Let go and the view is yours again from where it stood, or press aim and your head comes round as far as you roll. It is slower than a peek, wide and hard to hold, and arms and gun can be hit. A long gun turns less far in, because its barrel meets the wall. While you reload, walk off or are hit, the gyro turns the view; if you still hold the button, the gun goes out again afterwards. Under "Corners" in the tuning window (F2) it can also start by itself.

You hunch there with your head down behind your arms, the gun tilts towards you, and without a shoulder behind it a long gun kicks far harder. "Body hunches", "Gun tilts" and "Gun jumps" under "Corners" set how much.

Behind something low, from about chest height up to your own, the same button goes over the top: you duck until your head is hidden and lift the gun over it. Leaning to an end of it goes round that end instead. "Shoot over low cover" under "Corners" turns it off.

What enemies react to is the share of your outline that they can see, arms included, and for how long. Coming out at the same place again and again gets you shot.

## Phone as the gyro (GyroPhone)

A phone running GyroPhone can replace the pad's motion sensors.

1. Start the GyroPhone companion on the PC and connect the phone. It serves motion as "DSU" (cemuhook) on `127.0.0.1:26760`; the game finds it by itself, also when it starts later.
2. The start screen says in its lower right corner "Phone: gyro" once motion arrives, and whether GyroPhone was found without a phone. During play a line at the top right tells when that changes.
3. Hold the phone the way you want to play and press Options, Menu or T to recentre. Upright comes from gravity and needs no recentring.

A phone preset that puts its buttons, sticks and triggers into the same DSU packets needs no virtual controller: the first touch makes the phone the controller, with the DualShock 4 column above (L1 is the ratchet that holds the gyro still). Without such a preset, buttons and sticks come from GyroPhone's virtual controller or any other pad. A Sony-style pad keeps all its buttons, and its own motion is ignored while the phone sends. On an Xbox-style pad, only while the phone sends: LB holds the gyro still (with the gyro off it leans with the stick, as without a phone), Menu recentres, the settings turn the gyro on and off, d-pad left and right set the sensitivity and d-pad down the lean mode.

Radio brings the phone's motion in bursts. The game plays it as evenly as your hand made it, as much later as the line needs, at most 25 ms; through longer holes the view goes on by itself for up to a tenth of a second ("Phone: even out" and "Phone: waits at most" under "Gyro" in the tuning window). Every ten seconds the log says how the samples come: `Peak: phone motion`. If it says more than 20 ms late, use a cable or 5 GHz Wi-Fi.

If the phone goes silent for half a second, a connected Sony pad's own gyro takes over. Each change of source recentres.

To use another address, or none, put this in `Saved/Config/WindowsEditor/GameUserSettings.ini`; the host must be a numeric address:

```ini
[/Script/Peak.PeakPlayerController]
bPhoneGyro=True
PhoneGyroHost=127.0.0.1
PhoneGyroPort=26760
```

Without a phone, `python Tests/fake_dsu_server.py` turns right and back, looks up and back, and leans right and back, over and over.

## Layout

- `Source/Peak/Core` holds the rules, with no Unreal in them: gyro, lean, ballistics, anatomy, physiology, weapons and the city.
- `Source/Peak` connects them to Unreal.
- `Core/Screens.h` lays out every screen without Unreal; `Tools/screens.py` draws them to pictures.
- `Tools/preview/gun_view.cpp` draws what the player sees of their own gun, picture by picture, without Unreal: a shot, a burst, a reload, a change of guns.
- `Tests` checks the rules without Unreal: `cmake -S Tests -B Tests/build && cmake --build Tests/build --config Release && ctest --test-dir Tests/build -C Release`. Every `*Tests.cpp` is its own program. `peak_core_tests --export-map map.json` writes the city out for a viewer.

## Graphics

The settings menu (Esc) has four levels, and changes them while the game runs. The numbers are in `Core/Quality.h`, `PeakQuality.cpp` applies them.

| | Low | Medium | High | Ultra |
|---|---|---|---|---|
| Meant for | graphics in the processor | 4 GB cards | RTX 5060, 8 GB | larger cards |
| Sharpness | 75 %, FXAA | 80 %, TAA | 75 %, TSR | 100 %, TSR |
| Lamps | spot lights | spot lights | real sizes and units | the same |
| Lamps with shadows | the guard's | 2 more | all, and all fires (MegaLights) | the same |
| Shadows of the moon | 2 cascades | 2 cascades | virtual shadow maps | the same, finer |
| Bounced light | constant | constant | Lumen, with rays | the same, finer |
| Reflections on wet floors | sky and lamps | screen space | Lumen, with rays | the same, finer |
| Models | levels of detail | levels of detail | Nanite | Nanite |
| Light cones in the dust, shadows from muzzle flashes | no | no | yes | finer |
| Sheets of flame per fire | 2 | 3 | 3 | 4 |
| Falling ash in the street | 28 flakes | 40 | 56 | 72 |
| Bloom, eyes that adapt a little | no | yes | yes | yes |

A card that traces no rays gets Lumen in software on High and Ultra, spot lights, and shadows from the 4 or 8 nearest lamps. Every large feature can be switched off alone in the console, to see what it costs or whether it is what broke: `peak.Lumen`, `peak.Rays`, `peak.MegaLights`, `peak.Nanite`, `peak.VirtualShadows`, `peak.RealLamps` and `peak.WindowLight`, each 0 or 1. The log says after "Peak: graphics" what really runs.

Until somebody chooses, every start picks the level from the graphics card. The choice is kept in `GameUserSettings.ini` and always wins; "Reset all to default" makes it automatic again.

### Pictures and speed of the whole city

Double-click `Tour Peak.bat`. It builds the game, imports what is new, and sends it past every place in `Core/Spots.h` and through two fights, first on High, then on Low. Nobody has to play, but nothing else should run on the PC. After about half an hour, or two after a large update, a page opens: every place beside how it looked before, frame times, video memory, what each feature costs, and what went wrong. It is kept in `Saved/Tour/<date>/tour.html`. Older pictures under the same names in `Saved/Tour/Before` stand on the left, otherwise those of the last tour.

One level by itself: start the game with `-PeakTour -PeakTourLevel=High`. More words for the command line:

- `-PeakTourOut=FOLDER`, inside `Saved/Tour` unless it is a whole path
- `-PeakTourOnly=s01,c03` for some places, `-PeakTourSkip=pictures,switches,fight` for less
- `-PeakTourSwitches=FILE` instead of `Tools/tour/switches.txt`, the list of what is switched off to see its cost
- `-PeakTourHud`, `-PeakTourGun` and `-PeakTourGuards` leave these in the pictures

The game ends with 0 when all went well, 2 if the city did not start, 3 after 45 minutes, 4 if a picture is missing, 5 without a folder to write into, 6 with nothing to do. `python Tools/tour/sheet.py FOLDER [FOLDER...] [--before FOLDER]` makes the page again, and sheets of pictures too where Pillow is installed.

Weapons are blocks built from real dimensions, bodies are shaped at start-up by `Core/BodyShape.h` around the zones that can be hit; there are no art assets. Shots, voices, footsteps, breaking concrete and lift doors are CC0 recordings in `Content/Sounds` (see its `SOURCES.md`; run `git lfs pull`), everything else, and whatever is missing there, is computed at start-up by `Core/Synth.h`; `Core/SoundPaths.h` finds the door or stair they are heard through, and `Tools/sound/render.cpp` writes them to WAV files.
