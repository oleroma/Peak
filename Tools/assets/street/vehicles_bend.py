"""Bends vehicles the way sheet metal bends. A vehicle becomes a net of knots a few centimetres apart, held together by rods that give
way for good once they are bent too far. A slab comes down on it or something runs into it, and the model follows the net.

    net = Net(v.objects, cell=5)
    net.press(Slab(...), way=60)      # something hard comes down
    net.follow(v.objects)
"""
import math

import bpy
import bmesh
import mathutils
import mathutils.kdtree
import numpy

import vehicles_lib as vl


def dense(o, length):
    """Cuts long edges until none is longer than `length` cm: only points can move."""
    n = numpy.empty(len(o.data.loops) * 3, numpy.float32)
    o.data.corner_normals.foreach_get("vector", n)
    kept = o.data.attributes.new("kept", "FLOAT_VECTOR", "CORNER")
    kept.data.foreach_set("vector", n)
    b = bmesh.new()
    b.from_mesh(o.data)
    for _ in range(7):
        long = [e for e in b.edges if e.calc_length() > length / 100]
        if not long:
            break
        bmesh.ops.subdivide_edges(b, edges=long, cuts=1, use_grid_fill=False)
        bmesh.ops.triangulate(b, faces=[f for f in b.faces if len(f.verts) > 3])
    b.to_mesh(o.data)
    b.free()
    n = numpy.empty(len(o.data.loops) * 3, numpy.float32)
    o.data.attributes["kept"].data.foreach_get("vector", n)
    o.data.attributes.remove(o.data.attributes["kept"])
    n = n.reshape(-1, 3)
    o.data.normals_split_custom_set((n / numpy.maximum(numpy.linalg.norm(n, axis=1, keepdims=True), 1e-9)).tolist())


class Slab:
    """A hard thing with flat faces. `at` is the middle of its underside in cm (Blender's axes), `size` its length, width and thickness, `tilt`
    its turn as three angles in degrees. It comes along `way`, a direction, and ends at `at`."""

    def __init__(self, at, size, tilt=(0, 0, 0), way=(0, 0, -1)):
        self.at, self.size = numpy.array(at, float) / 100, numpy.array(size, float) / 100
        self.axes = numpy.array(mathutils.Euler([math.radians(a) for a in tilt]).to_matrix())  # columns
        self.way = numpy.array(way, float) / numpy.linalg.norm(way)

    def out_of(self, x, back):
        """Moves the points that are inside it out of its underside. `back` is how far, in metres, it still has to come."""
        q = (x - self.at + self.way * back) @ self.axes
        inside = (abs(q[:, 0]) < self.size[0] / 2) & (abs(q[:, 1]) < self.size[1] / 2) & (q[:, 2] > 0) & (q[:, 2] < self.size[2])
        x[inside] -= self.axes[:, 2] * q[inside, 2:3]
        return inside


class Net:
    def __init__(self, objects, cell=5.0, firm=28.0, hard=(), give=0.02, seed=1):
        """`firm`: below this height in cm the car hardly gives way, floor and sills are strong. `hard` are boxes (lo, hi) in cm that nothing gets
        into, such as the engine. `give` is how far a rod may be bent before it stays bent."""
        self.cell, self.give, self.hard = cell / 100, give, [(numpy.array(a) / 100, numpy.array(b) / 100) for a, b in hard]
        random = numpy.random.default_rng(seed)
        samples = []
        for o in objects:
            o.data.calc_loop_triangles()
            p = vl.points(o)
            t = numpy.empty(len(o.data.loop_triangles) * 3, numpy.int32)
            o.data.loop_triangles.foreach_get("vertices", t)
            a, b, c = (p[t.reshape(-1, 3)[:, k]] for k in range(3))
            area = numpy.linalg.norm(numpy.cross(b - a, c - a), axis=1) / 2
            of = numpy.repeat(numpy.arange(len(a)), numpy.ceil(area / (self.cell * 0.4) ** 2).astype(int))
            u, w = random.random((2, len(of), 1))
            over = (u + w) > 1
            u, w = numpy.where(over, 1 - u, u), numpy.where(over, 1 - w, w)
            samples += [p, a[of] + (b - a)[of] * u + (c - a)[of] * w]
        p = numpy.concatenate(samples).astype(float)
        key, of = numpy.unique(self._key(numpy.floor(p / self.cell).astype(numpy.int64)), return_inverse=True)
        n = numpy.bincount(of)
        self.rest = numpy.stack([numpy.bincount(of, p[:, k]) / n for k in range(3)], 1)
        self.x = self.rest.copy()
        self.yields = numpy.where(self.rest[:, 2] < firm / 100, 0.04, 1.0)  # how readily a knot moves
        self._rods()

    @staticmethod
    def _key(c):
        return (c[:, 0] + 2048) * 4096 * 4096 + (c[:, 1] + 2048) * 4096 + c[:, 2] + 2048

    def _near(self, x, size, reach):
        """Pairs of knots less than `reach` cells of `size` apart along each axis."""
        c = numpy.floor(x / size).astype(numpy.int64)
        key = self._key(c)
        order = numpy.argsort(key, kind="stable")
        ranked, pairs = key[order], []
        steps = [(a, b, d) for a in range(-reach, reach + 1) for b in range(-reach, reach + 1) for d in range(-reach, reach + 1) if (a, b, d) >= (0, 0, 0)]
        for step in steps:
            want = self._key(c + numpy.array(step))
            lo, hi = numpy.searchsorted(ranked, want, "left"), numpy.searchsorted(ranked, want, "right")
            count = hi - lo
            i = numpy.repeat(numpy.arange(len(x)), count)
            k = numpy.arange(count.sum()) - numpy.repeat(numpy.cumsum(count) - count, count) + numpy.repeat(lo, count)
            j = order[k]
            if step == (0, 0, 0):
                keep = i < j
                i, j = i[keep], j[keep]
            pairs.append(numpy.stack([i, j]))
        return numpy.concatenate(pairs, 1)

    def _rods(self):
        x = self.rest
        i, j = self._near(x, self.cell, 3)
        d = numpy.linalg.norm(x[i] - x[j], axis=1) / self.cell
        close = d < 1.8
        far = (d > 2.3) & (d < 3.1) & (numpy.random.default_rng(2).random(len(d)) < 0.25)  # they keep the sheet from folding like cloth
        self.i, self.j = numpy.concatenate([i[close], i[far]]), numpy.concatenate([j[close], j[far]])
        self.strong = numpy.concatenate([numpy.ones(close.sum()), numpy.full(far.sum(), 0.35)])
        self.long = numpy.linalg.norm(x[self.i] - x[self.j], axis=1)
        self.first = self.long.copy()
        self.known = numpy.unique(numpy.minimum(i[d < 2.2], j[d < 2.2]) * len(x) + numpy.maximum(i[d < 2.2], j[d < 2.2]))
        print(f"net: {len(x)} knots, {len(self.i)} rods", flush=True)

    def weaken(self, choose, factor):
        """Rods whose middle `choose(points in cm)` picks start out shorter or longer by this factor: heat has pulled them."""
        m = choose((self.rest[self.i] + self.rest[self.j]) * 50)
        self.long[m] *= factor

    def cut(self, choose):
        """Takes out the rods whose two ends `choose(points in cm)` tells apart: a door hangs loose, a body is torn."""
        a, b = choose(self.rest[self.i] * 100), choose(self.rest[self.j] * 100)
        self._keep(a == b)

    def _keep(self, m):
        self.i, self.j, self.strong, self.long, self.first = self.i[m], self.j[m], self.strong[m], self.long[m], self.first[m]

    def _pull(self, rounds, touch):
        n = len(self.x)
        w = self.yields
        for _ in range(rounds):
            d = self.x[self.j] - self.x[self.i]
            now = numpy.sqrt((d * d).sum(1)) + 1e-9
            f = (self.strong * (now - self.long) / (now * (w[self.i] + w[self.j])))[:, None] * d
            move = numpy.stack([numpy.bincount(self.i, f[:, k], n) - numpy.bincount(self.j, f[:, k], n) for k in range(3)], 1)
            self.x += move * (w / self.busy * 1.6)[:, None]
            touch()

    def _apart(self):
        """What was not joined keeps its distance: a roof lies on the seats and does not go through them."""
        i, j = self._near(self.x, self.cell * 0.8, 1)
        d = self.x[j] - self.x[i]
        now = numpy.sqrt((d * d).sum(1)) + 1e-9
        m = now < self.cell * 0.8
        i, j, d, now = i[m], j[m], d[m], now[m]
        strange = ~numpy.isin(numpy.minimum(i, j) * len(self.x) + numpy.maximum(i, j), self.known)
        i, j, d, now = i[strange], j[strange], d[strange], now[strange]
        w = self.yields
        f = ((self.cell * 0.8 - now) / (now * (w[i] + w[j])))[:, None] * d * 0.5
        n = len(self.x)
        self.x += numpy.stack([numpy.bincount(j, f[:, k], n) - numpy.bincount(i, f[:, k], n) for k in range(3)], 1) * w[:, None]

    def press(self, *slabs, way=60.0, step=1.0, rounds=14, tear=0.45, sag=0.0):
        """The slabs come the last `way` cm to where they stop. `tear`: a rod that got longer by this share breaks. `sag` in cm: how far knots
        sink with every step where nothing holds them."""
        for back in numpy.arange(way, -step / 2, -step) / 100:
            self.busy = numpy.maximum(numpy.bincount(self.i, self.strong, len(self.x)) + numpy.bincount(self.j, self.strong, len(self.x)), 1.0)

            def touch():
                for s in slabs:
                    s.out_of(self.x, max(back, 0.0))
                for lo, hi in self.hard:
                    q = numpy.minimum(self.x - lo, hi - self.x)
                    inside = (q > 0).all(1) & self.outside(lo, hi)
                    top = inside & (hi[2] - self.x[:, 2] < 0.25)
                    self.x[top, 2] = hi[2]
                self.x[:, 2] = numpy.maximum(self.x[:, 2], numpy.minimum(self.rest[:, 2], 0.0))

            if sag:
                self.x[:, 2] -= sag / 100 * self.yields
            self._pull(rounds, touch)
            self._apart()
            touch()
            now = numpy.linalg.norm(self.x[self.i] - self.x[self.j], axis=1)
            bent = (now - self.long) / self.long
            over = numpy.sign(bent) * numpy.maximum(abs(bent) - self.give, 0)
            self.long *= 1 + 0.7 * over
            if tear:
                self._keep(now < self.first * (1 + tear))

    def outside(self, lo, hi):
        return ((self.rest < lo) | (self.rest > hi)).any(1)

    def follow(self, objects, near=5):
        """The model goes where the net went: every point with the turn and the move of the knots next to it."""
        n = len(self.x)
        a, b = self.rest[self.j] - self.rest[self.i], self.x[self.j] - self.x[self.i]
        m = numpy.zeros((n, 3, 3))
        for r in range(3):
            for c in range(3):
                v = b[:, r] * a[:, c]
                m[:, r, c] = numpy.bincount(self.i, v, n) + numpy.bincount(self.j, v, n)
        m += numpy.eye(3) * (numpy.trace(m, axis1=1, axis2=2)[:, None, None] * 1e-3 + 1e-9)
        u, _, vt = numpy.linalg.svd(m)
        flip = numpy.linalg.det(u @ vt) < 0
        u[flip, :, 2] *= -1
        turn = u @ vt
        tree = mathutils.kdtree.KDTree(n)
        for k, p in enumerate(self.rest):
            tree.insert(p, k)
        tree.balance()
        for o in objects:
            p = vl.points(o).astype(float)
            found = [tree.find_n(q, near) for q in p]
            which = numpy.array([[h[1] for h in hits] for hits in found])
            d = numpy.array([[h[2] for h in hits] for hits in found])
            w = numpy.exp(-(d / (self.cell * 0.9)) ** 2) + 1e-6 / (d + 1e-3)
            w /= w.sum(1, keepdims=True)
            r = p[:, None, :] - self.rest[which]
            made = (w[..., None] * (numpy.einsum("vkab,vkb->vka", turn[which], r) + self.x[which])).sum(1)
            mean = numpy.einsum("vk,vkab->vab", w, turn[which])
            normals = numpy.empty(len(o.data.loops) * 3, numpy.float32)
            o.data.corner_normals.foreach_get("vector", normals)
            corner = numpy.empty(len(o.data.loops), numpy.int32)
            o.data.loops.foreach_get("vertex_index", corner)
            normals = numpy.einsum("vab,vb->va", mean[corner], normals.reshape(-1, 3))
            o.data.vertices.foreach_set("co", made.astype(numpy.float32).reshape(-1))
            o.data.update()
            o.data.normals_split_custom_set((normals / numpy.maximum(numpy.linalg.norm(normals, axis=1, keepdims=True), 1e-9)).tolist())
