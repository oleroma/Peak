"""Cuts single shots out of The Free Firearm Sound Library for Content/Sounds.

    python Tools/sound/bake.py "<unpacked>/Prepared SFX Library"

The library is CC0: https://opengameart.org/content/the-free-firearm-sound-library
Needs ffmpeg and numpy. The game reads the results at start-up (Core/WavFile.h) and computes its own shots without them.
"""
import pathlib
import subprocess
import sys
import wave

import numpy as np

RATE = 48000
OUT = pathlib.Path(__file__).resolve().parents[2] / "Content" / "Sounds"
# Our gun: files from beside the shooter, with the seconds of single shots. The ones from further off are of no use: there the
# bullet's crack comes a tenth of a second before the blast, and one shot sounds like two.
GUNS = {
    "M4A1": [("AR-15/D_32P", (0.70, 5.64))],
    "AKM": [("AK-47/C_28P", (0.61, 3.25, 6.02, 9.15))],
    "MP5A3": [("Carl Gustav M45/G_31P", (0.31, 3.50, 6.72))],
    "Glock17": [("Walther PPQ/X_39P", (1.40, 6.44, 10.66))],
    "M870": [("Nova/O_21P", (0.43, 3.46)), ("CD/H_21P", ())],
}


def read(path):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-ar", str(RATE), "-f", "f32le", "-"], capture_output=True, check=True).stdout
    return np.frombuffer(raw, np.float32).reshape(-1, 2).astype(np.float64)


def onsets(both):
    """Where it gets loud after half a second of quiet."""
    step = RATE // 100
    loud = np.array([np.abs(both[i:i + step]).max() for i in range(0, len(both) - step, step)])
    found = []
    for n in range(1, len(loud)):
        if loud[n] > 0.4 * loud.max() and (not found or n - found[-1] > 100):
            found.append(n)
    return [n / 100 for n in found]


def cut(both, about, seconds):
    """From just before the blast. One microphone alone, because the sum of two at different places cancels tones."""
    first = max(int((about - 0.06) * RATE), 0)
    part = both[first:first + int(0.2 * RATE)]
    side = int(np.abs(part).max(axis=0).argmax())
    start = first + int(np.argmax(np.abs(part[:, side]) > 0.12 * np.abs(part[:, side]).max())) - RATE // 2000
    one = both[max(start, 0):start + int(seconds * RATE), side].copy()
    one -= one.mean()
    fade = int(0.35 * len(one))
    one[-fade:] *= np.cos(np.linspace(0, np.pi / 2, fade)) ** 2
    one[:24] *= np.linspace(0, 1, 24)
    return one / np.abs(one).max() * 0.95


def main():
    library = pathlib.Path(sys.argv[1])
    OUT.mkdir(parents=True, exist_ok=True)
    for gun, files in GUNS.items():
        count = 0
        for name, times in files:
            both = read(library / f"{name}.wav")
            for about in times or onsets(both):
                one = cut(both, about, 0.40)
                count += 1
                with wave.open(str(OUT / f"{gun}_{count}.wav"), "wb") as file:
                    file.setnchannels(1)
                    file.setsampwidth(2)
                    file.setframerate(RATE)
                    file.writeframes((one * 32000).astype("<i2").tobytes())
        print(gun, count)


main()
