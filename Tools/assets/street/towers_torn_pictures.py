"""Draws the small pictures of the torn storeys that no photo set has: zinc-coated tin, a ceiling tile, printed office paper,
glass wool and the brown paper on its back.

    python Tools/assets/street/towers_torn_pictures.py [names]

They are made of noise and lines only and go to Assets/Built/Street/TornPictures.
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


def wool(size=1024):
    """36 cm of glass wool: threads that lie in all directions of the sheet, combed into swirls, with hollows between them, and ash."""
    r = np.random.default_rng(6)
    y, x = np.mgrid[0:size, 0:size].astype(np.float32)
    way = (cloud(size, 70, 21, 3) - .5) * 9 + (cloud(size, 17, 22, 2) - .5) * 5
    combed = np.zeros((size, size))
    for fine, reach, share in ((3.2, 34, .62), (1.1, 20, .38)):  # noise smeared along the threads
        grain = ndimage.gaussian_filter(r.normal(size=(size, size)), fine, mode="wrap").astype(np.float32)
        out, at_y, at_x = np.zeros_like(grain), [y.copy(), y.copy()], [x.copy(), x.copy()]
        for step in range(reach):
            for k, sign in enumerate((1, -1)):
                out += ndimage.map_coordinates(grain, [at_y[k], at_x[k]], order=1, mode="grid-wrap") * (1 - step / reach)
                here = ndimage.map_coordinates(way, [at_y[k], at_x[k]], order=0, mode="grid-wrap")
                at_y[k] += sign * np.sin(here) * fine * .8
                at_x[k] += sign * np.cos(here) * fine * .8
        combed += out / out.std() * share
    lumps, hollow = cloud(size, 30, 23, 3) - .5, np.clip(.42 - cloud(size, 11, 24, 3), 0, 1)
    height = combed * .30 + lumps * 1.6 - hollow * 1.1
    height = (height - height.mean()) / height.std()
    light = np.clip(.62 + .15 * height, 0, 1)[..., None]
    deep, pale = np.array([.60, .49, .28]), np.array([.88, .81, .59])
    c = deep + (pale - deep) * light
    ash = np.clip(cloud(size, 60, 25, 4) * .8 - .22, 0, .36)[..., None]
    c = c * (1 - ash) + np.array([.52, .48, .41]) * (.75 + .5 * light) * ash
    save("wool_color.jpg", c)
    save("wool_orm.jpg", np.stack([np.clip(.80 + .16 * height, .3, 1), np.full((size, size), .96), np.zeros((size, size))], -1))
    save("wool_normal.jpg", normal(ndimage.gaussian_filter(height, .7, mode="wrap"), 1.5))


def kraft(size=512):
    """60 cm of the brown paper that is glued to glass wool: creases between small flat places, long fibres, glue that came through."""
    r = np.random.default_rng(7)
    y, x = np.mgrid[0:size, 0:size].astype(float)
    p = np.stack([y, x], -1).reshape(-1, 2) + np.stack([(cloud(size, 22, 31 + n, 2) - .5).ravel() * 26 for n in range(2)], -1)
    height = np.zeros((size, size))
    for count, tilt in ((46, .115), (230, .075)):
        g = r.random((count, 2)) * size
        q = np.concatenate([g + [i, j] for i in (-size, 0, size) for j in (-size, 0, size)])
        slope = np.tile(r.normal(0, tilt, (count, 2)), (9, 1))
        far, near = cKDTree(q).query(p, k=4)
        share = 1 / (far + 1.5) ** 5
        height += ((np.einsum("ijk,ijk->ij", p[:, None] - q[near], slope[near]) * share).sum(1) / share.sum(1)).reshape(size, size)
    fibre = ndimage.gaussian_filter1d(r.normal(size=(size, size)), 9, axis=0, mode="wrap")
    fibre /= fibre.std()
    glue = np.clip(cloud(size, 46, 33, 4) * 2.2 - 1.35, 0, 1)[..., None]
    edges = np.clip(np.abs(ndimage.laplace(ndimage.gaussian_filter(height, 1.2, mode="wrap"))) * 7, 0, 1)[..., None]
    c = np.array([.63, .525, .385]) * (1 + .035 * fibre[..., None]) * (.86 + .28 * cloud(size, 60, 34)[..., None])
    c = c * (1 - glue * np.array([.24, .27, .30])) * (1 + .16 * edges)
    save("kraft_color.jpg", c)
    save("kraft_orm.jpg", np.stack([np.ones((size, size)), .82 - .30 * glue[..., 0], np.zeros((size, size))], -1))
    save("kraft_normal.jpg", normal(ndimage.gaussian_filter(height, .8, mode="wrap") + fibre * .02, 1.6))


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    for name in sys.argv[1:] or ("tin", "tile", "paper", "wool", "kraft"):
        globals()[name]()
