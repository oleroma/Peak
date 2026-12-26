"""Builds the invaders from one finished soldier with his own rig. His joints and his weights stay as they are and only get our
names, see JOINTS; his arms and legs become as long as the game's, flags and badges go, the colours and the gear change.

    pip install bpy numpy scipy pillow
    python Tools/assets/build_soldier.py --source model.glb [--only SoldierOlive ...] [--no-manifest]

model.glb: "Soldier Full Tactical Gear (LowPolyGameReady)" by DanlyVostok, CC BY 4.0, see PAGE; FILE is the same with smaller pictures.
"""
import argparse
import hashlib
import io
import json
import pathlib
import re
import struct
import sys

import numpy as np
from PIL import Image
from scipy import ndimage
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "Tools" / "assets" / "people"), str(ROOT / "Tools" / "assets")]
import adopt
import glb
import paint as c
from build_guards import bind_pose
from build_men import folds
from human import BONES, FINGERS, INDEX, SIDES, along, flip, four, frame, unit

PAGE = "https://sketchfab.com/3d-models/soldier-full-tactical-gear-lowpolygameready-850593a8c7114c188395ba1849a66eb9"
FILE = "https://raw.githubusercontent.com/Bukhari-CT/rift-io/21f67fbe5e367e1d94423e071b8cf0d66de0c013/public/lab/phase01/danly-gear/model.glb"
SHA256 = "a836e29883c2a85acc09b3b0d32d6ca0f1d26d8036a73e72c8419a5f060b93ef"
LIMB = {"UpperArm": 26.0, "Forearm": 26.0, "Thigh": 42.0, "Shin": 42.0}  # BodyShapes in Core/BodyModels.h
ANKLE = 8.0
HAND = .92  # his gloves are a size too large for the guns
EYES = np.array([8.0, 0.0, 165.5])  # where the game looks from

# His joints and the bones of Core/PersonRig.h that move them. Two are halfway between two bones.
JOINTS = {"RL_BoneRoot": "Hips", "Hip": "Hips", "Pelvis": "Hips", "Waist": "Spine1", "Spine01": "Spine2", "Spine02": "Spine3", "NeckTwist01": "Neck", "NeckTwist02": ("Neck", "Head"), "Head": "Head"}
SIDED = {"Clavicle": "Clavicle", "Upperarm": "UpperArm", "UpperarmTwist01": "UpperArm", "UpperarmTwist02": "UpperArmTwist", "ElbowShareBone": "Elbow", "Forearm": "Forearm", "ForearmTwist01": "Forearm",
         "ForearmTwist02": "ForearmTwist", "Hand": "Hand", "Thigh": "Thigh", "ThighTwist01": "Thigh", "ThighTwist02": "Thigh", "KneeShareBone": "Knee", "Calf": "Shin", "CalfTwist01": "Shin",
         "CalfTwist02": "Shin", "Foot": "Foot", "ToeBase": "Toes"}


def bones_of(joint):
    """The bones that move what hangs on a joint of his, or None for one that belongs to its parent."""
    name = joint.replace("CC_Base_", "")
    if name in JOINTS:
        return JOINTS[name] if isinstance(JOINTS[name], tuple) else (JOINTS[name],)
    if name.startswith("Pouch"):
        return ("Hips",) if name.endswith(".002") or name.endswith("002") else ("Spine1",)
    side = {"L_": "Left", "R_": "Right"}.get(name[:2])
    if side is None:
        return None
    finger = re.match(r"(Thumb|Index|Mid|Ring|Pinky)([123])$", name[2:])
    if finger:
        return (side + finger[1].replace("Mid", "Middle") + finger[2],)
    return (side + SIDED[name[2:]],) if name[2:] in SIDED else None


class Soldier:
    """The file as arrays in the work frame, with the limbs of the game."""

    def __init__(self, path):
        raw = path.read_bytes()
        size = struct.unpack("<I", raw[12:16])[0]
        s = self.file = adopt.Source.__new__(adopt.Source)
        s.doc, s.blob = json.loads(raw[20:20 + size]), raw[28 + size:]
        nodes = s.doc["nodes"]
        parent = {k: i for i, n in enumerate(nodes) for k in n.get("children", [])}
        swap = np.eye(4)[[2, 0, 1, 3]]
        self.joints, self.parts, home = {}, [], None
        skinned = [n for n in nodes if "mesh" in n and "skin" in n]
        for node in skinned:
            skin = s.doc["skins"][node["skin"]]
            inverse = s.read(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float)
            names = [nodes[j]["name"] for j in skin["joints"]]
            hip = names.index("CC_Base_Hip")
            home = np.linalg.inv(inverse[hip]) if home is None else home
            whole = swap @ home @ inverse[hip]
            for name, m in zip(names, inverse):
                self.joints.setdefault(name.replace("CC_Base_", ""), (whole @ np.linalg.inv(m))[:3, 3])
            for p in s.doc["meshes"][node["mesh"]]["primitives"]:
                a = p["attributes"]
                share, joints = s.read(a["WEIGHTS_0"]).astype(float), s.read(a["JOINTS_0"])
                weights = np.zeros((len(share), len(BONES)))
                for k in range(4):
                    for j in np.unique(joints[:, k]):
                        at = skin["joints"][j]
                        while bones_of(nodes[at].get("name", "")) is None:
                            at = parent[at]
                        bones = bones_of(nodes[at]["name"])
                        for b in bones:
                            weights[:, INDEX[b]] += np.where(joints[:, k] == j, share[:, k], 0) / len(bones)
                points = s.read(a["POSITION"]).astype(float) @ whole[:3, :3].T + whole[:3, 3]
                normals = unit(s.read(a["NORMAL"]).astype(float) @ np.linalg.inv(whole[:3, :3]))
                self.parts.append(dict(mesh=s.doc["meshes"][node["mesh"]]["name"], material=s.doc["materials"][p["material"]]["name"].replace("Mark_", "").split(".")[0], points=points, normals=normals,
                                       uv=s.read(a["TEXCOORD_0"]).astype(float), weights=weights / weights.sum(1, keepdims=True), tris=s.read(p["indices"]).reshape(-1, 3).astype(int)))
        low = min(p["points"][:, 2].min() for p in self.parts)
        scale = 150.0 / (self.joints["NeckTwist01"][2] - low)
        middle = np.array([self.joints["Hip"][0], self.joints["Hip"][1], low])
        for p in self.parts:
            p["points"] = (p["points"] - middle) * scale
        self.joints = {n: (v - middle) * scale for n, v in self.joints.items()}
        self.fit()

    def picture(self, name, size=None, linear=False):
        doc = self.file.doc
        image = next(i for i in doc["images"] if i["name"].startswith("Mark_" + name))
        view = doc["bufferViews"][image["bufferView"]]
        start = view.get("byteOffset", 0)
        im = Image.open(io.BytesIO(self.file.blob[start:start + view["byteLength"]])).convert("RGB")
        a = np.asarray(im.resize((size, size), Image.LANCZOS) if size else im).astype(np.float32) / 255
        return a if linear else np.where(a <= .04045, a / 12.92, ((a + .055) / 1.055) ** 2.4).astype(np.float32)

    def fit(self):
        """Arms and legs as long as the game has them, eyes where it looks from, and where all bones are at rest then."""
        j, moves, self.bind = self.joints, {}, {}
        game = dict(zip(BONES, bind_pose()))
        still = lambda p: p
        eyes = np.concatenate([p["points"] for p in self.parts if p["material"] == "Eye"])
        head = EYES - [.6, 0, 0] - (eyes.min(0) + eyes.max(0)) / 2
        for name, share in (("Neck", .4), ("Head", 1.0)):
            moves[name] = lambda p, d=head * share: p + d
        self.joints = j = dict(j, NeckTwist01=j["NeckTwist01"] + head * .4)

        def stretched(start, end, at, length):
            """From start on along the limb, which now begins at another place."""
            axis, k = unit(end - start), length / np.linalg.norm(end - start)
            return lambda p: at + (p - start) + ((p - start) @ axis)[..., None] * axis * (k - 1)

        upright = lambda at: frame(at, [1, 0, 0], [0, 1, 0], [0, 0, 1])
        halfway = lambda at, a, b: (lambda z, x: frame(at, x, np.cross(z, x), z))(unit(a[:3, 2] + b[:3, 2]), unit(np.cross(np.cross(a[:3, 2] + b[:3, 2], a[:3, 0] + b[:3, 0]), a[:3, 2] + b[:3, 2])))
        b = self.bind
        b.update({n: upright(at) for n, at in dict(Root=(0, 0, 0), Hips=(0, 0, 92), Torso=(0, 0, 0), Neck=j["NeckTwist01"], Head=(0, 0, 0), Belly=(0, 0, 105), Spine1=j["Waist"],
                                                  Spine2=(j["Waist"] + j["Spine02"]) / 2, Spine3=j["Spine02"]).items()})
        for side, s in (("Left", "L_"), ("Right", "R_")):
            at = lambda n: j[s + n]
            b[side + "Clavicle"] = upright(at("Clavicle"))
            shoulder, elbow, wrist = at("Upperarm"), at("Forearm"), at("Hand")
            upper, lower = stretched(shoulder, elbow, shoulder, LIMB["UpperArm"]), None
            new_elbow = upper(elbow)
            lower = stretched(elbow, wrist, new_elbow, LIMB["Forearm"])
            new_wrist = lower(wrist)
            # As PosePerson does it: both halves share the hinge, and x is on the side that the elbow closes to.
            up, low = unit(shoulder - new_elbow), unit(new_elbow - new_wrist)
            hinge = unit(np.cross(up, -(low - up * (low @ up))))
            b[side + "UpperArm"] = b[side + "UpperArmTwist"] = frame(new_elbow, np.cross(hinge, up), hinge, up)
            b[side + "Forearm"] = b[side + "ForearmTwist"] = frame(new_wrist, np.cross(hinge, low), hinge, low)
            b[side + "Elbow"] = halfway(new_elbow, b[side + "UpperArm"], b[side + "Forearm"])
            moves.update({side + "UpperArm": upper, side + "UpperArmTwist": upper, side + "Forearm": lower, side + "ForearmTwist": lower})

            finger = lambda f, i: at(f"{f.replace('Middle', 'Mid')}{i}")

            def palm(knuckles, root):
                z = unit(root - np.mean(knuckles, 0))
                y = unit(np.cross(z, unit(knuckles[0] - knuckles[3])))
                return frame(root, np.cross(y, z), y, z)
            hand = palm([finger(f, 1) for f in FINGERS[1:]], wrist) @ np.linalg.inv(palm([game[f"{side}{f}1"][:3, 3] for f in FINGERS[1:]], game[side + "Hand"][:3, 3])) @ game[side + "Hand"]
            b[side + "Hand"] = frame(new_wrist, *hand[:3, :3].T)
            carried = lambda p, root=wrist, to=new_wrist: to + (p - root) * HAND
            moves[side + "Hand"] = carried
            for f in FINGERS:
                p = [carried(finger(f, i)) for i in (1, 2, 3)]
                p.append(p[2] + (p[2] - p[1]) * .9)
                bend = unit(np.cross(p[1] - p[0], p[2] - p[1])) if f == "Thumb" else None
                for i in range(3):
                    z = unit(p[i] - p[i + 1])
                    y = unit(np.cross(z, bend)) if f == "Thumb" else unit(hand[:3, 1] - z * (hand[:3, 1] @ z))
                    y = -y if y @ hand[:3, 1] < 0 else y
                    b[f"{side}{f}{i + 1}"] = frame(p[i], np.cross(y, z), y, z)
                    moves[f"{side}{f}{i + 1}"] = carried

            hip, knee, ankle = at("Thigh"), at("Calf"), at("Foot")
            down = unit(ankle - knee)
            ankle = knee + down * (knee[2] - ANKLE) / -down[2]  # on the way down, as low as the game has it
            thigh = stretched(hip, knee, hip, LIMB["Thigh"])
            new_knee = thigh(knee)
            shin = stretched(knee, ankle, new_knee, LIMB["Shin"])
            new_ankle = shin(ankle)
            new_ankle[2] = ANKLE
            foot = (new_ankle - ankle) * [1, 1, 0]  # the soles stay on the ground
            moves.update({side + "Thigh": thigh, side + "Shin": shin, side + "Foot": lambda p, d=foot: p + d, side + "Toes": lambda p, d=foot: p + d})
            b[side + "Thigh"] = along(new_knee, hip, [1, 0, 0], None)
            b[side + "Shin"] = along(new_ankle, new_knee, [1, 0, 0], None)
            b[side + "Knee"] = halfway(new_knee, b[side + "Thigh"], b[side + "Shin"])
            ahead = unit((at("ToeBase") - at("Foot")) * [1, 1, 0])
            b[side + "Foot"] = frame(new_ankle, ahead, np.cross([0, 0, 1.0], ahead), [0, 0, 1])
            b[side + "Toes"] = upright(at("ToeBase") + foot)
        for p in self.parts:
            moved = lambda q: sum(p["weights"][:, INDEX[n]:INDEX[n] + 1] * moves.get(n, still)(q) for n in BONES if p["weights"][:, INDEX[n]].any())
            n = p["normals"]
            side = unit(np.cross(n, np.where(np.abs(n[:, 2:]) < .9, [[0, 0, 1.0]], [[1.0, 0, 0]])))
            other, q = np.cross(n, side), p["points"]
            p["points"] = at = moved(q)
            p["normals"] = unit(np.cross(moved(q + side * .05) - at, moved(q + other * .05) - at))


# A tint for each cloth, linear, and the gear he does without.
LOOKS = {
    "SoldierOlive": dict(title="Armed man in olive with dark glasses", jacket=(.060, .062, .042), trousers=(.052, .052, .038), gloves=(.040, .038, .032), boots=(.050, .042, .032), helmet=(.058, .060, .043),
                         vest=(.052, .054, .040), pouches=(.056, .056, .042), mask=(.070, .072, .036)),
    "SoldierBlack": dict(title="Armed man in black", jacket=(.024, .025, .028), trousers=(.022, .023, .025), gloves=(.018, .018, .018), boots=(.018, .017, .016), helmet=(.026, .027, .029),
                         vest=(.030, .031, .032), pouches=(.032, .032, .032), mask=(.018, .018, .020), without=("glasses",)),
    "SoldierTan": dict(title="Armed man in sand colours", jacket=(.150, .118, .078), trousers=(.118, .096, .066), gloves=(.070, .052, .034), boots=(.110, .078, .050), helmet=(.150, .124, .086),
                       vest=(.108, .086, .056), pouches=(.118, .094, .062), mask=(.075, .064, .046)),
    "SoldierGrey": dict(title="Armed man in grey with a bare hood", jacket=(.070, .076, .084), trousers=(.044, .047, .052), gloves=(.022, .022, .022), boots=(.024, .022, .020), helmet=(.05, .05, .05),
                        vest=(.038, .040, .042), pouches=(.042, .043, .043), mask=(.036, .037, .040), without=("helmet", "glasses", "sack")),
    "SoldierBrown": dict(title="Armed man in brown and green", jacket=(.078, .056, .038), trousers=(.056, .058, .042), gloves=(.030, .027, .024), boots=(.046, .034, .024), helmet=(.050, .050, .040),
                         vest=(.066, .062, .042), pouches=(.066, .058, .040), mask=(.030, .028, .024), without=("sack",)),
}
PATCH = "Plane_008"  # a flag on the vest
BADGES = ((.0, .03, .14, .155), (.0, .205, .08, .27), (.895, .30, 1.0, .435))  # flags and an eagle on the helmet, u and v from the top left
SHARE = {"Plane_020": .33, "mesh_rep_0": .35, "RetopoFlow_014": .6, "RetopoFlow_006": .8, "RetopoFlow_015": .5}  # of the triangles; the rest is cloth that bends
PIECES = {"Kitel_1": "jacket", "Pants_1": "trousers", "Gloves_1": "gloves", "Boots_2": "boots", "Helmet1": "helmet", "Plate_1": "vest", "Pouches_1": "pouches", "HeadMasked": "mask", "Eye": "eyes",
          "SunGlusses_Glus": "glasses"}
MAGAZINES = "RetopoFlow_014.021"
SACK = ("RetopoFlow_014.023",)
CREASE = (490, 690, 508, 608)  # top, bottom, left and right in the vest's picture of 1024
CLOTH, KIT = (("Kitel_1", 0, 0), ("Pants_1", 1, 0), ("Gloves_1", 0, 1), ("Boots_2", 1, 1)), (("Helmet1", 0, 0), ("Plate_1", 1, 0), ("Pouches_1", 0, 1), ("HeadMasked", 1, 1))
LABELS = {"jacket": "shirt", "trousers": "trousers", "gloves": "arm", "boots": "shoes", "helmet": "helmet", "vest": "vest", "pouches": "gear", "mask": "balaclava", "eyes": "skin", "glasses": "balaclava"}


def islands(part):
    """The number of every triangle's connected piece."""
    place = np.unique(np.round(part["points"] * 200), axis=0, return_inverse=True)[1].ravel()[part["tris"]]
    a, b = np.concatenate([place[:, 0], place[:, 1]]), np.concatenate([place[:, 1], place[:, 2]])
    n = place.max() + 1
    return connected_components(coo_matrix((np.ones(len(a)), (a, b)), (n, n)), False)[1][place[:, 0]]


def kept(part, keep):
    used, back = np.unique(part["tris"][keep], return_inverse=True)
    return dict(part, tris=back.reshape(-1, 3), **{k: part[k][used] for k in ("points", "normals", "uv", "weights")})


def without_badges(part):
    uv = part["uv"][part["tris"]].mean(1)
    of, gone = islands(part), np.zeros(len(uv), bool)
    for a, b, d, e in BADGES:
        gone |= (uv[:, 0] > a) & (uv[:, 0] < d) & (uv[:, 1] > b) & (uv[:, 1] < e)
    whole = np.isin(of, np.unique(of[gone]))
    print("badges:", gone.sum(), "triangles,", whole.sum(), "with the pieces they are on")
    return kept(part, ~(whole if whole.sum() < 2.5 * gone.sum() else gone))


def fewer(part, share):
    """The same with so many of its triangles, by Blender's collapsing of edges, which carries pictures and weights along."""
    import bpy
    me = bpy.data.meshes.new("part")
    place, first, back = np.unique(np.round(part["points"] * 500), axis=0, return_index=True, return_inverse=True)
    tris = back.ravel()[part["tris"]]
    good = (tris[:, 0] != tris[:, 1]) & (tris[:, 1] != tris[:, 2]) & (tris[:, 0] != tris[:, 2])
    tris, corner = tris[good], part["tris"][good]
    me.from_pydata(part["points"][first].tolist(), [], tris.tolist())
    layer = me.uv_layers.new()
    order = np.array([v for f in me.polygons for v in f.vertices]).reshape(-1, 3)
    assert (order == tris).all()
    layer.data.foreach_set("uv", part["uv"][corner].ravel())
    ob = bpy.data.objects.new("part", me)
    bpy.context.scene.collection.objects.link(ob)
    weights = part["weights"][first]
    for b in np.flatnonzero(weights.any(0)):
        g = ob.vertex_groups.new(name=str(b))
        for v in np.flatnonzero(weights[:, b]):
            g.add([int(v)], float(weights[v, b]), "REPLACE")
    m = ob.modifiers.new("fewer", "DECIMATE")
    m.ratio, m.use_collapse_triangulate = share, True
    made = ob.evaluated_get(bpy.context.evaluated_depsgraph_get())
    new = made.to_mesh()
    new.calc_loop_triangles()
    points = np.array([v.co[:] for v in new.vertices])
    out = np.zeros((len(points), len(BONES)))
    names = [int(g.name) for g in ob.vertex_groups]
    for v in new.vertices:
        for g in v.groups:
            out[v.index, names[g.group]] += g.weight
    uv = np.array([d.uv[:] for d in new.uv_layers[0].data])
    tris, loops = np.array([t.vertices[:] for t in new.loop_triangles]), np.array([t.loops[:] for t in new.loop_triangles])
    from scipy.spatial import cKDTree
    corners, back = np.unique(np.concatenate([tris.reshape(-1, 1), np.round(uv[loops].reshape(-1, 2) * 8192)], 1), axis=0, return_inverse=True)
    v = corners[:, 0].astype(int)
    flat = np.cross(points[tris[:, 1]] - points[tris[:, 0]], points[tris[:, 2]] - points[tris[:, 0]])
    tris = back.reshape(-1, 3)
    # Normals from the fine shape: of the nearest points, the one that looks the way this side does.
    side = np.zeros((len(v), 3))
    for k in range(3):
        np.add.at(side, tris[:, k], flat)
    near = cKDTree(part["points"]).query(points[v], 8)[1]
    normals = part["normals"][near]
    best = np.einsum("nkd,nd->nk", normals, unit(side)).argmax(1)
    made.to_mesh_clear()
    bpy.data.objects.remove(ob)
    return dict(part, points=points[v], normals=normals[np.arange(len(v)), best], uv=corners[:, 1:] / 8192, weights=out[v] / out[v].sum(1, keepdims=True), tris=tris)


def prepared(man):
    """What all looks share."""
    parts = []
    for p in man.parts:
        if p["mesh"].startswith(PATCH):
            continue
        if p["material"] == "Helmet1":
            p = without_badges(p)
        if p["mesh"].startswith(MAGAZINES):  # half as deep: a slung gun lies on them
            near = p["points"][:, 0].min()
            p = dict(p, points=np.stack([near + (p["points"][:, 0] - near) * .55, *p["points"][:, 1:].T], 1))
        if p["mesh"].startswith(SACK):  # it hangs flat from the belt and does not swing out with the back when he kneels
            near, hips = p["points"][:, 1].min(), np.zeros_like(p["weights"])
            hips[:, INDEX["Hips"]] = 1
            p = dict(p, points=np.stack([p["points"][:, 0], near + (p["points"][:, 1] - near) * .62, p["points"][:, 2]], 1), weights=hips)
        share = next((v for k, v in SHARE.items() if p["mesh"].startswith(k)), 1)
        before = len(p["tris"])
        p = fewer(p, share) if share < 1 else p
        p["kind"] = PIECES[p["material"]]
        p["weights"] = four(p["weights"])
        print(p["mesh"], p["kind"], before, "->", len(p["tris"]), flush=True)
        parts.append(p)
    return parts


def dyed(picture, normal, tint, contrast=.8):
    """His own seams, dirt and folds in another colour. What is black in the picture stays so."""
    light = c.luminance(picture)
    usual = np.median(light[light > .004])
    share = np.clip(light / usual, 0, 3.0) ** contrast * folds(normal) ** .8
    return (share[..., None] * np.array(tint)).astype(np.float32)


def without_crease(normal):
    """The back plate has a crease down its middle, which lights one half and darkens the other. The seams that run across go on."""
    top, bottom, left, right = CREASE
    out, share = normal.copy(), np.linspace(0, 1, right - left)[None, :, None]
    ends = [normal[top:bottom, x - 4:x + 4].mean(1, keepdims=True) for x in (left, right)]
    fade = np.clip(np.minimum(np.arange(bottom - top), np.arange(bottom - top)[::-1]) / 14, 0, 1)[:, None, None]
    out[top:bottom, left:right] = normal[top:bottom, left:right] * (1 - fade) + (ends[0] * (1 - share) + ends[1] * share) * fade
    return out


def clear_eye(eye):
    """The picture is blood red all round the iris, which shows between the lids. An eye there is a dull white."""
    y, x = np.mgrid[:len(eye), :len(eye)] / (len(eye) - 1) - .5
    white = np.clip((np.hypot(x, y) - .085) / .015, 0, 1)[..., None]
    return eye * (1 - white) * .8 + white * np.array([.60, .555, .52]) * (.85 + .15 * eye[..., 1:2])


def sheets(man, look, rng):
    """Two pictures of four each: what is worn and what is carried."""
    out = {}
    for name, corners in (("Cloth", CLOTH), ("Kit", KIT)):
        colour, normal, orm = np.zeros((2048, 2048, 3), np.float32), np.zeros((2048, 2048, 3), np.float32), np.zeros((2048, 2048, 3), np.float32)
        for material, x, y in corners:
            kind = PIECES[material]
            here = np.s_[y * 1024:y * 1024 + 1024, x * 1024:x * 1024 + 1024]
            picture, n = man.picture(material.replace("HeadMasked", "Head") + "_albedo", 1024), man.picture(material.replace("HeadMasked", "Head") + "_normal", 1024, True)
            n = without_crease(n) if kind == "vest" else n
            if kind == "mask":
                top, low = picture.max(2), picture.min(2)
                skin = ndimage.gaussian_filter(((picture[..., 0] > 1.25 * picture[..., 1]) & (top > .1)).astype(np.float32), 2)[..., None]
                made = dyed(picture, n, look["mask"], .7)
                face = c.luminance(picture)[..., None]
                face = (face + (picture - face) * .75) * .62
                made = made * (1 - skin) + face * skin
                rough = np.full((1024, 1024), .9, np.float32) - .3 * skin[..., 0]
            else:
                made = dyed(picture, n, look[kind])
                dark = np.clip(1.5 - c.luminance(picture) / .008, 0, 1)[..., None]  # rubber and buckles
                made = made * (1 - dark) + np.array((.012, .012, .012)) * dark
                rough = man.picture(material + ("_metallic" if kind == "pouches" else "_roughness"), 1024, True)[..., 1] if kind != "boots" else np.full((1024, 1024), .8, np.float32)
                rough = np.clip(.45 + .5 * rough, .5, .95)
            made = made * (1 + .04 * rng.normal(size=(1024, 1024, 1)))
            if kind == "vest":  # an empty corner for the eyes and the glasses
                n, eye = n.copy(), clear_eye(man.picture("Eye_albedo", 88))
                n[:96, :200] = (.5, .5, 1)
                made[:96, :96] = np.pad(eye, ((4, 4), (4, 4), (0, 0)), "edge")
                made[:96, 96:200], rough[:96, :200] = (.004, .004, .005), .12
            colour[here], normal[here] = made, n
            orm[here] = np.stack([np.clip(folds(n), .55, 1), rough, rough * 0], -1)
        out[name] = colour, normal, orm
    return out


def placed(part):
    """Its texture coordinates in the sheet, v upwards."""
    uv = part["uv"]
    if part["kind"] in ("eyes", "glasses"):
        uv = np.clip(uv, .02, .98) * 88 + (4, 4) if part["kind"] == "eyes" else np.clip(uv, 0, 1) * 60 + (120, 18)
        return np.stack([(1024 + uv[:, 0]) / 2048, 1 - uv[:, 1] / 2048], 1)
    x, y = next((x, y) for m, x, y in CLOTH + KIT if m == part["material"])
    uv = np.clip(uv, 0, 1)
    return np.stack([(x + uv[:, 0]) / 2, 1 - (y + uv[:, 1]) / 2], 1)


def build(name, look, man, parts):
    out = ROOT / "Assets" / "Built" / "People" / name
    gone = look.get("without", ())
    mine = [p for p in parts if p["kind"] not in gone and not ("glasses" in gone and p["mesh"].startswith("RetopoFlow_015")) and not ("sack" in gone and p["mesh"].startswith(SACK))]
    sections, labels, gear = {}, {}, 0
    for sheet, corners in (("Cloth", CLOTH), ("Kit", KIT)):
        kinds = {PIECES[m] for m, _, _ in corners} | ({"eyes", "glasses"} if sheet == "Kit" else set())
        chosen = sorted((p for p in mine if p["kind"] in kinds), key=lambda p: p["kind"] == "pouches")
        starts = np.cumsum([0] + [len(p["points"]) for p in chosen])
        sections[name + sheet] = tuple(np.concatenate(a) for a in ([p["points"] for p in chosen], [p["normals"] for p in chosen], [placed(p) for p in chosen], [p["weights"] for p in chosen],
                                                                  [p["tris"] + s for p, s in zip(chosen, starts)]))
        labels[name + sheet] = [LABELS[p["kind"]] for p in chosen for _ in p["points"]]
        gear += sum(len(p["tris"]) for p in chosen if p["kind"] == "pouches")
    files = {}
    for sheet, (colour, normal, orm) in sheets(man, look, np.random.default_rng(len(name) + ord(name[7]))).items():
        made = files[name + sheet] = {k: out / f"T_{name}{sheet}_{v}.jpg" for k, v in (("color", "Color"), ("normal", "Normal"), ("orm", "ORM"))}
        c.save(made["color"], colour, True, 91)
        n = normal * 2 - 1
        c.save(made["normal"], c.pack(n / np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-6)), False, 92)
        c.save(made["orm"], orm, False, 88)
    glb.write(out / f"{name}.glb", name, sections, [man.bind[b] for b in BONES], {"gear": {name + "Kit": gear}})
    print(name, {k: len(v[4]) for k, v in sections.items()}, flush=True)
    return sections, files, labels


def entry(name, look, sections, files):
    built = ROOT / "Assets" / "Built"
    path = lambda f: f.relative_to(built).as_posix()
    glb_, count = built / "People" / name / f"{name}.glb", {k: len(v[4]) for k, v in sections.items()}
    title = "Soldier Full Tactical Gear (LowPolyGameReady)"
    return {"id": f"People/{name}", "kind": "skeletal_mesh", "title": f"{look['title']}, from {title}", "author": "DanlyVostok", "licence": "CC-BY-4.0", "source": PAGE,
            "changes": "flags and badges removed, arms and legs lengthened to the game's, bones renamed, dyed, gear left out, fewer triangles, pictures packed together",
            "sources": [{"title": title, "author": "DanlyVostok", "licence": "CC-BY-4.0", "source": PAGE, "taken_from": FILE}],
            "files": [{"path": path(f), "sha256": hashlib.sha256(f.read_bytes()).hexdigest(), "bytes": f.stat().st_size} for f in [glb_] + [f for m in files.values() for f in m.values()]], "main": path(glb_),
            "materials": {m: {kind: path(f) for kind, f in v.items()} for m, v in files.items()}, "place": {"scale": 1.0, "yaw_deg": 0, "offset_cm": [0.0, 0.0, 0.0]},
            "triangles": {"whole": sum(count.values()), **count}, "lods": [1.0, .5, .25, .12], "max_texture": 2048}


def table(man):
    """His bones at rest for Core/SoldierHands.h, in the game's frame."""
    show = lambda v: "{" + ", ".join(f"{x + 0.0:.8g}" for x in np.round(v, 8)) + "}"
    rows = [(n, flip(man.bind[n])) for n in BONES]
    return "\n".join(f"\t\t{{{show(m[:3, 3])}, {show(m[:3, 0])}, {show(m[:3, 1])}, {show(m[:3, 2])}}}, // {n}" for n, m in rows) + "\n"


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--source", type=pathlib.Path, required=True)
    a.add_argument("--only", nargs="*")
    a.add_argument("--no-manifest", action="store_true")
    o = a.parse_args()
    if hashlib.sha256(o.source.read_bytes()).hexdigest() != SHA256:
        sys.exit("this is not the file that the numbers here were made for")
    man, made = Soldier(o.source), {}
    (ROOT / "Tools" / "assets" / "people" / "soldier_rest.inl").write_text(table(man), encoding="utf-8", newline="\n")
    parts = prepared(man)
    for name, look in LOOKS.items():
        if not o.only or name in o.only:
            sections, files, _ = build(name, look, man, parts)
            made[f"People/{name}"] = entry(name, look, sections, files)
    if not o.no_manifest:
        manifest = ROOT / "Assets" / "manifest" / "people.json"
        known = {e["id"]: e for e in json.loads(manifest.read_text(encoding="utf-8"))} | made
        manifest.write_text(json.dumps([known[k] for k in sorted(known)], indent=1) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
