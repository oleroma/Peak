"""Takes a finished character with its own skeleton and moves it into ours: its joints go where the bind pose of
Core/PersonRig.h has them, and its points get weights for our bones. Its shape stays, apart from the length of its limbs.

Work frame as in human.py: x forward, y left, z up, centimetres.
"""
import io
import json
import re
import struct

import numpy as np

from human import BONES, FINGERS, INDEX, KNEE, SIDES, Fitted, along, flip, frame, unit

TYPES = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
# What the joints are called in Mixamo's skeletons, Unreal's and mixtures of them, without prefixes, sides and numbers.
PARTS = {"hips": "pelvis", "pelvis": "pelvis", "spine": "spine_01", "spine1": "spine_02", "spine2": "spine_03", "neck": "neck_01", "head": "head", "headtop_end": "head",
         "shoulder": "clavicle", "arm": "upperarm", "upperarm": "upperarm", "forearm": "lowerarm", "lowerarm": "lowerarm", "hand": "hand", "fist": "hand",
         "upleg": "thigh", "thigh": "thigh", "leg": "calf", "calf": "calf", "foot": "foot", "toebase": "ball", "ball": "ball", "toe": "ball", "toe_end": "ball"}


def our_name(name):
    """A joint of theirs as human.py calls it, or None."""
    n = re.sub(r"^(mixamorig:?|cc_base_)", "", name.lower())
    n = re.sub(r"_0\d+$", "", n)
    side = ""
    if n.startswith("left") or n.startswith("right"):
        side, n = n[0], re.sub("^(left|right)_?", "", n)
    elif re.search(r"_(l|r)$", n):
        side, n = n[-1], n[:-2]
    elif re.search(r"(shoulder|upperarm|lowerarm|fist)(l|r)$", n):
        side, n = n[-1], n[:-1]
    finger = re.match(r"(?:hand)?(thumb|index|middle|ring|pinky)_?0?(\d|end)$", n)
    if finger and side:
        i = 4 if finger[2] == "end" else int(finger[2])
        return f"{finger[1]}_0{i}_{side}"
    if n not in PARTS:
        return None
    return PARTS[n] + ("_" + side if side else "")


class Source:
    """A skinned .glb as arrays: points and joints in its bind pose, in the work frame but in its own size."""

    def __init__(self, path, renamed=None):
        """renamed: their name to a name of human.py, for joints that are not what they are called."""
        raw = open(path, "rb").read()
        size = struct.unpack("<I", raw[12:16])[0]
        self.doc, self.blob = json.loads(raw[20:20 + size]), raw[28 + size:]
        doc, nodes = self.doc, self.doc["nodes"]
        parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}
        turn = lambda v: np.stack([v[..., 2], v[..., 0], v[..., 1]], -1)
        swap = np.eye(4)[[2, 0, 1, 3]]
        self.joints, self.parts, home = {}, [], None
        called = lambda name: (renamed or {}).get(name.split("_")[0]) or our_name(name)
        for node in nodes:
            if "mesh" not in node or "skin" not in node:
                continue
            skin = doc["skins"][node["skin"]]
            inverse = self.read(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float)
            names = []
            for j in skin["joints"]:
                at = j
                while at is not None and called(nodes[at].get("name", "")) is None:
                    at = parent.get(at)
                names.append(called(nodes[at]["name"]) if at is not None else "pelvis")
            exact = [called(nodes[j].get("name", "")) for j in skin["joints"]]
            hips = exact.index("pelvis")
            home = np.linalg.inv(inverse[hips]) if home is None else home
            whole = home @ inverse[hips]  # each mesh may be packed into its own box
            for j, name in enumerate(exact):
                if name and name not in self.joints:
                    self.joints[name] = (swap @ whole @ np.linalg.inv(inverse[j]))[:3, 3]
            for p in doc["meshes"][node["mesh"]]["primitives"]:
                a = p["attributes"]
                points = self.read(a["POSITION"]).astype(float) @ whole[:3, :3].T + whole[:3, 3]
                normals = self.read(a["NORMAL"]).astype(float) @ np.linalg.inv(whole[:3, :3])
                share, joints = self.read(a["WEIGHTS_0"]).astype(float), self.read(a["JOINTS_0"])
                share /= np.maximum(share.sum(1, keepdims=True), 1e-9)
                known = sorted(set(names))
                weights = np.zeros((len(points), len(known)))
                np.add.at(weights, (np.arange(len(points))[:, None], np.array([known.index(n) for n in names])[joints]), share)
                self.parts.append(dict(mesh=doc["meshes"][node["mesh"]].get("name") or "", material=p.get("material"), points=turn(points), normals=unit(turn(normals)),
                                       uv=self.read(a["TEXCOORD_0"]).astype(float), names=known, weights=weights, tris=self.read(p["indices"]).reshape(-1, 3).astype(int)))

    def read(self, i):
        a = self.doc["accessors"][i]
        view, width = self.doc["bufferViews"][a["bufferView"]], WIDTH[a["type"]]
        kind = np.dtype(TYPES[a["componentType"]])
        step = view.get("byteStride") or kind.itemsize * width
        out = np.ndarray((a["count"], width), kind, self.blob, view.get("byteOffset", 0) + a.get("byteOffset", 0), (step, kind.itemsize)).copy()
        return out / np.iinfo(kind).max if a.get("normalized") else out

    def image(self, material, kind):
        """color, orm or normal as a PIL image, or None."""
        from PIL import Image
        m = self.doc["materials"][material]
        surface = m.get("pbrMetallicRoughness", {})
        shiny = m.get("extensions", {}).get("KHR_materials_pbrSpecularGlossiness", {})
        look = {"color": surface.get("baseColorTexture") or shiny.get("diffuseTexture"), "orm": surface.get("metallicRoughnessTexture"), "normal": m.get("normalTexture"), "ao": m.get("occlusionTexture")}[kind]
        if not look:
            return None
        t = self.doc["textures"][look["index"]]
        i = t.get("source", t.get("extensions", {}).get("EXT_texture_webp", {}).get("source"))
        view = self.doc["bufferViews"][self.doc["images"][i]["bufferView"]]
        start = view.get("byteOffset", 0)
        return Image.open(io.BytesIO(self.blob[start:start + view["byteLength"]]))


class Adopted(Fitted):
    """Where every point of a Source goes. head: how far to move it so that the eyes are where the game has them, cm. arms,
    legs, girth: how much wider than scaled evenly they become."""

    def __init__(self, source, bind, head=(0, 0, 0), arms=1.0, legs=1.0, girth=1.0):
        self.bind = dict(zip(BONES, bind))
        self.source, self.moves, self.turns = source, {}, {}
        ground = min(p["points"][:, 2].min() for p in source.parts)
        j = {n: v - [0, 0, ground] for n, v in source.joints.items()}
        self.ground = ground
        top = lambda b, length: (self.bind[b] @ [0, 0, length, 1])[:3]
        shoulder = {s: top(s + "UpperArm", 26.0) for s in SIDES}
        hip = {s: top(s + "Thigh", 42.1) for s in SIDES}
        there = (j["upperarm_l"] + j["upperarm_r"]) / 2
        self.size = size = shoulder["Left"][2] / there[2]
        j = {n: v * size for n, v in j.items()}
        self.joint = j
        there, low = there * size, (j["thigh_l"] + j["thigh_r"]) / 2
        here = (shoulder["Left"] + shoulder["Right"]) / 2
        self.trunk = dict(z=(np.array([0, low[2], there[2]]), np.array([0, 92.0, here[2]])), x=(np.array([low[2], there[2]]), np.array([hip["Left"][0] - low[0], here[0] - there[0]])),
                          wide=1 + (abs(shoulder["Left"][1]) / abs(j["upperarm_l"][1]) - 1) * .7, girth=girth)
        self.skull = np.array([-1.0, 0, 151.0]) - j["head"] + [.5, 0, 5.4] + head
        for side, letter, sign in (("Left", "l", 1), ("Right", "r", -1)):
            self.arm(j, side, letter, sign, arms)
            self.leg(j, side, letter, legs, hip[side])

    def carry(self, name, low, high, new_low, new_high, thick):
        """From one stretch of limb to the other by the shortest turn, so that cloth does not twist."""
        a, b = unit(np.subtract(high, low)), unit(np.subtract(new_high, new_low))
        v, c = np.cross(a, b), a @ b
        k = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
        turn = np.eye(3) + k + k @ k / (1 + c)
        grow = thick * np.eye(3) + (np.linalg.norm(np.subtract(new_high, new_low)) / np.linalg.norm(np.subtract(high, low)) - thick) * np.outer(a, a)
        m = np.eye(4)
        m[:3, :3] = turn @ grow
        m[:3, 3] = new_low - m[:3, :3] @ low
        self.moves[name] = m
        return turn

    def arm(self, j, side, letter, sign, thick):
        shoulder, elbow, wrist = (j[n + letter] for n in ("upperarm_", "lowerarm_", "hand_"))
        new_elbow, new_wrist = self.bind[side + "UpperArm"][:3, 3], self.bind[side + "Hand"][:3, 3]
        new_shoulder = (self.bind[side + "UpperArm"] @ [0, 0, 26.0, 1])[:3]
        self.carry("upperarm_" + letter, elbow, shoulder, new_elbow, new_shoulder, thick)
        swing = self.carry("lowerarm_" + letter, wrist, elbow, new_wrist, new_elbow, thick)
        at = lambda f, i: j.get(f"{f.lower()}_0{i}_{letter}")

        def frame_of(knuckles, root):
            up = unit(root - np.mean(knuckles, 0))
            y = unit(np.cross(up, unit(knuckles[0] - knuckles[3])))
            return frame(root, np.cross(y, up), y, up)

        ours = [self.bind[f"{side}{f}1"][:3, 3] for f in FINGERS[1:]]
        theirs = [at(f, 1) for f in FINGERS[1:]]
        new, old = frame_of(ours, new_wrist), frame_of(theirs, wrist)
        grow = np.linalg.norm(np.mean(ours, 0) - new_wrist) / np.linalg.norm(np.mean(theirs, 0) - wrist)
        self.moves["hand_" + letter] = hand = new @ np.diag([grow, grow, grow, 1]) @ np.linalg.inv(old)
        self.grow = grow
        # What the forearm must turn about itself until its end fits the hand.
        axis = unit(new_elbow - new_wrist)
        a, b = swing @ old[:3, 0], new[:3, 0]
        a, b = unit(a - axis * (a @ axis)), unit(b - axis * (b @ axis))
        self.turns["lowerarm_" + letter] = (new_wrist, axis, np.linalg.norm(new_elbow - new_wrist), np.arctan2(np.cross(a, b) @ axis, a @ b))
        for f in FINGERS:
            points, target = [at(f, i) for i in (1, 2, 3)], [self.bind[f"{side}{f}{i}"] for i in (1, 2, 3)]
            points.append(at(f, 4) if at(f, 4) is not None else points[2] + (points[2] - points[1]) * .9)
            if f == "Thumb":
                hinge = unit(np.cross(points[1] - points[0], points[3] - points[1]))
            for i in range(3):
                z = unit(points[i] - points[i + 1])
                y = old[:3, 1]
                yy = unit(np.cross(z, hinge)) if f == "Thumb" else unit(y - z * (y @ z))
                yy = -yy if yy @ y < 0 else yy
                length = np.linalg.norm(target[i + 1][:3, 3] - target[i][:3, 3]) / np.linalg.norm(points[i + 1] - points[i]) if i < 2 else grow
                self.moves[f"{f.lower()}_0{i + 1}_{letter}"] = target[i] @ np.diag([grow, grow, np.clip(length, .7 * grow, 1.4 * grow), 1]) @ np.linalg.inv(frame(points[i], np.cross(yy, z), yy, z))
            self.moves[f"{f.lower()}_00_{letter}"] = hand  # what some have inside the palm
            self.moves[f"{f.lower()}_04_{letter}"] = self.moves[f"{f.lower()}_03_{letter}"]

    def leg(self, j, side, letter, thick, new_hip):
        hip, knee, ankle = (j[n + letter] for n in ("thigh_", "calf_", "foot_"))
        new_knee, foot = self.bind[side + "Thigh"][:3, 3], self.bind[side + "Foot"]
        self.carry("thigh_" + letter, knee, hip, new_knee, new_hip, thick)
        self.carry("calf_" + letter, ankle, knee, foot[:3, 3], new_knee, thick)
        heading = unit((j["ball_" + letter] - ankle) * [1, 1, 0]) if "ball_" + letter in j else np.array([1.0, 0, 0])
        old = frame(ankle, heading, np.cross([0, 0, 1.0], heading), [0, 0, 1])
        self.moves["foot_" + letter] = self.moves["ball_" + letter] = foot @ np.diag([1, 1, foot[2, 3] / ankle[2], 1]) @ np.linalg.inv(old)

    def torso(self, p):
        t, z = self.trunk, p[:, 2]
        out = np.stack([p[:, 0] + np.interp(z, *t["x"]), p[:, 1] * t["wide"], np.interp(z, *t["z"]) + np.maximum(z - t["z"][0][-1], 0)], -1)
        out[:, :2] *= t["girth"]
        return out

    def place(self, part):
        """Points and normals of a part in our bind pose."""
        p = (part["points"] - [0, 0, self.ground]) * self.size

        def moved(p):
            out = np.zeros_like(p)
            for b, name in enumerate(part["names"]):
                w = part["weights"][:, b:b + 1]
                if not w.any():
                    continue
                if name == "head":
                    q = p + self.skull
                elif name == "neck_01":
                    q = (self.torso(p) + p + self.skull) / 2
                elif name in self.moves:
                    q = p @ self.moves[name][:3, :3].T + self.moves[name][:3, 3]
                    if name in self.turns:
                        wrist, axis, length, angle = self.turns[name]
                        a = angle * np.clip(1 - ((q - wrist) @ axis) / length, 0, 1)[:, None]
                        d = q - wrist
                        q = wrist + d * np.cos(a) + np.cross(axis, d) * np.sin(a) + axis * (d @ axis)[:, None] * (1 - np.cos(a))
                else:
                    q = self.torso(p)
                out += q * w
            return out
        at = moved(p)
        # The normals follow the two directions across them.
        n = part["normals"]
        side = unit(np.cross(n, np.where(np.abs(n[:, 2:]) < .9, [[0, 0, 1.0]], [[1.0, 0, 0]])))
        other = np.cross(n, side)
        return at, unit(np.cross(moved(p + side * .05) - at, moved(p + other * .05) - at))

    def weights_of(self, part, at):
        names = ["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "head"] + [f"{b}_{s}" for s in "lr" for b in ("clavicle", "upperarm", "lowerarm", "hand", "thigh", "calf", "foot", "ball")]
        names += [f"{f.lower()}_0{i}_{s}" for s in "lr" for f in FINGERS for i in (1, 2, 3)]
        w = np.zeros((len(at), len(names)))
        for b, name in enumerate(part["names"]):
            w[:, names.index(re.sub(r"^\w+_00_", "hand_", name).replace("_04_", "_03_"))] += part["weights"][:, b]
        self.body = type("Names", (), {"names": names})
        return self.skin(at, w)
