"""Writes a skinned .glb. Its axes are chosen so that Unreal's import gives the game's body frame without a turn:
centimetres, x forward, y right, z up. All bones hang on Root, because the game places every one of them itself.
"""
import json
import struct

import numpy as np

from human import BONES, flip


def quaternion(m):
    from scipy.spatial.transform import Rotation
    return Rotation.from_matrix(m).as_quat()


def to_gltf(m):
    """A bind matrix of the work frame, in metres and glTF's axes: x forward, y up, z right."""
    g = flip(m)[np.ix_([0, 2, 1, 3], [0, 2, 1, 3])].copy()
    g[:3, 3] /= 100
    return g


def corners(points, faces, uvs, face_uvs, weights, normals):
    """Splits points where the texture has a seam. normals are per point. Returns arrays and triangles."""
    key, index, tris = {}, [], []
    for f, t in zip(faces, face_uvs):
        ids = []
        for a, b in zip(f, t):
            k = (int(a), int(b))
            if k not in key:
                key[k] = len(index)
                index.append(k)
            ids.append(key[k])
        tris += [(ids[0], ids[i], ids[i + 1]) for i in range(1, len(ids) - 1)]
    index = np.array(index)
    return points[index[:, 0]], normals[index[:, 0]], uvs[index[:, 1]], weights[index[:, 0]], np.array(tris)


def write(path, name, sections, bind, extras=None):
    """sections: material name to (points, normals, uvs with v upwards, weights, triangles) in the work frame.
    Tangents are left out on purpose: Unreal makes its own, the same way as for every other mesh."""
    doc = {"asset": {"version": "2.0", "generator": "Peak Tools/assets/build_people.py"}, "scene": 0, "scenes": [{"nodes": [0, 1]}],
           "nodes": [], "meshes": [{"name": name, "primitives": []}], "skins": [], "materials": [], "accessors": [], "bufferViews": []}
    if extras:
        doc["asset"]["extras"] = extras
    blob = bytearray()

    def add(array, kind, target=None, bounds=False):
        while len(blob) % 4:
            blob.append(0)
        view = {"buffer": 0, "byteOffset": len(blob), "byteLength": array.nbytes}
        if target:
            view["target"] = target
        doc["bufferViews"].append(view)
        blob.extend(array.tobytes())
        code = {np.dtype(np.float32): 5126, np.dtype(np.uint8): 5121, np.dtype(np.uint16): 5123, np.dtype(np.uint32): 5125}[array.dtype]
        a = {"bufferView": len(doc["bufferViews"]) - 1, "componentType": code, "count": len(array), "type": kind}
        if bounds:
            a["min"], a["max"] = array.min(0).tolist(), array.max(0).tolist()
        doc["accessors"].append(a)
        return len(doc["accessors"]) - 1

    turn = lambda v: np.stack([v[:, 0], v[:, 2], -v[:, 1]], 1)
    for material, (p, n, uv, w, tris) in sections.items():
        order = np.argsort(-w, 1)[:, :4]
        share = np.take_along_axis(w, order, 1)
        share = np.round(share / share.sum(1, keepdims=True) * 65535)
        share[:, 0] += 65535 - share.sum(1)
        order = np.where(share > 0, order, 0)
        uv = np.stack([uv[:, 0], 1 - uv[:, 1]], 1)
        n = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
        gp, gn = turn(p) / 100, turn(n)
        doc["materials"].append({"name": material, "pbrMetallicRoughness": {"metallicFactor": 0, "roughnessFactor": .85}})
        doc["meshes"][0]["primitives"].append({"attributes": {
            "POSITION": add(gp.astype(np.float32), "VEC3", 34962, True), "NORMAL": add(gn.astype(np.float32), "VEC3", 34962),
            "TEXCOORD_0": add(uv.astype(np.float32), "VEC2", 34962),
            "JOINTS_0": add(order.astype(np.uint8), "VEC4", 34962), "WEIGHTS_0": add(share.astype(np.uint16), "VEC4", 34962)},
            "indices": add(tris.astype(np.uint16 if len(p) < 65535 else np.uint32).ravel()[:, None], "SCALAR", 34963), "material": len(doc["materials"]) - 1})
        doc["accessors"][doc["meshes"][0]["primitives"][-1]["attributes"]["WEIGHTS_0"]]["normalized"] = True
    inverse = []
    for i, (bone, m) in enumerate(zip(BONES, bind)):
        g = to_gltf(m)
        node = {"name": bone, "translation": g[:3, 3].tolist(), "rotation": quaternion(g[:3, :3]).tolist()}
        doc["nodes"].append(node)
        inverse.append(np.linalg.inv(g).T.ravel())
    doc["nodes"][0]["children"] = list(range(1, len(BONES)))
    doc["skins"].append({"name": name, "joints": list(range(len(BONES))), "skeleton": 0, "inverseBindMatrices": add(np.array(inverse, np.float32), "MAT4")})
    doc["nodes"].append({"name": name, "mesh": 0, "skin": 0})
    doc["scenes"][0]["nodes"] = [0, len(doc["nodes"]) - 1]
    while len(blob) % 4:
        blob.append(0)
    doc["buffers"] = [{"byteLength": len(blob)}]
    text = json.dumps(doc, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(struct.pack("<III", 0x46546C67, 2, 28 + len(text) + len(blob)) + struct.pack("<II", len(text), 0x4E4F534A) + text
                     + struct.pack("<II", len(blob), 0x004E4942) + bytes(blob))
