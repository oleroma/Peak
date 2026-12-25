"""Cedar's window frames as solids that can break: what fell off the tower, what hangs from it, and what is left standing.

    v = Broken("RubbleFrameLeg", seed=5, away=[plane((60, 15, 80), (1, 0, .4))])      everything on that side of the plane is gone
    v.put(kit, 24000)

A frame has its place as in build_towers_cedar.py. It is a shell: ribs round the edge as deep as the frame, a panel of 12 cm below the
window, hollow behind that. Cast faces wear the picture of the whole frames, breaks that of fresh concrete, and bars stick out.
"""
import numpy as np

import rubble_concrete as rc
from towers_cedar_pictures import FIELD, FOLD, FRONT, OUT as PICTURES, RIM, ROUND  # noqa: F401

LOW, HIGH, JOINT = -25.0, 335.0, .8
WINDOW = (20.0, 90.0, 185.0, 305.0)
DEEP = 15.0  # how far the field leans back at its foot
f32 = np.float32


def cast(x, y, z):
    """Distance to what the mould made, negative inside."""
    d = np.maximum(np.maximum(np.abs(x - 100) - 100 + JOINT, np.abs(z - (LOW + HIGH) / 2) - (HIGH - LOW) / 2 + JOINT), np.maximum(y - FRONT, .4 - y))
    # The opening widens towards the front, and its corners become rounder.
    t = np.clip(y / FRONT, -.05, 1.05)
    x0, z0, x1, z1 = (a + (b - a) * t for a, b in zip((WINDOW[0] + .7, WINDOW[1] + .5, WINDOW[2] - .7, WINDOW[3] - .7), RIM))
    r = .4 + (ROUND - .4) * np.clip(t, 0, 1) ** .85
    qx, qz = np.abs(x - (x0 + x1) / 2) - (x1 - x0) / 2 + r, np.abs(z - (z0 + z1) / 2) - (z1 - z0) / 2 + r
    hole = np.hypot(np.maximum(qx, 0), np.maximum(qz, 0)) + np.minimum(np.maximum(qx, qz), 0) - r
    d = np.maximum(d, -hole * .93)
    # The field below it leans back; behind it and above the head the casting is hollow.
    slope = DEEP / (FIELD[3] - LOW)
    face = FRONT - np.maximum(FIELD[3] - z, 0) * slope
    side = np.maximum(FIELD[0] - x, x - FIELD[2]) + np.clip((FRONT - y) * .15, 0, 2)
    d = np.maximum(d, -np.maximum(side, (face - y) / np.hypot(1, slope)))
    hollow = np.maximum(np.maximum(18 - x, x - 182), np.maximum(np.maximum(-12 - z, z - 58), y - face + 12))
    return np.maximum(d, -hollow)


def plane(at, way):
    """Everything beyond a plane is gone: distance to it, for `away`."""
    w = np.asarray(way, float) / np.linalg.norm(way)
    return lambda x, y, z: (x - at[0]) * w[0] + (y - at[1]) * w[1] + (z - at[2]) * w[2]


def both(*parts):
    """Gone is only what lies beyond all of these planes: a corner."""
    return lambda x, y, z: np.minimum.reduce([p(x, y, z) for p in parts])


def unfolded(p, n):
    """Places in the picture of the frame, 0 to 1. p: (triangles, 3, 3), n: their normals. See unfold in build_towers_cedar.py."""
    x, y, z = p[..., 0], p[..., 1], p[..., 2]
    a, b, hx, hz = (RIM[0] + RIM[2]) / 2, (RIM[1] + RIM[3]) / 2, (RIM[2] - RIM[0]) / 2, (RIM[3] - RIM[1]) / 2
    middle = p.mean(1)
    sx, sz = np.sign(x - a), np.sign(z - b)
    qx, qz = np.abs(x - a) - hx + ROUND, np.abs(z - b) - hz + ROUND
    far = np.maximum(np.hypot(qx, qz), 1e-6)
    round_, across = (qx > 0) & (qz > 0), qx > qz
    px = np.where(round_, a + sx * (hx - ROUND + qx / far * ROUND), np.where(across, a + sx * hx, x))
    pz = np.where(round_, b + sz * (hz - ROUND + qz / far * ROUND), np.where(across, z, b + sz * hz))
    ix = np.where(round_, -sx * qx / far, np.where(across, -sx, 0))
    iz = np.where(round_, -sz * qz / far, np.where(across, 0, -sz))
    deep = (FRONT - y)
    within = ((np.abs(middle[:, 0] - a) < 90.5) & (np.abs(middle[:, 2] - b) < 130.5) & (middle[:, 1] < FRONT - .3) & (n[:, 1] > -.5))[:, None]
    back = (n[:, 1] < -.5)[:, None]
    up, aside = (np.abs(n[:, 2]) > .72)[:, None], (np.abs(n[:, 0]) > .72)[:, None]
    u = np.where(within, px + ix * deep * FOLD, np.where(back, 36 + x * .64, np.where(aside & ~up, x - np.sign(n[:, :1]) * deep * .6, x)))
    v = np.where(within, pz + iz * deep * FOLD, np.where(back, 100 + (z - LOW) * .53, np.where(up, np.where(n[:, 2:] > 0, HIGH + deep * .9, LOW - deep * .9), z)))
    return np.stack([u / 200, (v - LOW) / 360], -1)


# The cage of bars: two in every upright rib, three across the head, five across the panel and uprights in it.
CAGE = [((x, y, LOW + 4), (x, y, HIGH - 4)) for x in (6, 194) for y in (8, 23)] + [((4, y, z), (196, y, z)) for z, y in ((328, 8), (328, 23), (76, 9), (58, 20), (30, 20), (4, 15), (-18, 11))]
CAGE += [((x, 16, LOW + 4), (x, 20, 60)) for x in (30, 58, 86, 114, 142, 170)]


class Broken:
    def __init__(self, seed, away, step=1.0, mirror=False, rough=.7, lo=(0, 0, LOW), hi=(200, FRONT, HIGH), bars=(14, 60)):
        self.seed, self.mirror, self.away = seed, mirror, away
        gone = lambda x, y, z: np.maximum.reduce([w(x, y, z) for w in away])
        self.piece = rc.Piece(lo, hi, step, seed)
        self.piece.solve(gone, cast, rough=rough, spall=3.4, stone=.7, facet=17, bumps=.4)
        self.gone, self.long = gone, bars

    def runs(self):
        """Bars that stick out where the casting broke."""
        r, out = np.random.default_rng(self.seed + 9), []
        for a, b in CAGE:
            a, b = np.array(a, float), np.array(b, float)
            t = np.linspace(0, 1, max(int(np.linalg.norm(b - a) / 2), 2))
            p = a + (b - a) * t[:, None]
            lost = np.asarray(self.gone(p[:, 0], p[:, 1], p[:, 2])) > 0
            for i in np.nonzero(lost[1:] != lost[:-1])[0]:
                if r.random() < .8:
                    way = (b - a) if lost[i + 1] else (a - b)
                    start = p[i] - way / np.linalg.norm(way) * 4
                    out.append(rc.bend(start, way, float(r.uniform(*self.long)), r, droop=r.uniform(-.25, .4), wild=.55))
        return out

    def put(self, kit, count, turn=None, bars=True, centred=False):
        """Adds it to the kit. `turn`: a matrix that brings it into its place, in cm of the layout."""
        self.piece.thin(count)
        v, f, flat = self.piece.v, self.piece.f, self.piece.flat(.8)
        n = rc.normals(v, f)
        uv = unfolded(v[f], n)
        # Breaks are laid on from the side they look to.
        side = np.abs(rc.around(v, f, n)).argmax(1)
        rows = np.arange(len(f))
        ua, va = np.array([1, 0, 0])[side], np.array([2, 2, 1])[side]
        broken = np.stack([v[f][rows[:, None], np.arange(3)[None], ua[:, None]], v[f][rows[:, None], np.arange(3)[None], va[:, None]]], -1) / 140
        uv = np.where(flat[:, None, None], uv, broken)
        runs = self.runs() if bars else []
        if self.mirror:
            v, f, uv = v * [-1, 1, 1] + [200, 0, 0], f[:, ::-1], uv[:, ::-1]
            runs = [q * [-1, 1, 1] + [200, 0, 0] for q in runs]
        if turn is not None:
            m = np.array(turn, float)
            v, runs = v @ m[:3, :3].T + m[:3, 3], [q @ m[:3, :3].T + m[:3, 3] for q in runs]
        if centred:  # its middle over the origin, its lowest concrete at z = 0
            shift = np.array([*(v.min(0) + v.max(0))[:2] / 2, v[:, 2].min()])
            v, runs = v - shift, [q - shift for q in runs]
        rc.solid(kit, v, f, np.where(flat, 0, 1), ["Precast", "Break"], uv)
        if runs:
            rc.bars(kit, runs, radius=.7, sides=7, seed=self.seed)
        return v


def lying(face_up=True):
    """Lays a frame down flat, its long side along x."""
    m = np.eye(4)
    m[:3, :3] = np.array([[0, 0, -1], [1, 0, 0], [0, -1, 0]] if not face_up else [[0, 0, 1], [1, 0, 0], [0, 1, 0]], float)
    return m
