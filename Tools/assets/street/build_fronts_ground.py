"""Ground floors without lettering or goods: wooden and metal shop fronts whose colour the game picks, awnings, and the ground floors
that belong to one kind of house (iron loft, stone office, brick loft, white apartments, brownstone). Runs in Blender's Python:

    /opt/bl/bin/python -I Tools/assets/street/build_fronts_ground.py [names or all]

Each is 406.4 high and stands on the pavement, bottom middle at the origin, wall plane at y = 0. One can't look into them: behind
their panes is the game's own room. Shops one can look into are in build_fronts_shops.py.
"""
import math
import pathlib
import random
import sys

sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent)]
import build_fronts as walls
import fronts_lib as fronts
from build_fronts import console, corona, ends, entablature, stone_sill
from fronts_lib import BRICK as B, GROUND as G, ROW as R, arc_points

import bmesh

PACKAGE = "fronts_ground"
MODELS = {}


def model(function):
    MODELS["Front" + function.__name__] = function
    return function


def close_up(kit, half, slot):
    """Both sides, from the wall back to where the house itself begins."""
    for side in (-1, 1):
        x = side * half
        kit.quad([(x, -205, 0), (x, 0, 0), (x, 0, G), (x, -205, G)], (side, 0, 0), slot)


def lights(kit, x0, z0, x1, z1, y, slot, across=1, up=1, bar=3.0, thick=4.0, whole=None, edge=None):
    """Panes in a frame with bars between them."""
    e = edge or bar
    kit.frame(x0, z0, x1, z1, y - thick, y, e, slot, bevel=0.4)
    for i in range(1, across):
        x = x0 + (x1 - x0) * i / across
        kit.box((x - bar / 2, y - thick + 0.4, z0 + 1), (x + bar / 2, y - 0.4, z1 - 1), slot, bevel=0.4)
    for i in range(1, up):
        z = z0 + (z1 - z0) * i / up
        kit.box((x0 + 1, y - thick + 0.5, z - bar / 2), (x1 - 1, y - 0.5, z + bar / 2), slot, bevel=0.4, grain="x")
    kit.pane(x0 + e - 0.5, z0 + e - 0.5, x1 - e + 0.5, z1 - e + 0.5, y - thick * 0.6, whole=whole)


def door(kit, x0, z0, x1, z1, y, slot, metal="Metal", glass_from=0.36, leaves=1, handle=1):
    """One or two leaves, panels below and glass above. `handle` 1 is on the right."""
    wide = (x1 - x0) / leaves
    for n in range(leaves):
        a, b = x0 + n * wide + 0.4, x0 + (n + 1) * wide - 0.4
        middle = z0 + (z1 - z0) * glass_from
        kit.box((a, y - 5, z0 + 0.6), (b, y, middle), slot, bevel=0.5)
        kit.panel(a + 9, z0 + 24, b - 9, middle - 6, y, slot, depth=1.4, edge=2.5)
        kit.frame(a, middle - 0.4, b, z1 - 0.5, y - 5, y, 9.0, slot, bevel=0.5, bottom=6)
        kit.pane(a + 8.5, middle + 5, b - 8.5, z1 - 9, y - 3)
        kit.box((a + 2, y, z0 + 3), (b - 2, y + 0.5, z0 + 19), metal, bevel=0.1)
        side = (1 if n == 0 else -1) if leaves == 2 else handle
        x = (b - 4.5) if side > 0 else (a + 4.5)
        kit.rod((x, y + 4.5, z0 + 92), (x, y + 4.5, z0 + 122), 1.0, metal, sides=8)
        for z in (95, 119):
            kit.rod((x, y - 0.5, z0 + z), (x, y + 4.5, z0 + z), 0.7, metal, sides=6)


def recess(kit, x0, x1, deep, high, floor="Stone", sides="Wood", y=0.0):
    """Floor, ceiling and back of an entrance that lies behind the wall."""
    kit.quad([(x0, y, 0.6), (x1, y, 0.6), (x1, y - deep, 0.6), (x0, y - deep, 0.6)], (0, 0, 1), floor)
    kit.quad([(x0, y, high), (x1, y, high), (x1, y - deep, high), (x0, y - deep, high)], (0, 0, -1), sides)


# ---------------------------------------------------------------- shop fronts of wood


def wooden(kit, half, inner):
    kit.paint("Wood", "#d8d4ca", rough=0.4)
    kit.plain("Stone", "#4b4844", 0.7)
    kit.plain("Metal", "#8a7242", 0.35, metal=1.0)
    kit.plain("Board", "#cbbf9f", 0.6)
    close_up(kit, half, "Stone")
    kit.box((-half, -20, 0), (half, 2, 13), "Stone", bevel=0.6)
    for a, b, z in ((-half, -inner, 13), (inner, half, 13), (-inner, inner, 313)):
        kit.quad([(a, -22, z), (b, -22, z), (b, -22, G), (a, -22, G)], (0, 1, 0), "Stone")
    # Pilasters with a panel, a foot and a bracket at the end of the sign.
    for side in (-1, 1):
        x = side * (half - 13)
        kit.box((x - 13, -20, 13), (x + 13, 6, 318), "Wood", bevel=0.8)
        kit.box((x - 13, -6, 13), (x + 13, 9, 40), "Wood", bevel=1.0)
        kit.panel(x - 8, 52, x + 8, 288, 6, "Wood", depth=1.2, edge=2)
        kit.box((x - 13, -6, 300), (x + 13, 9.5, 306), "Wood", bevel=1.0)
        console(kit, x, 19, 312, 374, 27, "Wood", belly=0.5)
    # Sign board, leaning a little forward, and the cornice.
    kit.box((-half, -20, 312), (half, 4, 372), "Wood", bevel=0)
    kit.run([(3, 318), (6, 318), (11, 366), (3, 366)], -half + 25, half - 25, "Board", bevel=0.4)
    for z, y in ((315, 7), (366, 12)):
        kit.box((-half + 24, 2, z - 2), (half - 24, y + 2, z + 3), "Wood", bevel=0.9, grain="x")
    kit.run([(-20, 372), (16, 372), (16, 377), (22, 380), (24, 388), (30, 393), (30, 400), (-20, G)], -half, half, "Wood", bevel=0.4)
    kit.teeth(-half + 24, half - 24, 366, 372, 4, 15, "Wood", wide=5, gap=5)


def show_window(kit, x0, x1, y=-3.0, transom=4, slot="Wood"):
    """The big pane over a panelled riser, small lights over it."""
    kit.box((x0, y - 12, 13), (x1, y + 2, 64), slot, bevel=0)
    n = max(1, round((x1 - x0) / 75))
    for i in range(n):
        a, b = x0 + (x1 - x0) * i / n, x0 + (x1 - x0) * (i + 1) / n
        kit.panel(a + 5, 20, b - 5, 57, y + 2, slot, depth=1.6, edge=3)
    kit.run([(y - 12, 62), (y + 6, 62), (y + 6, 65), (y + 3, 69), (y - 12, 70)], x0, x1, slot, bevel=0.4)
    lights(kit, x0, 69, x1, 262, y, slot, across=max(1, round((x1 - x0) / 170)), bar=4, whole=(x0, 69, x1, 312), edge=5)
    kit.box((x0, y - 6, 260), (x1, y + 4, 268), slot, bevel=0.8, grain="x")
    lights(kit, x0, 267, x1, 313, y, slot, across=transom, bar=2.4, whole=(x0, 69, x1, 312), edge=4)


@model
def ShopWood480(kit, half=240.0, wing=151.0):
    """A shop of about 1890: windows at both sides of a door that lies back."""
    inner = half - 26 - wing
    wooden(kit, half, inner)
    show_window(kit, -half + 26, -inner, transom=5)
    show_window(kit, inner, half - 26, transom=5)
    # The recess: slanted windows, a door, a lamp.
    deep, narrow = 82.0, max(inner - 20.0, 46.0)
    recess(kit, -inner, inner, deep, 312)
    for side in (-1, 1):
        a, b = (side * inner, -3.0), (side * narrow, -deep)
        for z0, z1, slot in ((0.6, 64, "Wood"), (258, 268, "Wood"), (308, 313, "Wood")):
            kit.quad([(a[0], a[1], z0), (b[0], b[1], z0), (b[0], b[1], z1), (a[0], a[1], z1)], (-side, 0.1, 0), slot)
        kit.quad([(a[0], a[1], 64), (b[0], b[1], 64), (b[0], b[1], 308), (a[0], a[1], 308)], (-side, 0.1, 0), "Room", fit=(1, -deep, -3, 2, 64, 312))
        for t in (0.0, 1.0):
            x, y = a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t
            kit.box((x - 3, y - 3, 0), (x + 3, y + 3, 313), "Wood", bevel=0.8)
    w = 46.0
    kit.box((-narrow, -deep - 6, 0), (-w, -deep, 313), "Wood", bevel=0.6)
    kit.box((w, -deep - 6, 0), (narrow, -deep, 313), "Wood", bevel=0.6)
    door(kit, -w, 1.0, w, 226, -deep, "Wood")
    lights(kit, -w, 230, w, 312, -deep, "Wood", bar=3, edge=6)
    kit.box((-w, -deep - 5, 224), (w, -deep + 2, 232), "Wood", bevel=0.8)


@model
def ShopWood380(kit):
    ShopWood480(kit, half=190.0, wing=106.0)


# ---------------------------------------------------------------- shop fronts of metal, about 1965


@model
def ShopMetal480(kit, half=240.0, at_right=True):
    """Thin aluminium, a riser of glazed tiles, a flat sign box over the whole width, a box for the shutter below it."""
    kit.paint("Tile", "#d4d6d2", rough=0.15)
    kit.plain("Metal", "#a3a6a8", 0.35, metal=0.9)
    kit.plain("Stone", "#6d6a65", 0.8)
    kit.plain("Board", "#e4e1d8", 0.35)
    close_up(kit, half, "Stone")
    kit.quad([(-half, -34, 0), (half, -34, 0), (half, -34, G), (-half, -34, G)], (0, 1, 0), "Stone")
    for side in (-1, 1):
        a, b = sorted((side * half, side * (half - 24)))
        kit.box((a, -34, 0), (b, 2, 312), "Tile", bevel=0.5)
    y, w = -20.0, half - 24
    door_wide = 98.0
    d0, d1 = (w - door_wide, w) if at_right else (-w, -w + door_wide)
    s0, s1 = (-w, d0) if at_right else (d1, w)
    kit.box((s0, -34, 0), (s1, y + 1, 46), "Tile", bevel=0.4)
    kit.box((s0, -34, 45), (s1, y + 5, 49), "Metal", bevel=0.4, grain="x")
    panes = max(2, round((s1 - s0) / 125))
    lights(kit, s0, 49, s1, 268, y, "Metal", across=panes, bar=4.5, whole=(s0, 49, s1, 268), edge=4.5)
    kit.quad([(d0, 2, 0.6), (d1, 2, 0.6), (d1, -34, 0.6), (d0, -34, 0.6)], (0, 0, 1), "Stone")
    kit.frame(d0, 0, d1, 268, y - 6, y, 5, "Metal", bevel=0.4, bottom=0)
    kit.frame(d0 + 5, 1, d1 - 5, 214, y - 5, y - 1, 7, "Metal", bevel=0.4, bottom=24)
    kit.pane(d0 + 11, 24, d1 - 11, 208, y - 3)
    kit.box((d0, y - 5, 213), (d1, y - 0.5, 219), "Metal", bevel=0.4)
    kit.pane(d0 + 4, 218, d1 - 4, 264, y - 3)
    kit.box((d0 + 8, y - 0.5, 98), (d1 - 8, y + 5, 103), "Metal", bevel=1.4, grain="x")
    # The box of the shutter with its rails, then the sign.
    kit.box((-w, -24, 268), (w, 7, 312), "Metal", bevel=1.0, grain="x")
    for i in range(1, 5):
        kit.box((-w + 2, 6.6, 268 + i * 9), (w - 2, 7.6, 269 + i * 9), "Metal", bevel=0)
    for x in (-w + 2.5, w - 2.5):
        kit.box((x - 2.5, -8, 0), (x + 2.5, 0, 268), "Metal", bevel=0.4)
    kit.box((-half + 3, -4, 312), (half - 3, 24, 392), "Metal", bevel=0.8)
    kit.box((-half + 7, 20, 316), (half - 7, 25.5, 388), "Tile", bevel=0.4)
    kit.box((-half + 34, 24, 330), (half - 34, 27, 374), "Board", bevel=0.4)
    kit.box((-half, -34, 392), (half, 5, G), "Stone", bevel=0.4)


@model
def ShopMetal600(kit):
    ShopMetal480(kit, half=300.0, at_right=False)


@model
def ShopMetal380(kit):
    ShopMetal480(kit, half=190.0)


# ---------------------------------------------------------------- awnings


def canvas(kit):
    kit.paint("Canvas", "#d6d1c4", rough=0.9)
    kit.plain("Metal", "#77797a", 0.5, metal=0.8)


@model
def AwningShed(kit, half=120.0):
    """A slope of cloth on a frame, with a valance that hangs in scallops. 240 wide, top edge at the origin."""
    canvas(kit)
    out, drop = 104.0, -52.0
    n = 12
    for shift, way in ((0.0, 1), (-1.0, -1)):  # cloth has two sides
        bm = bmesh.new()
        rows = []
        for t in (0.0, 0.5, 1.0):
            rows.append([bm.verts.new((-half + 2 * half * i / n, 2 + out * t, drop * t - (3.0 * math.sin(math.pi * t)) + shift)) for i in range(n + 1)])
        for a, b in zip(rows, rows[1:]):
            for i in range(n):
                bm.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
        kit.sheet(bm, (0, 0.5 * way, way), "Canvas")
        bm = bmesh.new()
        steps = 6
        top = [bm.verts.new((-half + 2 * half * i / (n * steps), out + 2 + shift * 0.6, drop + shift)) for i in range(n * steps + 1)]
        low = [bm.verts.new((v.co.x, v.co.y, drop - 15 - 7 * abs(math.sin(math.pi * i / steps)))) for i, v in enumerate(top)]
        for i in range(n * steps):
            bm.faces.new((top[i], top[i + 1], low[i + 1], low[i]))
        kit.sheet(bm, (0, way, 0), "Canvas")
    for side in (-1, 1):  # closed at the sides
        x = side * half
        for shift in (0.0, -0.8 * side):
            kit.quad([(x + shift, 2, 0), (x + shift, out + 2, drop), (x + shift, out + 2, drop - 16), (x + shift, 2, drop - 16)], (side if not shift else -side, 0, 0), "Canvas")
        kit.rod((x * 0.985, 0, drop - 12), (x * 0.985, out, drop - 12), 1.3, "Metal", sides=8)
    kit.rod((-half + 2, out, drop - 2), (half - 2, out, drop - 2), 1.3, "Metal", sides=8)
    kit.box((-half, -1, -6), (half, 5, 3), "Metal", bevel=0.6, grain="x")


@model
def AwningRound(kit, half=120.0):
    """A quarter barrel of cloth with closed ends."""
    canvas(kit)
    out, high, n = 92.0, 78.0, 9
    ring = [(2 + out * math.sin(math.pi / 2 * i / n), high * math.cos(math.pi / 2 * i / n) - high) for i in range(n + 1)] + [(2 + out, -high - 16)]
    for shift, way in ((0.0, 1), (-0.9, -1)):
        bm = bmesh.new()
        rows = [[bm.verts.new((x, y + shift * 0.7, z + shift * 0.7)) for x in (-half, 0, half)] for y, z in ring]
        for a, b in zip(rows, rows[1:]):
            for i in range(2):
                bm.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
        kit.sheet(bm, lambda c, w=way: (0, w, w * (1 if c.z > -high else 0.0)), "Canvas")
    for side in (-1, 1):
        for shift in (0.0, -0.8 * side):
            bm = bmesh.new()
            bm.faces.new([bm.verts.new((side * half + shift, y, z)) for y, z in ring + [(2, -high - 16)]])
            kit.sheet(bm, (side if not shift else -side, 0, 0), "Canvas", smooth=False)
    kit.rod((-half + 2, out, -high - 12), (half - 2, out, -high - 12), 1.3, "Metal", sides=8)


# ---------------------------------------------------------------- ground floors of whole houses


@model
def GroundIron(kit):
    """Between two iron columns: a shop window as high as the storey. As wide as a bay of the iron loft."""
    walls.iron(kit)
    w, top = walls.I_W / 2, 340.0
    half = w - 20
    close_up(kit, w, "Iron")
    kit.quad([(-w, -26, 0), (w, -26, 0), (w, -26, G), (-w, -26, G)], (0, 1, 0), "Iron")
    for side in (-1, 1):
        a, b = sorted((side * w, side * half))
        kit.box((a, -26, 0), (b, 0, top), "Iron", bevel=0.6)
    kit.box((-half, -26, 0), (half, -4, 52), "Iron", bevel=0)
    for i in range(3):
        x = (-1 + i) * half * 0.66
        kit.panel(x - half * 0.29, 8, x + half * 0.29, 44, -4, "Iron", depth=2, edge=3)
    kit.run([(-26, 50), (3, 50), (3, 54), (0, 57), (-26, 58)], -half, half, "Iron", bevel=0.4)
    lights(kit, -half, 57, half, 252, -8, "Iron", across=2, bar=5, whole=(-half, 57, half, top), edge=6)
    kit.box((-half, -14, 250), (half, 0, 260), "Iron", bevel=1.0, grain="x")
    lights(kit, -half, 259, half, top, -8, "Iron", across=4, bar=3, whole=(-half, 57, half, top), edge=5)
    entablature(kit, -w, w, top, G, 40, "Iron")


@model
def GroundIronDoor(kit):
    """The same bay with tall double doors on two steps."""
    walls.iron(kit)
    kit.plain("Stone", "#77736c", 0.8)
    kit.plain("Metal", "#8a7242", 0.35, metal=1.0)
    w, top = walls.I_W / 2, 340.0
    half, y = w - 20, -40.0
    close_up(kit, w, "Iron")
    for side in (-1, 1):
        a, b = sorted((side * w, side * half))
        kit.box((a, -46, 0), (b, 0, top), "Iron", bevel=0.6)
    kit.box((-half, -46, 0), (half, 34, 14), "Stone", bevel=1.0)
    kit.box((-half, -46, 14), (half, 4, 28), "Stone", bevel=1.0)
    d = 66.0
    for side in (-1, 1):  # narrow windows beside the doors
        a, b = sorted((side * half, side * (d + 8)))
        kit.box((a, y - 6, 28), (b, y, 92), "Iron", bevel=0)
        kit.panel(a + 4, 36, b - 4, 86, y, "Iron", depth=1.4, edge=2.5)
        lights(kit, a, 90, b, 258, y, "Iron", bar=3, edge=5)
        a, b = sorted((side * d, side * (d + 8)))
        kit.box((a, y - 6, 28), (b, y + 3, 262), "Iron", bevel=0.8)
    door(kit, -d, 28, d, 256, y, "Iron", leaves=2)
    kit.box((-half, y - 6, 256), (half, y + 5, 266), "Iron", bevel=1.0, grain="x")
    lights(kit, -half, 265, half, top, y, "Iron", across=3, bar=3, edge=5)
    kit.quad([(-half, 0, top), (half, 0, top), (half, y, top), (-half, y, top)], (0, 0, -1), "Iron")
    entablature(kit, -w, w, top, G, 40, "Iron")


def stone_base(kit):
    walls.office(kit)
    kit.plain("Granite", "#3b3a3a", 0.35)
    kit.plain("Bronze", "#4a3a26", 0.4, metal=0.9)
    w, half = walls.O_W / 2, walls.O_W / 2 - walls.O_PIER
    close_up(kit, w, "Stone")
    for side in (-1, 1):
        a, b = sorted((side * w, side * half))
        kit.box((a, -30, 58), (b, walls.O_OUT, 338), "Stone", bevel=0)
        kit.box((a, -30, 0), (b, walls.O_OUT + 5, 58), "Granite", bevel=1.2)
        for i in range(6):
            z = 60 + i * 46
            kit.box((a + (0 if side < 0 else 1.0), -2, z + 1.2), (b - (1.0 if side < 0 else 0), walls.O_OUT + 4, z + 44.8), "Stone", bevel=2.2)
    kit.run([(-30, 338), (walls.O_OUT + 3, 338), (walls.O_OUT + 3, 346), (walls.O_OUT + 7, 349), (walls.O_OUT + 7, 352), (walls.O_OUT + 2, 354), (walls.O_OUT + 2, 384), (walls.O_OUT + 8, 388),
             (walls.O_OUT + 14, 394), (walls.O_OUT + 14, 402), (-30, G)], -w, w, "Stone", bevel=0.4)
    return w, half


@model
def GroundOffice(kit):
    """Stone piers in blocks, a shop window in bronze between them."""
    w, half = stone_base(kit)
    kit.box((-half, -30, 0), (half, -2, 46), "Granite", bevel=0.8)
    lights(kit, -half, 46, half, 262, -8, "Bronze", across=2, bar=4, whole=(-half, 46, half, 338), edge=6)
    kit.box((-half, -14, 260), (half, 2, 274), "Bronze", bevel=1.0, grain="x")
    lights(kit, -half, 273, half, 338, -8, "Bronze", across=6, bar=2.4, whole=(-half, 46, half, 338), edge=5)
    for i in range(6):  # a lattice before the upper lights
        x0, x1 = -half + 2 * half * i / 6, -half + 2 * half * (i + 1) / 6
        for (a, b), (c, d) in (((x0, 276), (x1, 335)), ((x0, 335), (x1, 276))):
            kit.rod((a, -6.5, b), (c, -6.5, d), 0.7, "Bronze", sides=6)
    kit.quad([(-half, -30, 338), (half, -30, 338), (half, 2, 338), (-half, 2, 338)], (0, 0, -1), "Stone")


@model
def GroundOfficeDoor(kit):
    """The entrance of the office house: a tall frame of stone with a shelf on brackets, bronze doors, a lantern at each side."""
    w, half = stone_base(kit)
    kit.plain("Lamp", "#ffd9a0", 0.4, glow=(6.0, 3.9, 2.0))
    y, d = -52.0, 82.0
    recess(kit, -half, half, -y, 338, floor="Granite", sides="Stone")
    for side in (-1, 1):
        a, b = sorted((side * half, side * d))
        kit.box((a, -60, 0), (b, 10, 300), "Stone", bevel=1.4)
        kit.box((a, -60, 0), (b, 13, 58), "Granite", bevel=1.2)
        console(kit, side * (d + 13), 18, 262, 306, 34, "Stone", belly=0.5)
    kit.box((-half, -60, 288), (half, 12, 306), "Stone", bevel=1.2)
    kit.run([(-60, 306), (32, 306), (32, 312), (38, 316), (38, 324), (-60, 330)], -half, half, "Stone", bevel=0.5)
    door(kit, -d + 8, 1, d - 8, 222, y, "Bronze", metal="Bronze", leaves=2, glass_from=0.2)
    kit.frame(-d, 0, d, 288, y - 8, y + 3, 8, "Bronze", bevel=0.8, bottom=0)
    kit.box((-d, y - 6, 221), (d, y + 3, 232), "Bronze", bevel=1.0, grain="x")
    lights(kit, -d + 7, 231, d - 7, 281, y, "Bronze", across=5, bar=2.4)
    for side in (-1, 1):
        x = side * (w - 21)
        kit.box((x - 6, 26, 200), (x + 6, 36, 206), "Bronze", bevel=0.8)
        kit.lathe((x, 42, 196), [(0, 0), (4, 1), (6, 5), (9, 9), (11, 11), (0, 11)], "Bronze", sides=8)
        kit.lathe((x, 42, 207), [(0, 0), (9, 0), (11.5, 34), (0, 34)], "Lamp", sides=8)
        kit.lathe((x, 42, 241), [(0, 0), (13, 0), (12, 4), (5, 13), (2, 15), (1.6, 22), (0, 23)], "Bronze", sides=8)


def loft_base(kit):
    walls.loft(kit)
    w, half = walls.L_W / 2, B * 7.5
    close_up(kit, w, "Brick")
    for side in (-1, 1):
        for back, out in ((B * 1.75, 13), (B * 1.0, 19)):
            a, b = sorted((side * w, side * (w - back)))
            kit.box((a, -2, 0), (b, out, G), "Brick", bevel=0.5, skip="-z+z")
        a, b = sorted((side * w, side * (w - B * 1.75)))
        kit.box((a, -2, 0), (b, 22, 44), "Stone", bevel=1.4)
    kit.run([(-24, G - 26), (20, G - 26), (20, G - 20), (26, G - 16), (26, G - 7), (18, G - 3), (-24, G)], -w, w, "Stone", bevel=0.5)
    return w, half


@model
def GroundLoftGate(kit):
    """Where trucks unload: a steel shutter under an iron beam, a sheet metal roof on struts, posts against the wheels."""
    w, half = loft_base(kit)
    kit.paint("Steel", "#8b9192", rough=0.55)
    kit.slots["Steel"]["factors"].pop("tinted")
    kit.plain("Iron", "#3d3a38", 0.6, metal=0.6)
    kit.plain("Yellow", "#a8862a", 0.6)
    top, half = 48 * R, B * 7.5
    kit.wall(-w, 0, w, G - 20, [(-half, 0.0, half, top)], "Brick", depth=30)
    kit.box((-half - 16, -24, top), (half + 16, 6, top + 26), "Iron", bevel=0)
    for z in (top, top + 23):
        kit.box((-half - 16, -10, z), (half + 16, 9, z + 3), "Iron", bevel=0.4, grain="x")
    for i in range(7):
        kit.lathe((-half + i * half / 3, 6, top + 13), [(0, 0), (4, 0), (4, 3), (2, 5), (0, 5)], "Iron", sides=8, axis="y")
    # Slats, slightly round.
    n = 26
    for i in range(n):
        z0, z1 = i * top / n, (i + 1) * top / n
        kit.run([(-24, z0), (-20, z0), (-17.4, (z0 + z1) / 2), (-20, z1), (-24, z1)], -half, half, "Steel", bevel=0)
    for side in (-1, 1):
        a, b = sorted((side * half, side * (half - 9)))
        kit.box((a, -26, 0), (b, -6, top), "Iron", bevel=0.6)
        kit.lathe((side * (half + 2), 34, 0), [(0, 0), (8.4, 0), (8.4, 92), (7, 97), (3, 100), (0, 100.6)], "Yellow", sides=16)
    # The roof over it.
    z, out = top + 40, 126.0
    bm = bmesh.new()
    waves = 54
    rows = [[bm.verts.new((-half - 20 + (2 * half + 40) * i / waves, y, zz + (1.6 if i % 2 else -1.6))) for i in range(waves + 1)] for y, zz in ((0, z + 8), (out, z - 10))]
    for i in range(waves):
        bm.faces.new((rows[0][i], rows[0][i + 1], rows[1][i + 1], rows[1][i]))
    copy = bm.copy()
    kit.sheet(bm, (0, 0, 1), "Steel", smooth=False)
    bmesh.ops.translate(copy, vec=(0, 0, -0.8), verts=copy.verts[:])
    kit.sheet(copy, (0, 0, -1), "Steel", smooth=False)
    kit.box((-half - 21, out - 5, z - 24), (half + 21, out, z - 8), "Iron", bevel=0.5, grain="x")
    for x in (-half - 17, -half / 3, half / 3, half + 17):
        kit.box((x - 3, 0, z - 9), (x + 3, out - 3, z - 3), "Iron", bevel=0.4, turn=("x", -8, (x, 0, z)))
        kit.rod((x, 2, z - 54), (x, out * 0.62, z - 12), 2.0, "Iron", sides=8)


@model
def GroundLoft(kit):
    """A wide steel window over a low wall of brick."""
    w, half = loft_base(kit)
    walls.frame_paint(kit, "#56645b", tinted=False)
    z0, z1 = 15 * R, 50 * R
    kit.wall(-w, 0, w, G - 20, [(-half, z0, half, z1)], "Brick", depth=24)
    stone_sill(kit, half + 8, z0, out=8, high=14)
    kit.box((-half - 14, -10, z1), (half + 14, 4, z1 + 3 * R), "Stone", bevel=0.8)
    lights(kit, -half, z0, half, z1, -13, "Frame", across=8, up=5, bar=1.8, whole=(-half, z0, half, z1), edge=4)
    for i in (1, 2, 3):
        x = -half + half * i / 2
        kit.box((x - 2.2, -18, z0), (x + 2.2, -11, z1), "Frame", bevel=0.4)


def white_base(kit):
    walls.white(kit)
    w = walls.W_W / 2
    close_up(kit, w, "Brick")
    return w


@model
def GroundWhite(kit):
    """A doctor's office behind a hedge in a low box."""
    w = white_base(kit)
    kit.plain("Leaf", "#26301c", 0.9)
    half, z0, z1 = B * 6.5, 17 * R, 44 * R
    kit.wall(-w, 0, w, G, [(-half, z0, half, z1)], "Brick", depth=16)
    kit.box((-half - 4, -14, z0 - 5), (half + 4, 5, z0), "Concrete", bevel=0.5)
    lights(kit, -half, z0, half, z1, -7, "Frame", across=3, bar=4, whole=(-half, z0, half, z1), edge=4)
    kit.box((-w + 14, 0, 0), (w - 14, 46, 44), "Concrete", bevel=1.4)
    luck = random.Random(5)
    for i in range(11):
        x = -w + 34 + i * (2 * w - 68) / 10
        r = luck.uniform(17, 23)
        kit.lathe((x, 23 + luck.uniform(-3, 3), 40), [(0, 0), (r, 4), (r * 1.08, 22), (r * 0.9, 42 + luck.uniform(-4, 6)), (r * 0.45, 52), (0, 54)], "Leaf", sides=9)
    kit.box((-w, -3, G - 1.2 * R), (w, 0.8, G), "Concrete", bevel=0.2)


@model
def GroundWhiteDoor(kit):
    """The lobby: glass from floor to ceiling, set back, under a flat roof that stands out over the pavement."""
    w = white_base(kit)
    kit.plain("Lamp", "#ffe6bd", 0.4, glow=(5.0, 3.9, 2.6))
    kit.plain("Metal", "#a3a6a8", 0.35, metal=0.9)
    half, high, deep = w - 24, 292.0, 74.0
    kit.wall(-w, 0, w, G, [(-half, 0.0, half, high)], "Brick", depth=deep)
    recess(kit, -half, half, deep, high, floor="Concrete", sides="Concrete")
    y, d = -deep, 92.0
    for side in (-1, 1):
        a, b = sorted((side * half, side * d))
        lights(kit, a, 0, b, high, y, "Metal", bar=4, whole=(-half, 0, half, high), edge=5)
    kit.frame(-d, 0, d, high, y - 6, y + 1, 5, "Metal", bevel=0.4, bottom=0)
    for a, b in ((-d + 5, 0), (0, d - 5)):
        kit.frame(a + 0.5, 1, b - 0.5, 222, y - 4, y, 6, "Metal", bevel=0.4, bottom=20)
        kit.pane(a + 6, 20, b - 6, 217, y - 2.5, whole=(-half, 0, half, high))
        x = b - 8 if b < 1 else a + 8
        kit.rod((x, y + 4, 84), (x, y + 4, 150), 1.4, "Metal", sides=8)
    kit.box((-d, y - 5, 222), (d, y + 1, 228), "Metal", bevel=0.4, grain="x")
    kit.pane(-d + 4, 227, d - 4, high - 4, y - 3, whole=(-half, 0, half, high))
    # The roof with lamps in its underside and the house's number to come on its edge.
    kit.box((-half - 6, -4, high + 4), (half + 6, 128, high + 26), "Concrete", bevel=1.0)
    kit.box((-half - 8, 126, high + 2), (half + 8, 131, high + 28), "Metal", bevel=0.8, grain="x")
    for x in (-half * 0.6, 0, half * 0.6):
        kit.lathe((x, 66, high + 1.6), [(0, 0), (12, 0), (13, 3), (0, 3)], "Lamp", sides=20)
    kit.box((-w, -3, G - 1.2 * R), (w, 0.8, G), "Concrete", bevel=0.2)


def brown_base(kit):
    walls.brownstone(kit)
    w = walls.S_W / 2
    close_up(kit, w, "Stone")
    kit.run([(-20, G - 34), (6, G - 34), (6, G - 28), (12, G - 22), (20, G - 14), (20, G - 6), (-20, G)], -w, w, "Stone", bevel=0.5)
    return w


def stone_blocks(kit, w, half, z0, z1, out=5.0):
    """Blocks with deep joints beside an opening."""
    n = 9
    for i in range(n):
        a, b = 30 + i * (G - 66) / n, 30 + (i + 1) * (G - 66) / n
        for side in (-1, 1):
            x0, x1 = sorted((side * w, side * (half if a < z1 and b > z0 else 0.0)))
            kit.box((x0, -3, a + 1), (x1, out, b - 1), "Stone", bevel=1.8)
    kit.box((-w, -3, 0), (w, out + 5, 30), "Stone", bevel=1.4)


@model
def GroundBrown(kit):
    """A window behind iron bars that bulge out."""
    w = brown_base(kit)
    kit.plain("Iron", "#1d1d1f", 0.5, metal=0.5)
    walls.frame_paint(kit, "#3a2a20", tinted=False)
    half, z0, z1 = B * 2.75, 88.0, 298.0
    kit.wall(-w, 0, w, G, [(-half, z0, half, z1)], "Stone", depth=22)
    stone_blocks(kit, w, half, z0, z1)
    kit.sash(-half, z0, half, z1, -10, grid=(2, 1), casing=7)
    kit.box((-half - 8, -20, z0 - 12), (half + 8, 12, z0), "Stone", bevel=1.2)
    kit.box((-13, -3, z1 - 2), (13, 13, z1 + 34), "Stone", bevel=2.0)
    for i in range(9):
        x = -half + 4 + i * (2 * half - 8) / 8
        for (y0, a), (y1, b) in (((7, z0 + 6), (17, z0 + 30)), ((17, z0 + 30), (15, z0 + 74)), ((15, z0 + 74), (7, z0 + 96)), ((7, z0 + 96), (7, z1 - 10))):
            kit.rod((x, y0, a), (x, y1, b), 0.9, "Iron", sides=6)
    for z, y in ((z0 + 6, 7), (z0 + 96, 7), (z1 - 10, 7)):
        kit.box((-half - 3, y - 1.5, z - 1.5), (half + 3, y + 1.5, z + 1.5), "Iron", bevel=0.4, grain="x")


@model
def GroundBrownDoor(kit):
    """Three steps to a double door under a hood on heavy brackets."""
    w = brown_base(kit)
    kit.plain("Wood", "#3b2417", 0.45)
    kit.plain("Metal", "#8a7242", 0.35, metal=1.0)
    kit.plain("Iron", "#1d1d1f", 0.5, metal=0.5)
    half, z1, y = 74.0, 292.0, -44.0
    kit.wall(-w, 0, w, G, [(-half, 0.0, half, z1)], "Stone", depth=52)
    stone_blocks(kit, w, half + 20, 0, z1 + 40)
    for i, out in enumerate((96, 64, 32)):
        kit.box((-half - 4, -44, i * 15), (half + 4, out, (i + 1) * 15), "Stone", bevel=1.2)
    for side in (-1, 1):
        a, b = sorted((side * half, side * (half + 20)))
        kit.box((a, -3, 45), (b, 12, z1), "Stone", bevel=1.6)
        kit.panel(a + 4, 96, b - 4, z1 - 60, 12, "Stone", depth=1.5, edge=2.5)
        console(kit, side * (half + 10), 18, z1 - 50, z1 + 14, 48, "Stone", belly=0.45)
        # Rails beside the steps.
        x = side * (half - 2)
        kit.rod((x, 92, 15), (x, 92, 96), 1.6, "Iron", sides=8)
        kit.lathe((x, 92, 96), [(0, 0), (3, 1), (4, 4), (3, 7), (0, 8)], "Iron", sides=10)
        kit.rod((x, 92, 92), (x, 6, 132), 1.6, "Iron", sides=8)
        for t in (0.25, 0.5, 0.75):
            yy = 92 - 86 * t
            kit.rod((x, yy, 15 + 30 * t), (x, yy, 92 + 40 * t), 0.8, "Iron", sides=6)
    kit.box((-half - 20, -3, z1), (half + 20, 12, z1 + 14), "Stone", bevel=1.2)
    kit.run([(-3, z1 + 14), (46, z1 + 14), (46, z1 + 20), (52, z1 + 24), (56, z1 + 32), (-3, z1 + 38)], -half - 26, half + 26, "Stone", bevel=0.5)
    door(kit, -half + 8, 45, half - 8, 252, y, "Wood", leaves=2)
    kit.frame(-half, 45, half, z1, y - 8, y + 3, 8, "Wood", bevel=0.8, bottom=0)
    kit.box((-half, y - 6, 251), (half, y + 3, 259), "Wood", bevel=0.8, grain="x")
    kit.pane(-half + 7, 258, half - 7, z1 - 7, y - 3)


@model
def GroundSide(kit):
    """The side of any ground floor, from its wall back to where the house itself begins. Lies in the wall plane, 205 long."""
    kit.brick("Brick", "medieval_red_brick", tinted=True)
    kit.quad([(-102.5, 0, 0), (102.5, 0, 0), (102.5, 0, G), (-102.5, 0, G)], (0, 1, 0), "Brick")


def build(name):
    """One model, from nothing to the files."""
    kit = fronts.Kit(name, seed=sum(map(ord, name)))
    MODELS[name](kit)
    return kit.finish(PACKAGE, title=" ".join(w for w in name.split("Front") if w))


if __name__ == "__main__":
    asked = sys.argv[1:]
    if not asked:
        print(*MODELS, sep="\n")
    for name in MODELS:
        if "all" in asked or any(name.startswith(a) or name.startswith("Front" + a) for a in asked):
            build(name)
