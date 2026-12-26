"""Builds the armed men from Microsoft's Rocketbox soldiers: moves them onto our skeleton with their own hands and a back of
three joints, takes off every flag, name and badge, dyes them, tucks the jacket into a belt and packs their pictures.

    pip install bpy numpy scipy pillow
    git clone https://github.com/microsoft/Microsoft-Rocketbox (commit 0943055d), then
    python Tools/assets/build_men.py --sources Microsoft-Rocketbox [--only ManTan ...] [--no-manifest]
"""
import argparse
import hashlib
import json
import pathlib
import re
import sys

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "Tools" / "assets" / "people"), str(ROOT / "Tools" / "assets")]
import adopt
import glb
import paint as c
from build_guards import bind_pose, smoother
from human import BONES, FINGERS, INDEX, KNEE, SIDES, flip, four, frame, smooth, unit

PAGE = "https://github.com/microsoft/Microsoft-Rocketbox"
COMMIT = "0943055db6ec570bcef9f2c8b41c9e5467c808f9"
FOLDER = "Assets/Avatars/Professions"
EYES = np.array([8.0, 0.0, 165.5])  # where the game looks from
PARTS = {"Pelvis": "pelvis", "Spine": "spine_01", "Spine1": "spine_02", "Spine2": "spine_03", "Neck": "neck_01", "Head": "head"}
LIMBS = {"Clavicle": "clavicle", "UpperArm": "upperarm", "Forearm": "lowerarm", "Hand": "hand", "Thigh": "thigh", "Calf": "calf", "Foot": "foot", "Toe0": "ball"}
SPINE = {"pelvis": "Hips", "spine_01": "Spine1", "spine_02": "Spine2", "spine_03": "Spine3", "neck_01": "Neck", "head": "Head"}

# What each island of a body's picture is, told by a point inside it (u, v from the top left). The rest is webbing.
SLEEVES = dict(arm=[(.14, .70), (.86, .70)], glove=[(.10, .93), (.90, .93)], trousers=[(.13, .25), (.87, .25)], shoes=[(.30, .90), (.70, .90), (.27, .80), (.73, .80), (.12, .46), (.88, .46)],
               skirt=[(.40, .78), (.50, .05), (.683, .09)], collar=[(.45, .88), (.45, .95)])
ROLLED = dict(SLEEVES, arm=[(.14, .55), (.86, .55)], skin=[(.14, .74), (.86, .74)], shoes=[(.30, .92), (.70, .92), (.27, .79), (.73, .79), (.12, .025), (.88, .025)], skirt=[(.40, .77), (.50, .05), (.684, .09)])
MEN = {
    "Military_Male_01": dict(key="sm002", body=SLEEVES, badges=[(.125, .51, .23, .65), (.78, .51, .90, .65)]),
    "Military_Male_02": dict(key="sm024"),
    "Military_Male_03": dict(key="sm004", body=ROLLED, badges=[(.125, .47, .235, .61), (.77, .47, .875, .61)]),
    "Military_Male_04": dict(key="sm005", body=SLEEVES, badges=[(.125, .50, .22, .65), (.775, .50, .89, .65)]),
    "Police_Male_02": dict(key="m158"),
}
EYEBALL = {"m158": (.50, .06)}

LOOKS = {
    "ManTan": dict(title="Armed man with rolled sleeves and dark glasses", body="Military_Male_03", head="Military_Male_03", hat="Military_Male_03",
                   shirt=(.118, .112, .094), trousers=(.092, .088, .074), webbing=(.125, .105, .066), glove=(.115, .090, .060), shoes=(.10, .066, .04), cover=(.115, .105, .075)),
    "ManBlack": dict(title="Armed man in black with a mask", body="Military_Male_04", head="Police_Male_02", hat="Police_Male_02",
                     shirt=(.036, .038, .042), trousers=(.032, .033, .036), webbing=(.044, .045, .042), glove=(.028, .028, .028), shoes=(.022, .021, .020), cover=(.05, .05, .05)),
    "ManGreen": dict(title="Armed man with a night sight", body="Military_Male_04", head="Military_Male_04", hat="Military_Male_04",
                     shirt=(.070, .074, .056), trousers=(.066, .064, .050), webbing=(.072, .066, .048), glove=(.035, .034, .032), shoes=(.07, .05, .034), cover=(.066, .068, .050)),
    "ManGrey": dict(title="Armed man with goggles", body="Military_Male_01", head="Military_Male_01", hat="Military_Male_01",
                    shirt=(.082, .088, .096), trousers=(.060, .062, .066), webbing=(.052, .052, .048), glove=(.032, .032, .032), shoes=(.030, .027, .024), cover=(.070, .073, .076)),
    "ManCap": dict(title="Armed man with a cap", body="Military_Male_03", head="Military_Male_02", hat=None,
                   shirt=(.062, .052, .040), trousers=(.115, .098, .072), webbing=(.046, .048, .040), glove=(.030, .029, .028), shoes=(.055, .040, .028), cover=(.050, .050, .042)),
}


def called(name):
    """A joint of theirs as human.py calls it, or None."""
    n = name.replace("Bip01 ", "")
    if n in PARTS:
        return PARTS[n]
    side, part = n[:1].lower(), n[2:]
    if n[:2] not in ("L ", "R "):
        return None
    finger = re.match(r"Finger(\d)(\d?)$", part)
    if finger:
        return f"{FINGERS[int(finger[1])].lower()}_0{int(finger[2] or 0) + 1}_{side}"
    return f"{LIMBS[part]}_{side}" if part in LIMBS else None


class Man:
    """One avatar in his own pose: what adopt.Adopted needs of a Source. Pictures have their first row at the top, v goes upwards."""

    def __init__(self, folder, name):
        import bpy
        bpy.ops.wm.read_factory_settings(use_empty=True)
        self.name, self.key, self.pictures = name, MEN[name]["key"], folder / FOLDER / name / "Textures"
        bpy.ops.import_scene.fbx(filepath=str(folder / FOLDER / name / "Export" / f"{name}.fbx"))
        mesh = max((o for o in bpy.data.objects if o.type == "MESH"), key=lambda o: len(o.data.polygons))
        bones = next(o for o in bpy.data.objects if o.type == "ARMATURE")
        turn = np.array([[0, -1, 0], [1, 0, 0], [0, 0, 1.0]]).T
        world = np.array(mesh.matrix_world)
        me = mesh.data
        me.calc_loop_triangles()
        count = len(me.vertices)
        points = np.array([v.co[:] for v in me.vertices]) @ world[:3, :3].T + world[:3, 3]
        self.scale = 184.0 / np.ptp(points[:, 2])  # they are of one size; centimetres
        low = points[:, 2].min()
        place = lambda p: ((p - [0, 0, low]) * self.scale) @ turn
        points = place(points)
        heads = {b.name: place(np.array((bones.matrix_world @ b.head_local)[:])) for b in bones.data.bones}
        self.joints = {called(n): p for n, p in heads.items() if called(n)}
        shift = (self.joints["upperarm_l"] + self.joints["upperarm_r"]) / 2 * [1, 1, 0]
        points -= shift
        self.joints = {n: p - shift for n, p in self.joints.items()}
        self.names = sorted(self.joints)
        weights = np.zeros((count, len(self.names)))
        column = []
        for g in mesh.vertex_groups:
            bone = bones.data.bones.get(g.name)
            while bone is not None and called(bone.name) is None:
                bone = bone.parent
            column.append(self.names.index(called(bone.name)) if bone is not None else self.names.index("pelvis"))
        for v in me.vertices:
            for g in v.groups:
                weights[v.index, column[g.group]] += g.weight
        weights /= np.maximum(weights.sum(1, keepdims=True), 1e-9)
        layer = me.uv_layers.active.data
        corner = np.array([t.vertices[:] for t in me.loop_triangles])
        uv = np.array([[layer[i].uv[:] for i in t.loops] for t in me.loop_triangles])
        material = np.array([t.material_index for t in me.loop_triangles])
        flat = np.cross(points[corner[:, 1]] - points[corner[:, 0]], points[corner[:, 2]] - points[corner[:, 0]])
        normals = np.zeros_like(points)
        for k in range(3):
            np.add.at(normals, corner[:, k], flat)
        normals = unit(normals)
        self.parts = []
        for m, called_ in enumerate(x.name for x in me.materials):
            mine = material == m
            if not mine.any():
                continue
            key = np.concatenate([corner[mine].reshape(-1, 1), np.round(uv[mine].reshape(-1, 2) * 8192)], 1)
            _, first, tris = np.unique(key, axis=0, return_index=True, return_inverse=True)
            at = corner[mine].reshape(-1)[first]
            self.parts.append(dict(mesh="", material=called_.split("_", 1)[1], points=points[at], normals=normals[at], uv=uv[mine].reshape(-1, 2)[first], names=self.names, weights=weights[at],
                                   tris=tris.reshape(-1, 3)))

    def part(self, name):
        return next(p for p in self.parts if p["material"] == name)

    def picture(self, part, kind, size=None):
        found = sorted(self.pictures.glob(f"{self.key}_{part}_{kind}*.tga"))
        return c.load(found[0], size, kind != "color") if found else None

    def eyes(self):
        p = self.part("head")
        u, v = EYEBALL.get(self.key, (.265, .93))
        ball = np.hypot(p["uv"][:, 0] - u, p["uv"][:, 1] - (1 - v)) < .03
        return p["points"][ball].mean(0) + [.6, 0, 0]


def islands(part):
    """The number of every triangle's island in the picture."""
    where = np.unique(np.round(part["uv"] * 8192), axis=0, return_inverse=True)[1].ravel()[part["tris"]]
    n = where.max() + 1
    a, b = np.concatenate([where[:, 0], where[:, 1]]), np.concatenate([where[:, 1], where[:, 2]])
    return connected_components(coo_matrix((np.ones(len(a)), (a, b)), (n, n)), False)[1][where[:, 0]]


def kinds(part, spots):
    """What each triangle of a body is."""
    of, uv = islands(part), part["uv"][part["tris"]]
    out = np.full(len(of), "webbing", object)
    for kind, points in spots.items():
        for u, v in points:
            p = np.array([u, 1 - v])
            a, b, d = uv[:, 0] - p, uv[:, 1] - p, uv[:, 2] - p
            cross = lambda x, y: x[:, 0] * y[:, 1] - x[:, 1] * y[:, 0]
            s = np.stack([cross(a, b), cross(b, d), cross(d, a)])
            hit = np.flatnonzero((s >= 0).all(0) | (s <= 0).all(0))
            if len(hit) == 0:
                hit = [np.linalg.norm(uv.mean(1) - p, axis=1).argmin()]
            out[of == of[hit[0]]] = kind
    return out


def drawn(size, uv):
    """How much of each texel these triangles cover, with a margin."""
    im = Image.new("L", (size, size))
    d = ImageDraw.Draw(im)
    for t in uv:
        d.polygon([(x * size, (1 - y) * size) for x, y in t], fill=255)
    return ndimage.gaussian_filter(ndimage.grey_dilation(np.asarray(im), 9).astype(np.float32) / 255, .8)[..., None]


def folds(normal):
    """Light on ridges and dark in creases, from the normals (green is up)."""
    n = normal * 2 - 1
    bulge = np.gradient(n[..., 0], axis=1) - np.gradient(n[..., 1], axis=0)
    return np.clip(1 + sum(k * ndimage.gaussian_filter(bulge, s) for s, k in ((1.5, 2.0), (5, 5.0), (14, 10.0))), .55, 1.3)


def dyed(picture, normal, tint, pattern, contrast, rng):
    """One colour instead of theirs. pattern: how wide a print is that has to go, in texels; 0 keeps the seams and straps of the picture."""
    light = c.luminance(picture)
    if pattern:
        small = ndimage.gaussian_filter(ndimage.median_filter(light[::4, ::4], pattern // 4), 2)
        light = np.asarray(Image.fromarray(small).resize(light.shape[::-1], Image.BICUBIC))
    share = np.clip(light / np.median(light[light > .01]), .25, 1.45) ** contrast * folds(normal)
    worn = np.asarray(Image.fromarray(rng.normal(size=(24, 24)).astype(np.float32)).resize(light.shape[::-1], Image.BICUBIC))
    share = share * (1 + .06 * worn) * (1 + .05 * rng.normal(size=light.shape))
    return (share[..., None] * np.array(tint)).astype(np.float32)


def calmer(skin):
    grey = c.luminance(skin)[..., None]
    return grey + (skin - grey) * .72


def tucked(part, kind):
    """The jacket goes into the trousers, and a belt covers where. Returns the part, its kinds and the belt."""
    p, tris = part["points"].copy(), part["tris"]
    skirt = np.unique(tris[kind == "skirt"])
    rim = p[np.unique(tris[kind == "trousers"])]
    rim = rim[rim[:, 2] > 86][:, :2]
    middle = (rim.max(0) + rim.min(0)) / 2
    keep = ~((kind == "skirt") & (p[tris][:, :, 2].max(1) < 94))
    # The trousers end at different heights under the jacket. All of them reach up behind the belt.
    legs = tris[kind == "trousers"]
    place = np.unique(np.round(p * 500), axis=0, return_inverse=True)[1].ravel()
    edges = np.sort(place[np.concatenate([legs[:, [0, 1]], legs[:, [1, 2]], legs[:, [2, 0]]])], 1)
    seen, times = np.unique(edges, axis=0, return_counts=True)
    top = np.unique(legs)
    top = top[np.isin(place[top], seen[times == 1]) & (p[top, 2] > 82)]
    p[top, 2] = np.maximum(p[top, 2], 95)
    p[skirt, 2] = np.maximum(p[skirt, 2], 93)  # no shirt tail below the belt
    # Around the belt everything moves with the hips, so that no leg pulls the trousers out of it.
    weights, z = part["weights"].copy(), p[:, 2]
    lower = np.unique(tris[(kind == "skirt") | (kind == "trousers")])
    firm = np.where(z < 95, smooth((z - 74) / 12), 1 - smooth((z - 99) / 6))[lower]
    weights[lower] *= (1 - firm)[:, None]
    weights[lower, part["names"].index("pelvis")] += firm
    h = smooth((101.5 - p[skirt, 2]) / 6)
    p[skirt, :2] = middle + (p[skirt, :2] - middle) * (1 - .13 * h)[:, None]
    # Round everything that is there, the shirt as well as the trousers.
    rng = np.random.default_rng(1)
    share = rng.dirichlet((1, 1, 1), 300)
    near = keep & ((kind == "skirt") | (kind == "trousers")) & (p[tris][:, :, 2].max(1) > 90) & (p[tris][:, :, 2].min(1) < 99)
    spread = np.concatenate([np.einsum("sk,tkd->tsd", share, p[tris[near]]).reshape(-1, 3), p[tris[near]].reshape(-1, 3)])
    spread = spread[(spread[:, 2] > 91) & (spread[:, 2] < 97.2), :2] - middle
    turn = np.arctan2(spread[:, 1], spread[:, 0])
    angles = np.linspace(0, 2 * np.pi, 49)
    apart = np.abs((turn[:, None] - angles[None, :-1] + np.pi) % (2 * np.pi) - np.pi)
    reach = np.where(apart < np.radians(6), np.hypot(*spread.T)[:, None], 0).max(0)
    reach = ndimage.gaussian_filter1d(reach, 1.0, mode="wrap")
    reach = np.append(reach, reach[0])
    line = [(-2.6, -1.4), (-2.4, .3), (2.4, .3), (2.7, -1.6)]
    ring = np.array([[*(middle + (r + out) * np.array([np.cos(a), np.sin(a)])), 94.0 + up] for up, out in line for a, r in zip(angles, reach)])
    n = len(angles)
    quads = [(i * n + j, i * n + j + 1) for i in range(len(line) - 1) for j in range(n - 1)]
    faces = np.array([t for a, b in quads for t in ((a, b, b + n), (a, b + n, a + n))])
    normals = np.zeros_like(ring)
    normals[:, :2] = unit(ring[:, :2] - middle)
    own = np.zeros((len(ring), len(part["names"])))
    own[:, part["names"].index("pelvis")] = 1
    along = np.tile(np.linspace(0, 1, n), len(line))
    up = np.repeat([0, .1, .9, 1], n)
    return dict(part, points=p, weights=weights, tris=tris[keep]), kind[keep], dict(points=ring, normals=normals, uv=np.stack([along, up], 1), names=part["names"], weights=own, tris=faces, material="belt", mesh="")


def rounder(part, where):
    """The chosen triangles as four each, the rim of the choice left straight so that no gap opens."""
    tris, rest = part["tris"][where], part["tris"][~where]
    used, inside = np.unique(tris, return_inverse=True)
    inside = inside.reshape(-1, 3)
    p, n, uv, w = (part[k][used] for k in ("points", "normals", "uv", "weights"))
    q, m, uv, w, t = smoother(p, n, uv, w, inside)
    place = np.unique(np.round(p * 500), axis=0, return_inverse=True)[1].ravel()
    edges = np.sort(np.concatenate([inside[:, [0, 1]], inside[:, [1, 2]], inside[:, [2, 0]]]), 1)
    seen, times = np.unique(np.sort(place[edges], 1), axis=0, return_counts=True)
    open_ = {tuple(e) for e, k in zip(seen, times) if k == 1}
    for i, (a, b) in enumerate(np.unique(edges, axis=0)):
        if tuple(sorted((place[a], place[b]))) in open_:
            q[len(p) + i] = (p[a] + p[b]) / 2
    start = len(part["points"])
    join = lambda k, v: np.concatenate([part[k], v])
    return dict(part, points=join("points", q), normals=join("normals", m), uv=join("uv", uv), weights=join("weights", w), tris=np.concatenate([rest, t + start])), np.concatenate([np.flatnonzero(~where), np.repeat(np.flatnonzero(where)[None], 4, 0).ravel()])


class Fitted(adopt.Adopted):
    """As for the other guards, but the hands keep their own size: the finger joints come from him."""

    def arm(self, j, side, letter, sign, thick):
        super().arm(j, side, letter, sign, thick)
        old = np.linalg.inv(self.moves["hand_" + letter])
        shrink = np.linalg.norm(old[:3, 0])  # back from the size of our old hands
        wrist = self.bind[side + "Hand"][:3, 3]
        size = np.eye(4)
        size[:3, :3] *= shrink
        size[:3, 3] = wrist * (1 - shrink)
        self.moves["hand_" + letter] = hand = size @ self.moves["hand_" + letter]
        back = self.bind[side + "Hand"][:3, 1]
        for f in FINGERS:
            at = [(hand @ [*j[f"{f.lower()}_0{i}_{letter}"], 1])[:3] for i in (1, 2, 3)]
            at.append(at[2] + (at[2] - at[1]) * .9)
            hinge = unit(np.cross(at[1] - at[0], at[2] - at[1])) if f == "Thumb" else None
            for i in range(3):
                z = unit(at[i] - at[i + 1])
                y = unit(np.cross(z, hinge)) if f == "Thumb" else unit(back - z * (back @ z))
                y = -y if y @ back < 0 else y
                self.bind[f"{side}{f}{i + 1}"] = frame(at[i], np.cross(y, z), y, z)
                self.moves[f"{f.lower()}_0{i + 1}_{letter}"] = hand

    def weights_of(self, part, at):
        """His own weights; what is added is the twist along the arms and the joints between two bones."""
        out = np.zeros((len(at), len(BONES)))
        w = {n: part["weights"][:, i] for i, n in enumerate(part["names"])}
        for theirs, ours in SPINE.items():
            out[:, INDEX[ours]] += w[theirs]
        for side, s in (("Left", "_l"), ("Right", "_r")):
            out[:, INDEX[side + "Clavicle"]] += w["clavicle" + s]
            for name, first, second, start, end in (("upperarm", "UpperArm", "UpperArmTwist", .05, .6), ("lowerarm", "Forearm", "ForearmTwist", .1, .95)):
                m = self.bind[side + first]
                t = smooth((1 - (at - m[:3, 3]) @ m[:3, 2] / 26.0 - start) / (end - start))
                out[:, INDEX[side + first]] += w[name + s] * (1 - t)
                out[:, INDEX[side + second]] += w[name + s] * t
            m = self.bind[side + "Elbow"]
            arm = [INDEX[side + n] for n in ("UpperArm", "UpperArmTwist", "Forearm", "ForearmTwist")]
            whole = out[:, arm].sum(1)
            bent = .85 * np.exp(-(((at - m[:3, 3]) @ m[:3, 2]) / 6.0) ** 2)
            out[:, arm] *= (1 - bent)[:, None]
            out[:, INDEX[side + "Elbow"]] += whole * bent
            out[:, INDEX[side + "Hand"]] += w["hand" + s]
            for f in FINGERS:
                for i in (1, 2, 3):
                    out[:, INDEX[f"{side}{f}{i}"]] += w[f"{f.lower()}_0{i}{s}"]
            near = .8 * np.exp(-((at[:, 2] - KNEE[2]) / 6.0) ** 2)
            out[:, INDEX[side + "Thigh"]] += w["thigh" + s] * (1 - near)
            out[:, INDEX[side + "Shin"]] += w["calf" + s] * (1 - near)
            out[:, INDEX[side + "Knee"]] += (w["thigh" + s] + w["calf" + s]) * near
            out[:, INDEX[side + "Foot"]] += w["foot" + s]
            out[:, INDEX[side + "Toes"]] += w["ball" + s]
        return four(out)


def fitted(man, bind):
    """Onto our skeleton, with his eyes where the game looks from."""
    first = Fitted(man, bind)
    eyes = man.eyes() * first.size + first.skull
    return Fitted(man, bind, EYES - eyes + first.skull * 0)


def cloth(man, look, kind, part, rng):
    """The picture of his body: colour, normal and roughness."""
    size, normal, picture = 2048, man.picture("body", "normal"), man.picture("body", "color")
    gloss = c.luminance(man.picture("body", "specular", size))
    uv = part["uv"][part["tris"]]
    out, rough = dyed(picture, normal, look["webbing"], 0, .55, rng), np.clip(.92 - .4 * gloss, .5, .95)
    plain = dyed(picture, normal, (1, 1, 1), 64, .35, rng)
    for name, tint, dull in (("arm", "shirt", .93), ("collar", "shirt", .93), ("skirt", "shirt", .93), ("trousers", "trousers", .93), ("glove", "glove", .75), ("shoes", "shoes", .6), ("skin", None, .58)):
        if not (kind == name).any():
            continue
        m = drawn(size, uv[kind == name])
        if name == "skin":
            layer = calmer(picture / np.median(picture[m[..., 0] > .9], 0) * np.array((.36, .23, .165)))
        elif name in ("glove", "shoes"):
            layer = dyed(picture, normal, look[tint], 0, .7, rng)
        else:
            layer = plain * np.array(look[tint])
            for x0, y0, x1, y1 in MEN[man.name]["badges"] if name == "arm" else ():
                r = np.zeros((size, size), np.float32)
                r[int(y0 * size):int(y1 * size), int(x0 * size):int(x1 * size)] = 1
                r = ndimage.gaussian_filter(r, 4)[..., None]
                layer = layer * (1 - r) + np.array(look[tint]) * (1 + .05 * rng.normal(size=(size, size, 1))) * r
        out = out * (1 - m) + layer * m
        rough = rough * (1 - m[..., 0]) + dull * m[..., 0]
    return out, normal, rough


def face(man, look, rng):
    picture, normal = man.picture("head", "color", 1024), man.picture("head", "normal", 1024)
    normal = np.full_like(picture, .5) + np.float32([0, 0, .5]) if normal is None else normal
    top, low = picture.max(2), picture.min(2)
    white = ndimage.gaussian_filter(((low > .14) & (low > .55 * top)).astype(np.float32), 1.2)[..., None]
    out = calmer(picture * (1 - .6 * white))
    if man.key == "m158":  # the mask, a little lighter, so that its folds are seen
        dark = ndimage.gaussian_filter((top < .06).astype(np.float32), 2)[..., None]
        out = out * (1 - dark) + dyed(picture, normal, look["shirt"], 0, .6, rng) * dark
    if look["hat"] is None:  # the cap is in the picture of the head
        v, u = np.mgrid[0:1024, 0:1024] / 1024
        cap = ndimage.gaussian_filter(((picture[..., 1] > .85 * picture[..., 0]) & (v > .45) & (u > .1) & ~((np.hypot(u - .265, v - .93) < .075))).astype(np.float32), 5)[..., None]
        cap = np.clip(cap * 3, 0, 1)
        out = out * (1 - cap) + dyed(picture, normal, look["cover"], 40, .4, rng) * cap
    return out, normal, np.full((1024, 1024), .62, np.float32)


def cover(man, part, tint, size, rng):
    """Helmet and pouches: what is printed gets one colour, black plastic stays."""
    picture, normal = man.picture(part, "color", size), man.picture(part, "normal", size)
    normal = np.full_like(picture, .5) + np.float32([0, 0, .5]) if normal is None else normal
    gloss = man.picture(part, "specular", size)
    gloss = c.luminance(gloss) if gloss is not None else picture[..., 0] * 0
    if man.key == "m158":
        out = picture * 1.6 + .006
    else:
        printed = ndimage.gaussian_filter((picture[..., 1] > .06).astype(np.float32), 2)[..., None]
        out = picture * (1 - printed) + dyed(picture, normal, tint, 48, .4, rng) * printed
    return out, normal, np.clip(.9 - .45 * gloss, .4, .95)


def build(name, look, men, bind):
    rng = np.random.default_rng(len(name) + ord(name[3]))
    out = ROOT / "Assets" / "Built" / "People" / name
    fits = {m: fitted(men[m], bind) for m in dict.fromkeys((look["body"], look["head"], look["hat"])) if m}
    wearer = men[look["body"]]
    body = wearer.part("body")
    kind = kinds(body, MEN[look["body"]]["body"])
    pictures = {name + "Cloth": cloth(wearer, look, kind, body, rng)}
    body, kind, belt = tucked(body, kind)
    body, of = rounder(body, np.isin(kind, ("arm", "skin", "trousers")))
    kind = kind[of]

    # One picture for the rest: head and helmet above, pouches below, and in their empty corner the belt.
    sheet = [np.zeros((2048, 2048, 3), np.float32), np.full((2048, 2048, 3), .5, np.float32) + np.float32([0, 0, .5]), np.full((2048, 2048), .8, np.float32)]
    pieces = [("head", men[look["head"]], face(men[look["head"]], look, rng), (0, 0))]
    if look["hat"]:
        pieces.append(("helmet", men[look["hat"]], cover(men[look["hat"]], "helmet", look["cover"], 1024, rng), (1024, 0)))
    pieces.append(("equipment", wearer, cover(wearer, "equipment", look["webbing"], (2048, 1024), rng), (0, 1024)))
    for _, _, made, (x, y) in pieces:
        for whole, a in zip(sheet, made):
            whole[y:y + a.shape[0], x:x + a.shape[1]] = a
    weave = 1 + .25 * np.sin(np.arange(200) * 2 * np.pi / 8)[:, None, None] * np.ones((1, 200, 1)) + .06 * rng.normal(size=(200, 200, 1))
    sheet[0][1024 + 790:1024 + 990, 8:208] = weave * np.array(look["webbing"]) * .6
    sheet[2][1024 + 790:1024 + 990, 8:208] = .75
    pictures[name + "Kit"] = sheet

    if men[look["head"]].key == "m158":  # his mask ends above our collar
        mask = men[look["head"]].part("head")
        z = mask["points"][:, 2]
        mask["points"] = mask["points"] - np.outer(5 * smooth((z.min() + 6 - z) / 6), [0, 0, 1])
    fit = fits[look["body"]]
    at, n = fit.place(body)
    label = {"webbing": "vest", "collar": "shirt", "skirt": "shirt", "glove": "arm"}
    sections = {name + "Cloth": (at, n, body["uv"], fit.weights_of(body, at), body["tris"])}
    of_point = np.full(len(at), "vest", object)
    for k in dict.fromkeys(kind):
        of_point[np.unique(body["tris"][kind == k])] = label.get(k, k)
    labels = {name + "Cloth": list(of_point)}
    arrays, start, tags, gear = [[] for _ in range(5)], 0, [], 0
    for part, man, _, (x, y) in pieces + [("belt", wearer, None, (0, 0))]:
        p = belt if part == "belt" else man.part(part)
        fit = fits[man.name]
        at, n = fit.place(p)
        uv = p["uv"]
        if part == "belt":
            uv = np.stack([(20 + uv[:, 0] * 170) / 2048, 1 - (1024 + 800 + uv[:, 1] * 170) / 2048], 1)
        else:
            w, h = (2048, 1024) if part == "equipment" else (1024, 1024)
            uv = np.stack([(x + uv[:, 0] * w) / 2048, 1 - (y + (1 - uv[:, 1]) * h) / 2048], 1)
        order = p["tris"] + start
        for k, a in enumerate((at, n, uv, fit.weights_of(p, at), order)):
            arrays[k].append(a)
        start += len(at)
        tags += [{"head": "balaclava" if man.key == "m158" else "skin", "helmet": "helmet"}.get(part, "gear")] * len(at)
        gear += len(order) if part in ("equipment", "belt") else 0
    sections[name + "Kit"], labels[name + "Kit"] = tuple(np.concatenate(a) for a in arrays), tags
    files = {}
    for material, (colour, normal, rough) in pictures.items():
        made = files[material] = {k: out / f"T_{material}_{v}.jpg" for k, v in (("color", "Color"), ("normal", "Normal"), ("orm", "ORM"))}
        c.save(made["color"], colour, True, 91)
        n = normal * 2 - 1
        c.save(made["normal"], c.pack(n / np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-6)), False, 92)
        shade = folds(normal) if normal.shape[0] == rough.shape[0] else 1
        c.save(made["orm"], np.stack([np.clip(shade, .6, 1), rough, rough * 0], -1), False, 88)
    glb.write(out / f"{name}.glb", name, sections, [fits[look["body"]].bind[b] for b in BONES], {"gear": {name + "Kit": gear}})
    print(name, {k: len(v[4]) for k, v in sections.items()}, "eyes", {m: np.round(men[m].eyes() * f.size + f.skull, 1).tolist() for m, f in fits.items()}, flush=True)
    return sections, files, labels, fits[look["body"]]


def table(fit):
    """The joints of his hands for Core/PersonData.h, in the game's frame."""
    rows = []
    for side in SIDES:
        for f in FINGERS:
            for i in (1, 2, 3):
                m = flip(fit.bind[f"{side}{f}{i}"])
                show = lambda v: "{" + ", ".join(f"{x + 0.0:.8g}" for x in np.round(v, 8)) + "}"
                rows.append(f"\t\t{{{show(m[:3, 3])}, {show(m[:3, 0])}, {show(m[:3, 1])}, {show(m[:3, 2])}}}, // {side}{f}{i}")
    return "\n".join(rows)


def entry(name, look, sections, files):
    built = ROOT / "Assets" / "Built"
    path = lambda f: f.relative_to(built).as_posix()
    source = {"title": "Microsoft Rocketbox Avatar Library", "author": "Microsoft", "licence": "MIT", "source": PAGE, "taken_from": f"{PAGE}/tree/{COMMIT}/{FOLDER}"}
    count = {k: len(v[4]) for k, v in sections.items()}
    glb_ = built / "People" / name / f"{name}.glb"
    return {"id": f"People/{name}", "kind": "skeletal_mesh", "title": f"{look['title']}, from the Microsoft Rocketbox Avatar Library", "author": "Microsoft", "licence": "MIT", "source": PAGE,
            "changes": "moved onto the game's skeleton, flags, names and badges removed, dyed, jacket tucked into a belt, limbs rounded", "sources": [source],
            "files": [{"path": path(f), "sha256": hashlib.sha256(f.read_bytes()).hexdigest(), "bytes": f.stat().st_size} for f in [glb_] + [f for m in files.values() for f in m.values()]], "main": path(glb_),
            "materials": {m: {kind: path(f) for kind, f in v.items()} for m, v in files.items()}, "place": {"scale": 1.0, "yaw_deg": 0, "offset_cm": [0.0, 0.0, 0.0]},
            "triangles": {"whole": sum(count.values()), **count}, "lods": [1.0, .4, .1], "max_texture": 2048}


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--sources", type=pathlib.Path, required=True)
    a.add_argument("--only", nargs="*")
    a.add_argument("--no-manifest", action="store_true")
    o = a.parse_args()
    bind, men, made = bind_pose(), {}, {}
    for name, look in LOOKS.items():
        if o.only and name not in o.only:
            continue
        for m in (look["body"], look["head"], look["hat"]):
            if m and m not in men:
                men[m] = Man(o.sources, m)
        sections, files, labels, fit = build(name, look, men, bind)
        made[f"People/{name}"] = entry(name, look, sections, files)
        if name == "ManTan":
            (ROOT / "Tools" / "assets" / "people" / "man_hands.inl").write_text(table(fit) + "\n", encoding="utf-8", newline="\n")
    if not o.no_manifest:
        manifest = ROOT / "Assets" / "manifest" / "people.json"
        known = {e["id"]: e for e in json.loads(manifest.read_text(encoding="utf-8"))} | made
        manifest.write_text(json.dumps([known[k] for k in sorted(known)], indent=1) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
