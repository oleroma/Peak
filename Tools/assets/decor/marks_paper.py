"""Papers, signs and lettering: what somebody put there on purpose. All of it is white, the game colours it where it lies."""
import math

import numpy as np

from marks_lib import curve, smooth


def mark(function):
    function.mark = True
    return function


WHITE = (0.74, 0.735, 0.71)

# Strokes of the figures on a field 6 wide and 10 high, y down: (points, bent or straight, closed). The second list holds the bridges that keep
# a stencil together, as (x, y, half width, half height).
FIGURES = {
    "0": ([([(1, 3.2), (1, 6.8), (1.7, 8.6), (3, 9.1), (4.3, 8.6), (5, 6.8), (5, 3.2), (4.3, 1.4), (3, 0.9), (1.7, 1.4)], True, True)], [(3, 1, 0.32, 1), (3, 9, 0.32, 1)]),
    "1": ([([(3.5, 0.9), (3.5, 9.1)], False, False), ([(3.4, 1.0), (1.6, 2.5)], False, False)], []),
    "2": ([([(1, 3.0), (1.6, 1.5), (3, 0.9), (4.4, 1.5), (4.9, 3.0), (4.3, 4.7), (2.8, 6.6), (1.1, 8.9)], True, False), ([(1.1, 9.0), (5.1, 9.0)], False, False)], [(2.55, 6.9, 0.30, 1.25)]),
    "3": ([([(1.0, 2.6), (1.7, 1.3), (3.1, 0.9), (4.4, 1.5), (4.8, 2.9), (4.2, 4.2), (2.7, 4.8)], True, False), ([(2.7, 4.8), (4.4, 5.4), (5.0, 6.9), (4.4, 8.5), (3, 9.1), (1.6, 8.6), (0.9, 7.2)], True, False)], [(2.1, 4.8, 0.30, 1)]),
    "4": ([([(3.8, 0.9), (0.9, 6.8), (5.4, 6.8)], False, False), ([(4.1, 4.2), (4.1, 9.1)], False, False)], [(2.6, 6.8, 0.30, 1)]),
    "5": ([([(4.8, 1.0), (1.5, 1.0), (1.2, 4.9)], False, False), ([(1.2, 4.7), (2.8, 3.9), (4.4, 4.6), (5.0, 6.4), (4.4, 8.4), (3, 9.1), (1.5, 8.5), (0.9, 7.4)], True, False)], [(1.35, 3.3, 1, 0.30)]),
    "6": ([([(4.6, 1.9), (3.2, 0.9), (1.8, 1.7), (1.05, 4.2), (1.05, 6.8), (1.8, 8.6), (3, 9.1), (4.3, 8.5), (4.95, 6.8), (4.3, 5.0), (3, 4.4), (1.7, 5.0), (1.1, 6.3)], True, False)], [(3, 9, 0.32, 1), (3, 4.4, 0.32, 0.9)]),
    "7": ([([(0.9, 1.0), (5.0, 1.0), (2.5, 9.1)], False, False)], [(3.9, 4.6, 1, 0.28)]),
    "8": ([([(3, 0.9), (1.7, 1.5), (1.3, 2.8), (1.8, 4.2), (3, 4.8), (4.2, 4.2), (4.7, 2.8), (4.3, 1.5)], True, True), ([(3, 4.8), (1.5, 5.4), (1.0, 7.0), (1.6, 8.6), (3, 9.1), (4.4, 8.6), (5.0, 7.0), (4.5, 5.4)], True, True)], [(3, 1, 0.32, 1), (3, 9, 0.32, 1), (3, 4.8, 0.32, 1)]),
    "9": ([([(1.4, 8.1), (2.8, 9.1), (4.2, 8.3), (4.95, 5.8), (4.95, 3.2), (4.2, 1.4), (3, 0.9), (1.7, 1.5), (1.05, 3.2), (1.7, 5.0), (3, 5.6), (4.3, 5.0), (4.9, 3.7)], True, False)], [(3, 1, 0.32, 1), (3, 5.6, 0.32, 0.9)]),
}


def painted(c, thick, dust, rough=0.0):
    """What a spray can leaves, given how much paint lands where: closed where it is thick, single drops where it is thin, pores left open."""
    grain, pores, cloud = c.noise(1.1, 2 / c.sx, 0.3), c.noise(2.0, 0.5, 0.6), c.noise(26, 5, 1.6)
    laid = thick * (1 + 0.20 * cloud)
    mask = smooth(0.24, 0.62, laid + 0.10 * grain) * (0.93 - 0.10 * smooth(1.5, 2.6, pores)) - 0.05 * smooth(0.4, 1.6, cloud)
    drops = smooth(2.5, 3.0, c.noise(0.9, 0.35, 0.2) + 1.25 * np.clip(dust, 0, 1.2) - rough)
    mask = np.maximum(np.clip(mask, 0, 1), 0.75 * drops * (dust > 0.02))
    mask = np.maximum(mask, 0.30 * np.clip(dust, 0, 1) ** 1.5 * np.clip(1 + 0.5 * grain, 0, 2))
    side = 0 if c.repeat == "x" else 2.6
    mask *= c.edges(side, side, 2.6, 2.6, clear=0.2)
    color = np.asarray(WHITE, np.float32) * np.clip(1 + 0.03 * cloud + 0.02 * grain, 0.8, 1.1)[..., None]
    return {"color": color, "mask": np.clip(mask, 0, 0.95), "normal": None}


@mark
def stencil(c, p, figure="0", high=30.0, stroke=1.28):
    """A figure through a stencil: sharp sides, bridges, and what crept under the card."""
    strokes, bridges = FIGURES[figure]
    k = high / 10
    x0, y0 = c.w / 2 - 3 * k, c.h / 2 - 5 * k
    ink, card = c.pen(), c.pen()
    for points, bent, closed in strokes:
        path = np.asarray(points, float)
        if bent:
            path = np.asarray(curve(path, 10, closed), float)
        if closed:
            path = np.vstack([path, path[:1]])
        ink.line(path * k + [x0, y0], stroke * k)
    for x, y, a, b in bridges:
        card.polygon([(x0 + (x + i * a) * k, y0 + (y + j * b) * k) for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
    shape = np.clip(ink.done() - card.done(), 0, 1)
    crept = c.blur(shape, 0.55)
    return painted(c, 1.1 * shape * (0.75 + 0.35 * smooth(-1.4, 1.2, c.noise(18, 4, 1.4))) + 0.16 * crept, 0.55 * c.blur(shape, 1.6))


def freehand(c, strokes, wide=3.4, drips=0):
    """Lines drawn with the can in the hand, 10 to 20 centimetres off: soft sides, more paint where the hand slowed down."""
    ink, runs = c.pen(2), c.pen()
    thick, dust = c.zeros(), c.zeros()
    for points in strokes:
        path = np.asarray(curve(np.asarray(points, float), 14, False), float)
        path = path + np.stack([np.interp(np.linspace(0, 1, len(path)), np.linspace(0, 1, 7), c.rng.normal(0, 0.35, 7)) for _ in range(2)], 1)
        ink = c.pen(2)
        ink.line(path, 0.7)
        away = c.distance(ink.done() > 0.3, reach=wide * 4)
        slow = np.clip(1.25 - 0.25 * c.noise(40, 14, 1.5), 0.8, 1.6)
        thick = np.maximum(thick, 1.25 * slow * np.exp(-((away / (0.56 * wide)) ** 2.4)))
        dust = np.maximum(dust, 0.75 * np.exp(-away / (0.85 * wide)))
        for _ in range(drips):
            x, y = path[c.rng.integers(len(path) // 6, len(path))]
            long = float(c.rng.uniform(4, 17))
            ys = np.linspace(y, min(y + long, c.h - 3), 12)
            runs.line(np.stack([x + 0.10 * np.sin(ys), ys], 1), np.linspace(0.75, 0.42, 12))
            runs.dot(x, ys[-1], 0.42)
    return painted(c, np.maximum(thick, 1.1 * runs.done()), dust)


@mark
def spray_arrow(c, p):
    """An arrow to the right."""
    m = c.h / 2
    return freehand(c, [[(9, m + 1), (c.w * 0.5, m - 1), (c.w - 12, m)], [(c.w - 34, m - 17), (c.w - 12, m - 1), (c.w - 33, m + 18)]], 4.2)


@mark
def spray_cross(c, p):
    return freehand(c, [[(10, 11), (c.w / 2, c.h / 2 - 1), (c.w - 10, c.h - 10)], [(c.w - 11, 10), (c.w / 2 + 1, c.h / 2), (9, c.h - 11)]], 4.0)


@mark
def spray_tally(c, p, count=3, crossed=False):
    """Strokes, one for each."""
    step = 8.5
    left = c.w / 2 - (count - 1) * step / 2
    strokes = [[(left + k * step + c.rng.normal(0, 0.8), 9 + c.rng.normal(0, 1.2)), (left + k * step, c.h / 2), (left + k * step + c.rng.normal(0, 0.8), c.h - 24 + c.rng.normal(0, 1.5))] for k in range(count)]
    if crossed:
        strokes.append([(left - 8, c.h - 32), (c.w / 2, c.h / 2 - 6), (left + (count - 1) * step + 9, 15)])
    return freehand(c, strokes, 2.6, drips=1)


@mark
def spray_line(c, p, wide=7.0):
    """A line sprayed between two strips of tape, worn by feet. It goes on at both ends."""
    away = np.abs(c.Y - c.h / 2) - wide / 2 + 0.12 * c.noise(30, 3, 1.2)
    shape = smooth(0.12, -0.12, away)
    worn = smooth(0.7, 2.2, c.noise(60, 4, 1.3) + 0.5 * c.noise(5, 0.6, 0.9))
    made = painted(c, 1.05 * shape * (1 - 0.85 * worn), 0.35 * np.exp(-np.maximum(away, 0) / 1.2) * (1 - worn))
    ends = smooth(0, 1.5, np.minimum(c.Y, c.h - c.Y))
    made["mask"] = np.clip(made["mask"], 0, 1) * ends
    return made
