"""What offices, lobbies, server rooms, corridors and every ceiling and wall are fitted with, modelled by ourselves for the set `work`.

Centimetres, z up, y towards whoever uses the thing. Things on a wall have their back at y = 0 and their origin in the middle
of it, things under a ceiling hang down from z = 0.
"""
import math
import pathlib
import random
import tempfile

import bmesh
import mathutils
from PIL import Image, ImageDraw, ImageFilter, ImageFont

from props_lib import Look, Shape, V, around
from props_shapes import BLACK, CHROME, RUBBER, STEEL, STEEL_X, _hinge, _lever, painted

# ---------------------------------------------------------------- helpers


def coat(colour, rough=0.45, **more):
    """Powder coating of a few years: hardly worn. `grime` is only for what stands on a floor, it counts from z = 0."""
    return painted(colour, rough, **{"wear": 0.12, "under": "#8c8c8a", "dirt": 0.3, "vary": 0.03, "grit": 0.08, "grime": 0.0, **more})


def wood(tex, name="oak", tone="#ffffff", rough=0.45, **more):
    """Veneer under clear lacquer, at its real size."""
    return Look(tone, rough, picture=tex[name], picture_cm={"oak": 183, "walnut": 100}[name], grit=0.06, **{"vary": 0.05, "wear": 0.1, "wear_colour": "#b8966c", "wear_rough": 0.6, "grime": 0.15, **more})


PLASTIC = Look("#dcdad3", 0.4, grit=0.05, grit_size=0.12, vary=0.02, dirt=0.35, smudge=0.12)
GAP = Look("#0b0b0c", 0.9)
ALU = Look("#a9acae", 0.42, 0.95, vary=0.03, dirt=0.25, smudge=0.1)
ZINC = Look("#9da1a3", 0.46, 0.9, vary=0.12, dirt=0.35, smudge=0.2)
BRASS = Look("#a8853f", 0.3, 1.0, dirt=0.4, smudge=0.2)


def rounded(box, r, n=3):
    """The outline of a rectangle (x0, y0, x1, y1) with round corners."""
    x0, y0, x1, y1 = box
    out = []
    for cx, cy, a0 in ((x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180), (x1 - r, y0 + r, 270)):
        out += [(cx + r * math.cos(math.radians(a0 + 90 * k / n)), cy + r * math.sin(math.radians(a0 + 90 * k / n))) for k in range(n + 1)]
    return out


def circle(cx, cy, r, n):
    return [(cx + r * math.cos(2 * math.pi * k / n), cy + r * math.sin(2 * math.pi * k / n)) for k in range(n)]


def square(cx, cy, hx, hy, n):
    """A rectangle with a point at each of the n angles of `circle`, so that the two can be joined. n is a multiple of 8."""
    out = []
    for k in range(n):
        c, s = math.cos(2 * math.pi * k / n), math.sin(2 * math.pi * k / n)
        t = min(hx / max(abs(c), 1e-9), hy / max(abs(s), 1e-9))
        out.append((cx + c * t, cy + s * t))
    return out


def skin(s, loops, material, caps=(False, True), ring=False, **more):
    """A skin over loops with equally many points in space. `ring` joins the last with the first."""
    bm = bmesh.new()
    loops = [[bm.verts.new(p) for p in loop] for loop in loops]
    n = len(loops[0])
    for one, two in list(zip(loops, loops[1:])) + ([(loops[-1], loops[0])] if ring else []):
        for i in range(n):
            bm.faces.new((one[i], one[(i + 1) % n], two[(i + 1) % n], two[i]))
    if caps[0] and not ring:
        bm.faces.new(loops[0])
    if caps[1] and not ring:
        bm.faces.new(loops[-1])
    return s.add(bm, material, **more)


def loft(s, rows, material, axis="y", caps=(False, True), ring=False, **more):
    """A skin over flat outlines, given as (height along axis, outline)."""
    a = "xyz".index(axis)
    return skin(s, [[(*p[:a], h, *p[a:]) for p in outline] for h, outline in rows], material, caps, ring, **more)


def slab(s, box, r, lo, hi, material, axis="y", soft=0.1, hole=None, hole_r=0.05, n=3, back=False, **more):
    """A plate with round corners and a soft edge around its front, which is at `hi`. `hole` goes right through. The side at `lo` lies on something and stays open."""
    k = 1 if hi > lo else -1
    grow = lambda b, i: (b[0] + i, b[1] + i, b[2] - i, b[3] - i)
    rows = [(lo, rounded(box, r, n)), (hi - k * soft, rounded(box, r, n)), (hi, rounded(grow(box, soft), max(r - soft, 0.01), n))]
    if hole:
        rows += [(hi, rounded(grow(hole, -soft), hole_r + soft, n)), (hi - k * soft, rounded(hole, hole_r, n)), (lo, rounded(hole, hole_r, n))]
    return loft(s, rows, material, axis, (back, not hole), ring=bool(hole and back), **more)


def screw(s, at, axis="y", side=1, r=0.35, material="steel", turn=0.6):
    """A screw's head with a slot."""
    k = side * r
    s.lathe(at, [(r, 0), (r * 0.9, k * 0.3), (r * 0.5, k * 0.42), (0, k * 0.42)], material, 10, axis)
    lo, hi, a = [-r * 0.75, -r * 0.1, k * 0.3], [r * 0.75, r * 0.1, k * 0.46], "xyz".index(axis)
    order = {0: (2, 0, 1), 1: (0, 2, 1), 2: (0, 1, 2)}[a]
    lo, hi = [lo[i] for i in order], [hi[i] for i in order]
    lo, hi = [min(p, q) for p, q in zip(lo, hi)], [max(p, q) for p, q in zip(lo, hi)]
    s.box([p + q for p, q in zip(at, lo)], [p + q for p, q in zip(at, hi)], "gap", 0, turn=(axis, math.degrees(turn), at))


def swing(s, matrix, made=()):
    """Moves everything that is not in `made`; the matrix is in centimetres and in the axes of the layout."""
    p = mathutils.Matrix.Diagonal((0.01, -0.01, 0.01, 1))
    m = p @ matrix @ p.inverted()
    for parts in s.parts.values():
        for o in parts:
            if o not in made:
                o.data.transform(m)


def turned(axis, degrees):
    return mathutils.Matrix.Rotation(math.radians(degrees), 4, axis.upper())


def shift(x, y, z):
    return mathutils.Matrix.Translation((x, y, z))


def spread(o, where):
    """Sets the picture's coordinates of a part by a function of the point in centimetres."""
    uv = o.data.uv_layers["src"].uv
    for loop in o.data.loops:
        p = o.data.vertices[loop.vertex_index].co
        uv[loop.index].vector = where(p.x * 100, -p.y * 100, p.z * 100)


def font(size, weight="SemiBold"):
    for name in (f"/usr/share/fonts/opentype/inter/Inter-{weight}.otf", "DejaVuSans-Bold.ttf" if weight != "Regular" else "DejaVuSans.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default(size)


def art(name, image):
    """Keeps a picture that we drew where a Look can find it."""
    folder = pathlib.Path(tempfile.gettempdir()) / "peak_work_art"
    folder.mkdir(exist_ok=True)
    path = folder / f"{name}.png"
    image.convert("RGB").save(path)
    return path


def faded(path, keep, mean, contrast=1.0):
    """A picture with only a part `keep` of its colour, brought to another average: one veneer or cloth serves as several."""
    from PIL import ImageStat

    i = Image.open(path).convert("RGB")
    i = Image.blend(i.convert("L").convert("RGB"), i, keep)
    now = ImageStat.Stat(i).mean
    bands = [c.point([max(0, min(255, round(m + (v - n) * m / n * contrast))) for v in range(256)]) for c, m, n in zip(i.split(), mean, now)]
    return art("_".join(map(str, (pathlib.Path(path).stem, keep, *mean))), Image.merge("RGB", bands))


def drawing(w, h, colour, fine=2):
    """A picture and a pen for it that works `fine` times larger: finish it with `done`."""
    i = Image.new("RGB", (w * fine, h * fine), colour)
    return i, ImageDraw.Draw(i)


def done(image, fine=2):
    return image.resize((image.width // fine, image.height // fine), Image.LANCZOS)


# ---------------------------------------------------------------- pictures


def _waves(n, cells, rng, octaves, gain):
    """Smooth noise between 0 and 1 that repeats at the edges of a picture of n by n."""
    import numpy

    x = numpy.arange(n)
    out, total = 0, 0
    for k in range(octaves):
        many = cells * 2**k
        g = rng.random((many, many))
        i, f = x * many // n, (x * many / n) % 1
        j, f = (i + 1) % many, f * f * f * (f * (f * 6 - 15) + 10)
        fy, fx = f[:, None], f[None, :]
        out = out + gain**k * ((g[numpy.ix_(i, i)] * (1 - fx) + g[numpy.ix_(i, j)] * fx) * (1 - fy) + (g[numpy.ix_(j, i)] * (1 - fx) + g[numpy.ix_(j, j)] * fx) * fy)
        total += gain**k
    return out / total


def marble_picture(seed=3, n=1024):
    """White marble with grey veins and a few brown ones, without a seam."""
    import numpy

    rng = numpy.random.default_rng(seed)
    y, x = numpy.mgrid[0:n, 0:n] / n
    i = numpy.ones((n, n, 3)) * numpy.array((224.0, 222.0, 217.0))
    i *= (1 - 0.13 * numpy.clip((_waves(n, 3, rng, 5, 0.5) - 0.45) * 3.2, 0, 1))[..., None]
    for (a, b), width, strength, colour, warp in (((1, 2), 0.05, 0.8, (120, 121, 125), 1.5), ((2, 1), 0.022, 0.5, (120, 121, 125), 1.9), ((2, 3), 0.02, 0.45, (128, 126, 124), 2.0), ((3, -1), 0.012, 0.3, (168, 150, 122), 1.8)):
        bend, where, thick = _waves(n, 2, rng, 5, 0.42), _waves(n, 4, rng, 3, 0.5), _waves(n, 5, rng, 3, 0.5)
        d = numpy.abs(numpy.sin(math.pi * (a * x + b * y) + warp * (bend - 0.5) * 2 * math.pi)) / (width * (0.35 + 1.5 * thick))
        m = numpy.clip(numpy.clip((where - 0.38) * 4, 0, 1) * strength * (numpy.exp(-(d**1.3)) + 0.42 * numpy.exp(-((d / 6) ** 1.2))), 0, 1)[..., None]
        i = i * (1 - m) + numpy.array(colour) * m
    i += rng.normal(0, 1.3, (n, n, 1))
    return Image.fromarray(numpy.clip(i, 0, 255).astype("uint8"))


def stainless(rough=0.3, tone="#ffffff", **more):
    """Brushed steel as it is on lifts and gates: even, with fine streaks along the grain and hardly a cloud."""
    import numpy

    rng = numpy.random.default_rng(12)
    n = 1024
    line = sum(numpy.interp(numpy.arange(n), numpy.linspace(0, n, n // wide + 1), numpy.append(v := rng.normal(0, 1, n // wide), v[0])) * k for wide, k in ((1, 0.8), (3, 0.9), (9, 0.7), (40, 0.5)))
    long = _waves(n, 6, rng, 2, 0.5)
    streaks = line[None, :] * (0.6 + 0.8 * long)
    colour = numpy.clip(178 + streaks * 2.6, 0, 255)[..., None] * numpy.array((0.985, 1.0, 1.012))
    path = art("brushed", Image.fromarray(numpy.clip(colour, 0, 255).astype("uint8")))
    shine = art("brushed_rough", Image.fromarray(numpy.clip(128 + streaks * 8, 0, 255).astype("uint8")))
    return Look(tone, rough, 1.0, **{"picture": path, "picture_rough": shine, "picture_cm": 90, "vary": 0.012, "dirt": 0.16, "smudge": 0.045, "scratch": 0.12, **more})


def running_man(size, back="#00713a", front="#eef2ea"):
    """A running figure that enters a door on the right, white on green, as over every way out."""
    k = size / 100 * 4
    man, door = Image.new("L", (size * 4, size * 4), 0), Image.new("L", (size * 4, size * 4), 0)
    d = ImageDraw.Draw(man)

    def line(points, wide):
        points = [(x * k, y * k) for x, y in points]
        d.line(points, fill=255, width=round(wide * k), joint="curve")
        for x, y in points:
            r = wide * k / 2
            d.ellipse((x - r, y - r, x + r, y + r), fill=255)

    d.ellipse((50.5 * k, 8 * k, 66.5 * k, 24 * k), fill=255)
    d.polygon([(x * k, y * k) for x, y in ((44, 28), (58, 27), (60, 33), (50, 54), (34, 54), (36, 46))], fill=255)
    line([(47, 31), (56, 30)], 7)
    line([(38, 51), (46, 51)], 8)
    line([(56, 31), (68, 43), (81, 38)], 6.4)
    line([(46, 31), (30, 35), (25, 49)], 6.4)
    line([(45, 51), (62, 62), (59, 82), (67, 84)], 8)
    line([(38, 52), (34, 71), (15, 76), (12, 83)], 8)
    ImageDraw.Draw(door).rectangle((57 * k, 4 * k, 92 * k, 93 * k), fill=255)
    out = Image.new("RGB", man.size, back)
    out.paste(front, (0, 0), door)
    out.paste(front, (0, 0), man)
    from PIL import ImageChops
    out.paste(back, (0, 0), ImageChops.multiply(man, door))
    return out.resize((size, size), Image.LANCZOS)


def exit_picture(way):
    """Twice as wide as high: the man and an arrow to the right, to the left, or down."""
    w, h, back, front = 768, 384, "#00713a", "#eef2ea"
    man = running_man(330, back, front)
    i = Image.new("RGB", (w, h), back)
    i.paste(man, (30, 27))
    arrow = Image.new("RGB", (1200, 1200), back)
    d = ImageDraw.Draw(arrow)
    d.line((130, 600, 1010, 600), fill=front, width=150)
    d.line((600, 190, 1030, 600, 600, 1010), fill=front, width=150, joint="curve")
    arrow = arrow.resize((280, 280), Image.LANCZOS)
    if way == "down":
        arrow = arrow.rotate(-90)
    i.paste(arrow, (430, 52))
    return i.transpose(Image.FLIP_LEFT_RIGHT) if way == "left" else i


def warning(size=256):
    """A yellow triangle with a lightning bolt on a clear ground of the cabinet's colour."""
    i, d = drawing(size, size, "#b9bdb8")
    k = size * 2 / 100
    d.polygon([(50 * k, 8 * k), (96 * k, 88 * k), (4 * k, 88 * k)], fill="#141414")
    d.polygon([(50 * k, 17 * k), (88 * k, 83.5 * k), (12 * k, 83.5 * k)], fill="#d9b21a")
    d.polygon([(x * k, y * k) for x, y in ((55, 30), (40, 56), (50, 56), (43, 77), (62, 50), (51, 50), (60, 32))], fill="#141414")
    return done(i)


# ---------------------------------------------------------------- walls: switches, sockets, alarms


def _rocker(s, box, tilt):
    zc = (box[1] + box[3]) / 2
    slab(s, box, 0.12, 0.35, 1.18, "white", soft=0.13, n=2, turn=around(("x", tilt, (0, 0.6, zc))))


def _plate(s, x0, x1, holes):
    """The frame around one or two 6.3 cm inserts, with a dark joint behind them."""
    if len(holes) == 1:
        slab(s, (x0, -4.05, x1, 4.05), 0.45, 0, 0.92, "white", soft=0.2, hole=(holes[0] - 3.18, -3.18, holes[0] + 3.18, 3.18))
    else:
        slab(s, (x0, -4.05, x1, 4.05), 0.45, 0, 0.92, "white", soft=0.2, hole=(holes[0] - 3.18, -3.18, holes[1] + 3.18, 3.18))
        middle = (holes[0] + holes[1]) / 2
        slab(s, (middle - 0.38, -3.3, middle + 0.38, 3.3), 0.05, 0, 0.9, "white", soft=0.12, n=1)
    for x in holes:
        s.box((x - 3.18, 0.02, -3.18), (x + 3.18, 0.08, 3.18), "gap", 0, skip="-y")


def switch_light(tex):
    s = Shape(101)
    _plate(s, -4.05, 4.05, [0])
    _rocker(s, (-3.1, -3.1, 3.1, 3.1), 4)
    return s, {"white": PLASTIC, "gap": GAP}, (256, 256)


def switch_double(tex):
    s = Shape(102)
    _plate(s, -7.6, 7.6, [-3.55, 3.55])
    _rocker(s, (-6.65, -3.1, -0.45, 3.1), -4)
    _rocker(s, (0.45, -3.1, 3.5, 3.1), 4)
    _rocker(s, (3.6, -3.1, 6.65, 3.1), -4)
    return s, {"white": PLASTIC, "gap": GAP}, (512, 256)


def _socket(s, x):
    n = 24
    loft(s, [(0.2, square(x, 0, 3.1, 3.1, n)), (0.95, square(x, 0, 3.1, 3.1, n)), (1.05, square(x, 0, 3.0, 3.0, n)), (1.05, circle(x, 0, 2.25, n)), (1.2, circle(x, 0, 2.16, n)), (1.2, circle(x, 0, 2.02, n)),
             (0.14, circle(x, 0, 1.93, n))], "white")
    for k in (-1, 1):
        s.lathe((x + k * 0.95, 0.15, 0), [(0.3, 0), (0.24, 0.02), (0, 0.021)], "gap", 10, "y")
        s.box((x - 0.24, 0.13, min(k * 1.98, k * 1.6)), (x + 0.24, 1.1, max(k * 1.98, k * 1.6)), "steel", 0.05)
        s.box((x + min(k * 1.98, k * 1.68), 0.13, -0.28), (x + max(k * 1.98, k * 1.68), 1.0, 0.28), "white", 0.05)
    screw(s, (x, 0.14, 0), r=0.26)


def socket(tex):
    s = Shape(103)
    _plate(s, -4.05, 4.05, [0])
    _socket(s, 0)
    return s, {"white": PLASTIC, "gap": GAP, "steel": STEEL}, (256, 256)


def socket_double(tex):
    s = Shape(104)
    _plate(s, -7.6, 7.6, [-3.55, 3.55])
    _socket(s, -3.55)
    _socket(s, 3.55)
    return s, {"white": PLASTIC, "gap": GAP, "steel": STEEL}, (512, 256)


def thermostat(tex):
    s = Shape(105)
    slab(s, (-4.3, -4.3, 4.3, 4.3), 1.3, 0, 2.3, "white", soft=0.35, n=5)
    slab(s, (-3.7, -3.7, 3.7, 3.7), 0.9, 2.2, 2.42, "screen", soft=0.08, n=4, fit=(0, -3.7, 3.7, 2, -3.7, 3.7))
    for x in (-1.5, -0.5, 0.5, 1.5):
        s.box((x - 0.3, 0.5, 4.2), (x + 0.3, 1.8, 4.32), "gap", 0)
    i, d = drawing(256, 256, "#0a0c0e")
    d.text((236, 236), "21", font=font(190, "Medium"), fill="#c9ced0", anchor="mm")
    d.text((352, 200), ".5°", font=font(72, "Medium"), fill="#c9ced0", anchor="lm")
    d.arc((120, 96, 392, 368), 300, 330, fill="#c9741f", width=6)
    d.text((256, 400), "–          +", font=font(60, "Regular"), fill="#7f868a", anchor="mm")
    d.ellipse((246, 70, 266, 90), fill="#c9741f")
    return s, {"white": PLASTIC, "gap": GAP, "screen": Look("#ffffff", 0.14, picture=art("thermostat", done(i)), smudge=0.2, dirt=0.05, vary=0.0)}, (256, 256)


def call_point(tex):
    """The red box for the fire alarm, with a pane to press in."""
    s = Shape(106)
    slab(s, (-4.9, -4.9, 4.9, 4.9), 0.6, 0, 1.4, "red", soft=0.12, n=3)
    slab(s, (-4.75, -4.75, 4.75, 4.75), 0.8, 1.4, 3.9, "red", soft=0.35, n=3, hole=(-3.55, -3.3, 3.55, 3.75), hole_r=0.3)
    s.box((-3.55, 1.4, -3.3), (3.55, 3.45, 3.75), "pane", 0, skip="-y", fit=(0, -3.55, 3.55, 2, -3.3, 3.75))
    s.box((-0.55, 3.82, -4.4), (0.55, 3.95, -3.95), "gap", 0)
    i, d = drawing(256, 256, "#dedcd4")
    d.rectangle((0, 0, 512, 150), fill="#a3170f")
    d.polygon([(196, 120), (196, 74), (256, 28), (316, 74), (316, 120)], fill="#eceae2")
    d.polygon([(256, 52), (276, 86), (270, 112), (242, 112), (236, 86), (248, 78)], fill="#a3170f")
    d.ellipse((228, 304, 284, 360), fill="#161616")
    for k in (-1, 1):
        x = 256 + k * 176
        d.polygon([(x, 318), (x, 346), (x - k * 74, 346), (x - k * 74, 372), (x - k * 124, 332), (x - k * 74, 292), (x - k * 74, 318)], fill="#161616")
    d.line((40, 232, 472, 232), fill="#8a8a84", width=3)
    return s, {"red": Look("#a5160e", 0.36, grit=0.08, dirt=0.3, vary=0.03, smudge=0.1), "gap": GAP, "pane": Look("#ffffff", 0.2, picture=art("call_point", done(i)), dirt=0.25)}, (512, 512)


def door_card_reader(tex):
    s = Shape(107)
    slab(s, (-2.6, -6.2, 2.6, 6.2), 0.9, 0, 0.5, "black", soft=0.05, n=4)
    slab(s, (-2.45, -6.05, 2.45, 6.05), 0.9, 0.5, 1.9, "face", soft=0.3, n=4, fit=(0, -2.45, 2.45, 2, -6.05, 6.05))
    slab(s, (-1.5, 4.35, 1.5, 4.62), 0.12, 1.85, 1.97, "x", soft=0.03, n=2, node="Glow")
    i, d = drawing(128, 316, "#131416")
    for k in range(4):
        r = 26 + k * 22
        d.arc((104 - r, 330 - r, 104 + r, 330 + r), -42, 42, fill="#8d9194", width=8)
    d.rounded_rectangle((58, 296, 96, 364), 8, outline="#8d9194", width=7)
    return s, {"black": BLACK, "face": Look("#ffffff", 0.34, picture=art("reader", done(i)), smudge=0.2, dirt=0.2, vary=0.02), "x": BLACK}, (256, 256)


def wall_clock(tex):
    s = Shape(108)
    s.lathe((0, 0, 0), [(15, 0), (15, 3.4), (14.7, 4.0), (14.2, 4.2), (13.8, 4.0), (13.7, 2.4)], "frame", 44, "y")
    s.lathe((0, 0, 0), [(13.75, 2.4), (0, 2.401)], "face", 44, "y", fit=(0, -13.75, 13.75, 2, -13.75, 13.75))
    hour, minute = 21 + 52 / 60, 52
    for angle, long, tail, wide, y, what in ((hour * 30, 7.4, 1.6, 0.42, 2.75, "ink"), (minute * 6, 11.2, 2.0, 0.3, 3.0, "ink"), (24 * 6, 12.0, 3.4, 0.09, 3.2, "red")):
        s.box((-wide, y, -tail), (wide, y + 0.12, long), what, 0, taper=None, turn=("y", angle, (0, y, 0)))
    s.lathe((0, 2.4, 0), [(0.55, 0), (0.55, 0.95), (0.4, 1.05), (0, 1.05)], "ink", 14, "y")
    i, d = drawing(512, 512, "#dbd9d2")
    for k in range(60):
        a = math.radians(k * 6)
        r0, w = (400, 15) if k % 5 == 0 else (446, 5)
        d.line((512 + r0 * math.sin(a), 512 - r0 * math.cos(a), 512 + 476 * math.sin(a), 512 - 476 * math.cos(a)), fill="#17181a", width=w)
    for k in range(1, 13):
        a = math.radians(k * 30)
        d.text((512 + 330 * math.sin(a), 512 - 330 * math.cos(a)), str(k), font=font(96, "Medium"), fill="#17181a", anchor="mm")
    return s, {"frame": coat("#1b1c1e", 0.4), "face": Look("#ffffff", 0.55, picture=art("clock", done(i)), vary=0.02, dirt=0.2), "ink": Look("#121213", 0.5), "red": Look("#9c1710", 0.4)}, (512, 512)


def electrical_panel(tex):
    s = Shape(109)
    s.box((-30, 0, -45), (30, 17.6, 45), "paint", 0.3, 2, skip="-y")
    s.box((-29, 17.5, -44), (29, 18.0, 44), "gap", 0)
    s.box((-29.6, 17.9, -44.6), (29.6, 20, 44.6), "paint", 0.35, 2)
    for z in (-34, 34):
        s.rod((-29.9, 19.4, z - 3.6), (-29.9, 19.4, z + 3.6), 0.62, "steel", 10)
    for z in (-26, 26):  # quarter turns
        s.lathe((25.4, 20, z), [(1.55, 0), (1.55, 0.35), (1.35, 0.55), (0.9, 0.55), (0.85, 0.2), (0, 0.2)], "steel", 18, "y")
        s.lathe((25.4, 20.18, z), [(0.5, 0), (0.42, 0.42), (0, 0.42)], "gap", 3, "y")
    s.box((-6, 19.98, 14), (6, 20.06, 26), "sign", 0, fit=(0, -6, 6, 2, 14, 26), skip="-y")
    s.box((-22, 19.98, 35.6), (-6, 20.1, 39.6), "name", 0, fit=(0, -22, -6, 2, 35.6, 39.6), skip="-y")
    for i in range(6):  # air slots low on the door
        s.box((-13, 19.97, -38.4 + i * 1.7), (13, 20.03, -37.8 + i * 1.7), "gap", 0, skip="-y")
        s.box((-13.2, 19.9, -37.8 + i * 1.7), (13.2, 20.3, -37.45 + i * 1.7), "paint", 0.1)
    i, d = drawing(256, 64, "#e2e1da")
    d.text((256, 64), "DB 07", font=font(64), fill="#1c1d1f", anchor="mm")
    looks = {"paint": coat("#b9bdb8", 0.42, scratch=0.25, wear=0.2), "gap": GAP, "steel": STEEL, "sign": Look("#ffffff", 0.35, picture=art("warning", warning()), dirt=0.2), "name": Look("#ffffff", 0.4, picture=art("panel_name", done(i)))}
    return s, looks, (1024, 1024)


def vent_wall(tex):
    s = Shape(110)
    slab(s, (-20, -10, 20, 10), 0.3, 0, 1.0, "paint", soft=0.25, n=2, hole=(-17.6, -7.6, 17.6, 7.6), hole_r=0.1)
    s.box((-17.6, 0.02, -7.6), (17.6, 0.1, 7.6), "gap", 0, skip="-y")
    for k in range(9):
        z = -6.8 + k * 1.7
        s.profile([(0.15, z + 0.75), (1.15, z - 0.55), (1.3, z - 0.5), (1.22, z - 0.36), (0.28, z + 0.85)], -17.65, 17.65, "paint", "x", 0)
    s.box((-0.4, 0.1, -7.6), (0.4, 0.75, 7.6), "paint", 0.05)
    for x in (-18.8, 18.8):
        for z in (-8.8, 8.8):
            screw(s, (x, 1.0, z), r=0.33, turn=x + z)
    return s, {"paint": coat("#cfcfc9", 0.45, dirt=0.55), "gap": GAP, "steel": STEEL}, (512, 512)


# ---------------------------------------------------------------- ceilings: detectors, sprinklers, air, loudspeakers


def smoke_detector(tex):
    s = Shape(121)
    s.lathe((0, 0, 0), [(5.2, 0), (5.2, -1.1), (5.0, -1.35), (4.55, -1.4), (4.55, -1.7), (4.75, -1.8), (4.7, -2.3), (4.35, -2.5), (3.7, -2.55)], "white", 28)
    s.lathe((0, 0, 0), [(3.7, -2.4), (3.6, -3.7)], "gap", 20)
    for k in range(14):
        a = k * 360 / 14
        s.box((3.5, -0.13, -3.6), (4.25, 0.13, -2.4), "white", 0, turn=("z", a, (0, 0, 0)))
    s.lathe((0, 0, 0), [(3.6, -3.45), (4.35, -3.5), (4.3, -3.75), (3.6, -4.35), (2.2, -4.75), (0, -4.85)], "white", 28)
    s.lathe((2.7, 0, -4.55), [(0.22, 0.1), (0.2, -0.12), (0, -0.16)], "led", 8)
    return s, {"white": PLASTIC, "gap": GAP, "led": Look("#b01410", 0.2)}, (512, 256)


def _sprinkler(s, x, y, z):
    """A pendent sprinkler, 5 cm long, its thread at z."""
    at = (x, y, z)
    s.lathe(at, [(1.0, 0.3), (1.0, -0.6), (1.35, -0.62), (1.35, -1.35), (0.9, -1.5), (0.75, -1.9), (0.4, -1.95)], "chrome", 6)
    s.lathe(at, [(0.5, -1.7), (0.5, -2.0), (0.2, -2.1), (0.27, -2.4), (0.27, -3.6), (0.14, -4.0), (0.34, -4.1), (0.34, -4.4), (0, -4.45)], "bulb", 10)
    for k in (-1, 1):
        s.pipe([(x + k * 0.75, y, z - 1.5), (x + k * 1.15, y, z - 2.4), (x + k * 0.95, y, z - 3.5), (x + k * 0.2, y, z - 4.4)], [0.22, 0.2, 0.2, 0.22], "chrome", 6)
    s.lathe(at, [(0.42, -4.3), (0.42, -4.75), (0, -4.8)], "chrome", 8)
    outline = []
    for k in range(12):
        a = 2 * math.pi * k / 12
        for r, d in ((0.85, -0.2), (1.55, -0.15), (1.55, 0.15), (0.85, 0.2)):
            outline.append((x + r * math.cos(a + d * (1 if r > 1 else 0.7)), y + r * math.sin(a + d * (1 if r > 1 else 0.7))))
    s.profile(outline, z - 4.86, z - 4.74, "chrome", "z", 0)


SPRINKLER = {"chrome": Look("#c4c6c7", 0.24, 1.0, dirt=0.3, vary=0.04), "bulb": Look("#a01009", 0.08, vary=0.02)}


def sprinkler_head(tex):
    s = Shape(122)
    s.lathe((0, 0, 0), [(4.0, 0), (4.0, -0.15), (3.6, -0.45), (2.3, -0.75), (1.9, -1.1), (1.8, -1.0), (1.4, -0.4)], "white", 24)
    s.lathe((0, 0, 0), [(1.45, -0.3), (1.2, -0.31)], "gap", 12)
    _sprinkler(s, 0, 0, -1.15)
    return s, {**SPRINKLER, "white": PLASTIC, "gap": GAP}, (256, 256)


def vent_ceiling(tex):
    """The square air outlet of a panel ceiling: four sets of blades around a middle plate."""
    s = Shape(123)
    sq = lambda a: [(a, a), (-a, a), (-a, -a), (a, -a)]
    s.box((-29.7, -29.7, -0.12), (29.7, 29.7, -0.02), "gap", 0, skip="+z")
    loft(s, [(0, sq(29.8)), (-0.7, sq(29.8)), (-0.9, sq(29.5)), (-0.9, sq(27.6)), (-0.15, sq(26.4))], "paint", "z", (False, False))
    for a in (25.2, 20.0, 14.8, 9.6):
        loft(s, [(-1.75, sq(a)), (-1.6, sq(a + 0.12)), (-0.18, sq(a - 3.6)), (-0.3, sq(a - 3.75))], "paint", "z", ring=True)
    loft(s, [(-0.3, sq(3.4)), (-1.6, sq(5.2)), (-1.75, sq(5.0))], "paint", "z", (False, True))
    for k in (-1, 1):  # the ribs that hold them
        for turn in (0, 90):
            s.box((-0.1, 4 if k > 0 else -27, -0.75), (0.1, 27 if k > 0 else -4, -0.2), "paint", 0, turn=("z", turn, (0, 0, 0)))
    screw(s, (0, 0, -1.75), "z", -1, 0.4)
    return s, {"paint": coat("#d2d2cd", 0.45, dirt=0.5), "gap": GAP, "steel": STEEL}, (512, 512)


def speaker_ceiling(tex):
    s = Shape(124)
    s.lathe((0, 0, 0), [(10, 0), (10, -0.5), (9.7, -0.95), (9.0, -1.1), (8.75, -0.9)], "white", 40)
    s.lathe((0, 0, 0), [(8.8, -0.85), (6, -1.1), (3, -1.25), (0, -1.3)], "grille", 40, fit=(0, -8.8, 8.8, 1, -8.8, 8.8))
    i, d = drawing(512, 512, "#d3d1ca")
    n = 41
    for row in range(-n, n + 1):
        for column in range(-n, n + 1):
            x, y = (column + 0.5 * (row % 2)) * 24.5, row * 21.2
            if x * x + y * y < 486 ** 2:
                d.ellipse((512 + x - 7.6, 512 + y - 7.6, 512 + x + 7.6, 512 + y + 7.6), fill="#1a1a1b")
    return s, {"white": PLASTIC, "grille": Look("#ffffff", 0.5, picture=art("speaker", done(i)), vary=0.02, dirt=0.2)}, (512, 512)


def camera(tex):
    """A dome camera under a ceiling."""
    s = Shape(125)
    s.lathe((0, 0, 0), [(6.0, 0), (6.0, -2.4), (5.7, -3.2), (5.0, -3.5), (4.5, -3.45)], "white", 32)
    s.lathe((0, 0, 0), [(4.52, -3.3), (4.5, -3.9), (4.2, -5.2), (3.4, -6.6), (2.0, -7.6), (0, -8.0)], "dome", 32)
    s.lathe((1.9, 1.9, -5.9), [(1.35, 0.6), (1.35, -0.55), (1.1, -0.6), (0, -0.5)], "ring", 14)
    for k in range(3):
        a = math.radians(30 + k * 120)
        s.lathe((5.6 * math.cos(a), 5.6 * math.sin(a), -3.05), [(0.35, 0.2), (0.3, -0.18), (0, -0.2)], "gap", 8)
    return s, {"white": PLASTIC, "dome": Look("#08090b", 0.07, smudge=0.12, dirt=0.05), "gap": GAP, "ring": Look("#141518", 0.12)}, (512, 256)


# ---------------------------------------------------------------- signs and emergency light


def _exit_body(s, z, wide=18.5, high=10.0):
    slab(s, (-wide, z - high, wide, z + high), 1.0, 0.2, 2.3, "white", soft=0.3, n=3)
    slab(s, (-wide, z - high, wide, z + high), 1.0, -0.2, -2.3, "white", soft=0.3, n=3)
    s.box((-wide + 0.35, -0.3, z - high + 0.35), (wide - 0.35, 0.3, z + high - 0.35), "gap", 0)


def sign_exit(tex):
    """Lit on both sides; the arrow points to +x from either."""
    s = Shape(131)
    z = -24
    _exit_body(s, z)
    for x in (-14, 14):
        s.lathe((x, 0, 0), [(2.1, 0), (2.1, -0.4), (1.7, -1.4), (0.5, -1.6)], "white", 18)
        s.rod((x, 0, -1), (x, 0, z + 10.4), 0.42, "steel", 8, 0)
        s.lathe((x, 0, z + 10.0), [(0.9, 0), (0.9, 0.8), (0.5, 1.1)], "white", 12)
    for y0, y1, gone in ((2.2, 2.42, "-y"), (-2.42, -2.2, "+y")):
        s.box((-17.4, y0, z - 8.7), (17.4, y1, z + 8.7), "x", 0.06, node="Glow", fit=(0, -17.4, 17.4, 2, z - 8.7, z + 8.7), skip=gone)
    i = exit_picture("right")
    s.pictures = {"Glow": {"color": i, "emissive": i}}
    return s, {"white": PLASTIC, "gap": GAP, "steel": STEEL, "x": BLACK}, (512, 256)


def _sign_wall(way):
    s = Shape(132)
    slab(s, (-18.5, -10, 18.5, 10), 1.0, 0, 3.6, "white", soft=0.4, n=3)
    s.box((-17.4, 3.5, -8.7), (17.4, 3.74, 8.7), "x", 0.06, node="Glow", fit=(0, -17.4, 17.4, 2, -8.7, 8.7), skip="-y")
    s.lathe((15.5, 1.8, -10), [(0.35, 0.1), (0.35, -0.15), (0, -0.15)], "led", 8)
    i = exit_picture(way)
    s.pictures = {"Glow": {"color": i, "emissive": i}}
    return s, {"white": PLASTIC, "led": Look("#1d6b2c", 0.25), "x": BLACK}, (512, 256)


def sign_exit_wall(tex):
    return _sign_wall("right")


def sign_exit_wall_left(tex):
    return _sign_wall("left")


def sign_exit_door(tex):
    return _sign_wall("down")


def light_emergency(tex):
    """A flat white box with a clear cover and its lamp behind it; the slot is not Glow, because it burns when the power is gone."""
    s = Shape(133)
    slab(s, (-17, -7, 17, 7), 1.2, 0, 3.0, "white", soft=0.25, n=4)
    slab(s, (-16.2, -6.2, 16.2, 6.2), 1.0, 2.9, 3.1, "gap", soft=0.05, n=3)
    slab(s, (-16.3, -6.3, 16.3, 6.3), 1.3, 3.0, 6.0, "x", soft=0.9, n=4, node="Emergency")
    for x in (-13.6, 13.6):
        s.box((x - 0.5, 3, -6.75), (x + 0.5, 4.6, -6.1), "white", 0.12)
        s.box((x - 0.5, 3, 6.1), (x + 0.5, 4.6, 6.75), "white", 0.12)
    s.lathe((14.6, 1.8, -7), [(0.35, 0.1), (0.35, -0.15), (0, -0.15)], "led", 8)
    return s, {"white": PLASTIC, "gap": GAP, "led": Look("#1f7a30", 0.25), "x": BLACK}, (512, 256)


# ---------------------------------------------------------------- fire: extinguisher, hose


def _label(w, h):
    i, d = drawing(w, h, "#e4e2da")
    w, h = w * 2, h * 2
    d.rectangle((0, 0, w, h * 0.13), fill="#a3170f")
    d.text((w / 2, h * 0.065), "FOAM  6 L", font=font(round(h * 0.055)), fill="#eeece4", anchor="mm")
    for k in range(3):  # three steps, as small drawings
        x0 = w * (0.04 + k * 0.32)
        d.rounded_rectangle((x0, h * 0.18, x0 + w * 0.28, h * 0.5), 12, outline="#2a2b2d", width=5)
        cx, cy = x0 + w * 0.14, h * 0.34
        d.rounded_rectangle((cx - w * 0.03, cy - h * 0.05, cx + w * 0.03, cy + h * 0.12), 8, fill="#a3170f")
        d.line([(cx + w * 0.02, cy - h * 0.06), (cx + w * (0.05 + 0.02 * k), cy - h * (0.1 - 0.03 * k))], fill="#2a2b2d", width=9)
        if k:
            for j in range(4):
                d.line([(cx + w * 0.06, cy - h * 0.05), (cx + w * 0.11, cy + h * (0.02 + 0.03 * j))], fill="#6b6d70", width=3)
        d.text((x0 + w * 0.03, h * 0.215), str(k + 1), font=font(round(h * 0.05)), fill="#2a2b2d", anchor="mm")
    for k, word in enumerate("AB"):
        x0 = w * (0.06 + k * 0.17)
        d.rounded_rectangle((x0, h * 0.55, x0 + w * 0.14, h * 0.72), 10, fill="#26282a")
        d.text((x0 + w * 0.07, h * 0.635), word, font=font(round(h * 0.12)), fill="#e4e2da", anchor="mm")
    r = random.Random(3)
    for k in range(6):
        d.line((w * 0.42, h * (0.57 + k * 0.03), w * (0.42 + r.uniform(0.35, 0.52)), h * (0.57 + k * 0.03)), fill="#85867f", width=6)
    for k in range(7):
        d.line((w * 0.06, h * (0.78 + k * 0.027), w * r.uniform(0.75, 0.94), h * (0.78 + k * 0.027)), fill="#9a9b93", width=5)
    return done(i)


def _extinguisher(s, x, y, z):
    """A foam extinguisher with its hose, 52 cm high, standing at (x, y, z)."""
    at, r = (x, y, z), 7.6
    s.lathe(at, [(r - 0.9, 1.2), (r - 0.3, 0.2), (r + 0.1, 0), (r + 0.1, 2.2), (r, 2.5)], "black", 28)
    s.lathe(at, [(0, 1.3), (r - 1.2, 1.3), (r - 0.05, 2.3), (r, 3), (r, 37.5), (r * 0.94, 39.6), (r * 0.75, 41.6), (r * 0.45, 43), (2.3, 43.4)], "red", 28)
    s.lathe(at, [(2.3, 42.8), (2.3, 44.6), (1.7, 44.8), (1.7, 46.6), (0, 46.7)], "brass", 16)
    o = wrap(s, at, r + 0.03, 13.5, 35, -62, 62, "label")
    s.box((x - 1.5, y - 2.0, z + 45.2), (x + 1.5, y + 2.6, z + 47.6), "black", 0.35, 2)
    # the handles: one to carry, one to press, a pin with a ring
    s.profile([(y - 1.6, z + 47.0), (y + 2.6, z + 47.0), (y + 9.6, z + 46.0), (y + 9.8, z + 46.9), (y + 3.0, z + 48.2), (y - 1.6, z + 48.4)], x - 1.0, x + 1.0, "black", "x", 0.2)
    s.profile([(y - 1.8, z + 48.8), (y + 1.5, z + 49.2), (y + 9.6, z + 51.4), (y + 9.4, z + 52.2), (y + 1.0, z + 50.6), (y - 1.8, z + 50.2)], x - 1.05, x + 1.05, "red", "x", 0.2)
    s.rod((x - 1.9, y - 1.0, z + 48.7), (x + 1.8, y - 1.0, z + 48.7), 0.16, "steel", 6, 0)
    s.pipe([(x + 1.8 + 1.1 * math.cos(a) + 1.0, y - 1.0, z + 48.7 + 1.2 * math.sin(a)) for a in [k * math.pi / 5 for k in range(11)]], 0.12, "steel", 5)
    s.lathe((x + 1.4, y + 0.6, z + 45.9), [(1.5, 0), (1.5, 0.9), (1.25, 1.0), (0, 1.0)], "gauge", 18, "x")
    # the hose leaves on the left and is clipped to the side
    s.rod((x - 1.2, y, z + 45.7), (x - 3.0, y, z + 45.7), 0.95, "brass", 10)
    s.pipe([(x - 3.0, y, z + 45.7), (x - 5.6, y, z + 45.4), (x - 8.0, y + 0.3, z + 43.2), (x - 9.2, y + 0.6, z + 38), (x - 9.3, y + 0.8, z + 28), (x - 9.2, y + 0.9, z + 18)], 0.78, "black", 10)
    s.lathe((x - 9.2, y + 0.9, z + 18), [(0.95, 1.6), (1.0, -1.5), (1.35, -2.5), (1.5, -7.4), (1.1, -7.6), (0.9, -6.5)], "black", 12)
    s.box((x - 9.9, y - 0.6, z + 24.6), (x - 7.2, y + 1.9, z + 25.8), "black", 0.2)


def wrap(s, at, r, z0, z1, a0, a1, material, n=12, **more):
    """A picture around a cylinder, from angle a0 to a1 as seen from the front, 0 is the front's middle."""
    bm = bmesh.new()
    angle = [math.radians(a0 + (a1 - a0) * k / n) for k in range(n + 1)]
    rows = [[bm.verts.new((at[0] + r * math.sin(a), at[1] + r * math.cos(a), at[2] + z)) for a in angle] for z in (z0, z1)]
    for k in range(n):
        bm.faces.new((rows[0][k], rows[0][k + 1], rows[1][k + 1], rows[1][k]))
    o = s.add(bm, material, **more)
    span = math.radians(a1 - a0)
    spread(o, lambda x, y, z: ((math.atan2(x - at[0], y - at[1]) - math.radians(a0)) / span, (z - at[2] - z0) / (z1 - z0)))
    return o


def _extinguisher_looks():
    i, d = drawing(64, 64, "#dcdad2")
    d.arc((14, 14, 114, 114), 150, 390, fill="#a3170f", width=14)
    d.arc((14, 14, 114, 114), 225, 315, fill="#2f7a3a", width=14)
    d.line((64, 64, 74, 26), fill="#141414", width=6)
    return {"red": Look("#a3150d", 0.24, vary=0.03, dirt=0.3, smudge=0.12, scratch=0.15), "black": BLACK, "brass": BRASS, "steel": STEEL, "label": Look("#ffffff", 0.38, picture=art("extinguisher", _label(384, 448)), dirt=0.2, vary=0.02),
            "gauge": Look("#dcdad2", 0.3, picture=art("gauge", done(i)), picture_cm=3)}


def extinguisher(tex):
    s = Shape(141)
    _extinguisher(s, 0, 9.4, -26)
    # the bracket: a rail on the wall, a hook under the valve and a strap
    s.box((-2.2, 0, -17), (2.2, 0.35, 21.5), "bracket", 0.08)
    s.box((-1.6, 0.3, 17.6), (1.6, 7.6, 18.0), "bracket", 0.08)
    s.lathe((0, 9.4, -13.4), [(7.66, 0), (7.85, 0.05), (7.85, 1.95), (7.66, 2.0)], "bracket", 28)
    s.box((-4.2, 0.3, -13.4), (4.2, 2.4, -11.4), "bracket", 0.1)
    for z in (-15.4, 19.8):
        screw(s, (0, 0.35, z), r=0.5)
    return s, {**_extinguisher_looks(), "bracket": ZINC, "gap": GAP}, (512, 1024)


def hose_cabinet(tex):
    """A flat steel cabinet: the reel is seen through the pane of its door."""
    s = Shape(142)
    w, h, d = 35, 40, 22.8
    s.box((-w, 0, -h), (w, 0.3, h), "inside", 0, skip="-y")
    for lo, hi in (((-w, 0, -h), (-w + 0.4, d, h)), ((w - 0.4, 0, -h), (w, d, h)), ((-w, 0, h - 0.4), (w, d, h)), ((-w, 0, -h), (w, d, -h + 0.4))):
        s.box(lo, hi, "red", 0.08)
    # the door with its window
    slab(s, (-w, -h, w, h), 0.5, d + 0.2, 25, "red", soft=0.3, n=2, hole=(-25, -24, 25, 26), hole_r=2.5, back=True)
    slab(s, (-26, -25, 26, 27), 3.4, 24.95, 25.25, "rubber", soft=0.1, n=2, hole=(-24.7, -23.7, 24.7, 25.7), hole_r=2.3)
    s.box((-25.4, 23.9, -24.4), (25.4, 24.3, 26.4), "x", 0, node="Glass")
    for z in (-30, 30):
        s.rod((-34.9, 24.6, z - 3), (-34.9, 24.6, z + 3), 0.6, "steel", 10)
    slab(s, (27.6, -6, 32.4, 6), 0.8, 24.95, 25.3, "steel", soft=0.1, n=2)
    s.box((28.4, 25.2, -4.2), (31.6, 26.6, 4.0), "steel", 0.5, 2)
    # the reel: two discs, the hose in rings between them, the arm, the valve, the nozzle
    c = (0, 0, 1)
    s.lathe(c, [(23, 2.0), (23.4, 2.2), (23.4, 2.8), (23, 3.0), (3, 3.0)], "reel", 36, "y")
    s.lathe(c, [(23, 19.5), (23.4, 19.7), (23.4, 20.3), (23, 20.5), (18.6, 20.5), (18.2, 20.2), (18.6, 19.6), (23, 19.5)], "reel", 36, "y")
    for k in range(3):
        s.box((-1.4, 19.4, -20.5), (1.4, 20.0, 22.5), "reel", 0.1, turn=("y", k * 60, c))
    s.lathe(c, [(4.4, 2), (4.4, 20.6), (3.6, 21.4), (0, 21.4)], "reel", 18, "y")
    rows = []
    for ring in range(4):
        r0 = 21.6 - ring * 2.9
        rows += [(r0 + 1.35 * math.cos(math.radians(q)), 17.4 + 1.35 * math.sin(math.radians(q))) for q in (0, 45, 90, 135, 180)]
    s.lathe(c, [(21.6 + 1.35, 4)] + rows + [(10, 4)], "hose", 36, "y")
    s.pipe([(-14, 18.6, -15), (-20, 19.6, -22), (-24, 19, -28), (-18, 18, -32.5), (-6, 18, -34)], 1.35, "hose", 10)
    s.lathe((-6, 18, -34), [(1.6, -0.4), (1.7, 2.5), (1.3, 3), (1.3, 8), (1.9, 8.4), (1.9, 11.5), (1.2, 11.8), (0.8, 10.6)], "brass", 14, "x")
    s.rod((24, 5, 39), (24, 5, 30), 1.4, "brass", 12)
    s.lathe((24, 9.6, 31), [(3.4, 0), (3.4, 0.9), (0.8, 1.2), (0.8, -5)], "reel", 14, "y")
    # the sign on the door
    s.box((8, 24.97, -37.6), (18, 25.06, -27.6), "sign", 0, fit=(0, 8, 18, 2, -37.6, -27.6), skip="-y")
    i, q = drawing(256, 256, "#a3170f")
    q.rectangle((14, 14, 498, 498), outline="#e9e7df", width=8)
    q.ellipse((90, 96, 330, 336), outline="#e9e7df", width=30)
    q.ellipse((158, 164, 262, 268), outline="#e9e7df", width=26)
    q.line([(318, 216), (330, 380), (420, 380)], fill="#e9e7df", width=26, joint="curve")
    q.polygon([(410, 352), (462, 336), (462, 424), (410, 408)], fill="#e9e7df")
    looks = {"red": coat("#9c1a12", 0.36, scratch=0.2, wear=0.2), "inside": coat("#8d1b13", 0.5), "rubber": RUBBER, "steel": STEEL, "reel": coat("#a3170f", 0.35), "hose": Look("#c9c4b6", 0.75, weave=0.25, vary=0.06, dirt=0.35), "brass": BRASS,
             "sign": Look("#ffffff", 0.35, picture=art("hose", done(i))), "x": BLACK}
    return s, looks, (1024, 1024)


# ---------------------------------------------------------------- light


DEAD = Look("#aeb0ac", 0.42, vary=0.02, dirt=0.15)  # the cover of a lamp without power


def _panel_light(s, lit=True):
    slab(s, (-29.8, -29.8, 29.8, 29.8), 0.15, 0, -1.15, "white", axis="z", soft=0.12, n=1, hole=(-28.4, -28.4, 28.4, 28.4))
    s.box((-28.5, -28.5, -0.85), (28.5, 28.5, -0.5), "x" if lit else "dead", 0, node="Glow" if lit else "", skip="+z")


def light_panel(tex):
    s = Shape(151)
    _panel_light(s)
    return s, {"white": coat("#d6d6d2", 0.4), "x": BLACK}, (256, 256)


def light_panel_off(tex):
    s = Shape(157)
    _panel_light(s, False)
    return s, {"white": coat("#d6d6d2", 0.4), "dead": DEAD}, (256, 256)


def light_panel_hanging(tex):
    """The panel after two of its clips gave way: it hangs from one edge by two wires and the bent rail it was torn from, light towards +y."""
    s = Shape(152)
    slab(s, (-29.8, -29.8, 29.8, 29.8), 0.15, 2.2, -1.05, "white", axis="z", soft=0.12, n=1, hole=(-27.6, -27.6, 27.6, 27.6))
    s.box((-27.7, -27.7, -0.75), (27.7, 27.7, -0.4), "x", 0, node="Glow", skip="+z")
    s.box((-29.5, -29.5, -0.3), (29.5, 29.5, 0.12), "back", 0.05)
    s.box((-26, -26, 0.1), (-10, -21, 2.6), "white", 0.2)
    s.box((-20, -25.9, 2.6), (-14, -21.1, 2.64), "label", 0)
    for a, b in ((-1, 1), (1, -1), (1, 1)):  # the clips
        s.box((a * 27 - 1.2, b * 29.6 - 0.4, 0.1), (a * 27 + 1.2, b * 29.6 + 0.4, 1.4), "steel", 0.05)
    drop = 27
    # flat, diffuser down -> upright with the diffuser to +y, one edge up -> a little askew, down to the ends of the wires
    m = shift(0, 0, -drop) @ turned("z", 32) @ turned("x", -24) @ turned("y", 180 + 11) @ turned("x", 90) @ shift(0, 29.4, 0)
    swing(s, m)
    made = [o for parts in s.parts.values() for o in parts]
    s.lathe((0, 0, 0), [(1.5, 0), (1.4, -0.5), (0.5, -0.7)], "grey", 12)
    for k in (-1, 1):  # the wires, slack and tight
        c = m @ V((k * 24, -29.0, 0.6))
        s.lathe((c.x * 0.8, c.y * 0.8, 0), [(1.2, 0), (1.1, -0.5), (0.4, -0.7)], "grey", 10)
        s.pipe([(c.x * 0.8, c.y * 0.8, 0), (c.x * 0.86, c.y * 0.86, c.z * 0.45), tuple(c)], 0.28, "steel", 7)
    ends = [m @ V((x, -30.6, 1.0 + lift)) for x, lift in ((-36, 9), (-22, 1.5), (0, 0), (20, 0.5), (32, 5), (41, 14))]
    s.pipe([tuple(p) for p in ends], 1.15, "white", 6)  # the rail came along, bent at both ends
    s.pipe([(3, 1, 0), (3.6, 1.4, -5), (5.4, 2.4, -11), (8.4, 2.2, -14.4), (10.6, 1.0, -12.6)], 0.24, "grey", 6)
    for k, c in enumerate(("blue", "brown")):
        s.pipe([(10.6, 1.0, -12.6), (11.6 + k * 0.4, 0.9 + k * 0.5, -11.8), (12.4 + k * 0.9, 0.6 + k * 0.9, -12.0 - k)], 0.11, c, 5)
    looks = {"white": coat("#d6d6d2", 0.4), "back": ZINC, "steel": STEEL, "grey": Look("#8a8c8c", 0.6), "blue": Look("#1c3f7a", 0.5), "brown": Look("#4a2c17", 0.5), "label": Look("#c9c7bf", 0.6), "x": BLACK}
    return s, looks, (512, 512)


def _batten(s, lit=True):
    s.profile([(-3.0, 0), (3.0, 0), (3.0, -3.2), (2.2, -4.4), (-2.2, -4.4), (-3.0, -3.2)], -75, 75, "white", "x", 0.12)
    for k in (-1, 1):
        x0, x1 = sorted((k * 75, k * 72.4))
        s.profile([(y, z) for y, z in rounded((-1.75, -8.7, 1.75, -4.3), 1.2, 3)], x0, x1, "socket", "x", 0.1)
        s.lathe((k * 72.4, 0, -7.0), [(1.32, 0), (1.32, -k * 1.7), (1.2, -k * 1.8)], "steel", 14, "x")
    s.lathe((0, 0, -7.0), [(1.28, -70.8), (1.28, 70.8)], "x" if lit else "dead", 14, "x", node="Glow" if lit else "")
    s.box((-9, -1.6, -4.5), (-1, 1.6, -4.38), "label", 0, skip="+z")


BATTEN = {"white": coat("#d3d3ce", 0.4, dirt=0.4), "socket": PLASTIC, "steel": ALU, "label": Look("#b9b8b0", 0.6), "x": BLACK, "gap": GAP, "grey": Look("#8a8c8c", 0.6), "blue": Look("#1c3f7a", 0.5), "brown": Look("#4a2c17", 0.5)}


def light_tube(tex):
    s = Shape(153)
    _batten(s)
    return s, BATTEN, (1024, 256)


def light_tube_off(tex):
    s = Shape(158)
    _batten(s, False)
    return s, {**BATTEN, "dead": DEAD}, (1024, 256)


def light_tube_hanging(tex):
    """The same with its right end down: the left one still holds."""
    s = Shape(154)
    _batten(s)
    swing(s, shift(-72, 0, -1.2) @ turned("z", 5) @ turned("y", 27) @ turned("x", 9) @ shift(74, 0, 0))
    s.box((-73.5, -1.4, -3.0), (-70.5, 1.4, 0), "steel", 0.1)
    s.lathe((62, 0, 0), [(1.6, 0), (1.5, -0.6), (0.4, -0.8)], "grey", 12)
    s.pipe([(62, 0, 0), (62.4, 0.4, -8), (63.4, 1.4, -17), (62.2, 2.6, -24), (59.4, 2.8, -27)], 0.36, "grey", 7)
    for k, c in enumerate(("blue", "brown")):
        s.pipe([(59.4, 2.8, -27), (58.4 - k * 0.3, 2.6 + k * 0.6, -28.4), (57.8 - k, 2.0 + k * 1.2, -30.4)], 0.13, c, 5)
    return s, BATTEN, (1024, 256)


def light_downlight(tex):
    s = Shape(155)
    s.lathe((0, 0, 0), [(5.6, 0), (5.6, -0.35), (5.3, -0.75), (4.7, -0.9), (4.4, -0.85)], "white", 32)
    s.lathe((0, 0, 0), [(4.45, -0.85), (3.7, -0.25)], "steel", 32)
    s.lathe((0, 0, 0), [(3.75, -0.24), (2, -0.3), (0, -0.32)], "x", 24, node="Glow")
    return s, {"white": PLASTIC, "steel": CHROME, "x": BLACK}, (256, 256)


def light_linear(tex, lit=True):
    s = Shape(156)
    z = -45
    s.profile([(-2.8, z), (2.8, z), (2.8, z - 6.6), (2.3, z - 6.6), (2.3, z - 6.2), (-2.3, z - 6.2), (-2.3, z - 6.6), (-2.8, z - 6.6)], -75, 75, "black", "x", 0.08)
    s.box((-74.4, -2.28, z - 6.45), (74.4, 2.28, z - 6.15), "x" if lit else "dead", 0, node="Glow" if lit else "", skip="+z")
    for x in (-75, 74.5):
        s.box((x, -2.85, z - 6.7), (x + 0.5, 2.85, z + 0.05), "black", 0.08)
    for x in (-60, 60):
        s.lathe((x, 0, 0), [(2.4, 0), (2.4, -0.7), (2.0, -1.0), (0.4, -1.1), (0.3, -2.4)], "black", 18)
        s.rod((x, 0, -1), (x, 0, z + 1.4), 0.09, "steel", 5, 0)
        s.lathe((x, 0, z), [(0.6, 0), (0.6, 0.9), (0.3, 1.5)], "steel", 10)
    s.pipe([(-60, 0.6, -1), (-60.3, 0.7, -20), (-60, 0.7, z + 6), (-57, 0.4, z + 0.6), (-55.4, 0, z)], 0.24, "cable", 6)
    return s, {"black": coat("#1c1d1f", 0.45), "steel": STEEL, "cable": Look("#1a1a1b", 0.5), "x": BLACK, "dead": DEAD}, (1024, 256)


def light_linear_off(tex):
    return light_linear(tex, False)


def _last_slide(w=1024, h=576):
    """The end of a talk that nobody asked anything about."""
    i = Image.new("RGB", (w, h))
    top, low = (12, 40, 58), (26, 78, 92)
    d = ImageDraw.Draw(i)
    for y in range(h):
        k = y / h
        d.line((0, y, w, y), fill=tuple(round(a + (b - a) * k) for a, b in zip(top, low)))
    for k, (x, high) in enumerate(((690, 60), (738, 96), (786, 84), (834, 140), (882, 176), (930, 236))):  # the picture of the slide before, still shining through
        d.rectangle((x, h - 92 - high, x + 34, h - 92), fill=(34 + k * 3, 98 + k * 5, 108 + k * 4))
    d.rectangle((84, 236, 88, 356), fill="#e8953a")
    d.text((112, 224), "Any questions?", font=font(74, "SemiBold"), fill="#e9efef")
    d.text((114, 326), "Thank you for staying late.", font=font(27, "Regular"), fill="#a9c6cb")
    d.text((84, h - 58), "Cake is in the kitchen", font=font(18, "Medium"), fill="#7fa7ae")
    d.text((w - 84, h - 58), "24 / 24", font=font(18, "Medium"), fill="#7fa7ae", anchor="ra")
    glare = Image.new("L", (64, 36), 0)
    ImageDraw.Draw(glare).ellipse((14, 4, 50, 32), fill=34)
    glare = glare.resize((16, 9), Image.BILINEAR).resize((w, h), Image.BICUBIC)
    return Image.composite(Image.new("RGB", (w, h), "#9fc0c4"), i, glare)


def screen_projection(tex):
    """A screen that rolls down from its case, 240 of picture, with the last slide still on it. The middle of the picture is the origin."""
    s = Shape(159)
    s.profile([(y, z) for y, z in rounded((2, 78, 12, 88), 1.6, 3)], -131, 131, "case", "x", 0.1)
    for x in (-131.6, 131):
        s.box((x, 1.6, 77.6), (x + 0.6, 12.4, 88.4), "end", 0.2)
    s.box((-126, 6.4, -72), (126, 6.6, 79), "cloth", 0, skip="-y")
    s.box((-126, 6.1, -72), (126, 6.4, 79), "back", 0, skip="+y")
    for lo, hi in (((-126, -72), (-120, 74)), ((120, -72), (126, 74)), ((-120, 67.5), (120, 74)), ((-120, -72), (120, -67.5))):
        s.box((lo[0], 6.6, lo[1]), (hi[0], 6.66, hi[1]), "border", 0, skip="-y")
    s.rod((-127, 6.4, -72.8), (127, 6.4, -72.8), 1.1, "end", 12, 0.2)
    s.box((-120, 6.6, -67.5), (120, 6.7, 67.5), "x", 0, node="Glow", skip="-y", fit=(0, -120, 120, 2, -67.5, 67.5))
    s.pictures = {"Glow": {"emissive": _last_slide()}}
    for x in (-110, 110):
        s.box((x - 3, 0, 80), (x + 3, 3, 86), "end", 0.2)
    return s, {"case": coat("#cfcfca", 0.42), "end": coat("#8d9091", 0.45), "cloth": Look("#cfd0cc", 0.9, dirt=0.05, vary=0.01), "back": Look("#2a2b2c", 0.8), "border": Look("#0e0f10", 0.85), "x": BLACK}, (1024, 512)


# ---------------------------------------------------------------- services under bare ceilings: 200 cm long, along x

SPANGLE = Look("#9a9ea0", 0.42, 0.92, vary=0.1, speckle=("#b4b8ba", 1.1, 0.42), dirt=0.3, smudge=0.25)
LOOM = (("#17181a", 0.62), ("#8f9294", 0.45), ("#1d3f78", 0.42), ("#b9b8b2", 0.36), ("#a8781c", 0.36), ("#17181a", 0.5), ("#5b1f1a", 0.38), ("#8f9294", 0.55), ("#1f5a35", 0.34))


def _tone(code):
    from props_lib import rgb
    return rgb(code)


CABLE = Look("#ffffff", 0.52, vary=0.05, dirt=0.35, smudge=0.15)


def _rods(s, x, y, z, up=30, r=0.42):
    """Two threaded rods from a rail to the ceiling somewhere above."""
    for k in (-1, 1):
        s.rod((x, k * y, z), (x, k * y, up), r, "rod", 6, 0)
        s.lathe((x, k * y, z), [(0.95, -0.5), (0.95, -1.3), (0.4, -1.3)], "rod", 6)
        s.lathe((x, k * y, z), [(0.95, 0), (0.95, 0.8), (0.4, 0.8)], "rod", 6)


def _rail(s, x, half, z, up=30):
    """A strut below pipes and ducts, its top at z, hung from two rods."""
    s.profile([(x - 2, z), (x - 0.9, z), (x - 0.9, z - 0.6), (x + 0.9, z - 0.6), (x + 0.9, z), (x + 2, z), (x + 2, z - 2.1), (x - 2, z - 2.1)], -half, half, "zinc", "y", 0)
    _rods(s, x, half - 2, z, up)


def _duct_ring(s, x0, x1, matrix=None):
    """A flange of sheet steel around a duct of 56 x 31."""
    outer, inner = [(30, 0), (-30, 0), (-30, -35), (30, -35)], [(27.8, -2.2), (-27.8, -2.2), (-27.8, -32.8), (27.8, -32.8)]
    made = [loft(s, [(x0, inner), (x0, outer), (x1, outer), (x1, inner)], "zinc", "x", ring=True)]
    for y, z in ((28.6, -1.4), (-28.6, -1.4), (-28.6, -33.6), (28.6, -33.6)):
        made.append(s.rod((x0 - 0.7, y, z), (x1 + 0.7, y, z), 0.75, "rod", 6, 0))
    if matrix:
        only = [o for parts in s.parts.values() for o in parts if o not in made]
        swing(s, matrix, only)


def duct_straight(tex):
    """Two lengths of a metre, each with the creases that keep the sheet from drumming."""
    s = Shape(201)
    corners = [(28, -2), (-28, -2), (-28, -33), (28, -33)]
    for x0, x1 in ((-99, -1), (1, 99)):
        bm = bmesh.new()
        a, b = [[bm.verts.new((x, y, z)) for y, z in corners] for x in (x0, x1)]
        for i in range(4):
            j = (i + 1) % 4
            out = V((0, (corners[i][0] + corners[j][0]) / 2, (corners[i][1] + corners[j][1]) / 2 + 17.5))
            tip = bm.verts.new(V(((x0 + x1) / 2, (corners[i][0] + corners[j][0]) / 2, (corners[i][1] + corners[j][1]) / 2)) + out.normalized() * 0.9)
            for p, q in ((a[i], a[j]), (a[j], b[j]), (b[j], b[i]), (b[i], a[i])):
                bm.faces.new((p, q, tip))
        s.add(bm, "zinc", smooth=False)
        s.box((x0 + 1, 27.7, -17.2), (x1 - 1, 28.5, -16.2), "zinc", 0) if x0 > 0 else None  # the folded seam
    for x0, x1 in ((-99.95, -98.8), (-1.25, -0.12), (0.12, 1.25), (98.8, 99.95)):
        _duct_ring(s, x0, x1)
    for x in (-97, 97):
        s.box((x - 0.1, -27.6, -32.6), (x + 0.1, 27.6, -2.4), "gap", 0)
    for x in (-34, 64):
        for y in (-18, 0, 18):  # clamps on the flanges
            pass
    for y, z in ((0, -0.4), (0, -34.6)):
        s.box((-1.5, y - 2, z - 0.9 if z < -20 else z - 0.6), (1.5, y + 2, z + 0.6 if z < -20 else z + 0.9), "rod", 0.1)
    for x in (-50, 50):
        _rail(s, x, 35, -35)
    s.box((62, 28.7, -22), (78, 28.95, -14), "tag", 0, skip="-y", fit=(0, 62, 78, 2, -22, -14))
    return s, {"zinc": SPANGLE, "rod": ZINC, "gap": GAP, "tag": Look("#ffffff", 0.5, picture=art("air_tag", _air_tag()), dirt=0.3)}, (1024, 1024)


def _air_tag():
    i, d = drawing(256, 128, "#2f6f94")
    d.polygon([(40, 110), (330, 110), (330, 60), (470, 128), (330, 196), (330, 146), (40, 146)], fill="#dfe6e8")
    return done(i)


def duct_bend(tex):
    """From the left (-x) to the front (+y); its origin is where the two centre lines meet, both ends are 60 cm away."""
    s = Shape(202)
    corners = [(28, -2), (-28, -2), (-28, -33), (28, -33)]

    def ring(k, n=9):
        a = math.radians(90 * k / n)  # around the point (-60, 60): from (-60, 0) to (0, 60)
        return [(-60 + (60 - y) * math.sin(a), 60 - (60 - y) * math.cos(a), z) for y, z in corners]

    skin(s, [ring(k) for k in range(10)], "zinc", (False, False))
    _duct_ring(s, -59.95, -58.8)
    made = [o for parts in s.parts.values() for o in parts]
    _duct_ring(s, 58.8, 59.95, turned("z", 90))
    s.box((-57.6, -27.6, -32.6), (-57.4, 27.6, -2.4), "gap", 0)
    s.box((-27.6, 57.4, -32.6), (27.6, 57.6, -2.4), "gap", 0)
    a = math.radians(45)
    x, y = -60 + 60 * math.sin(a), 60 - 60 * math.cos(a)
    before = [o for parts in s.parts.values() for o in parts]
    _rail(s, 0, 36, -35)
    swing(s, shift(x, y, 0) @ turned("z", 45), before)
    return s, {"zinc": SPANGLE, "rod": ZINC, "gap": GAP}, (1024, 1024)


def duct_round(tex):
    s = Shape(203)
    s.lathe((0, 0, -15), [(14.6, -100), (14.6, 100)], "zinc", 28, "x")
    bm, last, n = bmesh.new(), None, 20
    for k in range(int(196 / 13) * n + 1):  # the seam winds around it
        x, a = -98 + k * 13 / n, 2 * math.pi * k / n
        now = [bm.verts.new((x + dx, r * math.cos(a), -15 + r * math.sin(a))) for dx, r in ((-0.55, 14.55), (0, 14.95), (0.55, 14.55))]
        if last:
            for i in range(2):
                bm.faces.new((last[i], last[i + 1], now[i + 1], now[i]))
        last = now
    s.add(bm, "zinc")
    for k in (-1, 1):  # half a sleeve at each end
        s.lathe((k * 100, 0, -15), [(14.6, -k * 5.4), (15.0, -k * 5.2), (15.0, -k * 1.4), (15.4, -k * 0.9), (15.4, 0)], "zinc", 28, "x")
        s.lathe((k * 97, 0, -15), [(14.6, 0), (0, 0.01)], "gap", 28, "x")
        s.lathe((k * 100, 0, -15), [(15.4, 0), (14.4, 0.001)], "zinc", 28, "x")
    for x in (-50, 50):
        s.lathe((x, 0, -15), [(14.7, -1.3), (15.12, -1.25), (15.12, 1.25), (14.7, 1.3)], "rod", 28, "x")
        s.box((x - 1.25, -1.4, -0.3), (x + 1.25, 1.4, 1.8), "rod", 0.1)
        s.rod((x, 0, 1), (x, 0, 30), 0.42, "rod", 6, 0)
    return s, {"zinc": SPANGLE, "rod": ZINC, "gap": GAP}, (1024, 1024)


def _clamp(s, x, y, z, r, up=30):
    s.lathe((x, y, z), [(r, -1.1), (r + 0.35, -1.1), (r + 0.35, 1.1), (r, 1.1)], "rod", 16, "x")
    s.box((x - 1.0, y - 0.9, z + r), (x + 1.0, y + 0.9, z + r + 1.9), "rod", 0.1)
    s.rod((x, y, z + r + 1.5), (x, y, up), 0.42, "rod", 6, 0)


def pipe_sprinkler(tex):
    s = Shape(204)
    r, z = 2.3, -2.9
    s.lathe((0, 0, z), [(r, -100), (r, 100)], "red", 14, "x")
    for k in (-1, 1):
        s.lathe((k * 100, 0, z), [(r, -k * 4.2), (r + 0.75, -k * 4.0), (r + 0.85, -k * 1.0), (r + 0.85, 0), (0, -k * 0.01)], "red", 16, "x")
        s.box((k * 98 - 2, r + 0.3, z - 1.0), (k * 98 + 2, r + 2.4, z + 1.0), "red", 0.25)
    # the drop
    s.lathe((0, 0, z), [(r, -4.4), (r + 0.55, -4.3), (r + 0.55, 4.3), (r, 4.4)], "red", 16, "x")
    s.lathe((0, 0, z), [(2.0, 0), (2.0, -4.6), (1.75, -4.8), (1.35, -4.9), (1.35, -15.5), (1.75, -15.6), (1.75, -18.4), (1.1, -18.6)], "red", 14)
    _sprinkler(s, 0, 0, z - 18.4)
    for x in (-52, 52):
        _clamp(s, x, 0, z, r)
    return s, {**SPRINKLER, "red": Look("#a01a10", 0.38, vary=0.04, dirt=0.45, smudge=0.15, grit=0.06), "rod": ZINC, "gap": GAP}, (1024, 256)


def pipe_pair(tex):
    """A wide pipe wrapped in foil and a narrow one in black foam, on struts."""
    s = Shape(205)
    big, small = (-9, -8, 7.6), (12, -10.2, 5.4)  # y, z, radius
    s.lathe((0, big[0], big[1]), [(big[2], -100), (big[2], 100)], "foil", 24, "x")
    s.lathe((0, small[0], small[1]), [(small[2], -100), (small[2], 100)], "foam", 20, "x")
    for x in (-100, -33, 33, 100):
        a, b = max(-100, x - 2.6), min(100, x + 2.6)
        s.lathe((0, big[0], big[1]), [(big[2], a), (big[2] + 0.12, a + 0.05), (big[2] + 0.12, b - 0.05), (big[2], b)], "tape", 24, "x")
    for x in (-100, 12, 100):
        a, b = max(-100, x - 2.4), min(100, x + 2.4)
        s.lathe((0, small[0], small[1]), [(small[2], a), (small[2] + 0.1, a + 0.05), (small[2] + 0.1, b - 0.05), (small[2], b)], "foamtape", 20, "x")
    for k in (-1, 1):
        for y, z, r in (big, small):
            s.lathe((k * 99.9, y, z), [(r, 0), (r * 0.5, k * 0.02)], "foam", 16, "x")
            s.lathe((k * 99.9, y, z), [(r * 0.5, k * 0.02), (0, k * 0.03)], "gap", 12, "x")
    for y, z, r, x, name in ((*big, -64, "warm"), (*small, -60, "cold")):
        o = s.lathe((x, y, z), [(r + 0.1, -9), (r + 0.16, -8.95), (r + 0.16, 8.95), (r + 0.1, 9)], name, 24, "x")
        spread(o, lambda px, py, pz, y=y, z=z, x=x: ((px - x + 9) / 18, (math.degrees(math.atan2(pz - z, py - y)) % 120) / 120))
    for x in (-50, 50):
        _rail(s, x, 24, -15.7)
        for y, z, r in (big, small):
            s.lathe((x, y, z), [(r, -1.2), (r + 0.3, -1.2), (r + 0.3, 1.2), (r, 1.2)], "rod", 20, "x")

    def marker(name, colour):
        i, d = drawing(256, 128, colour)
        d.polygon([(60, 112), (320, 112), (320, 70), (450, 128), (320, 186), (320, 144), (60, 144)], fill="#e4e4de")
        return art(name, done(i))

    looks = {"foil": Look("#b2b4b5", 0.36, 0.85, vary=0.06, grit=0.5, grit_size=1.6, dirt=0.35, smudge=0.25), "foam": Look("#1c1d1e", 0.85, vary=0.08, grit=0.2, dirt=0.3), "tape": Look("#bfc1c2", 0.3, 0.9, vary=0.05, dirt=0.2), "foamtape": Look("#101011", 0.5),
             "zinc": SPANGLE, "rod": ZINC, "gap": GAP, "warm": Look("#ffffff", 0.4, picture=marker("pipe_warm", "#8f1f16"), dirt=0.3), "cold": Look("#ffffff", 0.4, picture=marker("pipe_cold", "#1f5b84"), dirt=0.3)}
    return s, looks, (1024, 1024)


def cable_tray(tex):
    s = Shape(206)
    r = random.Random(8)
    s.box((-100, -15, -6), (100, 15, -5.85), "floor", 0)
    for k in (-1, 1):
        y0, y1 = sorted((k * 15, k * 14.85))
        s.box((-100, y0, -6), (100, y1, 0), "zinc", 0)
        y0, y1 = sorted((k * 15, k * 14.0))
        s.box((-100, y0, -0.15), (100, y1, 0), "zinc", 0)
        y0, y1 = sorted((k * 15.0, k * 15.25))
        s.box((90, y0, -5), (100, y1, -1), "rod", 0.05)
        for x in (92.5, 97.5):
            s.lathe((x, k * 15.25, -3), [(0.55, 0), (0.55, k * 0.4), (0, k * 0.4)], "rod", 6, "y")
    ys = [-12.6, -10.4, -8.7, -6.2, -4.4, -2.0, 0.4, 2.2, 4.4, 7.0, 9.4, 11.8]
    r.shuffle(ys)
    for n, y in enumerate(ys):
        code, wide = LOOM[n % len(LOOM)]
        wide *= 1.35 if n % 3 == 0 else 1.0
        layer = 0 if n < 8 else 1.1
        points = []
        for k in range(11):
            x = -100 + 20 * k
            calm = 0 if k in (0, 10) else 1
            points.append((x, y + calm * r.uniform(-1.1, 1.1), -5.8 + wide + layer + calm * r.uniform(0, 0.5)))
        s.pipe(points, wide, "cable", 6, tint=_tone(code), grain="x")
    for x in (-62, 38):
        s.box((x, -13.5, -5.7), (x + 0.5, 13.5, -5.55), "gap", 0)
    for x in (-50, 50):
        _rail(s, x, 21, -6)
    i, d = drawing(200, 200, "#a2a6a8")
    for x in (50, 150, 250, 350):
        for y in (20, 220):
            o = 100 if x in (150, 350) else 0
            d.rounded_rectangle((x - 14, y + o, x + 14, y + o + 100), 14, fill="#1d1f20", outline="#7a7e80", width=3)
    return s, {"zinc": SPANGLE, "floor": Look("#ffffff", 0.45, 0.85, picture=art("tray", done(i)), picture_cm=10, vary=0.06, dirt=0.3), "rod": ZINC, "cable": CABLE, "gap": GAP}, (1024, 1024)


def cable_bundle(tex):
    """Seven cables that slipped off their tray and hang in a loop, 120 cm between the ends."""
    s = Shape(207)
    r = random.Random(4)
    n = 14
    for c in range(8):
        code, wide = LOOM[c]
        a0, off, sag = r.uniform(0, 6.28), 0.25 + 0.95 * (c > 0), r.uniform(-2.2, 2.2) if c < 6 else 7 + 4 * (c - 6)
        if c >= 6:  # two that hang lower
            off = 2.2
        points = []
        for k in range(n + 1):
            u = 2 * k / n - 1
            z = -(46 + sag) * (1 - abs(u) ** 2.3)
            a = a0 + u * 2.2
            loose = 1 + 0.6 * math.sin(k * 1.3 + c) * (0 < k < n)
            points.append((60 * u, off * loose * math.cos(a) + 1.5 * math.sin(u * 3), z + off * loose * math.sin(a) * 0.8 - (0.0 if 0 < k < n else 0.2)))
        s.pipe(points, wide * 0.95, "cable", 6, tint=_tone(code))
    for u, tilt in ((-0.78, 62), (-0.2, 14), (0.55, -44)):
        z = -46 * (1 - abs(u) ** 2.3)
        s.lathe((0, 0, 0), [(1.75, -0.3), (1.95, -0.28), (1.95, 0.28), (1.75, 0.3)], "tie", 12, "x", turn=shift(60 * u, 1.5 * math.sin(u * 3), z) @ turned("y", tilt))
    for x in (-60, 60):
        s.box((x - 1.6, -2.6, -0.5), (x + 1.6, 2.6, 0), "rod", 0.1)
        s.lathe((x, 0, 0), [(2.1, -0.4), (2.1, -2.2), (1.8, -2.4)], "rod", 12)
    return s, {"cable": CABLE, "tie": Look("#121314", 0.5), "rod": ZINC, "gap": GAP}, (512, 512)


# ---------------------------------------------------------------- doors: leaves from x = 0 (hinge) to x = 90, 4 cm thick


def handle(s, x, z, side, towards, lock="cylinder", y=2.0):
    """A bent bar of steel on a round rose, with a second rose for the key."""
    o = lambda d: side * (y + d)
    s.lathe((x, side * y, z), [(2.6, 0), (2.6, side * 0.6), (2.4, side * 0.8), (1.0, side * 0.8)], "steel", 20, "y")
    s.lathe((x, side * y, z), [(1.0, side * 0.7), (1.0, side * 3.0)], "steel", 12, "y")
    s.pipe([(x, o(2.6), z), (x, o(4.0), z), (x + towards * 0.35, o(4.75), z), (x + towards * 1.2, o(5.2), z), (x + towards * 3, o(5.3), z), (x + towards * 12.6, o(5.3), z), (x + towards * 13, o(5.2), z)], [1.0, 1.0, 1.02, 1.02, 1.0, 1.0, 0.8], "steel", 12)
    if lock:
        s.lathe((x, side * y, z - 8), [(2.6, 0), (2.6, side * 0.6), (2.4, side * 0.8), (0, side * 0.8)], "steel", 20, "y")
        if lock == "cylinder":
            s.lathe((x, o(0.8), z - 7.6), [(0.85, 0), (0.85, side * 0.35), (0.75, side * 0.45), (0, side * 0.45)], "brass", 14, "y")
            y0, y1 = sorted((o(0.8), o(1.1)))
            s.box((x - 0.42, y0, z - 9.4), (x + 0.42, y1, z - 7.8), "brass", 0.1)
            y0, y1 = sorted((o(1.2), o(1.29)))
            s.box((x - 0.1, y0, z - 8.0), (x + 0.1, y1, z - 7.1), "gap", 0)
        else:
            y0, y1 = sorted((o(0.7), o(0.83)))
            s.box((x - 0.18, y0, z - 9.1), (x + 0.18, y1, z - 7.6), "gap", 0)
            s.lathe((x, o(0.7), z - 7.5), [(0.42, side * 0.13), (0, side * 0.131)], "gap", 10, "y")


def _edge_parts(s, hinges=(24, 186), lock=105):
    """What a leaf has on its edges: the lock's plate with bolt and latch, and the hinges."""
    s.box((89.95, -1.1, lock - 15), (90.12, 1.1, lock + 8), "steel", 0.05)
    s.box((90.0, -0.65, lock - 1.6), (90.9, 0.65, lock + 1.6), "steel", 0.3)
    s.box((90.05, -0.6, lock - 9.5), (90.2, 0.6, lock - 6.3), "gap", 0)
    for z in hinges:
        _hinge(s, -0.55, 2.35, z, 9)
        s.box((0.0, 1.95, z - 4), (3.0, 2.12, z + 4), "steel", 0.05)


def _leaf(s, material, soft=0.25, low=0.6, hole=None, hole_r=0.05, grain="z"):
    for hi in (2, -2):
        slab(s, (0, low, 90, 210), 0.12, 0, hi, material, soft=soft, n=1, hole=hole, hole_r=hole_r, grain=grain)


DOOR = {"steel": STEEL, "black": BLACK, "gap": GAP, "brass": Look("#b9a66a", 0.32, 1.0, dirt=0.3)}


def door_white(tex):
    s = Shape(301)
    _leaf(s, "paint")
    for side in (1, -1):
        handle(s, 82, 105, side, -1, "bit")
    _edge_parts(s)
    return s, {**DOOR, "paint": painted("#d6d4cc", 0.34, 0.16, "#a79c88", metal=0.0, dirt=0.3, scratch=0.35, vary=0.025, grime=0.35)}, (1024, 1024)


def _peephole(s, x, z):
    for k in (-1, 1):
        s.lathe((x, k * 2.0, z), [(1.35, 0), (1.3, k * 0.3), (0.85, k * 0.45), (0.6, k * 0.3)], "steel", 16, "y")
        s.lathe((x, k * 2.0, z), [(0.62, k * 0.3), (0.3, k * 0.42), (0, k * 0.45)], "lens", 10, "y")


def door_entrance(tex):
    """The door of a flat: from the stairs (+y) a knob, a peephole and a plate for a number, inside a lever and a guard."""
    s = Shape(302)
    _leaf(s, "wood", 0.3)
    for z in (52.5, 157.5):  # three fields between shallow grooves
        for k in (1, -1):
            y0, y1 = sorted((k * 1.99, k * 2.02))
            s.box((0.3, y0, z - 0.35), (89.7, y1, z + 0.35), "groove", 0)
    # outside: a long safety plate with a knob
    slab(s, (79.4, 88, 84.6, 114), 1.2, 2.0, 3.1, "steel", soft=0.35, n=3)
    s.lathe((82, 3.1, 106.5), [(1.5, 0), (1.5, 1.6), (2.0, 2.4), (2.7, 3.6), (2.75, 4.6), (2.3, 5.2), (0, 5.3)], "steel", 22, "y")
    s.lathe((82, 3.1, 94.2), [(1.05, 0), (1.05, 0.3), (0.85, 0.42), (0, 0.42)], "brass", 16, "y")
    s.box((81.9, 3.5, 93.7), (82.1, 3.55, 94.8), "gap", 0)
    # inside: plate, lever, the turn of the lock, a swinging guard
    slab(s, (79.6, 88, 84.4, 114), 1.2, -2.0, -2.9, "steel", soft=0.3, n=3)
    handle(s, 82, 106.5, -1, -1, None, 2.5)
    s.lathe((82, -2.9, 94.2), [(1.0, 0), (1.0, -0.6), (0, -0.6)], "brass", 16, "y")
    s.box((81.7, -5.2, 92.6), (82.3, -3.2, 95.8), "steel", 0.2)
    s.box((78, -3.0, 129), (88, -2.0, 133), "steel", 0.3)
    s.pipe([(79.5, -3.4, 131), (76, -3.9, 131.9), (66, -3.9, 131.9), (64.6, -3.9, 131), (66, -3.9, 130.1), (76, -3.9, 130.1), (79.5, -3.4, 131)], 0.38, "steel", 8)
    _peephole(s, 45, 151)
    s.box((38.5, 1.98, 158.6), (51.5, 2.22, 164.6), "plate", 0.08, skip="-y")
    for x in (39.5, 50.5):
        screw(s, (x, 2.2, 161.6), r=0.26)
    _edge_parts(s, (22, 105, 188), 103)
    s.box((0.4, -1.4, 0.05), (89.6, 1.4, 1.2), "black", 0.1)
    return s, {**DOOR, "wood": wood({"oak": faded(tex["oak"], 0.7, (132, 104, 77), 1.2)}, "oak", rough=0.44, wear=0.12, wear_colour="#8f7352", dirt=0.3, scratch=0.25, vary=0.05), "groove": Look("#2a1d12", 0.7), "lens": Look("#0a0b0d", 0.05), "plate": Look("#c3b89a", 0.3, 0.9, brushed="x", dirt=0.2)}, (1024, 1024)


def door_hotel(tex):
    s = Shape(303)
    _leaf(s, "wood", 0.25)
    # the lock for cards: a tall steel body, a dark field for the card with one lit dot, a lever
    slab(s, (78.2, 92, 86.2, 121), 1.4, 2.0, 4.0, "steel", soft=0.4, n=3)
    slab(s, (78.9, 109.5, 85.5, 120.3), 1.0, 3.9, 4.12, "card", soft=0.05, n=3, fit=(0, 78.9, 85.5, 2, 109.5, 120.3))
    s.lathe((82.2, 4.1, 119.2), [(0.3, 0), (0.28, 0.06), (0, 0.07)], "x", 10, "y", node="Glow")
    handle(s, 82.2, 101, 1, -1, None, 3.6)
    slab(s, (79.2, 92, 85.2, 118), 1.2, -2.0, -3.0, "steel", soft=0.35, n=3)
    handle(s, 82.2, 101, -1, -1, None, 2.6)
    s.lathe((82.2, -3.0, 112), [(1.4, 0), (1.4, -0.5), (0.9, -0.7), (0, -0.7)], "steel", 16, "y")
    s.box((81.9, -5.0, 110.4), (82.5, -3.4, 113.6), "steel", 0.2)
    _peephole(s, 45, 151)
    # a card hung over the lever outside: do not disturb, in our own drawing
    s.profile([(72.0, 97.0), (72.0, 76.5), (80.8, 76.5), (80.8, 97.0), (79.4, 99.6), (76.4, 100.4), (73.4, 99.6)], 5.6, 5.9, "hang", "y", 0, fit=(0, 72, 80.8, 2, 76.5, 100.4), turn=around(("y", 3, (76, 5, 100))))
    _edge_parts(s, (22, 105, 188), 101)
    i, d = drawing(128, 208, "#0d0e10")
    for k in range(3):
        r = 30 + k * 26
        d.arc((86 - r, 210 - r, 86 + r, 210 + r), -45, 45, fill="#9aa0a4", width=9)
    d.rounded_rectangle((44, 172, 84, 248), 8, outline="#9aa0a4", width=8)
    c, q = drawing(176, 478, "#7a2320")
    q.ellipse((96, 120, 256, 280), fill="#e8e2d2")
    q.ellipse((140, 92, 290, 242), fill="#7a2320")
    q.text((176, 420), "SHH", font=font(110, "Bold"), fill="#e8e2d2", anchor="mm")
    q.line((60, 520, 292, 520), fill="#e8e2d2", width=5)
    q.text((176, 590), "please do", font=font(46, "Medium"), fill="#e8e2d2", anchor="mm")
    q.text((176, 650), "not disturb", font=font(46, "Medium"), fill="#e8e2d2", anchor="mm")
    looks = {**DOOR, "wood": wood(tex, "walnut", tone="#8f8078", rough=0.42, wear=0.1, wear_colour="#6d5540", dirt=0.3, scratch=0.2, vary=0.05), "lens": Look("#0a0b0d", 0.05), "x": BLACK, "card": Look("#ffffff", 0.12, picture=art("lock", done(i)), smudge=0.2), "hang": Look("#ffffff", 0.6, picture=art("hang", done(c)))}
    return s, looks, (1024, 1024)


def _pane(s, hole, material, wide=1.6, proud=0.5):
    """Beads around a window in a leaf, and the clear glass in it."""
    x0, z0, x1, z1 = hole
    for hi in (2 + proud, -2 - proud):
        k = 1 if hi > 0 else -1
        slab(s, (x0 - wide, z0 - wide, x1 + wide, z1 + wide), 0.2, k * 1.9, hi, material, soft=0.2, n=1, hole=(x0 + 0.7, z0 + 0.7, x1 - 0.7, z1 - 0.7))
        slab(s, (x0 - 0.05, z0 - 0.05, x1 + 0.05, z1 + 0.05), 0.05, k * 0.3, k * 1.95, material, soft=0.02, n=1, hole=(x0 + 0.7, z0 + 0.7, x1 - 0.7, z1 - 0.7))
    s.box((x0, -0.3, z0), (x1, 0.3, z1), "x", 0, node="Glass")


def door_office(tex):
    s = Shape(304)
    hole = (56, 32, 72, 192)
    _leaf(s, "wood", 0.2, hole=hole)
    _pane(s, hole, "alu", 1.2, 0.35)
    for side in (1, -1):
        handle(s, 82, 105, side, -1)
        y0, y1 = sorted((side * 1.98, side * 2.12))
        s.box((1.5, y0, 1.2), (88.5, y1, 16), "kick", 0.04, skip="-y" if side > 0 else "+y")
    _edge_parts(s)
    return s, {**DOOR, "x": BLACK, "alu": ALU, "kick": Look("#a7a9aa", 0.38, 1.0, brushed="x", scratch=0.6, dirt=0.4, vary=0.06), "wood": wood(tex, "oak", tone="#dccbb0", rough=0.45, wear=0.1, wear_colour="#c4a883", dirt=0.25, scratch=0.15, vary=0.04)}, (1024, 1024)


def door_fire(tex):
    """Grey steel: the bar to push is on +y, the lever on the other side; a window of wired glass."""
    s = Shape(305)
    hole = (31, 128, 59, 186)
    _leaf(s, "paint", 0.2, hole=hole)
    _pane(s, hole, "dark", 2.0, 0.7)
    for k in range(1, 14):  # the wires in the glass
        x = hole[0] + k * 2
        s.rod((x, 0, hole[1]), (x, 0, hole[3]), 0.035, "x", 3, 0, node="Wire")
    for k in range(1, 29):
        z = hole[1] + k * 2
        s.rod((hole[0], 0, z), (hole[2], 0, z), 0.035, "x", 3, 0, node="Wire")
    s.box((2.5, 2.0, 98.6), (87.5, 2.9, 106.4), "dark", 0.2)
    s.box((9, 2.8, 99.4), (72, 5.6, 105.6), "bar", 0.8, 2)
    slab(s, (72.4, 96.6, 87.6, 108.4), 1.2, 2.0, 6.4, "dark", soft=0.6, n=3)
    slab(s, (2.2, 97.4, 8.6, 107.6), 1.0, 2.0, 5.6, "dark", soft=0.5, n=3)
    s.box((14, 5.55, 100.4), (52, 5.66, 104.6), "push", 0, skip="-y", fit=(0, 14, 52, 2, 100.4, 104.6))
    handle(s, 82, 102.5, -1, -1)
    # the closer
    s.box((5, 2.0, 199), (28, 6.2, 205.6), "closer", 0.5, 2)
    s.rod((10.5, 4.2, 205.5), (10.5, 4.2, 207), 1.0, "steel", 12)
    s.box((9.8, 3.6, 206.8), (36, 4.8, 207.5), "steel", 0.15, turn=("z", 8, (10.5, 4.2, 207)))
    for side in (1, -1):
        y0, y1 = sorted((side * 1.98, side * 2.06))
        s.box((36, y0, 150 - 40), (54, y1, 116.2), "sign", 0, skip="-y" if side > 0 else "+y", fit=(0, 36 if side > 0 else 54, 54 if side > 0 else 36, 2, 110, 116.2))
    for z in (24, 105, 186):
        _hinge(s, -0.55, 2.35, z, 11)
        s.box((0, 1.95, z - 5), (3.4, 2.15, z + 5), "steel", 0.05)
    s.box((89.95, -1.1, 88), (90.12, 1.1, 112), "steel", 0.05)
    s.box((90.0, -0.65, 101), (90.9, 0.65, 104), "steel", 0.3)
    i, d = drawing(384, 128, "#1c5a3a")
    d.rectangle((10, 10, 757, 245), outline="#e8ece6", width=7)
    d.text((384, 86), "FIRE DOOR", font=font(88, "Bold"), fill="#eef1ea", anchor="mm")
    d.text((384, 178), "KEEP SHUT", font=font(66, "Bold"), fill="#eef1ea", anchor="mm")
    p, q = drawing(512, 60, "#1c5a3a")
    q.text((512, 60), "PUSH  TO  OPEN", font=font(76, "Bold"), fill="#eef1ea", anchor="mm")
    looks = {**DOOR, "x": BLACK, "paint": painted("#8b908f", 0.4, 0.25, "#5d5f60", dirt=0.35, scratch=0.5, vary=0.05, grime=0.35), "dark": coat("#26282a", 0.45, scratch=0.3), "bar": Look("#b4b6b8", 0.32, 1.0, brushed="x", scratch=0.4, dirt=0.25, smudge=0.12), "closer": ALU,
             "sign": Look("#ffffff", 0.35, picture=art("fire_door", done(i)), dirt=0.2), "push": Look("#ffffff", 0.35, picture=art("push", done(p)))}
    return s, looks, (1024, 1024)


def door_service(tex):
    s = Shape(306)
    _leaf(s, "paint", 0.2)
    for side in (1, -1):
        k = side
        y0, y1 = sorted((k * 2.0, k * 2.6))
        slab(s, (22, 18, 68, 48), 0.4, k * 1.95, k * 2.7, "paint", soft=0.2, n=1, hole=(24.4, 20.4, 65.6, 45.6))
        s.box((24.4, *sorted((k * 2.0, k * 2.04))[:1], 20.4), (65.6, sorted((k * 2.0, k * 2.04))[1], 45.6), "gap", 0)
        for j in range(11):
            z = 21.4 + j * 2.25
            s.profile([(k * 2.02, z + 1.7), (k * 2.62, z + 0.1), (k * 2.72, z + 0.2), (k * 2.12, z + 1.8)], 24.3, 65.7, "paint", "x", 0)
        s.box((2, *sorted((k * 1.98, k * 2.1))[:1], 1.5), (88, sorted((k * 1.98, k * 2.1))[1], 12), "kick", 0.04)
        _lever(s, 82, 105, side, -1)
    s.box((30, 1.98, 148), (60, 2.12, 160), "sign", 0.05, skip="-y", fit=(0, 30, 60, 2, 148, 160))
    _edge_parts(s, (22, 105, 188))
    i, d = drawing(384, 154, "#d9d8d1")
    d.rectangle((10, 10, 757, 297), outline="#23262a", width=8)
    d.text((384, 118), "SERVICE", font=font(112, "Bold"), fill="#23262a", anchor="mm")
    d.text((384, 222), "Staff only", font=font(68, "Medium"), fill="#23262a", anchor="mm")
    return s, {**DOOR, "paint": painted("#6f7779", 0.42, 0.3, "#55585a", dirt=0.4, scratch=0.6, vary=0.06, grime=0.4), "kick": Look("#9fa1a2", 0.4, 1.0, brushed="x", scratch=1.0, dirt=0.5, vary=0.09), "sign": Look("#ffffff", 0.4, picture=art("service", done(i)), dirt=0.2)}, (1024, 1024)


def _around_opening(s, outline, material, half=45, high=212, **more):
    """Runs a profile up, across and down an opening. The outline is (away from the opening, y)."""
    foot = lambda k: [(k * (half + u), y, 0) for u, y in outline]
    head = lambda k: [(k * (half + u), y, high + u) for u, y in outline]
    return skin(s, [foot(-1), head(-1), head(1), foot(1)], material, (True, True), **more)


def _strike(s, y=0.0, x=43.4):
    s.box((x - 0.12, y - 1.1, 96), (x + 0.02, y + 1.1, 116), "steel", 0.03)
    for z0, z1 in ((103, 107.4), (97, 101)):
        s.box((x - 0.16, y - 0.8, z0), (x - 0.08, y + 0.8, z1), "gap", 0)


def door_frame(tex):
    """White lining and casing for a hole of 90 x 212 in a wall of 12."""
    s = Shape(307)
    p = [(0.05, 6.0), (0.05, -6.0), (6.0, -6.0), (6.0, -6.9), (5.7, -7.2), (5.0, -7.3), (-0.6, -7.3), (-1.0, -7.0), (-1.0, -6.2), (-1.6, -6.2), (-1.6, -4.0), (-2.7, -4.0), (-2.7, -2.15), (-1.6, -2.15), (-1.6, 6.2), (-1.0, 6.2), (-1.0, 7.0), (-0.6, 7.3), (5.0, 7.3), (5.7, 7.2), (6.0, 6.9), (6.0, 6.0)]
    _around_opening(s, p, "paint")
    _around_opening(s, [(-1.62, -2.2), (-2.5, -2.2), (-2.4, -1.75), (-1.62, -1.75)], "seal")
    _strike(s)
    return s, {"paint": painted("#d6d4cc", 0.34, 0.14, "#a79c88", metal=0.0, dirt=0.35, scratch=0.3, vary=0.025, grime=0.4), "seal": Look("#8d8b84", 0.7), "steel": STEEL, "gap": GAP}, (1024, 1024)


def door_frame_steel(tex):
    s = Shape(308)
    p = [(0.05, 6.0), (0.05, -6.0), (4.6, -6.0), (4.6, -7.4), (4.3, -7.7), (-1.4, -7.7), (-1.9, -7.2), (-1.9, -4.6), (-3.0, -4.1), (-3.0, -2.2), (-1.9, -2.2), (-1.9, 7.2), (-1.4, 7.7), (4.3, 7.7), (4.6, 7.4), (4.6, 6.0)]
    _around_opening(s, p, "paint")
    _around_opening(s, [(-1.92, -2.25), (-2.8, -2.25), (-2.7, -1.7), (-1.92, -1.7)], "seal")
    _strike(s, x=43.1)
    return s, {"paint": painted("#7d8385", 0.42, 0.3, "#55585a", dirt=0.4, scratch=0.6, vary=0.05, grime=0.45), "seal": RUBBER, "steel": STEEL, "gap": GAP}, (1024, 1024)


# ---------------------------------------------------------------- office: papers and screens, all words invented

SOUNDS = ("ba", "ken", "tor", "li", "ve", "mar", "nu", "sel", "dra", "ti", "ro", "pan", "ge", "win", "sol", "fa", "ner", "ka", "um", "el", "or", "in", "est", "al", "que", "ris")


def word(r, cap=False):
    w = "".join(r.choice(SOUNDS) for _ in range(r.randint(1, 3)))
    return w.capitalize() if cap else w


def sentence(d, r, x0, y, x1, f, fill):
    """Fills one line with words that mean nothing."""
    x = x0
    while True:
        w = word(r)
        wide = d.textlength(w + " ", font=f)
        if x + wide > x1:
            return
        d.text((x, y), w, font=f, fill=fill)
        x += wide


def page(seed, w=420, h=594, chart=True, tone="#deddd7"):
    """A printed sheet: a heading, paragraphs, sometimes bars or a table."""
    r = random.Random(seed)
    i, d = drawing(w, h, tone)
    W, H = w * 2, h * 2
    m, y = W * 0.09, H * 0.06
    d.text((m, y), f"{word(r, True)} {word(r)} {r.randint(2, 40)}", font=font(round(W * 0.05), "Bold"), fill="#25282c")
    y += H * 0.055
    small = font(round(W * 0.019), "Regular")
    while y < H * 0.9:
        what = r.random()
        if chart and what < 0.2 and y < H * 0.68:
            d.rectangle((m, y, W - m, y + H * 0.2), outline="#9b9c9a", width=2)
            n = r.randint(7, 12)
            for k in range(n):
                q = r.uniform(0.15, 0.9) * H * 0.18
                x = m + (W - 2 * m) * (k + 0.2) / n
                d.rectangle((x, y + H * 0.195 - q, x + (W - 2 * m) * 0.6 / n, y + H * 0.195), fill=r.choice(("#4d6f8c", "#4d6f8c", "#a8683d")))
            y += H * 0.225
        elif chart and what < 0.36 and y < H * 0.74:
            for k in range(6):
                yy = y + k * H * 0.021
                d.line((m, yy, W - m, yy), fill="#b0b1ae", width=2)
                if k < 5:
                    for c in range(5):
                        d.text((m + c * (W - 2 * m) / 5 + 6, yy + 4), word(r) if c == 0 or k == 0 else f"{r.randint(10, 9999)}", font=small, fill="#3a3d41")
            y += H * 0.13
        else:
            for k in range(r.randint(3, 7)):
                sentence(d, r, m, y, W - m if k else W - m * r.uniform(1, 4), small, "#45484c")
                y += H * 0.0165
            y += H * 0.014
    d.text((W / 2, H * 0.955), f"{r.randint(1, 9)} / {r.randint(9, 24)}", font=small, fill="#6d7074", anchor="mm")
    return done(i)


def _bar_of_screen(d, W, H, r):
    d.rectangle((0, H - 40, W, H), fill="#1c2026")
    d.rounded_rectangle((14, H - 31, 36, H - 9), 5, fill="#5b7f9c")
    for k in range(7):
        d.rounded_rectangle((60 + k * 40, H - 32, 84 + k * 40, H - 8), 6, fill=("#7d8790", "#a0693d", "#4f7d5c", "#7d8790", "#5b6d9c", "#8d8f92", "#94604f")[k])
    d.text((W - 70, H - 20), "21:52", font=font(17, "Medium"), fill="#c9ced2", anchor="mm")


def spreadsheet(w=1024, h=576):
    r = random.Random(17)
    i = Image.new("RGB", (w, h), "#d3d5d6")
    d = ImageDraw.Draw(i)
    d.rectangle((0, 0, w, 28), fill="#33475a")
    d.text((14, 14), "budget_draft_v7_final_b", font=font(14, "Medium"), fill="#d6dce0", anchor="lm")
    d.rectangle((0, 28, w, 84), fill="#c3c7ca")
    x = 14
    for n in (3, 5, 4, 6, 3):
        for k in range(n):
            d.rounded_rectangle((x, 38, x + 20, 58), 3, fill=r.choice(("#8d959b", "#7b8790", "#9aa0a4", "#6f8aa0")))
            x += 26
        d.line((x + 2, 36, x + 2, 78), fill="#a9aeb2", width=1)
        x += 12
    d.rectangle((0, 84, w, 104), fill="#e0e2e2")
    d.text((10, 94), "F19    =SUM(F4:F18)*1.07", font=font(12, "Regular"), fill="#3b4147", anchor="lm")
    f, b, top, step = font(12, "Regular"), font(12, "SemiBold"), 122, 19
    widths = [34, 118, 84, 72, 72, 80, 84, 72]
    d.rectangle((0, 104, w, 122), fill="#bfc4c7")
    xs = [0]
    for wide in widths:
        xs.append(xs[-1] + wide)
    for k, letter in enumerate("ABCDEFG"):
        d.text(((xs[k + 1] + xs[k + 2]) / 2, 113), letter, font=f, fill="#4b5258", anchor="mm")
    heads = ["Item", "Region", "Qty", "Rate", "Total", "Due", "Open"]
    for row in range(22):
        y = top + row * step
        d.rectangle((0, y, 34, y + step), fill="#c6cacc")
        d.text((17, y + step / 2), str(row + 1), font=f, fill="#565d63", anchor="mm")
        if row == 1:
            d.rectangle((34, y, xs[8], y + step), fill="#7e97aa")
        elif row in (9, 18):
            d.rectangle((34, y, xs[8], y + step), fill="#b9c4cb")
        elif row in (6, 13):
            d.rectangle((xs[5], y, xs[6], y + step), fill="#cfa08c")
        for c in range(7):
            x0, x1 = xs[c + 1], xs[c + 2]
            if row == 1:
                d.text((x0 + 6, y + step / 2), heads[c], font=b, fill="#f0f2f2", anchor="lm")
            elif row > 1 and row < 20:
                if c < 2:
                    d.text((x0 + 6, y + step / 2), "Sum" if row in (9, 18) and c == 0 else word(r, True), font=b if row in (9, 18) else f, fill="#31363b", anchor="lm")
                elif r.random() < 0.92:
                    d.text((x1 - 6, y + step / 2), f"{r.randint(12, 9800) / (1 if c in (2, 5) else 10):,.1f}" if c != 5 else f"{r.randint(1, 28)}.{r.randint(1, 12)}.", font=b if row in (9, 18) else f, fill="#8a2f22" if r.random() < 0.08 else "#31363b", anchor="rm")
    for x in xs[1:]:
        d.line((x, 104, x, h - 40), fill="#b3b9bc", width=1)
    for row in range(23):
        d.line((0, top + row * step, xs[8], top + row * step), fill="#b9bfc2", width=1)
    d.rectangle((xs[5], top + 18 * step, xs[6], top + 19 * step), outline="#22405a", width=2)
    # a chart beside the table
    x0, y0, x1, y1 = xs[8] + 26, 142, w - 26, 330
    d.rectangle((x0, y0, x1, y1), fill="#e3e4e3", outline="#a3a9ad")
    d.text(((x0 + x1) / 2, y0 + 16), "Quarter 3, plan and real", font=b, fill="#3b4147", anchor="mm")
    for k in range(9):
        x = x0 + 26 + k * (x1 - x0 - 50) / 9
        a, q = r.uniform(30, 120), r.uniform(30, 130)
        d.rectangle((x, y1 - 20 - a, x + 12, y1 - 20), fill="#5d7f99")
        d.rectangle((x + 13, y1 - 20 - q, x + 25, y1 - 20), fill="#b17a4c")
    d.line((x0 + 18, y1 - 20, x1 - 14, y1 - 20), fill="#6a7278", width=1)
    x0, y0, x1, y1 = xs[8] + 26, 350, w - 26, 512
    d.rectangle((x0, y0, x1, y1), fill="#dccf9b", outline="#b7a86c")
    for k in range(6):
        sentence(d, r, x0 + 12, y0 + 12 + k * 22, x1 - 12 - (k == 5) * 120, font(14, "Regular"), "#4a4428")
    _bar_of_screen(d, w, h, r)
    return i


def letter_on_screen(w=1024, h=576):
    r = random.Random(29)
    i = Image.new("RGB", (w, h), "#9fa5a9")
    d = ImageDraw.Draw(i)
    d.rectangle((0, 0, w, 30), fill="#4a3f56")
    d.text((14, 15), "minutes_tuesday - not saved", font=font(14, "Medium"), fill="#ddd9e0", anchor="lm")
    d.rectangle((0, 30, w, 66), fill="#c6c9cb")
    for k in range(24):
        d.rounded_rectangle((14 + k * 30, 38, 34 + k * 30, 58), 3, fill=r.choice(("#8d959b", "#7b8790", "#9aa0a4")))
    d.rectangle((0, 66, 190, h - 40), fill="#b9bec1")
    for k in range(5):
        d.rectangle((38, 84 + k * 92, 152, 84 + k * 92 + 78), fill="#dcdcd8", outline="#4d6f8c" if k == 1 else "#a2a7aa", width=3 if k == 1 else 1)
        for j in range(8):
            d.line((48, 94 + k * 92 + j * 8, r.randint(90, 142), 94 + k * 92 + j * 8), fill="#a3a7a9", width=2)
    d.rectangle((262, 84, 852, h - 40), fill="#e0dfda")
    d.text((312, 116), f"{word(r, True)} {word(r)}: {word(r)} {word(r)}", font=font(24, "Bold"), fill="#2c2f33")
    y = 162
    for part in range(4):
        d.text((312, y), f"{part + 1}. {word(r, True)} {word(r)}", font=font(15, "SemiBold"), fill="#33475a")
        y += 24
        for k in range(r.randint(3, 5)):
            sentence(d, r, 312, y, 800, font(13, "Regular"), "#45494d")
            y += 18
        y += 12
    d.rectangle((312, y - 8, 313, y + 8), fill="#111111")
    _bar_of_screen(d, w, h, r)
    return i


def broken_screen(w=1024, h=576):
    """What is left of a picture when the glass was hit: bands, black ink, a web of cracks."""
    r = random.Random(5)
    i = Image.eval(spreadsheet(w, h), lambda v: round(v * 0.55))
    d = ImageDraw.Draw(i)
    for k in range(46):  # dead columns
        x = int(abs(r.gauss(0.72, 0.17)) * w) % w
        d.line((x, 0, x, h), fill=r.choice(("#1fae9a", "#b02c86", "#d8d8d8", "#0b0b0c", "#2b4fc0", "#0b0b0c", "#b9a12a")), width=r.choice((1, 1, 2, 3)))
    ink = Image.new("L", (w, h), 0)
    q = ImageDraw.Draw(ink)
    cx, cy = 640, 250
    for k in range(60):
        a, b = r.uniform(0, 6.28), abs(r.gauss(0, 105))
        x, y, s = cx + 1.5 * b * math.cos(a), cy + b * math.sin(a), r.uniform(14, 62) * max(0.2, 1 - b / 330)
        q.ellipse((x - s, y - s * 0.8, x + s, y + s * 0.8), fill=255)
    ink = ink.filter(ImageFilter.GaussianBlur(5)).point(lambda v: min(255, max(0, (v - 90) * 4)))
    i.paste("#050506", (0, 0), ink)
    d = ImageDraw.Draw(i)
    rays = []
    for k in range(23):
        a = k * 2 * math.pi / 23 + r.uniform(-0.12, 0.12)
        x, y, points = cx, cy, [(cx, cy)]
        for step in range(r.randint(4, 11)):
            a += r.uniform(-0.16, 0.16)
            long = 18 + step * 13
            x, y = x + long * math.cos(a), y + long * math.sin(a)
            points.append((x, y))
        rays.append(points)
        d.line(points, fill="#aeb4b8", width=2)
    for ring in range(1, 6):
        for one, two in zip(rays, rays[1:] + rays[:1]):
            if len(one) > ring and len(two) > ring and r.random() < 0.75:
                d.line((one[ring], two[ring]), fill="#8b9296", width=1)
    for k in range(40):
        x, y = cx + r.gauss(0, 16), cy + r.gauss(0, 14)
        d.polygon([(x + r.uniform(-7, 7), y + r.uniform(-7, 7)) for _ in range(3)], fill=r.choice(("#c9cfd2", "#6b7276", "#e0e3e4")))
    return i


SHELL = Look("#1b1c1e", 0.5, grit=0.2, grit_size=0.08, vary=0.06, dirt=0.25, smudge=0.12)


def _monitor(s):
    """24 inches on a foot of metal; the picture is at y = 2.3, 53 wide and 29.8 high."""
    s.box((-27, -0.6, 18.6), (27, 2.2, 51.6), "shell", 0.25, 2)
    s.box((-26.7, 2.1, 18.9), (26.7, 2.26, 51.3), "shell", 0)
    slab(s, (-17, 22, 17, 47), 2.0, -0.5, -4.2, "shell", soft=1.4, n=3)
    for k in range(9):
        s.box((-9 + k * 2.0, -4.26, 41), (-8 + k * 2.0, -4.1, 44.5), "gap", 0, skip="+y")
    s.box((-3.6, -7.6, 1.2), (3.6, -5.6, 37), "metal", 0.5, 2)
    s.box((-4.5, -6.2, 30.5), (4.5, -3.9, 38.5), "shell", 0.4)
    slab(s, (-12.5, -11, 12.5, 8), 1.2, 0, 1.3, "metal", axis="z", soft=0.3, n=3)
    s.pipe([(6, -4.0, 24), (7, -6.4, 18), (4, -8.4, 9), (2, -10.4, 3), (1, -11.4, 0.4)], 0.32, "shell", 6)


MONITOR = {"shell": SHELL, "gap": GAP, "metal": Look("#8d9092", 0.4, 0.95, dirt=0.25), "x": BLACK}


def _screen(s, image, y=2.24, box=(-26.4, 20.9, 26.4, 50.6), color=False):
    x0, z0, x1, z1 = box
    s.box((x0, y, z0), (x1, y + 0.1, z1), "x", 0, node="Glow", skip="-y", fit=(0, x0, x1, 2, z0, z1))
    s.pictures = {"Glow": {"emissive": image, **({"color": image} if color else {})}}


def monitor_on(tex):
    s = Shape(401)
    _monitor(s)
    _screen(s, spreadsheet())
    s.box((24.6, 2.24, 19.6), (25.4, 2.3, 19.8), "led", 0)
    return s, {**MONITOR, "led": Look("#cfe0ea", 0.3)}, (512, 512)


def monitor_on_b(tex):
    s = Shape(402)
    _monitor(s)
    _screen(s, letter_on_screen())
    return s, MONITOR, (512, 512)


def monitor_off(tex):
    s = Shape(403)
    _monitor(s)
    s.box((-26.4, 2.24, 20.9), (26.4, 2.34, 50.6), "screen", 0, skip="-y")
    return s, {**MONITOR, "screen": Look("#07080a", 0.17, vary=0.02, dirt=0.05, smudge=0.16)}, (512, 512)


def monitor_cracked(tex):
    s = Shape(404)
    _monitor(s)
    _screen(s, broken_screen())
    return s, MONITOR, (512, 512)


def keyboard(tex):
    s = Shape(405)
    tilt = ("x", -3, (0, 6.8, 0))
    m = around(tilt)
    slab(s, (-22, -6.8, 22, 6.8), 0.7, 0.2, 1.7, "shell", axis="z", soft=0.25, n=2, turn=m)
    rows = [(-5.7, [1] * 13), (-3.5, [1] * 13 + [2]), (-1.5, [1.5] + [1] * 12 + [1.5]), (0.5, [1.8] + [1] * 11 + [2.2]), (2.5, [2.3] + [1] * 10 + [2.7]), (4.5, [1.3, 1.3, 1.3, 6.2, 1.3, 1.3, 1.3, 1.3])]
    k = lambda x0, y, x1, y1: s.box((x0, y, 1.6), (x1, y1, 2.35), "key", 0, taper=(0.84, 0.82), skip="-z", turn=tilt, smooth=False)
    for y, widths in rows:
        x, total = -21.3, sum(widths)
        for w in widths:
            wide = w * 29 / total
            k(x + 0.08, y, x + wide - 0.08, y + 1.85)
            x += wide
        for i in range(3):
            if y != 0.5 and not (y == 2.5 and i != 1):
                k(8.4 + i * 1.95, y, 10.2 + i * 1.95, y + 1.85)
        for i in range(4):
            if y > -5:
                k(14.8 + i * 1.75, y, 16.4 + i * 1.75, y + 1.85)
    for x in (-20, 20):
        s.box((x - 1.2, -6, 0), (x + 1.2, -5, 0.9), "shell", 0.1)
    s.pipe([(-6, -6.6, 1.0), (-6, -8.4, 0.8), (-5.2, -10.6, 0.25), (-2.6, -12.4, 0.2)], 0.2, "shell", 5)
    return s, {"shell": SHELL, "key": Look("#222426", 0.55, grit=0.2, vary=0.12, wear=0.0)}, (512, 512)


def mouse(tex):
    s = Shape(406)
    rows = []
    for z, k, off in ((0, 0.93, 0), (0.4, 1.0, 0), (1.5, 1.0, 0), (2.5, 0.9, 0.3), (3.2, 0.68, 0.75), (3.6, 0.34, 1.0), (3.68, 0.05, 1.1)):
        rows.append((z, [(3.1 * k * math.cos(a) * (1 - 0.1 * math.sin(a)), 5.7 * k * math.sin(a) + off) for a in [i * 2 * math.pi / 18 for i in range(18)]]))
    loft(s, rows, "shell", "z", (False, True))
    s.profile([(-5.71, 1.5), (-4.85, 2.52), (-3.14, 3.22), (-0.94, 3.62), (-0.94, 3.3), (-3.0, 2.9), (-4.5, 2.2), (-5.4, 1.4)], -0.06, 0.06, "gap", "x", 0)  # between the two keys
    s.lathe((0, -2.9, 2.72), [(0, -0.36), (0.7, -0.36), (0.82, -0.2), (0.82, 0.2), (0.7, 0.36), (0, 0.36)], "gap", 14, "x")
    s.pipe([(0, -5.2, 0.75), (0, -6.4, 0.7), (0, -7.6, 0.45), (0.5, -10, 0.2), (2.2, -13, 0.2), (2.6, -16, 0.2)], [0.34, 0.3, 0.2, 0.2, 0.2, 0.2], "shell", 6)
    return s, {"shell": Look("#1d1e20", 0.42, vary=0.03, dirt=0.2, smudge=0.1), "gap": GAP}, (256, 256)


def pc_tower(tex):
    s = Shape(407)
    s.box((-8.8, -20, 1.6), (8.8, 18.6, 37), "case", 0.3, 2)
    s.box((-9, 18.5, 1.4), (9, 20.6, 37.4), "front", 0.5, 2)
    s.box((-7.6, 20.5, 3.4), (7.6, 20.64, 24.5), "mesh", 0, skip="-y")
    s.box((-7.8, 20.5, 26.6), (7.8, 20.75, 30.8), "front", 0.15)
    s.lathe((5.6, 20.6, 34.4), [(1.15, 0), (1.15, 0.12), (0.95, 0.2), (0, 0.16)], "metal", 16, "y")
    for x in (-6.4, -4.4):
        s.box((x, 20.55, 33.9), (x + 1.3, 20.63, 34.5), "gap", 0)
    for x in (-2.0, -0.6):
        s.lathe((x, 20.6, 34.2), [(0.32, 0), (0.24, 0.05), (0, 0.05)], "gap", 8, "y")
    s.box((8.78, -18, 4), (8.95, 15, 35), "case", 0.05)
    for k in range(8):
        s.box((8.9, -12 + k * 2.2, 9), (8.99, -11.1 + k * 2.2, 21), "gap", 0, skip="-x")
    s.box((-8, -20.15, 3), (8, -19.95, 36), "metal", 0, skip="+y")  # the back: a plate with ports
    s.lathe((-3, -20.1, 29.5), [(4.4, 0), (4.4, -0.12), (0, -0.13)], "mesh", 20, "y")
    for k in range(5):
        s.box((-7, -20.3, 6 + k * 2.4), (4.5, -20.1, 7.7 + k * 2.4), "case", 0.05)
    s.box((3.2, -20.3, 21), (7.4, -20.1, 35), "gap", 0)
    for x in (-7, 7):
        for y in (-15, 14):
            s.box((x - 1.4, y - 2, 0), (x + 1.4, y + 2, 1.7), "gap", 0.2)
    i, d = drawing(64, 64, "#1c1d1f")
    for y in range(8):
        for x in range(8):
            d.ellipse((x * 16 + (y % 2) * 8 - 5, y * 16 - 5, x * 16 + (y % 2) * 8 + 5, y * 16 + 5), fill="#060607")
    return s, {"case": Look("#1a1b1d", 0.5, 0.3, grit=0.15, vary=0.05, dirt=0.3, scratch=0.15), "front": SHELL, "mesh": Look("#ffffff", 0.6, picture=art("mesh", done(i)), picture_cm=2.4), "metal": ZINC, "gap": GAP}, (512, 512)


def laptop(tex):
    s = Shape(408)
    slab(s, (-17, -12, 17, 11.6), 1.0, 0.25, 1.65, "case", axis="z", soft=0.25, n=3)
    slab(s, (-16, -11, 16, 10.6), 1.0, 0.3, 0.0, "gap", axis="z", soft=0.1, n=2)
    s.box((-15.4, -10.2, 1.6), (15.4, 1.4, 1.69), "keys", 0, skip="-z", fit=(0, -15.4, 15.4, 1, 1.4, -10.2))
    slab(s, (-5.4, 2.8, 5.4, 10), 0.4, 1.6, 1.7, "pad", axis="z", soft=0.03, n=2)
    lid = ("x", 18, (0, -11.6, 1.9))  # 108 degrees open
    m = around(lid)
    loft(s, [(-12.6, rounded((-17, 1.9, 17, 24.8), 1.0, 3)), (-12.35, rounded((-17, 1.9, 17, 24.8), 1.0, 3)), (-12.0, rounded((-16.9, 2.0, 16.9, 24.7), 1.0, 3))], "case", "y", (True, True), turn=m)
    s.box((-16.6, -12.02, 2.6), (16.6, -11.92, 24.4), "bezel", 0, skip="-y", turn=lid)
    s.box((-15.9, -11.94, 4.0), (15.9, -11.86, 22.9), "x", 0, node="Glow", skip="-y", fit=(0, -15.9, 15.9, 2, 4, 22.9), turn=None)
    for o in s.parts["Glow"]:
        p = mathutils.Matrix.Diagonal((0.01, -0.01, 0.01, 1))
        o.data.transform(p @ m @ p.inverted())
    s.rod((-12, -11.9, 1.7), (12, -11.9, 1.7), 0.5, "gap", 10, 0)
    i, d = drawing(1024, 384, "#8b8e90")
    for row, widths in enumerate(([1] * 14, [1] * 13 + [1.9], [1.5] + [1] * 13, [1.8] + [1] * 11 + [2.0], [2.4] + [1] * 10 + [2.3], [1.2, 1, 1.2, 6, 1.2, 1, 1, 1, 1])):
        x, y, total = 8, 10 + row * 126, sum(widths)
        for w in widths:
            wide = w * (2048 - 16) / total
            d.rounded_rectangle((x + 7, y + 6, x + wide - 7, y + (112 if row else 100)), 16, fill="#1b1c1e")
            d.ellipse((x + wide / 2 - 7, y + 48, x + wide / 2 + 7, y + 62), fill="#5b5e60")
            x += wide
    s.pictures = {"Glow": {"emissive": letter_on_screen()}}
    looks = {"case": Look("#8b8e90", 0.42, 0.85, vary=0.02, smudge=0.1, dirt=0.2), "keys": Look("#ffffff", 0.5, picture=art("laptop_keys", done(i)), vary=0.02), "pad": Look("#7d8082", 0.35, 0.6, vary=0.02), "bezel": Look("#0c0d0e", 0.25), "gap": GAP, "x": BLACK}
    return s, looks, (1024, 1024)


def desk_phone(tex):
    s = Shape(409)
    side = [(-9, 0), (10, 0), (10, 1.6), (-6.4, 7.4), (-9, 7.4)]
    s.profile(side, -10.5, 10.5, "shell", "x", 0.35, 2)
    slope = around(("x", -math.degrees(math.atan2(5.8, 16.4)), (0, 10, 1.6)))  # everything on the sloping top is drawn flat at z = 1.6
    s.box((-1.4, -5.6, 1.5), (9.6, -1.0, 1.72), "bezel", 0.1, turn=("x", -19.5, (0, 10, 1.6)))
    s.box((-0.9, -5.2, 1.7), (9.1, -1.4, 1.76), "lcd", 0, skip="-z", fit=(0, -0.9, 9.1, 1, -1.4, -5.2), turn=("x", -19.5, (0, 10, 1.6)))
    for row in range(4):
        for c in range(3):
            s.box((-0.7 + c * 1.9, 0.6 + row * 1.7, 1.55), (0.9 + c * 1.9, 1.9 + row * 1.7, 2.0), "key", 0, taper=(0.86, 0.84), skip="-z", smooth=False, turn=("x", -19.5, (0, 10, 1.6)))
        s.box((6.2, 0.6 + row * 1.7, 1.55), (9.3, 1.7 + row * 1.7, 1.9), "key", 0, taper=(0.9, 0.84), skip="-z", smooth=False, turn=("x", -19.5, (0, 10, 1.6)))
    # the handset on its left side
    arch = [(-6.0, -7.6, 8.6), (-6.0, -5.0, 9.6), (-6.0, -1.0, 9.0), (-6.0, 3.4, 7.2), (-6.0, 6.4, 5.4)]
    s.pipe(arch, [1.5, 1.7, 1.55, 1.7, 1.5], "shell", 10)
    s.box((-8.4, -9.0, 6.4), (-3.6, -4.2, 9.6), "shell", 0.9, 2, turn=("x", -10, (-6, -6.5, 8)))
    s.box((-8.4, 3.2, 3.2), (-3.6, 8.4, 6.6), "shell", 0.9, 2, turn=("x", -22, (-6, 6, 5)))
    cord = []
    for k in range(41):
        u, a = k / 40, k * 1.9
        cord.append((-9.4 - 3.4 * math.sin(u * math.pi) + 0.45 * math.cos(a), 7.6 - 13 * u, 1.0 + 0.45 * math.sin(a) + 2.6 * (1 - u) ** 4))
    s.pipe(cord, 0.17, "shell", 4)
    i, d = drawing(200, 76, "#8f9a8c")
    d.text((20, 40), "21:52", font=font(38, "Medium"), fill="#20261f", anchor="lm")
    d.text((20, 104), "3 missed calls", font=font(34, "Medium"), fill="#20261f", anchor="lm")
    return s, {"shell": SHELL, "bezel": Look("#0d0e10", 0.2), "key": Look("#3a3d40", 0.5, vary=0.04), "lcd": Look("#ffffff", 0.25, picture=art("phone_lcd", done(i)))}, (512, 512)


def desk_lamp(tex):
    s = Shape(410)
    s.lathe((0, -8, 0), [(8.6, 0), (8.6, 1.2), (8.2, 1.6), (1.5, 1.7), (1.1, 2.4), (0, 2.4)], "metal", 32)
    s.rod((0, -8, 1.5), (0, -8, 4.2), 0.9, "metal", 14)
    s.rod((0, -8.0, 3.4), (0, -13.5, 26), 0.62, "metal", 10)
    s.lathe((0, -13.5, 26), [(0, -1.35), (1.15, -1.35), (1.25, -1.2), (1.25, 1.2), (1.15, 1.35), (0, 1.35)], "metal", 16, "x")
    s.rod((0, -13.5, 26), (0, 6.5, 41), 0.55, "metal", 10)
    s.lathe((0, 6.5, 41), [(0, -1.1), (0.95, -1.1), (1.05, -1.0), (1.05, 1.0), (0.95, 1.1), (0, 1.1)], "metal", 14, "x")
    slab(s, (-2.6, 4.5, 2.6, 30), 2.2, 41.4, 40.2, "metal", axis="z", soft=0.12, n=4, back=True, turn=around(("x", 8, (0, 6.5, 41))))
    s.box((-1.9, 9, 40.02), (1.9, 28.6, 40.22), "x", 0, node="Glow", skip="+z", turn=("x", 8, (0, 6.5, 41)))
    s.pipe([(0, -16.4, 0.5), (1, -19, 0.3), (4, -23, 0.25)], 0.25, "metal", 6)
    s.pipe([(0.7, -8.0, 4.0), (1.5, -11, 15), (1.2, -14.4, 25.6), (0.9, -12, 28), (0.8, -4, 34)], 0.18, "metal", 5)
    return s, {"metal": coat("#26282a", 0.42, scratch=0.1), "x": BLACK}, (512, 512)


# ---------------------------------------------------------------- office: furniture

LAMINATE = Look("#d9d7d0", 0.42, grit=0.06, grit_size=0.1, vary=0.02, dirt=0.25, smudge=0.12, scratch=0.12)


def _cloth(tex, tone="#ffffff", **more):
    """Dense wool as on screens and seats."""
    return Look(tone, 0.95, picture=faded(tex["wool"], 0.0, (206, 206, 206), 1.8), picture_cm=32, vary=0.04, grit=0.25, grit_size=0.1, dirt=0.3, smudge=0.0, **more)


def desk_bench(tex):
    """A white bench desk; whoever works at it sits at +y."""
    s = Shape(451)
    s.box((-80, -40, 71.5), (80, 40, 74), "top", 0.18, 2, grain="x")
    s.box((-79.98, 39.9, 71.6), (79.98, 40.05, 73.9), "edge", 0.03, grain="x")
    for k in (-1, 1):
        x0, x1 = sorted((k * 77, k * 71))
        for y in (-35, 31):
            s.box((x0, y, 1.0), (x1, y + 4, 69), "steel", 0.25)
            s.lathe(((x0 + x1) / 2, y + 2, 0), [(1.9, 0), (1.9, 0.5), (0.7, 0.7), (0.7, 1.1)], "black", 12)
        s.box((x0, -38, 68.6), (x1, 38, 71.5), "steel", 0.25)
        s.box((x0 + 0.5, -31, 66), (x1 - 0.5, 31, 68.7), "steel", 0.1)
    for y in (-26, 18):
        s.box((-71, y, 67), (71, y + 4, 70.6), "steel", 0.2, grain="x")
    # the tray for cables, open at its ends, with sockets and what is plugged in
    s.profile([(-31, 66), (-31, 57), (-18, 57), (-18, 61.5), (-18.4, 61.5), (-18.4, 57.4), (-30.6, 57.4), (-30.6, 66)], -58, 58, "steel", "x", 0)
    for x in (-50, 0, 50):
        s.box((x - 1.5, -31.2, 60), (x + 1.5, -30.6, 71.5), "steel", 0.05)
    s.box((-32, -28, 57.6), (8, -22.5, 61.8), "black", 0.4)
    r = random.Random(6)
    for x, y in ((-24, -25), (-12, -25), (2, -25)):
        s.box((x - 2.2, y - 2.0, 61.6), (x + 2.2, y + 2.0, 65.4), "black", 0.5)
    for n in range(4):
        x0, x1 = r.uniform(-28, 0), r.uniform(-60, 60)
        s.pipe([(x0, -25, 65.2), (x0 + 3, -26, 66.6), (x0 * 0.6 + x1 * 0.4, -27 + n, 60 - n * 0.4), (x1, -28 + n * 2, 59.5), (x1 + 2, -31, 66), (x1 + 2, -30, 71)], 0.34, "black", 6)
    s.pipe([(20, -26, 59), (40, -26, 58), (58.6, -27, 57.5), (61, -29, 50), (62, -31, 30), (63, -34, 8), (60, -39, 0.5)], 0.4, "black", 6)
    # the lid over the hole for cables
    s.lathe((52, -30, 74), [(4.2, -0.4), (4.2, 0.1), (3.9, 0.25), (0, 0.25)], "grey", 24)
    s.box((49.6, -33.4, 74.2), (54.4, -31.6, 74.3), "gap", 0)
    return s, {"top": LAMINATE, "edge": Look("#c3a988", 0.5, vary=0.05), "steel": coat("#c9cac7", 0.42, grime=0.2, scratch=0.15), "black": BLACK, "grey": Look("#9b9d9d", 0.5), "gap": GAP}, (1024, 1024)


def desk_divider(tex):
    """Stands on the back edge of a bench desk: z = 0 is the height of the top."""
    s = Shape(452)
    rows = [(k * 80, None) for k in (-1, 1)]
    for hi in (1.5, -1.5):
        slab(s, (-80, 1.0, 80, 41), 1.6, 0, hi, "cloth", soft=0.6, n=4)
    for x in (-52, 52):
        s.box((x - 3, -1.9, -4.5), (x + 3, 1.9, 1.6), "metal", 0.2)
        s.box((x - 3, 1.5, -0.02), (x + 3, 7.0, 0.35), "metal", 0.1)
        s.box((x - 3, 1.5, -5.4), (x + 3, 6.0, -4.9), "metal", 0.1)
        s.rod((x, 4.4, -6.4), (x, 4.4, -3), 0.5, "metal", 8, 0)
    # seams along the edges, a few papers held by magnets
    for side, x, z, w, h, a, n in ((1, -52, 12, 14.8, 21, 2, "p1"), (1, -33, 15, 10, 10, -4, "yellow"), (-1, 30, 11, 21, 14.8, -1.5, "p2")):
        y0, y1 = sorted((side * 1.5, side * 1.58))
        s.box((x, y0, z), (x + w, y1, z + h), n, 0, skip="-y" if side > 0 else "+y", fit=(0, x if side > 0 else x + w, x + w if side > 0 else x, 2, z, z + h), turn=("y", a, (x, 0, z)))
        s.lathe((x + w / 2, side * 1.55, z + h - 1.4), [(0.9, 0), (0.85, side * 0.5), (0, side * 0.55)], "metal", 10, "y")
    return s, {"cloth": _cloth(tex, "#c9cdd0"), "metal": ALU, "p1": Look("#ffffff", 0.7, picture=art("page1", page(1))), "p2": Look("#ffffff", 0.7, picture=art("page2", page(2, 594, 420))), "yellow": Look("#cdb95c", 0.8)}, (1024, 512)


def desk_executive(tex):
    s = Shape(453)
    s.box((-100, -47, 72), (100, 47, 76), "wood", 0.35, 2, grain="x")
    s.box((-97, -44, 70.6), (97, 44, 72.1), "dark", 0.1)
    s.box((-96, -38, 0), (-90, 40, 70.8), "wood", 0.25, 2)
    s.box((-90, -36, 14), (48, -33.4, 70.8), "wood", 0.2, grain="x")
    s.box((48, -38, 3), (96, 40, 70.8), "wood", 0.25, 2)
    s.box((49.5, -36, 0), (94.5, 38, 3.2), "dark", 0.1)
    z = 4.6
    for high in (29.4, 17.4, 17.0):
        s.box((49, 39.8, z), (95, 41.8, z + high), "wood", 0.22, 2, grain="x")
        s.box((49, 39.7, z + high), (95, 40.4, z + high + 0.5), "dark", 0)
        s.box((60, 41.7, z + high - 2.6), (84, 43.0, z + high - 1.7), "metal", 0.15)
        z += high + 0.6
    s.lathe((90, 41.8, 67), [(0.9, 0), (0.9, 0.3), (0, 0.32)], "metal", 14, "y")
    slab(s, (-34, 6, 34, 45.5), 1.0, 75.9, 76.35, "leather", axis="z", soft=0.15, n=3)
    s.lathe((-84, -36, 76), [(3.6, -0.2), (3.6, 0.12), (3.3, 0.2), (0, 0.2)], "metal", 20)
    return s, {"wood": wood(tex, "walnut", tone="#c2b1a6", rough=0.36, wear=0.08, wear_colour="#7c6350", dirt=0.25, scratch=0.15, vary=0.05), "dark": Look("#141416", 0.5), "metal": ALU, "leather": Look("#1c1b1b", 0.5, grit=0.5, grit_size=0.25, vary=0.06, smudge=0.15)}, (1024, 1024)


def table_meeting(tex):
    s = Shape(454)

    def boat(grow, n=10):
        """The outline of a top whose long sides swell a little."""
        out = []
        for sx, sy in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
            side = [(140 * k / n, 60 - 9 * (k / n) ** 2) for k in range(n + 1)]
            side = [(x * sx, y * sy) for x, y in side]
            out += side[::-1] if sx * sy > 0 else side
        clean = []
        for p in out:
            if not clean or math.hypot(p[0] - clean[-1][0], p[1] - clean[-1][1]) > 0.1:
                clean.append(p)
        if math.hypot(clean[0][0] - clean[-1][0], clean[0][1] - clean[-1][1]) < 0.1:
            clean.pop()
        return [(x * (1 + grow / 140), y * (1 + grow / 60)) for x, y in clean]

    loft(s, [(71, boat(-3.2)), (72.4, boat(0)), (73.8, boat(0)), (74, boat(-0.25))], "wood", "z", (True, True), grain="x")
    for x in (-78, 78):
        s.box((x - 14, -9, 1.4), (x + 14, 9, 70), "metal", 0.4, 2)
        slab(s, (x - 24, -34, x + 24, 34), 2.0, 0, 1.5, "metal", axis="z", soft=0.3, n=3)
        s.box((x - 22, -36, 69.4), (x + 22, 36, 71.2), "metal", 0.2)
    s.box((-64, -3, 63), (64, 3, 69.5), "metal", 0.2, grain="x")
    # the flap over the sockets in its middle, with two cables left out
    s.box((-16, -6.5, 73.9), (16, 6.5, 74.25), "alu", 0.1)
    s.box((-15.3, -5.9, 74.2), (15.3, 5.0, 74.4), "alu", 0.08)
    s.box((-15.3, 5.2, 74.2), (15.3, 5.9, 74.34), "gap", 0)
    s.pipe([(-6, 5.6, 74.3), (-7, 9, 74.9), (-10, 14, 74.4), (-17, 19, 74.4), (-22, 17, 74.4), (-24, 22, 74.4)], 0.3, "black", 6)
    s.box((-26, 22, 74.05), (-23, 26.4, 75.2), "black", 0.2, turn=("z", 14, (-24, 22, 74)))
    return s, {"wood": wood({"oak": faded(tex["oak"], 0.6, (198, 176, 146), 1.15)}, "oak", rough=0.42, wear=0.08, wear_colour="#c4ae90", dirt=0.2, scratch=0.15, vary=0.05), "metal": coat("#2a2c2e", 0.42, grime=0.25, scratch=0.2), "alu": ALU, "black": BLACK, "gap": GAP}, (1024, 1024)


def pedestal(tex):
    """The box of drawers that rolls under a desk."""
    s = Shape(455)
    s.box((-21, -29, 5), (21, 27, 56), "paint", 0.35, 2)
    s.box((-20.4, 26.9, 5.6), (20.4, 27.3, 55), "gap", 0)
    z = 5.4
    for high in (25.6, 12.2, 12.2):
        s.box((-20.8, 27.2, z), (20.8, 29, z + high - 0.4), "paint", 0.25, 2)
        s.box((-6.5, 28.9, z + high - 3.3), (6.5, 29.06, z + high - 1.7), "gap", 0, skip="-y")
        s.box((-6.9, 28.9, z + high - 1.8), (6.9, 29.7, z + high - 1.35), "paint", 0.1)
        z += high
    s.lathe((16.5, 29, 51.6), [(0.95, 0), (0.95, 0.35), (0, 0.36)], "steel", 14, "y")
    s.box((16.42, 29.3, 51), (16.58, 29.4, 52.2), "gap", 0)
    for x in (-16, 16):
        for y in (-23, 21):
            s.lathe((x, y + 1.2, 2.4), [(0, -1), (2.0, -1), (2.4, -0.7), (2.4, 0.7), (2.0, 1), (0, 1)], "gap", 14, "x")
            s.box((x - 1.4, y - 0.6, 2.8), (x + 1.4, y + 2.4, 5.1), "steel", 0.2)
    return s, {"paint": coat("#c9cac6", 0.42, grime=0.2, scratch=0.2, wear=0.18), "gap": GAP, "steel": STEEL}, (1024, 1024)


def _cabinet(s, open_drawer=None):
    """Four drawers for hanging files, 47 x 62 x 132, back at y = 0. The open one comes out by 42."""
    s.box((-23.5, 0, 0), (23.5, 59.4, 132), "paint", 0.35, 2, skip="-z")
    s.box((-22.6, 59.3, 3.4), (22.6, 59.6, 131), "gap", 0)
    for i in range(4):
        z0, z1 = 3.8 + i * 31.9, 3.8 + i * 31.9 + 31.3
        out = 42 if i == open_drawer else 0
        s.box((-22.9, 59.5 + out, z0), (22.9, 61.4 + out, z1), "paint", 0.3, 2)
        s.box((-9, 61.35 + out, z1 - 11), (9, 61.5 + out, z1 - 7.6), "gap", 0, skip="-y")
        s.profile([(61.3 + out, z1 - 7.8), (63.4 + out, z1 - 8.3), (63.4 + out, z1 - 9.3), (62.9 + out, z1 - 9.3), (62.9 + out, z1 - 8.7), (61.3 + out, z1 - 8.3)], -9.4, 9.4, "steel", "x", 0)
        s.box((-4.6, 61.35 + out, z1 - 6.0), (4.6, 61.75 + out, z1 - 2.6), "steel", 0.08)
        s.box((-4.0, 61.7 + out, z1 - 5.6), (4.0, 61.82 + out, z1 - 3.0), "card", 0, skip="-y", fit=(0, -4, 4, 2, z1 - 5.6, z1 - 3.0))
        if out:
            for x in (-21.6, 21.2):
                s.box((x, 58, z0 + 1), (x + 0.4, 60 + out, z0 + 18), "paint", 0.05)
                s.box((x - 0.5, 50, z0 + 8), (x + 0.9, 60 + out, z0 + 10.4), "steel", 0.05)
            s.box((-21.4, 58, z0 + 1), (21.4, 60 + out, z0 + 1.5), "paint", 0)
            r, y = random.Random(12), 58.4 + out
            while y > 55:  # hanging folders with their tabs
                lean, up = r.uniform(-5, 3), r.uniform(0, 1.4)
                s.box((-20.6, y - 0.35, z0 + 1.8), (20.6, y, z0 + 23.4 + up), "folder", 0, tint=r.choice(((0.42, 0.36, 0.2), (0.36, 0.31, 0.17), (0.2, 0.3, 0.22), (0.4, 0.34, 0.2))), turn=("x", lean, (0, y, z0 + 2)))
                if r.random() < 0.8:
                    x = -19 + r.randint(0, 4) * 7.4
                    s.box((x, y - 0.2, z0 + 23 + up), (x + 5.6, y + 0.02, z0 + 25.2 + up), "card", 0, turn=("x", lean, (0, y, z0 + 2)), fit=(0, x, x + 5.6, 2, z0 + 23 + up, z0 + 25.2 + up))
                if r.random() < 0.6:
                    s.box((-19.5, y - 0.9, z0 + 2), (19.0, y - 0.4, z0 + 22.4 + r.uniform(0, 1.6)), "paper", 0, turn=("x", lean, (0, y, z0 + 2)))
                y -= r.uniform(2.1, 4.4)
    s.lathe((18.5, 59.6, 129.4), [(0.95, 0), (0.95, 2.1), (0, 2.12)], "steel", 14, "y")


def _cabinet_looks():
    i, d = drawing(160, 52, "#dcdad0")
    d.text((160, 52), "K – M", font=font(58, "Medium"), fill="#2c2e31", anchor="mm")
    return {"paint": coat("#a9aeac", 0.42, wear=0.22, scratch=0.3, grime=0.25, dirt=0.35), "gap": GAP, "steel": STEEL_X, "card": Look("#ffffff", 0.7, picture=art("card", done(i))), "folder": Look("#ffffff", 0.8, vary=0.08), "paper": Look("#d6d4cc", 0.85, vary=0.05)}


def cabinet_files(tex):
    s = Shape(456)
    _cabinet(s)
    return s, _cabinet_looks(), (1024, 1024)


def cabinet_files_open(tex):
    s = Shape(457)
    _cabinet(s, 2)
    return s, _cabinet_looks(), (1024, 1024)


BINDERS = (("black", "#1d1e20"), ("grey", "#8b8e8f"), ("blue", "#22426b"), ("red", "#8c2219"), ("green", "#2d5a40"))


def _binder_looks():
    looks = {}
    for n, (name, colour) in enumerate(BINDERS):
        r = random.Random(40 + n)
        i, d = drawing(96, 384, colour)
        d.rectangle((26, 90, 166, 420), fill="#d9d7ce")
        d.text((96, 120), str(r.randint(2016, 2024)), font=font(44, "Bold"), fill="#2a2c2f", anchor="mm")
        t = Image.new("L", (230, 64), 0)
        ImageDraw.Draw(t).text((115, 32), f"{word(r, True)} {chr(65 + r.randint(0, 12))}", font=font(46, "Medium"), fill=255, anchor="mm")
        i.paste("#3b3e42", (64, 168), t.rotate(90, expand=True))
        d.ellipse((58, 560, 134, 636), fill="#a7aaac")
        d.ellipse((68, 570, 124, 626), fill="#08080a")
        looks["binder_" + name] = Look("#ffffff", 0.5, picture=art("binder_" + name, done(i)), vary=0.05, dirt=0.2, smudge=0.1)
    return looks


def _binders(s, r, x, stop, y, z, high=31.8, deep=28.5, tilt=True, gaps=0.12):
    """A row of lever arch files from x to stop, their backs at y. Returns where it ends."""
    streak, colour = 0, None
    while True:
        wide = r.choice((8.0, 8.0, 8.0, 5.2))
        if x + wide > stop:
            return x
        if r.random() < gaps:
            x += r.choice((8.0, 5.2, 13))
            continue
        if not streak:
            streak, colour = r.randint(2, 5), r.choice(BINDERS)[0]
        streak -= 1
        lean = 0
        if tilt and r.random() < 0.08 and x + wide + 6 < stop:
            lean = r.uniform(5, 9)
        front = y - r.uniform(0, 1.2)
        s.box((x + 0.1, front - deep, z), (x + wide - 0.1, front, z + high), "binder_" + colour, 0.12, skip="-z-y", fit=(0, x + 0.1, x + wide - 0.1, 2, z, z + high), turn=("y", lean, (x + wide, front, z)) if lean else None)
        x += wide + (high * math.sin(math.radians(lean)) if lean else 0)


def cabinet_office(tex):
    """Open above, two sliding fronts below; the files stand 1 cm behind the front."""
    s = Shape(458)
    for x in (-60, 58):
        s.box((x, 0, 0), (x + 2, 45, 200), "white", 0.12)
    s.box((-58, 0, 198), (58, 45, 200), "white", 0.12, grain="x")
    s.box((-58, 0.4, 6), (58, 1.2, 198), "white", 0, skip="-y")
    s.box((-58, 1, 0), (58, 42, 6), "white", 0.1, grain="x")
    s.box((-1, 1, 78), (1, 43, 198), "white", 0.08)
    for z in (76, 116, 156):
        s.box((-58, 1, z), (58, 44, z + 2.2), "white", 0.1, grain="x")
    s.box((-58, 40, 6), (58, 40.6, 76), "gap", 0)
    for x0, x1, y in ((-58, 1.5, 43), (-1.5, 58, 40.8)):
        s.box((x0, y, 6.6), (x1, y + 1.9, 75.8), "front", 0.15, grain="z")
        hx = x0 + 3.6 if x0 < -30 else x1 - 3.6
        s.lathe((hx, y + 1.9, 42), [(2.0, 0), (2.0, 0.12), (1.75, 0.14), (1.6, 0.03), (0, 0.02)], "steel", 18, "y")
    r = random.Random(23)
    for z in (78.2, 118.2, 158.2):
        for x0, x1 in ((-57.6, -1.4), (1.4, 57.6)):
            end = _binders(s, r, x0 + r.uniform(0, 1), x1 - r.choice((0, 0, 10, 18)), 43, z)
            if x1 - end > 12:
                for k in range(r.randint(2, 5)):  # what does not stand lies
                    s.box((end + 1.5, 14, z + k * 2.6), (min(x1 - 0.5, end + 1.5 + 21), 42 - r.uniform(0, 3), z + k * 2.6 + 2.5), "paper" if k % 2 else "folder", 0.05, tint=(1, 1, 1) if k % 2 else (0.36, 0.3, 0.18), skip="-z")
    return s, {**_binder_looks(), "white": LAMINATE, "front": Look("#8f9594", 0.45, vary=0.03, dirt=0.3, smudge=0.12, grit=0.06), "gap": GAP, "steel": STEEL, "paper": Look("#d6d4cc", 0.85, vary=0.05), "folder": Look("#ffffff", 0.8, vary=0.08)}, (1024, 1024)


def binder_row(tex):
    s = Shape(459)
    r = random.Random(31)
    end = _binders(s, r, -36, 26, 14, 0, tilt=False, gaps=0)
    s.box((end + 0.4, -14.5, 0), (end + 8.2, 14, 31.8), "binder_grey", 0.12, fit=(0, end + 0.4, end + 8.2, 2, 0, 31.8), turn=("y", 13, (end + 8.2, 0, 0)))
    return s, _binder_looks(), (512, 512)


def paper_stack(tex):
    s = Shape(460)
    r = random.Random(2)
    z = 0
    for k in range(9):
        t = r.uniform(0.25, 0.9)
        dx, dy = r.uniform(-0.7, 0.7), r.uniform(-0.7, 0.7)
        s.box((-10.5 + dx, -14.8 + dy, z), (10.5 + dx, 14.8 + dy, z + t), "paper", 0, tint=(r.uniform(0.86, 1),) * 3, turn=("z", r.uniform(-4, 4), (0, 0, 0)))
        z += t
    s.box((-10.5, -14.8, z), (10.5, 14.8, z + 0.12), "top", 0, fit=(0, -10.5, 10.5, 1, 14.8, -14.8), turn=("z", -7, (0, 0, 0)))
    return s, {"paper": Look("#d9d7cf", 0.88, vary=0.05, brushed=None), "top": Look("#ffffff", 0.85, picture=art("page3", page(3)))}, (512, 512)


def paper_tray(tex):
    """Three trays for letters, one above the other."""
    s = Shape(461)
    r = random.Random(9)
    for k in range(3):
        z = k * 7.6
        s.box((-13, -17, z), (13, 17, z + 0.35), "black", 0.05)
        for x in (-13, 12.6):
            s.box((x, -17, z), (x + 0.4, 17, z + 4.6), "black", 0.05)
            for y in (-15.6, 13.6):
                s.box((x - 0.1, y, z + 4.4), (x + 0.5, y + 2, z + 7.9), "black", 0.05) if k < 2 else None
        s.box((-13, -17, z), (13, -16.6, z + 5), "black", 0.05)
        zz = z + 0.35
        for n in range(r.randint(2, 5)):
            t = r.uniform(0.15, 0.7)
            s.box((-10.6 + r.uniform(-1, 1), -14 + r.uniform(-1, 2), zz), (10.4 + r.uniform(-1, 1), 15.6 + r.uniform(-1, 1.6), zz + t), "paper", 0, turn=("z", r.uniform(-3, 3), (0, 0, 0)))
            zz += t
        s.box((-10.4, -14, zz), (10.4, 15.6, zz + 0.1), "top", 0, fit=(0, -10.4, 10.4, 1, 15.6, -14), turn=("z", r.uniform(-4, 4), (0, 0, 0)))
    return s, {"black": Look("#1d1e20", 0.45, vary=0.05, dirt=0.3), "paper": Look("#d9d7cf", 0.88, vary=0.05), "top": Look("#ffffff", 0.85, picture=art("page4", page(4)))}, (512, 512)


def whiteboard(tex):
    s = Shape(462)
    s.box((-89, 0, -59), (89, 1.3, 59), "board", 0, skip="-y", fit=(0, -89, 89, 2, -59, 59))
    for lo, hi in (((-90, 0, -60), (90, 1.9, -58.2)), ((-90, 0, 58.2), (90, 1.9, 60)), ((-90, 0, -60), (-88.2, 1.9, 60)), ((88.2, 0, -60), (90, 1.9, 60))):
        s.box(lo, hi, "alu", 0.2)
    for x in (-90, 88):
        for z in (-60, 58):
            s.box((x - 0.15, -0.05, z - 0.15), (x + 2.15, 2.1, z + 2.15), "grey", 0.5, 2)
    s.box((-32, 1.5, -61.4), (32, 8.0, -60.7), "alu", 0.1)
    s.box((-32, 7.6, -61.4), (32, 8.0, -59.8), "alu", 0.1)
    for x, a, c in ((-20, 3, (0.03, 0.03, 0.035)), (-3, -5, (0.45, 0.05, 0.03)), (12, 2, (0.03, 0.1, 0.35))):
        s.rod((x - 6, 4.4, -59.9), (x + 5, 4.4 + a * 0.2, -59.9), 0.8, "pen", 10, 0.1, tint=(0.7, 0.7, 0.68))
        s.rod((x + 5, 4.4 + a * 0.2, -59.9), (x + 8, 4.4 + a * 0.26, -59.9), 0.85, "pen", 10, 0.1, tint=c)
    s.box((20, 2.2, -60.7), (31, 7, -57.6), "grey", 0.4)
    for x, z, c in ((60, 40, (0.4, 0.05, 0.03)), (70, 38, (0.03, 0.1, 0.35)), (-80, 48, (0.03, 0.03, 0.03))):
        s.lathe((x, 1.3, z), [(1.5, 0), (1.45, 0.7), (1.2, 0.9), (0, 0.9)], "pen", 16, "y", tint=c)
    s.box((55, 1.3, 19), (69.8, 1.36, 40), "sheet", 0, skip="-y", fit=(0, 55, 69.8, 2, 19, 40), turn=("y", 2, (62, 0, 40)))
    return s, {"board": Look("#ffffff", 0.22, picture=art("whiteboard", _scribbles()), vary=0.01, dirt=0.1, smudge=0.15), "alu": ALU, "grey": Look("#54585a", 0.55), "pen": Look("#ffffff", 0.4), "sheet": Look("#ffffff", 0.8, picture=art("page5", page(5)))}, (1024, 1024)


def _scribbles(w=1536, h=1020):
    """Boxes and arrows, half of them wiped away."""
    r = random.Random(77)
    base = Image.new("RGB", (w, h), "#dadbd8")
    i = base.copy()
    d = ImageDraw.Draw(i)
    hand = font(38, "Regular")

    def shaky(points, colour, wide=5):
        out = []
        for (x0, y0), (x1, y1) in zip(points, points[1:]):
            n = max(2, int(math.hypot(x1 - x0, y1 - y0) / 26))
            out += [(x0 + (x1 - x0) * k / n + r.uniform(-1.6, 1.6), y0 + (y1 - y0) * k / n + r.uniform(-1.6, 1.6)) for k in range(n + 1)]
        d.line(out, fill=colour, width=wide, joint="curve")

    def note(x, y, text, colour, size=38, turn=0):
        t = Image.new("L", (900, 90), 0)
        ImageDraw.Draw(t).text((4, 8), text, font=font(size, "Regular"), fill=255)
        t = t.transform(t.size, Image.AFFINE, (1, 0.22, -10, 0, 1, 0), Image.BICUBIC).rotate(turn, expand=True, resample=Image.BICUBIC)
        i.paste(colour, (round(x), round(y)), t)

    black, blue, red, green = "#26282c", "#23458c", "#a52a1c", "#2b6a43"
    boxes = [(120, 170, 330, 110), (560, 130, 300, 110), (560, 330, 300, 110), (980, 230, 320, 120), (150, 430, 280, 110)]
    for k, (x, y, a, b) in enumerate(boxes):
        c = (black, blue, blue, red, black)[k]
        shaky([(x, y), (x + a, y + 4), (x + a - 4, y + b), (x + 3, y + b - 3), (x - 2, y - 6)], c)
        note(x + 24, y + 26, ("Ceiling, west", "Kitchen", "Permit ?", "Move in, 3 May", "Lifts (again)")[k], c)
    for a, b in (((452, 222), (556, 186)), ((452, 240), (556, 380)), ((866, 190), (974, 268)), ((866, 382), (974, 308)), ((280, 290), (284, 424))):
        shaky([a, b], black, 4)
        q = math.atan2(b[1] - a[1], b[0] - a[0])
        for t in (2.6, -2.6):
            shaky([b, (b[0] + 24 * math.cos(q + t), b[1] + 24 * math.sin(q + t))], black, 4)
    note(110, 60, "Tuesday  -  who does what?", black, 54)
    shaky([(108, 132), (760, 126)], red, 5)
    for k, text in enumerate(("1  call the builders", "2  new dates !!", "3  ask Merel + Jonas", "4  budget  ->  9th floor")):
        note(120, 610 + k * 70, text, green if k != 1 else red, 44)
    shaky([(700, 960), (700, 560)], blue, 5)
    shaky([(700, 960), (1330, 956)], blue, 5)
    shaky([(712, 930), (800, 880), (900, 890), (1000, 780), (1110, 740), (1210, 610), (1290, 600)], red, 7)
    shaky([(712, 940), (850, 900), (1010, 850), (1160, 820), (1290, 790)], black, 5)
    note(1220, 540, "+ 14 %", red, 44)
    # the sponge went over the middle and the lower left
    mask = Image.new("L", (w, h), 0)
    q = ImageDraw.Draw(mask)
    for k in range(11):
        x, y = 380 + k * 74, 420 + 60 * math.sin(k)
        q.line((x, y - 180, x + 60, y + 190), fill=r.randint(150, 235), width=86)
    for k in range(5):
        q.line((90, 660 + k * 74, 560 - 40 * k, 640 + k * 74), fill=r.randint(60, 190), width=60)
    mask = mask.filter(ImageFilter.GaussianBlur(9))
    faint = Image.blend(base, i.filter(ImageFilter.GaussianBlur(7)), 0.45)
    i.paste(faint, (0, 0), mask)
    return i


def pinboard(tex):
    s = Shape(463)
    s.box((-59, 0, -44), (59, 1.2, 44), "felt", 0, skip="-y")
    for lo, hi in (((-60, 0, -45), (60, 1.8, -43.4)), ((-60, 0, 43.4), (60, 1.8, 45)), ((-60, 0, -45), (-58.4, 1.8, 45)), ((58.4, 0, -45), (60, 1.8, 45))):
        s.box(lo, hi, "alu", 0.2)
    r = random.Random(15)
    items = [("calendar", -54, 2, 34, 38, 0), ("p1", -15, 14, 21, 29.7, 2), ("p2", 8.5, 17, 21, 29.7 * 0.8, -2), ("p3", 34, 8, 21, 29.7, 1.5), ("p4", -54, -39, 21, 29.7, -1), ("photo", -28, -33, 18, 13, 4), ("photo2", -26, -17, 13, 18, -3), ("yellow", -5, -4, 7.6, 7.6, 5),
             ("yellow", 4.5, -6, 7.6, 7.6, -6), ("pink", 13.5, -4, 7.6, 7.6, 3), ("p5", -4, -40, 21, 29.7, 0.5), ("flyer", 22, -38, 14.8, 21, -4), ("p6", 40, -36, 14.8, 21, 3), ("blue", 24, -11, 7.6, 7.6, -3)]
    for n, (name, x, z, w, h, a) in enumerate(items):
        y = 1.2 + 0.12 * (n % 3)
        s.box((x, y, z), (x + w, y + 0.1, z + h), name, 0, skip="-y", fit=(0, x, x + w, 2, z, z + h), turn=("y", a, (x + w / 2, 0, z + h)))
        for px in ((x + w / 2,) if w < 20 else (x + 1.6, x + w - 1.6)):
            s.lathe((px, y, z + h - 1.4), [(0.5, 0), (0.32, 0.5), (0.3, 0.8), (0.5, 1.1), (0, 1.15)], "pin", 8, "y", tint=r.choice(((0.6, 0.05, 0.04), (0.04, 0.15, 0.45), (0.6, 0.45, 0.05), (0.75, 0.75, 0.72))))
    i, d = drawing(340, 380, "#dfddd6")
    d.rectangle((0, 0, 680, 150), fill="#3d6076")
    d.text((340, 78), "NOVEMBER", font=font(80, "Bold"), fill="#e9ebea", anchor="mm")
    for k in range(7):
        d.text((62 + k * 93, 190), "MTWTFSS"[k], font=font(38, "SemiBold"), fill="#a03a28" if k > 4 else "#3b3e42", anchor="mm")
    for day in range(1, 31):
        c, row = (day + 2) % 7, (day + 2) // 7
        x, y = 62 + c * 93, 258 + row * 96
        d.text((x, y), str(day), font=font(44, "Regular"), fill="#a03a28" if c > 4 else "#2c2f33", anchor="mm")
        if day in (4, 11, 19):
            d.ellipse((x - 42, y - 38, x + 42, y + 38), outline="#b0301e", width=5)
        elif day < 13:
            d.line((x - 34, y + 26, x + 34, y - 26), fill="#3c4d86", width=4)
    looks = {"felt": Look("#5f6a6e", 0.95, weave=0.12, vary=0.05, grit=0.3), "alu": ALU, "pin": Look("#ffffff", 0.3), "calendar": Look("#ffffff", 0.7, picture=art("calendar", done(i)))}
    for n in range(1, 7):
        looks[f"p{n}"] = Look("#ffffff", 0.82, picture=art(f"pin_page{n}", page(20 + n, tone=("#deddd7", "#dcd9cc", "#dfe0de")[n % 3])), vary=0.03)
    for name, tone in (("yellow", "#cdb644"), ("pink", "#c98391"), ("blue", "#7fa6bd")):
        q, d = drawing(96, 96, tone)
        for k in range(r.randint(2, 4)):
            sentence(d, r, 18, 26 + k * 36, 176, font(26, "Regular"), "#2d3035")
        looks[name] = Look("#ffffff", 0.85, picture=art("note_" + name, done(q)))
    for name, a, b, c in (("photo", "#8fa9bd", "#5c6d50", "#c9a27c"), ("photo2", "#c79a72", "#6a4a3c", "#3f5563")):
        q, d = drawing(160, 160, "#d9d8d2")
        d.rectangle((14, 14, 306, 306), fill=a)
        d.polygon([(14, 230), (110, 150), (190, 210), (306, 130), (306, 306), (14, 306)], fill=b)
        for k in range(4):
            x = 70 + k * 56
            d.ellipse((x - 17, 168, x + 17, 202), fill=c)
            d.rounded_rectangle((x - 25, 200, x + 25, 300), 16, fill=("#3a4a5c", "#7c3a33", "#56614a", "#8c7a4a")[k])
        looks[name] = Look("#ffffff", 0.3, picture=art(name, done(q).filter(ImageFilter.GaussianBlur(1.2))))
    q, d = drawing(210, 296, "#b8452e")
    d.text((210, 130), "SUMMER", font=font(84, "Bold"), fill="#efe6cf", anchor="mm")
    d.text((210, 220), "PARTY", font=font(104, "Bold"), fill="#efe6cf", anchor="mm")
    d.ellipse((120, 290, 300, 470), fill="#e2b23c")
    d.text((210, 530), "roof, from 6", font=font(44, "Medium"), fill="#efe6cf", anchor="mm")
    looks["flyer"] = Look("#ffffff", 0.5, picture=art("flyer", done(q)))
    return s, looks, (1024, 1024)


def flipchart(tex):
    s = Shape(464)
    lean = ("x", 9, (0, 0, 60))
    s.box((-34, -1.2, 78), (34, 0.6, 178), "board", 0.3, turn=lean)
    s.box((-33.5, 0.5, 80), (33.5, 1.9, 174), "pad", 0.05, turn=lean, tint=(0.95, 0.95, 0.95))
    s.box((-33.4, 1.85, 80.3), (33.4, 2.0, 173.9), "sheet", 0, skip="-y", fit=(0, -33.4, 33.4, 2, 80.3, 173.9), turn=lean)
    s.box((-34, 0.4, 173.6), (34, 3.0, 177.4), "metal", 0.3, turn=lean)
    s.box((-34, 0.4, 76.6), (34, 7.4, 77.4), "metal", 0.15, turn=lean)
    for x, c in ((-20, (0.03, 0.03, 0.035)), (-4, (0.4, 0.04, 0.03))):
        s.rod((x - 6, 4.2, 78.4), (x + 7, 4.4, 78.4), 0.85, "pen", 10, 0.1, tint=c, turn=around(lean))
    m = around(lean)
    for top, foot in ((m @ V((-26, -2.5, 172)), m @ V((-35, -2.5, 0.9))), (m @ V((26, -2.5, 172)), m @ V((35, -2.5, 0.9))), (m @ V((0, -3, 172)), (0, -62, 1.2))):
        s.rod(tuple(top), foot, 1.25, "metal", 12, 0)
        s.lathe((foot[0], foot[1], 0), [(1.7, 0), (1.7, 2.2), (1.3, 3.4)], "black", 12)
    r = random.Random(8)
    i, d = drawing(520, 730, "#dfded8")
    d.text((90, 90), "Ideas", font=font(120, "Medium"), fill="#23458c")
    d.line((84, 236, 470, 226), fill="#23458c", width=9)
    for k, t in enumerate(("less paper", "coffee on 12", "quiet room", "bikes ?", "Friday = short")):
        d.ellipse((96, 338 + k * 150, 122, 364 + k * 150), fill="#26282c")
        d.text((160, 300 + k * 150), t, font=font(82, "Regular"), fill="#26282c")
    d.line([(150, 1120), (760, 1100)], fill="#a52a1c", width=8)
    d.ellipse((560, 420, 960, 600), outline="#a52a1c", width=8)
    return s, {"board": coat("#d2d3cf", 0.4), "pad": Look("#dcdad3", 0.85), "sheet": Look("#ffffff", 0.85, picture=art("flipchart", done(i))), "metal": ALU, "pen": Look("#ffffff", 0.4), "black": RUBBER}, (1024, 1024)


def projector(tex):
    """On a pole of 40 cm; it looks towards +y."""
    s = Shape(465)
    s.lathe((0, 0, 0), [(6, 0), (6, -0.8), (5.6, -1.2), (2.2, -1.3)], "white", 24)
    s.rod((0, 0, -1), (0, 0, -40), 1.6, "white", 14, 0)
    for k in range(4):
        a = math.radians(45 + 90 * k)
        s.pipe([(0, 0, -39), (6 * math.cos(a), 5 * math.sin(a), -40), (13 * math.cos(a), 10 * math.sin(a), -41.6), (14 * math.cos(a), 11 * math.sin(a), -43.4)], 0.6, "metal", 6)
    slab(s, (-18, -13.5, 18, 13.5), 2.4, -54, -43, "white", axis="z", soft=0.9, n=4, back=True)
    s.lathe((9.5, 13.2, -48.6), [(4.2, 0), (4.2, 0.7), (3.6, 1.0), (3.5, -0.4)], "black", 26, "y")
    s.lathe((9.5, 13.0, -48.6), [(3.4, 0.2), (2, 0.7), (0, 0.9)], "lens", 22, "y")
    for x in (-13.6, -1.5):
        for k in range(6):
            s.box((x, 13.44, -52.2 + k * 1.3), (x + 9.6, 13.56, -51.5 + k * 1.3), "black", 0, skip="-y")
    for k in range(7):
        s.box((17.95, -9 + k * 2.4, -51.5), (18.06, -7.8 + k * 2.4, -45.5), "black", 0, skip="-x")
    s.pipe([(-4, -13.4, -50), (-4.4, -17, -49), (-3.6, -15, -30), (-2.4, -5, -10), (-1.9, -2, 0)], 0.35, "black", 6)
    s.pipe([(2, -13.4, -50), (2.4, -18, -48), (2.6, -13, -28), (1.8, -4, -8), (1.5, -1.6, 0)], 0.3, "white", 6)
    return s, {"white": PLASTIC, "metal": ALU, "black": BLACK, "lens": Look("#0a0d14", 0.04)}, (512, 512)


def water_cooler(tex):
    s = Shape(466)
    s.box((-15.5, -16, 1.2), (15.5, 15, 96), "white", 1.6, 3)
    s.box((-14, -14.5, 0), (14, 13.5, 1.4), "black", 0.1)
    s.box((-12.6, 14.6, 62), (12.6, 15.3, 88), "black", 0.5, 2)
    s.box((-11.4, 14.9, 63), (11.4, 15.5, 65.4), "grey", 0.2)
    s.box((-11.6, 15.0, 62.6), (11.6, 24.4, 64.4), "grey", 0.5, 2)
    s.box((-10.4, 16.4, 64.35), (10.4, 23.4, 64.6), "grill", 0, skip="-z")
    for x, c in ((-5.4, "blue"), (5.4, "red")):
        s.box((x - 1.6, 15.2, 79.4), (x + 1.6, 19.8, 83.6), "white", 0.5, 2)
        s.lathe((x, 18.6, 79.6), [(0.8, 0), (0.8, -1.8), (0.5, -1.8)], "white", 10)
        s.box((x - 1.4, 18.6, 82.6), (x + 1.4, 22.0, 83.8), c, 0.3)
    s.box((-10, 15, 10), (10, 15.35, 56), "white", 0.6, 2)
    for k in range(3):
        s.lathe((-3 + k * 3, 15.25, 86), [(0.35, 0), (0.3, 0.1), (0, 0.1)], "red" if k == 0 else "blue" if k == 1 else "grey", 8, "y")
    s.lathe((0, -0.5, 95.8), [(13.4, 0), (13.4, 1.4), (12.6, 2.0), (6.5, 1.2)], "white", 30)
    s.lathe((0, -0.5, 97), [(2.6, 0), (2.8, 2.4), (9, 4.4), (12.6, 7.4), (13.4, 10), (13.4, 15.4), (12.8, 16.6), (13.4, 17.8), (13.4, 24.4), (12.8, 25.6), (13.4, 26.8), (13.4, 33.6), (12.4, 36.4), (10, 37.6), (0, 37.0)], "x", 26, node="Glass")
    # paper cups on its side
    s.lathe((-18.6, 2, 62), [(3.6, 0), (3.6, 26), (3.3, 26.2), (3.3, 0.4)], "grey", 16)
    s.box((-16.4, -1, 66), (-15.3, 5, 84), "grey", 0.2)
    s.lathe((-18.6, 2, 55.6), [(2.3, 0), (3.3, 8), (3.45, 8.1), (3.1, 0.4), (0, 0.5)][:3], "cup", 16)
    i, d = drawing(64, 64, "#55595c")
    for k in range(8):
        d.rectangle((k * 16 + 3, 0, k * 16 + 11, 128), fill="#0c0d0e")
    return s, {"white": PLASTIC, "black": BLACK, "grey": Look("#8f9394", 0.45), "blue": Look("#1f4f9c", 0.4), "red": Look("#a3231a", 0.4), "grill": Look("#ffffff", 0.45, picture=art("grill", done(i)), picture_cm=6), "cup": Look("#dcdad2", 0.8), "x": BLACK}, (1024, 1024)


def waste_bin(tex):
    s = Shape(467)
    n = 28
    s.lathe((0, 0, 0), [(0, 0.8), (10.6, 0.8), (10.9, 0), (11.2, 0.4), (14.0, 32.6), (14.6, 33), (14.6, 33.8), (13.6, 33.6), (10.6, 1.8), (0, 1.6)], "black", n)
    r = random.Random(4)

    def ball(x, y, z, size, tone):
        bm = bmesh.new()
        bmesh.ops.create_icosphere(bm, subdivisions=2, radius=size)
        for v in bm.verts:
            v.co *= r.uniform(0.72, 1.12)
            v.co += V((x, y, z))
        s.add(bm, "paper", smooth=False, tint=(tone,) * 3)

    for k in range(9):
        a, q = r.uniform(0, 6.28), 7.4 * math.sqrt(r.random())
        ball(q * math.cos(a), q * math.sin(a), 24 + r.uniform(0, 8) - q * 0.2, r.uniform(3.2, 4.6), r.uniform(0.85, 1))
    s.lathe((3, -4, 20), [(3.0, 0), (3.9, 11), (4.05, 11.2), (3.8, 11), (2.9, 1), (0, 1)], "cup", 16, turn=around(("x", 24, (3, -4, 20))))
    s.pipe([(-8, 5, 26), (-3, 7, 33), (2, 8, 35.5), (7, 9.4, 33.5)], [1.4, 1.7, 1.6, 1.2], "peel", 6)
    return s, {"black": Look("#1c1d1f", 0.5, vary=0.05, dirt=0.4, grit=0.1), "paper": Look("#d9d7cf", 0.88, vary=0.05), "cup": Look("#b89e78", 0.75), "peel": Look("#b08e22", 0.6, speckle=("#4a3310", 1.0, 0.4))}, (512, 512)


def coat_stand(tex):
    s = Shape(468)
    s.lathe((0, 0, 0), [(19, 0), (19, 1.2), (18.4, 1.8), (3.2, 2.4), (2.0, 4), (1.7, 5)], "metal", 32)
    s.lathe((0, 0, 0), [(1.7, 3), (1.7, 172), (1.9, 172.4), (1.9, 175), (1.2, 176.4), (0, 176.6)], "metal", 16)
    for ring, z, n, long in ((0, 164, 4, 15), (1, 148, 4, 11)):
        for k in range(n):
            a = math.radians(90 * k + ring * 45 + 10)
            c, q = math.cos(a), math.sin(a)
            s.pipe([(1.2 * c, 1.2 * q, z - 4), (5 * c, 5 * q, z - 3), (long * 0.8 * c, long * 0.8 * q, z), (long * c, long * q, z + 5)], [0.8, 0.8, 0.75, 0.7], "metal", 8)
            s.lathe((long * c, long * q, z + 5), [(0, -1.2), (1.1, -0.6), (1.2, 0.2), (0.7, 1.1), (0, 1.2)], "wood", 10)
    s.lathe((0, 0, 0), [(11.4, 23.4), (12.2, 23.4), (12.2, 24.4), (11.4, 24.4)], "metal", 24)  # the ring for umbrellas
    for k in range(3):
        a = math.radians(30 + 120 * k)
        s.rod((1.5 * math.cos(a), 1.5 * math.sin(a), 23.9), (11.6 * math.cos(a), 11.6 * math.sin(a), 23.9), 0.45, "metal", 6, 0)
    s.pipe([(8.6, 4.6, 2.2), (9.0, 5.0, 8), (9.9, 5.6, 40), (10.1, 5.8, 66)], [0.5, 1.6, 3.0, 1.2], "umbrella", 10)
    s.pipe([(10.1, 5.8, 66), (10.3, 5.9, 78), (10.8, 6.4, 81.4), (12.6, 7.6, 82.6), (14.2, 8.8, 81), (14.4, 9, 78.6)], 0.9, "wood", 8)
    return s, {"metal": coat("#232427", 0.42, grime=0.2, scratch=0.15), "wood": Look("#6b472a", 0.42, vary=0.12), "umbrella": Look("#20283a", 0.8, weave=0.15, vary=0.12)}, (1024, 1024)


def printer_floor(tex):
    """The big one of the corridor: four drawers of paper, a tray between them and the scanner."""
    s = Shape(469)
    s.box((-29, -31, 3.5), (29, 29, 62), "light", 0.8, 2)
    s.box((-28, -30, 0.6), (28, 27, 3.6), "dark", 0.2)
    for x in (-24, 24):
        for y in (-25, 23):
            s.lathe((x, y, 1.8), [(0, -1.3), (1.6, -1.3), (1.8, -1), (1.8, 1), (1.6, 1.3), (0, 1.3)], "dark", 12, "x")
    for k, z in enumerate((5.4, 20.0, 34.6, 48.2)):
        high = 13.6 if k < 2 else 12.6
        s.box((-28.4, 28.6, z), (28.4, 30.6, z + high), "light", 0.5, 2)
        s.box((-11, 30.4, z + high - 4.0), (11, 30.68, z + high - 1.6), "dark", 0.1)
        s.box((22, 30.5, z + 2), (26, 30.66, z + 5), "mark", 0, skip="-y", fit=(0, 22, 26, 2, z + 2, z + 5))
    # the slot where the sheets come out
    s.box((-29, -31, 61.8), (29, -4, 90), "light", 0.8, 2)
    s.box((-29, -4.5, 61.8), (-23, 29, 90), "light", 0.8, 2)
    s.profile([(-4.2, 62), (29.4, 62), (29.4, 63.4), (22, 65), (4, 69.4), (-4.2, 71)], -23.2, 29, "dark", "x", 0.2)
    s.box((-22, 2, 69.8), (-0.6, 27, 71.6), "paper", 0.05, turn=("x", -11, (0, 2, 69.6)))
    s.box((-22.6, 1.6, 71.6), (-1.2, 26.6, 71.75), "sheet", 0, skip="-z", fit=(0, -22.6, -1.2, 1, 26.6, 1.6), turn=("x", -11, (0, 2, 69.6)))
    # the scanner with its lid and the feeder on it
    s.box((-30, -31.5, 90), (30, 29, 97), "light", 0.8, 2)
    s.box((-29.6, -31, 97.2), (29.6, 28, 104), "dark2", 1.0, 2)
    s.box((-27, -29, 103.6), (6, 24, 111.6), "light", 1.2, 2)
    s.profile([(-22, 111), (-22, 113), (18, 116.8), (18, 115.6)], -22, 20, "dark", "x", 0.2)
    s.box((-20, -20, 114.4), (1, 9.7, 115.0), "paper", 0, turn=("x", 5.4, (0, -20, 113.4)))
    # the touch panel
    s.box((8, 27, 93.6), (30, 44, 96.4), "dark", 0.7, 2, turn=("x", 28, (0, 29, 95)))
    s.box((9.4, 29, 96.3), (24, 42, 96.46), "x", 0, node="Glow", skip="-z", fit=(0, 9.4, 24, 1, 42, 29), turn=("x", 28, (0, 29, 95)))
    s.lathe((27, 32, 96.4), [(1.1, -0.2), (1.1, 0.25), (0, 0.3)], "green", 14, turn=around(("x", 28, (0, 29, 95))))
    s.lathe((27, 36, 96.4), [(1.1, -0.2), (1.1, 0.25), (0, 0.3)], "red", 14, turn=around(("x", 28, (0, 29, 95))))
    # the tray folded out of its right side
    s.box((28.9, -20, 40), (31, 16, 60), "light", 0.4)
    s.box((30.4, -15, 43), (52, 11, 44.2), "dark", 0.4, turn=("y", -24, (30.4, 0, 43)))
    i, d = drawing(256, 228, "#22394e")
    for k in range(6):
        x, y = 28 + k % 3 * 156, 60 + k // 3 * 170
        d.rounded_rectangle((x, y, x + 140, y + 150), 14, fill=("#4f88ad", "#5a9a76", "#b98a45", "#8a6fa8", "#5f6f7c", "#a8604f")[k])
        d.rectangle((x + 46, y + 28, x + 94, y + 92), fill="#dfe6ea")
        d.line((x + 24, y + 122, x + 116, y + 122), fill="#dfe6ea", width=8)
    d.text((28, 30), "Ready. Toner low", font=font(32, "Medium"), fill="#dfe6ea", anchor="lm")
    q, d = drawing(64, 48, "#c7c9c6")
    d.text((64, 48), "A4", font=font(56, "SemiBold"), fill="#43474a", anchor="mm")
    s.pictures = {"Glow": {"emissive": done(i)}}
    return s, {"light": Look("#cbccc8", 0.45, grit=0.12, grit_size=0.12, vary=0.02, dirt=0.35, smudge=0.12), "dark": BLACK, "dark2": Look("#3b3e41", 0.45, grit=0.15, vary=0.04, dirt=0.25), "paper": Look("#d9d7cf", 0.88), "sheet": Look("#ffffff", 0.85, picture=art("page6", page(6))), "mark": Look("#ffffff", 0.45, picture=art("a4", done(q))),
               "green": Look("#2d7d43", 0.35), "red": Look("#a02a1d", 0.35), "x": BLACK}, (1024, 1024)


SNACKS = ("CHIPS", "NUTS", "RINGS", "SALT", "COFFEE", "SODA", "CORN", "BERRY", "COCOA", "LEMON", "WAFER", "PUFFS", "WATER", "PEACH", "GUM", "STICKS")


def _snack_strip():
    """Sixteen packets beside each other and one light field at the end."""
    pairs = (("#b23a24", "#f0d9a0"), ("#d0a02a", "#5a2612"), ("#2f6d4a", "#f2ead0"), ("#25528c", "#f2f0e4"), ("#4a2a1c", "#e5bf74"), ("#c4571f", "#fdf3d6"), ("#d8b23a", "#8a2417"), ("#7c2648", "#f0d6de"), ("#3a1d14", "#d9b06a"), ("#c9c23a", "#26533a"),
             ("#a8713a", "#fbeccb"), ("#c23a5a", "#f8e9c8"), ("#3f86a8", "#eef5f4"), ("#dd7a26", "#fbf0cf"), ("#4c9a4a", "#f4f3cf"), ("#9a2a20", "#f1e2b8"))
    cell = 120
    i = Image.new("RGB", (cell * 17, 256), "#e4e6e4")
    r = random.Random(33)
    for n, (name, (back, front)) in enumerate(zip(SNACKS, pairs)):
        c, d = drawing(cell, 256, back)
        for k in range(18):
            x, y, q = r.uniform(0, 240), r.uniform(250, 470), r.uniform(12, 34)
            d.ellipse((x - q, y - q * 0.7, x + q, y + q * 0.7), fill=front if k % 3 else "#e0c27a")
        d.rectangle((0, 0, 240, 26), fill="#b9bcbd")
        d.polygon([(0, 80), (240, 50), (240, 190), (0, 220)], fill=front)
        size = 60
        while d.textlength(name, font=font(size, "Bold")) > 210:
            size -= 2
        d.text((120, 136), name, font=font(size, "Bold"), fill=back, anchor="mm")
        i.paste(done(c), (n * cell, 0))
    d = ImageDraw.Draw(i)
    d.rectangle((16 * cell, 0, 17 * cell, 256), fill="#dfe5e6")
    d.rectangle((16 * cell + 60, 0, 17 * cell, 128), fill="#5a5f61")
    d.rectangle((16 * cell + 60, 128, 17 * cell, 256), fill="#1a1c1e")
    return i


def vending_machine(tex):
    """Its goods and the light behind the pane are one glowing part; with the power it all goes dark."""
    s = Shape(470)
    s.box((-46, 0, 8), (46, 58, 183), "body", 0.8, 2)
    s.box((-44, 2, 0), (44, 70, 8.2), "dark", 0.3)
    # the door around the pane
    x0, x1, z0, z1 = -41, 20, 44, 172
    slab(s, (-46, 8, 46, 183), 1.4, 57.8, 76, "body", soft=1.0, n=4, hole=(x0, z0, x1, z1), hole_r=0.8, back=True)
    s.box((x0 - 0.2, 74, z0 - 0.2), (x1 + 0.2, 74.5, z1 + 0.2), "x", 0, node="Glass")
    strip, cell = [], 1 / 17
    lit = lambda u, v: (16 * cell + u * cell, v)
    glow = lambda lo, hi, where, **more: spread(s.box(lo, hi, "x", 0, node="Glow", **more), lambda x, y, z: where)
    glow((x0, 58.05, z0), (x1, 58.2, z1), lit(0.75, 0.75), skip="-y")  # the back
    glow((x0 + 0.1, 58.2, z0), (x0 + 1.4, 73, z1), lit(0.2, 0.5))
    glow((x1 - 1.4, 58.2, z0), (x1 - 0.1, 73, z1), lit(0.2, 0.5))
    glow((x0, 58.2, z1 - 1.6), (x1, 73, z1), lit(0.2, 0.5))
    r = random.Random(12)
    levels = [44.6, 65.6, 86.6, 107.6, 129, 150]
    for row, z in enumerate(levels):
        glow((x0 + 1.4, 58.2, z), (x1 - 1.4, 72.6, z + 0.8), lit(0.75, 0.75))
        glow((x0 + 1.4, 72.5, z - 1.2), (x1 - 1.4, 73.0, z + 1.4), lit(0.3, 0.6), skip="-y")
        bottle = row < 2
        n = 7 if bottle else 6
        wide = (x1 - x0 - 3.4) / n
        for k in range(n):
            if r.random() < 0.12:
                continue
            what = (row * 5 + k * 3 + r.randint(0, 1)) % 16
            cx = x0 + 1.7 + wide * (k + 0.5)
            w, h = (wide * 0.68, 15.5) if bottle else (wide * 0.8, r.choice((13, 15, 16.2)))
            front = 71.2 - r.choice((0, 0, 0, 4.4))
            f = lambda x, y, zz, cx=cx, w=w, h=h, what=what, z=z: ((what + min(1, max(0, (x - cx) / w + 0.5)) * 0.94 + 0.03) * cell, min(1, max(0, (zz - z - 0.9) / h)))
            if bottle:
                o = s.lathe((cx, front - w / 2, z + 0.8), [(w / 2 * 0.95, 0), (w / 2, 0.6), (w / 2, h * 0.62), (w / 2 * 0.42, h * 0.84), (w / 2 * 0.4, h), (0, h)], "x", 9, node="Glow")
            else:
                o = loft(s, [(z + 0.8, [(cx - w / 2, front - 1), (cx + w / 2, front - 1), (cx + w / 2, front - 1.4), (cx - w / 2, front - 1.4)]), (z + 0.8 + h * 0.3, [(cx - w / 2, front - 0.2), (cx + w / 2, front - 0.2), (cx + w / 2, front - 4), (cx - w / 2, front - 4)]),
                             (z + 0.8 + h * 0.75, [(cx - w / 2, front), (cx + w / 2, front), (cx + w / 2, front - 4), (cx - w / 2, front - 4)]), (z + 0.8 + h, [(cx - w / 2, front - 1.2), (cx + w / 2, front - 1.2), (cx + w / 2, front - 1.5), (cx - w / 2, front - 1.5)])], "x", "z", (False, True), node="Glow")
            spread(o, f)
    # prices along the shelves
    # the column beside it: display, keys, slots, the flap below
    s.box((23, 75.8, 64), (43, 76.6, 160), "dark", 0.6, 2)
    glow((25.6, 76.5, 146), (40.4, 76.64, 155), lit(0.2, 0.5), skip="-y")
    for row in range(4):
        for c in range(3):
            s.box((26.6 + c * 4.4, 76.5, 124 + row * 4.4), (30 + c * 4.4, 77.0, 127.4 + row * 4.4), "key", 0.15)
    s.box((26.6, 76.5, 112), (39.4, 77.3, 119), "steel", 0.2)
    s.box((31, 77.25, 113.4), (35, 77.4, 117.6), "gap", 0)
    s.box((26.6, 76.5, 96), (39.4, 77.0, 106), "card", 0.1, fit=(0, 26.6, 39.4, 2, 96, 106))
    s.box((28, 76.5, 72), (38, 77.4, 82), "steel", 0.3)
    s.box((29, 76.9, 73), (37, 77.5, 80), "gap", 0.2)
    s.box((-37, 75.9, 19), (16, 77.0, 38), "dark", 0.6, 2)
    s.box((-34.6, 76.9, 21), (13.6, 77.6, 33.4), "flap", 0.3)
    i, d = drawing(128, 100, "#1f2327")
    for k in range(3):
        q = 26 + k * 22
        d.arc((112 - q, 100 - q, 112 + q, 100 + q), -45, 45, fill="#c9d0d4", width=9)
    d.rounded_rectangle((62, 66, 96, 134), 8, outline="#c9d0d4", width=8)
    image = _snack_strip()
    s.pictures = {"Glow": {"color": image, "emissive": image}}
    return s, {"body": coat("#30363c", 0.4, scratch=0.2, grime=0.2), "dark": BLACK, "key": Look("#a7abad", 0.4, 0.6), "steel": STEEL, "gap": GAP, "flap": Look("#0d0e10", 0.18, smudge=0.25), "card": Look("#ffffff", 0.25, picture=art("contactless", done(i))), "x": BLACK}, (1024, 1024)


# ---------------------------------------------------------------- lobby


def _marble(tone="#ffffff", **more):
    return Look(tone, 0.2, picture=art("marble", marble_picture()), picture_cm=150, vary=0.015, smudge=0.12, dirt=0.15, **more)


def reception_desk(tex):
    """Visitors stand at +y before slats of walnut under a top of marble; whoever works there sits at -y at a lower table."""
    s = Shape(501)
    for k in (-1, 1):  # the marble runs down both ends
        x0, x1 = sorted((k * 160, k * 154))
        s.box((x0, -45, 0.6), (x1, 45, 106), "marble", 0.35, 2)
    s.box((-160, 6, 105.9), (160, 45, 110), "marble", 0.35, 2, grain="x")
    s.box((-154, 35, 8), (154, 41.5, 106), "dark", 0)
    for k in range(61):  # the slats
        x = -152.6 + k * 5.0
        s.box((x, 41.4, 8.4), (x + 3.3, 44.2, 105.8), "wood", 0.25, skip="-y", tint=(0.92 + 0.16 * ((k * 7) % 5) / 5,) * 3)
    s.box((-154, 30, 0), (154, 37.5, 8.2), "dark", 0.1)
    s.box((-153.6, 37.4, 3.6), (153.6, 38.4, 5.6), "x", 0, node="Glow", skip="-y")
    # behind it
    s.box((-154, 33.4, 0), (154, 35.2, 106), "inside", 0.05, grain="x")
    s.box((-154, -40, 71.2), (154, 34, 74), "table", 0.2, 2, grain="x")
    for x in (-150, 104):
        s.box((x, -36, 2.6), (x + 46, 32, 71.2), "inside", 0.2)
        s.box((x + 1.2, -34, 0), (x + 44.8, 30, 2.8), "dark", 0)
        z = 3.4
        for high in (28.6, 18.6, 18.6):
            s.box((x + 0.6, -37.8, z), (x + 45.4, -35.8, z + high), "inside", 0.15, 1, grain="x")
            s.box((x + 13, -38.9, z + high - 3.4), (x + 33, -37.6, z + high - 2.4), "metal", 0.15)
            z += high + 0.5
    s.box((-154, 14, 88), (154, 33.6, 90), "inside", 0.1, grain="x")  # a shelf for papers
    for x in (-104, -52, 0, 52, 104):
        s.box((x - 1, 14.6, 90), (x + 1, 33.6, 105.9), "inside", 0.05)
        s.box((x - 1, 14.6, 74), (x + 1, 33.6, 88), "inside", 0.05)
    for x in (-60, 64):
        s.lathe((x, 24, 74), [(4.0, -0.2), (4.0, 0.12), (3.7, 0.25), (0, 0.25)], "metal", 20)
    looks = {"marble": _marble(), "wood": wood({"walnut": faded(tex["walnut"], 0.85, (158, 126, 98), 0.55)}, "walnut", rough=0.42, wear=0.05, dirt=0.35), "dark": Look("#131315", 0.6), "inside": Look("#8c8780", 0.5, vary=0.03, dirt=0.3, smudge=0.1, scratch=0.15), "table": wood(tex, "walnut", tone="#c9b8aa", rough=0.42, scratch=0.25), "metal": ALU, "x": BLACK}
    return s, looks, (2048, 2048)


def _camera_view(w, h, seed, what="hall"):
    """A grey picture of a corridor, a stair or a garage, as a cheap camera sees it."""
    r = random.Random(seed)
    i, d = drawing(w, h, "#2c302f")
    W, H = w * 2, h * 2
    if what == "none":
        i, d = drawing(w, h, "#0d1016")
        d.text((W / 2, H / 2), "NO SIGNAL", font=font(round(H * 0.11), "Medium"), fill="#aeb5bb", anchor="mm")
    elif what == "noise":
        small = Image.effect_noise((w // 2, h // 2), 90).convert("RGB")
        i = small.resize((W, H), Image.NEAREST).point(lambda v: round(v * 0.7))
        d = ImageDraw.Draw(i)
        for k in range(4):
            y = r.uniform(0, H)
            d.rectangle((0, y, W, y + H * 0.04), fill="#9aa09e")
    else:
        vx, vy = W * r.uniform(0.35, 0.65), H * r.uniform(0.3, 0.42)
        q = lambda x, y, t: (vx + (x - vx) * t, vy + (y - vy) * t)
        a, b, c, e = (-W * 0.2, -H * 0.1), (W * 1.2, -H * 0.1), (W * 1.2, H * 1.15), (-W * 0.2, H * 1.15)
        t = 0.16
        d.polygon([a, b, q(*b, t), q(*a, t)], fill="#878d8a")
        d.polygon([e, c, q(*c, t), q(*e, t)], fill="#4d5350")
        d.polygon([a, e, q(*e, t), q(*a, t)], fill="#686f6c")
        d.polygon([b, c, q(*c, t), q(*b, t)], fill="#5b625f")
        d.polygon([q(*a, t), q(*b, t), q(*c, t), q(*e, t)], fill="#353a38")
        for n in range(5):
            t0, t1 = 0.95 * 0.62 ** n, 0.95 * 0.62 ** n * 0.86
            mid = lambda u, tt: q(a[0] + (b[0] - a[0]) * u, a[1], tt)
            d.polygon([mid(0.42, t0), mid(0.58, t0), mid(0.58, t1), mid(0.42, t1)], fill="#dfe5e2" if n != 1 or seed % 2 else "#6b716e")
            for side, tone in ((a, "#4e5451"), (b, "#454b48")):
                foot = c if side is b else e
                s0, s1 = 0.8 * 0.62 ** n, 0.8 * 0.62 ** n * 0.78
                top = lambda tt: q(side[0], side[1] + (foot[1] - side[1]) * 0.34, tt)
                if (n + seed) % 2:
                    d.polygon([top(s0), q(*foot, s0), q(*foot, s1), top(s1)], fill=tone, outline="#3a403d")
        if what == "fallen":  # something lies on the floor there
            x, y = q(W * 0.55, H * 1.0, 0.62)
            d.ellipse((x - W * 0.12, y - H * 0.05, x + W * 0.1, y + H * 0.035), fill="#1c201f")
            d.ellipse((x + W * 0.08, y - H * 0.045, x + W * 0.14, y + H * 0.02), fill="#3a3f3d")
    d.text((W * 0.03, H * 0.05), f"CAM {seed:02d}", font=font(round(H * 0.07), "Medium"), fill="#dfe3e1", anchor="lm")
    d.text((W * 0.97, H * 0.94), "21:52:%02d" % (seed * 7 % 60), font=font(round(H * 0.07), "Medium"), fill="#dfe3e1", anchor="rm")
    return done(i).filter(ImageFilter.GaussianBlur(0.7))


def security_desk(tex):
    """The guard sits at -y behind four screens and looks over the front (+y) into the lobby."""
    s = Shape(502)
    s.box((-100, -44, 71.4), (100, 34, 74), "table", 0.2, 2, grain="x")
    s.box((-100, 34, 3), (100, 41, 104), "front", 0.4, 2)
    s.box((-98, 35, 0), (98, 39.6, 3.2), "dark", 0)
    s.box((-102, 24, 104), (102, 44, 107), "top", 0.3, 2, grain="x")
    for k in range(3):
        s.box((-99 + k * 66.4, 40.9, 5), (-33.8 + k * 66.4, 42, 102), "panel", 0.3, 2)
    for x in (-100, 96):
        s.box((x, -43, 0), (x + 4, 34.5, 104), "front", 0.3, 2)
    s.box((48, -40, 2.6), (92, 30, 71.4), "front", 0.25)
    for k, (z, high) in enumerate(((3.4, 28), (32, 18.6), (51.2, 18.6))):
        s.box((48.6, -41.8, z), (91.4, -39.8, z + high), "panel", 0.2, 1, grain="x")
        s.box((62, -42.8, z + high - 3.2), (78, -41.6, z + high - 2.3), "steel", 0.1)
    # four screens on two arms, one pair above the other
    w, h, deep = 26.4, 15.4, 18
    views = [[_camera_view(256, 144, n * 4 + k + 1, what) for k, what in enumerate(row)] for n, row in enumerate((("hall", "fallen", "none", "hall"), ("hall", "noise", "hall", "none"), ("fallen", "hall", "hall", "noise"), ("none", "none", "hall", "hall")))]
    sheet = Image.new("RGB", (1024, 576))
    for n, four in enumerate(views):
        for k, one in enumerate(four):
            sheet.paste(one, (n % 2 * 512 + k % 2 * 256, n // 2 * 288 + k // 2 * 144))
    for n, (x, z, a) in enumerate(((-28, 92, 10), (28, 92, -10), (-28, 125.4, 10), (28, 125.4, -10))):
        before = [o for parts in s.parts.values() for o in parts]
        s.box((-w - 0.7, -0.4, -h - 1.2), (w + 0.7, 2.6, h + 0.7), "black", 0.3)
        slab(s, (-15, -9, 15, 9), 1.5, 2.5, 5.2, "black", soft=1.2, n=2)
        o = s.box((-w, -0.55, -h), (w, -0.38, h), "x", 0, node="Glow", skip="+y")
        u0, v0 = n % 2 * 0.5, 0.5 - n // 2 * 0.5
        spread(o, lambda px, py, pz, u0=u0, v0=v0: (u0 + 0.5 * min(1, max(0, 0.5 - px / (2 * w))), v0 + 0.5 * min(1, max(0, pz / (2 * h) + 0.5))))
        swing(s, shift(x, deep - abs(a) * 0.35, z) @ turned("z", a) @ turned("x", 6 if n > 1 else -3), before)
    for x in (-28, 28):
        s.rod((x, 25, 74), (x, 25, 134), 1.7, "steel", 12)
        s.box((x - 6, 20, 73.9), (x + 6, 30, 75.2), "steel", 0.3)
        for z in (92, 125.4):
            s.box((x - 2.6, 18.4, z - 2.6), (x + 2.6, 27.4, z + 2.6), "steel", 0.4)
    # what lies on it: keyboard, telephone, a radio in its charger, a mug, a book for signatures
    s.box((-22, -16, 74), (20, -3, 75.6), "black", 0.4)
    for row in range(5):
        for k in range(15):
            s.box((-21 + k * 2.7, -15 + row * 2.3, 75.4), (-18.6 + k * 2.7, -13 + row * 2.3, 76.2), "key", 0, taper=(0.84, 0.82), skip="-z", smooth=False)
    s.lathe((-44, -20, 74), [(0, 0.1), (3.6, 0.1), (3.9, 0.8), (4.0, 9.2), (3.7, 9.5), (3.6, 8), (0, 7.6)], "mug", 18)
    s.pipe([(-44, -24, 76), (-44, -26.4, 77), (-44, -26.8, 79.6), (-44, -24, 81.4)], 0.55, "mug", 6)
    s.box((32, -14, 74), (41, -3, 77.4), "black", 0.8, 2)
    s.box((33.6, -10.6, 77), (39.6, -6.8, 88.6), "black", 0.8, 2, turn=("x", -8, (36, -8, 77)))
    s.rod((38.2, -8.6, 87.6), (38.2, -7.0, 98), 0.55, "black", 8)
    s.box((-88, -30, 74), (-59, -8, 75.8), "book", 0.15, turn=("z", 8, (-74, -19, 74)))
    s.box((-87, -29.4, 75.75), (-59.6, -8.6, 75.95), "page", 0, fit=(0, -59.6, -87, 1, -29.4 + 20.8, -29.4), turn=("z", 8, (-74, -19, 74)), skip="-z")
    s.pictures = {"Glow": {"emissive": sheet}}
    looks = {"table": wood(tex, "walnut", tone="#c9b8aa", rough=0.42, scratch=0.3), "front": coat("#2c2f33", 0.42, grime=0.2, scratch=0.25), "panel": coat("#3a3e43", 0.42, scratch=0.2), "top": Look("#1b1c1d", 0.3, speckle=("#4c4a46", 0.6, 0.35), smudge=0.2), "dark": GAP, "steel": STEEL, "black": SHELL, "key": Look("#222426", 0.55),
             "mug": Look("#365a78", 0.25), "book": Look("#1f2c44", 0.7), "page": Look("#ffffff", 0.85, picture=art("page7", page(7, 594, 420))), "x": BLACK}
    return s, looks, (1024, 1024)


def _gate(s, x):
    """The cabinet beside a lane of the gate, 20 wide and 110 long, its middle at x."""
    before = [o for parts in s.parts.values() for o in parts]
    slab(s, (-10, -55, 10, 55), 3.0, 0, 97, "steel", axis="z", soft=0.3, n=4)
    slab(s, (-9.4, -54.4, 9.4, 54.4), 2.6, 96.9, 100, "black", axis="z", soft=0.6, n=4)
    slab(s, (-10.6, -55.6, 10.6, 55.6), 3.2, 0, 1.4, "dark", axis="z", soft=0.3, n=4)
    for k in (-1, 1):  # dark panes at each end, the slot in which the wing turns, the reader
        y0, y1 = sorted((k * 48, k * 26))
        slab(s, (y0, 30, y1, 84), 1.2, 9.95, 10.15, "black", axis="x", soft=0.08, n=2)
        slab(s, (y0, 30, y1, 84), 1.2, -9.95, -10.15, "black", axis="x", soft=0.08, n=2)
        s.box((-6.4, min(k * 50, k * 34), 99.9), (6.4, max(k * 50, k * 34), 100.35), "reader", 0.1, fit=(0, -6.4 * k, 6.4 * k, 1, k * 34, k * 50))
        x0, x1 = sorted((k * 9.7, k * 10.2))
        s.box((x0, -1.4, 10), (x1, 1.4, 96), "dark", 0)
    for x0 in (-8.6, 8.2):  # a lit line along the top and an arrow at each end
        s.box((x0, -30, 99.95), (x0 + 0.4, 30, 100.12), "x", 0, node="Glow", skip="-z")
    for k in (-1, 1):
        y = k * 55.05
        s.profile([(-2.6, 72), (0, 75.4), (2.6, 72), (0.9, 72), (0.9, 67), (-0.9, 67), (-0.9, 72)], min(y, y + k * 0.12), max(y, y + k * 0.12), "x", "y", 0, node="Glow")
    swing(s, shift(x, 0, 0), before)


def _wing(s, x, k, wide=0):
    """The glass wing on the side k of the cabinet at x: shut, or `wide` degrees open towards -y."""
    before = [o for parts in s.parts.values() for o in parts]
    loft(s, [(-0.5, rounded((0.6, 16, 43.9, 95), 6, 5)), (0.5, rounded((0.6, 16, 43.9, 95), 6, 5))], "x", "y", (True, True), node="Glass")
    s.rod((0, 0, 14), (0, 0, 96), 1.1, "steel", 12)
    for z in (24, 86):
        s.box((-0.9, -1.3, z - 2.4), (4.6, 1.3, z + 2.4), "steel", 0.25)
    swing(s, shift(x + k * 10.8, 0, 0) @ turned("z", (0 if k > 0 else 180) - k * wide), before)


def _gate_looks():
    i, d = drawing(128, 160, "#0b0c0e")
    for k in range(4):
        q = 30 + k * 24
        d.arc((100 - q, 150 - q, 100 + q, 150 + q), -45, 45, fill="#9fa6aa", width=9)
    d.rounded_rectangle((50, 112, 88, 188), 8, outline="#9fa6aa", width=8)
    return {"steel": stainless(0.32), "black": Look("#0a0b0c", 0.12, smudge=0.2, dirt=0.1, vary=0.03), "dark": RUBBER, "reader": Look("#ffffff", 0.14, picture=art("gate", done(i)), smudge=0.2), "x": BLACK}


def speed_gate(tex):
    """A lane, 90 clear between two cabinets, shut by two wings; people walk along y."""
    s = Shape(503)
    for k in (-1, 1):
        _gate(s, k * 55)
        _wing(s, k * 55, -k)
    return s, _gate_looks(), (1024, 1024)


def speed_gate_open(tex):
    s = Shape(516)
    for k in (-1, 1):
        _gate(s, k * 55)
        _wing(s, k * 55, -k, 84)
    return s, _gate_looks(), (1024, 1024)


def speed_gate_next(tex):
    """One more lane to the right of the last: a cabinet with its wing, and the wing on the free side of the cabinet that stands there."""
    s = Shape(517)
    _gate(s, 55)
    _wing(s, 55, -1)
    _wing(s, -55, 1)
    return s, _gate_looks(), (1024, 1024)


def _cushion(s, box, z0, z1, material, soft=2.2, n=5, puff=1.0, **more):
    """An upholstered pad with a raised middle; its loops get rounder inwards, so that no crease runs to the corners."""
    x0, y0, x1, y1 = box
    r, half = soft * 1.4, min(x1 - x0, y1 - y0) / 2
    o = lambda i, q=None: rounded((x0 + i, y0 + i, x1 - i, y1 - i), max(min(r - i if q is None else q, half - i - 0.01), 0.2), n)
    rows = [(z0, o(1.2)), (z0 + 1.0, o(0.25)), (z0 + 2, o(0)), (z1 - soft, o(0)), (z1 - soft * 0.45, o(soft * 0.3, r)), (z1 - soft * 0.1, o(soft * 0.8, r * 1.1))]
    for t in (0.0, 0.12, 0.28, 0.48, 0.7, 0.9):
        i = soft * 1.5 + (half - soft * 1.5) * t
        rows.append((z1 + puff * math.sin(t * math.pi / 2), o(i, r * 1.3 + (half - i - r * 1.3) * min(1, t * 1.6))))
    return loft(s, rows, material, "z", (True, True), **more)


def lobby_bench(tex):
    s = Shape(504)
    for k in range(3):
        x = -75 + k * 50.2
        _cushion(s, (x, -24, x + 49.6, 24), 34, 43.4, "leather")
        for y in (-23.2, 23.2):
            s.pipe([(x + 3, y * 1.032, 41.0), (x + 25, y * 1.038, 41.1), (x + 46.6, y * 1.032, 41.0)], 0.22, "leather", 5)
        s.lathe((x + 24.8, 0, 43.9), [(1.6, 0.2), (1.4, 0.6), (0, 0.75)], "leather", 12)
    s.box((-74, -21, 31.4), (74.6, 21, 34.4), "steel", 0.3, 2, grain="x")
    for x in (-58, 58):
        for y in (-18, 18):
            s.box((x - 2.4, y - 2.4, 1), (x + 2.4, y + 2.4, 32), "steel", 0.3)
        s.box((x - 2.4, -22, 0), (x + 2.4, 22, 1.6), "steel", 0.3)
    return s, {"leather": Look("#38281e", 0.5, grit=0.22, grit_size=0.35, vary=0.07, dirt=0.35, smudge=0.12, scratch=0.12), "steel": stainless(0.32)}, (1024, 1024)


def lobby_table(tex):
    s = Shape(505)
    s.lathe((0, 0, 0), [(24, 0), (24, 0.9), (23.6, 1.2), (3.6, 1.8), (2.9, 2.6), (2.7, 36.6)], "metal", 40)
    s.lathe((0, 0, 0), [(2.7, 35), (14, 36.4), (14, 37), (0, 37)], "metal", 24)
    s.lathe((0, 0, 0), [(0, 36.9), (39.2, 36.9), (39.8, 37.3), (40, 37.8), (40, 38.6), (39.6, 39.0), (0, 39.01)], "marble", 56)
    return s, {"metal": coat("#1e1f21", 0.42, grime=0.2), "marble": _marble(scratch=0.1)}, (1024, 1024)


def letterboxes(tex):
    """Six by four boxes; the third in the second row was forced open and its letters lie in it."""
    s = Shape(506)
    w, h, d = 28, 18, 24
    s.box((-85.6, 0, -37.6), (85.6, 2, 37.6), "dark", 0, skip="-y")
    for lo, hi in (((-86, 0, -38), (-84.4, d, 38)), ((84.4, 0, -38), (86, d, 38)), ((-86, 0, 36.4), (86, d, 38)), ((-86, 0, -38), (86, d, -36.4))):
        s.box(lo, hi, "steel", 0.15)
    for c in range(1, 6):
        x = -84.4 + c * 28.13
        s.box((x - 0.2, 1, -36.4), (x + 0.2, d - 1.6, 36.4), "steel", 0)
    for row in range(1, 4):
        z = -36.4 + row * 18.2
        s.box((-84.4, 1, z - 0.2), (84.4, d - 1.6, z + 0.2), "steel", 0)
    r = random.Random(6)
    for row in range(4):
        for c in range(6):
            x0, z0 = -84.4 + c * 28.13 + 0.25, -36.4 + row * 18.2 + 0.25
            x1, z1 = x0 + 27.6, z0 + 17.7
            if (row, c) == (2, 2):
                # bent outwards, hanging from its hinge
                bm = bmesh.new()
                grid = [[None] * 7 for _ in range(4)]
                for j in range(4):
                    for i in range(7):
                        u, v = i / 6, j / 3
                        a = math.radians(74 + 16 * v)
                        bend = 2.6 * math.sin(u * math.pi) * (0.4 + 0.8 * v) + 3.4 * u * u * v
                        px, py = u * 27.2 * math.cos(a) + bend * math.sin(a), u * 27.2 * math.sin(a) - bend * math.cos(a)
                        grid[j][i] = [bm.verts.new((x0 + px + q * math.sin(a), d - 1.2 + py - q * math.cos(a), z0 + 17.2 * v - 1.6 * u)) for q in (0, 0.5)]
                for q in (0, 1):
                    for j in range(3):
                        for i in range(6):
                            bm.faces.new((grid[j][i][q], grid[j][i + 1][q], grid[j + 1][i + 1][q], grid[j + 1][i][q]))
                rim = [(0, i) for i in range(7)] + [(j, 6) for j in range(1, 4)] + [(3, i) for i in range(5, -1, -1)] + [(j, 0) for j in (2, 1)]
                for p, q in zip(rim, rim[1:] + rim[:1]):
                    bm.faces.new((grid[p[0]][p[1]][0], grid[q[0]][q[1]][0], grid[q[0]][q[1]][1], grid[p[0]][p[1]][1]))
                s.add(bm, "steel")
                for k in range(5):
                    s.box((x0 + 2 + k, 4, z0 + 0.3 + k * 0.55), (x0 + 24 - k, d - 1 + r.uniform(-2, 5), z0 + 0.75 + k * 0.55), "letter", 0, tint=r.choice(((1, 1, 1), (0.9, 0.86, 0.74), (0.55, 0.68, 0.8))), turn=("z", r.uniform(-9, 9), (x0 + 13, 12, z0)))
                s.box((x0 + 4, 5, z0 + 3.2), (x0 + 12, d + 2, z0 + 16), "letter", 0, tint=(0.85, 0.8, 0.7), turn=("y", 24, (x0 + 8, 5, z0 + 3)))
                continue
            s.box((x0, d - 1.8, z0), (x1, d, z1), "steel", 0.18, skip="-y")
            s.box((x0 + 2.2, d - 0.05, z1 - 5.0), (x1 - 2.2, d + 0.02, z1 - 1.5), "dark", 0, skip="-y")
            s.box((x0 + 2.4, d - 0.6, z1 - 4.8), (x1 - 2.4, d + 0.35, z1 - 1.7), "steel", 0.1, turn=("x", r.uniform(-3, 3), (0, d, z1 - 1.7)))
            s.box((x0 + 2.4, d - 0.05, z0 + 2.4), (x0 + 11.4, d + 0.2, z0 + 5.4), "plate", 0.05, skip="-y", fit=(0, x0 + 2.4, x0 + 11.4, 2, z0 + 2.4, z0 + 5.4))
            s.lathe((x1 - 3.4, d, z0 + 4), [(0.95, 0), (0.95, 0.5), (0, 0.52)], "brass", 12, "y")
            s.box((x1 - 3.5, d + 0.45, z0 + 3.5), (x1 - 3.3, d + 0.55, z0 + 4.5), "dark", 0, skip="-y")
            if r.random() < 0.3:
                s.box((x0 + 6, d - 4, z1 - 3.6), (x0 + 6 + r.uniform(10, 17), d + r.uniform(3, 6), z1 - 3.0), "letter", 0, tint=r.choice(((1, 1, 1), (0.85, 0.35, 0.25), (0.9, 0.86, 0.74))), turn=("x", r.uniform(-8, 2), (0, d, z1 - 3)))
    i, q = drawing(160, 54, "#dbd9d1")
    q.text((160, 56), "17 B", font=font(44, "Regular"), fill="#2c2f32", anchor="mm")
    return s, {"steel": stainless(0.36, dirt=0.3), "dark": GAP, "plate": Look("#ffffff", 0.4, picture=art("letter_name", done(i))), "brass": STEEL, "letter": Look("#d9d6cc", 0.85, vary=0.05)}, (1024, 1024)


FLOORS = ((42, "Terrace"), (41, "Bar  ·  Restaurant"), (39, "Offices"), (36, "Offices"), (33, "Offices"), (30, "Conference rooms"), (27, "Offices"), (24, "Offices"), (21, "Offices"), (18, "Library"),
          (15, "Offices"), (12, "Offices"), (9, "Canteen"), (4, "Fitness"), (0, "Reception  ·  Post  ·  Security"))


def directory_board(tex):
    s = Shape(507)
    slab(s, (-44, -66, 44, 66), 0.6, 0, 2.0, "alu", soft=0.2, n=2)
    s.box((-42.6, 1.9, -64.6), (42.6, 3.0, 64.6), "board", 0.12, skip="-y", fit=(0, -42.6, 42.6, 2, -64.6, 64.6))
    for x in (-40, 40):
        for z in (-62, 62):
            s.lathe((x, 3.0, z), [(1.1, 0), (1.1, 0.7), (0.9, 0.9), (0, 0.9)], "alu", 16, "y")
    w, h = 640, 970
    i, d = drawing(w, h, "#15191d")
    d.text((96, 118), "Directory", font=font(92, "Medium"), fill="#e4e3dd", anchor="lm")
    d.text((96, 206), "Tower B", font=font(44, "Regular"), fill="#a08a5c", anchor="lm")
    d.line((96, 262, 1184, 262), fill="#a08a5c", width=4)
    y = 330
    for floor, firm in FLOORS:
        d.text((178, y), "G" if not floor else str(floor), font=font(46, "SemiBold"), fill="#c0a873", anchor="rm")
        d.text((236, y), firm, font=font(42, "Regular"), fill="#dcdbd5", anchor="lm")
        d.line((236, y + 44, 1184, y + 44), fill="#2e343a", width=2)
        y += 102
    return s, {"alu": ALU, "board": Look("#ffffff", 0.16, picture=art("directory", done(i)), vary=0.01, dirt=0.08, smudge=0.16)}, (1024, 1024)





def _portal(s, deep=6.0):
    """The frame around a lift: 110 x 215 inside, 12 wide, its back on the wall."""
    for k in (-1, 1):
        x0, x1 = sorted((k * 55, k * 67))
        s.box((x0, 0, 0), (x1, deep, 227), "steel", 0.3, 2)
    s.box((-55, 0, 215), (55, deep, 227), "steelx", 0.3, 2, grain="x")


def _leaf_lift(s, x0, x1, y0=0.4, y1=3.0, low=0.8, **more):
    s.box((x0, y0, low), (x1, y1, 214.9), "steel", 0.2, 2, **more)


def lift_shut(tex):
    s = Shape(508)
    _portal(s)
    s.box((-55, 0, 0), (55, 6.4, 0.8), "sill", 0.1, grain="x")
    for y in (1.2, 3.0, 4.6):
        s.box((-55, y, 0.75), (55, y + 0.4, 0.84), "gap", 0, skip="-z")
    s.box((-55, 0.05, 0.8), (55, 0.4, 215), "gap", 0, skip="-y")
    _leaf_lift(s, -55, -0.15)
    _leaf_lift(s, 0.15, 55)
    s.box((-54, 2.95, 5), (-1.2, 3.06, 24), "kick", 0.03, skip="-y")
    s.box((1.2, 2.95, 5), (54, 3.06, 24), "kick", 0.03, skip="-y")
    return s, {"steel": stainless(), "steelx": stainless(), "kick": Look("#8f9294", 0.42, 1.0, brushed="x", scratch=1.0, dirt=0.45, vary=0.08), "sill": Look("#8b8e90", 0.45, 0.95, scratch=0.8, dirt=0.6, brushed="x"), "gap": GAP}, (1024, 1024)


def _cabin(s, back=-142, wide=66, high=224):
    """The inside of a lift: seen only from the front, so its walls are boxes with their faces inwards."""
    s.box((-wide - 2, back - 2, -2), (wide + 2, back, high), "wall", 0)
    for k in (-1, 1):
        x0, x1 = sorted((k * wide, k * (wide + 2)))
        s.box((x0, back, -2), (x1, -0.3, high), "wall", 0)
        x0, x1 = sorted((k * 55, k * wide))
        s.box((x0, -4, 0), (x1, -0.3, high), "steel", 0.1)
    s.box((-55, -4, 215), (55, -0.3, high), "steel", 0.1)
    s.box((-wide, back, -2), (wide, -0.3, 0.05), "floor", 0)
    s.box((-wide, back, high - 0.5), (wide, -0.3, high + 1), "white", 0)
    s.box((-wide + 8, back + 8, high - 1.4), (wide - 8, -10, high - 0.4), "x", 0, node="Glow", skip="+z")
    for lo, hi in (((-wide, back, high - 3), (-wide + 6, -4, high - 0.4)), ((wide - 6, back, high - 3), (wide, -4, high - 0.4)), ((-wide, back, high - 3), (wide, back + 6, high - 0.4))):
        s.box(lo, hi, "white", 0.2)


def lift_open(tex):
    """The cabin reaches 144 cm behind the wall, which needs a hole of 110 x 215 there."""
    s = Shape(509)
    _portal(s)
    s.box((-55, -0.4, -0.5), (55, 6.4, 0.8), "sill", 0.1, grain="x")
    for y in (1.2, 3.0, 4.6):
        s.box((-55, y, 0.75), (55, y + 0.4, 0.84), "gap", 0, skip="-z")
    _cabin(s)
    for x0 in (-55, 52.6):  # the edges of the doors, slid into the wall
        s.box((x0, 0.05, 0.8), (x0 + 2.4, 2.6, 214.9), "steel", 0.15)
    s.box((-46, -142, 92), (46, -141.4, 208), "mirror", 0, skip="-y")
    s.rod((-52, -136, 90), (52, -136, 90), 1.9, "steel", 14)
    for x in (-40, 40):
        s.rod((x, -142, 90), (x, -136, 90), 0.9, "steel", 8, 0)
    s.box((63.6, -44, 78), (66, -22, 176), "steel", 0.3)
    for row in range(8):
        for c in range(2):
            s.lathe((63.6, -38 + c * 10, 92 + row * 7.6), [(2.2, 0), (2.2, -0.3), (1.9, -0.45), (0, -0.4)], "button", 14, "x")
    s.box((63.3, -40, 156), (63.7, -26, 168), "dark", 0)
    for k in range(4):
        s.box((-66, -140 + k * 34.4, 6), (-65.2, -107.4 + k * 34.4, 210), "panel", 0.1)
        s.box((65.2, -140 + k * 34.4, 6), (66, -107.4 + k * 34.4, 210), "panel", 0.1) if k < 2 else None
    for x0, x1 in ((-66, -0.6), (0.6, 66)):
        s.box((x0, -142, 6), (x1, -141.4, 88), "panel", 0.1)
    return s, {"steel": stainless(), "steelx": stainless(), "sill": Look("#8b8e90", 0.45, 0.95, scratch=0.8, dirt=0.6, brushed="x"), "gap": GAP, "wall": Look("#55585a", 0.5, 0.6), "panel": wood(tex, "walnut", tone="#d5c3b3", rough=0.38, scratch=0.3),
               "mirror": Look("#c9cdcf", 0.05, 1.0, smudge=0.1, dirt=0.05, vary=0.02), "floor": Look("#2a2b2d", 0.55, speckle=("#77736c", 0.7, 0.4), dirt=0.4, smudge=0.2), "white": Look("#cfcfca", 0.5), "button": Look("#c6c8c9", 0.3, 1.0), "dark": BLACK, "x": BLACK}, (1024, 1024)


def lift_jammed(tex):
    """Shut by a hand's breadth on one side, out of its rail on the other; behind it the dark shaft."""
    s = Shape(510)
    _portal(s)
    s.box((-55, 0, 0), (55, 6.4, 0.8), "sill", 0.1, grain="x")
    for y in (1.2, 3.0, 4.6):
        s.box((-55, y, 0.75), (55, y + 0.4, 0.84), "gap", 0, skip="-z")
    # the shaft: dark concrete, rails, ropes
    s.box((-75, -152, -60), (75, -150, 240), "shaft", 0, skip="-y")
    for k in (-1, 1):
        x0, x1 = sorted((k * 75, k * 77))
        s.box((x0, -150, -60), (x1, -0.5, 240), "shaft", 0)
        s.box((min(k * 55, k * 75), -2, -60), (max(k * 55, k * 75), -0.5, 240), "shaft", 0)
        s.box((k * 68 - 1, -90, -60), (k * 68 + 1, -80, 240), "rail", 0.1)
    s.box((-75, -150, -60.2), (75, -0.5, -60), "shaft", 0)
    s.box((-75, -150, 240), (75, -0.5, 240.2), "shaft", 0)
    s.box((-75, -150, 96), (75, -144, 108), "rail", 0.2)
    for k in range(5):
        s.rod((-14 + k * 6.5, -96 + (k % 2) * 5, -60), (-14 + k * 6.5 + (2 if k == 3 else 0), -96 + (k % 2) * 5, 240), 0.75, "rope", 6, 0)
    s.pipe([(20, -70, 240), (22, -66, 180), (17, -60, 110), (24, -58, 60), (21, -64, 10), (26, -70, -30)], 1.1, "cable", 7)
    _leaf_lift(s, -73, -19)
    _leaf_lift(s, -2, 52.5, turn=("y", -2.6, (25, 0, 214)))
    return s, {"steel": stainless(), "steelx": stainless(), "sill": Look("#8b8e90", 0.45, 0.95, scratch=0.8, dirt=0.6, brushed="x"), "gap": GAP, "shaft": Look("#4a4a48", 0.9, vary=0.2, grit=1.0, grit_size=0.6, dirt=0.6), "rail": Look("#5d5f60", 0.5, 0.8, dirt=0.6), "rope": Look("#3a3b3c", 0.5, 0.7), "cable": Look("#1a1b1c", 0.6)}, (1024, 1024)


def lift_panel(tex):
    s = Shape(511)
    slab(s, (-5, -13, 5, 13), 0.5, 0, 1.0, "steel", soft=0.12, n=2)
    for z, k in ((-1.5, -1), (5.5, 1)):
        s.lathe((0, 1.0, z), [(2.5, 0), (2.5, 0.5), (2.2, 0.75), (0, 0.7)], "button", 26, "y")
        s.lathe((0, 1.0, z), [(3.0, 0.02), (2.95, 0.18), (2.55, 0.18), (2.5, 0.02)], "x", 26, "y", node="Glow")
        s.profile([(-0.85, z - 0.5 * k), (0.85, z - 0.5 * k), (0, z + 0.75 * k)], 1.68, 1.82, "dark", "y", 0)
    s.box((-0.7, 0.98, -9.6), (0.7, 1.03, -8.2), "dark", 0, skip="-y")
    s.lathe((0, 1.0, -9.0), [(1.1, 0), (1.1, 0.25), (0.9, 0.35), (0, 0.35)], "button", 16, "y")
    s.box((-0.1, 1.33, -9.6), (0.1, 1.38, -8.4), "dark", 0)
    for z in (-12, 12):
        screw(s, (0, 1.0, z), r=0.3)
    return s, {"steel": Look("#b2b4b6", 0.32, 1.0, brushed="z", smudge=0.15, scratch=0.3), "button": Look("#cfd0d0", 0.28, 1.0, smudge=0.15), "dark": BLACK, "gap": GAP, "x": BLACK}, (256, 512)


def lift_indicator(tex):
    s = Shape(512)
    slab(s, (-15, -5.5, 15, 5.5), 0.5, 0, 1.6, "steel", soft=0.15, n=2)
    s.box((-13.4, 1.5, -4.2), (13.4, 1.75, 4.2), "x", 0.03, node="Glow", skip="-y", fit=(0, -13.4, 13.4, 2, -4.2, 4.2))
    w, h = 384, 120
    dots = Image.new("L", (64, 20), 0)
    d = ImageDraw.Draw(dots)
    d.text((40, 9), "17", font=font(20, "Bold"), fill=255, anchor="mm")
    d.polygon([(10, 15), (22, 15), (16, 5)], fill=255)
    i = Image.new("RGB", (w * 2, h * 2), "#070708")
    q = ImageDraw.Draw(i)
    for y in range(20):
        for x in range(64):
            on = dots.getpixel((x, y)) > 110
            q.ellipse((x * 12 + 1.5, y * 12 + 1.5, x * 12 + 10.5, y * 12 + 10.5), fill="#ff8a2a" if on else "#17100c")
    i = done(i)
    s.pictures = {"Glow": {"emissive": i}}
    return s, {"steel": Look("#b2b4b6", 0.32, 1.0, brushed="x", smudge=0.12), "x": BLACK}, (256, 256)


def _carton(s, x0, y0, z0, x1, y1, z1, a=0.0, r=None):
    """A closed carton with tape and a label."""
    at = ("z", a, ((x0 + x1) / 2, (y0 + y1) / 2, z0))
    tone = r.uniform(0.86, 1.08)
    s.box((x0, y0, z0), (x1, y1, z1), "card", 0.25, turn=at, tint=(tone, tone * r.uniform(0.97, 1.0), tone * r.uniform(0.94, 1.0)), grain="x")
    my = (y0 + y1) / 2
    s.box((x0 - 0.03, my - 2.5, z1 - 0.02), (x1 + 0.03, my + 2.5, z1 + 0.05), "tape", 0, turn=at)
    for x in (x0 - 0.05, x1 - 0.02):
        s.box((x, my - 2.5, z1 - 7), (x + 0.07, my + 2.5, z1), "tape", 0, turn=at)
    w = min(14.5, (x1 - x0) * 0.6)
    lx = x0 + (x1 - x0) * r.uniform(0.08, 0.3)
    lz = z0 + (z1 - z0) * 0.25
    s.box((lx, y1 - 0.02, lz), (lx + w, y1 + 0.05, lz + w * 0.66), "label", 0, skip="-y", fit=(0, lx, lx + w, 2, lz, lz + w * 0.66), turn=at)


def _carton_looks():
    r = random.Random(3)
    i, d = drawing(256, 170, "#dbd9d2")
    d.text((24, 40), "TO:  17 B", font=font(38, "SemiBold"), fill="#26282b", anchor="lm")
    d.text((24, 92), "Tower B, 23rd floor", font=font(34, "Regular"), fill="#26282b", anchor="lm")
    d.line((20, 128, 492, 128), fill="#26282b", width=4)
    x = 30
    while x < 480:
        w = r.choice((3, 3, 6, 9))
        d.rectangle((x, 146, x + w, 280), fill="#1c1d1f")
        x += w + r.choice((4, 6, 9))
    d.text((256, 308), "0 417 2280 9935 1", font=font(28, "Regular"), fill="#26282b", anchor="mm")
    return {"card": Look("#a18059", 0.85, vary=0.07, grit=0.25, grit_size=0.3, dirt=0.35, smudge=0.05, wear=0.15, wear_colour="#b99469", wear_rough=0.9, grime=0.2), "tape": Look("#a98a5e", 0.25, vary=0.05), "label": Look("#ffffff", 0.6, picture=art("parcel", done(i)))}


def _pillow(s, w, h, thick, material, label=None):
    """A filled bag that stands on its long edge, its middle at y = 0. `label` is (material, x0, z0, x1, z1) of a sheet stuck on its front."""
    n, m = 16, 12

    def bulge(x, z):
        u, v = min(1, abs(2 * x / w)), min(1, abs(2 * z / h - 1))
        full = max(0, (1 - u**3) * (1 - v**3)) ** 0.6
        creases = 0.16 * math.sin(x * 1.1 + z * 0.5) + 0.13 * math.sin(z * 1.5 - x * 0.4 + 1) + 0.2 * math.sin(x * 0.37 - z * 0.6)
        return 0.12 + full * (thick / 2 + creases)

    bm = bmesh.new()
    front, back = [[[bm.verts.new((-w / 2 + w * i / n, side * bulge(-w / 2 + w * i / n, h * j / m), h * j / m)) for i in range(n + 1)] for j in range(m + 1)] for side in (1, -1)]
    for sheet in (front, back):
        for a, b in zip(sheet, sheet[1:]):
            for i in range(n):
                bm.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
    rim = [(0, i) for i in range(n)] + [(j, n) for j in range(m)] + [(m, i) for i in range(n, 0, -1)] + [(j, 0) for j in range(m, 0, -1)]
    for p, q in zip(rim, rim[1:] + rim[:1]):
        bm.faces.new((front[p[0]][p[1]], front[q[0]][q[1]], back[q[0]][q[1]], back[p[0]][p[1]]))
    s.add(bm, material)
    if label:
        name, x0, z0, x1, z1 = label
        k = 6
        at = lambda i, j: (x0 + (x1 - x0) * i / k, z0 + (z1 - z0) * j / k)
        rows = [[(x, bulge(x, z) + 0.26, z) for x, z in [at(i, j) for i in range(k + 1)]] for j in range(k + 1)]
        s.grid(rows, name, fit=(0, x0, x1, 2, z0, z1))


def parcel_stack(tex):
    s = Shape(513)
    r = random.Random(19)
    _carton(s, -34, -22, 0, 20, 20, 32, 3, r)
    _carton(s, 23, -16, 0, 45, 14, 22, -8, r)
    _carton(s, -30, -18, 32.1, 6, 16, 56, -5, r)
    _carton(s, -24, -12, 56.2, 0, 12, 70, 11, r)
    _carton(s, 25, -10, 22.1, 43, 12, 31, 12, r)
    before = [o for parts in s.parts.values() for o in parts]
    _pillow(s, 34, 25, 4.2, "bag", ("label", -9, 7, 5.5, 16.6))
    swing(s, shift(-2, 26.2, 0) @ turned("z", 4) @ turned("x", 11), before)
    return s, {**_carton_looks(), "bag": Look("#7f8386", 0.38, vary=0.05, grit=0.35, grit_size=1.8)}, (1024, 1024)


def _post(s):
    s.lathe((0, 0, 0), [(16, 0), (16, 0.8), (15.4, 1.6), (4.4, 3.0), (3.4, 3.8), (3.2, 4.4)], "steel", 36)
    s.lathe((0, 0, 0), [(3.2, 3.8), (3.2, 84), (3.7, 84.4), (3.7, 93.4), (3.3, 94.4), (0, 95)], "steel", 22)
    s.lathe((0, 0, 0), [(3.76, 85.6), (3.8, 85.7), (3.8, 91.9), (3.76, 92)], "black", 22)


POST = {"steel": Look("#b4b6b8", 0.24, 1.0, vary=0.015, dirt=0.25, smudge=0.06, scratch=0.15), "black": BLACK, "belt": Look("#1c2a44", 0.8, weave=0.12, vary=0.05)}


def barrier_post(tex):
    s = Shape(514)
    _post(s)
    return s, POST, (512, 512)


def barrier_post_belt(tex):
    """With its belt pulled out by 180 cm towards +x, where the next post stands."""
    s = Shape(515)
    _post(s)
    n = 12
    rows = []
    for k in range(n + 1):
        x = 3.6 + 172.6 * k / n
        sag = 2.6 * math.sin(k / n * math.pi)
        lean = 0.35 * math.sin(k / n * math.pi)
        rows.append([(x, -0.12 - lean, 86.3 - sag), (x, 0.12 - lean, 86.3 - sag), (x, 0.12 + lean, 91.3 - sag), (x, -0.12 + lean, 91.3 - sag)])
    skin(s, rows, "belt", (True, True), grain="x")
    s.box((174.6, -0.8, 85.8), (177.4, 0.8, 91.8), "black", 0.3)
    return s, POST, (1024, 512)


# ---------------------------------------------------------------- server room

UNIT = 4.445


def _unit_pictures():
    """Front plates of 19 inch devices at 10 pixels per centimetre and a half: name -> (units, draw)."""
    r = random.Random(9)

    def lamp(e, x, y, c, q=5):
        e.ellipse((x - q, y - q, x + q, y + q), fill=c)

    green, blue, amber, red = "#4dff7a", "#4aa8ff", "#ffb02e", "#ff3a24"

    def bays(d, e, w, h, n, rows=1):
        d.rectangle((0, 0, w, h), fill="#1d1f22")
        for row in range(rows):
            for k in range(n):
                x0, x1 = 60 + k * (w - 190) / n, 60 + (k + 1) * (w - 190) / n
                y0, y1 = 8 + row * (h - 12) / rows, 4 + (row + 1) * (h - 12) / rows
                d.rounded_rectangle((x0 + 3, y0, x1 - 3, y1), 4, fill="#0f1012", outline="#4a4e52", width=2)
                for j in range(4):
                    yy = y0 + 10 + j * (y1 - y0 - 20) / 4
                    d.line((x0 + 14, yy, x1 - 34, yy), fill="#33373b", width=3)
                lamp(e, x1 - 16, y0 + 14, r.choice((green, green, green, blue)))
                if r.random() < 0.4:
                    lamp(e, x1 - 16, y0 + 28, r.choice((green, amber)))
        d.rounded_rectangle((w - 118, 10, w - 16, h - 10), 5, fill="#2a2d31")
        for k in range(2 + rows):
            lamp(e, w - 100 + k * 22, h / 2, (blue, green, green, amber, green)[k % 5], 6)

    def switch(d, e, w, h):
        d.rectangle((0, 0, w, h), fill="#23272b")
        for row in range(2):
            for k in range(24):
                x = 50 + k * 33 + (k // 6) * 12
                y = 16 + row * (h - 30) / 2
                d.rectangle((x, y, x + 27, y + (h - 44) / 2), fill="#050506", outline="#575c60", width=2)
                if r.random() < 0.75:
                    lamp(e, x + 6, y + (h - 44) / 2 + 5, r.choice((green, green, green, amber)), 4)
        for k in range(4):
            d.rectangle((w - 118 + k * 26, 20, w - 98 + k * 26, h - 22), fill="#08090a", outline="#6a6f73", width=2)
        lamp(e, 24, h / 2, green, 6)

    def patch(d, e, w, h):
        d.rectangle((0, 0, w, h), fill="#15171a")
        for k in range(24):
            x = 40 + k * 36 + (k // 6) * 16
            d.rectangle((x, h * 0.32, x + 29, h * 0.84), fill="#030303", outline="#6b6f73", width=3)
            d.rectangle((x, 6, x + 29, h * 0.24), fill="#cfcdc4")

    def blank(d, e, w, h):
        d.rectangle((0, 0, w, h), fill="#191b1d")
        for k in range(26):
            d.rounded_rectangle((70 + k * 32, h * 0.25, 88 + k * 32, h * 0.75), 6, fill="#060607")

    def storage(d, e, w, h):
        d.rectangle((0, 0, w, h), fill="#2a2e33")
        for k in range(60):
            for j in range(int(h / 17)):
                d.ellipse((66 + k * 14 + (j % 2) * 7, 10 + j * 16, 74 + k * 14 + (j % 2) * 7, 18 + j * 16), fill="#08090a")
        d.rectangle((w / 2 - 90, h * 0.36, w / 2 + 90, h * 0.62), fill="#0b1a2a")
        ImageDraw.Draw(d._image).text((w / 2, h * 0.49), "", fill="#fff")
        for k in range(10):
            e.rectangle((w / 2 - 76 + k * 15, h * 0.44, w / 2 - 66 + k * 15, h * 0.54), fill=blue if k < 7 else "#10304a")

    def ups(d, e, w, h):
        d.rectangle((0, 0, w, h), fill="#1b1d20")
        d.rectangle((w * 0.36, h * 0.2, w * 0.64, h * 0.76), fill="#0a1410", outline="#565b5f", width=3)
        for k in range(4):
            e.rectangle((w * 0.39, h * (0.28 + k * 0.11), w * (0.45 + 0.04 * k), h * (0.33 + k * 0.11)), fill="#5fd08a")
        lamp(e, w * 0.7, h * 0.5, green, 7)
        for k in range(16):
            d.line((70, 14 + k * (h - 28) / 16, w * 0.32, 14 + k * (h - 28) / 16), fill="#08090a", width=5)

    return {"server": (1, lambda d, e, w, h: bays(d, e, w, h, 8)), "server2": (2, lambda d, e, w, h: bays(d, e, w, h, 12)), "disks": (3, lambda d, e, w, h: bays(d, e, w, h, 4, 3)), "switch": (1, switch), "patch": (1, patch), "blank": (1, blank), "storage": (4, storage), "ups": (3, ups)}


def rack_front(order, w=512):
    """Everything in a rack from the top down, as a picture and as its lights alone. 48.3 cm wide."""
    k = w * 2
    unit = k * UNIT / 48.3
    plates = _unit_pictures()
    total = sum(plates[name][0] for name in order)
    i = Image.new("RGB", (k, round(unit * total)), "#0a0a0b")
    lights = Image.new("RGB", i.size, "#000000")
    y, where = 0.0, []
    for name in order:
        units, draw = plates[name]
        h = round(unit * units) - 3
        a, b = Image.new("RGB", (k, h), "#1d1f22"), Image.new("RGB", (k, h), "#000000")
        draw(ImageDraw.Draw(a), ImageDraw.Draw(b), k, h)
        for x in (16, k - 16):
            for yy in (h * 0.22, h * 0.78):
                ImageDraw.Draw(a).ellipse((x - 7, yy - 7, x + 7, yy + 7), fill="#8d9194")
        i.paste(a, (0, round(y)))
        lights.paste(b, (0, round(y)))
        where.append((name, y / i.height, (y + unit * units) / i.height, units))
        y += unit * units
    glow = Image.blend(lights, lights, 0)
    from PIL import ImageChops
    glow = ImageChops.lighter(lights, lights.filter(ImageFilter.GaussianBlur(5)))
    return done(i), done(glow), where


def _rack_frame(s, sides=True, w=30, d=50, h=210):
    for x in (-w, w - 3):
        for y in (-d, d - 4):
            s.box((x, y, 3), (x + 3, y + 4, h - 2), "steel", 0.2)
    s.box((-w, -d, h - 4), (w, d, h), "steel", 0.3)
    s.box((-w, -d, 2.4), (w, d, 6), "steel", 0.3)
    for x in (-w + 5, w - 5):
        for y in (-d + 6, d - 6):
            s.lathe((x, y, 0), [(2.6, 0), (2.6, 1.0), (1.2, 1.2), (1.2, 2.6)], "zinc", 12)
    if sides:
        for k in (-1, 1):
            x0, x1 = sorted((k * w, k * (w - 0.8)))
            s.box((x0, -d + 4, 6.4), (x1, d - 4, h - 4.4), "steel", 0.1)
            s.box((x0 - 0.05, -2, 100), (x1 + 0.05, 2, 101), "gap", 0)
        s.box((-w + 1, -d, 6.4), (w - 1, -d + 1, h - 4.4), "steel", 0.1)
    for x in (-24.8, 22.8):  # the rails that devices are screwed to
        s.box((x, d - 9, 6), (x + 2, d - 8, h - 4), "zinc", 0)


RACK = {"steel": Look("#1a1b1d", 0.45, 0.2, grit=0.12, grit_size=0.15, vary=0.04, dirt=0.3, scratch=0.15, smudge=0.1), "zinc": ZINC, "gap": GAP, "x": BLACK}


def rack_shut(tex):
    s = Shape(601)
    _rack_frame(s)
    d = 50
    # the door: a steel frame, the perforated field with what shines through it, a swivel handle
    s.box((-29.8, d, 3), (29.8, d + 2.4, 207), "steel", 0.3, 2)
    s.box((-26.4, d + 2.3, 8), (26.4, d + 2.5, 202), "x", 0, node="Glow", skip="-y", fit=(0, -26.4, 26.4, 2, 8, 202))
    slab(s, (25.2, 96, 28.4, 116), 0.8, d + 2.3, d + 3.2, "steel", soft=0.2, n=2)
    s.box((25.8, d + 3.0, 98), (27.8, d + 4.4, 112), "zinc", 0.3)
    s.lathe((26.8, d + 3.1, 114), [(0.7, 0), (0.7, 0.3), (0, 0.3)], "zinc", 10, "y")
    for z in (30, 105, 180):
        s.rod((-29.9, d + 1.6, z - 4), (-29.9, d + 1.6, z + 4), 0.6, "zinc", 8)
    s.box((-10, d + 2.35, 203), (10, d + 2.5, 206), "label", 0, skip="-y", fit=(0, -10, 10, 2, 203, 206))
    order = ["patch", "switch", "switch", "blank", "server", "server", "server", "server", "blank", "server2", "server2", "disks", "blank", "server", "server", "server", "server", "server", "blank", "storage", "server2", "server2", "blank", "disks", "blank", "blank", "ups"]
    front, lights, _ = rack_front(order, 384)
    w, h = 384, 1411
    from PIL import ImageChops
    front = front.resize((w, h), Image.LANCZOS)
    lights = lights.resize((w, h), Image.LANCZOS)
    mesh = Image.new("L", (w * 3, h * 3), 0)
    q = ImageDraw.Draw(mesh)
    for y in range(-1, h // 4 + 2):  # holes of 5 mm
        for x in range(-1, w // 5 + 2):
            cx, cy = (x * 5 + (y % 2) * 2.5) * 3, y * 4.33 * 3
            q.ellipse((cx - 5.4, cy - 5.4, cx + 5.4, cy + 5.4), fill=255)
    mesh = mesh.resize((w, h), Image.LANCZOS)
    colour = Image.new("RGB", (w, h), "#1f2022")
    colour.paste(Image.eval(front, lambda v: round(v * 0.4)), (0, 0), mesh)
    shine = ImageChops.multiply(lights, Image.merge("RGB", (mesh.point(lambda v: 60 + round(v * 0.76)),) * 3))
    s.pictures = {"Glow": {"color": colour, "emissive": shine}}
    i, q = drawing(256, 40, "#d9d7ce")
    q.text((256, 40), "R 04", font=font(56, "Bold"), fill="#232528", anchor="mm")
    return s, {**RACK, "label": Look("#ffffff", 0.5, picture=art("rack_label", done(i)))}, (512, 1024)


def _patch_cables(s, r, n, y, z0, z1, colours):
    """Short cables that arc from one device to another and past the side."""
    for k in range(n):
        x0, x1 = r.uniform(-20, 18), r.uniform(-20, 18)
        a, b = r.choice(z0), r.choice(z1)
        side = -1 if (x0 + x1) < 0 else 1
        out = r.uniform(3, 7.5)
        edge = side * r.uniform(23.5, 27.5)
        c = r.choice(colours)
        s.pipe([(x0, y - 1, a), (x0, y + 1.6, a - 0.2), (x0 + side * 2, y + out * 0.8, a - 2.4), (edge * 0.86, y + out, a - 3.6), (edge, y + 1.8, (a + b) / 2 + r.uniform(-4, 2)), (edge * 0.86, y + out, b + 0.6), (x1 + side * 2, y + out * 0.8, b + 0.6), (x1, y + 1.6, b), (x1, y - 1, b)], 0.27, "cable", 4, tint=_tone(c))


def rack_open(tex):
    """Without its door: servers, switches, patch panels, and cables that nobody ever combed."""
    s = Shape(602)
    _rack_frame(s)
    order = ["patch", "switch", "patch", "switch", "blank", "server", "server", "server", "server2", "server2", "blank", "disks", "server", "server", "server", "blank", "patch", "switch", "storage", "server2", "server2", "server", "server", "blank", "disks", "blank", "ups"]
    front, lights, where = rack_front(order, 512)
    top, total = 203, sum(w[3] for w in where) * UNIT
    r = random.Random(21)
    holes, plugs = [], []
    for name, v0, v1, units in where:
        z1, z0 = top - total * v0, top - total * v1
        y = 42 + {"patch": 0, "blank": 0, "switch": 0.5}.get(name, r.choice((0.6, 1.2, 1.2, 3.2)))
        out = 11 if name == "disks" and v0 < 0.5 else 0  # one is pulled out on its rails
        s.box((-24.0, 0 if out else 12, z0 + 0.14), (24.0, y + out - 0.25, z1 - 0.14), "steel", 0, skip="+y")
        o = s.box((-24.1, y + out - 0.3, z0 + 0.12), (24.1, y + out, z1 - 0.12), "x", 0, node="Glow", skip="-y")
        spread(o, lambda px, py, pz, z0=z0, z1=z1, v0=v0, v1=v1: ((px + 24.15) / 48.3, 1 - (v0 + (v1 - v0) * min(0.98, max(0.02, (z1 - pz) / (z1 - z0))))))
        if name in ("server", "server2", "disks", "storage"):
            for x in (-23.4, 22.2):
                s.box((x, y + out - 0.1, z0 + 0.7), (x + 1.2, y + out + 1.6, z1 - 0.7), "zinc", 0.2)
        (holes if name == "patch" else plugs if name == "switch" else []).append((z0 + z1) / 2)
    s.pictures = {"Glow": {"color": front, "emissive": lights}}
    colours = ("#1f4f9c", "#1f4f9c", "#a8a9a6", "#c79a1e", "#8a2318", "#2b6d42", "#a8a9a6")
    _patch_cables(s, r, 13, 43, holes[:2], plugs[:2], colours)
    _patch_cables(s, r, 6, 43, holes[2:], plugs[2:], colours)
    for k in range(3):  # thick ones down the sides
        x = 26.6 - 0.9 * (k % 2)
        s.pipe([(x - 4, 38, 190 - k * 6), (x, 44 + k, 180), (x + 0.6, 45 + k * 0.7, 120), (x, 44.4 + k, 60), (x - 0.4, 45 + k, 20), (x - 6, 46 + k, 8)], 0.62, "cable", 6, tint=_tone(("#17181a", "#1f4f9c", "#a8a9a6")[k]))
        s.pipe([(-x + 4, 38, 170 - k * 8), (-x, 44 + k, 158), (-x - 0.6, 45 + k * 0.7, 100), (-x, 44.4 + k, 50), (-x + 0.4, 45 + k, 16), (-x + 6, 46 + k, 8)], 0.62, "cable", 6, tint=_tone(("#a8a9a6", "#17181a", "#c79a1e")[k]))
    for z in (150, 108, 66):
        for x in (-26.4, 26.4):
            s.box((x - 2, 43, z), (x + 2, 47.8, z + 1.2), "gap", 0.2)
    return s, {**RACK, "cable": CABLE}, (512, 1024)


def rack_empty(tex):
    s = Shape(603)
    _rack_frame(s, False)
    for x in (-24.8, 22.8):
        s.box((x, -41, 6), (x + 2, -40, 206), "zinc", 0)
        for k in range(20):
            s.box((x + 0.7, 41.98, 12 + k * 9.6), (x + 1.3, 42.06, 12.9 + k * 9.6), "gap", 0, skip="-y")
    for k in (-1, 1):
        for z in (72, 140):
            x0, x1 = sorted((k * 29.6, k * 27.6))
            s.box((x0, -46, z), (x1, 46, z + 3), "steel", 0.1)
    s.box((-24.6, -36, 38), (24.6, 41.8, 38.4), "steel", 0.05)
    s.box((-24.6, 41, 36), (24.6, 42, 38.4), "steel", 0.05)
    s.box((-24.1, 41.8, 180), (24.1, 42.4, 184.3), "steel", 0.1)
    r = random.Random(2)
    for k in range(5):
        x = 20 + r.uniform(-3, 3)
        s.pipe([(x, 20 + k * 2, 206), (x + r.uniform(-3, 3), 24 + k * 2, 180), (x - 6 - k * 3, 28 + k, 140 - k * 14), (x - 4 - k * 4, 30, 128 - k * 16), (x - 1 - k * 3, 33, 136 - k * 15)], 0.33, "cable", 5, tint=_tone(LOOM[k][0]))
    return s, {**RACK, "cable": CABLE}, (512, 1024)


def cooling_unit(tex):
    s = Shape(604)
    s.box((-45, -45, 6), (45, 41, 200), "paint", 0.5, 2)
    s.box((-44, -44, 0), (44, 40, 6.2), "gap", 0)
    for x0, x1 in ((-44.6, -0.3), (0.3, 44.6)):
        s.box((x0, 40.8, 7), (x1, 43.4, 199), "paint", 0.4, 2)
        s.box((x0 + 4, 43.35, 14), (x1 - 4, 43.5, 96), "grille", 0, skip="-y")
        hx = x1 - 3 if x0 < -10 else x0 + 3
        s.box((hx - 1, 43.2, 100), (hx + 1, 44.6, 122), "steel", 0.3)
    s.box((8, 43.3, 150), (38, 44.4, 176), "black", 0.5, 2)
    s.box((11, 44.3, 156.5), (30, 44.5, 173), "x", 0, node="Glow", skip="-y", fit=(0, 11, 30, 2, 156.5, 173))
    for k in range(4):
        s.lathe((13 + k * 4.4, 44.3, 153), [(1.0, 0), (1.0, 0.3), (0, 0.3)], "steel", 12, "y")
    s.lathe((34.4, 44.3, 169), [(1.2, 0), (1.1, 0.4), (0, 0.5)], "green", 12, "y")
    s.box((-40, -40, 199.8), (40, 36, 201.4), "grille", 0.1)
    s.box((-38, 43.35, 186), (-14, 43.5, 192), "sign", 0, skip="-y", fit=(0, -38, -14, 2, 186, 192))
    for x, c in ((-36, "red"), (-28, "blue")):  # pipes for the water at its back
        s.rod((x, -49, 6), (x, -49, 60), 2.2, "foam", 12)
        s.pipe([(x, -49, 58), (x, -48.4, 64), (x, -45, 66), (x, -42, 66)], 2.2, "foam", 12)
        s.lathe((x, -49, 34), [(2.25, -2), (2.4, -1.9), (2.4, 1.9), (2.25, 2)], c, 12)
    i, d = drawing(64, 64, "#9aa09e")
    for y in range(8):
        for x in range(8):
            d.ellipse((x * 16 + (y % 2) * 8 - 5.5, y * 16 - 5.5, x * 16 + (y % 2) * 8 + 5.5, y * 16 + 5.5), fill="#0b0c0c")
    q, d = drawing(256, 222, "#0c2733")
    d.text((256, 90), "19.4 °C", font=font(120, "Medium"), fill="#cfeef6", anchor="mm")
    d.text((256, 196), "Humidity 44 %", font=font(48, "Regular"), fill="#7fb4c4", anchor="mm")
    d.line([(30 + k * 34, 340 + 34 * math.sin(k * 0.9) - k * 3) for k in range(14)], fill="#4ec0d8", width=8)
    d.text((256, 406), "FAN  78 %      ALARM  1", font=font(36, "Medium"), fill="#e0a23c", anchor="mm")
    p, d = drawing(256, 64, "#b9beba")
    d.text((256, 64), "COOLING  2", font=font(80, "Bold"), fill="#33383b", anchor="mm")
    s.pictures = {"Glow": {"emissive": done(q)}}
    return s, {"paint": coat("#b9beba", 0.42, grime=0.2, scratch=0.25, wear=0.18), "gap": GAP, "steel": STEEL, "grille": Look("#ffffff", 0.45, 0.3, picture=art("grille", done(i)), picture_cm=11), "black": BLACK, "green": Look("#2f8f4a", 0.3), "red": Look("#8f1f16", 0.5), "blue": Look("#1f5b84", 0.5), "foam": Look("#1c1d1e", 0.85, grit=0.2), "sign": Look("#ffffff", 0.4, picture=art("cooling", done(p))), "x": BLACK}, (1024, 1024)


def ups_cabinet(tex):
    s = Shape(605)
    s.box((-30, -42, 6), (30, 38, 160), "paint", 0.5, 2)
    s.box((-29, -41, 0), (29, 37, 6.2), "gap", 0)
    s.box((-29.6, 37.8, 7), (29.6, 41, 159), "paint", 0.6, 2)
    for row in range(16):
        s.box((-24, 40.95, 14 + row * 4.2), (24, 41.05, 16.2 + row * 4.2), "gap", 0, skip="-y")
        s.profile([(40.8, 16.1 + row * 4.2), (41.6, 15.4 + row * 4.2), (41.5, 15.1 + row * 4.2), (40.8, 15.6 + row * 4.2)], -24.2, 24.2, "paint", "x", 0)
    s.box((-16, 40.9, 118), (16, 42, 142), "black", 0.6, 2)
    s.box((-12.6, 41.9, 124), (12.6, 42.1, 139.6), "x", 0, node="Glow", skip="-y", fit=(0, -12.6, 12.6, 2, 124, 139.6))
    for k, c in enumerate(("steel", "steel", "steel", "green", "red")):
        s.lathe((-10 + k * 5, 41.9, 121), [(1.1, 0), (1.0, 0.3), (0, 0.35)], c, 12, "y")
    s.box((22, 40.8, 84), (25.4, 42.6, 106), "steel", 0.4, 2)
    s.box((-24, 40.95, 90), (-13, 41.05, 101), "sign", 0, skip="-y", fit=(0, -24, -13, 2, 90, 101))
    q, d = drawing(256, 158, "#0a1a12")
    d.text((24, 44), "ON BATTERY", font=font(52, "SemiBold"), fill="#8df0b0", anchor="lm")
    d.text((24, 112), "Load  61 %", font=font(42, "Regular"), fill="#5fbf86", anchor="lm")
    d.text((24, 170), "Left  00:38", font=font(42, "Regular"), fill="#5fbf86", anchor="lm")
    d.rectangle((24, 220, 488, 282), outline="#5fbf86", width=5)
    d.rectangle((34, 230, 318, 272), fill="#5fbf86")
    s.pictures = {"Glow": {"emissive": done(q)}}
    return s, {"paint": coat("#2c2f33", 0.42, grime=0.2, scratch=0.25, wear=0.15), "gap": GAP, "steel": STEEL, "black": BLACK, "green": Look("#2f8f4a", 0.3), "red": Look("#a3231a", 0.3), "sign": Look("#ffffff", 0.35, picture=art("warning2", warning().point(lambda v: v))), "x": BLACK}, (512, 1024)


def smooth(points, step=3.0):
    """A round curve through the points, with a point about every `step` centimetres and more where it turns."""
    p = [V(q) for q in points]
    p = [p[0] * 2 - p[1]] + p + [p[-1] * 2 - p[-2]]
    out = [p[1]]
    for a, b, c, d in zip(p, p[1:], p[2:], p[3:]):
        n = max(1, round((c - b).length / step))
        for k in range(1, n + 1):
            u = k / n
            out.append(((b * 2) + (c - a) * u + (a * 2 - b * 5 + c * 4 - d) * u * u + (b * 3 - a - c * 3 + d) * u**3) * 0.5)
    return [tuple(q) for q in out]


def cable_spill(tex):
    """Cables that fell out over the floor in a heap; the end they come from is at -y."""
    s = Shape(606)
    r = random.Random(47)
    colours = ("#1f4f9c", "#17181a", "#a8a9a6", "#1f4f9c", "#c79a1e", "#17181a", "#1f4f9c", "#8a2318", "#a8a9a6", "#1f4f9c", "#17181a", "#2b6d42", "#1f4f9c", "#a8a9a6", "#c79a1e")
    for c, code in enumerate(colours):
        wide = r.choice((0.3, 0.3, 0.34, 0.34, 0.5))
        x, y = r.uniform(-7, 7), -50.0 + r.uniform(-4, 4)
        a = math.pi / 2 + r.uniform(-0.5, 0.5)
        points = [(x * 0.4, -58, 1.2 + r.uniform(0, 3.4)), (x, y, wide + r.uniform(0, 3.0))]
        ring = r.uniform(9, 17) * r.choice((-1, 1))  # they were coiled once and still want to be
        for k in range(r.randint(9, 15)):
            step = r.uniform(7, 10)
            pull = math.atan2(-6 - y, -x)  # the heap lies around (0, -6)
            away = math.hypot(x, y + 6)
            turn = step / ring + r.uniform(-0.25, 0.25)
            if away > 34:
                turn = max(-0.9, min(0.9, (pull - a + math.pi) % (2 * math.pi) - math.pi))
            a += turn
            x, y = x + step * math.cos(a), y + step * math.sin(a)
            pile = max(0.0, 1 - away / 34) * 3.4
            points.append((x, y, wide + r.random() * pile))
            if r.random() < 0.12:
                ring = -ring
        for _ in range(2):  # the end leaves the heap
            x, y = x + r.uniform(7, 11) * math.cos(a), y + r.uniform(7, 11) * math.sin(a)
            points.append((x, y, wide))
        line = smooth(points, 5.0)
        line = [(px, py, max(wide, pz)) for px, py, pz in line]
        s.pipe(line, wide, "cable", 4, tint=_tone(code))
        q = math.atan2(line[-1][1] - line[-2][1], line[-1][0] - line[-2][0])
        px, py, _ = line[-1]
        s.box((px - 1.4, py - 0.55, 0.02), (px + 0.2, py + 0.55, 0.9), "boot", 0.15, turn=("z", math.degrees(q), (px, py, 0)), tint=_tone(code))
        s.box((px + 0.1, py - 0.58, 0.02), (px + 1.9, py + 0.58, 0.85), "plug", 0.1, turn=("z", math.degrees(q), (px, py, 0)))
    return s, {"cable": CABLE, "boot": CABLE, "plug": Look("#a9adae", 0.25, vary=0.05)}, (512, 512)


def floor_tile_up(tex):
    """A tile of a raised floor lies half over its hole. The hole is a picture 4 mm high, so the floor below may stay whole."""
    s = Shape(607)
    r = random.Random(13)
    i, d = drawing(512, 512, "#0b0b0b")
    for k in range(60):
        q = k * 3
        d.rectangle((q, q, 1024 - q, 1024 - q), outline=(26 - k // 4, 26 - k // 4, 25 - k // 4), width=3)
    d.rectangle((180, 180, 844, 844), fill="#151514")
    for x, y in ((120, 120), (904, 120), (120, 904), (904, 904)):
        d.rectangle((x - 26, y - 26, x + 26, y + 26), fill="#3a3c3d")
        d.ellipse((x - 14, y - 14, x + 14, y + 14), fill="#55585a")
    for k in range(17):
        c = r.choice(("#1a2f52", "#2a2b2c", "#404140", "#4c3a10", "#2a2b2c", "#3a1512"))
        y = r.uniform(230, 800)
        d.line([(40 + 118 * j, y + 40 * math.sin(j * 0.8 + k) + r.uniform(-8, 8)) for j in range(9)], fill=c, width=r.choice((12, 16, 24)), joint="curve")
    d.rectangle((0, 0, 1023, 1023), outline="#5d6163", width=16)
    s.box((-30, -30, 0), (30, 30, 0.35), "hole", 0, fit=(0, -30, 30, 1, -30, 30))
    # the tile: steel tray below, a hard grey top, leaning on the far edge of its hole
    lean = around(("y", -5.4, (42, 0, 0)))
    m = shift(41, 8, 0.4) @ turned("z", 13) @ turned("y", -4.2) @ shift(0, 0, 0)
    before = [o for parts in s.parts.values() for o in parts]
    s.box((-29.9, -29.9, 2.9), (29.9, 29.9, 3.4), "tile", 0.08)
    s.box((-29.6, -29.6, 0), (29.6, 29.6, 2.95), "steel", 0.3)
    swing(s, m @ shift(0, 0, 2.2), before)
    # the lifter with its two cups still sits on it
    before = [o for parts in s.parts.values() for o in parts]
    for x in (-9, 9):
        s.lathe((x, 0, 3.4), [(5.6, 0), (5.4, 0.8), (3.0, 1.8), (2.2, 3.4), (0, 3.5)], "rubber", 20)
    s.pipe([(-9, 0, 6.4), (-8.6, 0, 9.6), (-6, 0, 11), (6, 0, 11), (8.6, 0, 9.6), (9, 0, 6.4)], 1.25, "red", 10)
    swing(s, m @ shift(6, 4, 2.2) @ turned("z", 24), before)
    # cables pulled up over the edge
    for k, c in enumerate(("#17181a", "#1f4f9c", "#a8a9a6", "#c79a1e")):
        x = -16 + k * 3.4
        s.pipe([(a, b, max(0.42, z)) for a, b, z in smooth([(x + 6, -2 + k * 2, 0.3), (x + 2, 2 + k * 2, 2.4 + k * 0.6), (x - 4, 8 + k * 3, 4.6 - k * 0.4), (x - 14, 14 + k * 5, 1.4), (x - 24, 15 + k * 7, 0.5), (x - 32 + k * 3, 9 + k * 9, 0.5), (x - 38 + k * 5, 14 + k * 8, 0.5)], 3.5)], 0.42, "cable", 6, tint=_tone(c))
    return s, {"hole": Look("#ffffff", 0.9, picture=art("floor_hole", done(i)), dirt=0.0, smudge=0.0), "tile": Look("#8c9091", 0.42, speckle=("#6c7072", 0.5, 0.4), vary=0.03, scratch=0.25, smudge=0.12), "steel": ZINC, "rubber": RUBBER, "red": coat("#9c1a12", 0.4, wear=0.3), "cable": CABLE}, (512, 512)


def server_trolley(tex):
    """A cart with two trays, a screen and a keyboard for whoever has to go to the machine itself."""
    s = Shape(608)
    for x in (-34, 34):
        for y in (-20, 20):
            s.rod((x, y, 11), (x, y, 88 if y > 0 else 96), 1.25, "steel", 12)
            s.lathe((x, y, 5), [(0, -1.4), (4.4, -1.4), (5, -1), (5, 1), (4.4, 1.4), (0, 1.4)], "rubber", 18, "x")
            s.box((x - 2.4, y - 2, 5), (x + 2.4, y + 2.4, 11.4), "zinc", 0.4)
    s.pipe([(-34, -20, 95), (-34, -21.4, 98.6), (-34, -25, 100), (34, -25, 100), (34, -21.4, 98.6), (34, -20, 95)], 1.25, "steel", 12)
    for z in (26, 82):
        s.box((-36, -22, z), (36, 22, z + 1), "paint", 0.1)
        for lo, hi in (((-36, -22, z), (36, -21.2, z + 5)), ((-36, 21.2, z), (36, 22, z + 5)), ((-36, -22, z), (-35.2, 22, z + 5)), ((35.2, -22, z), (36, 22, z + 5))):
            s.box(lo, hi, "paint", 0.1)
    # two servers below, a screen above with a black page and white letters
    for z, a in ((27, 2), (35.8, -3)):
        s.box((-24, -19, z), (24, 17, z + 8.6), "zinc", 0.15, turn=("z", a, (0, 0, z)))
        s.box((-24.1, 16.9, z + 0.1), (24.1, 18, z + 8.5), "front", 0, skip="-y", fit=(0, -24.1, 24.1, 2, z + 0.1, z + 8.5), turn=("z", a, (0, 0, z)))
    s.box((-22, -9.4, 90), (22, -6.4, 118), "black", 0.3)
    s.box((-20.6, -6.5, 91.8), (20.6, -6.3, 116.6), "x", 0, node="Glow", skip="-y", fit=(0, -20.6, 20.6, 2, 91.8, 116.6))
    s.box((-3, -14, 84), (3, -9, 104), "black", 0.4)
    s.box((-13, -17, 83), (13, -3, 84.4), "black", 0.4)
    s.box((-20, 1, 83), (20, 15, 84.8), "black", 0.4)
    for row in range(5):
        for k in range(14):
            s.box((-19 + k * 2.74, 2.2 + row * 2.4, 84.6), (-16.6 + k * 2.74, 4.3 + row * 2.4, 85.4), "key", 0, taper=(0.84, 0.82), skip="-z", smooth=False)
    r = random.Random(14)
    s.pipe([(20, -10, 84), (30, -16, 86), (37.4, -18, 80), (38.6, -19, 60), (37.8, -21, 40), (40, -23, 14), (46, -26, 0.6), (54, -20, 0.5)], 0.42, "black", 6)
    i = Image.new("RGB", (512, 312), "#050708")
    d = ImageDraw.Draw(i)
    y = 12
    while y < 290:
        good = r.random() < 0.72
        d.text((12, y), f"[{r.randint(10, 99)}.{r.randint(1000, 9999)}] {word(r)}{r.randint(0, 9)}: {word(r)} {word(r)} {word(r)}", font=font(13, "Regular"), fill="#aeb6b9")
        d.text((452, y), "ok" if good else "LOST", font=font(13, "SemiBold"), fill="#58c27a" if good else "#e0563c")
        y += 17
    d.rectangle((12, y, 20, y + 13), fill="#d5dbde")
    s.pictures = {"Glow": {"emissive": i}}
    order = ["server2"]
    front, _, _ = rack_front(order, 512)
    return s, {"steel": STEEL, "zinc": ZINC, "rubber": RUBBER, "paint": coat("#8f9594", 0.42, scratch=0.3), "black": SHELL, "key": Look("#222426", 0.55), "front": Look("#ffffff", 0.5, picture=art("server_front", front)), "x": BLACK}, (1024, 1024)


# ---------------------------------------------------------------- stairs and corridors


def handrail(tex):
    """Two metres of rail, 8 cm from the wall; pieces join end to end."""
    s = Shape(701)
    s.lathe((0, 8, 0), [(2.1, -100), (2.1, 100)], "steel", 18, "x", grain="x")
    for k in (-1, 1):
        s.lathe((k * 100, 8, 0), [(2.1, 0), (1.6, k * 0.01), (0, k * 0.012)], "steel", 18, "x")
    for x in (-60, 60):
        s.lathe((x, 0, -5), [(3.6, 0), (3.6, 0.4), (3.3, 0.7), (1.0, 0.8)], "steel", 22, "y")
        s.pipe([(x, 0.6, -5), (x, 4.6, -5), (x, 6.8, -4.6), (x, 7.8, -3.4), (x, 8, -1.8)], 0.72, "steel", 10)
        s.box((x - 2.6, 7.0, -2.5), (x + 2.6, 9.0, -1.9), "steel", 0.15)
        for q in range(3):
            a = math.radians(90 + q * 120)
            screw(s, (x + 2.3 * math.cos(a), 0.62, -5 + 2.3 * math.sin(a)), r=0.34, turn=q)
    return s, {"steel": stainless(0.3, picture_cm=60), "gap": GAP}, (1024, 256)


def corner_guard(tex):
    """An angle of steel over an outer corner: the corner is the origin, the walls run towards -x and -y."""
    s = Shape(702)
    s.profile([(0.18, 0.18), (-5, 0.18), (-5, 0), (0, 0), (0, -5), (0.18, -5)], 0, 150, "steel", "z", 0.04)
    for z in (6, 52, 98, 144):
        screw(s, (-3.2, 0.18, z), "y", 1, 0.42, turn=z)
        screw(s, (0.18, -3.2, z), "x", 1, 0.42, turn=z)
    return s, {"steel": Look("#a9abad", 0.36, 1.0, brushed="z", vary=0.05, dirt=0.35, smudge=0.14, scratch=0.8), "gap": GAP}, (256, 1024)


def radiator(tex):
    """A flat panel heater, 120 wide, its lower edge 14 cm above the floor."""
    s = Shape(703)
    z0, z1 = 14, 72
    outline = []
    n = 34
    for k in range(n):  # ribs of the front plate
        x = -59 + 118 * k / n
        p = 118 / n
        outline += [(x + p * 0.12, 9.9), (x + p * 0.28, 10.5), (x + p * 0.72, 10.5), (x + p * 0.88, 9.9)]
    front = [(60, 9.9)] + [(x, y) for x, y in outline[::-1]] + [(-60, 9.9), (-60, 8.9), (60, 8.9)]
    s.profile(front, z0 + 2.4, z1 - 2.4, "paint", "z", 0)
    for z in (z0, z1 - 2.6):
        s.box((-60, 8.4, z), (60, 10.6, z + 2.6), "paint", 0.7, 2, grain="x")
    s.box((-60, 3.4, z0), (60, 5.0, z1), "paint", 0.5, 2, grain="x")
    s.box((-59.4, 5, z0 + 2), (59.4, 8.6, z1 - 3), "gap", 0)
    for k in (-1, 1):
        x0, x1 = sorted((k * 60.3, k * 59.7))
        s.box((x0, 3.2, z0 + 0.4), (x1, 10.4, z1 - 0.2), "paint", 0.2)
    s.box((-60, 3.4, z1 - 0.4), (60, 10.4, z1 + 0.4), "grid", 0.1, grain="x")
    for x in (-42, 42):
        s.box((x - 1.5, 0, z0 + 6), (x + 1.5, 3.6, z1 - 6), "paint", 0.1)
    # the valve and its pipes
    s.rod((60, 6.6, z0 + 5), (65.6, 6.6, z0 + 5), 1.0, "brass", 10)
    s.lathe((64.6, 6.6, z0 + 5), [(1.5, -2), (1.7, 0), (1.7, 3), (2.4, 3.4), (2.5, 9.6), (2.2, 10.4), (0, 10.5)], "white", 16)
    for x in (64.6, -64):
        s.rod((x, 6.6, 0), (x, 6.6, z0 + 5), 0.85, "paint", 10, 0)
        s.lathe((x, 6.6, 0), [(2.4, 0), (2.4, 0.4), (1.0, 0.8)], "white", 16)
    s.rod((-60, 6.6, z0 + 5), (-64.6, 6.6, z0 + 5), 1.0, "brass", 10)
    i, d = drawing(64, 64, "#cfcfca")
    for k in range(4):
        d.rectangle((k * 32 + 4, 12, k * 32 + 25, 116), fill="#171819")
    return s, {"paint": coat("#d3d3cd", 0.38, grime=0.2, dirt=0.4), "gap": GAP, "grid": Look("#ffffff", 0.4, picture=art("heater_grid", done(i)), picture_cm=5.4), "white": PLASTIC, "brass": CHROME}, (1024, 1024)


def _railing(s, x0, x1, slope, pitch, first, posts, tread):
    """Bars between two flats under a round rail of steel, 100 above the line through the edges of the steps, which starts at (x0, 0)."""
    line = lambda x: slope * (x - x0)

    def flat(lo, hi, deep):
        s.profile([(x0, line(x0) + lo), (x1, line(x1) + lo), (x1, line(x1) + hi), (x0, line(x0) + hi)], -deep, deep, "paint", "y", 0.12, grain="x")

    s.rod((x0, 0, line(x0) + 97.8), (x1, 0, line(x1) + 97.8), 2.15, "steel", 18, 0, grain="x")
    flat(90.2, 91.4, 1.9)
    flat(9, 10.2, 1.9)
    x = first
    while x < x1:
        if not any(abs(x - p) < 1 for p in posts):
            s.rod((x, 0, line(x) + 9.8), (x, 0, line(x) + 90.6), 0.62, "paint", 8, 0)
        x += pitch
    for p in posts:
        foot = tread(p)
        s.box((p - 2, -2, foot), (p + 2, 2, line(p) + 91.2), "paint", 0.3, 2)
        s.box((p - 0.5, -0.5, line(p) + 91), (p + 0.5, 0.5, line(p) + 96), "paint", 0)
        s.box((p - 4.6, -4.6, foot), (p + 4.6, 4.6, foot + 0.9), "paint", 0.2)
        for a in (-3.4, 3.4):
            for b in (-3.4, 3.4):
                s.lathe((p + a, b, foot + 0.9), [(0.75, 0), (0.7, 0.45), (0, 0.5)], "steel", 6)
    for x in (x0 + 3, x1 - 3):  # where the rail rests between its posts
        s.box((x - 0.5, -0.5, line(x) + 91), (x + 0.5, 0.5, line(x) + 96), "paint", 0)
    return {"paint": coat("#34373a", 0.42, grit=0.12, wear=0.16, scratch=0.2, dirt=0.3), "steel": stainless(0.28, picture_cm=60)}


def stair_railing(tex):
    """Pieces join end to end every 120 cm."""
    s = Shape(704)
    return s, _railing(s, -60, 60, 0, 12, -54, (-30, 30), lambda x: 0), (1024, 1024)


def stair_railing_slope(tex):
    """For a flight of steps 18 high and 27.5 deep that rises to +x. It starts on the lower floor one step's depth before the first riser and ends at (220, 144), the edge of
    the landing after eight steps, where another piece, or a straight one, goes on."""
    s = Shape(705)
    return s, _railing(s, 0, 220, 18 / 27.5, 11, 5.5, (49.5, 170.5), lambda x: math.floor(x / 27.5) * 18), (1024, 1024)


def chair_meeting(tex):
    """A light moulded shell on a frame of chromed tube, as they stand in rows and stacks."""
    s = Shape(706)
    # the line from the front edge of the seat to the top of the back, half its width, how far its sides turn up or forward
    middle = [(21.6, 42.6, 19.5, 0.0), (21.0, 44.4, 21.0, 0.1), (18.6, 45.7, 22.2, 0.3), (13.5, 46.1, 23.0, 0.8), (7, 45.4, 23.4, 1.5), (0, 44.7, 23.4, 2.1), (-7, 44.4, 23.2, 2.7), (-12.5, 44.9, 22.8, 3.4), (-16.4, 46.6, 22.3, 4.2), (-19.0, 49.6, 21.9, 5.0), (-20.6, 53.6, 21.8, 5.4),
              (-21.6, 58.4, 22.0, 5.3), (-22.6, 63.6, 22.2, 4.9), (-23.8, 69, 22.2, 4.4), (-25.1, 74, 21.8, 3.9), (-26.2, 78, 20.8, 3.4), (-26.9, 80.6, 19.0, 3.0), (-27.3, 82.0, 16.4, 2.7)]
    n = 12
    bm = bmesh.new()
    faces = []
    for thick in (0.0, 0.75):
        rows = []
        for i, (y, z, half, curl) in enumerate(middle):
            a, b = middle[max(i - 1, 0)], middle[min(i + 1, len(middle) - 1)]
            along = V((0, b[0] - a[0], b[1] - a[1])).normalized()
            out = V((0, along.z, -along.y))  # under the seat and behind the back
            if out.z > 0:
                out = -out
            row = []
            for k in range(n + 1):
                u = 2 * k / n - 1
                lift = curl * abs(u) ** 2.4
                row.append(bm.verts.new(V((half * math.sin(u * math.pi / 2) if abs(u) < 0 else half * u, y, z)) - out * lift + out * thick))
            rows.append(row)
        faces.append(rows)
    for rows in faces:
        for one, two in zip(rows, rows[1:]):
            for k in range(n):
                bm.faces.new((one[k], one[k + 1], two[k + 1], two[k]))
    inner, outer = faces
    rim = [(0, k) for k in range(n)] + [(j, n) for j in range(len(middle) - 1)] + [(len(middle) - 1, k) for k in range(n, 0, -1)] + [(j, 0) for j in range(len(middle) - 1, 0, -1)]
    for p, q in zip(rim, rim[1:] + rim[:1]):
        bm.faces.new((inner[p[0]][p[1]], inner[q[0]][q[1]], outer[q[0]][q[1]], outer[p[0]][p[1]]))
    s.add(bm, "shell", grain="y")
    for k in (-1, 1):  # a leg in front, the bow under the seat, a leg behind
        s.pipe([(k * 24.5, 21.5, 0.8), (k * 23.2, 20.4, 14), (k * 21.0, 18.6, 36), (k * 20.4, 17.6, 40.4), (k * 19.6, 15.2, 42.6), (k * 19.0, 11, 43.2), (k * 18.6, 0, 42.7), (k * 18.8, -9, 42.4), (k * 19.4, -13.4, 41.6), (k * 20.2, -15.6, 39), (k * 21.4, -18.4, 32), (k * 25, -27.6, 0.8)], 1.05, "steel", 10)
        for x, y in ((k * 24.55, 21.6), (k * 25.05, -27.7)):
            s.lathe((x, y, 0), [(1.45, 0), (1.45, 1.8), (1.15, 2.6)], "black", 12)
    for y, z, top in ((11, 43.0, 44.5), (-6.5, 42.4, 43.4)):
        s.rod((-19, y, z), (19, y, z), 0.8, "steel", 10, 0)
        for x in (-9, 9):
            s.box((x - 2, y - 1.5, z - 0.4), (x + 2, y + 1.5, top), "black", 0.3)
    return s, {"shell": Look("#c6c8c5", 0.46, grit=0.3, grit_size=0.1, vary=0.02, dirt=0.2, smudge=0.12, scratch=0.15), "steel": CHROME, "black": RUBBER}, (1024, 1024)
