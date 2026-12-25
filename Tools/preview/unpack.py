"""Turns one of our models into files that Stage.h maps into memory without knowing glTF or jpg:

    python3 -I Tools/preview/unpack.py ROOT People/Crew OUT      a person of Assets/Built/People
    python3 -I Tools/preview/unpack.py ROOT Weapons/M4A1 OUT     a gun of Assets/manifest/weapons.json

OUT gets mesh.bin and one file for each material with all its mip levels. Everything is in the game's own axes: centimetres,
x forward, y right, z up, and the outside of a triangle a, b, c is where Cross(b - a, c - a) points, by numbers.
Stage.h calls this by itself when a model changed. Needs numpy and Pillow.
"""
import importlib.util
import io
import json
import pathlib
import struct
import sys

import numpy as np
from PIL import Image

DTYPES = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
WIDTHS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
TWO_SIDED, MASKED = 1, 2


class Glb:
    def __init__(self, path):
        data = path.read_bytes()
        size = struct.unpack("<I", data[12:16])[0]
        self.doc, self.blob = json.loads(data[20:20 + size]), data[28 + size:]

    def rows(self, index):
        a = self.doc["accessors"][index]
        view = self.doc["bufferViews"][a["bufferView"]]
        kind, width = np.dtype(DTYPES[a["componentType"]]), WIDTHS[a["type"]]
        start, stride = view.get("byteOffset", 0) + a.get("byteOffset", 0), view.get("byteStride") or kind.itemsize * width
        rows = np.lib.stride_tricks.as_strided(np.frombuffer(self.blob, np.uint8, offset=start), (a["count"], kind.itemsize * width), (stride, 1))
        out = np.ascontiguousarray(rows).view(kind).reshape(a["count"], width)
        return out / np.iinfo(kind).max if a.get("normalized") else out

    def picture(self, texture):
        view = self.doc["bufferViews"][self.doc["images"][self.doc["textures"][texture]["source"]]["bufferView"]]
        start = view.get("byteOffset", 0)
        return Image.open(io.BytesIO(self.blob[start:start + view["byteLength"]]))


def local(node):
    if "matrix" in node:
        return np.array(node["matrix"], float).reshape(4, 4).T
    x, y, z, w = node.get("rotation", [0, 0, 0, 1])
    m = np.eye(4)
    m[:3, :3] = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                 [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
    m[:3, :3] *= np.array(node.get("scale", [1, 1, 1]))
    m[:3, 3] = node.get("translation", [0, 0, 0])
    return m


def walk(doc):
    """Every node with a mesh, with its matrix and its own name."""
    todo = [(i, np.eye(4)) for i in doc["scenes"][doc.get("scene", 0)]["nodes"]]
    while todo:
        index, parent = todo.pop(0)
        node = doc["nodes"][index]
        m = parent @ local(node)
        if "mesh" in node:
            yield node, m
        todo += [(child, m) for child in node.get("children", [])]


def outwards(p, n, tris):
    """The file's triangles run the other way round in our axes. The normals say which way is out."""
    a, b, c = p[tris[:, 0]], p[tris[:, 1]], p[tris[:, 2]]
    if np.sum(np.cross(b - a, c - a) * (n[tris[:, 0]] + n[tris[:, 1]] + n[tris[:, 2]])) < 0:
        tris = tris[:, [0, 2, 1]]
    return tris


def pack(out, name, color, normal, orm, mask):
    """Colour and roughness, then the bumps, occlusion and metal, eight bytes for each point. A mask takes the place of the metal."""
    size = max(p.size[0] for p in (color, normal, orm) if p)
    grid = lambda p: np.asarray(p.convert("RGB").resize((size, size), Image.BILINEAR) if p.size != (size, size) else p.convert("RGB"))
    texels = np.empty((size, size, 8), np.uint8)
    texels[..., :3] = grid(color) if color else 255
    shade = grid(orm) if orm else np.full((size, size, 3), (255, 217, 0), np.uint8)
    texels[..., 3], texels[..., 6] = shade[..., 1], shade[..., 0]
    texels[..., 7] = grid(mask)[..., 0] if mask else shade[..., 2]
    texels[..., 4:6] = grid(normal)[..., :2] if normal else 128
    levels = 0
    with open(out / f"{name}.raw", "wb") as file:
        while True:
            file.write(texels.tobytes())
            levels += 1
            if texels.shape[0] <= 4:
                break
            wide = texels.astype(np.uint16)
            texels = ((wide[0::2, 0::2] + wide[1::2, 0::2] + wide[0::2, 1::2] + wide[1::2, 1::2] + 2) >> 2).astype(np.uint8)
    return size, levels


def text(value, length):
    return value.encode()[:length - 1].ljust(length, b"\0")


def person(root, name):
    folder = root / "Assets" / "Built" / name
    glb = Glb(folder / f"{folder.name}.glb")
    swap = lambda v: v[:, [0, 2, 1]].astype(np.float32)
    parts, pictures = [], []
    primitives = glb.doc["meshes"][0]["primitives"]
    for p in primitives:
        a, material = p["attributes"], glb.doc["materials"][p["material"]]["name"]
        points, normals = swap(glb.rows(a["POSITION"])) * 100, swap(glb.rows(a["NORMAL"]))
        weights = glb.rows(a["WEIGHTS_0"]).astype(np.float32)
        opened = lambda kind: Image.open(folder / f"T_{material}_{kind}.jpg") if (folder / f"T_{material}_{kind}.jpg").exists() else None
        mask = opened("Mask")
        pictures.append((material, opened("Color"), opened("Normal"), opened("ORM"), mask))
        parts.append({"name": material, "part": "", "p": points, "n": normals, "uv": glb.rows(a["TEXCOORD_0"]).astype(np.float32), "joints": glb.rows(a["JOINTS_0"]).astype(np.uint8),
                      "weights": weights / weights.sum(1, keepdims=True), "tris": outwards(points, normals, glb.rows(p["indices"]).reshape(-1, 3).astype(np.uint32)),
                      "texture": len(pictures) - 1, "flags": (TWO_SIDED | MASKED) if mask else 0, "factor": (1, 1, 1, 1, 1)})
    order = np.ix_([0, 2, 1, 3], [0, 2, 1, 3])
    skin, bones = glb.doc["skins"][0], []
    for joint, m in zip(skin["joints"], glb.rows(skin["inverseBindMatrices"])):
        m = m.reshape(4, 4).T.astype(float)[order]
        m[:3, 3] *= 100
        bones.append((glb.doc["nodes"][joint]["name"], m[:3].astype(np.float32)))
    return parts, pictures, bones


def gun(root, name):
    entry = next(e for e in json.loads((root / "Assets" / "manifest" / "weapons.json").read_text()) if e["id"] == name)
    where = importlib.util.spec_from_file_location("fetch", root / "Tools" / "assets" / "fetch.py")
    fetch = importlib.util.module_from_spec(where)
    where.loader.exec_module(fetch)
    for file in entry["files"]:
        problem = fetch.fetch(file)
        if problem:
            raise SystemExit(problem)
    glb = Glb(fetch.place_of(next(f for f in entry["files"] if f["path"] == entry["main"])))
    place, parts, pictures, known = entry["place"], [], [], {}
    angle = np.radians(place["yaw_deg"])
    turn = np.array([[np.cos(angle), -np.sin(angle), 0], [np.sin(angle), np.cos(angle), 0], [0, 0, 1]])
    for node, m in walk(glb.doc):
        for p in glb.doc["meshes"][node["mesh"]]["primitives"]:
            a = p["attributes"]
            points = (glb.rows(a["POSITION"]) @ m[:3, :3].T + m[:3, 3])[:, [0, 2, 1]] * 100 @ turn.T * place["scale"] + place["offset_cm"]
            normals = (glb.rows(a["NORMAL"]) @ m[:3, :3].T)[:, [0, 2, 1]] @ turn.T
            tris = (glb.rows(p["indices"]).ravel() if "indices" in p else np.arange(len(points))).reshape(-1, 3).astype(np.uint32)
            material = glb.doc["materials"][p["material"]] if "material" in p else {}
            look = material.get("pbrMetallicRoughness", {})
            texture = -1
            if "baseColorTexture" in look:
                if p["material"] not in known:
                    known[p["material"]] = len(pictures)
                    seen = lambda key, holder: glb.picture(holder[key]["index"]) if key in holder else None
                    pictures.append((f"{entry['id'].split('/')[1]}{p['material']}", seen("baseColorTexture", look), seen("normalTexture", material), seen("metallicRoughnessTexture", look), None))
                texture = known[p["material"]]
            parts.append({"name": material.get("name", "plain"), "part": entry.get("parts", {}).get(node.get("name", ""), ""), "p": points.astype(np.float32), "n": normals.astype(np.float32),
                          "uv": glb.rows(a["TEXCOORD_0"]).astype(np.float32) if "TEXCOORD_0" in a else np.zeros((len(points), 2), np.float32), "joints": np.zeros((len(points), 4), np.uint8),
                          "weights": np.tile(np.array([1, 0, 0, 0], np.float32), (len(points), 1)), "tris": outwards(points, normals, tris), "texture": texture,
                          "flags": TWO_SIDED if material.get("doubleSided") else 0,
                          "factor": (*look.get("baseColorFactor", [1, 1, 1, 1])[:3], look.get("roughnessFactor", 1), look.get("metallicFactor", 1))})
    return parts, pictures, []


def main():
    root, name, out = pathlib.Path(sys.argv[1]), sys.argv[2], pathlib.Path(sys.argv[3])
    out.mkdir(parents=True, exist_ok=True)
    parts, pictures, bones = person(root, name) if name.startswith("People/") else gun(root, name)
    sizes = [pack(out, *p) for p in pictures]
    vertices, triangles = sum(len(p["p"]) for p in parts), sum(len(p["tris"]) for p in parts)
    with open(out / "mesh.part", "wb") as file:
        file.write(b"PEAKPRV1" + struct.pack("<5I", len(bones), len(parts), vertices, triangles, len(pictures)))
        for bone, m in bones:
            file.write(text(bone, 32) + m.tobytes())
        at = first = 0
        for p in parts:
            file.write(text(p["name"], 32) + text(p["part"], 32) + struct.pack("<2IiI5f", at, len(p["tris"]), p["texture"], p["flags"], *p["factor"]))
            p["tris"] = p["tris"] + np.uint32(first)
            at, first = at + len(p["tris"]), first + len(p["p"])
        for (picture, *_), (size, levels) in zip(pictures, sizes):
            file.write(text(picture + ".raw", 64) + struct.pack("<2I", size, levels))
        for key in ("p", "n", "uv", "joints", "weights", "tris"):
            file.write(np.concatenate([p[key] for p in parts]).tobytes())
    (out / "mesh.part").replace(out / "mesh.bin")


if __name__ == "__main__":
    main()
