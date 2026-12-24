"""The real guns, only read here: to close fingers around their grips and to look right in the pictures."""
import json
import pathlib
import struct

import numpy as np

DTYPES = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
WIDTHS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def read_glb(path):
    data = pathlib.Path(path).read_bytes()
    size = struct.unpack("<I", data[12:16])[0]
    return json.loads(data[20:20 + size]), data[28 + size:]


def accessor(doc, blob, index):
    a = doc["accessors"][index]
    view = doc["bufferViews"][a["bufferView"]]
    kind, width = np.dtype(DTYPES[a["componentType"]]), WIDTHS[a["type"]]
    start, stride = view.get("byteOffset", 0) + a.get("byteOffset", 0), view.get("byteStride") or kind.itemsize * width
    rows = np.lib.stride_tricks.as_strided(np.frombuffer(blob, np.uint8, offset=start), (a["count"], kind.itemsize * width), (stride, 1))
    out = np.ascontiguousarray(rows).view(kind).reshape(a["count"], width)
    return out / np.iinfo(kind).max if a.get("normalized") else out


def triangles(path, place):
    """All corners of all triangles in the gun's frame, y to the left (work frame, cm), with uv, material and the document."""
    doc, blob = read_glb(path)
    out = []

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

    def walk(index, parent):
        node = doc["nodes"][index]
        m = parent @ local(node)
        if "mesh" in node:
            for part in doc["meshes"][node["mesh"]]["primitives"]:
                p = accessor(doc, blob, part["attributes"]["POSITION"]) @ m[:3, :3].T + m[:3, 3]
                game = p[:, [0, 2, 1]] * 100.0
                a = np.radians(place["yaw_deg"])
                game = np.stack([game[:, 0] * np.cos(a) - game[:, 1] * np.sin(a), game[:, 0] * np.sin(a) + game[:, 1] * np.cos(a), game[:, 2]], 1)
                game = game * place["scale"] + place["offset_cm"]
                order = accessor(doc, blob, part["indices"]).ravel() if "indices" in part else np.arange(len(p))
                uv = accessor(doc, blob, part["attributes"]["TEXCOORD_0"]) if "TEXCOORD_0" in part["attributes"] else np.zeros((len(p), 2))
                out.append((game[order] * [1, -1, 1], uv[order], part.get("material", 0)))
        for child in node.get("children", []):
            walk(child, m)

    for index in doc["scenes"][doc.get("scene", 0)]["nodes"]:
        walk(index, np.eye(4))
    return out, doc, blob


def load(name, assets):
    entry = next(e for e in json.loads((pathlib.Path(assets) / "manifest" / "weapons.json").read_text()) if e["id"] == "Weapons/" + name)
    folder = "Downloaded" if any("url" in f for f in entry["files"]) else "Built"
    return triangles(pathlib.Path(assets) / folder / entry["main"], entry["place"])
