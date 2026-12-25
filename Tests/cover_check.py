"""Compares what stops a bullet with what is drawn, for every model that people can hide behind.

    python Tests/cover_check.py [--pictures FOLDER] [--built FOLDER] [words of the names]

Needs numpy, scipy, pillow and a C++20 compiler. Looks at each model from the front, the side and above. "air" is the
share of the drawn outline that is only box, "through" the share that is drawn with no box behind it; both leave out
what is within 3 cm of the other outline. Slabs, sofas and armchairs must stay below 5 % each way, and chairs, shelves and
the like below 10 % air; the others are printed to be looked at.
"""
import argparse
import json
import os
import pathlib
import re
import struct
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

ROOT = pathlib.Path(__file__).resolve().parents[1]
# Things that one shoots through: their thin parts may let a bullet pass, but no air may stop one.
THIN = ("DiningChair", "GymMachine", "ShopShelf", "BusStop", "Trolley", "FoldingTable")
VIEWS = {"front": (0, 2), "side": (1, 2), "top": (0, 1)}


def glb(path):
    data = path.read_bytes()
    length = struct.unpack("<I", data[12:16])[0]
    scene, blob = json.loads(data[20:20 + length]), data[28 + length:]

    def read(index):
        a = scene["accessors"][index]
        view = scene["bufferViews"][a["bufferView"]]
        kind, width = {5126: "<f4", 5125: "<u4", 5123: "<u2", 5121: "u1"}[a["componentType"]], {"SCALAR": 1, "VEC3": 3}[a["type"]]
        return np.frombuffer(blob, kind, a["count"] * width, view.get("byteOffset", 0) + a.get("byteOffset", 0)).reshape(-1, width)

    out = []
    for node in scene["nodes"]:
        if "mesh" not in node:
            continue
        assert not {"rotation", "matrix", "scale"} & set(node), path
        for part in scene["meshes"][node["mesh"]]["primitives"]:
            p = read(part["attributes"]["POSITION"]).astype(float) + node.get("translation", [0, 0, 0])
            out.append(p[read(part["indices"]).ravel().astype(int)].reshape(-1, 3, 3))
    p = np.concatenate(out) * 100
    return np.stack([p[..., 0], p[..., 2], p[..., 1]], -1)  # glTF has y up, and the layout is left-handed


def dump():
    with tempfile.TemporaryDirectory() as folder:
        program = pathlib.Path(folder) / "dump"
        subprocess.run([os.environ.get("CXX", "g++"), "-std=c++20", "-O1", f"-I{ROOT / 'Source/Peak/Core'}", str(ROOT / "Tests/CoverDump.cpp"), "-o", str(program)], check=True)
        return subprocess.run([str(program)], check=True, capture_output=True, text=True).stdout.splitlines()


def turn(a, b, c):
    return (b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0])


def hull(points):
    points = sorted(map(tuple, points))
    out = []
    for run in (points, points[::-1]):
        start = len(out)
        for q in run:
            while len(out) >= start + 2 and turn(out[-2], out[-1], q) <= 0:
                out.pop()
            out.append(q)
        out.pop()
    return out


def drawn(place, meshes, built):
    asset, v = place[1], np.array(place[2:], float)
    at, axes, scale, turn, offset, size = v[:3], v[3:12].reshape(3, 3), v[12:15], v[15], v[16:19], v[19:22]
    p = glb(built / asset.split("/")[1] / f"{asset.split('/')[1]}.glb") if asset != "-" else meshes[place[0]]
    p = p * size * ([-1, -1, 1] if turn else [1, 1, 1]) + offset
    return (p * scale) @ axes + at


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("names", nargs="*")
    parser.add_argument("--pictures", type=pathlib.Path)
    parser.add_argument("--built", type=pathlib.Path, default=ROOT / "Assets" / "Built" / "Props")
    options = parser.parse_args()
    code = (ROOT / "Source/Peak/Core/PropModels.h").read_text(encoding="utf-8")
    code = code[code.index("enum class PropKind"):]
    kinds = re.sub(r"//.*", "", code[:code.index("Count\n")])
    kinds = re.findall(r"\w+", kinds[kinds.index("{"):])
    sets, meshes, mesh = [], {}, None
    for line in dump():
        word, *rest = line.split()
        if word == "set":
            sets.append(([], []))
        elif word == "box":
            sets[-1][0].append(np.array(rest, float).reshape(8, 3))
        elif word == "model":
            sets[-1][1].append(rest)
        elif word == "mesh":
            mesh = meshes.setdefault(rest[0], [])
        else:
            mesh.append(np.array(rest, float).reshape(3, 3))
    meshes = {k: np.array(v) for k, v in meshes.items()}
    failed = 0
    for boxes, places in sets:
        name = kinds[int(places[0][0])] + (f" ({places[0][1].split('/')[1]})" if places[0][1] != "-" else "")
        if options.names and not any(w.lower() in name.lower() for w in options.names):
            continue
        parts = [drawn(place, meshes, options.built) for place in places]
        p = np.concatenate(parts)
        low, high = np.minimum(p.min((0, 1)), np.min(boxes, (0, 1))) - 8, np.maximum(p.max((0, 1)), np.max(boxes, (0, 1))) + 8
        sharp = min(4.0, 1400 / (high - low).max())  # dots per cm
        line, bad, thin = f"{name:32}", False, name.startswith(THIN)
        for view, (a, b) in VIEWS.items():
            pictures = []
            for shapes in ([hull(box[:, [a, b]]) for box in boxes], p[:, :, [a, b]]):
                picture = Image.new("1", (int((high[a] - low[a]) * sharp), int((high[b] - low[b]) * sharp)))
                draw = ImageDraw.Draw(picture)
                for shape in shapes:
                    draw.polygon([((x - low[a]) * sharp, (high[b] - y) * sharp) for x, y in shape], fill=1)
                pictures.append(np.array(picture))
            box, seen = pictures
            near = lambda m: ndimage.distance_transform_edt(~m) <= 3 * sharp
            air, through = (box & ~near(seen)).sum() / seen.sum(), (seen & ~near(box)).sum() / seen.sum()
            line += f"  {view}: air {air:4.0%} through {through:4.0%}"
            bad |= max(air, through) > .05
            failed += thin and air > .1
            if options.pictures:
                options.pictures.mkdir(parents=True, exist_ok=True)
                shown = np.stack([box & ~seen, seen & box, seen & ~box], -1) * np.uint8(200) + np.uint8(40)
                Image.fromarray(shown).save(options.pictures / f"{name.split()[0]}_{view}.png")
        strict = name.startswith(("SlabPiece", "Sofa", "Armchair"))
        failed += strict and bad
        print(line + ("  FAILED" if strict and bad else "  look" if bad else ""), flush=True)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
