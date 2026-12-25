"""Gives the sleeves an inner face at the elbow. The simulated cloth folds over itself there, and when the arm bends the fold
opens: one looked at the back of the cloth, which is not drawn, so there was a dark gap. The inner face has the same points,
turned around, so neither the shape of the person nor what bullets hit changes.

    python Tools/assets/people/lining.py [names]

Without names, the guard. Changes Assets/Built/People/<name>/<name>.glb and its entry in the manifest in place. Run it once after build_people.py; it leaves a lined model alone.
"""
import hashlib
import json
import pathlib
import struct
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import glb
from human import BONES, SIDES, unit

MANIFEST = HERE.parents[2] / "Assets" / "manifest" / "people.json"
REACH, THICK = 10.0, 0.03  # cm along the arm to both sides of the joint, cm between the two faces


def lining(points, normals, uvs, weights, tris, frame, side):
    """Points, normals, texture coordinates, weights and triangles of the inside of the cloth near the joint."""
    arm = [i for i, b in enumerate(BONES) if b.startswith(side) and ("Arm" in b or "Forearm" in b or "Elbow" in b)]
    along = ((points - frame[:3, 3]) @ frame[:3, :3])[:, 2]
    ours = (weights[:, arm].sum(1) > .9) & (np.abs(along) < REACH)
    used, faces = np.unique(tris[ours[tris].all(1)], return_inverse=True)
    inward = -unit(normals[used])
    return points[used] + inward * THICK, inward, uvs[used], weights[used], faces.reshape(-1, 3)[:, ::-1]


def main():
    from pictures import BUILT, Model
    for name in sys.argv[1:] or ["Crew"]:
        model = Model(name)
        bind = [np.linalg.inv(m) for m in model.inverse]
        if model.doc["asset"].get("extras", {}).get("lined"):
            continue
        sections, lined = {}, {}
        for material, (p, n, uv, w, tris) in model.sections.items():
            uv = np.column_stack([uv[:, 0], 1 - uv[:, 1]])
            for side in SIDES if material.endswith("Cloth") else ():
                add = lining(p, n, uv, w, tris, bind[BONES.index(side + "Elbow")], side)
                tris = np.concatenate([tris, add[4] + len(p)])
                p, n, uv, w = (np.concatenate([a, b]) for a, b in zip((p, n, uv, w), add))
                lined[material] = lined.get(material, 0) + len(add[4])
                print(name, material, side, len(add[4]), "triangles")
            sections[material] = p, n, uv, w, tris
        path = BUILT / name / f"{name}.glb"
        glb.write(path, name, sections, bind)
        raw = path.read_bytes()
        size = struct.unpack("<I", raw[12:16])[0]
        doc = json.loads(raw[20:20 + size])
        doc["asset"]["extras"] = {"lined": lined}  # the last triangles of each; outline/meshes.py leaves them out
        text = json.dumps(doc, separators=(",", ":")).encode()
        text += b" " * (-len(text) % 4)
        rest = raw[20 + size:]
        path.write_bytes(struct.pack("<III", 0x46546C67, 2, 20 + len(text) + len(rest)) + struct.pack("<II", len(text), 0x4E4F534A) + text + rest)
        known = json.loads(MANIFEST.read_text(encoding="utf-8"))
        entry = next(e for e in known if e["id"] == f"People/{name}")
        file = next(f for f in entry["files"] if f["path"] == entry["main"])
        file["sha256"], file["bytes"] = hashlib.sha256(path.read_bytes()).hexdigest(), path.stat().st_size
        count = entry["triangles"]
        count["whole"], count["sleeves inside"] = count["whole"] + sum(lined.values()), sum(lined.values())
        MANIFEST.write_text(json.dumps(known, indent=1) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
