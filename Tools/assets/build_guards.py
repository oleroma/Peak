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

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "Tools" / "assets" / "people"))
import adopt
import glb
from human import BONES, flip, unit

RAW = "https://raw.githubusercontent.com/"
# name: (file below --sources, title, author, licence, page, where it was taken from)
SOURCES = {
    "tac": ("soldier_tac.glb", "Military tactical suit (LowPolyGameReady)", "DanlyVostok", "CC-BY-4.0", "https://sketchfab.com/3d-models/military-tactical-suit-lowpolygameready-ef698ce36b1545a78ce592dd3db4c7ed",
            RAW + "MoLing14725/Magdump/e5d9ed85f7f51c31ef45c10db2840def8f88d8c8/public/assets/models/characters/soldier_tac.glb"),
    "swat": ("swat.glb", "S.W.A.T. Operator", "SpatialNeglect", "CC-BY-4.0", "https://sketchfab.com/models/9e82fabf26194896b5ad4a364d864eab",
             RAW + "nikolajevs/DPILS/0d7a7507b9ee614bcf947fb56ad4a7b58d4390f5/models/Soldier.glb"),
    "forest": ("enemy_soldier.glb", "Forest soldier", "buh", "CC-BY-4.0", "see Assets/CREDITS.md",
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


# move: parts that their author left lying beside the body, cm.
BASES = {
    "tac": dict(fit=dict(legs=.9, head=(-1.2, 0, 0)), move={7: (-1.5, 0, -21.5)}),
    "swat": dict(fit=dict()),
    "forest": dict(fit=dict(), renamed=palm_first({"Left": (31, 32, 33, 34), "Right": (54, 55, 56, 57)})),
}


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
    return out


class Soldier:
    """One source, already standing in our bind pose. parts: name to points, normals, uv, weights, tris, material."""

    def __init__(self, folder, key, bind):
        how = BASES[key]
        self.key, self.source = key, adopt.Source(folder / SOURCES[key][0], how.get("renamed"))
        self.fit = adopt.Adopted(self.source, bind, **how["fit"])
        self.parts = {}
        for i, p in enumerate(self.source.parts):
            at, normal = self.fit.place(p)
            at = at + how.get("move", {}).get(i, 0)
            v = at[p["tris"]]
            length = np.max([np.linalg.norm(v[:, a] - v[:, b], axis=1) for a, b in ((0, 1), (1, 2), (2, 0))], 0)
            size = np.max(np.ptp(p["points"][p["tris"]], 1), 1) * self.fit.size
            tris = p["tris"][(length < 4 * size + 4) & (size < 40)]  # strayed points draw spikes
            self.parts[i] = dict(points=at, normals=normal, uv=p["uv"], weights=self.fit.weights_of(p, at), tris=tris, material=p["material"], mesh=p["mesh"])


if __name__ == "__main__":
    pass
