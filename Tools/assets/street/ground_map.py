"""Draws the map of the road, Assets/Built/Street/Maps/StreetMap.png, from what ground_dump.cpp prints. The road's material reads it.

    python Tools/assets/street/ground_map.py [--size 4096] [--cm 3.8] [--from -8000 -6000] [--out folder]

Run it again whenever the streets change; it builds and runs ground_dump.cpp itself. Four channels of 8 bits. The rectangle they cover
is in StreetMap.json beside the picture and has to be the same as PLOT in Content/Python/peak_surface.py:

red     0.08 the old asphalt, 0.46 tar in a crack or a joint, from 0.62 on a patch of other asphalt, 1 a new one
green   dark marks: rubber, oil, soot, open cracks
blue    dust and ash
alpha   height. Water stands where it is below 0.30, and the road is damp up to 0.44

Nothing here is a noise turned into a road. Trenches, patches, cracks, tracks and drifts are drawn one by one where the city says
that a kerb, a drain, a car or the fallen tower is, and noise only frays their edges.
"""
import argparse
import hashlib
import json
import math
import pathlib
import subprocess
import tempfile

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage
from scipy.spatial import Voronoi

ROOT = pathlib.Path(__file__).resolve().parents[3]
MAPS = ROOT / "Assets" / "Built" / "Street" / "Maps"
WATER, HIGH_CM = 0.30, 0.11  # water stands 1.6 cm below the plane of the road; how much a centimetre is on the map
SIZES = {"CityBus": (1220, 255), "BoxLorry": (760, 240), "DeliveryVan": (600, 205)}  # all others are cars


def read(path):
    """{word: [numbers]}, and what stands on the ground as {model: [(x, y, dx, dy)]}"""
    found, things = {}, {}
    for line in pathlib.Path(path).read_text().splitlines():
        word, *rest = line.split()
        if word == "thing":
            things.setdefault(rest[0].split("/")[1], []).append([float(v) for v in rest[1:]])
        else:
            found.setdefault(word, []).append([float(v) for v in rest])
    return found, things


def fractal(size, cells, seed, octaves=4):
    """Noise that repeats without a seam, 0 to 1, for fraying edges."""
    rng, out = np.random.default_rng(seed), np.zeros((size, size), np.float32)
    for n in range(octaves):
        k = cells * 2 ** n
        grid, place = rng.random((k, k), np.float32), np.arange(size) * k / size
        low = place.astype(int)
        t = (place - low).astype(np.float32)
        t = t * t * (3 - 2 * t)
        rows = grid[low] * (1 - t[:, None]) + grid[(low + 1) % k] * t[:, None]
        out += (rows[:, low] * (1 - t) + rows[:, (low + 1) % k] * t) * 0.5 ** n
    out -= out.min()
    return out / out.max()


class Map:
    def __init__(self, x0, y0, size, cm):
        self.x0, self.y0, self.cm, self.w, self.h = x0, y0, cm, size, size
        self.x1, self.y1 = x0 + size * cm, y0 + size * cm
        self.fray = fractal(1024, 48, 5)
        self.layers = {n: np.zeros((self.h, self.w), np.float32) for n in ("patch", "tar", "mark", "dust", "high")}

    def window(self, lo, hi, pad):
        a = max(int(math.floor((lo[0] - self.x0) / self.cm)) - pad, 0), max(int(math.floor((lo[1] - self.y0) / self.cm)) - pad, 0)
        b = min(int(math.ceil((hi[0] - self.x0) / self.cm)) + pad, self.w), min(int(math.ceil((hi[1] - self.y0) / self.cm)) + pad, self.h)
        return (a, b) if b[0] > a[0] and b[1] > a[1] else None

    def shape(self, layer, points, value, mode="max", width=None, rough=0.0, soft=0.0, only=None, caps=True):
        """A polygon, or with `width` a band along the points. `rough` and `soft` in cm: how far its edge frays and fades."""
        points = np.asarray(points, float)
        reach = (width or 0) / 2
        found = self.window(points.min(0) - reach, points.max(0) + reach, int((rough * 2.5 + soft * 3) / self.cm) + 2)
        if not found:
            return
        (ax, ay), (bx, by) = found
        k = 4 if width and width < 12 else 3 if (bx - ax) * (by - ay) < 2e6 else 1
        im = Image.new("L", ((bx - ax) * k, (by - ay) * k))
        flat = [((x - self.x0) / self.cm * k - ax * k, (y - self.y0) / self.cm * k - ay * k) for x, y in points]
        draw = ImageDraw.Draw(im)
        if width:
            thick = max(int(round(width / self.cm * k)), 1)
            draw.line(flat, fill=255, width=thick, joint="curve")
            if thick > 3 and caps:
                for x, y in (flat[0], flat[-1]):
                    draw.ellipse((x - thick / 2, y - thick / 2, x + thick / 2, y + thick / 2), fill=255)
        else:
            draw.polygon(flat, fill=255)
        m = np.asarray(im.reduce(k) if k > 1 else im, np.float32) / 255
        if rough:
            m = ndimage.gaussian_filter(m, rough / self.cm * 0.7)
            f = self.fray[np.ix_(np.arange(ay, by) % 1024, np.arange(ax, bx) % 1024)]
            m = np.clip((m + (f - 0.5) * 0.9 - 0.5) / 0.22 + 0.5, 0, 1) * np.clip(m * 6, 0, 1)
        if soft:
            m = ndimage.gaussian_filter(m, soft / self.cm)
        if only is not None:
            m = m * only[ay:by, ax:bx]
        a = self.layers[layer][ay:by, ax:bx]
        if mode == "max":
            np.maximum(a, m * value, out=a)
        elif mode == "add":
            a += m * value
        elif mode == "over":
            a += (value - a) * m
        elif mode == "scale":  # value is what is left of it
            a *= 1 - m * (1 - value)

    def grid(self, step):
        """World coordinates of a coarse grid."""
        return np.meshgrid(self.x0 + (np.arange(self.w // step) + 0.5) * self.cm * step, self.y0 + (np.arange(self.h // step) + 0.5) * self.cm * step)

    def widen(self, a, step):
        """A coarse grid in full size."""
        return ndimage.zoom(a.astype(np.float32), step, order=1, mode="nearest", grid_mode=True)[: self.h, : self.w]

    def holds(self, x, y, margin=0.0):
        return self.x0 - margin < x < self.x1 + margin and self.y0 - margin < y < self.y1 + margin


class Way:
    """A street: s along it the way its cars drive, y to its left as the map is drawn, from the middle."""

    def __init__(self, m, numbers):
        self.origin, self.along = np.array(numbers[:2]), np.array(numbers[2:4])
        self.across = np.array([-self.along[1], self.along[0]])
        self.angle = math.atan2(self.along[1], self.along[0])
        self.length, self.road, self.one_way, self.lanes = numbers[4], numbers[5], numbers[6] > 0, numbers[7:]
        inside = [s for s in np.arange(0, self.length, 50.0) if m.holds(*self.at(s, 0), self.road + 100)]
        self.a, self.b = (inside[0], inside[-1]) if inside else (0, 0)
        self.driven = self.lanes[1:-1]  # cars stand in the first and the last one
        self.joints = [(p + q) / 2 for p, q in zip(self.lanes, self.lanes[1:])]

    def at(self, s, y):
        return tuple(self.origin + self.along * s + self.across * y)

    def local(self, x, y):
        d = np.array([x, y]) - self.origin
        return float(d @ self.along), float(d @ self.across)

    def ahead(self, y):
        return 1 if self.one_way or y > 0 else -1

    def quad(self, a, b, y, wide):
        return [self.at(a, y - wide / 2), self.at(b, y - wide / 2), self.at(b, y + wide / 2), self.at(a, y + wide / 2)]


def pieces(path, n):
    """The path in n parts that touch, each with its place from 0 to 1."""
    path = np.asarray(path, float)
    steps = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(path, axis=0).T))])
    for i in range(n):
        t = np.linspace(steps[-1] * i / n, steps[-1] * (i + 1) / n, 4)
        yield (i + 0.5) / n, np.stack([np.interp(t, steps, path[:, k]) for k in (0, 1)], 1)


def rubber(m, road, rng, path, strength, width=15.5):
    """One wheel's mark, from where he first braked to where he stands. It starts faint, skips, and is blackest at its two edges."""
    path = np.asarray(path, float)
    n = max(int(np.hypot(*np.diff(path, axis=0).T).sum() / 32), 3)
    begin, skip = rng.uniform(0.25, 0.6), 0
    for t, part in pieces(path, n):
        if skip <= 0 and rng.random() < 0.035:
            skip = rng.integers(1, 4)
        skip -= 1
        v = strength * min(1, (t / begin) ** 1.5) * rng.uniform(0.78, 1.1) * (0.25 if skip > 0 else 1)
        m.shape("mark", part, v * 0.72, "max", width=width * rng.uniform(0.93, 1.05), soft=1.5, only=road, caps=False)
        d = part[-1] - part[0]
        side = np.array([-d[1], d[0]]) / max(np.linalg.norm(d), 1e-6) * width * 0.38
        for k in (-1, 1):
            m.shape("mark", part + side * k, v, "max", width=3.4, soft=0.8, only=road, caps=False)


def quad(x, y, along, across, angle=0.0):
    c, s = math.cos(angle), math.sin(angle)
    return [(x + c * a - s * b, y + s * a + c * b) for a, b in ((-along / 2, -across / 2), (along / 2, -across / 2), (along / 2, across / 2), (-along / 2, across / 2))]


def blob(rng, x, y, rx, ry, angle=0.0, wild=0.18, sides=36):
    """A puddle's outline: an ellipse whose radius wanders."""
    waves = [(n, rng.uniform(0, 2 * math.pi), wild * rng.uniform(0.4, 1) / n ** 0.7) for n in (2, 3, 4, 5, 7)]
    out = []
    for i in range(sides):
        t = 2 * math.pi * i / sides
        r = 1 + sum(a * math.sin(n * t + p) for n, p, a in waves)
        a, b = rx * r * math.cos(t), ry * r * math.sin(t)
        out.append((x + math.cos(angle) * a - math.sin(angle) * b, y + math.sin(angle) * a + math.cos(angle) * b))
    return out


def wander(rng, a, b, step=22.0, jitter=3.5, pull=0.12):
    """A crack from a to b: it strays and comes back."""
    a, b = np.array(a, float), np.array(b, float)
    long = np.linalg.norm(b - a)
    n = max(int(long / step), 2)
    way = (b - a) / long
    side, off, turn, out = np.array([-way[1], way[0]]), 0.0, 0.0, []
    for i in range(n + 1):
        turn = turn * 0.6 + rng.normal(0, jitter)
        off = off * (1 - pull) + turn
        out.append(a + way * long * i / n + side * off * min(1, i / 2, (n - i) / 2 + 0.3))
    return np.array(out)


# ---------------------------------------------------------------- the layers

def shape_road(m, things, road):
    """Camber, gutters that fall to the drains, and the places that sank."""
    high = m.layers["high"]
    far = m.widen(ndimage.distance_transform_edt(road[::4, ::4]) * m.cm * 4, 4)
    crown = 1 - np.clip(far / 750, 0, 1)
    high += 2.6 * (1 - crown * crown) - 1.0
    high -= 1.6 * np.clip((55 - far) / 25, 0, 1)
    drains = [d[:2] for d in things.get("CatchBasin", []) if m.holds(*d[:2], 800)]
    if drains:
        X, Y = m.grid(8)
        near = np.full(X.shape, 1e9, np.float32)
        for x, y in drains:
            near = np.minimum(near, np.hypot(X - x, Y - y))
        near = m.widen(near, 8)
        gutter = np.clip((110 - far) / 80, 0, 1)
        high += gutter * (np.clip(near / 650, 0, 1) * 1.7 - 0.9)
        high -= 1.5 * np.exp(-(near / 95) ** 2)


def lay_patches(m, things, ways, road, rng):
    """Trenches of the mains with their branches, and patches in the direction of travel."""
    manholes = [p[:2] for name in ("ManholeA", "ManholeB", "ManholeC") for p in things.get(name, []) if m.holds(*p[:2])]
    doors = [p[:2] for name, places in things.items() if name.startswith(("FrontDoor", "FrontShop")) for p in places if m.holds(*p[:2])]
    for way in ways:
        here = [way.local(*p) for p in manholes]
        behind = [(s, y) for s, y in (way.local(*p) for p in doors) if way.road < abs(y) < way.road + 750 and way.a < s < way.b]
        for side in (1, -1):
            kerb = -side * way.road
            # The day's work is 5 to 12 m long. Each piece starts a little beside the last one.
            line, wide = kerb + side * rng.uniform(215, min(380, way.road)), rng.uniform(75, 105)
            age, s = rng.uniform(0.5, 0.8), way.a + rng.uniform(0, 400)
            while s < way.b - 200:
                end = min(s + rng.uniform(500, 1250), way.b - 50)
                if rng.random() < 0.82:
                    lay(m, road, rng, way.quad(s, end, line + rng.normal(0, 3.5), wide + rng.normal(0, 5)), age * rng.uniform(0.9, 1.08), rng.uniform(0.5, 1.6))
                s = end + (0 if rng.random() < 0.85 else rng.uniform(200, 900))
                if rng.random() < 0.2:
                    line, age = kerb + side * rng.uniform(200, min(400, way.road)), rng.uniform(0.45, 0.8)
            # Branches square to it, to the houses behind the kerb and to the holes in the road.
            for s, y in behind:
                if y * kerb > 0 and rng.random() < 0.3:
                    cross(m, road, rng, way, s + rng.uniform(-120, 120), kerb, line, rng.uniform(45, 70), rng.uniform(0.5, 0.8))
            for s, y in here:
                if way.a < s < way.b and abs(y - line) < 560 and abs(y) < way.road and rng.random() < 0.6:
                    cross(m, road, rng, way, s, y, line, rng.uniform(55, 80), rng.uniform(0.55, 0.8))
        # Patches: some lie over others, a few are long strips in one lane.
        for _ in range(int((way.b - way.a) * way.road / 390000)):
            wide, long = rng.uniform(90, 330), rng.uniform(120, 520)
            s, reach = rng.uniform(way.a, max(way.b - long, way.a + 1)), max(way.road - wide / 2 - 50, 1)
            y = rng.uniform(-reach, reach)
            lay(m, road, rng, way.quad(s, s + long, y, wide), rng.uniform(0.3, 0.8), rng.uniform(-0.7, 1.3))
            if rng.random() < 0.3:
                lay(m, road, rng, way.quad(s + long * rng.uniform(0.3, 0.8), s + long * rng.uniform(1.0, 1.5), y + rng.uniform(-60, 60), wide * rng.uniform(0.5, 0.9)), rng.uniform(0.5, 0.8), rng.uniform(-0.5, 1.0))
        for s, y in here:
            if way.a < s < way.b and abs(y) < way.road - 40:
                turn, size = way.angle + rng.choice([0, 0, 0, math.pi / 4]), rng.uniform(118, 165)
                square = quad(*way.at(s, y), size, size, turn)
                m.shape("patch", square, older(rng.uniform(0.6, 0.8)), "over", only=road)
                m.shape("high", square, rng.uniform(-0.9, 0.3), "add", soft=5, only=road)
                seam(m, road, rng, square)


def older(age):
    """0.3, a patch of long ago, to 0.8, one of this year, as it goes on the map."""
    return 0.60 + 0.40 * (min(max(age, 0.3), 0.8) - 0.3) / 0.5


def lay(m, road, rng, points, age, sunk):
    p = np.array(points, float) + rng.normal(0, 1.2, (4, 2))
    m.shape("patch", p, older(age), "over", only=road)
    # Settled: lower in the middle, the old edge stands.
    m.shape("high", p.mean(0) + (p - p.mean(0)) * 0.94, -sunk, "add", soft=9, only=road)
    m.shape("high", p, -0.25, "add", only=road)
    seam(m, road, rng, p)


def seam(m, road, rng, points):
    """The sawn joint round a patch: sealed with tar on some sides, open on others."""
    for i in range(4):
        p, q = np.array(points[i], float), np.array(points[(i + 1) % 4], float)
        luck = rng.random()
        if luck < 0.45:
            m.shape("tar", wander(rng, p, q, 40, 0.5, 0.3), rng.uniform(0.75, 1), width=rng.uniform(4.5, 7), only=road)
        elif luck < 0.85:
            m.shape("mark", np.array([p, q]), rng.uniform(0.35, 0.6), width=2.0, only=road)


def cross(m, road, rng, way, s, y0, y1, wide, age):
    if abs(y1 - y0) > 60:
        lay(m, road, rng, [way.at(s - wide / 2, y0), way.at(s + wide / 2, y0), way.at(s + wide / 2, y1), way.at(s - wide / 2, y1)], age, rng.uniform(0.3, 1.2))


def fine(rng, path):
    """The same way with the small zigzag that a crack has between the stones."""
    out = [path[0]]
    for p, q in zip(path, path[1:]):
        d = q - p
        side = np.array([-d[1], d[0]])
        for t in (0.33, 0.67):
            out.append(p + d * t + side * rng.normal(0, 0.055))
        out.append(q)
    return np.array(out)


def crack(m, road, rng, path, sealed, wide=1.0):
    path = fine(rng, path)
    if sealed:
        band = rng.uniform(5.5, 9)
        cut = np.linspace(0, len(path) - 1, max(int(len(path) / 14), 1) + 1).astype(int)
        for i, j in zip(cut, cut[1:]):
            if j - i >= 1 and rng.random() < 0.93:  # the man with the tar can skips a bit here and there
                m.shape("tar", path[i: j + 1], rng.uniform(0.8, 1), width=band * rng.uniform(0.7, 1.35), only=road)
                if rng.random() < 0.16:  # a blob where he waited
                    m.shape("tar", blob(rng, *path[j], band * rng.uniform(0.8, 1.5), band * rng.uniform(0.7, 1.1), rng.uniform(0, 3), 0.25, 14), 0.95, only=road)
                m.shape("high", path[i: j + 1], 0.35, "add", width=band, only=road)
            else:
                m.shape("mark", path[i: j + 1], 0.55, width=2.0, only=road)
    else:
        m.shape("mark", path, rng.uniform(0.45, 0.75), width=2.2 * wide, only=road)
        m.shape("high", path, -0.8, "add", width=4, only=road)


def break_up(m, ways, road, rng):
    """Cracks along the joints of the paving, across the lanes, and nets of them where wheels run."""
    for way in ways:
        joints = [y + rng.uniform(-22, 22) for y in way.joints]
        for joint in joints:
            s = way.a + rng.uniform(0, 500)
            while s < way.b:
                long = rng.uniform(400, 2200)
                path = wander(rng, way.at(s, joint), way.at(min(s + long, way.b + 60), joint + rng.normal(0, 8)), 26, 1.8, 0.1)
                crack(m, road, rng, path, rng.random() < 0.72)
                s += long + rng.uniform(60, 900)
        s = way.a + rng.uniform(100, 700)
        while s < way.b:
            edge = [20 - way.road, *sorted(joints), way.road - 20]
            first = rng.integers(0, len(edge) - 1)
            last = rng.integers(first + 1, len(edge))
            sealed = rng.random() < 0.66
            path = wander(rng, way.at(s, edge[first]), way.at(s + rng.normal(0, 70), edge[last]), 18, 4.5, 0.05)
            crack(m, road, rng, path, sealed)
            if rng.random() < 0.6:  # it forks
                k = rng.integers(len(path) // 4, max(3 * len(path) // 4, len(path) // 4 + 1))
                tip = path[k] + way.along * rng.choice([-1, 1]) * rng.uniform(80, 260) + way.across * rng.uniform(-90, 90)
                crack(m, road, rng, wander(rng, path[k], tip, 16, 4, 0.05), sealed and rng.random() < 0.5, 0.8)
            s += rng.uniform(330, 1250)
        for _ in range(int((way.b - way.a) * len(way.driven) / 2600)):
            net(m, road, rng, way, rng.uniform(way.a, way.b), rng.choice(way.driven) + rng.choice([-78, 78]), rng.uniform(110, 330), rng.uniform(32, 62))


def net(m, road, rng, way, s, y, long, wide):
    """Crocodile cracks: cells of a hand's breadth, open in the middle of the field and lost at its edge."""
    count = int(long * wide * 4 / 210)
    p = np.stack([rng.uniform(-long, long, count), rng.uniform(-wide, wide, count)], 1)
    v = Voronoi(p)
    for i, j in v.ridge_vertices:
        if i < 0 or j < 0:
            continue
        q = v.vertices[[i, j]]
        d = np.hypot(q[:, 0] / long, q[:, 1] / wide).max()
        if d < 0.95 and rng.random() < 1.25 - d:
            line = [way.at(s + a, y + b) for a, b in q]
            m.shape("mark", line, (1 - d) * 0.45 + 0.28, width=1.8, only=road)
            m.shape("high", line, -0.5, "add", width=4, only=road)
    m.shape("high", blob(rng, *way.at(s, y), long * 0.8, wide * 0.8, way.angle), -0.9, "add", soft=16, only=road)


def drop(m, road, rng, way, s, y, r, value, **how):
    m.shape("mark", blob(rng, *way.at(s, y), r * 1.3, r, way.angle, 0.3, 16), value, only=road, **how)


def wear(m, ways, stops, vehicles, road, rng):
    """What wheels and engines leave: oil down the middle of a lane, ruts, rubber."""
    for way in ways:
        for y in way.driven:
            m.shape("mark", way.quad(way.a, way.b, y, 34), 0.12, "add", soft=16, only=road)
            for track in (-80, 80):
                m.shape("high", way.quad(way.a, way.b, y + track, 40), -0.35, "add", soft=14, only=road)
                m.shape("mark", way.quad(way.a, way.b, y + track, 46), 0.05, "add", soft=14, only=road)  # polished by tyres
            for _ in range(int((way.b - way.a) / 160)):  # drops
                drop(m, road, rng, way, rng.uniform(way.a, way.b), y + rng.normal(0, 13), rng.uniform(2, 9), rng.uniform(0.25, 0.6), soft=1)
        # The parking lane: spots under every engine that ever stood there.
        for side in (1, -1):
            s = way.a + rng.uniform(100, 500)
            while s < way.b:
                y = side * (way.road - rng.uniform(95, 125))
                for _ in range(rng.integers(3, 10)):
                    drop(m, road, rng, way, s + rng.normal(0, 28), y + rng.normal(0, 16), rng.uniform(3, 15) * rng.uniform(0.4, 1), rng.uniform(0.3, 0.8), soft=1)
                s += rng.uniform(480, 680)
    # Where they wait before a crossing the oil is thick, and the wheels have pushed the asphalt into waves.
    for x, y, dx, dy in stops:
        lane = Way(m, [x, y, -dx, -dy, 1500, 200, 1, 0, 0, 0])  # back along the line of cars
        m.shape("mark", lane.quad(70, 970, 0, 46), 0.24, "add", soft=20, only=road)
        for _ in range(46):
            r = rng.uniform(3, 17) * rng.uniform(0.4, 1)
            drop(m, road, rng, lane, 90 + abs(rng.normal(0, 380)), rng.normal(0, 17), r, rng.uniform(0.35, 0.85), rough=1.2 if r > 7 else 0, soft=0.8)
        for track in (-80, 80):
            rut(m, road, rng, lane.at(30, track), lane.at(rng.uniform(500, 850), track), 1.25)
        for k in range(3):  # short black strokes of a hard stop
            if rng.random() < 0.6:
                s, long = rng.uniform(30, 240), rng.uniform(150, 480)
                for track in (-76, 76):
                    rubber(m, road, rng, [lane.at(s + long, track + k + rng.normal(0, 6)), lane.at(s, track + k)], rng.uniform(0.25, 0.55), 17)
    for x, y, cx, sx, long, wide, parked in vehicles:
        # Fresh oil under the engine, and the marks of how it came to stand where it stands.
        for _ in range(6):
            r = rng.uniform(4, 16)
            k = long * rng.uniform(0.2, 0.36)
            m.shape("mark", blob(rng, x + cx * k + rng.normal(0, 14), y + sx * k + rng.normal(0, 14), r * 1.3, r, 0, 0.3, 18), rng.uniform(0.5, 0.95), rough=1.5 if r > 8 else 0, only=road)
        if parked or long > 650 or rng.random() < 0.45:
            continue
        reach, bend, gauge = rng.uniform(280, 1250), rng.normal(0, 0.75), wide / 2 - 14
        for track in (-1, 1):
            for axle in (-140, 140):
                path = []
                for i in range(26):
                    t = i / 25
                    turn = bend * t * t
                    back = axle - reach * t
                    side = track * gauge
                    fx, fy = cx * math.cos(turn) - sx * math.sin(turn), sx * math.cos(turn) + cx * math.sin(turn)
                    ox, oy = back * cx + bend * reach * 0.33 * t ** 3 * -sx, back * sx + bend * reach * 0.33 * t ** 3 * cx
                    path.append((x + ox - fy * side, y + oy + fx * side))
                rubber(m, road, rng, path[::-1], 0.85 if axle > 0 else 0.5)


def rut(m, road, rng, a, b, deep, wide=46):
    """What wheels have pressed into warm asphalt where they brake: one hollow after another, never a straight groove."""
    a, b = np.array(a, float), np.array(b, float)
    long = np.linalg.norm(b - a)
    way, x = (b - a) / long, 0.0
    while x < long:
        step = rng.uniform(55, 210)
        spot = a + way * (x + step / 2) + np.array([-way[1], way[0]]) * rng.normal(0, 5)
        m.shape("high", blob(rng, *spot, step * 0.72, wide * rng.uniform(0.38, 0.66), math.atan2(way[1], way[0]) + rng.normal(0, 0.05), 0.2), -deep * rng.uniform(0.3, 1.25), "add", soft=12, only=road)
        x += step


def sink(m, things, ways, road, rng):
    """The places where water stands after rain: along the gutter, in the ruts of the bus, over old trenches. And what runs from a torn hydrant."""
    # No roller leaves it flat to the millimetre: this is what frays the edge of a puddle.
    for zoom, amount, seed in ((1.0, 0.55, 0), (3.1, 0.75, 311)):
        size = int(1024 * zoom)
        plate = ndimage.zoom(m.fray, zoom, order=1, mode="grid-wrap", grid_mode=True)[:size, :size]
        rows, columns = (np.arange(m.h) + seed) % plate.shape[0], (np.arange(m.w) + seed * 2) % plate.shape[1]
        m.layers["high"] += (plate[np.ix_(rows, columns)] - 0.5) * 2 * amount * road
    for way in ways:
        for side in (1, -1):
            s = way.a + rng.uniform(100, 900)
            while s < way.b:
                long, wide = rng.uniform(90, 420), rng.uniform(22, 60)
                m.shape("high", blob(rng, *way.at(s, side * (way.road - wide * 0.5)), long, wide, way.angle, 0.2), -rng.uniform(1.0, 2.3), "add", soft=14, only=road)
                s += rng.uniform(500, 2000)
        for _ in range(int((way.b - way.a) * way.road / 560000)):
            y = rng.uniform(100, way.road - 60) * rng.choice([-1, 1])
            long, wide = rng.uniform(60, 260), rng.uniform(26, 85)
            m.shape("high", blob(rng, *way.at(rng.uniform(way.a, way.b), y), long, wide, way.angle + rng.normal(0, 0.1), 0.24), -rng.uniform(1.6, 3.4), "add", soft=11, only=road)
    for x, y, dx, dy in things.get("BusStop", []) + things.get("BusShelter", []):
        if m.holds(x, y):
            way = min(ways, key=lambda w: abs(abs(w.local(x, y)[1]) - w.road))
            s, side = way.local(x, y)
            for track in (-92, 92):
                line = math.copysign(way.road - 160 + track, side)
                rut(m, road, rng, way.at(s - 760, line), way.at(s + 760, line), 2.1, 54)
    drains = [d[:2] for d in things.get("CatchBasin", [])]
    for x, y, dx, dy in things.get("HydrantTorn", []):
        if not m.holds(x, y):
            continue
        way = min(ways, key=lambda w: abs(abs(w.local(x, y)[1]) - w.road - 55))
        s, side = way.local(x, y)
        kerb = math.copysign(way.road, side)
        m.shape("high", blob(rng, *way.at(s, kerb * 0.80), 330, 190, way.angle, 0.25), -3.4, "add", soft=30, only=road)
        # Along the gutter to the nearest drain, wider at first.
        ends = [way.local(*d) for d in drains]
        ends = [e[0] for e in ends if abs(e[1] - kerb) < 60 and abs(e[0] - s) > 200]
        end = min(ends, key=lambda e: abs(e - s)) if ends else s + 1400
        for t in np.linspace(0, 1, 12):
            m.shape("high", blob(rng, *way.at(s + (end - s) * t, kerb - math.copysign(34, kerb)), 110, 78 - 44 * t, way.angle, 0.2), -2.2, "add", soft=14, only=road)


def settle(m, city, vehicles, ways, road, ground, rng):
    """Dust: it came in a wave out of the falling tower. Behind whatever stood in its way less of it lies, and before it a drift."""
    step = 4
    fallen = [np.array(q).reshape(-1, 2) for q in city.get("fallen", [])]
    if not fallen:
        return
    k = 1 / (m.cm * step)
    spot = lambda p: ((p[0] - m.x0) * k, (p[1] - m.y0) * k)
    small = Image.new("L", (m.w // step, m.h // step))
    draw = ImageDraw.Draw(small)
    for q in fallen:
        draw.polygon([spot(p) for p in q], fill=255)
    far = ndimage.distance_transform_edt(np.asarray(small) == 0).astype(np.float32) * m.cm * step
    centre = np.concatenate(fallen).mean(0)
    amount = 0.95 * np.exp(-far / 420) + 0.55 * np.exp(-far / 1500) + 0.16 * np.exp(-far / 5200)
    # Rays: the wave was not the same in every direction. Drawn one by one as long thin wedges.
    rays = Image.new("L", small.size, 0)
    draw = ImageDraw.Draw(rays)
    for _ in range(420):
        t, start, long, open_ = rng.uniform(-math.pi, math.pi), rng.uniform(300, 2600), rng.uniform(500, 3400), rng.uniform(0.004, 0.03)
        p = [(centre[0] + r * math.cos(t + s * open_), centre[1] + r * math.sin(t + s * open_)) for r, s in ((start, -0.6), (start + long * 0.8, -1), (start + long, 0), (start + long * 0.8, 1), (start, 0.6))]
        draw.polygon([spot(q) for q in p], fill=int(rng.uniform(40, 255)))
    amount *= 0.72 + 0.6 * ndimage.gaussian_filter(np.asarray(rays, np.float32) / 255, 2.2)
    # Shelter and drifts.
    solid = [np.array(quad(x, y, long, wide, math.atan2(sx, cx))) for x, y, cx, sx, long, wide, _ in vehicles] + [np.array(q).reshape(-1, 2) for q in city.get("tower", [])]
    shelter, drift = Image.new("L", small.size, 0), Image.new("L", small.size, 0)
    dark, light = ImageDraw.Draw(shelter), ImageDraw.Draw(drift)
    for q in solid:
        c = q.mean(0)
        d = c - centre
        r = np.linalg.norm(d)
        if r < 200:
            continue
        d /= r
        side = np.array([-d[1], d[0]])
        s = (q - c) @ side
        l, h = c + side * s.min(), c + side * s.max()
        long = min(np.ptp(q, 0).max(), 900) * 1.1
        dark.polygon([spot(p) for p in (l, h, c + side * s.max() * 0.35 + d * long, c + side * s.min() * 0.35 + d * long)], fill=200)
        front = -d * ((q - c) @ -d).max()
        light.line([spot(l + front), spot(h + front)], fill=220, width=max(int(38 * k), 2))
    shelter = ndimage.gaussian_filter(np.asarray(shelter, np.float32) / 255, 2.5)
    drift = ndimage.gaussian_filter(np.asarray(drift, np.float32) / 255, 1.4)
    level = np.exp(-far / 2600)
    m.layers["dust"] += m.widen(amount * (1 - 0.7 * shelter) + 0.75 * drift * level, step)
    wide = m.widen(level, step)
    # In the gutter it stays lying.
    pixel = lambda x, y: (int((y - m.y0) / m.cm), int((x - m.x0) / m.cm))
    for way in ways:
        for side in (1, -1):
            for s in np.arange(way.a, way.b, 130.0):
                x, y = way.at(s, side * (way.road - 14))
                (i, j), kerb = pixel(x, y), way.at(s, side * (way.road + 40))
                if not m.holds(x, y) or not m.holds(*kerb) or road[pixel(*kerb)]:
                    continue  # no kerb here, another street comes in
                if rng.random() < 0.15 + wide[i, j] * 1.2:
                    m.shape("dust", blob(rng, x, y, rng.uniform(60, 190), rng.uniform(9, 26), way.angle, 0.2), 0.25 + 0.6 * wide[i, j], soft=5, rough=4)
    fray = np.tile(m.fray, (m.h // 1024 + 1, m.w // 1024 + 1))[: m.h, : m.w]
    ripple(m, rng, centre, wide)
    dust = m.layers["dust"]
    dust[:] = (1 - np.exp(-1.15 * np.clip(dust, 0, None))) * (0.82 + 0.36 * fray) * ground
    tracks(m, city, vehicles, rng, centre)
    m.layers["high"] += np.clip(dust - 0.45, 0, 1) * 3.4


def ripple(m, rng, centre, level):
    """Small tongues of dust that point away from the tower, and bare places where something slid over the ground."""
    for _ in range(5200):
        t, r = rng.uniform(-math.pi, math.pi), 300 + abs(rng.normal(0, 2700))
        x, y = centre[0] + r * math.cos(t), centre[1] + r * math.sin(t)
        i, j = int((y - m.y0) / m.cm), int((x - m.x0) / m.cm)
        if not (0 <= i < m.h and 0 <= j < m.w):
            continue
        long, wide, c, s = rng.uniform(60, 330), rng.uniform(5, 26), math.cos(t), math.sin(t)
        tongue = [(x - s * wide * w * q + c * long * l, y + c * wide * w * q + s * long * l) for l, w, q in ((-0.35, 0, 0), (0, 0.7, -1), (0.25, 1, -1), (0.6, 0.5, -1), (1, 0, 0), (0.6, 0.5, 1), (0.25, 1, 1), (0, 0.7, 1))]
        m.shape("dust", tongue, rng.uniform(0.12, 0.45) * level[i, j] * (1 if rng.random() < 0.6 else -1.1), "add", soft=rng.uniform(4, 12), rough=5)


def tracks(m, city, vehicles, rng, centre):
    """Somebody ran through it, and somebody drove."""
    for tower in city.get("tower", []):
        q = np.array(tower).reshape(-1, 2)
        for _ in range(26):
            n = rng.integers(len(q))
            p = q[n] + (q[(n + 1) % len(q)] - q[n]) * rng.random()
            away = p - q.mean(0)
            p = p + away / max(np.linalg.norm(away), 1) * rng.uniform(150, 500)
            d = p - centre + rng.normal(0, 900, 2)  # most of them away from what fell
            d /= max(np.linalg.norm(d), 1)
            foot = 1
            for _ in range(rng.integers(25, 90)):
                d = d + rng.normal(0, 0.07, 2)
                d /= np.linalg.norm(d)
                p = p + d * rng.uniform(78, 118)  # they ran
                foot = -foot
                at = p + np.array([-d[1], d[0]]) * foot * 11
                a = math.atan2(d[1], d[0])
                m.shape("dust", blob(rng, *(at + d * 7), 9, 5.2, a, 0.06, 12), 0.22, "scale")
                m.shape("dust", blob(rng, *(at - d * 9), 4.6, 3.8, a, 0.06, 10), 0.22, "scale")
    for x, y, cx, sx, long, wide, parked in vehicles:
        if not parked and long < 1000:
            bend = rng.normal(0, 1.1)
            for track in (-1, 1):
                points = [(x - bend * (s / 1000) ** 2 * -sx * 100 - cx * s - sx * track * (wide / 2 - 14) + rng.normal(0, 1), y - bend * (s / 1000) ** 2 * cx * 100 - sx * s + cx * track * (wide / 2 - 14) + rng.normal(0, 1)) for s in range(0, 1900, 60)]
                for t, part in pieces(points, 60):
                    m.shape("dust", part, (0.3 + 0.7 * max(0, t * 1.35 - 0.35) ** 1.3) * rng.uniform(0.85, 1.1), "scale", width=18, soft=1.2, caps=False)
        m.shape("dust", quad(x, y, long * 0.92, wide * 0.86, math.atan2(sx, cx)), 0.22, "scale", soft=9)


def burn(m, city, road, rng):
    """Soot under the fires."""
    for x, y, z, size in city.get("fire", []):
        if m.holds(x, y) and z < 400:
            for k, v in ((2.3, 0.35), (1.5, 0.6), (1.0, 0.9)):
                m.shape("mark", blob(rng, x, y, size * k, size * k * rng.uniform(0.7, 1), rng.uniform(0, 3), 0.25), v, soft=size * 0.16, rough=6, only=road)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--size", type=int, default=4096, help="pixels to a side, a power of two, or the engine makes no smaller copies")
    a.add_argument("--cm", type=float, default=3.8, help="how large a pixel is")
    a.add_argument("--from", dest="corner", type=float, nargs=2, default=(-8000.0, -6000.0), help="the smallest x and y")
    a.add_argument("--out", default=str(MAPS), help="where to try something without changing the game's map")
    o = a.parse_args()
    half = o.size // 2
    with tempfile.TemporaryDirectory() as scratch:
        tool, text, mask = (pathlib.Path(scratch) / name for name in ("ground_dump", "ground.txt", "ground.mask"))
        subprocess.run(["g++", "-std=c++20", "-O2", f"-I{ROOT / 'Source' / 'Peak' / 'Core'}", str(pathlib.Path(__file__).with_name("ground_dump.cpp")), "-o", str(tool)], check=True)
        subprocess.run([str(tool), str(text), str(mask), *map(str, (*o.corner, o.cm * 2, half, half))], check=True)
        city, things = read(text)
        kind = np.frombuffer(mask.read_bytes(), np.uint8).reshape(half, half)
    m = Map(*o.corner, o.size, o.cm)
    road, paved = (m.widen(kind == n, 2) > 0.5 for n in (1, 2))
    mask, free = road.astype(np.float32), (road | paved).astype(np.float32)
    ways = [way for way in (Way(m, numbers) for numbers in city["way"]) if way.b - way.a > 300]
    stops = [s for s in city.get("stop", []) if m.holds(*s[:2], 1000)]
    vehicles = []
    for name, places in things.items():
        if name.startswith(("Car", "Wreck", "CityBus", "BoxLorry", "DeliveryVan")):
            for x, y, dx, dy in places:
                if m.holds(x, y, 600):
                    parked = any(way.a < way.local(x, y)[0] < way.b and way.road - 230 < abs(way.local(x, y)[1]) < way.road + 50 for way in ways)
                    vehicles.append((x, y, dx, dy, *SIZES.get(name, (480, 186)), parked))
    print(f"{len(ways)} streets, {len(stops)} lines to stop at, {len(vehicles)} vehicles, {sum(not v[-1] for v in vehicles)} of them on the way", flush=True)
    rng = np.random.default_rng(1912)
    shape_road(m, things, road)
    lay_patches(m, things, ways, mask, rng)
    break_up(m, ways, mask, rng)
    wear(m, ways, stops, vehicles, mask, rng)
    sink(m, things, ways, mask, rng)
    settle(m, city, vehicles, ways, mask, free, rng)
    burn(m, city, mask, rng)
    fray = np.tile(m.fray, (m.h // 1024 + 1, m.w // 1024 + 1))[: m.h, : m.w]
    tar, high = np.clip(m.layers["tar"], 0, 1), m.layers["high"] * mask
    red = 0.08 + 0.92 * np.clip(m.layers["patch"], 0, 1)
    red += (0.46 - red) * np.clip(tar * 1.4, 0, 1)
    out = np.empty((m.h, m.w, 4), np.uint8)
    grain = (np.random.default_rng(3).random(high.shape, np.float32) - 0.5) * mask  # slopes this small would show their steps
    for n, layer in enumerate((red, np.clip(m.layers["mark"], 0, 1) * (0.86 + 0.28 * fray) * free, np.clip(m.layers["dust"], 0, 1) * (1 - 0.55 * tar * mask), WATER + (high + 1.6) * HIGH_CM + grain / 255)):
        out[..., n] = np.clip(layer, 0, 1) * 255 + 0.5
    folder = pathlib.Path(o.out)
    folder.mkdir(parents=True, exist_ok=True)
    Image.fromarray(out, "RGBA").save(folder / "StreetMap.png")
    note = {"plot": [m.x0, m.y0, m.w * m.cm, m.h * m.cm], "cm_per_pixel": m.cm, "size": [m.w, m.h], "first_row": "the smallest y, first column the smallest x",
            "red": "0.08 old asphalt, 0.46 tar, from 0.62 on a patch, 1 a new one", "green": "rubber, oil, soot, open cracks", "blue": "dust and ash",
            "alpha": f"height: water stands below {WATER}, a centimetre is {HIGH_CM}"}
    (folder / "StreetMap.json").write_text(json.dumps(note, indent=1) + "\n")
    if folder == MAPS:
        files = [{"path": f"Street/Maps/{path.name}", "sha256": hashlib.sha256(path.read_bytes()).hexdigest(), "bytes": path.stat().st_size} for path in (folder / "StreetMap.png",)]
        entry = {"id": "Surfaces/StreetMap", "kind": "surface", "title": "Map of the road around the towers", "author": "Peak", "licence": "CC0-1.0",
                 "source": "Tools/assets/street/ground_map.py", "changes": "Made by us.", "tile_cm": m.w * m.cm, "materials": {"surface": {"street": files[0]["path"]}}, "files": files}
        (ROOT / "Assets" / "manifest" / "street_ground_map.json").write_text(json.dumps([entry], indent=1) + "\n")
    for n in ("patch", "tar", "mark", "dust", "high"):
        v = m.layers[n][road]
        print(f"{n}: mean {v.mean():.3f}, 1 % {np.percentile(v, 1):.2f}, 99 % {np.percentile(v, 99):.2f}")
    print(f"under water: {(high[road] < -1.6).mean() * 100:.1f} % of the road; {(folder / 'StreetMap.png').stat().st_size / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
