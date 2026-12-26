"""Builds the armed guards from finished soldiers of other people: moves them onto our skeleton, swaps gear between them,
recolours them and packs their pictures.

    pip install bpy numpy scipy pillow
    python Tools/assets/build_guards.py --sources DIR [--only GuardA ...]

DIR has the files of SOURCES below. swat.glb is packed with meshopt in its repository; unpack it with gltf-transform first.
"""
import argparse
import hashlib
import json
import pathlib
import re
import sys

import numpy as np
from PIL import Image
from scipy import ndimage
from scipy.spatial import cKDTree

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "Tools" / "assets" / "people"))
import adopt
import glb
import paint as c
import wear
from human import BONES, EXTRA, flip, frame, smooth, unit

RAW = "https://raw.githubusercontent.com/"
# name: (file below --sources, title, author, licence, page, where it was taken from)
SOURCES = {
    "tac": ("soldier_tac.glb", "Military tactical suit (LowPolyGameReady)", "DanlyVostok", "CC-BY-4.0", "https://sketchfab.com/3d-models/military-tactical-suit-lowpolygameready-ef698ce36b1545a78ce592dd3db4c7ed",
            RAW + "MoLing14725/Magdump/e5d9ed85f7f51c31ef45c10db2840def8f88d8c8/public/assets/models/characters/soldier_tac.glb"),
    "swat": ("swat.glb", "S.W.A.T. Operator", "SpatialNeglect, with pieces by ErhanMatur, Bzovius, SrGeneroso, shedmon, Albin and Mayess", "CC-BY-4.0", "https://sketchfab.com/3d-models/swat-operator-9e82fabf26194896b5ad4a364d864eab",
             RAW + "nikolajevs/DPILS/0d7a7507b9ee614bcf947fb56ad4a7b58d4390f5/models/Soldier.glb"),
    "forest": ("enemy_soldier.glb", "Forest soldier (outdated)", "buh", "CC-BY-4.0", "https://sketchfab.com/3d-models/forest-soldier-outdated-b265975196394070837366de9a0ddb7c",
               RAW + "nyancat135/operation-nightfall/812c189db099b655a951dedf1ed6135098b67e80/public/assets/chars/enemy_soldier.glb"),
}


def palm_first(tips):
    """The forest soldier's fingers begin inside the palm, and their last joints have names of their own."""
    out = {}
    for side, numbers in tips.items():
        for f, number in zip(("Index", "Middle", "Ring", "Pinky"), numbers):
            for i, name in enumerate((f"{side}Hand{f}1", f"{side}Hand{f}2", f"{side}Hand{f}3", f"Bone.{number:03}")):
                out[name] = f"{f.lower()}_0{i}_{side[0].lower()}"
    return out


def bind_pose():
    """From the model that is in the game."""
    raw = (ROOT / "Assets" / "Built" / "People" / "PlayerArms" / "PlayerArms.glb").read_bytes()
    s = adopt.Source.__new__(adopt.Source)
    import struct
    size = struct.unpack("<I", raw[12:16])[0]
    s.doc, s.blob = json.loads(raw[20:20 + size]), raw[28 + size:]
    order = np.ix_([0, 2, 1, 3], [0, 2, 1, 3])
    out = []
    for m in s.read(s.doc["skins"][0]["inverseBindMatrices"]):
        m = np.linalg.inv(m.reshape(4, 4).T.astype(float))[order]
        m[:3, 3] *= 100
        out.append(flip(m))
    return (out + [frame(at, [1, 0, 0], [0, 1, 0], [0, 0, 1]) for at in EXTRA.values()])[:len(BONES)]


def smoother(points, normals, uv, weights, tris):
    """Every triangle as four, with the new points lifted onto the curve that the normals describe: a sleeve of eight
    sides gets a round outline, and bends in more places."""
    from scipy.spatial import cKDTree
    where = np.unique(np.round(points / (np.ptp(points, 0).max() * 1e-5)).astype(np.int64), axis=0, return_inverse=True)[1].ravel()
    shared = np.zeros((where.max() + 1, 3))
    np.add.at(shared, where, normals)
    lift = unit(shared)[where]  # both sides of a seam must move alike
    edges = np.sort(np.concatenate([tris[:, [0, 1]], tris[:, [1, 2]], tris[:, [2, 0]]]), 1)
    edges, back = np.unique(edges, axis=0, return_inverse=True)
    back = back.ravel().reshape(3, -1).T + len(points)
    a, b = edges.T
    middle = (points[a] + points[b]) / 2
    onto = lambda i: middle - lift[i] * ((middle - points[i]) * lift[i]).sum(1, keepdims=True)
    bent = (lift[a] * lift[b]).sum(1, keepdims=True) > .2
    middle = np.where(bent, middle + .75 * ((onto(a) + onto(b)) / 2 - middle), middle)
    join = lambda v: np.concatenate([v, (v[a] + v[b]) / 2])
    x, y, z = tris.T
    p, q, r = back.T
    more = np.concatenate([np.stack(t, 1) for t in ((x, p, r), (p, y, q), (r, q, z), (p, q, r))])
    return np.concatenate([points, middle]), unit(join(normals)), join(uv), join(weights), more


def fewer(part, count):
    """Simplified to about count triangles; the normals come from the nearest place of the original that faces the same way."""
    from scipy.spatial import cKDTree
    first, where = np.unique(np.round(part["points"] * 200).astype(np.int64), axis=0, return_index=True, return_inverse=True)[1:]
    where = where.ravel()
    faces = where[part["tris"]]
    good = (faces[:, 0] != faces[:, 1]) & (faces[:, 1] != faces[:, 2]) & (faces[:, 2] != faces[:, 0])
    made = wear.reduce(wear.Part("part", part["points"][first], [list(f) for f in faces[good]], part["uv"], [list(t) for t in part["tris"][good]], part["weights"][first]), count)
    p, _, uv, w, tris = glb.corners(made.points, made.faces, made.uvs, made.face_uvs, made.weights, wear.vertex_normals(made))
    flat = np.cross(p[tris[:, 1]] - p[tris[:, 0]], p[tris[:, 2]] - p[tris[:, 0]])
    about = np.zeros_like(p)
    for k in range(3):
        np.add.at(about, tris[:, k], flat)
    about = unit(about)
    far, near = cKDTree(part["points"]).query(p, 8)
    normals = part["normals"][near]
    best = ((normals * about[:, None]).sum(-1) - far / (far.min(1, keepdims=True) + .3) * .15).argmax(1)
    return dict(part, points=p, normals=normals[np.arange(len(p)), best], uv=uv, weights=w, tris=tris)


def trousers(p):
    """Straight, loose legs of cloth for the tactical suit, whose own look like bare calves. Half the depth and width by height."""
    height = [10, 14, 20, 26, 32, 38, 44, 50, 56]
    has = np.array([(4.6, 3.3), (4.8, 3.4), (6.4, 7.2), (7.4, 8.2), (7.3, 8.4), (6.0, 7.6), (7.1, 6.3), (7.2, 6.1), (8.6, 8.6)])
    wants = np.array([(7.0, 6.0), (7.4, 6.4), (7.5, 6.7), (7.6, 6.9), (7.6, 7.1), (7.6, 7.3), (7.4, 6.6), (7.2, 6.3), (8.6, 8.4)])
    middle = np.array([(-1.6, 9.8), (-1.8, 9.7), (-2.2, 10.2), (-1.4, 9.9), (-1.5, 9.5), (-2.3, 9.0), (-.1, 9.3), (1.5, 9.3), (1.4, 11.2)])
    side = np.where(p[:, 1] < 0, -1.0, 1.0)
    at = lambda table, k: np.interp(p[:, 2], height, table[:, k])
    out = p.copy()
    out[:, 0] = at(middle, 0) + (p[:, 0] - at(middle, 0)) * at(wants / has, 0)
    out[:, 1] = side * (at(middle, 1) + (np.abs(p[:, 1]) - at(middle, 1)) * at(wants / has, 1))
    out[:, 2] = np.interp(p[:, 2], [11.5, 22, 200], [7.5, 21, 200])  # the hem falls over the boot
    return np.where((p[:, 2] < 56)[:, None], out, p)


def tac_shape(part, p):
    if part == 8:
        return trousers(p)
    if part in (4, 3):  # the vest reaches down to the belt
        chest = p[:, 2] > (99 if part == 3 else 0)
        p = np.where(chest[:, None], np.stack([p[:, 0], p[:, 1], 151 - (151 - p[:, 2]) * 1.2], 1), p)
    if part == 0:  # the face lies a little behind the mask
        p = (p - [0, 0, 166]) * .985 + [-.15, 0, 166]
    if part == 1:
        p = p - unit(p - [0, 0, 166]) * (.5 * smooth((p[:, 2] - 166) / 2))[:, None]  # and that under the cap
        # The mask is flat from the eyes to the chin: it lies over a nose, sinks in above the lip, and tapers to the jaw.
        hill = lambda y, z, wide, high: np.exp(-((np.abs(p[:, 1]) - y) / wide) ** 2 - ((p[:, 2] - z) / high) ** 2)
        front = smooth((p[:, 0] - 6) / 3) * smooth((p[:, 2] - 152) / 1.5)
        out = 1.0 * hill(0, 161.3, 1.3, 2.0) - .75 * hill(0, 157.6, 3.2, 1.2) + .35 * hill(0, 155.0, 1.8, 1.2) - .9 * hill(4.6, 157.6, 1.9, 2.4)
        p = p + np.stack([out * front, -np.sign(p[:, 1]) * .5 * hill(5.5, 156, 2, 2.5) * front, np.zeros(len(p))], 1)
    return p


def swat_shape(part, p):
    if part != 0:
        return p
    side = np.where(p[:, 1] < 0, -1.0, 1.0)  # his boots are two sizes too small
    return np.stack([(p[:, 0] + 2) * 1.12 - 2, side * (10.8 + (np.abs(p[:, 1]) - 10.8) * 1.08), p[:, 2] * 1.05], 1)


def moved(at, normal, where):
    """Points and normals after where, a function from points to points."""
    new = where(at)
    side = unit(np.cross(normal, np.where(np.abs(normal[:, 2:]) < .9, [[0, 0, 1.0]], [[1.0, 0, 0]])))
    other = np.cross(normal, side)
    return new, unit(np.cross(where(at + side * .05) - new, where(at + other * .05) - new))


def sloped(at, normal, weights, how):
    """Shoulders that hang: the top of the trunk and of the sleeves goes down by how[1] at the distances how[0] from the
    middle, cm, all of it above 146 and nothing under 126. The head and the mask on it stay."""
    collar = smooth((np.hypot(at[:, 0] + 1, at[:, 1]) - 7.5) / 1.5) * smooth((159 - at[:, 2]) / 2)  # turns with the head, but is cloth
    free = 1 - weights[:, BONES.index("Head")] * (1 - collar)

    def lower(p):
        return p - [[0, 0, 1.0]] * (np.interp(np.abs(p[:, 1]), *how) * smooth((p[:, 2] - 126) / 20) * free)[:, None]
    return moved(at, normal, lower)


def between(v, low, high, soft):
    return smooth((v - low) / soft + 1) * smooth((high - v) / soft + 1)


def against(p, middle, near, share):
    """Cloth that stands off is drawn in to a distance of near about an upright line, by share of the way."""
    out, d = p.copy(), p[:, :2] - middle
    out[:, :2] = middle + d * (1 + (np.minimum(near / np.maximum(np.linalg.norm(d, axis=1), 1e-6), 1) - 1) * share)[:, None]
    return out


# How collars, necks and straps lie, from the same photographs. p: points of a part, head: their weight for it, parts: all
# parts of the soldier, those with higher numbers finished.
def tac_neck(part, p, head, parts):
    x, y, z = p.T
    a, out = np.abs(y), p.copy()
    if part == 1:  # there is a neck between the jaw and the shoulders
        out[:, 1] *= 1 - .20 * between(z, 147, 155, 4) * (1 - .4 * smooth((x - 4) / 4))
    if part == 5:
        out = against(p, (.3, 0), 7.9, .8 * smooth((z - 148) / 5) * (np.hypot(x, y) < 15))
        out[:, 2] -= smooth((z - 150) / 5)
    if part == 4:  # the straps lie flat on the shirt and right beside its collar
        q, up = parts[5]["points"], parts[5]["normals"][:, 2]
        q = q[(up > .4) & (q[:, 2] > 136) & (np.abs(q[:, 1]) > 8.5) & (np.abs(q[:, 1]) < 23) & (q[:, 0] > -9) & (q[:, 0] < 14) & (np.hypot(q[:, 0], q[:, 1]) > 10)]
        terms = lambda x, a: np.stack([(np.clip(x, -9, 14) / 10) ** i * (np.clip(a, 8.5, 23) / 20) ** j for i in range(4) for j in range(4 - i)], -1)
        shirt = np.linalg.lstsq(terms(q[:, 0], np.abs(q[:, 1])), q[:, 2], rcond=None)[0]
        top = smooth((z - 142) / 6) * smooth((x + 10) / 4)
        out[:, 1] -= np.sign(y) * top * (a - (9.6 + (np.clip(a, 9, 30) - 10.5) * .9)) * (a > 8)
        over = z - terms(x, a) @ shirt
        out[:, 2] = z + top * (terms(x, np.abs(out[:, 1])) @ shirt + .6 + np.where(over > 0, .55, 1) * over - z)
    return out


def carried(vest, shirt):
    """The back of the vest and its straps move as the shirt under them does, or they stand off a bent back and a lowered shoulder."""
    p, w = vest["points"], vest["weights"]
    arms = [i for i, b in enumerate(BONES) if "Arm" in b or "Elbow" in b]
    far, near = cKDTree(shirt["points"]).query(p, 12)
    under = np.einsum("nk,nkb->nb", 1 / (far + .5) ** 2, shirt["weights"][near])
    under[:, arms] = 0
    under /= np.maximum(under.sum(1, keepdims=True), 1e-9)
    share = np.maximum(1 - smooth((p[:, 0] + 2) / 4), smooth((p[:, 2] - 140) / 5))[:, None]
    w = w * (1 - share) + under * share
    least = np.sort(w, 1)[:, -4:-3]  # the engine takes four bones for a point
    w[w < least] = 0
    vest["weights"] = w / w.sum(1, keepdims=True)


def swat_neck(part, p, head, parts):
    if part != 6:
        return p
    x, y, z = p.T
    a, collar = np.abs(y), np.hypot(x + .5, y) < 13.5
    out = against(p, (-.5, 0), 8.2, .75 * smooth((z - 150.5) / 4) * collar)
    pouches = smooth((x - 4) / 5) * between(a, 11.5, 20, 2.5)  # they reached the chin
    out[:, 0] -= 1.2 * pouches * smooth((z - 137) / 6)
    out[:, 2] = z - .6 * np.maximum(z - 153, 0) * collar - .38 * np.maximum(z - 137, 0) * pouches - 2 * smooth((z - 149) / 3) * between(a, 13, 19, 1) * (1 - smooth((x - 5) / 3))
    return out


def forest_neck(part, p, head, parts):
    if part != 1:
        return p
    x, y, z = p.T
    cloth = 1 - smooth((head - .3) / .4)
    out = against(p, (1.0, 0), 6.6, .8 * cloth * smooth((z - 149) / 5) * (np.hypot(x, y) < 13))
    out[:, 2] -= 2.2 * cloth * smooth((z - 148) / 5) * (1 - smooth((np.abs(y) - 8) / 3))
    return out


# move: parts that their author left lying beside the body, cm. swing: parts turned up about a hinge. round: how often the
# triangles of a part are split to smooth its outline, count: how many it may have in the end. drop: points by their
# place in the picture that go, such as the black shell in front of the operator's eyes. slope: see sloped. Their authors drew
# the shoulders up to the jaw. Measured on photographs of a standing soldier: the cloth lies 8 cm under the eyes beside the
# collar, 10 cm at 12 cm from the middle, 15 cm at 20 cm and 19 cm at 24 cm.
BASES = {
    "tac": dict(neck=tac_neck, slope=((0, 5, 9, 13, 18, 22, 28), (0, 0, -3, -3, -1, .3, .5)), shape=tac_shape, fit=dict(legs=.9, head=(-1.2, 0, 0)), move={7: (-1.5, 0, -21.5)}, round={5: 1, 8: 1, 9: 1, 13: 1, 1: 1, 6: 1, 4: 1}, count={2: 1600, 10: 1600, 7: 3000, 0: 1400}),
    "swat": dict(neck=swat_neck, slope=((0, 5, 9, 12, 16, 20, 28), (2, 1.5, 0, 0, 1.2, 1.5, 1.8)), shape=swat_shape, fit=dict(), swing={5: ((14.0, 0, 174.0), -62)}, move={5: (-1.5, 0, -1.0)}, drop={3: lambda uv: (uv[:, 0] > .86) & (uv[:, 1] < .14)}, round={6: 1, 7: 1, 4: 1}, count={0: 3000, 1: 5000, 2: 1800, 5: 2600, 6: 16000}),
    "forest": dict(neck=forest_neck, slope=((0, 5, 8, 12, 16, 20, 28), (1.5, 1.2, 0, -.5, 0, 0, 0)), fit=dict(), count={1: 30000, 2: 3000}, renamed=palm_first({"Left": (31, 32, 33, 34), "Right": (54, 55, 56, 57)})),
}


class Soldier:
    """One source, already standing in our bind pose. parts: name to points, normals, uv (v up), weights, tris, material."""

    def __init__(self, folder, key, bind, girth=1.0):
        how = BASES[key]
        self.key, self.source = key, adopt.Source(folder / SOURCES[key][0], how.get("renamed"))
        self.fit = adopt.Adopted(self.source, bind, **how["fit"], girth=girth)
        self.parts = {}
        for i, p in enumerate(self.source.parts):
            size = np.max(np.ptp(p["points"][p["tris"]], 1), 1) * self.fit.size
            p["tris"] = p["tris"][size < 40]
            if i in how.get("drop", {}):
                p["tris"] = p["tris"][~how["drop"][i](p["uv"])[p["tris"]].any(1)]
            for _ in range(how.get("round", {}).get(i, 0)):
                p["points"], p["normals"], p["uv"], p["weights"], p["tris"] = smoother(*(p[k] for k in ("points", "normals", "uv", "weights", "tris")))
            at, normal = self.fit.place(p)
            v = at[p["tris"]]
            length = np.max([np.linalg.norm(v[:, a] - v[:, b], axis=1) for a, b in ((0, 1), (1, 2), (2, 0))], 0)
            size = np.max(np.ptp(p["points"][p["tris"]], 1), 1) * self.fit.size
            weights = self.fit.weights_of(p, at)
            at = at + how.get("move", {}).get(i, 0)
            if i in how.get("swing", {}):  # hinged up
                pivot, angle = how["swing"][i]
                a = np.radians(angle)
                turn = np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]])
                at, normal = pivot + (at - pivot) @ turn.T, normal @ turn.T
            tris = p["tris"][(length < 2.5 * size + 1.5) | (length < 6)]  # strayed points draw spikes
            at = how["shape"](i, at) if "shape" in how else at
            at, normal = sloped(at, normal, weights, how["slope"])
            used = np.unique(tris)
            new = np.zeros(len(at), int)
            new[used] = np.arange(len(used))
            part = dict(points=at[used], normals=normal[used], uv=(p["uv"] * [1, -1] + [0, 1])[used], weights=np.nan_to_num(weights[used]), tris=new[tris], material=p["material"])
            count = how.get("count", {}).get(i)
            self.parts[i] = fewer(part, count) if count and count < len(tris) else part
        for i in sorted(self.parts, reverse=True):
            p = self.parts[i]
            p["points"], p["normals"] = moved(p["points"], p["normals"], lambda at: how["neck"](i, at, p["weights"][:, BONES.index("Head")], self.parts))
        if key == "tac":
            carried(self.parts[4], self.parts[5])

    def pictures(self, material, size):
        """Colour (linear), normal and shade, roughness, metal of one of its materials."""
        m = self.source.doc["materials"][material]
        surface = m.get("pbrMetallicRoughness", {})
        read = lambda kind: (lambda i: None if i is None else np.asarray(i.convert("RGB").resize((size, size), Image.LANCZOS), np.float32) / 255)(self.source.image(material, kind))
        colour, normal, orm = read("color"), read("normal"), read("orm")
        colour = np.ones((size, size, 3), np.float32) if colour is None else c.to_linear(colour).astype(np.float32)
        colour = colour * np.float32(surface.get("baseColorFactor", [1, 1, 1, 1])[:3])
        normal = np.zeros((size, size, 3), np.float32) + np.float32([0, 0, 1]) if normal is None else c.unpack(normal)
        orm = np.ones((size, size, 3), np.float32) if orm is None else orm
        return colour, normal, orm * np.float32([1, surface.get("roughnessFactor", 1), surface.get("metallicFactor", 1)])


class Gloves:
    """The player's gloves, as build_player.py made them, for the guards whose own are too plain."""
    key = "gloves"
    SLEEVE = [(0, .41), (.47, .31), (.69, .48), (.66, .67), (.56, .935), (.13, .935)]  # where the picture has the sleeve, v down
    HOME = ROOT / "Assets" / "Built" / "People" / "PlayerArms"

    def __init__(self, count=6400):
        import pictures
        p, n, uv, w, tris = pictures.Model("PlayerArms").sections["PlayerHands"]
        x, y = uv[tris].mean(1).T
        inside = np.zeros(len(tris), bool)
        for (ax, ay), (bx, by) in zip(self.SLEEVE, self.SLEEVE[1:] + self.SLEEVE[:1]):
            inside ^= ((ay > y) != (by > y)) & (x < (bx - ax) * (y - ay) / (by - ay + 1e-12) + ax)
        wrist, elbow = np.array([18.4, 50.3, 109.9]), np.array([-.2, 37.1, 122.4])
        along = lambda v: (v * np.stack([np.ones(len(v)), np.sign(v[:, 1]), np.ones(len(v))], 1) - wrist) @ unit(elbow - wrist)
        tris = tris[~inside & (along(p[tris].mean(1)) < 6)]  # the guard's sleeve goes over the rest of the cuff
        used, small = np.unique(tris, return_inverse=True)
        w = np.pad(w, ((0, 0), (0, len(BONES) - w.shape[1])))
        self.parts = {0: fewer(dict(points=p[used], normals=n[used], uv=uv[used], weights=w[used], tris=small.reshape(-1, 3), material=0), count)}

    def pictures(self, material, size):
        read = lambda kind: c.load(self.HOME / f"T_PlayerHands_{kind}.jpg", size, kind != "Color")
        return read("Color"), c.unpack(read("Normal")), read("ORM")


TAC_EYES = (-2.75, .36, -.62), 1.0  # moved by, cm, and how much further apart


class Eyes:
    """The operator's eyeballs with an iris of another colour, for him or, moved, for the face of the tactical suit."""
    key = "eyes"

    def __init__(self, swat, iris, move=(0, 0, 0), apart=1.0):
        self.swat, self.iris = swat, iris
        p = swat.parts[3]
        self.parts = {0: dict(p, points=p["points"] * [1, apart, 1] + move, material=0)}

    def pictures(self, material, size):
        colour, normal, orm = self.swat.pictures(3, size)
        blue = smooth((colour[..., 2] / np.maximum(colour[..., 0], 1e-3) - 1.25) / .4)[..., None]
        light = c.luminance(colour)[..., None]
        colour = colour * (1 - blue) + np.float32(self.iris) * (light / .10) * blue
        grey = c.luminance(colour)[..., None]  # a white that would glow in the dark
        colour = np.where(blue > .5, colour, grey * np.float32([.60, .585, .56]) + (colour - grey) * .25)
        return colour, normal, np.zeros_like(orm) + np.float32([1, .09, 0])


class Band:
    """The belly band of a plate carrier: webbing all round between vest and belt. It lies on the shirt and bends with the
    belly, so no shirt shows there however he leans."""
    key = "band"
    LOW, HIGH, AROUND = 98.0, 121.0, 104.0  # cm

    def __init__(self, shirt, columns=64, rows=9):
        from scipy.interpolate import griddata
        p, w = shirt["points"], shirt["weights"]
        near = (np.abs(p[:, 1]) < 23) & (p[:, 2] < 128)
        p, w = p[near], w[near]
        middle = np.array([3.4, 0])
        turn, far = np.arctan2(p[:, 1], p[:, 0] - middle[0]), np.hypot(p[:, 0] - middle[0], p[:, 1])
        known = np.concatenate([np.stack([(turn + k) * 17, p[:, 2]], 1) for k in (-2 * np.pi, 0, 2 * np.pi)])
        a, z = np.meshgrid(np.linspace(-np.pi, np.pi, columns + 1), np.linspace(self.LOW, self.HIGH, rows))
        at = np.stack([a.ravel() * 17, z.ravel()], 1)
        radius, weights = griddata(known, np.tile(far, 3), at), griddata(known, np.tile(w, (3, 1)), at)
        radius = ndimage.gaussian_filter(np.maximum(radius, ndimage.maximum_filter(radius.reshape(a.shape), 3).ravel()).reshape(a.shape)[:, :-1], (1, 1), mode=("nearest", "wrap"))
        radius = np.concatenate([radius, radius[:, :1]], 1)
        out = np.minimum((z - self.LOW) / 1.5, (self.HIGH - z) / 3)
        radius = radius + .9 * smooth(np.clip(out, 0, 1)) - .3
        points = np.stack([middle[0] + radius * np.cos(a), radius * np.sin(a), z], -1)
        along, up = np.gradient(points, axis=1), np.gradient(points, axis=0)
        along[:, 0] = along[:, -1] = (points[:, 1] - points[:, -2]) / 2
        i = np.arange((rows - 1) * (columns + 1)).reshape(rows - 1, -1)[:, :-1].ravel()
        tris = np.concatenate([np.stack([i, i + 1, i + columns + 2], 1), np.stack([i, i + columns + 2, i + columns + 1], 1)])
        self.parts = {0: dict(points=points.reshape(-1, 3), normals=unit(np.cross(along, up).reshape(-1, 3)), uv=np.stack([a / (2 * np.pi) + .5, (z - self.LOW) / self.AROUND], -1).reshape(-1, 2),
                              weights=weights / weights.sum(1, keepdims=True), tris=tris, material=0)}

    def pictures(self, material, size):
        """Straps one inch wide on cloth, stitched down every inch and a half."""
        y, x = np.mgrid[0:size, 0:size].astype(np.float32) * self.AROUND / size
        up = (self.AROUND - y) % 3.8
        strap = smooth(np.minimum(up - .5, 3.05 - up) / .12)
        tack = np.abs((x + 1.9) % 3.8 - 1.9)
        thread = np.exp(-(tack / .10) ** 2) * strap * (.5 + .5 * np.sin(y * 2 * np.pi / .22))
        ribs = np.sin(up * 2 * np.pi / .32) * strap
        sag = strap * smooth(tack / 1.2)
        height = .11 * strap + .06 * sag + .012 * ribs - .05 * np.exp(-(tack / .14) ** 2) * strap + .02 * thread
        grain = np.random.default_rng(8).normal(size=(size, size)).astype(np.float32)
        colour = .16 * (.80 + .22 * strap + .05 * ribs + .12 * thread + .05 * grain)
        shade = 1 - .45 * np.exp(-(np.minimum(np.abs(up - .5), np.abs(up - 3.05)) / .22) ** 2) * (1 - strap)
        return np.repeat(colour[..., None], 3, -1), c.normal_from(height, size / self.AROUND), np.stack([shade, np.full_like(shade, .85), np.zeros_like(shade)], -1)


def bare(soldier, part):
    """Takes the hands off, for other gloves."""
    p = soldier.parts[part]
    hands = [i for i, b in enumerate(BONES) if re.match("(Left|Right)(Hand|Thumb|Index|Middle|Ring|Pinky)", b)]
    p["tris"] = p["tris"][~(p["weights"][:, hands].sum(1) > .5)[p["tris"]].all(1)]
    return soldier


# Linear colours of cloth and kit.
BLACK, GRAPHITE, SLATE = (.018, .019, .021), (.034, .036, .040), (.052, .058, .066)
OLIVE, RANGER, TAN, BROWN = (.060, .062, .040), (.050, .056, .040), (.148, .126, .095), (.060, .046, .034)


class Dye:
    """What happens to one material. rules: list of (where, colour, contrast, how much of its own hue stays); a later one
    wins. where takes the picture's colour, the place of every texel on the body and its part's number."""

    def __init__(self, size, rules=(), weave=.7, worn=1.0, dust=0.0, rough=None, keep=None, tint=None, skin=(.70, .66, .62), calm=0):
        self.size, self.rules, self.weave, self.worn, self.dust, self.rough, self.keep, self.tint, self.skin, self.calm = size, rules, weave, worn, dust, rough, keep, tint, skin, calm


everywhere = lambda colour, place, part: np.ones(part.shape, bool)
part_is = lambda *n: lambda colour, place, part: np.isin(part, n)


def calmer(skin):
    """Skin with two thirds of its colour: under the game's warm lamps it glows orange otherwise."""
    grey = c.luminance(skin)[..., None]
    return grey + (skin - grey) * .62


def tanned(colour, place, part):
    """The yellow panels of the tactical suit's shirt."""
    return ndimage.gaussian_filter((colour[..., 0] > 1.75 * colour[..., 2]).astype(np.float32), 2) > .5


def ripstop(size, per_cm, square=.42):
    """Tightly woven cloth with a stronger thread every few millimetres, as uniforms have it: height in cm."""
    y, x = np.mgrid[0:size, 0:size].astype(np.float32) / per_cm
    thread = max(.09, 2.6 / per_cm)  # no finer than the picture can hold
    twill = .5 + .5 * np.sin(2 * np.pi * (x + y) / thread)
    line = np.maximum(*(np.exp(-((v / square - np.round(v / square)) * square / max(.045, .8 / per_cm)) ** 2) for v in (x, y)))
    return .006 * twill + .016 * line


def dyed(soldier, material, parts, dye):
    """The pictures of one material after its Dye: colour, normal, orm."""
    size = dye.size
    if dye.rules is None:  # one flat colour, for glass
        full = lambda v: np.zeros((size, size, 3), np.float32) + np.float32(v)
        return full(dye.tint), full([0, 0, 1]), full([1, dye.rough, 0])
    colour, normal, orm = soldier.pictures(material, size)
    place, number, mask = np.zeros((size, size, 3), np.float32), np.full((size, size), -1), np.zeros((size, size), bool)
    dense = []
    for i in parts:
        p = soldier.parts[i]
        at, inside = c.raster(p["uv"], p["tris"], p["points"], size)
        place[inside], number[inside] = at[inside], i
        mask |= inside
        v, q = p["points"][p["tris"]], p["uv"][p["tris"]] * size
        area = np.linalg.norm(np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0]), axis=1)
        a, b = q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]
        flat = np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0])
        dense.append((flat.sum(), area.sum()))
    per_cm = (sum(d[0] for d in dense) / sum(d[1] for d in dense)) ** .5
    if dye.tint is not None:  # skin
        colour = calmer(colour * np.float32(dye.tint))
        pores = ndimage.gaussian_filter(np.random.default_rng(4).normal(size=(size, size)).astype(np.float32), 1.0)
        colour *= (1 + .30 * pores + .18 * (c.clouds(place, 2.5, 61) - .5))[..., None]
        normal = c.blend_normals(normal, c.normal_from(pores * .010, per_cm))
        orm = orm * np.float32([1, 0, 0]) + np.float32([0, 1, 0]) * (.47 + .3 * pores)[..., None]
    light = c.luminance(colour)
    if dye.calm:  # below this height, cm, the folds lie like the rungs of a ladder: most of them go, and not evenly
        gone = np.clip(smooth((dye.calm - place[..., 2]) / 10) * (.45 + 1.1 * smooth((c.clouds(place, 11, 71) - .35) / .3)), 0, .95) * mask
        soft = ndimage.gaussian_filter(light * mask, 45) / np.maximum(ndimage.gaussian_filter(mask.astype(np.float32), 45), 1e-3)
        light = light * (1 - gone) + soft * gone
        normal = normal * (1 - gone * .8)[..., None] + np.float32([0, 0, 1]) * (gone * .8)[..., None]
        orm = orm * np.float32([1, 1, 1])
        orm[..., 0] = orm[..., 0] * (1 - gone) + gone
    out, woven = colour.copy(), np.zeros((size, size), np.float32)
    for where, target, contrast, hue in dye.rules:
        chosen = where(colour, place, number) & mask
        if not chosen.any():
            continue
        tone = np.clip(1 + (light / max(light[chosen].mean(), 1e-4) - 1) * contrast, .25, 2.6)[..., None]
        own = np.clip(colour / np.maximum(light, 1e-4)[..., None], 0, 1.6)
        soft = ndimage.gaussian_filter(chosen.astype(np.float32), .8)[..., None]
        out = out * (1 - soft) + np.float32(target) * tone * (1 + (own - 1) * hue) * soft
        woven = np.maximum(woven, soft[..., 0])
    if dye.keep is not None:  # skin, eyes and glass are not cloth
        kept = ndimage.gaussian_filter((dye.keep(colour, place, number) & mask).astype(np.float32), 1.0)
        out, woven = out * (1 - kept[..., None]) + calmer(colour * np.float32(dye.skin)) * kept[..., None], woven * (1 - kept)
    height = ripstop(size, per_cm)
    grain, bumps = 1 + height * 22, c.normal_from(height, per_cm)
    normal = c.blend_normals(normal, bumps, (dye.weave * woven)[..., None])
    big, small = c.clouds(place, 16, 41) - .5, c.clouds(place, 2.2, 43) - .5
    out *= (1 + woven * (dye.worn * (.5 * big + .45 * small) + .5 * dye.weave * (grain / grain.mean() - 1)))[..., None]
    fade = woven * dye.worn * smooth((c.clouds(place, 7, 47) - .56) / .25)
    out += np.float32([.020, .018, .015]) * fade[..., None]
    low = smooth((70 - place[..., 2]) / 70 + (c.clouds(place, 6, 51) - .5) * 1.2) * dye.dust * woven
    out = out * (1 - low[..., None]) + np.float32([.095, .085, .072]) * low[..., None]
    orm = orm.copy()
    if dye.rough is not None:  # one number, or (where, number) for cloth, webbing, leather and plastic; a later one wins
        rough = np.zeros((size, size), np.float32) + .85
        for where, value in dye.rough if isinstance(dye.rough, (list, tuple)) else [(everywhere, dye.rough)]:
            rough[where(colour, place, number) & mask] = value
        rough = ndimage.gaussian_filter(rough, .8)
        own = orm[..., 1] - ndimage.gaussian_filter(orm[..., 1], 24)
        orm[..., 1] = orm[..., 1] * (1 - woven) + (rough + .5 * own - .5 * (light / np.maximum(ndimage.gaussian_filter(light, 12), 1e-4) - 1).clip(-.2, .3) * (rough < .8)) * woven
    orm[..., 1] = np.clip(orm[..., 1] + woven * (.10 * small + .08 * low), .08, 1)
    return [c.spread(a.astype(np.float32), mask) for a in (out, normal, orm)]


def guard(name, soldiers, plan):
    """plan: material of ours to a list of (soldier, its material, parts, Dye, (x, y) in the picture)."""
    out = ROOT / "Assets" / "Built" / "People" / name
    sections, files, hanging, labels = {}, {}, {}, {}
    for material, pieces in plan.items():
        size = max(max(x, y) + dye.size for _, _, _, dye, (x, y) in pieces)
        sheet = [np.zeros((size, size, 3), np.float32) + np.float32(v) for v in ([.02] * 3, [0, 0, 1], [1, .85, 0])]
        arrays, start, loose, label = [[], [], [], [], []], 0, [], []
        for who, theirs, parts, dye, (x, y) in pieces:
            s, w = soldiers[who], dye.size
            for whole, a in zip(sheet, dyed(s, theirs, parts, dye)):
                whole[y:y + w, x:x + w] = a
            for i in parts:
                p = s.parts[i]
                if dye.rules is None:
                    p = dict(p, uv=np.full_like(p["uv"], .5))
                uv = np.stack([(x + p["uv"][:, 0] * w) / size, 1 - (y + (1 - p["uv"][:, 1]) * w) / size], 1)
                for k, a in enumerate((p["points"], p["normals"], uv, p["weights"], p["tris"] + start)):
                    arrays[k].append(a)
                start += len(p["points"])
                kind = LABELS[s.key].get(i, "gear")
                loose.append(np.full(len(p["tris"]), kind == "gear") | HANGS.get((s.key, i), lambda at: np.zeros(len(at), bool))(p["points"][p["tris"]].mean(1)))
                label += [kind] * len(p["points"])
        arrays = [np.concatenate(a) for a in arrays]
        loose = np.concatenate(loose)
        arrays[4] = np.concatenate([arrays[4][~loose], arrays[4][loose]])  # what hangs from him comes last
        sections[material], hanging[material], labels[material] = tuple(arrays), int(loose.sum()), label
        made = files[material] = {kind: out / f"T_{material}_{label}.jpg" for kind, label in (("color", "Color"), ("normal", "Normal"), ("orm", "ORM"))}
        c.save(made["color"], sheet[0], True, 92)
        c.save(made["normal"], c.pack(sheet[1] / np.maximum(np.linalg.norm(sheet[1], axis=-1, keepdims=True), 1e-6)), False, 94)
        c.save(made["orm"], sheet[2], False, 90)
    glb.write(out / f"{name}.glb", name, sections, bind_pose(), {"gear": hanging})  # how many triangles at the end are gear, for outline/meshes.py
    return sections, files, labels


# What the parts are, for the tests. All others are gear: pouches, headsets and goggles, which a bullet passes without harm.
LABELS = {"tac": {0: "skin", 1: "balaclava", 4: "vest", 5: "shirt", 6: "balaclava", 8: "trousers", 9: "arm", 10: "vest", 2: "vest", 13: "shoes"},
          "swat": {0: "shoes", 1: "balaclava", 2: "skin", 3: "skin", 4: "balaclava", 6: "vest", 7: "arm"}, "forest": {0: "balaclava", 1: "vest", 2: "vest"}, "gloves": {0: "arm"}, "eyes": {0: "skin"}, "band": {0: "vest"}}


# Gear that is of one piece with the clothes: the operator's pack with its loose straps, the forest soldier's holster, knee pads and radio.
HANGS = {("swat", 6): lambda at: (at[:, 0] < -17) & (at[:, 2] > 99) & (at[:, 2] < 125),
         ("forest", 1): lambda at: (at[:, 1] > 17) & (at[:, 1] < 28) & (at[:, 2] > 57) & (at[:, 2] < 92) | (at[:, 0] < -14) & (at[:, 1] > 7) & (at[:, 2] > 60) & (at[:, 2] < 92)
         | (at[:, 0] > 10) & (at[:, 2] > 38) & (at[:, 2] < 59) | (at[:, 0] < -15.5) & (at[:, 1] > 0) & (at[:, 2] > 105) & (at[:, 2] < 131)}


def entry(name, how, sections, files):
    built = ROOT / "Assets" / "Built"
    sources = [dict(zip(("title", "author", "licence", "source", "taken_from"), SOURCES[k][1:])) for k in how["use"]]
    paths = [built / "People" / name / f"{name}.glb"] + [f for m in files.values() for f in m.values()]
    path = lambda f: f.relative_to(built).as_posix()
    count = {k: len(v[4]) for k, v in sections.items()}
    if "gloves" in {piece[0] for pieces in how["plan"].values() for piece in pieces}:
        known = {e["id"]: e for e in json.loads((ROOT / "Assets" / "manifest" / "people.json").read_text(encoding="utf-8"))}
        sources += [s for s in known["People/PlayerArms"]["sources"] if s not in sources]
    return {"id": f"People/{name}", "kind": "skeletal_mesh", "title": f"{how['title']}, with {', '.join(s['title'] for s in sources)}", "author": "; ".join(s["author"] for s in sources),
            "licence": "CC-BY-4.0", "source": sources[0]["source"], "changes": "moved onto the game's skeleton, simplified or smoothed, recoloured without marks, cloth, dirt and wear added", "sources": sources,
            "files": [{"path": path(f), "sha256": hashlib.sha256(f.read_bytes()).hexdigest(), "bytes": f.stat().st_size} for f in paths], "main": path(paths[0]),
            "materials": {m: {kind: path(f) for kind, f in v.items()} for m, v in files.items()}, "place": {"scale": 1.0, "yaw_deg": 0, "offset_cm": [0.0, 0.0, 0.0]},
            "triangles": {"whole": sum(count.values()), **count}, "lods": [1.0, .4, .1], "max_texture": 2048}


def samples(sections, labels, count=90):
    """Some points of the skin for Tests/PersonTests.cpp, spread evenly, in the game's frame."""
    rows, rng = [], np.random.default_rng(1)
    points, weights = (np.concatenate([s[k] for s in sections.values()]) for k in (0, 3))
    kinds = np.array(sum(labels.values(), []))
    for kind in dict.fromkeys(kinds):
        p, w = points[kinds == kind], weights[kinds == kind]
        chosen = [int(rng.integers(len(p)))]
        far = np.linalg.norm(p - p[chosen[0]], axis=1)
        for _ in range(min(count, len(p)) - 1):
            chosen.append(int(far.argmax()))
            far = np.minimum(far, np.linalg.norm(p - p[chosen[-1]], axis=1))
        for i in chosen:
            order = np.argsort(-w[i])[:4]
            x, y, z = p[i] * [1, -1, 1]
            rows.append(f"\t{{\"{kind}\", {{{x:.2f}, {y:.2f}, {z:.2f}}}, {{{', '.join(str(int(b)) for b in order)}}}, {{{', '.join(f'{v:.4g}' for v in w[i][order])}}}}},")
    return "\n".join(["// Written by Tools/assets/build_guards.py: points of the drawn skin in the bind pose, their bones and weights.", "inline const SkinPoint CrewSkin[] = {", *rows, "};", ""])


def plans():
    face = lambda colour, place, part: (place[..., 2] > 160) & (colour[..., 0] > 1.45 * colour[..., 1]) & (colour[..., 0] > .08) | part_is(0)(colour, place, part)
    boots, whole = part_is(13), everywhere
    # The forest soldier is one piece: his vest, boots, then helmet and knee pads, by where they are.
    vest = lambda colour, place, part: (place[..., 2] > 103) & (place[..., 2] < 150) & (np.abs(place[..., 1]) < 20.5)
    low = lambda colour, place, part: (place[..., 2] < 13) & (np.abs(place[..., 1]) < 25)
    hard = lambda colour, place, part: (place[..., 2] > 170) | (place[..., 0] > 10) & (place[..., 2] > 38) & (place[..., 2] < 59)
    glass = Dye(16, None, tint=(.006, .007, .009), rough=.12)

    def suit(name, cloth, shirt, shoes, kit, plates, pads=None, dust=.35):
        """The tactical suit in other colours; pads None leaves the knee and elbow pads away."""
        pieces = {name + "Cloth": [("tac", 4, [5, 8, 13], Dye(2048, [(whole, cloth, .7, .1), (tanned, shirt, .65, .1), (boots, shoes, .9, .2)], dust=dust, rough=[(whole, .92), (boots, .50)]), (0, 0))],
                  name + "Kit": [("tac", 2, [3, 11, 12], Dye(1024, [(whole, kit, .5, .2)], weave=.8, rough=.66), (0, 0)), ("tac", 3, [4], Dye(1024, [(whole, plates, .55, .2)], weave=.8, rough=.66), (1024, 0)), ("gloves", 0, [0], Dye(1024, [(whole, (.026, .026, .027), .8, .25)], weave=0, worn=.5), (1024, 1024))]}
        if pads is not None:
            pieces[name + "Kit"].append(("tac", 1, [2, 10], Dye(1024, [(whole, pads, .9, 0)], dust=dust, rough=.48), (0, 1024)))
        return pieces

    eyes = ("eyes", 0, [0], Dye(512, weave=0), (1024, 1024))
    band = lambda colour: ("band", 0, [0], Dye(512, [(whole, colour, 1, 0)], weave=0, rough=.68), (1536, 1024))

    def capped(cap, mask, skin):
        return [eyes, ("tac", 0, [0, 1], Dye(1024, [(whole, mask, .4, 0)], keep=face, skin=skin), (0, 0)), ("tac", 5, [6], Dye(1024, [(whole, cap, 1.0, .15)], weave=.4, rough=.9), (1024, 0))]

    def helmeted(shell, mask, skin):
        return [("swat", 1, [1], Dye(1024, [(whole, shell, 1.0, .2)], weave=.05, rough=.55), (0, 0)), ("swat", 2, [2], Dye(1024, tint=skin), (1024, 0)), ("swat", 4, [4], Dye(1024, [(whole, mask, 1, 0)], rough=.9), (0, 1024))]

    first, heavy, light = suit("Crew", GRAPHITE, GRAPHITE, BROWN, RANGER, OLIVE, BLACK), suit("CrewHeavy", SLATE, SLATE, BLACK, TAN, TAN), suit("CrewBrown", (.105, .082, .056), (.030, .031, .033), BROWN, BLACK, BLACK, BLACK)
    return {
        "Crew": dict(title="Armed invader with ear protection", use=["tac", "swat"], iris=(.040, .058, .066), plan={**first, "CrewHead": capped(OLIVE, BLACK, (.80, .72, .66)) + [band(OLIVE), ("tac", 6, [7], Dye(1024), (0, 1024))]}),
        "CrewDark": dict(title="Armed invader with night vision", use=["swat"], iris=(.038, .066, .085), plan={
            "CrewDarkCloth": [("swat", 6, [6], Dye(2048, [(whole, BLACK, .6, .1)], dust=.2, rough=[(whole, .90), (lambda colour, place, part: (place[..., 2] > 98) & (np.abs(place[..., 1]) < 21), .70)], calm=62), (0, 0))],
            "CrewDarkHead": helmeted(BLACK, BLACK, (.70, .60, .54)) + [("swat", 7, [7], Dye(1024, [(whole, BLACK, 1, 0)], rough=.75), (1024, 1024))],
            "CrewDarkGear": [("swat", 0, [0], Dye(1024, [(whole, BLACK, .8, 0)], weave=.1, dust=.25, rough=.45), (0, 0)), ("swat", 5, [5], Dye(1024), (1024, 0)), eyes]}),
        "CrewCamo": dict(title="Armed invader in camouflage", use=["forest"], plan={
            "CrewCamoAll": [("forest", 0, [1, 2], Dye(2048, [(whole, (.056, .058, .052), 1.0, .45)], dust=.3, rough=[(whole, .92), (vest, .70), (low, .50), (hard, .52)]), (0, 0)), ("forest", 1, [0], glass, (4, 4))],
            "CrewCamoGloves": [("gloves", 0, [0], Dye(1024, [(whole, (.070, .066, .046), .8, .25)], weave=0, worn=.5), (0, 0))]}),
        "CrewHeavy": dict(title="Armed invader with a helmet", use=["tac", "swat"], girth=1.05, iris=(.045, .024, .012), plan={**heavy, "CrewHeavyHead": helmeted(TAN, SLATE, (.50, .37, .29)) + [eyes, band(TAN)]}),
        "CrewBrown": dict(title="Armed invader with a cap", use=["tac", "swat"], iris=(.048, .042, .020), girth=.96, plan={**light, "CrewBrownHead": capped(BLACK, (.105, .082, .056), (.48, .38, .31)) + [band(BLACK)]}),
    }


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--sources", type=pathlib.Path, required=True)
    a.add_argument("--only", nargs="*")
    o = a.parse_args()
    bind, made = bind_pose(), {}
    for name, how in plans().items():
        if o.only and name not in o.only:
            continue
        soldiers = {k: Soldier(o.sources, k, bind, how.get("girth", 1.0)) for k in how["use"]} | {"gloves": Gloves()}
        if "swat" in soldiers:
            own = "tac" in soldiers and name + "Head" in how["plan"] and any(p[0] == "tac" for p in how["plan"][name + "Head"])
            soldiers["eyes"] = Eyes(soldiers["swat"], how["iris"], *(TAC_EYES if own else ()))
        if "tac" in soldiers:
            soldiers["band"] = Band(soldiers["tac"].parts[5])
        if "forest" in soldiers:
            bare(soldiers["forest"], 1)
        sections, files, labels = guard(name, soldiers, how["plan"])
        made[f"People/{name}"] = entry(name, how, sections, files)
        if name == "Crew":
            (ROOT / "Tests" / "CrewSkin.inl").write_text(samples(sections, labels), encoding="utf-8", newline="\n")
        print(name, {k: len(v[4]) for k, v in sections.items()}, flush=True)
    manifest = ROOT / "Assets" / "manifest" / "people.json"
    known = {e["id"]: e for e in json.loads(manifest.read_text(encoding="utf-8"))} | made
    manifest.write_text(json.dumps([known[k] for k in sorted(known)], indent=1) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
