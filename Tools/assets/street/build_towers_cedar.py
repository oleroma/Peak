"""Builds the outside of Cedar, the tower that fell: frames of pale precast concrete from 1974, one for each window, deep and with
round corners, with dark aluminium set far back in them.

    PEAK_CACHE=... python Tools/assets/street/build_towers_cedar.py [names of models]

A frame is 200 cm wide and 360 high. Its origin is its lower left corner as seen from outside, on the floor and on the outer plane of
the wall (x along the wall, y out, z up), so it reaches from z -25, the underside of the floor, to 335. Two of them make a tile of
Core/TowerWalls.h: the left one (CedarFrameL) has its window at 20 to 185, the right one is its mirror image. Each owns the joint on
its left and the one below it. The front stands 30 before the wall, the glass lies 6 behind it and belongs to the game.
"""
import math
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE)]

import street_lib as s  # noqa: E402  first: it brings Blender
import bmesh  # noqa: E402
import bpy  # noqa: E402
import mathutils  # noqa: E402
import numpy as np  # noqa: E402
import rubble_concrete as rc  # noqa: E402
import towers_cedar_broken as gone  # noqa: E402
from towers_cedar_pictures import FIELD, FOLD, FRONT, OUT as PICTURES, RIM, ROUND  # noqa: E402

LOW, HIGH = -25.0, 335.0
WINDOW = (20.0, 90.0, 185.0, 305.0)  # the hole in the wall behind the left frame
JOINT = .8                           # half of one
PACKAGE = "towers_cedar"


def pictures(name):
    return {r: PICTURES / f"{name}_{r}.jpg" for r in ("color", "normal", "orm")}


def start(name, seed=1):
    k = s.Kit(name, seed)
    k.own("Precast", pictures("precast"), tile=200)
    k.own("Alu", pictures("metal"), tile=200, tint=[.052, .043, .036], roughness=.95, metallic=.9)
    rubble = s.BUILT / "Street" / "RubblePictures"
    k.own("Break", {r: rubble / f"break_{r}.jpg" for r in ("color", "normal", "orm")}, tile=140)
    k.own("Bar", {r: rubble / f"bar_{r}.jpg" for r in ("color", "normal", "orm")}, tile=20)
    k.use("Face", "concrete_wall_007", tile=216, tint=(.74, .80, 1.0))
    k.plain("Seal", "#1b1a18", rough=.9)
    k.plain("Zinc", "#8b8f8f", rough=.5, metal=.8)
    k.plain("Cloth", "#b9b3a4", rough=.95)
    k.plain("Slat", "#dcd7ca", rough=.45)
    return k


# ---------------------------------------------------------------- solids

def ring(x0, z0, x1, z1, radius, corner=8):
    """A rectangle with round corners as (x, z), always the same number of points in the same order."""
    out = []
    for cx, cz, a in ((x1 - radius, z1 - radius, 0), (x0 + radius, z1 - radius, 90), (x0 + radius, z0 + radius, 180), (x1 - radius, z0 + radius, 270)):
        out += [(cx + radius * math.cos(math.radians(a + 90 * i / corner)), cz + radius * math.sin(math.radians(a + 90 * i / corner))) for i in range(corner + 1)]
    return out


def lofted(rows):
    """A closed body through rows of points."""
    bm = bmesh.new()
    vs = [[bm.verts.new(p) for p in row] for row in rows]
    n = len(vs[0])
    for a, b in zip(vs, vs[1:]):
        for i in range(n):
            bm.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))
    bm.faces.new(vs[0])
    bm.faces.new(vs[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def block(low, high):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1)
    for v in bm.verts:
        v.co = [a + (b - a) * (c + .5) for a, b, c in zip(low, high, v.co)]
    return bm


def body(bm, name="body", slot="Precast"):
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(bpy.data.materials.get(slot) or bpy.data.materials.new(slot))
    o = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(o)
    return o


def carved(whole, cuts, edge=1.4, steps=3):
    """`whole` without `cuts`, its sharp edges rounded. Cuts keep their own material on what they leave."""
    slots = [m.name for m in whole.data.materials]
    for cut in cuts:
        for m in cut.data.materials:
            if m.name not in slots:
                whole.data.materials.append(m)
                slots.append(m.name)
        mod = whole.modifiers.new("cut", "BOOLEAN")
        mod.operation, mod.object, mod.solver, mod.material_mode = "DIFFERENCE", cut, "EXACT", "TRANSFER"
        cut.hide_render = True
    if edge:
        mod = whole.modifiers.new("edge", "BEVEL")
        mod.width, mod.segments, mod.limit_method, mod.angle_limit, mod.use_clamp_overlap = edge, steps, "ANGLE", math.radians(28), True
        mod.miter_outer = "MITER_ARC"
    bpy.context.view_layer.update()
    mesh = bpy.data.meshes.new_from_object(whole.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    names = [m.name for m in mesh.materials]
    for o in (whole, *cuts):
        bpy.data.objects.remove(o)
    return mesh, names


def rim_of(x, z):
    """The nearest place on the outline of the opening, and the way in from there."""
    a, b = (RIM[0] + RIM[2]) / 2, (RIM[1] + RIM[3]) / 2
    hx, hz = (RIM[2] - RIM[0]) / 2, (RIM[3] - RIM[1]) / 2
    px, pz, sx, sz = abs(x - a), abs(z - b), math.copysign(1, x - a), math.copysign(1, z - b)
    qx, qz = px - hx + ROUND, pz - hz + ROUND
    if qx > 0 and qz > 0:
        far = max(math.hypot(qx, qz), 1e-6)
        nx, nz = qx / far, qz / far
        return a + sx * (hx - ROUND + nx * ROUND), b + sz * (hz - ROUND + nz * ROUND), -sx * nx, -sz * nz
    if qx > qz:
        return a + sx * hx, z, -sx, 0.0
    return x, b + sz * hz, 0.0, -sz


def unfold(bm, layer, faces):
    """Lays the picture on: the front as it is, the slopes of the opening folded out into it, ledges above and below."""
    for f in faces:
        n, c = f.normal, f.calc_center_median()
        a, b = (RIM[0] + RIM[2]) / 2, (RIM[1] + RIM[3]) / 2
        within = abs(c.x - a) < 90.5 and abs(c.z - b) < 130.5 and c.y < FRONT - .01
        for l in f.loops:
            p = l.vert.co
            if within:
                x, z, ix, iz = rim_of(p.x, p.z)
                x, z = x + ix * (FRONT - p.y) * FOLD, z + iz * (FRONT - p.y) * FOLD
            elif abs(n.z) > .72:
                x, z = p.x, HIGH + (FRONT - p.y) * .9 if n.z > 0 else LOW - (FRONT - p.y) * .9
            elif abs(n.x) > .72:
                x, z = p.x - math.copysign((FRONT - p.y) * .6, n.x), p.z
            else:
                x, z = p.x, p.z
            l[layer].uv = (x / 200, (z - LOW) / 360)


def lay(k, mesh, names, mirror, node="", turn=None):
    """Gives a finished body its picture and adds it to the kit, slot by slot, for the right frame as its mirror image."""
    for slot in sorted(set(names)):
        bm = bmesh.new()
        bm.from_mesh(mesh)
        others = [f for f in bm.faces if names[f.material_index] != slot]
        bmesh.ops.delete(bm, geom=others, context="FACES")
        if not bm.faces:
            bm.free()
            continue
        bm.normal_update()
        for f in bm.faces:
            f.material_index = 0
        if slot == "Precast":
            layer = bm.loops.layers.uv.verify()
            unfold(bm, layer, bm.faces)
        flipped(bm, mirror)
        if turn:
            bmesh.ops.transform(bm, matrix=turn, verts=bm.verts)
        s_ = s._add_open(k, bm, slot, uv="keep" if slot == "Precast" else None, node=node)
        s_.data.update()
    bpy.data.meshes.remove(mesh)


def flipped(bm, mirror):
    if mirror:
        for v in bm.verts:
            v.co.x = 200 - v.co.x
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
    bm.normal_update()


# ---------------------------------------------------------------- the frame

def opening():
    """What is cut out for the window: from the glass it widens towards the front, and its corners become rounder."""
    rows = []
    x0, z0, x1, z1 = WINDOW[0] + .7, WINDOW[1] + .5, WINDOW[2] - .7, WINDOW[3] - .7
    for y in (-1.0, 0.0, 5.0, 10.0, 15.0, 20.0, 25.0, FRONT, FRONT + 1):
        t = max(y, 0) / FRONT
        q = [a + (b - a) * t for a, b in zip((x0, z0, x1, z1), RIM)]
        rows.append([(x, y, z) for x, z in ring(*q, .4 + (ROUND - .4) * min(t, 1) ** .85)])
    return body(lofted(rows), "opening")


def below(deep=15.0):
    """What is cut away below the window: the field there leans back the farther down it is, so every storey ends in a shadow."""
    x0, _, x1, top = FIELD
    out = FRONT + 6
    ends = [[(x, out, top), (x, FRONT, top), (x + way * 2.2, FRONT - deep * (top - LOW + 5) / (top - LOW), LOW - 5), (x, out, LOW - 5)] for x, way in ((x0, 1), (x1, -1))]
    return body(lofted(ends), "field")


def concrete(k, mirror, more=()):
    whole = body(block((JOINT, .4, LOW + JOINT), (200 - JOINT, FRONT, HIGH - JOINT)))
    lay(k, *carved(whole, [opening(), below(), *more]), mirror)
    # Round the hole in the wall it goes on as far as the glass.
    x0, z0, x1, z1 = WINDOW
    for low, high in (((x0, -6.4, z0), (x0 + .7, .6, z1)), ((x1 - .7, -6.4, z0), (x1, .6, z1)), ((x0, -6.4, z0), (x1, .6, z0 + .5)), ((x0, -6.4, z1 - .7), (x1, .6, z1))):
        bm = block(low, high)
        layer = bm.loops.layers.uv.verify()
        bm.normal_update()
        unfold(bm, layer, bm.faces)
        flipped(bm, mirror)
        k.add(bm, "Precast", uv="keep", smooth=False)


def bar(k, low, high, mirror, bevel=.35, slot="Alu", turn=None):
    if mirror:
        low, high = (200 - high[0], low[1], low[2]), (200 - low[0], high[1], high[2])
    k.box(low, high, slot, bevel=bevel, turn=turn)


def window(k, mirror, upright=True):
    """The aluminium round the pane, before it and behind it. One bar parts a narrow wing from it."""
    x0, z0, x1, z1 = WINDOW[0] + .7, WINDOW[1] + .5, WINDOW[2] - .7, WINDOW[3] - .7
    for a, b, wide in ((-5.9, -2.4, 3.4), (-12.5, -8.1, 4.8)):
        bar(k, (x0, a, z0), (x0 + wide, b, z1), mirror)
        bar(k, (x1 - wide, a, z0), (x1, b, z1), mirror)
        bar(k, (x0 + wide - .2, a, z0), (x1 - wide + .2, b, z0 + wide), mirror)
        bar(k, (x0 + wide - .2, a, z1 - wide), (x1 - wide + .2, b, z1), mirror)
        if upright:
            bar(k, (72.6, a, z0 + wide - .2), (77.4, b, z1 - wide + .2), mirror)
    # The board inside, on top of the parapet.
    bar(k, (x0, -25.8, z0 - .3), (x1, -12.4, z0 + 1.8), mirror, slot="Slat")


def joints(k):
    """Dark sealant, far back in the joint on the left and in the one below."""
    k.box((-JOINT - .1, .3, LOW), (JOINT + .1, FRONT - 4, HIGH), "Seal", bevel=0)
    k.box((-JOINT, .3, LOW - JOINT - .1), (200 - JOINT, 11, LOW + JOINT + .1), "Seal", bevel=0)


def frame(name, mirror=False, seed=1):
    k = start(name, seed)
    concrete(k, mirror)
    window(k, mirror)
    joints(k)
    k.finish(PACKAGE, title="Cedar, a precast window frame", sharp=32)


def shut(name, mirror=False, seed=1):
    """The same frame round a wall without a window: a dark enamelled panel sits where the pane would be."""
    k = start(name, seed)
    concrete(k, mirror)
    x0, z0, x1, z1 = WINDOW[0] + .7, WINDOW[1] + .5, WINDOW[2] - .7, WINDOW[3] - .7
    for low, high in (((x0, -6.5, z0), (x0 + 3.4, -1.6, z1)), ((x1 - 3.4, -6.5, z0), (x1, -1.6, z1)), ((x0, -6.5, z0), (x1, -1.6, z0 + 3.4)), ((x0, -6.5, z1 - 3.4), (x1, -1.6, z1))):
        bar(k, low, high, mirror)
    bar(k, (x0 + 2, -7.5, z0 + 2), (x1 - 2, -3.2, z1 - 2), mirror, bevel=.2)
    joints(k)
    k.finish(PACKAGE, title="Cedar, a window frame with a panel", sharp=32)


def corner(name):
    """Goes round the corner of the building between the last frames of both walls. Its origin is the corner of the wall: the next wall
    begins at x = 0 and runs towards -y."""
    k = start(name, 7)
    o = [(JOINT, .4), (JOINT, FRONT), (17, FRONT), (FRONT, 17), (FRONT, JOINT), (.4, JOINT)]
    whole = body(lofted([[(x, y, z) for x, y in o] for z in (LOW + JOINT, HIGH - JOINT)]))
    mesh, names = carved(whole, [], edge=1.0)
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bm.normal_update()
    layer = bm.loops.layers.uv.verify()
    for f in bm.faces:
        for l in f.loops:  # plain concrete from the middle of the opening
            p = l.vert.co
            l[layer].uv = ((100 + p.x - p.y) / 200, (112 + (p.z - LOW) * .47 - LOW + (0 if abs(f.normal.z) < .7 else p.y * .3)) / 360)
    k.add(bm, "Precast", uv="keep")
    k.box((-.2, .3, LOW), (FRONT - 5, FRONT - 5, HIGH), "Seal", bevel=0)
    k.finish(PACKAGE, title="Cedar, corner", sharp=32)


# ---------------------------------------------------------------- what the break lays open

COFFER, DEPTH = 100.0, 61.0  # the ribs under a floor are this far apart, and reach so far below its top


def coffers(x, y, z):
    """Distance to the concrete of a coffered floor: ribs both ways, solid round the columns at the corners of a bay."""
    mx, my = np.abs(np.mod(x + 400, COFFER) - 50), np.abs(np.mod(y + 400, COFFER) - 50)
    half = 36 + 6 * np.clip((-28 - z) / 33, 0, 1)
    qx, qy = mx - half + 7, my - half + 7
    hollow = np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - 7
    hollow = np.maximum(hollow, z + 28)
    hollow = np.maximum(hollow, np.minimum(np.abs(x), np.abs(y)) - 300)  # none at the corners
    return np.maximum(np.maximum(-DEPTH - z, z + 25.2), -hollow)


def waffle(name, seed, hurt=()):
    """The floor of a bay from below, 800 x 800, where the storey under it is gone. Its origin is in the middle, on top of the floor.
    `hurt`: rectangles of coffers (from x, from y, to x, to y, counted from a corner) whose ribs broke."""
    k = start(name, seed)
    sheets, sides = bmesh.new(), bmesh.new()
    inside = lambda i, j: any(a <= i < c and b <= j < d for a, b, c, d in hurt)
    for i in range(8):
        for j in range(8):
            if inside(i, j):
                continue
            x, y = i * COFFER - 350, j * COFFER - 350
            square = [(x + 50, y + 50), (x - 50, y + 50), (x - 50, y - 50), (x + 50, y - 50)]
            if i in (0, 7) and j in (0, 7):
                sheets.faces.new([sheets.verts.new((a, b, -DEPTH)) for a, b in square])
                continue
            low, top = (ring(x - h, y - h, x + h, y + h, 7, corner=4) for h in (42, 36))
            outer = [sheets.verts.new((a, b, -DEPTH)) for a, b in square]
            edge = [sheets.verts.new((a, b, -DEPTH)) for a, b in low]
            for c in range(4):  # from each corner of the square to the round corner next to it, and across to the next
                near = edge[c * 5:c * 5 + 5]
                for p, q in zip(near, near[1:]):
                    sheets.faces.new((outer[c], p, q))
                sheets.faces.new((outer[c], near[4], edge[(c * 5 + 5) % 20], outer[(c + 1) % 4]))
            a, b = [sides.verts.new((px, py, -DEPTH)) for px, py in low], [sides.verts.new((px, py, -28)) for px, py in top]
            for n in range(20):
                sides.faces.new((a[n], a[(n + 1) % 20], b[(n + 1) % 20], b[n]))
            sides.faces.new(b)
    for bm in (sheets, sides):
        bm.normal_update()
        for f in bm.faces:  # all of it is seen from below, or from the middle of a coffer
            c = f.calc_center_median()
            middle = mathutils.Vector((math.floor(c.x / COFFER) * COFFER + 50, math.floor(c.y / COFFER) * COFFER + 50, -DEPTH - 20))
            if (middle - c).dot(f.normal) < 0:
                f.normal_flip()
        s._add_open(k, bm, "Face", smooth=False)
    r = np.random.default_rng(seed)
    for a, b, c, d in hurt:
        lo, hi = (a * COFFER - 400, b * COFFER - 400, -DEPTH), (c * COFFER - 400, d * COFFER - 400, -25.2)
        wide = np.array([hi[0] - lo[0], hi[1] - lo[1]])
        lumps = [(np.array(lo[:2]) + wide * r.uniform(.22, .78, 2), r.uniform(.30, .48) * wide.min()) for _ in range(3)]

        def away(x, y, z, lumps=lumps, lo=lo, hi=hi):
            d_ = np.minimum.reduce([np.hypot(x - m[0], y - m[1]) - far - (z + 43) * .5 for m, far in lumps])
            keep = np.minimum(np.minimum(x - lo[0], hi[0] - x), np.minimum(y - lo[1], hi[1] - y))  # nothing breaks at its border
            return np.minimum(np.minimum(-d_, keep * .8 - 6), -29 - z)  # nor in the floor itself
        piece = rc.Piece(lo, hi, 1.35, seed)
        frame = lambda x, y, z, lo=lo, hi=hi: np.maximum(coffers(x, y, z), np.maximum(np.maximum(lo[0] - x, x - hi[0]), np.maximum(lo[1] - y, y - hi[1])))
        piece.solve(away, frame, rough=.8, spall=4, stone=.8, facet=16)
        piece.put(k, int(wide.prod() / 8))
        runs = []
        for axis in (0, 1):
            for line in np.arange(math.ceil(lo[axis] / COFFER), hi[axis] // COFFER + 1) * COFFER:
                for z in (-DEPTH + 6,):
                    t = np.arange(lo[1 - axis] + 4, hi[1 - axis] - 4, 3.0)
                    q = np.stack([np.full_like(t, line + r.uniform(-4, 4)), t] if axis == 0 else [t, np.full_like(t, line + r.uniform(-4, 4))], 1)
                    lost = away(q[:, 0], q[:, 1], np.full_like(t, z)) > 0
                    for n in np.nonzero(lost[1:] != lost[:-1])[0]:
                        way = (q[-1] - q[0]) * (1 if lost[n + 1] else -1)
                        runs.append(rc.bend((*q[n], z), (*way, 0), float(r.uniform(30, 110)), r, droop=.75, wild=.6))
        if runs:
            rc.bars(k, runs, radius=.9, sides=5, every=4.5, seed=seed)
    k.finish(PACKAGE, title="Cedar, a coffered floor from below", sharp=32)


BOLT = (9.0, 3.0, 324.0)


def dangling(name, seed, away, mirror=False):
    """A frame that hangs by its last bolt, with what is left of its window. Its origin is that bolt, at its upper left; it hangs straight
    down from there when it is turned by some 29 degrees."""
    k = start(name, seed)
    m = np.eye(4)
    m[:3, 3] = [-BOLT[0], -BOLT[1], -BOLT[2]]
    gone.Broken(seed, away, rough=.7, bars=(14, 70)).put(k, 24000, turn=m)
    place = mathutils.Matrix.Translation([-c for c in BOLT])
    x0, z0, x1, z1 = WINDOW[0] + .7, WINDOW[1] + .5, WINDOW[2] - .7, WINDOW[3] - .7
    for low, high, turn in (((x0, -8, z0), (x0 + 4.8, -2.4, z1), 0), ((x0 + 4.6, -8, z1 - 4.8), (x1 - 30, -2.4, z1), 0), ((72.6, -8, z0 + 40), (77.4, -2.4, z1 - 4.6), 7), ((x1 - 60, -8, z0 + 4), (x1 + 10, -3, z0 + 8.8), -24)):
        bm = block(low, high)
        middle = mathutils.Vector([(a + b) / 2 for a, b in zip(low, high)])
        spin = mathutils.Matrix.Translation(middle) @ mathutils.Matrix.Rotation(math.radians(turn), 4, "Y") @ mathutils.Matrix.Translation(-middle)
        k.add(bm, "Alu", smooth=False, turn=place @ spin)
    # The angle that still holds it, and the bolt.
    k.box((-7, -16, -9), (11, -3, -7.4), "Zinc", bevel=.2)
    k.box((-7, -16, -9), (11, -14.6, 8), "Zinc", bevel=.2)
    k.rod((2, -16, 1), (2, -20, 1), 1.6, "Zinc", sides=6, bevel=0)
    k.finish(PACKAGE, title="Cedar, a frame that hangs by one bolt", sharp=45)


def blind(name, drop, seed, crooked=0.0, wide=155.0, gap=5.0):
    """Slats on cords, inside the pane, its head behind the frame's. Its origin is on the floor in the middle of the window."""
    k = start(name, seed)
    r, w, top, y0 = k.random, wide / 2, 303.0, -18.4
    k.box((-w, y0 - 2, top - 4), (w, y0 + 2, top), "Slat", bevel=.4)
    n, bunch = int(drop / gap), 5
    for i in range(n + bunch):
        z = top - 6.5 - min(i, n) * gap - max(i - n, 0) * .55
        tilt = math.radians(r.uniform(50, 57) - (r.uniform(10, 40) if r.random() < .05 else 0))
        slope = crooked * min(i, n) / max(n, 1)
        c, d = 2.35 * math.cos(tilt), 2.35 * math.sin(tilt)
        bm = bmesh.new()
        rows = [[bm.verts.new((x, y0 + y, z + dz + h)) for y, h in ((-c, d), (0, .28), (c, -d), (c, -d - .12), (0, .16), (-c, d - .12))]
                for x, dz in ((-w + .8, -slope), (0, r.uniform(-.12, .05)), (w - .8, slope))]
        for p, q in zip(rows, rows[1:]):
            for j in range(6):
                bm.faces.new((p[j], p[(j + 1) % 6], q[(j + 1) % 6], q[j]))
        bm.faces.new(rows[0])
        bm.faces.new(rows[-1])
        k.add(bm, "Slat")
    low = top - 6.5 - n * gap - bunch * .55
    k.box((-w + .5, y0 - 1.8, low - 2.2 - abs(crooked)), (w - .5, y0 + 1.8, low - .8 - abs(crooked)), "Slat", bevel=.3, turn=("y", math.degrees(math.atan2(crooked, w)), (0, y0, low)))
    for x in (-w * .72, 0, w * .72):
        k.rod((x, y0, low - 1), (x, y0, top - 4), .10, "Slat", sides=4, bevel=0)
    k.finish(PACKAGE, title="Cedar, a blind", sharp=30)


# ---------------------------------------------------------------- frames that took a hit

def stump(name, seed, top, mirror=False):
    """What stands of a frame whose window is gone, up to about `top`, its two uprights a little higher, with their bars."""
    k = start(name, seed)
    r = np.random.default_rng(seed)
    a, b, slope, wave = r.uniform(12, 60), r.uniform(4, 40), r.uniform(-.09, .09), r.uniform(0, 6, 3)

    def gone_(x, y, z):
        rag = 7 * np.sin(x / 15 + wave[0]) + 4 * np.sin(x / 6.1 + wave[1]) + 3 * np.sin(y / 7 + wave[2])
        return z - (top + slope * (x - 100) + rag + a * np.clip(1 - x / 26, 0, 1) + b * np.clip(1 - (200 - x) / 26, 0, 1) - .25 * (y - 15))

    gone.Broken(seed, [gone_], rough=.8, bars=(12, 62), mirror=mirror, hi=(200, FRONT, top + 82)).put(k, 9000)
    joints(k)
    k.finish(PACKAGE, title="Cedar, what stands of a window frame", sharp=45)


def cracked(name, seed, away, mirror=False, upright=True):
    """A frame that still holds, but pieces of it broke off."""
    k = start(name, seed)
    gone.Broken(seed, away, rough=.7, bars=(10, 40), mirror=mirror).put(k, 13000)
    window(k, mirror, upright)
    joints(k)
    k.finish(PACKAGE, title="Cedar, a cracked window frame", sharp=45)


def shards(name, seed, much, mirror=False):
    """Teeth of glass that stay in the frame when the pane goes, longest in the corners. In the plane of the pane, on the floor."""
    k = start(name, seed)
    r = np.random.default_rng(seed)
    x0, z0, x1, z1 = WINDOW[0] + 3.4, WINDOW[1] + 3.6, WINDOW[2] - 3.4, WINDOW[3] - 3.6
    corners = [np.array(p, float) for p in ((x0, z0), (x1, z0), (x1, z1), (x0, z1))]
    for side in range(4):
        a, b = corners[side], corners[(side + 1) % 4]
        long = np.linalg.norm(b - a)
        along = (b - a) / long
        inward = np.array([-along[1], along[0]])
        at = 0.0
        while at < long - 4:
            end = min(at + float(r.uniform(9, 42)), long)
            near = min(at, long - end) < 12
            if r.random() < much * (1.5 if near else 1.0) * (1.25 if side == 0 else .8):
                reach = float(r.uniform(5, 24) * (1.7 if near else 1.0) * (1.2 if side == 0 else .9))
                peak = r.uniform(.15, .85)
                teeth = sorted([(end - (end - at) * q, reach * h) for q, h in ((r.uniform(.05, .3), r.uniform(.2, .6)), (1 - peak, 1.0), (r.uniform(.7, .95), r.uniform(.15, .7)))], key=lambda p: -p[0])
                q = np.array([a + along * p[0] + inward * (p[1] - .6) for p in [(at, 0), (end, 0)] + teeth])
                if mirror:
                    q = (q * [-1, 1] + [200, 0])[::-1]
                bm = bmesh.new()
                front, back = ([bm.verts.new((x, y, z)) for x, z in q] for y in (-6.4, -7.4))
                bm.faces.new(front[::-1]), bm.faces.new(back)
                for n in range(len(q)):
                    m = (n + 1) % len(q)
                    bm.faces.new((front[n], front[m], back[m], back[n]))
                bm.normal_update()
                bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
                k.add(bm, "Glass", smooth=False)
            at = end + float(r.uniform(0, 14))
    k.finish(PACKAGE, title="Cedar, glass left in a window", sharp=20)


CORNER = [gone.both(gone.plane((176, 15, 296), (.75, .1, .66)), gone.plane((150, 0, 262), (0, 0, 1)))]  # the head broke off at one side
FIELDS = [gone.both(gone.plane((62, 15, 26), (-.6, .25, -.75)), gone.plane((100, 0, 74), (0, 0, -1)))]  # a lower corner went

MODELS = {
    "CedarStumpA": lambda n: stump(n, 41, 34),
    "CedarStumpB": lambda n: stump(n, 42, 52),
    "CedarStumpC": lambda n: stump(n, 43, 68, mirror=True),
    "CedarFrameCrackL": lambda n: cracked(n, 45, CORNER),
    "CedarFrameCrackR": lambda n: cracked(n, 46, FIELDS, mirror=True, upright=False),
    "CedarShardsL": lambda n: shards(n, 47, .7),
    "CedarShardsR": lambda n: shards(n, 48, .42, mirror=True),
    "CedarFrameShut": lambda n: shut(n),
    "CedarFrameL": lambda n: frame(n),
    "CedarFrameR": lambda n: frame(n, mirror=True),
    "CedarCorner": corner,
    "CedarFloorBelow": lambda n: waffle(n, 21),
    "CedarFloorBelowBroken": lambda n: waffle(n, 23, hurt=((2, 1, 5, 4), (5, 5, 7, 7))),
    "CedarFrameHung": lambda n: dangling(n, 31, [gone.both(gone.plane((170, 15, 10), (.8, .1, -.6)), gone.plane((60, 0, 0), (1, 0, 0))), gone.both(gone.plane((186, 15, 300), (.7, -.1, .7)), gone.plane((100, 0, 200), (0, 0, 1)))]),
    "CedarBlindLong": lambda n: blind(n, 88, 11),
    "CedarBlindShort": lambda n: blind(n, 48, 12, crooked=5),
    "CedarBlindUp": lambda n: blind(n, 10, 13),
}

if __name__ == "__main__":
    wanted = sys.argv[1:]
    for name, make in MODELS.items():
        if not wanted or name in wanted:
            make(name)
