"""Builds what stands on a pavement: lamps, hydrants, signals, signs, boxes, meters, bins, benches. Runs in Blender's Python.

    python Tools/assets/street/furniture_pictures.py                    first: paint, lettering, screens
    python Tools/assets/street/build_furniture.py LampCobra Hydrant     (no names: everything)

Origin on the pavement's top at the foot, y towards the road, x along the kerb. Nothing stands inside the flags, which are 1.2 cm
high: base plates rise above them. Slots with a meaning for the game: `Lamp`, `Red`, `Amber`, `Green`, `Walk`, `Screen`.
Models of others: PEAK_MODELS holds Poly Haven's as <name>/<name>_2k.gltf, PEAK_SKETCHFAB those of Sketchfab as <uid>/<uid>.glb.
"""
import hashlib
import math
import os
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import street_lib as street  # first: it brings Blender
from street_lib import Kit, bmesh, bpy, lib, mathutils

import furniture_pictures as drawn

import numpy
from PIL import Image

V = mathutils.Vector
PACKAGE = "furniture"
PICTURES = street.BUILT / "Street" / "FurniturePictures"
MODELS = pathlib.Path(os.environ.get("PEAK_MODELS", "/work/ph/dl"))
SKETCHFAB = pathlib.Path(os.environ.get("PEAK_SKETCHFAB", "/work/dl"))
LAMP_GLOW, RED_GLOW, AMBER_GLOW, GREEN_GLOW = (9.0, 7.0, 4.4), (9.0, 0.5, 0.25), (9.0, 4.2, 0.4), (0.4, 7.0, 3.4)
MAKERS = {}


def maker(f):
    MAKERS[f.__name__] = f
    return f


# ---------------------------------------------------------------- materials

def picture(name):
    path = PICTURES / f"{name}.jpg"
    data = path.read_bytes()
    return {"path": path.relative_to(street.BUILT).as_posix(), "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)}


def metal(kit, slot, colour, rough=1.0, tile=100, strength=0.7, metallic=1.0):
    """Painted sheet metal of any colour with scratches and rust."""
    tint = [round(min(c / 0.57, 1.0), 4) for c in lib.rgb(colour)]
    kit.use(slot, "green_metal_rust", tile, tint=tint, roughness=rough, normal_strength=strength, metallic=metallic)
    kit.slots[slot]["set"] = {**kit.slots[slot]["set"], "color": picture("Metal_color")}


def poles(kit, tint=(1, 1, 1), rough=1.0):
    kit.own("Foot", {"color": PICTURES / "PoleFoot_color.jpg", "orm": PICTURES / "PoleFoot_orm.jpg"}, tint=list(tint), roughness=rough, metallic=0.0)
    kit.own("Pole", {"color": PICTURES / "Pole_color.jpg", "orm": PICTURES / "Pole_orm.jpg"}, tint=list(tint), roughness=rough, metallic=0.0)


def signs(kit):
    kit.own("Signs", {"color": PICTURES / "Signs_color.jpg", "orm": PICTURES / "Signs_orm.jpg"}, roughness=1.0, metallic=0.0)


def screen(kit, slot="Screen", glow=2.2, lit=True):
    """Pictures that shine by themselves."""
    kit.own(slot, {"color": PICTURES / "Screens_color.jpg", "emissive": PICTURES / "Screens_color.jpg"}, roughness=0.12, metallic=0.0, glow=[glow if lit else 0.0] * 3)


# ---------------------------------------------------------------- shapes

def tube(kit, path, radius, slot, sides=8, soft=7, around=1, tall=250, start=None, ends=True, flute=0.0, aim=(1, 0, 0)):
    """A pipe along `path` with a radius for each point. With `soft` every corner of the outline is a chamfer that many degrees to
    each side, 0 for round pipes. Coordinates: once around is one width of the picture, `tall` cm are its height."""
    path = [V(p) for p in path]
    radius = [radius] * len(path) if isinstance(radius, (int, float)) else radius
    angles = []
    for k in range(sides):
        a = 360 / sides * (k + 0.5)
        angles += [a - soft, a + soft] if soft else [a]
    bm = bmesh.new()
    layer, rows, side, far = bm.loops.layers.uv.new("UVMap"), [], V(aim), [path[0].z if start is None else start]
    for i, p in enumerate(path):
        a = (p - path[i - 1]).normalized() if i else (path[1] - p).normalized()
        b = (path[i + 1] - p).normalized() if i < len(path) - 1 else a
        way = (a + b).normalized()
        side = (side - way * side.dot(way)).normalized()
        up = way.cross(side)
        if i:
            far.append(far[-1] + (p - path[i - 1]).length)
        rows.append([bm.verts.new(p + (side * math.cos(math.radians(t)) + up * math.sin(math.radians(t))) * radius[i] * (1 - flute * (k % 2))) for k, t in enumerate(angles)])
    n = len(angles)
    for i in range(len(rows) - 1):
        for k in range(n):
            f = bm.faces.new((rows[i][k], rows[i][(k + 1) % n], rows[i + 1][(k + 1) % n], rows[i + 1][k]))
            u0, u1 = angles[k] / 360 * around, (angles[(k + 1) % n] + (360 if k == n - 1 else 0)) / 360 * around
            for l, uv in zip(f.loops, ((u0, far[i]), (u1, far[i]), (u1, far[i + 1]), (u0, far[i + 1]))):
                l[layer].uv = (uv[0], uv[1] / tall)
    if ends:
        for i, row in ((0, rows[0]), (-1, rows[-1])):
            f = bm.faces.new(row)
            for l, t in zip(f.loops, angles):
                l[layer].uv = (0.5 + 0.1 * math.cos(math.radians(t)), far[i] / tall + 0.02 * math.sin(math.radians(t)))
    return kit.add(bm, slot, uv="keep")


def loft(kit, rings, slot, ends=True, **more):
    """A skin over closed rings of equally many points."""
    bm = bmesh.new()
    rows = [[bm.verts.new(p) for p in ring] for ring in rings]
    n = len(rows[0])
    for a, b in zip(rows, rows[1:]):
        for k in range(n):
            bm.faces.new((a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]))
    if ends:
        bm.faces.new(rows[0])
        bm.faces.new(rows[-1])
    return kit.add(bm, slot, **more)


def deform(kit, change, nodes=None):
    """Moves every point of what was built so far: `change` gets and returns a point in our centimetres."""
    for parts in kit.parts.values():
        for o in parts:
            for v in o.data.vertices:
                p = change(V((v.co.x * 100, -v.co.y * 100, v.co.z * 100)))
                v.co = (p[0] / 100, -p[1] / 100, p[2] / 100)
            o.data.update()


def bolts(kit, points, slot, size=1.6, high=1.2, axis=(0, 0, 1), sides=6):
    for p in points:
        a = V(p)
        kit.rod(a, a + V(axis) * high, size, slot, sides=sides, bevel=min(size, high) * 0.2)


def ring(kit, z, radius, slot, wide=2.0, thick=0.5, sides=16):
    """A steel band around a pole with its screw."""
    kit.lathe((0, 0, z), [(radius, -wide / 2), (radius + thick, -wide / 2), (radius + thick, wide / 2), (radius, wide / 2)], slot, sides=sides)
    kit.box((radius - 0.5, -0.9, z - wide * 0.4), (radius + 2.6, 0.9, z + wide * 0.4), slot, bevel=0.2)


def plate(kit, cell, at, size, yaw=0, slot="Signs", back="Alu", thick=0.35, bends=(), corner=2.0, shape="rect", tilt=0, node=""):
    """A sign of real sheet metal: `at` is the middle, it looks to y, turned by `yaw` (x towards y). `bends`: (corner x, corner z, reach,
    how far) with corners of -1 or 1, a corner that was hit and bent."""
    w, h = size
    u0, v0, u1, v1 = drawn.where(cell)
    turn = mathutils.Matrix.Translation(V(at)) @ mathutils.Matrix.Rotation(math.radians(yaw), 4, "Z") @ mathutils.Matrix.Rotation(math.radians(tilt), 4, "Y")

    def out(x, z):
        push = 0.0
        for cx, cz, reach, far in bends:
            d = 1 - math.hypot(x - cx * w / 2, z - cz * h / 2) / reach
            push += far * max(d, 0) ** 1.6
        return push + math.sin(x / w * 5 + z / h * 3 + len(cell)) * 0.12

    bm = bmesh.new()
    layer = bm.loops.layers.uv.new("UVMap")
    if shape == "oct":
        r = [w / 2 / math.cos(math.pi / 8) * k for k in (1.0, 0.7, 0.35)]
        rows = [[(a * math.cos(math.pi / 8 + i * math.pi / 4), a * math.sin(math.pi / 8 + i * math.pi / 4)) for i in range(8)] for a in r]
        quads = [(rows[k][i], rows[k][(i + 1) % 8], rows[k + 1][(i + 1) % 8], rows[k + 1][i]) for k in (0, 1) for i in range(8)] + [tuple(rows[2])]
        rim = rows[0]
    else:
        nx, nz = (8, 5) if w > h * 1.3 else (5, 8)
        c = min(corner, w / 6, h / 6)
        xs = [-w / 2, *[-w / 2 + c + (w - 2 * c) * i / (nx - 2) for i in range(nx - 1)], w / 2]
        zs = [-h / 2, *[-h / 2 + c + (h - 2 * c) * i / (nz - 2) for i in range(nz - 1)], h / 2]

        def p(i, j):
            x, z = xs[i], zs[j]
            if i in (0, nx) and j in (0, nz):  # rounded corners
                x, z = x * (1 - 0.6 * c / w), z * (1 - 0.6 * c / h)
            return x, z

        quads = [(p(i, j), p(i + 1, j), p(i + 1, j + 1), p(i, j + 1)) for i in range(nx) for j in range(nz)]
        rim = [p(i, 0) for i in range(nx)] + [p(nx, j) for j in range(nz)] + [p(i, nz) for i in range(nx, 0, -1)] + [p(0, j) for j in range(nz, 0, -1)]
    front = {}
    for q in quads:
        f = bm.faces.new([front.setdefault(a, None) or front.__setitem__(a, bm.verts.new(turn @ V((a[0], out(*a), a[1])))) or front[a] for a in q])
        for l, a in zip(f.loops, q):
            l[layer].uv = (u0 + (a[0] / w + 0.5) * (u1 - u0), v0 + (a[1] / h + 0.5) * (v1 - v0))
    want = turn.to_3x3() @ V((0, 1, 0))
    street._facing(bm, want)
    street._add_open(kit, bm, slot, uv="keep", node=node)
    bm, behind = bmesh.new(), {}
    vert = lambda a, y: behind.setdefault((a, y), None) or behind.__setitem__((a, y), bm.verts.new(turn @ V((a[0], out(*a) + y, a[1])))) or behind[(a, y)]
    for q in quads:
        bm.faces.new([vert(a, -thick) for a in q])
    street._facing(bm, -want)
    middle = turn @ V((0, 0, 0))
    for a, b in zip(rim, rim[1:] + rim[:1]):
        f = bm.faces.new((vert(a, 0), vert(b, 0), vert(b, -thick), vert(a, -thick)))
        f.normal_update()
        if (f.calc_center_median() - middle).dot(f.normal) < 0:
            f.normal_flip()
    street._add_open(kit, bm, back, node=node)


def finish(kit, title, lens=None, solid=True, boxes=None, **more):
    """`lens` is where the light comes from, `boxes` what one runs into, where it is less than the whole."""
    extra = {"solid": solid, **more.pop("extra", {})}
    if lens:
        extra["lens"] = [round(c, 1) for c in lens]
    if boxes:
        extra["boxes"] = boxes
    return kit.finish(PACKAGE, title=title, extra=extra, **more)


# ---------------------------------------------------------------- 1. street lamps

def cobra_head(kit, at, lit=True):
    """The head of a street lamp: `at` is where the arm ends. Returns the middle of the lens."""
    x, y, z = at
    outline = [(0, 3.4, 3.4, 3.4), (7, 4.2, 4.0, 3.8), (12, 6.5, 5.0, 4.4), (20, 11.5, 7.0, 4.2), (32, 15.5, 8.4, 3.6), (48, 17.0, 8.6, 3.2), (62, 14.6, 6.6, 3.0), (69, 10.0, 4.4, 2.4), (72.5, 4.5, 1.6, 1.0)]
    rings = []
    for d, wide, high, low in outline:
        ring_ = []
        for k in range(20):
            a = math.tau * k / 20
            c, s = math.cos(a), math.sin(a)
            ring_.append((x + wide * math.copysign(abs(c) ** 0.75, c), y + d, z + (high if s > 0 else low) * math.copysign(abs(s) ** 0.85, s)))
        rings.append(ring_)
    loft(kit, rings, "Head", grain="y")
    rim = [(wide + 0.7, d) for d, wide, *_ in outline[3:]] + [(-wide - 0.7, d) for d, wide, *_ in reversed(outline[3:])]
    kit.profile([(x + a, y + b) for a, b in rim], z - 0.7, z + 0.7, "Head", bevel=0.25)  # where the lid closes
    middle = V((x, y + 46, z - 3.0))
    drop = []
    for i in range(6):  # the glass, a flat drop
        a = math.pi / 2 * i / 6
        drop.append([(middle.x + 12.6 * math.cos(a) * math.cos(t), middle.y + 19 * math.cos(a) * math.sin(t), middle.z - 6.5 * math.sin(a)) for t in (math.tau * k / 24 for k in range(24))])
    loft(kit, drop, "Lamp")
    loft(kit, [[(middle.x + (13.6 + k) * math.cos(t), middle.y + (20 + k) * math.sin(t), middle.z + h) for t in (math.tau * n / 24 for n in range(24))] for k, h in ((0.8, 1.0), (0.8, -1.4), (0, -1.8), (-1.2, -1.6), (-1.2, 0.5))], "Head", ends=False)
    kit.rod((x, y + 24, z + 6), (x, y + 24, z + 13), 3.9, "Dark", sides=14, bevel=1.0)  # the cell that sees the dusk
    kit.box((x - 4.6, y + 2, z - 4.6), (x + 4.6, y + 8, z + 4.8), "Head", bevel=0.8)
    bolts(kit, [(x - 2.6, y + 5, z - 5.6), (x + 2.6, y + 5, z - 5.6)], "Bolt", 0.9, 1.2)
    return middle


def lamp_pole(kit, high, foot=9.6, top=5.0, rows=()):
    """The octagonal steel pole of New York on its plate, painted and pasted over as far as hands reach."""
    kit.box((-17, -17, 0), (17, 17, 4), "Head", bevel=0.8, segments=2)
    bolts(kit, [(a, b, 4) for a in (-12.8, 12.8) for b in (-12.8, 12.8)], "Bolt", 2.6, 2.4)
    for a in (-12.8, 12.8):
        for b in (-12.8, 12.8):
            kit.rod((a, b, 4), (a, b, 9.5), 1.35, "Bolt", sides=8, bevel=0.3)
    tube(kit, [(0, 0, 3.5), (0, 0, 9), (0, 0, 15), (0, 0, 21), (0, 0, 23)], [14.6, 14.2, 12.8, foot + 1.6, foot + 0.4], "Foot", start=3.5)
    at = lambda z: foot + (top - foot) * z / high
    low = sorted({20, 70, 130, 190, 236, *[z for z in rows if z < 236]})
    tube(kit, [(0, 0, z) for z in low], [at(z) for z in low], "Foot", ends=False)
    more = sorted({236, high * 0.6, high, *[z for z in rows if z > 236]})
    tube(kit, [(0, 0, z) for z in more], [at(z) for z in more], "Pole", ends=False)
    kit.lathe((0, 0, high), [(at(high) + 0.9, -3), (at(high) + 1.1, 0), (at(high) * 0.8, 3), (0, 4.6)], "Head", sides=16)
    return at


def hand_hole(kit, radius, z=46, open_=False):
    """The little door over the wiring, on the side of the houses."""
    y = -radius * math.cos(math.pi / 8)
    if open_:
        kit.box((-4.2, y - 0.25, z - 8), (4.2, y + 1.0, z + 8), "Dark", bevel=0.3)
        kit.box((-4.9, y - 0.5, z - 9.2), (4.9, y + 0.6, z - 8), "Head", bevel=0.2)
    else:
        kit.box((-4.6, y - 1.0, z - 8.6), (4.6, y + 0.8, z + 8.6), "Head", bevel=0.7, segments=2)
        bolts(kit, [(0, y - 1.0, z - 6.4), (0, y - 1.0, z + 6.4)], "Bolt", 0.9, 0.6, (0, -1, 0))


def cobra(name, high, reach, kinds="", lit=True, bend=None):
    kit = Kit(name, seed=5)
    poles(kit)
    metal(kit, "Head", "#8e9291", tile=140)
    kit.plain("Bolt", "#4a4541", 0.6, 0.7)
    kit.plain("Dark", "#101112", 0.5)
    kit.plain("Lamp", "#ffe9c8" if lit else "#4d4f4c", 0.15 if lit else 0.08, glow=LAMP_GLOW if lit else None)
    rows = [bend + d for d in (-26, -18, -12, -7, -3, 0, 3, 7, 12, 18, 26)] if bend else ()
    at = lamp_pole(kit, high, rows=rows)
    hand_hole(kit, at(46), open_=not lit)
    z = high - 46  # the arm: a clamp, a curved pipe, a tie rod under it
    path = [(0, 0, z), (0, reach * 0.10, z + 13), (0, reach * 0.26, z + 24), (0, reach * 0.48, z + 32), (0, reach * 0.74, z + 36.5), (0, reach, z + 38)]
    tube(kit, path, [4.2, 4.0, 3.7, 3.4, 3.2, 3.0], "Pole", sides=12, soft=0, tall=250)
    tube(kit, [(0, 0, z - 34), (0, reach * 0.17, z - 6), (0, reach * 0.44, z + 27)], [1.7, 1.6, 1.5], "Pole", sides=8, soft=0)
    for h in (z - 38, z - 30, z - 5, z + 5):
        ring(kit, h, at(h) + 0.1, "Head", 3.0, 0.9)
    lens = cobra_head(kit, (0, reach - 1, z + 38), lit)
    for h in (212, 244):  # bands that once held a sign
        ring(kit, h, at(h) + 0.1, "Bolt", 1.6, 0.35)
    return kit, lens, at


@maker
def LampCobra():
    kit, lens, _ = cobra("LampCobra", 560, 76)
    finish(kit, "Street lamp with a cobra head", lens, boxes=[[[-17, -17, 0], [17, 17, 5]], [[-10, -10, 0], [10, 10, 560]]])


@maker
def LampCobraTall():
    kit, lens, _ = cobra("LampCobraTall", 860, 170)
    finish(kit, "Street lamp with a cobra head, full size", lens, boxes=[[[-17, -17, 0], [17, 17, 5]], [[-10, -10, 0], [10, 10, 860]]])


@maker
def LampBent():
    at_z = 216
    kit, lens, at = cobra("LampBent", 560, 76, lit=False, bend=at_z)
    full = math.radians(58)

    def fall(p):
        """Above the kink everything leans over towards the road, at the kink the pipe is squashed."""
        t = min(max((p.z - (at_z - 14)) / 28, 0), 1)
        k = t * t * (3 - 2 * t)
        near = max(0.0, 1 - abs(p.z - at_z) / 24) ** 1.5
        x, y = p.x * (1 + 0.38 * near), p.y * (1 - 0.5 * near)
        a = full * k
        middle = V((0, 0, at_z - 14))
        run = max(p.z - (at_z - 14), 0)
        inside = min(run, 28)
        c = V((0, math.sin(a / 2) * inside, math.cos(a / 2) * inside)) + V((0, math.sin(full), math.cos(full))) * max(run - 28, 0)
        side = V((0, math.cos(a), -math.sin(a)))
        q = middle + c + side * y + V((x + 0.10 * max(run - 28, 0), 0, 0)) if p.z > at_z - 14 else V((x, y, p.z))
        return q

    deform(kit, fall)
    lens = fall(V(lens))
    y = -at(46)
    for i, (dx, far) in enumerate(((-2, 16), (0.5, 24), (2.4, 12))):  # wires hang out of the open door
        kit.pipe([(dx, y + 2, 47), (dx * 1.3, y - 4, 49 - i), (dx * 2, y - far * 0.5, 40), (dx * 3, y - far * 0.72, 24), (dx * 4, y - far * 0.9, 9 + i * 2), (dx * 5 + 5, y - far, 3.4), (dx * 5 + 16, y - far - 6, 2.6)], 0.62, "Dark", sides=6)
    kit.box((-34, -31, 1.2), (-24.6, -13.5, 2.2), "Head", bevel=0.4, turn=("z", 24, (-30, -22, 0)))  # its cover
    finish(kit, "Street lamp that was hit", lens, boxes=[[[-17, -17, 0], [17, 17, 5]], [[-10, -10, 0], [10, 10, 216]], [[-8, 0, 205], [30, 160, 330]]], extra={"lit": False})


@maker
def LampCrook():
    kit = Kit("LampCrook", seed=7)
    metal(kit, "Iron", "#161b18", 0.8, tile=120, strength=0.9)
    kit.plain("Lamp", "#ffe3b8", 0.15, glow=LAMP_GLOW)
    kit.plain("Bolt", "#4a4541", 0.6, 0.7)
    kit.lathe((0, 0, 0), [(0, 0), (25, 0), (25, 5), (23.6, 6.4), (22.5, 7), (22.5, 21), (23.5, 22), (23.5, 24), (21, 27), (18.5, 34), (16.6, 44), (15.6, 56), (15.4, 66), (17, 68), (17.4, 70), (17, 72), (14, 75),
                          (12.6, 82), (11.8, 96), (11.2, 112), (13, 114), (13.4, 116.5), (13, 119), (10.4, 122), (9.6, 127), (9.6, 130)], "Iron", sides=32)
    for k in range(8):  # leaves of cast iron around the foot
        a = math.tau * k / 8
        c, s = math.cos(a), math.sin(a)
        kit.pipe([(c * 23, s * 23, 24), (c * 20.6, s * 20.6, 32), (c * 18.0, s * 18.0, 44), (c * 16.6, s * 16.6, 58), (c * 17.6, s * 17.6, 66)], [2.6, 2.9, 2.3, 1.7, 1.0], "Iron", sides=8)
        kit.box((c * 23.0 - 2.4, s * 23.0 - 2.4, 9), (c * 23.0 + 2.4, s * 23.0 + 2.4, 19), "Iron", bevel=1.2)
    tube(kit, [(0, 0, 128), (0, 0, 250), (0, 0, 372)], [9.0, 7.6, 6.2], "Iron", sides=16, soft=5.6, flute=0, tall=120)
    for k in range(16):  # ribs between the flutes
        a = math.tau * k / 16
        c, s = math.cos(a), math.sin(a)
        kit.pipe([(c * 9.0, s * 9.0, 131), (c * 7.6, s * 7.6, 250), (c * 6.3, s * 6.3, 368)], [0.85, 0.75, 0.6], "Iron", sides=6)
    kit.lathe((0, 0, 372), [(6.2, -3), (8.4, -2), (8.8, 0), (8.2, 2), (6.4, 4), (7.4, 9), (7.8, 11), (6, 14), (5, 18), (4.6, 24)], "Iron", sides=24)
    bow = [(0, 0, 394), (0, 0, 440), (0, 0, 486)] + [(0, 60 - 60 * math.cos(a), 500 + 58 * math.sin(a)) for a in (math.pi * k / 14 for k in range(0, 15))] + [(0, 120, 492)]
    kit.pipe(bow, [4.6, 4.1, 3.7] + [3.6 - 0.07 * k for k in range(15)] + [2.5], "Iron", sides=14)
    curl = []
    for k in range(26):  # the scroll in the crook
        a, r = math.radians(200 - k * 21), 25 * (1 - k / 25) ** 0.8 + 3.0
        curl.append((0, 34 + r * math.cos(a), 494 + r * math.sin(a)))
    kit.pipe([(0, 1, 446), (0, 4, 468)] + curl, [1.8, 1.7] + [1.6 - 0.02 * k for k in range(26)], "Iron", sides=8)
    kit.pipe([(0, 58, 557), (0, 62, 570), (0, 74, 574), (0, 78, 564), (0, 70, 562)], [1.6, 1.5, 1.3, 1.1, 0.9], "Iron", sides=8)
    kit.lathe((0, 0, 372 + 36), [(4.4, -2), (6.2, -1), (6.4, 0), (6.2, 1), (4.4, 2)], "Iron", sides=20)
    kit.lathe((0, 120, 0), [(2.6, 494), (3.6, 492), (3.8, 488), (3, 485), (5, 482), (9.5, 478), (14.5, 470), (17.4, 461), (18.4, 455), (18.4, 452.6), (17, 452), (15.6, 453)], "Iron", sides=32)
    kit.lathe((0, 120, 0), [(15.4, 454), (15.8, 449), (15.2, 441), (13.2, 432), (10, 424), (6, 418.6), (2.4, 416.6), (0, 416.2)], "Lamp", sides=32)
    kit.lathe((0, 120, 0), [(1.8, 417.6), (2, 416), (1.2, 414), (0, 413)], "Iron", sides=12)
    finish(kit, "Bishop's crook street lamp", (0, 120, 434), boxes=[[[-25, -25, 0], [25, 25, 60]], [[-12, -12, 0], [12, 12, 560]]])


# ---------------------------------------------------------------- helpers for the rest

def tone(o, cell="hand", at=(0.5, 0.5)):
    """Gives a part one flat colour out of the sheet of signs ("hand" is black), so that it needs no slot of its own."""
    u0, v0, u1, v1 = drawn.where(cell)
    for l in o.data.uv_layers[0].data:
        l.uv = (u0 + (u1 - u0) * at[0], v0 + (v1 - v0) * at[1])
    return o


def loaded(kit, path, names=None):
    """Objects of a model file, only those whose name holds one of `names`."""
    found = lib.load(path)
    keep = [o for o in found if not names or any(n in o.name for n in names)]
    for o in found:
        if o not in keep:
            bpy.data.objects.remove(o)
    return keep


def moved(objects, at=(0, 0, 0), yaw=0.0, tilt=0.0, roll=0.0, scale=1.0, about=(0, 0, 0)):
    """Turns finished objects around `about` (yaw: x towards y; tilt: around x; roll: around y), then moves them by `at`."""
    c = lib.place(about)
    m = (mathutils.Matrix.Translation(lib.place(at) + c) @ mathutils.Matrix.Rotation(-math.radians(yaw), 4, "Z") @ mathutils.Matrix.Rotation(math.radians(tilt), 4, "X")
         @ mathutils.Matrix.Rotation(math.radians(roll), 4, "Y") @ mathutils.Matrix.Scale(scale, 4) @ mathutils.Matrix.Translation(-c))
    for o in objects:
        o.data.transform(m)
        o.data.update()
    return objects


def copies(objects):
    made = []
    for o in objects:
        c = o.copy()
        c.data = o.data.copy()
        bpy.context.scene.collection.objects.link(c)
        made.append(c)
    return made


def kept(folder, name, image, size=1024, quality=88):
    """Saves one of our own pictures beside the models."""
    path = street.BUILT / "Street" / folder / f"{name}.jpg"
    path.parent.mkdir(parents=True, exist_ok=True)
    image = image.convert("RGB")
    if max(image.size) > size:
        image = image.resize((size, round(image.height * size / image.width)), Image.LANCZOS)
    image.save(path, quality=quality, subsampling=0 if "normal" in name else 2)
    return path


HAVEN = "Poly Haven"


def of_haven(name, title, changes):
    return {"title": title, "author": HAVEN, "licence": "CC0-1.0", "source": f"https://polyhaven.com/a/{name}", "changes": changes}


# ---------------------------------------------------------------- 2. hydrants

def hydrant_pictures():
    """New York's hydrants are black with a silver bonnet and silver caps. The wear is that of Poly Haven's red one."""
    folder = MODELS / "fire_hydrant" / "textures"
    a = numpy.asarray(Image.open(folder / "fire_hydrant_aged_diff_2k.jpg").convert("RGB").resize((1024, 1024), Image.LANCZOS)).astype(numpy.float32) / 255
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    light = a @ numpy.array([0.35, 0.5, 0.15], numpy.float32)
    red = numpy.clip((r - (g + b) / 2) * 3.0, 0, 1)
    tan = numpy.clip((g - b) * 6 - 0.35, 0, 1) * (1 - numpy.clip((r - g) * 4 - 0.6, 0, 1))
    bare = numpy.clip(1 - red * 1.4, 0, 1) * numpy.clip(light * 2.4 - 0.7, 0, 1)
    fine = (light / max(float(numpy.median(light)), 1e-3))[..., None]
    rust = numpy.array([0.30, 0.15, 0.075], numpy.float32) * (0.55 + 0.5 * fine)

    def painted(paint, worn, deep=0.55):
        c = numpy.array(paint, numpy.float32) * (1 - deep + deep * numpy.minimum(fine, 1.25))
        c = c * (1 - bare[..., None] * 0.55) + numpy.array(worn, numpy.float32) * bare[..., None] * 0.55
        c = c * (1 - tan[..., None] * 0.6) + rust * tan[..., None] * 0.6
        return Image.fromarray((numpy.clip(c, 0, 1) * 255 + 0.5).astype(numpy.uint8))

    made = {"black": kept("Hydrant", "Black_color", painted((0.13, 0.13, 0.135), (0.42, 0.41, 0.39))), "silver": kept("Hydrant", "Silver_color", painted((0.53, 0.54, 0.55), (0.27, 0.25, 0.23), 0.8))}
    made["normal"] = kept("Hydrant", "Hydrant_normal", Image.open(folder / "fire_hydrant_aged_nor_gl_2k.jpg"))
    made["orm"] = kept("Hydrant", "Hydrant_orm", Image.open(folder / "fire_hydrant_aged_arm_2k.jpg"))
    return made


def hydrant_body(kit):
    """Poly Haven's hydrant on fewer triangles, bonnet and caps in a slot of their own, on its middle, 80 cm high."""
    pictures = hydrant_pictures()
    for slot, key in (("Barrel", "black"), ("Silver", "silver")):
        kit.own(slot, {"color": pictures[key], "normal": pictures["normal"], "orm": pictures["orm"]}, roughness=0.85, metallic=0.25)
    parts = loaded(kit, MODELS / "fire_hydrant" / "fire_hydrant_2k.gltf", ["aged"])
    for o in parts:
        target = 9000 if o.name == "fire_hydrant_aged" else 3200 if "chain" in o.name else 900
        lib.slim(o, target)
        lib.one_material(o, "Barrel" if o.name == "fire_hydrant_aged" or "chain" in o.name else "Silver")
        o.data.materials.append(bpy.data.materials.get("Silver") or bpy.data.materials.new("Silver"))
        if o.name == "fire_hydrant_aged":
            for p in o.data.polygons:
                if p.center.z > 0.605:
                    p.material_index = 1
    moved(parts, (-29.9, 0, 0))
    for o in parts:  # the same slot must be the same material everywhere
        for s in o.material_slots:
            s.material = bpy.data.materials.get(s.material.name.split(".")[0]) or s.material
    return parts


def guard(kit, x, y, high=92, slot="Guard", lean=None):
    """A steel post filled with concrete that keeps cars off a hydrant."""
    before = len(kit.parts.get("", []))
    tube(kit, [(x, y, 0), (x, y, 3), (x, y, high * 0.5), (x, y, high - 4), (x, y, high - 1), (x, y, high + 1.6)], [5.9, 5.75, 5.7, 5.7, 5.2, 2.6], slot, sides=20, soft=0, tall=100, around=0.36, start=x * 1.7)
    kit.lathe((x, y, 0), [(5.7, 3.2), (7.4, 2.8), (9.2, 1.7), (9.6, 0)], "Concrete", sides=18)
    if lean:
        for o in kit.parts[""][before:]:
            moved([o], tilt=lean[0], roll=lean[1], about=(x, y, 0))


HYDRANT_CREDIT = dict(sources=[{**of_haven("fire_hydrant", "Fire Hydrant", "Slimmed, painted black and silver, chain thinned"), "taken_from": "https://polyhaven.com/a/fire_hydrant"}])


def concrete(kit, slot="Concrete"):
    kit.use(slot, "concrete_floor_02", 160, tint=(0.72, 0.7, 0.67))


@maker
def Hydrant():
    kit = Kit("Hydrant", seed=3)
    metal(kit, "Guard", "#5d6163", tile=100, strength=0.9)
    concrete(kit)
    kit.take(hydrant_body(kit))
    kit.lathe((0, 0, 0), [(24, 0), (24, 1.6), (22.5, 2.6), (0, 2.6)], "Concrete", sides=24)
    guard(kit, -52, 6)
    guard(kit, 54, 4, 89)
    finish(kit, "Hydrant with two guard posts", boxes=[[[-16, -14, 0], [16, 19, 80]], [[-58, 0, 0], [-46, 12, 94]], [[48, -2, 0], [60, 10, 91]]], **HYDRANT_CREDIT)


@maker
def HydrantAlone():
    kit = Kit("HydrantAlone", seed=3)
    concrete(kit)
    kit.take(hydrant_body(kit))
    kit.lathe((0, 0, 0), [(24, 0), (24, 1.6), (22.5, 2.6), (0, 2.6)], "Concrete", sides=24)
    finish(kit, "Hydrant", **HYDRANT_CREDIT)


@maker
def HydrantTorn():
    kit = Kit("HydrantTorn", seed=4)
    metal(kit, "Guard", "#5d6163", tile=100, strength=0.9)
    concrete(kit)
    body = hydrant_body(kit)
    moved(body, tilt=-86, about=(0, 0, 0))
    moved(body, (0, 0, 0), yaw=38)
    lo, hi = lib.bounds(body)
    moved(body, (34 - (lo[0] + hi[0]) / 2, 62 - (lo[1] + hi[1]) / 2 - 10, 1.4 - lo[2]))
    kit.take(body)
    kit.lathe((0, 0, 0), [(15.5, 0), (15.8, 6), (14.2, 7.2), (13.6, 7.4), (10.4, 7.4), (9.6, 7.0), (9.4, -14)], "Guard", sides=28)  # the open stub
    kit.lathe((0, 0, 0), [(9.4, -13.9), (0, -13.9)], "Concrete", sides=28)
    kit.lathe((0, 0, 0), [(26, 0), (25.4, 1.8), (22.5, 3.0), (15.5, 3.2)], "Concrete", sides=24)
    for k in range(6):  # torn bolts
        a = math.tau * k / 6 + 0.2
        c, s_ = math.cos(a) * 12.2, math.sin(a) * 12.2
        kit.rod((c, s_, 7), (c + kit.random.uniform(-1, 1), s_ + kit.random.uniform(-1, 1), 9.5 + k % 3), 0.95, "Guard", sides=6)
    guard(kit, -52, 6, lean=(14, 9))
    finish(kit, "Hydrant that was torn off", boxes=[[[-16, -16, 0], [16, 16, 9]], [[0, 20, 0], [70, 85, 30]], [[-62, -6, 0], [-40, 30, 94]]], extra={"water_from": [0, 0, 7]}, **HYDRANT_CREDIT)


# ---------------------------------------------------------------- 3. signals

SIGNAL_FILE = "bad8aa4988474919be8f48920dde7e3d"
SIGNAL_SOURCE = {"title": "NYC 80's Traffic Light", "author": "evgenymur", "licence": "CC-BY-4.0", "source": f"https://sketchfab.com/3d-models/{SIGNAL_FILE}",
                 "changes": "Head reused on masts, poles and cables of our own, lenses in slots of their own, pictures halved", "taken_from": f"https://sketchfab.com/3d-models/{SIGNAL_FILE}"}


def signal_look(kit, lit=("Red",)):
    """Loads the head and declares its slots. Returns the objects of one head, looking to y, on its middle."""
    objects = loaded(kit, SKETCHFAB / SIGNAL_FILE / f"{SIGNAL_FILE}.glb")
    look = lib.source_textures(objects[0].material_slots[0].material)
    files = {"color": kept("SignalHead", "SignalHead_color", lib.pixels(look["color"])), "normal": kept("SignalHead", "SignalHead_normal", lib.pixels(look["normal"])), "orm": kept("SignalHead", "SignalHead_orm", lib.pixels(look["orm"]))}
    kit.own("Head", files, roughness=1.0, metallic=1.0)
    for slot, glow in (("Red", RED_GLOW), ("Amber", AMBER_GLOW), ("Green", GREEN_GLOW)):
        if slot in lit:
            kit.own(slot, {**files, "emissive": files["color"]}, roughness=1.0, metallic=0.0, glow=[round(g * 1.3, 2) for g in glow])
        else:
            kit.own(slot, files, roughness=1.0, metallic=0.0)
    for o in objects:
        slot = {"light_red": "Red", "light_yellow": "Amber", "light_green": "Green"}.get(next((k for k in ("light_red", "light_yellow", "light_green") if k in o.name), ""), "Head")
        o.data.materials.clear()
        o.data.materials.append(bpy.data.materials.get(slot) or bpy.data.materials.new(slot))
    return objects


def signal_at(kit, head, at, yaw, arms=0.0, slot="Pole"):
    """One head at `at` (the middle of its back), looking to y turned by `yaw`, with brackets that reach `arms` back to the pipe."""
    kit.take(moved(copies(head), at, yaw))
    before = len(kit.parts[""])
    for z in (-49, 49):
        kit.rod((0, 6, z * 0.9), (0, 6, z), 2.4, slot, sides=10)
        kit.lathe((0, 6, 0), [(3.8, z - 1.4), (4.0, z), (3.8, z + 1.4)], slot, sides=12)
        if arms:
            kit.rod((0, 6, z), (0, -arms, z), 1.9, slot, sides=10)
    moved(kit.parts[""][before:], at, yaw)


def walk_head(kit, at, yaw, slot="Pole"):
    """The box for those on foot: the hand and the seconds behind a black grating."""
    before = len(kit.parts.get("", []))
    kit.box((-20, 0, -21), (20, 15, 21), slot, bevel=1.6, segments=2)
    for x0, z0, x1, z1 in ((-20.5, -21.5, 20.5, -19.5), (-20.5, 19.5, 20.5, 21.5), (-20.5, -19.5, -18.5, 19.5), (18.5, -19.5, 20.5, 19.5)):
        kit.box((x0, 14.2, z0), (x1, 18.5, z1), slot, bevel=0.5)
    plate(kit, "walkman", (0, 15.6, 0), (37, 39), slot="Walk", back=slot, corner=0.4)
    for k in range(-4, 5):
        tone(kit.box((k * 4.1 - 0.12, 15.8, -19.5), (k * 4.1 + 0.12, 18.3, 19.5), "Signs", bevel=0))
        tone(kit.box((-18.5, 15.8, k * 4.3 - 0.12), (18.5, 18.3, k * 4.3 + 0.12), "Signs", bevel=0))
    for z in (-14, 14):
        kit.rod((0, 1, z), (0, -9, z), 1.8, slot, sides=10)
    moved(kit.parts[""][before:], at, yaw)


def big_pole(kit, high, foot, top, plate_=22):
    kit.box((-plate_, -plate_, 0), (plate_, plate_, 4.5), "Pole", bevel=0.8, segments=2)
    for a in (-0.76, 0.76):
        for b in (-0.76, 0.76):
            kit.rod((a * plate_, b * plate_, 4.5), (a * plate_, b * plate_, 7.6), 3.2, "Pole", sides=6)
            kit.rod((a * plate_, b * plate_, 7), (a * plate_, b * plate_, 12), 1.7, "Pole", sides=8)
    tube(kit, [(0, 0, 4), (0, 0, 12), (0, 0, 22), (0, 0, 27)], [foot * 1.5, foot * 1.42, foot * 1.16, foot * 1.03], "Foot", start=4)
    at = lambda z: foot + (top - foot) * z / high
    tube(kit, [(0, 0, 24), (0, 0, 130), (0, 0, 236)], [at(24), at(130), at(236)], "Foot", ends=False)
    tube(kit, [(0, 0, 236), (0, 0, high * 0.7), (0, 0, high)], [at(236), at(high * 0.7), at(high)], "Pole", ends=False)
    kit.lathe((0, 0, high), [(top + 0.9, -3), (top + 1.2, 0), (top * 0.8, 3.4), (0, 5.2)], "Pole", sides=16)
    return at


@maker
def SignalMast():
    kit = Kit("SignalMast", seed=11)
    poles(kit)
    signs(kit)
    screen(kit, "Walk", glow=3.0)
    head = signal_look(kit)
    at = big_pole(kit, 690, 12.5, 8.0)
    out = 455
    tube(kit, [(0, 0, 548), (0, out * 0.35, 556), (0, out * 0.7, 561), (0, out + 22, 563)], [6.2, 5.4, 4.5, 3.8], "Pole", aim=(1, 0, 0))
    for z in (540, 556, 672):
        ring(kit, z, at(z) + 0.2, "Pole", 4.5, 1.0)
    for y in (out * 0.42, out * 0.80):  # rods that hold the arm
        kit.rod((0, at(672), 672), (0, y, 561), 0.95, "Pole", sides=8)
        kit.box((-1.6, y - 4, 560), (1.6, y + 4, 568), "Pole", bevel=0.5)
    signal_at(kit, head, (6, out, 512), -90, arms=6)
    kit.rod((0, out, 461), (0, out, 572), 2.6, "Pole", sides=12)
    kit.lathe((0, out, 0), [(4.4, 556), (5.4, 557), (5.4, 569), (4.4, 570)], "Pole", sides=14)
    signal_at(kit, head, (at(330) + 8, 0, 335), -90, arms=10)
    walk_head(kit, (0, at(250) + 7, 244), 0)
    plate(kit, "name_harlan", (4.8, 236, 541), (116, 30), yaw=-90, back="Pole")
    for y in (200, 272):
        kit.box((-1, y - 1.5, 553), (5.6, y + 1.5, 566), "Pole", bevel=0.4)
    plate(kit, "oneway_l", (at(420) + 1.4, 0, 428), (91, 30), yaw=-90, back="Pole", bends=((1, 1, 14, 3.5),))
    for z in (421, 435):
        ring(kit, z, at(z) + 0.1, "Pole", 1.8, 0.5)
    tone(kit.pipe([(1, at(540), 536), (2, 60, 540), (1, 160, 547), (2, 300, 549), (1, 420, 552), (1, out - 4, 562)], 0.9, "Signs", sides=6))
    tone(kit.pipe([(at(400), 2, 398), (at(400) + 5, 5, 394), (at(400) + 9, 4, 388), (at(400) + 13, 1, 384)], 1.0, "Signs", sides=6))
    hand = at(60) * math.cos(math.pi / 8)
    kit.box((-6, -hand - 1.0, 44), (6, -hand + 1, 70), "Pole", bevel=0.8, segments=2)
    finish(kit, "Traffic signals on a mast arm", boxes=[[[-22, -22, 0], [22, 22, 8]], [[-13, -13, 0], [13, 13, 690]]], extra={"looks_to": "x", "lit": True}, sources=[SIGNAL_SOURCE])


@maker
def SignalPole():
    kit = Kit("SignalPole", seed=12)
    poles(kit)
    signs(kit)
    screen(kit, "Walk", glow=3.0)
    head = signal_look(kit, ("Green",))
    kit.lathe((0, 0, 0), [(0, 0), (19, 0), (19, 3), (17.5, 5), (13, 20), (10.5, 34), (10, 38), (8.4, 40), (6.4, 42)], "Pole", sides=16)
    tube(kit, [(0, 0, 38), (0, 0, 130), (0, 0, 236)], 5.9, "Foot", sides=20, soft=0, ends=False)
    tube(kit, [(0, 0, 236), (0, 0, 352)], 5.9, "Pole", sides=20, soft=0, ends=False)
    kit.lathe((0, 0, 352), [(6.8, -4), (7, 0), (5, 3), (0, 5)], "Pole", sides=20)
    signal_at(kit, head, (14, 0, 300), -90, arms=12)
    walk_head(kit, (0, 13, 222), 0)
    for z in (210, 236, 252, 346):
        ring(kit, z, 5.9, "Pole", 2.4, 0.6)
    kit.box((-6, -13, 98), (6, -5, 118), "Pole", bevel=1.2, segments=2)  # the button, on the side of the houses
    kit.lathe((0, -13, 104), [(3.6, 0), (3.6, 1.2), (2.4, 1.6), (0, 2.0)], "Pole", sides=16, axis="y")
    kit.rod((0, -13, 104), (0, -14.8, 104), 2.6, "Pole", sides=16, bevel=0.5)
    plate(kit, "push", (0, -6.6, 133), (13, 20), yaw=180, back="Pole")
    tone(kit.pipe([(5.5, 2, 262), (9, 3, 258), (12, 2, 252), (13, 0, 254)], 1.0, "Signs", sides=6))
    finish(kit, "Signal for cars and for those on foot", boxes=[[[-19, -19, 0], [19, 19, 38]], [[-7, -7, 0], [7, 7, 352]]], extra={"looks_to": "x", "lit": True}, sources=[SIGNAL_SOURCE])


@maker
def SignalHanging():
    """Torn off its arm, hanging by its cable. The origin is where the cable is held, everything lies below."""
    kit = Kit("SignalHanging", seed=13)
    poles(kit)
    signs(kit)
    head = signal_look(kit, ())
    signal_at(kit, head, (0, 0, 0), 0, arms=0)
    moved(kit.parts[""], (4, -6, -168), yaw=25, tilt=24, roll=152)
    lo, hi = lib.bounds(kit.parts[""])
    x, y = (lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2
    tone(kit.pipe([(0, 0, 0), (1, 2, -34), (-1, -2, -74), (x * 0.5, y * 0.5, -104), (x, y, float(hi[2]) - 9)], 1.15, "Signs", sides=8))
    tone(kit.pipe([(2, 0, 0), (7, 4, -26), (3, 7, -58), (9, 3, -92), (x + 4, y + 2, float(hi[2]) - 7)], 0.8, "Signs", sides=8))
    tone(kit.pipe([(-2, 0, 0), (-6, -3, -22), (-9, -2, -46), (-15, 1, -57), (-17, 3, -49)], 0.7, "Signs", sides=8))
    finish(kit, "Signal hanging by its cable", solid=False, extra={"hangs": True, "lit": False}, sources=[SIGNAL_SOURCE])


@maker
def SignalCabinet():
    kit = Kit("SignalCabinet", seed=14)
    metal(kit, "Sheet", "#8f9694", tile=150)
    concrete(kit)
    signs(kit)
    kit.box((-46, -29, 0), (46, 29, 9), "Concrete", bevel=1.4)
    kit.box((-40, -23, 9), (40, 23, 158), "Sheet", bevel=1.0, segments=2)
    kit.box((-43, -26, 156), (43, 28, 163), "Sheet", bevel=1.6, segments=2, taper=(0.96, 0.9)) if False else kit.box((-43, -26, 156), (43, 28, 163), "Sheet", bevel=1.6, segments=2)
    for side in (-1, 1):  # a door to the road and one to the houses, on hinges, with a handle
        y = 23 * side
        a, b = sorted((y, y + 2.2 * side))
        kit.box((-37, a, 13), (37, b, 152), "Sheet", bevel=0.8, segments=2)
        for z in (30, 82, 134):
            kit.rod((-38.6, y + 1.5 * side, z - 6), (-38.6, y + 1.5 * side, z + 6), 1.3, "Sheet", sides=10)
        a, b = sorted((y + 2 * side, y + 4.6 * side))
        kit.box((27, a, 74), (31, b, 92), "Sheet", bevel=1.0)
        for i in range(9):  # louvres
            z = 26 + i * 3.4
            a, b = sorted((y + 2.0 * side, y + 3.3 * side))
            kit.box((-24, a, z), (20, b, z + 1.7), "Sheet", bevel=0.5)
            tone(kit.box((-23.5, min(y + 2.1 * side, y + 2.4 * side), z - 0.9), (19.5, max(y + 2.1 * side, y + 2.4 * side), z), "Signs", bevel=0))
    plate(kit, "cab_a", (-14, 25.5, 128), (22, 14), back="Sheet", corner=0.8, thick=0.2)
    plate(kit, "cab_b", (18, 25.5, 126), (14, 20), back="Sheet", corner=0.3, thick=0.1, bends=((1, -1, 6, 1.4),))
    plate(kit, "sticker_a", (-4, -25.5, 118), (20, 14), yaw=180, back="Sheet", corner=0.3, thick=0.1)
    plate(kit, "sticker_b", (40.3, 4, 104), (14, 14), yaw=-90, back="Sheet", corner=0.3, thick=0.1)
    kit.pipe([(-34, -10, 163), (-34, -10, 172), (-30, -10, 176), (-20, -10, 176)], 2.2, "Sheet", sides=10)
    finish(kit, "Cabinet of the signals")


# ---------------------------------------------------------------- run

def main():
    wanted = sys.argv[1:] or list(MAKERS)
    for name in wanted:
        MAKERS[name]()


if __name__ == "__main__":
    main()
