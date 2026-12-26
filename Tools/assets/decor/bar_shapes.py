"""What fills the bar on storey 14 of the fallen tower: the pool table and its cues, the machines that play for a coin, the little
stage with its piano and drums, the kegs, and what rolled into the low corners. For the set `bar`.

Centimetres, z up, y towards whoever uses the thing. What stands or hangs at a wall has the wall at y = 0. Nothing here is copied from
a real product, and no name, band or drink on it is a real one.
"""
import math
import random

import numpy as np
from PIL import ImageDraw, ImageFilter

from kitchen_shapes import Look, Shape, bent, bottle, bottle_looks, marks, oblong, spirits, stuff, turned
from props_shapes import BLACK, CHROME, RUBBER
from work_shapes import ALU, BRASS, GAP, STEEL, art, coat, done, drawing, font

DARK = dict(across=True, wear=0.3, wear_colour="#7d5434", wear_rough=0.45, grime=0.12, dirt=0.4, scratch=0.3)
IRON = coat("#17181a", 0.5, grime=0.35, scratch=0.3)


def dark_wood(tex, tone="#ffffff", rough=0.35, **more):
    return stuff(tex["wood"], 100, tone, rough, **{**DARK, **more})


# ---------------------------------------------------------------- light that is part of a picture


SPLIT = 0.8  # left of this a glowing picture shows its drawing, right of it are bands of one colour each


def lit(image, colours):
    """The drawing with the bands beside it, and a function that says where on it a band lies."""
    from PIL import Image

    w, h = 1024, 1024
    whole = Image.new("RGB", (w, h))
    whole.paste(image.resize((int(w * SPLIT), h), Image.LANCZOS), (0, 0))
    d, step = ImageDraw.Draw(whole), w * (1 - SPLIT) / len(colours)
    for n, c in enumerate(colours):
        d.rectangle((w * SPLIT + n * step, 0, w * SPLIT + (n + 1) * step, h), fill=c)

    def band(n):
        u, far = SPLIT + (n + 0.5) * (1 - SPLIT) / len(colours), 1e6
        return (0, -u * far, (1 - u) * far, 2, -0.5 * far, 0.5 * far)

    return whole, band


def shown(x0, x1, z0, z1, up=2):
    """Lays the drawing over this rectangle, so that it reads right from the front."""
    return (0, x0, x0 + (x1 - x0) / SPLIT, up, z0, z1)


# ---------------------------------------------------------------- pool


def pool_table(tex):
    """264 x 150, 82 high. The cloth lies at 77. Its balls are a model of their own."""
    s = Shape(1301)
    s.box((-121, -64, 74), (121, 64, 77), "cloth", 0)
    for x0, x1, y0, y1 in ((-132, 132, -75, -64.5), (-132, 132, 64.5, 75), (-132, -121.5, -64.6, 64.6), (121.5, 132, -64.6, 64.6)):
        s.box((x0, y0, 66), (x1, y1, 82), "wood", 0.9, 3, grain="x" if x1 - x0 > 50 else "y")
    for y, k in ((-64.5, 1), (64.5, -1)):  # cushions with a slanted face, open at the pockets
        for x0, x1 in ((-113, -7), (7, 113)):
            s.profile([(y, 77), (y, 81.4), (y + k * 4.6, 81.0), (y + k * 3.4, 77)], x0, x1, "cushion", "x", 0.25, 2)
    for x, k in ((-121.5, 1), (121.5, -1)):
        s.profile([(x, 77), (x, 81.4), (x + k * 4.6, 81.0), (x + k * 3.4, 77)], -56, 56, "cushion", "y", 0.25, 2)
    for x in (-121, 0, 121):  # pockets: leather round a hole
        for y in (-65, 65):
            s.lathe((x, y, 77), [(7.4, 0.2), (7.4, 5.2), (6.2, 5.7), (5.6, 5.2), (5.6, 0.4), (0, 0.3)], "leather", 24)
            s.lathe((x, y, 82.2), [(5.7, 0), (0, 0.01)], "gap", 20)
    for x in (-91, -61, -30, 30, 61, 91):
        for y in (-69.8, 69.8):
            s.lathe((x, y, 82.0), [(0.75, 0), (0.7, 0.08), (0, 0.09)], "pearl", 10)
    s.box((-123, -67, 50), (123, 67, 66.2), "wood", 0.6, 2, grain="x", taper=(1.03, 1.05))
    for x in (-98, 98):
        for y in (-49, 49):
            s.box((x - 9, y - 9, 3), (x + 9, y + 9, 50.4), "wood", 0.8, 2, taper=(1.3, 1.3))
            s.lathe((x, y, 0), [(0, 0), (6, 0), (6, 1), (4, 3.2)], "steel", 20)
    s.box((-40, 66.6, 53), (-16, 67.6, 63), "steel", 0.3, 2)  # the coins
    s.box((-37, 67.5, 55), (-31, 68.6, 61), "gap", 0.2)
    s.box((-26, 67.5, 56), (-19, 69.4, 60), "steel", 0.4, 2)
    s.box((12, 66.6, 52), (52, 67.4, 62), "gap", 0.3)  # where the balls come out
    cloth = Look("#12513a", 0.95, vary=0.07, weave=0.25, dirt=0.3, smudge=0.05)
    return s, {"cloth": cloth, "cushion": Look("#0f4632", 0.95, vary=0.06, weave=0.25, dirt=0.3), "wood": dark_wood(tex), "leather": Look("#1b1411", 0.55, wear=0.4, wear_colour="#4a3526"), "gap": GAP, "pearl": Look("#c9c3b2", 0.3), "steel": CHROME}, (2048, 1024)


BALLS = [(0.80, 0.78, 0.70), (0.62, 0.36, 0.02), (0.02, 0.05, 0.28), (0.45, 0.02, 0.015), (0.10, 0.02, 0.16), (0.60, 0.13, 0.01), (0.01, 0.14, 0.06), (0.20, 0.015, 0.012), (0.012, 0.012, 0.014)]


def pool_balls(tex):
    """Nine balls as they lie when a table tips: close together in a corner, which is at (0, 0) towards -x and -y."""
    s, r, R = Shape(1302), random.Random(4), 2.86
    spots = [(0, 0), (1, 0), (0, 1), (2, 0), (1, 1), (0, 2), (3.1, 0.1), (2.2, 1.5), (4.6, 1.3)]
    for n, (a, b) in enumerate(spots):
        x, y = R + a * 2 * R * 1.01, R + b * 2 * R * 1.01
        striped = n in (3, 5, 7)
        c = BALLS[n]
        rings = [(R * math.sin(math.pi * k / 12), R - R * math.cos(math.pi * k / 12)) for k in range(13)]
        rings[0], rings[-1] = (0, 0.0), (0, 2 * R)
        turn = r.uniform(0, 180)
        for lo, hi, tint in ((0, 3, c), (3, 9, c), (9, 12, c)) if not striped else ((0, 4, BALLS[0]), (4, 8, c), (8, 12, BALLS[0])):
            first = marks(s)
            s.lathe((0, 0, -R), rings[lo : hi + 1], "ball", 20, tint=tint)
            turned(s, first, x, y, R, turn, r.uniform(-1, 1) + 50 * striped)
    return s, {"ball": Look("#ffffff", 0.08, vary=0.02, dirt=0.05, smudge=0.12)}, (256, 256)


def _cue(s, x, y, z, long=145):
    s.lathe((x, y, z), [(0, 0), (1.35, 0.05), (1.45, 0.8), (1.42, 30), (1.25, 44)], "butt", 12)
    s.lathe((x, y, z), [(1.27, 44), (1.27, 45.4)], "pearl", 12)
    s.lathe((x, y, z), [(1.24, 45.4), (0.95, 88), (0.66, long - 3)], "maple", 12)
    s.lathe((x, y, z), [(0.67, long - 3), (0.66, long - 1.2)], "pearl", 12)
    s.lathe((x, y, z), [(0.64, long - 1.2), (0.6, long - 0.2), (0, long)], "chalk", 12)


def cue_rack(tex):
    """Six places at a wall, four cues still in them. 62 wide, from 75 below its middle to 75 above."""
    s = Shape(1303)
    s.box((-31, 0, -75), (31, 1.8, 75), "wood", 0.5, 2)
    s.box((-31, 1.6, -75), (31, 11, -70.5), "wood", 0.5, 2, grain="x")
    s.box((-31, 1.6, 44), (31, 8, 47), "wood", 0.4, 2, grain="x")
    for n in range(6):
        x = -25 + n * 10
        s.lathe((x, 6.2, -70.5), [(2.2, 0), (2.2, 0.5), (1.6, 0.6), (1.6, 0.1), (0, 0.1)], "gap", 14)
        s.pipe([(x - 1.9, 7.6, 45.5), (x - 1.9, 10.4, 45.5), (x + 1.9, 10.4, 45.5), (x + 1.9, 7.6, 45.5)], 0.32, "steel", 8)
        if n not in (2, 5):
            _cue(s, x, 8.4 - 0.5, -70.3)
    for x in (12, 20):  # chalk on the board
        s.box((x, 5, 47), (x + 2.2, 7.2, 49.2), "chalk", 0.2)



    return s, {"wood": dark_wood(tex), "maple": Look("#b48a55", 0.28, vary=0.08, dirt=0.2), "butt": Look("#20130d", 0.2, vary=0.1), "pearl": Look("#c9c3b2", 0.3), "chalk": Look("#2a5d80", 0.95), "steel": BRASS, "gap": GAP}, (512, 1024)


def cue(tex):
    """One cue, flat on the floor along x, 145 long, thick end at -x."""
    s = Shape(1304)
    _cue(s, 0, 0, 0)
    from kitchen_shapes import swing
    swing(s, {}, 90, (0, 0, 0), "Y")
    for parts in s.parts.values():
        for o in parts:
            o.data.transform(__import__("mathutils").Matrix.Translation((0.725, 0, 0.0145)))
    return s, {"maple": Look("#b48a55", 0.28, vary=0.08, dirt=0.2), "butt": Look("#20130d", 0.2, vary=0.1), "pearl": Look("#c9c3b2", 0.3), "chalk": Look("#2a5d80", 0.95)}, (512, 256)


# ---------------------------------------------------------------- machines for a coin


def _songs():
    """The cards behind the pane of the jukebox: two songs on each, all of them made up."""
    q, d = drawing(820, 700, "#17100c")
    a = ["Slow Lift", "Tram 9", "Amber Rain", "Corner Light", "My Other Coat", "Halfway Down", "Last Round", "Paper Moonlight", "Cold Tiles", "Ferry Town", "Salt & Sugar", "Knock Twice", "Blue Kitchen", "No Umbrella", "Ten Past Two", "Glass Garden", "Old Elevator", "Tuesday Shoes", "Quiet, Please", "Rooftop Dogs", "Borrowed Car", "Hold the Door", "Lemon Street", "Window Seat"]
    b = ["The Landings", "Mira Kohl", "Dust & Daughters", "Nils Oberg Trio", "Velvet Pigeons", "Ada Moreau"]
    f, g = font(27), font(22, "Regular")
    for k in range(12):
        x, y = 34 + k % 3 * 530, 30 + k // 3 * 340
        d.rounded_rectangle((x, y, x + 500, y + 300), 10, fill="#e7dcc0")
        d.rectangle((x, y + 118, x + 500, y + 182), fill=("#a32920", "#1f5a68", "#b9791b")[k % 3])
        d.text((x + 250, y + 60), a[k * 2], font=font(46), fill="#221a14", anchor="mm")
        d.text((x + 250, y + 150), b[(k * 5) % 6], font=font(38), fill="#f2ead6", anchor="mm")
        d.text((x + 250, y + 240), a[k * 2 + 1], font=font(46), fill="#221a14", anchor="mm")
        d.text((x + 30, y + 60), f"{'ABCDEFGHJKLM'[k]}1", font=g, fill="#8a2a20", anchor="lm")
        d.text((x + 30, y + 240), f"{'ABCDEFGHJKLM'[k]}2", font=g, fill="#8a2a20", anchor="lm")
    return done(q)


def jukebox(tex):
    """92 wide, 150 high, 62 deep, with a round top. It still plays."""
    s = Shape(1305)
    image, band = lit(_songs(), ("#ff8a22", "#ff3a4c", "#ffd27a", "#2ac3ff"))

    def arch(r, foot, n=20):
        return [(r, foot)] + [(r * math.cos(math.pi * k / n), 104 + r * math.sin(math.pi * k / n)) for k in range(n + 1)] + [(-r, foot)]

    s.profile(arch(46, 9), 0, 50, "wood", "y", 1.2, 3)
    s.box((-44, 2, 0), (44, 52, 10), "black", 0.6, 2)
    s.profile(arch(37, 12), 49.8, 55, "wood", "y", 0.8, 2)
    for r, n, y in ((42.6, 0, 52.4), (39.2, 1, 54.0)):  # tubes of light round it
        s.pipe([(x, y, z) for x, z in arch(r, 14, 26)], 1.5 if n == 0 else 1.1, "x", 12, node="Glow", fit=band(n))
    for r in (46.2, 40.9, 37.4):
        s.pipe([(x, 51.6 if r > 46 else 54.6, z) for x, z in arch(r, 12, 26)], 0.55, "chrome", 8)
    s.box((-31, 54.6, 72), (31, 55.6, 118), "black", 0.4, 2)
    s.box((-29.5, 55.5, 73.5), (29.5, 55.7, 116.5), "x", 0, node="Glow", skip="-y", fit=shown(-29.5, 29.5, 73.5, 116.5))
    s.box((-31, 56.6, 72), (31, 57.0, 118), "x", 0, node="Glass")
    s.profile([(12 * math.cos(math.pi * k / 12), 121 + 12 * math.sin(math.pi * k / 12)) for k in range(13)], 54.6, 55.8, "x", "y", 0, node="Glow", fit=band(2))
    s.profile([(55, 60), (63, 60), (64, 62), (57, 71), (55, 71)], -34, 34, "chrome", "x", 0.4, 2)  # keys on a sloping ledge
    for k in range(14):
        s.box((-31 + k * 4.5, 58.6, 65.6), (-28 + k * 4.5, 61.8, 67.4), "key" if k % 5 else "red", 0.25, turn=("x", -52, (0, 60.2, 66)))
    for k in range(17):  # bars before the speaker
        x = -30 + k * 3.75
        s.rod((x, 56, 15), (x, 56, 56), 0.7, "brass", 8, 0)
    s.box((-33, 54.9, 14), (33, 55.3, 57), "speaker", 0)
    for z in (14, 57):
        s.box((-34, 55, z - 1), (34, 57.4, z + 1), "chrome", 0.4, 2)
    s.box((35.6, 48, 78), (43, 56.2, 92), "chrome", 0.5, 2)
    s.box((38, 56, 81), (40.4, 56.6, 89), "gap", 0.1)
    s.pictures = {"Glow": {"color": image, "emissive": image}}
    return s, {"wood": dark_wood(tex, "#d8b8a4", 0.18, wear=0.12), "black": BLACK, "chrome": CHROME, "brass": BRASS, "key": Look("#d8d2c0", 0.3), "red": Look("#8c1a14", 0.3), "speaker": Look("#3a1512", 0.95, weave=0.4), "gap": GAP, "x": BLACK}, (1024, 1024)


def _night(w, h, seed, title):
    """A town at night for the glass of a machine: a moon, roofs, a tram, and its name."""
    from PIL import Image

    r = random.Random(seed)
    q, d = drawing(w, h, "#130a2c")
    W, H = w * 2, h * 2
    for y in range(H):
        t = y / H
        d.line((0, y, W, y), fill=(int(20 + 190 * t * t), int(10 + 50 * t), int(60 + 50 * (1 - abs(t - 0.5) * 2))))
    m = H * 0.2
    d.ellipse((W * 0.76 - m, H * 0.30, W * 0.76 + m, H * 0.30 + 2 * m), fill="#ffcf6b")
    for layer, colour in enumerate(("#4a1f52", "#2a1440", "#0f0a20")):
        x = -20
        while x < W:
            b, high = r.randint(60, 170), r.uniform(0.18, 0.42) * H * (1.15 - 0.22 * layer)
            d.rectangle((x, H - high - (2 - layer) * H * 0.08, x + b, H), fill=colour)
            for k in range(int(b * high / 5000)):
                a, c = x + r.randint(8, b - 16), H - r.randint(20, int(high))
                d.rectangle((a, c, a + 9, c + 13), fill=r.choice(("#ffb84a", "#ff7a3a", "#7fe0ff")))
            x += b + r.randint(0, 14)
    d.rounded_rectangle((W * 0.08, H * 0.70, W * 0.52, H * 0.90), 24, fill="#d8342c")
    d.rectangle((W * 0.10, H * 0.735, W * 0.50, H * 0.80), fill="#ffe9a8")
    for k in range(7):
        d.rectangle((W * (0.10 + k * 0.0667), H * 0.73, W * (0.106 + k * 0.0667), H * 0.805), fill="#d8342c")
    if title:
        f = font(int(H * 0.2), "Black")
        for off, colour in ((9, "#2b0b1e"), (0, "#ffe14d")):
            d.text((W * 0.5 + off, H * 0.17 + off), title, font=f, fill=colour, anchor="mm", stroke_width=6, stroke_fill="#c21d57" if not off else colour)
    return done(q)


def _field(w=520, h=900):
    """What lies under the glass of a pinball table: lanes, rings and arrows."""
    q, d = drawing(w, h, "#1b2050")
    W, H = w * 2, h * 2
    for k, c in enumerate(("#c23a2a", "#e08a1e", "#f2d14a", "#2a8f9e")):
        d.pieslice((W * 0.5 - 760 + k * 150, H * 0.5 - 760 + k * 150, W * 0.5 + 760 - k * 150, H * 0.5 + 760 - k * 150), 200, 340, fill=c)
    for x, y, r in ((0.32, 0.25, 92), (0.62, 0.2, 92), (0.5, 0.36, 92)):
        for a, c in ((r, "#f4efe0"), (r * 0.78, "#c21d2f"), (r * 0.5, "#f4efe0"), (r * 0.3, "#1b2050")):
            d.ellipse((W * x - a, H * y - a, W * x + a, H * y + a), fill=c)
    for k in range(9):
        x, y = W * (0.2 + 0.075 * k), H * (0.58 + 0.03 * abs(k - 4))
        d.polygon([(x, y - 46), (x + 28, y + 26), (x - 28, y + 26)], fill="#ffe14d" if k % 2 else "#ff6a3a")
    for x0, x1, x2 in ((0.12, 0.12, 0.34), (0.88, 0.88, 0.66)):
        d.polygon([(W * x0, H * 0.72), (W * x1, H * 0.86), (W * x2, H * 0.92), (W * x2, H * 0.90)], fill="#c21d2f")
    d.text((W * 0.5, H * 0.75), "SHOOT AGAIN", font=font(62), fill="#f4efe0", anchor="mm")
    d.rectangle((0, H * 0.95, W, H), fill="#0c0e22")
    return done(q)


def pinball(tex):
    """72 wide, 138 deep, 192 high. The back stands at y = 0, one plays from +y. On its glass a tram at night."""
    from PIL import Image

    s = Shape(1306)
    both = Image.new("RGB", (900, 1024))
    both.paste(_night(900, 512, 6, "NIGHT TRAM").resize((900, 512)), (0, 0))
    both.paste(_field().resize((900, 512)), (0, 512))
    image, band = lit(both, ("#ffefc8", "#ff4a30", "#36c8ff", "#ffd04a"))
    side = [(4, 58), (134, 48), (134, 84), (4, 104)]  # (y, z)
    for x0, x1 in ((-29, -26.6), (26.6, 29)):
        s.profile(side, x0, x1, "side", "x", 0.4, 2, fit=(1, 4, 134, 2, 48, 104))
    s.box((-27, 131.6, 48), (27, 134, 84), "body", 0.4, 2)
    s.box((-27, 4, 58), (27, 6, 104), "body", 0.3)
    s.profile([(4, 57), (134, 47), (134, 48.6), (4, 58.6)], -28.6, 28.6, "body", "x", 0.2)
    tilt = lambda y: 98.5 - (y - 8) * 20 / 124  # the glass
    s.grid([[(x, y, tilt(y) - 6) for x in (-26.6, 26.6)] for y in (8, 131.6)], "x", node="Glow", fit=(0, -26.6, -26.6 + 53.2 / SPLIT, 1, 131.6 - 0, 131.6 - 247.2))
    for x in (-27.6, 27.6):
        s.profile([(6, 103.4), (6, 105.2), (135, 85.4), (135, 83.6)], x - 1.7, x + 1.7, "chrome", "x", 0.3, 2)
    s.box((-29.4, 131, 82), (29.4, 136, 86.6), "chrome", 0.8, 3)
    s.grid([[(x, y, tilt(y) + 1.6) for x in (-26.6, 26.6)] for y in (8, 131.6)], "x", node="Glass")
    for x, y, r in ((-9.4, 39, 4.2), (6.4, 33, 4.2), (0, 52, 4.2)):  # bumpers
        z = tilt(y) - 6
        s.lathe((x, y, z), [(r * 0.7, 0), (r * 0.7, 3.4), (r, 3.8), (r, 4.6), (0, 5.2)], "x", 16, node="Glow", fit=band(0))
    for x, k in ((-7.6, 1), (7.6, -1)):  # flippers
        z = tilt(119) - 5
        s.box((x - 0.9, 118, z), (x + k * 6.6, 120, z + 1.6), "red", 0.6, 3, turn=("z", k * 22, (x, 119, z)))
    for y, z in ((12, 58), (128, 48.5)):
        for x in (-28.6, 28.6):
            s.box((x - 1.6, y - 1.6, 2), (x + 1.6, y + 1.6, z + 20), "chrome", 0.3, turn=("x", -4 if y > 50 else 4, (x, y, z)))
            s.lathe((x, y + (-3.4 if y < 50 else 3.0), 0), [(0, 0), (2.6, 0), (2.4, 1.2), (0.8, 1.8), (0.8, 3.4)], "steel", 14)
    s.box((-36, 1, 104), (36, 27, 192), "body", 1.0, 3)  # the head
    s.box((-33.4, 26.8, 122), (33.4, 27.4, 188), "black", 0.4, 2)
    s.box((-32.4, 27.3, 123), (32.4, 27.5, 187), "x", 0, node="Glow", skip="-y", fit=(0, -32.4, -32.4 + 64.8 / SPLIT, 2, 123 - 64, 187))
    s.box((-33, 27.7, 122.4), (33, 28.0, 187.6), "x", 0, node="Glass")
    s.box((-33.4, 26.8, 107), (33.4, 27.6, 119), "black", 0.4, 2)
    for k in range(4):  # figures
        s.box((-29 + k * 15.4, 27.5, 110), (-17 + k * 15.4, 27.7, 116.4), "x", 0, node="Glow", fit=band(1))
    s.box((-18, 133.8, 52), (18, 134.8, 78), "steel", 0.4, 2)  # the door of the coins
    for x in (-8, 8):
        s.box((x - 3.6, 134.6, 62), (x + 3.6, 135.4, 74), "black", 0.4, 2)
        s.box((x - 1.6, 135.2, 66), (x + 1.6, 135.5, 72), "x", 0, node="Glow", fit=band(3))
    s.lathe((23.5, 134, 76), [(1.6, 0), (1.6, 3), (0.8, 3.2), (0.8, 7), (2.0, 7.4), (2.0, 9.6), (0, 10)], "chrome", 14, "y")
    for x, k in ((-29, -1), (29, 1)):
        s.lathe((x, 122, 78), [(1.6, 0), (1.5, k * 1.0), (0, k * 1.2)], "red", 14, "x")
    s.pictures = {"Glow": {"color": image, "emissive": image}}
    paint = _night(900, 420, 9, None)
    return s, {"side": Look("#c8c8c8", 0.35, picture=art("bar_pinball_side", paint), dirt=0.35, smudge=0.2, wear=0.2, wear_colour="#3a2c22"), "body": coat("#16101f", 0.35, scratch=0.25, grime=0.1), "chrome": CHROME, "steel": STEEL, "black": BLACK, "red": Look("#a01c18", 0.3), "x": BLACK}, (1024, 1024)


# ---------------------------------------------------------------- the stage


def piano(tex):
    """150 wide, 62 deep, 124 high, the back at y = 0. The lid is up and the sheets are still there."""
    s = Shape(1307)
    for x0, x1 in ((-75, -71), (71, 75)):
        s.box((x0, 1, 4), (x1, 34, 118), "lacquer", 0.6, 3)
        s.box((x0, 33, 58), (x1, 62, 74), "lacquer", 1.4, 4)
        s.box((x0 + 0.2, 33, 0), (x1 - 0.2, 58, 6), "lacquer", 0.8, 3)
        s.loft([[(x, y, z) for x, y in oblong((x0 + x1) / 2 - w, (x0 + x1) / 2 + w, 54 - w, 54 + w, w * 0.8, 3)] for z, w in ((6, 1.8), (14, 1.9), (30, 2.4), (48, 1.9), (58.4, 2.0))], "lacquer")
    s.box((-71.2, 1, 6), (71.2, 3, 118), "back", 0.2)
    s.box((-71.2, 28, 9), (71.2, 30, 59), "lacquer", 0.4, 2, grain="x")
    s.box((-71.2, 3, 4), (71.2, 32, 9), "lacquer", 0.4, 2, grain="x")
    s.box((-71.2, 3, 58), (71.2, 60.5, 63), "lacquer", 0.5, 2, grain="x")
    s.box((-76, 0, 118), (76, 36, 121.4), "lacquer", 1.0, 4, grain="x")
    s.profile([(27, 76), (32, 76), (27, 117.8), (22, 117.8)], -71.2, 71.2, "lacquer", "x", 0.4, 2, grain="x")
    s.profile([(29.8, 78), (33.4, 78), (32.4, 80), (30.0, 80)], -50, 50, "lacquer", "x", 0.3, 2, grain="x")
    s.box((-71.2, 32, 73.6), (71.2, 33.6, 97), "lacquer", 0.4, 2, grain="x", turn=("x", 6, (0, 33, 74)))  # the lid over the keys, up
    s.box((-71, 34, 63), (-61.6, 58, 68.6), "lacquer", 0.4, 2)
    s.box((61.6, 34, 63), (71, 58, 68.6), "lacquer", 0.4, 2)
    s.box((-61.6, 34, 65.6), (61.6, 34.8, 72), "felt", 0)
    n, wide = 52, 123.0 / 52
    for k in range(n):
        x = -61.5 + k * wide
        down = 0.7 if k in (18, 22, 31) else 0
        s.box((x + 0.04, 35, 65), (x + wide - 0.04, 57, 68 - down), "ivory", 0.12, tint=(1, 0.97 + 0.03 * (k % 3) / 2, 0.93 + 0.05 * (k % 4) / 3))
        if k % 7 in (0, 2, 3, 5, 6) and k < n - 1:
            s.box((x + wide - 0.65, 35, 67.6), (x + wide + 0.65, 49, 69.4), "ebony", 0.25, 2, taper=(0.75, 0.96))
    for x in (-8, 0, 8):
        s.profile([(28, 4.6), (47, 4.0), (48, 4.6), (47, 5.4), (28, 6.0)], x - 1.6, x + 1.6, "brass", "x", 0.4, 3)
    for k, x in enumerate((-22, 0.4)):
        s.grid([[(x + 21.5 * i / 6, 34.0 - 5.0 * j / 5 + 0.9 + 0.7 * math.sin(math.pi * i / 6), 80.2 + 28.5 * j / 5) for i in range(7)] for j in range(6)], f"sheet{k}", fit=(0, x, x + 21.5, 2, 80.2, 108.7))
    looks = {"lacquer": dark_wood(tex, "#ad8f80", 0.16, wear=0.18, scratch=0.35), "back": Look("#4a382a", 0.8, vary=0.15), "felt": Look("#5a1014", 0.98), "ivory": Look("#d9d4c4", 0.25, dirt=0.35), "ebony": Look("#0b0b0c", 0.3), "brass": BRASS}
    r = random.Random(8)
    for k in range(2):
        q, d = drawing(430, 570, "#d6d0bf")
        d.text((430, 70), ("Slow Lift", "- 2 -")[k], font=font(50, "Regular"), fill="#1c1a18", anchor="mm")
        for row in range(8):
            y = 150 + row * 120
            for l in range(5):
                d.line((50, y + l * 12, 810, y + l * 12), fill="#3a3733", width=2)
            for bar in range(5):
                d.line((50 + bar * 190, y, 50 + bar * 190, y + 48), fill="#3a3733", width=3)
            x = 80
            while x < 790:
                h = y + r.randint(-1, 5) * 12
                d.ellipse((x, h - 8, x + 20, h + 7), fill="#1c1a18")
                d.line((x + 19, h, x + 19, h - 44), fill="#1c1a18", width=4)
                x += r.choice((30, 30, 46, 62))
        looks[f"sheet{k}"] = Look("#ffffff", 0.9, picture=art(f"bar_sheet{k}", done(q)))
    return s, looks, (1024, 1024)


def _grille(s, x0, x1, z0, z1, y):
    s.box((x0, y - 0.5, z0), (x1, y + 0.5, z1), "grille", 0.5, 2)


def speaker_stack(tex):
    """A stage speaker on its bass box: 62 wide, 62 deep, 168 high, the back at y = 0."""
    s = Shape(1308)
    s.box((-31, 2, 3), (31, 62, 78), "body", 1.0, 3)
    _grille(s, -29, 29, 6, 75, 62)
    s.box((-23, 8, 79), (23, 50, 167), "body", 1.0, 3)
    _grille(s, -21, 21, 82, 164, 50)
    for x, zz in ((31, 46), (-31, 46), (23, 128), (-23, 128)):
        k = 1 if x > 0 else -1
        s.box((min(x, x + k * 0.5), 24, zz - 6), (max(x, x + k * 0.5), 40, zz + 6), "gap", 0.3, 2)
        s.pipe([(x + k * 0.4, 26, zz + 3), (x + k * 1.8, 27, zz + 3), (x + k * 1.8, 37, zz + 3), (x + k * 0.4, 38, zz + 3)], 0.8, "rubber", 8)
    for x in (-25, 25):
        for y in (8, 56):
            s.lathe((x, y, 0), [(0, 0), (2.4, 0), (2.4, 3.2)], "rubber", 14)
    for x in (-19, 19):
        for y in (12, 46):
            s.lathe((x, y, 77.8), [(1.8, 0), (1.8, 1.4)], "rubber", 12)
    for (x0, x1, y0, y1, z0, z1) in ((-31, 31, 2, 62, 3, 78), (-23, 23, 8, 50, 79, 167)):
        for x in (x0, x1):
            for y in (y0, y1):
                for z in (z0, z1):
                    s.lathe((x + (1.6 if x == x0 else -1.6), y + (1.6 if y == y0 else -1.6), z + (1.6 if z == z0 else -1.6)), [(0, -2.6), (1.9, -1.9), (2.6, 0), (1.9, 1.9), (0, 2.6)], "steel", 10)
    q, d = drawing(256, 256, "#1c1d1f")
    for i in range(0, 520, 16):
        for j in range(0, 520, 16):
            d.ellipse((i + (j // 16 % 2) * 8, j, i + 10 + (j // 16 % 2) * 8, j + 10), fill="#050506")
    grille = Look("#ffffff", 0.5, 0.3, picture=art("bar_grille", done(q)), picture_cm=9, dirt=0.5, wear=0.15, wear_colour="#6a6a6a")
    return s, {"body": Look("#131314", 0.75, grit=0.5, grit_size=0.3, dirt=0.4, wear=0.25, wear_colour="#5a4a3a"), "grille": grille, "rubber": RUBBER, "steel": ZINC_, "gap": GAP}, (1024, 1024)


ZINC_ = Look("#7f8385", 0.4, 0.9, vary=0.1, dirt=0.4)


def _microphone(s, first_at, way):
    """At a point, looking along a direction (x, y, z)."""
    a = np.array(first_at, float)
    d = np.array(way, float) / np.linalg.norm(way)
    p = lambda t: tuple(a + d * t)
    s.pipe([p(0), p(4), p(15)], [0.9, 1.2, 1.5], "black", 14)
    s.pipe([p(15), p(15.8)], [2.0, 2.2], "steel", 16)
    s.pipe([p(15.6), p(17), p(19), p(20.6), p(21.2)], [2.2, 2.6, 2.5, 1.6, 0.4], "mesh", 16)


def mic_stand(tex):
    """A stand with an arm, 158 high, the microphone towards +y."""
    s = Shape(1309)
    s.lathe((0, 0, 0), [(0, 0), (13.5, 0), (13.8, 0.8), (13.0, 1.8), (3.2, 3.0), (1.5, 4.0), (1.5, 6)], "iron", 32)
    s.rod((0, 0, 4), (0, 0, 88), 1.05, "steel", 14)
    s.rod((0, 0, 84), (0, 0, 92), 1.7, "black", 14, 0.4)
    s.rod((0, 0, 90), (0, 0, 136), 0.75, "steel", 12)
    s.rod((-2.4, 0, 136.5), (2.4, 0, 136.5), 1.7, "black", 14, 0.3)
    s.rod((0, -26, 128), (0, 34, 149.6), 0.7, "steel", 12)
    s.rod((0, -30, 126.6), (0, -24, 128.8), 1.7, "black", 14, 0.4)
    _microphone(s, (0, 33, 149.3), (0, 1, 0.16))
    s.pipe(bent([(0, 33, 149.4), (1, 22, 142), (2.2, 6, 134), (1.8, 1.4, 120), (1.6, 0.8, 60), (2, 1.5, 12), (6, 7, 2), (14, 12, 0.5), (22, 6, 0.4), (28, 14, 0.4)], 5), 0.33, "rubber", 8)
    return s, {"iron": IRON, "steel": CHROME, "black": BLACK, "rubber": RUBBER, "mesh": Look("#8c8f91", 0.45, 0.8, grit=0.8, grit_size=0.25, dirt=0.4)}, (512, 1024)


def _drum(s, r, long, shell="shell", sides=36):
    """A drum along z from 0: shell, two heads, hoops and lugs."""
    s.lathe((0, 0, 0), [(r, 1.5), (r, long - 1.5)], shell, sides)
    for z, k in ((0, 1), (long, -1)):
        s.lathe((0, 0, 0), [(r + 0.2, z + k * 2.6), (r + 1.3, z + k * 2.4), (r + 1.3, z - k * 0.4), (r + 0.3, z - k * 0.4), (r + 0.1, z + k * 0.6)], "chrome", sides)
        s.lathe((0, 0, 0), [(r + 0.2, z + k * 0.6), (r * 0.5, z + k * 0.62), (0, z + k * 0.6)], "head", sides)
    for n in range(8):
        a = 2 * math.pi * n / 8
        x, y = (r + 1.5) * math.cos(a), (r + 1.5) * math.sin(a)
        s.rod((x, y, 1), (x, y, long - 1), 0.33, "chrome", 6, 0)
        for z in (long * 0.3, long * 0.7):
            s.rod((x, y, z - 1.8), (x, y, z + 1.8), 0.95, "chrome", 8, 0.2)


def drums_fallen(tex):
    """A drum kit that rolled down and was stopped, 190 along x, 110 deep. The wall that stopped it is at y = 0."""
    s = Shape(1310)
    # the bass drum on its round side, the others where they came to lie
    first = marks(s)
    _drum(s, 28, 42)
    turned(s, first, -30, 48, 29.4, 24, 90)
    first = marks(s)
    _drum(s, 16.5, 15, "steel")
    turned(s, first, 38, 40, 18, -10, 74)
    first = marks(s)
    _drum(s, 15.5, 26)
    turned(s, first, 44, 88, 1.4, 60, 0)
    first = marks(s)
    _drum(s, 20.5, 38)
    turned(s, first, 78, 54, 22, -52, 90)
    bronze = [(0, 1.6), (4, 1.4), (4.6, 0.5), (12, 0.35), (23, -0.9), (23.05, -0.75), (12, 0.5), (4.6, 0.7), (4, 1.6), (0, 1.8)]
    for x, y, z, turn, tip, k in ((-72, 74, 1.2, 0, 2, 1.0), (4, 18, 23, 20, 76, 0.86), (86, 98, 3, 70, 8, 0.72)):
        first = marks(s)
        s.lathe((0, 0, 0), [(r * k, h * k) for r, h in bronze], "bronze", 40)
        turned(s, first, x, y, z, turn, tip)
    for (a, b, w) in (((-94, 92, 2), (-22, 104, 3), 1.1), ((-22, 104, 3), (4, 86, 2), 0.9), ((-22, 104, 3), (0, 118, 1.6), 0.9), ((-22, 104, 3), (-4, 104, 8), 0.9), ((56, 14, 2), (86, 20, 58), 1.1), ((-88, 22, 2), (-60, 12, 34), 1.0)):
        s.rod(a, b, w, "chrome", 10, 0.2)
    for x, y, a in ((12, 98, 20), (20, 104, -14)):
        c, q = math.cos(math.radians(a)) * 20, math.sin(math.radians(a)) * 20
        s.rod((x - c, y - q, 0.9), (x + c, y + q, 0.8), 0.72, "stick", 8, 0.2)
    shell = Look("#7a1216", 0.18, vary=0.12, grit=0.1, dirt=0.25, smudge=0.15)
    return s, {"shell": shell, "chrome": CHROME, "steel": STEEL, "head": Look("#cfcabb", 0.6, vary=0.06, dirt=0.5), "bronze": Look("#a57a30", 0.3, 1.0, vary=0.12, scratch=0.5, smudge=0.4), "stick": Look("#b98f5a", 0.5, vary=0.1)}, (1024, 1024)


def guitar(tex):
    """An acoustic guitar on its back on the floor, 102 long along x, the neck towards +x. One string is gone."""
    s = Shape(1311)
    outline = []
    for k in range(48):
        t = 2 * math.pi * k / 48
        x = 24.5 * math.cos(t)
        u = (x + 24.5) / 49
        half = 19.6 * math.sqrt(max(0.0, 1 - ((u - 0.33) / 0.335) ** 2)) if u < 0.33 else None
        lower = 19.6 * math.exp(-(((u - 0.32) / 0.30) ** 2)) + 13.8 * math.exp(-(((u - 0.82) / 0.20) ** 2)) - 1.6
        end = math.sqrt(max(0.0, 1 - (2 * u - 1) ** 8))
        outline.append((x - 26, (1 if math.sin(t) >= 0 else -1) * (lower * end if abs(math.sin(t)) > 1e-6 else 0)))
    s.profile(outline, 0.2, 10.0, "side", "z", 0.4, 2)
    s.profile([(x * 0.996 - 0.1, y * 0.985) for x, y in outline], 9.6, 10.35, "top", "z", 0.1, 1, grain="x")
    s.lathe((-15.5, 0, 10.36), [(6.6, 0), (6.6, 0.06), (5.2, 0.06)], "ring", 32)
    s.lathe((-15.5, 0, 10.4), [(5.1, 0), (0, 0.01)], "gap", 28)
    s.box((-41, -8, 10.3), (-38, 8, 11.2), "neck", 0.3, 2)
    s.box((-39.2, -4, 11.1), (-38.9, 4, 11.6), "bone", 0.05)
    s.box((-10, -2.8, 10.3), (31, 2.8, 11.0), "neck", 0.15)
    s.loft([[(x, y * w, z) for y, z in ((-1, 10.4), (-0.8, 8.9), (0, 8.2 if x < 32 else 8.6), (0.8, 8.9), (1, 10.4))] for x, w in ((-2, 2.8), (31, 2.2))], "side")
    s.profile([(31, -2.2), (34, -3.6), (47.5, -4.2), (48.6, 0), (47.5, 4.2), (34, 3.6), (31, 2.2)], 8.2, 10.2, "neck", "z", 0.3, 2)
    for k in range(3):
        for y, q in ((-4.0, -1), (4.0, 1)):
            s.rod((36.4 + k * 4, y, 9.2), (36.4 + k * 4, y + q * 3.4, 9.2), 0.3, "steel", 6, 0)
            s.box((35.4 + k * 4, min(y + q * 2.8, y + q * 4.6), 8.4), (37.4 + k * 4, max(y + q * 2.8, y + q * 4.6), 10.0), "steel", 0.3, 2)
    for k in range(14):
        x = 31 - 36.0 * (1 - 0.5 ** ((k + 1) / 12)) * 1.1
        s.box((x - 0.12, -2.7, 11.0), (x + 0.12, 2.7, 11.15), "steel", 0)
    for k in range(6):
        y = -2.0 + 0.8 * k
        if k != 4:
            s.rod((-39, y * 1.5, 11.6), (31.4, y * 0.9, 11.3), 0.05, "steel", 4, 0)
    s.pipe(bent([(-39, 1.8, 11.6), (-28, 9, 13), (-20, 19, 9), (-8, 21, 1.2), (4, 27, 0.4)], 4), 0.06, "steel", 4)
    wood = lambda tone, rough: stuff(tex["wood"], 90, tone, rough, across=True, scratch=0.3, wear=0.1, wear_colour="#c9a06a")
    return s, {"top": Look("#b9813f", 0.22, vary=0.1, scratch=0.4, dirt=0.2), "side": wood("#c98f66", 0.22), "neck": wood("#6b5148", 0.4), "ring": Look("#22140d", 0.4), "gap": GAP, "bone": Look("#d2c9ae", 0.4), "steel": CHROME}, (1024, 512)


# ---------------------------------------------------------------- light and glitter


def mirror_ball(tex):
    """A ball of small mirrors, 40 across, on a cable from the ceiling (z = 0). Its middle is 62 below."""
    from PIL import Image

    s = Shape(1312)
    s.lathe((0, 0, 0), [(4.5, 0), (4.5, -2), (1.2, -3)], "black", 18)
    s.rod((0, 0, -2), (0, 0, -43), 0.35, "steel", 8, 0)
    s.lathe((0, 0, -42), [(0, 1), (2.6, 0.6), (3.4, -0.6), (3.4, -1.4)], "steel", 16)
    n = 26
    ball = [(0, 20)] + [(20 * math.sin(math.pi * k / n), 20 * math.cos(math.pi * k / n)) for k in range(1, n)] + [(0, -20)]
    s.lathe((0, 0, -62), ball, "mirror", 36, smooth=False, fine=1.4)  # closed, so that its outside is known
    r = np.random.default_rng(3)
    tiles = (150 + 105 * r.random((32, 32)) ** 1.5).astype(np.uint8)
    pic = Image.fromarray(tiles).resize((512, 512), Image.NEAREST).convert("RGB")
    return s, {"mirror": Look("#ffffff", 0.06, 1.0, picture=art("bar_mirror", pic), picture_cm=64, dirt=0.05, smudge=0.05), "steel": STEEL, "black": BLACK}, (512, 512)


def lights_string(tex):
    """Bulbs on a cable between two hooks 400 apart at z = 0; it hangs down 34 in the middle."""
    s = Shape(1313)
    low = lambda x: -34 * (1 - (x / 200) ** 2)
    s.pipe([(x, 0, low(x)) for x in np.linspace(-200, 200, 41)], 0.42, "cable", 8)
    for x in (-200, 200):
        s.pipe([(x, 0, 3), (x, 0, 0.6), (x + 0.8, 0, -0.5), (x + 1.6, 0, 0.4)], 0.22, "steel", 6)
    for k in range(11):
        x = -180 + k * 36
        z = low(x)
        s.lathe((x, 0, z), [(0, 0.4), (0.9, 0.2), (1.5, -1.0), (1.6, -4.2), (1.4, -4.8)], "cable", 12)
        s.lathe((x, 0, z), [(1.3, -4.6), (1.9, -6.0), (2.9, -8.6), (2.9, -10.2), (2.0, -12.0), (0, -12.6)], "x", 14, node="Glow")
    return s, {"cable": Look("#141414", 0.7, dirt=0.3), "steel": STEEL, "x": BLACK}, (512, 256)


# ---------------------------------------------------------------- tables, drink and paper


def table_high(tex):
    """A round table to stand at, 64 across, 108 high."""
    s = Shape(1314)
    s.lathe((0, 0, 0), [(0, 103.6), (31, 103.6), (32, 104.4), (32, 107), (31.4, 108), (0, 108.05)], "wood", 40, grain="x")
    s.lathe((0, 0, 0), [(0, 0), (22, 0), (22.4, 0.8), (21.6, 1.6), (7, 3.2), (4.2, 5.0), (3.6, 8)], "iron", 36)
    s.rod((0, 0, 6), (0, 0, 102), 3.1, "iron", 20)
    s.lathe((0, 0, 0), [(3, 98), (13, 102.6), (13, 103.7)], "iron", 24)
    s.lathe((0, 0, 32), [(15.4, -0.9), (16.4, 0), (15.4, 0.9), (14.4, 0), (15.4, -0.9)], "steel", 32)
    for a in range(3):
        c, q = math.cos(a * 2.1), math.sin(a * 2.1)
        s.rod((2.6 * c, 2.6 * q, 32), (14.8 * c, 14.8 * q, 32), 0.7, "steel", 8, 0)
    return s, {"wood": dark_wood(tex, rough=0.25), "iron": IRON, "steel": STEEL}, (512, 512)


def keg(tex):
    """A keg of 50 litres, 39 across, 54 high."""
    s = Shape(1315)
    s.lathe((0, 0, 0), [(17.4, 7), (17.8, 0.6), (18.6, 0), (19.2, 0.8), (18.8, 7.5), (19.6, 12), (19.6, 17), (20.2, 18), (19.6, 19), (19.6, 34), (20.2, 35), (19.6, 36), (19.6, 41), (18.8, 46), (19.2, 53), (18.6, 54), (17.8, 53.4), (17.4, 47), (10, 49), (0, 49.4)], "steel", 40)
    for a in (0, math.pi):
        s.box((19.0 * math.cos(a) - 0.6, -5, 48.6), (19.0 * math.cos(a) + 0.6, 5, 51.6), "gap", 0.3, 2)
    s.lathe((0, 0, 49), [(3.6, 0), (3.6, 1.6), (2.6, 1.8), (2.4, 1.0), (0, 1.0)], "brass", 20)
    s.lathe((0, 0, 27), [(19.72, -5.4), (19.75, 5.4)], "paint", 40)
    steel = Look("#a3a7a8", 0.34, 0.95, vary=0.08, dirt=0.4, scratch=0.6, smudge=0.35)
    return s, {"steel": steel, "gap": GAP, "brass": BRASS, "paint": Look("#7a2018", 0.45, scratch=0.7, wear=0.4, wear_colour="#8c8f90")}, (512, 512)


def crate_bottles(tex):
    """A crate of empty beer bottles, 40 x 30, 31 high."""
    s, r = Shape(1316), random.Random(2)
    for lo, hi in (((-20, -15, 0), (20, 15, 1.2)), ((-20, -15, 0), (-18.8, 15, 29)), ((18.8, -15, 0), (20, 15, 29))):
        s.box(lo, hi, "crate", 0.3, 2)
    for y0, y1 in ((-15, -13.8), (13.8, 15)):
        for z0, z1 in ((0, 9), (12, 20), (23, 29)):
            s.box((-20, y0, z0), (20, y1, z1), "crate", 0.3, 2)
        for x in (-18, 0, 18):
            s.box((x - 2, y0, 0), (x + 2, y1, 29), "crate", 0.2)
    for x in (-9.4, 0, 9.4):
        s.box((x - 0.3, -13.8, 1), (x + 0.3, 13.8, 14), "crate", 0)
    for y in (-4.6, 4.6):
        s.box((-18.8, y - 0.3, 1), (18.8, y + 0.3, 14), "crate", 0)
    for i in range(4):
        for j in range(3):
            if (i, j) in ((1, 2), (3, 0)):
                continue
            bottle(s, -14 + i * 9.4, -9.2 + j * 9.2, 1.4, "beer", ((0.042, 0.013, 0.003), (0.010, 0.034, 0.010))[r.random() < 0.3], 3, sides=10, lid=False)
    return s, {**bottle_looks(), "crate": Look("#7a5a12", 0.5, vary=0.05, scratch=0.5, dirt=0.4, wear=0.2, wear_colour="#c0a050")}, (512, 512)


def bottles_drift(tex):
    """What rolled down and lies along a wall: bottles, glasses and pieces of both. 150 along x, up to 46 from the wall at y = 0."""
    s, r = Shape(1317), random.Random(11)
    stock = spirits(17, 12)
    x = -70.0
    while x < 68:
        b = next(stock)
        beer = r.random() < 0.5
        first = marks(s)
        if beer:
            bottle(s, 0, 0, 0, "beer", ((0.042, 0.013, 0.003), (0.010, 0.034, 0.010))[r.random() < 0.4], r.choice((3, 10)), sides=12, lid=False)
            thick, long = 3.1, 25
        else:
            bottle(s, 0, 0, 0, b["kind"], b["tint"], b["label"], b["cap"], 12, scale=b["scale"], level=None)
            thick, long = 4.1, 30
        along = r.choice((90, -90, 90, -90, 60, -120, 20))  # most lie along the wall
        a = math.radians(along)
        reach = abs(math.cos(a)) * long
        turned(s, first, x + r.uniform(-3, 3), 5 + reach * 0.55 + r.uniform(0, 6) + (r.uniform(8, 26) if r.random() < 0.35 else 0), thick, along, 90)
        x += r.uniform(6, 15) + (12 if abs(along) == 90 else 2)
    for k in range(5):  # glasses that did not break
        first = marks(s)
        s.lathe((0, 0, 0), [(0, 0.1), (3.4, 0), (3.5, 0.6), (4.0, 9), (3.8, 9), (3.3, 1.2), (0, 1.0)], "clear", 14, node="Glass")
        turned(s, first, r.uniform(-60, 60), r.uniform(8, 38), 4.0, r.uniform(0, 360), 88)
    for k in range(46):  # splinters
        far = r.random() ** 1.7 * 40
        px, py, w = r.uniform(-72, 72), 1.5 + far, r.uniform(0.6, 2.8)
        a = r.uniform(0, 6.28)
        s.profile([(px + w * math.cos(a), py + w * math.sin(a)), (px + w * 0.7 * math.cos(a + 2), py + w * 0.7 * math.sin(a + 2)), (px + w * 0.5 * math.cos(a + 4), py + w * 0.5 * math.sin(a + 4))], 0.05, 0.4, "splinter", "z", 0, tint=r.choice(((0.05, 0.02, 0.006), (0.02, 0.05, 0.02), (0.30, 0.34, 0.33))))
    return s, {**bottle_looks(), "splinter": Look("#ffffff", 0.08, vary=0.05)}, (1024, 512)


def beer_board(tex):
    """The list of drinks in chalk, 84 x 118, the origin in the middle of its back."""
    s = Shape(1318)
    w, h = 42, 59
    s.box((-w + 2, 0.4, -h + 2), (w - 2, 1.6, h - 2), "slate", 0, skip="-y", fit=(0, -w + 2, w - 2, 2, -h + 2, h - 2))
    for lo, hi, g in (((-w, 0, -h), (-w + 4.4, 3, h), "z"), ((w - 4.4, 0, -h), (w, 3, h), "z"), ((-w, 0, h - 4.4), (w, 3, h), "x"), ((-w, 0, -h), (w, 3, -h + 4.4), "x")):
        s.box(lo, hi, "wood", 0.5, 2, grain=g)
    q, d = drawing(800, 1140, "#1a1c1c")
    r = random.Random(5)
    for _ in range(60):
        x, y = r.randint(0, 1600), r.randint(0, 2280)
        d.line((x, y, x + r.randint(-300, 300), y + r.randint(-60, 60)), fill="#222525", width=r.randint(14, 50))
    q = q.filter(ImageFilter.GaussianBlur(9))
    d = ImageDraw.Draw(q)
    chalk, red = "#d8d6cc", "#d98a6a"
    d.text((800, 200), "TONIGHT", font=font(190), fill=chalk, anchor="mm")
    d.line((250, 320, 1350, 312), fill=chalk, width=7)
    rows = [("Cellar lager", "4.20"), ("Dark one", "4.60"), ("Cloudy wheat", "4.80"), ("Dry cider", "5.00"), ("House red", "6.50"), ("Sour with plum", "9.00")]
    for k, (a, b) in enumerate(rows):
        y = 470 + k * 175
        d.text((170, y + r.randint(-6, 6)), a, font=font(108, "Regular"), fill=chalk, anchor="lm")
        d.text((1440, y + r.randint(-6, 6)), b, font=font(108, "Regular"), fill=chalk, anchor="rm")
    d.text((800, 1590), "Live from nine", font=font(120), fill=red, anchor="mm")
    d.text((800, 1760), "THE LANDINGS", font=font(150), fill=red, anchor="mm")
    d.text((800, 1960), "soup until it is gone", font=font(92, "Regular"), fill="#8f8e86", anchor="mm")
    return s, {"wood": dark_wood(tex), "slate": Look("#ffffff", 0.9, picture=art("bar_board", done(q)), dirt=0.15, vary=0.04)}, (1024, 1024)


def dart_board(tex):
    """A dartboard in a cabinet whose doors stand open, three darts in it. 104 x 52, the origin in the middle of its back."""
    s = Shape(1319)
    s.box((-26, 0, -26), (26, 2, 26), "wood", 0.4, 2)
    for lo, hi in (((-26, 0, 24.4), (26, 9, 26)), ((-26, 0, -26), (26, 9, -24.4)), ((-26, 0, -26), (-24.4, 9, 26)), ((24.4, 0, -26), (26, 9, 26))):
        s.box(lo, hi, "wood", 0.3, 2)
    for k in (-1, 1):
        x0, x1 = (-51.6, -26.2) if k < 0 else (26.2, 51.6)
        s.box((x0, 0.4, -26), (x1, 2.2, 26), "wood", 0.4, 2)
        s.box((x0 + 2.4, 2.1, -23), (x1 - 2.4, 2.4, 23), "slate", 0)
    s.lathe((0, 2, 0), [(23.4, 0), (23.4, 3.6), (22.8, 4.0), (0, 4.0)], "face", 48, "y", fit=(0, -23.4, 23.4, 2, -23.4, 23.4))
    q, d = drawing(700, 700, "#0d0d0e")
    c, u = 700, 700 / 23.4
    ring = lambda r: (c - r * u, c - r * u, c + r * u, c + r * u)
    order = [20, 1, 18, 4, 13, 6, 10, 15, 2, 17, 3, 19, 7, 16, 8, 11, 14, 9, 12, 5]
    for r, dark, light in ((17.0, "#1d6b3c", "#a02320"), (16.0, "#ccbb90", "#17140f"), (10.7, "#1d6b3c", "#a02320"), (9.7, "#ccbb90", "#17140f")):
        for n in range(20):
            d.pieslice(ring(r), -99 + n * 18, -81 + n * 18, fill=light if n % 2 == 0 else dark, outline="#8d8f90", width=2)
    d.ellipse(ring(1.6), fill="#1d6b3c", outline="#8d8f90", width=2)
    d.ellipse(ring(0.65), fill="#a02320", outline="#8d8f90", width=2)
    for n, value in enumerate(order):
        a = math.radians(-90 + n * 18)
        d.text((c + 20 * u * math.cos(a), c + 20 * u * math.sin(a)), str(value), font=font(78), fill="#d8d8d2", anchor="mm")
    for x, z in ((1.8, 9.9), (-0.9, 10.6), (5.2, -3.4)):
        s.rod((x, 5.6, z), (x, 8.4, z), 0.12, "steel", 6, 0)
        s.lathe((x, 8.2, z), [(0.2, 0), (0.42, 0.6), (0.42, 5), (0.22, 5.6), (0.22, 10)], "brass", 10, "y")
        for t in (45, 135):
            s.box((x - 1.7, 17, z - 0.05), (x + 1.7, 21.4, z + 0.05), "flight", 0, turn=("y", t, (x, 17, z)), taper=None)
    return s, {"wood": dark_wood(tex), "slate": Look("#1b1d1d", 0.9, vary=0.2, smudge=0.4), "face": Look("#ffffff", 0.95, picture=art("bar_darts", done(q)), grit=0.4, dirt=0.2), "steel": STEEL, "brass": BRASS, "flight": Look("#b03024", 0.4)}, (1024, 512)


def _band_poster(kind):
    r = random.Random(40 + kind)
    if kind == 0:  # stairs that go nowhere
        q, d = drawing(500, 700, "#d9a441")
        for k in range(9):
            d.rectangle((90 + k * 92, 1010 - k * 74, 1000, 1400), fill=("#8c2a1e", "#b3401f")[k % 2])
        d.ellipse((160, 230, 420, 490), fill="#2b1c18")
        d.text((60, 110), "THE LANDINGS", font=font(104, "Black"), fill="#2b1c18", anchor="lm")
        d.text((60, 1330), "live, thursday, nine", font=font(66), fill="#f1dfb4", anchor="lm")
    elif kind == 1:  # pigeons on a wire
        q, d = drawing(500, 700, "#20343c")
        for k in range(4):
            d.line((0, 420 + k * 150, 1000, 360 + k * 170), fill="#d7cdb2", width=5)
            for n in range(5 - k):
                x = r.randint(90, 900)
                y = 420 + k * 150 + (x / 1000) * (-60 + k * 20) - 36
                d.ellipse((x - 44, y - 28, x + 44, y + 34), fill="#c4573a")
                d.ellipse((x + 20, y - 62, x + 62, y - 20), fill="#c4573a")
        d.text((500, 150), "VELVET", font=font(200, "Black"), fill="#d7cdb2", anchor="mm")
        d.text((500, 1190), "PIGEONS", font=font(180, "Black"), fill="#d7cdb2", anchor="mm")
        d.text((500, 1330), "two sets, no encore", font=font(62, "Regular"), fill="#c4573a", anchor="mm")
    else:  # rings of a record
        q, d = drawing(500, 700, "#c9c2ae")
        for k in range(13):
            a = 430 - k * 32
            d.ellipse((500 - a, 640 - a, 500 + a, 640 + a), fill=("#151413", "#262321")[k % 2])
        d.ellipse((400, 540, 600, 740), fill="#a5301f")
        d.text((500, 120), "MIRA KOHL", font=font(150, "Black"), fill="#151413", anchor="mm")
        d.text((500, 1200), "songs for", font=font(80, "Regular"), fill="#151413", anchor="mm")
        d.text((500, 1300), "a slow lift", font=font(120), fill="#a5301f", anchor="mm")
    return done(q)


def _poster(kind):
    s = Shape(1330 + kind)
    w, h = 25.5, 35.5
    s.box((-w + 0.6, 0.3, -h + 0.6), (w - 0.6, 1.0, h - 0.6), "print", 0, skip="-y", fit=(0, -w + 0.6, w - 0.6, 2, -h + 0.6, h - 0.6))
    for lo, hi in (((-w, 0, -h), (-w + 1.6, 2, h)), ((w - 1.6, 0, -h), (w, 2, h)), ((-w, 0, h - 1.6), (w, 2, h)), ((-w, 0, -h), (w, 2, -h + 1.6))):
        s.box(lo, hi, "frame", 0.25, 2)
    return s, {"frame": Look("#15120f", 0.4, wear=0.2, wear_colour="#6a4a30"), "print": Look("#ffffff", 0.25, picture=art(f"bar_band{kind}", _band_poster(kind)), dirt=0.2, smudge=0.15)}, (512, 512)


def poster_landings(tex):
    """A framed poster of a band, 51 x 71, the origin in the middle of its back."""
    return _poster(0)


def poster_pigeons(tex):
    """Another."""
    return _poster(1)


def poster_mira(tex):
    """A third."""
    return _poster(2)


def window_pub(tex):
    """A window for an opening of 170 x 172 in a wall of 12: sides 26 deep, a casing round them, a sill, and two sashes with bars.
    The middle of the wall's face below the opening is the origin, the opening begins at 90."""
    s = Shape(961)
    x1, z0, z1, back = 85.0, 90.0, 262.0, -26.0
    for k in (-1, 1):
        a, b = sorted((k * (x1 - 2.4), k * (x1 + 0.4)))
        s.box((a, back, z0), (b, 1.0, z1), "wood", 0.2)
        a, b = sorted((k * (x1 - 1.2), k * (x1 + 9.5)))
        s.box((a, 0, z0 - 1), (b, 2.8, z1 + 10), "wood", 0.5)
        a, b = sorted((k * (x1 + 6.6), k * (x1 + 9.5)))
        s.box((a, 2.4, z0 - 1), (b, 4.0, z1 + 10), "wood", 0.4)
    s.box((-x1, back, z1 - 2.4), (x1, 1.0, z1 + 0.4), "wood", 0.2)
    s.box((-x1 - 9.5, 0, z1 - 1.2), (x1 + 9.5, 2.9, z1 + 10), "wood", 0.5)
    s.box((-x1 - 12, 0, z1 + 9.6), (x1 + 12, 6.2, z1 + 12.6), "wood", 0.6)
    s.box((-x1 - 13, back, z0 - 3), (x1 + 13, 9.5, z0 + 1.6), "wood", 0.9)  # the sill
    s.box((-x1 - 8, 0, z0 - 11), (x1 + 8, 2.4, z0 - 3), "wood", 0.5)
    for k in (-1, 1):  # the sashes, a post between them
        lo, hi = sorted((k * 2.5, k * (x1 - 2.4)))
        f, r = back + 1.5, back + 6.0
        s.box((lo, f, z0 + 1.6), (lo + 5.6, r, z1 - 2.4), "wood", 0.5)
        s.box((hi - 5.6, f, z0 + 1.6), (hi, r, z1 - 2.4), "wood", 0.5)
        s.box((lo, f, z0 + 1.6), (hi, r, z0 + 9.6), "wood", 0.5)
        s.box((lo, f, z1 - 8.4), (hi, r, z1 - 2.4), "wood", 0.5)
        s.box((lo + 5, f + 1, z1 - 58), (hi - 5, r - 0.6, z1 - 55), "wood", 0.4)
        s.box(((lo + hi) / 2 - 1.3, f + 1, z1 - 56), ((lo + hi) / 2 + 1.3, r - 0.6, z1 - 8), "wood", 0.4)
        s.box((k * 5.4 - 1.1, r, 168), (k * 5.4 + 1.1, r + 1.4, 180), "brass", 0.3)
        s.box((k * 5.4 - 0.8, r + 1.2, 164), (k * 5.4 + 0.8, r + 2.6, 175), "brass", 0.5)
    s.box((-3.4, back, z0 + 1.6), (3.4, back + 7.2, z1 - 2.4), "wood", 0.5)
    return s, {"wood": dark_wood(tex, "#c9a58c", 0.3, wear=0.25), "brass": BRASS}, (1024, 1024)
