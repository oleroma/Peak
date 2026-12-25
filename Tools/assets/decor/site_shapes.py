"""What stands about on a storey that is being rebuilt, and what somebody brought up there to sort people, for the set `site`.

Centimetres, z up, y towards whoever looks at the thing. What leans or stands at a wall has the wall at y = 0.
"""
import math
import random

import bmesh
from PIL import Image, ImageDraw, ImageFilter

from props_lib import Look, Shape, V, around
from props_shapes import BLACK, RUBBER, painted
from work_shapes import ALU, ZINC, art, font, spread

GALVANISED = Look("#b4b8b9", 0.38, 0.9, vary=0.1, dirt=0.3, smudge=0.15, grit=0.05)
PAPER = "#b9b3a6"  # the outside of a gypsum board
CORE = Look("#d9d6cf", 0.95, vary=0.05, grit=0.2)
TIMBER = Look("#c79f6a", 0.75, vary=0.16, grit=0.25, dirt=0.35, smudge=0.1)


def noise(size, seed, soft, lo, hi):
    """Clouds between two greys."""
    small = Image.effect_noise((max(2, size[0] // soft), max(2, size[1] // soft)), 90)
    del seed
    return small.resize(size, Image.BICUBIC).point(lambda v: round(lo + (hi - lo) * v / 255))


def boards(wide, high, seams, screws, seed):
    """Gypsum boards after the first coat of filler, seen from the front. 4 points to the centimetre."""
    r, k = random.Random(seed), 4
    w, h = round(wide * k), round(high * k)
    i = Image.new("RGB", (w, h), PAPER)
    i = Image.blend(i, Image.merge("RGB", [noise((w, h), seed, 60, 150, 205)] * 3), 0.12)
    coat = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(coat)
    for x0, y0, x1, y1 in seams:  # a trowel leaves broad strokes with torn ends
        along = max(abs(x1 - x0), abs(y1 - y0))
        steps = max(2, round(along / 9))
        for n in range(steps + 1):
            t = n / steps
            x, y = (x0 + (x1 - x0) * t) * k, (y0 + (y1 - y0) * t) * k
            a, b = (r.uniform(6, 9.5) * k, 7 * k) if y1 != y0 else (7 * k, r.uniform(6, 9.5) * k)
            d.rectangle((x - a, y - b, x + a, y + b), fill=r.randint(170, 235))
    for x, y in screws:
        a, b = r.uniform(1.6, 3.0) * k, r.uniform(1.6, 3.6) * k
        d.ellipse((x * k - a, y * k - b, x * k + a, y * k + b), fill=r.randint(190, 245))
    coat = coat.filter(ImageFilter.GaussianBlur(3))
    i.paste("#dedcd6", (0, 0), coat)
    lines = ImageDraw.Draw(i)
    for x0, y0, x1, y1 in seams:  # the seam itself still shows as a thin shadow here and there
        lines.line((x0 * k, y0 * k, x1 * k, y1 * k), fill="#c4c1b9", width=1)
    return i


# ---------------------------------------------------------------- what the builders left


def gypsum_stack(tex):
    s = Shape(901)
    r = random.Random(1)
    for x in (-98, 0, 98):
        s.box((x - 5, -60, 0), (x + 5, 60, 7), "timber", 0.4, grain="y")
    for n in range(20):
        dx, dy = r.uniform(-1.0, 1.0) + (4 if n == 19 else 0), r.uniform(-0.5, 0.5) + (3 if n == 19 else 0)
        z = 7 + n * 1.27
        shade = r.uniform(0.93, 1.04)
        s.box((-124.8 + dx, -62.4 + dy, z), (124.8 + dx, 62.4 + dy, z + 1.25), "paper", 0.12, tint=(shade, shade, shade), skip="-x+x")
        for side in (-1, 1):
            s.box((side * 124.8 + dx - 0.1, -62.4 + dy, z), (side * 124.8 + dx + 0.1, 62.4 + dy, z + 1.25), "core", 0)
    for x in (-62, 70):
        s.box((x - 0.8, -62.9, 6.5), (x + 0.8, 63.0, 31.4), "strap", 0)
    # the piece that was cut last, the straight edge and the knife
    s.box((-96, -38, 32.6), (-34, 22, 33.9), "paper", 0.12, turn=("z", 9, (-60, 0, 32)))
    s.box((-20, 8, 32.6), (104, 16, 33.4), "alu", 0.1, turn=("z", -4, (40, 12, 32)))
    s.box((10, -22, 32.6), (25, -18.6, 34.4), "red", 0.6, 2, turn=("z", 24, (18, -20, 32)))
    s.box((24, -20.8, 33.2), (29, -19.6, 33.5), "alu", 0, turn=("z", 24, (18, -20, 32)))
    return s, {"paper": Look(PAPER, 0.92, vary=0.04, dirt=0.25), "core": CORE, "timber": TIMBER, "strap": Look("#1c1d1f", 0.4), "alu": ALU, "red": Look("#a5281d", 0.45)}, (1024, 1024)


def gypsum_leaning(tex):
    """Two boards against a wall, the front one shorter."""
    s = Shape(902)
    for n, (x0, x1, high, lean, foot) in enumerate(((-66, 59, 250, 6.5, 30.5), (-38, 87, 188, 9.0, 36.0))):
        turn = ("x", lean, (0, foot, 0))
        s.box((x0, foot, 0.2), (x1, foot + 1.25, high), "paper" if n == 0 else "paper2", 0.12, turn=turn, skip="-z")
        s.box((x0, foot + 0.02, high - 0.08), (x1, foot + 1.23, high + 0.04), "core", 0, turn=turn)
    return s, {"paper": Look(PAPER, 0.92, vary=0.05, dirt=0.3), "paper2": Look("#9fae9c", 0.92, vary=0.05, dirt=0.3), "core": CORE}, (1024, 1024)


def _studs(s, places, high=334.6, material="stud"):
    s.box((-90, -2.55, 0), (90, 2.55, 0.15), material, 0)
    s.box((-90, -2.55, high - 0.15), (90, 2.55, high), material, 0)
    for y in (-2.55, 2.4):
        s.box((-90, y, 0), (90, y + 0.15, 4.0), material, 0)
        s.box((-90, y, high - 4), (90, y + 0.15, high), material, 0)
    s.box((-90, -2.2, 144.4), (90, 2.2, 144.55), material, 0)  # the bar that keeps the studs from twisting. Nobody gets through between them
    for y in (-2.2, 2.05):
        s.box((-90, y, 141), (90, y + 0.15, 144.5), material, 0)
    for x in places:
        s.box((x - 0.08, -2.35, 0.2), (x + 0.08, 2.35, high - 0.2), material, 0)
        for y in (-2.35, 2.2):
            s.box((x, y, 0.2), (x + 4.6, y + 0.15, high - 0.2), material, 0)
        for y in (-2.2, 1.6):
            s.box((x + 4.45, y, 0.2), (x + 4.6, y + 0.6, high - 0.2), material, 0)


def stud_wall(tex):
    """180 cm of a wall of which only the frame stands. Pieces can stand side by side."""
    s = Shape(903)
    _studs(s, (-60, 0, 60))
    s.pipe([(-90, 0.6, 112), (-60, 0.6, 111), (-30, 0.6, 108.6), (0, 0.6, 111), (30, 0.6, 109), (60, 0.6, 111), (90, 0.6, 112)], 1.0, "conduit", 8)
    s.pipe([(-90, -0.8, 262), (-60, -0.8, 261), (-28, -0.8, 257), (0, -0.8, 261), (32, -0.8, 258.4), (60, -0.8, 261), (90, -0.8, 262)], 1.0, "conduit", 8)
    s.pipe([(2.4, 0.6, 111), (2.4, 0.9, 88), (2.4, 0.9, 40)], 0.9, "conduit", 8)
    s.lathe((9, 2.2, 34), [(3.4, -4.4), (3.4, 0.3), (3.1, 0.3), (3.1, -4.0), (0, -4.0)], "box", 16, "y")
    s.box((2.4, 0.2, 31), (6.5, 1.8, 37), "stud", 0.1)
    return s, {"stud": GALVANISED, "conduit": Look("#7b8083", 0.6, vary=0.05, dirt=0.4), "box": Look("#b8501e", 0.5)}, (1024, 1024)


def stud_single(tex):
    """One stud, for the side of an opening."""
    s = Shape(905)
    high = 334.6
    s.box((-0.08, -2.35, 0.2), (0.08, 2.35, high - 0.2), "stud", 0)
    for y in (-2.35, 2.2):
        s.box((0, y, 0.2), (4.6, y + 0.15, high - 0.2), "stud", 0)
    for y in (-2.2, 1.6):
        s.box((4.45, y, 0.2), (4.6, y + 0.6, high - 0.2), "stud", 0)
    for z in (0, high - 4):
        for y in (-2.6, 2.45):
            s.box((-1.5, y, z), (6, y + 0.15, z + 4.0), "stud", 0)
    return s, {"stud": GALVANISED}, (512, 512)


def stud_wall_half(tex):
    """The same with boards on the far side of it, up to the last one."""
    s = Shape(904)
    _studs(s, (-60, 0, 60))
    face = boards(150, 334, ((125, 0, 125, 334), (0, 84, 150, 84)), [(x, 8 + n * 27) for x in (30, 90, 123, 127) for n in range(13)], 11)
    s.box((-90, -3.9, 1), (60, -2.6, 334), "face", 0, skip="+y", fit=(0, 60, -90, 2, 1, 334))
    s.box((-90, -2.64, 1), (60, -2.6, 334), "paper", 0, skip="-y")
    s.box((60, -3.9, 1), (60.06, -2.6, 334), "core", 0)
    s.pipe([(-90, 0.6, 112), (-30, 0.6, 109), (0, 0.6, 111), (30, 0.6, 109), (60, 0.6, 111), (90, 0.6, 112)], 1.0, "conduit", 8)
    return s, {"stud": GALVANISED, "conduit": Look("#7b8083", 0.6, vary=0.05, dirt=0.4), "face": Look("#ffffff", 0.93, picture=art("site_boards", face), vary=0.02, dirt=0.25),
               "paper": Look("#a89d8b", 0.95, vary=0.05, dirt=0.3), "core": CORE}, (1024, 1024)


def bucket(tex):
    """A bucket of filler, half used, with the trowel across it."""
    s = Shape(905)
    r = random.Random(5)
    s.lathe((0, 0, 0), [(0, 0.8), (12.6, 0.8), (13.0, 0), (13.6, 0.6), (15.4, 27.4), (16.4, 27.6), (16.4, 28.8), (15.5, 29.0), (15.8, 30.4), (15.0, 30.4), (14.2, 21.5)], "white", 32)
    s.lathe((0, 0, 0), [(14.25, 21.6), (12.0, 20.6), (7, 21.4), (3, 19.8), (0, 20.4)], "filler", 26)
    for n in range(9):  # what ran down outside
        a, long = r.uniform(0, 6.28), r.uniform(5, 17)
        c, q = math.cos(a), math.sin(a)
        s.pipe([(c * 15.6, q * 15.6, 30.2), (c * 15.75, q * 15.75, 28.2), (c * 15.3, q * 15.3, 27 - long * 0.5), (c * 14.8, q * 14.8, 27 - long)], [1.0, 1.1, 0.8, 0.45], "filler", 7)
    s.pipe([(-16.6, 0, 27), (-17.6, 5, 20), (-14, 13, 12.6), (0, 17.6, 9.6), (14, 13, 12.6), (17.6, 5, 20), (16.6, 0, 27)], 0.22, "wire", 6)
    s.box((-11, -5.4, 31.2), (15, 5.4, 31.45), "steel", 0, turn=("z", 24, (0, 0, 31)))
    s.box((-11, -5.4, 31.45), (15, 5.4, 31.9), "filler", 0.2, turn=("z", 24, (0, 0, 31)))
    turned = around(("z", 24, (0, 0, 31)))
    s.rod((-6, 0, 34.4), (9, 0, 34.4), 1.5, "wood", 12, 0.5, grain="x", turn=turned)
    for x in (-3, 6):
        s.rod((x, 0, 31.4), (x, 0, 34), 0.35, "steel", 6, 0, turn=turned)
    return s, {"white": Look("#c9c7c0", 0.5, vary=0.04, dirt=0.5, smudge=0.35), "filler": Look("#d6d3ca", 0.9, vary=0.06, grit=0.3), "wire": ZINC, "steel": ZINC, "wood": TIMBER}, (512, 512)


def bucket_shut(tex):
    """Three buckets that are still full."""
    s = Shape(906)
    for x, y, z, turn in ((-17, 2, 0, 20), (17.5, -3, 0, 200), (-13, 0, 30.6, 80)):
        s.lathe((x, y, z), [(0, 0.6), (12.6, 0.6), (13.0, 0), (13.6, 0.6), (15.4, 27.4), (16.4, 27.6), (16.4, 29.6), (16.0, 30.2), (14.6, 30.2), (14.2, 29.4), (0, 29.4)], "white", 30)
        c, q = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        s.pipe([(x + 16.6 * c, y + 16.6 * q, z + 27), (x + 13 * c - 13 * q, y + 13 * q + 13 * c, z + 20), (x - 17.6 * q, y + 17.6 * c, z + 17.4), (x - 13 * c - 13 * q, y - 13 * q + 13 * c, z + 20), (x - 16.6 * c, y - 16.6 * q, z + 27)], 0.2, "wire", 6)
        for a in range(-50, 51, 10):  # the label, bent round the front
            t = math.radians(90 + a)
            s.box((x + 14.75 * math.cos(t) - 1.36, y + 14.75 * math.sin(t) - 0.04, z + 6), (x + 14.75 * math.cos(t) + 1.36, y + 14.75 * math.sin(t) + 0.04, z + 22), "label", 0,
                  turn=("z", a, (x + 14.75 * math.cos(t), y + 14.75 * math.sin(t), 0)), tint=(1, 1, 1) if abs(a) > 12 else (0.25, 0.5, 0.42))
    return s, {"white": Look("#c9c7c0", 0.5, vary=0.04, dirt=0.45, smudge=0.3), "wire": ZINC, "label": Look("#b9c4bd", 0.55, dirt=0.3)}, (512, 512)


def scaffold(tex):
    """A tower on castors with its deck at 150, as painters push it along."""
    s = Shape(907)
    for x in (-88, 88):
        for y in (-34, 34):
            s.rod((x, y, 15), (x, y, 250), 2.4, "alu", 14, 0.2)
            s.lathe((x, y, 0), [(3.0, 12), (3.0, 15.6), (2.5, 16)], "steel", 12)
            s.lathe((x + 2.5, y - 1.9, 7), [(0, 0), (6.4, 0), (7, 0.5), (7, 3.3), (6.4, 3.8), (0, 3.8)], "rubber", 22, "y")
            s.box((x - 2.4, y - 3, 8), (x + 6, y - 2.4, 13.4), "steel", 0.2)
            s.box((x - 2.4, y + 2.4, 8), (x + 6, y + 3, 13.4), "steel", 0.2)
            s.box((x + 5, y - 3, 12), (x + 11, y + 3, 13), "red", 0.3)
        for n in range(8):
            z = 34 + n * 28
            s.rod((x, -32, z), (x, 32, z), 1.7, "alu", 10, 0)
    for y in (-34, 34):
        for z in (24, 200, 246):
            s.rod((-88, y, z), (88, y, z), 1.7, "alu", 10, 0)
            for x in (-83.5, 83.5):
                s.box((x - 3.6, y - 2.7, z - 2.7), (x + 3.6, y + 2.7, z + 2.7), "black", 0.8, 2)
    s.rod((-86, 34, 30), (86, 34, 144), 1.6, "alu", 10, 0)
    s.rod((86, -34, 30), (-86, -34, 144), 1.6, "alu", 10, 0)
    s.box((-85.5, -30, 148.6), (85.5, 30, 150.2), "deck", 0.1, fit=(0, -86, 86, 1, -30, 30))
    for y in (-30.6, 30.6):
        s.box((-86, y - 1.4, 144.6), (86, y + 1.4, 150.4), "alu", 0.2)
    for x in (-60, 0, 60):
        s.box((x - 1.6, -30, 144.8), (x + 1.6, 30, 148.4), "alu", 0.1)
    return s, {"alu": ALU, "steel": ZINC, "rubber": RUBBER, "black": BLACK, "red": Look("#a5281d", 0.45), "deck": Look("#8a6b48", 0.7, picture=tex["ply"], dirt=0.5, smudge=0.3, vary=0.08)}, (1024, 1024)


def battens(tex):
    """Roof battens in a loose pile."""
    s = Shape(908)
    r = random.Random(8)
    for layer in range(4):
        n = 6 - layer
        for k in range(n):
            y = (k - (n - 1) / 2) * 6.7 + r.uniform(-0.5, 0.5)
            dx = r.uniform(-9, 9)
            shade = r.uniform(0.78, 1.06)
            s.box((-120 + dx, y - 2.9, layer * 4.1), (120 + dx, y + 2.9, layer * 4.1 + 4), "timber", 0.25, grain="x", tint=(shade, shade * 0.98, shade * 0.95), turn=("z", r.uniform(-1.1, 1.1), (0, y, 0)))
    s.box((-60, 24, 0), (110, 29.8, 4), "timber", 0.25, grain="x", turn=("z", 9, (20, 26, 0)))
    return s, {"timber": Look("#e6bd82", 0.75, picture=tex["wood"], picture_cm=183, grit=0.2, vary=0.05, dirt=0.35)}, (1024, 512)


def _spiral(d, x, y, big):
    for turn in range(9):
        a = big * (1 - turn / 9.5)
        d.ellipse((x - a, y - a, x + a, y + a), outline="#8f7431" if turn % 2 else "#d8bb66", width=3)


def insulation(tex):
    """Rolls of glass wool in their foil: two lie, one stands behind them."""
    s = Shape(909)
    end = Image.new("RGB", (256, 256), "#bd9c4a")
    d = ImageDraw.Draw(end)
    _spiral(d, 128, 128, 124)
    end = Image.blend(end.filter(ImageFilter.GaussianBlur(1.2)), Image.merge("RGB", [Image.effect_noise((256, 256), 80)] * 3), 0.16)
    film = Image.new("RGB", (512, 512), "#b7bab6")
    d = ImageDraw.Draw(film)
    for k in range(4):  # a pattern printed on the foil, no maker
        d.rectangle((0, 60 + k * 128, 512, 96 + k * 128), fill="#2f6b4d")
        d.rectangle((0, 100 + k * 128, 512, 106 + k * 128), fill="#c9a545")
    film = Image.blend(film, Image.merge("RGB", [noise((512, 512), 3, 14, 60, 220)] * 3), 0.16)
    for a, b, big in (((-60, 24, 27), (60, 24, 27), 27), ((-57, -31, 26), (62, -30, 26), 26), ((-2, -4, 73), (112, 2, 73), 26)):
        a, b = V(a), V(b)
        way = (b - a).normalized()
        s.pipe([a, a + way * 3, a + way * 10, b - way * 10, b - way * 3, b], [big - 3.5, big - 1, big, big, big - 1, big - 3.5], "film", 26)
        for p, q in ((a, -1), (b, 1)):
            s.lathe(tuple(p + way * q * 0.1), [(big - 3.6, 0), (big * 0.55, q * 0.9), (0, q * 0.3)], "wool", 26, "x", fit=(1, p.y - big, p.y + big, 2, p.z - big, p.z + big))
    return s, {"film": Look("#ffffff", 0.32, picture=art("site_film", film), picture_cm=100, vary=0.05, dirt=0.3, smudge=0.2), "wool": Look("#ffffff", 0.95, picture=art("site_wool", end), grit=0.4)}, (1024, 1024)


def cable_reel(tex):
    """A drum of orange cable with its sockets."""
    s = Shape(910)
    for x in (-9, 9):
        s.lathe((x - 0.4, 0, 19), [(0, 0), (14.4, 0), (15, 0.4), (14.4, 0.8), (0, 0.8)], "black", 34, "x")
    for n in range(8):
        for ring, big in enumerate((9.6, 10.6)):
            x = -7.6 + n * 2.05 + ring * 0.6
            s.lathe((x, 0, 19), [(big, -0.95), (big + 0.8, -0.5), (big + 1.0, 0), (big + 0.8, 0.5), (big, 0.95)], "orange", 30, "x")
    for x in (-13, 13):
        s.pipe([(x, 14, 1), (x, 6, 1.6), (x, 1.5, 19), (x, 0, 36), (0, 0, 40)] if x < 0 else [(0, 0, 40), (x, 0, 36), (x, 1.5, 19), (x, 6, 1.6), (x, 14, 1)], 0.9, "steel", 10)
        s.pipe([(x, -14, 1), (x, -6, 1.6), (x, -1, 19)], 0.9, "steel", 10)
    s.rod((-5, 0, 40), (5, 0, 40), 1.6, "black", 12, 0.4)
    for a in range(4):
        t = math.radians(45 + a * 90)
        s.lathe((9.5, 7.4 * math.cos(t), 19 + 7.4 * math.sin(t)), [(2.6, 0), (2.6, 1.0), (2.1, 1.1), (2.0, 0.2), (0, 0.2)], "socket", 16, "x")
    s.lathe((9.4, 0, 19), [(1.4, 0), (1.4, 1.2), (0, 1.3)], "red", 14, "x")
    s.pipe([(4, 10, 12), (6, 17, 4), (10, 24, 0.6), (4, 34, 0.5), (-10, 40, 0.5), (-22, 34, 0.5), (-34, 42, 0.5), (-40, 60, 0.5)], 0.5, "orange", 8)
    return s, {"black": Look("#1a1b1d", 0.5, dirt=0.4, smudge=0.2), "orange": Look("#b84413", 0.5, dirt=0.35, vary=0.05), "steel": painted("#26282b", 0.45), "socket": Look("#30455f", 0.5), "red": Look("#a5281d", 0.4)}, (512, 512)


def cable_orange(tex):
    """Cable as it lies when somebody unrolled it in a hurry."""
    s = Shape(911)
    r = random.Random(12)
    points, x, y, way = [], -118.0, 0.0, 0.2
    for n in range(74):
        points.append((x, y, 0.55 + (0.9 if n % 23 == 11 else 0)))
        way += r.uniform(-0.34, 0.34) - 0.05 * way - 0.004 * y
        if 26 < n < 48:
            way += 0.30  # one full loop
        x, y = x + 6.2 * math.cos(way), y + 6.2 * math.sin(way)
    s.pipe(points, 0.55, "orange", 7)
    return s, {"orange": Look("#b84413", 0.5, dirt=0.4, vary=0.05)}, (256, 256)


def _dome(s, at, material, turn=0.0, tilt=None):
    """A safety helmet, open below, its peak towards +y."""
    bm = bmesh.new()
    rows = []
    for k in range(8):
        h = k / 7
        ring = []
        for n in range(28):
            a = 2 * math.pi * n / 28
            across, long = 10.6 * math.cos(h * 1.45) ** 0.55 if h < 1 else 2.6, 13.4 * math.cos(h * 1.45) ** 0.55 if h < 1 else 4.0
            ring.append(bm.verts.new((across * math.cos(a), long * math.sin(a), 13.4 * math.sin(h * 1.5) ** 0.9 if h > 0 else 0.0)))
        rows.append(ring)
    brim = [bm.verts.new((v.co.x * 1.12, v.co.y * (1.34 if v.co.y > 4 else 1.10), -0.5)) for v in rows[0]]
    for a, b in zip([brim] + rows, rows):
        for n in range(28):
            bm.faces.new((a[n], a[(n + 1) % 28], b[(n + 1) % 28], b[n]))
    bm.faces.new(rows[-1])
    m = V(at)
    bmesh.ops.rotate(bm, verts=bm.verts, cent=(0, 0, 0), matrix=_matrix("Z", turn))
    if tilt:
        bmesh.ops.rotate(bm, verts=bm.verts, cent=(0, 0, 0), matrix=_matrix(tilt[0], tilt[1]))
    bmesh.ops.translate(bm, verts=bm.verts, vec=m)
    s.add(bm, material)


def _matrix(axis, degrees):
    from mathutils import Matrix
    return Matrix.Rotation(math.radians(degrees), 3, axis)


def helmets(tex):
    """Three helmets that hang on the nails of a board. The wall is at y = 0."""
    s = Shape(912)
    s.box((-45, 0.2, 4), (45, 2.2, 13), "timber", 0.3, grain="x")
    for x, c, turn in ((-29, "white", 6), (0, "yellow", -10), (30, "white", 14)):
        s.rod((x, 2, 8), (x, 9, 9.6), 0.4, "steel", 8, 0)
        _dome(s, (x, 4.4, -2.5), c, turn, ("X", -84))
    return s, {"timber": TIMBER, "steel": ZINC, "white": Look("#cfcdc6", 0.38, vary=0.03, dirt=0.4, smudge=0.25), "yellow": Look("#c28a17", 0.4, vary=0.03, dirt=0.4, smudge=0.25)}, (512, 512)


def helmet(tex):
    s = Shape(913)
    _dome(s, (0, 0, 0.8), "yellow")
    for a in (-1, 1):
        s.box((a * 10.2 - 0.3, -3, -0.2), (a * 10.2 + 0.3, 1, 3), "black", 0.2)
    return s, {"yellow": Look("#c28a17", 0.4, vary=0.03, dirt=0.4, smudge=0.25), "black": BLACK}, (256, 256)


# ---------------------------------------------------------------- what the others brought


def stretcher(tex):
    """A field stretcher: poles, sagging cloth, two straps. 15 high, 210 long, its head at -y."""
    s = Shape(921)
    for x in (-26, 26):
        s.rod((x, -104, 17), (x, 104, 17), 1.7, "alu", 14, 0.2)
        for y in (-105, 91):
            s.rod((x, y, 17), (x, y + 14, 17), 2.1, "rubber", 14, 0.4)
        for y in (-62, 62):
            s.pipe([(x, y - 9, 16), (x, y - 8, 3), (x, y - 5, 0.8), (x, y + 5, 0.8), (x, y + 8, 3), (x, y + 9, 16)], 1.1, "steel", 10)
    for y in (-62, 62):
        s.rod((-26, y, 13.4), (26, y, 13.4), 1.0, "steel", 10, 0)
    rows = []
    r = random.Random(3)
    for n in range(27):
        y = -90 + n * 180 / 26
        sag = 3.4 - 1.5 * abs(math.sin(n / 26 * math.pi * 2)) * 0.6
        row = [(-28.0, y, 16.6), (-28.4, y, 18.3), (-26, y, 19.3)]
        for k in range(1, 12):
            t = k / 12
            row.append((-26 + 52 * t, y + r.uniform(-0.2, 0.2), 19.0 - sag * math.sin(math.pi * t) ** 0.8 + r.uniform(-0.16, 0.16)))
        row += [(26, y, 19.3), (28.4, y, 18.3), (28.0, y, 16.6)]
        rows.append(row)
    s.grid(rows, "cloth")
    for y in (-30, 44):
        band = [[(-28.6, y + e, 17.2), (-26.4, y + e, 19.8), (-13, y + e, 18.5), (0, y + e, 17.0), (13, y + e, 18.5), (26.4, y + e, 19.8), (28.6, y + e, 17.2)] for e in (-2.4, 2.4)]
        s.grid(band, "strap")
        s.box((-4, y - 3, 17.0), (5, y + 3, 18.4), "steel", 0.4)
    return s, {"alu": ALU, "rubber": RUBBER, "steel": ZINC, "cloth": Look("#40443a", 0.72, weave=0.5, vary=0.08, dirt=0.45, smudge=0.15), "strap": Look("#121314", 0.7, weave=0.6)}, (1024, 1024)


def chair_folding(tex):
    """A steel folding chair, as halls keep them by the hundred. Whoever sits looks along +y."""
    s = Shape(922)
    paint = "paint"
    for x in (-1, 1):
        s.pipe([(x * 21.5, 19, 0.8), (x * 21.2, 8, 31), (x * 20.8, -2, 58), (x * 19.8, -9, 78), (x * 16, -10.4, 82)], 1.15, paint, 10)
        s.pipe([(x * 19.3, -22, 0.8), (x * 19.3, -6, 23), (x * 19.3, 14, 43)], 1.1, paint, 10)
        s.lathe((x * 21.5, 19, 0), [(1.5, 0), (1.6, 2.2), (1.2, 2.4)], "rubber", 10)
        s.lathe((x * 19.3, -22, 0), [(1.5, 0), (1.6, 2.2), (1.2, 2.4)], "rubber", 10)
        s.rod((x * 18.6, -3.4, 27.2), (x * 22.4, -3.4, 27.2), 0.7, "steel", 8, 0)
    s.rod((-16, -10.4, 82), (16, -10.4, 82), 1.15, paint, 10, 0)
    s.rod((-21, 12, 20), (21, 12, 20), 0.9, paint, 10, 0)
    s.rod((-19, -14.4, 11), (19, -14.4, 11), 0.9, paint, 10, 0)
    seat = []
    for n in range(11):
        y = -19 + n * 3.9
        edge = 0.8 if n in (0, 10) else 0.0
        seat.append([(-19.4 + 38.8 * k / 10, y, 44.4 + n * 0.12 - 1.5 * math.sin(math.pi * k / 10) * math.sin(math.pi * n / 10) - edge - (1.0 if k in (0, 10) else 0)) for k in range(11)])
    s.grid(seat, paint)
    s.grid([[(x, y, z - 1.1) for x, y, z in row] for row in seat], paint)
    back = []
    for n in range(8):
        z = 61 + n * 2.7
        y = -3.2 - (z - 58) * 0.33
        back.append([(-20 + 40 * k / 10, y - 2.2 * math.sin(math.pi * k / 10) - (0.5 if n in (0, 7) else 0), z) for k in range(11)])
    s.grid(back, paint)
    s.grid([[(x, y - 0.9, z) for x, y, z in row] for row in back], paint)
    return s, {"paint": painted("#7d776a", 0.42, wear=0.5, vary=0.04, dirt=0.35), "rubber": RUBBER, "steel": ZINC}, (512, 512)


def _names(w, h, seed, storey):
    """One page of the list: a number, a name, a storey and a tick. The names are made up."""
    r = random.Random(seed)
    last = ("Adler", "Berg", "Caruso", "Dahl", "Eriksen", "Fontaine", "Gruber", "Hale", "Ivanova", "Jansen", "Keller", "Lindner", "Moreau", "Novak", "Okafor", "Petrov", "Quist", "Rossi", "Sato", "Tanner", "Ulmer", "Varga", "Winter", "Young", "Zeller")
    i = Image.new("RGB", (w, h), "#cfcdc4")
    d = ImageDraw.Draw(i)
    s = w / 210  # a point for every millimetre
    d.text((14 * s, 12 * s), f"Storey {storey}", font=font(round(9 * s), "SemiBold"), fill="#1c1d1f")
    d.text((196 * s, 14 * s), f"{seed}", font=font(round(7 * s), "Regular"), fill="#1c1d1f", anchor="ra")
    y, n = 32 * s, r.randint(1, 40)
    while y < h - 16 * s:
        d.line((12 * s, y + 8.6 * s, 198 * s, y + 8.6 * s), fill="#8c8a83", width=1)
        d.text((14 * s, y), f"{n:03d}", font=font(round(6 * s), "Regular"), fill="#3a3b3d")
        d.text((36 * s, y), f"{r.choice(last)}, {r.choice('ABCDEFGHIJKLMNPRSTVW')}.", font=font(round(6 * s), "Regular"), fill="#232426")
        d.text((128 * s, y), f"{storey} {r.choice('ABCD')}", font=font(round(6 * s), "Regular"), fill="#3a3b3d")
        roll = r.random()
        x, z = 178 * s, y + 4 * s
        if roll < 0.62:
            d.line((x - 4 * s, z, x - s, z + 3 * s, x + 5 * s, z - 5 * s), fill="#23366e", width=max(1, round(1.3 * s)))
        elif roll < 0.8:
            for a, b in ((-1, 1), (1, 1)):
                d.line((x - 4 * s * a, z - 4 * s * b, x + 4 * s * a, z + 4 * s * b), fill="#9c2016", width=max(1, round(1.4 * s)))
            d.line((34 * s, z, 120 * s, z + r.uniform(-1, 1) * s), fill="#9c2016", width=max(1, round(1.0 * s)))
        y, n = y + 10.4 * s, n + 1
    return i


def list_sheets(tex):
    """Six pages side by side, edge to edge with a finger's breadth between them, and a pen that lies straight."""
    s = Shape(923)
    looks = {}
    sheet = Image.new("RGB", (6 * 330, 467))
    for n in range(6):
        sheet.paste(_names(330, 467, n + 1, 29 - n // 2), (n * 330, 0))
    path = art("site_lists", sheet)
    for n in range(6):
        x = -57.5 + n * 23
        s.box((x - 10.5, -14.85, 0), (x + 10.5, 14.85, 0.10 + (0.12 if n in (1, 4) else 0)), "paper", 0, skip="-z", fit=(0, x - 10.5 - n * 21, x - 10.5 + (6 - n) * 21, 1, -14.85, 14.85))
    looks["paper"] = Look("#ffffff", 0.85, picture=path, vary=0.01, dirt=0.05)
    s.rod((-7, 18.4, 0.5), (6.5, 18.4, 0.5), 0.45, "pen", 10, 0.1)
    s.rod((6.5, 18.4, 0.5), (8, 18.4, 0.5), 0.2, "tip", 8, 0)
    looks["pen"], looks["tip"] = Look("#1b2c5e", 0.35), ZINC
    return s, looks, (2048, 512)


def clipboard_names(tex):
    """A clipboard with the page that somebody worked on last."""
    s = Shape(924)
    s.box((-11.6, -16.5, 0), (11.6, 16.5, 0.35), "board", 0.12)
    s.box((-10.5, -16.0, 0.35), (10.5, 13.7, 0.62), "paper", 0, skip="-z", fit=(0, -10.5, 10.5, 1, -16.0, 13.7))
    s.box((-6, 13.0, 0.4), (6, 16.4, 1.5), "clip", 0.3, 2)
    s.box((-3, 15.4, 1.2), (3, 17.4, 2.2), "clip", 0.3, 2)
    s.rod((-8, -4, 1.1), (4.5, 3.4, 1.1), 0.45, "pen", 10, 0.1)
    return s, {"board": Look("#4a3524", 0.6, vary=0.08, grit=0.1), "paper": Look("#ffffff", 0.85, picture=art("site_page", _names(420, 594, 7, 26))), "clip": ZINC, "pen": Look("#8c1d14", 0.35)}, (512, 512)


# ---------------------------------------------------------------- what people had in their pockets


def _tray(s):
    """A flat grey tray like those at an airport, and a folded card for a number, all of them alike."""
    s.box((-16.6, -12.0, 0), (16.6, 12.0, 0.5), "tray", 0.15)
    for x in (-1, 1):
        s.box((min(x * 16.4, x * 17.2), -12.6, 0.2), (max(x * 16.4, x * 17.2), 12.6, 4.2), "tray", 0.25, 2)
        s.box((min(x * 16.98, x * 18.2), -13.6, 4.1), (max(x * 16.98, x * 18.2), 13.6, 4.72), "tray", 0.12, 1)
    for y in (-1, 1):
        s.box((-16.38, min(y * 11.8, y * 12.6), 0.2), (16.38, max(y * 11.8, y * 12.6), 4.2), "tray", 0.25, 2)
        s.box((-16.96, min(y * 12.4, y * 13.6), 4.1), (16.96, max(y * 12.4, y * 13.6), 4.70), "tray", 0.12, 1)
    s.box((-15.4, 10.1, 0.5), (-5.4, 10.25, 7.0), "card", 0, skip="-z", turn=("x", 17, (0, 10.2, 0.5)))
    s.box((-15.4, 6.2, 0.5), (-5.4, 6.3, 7.0), "card", 0, skip="-z", turn=("x", -17, (0, 6.2, 0.5)))
    return {"tray": Look("#6d7274", 0.6, vary=0.06, grit=0.12, dirt=0.35, smudge=0.2, scratch=0.25), "card": Look("#d5d2c9", 0.8, vary=0.02, dirt=0.08)}


def _phone(s, x, y, turn, case="dark", lit=False, z=0.5):
    """Nobody has picked it up: some still have a call on them."""
    t = ("z", turn, (x, y, z))
    s.box((x - 3.6, y - 7.4, z), (x + 3.6, y + 7.4, z + 0.86), case, 0.34, 2, turn=t)
    s.box((x - 3.3, y - 7.1, z + 0.80), (x + 3.3, y + 7.1, z + 0.885), "screen", 0.03, turn=t)
    if lit:
        o = s.box((x - 3.1, y - 6.7, z + 0.885), (x + 3.1, y + 6.7, z + 0.90), "x", 0, node="Glow", skip="-z", turn=t)
        c, q = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        spread(o, lambda px, py, pz: (((px - x) * c + (py - y) * q) / 6.2 + 0.5, ((py - y) * c - (px - x) * q) / 13.4 + 0.5))
        s.pictures = {"Glow": {"emissive": _call()}}


def _call():
    """What stands on the screen of a telephone that rings: a name, a circle, two buttons."""
    i = Image.new("RGB", (240, 520), "#1a2733")
    d = ImageDraw.Draw(i)
    for y in range(520):
        d.line((0, y, 240, y), fill=(20 + y // 22, 34 + y // 16, 48 + y // 11))
    d.ellipse((76, 96, 164, 184), fill="#8fa3b0")
    d.ellipse((102, 110, 138, 146), fill="#dfe7eb")
    d.pieslice((88, 146, 152, 214), 180, 360, fill="#dfe7eb")
    d.text((120, 214), "Mum", font=font(38), fill="#f2f5f7", anchor="mt")
    d.text((120, 264), "14 missed calls", font=font(20, "Regular"), fill="#c2ccd4", anchor="mt")
    d.ellipse((34, 410, 94, 470), fill="#c83a30")
    d.ellipse((146, 410, 206, 470), fill="#3fae5a")
    return i


def _keys(s, x, y, turn, count=3):
    t = around(("z", turn, (x, y, 0.5)))
    ring = [(x + 1.5 * math.cos(a), y + 1.5 * math.sin(a), 0.75) for a in [k * math.pi / 8 for k in range(17)]]
    s.pipe(ring, 0.12, "steel", 6, turn=t)
    for k in range(count):
        a = -0.6 + k * 0.62
        m = around(("z", turn, (x, y, 0.5))) @ around(("z", math.degrees(a), (x, y, 0.5)))
        z = 0.52 + k * 0.17
        s.lathe((x + 2.9, y, z), [(0, 0), (1.2, 0), (1.2, 0.2), (0, 0.2)], "brass" if k == 1 else "steel", 14, turn=m)
        _lay(s, (x + 3.8, y - 0.38, z), (x + 7.0, y + 0.38, z + 0.2), "brass" if k == 1 else "steel", 0.03, 1, m)
        for n in range(4):
            _lay(s, (x + 4.6 + n * 0.62, y - 0.62 - 0.14 * (n % 2), z), (x + 4.95 + n * 0.62, y - 0.36, z + 0.2), "brass" if k == 1 else "steel", 0, 1, m)


def _wallet(s, x, y, turn, colour="leather"):
    t = ("z", turn, (x, y, 0.5))
    s.box((x - 5.6, y - 4.6, 0.5), (x + 5.6, y + 4.6, 1.3), colour, 0.35, 2, turn=t)
    s.box((x - 5.3, y - 4.3, 1.2), (x + 5.5, y + 4.4, 2.0), colour, 0.35, 2, turn=("z", turn + 2.5, (x, y, 0.5)))
    s.box((x - 4.2, y + 3.4, 1.25), (x + 3.4, y + 5.1, 1.36), "paper", 0, turn=t)


def _glasses(s, x, y, turn):
    t = around(("z", turn, (x, y, 0.5)))
    for side in (-1, 1):
        cx = x + side * 3.4
        rim = [(cx + 2.7 * math.cos(a), y, 2.7 + 2.05 * math.sin(a)) for a in [k * math.pi / 9 for k in range(19)]]
        s.pipe(rim, 0.17, "frame", 6, turn=t)
        s.pipe([(x + side * 6.1, y, 3.4), (x + side * 6.4, y - 1.2, 3.3), (x + side * 2.2, y - 2.2, 1.9), (x - side * 5.4, y - 2.6, 0.9)], 0.16, "frame", 6, turn=t)
    s.pipe([(x - 0.8, y, 3.2), (x, y, 3.6), (x + 0.8, y, 3.2)], 0.17, "frame", 6, turn=t)


def _watch(s, x, y, turn):
    t = around(("z", turn, (x, y, 0.5)))
    band = [(x + 2.9 * math.cos(a), y + 0.0, 3.4 + 2.7 * math.sin(a)) for a in [math.pi / 2 + 0.62 + k * (2 * math.pi - 1.24) / 14 for k in range(15)]]
    for w in (-0.75, -0.25, 0.25, 0.75):
        s.pipe([(p[0], p[1] + w, p[2]) for p in band], 0.30, "strap", 6, turn=t)
    s.lathe((x, y, 5.7), [(0, 0), (1.9, 0), (2.0, 0.3), (1.9, 0.75), (1.6, 0.85), (0, 0.85)], "steel", 24, turn=t)
    s.lathe((x, y, 6.56), [(1.55, 0), (0, 0)], "dial", 24, turn=t)


def _coins(s, x, y, seed, count=6):
    r = random.Random(seed)
    for k in range(count):
        a, far = r.uniform(0, 6.28), r.uniform(0, 3.2)
        size = r.choice((0.95, 1.05, 1.2))
        s.lathe((x + far * math.cos(a), y + far * math.sin(a), 0.5 + 0.03 * k), [(0, 0), (size, 0), (size, 0.2), (0, 0.2)], r.choice(("brass", "steel", "copper")), 14)


THINGS = {"dark": Look("#141517", 0.42, vary=0.05, smudge=0.25), "blue": Look("#27466b", 0.5, vary=0.05), "rose": Look("#b98a86", 0.5, vary=0.05), "screen": Look("#07080a", 0.12, vary=0.02, dirt=0.03, smudge=0.35),
          "steel": ZINC, "brass": Look("#b08a45", 0.35, 0.95, vary=0.1, dirt=0.3, scratch=0.2), "copper": Look("#8a4d30", 0.4, 0.95, vary=0.1, dirt=0.3), "leather": Look("#4d2f1e", 0.55, vary=0.14, grit=0.2, dirt=0.3, wear=0.25, wear_colour="#8a6240"),
          "black": Look("#17171a", 0.5, vary=0.1, grit=0.2, wear=0.2, wear_colour="#4a4642"), "paper": Look("#d9d6cd", 0.85), "frame": Look("#241a14", 0.35, vary=0.05), "strap": Look("#3a2418", 0.6, vary=0.1, grit=0.15),
          "dial": Look("#e2e0d8", 0.25), "gold": Look("#c79a4a", 0.25, 1.0, vary=0.05), "red": Look("#a5281e", 0.35, vary=0.05), "white": Look("#dcdad2", 0.5, vary=0.04), "wood": TIMBER, "yellow": Look("#d2a12c", 0.45, vary=0.05), "green": Look("#3d6b46", 0.5)}


def tray_man(tex):
    """Telephone, keys, wallet, watch and change."""
    s = Shape(930)
    looks = _tray(s)
    _phone(s, 10.5, 1.5, 6)
    _keys(s, -11.5, -7.0, 24)
    _wallet(s, -0.5, -4.5, -7)
    _watch(s, -1.0, 5.6, 80)
    _coins(s, -11.0, 0.5, 3)
    return s, {**THINGS, **looks}, (512, 512)


def tray_woman(tex):
    """A telephone that rings, glasses, a lipstick, two rings and earrings."""
    s = Shape(931)
    looks = _tray(s)
    _phone(s, 9.5, -1.5, -9, "rose", lit=True)
    _glasses(s, -5.5, -5.0, 12)
    s.rod((-1.8, 3.6, 1.45), (4.2, 5.2, 1.45), 0.95, "black", 14, 0.15)
    s.rod((-1.8, 3.6, 1.45), (-3.6, 3.1, 1.45), 0.85, "gold", 14, 0.1)
    for x, y, turn in ((-12.6, 1.6, 0), (-9.8, 2.4, 40)):
        s.pipe([(x + 0.95 * math.cos(a), y + 0.95 * math.sin(a), 0.66) for a in [k * math.pi / 8 for k in range(17)]], 0.15, "gold", 6)
    s.lathe((-12.6, 0.65, 0.85), [(0, 0), (0.3, 0.12), (0.22, 0.35), (0, 0.4)], "white", 8)
    for x, y in ((2.6, -9.0), (4.6, -9.6)):
        s.lathe((x, y, 0.5), [(0, 0), (0.42, 0.2), (0.42, 0.5), (0, 0.8)], "white", 10)
    return s, {**THINGS, **looks, "x": BLACK}, (512, 512)


def tray_child(tex):
    """A toy car, a hair slide, a dummy on its ribbon, a sweet, and no telephone."""
    s = Shape(932)
    looks = _tray(s)
    x, y, m = 7.0, -2.0, ("z", 28, (7.0, -2.0, 0))  # the car, 9 cm
    s.box((x - 4.6, y - 1.9, 1.1), (x + 4.6, y + 1.9, 2.5), "red", 0.45, 2, turn=m)
    s.box((x - 2.4, y - 1.6, 2.4), (x + 2.2, y + 1.6, 3.8), "red", 0.6, 2, taper=(0.72, 0.85), turn=m)
    s.box((x - 2.0, y - 1.66, 2.6), (x + 1.8, y + 1.66, 3.4), "screen", 0.1, taper=(0.78, 1.0), turn=m)
    for a in (-2.9, 2.9):
        for b in (-1, 1):
            s.lathe((x + a, y + b * 1.7, 1.45), [(0, -0.4), (0.95, -0.4), (0.95, 0.4), (0, 0.4)], "black", 16, "y", turn=around(m))
            s.lathe((x + a, y + b * 1.72, 1.45), [(0, -0.42), (0.45, -0.42), (0.45, 0.42), (0, 0.42)], "white", 10, "y", turn=around(m))
    s.lathe((-9.0, -5.0, 0.5), [(0, 0), (2.0, 0.1), (2.1, 0.6), (1.2, 0.9), (0.9, 1.3), (0, 1.3)], "blue", 20)  # the dummy
    s.pipe([(-9.0 + 1.5 * math.cos(a), -5.0, 1.9 + 1.2 * math.sin(a)) for a in [k * math.pi / 8 for k in range(17)]], 0.22, "white", 7)
    s.pipe([(-7.6, -5.0, 1.6), (-5.0, -7.4, 0.62), (-1.0, -8.2, 0.60), (1.4, -5.2, 0.60), (-1.4, -2.6, 0.62)], 0.32, "yellow", 6)
    for x, y, turn, c in ((-3.0, 4.4, 20, "yellow"), (1.8, 6.0, -14, "green")):  # hair slides
        s.box((x - 2.8, y - 0.4, 0.55), (x + 2.8, y + 0.4, 0.85), c, 0.1, turn=("z", turn, (x, y, 0)))
        s.lathe((x + 1.6, y, 0.8), [(0, 0), (0.8, 0), (0.7, 0.4), (0, 0.5)], c, 10, turn=around(("z", turn, (x, y, 0))))
    s.lathe((-13.0, 2.0, 1.15), [(0, -0.6), (0.8, -0.4), (0.95, 0), (0.8, 0.4), (0, 0.6)], "green", 14)
    for side in (-1, 1):
        s.box((-13.0 + side * 1.9 - 0.8, 1.2, 0.95), (-13.0 + side * 1.9 + 0.8, 2.8, 1.15), "green", 0.05, taper=(1, 0.7))
    return s, {**THINGS, **looks}, (512, 512)


def tray_old(tex):
    """Glasses, a box for pills, a photograph that was folded many times, keys and an old telephone."""
    s = Shape(933)
    looks = _tray(s)
    _glasses(s, 6.0, -7.4, -10)
    s.box((8.0, 0.0, 0.5), (12.6, 9.6, 2.4), "dark", 0.7, 3, turn=("z", -8, (10, 5, 0)))
    s.box((8.6, 5.2, 2.35), (12.0, 8.6, 2.45), "screen", 0.03, turn=("z", -8, (10, 5, 0)))
    for k in range(12):
        s.box((8.7 + k % 3 * 1.2, 1.0 + k // 3 * 0.95, 2.3), (9.6 + k % 3 * 1.2, 1.7 + k // 3 * 0.95, 2.55), "white", 0.08, turn=("z", -8, (10, 5, 0)))
    for k in range(7):
        s.box((-14.0 + k * 1.95, -9.6, 0.5), (-12.15 + k * 1.95, -6.4, 2.0), "white" if k != 3 else "blue", 0.2, turn=("z", 5, (-7, -8, 0)))
    photo = Image.new("RGB", (300, 200), "#b9a98c")
    d = ImageDraw.Draw(photo)
    d.rectangle((0, 0, 300, 96), fill="#a9aca2")
    d.rectangle((0, 96, 300, 200), fill="#8c8060")
    for x, h, c in ((96, 104, "#4b4a45"), (142, 96, "#d3cabb"), (178, 62, "#7c4a3c"), (206, 52, "#5c6a72")):
        d.ellipse((x - 11, 176 - h - 24, x + 11, 176 - h), fill="#c9a688")
        d.rounded_rectangle((x - 15, 176 - h, x + 15, 182), 6, fill=c)
    d.rectangle((0, 0, 299, 199), outline="#e0dac9", width=10)
    for line in ((150, 0, 150, 200), (0, 100, 300, 100)):
        d.line(line, fill="#e3ddcc", width=3)
    s.box((-9.0, -2.4, 0.55), (1.8, 4.6, 0.62), "photo", 0, skip="-z", fit=(0, -9.0, 1.8, 1, -2.4, 4.6), turn=("z", 14, (-4, 1, 0)))
    _keys(s, -13.4, 2.4, -70, 2)
    return s, {**THINGS, **looks, "photo": Look("#ffffff", 0.45, picture=art("site_photo", photo), vary=0.02, dirt=0.1)}, (512, 512)


def phones_crate(tex):
    """A crate of telephones, thrown in as they came. Three of them ring."""
    s = Shape(934)
    r = random.Random(9)
    for x in (-1, 1):
        s.box((min(x * 19.4, x * 20), -14, 0), (max(x * 19.4, x * 20), 14, 13.7), "crate", 0.25)
        s.box((min(x * 19.42, x * 21), -15, 13.6), (max(x * 19.42, x * 21), 15, 15.02), "crate", 0.2, 2)
    for y in (-1, 1):
        s.box((-19.38, min(y * 13.4, y * 14), 0), (19.38, max(y * 13.4, y * 14), 13.7), "crate", 0.25)
        s.box((-19.40, min(y * 13.4, y * 15), 13.6), (19.40, max(y * 13.4, y * 15), 15), "crate", 0.2, 2)
        for x in range(-16, 17, 8):
            s.box((x - 0.4, min(y * 13.9, y * 14.5), 0.5), (x + 0.4, max(y * 13.9, y * 14.5), 13.6), "crate", 0.1)
    s.box((-19.6, -13.6, 0), (19.6, 13.6, 0.6), "crate", 0.1)
    s.box((-19.2, -13.2, 0.6), (19.2, 13.2, 5.6), "dark", 0, skip="-z")
    lit = {27, 31, 34}
    for n in range(36):
        layer = n / 36
        turn = r.uniform(0, 360)
        c, q = abs(math.cos(math.radians(turn))), abs(math.sin(math.radians(turn)))
        far, wide = 18.6 - 3.7 * c - 7.5 * q, 12.7 - 3.7 * q - 7.5 * c  # none of them pokes through a side
        x, y, z = r.uniform(-far, far), r.uniform(-wide, wide), 5.8 + 4.8 * layer
        lean, roll = r.uniform(-17, 17), r.uniform(-14, 14)
        m = around(("z", turn, (x, y, z))) @ around(("x", lean, (x, y, z))) @ around(("y", roll, (x, y, z)))
        case = r.choice(("dark", "dark", "dark", "dark", "black", "black", "blue", "rose", "white", "red"))
        up = n in lit or r.random() < 0.7
        put = lambda lo, hi, what, bevel, seg=1, **more: _lay(s, lo, hi, what, bevel, seg, m, **more)
        put((x - 3.6, y - 7.4, z), (x + 3.6, y + 7.4, z + 0.86), case, 0.34, 2)
        if up:
            put((x - 3.3, y - 7.1, z + 0.80), (x + 3.3, y + 7.1, z + 0.885), "screen", 0.03)
        if n in lit:
            o = put((x - 3.1, y - 6.7, z + 0.885), (x + 3.1, y + 6.7, z + 0.90), "x", 0, node="Glow", skip="-z")
            back = m.inverted()
            spread(o, lambda px, py, pz, x=x, y=y, back=back: (lambda q: ((q.x - x) / 6.2 + 0.5, (q.y - y) / 13.4 + 0.5))(back @ V((px, py, pz))))
    s.pictures = {"Glow": {"emissive": _call()}}
    return s, {**THINGS, "crate": Look("#3c5a73", 0.6, vary=0.06, grit=0.15, dirt=0.4, scratch=0.3), "x": BLACK}, (1024, 1024)


def _lay(s, lo, hi, what, bevel, seg, m, **more):
    """A box that is turned by a whole matrix."""
    more.setdefault("skip", "")
    skip = more.pop("skip")
    bm = bmesh.new()
    corner = lambda i: V([(lo, hi)[i >> a & 1][a] for a in range(3)])  # noqa: E731
    vs = [bm.verts.new(corner(i)) for i in range(8)]
    for f in ((0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)):
        bm.faces.new([vs[i] for i in f])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if skip:
        gone = [f for f in bm.faces if any(f.normal["xyz".index(skip[i + 1])] * (1 if skip[i] == "+" else -1) > 0.9 for i in range(0, len(skip), 2))]
        bmesh.ops.delete(bm, geom=gone, context="FACES")
    size = min(b - a for a, b in zip(lo, hi))
    edges = s._bevel(bm, min(bevel, size * 0.3), seg) if bevel else set()
    return s.add(bm, what, edges=edges, turn=m, **more)
