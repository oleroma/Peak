"""Builds what hangs from a broken floor or an open storey: slabs on their bars, bars, cables, pipes, ducts, ceilings, cloth.

    python Tools/assets/street/towers_torn_hang.py [names]

Axes as in build_towers_torn.py: x along the edge, y out of the building, z up. The origin lies on top of the slab above the
opening, on the plane where the clean box ends, so the ceiling's underside is at z -25 and the floor below at z -360. Inside
that plane nothing comes lower than z -150, outside not much lower than z -200.
"""
import math
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import build_towers_torn as t
import street_lib as s
import numpy as np
from scipy.spatial import ConvexHull

import rubble_concrete as rc

MODELS = {}


def model(f):
    MODELS[f.__name__] = f
    return f


def lay(turns, at=(0, 0, 0)):
    """A 4 x 4 matrix: the turns (axis, degrees) one after the other, then the move."""
    m = np.eye(4)
    for axis, angle in turns:
        c, k, r = math.cos(math.radians(angle)), math.sin(math.radians(angle)), np.eye(4)
        i, j = {"x": (1, 2), "y": (2, 0), "z": (0, 1)}[axis]
        r[i, i], r[i, j], r[j, i], r[j, j] = c, -k, k, c
        m = r @ m
    m[:3, 3] = at
    return m


def moved(m, points):
    return np.asarray(points, float) @ m[:3, :3].T + m[:3, 3]


def slab(name, seed, wide, high, lean, roll, count, thick=22.0):
    """A piece of the floor that swung down and hangs on its bars."""
    k, r = t.concrete(s.Kit(name, seed)), np.random.default_rng(seed)
    ring = rc.slab_outline((wide, high), seed, 6, .30)
    p = rc.Piece((-wide / 2, -high / 2, -thick / 2), (wide / 2, high / 2, thick / 2), step=max(.75, wide / 260), seed=seed)
    p.solve(lambda x, y, z: rc.polygon(x, y, ring), lambda x, y, z: np.abs(z) - thick / 2 + 0 * x * y, rough=.95, spall=3.4)
    a = math.radians(lean)
    m = lay([("x", -lean), ("y", roll)], (0, 62 + high / 2 * math.cos(a), -37 - high / 2 * math.sin(a)))
    p.put(k, count, turn=m)
    runs = []
    for x in np.arange(-wide / 2 + 9, wide / 2 - 6, 17.0) + r.uniform(-3, 3):
        for z in (-6.0, 6.0):
            if r.random() < .34:
                continue
            end, near, out = moved(m, [[x, -high / 2 + 22, z], [x, -high / 2 + 4, z], [x, -high / 2 - 13, z]])
            back = r.normal(0, 7)
            first = [[x + back, 4, z - 13], [x + back, 38, z - 13 + r.normal(0, 1)]]
            if r.random() < .22:  # this one snapped
                runs.append(np.concatenate([first[:1], rc.bend(first[1], [r.normal(0, .3), 1, r.normal(-.1, .2)], r.uniform(18, 52), r, .5, .8, 7)]))
                continue
            mid = (np.array([x + back, 58, z - 15]) * .5 + out * .5) + r.normal(0, 4, 3) + [0, r.uniform(-1, 11), r.uniform(-3, 9)]
            runs.append(first + [mid, out + r.normal(0, 2.5, 3), near, end])
    for run in rc.net(ring, 5.5, seed + 1, 17, (12, 46), .62, 14, .02, .7):
        if run[-1][1] > -high / 2 + 12:
            runs.append(moved(m, run))
    rc.bars(k, runs, [.75 * r.choice([1, 1, 1.25]) for _ in runs], sides=7, every=3.2, seed=seed)
    return k


@model
def TornSlabHang110():
    return slab("TornSlabHang110", 11, 112, 104, 78, 7, 9000)


@model
def TornSlabHang180():
    return slab("TornSlabHang180", 12, 184, 128, 66, -5, 14000)


@model
def TornSlabHang280():
    return slab("TornSlabHang280", 13, 282, 142, 72, 4, 18000)


@model
def TornBars():
    k, r = t.concrete(s.Kit("TornBars", 21)), np.random.default_rng(21)
    runs, rad, at, big = [], [], [], []
    for i in range(13):
        x, z = r.normal(0, 30), r.choice([-19.5, -6.0])
        run = rc.bend([x, 24, z], [r.normal(0, .4), 1, r.normal(0, .1)], r.uniform(60, 168), r, r.uniform(.45, 1.3), .8, 11, r.choice([0, 0, .6]))
        runs.append(np.concatenate([[[x, 4, z]], run]))
        rad.append(r.choice([.75, .75, .95]))
        for _ in range(r.integers(0, 3)):  # concrete still clings to it
            at.append(run[r.integers(3, 11)] - [0, 0, 3]), big.append(r.uniform(5, 12))
    rc.bars(k, runs, rad, sides=7, every=3, seed=21)
    t.crumbs(k, at, big, 21, 0)
    return k


def cable(r, x, y, long, drift=.18, curl=5.0, start=-28.0):
    """The run of a cable that comes along under the ceiling and falls over the edge."""
    n = 9
    down = np.linspace(0, 1, n)
    side, out = r.normal(0, drift), r.normal(.05, drift * .6)
    w, h = r.uniform(0, 6.3), r.uniform(.6, 1.7)
    p = np.stack([x + side * long * down + curl * np.sin(w + down * 6.3 * h) * down, y + 5 + out * long * down + curl * np.cos(w + down * 6.3 * h) * down, start - 8 - long * down], -1)
    head = [[x + r.normal(0, 3), y - 70, start], [x, y - 24, start - 1.5], [x, y - 3, start - 2]]
    if r.random() < .3:  # its end curls up again
        p[-1] = p[-2] + [r.normal(0, 14), r.normal(6, 9), r.uniform(2, 12)]
    return np.concatenate([head, p])


@model
def TornCables():
    k, r = s.Kit("TornCables", 22), np.random.default_rng(22)
    k.plain("Black", "#17181a", .5)
    k.plain("Grey", "#8b8d8c", .55)
    k.plain("Orange", "#b5561c", .5)
    k.plain("Copper", "#a9643a", .35, .9)
    k.plain("Steel", "#6d7072", .45, .8)
    kinds = {"Black": ([], []), "Grey": ([], []), "Orange": ([], [])}
    ends = []
    for i in range(15):
        slot, rad = ("Black", r.uniform(.45, 1.5)) if i % 5 < 2 else ("Grey", r.uniform(.3, .8)) if i % 5 < 4 else ("Orange", .42)
        run = cable(r, r.normal(0, 9), 6, r.uniform(45, 158))
        kinds[slot][0].append(run), kinds[slot][1].append(rad)
        d = run[-1] - run[-2]
        d /= np.linalg.norm(d)
        for _ in range(3):  # bare strands
            ends.append(np.array([run[-1] - d, run[-1] + d * 2 + r.normal(0, .5, 3), run[-1] + d * 5 + r.normal(0, 1.8, 3)]))
    # One went over to the next hook and hangs in a bow.
    bow = np.linspace(0, 1, 9)
    kinds["Black"][0].append(np.stack([-6 + 170 * bow, 4 + 9 * np.sin(bow * 3.14), -29 - 88 * np.sin(bow * 3.14) ** .9], -1)), kinds["Black"][1].append(.9)
    for slot, (runs, rad) in kinds.items():
        rc.bars(k, runs, rad, slot=slot, sides=7, every=4.5, seed=22)
    rc.bars(k, ends, .13, slot="Copper", sides=4, every=2, seed=23)
    for x, y in ((0, -22), (162, 2)):
        k.box((x - 13, y - 1.5, -31.5), (x + 13, y + 1.5, -30.9), "Steel", bevel=.1)
        k.rod((x - 11, y, -31), (x - 11, y, -24), .45, "Steel", 6)
        k.rod((x + 11, y, -31), (x + 11, y, -24), .45, "Steel", 6)
    return k


@model
def TornPipe():
    k, r = s.Kit("TornPipe", 23), np.random.default_rng(23)
    k.use("Red", "concrete_wall_007", tile=120, tint=(.44, .075, .05), roughness=.6, normal_strength=.25)
    k.plain("Steel", "#777a7b", .42, .85)
    k.plain("Brass", "#a07a35", .35, .9)
    k.plain("Bulb", "#a3160f", .2)
    a, b, c = np.array([-165.0, -34, -44]), np.array([12.0, -12, -58]), np.array([128.0, 24, -132])
    run = [a, a * .5 + b * .5 + [0, 0, -3], b - (b - a) / 176 * 10, b, b + (c - b) / 143 * 14, c * .55 + b * .45 + [0, 3, -4], c]
    rc.bars(k, [run], 2.9, slot="Red", sides=12, every=8, seed=1)
    d = (c - b) / np.linalg.norm(c - b)
    k.rod(c - d * 1, c + d * .2, 2.3, "Steel", 12)
    rows = [(-120, 0, a, b), (-20, 0, a, b), (64, 1, b, c)]
    for x, bent, p, q in rows:
        at = p + (q - p) * (x - p[0]) / (q[0] - p[0]) + [0, 0, -2 * (1 - bent)]
        w = (q - p) / np.linalg.norm(q - p)
        for sign in (-1, 1):
            k.rod(at + w * sign * 5.5 - w * 1.3, at + w * sign * 5.5 + w * 1.3, 4.0, "Red", 10)
        down = np.array([r.normal(0, .1), r.normal(0, .15), -1]) + w * .35 * bent
        down /= np.linalg.norm(down)
        end = at + down * r.uniform(17, 30)
        k.rod(at, end, 1.5, "Red", 9)
        k.rod(end - down * 1.5, end + down * 2.2, 2.1, "Red", 6)
        k.rod(end + down * 2, end + down * 5, 1.1, "Brass", 8)
        k.rod(end + down * 4.8, end + down * 8, .3, "Bulb", 6)
        k.rod(end + down * 8, end + down * 8.4, 1.9, "Brass", 12)
        aside = np.cross(down, [1, 0, 0])
        for sign in (-1, 1):
            k.rod(end + down * 4.6 + aside * 1.0 * sign, end + down * 8 + aside * 1.0 * sign, .22, "Brass", 5)
    for x, y, z in ((-140, -31, -46), (-52, -21, -52)):
        k.rod((x, y, z + 3), (x + 1, y, -24), .5, "Steel", 6)
        k.lathe((x, y, z), [(3.1, -1.1), (3.5, -1.1), (3.5, 1.1), (3.1, 1.1)], "Steel", 14, "x")
    k.rod((40, -4, -25), (47, 0, -60), .5, "Steel", 6)  # its hanger let go
    return k


@model
def TornDuct():
    """An air duct that comes out of the building, came down in front and was ripped open."""
    k, r = t.tin(s.Kit("TornDuct", 24)), np.random.default_rng(24)
    k.plain("Steel", "#6f7375", .45, .8)
    w, h, each = 56.0, 34.0, 13
    side = np.linspace(-1, 1, each)[:-1]
    ring = np.concatenate([np.stack([side, -np.ones(each - 1)], -1), np.stack([np.ones(each - 1), side], -1), np.stack([-side, np.ones(each - 1)], -1), np.stack([-np.ones(each - 1), -side], -1)])
    ring = np.concatenate([ring, ring[:1]])
    along = np.concatenate([np.linspace(0, .7, 16), np.linspace(.72, 1, 14)])
    rows = []
    for u in along:
        y = -150 + 236 * u
        fall = np.interp(u, [0, .45, .62, 1], [0, 4, 14, 74])
        tip = np.interp(u, [0, .45, .66, 1], [0, .06, .46, .60])
        crush = np.interp(u, [0, .5, .64, .8, 1], [0, .1, .62, .2, .1])  # it kinked where the last strap held
        x0, z0 = ring[:, 0] * w / 2 * (1 + .12 * crush), ring[:, 1] * h / 2 * (1 - crush * .72 * (1 - .5 * np.abs(ring[:, 0])))
        p = np.stack([x0 + u * 14, np.full(len(ring), y) - z0 * np.sin(tip) * .8, -44 - fall + z0 * np.cos(tip)], -1)
        out = np.stack([ring[:, 0], ring[:, 1] * 0 - .1, ring[:, 1]], -1)
        n = rc.noise(p, 26, 5, 3) * (1.2 + 6.5 * max(u - .4, 0)) - 1.6 * np.maximum(0, 1 - np.abs((u * 236) % 78 - 39) / 39)
        # The mouth: strips that tore along the corners and curl outwards, each its own way.
        lip = np.clip((u - .80) / .20, 0, 1)
        strip = .55 + .85 * rc.noise(np.stack([np.arctan2(ring[:, 1], ring[:, 0]) * 20, ring[:, 0] * 0, ring[:, 0] * 0 + 3], -1), 17, 8, 2)
        n = n + 30 * lip ** 1.7 * strip
        p = p + out * n[:, None] - np.stack([ring[:, 0] * 0, 16 * lip * np.clip(strip, 0, 1.5), ring[:, 0] * 0], -1)
        rows.append(p)
    rows = np.array(rows)
    rows[:, -1] = rows[:, 0]
    t.sheet(k, rows[:, ::-1], .22, "Tin")
    for i in (5, 10):  # flanges
        p = rows[i]
        c = p.mean(0)
        t.sheet(k, np.array([c + (p - c) * 1.005, c + (p - c) * 1.10])[:, ::-1], .5, "Steel")
        t.sheet(k, np.array([c + (p - c) * 1.10 + [0, .6, 0], c + (p - c) * 1.005 + [0, .6, 0]])[:, ::-1], .5, "Steel")
    for y in (-110, -40):
        for x in (-32, 34):
            k.rod((x, y, -66), (x, y, -24), .5, "Steel", 6)
        k.box((-34, y - 1.5, -67), (36, y + 1.5, -64.5), "Steel", bevel=.2)
    k.box((37, 14, -86), (39.4, 14.3, -25), "Steel", bevel=.05, turn=("y", 11, (38, 14, -25)))
    return k


@model
def TornTray():
    k, r = t.tin(s.Kit("TornTray", 25)), np.random.default_rng(25)
    k.plain("Black", "#151618", .5)
    k.plain("Grey", "#83868a", .55)
    k.plain("Steel", "#6f7375", .45, .8)
    u = np.linspace(0, 1, 26)
    x, z = -170 + 300 * u, -46 - 104 * np.clip((u - .36) / .64, 0, 1) ** 1.35 + 2 * np.sin(u * 9)
    y = -24 + 30 * np.clip((u - .4) / .6, 0, 1) ** 1.4
    mid = np.stack([x, y, z], -1)
    d = np.gradient(mid, axis=0)
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    twist = np.clip((u - .4) / .6, 0, 1) * .75
    across = np.stack([0 * u, np.cos(twist), np.sin(twist)], -1)
    across -= d * (across * d).sum(1, keepdims=True)
    up = np.cross(d, across)
    for sign in (-1, 1):
        c = mid + across * 15 * sign
        t.sheet(k, np.array([c + up * 4.5 - across * sign * 1.6, c + up * 4.5, c - up * 4.5, c - up * 4.5 - across * sign * 1.6]) if sign > 0
                else np.array([c + up * 4.5 - across * sign * 1.6, c + up * 4.5, c - up * 4.5, c - up * 4.5 - across * sign * 1.6]), .3, "Tin")
    for i in range(1, 25, 2):
        if i not in (17, 21):
            k.rod(mid[i] - across[i] * 15 - up[i] * 3, mid[i] + across[i] * 15 - up[i] * 3, 1.0, "Steel", 6)
    for slot, count, big in (("Black", 6, (.6, 1.3)), ("Grey", 7, (.35, .7))):
        runs, rad = [], []
        for _ in range(count):
            off, stop = r.uniform(-12, 12), r.integers(15, 25)
            run = mid[:stop:3] + across[:stop:3] * (off + r.normal(0, 1.4, len(mid[:stop:3]))[:, None]) - up[:stop:3] * 1.0
            fall = np.linspace(0, 1, 6)[1:, None]
            end = run[-1] + fall * [r.uniform(8, 40), r.uniform(4, 34), 0] - [0, 0, 1] * fall ** 1.4 * r.uniform(20, 46)
            runs.append(np.concatenate([run, end])), rad.append(r.uniform(*big))
        rc.bars(k, runs, rad, slot=slot, sides=7, every=6, seed=4)
    for x, z in ((-140, -47), (-60, -46)):
        for y in (-42, -6):
            k.rod((x, y, z - 6), (x, y, -24), .5, "Steel", 6)
        k.box((x - 2, -44, z - 7), (x + 2, -4, z - 5), "Steel", bevel=.2)
    return k


def turned(o, m):
    """Moves a part that was built around the origin: m as from lay()."""
    flip = np.diag([.01, -.01, .01, 1.0])
    o.data.transform(s.mathutils.Matrix((flip @ m @ np.linalg.inv(flip)).tolist()))
    return o


T_BAR = [(-1.2, 0), (1.2, 0), (1.2, .2), (.12, .2), (.12, 3.4), (-.12, 3.4), (-.12, .2), (-1.2, .2)]


@model
def TornCeiling():
    """A suspended ceiling, whole at the back and down at the edge, 4 m wide and 2 m deep."""
    k, r = s.Kit("TornCeiling", 31), np.random.default_rng(31)
    p = s.BUILT / "Street" / "TornPictures"
    k.own("Tile", {c: p / f"tile_{c}.jpg" for c in ("color", "normal", "orm")}, tile=60)
    k.plain("White", "#a9a69c", .45, .1)
    k.plain("Lamp", "#c9c9c2", .3)
    k.plain("Black", "#17181a", .5)
    xs, ys = np.arange(-210, 211, 60.0), np.array([-198.0, -138, -78, -18])

    def high(x, y):
        fall = np.clip((np.asarray(y, float) + 128) / 110, 0, 1) ** 1.5
        return -62 - fall * (30 + 34 * t.wander(np.asarray(x, float), 7, 110, 2))

    for y in ys:  # the main bars lie along the edge, the last one is bent and broken in two
        for a, b in (((-210, 205),) if y < -30 else ((-210, -64), (22, 190))):
            u = np.linspace(a, b, 15)
            s.sweep(k, T_BAR, [(x, y + 2.5 * math.sin(x / 31) * (y > -80), float(high(x, y))) for x in u], "White")
    for x in xs:
        for y0, y1 in zip(ys, ys[1:]):
            if y1 > -30 and r.random() < .45:
                if r.random() < .6:  # hangs down from its inner end
                    a = np.array([x, y0, float(high(x, y0))])
                    s.sweep(k, T_BAR[:2] + T_BAR[3:6], [tuple(a + v) for v in ([0, 0, 0], [2, 12, -13], [r.normal(3, 5), 22, -52])], "White", up=(1, 0, 0))
                continue
            u = np.linspace(y0, y1, 5)
            s.sweep(k, T_BAR, [(x, y, float(high(x, y))) for y in u], "White")
    u, v = np.meshgrid(np.linspace(0, 1, 7), np.linspace(0, 1, 7))
    uv = np.stack([u, v], -1)
    for i, x in enumerate(xs[:-1]):
        for j, y in enumerate(ys[:-1]):
            how = r.random()
            if (i, j) == (4, 1):
                continue  # the lamp was here
            if how < (.86, .5, .12)[j]:
                gx, gy = x + .6 + u * 58.8, y + .6 + v * 58.8
                t.sheet(k, np.stack([gx, gy, high(gx, gy) + 1.1], -1), 1.5, "Tile", uv=uv, shift=False)
            elif how < (.92, .84, .72)[j]:  # hangs by one side or one corner, often broken
                far = 58.8 * (1 if r.random() < .5 else r.uniform(.45, .8)) * (1 - .16 * rc.noise(np.stack([u * 60, v * 0, v * 0 + i * 9 + j], -1), 14, 3, 2) * (v > .9))
                corner = r.random() < .5
                pts = np.stack([(u - .5) * 58.8, v * far, u * 0], -1)
                m = lay([("x", -r.uniform(58, 86)), ("y", r.choice([-1, 1]) * (r.uniform(24, 42) if corner else r.uniform(0, 7))), ("z", r.normal(0, 12))],
                        (x + 30, y + 3, float(high(x + 30, y)) - (14 if corner else 0)))
                t.sheet(k, moved(m, pts.reshape(-1, 3)).reshape(pts.shape), 1.5, "Tile", uv=uv, shift=False)
    # The lamp: tin tray with tubes, held by its cable and one wire.
    m = lay([("x", -38), ("y", 21), ("z", 9)], (58, -66, -112))
    for lo, hi in (((-30, -30, 0), (30, 30, .5)), ((-30, -30, -8), (-29.5, 30, 0)), ((29.5, -30, -8), (30, 30, 0)), ((-30, -30, -8), (30, -29.5, 0)), ((-30, 29.5, -8), (30, 30, 0))):
        turned(k.box(lo, hi, "White", bevel=.1), m)
    for x in (-17, 17):
        turned(k.rod((x, -28, -4), (x, 28, -4), 1.6, "Lamp", 10), m)
    a, b = moved(m, [[-22, 24, .4], [20, 26, .4]])
    rc.bars(k, [[[a[0] - 30, -100, -28], [a[0] - 8, -78, -31], [a[0] - 3, a[1] - 6, -60], a], [[b[0] + 2, b[1] - 3, -25], b]], [.55, .18], slot="Black", sides=6, every=4, seed=2)
    wires = [[[x, y, -25], [x + r.normal(0, 1), y, float(high(x, y)) + 3]] for x in xs[1::2] for y in ys[:3]]
    rc.bars(k, wires, .16, slot="White", sides=4, every=30, seed=3)
    return k


def batt(k, seed, at, wide, long, start=50.0, soft=17.0, thick=9.0, over=0.0, twist=0.0, lean=0.0, cup=1.6, paper=1, papered=(.55, .95), torn=.15, bare=0.0, peel=None):
    """A sheet of glass wool with cut sides and brown paper on one face. It comes out from under the floor at `at`, bends over in one
    soft curve and hangs; below, the wool came apart in layers. All in cm and degrees.

    start: how steeply it leaves the floor. soft: how much of its length the bend takes. over: how far the lower end swings out again.
    paper: 1 on the face that looks out, -1 on the other. papered: how much of the length still has its paper, at least and at most.
    bare: so much of the paper is empty at the top, because the wool slid down. peel: (across, along, way, radius) curls the paper off."""
    r = np.random.default_rng(seed)
    line = np.linspace(-6, long + 90, 500)
    fall = np.radians(90 - (90 - start) * np.exp(-np.maximum(line, 0) / soft) - over * np.clip(line / long, 0, 1.2) ** 2)
    step = line[1] - line[0]
    zero = np.searchsorted(line, 0)
    cy, cz = np.cumsum(np.cos(fall)) * step, -np.cumsum(np.sin(fall)) * step
    cy, cz = cy - cy[zero], cz - cz[zero]
    tilt, half = math.radians(lean), wide / 2

    def place(u, down, w):
        """From across, along and through the sheet to where that is."""
        a, turn = np.interp(down, line, fall), math.radians(twist) * np.clip(down / long, 0, 1.3) ** 1.3
        w = w + cup * ((u / half) ** 2 - .4) * np.clip(down / 40, 0, 1) + 2.0 * rc.noise(np.stack([u * .7, down, u * 0 + seed], -1), 38, seed + 1, 2)
        across, out = u * np.cos(turn) - w * np.sin(turn), u * np.sin(turn) + w * np.cos(turn)
        x, y = across, np.interp(down, line, cy) + out * np.sin(a)
        z = np.interp(down, line, cz) + out * np.cos(a)
        px, pz = x + half * np.sign(lean or 1), z  # a sheet that lost hold on one side turns about the corner that still has it
        return np.stack([at[0] - half * np.sign(lean or 1) + px * math.cos(tilt) + pz * math.sin(tilt), at[1] + y, at[2] - px * math.sin(tilt) + pz * math.cos(tilt)], -1)

    def rag(u, size, n):
        return .5 + .5 * np.clip(rc.noise(np.stack([u, u * 0 + n, u * 0], -1), size, seed + 20 + n, 3, .6) * 1.5, -1, 1)

    def end(u):  # where the wool stops, a torn line
        return long * (1 - torn * rag(u, 30, 0)) - 7 + 4 * u / half

    knots = np.sort(np.concatenate([[-half - 2], r.uniform(-half, half, int(wide / 13)), [half + 2]]))
    tears = long * r.uniform(*papered, len(knots))

    def paper_end(u):  # torn in straight steps
        return np.interp(u, knots, tears) + 1.1 * rc.noise(np.stack([u, u * 0, u * 0], -1), 4, seed + 60, 2)

    # The sheet itself: a ring of points around it, drawn along its length.
    h, edge = thick / 2, 1.1
    face, side = np.linspace(-half + edge, half - edge, int(wide / 3.1)), np.linspace(h - edge, -h + edge, 8)
    bow = np.radians([30, 60])
    loop = [(u, h, 0) for u in face] + [(half - edge + edge * math.sin(a), h - edge + edge * math.cos(a), 1) for a in bow] + [(half, w, 1) for w in side]
    loop += [(half - edge + edge * math.cos(a), -h + edge - edge * math.sin(a), 1) for a in bow] + [(u, -h, 2) for u in face[::-1]]
    loop += [(-half + edge - edge * math.sin(a), -h + edge - edge * math.cos(a), 1) for a in bow] + [(-half, w, 1) for w in side[::-1]]
    loop += [(-half + edge - edge * math.cos(a), h - edge + edge * math.sin(a), 1) for a in bow]
    loop = np.array(loop)
    ru, rw, kind = loop[:, 0], loop[:, 1], loop[:, 2]
    rows, n = int(long / 3.6), len(loop)
    stop = end(ru) + 1.6 * rc.noise(np.stack([ru, rw * 2, ru * 0], -1), 5, seed + 3, 2)

    def skin(u, down, w, on_side):
        """Soft lumps on the faces; the cut sides show the layers the sheet is made of."""
        p = np.stack([u, down, w * 1.5], -1)
        flat = (1 - .42 * np.exp(-np.maximum(down - bare, 0) / 8)) * (1 - .30 * np.clip(1 - (stop - down) / 14, 0, 1))
        layer = rc.noise(np.stack([w * 5.2, down * .20, np.sign(u) * 9], -1), 6, seed + 5, 3, .7)
        deep = np.where(on_side, 1.0, 0.0)
        return u + deep * np.sign(u) * (.62 * layer + .5 * rc.noise(p, 15, seed + 6, 2) - .2), w * flat * (1 + .09 * rc.noise(p, 24, seed + 7, 2)) + (1 - deep) * np.sign(w) * (.50 * rc.noise(p, 9, seed + 8, 3) - .1)

    down = bare + np.linspace(0, 1, rows)[:, None] * (stop - bare)
    u, w = skin(np.broadcast_to(ru, down.shape), down, np.broadcast_to(rw, down.shape), np.broadcast_to(kind == 1, down.shape))
    v = place(u, down, w)
    tile = k.slots["Wool"]["tile"]
    far = np.concatenate([[0], np.cumsum(np.hypot(np.diff(ru), np.diff(rw)))])
    k0 = np.arange(rows * n).reshape(rows, n)
    f, uv = [], []
    for i in range(n):
        j = (i + 1) % n
        cut = kind[i] == 1 and kind[j] == 1
        a, b = far[i], far[j] if j else far[-1] + 1.0
        q = [k0[:-1, i], k0[:-1, j], k0[1:, j], k0[1:, i]]
        along = 4.0 if cut else 1.0  # threads lie along the sheet, so the picture is stretched on its sides
        spot = [np.stack([np.full(rows - 1, e), g / along], -1) / tile for e, g in ((a, down[:-1, i]), (b, down[:-1, j]), (b, down[1:, j]), (a, down[1:, i]))]
        for c in ((0, 1, 2), (0, 2, 3)):
            f.append(np.stack([q[m] for m in c], -1))
            uv.append(np.stack([spot[m] for m in c], 1))
    f, uv = np.concatenate(f), np.concatenate(uv)
    # Both ends are closed; the upper one shows only where the wool slid down.
    v, caps = v.reshape(-1, 3), []
    m = len(face)
    front, back = np.arange(m), np.arange(m + len(side) + 4, 2 * m + len(side) + 4)[::-1]
    for row, lower in ((0, False), (rows - 1, True)):
        lines = [v[k0[row, front]]]
        for each in (.25, .5, .75):
            uu, ww, dd = ru[front], rw[front] * (1 - each) + rw[back] * each, down[row, front] * (1 - each) + down[row, back] * each
            dd = dd + (1 if lower else -.6) * (1.2 + 2.2 * rc.noise(np.stack([uu, ww * 3, uu * 0], -1), 6, seed + 9, 2))
            lines.append(place(uu, dd, ww))
        lines.append(v[k0[row, back]])
        g = np.stack(lines)
        start_at = len(v) + sum(len(c[0]) for c in caps)
        c = start_at + np.arange(g.shape[0] * m).reshape(g.shape[0], m)
        a, b, d, e = c[:-1, :-1].ravel(), c[:-1, 1:].ravel(), c[1:, 1:].ravel(), c[1:, :-1].ravel()
        q = np.concatenate([np.stack([a, b, d], -1), np.stack([a, d, e], -1)])
        flat = np.stack([np.broadcast_to(face, (g.shape[0], m)), np.broadcast_to(np.linspace(0, thick, g.shape[0])[:, None], (g.shape[0], m))], -1).reshape(-1, 2) / tile
        # The two cut ends of the ring itself, left and right of the grid.
        ring = []
        for few in (np.concatenate([[m - 1], np.arange(m, m + len(side) + 4), [back[-1]]]), np.concatenate([[back[0]], np.arange(2 * m + len(side) + 4, n), [0]])):
            few = k0[row, few]
            ring.append(np.stack([np.full(len(few) - 2, few[0]), few[1:-1], few[2:]], -1))
        ring = np.concatenate(ring)
        q, ring = (q[:, ::-1], ring[:, ::-1]) if lower else (q, ring)
        caps.append((g.reshape(-1, 3), np.concatenate([q, ring]), np.concatenate([flat[q - start_at], np.tile(np.array([[[.1, .1], [.2, .1], [.2, .2]]]), (len(ring), 1, 1))])))
    v = np.concatenate([v] + [c[0] for c in caps])
    f = np.concatenate([f] + [c[1] for c in caps])
    uv = np.concatenate([uv] + [c[2] for c in caps])
    # Which way round is outside? The front face looks along +w.
    probe = rc.normals(v, f[:2 * (rows - 1)])
    if (probe @ (place(np.zeros(1), np.full(1, long / 2), np.ones(1)) - place(np.zeros(1), np.full(1, long / 2), np.zeros(1)))[0]).mean() < 0:
        f, uv = f[:, ::-1], uv[:, ::-1]
    rc.solid(k, v, f, np.zeros(len(f), int), ["Wool"], uv)

    # Layers that came apart, each torn off somewhere else. Wool does not break, it is pulled apart: no points, but thin soft lobes.
    ends = []
    for layer, w0 in enumerate(np.linspace(-.66, .66, 6) * h):
        uu, share = np.meshgrid(np.linspace(-half + .4 + r.uniform(0, 3), half - .4 - r.uniform(0, 3), int(wide / 2.0)), np.linspace(0, 1, 6))
        reach = r.uniform(0, 10) + 15 * rag(uu[0], 26, 2 + layer) + 3.4 * rag(uu[0], 7, 12 + layer) + r.uniform(-.5, .5, uu.shape[1])
        dd = end(uu) - 11 + share * (reach + 11)
        ww = w0 * .84 + (w0 / h * r.uniform(1.5, 6.5) + r.uniform(-2.0, 2.0)) * np.clip(share - .4, 0, 1) ** 1.5 * 2 + 1.5 * rc.noise(np.stack([uu, dd, uu * 0 + layer * 7], -1), 9, seed + 40 + layer, 2) * np.clip(share * 2 - .8, 0, 1)
        ww = np.minimum(ww * paper, h * .70 + .4 * np.maximum(dd - paper_end(uu), 0)) * paper  # the paper holds them back
        t.sheet(k, place(uu, dd, ww), 1.5 * (1 - share[..., None] ** 2.5) + .12, "Wool", uv=np.stack([uu, dd], -1) / tile)
        ends.append((uu[-1], dd[-1], ww[-1]))
    # Loose threads at the torn end and here and there on the sides.
    for wisp in range(int(wide * 1.1)):
        if wisp % 6:
            which = ends[r.integers(len(ends))]
            c = r.integers(len(which[0]))
            at_u, at_d, at_w, way, far_out = which[0][c], which[1][c] - 1.0, which[2][c], r.normal(0, .8), r.uniform(1.5, 6)
        else:
            edge_side = r.choice([-1, 1])
            at_u, at_w, way, far_out = edge_side * (half - .5), r.uniform(-.8, .8) * h, edge_side * r.uniform(.5, 1.5), r.uniform(1.2, 3.0)
            at_d = r.uniform(bare + 6, end(np.array([at_u]))[0])
        share = np.linspace(0, 1, 5)
        bend = way + r.normal(0, 1.3) * share
        middle_u, middle_d = at_u + np.cumsum(np.sin(bend)) * far_out / 5, at_d + np.cumsum(np.cos(bend)) * far_out / 5
        broad = (.30 * (1 - share) ** .6 + .03) * r.uniform(.4, 1.6)
        uu = np.stack([middle_u - broad, middle_u + broad], -1)
        ww = np.broadcast_to((at_w + r.normal(0, 2.0) * share ** 1.5)[:, None], uu.shape)
        t.sheet(k, place(uu, np.stack([middle_d] * 2, -1), ww), .08, "Wool")

    # The paper, a little wider than the wool.
    uu = np.linspace(-half - 1.8, half + 1.8, int(wide / 3.0))
    stop = paper_end(uu)
    dd = np.linspace(0, 1, int(long / 3.6))[:, None] * stop
    uu = np.broadcast_to(uu, dd.shape)
    lift = h * (1 - .42 * np.exp(-np.maximum(dd - bare, 0) / 8)) * np.where(dd < bare, np.clip(dd / max(bare, 1), 0, 1) * .6 + .2, 1)
    ww = lift + .55 + .35 * rc.noise(np.stack([uu, dd, uu * 0], -1), 12, seed + 61, 3) + .8 * np.clip(np.abs(uu) - half, 0, 9)
    ww = ww + 2.6 * np.clip(1 - (stop - dd) / 9, 0, 1) ** 2 * rag(uu, 12, 9)
    if peel:
        u0, d0, way, radius = peel
        e = np.array([math.sin(math.radians(way)), math.cos(math.radians(way))])
        d = np.maximum((uu - u0) * e[0] + (dd - d0) * e[1], 0)
        angle = np.minimum(d / radius, 2.7)
        rest = d - angle * radius
        flat_, up_ = radius * np.sin(angle) + rest * np.cos(angle), radius * (1 - np.cos(angle)) + rest * np.sin(angle)
        uu, dd, ww = uu + (flat_ - d) * e[0], dd + (flat_ - d) * e[1], ww + up_
    t.sheet(k, place(uu, dd, ww * paper), .12, "Paper")


@model
def TornInsulation():
    """Sheets of glass wool that were fixed under the floor and hang out of the break. One lost its hold on the right, one slid out of
    its paper."""
    k = s.Kit("TornInsulation", 32)
    k.credit = {"title": "TornInsulation", "author": "Peak", "licence": "none granted", "source": "Tools/assets/street/towers_torn_hang.py", "changes": "Own work."}
    p = s.BUILT / "Street" / "TornPictures"
    k.own("Wool", {role: p / f"wool_{role}.jpg" for role in ("color", "normal", "orm")}, tile=36)
    k.own("Paper", {role: p / f"kraft_{role}.jpg" for role in ("color", "normal", "orm")}, tile=60, normal_strength=.45)
    batt(k, 41, (-61, -5, -17), 60, 134, twist=9, over=7, paper=-1, papered=(.66, .94))
    batt(k, 52, (8, -4, -17), 58, 92, start=42, soft=20, lean=11, twist=-14, over=12, paper=1, papered=(.84, .97), peel=(6, 42, 36, 7.5))
    batt(k, 63, (67, -5, -17), 40, 70, start=56, twist=6, paper=1, papered=(.92, 1.1), bare=17, torn=.18)
    return k


@model
def TornCurtain():
    """A curtain on its bent rail, blown out of the room, its hem in rags."""
    k = s.Kit("TornCurtain", 33)
    k.use("Cloth", "rough_linen", tile=45, tint=(1.9, 1.05, .62))
    k.plain("Steel", "#8b8d8c", .4, .8)
    u, v = np.meshgrid(np.linspace(0, 1, 76), np.linspace(0, 1, 40))
    hem = 1 - .34 * np.clip(rc.noise(np.stack([u * 130, u * 0, u * 0 + 2], -1), 21, 5, 5, .75) + .2, 0, 1) - .30 * np.clip((u - .66) * 12, 0, 1)
    long = 168 * hem
    calm = .55 + .75 * rc.noise(np.stack([u * 130, v * 60, u * 0 + 9], -1), 34, 8, 2)
    fold = np.sin(u * 2 * np.pi * 7.5 + 2.2 * np.sin(u * 7) + 1.1 * v * np.sin(u * 5 + 1)) * (5.2 - 1.0 * v) * calm + 15 * rc.noise(np.stack([u * 130, v * 150, u * 0], -1), 52, 6, 3) * v
    blow = 52 * np.sin(np.clip(v * 1.25, 0, 1) * 1.45) ** 1.6 * (.75 + .35 * np.sin(u * 4 + .5))
    x = (u - .5) * (124 - 26 * v) + 16 * v ** 2
    z = -31 - v * long * (1 - .10 * np.clip(blow / 60, 0, 1)) - 8 * np.abs(np.sin(u * np.pi * 4)) * (1 - v) ** 6 - 15 * (u > .6) * np.clip((u - .6) / .4, 0, 1) * (1 - v)
    t.sheet(k, np.stack([x, 3 + blow + fold, z], -1), .16, "Cloth")
    rail = [(-74, 3, -29.5), (0, 3, -30), (34, 3, -34), (70, 6, -48)]
    rc.bars(k, [rail], 1.1, slot="Steel", sides=8, every=6, seed=1)
    return k


@model
def TornBlind():
    """A window blind that holds on one side only; its slats slid together below."""
    k, r = s.Kit("TornBlind", 34), np.random.default_rng(34)
    k.plain("Slat", "#aeb0ac", .42, .3)
    k.plain("Rail", "#8f918e", .4, .5)
    k.plain("Cord", "#c9c5b8", .8)
    a = lay([("y", 24)], (4, 3, -49))
    turned(k.box((-56, -2.4, -2.2), (56, 2.4, 2.2), "Rail", bevel=.3), a)
    n, cords = 44, {-38: [], 0: [], 38: []}
    for i in range(n):
        f = i / n
        down = 104 * f ** (1.0 if i < 30 else 1.12)
        tip = 24 + 6 * math.sin(i * .33) * f + (r.normal(0, 9) if r.random() < .16 else r.normal(0, .7))
        m = lay([("x", 34 + r.normal(0, 7)), ("y", tip), ("z", r.normal(0, 1.5) + 9 * f)], (4 + 7 * f, 3 + 26 * f ** 2 + r.normal(0, .5), -53 - down))
        turned(k.box((-55, -1.25, -.05), (55 - (r.random() < .1) * r.uniform(10, 40), 1.25, .05), "Slat", bevel=0), m)
        for x in cords:
            cords[x].append(moved(m, [[x, 1.4, 0]])[0])
    m = lay([("y", 38), ("z", 14)], (13, 32, -166))
    turned(k.box((-55, -1.4, -1), (55, 1.4, 1), "Rail", bevel=.2), m)
    rc.bars(k, [np.array(c)[::4] for c in cords.values()], .14, slot="Cord", sides=4, every=9, seed=3)
    k.box((46, 0, -30), (50, 4, -24), "Rail", bevel=.2)
    rc.bars(k, [[[-46, 3, -25], [-46, 4, -27]], [[-47, 3, -26], [-46, 5, -44], [-41, 9, -96], [-44, 14, -140]]], [1.2, .14], slot="Cord", sides=5, every=6, seed=4)
    return k


@model
def TornRadiator():
    """A radiator that went over the edge and hangs on its pipe. The origin is on the floor it stood on."""
    k = s.Kit("TornRadiator", 35)
    k.plain("White", "#b4b2aa", .38)
    k.plain("Copper", "#8a5a3c", .4, .8)
    k.plain("Steel", "#6f7375", .45, .8)
    m = lay([("y", 63), ("x", -9), ("z", 12)], (16, 104, -78))
    for side in (-1, 1):
        x = np.linspace(-47, 47, 95)
        wave = np.clip(np.sin(x / 47 * np.pi * 14) * 1.6, -1, 1) * .55
        z = np.linspace(-29, 29, 9)
        gx, gz = np.meshgrid(x, z)
        dent = 5.5 * np.exp(-(((gx - 18) / 15) ** 2 + ((gz - 12) / 13) ** 2)) * (side > 0)
        gy = side * (4.6 + wave[None] * np.clip((28 - np.abs(gz)) / 3, 0, 1)) - dent * side
        pts = moved(m, np.stack([gx, gy, gz], -1).reshape(-1, 3)).reshape(*gx.shape, 3)
        t.sheet(k, pts if side < 0 else pts[:, ::-1], .3, "White")
    for lo, hi in (((-47, -5, 28), (47, 5, 29.6)), ((-47, -5, -29.6), (47, 5, -28)), ((-48.4, -5, -29.6), (-46.8, 5, 29.6)), ((46.8, -5, -29.6), (48.4, 5, 29.6))):
        turned(k.box(lo, hi, "White", bevel=.5), m)
    for x in np.arange(-44, 45, 5.5):
        turned(k.box((x, -3.6, 29.4), (x + .5, 3.6, 30.2), "Steel", bevel=0), m)
    a, b, c = moved(m, [[-48, 0, 23], [-55, 0, 23], [-60, 0, 26]])
    rc.bars(k, [[[a[0] - 30, -70, 5], [a[0] - 14, 30, 4.4], [a[0] - 4, 84, 5], [b[0], b[1] + 2, 1], c + [0, 0, 4], b, a]], 1.25, slot="Copper", sides=9, every=4, seed=1)
    d, e = moved(m, [[-48, 0, -23], [-58, 1, -24]])
    rc.bars(k, [[d, e, e + [-5, 6, -14], e + [2, 9, -30]]], 1.25, slot="Copper", sides=9, every=4, seed=1)
    turned(k.rod((-51, 0, 23), (-47, 0, 23), 2.2, "Steel", 6), m)
    return k


@model
def TornFrame():
    """A window frame of aluminium that holds on by one corner, with teeth of glass."""
    k, r = s.Kit("TornFrame", 36), np.random.default_rng(36)
    k.use("Alu", "concrete_wall_007", tile=130, tint=(.42, .42, .43), roughness=.6, normal_strength=.2)
    k.plain("Rubber", "#141516", .7)
    k.plain("Steel", "#6f7375", .45, .8)
    w, h = 62.0, 84.0
    m = lay([("x", 13), ("y", 15), ("z", -10)], (10, 30, -118))
    bent = lambda p: np.asarray(p, float) + [0, 9 * math.sin(p[2] / h * 1.4) * (p[0] / w), 0] + np.array([8, 0, 0]) * max(0, 1 - abs(p[2] + 24) / 40) * (p[0] < 0)
    ring = [(-w, 0, -h), (w, 0, -h), (w, 0, h), (-w, 0, h)]
    box = [(-3, -4), (3, -4), (3, 4), (-3, 4), (-3, -4)]
    for a, b in zip(ring, ring[1:] + ring[:1]):
        path = [bent(np.array(a) + (np.array(b) - a) * f) for f in np.linspace(-.02, 1.02, 9)]
        turned(s.sweep(k, [(q * .95, o) for o, q in box], [tuple(p) for p in path], "Alu", up=(0, 1, 0)), m)
    path = [bent((-w + 2 * w * f, 0, -h * .30)) for f in np.linspace(0, .62, 7)]
    turned(s.sweep(k, [(q * .7, o * .8) for o, q in box], [tuple(p + [0, 0, -14 * i * i / 36]) for i, p in enumerate(path)], "Alu", up=(0, 1, 0)), m)
    for side, at, wide, long, lean in ((0, .16, .30, 26, .3), (0, .72, .22, 58, -.5), (1, .20, .16, 14, .6), (1, .88, .10, 34, -.9), (2, .10, .24, 47, .8), (2, .46, .12, 11, 0), (3, .12, .26, 38, -.2), (3, .60, .08, 9, .4)):
        # Shards that still sit in the rubber: cracks run on from the frame, so their sides are long and slightly bent.
        a, b = np.array(ring[side], float), np.array(ring[(side + 1) % 4], float)
        inward, along = -(a + b) / 2 / np.linalg.norm((a + b) / 2), (b - a) / np.linalg.norm(b - a)
        size, rows = wide * np.linalg.norm(b - a), []
        for f in np.linspace(0, 1, 6):
            mid, half = a + (b - a) * at + inward * (3.4 + long * f) + along * size * lean * f ** 1.3, size * .5 * max(1 - f ** 1.5, .02)
            rows.append([bent(mid - along * half * r.uniform(.8, 1.15)), bent(mid + along * half * r.uniform(.8, 1.15))])
        t.sheet(k, moved(m, np.array(rows).reshape(-1, 3)).reshape(-1, 2, 3), .6, "Glass")
    top = moved(m, [bent((w * .86, 0, h))])[0]
    k.box((top[0] - 5, top[1] - 34, -26.5), (top[0] + 5, top[1] + 5, -25), "Steel", bevel=.2)
    k.box((top[0] - 4, top[1] - .6, top[2] - 3), (top[0] + 4, top[1] + .6, -25), "Steel", bevel=.2)
    return k


@model
def TornColumn():
    """The end of a column of 50 x 50 with its cage of bars. The origin is the middle of its foot, on the floor."""
    k, r = t.concrete(s.Kit("TornColumn", 37)), np.random.default_rng(37)
    ways = r.uniform(0, 6.3, 2)

    def broken(x, y, z):
        lean = 78 + 24 * (x * math.cos(ways[0]) + y * math.sin(ways[0])) / 25 + 10 * np.abs(x * math.sin(ways[1]) + y * math.cos(ways[1])) / 12 - 7
        return (z - lean) * .72

    p = rc.Piece((-25, -25, 0), (25, 25, 150), step=.85, seed=37)
    p.solve(broken, lambda x, y, z: np.maximum(np.maximum(np.abs(x) - 25, np.abs(y) - 25), -z), rough=1.5, spall=5.5, stone=1, facet=15)
    p.put(k, 13000)
    cage = [(x, y) for x in (-19, 0, 19) for y in (-19, 0, 19) if x or y]
    runs, lean = [], r.normal(0, .16, 2)
    for x, y in cage:
        n, long = 8, r.uniform(105, 158)
        f = np.linspace(0, 1, n)[:, None]
        way = np.array([lean[0] + x * .004 + r.normal(0, .07), lean[1] + y * .004 + r.normal(0, .07)])
        runs.append(np.concatenate([np.array([[x, y, 40.0]]), np.concatenate([np.array([[x, y]]) + way * 100 * f ** 2.1, 60 + (long - 60) * f - 14 * f ** 3 * r.random()], 1)]))
    rad = [1.25] * len(runs)
    for z in (62, 82, 102, 121):  # stirrups, the upper ones slid and opened
        up = max(z - 80, 0) / 40
        at = [np.array([np.interp(z + r.normal(0, 3) * up, runs[i][:, 2], runs[i][:, a]) for a in (0, 1)]) for i in (0, 2, 7, 5)]
        loop = [np.append(c * 1.09, z + r.normal(0, 4.5) * up) for c in at]
        loop = loop + [loop[0] + [0, 0, 1.6]] if up < .8 else loop[:3] + [loop[2] + [12, 16, -7]]
        fine = [loop[0]]
        for a, b in zip(loop, loop[1:]):
            fine += [a + (b - a) * q for q in (.08, .5, .92)]
        runs.append(fine), rad.append(.55)
    rc.bars(k, runs, rad, sides=8, every=3.4, seed=37)
    q = r.uniform(-1, 1, (26, 2)) * 62
    q = q[(np.abs(q) > 27).any(1)]
    t.crumbs(k, np.column_stack([q, np.zeros(len(q))]), np.clip(r.lognormal(1.5, .6, len(q)), 2, 16), 37, .15)
    return k

@model
def TornColumnBurst():
    """A column of 50 x 50 from floor to ceiling, 335 cm, that was crushed in one zone at chest height: its cover burst off, the core
    crumbled, and the bars bulge but still run through. Above and below it stands in line. The origin is the middle of its foot."""
    k, r = t.concrete(s.Kit("TornColumnBurst", 38)), np.random.default_rng(38)
    k.credit = {"title": "TornColumnBurst", "author": "Peak", "licence": "none granted", "source": "Tools/assets/street/towers_torn_hang.py",
                "changes": "Own work, with the CC0 texture concrete_wall_007 from polyhaven.com."}
    high, middle = 335.0, 152.0

    def broken(x, y, z):
        d = z - middle - .55 * x + .25 * y  # it sheared a little on the slant
        side = 9 * np.sin(np.arctan2(y, x) * 2 + 1)  # the cover is gone further on two sides
        return np.sqrt(x * x + y * y) - (14 + 34 * np.clip((np.abs(d) - 15 - side) / 34, 0, 1.6) ** 1.25)

    def slot(x, y, z):
        w = 3.5 * np.sin(z * .11) + 2.0 * np.sin(z * .31 + 1)
        out = np.full(np.broadcast_shapes(x.shape, y.shape, z.shape), -9.0)
        deep = np.maximum(np.abs(x), np.abs(y)) - 21.5
        for at, lo, hi in ((x - 7 - w, 205, 292), (y + 6 - w, 28, 105), (x + 9 + w * .7, 48, 105)):
            out = np.maximum(out, np.minimum(np.minimum(.8 - np.abs(at), deep), np.minimum(z - lo, hi - z) * .05))
        return out

    p = rc.Piece((-25, -25, 0), (25, 25, high), step=.9, seed=38)
    p.solve(broken, lambda x, y, z: np.maximum(np.maximum(np.abs(x) - 25, np.abs(y) - 25), np.maximum(-z, z - high)), rough=1.7, spall=4.5, stone=1, facet=11, skin=slot)
    p.put(k, 20000)
    runs, rad, cage = [], [], [(x, y) for x in (-20, 0, 20) for y in (-20, 0, 20) if x or y]
    for x, y in cage:
        z, out = np.linspace(66, 238, 15), r.uniform(7, 13)
        push, d = np.array([x, y]) / math.hypot(x, y), (z - middle - r.uniform(-7, 7)) / 25
        runs.append(np.column_stack([np.array([x, y]) + push * (out * np.exp(-d * d))[:, None] + r.normal(0, .35, (15, 2)), z]))
        rad.append(1.35)
    for z in (92, 116, 141, 163, 187, 211):  # ties: tight at the ends, sprung open in the middle
        at = [np.array([np.interp(z, runs[i][:, 2], runs[i][:, a]) for a in (0, 1)]) for i in (0, 2, 7, 5)]
        loop = [np.append(c * 1.05, z + r.normal(0, 3.0)) for c in at]
        loop = loop + [loop[0] + [0, 0, 1.6]] if not 120 < z < 180 else loop + [loop[3] + [-9, -17, -6]]
        fine = [loop[0]]
        for a, b in zip(loop, loop[1:]):
            fine += [a + (b - a) * q for q in (.08, .5, .92)]
        runs.append(fine), rad.append(.6)
    rc.bars(k, runs, rad, sides=8, every=4, seed=38)
    q = r.normal(0, 34, (90, 2))
    q = q[(np.abs(q) > 27).any(1)]
    t.crumbs(k, np.column_stack([q, np.zeros(len(q))]), np.clip(r.lognormal(1.7, .6, len(q)), 2, 17), 38, .15)
    return k


@model
def TornEmbers():
    """What a fire on the floor feeds on: charred boards over a flat bed of ash with coals in it, about 90 cm across."""
    k, r = s.Kit("TornEmbers", 39), np.random.default_rng(39)
    k.credit = {"title": "TornEmbers", "author": "Peak", "licence": "none granted", "source": "Tools/assets/street/towers_torn_hang.py", "changes": "Own work."}
    k.plain("Char", "#15110e", .93)
    k.plain("Ash", "#3b3733", 1.0)
    k.plain("Coal", "#2a0d05", .9, glow=(1.5, .22, .02))
    a, b = np.meshgrid(np.linspace(0, 2 * np.pi, 61), np.linspace(0, 1, 13))
    far = 46 * (1 + .30 * rc.noise(np.stack([np.cos(a) * 40, np.sin(a) * 40, a * 0], -1), 26, 5, 3))
    x, y = np.cos(a) * far * b, np.sin(a) * far * b
    z = 5.5 * (1 - b ** 1.7) + 1.6 * rc.noise(np.stack([x, y, x * 0], -1), 7, 6, 3) * (1 - b ** 6)
    t.sheet(k, np.stack([x, y, np.maximum(z, .1)], -1), .2, "Ash")
    for slot, count, big in (("Coal", 26, 3.2), ("Char", 60, 4.2)):
        for _ in range(count):
            c, e = np.clip(r.normal(0, 14 if slot == "Coal" else 19, 2), -36, 36), r.uniform(.3, 1, 3) * big
            v = r.normal(size=(16, 3))  # a lump with corners
            v = v / np.linalg.norm(v, axis=1, keepdims=True) * e + [*c, 4.5 * max(0, 1 - np.hypot(*c) / 46) + e[2] * .4]
            f = ConvexHull(v).simplices
            out = np.einsum("ij,ij->i", rc.normals(v, f), v[f[:, 0]] - v.mean(0)) < 0
            f[out] = f[out][:, ::-1]
            rc.solid(k, v, f, np.zeros(len(f), int), [slot], v[f][:, :, :2] / 40)
    for i in range(9):  # boards, burnt thin towards the middle
        long, wide = r.uniform(26, 62), r.uniform(3, 6.5)
        u, v = np.meshgrid(np.linspace(0, 1, 12), np.linspace(-1, 1, 5))
        q = np.stack([u * long, u * 0, v * 9 + i * 7], -1)
        thin = wide * (1 - .55 * (1 - u) ** 2) * (1 + .25 * rc.noise(q, 6, 50 + i, 2))
        up = .7 * rc.noise(q, 5, 70 + i, 3)
        m = lay([("y", r.uniform(2, 15)), ("z", r.uniform(0, 360))], (*r.normal(0, 13, 2), 6 + r.uniform(0, 5)))
        g = np.stack([(u - .5) * long, v * thin, up], -1)
        t.sheet(k, np.maximum(moved(m, g.reshape(-1, 3)).reshape(g.shape), [-99, -99, 1.0]), r.uniform(1.6, 3), "Char")
    return k


@model
def TornMonitor():
    """A screen that went over the edge and hangs on its cable. The origin is on the floor its desk stands on."""
    k = s.Kit("TornMonitor", 41)
    k.plain("Case", "#1d1e20", .45)
    k.plain("Screen", "#050607", .12)
    k.plain("Black", "#121315", .5)
    m = lay([("y", 21), ("x", 14), ("z", -17)], (5, 100, -86))
    turned(k.box((-29, -1.6, -17), (29, 1.6, 17), "Case", bevel=.5, segments=2), m)
    turned(k.box((-28, 1.4, -15.6), (28, 1.9, 16), "Screen", bevel=.1), m)
    turned(k.box((-19, -4.6, -9), (19, -1.2, 10), "Case", bevel=1.4, taper=(.8, .7)), m)
    turned(k.box((-3, -8, -14), (3, -4.4, 4), "Case", bevel=.8), m)
    turned(k.box((-12, -14, -16.6), (12, 6, -15), "Case", bevel=.5), m)
    plug = moved(m, [[-6, -5, -6], [-6, -8, -7], [-5, -12, 4]])
    rc.bars(k, [[[24, -78, 1], [6, -40, .8], [-7, 0, 1.2], [-4, 60, 2.6], [-1, 91, 2.4], [-1, 97, -7], [plug[2][0], 97, -50], plug[2], plug[1], plug[0]],
                [[30, -60, .7], [14, -20, .7], [6, 40, 2.4], [8, 90, 2.4], [9, 96, -8], [15, 98, -48], [11, 104, -118]]], [.42, .30], slot="Black", sides=7, every=3.5, seed=1)
    k.box((9, 102.6, -122), (13, 105.4, -117), "Black", bevel=.4)
    return k


def page(kit, r, at, yaw, size=(21.6, 27.9), slot="Paper", curl=1.0, which=None):
    """One sheet of paper lying on the floor: a corner or a side stands up, print from the picture of eight pages."""
    u, v = np.meshgrid(np.linspace(0, 1, 6), np.linspace(0, 1, 7))
    w, n = r.uniform(0, 6.3), r.integers(8) if which is None else which
    d = np.clip((u - .5) * math.cos(w) + (v - .5) * math.sin(w), 0, 1) * 1.7
    z = curl * (9 * d ** 2 * r.random() + 1.2 * np.sin(u * 4 + w) * r.random() ** 2) + .10
    p = moved(lay([("z", yaw)], at), np.stack([(u - .5) * size[0], (v - .5) * size[1], z - z.min()], -1).reshape(-1, 3)).reshape(*u.shape, 3)
    uv = np.stack([(n % 4 + .02 + u * .96) / 4, 1 - (n // 4 + .02 + (1 - v) * .96) / 2], -1)
    t.sheet(kit, p, .06, slot, uv=uv, shift=False)


def papers(kit):
    p = s.BUILT / "Street" / "TornPictures"
    kit.own("Paper", {"color": p / "paper_color.jpg"}, tile=60, roughness=.9)
    return kit


@model
def TornPapers():
    """Office paper over about 3 x 2 m of floor, some of it in small drifts."""
    k, r = papers(s.Kit("TornPapers", 42)), np.random.default_rng(42)
    k.plain("Folder", "#a98a55", .8)
    drift = r.uniform(-1, 1, (4, 2)) * [110, 62]
    for i in range(58):
        c = drift[r.integers(4)] + r.normal(0, 24, 2) if i % 3 else r.uniform(-1, 1, 2) * [150, 92]
        page(k, r, (c[0], c[1], .15 + (i % 7) * .22), r.uniform(0, 360))
    for i in range(4):
        x, y = r.uniform(-1, 1, 2) * [105, 60]
        page(k, r, (x, y, .3 + i * .1), r.uniform(0, 360), (24, 30), "Folder", .5)
    return k


@model
def TornBinders():
    """Files that fell off a shelf: some lie, one stands open, paper between them."""
    k, r = papers(s.Kit("TornBinders", 43)), np.random.default_rng(43)
    for slot, colour in (("Blue", "#23364f"), ("Dark", "#26272a"), ("Rust", "#6d2f22"), ("Label", "#b9b5a8")):
        k.plain(slot, colour, .55)
    k.plain("Steel", "#8b8d8c", .35, .85)
    lie = [((0, 0, 0), 12, 0), ((30, 9, 0), -34, 0), ((8, 6, 7.4), 58, 0), ((-36, -8, 0), 100, 0), ((-24, 26, 0), 24, 78), ((52, -20, 0), 5, 0)]
    for i, (at, yaw, tip) in enumerate(lie):
        slot, high = ("Blue", "Dark", "Rust")[i % 3], 7.2
        m = lay([("x", tip), ("z", yaw)], (at[0], at[1], at[2] + (14 * math.sin(math.radians(tip)) if tip else 0)))
        turned(k.box((-14.5, -16, 0), (14.5, 16, .35), slot, bevel=.08), m)
        turned(k.box((-14.5, -16, high - .35), (14.5 - 2 * (i % 2), 16, high), slot, bevel=.08), m)
        turned(k.box((-14.8, -16, 0), (-14.4, 16, high), slot, bevel=.08), m)
        turned(k.box((-14.95, -11, 1.4), (-14.8, 3, high - 1.4), "Label", bevel=0), m)
        turned(k.box((-13.4, -14.8, .6), (8.5, 13.2, high - .35 - r.uniform(.3, 2.5)), "Label", bevel=.1), m)
        turned(k.lathe((-14.9, 9, high / 2), [(1.1, -.3), (1.1, .3), (1.5, .3), (1.5, -.3), (1.1, -.3)], "Steel", 12, "x"), m)
    for i in range(16):
        c = r.normal(0, 1, 2) * [42, 26]
        page(k, r, (c[0], c[1], .15 + .2 * (i % 4)), r.uniform(0, 360))
    return k


if __name__ == "__main__":
    t.main(MODELS)
