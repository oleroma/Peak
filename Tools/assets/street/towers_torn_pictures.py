"""Draws the small pictures of the torn storeys that no photo set has: zinc-coated tin, a ceiling tile, printed office paper.

    python Tools/assets/street/towers_torn_pictures.py

They are made of noise and lines only (CC0) and go to Assets/Built/Street/TornPictures.
"""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import street_lib as s  # first: it brings Blender
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage
from scipy.spatial import cKDTree

OUT = s.BUILT / "Street" / "TornPictures"


def cloud(size, scale, seed, octaves=4):
    """Soft noise from 0 to 1 that repeats at the borders."""
    r, out, gain = np.random.default_rng(seed), np.zeros((size, size)), 1.0
    for _ in range(octaves):
        a = ndimage.gaussian_filter(r.normal(size=(size, size)), scale, mode="wrap")
        out, gain, scale = out + a / a.std() * gain, gain * .6, max(scale / 2, .6)
    return np.clip(.5 + out / out.std() * .21, 0, 1)


def save(name, a):
    Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).save(OUT / name, quality=90)


def normal(height, strength):
    dx, dy = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * strength, (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * strength
    n = np.stack([-dx, dy, np.ones_like(dx)], -1)
    return n / np.linalg.norm(n, axis=-1, keepdims=True) * .5 + .5


def tin(size=512):
    """60 cm of zinc-coated sheet: crystals like frost flowers, dust that ran down in streaks, scratches."""
    r = np.random.default_rng(3)
    p = r.random((1500, 2)) * size
    q = np.concatenate([p + [i, j] for i in (-size, 0, size) for j in (-size, 0, size)])
    y, x = np.mgrid[0:size, 0:size]
    near = cKDTree(q).query(np.stack([y, x], -1).reshape(-1, 2) + r.normal(0, .8, (size * size, 2)))[1].reshape(size, size) % len(p)
    grain = r.uniform(0, 1, len(p))[near]
    dust = np.clip(cloud(size, 40, 5) * 1.7 - .55 + .5 * ndimage.gaussian_filter1d(cloud(size, 5, 6), 40, axis=0, mode="wrap") - .1, 0, 1) * .85
    dents = cloud(size, 26, 8, 2)
    base = np.array([.49, .515, .535]) * (.82 + .32 * grain[..., None]) * (.9 + .2 * dents[..., None])
    ash = np.array([.47, .45, .42]) * (.8 + .4 * cloud(size, 4, 9)[..., None])
    save("tin_color.jpg", base * (1 - dust[..., None]) + ash * dust[..., None])
    save("tin_orm.jpg", np.stack([np.ones_like(dust), .46 + .12 * grain + .36 * dust, .95 * (1 - dust)], -1))
    save("tin_normal.jpg", normal(dents * 9 + dust * .6, .5))


def tile(size=512):
    """One mineral fibre tile of 60 cm: pin holes, small worm-shaped cracks, dust."""
    r = np.random.default_rng(4)
    holes = np.zeros((size, size))
    for _ in range(5200):
        y, x = r.random(2) * size
        long, way = r.gamma(1.1, 1.5), r.normal(0, .5)
        for t in np.linspace(0, 1, int(long) + 1):
            holes[int(y + t * long * np.sin(way)) % size, int(x + t * long * np.cos(way) + r.normal(0, .5)) % size] = 1
    holes = np.clip(ndimage.gaussian_filter(holes, .55) * 2.2, 0, 1)
    dirt = np.clip(cloud(size, 60, 7) - .35, 0, 1)
    c = np.array([.80, .79, .75]) * (.93 + .1 * cloud(size, 2, 8)[..., None])
    c = c * (1 - .42 * holes[..., None]) * (1 - dirt[..., None] * np.array([.30, .33, .38]))
    save("tile_color.jpg", c)
    save("tile_orm.jpg", np.stack([1 - .7 * holes, np.full_like(holes, .92), np.zeros_like(holes)], -1))
    save("tile_normal.jpg", normal(-holes + cloud(size, 1.5, 9) * .1, .45))


def paper():
    """Eight sheets side by side, 4 x 2: letters, a table, a chart, a plan, a form, an empty one. No word can be read."""
    r = np.random.default_rng(5)
    w, h = 384, 496
    sheet = Image.new("RGB", (w * 4, h * 2))
    for n in range(8):
        page = Image.new("RGB", (w, h), tuple(int(v) for v in np.array([232, 229, 219]) + r.integers(-9, 9)))
        d, ink = ImageDraw.Draw(page), (62, 62, 66)

        def line(x, y, long, high=3):
            while long > 6:
                word, pale = min(int(r.gamma(3, 6)) + 5, long), int(r.integers(0, 50))
                d.rectangle((x, y, x + word, y + high), fill=tuple(c + pale for c in ink))
                x, long = x + word + 6, long - word - 6

        if n != 5:
            d.rectangle((38, 34, 38 + int(r.integers(60, 130)), 44), fill=[(30, 58, 110), (120, 30, 28), (40, 40, 44)][n % 3])
        if n in (0, 1, 6):
            for y in range(76, 440 if n else 340, 11):
                if r.random() > .14:
                    line(38, y, int(w - 76 - (r.random() < .2) * r.integers(60, 220)))
        elif n in (2, 4):
            for y in range(70, 440, 17):
                d.line((38, y, w - 38, y), fill=(150, 150, 152))
                for x in range(44, w - 60, 62):
                    line(x, y + 6, int(r.integers(14, 46)))
            for x in range(38, w - 30, 62):
                d.line((x, 70, x, 440), fill=(150, 150, 152))
        elif n == 3:
            for i in range(9):
                high = int(r.integers(30, 210))
                d.rectangle((52 + i * 31, 300 - high, 72 + i * 31, 300), fill=(46, 88, 150) if i % 2 else (180, 92, 40))
            for y in range(330, 440, 11):
                line(38, y, w - 76)
        elif n == 7:
            for _ in range(26):
                x, y = r.integers(40, w - 120), r.integers(66, 400)
                d.rectangle((x, y, x + int(r.integers(20, 120)), y + int(r.integers(16, 90))), outline=(70, 82, 120), width=2)
        a = np.asarray(page, float) / 255
        a *= (.86 + .16 * cloud(512, 50, 20 + n)[:h, :w, None])
        sheet.paste(Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)), ((n % 4) * w, (n // 4) * h))
    sheet.save(OUT / "paper_color.jpg", quality=86)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    tin(), tile(), paper()
