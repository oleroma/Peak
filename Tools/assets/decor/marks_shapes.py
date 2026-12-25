"""What fire, water, breaking, dirt and dust leave on walls and floors. Each function gets a canvas and the pictures of the sources and
returns `color` (linear light), `mask` and, where it is needed, `normal`. marks.json calls them by name with its numbers."""
import math

import numpy as np
from PIL import Image

from marks_lib import DARKEST, Canvas, curve, fractal_line, let_through, over, rgb, sample, smooth, stain, to_linear, to_srgb


def mark(function):
    function.mark = True
    return function


def dyed(thickness, tint=(0.93, 1.0, 1.1), normal=None):
    color, mask = stain(thickness, tint)
    return {"color": color, "mask": mask, "normal": normal}


# ---------------------------------------------------------------- fire


def half(c):
    """The same place at half the pixels, for what is soft anyway."""
    small = Canvas((c.w, c.h), (c.pw // 2, c.ph // 2), 0, c.repeat)
    small.rng = c.rng
    return small


def grown(c, a):
    """Back from half the pixels."""
    return sample(a, (np.arange(c.pw, dtype=np.float32)[None, :] + 0.5) / 2 - 0.5 + np.zeros((c.ph, 1), np.float32), (np.arange(c.ph, dtype=np.float32)[:, None] + 0.5) / 2 - 0.5 + np.zeros((1, c.pw), np.float32), c.repeat == "x")


def billow(c, shape, flow, swirl=9.0, coarse=80.0, fine=10.0, frames=6, steps=9, stretch=(1.0, 1.5), lumps=0.35, power=2.0):
    """What a draught full of eddies leaves behind: `shape` (thickness at places in centimetres) is carried along by a mean flow and by
    eddies that push it `swirl` centimetres aside, a few times over, each time with other eddies. The sum is soft like airbrush, with lobes."""
    s = half(c)
    out, total = s.zeros(), 0.0
    for k in range(frames):
        ex, ey = s.curl(coarse, fine, power, stretch)
        X, Y = s.X.copy(), s.Y.copy()
        for _ in range(steps):
            far = flow(X, Y)
            X -= far * swirl / steps * s.at(ex, X, Y)
            Y -= far * swirl / steps * s.at(ey, X, Y)
        weight = s.rng.uniform(0.6, 1.4)
        cloud = s.noise(coarse * 0.8, fine * 0.6, 1.5, stretch)
        out += weight * shape(X, Y) * np.clip(1 + lumps * s.at(cloud, X, Y), 0.1, None)
        total += weight
    return grown(c, out / total)


def bumps(c, coarse=1.7, fine=0.45):
    """The orange skin that a roller leaves on a painted wall, spread 1: soot and dust sit on it unevenly."""
    return c.noise(coarse, fine, 0.3)


def dirt(c, p, size=110.0):
    """Cloudy dirt out of photographs, mean 0, spread 1."""
    a = c.spread(p.grey("ambientcg/SurfaceImperfections014"), size, c.rng.uniform(0, 100, 2), c.rng.uniform(0, 360))
    b = c.spread(p.grey("ambientcg/SurfaceImperfections008"), size * 1.9, c.rng.uniform(0, 100, 2), c.rng.uniform(0, 360))
    a, b = (a - a.mean()) / a.std(), (b - b.mean()) / b.std()
    return (a * 0.7 + b * 0.7).astype(np.float32)


def settled(c, p, thickness, rough=0.10, cloud=0.12):
    """The grain of soot: it takes to the wall unevenly, most visibly where it is thin."""
    thin = 1 / (1 + thickness)
    return np.clip(thickness * (1 + rough * (0.6 + thin) * bumps(c) + cloud * (0.4 + thin) * dirt(c, p)), 0, None)


@mark
def soot_fan(c, p, opening=100.0, lintel=26.0, spread=1.05, dark=4.4, swirl=13.0, lean=0.0, high=0.62, tongues=((0, 1.0),), streaks=0.10, lumps=0.28):
    """Above a burnt opening: black along its upper edge, a fan that widens and thins out towards the ceiling. The upper edge of the
    opening lies `lintel` above the lower side of the picture. tongues: where flames stood (-1 to 1 across the opening) and how high."""
    foot = tall = c.h - lintel
    half_wide = opening / 2

    def shape(X, Y):
        up = np.clip((foot - Y) / tall, 0, 1.3)
        wide = half_wide * (0.92 + spread * up ** 0.75)
        across = (X - c.w / 2 - lean * tall * up) / wide
        side = np.exp(-(np.clip(np.abs(across) - 0.66 + 0.2 * up, 0, None) / (0.36 + 0.16 * up)) ** 2)
        near = np.exp(-up / 0.19) * 0.60
        plume = sum(share * np.exp(-((across - at) / (0.50 + 0.10 * up)) ** 2) * np.exp(-(up / (high * share)) ** 2.0) for at, share in tongues)
        veil = 0.16 * smooth(1.0, 0.45, np.hypot(across * 0.62, up))
        return side * near + side ** 0.6 * plume * 0.62 + veil

    def far(X, Y):
        return 0.3 + 1.2 * np.clip((foot + 4 - Y) / tall, 0, 1)

    soot = billow(c, shape, far, swirl, 80, 12, frames=9, lumps=lumps)
    soot *= 1 + streaks * grown(c, streaming(half(c), 24, 4, 70)) * smooth(-0.02, 0.2, (foot - c.Y) / tall)
    soot *= np.exp(-(np.clip(c.Y - foot + 2.5 * c.noise(40, 8, 1.8), 0, None) / 8.5) ** 1.35)  # it curls a little round the corners of the opening
    soot *= c.edges(c.w * 0.13, c.w * 0.13, c.h * 0.15, 5)
    return dyed(settled(c, p, dark * soot))


def streaming(c, coarse, fine, length, stretch=(1.0, 3.0)):
    """Soft streaks that run upwards, spread 1."""
    ex, ey = c.curl(90, 14, 2.2)
    out = c.along(c.noise(coarse, fine, 1.1, stretch), 0.22 * ex, -1 + 0.1 * ey, length, 14)
    return (out - out.mean()) / out.std()


SCORCH = (0.42, 0.85, 1.65)  # toasted paint and wood: yellow, then brown


def layers(*parts, normal=None, present=None):
    """Several layers over each other, each (thickness, how much red, green, blue it swallows)."""
    total = sum(np.maximum(thick, 0)[..., None] * np.asarray(tint, np.float32) for thick, tint in parts)
    color, mask = let_through(DARKEST + (1 - DARKEST) * np.exp(-total), present)
    return {"color": color, "mask": mask, "normal": normal}


SOOT = (0.93, 1.0, 1.1)


@mark
def soot_ceiling(c, p, dark=3.4, swirl=26.0):
    """The round patch over a fire: densest off the middle, where the hot stream met the ceiling it is a little cleaner, and it rolls outwards."""
    size = min(c.w, c.h) / 2

    def shape(X, Y):
        r = np.hypot(X - c.w / 2, (Y - c.h / 2) * 1.06) / size
        return 0.85 * np.exp(-(r / 0.40) ** 2.2) * (1 - 0.42 * np.exp(-(np.hypot(X - c.w * 0.47, Y - c.h * 0.52) / size / 0.12) ** 2)) + 0.30 * smooth(0.92, 0.25, r)

    def far(X, Y):
        return 0.2 + 1.3 * np.clip(np.hypot(X - c.w / 2, Y - c.h / 2) / size, 0, 1)

    soot = billow(c, shape, far, swirl, 110, 17, frames=9, stretch=(1, 1), lumps=0.30)
    s = half(c)
    dx, dy = s.X - c.w / 2, s.Y - c.h / 2
    r = np.hypot(dx, dy) + 1
    ex, ey = s.curl(80, 14, 2.2)
    rays = s.along(s.noise(22, 5, 1.1), dx / r + 0.35 * ex, dy / r + 0.35 * ey, 70, 14)
    soot *= 1 + 0.045 * grown(c, (rays - rays.mean()) / rays.std() * smooth(10, 60, r))
    soot *= smooth(0.985, 0.70, np.hypot(c.X - c.w / 2, c.Y - c.h / 2) / size + 0.03 * c.noise(60, 12, 1.8))
    return dyed(settled(c, p, dark * soot))


@mark
def soot_corner(c, p, dark=3.6, swirl=14.0):
    """Where smoke stood under the ceiling: densest in the upper left corner of the picture, along the ceiling and down the corner."""

    def shape(X, Y):
        layer = np.exp(-(np.clip(Y, 0, None) / 46) ** 1.3) * (0.30 + 0.70 * np.exp(-X / 70))
        edge = np.exp(-(np.clip(X, 0, None) / 17) ** 1.1) * np.exp(-(np.clip(Y, 0, None) / 120) ** 2)
        return 0.75 * layer + 0.5 * edge

    soot = billow(c, shape, lambda X, Y: 0.25 + np.clip(X, 0, 80) / 80, swirl, 70, 9, frames=6, stretch=(1, 1.2))
    soot *= 1 + 0.10 * grown(c, streaming(half(c), 24, 4, 60)) * smooth(10, 60, c.Y)
    soot *= c.edges(0, c.w * 0.45, 0, c.h * 0.30)
    return dyed(settled(c, p, dark * soot))


@mark
def soot_streaks(c, p, dark=3.9, tongues=((0.30, 0.55, 17), (0.44, 0.93, 21), (0.58, 0.74, 19), (0.72, 0.44, 15)), swirl=13.0):
    """Flames licked up the wall: pointed tongues from the floor, black at their edges, cleaner inside where it was hottest. tongues: place
    across, height, half width."""
    base = c.h - 16
    bends = [(c.rng.uniform(-9, 9), c.rng.uniform(0, 6.3), c.rng.uniform(3.5, 6)) for _ in tongues]

    def shape(X, Y):
        out = 0
        for (at, tall, wide), (lean, phase, waves) in zip(tongues, bends):
            up = (base - Y) / (tall * (c.h - 34))
            u = np.clip(up, 0, 1)
            axis = at * c.w + lean * u + 5.5 * u * np.sin(u * waves + phase)
            half_wide = wide * (1 - u) ** 0.75 * (1.10 + 0.22 * np.sin(u * waves * 1.7 + phase * 2)) + 2.5
            across = np.abs(X - axis) / half_wide
            body = np.exp(-(across / 0.92) ** 2.6) * smooth(1.10, 0.55, up)
            core = np.exp(-(across / 0.40) ** 2) * smooth(0.70, 0.10, up)
            out = 1 - (1 - out) * (1 - 0.86 * body * (1 - 0.50 * core))
        foot = np.exp(-((X - c.w / 2) / (c.w * 0.27)) ** 4) * np.exp(-np.clip(base - Y, 0, None) / 30)
        veil = 0.12 * np.exp(-((X - c.w / 2) / (c.w * 0.30)) ** 2) * smooth(c.h * 0.02, c.h * 0.7, Y)
        return out + 0.30 * foot + veil

    soot = billow(c, shape, lambda X, Y: 0.15 + 1.35 * np.clip((base - Y) / c.h, 0, 1), swirl, 80, 15, frames=4, stretch=(1, 1.9), lumps=0.2)
    soot *= 1 + 0.08 * grown(c, streaming(half(c), 36, 6, 90))
    soot *= np.exp(-(np.clip(c.Y - base + 4 + 2 * c.noise(40, 9, 1.7), 0, None) / 8) ** 1.5) * c.edges(c.w * 0.14, c.w * 0.14, c.h * 0.08, 8)
    toast = c.blur(soot, 6) * 0.30 * smooth(c.h * 0.1, c.h * 0.8, c.Y) * c.edges(8, 8, 8, 9)
    return layers((settled(c, p, dark * soot), SOOT), (toast, SCORCH))


@mark
def soot_soft(c, p, dark=1.25, swirl=26.0):
    """A soft grey cloud for anywhere."""

    def shape(X, Y):
        out = 0
        for x, y, r, share in ((0.46, 0.5, 0.30, 0.8), (0.62, 0.42, 0.22, 0.45), (0.36, 0.62, 0.20, 0.4)):
            out = out + share * np.exp(-(np.hypot(X - c.w * x, Y - c.h * y) / (c.w * r)) ** 2)
        return out

    soot = billow(c, shape, lambda X, Y: 1.0, swirl, 95, 17, frames=8, stretch=(1, 1.1), lumps=0.34)
    soot *= smooth(0.98, 0.55, np.hypot(c.X / c.w - 0.5, c.Y / c.h - 0.5) * 2)
    return dyed(settled(c, p, dark * soot, 0.12, 0.2))


@mark
def scorch_floor(c, p, dark=3.6):
    """Something burned out on the floor: charred in the middle, a toasted brown rim that pales outwards, burns of sparks around it."""
    size = min(c.w, c.h) / 2
    r = np.hypot(c.X - c.w * 0.49, (c.Y - c.h / 2) * 1.12) / size
    edge = r + 0.085 * c.noise(80, 16, 2.0) + 0.018 * c.noise(12, 1.5, 1.2)
    ash = smooth(-0.2, 1.6, c.noise(26, 1.2, 1.35)) * smooth(0.50, 0.25, edge)
    char = smooth(0.66, 0.34, edge) * (1 - 0.40 * ash) * (1 + 0.10 * c.noise(5, 0.5, 0.8))
    rim = np.exp(-(np.clip(edge - 0.50, 0, None) / 0.135) ** 1.5) * smooth(0.25, 0.5, edge) + 0.25 * np.exp(-((edge - 0.635) / 0.028) ** 2)
    smoke_ = 0.10 * np.exp(-(np.clip(edge - 0.5, 0, None) / 0.28) ** 2)
    pen = c.pen(3)
    for _ in range(38):
        turn, far, spot = c.rng.uniform(0, 2 * math.pi), c.rng.uniform(0.66, 0.9) * size, c.rng.lognormal(-1.5, 0.45)
        pen.dot(c.w / 2 + math.cos(turn) * far, c.h / 2 + math.sin(turn) * far, min(spot, 0.8))
    sparks = c.blur(pen.done(), 0.12)
    out = smooth(0.985, 0.78, r)
    return layers((settled(c, p, dark * (char + smoke_), 0.10, 0.10) * out + sparks * 1.2, SOOT), ((rim * 0.58 * (1 + 0.10 * dirt(c, p, 60)) + c.blur(sparks, 0.5) * 0.7) * out, SCORCH))


@mark
def handprints_soot(c, p, dark=2.6, hands=((20, 24, -14, False, 0), (43, 17, 9, True, 0), (62, 28, 22, True, 20))):
    """Somebody with sooty hands felt their way along the wall: x, y, turn, left hand, how far it slid down."""
    print_ = p.grey("ambientcg/Fingerprints004")
    soot = c.zeros()
    for x, y, turn, left, slide in hands:
        one = c.stamp(print_, 19.5, (x, y), turn, left) ** 0.8
        one *= np.clip(0.95 + 0.30 * c.noise(6, 0.8, 1.0), 0.15, 1.25)
        if slide:
            pulled = c.along(one, 0.16 + 0 * c.X, 1 + 0 * c.X, slide, 60, True)
            pulled *= np.clip(1 + 0.55 * c.noise(5, 0.4, 0.6, (1, 14)), 0, None)
            one = np.maximum(one * 0.85, pulled * 2.1)
        soot = np.maximum(soot, one * c.rng.uniform(0.8, 1.0))
    soot += c.blur(soot, 2.2) * 0.10
    return dyed(np.clip(dark * soot * (1 + 0.10 * bumps(c)) - 0.05, 0, None))


# ---------------------------------------------------------------- water

WATER = (0.88, 1.0, 1.16)  # wet plaster and paint are darker and a little warmer
TEA = (0.30, 0.72, 1.45)   # what old dust and tannin leave behind


def rivulets(c, starts, sway):
    """Water runs down: each start is (x, how far, width). Runs widen into a funnel at the top, wander with the wall (`sway`, centimetres
    aside at every place, so that they join and never cross) and end in a drop. Returns the water and the drops."""
    X = c.X + sway
    water, drops = c.zeros(), c.zeros()
    thick = 1 + 0.30 * c.noise(26, 3, 1.3, (1.0, 1.6))
    for x, far, width in starts:
        for shift in ((-c.w, 0, c.w) if c.repeat == "x" else (0,)):
            left, right = int((x + shift - width * 4 - 16) * c.sx), int((x + shift + width * 4 + 16) * c.sx)
            left, right = max(left, 0), min(right, c.pw)
            if right <= left:
                continue
            part = np.s_[:, left:right]
            aside, Y = np.abs(X[part] - x - shift), c.Y[part]
            half_wide = np.maximum(width / 2 * thick[part] * (1.12 - 0.42 * np.clip(Y / far, 0, 1)), 0.75 / c.sx) + width * 1.5 * np.exp(-Y / 7.0) + width * 0.8 * np.exp(-Y / 22.0)
            soft = 0.9 / c.sx
            body = smooth(soft, -soft, aside - half_wide) * smooth(soft, -soft, Y - far)
            bulge = width * 0.62
            drop = smooth(soft, -soft, np.hypot(aside, np.where(Y < far, (Y - far) * 0.55, Y - far)) - bulge)
            water[part] = np.maximum(water[part], np.maximum(body, drop))
            drops[part] = np.maximum(drops[part], drop)
    return water, drops


def film(c, wet, drops=None, thick=0.075, soft=0.22):
    """The relief of water that stands on a wall: flat inside, round at its edges, bulging in the drops."""
    height = np.sqrt(np.clip(c.blur(wet, soft), 0, 1)) * thick
    if drops is not None:
        height += np.sqrt(np.clip(c.blur(drops, soft * 1.2), 0, 1)) * thick * 1.4
    return c.normal(height)


def dirty_streaks(c, sway, length, wide=(9.0, 2.6, 0.8), window=1.0):
    """Faint streaks of old dirt that water washes down: every column has its own strength and length."""
    out = c.zeros()
    line = Canvas((c.w, 1), (c.pw * 2, 2), 0, c.repeat)
    line.rng = c.rng
    where = c.X + sway
    for k, size in enumerate(wide):
        def column(coarse, fine):
            return sample(line.noise(coarse, fine, 0.9), where * line.sx - 0.5, np.zeros_like(where), True, True)
        strong = np.clip(column(size * 2.2, size * 0.45) * 0.8 - 0.15, 0, None)
        far = length * np.exp(0.55 * column(size * 5, size)) * window
        out += strong * np.clip(1 - c.Y / np.maximum(far, 1), 0, 1) ** 0.8 * (0.9 - 0.18 * k)
    return out


@mark
def leak(c, p, band=6.0, runs_per_m=14, longest=0.92, middle=None, dark=0.40, damp=0.20, dirty=0.34, thick=(0.45, 1.5), length=46.0):
    """Water comes out of the joint along the upper side and runs down the wall: a wet edge, runs that end in drops, a damp border, streaks
    of the dirt it takes along. middle: how wide the wet part of the joint is (a single leak)."""
    sway = 1.5 * c.noise(60, 14, 2.0, (0.55, 1.7)) * smooth(0, 60, c.Y) + 0.16 * c.noise(9, 2.5, 1.5, (0.7, 1.6)) * smooth(0, 12, c.Y)
    window = 1.0
    if middle:
        window = np.exp(-(np.abs(c.X - c.w / 2 + sway) / (middle / 2 * (1 - 0.35 * c.Y / c.h))) ** 3.5)
    count = max(3, round(runs_per_m * (middle or c.w) / 100))
    starts = []
    for k in range(count):
        x = (k + c.rng.uniform(0.05, 0.95)) / count * c.w if not middle else c.w / 2 + middle * 0.40 * c.rng.uniform(-1, 1)
        share = float(np.clip(c.rng.beta(1.1, 1.7), 0.07, 1.0))
        starts.append((x, (c.h - 9) * longest * share, float(c.rng.uniform(*thick)) * (0.65 + 0.6 * share)))
    if middle:
        starts[0] = (c.w / 2 - middle * 0.08, (c.h - 9) * longest, thick[1])
    water, drops = rivulets(c, starts, sway)
    edge = band * np.clip(0.5 + 0.5 * c.noise(34, 6, 1.8, (1, 8)), 0.05, None) * window
    water = np.maximum(water, smooth(0.35, -0.35, c.Y - edge))
    water = c.rounded(water, 0.42)
    # The paint soaks it up: a border without a line, wider near the joint.
    border = c.blur(water, 1.5, 3.0) * 0.8 + c.blur(water, 4.0, 9.0) * (0.55 + 0.35 * np.exp(-c.Y / 25))
    border = smooth(0.03, 0.62, border * (1 + 0.16 * c.noise(12, 2, 1.4, (1, 2.5))))
    streaks = dirty_streaks(c, sway, length, window=window if middle else 1.0) * (window if middle else 1.0)
    photo = c.spread(p.grey("ambientcg/SurfaceImperfections003"), 65, c.rng.uniform(0, 60, 2))
    photo = np.clip(1 + 0.32 * (photo - photo.mean()) / photo.std(), 0.2, 2)
    top = c.edges(top=1.6, bottom=5.0, clear=0.1) * (1 if c.repeat == "x" else c.edges(4, 4))
    lip = np.clip(water - c.blur(water, 0.30), 0, 1) * 1.8 * water
    grey = dark * water * (0.82 + 0.18 * photo) + damp * border * (1 - 0.8 * water) * photo + 0.10 * streaks * photo
    brown = dirty * streaks * photo * (1 - 0.55 * water) + 0.05 * border + 0.26 * lip + 0.10 * water * photo
    return layers((grey * top, WATER), (brown * top, TEA), normal=film(c, water * top, drops), present=0.92 * water * top)


@mark
def stain_rings(c, p, spots=((0.47, 0.50, 0.27), (0.62, 0.42, 0.18), (0.36, 0.62, 0.15)), levels=((1.0, 1.0), (0.80, 0.55), (0.63, 0.8), (0.40, 0.45)), dark=0.62, fill=0.16, wet=0.0):
    """Water came through a ceiling again and again: brown lines where each spot stopped, pale brown in between."""
    size = min(c.w, c.h)
    far = np.full_like(c.X, 1e3)
    for x, y, r in spots:  # round lobes that flow into each other
        one = np.hypot(c.X - x * c.w, c.Y - y * c.h) / (r * size)
        far = -np.log(np.exp(-3.4 * far) + np.exp(-3.4 * one)) / 3.4
    far = far + 0.115 * c.noise(size * 0.45, 3.2, 2.0) + 0.012 * c.noise(5, 0.6, 1.2)
    total = c.zeros()
    for level, strength in levels:
        at = level + 0.030 * c.noise(size * 0.3, 4, 1.8) - far
        inside = smooth(-0.006, 0.014, at)
        broken = np.clip(1 + 0.42 * c.noise(24, 3, 1.4), 0.25, 1.8)
        total += strength * inside * (np.exp(-np.clip(at, 0, None) / 0.018) * 0.85 * broken + np.exp(-np.clip(at, 0, None) / 0.10) * 0.34 * broken + fill)
    total *= np.clip(1 + 0.13 * dirt(c, p, 80), 0.4, 1.6)
    out = c.edges(5, 5, 5, 5)
    middle = smooth(1.02, 0.9, far + 0.01)
    return layers((dark * total * out, TEA), ((0.10 * total + wet * middle) * out, WATER))


@mark
def wet_floor(c, p, dark=0.62):
    """Water lies on the floor: a dark film with a crisp, wandering edge, drops thrown about."""
    r = np.hypot((c.X - c.w * 0.49) / 0.98, (c.Y - c.h * 0.5) / 0.80) / (min(c.w, c.h) / 2)
    edge = r + 0.125 * c.noise(80, 14, 2.1) + 0.012 * c.noise(12, 3, 1.4)
    wet = c.rounded(smooth(0.735, 0.725, edge), 0.7)
    pen = c.pen(3)
    for _ in range(90):
        turn, far = c.rng.uniform(0, 2 * math.pi), c.rng.triangular(0.45, 0.72, 0.94) * min(c.w, c.h) / 2
        x, y, spot = c.w / 2 + math.cos(turn) * far, c.h / 2 + math.sin(turn) * far, min(c.rng.lognormal(-0.75, 0.6), 2.2)
        pen.dot(x, y, spot)
        if spot > 0.7:
            pen.dot(x + c.rng.normal(0, spot * 0.6), y + c.rng.normal(0, spot * 0.6), spot * 0.7)
    drops = pen.done()
    body = np.maximum(wet, drops * 0.95)
    drying = 0.75 * smooth(0.785, 0.73, edge + 0.008 * c.noise(4, 0.6, 0.9)) * (1 - body)
    rim = np.clip(body - c.blur(body, 0.8), 0, 1) * body
    out = c.edges(6, 6, 6, 6)
    return layers(((dark * body * (1 + 0.05 * dirt(c, p, 90)) + 0.30 * drying + 0.15 * rim) * out, (0.96, 1.0, 1.05)), (0.05 * rim * out, TEA), present=0.95 * body * out)


# ---------------------------------------------------------------- breaking


def crack_lines(rng, start, turn, length, width, wander=0.24, branches=5, depth=0, step=5.0, rough=0.15):
    """A crack grows from a place in a direction (degrees, 0 to the right, 90 up): it wanders but comes back to its course, sends out
    branches at an angle and gets thinner. Returns [(points, widths)]."""
    course = math.radians(turn)
    angle, points = course, [np.array(start, float)]
    for _ in range(max(2, round(length / step))):
        angle = course + (angle - course) * 0.55 + rng.normal(0, wander)
        points.append(points[-1] + step * np.array([math.cos(angle), -math.sin(angle)]))
    line = fractal_line(rng, points, rough, 0.38)
    walked = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(line, axis=0).T))])
    share = walked / walked[-1]
    uneven = np.interp(share, np.linspace(0, 1, 14), rng.uniform(0.55, 1.35, 14))
    lines = [(line, width * (1 - share) ** 0.75 * uneven + 0.045)]
    if depth < 2:
        for _ in range(rng.poisson(branches)):
            at = rng.uniform(0.08, 0.88)
            k = int(np.searchsorted(share, at))
            side = rng.choice([-1, 1])
            size = length * rng.uniform(0.12, 0.42) * (1 - at * 0.7)
            if size > 4:
                lines += crack_lines(rng, line[k], turn + side * rng.uniform(24, 68), size, max(width * (1 - at) ** 0.75 * rng.uniform(0.4, 0.75), 0.05), wander * 1.2, branches * 0.42, depth + 1, step * 0.7, rough)
    return lines


def chips(rng, lines, count, size=(0.5, 1.8)):
    """Angular bits that broke out along the edges of cracks, most at the wide ones."""
    found = []
    weights = np.array([len(line) * widths.mean() for line, widths in lines])
    for _ in range(count):
        line, widths = lines[rng.choice(len(lines), p=weights / weights.sum())]
        k = rng.integers(0, max(1, int(len(line) * 0.8)))
        r = rng.uniform(*size) * (0.5 + widths[k] / 0.3 * 0.5)
        ahead = line[min(k + 3, len(line) - 1)] - line[max(k - 3, 0)]
        along = math.atan2(ahead[1], ahead[0])
        n = rng.integers(5, 8)
        turns = np.sort(rng.uniform(0, 2 * math.pi, n))
        shape = np.stack([np.cos(turns) * r * rng.uniform(0.8, 1.7), np.sin(turns) * r * rng.uniform(0.35, 0.8)], 1)
        turned = shape @ np.array([[math.cos(along), math.sin(along)], [-math.sin(along), math.cos(along)]])
        found.append(line[k] + turned + rng.normal(0, r * 0.25, 2))
    return found


def cracked(c, lines, broken=(), dark=2.5, deep=0.22, lift=0.05):
    """The picture of cracks: black where they gape, a groove in the relief, one side standing a little higher."""
    pen, dents = c.pen(5), c.pen(4)
    for line, widths in lines:
        pen.rift(c.rng, line, widths)
        pen.line(line, np.minimum(widths, 0.07))
    for shape in broken:
        dents.polygon(fractal_line(c.rng, np.concatenate([shape, shape[:1]]), 0.12, 0.35))
    gap, dent = pen.done(), dents.done()
    groove = np.maximum(gap, 0)
    height = -deep * np.maximum(c.blur(groove, 0.10), groove * 0.9) - 0.10 * c.blur(dent, 0.09) * (1 + 0.5 * c.noise(1.2, 0.3, 0.8))
    if lift:
        wide = c.blur(gap, 1.1)
        height += lift * wide / (wide.max() + 1e-6)
    seen = np.clip(c.blur(np.maximum(gap, dent), 0.45) * 3.0, 0, 1)
    shade = 0.16 * c.blur(gap, 0.28) + 0.05 * c.blur(gap, 1.6)  # the edges are bruised and dusty
    out = c.edges(3, 3, 3, 3)
    normal = c.normal(height * out, 1.0)
    return layers(((dark * gap + 0.30 * dent * (1 + 0.4 * c.noise(1.5, 0.3, 0.8)) + shade) * out, SOOT), (0.10 * dent * out, TEA), normal=normal, present=0.8 * seen * out)


@mark
def crack(c, p, start=(0.5, 0.93), turn=88, length=120.0, width=0.30, wander=0.24, branches=6, second=None, bits=9, dark=2.5):
    """Fresh cracks in plaster: thin, black, branching, with bits broken out along the wide ones."""
    lines = crack_lines(c.rng, (start[0] * c.w, start[1] * c.h), turn, length, width, wander, branches)
    for x, y, t, size, wide in second or ():
        lines += crack_lines(c.rng, (x * c.w, y * c.h), t, size, wide, wander, branches * 0.5)
    inside = [(line, widths) for line, widths in lines if len(line) > 3]
    return cracked(c, inside, chips(c.rng, inside[:6], bits), dark)


@mark
def crack_star(c, p, arms=8, length=52.0, width=0.32, bits=16):
    """Something hit the wall: cracks run from one place to all sides, joined by short ones around it."""
    middle, lines = np.array([c.w * 0.48, c.h * 0.52]), []
    turns = np.arange(arms) * 360 / arms + c.rng.uniform(-16, 16, arms)
    for turn in turns:
        lines += crack_lines(c.rng, middle + c.rng.normal(0, 0.8, 2), turn, length * c.rng.uniform(0.55, 1.05), width, 0.20, 2.2)
    for ring in (0.13, 0.27):
        for a, b in zip(turns, np.append(turns[1:], turns[0] + 360)):
            if c.rng.random() < 0.62:
                places = [middle + length * ring * c.rng.uniform(0.8, 1.2) * np.array([math.cos(math.radians(t)), -math.sin(math.radians(t))]) for t in np.linspace(a, b, 4)]
                lines.append((fractal_line(c.rng, places, 0.13, 0.45), np.float64(0.12) + 0 * np.arange(1)))
    lines = [(line, np.broadcast_to(widths, (len(line),))) for line, widths in lines]
    return cracked(c, lines, chips(c.rng, lines[:arms], bits, (0.7, 2.4)))


@mark
def crack_stairs(c, p, block=(40.0, 20.0), width=0.34, bits=14):
    """Blockwork gives way along its joints: the crack climbs like stairs under the plaster."""
    x, y = c.w * 0.10, c.h - 9.0
    points, k = [(x, y)], 0
    while x < c.w - 12 and y > 12:
        k += 1
        if k % 2:
            x += block[0] / 2 * (1 if c.rng.random() < 0.85 else 2)
        else:
            y -= block[1]
        points.append((x + c.rng.normal(0, 1.5), y + c.rng.normal(0, 0.9)))
    way = [np.array(points[0])]
    for a, b, d in zip(points, points[1:], points[2:]):  # in the plaster over them the crack cuts the corners
        a, b, d = np.array(a), np.array(b), np.array(d)
        way += [a + (b - a) * c.rng.uniform(0.4, 0.6) + c.rng.normal(0, 0.8, 2), b - (b - a) * c.rng.uniform(0.02, 0.34), b + (d - b) * c.rng.uniform(0.02, 0.30)]
    line = fractal_line(c.rng, way + [np.array(points[-1])], 0.10, 0.38)
    share = np.linspace(0, 1, len(line))
    widths = width * np.sin(np.clip(share * 1.05 + 0.02, 0, 1) * math.pi) ** 0.5 * np.interp(share, np.linspace(0, 1, 22), c.rng.uniform(0.45, 1.35, 22)) + 0.05
    lines = [(line, widths)]
    for at in points[1:-1]:
        if c.rng.random() < 0.55:
            lines += crack_lines(c.rng, at, c.rng.choice([c.rng.uniform(-20, 20), c.rng.uniform(70, 110), c.rng.uniform(160, 200)]), c.rng.uniform(7, 24), 0.12, 0.16, 0.6, 1)
    return cracked(c, lines, chips(c.rng, lines[:1], bits))


def plates(c, count, uneven=1.0):
    """Every pixel gets the number of the nearest of some random places, seen through a warp: how brittle things break. Returns the places
    and the numbers."""
    X = c.X + uneven * (0.9 * c.noise(9, 1.6, 1.6) + 0.22 * c.noise(1.5, 0.3, 0.9))
    Y = c.Y + uneven * (0.9 * c.noise(9, 1.6, 1.6) + 0.22 * c.noise(1.5, 0.3, 0.9))
    places = np.stack([c.rng.uniform(0, c.w, count), c.rng.uniform(0, c.h, count)], 1).astype(np.float32)
    nearest, best = np.full(c.X.shape, -1, np.int32), np.full(c.X.shape, 1e9, np.float32)
    reach = 3.2 * math.sqrt(c.w * c.h / count)
    for k, (x, y) in enumerate(places):
        x0, x1, y0, y1 = (int(np.clip(v, 0, size)) for v, size in (((x - reach) * c.sx, c.pw), ((x + reach) * c.sx, c.pw), ((y - reach) * c.sy, c.ph), ((y + reach) * c.sy, c.ph)))
        part = np.s_[y0:y1, x0:x1]
        far = (X[part] - x) ** 2 + (Y[part] - y) ** 2
        closer = far < best[part]
        best[part] = np.where(closer, far, best[part])
        nearest[part] = np.where(closer, k, nearest[part])
    return places, nearest


@mark
def plaster_off(c, p, spots=((0.5, 0.5, 0.33, 0.30),), plate=9.0, deep=1.5, band=2.6, cracks=6, block=(44.0, 24.6), paint=(0.80, 0.79, 0.75)):
    """Plaster has fallen off the wall: blockwork behind, around it the rim of the coarse coat, then the thin white one, and cracks that
    run on into the wall."""
    lay = c.noise(min(c.w, c.h) * 0.7, 12, 1.9)

    def inside(points, grow):
        x, y = points[:, 0], points[:, 1]
        u, v = np.clip((x * c.sx).astype(int), 0, c.pw - 1), np.clip((y * c.sy).astype(int), 0, c.ph - 1)
        far = np.min([np.hypot((x / c.w - a) / rx, (y / c.h - b) / ry) for a, b, rx, ry in spots], 0)
        near_side = np.minimum(np.minimum(x, c.w - x), np.minimum(y, c.h - y)) < 4 + plate * 0.7
        return np.append((far + 0.13 * lay[v, u] < 1 + grow) & ~near_side, False)  # the last is for places too far from any

    size = c.w * c.h
    places, cell = plates(c, int(size / plate ** 2))
    gone = inside(places, 0.0)[cell]
    places, cell = plates(c, int(size / (plate * 0.55) ** 2))
    loose = inside(places, band / (min(c.w, c.h) * spots[0][3]))[cell] | (c.distance(gone, 3) < 0.35 + 0.25 * np.abs(c.noise(6, 0.8, 1.2)))
    hole, skin = gone.astype(np.float32), (loose | gone).astype(np.float32)
    into, rim = c.distance(~gone, 14), c.distance(~(gone | loose), 6)  # how far in from each edge

    wall = p.color("polyhaven/concrete_block_wall", "Diffuse")
    offset = (c.rng.uniform(0, 200), c.rng.uniform(0, 200))
    blocks = np.stack([c.spread(wall[..., k], 200, offset) for k in range(3)], -1)
    relief = c.spread(p.grey("polyhaven/concrete_block_wall", "Displacement"), 200, offset)
    grey = blocks.mean(-1, keepdims=True)
    blocks = (grey * 0.75 + blocks * 0.25) / grey.mean() * np.array([0.225, 0.215, 0.20], np.float32)
    joints = smooth(0.45, 0.25, (relief - relief.min()) / (relief.max() - relief.min()))
    left_on = smooth(0.55, 1.5, c.noise(22, 0.7, 1.35) + 0.9 * np.exp(-into / 1.6) + 0.5 * joints)  # mortar and plaster that stayed on the blocks
    coat = p.color("polyhaven/grey_plaster_02", "Diffuse")
    coat = np.stack([c.spread(coat[..., k], 80, offset[::-1]) for k in range(3)], -1)
    coat = coat / coat.mean((0, 1)) * np.array([0.42, 0.40, 0.365], np.float32)
    blocks = over(blocks, coat * 0.86 + 0.03, left_on * 0.80)

    rough = 0.55 * c.noise(2.4, 0.3, 1.0) + 0.45 * c.noise(0.8, 0.2, 0.6)
    slope = smooth(0, 1.15, into + 0.20 * rough)  # the broken face of the coarse coat
    white = np.asarray(paint, np.float32) * (0.90 + 0.05 * rough[..., None])
    broken = coat * (1.12 + 0.12 * rough[..., None])
    lips = smooth(0.62, 0.30, rim + 0.10 * rough)  # the thin white coat breaks later than the coarse one
    color = over(broken, np.minimum(broken * 1.12, 0.8), smooth(0.5, 0, into) * hole)
    color = over(color, blocks, slope * hole)
    color = over(color, white, lips * 0.9)
    color = color * (1 - 0.35 * np.exp(-((rim - 0.55) / 0.22) ** 2) * (1 - hole))[..., None]

    # Light in a room comes from above: the upper edge throws a shadow into the hole, and no light gets into its corners.
    drop = int(deep * 1.0 * c.sy)
    shadow = c.blur(hole * (1 - np.pad(hole, ((drop, 0), (0, 0)), mode="edge")[:c.ph]), 0.35)
    color = color * (1 - hole * (0.46 * np.exp(-into / 1.5) + 0.50 * shadow))[..., None]
    color = color * np.clip(1 + 0.05 * dirt(c, p, 90), 0.8, 1.2)[..., None]
    height = -deep * slope * hole - 0.28 * smooth(0, 0.30, rim) * skin + 0.05 * rough * skin + hole * slope * (0.55 * (relief - relief.mean()) / relief.std() * 0.16 + 0.22 * left_on)

    pen = c.pen(5)
    border = np.argwhere((rim > 0) & (rim < 2.5 / c.sx))
    lines = []
    for _ in range(cracks):
        row, column = border[c.rng.integers(len(border))]
        x, y = column / c.sx, row / c.sy
        away = math.degrees(math.atan2(-(y - spots[0][1] * c.h), x - spots[0][0] * c.w)) + c.rng.normal(0, 22)
        lines += crack_lines(c.rng, (x, y), away, c.rng.uniform(0.10, 0.24) * min(c.w, c.h), 0.24, 0.26, 1.6, 1)
    for line, widths in lines:
        pen.rift(c.rng, line, widths)
        pen.line(line, np.minimum(widths, 0.07))
    gap = pen.done() * (1 - skin) * c.edges(4, 4, 4, 4)
    mask = np.maximum(skin, gap * 0.92)
    mask = np.clip(c.blur(mask, 0.45 / c.sx) * 1.15 - 0.07, 0, 1)
    height = height * (1 - gap) - 0.22 * gap
    color = np.where((skin > 0)[..., None], color, np.array([0.045, 0.042, 0.038], np.float32))
    return {"color": np.clip(color, DARKEST, 0.82), "mask": mask, "normal": c.normal(c.blur(height, 0.35 / c.sx), 0.85)}


@mark
def paint_blistered(c, p, dark=0.55, big=4.2):
    """Heat raised the paint in blisters; many burst and hang in flakes with a brown edge."""
    r = np.hypot((c.X - c.w / 2) / c.w, (c.Y - c.h * 0.50) / c.h) * 2 + 0.16 * c.noise(40, 7, 1.7)
    zone = smooth(0.92, 0.35, r)
    height, burst, edge, shade = c.zeros(), c.zeros(), c.zeros(), c.zeros()
    count = int(c.w * c.h / big ** 2 * 2.1)
    warpx, warpy = 0.5 * c.noise(5, 1, 1.4), 0.5 * c.noise(5, 1, 1.4)
    taken = []
    for _ in range(count):
        x, y = c.rng.uniform(0.06, 0.94) * c.w, c.rng.uniform(0.06, 0.94) * c.h
        here = float(zone[int(y * c.sy), int(x * c.sx)])
        size = float(np.clip(c.rng.lognormal(0.1, 0.55), 0.35, 3.4)) * (0.45 + 0.75 * here) * big / 4.2
        if c.rng.random() > here * 1.15 or any((x - a) ** 2 + (y - b) ** 2 < (0.80 * (size + s)) ** 2 for a, b, s in taken):
            continue
        taken.append((x, y, size))
        x0, x1, y0, y1 = (int(np.clip(v, 0, side)) for v, side in (((x - size * 1.7) * c.sx, c.pw), ((x + size * 1.7) * c.sx, c.pw), ((y - size * 1.7) * c.sy, c.ph), ((y + size * 1.7) * c.sy, c.ph)))
        part = np.s_[y0:y1, x0:x1]
        turn, long = c.rng.uniform(0, math.pi), c.rng.uniform(0.75, 1.0)
        dx, dy = c.X[part] - x + warpx[part] * size * 0.4, c.Y[part] - y + warpy[part] * size * 0.4
        far = np.hypot((dx * math.cos(turn) + dy * math.sin(turn)), (dy * math.cos(turn) - dx * math.sin(turn)) / long) / size
        dome = np.sqrt(np.clip(1 - far ** 2, 0, 1))
        height[part] = np.maximum(height[part], dome * size * 0.30)
        shade[part] = np.maximum(shade[part], np.exp(-((far - 1.0) / 0.09) ** 2))
        if c.rng.random() < 0.16 + 0.42 * here * (size > 0.9):  # burst: the skin is gone in the middle, its edge curls up
            hole = c.rng.uniform(0.40, 0.80)
            ox, oy = c.rng.normal(0, 0.16, 2)
            inner = np.hypot(dx / size - ox, dy / size - oy) + 0.16 * warpx[part] - 0.10 * warpy[part]
            opened = smooth(hole + 0.05, hole - 0.05, inner)
            burst[part] = np.maximum(burst[part], opened)
            edge[part] = np.maximum(edge[part], np.exp(-((inner - hole) / 0.085) ** 2) * (far < 1.05))
            height[part] = np.where(opened > 0.5, np.minimum(height[part], 0.02), height[part])
    wrinkles = 0.045 * c.noise(3.2, 0.7, 1.3) * zone
    normal = c.normal(c.blur(height, 0.10) + wrinkles + 0.03 * burst * c.noise(0.9, 0.3, 0.6), 1.0)
    out = smooth(1.0, 0.86, np.maximum(np.abs(c.X / c.w - 0.5), np.abs(c.Y / c.h - 0.5)) * 2)
    heat = zone * (0.42 + 0.16 * dirt(c, p, 70))
    return layers(((dark * (0.55 * heat + 0.35 * shade * zone + 0.75 * burst + 0.95 * edge) + 0.30 * zone ** 2) * out, SOOT), ((0.75 * heat + 0.55 * burst + 0.65 * edge) * out, SCORCH),
                  normal=normal, present=0.9 * np.clip(zone * 1.5, 0, 1) * out)


# ---------------------------------------------------------------- dirt and use


DIRT = (0.86, 1.0, 1.24)  # dust and skin fat on paint: grey with a touch of brown
RUBBER = (0.97, 1.0, 1.03)


def photo(c, p, key, size, kind="Opacity", spread=0.35, turn=None):
    """A photographed dirt that joins itself, as a factor around 1."""
    picture = p.grey(key, kind)
    turn = c.rng.uniform(0, 360) if turn is None else turn
    if c.repeat == "x":  # it only fits together if the size goes into the width and it is not turned
        size, turn = c.w / max(1, round(c.w / size)), 0
    a = c.spread(picture, size, c.rng.uniform(0, size, 2), turn)
    return np.clip(1 + spread * (a - picture.mean()) / picture.std(), 0, 3).astype(np.float32)


def scuffs(c, p, strokes):
    """Rubber and wood rubbed along a wall: each stroke is (x, y, length, width, turn, bend, strength). It is streaked along its way like
    paint from a dry brush, which it takes from a photograph."""
    brush = p.grey("ambientcg/Smear006")
    out = c.zeros()
    for x, y, length, width, turn, bend, strong in strokes:
        cs, sn = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        u0, v0, du, dv = c.rng.uniform(0, 1), c.rng.uniform(0, 1), 0.10 + length * 0.012, 0.035 + width * 0.030
        lead, trail = c.rng.uniform(0.04, 0.2), c.rng.uniform(0.25, 0.7)
        press = np.convolve(np.pad(c.rng.uniform(0.0, 1.25, 11), 1, mode="edge"), (0.25, 0.5, 0.25), "valid")
        reach = length * 0.62 + width + abs(bend)
        for shift in ((-c.w, 0, c.w) if c.repeat == "x" else (0,)):
            x0, x1, y0, y1 = (int(np.clip(v, 0, size)) for v, size in (((x + shift - reach) * c.sx, c.pw), ((x + shift + reach) * c.sx, c.pw), ((y - reach) * c.sy, c.ph), ((y + reach) * c.sy, c.ph)))
            if x1 <= x0 or y1 <= y0:
                continue
            part = np.s_[y0:y1, x0:x1]
            dx, dy = c.X[part] - x - shift, c.Y[part] - y
            s, t = (dx * cs + dy * sn) / length + 0.5, dy * cs - dx * sn
            t = (t - bend * (4 * (s - 0.5) ** 2 - 0.5)) / (width / 2)
            streak = sample(brush, (u0 + s * du) * brush.shape[1], (v0 + t * dv) * brush.shape[0], True, True)
            taper = smooth(0, lead, s) * smooth(1, 1 - trail, s)
            body = smooth(1.0, 0.55, np.abs(t) + 0.25 * (1 - taper))
            pressed = np.interp(s, np.linspace(0, 1, 11), press).astype(np.float32)
            value = body * np.clip(streak * 1.5 - 0.62 + 0.35 * taper + 0.45 * pressed, 0, 1) * np.clip(taper * 1.6, 0, 1) * np.clip(pressed * 1.3, 0, 1) * strong
            out[part] = 1 - (1 - out[part]) * (1 - np.clip(value, 0, 1))
    return out


@mark
def dirt_skirting(c, p, dark=0.50, marks=26):
    """What gathers just above a skirting: dust, splashes from the mop, black marks of shoes. The skirting is at the lower side."""
    up = c.h - c.Y
    uneven = 1 + 0.30 * c.noise(70, 9, 1.5) + 0.16 * c.noise(8, 1.5, 1.1)
    dust = 0.62 * np.exp(-(up / (4.6 * np.clip(uneven, 0.3, 2))) ** 1.1) + 0.30 * np.exp(-(up / (13 * np.clip(uneven, 0.4, 1.8))) ** 1.6)
    dust *= photo(c, p, "ambientcg/SurfaceImperfections014", 100, spread=0.30) * np.clip(uneven, 0.4, 1.7)
    dust += 0.40 * np.exp(-up / 0.8)
    strokes = []
    for _ in range(marks):
        length = float(np.clip(c.rng.lognormal(1.55, 0.55), 1.8, 17))
        strokes.append((c.rng.uniform(0, c.w), c.h - float(np.clip(c.rng.gamma(2.2, 3.6), 2.0, 24)), length, float(np.clip(length * c.rng.uniform(0.04, 0.12), 0.3, 1.3)), c.rng.normal(0, 11) + c.rng.choice([0, 180]), c.rng.normal(0, 0.035) * length, c.rng.uniform(0.25, 0.9)))
    rubbed = scuffs(c, p, strokes)
    out = c.edges(bottom=1.3, top=9, clear=0.1)
    return layers((dark * dust * out, DIRT), (1.5 * rubbed * out, RUBBER))


@mark
def dirt_corner(c, p, dark=0.62):
    """The corner of a room from floor to ceiling: a dark line in the corner itself, dust and touches of hands beside it. The corner is the
    left side of the picture."""
    uneven = np.clip(1 + 0.32 * c.noise(90, 10, 1.6, (1, 2.2)) + 0.12 * c.noise(7, 1.5, 1.0), 0.25, 2)
    ends = 0.72 + 0.60 * np.exp(-(c.h - c.Y) / 26) + 0.45 * np.exp(-c.Y / 18)
    dust = (0.55 * np.exp(-c.X / (2.6 * uneven)) + 0.30 * np.exp(-(c.X / (11 * uneven)) ** 1.4)) * ends * uneven
    dust += 0.55 * np.exp(-c.X / 0.55) * np.clip(0.8 + 0.4 * c.noise(30, 3, 1.2, (0.2, 1)), 0.2, 1.6)
    dust *= photo(c, p, "ambientcg/SurfaceImperfections015", 90, spread=0.28)
    return layers((dark * dust * c.edges(right=16, top=9, bottom=9), DIRT))


@mark
def dirt_ceiling_edge(c, p, dark=0.55):
    """The dust that warm air leaves on a wall under the ceiling: the ceiling is at the upper side."""
    uneven = np.clip(1 + 0.34 * c.noise(60, 9, 1.6) + 0.13 * c.noise(7, 1.6, 1.1), 0.25, 2)
    dust = 0.42 * np.exp(-(c.Y / (3.8 * uneven)) ** 1.1) + 0.32 * np.exp(-(c.Y / (14 * uneven)) ** 1.5) + 0.45 * np.exp(-c.Y / 0.8)
    dust *= photo(c, p, "ambientcg/SurfaceImperfections014", 100, spread=0.26) * uneven
    return layers((dark * dust * c.edges(top=1.3, bottom=12, clear=0.1), DIRT))


@mark
def scuff_marks(c, p, count=18, lines=(), dark=1.7, long=(2.0, 0.55), tilt=20.0):
    """Black marks of heels, chairs and suitcases. lines: a row of rubs at one height (share of the height), as chair backs leave them."""
    strokes = []
    for _ in range(count):
        length = float(np.clip(c.rng.lognormal(*long), 2.5, 0.36 * c.w))
        x, y = (float(np.clip(c.rng.normal(0.5, 0.19), 0.20, 0.80)) * side for side in (c.w, c.h))
        turn, strong = c.rng.normal(0, tilt) + c.rng.choice([0, 180]), c.rng.uniform(0.25, 1.0)
        strokes.append((x, y, length, float(np.clip(length * c.rng.uniform(0.03, 0.10), 0.25, 1.5)), turn, c.rng.normal(0, 0.045) * length, strong))
        for _ in range(c.rng.choice([0, 0, 1, 2])):  # an edge of a sole leaves several beside each other
            strokes.append((x + c.rng.normal(0, 1.5), y + c.rng.normal(0, 1.1), length * c.rng.uniform(0.3, 0.9), c.rng.uniform(0.15, 0.5), turn + c.rng.normal(0, 3), c.rng.normal(0, 0.03) * length, strong * c.rng.uniform(0.3, 0.9)))
    for height, rubs in lines:
        for _ in range(rubs):
            length = float(np.clip(c.rng.lognormal(2.3, 0.6), 3, 0.30 * c.w))
            strokes.append((c.rng.uniform(0.22, 0.78) * c.w, height * c.h + c.rng.normal(0, 1.2), length, c.rng.uniform(0.25, 1.6), c.rng.normal(0, 1.6) + c.rng.choice([0, 180]), c.rng.normal(0, 0.2), c.rng.uniform(0.12, 0.7)))
    rubbed = scuffs(c, p, strokes)
    haze = c.blur(rubbed, 3.0) * 0.45 * photo(c, p, "ambientcg/SurfaceImperfections014", 70)
    out = c.edges(5, 5, 5, 5)
    return layers((dark * rubbed * out, RUBBER), (0.34 * haze * out, DIRT))


@mark
def hands_door(c, p, dark=0.52, spots=((0.50, 0.50, 0.20, 0.17), (0.53, 0.36, 0.17, 0.12))):
    """Where many hands have reached for a handle or a switch: a greasy shade with single prints in it."""
    far = c.zeros()
    for x, y, a, b in spots:
        far = np.maximum(far, np.exp(-(((c.X / c.w - x) / a) ** 2 + ((c.Y / c.h - y) / b) ** 2) ** 0.8))
    far = np.clip(far * (1 + 0.30 * c.noise(18, 3, 1.5)), 0, 1.5)
    prints = c.spread(p.grey("ambientcg/Fingerprints002"), 34, c.rng.uniform(0, 30, 2), 20)
    fine = c.spread(p.grey("ambientcg/Fingerprints007"), 40, c.rng.uniform(0, 30, 2), -15)
    shade = far * (0.32 + 1.05 * np.clip(prints - 0.12, 0, None) + 0.55 * fine) + 0.18 * smooth(0.10, 0.8, far) * np.clip(prints * 2 - 0.5, 0, 1)
    return layers((dark * shade * c.edges(7, 7, 7, 7), (0.72, 1.0, 1.42)))


@mark
def picture_ghost(c, p, frame=(60.0, 80.0), dark=0.40):
    """A picture hung here for years: the wall behind it stayed clean, around it hangs the dust, most of it on its upper edge. In the middle of
    the upper part is the nail."""
    wide, high = frame
    dx, dy = np.abs(c.X - c.w / 2) - wide / 2, np.abs(c.Y - c.h / 2) - high / 2
    wobble = 0.10 * c.noise(20, 2, 1.4)
    apart = np.hypot(np.maximum(dx, 0), np.maximum(dy, 0)) + np.minimum(np.maximum(dx, dy), 0) + wobble
    outside = smooth(-0.12, 0.28, apart)
    top = smooth(c.h / 2 + high * 0.1, c.h / 2 - high * 0.55, c.Y)
    above = np.exp(-np.clip(c.h / 2 - high / 2 - c.Y, 0, None) / 6.0) * (c.Y < c.h / 2 - high / 2 + 0.5) * smooth(wide / 2 + 5, wide / 2 - 4, np.abs(c.X - c.w / 2))
    near = np.clip(apart, 0, None)
    dust = outside * (0.44 * np.exp(-near / 8.5) + 0.34 * np.exp(-near / 1.3)) * (0.62 + 0.55 * top) + 0.42 * above * outside
    runs_ = np.clip(c.noise(5, 0.8, 1.0, (1, 30)), 0, None) * outside * np.exp(-near / 5) * 0.10 * smooth(c.h * 0.2, c.h * 0.6, c.Y)
    dust = (dust + runs_) * photo(c, p, "ambientcg/SurfaceImperfections014", 90, spread=0.24) * np.clip(1 + 0.16 * c.noise(30, 6, 1.5), 0.4, 1.6)
    line = np.exp(-((apart - 0.12) / 0.22) ** 2) * np.clip(0.55 + 0.45 * c.noise(16, 2, 1.2), 0, 1.3) * 0.42
    x, y = c.w / 2 + 0.8, c.h / 2 - high / 2 + 7.5
    nail = smooth(0.42, 0.26, np.hypot(c.X - x, c.Y - y))
    under = np.exp(-(((c.X - x) / 0.35) ** 2)) * smooth(y, y + 0.6, c.Y) * np.exp(-np.clip(c.Y - y, 0, None) / 1.8) * 0.5
    rub = 0.22 * np.exp(-((np.abs(c.X - c.w / 2) - wide * 0.40) / 0.5) ** 2 - ((c.Y - c.h / 2 - high * 0.485) / 0.9) ** 2)  # where its lower corners touched
    out = c.edges(9, 9, 6, 9)
    return layers((dark * (dust + line) * out + 1.9 * nail + 0.35 * under + rub, DIRT))


COFFEE = (0.62, 1.0, 1.55)
WINE = (0.44, 1.25, 0.98)


@mark
def rings_coffee(c, p, rings=((0.36, 0.38, 8.2, 2, 0.95), (0.60, 0.49, 8.2, 3, 0.85), (0.41, 0.66, 7.6, 5, 0.7), (0.72, 0.29, 8.2, 4, 0.55)), dark=0.95):
    """Rings that cups left, out of photographs: x, y, width, which ring, how strong."""
    sheet = p.grey("ambientcg/SurfaceImperfections004")
    middles = ((193, 86), (423, 90), (206, 285), (436, 297), (206, 540), (441, 540))
    side = sheet.shape[0]
    spill = c.zeros()
    for x, y, size, which, strong in rings:
        u, v = (round(k * side / 640) for k in middles[which])
        r = round(76 * side / 640)
        one = sheet[max(v - r, 0):v + r, u - r:u + r]
        if one.shape[0] < 2 * r:
            one = np.pad(one, ((2 * r - one.shape[0], 0), (0, 0)))
        spill = 1 - (1 - spill) * (1 - np.clip(c.stamp(one, size * 152 / 126, (x * c.w, y * c.h), c.rng.uniform(0, 360)) * 1.15, 0, 1) * strong)
    pen = c.pen(4)
    for _ in range(11):
        pen.dot(c.rng.uniform(0.16, 0.84) * c.w, c.rng.uniform(0.16, 0.84) * c.h, float(np.clip(c.rng.lognormal(-1.9, 0.5), 0.06, 0.4)))
    drops = c.rounded(pen.done(), 0.05)
    spill = np.maximum(spill, 0.35 * drops + 0.9 * np.clip(drops - c.blur(drops, 0.06), 0, 1) * drops)
    return layers((dark * spill * c.edges(2, 2, 2, 2), COFFEE))


@mark
def spill(c, p, tint="wine", dark=1.1, aim=-25.0, size=0.21, drops=70, edge=0.75, runny=0.5):
    """A glass was knocked over: a pool that shot out one way, drops and splashes ahead of it, darker where it dries at the rim."""
    cs, sn = math.cos(math.radians(aim)), -math.sin(math.radians(aim))
    small = min(c.w, c.h)
    middle = np.array([c.w * (0.5 - cs * 0.13), c.h * (0.5 - sn * 0.13)])
    far = np.full_like(c.X, 1e3)
    lobes = [(0.0, 0.0, 1.0)] + [(c.rng.uniform(0.35, 1.25), c.rng.normal(0, 0.42), c.rng.uniform(0.30, 0.66)) for _ in range(7)]
    for along, aside, r in lobes:
        x, y = middle + small * size * (along * np.array([cs, sn]) + aside * np.array([-sn, cs]))
        dx, dy = c.X - x, c.Y - y
        one = np.hypot((dx * cs + dy * sn) / (1.25 if along else 1.0), dy * cs - dx * sn) / (r * size * small)
        far = -np.log(np.exp(-5 * far) + np.exp(-5 * one)) / 5
    pool = c.rounded(smooth(1.02, 0.98, far + 0.10 * c.noise(small * 0.36, 6.0, 2.2)), 0.55)
    pen = c.pen(4)
    for _ in range(drops):
        turn = c.rng.normal(0, 0.55) if c.rng.random() < 0.8 else c.rng.uniform(0, 6.3)
        reach = small * size * c.rng.uniform(1.1, 1.2 + 1.15 * math.exp(-abs(turn) * 0.8))
        way = np.array([cs * math.cos(turn) - sn * math.sin(turn), sn * math.cos(turn) + cs * math.sin(turn)])
        at, r = middle + way * reach, float(np.clip(c.rng.lognormal(-1.7, 0.75), 0.05, 1.1)) * small / 60
        stretch = 1 + c.rng.uniform(0.2, 3.2) * (reach / small)
        for k in np.linspace(-1, 1, 15):  # a drop, drawn out the way it flew
            pen.dot(*(at + way * r * stretch * k), r * math.sqrt(1.02 - k * k) * (1 + 0.25 * k))
    splash = pen.done()
    wet = np.maximum(pool, splash)
    into = c.distance(wet < 0.5, 4.0)
    rim = np.exp(-into / 0.32) * wet
    soaked = c.blur(wet, 0.7) * (1 - wet)
    thick = (0.62 * wet * (1 + 0.16 * c.noise(small * 0.3, 2, 1.6)) + edge * rim + runny * 0.10 * soaked) * np.clip(photo(c, p, "ambientcg/SurfaceImperfections016", 50, spread=0.10), 0.5, 1.5)
    colors = {"wine": WINE, "coffee": COFFEE}
    out = c.edges(2.5, 2.5, 2.5, 2.5)
    return layers((dark * thick * out, colors[tint]), (0.10 * wet * out, WATER), present=0.85 * wet * out)


@mark
def spill_food(c, p, strands=34):
    """A plate of spaghetti went down: tomato sauce, smeared to one side, and the heap of strands on it."""
    small = min(c.w, c.h)
    x0, y0 = c.w * 0.49, c.h * 0.51
    dx, dy = c.X - x0, c.Y - y0
    r = np.hypot(dx * 0.92 + dy * 0.12, dy * 1.10) / small
    pen = c.pen(4)
    for _ in range(46):
        turn, far = c.rng.uniform(0, 6.3), small * c.rng.triangular(0.22, 0.26, 0.42)
        size = float(np.clip(c.rng.lognormal(-1.9, 0.7), 0.05, 0.8))
        for k in np.linspace(-1, 1, 9):
            pen.dot(x0 + math.cos(turn) * (far + size * 1.5 * k), y0 + math.sin(turn) * (far + size * 1.5 * k), size * math.sqrt(1.02 - k * k))
    body = c.rounded(smooth(0.235, 0.225, r + 0.045 * c.noise(small * 0.4, 5, 2.0)), 0.4)
    sauce = np.maximum(body, pen.done())
    look, place = p.color("ambientcg/Smear008", "Color"), (7, 3)
    relief = c.spread(p.grey("ambientcg/Smear008", "Displacement"), 30, place)
    light = c.spread(look.mean(-1), 30, place)
    light = light / light.mean()
    lumps = np.clip(c.noise(1.6, 0.35, 0.8), -1.5, 3)
    red = np.array([0.335, 0.034, 0.008], np.float32) * (0.35 + 0.65 * light + 0.10 * lumps)[..., None]
    edge = np.exp(-c.distance(sauce < 0.5, 1.6) / 0.35)
    red = np.clip(red * (1 + 0.35 * edge)[..., None], 0, 1)
    height = sauce * (0.10 + 0.10 * relief + 0.04 * lumps)
    color, heap = red, c.zeros()
    for k in range(strands):  # one over the other
        turn = c.rng.uniform(0, 6.3)
        at = np.array([x0, y0]) + c.rng.normal(0, small * 0.060, 2)
        bend, points = c.rng.normal(0, 0.30), [at]
        for _ in range(26):
            bend = 0.86 * bend + c.rng.normal(0, 0.085)
            home = math.atan2(y0 - at[1], x0 - at[0])
            away = math.hypot(x0 - at[0], y0 - at[1]) / (small * 0.20)
            turn += bend + 0.24 * min(away, 1.6) ** 2 * math.sin(home - turn)
            at = at + 0.95 * np.array([math.cos(turn), math.sin(turn)])
            points.append(at)
        one = c.pen(4)
        one.line(curve(np.array(points), 6), 0.27)
        flat = one.done()
        soft = c.blur(flat, 0.07)
        round_ = np.clip(soft / max(soft.max(), 1e-3), 0, 1)
        shade = c.blur(np.roll(np.roll(flat, 2, 0), 2, 1), 0.13)
        color = color * (1 - 0.62 * np.clip(shade * 1.25 - flat, 0, 1))[..., None]
        tone = np.array([0.62, 0.39, 0.135], np.float32) * c.rng.uniform(0.85, 1.08)
        coated = np.clip(smooth(-0.4, 1.3, c.noise(6, 0.7, 1.3)) * 0.85, 0, 1)[..., None]
        strand = (tone * (1 - coated) + np.array([0.46, 0.105, 0.018], np.float32) * coated) * (0.42 + 0.58 * round_[..., None])
        color = over(color, strand, flat)
        height = np.maximum(height, flat * (0.05 + 0.22 * round_ + 0.006 * k))
        heap = np.maximum(heap, flat)
    for _ in range(13):  # basil and pieces of tomato
        x, y = np.array([x0, y0]) + c.rng.normal(0, small * 0.10, 2)
        one, size, turn = c.pen(4), c.rng.uniform(0.25, 0.8), c.rng.uniform(0, 6.3)
        ring = [(x + size * (math.cos(a) * math.cos(turn) - 0.5 * math.sin(a) * math.sin(turn)) * w, y + size * (math.cos(a) * math.sin(turn) + 0.5 * math.sin(a) * math.cos(turn)) * w) for a, w in zip(np.linspace(0, 6.28, 12, endpoint=False), c.rng.uniform(0.75, 1.2, 12))]
        one.polygon(curve(ring, 4, True))
        flat = one.done()
        tone = np.array([0.045, 0.105, 0.018] if c.rng.random() < 0.55 else [0.42, 0.040, 0.012], np.float32)
        color = over(color * (1 - 0.5 * np.clip(c.blur(np.roll(flat, 2, 0), 0.12) - flat, 0, 1))[..., None], tone * (0.6 + 0.6 * c.blur(flat, 0.12))[..., None], flat)
        height = np.maximum(height, flat * 0.25)
        heap = np.maximum(heap, flat)
    mask = np.maximum(np.clip(sauce * (0.80 + 0.30 * light), 0, 1), heap) * c.edges(2, 2, 2, 2)
    return {"color": np.clip(color, 0.03, 0.8), "mask": mask, "normal": c.normal(c.blur(height, 0.05), 0.7)}


@mark
def wear_path(c, p, dark=0.34):
    """Years of feet along a corridor: darker and flatter in the middle, softly fading to both sides."""
    middle = c.h / 2 + 4 * c.noise(120, 30, 1.8)
    band = np.exp(-(np.abs(c.Y - middle) / (c.h * 0.23)) ** 2.4)
    worn = band * np.clip(0.75 + 0.22 * c.noise(46, 7, 1.4, (2.2, 1)) + 0.10 * c.noise(9, 1.5, 1.0, (2, 1)), 0.1, 1.6)
    worn *= photo(c, p, "ambientcg/SurfaceImperfections016", 100, spread=0.22)
    return layers((dark * worn * c.edges(top=c.h * 0.2, bottom=c.h * 0.2), DIRT))


@mark
def dirt_floor(c, p, dark=0.40, rubs=60):
    """Grey dirt that was walked in, for anywhere on a floor: dust in the grain of the floor, faint rubs of soles."""
    r = np.hypot(c.X / c.w - 0.5, c.Y / c.h - 0.5) * 2 + 0.15 * c.noise(c.w * 0.4, 14, 1.8)
    body = smooth(0.95, 0.20, r)
    fine = photo(c, p, "ambientcg/SurfaceImperfections015", 120, spread=0.55) * photo(c, p, "ambientcg/SurfaceImperfections008", 210, spread=0.42)
    dust = body ** 1.4 * (0.60 + 0.12 * c.noise(50, 8, 1.6)) * np.clip(fine, 0.05, 2.6)
    strokes = [(c.w * float(np.clip(c.rng.normal(0.5, 0.17), 0.15, 0.85)), c.h * float(np.clip(c.rng.normal(0.5, 0.17), 0.15, 0.85)), c.rng.uniform(5, 24), c.rng.uniform(0.6, 5.0), c.rng.uniform(0, 360), c.rng.normal(0, 0.8), c.rng.uniform(0.04, 0.32)) for _ in range(rubs)]
    return layers((dark * np.clip(dust, 0, 2.5) * c.edges(12, 12, 12, 12), DIRT), (0.8 * scuffs(c, p, strokes) * c.edges(12, 12, 12, 12), RUBBER))


@mark
def drag_marks(c, p, dark=1.35, tracks=((0.34, 8.0), (0.66, 7.0))):
    """Something heavy was pulled away in a hurry: two dark, streaked tracks from the upper end down, that jerk aside and end."""
    brush = p.grey("ambientcg/Smear006")
    way = Canvas((c.h, 1), (c.ph, 2), 0)
    way.rng = c.rng
    sway = 3.0 * way.noise(230, 90, 2.4)[0]
    out = c.zeros()
    for at, wide in tracks:
        own = sway + 0.5 * way.noise(160, 60, 2.2)[0]
        t = (c.X - at * c.w - own[:, None]) / (wide / 2 * (1 + 0.10 * way.noise(90, 20, 1.6)[0][:, None]))
        u, v = c.Y / 85 + c.rng.uniform(0, 1), t * 0.085 + c.rng.uniform(0, 1)
        streak = sample(brush, u * brush.shape[1], v * brush.shape[0], True, True)
        press = np.clip(0.80 + 0.26 * way.noise(90, 14, 1.4)[0] + 0.12 * way.noise(6, 1.5, 0.9)[0], 0.1, 1.3)[:, None]
        length = smooth(5, 26, c.Y) * smooth(c.h - 6, c.h * 0.62, c.Y)
        out = np.maximum(out, smooth(1.05, 0.70, np.abs(t)) * np.clip(streak * 1.55 - 0.42 + 0.35 * press, 0, 1) * length * press)
    haze = c.blur(out, 3) * 0.3
    return layers((dark * out * c.edges(4, 4, 3, 3), RUBBER), (0.4 * haze * c.edges(4, 4, 3, 3), DIRT))
