"""Draws what is written, printed and painted on the shops of the street: signs, menus, posters, stickers, goods on the shelves,
labels, house numbers, shutters with graffiti, and the paint of old shop fronts. Many things share one large picture (a sheet),
so that they share one texture in the game.

    /opt/bl/bin/python -I fronts_signs.py a b shutter paint      # draws them into Assets/Built/Street/FrontSigns

The builder asks `sheet("a").uv("deli_sign")` for the place of a picture. The places follow from the sizes alone, so nothing has
to be drawn to know them. All names are invented. The letters come from free fonts (OFL), of which only drawn letters are kept.
"""
import functools
import json
import math
import os
import pathlib
import random
import sys
import urllib.request

import numpy
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
OUT = ROOT / "Assets" / "Built" / "Street" / "FrontSigns"
CACHE = pathlib.Path(os.environ.get("PEAK_CACHE", ROOT / "Saved" / "StreetCache"))
FONTS = pathlib.Path(os.environ.get("PEAK_FONTS", "/work/fonts"))
GAP = 8


# ---------------------------------------------------------------- fonts and pictures of others


@functools.lru_cache(None)
def font_file(name):
    """The .ttf of a font: 'anton', 'oswald-700', or a file of the machine."""
    if "/" in name:
        return name
    family, _, weight = name.rpartition("-")
    if not weight.isdigit():
        family, weight = name, "400"
    path = CACHE / "fonts" / f"{family}-{weight}.ttf"
    if not path.is_file():
        from fontTools.ttLib import TTFont
        path.parent.mkdir(parents=True, exist_ok=True)
        f = TTFont(FONTS / family / "files" / f"{family}-latin-{weight}-normal.woff")
        f.flavor = None
        part = path.with_suffix(f".{os.getpid()}")
        f.save(part)
        part.replace(path)
    return str(path)


SANS, SANS_BOLD, SANS_BLACK = (f"/usr/share/fonts/opentype/inter/Inter-{k}.otf" for k in ("Medium", "Bold", "Black"))
NARROW, SERIF, SERIF_BOLD = "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf", "/usr/share/fonts/truetype/liberation/LiberationSerif-Regular.ttf", "/usr/share/fonts/truetype/liberation/LiberationSerif-Bold.ttf"


@functools.lru_cache(None)
def font(name, size):
    return ImageFont.truetype(font_file(name), max(4, int(round(size))))


def _get(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "asset-fetch/1.0"}), timeout=180) as answer:
        return answer.read()


def model(name, size="1k"):
    """A model of Poly Haven (CC0) with its pictures, kept on disk. Returns the path of the .gltf."""
    root = CACHE / "models" / f"{name}_{size}"
    done = root / "done"
    if not done.is_file():
        entry = json.loads(_get(f"https://api.polyhaven.com/files/{name}"))["gltf"]
        entry = (entry.get(size) or entry[sorted(entry)[0]])["gltf"]
        for url, rel in [(entry["url"], entry["url"].rsplit("/", 1)[1])] + [(f["url"], p) for p, f in entry["include"].items()]:
            path = root / rel
            if ".." in rel or not path.resolve().is_relative_to(root.resolve()):
                raise ValueError(f"{name}: strange path {rel}")
            if not path.is_file():
                path.parent.mkdir(parents=True, exist_ok=True)
                part = path.with_name(f"{path.name}.{os.getpid()}")
                part.write_bytes(_get(url))
                part.replace(path)
        done.write_text("")
    return next(root.glob("*.gltf"))


def surface_picture(name, role="Diffuse", size="1k"):
    path = CACHE / "pictures" / f"{name}_{role}_{size}.jpg"
    if not path.is_file():
        path.parent.mkdir(parents=True, exist_ok=True)
        data = _get(json.loads(_get(f"https://api.polyhaven.com/files/{name}"))[role][size]["jpg"]["url"])
        part = path.with_name(f"{path.name}.{os.getpid()}")
        part.write_bytes(data)
        part.replace(path)
    return Image.open(path).convert("RGB")


# ---------------------------------------------------------------- noise, wear


def field(w, h, cell, seed, octaves=4, rough=0.55, stretch=(1, 1), wrap=False):
    """Smooth noise from 0 to 1, about 0.5 on average; `cell` in pixels. With `wrap` left and right edge fit together."""
    rng = numpy.random.default_rng(seed)
    out, power, total = numpy.zeros((h, w), numpy.float32), 1.0, 0.0
    for _ in range(octaves):
        cw, ch = max(1.5, cell * stretch[0]), max(1.5, cell * stretch[1])
        nx, ny = max(2, int(round(w / cw))), max(2, int(math.ceil(h / ch)) + 1)
        a = rng.random((ny + 3, nx + 6)).astype(numpy.float32)
        if wrap:
            a = numpy.concatenate([a[:, 3:-3]] * 3, 1)[:, nx - 3: 2 * nx + 3]
        im = Image.fromarray(a)
        im = im.resize((w, h), Image.BICUBIC, box=(3, 1, 3 + nx, 1 + min(h / ch, ny)))
        out += numpy.asarray(im) * power
        total += power
        power *= rough
        cell /= 2
        if cell < 1.2:
            break
    out /= total
    return numpy.clip((out - 0.5) * 1.6 + 0.5, 0, 1)


def smooth(x, lo, hi):
    t = numpy.clip((x - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


def runs(w, h, seed, cell=9, share=.35, reach=.55, wrap=False):
    """Lines that rain and rust draw downwards from the upper edge: few, of different width, length and strength."""
    line = lambda c, k, o=3: field(w, 4, c, seed + k, o, .6, wrap=wrap)[1]
    strength = smooth(line(cell, 0) * .7 + line(cell * 9, 1, 2) * .5, 1.08 - share, 1.42 - share * .6)
    length = (0.12 + 1.5 * smooth(line(cell * 1.5, 2, 2), .3, 1.0)) * reach
    y = numpy.linspace(0, 1, h, dtype=numpy.float32)[:, None]
    ragged = 0.75 + 0.5 * field(w, h, 14, seed + 3, 3, stretch=(1, 4), wrap=wrap)
    return strength[None, :] * numpy.exp(-(y / length[None, :]) ** 1.5) * ragged


def arr(image):
    return numpy.asarray(image.convert("RGB"), numpy.float32) / 255


def pic(a):
    return Image.fromarray((numpy.clip(a, 0, 1) * 255 + 0.5).astype(numpy.uint8))


def rgb(code):
    return tuple(int(code[i:i + 2], 16) for i in (1, 3, 5))


def mixed(a, b, t):
    t = t[..., None] if t.ndim == 2 else t
    return a * (1 - t) + numpy.asarray(b, numpy.float32) * t


def worn(image, seed, fade=0.12, dirt=0.25, streaks=0.3, chips=0.0, under="#8a8478", low=0.3, high=0.2, spots=0.15, screws=()):
    """Weather on something painted or printed: bleached parts, dirt from above and below, streaks, flaked paint, drips under screws."""
    a = arr(image)
    h, w = a.shape[:2]
    big = field(w, h, max(w, h) / 5, seed)
    a = a * (1 - fade * big[..., None]) + fade * big[..., None] * (0.35 * a.mean(2, keepdims=True) + 0.45)
    grain = field(w, h, 9, seed + 1, 3)
    y = numpy.linspace(0, 1, h, dtype=numpy.float32)[:, None]
    run = runs(w, h, seed + 20, max(5, h * .03)) * streaks * 1.5
    edge = high * numpy.exp(-y * h / (0.05 * h + 4)) + low * numpy.exp(-(1 - y) * h / (0.12 * h + 4))
    soil = numpy.clip(run + edge * (0.5 + grain) + dirt * smooth(field(w, h, 60, seed + 3), 0.45, 0.9) * 0.6, 0, 0.85)
    a = mixed(a, a * numpy.array([0.30, 0.26, 0.21], numpy.float32), soil)
    if spots:
        s = smooth(field(w, h, 5, seed + 5, 2), 0.86, 0.95) * spots
        a = mixed(a, numpy.array([0.12, 0.10, 0.08], numpy.float32), s)
    if chips:
        c = field(w, h, 26, seed + 4, 6, 0.72)
        t = smooth(c, 1 - chips * 0.55, 1 - chips * 0.55 + 0.02)
        a = mixed(a, numpy.array(rgb(under), numpy.float32) / 255 * (0.7 + 0.5 * grain[..., None]), t)
    im = pic(a)
    if screws:
        d = ImageDraw.Draw(im, "RGBA")
        rng = random.Random(seed)
        for sx, sy in screws:
            r = max(2, h * 0.012)
            for k in range(3):
                length, x = rng.uniform(0.1, 0.4) * h, sx + rng.uniform(-r, r)
                d.line([(x, sy), (x + rng.uniform(-1, 1), min(h, sy + length))], fill=(70, 42, 20, 60), width=max(1, int(r * rng.uniform(0.6, 1.4))))
            d.ellipse([sx - r, sy - r, sx + r, sy + r], fill=(120, 112, 100, 255), outline=(40, 34, 28, 255))
    return im


# ---------------------------------------------------------------- drawing helpers


def blank(w, h, colour="#ffffff"):
    return Image.new("RGB", (w, h), colour)


def gradient(w, h, top, bottom, turn=False):
    t = numpy.linspace(0, 1, w if turn else h, dtype=numpy.float32)
    t = t[None, :, None] if turn else t[:, None, None]
    a, b = numpy.array(rgb(top), numpy.float32) / 255, numpy.array(rgb(bottom), numpy.float32) / 255
    return pic(numpy.broadcast_to(a * (1 - t) + b * t, (h, w, 3)))


def width_of(s, f, gap=0):
    return sum(f.getlength(c) + gap for c in s) - gap if gap else f.getlength(s)


def write(d, at, s, f, fill, anchor="mm", gap=0, stroke=0, edge=None, shade=None, wobble=0, rng=None):
    """A line of text. `gap` spreads the letters, `shade` = (dx, dy, colour) sets a hard shadow, `wobble` moves letters a little."""
    x, y = at
    if gap or wobble:
        total = width_of(s, f, gap)
        x -= {"l": 0, "m": total / 2, "r": total}[anchor[0]]
        for c in s:
            up = (rng or random).uniform(-wobble, wobble) if wobble else 0
            if shade:
                d.text((x + shade[0], y + shade[1] + up), c, font=f, fill=shade[2], anchor="l" + anchor[1], stroke_width=stroke, stroke_fill=shade[2])
            d.text((x, y + up), c, font=f, fill=fill, anchor="l" + anchor[1], stroke_width=stroke, stroke_fill=edge)
            x += f.getlength(c) + gap
        return
    if shade:
        d.text((x + shade[0], y + shade[1]), s, font=f, fill=shade[2], anchor=anchor, stroke_width=stroke, stroke_fill=shade[2])
    d.text((x, y), s, font=f, fill=fill, anchor=anchor, stroke_width=stroke, stroke_fill=edge)


def fitted(name, s, w, h, gap=0.0):
    """The largest size of a font with which `s` fits into w x h."""
    size = h
    f = font(name, size)
    b = f.getbbox(s)
    k = min(w / max(1, b[2] - b[0] + gap * size * len(s)), h / max(1, b[3] - b[1]))
    return font(name, size * k)


def twice(w, h, paint):
    """Draws at double size, for smooth edges of shapes."""
    im = blank(w * 2, h * 2)
    im = paint(im, ImageDraw.Draw(im), w * 2, h * 2) or im
    return im.resize((w, h), Image.LANCZOS)


def light_box(image, tubes, seed, bright=1.0, dark=.52):
    """How a sign looks that is lit from inside by tubes: brighter before each tube, darker at the edges, one tube weaker."""
    a = arr(image)
    h, w = a.shape[:2]
    y, x = numpy.linspace(0, 1, h, dtype=numpy.float32)[:, None], numpy.linspace(0, 1, w, dtype=numpy.float32)[None, :]
    rows = max(0.0, 1.0) * numpy.exp(-((y - 0.5) / 0.42) ** 2)
    rng = random.Random(seed)
    along = numpy.zeros_like(x)
    for i in range(tubes):
        c, power = (i + 0.5) / tubes, rng.uniform(0.82, 1.0) * (0.55 if i == rng.randrange(tubes) else 1)
        along = numpy.maximum(along, power * (1 - smooth(numpy.abs(x - c) * tubes, 0.40, 0.56) * 0.35))
    light = dark + (bright - dark) * rows * along
    flies = smooth(field(w, h, 4, seed + 9, 2), 0.9, 0.97) * numpy.exp(-(1 - y) * 6)  # dead insects lie at the bottom
    return pic(a * light[..., None] * (1 - 0.6 * flies[..., None]))


# ---------------------------------------------------------------- sheets


class Sheet:
    """A large picture with many small ones. `add` names one with its size in pixels and how to paint it."""

    def __init__(self, name, width=4096, height=4096):
        self.name, self.width, self.height, self.items, self.places = name, width, height, {}, None

    def add(self, key, w, h, paint, rough=0.55, metal=0.0, glow=0.0):
        """`glow` is how much of its own colour it shines with, times GLOW in the game."""
        if key in self.items:
            raise ValueError(f"{key} is on the sheet already")
        self.items[key] = (int(w), int(h), paint, rough, metal, glow / GLOW)

    def layout(self):
        """Rows of things of about the same height, the tallest first."""
        if self.places is None:
            self.places, rows, y = {}, [], GAP  # a row is [next x, y]
            for key, (w, h, *_) in sorted(self.items.items(), key=lambda i: (-i[1][1], -i[1][0], i[0])):
                row = next((r for r in rows if r[0] + w + GAP <= self.width), None)
                if row is None:
                    row = [GAP, y]
                    rows.append(row)
                    y += h + GAP * 2
                self.places[key] = (row[0], row[1], w, h)
                row[0] += w + GAP * 2
            self.used = y
            if self.used > self.height:
                raise ValueError(f"sheet {self.name}: {self.used} rows are needed, there are {self.height}")
        return self.places

    def count(self, kind):
        """How many pictures of a kind there are: box0, box1 ..."""
        n = 0
        while f"{kind}{n}" in self.items:
            n += 1
        return n

    def uv(self, key, inset=0.75):
        """(u0, v0, u1, v1) with v upwards, a little inside the edges."""
        x, y, w, h = self.layout()[key]
        return (x + inset) / self.width, 1 - (y + h - inset) / self.height, (x + w - inset) / self.width, 1 - (y + inset) / self.height

    def files(self):
        return {"color": OUT / f"{self.name}_color.jpg", "orm": OUT / f"{self.name}_orm.jpg", "emissive": OUT / f"{self.name}_glow.jpg"}

    def draw(self, quality=80, limit=2.45e6):
        places = self.layout()
        sheet, orm = blank(self.width, self.height, "#777777"), Image.new("RGB", (self.width // 4, self.height // 4), (255, 140, 0))
        shine = blank(self.width, self.height, "#000000")
        for key, (x, y, w, h) in places.items():
            _, _, paint, rough, metal, glow = self.items[key]
            im = paint(w, h).convert("RGB")
            if im.size != (w, h):
                im = im.resize((w, h), Image.LANCZOS)
            sheet.paste(_edged(im), (x - GAP, y - GAP))
            if glow:
                shine.paste(_edged(pic(arr(im) * glow ** (1 / 2.2))), (x - GAP, y - GAP))
            box = [(x - GAP) // 4, (y - GAP) // 4, (x + w + GAP) // 4 + 1, (y + h + GAP) // 4 + 1]
            orm.paste((255, int(rough * 255), int(metal * 255)), box)
        OUT.mkdir(parents=True, exist_ok=True)
        path = self.files()["color"]
        while True:
            sheet.save(path, quality=quality, optimize=True, subsampling=2)
            if path.stat().st_size <= limit or quality < 40:
                break
            quality -= 3
        orm.save(self.files()["orm"], quality=88, optimize=True, subsampling=0)
        shine.save(self.files()["emissive"], quality=quality, optimize=True, subsampling=2)
        print(f"{path.name}: {self.width}x{self.height}, {self.used} rows used, quality {quality}, {path.stat().st_size / 1e6:.2f} MB; orm {self.files()['orm'].stat().st_size / 1e3:.0f} KB, glow {self.files()['emissive'].stat().st_size / 1e3:.0f} KB", flush=True)


def _edged(im):
    """The picture with its outermost pixels repeated around it, so that smaller mip levels don't mix with the neighbours."""
    a = numpy.pad(numpy.asarray(im), ((GAP, GAP), (GAP, GAP), (0, 0)), "edge")
    return Image.fromarray(a)


GLOW = 8.0  # brightness of the brightest things on a sheet; every shop's slot has this factor

SWATCHES = {  # name: colour, roughness, metal, own light
    "white": ("#ffffff", .4, 0, 7), "cold": ("#dcebff", .4, 0, 7), "warm": ("#ffd9a0", .4, 0, 7), "amber": ("#ff9a30", .4, 0, 5),
    "neon_red": ("#ff2a18", .3, 0, 7), "neon_pink": ("#ff3a80", .3, 0, 6), "neon_blue": ("#2a6cff", .3, 0, 8), "neon_green": ("#28f060", .3, 0, 5), "neon_yellow": ("#ffb820", .3, 0, 5),
    "fridge": ("#c4d2de", .5, 0, .9), "led_green": ("#40d060", .4, 0, 4), "led_red": ("#e02818", .4, 0, 5),
    "aluminium": ("#a9abab", .38, 1), "steel": ("#8f9293", .30, 1), "chrome": ("#c8cacc", .12, 1), "dark_steel": ("#4a4c4e", .45, 1), "brass": ("#b08a45", .28, 1),
    "bronze": ("#5a452e", .4, 1), "galvanised": ("#8d9294", .5, .8), "rust": ("#5e3a22", .85, 0), "black": ("#141414", .5, 0), "black_gloss": ("#0c0c0d", .12, 0), "rubber": ("#1c1b1a", .8, 0),
    "plastic_white": ("#d6d4cc", .45, 0), "plastic_grey": ("#7b7d7e", .5, 0), "plastic_red": ("#a82018", .4, 0), "plastic_blue": ("#1f4a8c", .4, 0), "plastic_green": ("#1e6038", .4, 0),
    "plastic_yellow": ("#c99a18", .4, 0), "cream": ("#cfc3a4", .55, 0), "wood": ("#6b4526", .5, 0), "wood_dark": ("#38220f", .45, 0), "wood_light": ("#a57d4e", .5, 0),
    "cardboard": ("#9a7850", .85, 0), "paper": ("#d9d5c8", .8, 0), "glass_green": ("#16301c", .08, 0), "glass_brown": ("#2e1708", .08, 0), "glass_clear": ("#8fa09a", .08, 0), "glass_amber": ("#7a4210", .08, 0),
    "leather_red": ("#5c1712", .4, 0), "leather_black": ("#1b1817", .4, 0), "wall_white": ("#c9c7bf", .7, 0), "wall_grey": ("#6e6d69", .7, 0), "wall_warm": ("#8a6a4a", .7, 0), "wall_green": ("#2f4a3a", .7, 0),
    "wall_red": ("#571d18", .7, 0), "wall_dark": ("#2a221c", .6, 0), "stain_amber": ("#c98228", .25, 0, .8), "stain_green": ("#2f7a44", .25, 0, .8), "stain_red": ("#a02418", .25, 0, .9), "stain_clear": ("#c9b48c", .25, 0, .45), "glow_warm": ("#e0a868", .5, 0, 1.1), "glow_soft": ("#d0a878", .5, 0, .5), "curtain": ("#4a1512", .9, 0), "ceiling": ("#b9b7af", .8, 0), "shadow": ("#0a0a0a", .9, 0), "leaf": ("#2f4d1c", .6, 0), "leaf_light": ("#5d7a2c", .6, 0), "orange": ("#d8741a", .55, 0), "ice": ("#b9d2dc", .2, 0)}


SWATCHES_B = {  # further ones, for the second sheet
    "violet": ("#8a5aff", .3, 0, 7), "lit_white": ("#e6ecee", .6, 0, .32), "lit_warm": ("#e8cfa4", .6, 0, .30), "lit_pink": ("#eec0c6", .6, 0, .30), "lit_aqua": ("#bfe0e2", .6, 0, .30), "lit_steel": ("#c6cccf", .35, .6, .12),
    "tooth": ("#e9e6dc", .35, 0), "pink": ("#e59fae", .5, 0), "rose": ("#c8506e", .6, 0), "plum": ("#4e1734", .5, 0), "teal": ("#0f6a64", .4, 0), "teal_glow": ("#28c8b4", .4, 0, 2.4), "ember": ("#ff7a20", .5, 0, 3.0),
    "cloth_blue": ("#5a7cb0", .9, 0), "cloth_white": ("#dedbd2", .9, 0), "cloth_red": ("#b04038", .9, 0), "cloth_sand": ("#c8ad84", .9, 0), "chair_orange": ("#e07a1c", .35, 0), "chair_teal": ("#1f8f96", .35, 0), "chair_yellow": ("#e6b422", .35, 0),
    "rope": ("#b89a62", .9, 0), "crust": ("#b06a2a", .75, 0), "lamp": ("#ffd9a0", .5, 0, 3.2), "panel": ("#f2f6ff", .5, 0, 4.0), "straw": ("#c9a24e", .9, 0), "hose": ("#2c7a3a", .45, 0), "red_enamel": ("#b3211a", .3, 0), "zinc": ("#a9b0b2", .42, .9), "steel_light": ("#c3c7c8", .34, .85), "concrete": ("#8c8a84", .9, 0),
    "nail0": ("#b8142e", .15, 0), "nail1": ("#e2446a", .15, 0), "nail2": ("#f29ab2", .15, 0), "nail3": ("#6e0f2c", .15, 0), "nail4": ("#e8683c", .15, 0), "nail5": ("#7c3f9a", .15, 0), "nail6": ("#2f55ac", .15, 0), "nail7": ("#2a9c98", .15, 0),
    "nail8": ("#e6bd44", .15, 0), "nail9": ("#221d28", .15, 0), "nail10": ("#d9a78f", .15, 0), "nail11": ("#f2dcd6", .15, 0)}


def add_swatches(sheet, size=40, more={}):
    for i, (key, (colour, rough, metal, *glow)) in enumerate([*SWATCHES.items(), *more.items()]):
        def paint(w, h, colour=colour, i=i, key=key):
            a = numpy.broadcast_to(numpy.array(rgb(colour), numpy.float32) / 255, (h, w, 3))
            shiny = key.startswith(("white", "cold", "warm", "amber", "neon", "led", "violet", "ember", "lamp", "panel"))
            return pic(a if shiny else a * (0.9 + 0.2 * field(w, h, 12, 100 + i, 3))[..., None])
        sheet.add("." + key, size, size, paint, rough, metal, glow[0] if glow else 0)


# ---------------------------------------------------------------- goods

WORDS = ("OATLINGS", "PUFFETS", "KORN KIDS", "MILLHAVEN", "SUNFIELD", "TIDEWELL", "BRISKO", "LEMONA", "HONEY RINGS", "COCO NUBS", "PRIMAFINA", "SALTINES", "ZIPPET", "FRESHLANE", "GLOW", "OLD GRIST",
         "RIVERBEND", "BLUE HERON", "GOLD ACRE", "DELLA RUE", "MOONPOP", "CRACKLETS", "TOASTLINGS", "NUTTERLY", "CARAMELLA", "PEPPERMILL", "SUDSY", "BRITE-O", "WHIRLEE", "HOMESPUN", "FARMGATE", "CRUNCHLE",
         "MORNING BAY", "MAPLE BITS", "WAFFLINOS", "RICE CLOUDS", "CHOCO MOONS", "GRANOLIA", "FIBRA", "KETTLE HOUSE")
KINDS = ("CEREAL", "CRACKERS", "COOKIES", "DETERGENT", "PASTA", "GREEN TEA", "PANCAKE MIX", "RICE", "SUGAR", "COFFEE", "CORN FLAKES", "BISCUITS", "BAKING MIX", "PAPER TOWELS", "NAPKINS", "CAT FOOD")
BRIGHT = ("#c8201c", "#e2461a", "#f0a010", "#f4cf1c", "#2f8f3a", "#146a5a", "#1b5fae", "#12357a", "#6a2a86", "#c42a72", "#e8e4d8", "#7a3a18", "#1a9ab4", "#94b81e", "#f07a9a", "#2a2a2e")
BOXES, BAGS, CANS, DRINKS, SPINES = 40, 14, 14, 18, 0


def _food(d, x, y, r, rng, kind=None):
    """Something round to eat: rings, balls, a bowl, seen from above."""
    kind = kind or rng.choice(("bowl", "pile", "rings", "leaf"))
    tone = rng.choice(((214, 150, 60), (180, 105, 40), (230, 190, 110), (120, 66, 28), (200, 60, 40), (240, 210, 90)))
    if kind == "bowl":
        d.ellipse([x - r * 1.25, y - r * 0.75, x + r * 1.25, y + r * 0.95], fill=(245, 244, 240), outline=(150, 150, 150))
        d.ellipse([x - r * 1.05, y - r * 0.62, x + r * 1.05, y + r * 0.45], fill=(250, 246, 232))
        r, n = r * 0.95, 34
    else:
        n = 46
    for _ in range(n):
        t, q = rng.uniform(0, 6.28), rng.random() ** 0.5 * r
        px, py, s = x + math.cos(t) * q, y + math.sin(t) * q * (0.42 if kind == "bowl" else 0.8), r * rng.uniform(0.13, 0.24)
        k = rng.uniform(0.75, 1.2)
        c = tuple(min(255, int(v * k)) for v in tone)
        d.ellipse([px - s, py - s * 0.8, px + s, py + s * 0.8], fill=c, outline=tuple(int(v * 0.6) for v in c))
        if kind == "rings":
            d.ellipse([px - s * .4, py - s * .3, px + s * .4, py + s * .3], fill=tuple(int(v * 0.5) for v in c))
        else:
            d.ellipse([px - s * .5, py - s * .55, px, py - s * .15], fill=tuple(min(255, int(v * 1.25)) for v in c))


def goods_box(seed):
    """The front of a cardboard box or a carton."""
    def paint(w, h):
        def draw(im, d, w, h):
            rng = random.Random(seed * 977 + 5)
            base, other = rng.sample(BRIGHT, 2)
            style = seed % 5
            word, kind = WORDS[seed % len(WORDS)], KINDS[(seed * 7) % len(KINDS)]
            light = sum(rgb(base)) > 480
            ink = "#1c1c20" if light else "#ffffff"
            d.rectangle([0, 0, w, h], fill=base)
            if style == 0:  # slanted band
                d.polygon([(0, h * .30), (w, h * .16), (w, h * .46), (0, h * .60)], fill=other)
                _food(d, w * .5, h * .74, w * .30, rng)
                write(d, (w * .5, h * .37), word, fitted("passion-one", word, w * .86, h * .15), "#ffffff" if sum(rgb(other)) < 480 else "#1c1c20", stroke=int(w * .008), edge="#00000000")
            elif style == 1:  # burst
                for i in range(18):
                    a, b = i / 18 * 6.283, (i + .5) / 18 * 6.283
                    d.polygon([(w / 2, h * .45), (w / 2 + math.cos(a) * h, h * .45 + math.sin(a) * h), (w / 2 + math.cos(b) * h, h * .45 + math.sin(b) * h)], fill=other)
                d.ellipse([w * .08, h * .22, w * .92, h * .62], fill="#fbf8ee")
                write(d, (w * .5, h * .42), word, fitted("bungee", word, w * .74, h * .13), base if not light else "#b01818")
            elif style == 2:  # quiet, with a frame
                d.rectangle([w * .06, h * .05, w * .94, h * .95], outline=ink, width=max(2, int(w * .012)))
                d.rectangle([w * .06, h * .60, w * .94, h * .95], fill=other)
                write(d, (w * .5, h * .24), word, fitted("abril-fatface", word, w * .78, h * .12), ink)
                _food(d, w * .5, h * .70, w * .24, rng, "pile")
            elif style == 3:  # picture above, name below
                d.rectangle([0, 0, w, h * .52], fill="#efe9da")
                _food(d, w * .5, h * .27, w * .34, rng, "bowl")
                d.rectangle([0, h * .50, w, h * .54], fill=other)
                write(d, (w * .5, h * .68), word, fitted("lobster", word.title(), w * .84, h * .17) and fitted("alfa-slab-one", word, w * .84, h * .13), ink)
            else:  # stripes
                for i in range(9):
                    d.rectangle([w * i / 9, 0, w * (i + .5) / 9, h], fill=other)
                d.rectangle([0, h * .26, w, h * .56], fill="#fffdf4")
                write(d, (w * .5, h * .40), word, fitted("righteous", word, w * .88, h * .15), base if not light else "#202020")
            f = fitted("oswald-600", kind, w * .6, h * .055)
            write(d, (w * .5, h * .55 if style != 3 else h * .80), kind, f, ink if style in (0, 2, 3) else "#202020")
            d.ellipse([w * .66, h * .04, w * .95, h * .04 + w * .29], fill="#f7d21a" if base != "#f4cf1c" else "#d02018")
            write(d, (w * .805, h * .04 + w * .145), rng.choice(("NEW", "+20%", "2 FOR 1", "BIG", "30 CT")), fitted("anton", "2 FOR 1", w * .24, h * .06), "#202020")
            f = font(SANS, h * .022)
            write(d, (w * .08, h * .965), f"NET WT {rng.randint(8, 32)} OZ ({rng.randint(200, 900)}g)", f, ink, "ls")
        im = twice(w, h, draw)
        a = arr(im)
        shine = 0.92 + 0.16 * field(w, h, 60, seed, 2)
        return pic(a * shine[..., None])
    return paint


def goods_bag(seed):
    def paint(w, h):
        def draw(im, d, w, h):
            rng = random.Random(seed * 31 + 11)
            base, other = rng.sample(BRIGHT[:10], 2)
            im.paste(gradient(w, h, base, other))
            d = ImageDraw.Draw(im)
            _food(d, w * .5, h * .72, w * .34, rng, "pile")
            word = ("Krisps", "Tater Os", "Firecorn", "Popcorn", "Corn Curls", "Pretzits", "Hot Rods", "Cheddies", "Sea Salt", "Onion Hoops", "Lime Chips", "Nacho Moons", "BBQ Twist", "Kettle Kut")[seed % 14]
            write(d, (w * .5, h * .34), word, fitted(("lobster", "bungee", "kaushan-script", "passion-one")[seed % 4], word, w * .84, h * .2), "#ffffff", stroke=int(w * .02), edge="#201010")
            write(d, (w * .5, h * .12), "FARM KETTLE", fitted("anton", "FARM KETTLE", w * .5, h * .05), "#ffffff")
        a = arr(twice(w, h, draw))
        y = numpy.linspace(0, 1, h, dtype=numpy.float32)[:, None]
        folds = field(w, h, 26, seed + 60, 3, stretch=(0.6, 2.2))
        a = a * (0.72 + 0.6 * folds[..., None]) + 0.10 * smooth(folds, 0.72, 0.95)[..., None]
        ends = numpy.maximum(smooth(y, 0.965, 0.97), 1 - smooth(y, 0.03, 0.035))
        return pic(mixed(a, a * (0.7 + 0.5 * (numpy.arange(w) % 5 > 2)[None, :, None]), ends * numpy.ones((1, w))))
    return paint


def goods_can(seed):
    def paint(w, h):
        def draw(im, d, w, h):
            rng = random.Random(seed * 53 + 7)
            base, other = rng.sample(BRIGHT, 2)
            d.rectangle([0, 0, w, h], fill=base)
            d.rectangle([0, h * .58, w, h], fill=other)
            word = ("TOMATO", "BEANS", "TUNA", "CORN", "SOUP", "PEAS", "CHILI", "OLIVES", "COCONUT", "PEACHES", "CHICKPEAS", "BROTH", "SARDINES", "SAUCE")[seed % 14]
            d.ellipse([w * .27, h * .16, w * .73, h * .60], fill="#f4eedd")
            write(d, (w * .5, h * .38), word, fitted("alfa-slab-one", word, w * .42, h * .15), "#8a1a14")
            _food(d, w * .5, h * .78, h * .16, rng, "pile")
        return twice(w, h, draw)
    return paint


def goods_drink(seed):
    """What stands in a fridge: a label over a coloured drink. The upper and lower rim are the drink itself."""
    def paint(w, h):
        def draw(im, d, w, h):
            rng = random.Random(seed * 71 + 3)
            juice = ("#7a1408", "#c85a08", "#e8b020", "#2a1408", "#3a7a20", "#c8d8dc", "#a01850", "#1a4a90", "#e07828", "#401018", "#d8e8ea", "#902010")[seed % 12]
            label, ink = rng.sample(("#d02018", "#ffffff", "#1848a0", "#f0c018", "#188048", "#101010", "#e86018", "#f4f0e0"), 2)
            d.rectangle([0, 0, w, h], fill=juice)
            d.rectangle([0, h * .28, w, h * .74], fill=label)
            word = ("Fizz", "Cola", "Limón", "AGUA", "Tea+", "Orange", "Root", "Cherry", "Volt", "Ginger", "Mango", "Cold Brew", "SELTZER", "Grape", "Guava", "Lemonade", "PINE", "Zero")[seed % 18]
            write(d, (w * .5, h * .5), word, fitted(("lobster", "anton", "righteous", "kaushan-script")[seed % 4], word, w * .52, h * .30), ink)
            d.line([(0, h * .31), (w, h * .31)], fill=ink, width=max(1, int(h * .02)))
        a = arr(twice(w, h, draw))
        x = numpy.linspace(0, 1, w, dtype=numpy.float32)[None, :]
        return pic(a * (0.75 + 0.35 * numpy.exp(-((x - 0.42) / 0.12) ** 2))[..., None])
    return paint


def liquor(seed):
    """A label of a bottle in a bar."""
    def paint(w, h):
        def draw(im, d, w, h):
            rng = random.Random(seed * 17 + 1)
            paper, ink = rng.choice((("#e8dcc0", "#2a1810"), ("#141414", "#d8b050"), ("#f0ece0", "#7a1414"), ("#1c3a28", "#e8d8a0"), ("#c8a048", "#201408"), ("#2a3a6a", "#f0ead8")))
            d.rectangle([0, 0, w, h], fill=paper)
            d.rectangle([w * .06, h * .05, w * .94, h * .95], outline=ink, width=max(2, int(w * .02)))
            word = ("Old Tern", "BRINDLE", "Glen Ardle", "Vesper", "Marisol", "Black Pike", "Corvane", "Tamsin", "Red Mill", "Aurelio", "No. 9", "Harrow", "Bellwether", "Zorya", "Ruskov", "Fernande")[seed % 16]
            write(d, (w * .5, h * .36), word, fitted(("playfair-display-900", "limelight", "abril-fatface", "rye", "kaushan-script")[seed % 5], word, w * .78, h * .26), ink)
            write(d, (w * .5, h * .66), rng.choice(("BOURBON", "GIN", "SCOTCH", "RYE", "VODKA", "RUM", "BITTER")), fitted("oswald-500", "BOURBON", w * .5, h * .12), ink, gap=2)
            for i in range(3):
                d.line([(w * .22, h * (.77 + i * .05)), (w * .78, h * (.77 + i * .05))], fill=ink, width=1)
        return twice(w, h, draw)
    return paint


def press(seed):
    """A front page: newspaper (even) or magazine (odd)."""
    def paint(w, h):
        def draw(im, d, w, h):
            rng = random.Random(seed * 13 + 9)
            if seed % 2 == 0:
                d.rectangle([0, 0, w, h], fill="#d8d3c4")
                name = ("The City Ledger", "DAILY COURANT", "Harbor Post", "THE EVENING MAIL-STAR")[seed // 2 % 4]
                write(d, (w * .5, h * .07), name, fitted(("playfair-display-900", "anton")[seed // 2 % 2], name, w * .9, h * .07), "#141414")
                d.line([(w * .04, h * .125), (w * .96, h * .125)], fill="#222222", width=2)
                head = ("CITY HALL TALKS STALL", "HEAT WAVE BREAKS", "TRANSIT DEAL NEAR", "RENTS CLIMB AGAIN")[seed // 2 % 4]
                write(d, (w * .5, h * .19), head, fitted("anton", head, w * .9, h * .1), "#101010")
                shade = field(w // 2, h // 3, 40, seed, 4)
                im.paste(pic(numpy.repeat((0.15 + 0.6 * shade)[..., None], 3, 2)), (int(w * .05), int(h * .27)))
                d = ImageDraw.Draw(im)
                for c in range(4):
                    x0 = w * (.05 + c * .23)
                    for i in range(40):
                        y = h * (.62 + i * .0095) if c < 2.2 else h * (.27 + i * .0175)
                        if y < h * .97:
                            d.line([(x0, y), (x0 + w * rng.uniform(.15, .20), y)], fill="#55524a", width=max(1, int(h * .003)))
            else:
                top, low = rng.sample(BRIGHT, 2)
                im.paste(gradient(w, h, top, low))
                d = ImageDraw.Draw(im)
                skin = rng.choice(((224, 178, 144), (150, 98, 66), (196, 144, 106), (100, 64, 44)))
                d.ellipse([w * .22, h * .62, w * .78, h * 1.5], fill=rng.choice(BRIGHT))
                d.ellipse([w * .33, h * .26, w * .67, h * .66], fill=skin)
                d.pieslice([w * .29, h * .20, w * .71, h * .62], 180, 360, fill=rng.choice(((40, 26, 18), (20, 18, 18), (120, 70, 30), (170, 130, 70))))
                name = ("VERA", "Loft", "GEAR UP", "Table", "Pulse", "MOTIF")[seed // 2 % 6]
                write(d, (w * .5, h * .12), name, fitted(("abril-fatface", "bebas-neue", "playfair-display-900")[seed // 2 % 3], name, w * .86, h * .16), "#ffffff")
                for i in range(5):
                    write(d, (w * .06 if i % 2 else w * .94, h * (.45 + i * .1)), rng.choice(("50 BEST", "HOW TO", "SPRING", "REAL TALK", "INSIDE", "TOP 10")), font("oswald-600", h * .045), "#ffffff", "lm" if i % 2 else "rm")
        return twice(w, h, draw)
    return paint


def add_goods(sheet, boxes=range(BOXES), bags=range(BAGS), cans=range(CANS), drinks=range(DRINKS), bottles=range(16), papers=range(12)):
    for i in boxes:
        w, h = ((150, 210), (170, 200), (130, 200), (210, 150), (120, 170))[i % 5]
        sheet.add(f"box{i}", w, h, goods_box(i), 0.45)
    for i in bags:
        sheet.add(f"bag{i}", 140, 190, goods_bag(i), 0.28)
    for i in cans:
        sheet.add(f"can{i}", 190, 110, goods_can(i), 0.35)
    for i in drinks:
        sheet.add(f"drink{i}", 90, 130, goods_drink(i), 0.12)
    for i in bottles:
        sheet.add(f"liquor{i}", 90, 110, liquor(i), 0.5)
    for i in papers:
        sheet.add(f"press{i}", 170, 220, press(i), 0.7)


def model_picture(name, role=0, size="1k", bright=1.0):
    """The colour picture of a free model, for pieces of it that are painted from the sheet."""
    def paint(w, h):
        path = model(name, size)
        g = json.loads(path.read_text(encoding="utf-8"))
        source = g["images"][g["textures"][g["materials"][role]["pbrMetallicRoughness"]["baseColorTexture"]["index"]]["source"]]["uri"]
        return pic(arr(Image.open(path.parent / source).convert("RGB").resize((w, h), Image.LANCZOS)) * bright)
    return paint


def tinted_picture(paint, tint, strength=1.0):
    """The same picture in another colour: a lemon becomes an orange."""
    def again(w, h):
        a = arr(paint(w, h))
        grey = a.mean(2, keepdims=True)
        grey = grey / max(1e-3, float(grey.mean()))
        return pic(a * (1 - strength) + strength * numpy.array(rgb(tint), numpy.float32) / 255 * (0.45 + 0.55 * grey))
    return again


# ---------------------------------------------------------------- notes, posters, stickers


def poster(lines, ground, ink="#ffffff", frame=None, faces=("anton", "oswald-600"), wear=0.06, picture=None, seed=0, tilt=0):
    """Printed paper. `lines` are (text, y from the top 0..1, height 0..1, colour or None)."""
    def paint(w, h):
        def draw(im, d, w, h):
            if isinstance(ground, tuple):
                im.paste(gradient(w, h, *ground))
                d = ImageDraw.Draw(im)
            else:
                d.rectangle([0, 0, w, h], fill=ground)
            if picture:
                picture(im, d, w, h, random.Random(seed))
                d = ImageDraw.Draw(im)
            if frame:
                k = int(min(w, h) * .035)
                d.rectangle([k, k, w - k, h - k], outline=frame, width=max(2, k // 3))
            for i, line in enumerate(lines):
                s, y, high = line[:3]
                colour, face = line[3] if len(line) > 3 and line[3] else ink, line[4] if len(line) > 4 else faces[min(i, len(faces) - 1)]
                write(d, (w / 2, h * y), s, fitted(face, s, w * .88, h * high), colour)
        im = twice(w, h, draw)
        return worn(im, seed + 700, fade=wear * 2, dirt=wear, streaks=wear, low=wear, high=wear, spots=0) if wear else im
    return paint


def handwritten(lines, ground="#f2efe4", ink="#18181c", face="permanent-marker", seed=0):
    """A note with a felt pen."""
    def paint(w, h):
        def draw(im, d, w, h):
            d.rectangle([0, 0, w, h], fill=ground)
            rng = random.Random(seed)
            for i, s in enumerate(lines):
                f = fitted(face, s, w * .84, h * .62 / len(lines))
                write(d, (w * (.5 + rng.uniform(-.03, .03)), h * (i + .5 + .15 * rng.uniform(-1, 1)) / len(lines)), s, f, ink if i % 2 == 0 else "#b01810", gap=.5, wobble=h * .008, rng=rng)
        return worn(twice(w, h, draw), seed, fade=.05, dirt=.08, streaks=0, low=.05, high=.05, spots=0)
    return paint


def hours(name, times, ground="#15181a", ink="#e8e6de", face="oswald-500"):
    def paint(w, h):
        def draw(im, d, w, h):
            d.rectangle([0, 0, w, h], fill=ground)
            d.rectangle([w * .04, h * .03, w * .96, h * .97], outline=ink, width=2)
            write(d, (w / 2, h * .13), name, fitted("anton", name, w * .8, h * .12), ink)
            for i, (day, time) in enumerate(times):
                y = h * (.28 + .66 * (i + .5) / len(times))
                write(d, (w * .1, y), day, font(face, h * .066), ink, "lm")
                write(d, (w * .9, y), time, font(face, h * .066), ink, "rm")
        return worn(twice(w, h, draw), 5, fade=.06, dirt=.1, streaks=0, spots=.1)
    return paint


def sticker(lines, ground, ink, shape="round", face="anton"):
    def paint(w, h):
        def draw(im, d, w, h):
            d.rectangle([0, 0, w, h], fill=ground)
            d.rectangle([w * .04, h * .04, w * .96, h * .96], outline=ink, width=max(2, int(h * .03)))
            for i, s in enumerate(lines):
                write(d, (w / 2, h * (i + .5 + .12) / (len(lines) + .24)), s, fitted(face, s, w * .78, h * .72 / len(lines)), ink)
        return worn(twice(w, h, draw), len(lines[0]) * 3, fade=.15, dirt=.1, streaks=0, chips=.12, under="#c8c4b8", spots=.1)
    return paint


# ---------------------------------------------------------------- sheet A: deli, bar, coffee, shutters, house doors


def deli_sign(w, h):
    im = blank(w, h, "#f2c21c")
    d = ImageDraw.Draw(im)
    d.rectangle([0, h * .80, w, h], fill="#a81a16")
    d.rectangle([0, h * .785, w, h * .80], fill="#ffffff")
    # A penny with a clover, then the name, then what they sell.
    r = h * .34
    for side in (0.055, 0.945):
        cx, cy = w * side, h * .40
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill="#a4501c", outline="#5c260a", width=int(h * .02))
        d.ellipse([cx - r * .82, cy - r * .82, cx + r * .82, cy + r * .82], outline="#f0b070", width=int(h * .012))
        for i in range(4):
            t = i * math.pi / 2 + .78
            x, y, q = cx + math.cos(t) * r * .30, cy + math.sin(t) * r * .30, r * .27
            d.ellipse([x - q, y - q, x + q, y + q], fill="#f0b070")
        d.line([(cx, cy), (cx + r * .2, cy + r * .66)], fill="#f0b070", width=int(h * .03))
    write(d, (w * .305, h * .41), "Lucky Penny", fitted("lobster", "Lucky Penny", w * .38, h * .66), "#a81a16", stroke=int(h * .012), edge="#ffffff", shade=(h * .02, h * .025, "#6a3a08"))
    write(d, (w * .665, h * .41), "DELI GROCERY", fitted("anton", "DELI GROCERY", w * .29, h * .50), "#14603a", stroke=int(h * .01), edge="#ffffff")
    write(d, (w * .858, h * .28), "OPEN 24 HOURS", fitted("oswald-700", "OPEN 24 HOURS", w * .10, h * .2), "#a81a16")
    write(d, (w * .858, h * .54), "555-0117", fitted("oswald-700", "555-0117", w * .10, h * .2), "#1a1a1a")
    f = fitted("oswald-600", "HOT & COLD SANDWICHES", w * .3, h * .115)
    # Each word stays on its own one of the four sheets of plastic, clear of the joints.
    for x, s in ((.125, "HOT & COLD SANDWICHES"), (.314, "FRESH FRUIT"), (.434, "SALAD BAR"), (.561, "FLOWERS"), (.684, "COLD BEER"), (.804, "ATM"), (.921, "COFFEE")):
        write(d, (w * x, h * .895), s, f, "#ffffff")
    im = worn(im, 11, fade=.05, dirt=.05, streaks=.12, low=.2, high=.12, spots=.05)
    # Joints between the sheets of plastic.
    d = ImageDraw.Draw(im, "RGBA")
    for x in (.25, .5, .75):
        d.line([(w * x, 0), (w * x, h)], fill=(90, 60, 20, 130), width=3)
    return light_box(im, 5, 4)


def awning(a, b, seed, step=0.0, words=None, face="oswald-700", ink="#f4f0e4", low=.35):
    """Cloth in stripes of colours `a` and `b`; the last fifth of the height is the valance, with `words` on it."""
    def paint(w, h):
        im = blank(w, h, a)
        d = ImageDraw.Draw(im)
        if step:
            n = int(round(w / (step * h)))
            for i in range(0, n, 2):
                d.rectangle([w * i / n, 0, w * (i + 1) / n - 1, h], fill=b)
        cloth = 0.90 + 0.16 * field(w, h, 5, seed + 1, 2)
        im = pic(arr(im) * cloth[..., None])
        d = ImageDraw.Draw(im)
        if words:
            d.rectangle([0, h * .82, w, h], fill=a)
            write(d, (w / 2, h * .905), words, fitted(face, words, w * .92, h * .105, .1), ink, gap=2)
        im = worn(im, seed, fade=.2, dirt=.3, streaks=.4, low=low, high=.25, spots=.1)
        # Bird dirt and seams.
        d = ImageDraw.Draw(im, "RGBA")
        rng = random.Random(seed)
        for _ in range(int(w / 260)):
            x, y, r = rng.uniform(0, w), rng.uniform(h * .1, h * .7), rng.uniform(2, 5)
            d.ellipse([x - r, y - r, x + r, y + r * 1.6], fill=(225, 222, 210, 200))
            d.line([(x, y), (x, y + rng.uniform(5, 40))], fill=(225, 222, 210, 120), width=2)
        for i in range(1, 6):
            d.line([(w * i / 6, 0), (w * i / 6, h)], fill=(20, 16, 12, 90), width=2)
        return im
    return paint


def bar_sign(w, h):
    base = gradient(w, h, "#16261d", "#101c15")
    d = ImageDraw.Draw(base)
    gold, dark = "#d9ab4e", "#050806"
    k = int(h * .06)
    d.rectangle([k, k, w - k, h - k], outline=gold, width=max(2, int(h * .012)))
    d.rectangle([k * 1.5, k * 1.5, w - k * 1.5, h - k * 1.5], outline=gold, width=1)
    f = fitted("playfair-display-900", "DUNMORE’S", w * .50, h * .52)
    write(d, (w * .5, h * .50), "DUNMORE’S", f, gold, stroke=0, shade=(h * .022, h * .028, dark), gap=h * .03)
    for side, s in ((.135, "TAVERN"), (.865, "EST. 1911")):
        write(d, (w * side, h * .5), s, fitted("limelight", "TAVERN", w * .13, h * .24), gold, shade=(2, 2, dark), gap=h * .015)
        for dy in (-.24, .24):
            d.line([(w * (side - .065), h * (.5 + dy)), (w * (side + .065), h * (.5 + dy))], fill=gold, width=max(2, int(h * .012)))
            d.ellipse([w * side - h * .02, h * (.5 + dy) - h * .02, w * side + h * .02, h * (.5 + dy) + h * .02], fill=gold)
    a = arr(base)
    leaf = field(w, h, 14, 8, 5, .7)  # gold leaf is patchy
    is_gold = smooth(a[..., 0] - a[..., 2], .25, .45)
    a = mixed(a, a * (0.55 + 0.75 * leaf[..., None]), is_gold)
    a = mixed(a, numpy.array([.09, .11, .085], numpy.float32), is_gold * smooth(field(w, h, 30, 77, 6, .72), .70, .74))
    return worn(pic(a), 21, fade=.06, dirt=.2, streaks=.25, low=.3, high=.35, spots=.15, chips=.05, under="#3a4a3e")


def pigeon(d, x, y, s, fill, eye):
    """A plump bird from the side, `s` high."""
    p = lambda a, b: (x + a * s, y + b * s)
    d.ellipse([*p(-.42, -.12), *p(.30, .36)], fill=fill)
    d.polygon([p(-.36, .08), p(-.86, .34), p(-.78, .44), p(-.18, .30)], fill=fill)
    d.polygon([p(.02, .02), p(.10, -.36), p(.36, -.36), p(.31, .16)], fill=fill)
    d.ellipse([*p(.06, -.50), *p(.36, -.20)], fill=fill)
    d.polygon([p(.34, -.38), p(.50, -.31), p(.34, -.27)], fill=fill)
    d.ellipse([*p(.20, -.40), *p(.25, -.35)], fill=eye)
    for a in (-.10, .06):
        d.line([p(a, .34), p(a + .02, .54)], fill=fill, width=max(2, int(s * .035)))
        d.line([p(a - .05, .54), p(a + .12, .54)], fill=fill, width=max(2, int(s * .035)))


def coffee_sign(w, h):
    def draw(im, d, w, h):
        d.rectangle([0, 0, w, h], fill="#191a1b")
        f = fitted("/usr/share/fonts/opentype/inter/InterDisplay-Bold.otf", "slow pigeon", w * .50, h * .62)
        write(d, (w * .56, h * .47), "slow pigeon", f, "#e9e4d8", gap=h * .012)
        pigeon(d, w * .20, h * .47, h * .74, "#e9e4d8", "#191a1b")
        write(d, (w * .905, h * .50), "coffee", fitted("caveat-brush", "coffee", w * .10, h * .30), "#c9683a")
    return worn(twice(w, h, draw), 31, fade=.05, dirt=.12, streaks=.15, low=.15, high=.15, spots=.08, chips=.02)


def wexler_sign(w, h):
    im = blank(w, h, "#c9b98e")
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, w, h * .09], fill="#5c1a14")
    d.rectangle([0, h * .91, w, h], fill="#5c1a14")
    write(d, (w * .46, h * .44), "WEXLER BROS.", fitted("alfa-slab-one", "WEXLER BROS.", w * .62, h * .46), "#5c1a14", shade=(h * .016, h * .02, "#8a7a54"))
    write(d, (w * .46, h * .79), "ELECTRICAL SUPPLY  •  LAMPS  •  REPAIRS", fitted("oswald-600", "ELECTRICAL SUPPLY  •  LAMPS  •  REPAIRS", w * .56, h * .12), "#23301f")
    d.ellipse([w * .875, h * .18, w * .875 + h * .58, h * .76], fill="#23301f")
    write(d, (w * .875 + h * .29, h * .36), "SINCE", font("oswald-600", h * .10), "#c9b98e")
    write(d, (w * .875 + h * .29, h * .54), "1948", font("alfa-slab-one", h * .19), "#c9b98e")
    write(d, (w * .065, h * .36), "TEL.", font("oswald-600", h * .12), "#23301f")
    write(d, (w * .065, h * .55), "555-0163", fitted("oswald-700", "555-0163", w * .09, h * .2), "#23301f")
    k = h * .14
    return worn(im, 41, fade=.30, dirt=.3, streaks=.5, chips=.12, under="#7b6f58", low=.3, high=.4, spots=.15, screws=[(w * x, y) for x in (.012, .25, .5, .75, .988) for y in (k, h - k)])


def travel_sign(w, h):
    im = blank(w, h, "#e6e4da")
    d = ImageDraw.Draw(im)
    d.polygon([(0, 0), (w * .30, 0), (w * .22, h), (0, h)], fill="#17407e")
    d.polygon([(w * .315, 0), (w * .335, 0), (w * .255, h), (w * .235, h)], fill="#d8421c")
    write(d, (w * .125, h * .38), "LUZ", fitted("passion-one-900", "LUZ", w * .17, h * .48), "#f6c51c")
    write(d, (w * .118, h * .76), "555-0189", fitted("oswald-600", "555-0189", w * .15, h * .16), "#ffffff")
    write(d, (w * .63, h * .33), "TRAVEL & INCOME TAX", fitted("passion-one-700", "TRAVEL & INCOME TAX", w * .62, h * .36), "#17407e")
    write(d, (w * .63, h * .72), "ENVIOS  •  NOTARY  •  PASSPORT PHOTOS  •  FAX", fitted("oswald-600", "ENVIOS  •  NOTARY  •  PASSPORT PHOTOS  •  FAX", w * .62, h * .16), "#c23a16")
    return worn(im, 47, fade=.18, dirt=.22, streaks=.45, low=.3, high=.3, spots=.12, chips=.02, screws=[(w * x, y) for x in (.012, .33, .66, .988) for y in (h * .1, h * .9)])


def menu_board(title, rows, seed, chalk=False):
    def paint(w, h):
        def draw(im, d, w, h):
            d.rectangle([0, 0, w, h], fill="#17191a")
            face, head = ("caveat-brush", "caveat-brush") if chalk else ("oswald-400", "oswald-700")
            write(d, (w * .07, h * .11), title, fitted(head, title, w * .5, h * .12), "#e8c890", "lm")
            d.line([(w * .07, h * .20), (w * .93, h * .20)], fill="#77736a", width=2)
            for i, (what, price) in enumerate(rows):
                y = h * (.23 + .74 * (i + .5) / len(rows))
                f = font(face, h * .5 / len(rows) * (1.3 if chalk else 1.05))
                write(d, (w * .07, y), what, f, "#ece8dd", "lm")
                write(d, (w * .93, y), price, f, "#ece8dd", "rm")
        im = twice(w, h, draw)
        if chalk:
            a = arr(im)
            dust = field(w, h, 40, seed, 5, .6)
            im = pic(a + 0.06 * dust[..., None])
        return im
    return paint


COFFEE = (("espresso", "3.25"), ("macchiato", "3.75"), ("cortado", "4.25"), ("cappuccino", "4.50"), ("latte", "5.00"), ("drip coffee", "2.75"), ("cold brew", "4.75"), ("hot chocolate", "4.50"))
FOOD = (("croissant", "3.75"), ("almond croissant", "4.50"), ("banana bread", "4.00"), ("egg & cheese roll", "6.50"), ("avocado toast", "9.00"), ("carrot cake", "5.50"))


def number(s, face, ink="#d8b050", ground="#16181a"):
    """House numbers in gold leaf on glass."""
    def paint(w, h):
        def draw(im, d, w, h):
            d.rectangle([0, 0, w, h], fill=ground)
            write(d, (w / 2, h / 2), s, fitted(face, s, w * .82, h * .74), ink, stroke=int(h * .02), edge="#050505")
        return twice(w, h, draw)
    return paint


def name_strip(names, seed):
    def paint(w, h):
        def draw(im, d, w, h):
            d.rectangle([0, 0, w, h], fill="#8f8f8b")
            rng = random.Random(seed)
            n = len(names)
            for i, s in enumerate(names):
                y0, y1 = h * i / n + 3, h * (i + 1) / n - 3
                paper = rng.choice(("#f0ecdc", "#e8e0c4", "#ffffff", "#e2e6e4", "#f4e27a"))
                d.rectangle([w * .30, y0, w * .97, y1], fill=paper)
                if s:
                    f = rng.choice(("permanent-marker", "special-elite", SANS, "rock-salt", SANS_BOLD))
                    write(d, (w * .635, (y0 + y1) / 2), s, fitted(f, s, w * .58, (y1 - y0) * .55), rng.choice(("#1a1a1a", "#1a2a60", "#333333")))
                write(d, (w * .15, (y0 + y1) / 2), f"{n // 2 - i // 2}{'LR'[i % 2]}", font(SANS_BOLD, (y1 - y0) * .5), "#222222")
        return worn(twice(w, h, draw), seed, fade=.05, dirt=.25, streaks=0, spots=.2)
    return paint


def cooler_poster(im, d, w, h, rng):
    """Bottles in ice."""
    for i in range(140):
        x, y, s = rng.uniform(0, w), rng.uniform(h * .55, h), rng.uniform(.03, .07) * w
        k = rng.randint(150, 240)
        d.polygon([(x - s, y), (x, y - s * .8), (x + s, y - s * .1), (x + s * .3, y + s * .8)], fill=(k - 40, k - 8, k))
    for x, c in ((.24, "#5a2c0c"), (.5, "#1c5a30"), (.76, "#5a2c0c")):
        x, r = w * x, w * .085
        d.rounded_rectangle([x - r, h * .42, x + r, h * .86], r * .5, fill=c)
        d.polygon([(x - r, h * .46), (x - r * .36, h * .33), (x + r * .36, h * .33), (x + r, h * .46)], fill=c)
        d.rectangle([x - r * .36, h * .26, x + r * .36, h * .35], fill=c)
        d.rectangle([x - r * .42, h * .245, x + r * .42, h * .275], fill="#d8b050")
        d.rectangle([x - r, h * .52, x + r, h * .70], fill="#f2e6c4")
        write(d, (x, h * .61), "BRINDLE", fitted("anton", "BRINDLE", r * 1.7, h * .06), "#a01c14")
        d.line([(x - r * .6, h * .47), (x - r * .6, h * .83)], fill="#ffffff", width=max(2, int(r * .1)))


def cup_poster(im, d, w, h, rng):
    cx, top, low, r = w * .5, h * .46, h * .84, w * .19
    d.polygon([(cx - r, top), (cx + r, top), (cx + r * .74, low), (cx - r * .74, low)], fill="#f4f0e4")
    d.polygon([(cx - r * .93, h * .55), (cx + r * .93, h * .55), (cx + r * .8, h * .74), (cx - r * .8, h * .74)], fill="#8a5a30")
    d.rounded_rectangle([cx - r * 1.1, top - h * .045, cx + r * 1.1, top + h * .015], h * .015, fill="#2a2422")
    for i in range(3):
        x = cx + (i - 1) * r * .6
        d.line([(x + math.sin(k * .5 + i) * w * .02, h * (.38 - k * .012)) for k in range(12)], fill="#c8b8a8", width=max(2, int(w * .01)))


def sandwich_poster(im, d, w, h, rng):
    x0, x1, y = w * .12, w * .88, h * .60
    d.rounded_rectangle([x0, y - h * .13, x1, y], h * .08, fill="#c98a3c")
    for i in range(50):
        x, yy = rng.uniform(x0 + 20, x1 - 20), rng.uniform(y - h * .12, y - h * .05)
        d.ellipse([x - 3, yy - 2, x + 3, yy + 2], fill="#f0d8a0")
    for k, c in enumerate(("#5a9a30", "#d8402c", "#e8c040", "#d88878", "#5a9a30")):
        pts = [(x0 + (x1 - x0) * i / 30, y + h * (.004 + k * .017) + math.sin(i * 1.7 + k) * h * .006) for i in range(31)]
        d.polygon(pts + [(x, yy + h * .022) for x, yy in reversed(pts)], fill=c)
    d.rounded_rectangle([x0, y + h * .085, x1, y + h * .16], h * .03, fill="#b87830")


def pigeon_round(w, h):
    """The round sign that hangs over the coffee shop's door."""
    def draw(im, d, w, h):
        d.rectangle([0, 0, w, h], fill="#191a1b")
        d.ellipse([w * .03, h * .03, w * .97, h * .97], outline="#e9e4d8", width=int(w * .015))
        pigeon(d, w * .52, h * .43, h * .52, "#e9e4d8", "#191a1b")
        write(d, (w / 2, h * .82), "coffee", fitted("caveat-brush", "coffee", w * .4, h * .13), "#c9683a")
    return worn(twice(w, h, draw), 33, fade=.04, dirt=.08, streaks=.1, low=.1, high=.1, spots=.05)


def match_on_tv(w, h):
    """A game on the television over a bar."""
    im = gradient(w, h, "#2f7a34", "#1f5a26")
    d = ImageDraw.Draw(im)
    for i in range(0, 8, 2):
        d.rectangle([w * i / 8, h * .2, w * (i + 1) / 8, h], fill="#37883c")
    d.rectangle([0, 0, w, h * .22], fill="#3a4654")
    rng = random.Random(4)
    for _ in range(300):
        x, y = rng.uniform(0, w), rng.uniform(0, h * .2)
        d.point((x, y), fill=rng.choice(("#c8a088", "#8a5040", "#d0d0d8", "#a02020")))
    for i in range(14):
        x, y, c = rng.uniform(.08, .92) * w, rng.uniform(.35, .9) * h, "#f0f0f0" if i % 2 else "#a01c1c"
        d.rectangle([x - 2, y - 6, x + 2, y], fill=c)
        d.ellipse([x - 2, y - 9, x + 2, y - 5], fill="#c08060")
    d.line([(w * .5, h * .22), (w * .42, h)], fill="#e8f0e8", width=2)
    d.rectangle([w * .05, h * .04, w * .42, h * .15], fill="#14181c")
    write(d, (w * .235, h * .095), "NYC 21  BOS 17", fitted("oswald-600", "NYC 21  BOS 17", w * .34, h * .08), "#f4f4f4")
    return pic(arr(im) * .8)


def wired_glass(w, h):
    """Glass with wire in it, lit a little from the hallway behind."""
    a = arr(gradient(w, h, "#6d6a50", "#3c3a2c")) * (.75 + .5 * field(w, h, 40, 5))[..., None]
    im = pic(a)
    d = ImageDraw.Draw(im, "RGBA")
    for i in range(-h, w + h, 13):
        d.line([(i, 0), (i + h, h)], fill=(20, 20, 16, 190), width=1)
        d.line([(i, h), (i + h, 0)], fill=(20, 20, 16, 190), width=1)
    return im


def chalk_sandwich_board(w, h):
    def draw(im, d, w, h):
        d.rectangle([0, 0, w, h], fill="#1b1d1e")
        write(d, (w / 2, h * .13), "good morning,", fitted("caveat-brush", "good morning,", w * .7, h * .12), "#f0eee4")
        write(d, (w / 2, h * .27), "New York", fitted("pacifico", "New York", w * .74, h * .16), "#f2c860")
        d.line([(w * .15, h * .37), (w * .85, h * .37)], fill="#f0eee4", width=3)
        pigeon(d, w * .5, h * .54, h * .24, "#f0eee4", "#1b1d1e")
        for i, s in enumerate(("coffee so good", "even he stays", "drip + croissant 6.00")):
            write(d, (w / 2, h * (.74 + i * .085)), s, fitted("caveat-brush", s, w * .8, h * .07), "#f0eee4" if i < 2 else "#f09060")
    a = arr(twice(w, h, draw))
    return pic(a * (0.85 + 0.3 * field(w, h, 5, 3, 2))[..., None] + 0.05 * field(w, h, 60, 9)[..., None])


def ice_box(w, h):
    def draw(im, d, w, h):
        im.paste(gradient(w, h, "#e6ecee", "#c2d2da"))
        d = ImageDraw.Draw(im)
        d.rectangle([0, h * .72, w, h], fill="#1c4c98")
        write(d, (w / 2, h * .38), "ICE", fitted("alfa-slab-one", "ICE", w * .62, h * .44), "#1c56b0", stroke=int(h * .012), edge="#ffffff", shade=(h * .015, h * .02, "#7aa0c8"))
        for x in range(int(w * .1), int(w * .92), int(w * .06)):  # icicles and snow on the letters
            d.polygon([(x, h * .12), (x + w * .05, h * .12), (x + w * .025, h * (.17 + .05 * ((x * 7) % 3)))], fill="#ffffff")
        write(d, (w / 2, h * .85), "PURE  •  COLD  •  10 LB BAG  $3.49", fitted("oswald-600", "PURE  •  COLD  •  10 LB BAG  $3.49", w * .86, h * .12), "#ffffff")
    return worn(twice(w, h, draw), 61, fade=.1, dirt=.2, streaks=.35, low=.6, high=.1, chips=.03, under="#6a4a34", spots=.12)


PRICES = (("APPLES", "4 for $3"), ("ORANGES", "5 for $4"), ("LEMONS", "3 for $2"), ("LIMES", "6 for $2"), ("PEARS", "$2.49 lb"), ("MANGOS", "2 for $5"), ("TOMATO", "$1.99 lb"), ("AVOCADO", "2 for $4"))
FRUIT = {"apple": ("food_apple_01", None), "lemon": ("lemon", None), "lime": ("food_lime_01", None), "pear": ("food_pears_asian_01", None), "pomegranate": ("food_pomegranate_01", None),
         "avocado": ("food_avocado_01", None), "banana": ("bananas", None), "onion": ("yellow_onion", None), "potato": ("sweet_potato", None)}


# ---------------------------------------------------------------- sheets B and C: laundry, pizza, pharmacy, books, hardware, barber, tailor, bank, hotel


def laundry_sign(w, h):
    im = gradient(w, h, "#dfeff8", "#8cc4e6")
    d = ImageDraw.Draw(im)
    rng = random.Random(3)
    for _ in range(60):
        r, x, y = rng.uniform(.03, .16) * h, rng.choice((rng.uniform(0, .13), rng.uniform(.87, 1), rng.uniform(0, 1))) * w, rng.uniform(.05, .95) * h
        d.ellipse([x - r, y - r, x + r, y + r], fill="#c8e6f6", outline="#ffffff", width=max(2, int(r * .12)))
        d.ellipse([x - r * .5, y - r * .6, x - r * .15, y - r * .25], fill="#ffffff")
    write(d, (w * .345, h * .40), "BRIGHT BUBBLE", fitted("bungee", "BRIGHT BUBBLE", w * .46, h * .50), "#1a4fa0", stroke=int(h * .02), edge="#ffffff")
    write(d, (w * .765, h * .40), "LAUNDROMAT", fitted("anton", "LAUNDROMAT", w * .28, h * .44), "#d8261c", stroke=int(h * .014), edge="#ffffff")
    d.rectangle([0, h * .78, w, h], fill="#1a4fa0")
    write(d, (w / 2, h * .885), "WASH  •  DRY  •  FOLD  •  DROP-OFF SERVICE  •  OPEN 6 AM — 11 PM  •  LAST WASH 9:30", fitted("oswald-600", "WASH  •  DRY  •  FOLD  •  DROP-OFF SERVICE  •  OPEN 6 AM — 11 PM  •  LAST WASH 9:30", w * .88, h * .13), "#ffffff")
    return light_box(worn(im, 111, fade=.04, dirt=.08, streaks=.16, low=.2, high=.12, spots=.05), 4, 7)


def pizza(d, x, y, r, seed=0, cut=None):
    """A pizza from above; `cut` = (from, to) in degrees leaves only a slice."""
    rng = random.Random(seed)
    span = cut or (0, 360)
    d.pieslice([x - r, y - r, x + r, y + r], *span, fill="#b9722c")
    d.pieslice([x - r * .97, y - r * .97, x + r * .97, y + r * .97], *span, fill="#d99a48")
    d.pieslice([x - r * .88, y - r * .88, x + r * .88, y + r * .88], *span, fill="#c23a16")
    d.pieslice([x - r * .85, y - r * .85, x + r * .85, y + r * .85], *span, fill="#edbf52")
    for n, size, colours in ((60, .10, ("#f6d47a", "#e4a83c", "#f2c860")), (11, .115, ("#a82a18", "#8f2012")), (14, .035, ("#2f6a24", "#3f7a2c"))):
        for _ in range(n):
            t, q, s = math.radians(rng.uniform(*span)), rng.random() ** .5 * .76 * r, r * size * rng.uniform(.8, 1.15)
            px, py = x + math.cos(t) * q, y + math.sin(t) * q
            d.ellipse([px - s, py - s, px + s, py + s], fill=rng.choice(colours))


def pizza_sign(w, h):
    im = blank(w, h, "#f3ede0")
    d = ImageDraw.Draw(im)
    for y0, y1, c in ((0, .07, "#1d6a35"), (.93, 1, "#b81e18")):
        d.rectangle([0, h * y0, w, h * y1], fill=c)
    for x in (.075, .925):
        pizza(d, w * x, h * .5, h * .36, int(x * 100))
    write(d, (w * .355, h * .48), "Nonna Fina", fitted("pacifico", "Nonna Fina", w * .36, h * .70), "#b81e18", shade=(h * .012, h * .02, "#d9cdb4"))
    write(d, (w * .725, h * .40), "PIZZERIA", fitted("alfa-slab-one", "PIZZERIA", w * .27, h * .36), "#1d6a35")
    write(d, (w * .725, h * .76), "SLICES • HEROS • CALZONES  555-0138", fitted("oswald-600", "SLICES • HEROS • CALZONES  555-0138", w * .27, h * .13), "#2a2420")
    return light_box(worn(im, 113, fade=.05, dirt=.12, streaks=.2, low=.2, high=.2, spots=.06), 4, 9)


def pizza_menu(title, rows, seed):
    def paint(w, h):
        def draw(im, d, w, h):
            d.rectangle([0, 0, w, h], fill="#b01c16")
            d.rectangle([w * .02, h * .16, w * .98, h * .98], fill="#fbf5e4")
            write(d, (w / 2, h * .085), title, fitted("alfa-slab-one", title, w * .8, h * .10), "#ffffff")
            pizza(d, w * .19, h * .57, h * .27, seed)
            f = min((fitted("oswald-600", a, w * .40, h * .62 / len(rows)) for a, _ in rows), key=lambda f: f.size)
            for i, (a, b) in enumerate(rows):
                y = h * (.19 + .77 * (i + .5) / len(rows))
                write(d, (w * .37, y), a, f, "#2a1c14", "lm")
                write(d, (w * .95, y), b, f, "#b01c16", "rm")
        return twice(w, h, draw)
    return paint


def pharmacy_band(w, h):
    im = blank(w, h, "#e9edf0")
    d = ImageDraw.Draw(im)
    d.rectangle([0, h * .72, w, h], fill="#1b4c9a")
    f = fitted("oswald-600", "SURGICAL SUPPLIES", w * .2, h * .15)
    for i, t in enumerate(("PRESCRIPTIONS", "VITAMINS", "COSMETICS", "SURGICAL SUPPLIES", "555-0155")):
        write(d, (w * (.12 + .19 * i), h * .86), t, f, "#ffffff")
    return light_box(worn(im, 115, fade=.05, dirt=.1, streaks=.2, low=.2, high=.2, spots=.05), 5, 12)


def books_sign(w, h):
    im = gradient(w, h, "#24304a", "#1c263c")
    d = ImageDraw.Draw(im)
    ink = "#e2d3a8"
    d.rectangle([h * .07, h * .07, w - h * .07, h - h * .07], outline=ink, width=int(h * .014))
    write(d, (w * .47, h * .43), "PAPER LANTERN", fitted("rye", "PAPER LANTERN", w * .56, h * .46), ink, shade=(h * .015, h * .02, "#0c1220"))
    write(d, (w * .47, h * .79), "OLD, RARE & READ BOOKS  •  BOUGHT AND SOLD", fitted("special-elite", "OLD, RARE & READ BOOKS  •  BOUGHT AND SOLD", w * .52, h * .12), ink)
    for x in (.09, .87):  # lanterns
        cx, cy, r = w * x, h * .5, h * .24
        d.ellipse([cx - r * 1.1, cy - r, cx + r * 1.1, cy + r], fill="#c8452a", outline=ink, width=3)
        for i in range(-3, 4):
            d.line([(cx - r * math.sqrt(max(0, 1 - (i / 4) ** 2)), cy + i * r / 4), (cx + r * math.sqrt(max(0, 1 - (i / 4) ** 2)), cy + i * r / 4)], fill="#8a2a18", width=3)
        d.rectangle([cx - r * .35, cy - r * 1.16, cx + r * .35, cy - r * .96], fill=ink)
        d.rectangle([cx - r * .35, cy + r * .96, cx + r * .35, cy + r * 1.16], fill=ink)
    return worn(im, 121, fade=.15, dirt=.2, streaks=.4, chips=.07, under="#7a7466", low=.3, high=.35, spots=.12)


def hardware_sign(w, h):
    im = blank(w, h, "#efb416")
    d = ImageDraw.Draw(im)
    d.rectangle([0, h * .74, w, h], fill="#b3211a")
    write(d, (w * .435, h * .38), "KOWAL HARDWARE", fitted("anton", "KOWAL HARDWARE", w * .60, h * .50), "#161412", gap=h * .012)
    write(d, (w * .885, h * .28), "SINCE 1962", fitted("oswald-600", "SINCE 1962", w * .12, h * .16), "#161412")
    write(d, (w * .885, h * .53), "555-0104", fitted("anton", "555-0104", w * .16, h * .24), "#b3211a")
    x, y, r = w * .06, h * .37, h * .27  # a wrench
    d.line([(x - r * .8, y + r * .8), (x + r * .55, y - r * .55)], fill="#161412", width=int(h * .10))
    d.ellipse([x + r * .1, y - r * 1.1, x + r * 1.1, y - r * .1], fill="#161412")
    d.polygon([(x + r * .55, y - r * .75), (x + r * 1.25, y - r * 1.45), (x + r * 1.4, y - r * .9), (x + r * .8, y - r * .45)], fill="#efb416")
    f = fitted("oswald-700", "PLUMBING", w * .10, h * .16)
    for i, t in enumerate(("PAINT", "KEYS CUT", "PLUMBING", "LOCKS", "ELECTRIC", "GLASS CUT", "TOOLS")):
        write(d, (w * (.08 + .14 * i), h * .87), t, f, "#ffffff")
    return worn(im, 123, fade=.15, dirt=.2, streaks=.4, chips=.05, under="#6a5a40", low=.3, high=.3, spots=.12, screws=[(w * a, b) for a in (.01, .34, .67, .99) for b in (h * .08, h * .92)])


def barber_sign(w, h):
    im = gradient(w, h, "#5a1a1c", "#451214")
    d = ImageDraw.Draw(im)
    gold = "#dcb25a"
    write(d, (w * .5, h * .37), "VINCENZO’S", fitted("limelight", "VINCENZO’S", w * .56, h * .46), gold, shade=(3, 4, "#1a0506"), gap=h * .02)
    write(d, (w * .5, h * .77), "BARBER SHOP  —  HOT TOWEL SHAVES", fitted("oswald-500", "BARBER SHOP  —  HOT TOWEL SHAVES", w * .56, h * .16), "#f0e6d0", gap=2)
    for x0, x1 in ((.02, .16), (.84, .98)):
        for i in range(7):
            a, b = w * (x0 + (x1 - x0) * i / 7), w * (x0 + (x1 - x0) * (i + 1) / 7)
            d.polygon([(a, h * .75), (b, h * .75), (b + h * .12, h * .25), (a + h * .12, h * .25)], fill=("#b8221c", "#f0ece0", "#23407e", "#f0ece0")[i % 4])
    return worn(im, 125, fade=.1, dirt=.2, streaks=.3, chips=.04, under="#8a6a50", low=.25, high=.3, spots=.1)


def tailor_sign(w, h):
    im = blank(w, h, "#121314")
    d = ImageDraw.Draw(im)
    gold = "#cfa75a"
    d.rectangle([h * .08, h * .10, w - h * .08, h * .90], outline=gold, width=3)
    write(d, (w * .5, h * .40), "M. ADLER", fitted("playfair-display-700", "M. ADLER", w * .40, h * .40), gold, gap=h * .05)
    write(d, (w * .5, h * .74), "TAILOR  •  ALTERATIONS  •  DRY CLEANING", fitted("playfair-display-500", "TAILOR  •  ALTERATIONS  •  DRY CLEANING", w * .56, h * .13), gold, gap=1)
    a = arr(im)
    lit = smooth(a.mean(2), .25, .5)
    a = mixed(a, a * (.5 + .8 * field(w, h, 12, 9, 5, .7))[..., None], lit)
    return worn(pic(a), 127, fade=.06, dirt=.15, streaks=.25, low=.25, high=.3, spots=.1, chips=.03, under="#5a5a58")


def ghost_sign(w, h):
    """Where a shop's letters were taken down: paler shadows of them, holes and streaks of rust."""
    im = blank(w, h, "#8f9a86")
    a = arr(im) * (.8 + .3 * field(w, h, 300, 5))[..., None]
    mask = Image.new("L", (w, h))
    write(ImageDraw.Draw(mask), (w * .5, h * .5), "ELEGANCE FLORIST", fitted("alfa-slab-one", "ELEGANCE FLORIST", w * .8, h * .5), 255)
    m = numpy.asarray(mask.filter(ImageFilter.GaussianBlur(3)), numpy.float32) / 255
    a = mixed(a, a * 1.32 + .05, m * .8)
    im = pic(a)
    d = ImageDraw.Draw(im)
    rng = random.Random(3)
    holes = []
    for i in range(34):
        x, y = w * rng.uniform(.1, .9), h * rng.choice((.34, .66)) + rng.uniform(-6, 6)
        holes.append((x, y))
        d.ellipse([x - 3, y - 3, x + 3, y + 3], fill="#1c1a16")
    return worn(im, 129, fade=.15, dirt=.35, streaks=.7, chips=.1, under="#5a5548", low=.35, high=.4, spots=.2, screws=holes)


def price_board(title, rows, ground="#f4f6f8", ink="#1a3f8a", accent="#c8281c"):
    def paint(w, h):
        def draw(im, d, w, h):
            d.rectangle([0, 0, w, h], fill=ground)
            d.rectangle([0, 0, w, h * .18], fill=ink)
            write(d, (w / 2, h * .09), title, fitted("anton", title, w * .86, h * .11), "#ffffff")
            for i, (a, b) in enumerate(rows):
                y = h * (.20 + .78 * (i + .5) / len(rows))
                write(d, (w * .05, y), a, font("oswald-500", min(h * .5 / len(rows), w * .075)), ink, "lm")
                write(d, (w * .95, y), b, font("oswald-700", min(h * .55 / len(rows), w * .09)), accent, "rm")
                d.line([(w * .05, y + h * .39 / len(rows)), (w * .95, y + h * .39 / len(rows))], fill="#b8c0c8", width=1)
        return worn(twice(w, h, draw), 9, fade=.05, dirt=.08, streaks=.05, spots=.05)
    return paint


def washer_panel(w, h):
    def draw(im, d, w, h):
        d.rectangle([0, 0, w, h], fill="#c4c8ca")
        d.rectangle([w * .04, h * .15, w * .55, h * .85], fill="#1d3f7c")
        write(d, (w * .30, h * .5), "18 LB", fitted("anton", "18 LB", w * .3, h * .45), "#ffffff")
        d.rectangle([w * .60, h * .2, w * .76, h * .6], fill="#101410")
        write(d, (w * .68, h * .4), "32", fitted("oswald-700", "32", w * .1, h * .3), "#f03020")
        for i in range(4):
            x = w * (.80 + .05 * i)
            d.ellipse([x - h * .1, h * .3, x + h * .1, h * .5], fill=("#e8c020", "#d8d8d8", "#d8d8d8", "#30a040")[i])
        d.rectangle([w * .62, h * .7, w * .74, h * .82], fill="#303234")
    return twice(w, h, draw)


def label(seed, words, colours, faces=("anton", "righteous", "alfa-slab-one", "passion-one")):
    """A simple label: detergent, medicine, paint."""
    def paint(w, h):
        def draw(im, d, w, h):
            rng = random.Random(seed * 41 + len(words))
            a, b = rng.sample(colours, 2)
            d.rectangle([0, 0, w, h], fill=a)
            style = seed % 3
            if style == 0:
                d.rectangle([0, h * .62, w, h], fill=b)
            elif style == 1:
                d.polygon([(0, h * .75), (w, h * .5), (w, h), (0, h)], fill=b)
            else:
                d.ellipse([w * .08, h * .18, w * .92, h * .72], fill=b)
            word = words[seed % len(words)]
            ground = b if style == 2 else a
            write(d, (w / 2, h * (.45 if style == 2 else .34)), word, fitted(faces[seed % len(faces)], word, w * .74, h * .26), "#ffffff" if sum(rgb(ground)) < 420 else "#16264a")
            for i in range(2):
                d.rectangle([w * .2, h * (.80 + .07 * i), w * .8, h * (.825 + .07 * i)], fill="#ffffff" if sum(rgb(b)) < 420 else "#505860")
        return twice(w, h, draw)
    return paint


PILLS = ("Calmex", "VITA-C", "Dolorin", "Sinufree", "Tussol", "Zincora", "B-12", "Allerstop", "Magnesia", "Bandages", "Ferrin", "Coldease", "Omega 3", "Lozenges", "Eye Drops", "Aspirin")
SUDS = ("SUDSY", "BRITE-O", "Lavendol", "WHIRLEE", "Softy", "Snowline", "FRESHLANE", "OXY-BLU")
PAINTS = ("Harbor White", "Interior Matte", "EXTERIOR", "Primer", "Enamel", "Floor & Deck", "Varnish", "Barn Red")


def book_cover(seed):
    def paint(w, h):
        def draw(im, d, w, h):
            rng = random.Random(seed * 29 + 4)
            a, b = rng.sample(("#7a1c18", "#1c3a5a", "#d8c8a0", "#2a4a34", "#c8862a", "#1a1a1e", "#8a8f96", "#e8e2d0", "#5a2a5a", "#b8482a", "#2a6a70"), 2)
            d.rectangle([0, 0, w, h], fill=a)
            k = seed % 4
            if k == 0:
                d.ellipse([w * .2, h * .35, w * .8, h * .35 + w * .6], fill=b)
            elif k == 1:
                for i in range(6):
                    d.line([(0, h * (.4 + .1 * i)), (w, h * (.3 + .1 * i + .05 * (i % 2)))], fill=b, width=int(h * .03))
            elif k == 2:
                d.polygon([(0, h), (w * .35, h * .5), (w * .6, h * .75), (w, h * .42), (w, h)], fill=b)
            else:
                d.rectangle([w * .08, h * .06, w * .92, h * .94], outline=b, width=int(w * .02))
            title = ("The Salt Road", "NIGHT FERRY", "Winter Maps", "A Quiet Trade", "Harbor Lights", "THE LONG BLOCK", "Seven Bridges", "Rust & Honey", "Uptown Rain", "The Glass Orchard", "FAULT LINES", "Small Hours", "Ash Wednesday Blues", "Letters to Ida", "The Map Seller", "Low Tide")[seed % 16]
            ink = "#f4ecd8" if sum(rgb(a)) < 380 else "#1c1814"
            words = title.split(" ")
            half = max(1, len(words) // 2)
            for i, t in enumerate((" ".join(words[:half]), " ".join(words[half:]))):
                if t:
                    write(d, (w / 2, h * (.14 + .12 * i)), t, fitted(("playfair-display-800", "oswald-600", "abril-fatface", "special-elite")[seed % 4], t, w * .8, h * .09), ink)
            write(d, (w / 2, h * .91), ("E. Marlowe Finn", "T. Okonjo", "Ruth Vandermeer", "J. L. Castellane", "Ada Prewitt")[seed % 5], font("oswald-400", h * .045), ink)
        return worn(twice(w, h, draw), seed + 200, fade=.12, dirt=.12, streaks=0, low=.05, high=.05, spots=.05)
    return paint


def spine(seed):
    def paint(w, h):
        rng = random.Random(seed * 19 + 2)
        a = rng.choice(("#5a1c18", "#1c2f4a", "#c8b88c", "#24402e", "#9a6a2a", "#1e1c1c", "#6a6e72", "#d8d2c0", "#4a2848", "#8a3a22", "#2a5458", "#3a2618", "#7a7050"))
        ink = "#e8d8a8" if sum(rgb(a)) < 380 else "#241c14"
        im = Image.new("RGB", (h * 2, w * 2), a)
        d = ImageDraw.Draw(im)
        t = rng.choice(("THE SALT ROAD", "Night Ferry", "WINTER MAPS", "Harbor Lights", "POEMS", "History of Glass", "Birds of the Coast", "SEVEN BRIDGES", "Collected Letters", "ATLAS", "Kitchen Garden", "THE LONG BLOCK", "Fault Lines", "Essays II"))
        write(d, (h, w), t, fitted(rng.choice(("playfair-display-700", "oswald-500", "special-elite", "abril-fatface")), t, h * 1.3, w * 1.0), ink)
        for x in (.08, .92, .12):
            d.line([(h * 2 * x, 0), (h * 2 * x, w * 2)], fill=ink, width=3)
        im = im.rotate(270, expand=True).resize((w, h), Image.LANCZOS)
        x = numpy.linspace(-1, 1, w, dtype=numpy.float32)[None, :, None]
        return pic(arr(im) * (1.05 - .45 * x ** 2) * (.85 + .3 * field(w, h, 20, seed))[..., None])
    return paint


def heads(w, h):
    """The old chart of haircuts on a barber's wall."""
    def draw(im, d, w, h):
        d.rectangle([0, 0, w, h], fill="#efe6d0")
        write(d, (w / 2, h * .06), "OFFICIAL HAIR STYLES", fitted("anton", "OFFICIAL HAIR STYLES", w * .8, h * .06), "#a81e18")
        rng = random.Random(5)
        for r in range(4):
            for c in range(4):
                x, y, s = w * (.14 + .24 * c), h * (.24 + .21 * r), w * .075
                skin, hair = rng.choice(("#d9ad88", "#8a5a3a", "#c08a64", "#e4bd9a")), rng.choice(("#1c1612", "#3a2416", "#5a3a1e", "#88603a"))
                d.rectangle([x - s * .4, y + s * .7, x + s * .4, y + s * 1.5], fill=skin)
                d.ellipse([x - s * .8, y - s, x + s * .8, y + s * 1.2], fill=skin)
                top = rng.uniform(1.2, 1.7)
                d.pieslice([x - s * .95, y - s * top, x + s * .95, y + s * .9], 180, 360, fill=hair)
                d.rectangle([x - s * .95, y - s * .3, x - s * .72, y + s * .25], fill=hair)
                d.rectangle([x + s * .72, y - s * .3, x + s * .95, y + s * .25], fill=hair)
                d.polygon([(x - s * 1.3, y + s * 2), (x - s * .5, y + s * 1.3), (x + s * .5, y + s * 1.3), (x + s * 1.3, y + s * 2)], fill="#e8e8e8")
    return worn(twice(w, h, draw), 15, fade=.2, dirt=.15, streaks=0, spots=.1)


def box_sign(kind):
    """The pictures of the signs that hang over the pavement."""
    def paint(w, h):
        def draw(im, d, w, h):
            if kind == "shoe":
                d.rectangle([0, 0, w, h], fill="#f2e8cc")
                d.rectangle([0, h * .70, w, h], fill="#7a1c18")
                b = [(.18, .16), (.40, .16), (.42, .38), (.60, .45), (.80, .47), (.85, .56), (.84, .62), (.18, .62)]
                d.polygon([(w * x, h * y) for x, y in b], fill="#3a1f12")
                d.rectangle([w * .17, h * .61, w * .86, h * .645], fill="#16100c")
                d.rectangle([w * .17, h * .61, w * .32, h * .675], fill="#16100c")
                for i in range(4):
                    d.line([(w * (.42 + .035 * i), h * (.27 + .055 * i)), (w * (.34 + .035 * i), h * (.31 + .05 * i))], fill="#d8c090", width=int(w * .008))
                write(d, (w / 2, h * .855), "SHOE REPAIR", fitted("alfa-slab-one", "SHOE REPAIR", w * .86, h * .17), "#f2e8cc")
            elif kind == "keys":
                d.rectangle([0, 0, w, h], fill="#f2c81e")
                r = h * .16
                d.ellipse([w * .10, h * .30 - r, w * .10 + 2 * r, h * .30 + r], fill="#1a1a1a")
                d.ellipse([w * .10 + r * .6, h * .30 - r * .4, w * .10 + r * 1.4, h * .30 + r * .4], fill="#f2c81e")
                d.rectangle([w * .10 + r * 1.8, h * .265, w * .88, h * .335], fill="#1a1a1a")
                for x, k in ((.70, .1), (.76, .07), (.82, .12)):
                    d.rectangle([w * x, h * .33, w * (x + .035), h * (.33 + k)], fill="#1a1a1a")
                write(d, (w / 2, h * .62), "LOCKSMITH", fitted("anton", "LOCKSMITH", w * .84, h * .22), "#b01c14")
                write(d, (w / 2, h * .86), "KEYS MADE  •  24 HOURS", fitted("oswald-700", "KEYS MADE  •  24 HOURS", w * .84, h * .11), "#1a1a1a")
            else:
                im.paste(gradient(w, h, "#2a1450", "#5a1a6a"))
                d = ImageDraw.Draw(im)
                x, y, r = w / 2, h * .36, h * .2
                d.polygon([(x - r * 2, y), (x - r, y - r * .9), (x, y - r * 1.15), (x + r, y - r * .9), (x + r * 2, y), (x + r, y + r * .9), (x, y + r * 1.15), (x - r, y + r * .9)], fill="#f4e8c8")
                d.ellipse([x - r * .85, y - r * .85, x + r * .85, y + r * .85], fill="#2a7a8a")
                d.ellipse([x - r * .4, y - r * .4, x + r * .4, y + r * .4], fill="#0c0c14")
                for i in range(12):
                    t = i / 12 * 6.283
                    d.line([(x + math.cos(t) * r * 2.1, y + math.sin(t) * r * 1.4), (x + math.cos(t) * r * 2.5, y + math.sin(t) * r * 1.7)], fill="#f4c840", width=int(h * .012))
                write(d, (w / 2, h * .74), "Psychic Reader", fitted("lobster", "Psychic Reader", w * .84, h * .2), "#f4c840")
                write(d, (w / 2, h * .91), "PALM  •  TAROT  •  WALK IN", fitted("oswald-600", "PALM  •  TAROT  •  WALK IN", w * .7, h * .07), "#f4e8c8")
        im = worn(twice(w, h, draw), len(kind) * 7, fade=.06, dirt=.12, streaks=.25, low=.2, high=.25, spots=.08)
        return light_box(im, 1, 3, 1.0, .6)
    return paint


def canopy_text(w, h):
    im = blank(w, h, "#4a1216")
    a = arr(im) * (.85 + .25 * field(w, h, 5, 3, 2))[..., None]
    im = pic(a)
    d = ImageDraw.Draw(im)
    gold = "#d9b45c"
    d.rectangle([0, h * .06, w, h * .10], fill=gold)
    d.rectangle([0, h * .90, w, h * .94], fill=gold)
    write(d, (w / 2, h * .5), "HOTEL ALDERMERE", fitted("playfair-display-800", "HOTEL ALDERMERE", w * .84, h * .5, .1), gold, gap=h * .06)
    return worn(im, 131, fade=.08, dirt=.15, streaks=.15, low=.2, high=.1, spots=.05)


def kraft(seed, news=False):
    """Paper taped to the panes of an empty shop."""
    def paint(w, h):
        if news:
            im = blank(w, h, "#c9c3b2")
            k = 3
            for i in range(k):
                for j in range(2):
                    p = press((seed + i * 2 + j * 4) % 8 // 2 * 2)(w // k + 14, h // 2 + 14)
                    im.paste(p.rotate(random.Random(seed + i * 5 + j).uniform(-3, 3), expand=False, fillcolor=(196, 190, 174)), (i * w // k - 5, j * h // 2 - 5))
            a = arr(im)
        else:
            a = numpy.ones((h, w, 3), numpy.float32) * numpy.array(rgb("#9a7a52"), numpy.float32) / 255
        folds = field(w, h, 120, seed, 6, .62)
        gx = numpy.gradient(folds)[1] * 26
        a = a * (.86 + .22 * field(w, h, 260, seed + 3) + numpy.clip(gx, -.16, .16))[..., None]
        im = pic(a)
        d = ImageDraw.Draw(im, "RGBA")
        rng = random.Random(seed)
        for x in (.0, .34, .67):
            d.line([(w * x + 3, 0), (w * x + rng.uniform(-6, 10), h)], fill=(60, 42, 24, 110), width=3)
        for _ in range(10):  # tape
            x, y, l = rng.choice((0, .34, .67, 1)) * w, rng.uniform(0, 1) * h, rng.uniform(24, 60)
            d.rectangle([x - l, y - 8, x + l, y + 8], fill=(214, 204, 170, 130))
        return im
    return paint


def rent(w, h):
    def draw(im, d, w, h):
        d.rectangle([0, 0, w, h], fill="#c41d18")
        d.rectangle([w * .03, h * .04, w * .97, h * .96], outline="#ffffff", width=int(w * .012))
        write(d, (w / 2, h * .16), "RETAIL SPACE", fitted("anton", "RETAIL SPACE", w * .72, h * .13), "#ffffff")
        write(d, (w / 2, h * .42), "FOR RENT", fitted("alfa-slab-one", "FOR RENT", w * .84, h * .24), "#ffffff")
        d.rectangle([w * .03, h * .60, w * .97, h * .96], fill="#ffffff")
        write(d, (w / 2, h * .70), "555-0142", fitted("anton", "555-0142", w * .7, h * .14), "#c41d18")
        write(d, (w / 2, h * .87), "OSTREICH REALTY  •  1,200 SQ FT", fitted("oswald-600", "OSTREICH REALTY  •  1,200 SQ FT", w * .8, h * .07), "#1c1c1c")
    return worn(twice(w, h, draw), 19, fade=.12, dirt=.1, streaks=.1, spots=.05)


def cloth_weave(kind):
    def paint(w, h):
        x, y = numpy.meshgrid(numpy.arange(w), numpy.arange(h))
        base = {"pinstripe": "#23262e", "tweed": "#6a5a44", "navy": "#1c2846", "grey": "#55585c"}[kind]
        a = numpy.ones((h, w, 3), numpy.float32) * numpy.array(rgb(base), numpy.float32) / 255
        if kind == "pinstripe":
            a[:, x[0] % 14 == 0] = .55
        elif kind == "tweed":
            a *= (.75 + .5 * ((x + y) % 6 < 3) * ((x - y) % 6 < 3))[..., None]
        a *= (.85 + .3 * field(w, h, 4, 3, 2))[..., None]
        return pic(a)
    return paint


def stripes_pole(w, h):
    """The stripes that turn in a barber's pole."""
    x, y = numpy.meshgrid(numpy.arange(w) / w, numpy.arange(h) / h)
    t = (x + y * 3) % 1
    a = numpy.ones((h, w, 3), numpy.float32) * .95
    a[(t > .05) & (t < .30)] = numpy.array(rgb("#c0201a"), numpy.float32) / 255
    a[(t > .55) & (t < .80)] = numpy.array(rgb("#1c3f8c"), numpy.float32) / 255
    return pic(a)


def plate(lines, ground="#d8d8d0", ink="#1c1c1c", face="oswald-600", seed=0):
    """An enamelled plate on a wall."""
    def paint(w, h):
        def draw(im, d, w, h):
            d.rectangle([0, 0, w, h], fill=ground)
            k = int(min(w, h) * .05)
            d.rectangle([k, k, w - k, h - k], outline=ink, width=max(2, k // 2))
            for i, t in enumerate(lines):
                write(d, (w / 2, h * (i + .5 + .2) / (len(lines) + .4)), t, fitted(face, t, w * .8, h * .62 / len(lines)), ink)
        return worn(twice(w, h, draw), seed + 300, fade=.12, dirt=.2, streaks=.3, chips=.06, under="#5a3a22", spots=.15)
    return paint


def stained(w, h):
    """Leaded glass over a tavern's window: diamonds in a border of coloured squares, a round field with a letter."""
    S = 2
    W, H = w * S, h * S
    rng = random.Random(12)
    im = blank(W, H, "#1a1612")
    d = ImageDraw.Draw(im)
    lead = 5
    amber, clear, green, red = ("#c98a34", "#b87a2c", "#d09a48"), ("#b7a684", "#a89670", "#c2b48f", "#ad9f7f"), ("#3c6a44", "#2f5a38"), ("#8c2a1c", "#742014")
    b = H * .13
    size = H * .16
    for i in range(-2, int(W / size) + 3):  # diamonds
        for j in range(-1, int(H / size) + 3):
            cx, cy = (i + .5 * (j % 2)) * size, j * size * .82
            q = [(cx, cy - size * .80), (cx + size * .49, cy), (cx, cy + size * .80), (cx - size * .49, cy)]
            d.polygon(q, fill=rng.choice(clear), outline="#1a1612")
            d.line(q + q[:1], fill="#1a1612", width=lead)
    for k in range(int(W / b) + 1):  # border
        for y0 in (0, H - b):
            d.rectangle([k * b, y0, (k + 1) * b, y0 + b], fill=rng.choice(amber if k % 3 else green), outline="#1a1612", width=lead)
    for k in range(1, int(H / b)):
        for x0 in (0, W - b):
            d.rectangle([x0, k * b, x0 + b, (k + 1) * b], fill=rng.choice(amber if k % 3 else red), outline="#1a1612", width=lead)
    r = H * .30
    d.ellipse([W / 2 - r * 1.25, H / 2 - r * 1.25, W / 2 + r * 1.25, H / 2 + r * 1.25], fill="#c98a34", outline="#1a1612", width=lead)
    for i in range(12):
        t = i / 12 * 6.283
        d.line([(W / 2 + math.cos(t) * r, H / 2 + math.sin(t) * r), (W / 2 + math.cos(t) * r * 1.25, H / 2 + math.sin(t) * r * 1.25)], fill="#1a1612", width=lead)
    d.ellipse([W / 2 - r, H / 2 - r, W / 2 + r, H / 2 + r], fill="#2c5634", outline="#1a1612", width=lead)
    write(d, (W / 2, H / 2), "D", fitted("playfair-display-900", "D", r, r * 1.05), "#e4c27a")
    a = arr(im.resize((w, h), Image.LANCZOS))
    a *= (.62 + .7 * field(w, h, 26, 4, 5, .65))[..., None]  # old glass is full of streaks and bubbles
    x = numpy.linspace(-1, 1, w, dtype=numpy.float32)[None, :, None]
    return pic(a * (1.05 - .4 * x ** 2))


# ---------------------------------------------------------------- sheet B, what the second row of shops needs besides


def lit_board(words, ground, ink, face="oswald-600", seed=0, wide=.86, high=.56, gap=0, mark=None, wear=.05):
    """A small sign with a tube behind it: one line of text, with a mark before it if `mark` draws one."""
    def paint(w, h):
        im = blank(w, h, ground)
        d = ImageDraw.Draw(im)
        left = h * 1.05 if mark else 0
        if mark:
            mark(d, h * .60, h * .5, h * .34, ink)
        write(d, (left + (w - left) / 2, h * .5), words, fitted(face, words, (w - left) * wide, h * high, gap / max(1, h)), ink, gap=gap)
        return light_box(worn(im, 400 + seed, fade=wear, dirt=wear, streaks=wear * 2, low=wear, high=wear, spots=0), max(1, round(w / 420)), seed, 1.0, .66)
    return paint


def bridge(d, x, y, r, ink):
    """The mark of the bank: a bridge of two towers in a ring."""
    n = max(2, int(r * .11))
    d.ellipse([x - r, y - r, x + r, y + r], outline=ink, width=n)
    for s in (-1, 1):
        d.line([(x + s * r * .42, y - r * .58), (x + s * r * .42, y + r * .62)], fill=ink, width=int(n * 1.4))
    d.line([(x - r * .92, y + r * .28), (x + r * .92, y + r * .28)], fill=ink, width=int(n * 1.3))
    rope = [(x + r * u, y - r * .52 + r * .62 * (1 - (abs(abs(u) - 0) / .42) ** 2 if abs(u) < .42 else ((abs(u) - .42) / .5) ** 1.2)) for u in (i / 20 * .92 for i in range(-20, 21))]
    d.line(rope, fill=ink, width=max(2, int(n * .8)))


def bank_wall(w, h):
    """The band over the cash machines."""
    im = gradient(w, h, "#0c5a55", "#0a4642")
    d = ImageDraw.Draw(im)
    left = w * .172  # clear of the bars between the panes, as one sees it from the pavement
    bridge(d, left + h * .72, h * .5, h * .33, "#eef6f2")
    write(d, (left + h * 1.25, h * .5), "CASTERLINE BANK", fitted("oswald-600", "CASTERLINE BANK", w * .34, h * .46), "#eef6f2", "lm")
    write(d, (w * .965, h * .5), "CASH  •  DEPOSITS  •  BALANCES, DAY AND NIGHT", fitted("oswald-400", "CASH  •  DEPOSITS  •  BALANCES, DAY AND NIGHT", w * .30, h * .28), "#a8e0d0", "rm")
    return light_box(im, 6, 21, 1.0, .72)


def cash_screen(w, h):
    def draw(im, d, w, h):
        im.paste(gradient(w, h, "#0f7a72", "#0a4e58"))
        d = ImageDraw.Draw(im)
        bridge(d, w * .5, h * .24, h * .15, "#ffffff")
        write(d, (w * .5, h * .52), "WELCOME", fitted("oswald-600", "WELCOME", w * .56, h * .16), "#ffffff")
        write(d, (w * .5, h * .70), "Please insert your card", font("oswald-400", h * .085), "#d8f4ec")
        for i in range(3):
            for x in (.02, .80):
                d.rectangle([w * x, h * (.82 + .06 * i) - h * .10, w * (x + .18), h * (.86 + .06 * i) - h * .10], fill="#f0c040" if i == 0 else "#d8f0ea")
    return twice(w, h, draw)


def cash_face(w, h):
    """The face of a cash machine below its screen: keys, slots, lamps that show where the card goes."""
    def draw(im, d, w, h):
        im.paste(gradient(w, h, "#5a6268", "#3c4348"))
        d = ImageDraw.Draw(im)
        for r in range(4):
            for c in range(4):
                x, y = w * (.10 + .125 * c), h * (.10 + .19 * r)
                fill = ("#c02a20", "#e0b020", "#2a9a48", "#d0d4d6")[r] if c == 3 else "#d0d4d6"
                d.rounded_rectangle([x, y, x + w * .105, y + h * .15], h * .02, fill=fill)
                if c < 3:
                    write(d, (x + w * .052, y + h * .075), "123456789*0#"[r * 3 + c], font(SANS_BOLD, h * .10), "#202428")
        d.rectangle([w * .66, h * .12, w * .94, h * .19], fill="#0c0e10")
        d.rectangle([w * .66, h * .22, w * .94, h * .26], fill="#38f080")
        d.rectangle([w * .66, h * .44, w * .94, h * .50], fill="#0c0e10")
        write(d, (w * .80, h * .60), "RECEIPT", font("oswald-500", h * .09), "#e8ecee")
        d.rectangle([w * .10, h * .90, w * .56, h * .97], fill="#0c0e10")
        d.rectangle([w * .66, h * .78, w * .94, h * .94], fill="#0f6a64")
        write(d, (w * .80, h * .86), "NO FEE", font("oswald-600", h * .10), "#ffffff")
    return twice(w, h, draw)


def slips(w, h):
    """Paying-in slips in their holder."""
    def draw(im, d, w, h):
        d.rectangle([0, 0, w, h], fill="#e8efe8")
        d.rectangle([0, 0, w, h * .24], fill="#0f6a64")
        write(d, (w / 2, h * .12), "DEPOSIT", fitted("oswald-600", "DEPOSIT", w * .6, h * .15), "#ffffff")
        for i in range(5):
            d.line([(w * .08, h * (.36 + .13 * i)), (w * .92, h * (.36 + .13 * i))], fill="#7a9a90", width=2)
    return twice(w, h, draw)


def clock_face(w, h):
    def draw(im, d, w, h):
        d.rectangle([0, 0, w, h], fill="#1a1c1e")
        r = w * .47
        d.ellipse([w / 2 - r, h / 2 - r, w / 2 + r, h / 2 + r], fill="#f4f4ee")
        for i in range(12):
            t = i * math.pi / 6
            d.line([(w / 2 + math.sin(t) * r * .80, h / 2 - math.cos(t) * r * .80), (w / 2 + math.sin(t) * r * .94, h / 2 - math.cos(t) * r * .94)], fill="#1a1c1e", width=int(w * (.035 if i % 3 == 0 else .018)))
        for turn, long, wide in ((9.62 / 12, .50, .045), (37 / 60, .76, .030)):  # 9:37 in the evening
            t = turn * 2 * math.pi
            d.line([(w / 2 - math.sin(t) * r * .12, h / 2 + math.cos(t) * r * .12), (w / 2 + math.sin(t) * r * long, h / 2 - math.cos(t) * r * long)], fill="#1a1c1e", width=int(w * wide))
    return twice(w, h, draw)


def led_cross(w, h):
    """The sign of every pharmacy: a cross of green lamps, one ring in the other."""
    def draw(im, d, w, h):
        d.rectangle([0, 0, w, h], fill="#03120a")

        def plus(k, c, arm=.36):
            a, b = k * w, (k - .5) * w + .5 * w * arm
            d.rectangle([w / 2 - b, h / 2 - a, w / 2 + b, h / 2 + a], fill=c)
            d.rectangle([w / 2 - a, h / 2 - b, w / 2 + a, h / 2 + b], fill=c)
        for k, c in ((.5, "#0a3a1c"), (.485, "#2cff74"), (.455, "#04200f"), (.435, "#1ed85c"), (.40, "#04200f"), (.385, "#17b34a")):
            plus(k, c)
        write(d, (w / 2, h * .495), "Rx", fitted("playfair-display-900", "Rx", w * .25, h * .20), "#f4fff6")
    return twice(w, h, draw)


def drum(seed):
    """What turns behind the round door of a washer: cloth in a few colours, suds, the shine of the glass."""
    def paint(w, h):
        rng = random.Random(seed * 7 + 3)
        cloth = rng.sample(("#c8402c", "#e8e4da", "#2c5aa0", "#e0b43a", "#3a7a58", "#d87a9a", "#f0f0ec", "#6a4a8a", "#8fb4d0", "#d8d0bc"), 4)
        a = numpy.ones((h, w, 3), numpy.float32) * numpy.array([.075, .095, .11], numpy.float32)
        y, x = numpy.mgrid[0:h, 0:w].astype(numpy.float32)
        dx, dy = (x / w - .5) * 2, (y / h - .5) * 2
        r, t = numpy.sqrt(dx ** 2 + dy ** 2), numpy.arctan2(dy, dx)
        bend = field(w, h, 50, seed + 40, 3)
        full = smooth(r + .5 * (bend - .5), .12, .34) if seed % 4 else smooth(dy + .35 * dx + .6 * (bend - .5), .12, .30)  # one in four stands still
        for i, c in enumerate(cloth):
            band = smooth(numpy.sin(t * 2 + r * 4.5 + i * 1.57 + bend * 7), .05, .22)
            fold = .50 + .85 * field(w, h, 13, seed + i * 3, 3, stretch=(2.0, .8))
            a = mixed(a, numpy.array(rgb(c), numpy.float32)[None, None] / 255 * fold[..., None], band * full)
        a = a * (1.05 - .8 * smooth(r, .60, 1.0))[..., None]
        glint = smooth(-numpy.abs(r - .74), -.09, -.02) * smooth(numpy.cos(t + 2.2), .70, .97)
        return pic(a + glint[..., None] * .42)
    return paint


def vend_soap(w, h):
    """A machine that sells soap by the box."""
    def draw(im, d, w, h):
        d.rectangle([0, 0, w, h], fill="#e8b81c")
        d.rectangle([0, 0, w, h * .16], fill="#1a4fa0")
        write(d, (w / 2, h * .08), "SOAP  •  $1.50", fitted("anton", "SOAP  •  $1.50", w * .84, h * .09), "#ffffff")
        for r in range(3):
            for c in range(3):
                x, y = w * (.09 + .285 * c), h * (.20 + .21 * r)
                d.rectangle([x, y, x + w * .25, y + h * .18], fill="#20282e")
                im.paste(label((r * 3 + c) % 12, SUDS, ("#e8581c", "#1c5ab0", "#38a048", "#f0c020", "#7a3a9a", "#ffffff", "#20a0b8", "#d02a5a"))(int(w * .17), int(h * .16)), (int(x + w * .04), int(y + h * .012)))
        d = ImageDraw.Draw(im)
        d.rectangle([w * .09, h * .86, w * .62, h * .96], fill="#14181a")
        d.rectangle([w * .72, h * .86, w * .90, h * .96], fill="#c8ccd0")
    return twice(w, h, draw)


def pegboard(w, h):
    im = blank(w, h, "#a8804e")
    d = ImageDraw.Draw(im)
    step = 11
    for y in range(step // 2, h, step):
        for x in range(step // 2, w, step):
            d.ellipse([x - 1.7, y - 1.7, x + 1.7, y + 1.7], fill="#4a3218")
    return pic(arr(im) * (.85 + .3 * field(w, h, 90, 5))[..., None])


def key_board(w, h):
    """Blank keys on hooks, row under row."""
    def draw(im, d, w, h):
        d.rectangle([0, 0, w, h], fill="#8a1c16")
        write(d, (w / 2, h * .085), "KEYS CUT WHILE YOU WAIT", fitted("anton", "KEYS CUT WHILE YOU WAIT", w * .9, h * .10), "#f4d21c")
        rng = random.Random(9)
        for r in range(6):
            for c in range(12):
                x, y, s = w * (.06 + .08 * c), h * (.20 + .13 * r), h * .022
                metal = rng.choice(("#c8a04a", "#d8dadc", "#b08a3a", "#c0c4c8", "#c8a04a", "#3a6ab0" if rng.random() < .3 else "#d0b060"))
                d.ellipse([x - s, y - s, x + s, y + s], fill=metal)
                d.rectangle([x - s * .30, y + s * .5, x + s * .30, y + s * 3.6], fill=metal)
                d.rectangle([x, y + s * 2.4, x + s * .75, y + s * 3.0], fill=metal)
                d.ellipse([x - s * .32, y - s * .6, x + s * .32, y + s * .04], fill="#30100c")
    return twice(w, h, draw)


def prism(w, h):
    """Small panes of ribbed glass over an old shop window, with the light of the bulbs in them."""
    a = numpy.ones((h, w, 3), numpy.float32)
    n, m = 14, 3
    rng = random.Random(4)
    for i in range(n):
        for j in range(m):
            x0, x1, y0, y1 = int(w * i / n), int(w * (i + 1) / n), int(h * j / m), int(h * (j + 1) / m)
            tone = numpy.array(rng.choice(((.86, .66, .36), (.92, .74, .44), (.78, .62, .38), (.70, .66, .44))), numpy.float32) * rng.uniform(.72, 1.08)
            rib = .74 + .26 * numpy.sin(numpy.linspace(0, 9 * 2 * math.pi, y1 - y0, dtype=numpy.float32))[:, None, None]
            a[y0:y1, x0:x1] = tone * rib
    im = pic(a * (.7 + .6 * field(w, h, 120, 8))[..., None])
    d = ImageDraw.Draw(im)
    for i in range(n + 1):
        d.line([(w * i / n, 0), (w * i / n, h)], fill="#17120c", width=7)
    for j in range(m + 1):
        d.line([(0, h * j / m), (w, h * j / m)], fill="#17120c", width=7)
    return im


def nails_sign(w, h):
    """The face of the round awning, lit from inside: ten moons over the name."""
    im = gradient(w, h, "#f8c6d2", "#e77f9f")
    d = ImageDraw.Draw(im)
    plum = "#5a1238"
    write(d, (w * .5, h * .50), "Ten Moons", fitted("pacifico", "Ten Moons", w * .46, h * .46), plum, shade=(h * .008, h * .012, "#fbe3ea"))
    d.rectangle([0, h * .80, w, h], fill=plum)
    write(d, (w * .5, h * .895), "NAILS  •  SPA  •  WAXING  •  WALK-INS WELCOME  •  555-0163", fitted("oswald-600", "NAILS  •  SPA  •  WAXING  •  WALK-INS WELCOME  •  555-0163", w * .86, h * .11), "#fbdfe7")
    for i in range(10):  # from new to full and back
        u = (i + .5) / 10
        x, y = w * (.5 + .37 * math.sin((u - .5) * 2.5) / math.sin(1.25)), h * (.74 - .60 * math.cos((u - .5) * 2.5))
        r = h * .042
        d.ellipse([x - r, y - r, x + r, y + r], fill="#fff6f0")
        off = (u - .5) * 2 * r * 1.5
        if abs(off) > r * .2:
            ground = im.getpixel((int(min(max(x + math.copysign(r * 1.4, off), 0), w - 1)), int(y)))
            s = math.copysign(2 * r - abs(off) + r * .1, off)
            d.ellipse([x - r + s, y - r, x + r + s, y + r], fill=ground)
    return light_box(worn(im, 141, fade=.03, dirt=.05, streaks=.08, low=.08, high=.1, spots=.03), 3, 6, 1.0, .72)


def lacquer(w, h):
    """A colour chart of nail polish: rows of little drops on card."""
    def draw(im, d, w, h):
        d.rectangle([0, 0, w, h], fill="#fbf2f0")
        rng = random.Random(6)
        for r in range(9):
            for c in range(12):
                x, y, q = w * (.07 + .078 * c), h * (.08 + .105 * r), w * .026
                hue = rng.choice(("#c01838", "#e84a6a", "#f49ab0", "#7a1030", "#b8204a", "#f0c0c0", "#e86a3a", "#8a4aa0", "#3a5ab0", "#30a0a0", "#e8c048", "#2a2430", "#d8a890", "#c8c8d0"))
                d.ellipse([x - q, y - q * 1.5, x + q, y + q * 1.5], fill=hue)
                d.ellipse([x - q * .5, y - q, x, y - q * .2], fill="#ffffff")
    return twice(w, h, draw)


def slice_picture(im, d, w, h, r):
    """A slice of pizza, its tip downwards."""
    x, y, R = w * .5, h * .80, h * .52
    whole = im.copy()
    pizza(ImageDraw.Draw(whole), x, y, R, 8)
    mask = Image.new("L", im.size)
    ImageDraw.Draw(mask).pieslice([x - R, y - R, x + R, y + R], 240, 300, fill=255)
    im.paste(whole, (0, 0), mask)


def flour(w, h):
    """The side of a pizza box."""
    def draw(im, d, w, h):
        d.rectangle([0, 0, w, h], fill="#d8c8a4")
        write(d, (w * .5, h * .5), "HOT & FRESH", fitted("alfa-slab-one", "HOT & FRESH", w * .7, h * .6), "#b81e18")
    return twice(w, h, draw)


def top_of(seed):
    """A whole pizza from above, on its tray."""
    def paint(w, h):
        def draw(im, d, w, h):
            d.rectangle([0, 0, w, h], fill="#b9722c")
            rng = random.Random(seed * 3 + 1)
            x, y, r = w / 2, h / 2, w * .5
            kind = seed % 4
            sauce, cheese = ("#c23a16", "#edbf52") if kind != 1 else ("#e8d8a8", "#f4e6b8")
            d.ellipse([x - r * .90, y - r * .90, x + r * .90, y + r * .90], fill=sauce)
            d.ellipse([x - r * .86, y - r * .86, x + r * .86, y + r * .86], fill=cheese)

            def spots(n, size, colours, edge=None):
                for _ in range(n):
                    t, q, s = rng.uniform(0, 6.283), rng.random() ** .5 * .78 * r, r * size * rng.uniform(.8, 1.2)
                    px, py = x + math.cos(t) * q, y + math.sin(t) * q
                    d.ellipse([px - s, py - s * rng.uniform(.7, 1), px + s, py + s], fill=rng.choice(colours), outline=edge)
            spots(46, .11, ("#f6d47a", "#e4a83c", "#f2c860", "#d8923a") if kind != 1 else ("#fbf2d0", "#f0dca0", "#e8c878"))
            if kind == 0:
                spots(22, .085, ("#a82a18", "#8f2012", "#b83420"), "#6a160c")
            elif kind == 1:
                spots(26, .05, ("#2f6a24", "#3f7a2c", "#24541c"))
            elif kind == 2:
                spots(18, .075, ("#8a5a30", "#6a4020"))
                spots(20, .05, ("#3f7a2c", "#c02a1c"))
            else:
                spots(30, .05, ("#c23a16", "#d04a1c"))
                spots(8, .06, ("#2f6a24",))
            for i in range(4):
                t = i * math.pi / 4 + .2
                d.line([(x - math.cos(t) * r * .92, y - math.sin(t) * r * .92), (x + math.cos(t) * r * .92, y + math.sin(t) * r * .92)], fill="#a86a28", width=max(2, int(r * .018)))
        return twice(w, h, draw)
    return paint


def build_b(s):
    """Laundry, pizza, pharmacy, hardware, nails, bank."""
    s.add("laundry_sign", 2720, 330, laundry_sign, .3, glow=1.7)
    s.add("pizza_sign", 2720, 330, pizza_sign, .3, glow=1.6)
    s.add("pharmacy_band", 3500, 330, pharmacy_band, .35, glow=1.1)
    s.add("hardware_sign", 2700, 330, hardware_sign, .45)
    s.add("nails_sign", 1760, 480, nails_sign, .4, glow=1.05)
    s.add("pizza_awning", 1900, 460, awning("#a81712", "#e8dcc4", 75, step=.0, words="PIZZA   •   SLICES   •   HEROS   •   CALZONES", face="alfa-slab-one", ink="#f8edd2", low=.25), .85)
    # Pharmacy
    s.add("cross", 420, 420, led_cross, .3, glow=4.5)
    s.add("rx", 1100, 130, lit_board("PRESCRIPTIONS", "#1b4c9a", "#ffffff", "oswald-600", 1), .35, glow=1.6)
    for i, t in enumerate(("1  COLD & FLU", "2  VITAMINS", "3  HAIR & SKIN", "4  FIRST AID")):
        s.add(f"aisle{i}", 380, 90, lit_board(t, "#e8eef4", "#1b4c9a", "oswald-600", 11 + i), .4, glow=.5)
    s.add("poster_flu", 290, 400, poster([("FLU SHOTS", .16, .16, "#ffffff", "anton"), ("HERE", .36, .16, "#f8d840", "alfa-slab-one"), ("NO APPOINTMENT", .60, .08, "#ffffff"), ("NO WAITING", .72, .08, "#ffffff"), ("ASK INSIDE", .90, .08, "#f8d840")], ("#1a6ab8", "#0c3a7a"), "#ffffff", seed=31), .4, glow=.28)
    s.add("poster_sale", 290, 400, poster([("SALE", .22, .26, "#ffffff", "alfa-slab-one"), ("50%", .52, .26, "#f8e040", "anton"), ("OFF", .74, .13, "#ffffff", "anton"), ("SELECTED ITEMS", .92, .06, "#ffffff")], "#d0201a", seed=32), .4, glow=.28)
    s.add("poster_photo", 290, 200, poster([("PASSPORT", .25, .26, "#ffffff"), ("PHOTOS", .55, .26, "#ffffff"), ("WHILE YOU WAIT", .85, .13, "#f8e040")], "#2a5a9a", seed=33), .4, glow=.28)
    s.add("automatic", 200, 110, sticker(["AUTOMATIC", "DOOR"], "#1b4c9a", "#ffffff", face="oswald-700"), .4, glow=.22)
    # Pizza
    s.add("menu_pizza1", 560, 390, pizza_menu("PIZZA PIES", (("CHEESE", "18.00"), ("PEPPERONI", "21.00"), ("SAUSAGE & PEPPERS", "23.00"), ("WHITE", "22.00"), ("GRANDMA", "24.00"), ("SLICE", "3.50")), 1), .3, glow=1.3)
    s.add("menu_pizza2", 560, 390, pizza_menu("HOT HEROS", (("MEATBALL PARM", "11.50"), ("CHICKEN PARM", "12.00"), ("EGGPLANT PARM", "11.00"), ("SAUSAGE", "11.00"), ("CALZONE", "9.50"), ("GARLIC KNOTS", "4.00")), 2), .3, glow=1.3)
    for i in range(4):
        s.add(f"pie{i}", 360, 360, top_of(i), .55, glow=.12)
    s.add("pie_box", 260, 34, flour, .85)
    s.add("poster_slice", 290, 400, poster([("2 SLICES", .10, .11, "#b81e18", "alfa-slab-one"), ("+ SODA", .21, .09, "#1d6a35", "anton"), ("$7.95", .90, .14, "#b81e18", "alfa-slab-one")], "#fbf3dc", picture=slice_picture, seed=34), .4, glow=.28)
    # Laundry
    s.add("price_wash", 330, 400, price_board("PRICES", (("TOP LOAD", "$3.25"), ("DOUBLE LOAD", "$5.50"), ("TRIPLE LOAD", "$7.75"), ("DRY 6 MIN", "25¢"), ("SOAP", "$1.50"), ("DROP-OFF /LB", "$1.40"))), .4, glow=.3)
    s.add("washer_panel", 300, 80, washer_panel, .35, glow=.35)
    s.add("poster_fold", 290, 400, poster([("WASH", .15, .16, "#ffffff", "anton"), ("DRY", .35, .16, "#ffffff", "anton"), ("FOLD", .55, .16, "#ffffff", "anton"), ("WE DO IT", .75, .09, "#f8e040"), ("FOR YOU", .87, .09, "#f8e040")], ("#2a8ac8", "#1a4fa0"), seed=35), .4, glow=.28)
    for i in range(8):
        s.add(f"drum{i}", 200, 200, drum(i), .12, glow=.35)
    s.add("vend_soap", 300, 420, vend_soap, .4, glow=.4)
    # Hardware
    s.add("pegboard", 520, 520, pegboard, .8, glow=.16)
    s.add("key_board", 440, 300, key_board, .4)
    s.add("prism", 1200, 260, prism, .15, glow=.9)
    for i in range(8):
        s.add(f"paint{i}", 200, 100, label(i, PAINTS, ("#f0ece0", "#1c3a6a", "#b8281c", "#2a2a2c", "#d8a828", "#3a7a4a")), .4)
    for i in range(10):
        s.add(f"screw{i}", 110, 80, label(i, ("SCREWS", "NAILS", "BOLTS", "HOOKS", "ANCHORS", "FUSES", "HINGES", "BULBS", "WASHERS", "TAPE"), ("#f0ece0", "#c8a020", "#b8281c", "#1c3a6a", "#2a2a2c", "#d86a1c")), .5)
    # Nails
    s.add("price_nails", 300, 400, price_board("NAIL MENU", (("MANICURE", "$18"), ("GEL MANICURE", "$32"), ("PEDICURE", "$35"), ("MANI + PEDI", "$48"), ("POLISH CHANGE", "$9"), ("KIDS", "$12")), "#fdf3f3", "#8a2050", "#c02a5a"), .4, glow=.25)
    s.add("poster_nails", 290, 400, poster([("MANI", .16, .17, "#ffffff", "abril-fatface"), ("+ PEDI", .35, .15, "#ffffff", "abril-fatface"), ("$48", .62, .26, "#ffe0c0", "alfa-slab-one"), ("MON — THU", .88, .08, "#ffffff")], ("#d8487a", "#8a2050"), seed=37), .4, glow=.28)
    s.add("lacquer", 330, 260, lacquer, .4)
    # Bank
    s.add("bank_wall", 2300, 170, bank_wall, .35, glow=1.5)
    s.add("cash_top", 330, 90, lit_board("24 HOUR CASH", "#0f7a72", "#ffffff", "oswald-600", 41), .3, glow=2.4)
    s.add("cash_screen", 300, 220, cash_screen, .2, glow=3.2)
    s.add("cash_face", 340, 260, cash_face, .35, glow=.45)
    s.add("mark", 200, 200, lambda w, h: twice(w, h, lambda im, d, W, H: (d.rectangle([0, 0, W, H], fill="#0f6a64"), bridge(d, W / 2, H / 2, W * .40, "#ffffff"), None)[2]), .3, glow=2.2)
    s.add("slips", 90, 120, slips, .7, glow=.2)
    s.add("poster_bank", 290, 400, poster([("4.10%", .30, .22, "#ffffff", "playfair-display-800"), ("ON 12-MONTH", .52, .07, "#ffffff"), ("CERTIFICATES", .62, .08, "#ffffff"), ("CASTERLINE BANK", .90, .06, "#d9e8c0", "oswald-600")], ("#0f6a64", "#083a3a"), seed=36), .4, glow=1.0)
    s.add("poster_loan", 290, 400, poster([("A HOME", .16, .13, "#0a4642", "playfair-display-800"), ("OF YOUR OWN", .29, .10, "#0a4642", "playfair-display-800"), ("ASK FOR A LOAN", .90, .07, "#ffffff", "oswald-600")], ("#f4e6c0", "#e08a4a"), picture=lambda im, d, w, h, r: (d.polygon([(w * .22, h * .58), (w * .5, h * .42), (w * .78, h * .58)], fill="#0f6a64"), d.rectangle([w * .28, h * .58, w * .72, h * .78], fill="#fbf6ea"), d.rectangle([w * .45, h * .64, w * .55, h * .78], fill="#0f6a64"), d.rectangle([0, h * .78, w, h], fill="#0f6a64")), seed=38), .4, glow=1.0)
    s.add("clock", 180, 180, clock_face, .3)
    # On doors and panes of all of them
    s.add("hours_b", 170, 200, hours("OPEN", [("MON — FRI", "8 — 11"), ("SAT", "8 — 11"), ("SUN", "9 — 10")], "#eef1ee", "#1b3c6a"), .4, glow=.22)
    s.add("hours_late", 170, 200, hours("HOURS", [("MON — THU", "11 — 11"), ("FRI — SAT", "11 — 2"), ("SUN", "12 — 10")], "#8a1814"), .4, glow=.22)
    s.add("closed", 240, 130, sticker(["CLOSED"], "#b01c16", "#ffffff"), .4, glow=.22)
    s.add("open_card", 240, 130, sticker(["OPEN"], "#1c5a94", "#ffffff"), .4, glow=.22)
    s.add("cards", 200, 130, sticker(["CREDIT & DEBIT", "ACCEPTED HERE"], "#f4f2ea", "#1c4a94", face="oswald-600"), .4, glow=.22)
    s.add("pull", 120, 60, sticker(["PULL"], "#1a1a1c", "#f4f0e4"), .4, glow=.22)
    s.add("push", 120, 60, sticker(["PUSH"], "#1a1a1c", "#f4f0e4"), .4, glow=.22)
    s.add("alarm", 120, 120, sticker(["ALARM", "24 HR", "555-0100"], "#1c3a80", "#f0e8c0", face="oswald-700"), .4, glow=.22)
    s.add("locksmith", 130, 70, sticker(["LOCKSMITH", "24 HR 555-0171"], "#f2d21c", "#181818", face="oswald-700"), .5, glow=.2)
    s.add("camera", 170, 120, sticker(["SMILE", "YOU’RE ON CAMERA"], "#f0c81c", "#141414", face="oswald-700"), .4, glow=.22)
    s.add("inspection", 130, 170, sticker(["A", "SANITARY", "INSPECTION", "GRADE"], "#e8eef4", "#1c4a94", face="oswald-600"), .4, glow=.22)
    s.add("tag1", 90, 90, sticker(["ZIMT"], "#e8e8e4", "#1a5a8a", face="rock-salt"), .5, glow=.2)
    s.add("nosmoke", 130, 130, sticker(["NO", "SMOKING"], "#f0eee6", "#c01c14"), .4, glow=.22)
    # Goods
    for i in range(24):
        s.add(f"pill{i}", 130, 80, label(i, PILLS, ("#ffffff", "#e8f0f4", "#1c5ab0", "#d8302a", "#28906a", "#f0b020", "#5a3a9a", "#30a0c0")), .45)
    for i in range(16):
        s.add(f"suds{i}", 120, 170, label(i, SUDS, ("#e8581c", "#1c5ab0", "#38a048", "#f0c020", "#7a3a9a", "#ffffff", "#20a0b8", "#d02a5a")), .35)
    for i in range(18):
        s.add(f"drink{i}", 90, 130, goods_drink(i), .12, glow=.2)
    for i in range(10):
        s.add(f"bag{i}", 140, 190, goods_bag(i + 4), .28)
    for i in range(12):
        w, h = ((150, 210), (170, 200), (130, 200), (210, 150), (120, 170))[i % 5]
        s.add(f"box{i}", w, h, goods_box(i + 20), .45)
    for i in range(8):
        s.add(f"press{i}", 170, 220, press(i + 4), .7)
    s.add("ph_plant", 300, 300, model_picture("potted_plant_04"), .7)
    add_swatches(s, more=SWATCHES_B)


def build_c(s):
    """Lettering for a third set, not drawn yet: books, barber, tailor, a hotel's canopy, shops to let."""
    s.add("books_sign", 2100, 300, books_sign, .6)
    s.add("barber_sign", 2100, 300, barber_sign, .4)
    s.add("tailor_sign", 2100, 290, tailor_sign, .3)
    s.add("ghost_sign", 2700, 300, ghost_sign, .7)
    s.add("canopy", 1500, 200, canopy_text, .8)
    s.add("price_hair", 260, 360, price_board("PRICES", (("HAIRCUT", "$22"), ("SHAVE", "$18"), ("BEARD", "$12"), ("KIDS", "$16"), ("SENIORS", "$15")), "#f0e8d4", "#4a1216", "#1c3f7c"), .5, glow=.1)
    s.add("heads", 330, 440, heads, .6, glow=.1)
    s.add("rent", 520, 360, rent, .5)
    s.add("permit", 200, 270, plate(["WORK PERMIT", "No. 2214-B", "POST UNTIL", "COMPLETION"], "#f0ece0", "#1c4a94", "special-elite", 3), .8)
    s.add("kraft", 620, 620, kraft(5), .85)
    s.add("news", 620, 560, kraft(7, True), .85)
    s.add("plate_service", 300, 130, plate(["SERVICE ENTRANCE", "ALL DELIVERIES 7 — 11 AM"], seed=1), .4)
    s.add("plate_stand", 200, 90, plate(["STANDPIPE"], "#a81c16", "#f0ece0", seed=2), .4)
    s.add("plate_sprinkler", 200, 110, plate(["SPRINKLER", "SHUT-OFF VALVE"], "#a81c16", "#f0ece0", seed=3), .4)
    s.add("plate_park", 220, 220, plate(["NO", "PARKING", "ACTIVE", "DRIVEWAY"], "#f0ece0", "#b01c16", "anton", 4), .5)
    s.add("plate_hotel", 200, 260, plate(["HOTEL", "ALDERMERE", "RESIDENTS", "& GUESTS"], "#a98442", "#2a1c0c", "playfair-display-700", 5), .3, .8)
    s.add("back5", 200, 130, handwritten(["Back in", "10 min", "— Sal"], seed=5), .8)
    for kind in ("shoe", "keys", "eye"):
        s.add(f"hang_{kind}", 460, 330, box_sign(kind), .3, glow=1.5)
    s.add("pole", 120, 360, stripes_pole, .25, glow=1.2)
    s.add("stained", 520, 330, stained, .2, glow=.75)
    for k in ("pinstripe", "tweed", "navy", "grey"):
        s.add(f"cloth_{k}", 160, 160, cloth_weave(k), .9)
    for i in range(24):
        s.add(f"cover{i}", 120, 176, book_cover(i), .5)
    for i in range(36):
        s.add(f"spine{i}", 26 + (i * 7) % 26, 176, spine(i), .65)
    s.add("ph_barber", 512, 512, model_picture("BarberShopChair_01"), .4)
    s.add("ph_hydrant", 256, 256, model_picture("fire_hydrant"), .5)
    add_swatches(s)


@functools.lru_cache(None)
def sheet(name):
    s = Sheet(name)
    if name == "a":
        s.add("deli_sign", 3580, 330, deli_sign, .3, glow=1.7)
        s.add("deli_awning", 2300, 540, awning("#16502c", "#d8d2be", 71, step=.19, words="FRUIT & FLOWERS   •   SANDWICHES   •   COLD CUTS   •   CATERING"), .85)
        s.add("bar_sign", 2750, 300, bar_sign, .35)
        s.add("coffee_sign", 2100, 290, coffee_sign, .4)
        s.add("wexler_sign", 2700, 330, wexler_sign, .7)
        s.add("travel_sign", 2070, 330, travel_sign, .5)
        s.add("menu1", 520, 400, menu_board("coffee", COFFEE, 1), .6, glow=.5)
        s.add("menu2", 520, 400, menu_board("kitchen", FOOD, 2), .6, glow=.5)
        s.add("chalk", 340, 560, chalk_sandwich_board, .8)
        s.add("ice", 720, 400, ice_box, .35)
        s.add("poster_beer", 290, 400, poster([("ICE COLD", .10, .12, "#ffffff", "anton"), ("BEER", .20, .11, "#f6c51c", "alfa-slab-one"), ("6-PACK $9.99", .92, .08, "#ffffff", "anton")], ("#0c2a6a", "#5aa0d8"), picture=cooler_poster, seed=1), .4, glow=.28)
        s.add("poster_coffee", 290, 400, poster([("HOT COFFEE", .12, .12, "#5a2410", "anton"), ("ANY SIZE", .25, .07, "#5a2410", "oswald-600"), ("$1.50", .925, .11, "#c02014", "alfa-slab-one")], ("#f6e2b8", "#e8b060"), picture=cup_poster, seed=2), .4, glow=.28)
        s.add("poster_hero", 400, 290, poster([("HERO OF THE DAY", .14, .17, "#ffffff", "anton"), ("TURKEY • SWISS • PEPPERS", .27, .08, "#f8e8b0", "oswald-600"), ("$8.95 WITH SODA", .90, .13, "#f6d21c", "anton")], ("#8a1410", "#c83418"), picture=sandwich_poster, seed=3), .4, glow=.28)
        s.add("poster_lotto", 290, 400, poster([("TONIGHT", .12, .11, "#18305a", "anton"), ("84", .42, .36, "#d02018", "alfa-slab-one"), ("MILLION", .68, .13, "#18305a", "anton"), ("PLAY HERE  18+", .90, .07, "#ffffff", "oswald-600")], ("#f8d020", "#f09018"), "#18305a", seed=4), .4, glow=.28)
        s.add("poster_atm", 300, 200, poster([("ATM", .40, .55, "#ffffff", "alfa-slab-one"), ("INSIDE", .82, .2, "#f6d21c", "anton")], "#1a3f94", seed=5), .4, glow=.28)
        s.add("poster_phone", 220, 300, poster([("CALL", .13, .13, "#ffffff"), ("HOME", .29, .15, "#ffe040"), ("PHONE CARDS", .60, .09, "#ffffff"), ("2¢", .80, .16, "#ffe040", "alfa-slab-one"), ("PER MINUTE", .93, .06, "#ffffff")], ("#c02060", "#5a1a80"), seed=6), .4, glow=.28)
        s.add("poster_gig", 260, 390, poster([("LIVE MUSIC", .08, .09, "#f0d060", "limelight"), ("THE", .22, .06, "#f4eee0", "rye"), ("PAPER", .35, .14, "#f4eee0", "rye"), ("ROOSTERS", .50, .13, "#e05030", "rye"), ("FRI & SAT 9 PM", .70, .08, "#f4eee0", "special-elite"), ("NO COVER", .84, .09, "#f0d060", "anton")], "#1c1814", "#f0d060", seed=7, wear=.12), .7)
        s.add("poster_wanted", 200, 280, handwritten(["LOST CAT", "“Bagel”", "gray, shy", "555-0126"], seed=8), .8)
        s.add("poster_happy", 260, 180, poster([("HAPPY HOUR", .26, .26, "#f0c860", "limelight"), ("4 — 7 MON — FRI", .58, .14, "#f0e8d8", "oswald-500"), ("DRAFTS $5", .84, .16, "#f0e8d8", "oswald-600")], "#3a120e", "#f0c860", seed=9), .5)
        s.add("hours_deli", 170, 220, hours("OPEN", [("MON", "24 HRS"), ("TUE", "24 HRS"), ("WED", "24 HRS"), ("THU", "24 HRS"), ("FRI", "24 HRS"), ("SAT", "24 HRS"), ("SUN", "6 — 12")], "#a01814"), .4)
        s.add("hours_coffee", 170, 200, hours("HOURS", [("MON — FRI", "6:30 — 7"), ("SAT", "7:30 — 7"), ("SUN", "8 — 6")]), .4)
        s.add("hours_bar", 170, 200, hours("HOURS", [("MON — THU", "3 — 2"), ("FRI — SAT", "12 — 4"), ("SUN", "12 — 1")], "#101a14", "#d8b050", "special-elite"), .4)
        s.add("pull", 120, 60, sticker(["PULL"], "#b01c14", "#f4f0e4"), .4)
        s.add("push", 120, 60, sticker(["PUSH"], "#1a1a1c", "#f4f0e4"), .4)
        s.add("cards", 200, 130, sticker(["CREDIT & DEBIT", "ACCEPTED HERE", "$10 MINIMUM"], "#f4f2ea", "#1c4a94", face="oswald-600"), .4)
        s.add("camera", 170, 120, sticker(["SMILE", "YOU’RE ON CAMERA"], "#f0c81c", "#141414", face="oswald-700"), .4)
        s.add("nosmoke", 130, 130, sticker(["NO", "SMOKING"], "#f0eee6", "#c01c14"), .4)
        s.add("alarm", 120, 120, sticker(["ALARM", "24 HR", "555-0100"], "#1c3a80", "#f0e8c0", face="oswald-700"), .4)
        s.add("inspection", 130, 170, sticker(["A", "SANITARY", "INSPECTION", "GRADE"], "#e8eef4", "#1c4a94", face="oswald-600"), .4)
        s.add("fdny", 120, 150, sticker(["PERMIT", "No. 40517", "EXPIRES 12/31"], "#f0ecdc", "#a02018", face="special-elite"), .7)
        s.add("locksmith", 130, 70, sticker(["LOCKSMITH", "24 HR 555-0171"], "#f2d21c", "#181818", face="oswald-700"), .5)
        s.add("tag1", 90, 90, sticker(["REKO"], "#e8e8e4", "#c02070", face="rock-salt"), .5)
        s.add("tag2", 120, 70, sticker(["hello my", "NOPE"], "#d02a20", "#f4f4f4", face="permanent-marker"), .5)
        s.add("open_card", 240, 130, sticker(["OPEN"], "#c01c14", "#ffffff"), .4)
        s.add("nr214", 260, 120, number("214", "playfair-display-900"), .25)
        s.add("nr58", 200, 120, number("58", "limelight"), .25)
        s.add("nr307", 260, 120, number("307", "abril-fatface"), .25)
        s.add("names8", 200, 300, name_strip(["Okafor", "R. Lindqvist", "", "Marchetti", "J+T Park", "SUPER", "Delgado", "Studio 1R"], 3), .4)
        s.add("names12", 200, 420, name_strip(["Abramov", "Chen", "", "Fitzroy", "Nakamura", "Ortiz / Bell", "", "K. Mbeki", "Rosales", "W. Stone", "Dr. Vance", "OFFICE"], 4), .4)
        s.add("nofliers", 170, 100, sticker(["NO MENUS", "NO FLYERS"], "#d8d8d0", "#202020", face="oswald-700"), .5)
        for i, (what, price) in enumerate(PRICES):
            s.add(f"price{i}", 130, 90, handwritten([what, price], "#f4e04a" if i % 2 else "#f4f0e4", seed=20 + i), .85)
        for key, (name, tint) in FRUIT.items():
            s.add(f"fruit_{key}", 230, 230, model_picture(name), .45)
        s.add("fruit_orange", 230, 230, tinted_picture(model_picture("lemon"), "#ee7c10", .95), .5)
        s.add("fruit_tomato", 230, 230, tinted_picture(model_picture("food_apple_01"), "#d02a14", .9), .3)
        s.add("fruit_mango", 230, 230, tinted_picture(model_picture("food_avocado_01"), "#d89020", .85), .4)
        s.add("pigeon_round", 340, 340, pigeon_round, .45)
        s.add("tv", 260, 150, match_on_tv, .3, glow=1.6)
        s.add("wired", 220, 300, wired_glass, .15, glow=.8)
        s.add("ph_stool", 330, 330, model_picture("bar_chair_round_01"), .5)
        s.add("ph_croissant", 200, 200, model_picture("croissant"), .6)
        s.add("ph_camera", 220, 220, model_picture("security_camera_01"), .5)
        s.add("ph_lamp", 220, 220, model_picture("industrial_wall_lamp"), .5)
        s.add("ph_plant", 300, 300, model_picture("potted_plant_04"), .7)
        s.add("ph_woodstool", 300, 300, model_picture("wooden_stool_01"), .6)
        s.add("crate_wood", 460, 460, model_picture("wooden_crate_01"), .8)
        s.add("crate_plastic", 460, 460, model_picture("plastic_crate_02"), .5)
        add_goods(s)
        add_swatches(s)  # full: one more part would move the others, and ten built shops point at them
    elif name in "bc":
        {"b": build_b, "c": build_c}[name](s)
    else:
        raise KeyError(name)
    return s


# ---------------------------------------------------------------- the paint of old shop fronts


def shop_paint():
    """Paint on iron and wood, 400 cm wide and as high as a ground floor, light and without colour: the model's tint gives it one.
    Dirt climbs from the pavement, rain draws lines, hands leave marks. Colour is ours, made from CC0 pictures; the relief too."""
    size, cells = 2048, 4
    src = {k: numpy.asarray(surface_picture("green_metal_rust", r, "1k").resize((512, 512), Image.LANCZOS), numpy.float32) / 255 for k, r in (("color", "Diffuse"), ("normal", "nor_gl"), ("orm", "arm"))}
    rng = numpy.random.default_rng(5)
    out = {}
    turns = [(rng.integers(512), rng.integers(512), rng.random() < .5) for _ in range(cells * cells * 2)]
    ramp = numpy.minimum(numpy.arange(512), 511 - numpy.arange(512)).astype(numpy.float32) / 256
    weight = numpy.minimum(ramp[:, None], ramp[None, :]) + 1e-3
    for k, a in src.items():
        total, sums = numpy.zeros((size, size, 3), numpy.float32), numpy.zeros((size, size, 1), numpy.float32)
        i = 0
        for shift in (0, 256):  # two layers of patches, each fades out where the other is full
            for r in range(cells):
                for c in range(cells):
                    dx, dy, flip = turns[i]
                    i += 1
                    b = numpy.roll(a, (dy, dx), (0, 1))
                    if flip:
                        b = b[:, ::-1].copy()
                        if k == "normal":
                            b[..., 0] = 1 - b[..., 0]
                    ys, xs = (numpy.arange(512) + r * 512 + shift) % size, (numpy.arange(512) + c * 512 + shift) % size
                    w = weight[..., None] ** 2
                    total[numpy.ix_(ys, xs)] += b * w
                    sums[numpy.ix_(ys, xs)] += w
        out[k] = total / sums
    a = out["color"]
    grey = a.mean(2)
    tone = grey / numpy.median(grey)
    warm = smooth((a[..., 0] - a[..., 1]) * 6, 0.0, .8)  # rust in the source is where red beats green
    base = numpy.clip(0.86 * tone, 0, 1)[..., None] * numpy.ones(3, numpy.float32)
    base = mixed(base, numpy.array([.42, .27, .16], numpy.float32), warm * .85)
    H = W = size
    y = numpy.linspace(406.4, 0, H, dtype=numpy.float32)[:, None]  # height over the pavement in cm
    F = lambda cell, seed, o=4, r=.55, s=(1, 1): field(W, H, cell, seed, o, r, s, wrap=True)
    base *= (0.90 + 0.16 * F(420, 1, 3))[..., None]
    base *= (0.955 + 0.09 * F(10, 2, 3))[..., None]
    rain = numpy.zeros((H, W), numpy.float32)
    for k, (start, length, power) in enumerate(((406, 60, .5), (352, 50, .35), (296, 130, .55), (62, 60, .4))):  # below each ledge
        top, rows = int((406.4 - start) / 406.4 * H), int(length / 406.4 * H)
        rows = min(rows, H - top)
        rain[top:top + rows] = numpy.maximum(rain[top:top + rows], runs(W, rows, 300 + 40 * k, 10, .30, .5, True) * power)
    foot = numpy.exp(-y / 16) * .85 + numpy.exp(-y / 48) * .42
    foot = numpy.clip(foot * (0.45 + 1.0 * F(46, 4, 5, .65)), 0, .92)
    splash = smooth(F(7, 6, 3), .74, .86) * numpy.exp(-y / 42) * .7
    hands = numpy.exp(-((y - 108) / 34) ** 2) * smooth(F(60, 7, 5, .6), .5, .85) * .30
    soil = numpy.clip(1 - (1 - rain) * (1 - foot) * (1 - splash) * (1 - hands), 0, .95)
    base = mixed(base, base * numpy.array([.20, .165, .125], numpy.float32), soil)
    chips = smooth(F(34, 8, 6, .74), .80, .815) * numpy.clip(.35 + numpy.exp(-y / 60) + .4 * numpy.exp(-((y - 105) / 30) ** 2), 0, 1)
    base = mixed(base, numpy.array([.30, .255, .21], numpy.float32) * (0.7 + .6 * F(9, 9, 2))[..., None], chips * .9)
    folder = OUT
    folder.mkdir(parents=True, exist_ok=True)
    pic(base).save(folder / "paint_color.jpg", quality=84, optimize=True, subsampling=2)
    orm = out["orm"].copy()
    orm[..., 0] = .6 + .4 * orm[..., 0]
    orm[..., 1] = numpy.clip(.50 + .5 * (orm[..., 1] - orm[..., 1].mean()) + .35 * soil + .25 * chips + .12 * (F(70, 12) - .5), .12, 1)
    orm[..., 2] = 0
    pic(orm).resize((1024, 1024), Image.LANCZOS).save(folder / "paint_orm.jpg", quality=84, optimize=True, subsampling=0)
    n = out["normal"]
    edge = numpy.stack(numpy.gradient(chips * 1.6 + F(60, 13, 3) * 6), 0)
    n = numpy.stack([n[..., 0] + edge[1] * .22, n[..., 1] - edge[0] * .22, n[..., 2]], -1)
    v = n * 2 - 1
    v /= numpy.linalg.norm(v, axis=-1, keepdims=True)
    pic(v * .5 + .5).save(folder / "paint_normal.jpg", quality=80, optimize=True, subsampling=0)
    mean = float(numpy.median((base ** 2.2).mean(2)))
    print("paint: median of the linear colour", round(mean, 3), [(p.name, p.stat().st_size // 1000) for p in sorted(folder.glob("paint_*"))], flush=True)


PAINT_LEVEL = 0.70  # linear brightness of the clean parts of shop_paint: tints are divided by it


# ---------------------------------------------------------------- shutters


def graffiti(which):
    """The painting alone from the shutters of Poly Haven (CC0): painted picture over plain one. 1 where nothing is painted."""
    name, box, turn = {"snuk": ("rollershutter_window_01", (8, 1128, 1222, 2040), 0), "robo": ("rollershutter_window_02", (4, 1040, 1118, 1960), 0),
                       "bunny": ("rollershutter_door", (4, 520, 1470, 1240), 270), "sun": ("rollershutter_window_03", (10, 1160, 1330, 2030), 270)}[which]
    path = model(name, "2k")
    found = [p for p in (path.parent / "textures").glob("*_diff_2k.jpg")]
    plain, painted = next(p for p in found if "graffiti" not in p.name), next(p for p in found if "graffiti" in p.name)
    a, b = (arr(Image.open(p).crop(box).rotate(turn, expand=True)) for p in (painted, plain))
    return numpy.clip(a / numpy.maximum(b, .05), 0, 1.6)


SLAT = 7.6  # height of one slat of the shutters in cm
SHUTTERS = {"grey": (0, 0), "graffiti": (1, 0), "blue": (0, 1), "red": (1, 1)}  # place on the picture; each is 440 x 256 cm


def shutters():
    """Four roller shutters, 440 x 256 cm each, drawn with the dirt in the grooves of their slats."""
    W, H = 2048, 1192
    out, orm = blank(W * 2, H * 2), blank(W, H, "#ffffff")
    base = surface_picture("painted_metal_shutter", "Diffuse", "1k")
    for key, (cx, cy) in SHUTTERS.items():
        seed = {"grey": 1, "graffiti": 2, "blue": 3, "red": 4}[key]
        tone = {"grey": "#a5a7a4", "graffiti": "#9c9d99", "blue": "#2f4b6a", "red": "#6d241c"}[key]
        a = numpy.ones((H, W, 3), numpy.float32) * numpy.array(rgb(tone), numpy.float32) / 255
        y = numpy.linspace(256, 0, H, dtype=numpy.float32)[:, None]
        a *= (.86 + .28 * field(W, H, 300, seed, 5))[..., None]
        a *= (.93 + .14 * field(W, H, 6, seed + 10, 3, stretch=(9, 1)))[..., None]
        slat = numpy.floor(y / SLAT)
        rng = numpy.random.default_rng(seed)
        a *= (0.95 + 0.10 * rng.random(int(256 / SLAT) + 2)[slat.astype(int)])[..., None]
        paint = numpy.ones((H, W, 3), numpy.float32)
        if key == "graffiti":
            big = graffiti("snuk")
            im = Image.fromarray((numpy.clip(big / 1.6, 0, 1) * 255).astype(numpy.uint8)).resize((1240, 960), Image.LANCZOS)
            paint[H - 1010:H - 50, 120:1360] = numpy.asarray(im, numpy.float32) / 255 * 1.6
            small = Image.fromarray((numpy.clip(graffiti("robo") / 1.6, 0, 1) * 255).astype(numpy.uint8)).crop((0, 0, 1100, 480)).resize((760, 330), Image.LANCZOS)
            paint[H - 640:H - 310, 1270:2030] = numpy.minimum(paint[H - 640:H - 310, 1270:2030], numpy.asarray(small, numpy.float32) / 255 * 1.6)
        elif key in ("blue", "red", "grey"):
            t = blank(W, H)
            d = ImageDraw.Draw(t)
            r = random.Random(seed)
            for _ in range({"blue": 3, "red": 5, "grey": 2}[key]):  # quick tags
                s = r.choice(("REKO", "ZIMT", "Ohm", "VLT 9", "nope", "KASHO", "drip", "ALTO"))
                f = font(r.choice(("rock-salt", "permanent-marker", "caveat-brush")), r.uniform(110, 230))
                write(d, (r.uniform(.15, .85) * W, r.uniform(.45, .8) * H), s, f, r.choice(("#101014", "#e8e8e8", "#9a1c60", "#1a1a20", "#c8c8d0")) if key != "grey" else "#16161a", wobble=14, rng=r, gap=2)
            t = t.filter(ImageFilter.GaussianBlur(1.1))
            layer = arr(t)
            bare = smooth(numpy.abs(layer - 1).max(2), .02, .12) * (.80 + .2 * field(W, H, 5, seed + 3, 2))
            a = mixed(a, layer, bare)
        a = numpy.clip(a * paint, 0, 1)
        phase = (y / SLAT) % 1
        groove = numpy.exp(-(phase / .10) ** 2) + numpy.exp(-((1 - phase) / .05) ** 2)
        lines = runs(W, H, seed + 20, 12, .36, .6) * .75
        foot = numpy.exp(-y / 12) * .8 + numpy.exp(-y / 45) * .4
        soil = numpy.clip(groove * .55 * (.5 + field(W, H, 50, seed + 21)) + lines + foot * (.4 + field(W, H, 40, seed + 22, 5)), 0, .92)
        a = mixed(a, a * numpy.array([.25, .20, .15], numpy.float32), soil)
        rust = smooth(field(W, H, 30, seed + 30, 6, .74), .83, .86) * (.5 + .5 * smooth(field(W, H, 300, seed + 31), .5, .7)) * (1 if key != "graffiti" else .4)
        a = mixed(a, numpy.array([.30, .15, .07], numpy.float32), rust * .85)
        out.paste(pic(a), (cx * W, cy * H))
        rough = numpy.clip(.42 + .4 * soil + .3 * rust + .15 * (field(W, H, 80, seed + 40) - .5), 0, 1)
        metal = numpy.clip((.55 if key == "grey" else .25 if key == "graffiti" else 0) * (1 - soil) * (1 - rust), 0, 1)
        if key == "graffiti":
            metal = metal * smooth(paint.min(2), .85, .97)
        orm.paste(pic(numpy.stack([numpy.ones_like(rough), rough, metal], -1)).resize((W // 2, H // 2), Image.LANCZOS), (cx * W // 2, cy * H // 2))
    OUT.mkdir(parents=True, exist_ok=True)
    quality = 82
    path = OUT / "shutters_color.jpg"
    while True:
        out.save(path, quality=quality, optimize=True, subsampling=2)
        if path.stat().st_size < 2.45e6 or quality < 40:
            break
        quality -= 4
    orm.save(OUT / "shutters_orm.jpg", quality=80, optimize=True, subsampling=0)
    print(f"shutters: quality {quality}, {path.stat().st_size / 1e6:.2f} MB", flush=True)


def shutter_uv(key, x, z):
    """The place of a point on a shutter, x from its left edge and z from its lower edge in cm."""
    cx, cy = SHUTTERS[key]
    return (cx + min(max(x / 440, .002), .998)) / 2, 1 - (cy + 1 - min(max(z / 256, .002), .998)) / 2


if __name__ == "__main__":
    for name in sys.argv[1:] or ["a", "shutter", "paint"]:
        if name == "paint":
            shop_paint()
        elif name == "shutter":
            shutters()
        else:
            sheet(name).draw()
