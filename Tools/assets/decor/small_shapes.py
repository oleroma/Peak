"""The small things that make a room look lived in ten minutes ago: one function each, called by decor.py with the pictures that
small.json names. small_lib.py holds the tools. No brand, no real name: titles, headlines and labels are invented or unreadable.
"""
import math
import random

import bpy
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

import small_lib as k
from props_lib import Look
from small_lib import Kit, drawn, font, mottled, shade, weighed

WOODS = {"oak": "#ffffff", "walnut": "#ffffff"}
BLACK = lambda rough=0.5: Look("#1b1c1e", rough, grit=0.2, dirt=0.15, vary=0.1)
STEEL = lambda: Look("#b9bbbd", 0.3, 1.0, vary=0.03, dirt=0.2, smudge=0.1)
CHINA = lambda colour="#dcd9d2": Look(colour, 0.16, dirt=0.12, vary=0.03)


# ---------------------------------------------------------------- books and paper

TITLES = ["The Salt Road", "Nine Winters", "Paper Harbour", "A House by Water", "Low Tide", "Glass and Ash", "The Quiet Floor", "Letters to Ines", "Field Notes", "The Long Table", "Orchard Lane", "The Lighthouse Year", "Under Elms", "Winter Kitchen",
          "Bread", "Atlas of Rain", "Second Shore", "Maps of Nowhere", "The Tin Orchestra", "Slow Rivers", "Seven Stairs", "A Short Walk Home", "Little Storms", "Ferry to Oram", "Stone and Thread", "On Concrete", "Sea Level", "The Last Tram",
          "Unfinished Rooms", "Garden Book", "Trees", "Bridges", "Dictionary", "Cooking for Four", "World Atlas", "Hill Country", "The Clockmaker", "Snow Line", "Copper Beech", "Early Trains", "The Ninth Floor", "What the River Kept", "Grey Seals", "Ordinary Light"]
COVERS = ["#7b2a24", "#23344d", "#e3dccb", "#2f4a3c", "#c9a24a", "#1d1e22", "#8a8d86", "#d8d2c4", "#51384a", "#b5552f", "#3f6272", "#efe9dc", "#94433c", "#5d6b4c", "#d9c39a", "#2b2b30", "#a9b4b3", "#c8bfae", "#6d4a33", "#e8e4da", "#39566b", "#b98a7a"]


def _ink(colour, r):
    c = [int(colour[i : i + 2], 16) for i in (1, 3, 5)]
    return r.choice(("#efe6cf", "#d9b768", "#f2f0ea")) if sum(c) < 330 else r.choice(("#26262a", "#5a2320", "#22364a"))


def _spine(w, h, colour, title, r):
    """The back of a book, `w` by `h` dots, letters running down it."""
    out = mottled((w, h), colour, 5, 30, r.randrange(999), 2.5)
    pen, ink = ImageDraw.Draw(out), _ink(colour, r)
    style = r.choice(("lines", "plain", "block", "plain", "bands", "bare", "low"))
    if style == "block":
        other = r.choice([c for c in COVERS if c != colour])
        y = int(h * r.choice((0.14, 0.62)))
        pen.rectangle((0, y, w, y + int(h * 0.22)), fill=other)
        if y < h / 3:
            ink = ink if sum(int(other[i : i + 2], 16) for i in (1, 3, 5)) < 330 else "#26262a"
    if style in ("lines", "bands"):
        for y in ((0.05, 0.062, 0.93, 0.942) if style == "lines" else (0.18, 0.36, 0.54, 0.72)):
            pen.rectangle((0, h * y, w, h * y + max(2, h * 0.004)), fill=ink)
    if style != "bare" and w > 26:
        face = font(r.choice(("serifbold", "bold", "serif", "sans", "black", "round", "italic")), min(w * r.uniform(0.42, 0.62), h * 0.075))
        words = title.upper() if r.random() < 0.45 else title
        long = pen.textlength(words, font=face)
        while long > h * 0.62:
            face = face.font_variant(size=face.size * 0.9)
            long = pen.textlength(words, font=face)
        strip = Image.new("L", (int(long) + 8, int(face.size * 1.5)), 0)
        ImageDraw.Draw(strip).text((4, face.size * 0.12), words, font=face, fill=235)
        strip = strip.rotate(-90, expand=True)
        out.paste(ink, ((w - strip.width) // 2, int(h * (0.12 if style != "low" else 0.3))), strip)
        s, y = max(3, int(w * 0.16)), int(h * 0.88)
        if r.random() < 0.7:
            (pen.ellipse if r.random() < 0.5 else pen.rectangle)((w // 2 - s, y - s, w // 2 + s, y + s), outline=ink, width=max(1, s // 4))
    # Light catches the round of the spine, its joints lie in shadow, hands have rubbed both ends.
    a = np.asarray(out, np.float32)
    u, v = np.linspace(-1, 1, w)[None, :, None], np.linspace(-1, 1, h)[:, None, None]
    a = a * (1.04 - 0.22 * np.abs(u) ** 5) + 26 * np.clip(np.abs(v) - 0.985, 0, 1) / 0.015
    return Image.fromarray(a.clip(0, 255).astype(np.uint8))


def _cover(w, h, colour, title, r, kind=None):
    """The front of a book: a plain field, a simple picture made of a few shapes, a title."""
    out = mottled((w, h), colour, 6, 60, r.randrange(999), 2)
    pen, ink = ImageDraw.Draw(out), _ink(colour, r)
    kind = kind or r.choice(("hills", "circle", "stripes", "frame", "leaf"))
    pick = lambda: r.choice(COVERS)
    if kind == "hills":
        pen.rectangle((0, h * 0.42, w, h), fill=pick())
        pen.ellipse((w * 0.58, h * 0.2, w * 0.58 + w * 0.2, h * 0.2 + w * 0.2), fill=pick())
        for i in range(3):
            y = h * (0.5 + 0.13 * i)
            pen.polygon([(0, h), (0, y)] + [(w * t / 8, y + h * 0.05 * math.sin(t * 1.3 + i * 2 + r.random())) for t in range(9)] + [(w, h)], fill=pick())
    elif kind == "circle":
        for i in range(3):
            q = w * (0.34 - 0.1 * i)
            pen.ellipse((w * 0.5 - q, h * 0.6 - q, w * 0.5 + q, h * 0.6 + q), fill=pick())
    elif kind == "stripes":
        for i in range(7):
            pen.rectangle((0, h * (0.4 + i * 0.085), w, h * (0.44 + i * 0.085)), fill=pick())
    elif kind == "leaf":
        for i in range(7):
            y = h * (0.88 - i * 0.075)
            for side in (-1, 1):
                pen.ellipse((w * 0.5 + (0 if side > 0 else -w * 0.27), y - h * 0.03, w * 0.5 + (w * 0.27 if side > 0 else 0), y + h * 0.028), fill=ink)
        pen.line((w * 0.5, h * 0.36, w * 0.5, h * 0.95), fill=ink, width=max(2, w // 90))
    else:
        pen.rectangle((w * 0.07, h * 0.05, w * 0.93, h * 0.95), outline=ink, width=max(2, w // 80))
    face = font(r.choice(("serifbold", "bold", "black", "italic")), w * 0.13)
    y = h * 0.09
    for word in title.split(" "):
        while pen.textlength(word, font=face) > w * 0.8:
            face = face.font_variant(size=face.size * 0.9)
        pen.text((w * 0.12, y), word, font=face, fill=ink)
        y += face.size * 1.05
    return out.filter(ImageFilter.GaussianBlur(0.5))


class Books:
    """Books for one model: their pictures lie on one sheet."""

    def __init__(self, s, seed, dots=26):
        self.s, self.r, self.dots, self.cells, self.made = s, random.Random(seed), dots, [], 0
        self.titles = random.Random(seed + 5).sample(TITLES, len(TITLES))
        self.sheet, self.pen_at = Image.new("RGB", (2048, 2048), "#808080"), [0, 0, 0]
        s.looks.update({"cover": weighed(Look("#ffffff", 0.55, vary=0.08, grit=0.2, dirt=0.2), 0.3), "pages": weighed(drawn(self.pages(), 0.9), 0.45)})

    def pages(self):
        a = np.random.default_rng(4).normal(0, 9, (1, 256)) + np.random.default_rng(5).normal(0, 3, (64, 256))
        return Image.fromarray((np.array([214, 203, 178], np.float32) + a[..., None]).clip(0, 255).astype(np.uint8))

    def cell(self, picture):
        """Puts a picture on the sheet and returns its corners from 0 to 1."""
        x, y, high = self.pen_at
        if x + picture.width > 2048:
            x, y, high = 0, y + high + 2, 0
        self.sheet.paste(picture, (x, y))
        self.pen_at = [x + picture.width + 2, y, max(high, picture.height)]
        return x / 2048, 1 - (y + picture.height) / 2048, (x + picture.width) / 2048, 1 - y / 2048

    def book(self, w, h, d, colour=None, hard=None, art=False, foot=True):
        """Stands with its back towards +y at y = 0, from x = 0 to w."""
        r, s, dots = self.r, self.s, self.dots
        colour, title, hard = colour or r.choice(COVERS), self.titles[self.made % len(self.titles)], r.random() < 0.6 if hard is None else hard
        self.made += 1
        u0, v0, u1, v1 = self.cell(_spine(max(8, int(w * dots)), int(h * dots), colour, title, r))
        base = k.lib.rgb(colour)
        t, back = (0.25, 0.35) if hard else (0.06, 0.05)
        round_ = [(0, -back), (w * 0.2, -back * 0.25), (w * 0.5, 0), (w * 0.8, -back * 0.25), (w, -back)] if hard else [(0, 0), (w, 0)]
        n = len(round_)
        points = [(x, y, z) for x, y in round_ for z in (0, h)]
        uv = lambda i, top: (u0 + (u1 - u0) * i / (n - 1), v1 if top else v0)
        s.mesh(points, [(2 * i, 2 * i + 2, 2 * i + 3, 2 * i + 1) for i in range(n - 1)], [[uv(i, 0), uv(i + 1, 0), uv(i + 1, 1), uv(i, 1)] for i in range(n - 1)], "art", smooth=True, outward=False)
        fronts = [(w, -back, -d, 1), (0, -d, -back, -1)]
        for x, y0, y1, side in fronts:
            if art and side > 0:
                a0, b0, a1, b1 = self.cell(_cover(int(d * dots * 0.8), int(h * dots * 0.8), colour, title, r))
                s.mesh([(x, y0, 0), (x, y1, 0), (x, y1, h), (x, y0, h)], [(0, 1, 2, 3)], [[(a0, b0), (a1, b0), (a1, b1), (a0, b1)]], "art", outward=False)
            else:
                s.mesh([(x, y0, 0), (x, y1, 0), (x, y1, h), (x, y0, h)], [(0, 1, 2, 3)], None, "cover", tint=base, outward=False)
        # The rim of the cover, and the pages a little lower and shorter than it.
        rim = [(0, -d)] + round_ + [(w, -d), (w - t, -d), (w - t, -back - 0.15), (t, -back - 0.15), (t, -d)]
        low = 0.3 if hard else 0.0
        m = len(rim)
        points = [(x, y, h) for x, y in rim] + [(x, y, h - low - 0.02) for x, y in rim]
        inner = [(n + 2, n + 3), (n + 3, n + 4), (n + 4, n + 5)] if hard else []
        s.mesh(points, [tuple(range(m))] + [(a, a + m, b + m, b) for a, b in inner], None, "cover", tint=base, outward=False)
        if foot:
            s.mesh([(x, y, 0) for x, y in rim], [tuple(range(m))[::-1]], None, "cover", tint=base, outward=False)
        for x0, x1 in ((0, t), (w - t, w)):
            s.mesh([(x1, -d, 0), (x0, -d, 0), (x0, -d, h), (x1, -d, h)], [(0, 1, 2, 3)], None, "cover", tint=base, outward=False)
        z0, z1, y0, y1 = low, h - low, -d + (0.35 if hard else 0.0), -back - 0.1
        tone = (r.uniform(0.86, 1.04),) * 3
        s.mesh([(t, y0, z1), (w - t, y0, z1), (w - t, y1, z1), (t, y1, z1), (t, y0, z0), (w - t, y0, z0), (w - t, y1, z0), (t, y1, z0)], [(3, 2, 1, 0), (1, 5, 4, 0)] + ([(4, 5, 6, 7)] if foot else []),
               [[(0, 1), (1, 1), (1, 0), (0, 0)], [(1, 1), (1, 0), (0, 0), (0, 1)]] + ([[(0, 0), (1, 0), (1, 1), (0, 1)]] if foot else []), "pages", tint=tone, outward=False)

    def done(self, size):
        self.s.looks["art"] = drawn(self.sheet, 0.5, depth=0.2)
        return self.s.done(size)


def _row(seed, long, style):
    """A row of `long` cm: tall art books, novels, paperbacks, one or two that lean, a gap, one that lies on top."""
    s = Kit(seed)
    b, r = Books(s, seed), random.Random(seed * 3 + 1)
    x, i = -long / 2, 0
    lean_at = r.randint(5, 8)
    while True:
        if style == "novels":
            w, h, d = r.uniform(1.5, 3.8), r.choice((18, 19, 20.5, 21.5, 21.5)) + r.random(), r.uniform(12, 14.5)
        elif style == "tall":
            w, h, d = r.uniform(1.4, 4.4), r.choice((24, 26, 28, 30, 31)) + r.random(), r.uniform(19, 23)
        elif style == "work":
            w, h, d = r.uniform(2.0, 5.0), r.choice((23.5, 24, 25)) + r.random() * 0.6, r.uniform(16, 18)
        else:
            w, h, d = r.uniform(1.3, 4.5), r.choice((18, 20, 21.5, 24, 27, 29)) + r.random(), r.uniform(12, 20)
        angle = 0.0
        if i == lean_at or (i == lean_at + 1 and r.random() < 0.6):
            angle = r.uniform(7, 13)
        a = math.radians(angle)
        need = w * math.cos(a) + h * math.sin(a) if angle else w
        if x + need > long / 2:
            break
        out = -r.random() * 1.8  # how far it is pushed in
        if angle:  # leans to the left, against the one before it: its lower left corner stands away from it
            with s.at(x + h * math.sin(a), out, 0, roll=-angle):
                b.book(w, h, d, foot=True)
            x += h * math.sin(a) + w / math.cos(a) + 0.1
        else:
            with s.at(x, out, 0, yaw=r.uniform(-0.8, 0.8)):
                b.book(w, h, d, foot=False)
            x += w + 0.06
        i += 1
    return b.done(1024)


def books_row_a(tex):
    return _row(3, 38, "mixed")


def books_row_b(tex):
    return _row(11, 33, "novels")


def books_row_c(tex):
    return _row(23, 36, "tall")


def books_row_d(tex):
    return _row(37, 31, "mixed")


def _lying(b, x, y, z, yaw, w, h, d, **more):
    """A closed book on its back cover, the front up and its spine towards +y."""
    with b.s.at(x, y, z, yaw=yaw), b.s.at(h / 2, d / 2, 0, roll=-90):
        b.book(w, h, d, **more)


def books_stack(tex):
    s = Kit(41)
    b, r, z = Books(s, 41), random.Random(8), 0
    for i, (w, h, d) in enumerate(((3.6, 29, 23), (2.8, 26, 20), (4.4, 24, 16.5), (2.1, 21.5, 14), (3.2, 21, 13.5), (1.6, 19, 12.5))):
        _lying(b, r.uniform(-1.2, 1.2), r.uniform(-1.5, 1.5), z, r.uniform(-9, 9) + (14 if i == 4 else 0), w, h, d, art=i > 3, hard=i < 4)
        z += w + 0.02
    return b.done(1024)


def books_fallen(tex):
    """Books that a shelf threw off, as they lie afterwards: most of them flat, some across others, one on its edge."""
    s = Kit(43)
    b = Books(s, 43)
    # x, y, height of its lower side, turn, tip about its long and its short side, then thickness, height and depth
    lie = [(-22, 10, 0, 24, 0, 0, 3.4, 25, 18), (4, 15, 0, -37, 0, 0, 2.6, 21, 14), (24, 2, 0, 71, 0, 0, 3.8, 27, 19), (-4, -12, 0, 12, 0, 0, 2.2, 20, 13.5), (-30, -16, 0, -64, 0, 0, 1.8, 19, 12.5), (30, 25, 0, 8, 0, 0, 2.0, 19.5, 13),
           (-15, 7, 3.5, -18, 0, 0, 2.4, 21, 14), (21, 6, 3.9, 28, 0, 0, 2.9, 23, 16), (-2, -6, 0.3, 58, 0, 11, 3.0, 24, 17), (10, -20, 0.3, -20, 0, -13, 2.0, 20, 14)]
    for n, (x, y, z, yaw, pitch, roll, w, h, d) in enumerate(lie):
        up = (abs(math.sin(math.radians(roll))) * h + abs(math.sin(math.radians(pitch))) * d) / 2
        with s.at(x, y, z + up, yaw=yaw, pitch=pitch, roll=roll):
            _lying(b, 0, 0, 0, 180 if n % 3 == 1 else 0, w, h, d, art=n % 2 == 0)
    return b.done(1024)


def _page(w, h, r, title=None, picture=None, paper="#e9e4d6", size=None):
    """A printed page nobody can read."""
    out = mottled((w, h), paper, 3, 60, r.randrange(999), 1.5)
    pen, size = ImageDraw.Draw(out), size or h / 62
    y = h * 0.1
    if title:
        pen.text((w * 0.13, y), title, font=font("serifbold", h * 0.045), fill="#35322e")
        y += h * 0.09
    k.lines_of_text(pen, (w * 0.13, y, w * 0.87, h * 0.9), size, "#77726a", r)
    pen.rectangle((w * 0.48, h * 0.935, w * 0.52, h * 0.945), fill="#8a857b")
    return out


def _open_book(s, r, art, wide=14.0, high=21.0, lift=True):
    """Lies open on its back: both halves swell towards the middle, one page has not made up its mind."""
    half = [(0.0, 0.35), (0.35, 1.0), (1.4, 1.62), (3.2, 1.85), (6.5, 1.65), (10, 1.35), (wide - 0.4, 1.15)]
    for side, k_ in ((-1, 0.72), (1, 1.0)):
        rows = [[(side * x, y, z * k_) for x, z in (half if side > 0 else half[::-1])] for y in (high / 2, 0, -high / 2)]
        u0, u1 = (0.5, 1) if side > 0 else (0, 0.5)
        us = [x / (wide - 0.4) for x, _ in half]
        points = [p for row in rows for p in row] + [(p[0], p[1], 0.3) for row in rows for p in row]
        m, faces, uvs = len(half), [], []
        at = lambda j, i: ((0.5 + us[i] / 2) if side > 0 else (0.5 - us[m - 1 - i] / 2), j / 2)
        for j in range(2):
            for i in range(m - 1):
                ring = ((j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i))
                faces.append([a * m + c for a, c in ring])
                uvs.append([at(a, c) for a, c in ring])
        s.mesh(points[: 3 * m], faces, uvs, "print", smooth=True, outward=False)
        rim = [(0, i) for i in range(m)] + [(1, m - 1 if side > 0 else 0)] + [(2, i) for i in (range(m - 1, -1, -1) if side > 0 else range(m))]
        rim = rim if side > 0 else [(0, i) for i in range(m - 1, -1, -1)] + [(1, 0)] + [(2, i) for i in range(m)]
        s.mesh(points, [[a * m + c, b_ * m + d, 3 * m + b_ * m + d, 3 * m + a * m + c] for (a, c), (b_, d) in zip(rim, rim[1:])], [[(0, 0), (0.2, 0), (0.2, 1), (0, 1)]] * (len(rim) - 1), "pages", outward=False)
    if lift:
        rows = [[(x * 0.97, y, z) for x, z in ((0.2, 1.0), (0.9, 3.4), (2.6, 5.4), (5.2, 6.4), (8.4, 6.3), (11.6, 5.2))] for y in (high / 2, 0, -high / 2)]
        s.leaf(rows, "print", (0.5, 0, 1, 1), 0.05, (0, 0, 0.5, 1))
    s.box((-wide - 0.3, -high / 2 - 0.35, 0), (wide + 0.3, high / 2 + 0.35, 0.28), "cover", 0.08, tint=k.lib.rgb(art))


def _open_looks(s, r):
    both = Image.new("RGB", (1024, 768))
    both.paste(_page(512, 768, r), (0, 0))
    both.paste(_page(512, 768, r, "Seven"), (512, 0))
    a = np.asarray(both, np.float32) * (1 - 0.35 * np.exp(-np.abs(np.linspace(-1, 1, 1024)) * 26))[None, :, None]
    s.looks.update({"print": drawn(Image.fromarray(a.clip(0, 255).astype(np.uint8)), 0.85), "cover": weighed(Look("#ffffff", 0.55, vary=0.08), 0.5), "pages": weighed(drawn(Books.pages(None), 0.9), 0.5)})


def book_open(tex):
    s, r = Kit(44), random.Random(5)
    _open_looks(s, r)
    with s.at(yaw=8):
        _open_book(s, r, "#7b2a24")
    return s.done(512)


def book_face_down(tex):
    """Somebody only wanted to answer the door: open, its face down, the back bent."""
    s, r = Kit(45), random.Random(6)
    _open_looks(s, r)
    front, spine = _cover(560, 840, "#d9d3c4", "Low Tide", r, "hills"), _spine(90, 840, "#d9d3c4", "Low Tide", r)
    jacket = Image.new("RGB", (560 * 2 + 90, 840))
    jacket.paste(mottled((560, 840), "#d9d3c4", 6, 60, 3, 2), (0, 0))
    k.lines_of_text(ImageDraw.Draw(jacket), (80, 200, 480, 520), 15, "#5a544a", r)
    jacket.paste(spine, (560, 0))
    jacket.paste(front, (650, 0))
    s.looks["jacket"] = drawn(jacket, 0.45)
    section = [(-14.2, 0.35), (-10, 1.5), (-5, 2.75), (-1.4, 3.55), (1.4, 3.6), (5, 2.9), (10, 1.65), (14.2, 0.45)]
    us = [0, 0.15, 0.32, 0.46, 0.54, 0.68, 0.85, 1]
    n = len(section)
    points = [(x, y, z) for y in (10.7, -10.7) for x, z in section] + [(x, y, z - 0.18) for y in (10.7, -10.7) for x, z in section]
    faces, uvs = [], []
    for i in range(n - 1):
        faces += [(i, i + 1, n + i + 1, n + i)]
        uvs += [[(us[i], 0), (us[i + 1], 0), (us[i + 1], 1), (us[i], 1)]]
    s.mesh(points, faces, uvs, "jacket", smooth=True, outward=False)
    rim = list(range(n)) + list(range(2 * n - 1, n - 1, -1))
    s.mesh(points, [(a, 2 * n + a, 2 * n + b, b) for a, b in zip(rim, rim[1:] + rim[:1])], None, "cover", tint=(0.6, 0.55, 0.46), outward=False)
    pages = [(-13.6, 0.0), (-13.6, 0.35), (-10, 1.3), (-5, 2.5), (-1.2, 3.3), (0, 2.2), (1.2, 3.3), (5, 2.7), (10, 1.45), (13.6, 0.4), (13.6, 0.0), (6, 0.5), (0, 1.0), (-6, 0.5)]
    s.profile([(x, z) for x, z in pages], -10.3, 10.3, "pages", "y", 0)
    return s.done(512)


def _magazine(w, h, r, name, colour):
    """A cover: a large quiet picture, a name in large letters that no publisher has, lines about what is inside."""
    out = Image.new("RGB", (w, h))
    pen = ImageDraw.Draw(out)
    top, foot = [np.array(k.lib.rgb(c)) for c in (colour, r.choice(COVERS))]
    for y in range(h):
        c = top + (foot - top) * (y / h) ** 1.4
        pen.line((0, y, w, y), fill=tuple(int(255 * v ** (1 / 2.2)) for v in c))
    kind = r.choice(("sea", "table", "house", "fruit"))
    if kind == "sea":
        pen.rectangle((0, h * 0.62, w, h), fill="#38576a")
        for i in range(60):
            y = h * r.uniform(0.63, 1)
            x = w * r.random()
            pen.line((x, y, x + w * r.uniform(0.03, 0.2), y), fill=r.choice(("#4d7083", "#2c485a", "#7f9aa5")), width=3)
        pen.ellipse((w * 0.6, h * 0.42, w * 0.8, h * 0.42 + w * 0.2), fill="#f1e4c4")
    elif kind == "table":
        pen.polygon([(0, h), (0, h * 0.66), (w, h * 0.58), (w, h)], fill="#9c7b56")
        for x, y, q, c in ((0.36, 0.72, 0.2, "#e9e5da"), (0.36, 0.72, 0.13, "#b7562f"), (0.74, 0.68, 0.09, "#54683f")):
            pen.ellipse((w * (x - q), h * y - w * q * 0.6, w * (x + q), h * y + w * q * 0.6), fill=c)
    elif kind == "house":
        pen.rectangle((0, h * 0.8, w, h), fill="#59664a")
        pen.polygon([(w * 0.12, h * 0.82), (w * 0.12, h * 0.55), (w * 0.5, h * 0.42), (w * 0.88, h * 0.55), (w * 0.88, h * 0.82)], fill="#e2ddd0")
        for x in (0.22, 0.44, 0.66):
            pen.rectangle((w * x, h * 0.6, w * (x + 0.13), h * 0.74), fill="#3b4a55")
    else:
        for i in range(7):
            x, y, q = w * r.uniform(0.2, 0.8), h * r.uniform(0.55, 0.85), w * r.uniform(0.09, 0.15)
            pen.ellipse((x - q, y - q, x + q, y + q), fill=r.choice(("#c8742c", "#d99a35", "#a8432b")))
            pen.ellipse((x - q * 0.5, y - q * 0.6, x - q * 0.1, y - q * 0.3), fill="#f0d9a8")
    out = out.filter(ImageFilter.GaussianBlur(1.2))
    pen = ImageDraw.Draw(out)
    face = font("black", h * 0.13)
    while pen.textlength(name, font=face) > w * 0.9:
        face = face.font_variant(size=face.size * 0.94)
    pen.text((w * 0.05, h * 0.03), name, font=face, fill="#f4f1ea")
    for i in range(3):
        y = h * (0.26 + 0.09 * i)
        pen.rectangle((w * 0.06, y, w * r.uniform(0.25, 0.45), y + h * 0.016), fill="#f4f1ea")
        pen.rectangle((w * 0.06, y + h * 0.028, w * r.uniform(0.2, 0.38), y + h * 0.036), fill="#f4f1ea")
    return out


def magazines_pile(tex):
    s, r = Kit(46), random.Random(12)
    sheet, names = Image.new("RGB", (1536, 1024)), ("MILDEN", "TABLE & TIDE", "ORRA", "HOMELAND 7", "VELO & VIEW", "KOLM")
    for i, name in enumerate(names):
        sheet.paste(_magazine(512, 512, r, name, r.choice(COVERS)).resize((512, 512)), (i % 3 * 512, i // 3 * 512))
    s.looks["glossy"] = drawn(sheet, 0.28, depth=0.15)
    s.looks["edge"] = weighed(drawn(Books.pages(None), 0.8), 0.4)
    z = 0
    for i, (dx, dy, yaw) in enumerate(((0, 0, -3), (1.5, -1, 6), (-2, 1.4, -11), (1, 1, 3), (4.5, -2, 21), (-1.5, 0.5, -6))):
        thick, (w, h) = r.uniform(0.35, 0.7), r.choice(((21, 28), (20, 27), (22, 29)))
        u, v = i % 3 / 3, 0.5 - i // 3 * 0.5
        curl = r.uniform(0.6, 2.0) if i == 5 else 0
        with s.at(dx, dy, z, yaw=yaw):
            up = lambda x, y: thick + curl * max(0, (x / w + 0.5) * (y / h + 0.5)) ** 4
            rows = [[(x * w / 4 - w / 2, y, up(x * w / 4 - w / 2, y)) for x in range(5)] for y in (h / 2, h / 4, 0, -h / 2)]
            s.leaf(rows, "glossy", (u, v, u + 1 / 3, v + 0.5), 0.05, (u + 0.01, v + 0.02, u + 0.03, v + 0.05))
            s.box((-w / 2, -h / 2, 0), (w / 2, h / 2, thick - 0.05), "edge", 0)
        z += thick
    return s.done(1024)


def _scrawl(pen, box, size, r, colour="#27345a"):
    """Handwriting nobody can read."""
    x0, y0, x1, y1 = box
    y = y0
    while y < y1:
        x, stop = x0, x0 + (x1 - x0) * r.uniform(0.55, 1)
        while x < stop:
            n = r.randint(3, 9)
            line = []
            for i in range(n * 3):
                line.append((x, y + math.sin(i * 2.1 + r.random()) * size * r.choice((0.25, 0.25, 0.4, 0.75))))
                x += size * 0.17
            pen.line(line, fill=colour, width=max(1, round(size * 0.08)), joint="curve")
            x += size * 0.5
        y += size * 1.6


def notebook_pen(tex):
    s, r = Kit(47), random.Random(3)
    page = mottled((768, 1024), "#e8e5da", 2, 90, 3, 1.2)
    pen = ImageDraw.Draw(page)
    for y in range(110, 1000, 36):
        pen.line((0, y, 768, y), fill="#b4c3cd", width=2)
    _scrawl(pen, (90, 96, 700, 640), 24, r)
    pen.line((90, 700, 520, 690), fill="#27345a", width=4)
    s.looks.update({"page": drawn(page, 0.85), "cover": Look("#2f4a3c", 0.5, grit=0.2), "edge": drawn(Books.pages(None), 0.9), "wire": STEEL(), "pen": Look("#1f2a44", 0.3), "tip": STEEL()})
    with s.at(yaw=12):
        s.box((-7.4, -10.5, 0), (7.4, 10.5, 0.15), "cover", 0.05)
        s.box((-7.2, -10.3, 0.15), (7.2, 10.3, 0.95), "edge", 0, skip="-z")
        s.leaf([[(-7.2, y, 0.97), (-2, y, 0.98), (3, y, 1.0), (7.2, y, 1.05 + (0.9 if y > 9 else 0.15))] for y in (10.3, 5, -10.3)], "page", (0, 0, 1, 1), 0.03)
        for i in range(17):
            y = -9.4 + i * 1.18
            s.pipe([(-6.6, y, 1.0), (-7.0, y, 1.5), (-7.8, y, 1.35), (-8.0, y, 0.6), (-7.6, y, 0.0), (-6.9, y, 0.02)], 0.07, "wire", sides=4)
        with s.at(2.0, 1.5, 1.45, yaw=62):
            s.rod((-6.6, 0, 0), (5.6, 0, 0), 0.42, "pen", 8, 0.08)
            s.lathe((5.6, 0, 0), [(0.42, 0), (0.3, 0.5), (0.09, 1.5), (0, 1.6)], "tip", 8, "x")
            s.box((-6.4, -0.12, 0.42), (-2.6, 0.12, 0.56), "tip", 0.04)
            s.rod((-7.3, 0, 0), (-6.6, 0, 0), 0.22, "tip", 8, 0.05)
    return s.done(512)


def _letter(w, h, r, kind):
    """One loose sheet: a letter, a plan, a table, a bill."""
    out = mottled((w, h), r.choice(("#ecebe4", "#e9e6db", "#eeece6")), 2, 80, r.randrange(99), 1.2)
    pen = ImageDraw.Draw(out)
    dark = "#4a4a4e"
    if kind == "letter":
        pen.rectangle((w * 0.1, h * 0.06, w * 0.3, h * 0.075), fill="#3f5b78")
        k.lines_of_text(pen, (w * 0.1, h * 0.12, w * 0.4, h * 0.2), h / 66, dark, r)
        k.lines_of_text(pen, (w * 0.1, h * 0.28, w * 0.9, h * 0.7), h / 66, dark, r)
        _scrawl(pen, (w * 0.12, h * 0.78, w * 0.35, h * 0.79), h / 24, r)
    elif kind == "plan":
        for x0, y0, x1, y1 in ((0.12, 0.12, 0.88, 0.62), (0.12, 0.12, 0.45, 0.36), (0.45, 0.12, 0.88, 0.42), (0.12, 0.36, 0.3, 0.62)):
            pen.rectangle((w * x0, h * y0, w * x1, h * y1), outline=dark, width=5)
        pen.arc((w * 0.38, h * 0.3, w * 0.52, h * 0.42), 180, 270, fill=dark, width=2)
        k.lines_of_text(pen, (w * 0.12, h * 0.72, w * 0.6, h * 0.9), h / 70, dark, r)
    elif kind == "table":
        for i in range(13):
            y = h * (0.16 + 0.055 * i)
            pen.line((w * 0.08, y, w * 0.92, y), fill="#9a9a98", width=2)
            if i < 12:
                for x in (0.1, 0.5, 0.7, 0.83):
                    pen.rectangle((w * x, y + h * 0.02, w * (x + r.uniform(0.05, 0.3 if x < 0.2 else 0.08)), y + h * 0.032), fill=dark)
        pen.rectangle((w * 0.08, h * 0.07, w * 0.45, h * 0.09), fill="#8a3b2c")
    else:
        k.lines_of_text(pen, (w * 0.1, h * 0.08, w * 0.9, h * 0.92), h / 60, dark, r)
        pen.rectangle((w * 0.1, h * 0.3, w * 0.62, h * 0.325), fill="#e2d25a")
    return out


def papers_loose(tex):
    s, r = Kit(48), random.Random(9)
    sheet = Image.new("RGB", (2048, 724))
    for i, kind in enumerate(("letter", "plan", "table", "notes")):
        sheet.paste(_letter(512, 724, r, kind), (i * 512, 0))
    s.looks["paper"] = drawn(sheet, 0.88, depth=0.2)
    for i, (x, y, yaw, kind) in enumerate(((-6, 3, 14, 3), (9, -4, -32, 1), (-3, -7, 71, 2), (13, 9, 8, 0), (0, 2, -17, 0), (-17, -9, 40, 2))):
        a, b, c = r.uniform(0, 6), r.uniform(0.3, 1.6), r.choice((-1, 1))
        rows = []
        for j in range(5):
            v = 1 - j / 4
            rows.append([((u - 0.5) * 21, (0.5 - v) * -29.7 * -1, 0.12 + 0.11 * i + b * max(0, (u if c > 0 else 1 - u) * v - 0.45) ** 2 * 7 + 0.12 * math.sin(u * 5 + a) + 0.12) for u in (0, 0.25, 0.5, 0.75, 1)])
        with s.at(x, y, 0, yaw=yaw):
            s.leaf([[(p[0], 14.85 - 29.7 * j / 4, p[2]) for p in row] for j, row in enumerate(rows[::-1])], "paper", (kind / 4 + 0.001, 0, kind / 4 + 0.249, 1), 0.06, (0.0, 0.95, 0.02, 0.99))
    return s.done(1024)


def newspaper(tex):
    """Folded once across, read, put down askew: the inner sheets show at the edge."""
    s, r = Kit(49), random.Random(21)
    w, h = 900, 760
    out = mottled((w, h), "#d8d4c6", 3, 50, 5, 3)
    pen, ink = ImageDraw.Draw(out), "#2e2c2a"
    pen.text((w / 2, 62), "Harbour Evening Sheet", font=font("serifbold", 72), fill=ink, anchor="mm")
    pen.line((30, 112, w - 30, 112), fill=ink, width=3)
    pen.line((30, 134, w - 30, 134), fill=ink, width=2)
    k.lines_of_text(pen, (40, 116, w - 40, 134), 12, "#55524c", r)
    pen.text((34, 146), "New tram line to open", font=font("serifbold", 60), fill=ink)
    pen.text((34, 208), "after eleven years of work", font=font("serif", 44), fill=ink)
    photo_ = Image.new("L", (420, 300), 150)
    q = ImageDraw.Draw(photo_)
    for y in range(300):
        q.line((0, y, 420, y), fill=int(205 - y * 0.25))
    x = 0
    while x < 420:
        b, t = r.randint(18, 46), r.randint(60, 190)
        q.rectangle((x, t, x + b, 300), fill=r.randint(50, 115))
        for wy in range(t + 8, 290, 12):
            for wx in range(x + 4, x + b - 4, 8):
                if r.random() < 0.6:
                    q.rectangle((wx, wy, wx + 4, wy + 6), fill=r.randint(120, 200))
        x += b
    q.polygon([(0, 300), (130, 252), (300, 252), (420, 300)], fill=80)
    photo_ = photo_.filter(ImageFilter.GaussianBlur(0.8))
    out.paste(Image.merge("RGB", (photo_,) * 3), (34, 268))
    for i in range(4):
        k.lines_of_text(pen, (34 + i * 210, 582 if i < 2 else 268, 34 + i * 210 + 196, h - 18), 9, "#5c5953", r, gap=1.5)
    k.lines_of_text(pen, (474, 226, w - 34, 262), 14, "#3a3835", r)
    s.looks.update({"front": drawn(out, 0.95, depth=0.2), "edge": weighed(drawn(Books.pages(None), 0.95), 0.5)})
    with s.at(yaw=-9):
        for i, (dx, dy, t) in enumerate(((0.4, 0.3, 0.35), (-0.3, 0.1, 0.75), (0, 0, 1.15))):
            rows = [[(x, y, t + 0.5 * max(0, abs(x) - 11) / 6 * (1 if i == 2 else 0.2) * (y > 5) + (0.0 if y > -13 else -0.25)) for x in (-17.5, -9, 0, 9, 17.5)] for y in (14.5, 7, 0, -12.5, -14.5)]
            with s.at(dx, dy):
                s.leaf(rows, "front" if i == 2 else "edge", (0, 0, 1, 1), 0.36)
    return s.done(1024)


def mail_pile(tex):
    """What lay behind the door: envelopes of several kinds, one torn open."""
    s, r = Kit(50), random.Random(31)
    sheet = Image.new("RGB", (1536, 768))
    for i, (colour, window) in enumerate((("#e8e6df", True), ("#d9c49a", False), ("#eceae4", False), ("#c9b58e", False), ("#e4e2db", True), ("#b9c7cf", False))):
        c = mottled((512, 384), colour, 3, 40, i, 1.6)
        pen = ImageDraw.Draw(c)
        if window:
            pen.rounded_rectangle((60, 190, 270, 300), 12, fill="#c9ccca", outline="#a9aca8", width=2)
            k.lines_of_text(pen, (76, 208, 230, 290), 13, "#5b5b5e", r)
            pen.rectangle((40, 40, 150, 62), fill=r.choice(("#3f5b78", "#8a3b2c")))
        else:
            _scrawl(pen, (190, 200, 420, 300), 24, r)
        pen.rectangle((420, 30, 482, 106), fill=r.choice(("#7b3b34", "#34557b", "#3f6b4a")), outline="#efece4", width=6)
        for q in range(3):
            pen.arc((330 + q * 3, 24, 420 + q * 3, 114), 0, 360, fill="#5a5a60", width=2)
            pen.line((400, 50 + q * 14, 505, 44 + q * 14), fill="#5a5a60", width=2)
        pen.line((0, 1, 512, 1), fill=shade(colour, 0.85), width=3)
        sheet.paste(c, (i % 3 * 512, i // 3 * 384))
    s.looks["mail"] = drawn(sheet, 0.85)
    z = 0
    for i, (x, y, yaw, w, h) in enumerate(((0, 0, 5, 32, 23), (4, -2, -14, 22, 11), (-6, 3, 24, 23, 16.2), (3, 4, -4, 22, 11), (-3, -5, 38, 16.2, 11.4), (8, 3, 12, 22, 11), (1, 0, -22, 22, 11))):
        n = (3, 0, 1, 4, 5, 2, 0)[i]
        t = r.uniform(0.25, 0.5)
        box = (n % 3 / 3 + 0.001, 0.5 - n // 3 * 0.5 + 0.002, n % 3 / 3 + 0.332, 1 - n // 3 * 0.5 - 0.002)
        with s.at(x, y, z, yaw=yaw):
            lift = 0.6 if i == 6 else 0.1
            s.leaf([[(u * w / 2, v * h / 2, t + (lift if u > 0 and v > 0 else 0)) for u in (-1, 0, 1)] for v in (1, 0, -1)], "mail", box, t - 0.02, (box[0] + 0.01, box[1] + 0.35, box[0] + 0.05, box[1] + 0.45))
        z += t * 0.8
    return s.done(512)


# ---------------------------------------------------------------- clothes: cut flat, sewn at the rim, dropped

SHIRT = [(-26, 0), (26, 0), (25, 45), (36, 38), (43, 50), (24, 67), (9.5, 71.5), (4, 70), (0, 69.6), (-4, 70), (-9.5, 71.5), (-24, 67), (-43, 50), (-36, 38), (-25, 45)]
LONGSLEEVE = [(-29, 0), (0, -2), (29, 0), (27, 47), (54, 9), (63, 14), (25, 70), (10, 76), (0, 74.5), (-10, 76), (-25, 70), (-63, 14), (-54, 9), (-27, 47)]
HOODIE = [(-28, 0), (28, 0), (28, 41), (55, 8), (65, 14), (27, 64), (13, 69), (17, 82), (12, 94), (0, 98), (-12, 94), (-17, 82), (-13, 69), (-27, 64), (-65, 14), (-55, 8), (-28, 41)]
JEANS = [(-25, 0), (-5, 0), (-1, 76), (1, 76), (5, 0), (25, 0), (26.5, 80), (21, 104), (-21, 104), (-26.5, 80)]
COAT = [(-34, 0), (34, 0), (29, 66), (46, 26), (58, 31), (27, 97), (11, 103), (0, 101.5), (-11, 103), (-27, 97), (-58, 31), (-46, 26), (-29, 66)]
SOCK = [(-4.5, 0), (4.5, 0), (5, 20), (5.6, 25), (17, 30), (19, 35), (16, 39), (6, 39), (-2, 37), (-5.5, 31), (-5, 22)]


class Tailor:
    """The drawing of a flat garment: its front on the left half, its back on the right half, lengths in cm of the cut."""

    def __init__(self, outline, fabric, cm, colour=None, dots=12, strength=1.0):
        xs, ys = [p[0] for p in outline], [p[1] for p in outline]
        self.x0, self.x1, self.y0, self.y1, self.dots, self.outline = min(xs), max(xs), min(ys), max(ys), dots, outline
        self.wide = round((self.x1 - self.x0) * dots)
        self.picture = k.cloth(fabric, cm, (2 * (self.x1 - self.x0), self.y1 - self.y0), dots, colour, strength).convert("RGB")
        self.fresh()

    def fresh(self):
        self.pen = ImageDraw.Draw(self.picture, "RGBA")

    def at(self, x, y, back=False):
        return ((self.x1 - x if back else x - self.x0) * self.dots + (self.wide if back else 0), (self.y1 - y) * self.dots)

    def line(self, points, fill=(0, 0, 0, 90), wide=0.25, back=(False, True), smooth=0):
        points = [(p.x, p.y) for p in k.curve([(*p, 0) for p in points], 6)] if smooth else points
        for b in back if isinstance(back, tuple) else (back,):
            self.pen.line([self.at(*p, b) for p in points], fill=fill, width=max(1, round(wide * self.dots)), joint="curve")

    def stitch(self, points, fill=(255, 255, 255, 120), wide=0.09, back=(False, True), step=0.32, smooth=0):
        points = [(p.x, p.y) for p in k.curve([(*p, 0) for p in points], 6)] if smooth else points
        for b in back if isinstance(back, tuple) else (back,):
            for (ax, ay), (bx, by) in zip(points, points[1:]):
                n = max(1, int(math.dist((ax, ay), (bx, by)) / step))
                for i in range(n):
                    t0, t1 = i / n, (i + 0.62) / n
                    self.pen.line([self.at(ax + (bx - ax) * t0, ay + (by - ay) * t0, b), self.at(ax + (bx - ax) * t1, ay + (by - ay) * t1, b)], fill=fill, width=max(1, round(wide * self.dots)))

    def seam(self, points, back=(False, True), smooth=0, light=False, off=0.6):
        """Two layers of cloth meet: a dark groove and a raised, lighter edge beside it."""
        self.line(points, (0, 0, 0, 105), 0.22, back, smooth)
        self.line([(x, y + 0.28) for x, y in points], (255, 255, 255, 34), 0.3, back, smooth)
        self.stitch([(x, y - off) for x, y in points], (255, 255, 255, 80) if light else (0, 0, 0, 70), 0.08, back, smooth=smooth)

    def area(self, points, fill, back=False):
        self.pen.polygon([self.at(*p, back) for p in points], fill=fill)

    def button(self, x, y, colour="#e6e0d2", r=0.55, back=False):
        px, py = self.at(x, y, back)
        q = r * self.dots
        self.pen.ellipse((px - q - 1, py - q + 1, px + q + 1, py + q + 3), fill=(0, 0, 0, 90))
        self.pen.ellipse((px - q, py - q, px + q, py + q), fill=colour)
        for dx, dy in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
            self.pen.point((px + dx * q * 0.3, py + dy * q * 0.3), fill="#4a4640")

    def stripes(self, every, wide, fill, across=False, back=(False, True)):
        span = (self.y0, self.y1) if across else (self.x0, self.x1)
        for b in back:
            v = span[0]
            while v < span[1]:
                a, c = (self.at(self.x0, v, b), self.at(self.x1, v + wide, b)) if across else (self.at(v, self.y1, b), self.at(v + wide, self.y0, b))
                self.pen.rectangle((min(a[0], c[0]), min(a[1], c[1]), max(a[0], c[0]), max(a[1], c[1])), fill=fill)
                v += every

    def look(self, rough=0.92, **more):
        return drawn(self.picture, rough, depth=more.pop("depth", 0.55), **more)


def cut_tshirt(tex, colour="#b9c0c4", stripe=None, dots=11):
    t = Tailor(SHIRT, tex["jersey"], 26, colour, dots, 1.0)
    if stripe:
        t.stripes(3.6, 1.7, stripe, across=True)
    for side in (-1, 1):
        t.seam([(side * 25, 45), (side * 21.5, 55), (side * 24, 67)], smooth=1)
        t.seam([(side * 36, 40.2), (side * 42, 52)])
    t.seam([(-26, 2.2), (26, 2.2)])
    dark = (18, 18, 20, 150)
    t.area([(-9.5, 71.5), (-7, 65.5), (0, 62.6), (7, 65.5), (9.5, 71.5), (4, 70), (0, 69.6), (-4, 70)], dark)  # one looks into the neck
    t.line([(-9.6, 71.3), (-7.6, 65.2), (0, 61.8), (7.6, 65.2), (9.6, 71.3)], (255, 255, 255, 26), 1.7, False, 1)
    t.line([(-10.3, 70.8), (-8.3, 64.5), (0, 60.9), (8.3, 64.5), (10.3, 70.8)], (0, 0, 0, 90), 0.2, False, 1)
    t.line([(-9.5, 69.8), (0, 67.8), (9.5, 69.8)], (0, 0, 0, 90), 0.2, True, 1)
    return t


def cut_shirt(tex, colour="#c9d3dc", lines=((2.4, 0.5, (52, 84, 128, 120)),), check=False, dots=10):
    t = Tailor(LONGSLEEVE, tex["poplin"], 28, colour, dots, 0.7)
    for every, wide, fill in lines:
        t.stripes(every, wide, fill)
        if check:
            t.stripes(every, wide, fill, across=True)
    for side in (-1, 1):
        t.seam([(side * 27, 47), (side * 22.5, 58), (side * 25, 70)], smooth=1)
        t.seam([(side * 52, 13.5), (side * 60.5, 18.5)])  # cuffs
        t.button(side * 57, 13.2)
    t.seam([(-29, 1), (0, -1), (29, 1)])
    t.area([(-1.7, 74), (1.7, 74), (1.7, -2), (-1.7, -2)], (255, 255, 255, 26))
    for x in (-1.7, 1.7):
        t.line([(x, 72), (x, -2)], (0, 0, 0, 70), 0.14, False)
    for i in range(7):
        t.button(0, 66 - i * 9.6)
    t.area([(-10, 76), (-1.5, 67), (0, 74.5)], (255, 255, 255, 30))
    t.area([(-5.5, 74.8), (0, 69.2), (5.5, 74.8), (0, 74.5)], (12, 14, 18, 150))
    for side in (-1, 1):  # the collar's two points
        t.line([(side * 10, 75.6), (side * 9.5, 65), (side * 1.2, 69.6), (side * 4.6, 74.8)], (0, 0, 0, 110), 0.22, False)
    t.line([(7, 56), (17, 56), (17, 46), (12, 43.6), (7, 46), (7, 56)], (0, 0, 0, 80), 0.16, False)
    t.line([(-24, 61.5), (24, 61.5)], (0, 0, 0, 90), 0.2, True)
    t.line([(-10, 71.6), (0, 70), (10, 71.6)], (0, 0, 0, 110), 0.22, True, 1)
    return t


def cut_jeans(tex, colour="#3f5874", dots=11):
    t = Tailor(JEANS, tex["denim"], 24, colour, dots, 1.25)
    gold = (196, 142, 74, 215)
    # Where the thighs and the seat rub, the blue is gone.
    glow = Image.new("L", t.picture.size, 0)
    pen = ImageDraw.Draw(glow)
    for x, y, a, b, back, v in ((-13.5, 58, 6.5, 24, False, 88), (13.5, 58, 6.5, 24, False, 88), (-13, 30, 6, 9, False, 60), (13, 30, 6, 9, False, 60), (-12, 82, 8, 9, True, 80), (12, 82, 8, 9, True, 80)):
        px, py = t.at(x, y, back)
        pen.ellipse((px - a * dots, py - b * dots, px + a * dots, py + b * dots), fill=v)
    glow = glow.filter(ImageFilter.GaussianBlur(3.4 * dots))
    t.picture = Image.composite(Image.new("RGB", t.picture.size, "#a9bccb"), t.picture, glow)
    t.fresh()
    for b in (False, True):
        t.seam([(-21.4, 100), (21.4, 100)], b, light=True)
        for side in (-1, 1):
            t.stitch([(side * 5.6, 1.6), (side * 24.6, 1.6)], gold, 0.12, b)
            t.seam([(side * 3, 0), (side * 0.6, 75)], b)
        t.stitch([(0.7, 74), (0, 100)] if b else [(-3.8, 99), (-3.8, 88), (0, 82)], gold, 0.13, b, smooth=1)
        t.line([(0, 75), (0, 104)], (0, 0, 0, 120), 0.24, b)
        for x in ((-15, -6, 6, 15) if not b else (-17, 0, 17)):  # loops
            t.area([(x - 0.7, 104), (x + 0.7, 104), (x + 0.7, 98.8), (x - 0.7, 98.8)], (30, 44, 64, 210), b)
            t.stitch([(x - 0.4, 103.8), (x - 0.4, 99)], gold, 0.1, b)
    for side in (-1, 1):  # pockets
        t.line([(side * 9, 100), (side * 11.5, 93), (side * 23.6, 89)], (0, 0, 0, 130), 0.26, False, 1)
        t.stitch([(side * 9.8, 100), (side * 12.4, 93.8), (side * 23.4, 90)], gold, 0.13, False, smooth=1)
        p = [(side * 6, 90), (side * 19, 91), (side * 18.6, 76), (side * 12.4, 73), (side * 6.4, 75.4), (side * 6, 90)]
        t.line(p, (0, 0, 0, 120), 0.24, True)
        t.stitch([(12.4 * side + (x - 12.4 * side) * 0.93, 82 + (y - 82) * 0.93) for x, y in p], gold, 0.13, True)
    t.button(0.9, 102, "#b08a52", 0.8)
    t.area([(9, 103.6), (15, 103.6), (15, 99.4), (9, 99.4)], (139, 98, 60, 255), True)  # a leather patch without a name
    return t


def cut_hoodie(tex, colour="#6f7478", dots=10):
    t = Tailor(HOODIE, tex["fleece"], 27, colour, dots, 1.0)
    for side in (-1, 1):
        t.seam([(side * 28, 41), (side * 23, 54), (side * 27, 64)], smooth=1)
        t.seam([(side * 52.5, 13), (side * 62.5, 19)])
    t.seam([(-28, 5.5), (28, 5.5)])
    for i in range(110):
        x = -28 + i * 0.51
        t.line([(x, 5.2), (x, 0)], (0, 0, 0, 44), 0.12)
    t.line([(-15, 8), (-19, 14), (-13, 27), (13, 27), (19, 14), (15, 8)], (0, 0, 0, 125), 0.26, False)
    t.stitch([(-13.6, 26.2), (13.6, 26.2)], back=False)
    t.area([(-7.5, 70), (-9.5, 80), (-6, 89), (0, 91.5), (6, 89), (9.5, 80), (7.5, 70), (0, 65)], (14, 15, 17, 190))
    t.line([(-7.5, 70), (-9.8, 80), (-6.2, 89.4), (0, 92), (6.2, 89.4), (9.8, 80), (7.5, 70), (0, 64.6), (-7.5, 70)], (0, 0, 0, 120), 0.3, False, 1)
    for side in (-1, 1):
        t.line([(side * 3.4, 67), (side * 4.2, 58), (side * 3.5, 49)], (226, 224, 216, 255), 0.55, False, 1)
    t.line([(-13, 69), (0, 66), (13, 69)], (0, 0, 0, 110), 0.24, True, 1)
    return t


def cut_coat(tex, colour="#3a3f49", fabric="herringbone", dots=9):
    t = Tailor(COAT, tex[fabric], 27, colour, dots, 1.1)
    for side in (-1, 1):
        t.seam([(side * 29, 66), (side * 24, 82), (side * 27, 97)], smooth=1)
        t.seam([(side * 48, 31), (side * 56, 34.5)])
        t.line([(side * 11, 46), (side * 24, 44)], (0, 0, 0, 150), 0.5, False)
        t.line([(side * 11, 44.4), (side * 24, 42.4)], (0, 0, 0, 90), 0.2, False)
        t.line([(side * 11, 102.6), (side * 15, 88), (side * 10, 84), (side * 2, 70)], (0, 0, 0, 140), 0.26, False)  # lapels
        t.line([(side * 9.6, 86), (side * 14.4, 89)], (0, 0, 0, 120), 0.24, False)
        t.area([(side * 11, 102.6), (side * 15, 88), (side * 10, 84), (side * 2, 70), (side * 4, 101)], (255, 255, 255, 14))
    t.area([(-5, 102.2), (0, 72), (5, 102.2), (0, 101.5)], (10, 10, 13, 200))
    t.line([(2, 70), (2.6, 0)], (0, 0, 0, 150), 0.32, False)
    for y in (62, 50, 38, 26):
        t.button(-1.6, y, "#24211f", 1.0)
    t.line([(0, 98), (0, 0)], (0, 0, 0, 90), 0.2, True)
    t.line([(0, 34), (0, 0)], (0, 0, 0, 150), 0.4, True)
    t.line([(-12, 99), (0, 95.5), (12, 99)], (0, 0, 0, 120), 0.26, True, 1)
    t.seam([(-33.5, 3), (33.5, 3)])
    return t


def _let_go(o, stuff, hold, reach=3.5, above=2.0, hang=20, frames=200, before=(), at=(0, 0), top=0.0, apart=0.45, air=0.6):
    """Holds a garment at a point for a moment, so that gravity makes its folds, and lets it go: it lies as things lie."""
    zs = [v.co.z for v in o.data.vertices]
    k.shift(o, z=top + above - min(zs) * 100)
    hx, hz = hold(o)
    k.fall([o], hang, stuff, floor=False, pins=[lambda x, y, z: math.hypot(x - hx, z - hz) < reach], apart=apart, keep=True)
    zs = [v.co.z for v in o.data.vertices]
    k.shift(o, x=at[0] - hx, y=at[1], z=top + above - min(zs) * 100)
    k.fall([o], frames, stuff, solids=before, apart=apart, keep=True, limp=0.12, air=air)
    return o


def _highest(o):
    v = max(o.data.vertices, key=lambda v: v.co.z)
    return v.co.x * 100, v.co.z * 100


def _drop(s, name, outline, look, tris, stuff, roll=25, yaw=0, step=2.4, thick=0.0, **more):
    """One garment that somebody held by its uppermost point and let go."""
    o = k.garment(outline, step, 0.6, 1.0)
    k.shift(o, roll=roll, crumple=1.6, seed=int(abs(roll)) + 1, scale=18)
    _let_go(o, stuff, _highest, **more)
    k.shift(o, yaw=yaw)
    s.looks[name] = look
    s.take(k.lighten(o, tris, thick=thick), name)
    return o


def shirt_dropped(tex):
    s = Kit(61)
    _drop(s, "shirt", LONGSLEEVE, cut_shirt(tex).look(), 1300, "cotton", roll=28, yaw=25)
    return s.done(1024)


def jeans_dropped(tex):
    """Stepped out of: the waist lies on the legs."""
    s = Kit(62)
    _drop(s, "jeans", JEANS, cut_jeans(tex).look(0.88), 1300, "denim", roll=-14, yaw=-30, step=2.6, reach=7, frames=110, air=1.5)
    return s.done(1024)


def hoodie_floor(tex):
    s = Kit(63)
    _drop(s, "hoodie", HOODIE, cut_hoodie(tex).look(0.95), 1300, "wool", roll=12, yaw=60, step=2.7)
    return s.done(1024)


def _towel(tex, w, h, colour, band, dots=9):
    out = k.cloth(tex["terry"], 30, (w, h), dots, colour, 1.3)
    pen = ImageDraw.Draw(out, "RGBA")
    for y in (6, h - 9):
        pen.rectangle((0, y * dots, w * dots, (y + 3) * dots), fill=band)
        for q in (0, 3):
            pen.line((0, (y + q) * dots, w * dots, (y + q) * dots), fill=(0, 0, 0, 60), width=3)
    pen.rectangle((0, 0, w * dots - 1, h * dots - 1), outline=(0, 0, 0, 60), width=4)
    return drawn(out, 0.97, depth=0.55)


def towel_dropped(tex):
    s = Kit(64)
    o = k.garment([(-25, 0), (25, 0), (25, 95), (-25, 95)], 2.6, single=True)
    k.shift(o, roll=17, crumple=1.5, seed=3, scale=18)
    _let_go(o, "terry", _highest, reach=5, apart=1.0, frames=120)
    s.looks["towel"] = _towel(tex, 50, 95, "#cfd6d4", (120, 150, 156, 150))
    s.take(k.lighten(o, 3000, thick=0.5), "towel")
    return s.done(512)


def _sock_look(tex, colour, heel):
    t = Tailor(SOCK, tex["jersey"], 18, colour, 22, 1.0)
    for b in (False, True):
        t.area([(-6, 21), (-6, 34), (1, 30), (0, 22)], heel, b)
        t.area([(12, 28), (20, 32), (20, 40), (12, 40)], heel, b)
        for i in range(24):
            t.line([(-4.5 + i * 0.4, 0), (-4.5 + i * 0.4, 5)], (0, 0, 0, 46), 0.1, b)
        t.line([(-5, 5), (5, 5)], (0, 0, 0, 60), 0.14, b)
    return t.look(0.95)


def socks_pair(tex):
    """One lies flat, the other was pulled off inside out and has rolled up."""
    s = Kit(65)
    for i, place in enumerate((dict(x=-9, y=14, z=2.5, yaw=16, pitch=88, crumple=1.4, seed=1, scale=5), dict(x=12, y=4, z=3, yaw=150, pitch=74, roll=-30, crumple=2.5, seed=4, scale=5))):
        o = k.garment(SOCK, 1.3, 0.7)
        k.fall([k.shift(o, **place)], 40, "jersey", apart=0.35)
        s.looks[f"sock{i}"] = _sock_look(tex, "#4d5563" if i == 0 else "#485060", "#7d8592")
        s.take(k.lighten(o, 360), f"sock{i}")
    return s.done(512)


def clothes_heap(tex):
    """Three things that somebody pulled out of a wardrobe at once."""
    s = Kit(66)
    cuts = [("jeans", JEANS, cut_jeans(tex, dots=8).look(0.88), "denim", 20, (-9, 4), 0), ("tee", SHIRT, cut_tshirt(tex, "#b9a184", (238, 232, 220, 235), 8).look(), "jersey", -35, (10, -4), 12),
            ("shirt", LONGSLEEVE, cut_shirt(tex, "#d8dcd6", ((3.2, 0.35, (150, 60, 50, 150)), (6.4, 0.9, (40, 70, 70, 80))), True, 8).look(), "cotton", 40, (-2, -6), 20)]
    before = []
    for name, outline, look, stuff, roll, at, top in cuts:
        o = k.garment(outline, 3.0, 0.6, 1.0)
        k.shift(o, roll=roll, crumple=1.6, seed=roll + 40, scale=18)
        _let_go(o, stuff, _highest, before=before, at=at, top=top, apart=0.5)
        s.looks[name] = look
        before.append(o)
    for o, (name, *_), tris in zip(before, cuts, (900, 800, 1000)):
        o.modifiers.clear()
        s.take(k.lighten(o, tris), name)
    return s.done(1024)


def _hook(s, out=5.5):
    """A plain steel peg with a round plate on the wall; things hang from the origin."""
    s.looks["steel"] = STEEL()
    s.lathe((0, -2.6, 0.4), [(0, 0), (2.4, 0), (2.4, 0.35), (1.9, 0.6), (0, 0.6)], "steel", 16, "y")
    s.pipe([(0, -2.2, 0.4), (0, -0.4, -0.6), (0, 1.2, -0.6), (0, out - 2.6, 1.6)], [0.55, 0.55, 0.55, 0.7], "steel", 8)


def _hung(s, name, outline, look, tris, stuff, seed, puff=2.6, frames=75, step=3.0, neck=2.4, **more):
    """A coat on a hook by its loop, the wall behind it. The hook is the origin, the wall is at y = -2.6."""
    top = max(y for _, y in outline)
    o = k.garment(outline, step, 0.8, puff)
    k.shift(o, y=3.2, z=-top + 2.5, crumple=2.5, seed=seed, scale=14)
    k.fall([o], frames, stuff, floor=False, walls=[((-90, -22, -160), (90, -2.6, 60))], pins=[lambda x, y, z: abs(x) < neck and z > -1.4], apart=0.6, **more)
    s.looks[name] = look
    s.take(k.lighten(o, tris), name)


def coat_hook(tex):
    s = Kit(67)
    _hook(s)
    _hung(s, "coat", COAT, cut_coat(tex, "#454a55").look(0.95), 1700, "wool", 4)
    return s.done(1024)


def coat_hook_b(tex):
    """A light raincoat, with a scarf's end still in its sleeve."""
    s = Kit(68)
    _hook(s)
    _hung(s, "coat", COAT, cut_coat(tex, "#b59a6c", "poplin").look(0.8), 1700, "cotton", 9, puff=2.0)
    return s.done(1024)


def jacket_chair(tex):
    """Thrown over the back of a chair. The origin is the middle of the back's upper edge, which is 3 cm thick."""
    s = Kit(69)
    o = k.garment(LONGSLEEVE, 3.0, 0.8, 1.2)
    k.shift(o, y=34, z=2.2, pitch=90, crumple=1.5, seed=6, scale=16)
    k.fall([o], 70, "denim", floor=False, walls=[((-21, -1.5, -60), (21, 1.5, 0))], pins=[lambda x, y, z: abs(y) < 1.6 and abs(x) < 17], apart=0.6)
    look = cut_shirt({"poplin": tex["denim"]}, "#566673", (), dots=10)
    s.looks["jacket"] = look.look(0.9)
    s.take(k.lighten(o, 1700), "jacket")
    return s.done(1024)


def scarf_hook(tex):
    s = Kit(70)
    _hook(s)
    o = k.garment([(-82, -12), (82, -12), (82, 12), (-82, 12)], 2.6, single=True)
    k.shift(o, y=1.4, z=1.6, pitch=90, crumple=1.2, seed=2)
    k.fall([o], 80, "wool", floor=False, walls=[((-90, -22, -160), (90, -2.6, 60))], pins=[lambda x, y, z: abs(x) < 2.2 and abs(y - 1.4) < 3.5], apart=0.6)
    out = k.cloth(tex["boucle"], 30, (164, 24), 9, "#8a5a48", 0.55)
    pen = ImageDraw.Draw(out, "RGBA")
    for x in (6, 10, 14, 146, 150, 154):
        pen.rectangle((x * 9, 0, (x + 2) * 9, 24 * 9), fill=(232, 224, 208, 200))
    s.looks["scarf"] = drawn(out, 0.97, depth=0.5)
    s.take(k.lighten(o, 1100, thick=0.6), "scarf")
    return s.done(512)


def clothes_hangers(tex):
    """Seven things on hangers, as a wardrobe has them. The origin is the rail, in the middle of the row, which runs along x."""
    s, r = Kit(71), random.Random(4)
    s.looks.update({"wood": Look("#a9845a", 0.45, grit=0.1), "steel": STEEL()})
    kinds = []
    for name, outline, stuff, cut, seed in (("a", LONGSLEEVE, "cotton", cut_shirt(tex, "#d9dbd8", (), dots=7), 1), ("b", COAT, "wool", cut_coat(tex, "#c4c4c4", dots=6), 2)):
        top = max(y for _, y in outline)
        o = k.garment(outline, 3.4, 0.8, 2.6)
        k.shift(o, z=-top - 5.0, crumple=2.0, seed=seed, scale=15)
        half = 21 if name == "a" else 23
        k.fall([o], 55, stuff, floor=False, pins=[lambda x, y, z, half=half: abs(x) < half and z > -6.6 - abs(x) * 0.36 and abs(y) < 5], apart=0.6)
        s.looks[name] = cut.look()
        kinds.append((name, k.lighten(o, 420 if name == "a" else 520)))
    tones = [(0.62, 0.70, 0.80), (1, 0.98, 0.94), (0.16, 0.19, 0.27), (0.62, 0.24, 0.20), (0.9, 0.86, 0.76), (0.28, 0.33, 0.28), (0.45, 0.44, 0.46)]
    dense = k.DENSE[:]
    k.DENSE.clear()
    for i, tone in enumerate(tones):
        name, light = kinds[1 if i in (2, 5) else 0]
        with s.at(-21 + i * 7.0 + r.uniform(-0.8, 0.8), 0, 0, yaw=90 + r.uniform(-9, 9), mirror=i % 2 == 1):
            o = light.copy()
            o.data = light.data.copy()
            bpy.context.scene.collection.objects.link(o)
            s.take(o, name, tone)
            s.pipe([(0, 0, -4.4), (0, 0, -1.6), (0.9, 0, -0.7), (1.6, 0, 0.6), (1.1, 0, 1.7), (0, 0, 2.0), (-1.1, 0, 1.6), (-1.5, 0, 0.8)], 0.16, "steel", sides=5)
            s.pipe([(-20, 0, -11.6), (-9, 0, -7.0), (0, 0, -4.6), (9, 0, -7.0), (20, 0, -11.6)], [0.8, 1.0, 1.1, 1.0, 0.8], "wood", sides=5)
    for o in dense + [light for _, light in kinds]:
        bpy.data.objects.remove(o)
    return s.done(1024)


# ---------------------------------------------------------------- shoes, hats, bags: scans that keep their own pictures


def _skin(s, path, heal=(), cover=(), grey=False, side=512, tint=None, rough=0.6, node="Skin"):
    """The colour picture of a scan as the only one of a slot, without its marks."""
    folder = path.parent
    import decor

    look = next(look for look in decor.read_materials(path).values() if look["color"] is not None)
    picture = decor.opened(look["color"]).convert("RGB")
    if heal:
        picture = k.healed(picture, heal)
    for outline, (dx, dy) in cover:  # a mark that is too near a seam to heal: cloth from beside it is laid over it
        w, h = picture.size
        mask = Image.new("L", picture.size)
        ImageDraw.Draw(mask).polygon([(x * w, y * h) for x, y in outline], fill=255)
        from PIL import ImageChops, ImageFilter
        picture = Image.composite(ImageChops.offset(picture, round(-dx * w), round(-dy * h)), picture, mask.filter(ImageFilter.GaussianBlur(w / 340)))
    if grey:
        picture = Image.merge("RGB", (picture.convert("L"),) * 3)
    if tint:
        picture = Image.fromarray((np.asarray(picture, np.float32) * np.array(tint, np.float32)).clip(0, 255).astype(np.uint8))
    s.pictures[node] = {"color": picture.resize((side, side), Image.LANCZOS), "orm": Image.new("RGB", (32, 32), (255, round(255 * rough), 0))}


def _copies(tex, places, tris, size=None, tilt=None, **skin):
    """The same scan once for each place: dict(x, y, z, yaw, pitch, roll, mirror). A right shoe mirrored is a left one."""
    s = Kit(2)
    for i, place in enumerate(places):
        with s.at(**place):
            s.scan(tex["scan"], tris, "scan", size=size, node="Skin", tilt=tilt)
    _skin(s, tex["scan"], **skin)
    return s.done()


def shoes_men(tex):
    return _copies(tex, (dict(x=-8, y=2, yaw=8), dict(x=8, y=-3, yaw=-13, mirror=True)), 700, heal=((0.655, 0.725, 0.72, 0.80), (0.49, 0.48, 0.63, 0.61), (0.29, 0.85, 0.41, 0.95)), rough=0.5)


def shoes_women(tex):
    """Heels, kicked off: one stands, the other has fallen over."""
    return _copies(tex, (dict(x=-9, y=3, yaw=24), dict(x=9, y=-2, z=3.9, yaw=-60, roll=86, mirror=True)), 620, heal=((0.43, 0.77, 0.58, 0.87), (0.36, 0.5, 0.47, 0.58), (0.16, 0.67, 0.28, 0.725)), rough=0.8)


def shoes_sport(tex):
    return _copies(tex, (dict(x=-8, y=0, yaw=-7), dict(x=7, y=5, yaw=19, mirror=True)), 620, heal=((0.735, 0.845, 0.83, 0.965), (0.54, 0.72, 0.67, 0.83), (0.15, 0.83, 0.24, 0.92), (0.64, 0.53, 0.80, 0.64)), rough=0.6)


def boots_winter(tex):
    return _copies(tex, (dict(x=-9, y=1, yaw=5), dict(x=8, y=-2, yaw=-10, mirror=True)), 700, rough=0.55)


def boots_fur(tex):
    """Lined boots; one has tipped onto its side."""
    return _copies(tex, (dict(x=-11, y=0, yaw=12), dict(x=16, y=4, z=5.4, yaw=-35, roll=88, mirror=True)), 700, heal=((0.50, 0.33, 0.60, 0.41),), rough=0.9)


def shoes_child(tex):
    return _copies(tex, (dict(x=-6, y=0, yaw=15), dict(x=6, y=3, yaw=-22, mirror=True)), 600, size=17.0, heal=((0.49, 0.18, 0.59, 0.235), (0.36, 0.42, 0.46, 0.5), (0.19, 0.56, 0.31, 0.66), (0.07, 0.095, 0.21, 0.175), (0.77, 0.91, 0.84, 0.955)), rough=0.8)


def shoe_lost(tex):
    return _copies(tex, (dict(z=3.9, yaw=35, roll=84),), 700, heal=((0.12, 0.33, 0.24, 0.43), (0.19, 0.59, 0.31, 0.7), (0.35, 0.52, 0.47, 0.585)), rough=0.7)


def slippers(tex):
    return _copies(tex, (dict(x=-7, y=0, yaw=-4), dict(x=8, y=-4, yaw=26, mirror=True)), 620, heal=((0.28, 0.59, 0.47, 0.73), (0.11, 0.80, 0.18, 0.88), (0.43, 0.46, 0.5, 0.53)), rough=0.9)


def boots_women(tex):
    return _copies(tex, (dict(x=-7, y=0, yaw=10), dict(x=7, y=-5, yaw=-6, mirror=True)), 700, rough=0.85)


def backpack(tex):
    return _copies(tex, (dict(yaw=0),), 1500, heal=((0.335, 0.735, 0.405, 0.785),), cover=(([(0.525, 0.325), (0.575, 0.296), (0.622, 0.318), (0.618, 0.345), (0.572, 0.402), (0.530, 0.385)], (0.075, 0.085)),), side=1024, rough=0.85)


def backpack_child(tex):
    return _copies(tex, (dict(yaw=0),), 1300, heal=((0.19, 0.17, 0.26, 0.24),), rough=0.8)


def headphones(tex):
    return _copies(tex, (dict(),), 1400, grey=True, heal=((0.53, 0.81, 0.68, 0.9), (0.38, 0.65, 0.43, 0.705), (0.775, 0.725, 0.825, 0.785)), rough=0.5, tilt=("x", 90))


def alarm_clock(tex):
    return _copies(tex, (dict(),), 1000, heal=((0.40, 0.612, 0.535, 0.66),), rough=0.4)


def toy_cars(tex):
    return _copies(tex, (dict(),), 1100, heal=((0.11, 0.41, 0.19, 0.55), (0.40, 0.79, 0.53, 0.93), (0.52, 0.49, 0.59, 0.59)), rough=0.35)


def toy_train(tex):
    return _copies(tex, (dict(),), 1500, heal=((0.085, 0.575, 0.135, 0.635), (0.315, 0.81, 0.365, 0.87)), rough=0.4)


# Our own bags.


def _leather(colour, rough=0.45):
    return Look(colour, rough, grit=0.7, grit_size=0.22, vary=0.1, dirt=0.35, wear=0.25, wear_colour=shade(colour, 1.5), wear_rough=0.5)


def _puffed(s, w, d, h, material, top=0.82, belly=1.05, soft=2.6, n=20, **more):
    """A soft bag: rounded in plan, wider in its lower third, its top pressed together."""
    rows = []
    for z, kx, ky in ((0, 0.93, 0.86), (0.6, 0.98, 0.95), (h * 0.12, 1.0, 1.0), (h * 0.35, belly, belly * 1.02), (h * 0.65, 0.97, 0.86), (h * 0.88, 0.92, 0.6), (h, top + 0.06, 0.34), (h + 0.05, top, 0.12)):
        ring = [(x * kx, y * ky, z) for x, y in k.rounded(-w / 2, -d / 2, w / 2, d / 2, min(d * 0.42, soft * 2), n // 4 - 1)]
        rows.append(ring + ring[:1])
    s.grid(rows, material, **more)


def handbag(tex):
    """A plain bag of good leather, two handles, one fallen to the side."""
    s = Kit(81)
    s.looks.update({"skin": _leather("#6b3a26", 0.42), "dark": _leather("#4c281b", 0.5), "gold": Look("#b59355", 0.25, 1.0, dirt=0.2), "in": Look("#241a16", 0.9)})
    _puffed(s, 34, 13, 23, "skin", top=0.95)
    s.box((-16, -0.8, 21.6), (16, 0.8, 23.4), "dark", 0.4, 2)
    s.box((-15.4, -0.25, 23.3), (15.4, 0.25, 23.7), "gold", 0.1)
    for side in (-1, 1):
        for x in (-8.5, 8.5):
            s.box((x - 1.2, side * 3.4 - 0.2, 13.5), (x + 1.2, side * 3.4 + 0.2, 20.5), "dark", 0.15, turn=("x", side * 13, (x, side * 3.4, 17)))
            s.lathe((x, side * 2.6, 21.0), [(0.95, -0.14), (1.25, -0.14), (1.25, 0.14), (0.95, 0.14), (0.95, -0.14)], "gold", 14, "y")
        fall = 1.0 if side > 0 else 0.25  # the front handle has dropped forward
        s.tube([(-8.5, side * 2.6, 21.5), (-7.8, side * (2.8 + 5 * fall), 27 - 6 * fall), (-3.5, side * (3 + 9.5 * fall), 34 - 17 * fall), (3.5, side * (3 + 9.5 * fall), 34 - 17 * fall), (7.8, side * (2.8 + 5 * fall), 27 - 6 * fall), (8.5, side * 2.6, 21.5)], 0.62, "dark", 7, steps=4)
    s.box((-2.2, 6.6, 9), (2.2, 7.1, 12), "gold", 0.4, 2)
    s.tube([(14, 3.5, 21), (15.5, 5.5, 18), (15.8, 6.2, 14), (15.5, 6.4, 12)], 0.18, "dark", 5, steps=3)
    s.box((14.3, 6.1, 7.5), (16.7, 6.6, 12), "dark", 0.3, 2)
    return s.done(512)


def shopping_bag(tex):
    """Brown paper with string handles; a leek and a loaf look out of it."""
    s = Kit(82)
    paper = mottled((1024, 512), "#b98f62", 7, 90, 2, 4)
    pen = ImageDraw.Draw(paper, "RGBA")
    r = random.Random(3)
    for i in range(26):  # creases
        x, y = r.uniform(0, 1024), r.uniform(0, 512)
        a, n = r.uniform(0, 3.1), r.uniform(40, 170)
        pen.line((x, y, x + math.cos(a) * n, y + math.sin(a) * n), fill=(70, 45, 20, 46), width=3)
        pen.line((x + 2, y + 3, x + math.cos(a) * n + 2, y + math.sin(a) * n + 3), fill=(255, 232, 200, 50), width=2)
    for x in (0, 256, 512, 768):
        pen.line((x + 130, 0, x + 130, 512), fill=(70, 45, 20, 34), width=3)
    s.looks.update({"paper": drawn(paper, 0.9, depth=0.6), "string": Look("#d6c9ae", 0.9), "crust": Look("#b87a3c", 0.7, grit=1.2, grit_size=0.7, vary=0.3), "leek": Look("#6f8c4c", 0.5, vary=0.3), "leekw": Look("#dcdcc0", 0.5, vary=0.1)})
    w, d, h = 28, 15, 33
    ring = lambda z, kx, ky, dents: [(x * kx + dents * math.sin(i * 2.7 + z), y * ky + dents * math.cos(i * 1.9 + z * 0.7), z) for i, (x, y) in enumerate([(-w / 2, d / 2), (-w / 4, d / 2), (0, d / 2), (w / 4, d / 2), (w / 2, d / 2), (w / 2, 0), (w / 2, -d / 2), (w / 4, -d / 2), (0, -d / 2), (-w / 4, -d / 2), (-w / 2, -d / 2), (-w / 2, 0), (-w / 2, d / 2)])]
    levels = [(0, 1, 1, 0), (6, 1.0, 1.02, 0.25), (13, 1.03, 1.06, 0.4), (20, 1.0, 1.04, 0.5), (27, 0.98, 0.96, 0.6), (h, 0.96, 0.92, 0.7)]
    outer = [ring(z, a, b, c)[:-1] + [ring(z, a, b, c)[0]] for z, a, b, c in levels]
    inner = [[(x * 0.975, y * 0.95, z) for x, y, z in row] for row in outer[1:]]
    around = np.cumsum([0] + [math.dist(a[:2], b[:2]) for a, b in zip(outer[0], outer[0][1:])])
    for rows, flip in ((outer, False), (inner, True)):
        points = [p for row in rows for p in row]
        faces, uvs = [], []
        for j in range(len(rows) - 1):
            for i in range(12):
                quad = [(j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i)]
                faces.append([a * 13 + b for a, b in (quad[::-1] if flip else quad)][::-1])
                uvs.append([(around[b] / around[-1], rows[a][0][2] / h) for a, b in (quad[::-1] if flip else quad)][::-1])
        s.mesh(points, faces, uvs, "paper", outward=False, tint=(0.72,) * 3 if flip else (1, 1, 1))
    points = outer[-1][:-1] + inner[-1][:-1]
    s.mesh(points, [(i, 12 + i, 12 + (i + 1) % 12, (i + 1) % 12) for i in range(12)], [[(0, 0), (0.01, 0), (0.01, 0.02), (0, 0.02)]] * 12, "paper", outward=False)
    s.mesh([(-w / 2, -d / 2, 0.02), (w / 2, -d / 2, 0.02), (w / 2, d / 2, 0.02), (-w / 2, d / 2, 0.02)], [(0, 1, 2, 3)], None, "paper", outward=False)
    s.box((-12.6, -6.4, 18), (12.6, 6.4, 24), "string", 0.4, tint=(0.3, 0.22, 0.14))  # what is in it, dark
    for side in (-1, 1):
        s.tube([(-6, side * 6.9, 30), (-6, side * 7.2, 35), (-3.4, side * (7.4 + 1.6 * (side > 0)), 40), (3.4, side * (7.4 + 1.6 * (side > 0)), 40), (6, side * 7.2, 35), (6, side * 6.9, 30)], 0.26, "string", 6, steps=3)
    s.tube([(5, -1, 18), (7, 0, 30), (9.6, 1, 42)], [2.6] * 2 + [2.8] * 3 + [2.9] * 2 + [2.7] * 2 + [2.2, 0.8], "crust", 10, steps=5)
    s.tube([(-6, 1, 20), (-7, 1.4, 34), (-7.6, 1.8, 44.4)], 1.5, "leekw", 8, steps=3)
    for i, a in enumerate((0.3, 1.6, 2.9, 4.2, 5.4)):
        b = V2(a, 1)
        s.leaf([[(-7.6 + b[0] * t + b[1] * q, 1.8 + b[1] * t - b[0] * q, 39 + 9 * t ** 0.6 * (1 - 0.16 * t)) for q in (-0.9, 0, 0.9)] for t in (0.4, 2.0, 4.0, 6.0)], "leek", thick=0.12)
    return s.done(512)


def V2(angle, length):
    return length * math.cos(angle), length * math.sin(angle)


def sports_bag(tex):
    """A barrel of dark cloth with a zip, half open, two loops and a shoulder strap that trails on the floor."""
    s = Kit(83)
    s.looks.update({"cloth": Look("#2c3b52", 0.85, weave=0.22, vary=0.08, dirt=0.35, grit=0.2), "band": Look("#c9c5ba", 0.85, weave=0.15, dirt=0.3), "strap": Look("#191b1f", 0.8, weave=0.12), "zip": Look("#8d8f92", 0.35, 1.0), "in": Look("#0f1013", 0.95), "towel": Look("#cfd2cc", 0.97, grit=1.0, grit_size=0.3)})
    long, r0 = 52, 13.5
    section = []
    for i in range(17):
        a = 2 * math.pi * i / 16
        x, z = r0 * 1.04 * math.cos(a), r0 * 0.94 * math.sin(a)
        section.append((x, max(z, -r0 * 0.8) + r0 * 0.8))
    rows = []
    for t, q in ((-1, 0.0), (-1, 0.55), (-0.985, 0.9), (-0.94, 1.0), (-0.5, 0.985 ), (0.0, 0.955), (0.5, 0.99), (0.94, 1.0), (0.985, 0.9), (1, 0.55), (1, 0.0)):
        sag = 0.9 if abs(t) < 0.6 else 1.0
        rows.append([(t * long / 2, y * q, r0 * 0.8 + (z - r0 * 0.8) * q * (sag if z > r0 else 1)) for y, z in section])
    s.grid(rows, "cloth")
    for x in (-11, 11):  # webbing around the barrel, with the loops of the handles
        s.grid([[(x + e, y * 1.012, r0 * 0.8 + (z - r0 * 0.8) * 1.012 * (0.93 if z > r0 else 1)) for y, z in section] for e in (-1.6, 1.6)], "strap")
    for side in (-1, 1):
        s.tube([(-11, side * 10.5, 17), (-9.5, side * 9, 24 - 3 * (side > 0)), (0, side * (6 + 7 * (side > 0)), 28 - 7 * (side > 0)), (9.5, side * 9, 24 - 3 * (side > 0)), (11, side * 10.5, 17)], 0.7, "strap", 6, steps=4)
    s.box((-22, -0.9, 21.0), (2, 0.9, 21.9), "zip", 0.2)
    s.leaf([[(2, 0.2, 21.2), (12, 2.4, 20.9), (22, 0.3, 21.6)], [(2, -0.2, 21.2), (12, -2.4, 20.9), (22, -0.3, 21.6)]], "in", thick=0.1)
    s.tube([(9, -1, 20.4), (12, 0.4, 21.8), (16, 0.2, 21.4)], [1.2, 1.7, 1.9, 2.0, 1.8, 1.6, 1.2], "towel", 8, steps=3)
    s.tube([(-26, 0, 14), (-29, 4, 9), (-27, 13, 1.0), (-12, 20, 0.5), (4, 17, 0.5), (14, 21, 0.6), (27, 14, 1.2), (28.5, 4, 9), (26, 0, 14)], 0.75, "strap", 5, steps=4)
    return s.done(512)


def _fold(s, name, w, d, t, tone=(1, 1, 1), layers=3, lean=0.0):
    """Clothes folded once and once more: rounded at the front, a little crooked."""
    r = s.random
    z = 0
    for i in range(layers):
        q, dx, dy = t * r.uniform(0.85, 1.15), r.uniform(-0.5, 0.5), r.uniform(-0.6, 0.3)
        out = [(-d / 2, z), (d / 2 - q * 0.5, z), (d / 2 - q * 0.12, z + q * 0.2), (d / 2, z + q * 0.5), (d / 2 - q * 0.12, z + q * 0.8), (d / 2 - q * 0.5, z + q), (-d / 2, z + q * 0.94)]
        with s.at(dx, dy):
            s.profile([(y, v) for y, v in out], -w / 2 + r.uniform(0, 0.5), w / 2 - r.uniform(0, 0.5), name, "x", min(q * 0.25, 0.5), 1, tint=tuple(c * r.uniform(0.95, 1.05) for c in tone))
        z += q * 0.96
    return z


def _case_half(s, w, h, d, material, z=0, ribs=True, hollow=False):
    """One shell of a hard suitcase, lying: `d` deep, open upwards if hollow."""
    o = k.rounded(-w / 2, -h / 2, w / 2, h / 2, 5, 4)
    ring = lambda q, zz: [(x * (1 - q * 2 / w), y * (1 - q * 2 / h), zz) for x, y in o + o[:1]]
    rows = [ring(3.2, z), ring(0.9, z + 0.8), ring(0, z + 2.6), ring(0, z + d)]
    if hollow:
        rows += [ring(0.7, z + d), ring(0.8, z + 2.8), ring(2.2, z + 1.4)]
    s.grid(rows, material)
    s.mesh([(x, y, zz) for x, y, zz in ring(3.2, z)[:-1]], [tuple(range(len(o)))[::-1]], None, material, tint=(1, 1, 1), outward=False)
    if hollow:
        s.mesh([(x, y, zz) for x, y, zz in ring(2.2, z + 1.4)[:-1]], [tuple(range(len(o)))], None, "lining", outward=False)
    if ribs:
        for i in range(7):
            x = -w / 2 + 7 + i * (w - 14) / 6
            s.box((x - 0.8, -h / 2 + 6, z - 0.55), (x + 0.8, h / 2 - 6, z + 0.4), material, 0.35)


def _case_looks(s, colour):
    s.looks.update({"shell": Look(colour, 0.35, grit=0.35, grit_size=0.12, vary=0.05, dirt=0.25, scratch=0.6), "trim": BLACK(0.45), "steel": STEEL(), "lining": Look("#8c8f93", 0.85, weave=0.2, vary=0.05), "cloth": Look("#ffffff", 0.93, weave=0.2, vary=0.06, dirt=0.45, grit=0.2), "rubber": BLACK(0.8)})


def suitcase_shut(tex):
    """A cabin case that stands on its wheels, its handle still pulled out."""
    s = Kit(84)
    _case_looks(s, "#7f9396")
    w, h, d = 38, 52, 10.6
    for side in (0, 180):
        with s.at(0, 0, 5 + h / 2, yaw=side, pitch=-90), s.at(0, 0, -d):
            _case_half(s, w, h, d - 0.2, "shell")
    o = k.rounded(-w / 2 - 0.15, 5 - 0.15, w / 2 + 0.15, 5 + h + 0.15, 5, 4)
    s.grid([[(x, y, z) for x, z in o + o[:1]] for y in (-0.35, 0.35)], "trim")
    for x in (-13.5, 13.5):
        for y in (-7, 7):
            s.box((x - 1.5, y - 1.5, 3.4), (x + 1.5, y + 1.5, 5.6), "trim", 0.4)
            s.rod((x - 1.3, y + 0.7, 2.3), (x + 1.3, y + 0.7, 2.3), 2.3, "rubber", 12, 0.3)
    for x in (-9, 9):
        s.rod((x, -7.6, 56), (x, -7.6, 98), 0.62, "steel", 8)
    s.box((-11, -8.9, 97), (11, -6.3, 100), "trim", 0.9, 2)
    s.tube([(-6, 1.5, 57), (-5, 1.5, 59.4), (5, 1.5, 59.4), (6, 1.5, 57)], 0.8, "trim", 6, steps=3)
    s.box((14.5, 10.4, 34), (16.5, 11.2, 40), "steel", 0.3)
    s.tube([(4, 1.5, 59.2), (4.6, 3.5, 56), (5, 9, 52), (5, 11.4, 47)], 0.12, "trim", 4, steps=2)
    s.box((3, 11.3, 40.5), (7, 11.7, 47), "cloth", 0.2, tint=(0.62, 0.2, 0.14))
    return s.done(1024)


def suitcase_open(tex):
    """Half packed in a hurry: folded things on one side, the other almost empty, a sleeve over the edge, a wash bag."""
    s = Kit(85)
    _case_looks(s, "#7f9396")
    w, h, d = 38, 52, 10.6
    with s.at(-w / 2 - 0.6, 0, 0.6):
        _case_half(s, w, h, d, "shell", ribs=False, hollow=True)
    with s.at(w / 2 + 0.6, 0, 0.6):
        _case_half(s, w, h, d, "shell", ribs=False, hollow=True)
    for y in (-15, 0, 15):
        s.rod((0, y - 3, d + 0.2), (0, y + 3, d + 0.2), 0.8, "trim", 8)
    x0 = -w / 2 - 0.6
    for x, y, fw, fd, t, tone, layers, yaw in ((-8, 13, 17, 20, 2.0, (0.62, 0.66, 0.7), 4, 2), (9.5, 14, 14, 19, 2.3, (0.75, 0.7, 0.58), 3, -3), (-7, -12, 18, 22, 2.6, (0.1, 0.14, 0.22), 3, -2), (10, -10, 13, 17, 1.7, (0.55, 0.16, 0.12), 5, 6)):
        with s.at(x0 + x, y, 2.4, yaw=yaw):
            _fold(s, "cloth", fw, fd, t, tone, layers)
    with s.at(x0 - 3, -3, 10.4, yaw=24):
        _fold(s, "cloth", 24, 17, 2.2, (0.86, 0.85, 0.82), 2)
    with s.at(w / 2 + 2, -13, 2.2, yaw=14):  # the wash bag
        rows = [[(x, y * q, z) for x, y in k.rounded(-10, -5.5, 10, 5.5, 3, 3) + [k.rounded(-10, -5.5, 10, 5.5, 3, 3)[0]]] for z, q in ((0, 0.9), (0.6, 1), (5, 1.02), (8, 0.7), (9, 0.2))]
        s.grid(rows, "cloth", tint=(0.22, 0.27, 0.25))
        s.rod((-9.5, 0, 9.1), (9.5, 0, 9.1), 0.35, "steel", 6)
    for i, (x, y, yaw) in enumerate(((13, 14, 60), (20, 8, 100), (28, 15, 30))):  # rolled socks
        with s.at(x, y, 2.3, yaw=yaw):
            s.tube([(-4, 0, 2.6), (0, 0, 2.8), (4, 0, 2.6)], [1.6, 2.5, 2.7, 2.7, 2.7, 2.5, 1.6], "cloth", 9, steps=3, tint=((0.12, 0.13, 0.16), (0.5, 0.5, 0.48), (0.13, 0.17, 0.26))[i])
    o = k.garment([(-11, 0), (11, 0), (10, 62), (-10, 62)], 2.6, 0.6)  # a trouser leg over the edge
    k.shift(o, x=w / 2 + 9, y=22, z=14.5, yaw=-164, pitch=86, crumple=3, seed=4)
    k.fall([o], 55, "denim", walls=[((0.6, -26, 0), (w + 1.2, 26, 2.2)), ((w - 0.4, -26, 0), (w + 1.2, 26, d + 1.0)), ((0.6, 25, 0), (w + 1.2, 26.6, d + 1.0))], apart=0.5)
    s.looks["jeans"] = drawn(k.cloth(tex["denim"], 24, (44, 62), 10, "#46607c", 1.25), 0.88, depth=0.5)
    s.take(k.lighten(o, 420), "jeans")
    return s.done(1024)


# ---------------------------------------------------------------- the party that was interrupted


def _round(s, profile, material, sides=18, uv=(0, 0, 1, 1), tint=(1, 1, 1), node="", wave=None):
    """A turned body with its picture once around it, foot at the bottom. `wave` changes a point: (angle, r, z) -> (r, z)."""
    far = np.cumsum([0] + [math.dist(a, b) for a, b in zip(profile, profile[1:])])
    points, faces, uvs = [], [], []
    for r, z in profile:
        for i in range(sides + 1):
            a = 2 * math.pi * i / sides
            rr, zz = wave(a, r, z) if wave else (r, z)
            points.append((rr * math.sin(a), rr * math.cos(a), zz))
    n = sides + 1
    for j in range(len(profile) - 1):
        v0, v1 = (uv[1] + (uv[3] - uv[1]) * far[q] / far[-1] for q in (j, j + 1))
        for i in range(sides):
            u0, u1 = (uv[0] + (uv[2] - uv[0]) * q / sides for q in (i, i + 1))
            ring, at = [j * n + i, j * n + i + 1, (j + 1) * n + i + 1, (j + 1) * n + i], [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]
            if profile[j][0] == 0:
                ring, at = ring[1:], at[1:]
            elif profile[j + 1][0] == 0:
                ring, at = ring[:3], at[:3]
            faces.append(ring)
            uvs.append(at)
    return s.mesh(points, faces, uvs, material, tint=tint, node=node, smooth=True, outward=False)


def _party_paper(kind, size=(512, 256), seed=1):
    """Printed paper: dots, stripes, triangles, a plain one with a gold edge."""
    w, h = size
    r = random.Random(seed)
    ground, inks = {"dots": ("#e9b9a6", ["#fbf3ea", "#c4583f"]), "stripes": ("#f6efe3", ["#4f7f8c", "#4f7f8c"]), "flags": ("#f4ead6", ["#d9774f", "#3f7a86", "#e0b04b"]), "plain": ("#3f6f78", ["#d3b36c"]), "stars": ("#29405c", ["#e2c27a", "#f3ead8"]), "sprig": ("#f1ebdf", ["#6d8a68", "#b9705c"])}[kind]
    out = k.mottled((w * 2, h * 2), ground, 3, 120, seed, 2)
    pen = ImageDraw.Draw(out)
    if kind == "dots":
        for j in range(9):
            for i in range(19):
                x, y = (i + 0.5 * (j % 2)) * w * 2 / 18, (j + 0.5) * h * 2 / 9
                q = h / 22
                pen.ellipse((x - q, y - q, x + q, y + q), fill=inks[(i + j) % 5 == 0])
    elif kind == "stripes":
        for i in range(16):
            pen.rectangle((i * w * 2 / 16, 0, (i + 0.42) * w * 2 / 16, h * 2), fill=inks[0])
    elif kind == "flags":
        for j in range(6):
            for i in range(17):
                x, y = (i + 0.5 * (j % 2)) * w * 2 / 16, (j + 0.2) * h * 2 / 6
                q = h / 11
                pen.polygon([(x - q, y), (x + q, y), (x, y + q * 1.7)], fill=inks[(i * 2 + j) % 3])
    elif kind == "stars":
        for _ in range(170):
            x, y, q = r.uniform(0, w * 2), r.uniform(0, h * 2), r.uniform(2, 9)
            pen.polygon([(x + math.sin(t * math.pi / 5) * q * (1 if t % 2 == 0 else 0.42), y - math.cos(t * math.pi / 5) * q * (1 if t % 2 == 0 else 0.42)) for t in range(10)], fill=inks[r.random() < 0.3])
    elif kind == "sprig":
        for _ in range(64):
            x, y, a = r.uniform(0, w * 2), r.uniform(0, h * 2), r.uniform(0, 6.3)
            ex, ey = x + math.cos(a) * 46, y + math.sin(a) * 46
            pen.line((x, y, ex, ey), fill=inks[0], width=4)
            for t in (0.25, 0.5, 0.75, 1):
                for side in (-1, 1):
                    lx, ly = x + (ex - x) * t + math.cos(a + side) * 12, y + (ey - y) * t + math.sin(a + side) * 12
                    pen.ellipse((lx - 7, ly - 5, lx + 7, ly + 5), fill=inks[0])
            if r.random() < 0.45:
                pen.ellipse((ex - 9, ey - 9, ex + 9, ey + 9), fill=inks[1])
    else:
        pen.rectangle((0, 0, w * 2, h * 0.16), fill=inks[0])
    return out.resize((w, h), Image.LANCZOS)


CUP = [(0, 0.35), (2.55, 0.35), (2.6, 0.0), (2.8, 0.0), (3.85, 9.0), (4.05, 9.1), (4.0, 9.35), (3.75, 9.25)]


def _cup(s, material, fill=None, sides=16, tint=(1, 1, 1)):
    _round(s, CUP[2:5], material, sides, tint=tint)
    _round(s, CUP[4:8] + [(3.7, 9.1), (2.62, 0.7), (0, 0.7)], "white", sides)
    _round(s, CUP[:3], "white", sides)
    if fill:
        r = 2.7 + 1.05 * fill / 9
        s.lathe((0, 0, fill), [(r, -0.05), (r, 0), (0, 0)], "drink", sides)


def _cup_looks(s):
    for i, kind in enumerate(("dots", "stripes", "plain")):
        s.looks[f"cup{i}"] = drawn(_party_paper(kind, (512, 160), i), 0.55)
    s.looks.update({"white": Look("#e9e6df", 0.6, vary=0.02, dirt=0.3), "drink": Look("#8a4a1c", 0.08), "straw": drawn(_party_paper("stripes", (256, 64), 3), 0.6)})


def plastic_cups(tex):
    """Paper cups: two half full, a small stack, one that has fallen over."""
    s = Kit(91)
    _cup_looks(s)
    for x, y, kind, fill, yaw in ((-9, 2, 0, 5.6, 30), (-1, -7, 1, 3.0, 0), (10, -4, 2, None, 80)):
        with s.at(x, y, 0, yaw=yaw):
            _cup(s, f"cup{kind}", fill)
    for i in range(1, 4):
        with s.at(10 + 0.12 * i, -4 + 0.1 * i, 1.05 * i, yaw=40 * i):
            _cup(s, "cup2")
    with s.at(-9, 2, 0):
        s.rod((-1.6, 0.4, 1.0), (2.9, -0.8, 13.4), 0.3, "straw", 6, 0)
    with s.at(4, 9, 3.95, yaw=62, pitch=96):
        _cup(s, "cup0")
    return s.done(512)


def _plate(s, material, r=9.2, sides=22):
    """A paper plate with its fluted rim."""
    wave = lambda a, rr, z: (rr, z + (0.12 * math.sin(a * sides / 2) if rr > r * 0.8 else 0))
    _round(s, [(0, 0.12), (r * 0.70, 0.12), (r * 0.76, 0.5), (r * 0.92, 1.25), (r, 1.35)], material, sides, wave=wave)
    _round(s, [(r, 1.33), (r * 0.92, 1.12), (r * 0.76, 0.35), (r * 0.70, 0.0), (0, 0.0)], "white", sides, wave=wave)


def _round_picture(paper, middle="#efe9df", size=512):
    """A pattern for a plate: `_round` lays pictures around, from the middle (bottom) to the rim (top)."""
    out = paper.resize((size, size // 2), Image.LANCZOS)
    pen = ImageDraw.Draw(out)
    pen.rectangle((0, size * 0.17, size, size // 2), fill=middle)
    return out


def _cake_looks(s):
    r = np.random.default_rng(5)
    crumb = k.mottled((512, 256), "#c99a5a", 9, 26, 3, 9)
    pen = ImageDraw.Draw(crumb, "RGBA")
    for _ in range(420):  # the pores of a sponge
        x, y, q = r.uniform(0, 512), r.uniform(0, 256), r.uniform(1, 5)
        pen.ellipse((x - q, y - q * 0.7, x + q, y + q * 0.7), fill=(104, 62, 24, int(r.uniform(40, 120))))
    layers = Image.new("RGB", (512, 256))
    for y0, y1, what in ((0, 14, "cream"), (14, 74, "crumb"), (74, 92, "jam"), (92, 104, "cream"), (104, 164, "crumb"), (164, 182, "cream"), (182, 256, "crumb")):
        part = {"cream": k.mottled((512, y1 - y0), "#f3ead9", 4, 30, 4, 3), "jam": k.mottled((512, y1 - y0), "#8f2430", 12, 20, 6, 6), "crumb": crumb.crop((0, y0, 512, y1))}[what]
        layers.paste(part, (0, y0))
    s.looks.update({"inside": drawn(layers, 0.9, depth=0.5, weight=1.3), "cream": Look("#f1e7d4", 0.5, grit=0.8, grit_size=1.4, vary=0.04, dirt=0.25), "berry": Look("#a3202c", 0.25, vary=0.25), "crumbs": Look("#b98a4c", 0.9, vary=0.3), "white": Look("#e9e6df", 0.6, vary=0.02, dirt=0.3)})


def _wedge(s, r, h, a0, a1, top="cream", steps=4):
    """A piece of a round cake between two angles, its cut sides showing the layers."""
    at = lambda a, q, z: (q * math.cos(a), q * math.sin(a), z)
    arc = [a0 + (a1 - a0) * i / steps for i in range(steps + 1)]
    rows = [[at(a, q, z) for a in arc] for q, z in ((r, 0), (r * 1.004, h * 0.3), (r * 0.996, h * 0.62), (r, h - 0.7), (r - 0.55, h), (r * 0.5, h + 0.12), (0.01, h))]
    s.grid(rows, top)
    for a, flip in ((a0, False), (a1, True)):
        corners = [at(a, 0.01, 0), at(a, r - 0.05, 0), at(a, r - 0.05, h - 0.5), at(a, r - 0.6, h - 0.05), at(a, 0.01, h - 0.05)]
        uv = [(0, 0), (1, 0), (1, 0.94), (0.95, 1), (0, 1)]
        s.mesh(corners, [(0, 1, 2, 3, 4) if not flip else (4, 3, 2, 1, 0)], [uv if not flip else uv[::-1]], "inside", outward=False)


def _crumbs(s, r, n, material, size=0.35):
    for _ in range(n):
        a, q, e = s.random.uniform(0, 6.3), r * s.random.random() ** 0.6, size * s.random.uniform(0.5, 1.3)
        s.box((q * math.cos(a) - e, q * math.sin(a) - e, 0), (q * math.cos(a) + e, q * math.sin(a) + e, e * 1.3), material, 0, turn=("z", s.random.uniform(0, 90), (q * math.cos(a), q * math.sin(a), 0)), taper=(0.6, 0.6))


def _candle(s, z, colour, burnt=True, glow=False):
    s.rod((0, 0, 0), (0, 0, z), 0.28, colour, 7, 0.08)
    s.rod((0, 0, z), (0.1, 0.05, z + 0.5), 0.06, "wick", 4, 0)


def _fork(s, material="steel"):
    """Points along +x from its teeth; 16 long."""
    s.pipe([(-8, 0, 0.35), (0, 0, 0.75), (2.6, 0, 0.3)], [0.42, 0.22, 0.3], material, 6)
    s.box((2.3, -1.05, 0.12), (4.6, 1.05, 0.34), material, 0.05)
    for y in (-0.82, -0.28, 0.28, 0.82):
        s.box((4.4, y - 0.14, 0.12), (8, y + 0.14, 0.3), material, 0.04, taper=(1, 0.8))


def _napkin(s, material, size=13, seed=1, tint=(1, 1, 1)):
    r = random.Random(seed)
    rows = [[((i / 5 - 0.5) * size * (0.8 + 0.1 * math.sin(j)), (j / 5 - 0.5) * size * 0.85, max(0.15, 0.5 + 1.3 * r.random() * (0.4 + math.sin(i * 1.4 + seed) * math.cos(j * 1.2)))) for i in range(6)] for j in range(6)]
    s.leaf(rows, material, thick=0.12, tint=tint)


def paper_plates(tex):
    """Three plates as guests left them: half a piece of cake with a fork, crumbs and a napkin, two empty ones."""
    s = Kit(92)
    _cake_looks(s)
    s.looks.update({"plate": drawn(_round_picture(_party_paper("flags", (512, 256), 2)), 0.6), "plate2": drawn(_round_picture(_party_paper("dots", (512, 256), 2)), 0.6), "steel": STEEL(), "tissue": drawn(_party_paper("sprig", (256, 256), 5), 0.9), "jam": Look("#8f2430", 0.2, vary=0.2)})
    with s.at(-10, 2):
        _plate(s, "plate")
        with s.at(-3.5, 1.5, 0.3, yaw=20):
            _wedge(s, 7.0, 6.6, -0.33, 0.33)
        with s.at(1.5, -3, 0.2, yaw=70):
            _fork(s)
        with s.at(2, 2, 0.15):
            _crumbs(s, 3.2, 9, "crumbs")
    with s.at(10.5, -5, 0, yaw=40):
        _plate(s, "plate2")
        with s.at(0, 0, 0.25, yaw=25):
            _plate(s, "plate2")
            with s.at(0, 0, 0.15):
                _crumbs(s, 4.5, 13, "crumbs")
                s.box((-3, 1, 0.0), (1.5, 2.4, 0.18), "cream", 0.06, turn=("z", 24, (0, 0, 0)))
            with s.at(-1.0, -0.5, 0.4, yaw=-35):
                _fork(s)
    with s.at(4, 12, 0, yaw=15):
        _napkin(s, "tissue", 13, 3)
    return s.done(512)


def cake_cut(tex):
    """A birthday cake on its stand, a third is gone; the candles were blown out."""
    s = Kit(93)
    _cake_looks(s)
    s.looks.update({"stand": Look("#e8e4da", 0.18, vary=0.02, dirt=0.3), "wick": Look("#2b2622", 0.9), "c0": Look("#d9774f", 0.4), "c1": Look("#3f7a86", 0.4), "c2": Look("#e0b04b", 0.4), "steel": STEEL()})
    s.lathe((0, 0, 0), [(0, 0), (7.5, 0), (7.6, 0.5), (3.2, 1.6), (1.7, 3.2), (1.7, 5.6), (3.4, 7.0), (14.2, 7.6), (14.6, 8.1), (14.4, 8.5), (13.6, 8.2), (0, 8.2)], "stand", 28)
    with s.at(0, 0, 8.25, yaw=-28):
        gone = 2.05
        _wedge(s, 11.2, 8.0, math.pi / 2 + gone / 2, 2 * math.pi + math.pi / 2 - gone / 2, steps=18)
        for i in range(13):
            a = math.pi / 2 + gone / 2 + 0.16 + i * (2 * math.pi - gone - 0.32) / 12
            x, y = 9.6 * math.cos(a), 9.6 * math.sin(a)
            s.lathe((x, y, 7.9), [(1.05, 0), (1.15, 0.4), (0.8, 0.95), (0.35, 1.35), (0, 1.75)], "cream", 8)
            if i % 2 == 0:
                s.lathe((9.6 * math.cos(a + 0.13), 9.6 * math.sin(a + 0.13), 8.3), [(0, 0), (0.8, 0.35), (0.9, 0.9), (0.45, 1.5), (0, 1.7)], "berry", 8)
        for i, (x, y) in enumerate(((-4.5, 1.5), (-2.0, -4.6), (3.0, -5.2), (5.6, -0.6), (0.4, -1.4), (-5.6, -2.7), (2.6, -2.0))):
            with s.at(x, y, 7.9, pitch=s.random.uniform(-6, 6), roll=s.random.uniform(-6, 6)):
                _candle(s, s.random.uniform(3.4, 5.2), f"c{i % 3}")
        with s.at(0, 5.5, 0):
            _crumbs(s, 4.2, 12, "crumbs", 0.4)
    with s.at(9, 13.5, 0, yaw=-24):  # the knife beside it
        s.box((-3, -0.9, 0.2), (10, 1.0, 0.36), "steel", 0.05, taper=(0.96, 0.7))
        s.profile([(-14, -0.8), (-3, -0.95), (-3, 0.95), (-14, 0.9)], 0.05, 1.3, "c1", "z", 0.35, 2, tint=(0.35, 0.35, 0.35))
    return s.done(1024)


def _bow(s, material, size=4.0, loops=6):
    """A bow of ribbon."""
    for i in range(loops):
        a = 2 * math.pi * i / loops + 0.3
        big = size * (1 if i % 2 else 0.8)
        up = 0.9 if i % 2 else 1.7
        path = [(0, 0.1), (0.45, 0.62 * up), (0.9, 0.7 * up), (1.0, 0.35 * up), (0.6, 0.12), (0, 0.05)]
        rows = [[(math.cos(a) * x * big - math.sin(a) * e, math.sin(a) * x * big + math.cos(a) * e, z * big * 0.55) for e in (-0.75, 0.75)] for x, z in path]
        s.leaf(rows, material, thick=0.08)


def _parcel(s, w, d, h, paper, ribbon, bow=True):
    """A wrapped box with a ribbon both ways."""
    x, y, r, cm = w / 2, d / 2, 0.16, 1 / 34
    sides = [([(-x, y), (x, y)], w), ([(x, y), (x, -y)], d), ([(x, -y), (-x, -y)], w), ([(-x, -y), (-x, y)], d)]
    points, faces, uvs = [], [], []
    for n, ((a, b), wide) in enumerate(sides):
        points += [(*a, 0), (*b, 0), (*b, h), (*a, h)]
        faces.append(tuple(range(n * 4, n * 4 + 4)))
        uvs.append([(0.1 * n, 0), (0.1 * n + wide * cm, 0), (0.1 * n + wide * cm, h * cm), (0.1 * n, h * cm)])
    points += [(-x, y, h), (x, y, h), (x, -y, h), (-x, -y, h)]
    faces.append((16, 17, 18, 19))
    uvs.append([(0.3, 0.1), (0.3 + w * cm, 0.1), (0.3 + w * cm, 0.1 + d * cm), (0.3, 0.1 + d * cm)])
    s.mesh(points, faces, uvs, paper, outward=False)
    s.box((-1.0, -y - r, 0), (1.0, y + r, h + r), ribbon, 0.1)
    s.box((-x - r, -1.0, 0), (x + r, 1.0, h + r * 0.8), ribbon, 0.1)
    if bow:
        with s.at(0, 0, h + 0.1, yaw=s.random.uniform(0, 60)):
            _bow(s, ribbon, min(w, d) * 0.24)


def _tiled(kind, seed, size=512):
    return drawn(_party_paper(kind, (size, size), seed), 0.42)


def gift_boxes(tex):
    """Three presents that nobody has opened yet."""
    s = Kit(94)
    s.looks.update({"p0": _tiled("stars", 1), "p1": _tiled("sprig", 2), "p2": _tiled("stripes", 3), "r0": Look("#d8c08a", 0.3, vary=0.05), "r1": Look("#a8493a", 0.35, vary=0.05), "r2": Look("#e7dfd0", 0.35, vary=0.05)})
    with s.at(-7, -3, 0, yaw=8):
        _parcel(s, 30, 22, 13, "p0", "r0", False)
    with s.at(-5, -4, 13, yaw=-14):
        _parcel(s, 19, 15, 9, "p1", "r1")
    with s.at(18, 5, 0, yaw=31):
        _parcel(s, 14, 14, 17, "p2", "r2")
    return s.done(512)


def gift_open(tex):
    """The one they were just opening: the lid beside it, tissue standing out, torn paper around."""
    s = Kit(95)
    s.looks.update({"card": Look("#c9b28e", 0.85, vary=0.05, grit=0.2), "tissue": Look("#efe9dc", 0.85, vary=0.04, dirt=0.5), "wrap": _tiled("stars", 1), "ribbon": Look("#d8c08a", 0.3), "back": Look("#e9e4da", 0.8)})
    w, d, h, t = 26, 20, 10, 0.45
    for lo, hi in (((-w / 2, -d / 2, 0), (w / 2, d / 2, t)), ((-w / 2, -d / 2, 0), (w / 2, -d / 2 + t, h)), ((-w / 2, d / 2 - t, 0), (w / 2, d / 2, h)), ((-w / 2, -d / 2 + t, 0), (-w / 2 + t, d / 2 - t, h)), ((w / 2 - t, -d / 2 + t, 0), (w / 2, d / 2 - t, h))):
        s.box(lo, hi, "card", 0.1)
    r = random.Random(7)
    for i in range(6):  # tissue paper that stands out of the box
        a = i * 1.05
        with s.at(5.5 * math.cos(a), 4.0 * math.sin(a), 4.5, yaw=math.degrees(a) + 90):
            rows = [[((q / 4 - 0.5) * 13, 1.6 * math.sin(q * 1.9 + i) + p * 1.1, p * 3.3 + 1.3 * math.cos(q * 2.3 + i * 2) * (p > 1)) for q in range(5)] for p in range(4)]
            s.leaf(rows, "tissue", thick=0.1)
    with s.at(23, -6, 0.4, yaw=24, pitch=0):
        s.box((-w / 2 - 0.4, -d / 2 - 0.4, 0), (w / 2 + 0.4, d / 2 + 0.4, 2.8), "card", 0.3)
    for i, (x, y, yaw, w1, h1) in enumerate(((-14, 13, 20, 24, 17), (6, 17, -30, 19, 14), (-21, -4, 95, 20, 13), (14, 12, 60, 12, 9))):  # torn wrapping
        rows = []
        for p in range(5):
            row = []
            for q in range(6):
                u, v = q / 5 - 0.5, p / 4 - 0.5
                edge = 1 + (0.18 * (r.random() - 0.4) if p in (0, 4) or q in (0, 5) else 0)
                row.append((u * w1 * edge, v * h1 * edge, 0.25 + 2.2 * max(0, abs(u) + abs(v) * 0.8 - 0.42) * (1 + math.sin(i + q * 2)) + r.uniform(0, 0.35)))
            rows.append(row)
        with s.at(x, y, 0, yaw=yaw):
            s.leaf(rows, "wrap", (0.03 * i, 0.05 * i, 0.03 * i + w1 / 34, 0.05 * i + h1 / 34), 0.1)
    s.tube([(-6, 22, 0.3), (0, 24, 1.8), (5, 21, 0.3), (12, 23, 1.2), (17, 19, 0.3), (24, 20, 0.4)], [0.5] * 26, "ribbon", 4, steps=5)
    return s.done(1024)


def _balloon(s, material, r=13.5, tint=(1, 1, 1), slack=0.0, sides=16):
    """Foot (the knot) at the origin."""
    h = r * 2.36
    prof = [(0.0, 0.0), (1.3, 0.2), (0.5, 1.1), (0.9, 1.8), (r * 0.36, h * 0.13), (r * 0.70, h * 0.28), (r * 0.94, h * 0.45), (r, h * 0.60), (r * 0.93, h * 0.76), (r * 0.70, h * 0.90), (r * 0.36, h * 0.975), (0, h)]
    wave = (lambda a, q, z: (q * (1 - 0.06 * slack * math.sin(2 * a)), z - slack * 0.9 * max(0, q / r - 0.3) * (1 + math.cos(a)))) if slack else None
    _round(s, prof, material, sides, tint=tint, wave=wave)


def _balloon_look(tex=None):
    """Latex: darker where it is thick, at the knot and at the very top."""
    column = np.linspace(1, 0, 256)[:, None]
    dark = 1 - 0.22 * np.exp(-column * 26) - 0.16 * np.exp(-(1 - column) * 12)
    return drawn(Image.fromarray((np.repeat(dark, 32, 1)[..., None] * [238, 238, 238]).clip(0, 255).astype(np.uint8)), 0.2, depth=0.1)


BALLOONS = [(0.80, 0.36, 0.24), (0.92, 0.83, 0.68), (0.20, 0.42, 0.48), (0.86, 0.62, 0.24), (0.86, 0.62, 0.58)]


def balloons(tex):
    """Five on their strings, tied to a little weight: three still stand, two have begun to sag."""
    s = Kit(96)
    s.looks.update({"latex": _balloon_look(), "string": Look("#e8e2d4", 0.8), "foil": Look("#c9a75c", 0.25, 1.0, grit=1.2, grit_size=1.0, vary=0.1)})
    s.lathe((0, 0, 0), [(0, 0), (3.4, 0), (3.9, 1.6), (3.1, 3.8), (1.2, 4.6), (1.9, 6.4), (0.6, 5.4), (0, 5.4)], "foil", 12)
    for i, (x, y, z, r, slack, pitch, roll) in enumerate(((-9, -6, 141, 13.8, 0, 4, 6), (12, -8, 152, 13.2, 0, -3, -7), (3, 9, 165, 13.8, 0, 6, 2), (-27, 10, 84, 11.4, 1, -12, 26), (26, 12, 58, 10.6, 1.3, 14, -30))):
        with s.at(x, y, z, pitch=pitch, roll=-roll):
            _balloon(s, "latex", r, BALLOONS[i], slack, 14)
        bow = 0.4 + 0.2 * i
        s.tube([(0, 0, 5), (x * 0.25 + bow, y * 0.2, z * 0.4), (x * 0.7 - bow, y * 0.7, z * 0.75), (x, y, z + 0.4)], 0.09, "string", 4, steps=3)
    return s.done(512)


def balloon_floor(tex):
    """Two that have rolled into a corner, one of them slack."""
    s = Kit(97)
    s.looks.update({"latex": _balloon_look(), "string": Look("#e8e2d4", 0.8)})
    with s.at(-9, 2, 12.6, yaw=25, pitch=84):
        with s.at(0, 0, -16):
            _balloon(s, "latex", 12.6, BALLOONS[2])
    with s.at(15, 9, 9.4, yaw=-70, pitch=96):
        with s.at(0, 0, -12):
            _balloon(s, "latex", 9.6, BALLOONS[0], 1.2)
    s.tube([(-3, 18, 11), (0, 22, 4), (5, 26, 0.3), (-4, 31, 0.2), (-14, 29, 0.2), (-19, 34, 0.2)], 0.12, "string", 4, steps=3)
    return s.done(512)


def garland_paper(tex):
    """Paper flags on a string, 300 long, 34 deep. The origin is the middle of the line between its two ends."""
    s = Kit(98)
    kinds = ("flags", "stripes", "dots", "plain", "sprig")
    for i, kind in enumerate(kinds):
        s.looks[f"f{i}"] = drawn(_party_paper(kind, (192, 192), i), 0.75)
    s.looks["string"] = Look("#d9cfbb", 0.9)
    sag = lambda x: -34 * (1 - (x / 150) ** 2)
    s.pipe([(x, 0, sag(x)) for x in range(-150, 151, 15)], 0.13, "string", 4)
    n, r = 15, random.Random(9)
    for i in range(n):
        x = -150 + (i + 0.5) * 300 / n + r.uniform(-0.8, 0.8)
        lean = math.degrees(math.atan2(sag(x + 2) - sag(x - 2), 4))
        with s.at(x, 0, sag(x), yaw=r.uniform(-16, 16), roll=-lean + r.uniform(-4, 4), pitch=r.uniform(-9, 9)):
            curl = r.uniform(-1.1, 1.1)
            rows = [[(q * 7.2 * (1 - t), curl * (t * t * 2.2 + q * q * 0.7), -t * 19.5) for q in (-1, 0, 1)] for t in (0.0, 0.33, 0.66, 0.985)]
            s.leaf(rows, f"f{i % 5}", (0.02, 0.98, 0.98, 0.02), 0.1)
            s.box((-7.2, -0.2, -0.5), (7.2, 0.2, 0.35), f"f{i % 5}", 0)
    return s.done(512)


def party_hat(tex):
    """Two paper cones with a tuft; one lies on its side."""
    s = Kit(99)
    s.looks.update({"a": drawn(_party_paper("flags", (512, 256), 3), 0.5), "b": drawn(_party_paper("stripes", (512, 256), 4), 0.5), "in": Look("#ded8cc", 0.8), "tuft": Look("#d9774f", 0.8, vary=0.2), "tuft2": Look("#3f7a86", 0.8, vary=0.2), "band": Look("#efe9dd", 0.7)})

    def hat(look, tuft):
        _round(s, [(6.2, 0), (0.25, 16.5)], look, 20)
        _round(s, [(0.2, 16.0), (6.05, 0), (6.2, 0)], "in", 20)
        for i in range(12):
            a, up = s.random.uniform(0, 6.3), s.random.uniform(0.0, 1.5)
            d = V((math.cos(a) * math.cos(up), math.sin(a) * math.cos(up), math.sin(up))) * s.random.uniform(1.6, 2.4)
            s.rod((0, 0, 16.4), (d.x, d.y, 16.4 + d.z), 0.2, tuft, 3, 0)

    with s.at(-6, -3, 0, yaw=20):
        hat("a", "tuft2")
    with s.at(9, 4, 5.4, yaw=-55, pitch=90 + 20.2):
        with s.at(0, 0, -7):
            hat("b", "tuft")
    s.tube([(13, 8, 0.4), (16, 13, 0.2), (10, 17, 0.2), (3, 14, 0.2), (2, 9, 1)], 0.1, "band", 4, steps=3)
    return s.done(512)


def _bottle(s, kind, glass, label=None, tint=(1, 1, 1), sides=16):
    """Wine, sparkling wine or beer, empty; label without words."""
    prof = {"wine": [(0, 1.2), (2.6, 0.3), (3.4, 0.0), (3.75, 0.5), (3.75, 17.8), (3.4, 19.6), (1.9, 21.6), (1.4, 23.0), (1.35, 28.6), (1.55, 28.7), (1.55, 29.6), (1.3, 29.8), (1.0, 29.6), (0.95, 26)],
            "sekt": [(0, 2.0), (2.6, 0.4), (3.8, 0.0), (4.4, 0.7), (4.4, 14.5), (4.0, 18.0), (2.6, 22.4), (1.7, 25.6), (1.45, 29.4), (1.8, 29.6), (1.8, 30.6), (1.4, 31.2), (1.05, 31.0), (1.0, 27)],
            "beer": [(0, 0.6), (2.2, 0.2), (2.7, 0.0), (3.05, 0.5), (3.05, 13.2), (2.7, 15.2), (1.6, 17.8), (1.25, 19.6), (1.2, 22.4), (1.4, 22.5), (1.4, 23.1), (1.2, 23.3), (0.95, 23.1), (0.9, 20)]}[kind]
    s.lathe((0, 0, 0), prof, glass, sides, tint=tint)
    if label:
        r, z0, z1 = {"wine": (3.79, 5, 13.5), "sekt": (4.44, 4.5, 12), "beer": (3.09, 4, 10.5)}[kind]
        _round(s, [(r - 0.02, z0), (r, z0 + 0.02), (r, z1 - 0.02), (r - 0.02, z1)], label, sides)


def _labels(s):
    """Labels as one remembers them: a crest, a line, a vineyard, and nothing to read."""
    r = random.Random(12)
    for i, (ground, ink) in enumerate((("#efe8d8", "#5c2a2a"), ("#20302b", "#cdb67a"), ("#e9dfc4", "#30516b"))):
        im = k.mottled((768, 192), ground, 4, 60, i, 3)
        pen = ImageDraw.Draw(im)
        for x0 in (60, 444):
            pen.rectangle((x0 - 30, 8, x0 + 290, 184), outline=ink, width=3)
            pen.ellipse((x0 + 100, 22, x0 + 160, 82), outline=ink, width=4)
            pen.polygon([(x0 + 130, 34), (x0 + 146, 66), (x0 + 114, 66)], fill=ink)
            k.lines_of_text(pen, (x0 + 20, 100, x0 + 240, 176), 20, ink, r, "serifbold", 1.4)
        s.looks[f"l{i}"] = drawn(im, 0.6)


def bottles_party(tex):
    """What a party leaves on a side table or on the floor beside a sofa."""
    s = Kit(100)
    _labels(s)
    s.looks.update({"green": Look("#15231a", 0.06, vary=0.02, dirt=0.1, smudge=0.25), "brown": Look("#3a1c0b", 0.07, vary=0.02, dirt=0.1, smudge=0.25), "foil": Look("#b08c48", 0.3, 1.0, grit=0.8, grit_size=0.5)})
    for x, y, kind, glass, label, yaw in ((-10, -5, "wine", "green", "l0", 20), (-2, -9, "sekt", "green", "l1", -30), (8, -6, "beer", "brown", "l2", 10), (13, 1, "beer", "brown", "l2", 100), (3, 2, "beer", "brown", "l2", -60), (-13, 5, "wine", "green", "l0", 60)):
        with s.at(x, y, 0, yaw=yaw):
            _bottle(s, kind, glass, label, sides=14)
            if kind == "sekt":
                s.lathe((0, 0, 0), [(1.75, 25.4), (1.56, 27.4), (1.5, 29.0)], "foil", 12)
    with s.at(6, 13, 3.05, yaw=-68, pitch=90):
        with s.at(0, 0, -11):
            _bottle(s, "beer", "brown", "l2", sides=14)
    return s.done(512)


def snack_bowl(tex):
    """Crisps in a bowl, some beside it."""
    s = Kit(101)
    r = random.Random(4)
    crisp = k.mottled((256, 256), "#dba64a", 16, 40, 2, 8)
    pen = ImageDraw.Draw(crisp, "RGBA")
    for _ in range(90):
        x, y, q = r.uniform(0, 256), r.uniform(0, 256), r.uniform(2, 12)
        pen.ellipse((x - q, y - q, x + q, y + q), fill=(142, 80, 22, r.randint(10, 60)))
    s.looks.update({"crisp": drawn(crisp, 0.6, depth=0.6), "bowl": Look("#3f6f78", 0.25, vary=0.04), "in": Look("#e9e2d2", 0.3, vary=0.03)})
    s.lathe((0, 0, 0), [(0, 0.3), (4.4, 0.3), (4.6, 0), (5.1, 0.1), (8.6, 3.2), (10.6, 6.6), (10.9, 7.4), (10.6, 7.6)], "bowl", 26)
    s.lathe((0, 0, 0), [(10.6, 7.6), (10.2, 7.0), (8.0, 3.6), (4.5, 1.0), (0, 0.8)], "in", 26)
    s.lathe((0, 0, 0), [(9.7, 5.8), (6.5, 7.6), (3, 8.4), (0, 8.7)], "crisp", 12)

    def chip(size):
        rows = [[(u * size * math.sqrt(max(0.12, 1 - v * v * 0.94)), v * size * 0.82, 0.55 * size * (u * u * 0.8 - v * v * 0.35)) for u in (-1, 0, 1)] for v in (-1, -0.35, 0.35, 1)]
        s.leaf(rows, "crisp", (r.uniform(0, 0.4), r.uniform(0, 0.4), r.uniform(0.6, 1), r.uniform(0.6, 1)), 0.14)

    for i in range(40):
        a, q = r.uniform(0, 6.3), 8.6 * math.sqrt(r.random())
        with s.at(q * math.cos(a), q * math.sin(a), 6.1 + 3.0 * (1 - (q / 9.2) ** 2) + r.uniform(0, 0.8), yaw=r.uniform(0, 360), pitch=r.uniform(-38, 38), roll=r.uniform(-38, 38)):
            chip(r.uniform(1.9, 2.8))
    for x, y in ((12, 9), (15, 3), (-9, 13)):
        with s.at(x, y, 0.6, yaw=r.uniform(0, 360), pitch=8):
            chip(2.4)
    return s.done(512)


def candles_birthday(tex):
    """An opened packet of cake candles, a lighter and matches beside it."""
    s = Kit(102)
    for i, c in enumerate(("#d9774f", "#3f7a86", "#e0b04b", "#efe9dd", "#c27b86")):
        s.looks[f"c{i}"] = Look(c, 0.4, dirt=0.2)
    s.looks.update({"wick": Look("#e9e2d2", 0.9), "pack": drawn(_party_paper("dots", (256, 256), 3), 0.5), "steel": STEEL(), "lighter": Look("#a8372c", 0.2)})
    r = random.Random(3)
    s.box((-7, -4, 0), (3, 4, 0.4), "pack", 0.1)
    s.box((-7, -4, 0.4), (-2, 4, 1.3), "pack", 0.1)
    for i in range(9):
        with s.at(-1.5 + r.uniform(-0.6, 0.6), -3.2 + i * 0.8, 0.75, yaw=r.uniform(-5, 5), pitch=0, roll=90):
            _candle(s, 6.5, f"c{i % 5}")
    for i, (x, y, yaw) in enumerate(((9, 6, 50), (5, -7, -25), (11, -1, 110))):
        with s.at(x, y, 0.3, yaw=yaw, roll=90):
            _candle(s, 6.5, f"c{(i * 2 + 1) % 5}")
    with s.at(14, 6, 0.6, yaw=-35):
        s.box((-3.1, -1.2, -0.6), (3.1, 1.2, 0.6), "lighter", 0.45, 2)
        s.box((3.1, -1.1, -0.55), (4.6, 1.1, 0.55), "steel", 0.2)
        s.rod((4.1, 0.3, -0.4), (4.1, 0.3, 0.8), 0.35, "steel", 8, 0.05)
    return s.done(512)
