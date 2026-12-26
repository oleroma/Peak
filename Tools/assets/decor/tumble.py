"""Lets the furniture of a room go when its tower tips, and writes down where everything comes to rest.

    python Tools/assets/decor/tumble.py [scene ...]        needs mujoco, coacd and trimesh, and the models from fetch.py

tumble.json holds the rooms as they were furnished: their size, the way down, and what stood where. A name with ! is screwed down. With a
"corner" all places are those of the storey, and so is the result. "boxes" are columns and walls inside, "lanes" are ways that stay free:
what comes to rest in one is taken out, and the room falls again without it. "plates" are the pieces of a floor that bent and cracked: the
corners [x, y, z] of each on top; whatever is furnished stands on them, and "under" says how far below them the next floor is. The floor tips from level to its last
angle, with a jolt when the tower strikes its neighbour; things slide, fall over and lie against each other. The result goes to
Source/Peak/Core/Rooms/Tumbled.h, one list for each scene, so that the game has the same heap on every machine.

Lengths are centimetres in the frame of a storey: x, y on the floor, z up. The physics runs in metres in the frame of the glTF files,
where y is up: (x, y, z) becomes (x, z, y).
"""
import argparse
import json
import math
import pathlib
import pickle
import tempfile

import coacd
import mujoco
import numpy as np
import trimesh

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
BUILT = ROOT / "Assets/Built/Interior"
OUT = ROOT / "Source/Peak/Core/Rooms/Tumbled.h"
PARTS = pathlib.Path(tempfile.gettempdir()) / "peak_tumble_parts"
DENSITY = {"Sofa": 60, "Armchair": 60, "Bed": 90, "Fridge": 110, "Piano": 330, "Washing": 260, "Pool": 380, "Books": 400, "Bookcase": 170, "Box": 90, "Keg": 500}


def parts(name):
    """The model as a few convex pieces, in metres. They are kept, because cutting takes seconds."""
    PARTS.mkdir(exist_ok=True)
    glb = BUILT / name / f"{name}.glb"
    kept = PARTS / f"{name}_{glb.stat().st_size}.pickle"
    if kept.is_file():
        return pickle.loads(kept.read_bytes())
    m = trimesh.load(glb, force="mesh")
    coacd.set_log_level("error")
    out = [np.asarray(v) for v, _ in coacd.run_coacd(coacd.Mesh(m.vertices, m.faces), threshold=0.12, max_convex_hull=14, preprocess_resolution=30, resolution=600, mcts_iterations=30)]
    kept.write_bytes(pickle.dumps(out))
    return out


def grams(name):
    return next((d for word, d in DENSITY.items() if name.startswith(word)), 150)


def turn_y(degrees):
    """A model whose x should point to (cos, sin) on the floor. In the frame of the files that is a turn about y the other way round."""
    a = -math.radians(degrees)
    return np.array([math.cos(a / 2), 0, math.sin(a / 2), 0])


def height_at(plates, x, y):
    """How high the bent floor is at a place, 0 beside it."""
    for plate in plates:
        p = np.array(plate, float)
        sides = [(b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0]) for a, b in zip(p, np.roll(p, -1, 0))]
        if min(sides) >= -1e-6 or max(sides) <= 1e-6:
            (a, b, c), *_ = np.linalg.lstsq(np.c_[p[:, :2], np.ones(len(p))], p[:, 2], rcond=None)
            return float(a * x + b * y + c)
    return 0.0


def build(scene):
    plates = scene.get("plates", [])
    wide, deep = scene["size"]
    left, front = scene.get("corner", (0, 0))
    xml = ['<mujoco><option timestep="0.003" integrator="implicitfast" cone="elliptic" impratio="5"/><size memory="400M"/><asset>']
    assets, bodies = {}, []
    for n, (name, x, y, yaw, *more) in enumerate(scene["things"]):
        z = (more[0] if more else 0.0) + (height_at(plates, x, y) + 2.0 if plates else 0.0)
        x, y = x - left, y - front
        fixed = name.startswith("!")
        name = name.lstrip("!")
        pieces = parts(name)
        for k, v in enumerate(pieces):
            if (name, k) not in assets:
                assets[name, k] = True
                xml.append(f'<mesh name="{name}_{k}" vertex="{" ".join(f"{c:.4f}" for c in v.ravel())}"/>')
        q = turn_y(yaw)
        # heavy at the foot: what is in a cupboard lies low, and a real one is not solid
        body = f'<body name="b{n}" pos="{x / 100:.4f} {z / 100 + 0.004:.4f} {y / 100:.4f}" quat="{" ".join(f"{c:.6f}" for c in q)}">' + ("" if fixed else "<freejoint/>")
        body += "".join(f'<geom type="mesh" mesh="{name}_{k}" density="{grams(name)}" friction="{scene.get("friction", 0.42)} 0.01 0.002" solref="0.006 1.2"/>' for k in range(len(pieces)))
        bodies.append((name, body + "</body>"))
    for n, plate in enumerate(plates):
        v = [((x - left) / 100, (z - under) / 100, (y - front) / 100) for x, y, z in plate for under in (0, 25)]
        xml.append(f'<mesh name="plate{n}" vertex="{" ".join(f"{c:.4f}" for p in v for c in p)}"/>')
    xml.append("</asset><worldbody>")
    for n in range(len(plates)):
        # MuJoCo keeps a mesh about its own middle and puts it back by itself
        xml.append(f'<geom type="mesh" mesh="plate{n}" friction="{scene.get("floor", 0.36)} 0.01 0.002" solref="0.006 1.2"/>')
    high, t, low = 3.35, 0.5, -scene.get("under", 0.0) / 100
    w, d = wide / 100, deep / 100
    walls = [((w / 2, low - t, d / 2), (w, t, d)), ((w / 2, high + t, d / 2), (w, t, d)), ((-t, high / 2, d / 2), (t, high, d)), ((w + t, high / 2, d / 2), (t, high, d)), ((w / 2, high / 2, -t), (w, high, t)), ((w / 2, high / 2, d + t), (w, high, t))]
    off = np.array([left, front, 0])
    for box in scene.get("boxes", []):  # columns, a sill, a counter: low and high corner
        lo, hi = (np.array(box[0]) - off) / 100, (np.array(box[1]) - off) / 100
        c, h = (lo + hi) / 2, (hi - lo) / 2
        walls.append(((c[0], c[2], c[1]), (h[0], h[2], h[1])))
    for at, half in walls:
        xml.append(f'<geom type="box" pos="{at[0]} {at[1]} {at[2]}" size="{half[0]} {half[1]} {half[2]}" friction="{scene.get("floor", 0.36)} 0.01 0.002" solref="0.006 1.2"/>')
    for points, half in scene.get("lanes", []):  # nothing touches these, they are only measured
        for (x0, y0), (x1, y1) in zip(points, points[1:]):
            long, a = math.hypot(x1 - x0, y1 - y0) / 200, math.atan2(y1 - y0, x1 - x0)
            q = turn_y(math.degrees(a))
            xml.append(f'<geom name="lane{len(xml)}" type="box" contype="0" conaffinity="0" pos="{((x0 + x1) / 2 - left) / 100} 1.0 {((y0 + y1) / 2 - front) / 100}" quat="{" ".join(f"{c:.6f}" for c in q)}" size="{long} 0.93 {half / 100}"/>')
    xml += [b for _, b in bodies] + ["</worldbody></mujoco>"]
    return "".join(xml), [name for name, _ in bodies]


def in_the_way(model, data, count):
    """The numbers of the things that lie in a lane."""
    lanes = [g for g in range(model.ngeom) if (mujoco.mj_id2name(model, mujoco.mjtObj.mjOBJ_GEOM, g) or "").startswith("lane")]
    found = set()
    for n in range(count):
        b = mujoco.mj_name2id(model, mujoco.mjtObj.mjOBJ_BODY, f"b{n}")
        own = range(model.body_geomadr[b], model.body_geomadr[b] + model.body_geomnum[b])
        if any(mujoco.mj_geomDistance(model, data, g, k, 0.01, None) <= 0 for g in own for k in lanes):
            found.add(n)
    return found


def run(name, scene):
    scene = {**scene, "things": list(scene["things"])}
    for _ in range(6):
        out, blocked = fall(name, scene)
        if not blocked:
            return out
        print(f"  in the way: {', '.join(scene['things'][n][0] for n in sorted(blocked))}", flush=True)
        scene["things"] = [t for n, t in enumerate(scene["things"]) if n not in blocked]
    raise SystemExit(f"{name}: something always falls into a lane")


def fall(name, scene):
    xml, names = build(scene)
    model = mujoco.MjModel.from_xml_string(xml)
    data = mujoco.MjData(model)
    down = np.array(scene["down"], float)
    down /= np.linalg.norm(down)
    level = np.array([0, 0, -1.0])
    tips, jolt, end = scene.get("tips", 2.5), scene.get("jolt", 1.3), scene.get("tips", 2.5) + scene.get("rests", 7.0)
    while data.time < end:
        k = min(1.0, data.time / tips)
        g = level + (down - level) * k * k * (3 - 2 * k)
        g = g / np.linalg.norm(g) * 9.81
        after = data.time - tips
        if 0 <= after < 0.35:  # it strikes the other tower: the floor jumps up and against what stands on it
            push = math.sin(math.pi * after / 0.35) * jolt
            g = g + push * np.array([down[0] * 9, down[1] * 9, 3.5])
        model.opt.gravity[:] = (g[0], g[2], g[1])
        mujoco.mj_step(model, data)
    out, moving, corner = [], 0.0, scene.get("corner", (0, 0))
    for n, what in enumerate(names):
        b = mujoco.mj_name2id(model, mujoco.mjtObj.mjOBJ_BODY, f"b{n}")
        p, R = data.xpos[b] * 100 + (corner[0], 0, corner[1]), data.xmat[b].reshape(3, 3)
        moving = max(moving, float(np.abs(data.cvel[b]).max()))
        swap = lambda v: (float(v[0]), float(v[2]), float(v[1]))
        out.append((what, swap(p), swap(R[:, 0]), swap(R[:, 2]), swap(R[:, 1])))  # the model's x, y and z in the frame of the storey
    print(f"{name}: {len(names)} things at rest after {end:.0f} s, the fastest still at {moving:.3f}", flush=True)
    return out, in_the_way(model, data, len(names))


def table(results):
    lines = ["// Written by Tools/assets/decor/tumble.py from tumble.json. Do not edit by hand.", "#pragma once", "", '#include "../Indoors.h"', "", "namespace PeakCore::Rooms", "{", "/** Where a thing came to rest: its model, its origin (from the corner of the room, or in the frame of tumble.json's corner), and which way its x and its z point. */",
             "struct Tumbled", "{", "\tconst char* Model;", "\tVec3 At, X, Z;", "};", ""]
    f = lambda v, n: "{" + ", ".join(f"{c:.{n}f}".rstrip("0").rstrip(".") if "." in f"{c:.{n}f}" else f"{c:.{n}f}" for c in (0.0 if abs(c) < 0.5 * 10 ** -n else c for c in v)) + "}"
    for name, things in results.items():
        lines += [f"inline const std::vector<Tumbled>& {name}()", "{", "\tstatic const std::vector<Tumbled> Things = {"]
        lines += [f'\t\t{{"Interior/{what}", {f(at, 1)}, {f(x, 4)}, {f(z, 4)}}},' for what, at, x, _, z in things]
        lines += ["\t};", "\treturn Things;", "}", ""]
    lines.append("}")
    OUT.write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    ask = argparse.ArgumentParser()
    ask.add_argument("scenes", nargs="*")
    options = ask.parse_args()
    scenes = json.loads((HERE / "tumble.json").read_text())
    keep = HERE / "tumbled.json"
    results = json.loads(keep.read_text()) if keep.is_file() else {}
    for name in options.scenes or scenes:
        results[name] = run(name, scenes[name])
        results = {n: results[n] for n in scenes if n in results}
        keep.write_text(json.dumps({n: [[w, *[[round(c, 5) for c in v] for v in vs]] for w, *vs in r] for n, r in results.items()}, indent=0) + "\n")
        table(results)
