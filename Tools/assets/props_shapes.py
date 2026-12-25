"""The props we model ourselves: doors, frames, kitchens, cupboards, lamps. One function each, in centimetres and in the
coordinates of CityLayout.h (z up, y towards whoever uses it). build_props.py bakes them.
"""
import math
import random

from PIL import Image, ImageDraw, ImageFilter

from props_lib import Look, Shape

STEEL = Look("#b9bbbd", 0.34, 1.0, brushed="z", vary=0.03, dirt=0.25, smudge=0.07)
STEEL_X = Look("#b9bbbd", 0.34, 1.0, brushed="x", vary=0.03, dirt=0.25, smudge=0.07)
CHROME = Look("#c9cbcd", 0.16, 1.0, vary=0.04, smudge=0.2, dirt=0.3)
BLACK = Look("#17181a", 0.55, grit=0.25, dirt=0.2, vary=0.1)
DARK_METAL = Look("#26282b", 0.42, 0.9, wear=0.5, wear_colour="#8b8b8a", wear_metal=1.0, wear_rough=0.4)
RUBBER = Look("#121212", 0.8, grit=0.3)


def painted(colour, rough=0.42, wear=0.45, under="#77756f", metal=1.0, grit=0.12, **more):
    """Paint with a slight orange peel that has come off the edges, with metal or wood below."""
    return Look(colour, rough, 0.0, grit=grit, grit_size=0.35, wear=wear, wear_colour=under, wear_metal=metal, wear_rough=0.45, **more)


def wood(tex, name="oak", tone="#ffffff", rough=0.45, **more):
    return Look(tone, rough, picture=tex[name], picture_cm=75, grit=0.08, vary=0.09, **{"wear": 0.35, "wear_colour": "#b8966c", "wear_rough": 0.6, **more})


# ---------------------------------------------------------------- doors


def _lever(s, x, z, side, towards, plate="long"):
    """A lever handle on a plate on one face of a leaf 4 cm thick; it points towards the hinge (-1) or away (+1)."""
    y = side * 2.0
    o = lambda d: y + side * d
    if plate == "long":
        s.box((x - 2.1, min(o(0), o(0.8)), z - 13), (x + 2.1, max(o(0), o(0.8)), z + 9), "steel", 0.3, 2)
        s.lathe((x, o(0.8), z - 8), [(0, 0), (1.15, 0), (1.15, 0.5), (0.85, 0.7), (0, 0.7)] if side > 0 else [(0, 0), (1.15, 0), (1.15, -0.5), (0.85, -0.7), (0, -0.7)], "steel", 16, "y")
        s.box((x - 0.12, min(o(1.45), o(1.55)), z - 8.6), (x + 0.12, max(o(1.45), o(1.55)), z - 7.4), "black", 0)
        for dz in (-11.6, 7.6):
            s.lathe((x, o(0.8), z + dz), [(0, side * 0.12), (0.38, side * 0.12), (0.42, 0)], "steel", 10, "y")
    s.lathe((x, o(0.8), z), [(1.25, 0), (1.25, side * 0.7), (0.95, side * 1.0), (0.95, side * 2.2)], "steel", 18, "y")
    s.pipe([(x, o(1.6), z), (x, o(3.0), z), (x + towards * 0.5, o(3.55), z), (x + towards * 1.6, o(3.8), z), (x + towards * 6, o(3.8), z), (x + towards * 11, o(3.75), z), (x + towards * 12.6, o(3.6), z), (x + towards * 13.2, o(3.0), z)],
           [0.95, 0.95, 0.98, 1.0, 0.98, 0.92, 0.9, 0.8], "steel", 12)


def _hinge(s, x, y, z, high=9.5):
    s.rod((x, y, z - high / 2), (x, y, z + high / 2), 0.75, "steel", 12, 0.15)
    for dz in (-0.17, 0.17):
        s.rod((x, y, z + dz * high - 0.04), (x, y, z + dz * high + 0.04), 0.79, "black", 12, 0)
    for end in (-1, 1):
        s.lathe((x, y, z + end * high / 2), [(0.6, 0), (0.6, end * 0.25), (0.35, end * 0.5), (0, end * 0.55)], "steel", 12)


def door(tex):
    s = Shape(11)
    s.box((0.4, -1.98, 1.5), (89, 1.98, 210), "veneer", 0.22, 2, grain="z")
    s.box((0.0, -2.02, 1.5), (0.5, 2.02, 210), "edge", 0.1)
    s.box((88.9, -1.2, 92), (89.15, 1.2, 116), "steel", 0.08)  # the lock's front plate
    s.box((88.8, -0.7, 104), (90.1, 0.7, 107), "steel", 0.25)
    s.box((89.1, -0.6, 95.2), (89.2, 0.6, 98.6), "black", 0)
    for side in (1, -1):
        _lever(s, 82.4, 105, side, -1)
    for z in (22, 108, 192):
        _hinge(s, -0.35, 2.3, z)
        s.box((0.3, 1.9, z - 4.6), (3.4, 2.1, z + 4.6), "steel", 0.06)
    # A peephole, as doors of flats have.
    s.lathe((44.5, 1.98, 152), [(0, 0.25), (0.45, 0.3), (0.95, 0.4), (1.2, 0)], "steel", 16, "y")
    s.lathe((44.5, -1.98, 152), [(0, -0.25), (0.45, -0.3), (0.95, -0.4), (1.2, 0)], "steel", 16, "y")
    looks = {"veneer": wood(tex, "walnut", rough=0.42, wear=0.4, wear_colour="#a58763", dirt=0.3, scratch=0.5), "edge": wood(tex, "walnut", tone="#c9c2ba", rough=0.55), "steel": STEEL, "black": BLACK}
    return s, looks, (2048, 2048)


def fire_door(tex):
    s = Shape(12)
    s.box((0, -2.2, 1.5), (120, 2.2, 210), "paint", 0.25, 2)
    # Folded seams of the steel skin along both edges.
    for x in (0.9, 118.6):
        for y in (-2.32, 2.2):
            s.box((x, y, 2.2), (x + 0.5, y + 0.12, 209.4), "paint", 0.04)
    for side in (1, -1):
        a = lambda d0, d1: (min(side * d0, side * d1), max(side * d0, side * d1))
        y0, y1 = a(2.2, 2.32)
        s.box((3, y0, 3), (117, y1, 28), "kick", 0.05)
        for x in (5, 60, 115):
            for z in (5, 26):
                s.lathe((x, side * 2.32, z), [(0, side * 0.1), (0.35, side * 0.1), (0.42, 0)], "steel", 8, "y")
        # A narrow window with wired glass in a frame.
        y0, y1 = a(2.1, 3.1)
        for lo, hi in (((78, 128), (81, 192)), ((93, 128), (96, 192)), ((81, 128), (93, 131)), ((81, 189), (93, 192))):
            s.box((lo[0], y0, lo[1]), (hi[0], y1, hi[1]), "dark", 0.35)
        y0, y1 = a(2.1, 2.26)
        s.box((80.5, y0, 130.5), (93.5, y1, 189.5), "glass", 0, fit=(0, 80.5, 93.5, 2, 130.5, 189.5))
        y0, y1 = a(2.2, 2.28)
        s.box((46, y0, 150), (66, y1, 157), "sign", 0, fit=(0, 46 if side > 0 else 66, 66 if side > 0 else 46, 2, 150, 157))
    # The bar to push, on the side of the way out.
    s.box((6, 2.2, 98), (114, 3.4, 106.5), "dark", 0.3)
    s.box((9, 3.2, 99.2), (100, 5.4, 105.3), "bar", 0.7, 2)
    s.box((3.5, 2.2, 96.5), (9.5, 5.8, 108), "dark", 0.6, 2)
    s.box((100, 2.2, 96.5), (116.5, 5.8, 108), "dark", 0.6, 2)
    s.box((116, 2.2, 99), (120.2, 4.2, 105.5), "steel", 0.3)
    _lever(s, 112, 102, -1, -1)
    # The closer: a box at the top, two arms.
    s.box((8, 2.2, 197), (31, 5.8, 203.5), "steel", 0.5, 2)
    s.rod((13, 4.2, 203.4), (13, 4.2, 205.2), 1.1, "steel", 12)
    s.box((12.2, 3.6, 205), (36, 4.8, 205.7), "steel", 0.2, turn=("z", 4, (13, 4.2, 205)))
    for z in (20, 72, 140, 194):
        _hinge(s, -0.4, 2.6, z, 11)
        s.box((0.2, 2.18, z - 5.4), (4.2, 2.4, z + 5.4), "steel", 0.06)
    looks = {"paint": painted("#8d9290", 0.4, 0.75, "#5d5f60", dirt=0.45, scratch=0.9, vary=0.08), "steel": STEEL, "bar": STEEL_X, "kick": Look("#a3a5a6", 0.38, 1.0, brushed="x", scratch=1.0, dirt=0.5, vary=0.09),
             "dark": painted("#2b2d2f", 0.45, 0.6, "#85868a"), "black": BLACK, "glass": Look("#ffffff", 0.08, picture=tex["wired"], dirt=0.5, smudge=0.25), "sign": Look("#ffffff", 0.35, picture=tex["sign"], dirt=0.3)}
    return s, looks, (2048, 2048)


# The opening is towards +x: a stop runs along its middle (jambs are turned, not mirrored, so both sides must match), thin boards cover the joint with the wall on both faces.
_FRAME = [(-5, -9), (-3.7, -9), (-3.2, -8.3), (2.2, -8.3), (2.7, -9), (4.6, -9), (4.6, -7.4), (3.4, -7.4), (3.4, -1.4), (5, -1.4), (5, 1.4), (3.4, 1.4), (3.4, 7.4), (4.6, 7.4),
          (4.6, 9), (2.7, 9), (2.2, 8.3), (-3.2, 8.3), (-3.7, 9), (-5, 9)]


def _frame_looks():
    return {"paint": painted("#c2beb4", 0.4, 0.22, "#8d8170", metal=0.0, dirt=0.6, scratch=1.0, vary=0.08, grime=1.0), "steel": STEEL, "black": BLACK, "seal": RUBBER}


def door_jamb(tex):
    s = Shape(13)
    s.profile(_FRAME, 0, 214, "paint", "z", 0.28, 2)
    # Reaches into the hollow under the head, or a slot shows where the two meet.
    s.profile([(x - math.copysign(0.15, x), y - math.copysign(0.15, y)) for x, y in _FRAME], 213.4, 215.8, "paint", "z", 0)
    for y in (-2.0, 1.4):
        s.box((3.35, y, 0.5), (4.0, y + 0.6, 213), "seal", 0.15)
    # The plate that the bolt goes into.
    s.box((3.35, 5.1, 93), (3.52, 7.2, 115), "steel", 0.05)
    s.box((3.45, 5.5, 103.5), (3.55, 6.8, 107.5), "black", 0)
    s.box((3.45, 5.5, 95), (3.55, 6.8, 98.5), "black", 0)
    for z in (94, 114):
        s.lathe((3.52, 6.15, z), [(0.38, 0), (0.3, 0.08), (0, 0.08)], "steel", 8, "x")
    return s, _frame_looks(), (2048, 2048)


def door_head(tex):
    s = Shape(14)
    s.profile([(y, 5 - x) for x, y in _FRAME], -60, 60, "paint", "x", 0.28, 2)  # turned: the opening is below
    for y in (-2.0, 1.4):
        s.box((-59.5, y, 1.0), (59.5, y + 0.6, 1.65), "seal", 0.15)
    return s, _frame_looks(), (2048, 512)


# ---------------------------------------------------------------- kitchen


def _unit(s, half, deep, low, high, front):
    """The body of a cupboard: sides, top, back, floor. The fronts come on top of it."""
    s.box((-half, 0, low), (half, deep - 2.2, high), "body", 0.12, skip="-y")
    s.box((-half + 0.05, deep - 2.3, low + 0.1), (half - 0.05, deep - 2.05, high - 0.1), "gap", 0)


def _bar(s, x0, x1, y, z):
    for x in (x0 + 2, x1 - 2):
        s.rod((x, y - 0.1, z), (x, y + 2.4, z), 0.45, "handle", 8, 0)
    s.rod((x0, y + 2.4, z), (x1, y + 2.4, z), 0.6, "handle", 10)


def _base(s, front):
    s.box((-30, 0, 0), (30, 54, 10), "plinth", 0.1, skip="-y-z")
    _unit(s, 30, 60, 10, 86, front)


def _kitchen_looks(tex):
    return {"body": Look("#c9c6bf", 0.5, dirt=0.3), "gap": Look("#0b0b0b", 0.9), "front": painted("#4d5a55", 0.36, 0.35, "#9a8a70", metal=0.0, dirt=0.35, scratch=0.25, vary=0.06), "plinth": Look("#242628", 0.55, dirt=0.6, scratch=0.5),
            "handle": Look("#a88f62", 0.32, 1.0, brushed="x", dirt=0.35), "top": wood(tex, "white_oak", tone="#d8c4a4", rough=0.4, dirt=0.45, scratch=0.6, wear=0.2), "steel": STEEL_X, "chrome": CHROME, "black": BLACK,
            "glass": Look("#0a0b0c", 0.07, smudge=0.22, dirt=0.15, vary=0.05), "mark": Look("#6b6e70", 0.3), "hob": Look("#ffffff", 0.08, picture=tex["hob"], smudge=0.25, dirt=0.1)}


def _worktop(s, hole=None):
    if not hole:
        s.box((-30, 0, 86), (30, 62, 90), "top", 0.35, 2, grain="x")
    else:
        x0, x1, y0, y1 = hole
        s.box((-30, 0, 86), (30, y0, 90), "top", 0.2, grain="x")
        s.box((-30, y1, 86), (30, 62, 90), "top", 0.35, 2, grain="x")
        s.box((-30, y0, 86), (x0, y1, 90), "top", 0.05, grain="x")
        s.box((x1, y0, 86), (30, y1, 90), "top", 0.05, grain="x")
    s.box((-30, 0, 90), (30, 1.2, 91), "top", 0.1, grain="x")


def kitchen_hob(tex):
    s = Shape(21)
    _base(s, "front")
    _worktop(s)
    s.box((-28, 5, 89.9), (28, 56, 90.6), "glass", 0.2)
    s.box((-27.6, 5.4, 90.4), (27.6, 55.6, 90.66), "hob", 0, fit=(0, -27.6, 27.6, 1, 55.6, 5.4), skip="-z")
    # The oven: a strip of steel with knobs, a door of dark glass with a bar.
    s.box((-29.7, 57.8, 74.4), (29.7, 60.2, 85.6), "steel", 0.2)
    for x in (-23, -16, 16, 23):
        s.lathe((x, 60.2, 80), [(2.0, 0), (2.0, 0.4), (1.65, 0.7), (1.55, 2.3), (1.3, 2.5), (0, 2.5)], "steel", 20, "y")
        s.box((x - 0.12, 62.6, 80.3), (x + 0.12, 62.75, 81.4), "black", 0)
    s.box((-7, 60.1, 77.5), (7, 60.3, 82.5), "glass", 0.05)
    s.box((-29.7, 57.8, 27), (29.7, 60.4, 74), "glass", 0.35, 2)
    s.box((-29.7, 60.3, 68.4), (29.7, 60.55, 73.8), "steel", 0.08)
    s.box((-29.7, 60.3, 27.2), (29.7, 60.5, 29.6), "steel", 0.08)
    s.rod((-24, 63, 71), (24, 63, 71), 0.75, "steel", 12)
    for x in (-20, 20):
        s.rod((x, 60, 71), (x, 63, 71), 0.6, "steel", 8, 0)
    s.box((-29.7, 57.8, 10.5), (29.7, 60, 26.6), "front", 0.2, 2, grain="x")
    return s, _kitchen_looks(tex), (1024, 1024)


def kitchen_sink(tex):
    s = Shape(22)
    _base(s, "front")
    _worktop(s, (-22, 22, 10, 50))
    # The basin: walls that slope a little, rounded edges, a drain.
    rings = []
    for z, grow, r in ((90.35, 1.2, 4.0), (90.35, 0, 3.4), (89.2, -0.35, 3.4), (74, -1.0, 4.2), (72.4, -2.2, 4.4), (72.0, -4.5, 4.0)):
        ring = []
        hx, hy = 22 + grow, 20 + grow
        for cx, cy, a0 in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
            for k in range(5):
                a = math.radians(a0 + k * 22.5)
                ring.append((cx * (hx - r) + r * math.cos(a), 30 + cy * (hy - r) + r * math.sin(a), z))
        rings.append(ring + ring[:1])
    s.grid(rings, "steel")
    s.grid([[(x, 30 + y, 72.0) for x, y in ((-17.5, -15.5), (17.5, -15.5))], [(x, 30 + y, 72.0) for x, y in ((-17.5, 15.5), (17.5, 15.5))]], "steel")
    s.lathe((0, 30, 72.05), [(4, 0), (3.6, 0.25), (3, 0.1), (2.6, -0.0), (0, 0.02)], "chrome", 20)
    for a in range(6):
        s.lathe((1.6 * math.cos(a), 30 + 1.6 * math.sin(a), 72.12), [(0.35, 0), (0, 0.01)], "black", 6)
    # The tap.
    s.lathe((0, 5.6, 90), [(2.6, 0), (2.6, 0.5), (1.9, 1.0), (1.9, 9), (1.3, 9.6)], "chrome", 18)
    s.pipe([(0, 5.6, 99), (0, 5.6, 112), (0, 6.2, 117), (0, 8.6, 121.4), (0, 12.5, 123.2), (0, 16.5, 122.2), (0, 19.2, 119), (0, 20, 115), (0, 20, 111)], 1.15, "chrome", 12)
    s.lathe((0, 20, 109.6), [(0, 0), (1.35, 0), (1.35, 1.8), (1.15, 2)], "chrome", 14)
    s.rod((1.5, 5.6, 96), (4.6, 5.6, 96.6), 0.8, "chrome", 10)
    s.rod((4.2, 5.6, 96.5), (6.4, 6.0, 103), 0.5, "chrome", 8)
    for x0, x1, handle in ((-29.8, -0.15, -4), (0.15, 29.8, 4)):
        s.box((x0, 57.9, 10.4), (x1, 60, 85.4), "front", 0.2, 2)
    for x in (-4, 4):
        for z in (66, 80):
            s.rod((x, 59.9, z), (x, 61.6, z), 0.45, "handle", 8, 0)
        s.rod((x, 61.4, 64), (x, 61.4, 82), 0.6, "handle", 10)
    return s, _kitchen_looks(tex), (1024, 1024)


def kitchen_drawers(tex):
    s = Shape(23)
    _base(s, "front")
    _worktop(s)
    for z0, z1 in ((10.4, 40.6), (40.95, 70.6), (70.95, 85.4)):
        s.box((-29.8, 57.9, z0), (29.8, 60, z1), "front", 0.2, 2)
        s.rod((-12, 61.4, z1 - 5), (12, 61.4, z1 - 5), 0.6, "handle", 10)
        for x in (-10, 10):
            s.rod((x, 59.9, z1 - 5), (x, 61.4, z1 - 5), 0.45, "handle", 8, 0)
    # What stands on it: a board with a kettle beside.
    s.box((-26, 6, 90), (-4, 9, 118), "board", 0.5, 2, turn=("x", -10, (0, 9, 90)))
    s.lathe((14, 20, 90), [(0, 0), (7.6, 0), (8, 0.6), (8, 2.6), (7.4, 3), (7.7, 4), (7.2, 12), (6, 18.5), (5.4, 19.6), (0, 20.2)], "steel", 24)
    s.lathe((14, 20, 90), [(7.9, 0.5), (8.05, 0.7), (8.05, 2.5), (7.9, 2.7)], "black", 24)
    s.pipe([(14, 13.6, 108.2), (14, 9.6, 108.6), (14, 7.4, 105.5), (14, 7.2, 98), (14, 9.2, 94), (14, 12.6, 93.6)], [1.0, 1.2, 1.25, 1.2, 1.1, 0.9], "black", 8)
    s.pipe([(14, 26.6, 103), (14, 28.8, 105.4), (14, 30.2, 108)], [2.0, 1.4, 1.0], "steel", 10)
    looks = _kitchen_looks(tex)
    looks["board"] = wood(tex, "oak", tone="#c9a57a", rough=0.6, scratch=0.8)
    return s, looks, (1024, 1024)


def kitchen_wall(tex):
    s = Shape(24)
    _unit(s, 40, 34, 0, 64, "front")
    s.box((-39.8, 32, 0.3), (-0.15, 34, 63.7), "front", 0.2, 2)
    s.box((0.15, 32, 0.3), (39.8, 34, 63.7), "front", 0.2, 2)
    for x in (-4, 4):
        s.rod((x, 35.4, 5), (x, 35.4, 23), 0.6, "handle", 10)
        for z in (7, 21):
            s.rod((x, 33.9, z), (x, 35.4, z), 0.45, "handle", 8, 0)
    s.box((-30, 24, -1.0), (30, 27, 0.1), "steel", 0.2)
    return s, _kitchen_looks(tex), (1024, 1024)


def fridge(tex):
    s = Shape(25)
    s.box((-30, 0, 4), (30, 55, 182), "side", 0.5, 2)
    s.box((-29, 2, 0), (29, 54, 4), "black", 0.2)
    s.box((-29.6, 54.8, 4.6), (29.6, 56.2, 181.6), "black", 0)
    s.box((-30, 56, 4.5), (30, 62, 66.6), "door", 0.9, 3)
    s.box((-30, 56, 67.6), (30, 62, 181.8), "door", 0.9, 3)
    for z0, z1 in ((36, 62), (72, 112)):  # grips let into the edge
        s.box((25.2, 61.6, z0), (27.4, 64.2, z1), "handle", 0.5, 2)
        for z in (z0 + 2, z1 - 2):
            s.box((25.4, 61.0, z - 1.4), (27.2, 63.4, z + 1.4), "handle", 0.3)
    s.box((-4, 61.95, 170), (4, 62.08, 171.6), "handle", 0.03)
    # Papers under magnets.
    s.box((-20, 61.95, 122), (-3, 62.06, 146), "paper", 0, fit=(0, -20, -3, 2, 122, 146), turn=("y", 3, (-11, 62, 134)))
    s.box((-1, 61.95, 131), (9, 62.06, 141), "note", 0, tint=(1, 1, 1), turn=("y", -5, (4, 62, 136)))
    for x, z, c in ((-11.5, 144.5, (0.6, 0.08, 0.06)), (4, 140, (0.05, 0.12, 0.3)), (15, 150, (0.7, 0.5, 0.08))):
        s.lathe((x, 62, z), [(1.3, 0), (1.3, 0.5), (1.0, 0.75), (0, 0.75)], "magnet", 14, "y", tint=c)
    looks = {"side": Look("#8b8d8f", 0.45, 0.6, grit=0.1, dirt=0.4), "door": Look("#b4b6b8", 0.36, 0.9, brushed="z", smudge=0.05, dirt=0.15, vary=0.025), "black": BLACK, "handle": CHROME, "paper": Look("#ffffff", 0.8, picture=tex["paper"]), "note": Look("#e0c758", 0.8), "magnet": Look("#ffffff", 0.35)}
    return s, looks, (1024, 1024)


# ---------------------------------------------------------------- office


def desk_computer(tex):
    s = Shape(31)
    # The screen itself is a separate glowing box in the layout, a hair in front of this face.
    s.box((-31, -20.2, 12.4), (25, -17.05, 45.6), "shell", 0.4, 2)
    s.box((-29, -22.6, 18), (23, -20, 41), "shell", 1.2, 2)
    s.box((-30.2, -17.1, 13.8), (24.2, -16.95, 44.4), "screen", 0)
    s.box((-6, -25, 8), (0, -21, 33), "metal", 0.6, 2)
    s.box((-15, -26, 0), (9, -8, 1.1), "metal", 0.4, 2)
    s.box((-7, -25.2, 1), (1, -20.6, 9), "metal", 0.5, 2)
    for i in range(7):
        s.box((-22 + i * 5.4, -22.75, 26), (-18.4 + i * 5.4, -22.55, 26.6), "slot", 0)
    # Keyboard: every key.
    s.box((-23, 0, 0.3), (21, 13.6, 1.7), "shell", 0.4, 2, turn=("x", -2.5, (0, 13.6, 0.3)))
    rows = [(1.0, [1] * 13, 0), (3.1, [1] * 13 + [2], 0), (5.2, [1.5] + [1] * 12 + [1.5], 0), (7.3, [1.8] + [1] * 11 + [2.2], 0), (9.4, [2.3] + [1] * 10 + [2.7], 0), (11.5, [1.3, 1.3, 1.3, 6.2, 1.3, 1.3, 2.3], 0)]
    for y, widths, _ in rows:
        x, total = -22.2, sum(widths)
        for w in widths:
            wide = w * 32.4 / total
            s.box((x + 0.1, y, 1.4), (x + wide - 0.1, y + 1.85, 2.35), "key", 0.22, taper=(0.86, 0.84), skip="-z", turn=("x", -2.5, (0, 13.6, 0.3)))
            x += wide
        s.box((11.0, y, 1.4), (20.4, y + 1.85, 2.2), "key", 0.2, skip="-z", turn=("x", -2.5, (0, 13.6, 0.3))) if y < 2 else None
        if y > 2:
            for i in range(4):
                s.box((11.0 + i * 2.4, y, 1.4), (13.2 + i * 2.4, y + 1.85, 2.35), "key", 0.22, taper=(0.86, 0.84), skip="-z", turn=("x", -2.5, (0, 13.6, 0.3)))
    s.box((-1.5 + 28, -2, 0.02), (24.5 + 21, 15.6, 0.3), "mat", 0.1, turn=None)
    rings = []
    for z, k in ((0.35, 0.97), (1.2, 1.0), (2.3, 0.93), (3.1, 0.74), (3.5, 0.45), (3.62, 0.1)):
        rings.append([(34 + 3.1 * k * math.cos(a) * (1 - 0.12 * math.sin(a)), 7 + 5.4 * k * math.sin(a) - (1 - k) * 0.8, z) for a in [i * 2 * math.pi / 16 for i in range(17)]])
    s.grid(rings, "shell")
    s.rod((34, 2.7, 3.2), (34, 4.5, 3.45), 0.35, "slot", 8, 0)
    s.lathe((48, 4, 0), [(0, 0.1), (3.2, 0.1), (3.7, 0.7), (3.8, 4), (3.8, 9.4), (3.65, 9.7), (3.45, 9.4), (3.4, 7.6), (0, 7.5)], "mug", 24)
    s.lathe((48, 4, 7.55), [(3.42, 0), (0, 0.02)], "coffee", 20)
    s.pipe([(48, 7.6, 8.2), (48, 9.6, 8.4), (48, 10.9, 7), (48, 10.9, 4.4), (48, 9.6, 2.8), (48, 7.6, 2.6)], 0.55, "mug", 8)
    looks = {"shell": BLACK, "screen": Look("#050607", 0.2), "metal": Look("#8f9194", 0.4, 1.0, dirt=0.2), "slot": Look("#050505", 0.9), "key": Look("#1f2123", 0.5, grit=0.2, vary=0.12, wear=0.3, wear_colour="#4a4c4e"),
             "mat": Look("#22262c", 0.9, weave=0.18, vary=0.1), "mug": Look("#d8d3c6", 0.2, dirt=0.3), "coffee": Look("#1c0d06", 0.1)}
    return s, looks, (1024, 1024)


def desk_screen(tex):
    """A partition of two panels: cloth over a frame of aluminium, on flat feet."""
    s = Shape(32)
    for x0 in (-160, 0):
        s.box((x0 + 2.4, -2.1, 12), (x0 + 157.6, 2.1, 97), "cloth", 0.9, 2, grain="x")
        s.box((x0 + 2.4, -2.1, 98.2), (x0 + 157.6, 2.1, 139.6), "cloth", 0.9, 2, grain="x", tint=(0.62, 0.68, 0.74))
        for x in (x0, x0 + 157.4):
            s.box((x, -2.6, 3), (x + 2.6, 2.6, 142), "metal", 0.35, 2)
        s.box((x0 + 2.4, -2.6, 139.4), (x0 + 157.6, 2.6, 142), "metal", 0.35, 2)
        s.box((x0 + 2.4, -2.4, 96.8), (x0 + 157.6, 2.4, 98.4), "metal", 0.2)
        s.box((x0 + 2.4, -1.9, 5), (x0 + 157.6, 1.9, 12), "metal", 0.3)
    for x in (-158, 0, 158):
        s.box((x - 2, -17, 0), (x + 2, 17, 2.2), "metal", 0.6, 2)
    # Pinned papers on one side.
    for x, z, w, h, a in ((-120, 104, 15, 21, 2), (-98, 108, 12, 17, -3), (60, 104, 21, 15, 1), (92, 106, 15, 21, -2)):
        for side in (1, -1):
            if (side > 0) == (x < 80):
                y = side * 2.15
                s.box((x, min(y, y + side * 0.05), z), (x + w, max(y, y + side * 0.05), z + h), "paper", 0, fit=(0, x, x + w, 2, z, z + h), turn=("y", a, (x, 0, z)))
    looks = {"cloth": Look("#5d6a72", 0.92, weave=0.35, vary=0.1, dirt=0.45, grit=0.2), "metal": Look("#9ea1a4", 0.36, 1.0, dirt=0.35, brushed="x"), "paper": Look("#ffffff", 0.8, picture=tex["paper"])}
    return s, looks, (2048, 1024)


def filing_cabinet(tex):
    """Two cabinets side by side, four drawers each."""
    s = Shape(33)
    for x0 in (-45, 0.2):
        x1 = x0 + 44.8
        s.box((x0, -25, 0), (x1, 23, 135), "paint", 0.35, 2, skip="-z")
        s.box((x0 + 0.8, 22.9, 4), (x1 - 0.8, 23.12, 133.6), "gap", 0)
        for i in range(4):
            z0 = 4.6 + i * 32.3
            s.box((x0 + 1.1, 22.6, z0), (x1 - 1.1, 24.9, z0 + 31.6), "paint", 0.3, 2)
            cx = (x0 + x1) / 2
            s.box((cx - 8, 24.8, z0 + 20.2), (cx + 8, 25.05, z0 + 23.8), "gap", 0)
            s.box((cx - 8.4, 24.8, z0 + 23.4), (cx + 8.4, 26.3, z0 + 24.6), "steel", 0.25)
            s.box((cx - 8.6, 24.8, z0 + 19.8), (cx - 8, 26.1, z0 + 24.5), "steel", 0.1)
            s.box((cx + 8, 24.8, z0 + 19.8), (cx + 8.6, 26.1, z0 + 24.5), "steel", 0.1)
            s.box((cx - 4.4, 24.85, z0 + 26), (cx + 4.4, 25.2, z0 + 29.4), "steel", 0.08)
            s.box((cx - 3.8, 25.15, z0 + 26.4), (cx + 3.8, 25.26, z0 + 29), "paper", 0, fit=(0, cx - 3.8, cx + 3.8, 2, z0 + 26.4, z0 + 29))
        s.lathe((x1 - 5, 24.9, 129), [(1.1, 0), (1.1, 0.5), (0.9, 0.7), (0, 0.7)], "steel", 14, "y")
    looks = {"paint": painted("#77807e", 0.42, 0.7, "#55585a", dirt=0.4, scratch=0.6), "gap": Look("#0c0c0c", 0.9), "steel": STEEL_X, "paper": Look("#ffffff", 0.8, picture=tex["label"])}
    return s, looks, (1024, 1024)


def steel_cupboard(tex):
    s = Shape(34)
    s.box((-42, 0, 4), (42, 46, 196), "paint", 0.4, 2)
    s.box((-41, 1.5, 0), (41, 44.5, 4.2), "gap", 0)
    s.box((-41, 45.8, 5), (41, 46.1, 195), "gap", 0)
    for x0, x1 in ((-41.6, -0.15), (0.15, 41.6)):
        s.box((x0, 45.6, 5), (x1, 48, 195), "paint", 0.35, 2)
        for i in range(6):  # slots for air
            for z in (176, 17):
                a, b = x0 + 11, x1 - 11
                s.box((a, 47.95, z + i * 1.9), (b, 48.35, z + 1.0 + i * 1.9), "paint", 0.3, turn=("x", 24, (0, 48, z + 0.5 + i * 1.9)))
                s.box((a, 47.9, z - 0.35 + i * 1.9), (b, 48.04, z + 0.1 + i * 1.9), "gap", 0)
        edge = x0 if x0 < -1 else x1
        for z in (28, 100, 172):
            s.rod((edge, 48.1, z - 4), (edge, 48.1, z + 4), 0.5, "steel", 8)
    s.box((3, 47.9, 92), (6.6, 48.7, 114), "steel", 0.3, 2)
    s.box((3.6, 48.6, 96), (6.0, 50.6, 110), "black", 0.7, 2)
    s.lathe((4.8, 48.6, 94), [(0.8, 0), (0.8, 0.4), (0, 0.4)], "steel", 12, "y")
    s.box((-30, 47.98, 148), (-12, 48.06, 156), "sign", 0, fit=(0, -30, -12, 2, 148, 156))
    looks = {"paint": painted("#8a918b", 0.42, 0.75, "#5a5b5a", dirt=0.45, scratch=0.7, vary=0.08), "gap": Look("#0b0b0b", 0.9), "steel": STEEL, "black": BLACK, "sign": Look("#ffffff", 0.4, picture=tex["volt"])}
    return s, looks, (1024, 1024)


# ---------------------------------------------------------------- living room


def bookcase(tex):
    """Shelves of oak with books that differ in height, depth, colour and lean, and a few things between them."""
    s = Shape(41)
    r = random.Random(7)
    for x in (-60, 57.6):
        s.box((x, 0, 0), (x + 2.4, 28, 190), "wood", 0.2)
    s.box((-57.6, 0, 187.6), (57.6, 28, 190), "wood", 0.2, grain="x")
    s.box((-57.6, 0.2, 5), (57.6, 1, 188), "back", 0, skip="-y")
    s.box((-57.6, 0.5, 0), (57.6, 25.5, 6), "wood", 0.15, grain="x")
    s.box((-1.1, 1, 6), (1.1, 27, 188), "wood", 0.15)
    levels = [6, 42, 78, 112, 146]
    for z in levels[1:]:
        for x0, x1 in ((-57.6, -1.1), (1.1, 57.6)):
            s.box((x0, 1, z - 2.2), (x1, 27.4, z), "wood", 0.15, grain="x")
    covers = [(0.16, 0.03, 0.03), (0.03, 0.05, 0.12), (0.05, 0.08, 0.05), (0.45, 0.38, 0.27), (0.02, 0.02, 0.02), (0.55, 0.52, 0.46), (0.3, 0.14, 0.04), (0.08, 0.14, 0.17), (0.35, 0.3, 0.08), (0.22, 0.2, 0.19), (0.5, 0.2, 0.12), (0.12, 0.05, 0.1)]
    for n, z in enumerate(levels):
        for col, (x0, x1) in enumerate(((-57.2, -1.5), (1.5, 57.2))):
            space = (levels + [188])[n + 1] - z - 3
            x = x0 + r.random() * 2
            stop = x1 - r.choice((0, 0, 9, 17, 26))
            while x < stop - 2:
                w = r.uniform(1.6, 4.6)
                if x + w > stop:
                    break
                h, d = min(space, r.choice((19, 21, 21.5, 24, 27, 30)) + r.random()), r.uniform(13, 21)
                c = r.choice(covers)
                k = r.uniform(0.7, 1.25)
                grey = sum(c) / 3
                c = tuple(0.55 * (0.6 * q + 0.4 * grey) for q in c)  # old spines, not a toy shop
                front = 24 - r.random() * 1.6
                s.box((x, front - d, z), (x + w, front, z + h), "book", 0.18, tint=tuple(q * k for q in c), skip="-y-z", fit=(0, x, x + w, 2, z, z + h) if r.random() < 0.85 else None)
                x += w + 0.08
            if stop < x1 - 6:
                left = x1 - x
                what = r.random()
                if what < 0.45:  # some lie flat
                    h = z
                    for _ in range(r.randint(2, 5)):
                        t = r.uniform(1.6, 3.4)
                        w = min(left - 1, r.uniform(14, 24))
                        if w < 9:
                            break
                        s.box((x + 0.6, 6, h), (x + 0.6 + w, 22 - r.random() * 2, h + t), "plain", 0.18, tint=r.choice(covers), skip="-y")
                        h += t + 0.02
                elif what < 0.75 and left > 13:
                    k = r.uniform(0.8, 1.1)
                    s.lathe((x + left / 2, 14, z), [(0, 0), (3.4 * k, 0), (5.2 * k, 3 * k), (5.6 * k, 8 * k), (4 * k, 14 * k), (2 * k, 17 * k), (2.4 * k, 19 * k), (2 * k, 19 * k), (1.5 * k, 16 * k)], "vase", 20, tint=r.choice(((0.75, 0.7, 0.6), (0.12, 0.2, 0.24), (0.4, 0.17, 0.08))))
                elif left > 13:
                    s.box((x + 2, 12, z), (x + 13, 13.6, z + 15), "wood", 0.3, turn=("x", 12, (0, 12, z)))
                    s.box((x + 3.2, 13.55, z + 1.2), (x + 11.8, 13.7, z + 13.8), "photo", 0, fit=(0, x + 3.2, x + 11.8, 2, z + 1.2, z + 13.8), turn=("x", 12, (0, 12, z)))
    looks = {"wood": wood(tex, "oak", tone="#cdb595", rough=0.5), "back": wood(tex, "oak", tone="#a08c70", rough=0.6), "book": Look("#ffffff", 0.55, picture=tex["spine"], vary=0.12, dirt=0.3), "plain": Look("#ffffff", 0.6, vary=0.12), "vase": Look("#ffffff", 0.3), "photo": Look("#ffffff", 0.15, picture=tex["photo"])}
    return s, looks, (2048, 2048)


def television(tex):
    s = Shape(42)
    s.box((-65, 7.2, 8), (65, 10.6, 82), "shell", 0.3, 2)
    s.box((-64.2, 10.5, 9.8), (64.2, 10.75, 81.3), "screen", 0)
    s.box((-45, 5, 14), (45, 7.6, 56), "shell", 1.0, 2)
    for x in (-42, 42):  # two feet like an upturned V
        for y in (1, 20.6):
            s.pipe([(x, 9, 9), (x, 9 + (y - 9) * 0.45, 4.6), (x, y, 0.7)], 0.75, "metal", 8)
        s.box((x - 2.2, 0, 0), (x + 2.2, 22, 0.8), "metal", 0.3)
    s.box((-3, 10.6, 8.4), (3, 10.9, 9.4), "metal", 0.05)
    return s, {"shell": BLACK, "screen": Look("#040506", 0.13, smudge=0.12, dirt=0.05), "metal": Look("#5e6063", 0.38, 1.0, dirt=0.2)}, (1024, 1024)


def plant(tex):
    """A snake plant: stiff leaves with bands, in a plain pot. The layout has the same leaves as boards."""
    s = Shape(44)
    s.lathe((0, 0, 0), [(0, 0), (12.5, 0), (13.2, 0.8), (17, 33.5), (17.2, 35.6), (16.6, 36), (15.9, 35.6), (15.6, 31.5)], "pot", 28)
    s.lathe((0, 0, 0), [(15.7, 31.4), (9, 32.4), (0, 31.8)], "soil", 18)
    r = random.Random(9)
    leaves = 17
    for i in range(leaves):
        yaw, out = i * 2.4, 2.0 + 8.5 * (i / leaves) ** 0.6
        high, wide = r.uniform(0.75, 1.0) * (67 - 22 * i / leaves), r.uniform(2.9, 4.0)
        lean, twist, facing = 0.05 + 0.27 * i / leaves, r.uniform(-0.9, 0.9), yaw + r.uniform(-0.5, 0.5)
        rows = []
        n = 9
        for k in range(n + 1):
            t = k / n
            w = wide * (0.62 + 0.38 * math.sin(min(1, t * 1.6) * math.pi / 2)) * (1 if t < 0.72 else max(0.03, 1 - ((t - 0.72) / 0.28) ** 1.7))
            d = out + math.sin(lean) * high * t + 2.2 * t * t * lean * 4
            cx, cy, cz = d * math.cos(yaw), d * math.sin(yaw), 31.5 + high * t * math.cos(lean)
            a = facing + twist * t + math.pi / 2
            row = []
            for u in (-1, -0.45, 0, 0.45, 1):
                fold = (1 - abs(u)) * -0.9 * (1 - 0.5 * t)
                row.append((cx + math.cos(a) * w * u + math.cos(a + math.pi / 2) * fold, cy + math.sin(a) * w * u + math.sin(a + math.pi / 2) * fold, cz))
            rows.append(row)
        for flip in (1, -1):  # two sides, so that neither is lost to culling
            m = [[(x + 0.05 * flip * math.cos(facing), y + 0.05 * flip * math.sin(facing), z) for x, y, z in row] for row in rows]
            s.grid(m if flip > 0 else [row[::-1] for row in m], "leaf", tint=(r.uniform(0.8, 1.15),) * 3)
    return s, {"pot": Look("#b9b4aa", 0.55, grit=0.5, grit_size=0.5, dirt=0.4, vary=0.08), "soil": Look("#2a1f17", 0.95, grit=1.5, grit_size=0.8, vary=0.25), "leaf": Look("#ffffff", 0.42, picture=tex["leaf"], picture_cm=36, vary=0.15, dirt=0.3)}, (1024, 1024)


def bedding(tex, top=43.0):
    """A duvet thrown over the mattress and two pillows; lies on the bed that others made."""
    s = Shape(45)
    r = random.Random(2)
    wave = lambda x, y: 0.9 * math.sin(x * 0.085 + y * 0.03) + 0.8 * math.sin(y * 0.11 - x * 0.05 + 1) + 0.6 * math.sin(x * 0.21 + y * 0.17 + 2) + 0.5 * math.sin(x * 0.07 - y * 0.23)
    hx, y0, y1 = 80.5, 62.0, 197.0
    rows = []
    nx, ny = 46, 40
    for j in range(ny + 1):
        row = []
        for i in range(nx + 1):
            u, v = (i / nx * 2 - 1) * (hx + 17), y0 + j / ny * (y1 - y0 + 14)
            x, y, z = u, v, top + 7.2 + wave(u, v)
            over = abs(u) - hx + 3
            if over > 0:
                k = min(1, over / 5)
                x = math.copysign(hx - 3 + 5 * math.sin(k * math.pi / 2) + 0.7 * math.sin(v * 0.16) * max(0, over - 5) / 15, u)
                z -= over ** 1.0 * 0.95 + 1.2 * math.sin(v * 0.13) * k
            fall = v - y1 + 3
            if fall > 0:
                k = min(1, fall / 5)
                y = y1 - 3 + 5 * math.sin(k * math.pi / 2) + 0.6 * math.sin(u * 0.17) * k
                z -= fall * 0.95
            if j < 4:  # turned back at the pillows
                z += (2.6, 4.2, 4.0, 1.8)[j]
                y += (3.5, 0, -0.5, 0)[j]
            row.append((x, y, max(z, 24)))
        rows.append(row)
    s.grid(rows, "duvet")
    for cx, turned in ((-39, 3), (40, -5)):
        a = math.radians(turned)
        for side in (1, -1):
            m = []
            for j in range(13):
                row = []
                for i in range(17):
                    u, v = i / 8 - 1, j / 6 - 1
                    full = (max(0, 1 - abs(u) ** 3.2) * max(0, 1 - abs(v) ** 3.2)) ** 0.55
                    x, y = u * 36 * (1 - 0.05 * v * v), v * 23 * (1 - 0.06 * u * u)
                    z = side * full * (8.5 if side > 0 else 3) + side * 0.35 * math.sin(u * 9 + v * 5) * full
                    x, y = x * math.cos(a) - y * math.sin(a), x * math.sin(a) + y * math.cos(a)
                    row.append((cx + x, 38 + y, top + 4 + z + (0.30 * max(0, -y - 4))))
                m.append(row)
            s.grid(m if side > 0 else m[::-1], "pillow")
    return s, {"duvet": Look("#5c6b78", 0.88, weave=0.25, vary=0.07, dirt=0.35, grit=0.4, grit_size=1.5), "pillow": Look("#cfcac0", 0.88, weave=0.22, vary=0.05, dirt=0.35, grit=0.3, grit_size=1.5)}, (1024, 1024)


def candle(tex):
    s = Shape(43)
    s.lathe((0, 0, 0), [(0, 0), (1.55, 0), (1.6, 0.3), (1.1, 0.7), (0.5, 1.4), (0.45, 3), (0.9, 3.6), (1.35, 4), (1.4, 5.2), (1.15, 5.2)], "brass", 16)
    s.lathe((0, 0, 4.8), [(1.1, 0), (1.05, 13.8), (0.95, 14.6), (0.5, 14.3), (0, 14.2)], "wax", 14)
    s.rod((0, 0, 18.9), (0.08, 0, 20), 0.08, "black", 5, 0)
    for a, h in ((0.4, 9), (2.2, 6), (4.0, 11)):
        s.pipe([(1.05 * math.cos(a), 1.05 * math.sin(a), 19), (1.15 * math.cos(a), 1.15 * math.sin(a), 19 - h * 0.6), (1.12 * math.cos(a), 1.12 * math.sin(a), 19 - h)], [0.12, 0.16, 0.26], "wax", 6)
    return s, {"brass": Look("#a5813e", 0.3, 1.0, dirt=0.4), "wax": Look("#d9cfb4", 0.45, dirt=0.1), "black": BLACK}, (256, 256)


# ---------------------------------------------------------------- restaurant, bar, shop


def restaurant_table(tex):
    """A white cloth that hangs in folds over a square table."""
    s = Shape(51)
    n = 88
    rows = []
    half = 40.5

    def rim(i, grow):
        """A point on the outline of a square with rounded corners, i of n."""
        t = i / n * 4
        side, u = int(t) % 4, t - int(t)
        x, y = (u * 2 - 1) * half, -half
        r = 2.5 + grow
        for _ in range(side):
            x, y = -y, x
        cx, cy = max(-half + r, min(half - r, x)), max(-half + r, min(half - r, y))
        dx, dy = x - cx, y - cy
        d = math.hypot(dx, dy) or 1
        return cx + dx / d * r if d > 1e-6 and (abs(dx) + abs(dy)) > 1e-6 else x, cy + dy / d * r if (abs(dx) + abs(dy)) > 1e-6 else y

    folds = random.Random(4)
    phase = [folds.uniform(0, 6.28) for _ in range(4)]
    for k, (z, out, wave) in enumerate(((75, -4, 0), (74.8, -0.6, 0), (74.2, 0.1, 0), (72.5, 0.6, 0.06), (66, 0.9, 0.35), (57, 1.0, 0.75), (48, 1.0, 1.15), (41, 0.9, 1.4), (40.6, 0.7, 1.4))):
        row = []
        for i in range(n + 1):
            x, y = rim(i % n, 0)
            d = max(abs(x), abs(y))
            corner = max(0, (min(abs(x), abs(y)) / half - 0.72) / 0.28)
            a = i % n / n * 2 * math.pi
            w = wave * (math.sin(a * 17 + phase[0]) * 0.55 + math.sin(a * 9 + phase[1]) * 0.4 + math.sin(a * 31 + phase[2]) * 0.2)
            grow = out + w - corner * wave * 2.0
            ex, ey = (x / d if abs(x) == d else x / d * 0.35), (y / d if abs(y) == d else y / d * 0.35)
            row.append((x + ex * grow, y + ey * grow, z - (corner * wave * 3.0 if k > 5 else 0) + (0.25 * w if k > 6 else 0)))
        rows.append(row)
    s.grid(rows, "cloth")
    top = [(x, y, z + 0.001) for x, y, z in rows[0][:-1]]
    s.grid([[tuple(c + (0 - c) * k if a < 2 else 75 for a, c in enumerate(p)) for p in top + top[:1]] for k in (0, 0.5, 0.97)], "cloth")
    s.lathe((0, 0, 0), [(0, 2.0), (6, 2.6), (20, 1.6), (21, 0.8), (21, 0)], "metal", 28)
    s.lathe((0, 0, 0), [(3.6, 2.2), (3.6, 72)], "metal", 16)
    s.lathe((0, 0, 72), [(38, 0), (0, 0)], "wood", 24)
    return s, {"cloth": Look("#d9d5cb", 0.88, weave=0.22, vary=0.04, dirt=0.22, grit=0.1), "metal": painted("#1d1e20", 0.5, 0.5, "#74767a"), "wood": wood(tex, "oak", tone="#9b8468")}, (1024, 1024)


def place_setting(tex):
    s = Shape(52)
    s.lathe((-2, 0, 0), [(0, 0.35), (7, 0.35), (7.6, 0.1), (8, 0.2), (12.0, 1.7), (12.1, 1.95), (11.9, 2.05), (8.3, 0.85), (7.4, 0.7), (0, 0.7)], "china", 40)
    s.lathe((-2, 0, 0), [(11.85, 2.07), (11.3, 1.9), (11.2, 1.86)], "line", 40)
    r = random.Random(3)
    # What is left of the meal: a slice, potatoes, greens, sauce.
    s.lathe((-2, 0.4, 0.72), [(0, 0.12), (4.8, 0.1), (5.6, 0)], "sauce", 22)
    blob = lambda x, y, z, rx, ry, rz, m, t, n=8: s.grid([[(x + rx * math.cos(a) * math.sin(b) * r.uniform(0.9, 1.08), y + ry * math.sin(a) * math.sin(b) * r.uniform(0.9, 1.08), z + rz * (1 + math.cos(b)) * 0.5) for a in [i * 2 * math.pi / n for i in range(n)]] for b in (0.12, 0.8, 1.5, 2.3, 3.0)], m, tint=t)
    blob(-3.8, 0.8, 0.8, 3.6, 2.5, 1.7, "food", (0.2, 0.075, 0.03), 10)
    for _ in range(5):
        blob(1.2 + r.uniform(-1.4, 1.6), -2.4 + r.uniform(-1.6, 1.8), 0.85, 1.15, 1.0, 1.7, "food", (0.55, 0.34, 0.1))
    for _ in range(7):
        x, y = 0.6 + r.uniform(-1.8, 1.8), 3.4 + r.uniform(-1.2, 1.2)
        blob(x, y, 0.8, 1.1, 0.5, 1.4, "food", (0.05, 0.14, 0.025), 6)
    # A fork on the left, a knife on the right.
    s.grid([[(-16.2 - w, y, z), (-16.2 + w, y, z)] for y, w, z in ((-9, 0.55, 0.5), (-5, 0.4, 0.75), (0, 0.28, 0.85), (3.5, 0.4, 0.55), (5, 1.0, 0.45), (7, 1.05, 0.8))], "steel")
    for i in range(4):
        s.box((-17.1 + i * 0.52, 6.8, 0.75), (-16.86 + i * 0.52, 10.4, 0.9), "steel", 0, turn=("x", 6, (0, 6.8, 0.8)))
    s.box((12.4, -9.5, 0.1), (13.2, 0.5, 0.6), "steel", 0.15)
    s.grid([[(12.2, y, 0.25), (12.2 + w, y, 0.35)] for y, w in ((0.4, 1.0), (3, 1.7), (7, 1.75), (9.6, 1.2), (10.8, 0.2))], "steel")
    # The glass, as a clear shell with wine in it. Drawn with the glass material of the game.
    s.lathe((18, 9, 0), [(3.0, 0.05), (2.9, 0.25), (0.6, 0.6), (0.38, 1.2), (0.38, 5.4), (1.2, 6.2), (2.7, 8), (2.95, 9.8), (2.5, 13.9)], "clear", 20, node="Glass")
    s.lathe((18, 9, 0), [(0, 6.35), (1.15, 6.5), (2.55, 8.05), (2.75, 9), (0, 9.02)], "wine", 16)
    return s, {"china": Look("#dedbd4", 0.14, dirt=0.15, vary=0.03), "line": Look("#33454f", 0.2), "sauce": Look("#4a2410", 0.2, vary=0.15), "food": Look("#ffffff", 0.45, vary=0.3, grit=1.4, grit_size=0.4), "steel": CHROME, "wine": Look("#2a0208", 0.08, vary=0.02)}, (512, 512)


def bar_counter(tex):
    """Panels of dark wood under a stone top, a brass rail for the feet, shelves with a sink's back behind."""
    s = Shape(53)
    s.box((-110, 24, 0), (110, 70, 10), "plinth", 0.2)
    s.box((-110, 24, 10), (110, 68, 108.5), "wood", 0.2, grain="x", skip="-z")
    for i in range(5):
        x0 = -109 + i * 43.8
        s.box((x0, 67.6, 13), (x0 + 42.8, 69.6, 105), "panel", 0.35, 2)
        s.box((x0 + 5, 69.3, 19), (x0 + 37.8, 70.6, 99), "panel", 0.7, 2)
    s.box((-110, 67.8, 105), (110, 72, 108.6), "wood", 0.4, 2, grain="x")
    s.box((-110, 16, 108.4), (110, 84, 114), "stone", 0.7, 3, grain="x")
    s.box((-110, 0, 86), (110, 24, 90), "steel", 0.3, 2)
    s.box((-110, 0.6, 0), (110, 24, 8), "plinth", 0.2)
    for x in (-110, -56, -2, 52, 107.6):
        s.box((x, 1, 8), (x + 2.4, 24, 86), "wood", 0.15)
    s.box((-107, 1.5, 46), (107, 23, 48), "wood", 0.15, grain="x")
    r = random.Random(5)
    for z in (8, 48):  # glasses and crates behind the bar
        for i in range(4):
            x0 = -106 + i * 54
            if r.random() < 0.6:
                s.box((x0 + 5, 4, z), (x0 + 42, 21, z + 20), "crate", 0.5)
    s.rod((-108, 80, 18), (108, 80, 18), 1.9, "brass", 14, 0.3)
    for x in (-96, -32, 32, 96):
        s.pipe([(x, 69.6, 24), (x, 75, 23.6), (x, 79, 21.4), (x, 80, 18)], 1.0, "brass", 10)
        s.lathe((x, 70, 24), [(2.6, 0), (2.6, 0.5), (1.4, 1)], "brass", 14, "y")
        s.lathe((x, 80, 18), [(2.3, -1.6), (2.3, 1.6)], "brass", 14, "x")
    return s, {"wood": wood(tex, "walnut", tone="#a89888", rough=0.38, scratch=0.4), "panel": wood(tex, "walnut", tone="#c0b0a0", rough=0.36, scratch=0.5, dirt=0.45), "stone": Look("#1d1f21", 0.16, speckle=("#6d6a64", 0.8, 0.42), vary=0.12, smudge=0.25, dirt=0.15, wear=0.1, wear_colour="#4d4d4b"), "plinth": Look("#17181a", 0.6, dirt=0.5, scratch=0.8), "steel": STEEL_X, "brass": Look("#a8853f", 0.27, 1.0, dirt=0.45, smudge=0.25, brushed="x"), "crate": Look("#2d3a44", 0.6, scratch=0.5)}, (2048, 1024)


def shop_shelf(tex):
    """A shelf unit with two faces, stocked with cartons, tins and bottles whose labels are our own."""
    s = Shape(54)
    r = random.Random(12)
    s.box((-160, -1.2, 12), (160, 1.2, 188), "back", 0.1)
    s.box((-160, -36, 0), (160, 36, 11), "steel", 0.3)
    for x in (-160, -53.8, 52.6, 157.6):
        s.box((x, -2, 0), (x + 2.4, 2, 190), "steel", 0.2)
    levels = [(11, 36, 40), (52, 32, 34), (88, 32, 32), (122, 28, 30), (154, 26, 30)]
    goods = tex["goods"]
    for z, deep, room in levels:
        for side in (1, -1):
            a = lambda y0, y1: (min(side * y0, side * y1), max(side * y0, side * y1))
            if z > 11:
                y0, y1 = a(1.2, deep)
                s.box((-160, y0, z - 2.5), (160, y1, z), "steel", 0.25)
            y0, y1 = a(deep - 0.2, deep + 0.5)
            s.box((-160, y0, z - 3.4), (160, y1, z + 0.4), "rail", 0.1, fit=(0, -160 * side, 160 * side, 2, z - 3.4, z + 0.4))
            x = -157
            while x < 148:
                g = r.randrange(len(goods))
                kind, w, h, d = goods[g]
                h = min(h, room - 2)
                n = r.randint(2, 6)
                missing = r.random() < 0.12
                for i in range(n):
                    if x + w > 157:
                        break
                    front = deep - 1.5 - r.random() * 1.5
                    if missing or r.random() < 0.08:
                        x += w + 0.4
                        continue
                    u0, u1 = g / len(goods), (g + 1) / len(goods)
                    # the pictures of the goods lie side by side in one strip
                    span = (x - (x + w - x) * g, x + w * (len(goods) - g))
                    f = (0, span[0], span[1], 2, z, z + h) if side > 0 else (0, x + w * (g + 1), x + w * (g + 1) - w * len(goods), 2, z, z + h)
                    y0, y1 = a(max(front - d, 2), front)
                    if kind == "box":
                        s.box((x, y0, z), (x + w, y1, z + h), "goods", 0, fit=f, skip="-z" + ("-y" if side > 0 else "+y"))
                    else:
                        cy = side * (front - w / 2)
                        p = [(w / 2 * 0.96, 0), (w / 2, 0.4), (w / 2, h - 0.5), (w / 2 * 0.93, h), (0, h - 0.2)] if kind == "tin" else [(w / 2 * 0.95, 0), (w / 2, 0.6), (w / 2, h * 0.62), (w / 2 * 0.42, h * 0.82), (w / 2 * 0.4, h * 0.94), (w / 2 * 0.46, h * 0.94), (w / 2 * 0.46, h), (0, h)]
                        s.lathe((x + w / 2, cy, z), p, "goods", 8, fit=f)
                    x += w + 0.4
                x += r.random() * 1.5
    return s, {"steel": painted("#b7b8b4", 0.4, 0.5, "#6a6a68", dirt=0.4, scratch=0.4), "back": painted("#a5a6a2", 0.45, 0.2, dirt=0.5), "rail": Look("#ffffff", 0.35, picture=tex["prices"]), "goods": Look("#ffffff", 0.4, picture=tex["goods_picture"], vary=0.05, dirt=0.35)}, (2048, 2048)


# ---------------------------------------------------------------- light


def ceiling_lamp(tex):
    """The white tray around a glowing panel: the panel is the layout's own box."""
    s = Shape(61)
    s.box((-74, -18, 4.5), (74, 18, 9), "paint", 0.4, 2)
    for y0, y1 in ((-18, -14.2), (14.2, 18)):
        s.box((-74, y0, 0.6), (74, y1, 5), "paint", 0.5, 2)
    for x0, x1 in ((-74, -70.3), (70.3, 74)):
        s.box((x0, -14.4, 0.6), (x1, 14.4, 5), "paint", 0.5, 2)
    return s, {"paint": painted("#d5d5d0", 0.4, 0.2, dirt=0.35)}, (1024, 256)


def street_lamp(tex):
    """A steel pole that tapers, a door for the fuse at its foot, one arm and a flat lamp head."""
    s = Shape(62)
    s.lathe((0, 0, 0), [(13.5, 0), (13.5, 2.0), (12.8, 2.4), (9, 2.6)], "metal", 24)
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2
        s.lathe((11 * math.cos(a), 11 * math.sin(a), 2.2), [(1.4, 0), (1.4, 1.5), (0.8, 1.7), (0.8, 3), (0, 3)], "bolt", 6)
    s.lathe((0, 0, 0), [(8.6, 2.4), (8.4, 120), (7.9, 124), (7.2, 126), (6.6, 300), (5.4, 480), (5.0, 540)], "metal", 24)
    s.box((-4.4, 7.2, 56), (4.4, 9.0, 88), "metal", 0.4, 2)
    s.lathe((0, 9.0, 84), [(0.8, 0), (0.8, 0.3), (0, 0.3)], "bolt", 5, "y")
    s.box((-5, 7.9, 134), (5, 8.05, 144), "plate", 0, fit=(0, -5, 5, 2, 134, 144), turn=None)
    arm = [(0, 0, 530), (0, 1.5, 540), (0, 8, 549), (0, 22, 554), (0, 50, 557), (0, 88, 558.5)]
    s.pipe(arm, [5.0, 4.9, 4.4, 4.0, 3.7, 3.4], "metal", 16)
    # The head: flat, thin at its front, ribs above for the heat.
    s.profile([(82, 556), (84, 553.6), (142, 553.2), (143, 554), (141, 557), (118, 561.6), (92, 562), (83, 561)], -13, 13, "head", "x", 0.6, 2)
    for i in range(7):
        s.box((-10.5 + i * 3.3, 94, 560), (-9.7 + i * 3.3, 122, 563), "head", 0.2)
    s.lathe((0, 88, 561), [(2.8, 0), (2.8, 3), (2.2, 3.8), (0, 4)], "bolt", 14)
    return s, {"metal": painted("#3b4043", 0.45, 0.5, "#7c7d7b", dirt=0.5, vary=0.08), "bolt": Look("#6f7172", 0.5, 1.0, dirt=0.5), "head": painted("#33373a", 0.42, 0.3, dirt=0.4), "plate": Look("#ffffff", 0.4, picture=tex["plate"], dirt=0.3)}, (512, 2048)


# ---------------------------------------------------------------- pictures: signs, spines, labels


def draw_pictures(folder):
    """Our own small pictures. No brand, no real text beyond plain words."""
    from PIL import ImageFont

    folder.mkdir(parents=True, exist_ok=True)
    r = random.Random(1)
    out = {}

    def font(size):
        try:
            return ImageFont.truetype("DejaVuSans-Bold.ttf", size)
        except OSError:
            return ImageFont.load_default(size)

    def keep(name, image):
        path = folder / f"{name}.png"
        image.convert("RGB").save(path)
        out[name] = path

    i = Image.new("RGB", (640, 224), "#1c5a3a")
    d = ImageDraw.Draw(i)
    d.rectangle((8, 8, 631, 215), outline="#e8ece6", width=6)
    d.text((320, 80), "FIRE DOOR", font=font(76), fill="#eef1ea", anchor="mm")
    d.text((320, 160), "KEEP SHUT", font=font(58), fill="#eef1ea", anchor="mm")
    keep("sign", i)
    i = Image.new("RGB", (520, 240), "#d8b21c")
    d = ImageDraw.Draw(i)
    d.rectangle((6, 6, 513, 233), outline="#111", width=8)
    d.polygon([(110, 30), (190, 200), (30, 200)], fill="#111")
    d.polygon([(118, 70), (90, 135), (112, 135), (100, 185), (136, 120), (112, 120), (128, 70)], fill="#d8b21c")
    d.text((350, 90), "DANGER", font=font(62), fill="#111", anchor="mm")
    d.text((350, 160), "400 VOLTS", font=font(44), fill="#111", anchor="mm")
    keep("volt", i)
    i = Image.new("RGB", (260, 1180), "#0c1112")  # wired glass against a dark room
    d = ImageDraw.Draw(i)
    for y in range(1180):
        d.line((0, y, 260, y), fill=(12 + y // 160, 17 + y // 140, 19 + y // 130))
    for k in range(-1200, 1500, 26):
        d.line((k, 0, k + 1180, 1180), fill="#39423f", width=2)
        d.line((k, 1180, k + 1180, 0), fill="#39423f", width=2)
    keep("wired", i)
    i = Image.new("RGB", (420, 600), "#dcd9d0")
    d = ImageDraw.Draw(i)
    d.rectangle((36, 40, 250, 58), fill="#3a3d42")
    y = 90
    while y < 560:
        if r.random() < 0.12:
            d.rectangle((40, y, 380, y + 70), outline="#777", width=2)
            for k in range(6):
                h = r.randint(8, 58)
                d.rectangle((60 + k * 52, y + 66 - h, 90 + k * 52, y + 66), fill=r.choice(("#4a6b88", "#8a5d3a", "#6d7f62")))
            y += 86
        else:
            d.line((40, y, r.randint(240, 380), y), fill="#8b8983", width=4)
            y += 14
    keep("paper", i)
    i = Image.new("RGB", (300, 100), "#d9d4c4")
    d = ImageDraw.Draw(i)
    d.text((150, 50), "2019 - 2024", font=font(40), fill="#33332f", anchor="mm")
    keep("label", i)
    i = Image.new("RGB", (240, 240), "#caa526")
    d = ImageDraw.Draw(i)
    d.text((120, 90), "LP", font=font(80), fill="#141414", anchor="mm")
    d.text((120, 175), "0417", font=font(64), fill="#141414", anchor="mm")
    keep("plate", i)
    i = Image.new("RGB", (560, 520), "#08090a")  # an induction hob
    d = ImageDraw.Draw(i)
    for x, y, q in ((150, 150, 100), (400, 140, 78), (150, 380, 78), (400, 370, 100)):
        for k in (q, q - 5):
            d.ellipse((x - k, y - k, x + k, y + k), outline="#5d6265", width=2)
        d.line((x - 12, y, x + 12, y), fill="#5d6265", width=2)
        d.line((x, y - 12, x, y + 12), fill="#5d6265", width=2)
    for k in range(7):
        d.ellipse((190 + k * 30, 492, 200 + k * 30, 502), outline="#8a8f92", width=2)
    keep("hob", i)
    i = Image.new("RGB", (96, 640), "#ffffff")  # the back of a book, tinted per book
    d = ImageDraw.Draw(i)
    for y in range(0, 640, 2):
        k = r.randint(222, 255)
        d.line((0, y, 96, y), fill=(k, k, k), width=2)
    for y, h in ((52, 6), (66, 3), (548, 3), (560, 6)):
        d.rectangle((0, y, 96, y + h), fill="#c9b98a")
    t = Image.new("L", (420, 60), 0)
    td = ImageDraw.Draw(t)
    x = 6
    for w in (120, 70, 150):
        td.rounded_rectangle((x, 20, x + w - 14, 40), 6, fill=210)
        for k in range(x + 12, x + w - 20, 15):
            td.line((k, 18, k, 42), fill=0, width=4)
        x += w
    t = t.rotate(90, expand=True)
    i.paste("#e9dcb4", (18, 100), t)
    keep("spine", i.filter(ImageFilter.GaussianBlur(0.6)))
    i = Image.new("RGB", (300, 440))  # a photograph of a coast in a frame
    d = ImageDraw.Draw(i)
    for y in range(440):
        k = y / 440
        c = (int(190 - 60 * k), int(175 - 30 * k), int(150 + 20 * k)) if k < 0.5 else (int(60 + 40 * k), int(80 + 20 * k), int(90 + 5 * k))
        d.line((0, y, 300, y), fill=c)
    d.polygon([(0, 220), (70, 160), (130, 205), (210, 140), (300, 218)], fill="#4a5358")
    keep("photo", i.filter(ImageFilter.GaussianBlur(1.5)))
    i = Image.new("RGB", (512, 512))  # a leaf with bands
    d = ImageDraw.Draw(i)
    for y in range(512):
        k = 0.5 + 0.5 * math.sin(y * 0.11 + 1.6 * math.sin(y * 0.031))
        jag = [r.uniform(-1, 1) for _ in range(9)]
        for x in range(0, 512, 4):
            q = k + 0.35 * math.sin(x * 0.05 + y * 0.09) + 0.25 * jag[x // 64]
            q = max(0, min(1, q))
            d.rectangle((x, y, x + 4, y), fill=(int(28 + 42 * q), int(52 + 48 * q), int(30 + 22 * q)))
    keep("leaf", i.filter(ImageFilter.GaussianBlur(1.6)))
    # Prices along the edge of a shelf.
    i = Image.new("RGB", (4096, 48), "#b9bab5")
    d = ImageDraw.Draw(i)
    x = 20
    while x < 4050:
        d.rectangle((x, 6, x + 74, 42), fill=r.choice(("#e6e4da", "#e6e4da", "#e6e4da", "#d9b93a")))
        d.text((x + 37, 24), f"{r.randint(0, 9)}.{r.randint(10, 99)}", font=font(24), fill="#1b1b1b", anchor="mm")
        x += r.randint(90, 170)
    keep("prices", i)
    # Goods: sixteen labels side by side. (kind, width, height, depth) in centimetres.
    goods = [("box", 13, 28, 6), ("box", 16, 24, 7), ("box", 9, 18, 6), ("box", 19, 26, 8), ("box", 7, 20, 7), ("box", 11, 15, 9), ("tin", 7.5, 11, 7.5), ("tin", 8.5, 12, 8.5), ("tin", 6.6, 15, 6.6), ("tin", 10, 14, 10), ("bottle", 8.5, 27, 8.5), ("bottle", 9, 30, 9), ("bottle", 7, 24, 7), ("bottle", 8, 22, 8), ("box", 14, 21, 10), ("tin", 7.5, 9, 7.5)]
    names = ["OATS", "CORN", "TEA", "MUESLI", "MILK", "SUGAR", "BEANS", "TOMATO", "COLA", "PEACHES", "JUICE", "WATER", "OIL", "SAUCE", "RICE", "TUNA"]
    pairs = [("#a8712c", "#f0dfb8"), ("#c49a22", "#7a1c12"), ("#2f5a3c", "#e7dcb8"), ("#6b2f1f", "#e6c990"), ("#d8d9d6", "#2c5c8a"), ("#d6d2c6", "#a33a2a"), ("#7a2a1a", "#ecdcb0"), ("#9a2418", "#e9e2cc"), ("#171717", "#b8322a"), ("#c98a32", "#fdf0cf"), ("#c46a1c", "#f3e3b0"), ("#3a6f95", "#e8eef0"), ("#7d8a2a", "#f1ecc8"), ("#651a12", "#e2c04a"), ("#c9c0a8", "#29513c"), ("#24506e", "#dfe6e6")]
    cell = 256
    i = Image.new("RGB", (cell * 16, 512))
    for n, ((kind, *_), name, (back, front)) in enumerate(zip(goods, names, pairs)):
        c = Image.new("RGB", (cell, 512), back)
        d = ImageDraw.Draw(c)
        if kind == "bottle":
            d.rectangle((0, 0, cell, 30), fill=front)  # the cap
            d.rectangle((0, 30, cell, 210), fill=back)
            d.rectangle((0, 230, cell, 470), fill=front)
            at, ink, size = 330, back, 46
        elif kind == "tin":
            d.rectangle((0, 0, cell, 26), fill="#8f9192")
            d.rectangle((0, 486, cell, 512), fill="#8f9192")
            d.rectangle((0, 130, cell, 250), fill=front)
            at, ink, size = 190, back, 44
        else:
            d.rectangle((0, 60, cell, 190), fill=front)
            d.rectangle((0, 470, cell, 484), fill=front)
            at, ink, size = 125, back, 52
        while d.textlength(name, font=font(size)) > cell - 40:
            size -= 2
        d.text((cell / 2, at), name, font=font(size), fill=ink, anchor="mm")
        if kind != "bottle":
            for _ in range(26):
                x, y, q = r.randint(50, 206), r.randint(300, 430), r.randint(9, 30)
                k = r.uniform(0.6, 1.3)
                base = tuple(min(255, int(int(front[j : j + 2], 16) * k)) for j in (1, 3, 5))
                d.ellipse((x - q, y - q * 0.7, x + q, y + q * 0.7), fill=base)
        for q in range(3):
            d.line((30, 200 + 60 * (kind != "box") + q * 12, r.randint(150, 226), 200 + 60 * (kind != "box") + q * 12), fill=front if kind != "bottle" else back, width=3)
        i.paste(c, (n * cell, 0))
    keep("goods_picture", i)
    out["goods"] = goods
    return out


SHAPES = {
    "Door": door, "FireDoor": fire_door, "DoorJamb": door_jamb, "DoorHead": door_head,
    "KitchenHob": kitchen_hob, "KitchenSink": kitchen_sink, "KitchenDrawers": kitchen_drawers, "KitchenWall": kitchen_wall, "Fridge": fridge,
    "DeskComputer": desk_computer, "DeskScreen": desk_screen, "FilingCabinet": filing_cabinet, "SteelCupboard": steel_cupboard,
    "Bookcase": bookcase, "Television": television, "Plant": plant, "Candle": candle,
    "RestaurantTable": restaurant_table, "PlaceSetting": place_setting, "BarCounter": bar_counter, "ShopShelf": shop_shelf,
    "CeilingLamp": ceiling_lamp, "StreetLamp": street_lamp,
}
