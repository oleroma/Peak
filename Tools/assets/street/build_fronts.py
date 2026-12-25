"""The walls of the houses that line the streets: bays, tops and windows of eight kinds of New York houses. Runs in Blender's Python:

    /opt/bl/bin/python -I Tools/assets/street/build_fronts.py              # lists the models
    /opt/bl/bin/python -I Tools/assets/street/build_fronts.py Tenement     # builds those whose names begin so
    /opt/bl/bin/python -I Tools/assets/street/build_fronts.py all

Source/Peak/Core/Fronts.h puts them together. Each kind of house has a bay (one window wide, one storey high) that repeats across and
up, a top that ends at the roof line, and things that stand at the ends or in the middle. Shops and doors below them come from
build_fronts_shops.py, fire escapes and roofs from build_fronts_roofs.py. Origin of each: bottom middle, on the wall plane.
"""
import math
import pathlib
import sys

sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent)]
import fronts_lib as fronts
from fronts_lib import BRICK as B, ROW as R, arc_points

import bmesh

street, lib = fronts.street, fronts.lib
PACKAGE = "fronts"
MODELS = {}
PANE = -8.0  # the casing of a window begins this far behind the wall


def model(function):
    MODELS["Front" + function.__name__] = function
    return function


def ends(kit, half, high, slot, low=0.0, y1=0.0):
    """Closes the wall at both sides, for where the house next door is lower."""
    for side in (-1, 1):
        x = side * half
        kit.quad([(x, -30, low), (x, y1, low), (x, y1, high), (x, -30, high)], (side, 0, 0), slot)


# ---------------------------------------------------------------- windows


def frame_paint(kit, colour="#dcdad4", tinted=True):
    kit.paint("Frame", colour, rough=0.42)
    if not tinted:  # where the wall of the same model takes a colour from the game
        kit.slots["Frame"]["factors"].pop("tinted")
    return kit


@model
def Sash(kit, open_by=0.0, grid=(1, 1), upper=None):
    """91.4 wide and 25 rows high, two sashes, painted wood."""
    frame_paint(kit)
    kit.sash(-B * 2.25, 0, B * 2.25, 25 * R, PANE, grid=grid, upper_grid=upper, open_by=open_by)


@model
def SashOpen(kit):
    Sash(kit, open_by=34)


@model
def SashSix(kit):
    Sash(kit, grid=(3, 2))


@model
def SashTwo(kit):
    Sash(kit, grid=(2, 1))


@model
def SashArch(kit):
    """101.6 wide with a low arch: 22 rows to where the arch springs, 18 cm of arch."""
    frame_paint(kit)
    kit.sash(-B * 2.5, 0, B * 2.5, 22 * R, PANE, grid=(2, 1), rise=18)


@model
def SashTall(kit):
    """111.8 wide and 218 high, for the high rooms of an old town house."""
    frame_paint(kit)
    kit.sash(-B * 2.75, 0, B * 2.75, 218, PANE, grid=(2, 1), casing=7)


# ---------------------------------------------------------------- 0: tenement of red brick


T_W, T_H = 9 * B, 45 * R  # 182.88 x 304.8


def tenement(kit, picture="medieval_red_brick"):
    kit.brick("Brick", picture, tinted=True)
    kit.plain("Stone", "#9a9184", 0.8)
    return kit


def tenement_wall(kit, high=T_H, hole=(11, 36)):
    kit.wall(-T_W / 2, 0, T_W / 2, high, [(-B * 2.25, hole[0] * R, B * 2.25, hole[1] * R)], "Brick", depth=18)
    ends(kit, T_W / 2, high, "Brick")


def stone_sill(kit, half, z, out=6.0, high=11.0, slot="Stone", x=0.0):
    """Its top slopes so that rain runs off."""
    kit.run([(-17, z - high), (out, z - high), (out, z - 2.2), (out - 1, z - 1.2), (-8, z + 0.4), (-17, z + 0.4)], x - half, x + half, slot, bevel=0.5)


@model
def TenementBay(kit):
    """Stone sill, a lintel with ears and a small cap, two courses of brick that stand out at each floor."""
    tenement(kit)
    tenement_wall(kit)
    stone_sill(kit, B * 2.8, 11 * R)
    z = 36 * R
    kit.box((-B * 2.85, -14, z), (B * 2.85, 3.5, z + 3 * R), "Stone", bevel=0.6)
    cap = z + 3 * R
    kit.run([(-2, cap), (5, cap), (6, cap + 2), (9.5, cap + 4.5), (10, cap + 5), (10, cap + 8), (-2, cap + 9.5)], -B * 3.05, B * 3.05, "Stone", bevel=0.25)
    for side in (-1, 1):  # ears that carry the cap
        x = side * B * 2.62
        kit.box((x - 5, 0, z - 9), (x + 5, 6, cap), "Stone", bevel=0.8)
    kit.box((-7, 0, z + 2), (7, 6.5, cap), "Stone", bevel=0.8)


@model
def TenementBayArch(kit):
    """The same wall with a flat arch of bricks on end, a tall keystone and a field of patterned brick under the window."""
    tenement(kit)
    tenement_wall(kit)
    stone_sill(kit, B * 2.7, 11 * R)
    kit.arch(-B * 2.3, B * 2.3, 36 * R, 0, 3.6 * R, -4, 1.4, "Brick", stones=17, key=0, stand=True)
    kit.box((-8, -3, 36 * R - 2), (8, 7, 36 * R + 4.4 * R), "Stone", bevel=0.9)
    for side in (-1, 1):
        kit.box((side * B * 2.62 - 6, -3, 36 * R), (side * B * 2.62 + 6, 4.5, 36 * R + 3.6 * R), "Stone", bevel=0.8)
    for row in (2, 8):
        kit.box((-B * 2.25, -3, row * R), (B * 2.25, 2.4, (row + 1) * R), "Brick", bevel=0.4)
    for side in (-1, 1):
        kit.box((side * B * 2.0 - B / 4, -3, 3 * R), (side * B * 2.0 + B / 4, 2.4, 8 * R), "Brick", bevel=0.4)


@model
def TenementBand(kit):
    """A stone band that marks the first floor and the last."""
    tenement(kit)
    kit.run([(-3, -9), (3.5, -9), (4.5, -6), (9, -2), (10, -1), (10, 3), (5, 5), (-3, 6)], -T_W / 2, T_W / 2, "Stone", bevel=0.3)


def console(kit, x, wide, z0, z1, out, slot, belly=0.45, **more):
    """A scrolled bracket: thin at its foot, far out under the corona."""
    high = z1 - z0
    points = [(0, z0), (out * 0.16, z0), (out * 0.24, z0 + high * 0.05), (out * 0.26, z0 + high * 0.14), (out * 0.20, z0 + high * 0.24),
              (out * 0.24, z0 + high * 0.36), (out * belly, z0 + high * 0.52), (out * 0.72, z0 + high * 0.66), (out * 0.94, z0 + high * 0.76), (out, z0 + high * 0.86), (out, z1), (0, z1)]
    kit.profile([(y, z) for y, z in points], x - wide / 2, x + wide / 2, slot, axis="x", bevel=0.8, grain="z", **more)
    kit.profile([(y * 1.0 + 1.2, z) for y, z in points[1:10]] + [(out * 0.5, z0 + high * 0.82), (out * 0.15, z0 + high * 0.5)], x - wide * 0.22, x + wide * 0.22, slot, axis="x", bevel=0.5, grain="z")


def corona_line(z, out, high=34.0, back=-3.0):
    return [(back, z), (out - 8, z), (out - 8, z - 2.5), (out - 5, z - 2.5), (out - 5, z + high * 0.32), (out - 1, z + high * 0.36), (out + 1.5, z + high * 0.5),
            (out + 7, z + high * 0.72), (out + 10, z + high * 0.8), (out + 10, z + high), (out - 6, z + high + 2), (back, z + high + 9)]


def corona(kit, x0, x1, z, out, slot, high=34.0):
    """The upper part of a cornice: soffit, face, a curved gutter mould and a sloping top."""
    kit.run(corona_line(z, out, high), x0, x1, slot, bevel=0.3)


def block_line(y0, y1, z0, z1):
    return [(y0, z0), (y1, z0), (y1, z1), (y0, z1)]


def corner(kit, lines, side, slot):
    """Goes on where a moulding ends, up to the plane that halves a corner of 90 degrees. The game stretches it along x for
    other corners. `side` 1 is the right end. `lines` are outlines (y, z) as `run` takes them, counter-clockwise or not."""
    for line in lines:
        area = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(line, line[1:] + line[:1]))
        ring = line if (area > 0) == (side > 0) else list(reversed(line))
        bm = bmesh.new()
        near = [bm.verts.new((0, y, z)) for y, z in ring]
        far = [bm.verts.new((side * max(y, 0.0), y, z)) for y, z in ring]
        for i in range(len(ring)):
            j = (i + 1) % len(ring)
            if max(ring[i][0], ring[j][0]) > 0.01:
                points = [near[i], near[j]] + ([far[j]] if ring[j][0] > 0.01 else []) + ([far[i]] if ring[i][0] > 0.01 else [])
                bm.faces.new(points)
        street._add_open(kit, bm, slot, smooth=False, grain="x")


T_TOP = 20 * R  # 135.5
T_FOOT = [(-2, 0), (5, 0), (5, 5), (7, 6), (7, 11), (11, 14), (11, 17), (3, 18), (-2, 18)]
T_BED = [(-2, 76), (7, 76), (7, 80), (12, 84), (12, 93), (-2, 93)]


@model
def TenementTop(kit):
    """The cornice of pressed metal: architrave, frieze with fields, dentils, two brackets to a bay, a deep corona."""
    kit.brick("Brick", "medieval_red_brick")
    kit.paint("Metal", "#cfcac0", rough=0.5)
    w = T_W / 2
    kit.box((-w, -30, 0), (w, 0, T_TOP), "Brick", bevel=0)
    kit.run(T_FOOT, -w, w, "Metal", bevel=0.25)
    kit.box((-w, -2, 17), (w, 4, 84), "Metal", bevel=0)
    for x in (-w / 2, w / 2):
        console(kit, x, 15, 22, 93, 60, "Metal")
        kit.box((x - 10, 3, 84), (x + 10, 66, 93), "Metal", bevel=0.6)
    half = w / 2 - 14  # fields between the brackets, those at the sides run on in the next bay
    kit.panel(-half, 28, half, 70, 4, "Metal", depth=2.6, edge=4)
    kit.lathe((0, 5.5, 49), [(0, 5), (4, 4.4), (8, 2.6), (9.5, 0), (0, 0)], "Metal", sides=16, axis="y")
    for x0, x1 in ((-w + 1, -w + half), (w - half, w - 1)):
        kit.panel(x0, 28, x1, 70, 4, "Metal", depth=2.6, edge=4)
    kit.run(T_BED, -w, w, "Metal", bevel=0.25)
    kit.teeth(-w, w, 80, 90, 6, 19, "Metal", wide=8, gap=7)
    corona(kit, -w, w, 93, 70, "Metal", high=30)


def tenement_corner(kit, side):
    kit.paint("Metal", "#cfcac0", rough=0.5)
    corner(kit, [T_FOOT, block_line(-2, 4, 17, 84), T_BED, corona_line(93, 70, 30)], side, "Metal")


@model
def TenementTopLeft(kit):
    tenement_corner(kit, -1)


@model
def TenementTopRight(kit):
    tenement_corner(kit, 1)


@model
def TenementTopEnd(kit):
    """The big bracket that closes a cornice at each end, with a small roof of its own and a ball."""
    kit.paint("Metal", "#cfcac0", rough=0.5)
    console(kit, 0, 22, -26, 95, 74, "Metal", belly=0.4)
    kit.box((-13, -4, 95), (13, 84, 132), "Metal", bevel=1.2)
    kit.box((-15.5, -4, 132), (15.5, 87, 138), "Metal", bevel=1.0)
    kit.profile([(-13, 138), (13, 138), (0, 156)], 62, 84, "Metal", axis="y", bevel=0.6)
    kit.lathe((0, 73, 154), [(0, 0), (4, 0), (3, 3), (7, 7), (8, 12), (6.4, 17), (2, 20), (0, 20.4)], "Metal", sides=16)


@model
def TenementGable(kit):
    """Stands on the cornice in the middle: a pediment of metal with the year the house was built."""
    kit.paint("Metal", "#cfcac0", rough=0.5)
    half = T_W * 0.72
    kit.box((-half, 6, 0), (half, 58, 34), "Metal", bevel=1.2)
    kit.box((-half - 4, 4, 34), (half + 4, 63, 41), "Metal", bevel=1.0)
    outer = arc_points(-half - 4, half + 4, 41, 62, 24)
    inner = arc_points(-half + 9, half - 9, 41, 50, 24)
    bm = bmesh.new()
    rows = [[bm.verts.new((x, y, z)) for x, z in ring] for ring, y in ((outer, 66), (inner, 66), (inner, 50), (outer, 4))]
    for i in range(24):
        for k in range(4):
            a, b = rows[k], rows[(k + 1) % 4]
            bm.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
    bm.faces.new([r[0] for r in rows]); bm.faces.new([r[-1] for r in rows])
    kit.add(bm, "Metal", grain="x")
    kit.profile(arc_points(-half + 8, half - 8, 41, 51, 24), 8, 50.5, "Metal", axis="y", bevel=0)
    kit.box((-44, 50, 50), (44, 54, 74), "Metal", bevel=1.2)
    kit.lathe((0, 34, 100), [(0, 0), (10, 0), (7, 4), (12, 10), (13, 16), (9, 22), (3, 27), (2.4, 40), (0, 42)], "Metal", sides=18)


# ---------------------------------------------------------------- 1: tenement of buff brick with arches


A_W, A_H = 10 * B, 45 * R  # 203.2 x 304.8


def arched(kit, picture="brick_wall_09"):
    kit.brick("Brick", picture, tinted=True)
    kit.plain("Stone", "#b7a98f", 0.8)
    return kit


@model
def ArchBay(kit):
    """Piers that rise through all floors, a window with a low arch under two rings of brick, a sill band from pier to pier."""
    arched(kit)
    w, z = A_W / 2, 32 * R
    kit.wall(-w, 0, w, A_H, [(-B * 2.5, 10 * R, B * 2.5, z, 18)], "Brick", depth=18)
    ends(kit, w, A_H, "Brick")
    for side in (-1, 1):
        a, b = (side * w, side * (w - B * 1.25))
        kit.box((min(a, b), -2, 0), (max(a, b), 8, A_H), "Brick", bevel=0.5, skip="-z+z")
    kit.arch(-B * 2.5, B * 2.5, z, 18, 2.6 * R, -3, 3.2, "Brick", stones=17, stand=True)
    kit.arch(-B * 2.5 - 6, B * 2.5 + 6, z + 2.4 * R, 20, 1.2 * R, -3, 6.5, "Brick", stones=23, stand=True)
    kit.box((-8, -3, z + 14), (8, 9, z + 18 + 4.4 * R), "Stone", bevel=1.0)
    for side in (-1, 1):
        kit.box((side * B * 2.78 - 9, -3, z - 11), (side * B * 2.78 + 9, 8, z + 3), "Stone", bevel=1.0)
    inner = w - B * 1.25
    kit.run([(-17, 10 * R - 13), (6, 10 * R - 13), (6, 10 * R - 9), (11, 10 * R - 6), (11, 10 * R - 1.5), (-6, 10 * R + 0.5), (-17, 10 * R + 0.5)], -inner, inner, "Stone", bevel=0.4)
    kit.panel(-B * 2.4, 1.2 * R, B * 2.4, 7.2 * R, 0.2, "Brick", depth=2.2, edge=2.2)


A_TOP = 28 * R  # 189.7
A_COPING = [(-34, 23.6 * R), (15, 23.6 * R), (17, 23.6 * R + 3), (21, 23.6 * R + 6), (21, 23.6 * R + 14), (-6, A_TOP), (-34, A_TOP - 4)]


@model
def ArchTop(kit):
    """The piers end in a row of small arches that carry the parapet, with dentils and a stone coping."""
    arched(kit)
    w = A_W / 2
    kit.box((-w, -30, 0), (w, 0, A_TOP), "Brick", bevel=0)
    n, step = 3, A_W / 3
    for i in range(n):
        c = -w + (i + 0.5) * step
        kit.arch(c - step * 0.34, c + step * 0.34, 9 * R, step * 0.33, 2.2 * R, -2, 12, "Brick", stones=9, stand=True)
    for i in range(n + 1):  # the corbels between them
        x = -w + i * step
        a, b = max(x - step * 0.16, -w), min(x + step * 0.16, w)
        kit.box((a, -2, 5 * R), (b, 12, 10 * R), "Stone", bevel=0.8)
        kit.box((a + (1.5 if a > -w else 0), -2, 3.4 * R), (b - (1.5 if b < w else 0), 8, 5 * R), "Stone", bevel=0.8)
    kit.box((-w, -2, 13.6 * R), (w, 12, 23.6 * R), "Brick", bevel=0)
    for i in range(n):  # fills the corners over the small arches
        c = -w + (i + 0.5) * step
        curve = arc_points(c - step * 0.34 - 2.0 * R, c + step * 0.34 + 2.0 * R, 9 * R, step * 0.33 + 2.0 * R, 14)
        bm = bmesh.new()
        top = 13.7 * R
        for (xa, za), (xb, zb) in zip(curve, curve[1:]):
            xa, xb = max(xa, c - step / 2), min(xb, c + step / 2)
            if xb - xa > 0.01:
                bm.faces.new([bm.verts.new(p) for p in ((xa, 11.4, min(za, top)), (xb, 11.4, min(zb, top)), (xb, 11.4, top), (xa, 11.4, top))])
        kit.sheet(bm, (0, 1, 0), "Brick", smooth=False)
    kit.teeth(-w, w, 15 * R, 17 * R, 11, 18, "Brick", wide=B / 2, gap=B / 2)
    kit.box((-w, 0, 17 * R), (w, 20, 19 * R), "Brick", bevel=0.4)
    kit.run(A_COPING, -w, w, "Stone", bevel=0.5)


def arch_corner(kit, side):
    arched(kit)
    corner(kit, [block_line(-2, 12, 11.4 * R, 23.6 * R), block_line(0, 20, 17 * R, 19 * R)], side, "Brick")
    corner(kit, [A_COPING], side, "Stone")


@model
def ArchTopLeft(kit):
    arch_corner(kit, -1)


@model
def ArchTopRight(kit):
    arch_corner(kit, 1)


@model
def ArchGable(kit):
    """Two bays wide, on top of the parapet: a stepped gable with a round window."""
    arched(kit)
    for half, z0, z1 in ((A_W * 0.82, 0, 62), (A_W * 0.58, 62, 112), (A_W * 0.30, 112, 152)):
        kit.box((-half, -28, z0), (half, 11, z1), "Brick", bevel=0.5)
        kit.run([(-31, z1), (15, z1), (16, z1 + 3), (16, z1 + 8), (-8, z1 + 12), (-31, z1 + 9)], -half - 5, half + 5, "Stone", bevel=0.5)
    kit.arch(-26, 26, 62, 26, 15, 6, 15, "Stone", stones=15)
    kit.lathe((0, 10.6, 62), [(0, 1.0), (24, 1.0), (26, 3), (30, 3), (30, 0), (0, 0)], "Stone", sides=32, axis="y")


# ---------------------------------------------------------------- 2: town house of brown sandstone


S_W, S_H = 12 * B, 52 * R  # 243.8 x 352.2


def brownstone(kit):
    kit.plain("Stone", "#6d4c3c", 0.85)
    kit.slots["Stone"]["factors"].update(tinted=True)
    return kit


def hood(kit, half, z, out, slot, kind):
    """What stands over a window: a shelf on two consoles, with a low gable or a bow on it."""
    for side in (-1, 1):
        console(kit, side * (half - 8), 12, z - 34, z, out - 5, slot)
    kit.box((-half + 14, 0, z - 20), (half - 14, 4, z), slot, bevel=0.6)
    kit.run([(-2, z), (out - 3, z), (out - 3, z + 5), (out, z + 7), (out + 4, z + 11), (out + 4, z + 15), (-2, z + 18)], -half - 6, half + 6, slot, bevel=0.4)
    if kind:
        ring = arc_points(-half - 6, half + 6, z + 15, 24, 16) if kind == 1 else [(-half - 6, z + 15), (0, z + 45), (half + 6, z + 15)]
        kit.profile(ring, -2, out + 4, slot, axis="y", bevel=0.8)


@model
def BrownstoneBay(kit):
    """Smooth stone, a tall window in a moulded frame, a shelf on consoles over it."""
    brownstone(kit)
    w, half, z0, z1 = S_W / 2, B * 2.75, 62.0, 280.0
    kit.wall(-w, 0, w, S_H, [(-half, z0, half, z1)], "Stone", depth=20)
    ends(kit, w, S_H, "Stone")
    for side in (-1, 1):
        kit.box((side * (half + 6) - 7, -2, z0 - 2), (side * (half + 6) + 7, 5, z1 + 10), "Stone", bevel=1.4)
    kit.box((-half - 13, -2, z1), (half + 13, 5, z1 + 14), "Stone", bevel=1.0)
    hood(kit, half + 13, z1 + 34, 26, "Stone", 0)
    stone_sill(kit, half + 15, z0, out=14, high=13)
    for side in (-1, 1):
        console(kit, side * (half + 2), 11, z0 - 32, z0 - 12, 11, "Stone")


@model
def BrownstoneBayGable(kit):
    BrownstoneBay(kit)
    z = 280.0 + 34 + 15
    kit.profile([(-B * 2.75 - 20, z), (0, z + 21), (B * 2.75 + 20, z)], -2, 30, "Stone", axis="y", bevel=0.8)


@model
def BrownstoneBayBow(kit):
    BrownstoneBay(kit)
    kit.profile(arc_points(-B * 2.75 - 20, B * 2.75 + 20, 280.0 + 49, 21, 18), -2, 30, "Stone", axis="y", bevel=0.8)


S_TOP = 165.0
S_FOOT = [(-2, 6), (6, 6), (7, 10), (12, 14), (12, 18), (-2, 20)]
S_BED = [(-2, 100), (10, 100), (12, 106), (17, 110), (17, 117), (-2, 117)]


@model
def BrownstoneTop(kit):
    """A heavy wooden cornice: panelled frieze, paired consoles, modillions between them."""
    kit.plain("Stone", "#6d4c3c", 0.85)
    kit.paint("Metal", "#cfcac0", rough=0.55)
    w = S_W / 2
    kit.box((-w, -30, 0), (w, 0, S_TOP - 6), "Stone", bevel=0)
    kit.run(S_FOOT, -w, w, "Metal", bevel=0.3)
    kit.box((-w, -2, 19), (w, 5, 110), "Metal", bevel=0)
    for side in (-1, 1):
        for x in (side * (w - 12), side * (w - 36)):
            console(kit, x, 14, 24, 116, 64, "Metal", belly=0.38)
    kit.panel(-w + 48, 34, w - 48, 84, 5, "Metal", depth=3, edge=5)
    kit.run(S_BED, -w, w, "Metal", bevel=0.3)
    for i in range(4):
        x = (-1.5 + i) * (S_W - 96) / 4
        kit.box((x - 6, 8, 104), (x + 6, 62, 116), "Metal", bevel=0.9)
    corona(kit, -w, w, 117, 74, "Metal", high=36)


def brownstone_corner(kit, side):
    kit.paint("Metal", "#cfcac0", rough=0.55)
    corner(kit, [S_FOOT, block_line(-2, 5, 19, 110), S_BED, corona_line(117, 74, 36)], side, "Metal")


@model
def BrownstoneTopLeft(kit):
    brownstone_corner(kit, -1)


@model
def BrownstoneTopRight(kit):
    brownstone_corner(kit, 1)


# ---------------------------------------------------------------- 3: loft with a front of cast iron


I_W, I_H = 13.5 * B, 390.0  # 274.3 x 390
I_END = 42.0  # the pier that closes the front at each side


def iron(kit):
    return kit.paint("Iron", "#d9d5c9", rough=0.5)


def entablature_line(z0, z1, out):
    h = z1 - z0
    return [(-4, z0), (out * 0.26, z0), (out * 0.26, z0 + h * .12), (out * 0.32, z0 + h * .12), (out * 0.32, z0 + h * .26), (out * 0.42, z0 + h * .30), (out * 0.42, z0 + h * .34), (out * 0.28, z0 + h * .36),
            (out * 0.28, z0 + h * .62), (out * 0.46, z0 + h * .66), (out * 0.46, z0 + h * .72), (out * 0.86, z0 + h * .75), (out * 0.86, z0 + h * .85), (out, z0 + h * .95), (out, z1), (-4, z1)]


def entablature(kit, x0, x1, z0, z1, out, slot):
    """What each storey of columns carries: three fasciae, a frieze, a small cornice."""
    kit.run(entablature_line(z0, z1, out), x0, x1, slot, bevel=0.3)


@model
def IronBay(kit):
    """One bay of a cast iron front: a wide pair of windows with round shoulders, a parapet of panels, a full entablature."""
    iron(kit)
    w, top = I_W / 2, I_H - 58
    half, z0 = w - 22, 46.0
    ends = 34.0
    kit.wall(-w, 0, w, top + 4, [(-half, z0, half, top - 22 - ends, ends)], "Iron", depth=22)
    # A moulded archivolt around the opening.
    outer, inner = arc_points(-half - 9, half + 9, top - 22 - ends, ends + 9, 18), arc_points(-half, half, top - 22 - ends, ends, 18)
    bm = bmesh.new()
    rows = [[bm.verts.new((x, y, z)) for x, z in ring] for ring, y in ((outer, -1), (outer, 5), (inner, 3), (inner, -4))]
    for i in range(18):
        for k in range(3):
            bm.faces.new((rows[k][i], rows[k][i + 1], rows[k + 1][i + 1], rows[k + 1][i]))
        bm.faces.new((rows[3][i], rows[3][i + 1], rows[0][i + 1], rows[0][i]))
    kit.add(bm, "Iron", grain="x")
    kit.box((-9, 0, top - 26), (9, 12, top + 2), "Iron", bevel=1.2)
    # The parapet: a sill on a row of panels.
    kit.run([(-20, z0 - 7), (14, z0 - 7), (17, z0 - 4), (17, z0 - 1), (-20, z0 + 1)], -half, half, "Iron", bevel=0.4)
    kit.box((-w, -4, 0), (w, 9, z0 - 7), "Iron", bevel=0.4)
    for i in range(3):
        x = (-1 + i) * half * 0.66
        kit.panel(x - half * 0.29, 8, x + half * 0.29, z0 - 12, 9, "Iron", depth=2, edge=3)
    # Two double windows with a slender post between them.
    post = 5.0
    z1 = top - 22 - ends
    for side in (-1, 1):
        x0, x1 = (post, half) if side > 0 else (-half, -post)
        kit.sash(x0, z0, x1, z1 - 4, -11, paint="Iron", casing=4.5, whole=(x0, z0, x1, z1 + ends))
    kit.box((-post, -20, z0), (post, -6, z1), "Iron", bevel=0.8)
    kit.box((-half, -20, z1 - 5), (half, -8, z1 + 3), "Iron", bevel=0.6)
    curve = arc_points(-half, half, z1, ends, 18)
    bm = bmesh.new()
    bm.faces.new([bm.verts.new((x, -15, z)) for x, z in reversed(curve)])
    kit.sheet(bm, (0, 1, 0), "Room", fit=(0, -half, half, 2, z0, z1 + ends))
    for x in (-half * 0.5, 0, half * 0.5):
        kit.box((x - 1.6, -18, z1), (x + 1.6, -11, z1 + ends), "Iron", bevel=0.4)
    entablature(kit, -w, w, top, I_H, 34, "Iron")
    kit.teeth(-w, w, top + 38, top + 42.5, 14, 27, "Iron", wide=5, gap=5)


@model
def IronColumn(kit):
    """Stands before the wall between two bays: pedestal, fluted shaft, a capital with leaves."""
    iron(kit)
    top, y = I_H - 58, 15.0
    kit.box((-19, -2, 0), (19, 33, 39), "Iron", bevel=0.8)
    kit.box((-21, -2, 39), (21, 35, 45), "Iron", bevel=1.0)
    kit.panel(-13, 7, 13, 33, 33, "Iron", depth=1.6, edge=2.5)
    kit.lathe((0, y, 45), [(0, 0), (18, 0), (18.5, 3), (17, 5.5), (15.5, 6.5), (16.8, 9), (15.4, 11.5), (14.2, 12.5)], "Iron", sides=28)
    sides, bm, rings = 60, bmesh.new(), []
    shaft = top - 45 - 12 - 36
    for t in (0.0, 0.33, 0.66, 1.0):
        r = 14.0 * (1 - 0.13 * t ** 1.6)
        rings.append([bm.verts.new((math.sin(2 * math.pi * i / sides) * (r - (1.1 if i % 3 == 1 else 0)), y + math.cos(2 * math.pi * i / sides) * (r - (1.1 if i % 3 == 1 else 0)), 57 + shaft * t)) for i in range(sides)])
    for a, b in zip(rings, rings[1:]):
        for i in range(sides):
            bm.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i]))
    bm.faces.new(rings[0]); bm.faces.new(rings[-1])
    kit.add(bm, "Iron")
    z = top - 37
    kit.lathe((0, y, z), [(0, 0), (12.6, 0), (14, 1.6), (12.6, 3.4), (12, 5), (12.4, 14), (14, 24), (17.5, 30), (0, 30)], "Iron", sides=24)
    for row, (count, high, reach) in enumerate(((8, 15, 5.5), (8, 25, 8.5))):  # two rows of leaves that curl outwards
        for i in range(count):
            a = 2 * math.pi * (i + 0.5 * row) / count
            points = []
            for t, out in ((0, 0.6), (0.4, 1.4), (0.75, 3.2), (0.95, reach), (0.88, reach + 1.4)):
                points.append((out + 12.2 + 1.5 * t, z + 4 + high * t))
            rows = []
            for k, (r, zz) in enumerate(points):
                wide = (4.6, 5.0, 4.4, 3.0, 1.2)[k]
                rows.append([(math.sin(a + s * wide / r) * (r + (0.9 if s == 0 else 0)), y + math.cos(a + s * wide / r) * (r + (0.9 if s == 0 else 0)), zz) for s in (-1, 0, 1)])
            for flip in (0, 1):
                bm = bmesh.new()
                vs = [[bm.verts.new((p[0] * (1 - .05 * flip), y + (p[1] - y) * (1 - .05 * flip), p[2])) for p in r] for r in rows]
                for p, q in zip(vs, vs[1:]):
                    for m in range(2):
                        bm.faces.new((p[m], p[m + 1], q[m + 1], q[m]))
                kit.sheet(bm, (lambda c, f=flip: ((c.x, c.y - y, 0.0) if not f else (-c.x, y - c.y, 0.0))), "Iron")
    kit.box((-19, -2, top - 7), (19, 34, top + 1), "Iron", bevel=1.2)


@model
def IronEnd(kit):
    """The pier at each end of the front: blocks with deep joints and a capital."""
    iron(kit)
    w, top = I_END / 2, I_H - 58
    kit.box((-w, -22, 0), (w, 3, top + 4), "Iron", bevel=0)
    n = 7
    for i in range(n):
        z0, z1 = 2 + i * (top - 26) / n, 2 + (i + 1) * (top - 26) / n
        wide = w - (1.5 if i % 2 else 6)
        kit.box((-wide, 0, z0 + 1.5), (wide, 13 if i % 2 else 10, z1 - 1.5), "Iron", bevel=1.6)
    kit.box((-w, -2, top - 24), (w, 14, top - 18), "Iron", bevel=1)
    kit.box((-w + 2, -2, top - 18), (w - 2, 11, top - 6), "Iron", bevel=1)
    kit.box((-w, -2, top - 6), (w, 18, top + 3), "Iron", bevel=1)
    entablature(kit, -w, w, top, I_H, 38, "Iron")


def iron_corner(kit, side):
    iron(kit)
    top = I_H - 58
    corner(kit, [block_line(-2, 10, 0, top - 24), block_line(-2, 14, top - 24, top - 6), block_line(-2, 18, top - 6, top + 3), entablature_line(top, I_H, 38)], side, "Iron")


@model
def IronCornerLeft(kit):
    iron_corner(kit, -1)


@model
def IronCornerRight(kit):
    iron_corner(kit, 1)


I_TOP = 175.0
I_FOOT = [(-2, 0), (9, 0), (9, 8), (12, 10), (12, 20), (18, 25), (18, 29), (4, 31), (-2, 31)]
I_BED = [(-2, 94), (12, 94), (14, 100), (22, 106), (22, 117), (-2, 117)]


def iron_top(kit, w, brackets):
    kit.box((-w, -30, 0), (w, 2, I_TOP - 8), "Iron", bevel=0)
    kit.run(I_FOOT, -w, w, "Iron", bevel=0.3)
    kit.box((-w, -2, 30), (w, 7, 100), "Iron", bevel=0)
    for x, wide in brackets:
        console(kit, x, wide, 34, 116, 72, "Iron", belly=0.4)
        kit.box((x - wide / 2 - 3, 4, 108), (x + wide / 2 + 3, 79, 117), "Iron", bevel=0.9)
    kit.run(I_BED, -w, w, "Iron", bevel=0.3)
    corona(kit, -w, w, 117, 86, "Iron", high=40)


def iron_top_corner(kit, side):
    iron(kit)
    corner(kit, [I_FOOT, block_line(-2, 7, 30, 100), I_BED, corona_line(117, 86, 40)], side, "Iron")


@model
def IronTopLeft(kit):
    iron_top_corner(kit, -1)


@model
def IronTopRight(kit):
    iron_top_corner(kit, 1)


@model
def IronTop(kit):
    iron(kit)
    w = I_W / 2
    iron_top(kit, w, [(-w + 11, 20), (w - 11, 20), (0, 15)])
    for side in (-1, 1):
        kit.panel(side * w / 2 - w * 0.30, 42, side * w / 2 + w * 0.30, 86, 7, "Iron", depth=2.6, edge=5)
    for i in range(6):
        x = -w + 34 + i * (I_W - 68) / 5
        if abs(x) > 14:
            kit.box((x - 5, 10, 105), (x + 5, 70, 116), "Iron", bevel=0.8)


@model
def IronTopEnd(kit):
    iron(kit)
    w = I_END / 2
    iron_top(kit, w, [(0, 30)])
    kit.box((-w, 2, I_TOP - 18), (w, 60, I_TOP + 14), "Iron", bevel=1.4)
    kit.box((-w - 2, 0, I_TOP + 14), (w + 2, 64, I_TOP + 21), "Iron", bevel=1.2)
    kit.lathe((0, 32, I_TOP + 21), [(0, 0), (11, 0), (11, 4), (5, 8), (4.5, 12), (12, 20), (16, 30), (16.5, 36), (13, 39), (14, 42), (9, 45), (4, 53), (2, 60), (0, 61)], "Iron", sides=24)


@model
def IronPediment(kit):
    """In the middle of the roof line: a round gable with a panel for the name of the house."""
    iron(kit)
    half = I_W * 0.62
    kit.box((-half, 0, -10), (half, 62, 46), "Iron", bevel=1.4)
    kit.box((-half - 5, -2, 46), (half + 5, 70, 54), "Iron", bevel=1.2)
    kit.panel(-half + 12, 2, half - 12, 38, 62, "Iron", depth=2.5, edge=4)
    kit.profile(arc_points(-half, half, 54, half * 0.42, 26), 4, 52, "Iron", axis="y", bevel=0)
    outer, inner = arc_points(-half - 5, half + 5, 54, half * 0.42 + 12, 26), arc_points(-half + 10, half - 10, 54, half * 0.42 - 6, 26)
    bm = bmesh.new()
    rows = [[bm.verts.new((x, y, z)) for x, z in ring] for ring, y in ((outer, -2), (outer, 70), (inner, 62), (inner, 50))]
    for i in range(26):
        for k in range(3):
            bm.faces.new((rows[k][i], rows[k][i + 1], rows[k + 1][i + 1], rows[k + 1][i]))
        bm.faces.new((rows[3][i], rows[3][i + 1], rows[0][i + 1], rows[0][i]))
    bm.faces.new([r[0] for r in rows]); bm.faces.new([r[-1] for r in rows])
    kit.add(bm, "Iron", grain="x")
    kit.lathe((0, 52, 54 + half * 0.18), [(0, 5), (12, 5), (20, 3), (24, 0), (0, 0)], "Iron", sides=28, axis="y")


# ---------------------------------------------------------------- 4: office house of 1920, pale stone


O_W, O_H = 15 * B, 345.0  # 304.8 x 345


def office(kit):
    kit.plain("Stone", "#b9ae98", 0.8)
    kit.slots["Stone"]["factors"].update(tinted=True)
    kit.plain("Dark", "#3a4038", 0.5, metal=0.3)
    return kit


O_PIER, O_OUT = 44.0, 24.0  # half of a pier, and how far it stands out


@model
def OfficeBay(kit):
    """Two windows between tall piers. The piers stand out, the fields between the storeys lie back and are of dark metal."""
    office(kit)
    frame_paint(kit, "#252a27", tinted=False)
    w, half = O_W / 2, O_W / 2 - O_PIER
    for side in (-1, 1):  # the pier, with a thinner one on its face
        a, b = sorted((side * w, side * half))
        kit.box((a, -30, 0), (b, O_OUT, O_H), "Stone", bevel=1.2, skip="-z+z")
        c = side * (half + 9)
        kit.box((c - 5, 0, 0), (c + 5, O_OUT + 5, O_H), "Stone", bevel=1.2, skip="-z+z")
    kit.box((-10, -30, 0), (10, 12, O_H), "Stone", bevel=1.0, skip="-z+z")
    z0, z1 = 84.0, 300.0
    for side in (-1, 1):
        x0, x1 = (10, half) if side > 0 else (-half, -10)
        kit.box((x0, -30, z1), (x1, -4, O_H), "Dark", bevel=0.4)
        kit.box((x0, -30, 0), (x1, -4, z0 - 6), "Dark", bevel=0.4)
        kit.panel(x0 + 7, 10, x1 - 7, z0 - 16, -4, "Dark", depth=3, edge=6)
        middle = (x0 + x1) / 2
        kit.profile([(middle - 16, 40), (middle, 18), (middle + 16, 40), (middle, 62)], -4, 1.5, "Dark", axis="y", bevel=1.0)
        kit.run([(-24, z0 - 9), (2, z0 - 9), (2, z0 - 2), (-24, z0 + 1)], x0, x1, "Stone", bevel=0.4)
        kit.sash(x0, z0, x1, z1, -9, casing=4)


@model
def OfficeBase(kit):
    """The storey above the shops: blocks with deep joints, two windows, and a belt cornice that carries the piers."""
    office(kit)
    frame_paint(kit, "#252a27", tinted=False)
    w = O_W / 2
    half, z0, z1 = w - O_PIER, 70.0, 268.0
    holes = [(-half, z0, -10, z1), (10, z0, half, z1)]
    kit.wall(-w, 0, w, O_H, holes, "Stone", depth=20)
    ends(kit, w, O_H, "Stone")
    n = 8
    step = (O_H - 40) / n
    for i in range(n):  # rusticated blocks beside the windows
        a, b = i * step + 1.2, (i + 1) * step - 1.2
        for side in (-1, 1):
            x0, x1 = sorted((side * w, side * half))
            if b < z0 - 12 or a > z1 + 26:
                continue
            kit.box((x0, -3, a), (x1, 12, b), "Stone", bevel=2.4)
    kit.box((-10, -3, z0 - 14), (10, 8, z1 + 26), "Stone", bevel=2)
    for x0, _, x1, _ in holes:
        kit.sash(x0, z0, x1, z1, -9, casing=4)
        kit.box((x0 - 3, -14, z1), (x1 + 3, 10, z1 + 26), "Stone", bevel=2)
        kit.box(((x0 + x1) / 2 - 11, 0, z1 - 4), ((x0 + x1) / 2 + 11, 17, z1 + 30), "Stone", bevel=2)
    kit.run([(-14, z0 - 14), (16, z0 - 14), (16, z0 - 3), (-14, z0)], -w, w, "Stone", bevel=0.6)
    top = O_H
    kit.run([(-3, top - 52), (13, top - 52), (13, top - 40), (17, top - 38), (17, top - 28), (24, top - 24), (24, top - 18), (36, top - 14), (36, top - 6), (28, top - 1), (-30, top)], -w, w, "Stone", bevel=0.4)
    kit.teeth(-w, w, top - 27, top - 19, 16, 31, "Stone", wide=9, gap=9)


def office_corner(kit, side, z1=O_H):
    office(kit)
    corner(kit, [block_line(-30, O_OUT, 0, z1)], side, "Stone")


@model
def OfficeCornerLeft(kit):
    office_corner(kit, -1)


@model
def OfficeCornerRight(kit):
    office_corner(kit, 1)


O_TOP = 330.0
O_BELTS = [[(0, 128), (O_OUT + 6, 128), (O_OUT + 6, 136), (O_OUT + 11, 139), (O_OUT + 11, 144), (0, 146)], [(0, 160), (O_OUT + 5, 160), (O_OUT + 8, 168), (O_OUT + 8, 184), (0, 186)]]
O_RAIL = [(-15, 311), (O_OUT, 311), (O_OUT + 2, 315), (O_OUT + 2, 324), (O_OUT - 3, O_TOP), (-12, O_TOP), (-15, 326)]


def office_top_corner(kit, side):
    office(kit)
    corner(kit, [block_line(-30, O_OUT, 0, 214), *O_BELTS, corona_line(202, O_OUT + 62, 34), block_line(-22, O_OUT - 2, 214, 250), block_line(-14, O_OUT - 4, 250, 314), O_RAIL], side, "Stone")


@model
def OfficeTopLeft(kit):
    office_top_corner(kit, -1)


@model
def OfficeTopRight(kit):
    office_top_corner(kit, 1)


@model
def OfficeTop(kit):
    """The piers close in round arches with a disc over each, then a heavy cornice and a balustrade on the roof line."""
    office(kit)
    w = O_W / 2
    half, z = w - O_PIER, 14.0
    rise = 86.0
    kit.wall(-w, 0, w, 214, [(-half, -0.0, half, z, rise)], "Stone", depth=26, y=O_OUT)
    kit.box((-w, -30, 0), (w, -6, 214), "Dark", bevel=0)
    kit.arch(-half, half, z, rise, 20, O_OUT - 6, O_OUT + 7, "Stone", stones=15, key=6, key_up=8)
    kit.lathe((0, -6, z + 40), [(0, 6), (12, 6), (22, 5), (26, 9), (30, 9), (32, 0), (0, 0)], "Stone", sides=30, axis="y")
    for side in (-1, 1):
        kit.lathe((side * (half + 16), O_OUT, 104), [(0, 5), (9, 5), (13, 3), (15, 0), (0, 0)], "Stone", sides=24, axis="y")
    o = O_OUT
    kit.run(O_BELTS[0], -w, w, "Stone", bevel=0.4)
    kit.teeth(-w, w, 170, 184, o, o + 16, "Stone", wide=13, gap=12)
    kit.run(O_BELTS[1], -w, w, "Stone", bevel=0.4)
    for i in range(4):
        x = -w + (i + 0.5) * O_W / 4
        console(kit, x, 17, 160, 202, o + 56, "Stone", belly=0.6)
    corona(kit, -w, w, 202, o + 62, "Stone", high=34)
    # Balustrade.
    kit.box((-w, -22, 214), (w, o - 2, 250), "Stone", bevel=0.8)
    for side in (-1, 1):
        a, b = sorted((side * w, side * (w - 22)))
        kit.box((a, -14, 250), (b, o - 4, 314), "Stone", bevel=1.0)
    n = 7
    for i in range(n):
        kit.baluster(-w + 22 + (i + 0.5) * (O_W - 44) / n, 4, 250, 312, 9, "Stone", sides=14)
    kit.run(O_RAIL, -w, w, "Stone", bevel=0.6)


# ---------------------------------------------------------------- 5: loft of brick with steel windows


L_W, L_H = 20 * B, 54 * R  # 406.4 x 365.8


def loft(kit, picture="brick_wall_006"):
    kit.brick("Brick", picture, tinted=True)
    kit.plain("Stone", "#8f8a80", 0.85)
    return kit


@model
def LoftBay(kit):
    """A wide opening under a low arch with a steel window of many panes, between piers that step back twice."""
    loft(kit)
    frame_paint(kit, "#56645b", tinted=False)
    w, half, z0, z1, rise = L_W / 2, B * 7.5, 11 * R, 43 * R, 30.0
    kit.wall(-w, 0, w, L_H, [(-half, z0, half, z1, rise)], "Brick", depth=24)
    ends(kit, w, L_H, "Brick")
    for side in (-1, 1):
        a, b = sorted((side * w, side * (w - B * 1.75)))
        kit.box((a, -2, 0), (b, 13, L_H), "Brick", bevel=0.5, skip="-z+z")
        a, b = sorted((side * w, side * (w - B * 1.0)))
        kit.box((a, -2, 0), (b, 19, L_H), "Brick", bevel=0.5, skip="-z+z")
    kit.arch(-half, half, z1, rise, 3.2 * R, -3, 4, "Brick", stones=43, stand=True)
    kit.arch(-half - 8, half + 8, z1 + 3.0 * R, rise + 1, 1.2 * R, -3, 7, "Brick", stones=47, stand=True)
    stone_sill(kit, half + 8, z0, out=8, high=14)
    # The window: thin steel bars, some panes swing out.
    columns, rows_ = 8, 6
    y = -16.0
    high = z1 + rise - z0
    curve = arc_points(-half, half, z1, rise, 24)
    top_at = lambda x: z1 + _arch_height(x, half, rise)
    bm = bmesh.new()
    bm.faces.new([bm.verts.new((x, y, z)) for x, z in [(half, z0), (-half, z0)][::-1] + list(reversed(curve))])
    kit.sheet(bm, (0, 1, 0), "Room", fit=(0, -half, half, 2, z0, z1 + rise))
    for i in range(columns + 1):
        x = -half + 2 * half * i / columns
        thick = 3.4 if i in (0, 2, 4, 6, 8) else 1.5
        x = min(max(x, -half + thick / 2), half - thick / 2)
        kit.box((x - thick / 2, y - 1.5, z0), (x + thick / 2, y + 4.0, top_at(x) + 1), "Frame", bevel=0.3)
    for j in range(rows_ + 1):
        z = z0 + (z1 + 6 - z0) * j / rows_
        thick = 3.4 if j in (0, 2, 5) else 1.5
        kit.box((-half, y - 1.4, z - thick / 2 + (1.7 if j == 0 else 0)), (half, y + 3.6, z + thick / 2 + (1.7 if j == 0 else 0)), "Frame", bevel=0.3, grain="x")
    # One pane of the middle, tilted open.
    px0, px1, pz0, pz1 = -half / 2 + 2, half / 2 * 0 + -2, z0 + high * 0.31, z0 + high * 0.62
    kit.frame(px0, pz0, px1, pz1, y + 4, y + 6.4, 2.6, "Frame", bevel=0.3, turn=("x", -14, (0, y + 5, (pz0 + pz1) / 2)))
    kit.box(((px0 + px1) / 2 - 1, y + 4.4, pz0), ((px0 + px1) / 2 + 1, y + 6, pz1), "Frame", bevel=0.2, turn=("x", -14, (0, y + 5, (pz0 + pz1) / 2)))


def _arch_height(x, half, rise):
    radius = (half * half + rise * rise) / (2 * rise)
    return math.sqrt(max(radius * radius - x * x, 0)) - (radius - rise)


def loft_corner(kit, side):
    loft(kit)
    corner(kit, [block_line(-30, 19, 0, L_H)], side, "Brick")


@model
def LoftCornerLeft(kit):
    loft_corner(kit, -1)


@model
def LoftCornerRight(kit):
    loft_corner(kit, 1)


L_TOP = 24 * R  # 162.6
L_COPING = [(-36, 21 * R), (24, 21 * R), (26, 21 * R + 3), (26, 21 * R + 12), (-5, L_TOP), (-36, L_TOP - 4)]


def loft_top_corner(kit, side):
    loft(kit)
    corner(kit, [block_line(-30, 19, 0, 6 * R), block_line(-30, 16, 6 * R, 21 * R), block_line(0, 23, 10 * R, 11 * R), block_line(-2, 22, 11 * R, 21 * R)], side, "Brick")
    corner(kit, [L_COPING], side, "Stone")


@model
def LoftTopLeft(kit):
    loft_top_corner(kit, -1)


@model
def LoftTopRight(kit):
    loft_top_corner(kit, 1)


@model
def LoftTop(kit):
    """A parapet that steps out course by course over each pier, with a stone coping."""
    loft(kit)
    w = L_W / 2
    kit.box((-w, -32, 0), (w, 0, 21 * R), "Brick", bevel=0)
    for i, (a, b, out) in enumerate(((3, 4, 4), (4, 5, 8), (5, 6, 12), (6, 21, 16))):
        kit.box((-w, -2, a * R), (w, out, b * R), "Brick", bevel=0.4 if i < 3 else 0)
    kit.teeth(-w, w, 7.5 * R, 10 * R, 14, 21, "Brick", wide=B / 2, gap=B / 2)
    kit.box((-w, 0, 10 * R), (w, 23, 11 * R), "Brick", bevel=0.4)
    for side in (-1, 1):
        a, b = sorted((side * w, side * (w - B * 1.75)))
        kit.box((a, -2, -0.01), (b, 19, 6 * R), "Brick", bevel=0.5)
        kit.box((a, -2, 11 * R), (b, 22, 21 * R), "Brick", bevel=0.5)
    for i in range(4):
        x = (-1.5 + i) * (L_W - B * 3.5) / 4
        kit.panel(x - 34, 12.4 * R, x + 34, 19.4 * R, 16, "Brick", depth=-3.0, edge=3)
    kit.run(L_COPING, -w, w, "Stone", bevel=0.6)


@model
def LoftGable(kit):
    """Lifts the parapet in the middle: a field for a painted name, stepped at both sides."""
    loft(kit)
    half = L_W * 0.72
    kit.box((-half, -30, 0), (half, 16, 78), "Brick", bevel=0.5)
    kit.box((-half * 0.55, -30, 78), (half * 0.55, 16, 118), "Brick", bevel=0.5)
    for h, z in ((half, 78), (half * 0.55, 118)):
        kit.run([(-34, z), (21, z), (23, z + 3), (23, z + 11), (-5, z + 15), (-34, z + 11)], -h - 6, h + 6, "Stone", bevel=0.6)
    kit.box((-half + 26, 14, 12), (half - 26, 19, 62), "Stone", bevel=0.8)


# ---------------------------------------------------------------- 6: apartment house of 1960, white glazed brick


W_W, W_H = 18 * B, 40 * R  # 365.8 x 270.9


def white(kit, picture="whitewashed_brick"):
    kit.brick("Brick", picture, tinted=True)
    kit.plain("Frame", "#8f9296", 0.35, metal=0.6)
    kit.plain("Concrete", "#8d8a84", 0.85)
    return kit


@model
def WhiteBay(kit):
    """A wide window of three lights in thin aluminium and the grille of an air conditioner in the wall below."""
    white(kit)
    w, half, z0, z1 = W_W / 2, B * 6, 13 * R, 34 * R
    kit.wall(-w, 0, w, W_H, [(-half, z0, half, z1), (-33, 4 * R, 33, 10 * R)], "Brick", depth=16)
    ends(kit, w, W_H, "Brick")
    kit.box((-half - 4, -14, z0 - 5), (half + 4, 5, z0), "Concrete", bevel=0.5)
    y = -7.0
    kit.frame(-half, z0, half, z1, y - 7, y, 4, "Frame", bevel=0.4)
    for a, b, back in ((-half + 4, -half * 0.42, 3), (half * 0.42, half - 4, 3), (-half * 0.42, half * 0.42, 0)):
        kit.frame(a, z0 + 4, b, z1 - 4, y - 5.5 + back - 1.5, y - 2 + back - 1.5, 4.0, "Frame", bevel=0.3)
        kit.pane(a + 3.5, z0 + 7.5, b - 3.5, z1 - 7.5, y - 4 + back - 1.5, whole=(-half, z0, half, z1))
    a0, a1, az0, az1 = -33, 33, 4 * R, 10 * R
    kit.frame(a0, az0, a1, az1, -9, 1.5, 3, "Frame", bevel=0.4)
    for i in range(13):
        z = az0 + 4 + i * (az1 - az0 - 8) / 12
        kit.box((a0 + 2, -6, z - 0.7), (a1 - 2, -1.5, z + 0.7), "Frame", bevel=0, turn=("x", 24, (0, -4, z)))
    kit.quad([(a0, -8.5, az0), (a1, -8.5, az0), (a1, -8.5, az1), (a0, -8.5, az1)], (0, 1, 0), "Concrete")
    kit.box((-w, -3, 0), (w, 0.8, 1.2 * R), "Concrete", bevel=0.2)  # the edge of the floor slab shows


@model
def WhiteBayBalcony(kit):
    """A glass door and a balcony: a slab, thin rails and panels of ribbed glass."""
    white(kit)
    w, half, z1 = W_W / 2, B * 5, 32 * R
    kit.wall(-w, 0, w, W_H, [(-half, 2.0, half, z1)], "Brick", depth=16)
    ends(kit, w, W_H, "Brick")
    y = -7.0
    kit.frame(-half, 2, half, z1, y - 7, y, 4, "Frame", bevel=0.4)
    for a, b, back in ((-half + 4, 3, 0), (-3, half - 4, 3)):
        kit.frame(a, 6, b, z1 - 4, y - 5.5 + back - 1.5, y - 2 + back - 1.5, 5.0, "Frame", bevel=0.3)
        kit.pane(a + 4.5, 10.5, b - 4.5, z1 - 8.5, y - 4 + back - 1.5, whole=(-half, 2, half, z1))
    out, edge = 128.0, w - 20
    kit.box((-edge, -3, -16), (edge, out, 0), "Concrete", bevel=1.0)
    for x in (-edge + 3, edge - 3):
        kit.box((x - 1.6, out - 7, 0), (x + 1.6, out - 3.8, 106), "Frame", bevel=0.4)
        for z in (12, 100):
            kit.box((x - 1.6, 0, z), (x + 1.6, out - 4, z + 3.2), "Frame", bevel=0.4)
        for i in range(11):
            yy = 8 + i * (out - 18) / 10
            kit.box((x - 0.8, yy - 0.8, 14), (x + 0.8, yy + 0.8, 101), "Frame", bevel=0)
    n = 4
    for i in range(n + 1):
        x = -edge + 3 + i * (2 * edge - 6) / n
        kit.box((x - 1.6, out - 7, 0), (x + 1.6, out - 3.8, 106), "Frame", bevel=0.4)
    kit.box((-edge + 1, out - 8, 103), (edge - 1, out - 2.6, 107), "Frame", bevel=0.8, grain="x")
    kit.box((-edge + 3, out - 6.6, 11), (edge - 3, out - 4.2, 14), "Frame", bevel=0.4, grain="x")
    for i in range(n):
        a, b = -edge + 3 + i * (2 * edge - 6) / n + 3, -edge + 3 + (i + 1) * (2 * edge - 6) / n - 3
        ribs = 22
        points = [[(a + (b - a) * k / ribs, out - 5.6 + (0.7 if k % 2 else -0.3), z) for k in range(ribs + 1)] for z in (16, 99)]
        for shift, way in ((0, 1), (-1.0, -1)):
            bm = bmesh.new()
            v = [[bm.verts.new((x, yy + shift, z)) for x, yy, z in r] for r in points]
            for k in range(ribs):
                bm.faces.new((v[0][k], v[0][k + 1], v[1][k + 1], v[1][k]))
            kit.sheet(bm, (0, way, 0), "Panel")


def _panel(kit):
    kit.plain("Panel", "#6f8a86", 0.25)


W_TOP = 18 * R  # 121.9


@model
def WhiteTop(kit):
    white(kit)
    w = W_W / 2
    kit.box((-w, -30, 0), (w, 0, W_TOP - 7), "Brick", bevel=0)
    kit.box((-w, -3, 0), (w, 0.8, 1.2 * R), "Concrete", bevel=0.2)
    kit.box((-w, -33, W_TOP - 7), (w, 4, W_TOP), "Concrete", bevel=0.6)


# ---------------------------------------------------------------- 7: low shop house of two storeys


Y_W, Y_H = 14 * B, 49 * R  # 284.5 x 331.9


def low(kit, picture="yellow_brick"):
    kit.brick("Brick", picture, tinted=True)
    kit.plain("Stone", "#c4b9a2", 0.75)
    return kit


@model
def LowBay(kit):
    """The offices over a row of shops: a wide window in three parts, a frame of pale terracotta."""
    low(kit)
    frame_paint(kit, tinted=False)
    w, half, z0, z1 = Y_W / 2, B * 5, 12 * R, 38 * R
    kit.wall(-w, 0, w, Y_H, [(-half, z0, half, z1)], "Brick", depth=18)
    ends(kit, w, Y_H, "Brick")
    kit.frame(-half - 13, z0 - 12, half + 13, z1 + 14, -2, 5, 13, "Stone", bevel=1.0)
    stone_sill(kit, half + 17, z0, out=10, high=10)
    third = half * 0.46
    kit.sash(-half, z0, -third - 3, z1, PANE, casing=4)
    kit.sash(third + 3, z0, half, z1, PANE, casing=4)
    kit.frame(-third - 3, z0, third + 3, z1, PANE - 9, PANE + 1.5, 6, "Frame", bevel=0.5)
    kit.box((-third, PANE - 7, z1 - 48), (third, PANE - 1, z1 - 42), "Frame", bevel=0.5)
    kit.pane(-third + 2, z0 + 5, third - 2, z1 - 47, PANE - 4)
    kit.pane(-third + 2, z1 - 43, third - 2, z1 - 5, PANE - 4)
    for i in range(1, 5):
        x = -third + i * 2 * third / 5
        kit.box((x - 1, PANE - 5, z1 - 43), (x + 1, PANE - 2, z1 - 5), "Frame", bevel=0.3)
    for side in (-1, 1):  # a diamond of terracotta on each pier
        c = side * w
        points = [(c, 25 * R - 16), (c - side * 12, 25 * R), (c, 25 * R + 16)]
        kit.profile(points, -1, 3.5, "Stone", axis="y", bevel=0.5)


Y_TOP = 24 * R  # 162.6


@model
def LowTop(kit):
    """A parapet with a stepped middle and a band of terracotta."""
    low(kit)
    w = Y_W / 2
    kit.box((-w, -30, 0), (w, 0, 21.4 * R), "Brick", bevel=0)
    kit.run([(-2, 3 * R), (6, 3 * R), (8, 3 * R + 4), (15, 3 * R + 9), (15, 3 * R + 14), (6, 3 * R + 17), (-2, 3 * R + 18)], -w, w, "Stone", bevel=0.5)
    for i in range(3):
        x = (-1 + i) * Y_W / 3
        kit.panel(x - Y_W / 6 + 9, 7.4 * R, x + Y_W / 6 - 9, 19 * R, 0.2, "Brick", depth=2.4, edge=2.4)
        kit.profile([(x - 13, 13.2 * R), (x, 13.2 * R - 15), (x + 13, 13.2 * R), (x, 13.2 * R + 15)], 1, 5, "Stone", axis="y", bevel=0.6)
    kit.run([(-34, 21.4 * R), (6, 21.4 * R), (8, 21.4 * R + 3), (8, 21.4 * R + 12), (-6, Y_TOP), (-34, Y_TOP - 3)], -w, w, "Stone", bevel=0.6)


@model
def LowGable(kit):
    low(kit)
    half = Y_W * 0.6
    ring = [(-half, 0), (half, 0), (half, 34), (half * 0.62, 34), (half * 0.62, 62), (half * 0.3, 84), (-half * 0.3, 84), (-half * 0.62, 62), (-half * 0.62, 34), (-half, 34)]
    kit.profile(ring, -28, 3, "Brick", axis="y", bevel=0.4)
    for a, b in zip(ring[2:-1], ring[3:]):
        (xa, za), (xb, zb) = a, b
        if abs(xa - xb) < 0.1:
            continue
        slope = math.degrees(math.atan2(zb - za, xb - xa)) - 180
        middle = ((xa + xb) / 2, 0, (za + zb) / 2)
        length = math.hypot(xa - xb, za - zb) / 2 + 4
        kit.box((middle[0] - length, -31, middle[2] - 1), (middle[0] + length, 8, middle[2] + 9), "Stone", bevel=1.0, turn=("y", -slope, middle))
    kit.box((-half * 0.4, 2, 24), (half * 0.4, 6, 58), "Stone", bevel=1.0)


# ---------------------------------------------------------------- bay windows, in front of any wall


V_OUT, V_WIDE, V_FACE = 74.0, 96.0, 57.0  # how far it stands out, half its width at the wall and in front


def slab(kit, a, b, s0, s1, d0, d1, z0, z1, slot, bevel=0.4):
    """A box along the line from a to b in plan: from s0 to s1 along it, d0 to d1 cm in front of it."""
    length = math.hypot(b[0] - a[0], b[1] - a[1])
    x, y = (b[0] - a[0]) / length, (b[1] - a[1]) / length
    at = lambda s, d: (a[0] + x * s - y * d, a[1] + y * s + x * d)
    kit.profile([at(s0, d0), at(s1, d0), at(s1, d1), at(s0, d1)], z0, z1, slot, axis="z", bevel=bevel)
    return at


def oriel_ring(grow=0.0):
    """Its outline in plan, from left to right."""
    g = grow
    return [(-V_WIDE - g, 0), (-V_FACE - g * 0.6, V_OUT + g), (V_FACE + g * 0.6, V_OUT + g), (V_WIDE + g, 0)]


@model
def Oriel(kit):
    """A bay window of pressed metal with three sides, one storey of it."""
    kit.paint("Metal", "#cfcac0", rough=0.5)
    ring, high = oriel_ring(), T_H
    z0, z1 = 82.0, 252.0
    kit.quad([(-V_WIDE, 0.5, 0), (V_WIDE, 0.5, 0), (V_WIDE, 0.5, high), (-V_WIDE, 0.5, high)], (0, 1, 0), "Metal")
    for a, b in zip(ring, ring[1:]):
        # Seen from outside the plan runs from left to right, so its outer side is the other one of `slab`.
        a, b = b, a
        length = math.hypot(b[0] - a[0], b[1] - a[1])
        slab(kit, a, b, 0, length, -8, 0, 0, z0, "Metal", bevel=0)
        slab(kit, a, b, 0, length, -8, 0, z1, high, "Metal", bevel=0)
        slab(kit, a, b, 0, 9, -8, 1.5, z0 - 1, z1 + 1, "Metal")
        slab(kit, a, b, length - 9, length, -8, 1.5, z0 - 1, z1 + 1, "Metal")
        slab(kit, a, b, -1, length + 1, -1, 7, z0 - 7, z0, "Metal", bevel=0.8)
        slab(kit, a, b, -1, length + 1, -1, 5, z1, z1 + 8, "Metal", bevel=0.8)
        slab(kit, a, b, -1, length + 1, -1, 8, high - 14, high - 5, "Metal", bevel=0.8)
        slab(kit, a, b, -1, length + 1, -1, 4, 4, 12, "Metal", bevel=0.8)
        slab(kit, a, b, 12, length - 12, -1, 2.4, 22, z0 - 16, "Metal", bevel=1.0)
        slab(kit, a, b, 12, length - 12, -1, 2.4, z1 + 15, high - 20, "Metal", bevel=0.8)
        middle = (z0 + z1) / 2
        for low, top, back in ((z0, middle + 3, -6.5), (middle - 3, z1, -3.5)):  # the two sashes
            slab(kit, a, b, 9, 13, back - 3, back, low, top, "Metal")
            slab(kit, a, b, length - 13, length - 9, back - 3, back, low, top, "Metal")
            slab(kit, a, b, 9, length - 9, back - 3, back, low, low + 5, "Metal")
            at = slab(kit, a, b, 9, length - 9, back - 3, back, top - 5, top, "Metal")
            p, q = at(12, back - 1.8), at(length - 12, back - 1.8)
            fit = 0 if abs(q[0] - p[0]) > abs(q[1] - p[1]) else 1
            lo, hi = sorted((p[fit], q[fit]))
            kit.quad([(*p, low + 4), (*q, low + 4), (*q, top - 4), (*p, top - 4)], (p[0] + q[0], max(p[1] + q[1], 1), 0), "Room", fit=(fit, lo, hi, 2, z0, z1))


@model
def OrielFoot(kit):
    """What carries the lowest one: shelves that grow smaller towards the wall."""
    kit.paint("Metal", "#cfcac0", rough=0.5)
    for z0, z1, grow in ((-9, 0, 5), (-16, -9, 0), (-34, -16, -9), (-54, -34, -24), (-74, -54, -42)):
        k = 1 + grow / V_OUT
        kit.profile([(x * k, max(y * k, 0) if y else -1) for x, y in oriel_ring()], z0, z1, "Metal", axis="z", bevel=1.4 if grow < 0 else 0.8)
    for x in (-40, 40):
        console(kit, x, 13, -92, -16, 46, "Metal")


@model
def OrielTop(kit):
    """A small cornice and a low roof."""
    kit.paint("Metal", "#cfcac0", rough=0.5)
    for z0, z1, grow in ((0, 14, 0), (14, 20, 6), (20, 34, 10), (34, 42, 16)):
        k = 1 + grow / V_OUT
        kit.profile([(x * k, y * k if y else -1) for x, y in oriel_ring()], z0, z1, "Metal", axis="z", bevel=0.8)
    bm = bmesh.new()
    k = 1 + 13 / V_OUT
    low, high = [bm.verts.new((x * k, y * k, 42)) for x, y in oriel_ring()], [bm.verts.new((x * 0.62, 0, 74)) for x in (-V_WIDE, -V_FACE, V_FACE, V_WIDE)]
    for i in range(3):
        bm.faces.new((low[i], low[i + 1], high[i + 1], high[i]))
    kit.sheet(bm, lambda c: (c.x * (abs(c.x) > 50), 1, 1), "Metal", smooth=False)


# ---------------------------------------------------------------- side walls, where the house next door is lower


W_SIDE, H_SIDE = 600.0, 45 * R


def common_brick(kit):
    kit.brick("Brick", "brick_wall_10", tinted=True)
    kit.plain("Stone", "#6f6a62", 0.85)
    return kit


def bare(kit, wide, high):
    common_brick(kit)
    kit.quad([(-wide / 2, 0, 0), (wide / 2, 0, 0), (wide / 2, 0, high), (-wide / 2, 0, high)], (0, 1, 0), "Brick")


@model
def SideWall(kit):
    """Plain brick, 600 long and one storey high."""
    bare(kit, W_SIDE, H_SIDE)


@model
def SideWallFlat(kit):
    bare(kit, W_SIDE, H_SIDE / 3)


@model
def SideWallNarrow(kit):
    bare(kit, W_SIDE / 3, H_SIDE)


@model
def SideWallSmall(kit):
    bare(kit, W_SIDE / 3, H_SIDE / 3)


@model
def SideWallWindows(kit):
    """The same with two small windows under low arches."""
    common_brick(kit)
    frame_paint(kit, "#4c4a46", tinted=False)
    holes = [(x - B * 2, 12 * R, x + B * 2, 32 * R, 9) for x in (-150, 160)]
    kit.wall(-W_SIDE / 2, 0, W_SIDE / 2, H_SIDE, holes, "Brick", depth=18)
    for x0, z0, x1, z1, rise in holes:
        kit.arch(x0, x1, z1, rise, 2 * R, -3, 1.0, "Brick", stones=11, stand=True)
        stone_sill(kit, B * 2.3, z0, x=(x0 + x1) / 2)
        kit.sash(x0, z0, x1, z1, PANE, grid=(2, 1), rise=rise)
        for i in range(6):  # bars against burglars
            x = x0 + 7 + i * (x1 - x0 - 14) / 5
            kit.rod((x, 4, z0 - 4), (x, 4, z1 + 4), 0.9, "Frame", sides=6)
        for z in (z0 + 10, z1 - 12):
            kit.box((x0 - 6, 2.4, z), (x1 + 6, 5.2, z + 3), "Frame", bevel=0.4, grain="x")


@model
def SideFlue(kit):
    """A chimney that runs up the side wall, one storey of it."""
    common_brick(kit)
    kit.box((-64, -2, 0), (64, 26, H_SIDE), "Brick", bevel=0.4, skip="-z+z")


@model
def SideFlueTop(kit):
    """Its end over the roof, with four pots."""
    common_brick(kit)
    kit.plain("Pot", "#8a4a33", 0.9)
    kit.box((-64, -26, 0), (64, 26, 236), "Brick", bevel=0.5)
    for z, out in ((180, 3), (188, 6), (226, 5)):
        kit.box((-64 - out, -26 - out, z), (64 + out, 26 + out, z + 8), "Brick", bevel=0.5)
    kit.box((-68, -30, 234), (68, 30, 244), "Stone", bevel=1.0)
    for i in range(4):
        kit.lathe((-45 + i * 30, 0, 243), [(0, 0), (12, 0), (11, 6), (9.5, 10), (9, 40), (11, 42), (11, 47), (8, 47), (8, 30), (0, 30)], "Pot", sides=16)


# ---------------------------------------------------------------- on the roofs


@model
def RoofBillboard(kit, half=305.0, high=305.0):
    """A board on a steel frame, seen from the street. Stands on the deck, its face at y = 0."""
    kit.plain("Iron", "#4a4643", 0.65, metal=0.5)
    kit.paint("Board", "#d3d0c7", rough=0.55)
    kit.plain("Lamp", "#ffe9c6", 0.4, glow=(5.0, 4.2, 3.0))
    low = 215.0
    kit.box((-half, -6, low), (half, 0, low + high), "Board", bevel=0.3)
    kit.frame(-half - 7, low - 7, half + 7, low + high + 7, -9, 5, 9, "Iron", bevel=0.8)
    posts = [-half + 30, -half / 3, half / 3, half - 30]
    for x in posts:
        kit.box((x - 5, -20, 0), (x + 5, -9, low + high - 20), "Iron", bevel=0.6)
        kit.box((x - 4, -150, 0), (x + 4, -141, 60), "Iron", bevel=0.6)
        kit.rod((x, -146, 40), (x, -15, low + high * 0.72), 4.0, "Iron", sides=6)
        kit.rod((x, -146, 40), (x, -15, low - 60), 3.0, "Iron", sides=6)
        kit.box((x - 12, -158, 0), (x + 12, 0, 7), "Iron", bevel=0.6)
    for z in (70, low - 12, low + high * 0.5, low + high - 30):
        kit.box((-half + 20, -17, z), (half - 20, -11, z + 7), "Iron", bevel=0.5, grain="x")
    for a, b in zip(posts, posts[1:]):
        kit.rod((a, -14, 8), (b, -14, low - 14), 2.2, "Iron", sides=6)
        kit.rod((b, -14, 8), (a, -14, low - 14), 2.2, "Iron", sides=6)
    # A walk below the board and lamps on arms.
    kit.box((-half, 4, low - 40), (half, 62, low - 36), "Iron", bevel=0.4, grain="x")
    for x in posts:
        kit.box((x - 3, -12, low - 46), (x + 3, 62, low - 40), "Iron", bevel=0.5)
    kit.rod((-half, 60, low + 52), (half, 60, low + 52), 1.8, "Iron", sides=6)
    for i in range(9):
        x = -half + 4 + i * (2 * half - 8) / 8
        kit.rod((x, 60, low - 38), (x, 60, low + 52), 1.5, "Iron", sides=6)
    for i in range(4):
        x = -half * 0.75 + i * half * 0.5
        kit.rod((x, 60, low - 34), (x, 104, low - 22), 1.6, "Iron", sides=6)
        kit.box((x - 22, 94, low - 24), (x + 22, 116, low - 12), "Iron", bevel=1.2)
        kit.quad([(x - 19, 96, low - 11.6), (x + 19, 96, low - 11.6), (x + 19, 114, low - 11.6), (x - 19, 114, low - 11.6)], (0, 0, 1), "Lamp")


@model
def RoofHouse(kit):
    """The top storey that stands back: lift machines and a tank behind brick walls. 640 wide, 440 deep, 430 high."""
    kit.brick("Brick", "brick_wall_13", tinted=True)
    kit.plain("Stone", "#8b867b", 0.8)
    kit.plain("Iron", "#4b4f50", 0.5, metal=0.6)
    w, d, h = 320.0, 440.0, 430.0
    kit.wall(-w, 0, w, h, [(-220, 150, -110, 290), (110, 150, 220, 290)], "Brick", depth=20)
    for side in (-1, 1):
        kit.quad([(side * w, 0, 0), (side * w, -d, 0), (side * w, -d, h), (side * w, 0, h)], (side, 0, 0), "Brick")
    kit.quad([(-w, -d, 0), (w, -d, 0), (w, -d, h), (-w, -d, h)], (0, -1, 0), "Brick")
    kit.quad([(-w, 0, h - 40), (w, 0, h - 40), (w, -d, h - 40), (-w, -d, h - 40)], (0, 0, 1), "Iron")
    for a, b in (((-w - 5, -14, h), (w + 5, 7, h + 12)), ((-w - 5, -d - 7, h), (w + 5, -d + 14, h + 12)), ((-w - 5, -d + 14, h), (-w + 16, -14, h + 12)), ((w - 16, -d + 14, h), (w + 5, -14, h + 12))):
        kit.box(a, b, "Stone", bevel=0.8)
    for y0, y1, way in ((-14, -14, -1), (-d + 14, -d + 14, 1)):  # the inner side of its low wall
        kit.quad([(-w, y0, h - 40), (w, y1, h - 40), (w, y1, h), (-w, y0, h)], (0, way, 0), "Brick")
    for x, way in ((-w + 16, 1), (w - 16, -1)):
        kit.quad([(x, 0, h - 40), (x, -d, h - 40), (x, -d, h), (x, 0, h)], (way, 0, 0), "Brick")
    for x0 in (-220, 110):
        kit.quad([(x0, -18, 150), (x0 + 110, -18, 150), (x0 + 110, -18, 290), (x0, -18, 290)], (0, 1, 0), "Iron")
        for i in range(12):
            z = 153 + i * 11.6
            kit.box((x0, -15, z), (x0 + 110, -5, z + 1.2), "Iron", bevel=0, turn=("x", -35, (0, -10, z)))
        stone_sill(kit, 62, 150, x=x0 + 55)
    kit.box((-46, -2, 0), (46, 5, 218), "Stone", bevel=0.8)
    kit.box((-39, 3, 2), (39, 7, 210), "Iron", bevel=0.6)
    for z in (330, 345):
        kit.box((-w, -2, z), (w, 4, z + R), "Brick", bevel=0.4)


def build(name):
    """One model, from nothing to the files."""
    kit = fronts.Kit(name, seed=sum(map(ord, name)))
    if "WhiteBayBalcony" in name:
        _panel(kit)
    MODELS[name](kit)
    return kit.finish(PACKAGE, title=" ".join(w for w in name.split("Front") if w))


if __name__ == "__main__":
    asked = sys.argv[1:]
    if not asked:
        print(*MODELS, sep="\n")
    for name in MODELS:
        if "all" in asked or any(name.startswith(a) or name.startswith("Front" + a) for a in asked):
            build(name)
