"""Builds the pieces of a building that broke: slabs, beams, a column, stairs and lumps of reinforced concrete.

    PEAK_CACHE=... python Tools/assets/street/build_rubble.py [names]       all of them without names

The shapes come from rubble_concrete.py (distance fields, so the breaks have real stones and chips), the pictures of the breaks
and the bars from rubble_pictures.py. Ducts, ceilings and paper are in rubble_office.py, whole heaps from photo scans in
rubble_scans.py. Every piece lies flat with its middle over the origin and its lowest concrete at z = 0; bars may reach lower.
Core/RubblePiles.h has the sizes of all of them: change both together.
"""
import pathlib
import sys

import numpy as np

sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent)]
import street_lib as s  # noqa: E402
import rubble_concrete as rc  # noqa: E402
import rubble_office as office  # noqa: E402
import towers_cedar_broken as cedar  # noqa: E402

PICTURES = s.BUILT / "Street" / "RubblePictures"
OUT = {}


def kit(name, seed=1):
    k = s.Kit(name, seed)
    k.use("Face", "concrete_wall_007", tile=216, tint=(.74, .80, 1.0))
    k.own("Break", {r: PICTURES / f"break_{r}.jpg" for r in ("color", "normal", "orm")}, tile=140)
    k.own("Bar", {r: PICTURES / f"bar_{r}.jpg" for r in ("color", "normal", "orm")}, tile=20)
    return k


def lifted(z):
    m = np.eye(4)
    m[2, 3] = z
    return m


# How a thin plate or a beam breaks: runs of a hand's length that are nearly flat, and small chips along the edges.
BREAK = {"rough": .5, "facet": 24, "stone": .45, "bumps": .45}


def raised(runs, z):
    return [np.asarray(a) + [0, 0, z] for a in runs]


# ---------------------------------------------------------------- floors

def slab(name, size, thick, seed, step=.8, triangles=22000, lean=(.2, .15), chance=.7, corners=6, wild=.16, long=(14, 60), spall=3.0, tiles=0, stub=None):
    """A piece of floor with its mat of bars. tiles: side of floor tiles that partly hold on, cm. stub: (x, y, side, height) of a column."""
    k, h = kit(name, seed), thick / 2
    out = rc.slab_outline(size, seed, corners, wild)
    lies = lambda x, y: 0
    if tiles:
        k.use("Tiles", "floor_tiles_06", tile=tiles * 6, tint=(.8, .8, .8))
        a = np.random.default_rng(seed).random((64, 64)) < .8
        near = np.add.outer(np.hypot(*np.mgrid[-32:32, -32:32]), np.zeros(1))[..., 0]
        a &= np.random.default_rng(seed + 1).random((64, 64)) * max(size) / tiles * .62 > near - max(size) / tiles * .18
        lies = lambda x, y: a[np.floor(x / tiles).astype(int) + 32, np.floor(y / tiles).astype(int) + 32] * 1.7
    cast = lambda x, y, z: np.maximum(z - h - lies(x, y), -h - z)
    broken = lambda x, y, z: rc.polygon(x + z * lean[0], y - z * lean[1], out)
    high = h
    if stub:
        cx, cy, side, high = stub
        col = lambda x, y: np.maximum(np.abs(x - cx), np.abs(y - cy)) - side / 2
        flat = cast
        cast = lambda x, y, z: np.minimum(flat(x, y, z), np.maximum(col(x, y), -h - z))
        floor = broken
        broken = lambda x, y, z: np.maximum(floor(x, y, z), z - high - .35 * (x - cx) + .2 * (y - cy))
    p = rc.Piece((-size[0] / 2 - 9, -size[1] / 2 - 9, -h), (size[0] / 2 + 9, size[1] / 2 + 9, high + (2 if tiles else 12 if stub else 0)), step=step, seed=seed)
    p.solve(broken, cast, spall=spall, **BREAK)
    split = (lambda mid, way, flat: np.where(flat & (way[:, 2] > .5) & (mid[:, 2] > h + 1), "Tiles", "")) if tiles else None
    p.put(k, triangles, turn=lifted(h), split=split)
    radius = .65 if thick < 18 else .8
    rc.bars(k, raised(rc.net(out, -h * .52, seed, long=long, chance=chance), h), radius)
    if stub:
        r, runs = np.random.default_rng(seed + 5), []
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                if (dx or dy) and r.random() < .85:
                    at = np.array([cx + dx * (side / 2 - 4.5), cy + dy * (side / 2 - 4.5), high + h - 25])
                    runs.append(np.concatenate([[at], rc.bend(at + [0, 0, 20], (.15 * dx, .15 * dy, 1), r.uniform(35, 85), r, .12, .5)]))
        rc.bars(k, runs, 1.1)
    return k.finish("rubble", sharp=58)


def road(name, size, seed, top=9.0, below=13.0, step=.95, triangles=20000):
    """A plate of the street that was pushed up: asphalt on a bed of concrete, which broke farther in or out than the asphalt did."""
    k, h = kit(name, seed), top + below
    k.use("Asphalt", "asphalt_02", tile=300, tint=(.62, .62, .64))
    out, under = rc.slab_outline(size, seed, 7, .2), rc.slab_outline((size[0] * .95, size[1] * .93), seed + 3, 7, .22)
    p = rc.Piece((-size[0] / 2 - 9, -size[1] / 2 - 9, 0), (size[0] / 2 + 9, size[1] / 2 + 9, h), step=step, seed=seed)
    broken = lambda x, y, z: np.where(z > below, rc.polygon(x + (z - below) * .3, y, out), rc.polygon(x, y - (z - below) * .35, under))
    p.solve(broken, lambda x, y, z: np.maximum(z - h, -z), spall=2.0, rough=.6, facet=18, stone=.6, bumps=.5)
    p.put(k, triangles, split=lambda mid, way, flat: np.where(mid[:, 2] > below - .3, "Asphalt", ""))
    return k.finish("rubble", sharp=50)


def deck(name, size, seed):
    """Floor of an office tower: thin concrete poured on corrugated steel, whose sheet comes off at the edges."""
    k, h = kit(name, seed), 5.5
    k.use("Deck", "corrugated_iron_02", tile=150, tint=(.75, .77, .8), metallic=1)
    out = rc.slab_outline(size, seed, 6, .12)
    wave = lambda x: np.clip(np.abs((x / 30) % 1 - .5) * 5.2 - .8, 0, 1) * 6.0
    p = rc.Piece((-size[0] / 2 - 9, -size[1] / 2 - 9, -h - 6), (size[0] / 2 + 9, size[1] / 2 + 9, h), step=.85, seed=seed)
    p.solve(lambda x, y, z: rc.polygon(x + z * .3, y - z * .2, out), lambda x, y, z: np.maximum(z - h, (-h - 6 + wave(x) - z) * .8), spall=2.0, **BREAK)
    p.put(k, 22000, turn=lifted(h + 6))
    # The sheet: under the concrete, a little larger than it, bent down where nothing holds it.
    far = rc.crooked([a * [1.05, 1.07] for a in rc.slab_outline(size, seed, 6, .12)[::4]], seed + 9, .02, 1)
    xs, ys = np.arange(-size[0] / 2 - 12, size[0] / 2 + 12.1, 2.5), np.arange(-size[1] / 2 - 14, size[1] / 2 + 14.1, 8.0)
    X, Y = np.meshgrid(xs, ys, indexing="ij")
    over = np.maximum(rc.polygon(X, Y, out), 0)
    Z = wave(X) - .5 - .022 * over ** 2 - over * .1 * rc.noise(np.stack([X, Y, X * 0], -1).reshape(-1, 3), 60, seed).reshape(X.shape)
    keep = rc.polygon(X, Y, far) < 0
    v, f, at = [], [], np.arange(X.size).reshape(X.shape)
    top = np.stack([X, Y, Z], -1).reshape(-1, 3)
    v = np.concatenate([top, top - [0, 0, .35]])
    quads = np.argwhere(keep[:-1, :-1] & keep[1:, :-1] & keep[:-1, 1:] & keep[1:, 1:])
    a, b, c, d = [at[quads[:, 0] + i, quads[:, 1] + j] for i, j in ((0, 0), (1, 0), (1, 1), (0, 1))]
    f = np.concatenate([np.stack([a, b, c], -1), np.stack([a, c, d], -1)])
    f = np.concatenate([f, f[:, ::-1] + X.size])
    uv = v[f][..., :2] / 150
    rc.solid(k, v, f, np.zeros(len(f), int), ["Deck"], uv)
    rc.bars(k, raised(rc.net(out, 1, seed, spacing=15, long=(10, 45), chance=.6), h + 6), .35, sides=6)
    return k.finish("rubble", sharp=50)


def fold(name, size, thick, seed, angle=62):
    """A floor that broke across and hangs together by its bars: two plates with a gap, the second one steeply down."""
    k, h, a = kit(name, seed), thick / 2, np.radians(angle)
    left, right = rc.slab_outline(size, seed, 5, .1), rc.slab_outline((size[0] * .7, size[1] * .96), seed + 1, 5, .12)
    turn = lambda q: np.stack([q[..., 0] * np.cos(a) + q[..., 2] * np.sin(a), q[..., 1], -q[..., 0] * np.sin(a) + q[..., 2] * np.cos(a)], -1)
    edge = left[:, 0].max()
    hinge = np.array([edge + 6, 0, -4.0])
    for side, (o, wide) in enumerate(((left, size[0]), (right, size[0] * .7))):
        p = rc.Piece((-wide / 2 - 9, -size[1] / 2 - 9, -h), (wide / 2 + 9, size[1] / 2 + 9, h), step=.8, seed=seed + side)
        p.solve(lambda x, y, z, o=o: rc.polygon(x + z * .25, y - z * .1, o), lambda x, y, z: np.abs(z) - h, **BREAK)
        m = np.eye(4)
        if side:
            m[:3, :3] = np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]])
            m[:3, 3] = hinge + m[:3, :3] @ [wide / 2 + 4, 0, 0]
            m1 = m
        p.put(k, 15000, turn=m)
        free = [b for b in rc.net(o, -h * .5, seed + side, chance=.6) if (b[-1][0] < o[:, 0].max() - 5 if side == 0 else b[-1][0] > o[:, 0].min() + 5)]
        rc.bars(k, free if side == 0 else [b @ m[:3, :3].T + m[:3, 3] for b in free], .7)
    r, runs = np.random.default_rng(seed), []
    for y in np.arange(-size[1] / 2 + 12, size[1] / 2 - 8, 15):
        start, end = np.array([edge - 16, y, h * .3]), m1[:3, :3] @ [-size[0] * .35 + 16, y + r.normal(0, 2), h * .3] + m1[:3, 3]
        runs.append(np.array([start, start + [15, 0, 0], (start + end) / 2 + [6, r.normal(0, 2), 5 + r.uniform(0, 4)], end - m1[:3, 0] * 14, end]))
    rc.bars(k, runs, .7)
    return k.finish("rubble", sharp=58)


# ---------------------------------------------------------------- beams, columns, stairs

def chips(ay, az, at, seed, deep=5.0, less=3.4):
    """How the long edges of a beam have chipped: ay and az are the distances to its two faces, negative inside."""
    return (ay + az) * .707 + np.clip(deep * rc.noise(at, 34, seed, 3) - less, -9, 5)


def beam(name, long, wide, high, seed, across=4, step=.9, triangles=22000, ends=((.35, 6), (-.3, 5)), bar=1.1, hoops=2, reach=(35, 100), bend=0.0):
    """A beam or a column lying down, broken off at both ends, with its cage of bars. bend: cm that its middle sagged where it cracked."""
    k, r, L, w, h = kit(name, seed), np.random.default_rng(seed), long / 2, wide / 2, high / 2
    p = rc.Piece((-L - 22, -w - 1, -h - 1), (L + 22, w + 1, h + 1), step=step, seed=seed)

    def broken(x, y, z):
        out = np.maximum(x - L + z * ends[0][0] + ends[0][1] * np.sin(y * .14), -x - L + z * ends[1][0] + ends[1][1] * np.sin(y * .1 + 1))
        X, Y, Z = np.broadcast_arrays(x, y, z)
        near = (np.abs(Y) > w - 9) & (np.abs(Z) > h - 9)
        q = np.stack([X[near], np.sign(Y[near]) * 100, np.sign(Z[near]) * 100], -1).astype(np.float32)
        out = np.array(np.broadcast_to(out, X.shape), np.float32)
        out[near] = np.maximum(out[near], chips(np.abs(Y[near]) - w, np.abs(Z[near]) - h, q, seed + 3))
        return out

    p.solve(broken, lambda x, y, z: np.maximum(np.abs(y) - w, np.abs(z) - h), spall=2.4, **BREAK)
    p.put(k, triangles, turn=lifted(h))
    rows = [(y, -h + 5) for y in np.linspace(-w + 5, w - 5, across)] + [(y, h - 5) for y in np.linspace(-w + 5, w - 5, max(across - 1, 2))] + [(-w + 5, 0), (w - 5, 0)]
    runs = []
    for y, z in rows:
        for sign in (-1, 1):
            if r.random() < .92:
                b = rc.bend((sign * (L - 6), y, z), (sign, 0, 0), r.uniform(*reach), r, .22, .45)
                runs.append(np.concatenate([[[sign * (L - 30), y, z]], b]))
    rc.bars(k, raised(runs, h), bar)
    loops = []
    for sign in (-1, 1):
        for i in range(hoops):
            x, t = sign * (L + 7 + i * 15 + r.uniform(-3, 3)), r.normal(0, 3, 5)
            a, c = w - 3.5, h - 3.5
            loops.append(np.array([[x, -a, -c], [x + t[0], a, -c], [x + t[1], a, c], [x + t[2], -a, c], [x + t[3], -a, -c + 3]]))
    for a in raised(loops, h):
        v, f, uv = rc.tube(np.concatenate([[a[0]], a[1:]]), .5, 6)
        rc.solid(k, v, f, np.zeros(len(f), int), ["Bar"], uv)
    return k.finish("rubble", sharp=58)


def stairs(name, steps, wide, seed):
    """A flight of stairs that broke out of its landings, lying on its underside."""
    k, run, rise, r = kit(name, seed), 28.0, 17.5, np.random.default_rng(seed)
    tilt = np.arctan2(rise, run)
    ring = [(0, 0)]
    for i in range(steps):
        ring += [(i * run, (i + 1) * rise), ((i + 1) * run, (i + 1) * rise)]
    ring += [(steps * run + 3, steps * rise - 21), (22, -21 + rise * .75)]
    ring = np.array(ring, float) - [steps * run / 2, steps * rise / 2]
    c, q = np.cos(-tilt), np.sin(-tilt)
    ring = ring @ np.array([[c, q], [-q, c]])  # lies on its underside
    lo, hi = ring.min(0), ring.max(0)
    L, w = (hi[0] - lo[0]) / 2 - 12, wide / 2
    middle = (hi[0] + lo[0]) / 2
    p = rc.Piece((lo[0] - 1, -w - 1, lo[1] - 1), (hi[0] + 1, w + 1, hi[1] + 1), step=.85, seed=seed)
    p.solve(lambda x, y, z: np.maximum(np.abs(x - middle + z * .3) - L + 5 * np.sin(y * .09), np.abs(y) - w - 2 + 6 * np.sin(x * .05 + 2) * (y > 0)), lambda x, y, z: np.maximum(rc.polygon(x, z, ring), np.abs(y) - w), spall=2.2, **BREAK)
    p.put(k, 26000, turn=lifted(-lo[1]))
    runs = []
    for y in np.arange(-w + 8, w - 4, 14):
        for sign in (-1, 1):
            if r.random() < .8:
                b = rc.bend((middle + sign * (L - 6), y, lo[1] + 5), (sign, 0, 0), r.uniform(25, 80), r, .1, .5)
                runs.append(np.concatenate([[[middle + sign * (L - 34), y, lo[1] + 5]], b]))
    rc.bars(k, raised(runs, -lo[1]), .7)
    return k.finish("rubble", sharp=50)


# ---------------------------------------------------------------- lumps

def lump(name, size, seed, corners=6, cast=2, triangles=10000, bars=2, paint=None, tilt=.35, thick=None):
    """A lump of concrete: it broke along a few nearly flat planes that meet in sharp edges, and one to three of its sides still are
    the face of a floor, a beam or a wall. `tilt`: how far the breaks lean. `thick`: it broke out of a slab, both faces are cast."""
    r, k, half = np.random.default_rng(seed), kit(name, seed), np.array(size, float) / 2
    if paint:
        k.use("Wall", **paint)
    angle = (np.arange(corners) + r.uniform(-.3, .3, corners)) * 2 * np.pi / corners + r.uniform(0, 6.3)
    n = np.stack([np.cos(angle), np.sin(angle), r.normal(0, tilt, corners)], -1)
    if not thick:  # it is broken on top as well, in one or two planes
        n = np.concatenate([n, [[r.normal(0, .35), r.normal(0, .35), 1], [r.choice([-1, 1]) * r.uniform(.5, .9), r.normal(0, .5), 1]]])
    n /= np.linalg.norm(n, axis=1, keepdims=True)
    reach = np.linalg.norm(n * half, axis=1) * np.append(r.uniform(.80, 1.0, corners), [] if thick else [.92, .86])
    lean = r.normal(0, .05, 2)
    foot = lambda x, y, z: -z - half[2] * .98 + x * lean[0] + y * lean[1]
    side = r.uniform(0, 6.3)
    wall = lambda x, y, z: x * np.cos(side) + y * np.sin(side) + z * .02 - half[:2].min() * .78
    top = lambda x, y, z: z - half[2] * .96 - x * lean[0] * .4
    faces = [foot] + ([top] if thick else []) + ([wall] if cast > 1 else [])
    p = rc.Piece(-half * 1.05, half * 1.05, step=max(size) / 120, seed=seed)
    p.solve(lambda x, y, z: np.maximum.reduce([x * i + y * j + z * l - e for (i, j, l), e in zip(n, reach)]), lambda x, y, z: np.maximum.reduce(np.broadcast_arrays(*[f(x, y, z) for f in faces])),
            rough=.30, spall=1.2, facet=max(size) * .55, coarse=3.0, bumps=.5, stone=.55)
    split = (lambda mid, way, flat: np.where(flat & (np.abs(way[:, 2]) < .5), "Wall", "")) if paint else None
    p.put(k, triangles, turn=lifted(-p.v[:, 2].min()), split=split)
    runs = []
    for _ in range(bars):
        way = np.append(r.normal(size=2), r.normal(0, .15))
        way /= np.linalg.norm(way)
        runs.append(rc.bend(way * half * [.5, .5, .2], way, float(half[:2].max() * r.uniform(.9, 1.5)), r, .3) + [0, 0, half[2] * .8])
    if runs:
        rc.bars(k, runs, .65)
    return k.finish("rubble", sharp=40)


# ---------------------------------------------------------------- pieces that fill the boxes of the game

def cover(name, size, seed, triangles=14000, top=False, step=None, bars=.3):
    """A piece that fills its box: where the player sees concrete a bullet stops, and nowhere else. So its edges are crooked and
    chipped by no more than a few cm. `top`: a stump of wall, broken on top and at both ends, its faces towards y."""
    r, k, half = np.random.default_rng(seed), kit(name, seed), np.array(size, float) / 2
    step = step or max(max(size) / 230, .55)
    give = min(3.2, half.min() * .4)

    def line(at, n):  # a crooked line that stays within `give`
        p = np.stack([at, np.full_like(at, 31.7 * n + seed), np.full_like(at, 5.1)], -1)
        return give * (.42 + .55 * rc.noise(p, 41, seed + n, 3))

    p = rc.Piece(-half, half, step=step, seed=seed)
    xs, ys, zs = p.axes
    slope = r.uniform(-.09, .09, 4) * (1 if size[2] < 40 else .4)
    side = [np.asarray(line(ys if n < 2 else xs, n), np.float32) for n in range(4)]

    def broken(x, y, z):
        out = np.maximum(x - half[0] + side[0][None, :, None] + slope[0] * (z + half[2] * np.sign(slope[0])), -x - half[0] + side[1][None, :, None] + slope[1] * (z + half[2] * np.sign(slope[1])))
        if top:
            return np.maximum(out, z - half[2] + side[2][:, None, None])
        return np.maximum(out, np.maximum(y - half[1] + side[2][:, None, None] + slope[2] * (z + half[2] * np.sign(slope[2])), -y - half[1] + side[3][:, None, None] + slope[3] * (z + half[2] * np.sign(slope[3]))))

    cast = (lambda x, y, z: np.maximum(np.abs(y) - half[1], -half[2] - z)) if top else (lambda x, y, z: np.abs(z) - half[2])
    p.solve(broken, cast, rough=.42, spall=min(2.4, give), facet=16, stone=.6, bumps=.5)
    p.put(k, triangles, turn=lifted(half[2]))
    if top:
        runs = [rc.bend((x, r.choice([-1, 1]) * (half[1] - 4), half[2] * 2 - 14), (r.normal(0, .12), r.normal(0, .12), 1), r.uniform(24, 60), r, .1, .5) for x in np.arange(-half[0] + 9, half[0] - 6, 19) if r.random() < .62]
        rc.bars(k, runs, .65)
    else:
        ring = np.array([[-half[0], -half[1]], [half[0], -half[1]], [half[0], half[1]], [-half[0], half[1]]]) * .97
        rc.bars(k, raised(rc.net(ring, 0, seed, long=(10, 34), chance=bars), half[2] * .8), .65 if max(size) > 120 else .5)
    e = k.finish("rubble", sharp=50)
    gaps(p, half)
    return e


def gaps(p, half, count=400000):
    """Prints how far the piece stays behind the sides of its box."""
    a, b, c = [p.v[p.f[:, i]] for i in range(3)]
    size = np.linalg.norm(np.cross(b - a, c - a), axis=1)
    r = np.random.default_rng(1)
    i = r.choice(len(size), count, p=size / size.sum())
    u, v = r.random((2, count, 1))
    u, v = np.where(u + v > 1, 1 - u, u), np.where(u + v > 1, 1 - v, v)
    at = a[i] + (b[i] - a[i]) * u + (c[i] - a[i]) * v
    told = []
    for axis in range(3):
        across = [q for q in range(3) if q != axis]
        cells = [max(int(half[q] / 2), 3) for q in across]
        where = [np.clip(((at[:, q] / half[q] + 1) / 2 * n).astype(int), 0, n - 1) for q, n in zip(across, cells)]
        for sign in (-1, 1):
            far = np.full(cells, 1e9)
            np.minimum.at(far, tuple(where), half[axis] - sign * at[:, axis])
            told.append(f"{'xyz'[axis]}{'-+'[sign > 0]} {np.median(far):.1f}/{np.percentile(far, 97):.1f}")
    print("  behind the box, middle/worst 3 % in cm:", ", ".join(told), flush=True)


# ---------------------------------------------------------------- steel

def member(kit, points, ups, section, slot, wobble=None):
    """A profile along a line of points. section: a closed ring of (across, up) in cm. ups: the way up at each point."""
    a, ring = np.asarray(points, float), np.asarray(section, float)
    d = np.gradient(a, axis=0)
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    up = np.broadcast_to(np.asarray(ups, float), a.shape)
    up = up - d * (up * d).sum(1, keepdims=True)
    up = up / np.linalg.norm(up, axis=1, keepdims=True)
    side = np.cross(up, d)
    v = a[:, None] + side[:, None] * ring[None, :, :1] + up[:, None] * ring[None, :, 1:]
    if wobble is not None:
        v = v + wobble(v, np.linspace(0, 1, len(a))[:, None], ring)
    rows, n = len(a), len(ring)
    v, k = v.reshape(-1, 3), np.arange(rows * n).reshape(rows, n)
    p, q = k[:-1].ravel(), np.roll(k, -1, 1)[:-1].ravel()
    f = np.concatenate([np.stack([p, q, q + n], -1), np.stack([p, q + n, p + n], -1)])
    ends = []
    import mathutils
    tri = np.array(mathutils.geometry.tessellate_polygon([[mathutils.Vector((x, y, 0)) for x, y in ring]]))
    u, w = ring[tri[:, 1]] - ring[tri[:, 0]], ring[tri[:, 2]] - ring[tri[:, 0]]
    turned = (u[:, 0] * w[:, 1] - u[:, 1] * w[:, 0]) < 0
    tri[turned] = tri[turned][:, ::-1]
    round_ = np.roll(ring, -1, 0)
    if (ring[:, 0] * round_[:, 1] - round_[:, 0] * ring[:, 1]).sum() < 0:
        f = f[:, ::-1]
    ends = np.concatenate([tri[:, ::-1], tri + (rows - 1) * n])
    f = np.concatenate([f, ends])
    c = v[f]
    if np.einsum("ij,ij->", c[:, 0] - v.mean(0), np.cross(c[:, 1] - v.mean(0), c[:, 2] - v.mean(0))) < 0:
        f = f[:, ::-1]
    m = rc.normals(v, f)
    flat = np.abs(m).argmax(1)
    axes = np.array([[1, 2], [0, 2], [0, 1]])[flat]
    uv = np.take_along_axis(v[f], axes[:, None, :].repeat(3, 1), 2) / (kit.slots.get(slot, {}).get("tile") or 100)
    return rc.solid(kit, v, f, np.zeros(len(f), int), [slot], uv)


def i_section(high, wide, web, flange, cuts=5):
    """An I-beam from the side it lies on: its web is level, its flanges stand."""
    h, b, w = high / 2, wide / 2, web / 2
    out = [(h, y) for y in np.linspace(-b, b, cuts)] + [(h - flange, y) for y in np.linspace(b, w, cuts)] + [(-h + flange, y) for y in np.linspace(w, b, cuts)]
    out += [(-h, y) for y in np.linspace(b, -b, cuts)] + [(-h + flange, y) for y in np.linspace(-b, -w, cuts)] + [(h - flange, y) for y in np.linspace(-w, -b, cuts)]
    return np.array(out)


def steel(name, long, high, wide, seed, kink=.6, turn=26, dip=10, twist=14, torn=30):
    """A steel beam that was bent when the frame came down: it gave way at one place, where its flanges buckled, and tore off at one
    end; at the other its end plate with the bolts is still there."""
    r, k = np.random.default_rng(seed), s.Kit(name, seed)
    k.plain("Steel", "#5a382d", .62, .25)
    k.plain("Bolt", "#6d7072", .45, .8)
    n = int(long / 4)
    t = np.linspace(0, 1, n)
    give = 1 / (1 + np.exp(-(t - kink) * 60))  # all of the bend sits in one place
    yaw, pitch = np.radians(turn) * (give - .5) + np.radians(3) * np.sin(t * 5), np.radians(dip) * (give - .5)
    step = np.stack([np.cos(yaw) * np.cos(pitch), np.sin(yaw), np.sin(pitch)], -1) * long / n
    at = np.cumsum(step, 0)
    at -= (at.min(0) + at.max(0)) / 2
    roll = np.radians(twist) * (give - .5) * 2
    near = np.exp(-((t - kink) / .05) ** 2)

    def buckle(v, at_, ring):
        # The flanges fold in waves where the beam gave way, and the torn end is ragged and curls.
        a = near[:, None] * 7.5 * np.sin(t[:, None] * long / 9) * (ring[None, :, 1] / (wide / 2)) ** 2 * np.sign(ring[None, :, 0])
        end = np.clip((t[:, None] - 1) * long / torn + 1, 0, 1)
        rag = rc.noise(np.stack([np.broadcast_to(ring[None, :, 0], v.shape[:2]), np.broadcast_to(ring[None, :, 1], v.shape[:2]), np.zeros(v.shape[:2])], -1), 13, seed, 3)
        out = np.zeros_like(v)
        out[..., 1] += a + end ** 2 * 9 * rag
        out[..., 0] += end * (rag * .9 - .5) * torn
        out[..., 2] += end ** 2 * 11 * np.roll(rag, 7, 1)
        return out

    ups = np.stack([np.zeros(n), np.sin(roll), np.cos(roll)], -1)
    o = member(k, at, ups, i_section(high, wide, 1.4, 2.2), "Steel", buckle)
    way = (at[1] - at[0]) / np.linalg.norm(at[1] - at[0])
    side = np.cross([0, 0, 1], way)
    plate = [at[0] - way * 1.2 + side * y * (high / 2 + 3) + np.array([0, 0, z * (wide / 2 + 2)]) for y, z in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    member(k, [at[0] - way * 2.4, at[0] - way * .1], [0, 0, 1], [(-high / 2 - 3, -wide / 2 - 2), (high / 2 + 3, -wide / 2 - 2), (high / 2 + 3, wide / 2 + 2), (-high / 2 - 3, wide / 2 + 2)], "Steel")
    for y in np.linspace(-high / 2 + 7, high / 2 - 7, 4):
        for z in (-wide / 4, wide / 4):
            c = at[0] - way * 2.4 + side * y + [0, 0, z]
            k.rod(tuple(c - way * r.uniform(1.5, 6)), tuple(c + way * 3.5), 1.1, "Bolt", 6)
    low = min(float((np.array([p.co.z for p in o_.data.vertices])).min()) for o_ in k.parts[""]) * 100
    for o_ in k.parts[""]:
        o_.data.transform(s.mathutils.Matrix.Translation((0, 0, -low / 100)))
    return k.finish("rubble", sharp=35)


def curtain(name, columns, rows, seed, wide=133.0, high=180.0, bent=(70, 40)):
    """A part of a glass front that came off in one piece and lies on its face: mullions, transoms, a few panels and teeth of glass."""
    r, k = np.random.default_rng(seed), s.Kit(name, seed)
    k.plain("Alu", "#83878a", .42, .7)
    k.plain("Panel", "#39434b", .35, .5)
    X, Y = columns * wide / 2, rows * high / 2
    crease = r.uniform(-.25, .25)

    def shape(p):
        """Where a point of the flat frame came to lie: one corner bent up, a crease across, the whole racked."""
        x, y, z = np.moveaxis(np.asarray(p, float), -1, 0)
        u, v = x / X, y / Y
        lift = bent[0] * np.clip(u * .8 + v * .75 - .35, 0, 2) ** 1.6 + bent[1] * np.clip(-(u - crease) * 1.4 - .1, 0, 2) ** 1.4 * (.45 + .55 * np.clip(-v + .4, 0, 1))
        wave = 5 * np.sin(u * 5 + 1) * np.sin(v * 4)
        return np.stack([x + y * .10 - 14 * np.clip(u * .8 + v * .75 - .35, 0, 2) ** 2, y - 10 * np.clip(-u, 0, 1) ** 2, z + lift + wave * .6 + 3], -1)

    def bar(a, b, w, h, n=26, snapped=None):
        t = np.linspace(0, 1, n)[:, None]
        q = np.asarray(a, float) + (np.asarray(b, float) - np.asarray(a, float)) * t
        if snapped is not None:
            q = q[: max(int(n * snapped), 4)]
            q[-3:, 2] += np.array([4, 13, 27]) * r.choice([1, .6])
        member(k, shape(q), [0, 0, 1], [(-w / 2, 0), (w / 2, 0), (w / 2, h), (-w / 2, h)], "Alu")

    for i in range(columns + 1):
        x = -X + i * wide
        gone = r.random() < .22 and 0 < i < columns
        bar((x, -Y - r.uniform(0, 30), 0), (x, Y + r.uniform(0, 34), 0), 6.5, 14, 40, .7 if gone else None)
    for j in range(rows + 1):
        for i in range(columns):
            if r.random() < .9:
                y = -Y + j * high
                bar((-X + i * wide + 3.2, y, 2), (-X + (i + 1) * wide - 3.2, y, 2), 6, 10, 9, None if r.random() < .8 else .62)
    for i in range(columns):
        for j in range(rows):
            lo, hi = np.array([-X + i * wide + 3.4, -Y + j * high + 3.2]), np.array([-X + (i + 1) * wide - 3.4, -Y + (j + 1) * high - 3.2])
            luck = r.random()
            if luck < .24:  # an opaque panel between two floors
                a, b = np.meshgrid(np.linspace(lo[0], hi[0], 14), np.linspace(lo[1], hi[1], 16), indexing="ij")
                dent = 7 * rc.noise(np.stack([a, b, a * 0], -1), 70, seed + i * 7 + j, 2)
                top = shape(np.stack([a, b, 7 + dent], -1))
                sheet(k, top, .5, "Panel")
            else:  # teeth of glass along the frame
                for edge in range(4):
                    for _ in range(r.integers(1, 4)):
                        teeth(k, r, lo, hi, edge, shape)
    low = min(min(p.co.z for p in o.data.vertices) for o in k.parts[""])
    for o in k.parts[""]:
        o.data.transform(s.mathutils.Matrix.Translation((0, 0, -low)))
    return k.finish("rubble", sharp=35)


def sheet(kit, points, thick, slot):
    """A skin with thickness through a grid of points."""
    a = np.asarray(points, float)
    n = np.cross(np.gradient(a, axis=0), np.gradient(a, axis=1))
    n /= np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-9)
    rows, cols = a.shape[:2]
    v = np.concatenate([(a + n * thick / 2).reshape(-1, 3), (a - n * thick / 2).reshape(-1, 3)])
    k, m = np.arange(rows * cols).reshape(rows, cols), rows * cols
    p, q, t, w = k[:-1, :-1].ravel(), k[1:, :-1].ravel(), k[1:, 1:].ravel(), k[:-1, 1:].ravel()
    top = np.concatenate([np.stack([p, q, t], -1), np.stack([p, t, w], -1)])
    rim = np.concatenate([k[:, 0], k[-1, 1:], k[-2::-1, -1], k[0, -2:0:-1]])
    nxt = np.roll(rim, -1)
    f = np.concatenate([top, top[:, ::-1] + m, np.stack([rim, rim + m, nxt + m], -1), np.stack([rim, nxt + m, nxt], -1)])
    uv = v[:, :2] / 100
    return rc.solid(kit, v, f, np.zeros(len(f), int), [slot], uv[f])


def teeth(kit, r, lo, hi, edge, shape):
    """One shard that still sits in the rubber of a frame."""
    corner = [lo, np.array([hi[0], lo[1]]), hi, np.array([lo[0], hi[1]])]
    a, b = corner[edge], corner[(edge + 1) % 4]
    along, inward = (b - a) / np.linalg.norm(b - a), np.array([-(b - a)[1], (b - a)[0]]) / np.linalg.norm(b - a)
    size, at, long = r.uniform(12, 46), r.uniform(.12, .88) * np.linalg.norm(b - a), r.uniform(7, 44)
    tip = a + along * (at + r.uniform(-.6, .6) * size) + inward * long
    p = [a + along * np.clip(at - size / 2, 0, None), a + along * min(at + size / 2, np.linalg.norm(b - a)), tip]
    flat = np.array([[*q, 8.0] for q in p])
    top = shape(flat)
    n = np.cross(top[1] - top[0], top[2] - top[0])
    n /= np.linalg.norm(n)
    v = np.concatenate([top + n * .3, top - n * .3])
    f = np.array([[0, 1, 2], [5, 4, 3], [0, 3, 4], [0, 4, 1], [1, 4, 5], [1, 5, 2], [2, 5, 3], [2, 3, 0]])
    return rc.solid(kit, v, f, np.zeros(len(f), int), ["Glass"], v[f][..., :2] / 100)


# ---------------------------------------------------------------- whole floors, gravel

def floor(name, size, seed, ribs=0, stubs=(), step=1.6, triangles=42000, thick=25.0, wild=.10, corners=6):
    """A floor plate as large as a room, 25 cm thick, torn off all round, with what is left of the columns on it and, with `ribs`,
    the beams it was cast with below."""
    k = kit(name, seed)
    out = rc.slab_outline(size, seed, corners, wild)
    deep, h = (34.0 if ribs else 0.0), thick
    at = np.linspace(-size[1] / 2, size[1] / 2, ribs * 2 + 1)[1::2] if ribs else []
    high = h + max([c[3] for c in stubs], default=0)

    def cast(x, y, z):
        d = np.maximum(z - h, -z)
        for y0 in at:
            d = np.minimum(d, np.maximum(np.maximum(np.abs(y - y0) - 16 - (z < 0) * z * .06, -deep - z), z - h))
        for cx, cy, wide, _ in stubs:
            d = np.minimum(d, np.maximum(np.maximum(np.abs(x - cx), np.abs(y - cy)) - wide / 2, -z))
        return d

    def broken(x, y, z):
        d = rc.polygon(x + (z - h / 2) * .25, y - (z - h / 2) * .18, out)
        for n, (cx, cy, wide, tall) in enumerate(stubs):
            near = np.maximum(np.abs(x - cx), np.abs(y - cy)) < wide / 2 + 6
            d = np.where(near & (z > h - 2), z - h - tall + 20 + .4 * (x - cx) * (1 if n % 2 else -1) + .25 * (y - cy), d)
        return d

    p = rc.Piece((-size[0] / 2 - 10, -size[1] / 2 - 10, -deep), (size[0] / 2 + 10, size[1] / 2 + 10, high), step=step, seed=seed)
    p.solve(broken, cast, spall=4.0, rough=.7, facet=36, stone=0, bumps=.5)
    p.put(k, triangles, turn=lifted(deep))
    runs = raised(rc.net(out, h * .24, seed, spacing=20, long=(20, 90), chance=.55), deep) + raised(rc.net(out, h * .76, seed + 1, spacing=24, long=(12, 60), chance=.35), deep)
    r = np.random.default_rng(seed + 5)
    for y0 in at:  # the thick bars at the bottom of the beams
        for sign in (-1, 1):
            hits = out[np.abs(out[:, 1] - y0) < 60]
            end = hits[:, 0].max() if sign > 0 else hits[:, 0].min()
            for dy in (-9, 0, 9):
                runs.append(np.concatenate([[[end - sign * 40, y0 + dy, 6.0]], rc.bend((end - sign * 10, y0 + dy, 6.0), (sign, 0, 0), r.uniform(50, 130), r, .35, .45)]))
    rc.bars(k, runs, .8, sides=6, every=4)
    cage = []
    for cx, cy, wide, tall in stubs:
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                if (dx or dy) and r.random() < .85:
                    foot = np.array([cx + dx * (wide / 2 - 5), cy + dy * (wide / 2 - 5), deep + h + tall * .35])
                    cage.append(np.concatenate([[foot], rc.bend(foot + [0, 0, 20], (.18 * dx, .18 * dy, 1), tall * .4 + r.uniform(35, 80), r, .15, .5)]))
    if cage:
        rc.bars(k, cage, 1.2, sides=7, every=4)
    return k.finish("rubble", sharp=52)


def stone_soup(kit, places, sizes, seed, slot="Break", faces=.25):
    """Many small stones, each a hull of a few corners: points where they lie, and how large each is, in cm."""
    from scipy.spatial import ConvexHull
    r = np.random.default_rng(seed + 300)
    vs, fs, sl, start = [], [], [], 0
    for at, big in zip(places, sizes):
        q = r.normal(size=(12, 3))
        q = q / np.linalg.norm(q, axis=1, keepdims=True) * r.uniform(.72, 1.05, (12, 1)) * big * .5 * [1, r.uniform(.55, .95), r.uniform(.3, .75)]
        hull = ConvexHull(q)
        f = hull.simplices.copy()
        for i, e in enumerate(hull.equations):
            a, b, c = q[f[i]]
            if np.cross(b - a, c - a) @ e[:3] < 0:
                f[i] = f[i][::-1]
        used, f = np.unique(f, return_inverse=True)
        q, f = q[used], f.reshape(-1, 3)
        w, tip = r.uniform(0, 2 * np.pi), r.normal(0, .35)
        q = q @ np.array([[1, 0, 0], [0, np.cos(tip), -np.sin(tip)], [0, np.sin(tip), np.cos(tip)]]).T @ np.array([[np.cos(w), -np.sin(w), 0], [np.sin(w), np.cos(w), 0], [0, 0, 1]]).T
        q[:, 2] -= q[:, 2].min() + big * .12
        vs.append(q + at), fs.append(f + start)
        sl += [("Face" if r.random() < faces and n[2] > .8 else slot) for n in rc.normals(q, f)]
        start += len(q)
    rc.put(kit, np.concatenate(vs), np.concatenate(fs), np.array(sl, object), seed=seed)


def frame(name, seed, away, face_up=True, count=20000, **more):
    """A window frame of the tower, or what is left of one, lying on its back or on its face."""
    k = kit(name, seed)
    k.own("Precast", {r: cedar.PICTURES / f"precast_{r}.jpg" for r in ("color", "normal", "orm")}, tile=200)
    cedar.Broken(seed, away, **more).put(k, count, turn=cedar.lying(face_up), centred=True)
    OUT[name] = k.finish("rubble", sharp=45)


def core(name, seed, stones=1700):
    """The inside of every pile: a mound of gravel, radius 100 and 100 high, drawn to size by the game. Seen in the gaps only."""
    r, k = np.random.default_rng(seed), s.Kit(name, seed)
    k.own("Break", {c: PICTURES / f"break_{c}.jpg" for c in ("color", "normal", "orm")}, tile=30, tint=(.8, .78, .74))
    k.use("Face", "concrete_wall_007", tile=60, tint=(.74, .80, 1.0))
    tall = lambda far: np.where(far >= 1, 0, (np.sqrt(1.08) - np.sqrt(np.minimum(far, 1) ** 2 + .08)) / (np.sqrt(1.08) - np.sqrt(.08)))
    turn, far = np.linspace(0, 2 * np.pi, 133)[:-1], np.linspace(0, 1.03, 46)[1:]
    a, d = np.meshgrid(turn, far)
    p = np.stack([np.cos(a) * d * 100, np.sin(a) * d * 100, tall(d) * 100], -1)
    p[..., 2] += 3.6 * rc.noise(p, 21, seed, 5, .62) * np.clip((1.03 - d) * 8, 0, 1) - 2.5 * np.clip(d - .97, 0, 1) * 20
    n, rows, around = 1, len(far), len(turn)
    v = np.concatenate([[[0, 0, 100.0]], p.reshape(-1, 3)])
    i = 1 + np.arange(rows * around).reshape(rows, around)
    f = [np.stack([np.zeros(around, int), i[0], np.roll(i[0], -1)], -1)]
    for q in range(rows - 1):
        b, c = i[q], np.roll(i[q], -1)
        f += [np.stack([b, b + around, c + around], -1), np.stack([b, c + around, c], -1)]
    f = np.concatenate(f)
    rc.put(k, v, f, np.full(len(f), "Break", object), seed=seed)
    w, d = r.uniform(0, 2 * np.pi, stones), np.sqrt(r.random(stones)) * 1.02
    at = np.stack([np.cos(w) * d * 100, np.sin(w) * d * 100, tall(d) * 100 - .8], -1)
    stone_soup(k, at, np.clip(r.lognormal(1.25, .6, stones), 1.4, 15), seed)
    return k.finish("rubble", sharp=45)


def crumbs(name, reach, seed, count=520):
    """Crumbs on flat ground, thick in the middle and single ones towards the edge."""
    r, k = np.random.default_rng(seed), kit(name, seed)
    w = r.uniform(0, 2 * np.pi, count)
    d = reach * np.abs(r.normal(0, .42, count)) * (1 + .3 * np.sin(w * 3 + seed))
    big = np.clip(r.lognormal(.95, .75, count) * (1.15 - .5 * np.clip(d / reach, 0, 1)), .8, 16)
    stone_soup(k, np.stack([np.cos(w) * d, np.sin(w) * d, np.zeros(count)], -1), big, seed)
    return k.finish("rubble", sharp=45)


def bundle(name, seed, count=17, long=240):
    """Bars that were torn out of a beam in one bundle, with hoops and clods of concrete on them."""
    r, k = np.random.default_rng(seed), kit(name, seed)
    runs, at, big = [], [], []
    for _ in range(count):
        y, z = r.normal(0, 13), abs(r.normal(6, 7)) + 1.5
        run = rc.bend((-long / 2 + r.uniform(-20, 40), y, z), (1, r.normal(0, .10), r.normal(.02, .05)), long * r.uniform(.7, 1.1), r, r.uniform(-.06, .06), .55, 11)
        run[:, 2] = np.maximum(run[:, 2], 1.2)
        runs.append(run)
        for _ in range(r.integers(0, 3)):
            at.append(run[r.integers(1, 9)] - [0, 0, 5]), big.append(r.uniform(7, 19))
    rc.bars(k, runs, [r.choice([.8, 1.1, 1.1]) for _ in runs], sides=7, every=4)
    stone_soup(k, at, big, seed, faces=0)
    return k.finish("rubble", sharp=45)


PIECES = {
    "RubbleSlabHuge": lambda n: slab(n, (640, 350), 22, 21, step=1.25, triangles=26000, corners=6, wild=.12, long=(20, 95)),
    "RubbleSlabTiles": lambda n: slab(n, (330, 230), 19, 12, step=.95, triangles=24000, tiles=30),
    "RubbleSlabStub": lambda n: slab(n, (340, 250), 20, 33, step=1.0, triangles=28000, stub=(40, 10, 42, 74)),
    "RubbleSlabLong": lambda n: slab(n, (300, 130), 18, 14, step=.8, triangles=22000),
    "RubbleSlab": lambda n: slab(n, (190, 130), 17, 5, step=.7, triangles=20000),
    "RubbleSlabSmall": lambda n: slab(n, (110, 80), 14, 8, step=.55, triangles=12000, long=(10, 40), chance=.45),
    "RubbleSlabDeck": lambda n: deck(n, (300, 210), 41),
    "RubbleRoadA": lambda n: road(n, (290, 210), 131, step=1.05),
    "RubbleRoadB": lambda n: road(n, (190, 150), 133, triangles=16000),
    "RubbleRoadC": lambda n: road(n, (120, 95), 137, step=.8, triangles=12000),
    "RubbleSlabFold": lambda n: fold(n, (230, 170), 17, 51),
    "RubbleBeam": lambda n: beam(n, 420, 40, 58, 4, across=4),
    "RubbleBeamShort": lambda n: beam(n, 210, 32, 46, 9, across=3, step=.75, triangles=18000, bar=1.0, ends=((.8, 7), (.5, 4))),
    "RubbleColumn": lambda n: beam(n, 290, 46, 46, 17, across=3, step=.8, triangles=20000, bar=1.25, hoops=3, ends=((.5, 5), (-.9, 7)), reach=(30, 85)),
    "RubbleStairs": lambda n: stairs(n, 8, 118, 6),
    "RubbleLumpA": lambda n: lump(n, (120, 92, 56), 3, corners=6, triangles=13000, bars=3),
    "RubbleLumpB": lambda n: lump(n, (84, 66, 50), 8, corners=5, triangles=10000, bars=2, paint={"picture": "white_stucco_02", "tile": 150, "tint": (.62, .60, .55)}),
    "RubbleLumpC": lambda n: lump(n, (70, 48, 32), 15, corners=5, bars=1),
    "RubbleLumpD": lambda n: lump(n, (56, 50, 38), 26, corners=6, cast=1, triangles=9000, bars=0),
    "RubbleLumpE": lambda n: lump(n, (44, 30, 23), 31, corners=5, triangles=7000, bars=0),
    "RubbleLumpF": lambda n: lump(n, (30, 26, 17), 44, corners=5, cast=1, triangles=6000, bars=0),
    "RubbleLumpG": lambda n: lump(n, (104, 70, 24), 57, corners=6, cast=1, triangles=11000, bars=3, tilt=.2, thick=True),
    "RubbleLumpH": lambda n: lump(n, (62, 54, 20), 63, corners=5, cast=1, triangles=8000, bars=1, tilt=.22, thick=True),
    "RubbleFloorA": lambda n: floor(n, (780, 520), 71, stubs=((-130, 40, 50, 120),), step=1.9, triangles=34000),
    "RubbleFloorB": lambda n: floor(n, (560, 400), 74, ribs=2, step=1.6, triangles=34000),
    "RubbleFloorC": lambda n: floor(n, (430, 370), 79, step=1.35, triangles=26000, corners=8, wild=.2),
    "RubbleSteelA": lambda n: steel(n, 640, 56, 24, 81),
    "RubbleSteelB": lambda n: steel(n, 380, 40, 20, 86, kink=.35, turn=-34, dip=-8, twist=-22),
    "RubbleCurtain": lambda n: curtain(n, 3, 3, 91),
    "RubbleCurtainSmall": lambda n: curtain(n, 2, 1, 97, bent=(45, 22)),
    "RubbleBars": lambda n: bundle(n, 93),
    "RubbleDuct": lambda n: office.duct(n, 141, sheet, member),
    "RubbleTray": lambda n: office.tray(n, 143, member),
    "RubbleCeiling": lambda n: office.ceiling(n, 147, sheet, member),
    "RubblePapers": lambda n: office.papers(n, 149, sheet),
    "RubbleFrameWhole": lambda n: frame(n, 161, [cedar.both(cedar.plane((40, 15, 300), (-.6, .1, .75)), cedar.plane((9, 0, 0), (-1, 0, .1))), cedar.plane((184, 15, -6), (.75, .1, -.7))]),
    "RubbleFrameHead": lambda n: frame(n, 163, [cedar.both(cedar.plane((100, 15, 205), (.35, .1, -1)), cedar.plane((100, 0, 0), (-1, 0, 0))), cedar.both(cedar.plane((100, 15, 150), (-.3, 0, -1)), cedar.plane((100, 0, 0), (1, 0, 0)))], face_up=False, lo=(0, 0, 110), count=16000),
    "RubbleFrameFoot": lambda n: frame(n, 167, [cedar.both(cedar.plane((10, 15, 128), (.2, -.2, 1)), cedar.plane((100, 0, 0), (-1, 0, 0))), cedar.both(cedar.plane((190, 15, 86), (-.2, .3, 1)), cedar.plane((100, 0, 0), (1, 0, 0)))], hi=(200, 30, 170), count=16000),
    "RubbleFrameLeg": lambda n: frame(n, 171, [cedar.both(cedar.plane((74, 15, 20), (1, .2, .35)), cedar.plane((0, 0, 200), (0, 0, -1))), cedar.both(cedar.plane((52, 15, 320), (1, 0, .3)), cedar.plane((0, 0, 200), (0, 0, 1)))], face_up=False, hi=(130, 30, 335), count=15000),
    "RubbleCore": lambda n: core(n, 99),
    "RubbleCrumbsA": lambda n: crumbs(n, 130, 101),
    "RubbleCrumbsB": lambda n: crumbs(n, 75, 103, 260),
    # These fill boxes, see FillBox in RubblePiles.h.
    "RubbleFillThin": lambda n: cover(n, (200, 150, 19), 111),
    "RubbleFillFlat": lambda n: cover(n, (200, 150, 32), 112),
    "RubbleFillThick": lambda n: cover(n, (200, 150, 54), 113),
    "RubbleFillLump": lambda n: cover(n, (170, 125, 74), 114),
    "RubbleFillSmall": lambda n: cover(n, (80, 60, 11), 115, 9000),
    "RubbleFillBlock": lambda n: cover(n, (80, 60, 22), 116, 9000),
    "RubbleFillBeam": lambda n: cover(n, (200, 74, 60), 120),
    "RubbleFillLow": lambda n: cover(n, (200, 25, 29), 117, top=True),
    "RubbleFillWall": lambda n: cover(n, (200, 25, 55), 118, top=True, triangles=17000),
    "RubbleFillHigh": lambda n: cover(n, (130, 28, 110), 119, top=True, triangles=18000),
}

if __name__ == "__main__":
    for name in sys.argv[1:] or PIECES:
        PIECES[name](name)
