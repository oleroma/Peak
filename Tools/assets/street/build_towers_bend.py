"""Builds the cracks of floors that bent before they broke, for the angled storeys of the fallen tower.

    python Tools/assets/street/build_towers_bend.py [names]

Reinforced concrete doesn't part cleanly: a slab sags, opens in crooked cracks, sheds what covered its bars, and hangs on by them.
    BendCrack  fills a gap of 16 cm between two plates: a broken lip on either side, a crack that wanders between them, bars across it
    BendCrush  lies on a joint that was pressed together: the skin burst upwards
    BendTie    the bars that still tie two sides 60 cm apart, stretched, bent and some of them snapped
    WallCrack  covers the seam between two pieces of a wall on both faces, x upwards
    WallBreak  the broken end of a wall 11 cm thick, z towards one of its faces and that face at z 0

Axes: x along the crack, y across it, z up. The origin lies in the middle on top of the 25 cm slab. Core/TornBend.h lays them and
stretches them to the gap. WallBreak has its origin where the clean box of the wall ends, y out of it.
"""
import math
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import build_towers_torn as t
import street_lib as s
import numpy as np

import rubble_concrete as rc

PACKAGE = "towers_bend"
GAP, TIE, WALL = 16.0, 60.0, 11.0
MODELS = {}


def model(f):
    def build():
        kit = f()
        kit.credit = {"title": f.__name__, "author": "Peak", "licence": "none granted", "source": "Tools/assets/street/build_towers_bend.py",
                      "changes": "Own work, with the CC0 texture concrete_wall_007 from polyhaven.com."}
        return kit
    MODELS[f.__name__] = build
    return f


def crooked(long, seed, far, steps=1.0):
    """The middle of a crack: short straight runs with kinks, 0 at both ends so that the next piece goes on there."""
    r = np.random.default_rng(seed)
    n = max(int(long / 17 * steps), 3)
    x = np.linspace(-long / 2, long / 2, n + 1)
    x[1:-1] += r.uniform(-.3, .3, n - 1) * long / n
    y = r.uniform(.35, 1, n + 1) * far * np.where(np.arange(n + 1) % 2, 1, -1) * r.choice([1, 1, -.3], n + 1)
    y[0] = y[-1] = 0
    return lambda q: np.interp(q, x, y) + .8 * t.wander(q, seed + 3, 7, 3)


def deep(kit, long, seed, middle, opening, z, over=2.0, down=False):
    """The dark at the bottom of a crack, where the clean surface under it would show."""
    x = np.linspace(-long / 2 - 3, long / 2 + 3, int(long / 1.5))
    mid, half = middle(x), opening(x) + over
    v = np.concatenate([np.stack([x, mid - half, np.full_like(x, z)], -1), np.stack([x, mid + half, np.full_like(x, z)], -1)])
    n, k = len(x), np.arange(len(x) - 1)
    f = np.concatenate([np.stack([k, k + 1, k + n + 1], -1), np.stack([k, k + n + 1, k + n], -1)])
    kit.plain("Deep", "#0f0d0b", 1.0)
    rc.solid(kit, v, f[:, ::-1] if down else f, np.zeros(len(f), int), ["Deep"], (v[:, :2] / 100)[f])


def crack(name, long, seed, count, wide=(.5, 2.6)):
    k, r = t.concrete(s.Kit(name, seed)), np.random.default_rng(seed)
    middle, half, over = crooked(long, seed, 5.2, 1.3), GAP / 2 + 2.2, 4.0
    for side in (-1, 1):  # each lip by itself
        p = rc.Piece((-long / 2 - over, -half - 1, -26.6), (long / 2 + over, half + 1, 1.8), step=.62, seed=seed + side)
        xs = p.axes[0]
        mid = np.asarray(middle(xs), np.float32)[:, None, None]
        open_ = np.asarray(np.interp(t.wander(xs, seed + 5, 40), [-.7, .7], wide), np.float32)[:, None, None]

        def broken(x, y, z):
            # Open on top, where the floor was stretched, and closed below. The cover broke off along it in flat bowls.
            down = np.clip(-z / 25, 0, 1)
            bowl = 1.3 * np.exp(-((z - 1) / 3.2) ** 2)
            return np.maximum(open_ * (1 - .75 * down) + bowl - side * (y - mid * (1 - .25 * down)), np.abs(x) - long / 2 - over + 1)

        p.solve(broken, lambda x, y, z: np.maximum(np.maximum(z - .7, -25.7 - z), side * y - half), rough=.7, spall=2.6, stone=.7, facet=8)
        p.put(k, count // 2)
        # Dust and screed run out over the floor.
        t.patch(k, long, seed + side, 2, .7, "Face", deep=(1, 22), turn=lambda v, q=side: v * [-q, -q, 1] + [0, q * (half - 2), 0])
        t.patch(k, long, seed + side + 5, 2, .7, "Face", up=False, deep=(1, 20), turn=lambda v, q=side: v * [-q, -q, 1] + [0, q * (half - 2), 0])
    opening = lambda x: np.interp(t.wander(x, seed + 5, 40), [-.7, .7], wide)
    deep(k, long, seed, middle, opening, .12, .8)
    deep(k, long, seed, lambda x: middle(x) * .75, lambda x: opening(x) * .3, -25.12, 1.0, True)
    runs = []
    for level in (-19.5, -5.5):
        at = -long / 2 + r.uniform(4, 10)
        while at < long / 2 - 4:
            if r.random() < .82:
                kink = r.normal(0, 1.6)
                runs.append([[at, -half - 2, level], [at, -4, level + r.normal(0, .5)], [at + kink, 0, level + r.uniform(-1, 2.2)], [at + kink * .4, 4, level + r.normal(0, .5)], [at, half + 2, level]])
            at += r.uniform(12, 19)
    rc.bars(k, runs, .75, sides=7, every=2.2, seed=seed)
    n = int(long * .55)
    x, side = r.uniform(-long / 2, long / 2, n), r.choice([-1, 1], n)
    y = side * (5 + r.exponential(9, n))
    keep = np.abs(y) < 44
    big = np.clip(r.lognormal(.75, .6, n), .9, 6.5)
    t.crumbs(k, np.stack([x, y, np.where(np.abs(y) < half + 5, .6, 0)], -1)[keep], big[keep], seed)
    return k


@model
def BendCrack100A():
    return crack("BendCrack100A", 100, 511, 9000)


@model
def BendCrack100B():
    return crack("BendCrack100B", 100, 522, 9000, (1.0, 3.6))


@model
def BendCrack50():
    return crack("BendCrack50", 50, 533, 5000, (.8, 2.8))


@model
def BendCrush100():
    """Flakes as wide as a hand that were pushed up against each other, with crumbs all along."""
    k, r = t.concrete(s.Kit("BendCrush100", 541)), np.random.default_rng(541)
    at = -49.0
    while at < 46:
        for side in (-1, 1):
            if r.random() < .22:
                continue
            wide, deep, thick = r.uniform(11, 24), r.uniform(8, 19), r.uniform(1.4, 3.0)
            ring = rc.slab_outline((wide, deep), int(r.integers(9999)), 5, .34)
            p = rc.Piece((-wide / 2 - 1, -deep / 2 - 1, -thick / 2), (wide / 2 + 1, deep / 2 + 1, thick / 2), step=.5, seed=int(r.integers(9999)))
            p.solve(lambda x, y, z, q=ring: rc.polygon(x, y, q), lambda x, y, z, h=thick: np.abs(z) - h / 2 + 0 * x * y, rough=.35, spall=.9, stone=.4, facet=5)
            lean, turn = math.radians(r.uniform(5, 19)) * side, r.normal(0, .25)
            c, n, a, b = math.cos(lean), math.sin(lean), math.cos(turn), math.sin(turn)
            m = np.eye(4)
            m[:3, :3] = np.array([[a, -b, 0], [b, a, 0], [0, 0, 1]]) @ np.array([[1, 0, 0], [0, c, n], [0, -n, c]])
            m[:3, 3] = [at + wide / 2, side * (deep / 2 * c + r.uniform(-1.5, 1)), deep / 2 * abs(n) + thick * .32]
            p.put(k, 420, turn=m)
        at += r.uniform(9, 17)
    n = 150
    y = r.normal(0, 11, n)
    t.crumbs(k, np.stack([r.uniform(-50, 50, n), y, np.zeros(n)], -1), np.clip(r.lognormal(.7, .6, n), .8, 6), 541)
    return k


def tie(name, seed):
    k, r = t.concrete(s.Kit(name, seed)), np.random.default_rng(seed)
    runs, rad, at_, big, half = [], [], [], [], TIE / 2
    for level in (-19.5, -6.0):
        at = -50 + r.uniform(3, 12)
        while at < 48:
            luck, aside, sag = r.random(), r.normal(0, 7), r.uniform(1, 13)
            a, b = np.array([at, -half - 14, level]), np.array([at + aside * .5, half + 14, level])
            if luck < .62:  # it held: straight out of the concrete, a bend at both sides, and pulled thin between them
                q = np.linspace(-half, half, 6)
                way = np.stack([at + aside * (.5 + .5 * np.sin(q / half * 1.4)) * .6 + r.normal(0, 1.2, 6), q, level - sag * np.cos(q / half * 1.5) + r.normal(0, 1.0, 6)], -1)
                runs.append(np.concatenate([[a], way, [b]])), rad.append(r.choice([.68, .75, .9]))
                if r.random() < .3:
                    at_.append(way[r.integers(1, 5)] - [0, 0, 2]), big.append(r.uniform(4, 9))
            elif luck < .86:  # it snapped, and both ends sprang aside
                for end, sign in ((a, 1), (b, -1)):
                    start = end + [0, sign * 14, 0]
                    runs.append(np.concatenate([[end], rc.bend(start, [r.normal(0, .3), sign, r.normal(.1, .25)], r.uniform(14, 40), r, .45, .8, 7)])), rad.append(.75)
            at += r.uniform(10, 19)
    rc.bars(k, runs, rad, sides=7, every=2.8, seed=seed)
    t.crumbs(k, at_, big, seed, 0)
    return k


@model
def BendTieA():
    return tie("BendTieA", 551)


@model
def BendTieB():
    return tie("BendTieB", 562)


def wall_crack(name, seed, count, fade=False):
    """Two pieces of a wall shifted against each other: the plaster fell off along the crack and the wall shows, broken from end to end.
    `fade`: wide at one end and gone at the other, for cracks that run out in a plate of a floor as well."""
    long, half, over = 100, 28.0, 3.0
    k, r = t.concrete(s.Kit(name, seed)), np.random.default_rng(seed)
    bent = crooked(long, seed, 9.5, 1.3)
    middle = lambda x: np.clip(bent(x) + 1.6 * t.wander(x, seed + 40, 9, 3), -12, 12) * np.clip((long / 2 + 2 - np.abs(x)) / 9, 0, 1) if not fade else 1.5 * crooked(long, seed, 7, .8)(x)
    less = lambda x: np.clip((long / 2 - 2 - np.asarray(x, float)) / (long * .9), 0, 1) ** .8 if fade else 1.0
    opening = lambda x: np.interp(t.wander(x, seed + 5, 30), [-.6, .7], (.12, 1.9)) * less(x) * (1.5 if fade else 1)
    rim = [lambda x, q=q: (np.maximum(4.0, 10 + 9.0 * t.wander(x, seed + 20 + q, 30, 4)) * less(x) - (0.0 if not fade else 1.5 * (1 - less(x)))) + (1.6 if not fade else 1.0) * t.wander(x, seed + 30 + q, 5, 2) for q in (0, 1)]
    for side in (-1, 1):
        p = rc.Piece((-long / 2 - over, -half - 9, -WALL - 2.4), (long / 2 + over, half + 9, 2.4), step=.62, seed=seed + side)
        xs = p.axes[0]
        mid, open_, edge = [np.asarray(q, np.float32)[:, None, None] for q in (middle(xs), opening(xs), rim[side > 0](xs))]

        def broken(x, y, z):
            bowl = .9 * np.exp(-((z - 1) / 1.2) ** 2) + .9 * np.exp(-((z + WALL + 1) / 1.2) ** 2)
            return np.maximum(np.maximum(open_ + bowl - side * (y - mid), np.abs(x) - long / 2 - over + 1), side * (y - mid) - edge)

        p.solve(broken, lambda x, y, z: np.maximum(z - .95, -WALL - .95 - z) + 0 * x * y, rough=.45, spall=1.3, stone=.6, facet=6)
        p.put(k, count // 2)
    deep(k, long, seed, middle, opening, .12, .5)
    deep(k, long, seed, middle, opening, -WALL - .12, .5, True)
    runs = []
    for at in np.arange(-long / 2 + 9, long / 2 if not fade else -8, 21) + r.uniform(-5, 5):
        here, kink = float(middle(np.array([at]))[0]), r.normal(0, 1.5)
        runs.append([[at, here - 9, -1.4], [at + kink, here - 3, -.4 + r.uniform(0, 1.2)], [at - kink, here + 3, -.2 + r.uniform(0, 1.0)], [at + kink * .5, here + 9, -1.4]])
    rc.bars(k, runs, .42, sides=6, every=2.2, seed=seed)
    return k


@model
def WallCrackA():
    return wall_crack("WallCrackA", 611, 8000)


@model
def WallCrackB():
    return wall_crack("WallCrackB", 622, 8000)


@model
def CrackFadeA():
    return wall_crack("CrackFadeA", 633, 6000, True)


@model
def CrackFadeB():
    return wall_crack("CrackFadeB", 644, 6000, True)


def wall(name, long, seed, count, hi):
    k, r = t.concrete(s.Kit(name, seed)), np.random.default_rng(seed)
    line = t.Line(long, seed, 3, hi, 1.7)
    line.y[1] = line.y[-2] = line.y[0] = line.y[-1] = 11.0
    over = 4.0
    p = rc.Piece((-long / 2 - over, -3, -WALL - 1), (long / 2 + over, hi + 12, 1.0), step=.6, seed=seed)
    xs = p.axes[0]
    reach = np.asarray(line(xs), np.float32)[:, None, None]
    lean = np.asarray(5 * t.wander(xs, seed + 71, 30), np.float32)[:, None, None]
    p.solve(lambda x, y, z: np.maximum(y - reach + lean * (z + WALL / 2) / WALL, np.abs(x) - long / 2 - over + 1),
            lambda x, y, z: np.maximum(np.maximum(z - .35, -WALL - .35 - z), -y - 2.2), rough=.8, spall=2.8, stone=.7, facet=9)
    p.put(k, count)
    # Plaster came off the wall around the break, on both faces, and left a ragged edge there.
    for up in (True, False):
        x = np.linspace(-long / 2 - 3, long / 2 + 3, int(long / 2.5))
        y = np.linspace(-26, 3, 16)
        gx, gy = np.meshgrid(x, y)
        q = np.stack([gx, gy, np.full_like(gx, seed + 9.0 * up)], -1)
        edge = -6 - 9 * (1 + rc.noise(q * [1, 0, 1], 30, seed + up, 4, .6) * 1.5)
        h = np.clip((gy - edge) / 2.0 + .4 * rc.noise(q, 6, seed + 4, 2), -1, 1) * .55
        v = np.stack([gx, gy, h if up else -WALL - h], -1).reshape(-1, 3)
        n = np.arange(len(v)).reshape(gx.shape)
        a, b, c, d = n[:-1, :-1].ravel(), n[:-1, 1:].ravel(), n[1:, 1:].ravel(), n[1:, :-1].ravel()
        f = np.concatenate([np.stack([a, b, c], -1), np.stack([a, c, d], -1)])
        f = f[np.max(h.ravel()[f], 1) > -.1]
        f = f if up else f[:, ::-1]
        used, f = np.unique(f, return_inverse=True)
        v, f = v[used], f.reshape(-1, 3)
        rc.solid(k, v, f, np.zeros(len(f), int), ["Face"], (v[:, :2] / 216)[f])
    runs = []
    at = -long / 2 + r.uniform(6, 14)
    while at < long / 2 - 5:
        if r.random() < .75:
            here = float(line(np.array([at]))[0])
            z = -WALL / 2 + r.normal(0, 1)
            runs.append(np.concatenate([[[at, here - 8, z]], rc.bend([at, here + 3, z], [r.normal(0, .25), 1, r.normal(0, .3)], r.uniform(9, 42), r, .1, .8, 7)]))
        at += r.uniform(14, 27)
    rc.bars(k, runs, .55, sides=6, every=2.8, seed=seed)
    return k


@model
def WallBreak100A():
    return wall("WallBreak100A", 100, 571, 7000, 34)


@model
def WallBreak100B():
    return wall("WallBreak100B", 100, 582, 7000, 24)


@model
def WallBreak50():
    return wall("WallBreak50", 50, 593, 4000, 26)


if __name__ == "__main__":
    t.PACKAGE = PACKAGE
    t.main(MODELS)
