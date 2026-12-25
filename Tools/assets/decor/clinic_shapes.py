"""What stands in an evening clinic: the waiting room, the rooms where people are looked at, and what lights them, for the set `clinic`.

Centimetres, z up, y towards whoever looks at the thing. What stands or hangs at a wall has the wall at y = 0. Nothing here is copied from
a real product, and no name on it is a real one. The radiographs are photographs, see clinic.json.
"""
import math
import random

import bmesh
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageOps

from home_shapes import Soft
from props_lib import Look, Shape, V, around
from props_shapes import BLACK, RUBBER
from small_shapes import COAT, Kit, _hook, _hung, cut_coat
from work_shapes import ALU, ZINC, art, font, spread

ENAMEL = Look("#cfd2d0", 0.35, vary=0.03, dirt=0.3, smudge=0.2, wear=0.15, wear_colour="#8d9294")  # white paint on steel
STEEL = Look("#b9bdc0", 0.28, 0.95, vary=0.05, dirt=0.2, smudge=0.35, brushed="x")
CHROME = Look("#c6cacc", 0.16, 1.0, vary=0.03, dirt=0.2, smudge=0.3)
VINYL = Look("#35545a", 0.48, vary=0.07, grit=0.12, dirt=0.35, smudge=0.25, wear=0.1, wear_colour="#5c7a7e")
WHITE = Look("#d3d4d0", 0.45, vary=0.03, dirt=0.25, smudge=0.15)
PAPER = Look("#dad9d3", 0.85, vary=0.03, dirt=0.08)
CASTOR = {"tyre": RUBBER, "hub": Look("#9ea2a4", 0.4, 0.6)}
OAK = Look("#8a6a48", 0.5, vary=0.14, grit=0.12, dirt=0.3, smudge=0.15)


def castor(s, x, y, r=3.6, turn=0.0):
    t = ("z", turn, (x, y, 0))
    s.lathe((x, y - 0.9, r), [(0, 0), (r, 0), (r, 1.8), (0, 1.8)], "tyre", 18, "y")
    s.lathe((x, y - 1.05, r), [(0, 0), (r * 0.5, 0), (r * 0.5, 2.1), (0, 2.1)], "hub", 12, "y")
    s.box((x - 0.8, y - 1.5, r), (x + 0.8, y + 1.5, r * 2 + 1.0), "hub", 0.2, turn=t)


def star(s, legs=5, reach=26.0, high=9.0, turn=12.0, tube="chrome", rise=5.0):
    """The foot of a stool or a stand on castors."""
    for n in range(legs):
        a = math.radians(turn + n * 360 / legs)
        x, y = reach * math.cos(a), reach * math.sin(a)
        s.pipe([(0, 0, high + rise * 0.4), (x * 0.45, y * 0.45, high + rise * 0.1), (x * 0.92, y * 0.92, high - 1.0)], [1.8, 1.6, 1.3], tube, 10)
        castor(s, x * 0.95, y * 0.95, 2.9, math.degrees(a))


# ---------------------------------------------------------------- where people lie and sit


def couch(tex):
    """An examination couch with its head to the left, 190 long, and paper drawn over it."""
    s = Shape(951)
    for x in (-88, 88):
        for y in (6, 58):
            s.rod((x, y, 0.6), (x, y, 54), 1.6, "enamel", 14)
            s.lathe((x, y, 0), [(0, 0), (2.4, 0), (2.4, 1.6), (0, 1.6)], "black", 14)
        s.rod((x, 6, 17), (x, 58, 17), 1.3, "enamel", 12)
        s.rod((x, 6, 50), (x, 58, 50), 1.3, "enamel", 12)
    for y in (6, 58):
        s.rod((-88, y, 17), (88, y, 17), 1.3, "enamel", 12)
        s.box((-92, y - 1.6, 52), (92, y + 1.6, 57), "enamel", 0.5, 2)
    s.box((-86, 7, 18.2), (86, 57, 19.4), "enamel", 0.2)
    s.box((-37, 0.6, 57), (95, 63.4, 66), "vinyl", 2.4, 4)
    s.box((-95, 0.6, 57), (-38, 63.4, 66), "vinyl", 2.4, 4, turn=("y", 17, (-38, 0, 58)))
    s.rod((-64, 32, 57.5), (-80, 32, 69), 1.0, "chrome", 10)
    # the roll at the head end, and the paper over everything
    s.lathe((-99, 8, 60), [(0, 0), (5.2, 0), (5.2, 48), (0, 48)], "paper", 22, "y")
    s.rod((-99, 4, 60), (-99, 60, 60), 0.8, "chrome", 10)
    r = random.Random(5)
    path = [(-99, 65.4), (-95.6, 86.4), (-80, 80.6), (-60, 74.4), (-45, 69.4), (-37, 67.2), (-20, 66.7), (10, 66.6), (40, 66.9), (70, 66.6), (92, 66.5), (96.4, 64.6), (97.2, 58), (97.9, 47), (99.4, 38)]
    rows = []
    for n, (x, z) in enumerate(path):
        rows.append([(x + r.uniform(-0.6, 0.6), 8 + 48 * k / 12, z + (0.55 * math.sin(k * 1.9 + n * 0.8) + r.uniform(-0.2, 0.35) if 1 < n < 11 else 0.15 * math.sin(k * 2.2 + n))) for k in range(13)])
    s.grid(rows, "paper", grain="x")
    s.grid([[(x, y, z - 0.12) for x, y, z in row[::-1]] for row in rows[10:]], "paper", grain="x")
    return s, {"enamel": ENAMEL, "vinyl": VINYL, "chrome": CHROME, "paper": PAPER, "black": BLACK}, (1024, 1024)


def paper_strip(tex):
    """Couch paper that somebody dragged along: 50 wide, about three metres, torn at its far end (+x)."""
    s = Shape(952)
    r = random.Random(8)
    n, k = 56, 12
    rows = []
    for i in range(n + 1):
        t = i / n
        x = -150 + 300 * t
        side = 16 * math.sin(t * 5.2 + 0.4) + 5 * math.sin(t * 13)
        twist = 0.5 * math.sin(t * 6.1 + 1.2)
        row = []
        for j in range(k + 1):
            v = j / k - 0.5
            lift = max(0.0, 5.5 * math.sin(t * 17 + v * 2.2) * math.sin(t * 5.0 + 0.6) + 2.2 * math.sin(t * 41 + v * 5) + 1.6 * v * math.sin(t * 9))
            edge = r.uniform(0, 7) if i == n else 0
            row.append((x + v * 50 * math.sin(twist) * 0.4 - edge, side + v * 50 * math.cos(twist * 0.6), 0.25 + lift))
        rows.append(row)
    s.grid(rows, "paper", grain="x")
    s.grid([[(x, y, z - 0.1) for x, y, z in row[::-1]] for row in rows], "paper", grain="x")
    return s, {"paper": Look("#d2d1cb", 0.88, vary=0.05, dirt=0.3)}, (1024, 512)


def stool(tex):
    s = Shape(953)
    star(s)
    s.rod((0, 0, 9), (0, 0, 28), 2.6, "black", 18)
    s.rod((0, 0, 28), (0, 0, 46), 1.5, "chrome", 16)
    s.lathe((0, 0, 0), [(0, 46), (13, 46), (13, 47), (17.4, 47.6), (18.4, 49.2), (18.4, 51.6), (17.0, 53.6), (10, 54.4), (0, 54.2)], "vinyl", 36)
    s.lathe((0, 0, 0), [(18.5, 49.0), (18.8, 49.3), (18.5, 49.6)], "chrome", 36)
    return s, {"chrome": CHROME, "vinyl": VINYL, "black": BLACK, **CASTOR}, (512, 512)


def seat_row(tex, seats=3, wide=54.0):
    """Seats on a beam as every waiting room has them, for a wall behind them."""
    s = Shape(954 + seats)
    half = seats * wide / 2
    s.box((-half + 6, 24, 30), (half - 6, 30, 36), "frame", 0.4, 2)
    for x in (-half + 22, half - 22):
        s.box((x - 2.2, 25, 3), (x + 2.2, 29, 31), "frame", 0.4)
        s.box((x - 2.4, 6, 0), (x + 2.4, 54, 3.2), "frame", 0.8, 2)
    for n in range(seats):
        x = -half + (n + 0.5) * wide
        s.box((x - 24, 10, 38), (x + 24, 56, 45), "cloth", 2.2, 4, turn=("x", 3, (x, 10, 40)))
        s.box((x - 23.4, 11, 36.6), (x + 23.4, 55, 38.4), "frame", 0.3, turn=("x", 3, (x, 10, 40)))
        s.box((x - 23.6, 6.4, 46), (x + 23.6, 11.6, 84), "cloth", 2.0, 4, turn=("x", 9, (x, 9, 46)))
        for side in (-1, 1):
            s.box((x + side * 16 - 1.6, 5.0, 34), (x + side * 16 + 1.6, 6.8, 76), "frame", 0.3, turn=("x", 9, (x, 9, 46)))
    for n in range(seats + 1):
        x = -half + n * wide
        s.pipe([(x, 27, 34), (x, 22, 50), (x, 21, 61), (x, 24, 63.4), (x, 48, 63.4), (x, 51, 61.8)], 1.1, "frame", 10)
        s.box((x - 2.4, 22, 63.6), (x + 2.4, 49, 65.8), "black", 0.9, 3)
    return s, {"frame": Look("#6f7577", 0.38, 0.7, vary=0.05, dirt=0.3, smudge=0.2), "cloth": Look("#3f5a66", 0.9, vary=0.08, weave=0.35, dirt=0.3), "black": BLACK}, (1024, 1024)


def child_table(tex):
    s = Shape(960)
    s.lathe((0, 0, 0), [(0, 44), (32, 44), (32.6, 44.6), (32.6, 46.4), (32, 47), (0, 47)], "top", 44)
    for n in range(3):
        a = math.radians(30 + n * 120)
        s.rod((22 * math.cos(a), 22 * math.sin(a), 44), (27 * math.cos(a), 27 * math.sin(a), 0), 1.9, "leg", 14)
    return s, {"top": Look("#d6a93b", 0.42, vary=0.05, dirt=0.3, smudge=0.25, scratch=0.3), "leg": Look("#b98f5c", 0.55, vary=0.1, grit=0.1)}, (512, 512)


def child_chair(tex):
    """A small chair in white, for a tint."""
    s = Shape(961)
    s.box((-14, -13, 26), (14, 13, 28.4), "paint", 0.8, 3)
    for x in (-11, 11):
        for y in (-10, 10):
            s.rod((x, y, 26.4), (x * 1.14, y * 1.14, 0), 1.3, "leg", 12)
        s.rod((x, -11.6, 28), (x, -13.6, 53), 1.0, "leg", 12)
    s.box((-14, -14.6, 42), (14, -12.8, 54), "paint", 0.8, 3)
    return s, {"paint": Look("#dcdcd8", 0.4, vary=0.04, dirt=0.3, scratch=0.25), "leg": Look("#b98f5c", 0.55, vary=0.1, grit=0.1)}, (512, 512)


def bead_maze(tex):
    """Beads on bent wires over a block of wood. It stands in all of them."""
    s = Shape(962)
    s.box((-16, -10, 0), (16, 10, 3.2), "wood", 0.7, 3)
    colours = ("red", "blue", "yellow", "green")
    ways = (("red", [(-13, -6, 3), (-13, -6, 16), (-9, -5, 25), (-2, -2, 27), (3, 2, 20), (6, 4, 11), (11, 5, 14), (13, 6, 22), (13, 6.4, 3)]),
            ("blue", [(-12, 6, 3), (-12, 6, 12), (-6, 7, 19), (0, 6, 12), (4, 0, 9), (8, -5, 17), (12, -7, 25), (13, -7, 14), (13, -7, 3)]),
            ("yellow", [(-4, -7, 3), (-5, -7, 13), (-8, 0, 21), (-4, 5, 30), (4, 5, 30), (6, 1, 22), (3, -5, 14), (4, -7, 3)]))
    for number, (colour, way) in enumerate(ways):
        fine = []
        for i in range(len(way) - 1):  # rounder than the corners
            p = [way[max(i - 1, 0)], way[i], way[i + 1], way[min(i + 2, len(way) - 1)]]
            for q in range(5):
                t = q / 5
                fine.append(tuple(0.5 * (2 * p[1][a] + (p[2][a] - p[0][a]) * t + (2 * p[0][a] - 5 * p[1][a] + 4 * p[2][a] - p[3][a]) * t * t + (3 * p[1][a] - p[0][a] - 3 * p[2][a] + p[3][a]) * t**3) for a in range(3)))
        fine.append(way[-1])
        s.pipe(fine, 0.24, colour, 7)
        for b in range(6):
            at = fine[(3 + b * 2 + number) if b < 3 else len(fine) - 4 - (b - 3) * 2]
            s.lathe(at, [(0, -1.4), (0.9, -1.15), (1.45, 0), (0.9, 1.15), (0, 1.4)], colours[(b + number) % 4], 14)
    paint = lambda c: Look(c, 0.32, vary=0.04, dirt=0.25, scratch=0.2)
    return s, {"wood": Look("#c29a63", 0.5, vary=0.1, grit=0.1), "red": paint("#b5301f"), "blue": paint("#2f5d98"), "yellow": paint("#d9a72c"), "green": paint("#3d7d4b")}, (512, 512)


def toy_blocks(tex):
    """Wooden blocks: a small tower, and the rest of it on the floor."""
    s = Shape(963)
    r = random.Random(12)
    for n, (dx, dy, turn) in enumerate(((0, 0, 4), (0.5, 0.2, -9), (-0.4, 0.6, 13))):
        s.box((-2 + dx, -2 + dy, n * 4), (2 + dx, 2 + dy, n * 4 + 3.98), ("red", "wood", "blue")[n], 0.25, 2, turn=("z", turn, (dx, dy, 0)))
    for n in range(12):
        a, far = r.uniform(0, 6.28), r.uniform(9, 30)
        x, y = far * math.cos(a), far * math.sin(a) * 0.8
        c = ("red", "yellow", "blue", "green", "wood")[n % 5]
        t = ("z", r.uniform(0, 90), (x, y, 0))
        if n % 3 == 0:
            s.box((x - 4, y - 2, 0), (x + 4, y + 2, 2), c, 0.25, 2, turn=t)
        elif n % 3 == 1:
            s.box((x - 2, y - 2, 0), (x + 2, y + 2, 4), c, 0.25, 2, turn=t)
        else:
            s.lathe((x, y, 0), [(0, 0), (1.9, 0), (1.9, 6), (0, 6)], c, 18)
    paint = lambda c: Look(c, 0.42, vary=0.05, dirt=0.3, scratch=0.3)
    return s, {"wood": Look("#c29a63", 0.55, vary=0.1, grit=0.1), "red": paint("#a8321f"), "blue": paint("#33608f"), "yellow": paint("#d3a430"), "green": paint("#47794c")}, (512, 512)


def _drawing(kind, seed):
    """What a child of six draws while it waits."""
    r = random.Random(seed)
    i = Image.new("RGB", (420, 297), "#e6e3da")
    d = ImageDraw.Draw(i)

    def crayon(points, colour, wide=6):
        for _ in range(3):
            d.line([(x + r.uniform(-1.6, 1.6), y + r.uniform(-1.6, 1.6)) for x, y in points], fill=colour, width=wide // 2, joint="curve")

    if kind == 0:  # a house, a sun, somebody tall and somebody small
        crayon([(90, 230), (90, 130), (200, 130), (200, 230), (90, 230)], "#8a4a2a")
        crayon([(80, 134), (145, 76), (212, 134)], "#a83022")
        crayon([(130, 230), (130, 178), (160, 178), (160, 230)], "#3c5f8c")
        crayon([(360 + 26 * math.cos(a), 56 + 26 * math.sin(a)) for a in [k * 0.4 for k in range(17)]], "#d9a01f", 8)
        for x, h in ((270, 90), (320, 58)):
            crayon([(x + 11 * math.cos(a), 230 - h + 11 * math.sin(a)) for a in [k * 0.5 for k in range(14)]], "#2f2f33")
            crayon([(x, 241 - h), (x, 208)], "#2f2f33")
            crayon([(x - 10, 232), (x, 208), (x + 10, 232)], "#2f2f33")
            crayon([(x - 14, 250 - h + 16), (x + 14, 250 - h + 14)], "#2f2f33")
        crayon([(20 + k * 12, 236 + r.uniform(-4, 4)) for k in range(32)], "#4b7c3a", 8)
    elif kind == 1:  # two towers, and a third that leans on them
        for x, w, h, lean in ((70, 58, 190, 0), (290, 62, 176, 0), (170, 54, 200, 62)):
            crayon([(x, 270), (x + lean, 270 - h), (x + w + lean, 270 - h + (16 if lean else 0)), (x + w, 270)], "#33353c")
            for row in range(7):
                for col in range(3):
                    if r.random() < 0.7:
                        f = (row + 0.7) / 8
                        cx, cy = x + lean * f + 10 + col * 15, 270 - h * f
                        crayon([(cx, cy), (cx + 6, cy)], "#d3a12a" if r.random() < 0.7 else "#5a7ba6", 8)
        crayon([(140 + 9 * k + r.uniform(-6, 6), 250 + r.uniform(-16, 16)) for k in range(16)], "#b5421c", 8)
    else:  # an aeroplane, and rain
        crayon([(90, 120), (300, 108), (340, 122), (300, 138), (92, 146), (70, 96), (90, 120)], "#3d5f94")
        crayon([(180, 128), (150, 196), (190, 192), (228, 126)], "#3d5f94")
        for _ in range(30):
            x, y = r.uniform(20, 400), r.uniform(200, 270)
            crayon([(x, y), (x - 4, y + 14)], "#5c82ad", 4)
    return i.filter(ImageFilter.GaussianBlur(0.6))


def child_drawings(tex):
    """Three drawings and the crayons they were made with, for a table or a floor."""
    s = Shape(964)
    looks = {}
    for n, (x, y, turn) in enumerate(((-13, 3, 11), (9, -6, -17), (12, 13, 34))):
        o = s.box((x - 14.8, y - 10.5, 0.02 + n * 0.12), (x + 14.8, y + 10.5, 0.1 + n * 0.12), f"sheet{n}", 0, skip="-z", turn=("z", turn, (x, y, 0)))
        c, q = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        spread(o, lambda px, py, pz, x=x, y=y, c=c, q=q: (0.5 - ((px - x) * c + (py - y) * q) / 29.6, 0.5 - ((py - y) * c - (px - x) * q) / 21.0))
        looks[f"sheet{n}"] = Look("#ffffff", 0.85, vary=0.02, picture=art(f"clinic_drawing{n}", _drawing(n, 40 + n)))
    r = random.Random(3)
    for n, c in enumerate(("red", "blue", "yellow", "green", "black")):
        x, y, a = r.uniform(-22, 24), r.uniform(-18, -8) if n % 2 else r.uniform(15, 22), r.uniform(0, 3.14)
        dx, dy = 4 * math.cos(a), 4 * math.sin(a)
        s.rod((x - dx, y - dy, 0.8), (x + dx, y + dy, 0.8), 0.48, c, 10)
        looks[c] = Look({"red": "#a8301f", "blue": "#2f5588", "yellow": "#cfa02a", "green": "#3f7541", "black": "#26262a"}[c], 0.6)
    return s, looks, (1024, 1024)


# ---------------------------------------------------------------- where people are looked at


def exam_lamp(tex):
    """A lamp on a stand that can be drawn over the couch. Its light falls at (0, 46, 150)."""
    s = Shape(970)
    star(s, 5, 27, 8, 8, "enamel", 4)
    s.rod((0, 0, 8), (0, 0, 96), 1.7, "enamel", 16)
    s.lathe((0, 0, 84), [(2.6, 0), (2.9, 0.6), (2.9, 7), (2.6, 7.6)], "black", 18)
    s.rod((0, 0, 92), (0, 0, 128), 1.2, "chrome", 14)
    arm = [(0, 0, 128), (0, 1, 146), (0, 5, 163), (0, 14, 174), (0, 27, 176), (0, 36, 172), (0, 41, 166)]
    s.pipe(arm, 1.0, "chrome", 12)
    t = around(("x", -22, (0, 43, 162)))
    s.lathe((0, 43, 162), [(0, 5.5), (4.5, 5.2), (5.4, 3.4), (12.6, -1.6), (14.8, -5.8), (14.8, -7.2), (14.2, -7.2), (14.0, -5.6)], "enamel", 36, turn=t)
    s.pipe([(14.6, 43, 160), (19, 43, 159), (19, 43, 154.5), (14.6, 43, 153.6)], 0.7, "black", 8, turn=t)
    s.lathe((0, 43, 162), [(0, -5.2), (6, -5.5), (13.9, -5.4)], "x", 32, node="Glow", turn=t)
    s.pipe([(0, -1.8, 88), (1, -6, 60), (4, -12, 24), (9, -20, 4), (20, -32, 0.6), (34, -30, 0.5)], 0.45, "black", 8)
    return s, {"enamel": ENAMEL, "chrome": CHROME, "black": BLACK, **CASTOR}, (512, 1024)


def _radiograph(path):
    """Without its rim, where the letters for left and right stand."""
    i = Image.open(path).convert("L")
    w, h = i.size
    return ImageOps.autocontrast(i.crop((round(w * 0.07), round(h * 0.06), round(w * 0.93), round(h * 0.97))), cutoff=1)


def _films(tex):
    """Two radiographs clipped to a sheet of white light, 80 by 43 cm at 12 points a centimetre."""
    i = Image.new("RGB", (960, 516), (214, 228, 236))
    shade = Image.new("L", (960, 516), 255)
    d = ImageDraw.Draw(shade)
    for k in range(26):  # the tubes behind the sheet are weaker towards its rim
        d.rectangle((k * 3, k * 2, 959 - k * 3, 515 - k * 2), outline=205 + k * 2, width=3)
    d.rectangle((474, 0, 486, 516), fill=70)
    i = Image.composite(i, Image.new("RGB", i.size, (120, 134, 142)), shade)
    for name, x0, wide, high, tilt in (("chest", 52, 372, 440, -0.8), ("knee", 602, 236, 424, 1.6)):
        film = _radiograph(tex[name]).resize((wide, high), Image.LANCZOS)
        film = film.point(lambda v: round(10 + v * 0.80))
        cold = Image.merge("RGB", (film.point(lambda v: round(v * 0.86)), film.point(lambda v: round(v * 0.96)), film))
        cover = Image.new("L", film.size, 255).rotate(tilt, Image.BICUBIC, expand=True)
        i.paste(cold.rotate(tilt, Image.BICUBIC, expand=True), (x0, 24), cover)
    return i


def xray_box(tex):
    """The lit box on a wall with a chest and a knee on it, 88 by 52. Its middle is the origin."""
    s = Shape(971)
    s.box((-44, 0, -26), (44, 8.6, 26), "enamel", 0.6, 2)
    s.box((-41.4, 8.4, -22.4), (41.4, 9.0, 23.4), "frame", 0.1)
    for x in (-20.4, 20.4):
        s.box((x - 18.6, 8.8, 21.6), (x + 18.6, 10.8, 23.6), "chrome", 0.4, 2)
    for x in (30, 35):
        s.box((x - 1.2, 8.6, -25), (x + 1.2, 9.8, -23), "black", 0.2)
    s.box((-40, 9.0, -21.4), (40, 9.1, 21.6), "x", 0, node="Glow", skip="-y", fit=(0, -40, 40, 2, -21.4, 21.6))
    s.pictures = {"Glow": {"emissive": _films(tex)}}
    s.pipe([(38, 2, -26), (38.6, 1.4, -40), (38.0, 1.0, -70), (38.4, 1.0, -112)], 0.42, "black", 8)
    return s, {"enamel": ENAMEL, "frame": Look("#6e7375", 0.4, 0.5), "chrome": CHROME, "black": BLACK}, (512, 512)


def eye_chart(tex):
    """A lit box with rows of letters that get smaller, 34 by 80."""
    s = Shape(972)
    s.box((-17, 0, -40), (17, 7, 40), "enamel", 0.6, 2)
    i = Image.new("RGB", (330, 790), (226, 233, 232))
    d = ImageDraw.Draw(i)
    y = 96
    for n, (row, size) in enumerate((("E", 150), ("F P", 104), ("T O Z", 76), ("L P E D", 56), ("P E C F D", 44), ("E D F C Z P", 34), ("F E L O P Z D", 27), ("D E F P O T E C", 21))):
        d.text((165, y), row, font=font(size, "Bold"), fill=(22, 24, 26), anchor="mm")
        d.text((14, y), str(n + 1), font=font(12, "Regular"), fill=(90, 96, 98), anchor="lm")
        if n in (5, 7):
            d.line((40, y + size * 0.75, 290, y + size * 0.75), fill=(58, 128, 84) if n == 5 else (170, 52, 44), width=5)
        y += round(size * 0.62 + 46)
    s.box((-15.4, 7.0, -38.2), (15.4, 7.1, 38.2), "x", 0, node="Glow", skip="-y", fit=(0, -15.4, 15.4, 2, -38.2, 38.2))
    s.pictures = {"Glow": {"emissive": i}}
    s.pipe([(12, 2, -40), (12.4, 1.2, -58), (12, 1.0, -92)], 0.4, "black", 8)
    return s, {"enamel": ENAMEL, "black": BLACK}, (512, 512)


def trolley(tex):
    """Five drawers on castors with a steel top, and what was needed last on it."""
    s = Shape(973)
    for x in (-25, 25):
        for y in (-17, 17):
            castor(s, x, y, 4.6)
    s.box((-29, -21, 11), (29, 21, 88), "enamel", 0.8, 2)
    z = 13.0
    for n, high in enumerate((22, 16, 12, 12, 10)):
        out = 3.5 if n == 3 else 0.0  # one was left open a little
        s.box((-27.4, 20.4, z), (27.4, 22.4 + out, z + high - 0.9), "front", 0.5, 2)
        s.box((-13, 22.2 + out, z + high - 4.2), (13, 24.4 + out, z + high - 2.4), "chrome", 0.5, 2)
        z += high
    s.box((-30, -22, 88), (30, 22, 89.2), "steel", 0.3)
    for lo, hi in (((-30, -22, 89), (30, -21, 93)), ((-30, -22, 89), (-29, 22, 93)), ((29, -22, 89), (30, 22, 93))):
        s.box(lo, hi, "steel", 0.3)
    s.pipe([(30, -14, 80), (36, -14, 82), (37, -10, 82.4), (37, 10, 82.4), (36, 14, 82), (30, 14, 80)], 1.1, "chrome", 12)
    # gauze, a bottle with a pump, a dish in the shape of a kidney, a roll of plaster
    s.box((-24, -16, 89.2), (-8, -4, 94.4), "carton", 0.2, turn=("z", 7, (-16, -10, 0)))
    s.box((-22.6, -14, 94.4), (-9.4, -6, 95.0), "paper", 0.1, turn=("z", 7, (-16, -10, 0)))
    s.lathe((-19, 9, 89.2), [(0, 0), (3.6, 0), (3.8, 0.6), (3.8, 11), (2.6, 13.2), (1.4, 13.8), (1.4, 15.4), (0, 15.4)], "blue", 22)
    s.pipe([(-19, 9, 104), (-19, 9, 107.4), (-19, 12.6, 107.0)], 0.5, "paint", 8)
    ring = [(9 + 11.4 * math.cos(a) * (1 - 0.22 * max(0, math.sin(a))), 6 + 6.6 * math.sin(a) - 1.6 * math.cos(a * 2)) for a in [k * math.pi / 14 for k in range(28)]]
    s.profile(ring, 89.2, 93.4, "chrome", "z", 0.3)
    s.profile([(9 + (x - 9) * 0.92, 6 + (y - 6) * 0.90) for x, y in ring], 93.3, 93.5, "inside", "z", 0)
    s.lathe((22, -12, 89.2), [(0, 0), (3.2, 0), (3.2, 2.5), (1.8, 2.5), (1.8, 0.1)], "paint", 20)
    return s, {"enamel": ENAMEL, "front": Look("#46697a", 0.38, vary=0.03, dirt=0.3, smudge=0.25, scratch=0.15), "chrome": CHROME, "steel": STEEL, "carton": Look("#7fa3ac", 0.7), "paper": PAPER, "blue": Look("#5b87a5", 0.25),
               "paint": WHITE, "inside": Look("#5d6163", 0.35, 0.9), **CASTOR}, (1024, 1024)


def swab_jars(tex):
    """Three glasses with steel lids, for cotton, sticks and plasters."""
    s = Shape(974)
    for n, x in enumerate((-12, 0, 12)):
        s.lathe((x, 0, 0), [(0, 0.3), (4.2, 0.3), (4.4, 0.8), (4.4, 6.5 + (n % 2) * 2), (0, 7.2 + (n % 2) * 2)], ("cotton", "sticks", "plaster")[n], 22)
        s.lathe((x, 0, 0), [(0, 0), (4.8, 0), (5.0, 0.6), (5.0, 11.4), (4.6, 12.0)], "x", 26, node="Glass")
        s.lathe((x, 0, 12), [(5.2, 0), (5.2, 1.4), (4.6, 2.0), (1.0, 2.2), (1.0, 3.0), (1.6, 3.6), (1.0, 4.4), (0, 4.5)], "chrome", 26)
    return s, {"cotton": Look("#d9d8d2", 0.95, vary=0.1, grit=0.6), "sticks": Look("#c9ab7c", 0.8, vary=0.2, grit=0.5), "plaster": Look("#c99a78", 0.8, vary=0.1), "chrome": CHROME}, (256, 256)


def instruments(tex):
    """A steel tray with scissors, tweezers, a syringe without a needle, and gauze."""
    s = Shape(975)
    s.box((-16, -10.5, 0), (16, 10.5, 0.4), "steel", 0.1)
    for lo, hi in (((-16.4, -10.9, 0), (16.4, -10.3, 2.2)), ((-16.4, 10.3, 0), (16.4, 10.9, 2.2)), ((-16.6, -10.9, 0), (-15.8, 10.9, 2.2)), ((15.8, -10.9, 0), (16.6, 10.9, 2.2))):
        s.box(lo, hi, "steel", 0.25, 2)
    s.box((-15.4, -9.8, 0.4), (15.4, 9.8, 0.7), "cloth", 0.1)
    for side in (-1, 1):  # scissors
        t = ("z", 24 + side * 8, (-6, 0, 0.8))
        s.box((-6, -0.45, 0.8 + (side > 0) * 0.25), (3.4, 0.45, 1.05 + (side > 0) * 0.25), "chrome", 0.05, turn=t)
        s.pipe([(-13.6 + 1.8 * math.cos(a), side * 0.9 + 1.4 * math.sin(a), 1.1) for a in [k * math.pi / 7 for k in range(15)]], 0.32, "chrome", 7, turn=around(t))
        s.box((-12, side * 0.5 - 0.35, 0.85), (-6, side * 0.2 + 0.35, 1.25), "chrome", 0.08, turn=t)
    for side in (-1, 1):  # tweezers
        s.box((0, -6.4 + side * 0.5, 0.8), (13, -5.9 + side * 0.5, 1.5), "chrome", 0.06, turn=("z", -8 + side * 1.6, (13, -6, 0.8)))
    s.rod((4, 5.6, 1.5), (12.5, 7.2, 1.5), 0.8, "clear", 14, 0.1)
    s.rod((12.5, 7.2, 1.5), (15.2, 7.7, 1.5), 0.35, "clear", 10, 0.05)
    s.box((-2.2, -3.6, 0.7), (4.6, 2.6, 2.0), "gauze", 0.4, 2, turn=("z", 14, (1, 0, 0)))
    return s, {"steel": STEEL, "chrome": CHROME, "cloth": Look("#5d8788", 0.95, weave=0.3), "gauze": Look("#d6d5cd", 0.95, weave=0.25, grit=0.3), "clear": Look("#b9c6cb", 0.2)}, (512, 512)


def sink(tex):
    """A basin with a tap for elbows, over a white splashboard. Its rim is at 86."""
    s = Shape(976)
    s.box((-36, 0, 78), (36, 1.4, 140), "board", 0.2)
    outer = [(-27, 1.4), (27, 1.4), (28, 24), (24, 37), (12, 43), (-12, 43), (-24, 37), (-28, 24)]
    s.profile(outer, 70, 86, "ceramic", "z", 1.6, 3)
    s.profile([(x * 0.84, 5.5 + (y - 5.5) * 0.86 if y > 5 else 9.5) for x, y in outer], 85.7, 86.3, "bowl", "z", 0.1)
    s.lathe((0, 24, 86.35), [(0, 0), (2.4, 0), (2.4, 0.15), (0, 0.15)], "chrome", 18)
    s.rod((0, 1.4, 102), (0, 7, 102), 2.6, "chrome", 18)
    s.pipe([(0, 6, 102), (0, 14, 104.5), (0, 21, 104), (0, 23.4, 100.5)], 1.2, "chrome", 12)
    s.pipe([(0, 6.4, 104), (0, 9, 107), (0.6, 24, 111)], 0.7, "chrome", 10)
    s.lathe((0.6, 24, 111), [(0, -1.0), (1.4, -0.6), (1.6, 0), (1.4, 0.6), (0, 1.0)], "chrome", 14)
    s.pipe([(0, 22, 70), (0, 22, 58), (0, 20, 52), (0, 14, 50), (0, 9, 52), (0, 8, 60), (0, 0.4, 61)], 1.9, "chrome", 14)
    return s, {"board": Look("#cfd6d6", 0.22, vary=0.02, dirt=0.25, smudge=0.35), "ceramic": Look("#dcdcd8", 0.14, vary=0.02, dirt=0.4, smudge=0.2), "bowl": Look("#b9bcba", 0.16, vary=0.05, dirt=0.4), "chrome": CHROME}, (512, 512)


def dispensers(tex):
    """What hangs over a basin: soap, something that bites, towels. 72 wide, their middle at the origin."""
    s = Shape(977)
    s.box((-34, 0, -12), (-23, 9, 12), "paint", 1.0, 3)
    s.box((-32, 8.8, -7), (-25, 9.3, 4), "window", 0.1)
    s.box((-31, 6, -16), (-26, 15, -13.6), "paint", 0.6, 2, turn=("x", -14, (-28, 6, -14)))
    s.box((-15, 0, -14), (-5, 1.0, 14), "steel", 0.2)
    s.lathe((-10, 5.4, -12), [(0, 0), (4.0, 0), (4.0, 15), (2.4, 17.6), (1.6, 18), (1.6, 20)], "blue", 22)
    s.box((-13, 1, 8.6), (-7, 9, 10.4), "steel", 0.2)
    s.pipe([(-10, 5.4, 10), (-10, 14, 11), (-10, 25, 8.4)], 0.8, "steel", 10)
    s.box((5, 0, -18), (34, 12, 18), "steel", 0.8, 2)
    s.box((9, 11.8, 6), (13, 12.3, 9), "window", 0.1)
    s.box((8.6, 3, -19.4), (30.4, 9, -17.8), "black", 0.1)
    s.grid([[(10 + k * 2.4, 6 + 0.5 * math.sin(k), z) for k in range(9)] for z in (-17.6, -21, -25)], "paper", grain="z")
    s.grid([[(10 + (8 - k) * 2.4, 5.9 + 0.5 * math.sin(8 - k), z) for k in range(9)] for z in (-17.6, -21, -25)], "paper", grain="z")
    return s, {"paint": WHITE, "window": Look("#54666d", 0.25), "steel": STEEL, "blue": Look("#6f9ab2", 0.22), "black": BLACK, "paper": PAPER}, (512, 512)


def _glove_side(size, colour):
    i = Image.new("RGB", (480, 160), colour)
    d = ImageDraw.Draw(i)
    d.rectangle((0, 116, 480, 160), fill="#d8dad7")
    d.text((22, 26), "Examination gloves", font=font(30), fill="#e4e8e8")
    d.text((22, 66), "nitrile, powder free, 100 pcs", font=font(18, "Regular"), fill="#d3dadc")
    d.ellipse((398, 22, 464, 88), fill="#d8dad7")
    d.text((431, 55), size, font=font(40, "Bold"), fill=colour, anchor="mm")
    return i


def glove_boxes(tex):
    """Three boxes of gloves in a wire holder. Its middle is the origin."""
    s = Shape(978)
    looks = {"wire": ZINC, "dark": BLACK, "glove": Look("#4d7aa0", 0.5, vary=0.08)}
    for n, (size, colour) in enumerate((("L", "#2c5f86"), ("M", "#3e7a58"), ("S", "#6a4a86"))):
        z = -14 + n * 9.2
        s.box((-12, 1.2, z), (12, 13.2, z + 8.2), f"side{n}", 0.15, skip="-y", fit=(0, -12, 12, 2, z, z + 8.2))
        looks[f"side{n}"] = Look("#ffffff", 0.55, vary=0.02, dirt=0.2, picture=art(f"clinic_gloves{n}", _glove_side(size, colour)))
        s.lathe((4, 13.22, z + 4.4), [(0, 0), (3.0, 0)], "dark", 18, "y")
        s.lathe((4, 13.2, z + 4.4), [(2.2, 0), (2.0, 1.4), (0.8, 2.4), (0, 2.0)], "glove", 10, "y")
    for x in (-12.6, 12.6):
        s.pipe([(x, 0.3, -15), (x, 14, -15), (x, 14, 13.4), (x, 0.3, 13.4)], 0.3, "wire", 8)
    for z in (-15, 13.4):
        s.rod((-12.6, 14, z), (12.6, 14, z), 0.3, "wire", 8, 0)
        s.rod((-12.6, 0.4, z), (12.6, 0.4, z), 0.3, "wire", 8, 0)
    return s, looks, (512, 512)


def sharps_bin(tex):
    s = Shape(979)
    s.box((-9, -7, 0), (9, 7, 22), "yellow", 1.2, 3, taper=(1.12, 1.12))
    s.box((-10.6, -8.4, 21.6), (10.6, 8.4, 24.2), "red", 0.9, 3)
    s.lathe((0, 0, 24.2), [(5.2, 0), (5.2, 1.4), (4.2, 1.8), (4.2, 0.6), (0, 0.4)], "red", 26)
    s.box((-6.4, 7.0, 6), (6.4, 7.72, 15), "label", 0.05, turn=("x", -2, (0, 7, 6)))
    return s, {"yellow": Look("#d0a31f", 0.4, vary=0.04, dirt=0.25), "red": Look("#a3281d", 0.4, vary=0.04), "label": Look("#1f2022", 0.6)}, (256, 256)


def bin_pedal(tex):
    s = Shape(980)
    s.lathe((0, 0, 0), [(0, 0), (14.6, 0), (15, 0.8), (15, 4), (14.4, 4.2), (14.4, 45), (15, 45.4), (15, 47), (14.6, 47.4)], "steel", 36)
    s.lathe((0, 0, 47.4), [(15.0, 0), (15.0, 1.4), (12, 4.2), (6, 5.6), (0, 6.0)], "steel", 36)
    s.lathe((0, 0, 0), [(15.2, 0), (15.6, 0.4), (15.6, 3.4), (15.2, 3.8)], "black", 36)
    s.box((-5, 14, 1.2), (5, 21, 2.6), "black", 0.5, 2)
    return s, {"steel": Look("#a9adaf", 0.32, 0.95, vary=0.06, dirt=0.3, smudge=0.4, brushed="z"), "black": BLACK}, (512, 512)


def _packs(s, r, x0, x1, y0, y1, z, high):
    """Boxes and bottles side by side on a shelf."""
    x = x0
    while x < x1 - 3:
        wide, tall = r.uniform(3.2, 8.5), r.uniform(high * 0.35, high * 0.86)
        if x + wide > x1:
            break
        if r.random() < 0.24:
            q = min(wide, 5.4) / 2
            s.lathe((x + q, (y0 + y1) / 2 + r.uniform(0, 4), z), [(0, 0), (q, 0), (q, tall * 0.66), (q * 0.5, tall * 0.78), (q * 0.5, tall * 0.84)], r.choice(("brown", "brown", "clear")), 14)
            s.lathe((x + q, (y0 + y1) / 2 + 2, z), [(q * 0.62, tall * 0.8), (q * 0.62, tall), (0, tall)], "cap", 12)
            wide = q * 2
        else:
            shade = r.uniform(0.86, 1.05)
            band = r.choice(("band1", "band2", "band3", "band4"))
            back, front = y0 + r.uniform(0, 4), y1 - r.uniform(0, 6)
            s.box((x, back, z), (x + wide, front, z + tall), "carton", 0.08, tint=(shade, shade, shade))
            s.box((x + 0.02, front - 0.02, z + tall * 0.12), (x + wide - 0.02, front + 0.05, z + tall * r.uniform(0.3, 0.55)), band, 0)
            if r.random() < 0.4 and tall < high * 0.45:
                s.box((x + 0.2, back, z + tall), (x + wide - 0.3, front - 0.4, z + tall * 1.9), "carton", 0.08, tint=(shade * 0.96,) * 3)
        x += wide + r.uniform(0.2, 1.6)


CARTONS = {"carton": Look("#cfd1ce", 0.7, vary=0.03, dirt=0.15), "brown": Look("#4a2812", 0.15, vary=0.05), "clear": Look("#a8b8bd", 0.15), "cap": WHITE,
           "band1": Look("#2f6a86", 0.6), "band2": Look("#8c3a2c", 0.6), "band3": Look("#4a7d56", 0.6), "band4": Look("#c18b2f", 0.6)}


def cabinet(tex):
    """The cupboard for medicines: glass above, of which one door is open, and steel below."""
    s = Shape(981)
    r = random.Random(31)
    for lo, hi in (((-42, 0, 6), (42, 1.2, 184)), ((-42, 0, 6), (-40.6, 40, 184)), ((40.6, 0, 6), (42, 40, 184)), ((-42, 0, 182.6), (42, 40, 184)), ((-42, 0, 6), (42, 40, 8)), ((-42, 0, 78), (42, 40, 80))):
        s.box(lo, hi, "enamel", 0.2)
    for x in (-37, 37):
        for y in (4, 36):
            s.box((x - 1.6, y - 1.6, 0), (x + 1.6, y + 1.6, 6.2), "black", 0.2)
    for n, z in enumerate((80, 106, 132, 158)):
        if n:
            s.box((-40.6, 1.2, z - 1.0), (40.6, 35, z), "shelf", 0.1)
        _packs(s, r, -39.6, 39.6, 6, 32, z, 24)
    for x0, x1, k in ((-41.4, -0.3, 1), (0.3, 41.4, -1)):
        s.box((x0, 40, 9), (x1, 41.6, 77), "enamel", 0.3, 2)
        s.box((x1 - 5 if k > 0 else x0 + 3.6, 41.6, 40), (x1 - 3.6 if k > 0 else x0 + 5, 43.4, 52), "chrome", 0.4, 2)
        t = ("z", 74, (x0, 41, 0)) if k > 0 else None
        w0, w1 = x0 + 4.4, x1 - 4.4
        for lo, hi in (((x0, 40, 81), (w0, 41.6, 182)), ((w1, 40, 81), (x1, 41.6, 182)), ((w0, 40, 81), (w1, 41.6, 85)), ((w0, 40, 178), (w1, 41.6, 182))):
            s.box(lo, hi, "enamel", 0.2, turn=t)
        s.box((w0, 40.7, 85), (w1, 41.0, 178), "x", 0, node="Glass", turn=t)
        s.box((x1 - 3 if k > 0 else x0 + 1.6, 41.6, 124), (x1 - 1.6 if k > 0 else x0 + 3, 43.6, 134), "chrome", 0.4, 2, turn=t)
    return s, {"enamel": ENAMEL, "shelf": Look("#9aa3a6", 0.3, 0.4), "chrome": CHROME, "black": BLACK, **CARTONS}, (1024, 1024)


def medicine_spilled(tex):
    """What fell out of it: packs, strips of pills and one bottle, over a metre of floor."""
    s = Shape(982)
    r = random.Random(17)
    for n in range(17):
        a, far = r.uniform(0, 6.28), 46 * math.sqrt(r.random())
        x, y, turn = far * math.cos(a), far * math.sin(a) * 0.72, r.uniform(0, 180)
        w, d, h = r.uniform(5, 11), r.uniform(4, 7), r.uniform(1.8, 3.2)
        shade = r.uniform(0.86, 1.05)
        t = ("z", turn, (x, y, 0))
        s.box((x - w / 2, y - d / 2, 0), (x + w / 2, y + d / 2, h), "carton", 0.08, tint=(shade, shade, shade), turn=t)
        s.box((x - w / 2 + 0.05, y - d / 2 + 0.05, h - 0.01), (x - w / 2 + w * r.uniform(0.25, 0.5), y + d / 2 - 0.05, h + 0.04), r.choice(("band1", "band2", "band3", "band4")), 0, turn=t)
    for n in range(5):
        x, y, turn = r.uniform(-38, 38), r.uniform(-28, 28), r.uniform(0, 180)
        t = around(("z", turn, (x, y, 0)))
        s.box((x - 4.6, y - 2.4, 0.1), (x + 4.6, y + 2.4, 0.22), "foil", 0, turn=("z", turn, (x, y, 0)))
        for i in range(5):
            for j in range(2):
                s.lathe((x - 3.6 + i * 1.8, y - 1.1 + j * 2.2, 0.2), [(0.62, 0), (0.5, 0.34), (0, 0.42)], "pill", 8, turn=t)
    for n in range(26):
        x, y = r.gauss(12, 9), r.gauss(-8, 7)
        s.lathe((x, y, 0), [(0, 0), (0.42, 0.05), (0.46, 0.2), (0.3, 0.34), (0, 0.38)], "pill" if n % 3 else "red", 8)
    s.rod((22, -12, 2.4), (15, -7, 2.4), 2.4, "brown", 18, 0.3)
    s.lathe((27, 2, 0), [(0, 0), (1.9, 0), (1.9, 1.6), (0, 1.6)], "cap", 14)
    return s, {**CARTONS, "foil": Look("#b9bcbd", 0.3, 0.9), "pill": Look("#dedbd0", 0.4), "red": Look("#a33a2a", 0.4)}, (512, 512)


def scale(tex):
    """A scale with a rod for the height of a person."""
    s = Shape(983)
    s.box((-16, 0, 2), (16, 42, 7), "enamel", 0.8, 3)
    s.box((-14, 4, 7), (14, 40, 7.6), "rubber", 0.2)
    for x in (-13, 13):
        for y in (4, 38):
            s.lathe((x, y, 0), [(0, 0), (1.8, 0), (1.8, 2.2), (0, 2.2)], "black", 12)
    s.box((-4, 1, 6), (4, 5, 128), "enamel", 0.6, 2)
    s.box((-20, 1.5, 128), (20, 6.5, 131), "steel", 0.3)
    s.box((-20, 1.5, 134), (20, 6.5, 135.6), "steel", 0.3)
    for x, w in ((-7, 3.4), (9, 2.2)):
        s.box((x - w / 2, 0.4, 127.4 if w > 3 else 133.6), (x + w / 2, 7.6, 132 if w > 3 else 137), "black", 0.3, 2)
    for k in range(20):
        s.box((-19 + k * 2, 6.45, 128.4), (-18.8 + k * 2, 6.55, 130.6 if k % 5 == 0 else 129.6), "black", 0)
    s.box((-1.4, 2, 131), (1.4, 4, 198), "steel", 0.2)
    for k in range(30):
        s.box((-1.3, 3.95, 140 + k * 1.9), (0.4 if k % 5 else 1.2, 4.06, 140.25 + k * 1.9), "black", 0)
    s.box((-2.2, 1.4, 176), (2.2, 5, 180), "black", 0.4, 2)
    s.box((-1.2, 4, 177), (1.2, 26, 178), "steel", 0.3)
    return s, {"enamel": ENAMEL, "steel": STEEL, "rubber": RUBBER, "black": BLACK}, (512, 1024)


def drip_stand(tex):
    """A stand with a bag, and its line down to the floor."""
    s = Shape(984)
    star(s, 5, 27, 8, 30, "chrome", 3)
    s.rod((0, 0, 8), (0, 0, 118), 1.35, "chrome", 14)
    s.rod((0, 0, 112), (0, 0, 206), 0.95, "chrome", 14)
    s.lathe((0, 0, 110), [(2.2, 0), (2.4, 0.5), (2.4, 5), (2.2, 5.5)], "black", 16)
    for k in (-1, 1):
        s.pipe([(0, 0, 204), (k * 6, 0, 206), (k * 11, 0, 205), (k * 13, 0, 201.6), (k * 14.4, 0, 202), (k * 14.8, 0, 204.4)], 0.42, "chrome", 8)
    rows = []
    for i in range(11):  # the bag, half empty
        t = i / 10
        half, deep = 6.2 * (1 - 0.35 * max(0, t - 0.8) / 0.2), 0.5 + 2.1 * math.sin(math.pi * min(1, 0.12 + t * 0.8)) ** 1.4
        rows.append([(13 + half * math.cos(a), deep * math.sin(a), 199 - 27 * t) for a in [k * 2 * math.pi / 16 for k in range(17)]])
    s.grid(rows, "bag", grain="z")
    s.box((8.2, 0.9, 180), (17.8, 2.9, 192), "label", 0.2, 1, turn=("x", 2, (13, 2, 186)))
    s.box((11.6, -0.3, 199), (14.4, 0.3, 202.6), "bag", 0.1)
    s.rod((13, 0, 164.5), (13, 0, 171), 0.9, "clear", 12)
    s.pipe([(13, 0, 164.6), (13.4, 1, 140), (15, 3, 104), (12, 8, 60), (17, 14, 22), (22, 20, 3), (30, 24, 0.4), (38, 20, 0.3), (36, 12, 0.3), (28, 12, 0.3)], 0.24, "clear", 7)
    return s, {"chrome": CHROME, "black": BLACK, "bag": Look("#aebbbb", 0.18, vary=0.05), "label": Look("#dcdcd4", 0.6), "clear": Look("#c3ced0", 0.2), **CASTOR}, (512, 1024)


def oxygen(tex):
    """A bottle of oxygen on its trolley, with the mask over the handle."""
    s = Shape(985)
    s.lathe((0, 0, 3), [(0, 0), (9.6, 0), (10.2, 1.5), (10.2, 62), (9.2, 69), (6.4, 74), (3.4, 76.4), (3.4, 79)], "bottle", 32)
    s.lathe((0, 0, 3), [(10.24, 56), (10.24, 62), (9.24, 69), (6.44, 74), (3.44, 76.4)], "shoulder", 32)
    s.rod((0, 0, 82), (0, 0, 88), 2.2, "brass", 14)
    s.rod((0, 0, 85), (0, 9, 85), 1.7, "brass", 12)
    s.lathe((0, 9, 85), [(0, 0), (3.6, 0), (3.6, 2.2), (3.2, 2.4), (0, 2.4)], "dial", 22, "y")
    s.lathe((0, 0, 88), [(0, 0), (3.2, 0.2), (3.2, 1.6), (0, 1.8)], "black", 10)
    for x in (-10, 10):
        s.pipe([(x, -10, 6), (x, -11.5, 60), (x, -12.5, 100), (x * 0.94, -15, 106), (x * 0.8, -18, 107)], 1.1, "frame", 12)
        s.lathe((x * 1.36 - 1.4, -12, 7.5), [(0, 0), (7.5, 0), (7.5, 2.8), (0, 2.8)], "tyre", 24, "x")
    s.rod((-8, -18, 107), (8, -18, 107), 1.1, "frame", 12)
    s.rod((-15, -12, 7.5), (15, -12, 7.5), 0.9, "frame", 12)
    s.box((-11, -11, 1.4), (11, 11, 3), "frame", 0.3)
    for z in (26, 58):
        s.pipe([(-10, -11, z), (-11, 0, z), (-7.6, 8, z), (0, 10.8, z), (7.6, 8, z), (11, 0, z), (10, -11, z)], 0.6, "frame", 8)
    s.pipe([(0, 6, 82), (6, 9, 74), (12, 4, 60), (15, -4, 66), (13, -13, 88), (8, -19, 104), (3, -20, 98)], 0.42, "clear", 8)
    s.lathe((1, -21, 90), [(0, 6), (2.0, 5.4), (4.6, 1.5), (5.2, -2.0), (4.8, -2.0)], "clear", 20)
    return s, {"bottle": Look("#c9ccca", 0.35, vary=0.04, dirt=0.35, wear=0.25, wear_colour="#7d8284"), "shoulder": Look("#1c1d1f", 0.4, wear=0.3, wear_colour="#8d9294"), "brass": Look("#a98a4a", 0.35, 0.9), "dial": Look("#d9d9d2", 0.3),
               "black": BLACK, "frame": Look("#38526b", 0.4, vary=0.05, dirt=0.3, wear=0.3, wear_colour="#8f9698"), "tyre": RUBBER, "clear": Look("#b9cfc9", 0.25)}, (1024, 1024)


def sanitizer(tex):
    """Beside every door of such a place: a stand with a bottle for the hands."""
    s = Shape(986)
    s.lathe((0, 0, 0), [(0, 0), (16, 0), (16, 0.8), (15.4, 1.4), (2.4, 1.8), (2.2, 3), (0, 3)], "steel", 36)
    s.rod((0, 0, 2), (0, 0, 112), 1.7, "steel", 16)
    s.box((-6.5, 1.4, 88), (6.5, 2.4, 116), "steel", 0.3)
    s.lathe((0, 7, 92), [(0, 0), (4.4, 0), (4.4, 15), (2.6, 18), (1.4, 18.4), (1.4, 20.5)], "blue", 22)
    s.box((-5.4, 2, 90.6), (5.4, 12.4, 92), "steel", 0.3)
    s.pipe([(0, 7, 112), (0, 7, 116), (0, 13, 116)], 0.7, "white", 10)
    s.lathe((0, 12.6, 89), [(6.4, 1.2), (6.0, 0), (0, 0)], "steel", 24)
    s.box((-10, 1.2, 118), (10, 1.8, 146), "sign", 0.1, fit=(0, -10, 10, 2, 118, 146))
    i = Image.new("RGB", (300, 420), "#2e6f86")
    d = ImageDraw.Draw(i)
    d.text((150, 300), "CLEAN HANDS", font=font(34, "Bold"), fill="#e3ecee", anchor="mm")
    d.text((150, 344), "please, every time", font=font(24, "Regular"), fill="#cfe0e5", anchor="mm")
    d.polygon([(150, 70), (196, 150), (206, 184), (190, 218), (150, 232), (110, 218), (94, 184), (104, 150)], fill="#e3ecee")
    return s, {"steel": STEEL, "blue": Look("#79a6bd", 0.2), "white": WHITE, "sign": Look("#ffffff", 0.45, picture=art("clinic_hands", i))}, (512, 1024)


def defib(tex):
    """The white box on the wall with something for hearts in it, 38 by 38."""
    s = Shape(987)
    s.box((-19, 0, -19), (19, 15, 19), "paint", 1.0, 3)
    i = Image.new("RGB", (400, 400), "#cfd3cf")
    d = ImageDraw.Draw(i)
    d.rounded_rectangle((26, 26, 374, 300), 18, fill="#23734a")
    d.polygon([(200, 246), (106, 150), (106, 104), (138, 78), (174, 84), (200, 112), (226, 84), (262, 78), (294, 104), (294, 150)], fill="#e2e8e3")
    d.polygon([(214, 100), (170, 170), (198, 170), (184, 222), (234, 148), (204, 148)], fill="#23734a")
    d.text((200, 348), "DEFIBRILLATOR", font=font(40, "Bold"), fill="#23734a", anchor="mm")
    s.box((-17, 15, -17), (17, 15.2, 17), "face", 0, skip="-y", fit=(0, -17, 17, 2, -17, 17))
    s.box((16.6, 15, -4), (18, 17, 4), "chrome", 0.3, 2)
    s.lathe((-14, 15.2, 14), [(0.7, 0), (0.6, 0.3), (0, 0.4)], "x", 10, "y", node="Glow")
    return s, {"paint": WHITE, "face": Look("#ffffff", 0.35, vary=0.01, dirt=0.15, picture=art("clinic_defib", i)), "chrome": CHROME}, (512, 512)


def monitor(tex):
    """A monitor for heart and breath on a stand. It runs on its battery, and nobody is connected."""
    s = Shape(988)
    star(s, 5, 26, 8, 20, "enamel", 3)
    s.rod((0, 0, 8), (0, 0, 112), 1.7, "enamel", 16)
    s.box((-10, -9, 84), (10, 9, 86), "enamel", 0.3)
    s.box((-9, -8, 86), (9, 8, 91), "carton", 0.6, 2)
    t = ("x", -9, (0, 0, 116))
    s.box((-17, -7, 112), (17, 7, 139), "case", 1.8, 4, turn=t)
    s.box((-14.6, 6.8, 116.4), (14.6, 7.3, 137), "frame", 0.2, turn=t)
    w, h = 580, 410
    i = Image.new("RGB", (w, h), (4, 7, 9))
    d = ImageDraw.Draw(i)
    r = random.Random(2)
    for n, (colour, y) in enumerate((((58, 196, 92), 74), ((66, 164, 196), 178), ((206, 178, 62), 282))):
        line = [(x, y + r.uniform(-1.4, 1.4)) for x in range(16, 400, 6)]
        d.line(line, fill=colour, width=3)
        d.text((560, y - 4), "--", font=font(74, "Bold"), fill=colour, anchor="rm")
        d.text((420, y - 34), ("HR", "SpO2", "RESP")[n], font=font(18, "Regular"), fill=colour, anchor="lm")
    d.rectangle((0, 352, w, h), fill=(120, 30, 22))
    d.text((18, 381), "CHECK ELECTRODES", font=font(30, "Bold"), fill=(236, 214, 208), anchor="lm")
    d.text((562, 381), "BATTERY 12 %", font=font(22, "Regular"), fill=(236, 214, 208), anchor="rm")
    o = s.box((-14, 7.3, 117), (14, 7.36, 136.6), "x", 0, node="Glow", skip="-y", turn=t)
    c, q = math.cos(math.radians(-9)), math.sin(math.radians(-9))
    spread(o, lambda px, py, pz: (px / 28 + 0.5, ((pz - 116) * c - py * q + 116 - 117) / 19.6))
    s.pictures = {"Glow": {"emissive": i}}
    for k in range(5):
        s.box((-13 + k * 3.4, 6.9, 113.4), (-10.8 + k * 3.4, 7.5, 115.2), "key", 0.2, turn=t)
    s.pipe([(-17, 0, 122), (-21, 3, 112), (-20, 6, 92), (-14, 8, 78), (-19, 10, 60), (-24, 8, 44)], 0.36, "cable", 8)
    s.box((-26, 6.4, 38), (-22, 9.6, 44.4), "case", 0.8, 2)
    return s, {"enamel": ENAMEL, "case": Look("#c7c9c4", 0.45, vary=0.03, dirt=0.3), "frame": Look("#16181a", 0.3), "carton": Look("#4a5f6c", 0.6), "key": Look("#7c8486", 0.5), "cable": Look("#8b9295", 0.45), **CASTOR}, (512, 1024)


def screen(tex):
    """Three wings of cloth in steel frames that hide whoever undresses behind them."""
    s = Soft(989, False)
    legs = [(-78, 16), (-26, -14), (26, 14), (78, -16)]
    for n, ((x0, y0), (x1, y1)) in enumerate(zip(legs, legs[1:])):
        long = math.hypot(x1 - x0, y1 - y0)
        ux, uy = (x1 - x0) / long, (y1 - y0) / long
        for z in (28, 172):
            s.rod((x0, y0, z), (x1, y1, z), 1.0, "metal", 12)
        nx, ny = 25, 9
        u, v = np.meshgrid(np.linspace(3, long - 3, nx), np.linspace(0, 140, ny))
        wave = 1.5 * np.sin(u / 2.3 + n) * (0.55 + 0.45 * np.cos(v / 140 * np.pi * 2) ** 2)
        P = np.stack([x0 + ux * u - uy * wave, y0 + uy * u + ux * wave, 170 - v], -1)
        s.cloth(P, np.stack([u, v], -1), "cloth", 0.3, 700, detail=1)
    for n, (x, y) in enumerate(legs):
        s.rod((x, y, 7), (x, y, 174), 1.25, "metal", 14)
        for k in (-1, 1):
            s.pipe([(x, y, 9), (x + k * 2, y + k * 12, 8.4), (x + k * 2.6, y + k * 17, 5.6)], 0.9, "metal", 10)
            s.lathe((x + k * 2.6 - 0.8, y + k * 17.6, 2.7), [(0, 0), (2.7, 0), (2.7, 1.6), (0, 1.6)], "tyre", 14, "x")
    return s, {"metal": ENAMEL, "cloth": Look("#8fb0a8", 0.92, vary=0.05, weave=0.3, dirt=0.25), "tyre": RUBBER}, (1024, 1024)


RAIL = 214.0


def _rail(s, x0, x1):
    s.box((x0, -1.3, RAIL), (x1, 1.3, RAIL + 2.6), "metal", 0.3, 2)
    n = max(2, round((x1 - x0) / 120) + 1)
    for k in range(n):
        x = x0 + 8 + (x1 - x0 - 16) * k / (n - 1)
        s.rod((x, 0, RAIL + 2.4), (x, 0, 334.5), 0.6, "metal", 10)
        s.lathe((x, 0, 333.4), [(3, 1.2), (3, 0.6), (0.8, 0)], "metal", 16)


def _drape(s, x, y, top, low, tris, seed):
    """A curtain of a clinic: net for the first 45 cm, cloth below. `x`, `y` and `top` go along its width, `low` is where it ends."""
    rng = np.random.default_rng(seed)
    n = len(x)
    long = np.concatenate([[0], np.cumsum(np.hypot(np.diff(x), np.diff(y)))])
    for a, b, material, share in ((0.0, 0.24, "net", 0.28), (0.24, 1.0, "cloth", 1.0)):
        rows = 5 if material == "net" else 13
        t = np.linspace(a, b, rows)[:, None]
        z = top[None] * (1 - t) + low[None] * t
        sway = 0.7 * np.sin(np.linspace(0, 9, n))[None] * t + 0.5 * rng.standard_normal((rows, 1)) * t
        P = np.stack([np.broadcast_to(x[None], z.shape) + sway, y[None] * (0.72 + 0.4 * t), z], -1)
        s.cloth(P, np.stack([np.broadcast_to(long[None], z.shape), top[None] - z], -1), material, 0.3, round(tris * share), detail=1)
    for k in range(0, n, max(1, n // 14)):  # the gliders
        s.box((x[k] - 0.35, -0.5, top[k] - 0.4), (x[k] + 0.35, 0.5, RAIL + 0.4), "metal", 0.1)


CURTAIN = {"metal": Look("#c3c6c6", 0.35, 0.6, vary=0.04, dirt=0.2), "net": Look("#c4cfca", 0.95, vary=0.03, weave=0.8), "cloth": Look("#7fa59c", 0.92, vary=0.05, weave=0.3, dirt=0.2)}


def curtain(tex):
    """160 cm of a curtain between two couches, drawn. Its rail hangs from the ceiling."""
    s = Soft(990, False)
    _rail(s, -80, 80)
    k = np.linspace(0, 1, 97)
    x = -78 + 156 * k
    y = 4.6 * np.sin(2 * np.pi * 9.5 * k + 0.7 * np.sin(k * 11))
    _drape(s, x, y, np.full(97, 212.6), 30 + 1.2 * np.sin(k * 23), 3800, 1)
    return s, CURTAIN, (1024, 1024)


def curtain_open(tex):
    """The same pushed together at its left end."""
    s = Soft(991, False)
    _rail(s, -80, 80)
    k = np.linspace(0, 1, 97)
    x = -78 + 40 * k + 1.6 * np.sin(k * 40)
    y = 7.4 * np.sin(2 * np.pi * 8.5 * k + 0.5 * np.sin(k * 9))
    _drape(s, x, y, np.full(97, 212.6), 30 + 1.4 * np.sin(k * 19), 3600, 2)
    return s, CURTAIN, (1024, 1024)


def curtain_torn(tex):
    """Somebody held on to it: half of its gliders are gone, and it hangs down to the floor."""
    s = Soft(992, False)
    _rail(s, -80, 80)
    n = 97
    k = np.linspace(0, 1, n)
    slip = np.clip((k - 0.42) / 0.58, 0, 1)
    x = -74 + 74 * np.minimum(k / 0.42, 1) + 34 * slip
    y = 5.2 * np.sin(2 * np.pi * 9 * k + 0.6 * np.sin(k * 9)) * (1 - 0.35 * slip) + 7 * slip**2
    top = 212.6 - 172 * slip**1.35 - 9 * np.sin(np.pi * np.minimum(k / 0.42, 1)) * 0.25
    low = np.maximum(30 - 27 * np.minimum(slip * 2.2, 1), 2.2)
    rows = 15
    t = np.linspace(0, 1, rows)[:, None]
    z = top[None] * (1 - t) + low[None] * t
    drag = np.where(slip > 0, 1, 0)[None] * t**3 * 22 * slip[None]
    P = np.stack([np.broadcast_to(x[None], z.shape) + drag, y[None] * (0.72 + 0.4 * t) + drag * 0.5, z + 0.5], -1)
    long = np.concatenate([[0], np.cumsum(np.hypot(np.diff(x), np.diff(y)))])
    s.cloth(P, np.stack([np.broadcast_to(long[None], z.shape), (212.6 - 30) * np.broadcast_to(t, z.shape)], -1), "cloth", 0.3, 3600, detail=1)
    for i in range(0, round(n * 0.42), 7):
        s.box((x[i] - 0.35, -0.5, top[i] - 0.4), (x[i] + 0.35, 0.5, RAIL + 0.4), "metal", 0.1)
    for gone in (12, 33, 52, 71):
        s.box((gone - 0.35, -0.5, RAIL - 1.6), (gone + 0.35, 0.5, RAIL + 0.2), "metal", 0.1)
    return s, CURTAIN, (1024, 1024)


# ---------------------------------------------------------------- what makes it a clinic


def spine(tex):
    """The model that every doctor points at: a spine with its pelvis on a stand, 88 high. In the dark it is something else."""
    s = Shape(993)
    s.lathe((0, 0, 0), [(0, 0), (12, 0), (12, 1.2), (11, 2), (1.2, 2.4), (0.8, 3), (0, 3)], "stand", 36)
    way = lambda t: (0.0, 3.4 * math.sin(t * 5.6 - 0.9) * (1 - 0.35 * t), 27 + 58 * t)
    s.pipe([(0, -1.5, 2), (0, -2, 14), (0, -2.6, 24), *[(x, y - 0.4, z) for x, y, z in [way(k / 14) for k in range(15)]]], 0.45, "stand", 10)
    for n in range(24):
        t = n / 23
        x, y, z = way(t)
        b = 2.9 - 1.5 * t
        tilt = around(("x", math.degrees(math.atan(3.4 * 5.6 * math.cos(t * 5.6 - 0.9) * (1 - 0.35 * t) / 58)) * -1, (x, y, z)))
        s.lathe((x, y + 0.6, z), [(0, -0.95), (b, -0.95), (b * 0.86, -0.3), (b * 0.86, 0.3), (b, 0.95), (0, 0.95)], "bone", 14, turn=tilt)
        s.lathe((x, y + 0.6, z + 1.2), [(b * 0.9, -0.22), (b * 0.98, 0), (b * 0.9, 0.22)], "disc", 14, turn=tilt)
        s.box((x - 0.38, y - b - 3.0 + t, z - 1.7), (x + 0.38, y - b + 0.6, z + 0.1), "bone", 0.25, 2)
        for k in (-1, 1):
            s.rod((x, y - b * 0.55, z), (x + k * (b + 2.3 - 0.9 * t), y - b * 0.8 - 0.5, z + 0.3), 0.46, "bone", 8)
    # sacrum and the two wings of the pelvis
    s.lathe((0, -0.8, 14.2), [(0, 0), (0.9, 0.4), (2.0, 4), (3.6, 9), (4.4, 12), (0, 12.6)], "bone", 14)
    for k in (-1, 1):
        rows = []
        for i in range(9):
            u = i / 8
            row = []
            for j in range(9):
                v = j / 8
                a = -1.9 + 2.5 * v
                r = 3.4 + 7.2 * u ** 0.7
                row.append((k * (4.2 + 2.0 * u + 3.6 * math.cos(a) * u + 1.2), -3.0 + r * 0.9 * math.sin(a) * 0.8 + 2.4, 17.5 + 7.6 * u * (0.6 + 0.6 * math.cos(a - 0.5)) + 3.2 * math.cos(a)))
            rows.append(row)
        s.grid(rows, "bone")
        s.grid([[(x + k * 0.5, y, z) for x, y, z in row[::-1]] for row in rows], "bone")
        s.lathe((k * 7.4, 3.4, 12.4), [(2.6, -0.8), (3.2, 0), (2.6, 0.8), (1.7, 0.8), (1.5, 0), (1.7, -0.8), (2.6, -0.8)], "bone", 16, "x")
        s.pipe([(k * 7.0, 5.4, 13.6), (k * 3.4, 6.8, 12.6), (k * 0.6, 7.0, 12.0)], 1.0, "bone", 10)
        s.pipe([(k * 7.0, 1.0, 10.6), (k * 5.0, 2.0, 7.4), (k * 1.2, 6.4, 10.4)], 1.05, "bone", 10)
    return s, {"bone": Look("#cdbf9e", 0.5, vary=0.12, grit=0.2, dirt=0.55), "disc": Look("#8fa6a8", 0.5, vary=0.05), "stand": CHROME}, (1024, 1024)


def _poster(name, picture, title, words):
    i = Image.new("RGB", (720, 1010), "#d9d6cb")
    d = ImageDraw.Draw(i)
    p = ImageOps.fit(_radiograph(picture), (640, 760), Image.LANCZOS)
    p = ImageOps.colorize(p, "#132b38", "#e8e4d6", mid="#5a8496")
    i.paste(p, (40, 130))
    d.text((40, 40), title, font=font(62, "Bold"), fill="#1d3b49")
    for n, (x, y, word) in enumerate(words):
        d.line((x, y, 640, y), fill="#d9b14a", width=2)
        d.ellipse((x - 5, y - 5, x + 5, y + 5), fill="#d9b14a")
        d.text((676, y - 14), word, font=font(17, "Regular"), fill="#f0ead8", anchor="rs")
    d.text((40, 930), "How it works  ·  what it needs  ·  when to come and see us", font=font(20, "Regular"), fill="#4a5f69")
    return art(name, i)


def _hung_sheet(seed, picture):
    """A poster between two strips of wood, 60 by 84, its middle at the origin."""
    s = Shape(seed)
    s.box((-30, 0.3, -42), (30, 0.5, 42), "sheet", 0, skip="-y", fit=(0, -30, 30, 2, -42, 42))
    for z in (-42, 42):
        s.box((-30.6, 0, z - 1.1), (30.6, 1.4, z + 1.1), "wood", 0.3)
    s.pipe([(-24, 0.4, 43), (0, 0.4, 53), (24, 0.4, 43)], 0.12, "wood", 6)
    return s, {"sheet": Look("#ffffff", 0.7, vary=0.02, dirt=0.15, picture=picture), "wood": OAK}, (1024, 1024)


def poster_hand(tex):
    return _hung_sheet(994, _poster("clinic_poster_hand", tex["hand"], "THE HAND", ((330, 330, "Phalanges"), (350, 560, "Metacarpals"), (330, 790, "Carpal bones"))))


def poster_chest(tex):
    return _hung_sheet(995, _poster("clinic_poster_chest", tex["chest"], "THE LUNGS", ((250, 300, "Clavicle"), (230, 470, "Right lung"), (400, 690, "Heart"))))


def leaflet_rack(tex):
    """Three rows of leaflets that nobody takes, 78 by 74."""
    s = Shape(996)
    topics = (("Sleep", "#3b5876"), ("Your back", "#7a4a36"), ("Flu season", "#4d7a5c"), ("Blood\npressure", "#8a3a34"), ("Allergies", "#b58a34"), ("New parents", "#7d6590"), ("Hearing", "#3f7480"), ("Stop smoking", "#54585c"), ("Good food", "#6c8a3c"), ("Headache", "#5a4a78"), ("Vaccines", "#2f6a86"), ("Eyes", "#8c5a2c"))
    looks = {"wire": ZINC, "paper": PAPER}
    r = random.Random(9)
    for n, (topic, colour) in enumerate(topics):
        i = Image.new("RGB", (200, 420), colour)
        d = ImageDraw.Draw(i)
        d.rectangle((0, 250, 200, 420), fill="#d7d6cf")
        for k in range(5):
            d.line((18, 280 + k * 22, 182 - r.randint(0, 60), 280 + k * 22), fill="#8b8f90", width=4)
        d.ellipse((60, 130, 140, 210), fill="#d7d6cf")
        d.multiline_text((16, 24), topic, font=font(32, "Bold"), fill="#e9e8e2")
        x, z = -27 + (n % 4) * 18, -30 + (n // 4) * 24
        lean = ("x", 7 + r.uniform(-2, 3), (x, 2 + (2 - n // 4) * 1.6, z))
        y = 2.0 + (2 - n // 4) * 1.6
        thick = r.uniform(0.3, 1.6)
        s.box((x - 5, y, z), (x + 5, y + thick, z + 21), "paper", 0.02, turn=lean)
        s.box((x - 5, y + thick, z), (x + 5, y + thick + 0.05, z + 21), f"topic{n}", 0, skip="-y", fit=(0, x - 5, x + 5, 2, z, z + 21), turn=lean)
        looks[f"topic{n}"] = Look("#ffffff", 0.4, vary=0.02, picture=art(f"clinic_leaflet{n}", i))
        s.pipe([(x - 6, y - 1, z + 6), (x - 6, y + 4, z + 6), (x + 6, y + 4, z + 6), (x + 6, y - 1, z + 6)], 0.2, "wire", 7)
    for z in (-31, -7, 17):
        s.box((-38, 0.4, z - 0.4), (38, 7 - (z + 31) / 24 * 1.6, z), "wire", 0.05)
    for x in (-38, 38):
        s.rod((x, 0.6, -34), (x, 0.6, 40), 0.45, "wire", 8)
    s.rod((-38, 0.6, 40), (38, 0.6, 40), 0.45, "wire", 8)
    return s, looks, (1024, 1024)


def number_display(tex):
    """Whose turn it is, in red figures: 54 by 26."""
    s = Shape(997)
    s.box((-27, 0, -13), (27, 7, 13), "case", 0.8, 2)
    i = Image.new("RGB", (520, 230), (9, 4, 4))
    d = ImageDraw.Draw(i)
    seg = {"2": "abged", "4": "fgbc"}

    def digit(x, y, w, h, t, which):
        bars = {"a": ((x, y), (x + w, y)), "b": ((x + w, y), (x + w, y + h / 2)), "c": ((x + w, y + h / 2), (x + w, y + h)), "d": ((x, y + h), (x + w, y + h)), "e": ((x, y + h / 2), (x, y + h)), "f": ((x, y), (x, y + h / 2)), "g": ((x, y + h / 2), (x + w, y + h / 2))}
        for name, ((x0, y0), (x1, y1)) in bars.items():
            on = name in which
            steps = 9
            for k in range(1, steps):  # each bar is a row of small lamps
                px, py = x0 + (x1 - x0) * k / steps, y0 + (y1 - y0) * k / steps
                d.ellipse((px - t, py - t, px + t, py + t), fill=(255, 58, 34) if on else (44, 14, 12))

    digit(272, 38, 74, 154, 7.5, seg["2"])
    digit(396, 38, 74, 154, 7.5, seg["4"])
    d.text((36, 86), "NOW", font=font(40, "Bold"), fill=(196, 176, 168), anchor="lm")
    d.text((36, 136), "SEEING", font=font(40, "Bold"), fill=(196, 176, 168), anchor="lm")
    s.box((-26, 7, -11.5), (26, 7.1, 11.5), "x", 0, node="Glow", skip="-y", fit=(0, -26, 26, 2, -11.5, 11.5))
    s.pictures = {"Glow": {"emissive": i}}
    return s, {"case": BLACK}, (256, 256)


def sign(tex):
    """The lit sign over the door: 170 by 34."""
    s = Shape(998)
    s.box((-85, 0, -17), (85, 11, 17), "case", 0.8, 2)
    i = Image.new("RGB", (1360, 272), (196, 216, 222))
    d = ImageDraw.Draw(i)
    d.rectangle((0, 0, 272, 272), fill=(28, 118, 84))
    d.rectangle((110, 48, 162, 224), fill=(226, 238, 232))
    d.rectangle((48, 110, 224, 162), fill=(226, 238, 232))
    d.text((322, 100), "EVENING CLINIC", font=font(104, "Bold"), fill=(24, 62, 78), anchor="lm")
    d.text((326, 196), "doctors on this floor until midnight", font=font(48, "Regular"), fill=(40, 88, 104), anchor="lm")
    s.box((-83.6, 11, -15.6), (83.6, 11.1, 15.6), "x", 0, node="Glow", skip="-y", fit=(0, -83.6, 83.6, 2, -15.6, 15.6))
    s.pictures = {"Glow": {"emissive": i}}
    return s, {"case": Look("#6e7476", 0.4, 0.6)}, (512, 256)


def doctor_things(tex):
    """A stethoscope, a cuff with its ball, a pad and a pen, for a desk."""
    s = Shape(999)
    s.box((-16, -12, 0), (-4, 5, 1.1), "paper", 0.05, turn=("z", 12, (-10, -4, 0)))
    s.box((-15.2, 3.0, 1.1), (-4.8, 4.8, 1.3), "blue", 0.05, turn=("z", 12, (-10, -4, 0)))
    s.rod((-14, -6, 1.6), (-2, -2, 1.6), 0.45, "black", 10)
    tube = [(8, 10, 0.6), (2, 12, 0.6), (-3, 9, 0.6), (0, 4, 0.6), (8, 3, 0.6), (16, 0, 0.6), (17, -7, 0.6), (11, -11, 0.6), (4, -9, 0.6)]
    s.pipe(tube, 0.55, "tube", 10)
    s.lathe((3, -9.5, 0), [(0, 0), (2.3, 0), (2.3, 0.8), (1.4, 1.5), (0, 1.6)], "chrome", 22)
    for k in (-1, 1):
        s.pipe([(8, 10, 0.6), (12, 11 + k * 1.5, 1.0), (18, 12 + k * 4.2, 1.6), (23, 11 + k * 4.4, 1.2), (24.4, 11 + k * 2.6, 1.0)], 0.3, "chrome", 8)
        s.lathe((24.4, 11 + k * 2.2, 1.0), [(0, -0.7), (0.6, -0.5), (0.6, 0.5), (0, 0.7)], "black", 10)
    s.box((-22, 8, 0), (-6, 19, 1.8), "cuff", 0.7, 3, turn=("z", -14, (-14, 13, 0)))
    s.lathe((-1, 18, 2.2), [(0, -3.4), (1.6, -2.8), (2.2, 0), (1.5, 2.8), (0, 3.2)], "black", 16, "x")
    s.pipe([(-7, 15, 1.4), (-5, 17, 1.8), (-4, 18, 2.0)], 0.35, "black", 8)
    return s, {"paper": PAPER, "blue": Look("#2f6a86", 0.6), "black": BLACK, "tube": Look("#2a3f52", 0.4), "chrome": CHROME, "cuff": Look("#34434f", 0.9, weave=0.4)}, (512, 512)


def coat_white(tex):
    """What the doctor took off, or did not come back for. The hook is the origin, the wall is at y = -2.6."""
    s = Kit(1002)
    _hook(s)
    _hung(s, "coat", COAT, cut_coat(tex, "#c9ccca", "poplin").look(0.85), 1700, "cotton", 12, puff=2.0)
    return s.done(1024)


def crutches(tex):
    """Two crutches that somebody left at a wall, leaning."""
    s = Shape(1000)
    for k, x in ((-1, -7), (1, 9)):
        t = around(("x", 9, (0, 24, 0))) @ around(("y", k * 3, (x, 24, 0)))
        y = 24
        s.rod((x, y, 3), (x, y, 62), 1.05, "alu", 14, turn=t)
        s.rod((x, y, 58), (x, y, 92), 1.25, "grey", 14, turn=t)
        s.lathe((x, y, 0), [(0, 0), (2.4, 0), (2.4, 1.2), (1.5, 2.0), (1.4, 5.4), (0, 5.4)], "tyre", 16, turn=t)
        s.pipe([(x, y, 90), (x, y + 1, 95), (x, y - 1.4, 106), (x, y - 4.6, 118)], 1.2, "grey", 12, turn=t)
        s.rod((x, y - 1, 92), (x, y + 11, 93.4), 1.5, "tyre", 14, turn=t)
        cuff = [[(x + 4.6 * math.cos(a), y - 5 + 4.2 * math.sin(a) + (z - 113) * -0.28, z) for a in [math.radians(-215 + 250 * i / 12) for i in range(13)]] for z in (113, 116, 119, 121)]
        s.grid(cuff, "grey", turn=t)
        s.grid([[(px + 0.2 * (px - x) / 4.6, py, pz) for px, py, pz in row[::-1]] for row in cuff], "grey", turn=t)
    return s, {"alu": ALU, "grey": Look("#7c858a", 0.5, vary=0.05, dirt=0.3), "tyre": RUBBER}, (512, 512)


# ---------------------------------------------------------------- the only thing here that is alive


def _water(photo):
    """What one sees through the front of the tank: the photograph without the dark room around it, a little lighter in its shadows, because it shines by itself."""
    i = Image.open(photo).convert("RGB").crop((24, 30, 994, 528)).resize((1024, 520), Image.LANCZOS)
    curve = [min(255, round(255 * (v / 255) ** 0.72 * 1.02 + 5)) for v in range(256)]
    r, g, b = i.point(curve * 3).split()
    return Image.merge("RGB", (r.point(lambda v: round(v * 0.86)), g, b.point(lambda v: min(255, round(v * 1.12 + 6)))))


def aquarium(tex):
    """A tank on a cabinet, 122 wide and 146 high, still lit: its pump and its lamp hang on a battery."""
    s = Shape(1001)
    s.box((-61, 0, 4), (61, 43, 74), "wood", 0.5, 2)
    s.box((-58, 2, 0), (58, 39, 4.4), "black", 0.2)
    for x0, x1 in ((-59.6, -0.4), (0.4, 59.6)):
        s.box((x0, 42.8, 6), (x1, 44.6, 72.4), "wood", 0.4, 2)
        k = -1 if x0 < -1 else 1
        s.box((k * 4 - 0.7, 44.6, 50), (k * 4 + 0.7, 46.4, 62), "chrome", 0.4, 2)
    s.box((-61.6, -0.2, 74), (61.6, 44.8, 76), "wood", 0.5, 2)
    s.box((-60, 1, 76), (60, 43, 77), "black", 0.1)
    s.box((-60.6, 0.6, 137), (60.6, 43.8, 146), "black", 0.8, 3)
    for x in (-59.7, 59.7):  # the edges of the glass
        s.box((x - 0.4, 42.2, 77), (x + 0.4, 43.0, 137), "edge", 0.05)
    s.box((-59.2, 42.6, 77), (59.2, 42.8, 137), "x", 0, node="Glow", skip="-y-x+x-z+z", fit=(0, -59.2, 59.2, 2, 77, 137))
    for k in (-1, 1):  # through its ends one sees the same plants from the side
        o = s.box((min(k * 59.6, k * 59.8), 1.4, 77), (max(k * 59.6, k * 59.8), 42.0, 137), "x", 0, node="Glow", skip=("-x" if k > 0 else "+x") + "-y+y-z+z")
        spread(o, lambda px, py, pz, k=k: (0.32 + k * 0.14 + py / 118, (pz - 77) / 60))
    s.pictures = {"Glow": {"emissive": _water(tex["tank"])}}
    s.pipe([(48, 0.6, 143), (52, 0.4, 100), (56, 0.4, 60), (58, 0.4, 28)], 0.4, "black", 8)
    return s, {"wood": Look("#3a2a20", 0.42, vary=0.12, grit=0.1, dirt=0.25, smudge=0.2), "black": Look("#17191b", 0.4), "chrome": CHROME, "edge": Look("#27474a", 0.15)}, (1024, 1024)
