"""Builds the trees of the streets. Each grows into a given crown: branches reach for points in the air, take the nearest, and
part where two are as near ("space colonization"). A branch is as thick as all it carries. Runs in Blender's Python.

    python Tools/assets/street/build_furniture_trees.py [name ...]

Origin on the ground at the foot. Leaves are cards with a sprig cut out of one sheet that is drawn here as well; what hangs in the
middle of a crown is mostly bare, as in the shade of a real one. Slots: `Bark`, `Leaves`.
"""
import hashlib
import math
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import street_lib as street  # first: it brings Blender
from street_lib import bpy

import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy.spatial import cKDTree

PACKAGE = "furniture_trees"
PICTURES = street.BUILT / "Street" / "TreePictures"
SHEET, CELLS = 1024, 2  # pixels of the sheet of sprigs, sprigs along a side


# ---------------------------------------------------------------- the sprigs

def _pear(length, half):
    """The outline of an oval leaf with a drawn out tip, from the stalk (0, 0) along +y."""
    t = np.linspace(0, 1, 22)
    wide = half * np.sin(np.pi * t ** 0.72) ** 0.85 * (1 - 0.35 * t ** 4)
    return np.concatenate([np.stack([wide, t * length], -1), np.stack([-wide, t * length], -1)[::-1]])


def _plane(length, half):
    """The five pointed lobes of a plane tree's leaf."""
    tips = [(-1.0, 0.18), (-0.62, 0.30), (-0.92, 0.62), (-0.36, 0.62), (-0.20, 0.80), (0.0, 1.0)]
    right = [(0.10, 0.02), *[(-x, y) for x, y in tips]]
    points = [(x * half, y * length) for x, y in right] + [(x * half, y * length) for x, y in reversed(tips[:-1])] + [(-0.10 * half, 0.02 * length)]
    out = []
    for a, b in zip(points, points[1:] + points[:1]):  # the edges between the points swing inwards a little
        for k in range(4):
            u = k / 4
            out.append(((a[0] + (b[0] - a[0]) * u) * (1 - 0.10 * math.sin(math.pi * u)), a[1] + (b[1] - a[1]) * u))
    return np.array(out)


SPECIES = {  # leaf outline, length and half width of a leaf in cm, cm between leaves on a twig, cm that a card shows, colours of leaf and vein
    "Pear": (_pear, 7.4, 2.75, 2.7, 38.0, "#4d6a2c", "#8c9f58"),
    "Plane": (_plane, 14.0, 7.8, 5.6, 58.0, "#566f33", "#97a562"),
    "Box": (_pear, 3.4, 1.15, 1.3, 19.0, "#40592a", "#6d8547")}  # a hedge


def twigs(random, size, length):
    """The wood of a sprig as lines in cm: a stem with side twigs that fills a square of `size` and leaves room for the leaves."""
    room = size - length * 1.05
    bend = random.uniform(-0.12, 0.12)
    line = lambda foot, way, long, curl: np.array([foot + long * np.array((math.sin(way + curl * u) * u, math.cos(way + curl * u) * u)) for u in np.linspace(0, 1, 12)])  # noqa: E731
    out = [line(np.array((0.0, 0.0)), bend, room * 0.92, -bend * 1.5)]
    side = random.choice((-1, 1))
    for t in (0.16, 0.34, 0.50, 0.68):
        side = -side
        foot = out[0][int(t * 11)]
        reach = min(size * 0.5 - length * 0.55, room * (0.62 - 0.42 * t))
        way = bend + side * math.radians(random.uniform(44, 62) - 18 * t)
        out.append(line(foot, way, reach / max(abs(math.sin(way)), 0.5) * random.uniform(0.80, 1.0), -side * 0.35))
    return out


def sheet(species):
    """Draws the four sprigs of a kind of tree: colour, normal, cut-out. Returns the paths."""
    outline, length, half, apart, size, green, vein = SPECIES[species]
    random = np.random.default_rng(len(species))
    fine, cell = 3, SHEET // CELLS
    n = cell * fine
    px = n / size
    colour, normal, mask = (Image.new(mode, (SHEET, SHEET), fill) for mode, fill in (("RGB", green), ("RGB", (128, 128, 255)), ("L", 0)))
    base, light = np.array(street.lib.rgb(green)), np.array(street.lib.rgb(vein))
    srgb = lambda c: tuple(int(round(255 * (12.92 * v if v < 0.0031308 else 1.055 * v ** (1 / 2.4) - 0.055))) for v in np.clip(c, 0, 1))  # noqa: E731
    at = lambda p: [(n / 2 + x * px, n - 3 - y * px) for x, y in p]  # noqa: E731
    for k in range(CELLS * CELLS):
        pics = [Image.new("RGB", (n, n), green), Image.new("RGB", (n, n), (128, 128, 255)), Image.new("L", (n, n), 0)]
        draws = [ImageDraw.Draw(p) for p in pics]
        wood, hung = twigs(random, size, length), []
        for w, line in enumerate(wood):
            for draw, fill in zip(draws, (srgb(np.array((0.075, 0.055, 0.03))), (128, 128, 255), 255)):
                draw.line(at(line), fill=fill, width=max(int((0.5 if w == 0 else 0.32) * px), 2))
            run = np.linalg.norm(np.diff(line, axis=0), axis=1).sum()
            count = max(int(run / apart), 2)
            for i in range(count + 1):
                t = (0.10 if w else 0.16) + (0.90 if w else 0.84) * i / count
                spot = t * (len(line) - 1)
                j = min(int(spot), len(line) - 2)
                foot, along = line[j] + (line[j + 1] - line[j]) * (spot - j), line[j + 1] - line[j]
                side = 0 if i == count else 1 if i % 2 else -1
                hung.append((foot, math.atan2(*along) + side * math.radians(random.uniform(36, 74)) + random.uniform(-0.12, 0.12)))
        random.shuffle(hung)
        for foot, way in hung:
            long, wide = length * random.uniform(0.72, 1.06), half * random.uniform(0.55, 1.05)  # some are seen from the side
            along = np.array((math.sin(way), math.cos(way)))
            across = np.array((along[1], -along[0]))
            stalk = 0.14 * length
            leaf = outline(long, wide)
            place = lambda p: foot + along * (p[:, 1:2] + stalk) + across * p[:, :1]  # noqa: B023,E731
            all_ = place(leaf)  # a leaf at the rim is pushed back onto the card
            foot = foot - (max(all_[:, 0].max() - size / 2 + 0.2, 0) + min(all_[:, 0].min() + size / 2 - 0.2, 0), max(all_[:, 1].max() - size + 0.4, 0) + min(all_[:, 1].min() - 0.2, 0))
            shade = random.uniform(0.66, 1.2)
            tone = base * shade * (1 + random.uniform(-0.12, 0.12) * np.array((1.0, 0.2, -0.4)))
            lean = np.array((random.uniform(-0.4, 0.4), random.uniform(-0.4, 0.4)))
            for part, s in ((leaf[leaf[:, 0] >= -1e-9], 1), (leaf[leaf[:, 0] <= 1e-9], -1)):
                points = at(place(np.concatenate([part, [(0, 0)]]) if s > 0 else np.concatenate([[(0, 0)], part])))
                draws[0].polygon(points, fill=srgb(tone * (1.0 + 0.12 * s)))
                nx, ny = across * 0.30 * s + lean
                nz = 1 / math.sqrt(1 + nx * nx + ny * ny)
                draws[1].polygon(points, fill=tuple(int(round(127.5 + 127.5 * v)) for v in (nx * nz, ny * nz, nz)))
                draws[2].polygon(points, fill=255)
            rib = place(np.array([(0, -stalk), (0, long * 0.94)]))
            draws[0].line(at(rib), fill=srgb(light * shade), width=max(int(0.16 * px), 1))
            draws[2].line(at(place(np.array([(0, -stalk), (0, 0.5)]))), fill=255, width=max(int(0.24 * px), 2))
        for whole, part in zip((colour, normal, mask), pics):
            whole.paste(part.resize((cell, cell), Image.LANCZOS if whole is not normal else Image.BOX), (k % CELLS * cell, k // CELLS * cell))
    # Colour goes on past the outline, so that far away no light edge is mixed in.
    spread = colour.filter(ImageFilter.GaussianBlur(9))
    colour = Image.composite(colour, spread, mask.point(lambda v: 255 if v > 90 else 0))
    PICTURES.mkdir(parents=True, exist_ok=True)
    paths = {}
    for role, picture in (("color", colour), ("normal", normal), ("mask", mask)):
        paths[role] = PICTURES / f"{species}_{role}.jpg"
        picture.save(paths[role], quality=90)
    return paths


# ---------------------------------------------------------------- growing

def smooth(values, random, count):
    """A closed curve that changes slowly: `count` random values and what lies between them."""
    knots = random.uniform(-1, 1, count)
    x = np.asarray(values) / (2 * np.pi) * count
    i = np.floor(x).astype(int)
    u = x - i
    u = u * u * (3 - 2 * u)
    return knots[i % count] * (1 - u) + knots[(i + 1) % count] * u


class Crown:
    """The space a tree fills: radius `wide` where it is widest, from z `low` to `high`. `belly` is how far up that is, 0 to 1."""

    def __init__(self, random, low, high, wide, belly=0.4, lobes=0.18, square=1.0, off=(0, 0)):
        self.low, self.high, self.wide, self.belly, self.lobes, self.square, self.off = low, high, wide, belly, lobes, square, off
        self.bumps = [(random.uniform(0, 6.28), np.random.default_rng(int(random.integers(1 << 30)))) for _ in range(5)]
        self.curves = [np.random.default_rng(int(random.integers(1 << 30))).uniform(-1, 1, 7) for _ in range(6)]

    def reach(self, way, z):
        """How far the crown goes in the direction `way` at the height z."""
        t = np.clip((z - self.low) / (self.high - self.low), 0, 1)
        u = np.where(t < self.belly, 0.5 * t / self.belly, 0.5 + 0.5 * (t - self.belly) / (1 - self.belly))
        r = self.wide * np.sin(np.pi * u) ** (0.62 * self.square)
        rows = t * (len(self.curves) - 1)
        i = np.minimum(rows.astype(int), len(self.curves) - 2)
        f = rows - i
        x = np.asarray(way) % (2 * np.pi) / (2 * np.pi) * 7
        k, v = np.floor(x).astype(int), x - np.floor(x)
        v = v * v * (3 - 2 * v)
        knots = np.array(self.curves)
        bump = lambda row: knots[row, k % 7] * (1 - v) + knots[row, (k + 1) % 7] * v  # noqa: E731
        return r * (1 + self.lobes * (bump(i) * (1 - f) + bump(i + 1) * f))

    def middle(self, z):
        t = np.clip((np.asarray(z) - self.low) / (self.high - self.low), 0, 1)
        return np.stack([t * self.off[0], t * self.off[1]], -1)

    def depth(self, p):
        """0 on the axis, 1 on the surface."""
        d = p[:, :2] - self.middle(p[:, 2])
        return np.hypot(*d.T) / np.maximum(self.reach(np.arctan2(d[:, 1], d[:, 0]), p[:, 2]), 1.0)

    def points(self, random, count, shell=0.72):
        out = []
        while sum(map(len, out)) < count:
            z = random.uniform(self.low, self.high, 4000)
            way, r = random.uniform(0, 2 * np.pi, 4000), self.wide * 1.3 * np.sqrt(random.uniform(0, 1, 4000))
            p = np.stack([r * np.cos(way), r * np.sin(way), z], -1)
            p[:, :2] += self.middle(z)
            deep = self.depth(p)
            out.append(p[(deep < 1) & (random.uniform(0, 1, 4000) < (1 - shell) + shell * np.clip(deep, 0, 1) ** 2)])
        return np.concatenate(out)[:count]


def grow(random, trunk, crown, aims, step=11.0, kill=24.0, see=130.0, up=0.10, rounds=260):
    """Branches from the trunk (points from the ground up) towards the aims. Returns points and, for each, the one it grew from."""
    points = [np.array(p, float) for p in trunk]
    parent = [i - 1 for i in range(len(trunk))]
    aims = np.array(aims)
    ready = max(i for i, p in enumerate(points) if p[2] <= crown.low) if len(points) > 1 else 0
    tried = {}
    for turn in range(rounds):
        tree = cKDTree(np.array(points[ready:]))
        far, near = tree.query(aims, distance_upper_bound=see if turn > 6 else see * 2.2)
        aims, near, far = aims[far > kill], near[far > kill], far[far > kill]
        if not len(aims):
            break
        seen = np.isfinite(far)
        if not seen.any():
            break
        pull = {}
        nodes = np.array(points)
        for a, n in zip(aims[seen], near[seen] + ready):
            d = a - nodes[n]
            pull.setdefault(int(n), []).append(d / np.linalg.norm(d))
        grown = 0
        for n, ways in pull.items():
            way = np.mean(ways, 0)
            if parent[n] >= 0:  # wood does not turn sharply
                last = nodes[n] - nodes[parent[n]]
                way = way + 0.45 * last / max(np.linalg.norm(last), 1e-6)
            way = way + (0, 0, up) + random.normal(0, 0.10, 3)
            way /= max(np.linalg.norm(way), 1e-6)
            q = nodes[n] + way * step
            if any(np.dot(way, w) > 0.985 for w in tried.get(n, ())) or len(tried.get(n, ())) > 3:
                continue
            tried.setdefault(n, []).append(way)
            points.append(q)
            parent.append(n)
            grown += 1
        if not grown:
            break
    return np.array(points), np.array(parent)


def thickness(points, parent, tip=0.42, power=2.15, foot=None):
    """A branch is as thick as those it carries. `foot` is the radius wanted at the ground."""
    total = np.zeros(len(points))
    children = np.zeros(len(points), int)
    for i in range(len(points) - 1, 0, -1):
        if children[i] == 0:
            total[i] = tip ** power
        total[parent[i]] += total[i]
        children[parent[i]] += 1
    r = total ** (1 / power)
    if foot:
        k = math.log(foot / tip) / math.log(r[0] / tip)
        r = tip * (r / tip) ** k
    return r, children


def chains(points, parent, radius):
    """The tree as lines from where they leave another to their end, the thickest first."""
    best = np.full(len(points), -1)
    for i in range(1, len(points)):
        p = parent[i]
        if best[p] < 0 or radius[i] > radius[best[p]]:
            best[p] = i
    out = []
    for i in range(len(points)):
        if i == 0 or best[parent[i]] != i:
            line = [i]
            while best[line[-1]] >= 0:
                line.append(best[line[-1]])
            out.append(([parent[i]] if i else []) + line)
    return out


def fair(line, times=2):
    """Takes the zigzag out of a line and keeps its ends."""
    p = line.copy()
    for _ in range(times):
        p[1:-1] = 0.5 * p[1:-1] + 0.25 * (p[:-2] + p[2:])
    return p


def thinned(p, r, loose=0.22, longest=48.0):
    """The points of a line that are needed to keep its shape to a part of its thickness."""
    keep, start = [0], 0
    for end in range(2, len(p)):
        chord = p[end] - p[start]
        size = np.linalg.norm(chord)
        off = np.linalg.norm(np.cross(p[start + 1:end] - p[start], chord / max(size, 1e-6)), axis=1).max() if end - start > 1 else 0
        if off > loose * r[start] + 0.12 or size > longest or r[end] < 0.72 * r[start]:
            keep.append(end - 1)
            start = end - 1
    return sorted({*keep, len(p) - 1})


class Mesh:
    """Triangles from numbers, with normals that are given and not worked out."""

    def __init__(self):
        self.points, self.normals, self.uv, self.faces, self.slot, self.count = [], [], [], [], [], 0

    def add(self, points, normals, uv, faces, slot):
        self.points.append(points)
        self.normals.append(normals)
        self.uv.append(uv)
        self.faces.append(np.asarray(faces) + self.count)
        self.slot.append(np.full(len(faces), slot))
        self.count += len(points)

    def tube(self, p, r, tile, slot=0, foot=0.0, random=None):
        """A pipe along the points. `foot` lets it spread into roots at its beginning."""
        n = len(p)
        sides = int(np.clip(round(2.5 + 1.35 * r.max()), 3, 18))
        way = np.gradient(p, axis=0)
        way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-6)
        side = np.cross(way[0], (0.3, 1.0, 0.2) if abs(way[0][2]) > 0.8 else (0, 0, 1.0))
        side /= np.linalg.norm(side)
        rows, outs, uvs, along = [], [], [], 0.0
        turn = np.linspace(0, 2 * np.pi, sides + 1)
        roots = random.uniform(0, 6.28, 2) if foot else None
        for i in range(n):
            side = side - way[i] * np.dot(side, way[i])
            side /= np.linalg.norm(side)
            other = np.cross(way[i], side)
            out = np.cos(turn)[:, None] * side + np.sin(turn)[:, None] * other
            wide = np.full(sides + 1, r[i])
            if foot:
                near = math.exp(-max(p[i][2], 0) / 16.0)
                wide = wide * (1 + foot * near * (0.55 + 0.45 * np.cos(5 * turn + roots[0]) + 0.25 * np.cos(3 * turn + roots[1])))
            if i:
                along += np.linalg.norm(p[i] - p[i - 1])
            rows.append(p[i] + out * wide[:, None])
            outs.append(out)
            uvs.append(np.stack([turn / (2 * np.pi) * max(round(2 * np.pi * r[0] / tile * 2) / 2, 0.5), np.full(sides + 1, along / tile)], -1))
        k = (np.arange(n - 1)[:, None] * (sides + 1) + np.arange(sides)).ravel()
        s = sides + 1
        faces = np.concatenate([np.stack([k, k + 1, k + s + 1], -1), np.stack([k, k + s + 1, k + s], -1)])
        self.add(np.concatenate(rows), np.concatenate(outs), np.concatenate(uvs), faces, slot)
        end = len(self.points) - 1  # the tip is closed to a point
        tip = p[-1] + way[-1] * r[-1] * 1.5
        first = (n - 1) * s
        self.points[end] = np.concatenate([self.points[end], [tip]])
        self.normals[end] = np.concatenate([self.normals[end], [way[-1]]])
        self.uv[end] = np.concatenate([self.uv[end], [(0, along / tile)]])
        close = np.stack([first + np.arange(sides), first + np.arange(1, s), np.full(sides, n * s)], -1) + self.count - n * s
        self.faces.append(close)
        self.slot.append(np.full(sides, slot))
        self.count += 1

    def cards(self, foot, along, face, long, cell, fold, normal, slot=1):
        """Sprigs: from `foot` in the direction `along`, showing `face`, `long` cm, each folded a little along its stem."""
        across = np.cross(along, face)
        across /= np.linalg.norm(across, axis=1, keepdims=True)
        half, m = long[:, None] / 2, len(foot)
        lift = face * half * np.sin(fold)[:, None]
        wing = across * half * np.cos(fold)[:, None]
        corners = np.stack([foot, foot + along * long[:, None], foot + along * long[:, None] - wing + lift, foot - wing + lift, foot + along * long[:, None] + wing + lift, foot + wing + lift], 1)
        u, v = (cell % CELLS)[:, None] / CELLS, (cell // CELLS)[:, None] / CELLS
        grid = np.array([(0.5, 1.0), (0.5, 0.0), (0.0, 0.0), (0.0, 1.0), (1.0, 0.0), (1.0, 1.0)])
        uv = np.stack([u + (0.004 + grid[None, :, 0] * 0.992) / CELLS, 1 - (v + (0.004 + grid[None, :, 1] * 0.992) / CELLS)], -1)
        k = np.arange(m)[:, None] * 6
        faces = np.concatenate([k + (0, 1, 2), k + (0, 2, 3), k + (0, 5, 4), k + (0, 4, 1)])
        self.add(corners.reshape(-1, 3), np.repeat(normal, 6, 0), uv.reshape(-1, 2), faces, slot)

    def object(self, name, slots):
        p = np.concatenate(self.points) * (0.01, -0.01, 0.01)
        normal = np.concatenate(self.normals) * (1, -1, 1)
        faces, uv, slot = np.concatenate(self.faces), np.concatenate(self.uv), np.concatenate(self.slot)
        # Every face looks the way of its normals, whatever the order it was written in.
        a, b, c = (p[faces[:, k]] for k in range(3))
        wrong = np.einsum("ij,ij->i", np.cross(b - a, c - a), normal[faces].sum(1)) < 0
        faces = np.where(wrong[:, None], faces[:, ::-1], faces)
        order = np.argsort(slot, kind="stable")
        faces, slot = faces[order], slot[order]
        m = bpy.data.meshes.new(name)
        m.from_pydata(p.tolist(), [], faces.tolist())
        layer = m.uv_layers.new(name="UVMap")
        layer.data.foreach_set("uv", uv[faces.ravel()].astype(np.float32).ravel())
        for s in slots:
            m.materials.append(bpy.data.materials.new(s))
        m.polygons.foreach_set("material_index", slot.astype(np.int32))
        m.polygons.foreach_set("use_smooth", np.ones(len(faces), bool))
        m.normals_split_custom_set_from_vertices((normal / np.linalg.norm(normal, axis=1, keepdims=True)).tolist())
        o = bpy.data.objects.new(name, m)
        bpy.context.scene.collection.objects.link(o)
        return o


def leaves(random, mesh, crown, points, parent, radius, children, species, every, bare=0.42, thin=0.95):
    """Hangs sprigs on the thin branches, few of them in the shade of the middle."""
    size = SPECIES[species][4]
    deep = crown.depth(points)
    feet, ways = [], []
    azimuth = 0.0
    for i in range(1, len(points)):
        if radius[i] > thin or deep[i] < bare * random.uniform(0.7, 1.2):
            continue
        way = points[i] - points[parent[i]]
        size_ = np.linalg.norm(way)
        way = way / max(size_, 1e-6)
        if children[i] == 0:
            feet.append(points[i] - way * 3)
            ways.append(way)
        spots = size_ / every
        for _ in range(int(spots) + (random.uniform() < spots % 1)):
            azimuth += 2.4 + random.uniform(-0.4, 0.4)
            side = np.cross(way, (0.31, 0.22, 0.92))
            side /= max(np.linalg.norm(side), 1e-6)
            out = side * math.cos(azimuth) + np.cross(way, side) * math.sin(azimuth)
            lean = math.radians(random.uniform(38, 74))
            feet.append(points[parent[i]] + way * size_ * random.uniform(0, 1))
            ways.append(way * math.cos(lean) + out * math.sin(lean))
    feet, ways = np.array(feet), np.array(ways)
    outward = feet - np.column_stack([crown.middle(feet[:, 2]), np.full(len(feet), crown.low + 0.38 * (crown.high - crown.low))])
    outward /= np.maximum(np.linalg.norm(outward, axis=1, keepdims=True), 1e-6)
    ways = ways + 0.30 * outward + (0, 0, -0.16) + random.normal(0, 0.12, ways.shape)
    ways /= np.linalg.norm(ways, axis=1, keepdims=True)
    face = 0.62 * np.array((0, 0, 1.0)) + 0.55 * outward + random.normal(0, 0.42, ways.shape)  # leaves turn to the light
    face -= ways * np.einsum("ij,ij->i", face, ways)[:, None]
    face /= np.linalg.norm(face, axis=1, keepdims=True)
    face *= np.where(np.einsum("ij,ij->i", face, outward) < 0, -1.0, 1.0)[:, None]
    normal = 0.62 * outward + 0.38 * face
    normal *= np.where(np.einsum("ij,ij->i", normal, face) < 0.05, 0.0, 1.0)[:, None]
    normal = np.where(np.abs(normal).sum(1, keepdims=True) == 0, face, normal)
    long = size * random.uniform(0.72, 1.12, len(feet))
    mesh.cards(feet, ways, face, long, random.integers(0, CELLS * CELLS, len(feet)), np.radians(random.uniform(6, 24, len(feet))), normal / np.linalg.norm(normal, axis=1, keepdims=True))
    return len(feet)


def stem(random, high, wobble=5.0, lean=(0, 0), step=11.0):
    """A trunk from the ground to `high`, never quite straight."""
    n = max(int(high / step), 2)
    t = np.linspace(0, 1, n + 1)
    a, b = random.uniform(0, 6.28, 2)
    x = wobble * (np.sin(t * 3.1 + a) - math.sin(a)) + lean[0] * t ** 1.4
    y = wobble * (np.sin(t * 2.6 + b) - math.sin(b)) + lean[1] * t ** 1.4
    return np.stack([x, y, t * high], -1)


def tree(name, title, seed, species, crown, aims, foot, every, bark, tile, tint, up=0.10, kill=24.0, wobble=5.0, lean=(0, 0), bare=0.42, leader=1.0, tip=0.42, leafy=True, see=130.0):
    """`crown` as Crown takes it, `aims` how many points the branches reach for, `foot` the radius of the trunk, `every` how many cm lie
    between two sprigs, `leader` how far the trunk goes on as one: 1 is half way up the crown."""
    street.lib.reset(2)
    random = np.random.default_rng(seed)
    space = Crown(random, **crown)
    line = stem(random, space.low + (space.high - space.low) * 0.5 * leader, wobble, lean)
    points, parent = grow(random, line, space, space.points(random, aims), up=up, kill=kill, see=see)
    radius, children = thickness(points, parent, tip=tip, foot=foot)
    mesh = Mesh()
    for n, line in enumerate(chains(points, parent, radius)):
        p, r = points[line], radius[line].copy()
        if line[0] != 0:
            r[0] = min(r[0], r[1] * 1.25)
        p = fair(p, 3)
        keep = thinned(p, r)
        mesh.tube(p[keep], r[keep], tile, foot=0.75 if line[0] == 0 else 0.0, random=random)
    wood = sum(len(f) for f in mesh.faces)
    sprigs = leaves(random, mesh, space, points, parent, radius, children, species, every, bare) if leafy else 0
    slots = ["Bark", "Leaves"] if leafy else ["Bark"]
    o = mesh.object(name, slots)
    kit = street.Kit.__new__(street.Kit)  # only for its slots and their files
    kit.slots, kit.name = {}, name
    kit.use("Bark", bark, tile, tint=tint, roughness=1.0, metallic=0.0)
    if leafy:
        kit.own("Leaves", sheet(species), roughness=0.62, metallic=0.0)
    materials = {s: {**{role: f["path"] for role, f in kit.slots[s]["set"].items()}, **kit.slots[s]["factors"]} for s in slots}
    files = {f["path"]: f for s in slots for f in kit.slots[s]["set"].values()}
    credit = {"title": title, "author": "Peak", "licence": "CC0-1.0", "source": "Tools/assets/street/build_furniture_trees.py",
              "changes": f"Grown and drawn by us, with the CC0 texture {bark} from polyhaven.com."}
    boxes = [[[-round(foot + 2), -round(foot + 2), 0], [round(foot + 2), round(foot + 2), round(space.low)]]]
    print(f"{name}: {len(points)} knots, {wood} triangles of wood, {sprigs} sprigs", flush=True)
    return street.write(name, PACKAGE, [o], materials, files, credit, lods=[1.0, 0.5, 0.2], max_texture=2048, extra={"solid": True, "boxes": boxes, "keep_area": True})


TREES = {
    "TreePearA": lambda: tree("TreePearA", "Pear tree of a New York street", 4, "Pear", dict(low=205, high=770, wide=205, belly=0.38, lobes=0.20), 1900, 11.5, 6.5,
                              "bark_brown_02", 90, [0.75, 0.75, 0.75], up=0.30, leader=0.35),
    "TreePearB": lambda: tree("TreePearB", "Young pear tree of a New York street", 9, "Pear", dict(low=195, high=610, wide=150, belly=0.36, lobes=0.24), 1000, 7.5, 6.5,
                              "bark_brown_02", 90, [0.75, 0.75, 0.75], up=0.30, lean=(9, -6), leader=0.35),
    "TreePlaneA": lambda: tree("TreePlaneA", "London plane of a New York street", 12, "Plane", dict(low=270, high=960, wide=330, belly=0.46, lobes=0.26, off=(25, -15)), 2100, 17.0, 10.0,
                               "bark_platanus", 120, [1.0, 1.0, 1.0], up=0.08, kill=33.0, see=190.0, leader=0.4, wobble=8.0),
}


if __name__ == "__main__":
    asked = sys.argv[1:]
    for key, job in TREES.items():
        if not asked or any(key.startswith(a) for a in asked):
            job()
