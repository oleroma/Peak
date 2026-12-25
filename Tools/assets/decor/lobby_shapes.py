"""What the hall at the foot of Alder is fitted with, the L-shaped tower of 1967: bronze, green marble, granite, opal glass. Modelled by
ourselves for the set `lobby`.

Centimetres, z up, y towards whoever looks at the thing. The storey is 335 high up to the slab, which is 25 thick; the entrance runs
through two storeys, so some pieces begin at z = -25 and cover the edge of the floor between them.
"""
import math
import pathlib
import random

import bmesh
import bpy
from PIL import Image, ImageDraw, ImageOps

import work_shapes as work
from props_lib import Look, Shape, V
from props_shapes import BLACK, RUBBER
from work_shapes import GAP, art, done, drawing, font, slab

TOP = 335.0
SLAB = 25.0

# ---------------------------------------------------------------- materials


def bronze(rough=0.3, tone="#a5845c", **more):
    """Brushed and oiled, as it was left in 1967. Light where many hands go."""
    return work.stainless(rough, tone, **{"dirt": 0.3, "smudge": 0.12, "scratch": 0.2, "vary": 0.05, **more})


def dark_bronze(rough=0.36, **more):
    return bronze(rough, "#6f573d", **more)


def verde(**more):
    """Green marble with light veins."""
    veins = ImageOps.autocontrast(ImageOps.invert(work.marble_picture(8).convert("L")), cutoff=1)
    return Look("#ffffff", 0.14, picture=art("verde", ImageOps.colorize(veins, "#0f1c16", "#93a898", "#20382c", midpoint=105)), picture_cm=170, vary=0.03, dirt=0.22, smudge=0.1, **more)


def cream(**more):
    return Look("#efe6d6", 0.24, picture=art("marble", work.marble_picture()), picture_cm=150, vary=0.015, smudge=0.12, dirt=0.18, **more)


def granite(**more):
    """Polished, almost black, with lighter grains."""
    return Look("#2a2827", 0.2, **{"speckle": ("#7d756c", 0.35, 0.4), "vary": 0.12, "dirt": 0.35, "smudge": 0.14, **more})


OPAL = Look("#b9b5a8", 0.4, vary=0.04, dirt=0.35, smudge=0.15)
PANEL = Look("#17140f", 0.42, 0.5, vary=0.06, dirt=0.3, smudge=0.1)


def letters(s, words, high, at, thick, material, spacing=1.0, node=""):
    """Raised letters; `at` is the middle of their foot."""
    data = bpy.data.curves.new("words", "FONT")
    data.body, data.size, data.align_x, data.resolution_u, data.space_character = words, 1.0, "CENTER", 3, spacing
    face = pathlib.Path("/usr/share/fonts/opentype/inter/Inter-Medium.otf")
    if face.exists():
        data.font = bpy.data.fonts.load(str(face), check_existing=True)
    o = bpy.data.objects.new("words", data)
    bpy.context.scene.collection.objects.link(o)
    bpy.context.view_layer.update()
    flat = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(o)
    bm = bmesh.new()
    bm.from_mesh(flat)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    size = high / max(v.co.y for v in bm.verts)
    for v in bm.verts:
        v.co = V((at[0] + v.co.x * size, at[1], at[2] + v.co.y * size))
    raised = bmesh.ops.extrude_face_region(bm, geom=list(bm.faces))
    bmesh.ops.translate(bm, vec=(0, thick, 0), verts=[g for g in raised["geom"] if isinstance(g, bmesh.types.BMVert)])
    s.add(bm, material, node=node, smooth=False)


# ---------------------------------------------------------------- lifts


def _dial():
    """The floors around a round glass, the needle on the lobby."""
    i, d = drawing(384, 384, "#14110d")
    for r, tone in ((376, "#c9b68e"), (366, "#14110d"), (212, "#8d7a57"), (206, "#14110d")):
        d.ellipse((384 - r, 384 - r, 384 + r, 384 + r), fill=tone)
    floors = ["L", *map(str, range(2, 23, 2))]
    for n, name in enumerate(floors):
        a = math.radians(135 + 270 * n / (len(floors) - 1))
        d.text((384 + 290 * math.cos(a), 384 + 290 * math.sin(a)), name, font=font(72 if n else 92, "SemiBold"), fill="#ffd89a" if not n else "#cfc3a8", anchor="mm")
    a = math.radians(135)
    x, y = math.cos(a), math.sin(a)
    d.polygon([(384 + 196 * x, 384 + 196 * y), (384 - 10 * y, 384 + 10 * x), (384 + 10 * y, 384 - 10 * x)], fill="#e0a24a")
    d.ellipse((358, 358, 410, 410), fill="#b69a68")
    return done(i)


def _over(s, looks):
    """What goes over the frame of a lift up to the ceiling, with the round glass that shows where the car is."""
    s.box((-67, 0, 227.3), (67, 3.0, TOP - 1), "steelx", 0.2, grain="x")
    for x0 in (-67, 64.2):
        s.box((x0, 0, 227.3), (x0 + 2.8, 5.2, TOP - 0.4), "steel", 0.25)
    s.box((-67, 0, TOP - 3.4), (67, 5.2, TOP - 0.4), "steelx", 0.25, grain="x")
    s.lathe((0, 3.0, 281), [(20.4, 0), (20.4, 1.7), (19.6, 2.4), (17.8, 2.4), (17.4, 1.0)], "steel", 56, "y")
    s.lathe((0, 3.0, 281), [(0, 0.4), (17.6, 0.4), (17.6, 1.0), (0, 1.0)], "dial", 40, "y", fit=(0, -17.6, 17.6, 2, 263.4, 298.6))
    looks["dial"] = Look("#ffffff", 0.12, picture=art("dial", _dial()), smudge=0.15, dirt=0.1, vary=0.01)


def _in_bronze(made):
    s, looks, size = made
    _over(s, looks)
    light = bronze(0.27, "#d0ab78", dirt=0.25)
    looks.update(steel=light, steelx=light, sill=Look("#8a7350", 0.42, 0.95, scratch=0.8, dirt=0.6, brushed="x"))
    if "kick" in looks:
        looks["kick"] = Look("#8b7049", 0.4, 1.0, brushed="x", scratch=1.0, dirt=0.45, vary=0.08)
    return s, looks, size


def lift_shut(tex):
    return _in_bronze(work.lift_shut(tex))


def lift_open(tex):
    """The car waits at the floor, its light on. As deep as LiftDoorsOpen: 144 behind the wall."""
    return _in_bronze(work.lift_open(tex))


def lift_jammed(tex):
    return _in_bronze(work.lift_jammed(tex))


# ---------------------------------------------------------------- reception


DESK = (-190, 190, 118)  # its ends, and where the short side behind it begins


def desk(tex):
    """Green marble between edges of bronze, a counter 115 high for visitors at +y, behind it a table 74 high. On the right it turns
    back, so that whoever sits there has a corner of marble around them."""
    s = Shape(701)
    x0, x1, turn = DESK
    # The front: slabs with bronze joints, on a dark plinth, below the overhanging top.
    s.box((x0 + 4, -13, 0), (x1 - 4, -6, 9), "dark", 0.1)
    for k in range(4):
        a = x0 + k * 95.0
        s.box((a + (0 if not k else 0.9), -12, 9), (a + (95 if k == 3 else 94.1), -3, 104), "marble", 0.25, 2, grain="x" if k % 2 else "z")
        if k:
            s.box((a - 1.0, -11, 9), (a + 1.0, -2.2, 104), "bronze", 0.2)
    s.box((x0, -12, 8.0), (x1, -2.6, 9.4), "bronzex", 0.15, grain="x")
    s.box((x0 + 1, -14, 104), (x1 - 1, -5.5, 109), "dark", 0.1)
    s.box((x0 + 2, -5.4, 105.4), (x1 - 2, -4.6, 107.8), "x", 0, node="Glow", skip="-y")
    s.box((x0 - 1, -54, 109), (x1 + 1, 0, 115), "cream", 0.5, 3, grain="x")
    s.box((x0 - 1.2, -54.2, 108.2), (x1 + 1.2, 0.2, 109.4), "bronzex", 0.2, grain="x")
    # The left end, and the short side on the right.
    s.box((x0, -100, 9), (x0 + 8, -12, 108.2), "marble", 0.3, 2)
    s.box((x0 + 1, -98, 0), (x0 + 7, -13, 9), "dark", 0.1)
    s.box((x1 - 9, -185, 9), (x1, -12, 104), "marble", 0.3, 2, grain="y")
    s.box((x1 - 9, -184, 0), (x1 - 3, -13, 9), "dark", 0.1)
    s.box((turn + 1, -184, 0), (x1 - 9, -177, 104), "marble", 0.3, 2)
    s.box((turn, -186, 109), (x1 + 1, -54, 115), "cream", 0.5, 3, grain="y")
    s.box((turn - 0.2, -186.2, 108.2), (x1 + 1.2, -54, 109.4), "bronze", 0.2, grain="y")
    s.box((turn + 1, -177, 4), (turn + 4, -54, 108.2), "wood", 0.2, grain="z")
    # Behind: walnut, a shelf below the counter, the table on two cupboards.
    s.box((x0 + 8, -15, 4), (x1 - 9, -12.2, 108.2), "wood", 0.1, grain="z")
    s.box((x0 + 8, -52, 92), (turn, -15, 94), "wood", 0.15, grain="x")
    s.box((x0 + 8, -104, 71), (turn + 1, -15, 74), "table", 0.35, 2, grain="x")
    s.box((x0 + 8, -104.6, 70.6), (turn + 1, -103.8, 74.1), "bronzex", 0.1, grain="x")
    for a in (x0 + 10, turn - 52):
        s.box((a, -98, 3), (a + 50, -16, 71), "wood", 0.2, grain="z")
        s.box((a + 1.5, -96, 0), (a + 48.5, -18, 3), "dark", 0)
        z = 4.0
        for high in (28.4, 17.8, 17.8):
            s.box((a + 0.6, -100, z), (a + 49.4, -98, z + high), "wood", 0.15, grain="x")
            s.box((a + 17, -101.2, z + high - 4), (a + 33, -99.8, z + high - 2.8), "bronzex", 0.15, grain="x")
            z += high + 0.6
    looks = {"marble": verde(), "cream": cream(), "bronze": bronze(), "bronzex": bronze(), "dark": Look("#0e0d0c", 0.6),
             "wood": work.wood({"walnut": work.faded(tex["walnut"], 0.9, (118, 88, 64), 0.7)}, "walnut", rough=0.4, wear=0.08, dirt=0.35),
             "table": work.wood(tex, "walnut", tone="#c0a894", rough=0.36, scratch=0.3), "x": BLACK}
    return s, looks, (2048, 2048)


def clocks(tex):
    """Three clocks on a rail of bronze, stopped at the same moment."""
    s = Shape(702)
    s.box((-128, 0, -5), (128, 2.0, 5), "bronzex", 0.3, grain="x")
    looks = {"bronze": bronze(), "bronzex": bronze(), "glass": Look("#ffffff", 0.1)}
    for n, (name, hour) in enumerate((("NEW YORK", 9), ("LONDON", 2), ("TOKYO", 11))):
        x = (n - 1) * 88.0
        s.lathe((x, 0, 6), [(27, 0), (27, 4.4), (26, 5.6), (24.6, 5.6), (24.2, 3.6)], "bronze", 56, "y")
        i, d = drawing(320, 320, "#d9d2c0")
        for k in range(60):
            a = 2 * math.pi * k / 60
            r = 262 if k % 5 == 0 else 286
            d.line((320 + r * math.sin(a), 320 - r * math.cos(a), 320 + 300 * math.sin(a), 320 - 300 * math.cos(a)), fill="#1c1916", width=12 if k % 5 == 0 else 4)
        minute = 47
        for turn, long, wide in ((2 * math.pi * (hour + minute / 60) / 12, 170, 24), (2 * math.pi * minute / 60, 262, 15)):
            u, v = math.sin(turn), -math.cos(turn)
            d.line((320 - 46 * u, 320 - 46 * v, 320 + long * u, 320 + long * v), fill="#1c1916", width=wide)
        d.ellipse((302, 302, 338, 338), fill="#1c1916")
        looks[f"face{n}"] = Look("#ffffff", 0.12, picture=art(f"clock{n}", done(i)), vary=0.01, dirt=0.12, smudge=0.12)
        s.lathe((x, 0, 6), [(0, 3.0), (24.4, 3.0), (24.4, 3.6), (0, 3.6)], f"face{n}", 48, "y", fit=(0, x - 24.4, x + 24.4, 2, 6 - 24.4, 6 + 24.4))
        letters(s, name, 5.4, (x, 0.2, -34), 1.4, "bronze", 1.12)
    del looks["glass"]
    return s, looks, (1024, 1024)


def name_letters(tex):
    s = Shape(703)
    letters(s, "ONE ALDER COURT", 19, (0, 0.2, 0), 3.2, "bronze", 1.1)
    return s, {"bronze": bronze(0.26, "#c09c6c", scratch=0.1)}, (512, 512)


FIRMS = [("L", "Reception   Mail room   Court Café"), ("2", "Halloran Freight"), ("3", "Quill & Marrow, Attorneys"), ("4", "Fifth Ward Dental"), ("5", "Ostrander Maps"), ("6", "Parking"),
         ("7", "Bridge to the Steps"), ("8", "Lindgren Marine Insurance"), ("9", "Nightjar Records"), ("10", "Pell & Daughters, Tailors"), ("11", "Water Street Savings"), ("12-19", "Residents"), ("20", "Observatory Club"), ("21", "Plant room")]


def directory(tex):
    """Grooved black felt behind glass in a frame of bronze, white letters pressed into it. Some fell out."""
    s = Shape(704)
    w, h = 150.0, 190.0
    for lo, hi, grain in (((-w / 2, 0, -h / 2), (-w / 2 + 5, 6, h / 2), "z"), ((w / 2 - 5, 0, -h / 2), (w / 2, 6, h / 2), "z")):
        s.box(lo, hi, "bronze", 0.4, 2, grain=grain)
    for z in (-h / 2, h / 2 - 5):
        s.box((-w / 2 + 5, 0, z), (w / 2 - 5, 6, z + 5), "bronzex", 0.4, 2, grain="x")
    a, b = w / 2 - 5, h / 2 - 5
    s.box((-a, 0.2, -b), (a, 2.4, b), "felt", 0, skip="-y", fit=(0, -a, a, 2, -b, b))
    i, d = drawing(700, 900, "#0d0d0e")
    for y in range(0, 1800, 11):
        d.line((0, y, 1400, y), fill="#050505", width=4)
    r = random.Random(4)
    pen = lambda x, y, text, size, anchor="lm": [d.text((x, y), text, font=font(size, "Medium"), fill="#e9e6dc", anchor=anchor)]
    pen(700, 120, "ONE ALDER COURT", 104, "mm")
    pen(700, 226, "DIRECTORY", 58, "mm")
    y = 350
    for floor, firm in FIRMS:
        pen(250, y, floor, 58, "rm")
        shown = "".join(c if c == " " or r.random() > 0.035 else "  " for c in firm.upper())
        pen(310, y, shown, 50)
        y += 98
    return s, {"bronze": bronze(), "bronzex": bronze(), "felt": Look("#ffffff", 0.6, picture=art("felt", done(i)), vary=0.02, dirt=0.15, smudge=0.05)}, (1024, 1024)


# ---------------------------------------------------------------- columns, bars, the gallery


def _column(z0, z1, foot):
    s = Shape(705)
    h, n = 27.4, 2.0
    outline = [(-h + n, -h), (h - n, -h), (h - n, -h + n), (h, -h + n), (h, h - n), (h - n, h - n), (h - n, h), (-h + n, h), (-h + n, h - n), (-h, h - n), (-h, -h + n), (-h + n, -h + n)]
    core = [(-26, -26), (26, -26), (26, 26), (-26, 26)]
    s.profile(core, z0, z1, "dark", "z", 0)
    seams = [z0 + (15 if foot else 0), *(z for z in (108.0, 218.0) if z > z0 + 20), z1]
    if foot:
        s.box((-27.8, -27.8, z0), (27.8, 27.8, z0 + 14.4), "stone", 0.4, 2)
    for a, b in zip(seams, seams[1:]):
        s.profile(outline, a + 0.35, b - 0.35, "bronze", "z", 0.18)
    return s, {"bronze": bronze(0.33, "#8e7050", scratch=0.35, dirt=0.4), "dark": GAP, "stone": granite()}, (1024, 2048)


def column(tex):
    return _column(0, TOP, True)


def column_high(tex):
    """The same one storey up, from the lower edge of the floor on."""
    return _column(-SLAB, TOP, False)


def bar(tex):
    """One metre of polished bar, to be made as long as it has to be: hundreds of them are the city on the wall of the hall."""
    s = Shape(706)
    s.box((-3, 0, 0), (3, 10, 100), "bronze", 0.35, 2, skip="-y")
    return s, {"bronze": bronze(0.24, "#c7a172", scratch=0.12, dirt=0.2)}, (128, 1024)


SCREEN = [-200 + 22.5 + k * 44.4 for k in range(9)]


def screen(tex):
    """The edge of the gallery over the entrance, seen from the hall: bronze over the edge of the floor, then bars up to the ceiling
    with a rail between them. One can look and shoot through it, but not climb."""
    s = Shape(707)
    s.box((-200, 0, -SLAB - 1.5), (200, 2.6, 3), "bronzex", 0.25, 2, grain="x")
    s.box((-200, -4, 0.2), (200, 0.2, 3), "bronzex", 0.2, grain="x")
    for x in SCREEN:
        s.box((x - 1.8, -15, 0), (x + 1.8, -1.5, TOP), "bronze", 0.3, 2)
    s.box((-200, -13, 98), (200, -3.5, 101.6), "bronzex", 0.8, 3, grain="x")
    for z in (12, 330):
        s.box((-200, -10.5, z), (200, -6.0, z + 1.6), "bronzex", 0.2, grain="x")
    for a, b in zip([-200 - 21.9, *SCREEN], [*SCREEN, 200 + 21.7]):
        for k in (1, 2, 3):
            x = a + (b - a) * k / 4
            if -199 < x < 199:
                s.rod((x, -8.2, 13), (x, -8.2, 98.4), 0.65, "bronze", 8, 0)
    return s, {"bronze": dark_bronze(), "bronzex": dark_bronze()}, (1024, 1024)


# ---------------------------------------------------------------- ceilings, light


CANS = [(-100, -100), (100, -100), (-100, 100), (100, 100)]


def _ceiling(s, lit, lost=()):
    """Four dark panels of 2 x 2 m that hang 8 below the slab, a deep lamp in the middle of each."""
    for n, (x, y) in enumerate(CANS):
        if n in lost:
            continue
        slab(s, (x - 99.6, y - 99.6, x + 99.6, y + 99.6), 0.2, -6.6, -8.2, "panel", axis="z", soft=0.2, hole=(x - 11, y - 11, x + 11, y + 11), hole_r=10.95, n=6)
        _can(s, x, y, 0, lit)


def _can(s, x, y, z, lit):
    s.lathe((x, y, z), [(13.2, -8.1), (13.2, -8.9), (12.4, -9.3), (10.6, -9.0), (8.6, -3.0), (8.4, -1.2)], "bronze", 28)
    s.lathe((x, y, z), [(8.6, -2.6), (0, -2.6)], "x" if lit else "opal", 20, **({"node": "Glow"} if lit else {}))


CEILING_LOOKS = lambda: {"panel": PANEL, "bronze": bronze(0.28, "#c09c6c"), "opal": OPAL, "x": BLACK, "dark": GAP, "cable": RUBBER, "steel": work.ZINC}


def ceiling(tex):
    s = Shape(708)
    _ceiling(s, True)
    looks = CEILING_LOOKS()
    return s, {k: looks[k] for k in ("panel", "bronze", "x")}, (1024, 1024)


def ceiling_dark(tex):
    s = Shape(709)
    _ceiling(s, False)
    looks = CEILING_LOOKS()
    return s, {k: looks[k] for k in ("panel", "bronze", "opal")}, (1024, 1024)


def ceiling_torn(tex):
    """One panel came down, another hangs by two corners, a lamp dangles on its cable."""
    s = Shape(710)
    _ceiling(s, False, (1, 2))
    s.box((-199.6, -199.6, -1.4), (199.6, 199.6, -0.6), "dark", 0, skip="+z")
    slab(s, (-199.6, 0.4, -0.4, 199.6), 0.2, 0.8, -0.8, "panel", axis="z", soft=0.2, hole=(-111, 89, -89, 111), hole_r=10.95, n=6, back=True)
    hanging = s.parts[""].pop()
    hanging.data.transform(_as_built(work.shift(-199, 100, -8) @ work.turned("y", 38) @ work.shift(199, -100, 0)))
    s.parts[""].append(hanging)
    for x, y0, y1 in ((60, -200, 10), (150, -200, 200), (-60, 0, 200)):
        s.rod((x, y0, -4.6), (x, y1, -4.6), 1.6, "steel", 10, 0)
    s.pipe([(100, -100, -2), (103, -98, -26), (98, -101, -58), (100, -100, -84)], 0.55, "cable", 6)
    _can(s, 100, -100, -78, False)
    s.pipe([(-98, 100, -2), (-94, 104, -18), (-103, 97, -36), (-97, 99, -52)], 0.5, "cable", 6)
    looks = CEILING_LOOKS()
    return s, {k: looks[k] for k in ("panel", "bronze", "opal", "dark", "cable", "steel")}, (1024, 1024)


def _as_built(m):
    """The matrix for a part that `Shape.add` has already put in Blender's metres, its y turned."""
    import mathutils

    flip = mathutils.Matrix.Diagonal((0.01, -0.01, 0.01, 1))
    return flip @ m @ flip.inverted()


def _opal(s, lit, lost, loose=None):
    """A ceiling of light before the lifts: 4 x 4 panes of opal glass in a grid of bronze."""
    for k in range(5):
        a = -200 + k * 100
        s.box((max(a - 1.6, -200), -200, -12), (min(a + 1.6, 200), 200, -2), "bronze", 0.2, grain="y")
        s.box((-200, max(a - 1.6, -200), -12), (200, min(a + 1.6, 200), -2), "bronzex", 0.2, grain="x")
    s.box((-199, -199, -1.4), (199, 199, -0.6), "dark", 0, skip="+z")
    for i in range(4):
        for j in range(4):
            x, y, n = -150 + i * 100, -150 + j * 100, i * 4 + j
            if n in lost:
                s.box((x - 46, y - 5, -7.4), (x + 46, y + 5, -2), "steel", 0.3)
                for k in (-1, 1):
                    s.rod((x - 43, y + k * 2.6, -9), (x + 43, y + k * 2.6, -9), 1.3, "opal", 10, 0.1)
                continue
            how = {"node": "Glow"} if n in lit else {}
            s.box((x - 48.2, y - 48.2, -10.6), (x + 48.2, y + 48.2, -9.8), "x" if n in lit else "opal", 0.1, **how, **({"turn": ("x", 24, (x, y + 48, -10))} if n == loose else {}))
    return {"bronze": dark_bronze(), "bronzex": dark_bronze(), "opal": OPAL, "dark": GAP, "steel": work.ZINC, "x": BLACK}


def opal(tex):
    s = Shape(711)
    looks = _opal(s, (), (6,), 13)
    looks.pop("x")
    return s, looks, (1024, 1024)


def opal_lit(tex):
    s = Shape(712)
    return s, _opal(s, (5, 9, 10), (3,)), (1024, 1024)


def cove(tex):
    """A trough of bronze at the foot of a wall that throws its light up."""
    s = Shape(713)
    s.profile([(0, 0), (22, 0), (22, 11), (20.6, 12), (20.6, 2.4), (0, 2.4)], -198, 198, "bronzex", "x", 0.25)
    for x0 in (-199.6, 198):
        s.box((x0, 0, 0), (x0 + 1.6, 22, 12), "bronze", 0.2)
    for k in range(4):
        x = -148.5 + k * 99
        s.box((x - 44, 6, 2.4), (x + 44, 15, 5.4), "dark", 0.2)
        s.box((x - 42, 7.6, 5.4), (x + 42, 13.4, 6.2), "x", 0, node="Glow", skip="-z")
    return s, {"bronze": dark_bronze(), "bronzex": dark_bronze(), "dark": Look("#1a1917", 0.5), "x": BLACK}, (512, 512)


# ---------------------------------------------------------------- on the floor


def strips(tex):
    """The joints of the terrazzo: flat bronze every two metres."""
    s = Shape(714)
    for a in (-100, 100):
        s.box((a - 0.5, -200, -0.1), (a + 0.5, 200, 0.12), "bronze", 0.03, skip="-z", grain="y")
        s.box((-200, a - 0.5, -0.1), (200, a + 0.5, 0.13), "bronze", 0.03, skip="-z", grain="x")
    return s, {"bronze": bronze(0.26, "#c7a172", scratch=0.6, dirt=0.1)}, (512, 512)


def mat(tex):
    """Ribs of rubber and bristles in a bronze frame, let into the floor before the doors."""
    s = Shape(715)
    w, d = 180.0, 75.0
    s.box((-w + 3, -d + 3, 0), (w - 3, d - 3, 0.3), "dark", 0, skip="-z")
    for k in (-1, 1):
        s.box((min(k * w, k * (w - 3)), -d, 0), (max(k * w, k * (w - 3)), d, 1.0), "bronze", 0.15, grain="y", skip="-z")
        s.box((-w + 3, min(k * d, k * (d - 3)), 0), (w - 3, max(k * d, k * (d - 3)), 1.0), "bronze", 0.15, grain="x", skip="-z")
    n = 47
    for k in range(n):
        y = -d + 3.6 + k * (2 * d - 7.2) / n
        s.box((-w + 3.4, y + 0.25, 0.2), (w - 3.4, y + 2.6, 0.9), "bristle" if k % 3 else "rubber", 0.1, skip="-z", grain="x")
    return s, {"dark": GAP, "bronze": bronze(0.34, scratch=0.8, dirt=0.5), "rubber": RUBBER, "bristle": Look("#2b2622", 0.95, grit=0.8, grit_size=0.25, vary=0.12, dirt=0.3)}, (1024, 512)


def planter(tex):
    """A trough of dark granite with earth, where one can crouch: 140 x 52, 72 high."""
    s = Shape(716)
    r = random.Random(716)
    s.box((-67, -23, 0), (67, 23, 6), "dark", 0.1)
    for lo, hi in (((-70, -26, 5.6), (70, -20, 72)), ((-70, 20, 5.6), (70, 26, 72)), ((-70, -20, 5.6), (-64, 20, 72)), ((64, -20, 5.6), (70, 20, 72))):
        s.box(lo, hi, "stone", 0.3, 2, grain="x")
    n, m = 18, 7
    s.grid([[(-64.2 + 128.4 * i / n, -20.2 + 40.4 * j / m, 63 + r.uniform(-1.0, 1.6)) for i in range(n + 1)] for j in range(m + 1)], "earth")
    for k in range(26):
        x, y, q = r.uniform(-60, 60), r.uniform(-17, 17), r.uniform(0.9, 2.2)
        s.lathe((x, y, 63), [(q, -0.4), (q * 0.8, q * 0.5), (0, q * 0.8)], "bark", 7)
    return s, {"stone": granite(), "dark": Look("#0e0d0c", 0.6), "earth": Look("#1d140d", 0.95, vary=0.25, grit=1.0, grit_size=0.7, dirt=0.4), "bark": Look("#3a2718", 0.9, vary=0.25, grit=0.6, grit_size=0.4)}, (1024, 1024)


def urn(tex):
    """For cigarettes, with sand: nobody has taken it away since it was forbidden."""
    s = Shape(717)
    s.lathe((0, 0, 0), [(12.5, 0), (13.4, 0.8), (13.4, 3.0), (12.4, 3.6), (12.4, 56), (13.4, 57), (13.4, 59.4), (12.6, 60), (11.4, 60), (11.2, 56.5)], "bronze", 40)
    s.lathe((0, 0, 0), [(11.3, 57.0), (7, 57.8), (3, 57.4), (0, 58.0)], "sand", 24)
    for x, y, a in ((3, 2, 20), (-4, 3, -30), (1, -5, 70)):
        dx, dy = math.cos(math.radians(a)), math.sin(math.radians(a))
        s.rod((x, y, 57.6), (x + dx * 1.6, y + dy * 1.6, 60.2), 0.4, "paper", 8, 0)
    return s, {"bronze": bronze(dirt=0.4, scratch=0.4), "sand": Look("#cfc5ad", 0.95, grit=0.8, grit_size=0.2, vary=0.06), "paper": Look("#cdbf9f", 0.8)}, (512, 512)


def shutter(tex):
    """A roller shutter that came down when the alarm went off: 400 wide, up to the ceiling, seen from inside."""
    s = Shape(718)
    r = random.Random(718)
    for k in (-1, 1):
        a, b = sorted((k * 200, k * 192))
        s.box((a, 0, 0), (b, 9, TOP - 34), "rail", 0.3)
    s.box((-200, 0, TOP - 36), (200, 16, TOP - 0.5), "rail", 0.6, 2, grain="x")
    high = 9.2
    n = int((TOP - 36 - 9) / high)
    for k in range(n):
        z = 9 + k * high
        out = 3.0 + r.uniform(-0.12, 0.12)
        s.profile([(1.0, z), (out + 1.2, z + 0.5), (out + 1.9, z + high * 0.45), (out + 1.1, z + high - 1.0), (1.4, z + high - 0.2), (0.6, z + high * 0.5)], -192, 192, "slat", "x", 0, tint=(r.uniform(0.93, 1.05),) * 3)
    s.box((-192, 0.6, 0.6), (192, 6.6, 9.2), "foot", 0.5, 2, grain="x")
    s.box((-192, 0, 0), (192, 6, 1.0), "rubber", 0.1, grain="x")
    for x in (-60, 60):
        s.box((x - 9, 6.4, 3.2), (x + 9, 8.2, 6.6), "foot", 0.4)
    looks = {"slat": Look("#5a5044", 0.42, 0.85, vary=0.05, dirt=0.4, smudge=0.12, scratch=0.35, brushed="x"), "rail": dark_bronze(), "foot": bronze(dirt=0.5, scratch=0.6), "rubber": RUBBER}
    return s, looks, (1024, 1024)
