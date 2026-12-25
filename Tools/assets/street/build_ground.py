"""Builds the ground of the streets: the surfaces of road and pavement, New York's concrete flags, granite kerbs, the catch basin,
manholes and other iron covers, and the steel plate over a trench. Runs in the Python that has Blender:

    python Tools/assets/street/build_ground.py [name ...]        all, or those whose name begins with one of these

The pavement's boxes stay as they are: everything lies on them, so a stone's top is 1.2 cm above the box and a drain is a black
plate between raised bars. The pictures of flags and kerbs are drawn by ground_pictures.py, with the heights that belong to them.
"""
import fcntl
import hashlib
import json
import math
import sys

import street_lib as st  # first: it brings Blender

import bmesh
import bpy
import numpy as np
from scipy import ndimage, spatial

import ground_pictures as gp

PACKAGE = "ground"
SHEET = {role: gp.FOLDER / f"Pavement_{part}.jpg" for role, part in (("color", "Color"), ("normal", "Normal"), ("orm", "ORM"))}
STONES = {role: gp.FOLDER / f"Kerbs_{part}.jpg" for role, part in (("color", "Color"), ("normal", "Normal"), ("orm", "ORM"))}
TOP, FOOT = 1.2, -12.4          # of a kerb stone, from the top of the pavement's box
ROAD = -12.0                    # the road, seen from there


# ---------------------------------------------------------------- surfaces

def surface(name, files, tile, look, title, author, source, changes, max_texture=2048):
    """A repeating material for the boxes, in the form of Assets/manifest/surfaces.json."""
    entry = {"id": f"Surfaces/{name}", "kind": "surface", "licence": "CC0-1.0", "tile_cm": tile, "max_texture": max_texture, "title": title, "author": author,
             "source": source, "changes": changes, "materials": {"surface": {role: f["path"] for role, f in files.items()}}, "look": look, "files": list(files.values())}
    path = st.MANIFESTS / f"street_{PACKAGE}.json"
    with open(st.CACHE / f"street_{PACKAGE}.lock", "w") as held:
        fcntl.flock(held, fcntl.LOCK_EX)
        known = {e["id"]: e for e in json.loads(path.read_text(encoding="utf-8"))} if path.is_file() else {}
        known[entry["id"]] = entry
        path.write_text(json.dumps([known[k] for k in sorted(known)], indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"{entry['id']}: {tile} cm, {sum(f['bytes'] for f in entry['files']) / 1e6:.1f} MB", flush=True)


def ours(paths):
    files = {}
    for role, path in paths.items():
        data = path.read_bytes()
        files[role] = {"path": path.relative_to(st.BUILT).as_posix(), "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)}
    return files


def surfaces():
    ph = lambda name, title, picture, tile, look: surface(name, st.surface(picture), tile, look, title, "Poly Haven", f"https://polyhaven.com/a/{picture}", "none")  # noqa: E731
    # Worn asphalt: stones of 3 to 8 mm and a net of fine cracks. The photograph shows 4 m, so nothing repeats before the eye has moved on.
    ph("StreetAsphalt", "Asphalt 04", "asphalt_04", 404, {"Tint": [0.55, 0.57, 0.60], "WearColor": [0.16, 0.16, 0.155], "Wear": 0.0, "EdgeCm": 0.3, "Dirt": 0.3, "DirtCm": 30.0,
       "Dust": 0.12, "Vary": 0.0, "Blotches": 0.35, "PlainRoughness": 0.9})
    ph("StreetAsphaltPatch", "Asphalt track", "asphalt_track", 200, {"Tint": [2.4, 2.9, 3.1], "WearColor": [0.10, 0.10, 0.10], "Wear": 0.0, "EdgeCm": 0.3, "Dirt": 0.2, "DirtCm": 20.0,
       "Dust": 0.08, "Vary": 0.0, "Blotches": 0.2, "PlainRoughness": 0.85})
    ph("StreetGranite", "Gravel embedded concrete", "gravel_embedded_concrete", 100, {"Tint": [0.80, 0.87, 0.96], "WearColor": [0.45, 0.45, 0.45], "WearCm": 1.2, "Wear": 0.3,
       "EdgeCm": 1.2, "Dirt": 0.5, "DirtCm": 8.0, "Dust": 0.1, "Vary": 0.1, "Blotches": 0.25, "PlainRoughness": 0.75})
    ph("StreetSetts", "Cobblestone pavement", "cobblestone_pavement", 250, {"Tint": [0.85, 0.92, 1.0], "Wear": 0.0, "EdgeCm": 0.8, "Dirt": 0.3, "DirtCm": 20.0,
       "Dust": 0.1, "Vary": 0.0, "Blotches": 0.25, "PlainRoughness": 0.8})
    surface("StreetPavement", ours(SHEET), 500, {"Wear": 0.0, "WearColor": [0.40, 0.39, 0.37], "EdgeCm": 0.4, "Dirt": 0.2, "DirtCm": 15.0, "Dust": 0.1, "Vary": 0.0, "Blotches": 0.1,
            "PlainRoughness": 0.9}, "New York pavement, 4 x 4 flags", "Peak", "Tools/assets/street/ground_pictures.py",
            "Drawn by us from the CC0 textures brushed_concrete_03, brushed_concrete_2, granular_concrete, gravel_embedded_concrete from polyhaven.com.", 4096)


# ---------------------------------------------------------------- meshes from numbers

def mesh(kit, material, points, faces, uv):
    """Triangles or quads from arrays: points in cm in the kit's axes, uv for each point. Faces run anticlockwise seen from outside
    in Blender's axes (x right, y away, z up)."""
    m = bpy.data.meshes.new("part")
    p = np.asarray(points, float) * (0.01, -0.01, 0.01)
    m.from_pydata(p.tolist(), [], [tuple(int(i) for i in f) for f in faces])
    layer = m.uv_layers.new(name="UVMap")
    corner = np.empty(len(m.loops), np.int32)
    m.loops.foreach_get("vertex_index", corner)
    layer.data.foreach_set("uv", np.asarray(uv, np.float32)[corner].ravel())
    m.polygons.foreach_set("use_smooth", np.ones(len(m.polygons), bool))
    m.materials.append(bpy.data.materials.get(material) or bpy.data.materials.new(material))
    o = bpy.data.objects.new("part", m)
    bpy.context.scene.collection.objects.link(o)
    kit.parts.setdefault("", []).append(o)
    return o


def at_least(density, count, lo, hi, share=0.55):
    """`count` places from lo to hi, closer together where `density` is high."""
    d = density / max(density.max(), 1e-6)
    total = np.cumsum(share * d / max(d.mean(), 1e-6) + (1 - share))
    total = (total - total[0]) / (total[-1] - total[0])
    return np.interp(np.linspace(0, 1, count), total, np.linspace(lo, hi, len(density)))


# ---------------------------------------------------------------- flags

def flag(name, half=False):
    kit = st.Kit(name, seed=gp.FLAGS[name] + 1)
    kit.own("Flag", SHEET, tile=500)
    cell = gp.FLAGS[name]
    row, column, n = cell // gp.GRID, cell % gp.GRID, gp.CELL
    high = gp.heights("pavement")["heights"][row * n:(row + 1) * n, column * n:(column + 1) * n].astype(np.float32)
    high = ndimage.gaussian_filter(high, 1.1)
    random = np.random.default_rng(cell)
    x0, x1 = (-62.0, -0.5) if half else (-62.0, 62.0)
    y0, y1 = -62.0, 62.0
    ring = lambda i, step: _ring(x0 + i, y0 + i, x1 - i, y1 - i, step)  # noqa: E731
    border = ring(0, 3.1)
    sets = [border] + [ring(i, s) for i, s in ((0.22, 3.1), (0.5, 3.1), (0.95, 3.1), (4.5, 5.0), (5.4, 5.0))]
    gx, gy = np.meshgrid(np.arange(x0 + 9, x1 - 8, 7.6), np.arange(y0 + 9, y1 - 8, 7.6))
    sets.append(np.stack([gx.ravel(), gy.ravel()], -1) + random.uniform(-1.6, 1.6, (gx.size, 2)))
    # More points where the stone is broken.
    dy, dx = np.gradient(ndimage.gaussian_filter(high, 1.0))
    steep = np.hypot(dx, dy) * gp.PX
    r, c = np.mgrid[2:n - 2:3, 2:n - 2:3]
    r, c = r.ravel(), c.ravel()
    px, py = (c + 0.5) / gp.PX - 62.5, (r + 0.5) / gp.PX - 62.5
    inside = np.minimum(np.minimum(px - x0, x1 - px), np.minimum(py - y0, y1 - py))
    edge = steep[r, c] * ((inside > 1.15) | ((inside > 0.05) & (high[r, c] < 0.55 + 0.55 * np.clip(inside / 0.95, 0, 1) - 0.12)))
    want = np.flatnonzero(edge > 0.22)
    limit = 1100 if half else 2300
    if len(want) > limit:
        want = random.choice(want, limit, replace=False, p=edge[want] ** 0.7 / (edge[want] ** 0.7).sum())
    sets.append(np.stack([px[want], py[want]], -1) + random.uniform(-0.06, 0.06, (len(want), 2)))
    flat = np.concatenate(sets)
    flat[len(border):] = np.clip(flat[len(border):], (x0 + 0.04, y0 + 0.04), (x1 - 0.04, y1 - 0.04))
    faces = spatial.Delaunay(flat).simplices
    a, b, d = flat[faces[:, 0]], flat[faces[:, 1]], flat[faces[:, 2]]
    area = (b[:, 0] - a[:, 0]) * (d[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (d[:, 0] - a[:, 0])
    faces = np.where((area > 0)[:, None], faces[:, ::-1], faces)[np.abs(area) > 1e-3]  # the kit's y runs the other way
    where = lambda p: ((p[:, 1] + 62.5) * gp.PX - 0.5, (p[:, 0] + 62.5) * gp.PX - 0.5)  # noqa: E731
    z = ndimage.map_coordinates(high, where(flat), order=1, mode="nearest")
    uv = np.stack([(column + (flat[:, 0] + 62.5) / 125) / gp.GRID, 1 - (row + (flat[:, 1] + 62.5) / 125) / gp.GRID], -1)
    points = np.column_stack([flat, z])
    # The sides go down into the box: a flag that sits askew shows no gap.
    m = len(border)
    low = np.column_stack([border, np.full(m, -1.6)])
    out = np.clip(border + np.sign(border - ((x0 + x1) / 2, 0)) * 0.42 * (np.abs(border - ((x0 + x1) / 2, 0)) > ((x1 - x0) / 2 - 0.01, 61.99)), -62.45, 62.45)
    low_uv = np.stack([(column + (out[:, 0] + 62.5) / 125) / gp.GRID, 1 - (row + (out[:, 1] + 62.5) / 125) / gp.GRID], -1)
    first = len(points)
    sides = [(i, (i + 1) % m, first + (i + 1) % m, first + i) for i in range(m)]
    points, uv = np.concatenate([points, low]), np.concatenate([uv, low_uv])
    if half:
        points = points - ((x0 + x1) / 2, 0, 0)
    mesh(kit, "Flag", points, [*faces.tolist(), *sides], uv)
    return kit.finish(PACKAGE, title="Pavement flag, " + {"FlagPatched": "patched", "FlagHalf": "half"}.get(name, "cracked" if "Cracked" in name else "whole"),
                      lods=[1.0, 0.35, 0.08], max_texture=4096, sharp=50)


def _ring(x0, y0, x1, y1, step):
    """Points round a rectangle, clockwise in the kit's axes from the far left corner: that is anticlockwise in Blender's."""
    nx, ny = max(int(round((x1 - x0) / step)), 1), max(int(round((y1 - y0) / step)), 1)
    a = [(x0, y) for y in np.linspace(y0, y1, ny + 1)[:-1]]
    b = [(x, y1) for x in np.linspace(x0, x1, nx + 1)[:-1]]
    c = [(x1, y) for y in np.linspace(y1, y0, ny + 1)[:-1]]
    d = [(x, y0) for x in np.linspace(x1, x0, nx + 1)[:-1]]
    return np.array(a + b + c + d)


# ---------------------------------------------------------------- kerbs

def outline(s, h):
    """From the way across a kerb stone (cm from the pavement over the edge down the face) and the height there to y and z."""
    r = gp.KERB_ROUND
    turn = np.clip((s - gp.KERB_TOP) / r, 0, math.pi / 2)
    down = np.maximum(s - gp.KERB_TOP - gp.KERB_ARC, 0)
    y = np.minimum(s, gp.KERB_TOP) + r * np.sin(turn)
    z = TOP - r * (1 - np.cos(turn)) - down
    return y + h * np.sin(turn), z + h * np.cos(turn)


def stone(kit, row, start=0.3, end=179.7, length=None, bend=None, columns=150, material="Granite", centre=None):
    """A kerb stone from the row of the sheet: from `start` to `end` cm of its picture. `bend` = (radius of the face, degrees) makes a corner."""
    high = gp.heights("kerb")["heights"]
    tall = gp.KERB_WIDE // gp.KERB_ROWS
    high = ndimage.gaussian_filter(high[row * tall:(row + 1) * tall].astype(np.float32), 0.8)
    vpx = tall / gp.KERB_SPAN
    dy, dx = np.gradient(high)
    along = ndimage.gaussian_filter1d(np.abs(dx).max(0) * gp.KPX, 6)
    lo, hi = int(start * gp.KPX), int(end * gp.KPX)
    u = at_least(along[lo:hi], columns, start, end)
    arc = gp.KERB_TOP + np.linspace(0, 1, 7) * gp.KERB_ARC
    s = np.array([0, 0.5, 4, 8, 11, 12.6, 13.6, 14.4, *arc, *(gp.KERB_TOP + gp.KERB_ARC + np.array([0.6, 1.3, 2.2, 3.5, 5.5, 7.8, 9.8, 11.0, gp.KERB_FRONT]))])
    uu, ss = np.meshgrid(u, s, indexing="ij")
    h = ndimage.map_coordinates(high, (ss * vpx - 0.5, uu * gp.KPX - 0.5), order=1, mode="nearest")
    ends = np.minimum(uu - start, end - uu)
    h = h - 0.35 * np.clip(1 - ends / 0.6, 0, 1) ** 2  # the ends are worn round as well
    y, z = outline(ss, h)
    middle = (start + end) / 2 if centre is None else centre
    x = (uu - middle) * ((length or end - start) / (end - start))
    if bend:
        radius, degrees = bend
        way = np.radians((uu - 0) / gp.KERB_LONG * degrees)
        far = radius - 16.8 + y
        x, y = far * np.sin(way), far * np.cos(way)
    nu, ns = uu.shape
    points = np.stack([x, y, z], -1).reshape(-1, 3)
    uv = np.stack([uu / gp.KERB_LONG, 1 - (row * tall + np.clip(ss * vpx, 1, tall - 1)) / gp.KERB_WIDE], -1).reshape(-1, 2)
    i, j = np.meshgrid(np.arange(nu - 1), np.arange(ns - 1), indexing="ij")
    k = (i * ns + j).ravel()
    faces = np.stack([k, k + 1, k + ns + 1, k + ns], -1).tolist()
    # Its ends, and a strip behind it that goes down beside the flags.
    more, more_uv, count = [], [], len(points)
    for side, first in ((-1, 0), (1, (nu - 1) * ns)):
        rim = list(range(first, first + ns))
        inner = points[rim] * (1, 0, 0) + np.array([0, 0, -6.0])
        base = points[rim].copy()
        hub = count + len(more)
        c = base.mean(0)
        c[2] = -7
        if not bend:
            c[1] = 7
        back = base[0].copy()
        back[2] = FOOT
        more += [c, back]
        more_uv += [uv[rim[ns // 2]], uv[rim[0]]]
        loop = rim + [hub + 1]
        for a, b in zip(loop, loop[1:] + loop[:1]):
            faces.append((a, b, hub) if side > 0 else (b, a, hub))
    for i in range(nu):
        p = points[i * ns].copy()
        p[2] = -1.0
        more.append(p)
        more_uv.append(uv[i * ns])
    b0 = count + 4
    faces += [(i * ns, (i + 1) * ns, b0 + i + 1, b0 + i) for i in range(nu - 1)]
    return mesh(kit, material, np.concatenate([points, np.array(more)]), faces, np.concatenate([uv, np.array(more_uv)]))


KERBS = {"KerbA": 0, "KerbB": 1, "KerbC": 2, "KerbD": 3, "KerbShort": 4, "KerbCurve30": 4, "KerbYellow": 5, "KerbSteel": 6, "KerbConcrete": 7}


def kerb(name):
    kit = st.Kit(name, seed=KERBS[name] + 40)
    kit.own("Kerb", STONES, tile=180)
    if name == "KerbShort":
        stone(kit, 4, 0.3, 89.7, material="Kerb", columns=80)
    elif name == "KerbCurve30":
        stone(kit, 4, 0.35, 179.65, bend=(300.0, 30.0), material="Kerb")
    else:
        stone(kit, KERBS[name], material="Kerb")
    return kit.finish(PACKAGE, title={"KerbSteel": "Kerb with a steel face", "KerbConcrete": "Concrete kerb", "KerbYellow": "Granite kerb, painted yellow"}.get(name, "Granite kerb"),
                      lods=[1.0, 0.35, 0.08], max_texture=2048, sharp=50)


JOBS = {"Surfaces": surfaces}
JOBS.update({name: (lambda name=name: flag(name, half=name == "FlagHalf")) for name in gp.FLAGS})
JOBS.update({name: (lambda name=name: kerb(name)) for name in KERBS})


if __name__ == "__main__":
    asked = sys.argv[1:]
    for name, job in JOBS.items():
        if not asked or any(name.startswith(a) for a in asked):
            job()
