"""The hard parts and straps of a guard, modelled here because no free model of them could be found: helmet, goggles, ear
protection, belt, holster, knee pads, radio. Rounded, layered shapes that lie on the dressed body; dense, to be baked.
"""
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import garment as g
from human import INDEX, unit

COVER, PLASTIC, WEBBING, LENS, NYLON, SHELL, STEEL = range(7)


class Gear:
    def __init__(self):
        self.points, self.faces, self.ids, self.bones, self.count = [], [], [], [], 0

    def add(self, points, faces, kind, bone):
        points = np.asarray(points, float)
        self.points.append(points)
        self.faces += [[int(i) + self.count for i in f] for f in faces]
        self.ids += [kind] * len(faces)
        self.bones += [INDEX[bone]] * len(points)
        self.count += len(points)

    def object(self, name="gear"):
        ob = g.new_object(name, np.concatenate(self.points), self.faces)
        ob.data.polygons.foreach_set("material_index", np.array(self.ids, np.int32))
        weights = np.zeros((self.count, len(INDEX)))
        weights[np.arange(self.count), self.bones] = 1
        g.store_weights(ob, weights)
        select_normals(ob)
        return ob


def select_normals(ob):
    g.select_only(ob)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode="OBJECT")


def loft(rings, closed=False, caps=True):
    """rings: arrays of the same number of points."""
    n, points = len(rings[0]), np.concatenate(rings)
    faces = []
    for r in range(len(rings) - (0 if closed else 1)):
        a, b = r * n, (r + 1) % len(rings) * n
        faces += [[a + i, a + (i + 1) % n, b + (i + 1) % n, b + i] for i in range(n)]
    if caps and not closed:
        for at in (0, len(rings) - 1):
            points = np.concatenate([points, [rings[at].mean(0)]])
            faces += [[at * n + i, at * n + (i + 1) % n, len(points) - 1] for i in range(n)]
    return points, faces


def rounded(width, height, radius, steps=4):
    """The outline of a rectangle with round corners, as points around its middle."""
    out = []
    for cx, cy, start in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
        for k in range(steps + 1):
            a = np.radians(start + 90 * k / steps)
            out.append([cx * (width / 2 - radius) + radius * np.cos(a), cy * (height / 2 - radius) + radius * np.sin(a)])
    return np.array(out)


def ribbon(path, outward, width, thick, closed=False, ends=.3):
    """A strap along a path. outward gives for each point the way off the body."""
    path, outward = np.asarray(path, float), unit(outward)
    along = np.gradient(path, axis=0) if not closed else np.roll(path, -1, 0) - np.roll(path, 1, 0)
    side = unit(np.cross(unit(along), outward))
    out = unit(np.cross(side, unit(along)))
    shape = rounded(width, thick, min(thick, width) * .42, 3)
    return loft([p + s * shape[:, :1] + o * shape[:, 1:] for p, s, o in zip(path, side, out)], closed)


def block(centre, size, radius, axes=None, power=0.0, steps=5):
    """A box with round edges, swollen by power: a filled pouch rather than a crate. size is depth, width, height."""
    n = 14
    line = np.linspace(-1, 1, n)
    sides = []
    faces = []
    for axis in range(3):
        for sign in (-1, 1):
            a, b = np.meshgrid(line, line, indexing="ij")
            p = np.zeros((n, n, 3))
            p[..., axis], p[..., (axis + 1) % 3], p[..., (axis + 2) % 3] = sign, a * sign, b
            start = len(sides) * n * n
            faces += [[start + i * n + j, start + (i + 1) * n + j, start + (i + 1) * n + j + 1, start + i * n + j + 1] for i in range(n - 1) for j in range(n - 1)]
            sides.append(p.reshape(-1, 3))
    p = np.concatenate(sides)
    half = np.array(size, float) / 2
    q = p * half
    core = np.clip(q, -(half - radius), half - radius)
    d = q - core
    q = core + d / np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-9) * np.where(np.linalg.norm(d, axis=1, keepdims=True) > 1e-9, radius, 0)
    if power:
        for k in range(3):
            others = [o for o in range(3) if o != k]
            q[:, k] += np.sign(p[:, k]) * np.abs(p[:, k]) * power * (1 - p[:, others[0]] ** 2) * (1 - p[:, others[1]] ** 2)
    # The six sides share their edges.
    _, first, same = np.unique(np.round(q, 4), axis=0, return_index=True, return_inverse=True)
    same = same.ravel()
    faces = [[same[i] for i in f] for f in faces]
    faces = [list(dict.fromkeys(f)) for f in faces]
    q = q[first]
    if axes is not None:
        q = q @ np.asarray(axes, float)
    return q + centre, [f for f in faces if len(f) > 2]


def turned(profile, centre, axis, up, squash=(1.0, 1.0), around=36):
    """A lathe. profile: pairs of distance along the axis and radius."""
    axis = unit(axis)
    x = unit(np.cross(up, axis))
    y = np.cross(axis, x)
    a = np.linspace(0, 2 * np.pi, around, endpoint=False)
    rings = [np.asarray(centre) + axis * d + r * (np.cos(a)[:, None] * x * squash[0] + np.sin(a)[:, None] * y * squash[1]) for d, r in profile]
    return loft(rings)


class Surface:
    """What the gear lies on."""

    def __init__(self, parts):
        points, faces, n = [], [], 0
        for p in parts:
            points.append(p.points)
            faces += [[int(i) + n for i in f] for f in p.faces]
            n += len(p.points)
        self.tree = BVHTree.FromPolygons([tuple(p) for p in np.concatenate(points)], faces)

    def towards(self, start, way, fallback=None):
        hit = self.tree.ray_cast(Vector(start), Vector(unit(way)))
        return np.array(hit[0]) if hit[0] is not None else fallback

    def ring(self, centre, height, off, tilt=(0, 0), count=56, reach=40, smooth=3):
        """A closed path around an upright axis, stretched over hollows like a belt."""
        angles = np.linspace(0, 2 * np.pi, count, endpoint=False)
        ways = np.stack([np.cos(angles), np.sin(angles), np.zeros(count)], 1)
        radius = np.zeros(count)
        middles = np.array([[centre[0], centre[1], height]] * count) + np.stack([np.zeros(count)] * 2 + [ways @ [tilt[0], tilt[1], 0]], 1)
        for i in range(count):
            hit = self.towards(middles[i] + ways[i] * reach, -ways[i])
            radius[i] = (hit - middles[i]) @ ways[i] if hit is not None else np.nan
        radius = np.where(np.isnan(radius), np.nanmedian(radius), radius)
        p = ways[:, :2] * radius[:, None]
        # The hull: a strap does not follow a hollow.
        for _ in range(12):
            middle = (np.roll(p, 1, 0) + np.roll(p, -1, 0)) / 2
            inside = (np.linalg.norm(middle, axis=1) > np.linalg.norm(p, axis=1))[:, None]
            p = np.where(inside, middle, p)
        for _ in range(smooth):
            p = p * .5 + (np.roll(p, 1, 0) + np.roll(p, -1, 0)) * .25
        out = unit(np.concatenate([p, np.zeros((count, 1))], 1))
        path = middles + np.concatenate([p, np.zeros((count, 1))], 1) + out * off
        return path, out


# ---------------------------------------------------------------- the head

HELMET, RADII = np.array([-.3, 0, 171.2]), np.array([11.9, 10.4, 9.7])


def brim(angle):
    """How low the helmet reaches: high over brow and ears, down to the nape."""
    side = np.degrees(np.abs((angle + np.pi) % (2 * np.pi) - np.pi))
    return np.interp(side, [0, 42, 62, 78, 104, 128, 150, 180], [171.0, 171.0, 170.2, 169.6, 169.5, 165.6, 163.6, 163.2])


def on_helmet(angle, share, off=0.0):
    """share 0 is the crown, 1 the brim."""
    lowest = np.arccos(np.clip((brim(angle) - HELMET[2]) / RADII[2], -1, 1))
    polar = lowest * share
    # A little squarer than an egg.
    c, s = np.cos(angle), np.sin(angle)
    k = (np.abs(c) ** 2.3 + np.abs(s) ** 2.3) ** (-1 / 2.3)
    way = np.stack([np.sin(polar) * c * k, np.sin(polar) * s * k, np.cos(polar)], -1)
    flare = .35 * np.clip((share - .85) / .15, 0, 1) ** 2
    out = unit(way / RADII)
    return HELMET + way * RADII + out * np.expand_dims(np.asarray(off + flare), -1), out


def patch(kind, bone, gear, angles, shares, off, thick, nx=18, ny=14):
    """A panel sewn onto the helmet."""
    top, bottom = [], []
    for a in np.linspace(*angles, nx):
        for t in np.linspace(*shares, ny):
            edge = min((a - angles[0]) / (angles[1] - angles[0]), (angles[1] - a) / (angles[1] - angles[0]), 1) * nx
            edge = min(edge, min((t - shares[0]) / (shares[1] - shares[0]), (shares[1] - t) / (shares[1] - shares[0])) * ny)
            p, _ = on_helmet(np.array(a), np.array(t), off + thick * min(1, .1 + edge / 1.5))
            top.append(p)
    faces = [[i * ny + j, i * ny + j + 1, (i + 1) * ny + j + 1, (i + 1) * ny + j] for i in range(nx - 1) for j in range(ny - 1)]
    gear.add(np.array(top).reshape(-1, 3), faces, kind, bone)


def helmet(gear):
    around, rows = 84, 40
    angles = np.linspace(0, 2 * np.pi, around, endpoint=False)
    wrinkle = np.random.default_rng(5)
    waves = [(wrinkle.integers(3, 14), wrinkle.uniform(0, 6.28), wrinkle.uniform(4, 14), wrinkle.uniform(0, 6.28)) for _ in range(9)]

    def ring(share, off):
        # The cloth cover is not quite tight, most of all near the brim.
        loose = sum(np.sin(n * angles + a + share * m) * np.sin(m * share * 2 + b) for n, a, m, b in waves) * .022 * min(share * 1.6, 1)
        seam = -.07 * np.exp(-((np.abs(np.sin(angles)) * share * 11 - 3.6) / .22) ** 2)  # two seams from front to back
        return on_helmet(angles, np.full(around, share), off + loose + seam)[0]

    outer = [ring(s, 0) for s in np.linspace(.02, 1, rows)]
    inner = [on_helmet(angles, np.full(around, s), -1.1)[0] for s in (1.0, .9, .7)]
    lip = [on_helmet(angles, np.full(around, 1.0), o)[0] + [0, 0, d] for o, d in ((.02, -.18), (-.25, -.38), (-.7, -.38), (-1.0, -.2))]
    gear.add(*loft(outer + lip + inner, caps=True), COVER, "Head")
    # Loop panels on top, at the sides and behind, all of them bare.
    patch(NYLON, "Head", gear, (np.radians(62), np.radians(118)), (.36, .74), .0, .16)
    patch(NYLON, "Head", gear, (np.radians(-118), np.radians(-62)), (.36, .74), .0, .16)
    patch(NYLON, "Head", gear, (np.radians(158), np.radians(202)), (.42, .70), .0, .16)
    for side in (1, -1):
        # Rails, with the screws that hold them.
        a = side * np.radians(np.linspace(52, 120, 22))
        p, out = on_helmet(a, np.linspace(.90, .93, 22), .42)
        gear.add(*ribbon(p, out, 2.1, .8), PLASTIC, "Head")
        p, out = on_helmet(a, np.linspace(.885, .915, 22), .85)
        gear.add(*ribbon(p, out, .55, .35), PLASTIC, "Head")
        for degrees in (56, 88, 116):
            p, out = on_helmet(np.array(side * np.radians(degrees)), np.array(.94), .82)
            gear.add(*turned([(0, .42), (.16, .42), (.24, .3)], p, out, [0, 0, 1], around=14), STEEL, "Head")
    # The mount for night vision, empty.
    p, out = on_helmet(np.array(0.0), np.array(.62), .25)
    up = unit(np.array([0, 0, 1.0]) - out * out[2])
    axes = np.stack([out, np.cross(up, out), up])
    gear.add(*block(p, (.7, 4.6, 5.2), .3, axes), PLASTIC, "Head")
    gear.add(*block(p + out * .45, (.55, 2.8, 3.2), .22, axes), PLASTIC, "Head")
    gear.add(*block(p + out * .8 - up * .2, (.3, 1.4, 1.9), .12, axes), STEEL, "Head")


def goggles(gear, head):
    centre, radius = np.array([1.9, 0, 165.9]), np.array([10.0, 9.0])
    angles = np.radians(np.linspace(-86, 86, 60))

    def height(a):
        d = np.degrees(np.abs(a))
        return 3.75 - 1.9 * np.clip((d - 40) / 46, 0, 1) ** 1.4

    rings, glass = [], []
    for a in angles:
        way = np.array([np.cos(a), np.sin(a), 0])
        h = height(a)
        nose = 1.5 * np.exp(-(np.degrees(a) / 15) ** 2)
        shape = rounded(2.7, 2, .55, 4)
        # Across the frame: x is out, y up. The lower edge rises over the nose.
        low, high = -h + nose, h
        p = centre + way * np.array([radius[0], radius[1], 0]) * 1.0 + way * (shape[:, :1] - 1.35)
        z = np.where(shape[:, 1:] > 0, high - 1 + shape[:, 1:], low + 1 + shape[:, 1:])
        rings.append(p + z * [0, 0, 1])
        if abs(np.degrees(a)) < 60:
            t = np.linspace(-1, 1, 14)
            room = (1 - (abs(np.degrees(a)) / 60) ** 6)
            zs = np.where(t > 0, t * (high - .75), -t * (low + .75)) * (.35 + .65 * room)
            bulge = .22 * (1 - np.abs(t) ** 4) * room - .08
            glass.append(centre + way * np.array([radius[0], radius[1], 0]) + way * bulge[:, None] + zs[:, None] * [0, 0, 1])
    gear.add(*loft(rings), PLASTIC, "Head")
    n = 14
    points = np.concatenate(glass)
    gear.add(points, [[i * n + j, i * n + j + 1, (i + 1) * n + j + 1, (i + 1) * n + j] for i in range(len(glass) - 1) for j in range(n - 1)], LENS, "Head")
    # The strap goes up over the helmet and around the back.
    path, outs = [], []
    for degrees in np.linspace(76, 284, 60):
        a = np.radians(degrees)
        rise = np.clip(1 - abs(degrees - 180) / 104, 0, 1) ** .5
        share = 1.0 - .30 * rise
        p, out = on_helmet(np.array(a), np.array(share), .28)
        if rise < .25:
            start = centre + [np.cos(a) * radius[0], np.sin(a) * radius[1], 0]
            p = start + (p - start) * (rise / .25) ** .8 + np.array([0, np.sign(np.sin(a)), 0]) * .7
        path.append(p)
        outs.append(out)
    gear.add(*ribbon(path, outs, 3.4, .32), WEBBING, "Head")
    for side in (1, -1):
        a = side * np.radians(76)
        way = np.array([np.cos(a), np.sin(a), 0])
        gear.add(*block(centre + way * [radius[0], radius[1], 0] + [-.6, side * .5, 0], (2.6, 1.0, 3.4), .35), PLASTIC, "Head")


def ears(gear):
    for side in (1, -1):
        centre = np.array([-.4, side * 7.1, 163.6])
        out = np.array([0, side, 0])
        cushion = [(0, 3.0), (.1, 3.6), (.6, 3.95), (1.3, 3.95), (1.7, 3.5)]
        cup = [(1.5, 3.3), (1.7, 3.75), (2.3, 3.85), (2.9, 3.6), (3.3, 3.1), (3.42, 2.7), (3.25, 2.45), (3.2, 1.6), (3.32, .3)]
        gear.add(*turned(cushion, centre, out, [0, 0, 1], (.86, 1.1)), WEBBING, "Head")
        gear.add(*turned(cup, centre, out, [0, 0, 1], (.86, 1.1)), PLASTIC, "Head")
        t = np.linspace(0, 1, 12)[:, None]
        for off in (-1.1, 1.1):
            path = centre + [off, 0, 0] + np.concatenate([np.zeros((12, 1)), side * (2.9 + .8 * np.sin(t * np.pi) + .1 * t), 2.2 + 5.0 * t], 1)
            gear.add(*ribbon(path, np.tile(out, (12, 1)), .55, .4), STEEL, "Head")
    # A microphone at the left corner of the mouth.
    t = np.linspace(0, 1, 18)[:, None]
    a, b, c = np.array([1.6, 10.6, 161.4]), np.array([8.2, 9.6, 157.2]), np.array([11.6, 3.2, 157.9])
    path = a * (1 - t) ** 2 + b * 2 * t * (1 - t) + c * t ** 2
    gear.add(*ribbon(path, np.tile([0, 0, 1.0], (18, 1)), .42, .42), PLASTIC, "Head")
    gear.add(*block(c, (1.1, 2.2, 1.2), .5), PLASTIC, "Head")


def chin_strap(gear, face):
    for side in (1, -1):
        for start in ((3.6, 9.2, 169.6), (-3.8, 9.4, 168.2)):
            joint = np.array([2.6, side * 9, 159.0])
            a = np.array(start) * [1, side, 1]
            path, outs = [], []
            for t in np.linspace(0, 1, 16):
                p = a * (1 - t) + joint * t
                axis = np.array([0, 0, p[2]])
                way = unit((p - axis) * [1, 1, 0])
                hit = face.towards(axis + way * 25, -way, p)
                path.append(hit + way * .35 if t > .25 else p * (1 - t / .25) + (hit + way * .35) * (t / .25))
                outs.append(way)
            gear.add(*ribbon(path, outs, 1.7, .26), WEBBING, "Head")
    path, outs = [], []
    for degrees in np.linspace(-74, 74, 44):
        a = np.radians(degrees)
        way = np.array([np.cos(a), np.sin(a), 0])
        axis = np.array([.5, 0, 159.0 - 2.9 * np.cos(a) ** 2 * (np.cos(a) > 0)])
        hit = face.towards(axis + way * 25, -way, axis + way * 9)
        path.append(hit + way * .35)
        outs.append(way - np.array([0, 0, .35]))
    path = np.array(path)
    for _ in range(3):
        path[1:-1] = path[1:-1] * .5 + (path[:-2] + path[2:]) * .25
    gear.add(*ribbon(path, outs, 2.1, .3), WEBBING, "Head")
    for side in (0, -1):
        gear.add(*block(path[side], (1.3, 1.6, 2.2), .4), PLASTIC, "Head")


# ---------------------------------------------------------------- the body

def belt(gear, clothes):
    path, out = clothes.ring((0, 0), 96.2, .55, tilt=(0, 0), smooth=5)
    gear.add(*ribbon(path, out, 4.6, .55, closed=True), WEBBING, "Hips")
    front = path[0]
    gear.add(*block(front + [.45, 0, 0], (1.1, 6.0, 4.4), .35), PLASTIC, "Hips")
    gear.add(*block(front + [.95, 0, 0], (.6, 3.2, 2.6), .25), STEEL, "Hips")

    def hang(degrees, size, drop, kind=NYLON, power=.5):
        i = int(round(degrees / 360 * len(path))) % len(path)
        o = out[i]
        axes = np.stack([o, np.cross([0, 0, 1.0], o), [0, 0, 1.0]])
        centre = path[i] + o * (size[0] / 2 + .1) + [0, 0, drop]
        gear.add(*block(centre, size, .9, axes, power), kind, "Hips")
        gear.add(*block(centre + o * .35 + [0, 0, size[2] * .28], (size[0] + .3, size[1] + .35, size[2] * .46), .8, axes, power), kind, "Hips")
        strap = np.array([centre + axes[0] * (size[0] / 2 + .75) + [0, 0, z] for z in np.linspace(size[2] * .5, -size[2] * .2, 8)])
        gear.add(*ribbon(strap, np.tile(o, (8, 1)), 1.9, .28), WEBBING, "Hips")

    hang(180, (4.8, 13.5, 10.0), -1.6)
    hang(118, (4.0, 8.0, 11.0), -2.2)
    hang(238, (4.0, 6.0, 8.5), -1.0)


def thigh_gear(gear, clothes):
    # The holster stands off the right thigh on its strap.
    side = clothes.towards([.5, -40, 80], [0, 1, 0], np.array([.5, -18, 80]))
    y = side[1] - 1.6
    lean = np.radians(6)
    axes = np.array([[np.cos(lean), 0, np.sin(lean)], [0, 1, 0], [-np.sin(lean), 0, np.cos(lean)]])
    gear.add(*block([.8, y + .3, 82], (9.0, 1.0, 16.0), .45, axes), PLASTIC, "RightThigh")
    gear.add(*block([.4, y - 1.5, 79.5], (5.2, 3.0, 17.0), .9, axes, .15), PLASTIC, "RightThigh")
    gear.add(*block([.9, y - 1.5, 86.8], (7.0, 3.3, 3.2), .8, axes, .1), PLASTIC, "RightThigh")
    grip = np.radians(-22)
    axes = np.array([[np.cos(grip), 0, np.sin(grip)], [0, 1, 0], [-np.sin(grip), 0, np.cos(grip)]])
    gear.add(*block([-2.6, y - 1.5, 91.6], (4.6, 2.7, 9.0), .9, axes, .1), STEEL, "RightThigh")
    gear.add(*block([.4, y - 1.5, 89.6], (5.4, 2.4, 2.4), .6), STEEL, "RightThigh")
    for height in (75.5, 85.0):
        path, out = clothes_leg(clothes, height, -1, .6)
        gear.add(*ribbon(path, out, 3.2, .4, closed=True), WEBBING, "RightThigh")
    drop = np.array([[0.4, y + .1, z] for z in np.linspace(89, 97, 8)])
    drop[:, 1] += np.linspace(0, .9, 8)
    gear.add(*ribbon(drop, np.tile([0, -1.0, 0], (8, 1)), 4.2, .4), WEBBING, "RightThigh")


def clothes_leg(clothes, height, side, off):
    """A ring around one leg only: what lies beyond the middle belongs to the other."""
    middle = np.array([1.0, side * 9.4])
    count = 44
    angles = np.linspace(0, 2 * np.pi, count, endpoint=False)
    ways = np.stack([np.cos(angles), np.sin(angles), np.zeros(count)], 1)
    r = []
    for w in ways:
        hit = clothes.towards(np.array([middle[0], middle[1], height]), w)
        r.append(np.clip((hit - [*middle, height]) @ w if hit is not None else 8, 5, 11))
    r = np.array(r)
    for _ in range(4):
        r = r * .5 + (np.roll(r, 1) + np.roll(r, -1)) * .25
    path = np.array([*middle, height]) + ways * (r + off)[:, None]
    path[:, 1] = side * np.maximum(path[:, 1] * side, .4)
    return path, ways


def knees(gear, clothes):
    for side, name in ((1, "LeftKnee"), (-1, "RightKnee")):
        middle = np.array([1.5, side * 10, 49.5])
        nx, ny = 26, 26
        points = []
        for u in np.linspace(-1, 1, nx):
            for v in np.linspace(-1, 1, ny):
                edge = 1 - max(abs(u), abs(v)) ** 8
                corner = np.hypot(max(abs(u) - .55, 0), max(abs(v) - .55, 0)) / .636
                a = u * np.radians(62) * (1 - .18 * v ** 2) * (1 - .12 * corner)
                z = v * 8.6 * (1 - .10 * u ** 2) * (1 - .12 * corner)
                ridge = .32 * np.exp(-((abs(v) - .42) / .06) ** 2) * (abs(u) < .8) + .25 * np.exp(-((abs(u) - .72) / .07) ** 2)
                dome = 1.5 * (1 - v * v) * (1 - .4 * u * u)
                radius = 6.6 + dome + .55 * edge - ridge * .8 + .5 * (np.hypot(u, v * .8) < .4)
                points.append(middle + [np.cos(a) * radius, np.sin(a) * radius, z])
        faces = [[i * ny + j, i * ny + j + 1, (i + 1) * ny + j + 1, (i + 1) * ny + j] for i in range(nx - 1) for j in range(ny - 1)]
        gear.add(np.array(points), faces, SHELL, name)
        for height in (43.4, 55.4):
            path, out = clothes_leg(clothes, height, side, .55)
            gear.add(*ribbon(path, out, 2.6, .35, closed=True), WEBBING, name)


def radio(gear, clothes):
    hit = clothes.towards([-40, 10.5, 126], [1, 0, 0], np.array([-13, 10.5, 126]))
    centre = hit + [-2.0, 0, 0]
    gear.add(*block(centre, (4.0, 6.6, 14.5), .9, power=.3), NYLON, "Torso")
    gear.add(*block(centre + [0, 0, 7.2], (3.2, 5.4, 3.0), .5), PLASTIC, "Torso")
    gear.add(*ribbon([centre + [-2.25, 0, z] for z in np.linspace(-5, 8, 8)], np.tile([-1.0, 0, 0], (8, 1)), 2.0, .3), WEBBING, "Torso")
    top = centre + [0, 1.6, 8.6]
    gear.add(*turned([(0, .7), (1.4, .7), (1.8, .45), (12, .38), (24, .3), (24.4, .1)], top, [-.06, .03, 1], [1, 0, 0], around=12), PLASTIC, "Torso")
    gear.add(*turned([(0, .6), (1.0, .6), (1.1, .4)], centre + [0, -1.6, 8.6], [0, 0, 1], [1, 0, 0], around=16), PLASTIC, "Torso")


def scarf(gear):
    """A shemagh wound around the neck: it closes the gap between mask and collar in loose folds."""
    count, rings = 96, []
    angle = np.linspace(0, 2 * np.pi, count, endpoint=False)
    front = np.cos(angle)
    for t in np.linspace(0, 1, 44):
        height = 143.0 + 12.6 * t
        # Three turns, none of them level, each sagging in front.
        turn = t * 3.1 + .16 * np.sin(angle + .7) + .07 * np.sin(2 * angle + 2.1)
        bulge = np.abs(np.sin(np.pi * turn)) ** .55
        crease = .22 * np.sin(5 * angle + 9 * turn + 1.5 * np.sin(3 * angle)) + .13 * np.sin(11 * angle - 14 * turn)
        radius = 8.7 + 1.1 * np.sin(np.pi * min(t * 1.25 + .12, 1)) + .95 * bulge + crease * bulge
        radius = radius * (1 - .16 * max(t - .82, 0) / .18)
        rings.append(np.stack([-1.4 + front * radius * (1.0 + .10 * (front > 0) * front), np.sin(angle) * radius * .98,
                               height - 1.7 * front * (1 - .45 * t) + .5 * np.sin(2 * angle + 1)], 1))
    gear.add(*loft(rings, caps=False), COVER, "Neck")


def laces(gear, boots):
    """Crossed laces, and a padded rim at the top of the boots."""
    for side, foot, shin in ((1, "LeftFoot", "LeftShin"), (-1, "RightFoot", "RightShin")):
        middle = np.array([-2.4, side * 10.6])
        for k, height in enumerate(np.linspace(9.0, 20.5, 7)):
            for way in (-1, 1):
                path, out = [], []
                for u in np.linspace(-1, 1, 9):
                    a = u * np.radians(34)
                    o = np.array([np.cos(a), np.sin(a), 0])
                    start = np.array([*middle, height + way * u * .75])
                    hit = boots.towards(start + o * 14, -o, start + o * 4.6)
                    path.append(hit + o * .22)
                    out.append(o)
                gear.add(*ribbon(path, out, .55, .35), PLASTIC, foot if height < 12 else shin)
        rim, around = [], np.linspace(0, 2 * np.pi, 40, endpoint=False)
        for a in around:
            o = np.array([np.cos(a), np.sin(a), 0])
            start = np.array([*middle, 21.2])
            rim.append(boots.towards(start + o * 14, -o, start + o * 4.2) + o * .1)
        gear.add(*ribbon(rim, np.stack([np.cos(around), np.sin(around), 0 * around], 1), 2.2, .9, closed=True), PLASTIC, shin)


def dress(face, clothes, boots):
    gear = Gear()
    helmet(gear)
    goggles(gear, face)
    ears(gear)
    chin_strap(gear, face)
    belt(gear, clothes)
    thigh_gear(gear, clothes)
    knees(gear, clothes)
    radio(gear, clothes)
    scarf(gear)
    laces(gear, boots)
    return gear
