"""Broken concrete as solids: what is cast stays flat, what is broken gets facets, steps and stones, and steel bars stick out.

A piece is described by two distances, negative inside, in cm: `broken(p)` to the breaks and `cast(p)` to the faces that a
mould or a trowel made. Both are worked out on a grid, the breaks are roughened near the surface, and the surface is drawn out
as triangles and thinned: flat faces need few, breaks keep theirs. Coordinates as in street_lib: cm, z up, y to the viewer.

    piece = Piece(lo, hi, step=.7, seed=3)
    piece.solve(broken=lambda x, y, z: polygon(x, y, outline), cast=lambda x, y, z: np.abs(z) - 12.5)
    piece.put(kit, 30000)                   # slots Face and Break
    bars(kit, [...])                        # slot Bar
"""
import math

import numpy as np
from scipy.spatial import cKDTree
from skimage import measure

import bpy  # noqa: F401  first: it brings mathutils
import fast_simplification

f32 = np.float32
_lattices = {}


def noise(p, size, seed, octaves=1, gain=.5):
    """Smooth noise in space, -1 to 1. p: (..., 3) cm, size: cm between lumps."""
    out, weight, total = 0, 1.0, 0.0
    for k in range(octaves):
        key = (seed * 7 + k) % 9973
        if key not in _lattices:
            _lattices[key] = np.random.default_rng(key).uniform(-1, 1, (32, 32, 32)).astype(f32)
        a = _lattices[key]
        q = p / size * 2 ** k + 100.37 * (k + 1)
        i = np.floor(q).astype(np.int32)
        t = (q - i).astype(f32)
        t = t * t * (3 - 2 * t)
        i, j = i & 31, (i + 1) & 31
        x, y, z = t[..., 0], t[..., 1], t[..., 2]
        low = (a[i[..., 0], i[..., 1], i[..., 2]] * (1 - x) + a[j[..., 0], i[..., 1], i[..., 2]] * x) * (1 - y) + (a[i[..., 0], j[..., 1], i[..., 2]] * (1 - x) + a[j[..., 0], j[..., 1], i[..., 2]] * x) * y
        top = (a[i[..., 0], i[..., 1], j[..., 2]] * (1 - x) + a[j[..., 0], i[..., 1], j[..., 2]] * x) * (1 - y) + (a[i[..., 0], j[..., 1], j[..., 2]] * (1 - x) + a[j[..., 0], j[..., 1], j[..., 2]] * x) * y
        out, total, weight = out + (low * (1 - z) + top * z) * weight, total + weight, weight * gain
    return out / total * 1.5


def facets(p, size, seed, tilt=.5, step=.35):
    """A break runs flat for a while and then jumps: every cell has its own slope and height, in cm for cells of `size` cm."""
    lo, hi = p.min(0) - size, p.max(0) + size
    r = np.random.default_rng(seed)
    count = [max(int(c), 1) for c in np.ceil((hi - lo) / size)]
    g = np.stack(np.meshgrid(*[np.arange(c) for c in count], indexing="ij"), -1).reshape(-1, 3) + r.uniform(.02, .98, (np.prod(count), 3))
    g = lo + g * size
    slope, height = r.normal(0, tilt * .5, g.shape), r.normal(0, step * .28, len(g)) * size
    # The seams between the cells wander a little.
    _, k = cKDTree(g).query(p + size * .16 * np.stack([noise(p, size * .5, seed + n) for n in (1, 2, 3)], -1), workers=-1)
    return height[k] + np.einsum("ij,ij->i", p - g[k], slope[k])


def stones(p, spacing, radius, seed, proud=.6):
    """Crushed stone: distance to the ones that stand out, and to the hollows that others left. Each stone is a small lump with corners."""
    lo, hi = p.min(0) - spacing, p.max(0) + spacing
    r = np.random.default_rng(seed)
    n = int(np.prod(hi - lo) / spacing ** 3)
    if n > 3_000_000:  # only near the points
        cells = np.unique(np.floor((p - lo) / (spacing * 2)).astype(np.int32), axis=0)
        at = lo + (np.repeat(cells, 8, 0) + r.random((len(cells) * 8, 3))) * spacing * 2
    else:
        at = r.uniform(lo, hi, (n, 3))
    size = r.uniform(.55, 1.25, len(at)) * radius
    far, k = cKDTree(at).query(p, workers=-1)
    q = p - at[k]
    turn = r.normal(size=(len(at), 9, 3))
    turn /= np.linalg.norm(turn, axis=-1, keepdims=True)
    d = np.full(len(p), -1e9)
    for side in range(9):
        d = np.maximum(d, np.einsum("ij,ij->i", q, turn[k, side]) - size[k] * (.72 + .28 * ((k * 31 + side * 17) % 97) / 97))
    out = r.random(len(at))[k] < proud
    return np.where(out, d, 9.0), np.where(out, 9.0, d)


def polygon(x, y, outline):
    """Distance to an outline in the plane, negative inside. outline: (n, 2), either way round."""
    a = np.asarray(outline, float)
    d, inside = None, None
    for i in range(len(a)):
        p, q = a[i], a[(i + 1) % len(a)]
        e = q - p
        wx, wy = x - p[0], y - p[1]
        t = np.clip((wx * e[0] + wy * e[1]) / max(e @ e, 1e-9), 0, 1)
        far = (wx - e[0] * t) ** 2 + (wy - e[1] * t) ** 2
        d = far if d is None else np.minimum(d, far)
        crosses = ((p[1] > y) != (q[1] > y)) & (x < (q[0] - p[0]) * (y - p[1]) / (q[1] - p[1] + (1e-12 if q[1] == p[1] else 0)) + p[0])
        inside = crosses if inside is None else inside ^ crosses
    return np.where(inside, -np.sqrt(d), np.sqrt(d))


def crooked(outline, seed, wander=.05, cuts=3):
    """Breaks an outline's sides into shorter ones that leave the straight line, each time by less."""
    r = np.random.default_rng(seed)
    a = [np.asarray(p, float) for p in outline]
    for k in range(cuts):
        new = []
        for i, p in enumerate(a):
            q = a[(i + 1) % len(a)]
            long = np.linalg.norm(q - p)
            new.append(p)
            if long > 9:
                aside = np.array([-(q - p)[1], (q - p)[0]])
                new.append(p + (q - p) * r.uniform(.32, .68) + aside * r.normal(0, wander) * (1 if k else 1.3))
        a = new
    return np.array(a)


def slab_outline(size, seed, corners=6, wild=.16):
    """A piece of floor: a rectangle of size (x, y) whose corners broke off here and there."""
    r = np.random.default_rng(seed)
    hx, hy = size[0] / 2, size[1] / 2
    ring = []
    for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
        c = np.array([sx * hx, sy * hy])
        if r.random() < (corners - 4) / 4 + .1:
            cut = r.uniform(.12, .42, 2) * min(size)
            a, b = c - [sx * cut[0], 0], c - [0, sy * cut[1]]
            ring += [a, b] if sx * sy > 0 else [b, a]
        else:
            ring.append(c - np.array([sx, sy]) * r.uniform(0, wild, 2) * min(size) * .5)
    centre = np.mean(ring, 0)
    ring = sorted(ring, key=lambda p: math.atan2(*(p - centre)[::-1]))
    return crooked(ring, seed + 1)


class Piece:
    def __init__(self, lo, hi, step=.7, seed=1):
        self.step, self.seed = step, seed
        self.lo = np.asarray(lo, float) - step * 3.3
        self.count = [int(math.ceil((h - l) / step)) + 4 for l, h in zip(self.lo, np.asarray(hi, float) + step * 3.3)]
        self.axes = [(self.lo[a] + np.arange(self.count[a]) * step).astype(f32) for a in range(3)]

    def solve(self, broken, cast, rough=1.0, spall=3.0, stone=.8, facet=12.0, coarse=2.6, bumps=.35, skin=None):
        """rough: how far the breaks leave their surface, in units of about 1 cm. spall: how much the edges between cast and
        broken faces have chipped, cm. stone: size of the largest stones, cm (0: none in the shape, only in the picture)."""
        x, y, z = np.meshgrid(*self.axes, indexing="ij", sparse=True)
        full = tuple(self.count)
        b = np.broadcast_to(np.asarray(broken(x, y, z), f32), full)
        c = np.broadcast_to(np.asarray(cast(x, y, z), f32), full)
        reach = 3.6 * rough + 2.2 * stone + spall
        near = (np.abs(b) < reach + 2 * self.step) & (c < 2.5 * self.step + 1)
        i = np.nonzero(near)
        p = np.stack([self.axes[a][i[a]] for a in range(3)], -1)
        db, dc, s = b[near].astype(f32), c[near].astype(f32), self.seed
        db = db + rough * (1.5 * noise(p, 26, s + 1, 2) + facets(p, facet, s + 2, .55, .30) + bumps * noise(p, coarse * 1.7, s + 3, 2))
        if facet > 5:
            db = db + rough * facets(p, facet * .40, s + 5, .7, .30)
        if stone:
            out, hollow = stones(p, 3.6 * stone, 1.55 * stone, s + 4)
            db = np.maximum(np.minimum(db, np.maximum(out, db - .42 * stone)), np.minimum(-np.minimum(hollow, 9), db + .40 * stone))
        # The edge towards a cast face chips off: deep in places, hardly at all in others.
        chip = np.clip(.55 + .9 * noise(p, 19, s + 6, 2), 0, 1.6) * spall + .35 * noise(p, 3.1, s + 7)
        db = np.maximum(db, (db + dc) * .74 + chip * .62)
        d = np.maximum(b, c).astype(f32)
        d[near] = np.maximum(db, dc)
        if skin is not None:
            d = np.maximum(d, skin(x, y, z))
        d[[0, -1]], d[:, [0, -1]], d[:, :, [0, -1]] = 1, 1, 1
        v, f, _, _ = measure.marching_cubes(d, 0.0, spacing=(self.step,) * 3)
        v = v + self.lo
        a, q, r = v[f[:, 0]], v[f[:, 1]], v[f[:, 2]]
        if np.einsum("ij,ij->", a - v.mean(0), np.cross(q - v.mean(0), r - v.mean(0))) < 0:
            f = f[:, ::-1]
        self.v, self.f = biggest(v, f)
        self.cast_at = cast
        return self

    def thin(self, count):
        if len(self.f) > count:
            v, f = fast_simplification.simplify(self.v.astype(f32), self.f.astype(np.int32), target_count=int(count), agg=5)
            keep = (f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 0] != f[:, 2])
            self.v, self.f = biggest(v.astype(float), f[keep])
        return self

    def flat(self, tolerance=None):
        """For each triangle whether it lies on a cast face."""
        t = self.v[self.f]
        c = np.stack([np.asarray(self.cast_at(*[t[:, k, a] for a in range(3)])) for k in range(3)])
        return (np.abs(c) < (tolerance or self.step * .55)).all(0)

    def put(self, kit, count, face="Face", broken="Break", node="", turn=None, split=None):
        """Thins the piece and hands it to the kit. split(points of the middles) can name another slot for cast triangles."""
        self.thin(count)
        flat = self.flat()
        slots = np.where(flat, face, broken).astype(object)
        if split is not None:
            mid = self.v[self.f].mean(1)
            other = split(mid, normals(self.v, self.f), flat)
            slots = np.where(other != "", other, slots)
        return put(kit, self.v, self.f, slots, node=node, turn=turn, seed=self.seed)


def normals(v, f):
    n = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)


def biggest(v, f):
    """Drops crumbs that hang in the air beside the piece."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    e = np.concatenate([f[:, :2], f[:, 1:]])
    count, shell = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(len(v), len(v))), directed=False)
    if count > 1:
        best = np.bincount(shell[f[:, 0]], minlength=count).argmax()
        f = f[shell[f[:, 0]] == best]
        used, back = np.unique(f, return_inverse=True)
        v, f = v[used], back.reshape(-1, 3)
    return v, f


def around(v, f, n, times=6):
    """The way each triangle's neighbourhood looks, so that its picture is laid on from the same side as theirs."""
    out = np.zeros_like(v)
    for k in range(3):
        np.add.at(out, f[:, k], n)
    for _ in range(times):
        mean = out[f].mean(1)
        out = np.zeros_like(v)
        for k in range(3):
            np.add.at(out, f[:, k], mean)
        out /= np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-9)
    return out[f].mean(1)


def put(kit, v, f, slots, node="", turn=None, seed=1, along=None):
    """Triangles as one object of the kit: pictures laid on from the side a triangle looks to, the same cm on every piece."""
    r = np.random.default_rng(seed + 77)
    if turn is not None:
        m = np.array(turn)
        v = v @ m[:3, :3].T + m[:3, 3]
        shifted = np.linalg.inv(m)
    n = normals(v, f)
    side = np.abs(around(v, f, n)).argmax(1)
    names = list(dict.fromkeys(slots.tolist()))
    tiles = np.array([kit.slots[s]["tile"] or 100 for s in names], float)
    which = np.array([names.index(s) for s in slots])
    place = v[f] if turn is None else (v @ shifted[:3, :3].T + shifted[:3, 3])[f]
    if turn is not None:
        n0 = normals(v @ shifted[:3, :3].T + shifted[:3, 3], f)
        side = np.abs(around(v, f, n0)).argmax(1)
    u_axis, v_axis = np.array([1, 0, 0])[side], np.array([2, 2, 1])[side]
    shift = r.uniform(0, 1, (3, 2))[side]
    rows = np.arange(len(f))
    uv = np.stack([place[rows, :, :][np.arange(len(f))[:, None], np.arange(3)[None], u_axis[:, None]],
                   place[np.arange(len(f))[:, None], np.arange(3)[None], v_axis[:, None]]], -1) / tiles[which][:, None, None] + shift[:, None]
    return solid(kit, v, f, which, names, uv, node)


def solid(kit, v, f, which, names, uv, node=""):
    """v in cm in the layout's axes, uv (triangles, 3, 2). Goes into the kit as it is."""
    mesh = bpy.data.meshes.new("part")
    q = np.stack([v[:, 0], -v[:, 1], v[:, 2]], -1) / 100
    g = f[:, ::-1]
    mesh.from_pydata(q.tolist(), [], g.tolist())
    layer = mesh.uv_layers.new(name="UVMap")
    layer.data.foreach_set("uv", uv[:, ::-1].astype(f32).ravel())
    for s in names:
        mesh.materials.append(bpy.data.materials.get(s) or bpy.data.materials.new(s))
    mesh.polygons.foreach_set("material_index", np.asarray(which, np.int32))
    mesh.polygons.foreach_set("use_smooth", np.ones(len(f), bool))
    mesh.validate()
    o = bpy.data.objects.new("part", mesh)
    bpy.context.scene.collection.objects.link(o)
    kit.take([o], node=node)
    return o


# ---------------------------------------------------------------- steel

def bend(start, way, long, r, droop=.35, wild=.5, points=9, hook=0.0):
    """The run of a bar that sticks out of a break and was bent when the piece came down. droop: how far it hangs."""
    p, d = np.array(start, float), np.array(way, float) / np.linalg.norm(way)
    aside = np.cross(d, [0, 0, 1.0])
    aside = aside / max(np.linalg.norm(aside), 1e-6)
    curl, kink, out = r.normal(0, wild), r.integers(1, max(points - 2, 2)), [p.copy()]
    for k in range(points - 1):
        s = long / (points - 1)
        d = d + (aside * curl * .22 + np.array([0, 0, -droop * .30])) * (2.4 if k == kink else 1) * r.uniform(.3, 1.4)
        if hook and k > points - 5:
            d = d + np.array([0, 0, hook * .5]) + aside * hook * .2
        d /= np.linalg.norm(d)
        p = p + d * s
        out.append(p.copy())
    return np.array(out)


def smooth_run(points, every=2.2):
    """More points on a soft line through the given ones."""
    a = np.asarray(points, float)
    if len(a) < 3:
        return a
    ends = np.concatenate([[2 * a[0] - a[1]], a, [2 * a[-1] - a[-2]]])
    out = []
    for i in range(1, len(ends) - 2):
        p0, p1, p2, p3 = ends[i - 1:i + 3]
        for t in np.linspace(0, 1, max(int(np.linalg.norm(p2 - p1) / every), 1), endpoint=False):
            out.append(.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3))
    return np.array(out + [a[-1]])


def tube(points, radius, sides=8, around_cm=5.0, along_cm=20.0, shift=0.0, flat=1.0):
    """Vertices, triangles and texture coordinates of a round bar with closed ends."""
    a = np.asarray(points, float)
    d = np.gradient(a, axis=0)
    d /= np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-9)
    up = np.cross(d[0], [.31, .52, .8])
    v, f, uv = [], [], []
    far = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(a, axis=0), axis=1))])
    for i in range(len(a)):
        up = up - d[i] * (up @ d[i])
        up /= np.linalg.norm(up)
        side = np.cross(d[i], up)
        w = np.linspace(0, 2 * np.pi, sides, endpoint=False)
        v.append(a[i] + radius * (np.cos(w)[:, None] * up + np.sin(w)[:, None] * side * flat))
    v = np.concatenate(v)
    k = np.arange(sides)
    for i in range(len(a) - 1):
        p, q = i * sides + k, i * sides + (k + 1) % sides
        f += [np.stack([p, q, q + sides], -1), np.stack([p, q + sides, p + sides], -1)]
        u0, u1, v0, v1 = k / sides, (k + 1) / sides, far[i] / along_cm + shift, far[i + 1] / along_cm + shift
        o = np.ones(sides)
        uv += [np.stack([np.stack([u0, o * v0], -1), np.stack([u1, o * v0], -1), np.stack([u1, o * v1], -1)], 1),
               np.stack([np.stack([u0, o * v0], -1), np.stack([u1, o * v1], -1), np.stack([u0, o * v1], -1)], 1)]
    for ring, flip in ((0, True), ((len(a) - 1) * sides, False)):
        t = np.stack([np.full(sides - 2, ring), ring + k[1:-1], ring + k[2:]], -1)
        f.append(t[:, ::-1] if flip else t)
        uv.append(np.tile(np.array([[[.1, .1], [.15, .1], [.15, .15]]]) + shift, (sides - 2, 1, 1)))
    return v, np.concatenate(f), np.concatenate(uv)


def bars(kit, runs, radius=.8, slot="Bar", node="", sides=8, every=2.6, seed=1):
    """Bars along the given lines of points."""
    r = np.random.default_rng(seed)
    vs, fs, uvs, start = [], [], [], 0
    for k, run in enumerate(runs):
        rad = radius[k] if isinstance(radius, (list, tuple, np.ndarray)) else radius
        v, f, uv = tube(smooth_run(run, every), rad, sides, shift=r.random())
        vs, fs, uvs, start = vs + [v], fs + [f + start], uvs + [uv], start + len(v)
    if not vs:
        return None
    f = np.concatenate(fs)
    return solid(kit, np.concatenate(vs), f, np.zeros(len(f), int), [slot], np.concatenate(uvs), node)


def net(outline, z, seed, spacing=17.0, long=(14, 60), chance=.7, inside=14.0, droop=.35, wild=.5):
    """The mat of bars in a slab: where each one leaves the outline, and how it goes on from there."""
    r = np.random.default_rng(seed)
    a, runs = np.asarray(outline), []
    for axis in (0, 1):
        lo, hi = a[:, 1 - axis].min(), a[:, 1 - axis].max()
        for at in np.arange(lo + spacing * .5, hi, spacing) + r.uniform(-2, 2):
            cuts = []
            for i in range(len(a)):
                p, q = a[i], a[(i + 1) % len(a)]
                if (p[1 - axis] - at) * (q[1 - axis] - at) < 0:
                    t = (at - p[1 - axis]) / (q[1 - axis] - p[1 - axis])
                    cuts.append(p[axis] + (q[axis] - p[axis]) * t)
            if len(cuts) < 2:
                continue
            for place, sign in ((min(cuts), -1), (max(cuts), 1)):
                if r.random() > chance:
                    continue
                start = np.array([0, 0, z + axis * 1.6 - .8])
                start[axis], start[1 - axis] = place - sign * inside, at + r.uniform(-1.5, 1.5)
                way = np.zeros(3)
                way[axis] = sign
                reach = r.uniform(*long) * (1 if r.random() > .2 else 1.7)
                run = bend(start + way * inside, way + r.normal(0, .12, 3), reach, r, droop, wild)
                runs.append(np.concatenate([[start], run]))
    return runs
