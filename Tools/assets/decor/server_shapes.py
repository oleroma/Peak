"""What stands around the machines on storey 12: the night shift's lockers and beds, the wall of screens, the workbench, spare parts,
the bottles against fire, and one battery cabinet that burnt. For the set `server`.

Centimetres, z up, y towards whoever looks at the thing. What stands or hangs at a wall has the wall at y = 0. Nothing here is copied from
a real product, and no name on it is a real one.
"""
import math
import random

import numpy as np

from home_shapes import Soft
from props_lib import Look, Shape, around
from props_shapes import BLACK, RUBBER
from work_shapes import ALU, GAP, STEEL, ZINC, art, coat, done, drawing, font, spread, warning, wrap

LOCKER = coat("#5d6d78", 0.42, grime=0.35, scratch=0.35, wear=0.2)
FRAME = coat("#3c4146", 0.42, grime=0.3, scratch=0.3, wear=0.25)
CLOTHS = {"jacket": Look("#20303f", 0.95, vary=0.1, weave=0.3), "shirt": Look("#7c8a90", 0.95, vary=0.08, weave=0.3), "bag": Look("#5a3a22", 0.7, vary=0.12)}


# ---------------------------------------------------------------- lockers


def _hanger(s, x, y, z, stuff, wide=11.0, long=62.0):
    """Clothes as they hang in a locker, seen from the side they are pushed to."""
    rows = []
    for k in range(9):
        t = k / 8
        w = wide * (0.42 + 0.62 * min(1.0, t * 3.4)) * (1 + 0.1 * t)
        rows.append([(x + w * math.cos(a) * (1 + 0.07 * math.sin(5 * a + 3 * t)), y + (6.2 + 1.4 * t) * math.sin(a) * (1 + 0.12 * math.sin(7 * a + 2)), z - long * t) for a in np.linspace(0, 2 * math.pi, 25)])
    s.grid(rows, stuff)
    s.pipe([(x, y, z - 1), (x, y, z + 4), (x + 1.6, y, z + 6), (x + 0.4, y, z + 7.6)], 0.25, "steel", 6)


def _lockers(open_doors):
    s = Shape(1101 + len(open_doors))
    r = random.Random(5)
    for lo, hi in (((-46, 0, 8), (46, 1, 184)), ((-46, 0, 183), (46, 47, 185)), ((-46, 0, 8), (46, 47, 9.6))):
        s.box(lo, hi, "paint", 0.2)
    for x in (-46, -15.4, 15.2, 45.2):
        s.box((x, 0, 8), (x + 0.9, 47, 184), "paint", 0.15)
    for x in (-43, 43):
        for y in (4, 43):
            s.box((x - 2, y - 2, 0), (x + 2, y + 2, 8.2), "black", 0.2)
    for n, x0 in enumerate((-45.6, -15.0, 15.6)):
        x1 = x0 + 30.0
        way = open_doors.get(n)
        t = ("z", way, (x0, 47, 0)) if way else None
        s.box((x0 + 0.3, 46.8, 10), (x1 - 0.3, 48.4, 182.6), "paint", 0.45, 2, turn=t)
        for low in (22, 160):
            for k in range(5):
                s.box((x0 + 7, 48.35, low + k * 3), (x1 - 7, 48.5, low + k * 3 + 1.1), "gap", 0, skip="-y", turn=t)
        s.box((x1 - 6.2, 48.3, 92), (x1 - 2.6, 49.0, 106), "steel", 0.25, turn=t)
        s.box((x1 - 5.2, 48.9, 95), (x1 - 3.8, 51.0, 103), "steel", 0.4, 2, turn=t)
        s.box((x0 + 10, 48.4, 147), (x0 + 20, 48.7, 151.6), "plate", 0.1, turn=t)
        o = (0.0, x0 + 11, x0 + 19)
        s.box((x0 + 11, 48.68, 147.6), (x0 + 19, 48.74, 151), f"number{n}", 0, skip="-y", fit=(0, o[1], o[2], 2, 147.6, 151), turn=t)
        if not way:
            continue
        s.box((x0 + 1, 2, 158), (x1 - 1, 44, 159), "paint", 0.1)
        s.rod((x0 + 1, 24, 153), (x1 - 1, 24, 153), 0.8, "steel", 10)
        _hanger(s, x0 + 11 + n, 22, 146, "jacket" if n % 2 == 0 else "shirt")
        _hanger(s, x0 + 20, 27, 146, "shirt" if n % 2 == 0 else "jacket", 8.0, 54)
        for k in (0, 12):  # shoes below, a box and a bottle above
            s.profile([(10, 9.8), (38, 9.8), (38, 13.4), (32, 15.4), (24, 18.4), (17, 21.5), (10, 20.6)], x0 + 4 + k, x0 + 12.4 + k, "shoe", "x", 1.6, 3)
        s.box((x0 + 4, 12, 159), (x0 + 19, 34, 169), "bag", 1.2, 2, turn=("z", r.uniform(-8, 8), (x0 + 11, 23, 0)))
        s.lathe((x0 + 24, 30, 159), [(0, 0), (3.2, 0), (3.4, 1), (3.4, 15), (1.6, 19), (1.6, 22), (0, 22)], "bottle", 16)
        s.box((x0 + 8, 46.6, 118), (x0 + 21, 46.75, 136), "photo", 0, turn=("z", way, (x0, 47, 0)), skip="+y")
    looks = {"paint": LOCKER, "gap": GAP, "steel": STEEL, "black": BLACK, "plate": ALU, "shoe": Look("#1c1a19", 0.6, vary=0.1), "bottle": Look("#27506a", 0.3), "photo": Look("#a59a85", 0.5, vary=0.2), **CLOTHS}
    for n in range(3):
        q, d = drawing(160, 68, "#c9ccc9")
        d.text((160, 70), str(21 + n), font=font(110), fill="#22262a", anchor="mm")
        looks[f"number{n}"] = Look("#ffffff", 0.5, picture=art(f"server_locker{n}", done(q)))
    return s, looks, (1024, 1024)


def lockers(tex):
    """Three lockers of the night shift, all shut."""
    return _lockers({})


def lockers_open(tex):
    """The same with two doors open: jackets, shoes and a bag are still in them."""
    return _lockers({0: 104, 2: 62})


# ---------------------------------------------------------------- where the night shift sleeps


def bunk_bed(tex):
    """Two beds above each other, 205 long along x, 92 deep, the ladder at the right end. The lower one was left in a hurry."""
    s = Soft(1105)
    for x in (-101, 101):
        for y in (3, 89):
            s.rod((x, y, 0.8), (x, y, 174), 2.1, "frame", 16)
            s.lathe((x, y, 0), [(0, 0), (2.7, 0), (2.7, 2.6), (0, 2.6)], "black", 14)
        for z in (28, 62, 132, 172):
            s.rod((x, 3, z), (x, 89, z), 1.5, "frame", 12)
        for z in (46, 152):
            for y in (25, 46, 67):
                s.rod((x, y, z - 15), (x, y, z + 17), 0.8, "frame", 8)
    for z in (30, 134):
        for y in (3, 89):
            s.box((-101, y - 1.5, z - 4), (101, y + 1.5, z + 3), "frame", 0.4, 2)
        for k in range(12):
            s.box((-92 + k * 16, 4, z), (-86 + k * 16, 88, z + 1), "slat", 0.1)
        s.box((-98, 5.4, z + 1.2), (98, 86.6, z + 15), "ticking", 4.0, 5)
    s.rod((-60, 89, 166), (40, 89, 166), 1.2, "frame", 12)  # so that nobody falls out
    for x in (-60, 40):
        s.rod((x, 89, 136), (x, 89, 166), 1.2, "frame", 12)
    for x in (58, 92):
        s.rod((x, 92.4, 4), (x, 92.4, 158), 1.3, "frame", 12)
    for z in (34, 64, 94, 122):
        s.rod((58, 92.4, z), (92, 92.4, z), 1.3, "frame", 12)

    rng = np.random.default_rng(9)

    def folds(shape):
        """Small folds of a thick blanket."""
        h = np.zeros(shape)
        v, u = np.mgrid[0 : shape[0], 0 : shape[1]] / 24.0
        for _ in range(9):
            a, f, p = rng.uniform(0, math.pi), rng.uniform(1.2, 4.0), rng.uniform(0, 6.28)
            h += np.sin((u * math.cos(a) + v * math.sin(a)) * f + p) ** 3
        return h * 0.13

    def blanket(z, x0, x1, back, hang, stuff, thrown):
        """Lies over the mattress and hangs down in front of it. `thrown` heaps it up towards the wall."""
        n, m = 44, 34
        P, uv = np.zeros((n, m, 3)), np.zeros((n, m, 2))
        for i in range(n):
            u = i / (n - 1)
            x = x0 + (x1 - x0) * u
            for j in range(m):
                t = j / (m - 1) * (88 - back + hang)
                y, h = back + t, 0.0
                if y > 87.5:  # round the edge and down
                    over = y - 87.5
                    y, h = 88.4 + 1.6 * math.sin(u * 17 + 1) * min(1, over / 14) + 1.4, -over
                lump = thrown * (0.5 + 0.5 * math.sin(u * 5.2 + 0.8)) * (0.5 + 0.5 * math.sin(t * 0.085 + 2.2 * u + 0.5)) * (1 if h == 0 else max(0.0, 1 + h / 10))
                edge = thrown * 0.9 * math.sin(j * 0.33 + 1.1) + 1.1 * math.sin(j * 0.8)
                P[i, j] = (x + edge * (1 - u) * 1.4, y, z + 1.0 + h + lump + 0.5 * math.sin(u * 23 + t * 0.11) + 0.5)
                uv[i, j] = ((x1 - x0) * u, t)
        s.cloth(P, uv, stuff, 1.1, 1700, front=1, rough=folds)

    blanket(149.2, -44, 97, 6, 17, "wool", 1.2)
    blanket(45.2, -8, 97, 8, 24, "wool", 10.0)
    for z, turn in ((149, 3), (45, -14)):
        n = 22
        for side in (1, -1):
            rows = [[(-76 + 26 * a, 46 + 30 * b, z + 7 + side * 6.6 * ((1 - abs(a) ** 2.6) * (1 - abs(b) ** 2.6)) ** 0.55 * (1 - 0.24 * math.exp(-((a - 0.1) ** 2 + (b * 0.8) ** 2) * 6) * (side > 0))) for a in np.linspace(-1, 1, n)] for b in np.linspace(-1, 1, n)]
            s.grid(rows, "linen", turn=around(("z", turn, (-76, 46, 0))))
    looks = {"frame": FRAME, "black": RUBBER, "slat": ZINC, "ticking": Look("#a9aeb0", 0.95, vary=0.08, dirt=0.4, weave=0.3), "linen": Look("#b7bcbd", 0.95, vary=0.07, dirt=0.35, weave=0.25), "wool": Look("#4a5146", 0.97, vary=0.14, grit=0.15, dirt=0.3, weave=0.6)}
    return s, looks, (1024, 1024)


# ---------------------------------------------------------------- the control room


def _screen_lines(d, x, y, w, h, colour, r, n=60, base=0.6, jump=None):
    """A curve of the last hour. `jump` is where it falls to nothing."""
    p, v = [], base
    for k in range(n + 1):
        v = min(0.95, max(0.1, v + r.uniform(-0.07, 0.07)))
        p.append((x + w * k / n, y + h * (1 - (v if jump is None or k / n < jump else 0.02))))
    for k in range(1, 4):
        d.line((x, y + h * k / 4, x + w, y + h * k / 4), fill="#1d2a33", width=2)
    d.line(p, fill=colour, width=5)


def _wall_picture():
    """Six screens, three by two, 1536 x 864 in all: what went off, storey by storey and minute by minute."""
    r = random.Random(77)
    q, d = drawing(1536, 864, "#05080b")
    W, H = 1024, 864  # of one screen, twice as large as it ends up
    ink, dim, red, amber, green = "#b9ccd6", "#54707e", "#e2452f", "#e0a030", "#4fbf7c"

    def head(n, text):
        x, y = n % 3 * W, n // 3 * H
        d.rectangle((x + 12, y + 12, x + W - 12, y + H - 12), fill="#0a1116")
        d.text((x + 44, y + 74), text, font=font(54), fill=ink, anchor="lm")
        d.text((x + W - 44, y + 74), "23:12", font=font(46, "Regular"), fill=dim, anchor="rm")
        d.line((x + 44, y + 122, x + W - 44, y + 122), fill="#21323c", width=3)
        return x, y

    x, y = head(0, "City, power")  # a net of lines, most of it dead
    at = [(x + 90 + (k % 7) * 138 + r.uniform(-38, 38), y + 210 + (k // 7) * 118 + r.uniform(-34, 34)) for k in range(35)]
    for a in range(35):
        for b in (a + 1, a + 7, a + 8):
            if b < 35 and (b % 7 or b - a == 7) and r.random() < 0.72:
                d.line((*at[a], *at[b]), fill="#27596b" if at[a][0] < x + 330 else "#5b211a", width=6)
    for px, py in at:
        c = green if px < x + 330 else red if r.random() < 0.8 else amber
        d.ellipse((px - 15, py - 15, px + 15, py + 15), fill=c)
    x, y = head(1, "Load, all halls")
    _screen_lines(d, x + 60, y + 170, W - 120, 270, green, r, base=0.7, jump=0.72)
    _screen_lines(d, x + 60, y + 500, W - 120, 270, amber, r, base=0.35)
    x, y = head(2, "Alarms")
    for k, (t, w, c) in enumerate((("23:11", "Mains lost", red), ("23:11", "Hall 2 on batteries", amber), ("23:10", "Hall 1 no answer", red), ("23:10", "Hall 3 no answer", red), ("23:09", "Movement, storey 14", amber), ("23:09", "Outer wall, west side", red), ("23:09", "Fire doors shut", amber), ("23:07", "Line to the harbour lost", red), ("23:07", "Line to the airport lost", red))):
        d.rectangle((x + 44, y + 150 + k * 74, x + 62, y + 206 + k * 74), fill=c)
        d.text((x + 90, y + 178 + k * 74), t, font=font(44, "Regular"), fill=dim, anchor="lm")
        d.text((x + 240, y + 178 + k * 74), w, font=font(46, "Regular"), fill=ink, anchor="lm")
    x, y = head(3, "Racks")
    for row in range(3):
        for k in range(9):
            a, b = x + 64 + k * 100, y + 170 + row * 215
            c = red if (row, k) in ((2, 6), (2, 7), (0, 1)) else amber if r.random() < 0.18 else "#1f6b45"
            d.rectangle((a, b, a + 84, b + 180), fill=c)
            for z in range(7):
                d.line((a + 8, b + 20 + z * 23, a + 76, b + 20 + z * 23), fill="#0a1116", width=4)
    x, y = head(4, "Batteries")
    d.rectangle((x + 100, y + 220, x + W - 130, y + 520), outline=ink, width=10)
    d.rectangle((x + W - 130, y + 310, x + W - 90, y + 430), fill=ink)
    d.rectangle((x + 126, y + 246, x + 126 + 440, y + 494), fill=amber)
    d.text((x + W / 2, y + 640), "38 min left", font=font(100), fill=ink, anchor="mm")
    d.text((x + W / 2, y + 746), "Cabinet 2: 214 °C", font=font(62, "Regular"), fill=red, anchor="mm")
    x, y = 2 * W, H  # the last one has lost its line
    d.rectangle((x + 12, y + 12, x + W - 12, y + H - 12), fill="#0b1a4a")
    d.text((x + W / 2, y + H / 2), "No signal", font=font(74, "Regular"), fill="#aab6d6", anchor="mm")
    return done(q)


def video_wall(tex):
    """Six screens at a wall, 300 x 172, the origin in the middle of its back."""
    s = Shape(1108)
    w, h = 99.0, 85.0
    for i in range(3):
        for j in range(2):
            x0, z0 = -1.5 * w + i * w, -h + j * h
            s.box((x0 + 0.3, 6, z0 + 0.3), (x0 + w - 0.3, 13, z0 + h - 0.3), "black", 0.5, 2, skip="-y")
            s.box((x0 + 30, 0, z0 + 24), (x0 + 69, 6.2, z0 + 60), "steel", 0.3, skip="-y")
            u, v = i / 3, j / 2
            o = s.box((x0 + 1.6, 13, z0 + 1.6), (x0 + w - 1.6, 13.2, z0 + h - 1.6), "x", 0, node="Glow", skip="-y-x+x-z+z")
            spread(o, lambda px, py, pz: ((1.5 * w + px) / (3 * w), (pz + h) / (2 * h)))
    s.pipe([(-60, 5, -84), (-61, 4, -96), (-60, 2, -110)], 1.1, "black", 8)
    s.pipe([(-52, 5, -84), (-50, 4, -96), (-53, 2, -110)], 0.8, "black", 8)
    s.pictures = {"Glow": {"emissive": _wall_picture()}}
    return s, {"black": Look("#131517", 0.4, dirt=0.3, smudge=0.2), "steel": ZINC, "x": BLACK}, (1536, 864)


# ---------------------------------------------------------------- spare parts and tools


def _server(s, x0, x1, y0, y1, z, high=4.4, turn=None, front="face"):
    """One machine as it is pushed into a rack, its front at y1."""
    s.box((x0, y0, z), (x1, y1, z + high), "case", 0.15, turn=turn)
    s.box((x0 + 0.6, y1, z + 0.4), (x1 - 0.6, y1 + 0.6, z + high - 0.4), front, 0.1, turn=turn)
    for k in range(9):
        a = x0 + 4 + k * (x1 - x0 - 8) / 9
        s.box((a, y1 + 0.55, z + 0.8), (a + (x1 - x0 - 8) / 9 - 0.7, y1 + 0.9, z + high - 0.8), "bay", 0.1, turn=turn)
    for x in (x0 + 0.8, x1 - 2.2):
        s.box((x, y1 + 0.5, z + 0.7), (x + 1.4, y1 + 2.0, z + high - 0.7), "steel", 0.2, turn=turn)


def _loop(s, x, y, z, r, stuff, seed, turns=5, thick=0.35):
    """A coiled cable that lies flat."""
    q = random.Random(seed)
    p = []
    for k in range(turns * 14):
        a = k / 14 * 2 * math.pi
        far = r * (1 + q.uniform(-0.05, 0.05)) - (k // 14) * 0.25
        p.append((x + far * math.cos(a), y + far * math.sin(a) * 0.9, z + thick + k / 14 * thick * 1.1 + q.uniform(0, 0.25)))
    s.pipe(p, thick, stuff, 6)


def shelf_spares(tex):
    """Steel shelves, 130 wide and 200 high, with machines, boxes and cables that wait to be needed."""
    s = Shape(1111)
    r = random.Random(12)
    for x in (-64, 64):
        for y in (2, 46):
            s.box((x - 1.6, y - 1.6, 0), (x + 1.6, y + 1.6, 200), "zinc", 0.2)
            for k in range(24):
                s.box((x - 0.4, y + (1.58 if y > 9 else -1.62), 8 + k * 8), (x + 0.4, y + (1.64 if y > 9 else -1.56), 10.4 + k * 8), "gap", 0)
    shelves = (14, 58, 102, 144, 186)
    for z in shelves:
        s.box((-65, 0.6, z - 3.4), (65, 47.6, z), "zinc", 0.25, 2)
    z = shelves[0]
    for k in range(5):  # machines in a pile, none quite over the other
        _server(s, -58, -14, 2, 44 + r.uniform(-3, 4), z + 0.1 + k * 4.7, turn=("z", r.uniform(-2.5, 2.5), (-36, 24, 0)))
    s.box((-4, 6, z), (54, 44, z + 30), "carton", 0.3, tint=(0.95, 0.95, 0.95))
    s.box((22, 5.9, z + 29.9), (28, 44.1, z + 30.1), "tape", 0)
    s.box((30, 44, z + 8), (48, 44.2, z + 20), "label", 0, skip="-y", fit=(0, 30, 48, 2, z + 8, z + 20))
    z = shelves[1]
    for k, c in enumerate(("bin1", "bin1", "bin2", "bin1", "bin2")):  # open boxes for small parts
        x = -61 + k * 24.6
        for lo, hi in (((x, 14, z), (x + 22.6, 44, z + 1)), ((x, 14, z), (x + 1, 44, z + 13)), ((x + 21.6, 14, z), (x + 22.6, 44, z + 13)), ((x, 14, z), (x + 22.6, 15, z + 15)), ((x, 43, z), (x + 22.6, 44.4, z + 7.5))):
            s.box(lo, hi, c, 0.3)
        s.box((x + 6, 44.3, z + 1.8), (x + 17, 44.6, z + 6), "label", 0, skip="-y", fit=(0, x + 6, x + 17, 2, z + 1.8, z + 6))
        for n in range(7):
            a, b, c2 = x + r.uniform(4, 17), r.uniform(18, 39), z + 1 + n * 1.1
            s.box((a - 3, b - 1.6, c2), (a + 3, b + 1.6, c2 + 1.4), r.choice(("steel", "bay", "green")), 0.1, turn=("z", r.uniform(0, 180), (a, b, 0)))
    z = shelves[2]
    for k, (x, c) in enumerate(((-46, "blue"), (-22, "yellow"), (3, "grey"), (4, "red"))):
        _loop(s, x, 24, z + (3.6 if k == 3 else 0), 10.5, c, 20 + k)
    for k in range(3):  # drives in their bags
        s.box((22 + k * 3.4, 10, z + 0.1), (24.8 + k * 3.4, 26, z + 11), "case", 0.3, turn=("y", -7, (24 + k * 3.4, 10, z)))
    s.box((38, 8, z), (60, 42, z + 21), "carton", 0.3, tint=(0.86, 0.84, 0.82), turn=("z", 5, (49, 25, 0)))
    z = shelves[3]
    _server(s, -56, -12, 2, 46, z + 0.1, 8.8)
    _server(s, -55, -11, 1, 43, z + 9.1, 8.8, turn=("z", 3, (-33, 24, 0)))
    for k in range(5):
        s.box((4 + k * 11, 6, z), (13.6 + k * 11, 40, z + 27 - k % 2 * 4), ("carton", "white", "carton", "carton", "white")[k], 0.25, tint=(0.9 + k % 3 * 0.05,) * 3)
        s.box((6 + k * 11, 40, z + 8), (11.6 + k * 11, 40.2, z + 13), "label", 0, skip="-y", fit=(0, 6 + k * 11, 11.6 + k * 11, 2, z + 8, z + 13))
    z = shelves[4]
    s.box((-60, 6, z), (-8, 44, z + 17), "carton", 0.3, turn=("z", -3, (-34, 25, 0)))
    s.lathe((26, 26, z), [(4, 0), (17, 0), (17, 1.2), (8, 1.4), (8, 15.6), (17, 15.8), (17, 17), (4, 17)], "case", 28)
    s.lathe((26, 26, z + 1.6), [(8, 0), (15, 0), (15.4, 1), (15.4, 12.6), (15, 13.8), (8, 13.8)], "yellow", 28)
    q, d = drawing(256, 170, "#cfcfc8")
    for k in range(3):
        d.rectangle((40, 50 + k * 70, 40 + (380, 300, 210)[k], 78 + k * 70), fill="#33383c")
    for k in range(34):
        d.rectangle((40 + k * 13, 262, 40 + k * 13 + (4, 8, 6)[k % 3], 318), fill="#1c1f21")
    looks = {"zinc": ZINC, "gap": GAP, "case": Look("#4a4e52", 0.38, 0.75, vary=0.06, scratch=0.3, smudge=0.3), "face": BLACK, "bay": Look("#2a2d30", 0.45, 0.3), "steel": STEEL,
             "carton": Look("#8c6b49", 0.92, vary=0.1, grit=0.08, dirt=0.3), "white": Look("#b4b5b0", 0.7, dirt=0.3), "tape": Look("#a78b5e", 0.3), "label": Look("#ffffff", 0.7, picture=art("server_label", done(q))),
             "bin1": Look("#27507a", 0.4, vary=0.05), "bin2": Look("#8d2f22", 0.4, vary=0.05), "green": Look("#23513a", 0.5), "blue": Look("#2b5590", 0.45), "yellow": Look("#a5842a", 0.45), "grey": Look("#83888a", 0.5), "red": Look("#8f2a20", 0.45)}
    return s, looks, (1024, 1024)


def bench_work(tex):
    """The workbench: a machine lies open under its lamp's place, tools hang above. 180 wide, the wall at y = 0."""
    s = Shape(1114)
    r = random.Random(8)
    s.box((-90, 2, 83), (90, 74, 87), "top", 0.5, 2, grain="x")
    for x in (-86, 86):
        for y in (6, 70):
            s.box((x - 2.5, y - 2.5, 0), (x + 2.5, y + 2.5, 83.2), "frame", 0.4, 2)
        s.box((x - 2, 8, 14), (x + 2, 68, 18), "frame", 0.3)
    s.box((-84, 5, 14), (84, 9, 19), "frame", 0.3)
    s.box((-84, 5, 76), (84, 8, 83), "frame", 0.3)
    s.box((-84, 68, 76), (84, 71, 83), "frame", 0.3)
    for k in range(3):  # drawers on the right
        s.box((40, 70.6, 28 + k * 16), (82, 72.8, 43 + k * 16), "frame", 0.4, 2)
        s.box((52, 72.6, 38.6 + k * 16), (70, 74.4, 40.4 + k * 16), "steel", 0.3)
    s.box((40, 10, 27), (82, 70.8, 76), "frame", 0.3)
    s.box((-60, 22, 86.95), (24, 70, 87.25), "mat", 0.1)
    # the board with the tools
    s.box((-90, 0, 96), (90, 1.6, 166), "board", 0.3)
    for i in range(29):
        for j in range(11):
            s.box((-87 + i * 6.1, 1.55, 99 + j * 6.1), (-86.1 + i * 6.1, 1.66, 99.9 + j * 6.1), "gap", 0, skip="-y+x-x+z-z")

    def hook(x, z):
        s.pipe([(x, 1.4, z + 0.6), (x, 4.4, z), (x, 5.2, z + 1.2)], 0.25, "steel", 6)

    for k in range(6):  # screwdrivers
        x, long = -80 + k * 6.6, 11 + k % 3 * 3
        hook(x, 151)
        s.lathe((x, 4.0, 148), [(0, 0), (1.3, 0.2), (1.5, 2), (1.2, 5), (1.45, 8), (1.0, 10), (0, 10.2)], "red" if k % 2 else "yellow", 10)
        s.rod((x, 4.0, 148 - long), (x, 4.0, 148.4), 0.32, "steel", 8)
    for k in range(4):  # pliers, open a little
        x = -32 + k * 12
        hook(x, 150)
        for side in (-1, 1):
            s.pipe([(x + side * 2.6, 3.4, 129), (x + side * 2.9, 3.4, 137), (x + side * 0.7, 3.4, 144)], [0.95, 0.9, 0.6], ("blue", "red", "blue", "yellow")[k], 8)
            s.pipe([(x + side * 0.7, 3.4, 144), (x - side * 0.8, 3.4, 147), (x - side * 0.3, 3.4, 152.4)], [0.8, 0.75, 0.35], "steel", 8)
    for k in range(7):  # spanners
        x, long = 22 + k * 6.4, 25 - k * 2.4
        hook(x, 156)
        s.box((x - 0.9, 2.6, 156 - long), (x + 0.9, 3.3, 155), "steel", 0.2)
        for z in (156, 156 - long):
            s.lathe((x, 2.5, z), [(1.0, 0), (2.1, 0), (2.1, 0.9), (1.0, 0.9)], "steel", 14, "y")
    for k, c in enumerate(("blue", "grey")):
        x = 72 + k * 9
        hook(x, 146)
        p = [(x + (5.6 - n * 0.02) * math.sin(n * 0.42) * 0.8, 3 + n * 0.028, 137 - 9.4 * math.cos(n * 0.42)) for n in range(62)]
        s.pipe(p, 0.36, c, 6)
    # the machine that was being mended: lid off, its inside in view
    t = ("z", -7, (-20, 46, 0))
    s.box((-42, 20, 87.3), (2, 68, 87.9), "case", 0.1, turn=t)
    for lo, hi in (((-42, 20, 87.3), (-41.3, 68, 96)), ((1.3, 20, 87.3), (2, 68, 96)), ((-42, 20, 87.3), (2, 20.7, 96)), ((-42, 66, 87.3), (2, 68, 96))):
        s.box(lo, hi, "case", 0.1, turn=t)
    s.box((-40, 23, 88), (-1, 50, 88.4), "green", 0, turn=t)
    for k in range(5):
        s.box((-39.4 + k * 7.8, 52, 88), (-33 + k * 7.8, 58, 94.6), "black", 0.4, turn=t)
        s.lathe((-36.2 + k * 7.8, 57.9, 91.3), [(0, 0), (0.9, 0), (0.9, 0.5), (0, 0.5)], "steel", 10, "y", turn=None)
    for x in (-33, -14):
        for k in range(9):
            s.box((x, 30 + k * 1.2, 88.4), (x + 9, 30.5 + k * 1.2, 94), "steel", 0, turn=t)
        for k in range(4):
            s.box((x - 4 + (k > 1) * 14.6 + k % 2 * 1.4, 27, 88.4), (x - 3.4 + (k > 1) * 14.6 + k % 2 * 1.4, 43, 91.6), "chip", 0, turn=t)
    for n, c in enumerate(("red", "yellow", "black", "black")):
        s.pipe([(-8 + n, 24, 89), (-3 + n, 34, 94 + n * 0.4), (-2.4 + n * 0.6, 44, 91), (-8 + n, 51, 91)], 0.28, c, 6, turn=None)
    s.box((8, 14, 87.1), (54, 62, 87.9), "case", 0.15, turn=("z", 21, (30, 40, 0)))  # its lid
    for k in range(9):  # screws in a dish, and what was in the hand
        x, y = 30 + r.uniform(-3, 3), 62 + r.uniform(-3, 3)
        s.lathe((x, y, 88.2), [(0, 0), (0.5, 0), (0.5, 0.35), (0, 0.4)], "steel", 6)
    s.lathe((30, 62, 87.9), [(0, 0), (4.8, 0), (5.4, 1.5), (5.1, 1.5), (4.6, 0.3), (0, 0.3)], "steel", 24)
    s.rod((-62, 60, 88.4), (-51, 66, 88.4), 1.3, "yellow", 10, 0.4)
    s.rod((-51, 66, 88.4), (-41, 71.4, 88.4), 0.32, "steel", 8)
    s.box((-82, 18, 87), (-64, 42, 100), "black", 1.0, 3)  # the supply for the test, its face dead
    s.box((-80, 41.9, 91), (-70, 42.3, 97), "gap", 0.1)
    for k in range(3):
        s.lathe((-68, 42, 89.6 + k * 3.6), [(0, 0), (1.1, 0), (1.0, 1.4), (0, 1.5)], "steel", 12, "y")
    s.box((56, 20, 87), (78, 36, 88.4), "page", 0.1, turn=("z", -12, (67, 28, 0)))
    s.lathe((78, 56, 87), [(0, 0), (4, 0), (4.2, 0.6), (4.2, 9.6), (3.8, 9.6), (3.7, 1.2), (0, 1.0)], "mug", 20)
    s.pipe([(81.8, 56, 89.2), (85, 56, 90), (85, 56, 94), (81.8, 56, 95)], 0.55, "mug", 8)
    looks = {"top": Look("#8a6d4b", 0.6, vary=0.18, grit=0.15, dirt=0.5, scratch=0.5), "frame": coat("#33434c", 0.42, grime=0.3, scratch=0.35, wear=0.25), "board": coat("#2f3a3f", 0.6, grime=0.35, scratch=0.2), "gap": GAP, "steel": STEEL, "mat": Look("#22485c", 0.8, vary=0.06, dirt=0.3),
             "red": Look("#97281c", 0.38), "yellow": Look("#b08a1f", 0.38), "blue": Look("#24507e", 0.4), "grey": Look("#8a8f91", 0.45), "case": Look("#777d81", 0.32, 0.9, vary=0.06, scratch=0.35, smudge=0.35), "green": Look("#1f4a35", 0.45, speckle=("#8a8f88", 0.5, 0.3)),
             "chip": Look("#1d5a3a", 0.4), "black": BLACK, "page": Look("#c9c8c0", 0.85, vary=0.06), "mug": Look("#6d2f26", 0.25)}
    return s, looks, (1024, 1024)


# ---------------------------------------------------------------- fire


def gas_bottles(tex):
    """Four red bottles that were meant to choke a fire, their pipes joined above. 150 wide, the wall at y = 0."""
    s = Shape(1118)
    for n in range(4):
        x, y = -54 + n * 36, 18
        s.lathe((x, y, 0), [(0, 1.5), (9, 1.5), (13, 0.2), (14.6, 1.6), (15, 5), (15, 118), (14.2, 126), (11.4, 133), (7, 138), (4.4, 140), (4.4, 143.6), (0, 143.6)], "red", 32)
        s.lathe((x, y, 143.4), [(0, 0), (2.8, 0), (2.8, 5), (3.8, 5.4), (3.8, 9), (2.2, 10), (2.2, 13), (0, 13)], "brass", 16)
        s.box((x - 2.2, y + 2.6, 145), (x + 2.2, y + 6, 150), "steel", 0.4, 2)
        s.pipe([(x, y - 3, 148), (x, y - 9, 149), (x, y - 11.4, 154), (x, y - 11.6, 172)], [1.3, 1.5, 1.5, 1.3], "hose", 10)
        s.lathe((x, y + 0.1, 100), [(15.05, 0), (15.15, 0), (15.15, 16), (15.05, 16)], "band", 32)
        wrap(s, (x, y, 0), 15.25, 62, 88, 55, 125, "label", 10)
        s.lathe((x + 6.6, y + 4, 143), [(0, 0), (2.7, 0), (2.7, 1.8), (0, 1.8)], "steel", 16, "y")
    s.rod((-70, 6.6, 172), (74, 6.6, 172), 2.7, "pipe", 16)
    s.pipe([(74, 6.6, 172), (77.6, 6.6, 173), (79, 6.6, 177), (79, 6.6, 236)], 2.7, "pipe", 14)
    for z in (46, 112):
        s.box((-73, 0, z), (73, 3, z + 5), "zinc", 0.3)
        for n in range(4):
            x = -54 + n * 36
            s.pipe([(x + 15.8 * math.cos(a), 18 + 15.8 * math.sin(a), z + 2.5) for a in np.linspace(math.pi, 0, 13)], 0.7, "zinc", 6)
            for k in (-1, 1):
                s.rod((x + k * 15.8, 2, z + 2.5), (x + k * 15.8, 18, z + 2.5), 0.7, "zinc", 8)
    q, d = drawing(256, 220, "#d3cfc4")
    d.rectangle((0, 0, 512, 110), fill="#8f1d14")
    d.text((256, 58), "FIRE GAS", font=font(76), fill="#eeeae0", anchor="mm")
    for k, w in enumerate((420, 380, 430, 260)):
        d.rectangle((44, 160 + k * 60, 44 + w, 182 + k * 60), fill="#3a3a38")
    looks = {"red": coat("#8c1a12", 0.34, grime=0.3, scratch=0.25, wear=0.15), "brass": Look("#9c7a3c", 0.32, 0.95, vary=0.1), "steel": STEEL, "hose": RUBBER, "band": Look("#8f9496", 0.4), "pipe": coat("#7c1b14", 0.4, grime=0.3), "zinc": ZINC, "label": Look("#ffffff", 0.5, dirt=0.2, picture=art("server_gas", done(q)))}
    return s, looks, (1024, 1024)


def ups_burnt(tex):
    """A battery cabinet that burnt from inside: its door hangs by one hinge, the trays are black and swollen."""
    s = Shape(1121)
    r = random.Random(4)
    for lo, hi in (((-30, -42, 6), (30, -40.6, 160)), ((-30, -42, 6), (-28.8, 38, 160)), ((28.8, -42, 6), (30, 38, 160)), ((-30, -42, 158.4), (30, 38, 160)), ((-30, -42, 6), (30, 38, 7.6))):
        s.box(lo, hi, "burnt", 0.3)
    s.box((-29, -41, 0), (29, 37, 6.2), "soot", 0)
    for k in range(5):
        z = 10 + k * 29
        s.box((-28.6, -38, z), (28.6, 34, z + 1.4), "burnt", 0.2, turn=("x", r.uniform(-3, 1), (0, -38, z)))
        for n in range(4):
            if (k, n) in ((3, 1), (4, 2), (4, 3)):
                continue
            x, sink, high = -21 + n * 14, r.uniform(-3, 5), r.uniform(15, 20)
            s.box((x - 6.3, -34, z + 1.2), (x + 6.3, 24 + sink, z + 1.2 + high), "melted" if r.random() < 0.6 else "soot", 1.6, 3, taper=(r.uniform(0.75, 1.12), r.uniform(0.85, 1.0)), turn=("y", r.uniform(-5, 5), (x, 0, z)))
            for c in (-3, 3):
                s.lathe((x + c, 14 + sink, z + 1.0 + high), [(0, 0), (1.0, 0), (0.9, 1.4), (0, 1.5)], "copper", 8)
        s.pipe([(-24, 20, z + 20), (-12, 27 + r.uniform(-3, 5), z + 17), (4, 24, z + 21), (22, 30, z + 14 + r.uniform(-4, 4))], 0.6, "copper", 6)
    n = 9  # the door: bent by the heat
    for side in (0.0, 1.6):
        rows = [[(-28.8 + 57 * i / n, 38.4 + side + 2.8 * math.sin(math.pi * i / n) * math.sin(2.6 * j / 14), 8 + 150 * j / 14) for i in range(n + 1)] for j in range(15)]
        s.grid(rows, "burnt", turn=around(("z", 118, (-29.4, 39, 0))))
    s.box((-16, 40.9, 118), (16, 42.6, 142), "melted", 1.4, 3, turn=("z", 118, (-29.4, 39, 0)))
    for k in range(26):  # what ran and fell out of it
        a, far = r.uniform(0.2, 2.9), r.uniform(2, 34)
        x, y, w = far * math.cos(a), 36 + far * math.sin(a), r.uniform(1.2, 4.6)
        s.box((x - w, y - w * 0.7, 0), (x + w, y + w * 0.7, r.uniform(0.6, 2.6)), r.choice(("soot", "melted", "burnt")), 0.5, 2, taper=(0.6, 0.6), turn=("z", r.uniform(0, 180), (x, y, 0)))
    looks = {"burnt": Look("#3b3430", 0.8, 0.2, vary=0.45, grit=0.35, dirt=0.6), "soot": Look("#121110", 0.97, vary=0.3, grit=0.4), "melted": Look("#23211f", 0.4, vary=0.35, grit=0.25, dirt=0.4), "copper": Look("#5a3a28", 0.55, 0.7, vary=0.4)}
    return s, looks, (512, 1024)


# ---------------------------------------------------------------- signs


def _plate_sign(seed, name, w, h, picture):
    s = Shape(seed)
    s.box((-w, 0, -h), (w, 1.0, h), "edge", 0.25, 2)
    s.box((-w + 0.3, 1.0, -h + 0.3), (w - 0.3, 1.08, h - 0.3), "face", 0, skip="-y", fit=(0, -w + 0.3, w - 0.3, 2, -h + 0.3, h - 0.3))
    for x in (-w + 2, w - 2):
        for z in (-h + 2, h - 2):
            s.lathe((x, 1.0, z), [(0.7, 0), (0.6, 0.3), (0, 0.4)], "steel", 10, "y")
    return s, {"edge": ALU, "steel": STEEL, "face": Look("#ffffff", 0.45, dirt=0.25, smudge=0.2, picture=art(name, picture))}, (512, 512)


def sign_hall(tex):
    """Beside the door of the hall. 44 x 30, the origin in the middle of its back."""
    q, d = drawing(704, 480, "#1d3442")
    d.text((90, 210), "12", font=font(300), fill="#dfe4e2", anchor="lm")
    d.text((520, 150), "Server hall", font=font(112), fill="#dfe4e2", anchor="lm")
    d.text((520, 270), "No drinks. No dust.", font=font(70, "Regular"), fill="#9fb2ba", anchor="lm")
    d.line((90, 420, 1318, 420), fill="#4f6a76", width=6)
    d.text((90, 540), "Fire gas: leave at once when the horn sounds.", font=font(56, "Regular"), fill="#e0b04a", anchor="lm")
    d.text((90, 660), "Shut the door behind you.", font=font(56, "Regular"), fill="#9fb2ba", anchor="lm")
    d.text((90, 780), "Night desk: 12 00", font=font(56, "Regular"), fill="#9fb2ba", anchor="lm")
    return _plate_sign(1125, "server_hall", 22, 15, done(q))


def sign_batteries(tex):
    """At the door of the batteries."""
    q, d = drawing(480, 480, "#c79a1e")
    d.rectangle((26, 26, 934, 934), outline="#191713", width=14)
    q.paste(warning(256).convert("RGB").resize((420, 420)), (270, 70))
    d.text((480, 620), "BATTERIES", font=font(130), fill="#191713", anchor="mm")
    d.text((480, 760), "480 volts. No flame.", font=font(74, "Regular"), fill="#191713", anchor="mm")
    return _plate_sign(1126, "server_batteries", 15, 15, done(q))
