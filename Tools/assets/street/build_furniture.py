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
    kit.own(slot, {"color": PICTURES / "Screens_color.jpg", "emissive": PICTURES / "Screens_color.jpg"}, roughness=0.12, metallic=0.0, glow=[glow] * 3) if lit else kit.own(slot, {"color": PICTURES / "Screens_color.jpg"}, roughness=0.10, metallic=0.0, tint=[0.035, 0.036, 0.04])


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


def finish(kit, title, lens=None, solid=True, boxes=None, package=PACKAGE, **more):
    """`lens` is where the light comes from, `boxes` what one runs into, where it is less than the whole."""
    extra = {"solid": solid, **more.pop("extra", {})}
    if lens:
        extra["lens"] = [round(c, 1) for c in lens]
    if boxes:
        extra["boxes"] = boxes
    return kit.finish(package, title=title, extra=extra, **more)


def glowing(kit, objects, slot="Lamp", out=0.15):
    """A copy of lenses that shines, a hair in front of them, as the part Lamps. Where a place leaves that part out the lamp is dark."""
    for o in objects:
        c = o.copy()
        c.data = o.data.copy()
        for v in c.data.vertices:
            v.co += v.normal * (out / 100)
        lib.one_material(c, slot)
        bpy.context.scene.collection.objects.link(c)
        kit.parts.setdefault("Lamps", []).append(c)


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
    lens = loft(kit, drop, "LampOff")
    if lit:
        glowing(kit, [lens])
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
    kit.plain("LampOff", "#6d6f6a" if lit else "#4d4f4c", 0.08)
    if lit:
        kit.plain("Lamp", "#ffe9c8", 0.15, glow=LAMP_GLOW)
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
    kit, lens, _ = cobra("LampCobra", 561, 70)  # the lens hangs where the lamps of StreetLayout.h have their light
    finish(kit, "Street lamp with a cobra head", lens, boxes=[[[-17, -17, 0], [17, 17, 5]], [[-10, -10, 0], [10, 10, 561]]])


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
    kit.plain("LampOff", "#a7a498", 0.2)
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
    glowing(kit, [kit.lathe((0, 120, 0), [(15.4, 454), (15.8, 449), (15.2, 441), (13.2, 432), (10, 424), (6, 418.6), (2.4, 416.6), (0, 416.2)], "LampOff", sides=32)])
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
            bm = bmesh.new()
            bm.from_mesh(o.data)
            bmesh.ops.bisect_plane(bm, geom=[*bm.verts, *bm.edges, *bm.faces], dist=1e-5, plane_co=(0, 0, 0.622), plane_no=(0, 0, 1))
            bm.to_mesh(o.data)
            bm.free()
            for p in o.data.polygons:
                if p.center.z > 0.622:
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
    kit.box((-43, -26, 156), (43, 28, 163), "Sheet", bevel=1.6, segments=2)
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


# ---------------------------------------------------------------- 4. signs

def sign_kit(name, seed):
    kit = Kit(name, seed)
    metal(kit, "Post", "#7f8583", tile=90, strength=0.8)
    metal(kit, "Alu", "#a9adaf", tile=130, strength=0.5)
    signs(kit)
    return kit


def channel(kit, high, x=0, y=0):
    """The green or grey steel post with a hole every inch that carries most signs of the city."""
    hat = [(-4.2, 0), (-2.6, 0), (-1.5, -3.0), (1.5, -3.0), (2.6, 0), (4.2, 0), (4.2, 0.4), (2.4, 0.4), (1.25, -2.6), (-1.25, -2.6), (-2.4, 0.4), (-4.2, 0.4)]
    kit.profile([(a + x, b + y) for a, b in hat], 0, high, "Post", bevel=0)
    for i in range(int(high / 5)):
        z = 4 + i * 5
        tone(kit.rod((x, y - 3.06, z), (x, y - 2.54, z), 0.55, "Signs", sides=6, bevel=0))
    kit.lathe((x, y - 1.2, 0), [(6.4, 0), (6.1, 1.9), (5.2, 2.5), (0, 2.7)], "Post", sides=14)


def on_post(kit, cell, z, size, x=0, y=0.75, **more):
    plate(kit, cell, (x, y + 0.35, z), size, **more)
    for k in (-1, 1):
        kit.rod((x, y - 3.4, z + k * size[1] * 0.36), (x, y + 1.0, z + k * size[1] * 0.36), 0.62, "Post", sides=6, bevel=0.1)


def leaning(kit, tilt, roll, turn=0):
    for parts in kit.parts.values():
        moved(parts, tilt=tilt, roll=roll, yaw=turn)


SMALL = [[[-5, -5, 0], [5, 5, 230]]]


@maker
def SignNoStanding():
    kit = sign_kit("SignNoStanding", 21)
    channel(kit, 262)
    on_post(kit, "nostanding", 236, (30, 46), bends=((1, -1, 12, 2.6),))
    plate(kit, "sticker_b", (0, -0.1, 232), (9, 9), yaw=180, back="Alu", corner=0.3, thick=0.08)
    leaning(kit, 0.8, -1.2)
    finish(kit, "No standing sign", boxes=SMALL)


@maker
def SignParking():
    kit = sign_kit("SignParking", 22)
    channel(kit, 274)
    on_post(kit, "parking", 249, (30, 46), bends=((-1, 1, 10, -2.2),))
    on_post(kit, "cleaning", 200, (30, 46), bends=((1, -1, 9, 3.2), (-1, -1, 8, 1.8)))
    leaning(kit, -1.0, 0.8)
    finish(kit, "Parking rules", boxes=SMALL)


@maker
def SignLoading():
    kit = sign_kit("SignLoading", 23)
    channel(kit, 258)
    on_post(kit, "loading", 233, (30, 46), bends=((-1, -1, 15, 5.0),))
    leaning(kit, 1.6, 2.2)
    finish(kit, "Truck loading sign", boxes=SMALL)


@maker
def SignStop():
    kit = sign_kit("SignStop", 24)
    channel(kit, 282)
    on_post(kit, "stop", 240, (76, 76), shape="oct", bends=((1, 1, 30, 3.0),))
    leaning(kit, 0.4, -0.8)
    finish(kit, "Stop sign", boxes=SMALL)


@maker
def SignOneWay():
    kit = sign_kit("SignOneWay", 25)
    channel(kit, 268)
    on_post(kit, "oneway_r", 250, (91, 30), bends=((1, 1, 16, 4.0), (-1, -1, 14, -2.0)))
    leaning(kit, 0.5, 1.0)
    finish(kit, "One way sign", boxes=SMALL)


@maker
def SignBent():
    """Run over: the post lies half down, its plate is folded."""
    kit = sign_kit("SignBent", 26)
    channel(kit, 262)
    on_post(kit, "nostanding", 236, (30, 46), bends=((1, 1, 26, 9.0), (-1, -1, 14, -4.0)))

    def fall(q):
        run = max(q.z - 34, 0)
        a = math.radians(72) * min(run / 40, 1) ** 1.2
        if run <= 0:
            return q
        inside, more = min(run, 40), max(run - 40, 0)
        c = V((0, math.sin(a * 0.55) * inside + math.sin(a) * more, 34 + math.cos(a * 0.55) * inside + math.cos(a) * more))
        side = V((0, math.cos(a), -math.sin(a)))
        return c + side * q.y + V((q.x + 0.08 * more, 0, 0))

    deform(kit, fall)
    lo, _ = lib.bounds(kit.parts[""])
    finish(kit, "Sign that was run over", boxes=[[[-6, -5, 0], [6, 60, 90]], [[-14, 40, 40], [34, 240, 140]]])


@maker
def SignStreetNames():
    kit = sign_kit("SignStreetNames", 27)
    poles(kit, (0.55, 0.62, 0.58))
    tube(kit, [(0, 0, 0), (0, 0, 130), (0, 0, 236)], 3.9, "Foot", sides=16, soft=0, around=0.5, ends=False)
    tube(kit, [(0, 0, 236), (0, 0, 334)], 3.9, "Pole", sides=16, soft=0, around=0.5)
    kit.lathe((0, 0, 0), [(8.4, 0), (8.0, 2.0), (5.4, 3.4), (4.0, 7)], "Post", sides=16)
    for z, cell, yaw, size in ((321, "name_marlow", 0, (76, 20)), (298, "name_harlan", -90, (76, 20))):
        for side in (0, 180):  # lettering on both sides, held by a clamp on the pole
            a, b = math.radians(yaw), math.radians(yaw + side)  # it stands out from the pole like a flag
            plate(kit, cell, (43.5 * math.cos(a) - 0.3 * math.sin(b), 43.5 * math.sin(a) + 0.3 * math.cos(b), z), size, yaw=yaw + side, back="Alu", thick=0.2)
        kit.box((-4.8, -4.8, z - 9), (4.8, 4.8, z - 6.6), "Post", bevel=0.5)
        kit.box((-4.8, -4.8, z + 6.6), (4.8, 4.8, z + 9), "Post", bevel=0.5)
    plate(kit, "oneway_r", (0, 4.6, 262), (91, 30), back="Alu", bends=((1, -1, 16, 3.6),))
    for z in (254, 270):
        kit.lathe((0, 0, z), [(3.9, -0.8), (4.5, -0.8), (4.5, 0.8), (3.9, 0.8)], "Post", sides=16)
    finish(kit, "Street names at a corner", boxes=[[[-5, -5, 0], [5, 5, 334]]])


@maker
def BusStop():
    kit = sign_kit("BusStop", 28)
    poles(kit, (0.9, 0.92, 0.95))
    tube(kit, [(0, 0, 0), (0, 0, 130), (0, 0, 236)], 3.6, "Foot", sides=16, soft=0, around=0.5, ends=False)
    tube(kit, [(0, 0, 236), (0, 0, 312)], 3.6, "Pole", sides=16, soft=0, around=0.5)
    kit.lathe((0, 0, 0), [(11, 0), (11, 2.6), (9.4, 3.6), (5, 5), (4.2, 12), (3.6, 12.4)], "Post", sides=16)
    for side in (-90, 90):
        plate(kit, "bus", (2.4 * (1 if side < 0 else -1), 21, 268), (30, 76), yaw=side, back="Alu", bends=((1, -1, 9, 1.4),))
    for z in (236, 300):
        kit.box((-1.8, 0, z - 1.4), (1.8, 34, z + 1.4), "Post", bevel=0.5)
    kit.box((-12.5, -7.2, 128), (12.5, -3.2, 194), "Post", bevel=1.0, segments=2)  # the timetable, towards the houses
    plate(kit, "busmap", (0, -7.5, 161), (22, 60), yaw=180, back="Alu", corner=0.4, thick=0.15)
    for z in (138, 184):
        kit.lathe((0, 0, z), [(3.6, -1.2), (4.4, -1.2), (4.4, 1.2), (3.6, 1.2)], "Post", sides=16)
    finish(kit, "Bus stop", boxes=[[[-11, -11, 0], [11, 11, 12]], [[-5, -5, 0], [5, 5, 312]]])


@maker
def SubwayEntrance():
    """Stairs down between green railings, locked a metre below. It needs a hole in the pavement, see `hole`."""
    kit = Kit("SubwayEntrance", 29)
    metal(kit, "Rail", "#1d4a38", tile=120, strength=0.9)
    concrete(kit)
    kit.use("Tiles", "long_white_tiles", 160, tint=(0.8, 0.78, 0.7))
    signs(kit)
    kit.plain("Lamp", "#2f8f5c", 0.2, glow=(0.5, 3.4, 1.5))
    kit.plain("LampOff", "#3f7a5b", 0.2)
    x0, x1, w, deep = -62, 178, 74, 102
    for y in (-w - 7, w + 7):  # the kerb around the hole
        kit.box((x0 - 14, y - 7, 0), (x1 + 8, y + 7, 15), "Concrete", bevel=1.4, segments=2)
    kit.box((x0 - 14, -w - 14, 0), (x0, w + 14, 15), "Concrete", bevel=1.4, segments=2)
    for y0, y1 in ((-w - 12, -w), (w, w + 12)):
        kit.box((x0 - 12, y0, -deep - 8), (x1, y1, 0.4), "Tiles", bevel=0)
    kit.box((x0 - 12, -w, -deep - 8), (x0, w, 0.4), "Tiles", bevel=0)
    steps = 6
    for i in range(steps):  # treads with a steel edge
        a, z = x1 - i * 29, -deep * (i + 1) / steps
        kit.box((a - 29 - (100 if i == steps - 1 else 0), -w, z - 24), (a, w, z), "Concrete", bevel=0.8)
        kit.box((a - 4.5, -w + 2, z + 17 - 0.4), (a + 0.6, w - 2, z + 17.4), "Rail", bevel=0.2)
    kit.box((x1 - 1, -w - 14, -20), (x1 + 8, w + 14, 1.8), "Concrete", bevel=0.8)
    for k in range(15):  # the shutter
        z = -deep + k * 6.8
        kit.box((-22 + (0.5 if k % 2 else 0), -w, z + 0.3), (-19.6, w, z + 6.6), "Rail", bevel=0.8)
    kit.box((-27, -w, -8), (-15, w, 8), "Rail", bevel=1.5, segments=2)
    plate(kit, "closed", (-18.4, 0, -46), (66, 44), yaw=-90, back="Rail", bends=((1, -1, 12, 2.0),))
    for y in (-w - 7, w + 7):  # railings
        for z, r in ((30, 1.6), (108, 2.2), (96, 1.4)):
            kit.rod((x0 - 7, y, z), (x1 + 2, y, z), r, "Rail", sides=10)
        n = 20
        for k in range(n + 1):
            x = x0 - 7 + (x1 - x0 + 9) * k / n
            if k % 5 == 0:
                kit.rod((x, y, 14), (x, y, 114), 3.0, "Rail", sides=12)
                kit.lathe((x, y, 0), [(3.4, 113), (4.4, 114.5), (3.2, 116), (4.2, 119), (3.4, 122), (0, 124)], "Rail", sides=12)
            else:
                kit.box((x - 0.8, y - 0.8, 30), (x + 0.8, y + 0.8, 97), "Rail", bevel=0)
    for z, r in ((30, 1.6), (108, 2.2), (96, 1.4)):
        kit.rod((x0 - 7, -w - 7, z), (x0 - 7, w + 7, z), r, "Rail", sides=10)
    for k in range(1, 13):
        y = -w - 7 + (2 * w + 14) * k / 13
        kit.box((x0 - 7.8, y - 0.8, 30), (x0 - 6.2, y + 0.8, 97), "Rail", bevel=0)
    for y in (-w - 7, w + 7):  # lamps at the top of the stairs
        kit.lathe((x1 + 4, y, 0), [(10, 0), (10, 4), (8, 7), (6.4, 16), (5.6, 40), (5.2, 120), (6.8, 122), (6.8, 125), (4.8, 128), (4.0, 196), (6.4, 198), (7.6, 202), (9.4, 206), (9.4, 208)], "Rail", sides=20)
        glowing(kit, [kit.lathe((x1 + 4, y, 224), [(17 * math.cos(a), 17 * math.sin(a)) for a in (math.radians(d) for d in range(-66, 90, 13))] + [(0, 17)], "LampOff", sides=24)])
    for y, yaw in ((-w - 10.6, 180), (w + 10.6, 0)):
        plate(kit, "station", (58, y, 72), (160, 34), yaw=yaw, back="Rail")
    plate(kit, "station", (x0 - 10.6, 0, 72), (132, 28), yaw=90, back="Rail")
    finish(kit, "Subway entrance, closed", (x1 + 4, w + 7, 224), lods=[1.0, 0.5, 0.2],
           boxes=[[[x0 - 14, -w - 14, 0], [x1 + 14, -w, 120]], [[x0 - 14, w, 0], [x1 + 14, w + 14, 120]], [[x0 - 14, -w, 0], [x0, w, 120]], [[-24, -w, -102], [-15, w, 8]]],
           extra={"hole": [[x0, -w], [x1, w]], "deep": deep + 8})


# ---------------------------------------------------------------- 5. boxes, meters, bins, seats

def round_top(half, low, high, steps=12):
    """Outline (across, up) of a box with a barrel for a lid."""
    r = half
    return [(-half, low), (half, low), (half, high - r)] + [(r * math.cos(a), high - r + r * math.sin(a)) for a in (math.pi * k / steps for k in range(1, steps))] + [(-half, high - r)]


def post_box(name, colour, title, letters):
    kit = Kit(name, 31)
    metal(kit, "Sheet", colour, tile=110, strength=0.9)
    signs(kit)
    for a in (-1, 1):
        for b in (-1, 1):
            x, y = a * 22, b * 20
            kit.box((x - 2.6, y - 2.6, 0), (x + 2.6, y + 2.6, 18), "Sheet", bevel=0.5)
            kit.box((x - 5, y - 5, 0), (x + 5, y + 5, 2.4), "Sheet", bevel=0.5)
    kit.profile(round_top(24, 16, 122), -25, 25, "Sheet", axis="x", bevel=0.8, segments=2)
    for x in (-25.6, 24.4):  # the rolled rim of the sheet
        kit.profile(round_top(24.8, 15.2, 122.8), x, x + 1.2, "Sheet", axis="x", bevel=0.4)
    if letters:
        kit.box((-20, 23.4, 24), (20, 25.2, 66), "Sheet", bevel=0.8, segments=2)  # the door of the postman
        plate(kit, "mail_front", (0, 25.0, 83), (40, 26), back="Sheet", corner=0.8, thick=0.2)
        kit.rod((14, 25, 45), (14, 26.4, 45), 1.9, "Sheet", sides=12)
        plate(kit, "mail_times", (-7, 25.6, 46), (16, 22), back="Sheet", corner=0.4, thick=0.1)
        lid = []
        for k in range(7):  # the flap for letters, on the round of the lid
            a = math.radians(14 + k * 9)
            lid.append((25.0 * math.cos(a), 98 + 25.0 * math.sin(a)))
        inner = [(p[0] * 0.93, 98 + (p[1] - 98) * 0.93) for p in reversed(lid)]
        kit.profile(lid + inner, -19, 19, "Sheet", axis="x", bevel=0.4)
        a = math.radians(20)
        kit.pipe([(-15, 25 * math.cos(a), 98 + 25 * math.sin(a)), (-15, 29.5 * math.cos(a), 98 + 29.5 * math.sin(a)), (15, 29.5 * math.cos(a), 98 + 29.5 * math.sin(a)), (15, 25 * math.cos(a), 98 + 25 * math.sin(a))], 0.9, "Sheet", sides=8)
        for yaw, x in ((-90, 25.9), (90, -25.9)):
            plate(kit, "mail_side", (x, 0, 74), (40, 12), yaw=yaw, back="Sheet", corner=0.4, thick=0.12)
        plate(kit, "sticker_a", (-25.9, 8, 52), (15, 10.5), yaw=90, back="Sheet", corner=0.3, thick=0.08, tilt=9)
        plate(kit, "sticker_b", (25.9, -9, 48), (10, 10), yaw=-90, back="Sheet", corner=0.3, thick=0.08, tilt=-6)
    else:
        kit.box((-20, 23.4, 24), (20, 25.0, 92), "Sheet", bevel=0.8, segments=2)
        kit.rod((15, 25, 60), (15, 26.4, 60), 1.9, "Sheet", sides=12)
        plate(kit, "relay", (0, 25.2, 80), (26, 10.7), back="Sheet", corner=0.4, thick=0.1)
        plate(kit, "sticker_a", (-3, 25.2, 46), (20, 14), back="Sheet", corner=0.3, thick=0.08, tilt=-7)
        plate(kit, "sticker_b", (-25.9, 2, 74), (13, 13), yaw=90, back="Sheet", corner=0.3, thick=0.08)
    finish(kit, title)


@maker
def MailBox():
    post_box("MailBox", "#1c3f86", "Letter box", True)


@maker
def RelayBox():
    post_box("RelayBox", "#33402f", "Relay box of the postmen", False)


@maker
def NewsBoxes():
    kit = Kit("NewsBoxes", 32)
    for slot, colour in (("SheetA", "#1b3f73"), ("SheetB", "#9b1c22"), ("SheetC", "#1f6a4a")):
        metal(kit, slot, colour, tile=90, strength=0.9)
    signs(kit)
    for i, (slot, paper) in enumerate((("SheetA", "news_a"), ("SheetB", "news_b"), ("SheetC", "news_c"))):
        x, before = (i - 1) * 47, len(kit.parts.get("", []))
        kit.box((x - 19, -16, 0), (x + 19, 16, 2.4), slot, bevel=0.5)
        kit.box((x - 8, -8, 2), (x + 8, 8, 26), slot, bevel=0.6)
        kit.box((x - 21, -20, 24), (x - 19.4, 18, 92), slot, bevel=0.3)  # sides, back, floor, lid
        kit.box((x + 19.4, -20, 24), (x + 21, 18, 92), slot, bevel=0.3)
        kit.box((x - 21, -20, 24), (x + 21, -18.4, 92), slot, bevel=0.3)
        kit.box((x - 21, -20, 24), (x + 21, 18, 27), slot, bevel=0.3)
        kit.profile([(-20, 90), (18.6, 90), (18.6, 95), (6, 113), (-20, 113)], x - 21.4, x + 21.4, slot, axis="x", bevel=0.8, segments=2)
        a = math.degrees(math.atan2(18, 12.6)) - 90
        plate(kit, paper + "_top", (x, 12.7, 104.3), (36, 14), back=slot, corner=0.5, thick=0.1)
        moved(kit.parts[""][-2:], tilt=a, about=(x, 12.7, 104.3))
        kit.box((x - 15, -16, 28), (x + 15, 10, 28 + 12 + 9 * i), "Signs", bevel=0.3)
        tone(kit.parts[""][-1], "news_a", (0.6, 0.62))
        door = len(kit.parts[""])
        for a0, b0, a1, b1 in ((-20, 28, 20, 33), (-20, 84, 20, 89), (-20, 33, -15.5, 84), (15.5, 33, 20, 84)):
            kit.box((x + a0, 18.2, b0), (x + a1, 20.2, b1), slot, bevel=0.5)
        plate(kit, paper, (x, 19.0, 58.5), (31.4, 51.4), back=slot, corner=0.2, thick=0.3)
        kit.pipe([(x - 9, 20, 86.5), (x - 9, 23.5, 86.5), (x + 9, 23.5, 86.5), (x + 9, 20, 86.5)], 0.8, slot, sides=8)
        if i == 2:  # its door hangs open
            moved(kit.parts[""][door:], tilt=104, about=(x, 19.2, 28))
            tone(kit.box((x - 19.2, -18.2, 27), (x + 19.2, -17.6, 90), "Signs", bevel=0))
        kit.box((x + 7, -12, 112), (x + 15, -4, 121), slot, bevel=1.0)
        turn = (2.5, -4.0, 6.0)[i]
        moved(kit.parts[""][before:], (0, (0, -3, 2)[i], 0), yaw=turn, about=(x, 0, 0))
    finish(kit, "Three newspaper boxes")


@maker
def MuniMeter():
    kit = Kit("MuniMeter", 33)
    metal(kit, "Sheet", "#5b6468", tile=130)
    signs(kit)
    screen(kit, glow=1.6)
    kit.box((-20, -16, 0), (20, 16, 3.4), "Sheet", bevel=0.8)
    kit.profile([(-14, 3), (14, 3), (14, 138), (9, 150), (-14, 150)], -18, 18, "Sheet", axis="x", bevel=1.6, segments=2)
    plate(kit, "muni", (0, 14.4, 100), (30, 60), back="Sheet", corner=1.0, thick=0.2)
    plate(kit, "muni_lcd", (0, 14.8, 121.4), (21, 10), slot="Screen", back="Sheet", corner=0.4, thick=0.1)
    kit.box((-11, 14, 78), (11, 16.4, 85), "Sheet", bevel=0.8)
    tone(kit.box((-9, 16.0, 79.4), (9, 16.7, 83.4), "Signs", bevel=0.1))
    kit.rod((9, 14, 96), (9, 16.2, 96), 1.6, "Sheet", sides=12)
    kit.box((-15, 13.6, 14), (15, 15.0, 66), "Sheet", bevel=0.8, segments=2)
    kit.rod((11, 14.6, 42), (11, 16, 42), 1.6, "Sheet", sides=12)
    kit.rod((0, -6, 149), (0, -6, 206), 2.6, "Sheet", sides=12)
    for yaw, y in ((0, -2.8), (180, -9.2)):
        plate(kit, "muni_p", (0, y, 186), (34, 34), yaw=yaw, back="Sheet")
    kit.box((-19, -17, 206), (19, 6, 208.4), "Sheet", bevel=0.6, turn=("x", -18, (0, -6, 206)))  # the panel for the sun
    tone(kit.box((-17.6, -16, 208.3), (17.6, 5, 208.9), "Signs", bevel=0.1, turn=("x", -18, (0, -6, 206))), "station", (0.5, 0.97))
    plate(kit, "sticker_b", (18.3, 1, 96), (12, 12), yaw=-90, back="Sheet", corner=0.3, thick=0.08)
    finish(kit, "Parking machine")


@maker
def ParkingMeter():
    kit = Kit("ParkingMeter", 34)
    metal(kit, "Sheet", "#6f7678", tile=70, strength=0.9)
    signs(kit)
    kit.lathe((0, 0, 0), [(9, 0), (9, 2.4), (6, 3.6), (3.4, 5), (3.1, 6), (3.1, 104), (4.4, 105), (4.4, 109), (3.2, 110)], "Sheet", sides=16)
    body = [(-6.6, 109), (6.6, 109), (8.2, 116), (8.6, 126)] + [(8.6 * math.cos(a), 127 + 9.4 * math.sin(a)) for a in (math.pi * k / 10 for k in range(11))] + [(-8.6, 126), (-8.2, 116)]
    kit.profile(body, -5, 5, "Sheet", axis="y", bevel=1.5, segments=2)
    for yaw, y in ((0, 5.3), (180, -5.3)):
        plate(kit, "meter_face", (0, y, 128.4), (13, 11), yaw=yaw, back="Sheet", corner=2.4, thick=0.15)
    kit.rod((0, 5, 117), (0, 7.4, 117), 1.7, "Sheet", sides=12)
    kit.box((-0.6, 7.2, 114.6), (0.6, 8.6, 119.4), "Sheet", bevel=0.3)
    tone(kit.box((3.6, 5.0, 115.6), (4.2, 5.4, 119.4), "Signs", bevel=0))
    finish(kit, "Parking meter", boxes=[[[-5, -5, 0], [5, 5, 137]]])


def loop(centre, r, n, axis="y"):
    x, y, z = centre
    return [(x + r * math.cos(math.tau * k / n), y, z + r * math.sin(math.tau * k / n)) for k in range(n + 1)]


@maker
def BikeRack():
    """The round rack of the city, with a wheel whose bicycle is gone."""
    kit = Kit("BikeRack", 35)
    metal(kit, "Iron", "#3f4547", tile=80)
    kit.plain("Rubber", "#141414", 0.85)
    r = 42
    ring_ = [(r * math.cos(a), 0, 48 + r * math.sin(a)) for a in (math.radians(-68 + 316 * k / 40) for k in range(41))]
    kit.pipe([(ring_[0][0], 0, 2)] + ring_ + [(ring_[-1][0], 0, 2)], 2.9, "Iron", sides=12)
    kit.rod((-41, 0, 48), (41, 0, 48), 2.3, "Iron", sides=12)
    for x in (ring_[0][0], ring_[-1][0]):
        kit.lathe((x, 0, 0), [(8.4, 0), (8.4, 1.9), (7.4, 2.6), (3.2, 3.0)], "Iron", sides=18)
        for k in range(3):
            a = math.tau * k / 3
            kit.rod((x + 6 * math.cos(a), 6 * math.sin(a), 2), (x + 6 * math.cos(a), 6 * math.sin(a), 3.8), 1.0, "Iron", sides=6)
    before = len(kit.parts[""])
    rim = lambda q, n: [(q * math.cos(math.tau * k / n), 0, q * math.sin(math.tau * k / n)) for k in range(n + 1)]
    kit.pipe(rim(32.4, 36), 1.8, "Rubber", sides=8)
    kit.pipe(rim(30.4, 36), 1.0, "Iron", sides=6)
    kit.rod((0, -5, 0), (0, 5, 0), 1.7, "Iron", sides=10)
    for k in range(24):
        a, b = math.tau * k / 24, math.tau * (k + (2 if k % 4 < 2 else -2)) / 24
        kit.rod((1.6 * math.cos(b), (-1) ** k * 3, 1.6 * math.sin(b)), (29.8 * math.cos(a), 0, 29.8 * math.sin(a)), 0.14, "Iron", sides=4, bevel=0)
    moved(kit.parts[""][before:], (-14, 9, 36), yaw=5, tilt=-11)
    lock = [(-14 + 13 * math.cos(a), 4 + 9 * math.sin(a), 58 + 4 * math.sin(a * 2)) for a in (math.tau * k / 18 for k in range(19))]
    kit.pipe(lock, 1.0, "Rubber", sides=8)
    finish(kit, "Bicycle rack with a lonely wheel", boxes=[[[-45, -5, 0], [45, 14, 92]]])


def wire_basket(kit, gone=()):
    """The basket of steel wire on every corner."""
    high, top, low = 84, 30, 23
    at = lambda z: low + (top - low) * z / high
    for z, r in ((3, 0.8), (20, 0.36), (36, 0.36), (52, 0.36), (68, 0.36), (high, 1.1), (high - 7, 0.5)):
        kit.pipe([(at(z) * math.cos(a), at(z) * math.sin(a), z) for a in (math.tau * k / 30 for k in range(31))], r, "Wire", sides=6)
    for k in range(30):
        a = math.tau * k / 30
        for way in (-1, 1):  # crossed wires
            b = a + way * math.tau * 2 / 30
            kit.pipe([(at(3) * math.cos(a), at(3) * math.sin(a), 3), (at(43) * math.cos((a + b) / 2), at(43) * math.sin((a + b) / 2), 43), (at(high) * math.cos(b), at(high) * math.sin(b), high)], 0.27, "Wire", sides=4)
    kit.lathe((0, 0, 0), [(0, 1.4), (22, 1.4), (23.4, 2.2), (23.4, 5.4), (22.6, 5.6), (22.4, 2.8), (0, 2.6)], "Wire", sides=24)


def rubbish(kit, places):
    """Cups, boxes and paper: (kind, x, y, z, yaw, tilt)."""
    for kind, x, y, z, yaw, tilt in places:
        before = len(kit.parts.get("", []))
        if kind == "cup":
            tone(kit.lathe((0, 0, 0), [(0, 0), (2.9, 0), (4.1, 11), (4.4, 11.2), (4.2, 11.8), (3.2, 12.4), (0, 12.4)], "Signs", sides=14), "nostanding", (0.5, 0.395))
            tone(kit.lathe((0, 0, 0), [(3.32, 3.4), (3.5, 3.4), (4.05, 8.6), (3.85, 8.6)], "Signs", sides=14), "name_marlow", (0.02, 0.5))
        elif kind == "pizza":
            tone(kit.box((-17, -17, 0), (17, 17, 4), "Signs", bevel=0.3), "news_b", (0.75, 0.5))
        elif kind == "paper":
            rows = [[(i * 7 - 14, j * 6 - 18, 1.5 + 1.8 * math.sin(i * 1.7 + j * 0.9 + x) + 1.2 * math.cos(j * 1.4 + y)) for i in range(5)] for j in range(7)]
            sheet_ = [[(a, b, c + 0.25) for a, b, c in row] for row in rows]
            u0, v0, u1, v1 = drawn.where("news_a" if int(x) % 2 else "news_c")
            for points in (sheet_, rows):
                o = kit.grid(points, "Signs")
                uv = o.data.uv_layers[0]
                for l in o.data.loops:
                    c = o.data.vertices[l.vertex_index].co * 100
                    uv.data[l.index].uv = (u0 + (c.x + 14) / 28 * (u1 - u0), v0 + (18 - c.y) / 36 * (v1 - v0))
                if points is rows:
                    o.data.flip_normals()
        elif kind == "bottle":
            tone(kit.lathe((0, 0, 0), [(0, 0), (3.1, 0), (3.2, 12), (3.0, 15), (1.3, 19), (1.3, 21.6), (0, 21.6)], "Signs", sides=14), "name_ferris", (0.02, 0.5))
        moved(kit.parts[""][before:], (x, y, z), yaw=yaw, tilt=tilt)


def bag(kit, size, at, yaw=0.0):
    """Poly Haven's rubbish bag, squeezed into `size`."""
    folder = MODELS / "trashbag" / "textures"
    kit.own("Bag", {"color": kept("Bag", "Bag_color", Image.open(folder / "trashbag_diff_2k.jpg")), "normal": kept("Bag", "Bag_normal", Image.open(folder / "trashbag_nor_gl_2k.jpg")),
                    "orm": kept("Bag", "Bag_orm", Image.open(folder / "trashbag_arm_2k.jpg"))}, roughness=1.0, metallic=1.0)
    o = loaded(kit, MODELS / "trashbag" / "trashbag_2k.gltf")
    lib.fit(o, (-size[0] / 2, -size[1] / 2, 0), (size[0] / 2, size[1] / 2, size[2]))
    lib.slim(o[0], 2600)
    moved(o, at, yaw=yaw)
    lib.one_material(o[0], "Bag")
    o[0].material_slots[0].material = bpy.data.materials.get("Bag")
    kit.take(o)
    return o


BAG_SOURCE = dict(sources=[{**of_haven("trashbag", "Trashbag", "Squeezed into a basket, slimmed, pictures halved"), "taken_from": "https://polyhaven.com/a/trashbag"}])


@maker
def BasketFull():
    kit = Kit("BasketFull", 36)
    metal(kit, "Wire", "#4e5553", tile=60)
    signs(kit)
    wire_basket(kit)
    bag(kit, (50, 50, 84), (0, 0, 4), 30)
    rubbish(kit, [("cup", 8, 12, 82, 40, 60), ("cup", -15, 6, 80, 160, -50), ("pizza", -2, -12, 84, 25, -14), ("paper", 6, 2, 88, 70, 10), ("bottle", 14, -3, 82, 10, 40),
                  ("cup", 34, 16, 5.6, 30, 90), ("paper", -40, 14, 1.6, 20, 0), ("cup", -29, 27, 5.4, 100, 90)])
    finish(kit, "Basket full of rubbish", boxes=[[[-28, -28, 0], [28, 28, 92]]], **BAG_SOURCE)


@maker
def BasketFallen():
    kit = Kit("BasketFallen", 37)
    metal(kit, "Wire", "#4e5553", tile=60)
    signs(kit)
    wire_basket(kit)
    moved(kit.parts[""], tilt=94.8, yaw=0)
    lo, hi = lib.bounds(kit.parts[""])
    moved(kit.parts[""], (0, -20, 1.4 - float(lo[2])))
    moved(kit.parts[""], yaw=-58)
    bag(kit, (56, 46, 34), (-62, -34, 1.2), 70)
    rubbish(kit, [("cup", -40, 12, 5.6, 40, 90), ("cup", -78, 8, 5.6, 200, 90), ("pizza", -84, -8, 1.4, 25, 0), ("paper", -56, 26, 1.6, 70, 0), ("paper", -108, -30, 1.6, 200, 0), ("bottle", -36, -56, 4.4, 60, 90),
                  ("cup", -98, 22, 5.6, 300, 90), ("paper", -20, 40, 1.6, 130, 0), ("cup", 4, 46, 5.6, 10, 90)])
    finish(kit, "Basket that fell over", boxes=[[[-40, -40, 0], [60, 40, 58]]], **BAG_SOURCE)


def haven(name, kit, slot, sets=None, size=1024, folder=None, **factors):
    """Our halved copies of the pictures of a Poly Haven model, as a slot."""
    source, sets = MODELS / name / "textures", sets or name
    kit.own(slot, {role: kept(folder or slot, f"{slot}_{role}", Image.open(source / f"{sets}_{key}_2k.jpg"), size) for role, key in (("color", "diff"), ("normal", "nor_gl"), ("orm", "arm"))}, **{"roughness": 1.0, "metallic": 1.0, **factors})


def slot_is(objects, slot):
    for o in objects:
        lib.one_material(o, slot)
        o.material_slots[0].material = bpy.data.materials.get(slot)


@maker
def Bench():
    kit = Kit("Bench", 38)
    for slot, part in (("BenchWood", "timber"), ("BenchSteel", "supports"), ("BenchArms", "armrests")):
        haven("modular_street_seating", kit, slot, f"modular_street_seating_{part}", folder="Bench")
    o = loaded(kit, MODELS / "modular_street_seating" / "modular_street_seating_2k.gltf")
    keep = []
    for x in o:
        key = x.name.split(".")[0]
        if key in ("seat", "seat_back", "back_support_l", "back_support_r", "crossbar", "arm_rest_01", "legs_single", "suspended_support_01"):
            along = {"legs_single": 24, "arm_rest_01": 24, "back_support_r": 7, "back_support_l": -7}.get(key, 0)  # the file shows the parts apart
            moved([x], (along, 0, 0))
            slot_is([x], "BenchWood" if key.startswith("seat") else "BenchSteel" if key in ("legs_single", "suspended_support_01") else "BenchArms")
            keep.append(x)
            if key in ("legs_single", "arm_rest_01"):  # the other end
                c = copies([x])[0]
                c.data.transform(mathutils.Matrix.Translation((-2.32, 0, 0)) @ mathutils.Matrix.Scale(-1, 4, (1, 0, 0)))
                c.data.flip_normals()
                keep.append(c)
        else:
            bpy.data.objects.remove(x)
    lo, hi = lib.bounds(keep)
    moved(keep, (-(lo[0] + hi[0]) / 2, 0, -float(lo[2])))
    kit.take(keep)
    finish(kit, "Bench", sources=[{**of_haven("modular_street_seating", "Modular Street Seating", "One bench put together, pictures halved"), "taken_from": "https://polyhaven.com/a/modular_street_seating"}])


@maker
def Planter():
    kit = Kit("Planter", 39)
    haven("planter_box_01", kit, "PlanterWood", folder="Planter")
    haven("shrub_04", kit, "Shrub", folder="Planter", roughness=1.0, metallic=0.0)
    haven("shrub_03", kit, "Flowers", folder="Planter", roughness=1.0, metallic=0.0)
    kit.use("Soil", "brown_mud_dry", 90, tint=(0.5, 0.45, 0.4))
    box = loaded(kit, MODELS / "planter_box_01" / "planter_box_01_2k.gltf")
    slot_is(box, "PlanterWood")
    lib.slim(box[0], 4200)
    lib.fit(box, (-62, -25, 0), (62, 25, 52))
    kit.take(box)
    kit.grid([[(-56 + i * 11.2, 19 - j * 9.5, 44 + 1.6 * math.sin(i * 1.3 + j)) for i in range(11)] for j in range(5)], "Soil")
    strip = loaded(kit, MODELS / "shrub_04" / "shrub_04_2k.gltf")
    slot_is(strip, "Shrub")
    lib.slim(strip[0], 9500, weld=0)
    lo, hi = lib.bounds(strip)
    moved(strip, (-(lo[0] + hi[0]) / 2, -(lo[1] + hi[1]) / 2, 0))
    kit.take(moved(copies(strip), (-29, 5, 43), yaw=8, scale=1.75))
    kit.take(moved(copies(strip), (28, -4, 43), yaw=186, scale=1.8))
    bpy.data.objects.remove(strip[0])
    plants = loaded(kit, MODELS / "shrub_03" / "shrub_03_2k.gltf")
    slot_is(plants, "Flowers")
    for q in plants:
        lo, hi = lib.bounds([q])
        moved([q], (-(lo[0] + hi[0]) / 2, -(lo[1] + hi[1]) / 2, 0))
    for k, x in enumerate((-46, -20, 6, 30, 50)):
        kit.take(moved(copies([plants[k % len(plants)]]), (x, (-7, 8, -9, 6, -3)[k], 43), yaw=k * 77, scale=1.2 + 0.1 * (k % 3)))
    for q in plants:
        bpy.data.objects.remove(q)
    finish(kit, "Planter with shrubs", boxes=[[[-62, -25, 0], [62, 25, 56]]],
           sources=[{**of_haven(n, t, c), "taken_from": f"https://polyhaven.com/a/{n}"} for n, t, c in (("planter_box_01", "Planter Box 01", "Stretched, slimmed"), ("shrub_04", "Shrub 04", "Slimmed"), ("shrub_03", "Shrub 03", "Put into the box"))])


@maker
def Bollard():
    kit = Kit("Bollard", 40)
    metal(kit, "Iron", "#1f2322", 0.85, tile=90)
    kit.lathe((0, 0, 0), [(13, 0), (13, 3), (12, 5), (9.6, 7), (9, 10), (9, 14), (8.2, 16), (7.4, 74), (8.8, 75.4), (9.2, 77.5), (8.8, 79.6), (7.2, 81), (7.0, 85), (8.4, 87), (8.6, 91), (7.4, 95.6), (4.6, 98.4), (0, 99.6)], "Iron", sides=24)
    finish(kit, "Bollard")


@maker
def UtilityBox():
    kit = Kit("UtilityBox", 41)
    haven("utility_box_01", kit, "UtilityBox")
    signs(kit)
    concrete(kit)
    o = loaded(kit, MODELS / "utility_box_01" / "utility_box_01_2k.gltf")
    slot_is(o, "UtilityBox")
    moved(o, (0, 0, 5))
    kit.take(o)
    kit.box((-31, -26, 0), (31, 27, 6), "Concrete", bevel=1.2)
    plate(kit, "sticker_b", (26.6, 3, 70), (13, 13), yaw=-90, back="Signs", corner=0.3, thick=0.08, tilt=8)
    plate(kit, "sticker_a", (-26.6, 2, 82), (18, 12.6), yaw=90, back="Signs", corner=0.3, thick=0.08, tilt=-5)
    finish(kit, "Utility box", sources=[{**of_haven("utility_box_01", "Utility Box 01", "On a plinth, with stickers, pictures halved"), "taken_from": "https://polyhaven.com/a/utility_box_01"}])


def kiosk(name, lit):
    kit = Kit(name, 42)
    metal(kit, "Case", "#23272a", 0.7, tile=200, strength=0.4)
    signs(kit)
    screen(kit, glow=2.4, lit=lit)
    kit.box((-20, -50, 0), (20, 50, 3.2), "Case", bevel=0.8)
    kit.box((-14, -45, 3), (14, 45, 292), "Case", bevel=3.0, segments=3)
    for side in (-1, 1):
        x = 14.2 * side
        for y0, z0, y1, z1 in ((-41, 100, 41, 103), (-41, 243, 41, 246), (-41, 103, -38, 243), (38, 103, 41, 243)):
            a, b = sorted((x - 0.6 * side, x + 0.9 * side))
            kit.box((a, y0, z0), (b, y1, z1), "Case", bevel=0.4)
        plate(kit, "ad_a" if side > 0 else "ad_b", (x + 0.35 * side, 0, 173), (76, 139), yaw=-90 * side, slot="Screen", back="Case", corner=0.4, thick=0.2)
    kit.box((-9, -47.2, 96), (9, -44, 146), "Case", bevel=1.0, segments=2)  # tablet and button, towards the houses
    plate(kit, "tablet", (0, -47.6, 127), (15, 20), yaw=180, slot="Screen", back="Case", corner=0.4, thick=0.15)
    kit.rod((0, -47, 106), (0, -48.8, 106), 2.6, "Case", sides=16)
    tone(kit.rod((0, -48.6, 106), (0, -49.4, 106), 1.9, "Signs", sides=16), "stop", (0.5, 0.12))
    plate(kit, "sticker_a", (14.4, -30, 78), (20, 14), yaw=-90, back="Case", corner=0.3, thick=0.08, tilt=6)
    finish(kit, "Kiosk with lit screens" if lit else "Kiosk with dead screens", extra={"lit": lit}, boxes=[[[-20, -50, 0], [20, 50, 292]]])


@maker
def LinkKiosk():
    kiosk("LinkKiosk", True)


@maker
def LinkKioskDark():
    kiosk("LinkKioskDark", False)


def cafe(kit, part):
    haven("outdoor_table_chair_set_01", kit, "CafeTable" if part == "table" else "CafeChair", f"outdoor_table_chair_set_01_{part}", folder="Cafe")
    o = loaded(kit, MODELS / "outdoor_table_chair_set_01" / "outdoor_table_chair_set_01_2k.gltf", ["table" + "" if part == "table" else "chair_01"])
    o = [x for x in o if x.name.endswith("_table" if part == "table" else "_chair_01")]
    slot_is(o, "CafeTable" if part == "table" else "CafeChair")
    return o


def centred(objects):
    lo, hi = lib.bounds(objects)
    return moved(objects, (-(lo[0] + hi[0]) / 2, -(lo[1] + hi[1]) / 2, -float(lo[2])))


CAFE_SOURCE = dict(sources=[{**of_haven("outdoor_table_chair_set_01", "Outdoor Table Chair Set 01", "Parts used alone, pictures halved"), "taken_from": "https://polyhaven.com/a/outdoor_table_chair_set_01"}])


@maker
def CafeTable():
    kit = Kit("CafeTable", 43)
    kit.take(centred(cafe(kit, "table")))
    finish(kit, "Cafe table", **CAFE_SOURCE)


@maker
def CafeChair():
    kit = Kit("CafeChair", 44)
    kit.take(centred(cafe(kit, "chair")))
    finish(kit, "Cafe chair", **CAFE_SOURCE)


@maker
def CafeChairFallen():
    kit = Kit("CafeChairFallen", 45)
    kit.take(centred(moved(centred(cafe(kit, "chair")), tilt=81, yaw=24)))
    finish(kit, "Cafe chair on its back", **CAFE_SOURCE)


@maker
def CafeUmbrellaUp():
    """The same umbrella on its foot, as it was left."""
    kit = Kit("CafeUmbrellaUp", 46)
    umbrella(kit)
    kit.lathe((0, 0, 0), [(27, 0), (27, 5), (25.5, 6.5), (4.6, 8), (4.2, 26), (3.0, 27)], "Pole", sides=28)
    finish(kit, "Umbrella of a cafe", boxes=[[[-24, -24, 0], [24, 24, 8]], [[-3, -3, 0], [3, 3, 240]]])


@maker
def CafeUmbrella():
    """An umbrella that the wind threw over: it lies on its rim."""
    kit = Kit("CafeUmbrella", 46)
    umbrella(kit)
    moved(kit.parts[""], tilt=-111, yaw=20)
    lo, hi = lib.bounds(kit.parts[""])
    moved(kit.parts[""], (-(lo[0] + hi[0]) / 2, -(lo[1] + hi[1]) / 2, 1.2 - float(lo[2])))
    finish(kit, "Umbrella of a cafe, blown over", boxes=[[[-112, -90, 0], [112, -5, 235]]])


def umbrella(kit):
    kit.use("Cloth", "rough_linen", 60, tint=(0.40, 0.055, 0.045))
    metal(kit, "Pole", "#8a8f8f", tile=80)
    n, r = 8, 128
    under = []
    for lift in (0.0, -0.6):  # cloth sags between eight ribs
        rows = []
        for i in range(9):
            t = i / 8
            row = []
            for k in range(n * 4 + 1):
                a = math.tau * k / (n * 4)
                between = abs(math.sin(a * n / 2)) ** 0.8
                q = r * t * (1 - 0.055 * between * t)
                row.append((q * math.cos(a), q * math.sin(a), 232 - 46 * t ** 1.25 - 7.5 * between * t * t + lift))
            rows.append(row)
        o = kit.grid(rows, "Cloth", grain="x")
        if lift:
            o.data.flip_normals()
        under.append(rows[-1])
    for k in range(n * 4):  # the flap along the rim
        a, b = under[0][k], under[0][k + 1]
        for s_ in (0, 1):
            o = kit.grid([[a, b], [(a[0] * 1.003, a[1] * 1.003, a[2] - 11 + 2 * math.sin(k * 2.1)), (b[0] * 1.003, b[1] * 1.003, b[2] - 11 + 2 * math.sin((k + 1) * 2.1))]], "Cloth", grain="x")
            if s_:
                o.data.flip_normals()
                o.data.transform(mathutils.Matrix.Scale(0.996, 4))
    kit.rod((0, 0, 0), (0, 0, 240), 2.0, "Pole", sides=14)
    kit.lathe((0, 0, 0), [(3, 236), (3.4, 238), (2.4, 242), (0, 245)], "Pole", sides=14)
    kit.lathe((0, 0, 0), [(3.4, 150), (3.4, 158), (2.0, 158.4)], "Pole", sides=14)
    for k in range(n):
        a = math.tau * k / n
        c, s_ = math.cos(a), math.sin(a)
        kit.pipe([(3 * c, 3 * s_, 229.5), (r * 0.5 * c, r * 0.5 * s_, 211), (r * 0.98 * c, r * 0.98 * s_, 184.5)], 0.65, "Pole", sides=6)
        kit.rod((3 * c, 3 * s_, 154), (r * 0.5 * c, r * 0.5 * s_, 210), 0.6, "Pole", sides=6)


# ---------------------------------------------------------------- run

def main():
    wanted = sys.argv[1:] or list(MAKERS)
    for name in wanted:
        MAKERS[name]()


if __name__ == "__main__":
    main()
