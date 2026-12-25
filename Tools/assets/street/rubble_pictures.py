"""Makes the repeating pictures of broken concrete that no free library has: a fresh break with its stones, and a ribbed bar.

    python Tools/assets/street/rubble_pictures.py        writes Assets/Built/Street/RubblePictures

Break: grey sand and cement with crushed stone in it, 0.5 to 3 cm. Some stones broke through and lie flat in the surface, some
stand out, and some stayed in the other half and left a smooth hollow. It covers 140 cm and repeats without a seam.
Bar: hot rolled reinforcing steel with ribs, dark with fresh rust, crusts of cement on it. Round the bar once, 20 cm along it.
"""
import pathlib
import sys

import numpy as np
from PIL import Image
from scipy import ndimage
from scipy.spatial import cKDTree

OUT = pathlib.Path(__file__).resolve().parents[3] / "Assets" / "Built" / "Street" / "RubblePictures"
f32 = np.float32


def clouds(shape, size, seed, octaves=1, gain=.5):
    """Soft noise that repeats, mean 0, about -1 to 1. `size`: pixels of the largest lumps (down, across)."""
    r, out, weight = np.random.default_rng(seed), 0, 1.0
    size = (size, size) if np.isscalar(size) else size
    fy, fx = np.meshgrid(np.fft.fftfreq(shape[0]), np.fft.rfftfreq(shape[1]), indexing="ij")
    for _ in range(octaves):
        k = np.exp(-((fy * size[0]) ** 2 + (fx * size[1]) ** 2) * 2.2)
        n = np.fft.irfft2(np.fft.rfft2(r.standard_normal(shape).astype(f32)) * k, s=shape).astype(f32)
        out, weight, size = out + n / n.std() * weight, weight * gain, (size[0] / 2, size[1] / 2)
    return out / np.abs(out).max() * 1.6


def srgb(x):
    x = np.clip(x, 0, 1)
    return np.where(x <= .0031308, x * 12.92, 1.055 * x ** (1 / 2.4) - .055)


def normal_of(height, per_cm):
    """OpenGL form: green points up the picture."""
    dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * .5 * per_cm
    dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * .5 * per_cm
    n = np.stack([-dx, dy, np.ones_like(dx)], -1)
    return n / np.linalg.norm(n, axis=-1, keepdims=True)


def save(name, picture, quality):
    OUT.mkdir(parents=True, exist_ok=True)
    data = (np.clip(picture, 0, 1) * 255 + .5).astype(np.uint8)
    Image.fromarray(data).save(OUT / name, quality=quality, subsampling=0 if "normal" in name else 2, optimize=True)
    print(name, data.shape, round((OUT / name).stat().st_size / 1e6, 2), "MB", flush=True)


def shade_of(height, per_cm):
    """Hollows are darker: how far a place lies below its neighbourhood."""
    out = 0
    for reach, k in ((.35, .9), (1.2, .55), (3.5, .25)):
        out = out + np.clip(ndimage.gaussian_filter(height, reach * per_cm, mode="wrap") - height, 0, None) / reach * k
    return np.clip(1 - out * 1.5, .25, 1)


def scatter(size, classes, seed):
    """Stones from large to small that do not touch, on a square that repeats: x, y, radius in cm."""
    r = np.random.default_rng(seed)
    points, radii = np.empty((0, 2)), np.empty(0)
    for radius, share in classes:
        tries = int(size * size * share * 3 / (np.pi * radius ** 2))
        new, rad = r.uniform(0, size, (tries, 2)), radius * r.uniform(.8, 1.25, tries)
        if len(points):
            near, k = cKDTree(points, boxsize=size).query(new, k=min(6, len(points)))
            free = (near > radii[k] * .92 + rad[:, None] * .92 + .06).all(1)
            new, rad = new[free], rad[free]
        order, taken = cKDTree(new, boxsize=size), np.zeros(len(new), bool)
        gone = np.zeros(len(new), bool)
        budget, used = size * size * share, 0.0
        for i in range(len(new)):
            if gone[i] or used > budget:
                continue
            taken[i], used = True, used + np.pi * rad[i] ** 2
            for j in order.query_ball_point(new[i], rad[i] * 2.1 + .1):
                gone[j] |= not taken[j]
        points, radii = np.concatenate([points, new[taken]]), np.concatenate([radii, rad[taken]])
    return points, radii


STONES = f32([[.080, .083, .088], [.14, .14, .142], [.20, .195, .187], [.29, .26, .215], [.18, .13, .10], [.40, .38, .345], [.11, .098, .085]])
SHARE = [.20, .24, .22, .14, .07, .06, .07]


def fresh_break(pixels=2048, size=140.0, seed=5):
    per = pixels / size
    r = np.random.default_rng(seed)
    shape = (pixels, pixels)
    lumps, sand, grain = clouds(shape, 6 * per, 1, 3), clouds(shape, 1.1 * per, 2, 3, .6), clouds(shape, 2.4, 3, 1)
    height = lumps * .46 + sand * .15 + grain * .020
    base = ndimage.gaussian_filter(lumps * .46, 1.0 * per, mode="wrap")
    # Cement and sand: light, a little warm, blotched, with dark pores.
    tone = 1 + .16 * clouds(shape, 22 * per, 4, 3) + .16 * sand + .17 * grain + .10 * clouds(shape, 5, 14, 1)
    colour = f32([.248, .233, .209]) * tone[..., None]
    speck = clouds(shape, 3.6, 8, 1)
    colour *= (1 - .45 * np.clip((speck - .78) / .2, 0, 1))[..., None]
    colour += (np.clip((clouds(shape, 3.2, 9, 1) - .8) / .2, 0, 1) * .12)[..., None]
    rough = np.full(shape, .93, f32)
    points, radii = scatter(size, ((1.35, .10), (.95, .11), (.62, .10), (.38, .06)), seed)
    crack = np.zeros(shape, f32)
    for (x, y), rad in zip(points, radii):
        cx, cy, reach = x * per, y * per, int(rad * per * 1.45) + 3
        ix, iy = np.arange(int(cx) - reach, int(cx) + reach + 1), np.arange(int(cy) - reach, int(cy) + reach + 1)
        u, v = np.meshgrid((ix - cx) / per, (iy - cy) / per)
        turn = r.uniform(0, np.pi)
        u, v = u * np.cos(turn) + v * np.sin(turn), (v * np.cos(turn) - u * np.sin(turn)) * r.uniform(1.0, 1.55)
        sides = r.integers(6, 10)
        ways = (np.arange(sides) + r.uniform(-.32, .32, sides)) * 2 * np.pi / sides
        far = rad * r.uniform(.72, 1.05, sides)
        at = np.ix_(iy % pixels, ix % pixels)
        inside = np.min([f - u * np.cos(w) - v * np.sin(w) for w, f in zip(ways, far)], 0) + .05 * sand[at] * rad
        cover = np.clip(inside * per * .8 + .5, 0, 1)
        kind, own = r.random(), STONES[r.choice(len(STONES), p=SHARE)] * r.uniform(.8, 1.25)
        level, here = base[int(cy) % pixels, int(cx) % pixels], height[at]
        slope = r.uniform(-.16, .16, 2)
        if kind < .50:  # broken through: flat, a little shiny, its own colour
            h = level + slope[0] * u + slope[1] * v + r.uniform(-.05, .12) + .012 * grain[at] + .02 * sand[at]
            dust = r.uniform(.08, .42)
            c = own * (1 + .10 * grain[at] + .10 * sand[at])[..., None] * (1 - dust) + colour[at] * dust
            rgh = r.uniform(.62, .82)
        elif kind < .76:  # stands out, with cement still sticking to it
            h = level + slope[0] * u + slope[1] * v + (.34 + .2 * r.random()) * rad * (1 - np.exp(-np.clip(inside, 0, None) / (.24 * rad)))
            dust = r.uniform(.35, .75)
            c = own * (1 + .08 * grain[at])[..., None] * (1 - dust) + colour[at] * dust * 1.04
            rgh = .88
        else:  # stayed in the other half: a smooth hollow
            h = level + slope[0] * u + slope[1] * v - (.30 + .2 * r.random()) * rad * (1 - np.exp(-np.clip(inside, 0, None) / (.26 * rad)))
            c = colour[at] * .86 * (1 - .03 * grain[at])[..., None]
            rgh = .86
        height[at] = here * (1 - cover) + h * cover
        colour[at] = colour[at] * (1 - cover[..., None]) + c * cover[..., None]
        rough[at] = rough[at] * (1 - cover) + rgh * cover
        crack[at] = np.maximum(crack[at], np.clip(1 - np.abs(inside) * per * .7, 0, 1) * r.uniform(.0, .7))
    height = height - crack * .035
    shade = shade_of(height, per)
    colour = colour * (1 - .30 * crack[..., None]) * (.62 + .38 * shade[..., None])
    save("break_color.jpg", srgb(colour), 84)
    save("break_normal.jpg", normal_of(height, per) * .5 + .5, 82)
    save("break_orm.jpg", np.stack([shade, rough + .03 * sand, np.zeros(shape)], -1), 76)


def bar(across=256, along=1024, round_cm=5.0, long_cm=20.0, seed=3):
    shape, px, py = (along, across), across / round_cm, along / long_cm
    v, u = np.meshgrid(np.arange(along) / py, np.arange(across) / px, indexing="ij")
    half = np.where(u < round_cm / 2, 1.0, -1.0)
    # Two rows of slanted ribs, each fading out towards the seam that runs along the bar on both sides.
    phase = ((v + half * (u % (round_cm / 2)) * .55) / 1.111) % 1
    seam = np.minimum(u % (round_cm / 2), round_cm / 2 - u % (round_cm / 2))
    ribs = np.exp(-((phase - .5) * 1.111 / .15) ** 2) * np.clip(seam / .32, 0, 1)
    ribs = np.maximum(ribs * .13, np.exp(-(seam / .09) ** 2) * .07)
    pits, wide = clouds(shape, 7, seed, 2), clouds(shape, (3.5 * py, 1.6 * px), seed + 1, 3)
    crust = np.clip((clouds(shape, (2.2 * py, 1.3 * px), seed + 2, 4, .65) - .52) / .16, 0, 1)
    height = ribs + pits * .008 + crust * (.05 + .03 * clouds(shape, 9, seed + 5, 2))
    rust = np.clip(.5 + .7 * wide + .25 * pits, 0, 1)[..., None]
    colour = f32([.040, .037, .036]) * (1 - rust) + f32([.098, .052, .030]) * rust
    colour = colour * (1 + .28 * pits[..., None]) * (1 + 1.1 * ribs[..., None])
    colour = colour * (1 - crust[..., None]) + f32([.33, .32, .30]) * (1 + .15 * pits[..., None]) * crust[..., None]
    shade = shade_of(height, px)
    save("bar_color.jpg", srgb(colour * (.7 + .3 * shade[..., None])), 84)
    save("bar_normal.jpg", normal_of(height, px) * .5 + .5, 84)
    save("bar_orm.jpg", np.stack([shade, .62 + .2 * rust[..., 0] + .15 * crust, .75 * (1 - crust) * (1 - .8 * rust[..., 0])], -1), 78)


if __name__ == "__main__":
    fresh_break()
    bar()
