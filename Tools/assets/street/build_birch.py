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
             "Stone": lambda: kit.use("Stone", "white_plaster_02", tile=190, tint=[2.3, 2.15, 1.85], normal_strength=0.55),
             "Relief": lambda: kit.use("Relief", "white_plaster_02", tile=120, tint=[0.36, 0.23, 0.14], roughness=0.62, metallic=0.35),
             "Frame": lambda: kit.plain("Frame", "#23282a", 0.42, 0.3)}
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
    marks = lambda c: None
    bm.normal_update()
    return street._add_open(kit, bm, slot, uv="keep", smooth=False)


EDGE_L, EDGE_R = LEFT + SKIN, 400 - LEFT - SKIN
BACK = PANE - 0.5
HALF_LEFT = ([(15, FACE), (15, STEP), (25, STEP), (25, SHOULDER), (EDGE_L, SHOULDER), (EDGE_L, BACK)], [5, 6, 7, 8, 9])
HALF_RIGHT = ([(EDGE_R, BACK), (EDGE_R, SHOULDER), (375, SHOULDER), (375, STEP), (385, STEP), (385, FACE)], [-2.48, -1, 0, 1, 2])


def pier_left(kit, z0=LOW, z1=TOP, corner=False):
    """The right half of the pier between two tiles, or the whole one at the corner of the tower, with a notch in its edge."""
    if corner:
        masonry(kit, [(-15, STEP), (-15, FACE), *HALF_LEFT[0]], [2, 3, *HALF_LEFT[1]], z0, z1)
    else:
        masonry(kit, [(0, FACE), *HALF_LEFT[0]], [3.75, *HALF_LEFT[1]], z0, z1, first=True)


def pier_right(kit, z0=LOW, z1=TOP, corner=False):
    if corner:
        masonry(kit, [*HALF_RIGHT[0], (415, FACE), (415, STEP)], [*HALF_RIGHT[1], 3, 5], z0, z1)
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
    look(kit, "Brick", "Stone", "Relief", "Frame")
    pier_left(kit, corner=left)
    pier_middle(kit)
    pier_right(kit, corner=right)
    for x in (LEFT, RIGHT):
        spandrel(kit, x)
        sill(kit, x)
        window(kit, x)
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
