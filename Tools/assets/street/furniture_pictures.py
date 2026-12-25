"""Draws the pictures that the street furniture shares: neutral painted metal, the paint of poles with what people stuck on them,
the lettering of all signs, and what is shown on screens. Everything is ours; the metal is made from Poly Haven's green_metal_rust (CC0).

    python Tools/assets/street/furniture_pictures.py            (needs numpy, Pillow and the font Overpass, OFL, see FONT)

`CELLS` says where on the sheet of signs each plate lies, build_furniture.py takes the texture coordinates from there.
"""
import io
import json
import math
import os
import pathlib
import random
import urllib.request

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter, ImageFont

ROOT = pathlib.Path(__file__).resolve().parents[3]
OUT = ROOT / "Assets" / "Built" / "Street" / "FurniturePictures"
# Overpass is a free descendant of the lettering on American road signs: npm package @fontsource/overpass.
FONT = pathlib.Path(os.environ.get("PEAK_FONTS", "/work/fonts/overpass/package/files"))
SHEET = 2048


def font(size, weight=800):
    return ImageFont.truetype(str(FONT / f"overpass-latin-{weight}-normal.woff"), size)


# ---------------------------------------------------------------- the sheet of signs: name, width and height in cm, pixels per cm

SIGNS = [
    ("name_marlow", 76, 20, 11), ("name_quarry", 91, 20, 11), ("name_ferris", 76, 20, 11), ("name_harlan", 76, 20, 11),
    ("oneway_l", 91, 30, 9), ("oneway_r", 91, 30, 9), ("stop", 76, 76, 7),
    ("nostanding", 30, 46, 11), ("parking", 30, 46, 11), ("cleaning", 30, 46, 11), ("loading", 30, 46, 11), ("bus", 30, 76, 9), ("busmap", 22, 60, 9),
    ("station", 160, 34, 6), ("exit", 60, 26, 8), ("closed", 60, 40, 8), ("hand", 30, 30, 9), ("count", 30, 30, 9), ("push", 13, 20, 14),
    ("mail_front", 40, 26, 11), ("mail_side", 40, 12, 11), ("mail_times", 16, 22, 14), ("relay", 34, 14, 10),
    ("news_a", 34, 40, 11), ("news_b", 34, 40, 11), ("news_c", 34, 40, 11), ("news_a_top", 36, 14, 10), ("news_b_top", 36, 14, 10), ("news_c_top", 36, 14, 10),
    ("muni", 30, 60, 10), ("muni_p", 34, 34, 8), ("meter_face", 14, 12, 16), ("cab_a", 22, 14, 12), ("cab_b", 14, 20, 12), ("sticker_a", 20, 14, 12), ("sticker_b", 14, 14, 12), ("tag_metal", 9, 5, 16),
    ("vestibule", 40, 30, 8), ("cafe_menu", 30, 42, 11),
]
SCREENS = [("ad_a", 70, 122, 8), ("ad_b", 70, 122, 8), ("tablet", 24, 32, 12), ("muni_lcd", 16, 9, 16), ("walkman", 30, 30, 10), ("bus_led", 40, 8, 12)]


def layout(cells, size):
    """Rows of cells, tallest first, all a little smaller until they fit. Returns name -> (left, top, right, bottom) in pixels."""
    for step in range(60):
        placed, x, y, row, scale = {}, 4, 4, 0, 1 - step * 0.01
        for name, w, h, k in sorted(cells, key=lambda c: (-c[2] * c[3], c[0])):
            a, b = round(w * k * scale), round(h * k * scale)
            if x + a + 4 > size:
                x, y, row = 4, y + row + 8, 0
            placed[name] = (x, y, x + a, y + b)
            x, row = x + a + 8, max(row, b)
        if y + row + 4 <= size:
            return placed
    raise ValueError("too many signs for one sheet")


CELLS, LIT = layout(SIGNS, SHEET), layout(SCREENS, 2048)


def where(name):
    """(u0, v0, u1, v1) with v upwards, as Blender has it."""
    cells = CELLS if name in CELLS else LIT
    size = SHEET if name in CELLS else 2048
    a, b, c, d = cells[name]
    return a / size, 1 - d / size, c / size, 1 - b / size


# ---------------------------------------------------------------- drawing helpers

def noise(shape, cell, seed, octaves=4):
    rng, out, weight = np.random.default_rng(seed), np.zeros(shape, np.float32), 0
    for n in range(octaves):
        h, w = max(2, round(shape[0] / cell * 2 ** n)), max(2, round(shape[1] / cell * 2 ** n))
        if h > shape[0] or w > shape[1]:
            break
        a = np.pad(rng.random((h, w)).astype(np.float32), 1, mode="wrap")
        big = Image.fromarray(a).resize((round(shape[1] * (w + 2) / w), round(shape[0] * (h + 2) / h)), Image.BICUBIC)
        b = np.asarray(big)
        dy, dx = (b.shape[0] - shape[0]) // 2, (b.shape[1] - shape[1]) // 2
        out += b[dy:dy + shape[0], dx:dx + shape[1]] * 0.5 ** n
        weight += 0.5 ** n
    return np.clip(out / weight, 0, 1)


def text(d, box, words, weight=800, fill="white", fit=1.0, size=None, align="m"):
    """One line of text, as large as the box allows."""
    x0, y0, x1, y1 = box
    s = size or 400
    while s > 5:
        f = font(s, weight)
        a = d.textbbox((0, 0), words, font=f)
        if a[2] - a[0] <= (x1 - x0) * fit and a[3] - a[1] <= (y1 - y0) * fit:
            break
        s = int(s * 0.94)
    x = {"m": (x0 + x1 - a[0] - a[2]) / 2, "l": x0 - a[0], "r": x1 - a[2]}[align]
    d.text((x, (y0 + y1 - a[1] - a[3]) / 2), words, font=f, fill=fill)


def plate(size, colour, border=None, inset=0.02, width=0.02, radius=0.06):
    im = Image.new("RGB", size, colour)
    d = ImageDraw.Draw(im)
    if border:
        k = min(size)
        d.rounded_rectangle((k * inset, k * inset, size[0] - k * inset, size[1] - k * inset), k * radius, outline=border, width=max(2, round(k * width)))
    return im, d


GREEN, RED, WHITE, BLACK, BLUE = "#0b5d3b", "#a8171f", "#e9e9e4", "#16171a", "#1f3f7a"


def draw_sign(name, w, h):
    s = (w, h)
    if name.startswith("name_"):
        words = {"marlow": ("Marlow", "St"), "quarry": ("E Quarry", "St"), "ferris": ("Ferris", "Av"), "harlan": ("Harlan", "Pl")}[name[5:]]
        im, d = plate(s, GREEN, WHITE, 0.05, 0.035, 0.12)
        text(d, (w * .06, h * .14, w * .76, h * .86), words[0], 700, WHITE, 0.94)
        text(d, (w * .78, h * .16, w * .93, h * .56), words[1], 700, WHITE)
        return im
    if name.startswith("oneway"):
        im, d = plate(s, BLACK)
        y0, y1, m = h * .16, h * .84, h * .5
        p = [(w * .97, m), (w * .80, h * .04), (w * .80, y0 + h * .06), (w * .04, y0 + h * .06), (w * .04, y1 - h * .06), (w * .80, y1 - h * .06), (w * .80, h * .96)]
        if name.endswith("_l"):
            p = [(w - x, y) for x, y in p]
        d.polygon(p, fill=WHITE)
        off = w * .05 if name.endswith("_l") else -w * .05
        text(d, (w * .17 + off, h * .3, w * .83 + off, h * .7), "ONE WAY", 800, BLACK, 0.96)
        return im
    if name == "stop":
        im, d = plate(s, RED)
        for k, c in ((0.0, WHITE), (0.028, RED)):
            r = w * (0.5 - k) / math.cos(math.pi / 8)
            d.polygon([(w / 2 + r * math.cos(math.pi / 8 + i * math.pi / 4), h / 2 + r * math.sin(math.pi / 8 + i * math.pi / 4)) for i in range(8)], fill=c)
        text(d, (w * .1, h * .33, w * .9, h * .67), "STOP", 800, WHITE)
        return im
    if name in ("nostanding", "loading"):
        im, d = plate(s, WHITE, RED, 0.03, 0.018)
        if name == "nostanding":
            text(d, (w * .1, h * .06, w * .9, h * .2), "NO", 800, RED)
            text(d, (w * .08, h * .22, w * .92, h * .36), "STANDING", 800, RED)
            d.rectangle((w * .06, h * .43, w * .94, h * .57), fill=RED)
            text(d, (w * .1, h * .45, w * .9, h * .55), "ANYTIME", 800, WHITE)
        else:
            text(d, (w * .08, h * .05, w * .92, h * .15), "TRUCK LOADING", 700, RED)
            text(d, (w * .1, h * .17, w * .9, h * .27), "ONLY", 800, RED)
            text(d, (w * .1, h * .33, w * .9, h * .42), "7AM - 6PM", 700, RED)
            text(d, (w * .08, h * .46, w * .92, h * .54), "MONDAY THRU FRIDAY", 600, RED)
        d.polygon([(w * .12, h * .72), (w * .3, h * .64), (w * .3, h * .69), (w * .7, h * .69), (w * .7, h * .64), (w * .88, h * .72), (w * .7, h * .80), (w * .7, h * .75), (w * .3, h * .75), (w * .3, h * .80)], fill=RED)
        text(d, (w * .2, h * .87, w * .8, h * .92), "DEPT OF STREETS", 600, RED)
        return im
    if name in ("parking", "cleaning"):
        c = "#0c6b3f" if name == "parking" else RED
        im, d = plate(s, WHITE, c, 0.03, 0.018)
        if name == "parking":
            text(d, (w * .08, h * .05, w * .36, h * .27), "2", 900, c)
            text(d, (w * .40, h * .06, w * .92, h * .15), "HOUR", 800, c)
            text(d, (w * .40, h * .17, w * .92, h * .26), "METERED", 800, c)
            text(d, (w * .08, h * .31, w * .92, h * .42), "PARKING", 800, c)
            text(d, (w * .1, h * .47, w * .9, h * .55), "8AM - 7PM", 700, c)
            text(d, (w * .1, h * .58, w * .9, h * .64), "EXCEPT SUNDAY", 600, c)
            d.polygon([(w * .86, h * .74), (w * .62, h * .67), (w * .62, h * .72), (w * .14, h * .72), (w * .14, h * .76), (w * .62, h * .76), (w * .62, h * .81)], fill=c)
            text(d, (w * .1, h * .85, w * .9, h * .92), "PAY AT MACHINE", 600, c)
        else:
            text(d, (w * .08, h * .05, w * .92, h * .15), "NO PARKING", 800, c)
            d.ellipse((w * .30, h * .19, w * .70, h * .19 + w * .4), outline=c, width=max(3, w // 30))
            d.line((w * .56, h * .22, w * .46, h * .37), fill=BLACK, width=max(3, w // 40))
            d.polygon([(w * .42, h * .36), (w * .52, h * .38), (w * .52, h * .43), (w * .38, h * .41)], fill=BLACK)
            d.line((w * .37, h * .23, w * .63, h * .41), fill=c, width=max(3, w // 30))
            text(d, (w * .06, h * .5, w * .94, h * .58), "8:30AM - 10AM", 700, c)
            text(d, (w * .1, h * .61, w * .9, h * .69), "TUES & FRI", 700, c)
            d.polygon([(w * .14, h * .79), (w * .32, h * .73), (w * .32, h * .77), (w * .68, h * .77), (w * .68, h * .73), (w * .86, h * .79), (w * .68, h * .85), (w * .68, h * .81), (w * .32, h * .81), (w * .32, h * .85)], fill=c)
        return im
    if name == "bus":
        im, d = plate(s, BLUE)
        d.ellipse((w * .2, h * .04, w * .8, h * .04 + w * .6), fill=WHITE)
        a = h * .04
        d.rounded_rectangle((w * .33, a + w * .13, w * .67, a + w * .43), w * .05, fill=BLUE)
        d.rectangle((w * .37, a + w * .17, w * .63, a + w * .29), fill=WHITE)
        for x in (.38, .56):
            d.ellipse((w * x, a + w * .39, w * (x + .07), a + w * .49), fill=BLUE)
        text(d, (w * .1, h * .31, w * .9, h * .39), "BUS STOP", 800, WHITE)
        for i, (line, way, c) in enumerate((("C12", "Ferris Av", "#2c62b8"), ("C40", "Harbor Loop", "#2c62b8"), ("X7", "Express", "#7b3fa0"))):
            y = h * (.44 + i * .13)
            d.rectangle((0, y, w, y + h * .115), fill=c)
            text(d, (w * .06, y + h * .02, w * .38, y + h * .095), line, 800, WHITE)
            text(d, (w * .42, y + h * .035, w * .95, y + h * .085), way, 600, WHITE, align="l")
        text(d, (w * .08, h * .87, w * .92, h * .93), "Stop 40 1187", 600, WHITE)
        return im
    if name == "busmap":
        im, d = plate(s, WHITE)
        d.rectangle((0, 0, w, h * .08), fill="#2c62b8")
        text(d, (w * .05, h * .01, w * .95, h * .07), "C12  C40", 700, WHITE)
        r = random.Random(4)
        x = w * .3
        for i in range(17):
            y = h * (.12 + i * .034)
            d.line((x, y, x, y + h * .034), fill="#2c62b8", width=5)
            d.ellipse((x - 6, y - 6, x + 6, y + 6), fill=WHITE, outline="#2c62b8", width=3)
            d.line((x + 16, y, x + 16 + r.randint(30, 90), y), fill="#555555", width=3)
        for i in range(12):
            y = h * (.74 + i * .02)
            for j in range(6):
                d.line((w * (.08 + j * .145), y, w * (.08 + j * .145) + w * .09, y), fill="#444444", width=2)
        return im
    if name in ("station", "exit", "closed", "vestibule"):
        im, d = plate(s, BLACK if name != "closed" else "#d8a71c")
        if name == "station":
            d.rectangle((0, h * .1, w, h * .13), fill=WHITE)
            text(d, (w * .04, h * .24, w * .70, h * .62), "Harlan Pl Station", 700, WHITE, align="l")
            text(d, (w * .04, h * .68, w * .60, h * .88), "Uptown and Harbor", 600, WHITE, align="l")
            for i, (t, c) in enumerate((("H", "#13806f"), ("K", "#13806f"), ("4", "#8a3f9c"))):
                x = w * (.76 + i * .078)
                d.regular_polygon((x, h * .5, h * .22), 4, 45, fill=c)
                text(d, (x - h * .13, h * .37, x + h * .13, h * .63), t, 800, WHITE)
        elif name == "exit":
            text(d, (w * .1, h * .2, w * .9, h * .8), "Entrance", 700, WHITE)
        elif name == "closed":
            d.rectangle((w * .03, h * .05, w * .97, h * .95), outline=BLACK, width=4)
            text(d, (w * .08, h * .12, w * .92, h * .44), "ENTRANCE", 800, BLACK)
            text(d, (w * .08, h * .46, w * .92, h * .72), "CLOSED", 900, BLACK)
            text(d, (w * .08, h * .76, w * .92, h * .88), "Use Ferris Av entrance", 600, BLACK)
        else:
            text(d, (w * .1, h * .1, w * .9, h * .45), "No smoking", 600, WHITE)
        return im
    if name in ("hand", "count"):
        im, d = plate(s, "#0b0b0c")
        return im
    if name == "push":
        im, d = plate(s, "#d9b23a", BLACK, 0.04, 0.03)
        text(d, (w * .1, h * .06, w * .9, h * .16), "TO CROSS", 800, BLACK)
        text(d, (w * .1, h * .18, w * .9, h * .26), "PUSH BUTTON", 700, BLACK)
        d.polygon([(w * .5, h * .9), (w * .3, h * .68), (w * .42, h * .68), (w * .42, h * .4), (w * .58, h * .4), (w * .58, h * .68), (w * .7, h * .68)], fill=BLACK)
        return im
    if name.startswith("mail"):
        im, d = plate(s, "#1c3f86" if name != "mail_times" else WHITE)
        if name == "mail_front":
            text(d, (w * .08, h * .08, w * .92, h * .42), "CITY POST", 800, WHITE)
            d.rectangle((0, h * .52, w, h * .6), fill="#c9ccd0")
            d.rectangle((0, h * .64, w, h * .69), fill="#b03a2e")
            text(d, (w * .1, h * .76, w * .9, h * .94), "LETTERS ONLY", 700, WHITE)
        elif name == "mail_side":
            text(d, (w * .06, h * .15, w * .94, h * .85), "CITY POST", 800, WHITE)
        else:
            text(d, (w * .1, h * .05, w * .9, h * .15), "Collection times", 700, BLACK)
            for i in range(9):
                d.line((w * .12, h * (.25 + i * .07), w * (.5 + .3 * (i % 3) / 2), h * (.25 + i * .07)), fill="#333333", width=3)
                d.line((w * .7, h * (.25 + i * .07), w * .88, h * (.25 + i * .07)), fill="#333333", width=3)
        return im
    if name == "relay":
        im, d = plate(s, "#33402f")
        text(d, (w * .05, h * .15, w * .95, h * .85), "RELAY 1187", 700, "#c9ccc0")
        return im
    if name.startswith("news_"):
        which = name[5]
        title = {"a": "Marlow Post", "b": "CITY DAILY", "c": "Weekender"}[which]
        ink = {"a": WHITE, "b": "#f3d34a", "c": WHITE}[which]
        ground = {"a": "#1b3f73", "b": "#9b1c22", "c": "#1f6a4a"}[which]
        if name.endswith("_top"):
            im, d = plate(s, ground)
            text(d, (w * .05, h * .1, w * .95, h * .72), title, 800, ink)
            text(d, (w * .2, h * .74, w * .8, h * .94), "FREE" if which == "c" else "25 cents x 8", 600, WHITE)
            return im
        im, d = plate(s, "#ddd9cc")
        text(d, (w * .04, h * .03, w * .96, h * .14), title, 800, BLACK)
        d.line((w * .04, h * .16, w * .96, h * .16), fill=BLACK, width=2)
        head = {"a": ("Harbor bridge", "reopens Friday"), "b": ("HEAT WAVE", "LAST ONE?"), "c": ("50 rooftops", "to see tonight")}[which]
        text(d, (w * .04, h * .18, w * .96, h * .28), head[0], 800, BLACK)
        text(d, (w * .04, h * .29, w * .96, h * .38), head[1], 800, BLACK)
        photo = Image.fromarray((noise((max(8, int(h * .3)), max(8, int(w * .6))), 40, ord(which)) * 170 + 30).astype(np.uint8)).convert("RGB")
        im.paste(photo, (int(w * .04), int(h * .42)))
        for col in range(3):
            for i in range(24 if col == 2 else 9):
                x, y = w * (.04 + col * .32), h * ((.42 if col == 2 else .76) + i * .023)
                d.line((x, y, x + w * .27, y), fill="#77746a", width=2)
        return im
    if name == "muni":
        im, d = plate(s, "#2b2f33")
        d.rounded_rectangle((w * .1, h * .03, w * .9, h * .24), 6, fill="#0d1210", outline="#7d8488", width=3)
        text(d, (w * .1, h * .26, w * .9, h * .31), "PAY HERE", 800, "#e8c33b")
        for r in range(4):
            for c in range(3):
                x, y = w * (.12 + c * .15), h * (.35 + r * .065)
                d.rounded_rectangle((x, y, x + w * .11, y + h * .05), 3, fill="#c7cacc")
        d.rounded_rectangle((w * .62, h * .34, w * .9, h * .39), 3, fill="#0a0a0a", outline="#8fd06a", width=3)
        d.rounded_rectangle((w * .66, h * .44, w * .86, h * .455), 3, fill="#050505")
        for i, c in enumerate(("#2f9e4f", "#b72a2a", "#d2a21f")):
            d.ellipse((w * (.64 + i * .09), h * .5, w * (.71 + i * .09), h * .535), fill=c)
        d.rounded_rectangle((w * .14, h * .66, w * .86, h * .76), 4, fill="#101214", outline="#7d8488", width=3)
        for i in range(6):
            d.line((w * .12, h * (.82 + i * .025), w * (.6 + .05 * (i % 4)), h * (.82 + i * .025)), fill="#aab0b2", width=2)
        return im
    if name == "muni_p":
        im, d = plate(s, "#0c6b3f", WHITE, 0.04, 0.03)
        text(d, (w * .15, h * .08, w * .85, h * .66), "P", 900, WHITE)
        text(d, (w * .1, h * .72, w * .9, h * .9), "PAY HERE", 700, WHITE)
        return im
    if name == "meter_face":
        im, d = plate(s, "#c9cbc9")
        d.pieslice((w * .06, h * .08, w * .94, h * 1.3), 180, 360, fill="#e9e6d8", outline=BLACK, width=3)
        for i in range(9):
            a = math.pi * (1 + i / 8)
            d.line((w * .5 + w * .33 * math.cos(a), h * .69 + w * .33 * math.sin(a), w * .5 + w * .41 * math.cos(a), h * .69 + w * .41 * math.sin(a)), fill=BLACK, width=3)
        d.rectangle((w * .3, h * .3, w * .7, h * .5), fill=RED)
        text(d, (w * .32, h * .32, w * .68, h * .48), "EXPIRED", 800, WHITE)
        return im
    if name == "cab_a":
        im, d = plate(s, "#d9b23a", BLACK, 0.05, 0.03)
        d.polygon([(w * .2, h * .2), (w * .06, h * .76), (w * .34, h * .76)], outline=BLACK, width=4)
        text(d, (w * .16, h * .4, w * .24, h * .72), "!", 900, BLACK)
        text(d, (w * .4, h * .2, w * .94, h * .45), "HIGH", 800, BLACK)
        text(d, (w * .4, h * .52, w * .94, h * .78), "VOLTAGE", 800, BLACK)
        return im
    if name == "cab_b":
        im, d = plate(s, WHITE)
        text(d, (w * .06, h * .05, w * .94, h * .2), "Signals 40-18", 700, BLACK)
        for i in range(9):
            d.line((w * .1, h * (.3 + i * .07), w * (.55 + .1 * (i % 4)), h * (.3 + i * .07)), fill="#444444", width=2)
        return im
    if name == "sticker_a":
        im, d = plate(s, "#e2512b")
        text(d, (w * .06, h * .1, w * .94, h * .6), "NOISE TAX", 900, "#f5efe0")
        text(d, (w * .1, h * .65, w * .9, h * .88), "live every thursday", 600, "#f5efe0")
        return im
    if name == "sticker_b":
        im, d = plate(s, "#151515")
        d.ellipse((w * .12, h * .12, w * .88, h * .88), fill="#f0ede4")
        text(d, (w * .2, h * .35, w * .8, h * .65), "huh?", 900, "#151515")
        return im
    if name == "tag_metal":
        im, d = plate(s, "#8d8f90", BLACK, 0.06, 0.03)
        text(d, (w * .1, h * .2, w * .9, h * .8), "40 1187", 700, BLACK)
        return im
    if name == "cafe_menu":
        im, d = plate(s, "#20262a")
        text(d, (w * .1, h * .04, w * .9, h * .14), "today", 600, "#f1ecdc")
        for i in range(10):
            y = h * (.22 + i * .07)
            d.line((w * .1, y, w * (.4 + .12 * (i % 3)), y), fill="#cfc9b8", width=4)
            d.line((w * .8, y, w * .9, y), fill="#cfc9b8", width=4)
        return im
    raise KeyError(name)


def draw_screen(name, w, h):
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    y, x = y / h, x / w
    if name == "ad_a":  # an evening sky over a row of roofs
        c = np.stack([0.98 - 0.75 * y ** 0.7 * 0.2 - 0.6 * (1 - y), 0.45 + 0.25 * y - 0.25 * (1 - y), 0.55 - 0.25 * y], -1)
        im = Image.fromarray((np.clip(c, 0, 1) * 255).astype(np.uint8))
        d, r, at = ImageDraw.Draw(im), random.Random(3), 0
        while at < w:
            wide, high = r.randint(24, 80), r.uniform(.12, .42)
            d.rectangle((at, h * (1 - high), at + wide, h), fill="#2a1836")
            for i in range(int(wide / 12)):
                for j in range(int(high * h / 18)):
                    if r.random() < .25:
                        d.rectangle((at + 4 + i * 12, h * (1 - high) + 8 + j * 18, at + 9 + i * 12, h * (1 - high) + 16 + j * 18), fill="#ffd98a")
            at += wide
        text(d, (w * .08, h * .07, w * .92, h * .17), "Stay up.", 900, "#fff4e0", align="l")
        text(d, (w * .08, h * .18, w * .92, h * .24), "Rooftop nights, all summer", 600, "#fff4e0", align="l")
        return im
    if name == "ad_b":
        c = np.stack([0.05 + 0.1 * y, 0.35 + 0.35 * (1 - y), 0.42 + 0.35 * (1 - y)], -1)
        im = Image.fromarray((np.clip(c, 0, 1) * 255).astype(np.uint8))
        d = ImageDraw.Draw(im)
        d.ellipse((w * .18, h * .30, w * .82, h * .30 + w * .64), fill="#f6d04d")
        d.ellipse((w * .28, h * .30 + w * .10, w * .72, h * .30 + w * .54), fill="#6b3a1e")
        d.arc((w * .70, h * .30 + w * .18, w * 1.0, h * .30 + w * .46), 270, 90, fill="#f6d04d", width=22)
        text(d, (w * .08, h * .07, w * .92, h * .17), "Good morning,", 800, "#ffffff", align="l")
        text(d, (w * .08, h * .17, w * .92, h * .26), "neighbor.", 800, "#ffffff", align="l")
        text(d, (w * .08, h * .86, w * .92, h * .92), "HARLAN COFFEE", 800, "#ffffff", align="l")
        return im
    if name == "tablet":
        im = Image.new("RGB", (w, h), "#0e2a4a")
        d = ImageDraw.Draw(im)
        for i in range(6):
            a, b = i % 2, i // 2
            d.rounded_rectangle((w * (.08 + a * .44), h * (.2 + b * .22), w * (.48 + a * .44), h * (.38 + b * .22)), 8, fill=("#2f8f83", "#c4682b", "#3767b0", "#8a4aa0", "#b03a3a", "#6f8f2f")[i])
        text(d, (w * .08, h * .05, w * .92, h * .15), "Hello!", 700, "#ffffff", align="l")
        return im
    if name == "muni_lcd":
        im = Image.new("RGB", (w, h), "#7fa35a")
        d = ImageDraw.Draw(im)
        text(d, (w * .06, h * .1, w * .94, h * .5), "INSERT CARD", 700, "#12200c")
        text(d, (w * .06, h * .55, w * .94, h * .9), "09:42 PM", 700, "#12200c")
        return im
    if name == "bus_led":
        im = Image.new("RGB", (w, h), "#080604")
        text(ImageDraw.Draw(im), (w * .04, h * .1, w * .96, h * .9), "C12  4 min", 700, "#ffa21a")
        return im
    if name == "walkman":  # the raised hand and the seconds, in dots of light
        im = Image.new("RGB", (w, h), "#050505")
        shape = Image.new("L", (w, h), 0)
        d = ImageDraw.Draw(shape)
        d.rounded_rectangle((w * .10, h * .46, w * .42, h * .86), w * .07, fill=255)
        for i, top in enumerate((.26, .17, .15, .22)):
            a = w * (.105 + i * .082)
            d.rounded_rectangle((a, h * top, a + w * .062, h * .6), w * .03, fill=255)
        d.line((w * .42, h * .70, w * .52, h * .50), fill=255, width=int(w * .07))
        digits = Image.new("L", (w, h), 0)
        text(ImageDraw.Draw(digits), (w * .56, h * .2, w * .96, h * .84), "11", 800, 255)
        dots = Image.new("L", (w, h), 0)
        dd, step = ImageDraw.Draw(dots), w / 34
        for i in range(34):
            for j in range(34):
                dd.ellipse((i * step + step * .12, j * step + step * .12, i * step + step * .88, j * step + step * .88), fill=255)
        both = ImageChops.multiply(ImageChops.lighter(shape, digits), dots)
        return Image.composite(Image.new("RGB", (w, h), "#ff6a14"), im, both)
    raise KeyError(name)


# ---------------------------------------------------------------- sheets

def draw_signs():
    sheet, rough = Image.new("RGB", (SHEET, SHEET), "#8b8d8e"), Image.new("L", (SHEET, SHEET), 120)
    for name, w, h, k in SIGNS:
        box = CELLS[name]
        im = draw_sign(name, box[2] - box[0], box[3] - box[1])
        # Neighbours on the sheet must not shine through at the rim of a plate.
        sheet.paste(im.resize((im.width + 8, im.height + 8)), (box[0] - 4, box[1] - 4))
        sheet.paste(im, box[:2])
    a = np.asarray(sheet).astype(np.float32) / 255
    wide, fine, streak = noise((SHEET, SHEET), 260, 1, 5), noise((SHEET, SHEET), 22, 2, 4), noise((SHEET // 24, SHEET), 9, 3, 3)
    streak = np.asarray(Image.fromarray(streak).resize((SHEET, SHEET), Image.BICUBIC))
    dirt = np.clip((wide - 0.42) * 1.4, 0, 1) * 0.30 + np.clip((streak - 0.55) * 3, 0, 1) * 0.28 + np.clip((fine - 0.62) * 4, 0, 1) * 0.16
    for box in CELLS.values():  # grime gathers along the lower rim and around the bolts
        l, t, r, b = box
        y = np.linspace(0, 1, b - t)[:, None]
        dirt[t:b, l:r] += np.clip((y - 0.9) * 10, 0, 1) * 0.16 * (0.5 + fine[t:b, l:r])
    a = a * (1 - dirt[..., None] * np.array([0.72, 0.78, 0.86])) + dirt[..., None] * np.array([0.05, 0.045, 0.04])
    rng = random.Random(9)
    scratch = Image.new("L", (SHEET, SHEET), 0)
    d = ImageDraw.Draw(scratch)
    for _ in range(420):
        x, y, long, turn = rng.random() * SHEET, rng.random() * SHEET, rng.uniform(8, 70), rng.uniform(-0.5, 0.5) + rng.choice((0, 1.5))
        d.line((x, y, x + long * math.cos(turn), y + long * math.sin(turn)), fill=rng.randint(60, 200), width=1)
    s = np.asarray(scratch).astype(np.float32)[..., None] / 255 * 0.5
    a = a * (1 - s) + np.array([0.62, 0.62, 0.6]) * s
    Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)).save(OUT / "Signs_color.jpg", quality=92, subsampling=0)
    rough = np.clip(0.42 + dirt * 0.9 + (fine - .5) * .1, 0, 1)
    orm = np.stack([np.ones_like(rough), rough, np.zeros_like(rough)], -1)
    Image.fromarray((orm * 255).astype(np.uint8)).resize((1024, 1024), Image.LANCZOS).save(OUT / "Signs_orm.jpg", quality=85)
    lit = Image.new("RGB", (2048, 2048), "black")
    for name, *_ in SCREENS:
        box = LIT[name]
        lit.paste(draw_screen(name, box[2] - box[0], box[3] - box[1]), box[:2])
    lit.save(OUT / "Screens_color.jpg", quality=90)


def draw_metal():
    """Painted sheet metal without a colour of its own: the paint is light grey for any tint, scratches and rust stay warm."""
    url = json.loads(get("https://api.polyhaven.com/files/green_metal_rust"))["Diffuse"]["2k"]["jpg"]["url"]
    a = np.asarray(Image.open(io.BytesIO(get(url))).convert("RGB").resize((1024, 1024), Image.LANCZOS)).astype(np.float32) / 255
    light = a @ np.array([0.3, 0.6, 0.1], np.float32)
    middle = float(np.median(light))
    warm = np.clip((a[..., 0] - a[..., 1] * 0.92) * 9, 0, 1)[..., None]
    paint = np.clip(0.78 * (light / middle) ** 1.15, 0, 1)[..., None] * np.ones(3, np.float32)
    rust = np.clip(a * np.array([1.9, 1.25, 0.9]), 0, 1)
    Image.fromarray(((paint * (1 - warm) + rust * warm) * 255 + .5).astype(np.uint8)).save(OUT / "Metal_color.jpg", quality=90)


def get(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "asset-fetch/1.0"}), timeout=120) as answer:
        return answer.read()


POLE = (640, 2560)  # 62.5 x 250 cm, once around a pole and up to where hands reach


def draw_poles():
    w, h = POLE
    fine, wide = noise((h, w), 14, 11, 3), noise((h, w), 220, 12, 4)
    lines = np.asarray(Image.fromarray(noise((h // 40, w), 10, 13, 3)).resize((w, h), Image.BICUBIC))
    grey = 0.52 + (wide - .5) * .16 + (fine - .5) * .07 - np.clip((lines - .56) * 2.2, 0, 1) * .16
    base = grey[..., None] * np.array([0.985, 1.0, 1.0], np.float32)
    rough = 0.55 + (fine - .5) * .2 + np.clip((lines - .56) * 2, 0, 1) * .2
    rng = np.random.default_rng(5)
    spots = np.zeros((h, w), np.float32)
    for _ in range(46):  # rust breaks through the paint and runs down
        y, x, r = rng.integers(0, h), rng.integers(0, w), rng.uniform(1.5, 5)
        long = int(rng.uniform(20, 160))
        for i in range(-6, long):
            yy = (y + i) % h
            reach = r * (1 if i < 6 else 0.6 * (1 - i / long))
            xs = np.arange(-7, 8)
            spots[yy, (x + xs) % w] = np.maximum(spots[yy, (x + xs) % w], np.clip(reach - np.abs(xs) + .5, 0, 1) * (1 if i < 6 else .45 * (1 - i / long)))
    rust = np.array([0.36, 0.17, 0.075], np.float32) * (0.7 + 0.6 * fine[..., None])

    def save(name, colour, dull, metal):
        Image.fromarray((np.clip(colour, 0, 1) * 255 + .5).astype(np.uint8)).save(OUT / f"{name}_color.jpg", quality=90)
        orm = np.stack([np.ones_like(dull), np.clip(dull, 0, 1), metal], -1)
        Image.fromarray((orm * 255 + .5).astype(np.uint8)).resize((w // 2, h // 2), Image.LANCZOS).save(OUT / f"{name}_orm.jpg", quality=85)

    plain = base * (1 - spots[..., None] * .8) + rust * spots[..., None] * .8
    save("Pole", plain, rough + spots * .3, np.zeros((h, w), np.float32))
    # The foot of the pole. Row 0 of the picture is its top, 250 cm up.
    up = (np.arange(h)[::-1] / h * 250)[:, None]
    eaten = np.clip((wide * 20 + fine * 16 - 5 - up) / 5, 0, 1) * np.clip(1.1 - up / 34, 0, 1)
    splash = np.clip(1 - up / 75, 0, 1) ** 1.5 * (0.35 + 0.5 * wide)
    foot = plain * (1 - splash[..., None] * .75) + np.array([0.07, 0.062, 0.05]) * splash[..., None] * .75
    foot = foot * (1 - eaten[..., None]) + rust * eaten[..., None]
    dull = rough + eaten * .35 + splash * .25
    im, matte = Image.fromarray((np.clip(foot, 0, 1) * 255).astype(np.uint8)), Image.fromarray((np.clip(dull, 0, 1) * 255).astype(np.uint8))
    r, k = random.Random(21), h / 250
    d = ImageDraw.Draw(im)
    for _ in range(5):  # glue and paper of flyers that were torn off
        x, y, a, b = r.randint(0, w - 200), int(h - r.uniform(110, 215) * k), int(r.uniform(16, 22) * k), int(r.uniform(18, 28) * k)
        torn = Image.fromarray(((noise((b, a), 34, r.randint(0, 999), 4) > r.uniform(.44, .56)) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(.6))
        paper = Image.new("RGB", (a, b), r.choice(("#cfcabb", "#d8d4c8", "#bfb9a6")))
        pd = ImageDraw.Draw(paper)
        for i in range(r.randint(3, 8)):
            pd.line((a * .1, b * (.12 + i * .1), a * r.uniform(.5, .9), b * (.12 + i * .1)), fill="#4a4740", width=r.choice((2, 2, 4)))
        im.paste(paper, (x, y), torn)
        for cx, cy in ((x, y), (x + a - 26, y), (x, y + b - 14), (x + a - 26, y + b - 14)):
            if r.random() < .7:
                d.rectangle((cx, cy, cx + 30, cy + 15), fill=r.choice(("#b9ad86", "#8f8a7a", "#a8a18a")))
    words = ("NOISE TAX", "KEEP LEFT", "huh?", "VOID CLUB", "MOVERS 24H", "TAPE HEADS", "GUITAR LESSONS", "nite owls", "WE BUY GOLD", "RADIO 91")
    for _ in range(26):
        a, b = r.choice(((70, 46), (60, 60), (92, 40), (46, 78), (54, 54)))
        ground, ink = r.choice((("#d9d5c7", "#1a1a1a"), ("#151515", "#e8e4d8"), ("#b5301f", "#f1ead8"), ("#e0b63a", "#1b1b1b"), ("#2b5f8f", "#efeade"), ("#3a7d55", "#efeade"), ("#c65a8a", "#1b1b1b")))
        s = Image.new("RGB", (a, b), ground)
        sd = ImageDraw.Draw(s)
        if r.random() < .25:
            sd.ellipse((a * .2, b * .15, a * .8, b * .85), fill=ink)
        else:
            text(sd, (4, b * .15, a - 4, b * (.85 if r.random() < .5 else .55)), r.choice(words), 900, ink)
        fade = r.uniform(.55, 1)
        s = Image.blend(Image.new("RGB", (a, b), "#8f8f8c"), s, fade)
        mask = Image.new("L", (a, b), 255)
        if r.random() < .45:  # half scraped off
            mask = Image.fromarray(((noise((b, a), 26, r.randint(0, 999), 3) > r.uniform(.35, .5)) * 255).astype(np.uint8))
        turn = r.uniform(-14, 14)
        s, mask = s.rotate(turn, expand=True, resample=Image.BICUBIC), mask.rotate(turn, expand=True, resample=Image.BICUBIC)
        x, y = r.randint(0, w - s.width), int(h - r.triangular(95, 235, 160) * k)
        im.paste(s, (x, y), mask)
        matte.paste(r.randint(80, 170), (x, y, x + s.width, y + s.height), mask)
    for _ in range(4):  # felt pen
        x, y, c = r.randint(30, w - 160), int(h - r.uniform(120, 200) * k), r.choice(("#101010", "#14213f", "#5a1220", "#d8d8d4"))
        p = [(x, y)]
        for i in range(r.randint(7, 12)):
            p.append((p[-1][0] + r.randint(-10, 26), y + r.randint(-34, 34)))
        d.line(p, fill=c, width=r.choice((3, 5, 6)), joint="curve")
    grime = np.clip((noise((h, w), 60, 77, 4) - .45) * 1.6, 0, 1)[..., None] * .35
    a = np.asarray(im).astype(np.float32) / 255 * (1 - grime) + np.array([.1, .09, .08]) * grime
    top = np.clip((up - 236) / 12, 0, 1)[..., None]  # goes over into the plain picture without a seam
    a = a * (1 - top) + plain * top
    m = np.asarray(matte).astype(np.float32) / 255 * (1 - top[..., 0]) + rough * top[..., 0]
    save("PoleFoot", a, m, np.zeros((h, w), np.float32))


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    draw_metal()
    draw_poles()
    draw_signs()
    for p in sorted(OUT.glob("*.jpg")):
        print(p.name, Image.open(p).size, p.stat().st_size // 1024, "KB")


if __name__ == "__main__":
    main()
