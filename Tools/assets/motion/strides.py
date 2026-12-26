"""Takes single strides out of takes of running and walking and writes them as numbers for Core/Strides.h.

Usage: python strides.py strides.json ../../../Source/Peak/Core/StrideData.h. Needs numpy and scipy, and bank.py beside it.
strides.json names the takes, which are not in the repository (see bank.py), and says for every stride how the guards of the
game hold themselves in it.

All strides of a take that are about alike are laid over each other, and the left leg over the right one, so that the slips of a
single step go and what is typical stays.
"""
import json
import pathlib
import sys

import numpy as np
from scipy.interpolate import CubicSpline

import bank

FPS = bank.FPS
PHASES, STANDS, SWINGS = 24, 8, 20
SMOOTH = 0.022
HIPS, LEG, AHEAD = 90.0, 77.0, 8.0  # the height of the hip joints in a run, the furthest that an ankle goes from them, and how far Gait::Retrace puts the feet ahead
# What a left foot and the trunk look like in the mirror.
TRUNK = np.array([1, -1, 1, -1, 1, -1, -1, 1, -1, -1, 1, -1.0])  # neck x y z, then yaw, bow and roll of chest, hips and head
FOOT = np.array([1, -1, 1, -1, 1.0])  # x y z yaw pitch


def spans(true):
    """The runs of frames in which something holds. One or two frames of the contrary between them are noise."""
    edges = np.flatnonzero(np.diff(np.concatenate([[0], true.astype(int), [0]])))
    out = []
    for first, end in edges.reshape(-1, 2):
        if out and first - out[-1][1] <= 3:
            out[-1][1] = end - 1
        else:
            out.append([first, end - 1])
    return [s for s in out if s[1] > s[0]]


def ankle_from(ground, yaw, pitch):
    """How far the ankle is from the point on the floor that a foot turns over, see Gait::SoleAt."""
    yaw, tip = np.radians(yaw), np.radians(pitch)
    front = np.stack([np.cos(yaw), np.sin(yaw), 0 * yaw], 1)
    up = np.array([0, 0, 1.0])
    c, n = np.cos(tip)[:, None], np.sin(tip)[:, None]
    pivot = np.where(pitch > 0, bank.BALL, bank.HEEL)[:, None]
    return ground + front * pivot - (front * c - up * n) * pivot + (up * c + front * n) * bank.ANKLE


class Take:
    def __init__(self, skeleton, folder, what):
        name = what["take"]
        self.clip = clip = bank.Clip(skeleton, {"take": name, "set": what.get("set", "run"), "calm": 0.45}, folder)
        _, places = skeleton.load(folder / name, clip.mirrored)
        count = len(clip.root)
        frames = np.arange(count)
        pace = np.linalg.norm(np.gradient(clip.root[:, :2], axis=0), axis=1)[:, None] * FPS
        pace = np.maximum(bank.smooth(pace, 0.3)[:, 0], 60)
        self.way = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(clip.root[:, :2], axis=0), axis=1))])
        self.stands = []
        for side in ("Left", "Right"):
            toes = places[:, skeleton.at[side + "ToeBase"]]
            speed = np.linalg.norm(np.gradient(toes[:, :2], axis=0), axis=1) * FPS
            self.stands.append(spans((speed < 0.27 * pace) & (toes[:, 2] < np.percentile(toes[:, 2], 10) + 2.2)))
        feet = []
        for foot in clip.feet:
            yaw = (foot["yaw"] + 180) % 360 - 180
            # The ankle and not the sole: with the toes straight down nobody can say where a foot points, and the sole would turn round with that.
            ankle = ankle_from(foot["raw"], yaw, foot["pitch"])
            feet.append(np.concatenate([ankle - np.append(clip.hips[:, :2], np.zeros((count, 1)), 1), yaw[:, None], foot["pitch"][:, None]], 1))
        self.trunk = CubicSpline(frames, np.concatenate([clip.neck, clip.trunk.reshape(count, 9)], 1))
        self.feet = [CubicSpline(frames, f) for f in feet]

    def strides(self, first, last, early):
        """(trunk, right foot, length, seconds, share that the foot stands) of all strides between two times, sampled finely."""
        share = np.arange(240) / 240
        for side in (1, 0):
            for (a, b), (c, _) in zip(self.stands[side][:-1], self.stands[side][1:]):
                if a < first * FPS or c > last * FPS or not 0.33 < (c - a) / FPS < 1.5:
                    continue
                # The heel comes down a little before the toes stand still.
                lands, again = a - 0.5 - early * (c - a), c - 0.5 - early * (c - a)
                at = lands + (again - lands) * share
                length = np.interp(again, np.arange(len(self.way)), self.way) - np.interp(lands, np.arange(len(self.way)), self.way)
                trunk, foot = self.trunk(at), self.feet[side](at)
                yield (trunk * TRUNK, foot * FOOT) if side == 0 else (trunk, foot), length, (again - lands) / FPS, (b + 0.5 - lands) / (again - lands)


def within_reach(swing, lands, stands):
    """The way of a foot through the air, never further behind the hips than a nearly straight leg goes: a leg that is stretched all the
    way and comes loose again flicks."""
    pitch, zero = swing[:, 4], np.zeros((len(swing), 3))
    ankle = ankle_from(zero, zero[:, 0], pitch)
    x = lands + AHEAD - stands * (1 - swing[:, 0]) + ankle[:, 0]
    down = HIPS - swing[:, 2] - bank.ANKLE
    furthest = -np.sqrt(np.maximum(LEG ** 2 - down ** 2, 20.0 ** 2))
    t = np.linspace(0, 1, len(swing))
    more = np.logaddexp(0, (furthest - x) / 3.0) * 3.0
    more[t > 0.6] = 0
    # What is missing at the start is there from the first moment on, since the heel gives it on the ground.
    more = np.maximum(more - more[0] * (1 - t / 0.6).clip(0, 1) ** 2, 0)
    for _ in range(3):
        more[1:-1] = (more[:-2] + 2 * more[1:-1] + more[2:]) / 4
    return swing[:, 0] + more / stands


def stride(take, what):
    found = list(take.strides(what["from"], what["to"], what.get("early", 0.04)))
    usual = np.median([length for _, length, _, _ in found])
    found = [f for f in found if abs(f[1] - usual) < 0.13 * usual]
    trunk, foot = (np.mean([f[0][i] for f in found], 0) for i in (0, 1))
    length, seconds, duty = (float(np.mean([f[i] for f in found])) for i in (1, 2, 3))
    fine = len(trunk)
    trunk = (trunk + np.roll(trunk, fine // 2, 0) * TRUNK) / 2
    print("%-18s %d strides, %3.0f cm/s, %3.0f cm, %3.0f steps a minute, stands %.2f" % (what["take"], len(found), length / seconds, length, 120 / seconds, duty))
    duty = what.get("duty", duty)
    share = np.arange(fine) / fine
    # The trunk is heavy too: it swings with every step and once more between, and nothing in it goes faster than that.
    swings = np.fft.rfft(trunk, axis=0)
    swings[4] *= 0.5
    swings[5:] = 0
    wave = np.fft.irfft(swings, fine, axis=0)
    wave -= wave.mean(0)
    wave *= what.get("much", 1.0)
    wave[:, 2] -= what["sinks"]
    wave[:, 4] += what["bows"]
    # A leg is heavy: the foot goes through the air in one swing. SMOOTH is in seconds.
    foot = bank.smooth(np.tile(foot, (3, 1)), SMOOTH * fine / seconds / FPS)
    foot[:, 4:] = bank.smooth(foot[:, 4:], 1.5 * SMOOTH * fine / seconds / FPS)
    toes_out = float(np.median(foot[fine:2 * fine, 3][int(0.3 * duty * fine):int(0.7 * duty * fine)]))
    foot[:, 3] = toes_out
    low = float(np.median(foot[fine:2 * fine, 2][int(0.3 * duty * fine):int(0.7 * duty * fine)]))
    foot[:, 2] = low + (foot[:, 2] - low) * what.get("lift", 1.0)
    foot[:, 4] *= what.get("tips", 1.0)
    foot[:, :3] -= ankle_from(np.zeros((len(foot), 3)), foot[:, 3], foot[:, 4])
    foot = CubicSpline(np.arange(-fine, 2 * fine) / fine, foot)
    middle = foot(np.linspace(0.3, 0.7, 9) * duty)
    aside, yaw = float(np.median(middle[:, 1])), float(np.median(middle[:, 3]))
    ground = float(np.median(middle[:, 2]))
    standing = foot(np.linspace(0, duty, STANDS + 1))[:, 4]
    swing = foot(np.linspace(duty, 1, SWINGS + 1))
    way = (swing[:, 0] - swing[0, 0]) / (swing[-1, 0] - swing[0, 0])
    high = np.maximum(swing[:, 2] - ground, 0)
    # A foot leaves and meets the floor where it stands, and the toes of its boot stay above it.
    t = np.linspace(0, 1, SWINGS + 1)
    ease = np.minimum(1, np.minimum(t, 1 - t) / 0.12)
    out = np.stack([way, aside + (swing[:, 1] - aside) * ease, high * ease, yaw + (swing[:, 3] - yaw) * ease, swing[:, 4]], 1)
    bend = np.clip(out[:, 4], 0, 52) * (1 - np.clip(t * 4, 0, 1) ** 2 * (3 - 2 * np.clip(t * 4, 0, 1)))
    clear = np.where(out[:, 4] > 0, bank.TOES * np.sin(np.radians(np.maximum(out[:, 4] - bend, 0))), 4.0 * np.sin(np.radians(-out[:, 4])))
    out[:, 2] = np.maximum(out[:, 2], clear * ease)
    # Written down is how far the ankle is above where it stands: the sole turns over the toes first and then on the heel, the ankle knows nothing of that.
    out[:, 2] += ankle_from(np.zeros((len(out), 3)), out[:, 3], out[:, 4])[:, 2] - bank.ANKLE
    for _ in range(3):
        out[1:-1, 2] = (out[:-2, 2] + 2 * out[1:-1, 2] + out[2:, 2]) / 4
    out[:, 0] = within_reach(out, what["lands"], duty * what.get("length", length))
    rows = np.stack([np.interp(np.arange(PHASES) / PHASES, np.append(share, 1), np.append(wave[:, i], wave[0, i])) for i in range(12)], 1)
    return dict(speed=what.get("speed", length / seconds), length=what.get("length", length), duty=duty, lands=what["lands"], aside=aside, yaw=yaw, trunk=rows, stand=standing, swing=out)


def number(v):
    text = "%.2f" % v
    if float(text) == 0:
        return "0"
    return text.rstrip("0").rstrip(".").replace("-0.", "-.").removeprefix("0")


def table(rows):
    return "{%s}" % ", ".join("{%s}" % ", ".join((number(v) + ("f" if "." in number(v) else "")) for v in np.atleast_1d(row)) for row in rows)


def main():
    listing = json.loads(pathlib.Path(sys.argv[1]).read_text())
    folder = pathlib.Path(listing["folder"])
    skeleton = bank.Skeleton(listing["rest"])
    takes = {}
    text = "// Written by Tools/assets/motion/strides.py, see Assets/manifest/motion.json. Not for editing by hand.\n#pragma once\n\nnamespace PeakCore\n{\ninline constexpr RecordedStride Recorded[] = {\n"
    for what in listing["strides"]:
        key = what["take"], what.get("set", "run")
        takes[key] = takes.get(key) or Take(skeleton, folder, what)
        s = stride(takes[key], what)
        text += "\t{%.0f, %.0f, %.3f, %.1f, %.1f, %.1f,\n\t\t%s,\n\t\t%s,\n\t\t%s},\n" % (s["speed"], s["length"], s["duty"], s["lands"], s["aside"], s["yaw"], table(s["trunk"]), table(s["stand"]), table(s["swing"]))
    pathlib.Path(sys.argv[2]).write_text(text + "};\n}\n")


if __name__ == "__main__":
    main()
