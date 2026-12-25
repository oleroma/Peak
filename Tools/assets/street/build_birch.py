"""Builds the outside of Birch, the stepped tower of 1931: buff brick piers that run up without a break, cast reliefs between the windows of
a row, pale stone wherever the tower steps back. Runs in Blender's Python.

    python Tools/assets/street/build_birch.py all      # or names

A tile is 400 wide, half a bay, and one storey high. Its origin lies on the floor at the lower left corner as seen from outside, on the outer
plane of the wall: x along the wall, y out, z up. It covers z -25, the lower edge of the slab, to 335. Two windows, 35 to 185 and 215 to 365,
90 to 300 high. Panes are the game's, at y -14. SkinBirch.h says which piece goes where.

Bricks are 20 long with their joint and three rows are as high as that, so a storey has 54 rows, and all steps of the piers are 10 apart, one
header. Thus every edge gets whole bricks: long and short ones in turn, as a mason lays them.
"""
import math
import pathlib
import random
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import fronts_lib as fronts
import street_lib as street

import bmesh
import mathutils

PACKAGE = "birch"
V = mathutils.Vector
MODELS = {}
LOW, SILL, HEAD, TOP, STOREY = -25.0, 90.0, 300.0, 335.0, 360.0
PANE = -14.0
SKIN = 0.6  # so far ours stand in front of the game's boxes
HEADER, ROW = 10.0, 20.0 / 3
FACE, STEP, SHOULDER = 25.0, 15.0, 5.0  # how far the three steps of a pier stand out
LEFT, RIGHT = 35.0, 215.0  # where the two windows begin
OPEN = 150.0


def model(f):
    MODELS["Birch" + f.__name__] = f
    return f


def look(kit, *slots):
    known = {"Brick": lambda: kit.use("Brick", "brick_wall_13", tile=26 * ROW, tint=[1.72, 1.40, 1.02]),
             "Stone": lambda: kit.use("Stone", "white_plaster_02", tile=190, tint=[2.75, 2.62, 2.32], normal_strength=0.55),
             "Relief": lambda: kit.use("Relief", "white_plaster_02", tile=120, tint=[0.36, 0.23, 0.14], roughness=0.62, metallic=0.35),
             "Frame": lambda: kit.plain("Frame", "#23282a", 0.42, 0.3),
             "Common": lambda: kit.use("Common", "medieval_red_brick", tile=30 * ROW, tint=[0.95, 0.80, 0.70]),
             "Mortar": lambda: kit.use("Mortar", "white_plaster_02", tile=60, tint=[1.35, 1.22, 1.02]),
             "Plaster": lambda: kit.use("Plaster", "white_plaster_02", tile=150, tint=[2.1, 2.0, 1.75], normal_strength=0.4),
             "Glass": lambda: None,
             "Dark": lambda: kit.plain("Dark", "#0b0d0f", 0.18),
             "Glow": lambda: kit.plain("Glow", "#ffdca6", 0.5, glow=(3.2, 2.0, 0.95)),
             "Red": lambda: kit.plain("Red", "#ff5a3c", 0.4, glow=(9.0, 0.8, 0.4)),
             "Copper": lambda: kit.use("Copper", "white_plaster_02", tile=150, tint=[0.62, 0.98, 0.80], roughness=0.8),
             "Cloth": lambda: kit.paint("Cloth", "#d8d2c0", rough=0.9)}
    for s in slots:
        known[s]()
        if s == "Brick":
            kit.slots[s]["aspect"] = 26 * ROW / (20 * HEADER)
    return kit


# ---------------------------------------------------------------- brickwork

def masonry(kit, path, begins, z0=LOW, z1=TOP, first=False, last=False, chamfer=0.45, slot="Brick"):
    """Brickwork along a `path` of points (x, y), from left to right as seen from outside. `begins` says for each piece of the path where in
    the picture it starts, in bricks: a whole number has a joint there in the lowest row, a half one the middle of a brick. `first` and
    `last`: the path goes on beyond its ends."""
    bm = bmesh.new()
    layer = bm.loops.layers.uv.new("UVMap")
    joint = 0.03  # half a joint: none of it shows right at an edge

    def strip(a, b, ua, ub):
        f = bm.faces.new([bm.verts.new((*p, z)) for p, z in ((a, z0), (a, z1), (b, z1), (b, z0))])
        for l, (u, z) in zip(f.loops, ((ua, z0), (ua, z1), (ub, z1), (ub, z0))):
            l[layer].uv = (u / 10, ((z - LOW) / ROW - 0.085) / 26)

    n = len(path) - 1
    way = [(V(b) - V(a)).normalized() for a, b in zip(path, path[1:])]
    for i in range(n):
        a, b, u = V(path[i]), V(path[i + 1]), begins[i]
        end = u + (b - a).length / (2 * HEADER)
        out_a = i > 0 and way[i - 1].x * way[i].y - way[i - 1].y * way[i].x < -0.1  # an edge that sticks out
        out_b = i < n - 1 and way[i].x * way[i + 1].y - way[i].y * way[i + 1].x < -0.1
        ua, ub = u + (0 if i == 0 and first else joint), end - (0 if i == n - 1 and last else joint)
        if out_a:
            a = a + way[i] * chamfer
        if out_b:
            b = b - way[i] * chamfer
        strip(a, b, ua, ub)
        if out_b:
            strip(b, V(path[i + 1]) + way[i + 1] * chamfer, ub, ub + 0.02)
    # Closed above, below and where the path goes on: seen only where the next tile is gone.
    ring = [*path, (path[-1][0], 0.0), (path[0][0], 0.0)] if min(path[0][1], path[-1][1]) > 0 else [(x, max(y, 0.0)) for x, y in path] + [(path[0][0] if path[0][1] > path[-1][1] else path[-1][0], 0.0)]
    ring = [q for q, before in zip(ring, ring[-1:] + ring[:-1]) if math.dist(q, before) > 0.01]
    for z, up in ((z0, False), (z1, True)):
        f = bm.faces.new([bm.verts.new((x, y, z)) for x, y in ring])
        f.normal_update()
        if (f.normal.z > 0) != up:
            f.normal_flip()
        for l in f.loops:
            l[layer].uv = (l.vert.co.x / 200 + 0.013, l.vert.co.y / (26 * ROW) + 0.01)
    for ends, (x, y), side in ((first, path[0], -1), (last, path[-1], 1)):
        if ends:
            f = bm.faces.new([bm.verts.new(q) for q in ((x, 0, z0), (x, y, z0), (x, y, z1), (x, 0, z1))])
            f.normal_update()
            if f.normal.x * side < 0:
                f.normal_flip()
            for l in f.loops:
                l[layer].uv = (l.vert.co.y / 200 + 0.31, ((l.vert.co.z - LOW) / ROW - 0.085) / 26)
    bm.normal_update()
    return street._add_open(kit, bm, slot, uv="keep", smooth=False)


EDGE_L, EDGE_R = LEFT + SKIN, 400 - LEFT - SKIN
BACK = PANE - 0.5
HALF_LEFT = ([(15, FACE), (15, STEP), (25, STEP), (25, SHOULDER), (EDGE_L, SHOULDER), (EDGE_L, BACK)], [5, 6, 7, 8, 9])
HALF_RIGHT = ([(EDGE_R, BACK), (EDGE_R, SHOULDER), (375, SHOULDER), (375, STEP), (385, STEP), (385, FACE)], [-2.48, -1, 0, 1, 2])


COLUMN = 50.0 + SKIN  # at a corner of the tower the game has a column this wide, more than the pier


def pier_left(kit, z0=LOW, z1=TOP, corner=False, column=False):
    """The right half of the pier between two tiles, or the whole one at the corner of the tower, with a notch in its edge. `column`: wide
    enough to hide the column behind it."""
    if corner:
        inner = [(x + COLUMN - EDGE_L if x == EDGE_L else x, y) for x, y in HALF_LEFT[0]] if column else HALF_LEFT[0]
        masonry(kit, [(0, 0), (-15, STEP), (-15, FACE), *inner], [0.5, 2, 3, 5, 6, 7, 8.22 if column else 8, 10 if column else 9], z0, z1)
    else:
        masonry(kit, [(0, FACE), *HALF_LEFT[0]], [3.75, *HALF_LEFT[1]], z0, z1, first=True)


def pier_right(kit, z0=LOW, z1=TOP, corner=False, column=False):
    if corner:
        inner = [(x - COLUMN + EDGE_L if x == EDGE_R else x, y) for x, y in HALF_RIGHT[0]] if column else HALF_RIGHT[0]
        masonry(kit, [*inner, (415, FACE), (415, STEP), (400, 0)], [-3.48 if column else -2.48, -2 if column else -1, 0, 1, 2, 3, 5, 6.5], z0, z1)
    else:
        masonry(kit, [*HALF_RIGHT[0], (400, FACE)], [*HALF_RIGHT[1], 3], z0, z1, last=True)


def pier_middle(kit, z0=LOW, z1=TOP):
    a, b = LEFT + OPEN - SKIN, RIGHT + SKIN
    masonry(kit, [(a, BACK), (a, SHOULDER), (195, SHOULDER), (195, STEP), (205, STEP), (205, SHOULDER), (b, SHOULDER), (b, BACK)], [-0.48, 1, 2, 3, 4, 5, 6], z0, z1)


# ---------------------------------------------------------------- windows

def window(kit, x0):
    """A steel window with two sashes. The upper one stands further out."""
    a, b, top = x0 + SKIN, x0 + OPEN - SKIN, HEAD - SKIN
    for x in (a, b - 3):
        kit.box((x, -20, SILL), (x + 3, -8, top), "Frame", bevel=0.4)
    kit.box((a + 2.9, -19.9, top - 3.4), (b - 2.9, -8.1, top), "Frame", bevel=0.4, grain="x")
    a, b, top, middle = a + 3, b - 3, top - 3.4, (SILL + HEAD) / 2
    for lo, hi, back, front, foot, head in ((middle - 2, top, -16.2, -10.2, 4.2, 3.4), (SILL + 0.6, middle + 2, -19.6, -12.8, 5.6, 4.0)):
        for x in (a, b - 3.2):
            kit.box((x, back, lo), (x + 3.2, front, hi), "Frame", bevel=0.45)
        kit.box((a + 3, back + 0.1, lo), (b - 3, front - 0.1, lo + foot), "Frame", bevel=0.45, grain="x")
        kit.box((a + 3, back + 0.1, hi - head), (b - 3, front - 0.1, hi), "Frame", bevel=0.45, grain="x")
    c = (a + b) / 2  # what one takes hold of from inside: the lock and two lifts
    kit.box((c - 4, -21.6, middle - 0.6), (c + 4, -19, middle + 2.2), "Frame", bevel=0.5)
    kit.box((c - 1, -24.4, middle + 0.2), (c + 5.5, -21, middle + 1.4), "Frame", bevel=0.4)
    for x in (c - 38, c + 38):
        kit.box((x - 4.5, -21.8, SILL + 3.6), (x + 4.5, -19.2, SILL + 5.4), "Frame", bevel=0.5)


def sill(kit, x0):
    """A slab of stone that slopes outwards, with a groove below its nose so that the rain drips off."""
    a, b, y = x0 + 0.2, x0 + OPEN - 0.2, SHOULDER - 0.2
    kit.run([(PANE - 7, SILL + 0.3), (PANE - 7, SILL - 6), (y, SILL - 6), (y, SILL - 0.7)], a, b, "Stone", bevel=0)
    kit.run([(y - 1, SILL - 6), (y + 1.2, SILL - 6), (y + 1.5, SILL - 5.3), (y + 2.3, SILL - 5.3), (y + 2.6, SILL - 6), (y + 5.2, SILL - 5.8), (y + 5.8, SILL - 5.2), (y + 5.9, SILL - 2.2),
             (y + 5.2, SILL - 1.5), (y, SILL - 0.7), (y - 1, SILL - 0.62)], a - 10, b + 10, "Stone", bevel=0)


# ---------------------------------------------------------------- the reliefs

def reed(kit, x, z0, z1, radius=2.2, y=1.0, slot="Relief", sides=6):
    kit.profile([(x + math.cos(math.pi * i / sides) * radius, y + math.sin(math.pi * i / sides) * radius) for i in range(sides + 1)], z0, z1, slot, bevel=0)


def lying(kit, z, x0, x1, radius=2.0, y=1.0, slot="Relief", sides=6):
    kit.run([(y + math.sin(math.pi * i / sides) * radius, z + math.cos(math.pi * i / sides) * radius) for i in range(sides + 1)], x0, x1, slot)


def sheet(kit, x0, z0, x1, z1, y, slot):
    kit.quad([(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)], (0, 1, 0), slot)


REEDS = (4.5, 10.0, 15.5)


def spandrel(kit, x0):
    """The cast panel below a window: upright reeds that go on over and under it, a stepped square between zigzags."""
    x1, c, m = x0 + OPEN, x0 + OPEN / 2, 28.0
    sheet(kit, x0, LOW, x1, SILL - 5, 1.2, "Relief")
    for r in REEDS:
        reed(kit, x0 + r, LOW, SILL - 5.4)
        reed(kit, x1 - r, LOW, SILL - 5.4)
    for z in (LOW + 5, LOW + 10.4, SILL - 16.5, SILL - 11.1):
        lying(kit, z, x0 + 20, x1 - 20)
    kit.frame(c - 36, m - 36, c + 36, m + 36, 0.8, 5.0, 5.0, "Relief", bevel=0.6)
    kit.frame(c - 27, m - 27, c + 27, m + 27, 0.8, 3.4, 4.0, "Relief", bevel=0.5)
    kit.panel(c - 19, m - 19, c + 19, m + 19, 1.2, "Relief", depth=3.0, edge=3.0)
    kit.panel(c - 13, m - 13, c + 13, m + 13, 4.2, "Relief", depth=2.8, edge=12.9)
    for side in (-1, 1):  # zigzags beside it
        for i in range(6):
            z = m - 36 + i * 12
            inner, outer = c + side * 39.5, c + side * 52.5
            kit.profile([(inner, z + 0.6), (outer, z + 6), (inner, z + 11.4)], 0.8, 3.6, "Relief", axis="y", bevel=0.4)


def lintel(kit, x0):
    """Over a window: its head, and the reeds go on."""
    x1, z = x0 + OPEN, HEAD - SKIN
    sheet(kit, x0, z, x1, TOP, 1.2, "Relief")
    kit.run([(BACK, z), (4.2, z), (4.2, z + 3.6), (3.2, z + 4.4), (0.8, z + 4.8), (BACK, z + 4.8)], x0 + 0.2, x1 - 0.2, "Relief", bevel=0)
    for r in REEDS:
        reed(kit, x0 + r, z + 4.4, TOP)
        reed(kit, x1 - r, z + 4.4, TOP)
    for d in (13.0, 18.4, 23.8):
        lying(kit, z + d, x0 + 20, x1 - 20)


def tile(kit, left=False, right=False):
    look(kit, "Brick", "Stone", "Relief")
    pier_left(kit, corner=left, column=left)
    pier_middle(kit)
    pier_right(kit, corner=right, column=right)
    for x in (LEFT, RIGHT):
        spandrel(kit, x)
        sill(kit, x)
        lintel(kit, x)


@model
def Wall(kit):
    """The plain tile."""
    tile(kit)


@model
def WallCornerLeft(kit):
    tile(kit, left=True)


@model
def WallCornerRight(kit):
    tile(kit, right=True)


@model
def Windows(kit):
    """Both windows of a tile."""
    look(kit, "Frame")
    window(kit, LEFT)
    window(kit, RIGHT)


@model
def PierLeft(kit):
    """The piers alone, for tiles with something else between them."""
    pier_left(look(kit, "Brick"))


@model
def PierRight(kit):
    pier_right(look(kit, "Brick"))


@model
def PierCornerLeft(kit):
    pier_left(look(kit, "Brick"), corner=True)


@model
def PierCornerRight(kit):
    pier_right(look(kit, "Brick"), corner=True)


@model
def Blind(kit):
    """Between the piers of a wall without windows: they are bricked up, but the lines go on."""
    look(kit, "Brick", "Stone", "Relief")
    pier_middle(kit)
    for x in (LEFT, RIGHT):
        spandrel(kit, x)
        sill(kit, x)
        lintel(kit, x)
        masonry(kit, [(x + SKIN, 1.6), (x + OPEN - SKIN, 1.6)], [0.5 if x == LEFT else 4], SILL - 1, HEAD, first=True, last=True)


# ---------------------------------------------------------------- doors

DOOR0, DOOR1, DOOR_HIGH = 108.0, 292.0, 242.0  # a little more than DoorWay leaves free


def portal(kit):
    """A door in a frame of pale stone, with steps in it like the tower itself, between two walls of brick."""
    look(kit, "Brick", "Stone", "Relief")
    a, b, over = LEFT + SKIN, 400 - LEFT - SKIN, TOP - 16
    masonry(kit, [(a, SHOULDER), (DOOR0 - 17, SHOULDER)], [4], LOW, TOP, first=True, last=True)
    masonry(kit, [(DOOR1 + 17, SHOULDER), (b, SHOULDER)], [6.25], LOW, TOP, first=True, last=True)
    masonry(kit, [(DOOR0 - 17, SHOULDER), (DOOR1 + 17, SHOULDER)], [2.5], TOP - 18, TOP, first=True, last=True)
    masonry(kit, [(DOOR0 - 17, SHOULDER), (DOOR1 + 17, SHOULDER)], [2.5], LOW, 0, first=True, last=True)
    # Jambs in three steps, and as many over the door.
    for i, (out, wide) in enumerate(((24.0, 8.0), (18.0, 14.0), (12.0, 20.0))):
        high = DOOR_HIGH + wide
        for x0, x1 in ((DOOR0 - wide, DOOR0 - wide + 8.2), (DOOR1 + wide - 8.2, DOOR1 + wide)):
            kit.box((x0, -25.6 if i == 0 else 0, 0), (x1, out, high), "Stone", bevel=0.8)
        kit.box((DOOR0 - wide + 7.8, -25.6 if i == 0 else 0, high - 8.2), (DOOR1 + wide - 7.8, out - 0.1, high), "Stone", bevel=0.8, grain="x")
    kit.box((DOOR0 - 20, 0, DOOR_HIGH + 19), (DOOR1 + 20, 10, over), "Stone", bevel=0.8, grain="x")
    kit.box((DOOR0 - 28, 0, over - 0.2), (DOOR1 + 28, 29, over + 7), "Stone", bevel=1.2, grain="x")
    rosette(kit, 200, DOOR_HIGH + 38, 10, 19)
    for side in (-1, 1):
        for i in range(7):
            kit.box((200 + side * (28 + i * 8) - 2.4, 8, DOOR_HIGH + 22), (200 + side * (28 + i * 8) + 2.4, 12.6, over - 4 - i * 4), "Stone", bevel=0.6)
    kit.box((DOOR0 - 22, -25.6, -2), (DOOR1 + 22, 27, 1.6), "Stone", bevel=0.6, grain="x")  # the threshold


@model
def Door(kit):
    """Onto a terrace or out into the street. One walks through it."""
    portal(kit)


@model
def DoorShut(kit):
    """The same door, and nobody has a key."""
    portal(kit)
    for x0, x1, grip in ((DOOR0, 199.6, 188), (200.4, DOOR1, 212)):
        kit.box((x0, 0.8, 1.8), (x1, 5, DOOR_HIGH), "Relief", bevel=0.6)
        c = (x0 + x1) / 2
        for lo, hi in ((14, 66), (74, 150), (158, 230)):
            kit.frame(x0 + 10, lo, x1 - 10, hi, 4.6, 7.4, 4, "Relief", bevel=0.5)
            m = (lo + hi) / 2
            kit.panel(c - 17, m - 19, c + 17, m + 19, 5, "Relief", depth=2.2, edge=4)
            kit.panel(c - 9, m - 10, c + 9, m + 10, 7.2, "Relief", depth=2.0, edge=8.9)
        kit.rod((grip, 11.5, 92), (grip, 11.5, 128), 1.3, "Relief")
        for z in (95, 125):
            kit.rod((grip, 5, z), (grip, 11.5, z), 1.0, "Relief", sides=8)


# ---------------------------------------------------------------- what the fall left of it

def shard(kit, points, y, thick=0.6, lean=0.0):
    """A piece of glass that still sits in its frame. `lean`: how far its free end hangs out, for each cm away from the first two points."""
    base = (V((*points[0], 0)) + V((*points[1], 0))) / 2
    edge = (V((*points[1], 0)) - V((*points[0], 0))).normalized()
    bm = bmesh.new()
    rows = []
    for d in (-thick / 2, thick / 2):
        row = []
        for x, z in points:
            r = V((x, z, 0)) - base
            row.append(bm.verts.new((x, y + d + (r - edge * r.dot(edge)).length * lean, z)))
        rows.append(row)
    n = len(points)
    for i in range(n):
        bm.faces.new((rows[0][i], rows[0][(i + 1) % n], rows[1][(i + 1) % n], rows[1][i]))
    for row in rows:
        bm.faces.new(row)
    kit.add(bm, "Glass", smooth=False)


def teeth_of_glass(kit, rng, a, b, z0, z1, y, share):
    """What is left of a pane in a frame from (a, z0) to (b, z1): it broke in rays round the spot where it was hit, and most of it fell out. Along
    the lower edge hardly anything stands, that is where one rests a gun."""
    cx, cz = rng.uniform(a + 0.3 * (b - a), b - 0.3 * (b - a)), rng.uniform(z0 + 0.25 * (z1 - z0), z1 - 0.25 * (z1 - z0))

    def rim(t):  # where a ray meets the frame, a little inside its rebate
        d = (math.cos(t), math.sin(t))
        far = min((((b if d[0] > 0 else a) - cx) / d[0]) if abs(d[0]) > 1e-6 else 1e9, (((z1 if d[1] > 0 else z0) - cz) / d[1]) if abs(d[1]) > 1e-6 else 1e9)
        return (cx + d[0] * (far + 0.5), cz + d[1] * (far + 0.5))

    rays, t = [], rng.uniform(0, 0.2)
    while t < math.tau - 0.05:
        rays.append(t)
        t += rng.uniform(0.09, 0.42)
    corners = [(math.atan2(z - cz, x - cx) % math.tau, (x, z)) for x, z in ((a, z0), (b, z0), (b, z1), (a, z1))]
    for t0, t1 in zip(rays, rays[1:] + [rays[0] + math.tau]):
        p0, p1 = rim(t0), rim(t1)
        low = min(p0[1], p1[1]) < z0 + 1
        if rng.random() > (share if not low else share * 0.6):
            continue
        between = [c for at, c in corners if t0 < at < t1 or t0 < at + math.tau < t1]
        m = ((p0[0] + p1[0]) / 2, (p0[1] + p1[1]) / 2)
        reach = rng.choice((0.12, 0.2, 0.3, 0.45, 0.62)) * rng.uniform(0.8, 1.2)
        tip = (m[0] + (cx - m[0]) * reach + rng.uniform(-3, 3), m[1] + (cz - m[1]) * reach + rng.uniform(-3, 3))
        if low:
            tip = (tip[0], min(tip[1], z0 + rng.uniform(1.0, 2.6)))
        side = rng.uniform(0.35, 0.8)
        notch = (p1[0] + (tip[0] - p1[0]) * side + rng.uniform(-1.5, 1.5), p1[1] + (tip[1] - p1[1]) * side + rng.uniform(-1.5, 1.5))
        if low:
            notch = (notch[0], min(notch[1], z0 + 2.0))
        shard(kit, [p0, *between, p1, notch, tip], y + rng.uniform(-0.25, 0.25), lean=rng.uniform(-0.015, 0.03))


def bent_bar(kit, points, wide, deep, slot="Frame"):
    """A bar through `points` (x, y, z), bent where the blast got it: `wide` in the plane of the window, `deep` across it."""
    points = [V(p) for p in points]
    bm = bmesh.new()
    rings = []
    for i, p in enumerate(points):
        d = (points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]).normalized()
        side = V((d.z, 0, -d.x)).normalized()
        out = d.cross(side).normalized()
        rings.append([bm.verts.new(p + side * (wide / 2 * a) + out * (deep / 2 * b)) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
    for a, b in zip(rings, rings[1:]):
        for i in range(4):
            bm.faces.new((a[i], a[(i + 1) % 4], b[(i + 1) % 4], b[i]))
    bm.faces.new(rings[0]); bm.faces.new(rings[-1])
    kit._bevel(bm, 0.4, 1)
    kit.add(bm, slot, grain="x")


def bow(a, b, out, rng, steps=8, twist=0.0):
    """Points from a to b that swing out by `out` (y) in between, not quite evenly."""
    a, b, k = V(a), V(b), rng.uniform(0.35, 0.65)
    points = []
    for i in range(steps + 1):
        t = i / steps
        lift = (t / k) ** 1.6 if t < k else ((1 - t) / (1 - k)) ** 1.6
        points.append(a.lerp(b, t) + V((rng.uniform(-0.4, 0.4), out * lift, twist * lift + rng.uniform(-0.3, 0.3))))
    return points


def shot(kit, seed, kind):
    """A window whose panes are gone. Its corner is at x 0, its sill at 90."""
    look(kit, "Frame", "Glass")
    rng = random.Random(seed)
    a, b, top, middle = SKIN, OPEN - SKIN, HEAD - SKIN, (SILL + HEAD) / 2
    for x, side in ((a + 1.5, -1), (b - 1.5, 1)):
        pushed = rng.uniform(1.5, 5) if kind == 2 and side == 1 else 0.0
        bent_bar(kit, bow((x, -14, SILL), (x, -14, top), pushed, rng), 3, 12) if pushed else kit.box((x - 1.5, -20, SILL), (x + 1.5, -8, top), "Frame", bevel=0.4)
    kit.box((a + 2.9, -19.9, top - 3.4), (b - 2.9, -8.1, top), "Frame", bevel=0.4, grain="x")
    a, b, top = a + 3, b - 3, top - 3.4
    # The lower sash: its foot is always there, the rest not always.
    kit.box((a, -19.5, SILL + 0.6), (b, -12.9, SILL + 5.8), "Frame", bevel=0.45, grain="x")
    lower, upper = kind != 1, True
    if lower:
        for x in (a + 1.6, b - 1.6):
            kit.box((x - 1.6, -19.6, SILL + 0.6), (x + 1.6, -12.8, middle + 2), "Frame", bevel=0.45)
        bent_bar(kit, bow((a + 2, -17.6, middle), (b - 2, -17.6, middle), rng.uniform(5, 11) * (1 if kind == 0 else -0.6), rng, twist=-rng.uniform(1, 6)), 4.2, 4.0)
        teeth_of_glass(kit, rng, a + 3.2, b - 3.2, SILL + 5.8, middle - 2, -15.6, 0.45)
    else:
        for x, high in ((a + 1.6, rng.uniform(14, 40)), (b - 1.6, rng.uniform(30, 80))):
            bent_bar(kit, [(x, -16.2, SILL + 2), (x, -16.2, SILL + high * 0.6), (x + rng.uniform(-1, 1), -16.2 + rng.uniform(2, 6), SILL + high)], 3.2, 6.4)
        teeth_of_glass(kit, rng, a + 3.2, b - 3.2, SILL + 5.8, SILL + 30, -15.6, 0.16)
    if upper:
        if kind == 1:  # it came loose at one end and hangs
            turn = mathutils.Matrix.Rotation(math.radians(-9), 4, "Y")
            pivot = V((b - 4, 0, top - 3))
            q = lambda x, y, z: tuple(turn @ (V((x, y, z)) - pivot) + pivot)
            low = middle + 4
            for p0, p1 in (((a + 6, -13, low), (b - 2, -13, low)), ((a + 6, -13, top - 2), (b - 2, -13, top - 2)), ((a + 6, -13, low), (a + 6, -13, top - 2)), ((b - 2, -13, low), (b - 2, -13, top - 2))):
                bent_bar(kit, [q(*p0), q(*[(u + v) / 2 for u, v in zip(p0, p1)]), q(*p1)], 3.4, 5.6)
            for i in range(9):
                x = a + 12 + i * (b - a - 24) / 8 + rng.uniform(-5, 5)
                h, w = rng.uniform(6, 26), rng.uniform(6, 16)
                pts = [q(x, 0, top - 3), q(x + w, 0, top - 3), q(x + w * rng.uniform(0.3, 0.8), 0, top - 3 - h)]
                shard(kit, [(p[0], p[2]) for p in pts], -13)
        else:
            for x in (a + 1.6, b - 1.6):
                kit.box((x - 1.6, -16.2, middle - 2), (x + 1.6, -10.2, top), "Frame", bevel=0.45)
            kit.box((a + 3, -16.1, top - 3.4), (b - 3, -10.3, top), "Frame", bevel=0.45, grain="x")
            bent_bar(kit, bow((a + 2, -13.2, middle), (b - 2, -13.2, middle), rng.uniform(3, 8) * (1 if kind == 0 else 0.3), rng, twist=-rng.uniform(0, 4)), 4.0, 5.6)
            teeth_of_glass(kit, rng, a + 3.2, b - 3.2, middle + 2, top - 3.4, -13.4, 0.72)


@model
def ShotA(kit):
    shot(kit, 11, 0)


@model
def ShotB(kit):
    shot(kit, 23, 1)


@model
def ShotC(kit):
    shot(kit, 37, 2)


def loose(kit, rng, at, size, slot="Common", turn=(0.0, 0.0, 0.0), broken=0.0):
    """One brick with its middle at `at`. It shows the inside of one brick of the picture, so there is no joint on it. `broken`: how much of
    its right end is missing."""
    lx, ly, lz = (c / 2 for c in size)
    bm = bmesh.new()
    layer = bm.loops.layers.uv.new("UVMap")
    vs = [bm.verts.new((lx * a, ly * b, lz * c)) for c in (-1, 1) for b in (-1, 1) for a in (-1, 1)]
    if broken:
        for v in vs:
            if v.co.x > 0:
                v.co.x = lx - 2 * lx * broken * rng.uniform(0.55, 1.35)
    for f in ((0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)):
        bm.faces.new([vs[i] for i in f])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    kit._bevel(bm, 0.45, 1)
    rows, across = (26, 10) if slot == "Brick" else (30, 8.5)
    m, n = rng.randrange(rows), rng.randrange(int(across))
    for f in bm.faces:
        flat = max(range(3), key=lambda i: abs(f.normal[i]))
        for l in f.loops:
            c = l.vert.co
            u = (c.x / (2 * lx) if flat != 0 else c.y / (4 * ly)) * 0.86
            v = (c.z / (2 * lz) if flat != 2 else c.y / (2 * ly)) * 0.74
            l[layer].uv = ((n + 0.5 + (0.5 if m % 2 else 0) + u) / across, (m + 0.42 + v) / rows)
    turned = mathutils.Matrix.Translation(at) @ mathutils.Euler([math.radians(a) for a in turn]).to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=turned, verts=bm.verts)
    kit.add(bm, slot, uv="keep", smooth=False)


def ragged(rng, lo, hi, long=400.0, step=20.0):
    """A height for every x, up and down between lo and hi like the edge of broken masonry."""
    n = int(long / step) + 2
    at, raw = rng.uniform(0, 1), []
    for _ in range(n):
        at = min(1.0, max(0.0, at + rng.choice((-1, -1, 0, 1, 1)) * rng.uniform(0.15, 0.5)))
        raw.append(at)
    return lambda x: lo + (hi - lo) * raw[min(n - 1, max(0, int(x / step)))]


def heap(kit, rng, x0, x1, wythes, z0, top, rows):
    """The upper rows of a broken wall, brick by brick. `wythes`: (y0, y1, slot, how many rows it is lower) from the room outwards."""
    placed = set()
    for w, (y0, y1, slot, less) in enumerate(wythes):
        for r in range(rows):
            z = z0 + r * ROW
            shift = (0.5 if (r + w) % 2 else 0.0) * 20
            x = x0 - shift
            while x < x1 - 2:
                a, b = max(x, x0), min(x + 20, x1)
                x += 20
                if b - a < 4:
                    continue
                c = (a + b) / 2
                if z + ROW > top(c) - less * ROW + rng.uniform(-2.5, 2.5) or (r > 0 and not any((w, r - 1, k) in placed for k in range(int(a), int(b)))):
                    continue
                placed.update((w, r, k) for k in range(int(a), int(b)))
                last = z + 2 * ROW > top(c) - less * ROW
                gone = rng.random() < 0.3 and last
                kit.box((a + 0.3, y0 + 0.5, z - 0.6), (b - 0.3, y1 - 0.5, z + ROW - (1.4 if last else 0.4)), "Mortar", bevel=0)
                loose(kit, rng, ((a + b) / 2 + (rng.uniform(-1, 1) if last else 0), (y0 + y1) / 2 + (rng.uniform(-0.8, 0.8) if last else 0), z + ROW / 2 + 0.2),
                      (b - a - 0.9, y1 - y0 - 0.5, ROW - 1.0), slot, (rng.uniform(-2, 2), rng.uniform(-3, 3), rng.uniform(-6, 6)) if last else (0, 0, 0), 0.35 if gone else 0.0)


def cut(kit, count, height, bend, rng):
    """Breaks everything added to the kit after the first `count` parts off along a slanting line at `height`, and bends its new rim outwards."""
    for o in kit.parts[""][count:]:
        bm = bmesh.new()
        bm.from_mesh(o.data)
        got = bmesh.ops.bisect_plane(bm, geom=[*bm.verts, *bm.edges, *bm.faces], dist=1e-5, plane_co=(0, 0, height / 100), plane_no=(bend[0], 0, 1), clear_outer=True)
        rim = [e for e in got["geom_cut"] if isinstance(e, bmesh.types.BMEdge)]
        if rim and any(e.is_boundary for e in rim):
            bmesh.ops.edgeloop_fill(bm, edges=[e for e in rim if e.is_boundary])
        bm.to_mesh(o.data)
        bm.free()


def stump(kit, seed, low):
    """What is left of a parapet: never lower than `low`. Behind the cast panels red bricks, towards the room plaster."""
    look(kit, "Brick", "Common", "Mortar", "Plaster", "Relief")
    rng = random.Random(seed)
    rows = int(math.ceil((low - LOW) / ROW))
    base = LOW + (rows - 1) * ROW  # up to here nothing is loose
    peak = ragged(rng, low + 2, low + 24)
    top = lambda x: peak(x) + max(0.0, 1 - min(x, 400 - x) / 40) * 16
    kit.box((0, -25.4, 0), (400, 0.4, base), "Mortar", bevel=0)
    masonry(kit, [(0, 0.5), (400, 0.5)], [0.0], LOW, base, first=True, last=True, slot="Common")
    heap(kit, rng, 0, 400, [(-25.2, -16.8, "Common", 1), (-16.8, -8.4, "Common", 0), (-8.4, 0.2, "Common", 0)], base, top, 7)
    for x0, x1, path, begins in ((0, 35.6, [(0, FACE), *HALF_LEFT[0]], [3.75, *HALF_LEFT[1]]), (364.4, 400, [*HALF_RIGHT[0], (400, FACE)], [*HALF_RIGHT[1], 3]), (184.4, 215.6, None, None)):
        if path:
            masonry(kit, path, begins, LOW, base, first=x0 == 0, last=x0 > 0)
            a, b = (0, 15) if x0 == 0 else (385, 400)
            heap(kit, rng, x0, x1, [(0.4, 5, "Brick", 1)], base, top, 7)
            heap(kit, rng, min(a, x1 - 25), max(b, x0 + 25), [(5, 15, "Brick", 1)], base, top, 7)
            heap(kit, rng, a, b, [(15, 25, "Brick", 2)], base, top, 7)
        else:
            masonry(kit, [(184.4, SHOULDER), (195, SHOULDER), (195, STEP), (205, STEP), (205, SHOULDER), (215.6, SHOULDER)], [1, 2, 3, 4, 5], LOW, base, first=True, last=True)
            heap(kit, rng, 185, 215, [(0.4, 5, "Brick", 1), (5, 15, "Brick", 3)], base, top, 7)
    before = len(kit.parts[""])
    for x in (LEFT, RIGHT):
        spandrel(kit, x)
    cut(kit, before, base - 4 + rng.uniform(-3, 3), (rng.uniform(-0.05, 0.05), 0), rng)
    # Plaster on the side of the room, broken off a little lower than the bricks.
    edge = ragged(rng, base - 12, low + 1, step=7)
    line = [(x, edge(x) + rng.uniform(-1.5, 1.5)) for x in [i * 400 / 60 for i in range(61)]]
    kit.profile([(0, 0.3), (400, 0.3), *reversed(line)], -26.6, -25.3, "Plaster", axis="y", bevel=0)
    for i in range(9):  # what fell to this side
        loose(kit, rng, (rng.uniform(20, 380), rng.uniform(-62, -33), 3.2), (rng.uniform(11, 19), 8.6, 5.7), "Common" if rng.random() < 0.7 else "Brick",
              (rng.uniform(-4, 4), rng.uniform(-3, 3), rng.uniform(0, 180)), 0.4 if rng.random() < 0.5 else 0.0)


@model
def StumpLow(kit):
    """For a rest of a parapet up to 38 high."""
    stump(kit, 5, 38)


@model
def StumpMid(kit):
    stump(kit, 17, 57)


@model
def StumpHigh(kit):
    stump(kit, 29, 75)


# ---------------------------------------------------------------- the edges of a hole in the wall
# Not finished, and neither exported nor placed by SkinBirch.h yet: meant for the tiles beside, below and above one that is Torn.
WYTHES = ((-25.2, -16.8, "Common", 35), (-16.8, -8.4, "Common", 35), (-8.4, 0.3, "Common", 35), (0.3, 5, "Brick", 35), (5, 15, "Brick", 25), (15, 25, "Brick", 15))


def torn_side(kit, seed, side):
    """The end of a wall beside a hole: half a pier, broken off row by row. `side` 1: it stands at x 0 and reaches to the right, -1: at 400 and to
    the left. It never reaches further than the pier did."""
    look(kit, "Brick", "Common", "Mortar")
    rng = random.Random(seed)
    reach = ragged(rng, 0, 38, long=STOREY, step=22)
    put = (lambda x: x) if side > 0 else (lambda x: 400 - x)
    for r in range(54):
        z = LOW + r * ROW
        for w, (y0, y1, slot, most) in enumerate(WYTHES):
            long = min(most, reach(z - LOW) + rng.uniform(-7, 5) - (4 if w in (0, 5) else 0))
            n = 1 if (r + w) % 2 else 2  # a header first, then a stretcher, and the other way round in the next row
            x = -2.0
            while long - x > 5:
                wide = min(10.0 * n, long - x if long - x < 13 else 10.0 * n)
                end = x + wide
                last = end + 6 > long
                n = 2
                a, b = sorted((put(x), put(end)))
                kit.box((a, y0 + 0.6, z - 0.5), (b, y1 - 0.6, z + ROW - 0.3), "Mortar", bevel=0)
                if y1 - y0 > 6 or not last:
                    loose(kit, rng, ((a + b) / 2, (y0 + y1) / 2, z + ROW / 2), (wide - 0.8, y1 - y0 - 0.2, ROW - 0.9), slot,
                          (rng.uniform(-2, 2), rng.uniform(-2, 2), rng.uniform(-4, 4)) if last else (0, 0, 0))
                x = end


@model
def BreakLeft(kit):
    """What still sticks to the wall on the left of a hole."""
    torn_side(kit, 7, 1)


@model
def BreakRight(kit):
    torn_side(kit, 19, -1)


@model
def BreakBelow(kit):
    """On top of the wall below a hole, along the edge of its floor: a crest of broken bricks."""
    look(kit, "Brick", "Common", "Mortar")
    rng = random.Random(41)
    top = ragged(rng, LOW - 2, 12, step=24)
    kit.box((0, 0.6, LOW - 1), (400, 6, LOW + 1.5), "Mortar", bevel=0)
    heap(kit, rng, 0, 400, [(0.4, 8.6, "Common", 0)], LOW, top, 7)
    for a, b in ((0, 15), (385, 400)):
        heap(kit, rng, a, b, [(5, 15, "Brick", 0), (15, 25, "Brick", 1)], LOW, top, 7)
    for a, b in ((15, 25), (375, 385), (195, 205)):
        heap(kit, rng, a, b, [(5, 15, "Brick", 1)], LOW, top, 7)


@model
def BreakAbove(kit):
    """Under the wall above a hole: the bent steel it stands on, with mortar and a few bricks that still stick to it."""
    look(kit, "Brick", "Common", "Mortar")
    kit.use("Rust", "rusty_metal_02", tile=130, tint=[0.62, 0.52, 0.46])
    rng = random.Random(53)
    n = 24
    sag = ragged(rng, 0, 1.0, step=70)
    line = [(400 * i / n, -2.6 * sag(400 * i / n) * math.sin(math.pi * i / n) ** 0.5 - (5.5 if 8 < i < 12 else 0)) for i in range(n + 1)]
    for (x0, d0), (x1, d1) in zip(line, line[1:]):  # an angle iron along the edge of the slab
        for y0, y1, lo, hi in ((0.4, 17, -1.2, 0.0), (0.4, 1.6, -9.0, -1.2)):
            bm = bmesh.new()
            vs = [bm.verts.new((x, y, TOP + d + z)) for x, d in ((x0, d0), (x1, d1)) for y in (y0, y1) for z in (lo, hi)]
            for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)):
                bm.faces.new([vs[i] for i in f])
            kit.add(bm, "Rust", grain="x", smooth=False)
    for x0, x1, y1, how in ((0, 15, 25, 0.8), (15, 25, 15, 0.7), (195, 205, 15, 0.8), (375, 385, 15, 0.7), (385, 400, 25, 0.8), (40, 180, 6, 0.35), (220, 360, 6, 0.35)):
        x = x0
        while x < x1 - 3:
            wide = min(rng.choice((10, 20)), x1 - x)
            deep = rng.randint(1, 3) if how > 0.5 else 1
            for r in range(deep):
                if rng.random() < how / (1 + 0.6 * r):
                    y0 = max(0.6, y1 - 10)
                    kit.box((x + 0.3, y0 + 0.4, TOP - (r + 1) * ROW), (x + wide - 0.3, y1 - 0.4, TOP - r * ROW + 0.3), "Mortar", bevel=0.4)
                    loose(kit, rng, (x + wide / 2, (y0 + y1) / 2, TOP - (r + 0.5) * ROW - 0.4), (wide - 0.8, max(4, y1 - y0 - 0.3), ROW - 1), "Brick" if how > 0.5 else "Common", (rng.uniform(-3, 3), rng.uniform(-3, 3), rng.uniform(-3, 3)))
                else:
                    break
            x += wide


# ---------------------------------------------------------------- where the tower steps back

RIM = STOREY + 105.0  # the upper edge of the wall round a roof


def mitred(kit, outline, slot, left=False, right=False, x0=0.0, x1=400.0, grain="x"):
    """A moulding along the whole tile. `outline`: closed, points (y, z). At a corner of the tower it runs on to the plane that halves it."""
    bm = bmesh.new()
    a = [bm.verts.new((x0 - (y if left else 0), y, z)) for y, z in outline]
    b = [bm.verts.new((x1 + (y if right else 0), y, z)) for y, z in outline]
    n = len(outline)
    area = sum(outline[i][0] * outline[(i + 1) % n][1] - outline[(i + 1) % n][0] * outline[i][1] for i in range(n))
    for i in range(n):
        j = (i + 1) % n
        f = bm.faces.new((a[i], b[i], b[j], a[j]))
        f.normal_update()
        along = V((0, outline[j][0] - outline[i][0], outline[j][1] - outline[i][1]))
        out = V((0, along.z, -along.y)) * (1 if area > 0 else -1)
        if f.normal.dot(out) < 0:
            f.normal_flip()
    return street._add_open(kit, bm, slot, smooth=False, grain=grain)


def rosette(kit, x, z, y, radius, slot="Stone", petals=12):
    kit.lathe((x, y, z), [(radius, 0), (radius, 1.8), (radius - 2, 2.6), (radius - 4.5, 2.6), (radius - 5.5, 0.6), (0, 0.6)], slot, sides=28, axis="y")
    for i in range(petals):
        t = math.tau * i / petals
        far, near, wide = radius - 7, 5.0, 2.6
        d, s = (math.sin(t), math.cos(t)), (math.cos(t), -math.sin(t))
        kit.profile([(x + d[0] * near - s[0] * 0.8, z + d[1] * near - s[1] * 0.8), (x + d[0] * far * 0.75 - s[0] * wide, z + d[1] * far * 0.75 - s[1] * wide), (x + d[0] * far, z + d[1] * far),
                     (x + d[0] * far * 0.75 + s[0] * wide, z + d[1] * far * 0.75 + s[1] * wide), (x + d[0] * near + s[0] * 0.8, z + d[1] * near + s[1] * 0.8)], y, y + 2.4, slot, axis="y", bevel=0.5)
    kit.lathe((x, y, z), [(5.5, 0), (5.5, 2.4), (3.5, 3.8), (0, 4.4)], slot, sides=16, axis="y")


def band(kit, left=False, right=False):
    """Stone round the edge of a terrace: over the last windows, as high as the wall round it, with a coping."""
    look(kit, "Stone", "Brick")
    low, face = HEAD + 14, 27.5
    mitred(kit, [(SKIN, low), (face, low), (face, low + 9), (face - 1.6, low + 11), (face - 1.6, RIM - 21), (face + 1.0, RIM - 18), (face + 1.0, RIM - 12), (face + 4, RIM - 8.6), (face + 6, RIM - 8.2),
                 (face + 6.4, RIM - 1.6), (face + 5.6, RIM - 0.6), (2, RIM + 0.9), (-22, RIM + 0.4), (-24.4, RIM - 0.4), (-25, RIM - 1.4), (-25, RIM - 7.5), (-21.6, RIM - 8.4), (-20.6, RIM - 9.5), (-20.6, STOREY - 4)], "Stone", left, right)
    y = face - 1.7
    mid = (low + RIM) / 2 - 3
    half = (RIM - low) / 2 - 19
    for x in (0.0, 200.0, 400.0):  # flutes over the piers
        for i in range(-3, 4):
            at = x + i * 9.5
            if (0 < at < 400) or (left and at <= 0 and x == 0) or (right and at >= 400 and x == 400):
                kit.box((at - 3.1, y - 1, mid - half), (at + 3.1, y + 2.3, mid + half), "Stone", bevel=0.9)
        if x in (0.0, 400.0) and not (left and x == 0) and not (right and x == 400):
            side = 1 if x == 0 else -1
            kit.box((min(x, x + side * 3.1), y - 1, mid - half), (max(x, x + side * 3.1), y + 2.3, mid + half), "Stone", bevel=0)
    for x in (LEFT + OPEN / 2, RIGHT + OPEN / 2):
        rosette(kit, x, mid, y, 27)
        for side in (-1, 1):
            for i in range(3):
                kit.box((x + side * (39 + i * 6) - 1.6, y - 1, mid - half + 6 + i * 6), (x + side * (39 + i * 6) + 1.6, y + 1.8, mid + half - 6 - i * 6), "Stone", bevel=0.6)
    # The piers end in stepped stones below it.
    for x, a, b in ((0.0, -15, 15), (200.0, -5, 5), (400.0, -15, 15)):
        big, ends = x != 200.0, (0.0 if not left else -26.2, 400.0 if not right else 426.2)
        for more, front, down in ((0.9, FACE if big else STEP, 52 if big else 40), (10.9, STEP if big else SHOULDER, 30 if big else 24)):
            kit.box((max(x + a - more, ends[0]), 2, low - down), (min(x + b + more, ends[1]), front + 1.4, low + 2), "Stone", bevel=0.8)


@model
def Band(kit):
    band(kit)


@model
def BandCornerLeft(kit):
    band(kit, left=True)


@model
def BandCornerRight(kit):
    band(kit, right=True)


# ---------------------------------------------------------------- the crown

def stone_box(kit, lo, hi, bevel=1.5, slot="Stone"):
    kit.box(lo, hi, slot, bevel=bevel)


def crown_wall(kit, length, z0, z1, fins, turn, face, lift):
    """One wall of a tier of the crown, from the middle axis of the tower to its corner: upright fins of stone, and between them tall slots with
    a grille. `face`: how far it is from the middle. `turn` True builds the wall that looks along x. `lift`: how much higher the fins get
    towards the middle."""
    at = (lambda u, v, z: (-400 + v, -400 + u, z)) if turn else (lambda u, v, z: (-400 + u, -400 + v, z))

    def block(u0, u1, v0, v1, lo, hi, slot="Stone", bevel=1.5):
        a, b = at(u0, v0, lo), at(u1, v1, hi)
        kit.box(tuple(min(p, q) for p, q in zip(a, b)), tuple(max(p, q) for p, q in zip(a, b)), slot, bevel=bevel)

    step = length / fins
    wide = step * 0.36
    block(0, length, face - 46, face - 40, z0, z1 - 30, "Dark", 0)
    block(0, length, face - 40, face, z0, z0 + 46)
    block(0, length, face - 40, face, z1 - 62, z1)
    block(0, length, face - 40, face + 5, z1 - 14, z1 + 4)
    for i in range(fins + 1):
        c = i * step
        a, b = max(c - wide / 2, 0), min(c + wide / 2, length)
        top = z1 + 22 + lift * (1 - i / fins) + (18 if i == fins else 0)
        block(a, b, face - 40, face + 16, z0, top)
        block(max(c - wide * 0.28, 0), min(c + wide * 0.28, length), face - 34, face + 24, z0, top - 46)
        block(max(c - wide * 0.3, 0), min(c + wide * 0.3, length), face - 34, face + 9, top - 2, top + 26)
    rows = max(2, round((z1 - z0 - 108) / 62))
    high = (z1 - z0 - 108) / rows
    for i in range(fins):
        a, b = i * step + wide / 2 - 1, (i + 1) * step - wide / 2 + 1
        for k in range(rows + 1):  # a grille: small square holes, as if it were lace
            z = z0 + 46 + k * high
            block(a, b, face - 30, face - 12, z - 7, z + 7, bevel=0.8)
        m = (a + b) / 2
        block(m - 5, m + 5, face - 31, face - 10, z0 + 40, z1 - 58, bevel=0.8)


@model
def Crown(kit):
    """A quarter of what stands on the highest roof: three tiers of pale stone like lace, for the bay whose edges towards +x and +y are open.
    Its origin is the middle of the bay on the slab, the axis of the tower stands at -400, -400."""
    look(kit, "Stone", "Dark", "Copper", "Relief", "Glow")
    tiers = ((670, 0, 640, 6, 70), (470, 640, 1090, 4, 60), (280, 1090, 1480, 3, 50))
    for size, z0, z1, fins, lift in tiers:
        crown_wall(kit, size, z0, z1, fins, False, size, lift)
        crown_wall(kit, size, z0, z1, fins, True, size, lift)
        kit.box((-400, -400, z1 - 40), (-400 + size - 20, -400 + size - 20, z1 - 6), "Stone", bevel=0)
        # The corner is cut into steps, like everything on this tower.
        for d, more in ((0, 0), (26, 34)):
            kit.box((-400 + size - 44, -400 + size - 44, z0), (-400 + size + 14 - d, -400 + size + 14 - d, z1 + 30 + more), "Stone", bevel=1.5)
        # The light behind the grille.
        for side in (0, 1):
            a, b = (-400, -400 + size - 45.5), (-400 + size - 50, -400 + size - 45)
            lo, hi = ((a[0], a[1], z0 + 60), (b[0], b[1], z1 - 70)) if side == 0 else ((a[1], a[0], z0 + 60), (b[1], b[0], z1 - 70))
            points = [(lo[0], hi[1] + 5.4, lo[2]), (hi[0], hi[1] + 5.4, lo[2]), (hi[0], hi[1] + 5.4, hi[2]), (lo[0], hi[1] + 5.4, hi[2])] if side == 0 else \
                     [(hi[0] + 5.4, lo[1], lo[2]), (hi[0] + 5.4, hi[1], lo[2]), (hi[0] + 5.4, hi[1], hi[2]), (hi[0] + 5.4, lo[1], hi[2])]
            kit.quad(points, (0, 1, 0) if side == 0 else (1, 0, 0), "Glow", node="Lamps")
    z = 1480
    for size, high in ((236, 70), (190, 90), (140, 110), (92, 120), (54, 120)):  # a roof of green copper in steps
        kit.box((-400, -400, z - 4), (-400 + size, -400 + size, z + high), "Copper", bevel=2.5)
        kit.box((-400, -400, z + high - 9), (-400 + size + 5, -400 + size + 5, z + high + 2), "Copper", bevel=1.5)
        z += high


@model
def Mast(kit):
    """On the tip of the crown, with a red light for aeroplanes. Its origin is the axis of the tower on the slab of the highest roof."""
    look(kit, "Relief", "Red")
    z = 1980.0
    for radius, high in ((34, 70), (24, 120), (15, 330), (9, 360), (4.5, 300)):
        kit.lathe((0, 0, z), [(0, 0), (radius, 0), (radius, high - 8), (radius * 0.8, high), (0, high)], "Relief", sides=16)
        kit.lathe((0, 0, z + high - 14), [(radius + 4, 0), (radius + 4, 7), (radius, 11), (0, 11)], "Relief", sides=16)
        z += high
    for q in range(4):
        t = math.pi / 4 + q * math.pi / 2
        kit.rod((math.cos(t) * 46, math.sin(t) * 46, 1975), (math.cos(t) * 13, math.sin(t) * 13, 2440), 3.2, "Relief", sides=8)
    kit.lathe((0, 0, z), [(0, 0), (9, 0), (10, 6), (10, 18), (6, 25), (0, 27)], "Red", sides=14, node="Lamps")


# ---------------------------------------------------------------- behind the panes

@model
def Shade(kit):
    """A roller blind, 100 long, to be stretched. It hangs from z 0 behind the window whose left edge is at x 0."""
    look(kit, "Cloth", "Frame")
    n, bm = 26, bmesh.new()
    rows = []
    for z in (0.0, -30.0, -65.0, -98.8):
        rows.append([bm.verts.new((-3 + 156 * i / n, -27 + math.sin(i * 0.9 + z * 0.02) * 0.35 * (-z / 100) + math.sin(i * 0.23) * 0.5, z)) for i in range(n + 1)])
    for back in (False, True):
        for a, b in zip(rows, rows[1:]):
            for i in range(n):
                q = (a[i], a[i + 1], b[i + 1], b[i])
                f = bm.faces.new([bm.verts.new(v.co + V((0, -0.25 if back else 0.0, 0))) for v in q])
                f.normal_update()
                if (f.normal.y < 0) != back:
                    f.normal_flip()
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    street._add_open(kit, bm, "Cloth", smooth=False)
    kit.box((-3, -27.9, -100), (153, -26.1, -97.4), "Cloth", bevel=0.5, grain="x")
    kit.rod((-4, -28.6, 0.5), (154, -28.6, 0.5), 2.2, "Cloth", sides=10)


# ---------------------------------------------------------------- terraces

@model
def Deck(kit):
    """The floor of a terrace, 8 x 8 m: quarry tiles with a joint every 4 m, a shade above the slab."""
    kit.use("Tiles", "floor_tiles_08", tile=400 / 3, tint=[0.95, 0.84, 0.76])
    look(kit, "Mortar")
    kit.quad([(-400, -400, 0.35), (400, -400, 0.35), (400, 400, 0.35), (-400, 400, 0.35)], (0, 0, 1), "Mortar")
    for x in (-400, 0):
        for y in (-400, 0):
            kit.quad([(x + 1, y + 1, 0.7), (x + 399, y + 1, 0.7), (x + 399, y + 399, 0.7), (x + 1, y + 399, 0.7)], (0, 0, 1), "Tiles")


def build(name):
    kit = fronts.Kit(name, seed=sum(map(ord, name)))
    MODELS[name](kit)
    return kit.finish(PACKAGE, title="Birch " + name[5:])


if __name__ == "__main__":
    asked = sys.argv[1:]
    if not asked:
        print(*MODELS, sep="\n")
    for name in MODELS:
        if "all" in asked or name in asked or name[5:] in asked:
            build(name)
