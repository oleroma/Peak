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

import ground_covers as gc
import ground_pictures as gp

PACKAGE = "ground"
SHEET = {role: gp.FOLDER / f"Pavement_{part}.jpg" for role, part in (("color", "Color"), ("normal", "Normal"), ("orm", "ORM"))}
COVERS = {role: gp.FOLDER / f"Covers_{part}.jpg" for role, part in (("color", "Color"), ("normal", "Normal"), ("orm", "ORM"))}
STONES = {role: gp.FOLDER / f"Kerbs_{part}.jpg" for role, part in (("color", "Color"), ("normal", "Normal"), ("orm", "ORM"))}
TOP, FOOT = 1.2, -12.4          # of a kerb stone, from the top of the pavement's box
ROAD = -12.0                    # the road, seen from there
ROUND = 300.0                   # of the pavement at a street corner, StreetPlan::Bend; the kerb goes round it
WEDGE = 22.5                    # degrees of a slice of such a corner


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
    slab(kit, gp.FLAGS[name], -62.0, -0.5 if half else 62.0, at=(31.25 if half else 0, 0), limit=1100 if half else 2300)
    return kit.finish(PACKAGE, title="Pavement flag, " + {"FlagPatched": "patched", "FlagHalf": "half"}.get(name, "cracked" if "Cracked" in name else "whole"),
                      lods=[1.0, 0.35, 0.08], max_texture=4096, sharp=50)


def slab(kit, cell, x0=-62.0, x1=62.0, y0=-62.0, y1=62.0, at=(0, 0), limit=2300, disc=None):
    """One flag of the sheet, or the part of it between these lines, seen from its middle. `disc` = (x, y, radius) in the kit's
    axes: only what lies inside is made, as if a saw had gone round there."""
    row, column, n = cell // gp.GRID, cell % gp.GRID, gp.CELL
    high = ndimage.gaussian_filter(_cell(cell), 1.1)
    random = np.random.default_rng(cell)
    hub, reach = (np.array(disc[:2], float) - at, disc[2]) if disc else (None, 0)
    within = lambda p: reach - np.hypot(*(p - hub).T) if disc else np.full(len(p), 1e3)  # how far inside the disc  # noqa: E731

    def ring(i, step):
        border = _ring(x0 + i, y0 + i, x1 - i, y1 - i, step)
        if not disc:
            return border
        arc = np.linspace(0, 2 * math.pi, int(2 * math.pi * reach / step))
        arc = hub + (reach - i) * np.stack([np.cos(arc), np.sin(arc)], -1)
        arc = arc[(arc[:, 0] > x0 + i) & (arc[:, 0] < x1 - i) & (arc[:, 1] > y0 + i) & (arc[:, 1] < y1 - i)]
        crossed = [(x, hub[1] + s * math.sqrt(max((reach - i) ** 2 - (x - hub[0]) ** 2, 0))) for x in (x0 + i, x1 - i) for s in (-1, 1)]
        crossed += [(hub[0] + s * math.sqrt(max((reach - i) ** 2 - (y - hub[1]) ** 2, 0)), y) for y in (y0 + i, y1 - i) for s in (-1, 1)]
        crossed = [(x, y) for x, y in crossed if x0 + i - 1e-6 <= x <= x1 - i + 1e-6 and y0 + i - 1e-6 <= y <= y1 - i + 1e-6 and abs(math.hypot(x - hub[0], y - hub[1]) - reach + i) < 1e-3]
        all_ = np.concatenate([border[within(border) > i + 0.3], arc, np.array(crossed).reshape(-1, 2)])
        middle = all_.mean(0)
        return all_[np.argsort(-np.arctan2(*(all_ - middle).T[::-1]), kind="stable")]  # the way round that _ring takes
    border = ring(0, 3.1)
    sets = [border] + [ring(i, s) for i, s in ((0.22, 3.1), (0.5, 3.1), (0.95, 3.1), (4.5, 5.0), (5.4, 5.0))]
    gx, gy = np.meshgrid(np.arange(x0 + 9, x1 - 8, 7.6), np.arange(y0 + 9, y1 - 8, 7.6))
    even = np.stack([gx.ravel(), gy.ravel()], -1) + random.uniform(-1.6, 1.6, (gx.size, 2))
    sets.append(even[within(even) > 6.5])
    # More points where the stone is broken.
    dy, dx = np.gradient(ndimage.gaussian_filter(high, 1.0))
    steep = np.hypot(dx, dy) * gp.PX
    r, c = np.mgrid[2:n - 2:3, 2:n - 2:3]
    r, c = r.ravel(), c.ravel()
    px, py = (c + 0.5) / gp.PX - 62.5, (r + 0.5) / gp.PX - 62.5
    inside = np.minimum(np.minimum(np.minimum(px - x0, x1 - px), np.minimum(py - y0, y1 - py)), within(np.stack([px, py], -1)))
    edge = steep[r, c] * ((inside > 1.15) | ((inside > 0.05) & (high[r, c] < 0.55 + 0.55 * np.clip(inside / 0.95, 0, 1) - 0.12)))
    want = np.flatnonzero(edge > 0.22)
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
    # Where it was cut the picture knows of no edge: that one is only a little blunt.
    sawn = np.minimum.reduce([within(flat)] + [np.abs(flat[:, k] - line) for k, line in ((0, x0), (0, x1), (1, y0), (1, y1)) if abs(line) not in (62.0, 0.5)])
    z = z - 0.3 * np.clip(1 - sawn / 0.55, 0, 1) ** 2
    uv = np.stack([(column + (flat[:, 0] + 62.5) / 125) / gp.GRID, 1 - (row + (flat[:, 1] + 62.5) / 125) / gp.GRID], -1)
    points = np.column_stack([flat, z])
    # The sides go down into the box: a flag that sits askew shows no gap.
    m = len(border)
    low = np.column_stack([border, np.full(m, -1.6)])
    middle = np.array(((x0 + x1) / 2, (y0 + y1) / 2))
    half = np.array(((x1 - x0) / 2 - 0.01, (y1 - y0) / 2 - 0.01))
    out = np.clip(border + np.sign(border - middle) * 0.42 * (np.abs(border - middle) > half), -62.45, 62.45)
    low_uv = np.stack([(column + (out[:, 0] + 62.5) / 125) / gp.GRID, 1 - (row + (out[:, 1] + 62.5) / 125) / gp.GRID], -1)
    first = len(points)
    sides = [(i, (i + 1) % m, first + (i + 1) % m, first + i) for i in range(m)]
    points, uv = np.concatenate([points, low]), np.concatenate([uv, low_uv])
    return mesh(kit, "Flag", points + (*at, 0), [*faces.tolist(), *sides], uv)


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
    """A kerb stone from the row of the sheet: from `start` to `end` cm of its picture. `bend` = (radius of the face,
    degrees, degrees where it begins) makes a corner."""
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
        radius, degrees, first = bend
        way = np.radians(first + uu / gp.KERB_LONG * degrees)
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
        stone(kit, 4, 0.35, 179.65, bend=(ROUND + 16.8, 30.0, 0.0), material="Kerb")
    else:
        stone(kit, KERBS[name], material="Kerb")
    return kit.finish(PACKAGE, title={"KerbSteel": "Kerb with a steel face", "KerbConcrete": "Concrete kerb", "KerbYellow": "Granite kerb, painted yellow"}.get(name, "Granite kerb"),
                      lods=[1.0, 0.35, 0.08], max_texture=2048, sharp=50)


def corner():
    """The rounded end of a pavement at a street corner: a quarter circle round the origin towards +x and +y, with its kerb. The
    joints lie where those of the two pavements lie that meet there, each two flags wide."""
    kit = st.Kit("PavementCorner", seed=31)
    kit.own("Flag", SHEET, tile=500)
    kit.own("Kerb", STONES, tile=180)
    cells = iter((5, 0, 2, 4, 1, 3, 0, 5, 2))
    lines = ((0, 50), (50, 175), (175, ROUND))
    for x0, x1 in lines:
        for y0, y1 in lines:
            across, along = -62.0 + (x1 - x0 - 1), -62.0 + (y1 - y0 - 1)  # a narrow one is the left part of a flag
            slab(kit, next(cells), x1=across, y1=along, at=(x0 + 62.5, y0 + 62.5), limit=900, disc=(0, 0, ROUND - 0.5))
    for n, row in enumerate((0, 2, 3)):
        stone(kit, row, 0.35, 179.65, bend=(ROUND + 16.8, 30.0, 30.0 * n), columns=90, material="Kerb")
    return kit.finish(PACKAGE, title="Pavement corner with a granite kerb", lods=[1.0, 0.35, 0.08], max_texture=4096, sharp=50)


def wedge(name, row, cells):
    """A slice of a round corner for pavements that meet at any angle: 22.5 degrees round the origin, its middle towards +y, with the
    kerb. The concrete was poured in two parts, one round the other. Set side by side and stretched a little across they fill any turn."""
    kit = st.Kit(name, seed=row + 40)
    kit.own("Flag", SHEET, tile=500)
    kit.own("Kerb", STONES, tile=180)
    half = math.radians(WEDGE / 2)
    for cell, (near, far) in zip(cells, ((6.0, 164.5), (165.5, ROUND - 0.5))):
        high = ndimage.gaussian_filter(_cell(cell), 1.1)
        rows, columns = max(int((far - near) / 7), 6), 17
        r = np.concatenate([[near, near + 0.3, near + 0.8], np.linspace(near + 6, far - 6, rows), [far - 0.8, far - 0.3, far]])
        a = np.concatenate([[-1.0, -1.0, -1.0], np.linspace(-0.88, 0.88, columns), [1.0, 1.0, 1.0]])
        inset = np.concatenate([[0.5, 0.8, 1.4], np.zeros(columns), [1.4, 0.8, 0.5]])  # cm from the cut, so that the joint is as wide everywhere
        rr, aa = np.meshgrid(r, a, indexing="ij")
        way = aa * half - np.sign(aa) * np.minimum(inset[None, :] / np.maximum(rr, 1), half * 0.9)
        x, y = rr * np.sin(way), rr * np.cos(way)
        u, v = x / 125 + 0.5, (y - near) / (far - near) * 0.94 + 0.03
        z = ndimage.map_coordinates(high, (v * gp.CELL - 0.5, u * gp.CELL - 0.5), order=1, mode="nearest")
        rim = np.minimum(np.minimum(rr - near, far - rr), (half - np.abs(way)) * rr - 0.5)
        z = np.where(rim < 6, np.maximum(z, 0.95), z) - 0.45 * np.clip(1 - rim / 0.9, 0, 1) ** 2
        n, m = rr.shape
        points = np.stack([x, y, z], -1).reshape(-1, 3)
        uv = np.stack([(cell % gp.GRID + u) / gp.GRID, 1 - (cell // gp.GRID + v) / gp.GRID], -1).reshape(-1, 2)
        i, j = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing="ij")
        k = (i * m + j).ravel()
        faces = np.stack([k, k + 1, k + m + 1, k + m], -1).tolist()
        border = [*range(0, m - 1), *range(m - 1, n * m - 1, m), *range(n * m - 1, (n - 1) * m, -1), *range((n - 1) * m, 0, -m)]
        first, count = len(points), len(border)
        low = points[border] * (1, 1, 0) + (0, 0, -1.6)
        faces += [(border[(q + 1) % count], border[q], first + q, first + (q + 1) % count) for q in range(count)]
        mesh(kit, "Flag", np.concatenate([points, low]), faces, np.concatenate([uv, uv[border]]))
    stone(kit, row, 20.35, 19.65 + 180 * 0.70, bend=(ROUND + 16.8, WEDGE / 0.70, -WEDGE / 2 - WEDGE / 0.70 * 20 / 180), columns=70, material="Kerb")
    return kit.finish(PACKAGE, title="Slice of a pavement corner", lods=[1.0, 0.4, 0.1], max_texture=4096, sharp=50)


def _cell(cell):
    row, column, n = cell // gp.GRID, cell % gp.GRID, gp.CELL
    return gp.heights("pavement")["heights"][row * n:(row + 1) * n, column * n:(column + 1) * n].astype(np.float32)


# ---------------------------------------------------------------- iron in the road

def cover(name, title, scans, limit, sharp=45):
    """A cover with its collar, cut out of its cell along the collar's edge. z 0 is the ground it lies on."""
    kit = st.Kit(name, seed=5)
    kit.own("Cover", COVERS, tile=gc.CM)
    kept = gc.heights()
    cell, (mx, my) = kept["places"].item()[name]
    row, column, n = cell // gc.WIDE, cell % gc.WIDE, gc.CELL
    high = ndimage.gaussian_filter(kept["heights"][row * n:(row + 1) * n, column * n:(column + 1) * n].astype(np.float32), 0.9)
    edge = kept[f"edge_{name}"]
    place = lambda p: ((p[:, 1] + gc.CM / 2) * gc.PX - 0.5, (p[:, 0] + gc.CM / 2) * gc.PX - 0.5)  # noqa: E731
    look = lambda field, p: ndimage.map_coordinates(field, place(p), order=1, mode="nearest")  # noqa: E731
    # The outline: along rays from the middle to where the collar ends.
    reach = np.linspace(3, 92, 1500)
    rim = []
    size = np.sqrt((edge < 0).sum()) / gc.PX
    for way in np.linspace(0, 2 * math.pi, int(np.clip(size * 4 / 3.0, 36, 150)) + 1)[:-1]:
        ray = np.stack([mx + reach * math.sin(way), my + reach * math.cos(way)], -1)
        out = np.flatnonzero(look(edge, ray) > 0)
        rim.append(ray[out[0] if len(out) else -1])
    rim = np.array(rim)
    random = np.random.default_rng(cell)
    r, c = np.mgrid[1:n - 1:2, 1:n - 1:2]
    r, c = r.ravel(), c.ravel()
    dy, dx = np.gradient(ndimage.gaussian_filter(high, 0.6))
    steep = (np.hypot(dx, dy) * gc.PX)[r, c]
    inside = edge[r, c] < -0.6
    points = np.stack([(c + 0.5) / gc.PX - gc.CM / 2, (r + 0.5) / gc.PX - gc.CM / 2], -1)
    want = np.flatnonzero(inside & (steep > 0.3))
    if len(want) > limit:
        want = random.choice(want, limit, replace=False, p=steep[want] ** 0.6 / (steep[want] ** 0.6).sum())
    even = np.flatnonzero(inside & (r % 34 < 2) & (c % 34 < 2))
    near = np.array([mx, my]) + (rim - (mx, my)) * 0.965
    flat = np.concatenate([rim, near, points[want] + random.uniform(-0.05, 0.05, (len(want), 2)), points[even] + random.uniform(-0.9, 0.9, (len(even), 2))])
    faces = spatial.Delaunay(flat).simplices
    middles = flat[faces].mean(1)
    a, b, d = flat[faces[:, 0]], flat[faces[:, 1]], flat[faces[:, 2]]
    area = (b[:, 0] - a[:, 0]) * (d[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (d[:, 0] - a[:, 0])
    keep = (np.abs(area) > 1e-3) & ((look(edge, middles) < 0.05) | (faces.min(1) >= len(rim)))
    faces = np.where((area > 0)[:, None], faces[:, ::-1], faces)[keep]
    z = look(high, flat)
    z[:len(rim)] = np.minimum(z[:len(rim)], 0.16)
    uv = lambda p: np.stack([(column + (p[:, 0] + gc.CM / 2) / gc.CM) / gc.WIDE, 1 - (row + (p[:, 1] + gc.CM / 2) / gc.CM) / gc.HIGH], -1)  # noqa: E731
    first, m = len(flat), len(rim)
    points = np.concatenate([np.column_stack([flat, z]), np.column_stack([rim, np.full(m, -0.6)])]) - (mx, my, 0)
    # The outline runs from +y to +x: that is anticlockwise in Blender's axes, where y is turned round.
    sides = [(i, first + i, first + (i + 1) % m, (i + 1) % m) for i in range(m)]
    mesh(kit, "Cover", points, [*faces.tolist(), *sides], np.concatenate([uv(flat), uv(rim)]))
    credits = [gc.SCANS[s][2] for s in scans]
    first = credits[0]
    textures = "asphalt_track, granular_concrete and gravel_embedded_concrete from polyhaven.com (CC0)"
    credit = {"title": title, "author": first["author"], "licence": first["licence"], "source": first["source"],
              "changes": f"From \"{first['title']}\": seen from above, turned into a relief of our own mesh, company names removed, set into a collar made of {textures}."}
    return kit.finish(PACKAGE, credit=credit, lods=[1.0, 0.35, 0.1], max_texture=4096, sharp=sharp)


def prism(kit, outline, x0, x1, material, **more):
    """An outline of (y, z) drawn out along x, closed."""
    bm = bmesh.new()
    a, b = [bm.verts.new((x0, y, z)) for y, z in outline], [bm.verts.new((x1, y, z)) for y, z in outline]
    for i in range(len(outline)):
        k = (i + 1) % len(outline)
        bm.faces.new((a[i], a[k], b[k], b[i]))
    bm.faces.new(a)
    bm.faces.new(b[::-1])
    return kit.add(bm, material, **more)


def apron(kit, inner, outer, top, foot, material, random, rough=1.4, step=4.0, bumps=0.18, open_side=False):
    """Asphalt smoothed by hand from a frame down to the road: between the rectangle `inner` and a ragged one, `outer` = (x0, y0, x1, y1)."""
    x0, y0, x1, y1 = inner
    X0, Y0, X1, Y1 = outer
    way = []
    for (ax, ay), (bx, by), (Ax, Ay), (Bx, By) in (((x0, y0), (x0, y1), (X0, Y0), (X0, Y1)), ((x0, y1), (x1, y1), (X0, Y1), (X1, Y1)), ((x1, y1), (x1, y0), (X1, Y1), (X1, Y0)), ((x1, y0), (x0, y0), (X1, Y0), (X0, Y0))):
        if open_side and ay == by == y0:
            continue
        n = max(int(math.hypot(Bx - Ax, By - Ay) / step), 2)
        way += [((ax + (bx - ax) * k / n, ay + (by - ay) * k / n), (Ax + (Bx - Ax) * k / n, Ay + (By - Ay) * k / n)) for k in range(n)]
    if open_side:
        way.append(((x1, y0), (X1, Y0)))
    drift = ndimage.gaussian_filter1d(random.normal(0, 1, len(way)), 2.2, mode="wrap")
    drift = drift / drift.std() * rough + random.normal(0, rough * 0.25, len(way))
    shares = (0, 0.12, 0.3, 0.5, 0.7, 0.86, 0.97, 1.0)
    bm, rows = bmesh.new(), []
    for ((a, b), (A, B)), d in zip(way, drift):
        far = max(math.hypot(A - a, B - b), 0.1)
        row = []
        for t in shares:
            s = t * (1 + d / far)
            y = b + (B - b) * s
            if open_side:
                y = max(y, y0)
            lift = 1 - t * t * (3 - 2 * t)
            z = foot + (top - foot) * lift + (random.normal(0, bumps) if 0 < t < 0.97 else 0)
            row.append(bm.verts.new((a + (A - a) * s, y, z if t < 1 else foot - 0.5)))
        rows.append(row)
    n = len(rows)
    for i in range(n - 1 if open_side else n):
        p, q = rows[i], rows[(i + 1) % n]
        for k in range(len(shares) - 1):
            bm.faces.new((p[k], p[k + 1], q[k + 1], q[k]))
    st._facing(bm, (0, 0, 1))
    return st._add_open(kit, bm, material)


def metals(kit):
    kit.use("Iron", "rust_coarse_01", tile=75, tint=(0.30, 0.27, 0.26), roughness=0.95, metallic=0.2, normal_strength=1.6)
    kit.use("Worn", "metal_plate_02", tile=70, tint=(1.0, 0.94, 0.88), roughness=0.62, metallic=0.85)
    kit.plain("Hole", "#060606", rough=1.0)


def basin():
    kit = st.Kit("CatchBasin", seed=9)
    random = np.random.default_rng(9)
    kit.own("Kerb", STONES, tile=180)
    metals(kit)
    kit.use("Patch", "asphalt_track", tile=200, tint=(2.4, 2.9, 3.1), roughness=1.0)
    stone(kit, 1, 0.3, 28.0, material="Kerb", columns=34, centre=90)
    stone(kit, 3, 152.0, 179.7, material="Kerb", columns=34, centre=90)
    # The hood: a heavy casting with a tread on top and a mouth in the face of the kerb.
    nose = [(15.4 + 2.9 * math.sin(a), -1.7 + 2.9 * math.cos(a)) for a in np.linspace(0, math.pi / 2, 7)]
    prism(kit, [(0.0, -1.2), (0.0, 1.2), *nose, (18.3, -2.9), (17.9, -3.3), (16.3, -3.3), (16.0, -1.2)], -61.6, 61.6, "Iron")
    for i in range(29):
        for k in range(4):
            x, y = -56 + i * 4 + (k % 2) * 2, 2.9 + k * 3.5
            if x < 58:
                kit.box((x - 1.35, y - 0.42, 1.1), (x + 1.35, y + 0.42, 1.42), "Worn", bevel=0.12, turn=("z", 45 if (i + k) % 2 else -45, (x, y, 0)))
    kit.box((-61.6, 15.6, -12.6), (-55.5, 18.3, -2.9), "Iron", bevel=0.35)
    kit.box((55.5, 15.6, -12.6), (61.6, 18.3, -2.9), "Iron", bevel=0.35)
    for x in (-18.6, 18.6):
        kit.box((x - 1.7, 15.8, -12.4), (x + 1.7, 17.9, -2.9), "Iron", bevel=0.4)
    kit.box((-55.6, 15.9, -12.6), (55.6, 19.2, -11.1), "Iron", bevel=0.3)
    kit.box((-55.6, 15.6, -11.4), (55.6, 16.12, -3.0), "Hole")
    # Two grates in one frame, a hand's width in front of it.
    x0, x1, y0, y1, low, top = -59.0, 59.0, 19.2, 73.0, ROAD - 0.4, ROAD + 1.45
    for lo, hi in (((x0, y0), (x1, y0 + 3.6)), ((x0, y1 - 3.6), (x1, y1)), ((x0, y0), (x0 + 3.6, y1)), ((x1 - 3.6, y0), (x1, y1)), ((-2.2, y0), (2.2, y1))):
        kit.box((*lo, low), (*hi, top - 0.2 if hi[0] - lo[0] > 5 else top - 0.12), "Iron", bevel=0.3)
    kit.box((x0 + 1, y0 + 1, low), (x1 - 1, y1 - 1, ROAD + 0.12), "Hole")
    for side in (-1, 1):
        a, b = sorted((side * 2.9, side * 54.6))
        gy0, gy1 = y0 + 4.1, y1 - 4.1
        for y in (gy0, (gy0 + gy1) / 2 - 1.1, gy1 - 2.2):
            kit.box((a, y, low), (b, y + 2.2, top - 0.35), "Iron", bevel=0.25)
        n = 10
        for i in range(n):
            x = a + 1.3 + (b - a - 2.6) * i / (n - 1)
            sag = 0.12 * random.random()
            kit.box((x - 1.25, gy0, low), (x + 1.25, gy1, top - 0.1 - sag), "Iron", bevel=0.35)
            kit.box((x - 0.8, gy0 + 0.7, top - 0.4), (x + 0.8, gy1 - 0.7, top - sag), "Worn", bevel=0.3)
    apron(kit, (x0 + 0.2, 18.0, x1 - 0.2, y1 - 0.2), (-76, 17.0, 78, 91), ROAD + 1.2, ROAD + 0.12, "Patch", random, open_side=True)
    return kit.finish(PACKAGE, title="Catch basin", lods=[1.0, 0.45, 0.15], sharp=40)


def plate():
    """The steel plate over an open trench, with cold asphalt pushed against its edges."""
    kit = st.Kit("RoadPlate", seed=12)
    random = np.random.default_rng(12)
    kit.use("Steel", "metal_plate_02", tile=170, tint=(0.62, 0.54, 0.48), roughness=0.85, metallic=0.55)
    kit.plain("Hole", "#060606", rough=1.0)
    kit.use("Patch", "asphalt_track", tile=200, tint=(2.0, 2.4, 2.6), roughness=1.0)
    kit.box((-122, -76, -0.5), (122, 76, 1.7), "Steel", bevel=0.35)
    for x, y in ((-108, -62), (108, -62), (-108, 62), (108, 62), (0, 64), (0, -64)):
        kit.lathe((x, y, 0), [(0.0, 0.0), (1.9, 0.0), (1.9, 1.74), (0.0, 1.74)], "Hole", sides=14)
    apron(kit, (-121.6, -75.6, 121.6, 75.6), (-141, -95, 142, 94), 1.5, 0.12, "Patch", random, rough=2.6, step=6)
    return kit.finish(PACKAGE, title="Road plate", lods=[1.0, 0.5, 0.2], sharp=40, extra={"solid": False})


def ramp():
    """A way up for wheels: asphalt laid against the kerb, as at every building site, and the yellow plate with domes on the flags behind it."""
    kit = st.Kit("KerbRamp", seed=14)
    random = np.random.default_rng(14)
    kit.own("Kerb", STONES, tile=180)
    kit.use("Patch", "asphalt_track", tile=200, tint=(2.2, 2.6, 2.8), roughness=1.0)
    kit.use("Yellow", "rusty_metal_03", tile=150, tint=(0.95, 0.80, 0.62), roughness=0.9, metallic=0.0)
    stone(kit, 4, material="Kerb")
    nx, ny = 46, 26
    lumps = ndimage.gaussian_filter(random.normal(0, 1, (nx + 1, ny + 1)), 1.6)
    lumps = lumps / lumps.std() * 0.30 + random.normal(0, 0.07, (nx + 1, ny + 1))
    edge = ndimage.gaussian_filter1d(random.normal(0, 1, nx + 1), 2.0) * 5
    bm = bmesh.new()
    grid = []
    for i in range(nx + 1):
        x = -89.5 + 179 * i / nx
        side = min(max((89.5 - abs(x)) / 24, 0), 1)
        side = side * side * (3 - 2 * side)
        row = []
        for k in range(ny + 1):
            t = k / ny
            y = 13.2 + (92 + edge[i] - 26 * (1 - side)) * t
            lift = max(1 - t, 0) ** 1.08
            z = ROAD + 0.1 + (13.0 * lift + lumps[i, k] * min(4 * t, 1) * min(8 * (1 - t), 1)) * side
            row.append(bm.verts.new((x, y, z if 0 < k < ny and 0 < i < nx or k == 0 and side > 0.9 else min(z, ROAD - 0.4) if k == ny or i in (0, nx) else z)))
        grid.append(row)
    for i in range(nx):
        for k in range(ny):
            bm.faces.new((grid[i][k], grid[i][k + 1], grid[i + 1][k + 1], grid[i + 1][k]))
    st._facing(bm, (0, 0, 1))
    st._add_open(kit, bm, "Patch")
    kit.box((-60.5, -67, 0.6), (60.5, -5.5, 1.75), "Yellow", bevel=0.3)
    for i in range(20):
        for k in range(10):
            kit.lathe((-57 + 6 * i, -63.2 + 6 * k, 1.6), [(1.35, 0.0), (1.2, 0.35), (0.75, 0.58), (0.0, 0.62)], "Yellow", sides=8)
    return kit.finish(PACKAGE, title="Asphalt ramp at a kerb", lods=[1.0, 0.45, 0.12], sharp=50)


def stack():
    """The orange and white chimney over a leaking steam pipe."""
    kit = st.Kit("SteamStack", seed=15)
    random = np.random.default_rng(15)
    kit.use("White", "rusty_metal_02", tile=170, tint=(0.92, 0.90, 0.86), roughness=0.75, metallic=0.0, normal_strength=0.5)
    kit.use("Orange", "rusty_metal_02", tile=170, tint=(0.95, 0.17, 0.015), roughness=0.75, metallic=0.0, normal_strength=0.5)
    metals(kit)
    kit.use("Patch", "asphalt_track", tile=200, tint=(2.2, 2.6, 2.8), roughness=1.0)
    sides, r = 40, 30.0
    dent = [(random.uniform(0, 6.28), random.uniform(20, 220), random.uniform(8, 20), random.uniform(0.5, 2.6)) for _ in range(11)]

    def skin(z, way, radius):
        push = sum(deep * math.exp(-((z - h) / wide) ** 2 - ((((way - at + math.pi) % (2 * math.pi)) - math.pi) * radius / wide) ** 2) for at, h, wide, deep in dent)
        return radius - push
    bands = [(12, 52), (52, 92), (92, 132), (132, 172), (172, 212), (212, 240)]
    for n, (z0, z1) in enumerate(bands):
        bm, rows = bmesh.new(), []
        for z in np.linspace(z0, z1, 9):
            radius = r + (0.0 if z > 14 else 0.6)
            rows.append([bm.verts.new((skin(z, a, radius) * math.sin(a), skin(z, a, radius) * math.cos(a), z)) for a in np.linspace(0, 2 * math.pi, sides + 1)[:-1]])
        for a, b in zip(rows, rows[1:]):
            for i in range(sides):
                bm.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i]))
        bm.normal_update()
        for f in bm.faces:
            c = f.calc_center_median()
            if f.normal.x * c.x + f.normal.y * c.y < 0:
                f.normal_flip()
        st._add_open(kit, bm, "Orange" if n % 2 == 0 else "White")
    kit.lathe((0, 0, 0), [(r + 0.2, 236.8), (r + 1.3, 237.0), (r + 1.3, 240.8), (r - 1.0, 240.8), (r - 1.4, 170.0), (0.0, 169.0), (0.0, 168.0), (r - 0.9, 168.0), (r + 0.2, 236.8)], "Hole", sides=sides)
    kit.lathe((0, 0, 0), [(r - 1.0, 0.4), (r + 9.0, 0.4), (r + 9.0, 1.6), (r + 1.2, 2.2), (r + 0.9, 13.4), (r - 0.4, 13.4), (r - 1.0, 0.4)], "Iron", sides=sides)
    for k in range(8):
        a = 2 * math.pi * k / 8 + 0.2
        kit.lathe(((r + 5.6) * math.sin(a), (r + 5.6) * math.cos(a), 1.3), [(0.0, 0.0), (1.4, 0.0), (1.4, 1.3), (0.0, 1.5)], "Worn", sides=6)
    for z in (52, 132, 212):  # the straps that hold its parts together
        kit.lathe((0, 0, 0), [(r - 0.5, z - 1.3), (r + 0.55, z - 1.3), (r + 0.55, z + 1.3), (r - 0.5, z + 1.3), (r - 0.5, z - 1.3)], "Worn", sides=sides)
    apron(kit, (-36, -36, 36, 36), (-62, -58, 60, 63), 1.0, 0.12, "Patch", random, rough=2.4, step=6)
    kit.box((-37, -37, -0.3), (37, 37, 1.05), "Patch", bevel=0.3)
    return kit.finish(PACKAGE, title="Steam chimney", lods=[1.0, 0.4, 0.12], sharp=40, extra={"solid": True, "boxes": [[[-32, -32, 0], [32, 32, 240]]]})


JOBS = {"Surfaces": surfaces}
JOBS.update({name: (lambda name=name: flag(name, half=name == "FlagHalf")) for name in gp.FLAGS})
JOBS.update({name: (lambda name=name: kerb(name)) for name in KERBS})
JOBS.update({"KerbRamp": ramp, "PavementCorner": corner,
             **{f"PavementWedge{n}": (lambda n=n, row=row, cells=cells: wedge(f"PavementWedge{n}", row, cells)) for n, row, cells in (("A", 0, (0, 3)), ("B", 2, (5, 1)), ("C", 3, (2, 4)))}, "SteamStack": stack, "CatchBasin": basin, "RoadPlate": plate,
             "ManholeA": lambda: cover("ManholeA", "Water manhole", ["water"], 2600), "ManholeB": lambda: cover("ManholeB", "Sewer manhole", ["round"], 3200),
             "ManholeC": lambda: cover("ManholeC", "Square manhole", ["square"], 3000), "CoverUtility": lambda: cover("CoverUtility", "Utility lid", ["square"], 2200),
             "CoverWater": lambda: cover("CoverWater", "Water valve cover", ["water"], 700), "CoverGas": lambda: cover("CoverGas", "Gas valve cover", ["water"], 700),
             "CoalCover": lambda: cover("CoalCover", "Coal hole cover", ["round"], 900)})


if __name__ == "__main__":
    asked = sys.argv[1:]
    for name, job in JOBS.items():
        if not asked or any(name.startswith(a) for a in asked):
            job()
