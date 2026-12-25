"""Builds the pieces of a building that broke: slabs, beams, a column, stairs and lumps of reinforced concrete.

    PEAK_CACHE=... python Tools/assets/street/build_rubble.py [names]       all of them without names

The shapes come from rubble_concrete.py (distance fields, so the breaks have real stones and chips), the pictures of the breaks and the
bars from rubble_pictures.py. The whole heaps from photo scans are in rubble_scans.py. Every piece lies flat with its middle over the
origin and its lowest concrete at z = 0; bars may reach lower.
"""
import pathlib
import sys

import numpy as np

sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent)]
import street_lib as s  # noqa: E402
import rubble_concrete as rc  # noqa: E402

PICTURES = s.BUILT / "Street" / "RubblePictures"
OUT = {}


def kit(name, seed=1):
    k = s.Kit(name, seed)
    k.use("Face", "concrete_wall_007", tile=216, tint=(.83, .86, .90))
    k.own("Break", {r: PICTURES / f"break_{r}.jpg" for r in ("color", "normal", "orm")}, tile=140)
    k.own("Bar", {r: PICTURES / f"bar_{r}.jpg" for r in ("color", "normal", "orm")}, tile=20)
    return k


def lifted(z):
    m = np.eye(4)
    m[2, 3] = z
    return m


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
    p.solve(broken, cast, spall=spall, rough=1.0 + .15 * (thick > 18))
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


def deck(name, size, seed):
    """Floor of an office tower: thin concrete poured on corrugated steel, whose sheet comes off at the edges."""
    k, h = kit(name, seed), 5.5
    k.use("Deck", "corrugated_iron_02", tile=150, tint=(.75, .77, .8), metallic=1)
    out = rc.slab_outline(size, seed, 6, .12)
    wave = lambda x: np.clip(np.abs((x / 30) % 1 - .5) * 5.2 - .8, 0, 1) * 6.0
    p = rc.Piece((-size[0] / 2 - 9, -size[1] / 2 - 9, -h - 6), (size[0] / 2 + 9, size[1] / 2 + 9, h), step=.85, seed=seed)
    p.solve(lambda x, y, z: rc.polygon(x + z * .3, y - z * .2, out), lambda x, y, z: np.maximum(z - h, (-h - 6 + wave(x) - z) * .8), spall=2.4)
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
        p.solve(lambda x, y, z, o=o: rc.polygon(x + z * .25, y - z * .1, o), lambda x, y, z: np.abs(z) - h)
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

    p.solve(broken, lambda x, y, z: np.maximum(np.abs(y) - w, np.abs(z) - h), spall=2.6)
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
    p.solve(lambda x, y, z: np.maximum(np.abs(x - middle + z * .3) - L + 5 * np.sin(y * .09), np.abs(y) - w - 2 + 6 * np.sin(x * .05 + 2) * (y > 0)), lambda x, y, z: np.maximum(rc.polygon(x, z, ring), np.abs(y) - w), spall=2.4)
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

def lump(name, size, seed, flats=9, cast=2, triangles=10000, bars=2, paint=None, slope=.34):
    """A block with a few large flat breaks and sharp edges; one or two of its sides were the face of a floor or a wall."""
    r, k, half = np.random.default_rng(seed), kit(name, seed), np.array(size, float) / 2
    if paint:
        k.use("Wall", **paint)
    angle = np.sort(r.uniform(0, 2 * np.pi / flats, flats) * .8 + np.arange(flats) * 2 * np.pi / flats)
    n = np.stack([np.cos(angle), np.sin(angle), r.normal(0, slope, flats)], -1)
    n = np.concatenate([n, [[r.normal(0, .5), r.normal(0, .5), 1], [r.normal(0, .6), r.normal(0, .6), 1]]])  # the top is mostly broken too
    n /= np.linalg.norm(n, axis=1, keepdims=True)
    d = np.linalg.norm(n * half, axis=1) * np.append(r.choice([.72, .84, .94, 1.0], flats), [.78, 1.02])
    tilt = r.normal(0, .06, 2)
    foot = lambda x, y, z: -z - half[2] * .86 + x * tilt[0] + y * tilt[1]
    wall = lambda x, y, z: x * np.cos(1.1) + y * np.sin(1.1) - half[:2].min() * .74
    p = rc.Piece(-half * 1.04, half * 1.04, step=max(size) / 125, seed=seed)
    p.solve(lambda x, y, z: np.maximum.reduce([x * a + y * b + z * c - e for (a, b, c), e in zip(n, d)]), (lambda x, y, z: np.maximum(foot(x, y, z), wall(x, y, z))) if cast > 1 else foot,
            rough=.55, spall=1.5, facet=max(size) * .36, coarse=4.0, bumps=.16, stone=.5)
    split = (lambda mid, way, flat: np.where(flat & (np.abs(way[:, 2]) < .5), "Wall", "")) if paint else None
    p.put(k, triangles, turn=lifted(-p.v[:, 2].min()), split=split)
    runs = []
    for _ in range(bars):
        way = np.append(r.normal(size=2), r.normal(0, .15))
        way /= np.linalg.norm(way)
        runs.append(rc.bend(way * half * [.5, .5, .2], way, float(half[:2].max() * r.uniform(1.0, 1.7)), r, .3) + [0, 0, half[2] * .8])
    if runs:
        rc.bars(k, runs, .65)
    return k.finish("rubble", sharp=46)


PIECES = {
    "RubbleSlabHuge": lambda n: slab(n, (640, 350), 22, 21, step=1.25, triangles=34000, corners=6, wild=.12, long=(20, 95)),
    "RubbleSlabTiles": lambda n: slab(n, (330, 230), 19, 12, step=.95, triangles=30000, tiles=30),
    "RubbleSlabStub": lambda n: slab(n, (340, 250), 20, 33, step=1.0, triangles=28000, stub=(40, 10, 42, 74)),
    "RubbleSlabLong": lambda n: slab(n, (300, 130), 18, 14, step=.8, triangles=22000),
    "RubbleSlab": lambda n: slab(n, (190, 130), 17, 5, step=.7, triangles=20000),
    "RubbleSlabSmall": lambda n: slab(n, (110, 80), 14, 8, step=.55, triangles=12000, long=(10, 40), chance=.45),
    "RubbleSlabDeck": lambda n: deck(n, (300, 210), 41),
    "RubbleSlabFold": lambda n: fold(n, (230, 170), 17, 51),
    "RubbleBeam": lambda n: beam(n, 420, 40, 58, 4, across=4),
    "RubbleBeamShort": lambda n: beam(n, 210, 32, 46, 9, across=3, step=.75, triangles=18000, bar=1.0, ends=((.8, 7), (.5, 4))),
    "RubbleColumn": lambda n: beam(n, 290, 46, 46, 17, across=3, step=.8, triangles=20000, bar=1.25, hoops=3, ends=((.5, 5), (-.9, 7)), reach=(30, 85)),
    "RubbleStairs": lambda n: stairs(n, 8, 118, 6),
    "RubbleLumpA": lambda n: lump(n, (120, 92, 62), 3, triangles=13000, bars=3),
    "RubbleLumpB": lambda n: lump(n, (84, 66, 52), 8, triangles=10000, bars=2, paint={"picture": "white_stucco_02", "tile": 150, "tint": (.62, .60, .55)}),
    "RubbleLumpC": lambda n: lump(n, (70, 48, 34), 15, flats=7, bars=1),
    "RubbleLumpD": lambda n: lump(n, (56, 50, 40), 26, flats=8, cast=1, triangles=9000, bars=0),
    "RubbleLumpE": lambda n: lump(n, (44, 30, 24), 31, flats=7, triangles=7000, bars=0),
    "RubbleLumpF": lambda n: lump(n, (30, 26, 18), 44, flats=6, cast=1, triangles=6000, bars=0),
}

if __name__ == "__main__":
    for name in sys.argv[1:] or PIECES:
        PIECES[name](name)
