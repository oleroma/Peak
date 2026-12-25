"""Draws the pictures that the far city and the night sky are made of, into Assets/Built/Sky:

    /opt/bl/bin/python Tools/assets/build_sky.py            all of them
    /opt/bl/bin/python Tools/assets/build_sky.py Lights     only that one

Facades and Parts are one atlas of eight strips, each 16 windows wide and 4 storeys high, and the last one a roof. A strip is drawn as
a height map in centimetres with a brightness for each material. Then light falls on it from five sides, with the shadows that
frames, balconies and ledges throw. The shader mixes the five for the moon, the sky, the street lamps and the fires around.
Facades: light from above, from below, from the left and from the right. Parts: windows, light from the front, what mirrors, paint.
Lights holds a window in every pixel: its colour, and a number by which windows differ. Four strips: offices and flats with
power, offices and flats without. Billows is smoke: how thick, how much a billow stands out, and which way it faces.
Clouds is a photographed sky, see Assets/manifest/sky.json, cut off at the horizon, its alpha what is thick enough to be lit from below.
"""
import pathlib
import sys

import numpy as np
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = ROOT / "Assets" / "Built" / "Sky"
CELL, COLUMNS, ROWS, MORE = 64, 16, 4, 3  # pixels per window, windows and storeys in a strip, and how much finer it is drawn

# The width of a window with its share of wall and the height of a storey, cm. The same numbers stand in peak_skyline.py.
BAY = (300, 360, 360, 320, 300, 240, 400, 640)
STOREY = (380, 370, 360, 290, 310, 370, 400, 640)


def noise(shape, cells, seed):
    """Smooth and without a seam: cells is how many bumps fit in each direction."""
    grid = np.random.default_rng(seed).random(cells).astype(np.float32)
    out = grid
    for axis in (0, 1):
        at = (np.arange(shape[axis]) + 0.5) * cells[axis] / shape[axis] - 0.5
        low = np.floor(at).astype(int)
        t = (at - low).astype(np.float32)
        t = t * t * (3 - 2 * t)
        t = t[:, None] if axis == 0 else t[None, :]
        out = np.take(out, low % cells[axis], axis) * (1 - t) + np.take(out, (low + 1) % cells[axis], axis) * t
    return out


def layered(shape, cells, seed, octaves):
    total = sum(0.5 ** n * noise(shape, (cells[0] * 2 ** n, cells[1] * 2 ** n), seed + n) for n in range(octaves))
    return (total - total.min()) / (total.max() - total.min())


class Strip:
    """One kind of front, looked at straight on. x runs to the right and y up, both in cm."""

    def __init__(self, kind):
        self.kind, self.luck = kind, np.random.default_rng(100 + kind)
        self.bay, self.storey = BAY[kind], STOREY[kind]
        self.w, self.h = CELL * COLUMNS * MORE, CELL * ROWS * MORE
        self.wide, self.tall = self.bay * COLUMNS, self.storey * ROWS
        shape = (self.h, self.w)
        self.high = np.zeros(shape, np.float32)       # cm out of the wall
        self.pale = np.full(shape, 0.5, np.float32)   # brightness of the material
        self.window = np.zeros(shape, np.float32)     # light from inside comes through
        self.gloss = np.zeros(shape, np.float32)      # mirrors
        self.paint = np.ones(shape, np.float32)       # takes the colour of the house

    def cut(self, x0, x1, y0, y1):
        a, b = round(x0 / self.wide * self.w), round(x1 / self.wide * self.w)
        c, d = round((1 - y1 / self.tall) * self.h), round((1 - y0 / self.tall) * self.h)
        return slice(max(c, 0), max(d, max(c, 0) + 1)), slice(max(a, 0), max(b, max(a, 0) + 1))

    def box(self, x0, x1, y0, y1, high=None, pale=None, paint=None, window=None, gloss=None):
        at = self.cut(x0, x1, y0, y1)
        for field, value in ((self.high, high), (self.pale, pale), (self.paint, paint), (self.window, window), (self.gloss, gloss)):
            if value is not None:
                field[at] = value

    def pane(self, x0, x1, y0, y1, deep, frame=6, pale=0.45, bars=(), rungs=(), lit=1.0):
        """Glass in a frame, with bars at these shares of its width and rungs at these of its height."""
        self.box(x0, x1, y0, y1, -deep + 4, pale, 0.0, 0.0, 0.0)
        xs, ys = [x0, *[x0 + (x1 - x0) * b for b in bars], x1], [y0, *[y0 + (y1 - y0) * r for r in rungs], y1]
        for a, b in zip(xs, xs[1:]):
            for c, d in zip(ys, ys[1:]):
                self.box(a + frame * (1 if a == x0 else .5), b - frame * (1 if b == x1 else .5), c + frame * (1 if c == y0 else .5), d - frame * (1 if d == y1 else .5),
                         -deep, 0.05, 0.0, lit, 1.0)

    def cells(self):
        for row in range(ROWS):
            for column in range(COLUMNS):
                yield column, row, column * self.bay, row * self.storey


def glass_tower(s):
    s.box(0, s.wide, 0, s.tall, 0, 0.10, 0.4, 0.0, 1.0)
    for column, row, x, y in s.cells():
        for half in (0, 150):
            s.box(x + half, x + half + 150, y + 75, y + 380, -4, 0.05, 0.0, 1.0, 1.0)
            s.box(x + half - 3, x + half + 4, y, y + 380, 9, 0.35, 0.3, 0.0, 0.3)
        s.box(x, x + 300, y + 71, y + 77, 5, 0.3, 0.3, 0.0, 0.3)
        s.box(x, x + 300, y, y + 6, 12, 0.35, 0.3, 0.0, 0.3)
        if s.luck.random() < 0.05:  # a blind panel
            s.box(x + 4, x + 146, y + 77, y + 379, 0, 0.18, 0.4, 0.0, 0.6)


def ribbon_office(s):
    s.box(0, s.wide, 0, s.tall, 0, 0.55, 1.0)
    for column, row, x, y in s.cells():
        s.pane(x, x + 360, y + 95, y + 285, 22, 7, 0.22, (1 / 3, 2 / 3))
        s.box(x, x + 360, y + 86, y + 96, 7, 0.62, 1.0)
        s.box(x + 357, x + 360, y + 285, y + 460, -2, 0.3, 1.0)
        if column % 4 == 0:
            s.box(x - 16, x + 16, y, y + 370, 5, 0.58, 1.0, 0.0, 0.0)
        if s.luck.random() < 0.25:  # a blind on the outside, half down
            drop = s.luck.uniform(30, 150)
            s.box(x + 8, x + 118, y + 278 - drop, y + 278, -16, 0.5, 0.0, 0.25, 0.0)
    s.box(0, 14, 0, s.tall, 5, 0.58, 1.0, 0.0, 0.0)


def grid_office(s):
    s.box(0, s.wide, 0, s.tall, 42, 0.6, 1.0)
    for column, row, x, y in s.cells():
        s.box(x + 34, x + 326, y + 38, y + 322, -4, 0.45, 1.0)
        s.pane(x + 34, x + 326, y + 112, y + 318, 14, 8, 0.2, (0.5,), (0.74,))
        s.box(x + 34, x + 326, y + 104, y + 112, 6, 0.5, 1.0)
        s.box(x + 326 + 32, x + 360, y, y + 360, 39, 0.4, 1.0)
        if s.luck.random() < 0.10:
            s.box(x + 60, x + 150, y + 60, y + 104, 26, 0.65, 0.0)


def balcony_slab(s):
    s.box(0, s.wide, 0, s.tall, 0, 0.6, 1.0)
    for column, row, x, y in s.cells():
        s.box(x + 318, x + 320, y, y + 290, -2, 0.3, 1.0)
        s.box(x, x + 320, y - 1, y + 2, -2, 0.3, 1.0)
        place = column % 4
        if place in (0, 3):
            s.pane(x + 80, x + 240, y + 88, y + 240, 14, 8, 0.75, (0.36,) if place else (0.64,))
            s.box(x + 74, x + 246, y + 80, y + 88, 8, 0.6, 0.0)
        else:
            s.box(x, x + 320, y, y + 290, -22, 0.4, 1.0)
            door = x + 30 if place == 1 else x + 200
            s.pane(door, door + 90, y + 16, y + 236, 34, 9, 0.75)
            pane = x + 140 if place == 1 else x + 30
            s.pane(pane, pane + 150, y + 92, y + 236, 34, 9, 0.75, (0.5,))
    for row in range(ROWS):
        for column in range(1, COLUMNS, 4):
            x, y = column * s.bay, row * s.storey
            s.box(x - 12, x + 652, y - 10, y + 8, 128, 0.62, 1.0, 0.0, 0.0)
            solid = s.luck.random() < 0.8
            s.box(x - 6, x + 646, y + 8, y + 104, 126 if solid else 4, 0.66 if solid else 0.3, 0.5, 0.0, 0.0)
            if not solid:
                for n in range(0, 650, 22):
                    s.box(x + n, x + n + 4, y + 8, y + 104, 124, 0.2, 0.0, 0.0, 0.0)
            s.box(x - 6, x + 646, y + 104, y + 110, 128, 0.35, 0.0, 0.0, 0.0)
            s.box(x + 316, x + 324, y + 8, y + 280, 118, 0.6, 1.0, 0.0, 0.0)
            for _ in range(int(s.luck.integers(0, 3))):  # what people keep out there
                at = x + s.luck.uniform(20, 560)
                s.box(at, at + s.luck.uniform(30, 90), y + 110, y + 110 + s.luck.uniform(10, 90), 60, s.luck.uniform(0.15, 0.7), 0.0, 0.0, 0.0)


def flats(s):
    s.box(0, s.wide, 0, s.tall, 0, 0.5, 1.0)
    brick = np.indices(s.high.shape)
    s.pale += 0.05 * ((brick[0] // 3) % 2)
    for column, row, x, y in s.cells():
        wide = 118 if column % 3 else 150
        a = x + 150 - wide / 2
        s.pane(a, a + wide, y + 86, y + 236, 20, 8, 0.8 if s.luck.random() < 0.85 else 0.25, (0.5,), (0.68,) if column % 3 == 2 else ())
        s.box(a - 10, a + wide + 10, y + 76, y + 86, 9, 0.7, 0.2)
        s.box(a - 10, a + wide + 10, y + 236, y + 256, 3, 0.6, 0.5)
        luck = s.luck.random()
        if luck < 0.16:
            s.box(a + 18, a + 92, y + 28, y + 76, 34, 0.75, 0.0)
            s.box(a + 28, a + 66, y + 34, y + 70, 30, 0.3, 0.0)
        elif luck < 0.30:  # an outside blind
            s.box(a + 6, a + wide - 6, y + 230 - s.luck.uniform(30, 130), y + 230, -8, 0.55, 0.0, 0.15, 0.0)
    for x in (4 * 300 - 8, 12 * 300 - 8):
        s.box(x, x + 13, 0, s.tall, 13, 0.4, 0.3, 0.0, 0.0)
    for y in range(0, s.tall, s.storey):
        s.box(0, s.wide, y - 3, y + 3, 2, 0.45, 1.0)


def old_front(s):
    s.box(0, s.wide, 0, s.tall, 0, 0.5, 1.0)
    for y in range(0, s.tall, 28):  # courses of stone
        s.box(0, s.wide, y, y + 2, -2, 0.36, 1.0)
    for column, row, x, y in s.cells():
        a = x + 66
        s.box(a - 16, a + 124, y + 62, y + 316, 7, 0.68, 0.6)
        s.pane(a, a + 108, y + 72, y + 296, 24, 8, 0.75 if s.luck.random() < 0.8 else 0.3, (0.5,), (0.7,))
        s.box(a - 24, a + 132, y + 60, y + 72, 18, 0.7, 0.6)
        if row % 2:
            s.box(a - 26, a + 134, y + 316, y + 330, 24, 0.7, 0.6)
        else:
            s.box(a + 40, a + 68, y + 298, y + 328, 14, 0.7, 0.6)
        if s.luck.random() < 0.07:
            s.box(a + 14, a + 84, y + 72, y + 116, 34, 0.7, 0.0, 0.0, 0.0)
    for row in range(ROWS):
        y = row * s.storey
        out = 34 if row == 0 else 16
        s.box(0, s.wide, y - 12, y + 10, out, 0.62, 0.8)
        s.box(0, s.wide, y - 24, y - 12, out * 0.5, 0.55, 0.8)


def blank(s):
    """Two storeys of concrete panels, for walls without windows, and two of louvres, for the plant on the roof."""
    s.box(0, s.wide, 0, s.tall, 0, 0.5, 1.0)
    for column, row, x, y in s.cells():
        if row < 2:
            s.pale[s.cut(x, x + 400, y, y + 400)] *= s.luck.uniform(0.9, 1.08)
            s.box(x + 396, x + 400, y, y + 400, -3, 0.25, 1.0)
            s.box(x, x + 400, y, y + 4, -3, 0.25, 1.0)
            for tie in (90, 310):
                s.box(x + tie, x + tie + 7, y + 200, y + 207, -3, 0.2, 1.0)
            if s.luck.random() < 0.08:
                s.box(x + 150, x + 230, y + 250, y + 310, 5, 0.3, 0.0)
        else:
            s.box(x, x + 400, y, y + 400, 0, 0.35, 0.7)
            for n in range(10, 390, 19):
                s.box(x + 14, x + 386, y + n, y + n + 9, -9, 0.12, 0.3)
            s.box(x - 5, x + 8, y, y + 400, 6, 0.4, 0.7)


def roof(s):
    """A hundred metres of flat roofs from above, y to the north: felt in lanes, gravel, machines, pipes, hatches and puddles."""
    s.box(0, s.wide, 0, s.tall, 0, 0.33, 0.2)
    s.pale += 0.16 * (layered(s.high.shape, (12, 48), 7, 4) - 0.5)
    for y in range(0, s.tall, 100):
        s.box(0, s.wide, y, y + 5, 1, 0.24, 0.2)
    for _ in range(26):  # patches of newer felt
        x, y = s.luck.uniform(0, s.wide - 600), s.luck.uniform(0, s.tall - 400)
        s.box(x, x + s.luck.uniform(100, 600), y, y + s.luck.uniform(100, 380), 1.5, s.luck.uniform(0.18, 0.5), 0.0)
    wet = layered(s.high.shape, (6, 24), 77, 3) > 0.76
    s.pale[wet] = 0.10
    s.gloss[wet] = 0.8
    for _ in range(34):  # pipes and ducts
        x, y, reach = s.luck.uniform(0, s.wide), s.luck.uniform(60, s.tall - 60), s.luck.uniform(300, 1500)
        thick, high = (14, 20) if s.luck.random() < 0.6 else (55, 60)
        if s.luck.random() < 0.5:
            s.box(x, min(x + reach, s.wide), y, y + thick, high, 0.5, 0.0, 0.0, 0.0)
        else:
            s.box(x, x + thick, y, min(y + reach * 0.6, s.tall), high, 0.5, 0.0, 0.0, 0.0)
    for _ in range(42):  # machines, most with fans
        x, y = s.luck.uniform(80, s.wide - 420), s.luck.uniform(80, s.tall - 420)
        a, b, high = s.luck.uniform(110, 330), s.luck.uniform(90, 240), s.luck.uniform(70, 190)
        s.box(x, x + a, y, y + b, high, s.luck.uniform(0.35, 0.65), 0.0, 0.0, 0.0)
        s.box(x + 6, x + a - 6, y + 6, y + b - 6, high - 3, 0.42, 0.0)
        for n in range(int(a // 95)):
            cx, cy, r = x + (n + .5) * a / max(int(a // 95), 1), y + b / 2, min(b, 90) * 0.4
            at = s.cut(cx - r, cx + r, cy - r, cy + r)
            grid = np.indices(s.high[at].shape).astype(np.float32)
            inside = np.hypot(*(grid[k] / max(grid.shape[k + 1] - 1, 1) * 2 - 1 for k in (0, 1))) < 0.95
            s.high[at] = np.where(inside, high - 22, s.high[at])
            s.pale[at] = np.where(inside, 0.10, s.pale[at])
    for _ in range(12):  # skylights
        x, y = s.luck.uniform(80, s.wide - 420), s.luck.uniform(80, s.tall - 300)
        s.box(x - 14, x + 254, y - 14, y + 134, 40, 0.5, 0.0, 0.0, 0.0)
        s.box(x, x + 240, y, y + 120, 34, 0.06, 0.0, 0.0, 1.0)


def shine(high, x_cm, y_cm, lights):
    """How much of each light arrives, against a bare flat wall. Lights point to where they come from: x right, y up, z out."""
    soft = high
    for axis in (0, 1):
        soft = (np.roll(soft, 1, axis) + 2 * soft + np.roll(soft, -1, axis)) / 4
    slope_x = (np.roll(soft, -1, 1) - np.roll(soft, 1, 1)) / (2 * x_cm)
    slope_y = -(np.roll(soft, -1, 0) - np.roll(soft, 1, 0)) / (2 * y_cm)
    size = np.sqrt(slope_x ** 2 + slope_y ** 2 + 1)
    total, bare, most = np.zeros_like(high), 0.0, float(high.max())
    for x, y, z in lights:
        n = np.sqrt(x * x + y * y + z * z)
        x, y, z = x / n, y / n, z / n
        level = max(np.hypot(x, y), 1e-4)
        free = np.ones_like(high)
        reach = min((most - float(high.min())) * level / z, 900.0)
        for s in np.geomspace(1.5, max(reach / min(x_cm, y_cm), 2.0), 13):
            over = np.roll(high, (round(s * min(x_cm, y_cm) * y / level / y_cm), -round(s * min(x_cm, y_cm) * x / level / x_cm)), (0, 1))
            free = np.minimum(free, np.clip((high + s * min(x_cm, y_cm) * z / level - over) / 3.0 + 0.5, 0, 1))
        total += np.clip((-slope_x * x - slope_y * y + z) / size, 0, None) * free
        bare += z
    return total / bare


def smaller(field):
    h, w = field.shape
    return field.reshape(h // MORE, MORE, w // MORE, MORE).mean((1, 3))


ABOVE = [(x, y, z) for x in (-0.8, 0.0, 0.8) for y, z in ((0.5, 0.9), (1.0, 0.6), (1.5, 0.35))]
BELOW = [(x, -y, z) for x in (-0.9, 0.0, 0.9) for y, z in ((0.7, 0.8), (1.4, 0.5))]
LEFT = [(-1.0, y, z) for y in (-0.15, 0.3) for z in (0.35, 0.7)]
RIGHT = [(-x, y, z) for x, y, z in LEFT]


def draw_facades():
    """Both halves of the atlas."""
    first, second = [], []
    for kind, draw in enumerate((glass_tower, ribbon_office, grid_office, balcony_slab, flats, old_front, blank, roof)):
        s = Strip(kind)
        draw(s)
        # Rain leaves streaks under everything that stands out, and soot settles in the corners.
        streaks = layered(s.high.shape, (3, 96), 40 + kind, 2) * layered(s.high.shape, (4, 12), 60 + kind, 3)
        blotches = layered(s.high.shape, (8, 32), 80 + kind, 4)
        s.pale *= 1.0 if kind == 7 else (1.0 - 0.35 * np.clip(streaks * 2.2 - 0.7, 0, 1)) * (0.86 + 0.28 * blotches)
        x_cm, y_cm = s.wide / s.w, s.tall / s.h
        above = shine(s.high, x_cm, y_cm, ABOVE)
        if kind == 7:  # on a roof: the sky, the moon where it stands in the game, fires to the west and to the east
            parts = [above, shine(s.high, x_cm, y_cm, [(-0.522, 0.668, 0.53)]), shine(s.high, x_cm, y_cm, LEFT), shine(s.high, x_cm, y_cm, RIGHT)]
        else:
            parts = [above, shine(s.high, x_cm, y_cm, BELOW), shine(s.high, x_cm, y_cm, LEFT), shine(s.high, x_cm, y_cm, RIGHT)]
        first.append(np.stack([smaller(np.clip(part * s.pale * 0.5, 0, 1)) for part in parts], -1))
        second.append(np.stack([smaller(f) for f in (s.window, s.pale * np.clip(above, 0.35, 1.15), s.gloss, s.paint)], -1))
        print("strip", kind, first[-1].mean((0, 1)).round(3), second[-1].mean((0, 1)).round(3), flush=True)
    save("Facades", np.concatenate(first))
    save("Parts", np.concatenate(second))


# --- windows with light in them --------------------------------------------------------------------------------------

def kelvin(t):
    """The colour of a lamp of this temperature, linear, equally bright for all."""
    t = np.asarray(t, np.float32) / 100.0
    r = np.where(t <= 66, 1.0, 1.292936 * np.power(np.maximum(t - 60, 1e-3), -0.1332047592))
    g = np.where(t <= 66, 0.39008158 * np.log(t) - 0.63184144, 1.129890861 * np.power(np.maximum(t - 60, 1e-3), -0.0755148492))
    b = np.where(t >= 66, 1.0, np.where(t <= 19, 0.0, 0.543206789 * np.log(np.maximum(t - 10, 1e-3)) - 1.19625409))
    rgb = np.clip(np.stack([r, g, b], -1), 0, 1) ** 2.2
    return rgb / (rgb @ np.array([0.2126, 0.7152, 0.0722], np.float32))[..., None]


LIGHT_ROWS, LIGHT_COLUMNS = 128, 512
BRIGHTEST = 4.0  # what white in Lights.png stands for


def lit_windows(offices, power, seed):
    luck = np.random.default_rng(seed)
    shape = (LIGHT_ROWS, LIGHT_COLUMNS)
    light, warmth = np.zeros(shape, np.float32), np.full(shape, 4000.0, np.float32)
    blue = np.zeros(shape, bool)
    if offices:
        for row in range(LIGHT_ROWS):
            kind = luck.random()
            tone, level = luck.choice([3400, 3800, 4200, 5000], p=[.25, .35, .3, .1]), np.exp(luck.normal(-0.75, 0.45))
            warmth[row] = tone
            if power and kind < 0.17:  # a whole floor, with a dark corner or two
                light[row] = level
                for _ in range(luck.integers(4, 12)):
                    a = luck.integers(0, LIGHT_COLUMNS)
                    light[row, a:a + luck.integers(2, 14)] = 0.0
            elif power and kind < 0.55:  # some rooms on it
                for _ in range(luck.integers(4, 16)):
                    a = luck.integers(0, LIGHT_COLUMNS)
                    light[row, a:a + luck.integers(1, 12)] = level * np.exp(luck.normal(0, 0.35))
            else:  # what always stays on
                light[row, luck.random(LIGHT_COLUMNS) < (0.02 if power else 0.004)] = 0.35 * level
        light *= np.exp(luck.normal(0, 0.12, shape))
    else:
        # A flat has two or three windows side by side, and rarely light in all of them.
        for row in range(LIGHT_ROWS):
            column = 0
            while column < LIGHT_COLUMNS:
                wide = luck.integers(2, 4)
                if luck.random() < (0.34 if power else 0.012):
                    tone, level = luck.choice([2500, 2700, 3000, 3600, 5000], p=[.2, .38, .25, .11, .06]), np.exp(luck.normal(-1.35, 0.7))
                    for at in range(column, min(column + wide, LIGHT_COLUMNS)):
                        if luck.random() < 0.6:
                            light[row, at], warmth[row, at] = level * np.exp(luck.normal(0, 0.3)), tone
                    if luck.random() < 0.13:
                        blue[row, min(column, LIGHT_COLUMNS - 1)] = True
                        light[row, min(column, LIGHT_COLUMNS - 1)] = 0.22
                column += wide
        if power:  # stairs: the same dim light from the bottom to the top
            for column in range(5, LIGHT_COLUMNS, 16):
                if luck.random() < 0.6:
                    on = luck.random(LIGHT_ROWS) < 0.93
                    light[:, column] = np.where(on, 0.20 * np.exp(luck.normal(0, 0.1, LIGHT_ROWS)), 0.02)
                    warmth[:, column] = luck.choice([3300, 4000])
                    blue[:, column] = False
        else:  # candles and torches
            on = luck.random(shape) < 0.006
            light[on], warmth[on] = 0.07, 1900
    colour = kelvin(warmth) * light[..., None]
    colour[blue] = np.array([0.35, 0.62, 1.35], np.float32) * light[blue][..., None]
    number = luck.random(shape).astype(np.float32) * 0.93
    number[blue] = 0.98  # the shader lets these flicker
    return np.concatenate([np.clip(colour / BRIGHTEST, 0, 1), number[..., None]], -1)


def draw_lights():
    strips = [lit_windows(True, True, 1), lit_windows(False, True, 2), lit_windows(True, False, 3), lit_windows(False, False, 4)]
    for strip in strips:
        print("mean light", (strip[..., :3].mean((0, 1)) * BRIGHTEST).round(4), "lit", (strip[..., :3].max(-1) > 0).mean().round(3), flush=True)
    save("Lights", np.concatenate(strips), srgb=True)


# --- smoke and sky ---------------------------------------------------------------------------------------------------

def balls(size, deep, cells, seed):
    """Balls of smoke packed side by side in a slab, without a seam to the sides: 1 in the middle of a ball, 0 between them."""
    luck = np.random.default_rng(seed)
    layers = max(round(cells * deep / size), 1)
    at = luck.random((layers + 2, cells, cells, 3)).astype(np.float32)
    x = (np.arange(size, dtype=np.float32) + .5) * cells / size
    z = (np.arange(deep, dtype=np.float32) + .5) * layers / deep + 1
    ix, iz = np.floor(x).astype(int), np.floor(z).astype(int)
    best = np.full((deep, size, size), 9, np.float32)
    for dz in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                j = at[np.clip(iz + dz, 0, layers + 1)[:, None, None], ((ix + dy) % cells)[None, :, None], ((ix + dx) % cells)[None, None, :]]
                far = ((iz + dz - z)[:, None, None] + j[..., 2]) ** 2 + ((ix + dy - x)[None, :, None] + j[..., 1]) ** 2 + ((ix + dx - x)[None, None, :] + j[..., 0]) ** 2
                np.minimum(best, far, out=best)
    return np.clip(1 - best, 0, 1)


def draw_billows(size=384, deep=56):
    """A slab of smoke, thick balls with smaller ones on them, and what comes back from it when light falls in from the front and
    from the four sides. Every light is dimmed by the smoke that it has to pass."""
    lumps = balls(size, deep, 4, 300)
    for cells, share in ((9, 0.52), (19, 0.27), (41, 0.15)):
        lumps += share * balls(size, deep, cells, 300 + cells)
    lumps /= 1.94
    shape = (size, size)
    wide = layered(shape, (3, 3), 400, 4)
    middle = 0.5 + 0.22 * (layered(shape, (4, 4), 410, 3) - 0.5)
    z = ((np.arange(deep, dtype=np.float32) + .5) / deep)[:, None, None]
    # Lumps stand out of a sheet that is thick in one place and torn in another.
    sheet = 1 - ((z - middle) / (0.10 + 0.36 * wide)) ** 2
    smoke = np.clip(lumps * 1.5 + 0.8 * np.maximum(sheet, -2) - 1.18, 0, 0.35) * 0.42 * 56 / deep
    before = np.cumsum(smoke, 0) - smoke
    seen = np.exp(-before) * (1 - np.exp(-smoke))
    cover = seen.sum(0)
    from_side = {}
    for name, axis, sign in (("right", 2, -1), ("left", 2, 1), ("low", 1, -1), ("high", 1, 1)):
        thick = np.zeros_like(smoke)
        for reach in (1, 2, 3, 5, 8, 12, 17, 23, 30):
            thick += np.roll(smoke, sign * reach, axis) * (reach * 0.30 + 0.7)
        # Smoke scatters light on, so its dark side is not black.
        from_side[name] = (seen * (0.6 * np.exp(-thick * 0.55) + 0.4 * np.exp(-thick * 0.12))).sum(0) / np.maximum(cover, 0.02)
    front = (seen * np.exp(-0.75 * before)).sum(0) / np.maximum(cover, 0.02)
    # A lump that stands forward gets more, a gap between two gets less, because light comes from a wide angle.
    deepness = (seen * z).sum(0) / np.maximum(cover, 0.02)
    around = deepness.copy()
    for reach in (3, 6, 12, 24):
        around = (around * 2 + sum(np.roll(around, shift, axis) for axis in (0, 1) for shift in (reach, -reach))) / 6
    hang = 0.50 + 5.2 * (around - deepness) + 0.8 * (front - front.mean())
    slope_x = 0.5 + 1.1 * (from_side["right"] - from_side["left"])
    slope_y = 0.5 + 1.1 * (from_side["low"] - from_side["high"])
    # How thick it is, from the thinnest place to the thickest: the shader decides from where on it covers.
    deep_ = smoke.sum(0)
    low, high = np.quantile(deep_, (0.02, 0.98))
    cover = (deep_ - low) / (high - low)
    # Wind pulls the balls out of shape.
    whole, full = np.stack([cover, hang, slope_x, slope_y], -1), 1024
    y, x = np.meshgrid(np.arange(full) + .5, np.arange(full) + .5, indexing="ij")
    push = [(layered((full, full), (5, 5), 420 + 9 * n, 4) - 0.5) * 0.10 * full for n in (0, 1)]
    y, x = (y + push[0]) * size / full - 0.5, (x + push[1]) * size / full - 0.5
    iy, ix = np.floor(y).astype(int), np.floor(x).astype(int)
    ty, tx = (y - iy)[..., None], (x - ix)[..., None]
    ty, tx = ty * ty * (3 - 2 * ty), tx * tx * (3 - 2 * tx)
    at = lambda dy, dx: whole[(iy + dy) % size, (ix + dx) % size]
    save("Billows", (at(0, 0) * (1 - tx) + at(0, 1) * tx) * (1 - ty) + (at(1, 0) * (1 - tx) + at(1, 1) * tx) * ty)


def draw_clouds():
    """The upper half of the photograph. White is five times its median."""
    path = ROOT / "Assets" / "Downloaded" / "Sky" / "kloppenheim_07_puresky_4k.hdr"
    sky = read_hdr(path)
    sky = sky[:sky.shape[0] // 2]
    middle = np.median(sky @ np.array([0.2126, 0.7152, 0.0722], np.float32))
    sky = sky / middle
    # Gaps are blue. Clouds are grey, and the thicker, the less of the moon comes through.
    blue = sky[..., 2] / np.maximum(sky[..., 0], 1e-4)
    thick = np.clip((1.62 - blue) / 0.42, 0, 1)
    save("Clouds", np.concatenate([np.clip(sky / 5.0, 0, 1), thick[..., None]], -1), srgb=True)


def read_hdr(path):
    data = path.read_bytes()
    head = data.index(b"\n\n") + 2
    line = data.index(b"\n", head)
    height, width = (int(word) for word in data[head:line].split()[1::2])
    data, at = np.frombuffer(data, np.uint8, offset=line + 1), 0
    out = np.zeros((height, width, 4), np.uint8)
    for y in range(height):
        at += 4
        for channel in range(4):
            x = 0
            while x < width:
                count = int(data[at])
                if count > 128:
                    out[y, x:x + count - 128, channel] = data[at + 1]
                    at, x = at + 2, x + count - 128
                else:
                    out[y, x:x + count, channel] = data[at + 1:at + 1 + count]
                    at, x = at + 1 + count, x + count
    power = out[..., 3].astype(np.float32)
    return out[..., :3].astype(np.float32) * np.where(power > 0, np.exp2(power - 136.0), 0)[..., None]


def save(name, field, srgb=False):
    field = np.clip(field, 0, 1).astype(np.float32)
    if srgb:
        rgb = field[..., :3]
        field[..., :3] = np.where(rgb <= 0.0031308, rgb * 12.92, 1.055 * np.power(np.maximum(rgb, 1e-9), 1 / 2.4) - 0.055)
    OUT.mkdir(parents=True, exist_ok=True)
    Image.fromarray((field * 255 + 0.5).astype(np.uint8)).save(OUT / f"{name}.png", optimize=True)
    print(name, field.shape, f"{(OUT / f'{name}.png').stat().st_size / 1e6:.1f} MB", flush=True)


if __name__ == "__main__":
    wanted = sys.argv[1:] or ["Facades", "Lights", "Billows", "Clouds"]
    for name, draw in (("Facades", draw_facades), ("Lights", draw_lights), ("Billows", draw_billows), ("Clouds", draw_clouds)):
        if name in wanted:
            draw()
