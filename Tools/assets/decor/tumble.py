"""Lets the furniture of a room go when its tower tips, and writes down where everything comes to rest.

    python Tools/assets/decor/tumble.py [scene ...]        needs mujoco, coacd and trimesh, and the models from fetch.py

tumble.json holds the rooms as they were furnished: their size, the way down, and what stood where. A name with ! is screwed down. With a
"corner" all places are those of the storey, and so is the result. "boxes" are columns and walls inside, "lanes" are ways that stay free:
what comes to rest in one is taken out, and the room falls again without it. with a "storey"
the walls, columns and floor are not flat ones of that size but those that the game has there, bent slabs and rubble too (shell.cpp), and "room"
is the frame of a room that came off, in which its places then are, and the result too unless "as_storey" is set. What falls through a hole in the floor is left out. The floor tips from level to its last
angle, with a jolt when the tower strikes its neighbour; things slide, fall over and lie against each other. The result goes to
Source/Peak/Core/Rooms/Tumbled.h, one list for each scene, so that the game has the same heap on every machine.

Lengths are centimetres in the frame of a storey: x, y on the floor, z up. The physics runs in metres in the frame of the glTF files,
where y is up: (x, y, z) becomes (x, z, y).
"""
import argparse
import json
import math
import multiprocessing
import pathlib
import pickle
import subprocess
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
SCENES, SHELLS = json.loads((HERE / "tumble.json").read_text()), {}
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


def shell(storey):
    """What is solid on a storey of the fallen tower before it is furnished: rows of middle, x axis, z axis and half sizes, in its frame."""
    if storey not in SHELLS:
        core = ROOT / "Source/Peak/Core"
        with tempfile.TemporaryDirectory() as folder:
            tool = pathlib.Path(folder) / "shell"
            subprocess.run(["g++", "-std=c++20", "-O1", "-w", f"-I{core}", str(HERE / "shell.cpp"), "-o", str(tool)], check=True)
            for n in {s["storey"] for s in SCENES.values() if "storey" in s}:
                rows = subprocess.run([str(tool), str(n)], check=True, capture_output=True, text=True).stdout.splitlines()
                SHELLS[n] = np.array([[float(c) for c in row.split()] for row in rows])
    return SHELLS[storey]


def room_frame(scene):
    """The room's own frame in that of the storey, as origin and axes in columns: "room" holds what BentRoom::At is made of, [place, yaw, about x, about y, shift]."""
    if "room" not in scene:
        return np.zeros(3), np.eye(3)
    at, yaw, a, b, shift = scene["room"]
    yaw, a, b = (math.radians(k) for k in (yaw, a, b))
    x, y, z = np.array([math.cos(yaw), math.sin(yaw), 0]), np.array([-math.sin(yaw), math.cos(yaw), 0]), np.array([0, 0, 1.0])
    y, z = y * math.cos(a) + z * math.sin(a), z * math.cos(a) - y * math.sin(a)
    x, z = x * math.cos(b) - z * math.sin(b), z * math.cos(b) + x * math.sin(b)
    axes = np.stack([x, y, z], -1)
    return np.array(at, float) + axes @ np.array(shift, float), axes


def shell_boxes(scene):
    """The shell round a room, as MuJoCo's boxes."""
    (left, front), (wide, deep) = scene.get("corner", (0, 0)), scene["size"]
    origin, axes = room_frame(scene)
    out = []
    for row in shell(scene["storey"]):
        p, x, z, h = (row[:3] - origin) @ axes, row[3:6] @ axes, row[6:9] @ axes, row[9:12]
        y = np.cross(z, x)
        reach = np.abs(np.stack([x, y, z], -1)) @ h
        if any(p[k] + reach[k] < lo - 500 or p[k] - reach[k] > hi + 500 for k, (lo, hi) in enumerate(((left, left + wide), (front, front + deep)))):
            continue
        q = (p - (left, front, 0)) / 100
        out.append(f'<geom type="box" pos="{q[0]:.4f} {q[2]:.4f} {q[1]:.4f}" xyaxes="{x[0]:.5f} {x[2]:.5f} {x[1]:.5f} {z[0]:.5f} {z[2]:.5f} {z[1]:.5f}" size="{h[0] / 100:.4f} {h[2] / 100:.4f} {h[1] / 100:.4f}" friction="{scene.get("floor", 0.36)} 0.01 0.002" solref="0.006 1.2"/>')
    return out


def ground(scene, boxes):
    """Finds how high the floor is under a model that stands at (x, y): the floor is not flat, and rubble lies on it."""
    model = mujoco.MjModel.from_xml_string("<mujoco><worldbody>" + "".join(boxes) + "</worldbody></mujoco>")
    data = mujoco.MjData(model)
    mujoco.mj_forward(model, data)

    def under(name, x, y, yaw, fixed):
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        v = np.concatenate(parts(name))
        v = v[v[:, 1] < v[:, 1].min() + 0.15]
        found = []
        for a in np.linspace(v[:, 0].min(), v[:, 0].max(), 6):
            for b in np.linspace(v[:, 2].min(), v[:, 2].max(), 6):
                far = mujoco.mj_ray(model, data, np.array([x / 100 + a * c - b * s, 1.0, y / 100 + a * s + b * c]), np.array([0, -1.0, 0]), None, 1, -1, np.zeros(1, np.int32))
                if 0.05 < far < 1.6:
                    found.append(1.0 - far)
        # what falls starts above everything, what is screwed down stands on most of it
        return 100 * float(np.median(found) if fixed else max(found)) if found else -60.0
    return under


def build(scene):
    boxes = shell_boxes(scene) if "storey" in scene else []
    under = ground(scene, boxes) if boxes else None
    wide, deep = scene["size"]
    left, front = scene.get("corner", (0, 0))
    xml = ['<mujoco><option timestep="0.003" integrator="implicitfast" cone="elliptic" impratio="5"/><size memory="400M"/><asset>']
    assets, bodies = {}, []
    for n, (name, x, y, yaw, *more) in enumerate(scene["things"]):
        z = more[0] if more else 0.0
        x, y = x - left, y - front
        fixed = name.startswith("!")
        name = name.lstrip("!")
        z += under(name, x, y, yaw, fixed) if under else 0.0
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
    xml.append("</asset><worldbody>")
    high, t = 3.35, 0.5
    w, d = wide / 100, deep / 100
    walls = [((w / 2, -t, d / 2), (w, t, d)), ((w / 2, high + t, d / 2), (w, t, d)), ((-t, high / 2, d / 2), (t, high, d)), ((w + t, high / 2, d / 2), (t, high, d)), ((w / 2, high / 2, -t), (w, high, t)), ((w / 2, high / 2, d + t), (w, high, t))]
    if boxes:  # the storey has walls of its own
        walls = []
    off = np.array([left, front, 0])
    for box in scene.get("boxes", []):  # columns, a sill, a counter: low and high corner
        lo, hi = (np.array(box[0]) - off) / 100, (np.array(box[1]) - off) / 100
        c, h = (lo + hi) / 2, (hi - lo) / 2
        walls.append(((c[0], c[2], c[1]), (h[0], h[2], h[1])))
    for at, half in walls:
        xml.append(f'<geom type="box" pos="{at[0]} {at[1]} {at[2]}" size="{half[0]} {half[1]} {half[2]}" friction="{scene.get("floor", 0.36)} 0.01 0.002" solref="0.006 1.2"/>')
    xml += boxes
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
    if scene.get("as_storey"):  # the furniture stands in the room's frame, but the way down and the result are the storey's
        down = down @ room_frame(scene)[1]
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
        if p[1] < -60:
            print(f"  gone through the floor: {what}", flush=True)
            continue
        swap = lambda v: (float(v[0]), float(v[2]), float(v[1]))
        out.append((what, swap(p), swap(R[:, 0]), swap(R[:, 2]), swap(R[:, 1])))  # the model's x, y and z in the frame of the storey
    if scene.get("as_storey"):
        origin, axes = room_frame(scene)
        out = [(what, tuple(map(float, origin + axes @ np.array(at))), *[tuple(map(float, axes @ np.array(v))) for v in ways]) for what, at, *ways in out]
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


def work(name):
    return run(name, SCENES[name])


if __name__ == "__main__":
    ask = argparse.ArgumentParser()
    ask.add_argument("scenes", nargs="*")
    ask.add_argument("--jobs", type=int, default=2)
    options = ask.parse_args()
    scenes = SCENES
    keep = HERE / "tumbled.json"
    results = json.loads(keep.read_text()) if keep.is_file() else {}
    names = options.scenes or list(scenes)
    table({n: results.get(n, []) for n in scenes})  # a new scene needs its empty list, or the storey does not compile for shell.cpp
    for n in {scenes[name]["storey"] for name in names if "storey" in scenes[name]}:
        shell(n)
    with multiprocessing.get_context("fork").Pool(options.jobs) as pool:
        for name, out in zip(names, pool.imap(work, names)):
            results[name] = out
            results = {n: results[n] for n in scenes if n in results}
            keep.write_text(json.dumps({n: [[w, *[[round(c, 5) for c in v] for v in vs]] for w, *vs in r] for n, r in results.items()}, indent=0) + "\n")
            table(results)
