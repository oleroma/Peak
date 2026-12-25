"""Makes the pictures of Cedar's skin: one precast window frame from 1974 with fifty years of rain on it, and its dark aluminium.

    python Tools/assets/street/towers_cedar_pictures.py        writes Assets/Built/Street/CedarPictures

Precast: one frame, 200 cm wide and 360 high (from 25 below the floor to 335 above), seen from the front. The slopes that lead in to
the glass are folded out into the opening, where the front has nothing to show, so rain runs down them as it does on a real one. What
is left in the middle of the opening is plain concrete for corners and closed panels. The grain is photographed (white_stucco_02 and
gravel_embedded_concrete from polyhaven.com, CC0), rain, soot and lime are painted.
Metal: 200 x 400 cm of anodised sheet that hung outdoors, almost white, so that a slot's tint gives its colour.
"""
import pathlib
import sys

import numpy as np
from PIL import Image
from scipy import ndimage

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE)]
import rubble_pictures as rp  # noqa: E402

OUT = HERE.parents[2] / "Assets" / "Built" / "Street" / "CedarPictures"
f32 = np.float32

# The frame, in cm. build_towers_cedar.py builds it from the same numbers.
RIM = (10.0, 62.0, 190.0, 322.0)     # the opening in the front plane: from, low, to, high
ROUND = 26.0                         # and the radius of its corners
FIELD = (12.0, -25.0, 188.0, 50.0)   # the field below the window
FRONT = 30.0                         # how far the front stands before the wall
FOLD = 0.7                           # a cm of depth is so many cm of the picture


def rim_distance(x, z):
    """Distance to the outline of the opening, negative inside."""
    a, b = (RIM[0] + RIM[2]) / 2, (RIM[1] + RIM[3]) / 2
    qx, qz = np.abs(x - a) - (RIM[2] - RIM[0]) / 2 + ROUND, np.abs(z - b) - (RIM[3] - RIM[1]) / 2 + ROUND
    return np.hypot(np.maximum(qx, 0), np.maximum(qz, 0)) + np.minimum(np.maximum(qx, qz), 0) - ROUND


def photo(name, role, tile, shape, size):
    """A picture of a Poly Haven surface laid out over `shape` pixels that cover `size` cm (down, across), colours linear."""
    import street_lib
    path = street_lib.on_disk(street_lib.surface(name)[role])
    a = np.asarray(Image.open(path).convert("RGB"), f32) / 255
    if role == "color":
        a = np.where(a <= .04045, a / 12.92, ((a + .055) / 1.055) ** 2.4)
    # A whole number of repeats, so that the result repeats too.
    v = (np.arange(shape[0]) + .5) / shape[0] * max(round(size[0] / tile), 1) * a.shape[0] % a.shape[0]
    u = (np.arange(shape[1]) + .5) / shape[1] * max(round(size[1] / tile), 1) * a.shape[1] % a.shape[1]
    return a[v.astype(int)[:, None], u.astype(int)[None, :]]


def runs(shape, wide, seed, sharp=1.6):
    """Upright streaks, 0 to 1: how much water comes down at each place across, `wide` pixels."""
    line = rp.clouds((16, shape[1]), (400, wide), seed, 3, .6)
    return np.clip(np.repeat(line[:1], shape[0], 0) * .5 + .5, 0, 1) ** sharp


def pits(shape, count, px, seed):
    """Small holes that air bubbles left at the mould, as depth in cm. `px`: pixels of a cm (down, across)."""
    r, out = np.random.default_rng(seed), np.zeros(shape, f32)
    for _ in range(count):
        size = .12 + .5 * r.random() ** 5
        i, j = r.integers(0, shape[0]), r.integers(0, shape[1])
        a, b = int(size * px[0] * 1.2) + 1, int(size * px[1] * 1.2) + 1
        v, u = np.mgrid[-a:a + 1, -b:b + 1]
        deep = np.clip(1 - np.hypot(v / (size * px[0]), u / (size * px[1])), 0, 1) ** .6 * size * .5
        rows, columns = (i + v) % shape[0], (j + u) % shape[1]
        out[rows, columns] = np.maximum(out[rows, columns], deep.astype(f32))
    return out


def precast():
    h = w = 2048
    px = (h / 360, w / 200)
    X, Z = np.meshgrid(((np.arange(w) + .5) / w * 200).astype(f32), (335 - (np.arange(h) + .5) / h * 360).astype(f32))
    inside = np.clip(-rim_distance(X, Z), 0, None)
    deep = np.clip(inside / (36.3 * FOLD), 0, 1)  # 0 at the front edge, 1 at the glass
    opening, slope = inside > 0, (inside > 0) & (deep < 1)
    a, b = np.minimum(X - RIM[0], RIM[2] - X), np.minimum(Z - RIM[1], RIM[3] - Z)
    sill, head, side = slope & (b < a) & (Z < 190), slope & (b < a) & (Z > 190), slope & (a <= b)
    plain = inside >= 36.3 * FOLD
    field = (X > FIELD[0]) & (X < FIELD[2]) & (Z < FIELD[3])

    grain = photo("white_stucco_02", "color", 100, (h, w), (360, 200)).mean(-1)
    grain = np.clip(grain / ndimage.gaussian_filter(grain, 60, mode="wrap"), .5, 1.35)
    tone = 1 + .05 * rp.clouds((h, w), (90 * px[0], 60 * px[1]), 1, 3) + .035 * rp.clouds((h, w), (9 * px[0], 7 * px[1]), 2, 3)
    colour = f32([.470, .428, .362]) * (grain ** .8 * tone)[..., None]
    # The field was washed out while it was fresh, its stones show.
    stones = photo("gravel_embedded_concrete", "color", 100, (h, w), (360, 200))
    stones = stones / stones.mean((0, 1)) * .55 + (stones.mean(-1) / stones.mean())[..., None] * .45
    washed = ndimage.gaussian_filter(field.astype(f32), 1.5)[..., None]
    colour = colour * (1 - washed) + f32([.375, .335, .275]) * np.clip(stones, .25, 2.1) ** .8 * tone[..., None] * washed

    thin, broad, soft = runs((h, w), 3.2 * px[1], 11, 2.4), runs((h, w), 20 * px[1], 12, 1.3), rp.clouds((h, w), (40 * px[0], 4 * px[1]), 13, 3)
    ends = lambda low, high, wide, seed: low + (high - low) * runs((h, w), wide * px[1], seed, 1.4)  # every streak ends somewhere else
    soot = np.zeros((h, w), f32)
    # The front: rain washes it, but it brings down what lies on the ledge at every storey.
    front, below = ~opening & ~field, np.clip(335 - Z, 0, 400)
    soot += front * (.05 + .30 * thin * np.exp(-below / ends(20, 150, 4, 21)) + .10 * broad + .10 * np.exp(-below / 14))
    # Below the window: from its sill, most at both ends, where the water of the whole pane runs off.
    under = np.clip(62 - Z, 0, 100)
    corner = np.exp(-((np.minimum(np.abs(X - 17), np.abs(X - 183))) / 6.5) ** 2)
    soot += (Z < 62) * (.60 * corner * np.exp(-under / ends(45, 120, 5, 22)) * (.55 + .6 * thin) + np.exp(-under / ends(12, 95, 3, 23)) * np.clip(under / 5, 0, 1) * (.07 + .55 * thin))
    soot += field * (.13 + .10 * broad + .22 * np.clip((-5 - Z) / 20, 0, 1))
    # Into the opening it gets darker; dirt lies on the sill, and under the head no rain ever comes.
    soot += side * (.05 + .34 * deep ** 1.6 + .20 * thin * (1 - deep))
    soot += sill * (.12 + .30 * deep + .24 * np.clip(rp.clouds((h, w), (12 * px[0], 9 * px[1]), 17, 3) + .1, 0, 1) + .22 * thin)
    soot += head * (.26 + .22 * deep)
    soot += plain * (.05 + .16 * broad + .24 * thin * np.clip((Z - 60) / 280, 0, 1))
    soot = np.clip(ndimage.gaussian_filter(soot * (1 + .45 * soft), (2.5, 1)), 0, .9)
    colour = colour * (1 - soot[..., None]) + f32([.058, .053, .046]) * soot[..., None]
    # Lime comes out of the joints and leaves pale runs, rust comes from a fixing here and there.
    lime = (runs((h, w), 2.4 * px[1], 31, 1) - .72).clip(0, 1) * 2.2 * np.exp(-below / 60) * front
    colour += lime[..., None] * f32([.16, .16, .155])
    rust = np.exp(-((X - 171.5 - .8 * np.sin(Z / 9)) / 1.3) ** 2) * np.exp(-np.clip(44 - Z, 0, 200) / 26) * (Z < 44)
    colour = colour * (1 - .5 * rust[..., None]) + f32([.17, .068, .022]) * .5 * rust[..., None]

    holes = pits((h, w), 2600, px, 5) * (1 - washed[..., 0])
    colour *= (1 - np.clip(holes * 3.0, 0, .75))[..., None]
    height = rp.clouds((h, w), (50 * px[0], 40 * px[1]), 41, 2) * .06 - holes  # moulds were never quite flat
    down, across = np.gradient(height, 1 / px[0], 1 / px[1])
    n = photo("white_stucco_02", "normal", 100, (h, w), (360, 200)) * 2 - 1
    m = photo("gravel_embedded_concrete", "normal", 100, (h, w), (360, 200)) * 2 - 1
    n = n * f32([.35, .35, 1]) * (1 - washed) + m * f32([.9, .9, 1]) * washed
    n[..., 0] -= across
    n[..., 1] += down
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    rough = np.clip(.74 + .10 * soot + .10 * washed[..., 0] + .04 * soft, 0, 1)
    rp.OUT = OUT
    rp.save("precast_color.jpg", rp.srgb(colour), 84)
    rp.save("precast_normal.jpg", n * .5 + .5, 80)
    rp.save("precast_orm.jpg", np.stack([1 - np.clip(holes, 0, .5), rough, np.zeros_like(rough)], -1), 72)


def metal():
    h, w, cm = 2048, 1024, 1024 / 200
    thin, wide = runs((h, w), 3 * cm, 31, 1.8), runs((h, w), 22 * cm, 32, 1.3)
    soft, fine, spots = rp.clouds((h, w), (60 * cm, 6 * cm), 33, 3), rp.clouds((h, w), 3, 34, 2), rp.clouds((h, w), 9 * cm, 35, 4, .62)
    dust = np.clip(.10 + .30 * wide + .22 * soft + .25 * thin, 0, 1)
    colour = f32([1, 1, 1]) * (.84 + .03 * fine)[..., None] * (1 - .20 * thin[..., None] * (wide[..., None] > .3))
    colour = colour * (1 - .30 * dust[..., None]) + f32([.62, .58, .52]) * (.30 * dust)[..., None]
    drops = np.clip((spots - .75) / .2, 0, 1)
    rough = np.clip(.40 + .32 * dust + .10 * drops + .03 * fine, 0, 1)
    height = rp.clouds((h, w), (55 * cm, 38 * cm), 36, 2) * .045 + rp.clouds((h, w), 1.0 * cm, 37, 2) * .0009  # hardly there, but reflections show it
    rp.OUT = OUT
    rp.save("metal_color.jpg", rp.srgb(colour * (1 - .12 * drops)[..., None]), 80)
    rp.save("metal_normal.jpg", rp.normal_of(height, cm) * .5 + .5, 88)
    rp.save("metal_orm.jpg", np.stack([np.ones((h, w)), rough, np.ones((h, w))], -1), 74)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    precast()
    metal()
