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
