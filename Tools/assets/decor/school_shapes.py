"""What fills the language school on storey 16 of the fallen tower: desks, boards with the evening's lesson, posters, and what slid off the
desks. For the set `school`.

Centimetres, z up, y towards whoever uses the thing. What hangs on a wall has the wall at y = 0 and the origin in the middle of its back.
Nothing here is copied from a real product or book, and every name is made up.
"""
import math
import random

from PIL import ImageFilter

from kitchen_shapes import Look, Shape, bent, marks, oblong, stuff, turned
from props_shapes import RUBBER
from slid_shapes import _places
from work_shapes import ALU, GAP, STEEL, art, coat, done, drawing, font

TUBE = coat("#8a8f92", 0.4, grit=0.08, scratch=0.35)


def desk_school(tex):
    """For two, 130 x 52, 74 high, with a shelf below its top."""
    s = Shape(1701)
    s.box((-65, -26, 71.6), (65, 26, 74), "top", 0.5, 3)
    s.box((-60, -20, 58), (60, 14, 58.8), "shelf", 0.1)
    s.box((-60, -20.6, 58), (60, -20, 70), "shelf", 0.1)
    for x in (-57, 57):
        s.pipe(bent([(x, -21, 1.4), (x, -21, 69), (x, -17, 71), (x, 17, 71), (x, 21, 69), (x, 21, 1.4)], 3), 1.4, "tube", 12)
        s.rod((x, -21, 12), (x, 21, 12), 1.1, "tube", 10)
        s.rod((x, -20, 57), (x, 20, 57), 0.8, "tube", 8)
        for y in (-21, 21):
            s.lathe((x, y, 0), [(0, 0), (1.9, 0), (1.9, 3), (1.5, 3.4)], "rubber", 12)
    s.rod((-57, -21, 40), (57, -21, 40), 1.1, "tube", 10)
    return s, {"top": stuff(tex["wood"], 110, "#ffffff", 0.42, wear=0.35, wear_colour="#8f7450", dirt=0.45, scratch=0.7), "shelf": Look("#8c8576", 0.6), "tube": TUBE, "rubber": RUBBER}, (1024, 512)


def _chalk(d, r, x, y, text, size, fill="#d9dcd2"):
    """Letters that lean and jump a little, as from a hand."""
    f = font(size, "Regular")
    for c in text:
        d.text((x + r.uniform(-1.5, 1.5), y + r.uniform(-size * 0.05, size * 0.05)), c, fill=fill, font=f)
        x += d.textlength(c, font=f) + size * 0.03
    return x


def board_green(tex):
    """240 x 122: the lesson that was going on, with a tray for the chalk."""
    s, r = Shape(1702), random.Random(1702)
    i, d = drawing(1400, 700, "#23392f", 1)
    for _ in range(26):  # where the sponge went
        x, y, w = r.uniform(0, 1400), r.uniform(0, 700), r.uniform(120, 380)
        d.line([(x, y), (x + w, y + r.uniform(-70, 70))], fill=r.choice(("#2b4339", "#2f483d", "#1f352b")), width=r.randint(30, 60))
    i = i.filter(ImageFilter.GaussianBlur(14))
    from PIL import ImageDraw
    d = ImageDraw.Draw(i)
    _chalk(d, r, 50, 34, "Lesson 9:  asking the way", 58, "#e6dfa8")
    d.line([(50, 112), (700, 108)], fill="#cfd3c8", width=5)
    for n, (a, b) in enumerate((("Where are the stairs?", "Wo ist die Treppe?"), ("Is it far?", "Ist es weit?"), ("Go down, always down.", "Immer nach unten."), ("Mind the step!", "Vorsicht, Stufe!"))):
        y = 150 + n * 86
        _chalk(d, r, 56, y, a, 44)
        _chalk(d, r, 640, y + r.uniform(-6, 8), b, 44, "#e3b8a4")
    _chalk(d, r, 56, 560, "Homework: draw the way from your bed to the street", 36, "#a9c6d8")
    points = [(1150, 90), (1150, 200), (1230, 200), (1230, 330), (1120, 330), (1120, 450), (1260, 450), (1260, 560)]  # stairs, in one line
    for a, b in zip(points, points[1:]):
        d.line([(a[0] + r.uniform(-4, 4), a[1]), (b[0] + r.uniform(-4, 4), b[1])], fill="#d9dcd2", width=6)
    d.polygon([(1240, 555), (1280, 555), (1260, 600)], outline="#e6dfa8", width=5)
    s.box((-120, 0, -61), (120, 2.2, 61), "frame", 0.4, 2)
    s.box((-117.5, 2.0, -58.5), (117.5, 2.5, 58.5), "board", 0.03, fit=(0, -117.5, 117.5, 2, -58.5, 58.5))
    for z0, z1 in ((59, 61.4), (-61.4, -59)):
        s.box((-120.5, 0, z0), (120.5, 3.4, z1), "frame", 0.3, 2)
    s.box((-118, 2, -65), (118, 10, -63.6), "frame", 0.2)
    s.box((-118, 9.2, -65), (118, 10, -61.8), "frame", 0.2)
    for x, long, c in ((-60, 6, "chalk"), (-48, 4, "chalk"), (14, 5, "red"), (33, 7, "chalk")):
        s.rod((x, 6, -63.0), (x + long, 6.6, -63.0), 0.55, c, 8)
    s.box((60, 3.4, -63.6), (74, 8.6, -59.4), "felt", 0.5, 2)
    return s, {"frame": ALU, "board": Look("#ffffff", 0.82, picture=art("board_green", i), dirt=0.1), "chalk": Look("#c9c8c0", 0.95), "red": Look("#b0705c", 0.95), "felt": Look("#4a4038", 0.95, grit=0.4)}, (2048, 1024)


def _poster(number, name, w, h, picture):
    s = Shape(number)
    s.box((-w / 2, 0, -h / 2), (w / 2, 0.35, h / 2), "edge", 0.05)
    s.box((-w / 2, 0.3, -h / 2), (w / 2, 0.45, h / 2), "paper", 0.02, fit=(0, -w / 2, w / 2, 2, -h / 2, h / 2))
    for x in (-w / 2 + 2, w / 2 - 2):
        s.lathe((x, 0.4, h / 2 - 2), [(0.6, 0), (0.7, 0.35), (0, 0.5)], "pin", 10, "y")
    return s, {"edge": Look("#c9c4b6", 0.8), "paper": Look("#ffffff", 0.75, picture=art(name, picture), dirt=0.15), "pin": Look("#a01c16", 0.35)}


def poster_hello(tex):
    """60 x 84: how to say good evening."""
    i, d = drawing(600, 840, "#dccb9c")
    k = 2
    d.rectangle((0, 0, 600 * k, 128 * k), fill="#2d5562")
    d.text((34 * k, 26 * k), "GOOD EVENING", fill="#efe6c8", font=font(66 * k, "Bold"))
    for n, (word, colour) in enumerate((("Guten Abend", "#8a2d1e"), ("Bonsoir", "#2d5562"), ("Buonasera", "#8a2d1e"), ("Buenas noches", "#3b3a34"), ("Dobrý večer", "#2d5562"), ("God kveld", "#8a2d1e"), ("Goedenavond", "#3b3a34"), ("Hyvää iltaa", "#2d5562"))):
        d.text((40 * k, (156 + n * 80) * k), word, fill=colour, font=font(52 * k, "SemiBold" if n % 2 == 0 else "Regular"))
    d.text((40 * k, 798 * k), "EVENING SCHOOL ON SIXTEEN", fill="#6b6047", font=font(22 * k))
    return (*_poster(1703, "poster_hello", 60, 84, done(i)), (512, 1024))


def poster_verbs(tex):
    """60 x 84: verbs that one cannot do without."""
    i, d = drawing(600, 840, "#d5d6cf")
    k = 2
    d.text((34 * k, 26 * k), "Irregular!", fill="#a43a1c", font=font(84 * k, "Bold"))
    for n, row in enumerate((("fall", "fell", "fallen"), ("break", "broke", "broken"), ("hide", "hid", "hidden"), ("run", "ran", "run"), ("find", "found", "found"), ("light", "lit", "lit"), ("leave", "left", "left"), ("wake", "woke", "woken"))):
        y = (166 + n * 76) * k
        if n % 2 == 0:
            d.rectangle((24 * k, y - 12 * k, 576 * k, y + 60 * k), fill="#c3c8bf")
        for m, word in enumerate(row):
            d.text(((44 + m * 182) * k, y), word, fill="#26312f" if m else "#a43a1c", font=font(38 * k, "SemiBold" if m == 0 else "Regular"))
    return (*_poster(1704, "poster_verbs", 60, 84, done(i)), (512, 1024))


def globe(tex):
    """A globe on its foot, 36 high. Its seas are old and its coasts are nobody's."""
    s, r = Shape(1705), random.Random(1705)
    i, d = drawing(1024, 512, "#5f8792", 1)
    for x in range(0, 1024, 64):
        d.line([(x, 0), (x, 512)], fill="#56808b", width=1)
    for y in range(0, 512, 64):
        d.line([(0, y), (1024, y)], fill="#56808b", width=1)
    for cx, cy, w, h in ((190, 170, 120, 90), (250, 330, 70, 100), (520, 150, 90, 60), (545, 280, 80, 110), (740, 160, 170, 90), (860, 350, 70, 45), (512, 486, 520, 26)):
        ring = []
        for n in range(48):
            a = n / 48 * 2 * math.pi
            q = 1 + 0.22 * math.sin(3 * a + cx) + 0.14 * math.sin(7 * a + cy) + r.uniform(-0.05, 0.05)
            ring.append((cx + math.cos(a) * w * q, cy + math.sin(a) * h * q))
        d.polygon(ring, fill=r.choice(("#b99a5c", "#a8a062", "#b5814f")), outline="#6e5a34")
    s.lathe((0, 0, 0), [(0, 0), (9, 0), (9.2, 1.2), (6, 2.4), (1.6, 3.4), (1.2, 6)], "foot", 32)
    tip = math.radians(23)
    axis = (math.sin(tip), 0, math.cos(tip))
    c = (0, 0, 20.5)
    s.pipe([(c[0] + 14 * math.cos(a), 0, c[2] + 14 * math.sin(a)) for a in [math.radians(67 - 180 * n / 20) for n in range(21)]], 0.55, "brass", 8)
    rows = [(max(0.0, 13 * math.cos(math.radians(-90 + 180 * n / 20))), 13 * math.sin(math.radians(-90 + 180 * n / 20))) for n in range(21)]
    first = marks(s)
    s.lathe((0, 0, 0), rows, "sea", 40, fit=(0, -13, 13, 2, -13, 13))
    turned(s, first, *c, 0, 0)
    for side in (-1, 1):
        s.rod(tuple(c[n] + axis[n] * side * 12.8 for n in range(3)), tuple(c[n] + axis[n] * side * 14.6 for n in range(3)), 0.5, "brass", 8)
    return s, {"foot": stuff(tex["wood"], 60, "#8a5a3a", 0.35), "brass": Look("#a8853f", 0.3, 1.0, dirt=0.4), "sea": Look("#ffffff", 0.35, picture=art("globe", i), smudge=0.3)}, (512, 512)


def tv_cart(tex):
    """An old television on a high trolley with a video recorder, 70 x 52, 158 high."""
    s = Shape(1706)
    for x in (-32, 32):
        for y in (-22, 22):
            s.rod((x, y, 9), (x, y, 112), 1.3, "tube", 10)
            s.lathe((x, y, 4), [(0, -1.4), (4, -1.4), (4, 1.4), (0, 1.4)], "rubber", 18, "x")
            s.box((x - 1.8, y - 1.8, 4), (x + 1.8, y + 1.8, 9.4), "tube", 0.2)
    for z in (22, 72, 110):
        s.box((-35, -25, z), (35, 25, z + 2.2), "shelf", 0.3, 2)
    s.box((-22, -15, 74.2), (22, 16, 83.5), "black", 0.4, 2)
    s.box((-19, 15.9, 79), (3, 16.4, 81.6), "gap", 0.05)
    s.box((8, 15.9, 76.4), (19, 16.3, 79.6), "led", 0.02, fit=(0, 8, 19, 2, 76.4, 79.6))
    s.box((-32, -4, 112.4), (32, 22, 158), "case", 1.6, 3)
    s.loft([[(x, y, z) for x, z in oblong(-28 + a, 28 - a, 116 + a, 155 - a, 3)] for y, a in ((-4, 0), (-20, 8), (-24, 11))], "case")
    s.box((-27, 21.7, 120), (27, 22.4, 155), "tubeglass", 1.2, 3)
    for n in range(5):
        s.lathe((10 + n * 4, 22, 116.2), [(1.0, 0), (0.9, 0.5), (0, 0.5)], "gap", 10, "y")
    s.box((-26, 22, 114.6), (-6, 22.3, 118), "gap", 0.1)
    i, d = drawing(220, 64, "#07090a")
    d.text((24, 12), "12:00", fill="#2fa3a0", font=font(92))
    return s, {"tube": TUBE, "rubber": RUBBER, "shelf": Look("#5b5e5c", 0.5, scratch=0.4), "black": Look("#141516", 0.45, grit=0.1), "gap": GAP, "case": Look("#26272a", 0.5, grit=0.2, dirt=0.4), "tubeglass": Look("#15191a", 0.06, smudge=0.5), "led": Look("#ffffff", 0.2, picture=art("tv_clock", done(i)))}, (1024, 1024)


def school_drift(tex):
    """What stood on the desks: exercise books, pencils, a pencil case, an apple. 150 along x, the wall that stopped it at y = 0."""
    s, r = Shape(1707), random.Random(1707)
    books = {"bookred": "#7d2b20", "bookblue": "#28465f", "bookgreen": "#45603a", "bookgrey": "#8f8a7c"}
    for n, (x, y) in enumerate(_places(r, 17, 9, 44)):
        first = marks(s)
        z = 0.2 + 0.75 * (n % 3)
        s.box((-10.5, -14.8, 0.1), (10.5, 14.8, 0.75), "leaves", 0.05)
        s.box((-10.7, -15, 0), (10.7, 15, 0.14), r.choice(list(books)), 0.03)
        s.box((-10.7, -15, 0.72), (10.7, 15, 0.86), r.choice(list(books)), 0.03)
        turned(s, first, x, max(y, 15.5), z, r.uniform(0, 360), r.uniform(-4, 4))
    for x, y in _places(r, 26, 2.5, 60, 1.4):
        a, long = r.uniform(-1.0, 1.0) + (0 if y < 20 else r.uniform(0, 3)), r.uniform(11, 17.5)
        dx, dy = math.cos(a) * long / 2, math.sin(a) * long / 2
        y = max(y, abs(dy) + 0.8)
        z = 2.9 if y < 46 else 0.5
        c = r.choice(("yellow", "red", "blue", "yellow"))
        s.rod((x - dx, y - dy, z), (x + dx, y + dy, z), 0.38, c, 6)
        s.lathe((x + dx * 1.09, y + dy * 1.09, z), [(0.36, -0.1), (0, 0.1)], "wood", 6)
    first = marks(s)
    s.loft([[(x, y, z) for x, y in oblong(-10.5 + q, 10.5 - q, -4 + q, 4 - q, 3)] for z, q in ((0, 1), (1.4, 0.1), (4, 0.1), (5.6, 1.2))], "case")
    s.rod((-9, 0, 5.7), (9, 0, 5.7), 0.28, "steel", 6)
    turned(s, first, 34, 6.5, 1.0, 12)
    s.lathe((-52, 7, 0.3), [(0, 0.6), (2.0, 0), (3.6, 1.6), (4.1, 4.0), (3.5, 6.4), (1.8, 7.2), (0, 6.5)], "apple", 20)
    s.pipe([(-52, 7, 6.8), (-51.6, 7.2, 8.4)], 0.14, "wood", 5)
    looks = {k: Look(v, 0.7, vary=0.06, dirt=0.3, wear=0.15, wear_colour="#b5aa92") for k, v in books.items()}
    looks.update(leaves=Look("#c9c5b8", 0.9), yellow=Look("#b98a1c", 0.4), red=Look("#8d231a", 0.4), blue=Look("#27507a", 0.4), wood=Look("#a78357", 0.8), case=Look("#4d3a5c", 0.85, weave=0.3), steel=STEEL, apple=Look("#8f2a18", 0.3, vary=0.25))
    return s, looks, (1024, 512)
