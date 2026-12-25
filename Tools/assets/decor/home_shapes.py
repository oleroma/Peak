"""What homes and hotel rooms need and nobody offers: beds with their bedding, curtains, lamps, wardrobes, radiators. One function
each, in centimetres and in the coordinates of CityLayout.h (z up, y towards whoever uses the thing). decor.py bakes them.

Three tools stand at the beginning. `Cloth` lays, hangs and throws cloth: a grid of points that keep their distances, fall and
are pushed out of what is in their way. `Soft` is a Shape that bakes itself: cloth is laid fine and shown by few triangles, its
folds go into the normal map, and lamps get a picture of the light on their shades. `waves` and `creases` make the small disorder.
"""
import math
import random

import bmesh
import bpy
import mathutils
import numpy as np
from mathutils.bvhtree import BVHTree
from PIL import Image, ImageDraw, ImageFilter

import props_lib as lib
from props_lib import Look, Shape
from props_shapes import BLACK, CHROME, STEEL, STEEL_X, painted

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


class Soft(Shape):
    def __init__(self, seed=1, ground_blocks=True):
        super().__init__(seed)
        self.fine, self.share, self.light, self.floor = {}, {}, {}, ground_blocks
        self.keep_all = set()

    def cloth(self, P, uv, material, thick=0.5, tris=2400, front=1, rough=None, detail=2, share=1.0, node="", tint=(1, 1, 1), back=True, shift=None):
        """A sheet from a grid of points. `uv` are centimetres on the flat sheet, `thick` a number or one per point, `front` the
        side of the normal (u x v) that the picture shows, `rough` small folds as a function of the shape of the fine grid."""
        P, uv = np.asarray(P, float), np.asarray(uv, float)
        t = np.broadcast_to(np.asarray(thick, float), P.shape[:2])
        shift = np.array(shift if shift is not None else (self.random.random() * 300, self.random.random() * 300))
        fp, ft, fuv = finer(P, detail), finer(t, detail), finer(uv, detail)
        out = ft / 2 + (rough(fp.shape[:2]) if rough else 0)
        fine = _mesh("fine", fp + normals(fp) * (out * front)[..., None], _quads(*fp.shape[:2], flip=front < 0), fuv + shift, material, tint)
        middle = _mesh("low", P, _quads(*P.shape[:2], flip=front < 0), uv, material, tint, more=("atlas",))
        wide = middle.data.uv_layers.new(name="thick")
        faces = _quads(*P.shape[:2], flip=front < 0)
        wide.uv.foreach_set("vector", np.stack([t.ravel()[faces.ravel()]] * 2, -1).astype(np.float32).ravel())
        lib.select([middle])
        want = tris / 2 if back else tris
        m = middle.modifiers.new("slim", "DECIMATE")
        m.ratio, m.use_collapse_triangulate = min(1.0, want / lib.triangles(middle)), True
        bpy.ops.object.modifier_apply(modifier="slim")
        o = self._shell(middle, material, tint, back)
        self.fine[o.name], self.share[o.name] = fine, share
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
            strip = [(b, a, a + n) for a, b in rim] + [(b, a + n, b + n) for a, b in rim]
            points, uvs = np.concatenate([up, down]), np.concatenate([uv, uv])
            faces = np.concatenate([tri, tri[:, ::-1] + n, np.array(strip, np.int32).reshape(-1, 3)])
            side = np.concatenate([side, np.ones(len(tri) + len(strip), np.int32)])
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
        cloths = {}
        for i, (o, node) in enumerate(pieces):
            _number(o, "piece", i)
            _number(o, "slot", slots.index(node or name))
            if o.name in self.fine:
                cloths[i] = self.fine[o.name]
            else:
                o.data.uv_layers.new(name="atlas")
        share = np.array([self.share.get(o.name, 1.0) for o, _ in pieces])
        o = lib.join([o for o, _ in pieces], name)
        self._unwrap(o, share, cloths, max(size), margin)
        self._smooth(o, cloths)
        files = self._pictures(o, cloths, looks, size, folder, name, samples, dirt_reach, quality, margin)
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
        for f in self.fine.values():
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
        shift = np.where(hard, 0, piece * 7.0)  # sheets lie apart, or they would count as one island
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

    def _pictures(self, o, cloths, looks, size, folder, name, samples, dirt_reach, quality, margin):
        width, height = size
        scene = bpy.context.scene
        scene.cycles.samples, scene.cycles.use_denoising = samples, False
        kinds = ["color", "orm", "normal"] + (["emissive"] if self.light else [])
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
            picture = Image.fromarray((a.reshape(height, width, 4)[::-1, :, :3] * 255 + 0.5).clip(0, 255).astype(np.uint8))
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
        r.inputs[3].default_value, r.inputs[4].default_value = least, 1.0
        c = new("ShaderNodeCombineColor")
        for i in range(3):
            link(r.outputs[0], c.inputs[i])
        return c.outputs[0]


# ---------------------------------------------------------------- looks


def fabric(colour, weave=0.0, rough=0.9, **more):
    return Look(colour, rough, **{"weave": weave, "vary": 0.035, "dirt": 0.22, "smudge": 0.04, "grit": 0.12, "grit_size": 0.3, **more})


def veneer(tex, name, tone="#ffffff", rough=0.5, cm=100, **more):
    return Look(tone, rough, picture=tex[name], picture_cm=cm, **{"vary": 0.05, "dirt": 0.3, "smudge": 0.1, "grit": 0.05, "scratch": 0.15, **more})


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


def bed_double_made(tex):
    s = Soft(101)
    half, y0, y1, top = 80.0, 8.0, 208.0, 50.0
    oak_bed(s, half, 200, top, 98)
    s.box((-half + 0.4, y0, 26), (half - 0.4, y1, top), "sheet", 4.5, 4)
    # The duvet lies a little askew, hangs over three sides and is turned back at the pillows.
    c = 4.2
    nx, ny, back = 49, 53, 6
    x, r = np.meshgrid((np.arange(nx) - (nx - 1) / 2) * c, np.arange(ny))
    along = np.abs(r - back) * c
    P = np.stack([x + 1.5 + 0.012 * along, y0 + 40 + along + 0.8 * np.sin(x / 40), np.where(r < back, top + 13.5, top + 6.0) + 0.02 * r], -1)
    d = Cloth(P, c * 1.015, c * 1.015, thick=4.6, squash=0.5, shear=0.3, bend=0.25, bulk=0.06)
    d.solids += [block((-half, y0, 20), (half, y1, top), 5), block((-half - 5, 0, 15), (half + 5, y1 + 11, 37), 2), ground(0)]
    d.P[..., 2] += 0.5 * waves(P.shape[:2], 9, 3)
    d.run(70, rounds=10).finer().run(45, rounds=10)
    uv = d.rest()
    t = hem(uv.shape[:2], d.du, d.dv, 4.6, 9, 0.7) * quilt(uv, 40, 0.3)
    s.cloth(d.P, uv, "duvet", t, 3400, rough=lambda n: 0.16 * creases(n, 60, 5) + 0.12 * waves(n, 45, 6) + 0.05 * waves(n, 16, 8), share=1.15)
    a, b = pillow(76, 48, 8.5, 11), pillow(76, 48, 9, 12)
    for x, sides, lean, turn, seed in ((-39, a, 62, 3, 1), (40, b, 60, -4, 2)):
        add_pillow(s, sides, "pillow", 620, lambda p: turned(p, x=lean, z=turn, at=(x, y0 + 11.5, top + 22.5)), seed)
    for x, sides, lean, turn, seed in ((-36, b, 25, -7, 3), (41, a, 22, 5, 4)):
        add_pillow(s, sides, "case", 620, lambda p: turned(p, x=lean, z=turn, at=(x, y0 + 34, top + 9.5)), seed)
    looks = {"wood": veneer(tex, "oak", "#e2cdb0", 0.5), "sheet": fabric("#cfccc6", 0.16), "duvet": fabric("#c9c6bf", 0.16), "pillow": fabric("#d8d6d0", 0.16), "case": fabric("#c9c6bf", 0.16)}
    return s, looks, (2048, 2048)
