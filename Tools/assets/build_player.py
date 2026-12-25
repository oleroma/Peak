"""Builds what the player sees of themselves: gloved hands and sleeves from a finished pair of first-person arms, legs and boots
from the tactical suit, all on the game's skeleton.

    pip install bpy numpy scipy pillow
    python Tools/assets/build_player.py --sources DIR [--out DIR]

DIR has fps_arms.glb and soldier_tac.glb, see SOURCES here and in build_guards.py. fps_arms.glb is packed with meshopt in its
repository and keeps two pictures beside it; unpack it with gltf-transform (dequantize, no meshopt) first. Without --out the
result replaces Assets/Built/People/PlayerArms and its entry in the manifest.
"""
import argparse
import hashlib
import json
import pathlib
import struct
import sys

import numpy as np
from PIL import Image
from scipy import ndimage, sparse
from scipy.sparse import csgraph

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "Tools" / "assets"), str(ROOT / "Tools" / "assets" / "people")]
import adopt
import build_guards as guards
import glb
import paint as c
import rig
from human import BONES, FINGERS, INDEX, SIDES, four, frame, smooth, unit

SOURCES = {
    "arms": ("fps_arms.glb", "Fps arms", "DJMaesen", "CC-BY-4.0", "https://sketchfab.com/3d-models/fps-arms-9452ce4cddde4110a4fd73e555a8e412",
             guards.RAW + "MoLing14725/Magdump/e5d9ed85f7f51c31ef45c10db2840def8f88d8c8/public/assets/models/fp/m4a1.glb"),
    # The arms come with the skeleton and the grips of another set.
    "rig": ("fps_arms.glb", "FPS AK-74m animations", "ccransh", "CC-BY-4.0", "https://sketchfab.com/3d-models/fps-ak-74m-animations-94be8385c402474cacd39bc096c6ca14",
            guards.RAW + "MoLing14725/Magdump/e5d9ed85f7f51c31ef45c10db2840def8f88d8c8/public/assets/models/fp/m4a1.glb"),
    "tac": guards.SOURCES["tac"],
}
# Their joints of one arm. The first of each finger is inside the palm.
CHAINS = {"Index": (4, 5, 6, 7), "Middle": (8, 9, 10, 11), "Ring": (12, 13, 14, 15), "Pinky": (16, 17, 18, 19)}
SIZE = 2048
GIRTH, PALM_FLATTER = {f: .95 for f in FINGERS}, .34


class Arms:
    """The pair of arms as they were sculpted, both holding something. Points of a seam are kept apart, weld says which belong together."""

    def __init__(self, path):
        raw = path.read_bytes()
        size = struct.unpack("<I", raw[12:16])[0]
        s = self.source = adopt.Source.__new__(adopt.Source)
        s.doc, s.blob = json.loads(raw[20:20 + size]), raw[28 + size:]
        nodes = s.doc["nodes"]
        node = next(n for n in nodes if n.get("name") == "FPArms")
        skin, p = s.doc["skins"][node["skin"]], s.doc["meshes"][node["mesh"]]["primitives"][0]
        a = p["attributes"]
        self.turn = turn = lambda v: np.stack([-v[..., 2], -v[..., 0], v[..., 1]], -1).astype(float)
        inverse = s.read(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float)
        names = [nodes[j]["name"] for j in skin["joints"]]
        joints = {n: turn(np.linalg.inv(m)[:3, 3]) for n, m in zip(names, inverse)}
        points, uv = turn(s.read(a["POSITION"])), s.read(a["TEXCOORD_0"]).astype(float) * [1, -1] + [0, 1]
        share, which = s.read(a["WEIGHTS_0"]).astype(float), s.read(a["JOINTS_0"])
        whole = np.zeros((len(points), len(names)))
        np.add.at(whole, (np.arange(len(points))[:, None], which), share)
        tris = s.read(p["indices"]).reshape(-1, 3).astype(int)
        self.sides = {}
        for side in SIDES:
            letter = side[0]
            bones = {"Arm_" + letter: "upperarm", "UpArm_" + letter: "upperarm", "Forearm_" + letter: "lowerarm", "Hand_" + letter: "hand",
                     **{f"BoneTwist_0{i}.{letter}": "lowerarm" for i in (1, 2, 3)}}
            at = {"shoulder": joints["UpArm_" + letter], "elbow": joints["Forearm_" + letter], "wrist": joints["Hand_" + letter]}
            chains = {**CHAINS, "Thumb": (None, 20, 21, 22)}
            for f, numbers in chains.items():
                if numbers[0]:
                    bones[f"Bone_{letter}.{numbers[0]:03}"] = "hand"
                for i, n in enumerate(numbers[1:], 1):
                    bones[f"Bone_{letter}.{n:03}"] = f"{f.lower()}_0{i}"
                    at[f"{f}{i}"] = joints[f"Bone_{letter}.{n:03}"]
                at[f + "4"] = joints[f"Bone_{letter}.{numbers[-1]:03}_end"]
            known = sorted(set(bones.values()))
            w = np.zeros((len(points), len(known)))
            for i, n in enumerate(names):
                if n in bones:
                    w[:, known.index(bones[n])] += whole[:, i]
            mine = w.sum(1) > .5
            new = np.cumsum(mine) - 1
            t = new[tris[mine[tris].all(1)]]
            part = dict(points=points[mine], uv=uv[mine], weights=w[mine] / w[mine].sum(1, keepdims=True), names=known, tris=t, joints=at)
            part["panel"] = sewn_panels(part)
            finer(part, .055, 29)
            finer(part, .075, 29)
            part["same"] = weld(part["points"])  # from here on the two sides of a seam may part by a hair
            self.sides[side] = part


def weld(points):
    return np.unique(np.round(points / (np.ptp(points, 0).max() * 1e-5)).astype(np.int64), axis=0, return_inverse=True)[1].ravel()


def welded_normals(points, tris, where=None):
    where = weld(points) if where is None else where
    n = np.zeros((where.max() + 1, 3))
    v = points[tris]
    flat = np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0])
    for k in range(3):
        np.add.at(n, where[tris[:, k]], flat)
    return unit(n)[where]


def finer(part, bulge, scale):
    """Splits the edges that cut a curve short by more than bulge cm, and the long ones where the knuckles get their shells. The new
    points lie on the curve that the normals describe. Unlike decimation this keeps the seams of the pattern where they are."""
    p, t, same = part["points"], part["tris"], weld(part["points"])
    lift = welded_normals(p, t)
    e = np.sort(np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]), 1)
    e, back = np.unique(e, axis=0, return_inverse=True)
    back = back.ravel().reshape(3, -1).T
    a, b = e.T
    middle = (p[a] + p[b]) / 2
    onto = lambda i: middle - lift[i] * ((middle - p[i]) * lift[i]).sum(1, keepdims=True)
    curved = (onto(a) + onto(b)) / 2 - middle
    curved = np.where((lift[a] * lift[b]).sum(1, keepdims=True) > .2, curved, 0)
    u, v = part["uv"][a, 0], 1 - part["uv"][a, 1]
    shell = (part["panel"][a] == BACK) & (u > .61) & (v > .24)
    wanted = (np.linalg.norm(curved, axis=1) * scale > bulge) | (shell & (np.linalg.norm(p[a] - p[b], axis=1) * scale > .42))
    key = np.unique(np.sort(np.stack([same[a], same[b]], 1), 1), axis=0, return_inverse=True)[1].ravel()
    wanted = np.bincount(key, wanted)[key] > 0  # on both sides of a seam
    number = np.full(len(e), -1)
    number[wanted] = len(p) + np.arange(wanted.sum())
    a, b = a[wanted], b[wanted]
    tris = []
    for corner, side in zip(t.tolist(), number[back].tolist()):
        cut = [k >= 0 for k in side]
        n = sum(cut)
        if n == 0:
            tris.append(corner)
        elif n == 3:
            (x, y, z), (q, r, w) = corner, side
            tris += [(x, q, w), (q, y, r), (w, r, z), (q, r, w)]
        else:
            k = cut.index(True) if n == 1 else (cut.index(False) + 1) % 3  # with two, they are k and the next
            x, y, z = (corner[(k + i) % 3] for i in range(3))
            q, r = side[k], side[(k + 1) % 3]
            tris += [(x, q, z), (q, y, z)] if n == 1 else [(q, y, r), (x, q, r), (x, r, z)]
    part["points"] = np.concatenate([p, middle[wanted] + .8 * curved[wanted]])
    for k in ("uv", "weights"):
        part[k] = np.concatenate([part[k], (part[k][a] + part[k][b]) / 2])
    part["panel"], part["tris"] = np.concatenate([part["panel"], part["panel"][a]]), np.array(tris)


def turn_about(q, origin, axis, angle):
    d = q - origin
    a = np.asarray(angle)[:, None]
    return origin + d * np.cos(a) + np.cross(axis, d) * np.sin(a) + axis * (d @ axis)[:, None] * (1 - np.cos(a))


class Fit:
    """Puts one of the arms where the game has the bones, in any pose. girth: how thick each finger becomes."""

    def __init__(self, part, side, bones, girth, sleeve):
        self.part, self.side, self.girth, self.sleeve = part, side, girth, sleeve
        self.pose = dict(zip(BONES, bones))
        up, low = self.directions(self.pose)
        self.hinge = self.pose[side + "Forearm"][:3, :3].T @ unit(np.cross(up, low))
        # The hand of the source as a frame: from the knuckles to the wrist, and across.
        j = part["joints"]
        knuckles = [j[f + "1"] for f in FINGERS[1:]]
        self.hand = self.frame_of(knuckles, j["wrist"])
        ours = [self.pose[f"{side}{f}1"][:3, 3] for f in FINGERS[1:]]
        self.grow = np.linalg.norm(np.mean(ours, 0) - self.pose[side + "Hand"][:3, 3]) / np.linalg.norm(np.mean(knuckles, 0) - j["wrist"])

        # Which way the back of the hand looks in that frame.
        self.back = np.sign(self.frame_of(ours, self.pose[side + "Hand"][:3, 3])[:3, 1] @ self.pose[side + "Hand"][:3, 1]) * (1 if side == "Left" else -1)

    def directions(self, at):
        m = at[self.side + "UpperArm"]
        elbow, shoulder, wrist = m[:3, 3], (m @ [0, 0, 26.0, 1])[:3], at[self.side + "Hand"][:3, 3]
        return unit(elbow - shoulder), unit(wrist - elbow)

    @staticmethod
    def frame_of(knuckles, root):
        up = unit(root - np.mean(knuckles, 0))
        y = unit(np.cross(up, unit(knuckles[0] - knuckles[3])))
        return frame(root, np.cross(y, up), y, up)

    def place(self, bones):
        at, side, j, p = dict(zip(BONES, bones)), self.side, self.part["joints"], self.part["points"]
        out = np.zeros_like(p)
        up, low = self.directions(at)
        elbow, wrist, shoulder = at[side + "UpperArm"][:3, 3], at[side + "Hand"][:3, 3], (at[side + "UpperArm"] @ [0, 0, 26.0, 1])[:3]
        hinge = at[side + "Forearm"][:3, :3] @ self.hinge
        j_up, j_low = unit(j["elbow"] - j["shoulder"]), unit(j["wrist"] - j["elbow"])
        j_hinge = unit(np.cross(j_up, j_low))
        knuckles = [at[f"{side}{f}1"][:3, 3] for f in FINGERS[1:]]
        new = self.frame_of(knuckles, wrist)
        hand = new @ np.diag([self.grow, self.grow, self.grow, 1]) @ np.linalg.inv(self.hand)

        def limb(low_, high, low2, high2, h, h2):
            """From the joint nearer to the hand upwards. The first centimetres keep their shape, the rest takes up the difference."""
            a, b = unit(high - low_), unit(high2 - low2)
            h, h2 = unit(h - a * (h @ a)), unit(h2 - b * (h2 @ b))
            length, wanted, d = np.linalg.norm(high - low_), np.linalg.norm(high2 - low2), p - low_
            s = d @ a / length  # 0 at the low joint, 1 at the high one
            start = min(self.grow * length * 1.12, wanted)
            s = np.where((s > 0) & (s < 1), s * start + s * s * (wanted - start), np.where(s <= 0, s * start, wanted + (s - 1) * (2 * wanted - start)))
            k = self.sleeve
            return low2 + b * s[:, None] + k * (h2 * (d @ h)[:, None] + np.cross(b, h2) * (d @ np.cross(a, h))[:, None])

        for i, name in enumerate(self.part["names"]):
            w = self.part["weights"][:, i:i + 1]
            if name == "hand":
                # Their palm is fuller than what the game's grips were made for.
                deep = (p - self.hand[:3, 3]) @ self.hand[:3, 1] * self.back
                thin = p + np.outer(np.maximum(-deep, 0) * self.back * PALM_FLATTER, self.hand[:3, 1])
                q = thin @ hand[:3, :3].T + hand[:3, 3]
            elif name == "upperarm":
                q = limb(j["elbow"], j["shoulder"], elbow, shoulder, j_hinge, hinge)
            elif name == "lowerarm":
                q = limb(j["wrist"], j["elbow"], wrist, elbow, j_hinge, hinge)
                # The forearm turns about itself until its end fits the hand.
                axis = unit(elbow - wrist)
                a = unit(j["elbow"] - j["wrist"])
                h, h2 = unit(j_hinge - a * (j_hinge @ a)), unit(hinge - axis * (hinge @ axis))
                x = self.hand[:3, 0]
                x = h2 * (x @ h) + np.cross(axis, h2) * (x @ np.cross(a, h))
                x, y = (unit(v - axis * (v @ axis)) for v in (x, new[:3, 0]))
                angle = np.arctan2(np.cross(x, y) @ axis, x @ y)
                q = turn_about(q, wrist, axis, angle * np.clip(1 - (q - wrist) @ axis / np.linalg.norm(elbow - wrist), 0, 1))
            else:
                f, k = name[:-3].capitalize(), int(name[-1])
                points = [j[f"{f}{n}"] for n in (1, 2, 3, 4)]
                if f == "Thumb":
                    across = unit(np.cross(points[1] - points[0], points[3] - points[1]))
                else:  # the finger's own hinge, where it bends enough to show one
                    across = self.hand[:3, 0] * .35
                    for n in (0, 1):
                        v = np.cross(unit(points[n + 1] - points[n]), unit(points[n + 2] - points[n + 1]))
                        across = across + v * np.sign(v @ self.hand[:3, 0])
                    across = unit(across)
                z = unit(points[k - 1] - points[k])
                x = unit(across - z * (across @ z))
                target = at[f"{side}{f}{k}"]
                x = x if f != "Thumb" else x * self.thumb_sign(points)
                old = frame(points[k - 1], x, np.cross(z, x), z)
                length = np.linalg.norm(at[f"{side}{f}{k + 1}"][:3, 3] - target[:3, 3]) / np.linalg.norm(points[k] - points[k - 1]) if k < 3 else self.grow
                g = self.grow * self.girth.get(f, 1)
                m = target @ np.diag([g, g, np.clip(length, .7 * self.grow, 1.4 * self.grow), 1]) @ np.linalg.inv(old)
                q = p @ m[:3, :3].T + m[:3, 3]
            out += q * w
        return out

    def thumb_sign(self, points):
        """As adopt.py has it: the back of the thumb is on the side of the back of the hand."""
        h, z = unit(np.cross(points[1] - points[0], points[3] - points[1])), unit(points[0] - points[1])
        return -1.0 if np.cross(z, h) @ self.hand[:3, 1] < 0 else 1.0

    def bind(self, bind):
        """The points in the bind pose, chosen so that the game's own bending brings them back to where place() has them in the pose."""
        body = adopt.Adopted.__new__(adopt.Adopted)
        body.bind = dict(zip(BONES, bind))
        letter = self.side[0].lower()
        weights = np.nan_to_num(body.weights_of(dict(names=[f"{n}_{letter}" for n in self.part["names"]], weights=self.part["weights"]), self.place(bind)))
        there, here = self.place([self.pose[b] for b in BONES]), self.place(bind)
        moves = np.stack([self.pose[n] @ np.linalg.inv(m) for n, m in zip(BONES, bind)])
        m = np.einsum("nb,bij->nij", weights, moves)
        least = np.linalg.svd(m[:, :3, :3], compute_uv=False)[:, -1]
        back = np.einsum("nij,nj->ni", np.linalg.inv(m[:, :3, :3] + np.eye(3) * 1e-6), there - m[:, :3, 3])
        sure = smooth((least - .45) / .3)[:, None]
        return back * sure + here * (1 - sure), weights


# ---------------------------------------------------------------- what the points know about themselves

BACK, PALM, FINGER, SLEEVE, CUFF = range(5)


# In texels of the picture, for each finger the line between its back and its palm side, from the root to the tip.
SPLITS = {"Thumb": ((965, 0), (940, 60), (885, 125), (842, 190), (838, 340)), "Index": ((262, 380), (262, 470), (270, 560), (283, 750)), "Middle": ((760, 320), (715, 400), (710, 520), (700, 670)),
          "Ring": ((405, 70), (362, 135), (345, 260), (338, 390)), "Pinky": ((1737, 880), (1745, 960), (1757, 1050), (1765, 1150))}
# The strip around the wrist: its upper and lower edge at some places along it.
STRIP = np.array([(.17, .941, .997), (.22, .932, .991), (.27, .927, .990), (.32, .925, .987), (.38, .920, .982), (.43, .920, .977), (.48, .923, .984), (.53, .932, .991), (.58, .948, .994)])


def sewn_panels(part):
    """Which piece of the pattern each point belongs to, told by where that piece lies in the picture. The few thin triangles
    between two pieces, which reach right across the picture, get one place in it."""
    t, uv = part["tris"], part["uv"]

    def guess(uv):
        u, v = uv[:, 0], 1 - uv[:, 1]
        out = np.full(len(uv), FINGER)
        out[(u < .675) & (v > .33) & (v < .93) & (u + v < 1.35)] = SLEEVE
        out[((u < .32) & (v < .365)) | ((u < .53) & (v < .32))] = FINGER
        out[(u > .478) & (v < .43) & ((u > .54) | (v > .11))] = BACK
        out[(u > .62) & (v > .56) & (u + v > 1.33)] = PALM
        out[(u < .6) & (v > .955)] = CUFF
        return out

    kind = guess(uv)
    fair = np.max(np.ptp(uv[t], 1), 1) < .05
    e = np.concatenate([t[fair][:, [0, 1]], t[fair][:, [1, 2]]])
    _, same = np.unique(np.concatenate([weld(part["points"])[:, None], np.round(uv * 4096).astype(int)], 1), axis=0, return_inverse=True)
    e, m = same.ravel()[e], same.max() + 1
    chart = csgraph.connected_components(sparse.coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), (m, m)), directed=False)[1][same.ravel()]
    for k in np.unique(chart):
        s = chart == k
        if s.sum() > 6:
            kind[s] = np.bincount(kind[s], minlength=5).argmax()
    mixed = np.where((np.ptp(kind[t], 1) > 0) | (np.max(np.ptp(uv[t], 1), 1) > .12))[0]
    start = len(uv)
    for k in ("points", "weights"):
        part[k] = np.concatenate([part[k], part[k][t[mixed].ravel()]])
    part["uv"] = np.concatenate([uv, np.repeat(uv[t[mixed, 0]], 3, 0) + np.tile([[0, 0], [1e-4, 0], [0, 1e-4]], (len(mixed), 1))])
    kind = np.concatenate([kind, np.repeat(kind[t[mixed, 0]], 3)])
    t[mixed] = start + np.arange(3 * len(mixed)).reshape(-1, 3)
    return kind


def strap(uv):
    """Distance in cm to the band around the wrist and to its loose end, which lies on top of it."""
    u, v = uv[..., 0], 1 - uv[..., 1]
    top, bottom = np.interp(u, STRIP[:, 0], STRIP[:, 1]), np.interp(u, STRIP[:, 0], STRIP[:, 2])
    down, along = ((v - top) / (bottom - top) - .52) * 3.4, u * SIZE / 37
    return np.abs(down) - 1.0, rounded(along - .285 * SIZE / 37, down, 2.3, .88, .45), down, along


def about(part, side, points, weights, normals, bind):
    """In cm, the same for both hands: across (towards the thumb), out of the back, along (to the elbow), measured from the knuckles'
    row for the hand; the same for the finger a point belongs to; how much it faces backwards."""
    at = dict(zip(BONES, bind))
    out = 1 if side == "Left" else -1
    hand = at[side + "Hand"]
    x = hand[:3, 0]
    knuckles = np.array([at[f"{side}{f}1"][:3, 3] for f in FINGERS[1:]])
    x = x * np.sign((knuckles[0] - knuckles[3]) @ x)
    y, z = hand[:3, 1] * out, hand[:3, 2]
    local = (points - hand[:3, 3]) @ np.stack([x, y, z], 1)
    rows = (knuckles - hand[:3, 3]) @ np.stack([x, y, z], 1)
    facing = (normals @ y) * weights[:, [INDEX[side + b] for b in ("Hand", "Forearm", "ForearmTwist")]].sum(1)
    finger, which = np.zeros((len(points), 3)), np.zeros(len(points))
    best = np.full(len(points), .3)
    for k, f in enumerate(FINGERS):
        for i in (1, 2, 3):
            m, w = at[f"{side}{f}{i}"], weights[:, INDEX[f"{side}{f}{i}"]]
            facing += (normals @ m[:3, 1]) * out * w
            chosen = w > best
            q = (points - m[:3, 3]) @ m[:3, :3] * [1, out, 1]
            finger[chosen], which[chosen], best[chosen] = q[chosen], k * 10 + i, w[chosen]
    return dict(local=local, rows=rows, facing=facing, finger=finger, which=which)


def rounded(a, b, half_a, half_b, corner):
    """Signed distance to a rectangle with round corners, less than nothing inside."""
    qa, qb = np.abs(a) - half_a + corner, np.abs(b) - half_b + corner
    return np.hypot(np.maximum(qa, 0), np.maximum(qb, 0)) + np.minimum(np.maximum(qa, qb), 0) - corner


def pads(f):
    """Moulded panels: distance to the plate under all knuckles, to the four shells on it and to the ribs of the fingers."""
    across, along = f["local"][..., 0], f["local"][..., 2]
    away = f["facing"] < .15
    shells = np.full(across.shape, 9.0)
    for k, (u, _, z) in enumerate(f["rows"]):
        shells = np.minimum(shells, rounded(across - u, along - z - .35, (.78, .84, .80, .70)[k], (1.15, 1.25, 1.2, 1.0)[k], .42))
    middle = f["rows"].mean(0)
    bow = np.interp(across, f["rows"][::-1, 0], f["rows"][::-1, 2])
    plate = rounded(across - middle[0], along - bow - .5, np.ptp(f["rows"][:, 0]) / 2 + 1.05, 1.95, .8)
    ribs = np.full(across.shape, 9.0)
    for k in range(1, 5):
        on = np.round(f["which"]) == k * 10 + 1
        length = 2.6 if k < 4 else 1.9
        ribs = np.where(on, rounded(f["finger"][..., 0], f["finger"][..., 2] + length, .52, .62, .25), ribs)
    return [np.where(away, 9.0, d) for d in (plate, shells, ribs)]


def swell(d, height, edge):
    """How high a moulded piece stands d cm from its rim."""
    return height * smooth(-d / edge + .15)


def relief(f):
    """What changes the outline itself, cm."""
    plate, shells, ribs = pads(f)
    return swell(plate, .07, .25) + swell(shells, .20, .40) + swell(ribs, .05, .25)


# ---------------------------------------------------------------- pictures

SLEEVE_BLUE, KNIT, COYOTE, RUBBER = (.038, .045, .055), (.0205, .0215, .0235), (.092, .077, .057), (.0125, .013, .0145)


def ripstop(x, y, square, per_cm):
    """guards.ripstop for a cloth that lies unevenly in the picture: x and y in cm."""
    thread = max(.11, 3 / per_cm)
    line = np.maximum(*(np.exp(-((v / square - np.round(v / square)) * square / max(.045, .8 / per_cm)) ** 2) for v in (x, y)))
    return .006 * (.5 + .5 * np.sin(2 * np.pi * (x + y) / thread)) + .012 * line


def painted(arms, part, f, panel, bind_points):
    """Colour, normal and shade, roughness, metal of the arms. Both use the same picture, mirrored."""
    source, tris, uv = arms.source, part["tris"], part["uv"]
    read = lambda kind: np.asarray(source.image(0, kind).convert("RGB").resize((SIZE, SIZE), Image.LANCZOS), np.float32) / 255
    own = c.to_linear(read("color")).astype(np.float32)
    normal, orm = c.unpack(read("normal")), read("orm")
    values = np.concatenate([bind_points, f["local"], f["finger"], f["facing"][:, None], f["which"][:, None], np.eye(5)[panel], np.ones((len(uv), 1))], 1)
    drawn, mask = c.raster(uv, tris, values, SIZE)
    drawn = c.spread(drawn, mask)
    place, g = drawn[..., :3], dict(local=drawn[..., 3:6], finger=drawn[..., 6:9], facing=drawn[..., 9], which=drawn[..., 10], rows=f["rows"])
    kind = drawn[..., 11:16]
    back, palm, finger, sleeve, cuff = (kind[..., i] > .5 for i in range(5))
    # Texels per cm, for each piece of the pattern.
    v, q = bind_points[tris], uv[tris] * SIZE
    area = np.linalg.norm(np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0]), axis=1)
    a, b = q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]
    flat = np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0])
    dense = [(flat[panel[tris[:, 0]] == k].sum() / area[panel[tris[:, 0]] == k].sum()) ** .5 for k in range(5)]
    per_cm = (kind * np.float32(dense)).sum(-1)
    soft = lambda m, s=.8: ndimage.gaussian_filter(m.astype(np.float32), s)

    light = c.luminance(own)
    # Fine marks and folds of the original, without its large blotches.
    wide = np.exp(ndimage.gaussian_filter(np.log(light + .002), 60))
    marks = np.clip((light + .002) / wide, .3, 2.6)
    rng = np.random.default_rng(7)
    grain = lambda s: (lambda n: n / n.std())(ndimage.gaussian_filter(rng.normal(size=(SIZE, SIZE)).astype(np.float32), s))
    big, small, tiny = c.clouds(place, 13, 41) - .5, c.clouds(place, 2.4, 43) - .5, c.clouds(place, .7, 45) - .5

    y, x = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32)
    leather = palm.copy()
    for name, line in SPLITS.items():
        k, line = FINGERS.index(name), np.array(line)
        near = finger & (x > line[:, 0].min() - 330) & (x < line[:, 0].max() + 330) & (y > line[0, 1] - 60) & (y < line[-1, 1] + 60) & (np.round(g["which"]) // 10 == k)
        over = x - np.interp(y, line[:, 1], line[:, 0])
        leather |= near & ((over < 0) if name == "Thumb" else (over > 0))
    leather = soft(leather, .8)
    knit = 1 - leather
    colour = np.float32(KNIT) * (marks ** .55)[..., None]
    colour = colour * (1 - leather[..., None]) + np.float32(COYOTE) * (marks ** .75)[..., None] * leather[..., None]
    # Stretch cloth of the back: ribs of tiny v's.
    step = 5.0
    ribs = np.sin(2 * np.pi * (x + np.abs(((y / step) % 2) - 1) * step * .5) / step) * .5 + .5
    height = .0035 * ribs * knit
    # Pores and wrinkles of synthetic leather.
    pores = grain(1.1) * .5 + grain(2.4) * .5
    height += (.0022 * np.minimum(pores, .6)) * leather
    colour *= (1 + knit * .30 * (ribs - .5) + leather * .05 * pores)[..., None]
    rough = .86 * knit + (.60 - .05 * pores * .4) * leather

    # Cuff of the glove: ribbed elastic with a strap of webbing around it, and the tab that closes it.
    w = soft(cuff, 1.0)
    colour = colour * (1 - w[..., None]) + np.float32((.020, .021, .023)) * (marks ** .5)[..., None] * w[..., None]

    band, tab, down, along = strap(np.stack([(x + .5) / SIZE, 1 - (y + .5) / SIZE], -1))
    band, tab = np.where(cuff, band, 9.0), np.where(cuff, tab, 9.0)
    webbing, end = smooth(-band / .03 + .5), smooth(-tab / .03 + .5)
    cords = np.cos(2 * np.pi * down / .16) * np.where(np.cos(2 * np.pi * along / .22) > 0, 1, .6)
    colour = colour * (1 - webbing[..., None]) + np.float32((.034, .035, .037)) * (1 + .22 * cords + .5 * small)[..., None] * webbing[..., None]
    sewn = np.exp(-((tab + .17) / .03) ** 2) + np.exp(-(((along - .285 * SIZE / 37 + 1.1) / .03) ** 2)) * (tab < -.17)
    dashes = smooth((np.sin(2 * np.pi * (down + along) / .28) + .4) / .3)
    colour = colour * (1 - end[..., None]) + np.float32((.017, .0175, .019)) * (1 + .10 * pores + .5 * small)[..., None] * end[..., None]
    colour += np.float32((.05, .047, .042)) * (sewn * dashes * end)[..., None]
    height = height + .006 * cords * webbing * (1 - end)
    rough = rough * (1 - end) + .70 * end

    # Sleeve.
    cloth = soft(sleeve, .8)
    # The sleeve is stretched towards the shoulder, so its threads are counted in cm along the arm.
    m = panel == SLEEVE
    rows = np.linspace(.36, .90, 28)
    length = [np.median(f["local"][m & (np.abs(1 - uv[:, 1] - r) < .015), 2]) for r in rows]
    length = np.polyval(np.polyfit(rows, length, 3), y / SIZE)
    weave = ripstop(x / dense[SLEEVE], length, .50, dense[SLEEVE])
    tone = np.clip(1 + (marks - 1) * .62, .4, 1.9) * (1 + 14 * (weave - weave.mean()))
    dyed = np.float32(SLEEVE_BLUE) * tone[..., None] * (1 + .45 * big + .35 * small)[..., None]
    fade = smooth((c.clouds(place, 5, 47) - .55) / .25) * .5 + smooth((marks - 1.15) / .6) * .5
    dyed += np.float32([.016, .016, .015]) * fade[..., None]
    # Its hem: folded over, sewn twice, rubbed along the edge.
    last = np.where((sleeve & mask).any(0), SIZE - 1 - np.argmax((sleeve & mask)[::-1], 0), 0).astype(np.float32)
    up = (last - y) / dense[SLEEVE]
    hem = smooth((1.75 - up) / .06) * cloth
    seams = np.exp(-((up - 1.60) / .026) ** 2) + np.exp(-((up - 1.42) / .026) ** 2) + np.exp(-((up - .22) / .026) ** 2)
    threads = smooth((np.sin(2 * np.pi * x / dense[SLEEVE] / .20) + .5) / .3)
    dyed *= (1 - .10 * hem - .35 * np.exp(-((up - 1.80) / .06) ** 2))[..., None]
    dyed += np.float32((.022, .024, .027)) * (seams * threads)[..., None] + np.float32((.030, .031, .033)) * (np.exp(-(up / .10) ** 2) * (.4 + small + .5))[..., None]
    colour = colour * (1 - cloth[..., None]) + dyed * cloth[..., None]
    height = height * (1 - cloth) + (.70 * weave + .035 * hem - .020 * seams * (1 - threads)) * cloth
    rough = rough * (1 - cloth) + .90 * cloth

    # Moulded pieces.
    plate, shells, fingers = pads(g)
    on = back | finger
    plate, shells, fingers = (np.where(on, d, 9.0) for d in (plate, shells, fingers))
    under, moulded = smooth(-plate / .04 + .5), np.maximum(smooth(-shells / .04 + .5), smooth(-fingers / .04 + .5))
    line = np.exp(-((plate + .16) / .035) ** 2) * (1 - moulded)
    dash = smooth((np.sin(2 * np.pi * (g["local"][..., 0] + g["local"][..., 2]) / .30) + .45) / .3)
    colour = colour * (1 - under[..., None]) + np.float32((.030, .030, .031)) * (1 + .10 * pores)[..., None] * under[..., None]
    rough = rough * (1 - under) + .72 * under
    colour = colour * (1 - .5 * line[..., None]) + np.float32((.075, .070, .060)) * (line * dash)[..., None] * .5
    colour = colour * (1 - moulded[..., None]) + np.float32(RUBBER) * (1 + .5 * small + .06 * pores)[..., None] * moulded[..., None]
    rough = rough * (1 - moulded) + (.50 + .25 * small) * moulded
    worn = smooth((c.clouds(place, 1.1, 53) - .50) / .16) * np.exp(-((np.minimum(shells, fingers) + .30) / .13) ** 2) * moulded
    colour += np.float32([.030, .030, .029]) * worn[..., None]
    rough += .18 * worn
    height = height * (1 - under * .8)
    # Three grooves across each shell, one across each rib.
    across = g["local"][..., 2]
    bow = np.interp(g["local"][..., 0], f["rows"][::-1, 0], f["rows"][::-1, 2])
    groove = sum(np.exp(-((across - bow - .35 - o) / .055) ** 2) for o in (-.42, 0, .42)) * smooth((-shells - .22) / .1)
    form = swell(band, .10, .10) + swell(tab, .07, .10) - .02 * sewn * end + swell(plate, .07, .12) + swell(shells, .20, .22) + swell(fingers, .09, .14) - .05 * groove - .025 * line * (1 - dash) + .02 * line * dash
    for mid in (-.25, 0, .25):
        for k in range(1, 5):
            z = g["finger"][..., 2] + (2.6 if k < 4 else 1.9)
            form -= .035 * np.exp(-((z - mid) / .05) ** 2) * smooth((-fingers - .08) / .08) * (np.round(g["which"]) == k * 10 + 1)
    colour *= (1 - .55 * np.clip(groove, 0, 1))[..., None]

    # Dirt: dust in the folds and on what is rubbed, grime at the finger tips and in the creases of the leather.
    crease = np.clip(1 - marks, 0, 1)
    grime = leather * np.clip(smooth((c.clouds(place, 3.2, 61) - .46) / .22) * .55 + crease * .8, 0, .8)
    colour *= (1 - .55 * grime)[..., None]
    rough += .10 * grime
    shine = leather * smooth((c.clouds(place, 2.0, 63) - .52) / .2)
    rough -= .10 * shine
    dust = np.clip(smooth((c.clouds(place, 6.5, 57) - .50) / .25) * (.6 + .8 * tiny) * (.30 * cloth + .22 * (1 - cloth) * (1 - moulded * .5)), 0, .5)
    colour = colour * (1 - dust[..., None]) + np.float32([.088, .080, .068]) * dust[..., None]
    colour *= (1 + .35 * tiny * (1 - cloth))[..., None]

    # Shade: the original's own folds.
    gain = 1.15 * (1 - under * .85) * (1 - webbing * .8)
    normal = np.stack([normal[..., 0] * gain, normal[..., 1] * gain, normal[..., 2]], -1)
    normal /= np.linalg.norm(normal, axis=-1, keepdims=True)
    normal = c.blend_normals(normal, c.normal_from(height + ndimage.gaussian_filter(form, .7), per_cm))
    rim = np.exp(-((plate - .05) / .10) ** 2) * (1 - under) + np.exp(-((np.minimum(shells, fingers) - .03) / .07) ** 2) * (1 - moulded)
    shade = np.clip(1 - .45 * rim - .5 * crease, .3, 1)
    colour *= (.55 + .45 * shade)[..., None]
    whole = [colour, normal, np.stack([shade, np.clip(rough, .3, 1), np.zeros_like(shade)], -1)]
    return [c.spread(a.astype(np.float32), mask) for a in whole], dict(zip(("back", "palm", "fingers", "sleeve", "cuff"), dense))


# ---------------------------------------------------------------- the whole

# The left and the right edge of the sleeve in the picture: how far down, how far across.
SLEEVE_LEFT, SLEEVE_RIGHT = ((.42, .55, .62, .81, .937), (.012, .037, .071, .091, .141)), ((.425, .616, .725, .828, .93), (.655, .665, .635, .596, .549))


def shoulder(p, uv, w, tris, same, side, bind):
    """The arms of the source stop above the elbow, cut askew. From the elbow on theirs go on as an even sleeve to a round, closed
    shoulder. Its picture is that of the forearm once more, mirrored at the elbow."""
    m = dict(zip(BONES, bind))[side + "UpperArm"]
    into = lambda v: (v - m[:3, 3]) @ m[:3, :3]
    tris = tris[into(p)[:, 2][tris].mean(1) < 1.0]
    after = {}
    known = {(a, b) for t in same[tris].tolist() for a, b in zip(t, t[1:] + t[:1])}
    for t in tris.tolist():
        for a, b in zip(t, t[1:] + t[:1]):
            if (same[b], same[a]) not in known:
                after.setdefault(same[a], []).append((a, b))
    loops = []
    while after:
        first = k = next(iter(after))
        loop = []
        while k in after and (k != first or not loop):
            loop.append(after[k].pop())
            if not after[k]:
                del after[k]
            k = same[loop[-1][1]]
        loops.append(loop)
    loops.sort(key=len)
    edges = np.array(loops.pop())
    small = [(l[0][0], l[i + 1][0], l[i][0]) for l in loops for i in range(1, len(l) - 1)]  # nicks beside the cut
    tris = np.concatenate([tris, np.array(small, int).reshape(-1, 3)])
    # Begin at the seam of the sleeve.
    u = uv[edges][..., 0]
    edges = np.roll(edges, -int(np.abs(u - np.roll(u[:, 1], 1)[:, None])[:, 0].argmax()), 0)
    n, q = len(edges), into(p[edges[:, 0]])
    # Around the round end in even steps, turned so that the cloth does not twist.
    middle = q[:, :2] - q[:, :2].mean(0)
    after, step = np.roll(middle, -1, 0), np.linalg.norm(np.roll(q, -1, 0) - q, axis=1)
    angle = 2 * np.pi * np.sign((middle[:, 0] * after[:, 1] - middle[:, 1] * after[:, 0]).sum()) * (np.cumsum(step) - step) / step.sum()
    turn = np.angle((np.hypot(*middle.T) * np.exp(1j * (np.arctan2(middle[:, 1], middle[:, 0]) - angle))).sum())
    flat = np.stack([np.cos(angle + turn), np.sin(angle + turn)], 1)
    even = np.append(np.cumsum(step) - step, step.sum()) / step.sum()
    even = even if np.polyfit(even[:-1], uv[edges[:, 0], 0], 1)[0] > 0 else 1 - even
    even = np.stack([even[:-1], even[1:]], 1)
    points, uvs, ids, made, start = [p], [uv], [same], [tris], len(p)
    low, before = uv[edges], edges
    side_of = lambda v: (np.interp(v, *SLEEVE_LEFT), np.interp(v, *SLEEVE_RIGHT))
    heights = [(3, 5.0), (6, 5.3), (9, 5.6), (12, 5.7), (15.5, 5.9), (19, 6.1), (23, 6.2), (27, 6.2), (29.5, 5.2), (31, 3.4), (31.8, .1)]
    for k, (z, radius) in enumerate(heights):
        t = smooth((k + 1) / 3)
        fold = 1 + .035 * np.sin(2 * angle + z * .55) * np.sin(z * .9 + angle) * (z < 28)
        ring = np.concatenate([(q[:, :2] * (1 - t) + flat * (radius * fold)[:, None] * t), (q[:, 2] * (1 - t) + z)[:, None]], 1) @ m[:3, :3].T + m[:3, 3]
        v = 1 - low[..., 1]
        a, b = side_of(v)
        across = (low[..., 0] - a) / (b - a) * (1 - t) + even * t
        further = v * (1 - t) + v.mean() * t + min(z, 31) / 31 * (.80 - v.mean())
        a2, b2 = side_of(further)
        place = np.stack([a2 + across * (b2 - a2), 1 - further], -1)
        points.append(np.stack([ring, np.roll(ring, -1, 0)], 1).reshape(-1, 3))
        uvs.append(place.reshape(-1, 2))
        ids.append(np.stack([np.arange(n), (np.arange(n) + 1) % n], 1).ravel() + 10 ** 6 + k * n)
        now = start + np.arange(2 * n).reshape(-1, 2)
        a, b, c1, d = before[:, 0], before[:, 1], now[:, 0], now[:, 1]
        made += [np.stack([b, a, c1], 1), np.stack([b, c1, d], 1)]
        before, start = now, start + 2 * n
    p, uv, same, tris = np.concatenate(points), np.concatenate(uvs), np.concatenate(ids), np.concatenate(made)
    # The new part belongs to the upper arm alone, as Fitted.skin shares it out.
    z = into(p[len(w):])[:, 2] / 26
    t, bent = smooth((1 - z - .05) / .55), .8 * np.exp(-(z * 26 / 4) ** 2)
    more = np.zeros((len(z), len(BONES)))
    for bone, share in (("UpperArm", (1 - t) * (1 - bent)), ("UpperArmTwist", t * (1 - bent)), ("Elbow", bent)):
        more[:, INDEX[side + bone]] = share
    w = np.concatenate([w, more])
    used, tris = np.unique(tris, return_inverse=True)
    p, tris, same = p[used], tris.reshape(-1, 3), np.unique(same[used], return_inverse=True)[1].ravel()
    # Creases that the bent elbow of the source left behind are ironed out.
    e = same[np.concatenate([tris[:, [0, 1]], tris[:, [1, 2]], tris[:, [2, 0]]])]
    n = same.max() + 1
    near = sparse.coo_matrix((np.ones(2 * len(e)), (e.ravel("F"), e[:, ::-1].ravel("F"))), (n, n)).tocsr()
    at = np.stack([np.bincount(same, p[:, k]) / np.bincount(same) for k in range(3)], 1)
    much = .7 * np.exp(-(into(at)[:, 2] / 4.5) ** 2)[:, None]
    for _ in range(12):
        at = at + much * (near @ at / np.asarray(near.sum(1)) - at)
    # And the weights pass evenly from the forearm to the upper arm.
    first = np.unique(same, return_index=True)[1]
    share, much = w[used][first], .9 * np.exp(-(into(at)[:, 2] / 7) ** 2)[:, None]
    for _ in range(30):
        share = share + much * (near @ share / np.asarray(near.sum(1)) - share)
    return at[same], uv[used], four(share)[same], tris, same


def fitted_arm(part, side, pose, bind, girth):
    fit = Fit(part, side, pose, girth, 28.0)
    p, w = fit.bind(bind)
    n = welded_normals(p, part["tris"], part["same"])
    f = about(part, side, p, w, n, bind)
    # Both sides of a seam must rise alike.
    band, tab, _, _ = strap(part["uv"])
    f["relief"] = relief(f) * np.isin(part["panel"], (BACK, FINGER)) * smooth((f["facing"] - .1) / .3) + (part["panel"] == CUFF) * (swell(band, .10, .2) + swell(tab, .07, .2))
    rise, same = f["relief"], part["same"]
    rise = (np.bincount(same, rise) / np.bincount(same))[same]
    return p + n * rise[:, None], w, f


def arms_of(path, bind):
    arms = Arms(path)
    pose, _ = rig.Rig().pose(weapon="M4A1", gait=1, aim=1)
    sections, start, sheets = [], 0, None
    for side in reversed(SIDES):
        part = arms.sides[side]
        p, w, f = fitted_arm(part, side, pose, bind, GIRTH)
        if sheets is None:
            sheets, dense = painted(arms, part, f, part["panel"], p)
        p, uv, w, tris, same = shoulder(p, part["uv"], w, part["tris"], part["same"], side, bind)
        sections.append((p, welded_normals(p, tris, same), uv, w, tris + start))
        start += len(p)
    return tuple(np.concatenate(a) for a in zip(*sections)), sheets, dense


TROUSERS, BOOTS = (.036, .040, .046), (.017, .0165, .016)


def legs_of(folder, bind, counts):
    suit = guards.Soldier(folder, "tac", bind)
    dye = guards.Dye(SIZE, [(guards.everywhere, TROUSERS, .9, .1), (lambda colour, place, part: (place[..., 2] > 101.5) | guards.tanned(colour, place, part) & (place[..., 2] > 90), (.012, .013, .015), .4, 0), (guards.part_is(13), BOOTS, .9, .2)], dust=.22)
    sheets = guards.dyed(suit, 4, [8, 13], dye)
    sections, start = [], 0
    for i, count in counts.items():
        p = suit.parts[i]
        p = guards.fewer(p, count)
        points, uv, w, tris = p["points"], p["uv"], p["weights"], p["tris"]
        if i == 8:
            # A lid for the waist, which the player would look into.
            points[:, 2] = np.minimum(points[:, 2], 103.8)
            high = points[points[:, 2] > 101]
            middle = high.mean(0) * [1, 1, 0] + [0, 0, 104]
            v = points[tris]
            inside = (v[:, :, 2].mean(1) > 95) & ((np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0]) * (v.mean(1) - middle) * [1, 1, 0]).sum(1) < 0)
            tris = tris[~inside]  # the lining, in the colour of a shirt
            way = np.arctan2(*(high - middle)[:, [1, 0]].T)
            far = np.linalg.norm((high - middle)[:, :2], axis=1)
            angles = np.arange(24) * np.pi / 12
            reach = np.array([far[np.abs(np.angle(np.exp(1j * (way - a)))) < .2].max(initial=8.0) for a in angles]) * .99
            rows = w[points[:, 2] > 101]
            lid = np.concatenate([middle + np.stack([np.cos(angles) * reach, np.sin(angles) * reach, np.zeros(24)], 1), [middle + [0, 0, 1.2]]])
            n, dark = len(points), uv[np.argmin(np.linalg.norm(points - [9, -9, 103.5], axis=1))]
            points, uv = np.concatenate([points, lid]), np.concatenate([uv, dark + (lid - middle)[:, :2] * .002])
            near = rows[np.linalg.norm(lid[:24, None] - high[None], axis=2).argmin(1)]
            w = np.concatenate([w, near, near.mean(0, keepdims=True)])  # it leans with the cloth around it
            tris = np.concatenate([tris, [(n + i, n + (i + 1) % 24, n + 24) for i in range(24)]])
        n = welded_normals(points, tris)
        n[:len(p["normals"])] = np.where((n[:len(p["normals"])] * p["normals"]).sum(1, keepdims=True) > .3, p["normals"], n[:len(p["normals"])])
        sections.append((points, n, uv, w, tris + start))
        start += len(points)
    return tuple(np.concatenate(a) for a in zip(*sections)), sheets


def same_bind(path, old):
    """Puts the bytes of the former bind pose back, which going through matrices and back would round."""
    def read(raw):
        size = struct.unpack("<I", raw[12:16])[0]
        doc = json.loads(raw[20:20 + size])
        view = doc["bufferViews"][doc["accessors"][doc["skins"][0]["inverseBindMatrices"]]["bufferView"]]
        return doc, 28 + size + view["byteOffset"], view["byteLength"]
    raw = bytearray(path.read_bytes())
    (doc, at, length), (doc0, at0, length0) = read(raw), read(old)
    a, b = np.frombuffer(bytes(raw[at:at + length]), np.float32), np.frombuffer(old[at0:at0 + length0], np.float32)
    assert length == length0 and np.abs(a - b).max() < 1e-3 and [n["name"] for n in doc["nodes"]] == [n["name"] for n in doc0["nodes"]]
    raw[at:at + length] = old[at0:at0 + length0]
    path.write_bytes(raw)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--sources", type=pathlib.Path, required=True)
    a.add_argument("--out", type=pathlib.Path, help="a folder to try things in; the manifest stays as it is")
    o = a.parse_args()
    built = ROOT / "Assets" / "Built" / "People"
    old, bind = (built / "PlayerArms" / "PlayerArms.glb").read_bytes(), guards.bind_pose()
    out = (o.out or built) / "PlayerArms"
    hands, sheets, dense = arms_of(o.sources / SOURCES["arms"][0], bind)
    legs, trousers = legs_of(o.sources, bind, {8: 4200, 13: 1500})
    sections, files = {"PlayerHands": hands, "PlayerSleeves": legs}, {}
    for material, sheet in (("PlayerHands", sheets), ("PlayerSleeves", trousers)):
        made = files[material] = {kind: out / f"T_{material}_{label}.jpg" for kind, label in (("color", "Color"), ("normal", "Normal"), ("orm", "ORM"))}
        c.save(made["color"], sheet[0], True, 93)
        c.save(made["normal"], c.pack(sheet[1] / np.maximum(np.linalg.norm(sheet[1], axis=-1, keepdims=True), 1e-6)), False, 95)
        c.save(made["orm"], sheet[2], False, 90)
    glb.write(out / "PlayerArms.glb", "PlayerArms", sections, bind)
    same_bind(out / "PlayerArms.glb", old)
    print({k: len(v[4]) for k, v in sections.items()}, "texels per cm", {k: round(float(v), 1) for k, v in dense.items()})
    if o.out:
        return
    built = ROOT / "Assets" / "Built"
    path = lambda f: f.relative_to(built).as_posix()
    sources = [dict(zip(("title", "author", "licence", "source", "taken_from"), v[1:])) for v in SOURCES.values()]
    paths = [out / "PlayerArms.glb"] + [f for m in files.values() for f in m.values()]
    made = {"id": "People/PlayerArms", "kind": "skeletal_mesh", "title": f"The player's arms and legs, with {', '.join(s['title'] for s in sources)}", "author": "; ".join(s["author"] for s in sources),
            "licence": "CC-BY-4.0", "source": sources[0]["source"], "changes": "moved onto the game's skeleton and grips, upper sleeves made anew, knuckle guards, wrist strap, cloth, leather, dirt and wear added, recoloured without marks", "sources": sources,
            "files": [{"path": path(f), "sha256": hashlib.sha256(f.read_bytes()).hexdigest(), "bytes": f.stat().st_size} for f in paths], "main": path(paths[0]),
            "materials": {m: {kind: path(f) for kind, f in v.items()} for m, v in files.items()}, "place": {"scale": 1.0, "yaw_deg": 0, "offset_cm": [0.0, 0.0, 0.0]},
            "triangles": {"whole": sum(len(v[4]) for v in sections.values()), "arms": len(hands[4]), "legs": len(legs[4])}, "lods": [1.0, .4, .1], "max_texture": SIZE}
    manifest = ROOT / "Assets" / "manifest" / "people.json"
    known = json.loads(manifest.read_text(encoding="utf-8"))
    known = [made if e["id"] == made["id"] else e for e in known]
    manifest.write_text(json.dumps(known, indent=1) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
