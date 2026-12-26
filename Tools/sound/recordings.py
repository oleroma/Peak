"""Makes voices, footsteps, rooms, air, hits, breaking concrete and lift doors from free recordings and spoken lines for Content/Sounds.

    python Tools/sound/recordings.py <folder for the downloads> <folder with the lines from speak.py>

It fetches what is not in the first folder yet. The originals are CC0, the measured rooms CC-BY-4.0; the list with authors is
Content/Sounds/SOURCES.md.
Needs ffmpeg, numpy, scipy and pyarrow. The game reads the results at start-up (Core/WavFile.h) and computes its own sounds
without them.
"""
import json
import pathlib
import subprocess
import sys
import urllib.parse
import urllib.request
import wave
import zipfile

import numpy as np
from scipy.signal import butter, resample, sosfilt, sosfiltfilt

RATE = 48000
OUT = pathlib.Path(__file__).resolve().parents[2] / "Content" / "Sounds"
OGA = "https://opengameart.org/sites/default/files/"
FSD = "https://huggingface.co/datasets/Fhrozen/FSD50k/resolve/main/clips/dev/"
FSD_EVAL = FSD.replace("/dev/", "/eval/")

CALLS = ("Contact", "Order", "Moving", "Reloading", "Doubt", "ManDown", "Hurt", "Dying")
MEN = 6  # as in speak.py
# How rooms answer, measured by the MIT survey of impulse responses (CC-BY-4.0, James Traer and Josh McDermott): its numbers of two
# rooms of the same kind, one for each ear.
MIT = "https://huggingface.co/datasets/benjamin-paine/mit-impulse-response-survey/resolve/main/"
ROOMS = {"Closet": (2, 31), "Room": (176, 45), "Corridor": (47, 239), "Hall": (251, 232), "Stairwell": (256, 211)}


def fetch(folder):
    """Returns read(name) for everything the tables name."""
    packs = {"lift.wav": "elevator_door.wav", "kit.zip": "footsteps.zip"}
    for name, source in packs.items():
        path = folder / name
        if not path.exists():
            urllib.request.urlretrieve(OGA + source, path)
            if name.endswith(".zip"):
                with zipfile.ZipFile(path) as file:
                    file.extractall(folder)

    known = {}

    def read(name):
        if name in known:
            return known[name]
        path = folder / name
        if name[0].isdigit():
            path = folder / f"{name}.wav"
            if not path.exists():
                try:
                    urllib.request.urlretrieve(FSD + path.name, path)
                except urllib.error.HTTPError:
                    urllib.request.urlretrieve(FSD_EVAL + path.name, path)
        elif not path.suffix:
            path = path.with_name(path.name + ".wav")
        raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-ac", "1", "-ar", str(RATE), "-f", "f32le", "-"], capture_output=True, check=True).stdout
        known[name] = np.frombuffer(raw, np.float32).astype(np.float64)
        return known[name]
    return read


def band(x, low, high):
    """Zero phase, so that a blow stays where it was."""
    if low:
        x = sosfiltfilt(butter(2, low, "high", fs=RATE, output="sos"), x)
    return sosfiltfilt(butter(2, high, "low", fs=RATE, output="sos"), x) if high else x


def speed(x, by):
    """Slower and lower together, as a tape does it."""
    return x if by == 1 else resample(x, int(len(x) / by))


def loudness(x, ms=5):
    n = RATE * ms // 1000
    return np.sqrt((x[:len(x) // n * n].reshape(-1, n) ** 2).mean(1))


def begins(x, share=0.06):
    """The first moment that is loud, a little before it."""
    e = loudness(x)
    return max(int(np.argmax(e > share * e.max()) * RATE * 0.005) - RATE // 200, 0)


def fade(x, out, into=0.003):
    x = x.copy()
    n, m = min(int(out * RATE), len(x)), int(into * RATE)
    x[len(x) - n:] *= np.cos(np.linspace(0, np.pi / 2, n)) ** 2
    x[:m] *= np.linspace(0, 1, m)
    return x


def mix(*parts):
    """Of (sound, seconds, gain)."""
    out = np.zeros(max(int(at * RATE) + len(x) for x, at, _ in parts))
    for x, at, gain in parts:
        first = int(at * RATE)
        out[first:first + len(x)] += gain * x
    return out


def top(x):
    return x / (np.abs(x).max() + 1e-9)


def level(x):
    """To the same loudness instead of the same peak."""
    return x / (np.sqrt((x ** 2).mean()) + 1e-9)


# How the ear weighs high and low (IEC 61672, curve A). Synth::Loudness in the game does the same sum.
EAR = [[0.23430179, 0.46860358, 0.23430179, 1, -0.22455846, 0.01260663], [1, -2, 1, 1, -1.89387049, 0.89515977], [1, -2, 1, 1, -1.99461446, 0.99462171]]


def heard(x):
    """The loudest 60 ms, in dB below a full file, with the sound's peak where save() puts it."""
    y = sosfilt(EAR, np.pad(top(x) * 0.93, (0, 2880)))
    return 10 * np.log10(max((y[i:i + 2880] ** 2).mean() for i in range(0, len(x), 480)))


def dense(x, least):
    """Presses the peaks down until the rest is that loud. Takes of one sound then differ in colour and not in distance."""
    drive = 0.25
    out = x = top(x)
    while heard(out) < least and drive < 12:
        out = np.tanh(drive * x)
        drive *= 1.1
    return out


def save(name, x, once=True):
    x = x - x.mean()
    x = fade(x, 0.004, 0.0008) if once else x  # no click at either end; a loop has none
    x = top(x) * 0.95
    with wave.open(str(OUT / f"{name}.wav"), "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(RATE)
        file.writeframes((x * 32000).astype("<i2").tobytes())


def hurried(x, longest, quiet):
    """In a fight nobody waits between two words. Pauses are cut, the words keep their speed."""
    e = loudness(x)
    silent = np.convolve(e, np.ones(5) / 5, "same") < quiet * e.max()
    keep, run = [], 0
    for n, still in enumerate(silent):
        run = run + 1 if still else 0
        keep.append(run <= longest * 200)
    parts, start = [], None
    for n, kept in enumerate(keep + [False]):
        if kept and start is None:
            start = n
        if not kept and start is not None:
            parts.append(fade(x[start * RATE // 200:n * RATE // 200], 0.008, 0.004 if parts else 0.001))
            start = None
    return np.concatenate(parts)


def voices(read, spoken):
    """The lines of speak.py as they are shouted over a kit in a dusty room, not into a studio's microphone."""
    for bark in CALLS:
        quiet = bark in ("Doubt", "Dying")
        for man in range(1, MEN + 1):
            for take in (1, 2):
                raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(spoken / f"{bark}_{man}_{take}.wav"), "-ac", "1", "-ar", str(RATE), "-f", "f32le", "-"], capture_output=True, check=True).stdout
                x = np.frombuffer(raw, np.float32).astype(np.float64)
                e = loudness(x)
                loud = np.flatnonzero(e > 0.05 * e.max())
                x = x[max(int(loud[0] * RATE * 0.005) - 300, 0):int(loud[-1] * RATE * 0.005) + RATE // 12]
                # No harder than needed, or the soft beginnings of words go too.
                for longest, still in ((0.09, 0.05), (0.06, 0.08), (0.05, 0.10)):
                    if not quiet and len(x) > 1.6 * RATE:
                        x = hurried(x, longest, still)
                if bark != "Hurt" and not quiet and len(x) > 1.58 * RATE:
                    x = fade(x[:int(1.58 * RATE)], 0.15)
                x = fade(band(x[:int(3.6 * RATE)], 110, 0), 0.25 if quiet else 0.06)
                save(f"Voice_{bark}_{man}_{take}", dense(np.tanh((0.6 if quiet else 1.3) * top(x)), -16 if quiet else -8.8))


def rooms(folder):
    """Only what the room adds: the direct sound at the start is taken out, and the file's height is its size against that."""
    import pyarrow.parquet as parquet
    table = folder / "rooms.parquet"
    if not table.exists():
        urllib.request.urlretrieve(MIT + "data/train-00000-of-00001.parquet", table)
    survey = {row["id"]: row["audio"]["bytes"] for row in parquet.read_table(table).to_pylist()}

    def answer(number):
        raw = subprocess.run(["ffmpeg", "-v", "error", "-i", "-", "-ac", "1", "-ar", str(RATE), "-f", "f32le", "-"], input=survey[number], capture_output=True, check=True).stdout
        x = np.frombuffer(raw, np.float32).astype(np.float64)
        x = x[int(np.argmax(np.abs(x))):]
        direct = np.sqrt((x[:120] ** 2).sum())
        x[:120] *= np.linspace(0, 1, 120) ** 2
        x = band(x / direct, 45, 0)
        # Below its own noise there is nothing of the room any more.
        e = np.convolve(loudness(x), np.ones(8) / 8, "same")
        floor = np.median(e[-40:])
        ends = np.flatnonzero(e > 2.0 * floor)[-1] * RATE // 200 if len(e) > 80 else len(x)
        return fade(x[:max(ends, RATE // 4)], 0.12, 0.0004)

    for name, pair in ROOMS.items():
        for ear, number in zip("LR", pair):
            x = answer(number)
            x /= max(np.sqrt((x ** 2).sum()), 1.0)
            with wave.open(str(OUT / f"Room_{name}_{ear}.wav"), "wb") as file:
                file.setnchannels(1)
                file.setsampwidth(2)
                file.setframerate(RATE)
                # Never louder than half the direct sound, so twice the height fits.
                file.writeframes(np.clip(x * 2 * 32767, -32767, 32767).astype("<i2").tobytes())


def air(read):
    """What is always there: wind in torn rooms, and the city at war far away. Two stretches of tape, one for each ear."""
    seconds, over = 24, 3 * RATE
    into = np.sin(np.linspace(0, np.pi / 2, over))

    def loop(x, start):
        x = np.resize(np.roll(x, -int(start)), seconds * RATE + over)
        x[:over] = x[:over] * into + x[-over:] * into[::-1]
        return x[:seconds * RATE]

    def pair(name, *parts):
        for ear, share in (("L", 0.0), ("R", 0.5)):
            save(f"{name}_{ear}", sum(gain * level(loop(x, share * len(x))) for x, gain in parts), False)

    pair("Wind", (band(read("69509"), 40, 2600), 1.0), (band(read("113173"), 40, 900), 0.25))
    pair("City", (band(read("404334"), 45, 700), 1.0), (band(read("113173"), 40, 300), 0.35))


def hits(read):
    """What a bullet does to a wall, the empty case, a man in his gear going down, crumbs from a ceiling, a man who is hit."""
    stone, dust, case = read("267341"), read("46654"), read("337233")
    stone = stone[begins(stone):]
    rng = np.random.default_rng(17)
    for take in range(1, 5):
        crumbs = dust[int(rng.uniform(0.3, 1.5) * RATE):][:int(1.3 * RATE)]
        save(f"Hit_Stone_{take}", dense(mix((top(fade(speed(stone[:RATE // 2], rng.uniform(0.86, 1.12)), 0.2, 0.0005)), 0, 1.0), (top(fade(crumbs, 0.8, 0.002)), 0.03, 0.28)), -14))
        save(f"Debris_{take}", fade(band(dust[int((0.2 + 0.7 * take) * RATE):][:int(2.6 * RATE)], 90, 0), 1.0, 0.02))
    for take, by in enumerate((1.0, 1.09, 0.93), 1):
        save(f"Case_{take}", fade(speed(case[int(1.25 * RATE):int(1.95 * RATE)], by), 0.25, 0.001))
    kit = read("405043")
    fall = read("346692")
    fall = fall[begins(fall):]
    for take, at in enumerate((3.8, 1.7, 6.3), 1):
        save(f"BodyFall_{take}", mix((top(speed(fall, (1.0, 0.9, 1.08)[take - 1])), 0, 1.0), (top(fade(kit[int(at * RATE):int((at + 0.6) * RATE)], 0.3, 0.02)), 0.05, 0.4)))
    pain = band(read("166943"), 120, 0)
    for take, (start, end) in enumerate(((3.85, 4.75), (5.0, 6.2)), 1):
        save(f"Cry_{take}", dense(fade(pain[int(start * RATE):int(end * RATE)], 0.15, 0.004), -13))


def steps(read):
    def footfalls(name, seconds=0.42, apart=0.24):
        """Every single step of a recording, loudest first."""
        x = read(name)
        e = loudness(x)
        found = []
        for i in np.argsort(-e):
            if all(abs(i - j) > apart * 200 for j in found) and 4 < i < len(e) - seconds * 200:
                found.append(int(i))
            if len(found) == 30:
                break
        cut = []
        for i in found:
            around = x[int((i * 0.005 - 0.05) * RATE):int((i * 0.005 + 0.02) * RATE)]
            start = int((i * 0.005 - 0.05) * RATE) + int(np.argmax(np.abs(around) > 0.10 * np.abs(around).max())) - 96
            cut.append(fade(x[max(start, 0):start + int(seconds * RATE)], 0.16, 0.001))
        return [c - c.mean() for c in cut]

    kit = [read(f"footsteps/step_lth{n}.ogg") for n in ("1", "2", "33", "4")]
    boots = {"Concrete": footfalls("273116")[2:16] + footfalls("273117")[2:16], "Wood": footfalls("273399")[2:16] + footfalls("273409")[2:16],
             "Carpet": footfalls("205749", 0.36, 0.6)[:8], "Metal": footfalls("219303", 0.42, 0.40)[1:15]}
    gravel = footfalls("364702", 0.45, 0.35)[:9] + footfalls("398778", 0.45, 0.35)[1:8]
    smash = read("208696")
    splinters = [smash[int(a * RATE):int((a + 0.32) * RATE)] for a in (2.53, 2.60, 3.60, 2.68, 3.10)]
    rng = np.random.default_rng(7)
    for ground in ("Concrete", "Carpet", "Wood", "Metal", "Glass", "Rubble"):
        base = boots.get(ground, boots["Concrete"])
        for gait in ("Creep", "Walk", "Run", "Land"):
            for take in range(1, 6):
                a, b = (top(base[(take * k + o) % len(base)]) for k, o in ((1, 0), (3, 2)))
                heavy = {"Creep": 0.97, "Walk": 0.94, "Run": 0.92, "Land": 0.80}[gait] * rng.uniform(0.97, 1.03)
                a, b = speed(a, heavy), speed(b, heavy * 1.04)
                if gait == "Creep":  # rolled over the edge of the sole: no heel, only the weight and what lies under it
                    x = mix((fade(band(a, 0, 1500), 0.1, 0.018), 0, 0.7), (fade(band(b, 200, 3500), 0.1, 0.030), 0.09, 0.35))
                elif gait == "Walk":  # heel, then sole
                    x = mix((fade(a, 0.22), 0, 0.9), (fade(band(b, 0, 2600), 0.2, 0.008), rng.uniform(0.085, 0.11), 0.40))
                elif gait == "Run":
                    x = mix((a, 0, 1.0), (kit[take % 4] / 0.1, 0.03, 0.10))
                else:  # both feet, and everything he carries a moment later
                    x = mix((a, 0, 1.0), (b, 0.028, 0.8), (speed(top(base[(take + 5) % len(base)]), 0.6), 0.004, 0.5), (kit[take % 4] / 0.1, 0.07, 0.22))
                if ground in ("Glass", "Rubble"):
                    over = top(splinters[(take - 1) % 5]) if ground == "Glass" else top(gravel[(take * 2 + len(gait)) % len(gravel)])
                    over = fade(speed(over, rng.uniform(0.88, 1.08)), 0.15, 0.002 if gait != "Creep" else 0.05)
                    share = {"Creep": 0.8, "Walk": 0.8, "Run": 0.9, "Land": 1.0}[gait]
                    x = mix((top(x), 0, 0.55 if ground == "Glass" else 0.6), (over, 0.004, share))
                if ground == "Metal":  # recorded from below: the boot on top is missing
                    sole = top(boots["Concrete"][(take * 2) % 20])
                    x = mix((top(band(x, 130, 0)), 0, 0.35), (band(sole, 500, 0), 0.001, {"Creep": 0.45, "Walk": 0.8, "Run": 0.8, "Land": 0.7}[gait]))
                if ground == "Carpet":
                    pile = band(boots["Concrete"][(take * 3) % 20], 300, 1300)
                    x = mix((top(band(x, 70, 0)), 0, 0.6), (top(fade(pile, 0.2, 0.012)), 0.002, 0.5), (kit[take % 4] / 0.1, 0.02, 0.12))
                save(f"Step_{ground}_{gait}_{take}", dense(fade(band(x, 45, 0), 0.05, 0.001), -17.5 if ground in ("Glass", "Rubble") else -23.5))
    # A sole that slips a hand's breadth on a tilted slab, and the grit under it.
    scrape = band(read("340608"), 500, 6000)
    for take, (at, by) in enumerate(((0.35, .74), (0.9, .66), (1.5, .80), (2.1, .70)), 1):
        rasp = fade(speed(scrape[int(at * RATE):int((at + 0.24) * RATE)], by), 0.2, 0.05)
        x = mix((top(rasp), 0, 0.45), (top(gravel[take]), 0.01, 0.8), (top(gravel[take + 4]), 0.13, 0.35))
        save(f"Slip_{take}", x)


def concrete(read):
    """
    A slab on its last bars, from inside the room. It is never one sound: the steel in it sings very low, the two faces of the crack
    grind on each other, then it goes a little further with a knock, and crumbs fall out of it.
    """
    steel = [band(speed(read(name), by), 45, 1600) for name, by in (("274085", .32), ("273466", .25), ("433749", .27), ("104367", .30), ("399453", .26))]
    grind = band(speed(read("340608")[int(.2 * RATE):int(3.1 * RATE)], .30), 60, 1500)
    rock = band(speed(read("340510")[int(.15 * RATE):], .22), 60, 1300)
    tree, ice, stones = read("354104"), read("329744"), read("369981")
    crackle = [band(read(n), 300, 0) for n in ("190074", "190073", "190075")]

    def crack(source, at, by, seconds=0.5):
        one = source[int(at * RATE):int((at + seconds) * RATE)]
        return top(fade(speed(one[max(begins(one, .3) - 200, 0):], by), 0.3, 0.001))

    cracks = [crack(tree, 2.30, .42), crack(ice, 5.55, .36), crack(tree, .55, .38), crack(ice, 7.85, .34), crack(ice, 1.1, .40), crack(tree, 2.62, .36)]
    knocks = [fade(band(speed(stones[int(a * RATE):int((a + .7) * RATE)], .55), 28, 900), .4, .002) for a in (.45, 4.55, 9.45, 12.65)]
    rng = np.random.default_rng(3)
    for take in range(1, 7):
        seconds = rng.uniform(2.6, 4.2)
        t = np.linspace(0, 1, int(seconds * RATE))
        song = level(np.resize(steel[take % 5], len(t)))
        # Sticks and slips: the load comes in waves and each is let go by a crack.
        slips = np.sort(rng.uniform(.18, .82, 2 + take % 2))
        load = np.zeros_like(t)
        for n, at in enumerate(slips):
            since = 0.0 if n == 0 else slips[n - 1]
            load += np.where((t >= since) & (t < at), np.clip((t - since) / (at - since), 0, 1) ** 1.6, 0)
        load += np.where(t >= slips[-1], np.exp(-(t - slips[-1]) * 14), 0)
        load = np.convolve(load, np.hanning(1200) / 600, "same")
        rub = level(np.resize(np.roll(grind if take % 2 else rock, int(rng.integers(0, RATE))), len(t)))
        parts = [(song * load, 0, .16), (rub * load ** 1.5, 0, .05)]
        for n, at in enumerate(slips):
            when = at * seconds
            parts += [(cracks[(take + 2 * n) % 6], when, rng.uniform(.22, .4)), (top(knocks[(take + n) % 4]), when + .004, .4),
                      (top(crackle[(take + n) % 3][int(.4 * RATE):int(1.9 * RATE)]) * np.exp(-np.linspace(0, 5, int(1.5 * RATE))), when + .08, .05)]
        save(f"Strain_{take}", fade(band(mix(*parts), 30, 9000), .5, .08))
    # Something small gives under a boot.
    for take in range(1, 5):
        save(f"Crack_{take}", fade(mix((cracks[take], 0, .8), (top(crackle[take % 3][int(.8 * RATE):int(1.5 * RATE)]) * np.exp(-np.linspace(0, 6, int(.7 * RATE))), .05, .3)), .3, .001))


def lift(read):
    """Doors pulled open by hand: they start with a jerk, run on dry rollers and hit the stop. No motor."""
    door = band(read("257902"), 70, 0)
    old = band(read("lift.wav"), 90, 9000)
    run = top(door[int(1.4 * RATE):int(3.3 * RATE)])
    save("LiftPull_1", mix((fade(run, .35, .04), 0, .8), (top(fade(speed(read("340510")[int(.3 * RATE):int(.8 * RATE)], .5), .4, .06)), .02, .20)))
    save("LiftPull_2", mix((fade(top(door[int(1.0 * RATE):int(2.7 * RATE)]), .35, .04), 0, .7), (top(fade(old[int(1.0 * RATE):int(2.2 * RATE)], .4, .05)), .1, .30)))
    e = loudness(door)
    at = int(np.argmax(e)) * RATE // 200
    save("LiftStop_1", fade(speed(door[max(at - 480, 0):at + int(.8 * RATE)], .85), .5, .001))


def main():
    folder = pathlib.Path(sys.argv[1]).resolve()
    folder.mkdir(parents=True, exist_ok=True)
    OUT.mkdir(parents=True, exist_ok=True)
    read = fetch(folder)
    voices(read, pathlib.Path(sys.argv[2]).resolve())
    rooms(folder)
    for part in (air, hits, steps, concrete, lift):
        part(read)


main()
