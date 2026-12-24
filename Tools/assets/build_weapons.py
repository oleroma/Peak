"""Changes two of the real guns so that they are the ones the game plays with, and writes them to Assets/Built/Weapons.

    python Tools/assets/build_weapons.py FOLDER     FOLDER has carbine.glb and pump_shotgun.glb as listed in SOURCES

The M4A1 gets a 30 round magazine, a barrel of the right length and sights 6.6 cm over the bore with a ring that one can
see through from the game's eye. The 870 loses its pistol grip, because the hand holds the wrist of the stock, and gets
rifle sights. All numbers are in the gun's frame of Weapons.h: centimetres, x forward, y right, z up. Needs numpy.
"""
import hashlib
import json
import pathlib
import sys

import numpy as np

import glb

ROOT = pathlib.Path(__file__).resolve().parents[2]
REPOSITORY = "https://raw.githubusercontent.com/zees-games/fc-weapons"
SOURCES = {
    "carbine.glb": ("f2f78b772cb64f67e0cf89e1690ba11d94f6e683", "b7e63afa3a20080fa5f1492fca2e0256ff811cc1fa5bc886a56cb2a3ff727536"),
    "pump_shotgun.glb": ("3b80e101ec41f399c57606453ae2f73106b52c2f", "bcf18b923bdc6f70c443c5488654bd5a9d250274cbf131af351c343915856c93")}


class Gun:
    def __init__(self, path, place):
        if hashlib.sha256(path.read_bytes()).hexdigest() != SOURCES[path.name][1]:
            raise SystemExit(f"{path} is not the file from {REPOSITORY}/{SOURCES[path.name][0]}")
        self.model = glb.Model(path)
        self.document = json.loads(json.dumps(self.model.json))
        data = path.read_bytes()
        self.binary = bytearray(data[28 + int.from_bytes(data[12:16], "little"):])
        self.place = place
        if any(key in node for node in self.document["nodes"] if "mesh" in node for key in ("matrix", "rotation", "scale", "translation")):
            raise SystemExit("the parts of this file are moved, which is not expected")

    def to_game(self, p):
        """glTF to Unreal's (x, z, y), then the place: scale, a quarter turn and an offset."""
        g = p[:, [0, 2, 1]] * 100 * self.place["scale"]
        return np.stack([-g[:, 1], g[:, 0], g[:, 2]], 1) + self.place["offset_cm"]

    def to_file(self, g):
        g = (g - self.place["offset_cm"]) / (100 * self.place["scale"])
        return np.stack([g[:, 1], g[:, 2], -g[:, 0]], 1)

    def part(self, name):
        """Corners of all triangles with position, normal and uv, eight numbers each."""
        node = next(n for n in self.document["nodes"] if n.get("name") == name)
        primitive, = self.document["meshes"][node["mesh"]]["primitives"]
        of = lambda key: np.array(self.model.accessor(primitive["attributes"][key]), float).reshape(-1, 2 if key == "TEXCOORD_0" else 3)
        order = np.array(self.model.accessor(primitive["indices"])).astype(int)
        return np.concatenate([self.to_game(of("POSITION")), of("NORMAL"), of("TEXCOORD_0")], 1)[order].reshape(-1, 3, 8)

    def store(self, name, triangles, material):
        """Writes a part, in place of the one with this name or as a new one. Equal corners are shared."""
        corners, order = np.unique(triangles.reshape(-1, 8).round(5), axis=0, return_inverse=True)
        views, accessors = self.document["bufferViews"], self.document["accessors"]

        def add(values, kind, component, target, **more):
            self.binary.extend(b"\0" * (-len(self.binary) % 4))
            views.append({"buffer": 0, "byteOffset": len(self.binary), "byteLength": values.nbytes, "target": target})
            self.binary.extend(values.tobytes())
            accessors.append({"bufferView": len(views) - 1, "componentType": component, "count": len(values), "type": kind, **more})
            return len(accessors) - 1
        at = self.to_file(corners[:, :3]).astype("<f4")
        attributes = {"POSITION": add(at, "VEC3", 5126, 34962, min=at.min(0).tolist(), max=at.max(0).tolist()),
                      "NORMAL": add((corners[:, 3:6] / np.linalg.norm(corners[:, 3:6], axis=1, keepdims=True)).astype("<f4"), "VEC3", 5126, 34962),
                      "TEXCOORD_0": add(corners[:, 6:].astype("<f4"), "VEC2", 5126, 34962)}
        mesh = {"name": name, "primitives": [{"attributes": attributes, "indices": add(order.ravel().astype("<u4"), "SCALAR", 5125, 34963), "material": material}]}
        self.document["meshes"].append(mesh)
        node = next((n for n in self.document["nodes"] if n.get("name") == name), None)
        if node is None:
            node = {"name": name}
            self.document["nodes"].append(node)
            self.document["scenes"][0]["nodes"].append(len(self.document["nodes"]) - 1)
        node["mesh"] = len(self.document["meshes"]) - 1

    def drop(self, *names):
        for node in self.document["nodes"]:
            if node.get("name") in names:
                node.pop("mesh")

    def save(self, name):
        """Without what no part uses any more."""
        meshes = [self.document["meshes"][n["mesh"]] for n in self.document["nodes"] if "mesh" in n]
        for index, node in enumerate(n for n in self.document["nodes"] if "mesh" in n):
            node["mesh"] = index
        self.document["meshes"] = meshes
        used = sorted({i for m in meshes for p in m["primitives"] for i in [*p["attributes"].values(), p["indices"]]})
        accessors = [self.document["accessors"][i] for i in used]
        for m in meshes:
            for p in m["primitives"]:
                p["indices"] = used.index(p["indices"])
                p["attributes"] = {key: used.index(i) for key, i in p["attributes"].items()}
        self.document["accessors"] = accessors
        holders = accessors + [i for i in self.document["images"] if "bufferView" in i]
        kept, binary = sorted({h["bufferView"] for h in holders}), bytearray()
        views = []
        for i in kept:
            view = dict(self.document["bufferViews"][i])
            start = view.get("byteOffset", 0)
            binary.extend(b"\0" * (-len(binary) % 4))
            view["byteOffset"] = len(binary)
            binary.extend(self.binary[start:start + view["byteLength"]])
            views.append(view)
        for h in holders:
            h["bufferView"] = kept.index(h["bufferView"])
        self.document["bufferViews"], self.document["buffers"] = views, [{"byteLength": len(binary)}]
        path = ROOT / "Assets" / "Built" / "Weapons" / name
        path.parent.mkdir(parents=True, exist_ok=True)
        glb.write_glb(path, self.document, bytes(binary))
        print(f"{name}: {path.stat().st_size} bytes, sha256 {hashlib.sha256(path.read_bytes()).hexdigest()}")


def cut(triangles, height):
    """Splits triangles along a level, so that what is below can be bent."""
    out = [triangles[(triangles[:, :, 2] >= height).all(1) | (triangles[:, :, 2] <= height).all(1)]]
    for t in triangles[(triangles[:, :, 2] > height).any(1) & (triangles[:, :, 2] < height).any(1)]:
        above = t[:, 2] > height
        lone = int(np.argmax(above)) if above.sum() == 1 else int(np.argmax(~above))
        a, b, c = t[lone], t[(lone + 1) % 3], t[(lone + 2) % 3]
        ab, ac = (a + (e - a) * ((height - a[2]) / (e[2] - a[2])) for e in (b, c))
        out.append(np.array([[a, ab, ac], [ab, b, c], [ab, c, ac]]))
    return np.concatenate(out)


def hull(corners, faces, smooth=False):
    """Triangles from flat faces, given counter-clockwise from outside as seen with y to the right in Unreal's frame."""
    middle, out = np.mean(corners, 0), []
    for face in faces:
        p = np.array([corners[i] for i in face], float)
        n = np.cross(p[1] - p[0], p[2] - p[0])
        n /= np.linalg.norm(n)
        if np.dot(n, p.mean(0) - middle) < 0:
            p, n = p[::-1], -n
        # Normals are glTF's: x is our y, y is up, and z is backwards. Its corners go round the other way than ours.
        normal = [n[1], n[2], -n[0]]
        out += [[[*q, *normal, 0, 0] for q in (p[0], p[k + 1], p[k])] for k in range(1, len(p) - 1)]
    return np.array(out)


def bar(low_x, low_z, high_x, high_z, width, y=0.0, top=None):
    """A block standing on low_x (from, to) at low_z, up to high_x at high_z. top is its width up there."""
    w, t = width / 2, (width if top is None else top) / 2
    c = [(low_x[0], y - w, low_z), (low_x[1], y - w, low_z), (low_x[1], y + w, low_z), (low_x[0], y + w, low_z),
         (high_x[0], y - t, high_z), (high_x[1], y - t, high_z), (high_x[1], y + t, high_z), (high_x[0], y + t, high_z)]
    return hull(c, [(0, 1, 2, 3), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)])


def ring(x, z, inner, wall, depth, around=32):
    parts = []
    angle = np.linspace(0, 2 * np.pi, around + 1)
    for a, b in zip(angle, angle[1:]):
        at = lambda r, t, side: (x + side * depth / 2, r * np.sin(t), z + r * np.cos(t))
        c = [at(r, t, s) for s in (-1, 1) for r, t in ((inner, a), (inner + wall, a), (inner + wall, b), (inner, b))]
        parts.append(hull(c, [(0, 1, 2, 3), (4, 5, 6, 7), (0, 3, 7, 4), (1, 2, 6, 5)]))
    return np.concatenate(parts)


def m4a1(folder):
    gun = Gun(folder / "carbine.glb", {"scale": .92, "offset_cm": np.array([-4.2, 0, -4.702])})
    body = gun.part("body")
    beyond = body[:, :, 0] > 34.75  # between the front sight and the flash hider
    body[:, :, 0] += beyond * (50.5 - body[:, :, 0].max())
    gun.store("body", body, 0)

    # The magazine is one for 20 rounds. The part that shows gets longer and curves forward, the floor plate stays as it is.
    magazine = gun.part("magazine")
    top, plate, length = -9.0, .65, 9.3
    for level in np.arange(top, -12.6, -.9):
        magazine = cut(magazine, level)
    low = magazine[:, :, 2].min()
    flat = magazine.reshape(-1, 8)
    down = np.maximum(top - flat[:, 2], 0)
    straight = top - low - plate
    along = np.where(down < straight, down * (length - plate) / straight, length - plate + down - straight)
    bend = np.radians(14) * np.minimum(along / length, 1)
    radius = length / np.radians(14)
    axis = np.where(along > 0, flat[:, 0] - 7.0, 0)
    curved = along > 0
    flat[curved, 0] = (7.0 + axis * np.cos(bend) + radius * (1 - np.cos(bend)))[curved]
    flat[curved, 2] = (top - radius * np.sin(bend) + axis * np.sin(bend))[curved]
    flat[curved, 5], flat[curved, 4] = (flat[:, 5] * np.cos(bend) - flat[:, 4] * np.sin(bend))[curved], (flat[:, 4] * np.cos(bend) + flat[:, 5] * np.sin(bend))[curved]
    gun.store("magazine", magazine, 0)

    gun.drop("rear_base", "rear_ring", "front_tower", "front_post")
    gun.store("rear_sight", np.concatenate([
        bar((-4.2, -1.0), 2.95, (-4.0, -1.2), 3.75, 2.1), bar((-5.3, -1.6), 3.75, (-5.3, -3.0), 4.6, 1.3, top=1.0), bar((-5.25, -4.2), 4.6, (-5.2, -4.8), 5.86, 1.0, top=.6),
        ring(-5.0, 6.6, .7, .16, .5)]), 1)
    gun.store("front_sight", np.concatenate([
        bar((30.6, 33.4), .4, (31.0, 32.6), 5.4, 1.1, top=.9),
        *(bar((31.1, 32.4), 5.3, (31.4, 32.1), 7.1, .26, y=side * .72) for side in (-1, 1)), bar((31.0, 32.6), 5.0, (31.0, 32.5), 5.45, 1.7),
        bar((31.55, 31.8), 5.3, (31.55, 31.8), 6.6, .2)]), 1)
    gun.save("M4A1.glb")


def m870(folder):
    gun = Gun(folder / "pump_shotgun.glb", {"scale": .92, "offset_cm": np.array([1.362, 0, -5.129])})
    body = gun.part("body")
    flat = body.reshape(-1, 8)
    # What hangs under the line from the trigger guard to the stock is pressed into it.
    under = -4.3 + .24 * (flat[:, 0] + 3.3)
    grip = (flat[:, 0] > -15) & (flat[:, 0] < -3.05) & (flat[:, 2] < under)
    flat[grip, 0] = np.clip(flat[:, 0] + .5 * (under - flat[:, 2]), -10.5, -3.6)[grip]  # it leans back
    flat[grip, 2] = (under + (flat[:, 2] - under) * .05)[grip]
    # The bead on the barrel becomes a blade.
    bead = (flat[:, 0] > 50) & (flat[:, 2] > 1.2)
    flat[bead, 2] = 1.2
    gun.store("body", body, 0)
    pump = gun.part("shotgunpomp")
    pump[:, :, 0] -= 4.5  # to where the hand is
    gun.store("shotgunpomp", pump, 0)
    gun.drop("rear_notch-1", "rear_notch1")
    gun.store("rear_sight", np.concatenate([
        bar((9.2, 13.4), 1.3, (9.5, 12.9), 2.1, 1.5), *(bar((9.5, 10.6), 2.05, (9.5, 10.2), 3.05, .5, y=side * .5) for side in (-1, 1))]), 1)
    gun.store("front_sight", np.concatenate([bar((54.4, 60.2), .95, (57.6, 59.8), 2.0, .9), bar((57.4, 59.4), 1.95, (58.2, 58.9), 3.0, .24)]), 1)
    gun.save("M870.glb")


if __name__ == "__main__":
    m4a1(pathlib.Path(sys.argv[1]))
    m870(pathlib.Path(sys.argv[1]))
