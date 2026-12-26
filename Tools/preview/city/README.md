# Preview of the city

Draws any place of the real level about the way Unreal 5.7 shows it with Lumen (bounced light) and MegaLights (every lamp throws
a soft shadow). The surfaces are drawn by the shader code of the game itself, the light by path tracing in Blender's Cycles. No Unreal
and no graphics card needed.

    /opt/bl/bin/python Tools/preview/city/draw.py s01_office_1 office.png --draft
    /opt/bl/bin/python Tools/preview/city/draw.py --eye 4290 560 9525 --at 4290 260 9525 here.png

The first draws a place of `Source/Peak/Core/Spots.h` (`--list` names them all), the second any other: centimetres, x east, y south,
z up. `--draft` is 480 x 270 in under a minute, without it the picture is 1280 x 720.

| Option | |
| --- | --- |
| `--fov 90` | degrees across. 90 is what the player has |
| `--ev 0.2` | exposure, one more is half as bright. Without it the picture gets what the camera of the game would settle on, with the two limits and the bias of `Quality.h` |
| `--hour 0` | 0 is deep night, 1 the blue hour, as `peak.Hour` in the game |
| `--guard 4290 260 90 aim` | a guard at x and y, on the floor below the height of the eye, turned by degrees from east towards south, or `eye` for one who looks at the camera. `aim`, `carry`, `walk`, `leanleft` or `leanright`. More than once for more of them |
| `--guard-ahead 10 -1.5 walk` | a guard so many metres before the camera and to the right of it, who looks at it. Both also say how bright he is and how bright what he stands before |
| `--beside game.jpg` | also writes `<picture>_beside.jpg`: the game on the left, the preview on the right |
| `--reach 4000` | how far around the eye boxes, models and lamps are drawn, cm |
| `--keep` | also writes the light itself as `<picture>.npy`, in cd/m², to develop it again with another exposure |
| `--groups` | keeps the light of every kind of lamp apart in `<picture>.npz`. `mix.py <picture>.npz` lists them, `mix.py <picture>.npz out.png LampWall=0.5 windows=2` shows the room with other strengths in seconds |
| `--size 1280 720`, `--samples 128`, `--threads 2`, `--noisy` | |

On another machine: `pip install bpy numpy pillow` into a Python 3.13, a `g++` that knows C++20, `clang++`, `git lfs pull`, and
`python Tools/assets/fetch.py` for the scanned surfaces. The compiled `dump.cpp` is kept in `$PEAK_PREVIEW_CACHE` or the
temporary folder, and built again by itself when a header of `Core` changes.

## Where the numbers come from

- `dump.cpp` includes the headers of `Core` and writes what is near: boxes with the numbers that `PeakCity::Build` gives them, models
  (`PropRig.h`, `PropModels.h`), lamps and fires with the light of `Lamps.h`. Which boxes are lamps, and which of them are broken,
  follows `APeakCity::AddLamps`.
- Which surface a box has is read from the tables `Looks`, `Real` and `RealOther` in `PeakCity.cpp`, the surfaces themselves from
  `Assets/manifest/surfaces.json`. So a change there shows without a change here.
- Everything beyond the ground plan is one picture all around the eye, which `Tools/preview/skyline` draws with the shader code of the
  game. The eye and mirrors see it, all other light of the sky comes from the dome alone, as in the game's sky light. Haze, moon and
  sky light follow `Core/Hour.h`.
- `film.py` repeats what the engine does with the light: exposure, local exposure, bloom, vignette, the grade of `PeakSky.cpp`, the
  filmic curve. One lamp of I candela at d metres over a surface of albedo a gives a * I / d² / pi cd/m².

## How a surface gets its look

1. `pixels.py` lets Cycles write down what the eye meets at each point of the picture, twice as fine as the picture: a number for the
   face of the box or the slot of the model, the place, the normal, the coordinates. Panes of glass are a layer of their own.
2. On these points it runs the materials: `peak_surface.py` for boxes with a scanned surface, `peak_stuff.py` for the wood, cloth, metal,
   concrete and plastic of generated models, `peak_shine.py` for glass, lacquer, lamps, screens, lamp shades and the rooms behind windows. It is the very HLSL that Unreal gets, compiled for the processor by
   `Assets/render/shader.py` and `shaders.py`. A change in a shader shows without a change here.
3. The results are pictures as large as the view. In the picture itself a material (`looks.py`) looks itself up in them where the camera
   sees it, but only where they show the same number, or edges would bleed. Bounced light and mirrors find the mean colour of the surface.

Guards come from `../guard_mesh.cpp`: `Guard.h` moves one as the game does for two seconds, then the skin of the real model and of his gun
is written down. They get the fill light of `Tactics.h`, as in the game.

Models keep the textures of their manifests, and the generated ones wear `peak_stuff.py`. Near relatives stand in for the few plain
materials of `init_unreal.py` that are left (`M_Body`, `M_Surface`).

## What a view costs without Nanite

`load.py SPOT` counts the triangles and draws of the models in a view on Low, by kind of model, and what of it is really
visible. `--tree --lod-scale 1` counts as it was with hierarchical instances. `draw.py --levels 2` draws the models as simple
as Low shows them, to compare with the full ones.

The dust in the air takes up the light of lamps and fires, as the engine's volumetric fog does on High; `--clear-air` leaves it out, which also
takes the blotches of the noise filter off plain walls. `--outside` furnishes no rooms further than 15 m away, for views of whole towers.
