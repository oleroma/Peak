"""Draws the pictures that New York's pavement needs and nobody gives away: flags with their joints, gum and cracks, and
kerb stones of granite with rust and tyre rub. Everything is put together from CC0 photographs of Poly Haven.

    pavement()  Pavement_*.jpg   4 x 4 flags on 500 cm, 4096 across. Each real flag (build_ground.py) wears one of the 16.
    kerbs()     Kerbs_*.jpg      eight kerb stones of 180 cm, their top and front unrolled, 2048 across.

Both keep the heights in centimetres that belong to the pictures, so that a crack in the stone lies under the crack in the picture.
Runs in the Python that has Blender (it needs scipy).
"""
import pathlib

import numpy as np
from PIL import Image
from scipy import ndimage

import street_lib as st

FOLDER = st.BUILT / "Street" / "Ground"
FLAG, CELL, GRID = 125.0, 1024, 4   # cm of a flag with its joint, pixels of it, flags along a side
PX = CELL / FLAG                    # pixels to a centimetre
KERB_LONG, KERB_ROWS, KERB_WIDE = 180.0, 8, 2048
KPX = KERB_WIDE / KERB_LONG
CRACKED = {"FlagCrackedA": 6, "FlagCrackedB": 7, "FlagCrackedC": 8}  # which flag of the picture belongs to which model
FLAGS = {"FlagA": 0, "FlagB": 1, "FlagC": 2, "FlagD": 3, "FlagE": 4, "FlagF": 5, **CRACKED, "FlagPatched": 9, "FlagHalf": 10}


def linear(a):
    a = np.asarray(a, np.float32) / 255
    return np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4).astype(np.float32)


def coded(a):
    a = np.clip(a, 0, 1)
    return (np.where(a <= 0.0031308, a * 12.92, 1.055 * a ** (1 / 2.4) - 0.055) * 255 + 0.5).astype(np.uint8)


def photo(name, role, wide):
    """A picture of Poly Haven, `wide` pixels across."""
    im = Image.open(st.on_disk(st.surface(name)[role])).convert("RGB")
    return np.asarray(im.resize((wide, wide), Image.LANCZOS))


def soft(shape, size, seed, octaves=4, wrap="wrap"):
    """Clouds from 0 to 1 that repeat, `size` in pixels."""
    r, out, total = np.random.default_rng(seed), np.zeros(shape, np.float32), 0.0
    for n in range(octaves):
        cells = [max(int(round(s * 2 ** n / size)), 1) for s in shape]
        field = r.random(cells).astype(np.float32)
        field = np.pad(field, 2, mode="wrap")
        at = [(np.arange(s, dtype=np.float32) + 0.5) * c / s - 0.5 + 2 for s, c in zip(shape, cells)]
        rows = ndimage.map_coordinates(field, np.meshgrid(*at, indexing="ij"), order=3 if min(cells) > 3 else 1, mode="nearest", prefilter=False)
        out += rows * 0.5 ** n
        total += 0.5 ** n
    out /= total
    lo, hi = np.percentile(out, (1, 99))
    return np.clip((out - lo) / (hi - lo), 0, 1)


def smooth(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def bent(height, per_cm, strength=1.0):
    """The normal map (OpenGL form) of heights in cm; rows run down the picture."""
    dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * per_cm / 2 * strength
    dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * per_cm / 2 * strength
    return np.stack([-dx, dy], -1)


def packed(slopes):
    n = np.concatenate([slopes, np.ones(slopes.shape[:2] + (1,), np.float32)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return (n * 127.5 + 128).clip(0, 255).astype(np.uint8)


def slopes_of(picture):
    n = picture.astype(np.float32) / 127.5 - 1
    return n[..., :2] / np.maximum(n[..., 2:], 0.2)


def crack_line(random, start, end, wander, step=6.0):
    """A broken line from start to end in pixels."""
    start, end = np.array(start, float), np.array(end, float)
    n = max(int(np.hypot(*(end - start)) / step), 2)
    side = np.array([-(end - start)[1], (end - start)[0]]) / np.hypot(*(end - start))
    walk = np.cumsum(random.normal(0, 1, n + 1))
    walk = walk - np.linspace(walk[0], walk[-1], n + 1)
    jag = random.normal(0, 0.35, n + 1)
    return start + np.linspace(0, 1, n + 1)[:, None] * (end - start) + side * ((walk * wander * step * 0.22 + jag * step)[:, None])


def distance_to(line, shape, reach):
    """Distance in pixels to a line of points and which side of it one is on, near it."""
    far = np.full(shape, reach, np.float32)
    side = np.zeros(shape, np.float32)
    yy, xx = np.mgrid[: shape[0], : shape[1]].astype(np.float32)
    for (x0, y0), (x1, y1) in zip(line, line[1:]):
        lo_x, hi_x = int(max(min(x0, x1) - reach, 0)), int(min(max(x0, x1) + reach + 2, shape[1]))
        lo_y, hi_y = int(max(min(y0, y1) - reach, 0)), int(min(max(y0, y1) + reach + 2, shape[0]))
        if lo_x >= hi_x or lo_y >= hi_y:
            continue
        x, y = xx[lo_y:hi_y, lo_x:hi_x], yy[lo_y:hi_y, lo_x:hi_x]
        dx, dy = x1 - x0, y1 - y0
        t = np.clip(((x - x0) * dx + (y - y0) * dy) / max(dx * dx + dy * dy, 1e-6), 0, 1)
        d = np.hypot(x - x0 - t * dx, y - y0 - t * dy)
        part, sign = far[lo_y:hi_y, lo_x:hi_x], side[lo_y:hi_y, lo_x:hi_x]
        near = d < part
        part[near] = d[near]
        sign[near] = np.sign((x - x0) * dy - (y - y0) * dx)[near]
    return far, side


def half_plane(line, shape):
    """1 on one side of a line that runs from edge to edge, 0 on the other."""
    from PIL import ImageDraw
    im = Image.new("L", (shape[1], shape[0]), 0)
    pts = [tuple(p) for p in line]
    a, b = pts[0], pts[-1]
    far = 4 * max(shape)
    d = np.array(b) - np.array(a)
    n = np.array([-d[1], d[0]]) / np.hypot(*d)
    u = d / np.hypot(*d)
    ring = [tuple(np.array(a) - u * far)] + pts + [tuple(np.array(b) + u * far), tuple(np.array(b) + u * far + n * far), tuple(np.array(a) - u * far + n * far)]
    ImageDraw.Draw(im).polygon(ring, fill=255)
    return np.asarray(im, np.float32) / 255


def flag(index, sources):
    """One flag of 1024 x 1024 with its half joints: linear colour, slopes, roughness, occlusion, height in cm."""
    random = np.random.default_rng(1000 + index)
    broom, broom_n, sand, sand_n, blot, stones, stones_n = sources
    n = CELL
    shape = (n, n)
    old = random.random()
    # Two finishes: broomed, and worn down to the sand. The broom was drawn across the walk, now and then along it.
    ox, oy = random.integers(0, broom.shape[0], 2)
    take = lambda a: np.roll(a, (ox, oy), (0, 1))[:n, :n]  # noqa: E731
    fine, slope = take(broom), take(broom_n)
    if index % 5 == 3:
        fine, slope = np.rot90(fine), np.rot90(slope)[..., ::-1] * (1, -1)
    worn = smooth(soft(shape, 420, 50 + index), 0.35, 0.8)[..., None] * (0.55 + 0.45 * old)
    fine = fine * (1 - worn) + take(sand) * worn
    slope = slope * (1 - worn * 0.8) + take(sand_n) * worn * 0.8
    tone = (0.27, 0.33, 0.24, 0.30, 0.37, 0.22, 0.29, 0.25, 0.32, 0.27, 0.31, 0.35, 0.23, 0.28, 0.34, 0.26)[index]
    cast = np.array([1.0, 0.975, 0.925]) * (1 + random.normal(0, 0.012, 3))
    colour = tone * fine * cast * (0.84 + 0.32 * np.roll(blot, random.integers(0, n, 2), (0, 1))[:n, :n, None])

    yy, xx = np.mgrid[:n, :n].astype(np.float32)
    x, y = (xx + 0.5) / PX, (yy + 0.5) / PX
    wave = lambda s: (soft((1, n), 260, s, 3)[0] - 0.5) * 0.35  # noqa: E731  a joint is never quite straight
    west, east, north, south = x - 0.5 - wave(index * 9 + 1)[:, None], FLAG - 0.5 - x - wave(index * 9 + 2)[:, None], y - 0.5 - wave(index * 9 + 3)[None], FLAG - 0.5 - y - wave(index * 9 + 4)[None]
    rim = np.minimum(np.minimum(west, east), np.minimum(north, south))  # cm from the edge of the stone, negative in the joint
    if index == FLAGS["FlagHalf"]:  # two halves side by side
        rim = np.minimum(rim, np.abs(x - FLAG / 2) - 0.5)
    # The mason's edging tool left a smooth band of 5 cm with a fine step at its inner side.
    band = 1 - smooth(rim, 4.7, 5.3)
    bare = smooth(soft(shape, 60, 80 + index, 3), 0.62, 0.9) * 0.5  # where it wore off
    band *= 1 - bare
    slope = slope * (1 - 0.75 * band[..., None])
    colour = colour * (1 - 0.55 * band[..., None]) + (tone * cast * 1.06) * 0.55 * band[..., None]
    height = 1.2 - 0.09 * band * smooth(rim, 5.4, 4.6) - 0.0
    height = height - 0.55 * (1 - np.sqrt(np.clip(1 - (1 - np.clip(rim / 0.75, 0, 1)) ** 2, 0, 1)))  # the rounded edge
    rough = 0.90 - 0.10 * band
    stain = np.ones(shape, np.float32)

    # Broken corners and edges: the sand and the stones inside show, dirt lies in them.
    raw = np.zeros(shape, np.float32)
    ragged = soft(shape, 26, 300 + index, 4) - 0.5
    for _ in range(random.integers(1, 4) if index not in (4, 11) else 0):
        corner = random.random() < 0.55
        cx, cy = (random.choice([0.4, FLAG - 0.4], 2)) if corner else (random.choice([0.4, FLAG - 0.4]), random.uniform(10, FLAG - 10))
        if not corner and random.random() < 0.5:
            cx, cy = cy, cx
        a, b = random.uniform(2.5, 8.5) if corner else random.uniform(3, 11), random.uniform(1.5, 5)
        if abs(cx - FLAG / 2) < abs(cy - FLAG / 2) and not corner:
            a, b = a, b * 0.7
        elif not corner:
            a, b = b * 0.7, a
        else:
            b = a * random.uniform(0.6, 1.2)
        d = ((x - cx) / a) ** 2 + ((y - cy) / b) ** 2
        raw = np.maximum(raw, smooth(1 - d + ragged * 1.1, 0.0, 0.22))
    if index in (5, 9, 12, 7):  # frost lifted the skin off
        cx, cy, a = random.uniform(30, 95), random.uniform(30, 95), random.uniform(9, 20)
        d = ((x - cx) / a) ** 2 + ((y - cy) / (a * random.uniform(0.5, 1.4))) ** 2
        raw = np.maximum(raw, smooth(1 - d + ragged * 2.2, 0.05, 0.25) * 0.55)
    depth = raw * (0.55 + 0.5 * soft(shape, 14, 340 + index, 3))
    height = height - depth * (0.35 + 0.65 * (rim < 6))
    colour = colour * (1 - raw[..., None]) + stones[:n, :n] * 0.72 * tone / 0.3 * raw[..., None]
    slope = slope * (1 - raw[..., None]) + stones_n[:n, :n] * 1.4 * raw[..., None]

    # Cracks go from edge to edge, one side stands a little higher.
    crack = np.zeros(shape, np.float32)
    lines = []
    e = n - 1
    ways = {6: [((0, 0.38), (1, 0.61))], 7: [((0.33, 0), (0.58, 1)), ((0.47, 0.5), (1, 0.32))], 8: [((0, 0.72), (0.66, 0)), ((0.31, 0.37), (1, 0.83)), ((0.62, 0.59), (0.55, 1))],
            2: [((0.86, 0), (1, 0.17))], 13: [((0, 0.21), (0.27, 0))]}.get(index, [])
    for k, (p, q) in enumerate(ways):
        line = crack_line(random, (p[0] * e, p[1] * e), (q[0] * e, q[1] * e), 1.0)
        lines.append(line / PX)
        far, _ = distance_to(line, shape, 60)
        wide = (0.9 + 1.5 * soft(shape, 90, 500 + index + k, 3)) * (1.25 if index in CRACKED.values() else 0.8)
        crack = np.maximum(crack, 1 - smooth(far, wide * 0.55, wide * 1.7))
        crumbled = smooth(1 - far / (wide * 7) + ragged * 1.5, 0.35, 0.6) * smooth(soft(shape, 130, 520 + index + k, 2), 0.62, 0.8)
        height = height - 0.35 * crumbled
        colour = colour * (1 - 0.45 * crumbled[..., None])
        if k < 2 and index in CRACKED.values():
            lift = half_plane(line, shape)
            slant = (0.22, 0.45, 0.30)[index - 6] if k == 0 else 0.18
            height = height - slant * (lift if k == 0 else lift * half_plane(np.array(lines[0]) * PX, shape))
    for k in range(random.integers(0, 3)):  # hair cracks
        a, b = random.uniform(0, e, 2), random.uniform(0, e, 2)
        far, _ = distance_to(crack_line(random, a, b, 1.6), shape, 8)
        crack = np.maximum(crack, (1 - smooth(far, 0.4, 1.5)) * 0.45 * smooth(soft(shape, 160, 560 + index + k, 2), 0.25, 0.6))
    height = height - 0.55 * crack

    if index == 9:  # a repair of darker cement, trowelled smooth
        patch = smooth(np.minimum(np.minimum(x - 58, 125.5 - x), np.minimum(y - 38, 92 - y)) + ragged * 1.4, 0, 0.35)
        colour = colour * (1 - patch[..., None]) + (0.17 * np.array([1, 0.98, 0.95]) * (0.85 + 0.3 * blot[:n, :n, None])) * patch[..., None]
        slope = slope * (1 - 0.85 * patch[..., None])
        height = height + 0.16 * patch
        rough = rough - 0.12 * patch

    # Dirt lives in the joints and creeps out of them; feet keep the middle clean.
    dirt = np.exp(-np.maximum(rim, 0) / (1.2 + 5 * soft(shape, 150, 600 + index, 3) ** 2)) * 0.62
    dirt = np.maximum(dirt, smooth(soft(shape, 300, 640 + index, 5), 0.66, 1.0) * 0.38)
    colour = colour * (1 - dirt[..., None] * np.array([0.70, 0.73, 0.78]))
    for k in range(random.integers(1, 4)):  # coffee, oil, and what drips from bags
        cx, cy, a = random.uniform(0, FLAG), random.uniform(0, FLAG), random.uniform(4, 17)
        d = np.hypot(x - cx, (y - cy) * random.uniform(0.7, 1.3)) / a + (soft(shape, 90, 700 + index * 4 + k, 4) - 0.5) * 1.1
        spill = (1 - smooth(d, 0.75, 1.0)) * (0.55 + 0.45 * smooth(d, 0.4, 0.95)) * random.uniform(0.12, 0.42)
        stain *= 1 - spill
        rough = rough - spill * 0.35
    if index in (3, 14):  # rust from an iron foot
        d = np.hypot(x - 102, y - 24)
        run = np.exp(-d / 9) * (0.4 + soft(shape, 40, 760 + index, 4))
        colour = colour * (1 - np.clip(run, 0, 0.8)[..., None] * np.array([0.25, 0.62, 0.86]))
    colour = colour * stain[..., None]
    # Chewing gum, trodden flat and black.
    gum = np.zeros(shape, np.float32)
    age = np.ones(shape, np.float32)
    for _ in range(int(random.integers(5, 15))):
        cx, cy, a = random.uniform(2, FLAG - 2), random.uniform(2, FLAG - 2), random.uniform(0.7, 1.75)
        x0, x1, y0, y1 = (int(max((c - 3 * a) * PX, 0)) if low else int(min((c + 3 * a) * PX, n)) for c, low in ((cx, True), (cx, False), (cy, True), (cy, False)))
        turn, flat = random.uniform(0, 3.14), random.uniform(0.7, 1.0)
        u, v = x[y0:y1, x0:x1] - cx, y[y0:y1, x0:x1] - cy
        p, q = u * np.cos(turn) + v * np.sin(turn), (v * np.cos(turn) - u * np.sin(turn)) / flat
        spot = 1 - smooth(np.hypot(p, q) / a + ragged[y0:y1, x0:x1] * 0.35, 0.82, 1.02)
        spot = spot * random.uniform(0.55, 0.95)
        gum[y0:y1, x0:x1] = np.maximum(gum[y0:y1, x0:x1], spot)
        age[y0:y1, x0:x1] = np.where(spot > 0.05, random.uniform(0.7, 1.9), age[y0:y1, x0:x1])
    colour = colour * (1 - gum[..., None]) + (0.030 * age[..., None] * np.array([1.0, 0.97, 0.92])) * gum[..., None]
    slope = slope * (1 - 0.8 * gum[..., None])
    height = height + 0.07 * gum
    rough = rough * (1 - gum) + 0.52 * gum

    # What lies in cracks and joints is black dirt with some sand in it.
    joint = np.maximum(1 - smooth(rim, -0.12, 0.10), crack)
    filth = np.array([0.036, 0.032, 0.027]) * (0.6 + 1.3 * stones[:n, :n, 1:2] ** 1.5)
    colour = colour * (1 - joint[..., None]) + filth * joint[..., None]
    height = np.where(rim < 0.05, np.minimum(height, 0.42 + 0.25 * ragged), height)
    rough = rough * (1 - joint) + 0.97 * joint
    shade = np.clip(1 - 0.55 * (1 - smooth(rim, -0.2, 1.0)) - 0.5 * crack - 0.25 * raw, 0.25, 1)
    return colour.astype(np.float32), slope.astype(np.float32), np.clip(rough, 0.3, 1), shade, height.astype(np.float32), lines


def pavement(size=4096):
    wide = int(round(200 * PX))
    detail = lambda a: (a.mean(-1, keepdims=True) * 0.85 + a * 0.15) / ndimage.gaussian_filter(a.mean(-1), 60, mode="wrap")[..., None]  # noqa: E731
    broom, sand = detail(linear(photo("brushed_concrete_03", "color", wide))), detail(linear(photo("granular_concrete", "color", int(round(240 * PX)))))
    big = lambda a: np.pad(a, ((0, 1400), (0, 1400), (0, 0)), mode="wrap")  # noqa: E731
    broom_n, sand_n = slopes_of(photo("brushed_concrete_03", "normal", wide)), slopes_of(photo("granular_concrete", "normal", int(round(240 * PX))))
    blot = linear(photo("brushed_concrete_2", "color", 1400)).mean(-1)
    blot = ndimage.gaussian_filter(blot, 3, mode="wrap")
    lo, hi = np.percentile(blot, (2, 98))
    blot = np.clip((blot - lo) / (hi - lo), 0, 1)
    stones, stones_n = linear(photo("gravel_embedded_concrete", "color", 1400)), slopes_of(photo("gravel_embedded_concrete", "normal", 1400))
    stones = np.pad(stones, ((0, 300), (0, 300), (0, 0)), mode="wrap")
    stones_n = np.pad(stones_n, ((0, 300), (0, 300), (0, 0)), mode="wrap")
    sources = (big(broom), big(broom_n), big(sand)[: wide + 1400, : wide + 1400], big(sand_n)[: wide + 1400, : wide + 1400], blot, stones, stones_n)
    n = CELL * GRID
    colour, orm = np.empty((n, n, 3), np.uint8), np.empty((n, n, 3), np.uint8)
    slopes, heights = np.empty((n, n, 2), np.float32), np.empty((n, n), np.float32)
    lines = {}
    for i in range(GRID * GRID):
        c, s, r, a, h, crack = flag(i, sources)
        rows, columns = slice(i // GRID * CELL, (i // GRID + 1) * CELL), slice(i % GRID * CELL, (i % GRID + 1) * CELL)
        colour[rows, columns], slopes[rows, columns], heights[rows, columns] = coded(c), s, h
        orm[rows, columns] = (np.stack([a, r, np.zeros_like(a)], -1) * 255 + 0.5).astype(np.uint8)
        lines[i] = crack
    normal = packed(slopes * 0.9 + bent(ndimage.gaussian_filter(heights, 0.8, mode="wrap"), PX, 0.7))
    keep(FOLDER, "Pavement", colour, normal, orm, size)
    st.CACHE.mkdir(parents=True, exist_ok=True)
    np.savez_compressed(st.CACHE / "pavement_heights.npz", heights=heights.astype(np.float16), lines=np.array(lines, dtype=object))


def keep(folder, name, colour, normal, orm, size, quality=(84, 86, 80)):
    folder.mkdir(parents=True, exist_ok=True)
    for role, data, q in zip(("Color", "Normal", "ORM"), (colour, normal, orm), quality):
        im = Image.fromarray(data)
        if im.width != size:
            im = im.resize((size, round(im.height * size / im.width)), Image.LANCZOS)
        im.save(folder / f"{name}_{role}.jpg", quality=q, subsampling=0 if role == "Normal" else 2)
        print(f"{name}_{role}: {(folder / f'{name}_{role}.jpg').stat().st_size / 1e6:.1f} MB", flush=True)


# ---------------------------------------------------------------- kerbs

KERB_ROUND = 1.7                                   # the worn edge
KERB_TOP, KERB_FRONT = 16.8 - KERB_ROUND, 13.6 - KERB_ROUND
KERB_ARC = np.pi / 2 * KERB_ROUND
KERB_SPAN = KERB_TOP + KERB_ARC + KERB_FRONT       # cm of top, edge and front laid flat


def kerbs():
    """Eight rows: four stones, one more for corners and short ones, one with yellow paint left on it, one of concrete with a steel
    face, one of plain concrete. v = 0 is where the pavement begins."""
    n, high = KERB_WIDE, KERB_WIDE // KERB_ROWS
    vpx = high / KERB_SPAN
    grain = linear(photo("gravel_embedded_concrete", "color", 1024))   # half its real size: that makes granite of it
    grain_n = slopes_of(photo("gravel_embedded_concrete", "normal", 1024))
    cast_stone, cast_stone_n = linear(photo("granular_concrete", "color", 2048)), slopes_of(photo("granular_concrete", "normal", 2048))
    plate, plate_n = linear(photo("rusty_metal_04", "color", 2048)), slopes_of(photo("rusty_metal_04", "normal", 2048))
    grain = np.tile(grain, (2, 2, 1))
    grain_n = np.tile(grain_n, (2, 2, 1))
    colour, orm = np.empty((n, n, 3), np.uint8), np.full((n, n, 3), 255, np.uint8)
    slopes, heights = np.zeros((n, n, 2), np.float32), np.zeros((n, n), np.float32)
    colour[:] = 90
    for row in range(KERB_ROWS):
        random = np.random.default_rng(70 + row)
        shape = (high, n)
        yy, xx = np.mgrid[:high, :n].astype(np.float32)
        u, v = (xx + 0.5) / KPX, (yy + 0.5) / vpx
        front = smooth(v, KERB_TOP, KERB_TOP + KERB_ARC)          # 0 on top, 1 on the face
        shift = random.integers(0, 1000, 2)
        g = np.roll(grain, shift, (0, 1))[:high, :n]
        gn = np.roll(grain_n, shift, (0, 1))[:high, :n]
        grey = g.mean(-1, keepdims=True)
        # Blue-grey, and each stone from another place of the quarry.
        cast = np.array([(0.95, 0.985, 1.02), (0.99, 0.99, 0.98), (0.93, 0.975, 1.03), (1.02, 0.98, 0.93), (0.96, 0.985, 1.01), (0.98, 0.985, 0.99), (1, 0.975, 0.93), (1, 0.975, 0.93)][row])
        tone = (0.82, 0.98, 0.72, 0.90, 0.85, 0.88, 0.9, 1.0)[row]
        if row > 5:
            g, gn = np.roll(cast_stone, shift, (0, 1))[:high, :n] * 0.62, np.roll(cast_stone_n, shift, (0, 1))[:high, :n]
            grey = g.mean(-1, keepdims=True)
        c = (grey * 0.8 + g * 0.2) * cast * tone * (0.88 + 0.24 * soft(shape, 300, 900 + row, 4)[..., None])
        c = c ** 1.12 * 1.05
        height = np.zeros(shape, np.float32) - 0.10 * soft(shape, 7, 920 + row, 2) - 0.14 * soft(shape, 60, 930 + row, 3)  # hammered
        rough = np.full(shape, 0.80, np.float32) - 0.16 * smooth(np.abs(v - KERB_TOP - KERB_ARC * 0.4), 3.5, 0.5)  # feet and wheels polish the edge
        # Drill holes of the quarry at the foot of one face.
        if row in (1, 3):
            for cx in np.arange(random.uniform(10, 24), 176, random.uniform(17, 21)):
                cx = cx + random.normal(0, 2.2)
                if random.random() < 0.3:  # broken off with the rest
                    continue
                hole = smooth(1.15 - np.abs(u - cx), 0, 0.4) * smooth(v, KERB_SPAN - 6.5, KERB_SPAN - 5.7)
                height -= 0.8 * hole
                c = c * (1 - 0.55 * hole[..., None])
        ragged = soft(shape, 34, 940 + row, 4) - 0.5
        chips = np.zeros(shape, np.float32)
        for _ in range((5, 8, 4, 9, 5, 6, 0, 9)[row]):
            cx, a, b = random.uniform(-2, 182), random.uniform(1.2, 7.5), random.uniform(0.9, 2.6)
            if random.random() < 0.3:
                cx = random.choice([0.0, 180.0])
            cv = KERB_TOP + KERB_ARC * random.uniform(0.2, 0.8)
            bite = np.clip(1 - ((u - cx) / a) ** 2 - ((v - cv) / b) ** 2 + ragged * 0.9, 0, 1) ** 0.6
            new = random.random() < 0.35
            deep = min(a, b * 1.6) * 0.42
            chips = np.maximum(chips, bite * deep)
            c = np.where((bite > 0.12)[..., None], c * (1.35 if new else 0.80), c)
        height -= chips
        metal = np.zeros(shape, np.float32)
        if row == 6:  # a steel angle holds the edge: rust, and bare where wheels and shoes rub
            wave = (soft((1, n), 700, 1100, 2)[0] - 0.5) * 0.3
            steel = smooth(v - 10.2 - wave[None], 0, 0.12)
            shine = np.exp(-((v - KERB_TOP - KERB_ARC * 0.55) / 2.6) ** 2) * (0.55 + 0.6 * soft(shape, 60, 1101, 4))
            scrape = ndimage.gaussian_filter(np.random.default_rng(1102).random(shape).astype(np.float32), (0.8, 70), mode="wrap")
            scrape = smooth((scrape - scrape.mean()) / scrape.std(), 0.9, 2.2) * smooth(v, KERB_TOP, KERB_TOP + 3) * smooth(soft(shape, 300, 1103, 2), 0.3, 0.8)
            bare = np.clip(np.maximum(shine, scrape * 0.9), 0, 1)
            rusty = np.roll(plate, shift, (0, 1))[:high, :n]
            white = smooth(rusty.min(-1), 0.10, 0.28)[..., None]  # paint left on the photographed plate: ours has none
            rusty = (rusty * (1 - white) + np.array([0.09, 0.045, 0.026]) * white) * (0.55 + 0.6 * soft(shape, 220, 1104, 4)[..., None])
            iron = rusty * (1 - bare[..., None]) + np.array([0.30, 0.285, 0.27]) * bare[..., None]
            c = c * (1 - steel[..., None]) + iron * steel[..., None]
            gn = gn * (1 - steel[..., None]) + np.roll(plate_n, shift, (0, 1))[:high, :n] * (steel * (1 - 0.7 * bare))[..., None]
            rough = rough * (1 - steel) + (0.86 - 0.42 * bare) * steel
            metal = steel * bare
            dents = sum(np.exp(-((u - cx) / a) ** 2 - ((v - KERB_TOP - KERB_ARC * 0.7) / 2.5) ** 2) * random.uniform(0.1, 0.45) for cx, a in zip(random.uniform(5, 175, 9), random.uniform(1.5, 6, 9)))
            height = height * (1 - steel) - dents * steel - 0.25 * np.exp(-((v - 10.1 - wave[None]) / 0.18) ** 2)
            c = c * (1 - 0.75 * np.exp(-((v - 10.1 - wave[None]) / 0.3) ** 2))[..., None]
        # Rubber at the height of the tyres, rust from chains and bolts, dirt where the gutter stands.
        face = v - KERB_TOP - KERB_ARC * 0.5
        lines = soft((high, n), 150, 960 + row, 3)
        rub = ndimage.gaussian_filter(np.random.default_rng(980 + row).random(shape).astype(np.float32), (1.3, 45), mode="wrap")
        rub = rub / rub.std() * 0.6 + ndimage.gaussian_filter(np.random.default_rng(985 + row).random(shape).astype(np.float32), (4.5, 90), mode="wrap") * 60
        bend = (soft((1, n), 500, 987 + row, 3)[0] * 26).astype(int)  # wheels do not run along a ruler
        rub = rub[(yy.astype(int) + bend[None]) % high, xx.astype(int)]
        rub = np.clip((rub - rub.mean()) / rub.std() * 0.42 + 0.30, 0, 1)
        rub = rub * np.exp(-((face - 3.6) / 3.2) ** 2) * smooth(lines, 0.35, 0.75) * 0.85
        c = c * (1 - rub[..., None]) + 0.022 * rub[..., None]
        rough = rough - 0.18 * rub
        for _ in range((2, 1, 3, 2, 2, 1, 0, 1)[row]):
            cx, a = random.uniform(8, 172), random.uniform(1.0, 5)
            run = np.exp(-np.abs(u - cx) / a) * smooth(face, -4, 1.5) * (0.35 + soft(shape, 46, 990 + row, 4)) * random.uniform(0.4, 0.9)
            c = c * (1 - np.clip(run, 0, 0.9)[..., None] * np.array([0.30, 0.62, 0.84]))
        foot = smooth(v, KERB_SPAN - 5.5, KERB_SPAN - 0.6) * (0.35 + 0.6 * soft(shape, 90, 1010 + row, 3))
        c = c * (1 - 0.8 * foot[..., None] * np.array([0.92, 0.95, 1.0]))
        back = np.exp(-v / 1.1) * 0.75
        c = c * (1 - back[..., None])
        walked = (1 - front) * smooth(soft(shape, 130, 1030 + row, 4), 0.35, 0.95) * 0.42
        c = c * (1 - walked[..., None] * np.array([0.86, 0.9, 1.0]))
        ends = np.exp(-np.minimum(u, KERB_LONG - u) / 0.7) * 0.7
        c = c * (1 - ends[..., None])
        if row == 5:  # yellow, for the hydrant and the bus: most of it is gone from the edge
            paint = smooth(soft(shape, 40, 1040, 5) + 0.35 * soft(shape, 200, 1041, 2) - 0.55 * np.exp(-((v - KERB_TOP - KERB_ARC * 0.5) / 2.4) ** 2) - (chips > 0.1) * 0.6, 0.38, 0.52)
            c = c * (1 - paint[..., None]) + np.array([0.52, 0.30, 0.018]) * (0.65 + 0.5 * soft(shape, 60, 1044, 4))[..., None] * paint[..., None] * (1 - 0.5 * foot[..., None])
            rough = rough - 0.15 * paint
            height += 0.03 * paint
        # The heights are for the chips and the hammer; what is finer comes with the photograph.
        at = slice(row * high, (row + 1) * high)
        colour[at], heights[at] = coded(c), height
        s = gn * 0.9
        slopes[at] = s + np.stack([-np.gradient(height, axis=1) * KPX, np.gradient(height, axis=0) * vpx], -1) * 0.7
        orm[at] = (np.stack([np.clip(1 - 0.35 * foot - 0.5 * back - np.clip(chips, 0, 0.4), 0.2, 1), np.clip(rough, 0.35, 1), metal], -1) * 255 + 0.5).astype(np.uint8)
    keep(FOLDER, "Kerbs", colour, packed(slopes), orm, n)
    np.savez_compressed(st.CACHE / "kerb_heights.npz", heights=heights.astype(np.float16))


def heights(which):
    path = st.CACHE / f"{which}_heights.npz"
    if not path.is_file():
        pavement() if which == "pavement" else kerbs()
    return np.load(path, allow_pickle=True)


if __name__ == "__main__":
    import sys
    if "pavement" in sys.argv or len(sys.argv) < 2:
        pavement()
    if "kerbs" in sys.argv or len(sys.argv) < 2:
        kerbs()
