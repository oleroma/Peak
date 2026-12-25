"""Fire escapes, what hangs on house fronts, and what stands on roofs. Runs in Blender's Python:

    /opt/bl/bin/python -I Tools/assets/street/build_fronts_roofs.py            # lists the models
    /opt/bl/bin/python -I Tools/assets/street/build_fronts_roofs.py FrontFireEscapeA FrontWaterTank

Centimetres, x to the right as seen from the street, y towards the street, z up. What hangs on a wall has its origin on
the wall plane, what stands on a roof has it on the roof in its middle. Fire escapes stack: one piece for each floor, all
at the floor level of the storey they serve, FLOOR above each other.
"""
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
    size = height.shape[0]
    dx = (numpy.roll(height, -1, 1) - numpy.roll(height, 1, 1)) / 2
    dy = (numpy.roll(height, -1, 0) - numpy.roll(height, 1, 0)) / 2
    n = numpy.dstack([-dx, dy, numpy.ones_like(dx)])
    n /= numpy.linalg.norm(n, axis=2, keepdims=True)
    orm = numpy.dstack([numpy.ones((size, size)) if occlusion is None else occlusion, numpy.broadcast_to(rough, (size, size)), numpy.broadcast_to(metal, (size, size))])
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


# ---------------------------------------------------------------- building

if __name__ == "__main__":
    wanted = sys.argv[1:]
    if not wanted:
        print(*MODELS)
    for name in MODELS if wanted == ["all"] else wanted:
        MODELS[name]()
