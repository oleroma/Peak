"""Closes the fingers of the bare hand around what the gun offers and gives the angles for Core/PersonData.h.

Everything here is in the game's frame of a HandHold: x forward along the gun, y right, z up.
"""
import numpy as np
from scipy.optimize import least_squares
from scipy.spatial.transform import Rotation

from human import BONES, FINGERS, INDEX, flip, unit


def pillar(p, centre, half, axes, top=None):
    """Signed distance to a bar with rounded corners. axes are the two directions across it."""
    q = np.abs(p[:, axes] - centre) - (np.array(half) - min(half) * .85)
    out = np.linalg.norm(np.maximum(q, 0), axis=1) + np.minimum(q.max(1), 0) - min(half) * .85
    if top is not None:
        # The receiver above the grip.
        r = np.abs(p - [0, 0, top + 3]) - [7, 1.55, 3]
        out = np.minimum(out, np.linalg.norm(np.maximum(r, 0), axis=1) + np.minimum(r.max(1), 0))
    return out


# The grips as measured on the real guns: the five of Assets/manifest/weapons.json agree within a few millimetres.
# steady keeps the wrist where it starts: behind a pistol, or its forearm crosses the view of whoever aims.
SHAPES = {
    "RifleGrip": dict(side=1, solid=lambda p: pillar(p, [1.6, 0], [2.35, 1.5], [0, 1], 4.6), wrist=[-7.4, 1.2, -2.6], fingers=[.88, .42, .12], palm=[.4, -1, 0], trigger=[5.0, .1, 3.3], thumb=[2.6, -2.5, 3.2], tips=[None, [2.7, -2.1, .9], [2.6, -2.1, -1.0], [2.0, -2.1, -2.8]]),
    "PistolGrip": dict(side=1, solid=lambda p: pillar(p, [-.7, 0], [2.6, 1.5], [0, 1], 4.4), steady=4, wrist=[-9.4, 1.2, -2.4], fingers=[.95, .20, .12], palm=[.2, -1, 0], trigger=[3.4, .1, 3.2], thumb=[2.2, -2.5, 3.9], tips=[None, [.6, -2.1, 1.0], [.5, -2.1, -.9], [-.2, -2.1, -2.6]]),
    "Cradle": dict(side=0, solid=lambda p: pillar(p, [0, 0], [2.5, 2.8], [1, 2]), wrist=[-6.0, -6.6, -6.2], fingers=[.50, .84, .22], palm=[0, -.2, 1], trigger=None, thumb=[6.6, -2.9, .9], thumb_reach=([-55, -10, 0, 0, -45], [28, 45, 50, 45, 45]), tips=[[3.8, 3.1, 1.2], [1.8, 3.1, 1.6], [-.2, 3.1, 1.4], [-2.1, 3.1, .6]]),
    "PistolSupport": dict(side=0, solid=lambda p: pillar(p, [-.2, .1], [3.1, 2.6], [0, 1]), steady=4, wrist=[-6.6, -5.4, -1.8], fingers=[.90, .12, -.34], palm=[.1, 1, 0], shift=[-.2, .8, -.3], trigger=None, thumb=[5.0, -3.0, 3.0], tips=[[2.6, 3.3, .6], [2.4, 3.3, -1.2], [2.0, 3.3, -3.0], [1.2, 3.3, -4.7]]),
    "StockGrip": dict(side=1, solid=lambda p: pillar(p, [0, 0], [2.0, 1.5], [0, 1]), wrist=[-8.4, 1.4, -3.2], fingers=[.88, .42, .12], palm=[.4, -1, 0], trigger=[6.0, .1, 3.7], thumb=[.8, 2.3, 4.6], tips=[None, [.9, -2.1, .9], [.8, -2.1, -1.0], [.2, -2.1, -2.8]]),
    "Magazine": dict(side=0, solid=lambda p: pillar(p, [0, 0], [3.1, 1.3], [0, 1]), wrist=[-8.8, -1.4, -1.2], fingers=[.88, -.42, .05], palm=[.4, 1, 0], trigger=None, thumb=[-.6, 2.2, 3.0], tips=[[1.2, 2.0, 2.4], [1.2, 2.0, .6], [1.1, 2.0, -1.3], [.5, 2.0, -3.1]]),
}
# Between two fingers and the thumb nothing closes, so this one is made by hand: a shell along x, its base at 0.
SHELL = (np.array([[0, 0, -1, -10.6], [-1, 0, 0, -2.4], [0, 1, 0, -7.4], [0, 0, 0, 1]], float),
         np.array([[-10, 25, 30, 25, 0], [-2, 28, 12, 8, 0], [2, 28, 14, 8, 0], [2, 48, 62, 36, 0], [4, 52, 62, 36, 0]], float))
RELAXED = np.array([[-6, 8, 10, 14, 0], [-6, 14, 22, 12, 0], [-2, 20, 26, 14, 0], [2, 24, 28, 15, 0], [4, 26, 28, 15, 0]], float)


class Hand:
    """The skin of one hand with its bones, in the game's frame."""

    def __init__(self, rig, points, weights, bind, side):
        letter = ("Left", "Right")[side]
        names = [letter + "Hand"] + [f"{letter}{f}{i}" for f in FINGERS for i in (1, 2, 3)]
        columns = [INDEX[n] for n in names]
        w = weights[:, columns]
        keep = w.sum(1) > .5
        self.rig, self.side = rig, side
        self.w = w[keep] / w[keep].sum(1, keepdims=True)
        self.p = points[keep] * [1, -1, 1]
        self.inverse = np.linalg.inv(np.stack([flip(bind[c]) for c in columns]))
        self.homogeneous = np.concatenate([self.p, np.ones((len(self.p), 1))], 1)
        # Points on the skin of the palm side, one for each joint of each finger.
        inward = 1.0 if side == 0 else -1.0
        self.pads = []
        for b in range(1, 16):
            local = self.homogeneous @ self.inverse[b].T
            own = np.where(self.w[:, b] > .6)[0]
            length = -local[own, 2].min()
            mid = own[np.abs(local[own, 2] + (.45 if b % 3 else .5) * length) < length * .35]
            face = local[mid, 1] * inward - np.abs(local[mid, 0]) * .8
            self.pads.append(mid[np.argsort(face)[-4:]])
        local = self.homogeneous @ self.inverse[0].T
        own = np.where((self.w[:, 0] > .8) & (local[:, 2] < -3) & (local[:, 1] * inward > .4))[0]
        self.palm = own
        self.tips = [np.where(self.w[:, 3 * f + 3] > .9)[0] for f in range(5)]

    def bones(self, wrist, angles):
        return np.concatenate([wrist[None], self.rig.fingers(self.side, wrist, angles)])

    def skin(self, wrist, angles):
        m = np.einsum("bij,bjk->bik", self.bones(wrist, angles), self.inverse)
        return np.einsum("nb,bij,nj->ni", self.w, m[:, :3, :], self.homogeneous)


def start(spec):
    z = -unit(spec["fingers"])
    toward = unit(np.array(spec["palm"], float) - z * (np.dot(spec["palm"], z)))
    y = toward if spec["side"] == 0 else -toward
    m = np.eye(4)
    m[:3, 0], m[:3, 1], m[:3, 2], m[:3, 3] = np.cross(y, z), y, z, spec["wrist"]
    return m


def close(hand, spec):
    first = start(spec)
    natural = np.array([[0, 10, 15, 20, 0], [0, 50, 65, 40, 0], [0, 55, 68, 42, 0], [0, 58, 68, 42, 0], [0, 58, 64, 40, 0]], float)
    if spec["trigger"]:
        natural[1] = [0, 22, 24, 12, 0]
    scale = np.array([20, 25, 25, 25, 25], float)

    def unpack(v):
        m = first.copy()
        m[:3, 3] += v[:3]
        m[:3, :3] = m[:3, :3] @ Rotation.from_rotvec(v[3:6] * .35).as_matrix()
        return m, natural + v[6:].reshape(5, 5) * scale

    def cost(v):
        wrist, angles = unpack(v)
        p = hand.skin(wrist, angles)
        d = spec["solid"](p)
        out = [2.2 * np.minimum(d - .02, 0)]
        for f in range(5):
            for i in range(3):
                pad = hand.pads[3 * f + i]
                weight = .25 if i == 0 else .5
                if f == 1 and spec["trigger"]:
                    weight = 0.0
                if f == 0:
                    weight *= .7
                out.append([weight * np.clip(d[pad].mean(), -1, 3)])
        out.append(.35 * np.clip(d[hand.palm][:: max(1, len(hand.palm) // 24)], 0, 1.0))
        # Neighbouring fingers lie side by side.
        middle = [p[np.concatenate([hand.pads[3 * f + 1], hand.pads[3 * f + 2]])].reshape(2, -1, 3).mean(1) for f in range(5)]
        for f in range(1 + bool(spec["trigger"]), 4):
            out.append(.8 * (np.linalg.norm(middle[f] - middle[f + 1], axis=1) - 1.75))
        if spec["trigger"]:
            out.append(1.2 * (p[hand.pads[5]].mean(0) - spec["trigger"]))
        out.append(.9 * (p[hand.pads[2]].mean(0) - spec["thumb"]))
        for f, tip in enumerate(spec["tips"], 1):
            if tip:
                out.append([.5, .5, .5] * (p[hand.pads[3 * f + 2]].mean(0) - tip))
        out.append(.45 * spec.get("steady", 1) * v[:3])
        out.append(.9 * spec.get("steady", 1) * v[3:6])
        a = v[6:].reshape(5, 5)
        out += [.12 * a[:, 0] * 2, .7 * a[:, 1], .5 * a[:, 2], .12 * a[:, 3], .5 * a[1:, 4], .3 * a[:1, 4]]
        # Neighbours bend alike.
        out.append(.7 * (a[2:4, 1:4] - a[3:5, 1:4]).ravel())
        if not spec["trigger"]:
            out.append(.7 * (a[1, 1:4] - a[2, 1:4]))
        # The last joint cannot bend on its own, and none bends backwards.
        out.append(.05 * (angles[1:, 3] - .62 * angles[1:, 2]))
        return np.concatenate([np.ravel(o) for o in out])

    # How far joints go: spread, three bends, twist.
    low, high = np.tile([-16.0, 0, 2, 0, -5], (5, 1)), np.tile([12.0, 88, 98, 58, 5], (5, 1))
    low[0], high[0] = spec.get("thumb_reach", ([-28, -12, -8, -14, -35], [28, 45, 50, 65, 35]))
    reach = [3.0] * 3 + [1.4] * 3
    bounds = [np.concatenate([np.multiply(sign, reach), ((limit - natural) / scale).ravel()]) for sign, limit in ((-1, low), (1, high))]
    found = least_squares(cost, np.zeros(31), max_nfev=80, bounds=bounds)
    wrist, angles = unpack(found.x)
    d = spec["solid"](hand.skin(wrist, angles))
    return wrist, angles, d


def all_hands(rig, points, weights, bind):
    """Shape to (wrist, angles), ready for rig.write_data."""
    hands = [Hand(rig, points, weights, bind, side) for side in (0, 1)]
    out = {"Relaxed": (np.eye(4), RELAXED), "Shell": SHELL}
    for name, spec in SHAPES.items():
        wrist, angles, d = close(hands[spec["side"]], spec)
        print(f"{name}: skin reaches {max(-d.min(), 0) * 10:.1f} mm into the grip, wrist at {wrist[:3, 3].round(1)}")
        print(angles.round(0))
        wrist[:3, 3] += spec.get("shift", 0)
        out[name] = (wrist, angles)
    return out
