# Preview of the city

Draws any place of the real level about the way Unreal 5.7 shows it with Lumen (bounced light) and MegaLights (every lamp throws
a soft shadow), by path tracing in Blender's Cycles. No Unreal and no graphics card needed.

    /opt/bl/bin/python Tools/preview/city/draw.py s01_office_1 office.png --draft
    /opt/bl/bin/python Tools/preview/city/draw.py --eye 4290 560 9525 --at 4290 260 9525 here.png

The first draws a place of `Source/Peak/Core/Spots.h` (`--list` names them all), the second any other: centimetres, x east, y south,
z up. `--draft` is 480 x 270 in under a minute, without it the picture is 1280 x 720.

| Option | |
| --- | --- |
| `--fov 90` | degrees across. 90 is what the player has |
| `--ev -0.6` | exposure. The levels with bounced light keep it between -0.6 and 0.6, one more is half as bright |
| `--hour 0` | 0 is deep night, 1 the blue hour, as `peak.Hour` in the game |
| `--beside game.jpg` | also writes `<picture>_beside.jpg`: the game on the left, the preview on the right |
| `--reach 4000` | how far around the eye boxes, models and lamps are drawn, cm |
| `--keep` | also writes the light itself as `<picture>.npy`, in cd/m², to develop it again with another exposure |
| `--size 1280 720`, `--samples 128`, `--threads 2`, `--noisy` | |

On another machine: `pip install bpy numpy pillow` into a Python 3.13, a `g++` that knows C++20, `clang++`, `git lfs pull`, and
`python Tools/assets/fetch.py` for the scanned surfaces. The compiled `dump.cpp` is kept in `$PEAK_PREVIEW_CACHE` or the
temporary folder, and built again by itself when a header of `Core` changes.

## Where the numbers come from

- `dump.cpp` includes the headers of `Core` and writes what is near: boxes, models (`PropRig.h`, `PropModels.h`), lamps and fires with
  the light of `Lamps.h`. Which boxes are lamps, and which of them are broken, follows `APeakCity::AddLamps`.
- Which surface a box has is read from the tables `Looks`, `Real` and `RealOther` in `PeakCity.cpp`, the surfaces themselves from
  `Assets/manifest/surfaces.json` and `Content/Python/peak_surface.py`. So a change there shows without a change here.
- Everything beyond the ground plan is one picture all around the eye, which `Tools/preview/skyline` draws with the shader code of the
  game. The eye and mirrors see it, all other light of the sky comes from the dome alone, as in the game's sky light. Haze, moon and
  sky light follow `Core/Hour.h`.
- `looks.py` repeats the materials, `film.py` what the engine does with the light: exposure, bloom, vignette, the grade of
  `PeakSky.cpp`, the filmic curve. One lamp of I candela at d metres over a surface of albedo a gives a * I / d² / pi cd/m².
