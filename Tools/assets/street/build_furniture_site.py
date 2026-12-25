"""Builds what closes a street or protects its pavement: the sidewalk shed with a scaffold on top, a bus shelter, barriers, a food cart.
Runs in Blender's Python.

    python Tools/assets/street/build_furniture_site.py [name ...]

Origin on the ground in the middle of each piece, x along the kerb, y to the road. The shed repeats every 240 along x:

    ShedPosts at every 240, ShedBay between two of them, ShedEnd at both ends (turned by 180 degrees at the left one), ShedBrace on the
    line of the posts at the kerb (y 112). ScaffoldFrame and ScaffoldBay go the same way on the deck of the shed, 284 above the ground,
    and on each other every 200.
"""
import math
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import street_lib as street  # first: it brings Blender
from street_lib import Kit, bmesh, lib, mathutils

import build_furniture as things
import build_furniture_court as court

import numpy as np
from PIL import Image, ImageDraw

PACKAGE = "furniture_site"
PICTURES = street.BUILT / "Street" / "SitePictures"
V = mathutils.Vector
MAKERS = {}
BAY, DEEP, HEAD, DECK, RAIL = 240.0, 125.0, 244.0, 284.0, 374.0  # of the shed


def maker(f):
    MAKERS[f.__name__] = f
    return f


def look(kit, *slots):
    known = {"Green": lambda: kit.use("Green", "plywood", 122, tint=(0.09, 0.33, 0.25), roughness=0.9),
             "Ply": lambda: kit.use("Ply", "plywood", 122),
             "Plank": lambda: kit.use("Plank", "weathered_planks", 160, tint=(1.05, 0.95, 0.82)),
             "Steel": lambda: kit.plain("Steel", "#6d6f70", 0.5, 0.9),
             "Beam": lambda: kit.plain("Beam", "#5a2f22", 0.75, 0.25),
             "Zinc": lambda: kit.plain("Zinc", "#9a9d9e", 0.42, 0.95),
             "Dark": lambda: kit.plain("Dark", "#26282a", 0.5, 0.7),
             "Concrete": lambda: kit.use("Concrete", "concrete_wall_004", 200, tint=(1.12, 1.17, 1.42)),
             "Rough": lambda: kit.use("Rough", "granular_concrete", 60, tint=(1.4, 1.4, 1.4), roughness=1.0),
             "Orange": lambda: kit.plain("Orange", "#e2561a", 0.5),
             "White": lambda: kit.plain("White", "#e6e6e0", 0.45),
             "Black": lambda: kit.plain("Black", "#1b1b1c", 0.8),
             "Blue": lambda: kit.plain("Blue", "#1f4f9a", 0.55),
             "Wood": lambda: kit.plain("Wood", "#7a5a3c", 0.65),
             "Red": lambda: kit.plain("Red", "#b3261f", 0.4),
             "Yellow": lambda: kit.plain("Yellow", "#e8b51e", 0.55),
             "Lamp": lambda: kit.plain("Lamp", "#fdf6e6", 0.35, glow=(5.0, 4.7, 4.0)),
             "LampOff": lambda: kit.plain("LampOff", "#b9b7ae", 0.35)}
    for s in slots:
        known[s]()


def finish(kit, title, **more):
    return things.finish(kit, title, package=PACKAGE, **more)


def mirror_text(o):
    """Letters that look to -y: turned round, not mirrored."""
    o.data.transform(mathutils.Matrix.Rotation(math.pi, 4, "Z"))


def tube(kit, a, b, slot="Steel", radius=2.4, sides=12):
    return kit.rod(a, b, radius, slot, sides=sides, bevel=0.15)


def clamp(kit, at, slot="Dark", size=4.2):
    x, y, z = at
    kit.box((x - size, y - size, z - size), (x + size, y + size, z + size), slot, bevel=0.8)


# ---------------------------------------------------------------- the sidewalk shed

def i_beam(kit, a, b, high, wide, axis, slot="Beam"):
    """A rolled beam along x or y. `a` and `b` are the ends of the middle of its foot."""
    w, t, web = wide / 2, 1.1, 0.5
    outline = [(-w, 0), (w, 0), (w, t), (web, t), (web, high - t), (w, high - t), (w, high), (-w, high), (-w, high - t), (-web, high - t), (-web, t), (-w, t)]
    side = 1 if axis == "x" else 0
    kit.profile([(a[side] + p, a[2] + q) for p, q in outline], a[1 - side], b[1 - side], slot, axis=axis, bevel=0)


def posts(kit):
    """Two posts on a timber sill with the beam across the pavement on their heads."""
    for s in (-1, 1):
        y = 112 * s
        kit.box((-22, y - 13, 0), (22, y + 13, 5), "Plank", bevel=0.5, grain="x", shift="random")
        kit.box((-9, y - 9, 5), (9, y + 9, 6.2), "Steel", bevel=0.2)
        kit.rod((0, y, 6), (0, y, 40), 2.1, "Zinc", sides=12)
        kit.lathe((0, y, 27), [(2.2, 0), (5.2, 0.4), (5.2, 3.0), (2.2, 3.4)], "Dark", sides=8)
        kit.rod((-9, y, 28.6), (9, y, 28.6), 0.9, "Dark", sides=6)
        kit.rod((0, y, 30), (0, y, HEAD - 1), 3.7, "Steel", sides=16)
        kit.box((-8, y - 8, HEAD - 1.4), (8, y + 8, HEAD), "Steel", bevel=0.2)
    i_beam(kit, (0, -DEEP, HEAD), (0, DEEP, HEAD), 18, 10, "y")


def deck(kit, lamp=True):
    """Between two rows of posts: beams along the pavement, planks across, and the green wall towards the road."""
    x = BAY / 2
    for y in (-118, -60, 0, 60, 118):
        i_beam(kit, (-x, y, HEAD + 18), (x, y, HEAD + 18), 15, 7, "x")
    random = np.random.default_rng(4)
    for n in range(10):
        a = -x + 24 * n
        kit.box((a + 0.3, -DEEP - 6, HEAD + 33 + random.uniform(0, 0.6)), (a + 23.7, DEEP - 3, DECK - 2 + random.uniform(-0.6, 0.4)), "Plank", bevel=0.4, grain="y", shift="random")
    for a in (-x, 0):
        kit.box((a + 0.2, DEEP, HEAD + 14), (a + x - 0.2, DEEP + 1.9, RAIL), "Green", bevel=0.15, shift="random")
    kit.box((-x, DEEP - 4.5, RAIL - 9), (x, DEEP, RAIL), "Green", bevel=0.4)
    for a in (-x + 3, -x / 2, 0, x / 2, x - 3):
        kit.box((a - 2, DEEP - 9.2, DECK - 2), (a + 2, DEEP - 0.2, RAIL - 9), "Green", bevel=0.4)
    if lamp:  # a lamp in a cage of its own, with its pipe
        kit.box((-62, -5, HEAD + 8), (62, 5, HEAD + 13), "Zinc", bevel=0.8)
        things.glowing(kit, [kit.box((-60, -4.2, HEAD + 5.6), (60, 4.2, HEAD + 8.4), "LampOff", bevel=0.8)])
        for a in (-40, 40):
            kit.rod((a, 0, HEAD + 13), (a, 0, HEAD + 19), 0.8, "Zinc", sides=8)
        kit.pipe([(-x, 7.5, HEAD + 14), (x, 7.5, HEAD + 14)], 1.0, "Zinc", sides=8)


def panel(kit, studs=-1):
    """The short wall at an end of the deck. The studs are on the side of the deck."""
    for a, b in ((-DEEP - 6, 0), (0, DEEP + 1.9)):
        kit.box((0, a + 0.2, HEAD + 14), (1.9, b - 0.2, RAIL), "Green", bevel=0.15, shift="random")
    kit.box((studs * 4.5, -DEEP - 6, RAIL - 9), (0, DEEP - 0.2, RAIL), "Green", bevel=0.4)
    for y in (-DEEP + 2, -60, 0, 60, DEEP - 12):
        kit.box((studs * 9.2, y - 2, DECK - 2), (-0.1, y + 2, RAIL - 9), "Green", bevel=0.4)


BOX_POSTS = [[[-6, -118, 0], [6, -106, 262]], [[-6, 106, 0], [6, 118, 262]]]
BOX_DECK = [[[-120, -131, 262], [120, 127, 284]], [[-120, 121, 262], [120, 127, 374]]]


@maker
def ShedPosts():
    kit = Kit("ShedPosts", seed=1)
    look(kit, "Plank", "Steel", "Zinc", "Dark", "Beam")
    posts(kit)
    finish(kit, "Posts of a sidewalk shed", boxes=BOX_POSTS)


@maker
def ShedBay():
    kit = Kit("ShedBay", seed=2)
    look(kit, "Green", "Plank", "Beam", "Zinc", "Lamp", "LampOff")
    deck(kit)
    finish(kit, "Bay of a sidewalk shed", lens=(0, 0, HEAD + 4), boxes=BOX_DECK)


@maker
def ShedBayBills():
    """The same with what every shed of the city says."""
    kit = Kit("ShedBayBills", seed=3)
    look(kit, "Green", "Plank", "Beam", "Zinc", "Lamp", "LampOff", "White")
    deck(kit)
    court.letters(kit, "POST NO BILLS", 15, (0, DEEP + 1.86, 312), "White", 0.12)
    finish(kit, "Bay of a sidewalk shed, stencilled", lens=(0, 0, HEAD + 4), boxes=BOX_DECK)


@maker
def ShedEnd():
    kit = Kit("ShedEnd", seed=4)
    look(kit, "Green")
    panel(kit)
    finish(kit, "End of a sidewalk shed", boxes=[[[-5, -131, 262], [2, 127, 374]]])


@maker
def ShedBrace():
    """Two pipes crossing between two posts. Stands on the line of the posts."""
    kit = Kit("ShedBrace", seed=5)
    look(kit, "Steel", "Dark")
    for s, y in ((-1, 5.6), (1, 9.0)):
        tube(kit, (-118 * s, y, 30), (118 * s, y, 232), radius=2.1)
        for x, z in ((-118 * s, 32), (118 * s, 230)):
            clamp(kit, (x, y - 2, z), size=3.6)
    clamp(kit, (0, 7.3, 131), size=3.4)
    finish(kit, "Braces of a sidewalk shed", boxes=[[[-120, 3, 0], [120, 11, 60]]], extra={"stuff": ["Fabric"]})  # nobody climbs through, but one sees and shoots through


@maker
def ShedFallen():
    """One bay that something fell on: the posts at the kerb gave way, the deck hangs down to the ground there."""
    kit = Kit("ShedFallen", seed=6)
    look(kit, "Green", "Plank", "Beam", "Zinc", "Steel", "Dark", "Ply")
    deck(kit, lamp=False)
    tilt = math.radians(-46)

    def fall(p):  # hangs on the beam at the wall, a little askew
        q = V((p.x, p.y + 112, p.z - 262))
        lean = tilt + 0.05 * p.x / 120
        return V((q.x * 0.995 + 6 * (q.y / 250), q.y * math.cos(lean) - q.z * math.sin(lean) - 112, q.y * math.sin(lean) + q.z * math.cos(lean) + 215))

    things.deform(kit, fall)
    low = min((o.data.vertices[i].co.z * 100 for parts in kit.parts.values() for o in parts for i in range(len(o.data.vertices))), default=0)
    things.deform(kit, lambda p: V((p.x, p.y, p.z - low + 1)))
    random = np.random.default_rng(12)
    for x in (-116, 116):
        kit.box((x - 22, -125, 0), (x + 22, -99, 5), "Plank", bevel=0.5, grain="x", shift="random")
        lean = random.uniform(-6, 6)
        things.tube(kit, [(x, -112, 5), (x + lean * 0.4, -110, 90), (x + lean, -100, 172 - low * 0.4)], 3.7, "Steel", sides=14, soft=0)
        kit.box((x - 22, 99, 0), (x + 22, 125, 5), "Plank", bevel=0.5, grain="x", shift="random")
        things.tube(kit, [(x, 112, 5), (x + 3, 113, 34), (x + 16, 121, 52), (x + 44, 138, 48), (x + 92 * (1 if x < 0 else -1), 158, 14), (x + 132 * (1 if x < 0 else -1), 164, 5)], 3.7, "Steel", sides=14, soft=0)
    for n in range(7):  # planks and plywood that slid off
        a, w = random.uniform(-0.9, 0.9), random.uniform(10, 23)
        x, y = random.uniform(-90, 90), random.uniform(120, 205)
        long = random.uniform(50, 130)
        kit.box((x - long / 2, y - w / 2, 0.6 + n * 1.2), (x + long / 2, y + w / 2, 3.8 + n * 1.2), "Plank" if n % 3 else "Ply", bevel=0.3, grain="x", shift="random", turn=("z", math.degrees(a), (x, y, 0)))
    finish(kit, "Bay of a sidewalk shed, collapsed", boxes=[[[-120, 40, 0], [120, 130, 80]], [[-120, -30, 0], [120, 40, 140]], [[-124, -120, 0], [-108, -96, 200]], [[108, -120, 0], [124, -96, 200]], [[-120, -120, 150], [120, -30, 225]]], extra={"lit": False, "stuff": ["Wood", "Wood", "Steel", "Steel", "Wood"]})


# ---------------------------------------------------------------- the scaffold on top

@maker
def ScaffoldFrame():
    """A frame that one walks through, 120 deep and 200 high."""
    kit = Kit("ScaffoldFrame", seed=7)
    look(kit, "Zinc", "Dark")
    for s in (-1, 1):
        tube(kit, (0, 60 * s, 0), (0, 60 * s, 199), "Zinc", 2.2)
        kit.rod((0, 60 * s, 198), (0, 60 * s, 209), 1.6, "Dark", sides=10)
        tube(kit, (0, 34 * s, 0.5), (0, 34 * s, 188), "Zinc", 1.4, 8)
        for z in (30, 70, 110, 150):
            tube(kit, (0, 34 * s, z), (0, 60 * s, z), "Zinc", 1.4, 8)
        clamp(kit, (0, 60 * s, 100), size=3.2)
    tube(kit, (0, -60, 190), (0, 60, 190), "Zinc", 2.2)
    finish(kit, "Frame of a scaffold", boxes=[[[-3, -62, 0], [3, -32, 200]], [[-3, 32, 0], [3, 62, 200]]])


def net_picture():
    """The green net: threads with holes between them, and what tore them."""
    n = 512
    color = Image.new("RGB", (n, n), "#1f5a40")
    d = ImageDraw.Draw(color)
    mask = Image.new("L", (n, n), 0)
    m = ImageDraw.Draw(mask)
    step = 16
    for k in range(0, n, step):
        wide = 7 if k % 128 == 0 else 4
        m.rectangle((k, 0, k + wide, n), fill=255)
        m.rectangle((0, k, n, k + wide), fill=255)
        d.rectangle((k, 0, k + 1, n), fill="#2f7455")
        d.rectangle((0, k, n, k + 1), fill="#2f7455")
    PICTURES.mkdir(parents=True, exist_ok=True)
    color.save(PICTURES / "Net_color.jpg", quality=88)
    mask.save(PICTURES / "Net_mask.jpg", quality=88)
    return {"color": PICTURES / "Net_color.jpg", "mask": PICTURES / "Net_mask.jpg"}


def net(kit, keep, seed):
    """The sheet on the outer side. `keep(s, t)` says whether the net is still there, s along and t up, both 0 to 1."""
    kit.own("Net", net_picture(), roughness=0.85, metallic=0.0)
    n, m, random = 30, 24, np.random.default_rng(seed)
    phase = random.uniform(0, 6.28, 4)
    bm = bmesh.new()
    layer = bm.loops.layers.uv.new("UVMap")
    points = {}

    def at(i, k):
        if (i, k) not in points:
            s, t = i / n, k / m
            belly = math.sin(math.pi * s) * math.sin(math.pi * (0.15 + 0.85 * t) * 0.92)
            loose = 0 if keep(s, t - 0.12) and keep(s - 0.08, t) and keep(s + 0.08, t) else 10
            y = 66 + 7 * belly + 1.8 * math.sin(s * 31 + phase[0]) * (1 - t) + 1.4 * math.sin(s * 19 + t * 9 + phase[1]) + loose * math.sin(s * 12 + t * 7 + phase[2])
            points[(i, k)] = bm.verts.new((-120 + 240 * s, y, 200 * t))
        return points[(i, k)]

    for i in range(n):
        for k in range(m):
            if keep((i + 0.5) / n, (k + 0.5) / m):
                f = bm.faces.new((at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1)))
                for l, (a, b) in zip(f.loops, ((i, k), (i + 1, k), (i + 1, k + 1), (i, k + 1))):
                    l[layer].uv = (a / n * 6, b / m * 5)
    street._facing(bm, (0, 1, 0))
    street._add_open(kit, bm, "Net", uv="keep")


def scaffold(kit, planks=5, brace=True, rails=True, seed=1):
    random = np.random.default_rng(seed)
    look(kit, "Zinc", "Plank", "Dark")
    for n in range(planks):
        y = -57 + 23.4 * n
        kit.box((-126, y, 0.4 + random.uniform(0, 0.6)), (126, y + 22.6, 4.4 + random.uniform(-0.4, 0.4)), "Plank", bevel=0.4, grain="x", shift="random")
    if brace:
        tube(kit, (-119, 62.4, 40), (119, 62.4, 160), "Zinc", 1.2, 8)
        tube(kit, (-119, 64.2, 160), (119, 64.2, 40), "Zinc", 1.2, 8)
    if rails:
        for z in (55, 105):
            tube(kit, (-119, 57, z), (119, 57, z), "Zinc", 2.1, 10)
        kit.box((-120, 56, 5), (120, 58, 20), "Plank", bevel=0.3, grain="x", shift="random")


@maker
def ScaffoldBay():
    kit = Kit("ScaffoldBay", seed=8)
    scaffold(kit)
    net(kit, lambda s, t: True, 3)
    finish(kit, "Bay of a scaffold with its net", boxes=[[[-120, -58, 0], [120, 60, 5]], [[-120, 54, 5], [120, 60, 108]]])


@maker
def ScaffoldBayTorn():
    """The net hangs in shreds, a plank is gone and another one sticks out."""
    kit = Kit("ScaffoldBayTorn", seed=9)
    scaffold(kit, planks=3, seed=5)
    kit.box((-60, 12, 1), (190, 34, 5), "Plank", bevel=0.4, grain="x", shift="random", turn=("z", 14, (-60, 23, 0)))
    edge = lambda s: 0.52 + 0.30 * math.sin(s * 5.1 + 0.4) + 0.13 * math.sin(s * 17 + 1) + 0.07 * math.sin(s * 41)  # noqa: E731
    net(kit, lambda s, t: t > edge(s) or (s > 0.86 and t > 0.1) or abs(s - 0.31) < 0.022 + 0.05 * t, 6)
    finish(kit, "Bay of a scaffold, torn", boxes=[[[-120, -58, 0], [120, 14, 5]], [[-120, 54, 5], [120, 60, 108]]])


# ---------------------------------------------------------------- the bus shelter

def poster():
    """What hangs in the light box: a night market that nobody will see."""
    w, h = 600, 880
    image = Image.new("RGB", (w, h), "#141b3c")
    d = ImageDraw.Draw(image)
    for k in range(h):
        t = k / h
        d.line((0, k, w, k), fill=(int(18 + 200 * t ** 2.2), int(24 + 86 * t ** 1.8), int(66 + 30 * t)))
    random = np.random.default_rng(5)
    x = 0
    while x < w:  # houses
        wide, tall = int(random.integers(34, 80)), int(random.integers(150, 380))
        d.rectangle((x, h - tall, x + wide, h), fill="#0d1026")
        for a in range(x + 7, x + wide - 8, 12):
            for b in range(h - tall + 10, h - 8, 17):
                if random.random() < 0.42:
                    d.rectangle((a, b, a + 5, b + 8), fill="#ffd27a")
        x += wide + 3
    for k in range(9):  # a string of lamps
        a, b = 40 + 65 * k, 352 + int(46 * math.sin(math.pi * k / 8))
        d.ellipse((a - 11, b - 11, a + 11, b + 11), fill="#ffe9a8")
        if k:
            d.line((a - 65, 352 + int(46 * math.sin(math.pi * (k - 1) / 8)), a, b), fill="#e9e2c8", width=2)
    font = things.drawn.font
    for words, size, y in (("NIGHT", 150, 40), ("MARKET", 118, 185)):
        box = d.textbbox((0, 0), words, font=font(size))
        d.text(((w - box[2]) / 2, y - box[1] * 0.4), words, font=font(size), fill="#fff3d6")
    box = d.textbbox((0, 0), "PIER 9  •  FRIDAYS TILL LATE", font=font(30))
    d.text(((w - box[2]) / 2, 432), "PIER 9  •  FRIDAYS TILL LATE", font=font(30), fill="#fff3d6")
    PICTURES.mkdir(parents=True, exist_ok=True)
    path = PICTURES / "Poster_color.jpg"
    image.save(path, quality=88)
    return path


def sheet(kit, corners, slot, **more):
    """One flat face through four corners in the order seen from its front, its picture upright."""
    bm = bmesh.new()
    layer = bm.loops.layers.uv.new("UVMap")
    f = bm.faces.new([bm.verts.new(c) for c in corners])
    for l, uv in zip(f.loops, ((0, 0), (1, 0), (1, 1), (0, 1))):
        l[layer].uv = uv
    street._add_open(kit, bm, slot, uv="keep", **more)


def shelter(name, whole):
    """310 long, 125 deep, 242 high: the last post in the street stands behind it, so its boxes stay as they are."""
    kit = Kit(name, seed=21)
    look(kit, "Zinc", "Dark", "Wood", "White", "Lamp", "LampOff")
    picture = {"color": poster()}
    kit.own("Poster", picture, roughness=0.3, metallic=0.0, tint=(0.42, 0.42, 0.45))
    kit.own("Screen", {**picture, "glow": PICTURES / "Poster_color.jpg"}, roughness=0.25, metallic=0.0, glow=(1.1, 1.1, 1.1))
    kit.plain("Glass", "#a8bcb8", 0.05)
    random = np.random.default_rng(3)
    for x in (-147, 0, 147):  # posts behind, from each an arm that carries the roof
        kit.box((x - 3, -2, 0), (x + 3, 4, 232), "Zinc", bevel=0.7)
        kit.box((x - 7, -5, 0), (x + 7, 9, 1.4), "Zinc", bevel=0.3)
        kit.profile([(3, 206), (3, 214), (118, 237), (118, 233)], x - 2.2, x + 2.2, "Zinc", axis="x", bevel=0.4)
    kit.box((-155, 118, 232), (155, 125, 242), "Dark", bevel=0.7)
    kit.box((-155, -5, 233), (155, 1, 242), "Dark", bevel=0.7)
    for x in (-153.5, 153.5):
        kit.box((x - 1.5, 1, 233), (x + 1.5, 118, 242), "Dark", bevel=0.4)
    kit.box((-152, 1, 237), (152, 118, 239), "Zinc", bevel=0.2)
    for z in (26, 206):
        kit.box((-144, -1, z), (144, 3, z + 5), "Zinc", bevel=0.5)
    for a, b in ((-144, -3.2), (3.2, 144)):
        if whole:
            kit.box((a, 0.4, 31), (b, 1.6, 206), "Glass", bevel=0.1, node="Windows")
        else:  # teeth of glass are left in the frame
            for low, side in ((31, 1), (206, -1)):
                bm = bmesh.new()
                rim, tips, n = [], [], 26
                for k in range(n + 1):
                    x = a + (b - a) * k / n
                    rim.append(bm.verts.new((x, 1, low)))
                    tips.append(bm.verts.new((x, 1, low + side * abs(random.normal(0, 8 + 16 * abs(2 * k / n - 1) ** 3)))))
                for k in range(n):
                    bm.faces.new((rim[k], rim[k + 1], tips[k + 1], tips[k]))
                street._facing(bm, (0, 1, 0))
                street._add_open(kit, bm, "Glass")
    # The light box at the left end as seen from the road, a picture on each side.
    for z in (20, 206):
        kit.box((-154, 4, z), (-140, 118, z + 14), "Dark", bevel=1.0)
    for y in (4, 110):
        kit.box((-154, y, 0), (-140, y + 8, 232), "Dark", bevel=1.0)
    kit.box((-149, 11, 33), (-145, 111, 207), "Dark", bevel=0.2)
    for slot, out, node in (("Poster", 0.2, ""), *([("Screen", 0.5, "Lamps")] if whole else [])):
        # Seen from +x the road is at the left hand, from -x at the right one.
        sheet(kit, [(-145 + out, 110, 34), (-145 + out, 12, 34), (-145 + out, 12, 206), (-145 + out, 110, 206)], slot, node=node)
        sheet(kit, [(-149 - out, 12, 34), (-149 - out, 110, 34), (-149 - out, 110, 206), (-149 - out, 12, 206)], slot, node=node)
    lamp = kit.box((-60, 50, 228.6), (60, 60, 231.6), "LampOff", bevel=0.8)
    if whole:
        things.glowing(kit, [lamp])
    kit.box((-64, 48, 231), (64, 62, 237), "Zinc", bevel=0.6)
    for k in range(4):  # the bench
        kit.box((-90, 14.2 + 8.6 * k, 43), (125, 21.8 + 8.6 * k, 47), "Wood", bevel=0.6, grain="x", shift="random")
    for x in (-67.5, 17, 102.5):
        kit.box((x - 2.5, 14, 0), (x + 2.5, 20, 43), "Dark", bevel=0.5)
        kit.box((x - 2.5, 14, 39), (x + 2.5, 47, 43), "Dark", bevel=0.5)
        kit.box((x - 7, 10, 0), (x + 7, 26, 1.2), "Dark", bevel=0.2)
        kit.pipe([(x, 15, 47), (x, 15, 62), (x, 20, 66), (x, 42, 66), (x, 46, 62), (x, 46, 47)], 1.4, "Zinc", sides=8)
    court.letters(kit, "ALDER ST  –  CEDAR AV", 5.6, (-60, 124.9, 234.3), "White", 0.25)
    court.letters(kit, "M9", 7.2, (132, 124.9, 233.5), "White", 0.25)
    boxes = [([-155, -5, 232], [155, 125, 242], "Steel"), *[([x - 3, -2, 0], [x + 3, 4, 232], "Steel") for x in (-147, 0, 147)],
             ([-147, -1, 26], [147, 3, 31], "Steel"), ([-147, -1, 206], [147, 3, 211], "Steel"),
             ([-154, 4, 20], [-140, 118, 34], "Steel"), ([-154, 4, 206], [-140, 118, 220], "Steel"), ([-154, 110, 0], [-140, 118, 232], "Steel"), ([-154, 4, 20], [-140, 12, 220], "Steel"),
             ([-90, 14, 42], [125, 48, 47], "Wood"), ([-70, 20, 0], [-65, 42, 42], "Steel"), ([100, 20, 0], [105, 42, 42], "Steel")]
    boxes += [([-144, 0, 31], [147, 2, 206], "Glass"), ([-149, 12, 34], [-145, 110, 206], "Light"), ([-60, 48, 226], [60, 76, 231], "Light")] if whole else [([-149, 12, 34], [-145, 110, 206], "White")]
    given = dict(boxes=[[lo, hi] for lo, hi, _ in boxes])
    if whole:
        return finish(kit, "Bus shelter", lens=(-60, 60, 130), extra={"stuff": [m for *_, m in boxes]}, **given)
    for _ in range(90):  # the rest lies below
        x, y, size = random.uniform(-140, 140), max(random.normal(5, 26), -45), random.uniform(1.5, 8)
        a = random.uniform(0, 6.28)
        bm = bmesh.new()
        bm.faces.new([bm.verts.new((x + size * random.uniform(0.4, 1) * math.cos(a + q), y + size * random.uniform(0.4, 1) * math.sin(a + q), 0.4 + random.uniform(0, 0.5))) for q in (0, 1.6, 3.0, 4.6)])
        street._facing(bm, (0, 0, 1))
        street._add_open(kit, bm, "Glass")
    finish(kit, "Bus shelter, broken", extra={"lit": False, "stuff": [m for *_, m in boxes]}, **given)


@maker
def BusShelter():
    shelter("BusShelter", True)


@maker
def BusShelterBroken():
    shelter("BusShelterBroken", False)


# ---------------------------------------------------------------- barriers

JERSEY = [(30.5, 0), (30.5, 7.6), (12.7, 33), (7.6, 81)]


@maker
def BarrierJersey():
    """The concrete barrier of every American road, 3 m long."""
    kit = Kit("BarrierJersey", seed=31)
    look(kit, "Concrete", "Dark")
    outline = [*JERSEY, *[(-a, b) for a, b in JERSEY[::-1]]]
    notch = [(30.5, 6), (30.5, 7.6), (12.7, 33), (7.6, 81), (-7.6, 81), (-12.7, 33), (-30.5, 7.6), (-30.5, 6)]
    for a, b, shape in ((-150, -86, outline), (-86, -58, notch), (-58, 58, outline), (58, 86, notch), (86, 150, outline)):
        kit.profile(shape, a, b, "Concrete", axis="x", bevel=0)
    for s in (-1, 1):
        for z in (22, 58):
            kit.pipe([(s * 149, -4, z), (s * 155, -4, z), (s * 158, 0, z), (s * 155, 4, z), (s * 149, 4, z)], 0.9, "Dark", sides=8)
    finish(kit, "Concrete road barrier", boxes=[[[-150, -30, 0], [150, 30, 10]], [[-150, -20, 10], [150, 20, 33]], [[-150, -10, 33], [150, 10, 81]]])


@maker
def BarrierPolice():
    """A wooden horse, blue, as the police put them across a street."""
    kit = Kit("BarrierPolice", seed=32)
    look(kit, "Blue", "White", "Wood", "Dark")
    kit.box((-122, -2.2, 82), (122, 2.2, 104), "Blue", bevel=0.4, grain="x", shift="random")
    for x in (-88, 88):
        for s in (-1, 1):
            kit.box((x - 4.5, s * 4.4 - 2, 0), (x + 4.5, s * 4.4 + 2, 101), "Blue", bevel=0.3, turn=("x", s * 14, (x, s * 4.4, 101)))
        kit.box((x - 2, -17, 32), (x + 2, 17, 40), "Blue", bevel=0.3)
        things.bolts(kit, [(x, 2.2, 93)], "Dark", 1.2, 5.2, axis=(0, 1, 0))
    court.letters(kit, "POLICE LINE", 10.5, (0, 2.15, 88), "White", 0.14)
    before = {id(o) for parts in kit.parts.values() for o in parts}
    court.letters(kit, "POLICE LINE", 10.5, (0, 2.15, 88), "White", 0.14)
    for parts in kit.parts.values():
        for o in parts:
            if id(o) not in before:
                mirror_text(o)
    finish(kit, "Police barrier of wood", boxes=[[[-122, -3, 82], [122, 3, 104]], [[-93, -26, 0], [-83, 26, 60]], [[83, -26, 0], [93, 26, 60]]])


@maker
def BarrierSteel():
    """The steel fence that keeps crowds back."""
    kit = Kit("BarrierSteel", seed=33)
    look(kit, "Zinc", "Dark")
    r, path = 9, []
    for cx, cz, first in ((106, 99, 0), (-106, 99, 90), (-106, 26, 180), (106, 26, 270)):
        for k in range(5):
            a = math.radians(first + 22.5 * k)
            path.append((cx + r * math.cos(a), 0, cz + r * math.sin(a)))
    kit.pipe([*path, path[0], path[1]], 1.9, "Zinc", sides=10)
    for k in range(17):
        x = -104 + 13 * k
        kit.rod((x, 0, 18), (x, 0, 107), 0.7, "Zinc", sides=8, bevel=0)
    for x in (-78, 78):
        kit.box((x - 3, -30, 0), (x + 3, 30, 1), "Zinc", bevel=0.2)
        kit.rod((x, 0, 1), (x, 0, 18), 1.9, "Zinc", sides=10)
    for z in (38, 86):
        kit.pipe([(114, 0, z + 5), (119, 0, z + 5), (120, 0, z), (120, 0, z - 6)], 0.8, "Zinc", sides=6)
        kit.pipe([(-114, 0, z), (-119, -2.5, z), (-122, 0, z), (-119, 2.5, z), (-114, 0, z)], 0.8, "Zinc", sides=6)
    finish(kit, "Steel crowd barrier", boxes=[[[-116, -3, 0], [116, 3, 60]]], extra={"stuff": ["Fabric"]})  # one sees and shoots through


def bands(kit, outline, cuts, slots, sides=32):
    """A turned shape in rings of different colours. `outline` is (radius, height) from below."""
    heights = [h for _, h in outline]
    radius = lambda z: float(np.interp(z, heights, [r for r, _ in outline]))  # noqa: E731
    for (a, b), slot in zip(zip(cuts, cuts[1:]), slots):
        rows = [(radius(a), a), *[(r, h) for r, h in outline if a < h < b], (radius(b), b)]
        kit.lathe((0, 0, 0), rows, slot, sides=sides)


@maker
def Barrel():
    kit = Kit("Barrel", seed=34)
    look(kit, "Orange", "White", "Black")
    kit.lathe((0, 0, 0), [(0, 0), (37, 0), (37, 4), (33, 7), (29, 7.5)], "Black", sides=32)
    bands(kit, [(28.6, 6), (28.6, 24), (27.2, 25), (27.2, 43), (25.6, 44), (25.6, 62), (24.2, 63), (24.2, 81), (22.6, 82), (22.6, 95)], [6, 26, 42, 45, 61, 64, 80, 83, 95],
          ["Orange", "White", "Orange", "White", "Orange", "White", "Orange", "Orange"])
    kit.lathe((0, 0, 95), [(22.6, 0), (20.5, 2), (0, 2.6)], "Orange", sides=32)
    kit.box((-9, -1.6, 97), (9, 1.6, 103), "Orange", bevel=1.2)
    finish(kit, "Orange traffic barrel", boxes=[[[-24, -24, 0], [24, 24, 97]]])


@maker
def Cone():
    kit = Kit("Cone", seed=35)
    look(kit, "Orange", "White", "Black")
    kit.box((-18.5, -18.5, 0), (18.5, 18.5, 3), "Black", bevel=1.2)
    bands(kit, [(13.6, 3), (12.4, 6), (3.2, 71)], [3, 34, 42, 47, 57, 71], ["Orange", "White", "Orange", "White", "Orange"], sides=24)
    kit.lathe((0, 0, 71), [(3.2, 0), (2.4, 0.4), (0, 0.4)], "Black", sides=24)
    finish(kit, "Traffic cone", solid=False)


def chain_picture():
    """Chain link: a diamond of wire that repeats every 5 cm."""
    n, cells = 512, 4
    color, mask = Image.new("RGB", (n, n), "#9aa0a2"), Image.new("L", (n * 2, n * 2), 0)
    d = ImageDraw.Draw(mask)
    step = n * 2 // cells
    for k in range(-cells, cells * 2 + 1):
        d.line((k * step, 0, k * step + n * 2, n * 2), fill=255, width=17)
        d.line((k * step, 0, k * step - n * 2, n * 2), fill=255, width=17)
    PICTURES.mkdir(parents=True, exist_ok=True)
    color.save(PICTURES / "Chain_color.jpg", quality=85)
    mask.resize((n, n), Image.LANCZOS).save(PICTURES / "Chain_mask.jpg", quality=90)
    return {"color": PICTURES / "Chain_color.jpg", "mask": PICTURES / "Chain_mask.jpg"}


@maker
def FenceChain():
    """A panel of a building site's fence, 3 m long, on two concrete feet. Half of it is covered with a sheet."""
    kit = Kit("FenceChain", seed=36)
    look(kit, "Zinc", "Concrete", "Dark", "Green")
    kit.own("Chain", chain_picture(), roughness=0.4, metallic=0.9)
    for x in (-148, 0, 148):
        kit.rod((x, 0, 12), (x, 0, 200), 2.1, "Zinc", sides=12)
        kit.lathe((x, 0, 200), [(2.4, -3), (2.4, 0), (0, 1.6)], "Zinc", sides=12)
    for z in (22, 194):
        kit.rod((-148, 0, z), (148, 0, z), 1.7, "Zinc", sides=10)
    sheet(kit, [(-148, 1.2, 22), (148, 1.2, 22), (148, 1.2, 194), (-148, 1.2, 194)], "Chain")
    chain = kit.parts[""][-1]
    for l in chain.data.uv_layers[0].data:  # 4 cells of 5 cm in one picture
        l.uv = (l.uv[0] * 296 / 20, l.uv[1] * 172 / 20)
    kit.plain("Sheet", "#1d4d38", 0.8)
    rows = [[(-147 + 146 * i / 16, 2.6 + 1.6 * math.sin(i * 1.1 + j * 0.5) * (1 - j / 14) + (3 * (1 - j / 14) ** 2 if i > 11 else 0), 26 + 162 * j / 14 + (22 * (1 - j / 14) ** 3 * max(i - 11, 0) / 5)) for i in range(17)] for j in range(15)]
    for side in (1, -1):
        bm = bmesh.new()
        v = [[bm.verts.new((p[0], p[1] + 0.12 * side, p[2])) for p in row] for row in rows]
        for a, b in zip(v, v[1:]):
            for i in range(16):
                bm.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
        street._facing(bm, (0, side, 0))
        street._add_open(kit, bm, "Sheet")
    for x in (-148, 148):
        kit.box((x - 12, -34, 0), (x + 12, 34, 14), "Concrete", bevel=1.4, shift="random")
    finish(kit, "Chain link fence of a building site", boxes=[[[-160, -34, 0], [-136, 34, 14]], [[136, -34, 0], [160, 34, 14]], [[-150, -3, 14], [0, 4, 200]], [[0, -3, 14], [150, 4, 60]]], extra={"stuff": ["Concrete", "Concrete", "Fabric", "Fabric"]})


# ---------------------------------------------------------------- the food cart

@maker
def FoodCart():
    """Hot dogs at the corner. Nobody is left to sell them, the umbrella is still open."""
    kit = Kit("FoodCart", seed=41)
    look(kit, "Zinc", "Steel", "Dark", "Black", "Red", "Yellow", "White", "Blue", "Orange")
    kit.box((-92, -38, 34), (92, 38, 96), "Zinc", bevel=1.6)
    kit.box((-97, -42, 96), (97, 42, 100), "Zinc", bevel=1.0)
    for x in (-60, 0, 60):  # doors
        kit.box((x - 26, 37.6, 42), (x + 26, 39, 88), "Steel", bevel=0.6)
        kit.box((x + 15, 39, 62), (x + 18, 41.4, 74), "Dark", bevel=0.5)
    for s in (-1, 1):
        kit.lathe((-42, 44 * s, 29), [(0, -3), (24, -3), (29, -2.4), (29, 2.4), (24, 3), (0, 3)], "Black", sides=32, axis="y")
        kit.lathe((-42, 44 * s, 29), [(0, -3.6), (17, -3.4), (17, 3.4), (0, 3.6)], "Zinc", sides=24, axis="y")
        kit.box((60 - 3, 30 * s - 3, 12), (60 + 3, 30 * s + 3, 36), "Dark", bevel=0.5)
        kit.lathe((60, 30 * s, 9), [(0, -2), (9, -2), (9, 2), (0, 2)], "Black", sides=20, axis="y")
    kit.pipe([(92, -30, 88), (118, -30, 92), (118, 30, 92), (92, 30, 88)], 1.8, "Zinc", sides=10)
    for x, w in ((-62, 26), (-6, 26)):  # lids over the steam table
        kit.box((x - w, -26, 100), (x + w, 26, 106), "Zinc", bevel=1.4)
        kit.lathe((x, 0, 106), [(2.4, 0), (3.2, 2.6), (0, 3.4)], "Dark", sides=14)
    for k, (slot, x) in enumerate((("Red", 34), ("Yellow", 42), ("Red", 50), ("White", 58))):  # sauces
        kit.lathe((x, 24, 100), [(3.1, 0), (3.1, 15), (1.2, 18), (0.6, 23), (0, 23.2)], slot, sides=14)
    for k in range(6):  # tins and bottles on the shelf
        kit.lathe((66 + (k % 3) * 8, -22 + (k // 3) * 9, 100), [(3.2, 0), (3.2, 12), (0, 12.2)], ("Red", "Blue", "Orange")[k % 3], sides=14)
    kit.box((-93, 38.4, 20), (93, 39.6, 33), "Blue", bevel=0.3)
    court.letters(kit, "HOT DOGS   PRETZELS   COLD DRINKS", 7.2, (0, 39.5, 23), "Yellow", 0.2)
    # The umbrella: eight panels in two colours.
    kit.rod((-34, -30, 96), (-34, -30, 252), 1.9, "Zinc", sides=12)
    n, r = 8, 118.0
    for k in range(n):
        slot = "Yellow" if k % 2 else "Blue"
        for lift in (0.0, -0.5):
            rows = []
            for i in range(7):
                t = i / 6
                row = []
                for j in range(5):
                    a = math.tau * (k + j / 4) / n
                    between = math.sin(math.pi * j / 4) ** 0.8
                    q = r * t * (1 - 0.055 * between * t)
                    row.append((-34 + q * math.cos(a), -30 + q * math.sin(a), 250 - 40 * t ** 1.25 - 6 * between * t * t + lift))
                rows.append(row)
            rows.append([(-34 + (p[0] + 34) * 1.004, -30 + (p[1] + 30) * 1.004, p[2] - 12) for p in rows[-1]])
            o = kit.grid(rows, slot)
            out = sum((p.normal.z for p in o.data.polygons))
            if (out > 0) == bool(lift):
                o.data.flip_normals()
    finish(kit, "Food cart with an umbrella", boxes=[[[-97, -48, 0], [97, 48, 100]], [[-36, -32, 100], [-32, -28, 250]]])


if __name__ == "__main__":
    for name in sys.argv[1:] or MAKERS:
        MAKERS[name]()
