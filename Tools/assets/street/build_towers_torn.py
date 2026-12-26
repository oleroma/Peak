"""Builds what is left of a storey whose outer wall is gone: torn edges of the floor slab, and what hangs and stands there.

    python Tools/assets/street/build_towers_torn.py [names]

Axes: x along the edge, y out of the building, z up. The origin of an edge piece lies in the middle of its length on top of
the 25 cm slab, on the plane where the clean box ends. Pieces that hang have their origin where they hang.
"""
import math
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import street_lib as s  # first: it brings Blender
import numpy as np

import rubble_concrete as rc

PACKAGE = "towers_torn"
MODELS = {}
f32 = np.float32


def model(f):
    MODELS[f.__name__] = f
    return f


def concrete(kit, bar=True):
    """The slots of a broken floor. Cast faces are the grey of the game's slabs, breaks a little lighter."""
    p = s.BUILT / "Street" / "RubblePictures"
    kit.use("Face", "concrete_wall_007", tile=216, tint=(.74, .80, 1.0))
    kit.own("Break", {r: p / f"break_{r}.jpg" for r in ("color", "normal", "orm")}, tile=140)
    if bar:
        kit.own("Bar", {r: p / f"bar_{r}.jpg" for r in ("color", "normal", "orm")}, tile=20)
    return kit


def tin(kit, slot="Tin", tint=(1, 1, 1)):
    """Zinc-coated sheet under dust, from towers_torn_pictures.py."""
    p = s.BUILT / "Street" / "TornPictures"
    return kit.own(slot, {r: p / f"tin_{r}.jpg" for r in ("color", "normal", "orm")}, tile=60, tint=tint)


def wander(x, seed, size, octaves=3):
    """A crooked line along x, about -1 to 1."""
    x = np.asarray(x, float)
    p = np.stack([x, np.full_like(x, seed * 3.7), np.full_like(x, 1.3)], -1)
    return rc.noise(p, size, seed + 400, octaves, .55)


class Line:
    """How far the floor still reaches out at x. The same at both ends of every piece, or neighbours would not meet."""
    END = 42.0

    def __init__(self, long, seed, lo=22.0, hi=86.0, steps=1.0):
        r = np.random.default_rng(seed)
        self.long, self.seed = long, seed
        # Straight runs with corners between them: that is how a slab cracks, along its bars and between them.
        n = max(int(round(long / 62.0 * steps)), 2)
        x = np.linspace(-long / 2, long / 2, n + 1)
        x[1:-1] += r.uniform(-.34, .34, n - 1) * long / n
        y = r.uniform(lo, hi, n + 1)
        for i in range(1, n):  # one far out, the next far in
            if abs(y[i] - y[i - 1]) < 14:
                y[i] = np.clip(y[i] + r.choice([-1, 1]) * 24, lo, hi)
        y[0] = y[-1] = self.END
        self.x, self.y = np.concatenate([[x[0] - 40], x, [x[-1] + 40]]), np.concatenate([[self.END], y, [self.END]])

    def __call__(self, x):
        x = np.asarray(x, float)
        fade = np.clip((self.long / 2 - np.abs(x)) / 26, 0, 1)
        return np.interp(x, self.x, self.y) + (5.5 * wander(x, self.seed, 23) + 2.0 * wander(x, self.seed + 9, 6, 2)) * fade


def patch(kit, long, seed, out, height, slot, up=True, deep=(5, 30), size=1.5, turn=None):
    """A thin crust of screed and dust that runs in over the clean floor and dives under it in a ragged line (or, below, soot
    and torn paint under the ceiling). It is open below, where the box is."""
    x = np.linspace(-long / 2 - 6, long / 2 + 6, int(long / size) + 9)
    y = np.linspace(-deep[1] - 9, out, int((deep[1] + 9 + out) / size) + 1)
    gx, gy = np.meshgrid(x, y)
    p = np.stack([gx, gy, np.full_like(gx, 7.7 * seed)], -1)
    back = deep[0] + (deep[1] - deep[0]) * (.5 + .5 * np.clip(rc.noise(p * [1, 0, 1], 58, seed + 31, 4, .6) * 1.7, -1, 1))
    h = np.minimum(1.0, (gy + back) / 9 + .55 * rc.noise(p, 9, seed + 33, 3, .6))
    z = np.where(gy > -1, 1.0, h) * height + .07 * rc.noise(p, 4, seed + 35, 2) * (gy < -1)
    z = np.where(gy > 1, height - .12, z)
    v = np.stack([gx, gy, np.maximum(z, -.8) if up else -25 - np.maximum(z, -.8)], -1).reshape(-1, 3)
    k = np.arange(len(v)).reshape(gx.shape)
    q = [k[:-1, :-1].ravel(), k[:-1, 1:].ravel(), k[1:, 1:].ravel(), k[1:, :-1].ravel()]
    f = np.concatenate([np.stack([q[0], q[1], q[2]], -1), np.stack([q[0], q[2], q[3]], -1)])
    seen = np.maximum.reduce([z.ravel()[f[:, i]] for i in range(3)]) > -.12
    f = f[seen] if up else f[seen][:, ::-1]
    used, f = np.unique(f, return_inverse=True)
    v, f = v[used], f.reshape(-1, 3)
    import fast_simplification
    v, f = fast_simplification.simplify(v.astype(f32), f.astype(np.int32), target_count=max(int(len(f) * .3), 200))
    v = v.astype(float)
    v = turn(v) if turn else v
    uv = v[:, :2] / kit.slots[slot]["tile"] + np.random.default_rng(seed).random(2)
    return rc.solid(kit, v, f, np.zeros(len(f), int), [slot], uv[f])


def crumbs(kit, places, sizes, seed, faces=.25):
    """Loose bits of concrete lying at the given points, (n, 3), each about as large as its size in cm."""
    from scipy.spatial import ConvexHull
    r = np.random.default_rng(seed + 300)
    vs, fs, sl, start = [], [], [], 0
    for at, big in zip(places, sizes):
        q = r.normal(size=(13, 3))
        q = q / np.linalg.norm(q, axis=1, keepdims=True) * r.uniform(.72, 1.05, (13, 1)) * big * .5 * [1, r.uniform(.6, .95), r.uniform(.4, .75)]
        hull = ConvexHull(q)
        f = hull.simplices.copy()
        for i, e in enumerate(hull.equations):
            a, b, c = q[f[i]]
            if np.cross(b - a, c - a) @ e[:3] < 0:
                f[i] = f[i][::-1]
        used, f = np.unique(f, return_inverse=True)
        q, f = q[used], f.reshape(-1, 3)
        w = r.uniform(0, 2 * np.pi)
        q = q @ np.array([[math.cos(w), -math.sin(w), 0], [math.sin(w), math.cos(w), 0], [0, 0, 1]]).T
        q[:, 2] -= q[:, 2].min() + big * .06
        vs.append(q + at), fs.append(f + start)
        sl += [("Face" if r.random() < faces and n[2] > .8 else "Break") for n in rc.normals(q, f)]
        start += len(q)
    if vs:
        rc.put(kit, np.concatenate(vs), np.concatenate(fs), np.array(sl, object), seed=seed)


def floor_edge(kit, long, seed, step=.8, count=26000, slope=.0, line=None, top=.75, bits=.10):
    """The broken end of the slab itself, a hand's width longer than its share on both sides, where it runs into the next
    piece, with crusts above and below that cover the clean edge of the box behind it."""
    line = line or Line(long, seed)
    over, r = 7.0, np.random.default_rng(seed + 60)
    lean = r.uniform(-7, 9) + slope
    p = rc.Piece((-long / 2 - over, -3, -26.6), (long / 2 + over, line.y.max() + 14, 1.6), step=step, seed=seed)
    xs = p.axes[0]
    reach = np.asarray(line(xs), f32)[:, None, None]
    tilt = np.asarray(lean + 6 * wander(xs, seed + 71, 48), f32)[:, None, None]
    ends = np.asarray(2.2 * wander(p.axes[1], seed + 81, 12), f32)[None, :, None]
    high, low, turn = top + .2 * r.uniform(-1, 1), -25.6 - .3 * r.random(), r.uniform(-.0010, .0010)

    def broken(x, y, z):
        # The break leans one way or stands out in the middle of its height, and that changes along the edge.
        out = y - reach + tilt * (z + 12.5) / 12.5
        return np.maximum(out, np.abs(x + ends * .6) - long / 2 - over + 2)

    p.solve(broken, lambda x, y, z: np.maximum(np.maximum(z - high - x * turn, low - z), -y - 2.2), rough=.95, spall=3.4, stone=.8, facet=12)
    p.put(kit, count)
    patch(kit, long, seed, 6, high, "Face")
    patch(kit, long, seed + 1, 6, -25 - low, "Face", up=False, deep=(3, 16))
    # Bits that broke off lie along the break, large ones near it.
    n = int(long * bits)
    x = r.uniform(-long / 2 + 3, long / 2 - 3, n)
    y = line(x) - 5 - r.exponential(16, n)
    big = np.clip(r.lognormal(1.0, .55, n), 1.4, 9)
    keep = y > -40
    crumbs(kit, np.stack([x, y, np.where(y > -8, high, .0)], -1)[keep], big[keep], seed)
    return line


def edge_bars(kit, line, long, seed, spacing=16.0, radius=.75, droop=(.15, .75), reach=(24, 95), loose=2, levels=(-20.5, -5.5)):
    """The mat of the slab comes out of the break: in bundles where the piece hung longest, straight and short elsewhere."""
    r = np.random.default_rng(seed + 5)
    runs, rad = [], []
    for level in levels:
        at = -long / 2 + r.uniform(5, 12)
        while at < long / 2 - 5:
            gone = r.random() < (.16 if level < -12 else .45)
            if not gone:
                here = float(line(np.array([at]))[0])
                pull = wander(np.array([at]), seed + 90, 70)[0]  # neighbours were bent by the same piece
                hang, far = np.interp(pull, [-.8, .8], droop), np.interp(-pull + r.normal(0, .35), [-1.2, 1.2], reach)
                start = np.array([at, here - 16, level + r.uniform(-1, 1)])
                way = np.array([pull * .5 + r.normal(0, .10), 1, r.normal(.0, .07)])
                b = rc.bend(start + [0, 14, 0], way, far, r, hang, .35, 9)
                runs.append(np.concatenate([[start], b]))
                rad.append(radius * r.choice([1, 1, 1.25]))
            at += spacing * r.uniform(.72, 1.3)
    # Bars that lay along the edge were pulled out sideways and hang in long bows.
    for _ in range(loose):
        a = r.uniform(-long * .42, long * .05)
        b = a + r.uniform(.35, .8) * min(long * .5, 170)
        y0, y1, z = float(line(np.array([a]))[0]), float(line(np.array([b]))[0]), r.choice(levels)
        out, sag = r.uniform(4, 20), r.uniform(4, 34)
        t = np.linspace(0, 1, 8)
        run = np.stack([a + (b - a) * t, y0 + (y1 - y0) * t + out * np.sin(t * np.pi) + r.normal(0, 1.5, 8) - 8 * (1 - np.sin(t * np.pi)), z - sag * np.sin(t * np.pi) ** 1.4], -1)
        if r.random() < .5:  # one end came free
            run = np.concatenate([run[:5], rc.bend(run[4], run[4] - run[3] + [0, .4, -.6], r.uniform(25, 60), r, .5, .5, 6)[1:]])
        runs.append(run)
        rad.append(radius)
    rc.bars(kit, runs, rad, sides=7, every=3.4, seed=seed)


def sheet(kit, points, thick, slot, tile=None, node="", uv=None, shift=True):
    """A skin with thickness through rows of points (rows, columns, 3): cloth, tin, paper, carpet."""
    a = np.asarray(points, float)
    rows, cols = a.shape[:2]
    du, dv = np.gradient(a, axis=1), np.gradient(a, axis=0)
    n = np.cross(du, dv)
    n /= np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-9)
    v = np.concatenate([(a + n * thick / 2).reshape(-1, 3), (a - n * thick / 2).reshape(-1, 3)])
    k = np.arange(rows * cols).reshape(rows, cols)
    p, q, t, w = k[:-1, :-1].ravel(), k[:-1, 1:].ravel(), k[1:, 1:].ravel(), k[1:, :-1].ravel()
    m = rows * cols
    top = np.concatenate([np.stack([p, q, t], -1), np.stack([p, t, w], -1)])
    rim = np.concatenate([k[0, :], k[1:, -1], k[-1, -2::-1], k[-2:0:-1, 0]])
    nxt = np.roll(rim, -1)
    f = np.concatenate([top, top[:, ::-1] + m, np.stack([rim, rim + m, nxt + m], -1), np.stack([rim, nxt + m, nxt], -1)])
    tile = tile or kit.slots.get(slot, {}).get("tile") or 100  # glass has no pictures
    if uv is None:
        far_u = np.concatenate([np.zeros((rows, 1)), np.cumsum(np.linalg.norm(np.diff(a, axis=1), axis=-1), 1)], 1)
        far_v = np.concatenate([np.zeros((1, cols)), np.cumsum(np.linalg.norm(np.diff(a, axis=0), axis=-1), 0)], 0)
        uv = np.stack([far_u, -far_v], -1) / tile
    uv = np.concatenate([uv.reshape(-1, 2)] * 2)
    r = np.random.default_rng(int(abs(a.sum() * 100)) % 9999)
    return rc.solid(kit, v, f, np.zeros(len(f), int), [slot], (uv + r.random(2) * shift)[f], node)


def deck(kit, seed, x0, x1, start, reach, drop):
    """The steel sheets the floor was poured on, 60 cm wide with deep ribs that run out of the building. Each was peeled off
    on its own: it kinks where it gave way, its ribs are flat in the kink and stiff again behind it, and its end is ripped."""
    r = np.random.default_rng(seed + 8)
    us = np.arange(0, 60.1, 2.0)
    ribs = -5.2 * np.interp(us % 20, [0, 5.8, 8.2, 15.8, 18, 20], [0, 0, 1, 1, 0, 0])
    for k in range(int(round((x1 - x0) / 60))):
        long, fall = reach * r.uniform(.5, .82), drop * r.uniform(.5, 1.2)
        kinks = sorted(r.uniform(.3, .85, 2))
        share, t = r.uniform(.45, .8), np.unique(np.concatenate([np.linspace(0, 1, 9)] + [np.linspace(c - .07, c + .07, 5) for c in kinks]))
        # Ripped, not cut: blunt steps where it tore from rib to rib, small teeth on them, and one corner folded back.
        knots = np.sort(r.uniform(4, 56, 4))
        step = np.interp(us, np.ravel([[q - 1.2, q + 1.2] for q in knots]), np.repeat(r.uniform(0, .20, 5), 2)[1:-1])
        gone = step + .035 * (.5 + .5 * wander(us, seed + k + 4, 5))
        corner, side = np.clip((us - 34) / 26, 0, 1), r.choice([-1, 1])
        corner = corner if side > 0 else corner[::-1]
        y, z = np.full(len(us), float(start)), np.zeros(len(us))
        rows, was = [], 0.0
        for at in t:
            turn = [np.clip((at + .05 * wander(us, seed + k, 30) - c + .05) / .10, 0, 1) for c in kinks]
            a = fall * (share * turn[0] + (1 - share) * turn[1]) + .10 * fall * at + 1.5 * corner * np.clip((at - .62) / .38, 0, 1)
            flat = 1 - .6 * np.max([np.clip(1 - np.abs(at - c) / .09, 0, 1) for c in kinks])
            ds = (at - was) * long * (1 - gone)
            y, z, was = y + ds * np.cos(a), z - ds * np.sin(a), at
            sag = (1.6 * wander(us + 9 * k, seed + 14, 30) + 1.1 * wander(us + 31 * at, seed + 15, 11)) * at
            rows.append(np.stack([x0 + k * 60 + us - .3, y + ribs * flat * np.sin(a), z + ribs * flat * np.cos(a) + sag - 25.9 - .3 * (k % 2)], -1))
        sheet(kit, np.array(rows), .28, "Deck")


@model
def TornEdge100A():
    k = concrete(s.Kit("TornEdge100A", 1))
    line = floor_edge(k, 100, 21, count=9000)
    edge_bars(k, line, 100, 21, loose=1)
    return k


@model
def TornEdge200A():
    k = concrete(s.Kit("TornEdge200A", 2))
    line = floor_edge(k, 200, 32, count=17000)
    edge_bars(k, line, 200, 32)
    return k


@model
def TornEdge200B():
    k = concrete(s.Kit("TornEdge200B", 3))
    tin(k, "Deck")
    line = floor_edge(k, 200, 43, count=16000, line=Line(200, 43, 22, 60))
    edge_bars(k, line, 200, 43, levels=(-9.0,), spacing=19, loose=2, droop=(.2, .9))
    deck(k, 43, -96, 84, -6, 122, 1.3)
    return k


def carpet(kit, line, long, seed, deep=74):
    """Carpet tiles of 50 cm on the floor: whole ones, some gone, some folded over the break or curled up."""
    r = np.random.default_rng(seed + 20)
    for i in range(int(long / 50)):
        for j in range(2):
            x0, y1 = -long / 2 + i * 50 + .2, 24.0 - j * 50
            edge = float(np.min(line(np.linspace(x0, x0 + 49.6, 9))))
            if r.random() < (.12 if j == 0 else .38):
                continue
            u, v = np.meshgrid(np.linspace(0, 49.6, 15), np.linspace(0, 49.6, 15))
            x, y = x0 + u, y1 - 49.6 + v
            z = np.full_like(x, 1.35 + .1 * r.random()) + .12 * rc.noise(np.stack([x, y, x * 0 + 4], -1), 9, seed)
            over = y - (edge - 5)
            lift = r.random()
            if j == 0 and over.max() > 0:  # past the break it hangs down
                bend = np.clip(over, 0, None)
                y, z = y - bend + 9 * np.sin(np.clip(bend / 9, 0, 1.45)), z - np.clip(bend - 5, 0, None) * .96 - 1.2 * np.clip(bend / 5, 0, 1) ** 2
            elif lift < .5:  # a corner came loose and curls
                cx, cy = (r.integers(2), r.integers(2)) if j else (r.integers(2), 1)
                d = np.clip(1 - (np.abs(u - cx * 49.6) + np.abs(v - cy * 49.6)) / r.uniform(28, 55), 0, 1)
                z, x = z + d ** 1.6 * r.uniform(7, 17), x + (1 - 2 * cx) * d ** 2 * 6
            sheet(kit, np.stack([x, y, z], -1), .7, "Carpet")


@model
def TornEdge200C():
    k = concrete(s.Kit("TornEdge200C", 4))
    k.use("Carpet", "dirty_carpet", tile=60, tint=(1.5, 1.8, 2.3))
    line = floor_edge(k, 200, 54, count=16000)
    edge_bars(k, line, 200, 54)
    carpet(k, line, 200, 54)
    return k


@model
def TornEdge400A():
    k = concrete(s.Kit("TornEdge400A", 5))
    line = floor_edge(k, 400, 65, step=.95, count=30000)
    edge_bars(k, line, 400, 65, loose=4)
    return k


@model
def TornEdge400B():
    k = concrete(s.Kit("TornEdge400B", 6))
    tin(k, "Deck")
    line = floor_edge(k, 400, 76, step=.95, count=28000, line=Line(400, 76, 22, 64))
    edge_bars(k, line, 400, 76, levels=(-9.0,), spacing=19, loose=3, droop=(.2, .9))
    deck(k, 76, -192, -12, -6, 128, 1.35)
    deck(k, 78, -8, 112, -6, 92, .6)
    deck(k, 79, 126, 186, -6, 118, 1.1)
    return k


@model
def TornEdge400C():
    k = concrete(s.Kit("TornEdge400C", 7))
    k.use("Carpet", "dirty_carpet", tile=60, tint=(1.5, 1.8, 2.3))
    line = floor_edge(k, 400, 87, step=.95, count=28000)
    edge_bars(k, line, 400, 87, loose=3)
    carpet(k, line, 400, 87)
    return k


def main(models=MODELS):
    for name in sys.argv[1:] or list(models):
        kit = models[name]()
        kit.finish(PACKAGE, sharp=58, credit=getattr(kit, "credit", None))


if __name__ == "__main__":
    main()
