"""The lift shaft and what runs in it, for the set `shaft`.

Centimetres, z up, y towards whoever stands on the landing. The front of the shaft's wall is at y = 0, the wall is 12 thick, and
the shaft lies behind it. Things seen from the landing are clean, everything behind the doors has been greased for thirty years.
"""
import math
import random

from props_lib import Look, Shape
from props_shapes import BLACK
from work_shapes import GAP, _portal, stainless

GREASY = Look("#5a5b59", 0.5, 0.75, vary=0.18, dirt=0.75, grit=0.3, smudge=0.4)
RAIL = Look("#8d8f8f", 0.3, 1.0, vary=0.08, dirt=0.5, smudge=0.35, scratch=0.5)
GALVANISED = Look("#8f9596", 0.46, 0.85, vary=0.16, dirt=0.65, grit=0.15, smudge=0.25)
PRIMER = Look("#5d3427", 0.75, 0.1, vary=0.2, dirt=0.7, grit=0.35)
ROPE = Look("#3c3d3d", 0.45, 0.8, vary=0.2, dirt=0.5)
CABLE = Look("#17181a", 0.6, vary=0.1, dirt=0.5)
YELLOW = Look("#b98a1c", 0.55, vary=0.12, dirt=0.6, scratch=0.6, grit=0.2)
SILL = Look("#8b8e90", 0.45, 0.95, scratch=0.8, dirt=0.6, brushed="x")


def _angle(s, a, b, wide, thick, material):
    """An L of steel along x from a to b, its corner at the lower back."""
    s.box((a[0], a[1], a[2]), (b[0], a[1] + thick, a[2] + wide), material, 0.1)
    s.box((a[0], a[1], a[2]), (b[0], a[1] + wide, a[2] + thick), material, 0.1)


def portal(tex):
    """The frame around a doorway into the shaft, with nothing in it: sill, reveal, and on the shaft's side the rail the doors hang from."""
    s = Shape(701)
    _portal(s)
    for k in (-1, 1):
        x0, x1 = sorted((k * 54.6, k * 57))
        s.box((x0, -12.6, 0), (x1, 0.2, 217), "steel", 0.1)
    s.box((-57, -12.6, 214.6), (57, 0.2, 217), "steelx", 0.1, grain="x")
    s.box((-60, -19.5, -3), (60, 6.4, 0.8), "sill", 0.15, grain="x")
    for y in (-17.2, -15.4, 1.6, 4.0):
        s.box((-60, y, 0.72), (60, y + 0.45, 0.86), "gap", 0, skip="-z")
    s.box((-60, -14, -38), (60, -13, -3), "galva", 0.1)
    for x in (-48, 0, 48):
        s.box((x - 2.5, -18.5, -14), (x + 2.5, -13, -3), "galva", 0.15)
    # The rail, its cover and the two rollers' stops.
    s.box((-106, -13.4, 219), (106, -12.4, 243), "galva", 0.1)
    s.box((-106, -20.5, 226), (106, -13.4, 227.4), "galva", 0.1)
    s.rod((-105, -18, 229.4), (105, -18, 229.4), 1.0, "rail", 8)
    s.box((-9, -21, 231), (9, -13.4, 241), "greasy", 0.4)
    for x in (-100, 100):
        s.lathe((x, -16.5, 236), [(0, 1.4), (4.6, 1.4), (5.0, 0.9), (5.0, -0.9), (4.6, -1.4), (0, -1.4)], "greasy", 18, "y")
    s.rod((-100, -16.5, 241), (100, -16.5, 241), 0.25, "rope", 5, 0)
    s.rod((-100, -16.5, 231), (100, -16.5, 231), 0.25, "rope", 5, 0)
    return s, {"steel": stainless(), "steelx": stainless(), "sill": SILL, "gap": GAP, "galva": GALVANISED, "rail": RAIL, "greasy": GREASY, "rope": ROPE}, (1024, 1024)


def _leaf(k):
    s = Shape(702 + k)
    flip = lambda a, b: tuple(sorted((k * a, k * b)))
    x0, x1 = flip(0.15, 57.5)
    s.box((x0, -1.1, 0.8), (x1, 0, 216.5), "steel", 0.15, 2, skip="-y")
    x0, x1 = flip(1.2, 54)
    s.box((x0, -0.05, 5), (x1, 0.08, 24), "kick", 0.03, skip="-y")
    # From the shaft: folded edges, two stiffeners, the plate with its rollers, the shoe in the sill.
    x0, x1 = flip(0.15, 57.5)
    s.box((x0, -1.3, 0.8), (x1, -1.1, 216.5), "galva", 0)
    for a, b in ((0.15, 1.2), (56.4, 57.5)):
        x0, x1 = flip(a, b)
        s.box((x0, -3.2, 0.8), (x1, -1.3, 216.5), "galva", 0.1)
    for z in (0.8, 215.4):
        x0, x1 = flip(1.2, 56.4)
        s.box((x0, -3.2, z), (x1, -1.3, z + 1.1), "galva", 0.1)
    for x in (18, 38):
        x0, x1 = flip(x, x + 6)
        s.box((x0, -2.9, 1.9), (x1, -1.3, 215.4), "galva", 0.3)
    x0, x1 = flip(3, 54)
    s.box((x0, -3.0, 210), (x1, -2.2, 233), "greasy", 0.2)
    for x in (11, 46):
        s.lathe((k * x, -2.4, 233), [(0, 1.8), (3.4, 1.8), (3.7, 1.2), (3.1, 0.6), (3.7, 0), (3.4, -0.4), (0, -0.4)], "rail", 18, "y")
    x0, x1 = flip(6, 52)
    s.box((x0, -1.9, -0.9), (x1, -1.4, 0.8), "gap", 0)
    x0, x1 = flip(0.0, 0.15)
    s.box((x0, -1.1, 0.8), (x1, 0, 216.5), "gap", 0)
    return s, {"steel": stainless(smudge=0.12), "kick": Look("#8f9294", 0.42, 1.0, brushed="x", scratch=1.0, dirt=0.45, vary=0.08), "galva": GALVANISED, "greasy": GREASY, "rail": RAIL, "gap": GAP}, (1024, 1024)


def leaf_left(tex):
    return _leaf(-1)


def leaf_right(tex):
    return _leaf(1)


def well(tex):
    """Everything that is screwed to the walls of one storey for two lifts side by side. x = 0 is the middle between their doors, z = 0 the floor."""
    s = Shape(705)
    r = random.Random(5)
    for lift in (-76, 76):
        for k in (-1, 1):
            x = lift + k * 72.5
            # The rail is a T: its foot towards the wall, its nose towards the car.
            s.box((min(x, x + k * 1.0), -96, -25), (max(x, x + k * 1.0), -84, 335), "rail", 0)
            s.box((min(x, x - k * 6.2), -90.8, -25), (max(x, x - k * 6.2), -89.2, 335), "rail", 0)
            for z in (40, 220):
                s.box((min(x + k, x + k * 9), -99, z), (max(x + k, x + k * 9), -81, z + 7), "primer", 0.2)
                for y in (-97, -83):
                    s.lathe((x, y, z + 3.5), [(0, -k * 1.4), (1.3, -k * 1.4), (1.3, 0)], "greasy", 6, "x")
    # Steel between the two shafts and along the back, where the landing's floor meets it.
    s.box((-4, -345, -23), (4, -13, -21.6), "primer", 0.1)
    s.box((-0.6, -345, -21.6), (0.6, -13, -7), "primer", 0)
    s.box((-4, -345, -7), (4, -13, -5.6), "primer", 0.1)
    s.box((-163, -210, -20), (163, -207, -4), "primer", 0.2)
    s.box((-163, -216, -20), (163, -207, -18.6), "primer", 0.1)
    # Behind the second beam: the counterweights' rails, a duct for cables, a pipe, a junction box.
    for x in (-128, -24, 24, 128):
        s.box((x - 2.5, -330, -25), (x + 2.5, -328, 335), "rail", 0)
        s.box((x - 0.6, -328, -25), (x + 0.6, -323, 335), "rail", 0)
    s.box((-158, -344, -25), (-146, -337, 335), "galva", 0.2)
    for z in (30, 150, 270):
        s.box((-159, -345, z), (-145, -336.4, z + 3), "galva", 0.1)
        s.box((139, -345, z), (156, -334.5, z + 2.4), "galva", 0.1)
    s.rod((147.5, -339, -25), (147.5, -339, 335), 3.2, "red", 12, 0)
    s.box((-8, -345, 118), (12, -334, 146), "galva", 0.6, 2)
    s.pipe([(2, -338, 118), (3, -339, 80), (-4, -341, 40), (-20, -342, 14), (-60, -342, 6), (-146, -342, 4)], 0.8, "cable", 6)
    for x in (-10, -7.5):
        s.pipe([(x, -343, -25), (x + r.uniform(-1, 1), -343, 100), (x, -343, 335)], 0.6, "cable", 5)
    return s, {"rail": RAIL, "primer": PRIMER, "greasy": GREASY, "galva": GALVANISED, "red": Look("#7a1d17", 0.5, vary=0.12, dirt=0.7, grit=0.1), "cable": CABLE}, (1024, 1024)


def ropes(tex):
    """One storey of the five ropes a car hangs from, their middle at the origin."""
    s = Shape(706)
    for n in range(5):
        x, y = (n - 2) * 3.4, (n % 2) * 3.0 - 1.5
        s.rod((x, y, 0), (x, y, 360), 0.8, "rope", 7, 0)
    return s, {"rope": ROPE}, (256, 256)


def ropes_torn(tex):
    """The same, snapped: they hang from above and end in brooms of wire."""
    s = Shape(707)
    r = random.Random(3)
    for n in range(5):
        x, y, end = (n - 2) * 3.4, (n % 2) * 3.0 - 1.5, r.uniform(20, 230)
        bend = lambda t: math.sin(t * 2.1 + n) * 9 * t * t
        points = [(x + bend(t), y + bend(t + 0.7) * 0.7, 360 - (360 - end) * t) for t in (k / 9 for k in range(10))]
        s.pipe(points, 0.8, "rope", 7)
        a = points[-1]
        for k in range(7):
            w = 2 * math.pi * k / 7
            far = r.uniform(5, 14)
            s.pipe([a, (a[0] + math.cos(w) * far * 0.35, a[1] + math.sin(w) * far * 0.35, a[2] - far * 0.7), (a[0] + math.cos(w) * far, a[1] + math.sin(w) * far, a[2] - far * r.uniform(0.6, 1.2))], 0.16, "rope", 4)
    return s, {"rope": ROPE}, (256, 256)


def car(tex):
    """A car from outside, as one sees it from above or below. Its floor is at z = 0, its door at y = -20."""
    s = Shape(708)
    w, d0, d1, h = 66, -160, -20, 230
    s.box((-w, d0, -6), (w, d1, 0), "galva", 0.3)
    s.box((-w, d0, 0), (w, d0 + 1.6, h), "galva", 0.1)
    for k in (-1, 1):
        x0, x1 = sorted((k * w, k * (w - 1.6)))
        s.box((x0, d0, 0), (x1, d1, h), "galva", 0.1)
        for y in (-146, -118, -62, -34):
            x0, x1 = sorted((k * w, k * (w + 2.2)))
            s.box((x0, y - 3, 0), (x1, y + 3, h), "galva", 0.3)
    s.box((-w, d1 - 1.5, 0), (w, d1, h), "steel", 0.1)
    s.box((-0.2, d1 - 0.3, 1), (0.2, d1 + 0.05, 216), "gap", 0)
    s.box((-w, d0, h - 3), (w, d1, h), "roof", 0.3)
    # Below: the frame it stands on.
    for y in (-150, -112, -68, -30):
        s.box((-w, y - 3, -14), (w, y + 3, -6), "primer", 0.2)
    s.box((-w - 3, -96, -26), (w + 3, -84, -14), "primer", 0.3)
    # Above: the yoke, its uprights and shoes, the plate where the ropes end.
    for y in (-97, -86):
        s.box((-w - 3, y, h + 26), (w + 3, y + 3, h + 44), "primer", 0.3)
        s.box((-w - 3, y - 1.5, h + 42.6), (w + 3, y + 4.5, h + 44), "primer", 0.1)
    for k in (-1, 1):
        x0, x1 = sorted((k * (w + 0.4), k * (w + 3)))
        s.box((x0, -97, -26), (x1, -83, h + 44), "primer", 0.2)
        s.box((min(k * (w - 6), k * (w + 3)), -95, h + 44), (max(k * (w - 6), k * (w + 3)), -85, h + 58), "greasy", 0.6)
    s.box((-12, -99, h + 44), (12, -81, h + 47), "greasy", 0.3)
    for n in range(5):
        x, y = (n - 2) * 3.4, -90 + (n % 2) * 3.0 - 1.5
        s.rod((x, y, h + 47), (x, y, h + 72), 1.5, "rail", 8)
    # On the roof: a hatch, a rail to hold on to, the box and the fan, oil and thirty years of dust.
    s.box((18, -60, h), (54, -28, h + 2.4), "roof", 0.4)
    s.box((33, -31, h + 2.4), (41, -29, h + 5), "greasy", 0.3)
    for a, b in (((-62, -156), (62, -156)), ((-62, -156), (-62, -110)), ((62, -156), (62, -110))):
        for z in (45, 90):
            s.rod((*a, h + z), (*b, h + z), 1.5, "yellow", 10)
    for x, y in ((-62, -156), (62, -156), (-62, -110), (62, -110), (0, -156)):
        s.rod((x, y, h), (x, y, h + 90), 1.5, "yellow", 10)
    s.box((-58, -62, h), (-22, -34, h + 24), "box", 0.6, 2)
    s.box((-54, -34, h + 5), (-46, -33.2, h + 17), "red", 0.2)
    s.lathe((38, -128, h), [(13, 0), (13, 11), (11, 13), (0, 13)], "galva", 22)
    s.pipe([(-40, -48, h + 24), (-38, -60, h + 40), (-10, -78, h + 30), (0, -80, h + 48)], 1.0, "cable", 7)
    s.pipe([(-24, -46, h + 6), (0, -40, h + 2), (18, -70, h + 2), (34, -112, h + 3)], 1.2, "cable", 7)
    return s, {"galva": GALVANISED, "steel": stainless(0.4, dirt=0.4), "roof": Look("#4b4c4a", 0.7, 0.4, vary=0.3, dirt=1.0, grit=0.7, grit_size=0.4, smudge=0.5), "primer": PRIMER, "greasy": GREASY, "rail": RAIL, "yellow": YELLOW, "box": Look("#7f8482", 0.5, 0.2, dirt=0.6, vary=0.1), "red": Look("#a3221a", 0.45, dirt=0.4), "cable": CABLE, "gap": GAP}, (1024, 1024)


def lamp(tex):
    """A bulkhead lamp in a cage, its back at y = 0."""
    s = Shape(709)
    s.lathe((0, 0, 0), [(9, 0), (9, 2.4), (8, 3.4), (0, 3.4)], "galva", 24, "y")
    s.lathe((0, 3.2, 0), [(6.6, 0), (6.4, 3.0), (4.6, 5.8), (0, 7.0)], "x", 24, "y", node="Glow")
    for k in range(4):
        a = math.pi * k / 4
        c, q = math.cos(a), math.sin(a)
        s.pipe([(c * 8.4, 3, q * 8.4), (c * 7.6, 7.5, q * 7.6), (c * 4, 11, q * 4), (0, 12, 0), (-c * 4, 11, -q * 4), (-c * 7.6, 7.5, -q * 7.6), (-c * 8.4, 3, -q * 8.4)], 0.35, "greasy", 5)
    return s, {"galva": GALVANISED, "greasy": GREASY, "x": BLACK}, (256, 256)

