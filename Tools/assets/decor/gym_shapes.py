"""What fills the gym on storey 15 of the fallen tower: machines, weights that rolled into the low corners, mats and mirrors. For the
set `gym`.

Centimetres, z up, y towards whoever uses the thing. What stands or hangs at a wall has the wall at y = 0. Nothing here is copied from
a real product, and the names on it are made up.
"""
import math
import random

from kitchen_shapes import Look, Shape, bent, marks, oblong, stuff, turned
from props_shapes import CHROME, RUBBER
from work_shapes import ALU, GAP, STEEL, art, coat, done, drawing, font

FRAME = coat("#1d1f22", 0.42, grit=0.12, scratch=0.45, smudge=0.25)
GREY = coat("#7d8184", 0.42, grit=0.1, scratch=0.4)
PAD = Look("#141416", 0.42, grit=0.12, grit_size=0.15, vary=0.05, wear=0.12, wear_colour="#3a3a3c", smudge=0.35)
IRON = Look("#1b1c1e", 0.62, 0.3, grit=0.4, grit_size=0.12, vary=0.12, wear=0.45, wear_colour="#6d6f70")
GRIP = Look("#98a0a4", 0.42, 1.0, grit=0.35, grit_size=0.05, dirt=0.4)
SOFT = Look("#1a1a1b", 0.85, grit=0.2)


def _plate(s, x, y, z, r, thick, paint="iron", axis="x", sides=36):
    """A disc with a rim, a hub and a hole, the middle at (x, y, z)."""
    t = thick / 2
    s.lathe((x, y, z), [(2.7, -t), (6.0, -t), (6.6, -t * 0.45), (r - 3.6, -t * 0.45), (r - 2.8, -t), (r - 0.4, -t), (r, -t + 0.4), (r, t - 0.4), (r - 0.4, t), (r - 2.8, t), (r - 3.6, t * 0.45), (6.6, t * 0.45), (6.0, t), (2.7, t), (2.7, -t)], paint, sides, axis)


def _dumbbell(s, x, y, z, r, long, axis="x"):
    """Six flats on each head, so that it lies still. The middle at (x, y, z)."""
    for side in (-1, 1):
        a, b = side * (long / 2 - r * 0.95), side * long / 2
        lo, hi = min(a, b), max(a, b)
        s.lathe((x, y, z), [(0, lo), (r * 0.86, lo), (r, lo + r * 0.12), (r, hi - r * 0.12), (r * 0.86, hi), (0, hi)], "rubber", 6, axis)
        s.lathe((x, y, z), [(0, side * (long / 2 + 0.02)), (r * 0.5, side * (long / 2 + 0.03))][:: 1 if side < 0 else -1], "mark", 18, axis)
    half = long / 2 - r * 0.9
    s.lathe((x, y, z), [(1.45, -half), (1.5, -half * 0.75), (1.75, 0), (1.5, half * 0.75), (1.45, half)], "grip", 14, axis)


def _dumb_looks():
    return {"rubber": SOFT, "mark": GREY, "grip": GRIP}


def dumbbell(tex):
    """One of 16 kilos on the floor, along x."""
    s = Shape(1601)
    first = marks(s)
    _dumbbell(s, 0, 0, 0, 6.2, 32)
    turned(s, first, 0, 0, 6.2 * math.cos(math.pi / 6), 0, 30)  # on a flat side
    return s, _dumb_looks(), (256, 256)


def dumbbell_rack(tex):
    """150 wide with three sloping rails, most of its dumbbells still on them."""
    s, r = Shape(1602), random.Random(1602)
    for x in (-70, 70):
        s.box((x - 3, 2, 0), (x + 3, 62, 5), "frame", 0.5, 2)
        s.profile([(4, 4), (12, 4), (24, 104), (17, 104)], x - 3, x + 3, "frame", "x", 0.4, 2)
        for y in (6, 58):
            s.lathe((x, y, 0), [(0, 0), (3.4, 0), (3.4, 1.0), (0, 1.0)], "rubber", 14)
    for n, (z, y, size, long) in enumerate(((22, 32, 7.4, 36), (56, 30, 6.4, 32), (90, 28, 5.2, 27))):
        for d in (-long * 0.28, long * 0.28):
            s.box((-73, y + d - 3, z + d * -0.32 - 1.2), (73, y + d + 3, z + d * -0.32 + 1.2), "frame", 0.4, 1, turn=("x", -18, (0, y + d, z - d * 0.32)))
        step = size * 2.25
        count = int(138 / step)
        for k in range(count):
            if r.random() < 0.3:
                continue
            first = marks(s)
            _dumbbell(s, 0, 0, 0, size, long, "y")
            turned(s, first, -69 + step * (k + 0.5), y, z + size * 0.87 + 1.4, 0, -18)
    return s, {"frame": FRAME, **_dumb_looks()}, (1024, 512)


def weight_plate(tex):
    """One of 20 kilos, flat on the floor."""
    s = Shape(1603)
    _plate(s, 0, 0, 1.9, 22.5, 3.8, axis="z")
    return s, {"iron": IRON}, (512, 512)


def weight_tree(tex):
    """A stand with discs on its pegs, 62 x 56, 112 high."""
    s = Shape(1604)
    for box in ((-30, -4, 0, 30, 4, 6), (-4, -28, 0, 4, 28, 6)):
        s.box(box[:3], box[3:], "frame", 0.5, 2)
    s.box((-4, -4, 5), (4, 4, 112), "frame", 0.6, 2)
    for z, r, discs in ((92, 14, (2.6, 2.6, 2.6)), (62, 18, (3.2, 3.2)), (30, 22.5, (3.8, 3.8))):
        for side in (-1, 1):
            s.rod((side * 3, 0, z), (side * 26, 0, z + 1.5), 2.4, "steel", 16)
            x = 5.0
            for n, thick in enumerate(discs[: 3 if side > 0 else 2]):
                _plate(s, side * (x + thick / 2), 0, z - 0.2, r, thick - 0.15, sides=22)
                x += thick
    return s, {"frame": FRAME, "steel": CHROME, "iron": IRON}, (512, 1024)


def _barbell(s, z, y, plates=()):
    s.rod((-66, y, z), (66, y, z), 1.4, "grip", 16)
    for side in (-1, 1):
        s.rod((side * 66, y, z), (side * 110, y, z), 2.5, "steel", 20)
        s.lathe((side * 66, y, z), [(0, -1.6), (3.9, -1.6), (3.9, 1.6), (0, 1.6)], "steel", 20, "x")
        x = 68.0
        for r, thick in plates:
            _plate(s, side * (x + thick / 2), y, z, r, thick - 0.15)
            x += thick
        if plates:
            s.lathe((side * (x + 1.6), y, z), [(2.5, -1.4), (4.6, -1.4), (4.6, 1.4), (2.5, 1.4)], "red", 18, "x")


def barbell(tex):
    """220 long along x with two discs at each end, on the floor."""
    s = Shape(1605)
    _barbell(s, 22.5, 0, ((22.5, 3.8), (18, 3.2)))
    return s, {"grip": GRIP, "steel": CHROME, "iron": IRON, "red": Look("#7c1b16", 0.45)}, (512, 512)


def bench_press(tex):
    """The bench with its bar, the head end at y = 0: 220 wide with the bar, 130 deep, 118 high."""
    s = Shape(1606)
    s.cushion((-14, 6, 40), (14, 126, 48), "pad", 2.5, 0.7)
    s.box((-4, 10, 33), (4, 122, 40.5), "frame", 0.5, 2)
    for y in (18, 114):
        s.box((-3.5, y - 3.5, 4), (3.5, y + 3.5, 34), "frame", 0.5, 2)
        s.box((-24 if y > 50 else -58, y - 3.5, 0), (24 if y > 50 else 58, y + 3.5, 5), "frame", 0.5, 2)
    for x in (-54, 54):
        s.box((x - 3.5, 14.5, 4), (x + 3.5, 21.5, 112), "frame", 0.5, 2)
        s.profile([(16, 97), (29, 97), (29, 104), (26, 104), (26, 100), (16, 100)], x - 3, x + 3, "steel", "x", 0.2)
    s.box((-54, 15.5, 78), (54, 20.5, 84), "frame", 0.5, 2)
    _barbell(s, 102.4, 23, ((22.5, 3.8), (18, 3.2)))
    return s, {"frame": FRAME, "pad": PAD, "grip": GRIP, "steel": CHROME, "iron": IRON, "red": Look("#7c1b16", 0.45)}, (1024, 1024)


def kettlebell(tex):
    s = Shape(1607)
    s.lathe((0, 0, 0), [(0, 0), (7.2, 0), (9.4, 3.4), (10.4, 8.6), (9.6, 13.6), (7.0, 17.0), (3.2, 18.6), (0, 19.0)], "iron", 28)
    s.pipe(bent([(-6.4, 0, 14.8), (-7.6, 0, 20), (-6.2, 0, 25.4), (0, 0, 27), (6.2, 0, 25.4), (7.6, 0, 20), (6.4, 0, 14.8)], 4), 1.7, "iron", 12)
    s.lathe((0, 0, 8.8), [(10.44, -1.3), (10.46, 1.3)], "band", 28)
    return s, {"iron": IRON, "band": Look("#a47a12", 0.5, scratch=0.5)}, (256, 256)


def _console(title, rows, w=512, h=320):
    i, d = drawing(w, h, "#07090b")
    k = 2
    d.text((24 * k, 18 * k), title, fill="#d9e2e6", font=font(26 * k))
    for n, (name, value, colour) in enumerate(rows):
        x = (24 + n * (w - 40) / len(rows)) * k
        d.text((x, 96 * k), value, fill=colour, font=font(54 * k))
        d.text((x, 168 * k), name, fill="#6f7c84", font=font(20 * k))
    for n in range(24):  # the hills of the last run
        high = (18 + 52 * abs(math.sin(n * 0.55)) * (0.4 + 0.6 * math.sin(n * 0.13))) * k
        d.rectangle(((24 + n * 19) * k, 296 * k - high, (24 + n * 19 + 13) * k, 296 * k), fill="#c4581d" if n < 15 else "#2b3236")
    return done(i)


def treadmill(tex):
    """82 wide, 182 deep, 142 high. The runner looks to -y. Its screen still counts."""
    s = Shape(1608)
    s.box((-38, -60, 6), (38, 108, 15), "frame", 1.2, 3)
    s.box((-25, -52, 14.6), (25, 110, 16), "belt", 0.4, 2)
    for x in (-32.5, 32.5):
        s.box((x - 6.5, -50, 14.8), (x + 6.5, 108, 17.2), "side", 0.5, 2)
        for y in range(-30, 100, 14):
            s.box((x - 4.5, y, 17.1), (x + 4.5, y + 7, 17.6), "rubber", 0.15)
    s.lathe((0, 109, 11), [(0, -25), (4.6, -25), (4.6, 25), (0, 25)], "rubber", 20, "x")
    s.loft([[(x, y, z) for x, y in oblong(-38 + a, 38 - a, -72 + b, -34 - c, 7, 3)] for z, a, b, c in ((4, 1, 1, 0), (10, 0, 0, 0), (20, 1, 2, 4), (25, 5, 6, 10))], "side")
    for x in (-37, 37):
        s.pipe(bent([(x, -46, 14), (x, -58, 70), (x, -62, 112), (x, -40, 122), (x, -4, 100)], 5), 2.9, "frame", 14)
        s.pipe([(x, -36, 119.6), (x, -6, 101.4)], 3.4, "rubber", 14)
    s.box((-37, -66, 104), (37, -58, 110), "frame", 1, 2)
    tilt = ("x", -24, (0, -60, 118))
    s.box((-36, -64, 106), (36, -57, 140), "side", 1.6, 3, turn=tilt)
    s.box((-21, -57.2, 114), (21, -56.7, 136), "screen", 0.05, fit=(0, -21, 21, 2, 114, 136), turn=tilt, node="Glow")
    s.box((-4, -57, 107.5), (4, -55.6, 111.5), "red", 0.6, 2, turn=tilt)
    for x in (-26, 26):
        s.lathe((x, -44, 96), [(5.4, 0), (5.6, 14), (5.0, 14), (4.8, 1), (0, 1)], "frame", 18)
    for x in (-33, 33):
        s.lathe((x, 98, 0), [(0, 0), (2.8, 0), (2.8, 7), (0, 7)], "rubber", 14)
        s.lathe((x, -58, 0), [(0, 0), (3.4, 0), (3.4, 7), (0, 7)], "rubber", 14)
    picture = art("treadmill", _console("HILLS 3", (("KM", "4.71", "#e8eef0"), ("MIN", "26:08", "#e8eef0"), ("PULSE", "151", "#e8703a"))))
    belt = Look("#0f1011", 0.75, grit=0.3, wear=0.25, wear_colour="#26282a", dirt=0.3)
    return s, {"frame": FRAME, "side": GREY, "belt": belt, "rubber": RUBBER, "red": Look("#9a1712", 0.35), "screen": Look("#ffffff", 0.1, picture=picture)}, (1024, 1024)


def bike(tex):
    """An exercise bike, 56 wide, 112 deep, 132 high, the handlebar towards -y."""
    s = Shape(1609)
    for y, wide in ((-48, 26), (52, 26)):
        s.box((-wide, y - 4, 1), (wide, y + 4, 7), "frame", 1, 3)
        for x in (-wide + 3, wide - 3):
            s.lathe((x, y, 0), [(0, 0), (3, 0), (3, 2), (0, 2)], "rubber", 12)
    s.pipe(bent([(0, -46, 6), (0, -20, 22), (0, 12, 22), (0, 50, 6)], 4), 4.2, "frame", 14)
    s.pipe([(0, 20, 20), (0, 34, 72)], 4.0, "frame", 14)
    s.pipe([(0, 31, 62), (0, 37, 88)], 2.6, "steel", 14)
    s.pipe([(0, -14, 20), (0, -34, 88)], 4.0, "frame", 14)
    s.pipe([(0, -32, 80), (0, -38, 104)], 2.6, "steel", 14)
    s.lathe((0, -26, 34), [(0, -3.4), (6, -3.4), (8, -2), (20, -2), (24, -2.8), (25, -2), (25, 2), (24, 2.8), (20, 2), (8, 2), (6, 3.4), (0, 3.4)], "wheel", 40, "x")
    s.profile([(-30, 26), (16, 16), (24, 28), (14, 38), (-28, 42)], 4.6, 9, "side", "x", 0.8, 3)
    s.lathe((0, 10, 27), [(0, -9), (3, -9), (3, 13), (0, 13)], "steel", 16, "x")
    for side, dy, dz in ((1, 14, -9), (-1, -14, 9)):
        s.box((side * 12 - 1.4, 10 - 1.6, 25), (side * 12 + 1.4, 11.6, 44), "steel", 0.4, 2, turn=("x", 125 if side > 0 else -55, (0, 10, 27)))
        at = (side * 18, 10 + dy, 27 + dz)
        s.box((at[0] - 5, at[1] - 4.4, at[2] - 1.4), (at[0] + 5, at[1] + 4.4, at[2] + 1.4), "rubber", 0.5, 2)
    s.loft([[(x, y, z) for x, y in outline] for z, outline in ((88, oblong(-4, 4, 28, 50, 3.9)), (91, oblong(-9, 9, 24, 56, 7)), (95.5, oblong(-11, 11, 22, 57, 8)), (97.5, oblong(-8, 8, 26, 55, 7)))], "pad")
    s.pipe(bent([(-22, -14, 112), (-22, -34, 110), (-10, -40, 106), (10, -40, 106), (22, -34, 110), (22, -14, 112)], 5), 1.7, "rubber", 12)
    s.box((-10, -48, 108), (10, -44, 124), "frame", 1, 2, turn=("x", -28, (0, -46, 112)))
    s.box((-8, -44.1, 110), (8, -43.8, 122), "screen", 0.05, fit=(0, -8, 8, 2, 110, 122), turn=("x", -28, (0, -46, 112)), node="Glow")
    picture = art("bike", _console("LEVEL 8", (("RPM", "0", "#e8eef0"), ("MIN", "11:40", "#e8eef0"), ("WATT", "0", "#e8703a"))))
    return s, {"frame": FRAME, "side": GREY, "wheel": Look("#8f9395", 0.34, 0.9, dirt=0.3), "steel": CHROME, "rubber": RUBBER, "pad": PAD, "screen": Look("#ffffff", 0.1, picture=picture)}, (1024, 1024)


def punch_bag(tex):
    """Hangs from the ceiling at z = 0: chains, then 110 of leather, 34 across."""
    s = Shape(1610)
    s.lathe((0, 0, -4), [(0, 0), (1.2, 0), (6, 3), (6, 4), (0, 4)], "steel", 20)
    s.rod((0, 0, -62), (0, 0, -3), 0.55, "steel", 8)
    s.lathe((0, 0, -64), [(0, -1), (1.8, -1), (1.8, 1), (0, 1)], "steel", 14)
    for n in range(4):
        a = math.pi / 4 + n * math.pi / 2
        s.rod((0, 0, -64), (13.5 * math.cos(a), 13.5 * math.sin(a), -89), 0.42, "steel", 8)
        s.box((13.6 * math.cos(a) - 2, 13.6 * math.sin(a) - 2, -98), (13.6 * math.cos(a) + 2, 13.6 * math.sin(a) + 2, -87), "strap", 0.3, 1, turn=("z", math.degrees(a), (13.6 * math.cos(a), 13.6 * math.sin(a), 0)))
    profile = [(0, -203), (14, -203), (16.6, -201)]
    for z in range(-196, -96, 5):
        profile.append((16.8 + 0.45 * math.sin(z * 0.23) + 0.5 * math.exp(-((z + 150) / 22) ** 2) * math.sin(z * 0.9), z))
    s.lathe((0, 0, 0), [*profile, (16.6, -95), (14.5, -93.4), (0, -93)], "leather", 36)
    for z in (-120, -178):
        s.lathe((0, 0, z), [(17.35, -3.2), (17.5, 0), (17.35, 3.2)], "strap", 36)
    return s, {"steel": STEEL, "strap": Look("#0e0e0f", 0.7, weave=0.3), "leather": Look("#5a1712", 0.42, grit=0.15, vary=0.08, wear=0.35, wear_colour="#8a5038", smudge=0.4, dirt=0.35)}, (512, 1024)


def mats_drift(tex):
    """Mats that slid to a wall at y = 0: 150 along x, one still rolled up, one bent up against the wall."""
    s = Shape(1611)
    colours = ("blue", "grey", "plum")

    def sheet(at, turn, colour, curl):
        first, n, low = marks(s), 26, []
        for i in range(n + 1):
            y = 176 * i / n
            near = max(0.0, (0.22 - i / n) / 0.22)
            wave = max(0.0, 0.5 * math.sin(i * 0.35 + at[0]) * math.sin(i * 0.19))
            low.append((y + curl * near ** 1.4 * 22, curl * near ** 1.6 * 34 + wave))
        s.profile([*low, *((y, z + 0.8) for y, z in reversed(low))], -30, 30, colour, "x", 0.05)
        turned(s, first, at[0], at[1], at[2], turn)

    sheet((-34, 0.5, 0), 4, "blue", 1.0)
    sheet((30, 8, 0.9), -17, "grey", 0.2)
    s.lathe((0, 9.2, 7.6), [(0, -29.6), (1.5, -29.8)] + [(rr, -30 + 0.25 * (k % 2)) for k, rr in enumerate((2.2, 3.0, 3.6, 4.4, 5.0, 5.8, 6.4))] + [(7.2, -30), (7.4, -29.6), (7.4, 29.6), (7.2, 30)] + [(rr, 30 - 0.25 * (k % 2)) for k, rr in enumerate((6.4, 5.8, 5.0, 4.4, 3.6, 3.0, 2.2))] + [(1.5, 29.8), (0, 29.6)], "plum", 32, "x")
    return s, {c: Look(v, 0.88, grit=0.35, grit_size=0.1, vary=0.05, dirt=0.35, smudge=0.1) for c, v in zip(colours, ("#243f58", "#4a4d50", "#4c2338"))}, (1024, 1024)


def ball_gym(tex):
    """65 across, a little flat where it lies."""
    s = Shape(1612)
    rings = []
    for k in range(25):
        a = -math.pi / 2 + math.pi * k / 24
        z = 32.5 + 32.5 * math.sin(a)
        rings.append((max(0.0, 32.9 * math.cos(a)), max(0.0, z - 1.2)))
    s.lathe((0, 0, 0), rings, "skin", 40)
    for k in range(-5, 6):
        z = 31.3 + k * 4.0
        rr = 32.9 * math.sqrt(max(0.0, 1 - ((z + 1.2 - 32.5) / 32.5) ** 2))
        s.lathe((0, 0, z), [(rr - 0.1, -0.5), (rr + 0.22, 0), (rr - 0.1, 0.5)], "skin", 40)
    return s, {"skin": Look("#6d8794", 0.34, grit=0.1, vary=0.03, smudge=0.4, dirt=0.3)}, (512, 512)


def step_box(tex):
    """A wooden box to jump on, 76 x 51 x 61."""
    s = Shape(1613)
    s.box((-38, -25.5, 0), (38, 25.5, 61), "ply", 0.5, 2)
    for y, side in ((25.5, 1), (-25.5, -1)):
        first = marks(s)
        s.profile(oblong(-7, 7, 40, 45, 2.4), 25.4, 25.7, "gap", "y", 0.02)
        if side < 0:
            turned(s, first, 0, 0, 0, 180)
    for x in (-35, 35):
        for z in (4, 57):
            s.lathe((x, 25.5, z), [(0.6, 0), (0.55, 0.06), (0, 0.06)], "steel", 10, "y")
    return s, {"ply": stuff(tex["wood"], 90, "#ffffff", 0.55, wear=0.25, wear_colour="#a98a5e", dirt=0.4, scratch=0.5), "gap": GAP, "steel": STEEL}, (1024, 1024)


def cable_machine(tex):
    """A tower with a stack of weights and a bar on its cable, 70 wide, 112 deep, 218 high, the wall at y = 0."""
    s = Shape(1614)
    for x in (-32, 32):
        s.box((x - 3, 4, 0), (x + 3, 12, 218), "frame", 0.5, 2)
    s.box((-35, 2, 0), (35, 14, 5), "frame", 0.6, 2)
    s.box((-4, 12, 0), (4, 110, 5), "frame", 0.6, 2)
    s.box((-35, 4, 208), (35, 12, 216), "frame", 0.6, 2)
    s.box((-4, 8, 208), (4, 86, 215), "frame", 0.6, 2)
    for x in (-13, 13):
        s.rod((x, 8, 5), (x, 8, 208), 1.1, "steel", 12)
    for n in range(15):
        s.box((-19, 1.5, 8 + n * 5.2), (19, 14.5, 12.9 + n * 5.2), "iron", 0.35, 2)
        s.lathe((0, 14.6, 10.4 + n * 5.2), [(0.7, 0), (0.7, 0.05), (0, 0.05)], "steel", 10, "y")
    s.rod((0, 8, 86), (0, 8, 206), 0.35, "gap", 8)
    for y in (12, 82):
        s.lathe((0, y, 206), [(0, -1.4), (4.6, -1.4), (4.0, 0), (4.6, 1.4), (0, 1.4)], "rubber", 20, "x")
    s.rod((0, 86, 182), (0, 86, 206), 0.35, "gap", 8)
    s.pipe(bent([(-52, 86, 166), (-40, 86, 176), (-20, 86, 180), (20, 86, 180), (40, 86, 176), (52, 86, 166)], 4), 1.5, "steel", 12)
    s.cushion((-20, 44, 44), (20, 80, 52), "pad", 3, 0.7)
    s.box((-4, 56, 4), (4, 66, 45), "frame", 0.5, 2)
    return s, {"frame": FRAME, "steel": CHROME, "iron": IRON, "rubber": RUBBER, "gap": GAP, "pad": PAD}, (1024, 1024)


def poster_gym(tex):
    """50 x 70 on a board: the hours of a made-up club. The middle of its back is the origin."""
    s = Shape(1615)
    i, d = drawing(500, 700, "#d8d2c4")
    k = 2
    d.rectangle((0, 0, 500 * k, 250 * k), fill="#a5361f")
    d.text((36 * k, 30 * k), "HIGH", fill="#efe7d6", font=font(118 * k, "Bold"))
    d.text((36 * k, 136 * k), "FLOOR", fill="#efe7d6", font=font(92 * k, "Bold"))
    d.text((38 * k, 280 * k), "THE CLUB ON FIFTEEN", fill="#1d1c1a", font=font(32 * k))
    for n, (day, what, when) in enumerate((("MON", "Backs and balance", "18:00"), ("TUE", "Rope", "7:30"), ("WED", "Slow strength", "19:15"), ("THU", "Boxing, first steps", "18:30"), ("FRI", "Nothing. Go home", ""), ("SAT", "Stairs: all of them", "10:00"))):
        y = (344 + n * 54) * k
        d.text((38 * k, y), day, fill="#a5361f", font=font(26 * k))
        d.text((112 * k, y), what, fill="#1d1c1a", font=font(26 * k, "Regular"))
        d.text((410 * k, y), when, fill="#1d1c1a", font=font(24 * k))
        d.line((38 * k, y + 42 * k, 462 * k, y + 42 * k), fill="#b5ad9c", width=2)
    s.box((-26, 0, -36), (26, 1.6, 36), "frame", 0.3, 2)
    s.box((-25, 1.4, -35), (25, 1.75, 35), "paper", 0.02, fit=(0, -25, 25, 2, -35, 35))
    return s, {"frame": FRAME, "paper": Look("#ffffff", 0.55, picture=art("poster_gym", done(i)), dirt=0.15)}, (512, 1024)
