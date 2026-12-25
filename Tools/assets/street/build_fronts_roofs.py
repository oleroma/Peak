"""Fire escapes, what hangs on house fronts, and what stands on roofs. Runs in Blender's Python:

    /opt/bl/bin/python -I Tools/assets/street/build_fronts_roofs.py            # lists the models
    /opt/bl/bin/python -I Tools/assets/street/build_fronts_roofs.py FrontFireEscapeA FrontWaterTank

Centimetres, x to the right as seen from the street, y towards the street, z up. What hangs on a wall has its origin on
the wall plane, what stands on a roof has it on the roof in its middle. Fire escapes stack: one piece for each floor, all
at the floor level of the storey they serve, FLOOR above each other.
"""
import hashlib
import json
import math
import pathlib
import random
import sys

sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent)]
import fronts_lib as fronts

import bmesh
import bpy
import mathutils
import numpy
from PIL import Image

street, lib = fronts.street, fronts.lib
V = mathutils.Vector
PACKAGE = "fronts_roofs"
SHARED = street.BUILT / "Street" / "FrontRoofPictures"
FLOOR = 304.8
MODELS = {}


def model(function):
    MODELS[function.__name__] = function
    return function


# ---------------------------------------------------------------- our own pictures

def noise(size, finest, coarsest, slope=1.0, seed=1, stretch=(1, 1)):
    """Noise that repeats: waves from `finest` to `coarsest` pixels, 0 in the middle, about -1 to 1. `stretch` draws it out (x, y)."""
    r = numpy.random.default_rng(seed)
    f = numpy.fft.fft2(r.standard_normal((size, size)))
    fx, fy = numpy.meshgrid(numpy.fft.fftfreq(size) * stretch[0], numpy.fft.fftfreq(size) * stretch[1])
    k = numpy.hypot(fx, fy)
    k[0, 0] = 1
    band = (k > 1 / coarsest) * (k < 1 / finest) / k ** slope
    band[0, 0] = 0
    out = numpy.fft.ifft2(f * band).real
    return numpy.clip(out / (out.std() * 2.2), -1.5, 1.5)


def ramp(x, lo, hi):
    return numpy.clip((x - lo) / (hi - lo), 0, 1)


def soft(x, pixels):
    """Blurs a picture that repeats."""
    size = x.shape[0]
    fx, fy = numpy.meshgrid(numpy.fft.fftfreq(size), numpy.fft.fftfreq(size))
    return numpy.fft.ifft2(numpy.fft.fft2(x) * numpy.exp(-2 * (math.pi * pixels) ** 2 * (fx ** 2 + fy ** 2))).real


def mixed(a, b, k):
    """Colours or pictures: a where k is 0, b where it is 1."""
    k = k[..., None]
    return numpy.asarray(a, float) * (1 - k) + numpy.asarray(b, float) * k


def keep(name, colour, height, rough, metal=0.0, occlusion=None, quality=86):
    """Writes colour (0..1 as seen on a screen), a normal map from `height` (in pixels) and occlusion, roughness, metal."""
    SHARED.mkdir(parents=True, exist_ok=True)
    size = height.shape
    dx = (numpy.roll(height, -1, 1) - numpy.roll(height, 1, 1)) / 2
    dy = (numpy.roll(height, -1, 0) - numpy.roll(height, 1, 0)) / 2
    n = numpy.dstack([-dx, dy, numpy.ones_like(dx)])
    n /= numpy.linalg.norm(n, axis=2, keepdims=True)
    orm = numpy.dstack([numpy.ones(size) if occlusion is None else occlusion, numpy.broadcast_to(rough, size), numpy.broadcast_to(metal, size)])
    files = {}
    for role, picture, q in (("color", colour, quality), ("normal", n * 0.5 + 0.5, 88), ("orm", orm, 82)):
        path = SHARED / f"{name}_{role}.jpg"
        Image.fromarray((numpy.clip(picture, 0, 1) * 255 + 0.5).astype(numpy.uint8)).save(path, quality=q, optimize=True, subsampling=0 if role == "normal" else 2)
        files[role] = path
    return files


def picture_iron():
    """Many coats of paint on iron, light grey, so that a colour can be laid over it. Chips show rust. Covers 120 cm."""
    s = 1024
    wide, mid, fine = noise(s, 60, 500, 1.4, 1), noise(s, 8, 90, 1.2, 2), noise(s, 2, 9, 0.6, 3)
    runs = noise(s, 6, 200, 1.0, 4, (1, 7))
    flakes = noise(s, 3, 160, 1.55, 5) + 0.35 * noise(s, 2, 12, 1.0, 6)
    chip = ramp(flakes, 1.02, 1.07)
    halo = numpy.clip(soft(chip, 9) * 2.2, 0, 1)
    paint = 0.70 + 0.07 * wide + 0.05 * mid + 0.025 * fine + 0.05 * runs
    dust = ramp(wide + 0.5 * mid, 0.3, 1.1)
    c = paint[..., None] * numpy.array([1.0, 0.995, 0.98])
    c = mixed(c, [0.90, 0.88, 0.83], dust * 0.45)
    c = mixed(c, c * [0.92, 0.72, 0.52], halo * 0.8)
    rust = mixed([0.33, 0.19, 0.12], [0.62, 0.36, 0.20], ramp(mid + fine, -0.6, 0.9))
    c = mixed(c, rust, chip)
    height = 1.6 * soft(mid, 3) + 1.5 * soft(runs, 2) + 0.22 * fine - 2.2 * soft(chip, 0.8) + 0.5 * chip * fine
    return keep("iron", c, height, 0.42 + 0.10 * mid + 0.14 * dust + 0.38 * chip + 0.05 * fine)


def picture_rust():
    """Iron where the paint has gone: brown scale, orange dust, last islands of black paint. Covers 120 cm."""
    s = 1024
    wide, mid, fine = noise(s, 60, 500, 1.4, 11), noise(s, 8, 90, 1.2, 12), noise(s, 2, 9, 0.5, 13)
    left = ramp(noise(s, 3, 140, 1.5, 14) + 0.3 * noise(s, 2, 12, 1.0, 15), 0.10, 0.17)
    c = mixed([0.27, 0.155, 0.105], [0.47, 0.265, 0.155], ramp(wide + 0.7 * mid + 0.5 * fine, -0.9, 1.3))
    c = mixed(c, [0.60, 0.35, 0.19], ramp(mid + 0.8 * fine, 0.75, 1.5) * 0.7)
    c = mixed(c, numpy.array([0.17, 0.165, 0.16]) * (1 + 0.25 * fine[..., None]), left)
    height = 1.2 * soft(mid, 2) + 0.55 * fine * (1 - left) + 1.7 * soft(left, 0.8)
    return keep("rust", c, height, 0.88 - 0.36 * left + 0.05 * fine)


def own(kit, slot, name, tile, make=None, **factors):
    """A picture of ours, drawn when it is not there yet."""
    files = {role: SHARED / f"{name}_{role}.jpg" for role in ("color", "normal", "orm")}
    if not all(p.is_file() for p in files.values()):
        (make or globals()[f"picture_{name}"])()
    return kit.own(slot, files, tile=tile, **factors)


# ---------------------------------------------------------------- bars, plates, rivets

def flat_bar(wide, thick, edge=0.15):
    """Section of a flat bar with broken edges, (across, up)."""
    w, t = wide / 2, thick / 2
    e = min(edge, w * 0.45, t * 0.45)
    return [(-w + e, -t), (w - e, -t), (w, -t + e), (w, t - e), (w - e, t), (-w + e, t), (-w, t - e), (-w, -t + e)]


def round_bar(radius, sides=8):
    return [(radius * math.cos(2 * math.pi * (i + 0.5) / sides), radius * math.sin(2 * math.pi * (i + 0.5) / sides)) for i in range(sides)]


def angle_iron(leg, thick):
    """Section of an angle: one leg flat (below), one up at the left."""
    return [(0, 0), (leg, 0), (leg, thick), (thick, thick), (thick, leg), (0, leg)]


def rounded(points, radius, steps=4):
    """A way with its corners rounded."""
    points, out = [V(p) for p in points], []
    for i, p in enumerate(points):
        if i in (0, len(points) - 1):
            out.append(p)
            continue
        a, b = points[i - 1] - p, points[i + 1] - p
        r = min(radius, a.length * 0.49, b.length * 0.49)
        a, b = p + a.normalized() * r, p + b.normalized() * r
        out += [(a * (1 - t) + p * t) * (1 - t) + (p * (1 - t) + b * t) * t for t in (k / steps for k in range(steps + 1))]
    return out


class Iron:
    """Hundreds of bars, plates and rivets as one mesh. Each has its own stretch of the picture, any piece may be of another slot."""

    def __init__(self, kit, slots, tile=120, seed=1):
        self.kit, self.slots, self.tile = kit, list(slots), tile
        self.bm, self.random = bmesh.new(), random.Random(seed)
        self.layer = self.bm.loops.layers.uv.new("UVMap")

    def _faces(self, rings, lengths, turns, slot, ends, close, smooth):
        u0, v0, k = self.random.random() * 9, self.random.random() * 9, 1 / self.tile
        n = len(rings[0])
        for i, (a, b) in enumerate(zip(rings, rings[1:])):
            s = slot[i] if isinstance(slot, (list, tuple)) else slot
            for j in range(n if close else n - 1):
                f = self.bm.faces.new((a[j], a[(j + 1) % n], b[(j + 1) % n], b[j]))
                f.smooth, f.material_index = smooth, self.slots.index(s)
                for loop, (u, v) in zip(f.loops, ((turns[j], lengths[i]), (turns[j + 1], lengths[i]), (turns[j + 1], lengths[i + 1]), (turns[j], lengths[i + 1]))):
                    loop[self.layer].uv = (u0 + u * k, v0 + v * k)
        if ends:
            for ring, s in ((rings[0], slot[0] if isinstance(slot, (list, tuple)) else slot), (rings[-1], slot[-1] if isinstance(slot, (list, tuple)) else slot)):
                f = self.bm.faces.new(ring)
                f.smooth, f.material_index = smooth, self.slots.index(s)
                c = sum((v.co for v in ring), V()) / n
                x = (ring[0].co - c).normalized()
                y = (ring[1].co - c)
                y = (y - x * y.dot(x)).normalized()
                for loop in f.loops:
                    d = loop.vert.co - c
                    loop[self.layer].uv = (u0 + d.dot(x) * k, v0 + d.dot(y) * k)

    def run(self, way, section, slot, broad=(0, 0, 1), scale=None, ends=True, smooth=True, closed=False):
        """Pushes `section`, points (across, up), along the way; `broad` is where the section's up points to. `slot` is one or a list, one for each stretch."""
        way = [V(p) for p in way]
        n, up = len(way), V(broad).normalized()
        rings, lengths, total = [], [], 0.0
        for i, p in enumerate(way):
            a = (p - way[i - 1]).normalized() if i or closed else None
            b = (way[(i + 1) % n] - p).normalized() if i < n - 1 or closed else None
            a, b = a or b, b or a
            d = (a + b).normalized() if (a + b).length > 1e-4 else b
            bend = b - a
            long = 1 / max(a.dot(d), 0.35)  # the bar keeps its width in the bend
            side = d.cross(up)
            side = side.normalized() if side.length > 1e-3 else d.orthogonal().normalized()
            top = side.cross(d).normalized()
            out = bend.normalized() if bend.length > 1e-4 else None
            k = scale[i] if scale else 1
            ring = []
            for u, v in section:
                o = side * (u * k) + top * (v * k)
                if out:
                    o += out * (o.dot(out) * (long - 1))
                ring.append(self.bm.verts.new(p + o))
            rings.append(ring)
            total += (p - way[i - 1]).length if i else 0
            lengths.append(total)
        if closed:
            rings.append(rings[0])
            lengths.append(total + (way[0] - way[-1]).length)
        turns = [0.0]
        for (x0, y0), (x1, y1) in zip(section, section[1:] + section[:1]):
            turns.append(turns[-1] + math.hypot(x1 - x0, y1 - y0))
        self._faces(rings, lengths, turns, slot, ends and not closed, True, smooth)
        return self

    def bar(self, a, b, wide, thick, slot, broad=(0, 0, 1), rust=0.0, other="Rust", parts=1, bow=0.0, edge=0.15):
        """A straight flat bar, a little bent by `bow` cm. A share `rust` of its `parts` stretches is of the slot `other`."""
        a, b = V(a), V(b)
        up = V(broad).normalized()
        side = (b - a).cross(up).normalized()
        way, r = [a], self.random
        lean = (r.uniform(-1, 1) * bow, r.uniform(-1, 1) * bow)
        for i in range(1, parts):
            t = i / parts + r.uniform(-0.2, 0.2) / parts
            belly = 4 * t * (1 - t)
            way.append(a.lerp(b, t) + up * (belly * lean[0] + r.uniform(-0.15, 0.15) * bow) + side * (belly * lean[1] + r.uniform(-0.15, 0.15) * bow))
        way.append(b)
        slots = [other if r.random() < rust else slot for _ in range(parts)]
        return self.run(way, flat_bar(wide, thick, edge), slots, broad)

    def rod(self, way, radius, slot, sides=8, broad=(0, 0, 1), **more):
        return self.run(way, round_bar(radius, sides), slot, broad if abs((V(way[1]) - V(way[0])).normalized().dot(V(broad))) < 0.95 else (0.3, 1, 0), **more)

    def plate(self, at, way, wide, high, thick, slot, up=(0, 0, 1), edge=0.2):
        """A plate that lies on `at` with its back and looks to `way`."""
        at, way = V(at), V(way).normalized()
        return self.run([at, at + way * thick], flat_bar(wide, high, edge), slot, up)

    def rivet(self, at, way, radius, slot, high=None, sides=6):
        """A round head."""
        at, way, high = V(at), V(way).normalized(), high or radius * 0.6
        x = way.orthogonal().normalized()
        y = way.cross(x)
        rings = [[self.bm.verts.new(at + way * h + (x * math.cos(2 * math.pi * i / sides) + y * math.sin(2 * math.pi * i / sides)) * r) for i in range(sides)]
                 for r, h in ((radius, -0.05), (radius * 0.8, high * 0.65))]
        top = self.bm.verts.new(at + way * high)
        u, v, k = self.random.random() * 9, self.random.random() * 9, 1 / self.tile
        made = [self.bm.faces.new((rings[0][i], rings[0][(i + 1) % sides], rings[1][(i + 1) % sides], rings[1][i])) for i in range(sides)]
        made += [self.bm.faces.new((rings[1][i], rings[1][(i + 1) % sides], top)) for i in range(sides)]
        for f in made:
            f.smooth, f.material_index = True, self.slots.index(slot)
            for loop in f.loops:
                d = loop.vert.co - at
                loop[self.layer].uv = (u + d.dot(x) * k, v + d.dot(y) * k)
        return self

    def nut(self, at, way, radius, slot, bolt=1.2):
        """A nut on a plate with the end of its bolt."""
        at, way = V(at), V(way).normalized()
        across = way.orthogonal()
        self.run([at, at + way * radius * 0.9], round_bar(radius, 6), slot, across)
        self.run([at, at + way * (radius * 0.9 + bolt)], round_bar(radius * 0.5, 6), slot, across)
        return self

    def outline(self, points, lo, hi, slot, axis="y", edge=0.0):
        """A flat piece with any outline, given across `axis`, from lo to hi thick."""
        a, k = "xyz".index(axis), 1 / self.tile

        def at(p, h):
            q = list(p)
            q.insert(a, h)
            return V(q)

        middle = (sum(p[0] for p in points) / len(points), sum(p[1] for p in points) / len(points))
        def inner(p):
            d = V((middle[0] - p[0], middle[1] - p[1]))
            return (p[0] + d.x / max(d.length, 1e-3) * edge, p[1] + d.y / max(d.length, 1e-3) * edge)
        levels = [(points, lo), (points, hi)] if not edge else [([inner(p) for p in points], lo), (points, lo + edge), (points, hi - edge), ([inner(p) for p in points], hi)]
        rings = [[self.bm.verts.new(at(p, h)) for p in ps] for ps, h in levels]
        u, v, n, made = self.random.random() * 9, self.random.random() * 9, len(points), []
        for r, q in zip(rings, rings[1:]):
            made += [self.bm.faces.new((r[i], r[(i + 1) % n], q[(i + 1) % n], q[i])) for i in range(n)]
        made += [self.bm.faces.new(rings[0]), self.bm.faces.new(rings[-1])]
        b, c = [i for i in range(3) if i != a]
        for f in made:
            f.smooth, f.material_index = True, self.slots.index(slot)
            for loop in f.loops:
                p = loop.vert.co
                loop[self.layer].uv = (u + (p[b] + p[a]) * k, v + (p[c] + p[a] * 0.3) * k)
        return self

    def warp(self, function):
        """Moves every point: what years of weight and frost do."""
        for v in self.bm.verts:
            v.co = V(function(v.co))
        return self

    def done(self, node=""):
        o = self.kit.add(self.bm, self.slots[0], uv="keep", node=node)
        for s in self.slots[1:]:
            o.data.materials.append(bpy.data.materials.get(s) or bpy.data.materials.new(s))
        return o


# ---------------------------------------------------------------- fire escapes

BLACK = "#ffffff"  # the pictures are light: the colour of a place is laid over them


class Escape:
    """Measures of a family of fire escapes. x of the stair's foot and head, half the platform's length, its depth."""
    TOP = 40.0  # the platform's upper side over the floor level: 32 below the window sills
    RAIL = 130.0
    STEPS = 14

    def __init__(self, half, depth, foot, head, brackets):
        self.half, self.depth, self.foot, self.head, self.brackets = half, depth, foot, head, brackets
        self.hatch = (head - 82, head + 6.5, 35.0, depth - 5.0)  # x0, x1, y0, y1
        self.slope = FLOOR / (head - foot)

    def z_at(self, x):
        """Height of the stair's middle line."""
        return self.TOP + (x - self.foot) * self.slope


FAMILY_A = Escape(168.0, 104.0, -118.0, 57.0, (-158, -52, 70, 158))
FAMILY_B = Escape(186.0, 106.0, -132.0, 44.0, (-176, -66, 56, 176))


def platform(iron, e, hatch=True):
    """Slats along the wall on battens, a frame on edge, brackets with braces into the wall."""
    r, top, L, D = iron.random, e.TOP, e.half, e.depth
    x0, x1, y0, y1 = e.hatch
    n = 15
    pitch = (D - 5.0) / (n - 1)
    for i in range(n):
        y = 2.9 + i * pitch
        z = top - 0.48
        cut = hatch and y0 < y < y1
        for a, b in ([(-L + 0.6, x0 + 0.4), (x1 - 0.4, L - 0.6)] if cut else [(-L + 0.6, L - 0.6)]):
            parts = max(1, round((b - a) / 62))
            iron.bar((a, y + r.uniform(-0.25, 0.25), z), (b, y + r.uniform(-0.25, 0.25), z), 3.8, 0.95, "Iron", rust=0.16, parts=parts, bow=0.45)
    # Battens under the slats, riveted to each.
    battens = [-L + 3.0, -112, (x0 - 1.6 if hatch else -36), (x1 + 1.6 if hatch else 40), 112, L - 3.0]
    if e is FAMILY_B:
        battens[1], battens[4] = -122, 118
    for x in battens:
        iron.bar((x, 0.5, top - 1.5), (x, D - 0.8, top - 1.5), 3.8, 1.0, "Iron", rust=0.25, parts=3, bow=0.2)
        for i in range(n):
            if r.random() < 0.8:
                iron.rivet((x + r.uniform(-0.3, 0.3), 2.9 + i * pitch, top - 0.02), (0, 0, 1), 0.85, "Rust" if r.random() < 0.6 else "Iron", 0.4, 5)
    if hatch:
        middle = (x0 + x1) / 2
        iron.bar((middle, 0.5, top - 1.5), (middle, y0, top - 1.5), 3.8, 1.0, "Iron", rust=0.3, parts=2)
        for y in (y0 + 0.1, y1 - 0.1):
            iron.bar((x0 - 2, y, top - 2.6), (x1 + 2, y, top - 2.6), 5.0, 1.0, "Iron", broad=(0, 1, 0), rust=0.2, parts=2)
        for x in (x0 + 0.1, x1 - 0.1):
            iron.bar((x, y0 + 0.7, top - 2.7), (x, y1 - 0.7, top - 2.7), 5.0, 0.9, "Iron", broad=(1, 0, 0), rust=0.2, parts=2)
    # The frame around the platform.
    iron.bar((-L - 0.6, D + 0.1, top - 2.2), (L + 0.6, D + 0.1, top - 2.2), 5.6, 1.1, "Iron", broad=(0, 1, 0), rust=0.12, parts=5, bow=0.4)
    for s in (-1, 1):
        iron.bar((s * (L + 0.05), -2, top - 2.2), (s * (L + 0.05), D - 0.5, top - 2.2), 5.6, 1.1, "Iron", broad=(1, 0, 0), rust=0.2, parts=3, bow=0.2)
    for x in e.brackets:
        iron.bar((x, -3, top - 4.6), (x, D - 1.0, top - 4.6), 5.0, 1.3, "Iron", broad=(1, 0, 0), rust=0.15, parts=3)
        reach = D * 0.70
        way = rounded([(x, 1.7, top - 80), (x, 1.7, top - 71), (x, reach, top - 7.9), (x, reach + 9, top - 7.9)], 3, 2)
        iron.run(way, flat_bar(2.0, 1.9, 0.25), ["Rust"] + ["Iron"] * (len(way) - 3) + ["Rust"], (1, 0, 0))
        for z, wide, high in ((top - 4.6, 10, 11), (top - 76, 9, 12)):
            iron.plate((x, -0.4, z), (0, 1, 0), wide, high, 1.3, "Rust" if r.random() < 0.55 else "Iron")
        iron.nut((x - 3.2, 0.9, top - 4.6), (0, 1, 0), 1.7, "Rust")
        iron.nut((x, 2.4, top - 78.5), (0, 1, 0), 1.7, "Rust", 0.8)
        iron.rivet((x + 1.0, reach + 5, top - 7.0), (1, 0, 0), 1.0, "Iron")


def railing_a(iron, e, gap=None):
    """Upright square bars, a flat rail on top, one half way and one at the foot."""
    r, top, L, y = iron.random, e.TOP, e.half - 1.2, e.depth - 1.6
    rail = e.RAIL
    posts = [(-L, y), (L, y), (-56, y), (56, y)]
    if gap:
        posts = [(-L, y), (L, y), (-56, y), (gap[0], y), (gap[1], y)]
    for x, yy in posts:
        iron.bar((x, yy, top - 5), (x, yy, rail - 0.4), 2.5, 2.5, "Iron", broad=(0, 1, 0), parts=3, rust=0.12, edge=0.3)
    bars = []
    count = round(2 * L / 14.0)
    for i in range(1, count):
        x = -L + 2 * L * i / count
        if any(abs(x - px) < 4.5 for px, _ in posts) or gap and gap[0] < x < gap[1]:
            continue
        bars.append((x, y))
    side = round(y / 14.5)
    for s in (-1, 1):
        bars += [(s * L, y * i / side) for i in range(1, side)]
    for x, yy in bars:
        lean = (r.gauss(0, 0.35), r.gauss(0, 0.35))
        bent = 5 if r.random() < 0.07 else 1
        way = [(x, yy, top - 1), (x + r.uniform(-.1, .1), yy, top + 7 + r.uniform(-1, 2)), (x + lean[0] * bent, yy + lean[1] * bent, top + 48), (x, yy, rail - 0.8)]
        iron.run(way, flat_bar(1.25, 1.25, 0.12), ["Rust" if r.random() < 0.75 else "Iron", "Iron", "Rust" if r.random() < 0.05 else "Iron"], (0, 1, 0))
        iron.rivet((x, yy, rail + 0.55), (0, 0, 1), 1.05, "Rust" if r.random() < 0.3 else "Iron", 0.55)
    levels = ((top + 5.5, 3.2, 0.8), (top + 50, 3.2, 0.8))
    spans = [(-L, L)] if not gap else [(-L, gap[0] + 0.6), (gap[1] - 0.6, L)]
    for a, b in spans:
        iron.bar((a - 1.6, y, rail), (b + 1.6, y, rail), 4.4, 1.2, "Iron", rust=0.08, parts=max(2, round((b - a) / 60)), bow=0.6, edge=0.3)
        for z, high, thick in levels:
            iron.bar((a, y - 1.1, z), (b, y - 1.1, z), high, thick, "Iron", broad=(0, 1, 0), rust=0.15, parts=max(2, round((b - a) / 60)), bow=0.3)
    for s in (-1, 1):
        iron.bar((s * L, -3, rail), (s * L, y - 2.25, rail), 4.4, 1.2, "Iron", rust=0.15, parts=2, bow=0.3, edge=0.3)
        iron.plate((s * L, -0.4, rail), (0, 1, 0), 9, 9, 1.2, "Rust")
        for z, high, thick in levels:
            iron.bar((s * (L - 1.1), -3, z), (s * (L - 1.1), y - 1.6, z), high, thick, "Iron", broad=(1, 0, 0), rust=0.2, parts=2, bow=0.2)
            iron.plate((s * (L - 1.1), -0.4, z), (0, 1, 0), 5.5, 6, 0.8, "Rust" if r.random() < 0.6 else "Iron")


def scroll(size, turns=1.35, tight=7.0, ess=False, steps=26):
    """The way of a bar bent into a C (or an S): curled in at both ends. Points (x, z), `size` high, middle at 0."""
    points, x, z, way = [], 0.0, 0.0, 0.0
    for i in range(steps + 1):
        points.append((x, z))
        t = 2 * (i + 0.5) / steps - 1
        bend = 1 + (tight - 1) * abs(t) ** 2.2
        way += bend * (math.copysign(1, t) if ess else 1)
        length = 1 / bend ** 0.55
        a = way * turns * 2 * math.pi / (steps * (1 + (tight - 1) / 3.2)) * (1.0 if not ess else 1.0)
        x, z = x + math.cos(a) * length, z + math.sin(a) * length
    middle = steps // 2
    a, b = points[0], points[-1]
    turn = -math.atan2(b[0] - a[0], b[1] - a[1]) if not ess else -math.atan2(points[middle + 1][0] - points[middle - 1][0], points[middle + 1][1] - points[middle - 1][1])
    points = [(p[0] * math.cos(turn) + p[1] * math.sin(turn), -p[0] * math.sin(turn) + p[1] * math.cos(turn)) for p in points]
    lo, hi = min(p[1] for p in points), max(p[1] for p in points)
    left, right = min(p[0] for p in points), max(p[0] for p in points)
    k = size / (hi - lo)
    return [((p[0] - (left + right) / 2) * k, (p[1] - (lo + hi) / 2) * k) for p in points]


def railing_b(iron, e, gap=None):
    """A frieze of rings under the rail, bars that swell out below, and a field of scrolls in the middle."""
    r, top, L, y = iron.random, e.TOP, e.half - 1.2, e.depth - 1.6
    rail, frieze = e.RAIL, e.RAIL - 17.0
    posts = [(-L, y), (L, y), (-38, y), (38, y)] + ([(gap[0], y), (gap[1], y)] if gap else [])
    for x, yy in posts:
        iron.bar((x, yy, top - 5), (x, yy, rail + 1), 2.4, 2.4, "Iron", broad=(0, 1, 0), parts=3, rust=0.12, edge=0.3)
        if abs(abs(x) - L) < 1:  # a ball on the corner posts
            ball = [(0.9, 0), (1.0, 1.0), (2.3, 2.2), (2.7, 3.8), (2.2, 5.4), (0.9, 6.4), (0.3, 6.8)]
            iron.run([(x, yy, rail + 0.8 + h) for _, h in ball], round_bar(1.0, 10), "Iron", (0, 1, 0), scale=[k for k, _ in ball])
    section = [(-0.8, -0.3), (0.8, -0.3), (0.8, 0.3), (-0.8, 0.3)]

    def field(a, b, along, place, belly):
        """Bars and rings from a to b on one side; place(t, out, z) gives the point."""
        n = max(1, round((b - a) / 14.3))
        for i in range(n):
            c = a + (b - a) * (i + 0.5) / n
            ring = [place(c + 6.9 * math.cos(2 * math.pi * k / 14), 0, (rail - 0.6 + frieze) / 2 + 7.6 * math.sin(2 * math.pi * k / 14)) for k in range(14)]
            iron.run(ring, section, "Rust" if r.random() < 0.12 else "Iron", along, closed=True)
            if i:
                t = a + (b - a) * i / n
                lean = r.gauss(0, 0.3)
                if belly:
                    shape = [(0, top - 1), (0, top + 5), (3.0, top + 9), (8.4, top + 15.5), (9.6, top + 23), (7.4, top + 32), (3.0, top + 41), (0.4, top + 48), (0, top + 56), (0, frieze)]
                else:
                    shape = [(0, top - 1), (0, top + 7), (0.0, top + 40), (0, frieze)]
                way = [place(t + lean * math.sin(math.pi * k / (len(shape) - 1)), o, z) for k, (o, z) in enumerate(shape)]
                slots = ["Rust" if r.random() < 0.7 else "Iron"] + ["Iron"] * (len(way) - 2)
                iron.run(way, flat_bar(1.25, 1.25, 0.12), slots, (1, 0, 0) if along[0] == 0 else (0, 1, 0))
                iron.rivet(place(t, 0, rail + 0.55), (0, 0, 1), 1.05, "Rust" if r.random() < 0.3 else "Iron", 0.55)

    front = lambda t, o, z: (t, y + o, z)
    pieces = [(-L, -38, True), (38, L, True)] if not gap else [(-L, -38, True), (38, gap[0], True), (gap[1], L, False)]
    for a, b, belly in pieces:
        field(a, b, (0, 1, 0), front, belly)
    for s in (-1, 1):
        field(2, y, (1, 0, 0), lambda t, o, z: (s * (L + o * 0.0), t, z), False)
    # The field of scrolls between the two middle posts.
    for s in (-1, 1):
        for x, z, high, wide in ((14.6, top + 38, 58, 1), ):
            for m in (-1, 1):
                iron.run([(s * x + m * (p[0] * wide + 5.6), y, z + p[1]) for p in scroll(high, 1.45, 6.0)], section, "Rust" if r.random() < 0.2 else "Iron", (0, 1, 0))
        iron.bar((s * 30.5, y, top - 1), (s * 30.5, y, frieze), 1.25, 1.25, "Iron", broad=(0, 1, 0), rust=0.3, parts=3, bow=0.2)
    iron.bar((0, y, top - 1), (0, y, frieze), 1.25, 1.25, "Iron", broad=(0, 1, 0), rust=0.3, parts=3)
    for c in (-28.5, -14.2, 0, 14.2, 28.5):
        iron.run([(c + 6.9 * math.cos(2 * math.pi * k / 14), y, (rail - 0.6 + frieze) / 2 + 7.6 * math.sin(2 * math.pi * k / 14)) for k in range(14)], section, "Iron", (0, 1, 0), closed=True)
    levels = ((top + 5.5, 3.2, 0.8), (frieze, 2.6, 0.8))
    spans = [(-L, L)] if not gap else [(-L, gap[0] + 0.6), (gap[1] - 0.6, L)]
    for a, b in spans:
        iron.bar((a - 1.6, y, rail), (b + 1.6, y, rail), 4.4, 1.2, "Iron", rust=0.08, parts=max(2, round((b - a) / 60)), bow=0.6, edge=0.3)
        for z, high, thick in levels:
            iron.bar((a, y - 1.1, z), (b, y - 1.1, z), high, thick, "Iron", broad=(0, 1, 0), rust=0.15, parts=max(2, round((b - a) / 60)), bow=0.3)
    for s in (-1, 1):
        iron.bar((s * L, -3, rail), (s * L, y - 2.25, rail), 4.4, 1.2, "Iron", rust=0.15, parts=2, bow=0.3, edge=0.3)
        iron.plate((s * L, -0.4, rail), (0, 1, 0), 9, 9, 1.2, "Rust")
        for z, high, thick in levels:
            iron.bar((s * (L - 1.1), -3, z), (s * (L - 1.1), y - 1.6, z), high, thick, "Iron", broad=(1, 0, 0), rust=0.2, parts=2, bow=0.2)
            iron.plate((s * (L - 1.1), -0.4, z), (0, 1, 0), 5.5, 6, 0.8, "Rust" if r.random() < 0.6 else "Iron")
    for x in e.brackets:  # scrolls in the corners of the brackets
        iron.run([(x, 22 + p[0], top - 27 + p[1]) for p in scroll(34, 1.5, 6.0)], section, "Iron", (1, 0, 0))


def stair(iron, e):
    """Two flat strings, open steps of three bars each, thin handrails: up to the hatch of the next platform."""
    r, top = iron.random, e.TOP
    y0, y1 = e.hatch[2] + 4.6, e.hatch[3] - 3.0
    rise, run = FLOOR / e.STEPS, (e.head - e.foot) / e.STEPS
    half = 5.2 / math.sin(math.atan2(FLOOR, e.head - e.foot))  # half the string's width along x
    for y in (y0, y1):
        zs = [top + 0.05 + (FLOOR - 0.3) * t for t in (0, 0.2, 0.4, 0.62, 0.81, 1)]
        for za, zb in zip(zs, zs[1:]):
            pass
        ring = lambda z: ((e.foot + (z - top) / e.slope - half), (e.foot + (z - top) / e.slope + half))
        # One bar on edge, cut level at both ends.
        rows = []
        for i, z in enumerate(zs):
            a, b = ring(z)
            w = 0 if i in (0, len(zs) - 1) else r.uniform(-0.25, 0.25)
            rows.append([iron.bm.verts.new(p) for p in ((a, y - 0.55 + w, z), (a, y + 0.55 + w, z), (b, y + 0.55 + w, z), (b, y - 0.55 + w, z))])
        lengths = [(z - top) * 1.155 for z in zs]
        slots = ["Rust"] + ["Rust" if r.random() < 0.12 else "Iron" for _ in range(3)] + ["Iron"]
        iron._faces(rows, lengths, [0, 1.1, 11.5, 12.6, 23], slots, True, True, True)
        iron.plate((e.foot + 1, y, top), (0, 0, 1), 15, 5.5, 0.7, "Rust", up=(0, 1, 0))
    for i in range(1, e.STEPS):
        x, z = e.foot + run * i, top + rise * i
        slack = r.uniform(-0.25, 0.25)
        for k in (-1, 0, 1):
            iron.bar((x + k * 5.5, y0 + 0.6, z - 0.45), (x + k * 5.5, y1 - 0.6, z - 0.45 + slack), 4.3, 0.9, "Iron", rust=0.30, parts=2, bow=0.25)
        for y, s in ((y0, 1), (y1, -1)):
            iron.bar((x - 7.4, y + s * 0.95, z - 2.6), (x + 7.4, y + s * 0.95, z - 2.6), 3.2, 0.7, "Iron", broad=(0, 1, 0), rust=0.35)
            for k in (-4.0, 4.0):
                iron.rivet((x + k, y - s * 0.55, z - 2.6 + k * 0.25), (0, -s, 0), 0.95, "Rust" if r.random() < 0.55 else "Iron", 0.55, 6)
    for y, s in ((y0, -1), (y1, 1)):  # handrails outside the strings, bent down to the next platform
        yy, up = y + s * 1.7, 74
        a, b = e.foot + 6, e.head - 14
        way = rounded([(a, yy, e.z_at(a) - 2), (a, yy, e.z_at(a) + up), (b, yy, e.z_at(b) + up), (e.head + 9.0, yy, e.z_at(b) + up), (e.head + 9.0, yy, top + FLOOR - 1)], 13, 4)
        iron.rod(way, 0.95, "Iron", 8, (0, 1, 0))
        for t in (0.30, 0.55, 0.78):
            x = e.foot + (e.head - e.foot) * t
            iron.bar((x, yy, e.z_at(x) - 3), (x, yy, e.z_at(x) + up - 0.5), 1.5, 1.5, "Iron", broad=(0, 1, 0), rust=0.2, parts=2)


def ladder(iron, x, y, z0, z1, wide=43.0, over=None, first=None):
    """Two flat strings with rungs through them. `over`: the goose neck, (y behind, z of the bend, z where it ends)."""
    r = iron.random
    for s in (-1, 1):
        way = [(x + s * wide / 2, y, z0 + (z1 - z0) * t) for t in (0, 0.15, 0.4, 0.7, 1)]
        if over:
            back, bend, end = over
            radius, cy = (y - back) / 2, (y + back) / 2
            way = way[:-1] + [(x + s * wide / 2, y, bend)]
            way += [(x + s * wide / 2, cy + radius * math.cos(math.pi * t / 14), bend + radius * math.sin(math.pi * t / 14)) for t in range(1, 15)]
            way += [(x + s * wide / 2, back, end)]
        slots = ["Rust" if i == 0 or r.random() < 0.10 else "Iron" for i in range(len(way) - 1)]
        iron.run(way, flat_bar(5.0, 1.2, 0.2), slots, (1, 0, 0))
    z = first if first is not None else z0 + 22
    while z < (over[1] - 8 if over else z1 - 6):
        iron.rod([(x - wide / 2 - 0.9, y, z), (x, y + r.uniform(-.2, .2), z - r.uniform(0, 0.5)), (x + wide / 2 + 0.9, y, z)], 0.95, ["Rust" if r.random() < 0.45 else "Iron"] * 2, 8)
        z += 30.5
    return iron


def weary(iron, e, seed):
    """Nothing hangs straight after a hundred years: the outer edge sags, more between the brackets."""
    r = random.Random(seed)
    phase, tilt = r.uniform(0, 6.28), r.uniform(-0.6, 0.6)

    def move(p):
        out = max(0.0, min(1.0, p.y / e.depth))
        low = 1.0 if p.z < e.TOP + 100 else max(0.0, 1 - (p.z - e.TOP - 100) / 150)  # the stair's head has to meet the next piece
        x, y, z = p
        z -= low * out * (0.7 + 0.45 * math.sin(x * 0.047 + phase) + tilt * x / e.half)
        y += low * out * 0.35 * math.sin(x * 0.031 + phase * 2)
        return (x, y, z)
    return iron.warp(move)


def iron_kit(name, seed):
    kit = fronts.Kit(name, seed)
    own(kit, "Iron", "iron", 120, tinted=True, normal_strength=0.55, roughness=1.1)
    own(kit, "Rust", "rust", 120, tint=[0.72, 0.70, 0.68], normal_strength=0.8)
    return kit, Iron(kit, ["Iron", "Rust"], 120, seed)


def escape(name, family, seed, kind="", railing=railing_a, title="Fire escape"):
    kit, iron = iron_kit(name, seed)
    e = family
    platform(iron, e, hatch=kind != "Drop")
    gap = (e.half - 78, e.half - 24) if kind == "Drop" else None
    railing(iron, e, gap)
    if kind != "Top":
        stair(iron, e)
    weary(iron, e, seed)
    if kind == "Top":  # a ladder over the cornice: that stands out up to 85 and ends 434.8 over this floor
        x, y = e.half - 50, 95.0
        ladder(iron, x, y, e.TOP - 1, 470, over=(-39.0, 470.0, 335.0), first=e.TOP + 24)
        for s in (-1, 1):
            for z, back in ((e.TOP + 128, 0), (294, 0)):
                iron.bar((x + s * 22.3, back - 2, z), (x + s * 22.3, y + 2, z), 4.0, 0.9, "Iron", broad=(1, 0, 0), rust=0.3, parts=3, bow=0.3)
                iron.plate((x + s * 22.3, -0.4, z), (0, 1, 0), 8, 9, 1.2, "Rust")
            iron.bar((x + s * 22.3, -39, 441), (x + s * 22.3, y + 2, 441), 4.0, 0.9, "Iron", broad=(1, 0, 0), rust=0.3, parts=3, bow=0.2)
    if kind == "Drop":  # the ladder to the street, pulled up into its guides
        x, y = (gap[0] + gap[1]) / 2, e.depth + 6.0
        ladder(iron, x, y, 406.4 * 0 - 76.4, 292, first=-58)
        for s in (-1, 1):
            gx = x + s * 26.5
            iron.run([(gx, y - 3.0, 26), (gx, y - 3.0, 200), (gx, y - 3.0, e.TOP + FLOOR - 1.5)], [(s * a, b) for a, b in angle_iron(3.6, 0.6)][::s], ["Iron", "Iron"], (0, 1, 0))
            for z in (e.TOP - 2.2, e.RAIL - 6, 226):
                deep = e.depth - 0.4 if z < 200 else y - 3.4
                iron.bar((gx + s * 1.6, deep, z), (gx + s * 1.6, y + 3.8, z), 4.2, 0.9, "Iron", broad=(1, 0, 0), rust=0.4)
                iron.bar((gx + s * 2.0, y + 3.6, z), (x + s * 18.5, y + 3.6, z), 4.2, 0.8, "Iron", broad=(0, 1, 0), rust=0.4)
        iron.bar((x - 28.5, y - 1.6, e.TOP + FLOOR - 4), (x + 28.5, y - 1.6, e.TOP + FLOOR - 4), 5, 0.9, "Iron", broad=(0, 1, 0), rust=0.3, parts=2)
        iron.rod(rounded([(x + 30, e.depth - 1.6, e.RAIL - 14), (x + 12, y + 1, e.RAIL - 9), (x + 8, y + 5, e.RAIL - 9), (x + 6, y + 5, e.RAIL - 14)], 3, 3), 0.8, "Rust", 6)
        for s in (gap[0], gap[1]):
            pass
        iron.bar((gap[0], e.depth - 1.6, e.TOP + 50), (gap[1], e.depth - 1.6, e.TOP + 50), 3.2, 0.8, "Iron", broad=(0, 1, 0), rust=0.3)
    iron.done()
    return kit.finish(PACKAGE, title=title, max_texture=1024)


@model
def FrontFireEscapeA():
    escape("FrontFireEscapeA", FAMILY_A, 3, title="Fire escape, one floor")


@model
def FrontFireEscapeATop():
    escape("FrontFireEscapeATop", FAMILY_A, 5, "Top", title="Fire escape, top floor with the ladder to the roof")


@model
def FrontFireEscapeADrop():
    escape("FrontFireEscapeADrop", FAMILY_A, 7, "Drop", title="Fire escape, lowest floor with the drop ladder")


@model
def FrontFireEscapeB():
    escape("FrontFireEscapeB", FAMILY_B, 13, railing=railing_b, title="Fire escape with rings and scrolls, one floor")


@model
def FrontFireEscapeBTop():
    escape("FrontFireEscapeBTop", FAMILY_B, 15, "Top", railing=railing_b, title="Fire escape with rings and scrolls, top floor with the ladder to the roof")


@model
def FrontFireEscapeBDrop():
    escape("FrontFireEscapeBDrop", FAMILY_B, 17, "Drop", railing=railing_b, title="Fire escape with rings and scrolls, lowest floor with the drop ladder")


# ---------------------------------------------------------------- models from Poly Haven

class Borrowed:
    """A model from polyhaven.com (CC0) at 1k: its parts as objects, its pictures by address."""

    def __init__(self, kit, name, slots, only=None, factors=None):
        note = street.CACHE / "models" / f"{name}_1k.json"
        if note.is_file():
            listed = json.loads(note.read_text(encoding="utf-8"))
        else:
            found = json.loads(street._get(f"https://api.polyhaven.com/files/{name}"))["gltf"]["1k"]["gltf"]
            about = json.loads(street._get(f"https://api.polyhaven.com/info/{name}"))
            listed = {"main": found["url"], "files": {k: v["url"] for k, v in found["include"].items()}, "title": about["name"], "authors": sorted(about["authors"])}
            note.parent.mkdir(parents=True, exist_ok=True)
            note.write_text(json.dumps(listed), encoding="utf-8")
        folder = street.CACHE / "models" / name
        main = street._kept(listed["main"], folder / listed["main"].rsplit("/", 1)[1])
        for path, url in listed["files"].items():
            street._kept(url, folder / path)
        document = json.loads(main.read_text(encoding="utf-8"))
        self.kit, self.name = kit, name
        everything = lib.load(main)
        self.objects = [o for o in everything if only is None or only(o.name)]
        for o in everything:
            if o not in self.objects:
                bpy.data.objects.remove(o)
        looks = {m["name"]: m for m in document["materials"]}
        for o in self.objects:
            for s in o.material_slots:
                old = s.material.name
                slot = slots.get(old, slots.get("*"))
                if slot not in kit.slots and slot not in street.SLOTS_OF_OURS:
                    look = looks[old] if old in looks else looks[old.rsplit(".", 1)[0]]
                    kit.slots[slot] = {"set": self._pictures(document, look, listed, folder), "name": name, "tile": 0, "turn": False, "factors": dict((factors or {}).get(slot, {}))}
                s.material = bpy.data.materials.get(slot) or bpy.data.materials.new(slot)
        credit = {"title": listed["title"], "author": ", ".join(listed["authors"]), "licence": "CC0-1.0", "source": f"https://polyhaven.com/a/{name}", "taken_from": f"https://api.polyhaven.com/files/{name}"}
        kit.sources = [x for x in getattr(kit, "sources", []) if x["source"] != credit["source"]] + [credit]

    def _pictures(self, document, look, listed, folder):
        made, pbr = {}, look.get("pbrMetallicRoughness", {})
        for role, texture in (("color", pbr.get("baseColorTexture")), ("normal", look.get("normalTexture")), ("orm", pbr.get("metallicRoughnessTexture"))):
            if texture:
                path = document["images"][document["textures"][texture["index"]]["source"]]["uri"]
                data = (folder / path).read_bytes()
                made[role] = {"path": f"Models/{self.name}/{path.rsplit('/', 1)[1]}", "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data), "url": listed["files"][path]}
        return made

    def part(self, *names):
        """The objects whose names start so."""
        return [o for o in self.objects if any(o.name.startswith(n) for n in names)]

    def put(self, at=(0, 0, 0), yaw=0.0, scale=1.0, objects=None, tilt=0.0, roll=0.0, copy=False, among=None):
        """Turns by yaw around z (x towards y), then by tilt (the front down) and moves, all in the coordinates of the layout."""
        objects = self.objects if objects is None else objects
        if copy:
            fresh = []
            for o in objects:
                c = bpy.data.objects.new(o.name, o.data.copy())
                bpy.context.scene.collection.objects.link(c)
                fresh.append(c)
            objects = fresh
        k = scale if isinstance(scale, (tuple, list)) else (scale,) * 3
        m = (mathutils.Matrix.Translation(lib.place(at)) @ mathutils.Matrix.Rotation(-math.radians(yaw), 4, "Z") @ mathutils.Matrix.Rotation(math.radians(tilt), 4, "X")
             @ mathutils.Matrix.Rotation(math.radians(roll), 4, "Y") @ mathutils.Matrix.Diagonal((*k, 1)))
        for o in objects:
            o.data.transform(m)
        return objects

    def slim(self, target, objects=None):
        """Fewer triangles, shared out by how many each part has."""
        objects = self.objects if objects is None else objects
        now = sum(lib.triangles(o) for o in objects)
        if now > target:
            for o in objects:
                lib.slim(o, max(12, int(lib.triangles(o) * target / now)))
        return objects


def done(kit, title, **more):
    """Kit.finish with the credits of what was borrowed."""
    sources = getattr(kit, "sources", None)
    credit = None
    if sources:
        names = ", ".join(x["title"] for x in sources)
        textures = sorted({s["name"] for s in kit.slots.values() if s["name"]} - {x["source"].rsplit("/", 1)[1] for x in sources})
        credit = {"title": title, "author": "Peak", "licence": "CC0-1.0", "source": f"Tools/assets/street/build_{PACKAGE}.py",
                  "changes": f"Built by us with parts of the CC0 models {names} from polyhaven.com, made smaller, with fewer triangles and other parts added"
                             + (f"; CC0 textures {', '.join(textures)} from polyhaven.com." if textures else ".")}
    return kit.finish(PACKAGE, title=title, credit=credit, sources=sources, max_texture=more.pop("max_texture", 1024), **more)


# ---------------------------------------------------------------- small things on the wall

def picture_zinc():
    """Galvanised sheet and pipe after years outside: grey flowers, white bloom, brown runs. Covers 100 cm."""
    s = 1024
    r = numpy.random.default_rng(21)
    wide, mid, fine = noise(s, 60, 500, 1.4, 22), noise(s, 10, 90, 1.2, 23), noise(s, 2, 8, 0.6, 24)
    flowers = noise(s, 9, 26, 0.2, 25)
    runs = noise(s, 5, 160, 1.0, 26, (1, 8))
    c = (0.50 + 0.05 * wide + 0.035 * mid + 0.03 * numpy.sign(flowers) * numpy.abs(flowers) ** 0.6 + 0.02 * fine)[..., None] * numpy.array([0.97, 1.0, 1.02])
    bloom = ramp(mid + 0.8 * wide, 0.7, 1.5)
    c = mixed(c, [0.72, 0.72, 0.70], bloom * 0.55)
    stain = ramp(runs + 0.5 * wide, 0.75, 1.5)
    c = mixed(c, [0.34, 0.25, 0.18], stain * 0.55)
    return keep("zinc", c, 0.5 * soft(mid, 3) + 0.25 * fine, 0.42 + 0.06 * flowers + 0.3 * bloom + 0.3 * stain, metal=numpy.clip(0.75 - 0.6 * bloom - 0.6 * stain, 0, 1))


def picture_fins():
    """The back of an air conditioner: thin upright fins, bent in places, with dust. Covers 24 cm."""
    s = 512
    y, x = numpy.mgrid[0:s, 0:s] / s
    bent = noise(s, 40, 200, 1.2, 31)
    crushed = ramp(noise(s, 30, 120, 1.0, 32), 0.8, 1.1)
    wave = numpy.sin(2 * math.pi * (x * 96 + 0.55 * bent * 2))
    tubes = ramp(numpy.cos(2 * math.pi * y * 8), 0.86, 0.95)
    dust = ramp(noise(s, 6, 200, 1.3, 33) + 0.6 * bent, -0.1, 1.2)
    c = (0.30 + 0.16 * wave * (1 - 0.6 * crushed) + 0.05 * tubes)[..., None] * numpy.array([1.0, 1.0, 1.0])
    c = mixed(c, [0.33, 0.30, 0.26], dust * 0.65)
    return keep("fins", c, 1.2 * wave * (1 - 0.6 * crushed), 0.5 + 0.35 * dust, metal=0.6 * (1 - dust))


def wall_bracket(iron, x, y, z, drop, slot="Iron", wide=2.6):
    """An angle bracket: arm to y at height z, strut down to the wall."""
    iron.bar((x, 0, z), (x, y, z), wide, 0.5, slot)
    iron.bar((x, 0.4, z + 1), (x, 0.4, z - drop - 3), wide, 0.5, slot, broad=(0, 1, 0))
    iron.bar((x, 0.7, z - drop), (x, y - 3, z - 0.6), 1.8, 0.5, slot, broad=(0, 0.7, 0.7))
    for h in (z - 4, z - drop - 1):
        iron.rivet((x, 0.6, h), (0, 1, 0), 0.8, "Rust" if "Rust" in iron.slots else slot, 0.5)


def air_unit(name, old, seed):
    kit = fronts.Kit(name, seed)
    r = kit.random
    if old:
        kit.use("Case", "rusty_metal_02", tile=130, tint=[0.70, 0.64, 0.52], tinted=True)
        kit.use("Wood", "weathered_brown_planks", tile=150, tint=[0.9, 0.85, 0.8])
    else:
        own(kit, "Case", "iron", 160, tinted=True, tint=[0.95, 0.93, 0.86], normal_strength=0.2)
    own(kit, "Fins", "fins", 24)
    own(kit, "Rust", "rust", 120)
    tilt = ("x", -2.2 if old else -1.2, (0, 0, 20))  # it leans outwards, so that the water runs off
    w, h, front = 30.0, 40.0, 40.0
    kit.box((-w, -24, 0.6), (w, front - 3.4, h), "Case", bevel=1.3, segments=2, turn=tilt)
    # The back: a frame, fins behind it, a guard of bars before them.
    for lo, hi in (((-w, 0.6), (w, 4.6)), ((-w, h - 3.6), (w, h))):
        kit.box((lo[0], front - 4, lo[1]), (hi[0], front, hi[1]), "Case", bevel=0.9, grain="x", turn=tilt)
    for x0, x1 in ((-w, -w + 3.6), (w - 3.6, w)):
        kit.box((x0, front - 4, 4.2), (x1, front - 0.05, h - 3.2), "Case", bevel=0.7, turn=tilt)
    kit.quad([(-w + 3, front - 2.6, 4), (w - 3, front - 2.6, 4), (w - 3, front - 2.6, h - 3), (-w + 3, front - 2.6, h - 3)], (0, 1, 0), "Fins")
    iron = Iron(kit, ["Case", "Rust"], 160, seed)
    for i in range(10):
        z = 7.2 + i * 3.05
        bend = r.uniform(0.8, 2.2) if old and i in (4, 5) else 0
        iron.run([(-w + 3.2, front - 1.2, z), (-8, front - 1.2 - bend * 0.3, z - bend), (6, front - 1.2 - bend * 0.3, z - bend), (w - 3.2, front - 1.2, z)], flat_bar(0.9, 0.45, 0.12), "Case", (0, 0.5, 1))
    for x in (-13.5, 0, 13.5):
        iron.bar((x, front - 1.6, 4.4), (x, front - 1.6, h - 3.4), 0.8, 0.5, "Case", broad=(0, 1, 0))
    for s in (-1, 1):  # slits in the sides, pressed out of the sheet
        for i in range(9):
            for y in (8, 21):
                iron.outline([(y, 9 + i * 2.7), (y + 11, 9 + i * 2.7), (y + 11, 10.1 + i * 2.7), (y, 10.6 + i * 2.7)], min(s * (w - 0.3), s * (w + 0.65)), max(s * (w - 0.3), s * (w + 0.65)), "Case", axis="x")
        for y in (3, 34.5):
            for z in (5, 36):
                iron.rivet((s * w, y, z), (s, 0, 0), 0.6, "Rust", 0.35)
    iron.warp(lambda p: mathutils.Matrix.Translation((0, 0, 20)) @ mathutils.Matrix.Rotation(math.radians(tilt[1]), 4, "X") @ mathutils.Matrix.Translation((0, 0, -20)) @ p)
    iron.done()
    # What closes the window beside it: folded plastic, or a board.
    for s in (-1, 1):
        if old and s > 0:
            kit.box((w + 0.4, -13, 0.2), (45.6, -11.2, h + 1), "Wood", bevel=0.2, grain="z")
            continue
        n = 5
        fold = [(s * (w + (45.6 - w) * i / n), -10.2 - (1.8 if i % 2 else 0)) for i in range(n + 1)]
        kit.profile(fold + [(x, y - 0.5) for x, y in reversed(fold)], 1.6, h - 1, "Case", axis="z", bevel=0)
        kit.box((min(s * w, s * 45.7), -13.4, 0.1), (max(s * w, s * 45.7), -9.2, 1.8), "Case", bevel=0.3, grain="x")
    kit.box((-45.7, -13.6, h - 0.4), (45.7, -9.0, h + 2.2), "Case", bevel=0.4, grain="x")
    iron = Iron(kit, ["Rust"], 120, seed + 1)
    for x in (-19, 19):  # carried by two brackets over the sill
        iron.bar((x, -8, -0.2), (x, 33, -1.2), 3.0, 0.5, "Rust")
        iron.bar((x, 7.2, -1), (x, 7.2, -9), 2.6, 0.5, "Rust", broad=(0, 1, 0))
        iron.bar((x, 30, -1.4), (x, 0.8, -36), 2.6, 0.5, "Rust", broad=(0, 1, -1))
        iron.plate((x, -0.2, -36), (0, 1, 0), 5, 9, 0.6, "Rust")
        iron.nut((x, 0.3, -38), (0, 1, 0), 1.0, "Rust", 0.5)
    iron.done()
    if old:
        kit.box((-22, 26, -0.4), (22, 31.5, 1.6), "Wood", bevel=0.3, grain="x", turn=("z", 2, (0, 28, 0)))
    done(kit, "Air conditioner in a window" + (", old" if old else ""), lods=[1.0, 0.45, 0.15])


@model
def FrontWindowAirUnit():
    air_unit("FrontWindowAirUnit", False, 21)


@model
def FrontWindowAirUnitOld():
    air_unit("FrontWindowAirUnitOld", True, 22)


@model
def FrontDish():
    kit = fronts.Kit("FrontDish", 23)
    own(kit, "Case", "iron", 140, tinted=True, tint=[0.86, 0.86, 0.84], normal_strength=0.2)
    own(kit, "Zinc", "zinc", 100)
    kit.plain("Cable", "#1d1d1e", 0.55)
    iron = Iron(kit, ["Zinc", "Cable"], 100, 23)
    iron.plate((0, 0, 0), (0, 1, 0), 15, 20, 0.4, "Zinc")
    for x in (-5, 5):
        for z in (-7.5, 7.5):
            iron.nut((x, 0.4, z), (0, 1, 0), 0.8, "Zinc", 0.6)
    iron.rod(rounded([(0, 0.4, -3), (0, 30, 6), (0, 34, 40)], 16, 6), 2.1, "Zinc", 12)
    aim = mathutils.Matrix.Translation((0, 36, 40)) @ mathutils.Matrix.Rotation(math.radians(-24), 4, "Z") @ mathutils.Matrix.Rotation(math.radians(24), 4, "X")
    head = Iron(kit, ["Zinc", "Cable"], 100, 24)
    head.outline([(-5, -9), (5, -9), (5, 9), (-5, 9)], 0, 6, "Zinc", "y", 0.5)
    head.rod(rounded([(0, 5, -16), (0, 26, -27), (0, 45, -12)], 8, 4), 1.1, "Zinc", 8)
    head.run([(0, 41, -17), (0, 45, -12.5), (0, 48, -8), (0, 49, -6.4)], round_bar(1, 12), ["Zinc", "Cable", "Zinc"], (1, 0, 0), scale=[2.4, 3.0, 3.0, 2.2])
    head.run([(0, 47, -9.4), (0, 41.5, -5.6)], round_bar(3.4, 12), "Cable", (1, 0, 0))
    head.warp(lambda p: aim @ p)
    head.done()
    bowl = bmesh.new()
    rings = []
    for front, depth in ((True, 0.0), (False, -0.5)):
        for i in range(9):
            q = i / 8
            radius = 29.5 * q
            rings.append([bowl.verts.new((radius * 0.94 * math.cos(2 * math.pi * k / 36), 8.0 + 6.5 * q * q + depth, radius * math.sin(2 * math.pi * k / 36))) for k in range(36)] if i else [bowl.verts.new((0, 8.0 + depth, 0))])
        if front:
            for add, up in ((0.7, 0.15), (0.9, -0.5)):
                rings.append([bowl.verts.new(((29.5 + add) * 0.94 * math.cos(2 * math.pi * k / 36), 14.5 + up, (29.5 + add) * math.sin(2 * math.pi * k / 36))) for k in range(36)])
    order = rings[:11] + list(reversed(rings[11:]))
    for a, b in zip(order, order[1:]):
        for k in range(36):
            ring = list(dict.fromkeys([a[k % len(a)], a[(k + 1) % 36 % len(a)], b[(k + 1) % 36 % len(b)], b[k % len(b)]]))
            bowl.faces.new(ring)
    bmesh.ops.transform(bowl, matrix=aim, verts=bowl.verts)
    kit.add(bowl, "Case")
    lnb = aim @ V((0, 48, -8.5))
    iron.rod(rounded([lnb, aim @ V((2, 30, -29)), aim @ V((1.5, 6, -20)), (3.4, 31, 18), (3.0, 12, -4), (4, 1.6, -16), (4.4, 0.9, -34), (2.5, 0.8, -70)], 9, 4), 0.35, "Cable", 6)
    for z in (-24, -52):
        iron.plate((3.9 if z > -40 else 3.3, 0.2, z), (0, 1, 0), 2.4, 1.0, 1.0, "Cable")
    iron.done()
    done(kit, "Satellite dish on an arm")


def cable(iron, points, radius, slot, sides=6, steps=9):
    """A cable through the points, smooth, hanging a little between them."""
    way = []
    P = [V(p) for p in points]
    for i in range(len(P) - 1):
        a, b, c, d = P[max(i - 1, 0)], P[i], P[i + 1], P[min(i + 2, len(P) - 1)]
        for k in range(steps):
            t = k / steps
            way.append(0.5 * ((2 * b) + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    way.append(P[-1])
    iron.run(way, round_bar(radius, sides), slot, (0.13, 1, 0.21))


@model
def FrontCables():
    """300 cm along the wall: the ends fit the next piece."""
    kit = fronts.Kit("FrontCables", 25)
    kit.plain("Cable", "#19191a", 0.55)
    kit.plain("CableLight", "#8d897e", 0.6)
    own(kit, "Zinc", "zinc", 100)
    r, iron = kit.random, Iron(kit, ["Cable", "CableLight", "Zinc"], 100, 25)
    clips = [-150, -88, -21, 34, 97, 150]
    for n, (z, radius, slot, slack) in enumerate(((0, 0.95, "Cable", 2.0), (-2.2, 0.55, "Cable", 5.0), (-3.4, 0.5, "CableLight", 3.0), (1.7, 0.4, "Cable", 9.0), (-4.6, 0.4, "Cable", 14.0))):
        way = []
        for a, b in zip(clips, clips[1:]):
            way += [(a, radius + 0.5, z + (0 if a == -150 else r.uniform(-0.4, 0.4)))]
            low = slack * r.uniform(0.3, 1.0)
            way += [(a + (b - a) * 0.28, radius + 0.7 + low * 0.10, z - low * 0.8), (a + (b - a) * 0.66, radius + 0.9 + low * 0.14, z - low * 0.9)]
        way.append((150, radius + 0.5, z))
        cable(iron, way, radius, slot, 6, 5)
    for x in clips[1:-1]:
        iron.run([(x, 0, 3.6), (x, 1.4, 3.4), (x, 2.7, 1.6), (x, 2.7, -4.0), (x, 1.4, -6.0), (x, 0, -6.2)], flat_bar(1.8, 0.2, 0.05), "Zinc", (0, 1, 0))
    # A box where the television cable splits, and a coil that somebody hung up.
    iron.outline([(52, -9), (61, -9), (61, -3), (52, -3)], 0, 3.2, "Zinc", "y", 0.4)
    for x in (54, 56.5, 59):
        iron.rod([(x, 1.8, -9), (x, 1.8, -11.5)], 0.65, "Zinc", 8)
    cable(iron, [(56.5, 1.8, -11), (56, 2.4, -20), (62, 2.0, -31), (72, 1.4, -26), (75, 1.0, -12), (76, 0.8, -5)], 0.35, "CableLight", 6, 5)
    coil = []
    for i in range(46):
        a = i / 46 * 2 * math.pi * 4
        coil.append((-60 + (9.5 + r.uniform(-1, 1)) * math.sin(a), 1.2 + 0.5 * (i // 12) + r.uniform(-0.2, 0.2), -13 - (11.5 + r.uniform(-1.2, 1.2)) * math.cos(a) * (1.1 if math.cos(a) > 0 else 0.95)))
    cable(iron, coil, 0.4, "Cable", 6, 2)
    iron.done()
    done(kit, "Loose cables along a wall")


@model
def FrontCablesUp():
    """One floor of cables going up; ends fit the next piece."""
    kit = fronts.Kit("FrontCablesUp", 26)
    kit.plain("Cable", "#19191a", 0.55)
    kit.plain("CableLight", "#8d897e", 0.6)
    own(kit, "Zinc", "zinc", 100)
    r, iron = kit.random, Iron(kit, ["Cable", "CableLight", "Zinc"], 100, 26)
    ties = [0, 52, 118, 171, 240, FLOOR]
    for x, radius, slot, slack in ((-2.6, 1.1, "Cable", 0.8), (-0.4, 0.7, "Cable", 1.6), (1.1, 0.55, "CableLight", 2.2), (2.4, 0.5, "Cable", 3.5), (3.5, 0.4, "Cable", 9.0)):
        way = []
        for a, b in zip(ties, ties[1:]):
            off = slack * r.uniform(-0.5, 1.0)
            way += [(x + (0 if a == 0 else r.uniform(-0.3, 0.3)), radius + 0.4, a), (x + off, radius + 0.6 + abs(off) * 0.5, a + (b - a) * 0.45)]
        way.append((x, radius + 0.4, FLOOR))
        cable(iron, way, radius, slot, 6, 6)
    for z in ties[1:-1]:
        iron.run([(-5.2, 0, z), (-4.6, 1.5, z), (-3.2, 2.9, z), (2.6, 2.5, z), (4.4, 1.2, z), (5.2, 0, z)], flat_bar(1.8, 0.2, 0.05), "Zinc", (0, 1, 0.01))
    iron.outline([(5, 86), (17, 86), (17, 104), (5, 104)], 0, 6, "Zinc", "y", 0.5)
    iron.rivet((11, 6, 101), (0, 1, 0), 0.7, "Zinc")
    iron.rivet((11, 6, 89), (0, 1, 0), 0.7, "Zinc")
    cable(iron, [(9, 3, 86), (8.5, 3.6, 76), (5, 2.4, 66), (3.4, 1.4, 54)], 0.45, "CableLight", 6, 5)
    cable(iron, [(14, 3, 86), (14.6, 4.6, 70), (19, 5.0, 60), (24, 3.0, 66), (26, 0.4, 74)], 0.45, "Cable", 6, 5)
    iron.done()
    done(kit, "Cables going up a wall, one floor")


@model
def FrontConduit():
    """One floor of steel conduit with a pull box; ends fit the next piece."""
    kit = fronts.Kit("FrontConduit", 27)
    own(kit, "Zinc", "zinc", 100)
    own(kit, "Rust", "rust", 120)
    iron = Iron(kit, ["Zinc", "Rust"], 100, 27)
    y = 3.3
    iron.rod([(0, y, 0), (0, y, 118)], 1.65, "Zinc", 12)
    iron.rod([(0, y, 142), (0, y, FLOOR)], 1.65, "Zinc", 12)
    iron.rod([(6.5, 2.4, 0), (6.5, 2.4, 118)], 1.1, "Zinc", 10)
    iron.outline([(-7, 118), (13, 118), (13, 142), (-7, 142)], 0, 10, "Zinc", "y", 0.4)
    iron.outline([(-7.8, 117.2), (13.8, 117.2), (13.8, 142.8), (-7.8, 142.8)], 10, 10.6, "Zinc", "y", 0.2)
    for x in (-5.8, 11.8):
        for z in (119.4, 140.6):
            iron.rivet((x, 10.6, z), (0, 1, 0), 0.6, "Rust", 0.4)
    for z in (62, 214):  # couplings with their screws
        iron.rod([(0, y, z - 3.4), (0, y, z + 3.4)], 2.05, "Zinc", 12)
        iron.nut((0, y + 1.9, z), (0, 1, 0), 0.45, "Rust", 0.2)
    for z in (116.2, 143.8):
        iron.run([(0, y, z - 1.2), (0, y, z + 1.2)], round_bar(2.5, 6), "Zinc", (1, 0, 0))
    iron.run([(6.5, 2.4, 115.2), (6.5, 2.4, 117.4)], round_bar(1.8, 6), "Zinc", (1, 0, 0))
    for z in (24, 92, 176, 262):  # one-hole straps
        w = 1.65
        iron.run([(-4.6, 0.15, z), (-2.4, 0.4, z), (-1.9, 3.2, z), (-1.2, 5.0, z), (0, 5.35, z), (1.2, 5.0, z), (1.9, 3.2, z), (1.9, 0.2, z)], flat_bar(2.2, 0.25, 0.06), "Zinc", (0, 1, 0.01))
        iron.rivet((-3.7, 0.3, z), (0, 1, 0), 0.75, "Rust", 0.5)
        if z < 118:
            iron.run([(10, 0.15, z), (8.2, 0.3, z), (7.9, 2.4, z), (7.3, 3.5, z), (6.5, 3.8, z), (5.6, 3.5, z), (5.2, 2.2, z), (5.2, 0.2, z)], flat_bar(1.8, 0.22, 0.06), "Zinc", (0, 1, 0.01))
    iron.rod(rounded([(13, 5, 130), (28, 5, 130), (28, 5, 152), (28, -2, 152)], 6, 4), 1.1, "Zinc", 10)
    iron.done()
    done(kit, "Electric conduit with a pull box, one floor")


LAMPLIGHT = (9.0, 5.6, 2.5)  # what a lit bulb gives off


@model
def FrontCamera():
    kit = fronts.Kit("FrontCamera", 28)
    b = Borrowed(kit, "security_camera_02", {"security_camera_02": "Camera", "security_camera_02_glass": "Lens"})
    kit.plain("Lens", "#050607", 0.06)
    b.slim(5200)
    kit.take(b.objects)
    done(kit, "Security camera on a wall", lods=[1.0, 0.35, 0.1])


@model
def FrontCameraOld():
    kit = fronts.Kit("FrontCameraOld", 29)
    b = Borrowed(kit, "security_camera_01", {"security_camera_01": "Camera", "security_camera_01_glass": "Lens"})
    kit.plain("Lens", "#050607", 0.06)
    b.slim(5200)
    lo, hi = lib.bounds(b.objects)
    b.put(at=(0, -float(lo[1]), 0))
    kit.take(b.objects)
    done(kit, "Older security camera on a wall", lods=[1.0, 0.35, 0.1])


@model
def FrontLampCage():
    kit = fronts.Kit("FrontLampCage", 30)
    kit.plain("Glow", "#ffe6c0", 0.35, glow=LAMPLIGHT)
    b = Borrowed(kit, "industrial_wall_lamp", {"industrial_wall_lamp": "Lamp", "industrial_wall_lamp_glass": "Glow"})
    kit.take(b.objects)
    done(kit, "Caged lamp on a wall")


@model
def FrontLampYard():
    kit = fronts.Kit("FrontLampYard", 31)
    kit.plain("Glow", "#e8fff0", 0.35, glow=(4.6, 6.0, 5.0))
    b = Borrowed(kit, "security_light", {"security_light": "Lamp", "security_light_bulb": "Glow", "security_light_glass": "Glow"})
    lo, hi = lib.bounds(b.objects)
    b.put(at=(0, -float(lo[1]), 0))
    kit.take(b.objects)
    done(kit, "Yard lamp on a wall")


@model
def FrontLampGooseneck():
    kit = fronts.Kit("FrontLampGooseneck", 32)
    own(kit, "Case", "iron", 140, tinted=True, normal_strength=0.2, roughness=0.7)
    kit.plain("Inside", "#d8d4c6", 0.4)
    kit.plain("Glow", "#ffe6c0", 0.35, glow=LAMPLIGHT)
    iron = Iron(kit, ["Case"], 140, 32)
    iron.run([(0, 0, 0), (0, 0.9, 0), (0, 1.6, 0), (0, 2.6, 0)], round_bar(1.0, 20), "Case", (0, 0, 1), scale=[5.8, 5.8, 4.6, 1.7])
    for x, z in ((-4, 0), (4, 0)):
        iron.rivet((x, 1.2, z), (0, 1, 0), 0.6, "Case")
    iron.rod(rounded([(0, 1, 0), (0, 14, 0), (0, 26, 26), (0, 66, 26), (0, 66, 5)], 16, 7), 1.25, "Case", 12)
    iron.done()
    out = [(1.9, 6.5), (3.1, 6.0), (3.3, 1.0), (4.2, 0.0), (8.0, -2.0), (13.2, -7.0), (16.6, -13.0), (17.6, -15.6), (18.6, -16.2), (18.6, -16.7), (17.2, -16.3)]
    kit.lathe((0, 66, 0), [(0, 6.6)] + out, "Case", sides=32)
    kit.lathe((0, 66, 0), [(17.2, -16.3), (16.0, -12.8), (12.6, -6.8), (7.4, -2.2), (0, -0.6)], "Inside", sides=32)
    kit.lathe((0, 66, 0), [(0, -14.2), (1.8, -13.7), (3.2, -11.6), (3.3, -9.6), (2.2, -6.6), (1.5, -4.8), (1.5, -1.2)], "Glow", sides=16)
    done(kit, "Gooseneck lamp over a door or a sign")


def downpipe_kit(name, seed):
    kit = fronts.Kit(name, seed)
    own(kit, "Case", "iron", 130, tinted=True, normal_strength=0.4)
    own(kit, "Rust", "rust", 120)
    return kit, Iron(kit, ["Case", "Rust"], 130, seed)


def pipe_holder(iron, y, z, radius):
    """A band around the pipe with two ears on the wall."""
    ring = [(radius + 0.35) * math.sin(a) for a in ()]
    way = [(-radius - 3.4, 0.4, z), (-radius - 1.0, 0.6, z), (-radius - 0.35, 2.4, z)]
    way += [((radius + 0.4) * math.cos(math.pi * (1 - k / 10)), y + (radius + 0.4) * math.sin(math.pi * (1 - k / 10)) , z) for k in range(11)]
    way += [(radius + 0.35, 2.4, z), (radius + 1.0, 0.6, z), (radius + 3.4, 0.4, z)]
    iron.run(way, flat_bar(2.8, 0.35, 0.08), "Rust" if iron.random.random() < 0.4 else "Case", (0, 1, 0.01))
    for s in (-1, 1):
        iron.rivet((s * (radius + 2.5), 0.6, z), (0, 1, 0), 0.8, "Rust", 0.5)


PIPE_Y, PIPE_R = 8.6, 5.0


@model
def FrontDownpipe():
    kit, iron = downpipe_kit("FrontDownpipe", 33)
    iron.rod([(0, PIPE_Y, 0), (0, PIPE_Y, 100), (0.2, PIPE_Y, 200), (0, PIPE_Y, FLOOR)], PIPE_R, "Case", 18, ends=False)
    iron.run([(0, PIPE_Y, 0), (0, PIPE_Y, 0.4), (0, PIPE_Y, 7.6), (0, PIPE_Y, 8.6)], round_bar(1.0, 18), "Case", (0, 1, 0), scale=[PIPE_R + 0.15, PIPE_R + 0.65, PIPE_R + 0.65, PIPE_R + 0.05], ends=False)
    iron.bar((-2.5, PIPE_Y + 4.5, 8), (-2.5, PIPE_Y + 4.5, FLOOR), 0.9, 0.5, "Case", broad=(-0.5, 0.9, 0))
    for z in (70, 226):
        pipe_holder(iron, PIPE_Y, z, PIPE_R)
    iron.done()
    done(kit, "Downpipe, one floor")


@model
def FrontDownpipeFoot():
    """The ground floor's: cast iron below, where carts and feet hit it, and a shoe that spills on the pavement."""
    kit, iron = downpipe_kit("FrontDownpipeFoot", 34)
    top = fronts.GROUND
    iron.rod([(0, PIPE_Y, 158), (0, PIPE_Y, 280), (0, PIPE_Y, top)], PIPE_R, "Case", 18, ends=False)
    way = [(0, PIPE_Y, 160)] + [(0, PIPE_Y, z) for z in (120, 60)] + rounded([(0, PIPE_Y, 40), (0, PIPE_Y, 13), (0, 27, 6.4)], 11, 5)
    iron.rod(way, 6.0, ["Case"] * 2 + ["Case"] * 2 + ["Rust"] * (len(way) - 5), 18, broad=(1, 0, 0))
    hub = lambda z, r0: iron.run([(0, PIPE_Y, z), (0, PIPE_Y, z + 0.8), (0, PIPE_Y, z + 3), (0, PIPE_Y, z + 9.5), (0, PIPE_Y, z + 11), (0, PIPE_Y, z + 11.1)], round_bar(1.0, 18), "Case", (0, 1, 0), scale=[r0, r0 + 0.9, r0 + 1.3, r0 + 1.3, r0 + 1.9, r0 - 1.2])
    hub(152, 6.0)
    hub(44, 6.0)
    for z in (30, 136, 250, 372):
        pipe_holder(iron, PIPE_Y, z, 6.0 if z < 150 else PIPE_R)
    iron.done()
    done(kit, "Downpipe of the ground floor with its shoe")


@model
def FrontDownpipeHead():
    """Sits on the last pipe: the box that takes the water, and the spout through the wall."""
    kit, iron = downpipe_kit("FrontDownpipeHead", 35)
    iron.rod([(0, PIPE_Y, 0), (0, PIPE_Y, 34)], PIPE_R, "Case", 18, ends=False)
    pipe_holder(iron, PIPE_Y, 12, PIPE_R)
    rows = [(28, 6.5, 3.2, 14.2), (31, 7.0, 2.0, 15.4), (44, 14.5, 0.6, 20.5), (46, 15.8, 0.2, 21.8), (47, 15.8, 0.2, 21.8), (62, 16.4, 0.2, 22.6), (63, 17.8, 0.1, 24.0), (66, 17.8, 0.1, 24.0), (66, 16.2, 1.4, 22.2), (52, 15.4, 1.4, 21.4)]
    box = bmesh.new()
    rings = [[box.verts.new(p) for p in ((-w, y0, z), (w, y0, z), (w, y1, z), (-w, y1, z))] for z, w, y0, y1 in rows]
    for a, b in zip(rings, rings[1:]):
        for k in range(4):
            box.faces.new((a[k], a[(k + 1) % 4], b[(k + 1) % 4], b[k]))
    box.faces.new(rings[0]); box.faces.new(rings[-1])
    kit.add(box, "Case", shift="random")
    iron.rod(rounded([(0, -4, 84), (0, 11, 84), (0, 11, 60)], 7, 4), PIPE_R, "Case", 18, broad=(1, 0, 0))
    iron.plate((0, 0, 84), (0, 1, 0), 17, 17, 0.6, "Rust")
    for s in (-1, 1):
        iron.bar((s * 18.6, 0.3, 57), (s * 14, 0.3, 57), 3.0, 0.5, "Rust", broad=(0, 1, 0))
        iron.rivet((s * 17.8, 0.6, 57), (0, 1, 0), 0.8, "Rust")
    iron.done()
    done(kit, "Rain head on a downpipe")


@model
def FrontVent():
    kit = fronts.Kit("FrontVent", 36)
    own(kit, "Zinc", "zinc", 100)
    own(kit, "Rust", "rust", 120)
    kit.plain("Dark", "#070707", 0.9)
    w = 17.0
    kit.frame(-w, 0, w, 34, -4, 1.6, 2.6, "Zinc", bevel=0.4)
    kit.quad([(-w + 1, -3.8, 1), (w - 1, -3.8, 1), (w - 1, -3.8, 33), (-w + 1, -3.8, 33)], (0, 1, 0), "Dark")
    iron = Iron(kit, ["Zinc", "Rust"], 100, 36)
    for i in range(7):
        z = 5.4 + i * 3.9
        iron.bar((-w + 2.4, -0.9, z), (w - 2.4, -0.9, z - (1.3 if i == 4 else 0)), 5.0, 0.3, "Zinc", broad=(0, 0.72, 0.70), rust=0.15)
    for x in (-w + 1.4, w - 1.4):
        for z in (1.4, 32.6):
            iron.rivet((x, 1.6, z), (0, 1, 0), 0.6, "Rust", 0.35)
    iron.done()
    done(kit, "Vent with slats")


@model
def FrontVentHood():
    kit = fronts.Kit("FrontVentHood", 37)
    own(kit, "Zinc", "zinc", 100)
    own(kit, "Rust", "rust", 120)
    kit.plain("Dark", "#070707", 0.9)
    w = 13.0
    kit.box((-w - 3, -1, -2), (w + 3, 0.5, 30), "Zinc", bevel=0.2)
    side = [(0, 28), (0, 3), (17, 0), (17.6, 6), (14, 14)]
    kit.profile([(y, z) for y, z in side], -w, w, "Zinc", axis="x", bevel=0.3)
    kit.quad([(-w + 0.8, 0.8, 2.6), (w - 0.8, 0.8, 2.6), (w - 0.8, 16.4, -0.12), (-w + 0.8, 16.4, -0.12)], (0, 0, -1), "Dark")
    iron = Iron(kit, ["Zinc", "Rust"], 100, 37)
    iron.bar((-w - 0.4, 17.4, 0.6), (w + 0.4, 17.4, 0.6), 1.6, 0.4, "Rust", broad=(0, 1, 0), parts=3, rust=0.3, other="Zinc")
    for x in (-w - 1.6, w + 1.6):
        for z in (0, 14, 28):
            iron.rivet((x, 0.5, z), (0, 1, 0), 0.6, "Rust", 0.35)
    iron.done()
    done(kit, "Hood of an exhaust vent")


def cloth(kit, rows, material, at, thick=0.35, smooth=True):
    """A piece of cloth through rows of points, with both sides and a hem. `at(s, t)`, both 0 to 1, gives the place in the picture."""
    P = [[V(p) for p in row] for row in rows]
    n, m = len(P), len(P[0])
    bm = bmesh.new()
    layer = bm.loops.layers.uv.new("UVMap")
    sides = []
    for way in (0.5, -0.5):
        grid = []
        for i in range(n):
            row = []
            for j in range(m):
                a = P[min(i + 1, n - 1)][j] - P[max(i - 1, 0)][j]
                b = P[i][min(j + 1, m - 1)] - P[i][max(j - 1, 0)]
                normal = a.cross(b)
                normal = normal.normalized() if normal.length > 1e-6 else V((0, 1, 0))
                row.append(bm.verts.new(P[i][j] + normal * (thick * way)))
            grid.append(row)
        sides.append(grid)
    where = {}
    for grid in sides:
        for i in range(n):
            for j in range(m):
                where[grid[i][j]] = at(i / (n - 1), j / (m - 1))
    faces = []
    for grid in sides:
        for i in range(n - 1):
            for j in range(m - 1):
                faces.append((grid[i][j], grid[i][j + 1], grid[i + 1][j + 1], grid[i + 1][j]))
    a, b = sides
    for i in range(n - 1):
        faces += [(a[i][0], a[i + 1][0], b[i + 1][0], b[i][0]), (a[i][-1], a[i + 1][-1], b[i + 1][-1], b[i][-1])]
    for j in range(m - 1):
        faces += [(a[0][j], a[0][j + 1], b[0][j + 1], b[0][j]), (a[-1][j], a[-1][j + 1], b[-1][j + 1], b[-1][j])]
    for ring in faces:
        f = bm.faces.new(ring)
        for loop in f.loops:
            loop[layer].uv = where[loop.vert]
    return kit.add(bm, material, uv="keep", smooth=smooth)


def picture_flag():
    """Stars and stripes on woven nylon, a little faded and grey at the open end."""
    from PIL import ImageDraw
    w, h = 1520, 800
    im = Image.new("RGB", (w, h), (232, 228, 218))
    d = ImageDraw.Draw(im)
    for i in range(0, 13, 2):
        d.rectangle([0, round(h * i / 13), w, round(h * (i + 1) / 13) - 1], fill=(158, 32, 44))
    uw, uh = 0.4 * w, h * 7 / 13
    d.rectangle([0, 0, uw, uh], fill=(36, 42, 84))
    for row in range(9):
        for col in range(6 if row % 2 == 0 else 5):
            cx, cy = uw * ((col * 2 + 1 + row % 2) / 12), uh * (row + 1) / 10
            d.polygon([(cx + math.sin(k * math.pi / 5) * (24 if k % 2 == 0 else 9.5), cy - math.cos(k * math.pi / 5) * (24 if k % 2 == 0 else 9.5)) for k in range(10)], fill=(236, 233, 226))
    im = im.resize((1024, 1024), Image.LANCZOS)
    c = numpy.asarray(im, float) / 255
    s = 1024
    y, x = numpy.mgrid[0:s, 0:s] / s
    weave = numpy.sin(2 * math.pi * x * 256) * 0.5 + numpy.sin(2 * math.pi * y * 256) * 0.5
    dirt = ramp(noise(s, 20, 400, 1.3, 41) + 1.4 * (x - 0.75), 0.1, 1.6)
    c = c * (0.93 + 0.07 * weave[..., None] * 0.6) * (1 - 0.05 * noise(s, 30, 300, 1.2, 42)[..., None])
    c = mixed(c, c * [0.72, 0.70, 0.66], dirt)
    return keep("flag", c, 0.35 * weave + 0.9 * soft(noise(s, 12, 120, 1.2, 43), 2), 0.72, quality=85)


@model
def FrontFlag():
    kit = fronts.Kit("FrontFlag", 38)
    own(kit, "Cloth", "flag", 0, normal_strength=0.6)
    kit.plain("Pole", "#cfcac0", 0.35)
    own(kit, "Iron", "iron", 120, tint=[0.05, 0.05, 0.05], normal_strength=0.5)
    kit.plain("Gold", "#b08a3a", 0.35, 0.9)
    lean = math.radians(38)
    along = V((0, math.cos(lean), math.sin(lean)))
    base, tip = V((0, 5, 4)), V((0, 5, 4)) + along * 178
    iron = Iron(kit, ["Iron"], 120, 38)
    iron.plate((0, 0, 0), (0, 1, 0), 9, 16, 1.0, "Iron")
    iron.run([V((0, 0.6, 0.6)), V((0, 3.5, 2.6)), base + along * 2, base + along * 17], round_bar(1.0, 12), "Iron", (1, 0, 0), scale=[3.6, 3.0, 2.7, 2.5])
    for x, z in ((-3, 6), (3, 6), (-3, -6), (3, -6)):
        iron.nut((x, 1.0, z), (0, 1, 0), 0.8, "Iron", 0.4)
    iron.done()
    kit.rod(tuple(base), tuple(tip), 1.55, "Pole", sides=12)
    kit.lathe(tuple(tip), [(0, -1), (1.7, -0.6), (1.8, 0.6), (1.2, 1.4), (2.6, 2.6), (3.2, 4.6), (2.6, 6.6), (0, 7.6)], "Gold", sides=16)
    high, long = 91.0, 152.0
    r = kit.random
    rows = []
    for i in range(34):  # down along the cloth
        t = i / 33
        row = []
        for j in range(30):
            q = j / 29
            hang = tip - along * (6 + q * high)  # the point on the pole it hangs from; q = 0 is the upper edge, at the tip
            fold = 4.6 * min(1, t * 3.0) * math.sin(q * 2 * math.pi * 3.7 + 0.9 * math.sin(2.3 * t) + 0.5) + 2.6 * t * math.sin(q * 2 * math.pi * 1.6 + 2.2 * t)
            gather = (0.5 - q) * high * math.cos(lean) * 0.22 * t
            sag = 1 - 0.03 * math.cos(q * 2 * math.pi * 3.7)
            row.append((fold * 1.0, hang.y - gather - 4 * t * t, hang.z - 1.5 - long * t * sag))
        rows.append(row)
    cloth(kit, rows, "Cloth", lambda s_, t_: (0.004 + 0.992 * s_, 0.996 - 0.992 * t_), thick=0.3)
    for q in (0.03, 0.97):
        p = tip - along * (6 + q * high)
        kit.lathe(tuple(p - along * 0.8), [(1.7, 0), (2.1, 0.3), (2.1, 1.3), (1.7, 1.6)], "Gold", sides=12)
    done(kit, "Flag on a pole", max_texture=1024)


FABRICS = ["#d9d6cc", "#2c3a55", "#a8a59c", "#7c2a2b", "#c7a24a", "#33443a", "#1f1f22", "#8fa3b5"]


def picture_laundry():
    """Sixteen fabrics in a square of four by four."""
    s, n = 1024, 256
    out, bump = numpy.zeros((s, s, 3)), numpy.zeros((s, s))
    y, x = numpy.mgrid[0:n, 0:n] / n
    srgb = lambda code: numpy.array([int(code[i:i + 2], 16) / 255 for i in (1, 3, 5)])
    on = lambda a, b, k: a * (1 - k[..., None]) + b * k[..., None]
    plain = lambda code: numpy.ones((n, n, 3)) * srgb(code)
    stripe = lambda t, count, share: ((t * count) % 1 < share).astype(float)
    cells = [
        plain("#dcd9d0"), plain("#2d3c58") * (0.9 + 0.12 * stripe(x + y, 64, 0.5)[..., None]), on(plain("#d8d5cb"), srgb("#8e2f33"), stripe(y, 9, 0.45)), plain("#a7a49b"),
        plain("#1f2023"), on(plain("#cfd5d9"), srgb("#5677a0"), 0.5 * stripe(x, 12, 0.5) + 0.5 * stripe(y, 12, 0.5)), plain("#7a2a2c"), on(plain("#c9b48c"), srgb("#8a5d3a"), stripe(y, 4, 0.12)),
        plain("#34463b"), on(plain("#d9d2c4"), srgb("#b2565e"), ramp(noise(256, 14, 34, 0.4, 51), 0.55, 0.7)), plain("#c39a3e"), on(plain("#e0ddd4"), srgb("#4a6d86"), stripe(y, 2, 0.08) + stripe(y + 0.08, 2, 0.03)),
        plain("#8ea2b3"), on(plain("#23252b"), srgb("#c9c4b4"), (numpy.abs(x - 0.5) < 0.2) * (numpy.abs(y - 0.35) < 0.10) * (noise(256, 4, 40, 1.0, 52) > -0.35)), plain("#b9778a"), on(plain("#46525e"), srgb("#a8562f"), stripe(x, 5, 0.18) + stripe(y, 5, 0.18) * 0.5)]
    for k, c in enumerate(cells):
        a, b = k // 4 * n, k % 4 * n
        crease = noise(256, 10, 120, 1.3, 60 + k)
        out[a:a + n, b:b + n] = c * (0.94 + 0.07 * crease)[..., None]
        bump[a:a + n, b:b + n] = 1.4 * soft(crease, 2) + 0.12 * (numpy.sin(2 * math.pi * x * 85) + numpy.sin(2 * math.pi * y * 85))
    return keep("laundry", out, bump, 0.85, quality=86)


def garment(kit, x, z_line, wide, high, cell, y=36.0, seed=1, skew=0.0, sway=1.0, neck=0.0, legs=False, sleeves=0.0, over=0.0, taper=1.0):
    """One thing on the line: hangs from z_line at x, `wide` and `high` cm, with folds that open towards the hem."""
    r = random.Random(seed)
    col, row = cell % 4, cell // 4
    a, b, c = (r.uniform(0, 6.28) for _ in range(3))
    waves = max(1.4, wide / 26)

    def spot(s, t):
        return ((col + 0.04 + 0.92 * t) / 4, 1 - (row + 0.04 + 0.92 * s) / 4)

    def piece(x0, w, z0, h, tall=16, across=12, lean=0.0, narrow=taper, inside=lambda s, t: 0.0, wave=waves):
        rows = []
        if over:  # folded over the line
            for i in range(6):
                q = i / 5
                rows.append([(x0 + w * (t - 0.5), y - 0.9 - 0.8 * math.sin(math.pi * q) - 0.6 * math.sin(6.28 * wave * t + b) * (1 - q), z0 + 0.6 - over * (1 - q)) for t in (k / (across - 1) for k in range(across))])
        for i in range(tall):
            s = i / (tall - 1)
            line = []
            for k in range(across):
                t = k / (across - 1)
                w1 = w * (1 + (narrow - 1) * s)
                deep = sway * (0.35 + 2.9 * s ** 0.8) * math.sin(6.28 * wave * t + a + 0.8 * s) + sway * 1.4 * s * math.sin(6.28 * 0.5 * wave * t + c)
                pin = 1.7 * (1 - s) ** 3 * math.sin(math.pi * t) * (0 if over else 1)  # the hem sags between two pegs
                line.append((x0 + w1 * (t - 0.5) * (1 - 0.03 * s) + lean * s + skew * s * high, y + deep + 0.8, z0 + 0.6 - h * s - pin - inside(s, t)))
            rows.append(line)
        cloth(kit, rows, "Cloth", spot, 0.35)

    if legs:
        piece(x, wide, z_line, high * 0.27, 7, 14)
        for m in (-1, 1):
            piece(x + m * wide * 0.255, wide * 0.50, z_line - high * 0.24, high * 0.76, 14, 8, lean=m * r.uniform(-1, 3), narrow=0.74, wave=1.2)
    else:
        piece(x, wide, z_line, high, 18, 16)
        if sleeves:
            for m in (-1, 1):  # hung by its hem, so the arms hang down beside the neck
                piece(x + m * (wide * 0.5 + sleeves * 0.16), sleeves * 0.8, z_line - high * 0.70, sleeves * 1.15, 7, 6, lean=m * sleeves * 0.42, narrow=0.85, wave=0.9)
    for m in (-1, 1):  # pegs
        px = x + m * wide * 0.42
        kit.box((px - 0.7, y - 1.6, z_line - 3.2), (px + 0.7, y + 1.9, z_line + 3.4), "Peg", bevel=0.25, turn=("y", r.uniform(-9, 9), (px, y, z_line)))


@model
def FrontLaundry():
    """Between two windows 366 apart: a line that runs over two pulleys, the lower run full."""
    kit = fronts.Kit("FrontLaundry", 39)
    own(kit, "Cloth", "laundry", 0, normal_strength=0.8)
    kit.plain("Peg", "#a98a5f", 0.7)
    kit.plain("Line", "#b9b4a6", 0.7)
    own(kit, "Iron", "rust", 120)
    half, y = 183.0, 36.0
    sag = lambda x: -7.5 * (1 - (x / half) ** 2)
    iron = Iron(kit, ["Iron", "Line"], 120, 39)
    for s in (-1, 1):
        iron.run([(s * half, 0.2, 9), (s * half, y - 4, 9), (s * half, y, 6)], flat_bar(2.6, 0.7), "Iron", (0, 0.3, 1))
        iron.bar((s * half, 0.6, 14), (s * half, 0.6, -16), 3.0, 0.6, "Iron", broad=(0, 1, 0))
        iron.bar((s * half, 1, -12), (s * half, y - 9, 8.4), 2.0, 0.6, "Iron", broad=(0, 0.6, -0.8))
        wheel = [(-1.0, 5.2), (-0.5, 5.6), (0, 4.8), (0.5, 5.6), (1.0, 5.2), (1.0, 1.2), (-1.0, 1.2)]
        iron.run([(s * half + 5.4 * math.cos(k * math.pi / 9), y, 5 + 5.4 * math.sin(k * math.pi / 9)) for k in range(18)], [(-0.9, -0.5), (0.9, -0.5), (0.9, 0.5), (0, 0.1), (-0.9, 0.5)], "Iron", (0, 1, 0), closed=True)
        for k in range(3):
            q = k * math.pi / 3
            iron.bar((s * half - 5.2 * math.cos(q), y, 5 - 5.2 * math.sin(q)), (s * half + 5.2 * math.cos(q), y, 5 + 5.2 * math.sin(q)), 1.0, 0.5, "Iron", broad=(0, 1, 0))
        iron.rod([(s * half, y - 2.6, 5), (s * half, y + 2.6, 5)], 0.8, "Iron", 8)
    iron.rod([(half * t, y, 0 + sag(half * t) * 1.0 - 0.4) for t in (k / 10 - 1 for k in range(21))], 0.28, "Line", 5)
    iron.rod([(half * t, y, 10.4 + sag(half * t) * 0.35) for t in (k / 10 - 1 for k in range(21))], 0.28, "Line", 5)
    iron.done()
    things = [(-150, 46, 62, 13, {"sleeves": 22}), (-106, 34, 88, 1, {"legs": True}), (-64, 40, 70, 11, {"over": 34.0}), (-22, 44, 60, 2, {"sleeves": 20}), (24, 36, 40, 7, {"over": 30.0}),
              (62, 33, 84, 8, {"legs": True}), (103, 38, 58, 0, {"sleeves": 19}), (146, 40, 74, 5, {"over": 40.0})]
    for i, (x, w, h, cell, more) in enumerate(things):
        garment(kit, x, sag(x) - 0.4, w, h, cell, y, seed=70 + i, skew=0.012 * (i % 3 - 1), sway=1.15, **more)
    done(kit, "Laundry on a line between two windows", max_texture=1024)


def picture_bell():
    """The plate under a sprinkler bell."""
    from PIL import ImageDraw, ImageFont
    im = Image.new("RGB", (1024, 512), (150, 26, 24))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([22, 22, 1002, 490], 26, outline=(226, 220, 204), width=9)
    font = lambda size: ImageFont.truetype("/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf", size)
    for text, size, y in (("SPRINKLER ALARM", 104, 92), ("WHEN BELL RINGS", 82, 232), ("CALL FIRE DEPARTMENT", 82, 342)):
        d.text((512, y), text, font=font(size), fill=(230, 225, 210), anchor="mt")
    c = numpy.asarray(im.resize((512, 512), Image.LANCZOS), float) / 255
    s = 512
    grime = ramp(noise(s, 10, 250, 1.3, 81), 0.2, 1.2)
    chip = ramp(noise(s, 3, 90, 1.5, 82), 1.15, 1.2)
    c = mixed(mixed(c, c * [0.6, 0.55, 0.5], grime * 0.8), [0.32, 0.2, 0.14], chip)
    return keep("bell", c, -1.5 * chip, 0.45 + 0.3 * grime)


@model
def FrontAlarmBell():
    kit = fronts.Kit("FrontAlarmBell", 40)
    own(kit, "Case", "iron", 90, tint=[0.62, 0.075, 0.06], normal_strength=0.3)
    own(kit, "Zinc", "zinc", 100)
    own(kit, "Sign", "bell", 0)
    kit.box((-6, 0, -6), (6, 6.5, 6), "Zinc", bevel=0.8)
    kit.lathe((0, 5.6, 0), [(3.0, 0), (3.0, 1.4)], "Zinc", sides=16, axis="y")
    kit.lathe((0, 6.6, 0), [(11.2, 0.4), (12.6, 0.0), (12.9, 0.6), (12.5, 1.6), (12.0, 3.4), (10.0, 5.4), (6.0, 6.6), (2.4, 6.9), (0, 7.0)], "Case", sides=36, axis="y")
    kit.lathe((0, 6.6, 0), [(11.2, 0.4), (10.6, 3.0), (6.0, 5.6), (0, 6.0)], "Case", sides=36, axis="y")
    kit.lathe((0, 13.4, 0), [(1.6, 0), (1.6, 0.9), (0.9, 1.3), (0, 1.4)], "Zinc", sides=8, axis="y")
    iron = Iron(kit, ["Zinc", "Case"], 100, 40)
    iron.rod(rounded([(-4, 3, -6), (-4, 3, -40), (-4, -2, -40)], 4, 3), 1.1, "Zinc", 10)
    iron.done()
    sign = bmesh.new()
    layer = sign.loops.layers.uv.new("UVMap")
    f = sign.faces.new([sign.verts.new(p) for p in ((-11, 0.62, -28), (11, 0.62, -28), (11, 0.62, -17), (-11, 0.62, -17))])
    for loop, uv in zip(f.loops, ((0, 0), (1, 0), (1, 1), (0, 1))):
        loop[layer].uv = uv
    kit.sheet(sign, (0, 1, 0), "Sign", uv="keep")
    kit.box((-11.05, 0, -28.05), (11.05, 0.6, -16.95), "Zinc", bevel=0.1)
    done(kit, "Bell of a sprinkler alarm")


def picture_dial():
    """The face of an electric meter behind its glass dome."""
    from PIL import ImageDraw, ImageFont
    n = 512
    im = Image.new("RGB", (n, n), (196, 196, 190))
    d = ImageDraw.Draw(im)
    font = lambda size: ImageFont.truetype("/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf", size)
    d.rectangle([112, 120, 400, 210], fill=(120, 132, 112), outline=(60, 60, 60), width=5)
    d.text((256, 165), "0 4 7 1 3", font=font(64), fill=(28, 34, 28), anchor="mm")
    d.text((256, 92), "KILOWATTHOURS", font=font(30), fill=(40, 40, 40), anchor="mm")
    r = random.Random(5)
    x = 130
    while x < 380:
        w = r.choice((3, 3, 5, 8))
        d.rectangle([x, 330, x + w, 392], fill=(20, 20, 20))
        x += w + r.choice((4, 5, 8))
    d.text((256, 415), "CL200  240V  3W  60HZ", font=font(26), fill=(40, 40, 40), anchor="mm")
    d.text((256, 262), "TYPE D4S", font=font(30), fill=(40, 40, 40), anchor="mm")
    d.rectangle([150, 288, 362, 306], fill=(150, 40, 36))
    return keep("dial", numpy.asarray(im, float) / 255, numpy.zeros((n, n)), 0.5)


@model
def FrontMeters():
    """Four electric meters, a trough and their pipes; stands on the pavement at z = 0."""
    kit = fronts.Kit("FrontMeters", 41)
    own(kit, "Case", "iron", 130, tint=[0.44, 0.45, 0.45], normal_strength=0.2)
    own(kit, "Zinc", "zinc", 100)
    own(kit, "Dial", "dial", 0)
    own(kit, "Rust", "rust", 120)
    r = kit.random
    kit.box((-66, 0, 172), (66, 15, 190), "Case", bevel=0.5, grain="x")
    kit.box((-65.4, 14.6, 172.6), (65.4, 15.8, 189.4), "Case", bevel=0.3, grain="x")
    iron = Iron(kit, ["Case", "Zinc", "Rust"], 130, 41)
    for i, x in enumerate((-48, -16, 16, 48)):
        z = 136 + r.uniform(-0.4, 0.4)
        kit.box((x - 11, 0, z - 20), (x + 11, 10.5, z + 18), "Case", bevel=0.8)
        kit.box((x - 10, 10, z - 19), (x + 10, 11.4, z + 17), "Case", bevel=0.6)
        kit.lathe((x, 11.2, z + 2), [(9.4, 0), (9.4, 1.9), (8.6, 2.4), (8.4, 1.6)], "Zinc", sides=28, axis="y")
        dial = bmesh.new()
        layer = dial.loops.layers.uv.new("UVMap")
        ring = [dial.verts.new((x + 8.3 * math.cos(k * math.pi / 12), 13.2, z + 2 + 8.3 * math.sin(k * math.pi / 12))) for k in range(24)]
        for loop in dial.faces.new(ring).loops:
            loop[layer].uv = (0.5 + (loop.vert.co.x - x) / 17, 0.5 + (loop.vert.co.z - z - 2) / 17)
        kit.sheet(dial, (0, 1, 0), "Dial", uv="keep")
        kit.lathe((x, 13.0, z + 2), [(8.5, 0), (8.4, 4.6), (7.6, 6.4), (5.6, 7.2), (0, 7.4)], "Glass", sides=28, axis="y")
        iron.rod([(x + 3, 6, z + 17), (x + 3, 6, 174)], 2.4, "Zinc", 12)
        iron.run([(x + 3, 6, z + 17.6), (x + 3, 6, z + 19.4)], round_bar(3.3, 6), "Zinc", (1, 0, 0))
        iron.rod(rounded([(x - 4, 6, z - 19), (x - 4, 6, 72 + 8 * (i % 2)), (x - 4, -2, 72 + 8 * (i % 2))], 6, 4), 1.7, "Zinc", 10)
        iron.rivet((x + 7.6, 11.3, z - 16), (0, 1, 0), 0.7, "Rust")
        iron.bar((x - 2, 11.6, z - 17.4), (x + 2, 11.6, z - 17.4), 2.6, 0.5, "Rust", broad=(0, 1, 0))
    iron.rod([(-58, 7.5, 0), (-58, 7.5, 173)], 4.0, "Zinc", 14)
    iron.run([(-58, 7.5, 168), (-58, 7.5, 171.8)], round_bar(5.2, 6), "Zinc", (1, 0, 0))
    iron.run([(-58, 7.5, 0), (-58, 7.5, 34)], round_bar(4.6, 14), "Rust", (1, 0, 0))
    iron.rod(rounded([(56, 7.5, 189), (56, 7.5, 236), (56, -2, 236)], 9, 4), 3.0, "Zinc", 14)
    for z in (62, 104):
        iron.run([(-65, 0.2, z), (-63.2, 0.5, z), (-62.3, 6, z), (-61, 11, z), (-58, 11.9, z), (-55, 11, z), (-53.7, 6, z), (-52.8, 0.5, z), (-51, 0.2, z)], flat_bar(2.6, 0.35, 0.08), "Rust", (0, 1, 0.01))
    iron.done()
    done(kit, "Four electric meters with their pipes")


# ---------------------------------------------------------------- on the roof

PLANKS = [80, 237, 393, 552, 710, 868, 1025, 1181, 1338, 1496, 1653, 1813, 1973]  # borders between the boards of weathered_brown_planks at 2k
HOOPS = [0.022, 0.060, 0.100, 0.143, 0.190, 0.241, 0.298, 0.362, 0.435, 0.518, 0.614, 0.726, 0.855, 0.962]  # of the tank's height, closer below where the water presses


def picture_staves():
    """Eight staves of a water tank from its foot to its rim: grey cedar with black runs under the hoops and a wet foot.
    The boards are cut out of weathered_brown_planks (Poly Haven, CC0)."""
    from scipy.ndimage import zoom
    w, h, n = 1024, 2048, 128
    source = numpy.asarray(Image.open(street.on_disk(street.surface("weathered_brown_planks")["color"])).convert("RGB"), float) / 255
    r = numpy.random.default_rng(91)
    out = numpy.zeros((h, w, 3))
    for k, plank in enumerate(r.permutation(12)[:8]):
        a, b = PLANKS[plank] + 5, PLANKS[plank + 1] - 5
        board = numpy.roll(source[a:b], r.integers(2048), 1).transpose(1, 0, 2)
        board = numpy.concatenate([board, board[::-1]])
        board = numpy.asarray(Image.fromarray((board * 255).astype(numpy.uint8)).resize((n, h), Image.LANCZOS), float) / 255
        out[:, k * n:(k + 1) * n] = board * r.uniform(0.86, 1.12)
    grey = out.mean(2, keepdims=True)
    y = (1 - (numpy.arange(h) + 0.5) / h)[:, None]  # 0 at the foot, 1 at the rim
    out = out * 0.42 + grey * numpy.array([1.02, 1.0, 0.955]) * 0.58
    out = out * (0.86 + 0.30 * y[..., None])  # the sun bleaches it above
    x = numpy.arange(w)[None, :]
    long = noise(2048, 6, 700, 1.0, 92, (1, 14))[:, :w]
    fine = noise(2048, 2, 30, 0.8, 93, (1, 10))[:, :w]
    each = numpy.repeat(r.uniform(-1, 1, 8), n)[None, :]  # every stave drinks differently
    foot = ramp(0.16 + 0.07 * each + 0.05 * long - y, -0.03, 0.10)
    out = mixed(out, out * [0.46, 0.44, 0.42], foot * 0.9)
    runs = ramp(long + 0.35 * fine + 0.35 * each, 0.55, 1.35)
    out = mixed(out, out * [0.45, 0.42, 0.40], runs * 0.8)
    pale = ramp(-long - 0.3 * each, 0.7, 1.5)
    out = mixed(out, out * 1.22, pale * 0.6)
    column = noise(2048, 4, 60, 0.7, 94)[7, :w][None, :]
    for hoop in HOOPS:
        d = hoop - y  # below the hoop
        length = 0.045 + 0.05 * ramp(column + 0.4 * each, -0.6, 1.2)
        stain = numpy.where(d > 0, numpy.exp(-numpy.maximum(d, 0) / length), numpy.exp(-numpy.abs(d) / 0.0035)) * ramp(column + 0.4 * fine, -0.5, 0.9)
        out = mixed(out, out * [0.55, 0.42, 0.33], numpy.clip(stain, 0, 1) * 0.75)
    edge = numpy.minimum(x % n, n - 1 - x % n) / n
    out *= (0.55 + 0.45 * ramp(edge, 0.0, 0.035))[..., None]
    light = out.mean(2)
    height = 5.0 * (light - soft_free(light, 9)) * 4 + 0.25 * fine
    return keep("staves", out, height, 0.80 - 0.18 * foot + 0.05 * fine, quality=82)


def soft_free(x, pixels):
    """Blurs a picture of any size."""
    from scipy.ndimage import gaussian_filter
    return gaussian_filter(x, pixels, mode="wrap")


def picture_tar():
    """Rolled tar paper with grit, laid in three strips of 100 cm along u: black glue at the laps, dried puddles, dust. Covers 300 cm
    and goes on at every side."""
    s = 1024
    wide, mid, fine, grit = noise(s, 120, 900, 1.3, 101), noise(s, 14, 160, 1.2, 102), noise(s, 3, 14, 0.6, 103), noise(s, 1.9, 3.2, 0.0, 104)
    v = (1 - (numpy.arange(s) + 0.5) / s)[:, None] * 3  # strips, from below
    lap = (v + 0.018 * mid) % 1.0
    glue = numpy.maximum(ramp(lap, 0.955, 0.985), ramp(-lap, -0.022, -0.004)) * ramp(noise(s, 8, 120, 1.1, 105), -1.6, 0.2)
    c = numpy.ones((s, s, 3)) * [0.235, 0.232, 0.228]
    strip = numpy.floor(v).astype(int) % 3
    c = c * numpy.array([0.93, 1.06, 1.0])[strip][..., None] * (1 + 0.13 * wide + 0.08 * mid + 0.05 * fine + 0.12 * grit)[..., None]
    dust = ramp(wide + 0.5 * mid, 0.1, 1.2)
    c = mixed(c, [0.40, 0.375, 0.34], dust * 0.42)
    level = noise(s, 90, 420, 1.6, 106) + 0.10 * mid
    pool, rim = ramp(level, 0.62, 0.70), numpy.exp(-((level - 0.62) / 0.035) ** 2)
    c = mixed(c, c * [0.80, 0.78, 0.74] + [0.035, 0.03, 0.022], pool)
    c = mixed(c, [0.44, 0.415, 0.37], rim * 0.40)
    c = mixed(c, [0.085, 0.083, 0.082], glue * 0.85)
    height = 0.55 * grit + 0.5 * fine * 0.6 + 1.3 * soft(mid, 3) + 1.6 * soft(glue, 1.2)
    return keep("tar", c, height, 0.88 - 0.42 * glue - 0.10 * pool + 0.04 * fine)


def picture_silver():
    """The same roof under aluminium paint, as so many in New York: worn through at the laps and where water stands."""
    s = 1024
    tar = picture_tar()
    under = numpy.asarray(Image.open(tar["color"]).convert("RGB"), float) / 255
    wide, mid, fine, brush = noise(s, 120, 900, 1.3, 111), noise(s, 14, 160, 1.2, 112), noise(s, 3, 14, 0.6, 113), noise(s, 3, 60, 0.9, 114, (9, 1))
    v = (1 - (numpy.arange(s) + 0.5) / s)[:, None] * 3
    lap = v % 1.0
    worn = ramp(noise(s, 3, 420, 1.75, 115) + 0.10 * fine + 0.75 * numpy.exp(-numpy.minimum(lap, 1 - lap) / 0.022) + 0.45 * wide, 1.02, 1.22)
    c = numpy.ones((s, s, 3)) * [0.60, 0.61, 0.615] * (1 + 0.08 * wide + 0.05 * mid + 0.05 * brush)[..., None]
    dirt = ramp(-wide + 0.6 * mid, 0.0, 1.3)
    c = mixed(c, [0.40, 0.385, 0.36], dirt * 0.6)
    c = mixed(c, under, worn)
    return keep("silver", c, 0.6 * soft(mid, 3) * 1.6 + 0.5 * brush + 0.4 * fine - 0.8 * soft(worn, 1), 0.52 + 0.30 * worn + 0.12 * dirt, metal=0.35 * (1 - worn) * (1 - 0.6 * dirt))


def i_beam(wide, high, flange=1.4, web=1.0):
    """Section of a steel beam, (across, up)."""
    w, h, t = wide / 2, high / 2, web / 2
    return [(-w, -h), (w, -h), (w, -h + flange), (t, -h + flange), (t, h - flange), (w, h - flange), (w, h), (-w, h), (-w, h - flange), (-t, h - flange), (-t, -h + flange), (-w, -h + flange)]


def circle(radius, z, n, x=0.0, y=0.0, wobble=0.0, seed=0):
    return [(x + radius * math.cos(2 * math.pi * k / n), y + radius * math.sin(2 * math.pi * k / n), z + wobble * math.sin(2 * math.pi * k / n * 2 + seed)) for k in range(n)]


def staves(kit, slot, radius, z0, high, count, taper=0.985, thick=6.0, columns=8):
    """The wooden wall of a tank: each stave a board of its own, one column of the picture."""
    bm, r = bmesh.new(), kit.random
    layer = bm.loops.layers.uv.new("UVMap")
    order = []
    while len(order) < count:
        mix = list(range(columns))
        r.shuffle(mix)
        if order and mix[0] == order[-1]:
            mix.reverse()
        order += mix
    for i in range(count):
        a = 2 * math.pi * i / count
        out, along = V((math.cos(a), math.sin(a), 0)), V((-math.sin(a), math.cos(a), 0))
        half = radius * math.tan(math.pi / count) - 0.12
        push, flip, col = r.uniform(-0.35, 0.35), r.choice((-1, 1)), order[i]
        section = [(-half, -thick), (half, -thick), (half, -0.7), (half - 0.7, 0), (-half + 0.7, 0), (-half, -0.7)]
        rings = []
        for z, k in ((z0 - r.uniform(0, 1.2), 1.0), (z0 + high + r.uniform(-1.4, 0.6), taper)):
            rings.append([bm.verts.new(out * ((radius + push + d) * k) + along * (t * k) + V((0, 0, z))) for t, d in section])
        n = len(section)
        faces = [([rings[0][j], rings[0][(j + 1) % n], rings[1][(j + 1) % n], rings[1][j]], [(section[j][0], 0), (section[(j + 1) % n][0], 0), (section[(j + 1) % n][0], 1), (section[j][0], 1)]) for j in range(n)]
        faces += [(ring, [(t, top + (d / high) * (1 if top == 0 else -1) * -1) for t, d in section]) for ring, top in ((rings[0], 0), (rings[1], 1))]
        for ring, uvs in faces:
            f = bm.faces.new(ring)
            f.smooth = False
            for loop, (t, v) in zip(f.loops, uvs):
                loop[layer].uv = ((col + 0.5 + flip * t / half * 0.47) / columns, min(max(v, 0.001), 0.999))
    return kit.add(bm, slot, uv="keep", smooth=False)


def cone_roof(kit, slot, radius, z, rise, sides, wood, over=14.0, cap="Zinc"):
    """A flat cone of boards: a panel for each side, strips over the seams, a cap."""
    r = kit.random
    for i in range(sides):
        a0, a1 = 2 * math.pi * (i + 0.02) / sides, 2 * math.pi * (i + 0.98) / sides
        lift = r.uniform(0, 0.9)
        big, small = radius + over + r.uniform(-1.0, 1.0), 16.0
        bm = bmesh.new()
        corner = lambda q, a, h: (q * math.cos(a), q * math.sin(a), z + rise * (1 - (q - small) / (radius + over - small)) + lift + h)
        rings = [[bm.verts.new(corner(big, a0, h)), bm.verts.new(corner(big, a1, h)), bm.verts.new(corner(small, a1, h)), bm.verts.new(corner(small, a0, h))] for h in (0, 2.2)]
        for k in range(4):
            bm.faces.new((rings[0][k], rings[0][(k + 1) % 4], rings[1][(k + 1) % 4], rings[1][k]))
        bm.faces.new(rings[0]); bm.faces.new(rings[1])
        kit.add(bm, slot, shift="random", smooth=False)
    iron = Iron(kit, [wood, cap], 150, 7)
    for i in range(sides):
        a = 2 * math.pi * i / sides
        out = V((math.cos(a), math.sin(a), 0))
        iron.bar(out * (radius + over + 1.5) + V((0, 0, z + 3.0)), out * 18 + V((0, 0, z + rise + 3.0)), 7.5, 1.8, wood, broad=(out * 0.4 + V((0, 0, 1))), edge=0.3)
    iron.done()
    kit.lathe((0, 0, z + rise), [(30, -4.6), (30.6, -4.0), (12, 6.5), (9, 8.0), (9, 15), (13, 15.5), (13, 17), (4, 22), (0, 23)], cap, sides=20)


def water_tank(name, seed, radius, high, legs, spread, roof, title, tint=None, roof_sides=16):
    """New York's sign: cedar staves in iron hoops on a steel frame."""
    kit = fronts.Kit(name, seed)
    own(kit, "Stave", "staves", 0, normal_strength=0.9, **({"tint": tint} if tint else {}))
    if roof == "tar":
        kit.use("Roof", "clean_asphalt", tile=210, tint=[0.62, 0.60, 0.58])
    else:
        kit.use("Roof", "weathered_brown_planks", tile=190, tint=[0.62, 0.63, 0.62])
    own(kit, "Steel", "iron", 130, tint=[0.15, 0.115, 0.10], normal_strength=0.6)
    own(kit, "Rust", "rust", 120, tint=[0.85, 0.82, 0.8])
    own(kit, "Zinc", "zinc", 110)
    r = kit.random
    iron = Iron(kit, ["Steel", "Rust", "Zinc", "Roof"], 130, seed)
    beam, cross, wood = 30.0, 18.0, 12.0
    z_main = legs + beam / 2
    z_cross = legs + beam + cross / 2
    z_wood = legs + beam + cross
    z0 = z_wood + wood - 6  # the staves reach a little below the floor
    # Legs with feet, struts, crossed rods with turnbuckles.
    corners = [(-spread, -spread), (spread, -spread), (spread, spread), (-spread, spread)]
    for x, y in corners:
        iron.run([(x, y, 14), (x, y, legs * 0.5), (x, y, legs)], i_beam(18, 18), ["Steel", "Steel"], (0, 1, 0))
        iron.plate((x, y, 13), (0, 0, 1), 34, 34, 2.4, "Rust", up=(0, 1, 0), edge=0.4)
        iron.run([(x, y, -2), (x, y, 6), (x, y, 13)], flat_bar(50, 50, 2), "Roof", (0, 1, 0), scale=[1.12, 1.0, 0.92])
        iron.plate((x, y, legs - 1.6), (0, 0, 1), 26, 26, 1.6, "Steel", up=(0, 1, 0))
        for a in (-12, 12):
            for b in (-12, 12):
                iron.nut((x + a, y + b, 15.4), (0, 0, 1), 1.7, "Rust", 1.6)
    levels = [legs * 0.5] if legs > 200 else []
    for (ax, ay), (bx, by) in zip(corners, corners[1:] + corners[:1]):
        d = V((bx - ax, by - ay, 0)).normalized()
        out = V((d.y, -d.x, 0))
        for z in levels:
            iron.run([V((ax, ay, z)) + d * 9 + out * 3, V((bx, by, z)) - d * 9 + out * 3], angle_iron(9, 0.9), "Steel", (0, 0, 1))
        for base, top in ([(20, legs * 0.5 - 4), (legs * 0.5 + 6, legs - 6)] if levels else [(20, legs - 6)]):
            for m, (p, q) in enumerate((((ax, ay, base), (bx, by, top)), ((bx, by, base), (ax, ay, top)))):
                p, q = V(p) + out * (6.5 + 2.6 * m), V(q) + out * (6.5 + 2.6 * m)
                e = (q - p).normalized()
                iron.rod([p + e * 8, q - e * 8], 1.1, "Rust" if r.random() < 0.4 else "Steel", 6)
                c = p.lerp(q, 0.36)
                iron.run([c - e * 11, c - e * 9, c + e * 9, c + e * 11], round_bar(1.0, 6), "Rust", out, scale=[1.4, 2.4, 2.4, 1.4])
                for end, s in ((p, 1), (q, -1)):
                    iron.plate(end + e * s * 9 - out * 1.0, out, 13, 13, 1.0, "Steel", up=e)
    # Beams under the tank, then timbers, then the floor.
    for y in (-spread, spread):
        iron.run([(-radius - 6, y, z_main), (0, y, z_main - 0.4), (radius + 6, y, z_main)], i_beam(16, beam, 1.7, 1.1), ["Steel", "Steel"], (0, 0, 1))
        for x in (-spread, spread):
            iron.plate((x, y - 7.4, z_main), (0, -1, 0), 14, beam - 5, 0.9, "Rust")
            iron.plate((x, y + 7.4, z_main), (0, 1, 0), 14, beam - 5, 0.9, "Rust")
    n = 7
    for i in range(n):
        x = (i / (n - 1) - 0.5) * 2 * (radius - 24)
        half = math.sqrt(max((radius + 4) ** 2 - x * x, 900))
        iron.run([(x, -half, z_cross), (x, half, z_cross)], i_beam(10, cross, 1.2, 0.8), "Rust" if r.random() < 0.3 else "Steel", (0, 0, 1))
    n = 9
    for i in range(n):
        y = (i / (n - 1) - 0.5) * 2 * (radius - 14)
        half = math.sqrt(max((radius - 7) ** 2 - y * y, 900))
        kit.box((-half, y - 5, z_wood), (half, y + 5, z_wood + wood), "Roof" if roof != "tar" else "Stave", bevel=0.6, grain="x", shift="random")
    kit.lathe((0, 0, z_wood + wood), [(0, 0), (radius - 5, 0), (radius - 5, 5), (0, 5)], "Roof", sides=40)
    count = round(2 * math.pi * radius / 14.4)
    staves(kit, "Stave", radius, z0, high, count)
    for k, t in enumerate(HOOPS):
        z = z0 + high * t
        at = (radius + 0.75) * (1 - 0.015 * t)
        ring = [(at * math.cos(a), at * math.sin(a), z + 0.5 * math.sin(2 * a + k) + 0.25 * math.sin(5 * a + 2 * k)) for a in (2 * math.pi * (j + 0.5) / count for j in range(count))]
        iron.run(ring, round_bar(0.95, 6), "Rust" if k % 3 else "Steel", (0, 0, 1), closed=True)
        for m in range(2):  # the shoes that draw the hoop tight
            a = 0.7 + 2.4 * k + m * math.pi + r.uniform(-0.2, 0.2)
            c, d = V((math.cos(a), math.sin(a), 0)) * (at + 1.4) + V((0, 0, z)), V((-math.sin(a), math.cos(a), 0))
            iron.run([c - d * 5, c - d * 2, c + d * 2, c + d * 5], flat_bar(5.4, 3.6, 0.8), "Rust", (0, 0, 1) if False else V((math.cos(a), math.sin(a), 0)), scale=[0.7, 1, 1, 0.7])
            for s in (-1, 1):
                iron.rod([c + d * s * 4 + V((0, 0, s * 1.6)), c + d * s * 12 + V((0, 0, s * 1.6))], 0.95, "Rust", 6)
                iron.run([c + d * s * 6 + V((0, 0, s * 1.6)), c + d * s * 8 + V((0, 0, s * 1.6))], round_bar(1.9, 6), "Rust", (0, 0, 1))
    top = z0 + high
    cone_roof(kit, "Roof", radius * 0.985, top - 3.5, radius * 0.50, roof_sides, "Roof" if roof != "tar" else "Stave")
    # A hatch in the roof, beside the ladder.
    slope = math.atan2(radius * 0.50, radius)
    y_hatch = radius * 0.60
    z_hatch = top - 3.5 + radius * 0.50 * (1 - (y_hatch - 16) / (radius + 14 - 16))
    kit.box((-28, y_hatch - 28, z_hatch - 14), (28, y_hatch + 28, z_hatch + 9), "Roof", bevel=1.0, turn=("x", -math.degrees(slope), (0, y_hatch, z_hatch)), grain="y")
    kit.box((-30, y_hatch - 30, z_hatch + 7), (30, y_hatch + 30, z_hatch + 11.5), "Zinc", bevel=0.8, turn=("x", -math.degrees(slope), (0, y_hatch, z_hatch)), grain="y")
    # The ladder on the side of the street.
    y = radius + 17
    way = 44.0
    for s in (-1, 1):
        iron.run([(s * way / 2, y, 1), (s * way / 2, y, legs), (s * way / 2, y, top - 60), (s * way / 2, y, top + 34), (s * way / 2, y - 16, top + 48), (s * way / 2, y - 44, top + 44), (s * way / 2, y - 60, top + 16)], flat_bar(5.0, 1.1, 0.2), ["Steel", "Steel", "Rust", "Steel", "Steel", "Steel"], (1, 0, 0))
        zs = [z0 + high * t for t in (0.08, 0.36, 0.66, 0.93)] + [legs - 12]
        for z in zs:
            back = radius - 1 if z > legs else spread + 8
            iron.bar((s * (way / 2 + 1), back - 4, z), (s * (way / 2 + 1), y + 2, z), 4.0, 0.8, "Steel", broad=(1, 0, 0), rust=0.3)
    z = 30.0
    while z < top + 20:
        iron.rod([(-way / 2 - 0.8, y, z), (way / 2 + 0.8, y, z)], 1.0, "Rust" if r.random() < 0.35 else "Steel", 6)
        z += 30.5
    # The riser in its tin box, pipes with a valve, the overflow.
    side = 25.0
    levels = [0, 4, legs * 0.33, legs * 0.66, z_wood + 2]
    iron.run([(0, 0, z) for z in levels], flat_bar(2 * side, 2 * side, 1.2), "Zinc", (0, 1, 0))
    for z in levels[1:-1]:
        iron.run([(0, 0, z - 1.4), (0, 0, z + 1.4)], flat_bar(2 * side + 1.4, 2 * side + 1.4, 0.8), "Zinc", (0, 1, 0))
    iron.run([(0, 0, -1), (0, 0, 7)], flat_bar(2 * side + 12, 2 * side + 12, 2), "Roof", (0, 1, 0), scale=[1.15, 0.94])
    for x, yy, radius_, run_ in ((46, 26, 5.6, 150), (52, -34, 4.0, 120)):
        iron.rod(rounded([(x, yy, z_wood + wood), (x, yy, 22), (x + run_, yy, 22), (x + run_, yy, -4)], 14, 5), radius_, "Zinc" if radius_ < 5 else "Steel", 12, broad=(0, 1, 0))
        for t in (0.35, 0.8):
            iron.run([(x + run_ * t, yy, 0), (x + run_ * t, yy, 17.5)], flat_bar(9, 12, 0.6), "Stave" if False else "Roof", (0, 1, 0))
        iron.run([(x + run_ * 0.55 - 6, yy, 22), (x + run_ * 0.55 - 5, yy, 22), (x + run_ * 0.55 + 5, yy, 22), (x + run_ * 0.55 + 6, yy, 22)], round_bar(1, 12), "Rust", (0, 0, 1), scale=[radius_ + 3.4, radius_ + 3.6, radius_ + 3.6, radius_ + 3.4])
        iron.rod([(x + run_ * 0.55, yy, 22), (x + run_ * 0.55, yy, 42)], 1.2, "Rust", 8)
        iron.run([(x + run_ * 0.55 + 9 * math.cos(k * math.pi / 8), yy + 9 * math.sin(k * math.pi / 8), 40) for k in range(16)], round_bar(1.0, 6), "Rust", (0, 0, 1), closed=True)
        iron.bar((x + run_ * 0.55 - 9, yy, 40), (x + run_ * 0.55 + 9, yy, 40), 1.6, 0.8, "Rust")
    a = -0.55
    c = V((math.cos(a), math.sin(a), 0))
    iron.rod(rounded([c * (radius - 5) + V((0, 0, top - 22)), c * (radius + 14) + V((0, 0, top - 22)), c * (radius + 14) + V((0, 0, top - 95))], 9, 4), 4.4, "Zinc", 12, broad=(-c.y, c.x, 0))
    b = V((math.cos(2.6), math.sin(2.6), 0))
    iron.rod([b * (radius + 2.4) + V((0, 0, top - 6)), b * (radius + 3.2) + V((0, 0, z0 + high * 0.5)), b * (radius + 3) + V((0, 0, z0 - 4)), b * (radius - 20) + V((0, 0, legs + 10))], 1.4, "Zinc", 8, broad=(-b.y, b.x, 0))
    iron.done()
    done(kit, title, max_texture=2048, lods=[1.0, 0.4, 0.15])


@model
def FrontWaterTank():
    water_tank("FrontWaterTank", 51, 180.0, 366.0, 300.0, 120.0, "tar", "Wooden water tank on a steel frame")


@model
def FrontWaterTankLow():
    water_tank("FrontWaterTankLow", 52, 150.0, 300.0, 96.0, 102.0, "wood", "Lower wooden water tank", tint=[1.10, 0.93, 0.76], roof_sides=12)


def blob(x, y, wide, deep, r, points=22, rough=0.10):
    """A patch with an uneven edge, seen from above."""
    out = []
    for k in range(points):
        a = 2 * math.pi * k / points
        c, s_ = math.cos(a), math.sin(a)
        k_ = max(abs(c), abs(s_)) ** 0.75  # between a circle and a square
        out.append((x + wide / 2 * c / k_ * (1 + r.uniform(-rough, rough)), y + deep / 2 * s_ / k_ * (1 + r.uniform(-rough, rough))))
    return out


def deck(kit, slot, waves=0.9, seed=1):
    """A tile of 300 x 300 in three strips along x; each lies half a centimetre over the next. Flat at its borders."""
    r = random.Random(seed)
    lumps = [(r.uniform(-110, 110), r.uniform(-110, 110), r.uniform(25, 60), r.uniform(-1, 1) * waves) for _ in range(7)]
    bm = bmesh.new()
    for strip in range(3):
        y0 = -150 + 100 * strip + 50 if False else -150 + 100 * strip
        # The laps lie at y = -100, 0 and 100 like those of the picture; the first strip is cut in two by the tile's border.
        for a, b, top in (((-150, -100, 0.25),) if strip == 0 else ((-100, 0, 0.5),) if strip == 1 else ((0, 100, 0.5), (100, 150, 0.5))):
            n, m = 14, max(2, round((b - a) / 20))
            grid = []
            for j in range(m + 1):
                y = a + (b - a) * j / m
                row = []
                for i in range(n + 1):
                    x = -150 + 300 * i / n
                    fade = max(0.0, 1 - abs(x) / 150) ** 0.5 * max(0.0, 1 - abs(y) / 150) ** 0.5
                    z = sum(h * math.exp(-((x - cx) ** 2 + (y - cy) ** 2) / (2 * w * w)) for cx, cy, w, h in lumps) * fade
                    fall = top * (1 - (y - math.floor(y / 100 + (1e-6 if j < m else -1e-6)) * 100) / 100)
                    row.append(bm.verts.new((x, y, z + fall)))
                grid.append(row)
            for p, q in zip(grid, grid[1:]):
                for i in range(n):
                    bm.faces.new((p[i], p[i + 1], q[i + 1], q[i]))
            if a > -150:  # the edge of the strip above
                low = [bm.verts.new((v.co.x, v.co.y, v.co.z - top - 0.05)) for v in grid[0]]
                for i in range(n):
                    bm.faces.new((low[i], low[i + 1], grid[0][i + 1], grid[0][i]))
    bm.normal_update()
    for f in bm.faces:
        if f.normal.z < -1e-3 or abs(f.normal.z) < 1e-2 and f.normal.y > 0:
            f.normal_flip()
    return street._add_open(kit, bm, slot, smooth=True)


def deck_patches(kit, iron, r, places):
    """Mended spots: a smear of black tar, on it a piece of new paper."""
    for x, y, wide, deep, paper in places:
        iron.outline(blob(x, y, wide + 16, deep + 16, r, 26, 0.12), -0.5, 0.95, "Smear", "z")
        if paper:
            w, d, t = wide / 2, deep / 2, math.radians(r.uniform(-7, 7))
            turn = lambda p: (x + p[0] * math.cos(t) - p[1] * math.sin(t), y + p[0] * math.sin(t) + p[1] * math.cos(t))
            iron.outline([turn(p) for p in ((-w, -d), (w * 0.1, -d * 1.03), (w, -d), (w * 1.02, d * 0.2), (w, d), (-w * 0.2, d * 0.98), (-w, d))], -0.4, 1.45, "Patch", "z", 0.25)


def deck_model(name, seed, surface, patches=(), drain=None, title="Roof of tar paper, 300 x 300"):
    kit = fronts.Kit(name, seed)
    own(kit, "Deck", surface, 300)
    deck(kit, "Deck", seed=seed)
    if patches or drain:
        kit.plain("Smear", "#1b1a1a", 0.42)
        kit.use("Patch", "clean_asphalt", tile=210, tint=[0.55, 0.54, 0.53] if surface == "tar" else [0.8, 0.79, 0.78])
        own(kit, "Rust", "rust", 120)
        iron = Iron(kit, ["Smear", "Patch", "Rust"], 210, seed)
        deck_patches(kit, iron, kit.random, patches)
        if drain:
            x, y = drain
            iron.outline(blob(x, y, 78, 74, kit.random, 26, 0.08), -0.6, 0.85, "Smear", "z")
            iron.run(circle(16, 1.2, 24, x, y), flat_bar(5.0, 1.6, 0.4), "Rust", (0, 0, 1), closed=True)
            for k in range(12):
                a = k * math.pi / 6
                iron.run([(x + 13.5 * math.cos(a), y + 13.5 * math.sin(a), 1.2), (x + 11.5 * math.cos(a), y + 11.5 * math.sin(a), 8.5), (x + 5 * math.cos(a), y + 5 * math.sin(a), 13), (x, y, 13.8)], flat_bar(1.4, 1.0, 0.2), "Rust", (0, 0, 1) if False else (math.cos(a), math.sin(a), 0.3))
        iron.done()
    done(kit, title, lods=[1.0])


@model
def FrontRoofDeck():
    deck_model("FrontRoofDeck", 61, "tar")


@model
def FrontRoofDeckPatched():
    deck_model("FrontRoofDeckPatched", 62, "tar", [(-62, 38, 92, 58, True), (58, -72, 46, 70, True), (84, 92, 34, 28, False)], title="Roof of tar paper with mended spots, 300 x 300")


@model
def FrontRoofDeckDrain():
    deck_model("FrontRoofDeckDrain", 63, "tar", [(-88, -84, 60, 44, True), (-20, 104, 74, 22, False)], (52, 18), title="Roof of tar paper with a drain, 300 x 300")


@model
def FrontRoofDeckSilver():
    deck_model("FrontRoofDeckSilver", 61, "silver", title="Silver painted roof, 300 x 300")


@model
def FrontRoofDeckSilverPatched():
    deck_model("FrontRoofDeckSilverPatched", 64, "silver", [(42, 56, 104, 62, True), (-84, -70, 40, 46, False), (66, -96, 58, 40, True)], title="Silver painted roof with mended spots, 300 x 300")


def coping_clay(kit, z, length):
    """Glazed clay, humped so that the rain runs off, each piece with a collar over the next."""
    n = 5
    for i in range(n):
        x0, x1 = -length / 2 + length * i / n, -length / 2 + length * (i + 1) / n
        r = kit.random
        dz, dy = r.uniform(-0.35, 0.35), r.uniform(-0.4, 0.4)
        shape = lambda k, up: [(-15 - 20.5 * k + dy, z - 1.5 + dz), (-15 - 20.5 * k + dy, z + 3.6 * k + up + dz), (-15 - 12 * k + dy, z + 6.6 * k + up + dz), (-15 + dy, z + 9.2 * k + up + dz), (-15 + 12 * k + dy, z + 6.6 * k + up + dz), (-15 + 20.5 * k + dy, z + 3.6 * k + up + dz), (-15 + 20.5 * k + dy, z - 1.5 + dz)]
        kit.profile(shape(1.0, 0), x0 + 0.15, x1 - 0.15, "Coping", axis="x", bevel=0.7, segments=2, grain="x", shift="random")
        kit.profile(shape(1.07, 0.7), x0 + 0.05, x0 + 7.5, "Coping", axis="x", bevel=0.6, segments=2, grain="x", shift="random")


def coping_stone(kit, z, length):
    n = 3
    for i in range(n):
        x0, x1 = -length / 2 + length * i / n, -length / 2 + length * (i + 1) / n
        dz, dy = kit.random.uniform(-0.3, 0.3), kit.random.uniform(-0.5, 0.5)
        kit.profile([(-36 + dy, z + dz), (-36 + dy, z + 6.5 + dz), (5.5 + dy, z + 8.6 + dz), (5.5 + dy, z + dz)], x0 + 0.35, x1 - 0.35, "Coping", axis="x", bevel=0.7, segments=2, grain="x", shift="random")


def flashing(kit, length, high, seed, y=-30.0, way=-1):
    """Black paper glued up the foot of a wall: a bevel in the corner, an uneven upper edge under a tin strip."""
    r = random.Random(seed)
    n = 16
    tops = [high + r.uniform(-1.5, 1.5) for _ in range(n + 1)]
    tops[0] = tops[-1] = high
    bm = bmesh.new()
    ends = {}
    rows = []
    for i in range(n + 1):
        x = -length / 2 + length * i / n
        swell = r.uniform(0, 0.5) if 0 < i < n else 0.2
        rows.append([bm.verts.new(p) for p in ((x, y + way * 13, 0.1), (x, y + way * 9, 2.0), (x, y + way * (2.2 + swell), 11), (x, y + way * (1.0 + swell), tops[i] * 0.6), (x, y + way * 0.8, tops[i]), (x, y - way * 0.5, tops[i] + 0.3))])
    for a, b in zip(rows, rows[1:]):
        for k in range(len(a) - 1):
            bm.faces.new((a[k], a[k + 1], b[k + 1], b[k]))
    kit.sheet(bm, (0, way, 0.4), "Tar")
    return tops


def parapet(name, seed, coping, title, slot_brick="medieval_red_brick"):
    kit = fronts.Kit(name, seed)
    kit.brick("Brick", slot_brick, tint=[0.86, 0.82, 0.80])
    kit.use("Tar", "clean_asphalt", tile=210, tint=[0.42, 0.41, 0.41], roughness=0.8)
    if coping == "clay":
        own(kit, "Coping", "iron", 90, tint=[0.50, 0.27, 0.17], normal_strength=0.4, roughness=0.85)
    else:
        kit.use("Coping", "concrete_wall_003", tile=240, tint=[0.62, 0.64, 0.66])
    own(kit, "Zinc", "zinc", 110)
    length, high = 15 * fronts.BRICK, 15 * fronts.ROW
    half = length / 2
    kit.quad([(-half, 0, 0), (half, 0, 0), (half, 0, high), (-half, 0, high)], (0, 1, 0), "Brick")
    kit.quad([(-half, -30, 0), (half, -30, 0), (half, -30, high), (-half, -30, high)], (0, -1, 0), "Brick")
    kit.quad([(-half, 0, high), (half, 0, high), (half, -30, high), (-half, -30, high)], (0, 0, 1), "Brick")
    for x, way in ((-half, -1), (half, 1)):
        kit.quad([(x, 0, 0), (x, -30, 0), (x, -30, high), (x, 0, high)], (way, 0, 0), "Brick")
    (coping_clay if coping == "clay" else coping_stone)(kit, high, length)
    flashing(kit, length, 44.0, seed)
    iron = Iron(kit, ["Zinc"], 110, seed)
    iron.bar((-half, -30.9, 43.4), (half, -30.9, 43.4), 3.2, 0.5, "Zinc", broad=(0, 1, 0), parts=6, bow=0.35)
    for i in range(8):
        iron.rivet((-half + length * (i + 0.5) / 8, -31.2, 43.4), (0, -1, 0), 0.7, "Zinc")
    iron.done()
    done(kit, title, lods=[1.0, 0.4])


@model
def FrontParapetSide():
    parapet("FrontParapetSide", 65, "clay", "Parapet of brick with clay coping")


@model
def FrontParapetSideStone():
    parapet("FrontParapetSideStone", 66, "stone", "Parapet of brick with stone coping")


@model
def FrontRoofBulkhead():
    """The house over the stairs: the door looks to the street (y), its roof falls with the stairs."""
    kit = fronts.Kit("FrontRoofBulkhead", 67)
    kit.brick("Brick", "medieval_red_brick", tint=[0.84, 0.80, 0.78])
    kit.use("Tar", "clean_asphalt", tile=210, tint=[0.45, 0.44, 0.44], roughness=0.85)
    own(kit, "Door", "iron", 230, tint=[0.15, 0.17, 0.165], normal_strength=0.35)
    own(kit, "Zinc", "zinc", 110)
    kit.plain("Glow", "#ffe6c0", 0.35, glow=LAMPLIGHT)
    w, back, front = 130.0, -180.0, 180.0
    top, low, knee = 40 * fronts.ROW, 18 * fronts.ROW, 62.0
    door = (-47, 20.32, 47, 20.32 + 209)
    kit.wall(-w, 0, w, top, [door], "Brick", depth=16, y=front)
    side = [(front, 0), (front, top), (knee, top), (back, low), (back, 0)]
    for x, way in ((-w, -1), (w, 1)):
        kit.quad([(x, y, z) for y, z in side], (way, 0, 0), "Brick")
    kit.quad([(-w, back, 0), (w, back, 0), (w, back, low), (-w, back, low)], (0, -1, 0), "Brick")
    # Its roof: boards under tar paper with a tin edge all around.
    over = 9.0
    slope = (top - low) / (knee - back)
    for a, b, za, zb in ((knee, front + over, top, top), (back - over, knee, low - slope * over, top)):
        kit.profile([(a, za - 0.5), (b, zb - 0.5), (b, zb + 6.0), (a, za + 6.0)], -w - over, w + over, "Tar", axis="x", bevel=0.5)
        for x in (-w - over, w + over):
            kit.profile([(a, za - 5.0), (b, zb - 5.0), (b, zb + 7.0), (a, za + 7.0)], x - 0.5, x + 0.5, "Zinc", axis="x", bevel=0.2, grain="y")
    kit.box((-w - over - 0.4, front + over - 0.4, top - 5), (w + over + 0.4, front + over + 0.6, top + 7), "Zinc", bevel=0.2, grain="x")
    kit.box((-w - over - 0.4, back - over - 0.6, low - slope * over - 5), (w + over + 0.4, back - over + 0.4, low - slope * over + 7), "Zinc", bevel=0.2, grain="x")
    # Black paper up the foot of the walls.
    iron = Iron(kit, ["Zinc", "Door", "Tar"], 120, 67)
    r = kit.random
    def skirt(p, q, out, high, corners=(1, 1)):
        p, q, out = V(p), V(q), V(out)
        along = (q - p).normalized()
        bm, rows, n = bmesh.new(), [], 12
        for i in range(n + 1):
            c = p.lerp(q, i / n)
            h = high + (r.uniform(-2.0, 2.0) if 0 < i < n else 0)
            wide = -corners[0] if i == 0 else corners[1] if i == n else 0  # mitred where two walls meet
            rows.append([bm.verts.new(c + out * o + along * (wide * max(o, 0)) + V((0, 0, z))) for o, z in ((12, 0.1), (8, 2.2), (2.0, 11), (0.9, h * 0.6), (0.7, h), (-0.4, h + 0.3))])
        for a, b in zip(rows, rows[1:]):
            for k in range(5):
                bm.faces.new((a[k], a[k + 1], b[k + 1], b[k]))
        kit.sheet(bm, tuple(out + V((0, 0, 0.4))), "Tar")
        iron.bar(p + out * 1.0 + V((0, 0, high - 0.6)), q + out * 1.0 + V((0, 0, high - 0.6)), 3.0, 0.5, "Zinc", broad=out, parts=4, bow=0.3)
    skirt((-w, front, 0), (door[0] - 6, front, 0), (0, 1, 0), 34, (1, 0))
    skirt((door[2] + 6, front, 0), (w, front, 0), (0, 1, 0), 34, (0, 1))
    skirt((-w, back, 0), (w, back, 0), (0, -1, 0), 34)
    skirt((-w, back, 0), (-w, front, 0), (-1, 0, 0), 34)
    skirt((w, back, 0), (w, front, 0), (1, 0, 0), 34)
    # Sill, frame, the steel door with its plates, hinges and pull.
    kit.box((door[0] - 6, front - 22, 0), (door[2] + 6, front + 9, 17.5), "Tar", bevel=1.0)
    kit.box((door[0] - 7, front - 20, 17), (door[2] + 7, front + 11, 20.6), "Zinc", bevel=0.8, grain="x")
    kit.frame(door[0], door[1], door[2], door[3], front - 15, front - 3, 5.5, "Door", bevel=0.6, bottom=0)
    x0, x1, z0, z1, y = door[0] + 5.8, door[2] - 5.8, door[1] + 0.8, door[3] - 5.8, front - 6.5
    kit.box((x0, y - 4.5, z0), (x1, y, z1), "Door", bevel=0.35)
    kit.box((x0 + 1, y - 1, z0 + 1), (x1 - 1, y + 0.35, z0 + 26), "Zinc", bevel=0.12, grain="x")
    kit.panel(x0 + 9, z0 + 40, x1 - 9, z0 + 96, y, "Door", depth=0.8, edge=1.4)
    kit.panel(x0 + 9, z0 + 106, x1 - 9, z1 - 12, y, "Door", depth=0.8, edge=1.4)
    for z in (z0 + 22, z0 + 100, z1 - 24):
        iron.rod([(x0 - 0.6, y + 0.9, z - 6), (x0 - 0.6, y + 0.9, z + 6)], 1.1, "Zinc", 8)
    iron.plate((x1 - 8, y, z0 + 98), (0, 1, 0), 6, 22, 0.5, "Zinc")
    iron.rod(rounded([(x1 - 8, y + 0.3, z0 + 91), (x1 - 8, y + 5, z0 + 91), (x1 - 8, y + 5, z0 + 105), (x1 - 8, y + 0.3, z0 + 105)], 2.5, 3), 0.9, "Zinc", 8)
    iron.rivet((x1 - 8, y + 0.4, z0 + 116), (0, 1, 0), 1.8, "Zinc", 1.0, 10)
    # A lamp in a cage over the door, its pipe along the wall.
    lz = door[3] + 24
    iron.run([(0, front, lz), (0, front + 3, lz)], round_bar(7.5, 16), "Zinc", (0, 0, 1))
    iron.rod(rounded([(0, front + 2, lz), (0, front + 14, lz), (0, front + 14, lz - 9)], 5, 4), 1.4, "Zinc", 10)
    iron.run([(0, front + 14, lz - 6), (0, front + 14, lz - 8), (0, front + 14, lz - 12)], round_bar(1, 14), "Zinc", (0, 1, 0), scale=[2.5, 5.2, 5.2])
    kit.lathe((0, front + 14, lz - 12), [(4.2, 0.2), (4.6, -4), (4.4, -10), (3.0, -14), (0, -15.4)], "Glow", sides=16)
    for k in range(6):
        a = k * math.pi / 3
        c, d = math.cos(a), math.sin(a)
        iron.rod([(5.4 * c, front + 14 + 5.4 * d, lz - 11.5), (5.6 * c, front + 14 + 5.6 * d, lz - 22), (3.4 * c, front + 14 + 3.4 * d, lz - 28), (0, front + 14, lz - 29.5)], 0.28, "Zinc", 5)
    for z in (lz - 16, lz - 22):
        iron.run(circle(5.6, z, 16, 0, front + 14), round_bar(0.28, 5), "Zinc", (0, 0, 1), closed=True)
    iron.rod(rounded([(7, front + 1.3, lz), (84, front + 1.3, lz), (84, front + 1.3, 30), (84, front + 20, 6), (84, front + 40, 1.4)], 7, 4), 1.1, "Zinc", 8)
    for z in (60, 130, 200):
        iron.plate((84, front + 0.4, z), (0, 1, 0), 6, 2.0, 2.0, "Zinc")
    iron.rod([(-70, 20, top - 2), (-70, 20, top + 46)], 5.0, "Zinc", 14)  # an air pipe with its collar
    iron.run([(-70, 20, top + 5), (-70, 20, top + 8), (-70, 20, top + 20)], round_bar(1, 14), "Tar", (0, 1, 0), scale=[13, 8.5, 5.7])
    iron.done()
    done(kit, "House over the stairs on a roof", lods=[1.0, 0.45, 0.2])


def fan_guard(iron, x, y, z, radius, slot, rings=6, spokes=8, rise=3.0, thin=0.22):
    """The wire guard over a fan."""
    for k in range(1, rings + 1):
        q = radius * k / rings
        iron.run(circle(q, z + rise * (1 - (k / rings) ** 2), max(12, round(q * 0.7)), x, y), round_bar(thin, 4), slot, (0, 0, 1), closed=True)
    for k in range(spokes):
        a = 2 * math.pi * k / spokes
        iron.run([(x + radius * t * math.cos(a), y + radius * t * math.sin(a), z + 0.3 + rise * (1 - t * t)) for t in (0.05, 0.4, 0.75, 1.0)], round_bar(thin * 1.3, 4), slot, (0, 0, 1) if False else (-math.sin(a), math.cos(a), 0))


def fan_blades(iron, x, y, z, radius, slot, count=4):
    for k in range(count):
        a = 2 * math.pi * k / count + 0.3
        c, d = V((math.cos(a), math.sin(a), 0)), V((-math.sin(a), math.cos(a), 0))
        iron.run([V((x, y, z)) + c * 5, V((x, y, z)) + c * radius * 0.55 + d * 2, V((x, y, z)) + c * radius * 0.93 + d * 5], flat_bar(radius * 0.5, 0.5, 0.1), slot, (V((0, 0, 1)) + d * 0.55).normalized(), scale=[0.55, 0.9, 1.0])
    iron.run([(x, y, z - 5), (x, y, z + 3), (x, y, z + 4)], round_bar(1.0, 12), slot, (0, 1, 0), scale=[7, 7, 5])


def condenser(kit, iron, x, y, z, wide, deep, high, turn=0.0):
    """An air unit with a fan on its top: corner posts, coils behind bars, a lid with a round opening."""
    hw, hd = wide / 2, deep / 2
    kit.box((x - hw + 2, y - hd + 2, z), (x + hw - 2, y + hd - 2, z + 6), "Case", bevel=0.6)
    for sx in (-1, 1):
        for sy in (-1, 1):
            iron.run([(x + sx * (hw - 3), y + sy * (hd - 3), z + 5), (x + sx * (hw - 3), y + sy * (hd - 3), z + high - 5)], flat_bar(6.4, 6.4, 1.2), "Case", (0, 1, 0))
    kit.quad([(x - hw + 5, y + hd - 4, z + 5), (x + hw - 5, y + hd - 4, z + 5), (x + hw - 5, y + hd - 4, z + high - 5), (x - hw + 5, y + hd - 4, z + high - 5)], (0, 1, 0), "Fins")
    kit.quad([(x - hw + 5, y - hd + 4, z + 5), (x + hw - 5, y - hd + 4, z + 5), (x + hw - 5, y - hd + 4, z + high - 5), (x - hw + 5, y - hd + 4, z + high - 5)], (0, -1, 0), "Fins")
    kit.quad([(x - hw + 4, y - hd + 5, z + 5), (x - hw + 4, y + hd - 5, z + 5), (x - hw + 4, y + hd - 5, z + high - 5), (x - hw + 4, y - hd + 5, z + high - 5)], (-1, 0, 0), "Fins")
    kit.box((x + hw - 5, y - hd + 5, z + 5), (x + hw - 0.8, y + hd - 5, z + high - 5), "Case", bevel=0.5)  # the side with the switches
    kit.box((x + hw - 1, y - hd * 0.5, z + high * 0.45), (x + hw + 0.3, y + hd * 0.62, z + high * 0.86), "Case", bevel=0.4)
    n = max(5, round((high - 12) / 7))
    for i in range(n):
        h = z + 8 + (high - 16) * i / (n - 1)
        for s_ in (-1, 1):
            iron.bar((x - hw + 5, y + s_ * (hd - 1.4), h), (x + hw - 5, y + s_ * (hd - 1.4), h), 1.1, 0.35, "Case", broad=(0, s_ * 0.5, 1), bow=0.15, parts=2)
        iron.bar((x - hw + 1.4, y - hd + 5, h), (x - hw + 1.4, y + hd - 5, h), 1.1, 0.35, "Case", broad=(-0.5, 0, 1), bow=0.15, parts=2)
    # Lid with a hole: a ring between the square and the circle.
    radius, bm = min(hw, hd) - 7, bmesh.new()
    m = 48
    lid = []
    for r_, h, square in ((radius, -3, False), (radius, 0.6, False), (radius + 1.6, 1.2, False), (1.0, 0.6, True), (1.04, 0.0, True), (1.04, -5.0, True), (1.0, -5.2, True)):
        ring = []
        for k in range(m):
            a = 2 * math.pi * (k + 0.5) / m
            c, d = math.cos(a), math.sin(a)
            if square:
                t = 1 / max(abs(c), abs(d))
                ring.append(bm.verts.new((x + c * t * hw * r_, y + d * t * hd * r_, z + high + h)))
            else:
                ring.append(bm.verts.new((x + c * r_, y + d * r_, z + high + h)))
        lid.append(ring)
    for a, b in zip(lid, lid[1:]):
        for k in range(m):
            bm.faces.new((a[k], a[(k + 1) % m], b[(k + 1) % m], b[k]))
    kit.add(bm, "Case", shift="random")
    kit.quad([(x - hw + 6, y - hd + 6, z + high - 16), (x + hw - 6, y - hd + 6, z + high - 16), (x + hw - 6, y + hd - 6, z + high - 16), (x - hw + 6, y + hd - 6, z + high - 16)], (0, 0, 1), "Dark")
    fan_blades(iron, x, y, z + high - 8, radius, "Dark")
    fan_guard(iron, x, y, z + high + 0.6, radius + 0.8, "Zinc", rings=8, spokes=8)


def lagged(kit, iron, points, radius, slot="Dark"):
    """A pipe in black foam."""
    iron.rod(rounded(points, 9, 4), radius, slot, 8, broad=(0.2, 0.9, 0.3))


def air_kit(name, seed):
    kit = fronts.Kit(name, seed)
    own(kit, "Case", "iron", 170, tinted=True, tint=[0.80, 0.79, 0.73], normal_strength=0.2)
    own(kit, "Fins", "fins", 24)
    own(kit, "Zinc", "zinc", 110)
    own(kit, "Rust", "rust", 120)
    kit.plain("Dark", "#131313", 0.7)
    return kit, Iron(kit, ["Case", "Zinc", "Rust", "Dark"], 150, seed)


@model
def FrontRoofHvac():
    """Two air units on steel feet with their pipes and switch boxes."""
    kit, iron = air_kit("FrontRoofHvac", 71)
    r = kit.random
    for i, (x, high, y) in enumerate(((-66, 98, 0), (62, 84, 6))):
        for yy in (-32, 32):
            iron.run([(x - 60, y + yy, 9), (x + 60, y + yy, 9)], i_beam(8, 14, 1.0, 0.8), "Rust" if yy > 0 else "Zinc", (0, 0, 1))
            for xx in (-50, 50):
                iron.run([(x + xx, y + yy, -0.5), (x + xx, y + yy, 2)], flat_bar(22, 22, 1.0), "Dark", (0, 1, 0))
        condenser(kit, iron, x, y, 16.5, 104, 84, high)
        side = x + 52
        lagged(kit, iron, [(side, y - 22, 30), (side + 9, y - 22, 30), (side + 9, y - 22, 7), (side + 9, -86, 7), (side + 9, -86, -4)], 2.6)
        lagged(kit, iron, [(side, y - 30, 27), (side + 5, y - 30, 27), (side + 5, y - 30, 5), (side + 5, -80, 5), (side + 5, -80, -4)], 1.2, "Zinc")
    # A switch box on a post, wired to both.
    for z0 in (0,):
        iron.run([(-3, -56, 0), (-3, -56, 118)], angle_iron(5, 0.6), "Zinc", (0, 1, 0))
    kit.box((-16, -54, 78), (10, -42, 114), "Case", bevel=0.8)
    kit.box((-15, -42.6, 79), (9, -41.2, 113), "Case", bevel=0.4)
    iron.rod(rounded([(6, -42, 98), (6, -38, 98), (6, -38, 90)], 2, 3), 0.8, "Rust", 6)
    iron.rod(rounded([(-10, -48, 78), (-10, -48, 40), (-14, -40, 40)], 7, 4), 1.2, "Zinc", 8)
    iron.rod(rounded([(4, -48, 78), (4, -48, 48), (10, -36, 48)], 7, 4), 1.2, "Zinc", 8)
    iron.rod(rounded([(-3, -50, 78), (-3, -50, 5), (-3, -120, 5), (-3, -120, -3)], 6, 4), 1.6, "Zinc", 8)
    iron.done()
    done(kit, "Two air units on a roof", lods=[1.0, 0.4, 0.15])


@model
def FrontRoofAirHandler():
    """A large unit with rain hoods and a duct that goes down through the roof."""
    kit, iron = air_kit("FrontRoofAirHandler", 72)
    r = kit.random
    for y in (-52, 52):
        iron.run([(-150, y, 13), (150, y, 13)], i_beam(12, 22, 1.4, 0.9), "Rust", (0, 0, 1))
        for x in (-130, 0, 130):
            iron.run([(x, y, -0.5), (x, y, 2.4)], flat_bar(30, 30, 1.4), "Dark", (0, 1, 0))
    kit.box((-140, -60, 24), (112, 60, 142), "Case", bevel=1.4, segments=2, shift="random")
    kit.box((-143, -63, 142), (115, 63, 147), "Case", bevel=1.0, shift="random")
    kit.box((-141, -61, 22), (113, 61, 30), "Zinc", bevel=0.8)
    for s_ in (-1, 1):  # doors with their handles, on both sides
        for x0, x1 in ((-134, -76), (-70, -12), (-6, 46), (52, 106)):
            a, b = (59.8, 61.4) if s_ > 0 else (-61.4, -59.8)
            kit.box((x0, a, 34), (x1, b, 136), "Case", bevel=0.5, shift="random")
            for z in (54, 116):
                iron.bar((x1 - 7, s_ * 62.2, z - 4), (x1 - 7, s_ * 62.2, z + 4), 2.2, 1.6, "Dark", broad=(0, 1, 0))
        kit.box((-128, 61 if s_ > 0 else -62, 60), (-82, 62 if s_ > 0 else -61, 126), "Fins", bevel=0.2)
    # Rain hoods at the end, slats below them.
    for z in (52, 88, 124):
        kit.profile([(-140, z + 14), (-140, z - 10), (-172, z - 16), (-172, z - 10)], -54, 54, "Zinc", axis="y", bevel=0.4)
    for x in (-88, 60):
        radius = 34
        kit.lathe((x, 0, 146.5), [(radius + 4, 0), (radius + 4, 12), (radius + 1, 14), (radius, 14), (radius, 2), (0, 1)], "Zinc", sides=32)
        fan_blades(iron, x, 0, 153, radius - 1, "Dark", 5)
        fan_guard(iron, x, 0, 160.6, radius + 1, "Zinc", rings=8, spokes=8, rise=4)
    # The duct: out of the end, an elbow, down.
    rows = [((112, 0, 88), (1, 0, 0)), ((140, 0, 88), (1, 0, 0)), ((160, 0, 84), (0.8, 0, -0.6)), ((174, 0, 70), (0.5, 0, -0.87)), ((178, 0, 52), (0, 0, -1)), ((178, 0, -3), (0, 0, -1))]
    iron.run([p for p, _ in rows], flat_bar(84, 48, 0.8), "Zinc", (0, 0, 1) if False else (0.7, 0, 0.7))
    for p, d in (((126, 0, 88), (1, 0, 0)), ((178, 0, 40), (0, 0, -1))):
        p, d = V(p), V(d)
        iron.run([p - d * 1.6, p + d * 1.6], flat_bar(90, 54, 0.6), "Zinc", (0.7, 0, 0.7))
    iron.run([(178, 0, -1), (178, 0, 13)], flat_bar(98, 62, 2), "Dark", (0.7, 0, 0.1), scale=[1.08, 0.97])
    iron.rod(rounded([(100, 61, 40), (100, 72, 40), (100, 72, 3), (100, 128, 3), (100, 128, -4)], 5, 4), 2.0, "Zinc", 8)
    iron.done()
    done(kit, "Large air unit with a duct on a roof", lods=[1.0, 0.4, 0.15])


@model
def FrontRoofFan():
    """A mushroom of spun aluminium over a kitchen, on its curb, with the grease that runs down."""
    kit = fronts.Kit("FrontRoofFan", 73)
    own(kit, "Zinc", "zinc", 110)
    own(kit, "Rust", "rust", 120)
    kit.use("Tar", "clean_asphalt", tile=210, tint=[0.42, 0.41, 0.41], roughness=0.8)
    kit.plain("Dark", "#141210", 0.5)
    kit.box((-33, -33, 0), (33, 33, 30), "Tar", bevel=1.5, taper=(0.93, 0.93))
    kit.box((-34, -34, 29.6), (34, 34, 34), "Zinc", bevel=0.6)
    kit.lathe((0, 0, 34), [(27, 0), (25, 3), (24, 14), (24, 25)], "Dark", sides=32)
    kit.lathe((0, 0, 34), [(43.0, 15.6), (44.4, 15.0), (45, 16.2), (44, 20), (40, 28), (33, 35), (27, 38), (25.6, 40), (25.6, 60), (24, 63), (14, 65.5), (0, 66)], "Zinc", sides=40)
    kit.lathe((0, 0, 34), [(43.0, 15.6), (39, 25), (31, 32), (0, 34)], "Dark", sides=40)
    iron = Iron(kit, ["Zinc", "Rust", "Dark"], 110, 73)
    for k in range(4):
        a = math.pi / 4 + k * math.pi / 2
        c = V((math.cos(a), math.sin(a), 0))
        iron.bar(c * 23 + V((0, 0, 44)), c * 41 + V((0, 0, 52)), 2.4, 0.5, "Rust")
        iron.rivet(c * 25.8 + V((0, 0, 90)), c, 0.8, "Zinc")
    iron.rod(rounded([(36, 0, 50), (52, 0, 50), (52, 0, 3), (110, 0, 3), (110, 0, -3)], 6, 4), 1.2, "Zinc", 8)
    iron.outline(blob(8, 48, 46, 34, kit.random, 20, 0.15), -0.4, 0.4, "Dark", "z")
    iron.done()
    done(kit, "Exhaust fan on a roof")


@model
def FrontRoofVentPipes():
    """Air pipes of the drains: cast iron with lead skirts, one with a hood."""
    kit = fronts.Kit("FrontRoofVentPipes", 74)
    own(kit, "Iron", "iron", 120, tint=[0.16, 0.13, 0.115], normal_strength=0.7)
    own(kit, "Rust", "rust", 120)
    own(kit, "Zinc", "zinc", 110)
    kit.plain("Dark", "#101010", 0.6)
    iron = Iron(kit, ["Iron", "Rust", "Zinc", "Dark"], 120, 74)
    r = kit.random
    for x, y, radius, high, hood in ((0, 0, 6.2, 128, False), (24, -9, 5.0, 84, False), (-31, 7, 5.6, 102, True), (12, 26, 3.4, 58, False)):
        lean = (r.uniform(-1.6, 1.6), r.uniform(-1.6, 1.6))
        slot = "Zinc" if hood else "Iron"
        n = 14
        outer = [(radius + 0.6, 0), (radius + 0.6, 0.4), (radius, 0.6)]
        # Hollow at the top: outer wall up, rim, a little way down inside.
        iron.run([(x, y, -2), (x + lean[0] * 0.5, y + lean[1] * 0.5, high * 0.5), (x + lean[0], y + lean[1], high - 9), (x + lean[0], y + lean[1], high - 8), (x + lean[0], y + lean[1], high)], round_bar(1, n), [slot, "Rust" if not hood else slot, slot, slot], (0, 1, 0), scale=[radius, radius, radius, radius + 1.1, radius + 1.1], ends=False)
        iron.run([(x + lean[0], y + lean[1], high), (x + lean[0], y + lean[1], high + 0.01)], round_bar(1, n), slot, (0, 1, 0), scale=[radius + 1.1, radius - 0.5], ends=False)
        iron.run([(x + lean[0], y + lean[1], high + 0.01), (x + lean[0], y + lean[1], high - 14)], round_bar(1, n), "Dark", (0, 1, 0), scale=[radius - 0.5, radius - 0.6], ends=False)
        iron.outline([(x + (radius - 0.5) * math.cos(k * math.pi / 6), y + (radius - 0.5) * math.sin(k * math.pi / 6)) for k in range(12)], high - 14.4, high - 14, "Dark", "z")
        kit.lathe((x, y, 0), [(radius + 13, 0.2), (radius + 12, 0.9), (radius + 5, 1.6), (radius + 1.6, 7), (radius + 0.5, 24), (radius + 1.0, 25.5), (radius - 0.2, 26)], "Zinc", sides=18)
        if hood:
            t = V((x + lean[0], y + lean[1], high))
            for k in range(3):
                a = k * 2.1
                iron.bar(t + V((math.cos(a) * radius, math.sin(a) * radius, -4)), t + V((math.cos(a) * radius, math.sin(a) * radius, 10)), 1.6, 0.3, "Zinc", broad=(math.cos(a), math.sin(a), 0))
            kit.lathe(tuple(t + V((0, 0, 9))), [(radius + 7, 0), (radius + 7.2, 0.5), (3, 6.5), (0, 7)], "Zinc", sides=18)
            kit.lathe(tuple(t + V((0, 0, 9))), [(radius + 7, 0), (3, 5.8), (0, 6.2)], "Zinc", sides=18)
    iron.done()
    done(kit, "Vent pipes on a roof")


@model
def FrontSkylight():
    """Over the stairs: a hipped frame with wired glass, light from the landing, slats at the ridge."""
    kit = fronts.Kit("FrontSkylight", 75)
    own(kit, "Iron", "iron", 120, tint=[0.34, 0.35, 0.34], normal_strength=0.5)
    own(kit, "Zinc", "zinc", 110)
    kit.use("Tar", "clean_asphalt", tile=210, tint=[0.45, 0.44, 0.44], roughness=0.8)
    own(kit, "Pane", "wired", 60, glow=(0.62, 0.40, 0.17))
    hw, hd, base, rise = 72.0, 110.0, 38.0, 46.0
    kit.box((-hw + 2, -hd + 2, 0), (hw - 2, hd - 2, base - 6), "Tar", bevel=1.2)
    kit.box((-hw - 4, -hd - 4, base - 7), (hw + 4, hd + 4, base), "Zinc", bevel=0.8)
    ridge = hd - hw + 8  # half its length
    z0, z1 = base + 1, base + 1 + rise
    top = 8.0
    faces = [[(-hw, -hd, z0), (hw, -hd, z0), (top, -ridge, z1), (-top, -ridge, z1)], [(hw, hd, z0), (-hw, hd, z0), (-top, ridge, z1), (top, ridge, z1)],
             [(hw, -hd, z0), (hw, hd, z0), (top, ridge, z1), (top, -ridge, z1)], [(-hw, hd, z0), (-hw, -hd, z0), (-top, -ridge, z1), (-top, ridge, z1)]]
    iron = Iron(kit, ["Iron", "Zinc"], 120, 75)
    for ring in faces:
        c = sum((V(p) for p in ring), V()) / 4
        out = V((c.x, c.y, 0)).normalized() * rise + V((0, 0, 1)) * 60
        a, b, d, e = [V(p) for p in ring]
        kit.quad([tuple(p) for p in (a, b, d, e)], tuple(out), "Pane")
        up = (b - a).cross(e - a).normalized()
        up = up if up.z > 0 else -up
        n = max(2, round((b - a).length / 38))
        for i in range(n + 1):
            t = i / n
            p, q = a.lerp(b, t), e.lerp(d, t)
            iron.bar(p + up * 0.6 - (q - p).normalized() * 3, q + up * 0.6, 3.4 if 0 < i < n else 5.0, 2.0 if 0 < i < n else 2.6, "Iron", broad=up, rust=0.0)
        for t in (0.0, 0.52):
            p, q = a.lerp(e, t), b.lerp(d, t)
            iron.bar(p + up * 0.5, q + up * 0.5, 3.6 if t == 0 else 1.8, 1.4 if t == 0 else 1.0, "Iron", broad=up)
    kit.box((-top - 1, -ridge - 1, z1 - 1), (top + 1, ridge + 1, z1 + 9), "Zinc", bevel=0.6)
    for i in range(3):
        for s_ in (-1, 1):
            iron.bar((s_ * (top + 1.6), -ridge, z1 + 1.4 + i * 2.7), (s_ * (top + 1.6), ridge, z1 + 1.4 + i * 2.7), 2.6, 0.3, "Zinc", broad=(s_, 0, 0.9))
    iron.outline([(-top - 7, z1 + 9), (top + 7, z1 + 9), (0, z1 + 15)], -ridge - 6, ridge + 6, "Zinc", "y", 0.3)
    iron.done()
    done(kit, "Skylight over the stairs")


def picture_wired():
    """Wired glass from outside: dusty, brighter in the middle of each field, a net of wire. Covers 60 cm."""
    s = 512
    y, x = numpy.mgrid[0:s, 0:s] / s
    net = numpy.maximum(numpy.exp(-(((x * 24) % 1 - 0.5) / 0.06) ** 2), numpy.exp(-(((y * 24) % 1 - 0.5) / 0.06) ** 2))
    dust = ramp(noise(s, 6, 300, 1.4, 121), -0.8, 1.2)
    c = numpy.ones((s, s, 3)) * [0.36, 0.38, 0.36] * (0.75 + 0.5 * dust[..., None])
    c = mixed(c, [0.12, 0.12, 0.11], net * 0.6)
    return keep("wired", c, 0.5 * net + 0.8 * soft(noise(s, 10, 60, 1.0, 122), 2), 0.24 + 0.4 * dust, quality=82)


@model
def FrontChimney():
    """Brick with a stepped head and three clay pots."""
    kit = fronts.Kit("FrontChimney", 76)
    kit.brick("Brick", "medieval_red_brick", tint=[0.72, 0.68, 0.66])
    kit.use("Tar", "clean_asphalt", tile=210, tint=[0.42, 0.41, 0.41], roughness=0.8)
    own(kit, "Clay", "iron", 100, tint=[0.52, 0.27, 0.17], normal_strength=0.5)
    kit.plain("Dark", "#0d0c0b", 0.9)
    row, r = fronts.ROW, kit.random
    w, d, high = 3 * fronts.BRICK, 1.5 * fronts.BRICK, 24 * row
    kit.box((-w, -d, 0), (w, d, high), "Brick", bevel=0.4)
    for k, out in ((0, 3.0), (1, 5.5), (2, 5.5), (3, 2.5)):
        kit.box((-w - out, -d - out, high + k * row), (w + out, d + out, high + (k + 1) * row), "Brick", bevel=0.4)
    top = high + 4 * row
    kit.box((-w - 1, -d - 1, top), (w + 1, d + 1, top + 5), "Tar", bevel=1.5, taper=(0.9, 0.85))
    for x, tall in ((-38, 46), (0, 38), (38, 52)):
        lean = ("x", r.uniform(-1.6, 1.6), (x, 0, top))
        kit.lathe((x + r.uniform(-1, 1), r.uniform(-1, 1), top + 3), [(14.5, 0), (14.8, 5), (12.6, 8), (11.6, tall * 0.6), (11.2, tall - 8), (13.4, tall - 6), (13.8, tall - 2), (12.8, tall), (9.6, tall), (9.4, tall - 16), (0, tall - 16)], "Clay", sides=20, turn=lib.around(lean))
        kit.lathe((x, 0, top + 3), [(9.2, tall - 15.4), (0, tall - 15.3)], "Dark", sides=16)
    # Tar paper around its foot.
    for x0, y0, x1, y1, out in ((-w, d, w, d, (0, 1, 0)), (w, -d, -w, -d, (0, -1, 0)), (w, d, w, -d, (1, 0, 0)), (-w, -d, -w, d, (-1, 0, 0))):
        p, q, out = V((x0, y0, 0)), V((x1, y1, 0)), V(out)
        along = (q - p).normalized()
        bm, rows = bmesh.new(), []
        for i in range(7):
            c = p.lerp(q, i / 6)
            h = 27 + (r.uniform(-2, 2) if 0 < i < 6 else 0)
            wide = -1 if i == 0 else 1 if i == 6 else 0
            rows.append([bm.verts.new(c + out * o + along * (wide * max(o, 0)) + V((0, 0, z))) for o, z in ((12, 0.1), (7, 2.4), (1.8, 11), (0.8, h * 0.7), (0.6, h), (-0.4, h + 0.3))])
        for a, b in zip(rows, rows[1:]):
            for k in range(5):
                bm.faces.new((a[k], a[k + 1], b[k + 1], b[k]))
        kit.sheet(bm, tuple(out + V((0, 0, 0.4))), "Tar")
    done(kit, "Chimney with clay pots")


@model
def FrontRoofAntenna():
    """An old television aerial on a mast with guy wires."""
    kit = fronts.Kit("FrontRoofAntenna", 77)
    own(kit, "Zinc", "zinc", 110)
    own(kit, "Rust", "rust", 120)
    kit.plain("Cable", "#19191a", 0.55)
    iron = Iron(kit, ["Zinc", "Rust", "Cable"], 110, 77)
    r = kit.random
    iron.plate((0, 0, 0), (0, 0, 1), 22, 22, 0.8, "Rust", up=(0, 1, 0))
    iron.rod([(0, 0, 0), (0.6, 0.3, 150), (1.6, 0.9, 330)], 1.9, "Zinc", 10)
    head = mathutils.Matrix.Translation((1.6, 0.9, 318)) @ mathutils.Matrix.Rotation(math.radians(31), 4, "Z") @ mathutils.Matrix.Rotation(math.radians(3), 4, "Y")
    comb = Iron(kit, ["Zinc", "Rust"], 110, 78)
    comb.rod([(-95, 0, 0), (0, 0, -0.6), (105, 0, 0)], 1.0, "Zinc", 8)
    n = 11
    for i in range(n):
        t = i / (n - 1)
        x, half = -92 + 194 * t, 78 - 44 * t
        bend = -7 if i == 3 else 0  # one is bent
        comb.rod([(x, -half, bend), (x, -half * 0.3, 0), (x, half * 0.3, 0), (x, half, 0)], 0.42, "Zinc", 6)
        comb.run([(x - 1.2, 0, 0), (x + 1.2, 0, 0)], flat_bar(3.4, 3.2, 0.3), "Rust" if r.random() < 0.3 else "Zinc", (0, 0, 1))
    for z in (-12, -20):
        comb.rod([(-52, -46, z), (-52, 46, z)], 0.42, "Zinc", 6)
    comb.rod([(-52, 0, 0), (-52, 0, -20)], 0.8, "Zinc", 6)
    comb.warp(lambda p: head @ p)
    comb.done()
    for k in range(3):
        a = 0.5 + k * 2.094
        iron.rod([(1.3, 0.7, 262), (110 * math.cos(a), 110 * math.sin(a), 104), (180 * math.cos(a), 180 * math.sin(a), 1)], 0.18, "Zinc", 4)
        iron.rivet((180 * math.cos(a), 180 * math.sin(a), 0), (0, 0, 1), 2.0, "Rust", 1.6)
    cable(iron, [(2.8, 1.2, 312), (4.4, 2.6, 270), (3.2, 2.0, 200), (4.6, 1.4, 120), (3.0, 2.4, 40), (8, 8, 2), (40, 26, 0.8), (86, 20, 0.8), (120, 44, 0.8)], 0.4, "Cable", 5, 5)
    iron.done()
    done(kit, "Television aerial on a roof")


@model
def FrontRoofDuct():
    """Six metres of ventilation duct on feet, with an elbow down into the roof."""
    kit = fronts.Kit("FrontRoofDuct", 79)
    b = Borrowed(kit, "modular_airduct_rectangular_01", {"modular_airduct_rectangular_01_parts01": "Duct", "modular_airduct_rectangular_01_parts02": "DuctToo"},
                 only=lambda n: any(k in n for k in ("double_01", "bend_01", "connector_01", "vent_02")) and "transition" not in n)
    own(kit, "Rust", "rust", 120)
    kit.plain("Dark", "#161616", 0.7)
    def centred(objects):
        lo, hi = lib.bounds(objects)
        b.put(at=tuple(-float(l + h) / 2 for l, h in zip(lo, hi)), objects=objects)
        return objects
    pieces = {k: centred(b.part(f"modular_airduct_rectangular_01_{k}")) for k in ("double_01", "bend_01", "connector_01", "vent_02")}
    b.slim(1500, pieces["double_01"]); b.slim(1500, pieces["bend_01"]); b.slim(700, pieces["connector_01"])
    z = 62.0
    for i in range(3):
        kit.take(b.put(at=(-190 + 120 * i, 0, z + (0.6 if i == 1 else 0)), yaw=90, objects=pieces["double_01"], copy=True))
        kit.take(b.put(at=(-130 + 120 * i, 0, z), yaw=90, objects=pieces["connector_01"], copy=True))
    for o in [o for k in pieces.values() for o in k]:
        bpy.data.objects.remove(o)
    iron = Iron(kit, ["Rust", "Dark"], 120, 79)
    for x in (-226, -100, 24, 112):
        for y in (-38, 38):
            iron.run([(x, y, 1), (x, y, z - 26)], angle_iron(4, 0.5), "Rust", (0, 1, 0))
            iron.run([(x + 2, y, -0.5), (x + 2, y, 1.4)], flat_bar(16, 16, 0.8), "Dark", (0, 1, 0))
        iron.bar((x + 2, -42, z - 27.4), (x + 2, 42, z - 27.4), 4, 2.4, "Rust")
    # The elbow and the way down.
    own(kit, "Zinc", "zinc", 110)
    iron.slots.append("Zinc")
    iron.run([(110, 0, z), (136, 0, z), (158, 0, z - 5), (172, 0, z - 18), (177, 0, z - 38), (177, 0, -2)], flat_bar(66, 51, 0.6), "Zinc", (0.6, 0, 0.8))
    iron.run([(135, 0, z), (138, 0, z)], flat_bar(71, 56, 0.5), "Zinc", (0, 0, 1))
    iron.run([(177, 0, -1), (177, 0, 12)], flat_bar(82, 66, 1.4), "Dark", (1, 0, 0), scale=[1.08, 0.96])
    iron.run([(-262, 0, z), (-250, 0, z)], flat_bar(72, 57, 0.6), "Zinc", (0, 0, 1))
    iron.run([(-263, 0, z), (-261.8, 0, z)], flat_bar(62, 47, 0.4), "Dark", (0, 0, 1))
    for k in range(7):
        iron.bar((-263.4, -30, z - 20 + k * 6.6), (-263.4, 30, z - 20 + k * 6.6), 5.6, 0.4, "Zinc", broad=(-0.7, 0, 0.7))
    iron.done()
    done(kit, "Ventilation duct on a roof")


# ---------------------------------------------------------------- building

if __name__ == "__main__":
    wanted = sys.argv[1:]
    if not wanted:
        print(*MODELS)
    for name in MODELS if wanted == ["all"] else wanted:
        MODELS[name]()
