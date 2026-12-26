"""Builds the pieces of floor one walks on in the fallen tower: slabs that hang from one storey to the next or bridge the gap to
the neighbour. A slab broke across into plates that only its bars hold together, so any length is a row of plates.

    python Tools/assets/street/build_towers_walk.py [names]

Axes: x along the slab, y across, z up; the origin of a plate lies in its middle on the surface people walk on. Plates are 219 cm
long and about 340 wide, their ends are cracks that fit each other. TornWalkFoot is the rubble where a slab runs out on a floor:
its origin lies where the slab comes out of the floor, x up the slab.
"""
import math
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import street_lib as s  # first: it brings Blender
import numpy as np

import build_towers_torn as t
import rubble_concrete as rc

PACKAGE = "towers_walk"
LONG, HALF = 219.25, 170.0
MODELS = {}
f32 = np.float32


def model(f):
    MODELS[f.__name__] = f
    return f


def crack(points, wide):
    """Distance to a crooked line through the points, negative within half its width. Narrow at both ends."""
    a = np.asarray(points, float)

    def far(x, y):
        best = None
        done = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(a, axis=0).T))]) / np.hypot(*np.diff(a, axis=0).T).sum()
        for k in range(len(a) - 1):
            d = a[k + 1] - a[k]
            u = np.clip(((x - a[k][0]) * d[0] + (y - a[k][1]) * d[1]) / (d @ d), 0, 1)
            here = done[k] + (done[k + 1] - done[k]) * u
            e = np.hypot(x - a[k][0] - u * d[0], y - a[k][1] - u * d[1]) - wide * .5 * np.minimum(1, 5 * np.minimum(here + .02, 1.02 - here))
            best = e if best is None else np.minimum(best, e)
        return best
    return far


def walked(r, start, end, n, off):
    """A crooked way from one place to another."""
    u = np.linspace(0, 1, n)[:, None]
    p = np.asarray(start, float) * (1 - u) + np.asarray(end, float) * u
    p[1:-1] += r.normal(0, off, (n - 2, 2))
    return p


def frayed(r, n, deep):
    """How far a tear cuts into a side, at n places along it: long slants with small teeth."""
    u = np.linspace(0, 1, n)
    knots = np.linspace(0, 1, 5)
    return np.clip(np.interp(u, knots, r.uniform(.12, 1, 5)) * deep + r.normal(0, .9, n), .4, 34)


def carpet_tile(k, r, at, open_sides, seed):
    """One tile of 50 cm with its lower corner at `at`. open_sides: the directions in which no tile lies any more."""
    n, wide = 25, 49.4
    cut = {}
    lift = []
    for way in open_sides:
        if r.random() < .62:
            cut[way] = frayed(r, n, r.uniform(7, 25))
        if r.random() < .68:
            lift.append((way, r.uniform(12, 26), r.uniform(3, 9.5), r.uniform(-1, 1)))
    s0, t0 = np.meshgrid(np.linspace(0, 1, n), np.linspace(0, 1, n))
    none = np.zeros(n)
    low, high = cut.get((-1, 0), none)[:, None], wide - cut.get((1, 0), none)[:, None]
    u = low + (high - low) * s0
    low, high = cut.get((0, -1), none)[None, :], wide - cut.get((0, 1), none)[None, :]
    v = low + (high - low) * t0
    x, y = u.copy(), v.copy()
    z = np.full_like(u, .55 + .15 * r.random()) + .12 * rc.noise(np.stack([at[0] + u, at[1] + v, u * 0 + 4], -1), 11, seed)
    for way, deep, up, lean in lift:
        along, across = (s0, t0) if way[0] else (t0, s0)
        edge = along if sum(way) > 0 else 1 - along
        bend = np.clip(1 - (1 - edge) * wide / deep, 0, 1) * np.clip(.62 + .38 * lean * (2 * across - 1) + .16 * np.sin(across * 9 + lean * 5), .08, 1)
        z += bend ** 1.7 * up
        x -= way[0] * bend ** 2 * up * .45
        y -= way[1] * bend ** 2 * up * .45
    if r.random() < .3:
        cx, cy = r.integers(2), r.integers(2)
        d = np.clip(1 - (np.abs(u - cx * wide) + np.abs(v - cy * wide)) / r.uniform(26, 48), 0, 1)
        z, x = z + d ** 1.6 * r.uniform(4, 10), x + (1 - 2 * cx) * d ** 2 * 5
    if open_sides:  # it slid a little, away from the tiles that still hold
        turn, push = r.normal(0, .035), r.uniform(.3, 2.6)
        way = np.sum(open_sides, 0)
        x, y = x + way[0] * push - turn * (v - 25), y + way[1] * push + turn * (u - 25)
        z = z + .35
    t.sheet(k, np.stack([at[0] + x, at[1] + y, z], -1), .7, "Carpet")


def carpet_scrap(k, r, at):
    """A torn-off piece, a hand or two long, curled."""
    n = 15
    a, b = np.meshgrid(np.linspace(-1, 1, n), np.linspace(-1, 1, n))
    long, wide, turn, curl = r.uniform(9, 17), r.uniform(4, 9), r.uniform(0, 6.28), r.uniform(.8, 4.5)
    x = a * long + frayed(r, n, 5)[:, None] * a
    y = b * wide * (1 - .35 * np.abs(a)) + frayed(r, n, 4)[None, :] * b
    z = .6 + curl * np.abs(a) ** 2.4 * (1 + .4 * b)
    c, d = math.cos(turn), math.sin(turn)
    t.sheet(k, np.stack([at[0] + c * x - d * y, at[1] + d * x + c * y, z], -1), .7, "Carpet")


PLANK, OAK, SEAM = 207 / 11, 207.0, 10.05  # a board's width, what the picture of FloorOak covers, and its first seam


def oak_board(k, r, y0, x0, x1, row, low=.15):
    """One board along the slab from x0 to x1, its lower side at y0: both ends broke along the grain, and one may stand up."""
    long, wide = x1 - x0, PLANK - .25
    if long < 9:
        return
    cols = np.sort(np.concatenate([np.linspace(0, 1, 9), r.uniform(.04, .96, 9)]))
    ends = []
    for _ in range(2):  # slivers of the grain beside short steps
        rough = min(long * .3, r.uniform(4, 13))
        ends.append(np.clip(rough * (.5 + r.uniform(-.5, .5) * (2 * cols - 1)) + rough * .55 * r.random(len(cols)) * r.choice([.3, 1, 1.4], len(cols)), 0, long * .42))
    t0 = np.linspace(0, 1, max(8, int(long / 6)))[:, None]
    x = x0 + ends[0][None, :] * (1 - t0) + t0 * long - ends[1][None, :] * t0
    y = np.broadcast_to(cols[None, :] * wide, x.shape).copy()
    uv = np.stack([(SEAM + row * PLANK + y + .12) / OAK, (x + 41.0 * row) / OAK], -1)
    z = np.full_like(x, low + .55)
    if r.random() < .45:
        reach, up = min(long * .8, r.uniform(25, 60)), r.uniform(2, 11)
        near = (x - x0) if r.random() < .5 else (x1 - x)
        z += np.clip(1 - near / reach, 0, 1) ** 1.35 * up * (1 + r.uniform(-.25, .25) * (2 * cols - 1))
    turn = r.normal(0, .008)
    t.sheet(k, np.stack([x, y0 + y + turn * (x - (x0 + x1) / 2), z], -1), 1.0, "Oak", uv=uv, shift=False)


def oak_floor(k, r, inside, left):
    """The boards still on a plate. left(y): from where to where along x they lie there, a list of pairs."""
    k.use("Oak", "laminate_floor_03", tile=OAK, tint=(.62, .66, .72), roughness=1.5)  # under the dust of the ceiling
    for row in range(-9, 9):
        y0 = row * PLANK
        for x0, x1 in left(y0 + PLANK / 2):
            x0, x1 = max(x0 + r.normal(0, 13), -LONG / 2 + r.uniform(1.5, 12)), min(x1 + r.normal(0, 13), LONG / 2 - r.uniform(1.5, 12))
            fits = [x for x in np.arange(x0, x1, 4.0) if min(inside(x, y0), inside(x, y0 + PLANK)) > 1.5]
            if r.random() > .1 and fits:
                oak_board(k, r, y0, max(x0, fits[0]), min(x1, fits[-1] + 3), row)
    for _ in range(16):  # slivers that flew off
        a, long, wide = r.uniform(0, 6.28), r.uniform(5, 19), r.uniform(.5, 2.6)
        at = r.uniform((-LONG / 2 + 12, -HALF + 25), (LONG / 2 - 12, HALF - 25))
        u, v = np.meshgrid(np.linspace(-.5, .5, 4), np.linspace(-.5, .5, 3))
        x, y = u * long, v * wide * (1 - 1.5 * np.abs(u))
        c, d = math.cos(a), math.sin(a)
        p = np.stack([at[0] + c * x - d * y, at[1] + d * x + c * y, .5 + r.uniform(.6, 1.8) + u * r.uniform(-1, 1)], -1)
        t.sheet(k, p, r.uniform(.4, 1.0), "Oak", uv=np.stack([(SEAM + 9 + y) / OAK, x / OAK], -1), shift=False)


def plate(name, seed, cracks=(), bare=(), under=(), covering=None, boards=None, count=24000, step=.95):
    """cracks: (points, width) across the surface. bare: (x, y, half x, half y) where the screed came off, 3 to 4 cm deep.
    under: the same below, where the bars show. covering(x, y): how much of the carpet is left there, 0 to 1. boards(y): from where
    to where along x oak boards are left there."""
    k = t.concrete(s.Kit(name, seed))
    r = np.random.default_rng(seed)
    side = {1: t.Line(LONG, seed + 1, -13, 13, .8), -1: t.Line(LONG, seed + 2, -13, 13, .8)}
    for line in side.values():
        line.END = 0.0
        line.y[[0, 1, -2, -1]] = 0.0
    p = rc.Piece((-LONG / 2 - 4, -HALF - 17, -26.5), (LONG / 2 + 4, HALF + 17, 1.5), step=step, seed=seed)
    xs, ys = p.axes[0], p.axes[1]
    right, left = (np.asarray(HALF + side[n](xs), f32)[:, None, None] for n in (1, -1))
    ends = np.asarray(3.0 * t.wander(ys, 7, 60) + 1.6 * t.wander(ys, 9, 17), f32)[None, :, None]  # the same line for all: they fit
    lean = {n: np.asarray(r.uniform(-5, 8) + 6 * t.wander(xs, seed + 20 + n, 50), f32)[:, None, None] for n in (1, -1)}
    gone = [(np.array(b[:2], float), np.array(b[2:4], float), n) for n, b in enumerate(bare)]
    spalled = [(np.array(b[:2], float), np.array(b[2:4], float), n) for n, b in enumerate(under)]
    split = [(crack(c, w), w) for c, w in cracks]

    def hole(x, y, z, places, depth, up):
        out = None
        for at, half, n in places:
            q = np.hypot((x - at[0]) / half[0], (y - at[1]) / half[1])
            q = q + .22 * np.sin(x / 11 + n * 2.1) * np.sin(y / 13 + n) + .12 * np.sin(x / 5 + y / 7 + n)
            d = np.maximum((q - 1) * min(half) * .8, (-depth - z) if up else (z + 25 - depth))
            out = d if out is None else np.minimum(out, d)
        return out

    def broken(x, y, z):
        tilt = (z + 12.5) / 12.5
        out = np.maximum(y - right + lean[1] * tilt, -y - left + lean[-1] * tilt)
        out = np.maximum(out, np.abs(x - ends) - LONG / 2 + .8 + .10 * np.abs(z + 8))
        for far, wide in split:
            out = np.maximum(out, np.minimum(-far(x, y) - np.maximum(-z, 0) * .22 * wide / 2.4, z + 9 + wide))
        if gone:
            out = np.maximum(out, -hole(x, y, z, gone, 3.4, True))
        if spalled:
            out = np.maximum(out, -hole(x, y, z, spalled, 4.6, False))
        return out

    p.solve(broken, lambda x, y, z: np.maximum(z, -25.0 - z), rough=.62, spall=2.4, stone=.75, facet=9)
    p.put(k, count)

    # Bars: out of both sides, through the cracks at the ends, and behind what came off below.
    runs, rad = [], []
    for n in (1, -1):
        for level in (-20.6, -5.6):
            at = -LONG / 2 + r.uniform(6, 14)
            while at < LONG / 2 - 6:
                if r.random() > (.30 if level < -12 else .55):
                    start = np.array([at, n * (HALF + side[n](np.array([at]))[0] - 14), level + r.uniform(-1, 1)])
                    pull = t.wander(np.array([at]), seed + 90 + n, 60)[0]
                    b = rc.bend(start + [0, n * 12, 0], np.array([pull * .6 + r.normal(0, .1), n, r.normal(0, .07)]), r.uniform(14, 34 + 34 * max(-pull, 0)), r, r.uniform(.2, .9), .35, 8)
                    runs.append(np.concatenate([[start], b]))
                    rad.append(.75 * r.choice([1, 1, 1.25]))
                at += 17 * r.uniform(.75, 1.3)
    for n in (1, -1):
        for level in (-20.0, -5.0):
            for at in np.arange(-HALF + 14, HALF - 10, 17.0) + r.uniform(-3, 3):
                if r.random() < .75:
                    x = n * (LONG / 2 - 12)
                    runs.append(np.array([[x, at, level], [x + n * 9, at + r.normal(0, .6), level + r.normal(0, .5)], [x + n * 21, at + r.normal(0, 1.4), level + r.normal(0, 1.2)]]))
                    rad.append(.75)
    for at, half, n in spalled:
        for d in np.arange(-half[1] + 5, half[1] - 3, 16.0):
            reach = half[0] * math.sqrt(max(1 - (d / half[1]) ** 2, 0)) + 6
            runs.append(np.array([[at[0] + u * reach, at[1] + d + r.normal(0, .5), -21.6 - 1.2 * (1 - u * u) * r.random()] for u in (-1, -.4, .3, 1)]))
            rad.append(.75)
        for d in np.arange(-half[0] + 6, half[0] - 3, 18.0):
            reach = half[1] * math.sqrt(max(1 - (d / half[0]) ** 2, 0)) + 6
            runs.append(np.array([[at[0] + d + r.normal(0, .5), at[1] + u * reach, -20.2] for u in (-1, -.3, .4, 1)]))
            rad.append(.75)
    rc.bars(k, runs, rad, sides=6, every=4.0, seed=seed)

    # What is left of the carpet. Where a tile's neighbour is gone, that side was torn off or came up from the glue.
    inside = lambda x, y: min(HALF + side[1](np.array([x]))[0] - y, y + HALF + side[-1](np.array([x]))[0])
    if covering:
        k.use("Carpet", "dirty_carpet", tile=60, tint=(1.5, 1.8, 2.3))
        corner = lambda i, j: (-LONG / 2 + 7 + i * 51.4, j * 50.0 + .2)
        left_over = set()
        for i in range(4):
            for j in range(-4, 4):
                x0, y0 = corner(i, j)
                if r.random() <= covering(x0 + 25, y0 + 25) and min(inside(x0 + a, y0 + b) for a in (0, 50) for b in (0, 50)) >= 3:
                    left_over.add((i, j))
        for i, j in sorted(left_over):
            # The rows at the ends of a plate go on with the next one, so they are not open there.
            open_sides = [(-1, 0)] * (i > 0 and (i - 1, j) not in left_over) + [(1, 0)] * (i < 3 and (i + 1, j) not in left_over)
            open_sides += [(0, n) for n in (-1, 1) if (i, j + n) not in left_over]
            carpet_tile(k, r, corner(i, j), open_sides, seed)
            for n in open_sides:
                if r.random() < .4:
                    x0, y0 = corner(i, j)
                    at = np.array([x0 + 25 + n[0] * r.uniform(36, 62), y0 + 25 + n[1] * r.uniform(36, 62)])
                    if abs(at[0]) < LONG / 2 - 14 and inside(*at) > 14:
                        carpet_scrap(k, r, at)

    if boards:
        oak_floor(k, r, inside, boards)

    # Crumbs: along the sides, in the cracks and where the screed came off, hardly any where people walk.
    places, sizes = [], []
    for n in (1, -1):
        m = 60
        x = r.uniform(-LONG / 2 + 5, LONG / 2 - 5, m)
        y = n * (HALF + side[n](x) - 4 - r.exponential(20, m))
        places.append(np.stack([x, y, np.zeros(m)], -1)), sizes.append(np.clip(r.lognormal(1.05, .6, m), 1.4, 11))
    for at, half, n in gone:
        m = int(half[0] * half[1] / 40)
        q = r.normal(0, .42, (m, 2)) * half + at
        places.append(np.concatenate([q, np.full((m, 1), -3.3)], 1)), sizes.append(np.clip(r.lognormal(.9, .5, m), 1.2, 7))
    m = 45
    places.append(np.stack([r.uniform(-LONG / 2 + 5, LONG / 2 - 5, m), r.uniform(-HALF + 25, HALF - 25, m), np.zeros(m)], -1)), sizes.append(np.clip(r.lognormal(.55, .45, m), 1.0, 4))
    t.crumbs(k, np.concatenate(places), np.concatenate(sizes), seed)
    return k


R = np.random.default_rng


@model
def TornWalkA():
    """Bare screed, cracked across and lengthwise."""
    r = R(1)
    return plate("TornWalkA", 201, cracks=[(walked(r, (-112, -60), (112, 35), 9, 7), 2.6), (walked(r, (10, 0), (-20, 172), 7, 6), 2.0), (walked(r, (-60, -44), (-75, -172), 5, 5), 1.8)],
                 bare=[(-52, 96, 38, 27)], under=[(30, -40, 52, 36), (-60, 90, 30, 44)])


@model
def TornWalkB():
    """The carpet still lies on most of it."""
    r = R(2)
    return plate("TornWalkB", 212, cracks=[(walked(r, (-112, 108), (60, 172), 6, 6), 2.6), (walked(r, (112, -70), (-20, -172), 7, 6), 2.2)],
                 bare=[(66, -96, 30, 34)], under=[(-20, 60, 60, 30)], covering=lambda x, y: .97 if abs(y) < 90 else .62)


@model
def TornWalkC():
    """The screed is gone from half of it."""
    r = R(3)
    return plate("TornWalkC", 223, cracks=[(walked(r, (-112, -20), (30, 172), 8, 7), 2.8), (walked(r, (-30, 60), (112, -30), 6, 6), 2.0)],
                 bare=[(30, -70, 62, 48), (-62, -112, 34, 36), (70, 40, 26, 30)], under=[(40, 80, 34, 48)])


@model
def TornWalkD():
    """Some carpet on one side, a long crack beside it."""
    r = R(4)
    return plate("TornWalkD", 234, cracks=[(walked(r, (-112, 6), (112, 22), 10, 5), 3.0), (walked(r, (40, 14), (55, 172), 6, 6), 1.9)],
                 bare=[(-40, 104, 44, 30)], under=[(0, -80, 66, 40)], covering=lambda x, y: .9 if y < -20 else .06)


@model
def TornWalkE():
    """Bare, with one deep hole at its side."""
    r = R(5)
    return plate("TornWalkE", 245, cracks=[(walked(r, (-112, -110), (20, -40), 6, 6), 2.4), (walked(r, (20, -40), (112, -140), 6, 6), 2.4), (walked(r, (20, -40), (0, 172), 8, 7), 2.0)],
                 bare=[(12, 128, 44, 40), (-80, 30, 24, 28)], under=[(-30, 10, 50, 50)])


@model
def TornWalkF():
    """It came out of a flat: oak boards on one end, broken off along the crack."""
    r = R(6)
    return plate("TornWalkF", 267, cracks=[(walked(r, (15, -172), (45, 172), 9, 8), 2.6), (walked(r, (30, 20), (112, 60), 6, 6), 2.0)], bare=[(70, -80, 34, 42)],
                 under=[(-20, -40, 48, 36)], boards=lambda y: [(-112, -5 + 34 * math.sin(y / 47) + 14 * math.sin(y / 17))] if abs(y + 15) < 128 else [])


@model
def TornWalkG():
    """Out of a flat too: only a strip of boards along one side is left, and a few single ones."""
    r = R(7)
    return plate("TornWalkG", 278, cracks=[(walked(r, (-112, 30), (112, -8), 10, 6), 2.8), (walked(r, (-30, 18), (-55, 172), 6, 6), 1.9)], bare=[(50, 100, 40, 30)],
                 under=[(20, 60, 60, 34)], boards=lambda y: [(-112, -20 + 20 * math.sin(y / 19)), (8 + 20 * math.sin(y / 19), 112)] if y < -72 else [(-60, 25)] if -72 < y < -35 else [(20, 62)] if 40 < y < 58 else [])


@model
def TornWalkFoot():
    """Where the end of a slab ran out on the floor: crushed concrete along the line, and loose bits that get fewer further away."""
    k = t.concrete(s.Kit("TornWalkFoot", 256))
    r = R(256)
    long, wide = 80.0, 366.0
    x, y = np.meshgrid(np.linspace(-long, long, 122), np.linspace(-wide / 2, wide / 2, 250), indexing="ij")
    p = np.stack([x, y, x * 0], -1)
    reach = 15 + 17 * rc.noise(p * [0, 1, 0], 46, 21, 4, .62) + 13 * rc.noise(p, 15, 22, 3, .6)
    out = 1 - np.abs(x - 3 - 9 * rc.noise(p * [0, 1, 0], 70, 23, 2)) / np.maximum(reach, 1)
    out = np.minimum(out, 4 * (1 - np.abs(y) / (wide / 2 - 8 + 14 * rc.noise(p, 34, 12, 2))))
    side = np.clip((np.abs(y) - 100) / 60, 0, 1)
    high = np.clip(out, -.2, 1) * (1.9 + 7 * side) + (.8 * rc.noise(p, 6, 14, 2) + .35 * rc.noise(p, 2.6, 15, 2)) * np.clip(out * 4, 0, 1) - .25
    v = np.stack([x, y, high], -1).reshape(-1, 3)
    i = np.arange(len(v)).reshape(x.shape)
    q = [i[:-1, :-1].ravel(), i[:-1, 1:].ravel(), i[1:, 1:].ravel(), i[1:, :-1].ravel()]
    f = np.concatenate([np.stack([q[0], q[2], q[1]], -1), np.stack([q[0], q[3], q[2]], -1)])
    f = f[np.maximum.reduce([v[f[:, n], 2] for n in range(3)]) > -.2]
    used, f = np.unique(f, return_inverse=True)
    v, f = v[used], f.reshape(-1, 3)
    if rc.normals(v, f)[:, 2].mean() < 0:
        f = f[:, ::-1]
    rc.put(k, v, f, np.full(len(f), "Break", object), seed=3)
    m = 900
    px = r.laplace(0, 24, m)
    py = np.where(r.random(m) < .45, r.choice([-1, 1], m) * r.uniform(90, wide / 2, m), r.uniform(-wide / 2, wide / 2, m))
    outer = np.abs(py) > 105
    big = np.clip(r.lognormal(.75, .7, m), .9, 17) * np.where(outer, 1.35, .60) * np.clip(1.25 - np.abs(px) / 130, .5, 1)
    t.crumbs(k, np.stack([px, py, np.where(np.abs(px) < 14, 1.0 + 3 * outer, 0)], -1), big, 7)
    for n in range(7):  # flat pieces of the slab's skin, at the sides
        w = r.uniform(9, 24, 2)
        at = np.array([r.normal(0, 20), r.choice([-1, 1]) * r.uniform(105, 165), 3.4])
        piece = rc.Piece((-w[0] - 3, -w[1] - 3, -3.2), (w[0] + 3, w[1] + 3, 3.2), step=.9, seed=400 + n)
        shape = rc.slab_outline((w[0] * 2, w[1] * 2), 400 + n)
        piece.solve(lambda x, y, z: rc.polygon(x, y, shape), lambda x, y, z: np.abs(z) - 2.4, rough=.6, spall=1.6, stone=.7, facet=7)
        a, b = r.uniform(0, 6.28), r.uniform(-.35, .35)
        turn = np.eye(4)
        turn[:3, :3] = np.array([[math.cos(a), -math.sin(a), 0], [math.sin(a), math.cos(a), 0], [0, 0, 1]]) @ np.array([[1, 0, 0], [0, math.cos(b), -math.sin(b)], [0, math.sin(b), math.cos(b)]])
        turn[:3, 3] = at
        piece.put(k, 900, turn=turn)
    return k


def main(models=MODELS):
    for name in sys.argv[1:] or list(models):
        models[name]().finish(PACKAGE, sharp=58)


if __name__ == "__main__":
    main()
