"""Builds what stands in the court of a tower: paving, a stepped platform with a sculpture, seat walls, raised beds with hedges,
benches, light columns, bollards, tree grates, a flagpole and the stone with the tower's name. Runs in Blender's Python.

    python Tools/assets/street/build_furniture_court.py [name ...]

Origin on the ground in the middle of each piece, x along it. Every piece has finished ends, so it can stand alone and at any angle.
"""
import math
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import street_lib as street  # first: it brings Blender
from street_lib import Kit, bmesh, bpy, lib, mathutils

import build_furniture as things
import build_furniture_trees as trees

import numpy as np
from PIL import Image, ImageDraw

PACKAGE = "furniture_court"
PICTURES = street.BUILT / "Street" / "CourtPictures"
V = mathutils.Vector
MAKERS = {}


def maker(f):
    MAKERS[f.__name__] = f
    return f


# ---------------------------------------------------------------- materials and shapes

def look(kit, *slots):
    """The few materials that all pieces share."""
    known = {"Stone": lambda: kit.use("Stone", "gravel_embedded_concrete", 100, tint=(0.92, 0.95, 1.0), roughness=0.9),
             "Dark": lambda: kit.use("Dark", "gravel_embedded_concrete", 100, tint=(0.22, 0.225, 0.24), roughness=0.55),
             "Broken": lambda: kit.use("Broken", "granular_concrete", 60, tint=(1.5, 1.5, 1.5), roughness=1.0),
             "Steel": lambda: kit.plain("Steel", "#8b8f92", 0.32, 1.0),
             "Bronze": lambda: kit.plain("Bronze", "#2b2723", 0.42, 0.8),
             "Iron": lambda: kit.plain("Iron", "#24221f", 0.62, 0.6),
             "Wood": lambda: kit.plain("Wood", "#7a5a3c", 0.6),
             "Soil": lambda: kit.use("Soil", "brown_mud_dry", 90, tint=(0.5, 0.45, 0.4)),
             "Red": lambda: kit.plain("Red", "#a3201a", 0.38),
             "Lamp": lambda: kit.plain("Lamp", "#fff0d6", 0.3, glow=(6.0, 5.1, 3.7)),
             "LampOff": lambda: kit.plain("LampOff", "#b9b7ae", 0.35)}
    for s in slots:
        known[s]()


def finish(kit, title, **more):
    return things.finish(kit, title, package=PACKAGE, **more)


def rubble(kit, at, size, slot, random, flat=0.7):
    """A chunk of stone: what is left between a few planes."""
    bm = bmesh.new()
    for _ in range(13):
        p = V([random.normal(0, 1) for _ in range(3)]).normalized() * size * 0.5
        bm.verts.new((p.x * random.uniform(0.8, 1.2), p.y * random.uniform(0.8, 1.2), p.z * flat))
    made = bmesh.ops.convex_hull(bm, input=bm.verts)
    bmesh.ops.delete(bm, geom=[g for g in made["geom_interior"] if isinstance(g, bmesh.types.BMVert)], context="VERTS")
    low = min(v.co.z for v in bm.verts)
    bmesh.ops.transform(bm, matrix=mathutils.Matrix.Translation(V(at) + V((0, 0, -low - 0.4))) @ mathutils.Matrix.Rotation(random.uniform(0, 6.28), 4, "Z"), verts=bm.verts)
    kit.add(bm, slot, smooth=False, shift="random")


def snapped(kit, lo, hi, side, slot, random, deep=11.0, turn=None, inside="Broken"):
    """A block that broke off at its -x (side -1) or +x end (side 1)."""
    (x0, y0, z0), (x1, y1, z1) = lo, hi
    at, far = (x1, x0) if side > 0 else (x0, x1)
    ny, nz = max(int((y1 - y0) / 4), 3), max(int((z1 - z0) / 4), 3)
    planes = [(random.uniform(-0.55, 0.55), random.uniform(-0.55, 0.55), random.uniform(0, deep * 0.6)) for _ in range(5)]
    my, mz = (y0 + y1) / 2, (z0 + z1) / 2

    def x_of(y, z):
        return at - side * (max(a * (y - my) + b * (z - mz) + c for a, b, c in planes) * 0.75 + random.uniform(0, deep * 0.12))

    bm = bmesh.new()
    face = [[bm.verts.new((x_of(y0 + (y1 - y0) * i / ny, z0 + (z1 - z0) * j / nz), y0 + (y1 - y0) * i / ny, z0 + (z1 - z0) * j / nz)) for j in range(nz + 1)] for i in range(ny + 1)]
    for i in range(ny):
        for j in range(nz):
            bm.faces.new((face[i][j], face[i + 1][j], face[i + 1][j + 1], face[i][j + 1]))
    rim = [face[i][0] for i in range(ny)] + [face[ny][j] for j in range(nz)] + [face[i][nz] for i in range(ny, 0, -1)] + [face[0][j] for j in range(nz, 0, -1)]
    end = [bm.verts.new((far, v.co.y, v.co.z)) for v in rim]
    n = len(rim)
    for k in range(n):
        bm.faces.new((rim[k], rim[(k + 1) % n], end[(k + 1) % n], end[k]))
    bm.faces.new(end)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.faces.ensure_lookup_table()
    whole = kit.add(bm, slot, turn=lib.around(turn), shift="random")
    rough = bpy.data.materials.get(inside) or bpy.data.materials.new(inside)
    whole.data.materials.append(rough)
    index = [1 if p.index < ny * nz else 0 for p in whole.data.polygons]
    whole.data.polygons.foreach_set("material_index", index)
    whole.data.polygons.foreach_set("use_smooth", [i == 0 for i in index])


def courses(a, b, count):
    """Splits a length into stones with a joint of 0.8 between them."""
    step = (b - a) / count
    return [(a + i * step + (0.4 if i else 0), a + (i + 1) * step - (0.4 if i < count - 1 else 0)) for i in range(count)]


# ---------------------------------------------------------------- the ground and the platform

def paver(name, swap):
    """Three metres of long granite slabs in rows, one row of six stones shorter than the other."""
    kit = Kit(name, seed=swap + 1)
    look(kit, "Stone")
    random = np.random.default_rng(swap + 3)
    for row in range(6):
        y0 = -150 + 50 * row
        cuts = [-150, -100, 0, 100, 150] if (row + swap) % 2 else [-150, -50, 50, 150]
        for x0, x1 in zip(cuts, cuts[1:]):
            shade = 1 + random.normal(0, 0.045)
            kit.box((x0 + 0.3, y0 + 0.3, -1.2), (x1 - 0.3, y0 + 49.7, 1.2 + random.uniform(-0.12, 0.08)), "Stone", bevel=0.3, skip="-z", shift="random", tint=(shade, shade, shade))
    return finish(kit, "Granite paving", solid=False)


@maker
def CourtPaverA():
    paver("CourtPaverA", 0)


@maker
def CourtPaverB():
    paver("CourtPaverB", 1)


@maker
def CourtBand():
    """Dark stone that leads across the paving, lying in it."""
    kit = Kit("CourtBand", seed=3)
    look(kit, "Dark")
    for a, b in courses(-150, 150, 3):
        kit.box((a, -14, -1), (b, 14, 1.4), "Dark", bevel=0.3, skip="-z", shift="random")
    finish(kit, "Band of dark granite", solid=False)


@maker
def CourtStage():
    """A platform of three steps on all sides, 712 x 572 at the ground, 42 high."""
    kit = Kit("CourtStage", seed=5)
    look(kit, "Stone", "Dark")
    half = (280.0, 210.0)
    for level in range(3):
        out = 38.0 * (2 - level)
        hx, hy, z0, z1 = half[0] + out, half[1] + out, 14.0 * level, 14.0 * (level + 1)
        wide = 38.0 + 6.0
        for a, b in courses(-hx, hx, 6):
            for s in (-1, 1):
                kit.box((a, min(s * hy, s * (hy - wide)), z0), (b, max(s * hy, s * (hy - wide)), z1), "Stone", bevel=0.9, shift="random")
        for a, b in courses(-hy + wide + 0.4, hy - wide - 0.4, 4):
            for s in (-1, 1):
                kit.box((min(s * hx, s * (hx - wide)), a, z0), (max(s * hx, s * (hx - wide)), b, z1), "Stone", bevel=0.9, shift="random")
        # A line of dark stone along the edge of each step, for those who look down.
        for s in (-1, 1):
            kit.box((-hx + 4, min(s * (hy - 4), s * (hy - 8)), z1 - 0.5), (hx - 4, max(s * (hy - 4), s * (hy - 8)), z1 + 0.15), "Dark", bevel=0.05)
            kit.box((min(s * (hx - 4), s * (hx - 8)), -hy + 8, z1 - 0.5), (max(s * (hx - 4), s * (hx - 8)), hy - 8, z1 + 0.15), "Dark", bevel=0.05)
    for a, b in courses(-half[0] + 44.8, half[0] - 44.8, 4):
        for c, d in courses(-half[1] + 44.8, half[1] - 44.8, 3):
            kit.box((a, c, 30), (b, d, 42), "Stone", bevel=0.4, skip="-z", shift="random")
    boxes = [[[-half[0] - 38 * (2 - n), -half[1] - 38 * (2 - n), 14 * n], [half[0] + 38 * (2 - n), half[1] + 38 * (2 - n), 14 * (n + 1)]] for n in range(3)]
    finish(kit, "Stepped granite platform", boxes=boxes)


@maker
def CourtSculpture():
    """A loop of red steel that never quite closes for the eye, 4.6 m high. One can walk through it."""
    kit = Kit("CourtSculpture", seed=6)
    look(kit, "Red", "Dark", "Steel")
    n, rings = 96, []
    sign = lambda v, p: math.copysign(abs(v) ** p, v)  # noqa: E731
    path = [V((178 * sign(math.cos(t), 0.72), 62 * math.sin(2 * t + 0.5), 236 + 202 * sign(math.sin(t), 0.72))) for t in (2 * math.pi * k / n for k in range(n))]
    up = V((0, 1, 0))
    for k in range(n + 1):
        p, way = path[k % n], (path[(k + 1) % n] - path[(k - 1) % n]).normalized()
        side = (up - way * up.dot(way)).normalized()
        other = way.cross(side)
        turn = math.pi / 2 * k / n  # a quarter turn on the way round, so that its edges meet again
        a, b = side * math.cos(turn) + other * math.sin(turn), other * math.cos(turn) - side * math.sin(turn)
        size = 25 - 5 * (p.z - 34) / 404
        c = size - 2.2
        rings.append([p + a * x + b * y for x, y in ((size, -c), (size, c), (c, size), (-c, size), (-size, c), (-size, -c), (-c, -size), (c, -size))])
    things.loft(kit, rings, "Red", ends=False)
    low = min(path, key=lambda p: p.z)
    kit.box((low.x - 62, low.y - 36, 0), (low.x + 62, low.y + 36, 3), "Steel", bevel=0.6)
    kit.profile([(low.x - 48, 2.5), (low.x + 48, 2.5), (low.x + 34, 16), (low.x - 34, 16)], low.y - 20, low.y + 20, "Red", axis="y", bevel=0.8)
    things.bolts(kit, [(low.x + x, low.y + y, 3) for x in (-54, -20, 20, 54) for y in (-29, 29)], "Steel", 2.4, 2.2)
    kit.box((130, 118, 0), (170, 142, 34), "Dark", bevel=0.8, turn=("x", 0, (0, 0, 0)))  # the stone with its name
    kit.box((133, 141.6, 14), (167, 142.4, 30), "Steel", bevel=0.2)
    boxes = []
    for k in range(0, n, 6):  # what one runs into: short boxes along the loop
        some = [path[(k + i) % n] for i in range(7)]
        lo, hi = [min(p[a] for p in some) - 19 for a in range(3)], [max(p[a] for p in some) + 19 for a in range(3)]
        if lo[2] < 210:
            boxes.append([[round(v) for v in (lo[0], lo[1], max(lo[2], 0))], [round(v) for v in hi]])
    finish(kit, "Loop of red steel", boxes=boxes)


# ---------------------------------------------------------------- walls, beds, benches

def seat_wall(kit, x0, x1, high, deep=44.0, stones=2, knobs=True):
    """A low wall: dark foot set back, granite slabs, coping."""
    kit.box((x0 + 3, -deep / 2 + 4, 0), (x1 - 3, deep / 2 - 4, 5), "Dark", bevel=0.3)
    rows = max(int(round((high - 13) / 40)), 1)
    for r in range(rows):
        z0, z1 = 4.5 + (high - 12.5) * r / rows, 4.5 + (high - 12.5) * (r + 1) / rows - 0.5
        for a, b in courses(x0 + 1.5, x1 - 1.5, stones + 1 + r % 2):
            kit.box((a, -deep / 2 + 2, z0), (b, deep / 2 - 2, z1), "Stone", bevel=0.35, shift="random")
    for a, b in courses(x0, x1, stones):
        kit.box((a, -deep / 2 - 1, high - 8), (b, deep / 2 + 1, high), "Stone", bevel=0.9, shift="random")
        for x in ((a + b) / 2 - 30, (a + b) / 2 + 30) if knobs else ():  # no skateboards
            for s in (-1, 1):
                kit.box((x - 2.4, s * (deep / 2 + 0.6) - 1.6, high - 3), (x + 2.4, s * (deep / 2 + 0.6) + 1.6, high + 1.4), "Steel", bevel=0.5)


@maker
def CourtWall():
    kit = Kit("CourtWall", seed=11)
    look(kit, "Stone", "Dark", "Steel")
    seat_wall(kit, -120, 120, 46)
    finish(kit, "Seat wall of granite", boxes=[[[-120, -23, 0], [120, 23, 46]]])


@maker
def CourtWallHigh():
    kit = Kit("CourtWallHigh", seed=12)
    look(kit, "Stone", "Dark", "Steel")
    seat_wall(kit, -120, 120, 98, deep=36, knobs=False)
    finish(kit, "Low wall of granite", boxes=[[[-120, -19, 0], [120, 19, 98]]])


@maker
def CourtWallBroken():
    kit = Kit("CourtWallBroken", seed=13)
    look(kit, "Stone", "Dark", "Steel", "Broken")
    random = np.random.default_rng(5)
    kit.box((-117, -19, 0), (-14, 19, 5), "Dark", bevel=0.3)
    snapped(kit, (-118.5, -21, 4.5), (-8, 21, 37.6), 1, "Stone", random, 16)
    snapped(kit, (-120, -23, 38), (-22, 23, 46), 1, "Stone", random, 13)
    snapped(kit, (18, -21, 0), (120, 21, 33), -1, "Stone", random, 18, turn=("z", 11, (120, 0, 0)))
    snapped(kit, (14, -16, 0), (112, 30, 8), -1, "Stone", random, 12, turn=("z", 17, (64, 62, 0)))
    for _ in range(26):
        size = random.uniform(3, 15)
        rubble(kit, (random.normal(6, 24), random.normal(4, 24), 0), size, "Broken" if random.uniform() < 0.7 else "Stone", random)
    finish(kit, "Seat wall of granite, broken", boxes=[[[-120, -23, 0], [-14, 23, 46]], [[24, -36, 0], [122, 22, 33]]])


def bed(kit, hx, hy, high, wide=16.0, stones=(3, 2)):
    """Four walls of granite round some soil."""
    kit.box((-hx + 4, -hy + 4, 0), (hx - 4, hy - 4, 5), "Dark", bevel=0.3)
    for a, b in courses(-hx, hx, stones[0]):
        for s in (-1, 1):
            kit.box((a, min(s * hy, s * (hy - wide)), 4.5), (b, max(s * hy, s * (hy - wide)), high), "Stone", bevel=0.9, shift="random")
    for a, b in courses(-hy + wide + 0.4, hy - wide - 0.4, stones[1]):
        for s in (-1, 1):
            kit.box((min(s * hx, s * (hx - wide)), a, 4.5), (max(s * hx, s * (hx - wide)), b, high), "Stone", bevel=0.9, shift="random")
    n, m = int(hx / 12), int(hy / 12)
    x, y = np.linspace(-hx + wide - 2, hx - wide + 2, n + 1), np.linspace(-hy + wide - 2, hy - wide + 2, m + 1)
    kit.grid([[(a, b, high - 7 + 2.2 * math.sin(a * 0.05 + b * 0.031) + 1.3 * math.sin(b * 0.09 - a * 0.04)) for a in x] for b in y[::-1]], "Soil")


def hedge(kit, lo, hi, random, apart=30.0):
    """A clipped hedge: a dark core with sprigs all over it."""
    lo, hi = np.array(lo, float), np.array(hi, float)
    kit.box(lo + 5, hi - 5, "Shade", bevel=3)
    size, middle = hi - lo, (lo + hi) / 2
    feet, faces = [], []
    for axis, side in ((0, -1), (0, 1), (1, -1), (1, 1), (2, 1)):
        a, b = [k for k in range(3) if k != axis]
        count = int(size[a] * size[b] / apart)
        p = np.zeros((count, 3))
        p[:, a], p[:, b] = random.uniform(lo[a], hi[a], count), random.uniform(lo[b], hi[b], count)
        p[:, axis] = (hi if side > 0 else lo)[axis] - side * random.uniform(2, 9, count)
        out = np.zeros((count, 3))
        out[:, axis] = side
        feet.append(p)
        faces.append(out)
    feet, faces = np.concatenate(feet), np.concatenate(faces)
    along = faces * 0.55 + random.normal(0, 0.55, feet.shape) + (0, 0, 0.35)
    along /= np.linalg.norm(along, axis=1, keepdims=True)
    face = faces + random.normal(0, 0.35, feet.shape) + 0.2 * (feet - middle) / size
    face -= along * np.einsum("ij,ij->i", face, along)[:, None]
    face /= np.linalg.norm(face, axis=1, keepdims=True)
    mesh = trees.Mesh()
    mesh.cards(feet, along, face, random.uniform(10, 16, len(feet)), random.integers(0, trees.CELLS ** 2, len(feet)), np.radians(random.uniform(5, 25, len(feet))), face, slot=0)
    kit.take([mesh.object("hedge", ["Leaves"])])


def green(kit):
    kit.own("Leaves", trees.sheet("Box"), roughness=0.62, metallic=0.0)
    kit.plain("Shade", "#121a0c", 0.95)


@maker
def CourtBed():
    kit = Kit("CourtBed", seed=21)
    look(kit, "Stone", "Dark", "Soil")
    green(kit)
    bed(kit, 150, 70, 48)
    hedge(kit, (-128, -48, 40), (128, 48, 95), np.random.default_rng(3))
    finish(kit, "Raised bed with a hedge", boxes=[[[-150, -70, 0], [150, 70, 48]]])


@maker
def CourtBedTree():
    """For a tree in its middle: set that 40 higher than the bed."""
    kit = Kit("CourtBedTree", seed=22)
    look(kit, "Stone", "Dark", "Soil")
    green(kit)
    bed(kit, 160, 160, 48, wide=34, stones=(3, 2))
    random = np.random.default_rng(8)
    for k in range(9):  # low bushes round the trunk
        a = 2 * math.pi * k / 9 + random.uniform(-0.2, 0.2)
        r, s = random.uniform(62, 88), random.uniform(15, 24)
        c = (r * math.cos(a), r * math.sin(a))
        hedge(kit, (c[0] - s, c[1] - s, 38), (c[0] + s, c[1] + s, 38 + s * random.uniform(1.1, 1.5)), random)
    finish(kit, "Raised bed for a tree", boxes=[[[-160, -160, 0], [160, 160, 48]]])


@maker
def CourtBench():
    kit = Kit("CourtBench", seed=23)
    look(kit, "Wood", "Steel", "Stone")
    for x in (-68, 68):
        kit.box((x - 21, -20, 0), (x + 21, 20, 36), "Stone", bevel=0.9, shift="random")
        kit.box((x - 4, -23, 36), (x + 4, 23, 38.4), "Steel", bevel=0.4)
    for k in range(5):
        y = -23.4 + 10.4 * k
        kit.box((-110, y, 38.4), (110, y + 9.2, 44.6), "Wood", bevel=0.7, grain="x", shift="random")
    finish(kit, "Bench without a back", boxes=[[[-110, -24, 0], [110, 24, 45]]])


@maker
def CourtGrate():
    """The iron grate round the trunk of a tree that stands in the paving."""
    kit = Kit("CourtGrate", seed=24)
    look(kit, "Iron", "Soil")
    kit.lathe((0, 0, 0), [(27, 0.3), (84, 0.3), (84, -1), (27, -1), (27, 0.3)], "Soil", sides=40)
    for r0, r1 in ((27, 31), (46, 49), (64, 67), (81, 86)):
        kit.lathe((0, 0, 0), [(r0, 0), (r0, 1.9), (r1, 1.9), (r1, 0), (r0, 0)], "Iron", sides=48, bevel=0.15)
    for k in range(72):
        a = math.tau * k / 72
        c, s = math.cos(a), math.sin(a)
        for r0, r1 in ((30.5, 46.5), (48.5, 64.5), (66.5, 81.5)):
            if r0 < 40 and k % 2:
                continue
            kit.box((r0, -0.9, 0), (r1, 0.9, 1.7), "Iron", bevel=0.0, turn=("z", math.degrees(math.atan2(s, c)), (0, 0, 0)), skip="-z")
    finish(kit, "Tree grate", solid=False)


@maker
def CourtBollard():
    kit = Kit("CourtBollard", seed=25)
    look(kit, "Steel", "Lamp", "LampOff", "Iron")
    kit.lathe((0, 0, 0), [(11, 0), (11, 1.6), (8, 2.0), (7.4, 2.0), (7.4, 76), (6.6, 76)], "Steel", sides=24)
    things.glowing(kit, [kit.lathe((0, 0, 0), [(6.2, 75.5), (6.2, 82.5)], "LampOff", sides=24)])
    kit.lathe((0, 0, 0), [(6.6, 82), (7.4, 82), (7.4, 92.5), (6.6, 94.4), (0, 95)], "Steel", sides=24)
    finish(kit, "Steel bollard with a light", lens=(0, 0, 79), boxes=[[[-7, -7, 0], [7, 7, 95]]], extra={"small": True})


# ---------------------------------------------------------------- tall things

def foot(kit, high):
    kit.box((-13, -13, 0), (13, 13, 2.2), "Bronze", bevel=0.5)
    things.bolts(kit, [(a, b, 2.2) for a in (-10.4, 10.4) for b in (-10.4, 10.4)], "Bronze", 1.3, 1.4)
    kit.box((-9, -9, 2), (9, 9, high), "Bronze", bevel=0.9)


def shaft(kit, low, burns):
    kit.box((-9, -9, low), (9, 9, 296), "Bronze", bevel=0.9)
    kit.box((-9.02, -4.2, 38), (-8.6, 4.2, 62), "Bronze", bevel=0.2)
    for a in (-7.9, 7.9):
        for b in (-7.9, 7.9):
            kit.box((a - 1.1, b - 1.1, 295), (a + 1.1, b + 1.1, 402), "Bronze", bevel=0.25)
    lens = kit.box((-7.2, -7.2, 296), (7.2, 7.2, 401), "LampOff", bevel=0.4)
    if burns:
        things.glowing(kit, [lens])
    for z in (330, 366):
        kit.box((-8.8, -8.8, z), (8.8, 8.8, z + 1.2), "Bronze", bevel=0.2)
    kit.box((-9.6, -9.6, 401), (9.6, 9.6, 410), "Bronze", bevel=1.0)


@maker
def CourtLight():
    kit = Kit("CourtLight", seed=31)
    look(kit, "Bronze", "Lamp", "LampOff")
    foot(kit, 20)
    shaft(kit, 18, True)
    finish(kit, "Light column", lens=(0, 0, 350), boxes=[[[-9, -9, 0], [9, 9, 410]]])


@maker
def CourtLightFallen():
    """Torn off its foot and thrown down along +x."""
    kit = Kit("CourtLightFallen", seed=32)
    look(kit, "Bronze", "LampOff", "Broken", "Iron")
    shaft(kit, 16, False)
    yaw = math.radians(7)

    def fall(p):
        run, side = p.z + 10, p.y
        return V((run * math.cos(yaw) - side * math.sin(yaw), 9 + run * math.sin(yaw) + side * math.cos(yaw), 9.7 - p.x))

    things.deform(kit, fall)
    foot(kit, 11)
    things.deform(kit, lambda p: V((p.x + 0.45 * max(p.z - 5, 0), p.y, p.z)) if p.x < 14 and abs(p.y) < 14 else p)
    for i, far in enumerate((14, 22, 17)):
        kit.pipe([(3 + i, i * 2 - 2, 10), (8 + i * 2, i * 3 - 3, 17 + i), (14 + i * 2, 4 + i * 3, 11), (far, 9 + i * 2, 2.5)], 0.6, "Iron", sides=6)
    random = np.random.default_rng(4)
    for _ in range(9):
        rubble(kit, (random.normal(-2, 12), random.normal(0, 12), 0), random.uniform(2, 7), "Broken", random)
    finish(kit, "Light column, thrown down", boxes=[[[-13, -13, 0], [13, 13, 12]], [[24, 2, 0], [225, 48, 20]], [[225, 26, 0], [420, 70, 20]]], extra={"lit": False})


def flag_picture():
    """The flag of the United States, which belongs to nobody."""
    wide, high = 760, 400
    image = Image.new("RGB", (wide * 2, high * 2), "#f1efe9")
    d = ImageDraw.Draw(image)
    stripe = high * 2 / 13
    for k in range(0, 13, 2):
        d.rectangle((0, round(k * stripe), wide * 2, round((k + 1) * stripe) - 1), fill="#a8202f")
    blue_w, blue_h = wide * 2 * 0.4, stripe * 7
    d.rectangle((0, 0, blue_w, blue_h), fill="#2c2f5c")
    for row in range(9):
        for column_ in range(6 if row % 2 == 0 else 5):
            x, y = blue_w * (1 + 2 * column_ + row % 2) / 12, blue_h * (row + 1) / 10
            r = stripe * 0.31
            d.polygon([(x + r * (1 if k % 2 == 0 else 0.382) * math.sin(math.pi * k / 5), y - r * (1 if k % 2 == 0 else 0.382) * math.cos(math.pi * k / 5)) for k in range(10)], fill="#f1efe9")
    PICTURES.mkdir(parents=True, exist_ok=True)
    path = PICTURES / "Flag_color.jpg"
    image.resize((wide, high), Image.LANCZOS).save(path, quality=90)
    return path


@maker
def CourtFlagpole():
    """10.5 m, and no wind."""
    kit = Kit("CourtFlagpole", seed=33)
    look(kit, "Steel", "Stone")
    kit.own("Flag", {"color": flag_picture()}, roughness=0.85, metallic=0.0)
    kit.plain("Rope", "#c9c4b6", 0.9)
    kit.lathe((0, 0, 0), [(46, 0), (46, 11), (44.5, 12.5), (0, 12.5)], "Stone", sides=40)
    kit.lathe((0, 0, 12), [(17, 0), (16.4, 1.6), (11, 5), (8.6, 9)], "Steel", sides=28)
    things.tube(kit, [(0, 0, 12), (0, 0, 420), (0, 0, 760), (0, 0, 1036)], [8.2, 7.4, 5.6, 3.8], "Steel", sides=20, soft=0)
    kit.lathe((0, 0, 1036), [(0, -1), (4.6, 0), (4.6, 2.4), (2, 4), (2, 6), (5.6, 9.6), (6.8, 13.6), (5.6, 17.6), (2.4, 20.2), (0, 20.6)], "Steel", sides=20)
    kit.box((7.2, -1, 128), (10, 1, 150), "Steel", bevel=0.4)
    for y in (-1.6, 1.6):
        kit.pipe([(9.2, y, 139), (8.8, y, 420), (7.2, y, 760), (6.2, y, 1030)], 0.45, "Rope", sides=5)
    nx, nz, long, hoist, top = 60, 30, 240.0, 144.0, 1016.0
    layer = []
    for i in range(nx + 1):
        s = long * i / nx
        row = []
        for j in range(nz + 1):
            h = hoist * j / nz
            hang = min(s / 26, 1)
            fold = math.sin(s * 0.128 + h * 0.012 + 0.6) * (3 + 9 * hang) * hang
            sway = math.sin(s * 0.061 + h * 0.021) * 7 * hang
            row.append((7.0 + 0.17 * s * (1 - 0.35 * h / hoist) + sway * 0.6 + 3 * hang, fold + 0.35 * sway, top - h * (1 - 0.10 * hang) - 0.79 * s * hang + 2.2 * math.sin(s * 0.128 + 1.5)))
        layer.append(row)
    for side in (1, -1):  # cloth has two sides
        bm = bmesh.new()
        uv = bm.loops.layers.uv.new("UVMap")
        verts = [[bm.verts.new(p) for p in row] for row in layer]
        for i in range(nx):
            for j in range(nz):
                corners = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)][::side]
                f = bm.faces.new([verts[a][b] for a, b in corners])
                for l, (a, b) in zip(f.loops, corners):
                    l[uv].uv = (a / nx, 1 - b / nz)
        bm.normal_update()
        for v in bm.verts:
            v.co += v.normal * 0.12
        street._add_open(kit, bm, "Flag", uv="keep")
    finish(kit, "Flagpole", boxes=[[[-40, -40, 0], [40, 40, 12]], [[-8, -8, 0], [8, 8, 1050]]])


def letters(kit, words, size, at, slot, thick=1.4, node=""):
    """Raised letters that look to +y: `at` is the middle of their foot."""
    data = bpy.data.curves.new("words", "FONT")
    data.body, data.size, data.align_x, data.extrude, data.resolution_u = words, 1.0, "CENTER", 0.0, 3
    font = pathlib.Path(things.drawn.FONT) / "overpass-latin-800-normal.woff"
    data.font = bpy.data.fonts.load(str(font), check_existing=True)
    o = bpy.data.objects.new("words", data)
    bpy.context.scene.collection.objects.link(o)
    bpy.context.view_layer.update()
    flat = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(o)
    bm = bmesh.new()
    bm.from_mesh(flat)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    high = max(v.co.y for v in bm.verts)
    for v in bm.verts:
        v.co = V((at[0] + v.co.x * size / high, at[1], at[2] + v.co.y * size / high))
    face = bmesh.ops.extrude_face_region(bm, geom=list(bm.faces))
    bmesh.ops.translate(bm, vec=(0, thick, 0), verts=[g for g in face["geom"] if isinstance(g, bmesh.types.BMVert)])
    kit.add(bm, slot, node=node)


@maker
def CourtSign():
    kit = Kit("CourtSign", seed=34)
    look(kit, "Stone", "Dark", "Steel")
    kit.box((-140, -24, 0), (140, 24, 9), "Stone", bevel=0.9, shift="random")
    kit.box((-130, -15, 9), (130, 15, 104), "Dark", bevel=0.6, shift="random")
    letters(kit, "ALDER", 33, (0, 14.6, 48), "Steel", 2.2)
    letters(kit, "ONE ALDER COURT", 9.5, (0, 14.6, 26), "Steel", 1.2)
    finish(kit, "Stone with the name of a tower", boxes=[[[-140, -24, 0], [140, 24, 9]], [[-130, -15, 0], [130, 15, 104]]])


if __name__ == "__main__":
    for name in sys.argv[1:] or MAKERS:
        MAKERS[name]()
