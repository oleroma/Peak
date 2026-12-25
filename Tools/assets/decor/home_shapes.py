"""What homes and hotel rooms need and nobody offers: beds with their bedding, curtains, lamps, wardrobes, radiators. One function
each, in centimetres and in the coordinates of CityLayout.h (z up, y towards whoever uses the thing). decor.py bakes them.

Three tools stand at the beginning. `Cloth` lays, hangs and throws cloth: a grid of points that keep their distances, fall and
are pushed out of what is in their way. `Soft` is a Shape that bakes itself: cloth is laid fine and shown by few triangles, its
folds go into the normal map, and lamps get a picture of the light on their shades. `waves` and `creases` make the small disorder.
"""
import math
import os
import pathlib
import random
import tempfile

import bmesh
import bpy
import mathutils
import numpy as np
from mathutils.bvhtree import BVHTree
from PIL import Image, ImageDraw, ImageFile, ImageFilter

import props_lib as lib
from props_lib import Look, Shape
from props_shapes import BLACK, CHROME, STEEL, STEEL_X, painted

ImageFile.MAXBLOCK = 1 << 23  # or Pillow gives up on small pictures full of fibres
PLAIN = ("Glass", "Mirror")  # slots without pictures, their numbers stand in home.json


# ---------------------------------------------------------------- noise on a grid


def waves(shape, size, seed, stretch=1.0, turn=0.0, wide=0.45):
    """Smooth noise with mean 0 and deviation 1. `size` is the length of a wave in cells, `stretch` draws it out along `turn`."""
    fy, fx = np.fft.fftfreq(shape[0])[:, None], np.fft.rfftfreq(shape[1])[None]
    c, s = math.cos(turn), math.sin(turn)
    f = np.hypot((fx * c + fy * s) * stretch, fy * c - fx * s) * size
    n = np.fft.irfft2(np.fft.rfft2(np.random.default_rng(seed).standard_normal(shape)) * np.exp(-(((f - 1) / wide) ** 2)), shape)
    return n / max(n.std(), 1e-9)


def creases(shape, size, seed, sharp=0.22, **more):
    """Thin winding ridges from 0 to 1, as a sheet keeps them that somebody lay on."""
    return np.exp(-((waves(shape, size, seed, **more) / sharp) ** 2)) * np.clip(0.5 + 0.5 * waves(shape, size * 1.7, seed + 99), 0, 1.3)


def double(a, axis):
    """A point between every two along an axis, on a smooth curve."""
    a = np.moveaxis(a, axis, 0)
    more = np.concatenate([2 * a[:1] - a[1:2], a, 2 * a[-1:] - a[-2:-1]])
    out = np.empty((2 * len(a) - 1, *a.shape[1:]), a.dtype)
    out[::2], out[1::2] = a, (9 * (a[:-1] + a[1:]) - (more[:-3] + more[3:])) / 16
    return np.moveaxis(out, 0, axis)


def finer(a, times=1):
    for _ in range(times):
        a = double(double(a, 0), 1)
    return a


def normals(p):
    """Unit normals of a grid of points: along u x v."""
    n = np.cross(np.gradient(p, axis=1), np.gradient(p, axis=0))
    return n / np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-9)


# ---------------------------------------------------------------- cloth


def block(lo, hi, r=2.0):
    """A box with round edges that cloth cannot enter: gives the distance of points and the way out."""
    lo, hi = np.array(lo, float), np.array(hi, float)
    c, h = (lo + hi) / 2, (hi - lo) / 2 - r

    def far(p):
        q = p - c
        side = np.where(q < 0, -1.0, 1.0)
        q = np.abs(q) - h
        m = np.maximum(q, 0)
        out = np.sqrt((m * m).sum(-1))
        most = q.argmax(-1)
        n = np.where(out[..., None] > 1e-6, m / np.maximum(out, 1e-6)[..., None], np.eye(3)[most]) * side
        return out + np.minimum(np.take_along_axis(q, most[..., None], -1)[..., 0], 0) - r, n

    return far


def ground(z=0.0):
    return lambda p: (p[..., 2] - z, np.broadcast_to(np.array([0, 0, 1.0]), p.shape))


def egg(c, radii):
    c, radii = np.array(c, float), np.array(radii, float)

    def far(p):
        q = p - c
        k = np.sqrt(((q / radii) ** 2).sum(-1)) + 1e-9
        n = q / radii**2
        return (k - 1) * np.sqrt((q * q).sum(-1)) / k, n / np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-9)

    return far


def bar(a, b, r):
    a, b = np.array(a, float), np.array(b, float)

    def far(p):
        t = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
        q = p - (a + t[..., None] * (b - a))
        l = np.sqrt((q * q).sum(-1)) + 1e-9
        return l - r, q / l[..., None]

    return far


class Cloth:
    """A sheet of points [row, column] that keep their distances. Rows go along v, columns along u."""

    def __init__(self, points, du, dv, thick=1.0, squash=0.35, shear=0.35, bend=0.08, bulk=0.0, rub=0.5):
        self.P = np.array(points, np.float64)
        self.Q, self.free = self.P.copy(), np.ones(self.P.shape[:2])
        self.du, self.dv, self.thick, self.squash, self.shear, self.bend, self.bulk, self.rub = du, dv, thick, squash, shear, bend, bulk, rub
        self.solids, self.sewn = [], None
        self._pairs()

    def _pairs(self):
        ny, nx = self.free.shape
        every = slice(None)
        self.threads, self.braces, self.bends, self.bulks = [], [], [], []
        for s in (0, 1):
            self.threads.append(((every, slice(s, nx - 1, 2)), (every, slice(s + 1, nx, 2)), self.du))
            self.threads.append(((slice(s, ny - 1, 2), every), (slice(s + 1, ny, 2), every), self.dv))
            rest = math.hypot(self.du, self.dv)
            self.braces.append(((slice(0, ny - 1), slice(s, nx - 1, 2)), (slice(1, ny), slice(s + 1, nx, 2)), rest))
            self.braces.append(((slice(1, ny), slice(s, nx - 1, 2)), (slice(0, ny - 1), slice(s + 1, nx, 2)), rest))
        for k, to in ((2, self.bends), (4, self.bulks)):
            for s in range(2 * k):
                if nx > k + s:
                    to.append(((every, slice(s, nx - k, 2 * k)), (every, slice(s + k, nx, 2 * k)), k * self.du * 0.985))
                if ny > k + s:
                    to.append(((slice(s, ny - k, 2 * k), every), (slice(s + k, ny, 2 * k), every), k * self.dv * 0.985))

    def _pull(self, pairs, longer, shorter):
        P, F = self.P, self.free
        for a, b, rest in pairs:
            A, B, fa, fb = P[a], P[b], F[a], F[b]
            d = B - A
            l = np.sqrt((d * d).sum(-1)) + 1e-9
            k = (l - rest) / l * np.where(l > rest, longer, shorter) / np.maximum(fa + fb, 1e-9)
            A += d * (k * fa)[..., None]
            B -= d * (k * fb)[..., None]

    def collide(self, rub=False):
        for far in self.solids:
            d, n = far(self.P)
            deep = self.thick / 2 - d
            hit = (deep > 0) & (self.free > 0)
            if hit.any():
                self.P[hit] += n[hit] * deep[hit][:, None]
                if rub:
                    self.Q[hit] += (self.P[hit] - self.Q[hit]) * self.rub

    def apart(self, reach=None):
        """Keeps layers of the cloth from passing through each other."""
        r = reach or self.thick
        ny, nx = self.free.shape
        P = self.P.reshape(-1, 3)
        near = int(math.ceil(r / min(self.du, self.dv))) + 1
        cell = np.floor((P - P.min(0)) / r).astype(np.int64)
        X, Y = cell[:, 0].max() + 3, cell[:, 1].max() + 3
        key = cell[:, 0] + 1 + X * (cell[:, 1] + 1 + Y * (cell[:, 2] + 1))
        order = np.argsort(key, kind="stable")
        ks = key[order]
        move, count = np.zeros_like(P), np.zeros(len(P))
        steps = [(x, y, z) for z in (-1, 0, 1) for y in (-1, 0, 1) for x in (-1, 0, 1) if (z, y, x) >= (0, 0, 0)]
        for x, y, z in steps:
            want = key + x + X * (y + Y * z)
            a, b = np.searchsorted(ks, want, "left"), np.searchsorted(ks, want, "right")
            n = b - a
            if not n.any():
                continue
            i = np.repeat(np.arange(len(P)), n)
            j = order[np.repeat(a - np.concatenate([[0], np.cumsum(n)[:-1]]), n) + np.arange(n.sum())]
            ok = (np.abs(i // nx - j // nx) > near) | (np.abs(i % nx - j % nx) > near)
            if (x, y, z) == (0, 0, 0):
                ok &= i < j
            i, j = i[ok], j[ok]
            d = P[j] - P[i]
            l = np.sqrt((d * d).sum(-1)) + 1e-9
            ok = l < r
            i, j, d, l = i[ok], j[ok], d[ok], l[ok]
            push = d * ((r - l) / l * 0.5)[:, None]
            np.add.at(move, i, -push)
            np.add.at(move, j, push)
            np.add.at(count, i, 1)
            np.add.at(count, j, 1)
        P += move / np.maximum(count, 1)[:, None] * self.free.reshape(-1, 1)

    def run(self, steps, rounds=14, drag=0.03, weight=1.0, hold=None, push=None, layers=3):
        for t in range(steps):
            v = (self.P - self.Q) * (1 - drag)
            self.Q = self.P.copy()
            v[..., 2] -= 0.27 * weight
            if push is not None:
                v += push(self, t / steps)
            self.P += v * self.free[..., None]
            if hold:
                hold(self, t / max(1, steps - 1))
            for i in range(rounds):
                if self.bulk and i % 3 == 0:
                    self._pull(self.bulks, 0.0, self.bulk)
                if self.bend:
                    self._pull(self.bends, 0.0, self.bend)
                self._pull(self.braces, self.shear, self.shear * self.squash)
                self._pull(self.threads, 1.0, self.squash)
                if self.sewn:
                    self.sewn(self)
                if i % 2:
                    self.collide()
            if layers and t % layers == 0:
                self.apart()
            self.collide(True)
        return self

    def finer(self):
        """The same sheet with twice as many points, to go on with."""
        self.P, self.Q = finer(self.P), finer(self.Q)
        self.free = np.clip(np.round(finer(self.free)), 0, 1)
        self.du, self.dv = self.du / 2, self.dv / 2
        self._pairs()
        return self

    def rest(self):
        """Where each point lies on the flat sheet, in centimetres."""
        ny, nx = self.free.shape
        u, v = np.meshgrid(np.arange(nx) * self.du, np.arange(ny) * self.dv)
        return np.stack([u, v], -1)


# ---------------------------------------------------------------- a shape that bakes itself


def _mesh(name, points, faces, uv, material, tint=(1, 1, 1), more=()):
    """A mesh in Blender's axes from points in ours, all smooth. `uv`, per point or per corner of a face, becomes the way of the
    threads and, in the layers named by `more`, the place in the picture."""
    mesh = bpy.data.meshes.new(name)
    p = np.asarray(points, np.float64).reshape(-1, 3) * (0.01, -0.01, 0.01)
    faces = np.asarray(faces, np.int32)
    mesh.vertices.add(len(p))
    mesh.vertices.foreach_set("co", p.ravel())
    mesh.loops.add(faces.size)
    mesh.loops.foreach_set("vertex_index", faces.ravel())
    mesh.polygons.add(len(faces))
    mesh.polygons.foreach_set("loop_start", np.arange(0, faces.size, faces.shape[1]))
    mesh.update(calc_edges=True)
    mesh.polygons.foreach_set("use_smooth", np.ones(len(faces), bool))
    uv = np.asarray(uv, np.float32).reshape(-1, 2)
    corner = uv[faces.ravel()] if len(uv) == len(p) else uv
    for layer in ("src", *more):
        mesh.uv_layers.new(name=layer).uv.foreach_set("vector", corner.ravel())
    colour = mesh.color_attributes.new("tint", "FLOAT_COLOR", "CORNER")
    colour.data.foreach_set("color", np.tile(np.float32((*tint, 0.0)), faces.size))
    mesh.materials.append(bpy.data.materials.get(material) or bpy.data.materials.new(material))
    o = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(o)
    return o


def _quads(ny, nx, flip=False):
    i = np.arange(ny * nx).reshape(ny, nx)
    f = np.stack([i[:-1, :-1], i[:-1, 1:], i[1:, 1:], i[1:, :-1]], -1).reshape(-1, 4)
    return f if flip else f[:, ::-1]  # the turned y axis mirrors everything


def _number(o, name, value, domain="FACE"):
    a = o.data.attributes.get(name) or o.data.attributes.new(name, "INT", domain)
    a.data.foreach_set("value", np.full(len(a.data), value, np.int32) if np.isscalar(value) else np.asarray(value, np.int32))


def _numbers(o, name):
    a = o.data.attributes[name]
    out = np.empty(len(a.data), np.int32)
    a.data.foreach_get("value", out)
    return out


def _copy(o):
    c = o.copy()
    c.data = o.data.copy()
    bpy.context.scene.collection.objects.link(c)
    return c


def _keep(o, wanted):
    """Only the faces of the mask stay."""
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[bm.faces[i] for i in np.flatnonzero(~wanted)], context="FACES")
    bm.to_mesh(o.data)
    bm.free()
    return o


def mended(a, bad=None, empty=None):
    """Rays that found no fine surface leave black spots, or the colour `empty` that was there before: they take the colour of
    what is around them. So do those of `bad`, which began behind the next layer of the cloth."""
    hole = (a == 0).all(-1)
    if empty is not None:
        hole |= (np.abs(a.astype(np.int16) - np.array(empty, np.int16)) <= 1).all(-1)
    if bad is not None:
        hole |= bad
    if hole.any():
        for blur in (2, 5, 12, 30, 80):
            w = np.asarray(Image.fromarray(np.where(hole, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(blur)), np.float32) / 255
            near = np.asarray(Image.fromarray(np.where(hole[..., None], 0, a).astype(np.uint8)).filter(ImageFilter.GaussianBlur(blur)), np.float32)
            now = hole & (w > 0.12)
            a = a.copy()
            a[now] = (near[now] / w[now][:, None]).clip(1, 255)
            hole &= ~now
    return Image.fromarray(a)


class Soft(Shape):
    def __init__(self, seed=1, ground_blocks=True):
        super().__init__(seed)
        self.fine, self.under, self.share, self.light, self.floor = {}, {}, {}, {}, ground_blocks
        self.keep_all = set()

    def add(self, bm, material, facing=None, **more):
        """As in Shape. `facing` gives the way that a face at a point has to look: open shells do not know their outside."""
        o = super().add(bm, material, **more)
        if facing:
            bm = bmesh.new()
            bm.from_mesh(o.data)
            wrong = []
            for f in bm.faces:
                c, n = f.calc_center_median() * 100, f.normal
                want = facing((c.x, -c.y, c.z))
                if n.x * want[0] - n.y * want[1] + n.z * want[2] < 0:
                    wrong.append(f)
            bmesh.ops.reverse_faces(bm, faces=wrong)
            bm.to_mesh(o.data)
            bm.free()
        return o

    def cloth(self, P, uv, material, thick=0.5, tris=2400, front=1, rough=None, detail=2, share=1.0, node="", tint=(1, 1, 1), back=True, shift=None, cut=None):
        """A sheet from a grid of points. `uv` are centimetres on the flat sheet, `thick` a number or one per point, `front` the
        side of the normal (u x v) that the picture shows, `rough` small folds as a function of the shape of the fine grid, `cut` the points of the grid that are torn away."""
        P, uv = np.asarray(P, float), np.asarray(uv, float)
        t = np.broadcast_to(np.asarray(thick, float), P.shape[:2])
        shift = np.array(shift if shift is not None else (self.random.random() * 300, self.random.random() * 300))
        fp, ft, fuv = finer(P, detail), finer(t, detail), finer(uv, detail)
        out = ft / 2 + (rough(fp.shape[:2]) if rough else 0)
        fine = _mesh("fine", fp + normals(fp) * (out * front)[..., None], _quads(*fp.shape[:2], flip=front < 0), fuv + shift, material, tint)
        faces = _quads(*P.shape[:2], flip=front < 0)
        if cut is not None:  # ragged: these points and all faces at them are gone
            faces = faces[~cut.ravel()[faces].any(-1)]
        middle = _mesh("low", P, faces, uv, material, tint, more=("atlas",))
        wide = middle.data.uv_layers.new(name="thick")
        wide.uv.foreach_set("vector", np.stack([t.ravel()[faces.ravel()]] * 2, -1).astype(np.float32).ravel())
        lib.select([middle])
        want = tris / 2 if back else tris
        m = middle.modifiers.new("slim", "DECIMATE")
        m.ratio, m.use_collapse_triangulate = min(1.0, want / lib.triangles(middle)), True
        bpy.ops.object.modifier_apply(modifier="slim")
        o = self._shell(middle, material, tint, back)
        self.fine[o.name], self.share[o.name] = fine, share
        if back:  # what shows where the sheet is thrown over
            self.under[o.name] = _mesh("under", fp - normals(fp) * (out * front)[..., None], _quads(*fp.shape[:2], flip=front > 0), fuv + shift, material, tint)
        self.parts.setdefault(node, []).append(o)
        return o

    def _shell(self, middle, material, tint, back):
        """Two sides and a rim around the thinned sheet. Both sides use the same place in the picture."""
        mesh = middle.data
        mesh.calc_loop_triangles()
        n, l = len(mesh.vertices), len(mesh.loops)
        co, no, where, wide = np.empty(n * 3), np.empty(n * 3), np.empty(l * 2, np.float32), np.empty(l * 2, np.float32)
        mesh.vertices.foreach_get("co", co)
        mesh.vertices.foreach_get("normal", no)
        mesh.uv_layers["atlas"].uv.foreach_get("vector", where)
        mesh.uv_layers["thick"].uv.foreach_get("vector", wide)
        tri = np.array([t.vertices[:] for t in mesh.loop_triangles], np.int32)
        tl = np.array([t.loops[:] for t in mesh.loop_triangles], np.int32)
        co, no, where, wide = co.reshape(-1, 3), no.reshape(-1, 3), where.reshape(-1, 2), wide.reshape(-1, 2)
        t, uv = np.zeros(n), np.zeros((n, 2))
        t[tri.ravel()], uv[tri.ravel()] = wide[tl.ravel(), 0], where[tl.ravel()]
        up = co * 100 + no * t[:, None] / 2
        points, uvs, faces, side = up, uv, tri, np.zeros(len(tri), np.int32)
        if back:
            down = co * 100 - no * t[:, None] / 2
            edges = np.concatenate([tri[:, [0, 1]], tri[:, [1, 2]], tri[:, [2, 0]]])
            seen = {}
            for a, b in edges.tolist():
                seen[(a, b)] = seen.get((a, b), 0) + 1
            rim = [(a, b) for a, b in seen if (b, a) not in seen]
            strip = [(b, a, a + n) for a, b in rim] + [(b, a + n, b + n) for a, b in rim]  # `back` is 1 below and 2 on the rim
            points, uvs = np.concatenate([up, down]), np.concatenate([uv, uv])
            faces = np.concatenate([tri, tri[:, ::-1] + n, np.array(strip, np.int32).reshape(-1, 3)])
            side = np.concatenate([side, np.ones(len(tri), np.int32), np.full(len(strip), 2, np.int32)])
        bpy.data.objects.remove(middle)
        o = _mesh("cloth", points * (1, -1, 1), faces, uvs, material, tint, more=("atlas",))
        _number(o, "back", side)
        return o

    def body(self, points, faces, uv, material, tris, share=1.0, node="", tint=(1, 1, 1), fine_points=None):
        """A closed soft body such as a pillow: fine points for the picture, few triangles to show."""
        fine = _mesh("fine", points, faces, uv, material, tint)
        o = _mesh("body", points, faces, uv, material, tint, more=("atlas",))
        lib.select([o])
        m = o.modifiers.new("slim", "DECIMATE")
        m.ratio, m.use_collapse_triangulate = min(1.0, tris / lib.triangles(o)), True
        bpy.ops.object.modifier_apply(modifier="slim")
        _number(o, "back", 0)
        self.fine[o.name], self.share[o.name] = fine, share
        self.parts.setdefault(node, []).append(o)
        return o

    # ------------------------------------------------ baking

    def _hide(self, pieces):
        """Takes away what nobody can see: the mattress under the duvet, the back of cloth that lies on something."""
        if self.light:
            return  # a lamp is looked at from everywhere, also deep into its shade
        points, faces, owner, start = [], [], [], 0
        for k, (o, _) in enumerate(pieces):
            m = o.data
            co = np.empty(len(m.vertices) * 3, np.float32)
            m.vertices.foreach_get("co", co)
            points.append(co.reshape(-1, 3))
            faces += [[v + start for v in p.vertices] for p in m.polygons]
            start += len(m.vertices)
        points = np.concatenate(points)
        if self.floor:
            z = float(points[:, 2].min()) - 0.002
            points = np.concatenate([points, [[-9, -9, z], [9, -9, z], [9, 9, z], [-9, 9, z]]])
            faces.append([start, start + 1, start + 2, start + 3])
        tree = BVHTree.FromPolygons(points.tolist(), faces)
        ways = []
        for i in range(26):  # spread over a half sphere around z
            z = 1 - (i + 0.5) / 26 * 0.97
            a, r = i * 2.39996, math.sqrt(1 - z * z)
            ways.append((r * math.cos(a), r * math.sin(a), z))
        for o, _ in pieces:
            if o.name in self.keep_all:
                continue
            seen = np.zeros(len(o.data.polygons), bool)
            for p in o.data.polygons:
                n = p.normal
                side = n.orthogonal().normalized()
                up = n.cross(side)
                corners = [o.data.vertices[v].co for v in p.vertices]
                middle = p.center
                for spot in (middle, *(middle.lerp(c, 0.8) for c in corners)):
                    at = spot + n * 0.0015
                    if any(tree.ray_cast(at, side * x + up * y + n * z, 2.5)[0] is None for x, y, z in ways):
                        seen[p.index] = True
                        break
            if not seen.all():
                _keep(o, seen)

    def finish(self, name, looks, size, folder, numbers, samples=4, dirt_reach=14, quality=(88, 88, 84), margin=6):
        """Joins, unwraps and bakes everything. Returns the object and the pictures and numbers of each slot."""
        for node, parts in self.parts.items():
            if node not in PLAIN:
                for o in parts:
                    if o.data.attributes.get("back") is None:
                        _number(o, "back", 0)
        pieces = [(o, node) for node, parts in self.parts.items() if node not in PLAIN for o in parts]
        self._hide(pieces)
        pieces = [(o, node) for o, node in pieces if len(o.data.polygons)]
        slots = [name] + sorted({node for _, node in pieces if node})
        cloths, unders = {}, {}
        for i, (o, node) in enumerate(pieces):
            _number(o, "piece", i)
            _number(o, "slot", slots.index(node or name))
            if o.name in self.fine:
                cloths[i] = self.fine[o.name]
                if o.name in self.under:
                    unders[i] = self.under[o.name]
            else:
                o.data.uv_layers.new(name="atlas")
        share = np.array([self.share.get(o.name, 1.0) for o, _ in pieces])
        o = lib.join([o for o, _ in pieces], name)
        self._unwrap(o, share, cloths, max(size), margin)
        self._smooth(o, cloths)
        files = self._pictures(o, cloths, unders, looks, size, folder, name, samples, dirt_reach, quality, margin)
        which = _numbers(o, "slot")
        used = [i for i in range(len(slots)) if (which == i).any()]
        o.data.materials.clear()
        for i in used:
            o.data.materials.append(bpy.data.materials.new(slots[i]))
        o.data.polygons.foreach_set("material_index", np.array([used.index(i) for i in which], np.int32))
        o.data.uv_layers.remove(o.data.uv_layers["src"])
        o.data.uv_layers["atlas"].name = "UVMap"
        for a in list(o.data.color_attributes):
            o.data.color_attributes.remove(a)
        for word in ("back", "piece", "slot"):
            o.data.attributes.remove(o.data.attributes[word])
        plain = {k: v for k, v in files.items() if k != "emissive"}
        found = {slots[i]: dict(plain) for i in used}
        for slot in found:
            if slot != name:
                found[slot].update({"emissive": files["emissive"]} if slot == "Glow" and "emissive" in files else {}, **numbers.get(slot, {}))
        out = [o]
        for node in PLAIN:
            if self.parts.get(node):
                p = lib.join(self.parts[node], node)
                for layer in list(p.data.uv_layers):
                    p.data.uv_layers.remove(layer)
                p.data.uv_layers.new(name="UVMap")
                lib.one_material(p, node)
                lib.weigh(p)
                out.append(p)
                found[node] = dict(numbers.get(node, {"tint": [0.5, 0.6, 0.6], "roughness": 0.06, "metallic": 0.0}))
        for f in (*self.fine.values(), *self.under.values()):
            bpy.data.objects.remove(f)
        return lib.join(out, name), found

    def _unwrap(self, o, share, cloths, size, margin):
        mesh = o.data
        mesh.uv_layers.active = mesh.uv_layers["atlas"]
        lib.select([o])
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.mesh.quads_convert_to_tris(quad_method="BEAUTY", ngon_method="BEAUTY")
        bpy.ops.object.mode_set(mode="OBJECT")
        piece = _numbers(o, "piece")
        hard = ~np.isin(piece, list(cloths))
        if hard.any():
            bpy.context.tool_settings.mesh_select_mode = (False, False, True)
            mesh.vertices.foreach_set("select", np.zeros(len(mesh.vertices), bool))  # or edit mode selects everything again
            mesh.edges.foreach_set("select", np.zeros(len(mesh.edges), bool))
            mesh.polygons.foreach_set("select", hard)
            bpy.ops.object.mode_set(mode="EDIT")
            bpy.ops.uv.smart_project(angle_limit=math.radians(62), island_margin=0.002, area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
            bpy.ops.object.mode_set(mode="OBJECT")
        uv = np.empty(len(mesh.loops) * 2, np.float32)
        mesh.uv_layers["atlas"].uv.foreach_get("vector", uv)
        tri = uv.reshape(-1, 3, 2)
        k = 1.0
        if hard.any():
            area = np.empty(len(mesh.polygons), np.float32)
            mesh.polygons.foreach_get("area", area)
            a, b = tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]
            flat = np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]) / 2
            k = math.sqrt(max(flat[hard].sum(), 1e-9) / max(area[hard].sum(), 1e-9))
        scale = np.sqrt(share)[piece] * np.where(hard, 1.0, k / 100)
        shift = np.where(hard, 0, (piece + 1) * 7.0)  # sheets lie apart, or they would count as one island
        uv = (tri * scale[:, None, None] + shift[:, None, None]).astype(np.float32)
        mesh.uv_layers["atlas"].uv.foreach_set("vector", uv.ravel())
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.select_all(action="SELECT")
        bpy.ops.uv.pack_islands(margin=(margin + 2) / size, margin_method="FRACTION", rotate=True, scale=True, merge_overlap=True, shape_method="AABB" if len(mesh.polygons) > 9000 else "CONCAVE")
        bpy.ops.object.mode_set(mode="OBJECT")

    def _smooth(self, o, cloths):
        """Edges of boards stay sharp, cloth has none."""
        lib.select([o])
        bpy.ops.object.shade_smooth_by_angle(angle=math.radians(50))
        mesh = o.data
        sharp = mesh.attributes.get("sharp_edge")
        if sharp and cloths:
            soft = np.isin(_numbers(o, "piece"), list(cloths))
            edges = np.empty(len(mesh.loops), np.int32)
            mesh.loops.foreach_get("edge_index", edges)
            keep = np.empty(len(mesh.edges), bool)
            sharp.data.foreach_get("value", keep)
            keep[edges.reshape(-1, 3)[soft].ravel()] = False
            sharp.data.foreach_set("value", keep)
        m = o.modifiers.new("w", "WEIGHTED_NORMAL")
        m.keep_sharp, m.weight = True, 60
        bpy.ops.object.modifier_apply(modifier="w")

    def _pictures(self, o, cloths, unders, looks, size, folder, name, samples, dirt_reach, quality, margin):
        width, height = size
        scene = bpy.context.scene
        scene.cycles.samples, scene.cycles.use_denoising = samples, False
        scene.cycles.samples = samples if max(size) <= 1024 else 2
        kinds, bad = ["normal", "color", "orm"] + (["emissive"] if self.light else []), None
        images = {}
        for k in kinds:
            images[k] = bpy.data.images.new(k, width, height, alpha=False, float_buffer=False, is_data=k in ("orm", "normal"))
            images[k].generated_color = {"color": (0.4, 0.4, 0.4, 1), "orm": (1, 0.8, 0, 1), "normal": (0.5, 0.5, 1, 1), "emissive": (0, 0, 0, 1)}[k]
        piece, back = _numbers(o, "piece"), _numbers(o, "back")
        jobs = []
        hard = ~np.isin(piece, list(cloths))
        if hard.any():
            jobs.append((_keep(_copy(o), hard), None))
        for i, fine in cloths.items():
            if i in unders and ((piece == i) & (back == 1)).any():  # first, so that the upper side wins where both can be seen
                jobs.append((_keep(_copy(o), (piece == i) & (back == 1)), unders[i]))
            if ((piece == i) & (back == 0)).any():
                jobs.append((_keep(_copy(o), (piece == i) & (back == 0)), fine))
            else:
                fine.hide_render = True
        o.hide_render = True
        sockets = {}
        for m in {s.material for job, fine in jobs for s in (fine or job).material_slots if s.material}:
            colour, orm, bump = lib._nodes(m, looks[m.name], dirt_reach)
            t = m.node_tree
            emit, bsdf, out, target = (t.nodes.new(k) for k in ("ShaderNodeEmission", "ShaderNodeBsdfPrincipled", "ShaderNodeOutputMaterial", "ShaderNodeTexImage"))
            if not isinstance(bump, float):
                b = t.nodes.new("ShaderNodeBump")
                b.inputs["Distance"].default_value, b.inputs["Strength"].default_value = 0.01, 1.0
                t.links.new(bump, b.inputs["Height"])
                t.links.new(b.outputs[0], bsdf.inputs["Normal"])
            sockets[m.name] = (m, colour, orm, emit, bsdf, out, target, self._shine(t, self.light[m.name]) if m.name in self.light else (0.0, 0.0, 0.0))
        plate = bpy.data.materials.new("plate")
        plate.use_nodes = True
        plate_target = plate.node_tree.nodes.new("ShaderNodeTexImage")
        plate.node_tree.nodes.active = plate_target
        for job, fine in jobs:
            if fine:
                job.data.materials.clear()
                job.data.materials.append(plate)
                job.data.polygons.foreach_set("material_index", np.zeros(len(job.data.polygons), np.int32))
                job.hide_render = True
        files = {}
        for kind in kinds:
            plate_target.image = images[kind]
            for m, colour, orm, emit, bsdf, out, target, shine in sockets.values():
                t = m.node_tree
                target.image = images[kind]
                t.nodes.active = target
                if kind == "normal":
                    t.links.new(bsdf.outputs[0], out.inputs[0])
                    continue
                x = {"color": colour, "orm": orm, "emissive": shine}[kind]
                for l in list(emit.inputs[0].links):
                    t.links.remove(l)
                if isinstance(x, tuple):
                    emit.inputs[0].default_value = (*x, 1)
                else:
                    t.links.new(x, emit.inputs[0])
                t.links.new(emit.outputs[0], out.inputs[0])
            for job, fine in jobs:
                lib.select([job])
                more = {}
                if fine:
                    fine.select_set(True)
                    job.hide_render = False
                    more = dict(use_selected_to_active=True, cage_extrusion=self.cage, max_ray_distance=self.cage * 2.6)
                if kind == "normal":
                    bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT", margin=margin // 2, use_clear=False, **more)
                else:
                    bpy.ops.object.bake(type="EMIT", margin=margin // 2, use_clear=False, **more)
                if fine:
                    job.hide_render = True
            a = np.empty(width * height * 4, np.float32)
            images[kind].pixels.foreach_get(a)
            a = (a.reshape(height, width, 4)[::-1, :, :3] * 255 + 0.5).clip(0, 255).astype(np.uint8)
            if kind == "normal":  # no normal looks into the cloth
                bad = a[..., 2] < 118
            picture = mended(a, bad, {"color": (102, 102, 102), "orm": (255, 204, 0)}.get(kind) if cloths else None)
            if kind == "orm":  # few rays leave grain in the shadows
                r, g, b = picture.split()
                picture = Image.merge("RGB", (r.filter(ImageFilter.GaussianBlur(1.2)), g, b))
            files[kind] = lib.save(picture, folder, f"{name}_{kind}", dict(zip(("color", "normal", "orm", "emissive"), (*quality, 84)))[kind], 512 if kind == "emissive" else None)
        for job, _ in jobs:
            bpy.data.objects.remove(job)
        o.hide_render = False
        return files

    cage = 0.013  # metres between the coarse surface and where rays towards the fine one begin

    def _shine(self, tree, light):
        """How bright a shade is with the bulb at `at`: full where it is nearest, at distance `near`, and falling with the third power."""
        new, link = tree.nodes.new, tree.links.new
        at, near, least = light["at"], light["near"], light.get("least", 0.25)
        where = new("ShaderNodeNewGeometry").outputs["Position"]
        d = new("ShaderNodeVectorMath")
        d.operation = "DISTANCE"
        link(where, d.inputs[0])
        d.inputs[1].default_value = lib.place(at)
        k = new("ShaderNodeMath")
        k.operation = "DIVIDE"
        k.inputs[0].default_value = near / 100
        link(d.outputs["Value"], k.inputs[1])
        p = new("ShaderNodeMath")
        p.operation, p.inputs[1].default_value = "POWER", light.get("power", 3.0)
        link(k.outputs[0], p.inputs[0])
        r = new("ShaderNodeMapRange")
        r.clamp = True
        link(p.outputs[0], r.inputs[0])
        r.inputs[3].default_value, r.inputs[4].default_value = least, light.get("most", 1.0)
        c = new("ShaderNodeCombineColor")
        for i in range(3):
            link(r.outputs[0], c.inputs[i])
        return c.outputs[0]


# ---------------------------------------------------------------- looks


def fabric(colour, weave=0.0, rough=0.9, **more):
    return Look(colour, rough, **{"weave": weave, "vary": 0.035, "dirt": 0.22, "smudge": 0.04, "grit": 0.12, "grit_size": 0.3, **more})


def upright(picture):
    """The same picture turned by 90 degrees: in most veneers the grain runs across, our boxes want it along v."""
    turned_one = pathlib.Path(tempfile.gettempdir()) / f"peak_upright_{pathlib.Path(picture).stem}.png"
    if not turned_one.exists():
        part = turned_one.with_suffix(f".{os.getpid()}.png")
        Image.open(picture).convert("RGB").rotate(90, expand=True).save(part)
        part.replace(turned_one)
    return turned_one


def veneer(tex, name, tone="#ffffff", rough=0.5, cm=100, **more):
    return Look(tone, rough, picture=tex[name] if name == "oak" else upright(tex[name]), picture_cm=cm, **{"vary": 0.05, "dirt": 0.3, "smudge": 0.1, "grit": 0.05, "scratch": 0.15, **more})


LINEN = fabric("#d6d3cc", 0.16)
BRASS = Look("#b08d4e", 0.3, 1.0, vary=0.04, dirt=0.3, smudge=0.12)
BLACK_STEEL = Look("#1d1e20", 0.48, 0.0, grit=0.15, grit_size=0.2, vary=0.06, dirt=0.15)


# ---------------------------------------------------------------- beds


def turned(p, x=0, y=0, z=0, at=(0, 0, 0)):
    """Points turned around the axes (degrees, x first) and moved."""
    p = np.asarray(p, float)
    for axis, a in (("x", x), ("y", y), ("z", z)):
        if a:
            c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
            i, j = {"x": (1, 2), "y": (2, 0), "z": (0, 1)}[axis]
            q = p.copy()
            q[..., i], q[..., j] = p[..., i] * c - p[..., j] * s, p[..., i] * s + p[..., j] * c
            p = q
    return p + np.array(at, float)


def pillow(wide, deep, fill, seed, cells=30, steps=90, slack=1.03, head=None, sag=0.0, weight=0.5, bend=0.05):
    """Two sheets sewn together at their rims, filled and laid down: `fill` is the mean thickness in centimetres. `head` presses
    a dent: (x, y, depth). Returns the grids of its upper and lower side, centred, lying on z = 0."""
    nx, ny = cells + 1, max(8, round(cells * deep / wide)) + 1
    u, v = np.meshgrid(np.linspace(-0.5, 0.5, nx), np.linspace(-0.5, 0.5, ny))
    dome = np.sqrt(np.clip(1 - (2 * u) ** 4, 0, 1) * np.clip(1 - (2 * v) ** 4, 0, 1))
    r = np.random.default_rng(seed)
    sides = []
    for s in (1, -1):
        z = s * dome * fill * 0.5 + 0.15 * waves((ny, nx), 7, seed + s) + fill
        c = Cloth(np.stack([u * wide * 0.96, v * deep * 0.96, z], -1), wide * slack / (nx - 1), deep * slack / (ny - 1), thick=0.4, squash=0.45, shear=0.3, bend=bend)
        c.solids.append(ground(0))
        sides.append(c)
    top, low = sides
    rim = np.zeros((ny, nx), bool)
    rim[0], rim[-1], rim[:, 0], rim[:, -1] = True, True, True, True
    want = fill * (nx - 1) * (ny - 1)
    for t in range(steps):
        now = float((top.P[..., 2] - low.P[..., 2]).sum())
        p = np.clip((want - now) / want * 1.6, -0.3, 0.5)
        for c, s in ((top, 1), (low, -1)):
            push = normals(c.P) * s * p * (1 + sag * 2 * v)[..., None]
            c.run(1, rounds=8, weight=weight, drag=0.08, push=lambda *_: push, layers=0)
        if head and t > steps * 0.45:
            k = min(1, (t / steps - 0.45) / 0.3)
            peak = float(top.P[ny // 2, nx // 2, 2]) if t == int(steps * 0.45) + 1 else peak
            top.solids[1:] = [egg((head[0], head[1], peak + 9 - head[2] * k), (11, 9, 10))] if t < steps * 0.9 else []
        seam = (top.P[rim] + low.P[rim]) / 2
        top.P[rim] = low.P[rim] = seam
        cross = top.P[..., 2] - low.P[..., 2] < 0.3
        middle = (top.P[..., 2] + low.P[..., 2]) / 2
        cross &= ~rim
        top.P[cross, 2], low.P[cross, 2] = middle[cross] + 0.15, middle[cross] - 0.15
    return top.P, low.P


def add_pillow(s, sides, material, tris=700, place=lambda p: p, seed=1, detail=2, rough=0.1, share=1.0, uv=None, tint=(1, 1, 1)):
    """Puts a pillow, turned and moved by `place`, into the shape."""
    top, low = (finer(a, detail) for a in sides)
    ny, nx = top.shape[:2]
    wide, deep = float(np.ptp(sides[0][..., 0])), float(np.ptp(sides[0][..., 1]))
    edge = np.minimum(np.minimum(*np.meshgrid(np.arange(nx), np.arange(ny))), np.minimum(*np.meshgrid(np.arange(nx)[::-1], np.arange(ny)[::-1]))) / (2**detail)
    calm = np.clip(edge / 1.5, 0, 1)
    for k, a in enumerate((top, low)):
        a += normals(a) * ((1 - 2 * k) * calm * (rough * creases((ny, nx), 34, seed + k, 0.3) + rough * 0.8 * waves((ny, nx), 22, seed + 7 + k)))[..., None]
    n = ny * nx
    index = np.arange(n).reshape(ny, nx)
    under = index + n
    for part in ((0, slice(None)), (-1, slice(None)), (slice(None), 0), (slice(None), -1)):
        under[part] = index[part]
    f = _quads(ny, nx)
    faces = np.concatenate([f, under.ravel()[_quads(ny, nx, flip=True)]])
    u, v = np.meshgrid(np.linspace(0, wide, nx), np.linspace(0, deep, ny))
    flat = np.stack([u, v], -1).reshape(-1, 2) if uv is None else uv(np.stack([u / wide, v / deep], -1)).reshape(-1, 2)
    corners = np.concatenate([flat[f.ravel()], (flat + (wide + 9, 0))[_quads(ny, nx, flip=True).ravel()]])
    points = np.concatenate([top.reshape(-1, 3), low.reshape(-1, 3)])
    return s.body(place(points), faces, corners, material, tris, share=share, tint=tint)


def hem(shape, du, dv, thick, taper, least=0.5):
    """Thickness of a filled sheet: full in the middle, rounded off towards its rims."""
    ny, nx = shape
    x, y = np.meshgrid(np.arange(nx) * du, np.arange(ny) * dv)
    d = np.minimum(np.minimum(x, x[:, ::-1]), np.minimum(y, y[::-1]))
    k = np.clip(d / taper, 0, 1)
    return least + (thick - least) * np.sqrt(1 - (1 - k) ** 2)


def quilt(uv, step=34.0, deep=0.35):
    """The seams that keep the filling of a duvet in its place, as they show through the cover: 1 on a cushion, less on a seam."""
    k = np.abs(np.sin(np.pi * uv / step))
    return 1 - deep * (1 - np.minimum(k[..., 0], k[..., 1]) ** 0.6)


def oak_bed(s, half, long, top, head, wood="wood", leg=5.0):
    """A plain frame: four legs, three rails, a board at the head. The mattress lies between z = 28 and `top`."""
    back = 5.0
    s.box((-half - 4, 0, 0), (-half + 1, back, head), wood, 0.5, 2)
    s.box((half - 1, 0, 0), (half + 4, back, head), wood, 0.5, 2)
    n = 4
    for i in range(n):  # boards of the head
        z0, z1 = 40 + (head - 43) / n * i, 40 + (head - 43) / n * (i + 1) - 1.2
        s.box((-half + 0.6, 1.2, z0), (half - 0.6, 3.6, z1), wood, 0.4, 2, grain="x")
    s.box((-half - 4.6, -0.2, head - 2.5), (half + 4.6, back + 0.6, head), wood, 0.5, 2, grain="x")
    for x in (-half - 4, half + 1.4):
        s.box((x, back, 19), (x + 2.6, long + 9.5, 37), wood, 0.4, 2, grain="y")
    s.box((-half - 4, long + 8, 19), (half + 4, long + 10.8, 37), wood, 0.4, 2, grain="x")
    for x in (-half - 4, half - leg + 4):
        s.box((x, long + 5.4, 0), (x + leg, long + 10.8, 19.4), wood, 0.4, 2, taper=None)


# Blender's own cloth does the large folds: a duvet that somebody threw back, pillows with air in them, a blanket over an arm.


def _stop(o, friction=12.0):
    o.modifiers.new("stop", "COLLISION")
    o.collision.thickness_outer, o.collision.cloth_friction, o.collision.damping, o.collision.use_culling = 0.002, friction, 0.3, False
    return o


def stop_box(lo, hi, r=2.0, friction=12.0):
    """A box with round edges that Blender's cloth cannot enter."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1)
    for v in bm.verts:
        v.co = lib.place([a + (b - a) * (c + 0.5) for a, b, c in zip(lo, hi, (v.co.x, v.co.y, v.co.z))])
    if r:
        bmesh.ops.bevel(bm, geom=bm.edges[:], offset=r / 100, segments=3, profile=0.5, affect="EDGES")
    return _stopped(bm, friction)


def stop_egg(centre, radii, moves=(), friction=12.0):
    """An egg, perhaps one that moves: `moves` are (frame, centre)."""
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=3, radius=1)
    for v in bm.verts:
        v.co = mathutils.Vector((v.co.x * radii[0], v.co.y * radii[1], v.co.z * radii[2])) / 100
    o = _stopped(bm, friction)
    o.location = lib.place(centre)
    for frame, at in moves:
        o.location = lib.place(at)
        o.keyframe_insert("location", frame=frame)
    return o


def stop_points(points, faces, friction=12.0):
    bm = bmesh.new()
    vs = [bm.verts.new(lib.place(p)) for p in np.asarray(points, float).reshape(-1, 3)]
    for f in np.asarray(faces).tolist():
        bm.faces.new([vs[i] for i in f])
    return _stopped(bm, friction)


def _stopped(bm, friction):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new("stop")
    bm.to_mesh(mesh)
    bm.free()
    o = bpy.data.objects.new("stop", mesh)
    bpy.context.scene.collection.objects.link(o)
    return _stop(o, friction)


def settle(points, faces, rest=None, frames=80, solids=(), pins=None, gap=0.5, apart=None, stiff=15.0, bend=0.5, mass=0.3, damp=5.0, air=1.0, quality=5,
           pressure=0.0, gravity=1.0, shrink=0.0):
    """Lets Blender's cloth fall and returns where its points come to rest, in our axes. `rest` are the points of the flat sheet,
    `gap` and `apart` the distances to solids and to itself. The solids are gone afterwards."""
    scene = bpy.context.scene
    scene.frame_start, scene.frame_end = 1, frames
    scene.frame_set(1)
    to = lambda p: np.asarray(p, np.float64).reshape(-1, 3) * (0.01, -0.01, 0.01)
    mesh = bpy.data.meshes.new("sim")
    mesh.from_pydata(to(points).tolist(), [], np.asarray(faces).tolist())
    o = bpy.data.objects.new("sim", mesh)
    scene.collection.objects.link(o)
    m = o.modifiers.new("cloth", "CLOTH")
    c, k = m.settings, m.collision_settings
    if rest is not None:
        o.shape_key_add(name="Basis", from_mix=False)
        key = o.shape_key_add(name="rest", from_mix=False)
        key.data.foreach_set("co", to(rest).astype(np.float32).ravel())
        key.value = 0.0
        c.rest_shape_key = key
    if pins is not None:
        group = o.vertex_groups.new(name="pins")
        for i, w in enumerate(np.asarray(pins, float).ravel()):
            if w > 0:
                group.add([i], float(w), "REPLACE")
        c.vertex_group_mass = "pins"
    c.quality, c.mass, c.air_damping = quality, mass, air
    c.tension_stiffness = c.compression_stiffness = c.shear_stiffness = stiff
    c.bending_stiffness = bend
    c.tension_damping = c.compression_damping = c.shear_damping = damp
    c.shrink_min = shrink
    if pressure:
        c.use_pressure, c.uniform_pressure_force = True, pressure
    c.effector_weights.gravity = gravity
    k.use_collision, k.distance_min, k.collision_quality = True, gap / 100, 3
    k.use_self_collision = bool(apart)
    if apart:
        k.self_distance_min, k.self_friction = apart / 100, 8.0
    m.point_cache.frame_start, m.point_cache.frame_end = 1, frames
    for f in range(1, frames + 1):
        scene.frame_set(f)
    e = o.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
    out = np.empty(len(e.vertices) * 3, np.float32)
    e.vertices.foreach_get("co", out)
    bpy.data.objects.remove(o)
    for x in solids:
        bpy.data.objects.remove(x)
    return (out.reshape(-1, 3).astype(float) * (100, -100, 100)).reshape(np.asarray(points).shape)


def air_pillow(wide, deep, fill=3.0, seed=1, cell=2.2, dent=None, frames=45, plump=6.0):
    """A pillow, wrinkled along its seams and `fill` * 4.7 thick. `dent` is (x, y, depth) of the head that lay there. Two grids: upper, lower."""
    nx, ny = round(wide / cell) + 1, round(deep / cell) + 1
    u, v = np.meshgrid(np.linspace(-0.5, 0.5, nx), np.linspace(-0.5, 0.5, ny))
    dome = np.sqrt(np.clip(1 - (2 * u) ** 6, 0, 1) * np.clip(1 - (2 * v) ** 6, 0, 1))
    noise = waves((ny, nx), 6, seed) * 0.25
    # corners of a real pillow are drawn in
    k = 1 - 0.04 * (2 * u) ** 2 * (2 * v) ** 2
    top = np.stack([u * wide * k, v * deep * k, 6 + dome * plump + noise * dome], -1)
    low = np.stack([u * wide * k, v * deep * k, 6 - dome * plump + noise * dome], -1)
    faces, _, under = sewn(ny, nx)
    points = np.concatenate([top.reshape(-1, 3), low.reshape(-1, 3)])
    rest = np.concatenate([np.stack([u * wide, v * deep, 0 * u + 0.01], -1).reshape(-1, 3), np.stack([u * wide, v * deep, 0 * u - 0.01], -1).reshape(-1, 3)])
    keep = np.unique(faces)
    place_of = np.full(len(points), -1)
    place_of[keep] = np.arange(len(keep))
    out = settle(points[keep], place_of[faces], rest=rest[keep], frames=frames, solids=[stop_box((-90, -90, -30), (90, 90, 0), 0)], gap=0.3, stiff=15, bend=8.0, damp=10, pressure=3.6, gravity=0.25, mass=0.2, quality=6)
    low_z = out[:, 2].min()
    out[:, 2] = (out[:, 2] - low_z) * 4.7 * fill / np.ptp(out[:, 2])  # filled with down, not with air
    if dent:  # where a head lay
        x, y, deep_in = dent
        q = np.hypot((out[:, 0] - x) / 13, (out[:, 1] - y) / 11)
        high = out[:, 2] / out[:, 2].max()
        out[:, 2] += (1.6 * np.exp(-((q - 1.5) / 0.55) ** 2) - deep_in * np.exp(-(q**2) * 0.9)) * np.clip(high * 1.6 - 0.5, 0, 1)
    full = np.empty_like(points)
    full[keep] = out
    n = ny * nx
    edge = np.minimum(np.minimum(*np.meshgrid(np.arange(nx), np.arange(ny))), np.minimum(*np.meshgrid(np.arange(nx)[::-1], np.arange(ny)[::-1])))
    belly = (np.clip((edge - 1) / 6, 0, 1) ** 0.7 * 0.92)[..., None]  # the filling draws the cover smooth, only the seams pucker
    sides = []
    for a in (full[:n].reshape(ny, nx, 3), full[under.ravel()].reshape(ny, nx, 3)):
        for _ in range(9):
            b = a.copy()
            b[1:-1, 1:-1] = (a[:-2, 1:-1] + a[2:, 1:-1] + a[1:-1, :-2] + a[1:-1, 2:]) / 4
            a = a + (b - a) * belly
        sides.append(a)
    return sides[0], sides[1]


def sewn(ny, nx):
    """Faces of two grids that share their rim: (all faces, how many belong to the upper one, index of the lower points)."""
    n = ny * nx
    index = np.arange(n).reshape(ny, nx)
    under = index + n
    for part in ((0, slice(None)), (-1, slice(None)), (slice(None), 0), (slice(None), -1)):
        under[part] = index[part]
    f = _quads(ny, nx)
    return np.concatenate([f, under.ravel()[_quads(ny, nx, flip=True)]]), len(f), under


def duvet(half, y0, y1, top, wide, start, end, fold=None, squeeze=(0.0, 0.0), seed=1, cell=3.6, frames=50, turn=0.0, at=(0, 0), high=5.0, bumps=1.2, thick=4.0, solids=(), rails=5.0, ridge=(3.0, 0.4), gather=0.0, **more):
    """A duvet on a bed: `start` and `end` where it begins and ends on the flat bed, `fold` = (x, y, degrees, radius) the line where
    it is thrown back. Returns its points and their places on the flat sheet."""
    nx, ny = round(wide / cell) + 1, round((end - start) / cell) + 1
    u, v = np.meshgrid(np.linspace(0, wide, nx), np.linspace(0, end - start, ny))
    x, y, z = u - wide / 2, v + start, np.zeros_like(u)
    if fold:
        fx, fy, a, r = fold
        n = (math.sin(math.radians(a)), -math.cos(math.radians(a)))  # towards the head
        d = (x - fx) * n[0] + (y - fy) * n[1]
        k = np.clip(d, 0, math.pi * r) / r
        shift = np.where(d > 0, r * np.sin(k) - np.maximum(d - math.pi * r, 0) - d, 0)
        x, y, z = x + shift * n[0], y + shift * n[1], r * (1 - np.cos(k))
    cx, cy = 0.0, (y0 + y1) / 2
    near = np.exp(-((v / (end - start)) / 0.45) ** 2)  # the end that the hands held is gathered most
    x, y = cx + (x - cx) * (1 - squeeze[0] - gather * near), cy + (y - cy) * (1 - squeeze[1])
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    x, y = cx + (x - cx) * c - (y - cy) * s + at[0], cy + (x - cx) * s + (y - cy) * c + at[1]
    long = 1 + 1.6 * gather / 0.1 * near
    z = z + top + high + bumps * (long * waves(u.shape, 34 / cell, seed, stretch=ridge[0], turn=ridge[1]) + 0.35 * waves(u.shape, 18 / cell, seed + 1, stretch=1.6, turn=ridge[1] + 0.9)).clip(-1.6, 3)
    walls = [stop_box((-half, y0, top - 26), (half, y1, top), 4.5), stop_box((-400, -300, -10), (400, 500, 0.0), 0), stop_box((-half - 30, -12, 0), (half + 30, y0 - 3, top + 60), 1)]
    if rails:
        walls.append(stop_box((-half - rails, y0 - 4, 0), (half + rails, y1 + rails, top - 16), 1.5))
    P = settle(np.stack([x, y, z], -1), _quads(ny, nx), rest=np.stack([u, v, 0 * u], -1), frames=frames, solids=walls + list(solids), gap=thick * 0.45, apart=0.7, **{"stiff": 15, "bend": 22, "damp": 15, "quality": 4, **more})
    return P, np.stack([u, v], -1)


def lay_duvet(s, P, uv, material, thick=4.0, tris=3400, seed=1, share=1.1, step=40, rough=1.0, **more):
    t = hem(uv.shape[:2], uv[0, 1, 0] - uv[0, 0, 0], uv[1, 0, 1] - uv[0, 0, 1], thick, 8, 0.8) * quilt(uv, step, 0.3)
    return s.cloth(P, uv, material, t, tris, rough=lambda n: rough * (0.14 * creases(n, 56, seed) + 0.1 * waves(n, 40, seed + 1) + 0.05 * waves(n, 15, seed + 2)), share=share, **more)


def wrap(lo, hi, r, drop, cell=1.6, bump=None, zone=None):
    """The skin of a mattress: a sheet drawn over a box with round edges, `drop` centimetres down its sides. `bump` gives what
    stands out of it, from the places on the flat sheet. `zone` = (y0, y1) takes a strip only. Returns points, faces, places."""
    x0, x1, y0, y1 = lo[0] + r, hi[0] - r, lo[1] + r, hi[1] - r
    most = r * math.pi / 2 + drop - r
    a0, a1 = (y0 - most, y1 + most) if zone is None else zone
    nx, ny = int(round((x1 - x0 + 2 * most) / cell)) + 1, max(3, int(round((a1 - a0) / cell)) + 1)
    u, v = np.meshgrid(np.linspace(x0 - most, x1 + most, nx), np.linspace(a0, a1, ny))
    ex, ey = u - np.clip(u, x0, x1), v - np.clip(v, y0, y1)
    e = np.hypot(ex, ey) + 1e-9
    k = np.clip(np.minimum(e, most) / r, 0, math.pi / 2)
    out, down = r * np.sin(k), r * (1 - np.cos(k)) + np.maximum(np.minimum(e, most) - r * math.pi / 2, 0)
    P = np.stack([np.clip(u, x0, x1) + ex / e * out, np.clip(v, y0, y1) + ey / e * out, hi[2] - down], -1)
    if bump is not None:
        n = np.stack([ex / e * np.sin(k), ey / e * np.sin(k), np.cos(k)], -1)
        P += n * bump(np.stack([u, v], -1), e / most)[..., None]
    f = _quads(ny, nx)
    f = f[(e.ravel()[f] < most * 1.0001).any(-1)]
    used, back = np.unique(f, return_inverse=True)
    return P.reshape(-1, 3)[used], back.reshape(-1, 4), np.stack([u, v], -1).reshape(-1, 2)[used]


def slept(seed, deep=0.7):
    """Creases of a sheet that somebody lay on: drawn along the body, and pulled towards the corners."""
    def bump(uv, e):
        n = uv.shape[:2]
        calm = np.clip(1.15 - e, 0, 1)
        return deep * calm * (creases(n, 26, seed, 0.2, stretch=2.2, turn=0.5) + 0.7 * creases(n, 17, seed + 3, 0.18, stretch=2.6, turn=-0.7) + 0.35 * waves(n, 30, seed + 5)) + 0.12 * waves(n, 22, seed + 8, stretch=3, turn=1.57) * np.clip(e, 0, 1)
    return bump


def mattress(s, lo, hi, material, seed=1, deep=0.7, tris=900, r=5.0, share=1.0, drop=None):
    p, f, uv = wrap(lo, hi, r, drop or hi[2] - lo[2], bump=slept(seed, deep))
    return s.body(p, f, uv, material, tris, share=share)


def soft_bed(s, half, y1, head=108.0, cloth="cover", wing=6.0, thick=9.0):
    """An upholstered frame: a padded board at the head, a base with round edges, short feet."""
    s.box((-half - wing, 0, 6), (half + wing, thick, head), cloth, 3.0, 3)
    s.box((-half - 4, thick - 2, 12), (half + 4, y1 + 5, 35), cloth, 2.4, 3, grain="y")
    for x in (-half + 6, half - 10):
        for y in (16, y1 - 12):
            s.box((x, y, 0), (x + 4, y + 4, 12.5), "leg", 0.4, 2, taper=None)
    for x in (-half * 0.36, half * 0.36):  # seams of the board
        s.rod((x, thick - 0.05, 37), (x, thick - 0.05, head - 3), 0.32, cloth, 6, 0)


SHEETS = {"sheet": fabric("#cdcac3", 0.14), "duvet": fabric("#b7b1a6", 0.2), "pillow": fabric("#d2cfc8", 0.16), "case": fabric("#b7b1a6", 0.2)}


def bed_double_made(tex):
    s = Soft(101)
    half, y0, y1, top = 80.0, 8.0, 208.0, 50.0
    oak_bed(s, half, 200, top, 98)
    mattress(s, (-half + 0.3, y0, 26), (half - 0.3, y1, top), "sheet", 5, 0.25, 700)
    P, uv = duvet(half, y0, y1, top, 206, 58, 234, squeeze=(0.02, 0.012), seed=4, turn=0.7, bumps=0.55, thick=4.4, at=(1.5, 0), ridge=(4.0, 1.3))
    lay_duvet(s, P, uv, "duvet", 4.6, 3200, 5, 1.15)
    a, b = air_pillow(76, 48, 3.2, 11), air_pillow(76, 48, 2.8, 12)
    for x, sides, lean, turn, seed in ((-39, a, 74, 3, 1), (40, b, 72, -4, 2)):
        add_pillow(s, sides, "pillow", 620, lambda p: turned(p, x=lean, z=turn, at=(x, y0 + 13.5, top + 23)), seed)
    for x, sides, lean, turn, seed in ((-37, b, 38, -6, 3), (41, a, 35, 5, 4)):
        add_pillow(s, sides, "case", 620, lambda p: turned(p, x=lean, z=turn, at=(x, y0 + 36, top + 13)), seed)
    return s, {"wood": veneer(tex, "oak", "#d6d8d4", 0.5), **SHEETS}, (2048, 2048)


def bed_double_messy(tex):
    s = Soft(102)
    half, y0, y1, top = 80.0, 9.0, 209.0, 52.0
    soft_bed(s, half, y1)
    mattress(s, (-half + 0.3, y0, 28), (half - 0.3, y1, top), "sheet", 21, 0.9, 1300, share=1.1)
    P, uv = duvet(half, y0, y1, top, 208, 20, 228, fold=(10, 128, -27, 6.5), squeeze=(0.05, 0.05), gather=0.12, seed=9, turn=-6, bumps=1.7, thick=4.2, at=(-14, 6), ridge=(4.0, 1.15))
    lay_duvet(s, P, uv, "duvet", 4.2, 3900, 7, 1.2, rough=1.3)
    a, b = air_pillow(76, 50, 2.4, 21, dent=(4, -2, 7)), air_pillow(76, 50, 2.8, 22)
    add_pillow(s, a, "pillow", 700, lambda p: turned(p, x=9, z=-9, at=(37, y0 + 30, top + 0.6)), 5, rough=0.2)
    add_pillow(s, b, "case", 700, lambda p: turned(p, x=56, y=3, z=8, at=(-39, y0 + 22, top + 19)), 6, rough=0.2)
    return s, {"cover": fabric("#77736c", 0.24, 0.95), "leg": veneer(tex, "oak", "#a4a49c", 0.5), **SHEETS}, (2048, 2048)


def bed_single(tex):
    s = Soft(103)
    half, y0, y1, top = 45.0, 6.0, 206.0, 48.0
    for x in (-half - 4, half):  # white metal tube at head and foot
        for y, h in ((2.5, 92), (y1 + 3.5, 58)):
            s.rod((x + 2, y, 0.6), (x + 2, y, h), 1.6, "frame", 14, 0.3)
            s.lathe((x + 2, y, h), [(1.6, 0), (2.3, 0.6), (2.5, 2.0), (1.9, 3.4), (0, 4.0)], "frame", 14)
            s.lathe((x + 2, y, 0), [(0, 0), (2.0, 0), (2.0, 1.4), (1.6, 1.6)], "foot", 12)
    for y, levels in ((2.5, (52, 70, 88)), (y1 + 3.5, (36, 54))):
        for z in levels:
            s.rod((-half - 2, y, z), (half + 2, y, z), 1.1, "frame", 10, 0)
        for i in range(7):
            x = -half + 6.4 + i * (2 * half - 12.8) / 6
            s.rod((x, y, levels[0]), (x, y, levels[-1]), 0.6, "frame", 8, 0)
    for x in (-half - 2.6, half - 0.4):
        s.box((x, 3, 22), (x + 3.0, y1 + 3, 29), "frame", 0.5, 2, grain="y")
    s.box((-half + 0.4, 5, 24), (half - 0.4, y1, 28), "slats", 0.2, 1, grain="x")
    mattress(s, (-half + 0.3, y0, 28), (half - 0.3, y1, top), "sheet", 31, 0.8, 900)
    P, uv = duvet(half, y0, y1, top, 138, 34, 212, fold=(0, 94, 31, 6), squeeze=(0.05, 0.05), gather=0.12, seed=17, turn=7, bumps=1.6, thick=3.8, at=(13, -4), rails=2.6, ridge=(4.0, 1.9), solids=[stop_box((-half - 60, y1 + 0.6, 0), (half + 60, y1 + 14, 60), 0)])
    lay_duvet(s, P, uv, "duvet", 3.9, 3000, 15, 1.2, rough=1.2)
    a = air_pillow(72, 48, 2.5, 31, dent=(-3, 0, 7))
    add_pillow(s, a, "pillow", 700, lambda p: turned(p, x=12, z=7, at=(-3, y0 + 27, top + 1.2)), 9, rough=0.2)
    return s, {"frame": painted("#c9c7c0", 0.4, 0.1), "foot": BLACK, "slats": veneer(tex, "oak", "#c2c4be", 0.6), **SHEETS, "duvet": fabric("#b9bfc4", 0.2), "pillow": fabric("#c3c6c6", 0.2)}, (2048, 1024)


def bed_child(tex):
    s = Soft(104)
    half, y0, y1, top = 40.0, 5.0, 169.0, 38.0
    for y, h in ((0, 68), (y1 + 1, 48)):  # boards with round corners
        outline, r = [], 9
        for cx, cz, a0 in ((half + 4 - r, h - r, 0), (-half - 4 + r, h - r, 90)):
            outline += [(cx + r * math.cos(math.radians(a0 + 15 * i)), cz + r * math.sin(math.radians(a0 + 15 * i))) for i in range(7)]
        s.profile(outline + [(-half - 4, 9), (half + 4, 9)], y, y + 3.4, "paint", "y", 0.5, 2)
        for x in (-half - 4, half - 1):
            s.box((x + 0.1, y + 0.1, 0), (x + 4.9, y + 3.3, 9.2), "paint", 0.3, 1)
    for x in (-half - 3.4, half + 0.8):
        s.box((x, 3, 14), (x + 2.6, y1 + 1.5, 29), "paint", 0.4, 2, grain="y")
    s.box((-half - 3.2, 34, 42), (-half - 0.8, 104, 50), "paint", 0.6, 2, grain="y")  # so that nobody falls out
    for y in (42, 92):
        s.box((-half - 3.0, y, 27), (-half - 1.0, y + 4, 43), "paint", 0.4, 2)
    mattress(s, (-half + 0.3, y0 - 1, 22), (half - 0.3, y1, top), "sheet", 41, 0.4, 700)
    P, uv = duvet(half, y0, y1, top, 104, 42, 169, squeeze=(0.05, 0.03), gather=0.05, seed=23, turn=-4, bumps=1.2, thick=3.6, at=(3, -3), rails=3.6, ridge=(4.0, 1.2), solids=[stop_box((-half - 6, y1 - 0.5, 0), (half + 6, y1 + 12, 49), 0)])
    lay_duvet(s, P, uv, "duvet", 3.8, 2400, 25, 1.2, step=36, rough=1.1)
    a = air_pillow(58, 38, 2.6, 41, dent=(2, 0, 4))
    add_pillow(s, a, "pillow", 600, lambda p: turned(p, x=16, z=-6, at=(1, y0 + 19, top + 2.6)), 12, rough=0.15)
    return s, {"paint": painted("#cfcdc6", 0.42, 0.12, "#b8966c", 0.0), **SHEETS, "duvet": fabric("#c39a3e", 0.2), "pillow": fabric("#c9bf9f", 0.2)}, (1024, 1024)


def bed_hotel(tex):
    s = Soft(105)
    half, y0, y1, top = 90.0, 9.0, 209.0, 56.0
    n, wide = 11, 236.0  # the wall panel behind it, upholstered in channels
    for i in range(n):
        x = -wide / 2 + wide / n * i
        s.box((x + 0.15, 0, 22), (x + wide / n - 0.15, 7.5, 122), "panel", 2.8, 3)
    s.box((-wide / 2 - 1.5, 0, 121.6), (wide / 2 + 1.5, 8.6, 124), "wood", 0.3, 2, grain="x")
    s.box((-half - 1, 7, 4), (half + 1, y1 - 3, 30), "base", 1.2, 2, grain="y")
    s.box((-half + 4, 12, 0), (half - 4, y1 - 12, 5), "dark", 0.2)
    mattress(s, (-half, y0, 30), (half, y1, top), "sheet", 51, 0.15, 500)
    tight = lambda seed, k: lambda uv, e: k * (0.5 * creases(uv.shape[:2], 34, seed, 0.16, stretch=3.0, turn=0.2) + 0.5 * creases(uv.shape[:2], 28, seed + 3, 0.16, stretch=3.0, turn=1.3)) + 0.25 * waves(uv.shape[:2], 34, seed + 5) * np.clip(1.2 - e, 0, 1)
    p, f, uv = wrap((-half - 2.2, y0 + 6, 34), (half + 2.2, y1 + 2.2, top + 4.2), 7, 26, bump=tight(61, 0.45), zone=(y0 + 58, y1 + 24))
    s.body(p, f, uv, "duvet", 1500, share=1.0)
    p, f, uv = wrap((-half - 2.9, y0 - 40, 33), (half + 2.9, y1 + 60, top + 5.4), 7, 25, bump=tight(71, 0.4), zone=(y0 + 46, y0 + 76))  # turned back
    s.body(p, f, uv, "duvet", 700, share=1.0)
    p, f, uv = wrap((-half - 3.7, y0 - 40, 33), (half + 3.7, y1 + 60, top + 5.9), 7, 24, bump=tight(81, 0.4), zone=(y0 + 138, y0 + 184))
    s.body(p, f, uv, "runner", 800, share=1.0)
    a, b, c = air_pillow(82, 52, 3.4, 51), air_pillow(82, 52, 3.1, 52), air_pillow(62, 34, 3.6, 53)
    for x, sides, lean, turn, seed in ((-45, a, 74, 1, 1), (45, b, 73, -2, 2)):
        add_pillow(s, sides, "pillow", 560, lambda p: turned(p, x=lean, z=turn, at=(x, y0 + 13, top + 25)), seed)
    for x, sides, lean, turn, seed in ((-46, b, 62, -2, 3), (46, a, 63, 2, 4)):
        add_pillow(s, sides, "pillow", 560, lambda p: turned(p, x=lean, z=turn, at=(x, y0 + 31, top + 22.5)), seed)
    add_pillow(s, c, "runner", 480, lambda p: turned(p, x=62, z=1, at=(0, y0 + 50, top + 17.5)), 5)
    looks = {"wood": veneer(tex, "oak", "#8a8a84", 0.5), "panel": fabric("#8c857a", 0.22, 0.95), "base": fabric("#5c574f", 0.24, 0.95), "dark": BLACK, "runner": fabric("#5f6a70", 0.3, 0.95),
             **SHEETS, "duvet": fabric("#d3d1cc", 0.1), "pillow": fabric("#d8d6d2", 0.1), "sheet": fabric("#d3d1cc", 0.1)}
    return s, looks, (2048, 2048)


# ---------------------------------------------------------------- lamps


BULB = {"at": (0, 0, 0), "near": 4.0, "least": 0.9}
CABLE = Look("#201f1e", 0.6, vary=0.03, dirt=0.1)
BRASS_WARM = Look("#a98a54", 0.32, 1.0, vary=0.04, dirt=0.3, smudge=0.16)
SHADE = fabric("#cfc6b4", 0.13, 0.95, vary=0.02)


def away(x=0.0, y=0.0, z=None):
    """Looks away from an axis, or from a point."""
    return lambda c: (c[0] - x, c[1] - y, 0.0 if z is None else c[2] - z)


def towards(x=0.0, y=0.0, z=None):
    return lambda c: (x - c[0], y - c[1], 0.0 if z is None else z - c[2])


def shade(s, z0, z1, r0, r1, bulb, x=0.0, y=0.0, sides=40, wire="metal", least=0.06, inside=1.0, thick=0.45, name="shade", power=3.2, ring=0.45, wires=True):
    """A fabric shade from z0 (radius r0) to z1 (radius r1), bright near the bulb and brightest on its inside."""
    n = 5
    rows = [(r0 + (r1 - r0) * i / n, z0 + (z1 - z0) * i / n) for i in range(n + 1)]
    s.lathe((x, y, 0), rows, name, sides, node="Glow", facing=away(x, y))
    s.lathe((x, y, 0), [(r - thick, z) for r, z in rows], name + "_in", sides, node="Glow", facing=towards(x, y))
    near = (r0 + r1) / 2
    s.light[name] = {"at": (x, y, bulb), "near": near, "least": least, "most": 0.42, "power": power}
    s.light[name + "_in"] = {"at": (x, y, bulb), "near": near, "least": 0.3, "most": inside, "power": power}
    for r, z, up in ((r0, z0, 1), (r1, z1, -1)):  # the hem over the wire
        s.lathe((x, y, z), [(r + 0.14, up * 1.1), (r + 0.16, 0), (r + 0.02, -0.12 * up), (r - thick - 0.12, 0), (r - thick - 0.1, up * 1.1)], name + "_hem", sides, node="Glow")
    s.light[name + "_hem"] = {"at": (x, y, bulb), "near": near, "least": least * 0.8, "most": 0.3, "power": power}
    if wires:
        z = z1 - 1.0
        for k in range(3):
            a = 2 * math.pi * k / 3 + 0.4
            s.rod((x + 0.8 * math.cos(a), y + 0.8 * math.sin(a), z - 2.5), (x + (r1 - thick) * math.cos(a), y + (r1 - thick) * math.sin(a), z), 0.16, wire, 5, 0)


def bulb(s, x, y, z, r=3.0, up=True, metal="metal"):
    """A lit bulb with its socket; z is the middle of the ball."""
    k = 1 if up else -1
    s.lathe((x, y, z), [(0, k * r), (r * 0.5, k * r * 0.87), (r * 0.87, k * r * 0.5), (r, 0), (r * 0.87, -k * r * 0.5), (r * 0.55, -k * r * 1.05), (r * 0.45, -k * r * 1.4), (0, -k * r * 1.45)][:: 1 if up else -1], "bulb", 16, node="Glow")
    s.light["bulb"] = {"at": (x, y, z), "near": r * 2, "least": 1.0}
    lo, hi = sorted((z - k * r * 1.35, z - k * r * 2.6))
    s.rod((x, y, lo), (x, y, hi), r * 0.52, metal, 14, 0.15)


def floor_cable(s, x, y, length=46.0, seed=3, z=0.28):
    """The cord runs away behind the lamp."""
    r = random.Random(seed)
    n, side = 9, r.choice((-1, 1))
    s.pipe([(x + side * 7 * math.sin(i / n * 3.6) * (i / n), y - length * i / n, z) for i in range(n + 1)], 0.26, "cable", 6)


def lamp_floor(tex):
    s = Soft(201)
    s.lathe((0, 0, 0), [(0, 0), (13.6, 0), (14, 0.4), (14, 1.5), (13.4, 1.9), (2.4, 2.3), (1.7, 2.9), (1.2, 4.6), (0, 4.6)], "metal", 40)
    s.rod((0, 0, 4), (0, 0, 131), 1.05, "metal", 16, 0)
    for z in (52, 53.2):
        s.lathe((0, 0, z), [(1.05, -0.5), (1.45, -0.35), (1.45, 0.35), (1.05, 0.5)], "metal", 16)
    shade(s, 126, 153, 23, 19.5, 137)
    bulb(s, 0, 0, 138, 3.0)
    s.lathe((0, 0, 0), [(0.9, 151), (0.9, 152.4), (1.3, 153), (1.2, 154.4), (0, 155)], "metal", 14)
    s.rod((0, 0, 141), (0, 0, 152), 0.4, "metal", 8, 0)
    s.pipe([(1.8, 1.8, 131), (2.6, 2.4, 128), (2.7, 2.5, 120), (2.7, 2.5, 113)], 0.12, "metal", 5)  # the chain of the switch
    s.lathe((2.7, 2.5, 111), [(0, 2.2), (0.35, 1.8), (0.55, 0.6), (0.4, 0), (0, -0.1)], "metal", 8)
    floor_cable(s, 0, -13.5)
    return s, {"metal": BRASS_WARM, "cable": CABLE, "shade": SHADE, "shade_in": SHADE, "shade_hem": SHADE, "bulb": Look("#d8d4c8", 0.4)}, (1024, 1024)


def lamp_arc(tex):
    """A steel arc from a block of marble; the light hangs 95 cm in front of it, so it stands behind a sofa."""
    s = Soft(202)
    s.box((-17, -12, 0), (17, 12, 14), "stone", 1.0, 2)
    s.lathe((0, 0, 14), [(3.2, 0), (3.2, 0.8), (2.2, 1.2), (2.2, 9), (1.5, 9.6), (1.5, 9.8), (0, 9.8)], "metal", 20)
    s.lathe((0, -12, 7), [(2.0, 1.5), (2.0, 0), (1.4, -0.6), (0, -0.6)], "metal", 14, "y")
    points = []
    for i in range(27):
        a = i / 26
        t = math.radians(180 - 146 * a)
        points.append((0, 62 + 62 * math.cos(t) * (1 if a < 0.5 else 1.02), 62 + 132 * max(0, math.sin(t)) ** 0.82 + (0 if a < 0.5 else 0)))
    base = [(0, 0, z) for z in (14, 30, 46)]
    s.pipe(base + points, [1.35] * (len(base) + 9) + [1.15] * (len(points) - 9), "metal", 12)
    x, y, z = points[-1]
    s.lathe((0, y, z), [(0, 2.4), (1.2, 2.2), (1.7, 1.0), (1.7, -2.4), (2.4, -4.0)], "metal", 16)
    dome = [(2.2, -3.6), (6.5, -4.6), (11.5, -7.6), (15.0, -12.4), (16.6, -18.6), (16.9, -20.6)]
    s.lathe((0, y, z), dome, "metal", 36, facing=away(0, y, z - 24))
    s.lathe((0, y, z), [(r - 0.35, h - 0.25) for r, h in dome][::-1], "inside", 36, node="Glow", facing=towards(0, y, z - 24))
    s.lathe((0, y, z), [(16.9, -20.6), (16.75, -20.8), (16.5, -20.6)], "metal", 36)
    s.light["inside"] = {"at": (0, y, z - 13), "near": 7, "least": 0.42, "most": 0.8, "power": 1.4}
    bulb(s, 0, y, z - 13, 3.6, up=False)
    floor_cable(s, 2, -12)
    return s, {"metal": Look("#a7a8a8", 0.24, 1.0, vary=0.03, dirt=0.2, smudge=0.16), "stone": Look("#d6d3cd", 0.24, vary=0.05, speckle=("#8b8a88", 9.0, 0.34), dirt=0.2), "inside": Look("#cfccc4", 0.5), "bulb": Look("#d8d4c8", 0.4), "cable": CABLE}, (1024, 1024)


def lamp_table(tex):
    """A glazed vase with a wide shade, 58 high."""
    s = Soft(203)
    s.lathe((0, 0, 0), [(0, 0), (6.4, 0), (6.6, 0.4), (6.6, 1.5), (5.8, 1.9)], "metal", 32)
    s.lathe((0, 0, 0), [(5.6, 1.8), (6.6, 2.6), (8.8, 6), (10.4, 10.5), (10.7, 14.5), (9.9, 19), (7.6, 23.6), (4.8, 27), (3.2, 29.4), (2.9, 31), (3.3, 32), (0, 32.2)], "glaze", 40)
    s.lathe((0, 0, 32), [(2.6, 0), (2.6, 0.7), (1.0, 1.2), (1.0, 5.4), (0, 5.4)], "metal", 18)
    shade(s, 34.5, 56, 20, 14.5, 43)
    bulb(s, 0, 0, 44, 2.9)
    s.rod((0, 0, 46), (0, 0, 55), 0.3, "metal", 6, 0)
    s.lathe((0, 0, 55), [(0.8, 0), (1.0, 0.6), (0.8, 1.9), (0.3, 2.6), (0, 2.8)], "metal", 12)
    floor_cable(s, 0, -6, 20, 5)
    return s, {"metal": BRASS_WARM, "glaze": Look("#7f9196", 0.14, vary=0.12, dirt=0.25, smudge=0.06, speckle=("#5d7077", 5.0, 0.3)), "cable": CABLE, "shade": SHADE, "shade_in": SHADE, "shade_hem": SHADE, "bulb": Look("#d8d4c8", 0.4)}, (1024, 1024)


def lamp_table_b(tex):
    """Three legs of walnut and a drum of linen, 50 high."""
    s = Soft(204)
    linen = fabric("#b9ae9b", 0.22, 0.95)
    for k in range(3):
        a = 2 * math.pi * k / 3 + math.pi / 2 + 0.2
        c, d = math.cos(a), math.sin(a)
        s.pipe([(12.6 * c, 12.6 * d, 0.6), (8 * c, 8 * d, 11), (3.4 * c, 3.4 * d, 22), (1.7 * c, 1.7 * d, 27)], [0.75, 1.0, 1.15, 1.0], "wood", 12)
        s.lathe((12.65 * c, 12.65 * d, 0), [(0, 0), (0.9, 0), (0.9, 0.5), (0.7, 0.8)], "metal", 10)
    s.lathe((0, 0, 0), [(0, 23.4), (2.4, 23.4), (3.0, 24), (3.0, 27.4), (2.4, 28), (1.1, 28.2), (1.1, 32), (0, 32)], "metal", 24)
    shade(s, 28, 48, 17, 17, 38)
    bulb(s, 0, 0, 38.5, 2.8)
    s.rod((0, 0, 41), (0, 0, 48), 0.3, "metal", 6, 0)
    s.lathe((0, 0, 47.4), [(0.7, 0), (0.9, 0.5), (0.7, 1.6), (0, 2.2)], "metal", 12)
    floor_cable(s, 0, -2, 24, 8)
    return s, {"metal": BLACK_STEEL, "wood": veneer(tex, "walnut", "#d8c4b0", 0.45, 60), "cable": CABLE, "shade": linen, "shade_in": linen, "shade_hem": linen, "bulb": Look("#d8d4c8", 0.4)}, (1024, 1024)


def lamp_bedside(tex):
    """A ball of opal glass on a turned foot of oak, 27 high."""
    s = Soft(205)
    s.lathe((0, 0, 0), [(0, 0), (6.2, 0), (6.5, 0.4), (6.5, 2.4), (6.1, 3.0), (3.4, 3.4), (3.0, 4.4), (3.0, 6.6), (3.5, 7.4), (0, 7.4)], "wood", 32)
    s.lathe((0, 0, 0), [(3.9, 7.2), (4.2, 7.5), (4.2, 8.9), (3.9, 9.2)], "metal", 28)
    ball, r = [], 9.0
    for i in range(15):
        t = math.radians(-64 + 154 * i / 14)
        ball.append((max(0, r * math.cos(t)), 17.4 + r * math.sin(t)))
    s.lathe((0, 0, 0), ball, "opal", 32, node="Glow")
    s.light["opal"] = {"at": (0, 0, 15.5), "near": 7.2, "least": 0.2, "most": 0.7, "power": 3.0}
    floor_cable(s, 0, -6, 18, 9)
    s.box((3.0, 4.2, 1.4), (4.3, 5.4, 2.2), "metal", 0.2, turn=("z", 32, (3.6, 4.8, 1.8)))
    return s, {"metal": BRASS_WARM, "wood": veneer(tex, "oak", "#cfcfc8", 0.5, 60), "opal": Look("#dcd8cf", 0.18, vary=0.02, dirt=0.1), "cable": CABLE}, (512, 512)


def lamp_desk(tex):
    """The jointed lamp of a drawing table, green enamel; its foot is behind, the light falls 30 cm in front of it."""
    s = Soft(206)
    s.lathe((0, -14, 0), [(0, 0), (9.2, 0), (9.4, 0.4), (9.4, 1.8), (8.8, 2.4), (2.2, 2.9), (1.6, 3.4), (1.6, 6.4), (0, 6.4)], "enamel", 36)
    a, b, c = (0, -14, 7), (0, -24, 36), (0, 6, 56)
    for x in (-1.1, 1.1):
        s.rod((x, a[1], a[2]), (x, b[1], b[2]), 0.42, "metal", 8, 0)
        s.rod((x, b[1], b[2]), (x, c[1], c[2]), 0.42, "metal", 8, 0)
    for p, r in ((a, 1.7), (b, 1.9), (c, 1.5)):
        s.lathe(p, [(0, -1.9), (r, -1.9), (r + 0.1, -1.7), (r + 0.1, 1.7), (r, 1.9), (0, 1.9)], "enamel", 18, "x")
    for x in (-1.1, 1.1):  # springs
        for i in range(2):
            p, q = (x, -15.0 - i * 0.6, 9), (x, -18.6 - i * 0.6, 19)
            s.rod(p, q, 0.55, "spring", 8, 0)
    turn = lib.around(("x", 24, c))
    head = [(1.9, 4.2), (2.4, 3.2), (2.6, 0), (3.0, -1.2), (5.2, -3.8), (7.6, -8.4), (8.6, -12.4), (8.7, -13.4)]
    way = (0, math.sin(math.radians(24)), -math.cos(math.radians(24)))  # where the lamp points
    axis = lambda q: [sum((q[i] - c[i]) * way[i] for i in range(3)) - 17, *(q[i] - c[i] for i in range(3))]
    outwards = lambda q: [axis(q)[i + 1] - (axis(q)[0] + 17) * way[i] - 0.25 * way[i] * 8 for i in range(3)]
    s.lathe(c, [(0, 4.4)] + head, "enamel", 32, turn=turn, facing=outwards)
    s.lathe(c, [(r - 0.3, h - 0.1) for r, h in head[3:]][::-1] + [(0, head[3][1] - 0.1)], "inside", 32, node="Glow", turn=turn, facing=lambda q: [-v for v in outwards(q)])
    s.lathe(c, [(8.7, -13.4), (8.55, -13.6), (8.35, -13.4)], "enamel", 32, turn=turn)
    s.lathe(c, [(0, -11.6), (1.6, -11.3), (2.8, -9.8), (2.9, -8.2), (1.8, -5.4), (1.4, -3.2)], "bulb", 14, node="Glow", turn=turn)
    s.light["inside"] = {"at": (0, 10.0, 47.5), "near": 5, "least": 0.4, "most": 0.8, "power": 1.4}
    s.light["bulb"] = {"at": (0, 10.0, 47.5), "near": 9, "least": 1.0}
    s.pipe([(0.6, -14, 8), (1.6, -23.5, 35), (1.5, -20, 39.5), (1.0, 3, 55), (0.6, 5, 59.5), (0, 6, 59.8)], 0.22, "cable", 6)
    floor_cable(s, 0, -22, 16, 4)
    return s, {"enamel": Look("#41594f", 0.34, vary=0.05, dirt=0.25, smudge=0.12, grit=0.05), "metal": Look("#9fa0a0", 0.3, 1.0, vary=0.04, dirt=0.3), "spring": Look("#8d8d8c", 0.4, 1.0, brushed=None, dirt=0.3), "inside": Look("#d2cfc6", 0.45), "bulb": Look("#d8d4c8", 0.4), "cable": CABLE}, (1024, 1024)


def _hang(s, z, metal="metal", cable="cable", rose=5.0):
    """Rose at the ceiling and cord down to z."""
    s.lathe((0, 0, 0), [(0, 0), (rose, 0), (rose + 0.15, -0.5), (rose - 0.1, -2.0), (rose - 1.0, -2.6), (1.0, -2.9), (0.8, -4.2), (0, -4.2)], metal, 28)
    s.rod((0, 0, -4), (0, 0, z), 0.3, cable, 8, 0)


def pendant_glass(tex):
    """A ball of opal glass on a cord, 95 cm in all."""
    s = Soft(207, False)
    _hang(s, -62)
    s.lathe((0, 0, 0), [(0.6, -60), (1.6, -60.6), (2.0, -62), (4.6, -64.4), (5.2, -66), (5.2, -68), (0, -68)], "metal", 24)
    r, c = 14.0, -80.2
    ball = [(max(0, r * math.cos(math.radians(t))), c + r * math.sin(math.radians(t))) for t in np.linspace(68, -90, 16)]
    s.lathe((0, 0, 0), ball, "opal", 40, node="Glow")
    s.light["opal"] = {"at": (0, 0, c + 1), "near": 11.0, "least": 0.22, "most": 0.7, "power": 3.0}
    return s, {"metal": BRASS_WARM, "opal": Look("#dcd8cf", 0.16, vary=0.02, dirt=0.08), "cable": CABLE}, (512, 512)


def pendant_drum(tex):
    """A drum of fabric 46 across with a white disc below, 92 cm in all."""
    s = Soft(208, False)
    _hang(s, -66)
    s.lathe((0, 0, -65), [(0, 1.2), (1.3, 1.0), (1.5, 0), (1.5, -5), (0, -5)], "metal", 16)
    shade(s, -92, -68, 23, 23, -80, sides=48)
    s.lathe((0, 0, -91.2), [(0, 0), (12, 0), (22.4, 0)][::-1], "disc", 48, node="Glow", facing=lambda c: (0, 0, -1))
    s.lathe((0, 0, -90.9), [(0, 0), (22.4, 0)], "disc", 48, node="Glow", facing=lambda c: (0, 0, 1))
    s.light["disc"] = {"at": (0, 0, -80), "near": 11.5, "least": 0.4, "most": 0.85, "power": 1.8}
    return s, {"metal": BLACK_STEEL, "cable": CABLE, "shade": SHADE, "shade_in": SHADE, "shade_hem": SHADE, "disc": Look("#d2cec4", 0.6), "bulb": Look("#d8d4c8", 0.4)}, (1024, 1024)


def pendant_metal(tex):
    """A dome of black enamel, light inside, 90 cm in all."""
    s = Soft(209, False)
    _hang(s, -64, "enamel")
    s.lathe((0, 0, 0), [(0.5, -62), (1.9, -62.8), (2.4, -64), (2.4, -69.5), (3.2, -70.6)], "brass", 20, facing=away(0, 0, -72))
    dome = [(3.0, -70), (7.5, -70.8), (12.5, -73.2), (16.4, -77.4), (18.4, -83), (19.0, -88.6), (19.4, -89.6)]
    s.lathe((0, 0, 0), [(0, -69.7)] + dome, "enamel", 44, facing=away(0, 0, -94))
    s.lathe((0, 0, 0), [(r - 0.35, h - 0.3) for r, h in dome][::-1] + [(0, dome[0][1] - 0.3)], "inside", 44, node="Glow", facing=towards(0, 0, -94))
    s.lathe((0, 0, 0), [(19.4, -89.6), (19.5, -89.9), (19.05, -89.9)], "enamel", 44)
    s.light["inside"] = {"at": (0, 0, -80), "near": 7, "least": 0.35, "most": 0.78, "power": 1.4}
    bulb(s, 0, 0, -80, 3.6, up=False, metal="brass")
    return s, {"enamel": Look("#232527", 0.36, vary=0.04, dirt=0.15, smudge=0.12, grit=0.04), "brass": BRASS_WARM, "inside": Look("#d2cfc6", 0.45), "bulb": Look("#d8d4c8", 0.4), "cable": CABLE}, (1024, 1024)


def ceiling_lamp_flat(tex, lit=True):
    """A flat round lamp under the ceiling, 45 across, 9 high."""
    s = Soft(210, False)
    s.lathe((0, 0, 0), [(0, 0), (22.2, 0), (22.5, -0.4), (22.5, -5.0), (22.2, -5.5), (21.4, -5.5)], "metal", 56)
    s.lathe((0, 0, 0), [(21.5, -4.8), (21.3, -6.4), (19.6, -7.6), (15, -8.5), (8, -9), (0, -9.1)], "opal", 56, node="Glow" if lit else "")
    if lit:
        s.light["opal"] = {"at": (0, 0, 2), "near": 11.0, "least": 0.35, "most": 0.8, "power": 1.6}
    for k in range(3):
        a = 2 * math.pi * k / 3 + 0.5
        s.box((21.3, -1.1, -7.0), (23.0, 1.1, -4.6), "metal", 0.3, 2, turn=("z", math.degrees(a), (0, 0, 0)))
    return s, {"metal": Look("#a9a8a4", 0.32, 1.0, vary=0.03, dirt=0.2, smudge=0.14), "opal": Look("#dad7cf", 0.3, vary=0.02, dirt=0.1)}, (512, 512)


def ceiling_lamp_off(tex):
    """The same one, switched off: in the evening the small lamps are enough."""
    return ceiling_lamp_flat(tex, False)


def lamp_wall(tex, lit=True):
    """A half drum of fabric at the wall with a brass plate, 26 wide and 22 high."""
    s = Soft(211, False)
    node = "Glow" if lit else ""
    linen = SHADE
    s.box((-6, 0, -13), (6, 1.4, 5), "metal", 0.5, 2)
    s.pipe([(0, 1, -8), (0, 5, -8.6), (0, 8, -7.6), (0, 8.6, -4)], 0.75, "metal", 10)
    n = 20
    ring = lambda r, d: [(r * math.cos(math.pi * i / n), 1.2 + d * math.sin(math.pi * i / n)) for i in range(n + 1)]
    for r0, d0, r1, d1, word in ((13, 13.5, 11, 11.5, "shade"), (12.55, 13.05, 10.55, 11.05, "shade_in")):
        rows = []
        for j in range(6):
            t = j / 5
            rows.append([(x, y, -11 + 22 * t) for x, y in ring(r0 + (r1 - r0) * t, d0 + (d1 - d0) * t)])
        s.grid(rows, word, node=node, facing=away(0, 1.2) if word == "shade" else towards(0, 1.2))
    for z, r, d in ((-11, 13, 13.5), (11, 11, 11.5)):
        s.pipe([(x, y, z) for x, y in ring(r - 0.2, d - 0.2)], 0.36, "shade_hem", 6, node=node)
    if lit:
        s.light["shade"] = {"at": (0, 7.6, 0), "near": 9.5, "least": 0.06, "most": 0.42, "power": 3.2}
        s.light["shade_in"] = {"at": (0, 7.6, 0), "near": 7.6, "least": 0.5, "most": 1.0, "power": 1.8}
        s.light["shade_hem"] = {"at": (0, 7.6, 0), "near": 8, "least": 0.12, "most": 0.36, "power": 1.8}
        bulb(s, 0, 7.6, 1.5, 2.6)
    return s, {"metal": BRASS_WARM, "shade": linen, "shade_in": linen, "shade_hem": linen, "bulb": Look("#d8d4c8", 0.4)}, (512, 512)


def lamp_wall_off(tex):
    """The same with its bulb gone."""
    return lamp_wall(tex, False)


# ---------------------------------------------------------------- rugs


def from_above(path, longest=1536):
    """The pattern of somebody's rug, photographed from straight above without light: a picture with alpha, its longer side upright."""
    objects = lib.load(path)
    a, b = lib.bounds(objects)
    for o in objects:
        for slot in o.material_slots:
            t = slot.material.node_tree
            found = lib.source_textures(slot.material)["color"]
            t.nodes.clear()
            i, e, out = (t.nodes.new(k) for k in ("ShaderNodeTexImage", "ShaderNodeEmission", "ShaderNodeOutputMaterial"))
            i.image = found
            t.links.new(i.outputs[0], e.inputs[0])
            t.links.new(e.outputs[0], out.inputs[0])
    scene = bpy.context.scene
    size = (float(b[0] - a[0]), float(b[1] - a[1]))
    eye = bpy.data.cameras.new("eye")
    eye.type, eye.ortho_scale, eye.clip_start = "ORTHO", max(size) / 100, 0.01
    o = bpy.data.objects.new("eye", eye)
    o.location = lib.place([(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, b[2] + 100])
    scene.collection.objects.link(o)
    scene.camera = o
    k = longest / max(size)
    scene.render.resolution_x, scene.render.resolution_y, scene.render.resolution_percentage = round(size[0] * k), round(size[1] * k), 100
    scene.cycles.samples, scene.cycles.use_denoising, scene.cycles.max_bounces = 6, False, 0
    scene.render.film_transparent, scene.view_settings.view_transform = True, "Standard"
    scene.render.image_settings.file_format, scene.render.image_settings.color_mode = "PNG", "RGBA"
    folder = pathlib.Path(tempfile.mkdtemp())
    scene.render.filepath = str(folder / "above.png")
    bpy.ops.render.render(write_still=True)
    picture = Image.open(folder / "above.png").convert("RGBA")
    picture.load()
    for x in (*objects, o):
        bpy.data.objects.remove(x)
    return picture.transpose(Image.ROTATE_90) if picture.width > picture.height else picture


class Rug(Shape):
    """A thin mat that wears a picture. Its pile is drawn from the picture and from rows of knots."""

    def __init__(self, picture, wide, long, high=1.0, seed=1, pile=1.0, knots=(0.45, 0.45), depth=0.10, fringe=0.0, round_=False, tone=(1, 1, 1), wavy=0.25, crop=0.0, curl=None, least=20, tuft=0.0):
        super().__init__(seed)
        self.__dict__.update(picture=picture, wide=wide, long=long, high=high, seed=seed, pile=pile, knots=knots, depth=depth, fringe=fringe, round_=round_, tone=tone, wavy=wavy, crop=crop, curl=curl, least=least, tuft=tuft)

    def finish(self, name, looks, size, folder, numbers):
        w, h = size
        band = 24 if self.fringe else 0
        picture = self.picture
        box = picture.split()[3].point(lambda v: 255 if v > 128 else 0).getbbox() if picture.mode == "RGBA" else (0, 0, *picture.size)
        c = self.crop
        box = (box[0] + (box[2] - box[0]) * c, box[1] + (box[3] - box[1]) * c, box[2] - (box[2] - box[0]) * c, box[3] - (box[3] - box[1]) * c)
        colour = np.asarray(picture.convert("RGB").crop([round(v) for v in box]).resize((w, h - band), Image.LANCZOS), np.float32) / 255
        shape = colour.shape[:2]
        k = shape[1] / self.wide  # pixels in a centimetre
        r = np.random.default_rng(self.seed)
        light = np.asarray(Image.fromarray((colour.mean(-1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.7)), np.float32) / 255
        wide_light = np.asarray(Image.fromarray((light * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(5 * k * 0.35)), np.float32) / 255
        # Knots: rows across, each knot a little higher or lower than the next.
        yy, xx = np.mgrid[0 : shape[0], 0 : shape[1]].astype(np.float32)
        a, b = self.knots[0] * k, self.knots[1] * k
        jitter = 0.5 * waves(shape, 9 * k, self.seed + 3)
        rows = 0.5 + 0.5 * np.cos(2 * np.pi * (yy / b + 0.12 * jitter))
        cols = 0.5 + 0.5 * np.cos(2 * np.pi * (xx / a + 0.5 * np.floor(yy / b) + 0.1 * jitter))
        fluff = np.asarray(Image.fromarray(((r.random(shape) * 255)).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.8)), np.float32) / 255 - 0.5
        height = self.depth * (0.5 * rows * cols + 1.8 * fluff) * self.pile + 0.55 * self.depth * (light - wide_light) * 4
        if self.tuft:  # long wool falls in tufts
            t = waves(shape, self.tuft * k, self.seed + 5, stretch=1.7, turn=0.5) + 0.7 * waves(shape, self.tuft * 0.45 * k, self.seed + 6, stretch=1.8, turn=1.2)
            height += self.depth * 2.2 * np.tanh(t)
        gy, gx = np.gradient(height, 1 / k)
        n = np.stack([-gx, gy, np.ones(shape, np.float32)], -1)
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        low = np.clip(0.5 + height / (self.depth * 3), 0, 1)
        worn = 1 + 0.05 * waves(shape, 40 * k, self.seed + 7) + 0.03 * waves(shape, 9 * k, self.seed + 8)
        colour = np.clip(colour * np.float32(self.tone) * (0.86 + 0.24 * low)[..., None] * worn[..., None], self.least / 255, 0.905)
        orm = np.stack([0.72 + 0.28 * low, np.full(shape, 0.93, np.float32) + 0.04 * fluff, np.zeros(shape, np.float32)], -1)
        if band:  # wool for the fringe
            strand = np.clip(0.78 + 0.1 * np.cos(np.arange(w) / w * 2 * np.pi * 60)[None] + 0.1 * (r.random((band, w)) - 0.5), 0, 1)
            colour = np.concatenate([colour, strand[..., None] * np.float32([0.9, 0.85, 0.74])])
            n = np.concatenate([n, np.broadcast_to(np.float32([0, 0, 1]), (band, w, 3))])
            orm = np.concatenate([orm, np.broadcast_to(np.float32([0.9, 0.95, 0]), (band, w, 3))])
        to = lambda x: Image.fromarray((np.clip(x, 0, 1) * 255 + 0.5).astype(np.uint8))
        files = {"color": lib.save(to(colour), folder, f"{name}_color", 88), "normal": lib.save(to(n * 0.5 + 0.5), folder, f"{name}_normal", 84), "orm": lib.save(to(orm), folder, f"{name}_orm", 80, max(size) // 2)}
        o = self._mat(name, (h - band) / h)
        return o, {name: files}

    def _mat(self, name, top):
        """The mat itself: a grid that lies almost flat, its rim bent down to the floor."""
        cell, points, faces, uv = 12.0, [], [], []
        rr = random.Random(self.seed)
        if self.round_:
            sides, rings = 56, 6
            R = self.wide / 2
            spots = [(0, 0, 0)] + [(R * (j / rings) ** 0.9 if j < rings else R - 0.5, 2 * math.pi * i / sides, j) for j in range(1, rings + 1) for i in range(sides)]
            spots += [(R, 2 * math.pi * i / sides, 9) for i in range(sides)]
            points = [(q * math.cos(a), q * math.sin(a), 0 if j == 9 else self.high) for q, a, j in spots]
            for i in range(sides):
                faces.append((0, 1 + i, 1 + (i + 1) % sides))
                for j in range(rings):
                    a, b = 1 + j * sides, 1 + (j + 1) * sides
                    faces += [(a + i, b + i, b + (i + 1) % sides), (a + i, b + (i + 1) % sides, a + (i + 1) % sides)]
            grid = np.array(points, float)
        else:
            nx, ny = max(3, round(self.wide / cell)), max(3, round(self.long / cell))
            xs = [-self.wide / 2, -self.wide / 2 + 0.5] + [-self.wide / 2 + self.wide * i / nx for i in range(1, nx)] + [self.wide / 2 - 0.5, self.wide / 2]
            ys = [-self.long / 2, -self.long / 2 + 0.5] + [-self.long / 2 + self.long * i / ny for i in range(1, ny)] + [self.long / 2 - 0.5, self.long / 2]
            X, Y = np.meshgrid(xs, ys)
            Z = np.full(X.shape, float(self.high))
            Z[0], Z[-1], Z[:, 0], Z[:, -1] = 0, 0, 0, 0
            grid = np.stack([X, Y, Z], -1).reshape(-1, 3)
            n = len(xs)
            for j in range(len(ys) - 1):
                for i in range(n - 1):
                    a, b, c, d = j * n + i, j * n + i + 1, (j + 1) * n + i + 1, (j + 1) * n + i
                    faces += [(a, b, c), (a, c, d)] if (i + j) % 2 else [(a, b, d), (b, c, d)]
        flat = grid.copy()
        on = grid[:, 2] > 0
        wave = lambda x, y: math.sin(x / 23 + self.seed) * math.sin(y / 31 + 2 * self.seed) + 0.6 * math.sin((x + y) / 17 + 3 * self.seed)
        up = np.array([max(0.0, wave(x, y)) for x, y, _ in grid]) * self.wavy
        grid[:, 0] += np.array([0.35 * math.sin(y / 38 + self.seed) for _, y, _ in flat])  # no rug lies quite straight
        grid[:, 1] += np.array([0.3 * math.sin(x / 33 + 2 * self.seed) for x, _, _ in flat])
        if self.curl:  # a corner that somebody kicked up: (x sign, y sign, reach, height)
            sx, sy, reach, high = self.curl
            d = (sx * (flat[:, 0]) + sy * (flat[:, 1])) / math.sqrt(2) - ((self.wide + self.long) / 2 / math.sqrt(2) - reach)
            t = np.clip(d / reach, 0, 1)
            grid[:, 2] += high * t**2
            grid[:, 0] -= sx * high * 0.35 * t**2
            grid[:, 1] -= sy * high * 0.35 * t**2
        grid[on, 2] += up[on]
        # the picture lies with its upper edge at the back, for whoever stands in front of it
        u, v = flat[:, 0] / self.wide + 0.5, 1 - (0.5 - flat[:, 1] / self.long) if False else 0.5 - flat[:, 1] / self.long
        inner = 0.004
        uv = np.stack([np.clip(u, inner, 1 - inner), 1 - top + top * np.clip(v, inner, 1 - inner)], -1)
        points, uvs, faces = grid.tolist(), uv.tolist(), [list(f) for f in faces]
        faces = [f[::-1] for f in faces]  # the turned y axis mirrors everything
        n = len(points)
        if self.curl:  # its under side can be seen
            faces += [[i + n for i in f[::-1]] for f in faces]
            points += [[x, y, max(0.02, z - 0.85 * self.high)] for x, y, z in points]
            uvs += uvs
        elif self.round_:
            rim = list(range(n - 56, n))
            points.append([0, 0, 0.02])
            uvs.append([0.5, 1 - top * 0.5])
            faces += [[n, rim[i], rim[(i + 1) % 56]] for i in range(56)]
        else:
            for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                points.append([x * self.wide / 2, y * self.long / 2, 0.02])
                uvs.append([0.5 + x * 0.4, 1 - top * (0.5 + y * 0.4)])
            faces += [[n, n + 1, n + 2], [n, n + 2, n + 3]]
        if self.fringe:
            for side in (-1, 1):
                x = -self.wide / 2 + 0.6
                while x < self.wide / 2 - 0.6:
                    w, l, lean = rr.uniform(0.55, 0.85), self.fringe * rr.uniform(0.75, 1.1), rr.uniform(-0.9, 0.9)
                    y, i = side * (self.long / 2 - 0.25), len(points)
                    z0, z1 = self.high * 0.45, 0.22
                    points += [[x, y, z0], [x + w, y, z0], [x + w * 0.75 + lean, y + side * l, z1], [x + w * 0.25 + lean, y + side * l, z1]]
                    q, inside = rr.random() * 0.97, 1 - top
                    uvs += [[q, inside * 0.85], [q + 0.012, inside * 0.85], [q + 0.012, inside * 0.1], [q, inside * 0.1]]
                    a = [[i, i + 1, i + 2], [i, i + 2, i + 3]]
                    faces += [f[::-1] for f in a] if side > 0 else a
                    x += w + rr.uniform(0.1, 0.45)
        o = _mesh(name, points, faces, uvs, name)
        o.data.uv_layers[0].name = "UVMap"
        for a in list(o.data.color_attributes):
            o.data.color_attributes.remove(a)
        lib.select([o])
        bpy.ops.object.shade_smooth_by_angle(angle=math.radians(60))
        return o


def rug_persian(tex):
    return Rug(from_above(tex["rug"]), 196, 288, 1.0, 3, fringe=6.0, knots=(0.5, 0.42), depth=0.08), {}, (1024, 1536)


def rug_berber(tex):
    return Rug(from_above(tex["rug"]), 170, 240, 1.2, 5, knots=(1.2, 1.2), depth=0.2, tuft=2.6, tone=(0.92, 0.89, 0.83), wavy=0.4), {}, (1024, 1448)


def rug_modern(tex):
    return Rug(from_above(tex["rug"]), 160, 230, 1.0, 7, knots=(0.5, 0.5), depth=0.09, curl=(1, 1, 34, 5.0)), {}, (1024, 1472)


def rug_round(tex):
    return Rug(from_above(tex["rug"], 1024), 150, 150, 0.9, 9, knots=(0.45, 0.45), depth=0.08, round_=True), {}, (1024, 1024)


def rug_runner(tex):
    return Rug(from_above(tex["rug"]), 70, 212, 0.9, 11, fringe=4.0, knots=(0.45, 0.4), depth=0.08), {}, (512, 1536)


def door_mat(tex):
    """Coconut fibre with a dark border."""
    r = np.random.default_rng(4)
    w, h = 768, 460
    hair = np.asarray(Image.fromarray((r.random((h, w)) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.9)), np.float32) / 255 - 0.5
    tone = 1 + 1.6 * hair + 0.07 * waves((h, w), 60, 5)
    colour = np.float32([0.46, 0.33, 0.2]) * tone[..., None]
    y, x = np.mgrid[0:h, 0:w]
    edge = np.minimum(np.minimum(x, w - x), np.minimum(y, h - y)) + 3 * waves((h, w), 5, 6)
    for lo, hi in ((0, 30), (44, 52)):
        colour = np.where(((edge > lo) & (edge < hi))[..., None], np.float32([0.13, 0.115, 0.1]) * tone[..., None], colour)
    worn = np.exp(-(((x - w * 0.52) / (w * 0.2)) ** 2) - ((y - h * 0.5) / (h * 0.36)) ** 2)[..., None]
    colour = colour * (1 - 0.2 * worn) + 0.05 * worn
    return Rug(Image.fromarray((np.clip(colour, 0, 1) * 255).astype(np.uint8)), 75, 45, 1.5, 13, knots=(0.35, 0.35), depth=0.16, wavy=0.05, tuft=0.5), {}, (768, 460)




# ---------------------------------------------------------------- curtains and blinds: the rail hangs 270 above the floor, the wall is y = 0


RAIL, OUT = 270.0, 8.0  # height of the rail and how far it stands in front of the wall
DRAPE = fabric("#cbc6bb", 0.2, 0.95, dirt=0.16, vary=0.02)


def hung(s, wide, cloth, folds, seed, material="drape", top=RAIL - 4.2, low=1.0, deep=None, loose=0.5, thick=0.5, tris=3600, rings=True, x0=0.0, cell=2.4, lean=0.0, share=1.0, detail=2, band=7.0, spread=0.0):
    """A curtain in folds: `cloth` centimetres of fabric on `wide` of rail. The folds are even at the tape and loosen on the way down."""
    n_u, n_v = int(folds * 13) + 1, int((top - low) / 6.5) + 1
    t, v = np.meshgrid(np.linspace(0, 1, n_u), np.linspace(0, 1, n_v))
    noise = lambda k, a, b: waves((n_v * 3, n_u * 2), a, seed * 7 + k, stretch=b, turn=math.pi / 2)[n_v : 2 * n_v, n_u // 2 : n_u // 2 + n_u]
    grow = np.clip(v * 1.15, 0, 1) ** 0.8
    phase = folds * t + loose * grow * (0.34 * noise(1, 26, 5.0) + 0.2 * noise(2, 13, 6.0)) * np.sin(np.pi * t) ** 0.35
    pitch = wide / folds
    full = deep or 0.5 * math.sqrt(max((cloth / folds) ** 2 - pitch**2, 1)) * 0.86
    even = 1 + loose * grow * (0.42 * noise(3, 20, 7.0) + 0.25 * noise(4, 36, 4.0))
    a = full * (0.62 + 0.38 * np.clip(v * 7, 0, 1)) * np.clip(even, 0.3, 1.6)
    p = 2 * np.pi * phase
    y = OUT + a * 0.5 * np.sin(p) + 0.12 * a * np.sin(2 * p + 0.8)
    x = x0 - wide / 2 + wide * t - 0.055 * pitch * np.sin(2 * p) + loose * grow * 0.28 * pitch * noise(5, 30, 6.0)
    x = x0 + (x - x0) * (1 + spread * grow * grow) + lean * v**1.5
    y = np.maximum(y, 1.2 + 0.2 * np.sin(p))
    z = top - (top - low) * v
    z = z + (0.9 * noise(6, 22, 1.0) * v**6 + 0.35 * np.sin(p) * v**10)
    if low < 3:
        z = np.maximum(z, 0.35)
    P = np.stack([x, y, z], -1)
    uv = np.stack([t * cloth, v * (top - low)], -1)
    hem_ = np.where((v * (top - low) < band) | (v * (top - low) > top - low - 7.5), thick * 1.5, thick)
    s.cloth(P, uv, material, hem_, tris, detail=detail, share=share, shift=(0, 0),
            rough=lambda n: 0.1 * creases(n, 46, seed, 0.25, stretch=2.5, turn=1.2) + 0.05 * waves(n, 18, seed + 1, stretch=2))
    if rings:
        for i in range(int(folds) + 1):
            k = (i + 0.25) / folds
            if k > 1:
                break
            j = int(round(k * (n_u - 1)))
            curtain_ring(s, float(P[0, j, 0]), float(P[0, j, 1]), top)
    return P, uv


def curtain_ring(s, x, y, top, metal="metal", tilt=None):
    """A ring on the rail with the hook that holds the tape."""
    r, z = 1.95, RAIL - 0.75
    a0 = tilt if tilt is not None else s.random.uniform(-7, 7)
    s.pipe([(x + 0.3 * math.sin(math.radians(i * 30)) * math.sin(math.radians(a0)), OUT + r * math.sin(math.radians(i * 30)), z + r * math.cos(math.radians(i * 30))) for i in range(13)], 0.22, metal, 6)
    s.pipe([(x, OUT, z - r), (x, OUT + 0.3, z - r - 0.6), (x, (OUT + y) / 2, top + 0.4), (x, y, top - 1.6)], 0.13, metal, 5)


def curtain_open(tex):
    s = Soft(301, False)
    hung(s, 45, 138, 6, 3, loose=0.75, tris=3400, spread=0.1, lean=1.5)
    return s, {"drape": DRAPE, "metal": BLACK_STEEL}, (1024, 1024)


def curtain_shut(tex):
    s = Soft(302, False)
    hung(s, 130, 225, 11, 8, loose=0.62, tris=4400)
    return s, {"drape": DRAPE, "metal": BLACK_STEEL}, (1024, 1024)


def curtain_sheer(tex):
    s = Soft(303, False)
    hung(s, 100, 205, 15, 14, loose=0.55, thick=0.4, tris=4200, band=4)
    return s, {"drape": fabric("#d9d8d3", 0.12, 0.9, dirt=0.08, vary=0.015), "metal": BLACK_STEEL}, (1024, 1024)


def curtain_torn(tex):
    """It hangs from three rings, slack between them; below it is ripped into strips."""
    s = Soft(304, False)
    wide, cell = 150.0, 4.0
    nx, ny = int(wide / cell) + 1, int(236 / cell) + 1
    u, v = np.meshgrid(np.linspace(0, wide, nx), np.linspace(0, 236, ny))
    hooks = ((0, -46), (int(nx * 0.4), -4), (int(nx * 0.72), 31))
    top = RAIL - 4.4
    at = np.interp(np.arange(nx), [h for h, _ in hooks] + [nx - 1], [x for _, x in hooks] + [48])
    k = np.linspace(0, 1, nx)
    x = np.broadcast_to(at, u.shape) + 0.0
    y = OUT + 5.5 * np.sin(2 * np.pi * 5.2 * k + 0.4)[None] * (0.7 + 0.3 * v / 236) + 0.6 * waves(u.shape, 9, 4)
    P = np.stack([x, y, top - v * 0.97], -1)
    pins = np.zeros(u.shape)
    for h, _ in hooks:
        pins[0, h] = 1
        P[0, h] = (P[0, h, 0], OUT, top)
    P = settle(P, _quads(ny, nx, True), rest=np.stack([u, 0 * u, -v], -1), frames=55, pins=pins, solids=[stop_box((-300, -20, 0), (300, 1.0, 320), 0)], gap=0.5, apart=0.5, bend=1.2, damp=10, quality=5)
    # The rip: a ragged line, higher where the strips are gone.
    fu, fv = finer(u, 2), finer(v, 2)
    line = 168 + 26 * np.sin(fu / 19 + 0.6) + 13 * np.sin(fu / 7.3 + 2) + 4.5 * waves(fu.shape, 11, 9) + 1.2 * waves(fu.shape, 5, 10) + 40 * np.exp(-(((fu - 62) / 9) ** 2)) - 66 * np.exp(-(((fu - 96) / 10) ** 2))
    slit = (np.abs(fu - 118 - 3 * np.sin(fv / 13)) < 1.1) & (fv > 92)
    whole = ~((fv > line) | slit)
    held = np.zeros_like(whole)
    held[0] = whole[0]
    while True:  # what no longer hangs on anything has fallen down
        more = held.copy()
        more[1:] |= held[:-1]
        more[:-1] |= held[1:]
        more[:, 1:] |= held[:, :-1]
        more[:, :-1] |= held[:, 1:]
        more &= whole
        if (more == held).all():
            break
        held = more
    s.cloth(finer(P, 2), np.stack([fu, fv], -1), "drape", 0.5, 3800, detail=0, shift=(0, 0), cut=~held,
            rough=lambda n: 0.14 * creases(n, 44, 5, 0.25) + 0.06 * waves(n, 18, 6))
    for h, x in hooks:
        curtain_ring(s, float(P[0, h, 0]), OUT, top)
    return s, {"drape": DRAPE, "metal": BLACK_STEEL}, (1024, 1024)


def curtain_rail(tex):
    """A black pole of 240 with balls at its ends, two brackets and a few spare rings at both ends."""
    s = Shape(305)
    s.rod((-120, OUT, RAIL), (120, OUT, RAIL), 1.15, "metal", 16, 0.1)
    for k in (-1, 1):
        s.lathe((k * 120, OUT, RAIL), [(1.35, 0), (1.35, k * 1.2), (1.0, k * 1.5), (1.0, k * 1.9), (2.0, k * 2.6), (2.4, k * 4.2), (2.0, k * 5.8), (0, k * 6.6)], "metal", 18, "x")
        x = k * 104
        s.lathe((x, 0, RAIL - 1.5), [(0, 0), (2.7, 0), (2.7, 0.5), (2.3, 0.8), (0.9, 1.0), (0.9, 6.6)], "metal", 18, "y")
        s.pipe([(x, 6.4, RAIL - 1.6), (x, 6.6, RAIL - 1.9), (x, OUT, RAIL - 2.1), (x, OUT + 1.5, RAIL - 1.5), (x, OUT + 2.0, RAIL - 0.2)], 0.5, "metal", 8)
        for i in range(3):
            curtain_ring(s, k * (110 + i * 2.1), OUT, RAIL - 4.4)
    return s, {"metal": BLACK_STEEL}, (512, 256)


def blind_roller(tex):
    s = Shape(306)
    y = 5.0
    for k in (-1, 1):
        x0, x1 = sorted((k * 60, k * 60.4))
        s.box((x0, 0, 264), (x1, 8.4, 270), "white", 0.15)
        s.box((x0 - 1.0, 0, 263.6), (x1 + 1.0, 0.4, 270), "white", 0.1)
    s.rod((-59.8, y, 267), (59.8, y, 267), 2.3, "cloth", 20, 0)
    low = 166.0
    rows = [[(x, y + 2.3 + 0.12 * math.sin(x / 31) + 0.1 * math.sin(z / 17), z) for x in np.linspace(-58.6, 58.6, 9)] for z in np.linspace(266, low, 9)]
    s.grid(rows, "cloth", grain="z")
    s.grid([[(x, q - 0.35, z) for x, q, z in row[::-1]] for row in rows], "cloth", grain="z")
    for k in (-1, 1):
        s.box((min(k * 58.6, k * 58.5), y + 1.95, low), (max(k * 58.6, k * 58.5), y + 2.3, 266), "cloth", 0)
    s.box((-58.7, y + 1.7, low - 1.4), (58.7, y + 2.7, low + 1.0), "white", 0.35, 2, grain="x")
    x, z0 = 60.9, 268.4  # the chain
    for dy in (-1.3, 1.3):
        for i in range(34):
            z = z0 - 2.6 * i
            s.box((x - 0.17, y + dy - 0.17, z - 0.85), (x + 0.17, y + dy + 0.17, z + 0.85), "chain", 0.1)
    s.lathe((60.4, y, 267), [(2.6, 0), (2.6, 1.0), (0, 1.0)], "white", 18, "x")
    s.box((x - 0.4, y - 1.6, 178), (x + 0.4, y + 1.6, 181.5), "white", 0.3)
    return s, {"cloth": fabric("#c9c5ba", 0.18, 0.9), "white": Look("#c9c8c3", 0.42, vary=0.03, dirt=0.25), "chain": Look("#bdbdb8", 0.4)}, (1024, 1024)


def blind_venetian(tex):
    """Slats of aluminium, let down to 128 above the floor, half open; two of them bent."""
    s = Shape(307)
    y, low, n = 5.0, 130.0, 58
    s.box((-60, 2.4, 266.2), (60, 7.6, 270), "white", 0.4, 2, grain="x")
    for x in (-52, 52):
        s.box((x - 2, 0, 265.8), (x + 2, 8, 270.3), "white", 0.2)
    step = (263.8 - low - 2.6) / (n - 1)
    r = random.Random(4)
    for i in range(n):
        z = 263.8 - step * i
        a = math.radians(-32 + r.uniform(-2.5, 2.5))
        bend = 2.2 if i == 31 else 1.2 if i == 32 else 0.0
        turn = r.uniform(-0.1, 0.1)
        rows = []
        for q, h in ((-1.25, 0), (-0.45, 0.16), (0.45, 0.16), (1.25, 0), (1.2, -0.05), (0, 0.06), (-1.2, -0.05), (-1.25, 0)):
            row = []
            for x in (-59.4, -30, -4, 6, 14, 59.4) if bend else (-59.4, 0, 59.4):
                drop = -bend * math.exp(-(((x - 6) / 7) ** 2)) - 0.12 * math.cos(x / 60 * math.pi / 2)
                row.append((x, y + q * math.cos(a) - h * math.sin(a) + turn * x / 60, z + q * math.sin(a) + h * math.cos(a) + drop))
            rows.append(row)
        s.grid(rows, "slat", grain="x")
    s.box((-59.4, y - 1.3, low - 1.2), (59.4, y + 1.3, low + 0.4), "white", 0.4, 2, grain="x")
    for x in (-44, 0, 44):
        for dy in (-1.35, 1.35):
            s.box((x - 0.12, y + dy - 0.05, low), (x + 0.12, y + dy + 0.05, 266.4), "cord", 0)
        s.rod((x + 0.6, y, low), (x + 0.6, y, 266.4), 0.09, "cord", 5, 0)
    s.rod((-54, 7.9, 266), (-53.4, 8.5, 178), 0.35, "clear", 6, 0.1)
    s.pipe([(54, 7.8, 266), (54.2, 8.2, 220), (54.4, 8.2, 172)], 0.12, "cord", 5)
    s.lathe((54.4, 8.2, 166), [(0, 6.4), (0.5, 6), (0.9, 2), (0.7, 0), (0, 0)], "white", 10)
    return s, {"slat": Look("#c6c6c2", 0.34, vary=0.03, dirt=0.12, smudge=0.08), "white": Look("#c9c8c3", 0.42, vary=0.03, dirt=0.25), "cord": Look("#c2c0b8", 0.8), "clear": Look("#aeb3b3", 0.15)}, (1024, 1024)


# ---------------------------------------------------------------- storage


def bookcase(s, half, deep, high, shelves, board=2.2, wood="wood", plinth=6.0, back="back"):
    """An empty bookcase; `shelves` are the heights of the upper sides of its boards, the lowest first."""
    for x in (-half, half - board):
        s.box((x, 0, 0), (x + board, deep, high), wood, 0.15)
    a, b = -half + board, half - board
    s.box((a, 0.2, high - board), (b, deep - 0.05, high), wood, 0.12, grain="x")
    s.box((a, 0.3, 1), (b, 0.8, high - 1), back, 0)
    s.box((a, deep - 2.6, 0), (b, deep - 1.2, plinth), wood, 0.1, grain="x")
    for i, z in enumerate(shelves):
        s.box((a, 0.8, z - board), (b, deep - (0.05 if i == 0 else 0.6), z), wood, 0.12, grain="x")
        if i:
            for x in (a + 0.02, b - 0.72):  # pins
                for y in (4, deep - 5):
                    s.box((x, y, z - board - 0.5), (x + 0.7, y + 0.7, z - board), "metal", 0.1)
    for x, k in ((a, 1), (b, -1)):  # the rows of holes for the pins
        for y in (4.35, deep - 4.65):
            for z in np.arange(shelves[0] + 14, high - 12, 6.4):
                lo, hi = sorted((x, x + k * 0.03))
                s.box((lo, y - 0.25, z - 0.25), (hi, y + 0.25, z + 0.25), "hole", 0)


WHITE_BOARD = Look("#cfcec9", 0.46, vary=0.025, dirt=0.3, smudge=0.1, grit=0.05, grit_size=0.2, scratch=0.12)


def bookcase_tall(tex):
    s = Shape(401)
    bookcase(s, 40, 30, 200, [8.2, 46, 81, 114, 145, 173])
    return s, {"wood": veneer(tex, "oak", "#cbd0d0", 0.5, 90), "back": veneer(tex, "oak", "#b8bcbc", 0.6, 90), "metal": STEEL, "hole": BLACK}, (1024, 1024)


def bookcase_low(tex):
    s = Shape(402)
    s.box((-1.1, 0.85, 8), (1.1, 29.1, 82.9), "wood", 0.12)
    bookcase(s, 50, 30, 85, [8.2, 46.5])
    return s, {"wood": WHITE_BOARD, "back": WHITE_BOARD, "metal": STEEL, "hole": BLACK}, (1024, 1024)


def _wardrobe(s, doors):
    """Carcass 120 x 60 x 210 in white, doors with a frame; `doors` = degrees that the left and the right one stand open."""
    half, deep, high, t = 60.0, 60.0, 210.0, 1.9
    front = deep - 2.2
    for x in (-half, half - t):
        s.box((x, 0, 0), (x + t, front, high), "white", 0.12)
    s.box((-half + t, 0.2, high - t), (half - t, front, high), "white", 0.1, grain="x")
    s.box((-half + t, 0.2, 8), (half - t, front, 8 + t), "white", 0.1, grain="x")
    s.box((-half + t, front - 3.2, 0), (half - t, front - 1.6, 8), "white", 0.1, grain="x")
    s.box((-half + t, 0.2, 2), (half - t, 0.8, high - 1), "white", 0)
    for side, turn in zip((-1, 1), doors):
        x0, x1 = (-half + 0.15, -0.15) if side < 0 else (0.15, half - 0.15)
        around_ = ("z", side * -turn, (side * (half - 0.4), front + 0.3, 0)) if turn else None
        y0, y1, z0, z1, f = front + 0.25, deep, 8.6, high - 0.4, 7.0
        s.box((x0 + f - 0.5, y0 + 0.4, z0 + f - 0.5), (x1 - f + 0.5, y1 - 0.75, z1 - f + 0.5), "white", 0, turn=around_)
        for a, b in (((x0, y0, z0), (x0 + f, y1, z1)), ((x1 - f, y0, z0), (x1, y1, z1))):
            s.box(a, b, "white", 0.18, 2, turn=around_)
        for a, b in ((z0, z0 + f), (z1 - f, z1), (92, 92 + f)):
            s.box((x0 + f, y0, a), (x1 - f, y1 - 0.02, b), "white", 0.18, 2, turn=around_, grain="x")
        hx = x1 - 3.4 if side < 0 else x0 + 3.4
        for z in (101, 117):
            s.rod((hx, y1 - 0.1, z), (hx, y1 + 2.4, z), 0.4, "metal", 8, 0, turn=lib.around(around_))
        s.rod((hx, y1 + 2.4, 99), (hx, y1 + 2.4, 119), 0.5, "metal", 10, 0.1, turn=lib.around(around_))
        for z in (30, 105, 180):  # hinges
            x = side * (half - t)
            s.box((min(x, x - side * 4.5), front - 5, z - 1.5), (max(x, x - side * 4.5) if turn else max(x, x - side * 0.8), front - 0.2, z + 1.5), "metal", 0.2)


def wardrobe_shut(tex):
    s = Shape(403)
    _wardrobe(s, (0, 0))
    return s, {"white": WHITE_BOARD, "metal": Look("#8f8f8d", 0.35, 1.0, vary=0.04, dirt=0.3)}, (1024, 1024)


def wardrobe_open(tex):
    s = Shape(404)
    _wardrobe(s, (0, 104))
    s.box((-58, 0.9, 178), (58, 54, 180), "white", 0.1, grain="x")
    s.rod((-58, 29, 170), (58, 29, 170), 1.25, "metal", 14, 0)
    for x in (-58, 57.4):
        s.lathe((x, 29, 170), [(0, 0), (2.2, 0), (2.2, 0.6), (0, 0.6)], "metal", 16, "x")
    s.rod((0, 29, 171), (0, 29, 178), 0.6, "metal", 10, 0)
    for z in (30, 50):  # two drawers low on the right, one not quite shut
        out = 3.5 if z == 50 else 0
        s.box((1.4, 10 + out, z - 19.4), (57.6, 53 + out, z - 0.6), "white", 0.2, grain="x")
        s.box((22, 52.96 + out, z - 6), (37, 53.6 + out, z - 4.6), "metal", 0.2)
    s.box((-0.95, 0.9, 10), (0.95, 53, 51), "white", 0.1)
    s.box((0, 0.9, 50.4), (58, 53.4, 52.2), "white", 0.1, grain="x")
    return s, {"white": WHITE_BOARD, "metal": Look("#8f8f8d", 0.35, 1.0, vary=0.04, dirt=0.3)}, (1024, 1024)


def shelf_wall(tex):
    """A board of oak on two black brackets; things stand on it at the height of the origin."""
    s = Shape(405)
    s.box((-45, 0.2, -3.2), (45, 22, 0), "wood", 0.25, 2, grain="x")
    for x in (-30, 30):
        s.box((x - 1.5, 0, -19), (x + 1.5, 0.5, -3.2), "metal", 0.1)
        s.box((x - 1.5, 0, -3.7), (x + 1.5, 19, -3.2), "metal", 0.1)
        s.pipe([(x, 0.4, -17.5), (x, 4, -14.6), (x, 11, -8.6), (x, 17.4, -3.6)], 0.5, "metal", 8)
        for z in (-7, -16.4):
            s.lathe((x, 0.5, z), [(0, 0.3), (0.45, 0.25), (0.6, 0)], "metal", 10, "y")
    return s, {"wood": veneer(tex, "oak", "#cbd0d0", 0.5, 90), "metal": BLACK_STEEL}, (1024, 512)


def shoe_rack(tex):
    """Slats of bamboo between two frames, 76 wide: shoes stand at 12, 32 and on the bench at 47."""
    s = Shape(406)
    for x in (-38, 34.8):
        for y in (0, 27):
            s.box((x, y, 0), (x + 3.2, y + 3, 45), "wood", 0.3, 2)
        for z in (7, 27, 41.6):
            s.box((x + 0.4, 3, z), (x + 2.8, 27, z + 3.2), "wood", 0.2, 1, grain="y")
    for z in (10.2, 30.2):
        for i in range(6):
            y = 2.6 + i * 4.4
            s.box((-35.6, y, z), (35.6, y + 2.6, z + 1.4), "wood", 0.25, 1, grain="x")
    for i in range(5):
        y = -0.6 + i * 6.3
        s.box((-39, y, 45), (39, y + 5.6, 47), "wood", 0.35, 2, grain="x")
    return s, {"wood": veneer(tex, "oak", "#d6d2c4", 0.45, 70)}, (1024, 512)


def coat_rack(tex):
    """A stand of bent beech, 182 high, hooks all around its head."""
    s = Shape(407)
    s.pipe([(0, 0, 14), (0, 0, 90), (0, 0, 174)], [2.1, 1.9, 1.8], "wood", 16)
    s.lathe((0, 0, 174), [(1.8, 0), (2.5, 0.8), (2.6, 2.6), (1.6, 4.0), (1.9, 5.4), (1.6, 7.2), (0, 8)], "wood", 16)
    for k in range(4):
        a = math.pi / 2 * k + 0.4
        c, d = math.cos(a), math.sin(a)
        s.pipe([(1.6 * c, 1.6 * d, 40), (3.4 * c, 3.4 * d, 30), (9 * c, 9 * d, 17), (17 * c, 17 * d, 8.5), (23 * c, 23 * d, 3.4), (26.5 * c, 26.5 * d, 1.3)], [0.9, 1.15, 1.25, 1.25, 1.2, 1.1], "wood", 10)
    s.pipe([(12.5 * math.cos(i * math.pi / 10), 12.5 * math.sin(i * math.pi / 10), 13.4) for i in range(21)], 0.75, "wood", 8)
    for k in range(6):
        a = math.pi / 3 * k
        c, d = math.cos(a), math.sin(a)
        s.pipe([(1.4 * c, 1.4 * d, 160), (5 * c, 5 * d, 158.4), (10 * c, 10 * d, 160), (14 * c, 14 * d, 165), (15.2 * c, 15.2 * d, 170.6), (14.4 * c, 14.4 * d, 174)], [0.8, 0.95, 0.95, 0.9, 0.85, 0.8], "wood", 9)
        s.lathe((14.4 * c, 14.4 * d, 174), [(0.8, -0.2), (1.35, 0.4), (1.35, 1.3), (0.8, 1.9), (0, 2)], "wood", 10)
        a += math.pi / 6
        c, d = math.cos(a), math.sin(a)
        s.pipe([(1.4 * c, 1.4 * d, 146), (5 * c, 5 * d, 144.5), (8.2 * c, 8.2 * d, 146.6), (9.4 * c, 9.4 * d, 150.4)], [0.75, 0.85, 0.85, 0.7], "wood", 8)
    s.lathe((0, 0, 146), [(1.8, -3), (2.4, -2.4), (2.4, 2.4), (1.8, 3)], "metal", 16)
    s.lathe((0, 0, 159.6), [(1.8, -3), (2.4, -2.4), (2.4, 2.4), (1.8, 3)], "metal", 16)
    return s, {"wood": veneer(tex, "walnut", "#c4a288", 0.4, 60, grit=0.02), "metal": BRASS_WARM}, (1024, 1024)


def wall_hooks(tex):
    """A board of 64 with five double hooks. The origin is in its middle."""
    s = Shape(408)
    s.box((-32, 0, -4.5), (32, 1.8, 4.5), "wood", 0.35, 2, grain="x")
    for i in range(5):
        x = -25 + 12.5 * i
        s.box((x - 1.0, 1.8, -3.6), (x + 1.0, 2.3, 3.0), "metal", 0.4, 2)
        s.pipe([(x, 2.1, 1.0), (x, 4.0, 1.4), (x, 6.6, 3.0), (x, 7.8, 5.4)], [0.55, 0.5, 0.45, 0.45], "metal", 8)
        s.lathe((x, 7.8, 5.4), [(0.45, -0.1), (0.85, 0.35), (0.6, 0.95), (0, 1.1)], "metal", 10)
        s.pipe([(x, 2.1, -1.8), (x, 3.4, -3.8), (x, 5.0, -4.2), (x, 5.9, -3.0), (x, 6.0, -2.0)], [0.5, 0.5, 0.45, 0.42, 0.4], "metal", 8)
        s.lathe((x, 6.0, -2.0), [(0.4, -0.1), (0.7, 0.25), (0.5, 0.75), (0, 0.9)], "metal", 10)
    return s, {"wood": veneer(tex, "oak", "#cbd0d0", 0.5, 80), "metal": BLACK_STEEL}, (512, 256)


def luggage_rack(tex):
    """Two crossed frames of dark wood with four straps; a suitcase lies on it at 48."""
    s = Shape(409)
    for k in (-1, 1):
        x = k * 30
        for j, w in ((-1, 0), (1, 2.2)):
            xx = x - k * w
            s.box((xx - 1.1, -1.4, -30), (xx + 1.1, 1.4, 30.6), "wood", 0.5, 2, turn=("x", j * 34, (xx, 0, 0)))
        s.lathe((x - k * 1.1, 0, 0), [(0, -2.6), (0.8, -2.5), (0.8, 2.5), (0, 2.6)], "metal", 12, "x")
    c, d = math.cos(math.radians(34)), math.sin(math.radians(34))
    for j in (-1, 1):
        y, z = 29.0 * d * j, 29.0 * c
        s.rod((-32, y, z), (32, y, z), 1.35, "wood", 12, 0.3, grain="x")
        s.rod((-29, y * 0.86, -z * 0.86), (29, y * 0.86, -z * 0.86), 0.95, "wood", 10, 0, grain="x")
    for i in range(4):
        x = -21 + 14 * i
        points = [(yy, 25.6 - 2.4 * (1 - (yy / 17) ** 2)) for yy in np.linspace(-17.2, 17.2, 9)]
        rows = [[(x - 2.4, yy, zz) for yy, zz in points], [(x + 2.4, yy, zz) for yy, zz in points]]
        s.grid(rows, "strap", grain="y")
        s.grid([[(a, b, h - 0.35) for a, b, h in row] for row in rows[::-1]], "strap", grain="y")
        for j in (-1, 1):
            s.rod((x - 2.4, 29.0 * d * j, z), (x + 2.4, 29.0 * d * j, z), 1.6, "strap", 12, 0)
    low = 30 * c + 1.4 * d
    for parts in s.parts.values():
        for o in parts:
            o.data.transform(mathutils.Matrix.Translation((0, 0, low / 100)))
    return s, {"wood": veneer(tex, "walnut", "#a88a72", 0.42, 70), "metal": BRASS_WARM, "strap": fabric("#2e2c2b", 0.3, 0.9)}, (1024, 512)


# ---------------------------------------------------------------- radiator, mirrors


ENAMEL = Look("#cfceca", 0.34, vary=0.02, dirt=0.35, smudge=0.1, grit=0.03)


def radiator_panel(tex):
    """A flat radiator, 100 x 60, its lower edge 12 above the floor, with a valve on its right."""
    s = Shape(501)
    z0, z1, half = 12.0, 72.0, 50.0
    for y0, k in ((9.0, 1), (4.4, -1)):  # two plates with pressed channels
        outline, n = [], 30
        p = 2 * (half - 1) / n
        for i in range(n):
            x = -half + 1 + p * i
            outline += [(x + p * 0.14, y0), (x + p * 0.3, y0 + k * 0.75), (x + p * 0.7, y0 + k * 0.75), (x + p * 0.86, y0)]
        s.profile([(half, y0)] + outline[::-1] + [(-half, y0), (-half, y0 - k * 0.5), (half, y0 - k * 0.5)], z0 + 3.4, z1 - 3.4, "paint", "z", 0)
        for z in (z0, z1 - 4.2):
            s.box((-half, y0 - 0.9, z), (half, y0 + 0.9, z + 4.2), "paint", 0.8, 3, grain="x")
    s.box((-half + 1, 5.2, z0 + 3), (half - 1, 8.4, z1 - 3), "gap", 0)
    for i in range(42):  # the grille on top
        x = -half + 1.6 + i * (2 * half - 3.2) / 41
        s.box((x - 0.45, 3.8, z1 - 1.0), (x + 0.45, 9.6, z1 - 0.2), "paint", 0)
    for y in (3.5, 9.3):
        s.box((-half, y, z1 - 1.0), (half, y + 0.5, z1), "paint", 0.1, grain="x")
    for k in (-1, 1):
        a, b = sorted((k * half, k * (half + 0.4)))
        s.box((a, 3.4, z0 + 0.6), (b, 9.8, z1), "paint", 0.15)
    for x in (-34, 34):
        s.box((x - 1.4, 0, z0 + 8), (x + 1.4, 3.6, z1 - 8), "paint", 0.1)
    s.rod((half, 6.7, z1 - 6), (half + 4.4, 6.7, z1 - 6), 1.0, "brass", 12, 0.1)  # valve with its head
    s.lathe((half + 4.2, 6.7, z1 - 6), [(0, -2), (1.5, -2), (1.6, 2.2), (1.3, 2.6)], "brass", 14, "y")
    s.lathe((half + 4.2, 6.7, z1 - 6), [(1.6, 2.4), (2.3, 2.9), (2.5, 4.2), (2.5, 8.2), (2.1, 9.6), (0, 9.8)], "white", 20, "y")
    s.rod((half + 4.2, 6.7, z1 - 7), (half + 4.2, 6.7, 0), 0.8, "paint", 10, 0)
    s.rod((half, 6.7, z0 + 5), (half + 2.4, 6.7, z0 + 5), 0.9, "brass", 10, 0.1)
    s.pipe([(half + 1.6, 6.7, z0 + 5), (half + 1.6, 6.7, 6), (half + 1.6, 6.7, 0)], 0.8, "paint", 10)
    for x in (half + 4.2, half + 1.6):
        s.lathe((x, 6.7, 0), [(1.7, 0), (1.7, 0.35), (0.9, 0.7)], "white", 14)
    s.lathe((-half - 0.3, 6.7, z1 - 5), [(1.1, 0), (1.1, -0.9), (0.5, -1.1), (0, -1.1)], "brass", 12, "x")
    return s, {"paint": ENAMEL, "gap": Look("#4a4a48", 0.8, dirt=0.2), "brass": Look("#a9a8a4", 0.3, 1.0, dirt=0.3), "white": Look("#cfceca", 0.45, dirt=0.2)}, (1024, 1024)


def _mirror(s, lo, hi, y0, y1, frame, width, bevel=0.3, turn=None):
    """A flat frame with glass 0.4 behind its front edge, as boxes of the slot Mirror."""
    x0, z0, x1, z1 = lo[0], lo[1], hi[0], hi[1]
    for a, b, grain in (((x0, y0, z0), (x0 + width, y1, z1), "z"), ((x1 - width, y0, z0), (x1, y1, z1), "z"), ((x0 + width, y0, z0), (x1 - width, y1 - 0.01, z0 + width), "x"), ((x0 + width, y0, z1 - width), (x1 - width, y1 - 0.01, z1), "x")):
        s.box(a, b, frame, bevel, 2, turn=turn, grain=grain)
    s.box((x0 + 0.3, y0 + 0.05, z0 + 0.3), (x1 - 0.3, y1 - 0.9, z1 - 0.3), "backing", 0, turn=turn, skip="+y")
    s.box((x0 + width - 0.3, y1 - 1.0, z0 + width - 0.3), (x1 - width + 0.3, y1 - 0.6, z1 - width + 0.3), "silver", 0, node="Mirror", turn=turn, skip="-y")


def mirror_tall(tex):
    """60 x 160, leaning: its foot stands 19 in front of the wall, its upper edge touches it."""
    s = Soft(502)
    _mirror(s, (-30, 0), (30, 160), -2.6, 0, "wood", 2.6, turn=("x", 6.5, (0, 0, 0)))
    for o in [o for parts in s.parts.values() for o in parts]:
        o.data.transform(mathutils.Matrix.Translation((0, -0.2075, 0.0)))
    return s, {"wood": veneer(tex, "oak", "#c4c8c6", 0.5, 90), "backing": Look("#6b5f50", 0.8)}, (512, 512)


def mirror_round(tex):
    s = Soft(503)
    s.lathe((0, 0, 0), [(33.0, 0), (34.6, 0), (35, 0.4), (35, 2.6), (34.7, 3.0), (34.2, 3.0), (34.0, 2.6), (34.0, 1.6)], "metal", 72, "y")
    s.lathe((0, 0, 0), [(0, 0.2), (34, 0.2)], "backing", 72, "y", facing=lambda c: (0, -1, 0))
    s.lathe((0, 0, 0), [(34.1, 1.8), (0, 1.8)], "silver", 72, "y", node="Mirror", facing=lambda c: (0, 1, 0))
    return s, {"metal": BRASS_WARM, "backing": Look("#3a3835", 0.8)}, (512, 512)


def mirror_hall(tex):
    """A mirror of 50 x 85 over a small shelf for keys; the shelf is 41 below the origin."""
    s = Soft(504)
    _mirror(s, (-25, -38), (25, 46), 0, 2.4, "wood", 3.4)
    s.box((-27, 0, -43), (27, 13, -41), "wood", 0.3, 2, grain="x")
    for x in (-27, 26):
        s.box((x, 0, -43), (x + 1.0, 13, -38.4), "wood", 0.2)
    s.box((-26, 12, -41), (26, 13, -39.4), "wood", 0.2, grain="x")
    for i in range(4):
        x = -18 + 12 * i
        s.pipe([(x, 6, -43), (x, 6, -45), (x, 6.6, -46.4), (x, 7.8, -46.6), (x, 8.4, -45.4)], 0.22, "metal", 6)
    return s, {"wood": veneer(tex, "walnut", "#d8c0a8", 0.42, 70), "metal": BRASS_WARM, "backing": Look("#6b5f50", 0.8)}, (512, 512)


# ---------------------------------------------------------------- blankets


def blanket_folded(tex):
    """A blanket of wool, folded: 46 x 34, 12 high."""
    s = Soft(601)
    s.cage = 0.004
    wide, layer, n, step = 46.0, 31.0, 5, 2.3
    path, r = [], step / 2
    for i in range(n):
        z = 1.1 + step * i
        run = np.linspace(0, 1, 12)
        ys = (-layer / 2 + layer * run) if i % 2 == 0 else (layer / 2 - layer * run)
        path += [(y, z) for y in ys]
        if i < n - 1:
            side = 1 if i % 2 == 0 else -1
            path += [(side * (layer / 2 + r * 1.25 * math.sin(a)), z + r - r * math.cos(a)) for a in np.linspace(0, math.pi, 7)[1:-1]]
    path = np.array(path)
    d = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(path, axis=0).T))])
    m, nu = len(path), 19
    u, v = np.meshgrid(np.linspace(0, wide, nu), d)
    k = path[:, 1] / path[:, 1].max()
    shift = 0.5 * waves((m, nu), 14, 3) + 1.0 * waves((m, 1), 9, 4)
    P = np.stack([u - wide / 2 + 0.8 * waves((m, 1), 16, 5), np.broadcast_to(path[:, :1], u.shape) * (1 + 0.012 * waves((m, nu), 12, 6)), path[:, 1:] + 0.0 * u], -1)
    P[..., 0] += 0.25 * shift
    P[..., 2] = P[..., 2] * (1 - 0.1 * np.abs(2 * u / wide - 1) ** 4) + 0.28 * k[:, None] * waves((m, nu), 11, 8).clip(-1.5, 2)
    P[..., 2] = np.maximum(P[..., 2], 1.0)
    s.cloth(P, np.stack([u, v], -1), "wool", 2.0, 2600, front=1, rough=lambda q: 0.05 * waves(q, 9, 2) + 0.1 * creases(q, 40, 4))
    for one in (s.fine, s.under):  # its layers lie too close for rays from outside: it is baked from itself
        for f in one.values():
            bpy.data.objects.remove(f)
        one.clear()
    return s, {"wool": fabric("#b9b2a5", 0.42, 0.97, grit=0.5, grit_size=0.35, vary=0.04)}, (1024, 1024)


def blanket_thrown(tex):
    """A blanket that somebody let fall: it lies in folds on whatever is flat."""
    s = Soft(602)
    s.cage = 0.006
    wide, long, cell = 125.0, 150.0, 3.4
    nx, ny = int(wide / cell) + 1, int(long / cell) + 1
    u, v = np.meshgrid(np.linspace(0, wide, nx), np.linspace(0, long, ny))
    x, y = (u - wide / 2) * 0.72, (v - long / 2) * 0.62
    z = 7 + 3.2 * (waves(u.shape, 9, 3, stretch=3.5, turn=0.7) + 0.6 * waves(u.shape, 6, 5, stretch=2.5, turn=-0.6)).clip(-1.6, 3)
    d = (x * 0.8 + y * 0.6) - 22  # one corner is folded back
    x, y, z = np.where(d > 0, x - 1.7 * d * 0.8, x), np.where(d > 0, y - 1.7 * d * 0.6, y), np.where(d > 0, z + np.minimum(d, 7), z)
    P = settle(np.stack([x, y, z], -1), _quads(ny, nx), rest=np.stack([u, v, 0 * u], -1), frames=55, solids=[stop_box((-300, -300, -40), (300, 300, 0), 0)], gap=0.6, apart=0.7, bend=5, damp=12, stiff=15, quality=5)
    for _ in range(5):  # wool lies in soft folds
        P[1:-1, 1:-1] = 0.5 * P[1:-1, 1:-1] + (P[:-2, 1:-1] + P[2:, 1:-1] + P[1:-1, :-2] + P[1:-1, 2:]) / 8
    s.cloth(P, np.stack([u, v], -1), "wool", 0.9, 3200, rough=lambda n: 0.12 * creases(n, 44, 5) + 0.05 * waves(n, 16, 7))
    return s, {"wool": fabric("#b9b2a5", 0.42, 0.97, grit=0.5, grit_size=0.35, vary=0.04)}, (1024, 1024)


def rug_floral(tex):
    return Rug(from_above(tex["rug"]), 155, 232, 0.9, 4, knots=(0.5, 0.42), depth=0.08), {}, (1024, 1536)


def rug_persian_blue(tex):
    return Rug(from_above(tex["rug"]), 200, 280, 0.9, 6, fringe=4.5, knots=(0.5, 0.45), depth=0.09, wavy=0.35), {}, (1024, 1456)
