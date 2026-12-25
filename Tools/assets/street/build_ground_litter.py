"""What people dropped an hour ago and what fell from the towers: office paper, litter, broken glass, lost things.

    /opt/bl/bin/python -I Tools/assets/street/build_ground_litter.py [names, or the beginning of names]

Patches have their origin in the middle on the ground and thin out towards their edge, so that they can lie over each other at
any angle (raise each further one by half a centimetre). Drifts and gutter litter lie along x against something at y 0 and
reach to +y. The pages are drawn by ground_litter_pages.py. Everything here works in centimetres with y pointing AWAY from
the viewer, as Blender has it; `Heap.object` makes metres of it.
"""
import json
import math
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import street_lib as st  # noqa: E402  first: it brings Blender

import bpy  # noqa: E402
import numpy as np  # noqa: E402
from ground_litter_pages import CELLS, COLUMNS, PARTS, ROWS  # noqa: E402
from scipy import ndimage  # noqa: E402

PACKAGE = "ground_litter"
PAGES = st.BUILT / "Street" / "Pages"
LETTER = (21.6, 27.94)
# How often each page turns up, face up. The rest lies on its face and shows a blank back.
SHARE = {"letter": 5, "letter2": 3, "table": 6, "invoice": 3, "bars": 3, "plan": 1.5, "form": 3, "coffee": 2, "news": 0.6, "yellow": 1.2, "pink": 1.0,
         "stamped": 2, "legal": 1.0, "curve": 3, "mail": 4, "blank": 9, "blank2": 8}


# ---------------------------------------------------------------- collecting triangles

class Heap:
    """Vertices, faces and texture coordinates of many small things, by material."""

    def __init__(self):
        self.points, self.uvs, self.faces, self.slots, self.count, self.names, self.flat = [], [], [], [], 0, [], []

    def add(self, points, faces, uv, slot, flat=False):
        points, faces, uv = np.asarray(points, float).reshape(-1, 3), np.asarray(faces, int), np.asarray(uv, float).reshape(-1, 2)
        if slot not in self.names:
            self.names.append(slot)
        self.points.append(points)
        self.uvs.append(uv)
        self.faces.append(faces + self.count)
        self.slots.append(np.full(len(faces), self.names.index(slot)))
        self.flat.append(np.full(len(faces), flat))
        self.count += len(points)

    def grid(self, p, uv, slot, back=None, thick=0.04, flat=False):
        """A sheet through rows of points (rows, columns, 3), looking up when rows go away from the viewer. `back` is the
        texture coordinates of its other side; without them it has none."""
        rows, columns = p.shape[:2]
        n = np.arange(rows * columns).reshape(rows, columns)
        q = np.stack([n[:-1, :-1], n[:-1, 1:], n[1:, 1:], n[1:, :-1]], -1).reshape(-1, 4)
        self.add(p, q, uv, slot, flat)
        if back is not None:
            du, dv = np.gradient(p, axis=1), np.gradient(p, axis=0)
            normal = np.cross(du, dv)
            normal /= np.maximum(np.linalg.norm(normal, axis=-1, keepdims=True), 1e-6)
            self.add(p - normal * thick, q[:, ::-1], back, slot, flat)

    def object(self, name="part"):
        mesh = bpy.data.meshes.new(name)
        points, uvs = np.concatenate(self.points) / 100, np.concatenate(self.uvs)
        quads = [f for f in self.faces]
        loops = np.concatenate([f.reshape(-1) for f in quads])
        sizes = np.concatenate([np.full(len(f), f.shape[1]) for f in quads])
        mesh.vertices.add(len(points))
        mesh.vertices.foreach_set("co", points.astype(np.float32).reshape(-1))
        mesh.loops.add(len(loops))
        mesh.loops.foreach_set("vertex_index", loops.astype(np.int32))
        mesh.polygons.add(len(sizes))
        mesh.polygons.foreach_set("loop_start", np.concatenate([[0], np.cumsum(sizes)[:-1]]).astype(np.int32))
        mesh.polygons.foreach_set("material_index", np.concatenate(self.slots).astype(np.int32))
        mesh.polygons.foreach_set("use_smooth", ~np.concatenate(self.flat))
        mesh.uv_layers.new(name="UVMap").data.foreach_set("uv", uvs[loops].astype(np.float32).reshape(-1))
        for slot in self.names:
            mesh.materials.append(bpy.data.materials.get(slot) or bpy.data.materials.new(slot))
        mesh.update(calc_edges=True)
        mesh.validate()
        o = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(o)
        return o


def turn(p, angle):
    c, s = math.cos(angle), math.sin(angle)
    return np.stack([p[..., 0] * c - p[..., 1] * s, p[..., 0] * s + p[..., 1] * c, p[..., 2]], -1)


def tilt(p, axis, angle):
    """Turns about a level axis through the origin that points along `axis` (radians in the plan)."""
    a = np.array([math.cos(axis), math.sin(axis), 0.0])
    return p * math.cos(angle) + np.cross(a, p) * math.sin(angle) + (p @ a)[..., None] * a * (1 - math.cos(angle))


class Floor:
    """How high things lie already, in cells of 1 cm. What comes later is laid over it instead of through it."""

    def __init__(self, x, y, start=None):
        self.x, self.y = x, y
        self.high = np.zeros((int(y[1] - y[0]) + 1, int(x[1] - x[0]) + 1))
        if start:
            yy, xx = np.mgrid[0 : self.high.shape[0], 0 : self.high.shape[1]]
            self.high = start(xx + x[0], yy + y[0])

    def cells(self, p):
        return (np.clip((p[..., 1] - self.y[0]).round().astype(int), 0, self.high.shape[0] - 1), np.clip((p[..., 0] - self.x[0]).round().astype(int), 0, self.high.shape[1] - 1))

    def under(self, p, reach=2):
        """The highest thing near every point."""
        i, j = self.cells(p)
        a, b, c, d = max(i.min() - reach, 0), i.max() + reach + 1, max(j.min() - reach, 0), j.max() + reach + 1
        near = ndimage.maximum_filter(self.high[a:b, c:d], 2 * reach + 1)
        return near[i - a, j - c]

    def lay(self, p, stiff=10):
        """Lifts a sheet (rows, columns, 3) so that it rests on what is below, bending as little as paper does."""
        low = self.under(p)
        z = low.copy()
        for _ in range(stiff):
            q = np.pad(z, 1, mode="edge")
            z = np.maximum(low, (q[:-2, 1:-1] + q[2:, 1:-1] + q[1:-1, :-2] + q[1:-1, 2:]) / 4)
        p = p.copy()
        p[..., 2] += z + 0.07
        return p

    def mark(self, p, more=0.05):
        rows, columns = p.shape[:2]
        a = np.linspace(0, rows - 1, rows * 7)
        b = np.linspace(0, columns - 1, columns * 7)
        i, j = np.minimum(a.astype(int), rows - 2), np.minimum(b.astype(int), columns - 2)
        s, t = (a - i)[:, None, None], (b - j)[None, :, None]
        dense = (p[i][:, j] * (1 - s) + p[i + 1][:, j] * s) * (1 - t) + (p[i][:, j + 1] * (1 - s) + p[i + 1][:, j + 1] * s) * t
        np.maximum.at(self.high, self.cells(dense), dense[..., 2] + more)


# ---------------------------------------------------------------- paper

def cell_uv(name, x, y, size=LETTER):
    """Where a point of the page (cm from its middle, y to its head) lies on the picture."""
    n = CELLS.index(name)
    u, v = np.clip(x / size[0] + 0.5, 0.012, 0.988), np.clip(y / size[1] + 0.5, 0.01, 0.99)
    if name == "envelopes":
        v = v * 0.5 + 0.5
    return np.stack([(n % COLUMNS + u) / COLUMNS, 1 - (n // COLUMNS + 1 - v) / ROWS], -1)


def bend(p, way, start, radius, most):
    """Rolls up whatever of a flat sheet lies further than `start` in the direction `way`, without stretching it."""
    d = p[..., 0] * math.cos(way) + p[..., 1] * math.sin(way) - start
    s = np.maximum(d, 0)
    a = np.minimum(s / radius, most)
    over = s - a * radius
    along = np.sin(a) * radius + over * np.cos(a)
    q = p.copy()
    shift = np.where(d > 0, along - s, 0)
    q[..., 0] += shift * math.cos(way)
    q[..., 1] += shift * math.sin(way)
    q[..., 2] += np.where(d > 0, (1 - np.cos(a)) * radius + over * np.sin(a), 0)
    return q


def flat(nx, ny, size=LETTER):
    x, y = np.meshgrid(np.linspace(-size[0] / 2, size[0] / 2, nx + 1), np.linspace(-size[1] / 2, size[1] / 2, ny + 1))
    return np.stack([x, y, np.zeros_like(x)], -1)


def smooth_noise(r, shape, amount):
    """A few random waves over a grid, for dents and buckles."""
    y, x = np.mgrid[0 : shape[0], 0 : shape[1]]
    return amount * sum(np.sin(x * r.uniform(-1.6, 1.6) + y * r.uniform(-1.3, 1.3) + r.uniform(0, 6)) for _ in range(3)) / 3


def page(r):
    names = list(SHARE)
    w = np.array([SHARE[n] for n in names], float)
    return names[r.choice(len(names), p=w / w.sum())]


def make_sheet(r, kind, front):
    """The sheet by itself, lying on z 0. Returns points and the coordinates on the page."""
    size = (24.1, 10.5) if front == "envelopes" else LETTER
    if kind == "wet":
        p = flat(3, 4, size)
        q = p.copy()
        q[..., 2] = np.maximum(smooth_noise(r, p.shape, 0.14), 0)
        return p, q, size
    if kind == "crushed":
        p = flat(8, 10, size)
        q = p * np.array([r.uniform(0.62, 0.85), r.uniform(0.62, 0.85), 1])
        z = np.zeros(p.shape[:2])
        for _ in range(9):
            t = r.uniform(0, math.pi)
            d = p[..., 0] * math.cos(t) + p[..., 1] * math.sin(t) - r.uniform(-11, 11)
            z += r.uniform(0.5, 1.7) * np.maximum(0, 1 - abs(d) / r.uniform(2.5, 6)) * r.choice([-0.6, 1])
        q[..., 2] = np.maximum(z - np.quantile(z, 0.25), 0) * 0.9
        q[..., :2] += r.normal(0, 0.35, p.shape[:2] + (2,))
        return p, q, size
    if kind == "burnt":
        p = flat(9, 11, size)
        rim = np.zeros(p.shape[:2], bool)
        rim[0], rim[-1], rim[:, 0], rim[:, -1] = True, True, True, True
        p[..., :2] *= np.where(rim, r.uniform(0.72, 0.97, p.shape[:2]), r.uniform(0.95, 1.0, p.shape[:2]))[..., None]
        q = bend(p, r.uniform(0, 6.28), r.uniform(3, 8), r.uniform(4, 9), 1.6)
        q[..., 2] += np.where(rim, r.uniform(0, 0.9, p.shape[:2]), 0.1)
        return p, q, size
    if kind == "torn":
        p = flat(5, 9, size)
        cut = r.uniform(-3, 5)
        row = np.linspace(0, 1, p.shape[0])[:, None]
        edge = cut + r.normal(0, 0.9, p.shape[1])
        p[..., 1] = -size[1] / 2 + row * (edge[None] + size[1] / 2)
        return p, bend(p, r.uniform(0, 6.28), r.uniform(2, 7), r.uniform(5, 14), 1.0), size
    if kind == "folded":  # a letter in thirds that sprang open again
        p = flat(4, 9, size)
        q = bend(p, math.pi / 2, 4.7, 0.5, r.uniform(0.35, 1.6))
        q = bend(q, -math.pi / 2, 4.7, 0.5, r.uniform(0.2, 0.9))
        return p, q, size
    if kind == "roll":  # it was rolled up, or dried on one side
        p = flat(8, 4, size) if r.random() < 0.5 else flat(4, 9, size)
        way = 0.0 if p.shape[1] > p.shape[0] else math.pi / 2
        radius = r.uniform(4, 9)
        q = bend(p, way + r.uniform(-0.15, 0.15), r.uniform(-2, 3), radius, r.uniform(1.5, 3.0))
        return p, bend(q, way + math.pi, r.uniform(3, 8), radius * 1.5, 1.2), size
    if kind == "corner":
        p = flat(6, 7, size)
        way = r.choice([0.9, math.pi - 0.9, math.pi + 0.9, -0.9]) + r.uniform(-0.35, 0.35)
        q = bend(p, way, r.uniform(5, 11.5), r.uniform(2.2, 6), r.uniform(0.8, 2.6))
        q[..., 2] += np.maximum(smooth_noise(r, p.shape, 0.25), 0)
        return p, q, size
    p = flat(4, 5, size)  # "dry": it nearly lies flat, one side in the air
    q = bend(p, r.uniform(0, 6.28), r.uniform(-2, 6), r.uniform(14, 40), 0.7)
    q[..., 2] += np.maximum(smooth_noise(r, p.shape, 0.3), 0)
    return p, q, size


KINDS = {"wet": 30, "dry": 27, "corner": 19, "roll": 5, "folded": 7, "crushed": 6, "torn": 3, "burnt": 3}


def put_sheet(heap, floor, r, x, y, angle, kind=None, front=None, wall=False, stiff=10, high=9.0):
    kind = kind or r.choice(list(KINDS), p=np.array(list(KINDS.values()), float) / sum(KINDS.values()))
    front = front or ("burnt" if kind == "burnt" else "envelopes" if r.random() < 0.05 and kind in ("wet", "dry") else page(r))
    own, p, size = make_sheet(r, kind, front)
    p = turn(p, angle) + np.array([x, y, 0])
    if wall:  # what reaches the kerb bends up against it
        radius = r.uniform(2.0, 4.5)
        first = -radius - 0.3 - r.uniform(0, 0.8)
        s = np.maximum(p[..., 1] - first, 0)
        a = np.minimum(s / radius, math.pi / 2 - 0.12)
        over = s - a * radius
        lift = p[..., 2].copy()
        p[..., 1] = np.where(s > 0, first + np.sin(a) * radius + over * np.cos(a) - lift * np.sin(a), p[..., 1])
        p[..., 2] = np.where(s > 0, (1 - np.cos(a)) * radius + over * np.sin(a) + lift * np.cos(a), lift)
    q = floor.lay(p, stiff)
    if q[..., 2].max() > high:
        return False
    if wall:
        q[..., 1] = np.minimum(q[..., 1], -0.15)
    floor.mark(q)
    slot = "PaperWet" if kind == "wet" else "Paper"
    uv = cell_uv(front, own[..., 0], own[..., 1], size)
    blank = "blank" if r.random() < 0.5 else "blank2"
    heap.grid(q, uv, slot, back=None if kind == "wet" else cell_uv(blank, -own[..., 0], own[..., 1], size))
    return True


def ball(heap, r, x, y, front=None):
    """A sheet crushed in the fist."""
    import bmesh
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=3, radius=1)
    p = np.array([v.co[:] for v in bm.verts])
    f = np.array([[v.index for v in q.verts] for q in bm.faces])
    bm.free()
    size = r.uniform(2.6, 3.9)
    d = np.zeros(len(p))
    for _ in range(26):  # planes that press flat places into it leave edges between them
        n = r.normal(size=3)
        n /= np.linalg.norm(n)
        d = np.maximum(d, (p @ n) / r.uniform(0.62, 0.98))
    q = p / np.maximum(d, 0.75)[:, None] * size + r.normal(0, 0.13, p.shape)
    q *= np.array([1, r.uniform(0.75, 1), r.uniform(0.62, 0.9)])
    q = turn(q, r.uniform(0, 6))
    q[:, 2] -= q[:, 2].min() + 0.05
    front = front or page(r)
    uv = cell_uv(front, np.arctan2(p[:, 1], p[:, 0]) * 3.2, p[:, 2] * 12)
    corner = f.reshape(-1)  # every face its own corners, so that each keeps its flat shade
    heap.add(q[corner] + np.array([x, y, 0]), np.arange(len(corner)).reshape(-1, 3), uv[corner], "Paper", True)


def paper_slots(kit):
    kit.own("Paper", {"color": PAGES / "Pages_Color.jpg", "normal": PAGES / "Pages_Normal.jpg"}, tint=[0.92, 0.92, 0.91], roughness=0.78, metallic=0.0, normal_strength=1.0)
    kit.own("PaperWet", {"color": PAGES / "Pages_Color.jpg", "normal": PAGES / "Pages_Normal.jpg"}, tint=[0.68, 0.68, 0.66], roughness=0.26, metallic=0.0, normal_strength=0.7)


def papers(name, seed, across, count, stacks=0, wet=1.0, balls=2, deep=1.2, long=1.0, clumped=0.4):
    """A patch `across` cm wide: single sheets everywhere, thinning out, and two or three places where the wind let go of more.
    `deep` is how high sheets may pile up before the next one finds another place, `long` stretches the patch along x."""
    kit, r, heap = st.Kit(name, seed), np.random.default_rng(seed), Heap()
    paper_slots(kit)
    half = across / 2
    floor = Floor((-half - 40, half + 40), (-half - 40, half + 40))
    mix = {k: v * (wet if k == "wet" else 1) for k, v in KINDS.items()}
    share = np.array(list(mix.values())) / sum(mix.values())
    shape = np.array([1.0, 1.0 / long])
    knots = [(r.normal(0, half * 0.42, 2) * shape, r.uniform(0.08, 0.26) * half) for _ in range(4)]
    made = 0
    for _ in range(stacks):  # a bundle that burst: every sheet a little further and a little more turned
        at, way, angle = r.normal(0, half * 0.3, 2) * shape, r.uniform(0, 6.28), r.uniform(0, 6.28)
        front = page(r)
        for n in range(r.integers(6, 15)):
            step = n * r.uniform(1.2, 2.9)
            made += put_sheet(heap, floor, r, at[0] + math.cos(way) * step, at[1] + math.sin(way) * step, angle + n * r.uniform(-0.03, 0.08), "dry" if n % 3 == 2 else "wet", front if r.random() < 0.6 else None, stiff=14)
    tries = 0
    while made < count and tries < count * 12:
        tries += 1
        if r.random() < clumped:
            at, reach = knots[r.integers(0, len(knots))]
            spot = at + r.normal(0, reach, 2) * (1.0, 0.8)
        else:
            way = r.uniform(0, 6.28)
            spot = np.array([math.cos(way), math.sin(way)]) * shape * (half - 12) * r.uniform(0, 1) ** 0.62
        if np.hypot(*(spot / shape)) > half - 12:
            continue
        i, j = floor.cells(turn(flat(3, 4), 0) + np.array([*spot, 0]))
        if floor.high[i, j].mean() > deep * r.uniform(0.3, 1.0):
            continue
        made += put_sheet(heap, floor, r, *spot, r.uniform(0, 6.28), r.choice(list(mix), p=share))
    for _ in range(balls):
        ball(heap, r, *(r.normal(0, half * 0.45, 2) * shape))
    kit.take([heap.object()])
    return kit.finish(PACKAGE, title="Office paper on the road", extra={"sheets": int(made)})


def drift(name, seed, count, thick=5.0):
    """Paper that the wind pushed against a kerb or a wall, 200 along x."""
    kit, r, heap = st.Kit(name, seed), np.random.default_rng(seed), Heap()
    paper_slots(kit)
    middle, spread = r.uniform(-25, 25), r.uniform(45, 62)

    def under(x, y):  # the sheets below, which nobody sees
        return thick * np.exp(-(((x - middle) / spread) ** 2)) * np.exp(np.minimum(y, 0) / 13.0)
    floor = Floor((-125, 125), (-95, 5), under)
    made = tries = 0
    while made < count and tries < count * 8:
        tries += 1
        x = middle * 0.6 + r.normal(0, 46)
        if abs(x) > 88:
            continue
        y = -min(abs(r.exponential(17)) + 4, 52)
        made += put_sheet(heap, floor, r, x, y, r.choice([0, 1.57, 3.14, 4.71]) + r.normal(0, 0.5), r.choice(["dry", "corner", "wet", "roll", "folded", "crushed", "torn"], p=[0.34, 0.24, 0.18, 0.05, 0.09, 0.07, 0.03]), wall=True, stiff=8, high=13.0)
    for _ in range(3):
        ball(heap, r, middle + r.normal(0, 45), -r.uniform(8, 40))
    kit.take([heap.object()])
    return kit.finish(PACKAGE, title="Office paper against a kerb", extra={"sheets": int(made)})


# ---------------------------------------------------------------- what people drop

def part_uv(name, u, v):
    """A share of one part of the packaging picture, v upwards."""
    x0, y0, x1, y1 = PARTS[name]
    u, v = np.clip(u, 0.01, 0.99), np.clip(v, 0.01, 0.99)
    return np.stack([x0 + (x1 - x0) * u, 1 - (y0 + (y1 - y0) * (1 - v))], -1)


class Thing:
    """One object of a few pieces, made around the origin and then pressed, turned and dropped to the ground as a whole."""

    def __init__(self):
        self.pieces = []

    def lathe(self, profile, slot, part, sides=20, v=(0, 1), u=(0, 1)):
        """Turns a profile of (radius, height) from the bottom to the top, looking outwards."""
        profile = np.array(profile, float)
        t = np.linspace(0, 2 * math.pi, sides + 1)
        p = np.stack([profile[:, :1] * np.cos(t), profile[:, :1] * np.sin(t), np.repeat(profile[:, 1:], sides + 1, 1)], -1)
        along = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(profile, axis=0), axis=1))])
        along = v[0] + (v[1] - v[0]) * along / along[-1]
        uu, vv = np.meshgrid(u[0] + (u[1] - u[0]) * t / t[-1], along)
        self.pieces.append((p, part_uv(part, uu, vv), slot, None))
        return self

    def sheet(self, p, uv, slot, back=None):
        self.pieces.append((p, uv, slot, back))
        return self

    def each(self, change):
        self.pieces = [(change(p), uv, slot, back) for p, uv, slot, back in self.pieces]
        return self

    def pressed(self, r, count, least, most, keep=0.25):
        """Pushes flat dents into it from random sides: only what lies beyond `least` to `most` of its size gives way."""
        far = np.concatenate([p.reshape(-1, 3) for p, *_ in self.pieces])
        middle = (far.min(0) + far.max(0)) / 2
        for _ in range(count):
            n = r.normal(size=3)
            n /= np.linalg.norm(n)
            limit = ((far - middle) @ n).max() * r.uniform(least, most)

            def press(p):
                over = np.maximum((p - middle) @ n - limit, 0)
                return p - (over * (1 - keep))[..., None] * n
            self.each(press)
        return self

    def put(self, heap, x, y, angle, sink=0.08, floor=None):
        low = min(p[..., 2].min() for p, *_ in self.pieces)
        base = 0.0
        if floor is not None:
            i, j = floor.cells(np.array([[x, y, 0.0]]))
            base = float(floor.high[i, j][0])
        for p, uv, slot, back in self.pieces:
            heap.grid(turn(p - np.array([0, 0, low + sink - base]), angle) + np.array([x, y, 0]), uv, slot, back=back)
        return self


def lying(r):
    """Turns a standing thing onto its side, with any of its sides down."""
    spin, way = r.uniform(0, 6.28), r.uniform(0, 6.28)
    return lambda p: tilt(turn(p, spin), way, math.pi / 2)


def cup(r, part, lid=True, crushed=0):
    t = Thing()
    t.lathe([(0, 0.5), (2.75, 0.5), (2.8, 0.0), (2.95, 0.0), (3.2, 2.2), (3.47, 4.4), (3.74, 6.6), (4.0, 8.8), (4.25, 10.8), (4.45, 10.85), (4.45, 11.15), (4.2, 11.2)], "Packaging", part, 22, v=(0.0, 1.0))
    if lid:
        t.lathe([(4.42, 10.7), (4.7, 10.75), (4.7, 11.3), (4.35, 11.45), (4.3, 11.1), (4.05, 11.1), (3.9, 12.4), (3.75, 12.5), (3.6, 12.3), (0, 12.2)], "Packaging", "cup2", 22, v=(0.93, 0.99))
    else:
        t.lathe([(4.2, 11.2), (3.9, 8.5), (3.3, 4.0), (2.8, 0.9), (0, 0.8)], "Packaging", "cup2", 22, v=(0.93, 0.99))
    if crushed:
        t.pressed(r, crushed, 0.35, 0.8, 0.12)
    return t


def can(r, part, crushed=0):
    t = Thing()
    t.lathe([(0, 0.9), (1.7, 0.6), (2.35, 0.0), (2.6, 0.05), (3.25, 1.0)], "Aluminium", part, 20)
    t.lathe([(3.25, 1.0), (3.3, 1.3), (3.3, 3.2), (3.3, 5.0), (3.3, 6.8), (3.3, 8.6), (3.3, 10.4), (3.2, 10.9), (2.8, 11.8)], "Packaging", part, 20)
    t.lathe([(2.8, 11.8), (2.72, 12.1), (2.72, 12.25), (2.55, 12.25), (2.45, 11.85), (0, 11.9)], "Aluminium", part, 20)
    if crushed == 1:  # squeezed in the middle by a hand
        k = r.uniform(0.35, 0.6)
        t.each(lambda p: p * np.stack([np.ones(p.shape[:2]), 1 - (1 - k) * np.exp(-(((p[..., 2] - 6) / 3.2) ** 2)), np.ones(p.shape[:2])], -1))
        t.pressed(r, 5, 0.55, 0.85, 0.2)
    if crushed == 2:  # trodden flat from above
        folds = r.uniform(1.6, 2.4)
        t.each(lambda p: np.stack([p[..., 0] * (1 + 0.16 * np.sin(p[..., 2] * folds + np.arctan2(p[..., 1], p[..., 0]))), p[..., 1] * (1 + 0.16 * np.sin(p[..., 2] * folds + 1)), p[..., 2] * 0.27], -1))
    return t


def bottle(r, full=False, crushed=0):
    t = Thing()
    t.lathe([(0, 0.8), (1.6, 0.3), (2.5, 0.0), (3.1, 0.5), (3.2, 1.6), (3.05, 2.6), (3.2, 3.6), (3.05, 4.6), (3.2, 5.6), (3.2, 7.0)], "Glass", "label", 18)
    t.lathe([(3.22, 7.0), (3.22, 9.7), (3.22, 12.4)], "Packaging", "label", 18)
    t.lathe([(3.2, 12.4), (3.2, 13.6), (2.9, 15.4), (2.1, 17.2), (1.35, 18.4), (1.25, 19.2)], "Glass", "label", 18)
    t.lathe([(1.6, 19.0), (1.6, 20.4), (1.45, 20.6), (0, 20.6)], "Packaging", "label", 12, v=(0.05, 0.3))
    if crushed:
        k = r.uniform(0.45, 0.7)
        t.each(lambda p: p * np.stack([np.ones(p.shape[:2]), 1 - (1 - k) * np.exp(-(((p[..., 2] - 9) / 5) ** 2)), np.ones(p.shape[:2])], -1))
        t.pressed(r, 4, 0.5, 0.85, 0.2)
    return t


def crumpled(r, part, size, slot="Packaging", flatness=1.0):
    """A wrapper or a napkin that was crushed and let go."""
    n = int(np.clip(size[0] / 2.2, 5, 9)), int(np.clip(size[1] / 2.2, 5, 10))
    p = flat(*n, size)
    q = p * np.array([r.uniform(0.55, 0.85), r.uniform(0.6, 0.9), 1])
    z = np.zeros(p.shape[:2])
    for _ in range(8):
        t = r.uniform(0, math.pi)
        d = p[..., 0] * math.cos(t) + p[..., 1] * math.sin(t) - r.uniform(-0.4, 0.4) * size[0]
        z += r.uniform(0.4, 1.3) * np.maximum(0, 1 - abs(d) / (r.uniform(0.12, 0.3) * size[0])) * r.choice([-0.6, 1])
    q[..., 2] = np.maximum(z - np.quantile(z, 0.3), 0) * 0.9 * flatness * min(size[0] / 15, 1.3)
    q[..., :2] += r.normal(0, 0.03 * size[0], p.shape[:2] + (2,))
    q = bend(q, r.uniform(0, 6.28), r.uniform(0.1, 0.35) * size[0], r.uniform(1.5, 4), 2.2)
    u, v = p[..., 0] / size[0] + 0.5, p[..., 1] / size[1] + 0.5
    uv = part_uv(part, u, v)
    return Thing().sheet(q, uv, slot, part_uv("cup2", u * 0.3 + 0.1, v * 0.05 + 0.93) if part != "napkin" else uv)


def boat(r):
    """The paper tray of a hot dog."""
    p = np.zeros((7, 6, 3))
    ys = [-8.8, -7.6, -7.0, 0, 7.0, 7.6, 8.8]
    xs = [-4.3, -3.2, -2.7, 2.7, 3.2, 4.3]
    for i, y in enumerate(ys):
        for j, x in enumerate(xs):
            up = max({0: 3.6, 1: 1.0, 5: 1.0, 6: 3.6}.get(i, 0), {0: 3.6, 1: 1.0, 4: 1.0, 5: 3.6}.get(j, 0))
            p[i, j] = (x, y, up)
    p += r.normal(0, 0.12, p.shape)
    if r.random() < 0.5:
        p[..., 2] *= r.uniform(0.25, 0.7)
        p[..., 0] *= 1.25
    u, v = p[..., 0] / 9.4 + 0.5, p[..., 1] / 18 + 0.5
    return Thing().sheet(p, part_uv("tray", u, v), "Packaging", part_uv("cup2", u * 0.3 + 0.1, v * 0.05 + 0.93))


def straw(r):
    length, sides = r.uniform(15, 21), 6
    s, t = np.linspace(0, length, 7), np.linspace(0, 2 * math.pi, sides + 1)
    turning = np.where(s > length * 0.72, r.uniform(0.3, 1.1), 0) + 0.06 * np.sin(s * 0.4 + r.uniform(0, 6))
    x = np.concatenate([[0], np.cumsum(np.cos(turning[1:]) * np.diff(s))])
    y = np.concatenate([[0], np.cumsum(np.sin(turning[1:]) * np.diff(s))])
    side = np.stack([-np.sin(turning), np.cos(turning), np.zeros_like(s)], -1)
    p = np.stack([x, y, np.zeros_like(x)], -1)[:, None] + 0.32 * (np.cos(t)[None, :, None] * side[:, None] + np.sin(t)[None, :, None] * np.array([0, 0, 1.0]))
    uu, vv = np.meshgrid(t / t[-1] * 0.12, s / length)
    return Thing().sheet(p, part_uv(r.choice(["wrap", "cup2"]), uu if r.random() < 0.5 else uu + 0.13, vv * (0.9 if r.random() < 0.7 else 0.05) + 0.02), "Packaging")


def butts(heap, r, spots):
    """Cigarette ends, lying."""
    for x, y in spots:
        length, radius, a = r.uniform(2.3, 4.2), 0.40, r.uniform(0, 6.28)
        t = np.linspace(0, 2 * math.pi, 7)
        rows = [(0.0, 0.0, 0.02), (0.0, 1.0, 0.03), (length, r.uniform(0.75, 1.0), 0.97), (length + 0.1, 0.0, 0.99)]
        p = np.stack([np.stack([np.full_like(t, s), np.cos(t) * radius * k, np.sin(t) * radius * k * 0.86 + radius * 0.8], -1) for s, k, _ in rows])
        v = np.repeat(np.array([[1 - w] for *_, w in rows]), 7, 1)
        heap.grid(turn(p, a) + np.array([x, y, 0]), part_uv("butt", np.repeat((t / 7)[None], 4, 0), v), "Packaging")


def leaflets(heap, r, spots, stems=0):
    """The small yellow leaves of the honey locust, and some of the stalks they fell from."""
    for x, y in spots:
        long, wide = r.uniform(1.7, 2.9), r.uniform(0.65, 1.0)
        u, v = np.meshgrid([-1, 0, 1], np.linspace(0, 1, 4))
        w = np.array([0.18, 1.0, 0.85, 0.12])[:, None]
        p = np.stack([u * w * wide / 2, (v - 0.5) * long, abs(u) * w * r.uniform(0.0, 0.18) + 0.06], -1)
        p = tilt(p, r.uniform(0, 6.28), r.uniform(0, 0.22))
        p[..., 2] += 0.05 - p[..., 2].min()
        heap.grid(turn(p, r.uniform(0, 6.28)) + np.array([x, y, 0]), part_uv("leaf", u * w * 0.48 + 0.5, v), "Packaging")
    for _ in range(stems):
        x, y = spots[r.integers(0, len(spots))]
        length, k, a = r.uniform(8, 15), r.uniform(-0.06, 0.06), r.uniform(0, 6.28)
        s = np.linspace(0, length, 6)
        middle = np.stack([s, k * s * s * 0.5, np.full_like(s, 0.12)], -1)
        p = np.stack([middle + np.array([0, 0.09, -0.1]), middle + np.array([0, 0, 0.1]), middle + np.array([0, -0.09, -0.1])], 0)[::-1]
        heap.grid(turn(p, a) + np.array([x, y, 0]), part_uv("plane", np.full(p.shape[:2], 0.1), np.full(p.shape[:2], 0.1)), "Packaging")


def plane_leaf(heap, r, x, y, base=0.0):
    """A dry leaf of a plane tree: five points, the edges curled."""
    size = r.uniform(5.5, 9.5)
    outline = np.array([(0, -0.55), (0.35, -0.62), (0.95, -0.42), (0.55, -0.12), (1.0, 0.28), (0.45, 0.30), (0.42, 0.52), (0.0, 1.05), (-0.42, 0.52), (-0.45, 0.30), (-1.0, 0.28), (-0.55, -0.12), (-0.95, -0.42), (-0.35, -0.62)])
    outline = outline * r.uniform(0.88, 1.1, outline.shape)
    inner = outline * 0.5
    curl = r.uniform(0.10, 0.42)
    out = np.concatenate([[[0, 0, 0]], np.c_[inner, np.full(len(inner), 0.05)], np.c_[outline * (1 - 0.25 * curl), np.linalg.norm(outline, axis=1) ** 2 * curl + r.uniform(-0.05, 0.08, len(outline))]])
    n = len(outline)
    faces = [(0, 1 + k, 1 + (k + 1) % n, 1 + (k + 1) % n) for k in range(n)]
    tri = np.array([f[:3] for f in faces] + [(1 + k, 1 + n + k, 1 + n + (k + 1) % n) for k in range(n)] + [(1 + k, 1 + n + (k + 1) % n, 1 + (k + 1) % n) for k in range(n)])
    if r.random() < 0.45:  # on its face: the rim touches the ground
        out[:, 2] = -out[:, 2]
        tri = tri[:, ::-1]
    p = out * size
    p[:, 2] += 0.06 - p[:, 2].min()
    uv = part_uv(r.choice(["plane", "plane2"]), np.r_[0.5, inner[:, 0] * 0.46 + 0.5, outline[:, 0] * 0.46 + 0.5], np.r_[0.42, inner[:, 1] * 0.5 + 0.42, outline[:, 1] * 0.5 + 0.42])
    heap.add(turn(p, r.uniform(0, 6.28)) + np.array([x, y, base]), tri, uv, "Packaging")


def bag(heap, r, x, y, angle, size=(30, 36), high=5.0):
    """A thin shopping bag, fallen together in folds, with a little air left in it."""
    n = 27
    u, v = np.meshgrid(np.linspace(-1, 1, n), np.linspace(-1, 1, n))
    rim = np.clip(1 - np.maximum(abs(u), abs(v)) ** 5, 0, 1) ** 0.5
    air = np.exp(-(((u - r.uniform(-0.4, 0.4)) / 0.5) ** 2) - ((v + r.uniform(0.0, 0.5)) / 0.55) ** 2)
    folds = np.zeros_like(u)
    for _ in range(26):  # sharp ridges that run across it, most of them from the loops downwards
        t = r.normal(0, 0.5) if r.random() < 0.65 else r.uniform(0, math.pi)
        d = u * math.cos(t) + v * math.sin(t) - r.uniform(-0.95, 0.95) + 0.06 * np.sin(v * 4 + r.uniform(0, 6))
        folds = np.maximum(folds, r.uniform(0.25, 1.0) * np.maximum(0, 1 - abs(d) / r.uniform(0.07, 0.2)) * (0.5 + 0.5 * np.sin(v * r.uniform(1, 3) + r.uniform(0, 6))))
    z = rim * (air * high * 0.75 + folds * high * 0.42 + 0.25)
    z[[0, -1], :] = z[:, [0, -1]] = -0.05
    side = 1 + 0.10 * np.sin(v * 4 + r.uniform(0, 6)) + 0.05 * np.sin(v * 11 + r.uniform(0, 6)) - 0.16 * np.clip(v, 0, 1)
    w = np.stack([u * size[0] / 2 * side, v * size[1] / 2 * (1 + 0.07 * np.sin(u * 5 + r.uniform(0, 6)) + 0.03 * np.sin(u * 13)), z], -1)
    w[..., :2] += r.normal(0, 0.22, (n, n, 2))
    uv = np.stack([u * 0.49 + 0.5, v * 0.49 + 0.5], -1)
    heap.grid(turn(w, angle) + np.array([x, y, 0]), uv, "Film")
    for way in (-1, 1):  # the two loops one carries it by
        s = np.linspace(0.1, math.pi - 0.1, 9)
        lean, tall = r.uniform(-0.5, 0.5), r.uniform(6, 9)
        middle = np.stack([way * size[0] * 0.25 + np.cos(s) * 3.0 + lean * np.sin(s) * 4, size[1] / 2 - 1.2 + np.sin(s) * tall, 0.3 + 0.5 * np.sin(s * 2.5 + way) ** 2], -1)
        out = np.stack([np.cos(s), np.sin(s), 0 * s], -1) * r.uniform(0.7, 1.3, (9, 1))
        p = np.stack([middle - out, middle + np.array([0, 0, 0.5]), middle + out * 1.1 - np.array([0, 0, 0.2])], 0)
        heap.grid(turn(p, angle) + np.array([x, y, 0]), np.stack([np.repeat(s[None] / 40, 3, 0) + 0.02, np.full((3, 9), 0.97)], -1), "Film")


def grit(heap, r, spots, small=0.2, big=0.9, slot="Silt"):
    """Small stones and crumbs, half in the ground."""
    top = np.array([(1, 0, 0), (0.4, 0.9, 0), (-0.8, 0.6, 0), (-0.8, -0.6, 0), (0.4, -0.9, 0), (0.1, 0.05, 0.75)])
    faces = np.array([(k, (k + 1) % 5, 5) for k in range(5)])
    for x, y in spots:
        size = small * (big / small) ** (r.random() ** 1.8)
        p = turn(top * r.uniform(0.7, 1.3, top.shape) * size, r.uniform(0, 6.28))
        p[:5, 2] -= 0.05
        uv = r.uniform(0, 1, 2) + p[:, :2] / 40
        corner = faces.reshape(-1)
        heap.add(p[corner] + np.array([x, y, 0]), np.arange(15).reshape(-1, 3), uv[corner], slot, True)


def litter_slots(kit, silt=True):
    kit.own("Packaging", {"color": PAGES / "Packaging_Color.jpg"}, roughness=0.55, metallic=0.0)
    kit.plain("Aluminium", "#b4b6b8", 0.34, 1.0)
    kit.own("Film", {"color": PAGES / "Bag_Color.jpg", "normal": PAGES / "Pages_Normal.jpg"}, tint=[0.86, 0.87, 0.87], roughness=0.36, metallic=0.0, normal_strength=1.3)
    paper_slots(kit)
    if silt:
        kit.use("Silt", "brown_mud_dry", 60, tint=[0.34, 0.33, 0.32], roughness=0.85)


def thrown(r, count, half, power=0.75):
    """Places in a disc that thins out towards its edge."""
    way, far = r.uniform(0, 6.28, count), half * r.uniform(0, 1, count) ** power
    return np.stack([np.cos(way) * far, np.sin(way) * far], -1)


def flyer(heap, floor, r, x, y, wall=False):
    own = flat(3, 4, (14.0, 18.1))
    p = turn(bend(own, r.uniform(0, 6.28), r.uniform(1, 5), r.uniform(5, 20), 0.8), r.uniform(0, 6.28)) + np.array([x, y, 0])
    q = floor.lay(p, 6)
    floor.mark(q)
    heap.grid(q, cell_uv("flyer", own[..., 0], own[..., 1], (14.0, 18.1)), "Paper", back=cell_uv("blank", own[..., 0], own[..., 1]))


def something(r, what):
    """One thing by its name, ready to be put down."""
    if what == "cup":
        return cup(r, r.choice(["cup", "cup2"]), lid=r.random() < 0.7).each(lying(r))
    if what == "cup standing":
        return cup(r, r.choice(["cup", "cup2"]))
    if what == "cup crushed":
        return cup(r, r.choice(["cup", "cup2"]), lid=False, crushed=9).each(lying(r))
    if what == "can":
        return can(r, r.choice(["can", "can2"])).each(lying(r))
    if what == "can crushed":
        return can(r, r.choice(["can", "can2"]), 1).each(lying(r))
    if what == "can flat":
        return can(r, r.choice(["can", "can2"]), 2)
    if what == "bottle":
        return bottle(r).each(lying(r))
    if what == "bottle crushed":
        return bottle(r, crushed=1).each(lying(r))
    if what == "chips":
        return crumpled(r, "chips", (16, 22))
    if what == "wrap":
        return crumpled(r, "wrap", (26, 28))
    if what == "napkin":
        return crumpled(r, "napkin", (r.choice([12, 16]), 16))
    if what == "tobacco":
        return crumpled(r, "tobacco", (9, 8), flatness=1.3)
    if what == "tray":
        return boat(r)
    if what == "straw":
        return straw(r)
    raise KeyError(what)


def litter(name, seed, across, things, ends=14, leaves=25, stones=60, flyers=1, sheets=3, bags=0):
    """What lies about on a pavement or a road."""
    kit, r, heap = st.Kit(name, seed), np.random.default_rng(seed), Heap()
    litter_slots(kit)
    half = across / 2
    floor = Floor((-half - 30, half + 30), (-half - 30, half + 30))
    taken = []

    def free(near, tries=60):
        for _ in range(tries):
            spot = thrown(r, 1, half - 14)[0]
            if all(np.hypot(*(spot - t[:2])) > near + t[2] for t in taken):
                break
        taken.append((*spot, near))
        return spot
    for _ in range(bags):
        bag(heap, r, *free(19), r.uniform(0, 6.28))
    for what, count in things.items():
        for _ in range(count):
            near = {"straw": 3, "tobacco": 4, "napkin": 6}.get(what.split()[0], 9)
            something(r, what).put(heap, *free(near), r.uniform(0, 6.28))
    for _ in range(flyers):
        flyer(heap, floor, r, *free(8))
    for _ in range(sheets):
        put_sheet(heap, floor, r, *free(13), r.uniform(0, 6.28), r.choice(["dry", "corner", "folded", "wet"]))
    butts(heap, r, thrown(r, ends, half))
    leaflets(heap, r, thrown(r, leaves, half), 2)
    for spot in thrown(r, leaves // 12, half - 10):
        plane_leaf(heap, r, *spot)
    grit(heap, r, thrown(r, stones, half))
    kit.take([heap.object()])
    return kit.finish(PACKAGE, title="Street litter")


def silt(heap, r, length=200, reach=27, high=1.2):
    """Dark mud and sand that the water left along a kerb. Its edge dips below the road."""
    n, m = 64, 11
    x, s = np.meshgrid(np.linspace(-length / 2, length / 2, n + 1), np.linspace(0, 1, m + 1))
    wide = reach * (0.55 + 0.25 * np.sin(x[0] * 0.045 + r.uniform(0, 6)) + 0.16 * np.sin(x[0] * 0.13 + r.uniform(0, 6)) + r.normal(0, 0.035, n + 1))
    wide *= np.clip((length / 2 - abs(x[0])) / 22, 0, 1) ** 0.6
    y = -s * wide[None] - 0.02
    z = high * np.clip(wide / reach, 0, 1) * (1 - s) ** 0.8 * (0.75 + 0.25 * np.sin(x * 0.3 + s * 5 + r.uniform(0, 6))) + r.normal(0, 0.05, x.shape)
    z = np.maximum(z, 0.02)
    z[-1], z[:, 0], z[:, -1] = -0.12, -0.12, -0.12
    p = np.stack([x, y, z], -1)[::-1]
    heap.grid(p, p[..., :2] / 60, "Silt")
    return lambda px: np.interp(px, x[0], wide)


def gutter(name, seed, things, ends=20, leaves=160, stones=150, sheets=5, flyers=1, bags=0):
    """Litter that the rain washed along a kerb: 200 along x, against y 0."""
    kit, r, heap = st.Kit(name, seed), np.random.default_rng(seed), Heap()
    litter_slots(kit)
    wide = silt(heap, r)
    floor = Floor((-125, 125), (-70, 5), lambda x, y: np.where((y > -wide(x)) & (abs(x) < 97), 0.9 * (1 + y / 30), 0.0))
    knots = [r.uniform(-75, 75) for _ in range(3)]
    taken = []

    def free(near):
        for _ in range(80):
            x = knots[r.integers(0, 3)] + r.normal(0, 13) if r.random() < 0.55 else r.uniform(-90, 90)
            if abs(x) < 92 and all(abs(x - t[0]) > near + t[1] for t in taken):
                break
        taken.append((x, near))
        return x
    for _ in range(bags):
        x = free(17)
        bag(heap, r, x, -18, r.choice([1.57, -1.57]) + r.normal(0, 0.2), size=(24, 34), high=5.5)
    for what, count in things.items():
        for _ in range(count):
            near = {"straw": 2, "tobacco": 4, "napkin": 5}.get(what.split()[0], 6)
            x = free(near)
            t = something(r, what)
            a = r.choice([0, math.pi]) + r.normal(0, 0.35) if r.random() < 0.7 else r.uniform(0, 6.28)
            reach = max(turn(p, a)[..., 1].max() for p, *_ in t.pieces)
            t.put(heap, x, -reach - 0.4 - abs(r.exponential(3.0)), a, floor=floor)
    for _ in range(sheets):
        put_sheet(heap, floor, r, r.uniform(-85, 85), -r.uniform(6, 17), r.choice([0, 1.57, 3.14, 4.71]) + r.normal(0, 0.4), r.choice(["dry", "corner", "wet", "crushed"]), wall=True, stiff=8, high=13)
    for _ in range(flyers):
        flyer(heap, floor, r, r.uniform(-85, 85), -r.uniform(12, 24))

    def along(count, deep):
        x = np.where(r.random(count) < 0.5, np.array(knots)[r.integers(0, 3, count)] + r.normal(0, 16, count), r.uniform(-97, 97, count))
        x = np.clip(x, -97, 97)
        return np.stack([x, -np.minimum(0.8 + abs(r.exponential(deep, count)), 33)], -1)
    butts(heap, r, along(ends, 7))
    before = heap.count
    leaflets(heap, r, along(leaves, 6), 6)
    for spot in along(leaves // 14, 7):
        plane_leaf(heap, r, spot[0], min(spot[1], -11), 0.5)
    grit(heap, r, along(stones, 7), 0.25, 1.1)
    for k, points in enumerate(heap.points):  # small things lie on the mud and not in it
        if points[:, 2].max() < 1.2 and len(points) < 30:
            x, y = points[:, 0].mean(), points[:, 1].mean()
            i, j = floor.cells(np.array([[x, y, 0.0]]))
            w = float(wide(x))
            if -w < y:
                heap.points[k] = points + np.array([0, 0, 0.95 * min(w / 27, 1) * (1 + y / max(w, 1)) ** 0.8])
    for points in heap.points:  # nothing sticks into the kerb
        points[:, 1] -= max(points[:, 1].max() + 0.05, 0)
    kit.take([heap.object()])
    return kit.finish(PACKAGE, title="Litter in the gutter")


def leaf_patch(name, seed, across, count, big, long=1.0):
    kit, r, heap = st.Kit(name, seed), np.random.default_rng(seed), Heap()
    litter_slots(kit, False)
    half, shape = across / 2, np.array([1, 1 / long])
    knots = thrown(r, 5, half * 0.6)
    spots = np.concatenate([thrown(r, count // 2, half), np.concatenate([k + r.normal(0, half * 0.16, (count // 10, 2)) for k in knots])])
    spots = spots[np.hypot(*spots.T) < half] * shape
    leaflets(heap, r, spots, count // 22)
    for spot in thrown(r, big, half - 10) * shape:
        plane_leaf(heap, r, *spot)
    kit.take([heap.object()])
    return kit.finish(PACKAGE, title="Autumn leaves")


def butt_patch(name, seed):
    kit, r, heap = st.Kit(name, seed), np.random.default_rng(seed), Heap()
    litter_slots(kit)
    butts(heap, r, thrown(r, 75, 60, 0.9))
    grit(heap, r, thrown(r, 160, 62, 0.8), 0.12, 0.5)
    leaflets(heap, r, thrown(r, 14, 58), 0)
    something(r, "tobacco").put(heap, 22, -14, 0.6)
    kit.take([heap.object()])
    return kit.finish(PACKAGE, title="Cigarette ends")


# ---------------------------------------------------------------- broken glass

def glass_slots(kit):
    kit.plain("GlassEdge", "#8fb5a8", 0.22)


CUBE = np.array([(-1, -1, 0), (1, -1, 0), (1, 1, 0), (-1, 1, 0), (-1, -1, 1), (1, -1, 1), (1, 1, 1), (-1, 1, 1)], float)
CUBE_SIDES = np.array([(0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)])
CUBE_TOP = np.array([(4, 5, 6, 7)])


def cubes(name, seed, heaps, single):
    """Tempered glass: it breaks into cubes of about a centimetre, in heaps below the window it was and single far around."""
    kit, r, heap = st.Kit(name, seed), np.random.default_rng(seed), Heap()
    glass_slots(kit)
    places = []
    for x, y, long, wide, high, turned, count in heaps:
        for _ in range(count):
            a, b = r.normal(0, 0.42, 2)
            z = high * math.exp(-(a * a + b * b) * 2.6) * r.uniform(0.0, 1.0) ** 0.35
            q = turn(np.array([[a * long, b * wide, 0.0]]), turned)[0]
            places.append((x + q[0], y + q[1], z))
    for x, y in thrown(r, single, 145, 0.95):
        places.append((x, y, 0.0))
    for x, y, z in places:
        size = r.uniform(0.3, 0.6)
        p = CUBE * np.array([size * r.uniform(0.7, 1.35), size * r.uniform(0.7, 1.2), r.uniform(0.45, 0.62)])
        p[:, :2] *= r.uniform(0.75, 1.15, (8, 1))
        if z > 0.3 or r.random() < 0.3:
            p = tilt(p, r.uniform(0, 6.28), r.uniform(0, 1.1 if z > 0.3 else 0.5))
            p[:, 2] -= p[:, 2].min()
        p = turn(p, r.uniform(0, 6.28)) + np.array([x, y, z - 0.03])
        for faces, slot in ((CUBE_TOP, "Glass"), (CUBE_SIDES, "GlassEdge")):
            c = faces.reshape(-1)
            heap.add(p[c], np.arange(len(c)).reshape(-1, 4), np.zeros((len(c), 2)), slot, True)
    kit.take([heap.object()])
    return kit.finish(PACKAGE, title="Broken car window", extra={"pieces": len(places)})


def shard(heap, r, outline, thick, place, top=0.0):
    """A flat piece with a green edge. `place` turns and moves its points."""
    n = len(outline)
    low, high = np.c_[outline, np.zeros(n)], np.c_[outline, np.full(n, thick)]
    p = place(np.concatenate([low, high]))
    fan = np.array([(0, k, k + 1) for k in range(1, n - 1)])
    heap.add(p[n:], fan, np.zeros((n, 2)), "Glass", True)
    heap.add(p[:n], fan[:, ::-1], np.zeros((n, 2)), "Glass", True)
    q = np.array([(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)])
    c = q.reshape(-1)
    heap.add(p[c], np.arange(len(c)).reshape(-1, 4), np.zeros((len(c), 2)), "GlassEdge", True)


def cut(outline, at, normal):
    """The two parts of a convex outline on either side of a line."""
    d = (outline - at) @ normal
    sides = []
    for sign in (1, -1):
        out = []
        for i in range(len(outline)):
            j = (i + 1) % len(outline)
            if d[i] * sign >= 0:
                out.append(outline[i])
            if d[i] * d[j] < 0:
                out.append(outline[i] + (outline[j] - outline[i]) * d[i] / (d[i] - d[j]))
        sides.append(np.array(out))
    return [q for q in sides if len(q) >= 3]


def area(outline):
    x, y = outline.T
    return abs(np.dot(x, np.roll(y, -1)) - np.dot(y, np.roll(x, -1))) / 2


def broken_pane(r, wide, high, rays, across):
    """Cracks run from where it was hit to the frame, and some from one crack to the next."""
    pieces = [np.array([(-wide / 2, -high / 2), (wide / 2, -high / 2), (wide / 2, high / 2), (-wide / 2, high / 2)])]
    hit = np.array([r.uniform(-0.3, 0.3) * wide, r.uniform(-0.3, 0.3) * high])
    for t in np.sort(r.uniform(0, math.pi, rays)):
        at, normal = hit + r.normal(0, 3.5, 2), np.array([-math.sin(t), math.cos(t)])
        pieces = [q for p in pieces for q in cut(p, at, normal)]
    out = []
    for p in pieces:
        for _ in range(r.integers(0, across + 1)):
            if area(p) < 60:
                break
            c, away = p.mean(0), p.mean(0) - hit
            t = math.atan2(away[1], away[0]) + r.normal(0, 0.45)
            halves = cut(p, c + r.normal(0, 4, 2), np.array([math.cos(t), math.sin(t)]))
            halves.sort(key=area)
            if len(halves) == 2 and area(halves[0]) > 6:
                out.append(halves[0])
            p = halves[-1]
        out.append(p)
    return [p for p in out if area(p) > 5]


def shards(name, seed, panes, across, crumbs):
    """Annealed glass of an office tower: long pointed pieces that still lie as they broke, some leaning on others, and splinters."""
    kit, r, heap = st.Kit(name, seed), np.random.default_rng(seed), Heap()
    glass_slots(kit)
    half = across / 2
    floor = Floor((-half - 30, half + 30), (-half - 30, half + 30))
    made = 0
    for x, y, wide, high, angle, rays, more, spread, thick in panes:
        pieces = broken_pane(r, wide, high, rays, more)
        for k in r.permutation(len(pieces)):
            c = pieces[k].mean(0)
            a = r.normal(0, 0.5)
            o = (pieces[k] - c) @ np.array([[math.cos(a), math.sin(a)], [-math.sin(a), math.cos(a)]])
            o = o + c * spread + r.normal(0, 5, 2)
            o = turn(np.c_[o, np.zeros(len(o))], angle)[:, :2] + (x, y)
            far = np.hypot(*o.T).max()
            if far > half:
                o = o * 1.0 - o.mean(0) * (far - half) / far
            m = o.mean(0)
            t = np.linspace(0.05, 1, 7)[:, None, None]
            ring = np.concatenate([o + (np.roll(o, -1, 0) - o) * u for u in (0, 0.25, 0.5, 0.75)])
            probe = (m + (ring - m)[None] * t).reshape(-1, 2)
            low = floor.high[floor.cells(np.c_[probe, np.zeros(len(probe))])]
            top = int(low.argmax())
            slope, base = r.normal(0, 0.004, 2), 0.0
            if low[top] > 0.1:  # it lies with one end on what is below it and with the other on the road
                way = probe[top] - m
                way = way / max(np.linalg.norm(way), 1e-6)
                s0 = ((o - m) @ way).min()
                k1 = low[top] / max((probe[top] - m) @ way - s0, 1.0)
                slope, base = way * min(k1, 0.6), -s0 * min(k1, 0.6)
            z = base + (probe - m) @ slope
            base += max((low - z).max(), -min((base + (o - m) @ slope).min(), 0), 0)
            if (base + (o - m) @ slope).max() > 10.5:
                continue

            def place(q, slope=slope, base=base, m=m):
                return np.c_[q[:, :2], q[:, 2] + base + (q[:, :2] - m) @ slope]
            shard(heap, r, o, thick, place)
            np.maximum.at(floor.high, floor.cells(np.c_[probe, np.zeros(len(probe))]), base + (probe - m) @ slope + thick + 0.03)
            made += 1
    for x, y in thrown(r, crumbs, half, 0.8):
        size = r.uniform(0.4, 2.4)
        o = np.array([(size, 0), (-size * r.uniform(0.3, 0.8), size * r.uniform(0.3, 0.7)), (-size * r.uniform(0.2, 0.9), -size * r.uniform(0.2, 0.7))])
        a, up = r.uniform(0, 6.28), r.uniform(0, 0.35)

        def place(p, a=a, up=up, x=x, y=y):
            q = tilt(p, 0.4, up)
            return turn(q - np.array([0, 0, q[:, 2].min() + 0.03]), a) + np.array([x, y, 0])
        shard(heap, r, o, r.uniform(0.4, 0.8), place)
    kit.take([heap.object()])
    return kit.finish(PACKAGE, title="Broken facade glass", extra={"pieces": made})


# ---------------------------------------------------------------- rubbish bags and what people lost

DOWNLOADS = pathlib.Path("/work/dl")
CATALOGUE = "https://sketchfab.com/3d-models/"


def grid_of(o):
    n = np.empty(len(o.data.vertices) * 3, np.float32)
    o.data.vertices.foreach_get("co", n)
    return n.reshape(-1, 3).astype(float) * 100


def shape(objects, change):
    """Puts every point of finished objects through `change` (centimetres, y away from the viewer)."""
    for o in objects:
        o.data.vertices.foreach_set("co", (change(grid_of(o)) / 100).astype(np.float32).reshape(-1))
        o.data.update()


def size_of(objects):
    p = np.concatenate([grid_of(o) for o in objects])
    return p.min(0), p.max(0)


def rest(objects, sink=0.15):
    """Middle over the origin, lowest point on the ground."""
    lo, hi = size_of(objects)
    shape(objects, lambda p: p - np.array([(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, lo[2] + sink]))


def factors_of(path):
    """What a glTF file multiplies its pictures with, by material. Blender's importer hides it."""
    data = pathlib.Path(path).read_bytes()
    j = json.loads(data[20 : 20 + int.from_bytes(data[12:16], "little")] if data[:4] == b"glTF" else data)
    out = {}
    for m in j["materials"]:
        old = m.get("extensions", {}).get("KHR_materials_pbrSpecularGlossiness")
        if old:
            metal = 1.0 if min(old.get("specularFactor", [1, 1, 1])) > 0.7 and "specularGlossinessTexture" not in old else 0.0
            out[m["name"]] = (old.get("diffuseFactor", [1, 1, 1])[:3], 1 - old.get("glossinessFactor", 1.0), metal)
        else:
            new = m.get("pbrMetallicRoughness", {})
            out[m["name"]] = (new.get("baseColorFactor", [1, 1, 1])[:3], new.get("roughnessFactor", 1.0), new.get("metallicFactor", 1.0))
    return out


def found(kit, name, path, budget, largest=1024, rename=None, change=None, **factors):
    """A model somebody else made: its pictures go beside ours, its triangles down to `budget`."""
    lib = st.lib
    objects = lib.load(path)
    folder = st.BUILT / "Street" / name
    total, slots, known = sum(lib.triangles(o) for o in objects), {}, factors_of(path)
    for o in objects:
        for s in o.material_slots:
            old = s.material
            if old.name not in slots:
                slot = (rename or {}).get(old.name) or name.replace("Lost", "") + (str(len(slots) + 1) if slots else "")
                look, files = lib.source_textures(old), {}
                for role in ("color", "normal", "orm"):
                    if look[role] is None:
                        continue
                    picture = lib.pixels(look[role]).convert("RGB")
                    if role == "orm":  # the first channel is shade, and many files leave it empty
                        a = np.asarray(picture).copy()
                        a[..., 0] = 255
                        picture = st.lib.Image.fromarray(a)
                    if change and role == "color":
                        picture = change(picture)
                    files[role] = lib.save(picture, folder, f"{slot}_{role}", 86, largest)
                base, rough, metal = known[old.name]
                more = {} if min(base) > 0.99 else {"tint": [round(float(c), 4) for c in base]}
                more.update(roughness=round(float(np.clip(rough, 0.25, 1.0)), 3), metallic=round(float(metal), 3))
                kit.own(slot, files, **{**more, **factors})
                slots[old.name] = bpy.data.materials.get(slot) or bpy.data.materials.new(slot)
            s.material = slots[old.name]
    for o in objects:
        if o.data.uv_layers and o.data.uv_layers[0].name != "UVMap":
            o.data.uv_layers[0].name = "UVMap"
        lib.slim(o, max(60, int(budget * lib.triangles(o) / total)))
    return objects


def copy_of(objects):
    out = []
    for o in objects:
        c = o.copy()
        c.data = o.data.copy()
        bpy.context.scene.collection.objects.link(c)
        out.append(c)
    return out


def board(heap, p, uv, slot, thick=0.45, back=None):
    """A sheet of cardboard through rows of points, with its cut edges."""
    rows, columns = p.shape[:2]
    heap.grid(p, uv, slot, back=uv if back is None else back, thick=thick)
    ring = [(0, j) for j in range(columns)] + [(i, columns - 1) for i in range(1, rows)] + [(rows - 1, j) for j in range(columns - 2, -1, -1)] + [(i, 0) for i in range(rows - 2, -1, -1)]
    line = np.array([p[k] for k in ring])
    du, dv = np.gradient(p, axis=1), np.gradient(p, axis=0)
    normal = np.cross(du, dv)
    normal /= np.maximum(np.linalg.norm(normal, axis=-1, keepdims=True), 1e-6)
    low = line - np.array([normal[k] for k in ring]) * thick
    heap.grid(np.stack([low, line]), np.repeat(np.array([uv[k] for k in ring])[None], 2, 0), slot, flat=True)


def carton(heap, r, wide, high, place):
    """A box folded flat: two layers, the flaps a little open."""
    for layer in range(2):
        n, m = 9, 7
        x, y = np.meshgrid(np.linspace(-wide / 2, wide / 2, n), np.array([-high / 2, -high / 2 + 11, -high / 2 + 11.6, 0, high / 2 - 11.6, high / 2 - 11, high / 2]))
        z = np.full_like(x, layer * 0.75) + r.uniform(0.3, 1.2) * np.sin(x / wide * 2.2 + r.uniform(0, 6)) + 0.6
        up = r.uniform(0.05, 0.4, 2) * (1 if layer else 0.1)
        z[0] += 11 * up[0]
        z[-1] += 11 * up[1]
        z += r.normal(0, 0.06, z.shape)
        u, v = x / wide + 0.5, y / high + 0.5
        board(heap, place(np.stack([x, y, z], -1)), part_uv("carton", u, v), "Packaging")


def bags(name, seed, places, cartons, loose):
    """Rubbish that waited for the lorry of the next morning."""
    kit, r, heap = st.Kit(name, seed), np.random.default_rng(seed), Heap()
    litter_slots(kit, False)
    first = found(kit, "Bags", pathlib.Path("/work/ph/dl/trashbag/trashbag_2k.gltf"), 4000, 2048, rename={"trashbag": "Trashbag"})
    rest(first)
    out = []
    for x, y, size, turned, lie in places:
        one = copy_of(first)
        wave, way = r.uniform(0, 6.28, 6), r.uniform(0, 6.28)

        def change(p, size=size, turned=turned, lie=lie, wave=wave, way=way, x=x, y=y):
            q = p / 28.0
            fat = 1 + 0.10 * np.sin(q[:, 2] * 1.7 + wave[0]) + 0.08 * np.sin(q[:, 0] * 2.1 + wave[1]) + 0.08 * np.sin(q[:, 1] * 2.3 + wave[2])
            p = p * np.c_[fat, fat, 1 + 0.10 * np.sin(q[:, 0] * 1.5 + wave[3])] * size
            if lie:  # tipped over: it settles and spreads on its side
                p = tilt(p, way, lie)
                p[:, 2] -= p[:, 2].min()
                sunk = 0.10 * p[:, 2].max()
                low = np.clip(1 - p[:, 2] / (sunk * 2.5), 0, 1)
                middle = p[:, :2].mean(0)
                p[:, :2] = middle + (p[:, :2] - middle) * (1 + 0.08 * low[:, None])
                p[:, 2] = np.maximum(p[:, 2] - sunk, -0.2)
            return turn(p, turned) + np.array([x, y, 0])
        shape(one, change)
        out += one
    for o in first:
        bpy.data.objects.remove(o)
    kit.take(out)
    for x, y, wide, high, angle, up, base in cartons:
        def place(p, x=x, y=y, angle=angle, up=up, base=base):
            q = tilt(p, 0.0, up)
            return turn(q - np.array([0, 0, q[..., 2].min()]), angle) + np.array([x, y, base])
        carton(heap, r, wide, high, place)
    floor = Floor((-140, 140), (-140, 100))
    for what, x, y in loose:
        something(r, what).put(heap, x, y, r.uniform(0, 6.28))
    for _ in range(5):
        put_sheet(heap, floor, r, r.uniform(-80, 80), r.uniform(-62, -48), r.uniform(0, 6.28))
    out.append(heap.object())
    back = size_of(out)[1][1] + 0.5  # all of it before the line of the kerb
    shape(out, lambda p: p - np.array([0, back, 0]))
    kit.take(out[-1:])
    return kit.finish(PACKAGE, title="Rubbish bags at the kerb", sources=[{"title": "Trashbag", "author": "Poly Haven", "licence": "CC0-1.0", "source": "https://polyhaven.com/a/trashbag", "taken_from": "https://polyhaven.com"}])


def model_of(uid):
    return DOWNLOADS / uid / f"{uid}.glb"


def by(uid, title, author, changes):
    return {"title": title, "author": author, "licence": "CC-BY-4.0", "source": CATALOGUE + uid, "changes": changes}


def real_size(objects, axis, length):
    lo, hi = size_of(objects)
    shape(objects, lambda p: p * length / (hi[axis] - lo[axis]))


def lost_shoe():
    uid = "a77f8c86090042c1973db829e3fb8b1e"
    kit = st.Kit("LostShoe", 71)
    def leather(picture):  # brown instead of nearly black, so that one sees it on a dark road
        return st.lib.Image.fromarray((np.asarray(picture).astype(float) * (2.5, 1.75, 1.25)).clip(0, 255).astype(np.uint8))
    o = found(kit, "LostShoe", model_of(uid), 5200, change=leather)
    real_size(o, 1, 27.5)
    rest(o)
    shape(o, lambda p: tilt(p, math.pi / 2, math.radians(83)))  # on its side
    rest(o, 0.3)
    shape(o, lambda p: turn(np.c_[p[:, :2], np.maximum(p[:, 2], -0.1)], 0.5))
    kit.take(o)
    return kit.finish(PACKAGE, credit=by(uid, "Worn Vagabond women Leather Boot", "Lassi Kaukonen", "One boot lying on its side, its leather brown, fewer triangles, smaller pictures."), max_texture=1024)


def two_sided(objects):
    """A thin skin that one sees from below as well: a second one that looks the other way."""
    import bmesh
    for o in objects:
        bm = bmesh.new()
        bm.from_mesh(o.data)
        more = bmesh.ops.duplicate(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:])
        faces = [g for g in more["geom"] if isinstance(g, bmesh.types.BMFace)]
        bmesh.ops.reverse_faces(bm, faces=faces)
        bm.normal_update()
        for f in faces:
            for v in f.verts:
                v.tag = True
        for v in bm.verts:
            if v.tag:
                v.co -= v.normal * 0.0004 * -1
        bm.to_mesh(o.data)
        bm.free()


def lost_umbrella():
    uid = "ca9bb8c8ffc640c6a9be8ad5f341c9c4"
    kit, r = st.Kit("LostUmbrella", 72), np.random.default_rng(72)
    o = found(kit, "LostUmbrella", model_of(uid), 9000, roughness=1.0)
    real_size(o, 0, 102)
    rest(o)
    top = size_of(o)[1][2]

    def inside_out(p):
        far, way = np.hypot(p[:, 0], p[:, 1]), np.arctan2(p[:, 1], p[:, 0])
        turned = np.clip(0.55 + 0.75 * np.cos(way - 0.6), 0, 1)  # the wind got it from one side
        cloth = np.clip((far - 6) / 6, 0, 1)
        crown = top - 6.0
        lift = (crown - p[:, 2]) * 1.45 * turned * cloth
        q = p.copy()
        q[:, 2] += np.maximum(lift, 0)
        pull = 1 - 0.18 * turned * np.clip(far / 50, 0, 1) - 0.10 * np.clip(np.sin(way * 4 + 1.0), 0, 1) * np.clip(far / 50, 0, 1)
        q[:, 0] *= pull
        q[:, 1] *= pull
        q[:, 2] += 2.2 * np.sin(way * 8 + 0.4) * np.clip(far / 50, 0, 1) ** 2
        return q
    shape(o, inside_out)
    shape(o, lambda p: tilt(p, 0.35, math.radians(108)))
    lo, hi = size_of(o)

    def settle(p):  # the rim gives way where it lies on the road
        z = p[:, 2] - lo[2]
        return np.c_[p[:, 0], p[:, 1], np.where(z < 14, z * z / 28 + 0.0 * z, z - 7.0)]
    shape(o, settle)
    two_sided(o)
    rest(o, 0.1)
    kit.take(o)
    return kit.finish(PACKAGE, credit=by(uid, "Elegant umbrella", "Araon", "Blown inside out and lying on its rim."), max_texture=1024)


def lathe_small(heap, r, profile, slot, part, x, y, sides=12, v=(0, 1), z=0.0):
    Thing().lathe(profile, slot, part, sides, v).each(lying(r)).put(heap, x, y, r.uniform(0, 6.28))


def lost_handbag():
    uid = "794260e00fa44910b073f89fbcab2885"
    kit, r, heap = st.Kit("LostHandbag", 73), np.random.default_rng(73), Heap()
    litter_slots(kit, False)
    o = found(kit, "LostHandbag", model_of(uid), 9000, roughness=0.5, tint=[0.62, 0.60, 0.60])
    real_size(o, 0, 36)
    rest(o)
    shape(o, lambda p: tilt(p, 0.0, math.radians(82)))  # on its back, the opening towards the viewer
    rest(o, 0.4)
    shape(o, lambda p: turn(np.c_[p[:, :2], np.maximum(p[:, 2], -0.1)], math.pi + 0.35))
    kit.take(o)
    lo = size_of(o)[0]
    floor = Floor((-90, 90), (-90, 60))
    front = lo[1]
    for _ in range(3):
        put_sheet(heap, floor, r, r.uniform(-24, 26), front - r.uniform(6, 26), r.uniform(0, 6.28), r.choice(["dry", "folded", "wet"]))
    lathe_small(heap, r, [(0, 0), (0.95, 0.0), (1.0, 0.1), (1.0, 3.4), (0.85, 3.5), (0.85, 5.0), (0.6, 5.1), (0.6, 6.3), (0.2, 7.0), (0, 7.0)], "Packaging", "can", -13, front - 9)  # a lipstick
    lathe_small(heap, r, [(0, 0), (1.0, 0), (1.0, 5.4), (0.7, 5.6), (0, 5.6)], "Aluminium", "can", -7, front - 15)
    lathe_small(heap, r, [(0, 0), (0.4, 0.3), (0.42, 12.0), (0.15, 13.6), (0, 13.8)], "Packaging", "cup", 17, front - 12, 8, (0.35, 0.6))  # a pen
    for k in range(9):  # coins
        Thing().lathe([(0, 0.0), (1.05, 0.0), (1.1, 0.05), (1.1, 0.14), (1.05, 0.18), (0, 0.18)], "Aluminium", "can", 12).put(heap, r.uniform(-20, 22), front - r.uniform(2, 24), 0, sink=0.02)
    for part, x, y, size in (("label", 6, front - 18, (8.6, 5.4)), ("can2", 12, front - 6, (8.6, 5.4)), ("tobacco", -21, front - 20, (11, 9.5))):  # cards and a purse
        g = flat(2, 2, size)
        g[..., 2] = 0.12 if part != "tobacco" else 2.0
        p = turn(g, r.uniform(0, 6.28)) + np.array([x, y, 0])
        board(heap, p, part_uv(part, g[..., 0] / size[0] + 0.5, g[..., 1] / size[1] + 0.5), "Packaging", 0.1 if part != "tobacco" else 2.0)
    for k in range(3):  # keys on a ring
        a = 0.5 + k * 0.5
        g = np.array([[(0.4, -0.35, 0.3), (5.2, -0.30, 0.2)], [(0.4, 0.35, 0.3), (5.2, 0.30, 0.2)]])
        board(heap, turn(g, a) + np.array([24, front - 14, 0.1 + 0.22 * k]), np.zeros((2, 2, 2)), "Aluminium", 0.18)
        Thing().lathe([(0, 0.0), (1.2, 0.0), (1.2, 0.2), (0, 0.2)], "Aluminium", "can", 10).each(lambda p, a=a, k=k: p + np.array([math.cos(a) * 1.0, math.sin(a) * 1.0, 0.22 * k])).put(heap, 24, front - 14, 0, sink=-0.05 - 0.22 * k)
    crumpled(r, "napkin", (18, 18)).put(heap, -28, front - 6, 0.7)
    kit.take([heap.object()])
    return kit.finish(PACKAGE, credit=by(uid, "purse", "gunoghlu", "Lying on its back with things of our own spilled in front of it, fewer triangles, smaller pictures."), max_texture=1024)


def lost_briefcase():
    uid = "2b576e4feafc42cb9064d0e8724dc54e"
    kit, r, heap = st.Kit("LostBriefcase", 74), np.random.default_rng(74), Heap()
    paper_slots(kit)
    o = found(kit, "LostBriefcase", model_of(uid), 7000, rename={"Team3_Sanchez_BriefcaseLeather": "Leather", "Team3_Sanchez_BriefcaseLocks": "Locks"})
    real_size(o, 1, 44)
    rest(o)
    shape(o, lambda p: tilt(p, math.pi / 2, math.pi / 2))
    rest(o)
    shape(o, lambda p: turn(p, 0.9))
    kit.take(o)
    floor = Floor((-110, 110), (-110, 110))
    for k in range(9):
        a = r.uniform(3.6, 5.8)
        d = r.uniform(38, 68)
        put_sheet(heap, floor, r, math.cos(a) * d, math.sin(a) * d, r.uniform(0, 6.28))
    kit.take([heap.object()])
    return kit.finish(PACKAGE, credit=by(uid, "Briefcase", "Bryan", "Lying flat with papers of our own beside it, smaller pictures."), max_texture=1024)


def lost_pram():
    uid = "2d5a44bcd0f64721a1aee3f1ab4f278f"
    kit = st.Kit("LostPram", 75)
    o = found(kit, "LostPram", model_of(uid), 8000)
    real_size(o, 2, 92)
    rest(o)
    shape(o, lambda p: tilt(p, math.pi / 2, math.radians(91)))
    rest(o, 0.2)
    shape(o, lambda p: turn(p, 0.7))
    kit.take(o)
    return kit.finish(PACKAGE, credit=by(uid, 'Stroller "Malvina" (USSR)', "finirpar", "Tipped over on its side, smaller pictures."), max_texture=2048)


def rounded(wide, long, radius, corner=5):
    pts = []
    for cx, cy, a0 in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
        for k in range(corner + 1):
            a = math.radians(a0 + 90 * k / corner)
            pts.append((cx * (wide / 2 - radius) + math.cos(a) * radius, cy * (long / 2 - radius) + math.sin(a) * radius))
    return np.array(pts)


def lost_phone():
    """It still rings. The glass has a crack."""
    kit, heap = st.Kit("LostPhone", 76), Heap()
    kit.own("Screen", {"color": PAGES / "Screen_Color.jpg", "emissive": PAGES / "Screen_Color.jpg"}, glow=[1.0, 1.0, 1.0], roughness=0.08, metallic=0.0)
    kit.plain("PhoneBody", "#1b1d20", 0.32, 0.0)
    rings = [(0.94, 0.0), (1.0, 0.08), (1.0, 0.70), (0.97, 0.80), (0.945, 0.82)]
    base = rounded(7.4, 15.4, 1.1)
    n = len(base)
    rows = []
    for k, z in rings:
        inset = (1 - k) * 3.7
        q = rounded(7.4 - 2 * inset, 15.4 - 2 * inset, max(1.1 - inset, 0.3))
        rows.append(np.c_[q, np.full(n, z)])
    p = np.stack([np.concatenate([row, row[:1]]) for row in rows])
    heap.grid(p, np.zeros(p.shape[:2] + (2,)), "PhoneBody")
    top = p[-1][:-1]
    fan = np.array([(0, k, k + 1) for k in range(1, n - 1)])
    heap.add(top, fan, np.c_[top[:, 0] / 7.0 + 0.5, top[:, 1] / 15.0 + 0.5], "Screen", True)
    kit.take([heap.object()])
    return kit.finish(PACKAGE, title="A phone that still rings", max_texture=1024)


def lost_folder():
    kit, r, heap = st.Kit("LostFolder", 77), np.random.default_rng(77), Heap()
    paper_slots(kit)
    kit.plain("Manila", "#c3a066", 0.72)
    floor = Floor((-90, 90), (-90, 90))
    under = flat(8, 5, (47, 30))
    under[..., 2] = 0.12 + np.maximum(abs(under[..., 0]) - 4, 0) ** 1.5 * np.where(under[..., 0] < 0, 0.03, 0.004)
    under = turn(under, 0.25)
    board(heap, under, np.zeros(under.shape[:2] + (2,)), "Manila", 0.1)
    floor.mark(under)
    for k in range(14):  # they slide out one after another
        step = k ** 1.25 * 2.1
        put_sheet(heap, floor, r, 9 + step * math.cos(-0.5), 1 + step * math.sin(-0.5), 0.25 + r.normal(0, 0.05 + 0.03 * k), "wet" if k % 3 else "dry", stiff=14)
    for _ in range(4):
        put_sheet(heap, floor, r, r.uniform(30, 62), r.uniform(-52, -8), r.uniform(0, 6.28))
    kit.take([heap.object()])
    return kit.finish(PACKAGE, title="A folder whose papers slid out")


def lost_cup_tray():
    kit, r, heap = st.Kit("LostCupTray", 78), np.random.default_rng(78), Heap()
    litter_slots(kit, False)
    kit.plain("Pulp", "#8b8072", 0.9)
    kit.plain("Coffee", "#1a0f08", 0.05)
    n = 33
    x, y = np.meshgrid(np.linspace(-10.5, 10.5, n), np.linspace(-10.5, 10.5, n))
    z = np.full_like(x, 4.2)
    for cx in (-5, 5):
        for cy in (-5, 5):
            d = np.hypot(x - cx, y - cy)
            z = np.minimum(z, 0.6 + 3.6 * np.clip((d - 3.1) / 0.9, 0, 1) ** 0.8)
    edge = np.maximum(abs(x), abs(y))
    z = np.where(edge > 9.9, 0.1, z) + r.normal(0, 0.05, z.shape)
    tray = np.stack([x * np.where(edge > 9.9, 1.05, 1), y * np.where(edge > 9.9, 1.05, 1), z], -1)
    heap.grid(turn(tray, 0.4), np.zeros((n, n, 2)), "Pulp")
    t = np.linspace(0, 2 * math.pi, 41)[:-1]
    for px, py, size in ((-24, -15, 15), (-37, -21, 7), (13, -26, 9)):  # what was in them
        rim = size * (1 + 0.22 * np.sin(t * 2 + px) + 0.12 * np.sin(t * 5 + py) + 0.06 * np.sin(t * 9))
        ring = [np.c_[np.cos(t) * rim * k * 1.35, np.sin(t) * rim * k * 0.8, np.full(40, h)] for k, h in ((1.0, -0.03), (0.985, 0.07), (0.94, 0.12))]
        pts = np.concatenate(ring + [[[0, 0, 0.13]]]) + np.array([px, py, 0])
        q = [(a * 40 + k, a * 40 + (k + 1) % 40, (a + 1) * 40 + (k + 1) % 40, (a + 1) * 40 + k) for a in range(2) for k in range(40)]
        heap.add(pts, np.array(q), np.zeros((len(pts), 2)), "Coffee")
        heap.add(pts[80:], np.array([(k, (k + 1) % 40, 40) for k in range(40)]), np.zeros((41, 2)), "Coffee")
    inside = turn(np.array([[5.0, 5.0, 0]]), 0.4)[0]
    cup(r, "cup").put(heap, inside[0], inside[1], 1.0, sink=-0.6)
    cup(r, "cup", lid=False).each(lambda p: tilt(p, 0.9, math.pi / 2 + 0.03)).put(heap, -13, -17, 0.6)
    cup(r, "cup").each(lying(r)).put(heap, 22, -20, 2.0)
    Thing().lathe([(4.42, 0.0), (4.7, 0.05), (4.7, 0.6), (4.35, 0.75), (4.3, 0.4), (4.05, 0.4), (3.9, 1.7), (3.75, 1.8), (3.6, 1.6), (0, 1.5)], "Packaging", "cup2", 22, v=(0.93, 0.99)).put(heap, -4, -28, 0)
    for k in range(3):
        crumpled(r, "napkin", (14, 14)).put(heap, r.uniform(12, 34), r.uniform(-6, 12), r.uniform(0, 6))
    kit.take([heap.object()])
    return kit.finish(PACKAGE, title="Coffee for four")


MODELS = {
    "PapersA": lambda: papers("PapersA", 11, 300, 62, stacks=1),
    "PapersB": lambda: papers("PapersB", 12, 220, 26, wet=1.4, balls=1),
    "PapersC": lambda: papers("PapersC", 13, 290, 24, wet=0.7, balls=2, clumped=0.2),
    "PapersD": lambda: papers("PapersD", 14, 150, 17, stacks=1, balls=0),
    "PapersE": lambda: papers("PapersE", 15, 300, 150, stacks=2, balls=4, deep=3.0, clumped=0.55),
    "PapersF": lambda: papers("PapersF", 16, 300, 30, wet=2.5, balls=1, long=2.6),
    "PapersDriftA": lambda: drift("PapersDriftA", 21, 70),
    "PapersDriftB": lambda: drift("PapersDriftB", 22, 45, 3.5),
    "PapersDriftC": lambda: drift("PapersDriftC", 23, 95, 6.5),
    "LitterA": lambda: litter("LitterA", 31, 200, {"cup": 2, "cup standing": 1, "can crushed": 1, "bottle": 1, "wrap": 1, "napkin": 4, "chips": 1, "straw": 2, "tray": 1, "tobacco": 1}),
    "LitterB": lambda: litter("LitterB", 32, 180, {"cup crushed": 2, "can": 1, "can flat": 2, "napkin": 3, "chips": 2, "straw": 1, "tobacco": 2}, bags=1, flyers=2),
    "LitterC": lambda: litter("LitterC", 33, 220, {"bottle": 1, "bottle crushed": 1, "cup": 1, "tray": 2, "wrap": 2, "napkin": 6, "straw": 3, "can": 1}, sheets=5, flyers=1),
    "LitterD": lambda: litter("LitterD", 34, 130, {"cup": 1, "napkin": 2, "tobacco": 1, "can crushed": 1, "straw": 1}, ends=8, leaves=14, stones=40, flyers=1, sheets=2),
    "LitterGutterA": lambda: gutter("LitterGutterA", 41, {"cup": 2, "can crushed": 1, "bottle": 1, "napkin": 3, "wrap": 1, "straw": 2, "tobacco": 1}),
    "LitterGutterB": lambda: gutter("LitterGutterB", 42, {"cup crushed": 2, "can": 1, "chips": 2, "napkin": 2, "straw": 1, "tray": 1}, bags=1, leaves=240, sheets=3, flyers=0),
    "LitterGutterC": lambda: gutter("LitterGutterC", 43, {"cup": 1, "bottle crushed": 1, "napkin": 2, "tobacco": 1}, leaves=330, stones=220, sheets=8),
    "LeavesA": lambda: leaf_patch("LeavesA", 51, 220, 640, 10),
    "LeavesB": lambda: leaf_patch("LeavesB", 52, 260, 420, 26, 1.7),
    "ButtsA": lambda: butt_patch("ButtsA", 53),
    "GlassCubesA": lambda: cubes("GlassCubesA", 61, [(-20, 5, 70, 16, 3.2, 0.2, 800), (45, -18, 28, 14, 2.0, 1.1, 260)], 480),
    "GlassCubesB": lambda: cubes("GlassCubesB", 62, [(0, 0, 34, 28, 1.2, 0.0, 420)], 760),
    "GlassShardsA": lambda: shards("GlassShardsA", 63, [(-15, 10, 130, 90, 0.3, 11, 2, 1.25, 0.8)], 240, 260),
    "GlassShardsB": lambda: shards("GlassShardsB", 64, [(-20, 0, 120, 90, 0.9, 12, 2, 1.0, 0.8), (22, 8, 110, 80, -0.5, 10, 2, 0.95, 1.0)], 200, 380),
    "BagsA": lambda: bags("BagsA", 65, [(-48, -30, 1.12, 0.4, 0), (4, -28, 1.25, 2.1, 0), (55, -32, 1.05, 4.0, 1.35), (-22, -62, 0.95, 1.2, 1.5)],
                          [(92, -26, 70, 52, 0.2, 0.0, 0.0), (90, -30, 62, 48, 0.32, 0.03, 2.4)], [("cup crushed", 22, -70), ("napkin", 40, -66), ("can", 62, -68)]),
    "BagsB": lambda: bags("BagsB", 66, [(-30, -30, 1.2, 3.0, 0), (28, -30, 1.02, 5.2, 1.2)], [(-84, -32, 80, 56, -0.15, 0.0, 0.0), (-80, -30, 66, 50, 0.08, 0.02, 2.2), (-86, -28, 58, 44, -0.3, 0.05, 4.4)], [("wrap", 2, -66), ("cup", -14, -70)]),
    "LostShoe": lost_shoe,
    "LostUmbrella": lost_umbrella,
    "LostHandbag": lost_handbag,
    "LostPhone": lost_phone,
    "LostFolder": lost_folder,
    "LostPram": lost_pram,
    "LostCupTray": lost_cup_tray,
    "LostBriefcase": lost_briefcase,
}


if __name__ == "__main__":
    wanted = sys.argv[1:]
    for model, build in MODELS.items():
        if not wanted or any(model.startswith(w) for w in wanted):
            build()
