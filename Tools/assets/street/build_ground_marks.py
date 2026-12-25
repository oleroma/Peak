"""Road markings as thin sheets of old thermoplastic, cut out by a drawn mask, so the asphalt shows wherever the paint is gone.

    python Tools/assets/street/build_ground_marks.py [pictures] [models]

First the two pictures are drawn, Street/Maps/RoadLines_* and RoadWords_* (4 pixels a cm), then the models are cut out of them.
The origin is in the middle on top of the road. Whoever drives over a mark goes along +x and has +y on his right; only MarkLine
lies across the way of the cars. MarkKerbYellow has the origin of a kerb stone.
"""
import json
import math
import sys

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

sys.path[:0] = [str(__import__("pathlib").Path(__file__).resolve().parent)]
import street_lib as st  # noqa: E402
import bmesh  # noqa: E402

PX = 4  # pixels a cm
MAPS = st.BUILT / "Street" / "Maps"
THICK = 0.25  # cm
WHITE, YELLOW, BLACK, ASPHALT = (196, 193, 183), (201, 151, 44), (30, 29, 28), (92, 90, 87)
# Kerb paint goes over the top and down the front, 0.3 cm above the stone: (y, z)
KERB = [(1.2, 1.5), (14.2, 1.5)] + [(14.4 + 2.7 * math.sin(a), -1.2 + 2.7 * math.cos(a)) for a in (0.25, 0.6, 0.95, 1.3)] + [(17.1, -1.4), (17.1, -11.6)]
KERB_LONG = sum(math.dist(a, b) for a, b in zip(KERB, KERB[1:]))
# name: (sheet, left, top, size along the picture's x, size along its y), all in cm
PLACES = {
    "MarkBar": ("RoadLines", 0, 0, 300, 52), "MarkBarB": ("RoadLines", 0, 55, 300, 52), "MarkBarC": ("RoadLines", 0, 110, 300, 52),
    "MarkLine": ("RoadLines", 0, 165, 300, 30), "MarkYellow": ("RoadLines", 0, 198, 300, 34), "MarkDash": ("RoadLines", 0, 236, 280, 14),
    "MarkKerbYellow": ("RoadLines", 304, 0, 180, 30),
    "MarkStop": ("RoadWords", 0, 4, 200, 240), "MarkBus": ("RoadWords", 204, 4, 152, 240), "MarkArrow": ("RoadWords", 360, 4, 58, 240), "MarkArrowLeft": ("RoadWords", 422, 4, 90, 240),
}


# ---------------------------------------------------------------- the shapes, white on black

def bend(points, r):
    """The corners of a line made round."""
    points = [np.array(p, float) for p in points]
    out = [points[0]]
    for a, p, b in zip(points, points[1:], points[2:]):
        s, e = p + (a - p) / np.linalg.norm(a - p) * min(r, np.linalg.norm(a - p) / 2), p + (b - p) / np.linalg.norm(b - p) * min(r, np.linalg.norm(b - p) / 2)
        out += [s * (1 - t) ** 2 + 2 * p * t * (1 - t) + e * t * t for t in np.linspace(0, 1, 9)]
    return out + [points[-1]]


LETTERS = {  # middle lines in a field of 40 x 105, the stroke is 10.5 wide; stretched to 240 along the road as such letters are
    "S": [([(34.75, 75), (34.75, 99.75), (5.25, 99.75), (5.25, 60), (34.75, 45), (34.75, 5.25), (5.25, 5.25), (5.25, 30)], 13)],
    "T": [([(0, 99.75), (40, 99.75)], 0), ([(20, 99.75), (20, 0)], 0)],
    "O": [([(20, 99.75), (5.25, 99.75), (5.25, 5.25), (34.75, 5.25), (34.75, 99.75), (20, 99.75)], 13)],
    "P": [([(5.25, 0), (5.25, 105)], 0), ([(5.25, 99.75), (34.75, 99.75), (34.75, 49), (5.25, 49)], 13)],
    "B": [([(5.25, 0), (5.25, 105)], 0), ([(5.25, 99.75), (33.5, 99.75), (33.5, 55), (5.25, 55)], 12), ([(5.25, 55), (34.75, 55), (34.75, 5.25), (5.25, 5.25)], 12)],
    "U": [([(5.25, 105), (5.25, 5.25), (34.75, 5.25), (34.75, 105)], 13)],
}


def letters(word, wide, high):
    k = 8
    im = Image.new("L", (wide * k, 105 * k))
    d = ImageDraw.Draw(im)
    gap = (wide - 40 * len(word)) / len(word)
    for n, letter in enumerate(word):
        x0 = gap / 2 + n * (40 + gap)
        for points, r in LETTERS[letter]:
            line = bend(points, r) if r else points
            d.line([((x0 + x) * k, (105 - y) * k) for x, y in line], fill=255, width=int(10.5 * k), joint="curve")
    return im.resize((wide * PX, high * PX), Image.LANCZOS)


def polygons(wide, high, *shapes, lines=()):
    k = 4
    im = Image.new("L", (wide * PX * k, high * PX * k))
    d = ImageDraw.Draw(im)
    f = PX * k
    for s in shapes:
        d.polygon([(x * f, (high - y) * f) for x, y in s], fill=255)
    for points, w, r in lines:
        d.line([(x * f, (high - y) * f) for x, y in bend(points, r)], fill=255, width=int(w * f), joint="curve")
    return im.reduce(k)


def shape_of(name):
    wide, high = PLACES[name][3:]
    bar = lambda y0, y1, x1=wide: [(0, y0), (x1, y0), (x1, y1), (0, y1)]
    if name in ("MarkStop", "MarkBus"):
        return letters(name[4:].upper(), wide, high)
    if name == "MarkArrow":
        return polygons(wide, high, [(29, 239), (56, 146), (36, 160), (36, 1), (22, 1), (22, 160), (2, 146)])
    if name == "MarkArrowLeft":
        return polygons(wide, high, [(2, 176), (47, 236), (42, 194), (42, 166), (47, 118)], lines=[([(77, 1), (77, 150), (62, 180), (38, 180)], 14, 26)])
    if name == "MarkYellow":
        return polygons(wide, high, bar(2, 12), bar(22, 32))
    if name == "MarkDash":
        return polygons(wide, high, bar(1, 13))
    return polygons(wide, high, bar(0, high))


# ---------------------------------------------------------------- years of tyres

def grain(rng, shape, along, across):
    """Marks of one size, longer one way than the other. Middle 0, spread 1."""
    a = ndimage.gaussian_filter(rng.standard_normal(shape).astype(np.float32), (along * PX, across * PX), mode="wrap")
    return (a - a.mean()) / a.std()


def hair(rng, shape, a, b, step, jitter):
    """A line that strays, as pixels."""
    a, b = np.array(a, float), np.array(b, float)
    n = max(int(np.linalg.norm(b - a) / step), 2)
    way = (b - a) / np.linalg.norm(b - a)
    side, off, out = np.array([-way[1], way[0]]), 0.0, []
    for i in range(n + 1):
        off = off * 0.9 + rng.normal(0, jitter)
        out.append(tuple((a + (b - a) * i / n + side * off) * PX))
    return out


def worn(name, rng):
    """(colour, normal, orm, mask) of one marking, as arrays."""
    inside = np.asarray(shape_of(name), np.float32) / 255
    h, w = inside.shape
    long, high = w / PX, h / PX
    flat = name not in ("MarkStop", "MarkBus", "MarkArrow", "MarkArrowLeft", "MarkLine", "MarkKerbYellow")  # the cars go along the picture's x
    padded = np.pad(inside > 0.5, 8)
    deep = (ndimage.distance_transform_edt(padded) - ndimage.distance_transform_edt(~padded))[8:-8, 8:-8].astype(np.float32) / PX
    X, Y = np.meshgrid((np.arange(w) + 0.5) / PX, (np.arange(h) + 0.5) / PX)
    across = Y if flat else X
    size = lambda along, wide: (wide, along) if flat else (along, wide)
    stones = grain(rng, (h, w), 0.32, 0.32) * 0.75 + grain(rng, (h, w), 0.7, 0.7) * 0.5
    stones = np.clip(0.5 + stones * 0.27, 0, 1)
    streaks = grain(rng, (h, w), *size(24, 0.5)) * 0.7 + grain(rng, (h, w), *size(9, 0.28)) * 0.5
    clouds = grain(rng, (h, w), 7, 7) * 0.6 + grain(rng, (h, w), 2.4, 2.4) * 0.4 + grain(rng, (h, w), *size(30, 5)) * 0.5
    # How much of the paint the wheels have left. Two of them pass each lane, always at the same places.
    tracks = {"MarkBar": [(12, 20, 0.30)], "MarkBarB": [(27, 24, 0.62)], "MarkBarC": [(49, 9, 0.35)], "MarkLine": [(74, 24, 0.55), (228, 26, 0.48)], "MarkYellow": [(8, 12, 0.22)],
              "MarkDash": [(6, 14, 0.24)], "MarkStop": [(22, 24, 0.44), (176, 22, 0.52)], "MarkBus": [(8, 24, 0.45), (146, 24, 0.5)], "MarkArrow": [(40, 30, 0.3)], "MarkArrowLeft": [(18, 22, 0.45)],
              "MarkKerbYellow": []}[name]
    left = np.full((h, w), 0.98, np.float32)
    for middle, half, loss in tracks:
        left -= loss * np.exp(-((across - middle) / half) ** 2 * 1.4)
    left -= 0.17 * np.clip(clouds, -0.6, 2.2) + 0.085 * np.clip(streaks, -1, 3)
    if name == "MarkKerbYellow":  # the picture's top is the back of the stone, tyres and doors hit the edge and the front below it
        left -= 0.55 * np.exp(-((Y - 16) / 3.2) ** 2) * (0.8 + 0.5 * grain(rng, (h, w), 3, 12)) + 0.22 * (Y > 17) + 0.12 * grain(rng, (h, w), 2.0, 9)
    left -= 0.3 * np.clip(1 - deep / 2.2, 0, 1) * np.clip(0.8 + grain(rng, (h, w), 1.6, 1.6) * 0.8, 0, 2)  # edges go first
    # Cracks: thermoplastic shrinks and breaks like a ladder, and the asphalt under it opens.
    k = 3
    fine, wide = Image.new("L", (w * k, h * k)), Image.new("L", (w * k, h * k))
    draw, open_ = ImageDraw.Draw(fine), ImageDraw.Draw(wide)
    line = lambda d, a, b, thick, step, jitter, value=255: d.line([(x * k, y * k) for x, y in hair(rng, (h, w), a, b, step, jitter)], fill=value, width=max(int(thick * PX * k), 1), joint="curve")
    run, field = (long, high) if flat or name == "MarkLine" else (high, long)
    put = (lambda s, t: (s, t)) if flat or name == "MarkLine" else (lambda s, t: (t, s))
    s = rng.uniform(4, 22)
    while s < run:
        t0 = 0 if rng.random() < 0.6 else rng.uniform(0, field * 0.6)
        t1 = field if rng.random() < 0.6 else rng.uniform(t0 + field * 0.2, field)
        line(draw, put(s, t0), put(s + rng.normal(0, 5), t1), rng.uniform(0.16, 0.32), 2.2, 0.55, int(rng.uniform(130, 255)))
        if rng.random() < 0.35:
            line(draw, put(s, rng.uniform(0, field)), put(s + rng.uniform(8, 30), rng.uniform(0, field)), 0.18, 2.2, 0.5, int(rng.uniform(90, 200)))
        s += abs(rng.normal(0, 15)) + 4
    if name != "MarkKerbYellow":
        for _ in range(1 + int(run > 200 and rng.random() < 0.7) + int(field > 100)):
            s = rng.uniform(run * 0.08, run * 0.92)
            line(open_, put(s, -4), put(s + rng.normal(0, 40), field + 4), rng.uniform(0.7, 1.1), 3.2, 1.3)
        if rng.random() < 0.7:
            t = rng.uniform(field * 0.15, field * 0.85)
            line(open_, put(-4, t), put(run + 4, t + rng.normal(0, field * 0.15)), rng.uniform(0.6, 0.9), 3.6, 1.0)
    fine, wide = (np.asarray(im.reduce(k), np.float32) / 255 for im in (fine, wide))
    near = np.clip(ndimage.gaussian_filter(wide, 1.1 * PX) * 4.0, 0, 1)
    left -= wide * 1.4 + near * np.clip(0.18 + 0.3 * grain(rng, (h, w), 1.1, 1.1), 0, 1) + fine * 0.42
    # Where little is left it is left in the hollows between the stones.
    frayed = deep + 0.32 * grain(rng, (h, w), 0.8, 0.8) - 0.35
    solid = np.clip(0.5 + (left - 0.06 - stones * 0.74) * 3.2, 0, 1)
    mask = np.minimum(solid, np.clip(0.5 + frayed * PX * 0.45, 0, 1))
    mask = np.clip(ndimage.gaussian_filter(mask, 0.45) * 1.08 - 0.04, 0, 1)
    mask[[0, -1], :] = mask[:, [0, -1]] = 0  # nothing bleeds in from the neighbour
    # Colour: dirt in streaks, tyre black, grey where it is thin.
    paint = np.array(YELLOW if name in ("MarkYellow", "MarkKerbYellow") else WHITE, np.float32) / 255
    shade = 1 - 0.055 * np.clip(streaks, -1.5, 3) - 0.05 * clouds - 0.035 * grain(rng, (h, w), 0.3, 0.3)
    thin = np.clip((left - 0.25) / 0.6, 0, 1)[..., None]
    colour = paint * shade[..., None]
    colour = colour * thin + (np.array(ASPHALT, np.float32) / 255 * 0.55 + paint * 0.42) * (1 - thin)
    for _ in range(int(rng.integers(1, 4)) + int(field > 100) * 2):  # somebody braked here
        t, lean, half = rng.uniform(0, field), rng.normal(0, 0.09), rng.uniform(5, 9)
        s_, t_ = (X, Y) if flat else (Y, X)
        if name == "MarkLine":
            t, s_, t_ = rng.uniform(0, long), Y, X
        off = np.abs(t_ - t - (s_ - s_.mean()) * lean)
        band = np.clip((half - off) / 1.2, 0, 1) * np.clip(0.5 + 0.4 * streaks + 0.2 * clouds, 0, 1) * np.clip(0.75 + 0.5 * grain(rng, (h, w), *size(40, 8)), 0, 1)
        colour += (np.array(BLACK, np.float32) / 255 - colour) * (band * rng.uniform(0.3, 0.65))[..., None]
    crevice = np.clip(1 - ndimage.gaussian_filter(mask, 0.5 * PX), 0, 1) * 0.35 + fine * 0.5
    colour = np.clip(colour * (1 - crevice[..., None]), 0.02, 1)
    height = THICK * ndimage.gaussian_filter(mask, 0.6) + 0.016 * grain(rng, (h, w), 0.16, 0.16) * mask + 0.05 * (stones - 0.5) - 0.12 * fine
    down, right = np.gradient(height, 1 / PX)
    n = np.stack([-right, down, np.ones_like(height)], -1)
    n = n / np.linalg.norm(n, axis=-1, keepdims=True) * 0.5 + 0.5
    rough = np.clip(0.60 + 0.05 * clouds - 0.12 * np.clip(0.7 - left, 0, 0.6) + 0.06 * grain(rng, (h, w), 0.4, 0.4), 0.3, 0.95)
    orm = np.stack([np.clip(1 - crevice * 0.9, 0.3, 1), rough, np.zeros_like(rough)], -1)
    return colour, n, orm, mask


def pictures():
    MAPS.mkdir(parents=True, exist_ok=True)
    for sheet in ("RoadLines", "RoadWords"):
        h, w = 1024, 2048
        colour, n, orm, mask = np.full((h, w, 3), 0.55, np.float32), np.tile(np.float32([0.5, 0.5, 1]), (h, w, 1)), np.tile(np.float32([1, 0.6, 0]), (h, w, 1)), np.zeros((h, w), np.float32)
        for i, (name, (on, x, y, wide, high)) in enumerate(PLACES.items()):
            if on != sheet:
                continue
            made = worn(name, np.random.default_rng(100 + i))
            place = slice(y * PX, y * PX + made[3].shape[0]), slice(x * PX, x * PX + made[3].shape[1])
            for whole, part in zip((colour, n, orm, mask), made):
                whole[place] = part
            print(f"{name}: {(made[3] > 0.5).sum() / max((np.asarray(shape_of(name)) > 127).sum(), 1):.0%} of the paint is left")
        for role, a in (("color", colour), ("normal", n), ("orm", orm)):
            Image.fromarray((a * 255 + 0.5).astype(np.uint8)).save(MAPS / f"{sheet}_{role}.jpg", quality=92, subsampling=0)
        Image.fromarray((mask * 255 + 0.5).astype(np.uint8)).convert("RGB").save(MAPS / f"{sheet}_mask.png")


# ---------------------------------------------------------------- the sheets

def model(name):
    sheet, left, top, wide, high = PLACES[name]
    kit = st.Kit(name, seed=1)
    kit.own("RoadPaint", {role: MAPS / f"{sheet}_{role}.{'png' if role == 'mask' else 'jpg'}" for role in ("color", "normal", "orm", "mask")}, roughness=1.0, metallic=0.0)
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    spot = lambda a, b: ((left + a) * PX / 2048, 1 - (top + b) * PX / 1024)  # cm from the left and the top of its place
    rows = []
    if name == "MarkKerbYellow":
        run = [0]
        for a, b in zip(KERB, KERB[1:]):
            run.append(run[-1] + math.dist(a, b))
        for (y, z), s in zip(KERB, run):
            rows.append([((x, y, z), spot(x + 90, s / KERB_LONG * high)) for x in (-90, 90)])
    elif sheet == "RoadWords":  # its letters stand upright in the picture and point along +x on the road
        for b in np.linspace(0, high, 5):
            rows.append([((high / 2 - b, a - wide / 2, THICK), spot(a, b)) for a in (0, wide / 2, wide)])
    else:
        for b in (0, high):
            rows.append([((a - wide / 2, b - high / 2, THICK), spot(a, b)) for a in np.linspace(0, wide, 5)])
    made = [[(bm.verts.new(p), t) for p, t in row] for row in rows]
    for r0, r1 in zip(made, made[1:]):
        for i in range(len(r0) - 1):
            ring = [r0[i], r0[i + 1], r1[i + 1], r1[i]]
            f = bm.faces.new([v for v, _ in ring])
            for loop in f.loops:
                loop[uv].uv = next(t for v, t in ring if v is loop.vert)
    st._facing(bm, (0, 0.6, 1))
    st._add_open(kit, bm, "RoadPaint", uv="keep")
    title = {"MarkStop": "Road marking STOP", "MarkBus": "Road marking BUS", "MarkKerbYellow": "Yellow kerb paint"}.get(name, "Road marking")
    kit.finish("ground_marks", title=title, lods=[1.0], max_texture=2048)


if __name__ == "__main__":
    what = [a for a in sys.argv[1:] if not a.startswith("-")]
    if not what or "pictures" in what:
        pictures()
    if not what or "models" in what:
        for name in PLACES:
            model(name)
