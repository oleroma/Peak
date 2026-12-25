"""Other strengths for the lamps of a picture that draw.py --groups has drawn, without drawing it again: seconds instead of minutes.

    mix.py room.npz                                 which kinds of lamp there are, and how much of the light each gives
    mix.py room.npz out.png LampWall=0.5 windows=2  with half as strong wall lamps and twice as much light from the windows
    mix.py room.npz out.png --bias -1.0             numbers of LensFor in Core/Quality.h: bias, contrast, highlights, shadows, shoulder

What glows by itself, shades, screens and the sky, stays as it is."""
import argparse
import pathlib
import re
import sys

import numpy as np

import film

ROOT = pathlib.Path(__file__).resolve().parents[3]
NAMES = ("ambient", "leak", "bloom_strength", "darkest", "brightest", "highlights", "shadows", "shoulder", "moon", "bounce", "bias", "contrast")


def lens():
    text = (ROOT / "Source/Peak/Core/Quality.h").read_text(encoding="utf-8")
    numbers = re.findall(r"return \{([^}]*)\}", text[text.index("inline LensLook LensFor"):])[1]
    return dict(zip(NAMES, (float(number) for number in re.findall(r"-?[\d.]+(?=f)", numbers))))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("light", help="the .npz beside a picture")
    parser.add_argument("picture", nargs="?")
    parser.add_argument("strengths", nargs="*", metavar="KIND=TIMES")
    for name in ("bias", "highlights", "shadows", "shoulder", "darkest", "brightest", "contrast"):
        parser.add_argument(f"--{name}", type=float)
    options = parser.parse_args()
    saved = np.load(options.light)
    whole = saved["all"].astype(np.float64)
    parts = {name: saved[name].astype(np.float64) for name in saved.files if name != "all"}
    if not options.picture:
        for name, part in sorted(parts.items(), key=lambda pair: -pair[1].mean()):
            print(f"{name:20s} {100.0 * part.mean() / whole.mean():5.1f} % of the light, {100.0 * np.median(part.mean(2) / np.maximum(whole.mean(2), 1e-6)):5.1f} % at a usual point")
        return 0
    times = dict(word.split("=") for word in options.strengths)
    if set(times) - set(parts):
        parser.error(f"no light from {', '.join(sorted(set(times) - set(parts)))}. There are {', '.join(sorted(parts))}")
    light = np.maximum(whole + sum((float(value) - 1.0) * parts[name] for name, value in times.items()), 0.0)
    eye = lens()
    eye.update({name: value for name, value in vars(options).items() if name in eye and value is not None})
    ev = film.exposure(light, eye["darkest"], eye["brightest"], eye["bias"])
    shown = film.develop(light, ev=ev, **{name: eye[name] for name in ("bloom_strength", "highlights", "shadows", "shoulder", "contrast")})
    film.save(shown, options.picture)
    grey = np.clip(shown, 0.0, 1.0) @ (0.2126, 0.7152, 0.0722) * 255.0
    print(f"{options.picture}: EV {ev:.2f}, median {np.median(grey):.0f}, {100.0 * (grey < 40).mean():.0f} % under 40, {100.0 * (grey > 240).mean():.1f} % white")
    return 0


if __name__ == "__main__":
    sys.exit(main())
