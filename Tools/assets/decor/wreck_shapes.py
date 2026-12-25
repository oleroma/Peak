"""What the disaster did to the rooms, minutes ago: torn walls, fallen ceilings, glass, furniture thrown over, ash.

One function for each model at the end of the file, for decor.py. Before them the tools, because broken things need more than the
bevelled parts of props_lib.py: boards with torn edges, bent profiles, heaps that physics lets come to rest, and looks with
crumbs, fibres, dust and soot. Lengths are centimetres in the coordinates of the layout (x right, y towards the viewer, z up).
"""
import math
import pathlib
import random
import tempfile

import bmesh
import bpy
import mathutils
import numpy as np
from mathutils.bvhtree import BVHTree
from PIL import Image, ImageDraw, ImageFilter

import props_lib
import props_shapes
from props_lib import Look, Shape, rgb

# ---------------------------------------------------------------- noise and lines


def noise(p, size, seed=0, octaves=3, rough=0.5):
    """Smooth noise, about -1 to 1, at points in cm; `size` is the width of a bump."""
    p = np.atleast_2d(np.asarray(p, float))
    if p.shape[-1] < 3:
        p = np.concatenate([p, np.zeros((*p.shape[:-1], 3 - p.shape[-1]))], -1)
    out, share, whole = 0.0, 1.0, 0.0
    for o in range(octaves):
        q = p / size * 2**o + 71.7 + seed * 13.37 + o * 5.31
        i = np.floor(q)
        f = q - i
        f, i = f * f * (3 - 2 * f), i.astype(np.int64)
        value = 0.0
        for k in range(8):
            d = np.array([k & 1, k >> 1 & 1, k >> 2 & 1])
            j = i + d
            h = (j[..., 0] * 73856093) ^ (j[..., 1] * 19349663) ^ (j[..., 2] * 83492791) ^ (seed * 7919 + o * 104729)
            h = ((h ^ (h >> 13)) * 1274126177) & 0x7FFFFFFF
            h = ((h ^ (h >> 16)) & 0xFFFF) / 32767.5 - 1
            value = value + h * np.prod(np.where(d, f, 1 - f), -1)
        out, whole, share = out + share * value, whole + share, share * rough
    return np.clip(out / whole * 1.7, -1, 1)


def torn(points, r, step=2.0, sway=0.10, rag=0.5):
    """A line through the points as plasterboard breaks: straight for a hand's width, then a corner, crumbly all along."""
    line = [np.array(p, float) for p in points]
    while True:
        longer, split = [line[0]], False
        for a, b in zip(line, line[1:]):
            long = np.linalg.norm(b - a)
            if long > step * 1.6:
                split = True
                k = r.uniform(0.35, 0.65)
                aside = np.array([-(b - a)[1], (b - a)[0]]) * r.uniform(-1, 1) * (sway if long > 7 else 0.05)
                longer.append(a + (b - a) * k + aside)
            longer.append(b)
        line = longer
        if not split:
            break
    out = np.array(line)
    out[1:-1] += np.stack([noise(out[1:-1], 3.1, r.randrange(999), 2), noise(out[1:-1], 3.1, r.randrange(999), 2)], -1) * rag
    return out


def smooth(x, lo, hi):
    t = np.clip((x - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


# ---------------------------------------------------------------- meshes


def unit(v):
    v = np.asarray(v, float)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


class Mesh:
    """Points and faces, for each face its look, for each point its place in the picture of that look (`src`) and, where we know
    better than Blender how the thing lies flat, its place in cm on the picture that will be baked (`flat`)."""

    def __init__(self):
        self.points, self.faces, self.looks, self.given = [], [], [], []
        self.src, self.flat, self.tint = [], [], []
        self.islands = 0

    def add(self, points, faces, look, out, src=None, flat=None, tint=(1, 1, 1)):
        """`out` says where the outside is, one way for all or one for each point: faces that look inside are turned."""
        points, start = np.asarray(points, float), len(self.points)
        out = np.broadcast_to(np.asarray(out, float), points.shape)
        tint = np.broadcast_to(np.asarray(tint, float), points.shape)
        self.islands += 1
        for f in faces:
            f = [int(k) for k in dict.fromkeys(f)]
            if len(f) < 3:
                continue
            a = points[f]
            n = sum(np.cross(a[i] - a[0], a[i + 1] - a[0]) for i in range(1, len(f) - 1))
            if n @ out[f].sum(0) < 0:
                f = f[::-1]
            self.faces.append([start + k for k in f])
            self.looks.append(look)
            self.given.append(flat is not None)
        self.points += points.tolist()
        self.tint += tint.tolist()
        self.flat += (np.asarray(flat, float) + [self.islands * 1000.0, 0]).tolist() if flat is not None else [[0, 0]] * len(points)
        self.src += np.asarray(src, float).tolist() if src is not None else [None] * len(points)
        return self

    def join(self, other, matrix=None):
        """Takes over another mesh, moved by a matrix or by a function of its points."""
        start = len(self.points)
        points = np.array(other.points)
        if callable(matrix):
            points = matrix(points)
        elif matrix is not None:
            m = np.array(matrix)
            points = points @ m[:3, :3].T + m[:3, 3]
        self.points += points.tolist()
        self.faces += [[start + k for k in f] for f in other.faces]
        self.looks += other.looks
        self.given += other.given
        self.src += other.src
        self.tint += other.tint
        self.flat += [[a + self.islands * 1000.0, b] for a, b in other.flat]
        self.islands += other.islands
        return self

    def cloud(self):
        return np.array(self.points)

    def count(self):
        return sum(len(f) - 2 for f in self.faces)

    # ---- parts

    def sheet(self, rows, look, out, src=None, tint=(1, 1, 1), flat=True, wrap=False):
        """A net of quads through rows of points."""
        rows = np.asarray(rows, float)
        m, n = rows.shape[:2]
        faces = [(i * n + j, i * n + j + 1, (i + 1) * n + j + 1, (i + 1) * n + j) for i in range(m - 1) for j in range(n - 1)]
        out = np.asarray(out, float)
        out = out.reshape(-1, 3) if out.ndim == 3 else np.broadcast_to(out[:, None], rows.shape).reshape(-1, 3) if out.ndim == 2 and len(out) == m and m != n else out
        places = None
        if flat:
            across = np.concatenate([np.zeros((m, 1)), np.linalg.norm(np.diff(rows, axis=1), axis=2).cumsum(1)], 1)
            along = np.concatenate([np.zeros((1, n)), np.linalg.norm(np.diff(rows, axis=0), axis=2).cumsum(0)], 0)
            places = np.stack([along.mean(1, keepdims=True) + 0 * across, across - across[:, n // 2:n // 2 + 1]], -1).reshape(-1, 2)
        tint = np.asarray(tint, float)
        return self.add(rows.reshape(-1, 3), faces, look, out, None if src is None else np.asarray(src).reshape(-1, 2), places, tint.reshape(-1, 3) if tint.ndim == 3 else tint)

    def tube(self, points, radius, look, sides=8, tint=(1, 1, 1), ends=True, end_look=None):
        points = [np.array(p, float) for p in points]
        radii = radius if isinstance(radius, (list, tuple, np.ndarray)) else [radius] * len(points)
        up, rings, outs = None, [], []
        for i, p in enumerate(points):
            d = unit(points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)])
            if up is None:
                up = unit(np.cross(d, [0.31, 0.52, 0.8]))
            up = unit(up - d * (up @ d))
            side = np.cross(d, up)
            a = np.linspace(0, 2 * math.pi, sides + 1)
            way = up * np.cos(a)[:, None] + side * np.sin(a)[:, None]
            rings.append(p + way * radii[i])
            outs.append(way)
        self.sheet(rings, look, np.array(outs), tint=tint)
        if ends:
            for ring, d in ((rings[0], points[0] - points[1]), (rings[-1], points[-1] - points[-2])):
                self.add(ring[:-1], [list(range(sides))], end_look or look, d, flat=ring[:-1, :2] * 0 + np.stack([np.cos(a[:-1]), np.sin(a[:-1])], -1) * radii[0], tint=tint)
        return self

    def leaf(self, rows, thick, front, back=None, rim=None, src=None, tint=(1, 1, 1)):
        """A thin sheet through rows of points, with two sides and a rim. `thick` may differ from point to point."""
        rows = np.asarray(rows, float)
        n = unit(np.cross(np.gradient(rows, axis=1), np.gradient(rows, axis=0)))
        thick = np.broadcast_to(np.asarray(thick, float), rows.shape[:2])[..., None]
        a, b = rows + n * thick / 2, rows - n * thick / 2
        self.sheet(a, front, n, src=src, tint=tint)
        self.sheet(b, back or front, -n, src=src, tint=tint)
        for i, j in ((slice(None), 0), (slice(None), -1), (0, slice(None)), (-1, slice(None))):
            edge_a, edge_b = a[i, j], b[i, j]
            inner = rows[i, 1 if j == 0 else -2] if isinstance(i, slice) else rows[1 if i == 0 else -2, j]
            self.sheet(np.stack([edge_a, edge_b], 1), rim or back or front, rows[i, j] - inner, tint=(1, 1, 1))
        return self

    def sweep(self, frames, outline, look, tint=(1, 1, 1), caps=True):
        """Pushes a closed flat outline along frames of (origin, across, up). Every edge of the outline stays hard."""
        o = np.asarray(outline, float)
        area = 0.5 * np.sum(o[:, 0] * np.roll(o[:, 1], -1) - np.roll(o[:, 0], -1) * o[:, 1])
        at = np.array([[f[0] + p[0] * f[1] + p[1] * f[2] for p in o] for f in np.asarray(frames, float)])
        for j in range(len(o)):
            k = (j + 1) % len(o)
            d = (o[k] - o[j]) * (1 if area > 0 else -1)
            out = np.array([d[1] * f[1] - d[0] * f[2] for f in np.asarray(frames, float)])
            self.sheet(np.stack([at[:, j], at[:, k]], 1), look, np.stack([out, out], 1), tint=tint)
        if caps:
            fill = [list(t) for t in mathutils.geometry.tessellate_polygon([[mathutils.Vector((*p, 0)) for p in o]])]
            for i, j in ((0, 1), (-1, -2)):
                self.add(at[i], fill, look, at[i].mean(0) - at[j].mean(0), flat=o, tint=tint)
        return self

    def lump(self, points, look, tint=(1, 1, 1), src=None):
        """The hull around some points: a crumb."""
        bm = bmesh.new()
        for p in np.asarray(points, float):
            bm.verts.new(p)
        bmesh.ops.convex_hull(bm, input=bm.verts)
        bmesh.ops.triangulate(bm, faces=bm.faces)
        used = [v for v in bm.verts if v.link_faces]
        number = {v: i for i, v in enumerate(used)}
        p = np.array([v.co[:] for v in used])
        faces = [[number[v] for v in f.verts] for f in bm.faces]
        bm.free()
        return self.add(p, faces, look, p - p.mean(0), src=src, tint=tint)


def put(s, m, node="", smoothly=True):
    """Hands a mesh over to the shape that decor.py bakes."""
    if not m.faces:
        return None
    mesh = bpy.data.meshes.new("part")
    points = np.array(m.points)
    faces = [f[::-1] for f in m.faces]  # the turned y axis mirrors everything
    mesh.from_pydata((points * (0.01, -0.01, 0.01)).tolist(), [], faces)
    loops = np.array([k for f in faces for k in f])
    src, r = np.zeros((len(loops), 2), np.float32), random.Random(5)
    at, shifts = 0, {}
    for number, f in enumerate(m.faces):
        n = len(f)
        if m.src[f[0]] is not None:
            src[at : at + n] = [m.src[k] for k in faces[number]]
        else:  # laid on from the side that the face looks at, as Shape.add does
            a = points[f]
            normal = np.abs(sum(np.cross(a[i] - a[0], a[i + 1] - a[0]) for i in range(1, n - 1)))
            away = int(normal.argmax())
            axes = [k for k in range(3) if k != away]
            shift = shifts.setdefault((m.looks[number], away), (r.random() * 300, r.random() * 300))
            src[at : at + n] = points[faces[number]][:, axes] + shift
        at += n
    mesh.uv_layers.new(name="src").uv.foreach_set("vector", src.ravel())
    if not node:
        mesh.uv_layers.new(name="flat").uv.foreach_set("vector", np.array(m.flat, np.float32)[loops].ravel())
        mesh.attributes.new("given", "BOOLEAN", "FACE").data.foreach_set("value", m.given)
    colour = np.ones((len(loops), 4), np.float32)
    colour[:, :3], colour[:, 3] = np.array(m.tint, np.float32)[loops], 0
    mesh.color_attributes.new("tint", "FLOAT_COLOR", "CORNER").data.foreach_set("color", colour.ravel())
    names = list(dict.fromkeys(m.looks))
    for name in names:
        mesh.materials.append(bpy.data.materials.get(name) or bpy.data.materials.new(name))
    mesh.polygons.foreach_set("material_index", [names.index(k) for k in m.looks])
    mesh.polygons.foreach_set("use_smooth", [smoothly] * len(faces))
    mesh.validate()
    o = bpy.data.objects.new("part", mesh)
    bpy.context.scene.collection.objects.link(o)
    s.parts.setdefault(node, []).append(o)
    return o


def taken(s, node=""):
    """The parts that functions of props_shapes.py made, as one mesh to go on with. Their edges stay remembered as worn."""
    out = Mesh()
    for o in s.parts.pop(node, []):
        d = o.data
        points = np.array([v.co[:] for v in d.vertices]) * (100, -100, 100)
        uv, colour = d.uv_layers["src"].uv, d.color_attributes["tint"].data
        look = d.materials[0].name
        for p in d.polygons:
            f, loops = list(p.vertices)[::-1], list(p.loop_indices)[::-1]
            start = len(out.points)
            out.points += points[f].tolist()
            out.faces.append(list(range(start, start + len(f))))
            out.looks.append(look)
            out.given.append(False)
            out.src += [list(uv[k].vector) for k in loops]
            out.flat += [[0, 0]] * len(f)
            out.tint += [list(colour[k].color)[:3] for k in loops]
        bpy.data.objects.remove(o)
    return out


def welded(m, near=0.001):
    """Joins points that lie on each other and agree about their pictures, so that light runs smoothly over them."""
    key, number, points, src, flat, tint = {}, [], [], [], [], []
    for i, p in enumerate(m.points):
        k = (*np.round(np.array(p) / near).astype(int).tolist(), None if m.src[i] is None else tuple(np.round(m.src[i], 3).tolist()), tuple(np.round(m.tint[i], 3).tolist()))
        if k not in key:
            key[k] = len(points)
            points.append(p), src.append(m.src[i]), flat.append(m.flat[i]), tint.append(m.tint[i])
        number.append(key[k])
    m.points, m.src, m.flat, m.tint = points, src, flat, tint
    m.faces = [[number[k] for k in f] for f in m.faces]
    return m


def seen(m, rays=26, up=True, reach=260.0, extra=()):
    """Leaves out the faces that nobody can see: whatever lies under a heap costs triangles and room in the picture."""
    points = np.array(m.points)
    tree = BVHTree.FromPolygons([mathutils.Vector(p) for p in points], m.faces, epsilon=0.0)
    r = np.random.default_rng(3)
    ways = unit(r.normal(size=(rays * 3, 3)))
    if up:
        ways[:, 2] = np.abs(ways[:, 2]) * 0.9 + 0.08
        ways = unit(ways)
    keep = []
    for f in m.faces:
        a = points[f]
        n = unit(sum(np.cross(a[i] - a[0], a[i + 1] - a[0]) for i in range(1, len(f) - 1)))
        good = ways[ways @ n > 0.05][:rays]
        spots = [a.mean(0)] + [a.mean(0) * 0.25 + p * 0.75 for p in a[:3]]
        found = False
        for spot in spots:
            start = mathutils.Vector(spot + n * 0.05)
            if any(tree.ray_cast(start, mathutils.Vector(w), reach)[0] is None for w in good):
                found = True
                break
        keep.append(found)
    for word in ("faces", "looks", "given"):
        setattr(m, word, [x for x, k in zip(getattr(m, word), keep) if k])
    used = sorted({k for f in m.faces for k in f})
    number = {k: i for i, k in enumerate(used)}
    m.faces = [[number[k] for k in f] for f in m.faces]
    for word in ("points", "src", "flat", "tint"):
        old = getattr(m, word)
        setattr(m, word, [old[k] for k in used])
    return m


# ---------------------------------------------------------------- moving things


def turned(axis, degrees, at=(0, 0, 0)):
    p = mathutils.Matrix.Translation(at)
    return p @ mathutils.Matrix.Rotation(math.radians(degrees), 4, axis.upper() if isinstance(axis, str) else mathutils.Vector(axis)) @ p.inverted()


def moved(x=0, y=0, z=0):
    return mathutils.Matrix.Translation((x, y, z))


_MIRROR = mathutils.Matrix.Diagonal((0.01, -0.01, 0.01, 1))


def settle(bodies, grounds=(), frames=150, gravity=4.0, friction=0.75, floor=True, walls=()):
    """Lets things fall and come to rest. `bodies` are (points, matrix), `grounds` are meshes that stay where they are.
    Returns a matrix for each body. The more it falls slowly, the less thin boards slip through each other."""
    scene = bpy.context.scene
    before = set(bpy.data.objects)
    bpy.ops.rigidbody.world_add()
    world = scene.rigidbody_world
    world.point_cache.frame_end = frames + 5
    world.substeps_per_frame, world.solver_iterations = 20, 24
    scene.gravity = (0, 0, -gravity)

    def body(points, faces, kind, shape, matrix=None):
        mesh = bpy.data.meshes.new("body")
        mesh.from_pydata((np.asarray(points, float) * (0.01, -0.01, 0.01)).tolist(), [], faces)
        o = bpy.data.objects.new("body", mesh)
        scene.collection.objects.link(o)
        if matrix is not None:
            o.matrix_world = _MIRROR @ matrix @ _MIRROR.inverted()
        bpy.ops.object.select_all(action="DESELECT")
        o.select_set(True)
        bpy.context.view_layer.objects.active = o
        bpy.ops.rigidbody.object_add(type=kind)
        b = o.rigid_body
        b.collision_shape, b.friction, b.restitution = shape, friction, 0.05
        b.use_margin, b.collision_margin = True, 0.001
        if kind == "ACTIVE":
            b.linear_damping, b.angular_damping = 0.45, 0.5
            size = np.ptp(np.asarray(points), axis=0)
            b.mass = max(0.05, float(np.prod(np.maximum(size, 1.0))) / 4000)
        return o

    if floor:
        c = np.array([[x, y, z] for x in (-900, 900) for y in (-900, 900) for z in (-60, 0)], float)
        body(c, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], "PASSIVE", "CONVEX_HULL")
    for lo, hi in walls:
        c = np.array([[(lo, hi)[i >> k & 1][k] for k in range(3)] for i in range(8)], float)
        body(c, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], "PASSIVE", "CONVEX_HULL")
    for g in grounds:
        body(g.points, g.faces, "PASSIVE", "MESH")
    falling, boxes = [], []
    lands = [g.cloud() for g in grounds]
    for points, matrix in bodies:
        points = np.asarray(points, float)
        # Whatever begins inside something else would fly off: lift it until it is clear.
        p = points @ np.array(matrix)[:3, :3].T + np.array(matrix)[:3, 3]
        lo, hi = p.min(0), p.max(0)
        need = 0.2 if floor else -1e9
        for q in lands:
            near = np.all((q[:, :2] > lo[:2] - 3) & (q[:, :2] < hi[:2] + 3), 1)
            need = max(need, q[near, 2].max() + 0.5) if near.any() else need
        for a, b in boxes:
            if np.all(lo[:2] < b[:2]) and np.all(hi[:2] > a[:2]) and lo[2] < b[2] + 0.5:
                need = max(need, b[2] + 0.5)
        up = max(0.0, need - lo[2])
        matrix = moved(0, 0, up) @ matrix
        boxes.append((lo + [0, 0, up], hi + [0, 0, up]))
        middle = points.mean(0)  # a body turns about its middle
        # Few corners make firm contacts: the furthest points in some directions stand for the whole.
        ways = [(math.cos(a), math.sin(a), k) for a in np.linspace(0, 2 * math.pi, 9, endpoint=False) for k in (-0.05, 0.05)] + [(0, 0, 1), (0, 0, -1), (0.4, 0.3, 1), (-0.4, 0.2, 1), (0.1, -0.5, 1), (0.4, 0.3, -1), (-0.4, 0.2, -1), (0.1, -0.5, -1)]
        core = points[sorted({int(np.argmax(points @ np.array(w))) for w in ways})]
        falling.append((body(core - middle, [], "ACTIVE", "CONVEX_HULL", matrix @ moved(*middle)), middle))
    for frame in range(1, frames + 1):
        scene.frame_set(frame)
    graph = bpy.context.evaluated_depsgraph_get()
    out = []
    for o, middle in falling:
        m = o.evaluated_get(graph).matrix_world.copy()
        out.append(_MIRROR.inverted() @ m @ _MIRROR @ moved(*(-middle)))
    bpy.ops.rigidbody.world_remove()
    for o in set(bpy.data.objects) - before:
        bpy.data.objects.remove(o)
    scene.frame_set(1)
    return out


# ---------------------------------------------------------------- looks


class Skin(Look):
    """A Look with what breaking, burning and lying about adds to it.

    crumbs: (size, depth) of the grains of a break. fibres: (width, length, depth, axis). picture_tile: the picture repeats.
    relief: (picture, depth) laid on like `picture`. photo: a material of Poly Haven, (gltf, cm that it covers, weight of its relief).
    dust: how thick it lies on what looks up. film: how much sticks everywhere. soot: how black, with soot_size, and `soot_way`
    (axis, from, to) where it grows. shine: (roughness of a picture's dark parts)."""

    def __init__(self, colour="#808080", rough=0.8, crumbs=None, fibres=None, relief=None, photo=None, dust=0.0, film=0.0, dust_tone="#b3aa9b", soot=0.0,
                 soot_size=30.0, soot_way=None, own=None, picture_tile=False, pits=None, **more):
        super().__init__(colour, rough, **{"vary": 0.05, "smudge": 0.05, "dirt": 0.3, **more})
        self.crumbs, self.fibres, self.relief, self.photo, self.own, self.picture_tile, self.pits = crumbs, fibres, relief, photo, own, picture_tile, pits
        self.dust, self.film, self.dust_tone, self.soot, self.soot_size, self.soot_way = dust, film, dust_tone, soot, soot_size, soot_way


def picture_of(gltf, kind):
    """A picture of a Poly Haven material: diff, arm or nor_gl."""
    folder = pathlib.Path(gltf).parent
    found = sorted(p for p in folder.rglob("*.jpg") if f"_{kind}_" in p.name)
    return found[0] if found else None


def skin_nodes(material, look, reach):
    """What props_lib makes of a look, and on top of it what a Skin adds. Returns colour, (occlusion, roughness, metal), height and normal."""
    colour, orm, height = props_lib._nodes(material, look, reach)
    shade = bpy.data.images.get("shade")
    for node in [n for n in material.node_tree.nodes if n.type == "AMBIENT_OCCLUSION" and shade]:
        there, places = material.node_tree.nodes.new("ShaderNodeTexImage"), material.node_tree.nodes.new("ShaderNodeUVMap")
        there.image, there.extension, places.uv_map = shade, "EXTEND", "atlas"
        material.node_tree.links.new(places.outputs[0], there.inputs[0])
        for l in list(node.outputs["AO"].links):
            material.node_tree.links.new(there.outputs[0], l.to_socket)
    if not isinstance(look, Skin):
        return colour, orm, height, None
    t = material.node_tree
    new, link = t.nodes.new, t.links.new

    def maths(op, a, b=None, clamp=False):
        n = new("ShaderNodeMath")
        n.operation, n.use_clamp = op, clamp
        for i, x in enumerate((a, b)):
            if isinstance(x, (int, float)):
                n.inputs[i].default_value = x
            elif x is not None:
                link(x, n.inputs[i])
        return n.outputs[0]

    def mix(kind, factor, a, b):
        n = new("ShaderNodeMix")
        n.data_type, n.blend_type, n.clamp_factor = "RGBA", kind, True
        for s, x in ((n.inputs[0], factor), (n.inputs[6], a), (n.inputs[7], b)):
            if isinstance(x, (int, float)):
                s.default_value = x
            elif isinstance(x, tuple):
                s.default_value = (*x, 1)
            else:
                link(x, s)
        return n.outputs[2]

    where = new("ShaderNodeTexCoord").outputs["Object"]
    uv = new("ShaderNodeUVMap")
    uv.uv_map = "src"

    def at(scale, source=None):
        m = new("ShaderNodeMapping")
        m.inputs["Scale"].default_value = scale
        link(source or where, m.inputs[0])
        return m.outputs[0]

    def cloud(size, stretch=(1, 1, 1), detail=4.0, rough=0.55, flat=False):
        n = new("ShaderNodeTexNoise")
        n.inputs["Scale"].default_value, n.inputs["Detail"].default_value, n.inputs["Roughness"].default_value = 1, detail, rough
        link(at([k / size * (1 if flat else 100) for k in stretch], uv.outputs[0] if flat else None), n.inputs[0])
        return n.outputs[0]

    def ramp(x, lo, hi, to_lo=0.0, to_hi=1.0):
        n = new("ShaderNodeMapRange")
        n.clamp = True
        link(x, n.inputs[0])
        for i, v in enumerate((lo, hi, to_lo, to_hi)):
            n.inputs[i + 1].default_value = v
        return n.outputs[0]

    def image(path, colour_too, scale):
        i = new("ShaderNodeTexImage")
        i.image = bpy.data.images.load(str(path), check_existing=True)
        i.image.colorspace_settings.name = "sRGB" if colour_too else "Non-Color"
        i.extension = "REPEAT" if scale != 1 or look.picture_tile else "EXTEND"
        link(at((scale,) * 3, uv.outputs[0]) if scale != 1 else uv.outputs[0], i.inputs[0])
        return i.outputs[0]

    split = new("ShaderNodeSeparateColor")
    link(orm, split.inputs[0])
    ao, rough, metal = split.outputs[0], split.outputs[1], split.outputs[2]
    normal = None
    if look.photo:
        gltf, cm, weight = look.photo
        colour = mix("MULTIPLY", 1.0, colour, image(picture_of(gltf, "diff"), True, 1 / cm))
        normal = new("ShaderNodeNormalMap")
        normal.uv_map = "src"
        normal.inputs["Strength"].default_value = weight
        link(image(picture_of(gltf, "nor_gl"), False, 1 / cm), normal.inputs["Color"])
        normal = normal.outputs[0]
        arm = new("ShaderNodeSeparateColor")
        link(image(picture_of(gltf, "arm"), False, 1 / cm), arm.inputs[0])
        colour = mix("MULTIPLY", 0.7, colour, arm.outputs[0])
    if look.own:  # the pictures that the source had, on its own places
        found = look.own
        if found.get("normal"):
            normal = new("ShaderNodeNormalMap")
            normal.uv_map = "src"
            link(image(found["normal"], False, 1), normal.inputs["Color"])
            normal = normal.outputs[0]
        if found.get("orm"):
            arm = new("ShaderNodeSeparateColor")
            link(image(found["orm"], False, 1), arm.inputs[0])
            rough, metal = arm.outputs[1], arm.outputs[2]
    add = lambda more: maths("ADD", height, more)
    if look.relief:
        height = add(maths("MULTIPLY", image(look.relief[0], False, 1 / look.picture_cm if look.picture_cm else 1), look.relief[1]))
    if look.crumbs:
        size, depth = look.crumbs
        cells = new("ShaderNodeTexVoronoi")
        cells.inputs["Scale"].default_value = 1
        wild = new("ShaderNodeVectorMath")
        wild.operation = "ADD"
        shake = new("ShaderNodeTexNoise")
        shake.inputs["Scale"].default_value = 1.6
        link(at((100 / size,) * 3), shake.inputs[0])
        link(at((100 / size,) * 3), wild.inputs[0])
        link(shake.outputs[1], wild.inputs[1])
        link(wild.outputs[0], cells.inputs[0])
        lumps = ramp(cells.outputs[0], 0.0, 0.75, 1, 0)
        grains = cloud(size * 0.45, detail=5, rough=0.7)
        height = add(maths("ADD", maths("MULTIPLY", lumps, depth), maths("MULTIPLY", grains, depth * 0.9)))
        tone = new("ShaderNodeSeparateColor")
        link(cells.outputs[1], tone.inputs[0])
        shade = maths("MULTIPLY", ramp(tone.outputs[0], 0, 1, 0.80, 1.06), maths("MULTIPLY", ramp(lumps, 0.05, 0.45, 0.62, 1), ramp(grains, 0.3, 0.6, 0.78, 1.04)))
        grey = new("ShaderNodeCombineColor")
        for i in range(3):
            link(shade, grey.inputs[i])
        colour = mix("MULTIPLY", 1.0, colour, grey.outputs[0])
    if look.fibres:
        wide, long, depth, axis = look.fibres
        stretch = [wide / long if a == axis else 1 for a in "xyz"]
        lines = maths("ADD", maths("MULTIPLY", cloud(wide, stretch, 3, 0.65), 0.65), maths("MULTIPLY", cloud(wide * 2.7, [s * 1.3 for s in stretch], 4, 0.6), 0.5))
        height = add(maths("MULTIPLY", lines, depth))
        colour = mix("MULTIPLY", 1.0, colour, ramp(lines, 0.35, 0.8, 0.55, 1.12))
    if look.pits:  # (size, share): the holes in mineral panels and in foam
        holes = new("ShaderNodeTexVoronoi")
        holes.inputs["Scale"].default_value = 1
        link(at((100 / look.pits[0],) * 3), holes.inputs[0])
        tone = new("ShaderNodeSeparateColor")
        link(holes.outputs[1], tone.inputs[0])
        inside = maths("MULTIPLY", ramp(holes.outputs[0], 0.18, 0.30, 1, 0), ramp(tone.outputs[0], 1 - look.pits[1], 1 - look.pits[1] + 0.02))
        height = maths("SUBTRACT", height, maths("MULTIPLY", inside, 0.12))
        colour = mix("MULTIPLY", inside, colour, (0.34, 0.31, 0.27))
    up = new("ShaderNodeSeparateXYZ")
    link(new("ShaderNodeNewGeometry").outputs["Normal"], up.inputs[0])
    if look.soot:
        black = ramp(cloud(look.soot_size, detail=6, rough=0.62), 0.62 - look.soot * 0.45, 0.80 - look.soot * 0.30)
        if look.soot_way:
            axis, a, b = look.soot_way
            place = new("ShaderNodeSeparateXYZ")
            link(where, place.inputs[0])
            sign = -1 if axis == "y" else 1
            away = ramp(place.outputs["xyz".index(axis)], sign * a / 100, sign * b / 100)
            black = maths("MULTIPLY", black, away)
            black = maths("MAXIMUM", black, ramp(maths("ADD", away, maths("MULTIPLY", cloud(look.soot_size * 0.4, detail=5), 0.5)), 1.0, 1.3))
        colour = mix("MIX", maths("MULTIPLY", black, 0.94), colour, (0.017, 0.015, 0.014))
        rough = maths("ADD", rough, maths("MULTIPLY", maths("SUBTRACT", 0.93, rough), black))
        metal = maths("MULTIPLY", metal, maths("SUBTRACT", 1.0, black))
    if look.dust or look.film:
        lie = maths("MULTIPLY", ramp(up.outputs[2], 0.35, 0.92), ramp(cloud(11, detail=6, rough=0.68), 0.62 - look.dust * 0.5, 0.86 - look.dust * 0.5))
        specks = ramp(cloud(0.9, detail=3, rough=0.7), 0.66 - look.dust * 0.12, 0.70 - look.dust * 0.12)
        some = maths("MULTIPLY", specks, ramp(up.outputs[2], 0.3, 0.7, 0, min(1.0, look.dust * 1.1)))
        all_over = ramp(cloud(16, detail=5, rough=0.6), 0.3, 0.72, look.film * 0.35, look.film)
        cover = maths("MAXIMUM", maths("MAXIMUM", maths("MULTIPLY", lie, min(1.0, 0.45 + look.dust * 0.6)), some), all_over)
        grain = cloud(0.35, detail=3)
        colour = mix("MIX", cover, colour, mix("MULTIPLY", 1.0, rgb(look.dust_tone), ramp(grain, 0.3, 0.7, 0.86, 1.1)))
        rough = maths("ADD", rough, maths("MULTIPLY", maths("SUBTRACT", 0.96, rough), cover))
        metal = maths("MULTIPLY", metal, maths("SUBTRACT", 1.0, cover))
        height = add(maths("MULTIPLY", maths("MULTIPLY", lie, grain), 0.05))
    together = new("ShaderNodeCombineColor")
    for i, x in enumerate((ao, rough, metal)):
        link(x, together.inputs[i])
    return colour, together.outputs[0], height, normal


def _shade(o, size, reach):
    """How much of the light around it reaches each place, in a small picture of its own: that is soft, and rays cost most of the time."""
    materials = list(o.data.materials)
    m = bpy.data.materials.new("shade")
    m.use_nodes = True
    t = m.node_tree
    t.nodes.clear()
    ao, emit, out, target = (t.nodes.new(k) for k in ("ShaderNodeAmbientOcclusion", "ShaderNodeEmission", "ShaderNodeOutputMaterial", "ShaderNodeTexImage"))
    ao.samples = 24
    ao.inputs["Distance"].default_value = reach / 100
    t.links.new(ao.outputs["AO"], emit.inputs[0])
    t.links.new(emit.outputs[0], out.inputs[0])
    image = bpy.data.images.new("shade", *size, alpha=False, float_buffer=False, is_data=True)
    target.image, t.nodes.active = image, target
    for i in range(len(materials)):
        o.data.materials[i] = m
    bpy.context.scene.cycles.samples = 2
    bpy.ops.object.bake(type="EMIT", margin=8, use_clear=True, uv_layer="atlas")
    for i, was in enumerate(materials):
        o.data.materials[i] = was
    return image


def bake(o, looks, size, folder, name, samples=2, dirt_reach=14, quality=(87, 86, 80), **_):
    """As props_lib.bake, with parts that already know how they lie flat, with looks that are Skins and with the normals of a source."""
    width, height = size
    scene = bpy.context.scene
    d = o.data
    props_lib.select([o])
    atlas = d.uv_layers.new(name="atlas")
    d.uv_layers.active = atlas
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.quads_convert_to_tris(quad_method="BEAUTY", ngon_method="BEAUTY")
    bpy.ops.object.mode_set(mode="OBJECT")
    known = np.zeros(len(d.polygons), bool)
    if "flat" in d.uv_layers:
        d.attributes["given"].data.foreach_get("value", known)
        places = np.empty(len(d.loops) * 2, np.float32)
        d.uv_layers["flat"].uv.foreach_get("vector", places)
        d.uv_layers["atlas"].uv.foreach_set("vector", places * 0.01)
    d.uv_layers.active = d.uv_layers["atlas"]
    squeeze = width / height
    bpy.ops.object.mode_set(mode="EDIT")
    if not known.all():
        bpy.ops.mesh.select_all(action="DESELECT")
        bpy.ops.object.mode_set(mode="OBJECT")
        d.polygons.foreach_set("select", ~known)
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.uv.smart_project(angle_limit=math.radians(62), island_margin=0, area_weight=0.0, correct_aspect=False, scale_to_bounds=False)
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    if squeeze != 1:  # a long picture: what fits a square after squeezing fits it
        bpy.ops.object.mode_set(mode="OBJECT")
        places = np.empty(len(d.loops) * 2, np.float32)
        d.uv_layers["atlas"].uv.foreach_get("vector", places)
        places = places.reshape(-1, 2) * (1, squeeze)
        d.uv_layers["atlas"].uv.foreach_set("vector", places.astype(np.float32).ravel())
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(margin=2.5 / max(size), margin_method="FRACTION", rotate=squeeze == 1, shape_method="CONVEX" if len(d.polygons) > 2500 else "CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")
    props_lib.weigh(o)
    scene.cycles.samples, scene.cycles.use_denoising = samples, False
    _shade(o, (max(128, width // 4), max(128, height // 4)), dirt_reach)
    images = {k: bpy.data.images.new(k, width, height, alpha=False, float_buffer=False, is_data=k != "color") for k in ("color", "normal", "orm")}
    ready = []
    for m in {s.material for s in o.material_slots}:
        colour, orm, bump, normal = skin_nodes(m, looks[m.name], dirt_reach)
        t = m.node_tree
        emit, bsdf, out, target = (t.nodes.new(k) for k in ("ShaderNodeEmission", "ShaderNodeBsdfPrincipled", "ShaderNodeOutputMaterial", "ShaderNodeTexImage"))
        if not isinstance(bump, float):
            b = t.nodes.new("ShaderNodeBump")
            b.inputs["Distance"].default_value, b.inputs["Strength"].default_value = 0.01, 1.0
            t.links.new(bump, b.inputs["Height"])
            if normal:
                t.links.new(normal, b.inputs["Normal"])
            normal = b.outputs[0]
        if normal:
            t.links.new(normal, bsdf.inputs["Normal"])
        ready.append((t, colour, orm, emit, bsdf, out, target))
    files = {}
    for kind in ("color", "orm", "normal"):
        for t, colour, orm, emit, bsdf, out, target in ready:
            target.image = images[kind]
            t.nodes.active = target
            x = colour if kind == "color" else orm
            if kind == "normal":
                t.links.new(bsdf.outputs[0], out.inputs[0])
            else:
                if isinstance(x, tuple):
                    emit.inputs[0].default_value = (*x, 1)
                else:
                    t.links.new(x, emit.inputs[0])
                t.links.new(emit.outputs[0], out.inputs[0])
        scene.cycles.samples = samples if kind == "normal" else 1
        more = {"normal_space": "TANGENT"} if kind == "normal" else {}
        bpy.ops.object.bake(type="NORMAL" if kind == "normal" else "EMIT", margin=5, use_clear=True, uv_layer="atlas", **more)
        a = np.empty(width * height * 4, np.float32)
        images[kind].pixels.foreach_get(a)
        a = (a.reshape(height, width, 4)[::-1, :, :3] * 255 + 0.5).clip(0, 255).astype(np.uint8)
        files[kind] = props_lib.save(Image.fromarray(a), folder, f"{name}_{kind}", quality[("color", "normal", "orm").index(kind)])
    for word in ("src", "flat"):
        if word in d.uv_layers:
            d.uv_layers.remove(d.uv_layers[word])
    props_lib.one_material(o, name)
    for a in list(d.color_attributes):
        d.color_attributes.remove(a)
    if "given" in d.attributes:
        d.attributes.remove(d.attributes["given"])
    return files


props_lib.bake = bake  # decor.py calls it by this name


def scratch():
    """A folder for the pictures that a function draws for itself."""
    folder = pathlib.Path(tempfile.gettempdir()) / "peak_wreck"
    folder.mkdir(exist_ok=True)
    return folder


# ---------------------------------------------------------------- torn boards


def filled(outline, inner=()):
    """Triangles over a flat outline, with more points inside it if the board must bend. Returns points and triangles;
    the points of the outline come first and keep their numbers."""
    n = len(outline)
    points = [mathutils.Vector(p) for p in outline] + [mathutils.Vector(p) for p in inner]
    got, _, faces, old, _, _ = mathutils.geometry.delaunay_2d_cdt(points, [(i, (i + 1) % n) for i in range(n)], [], 2, 1e-5)
    # Type 2 keeps the hull too: leave out what lies outside of the outline.
    number, more, at = {}, [], []
    for i, was in enumerate(old):
        number[i] = was[0] if was else len(points) + len(more)
        if not was:
            more.append(got[i])
    everything = np.array([list(p) for p in points + more])
    poly = np.asarray(outline, float)
    for f in faces:
        c = np.mean([list(got[k]) for k in f], 0)
        a, b = poly, np.roll(poly, -1, 0)
        cross = (a[:, 1] > c[1]) != (b[:, 1] > c[1])
        if np.count_nonzero(cross & (c[0] < (b[:, 0] - a[:, 0]) * (c[1] - a[:, 1]) / np.where(b[:, 1] == a[:, 1], 1e-9, b[:, 1] - a[:, 1]) + a[:, 0])) % 2:
            f = [number[k] for k in f]
            at += [[f[0], f[i], f[i + 1]] for i in range(1, len(f) - 1)]
    return everything, at


def signed(outline):
    o = np.asarray(outline, float)
    return 0.5 * np.sum(o[:, 0] * np.roll(o[:, 1], -1) - np.roll(o[:, 0], -1) * o[:, 1])


def board(m, outline, ragged, to, r, thick=1.25, front="paint", back="paper", core="gypsum", src=None, back_src=None, bend=0, peel=1.6, crumble=1.0, tint=(1, 1, 1), plain=False):
    """A piece of plasterboard. `outline` runs around it in its own plane, `ragged` says for each point how torn it is there (0: cut
    clean), `to` brings (points in the plane, height above the back) into the room. Paper and core never end at the same line."""
    o, ragged = np.asarray(outline, float), np.asarray(ragged, float)
    if signed(o) < 0:
        o, ragged = o[::-1], ragged[::-1]
    n = len(o)
    d = unit(np.roll(o, -1, 0) - np.roll(o, 1, 0))
    inward = np.stack([-d[:, 1], d[:, 0]], -1)
    seed = r.randrange(9999)
    wave = lambda size, k: noise(o, size, seed + k, 2)
    paper = ragged * np.clip(0.25 + wave(9, 1) * peel * 0.9 + wave(2.6, 2) * 0.5, 0.0, peel)
    under = ragged * np.clip(0.2 + wave(8, 3) * peel * 0.7 + wave(2.4, 4) * 0.5, 0.0, peel)
    lip = np.minimum(paper, ragged * np.clip(0.12 + wave(3, 5) * 0.35, 0, 0.6) * crumble)
    mid = ragged * (0.18 + wave(2.2, 6) * 0.34) * crumble
    low = np.minimum(under + 0.02, ragged * np.clip(0.15 + wave(3.4, 7) * 0.4, 0, 0.6) * crumble)
    high = thick - ragged * np.clip(0.10 + wave(2.0, 8) * 0.22, 0.02, 0.34)
    deep = ragged * np.clip(0.10 + wave(2.3, 9) * 0.22, 0.02, 0.34)
    rings = [(o + inward * paper[:, None], np.full(n, thick)), (o + inward * lip[:, None], high), (o + inward * mid[:, None], thick * 0.5 + wave(3, 10) * 0.16 * ragged),
             (o + inward * low[:, None], deep), (o + inward * under[:, None], np.zeros(n))]
    if plain:  # small pieces: two strips for the broken edge are enough
        rings = rings[::2]
    box = [o.min(0), o.max(0)]
    inside = []
    if bend:
        for x in np.arange(box[0][0] + bend / 2, box[1][0], bend):
            for y in np.arange(box[0][1] + bend / 2, box[1][1], bend):
                p = np.array([x, y]) + [r.uniform(-0.2, 0.2) * bend, r.uniform(-0.2, 0.2) * bend]
                if np.min(np.linalg.norm(o - p, axis=1)) > bend * 0.45:
                    inside.append(p)
    lift = to(np.array([[0.0, 0.0]]) + o.mean(0), np.array([1.0]))[0] - to(np.array([[0.0, 0.0]]) + o.mean(0), np.array([0.0]))[0]
    for (at, level), look, sign, where in ((rings[0], front, 1, src), (rings[-1], back, -1, back_src)):
        flat, faces = filled(at, inside)
        w = np.full(len(flat), thick if sign > 0 else 0.0)
        m.add(to(flat, w), faces, look, lift * sign, src=where(flat) if where else None, flat=flat, tint=tint if sign > 0 else (1, 1, 1))
    # The broken edge, in pieces of a hand's width that find room on the picture.
    piece = 30
    for start in range(0, n, piece):
        k = [i % n for i in range(start, min(start + piece, n) + 1)]
        rows = np.stack([to(at[k], level[k]) for at, level in rings], 1)
        out = to(o[k] - inward[k] * 5, np.full(len(k), thick / 2)) - to(o[k], np.full(len(k), thick / 2))
        m.sheet(rows, core, np.stack([out + lift * k for k in ((1.1, 0, -1.1) if plain else (1.2, 1, 0, -1, -1.2))], 1))
    return m


def lying(flat, w):
    """Brings a piece of board to the floor, its painted side up."""
    return np.stack([flat[:, 0], flat[:, 1], np.asarray(w, float)], -1)


def shard(r, wide, deep, looks=("flap", "paper", "gypsum"), thick=1.25, corners=None, step=None, straight=0.0, **more):
    """A broken piece of board that lies flat about the origin; `straight` is the chance of a factory edge."""
    n = corners or r.choice((4, 4, 5, 5, 6))
    turn = r.uniform(0, 6.3)
    a = [turn + (i + r.uniform(-0.3, 0.3)) * 2 * math.pi / n for i in range(n)]
    p = [np.array([math.cos(k) * wide / 2, math.sin(k) * deep / 2]) * r.uniform(0.72, 1.12) for k in a]
    outline, ragged = [], []
    for i in range(n):
        side = [p[i], p[(i + 1) % n]]
        cut = r.random() < straight
        line = np.array(side) if cut else torn(side, r, step or max(2.0, (wide + deep) / 13))
        outline += list(line[:-1])
        ragged += [0.0 if cut else 1.0] * (len(line) - 1)
    m = Mesh()
    return board(m, np.array(outline), ragged, lying, r, thick, *looks, plain=wide + deep < 80, **more)


def star(wide, deep, centre, ways, r, step=2.2):
    """A panel that broke from one point: outlines of its pieces and how torn they are at each point."""
    corners = [np.array(c) for c in ((wide / 2, deep / 2), (-wide / 2, deep / 2), (-wide / 2, -deep / 2), (wide / 2, -deep / 2))]
    c = np.array(centre, float)
    rim, lines = [], []
    for a in sorted(ways):
        d = np.array([math.cos(a), math.sin(a)])
        t = min(((math.copysign(wide / 2, d[0]) - c[0]) / d[0]) if abs(d[0]) > 1e-6 else 1e9, ((math.copysign(deep / 2, d[1]) - c[1]) / d[1]) if abs(d[1]) > 1e-6 else 1e9)
        lines.append(torn([c, c + d * t], r, step))
        rim.append(c + d * t)
    angle = lambda p: math.atan2(p[1] - c[1], p[0] - c[0]) % (2 * math.pi)
    pieces = []
    for i in range(len(lines)):
        a, b = lines[i], lines[(i + 1) % len(lines)]
        lo, hi = angle(rim[i]), angle(rim[(i + 1) % len(lines)])
        hi += 2 * math.pi if hi <= lo else 0
        between = sorted((k + (2 * math.pi if k < lo else 0), tuple(p)) for k, p in ((angle(p), p) for p in corners))
        between = [np.array(p) for k, p in between if lo < k < hi]
        outline = [*a, *between, *b[::-1][:-1]]
        pieces.append((np.array(outline), [1.0] * (len(a) - 1) + [0.0] * (len(between) + 2) + [1.0] * (len(b) - 2)))
    return pieces


def over(m):
    """Tells how high the ground is at a place that lies on a mesh or on the floor."""
    tree = BVHTree.FromPolygons([mathutils.Vector(p) for p in m.points], m.faces, epsilon=0.0) if m.faces else None

    def high(x, y):
        hit = tree.ray_cast(mathutils.Vector((x, y, 500)), mathutils.Vector((0, 0, -1)))[0] if tree else None
        return max(0.0, hit.z) if hit else 0.0

    return high


def mound(m, r, half, high, look="heap", sectors=44, rings=9, flat=1.25, lumps=1.0, rough=0.16, back=None):
    """A heap that runs out on the floor in an uneven rim. With `back` it is cut off there, at a wall."""
    seed = r.randrange(999)
    rows = []
    for i in range(rings + 1):
        t = (i / rings) ** 0.85
        a = np.linspace(0, 2 * math.pi, sectors + 1)
        way = np.stack([np.cos(a), np.sin(a)], -1)
        k = 1 + rough * noise(way * 2.2, 1.0, seed, 3) + rough * 0.5 * noise(way * 9, 1.0, seed + 1, 2) * t
        p = way * np.array(half) * (t * k)[:, None]
        z = high * (1 - t**flat) ** 1.25 * (1 + 0.35 * noise(p, max(half) * 0.45, seed + 2, 2)) + lumps * (1 - t) ** 0.4 * noise(p, 7, seed + 3, 3) * min(1.6, high * 0.12) + (0.5 if i < rings else -0.5)
        if back is not None:
            p[:, 1] = np.maximum(p[:, 1], back)
        rows.append(np.concatenate([p, np.maximum(z, -0.5)[:, None]], 1))
    return m.sheet(rows, look, (0, 0, 1), flat=False)


def flap(m, at, down, wide, long, r, out, curl=1.0, look="paint", back="paper", thick=0.28, tint=(1, 1, 1), sway=None):
    """A strip of paper that hangs from a torn edge: `at` its middle, `down` the way it hangs, `wide` a vector along the edge."""
    at, down, wide, out = (np.array(x, float) for x in (at, down, wide, out))
    n, k = max(4, int(long / 3.5)), 4
    bow, twist, narrow = r.uniform(0.4, 1.2) * curl, r.uniform(-0.5, 0.5), r.uniform(0.25, 0.75)
    rows, p, turn = [], at.copy(), 0.0
    for i in range(n + 1):
        t = i / n
        way = unit(down) * math.cos(turn) + unit(out) * math.sin(turn)
        w = wide * (1 - (1 - narrow) * t**1.4) * (1 + 0.16 * math.sin(i * 2.1 + at[2]))
        side = w + unit(out) * np.linalg.norm(w) * twist * t
        rows.append([p + side * (j / (k - 1) - 0.5) + unit(out) * (0.10 * np.linalg.norm(w) * (1 - (2 * j / (k - 1) - 1) ** 2)) * curl for j in range(k)])
        rows[-1][0] = rows[-1][0] + side * r.uniform(-0.07, 0.09)
        rows[-1][-1] = rows[-1][-1] + side * r.uniform(-0.09, 0.07)
        p = p + way * long / n
        turn += bow * (0.10 + 0.55 * t) + (sway or 0) * 0.1
    return m.leaf(rows, thick, look, back, "gypsum", tint=tint)


# ---------------------------------------------------------------- what is inside a wall

STUD_WEB = 9.3


def c_profile(web=STUD_WEB, wing=4.8, lip=0.7, t=0.16):
    """The outline of a steel stud: x along the wall from its web, y across it."""
    h = web / 2
    return [(0, -h), (wing, -h), (wing, -h + lip), (wing - t, -h + lip), (wing - t, -h + t), (t, -h + t), (t, h - t), (wing - t, h - t), (wing - t, h - lip), (wing, h - lip), (wing, h), (0, h)]


def bent(points, side=(0, 1, 0), twist=None, squash=None):
    """Frames along a bent line for Mesh.sweep: `side` is the way across the wall that the profile keeps."""
    points = np.asarray(points, float)
    frames = []
    for i, p in enumerate(points):
        d = unit(points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)])
        y = unit(np.asarray(side, float) - d * (np.asarray(side, float) @ d))
        x = np.cross(y, d)
        if twist is not None and twist[i]:
            c, s = math.cos(twist[i]), math.sin(twist[i])
            x, y = x * c + y * s, y * c - x * s
        k = 1 if squash is None else squash[i]
        frames.append((p, x, y * k))
    return frames


def kinked(points, side=(0, 1, 0), twist=0.5, near=3.5):
    """Frames for a profile that was bent by force: straight pieces, and at every corner the web folds and the wings give way."""
    p = [np.array(q, float) for q in points]
    line, squash, turn = [p[0]], [1.0], [0.0]
    for i in range(1, len(p) - 1):
        a, b = unit(p[i - 1] - p[i]), unit(p[i + 1] - p[i])
        line += [p[i] + a * near, p[i], p[i] + b * near]
        squash += [1.0, 0.72, 1.0]
        turn += [twist * (i - 0.5) / len(p), twist * i / len(p), twist * (i + 0.5) / len(p)]
    return bent([*line, p[-1]], side, [*turn, twist], [*squash, 1.0])


def curve(points, n=8):
    """A soft line through a few points."""
    p = [np.array(q, float) for q in points]
    p = [2 * p[0] - p[1], *p, 2 * p[-1] - p[-2]]
    out = []
    for a, b, c, d in zip(p, p[1:], p[2:], p[3:]):
        for i in range(n):
            t = i / n
            out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t**3))
    return out + [p[-2]]


def wool(m, lo, hi, r, torn_side="+x", look="wool", cell=4.0, rag=5.0, seed=None):
    """What is left of a batt of mineral wool: a soft slab whose free side is pulled apart."""
    seed = r.randrange(999) if seed is None else seed
    lo, hi = np.array(lo, float), np.array(hi, float)
    n = np.maximum(2, np.round((hi - lo) / cell).astype(int))
    for axis in range(3):
        for sign in (-1, 1):
            a, b = [k for k in range(3) if k != axis]
            rows = np.zeros((n[a] + 1, n[b] + 1, 3))
            rows[..., a] = np.linspace(lo[a], hi[a], n[a] + 1)[:, None]
            rows[..., b] = np.linspace(lo[b], hi[b], n[b] + 1)[None]
            rows[..., axis] = hi[axis] if sign > 0 else lo[axis]
            flat = rows.reshape(-1, 3)
            x = "xyz".index(torn_side[1])
            share = (flat[:, x] - lo[x]) / (hi[x] - lo[x])
            share = share if torn_side[0] == "+" else 1 - share
            push = noise(flat * [1, 1.6, 1], 13, seed, 3) * rag * smooth(share, 0.15, 1)
            moved_ = flat.copy()
            moved_[:, x] += (push + rag * 0.4 * noise(flat, 3.6, seed + 4, 2) * smooth(share, 0.6, 1)) * (1 if torn_side[0] == "+" else -1)
            pinch = 1 - 0.55 * smooth(share, 0.55, 1) * (0.6 + 0.4 * noise(flat, 9, seed + 7))
            mid = (lo + hi) / 2
            for k in range(3):
                if k != x:
                    moved_[:, k] = mid[k] + (flat[:, k] - mid[k]) * (pinch if hi[k] - lo[k] < 20 else 1 - (1 - pinch) * 0.12)
            moved_ += np.stack([noise(flat, 5, seed + 11 + k, 2) for k in range(3)], -1) * 0.6
            out = np.zeros(3)
            out[axis] = sign
            m.sheet(moved_.reshape(rows.shape), look, out)
    return m


# ---------------------------------------------------------------- what the things are made of


def usual(tex, **more):
    """The looks that most of the wreckage shares."""
    return {
        "gypsum": Skin("#cfcabf", 0.95, crumbs=(1.2, 0.17), dirt=0.42, vary=0.05),
        "paper": Skin("#a89e90", 0.92, fibres=(0.12, 0.9, 0.012, "z"), dirt=0.35, vary=0.10, film=0.22, dust=0.45),
        "steel": Skin("#b3b7ba", 0.40, metal=1.0, vary=0.10, smudge=0.16, dirt=0.35, film=0.10, dust=0.55),
        "wool": Skin("#c2a048", 0.96, fibres=(0.45, 6, 0.42, "z"), vary=0.16, dirt=0.6, film=0.14, dust=0.35),
        "cable": Skin("#a5a6a4", 0.5, dirt=0.3, film=0.18, dust=0.5),
        "black": Skin("#1d1e20", 0.55, dirt=0.2, film=0.14, dust=0.5),
        "wire": Look("#ffffff", 0.45, dirt=0.1),
        "copper": Look("#b36a3e", 0.3, 1.0, dirt=0.2),
        "flap": Skin("#d2cec5", 0.8, dirt=0.3, vary=0.06, film=0.15, dust=0.5, grit=0.3, grit_size=0.4),
        "heap": Skin("#ffffff", 0.95, photo=(tex["rubble"], 60, 1.0), crumbs=(1.6, 0.25), dirt=0.5, vary=0.10, dust=0.85, film=0.35, dust_tone="#c0b8aa"),
        "dust": Skin("#beb6a8", 0.97, crumbs=(0.7, 0.05), dirt=0.3, vary=0.06),
        **more,
    }


WIRES = [(0.16, 0.055, 0.02), (0.02, 0.09, 0.32), (0.16, 0.30, 0.03)]  # brown, blue, green


def ground(p, lines):
    """How far points are from the nearest of some lines."""
    best = np.full(len(p), 1e9)
    for line in lines:
        for a, b in zip(line, line[1:]):
            d = b - a
            t = np.clip(((p - a) @ d) / max(d @ d, 1e-9), 0, 1)
            best = np.minimum(best, np.linalg.norm(p - a - t[:, None] * d, axis=1))
    return best


def face_pictures(name, lo, hi, lines, r, per_cm=4.4, tone=(0.66, 0.64, 0.60), cracks=9, reach=16.0, flake=1.4):
    """The painted side of a board near its torn edges: cracks run inwards, the paper has come off in flakes, white plaster shows.
    Returns a colour picture and a relief, both laid over the box from `lo` to `hi` of the board's plane."""
    lo, hi = np.array(lo, float), np.array(hi, float)
    w, h = [max(16, int(v * per_cm)) for v in hi - lo]
    seed = r.randrange(9999)
    gx, gz = np.meshgrid(lo[0] + (np.arange(w) + 0.5) / per_cm, hi[1] - (np.arange(h) + 0.5) / per_cm)
    p = np.stack([gx, gz], -1).reshape(-1, 2)
    small = max(1, int(per_cm / 1.5))
    sx, sz = np.meshgrid(np.linspace(lo[0], hi[0], w // small + 2), np.linspace(hi[1], lo[1], h // small + 2))
    far = ground(np.stack([sx, sz], -1).reshape(-1, 2), lines).reshape(sx.shape)
    away = np.asarray(Image.fromarray(far.astype(np.float32), "F").resize((w, h), Image.BILINEAR)).reshape(-1)
    shape = lambda size, k, octaves=3: noise(p, size, seed + k, octaves)
    colour = np.array(tone)[None] * (1 + 0.035 * shape(38, 1) + 0.02 * shape(5, 2))[:, None]
    relief = 0.10 * shape(0.9, 3, 2) + 0.05 * shape(9, 4)
    # Flakes: the paper comes off in tongues that begin at the break.
    bare = shape(8, 5, 4) * 0.62 + 0.20 * flake - away / (reach * 0.55 * max(flake, 0.2))
    skin = smooth(bare, 0.10, 0.125)
    chalk = smooth(bare + 0.35 * shape(6, 6, 3), 0.40, 0.44)
    lip = smooth(bare, 0.045, 0.10) * (1 - skin)
    tan = np.array([0.36, 0.31, 0.245]) * (1 + 0.16 * shape(1.4, 7, 3))[:, None]
    white = np.array([0.66, 0.635, 0.58]) * (1 + 0.10 * shape(1.0, 8, 3))[:, None]
    under = tan * (1 - chalk[:, None]) + white * chalk[:, None]
    colour = colour * (1 - 0.35 * lip[:, None])
    colour = colour * (1 - skin[:, None]) + under * skin[:, None]
    relief = relief - skin * 0.55 - chalk * 0.6 + lip * 0.35 + skin * 0.16 * shape(0.8, 9, 2)
    # Cracks.
    line_picture, chalk_picture = Image.new("L", (w * 2, h * 2), 0), Image.new("L", (w * 2, h * 2), 0)
    pen, chalk_pen = ImageDraw.Draw(line_picture), ImageDraw.Draw(chalk_picture)
    spot = lambda q: ((q[0] - lo[0]) * per_cm * 2, (hi[1] - q[1]) * per_cm * 2)
    middle = (lo + hi) / 2
    for _ in range(cracks):
        line = r.choice(list(lines))
        k = r.randrange(1, len(line) - 1) if len(line) > 2 else 0
        q, way = line[k].copy(), unit(line[min(k + 1, len(line) - 1)] - line[max(k - 1, 0)])
        way = np.array([-way[1], way[0]])
        if way @ (middle - q) < 0:
            way = -way
        turn, long = r.uniform(-0.9, 0.9), r.uniform(0.5, 2.2) * reach
        go, width = 0.0, r.uniform(1.5, 3.4)
        while go < long:
            step = r.uniform(1.0, 3.6)
            a = math.atan2(way[1], way[0]) + turn + r.uniform(-0.75, 0.75)
            to = q + np.array([math.cos(a), math.sin(a)]) * step
            fade = max(1, round(width * (1 - go / long) * per_cm / 5))
            chalk_pen.line([spot(q), spot(to)], fill=int(170 * (1 - 0.6 * go / long)), width=fade + 3)
            pen.line([spot(q), spot(to)], fill=255, width=fade)
            if r.random() < 0.10:
                b = a + r.choice((-1, 1)) * r.uniform(0.6, 1.2)
                side = to + np.array([math.cos(b), math.sin(b)]) * r.uniform(2, 7)
                pen.line([spot(to), spot(side)], fill=210, width=1)
            q, go = to, go + step
    shrink = lambda i: np.asarray(i.resize((w, h), Image.LANCZOS), np.float32).reshape(-1) / 255
    dark, pale = shrink(line_picture), shrink(chalk_picture.filter(ImageFilter.GaussianBlur(1.2))) * (0.55 + 0.45 * shape(1.5, 10, 2))
    pale = np.clip(pale, 0, 1) * (1 - skin)
    colour = colour * (1 - 0.6 * pale[:, None]) + np.array([0.70, 0.68, 0.63]) * 0.6 * pale[:, None]
    colour = colour * (1 - 0.86 * dark[:, None])
    relief = relief - dark * 0.9
    # Grey dust has blown over it, most of it near the break.
    grime = np.exp(-away / (reach * 1.1)) * (0.5 + 0.5 * shape(12, 11, 4))
    colour = colour * (1 - 0.30 * grime[:, None])
    colour = np.clip(colour, 0.0, 1.0)
    srgb = np.where(colour <= 0.0031308, colour * 12.92, 1.055 * colour ** (1 / 2.4) - 0.055)
    folder = scratch()
    picture, bumps = folder / f"{name}.png", folder / f"{name}_relief.png"
    Image.fromarray((srgb.reshape(h, w, 3) * 255 + 0.5).astype(np.uint8)).save(picture)
    Image.fromarray(((relief.reshape(h, w) * 0.25 + 0.6).clip(0, 1) * 255).astype(np.uint8)).save(bumps)
    return picture, bumps


def face_look(pictures, **more):
    return Skin("#ffffff", 0.74, picture=pictures[0], relief=(pictures[1], 0.42), **{"dirt": 0.35, "vary": 0.03, "film": 0.10, "dust": 0.5, **more})


def cable(m, points, radius=0.45, look="cable", r=None, open_end=True, n=6, sides=7):
    """A cable through some points; at its end the sheath is off and the wires show."""
    line = curve(points, n)
    m.tube(line, radius, look, sides)
    if open_end:
        r = r or random.Random(1)
        end, d = line[-1], unit(line[-1] - line[-2])
        side = unit(np.cross(d, [0.3, 0.8, 0.1]))
        other = np.cross(d, side)
        for i, colour in enumerate(WIRES):
            a = i * 2.1 + r.random()
            way = side * math.cos(a) + other * math.sin(a)
            long = r.uniform(2.5, 5)
            p = [end - d * 0.4 + way * radius * 0.4, end + d * long * 0.5 + way * (0.5 + r.random() * 0.8), end + d * long + way * r.uniform(0.6, 2.2)]
            m.tube(p, radius * 0.34, "wire", 5, tint=colour)
            m.tube([p[-1], p[-1] + unit(p[-1] - p[-2]) * 0.9], radius * 0.2, "copper", 5)
    return m


def crumbs(m, r, count, place_at, big=(0.6, 3.2), look="gypsum", points=8, flat=0.7, tint=None):
    """Lumps of plaster: few large ones, many small ones. `place_at` gives a spot (x, y, z of the ground)."""
    for i in range(count):
        size = big[0] + (big[1] - big[0]) * r.random() ** 3.2
        cloud = np.array([[r.gauss(0, 1) for _ in range(3)] for _ in range(points)])
        cloud = unit(cloud) * size * 0.5 * np.array([1.0, r.uniform(0.6, 1), flat * r.uniform(0.6, 1)])
        a = r.uniform(0, 6.3)
        cloud = cloud @ np.array([[math.cos(a), -math.sin(a), 0], [math.sin(a), math.cos(a), 0], [0, 0, 1]])
        x, y, z = place_at(size)
        cloud += [x, y, z - cloud[:, 2].min() - size * 0.05]
        m.lump(cloud, look, tint=tint(r) if tint else (1, 1, 1))
    return m


# ---------------------------------------------------------------- 1. walls


def _side(side, thick=1.25, bulge=None):
    """Brings a board of a wall 12 thick to its face: `side` 1 for the one that looks along +y."""

    def to(flat, w):
        y = 6 - thick + np.asarray(w, float)
        if bulge:
            y = y + bulge(flat)
        return np.stack([flat[:, 0], side * y, flat[:, 1]], -1)

    return to


def _wall_board(m, name, looks, line, side, r, high=335.0, bulge=None, src_box=None, cracks=10, flake=1.0, low=0.0):
    """One face of a wall that ends in a torn line, which runs from the ceiling to the floor."""
    edge = torn(line, r)
    edge[0], edge[-1] = (edge[0][0], high), (edge[-1][0], low)
    outline = np.concatenate([[(0, low), (0, high)], edge])
    ragged = np.concatenate([[0, 0], np.ones(len(edge))])
    lo, hi = (-0.5, low), (max(46.0, edge[:, 0].max() + 1), high)
    looks[name] = face_look(face_pictures(name, lo, hi, [edge], r, cracks=cracks, flake=flake))
    span = np.array(hi) - lo
    board(m, outline, ragged, _side(side, bulge=bulge), r, front=name, src=lambda f: (f - lo) / span, bend=9 if bulge else 0)
    return edge


def _wall_end(tex, front, rear, stud, seed, wools, flaps, chunks, cables, track=(38, 30)):
    s, r, looks, m = Shape(seed), random.Random(seed), usual(tex), Mesh()
    push = lambda side: (lambda f: 2.4 * smooth(f[:, 0], 8, 40) * (0.35 + 0.65 * noise(f, 60, seed + side, 2)))
    edges = {1: _wall_board(m, "paintA", looks, front, 1, r, bulge=push(1)), -1: _wall_board(m, "paintB", looks, rear, -1, r, bulge=push(-1))}
    # The stud that still stands closes the end of the sound wall, the next one has been bent away.
    m.sweep(bent([(2.2, 0, 0.3), (2.2, 0, 120), (2.3, 0.1, 230), (2.2, 0, 334.6)]), c_profile(), "steel")
    m.sweep(kinked(stud), c_profile(), "steel")
    u = [(-4.65, 0), (4.65, 0), (4.65, 4), (4.5, 4), (4.5, 0.15), (-4.5, 0.15), (-4.5, 4), (-4.65, 4)]
    for z, sign, long in ((0.05, 1, track[0]), (334.95, -1, track[1])):
        path = [(0.2, 0, z), (long * 0.6, 0, z), (long, 0.6, z - (0 if sign > 0 else 1.2))]
        m.sweep([(np.array(p), np.array([0, 1.0, 0]), np.array([0, 0, float(sign)])) for p in path], u, "steel")
    for lo, hi in wools:
        wool(m, lo, hi, r)
    # Paper hangs from the breaks.
    for side, k, wide, long, curl in flaps:
        edge = edges[side]
        i = int(np.argmin(np.abs(edge[:, 1] - k)))
        a, b = edge[max(i - 1, 0)], edge[min(i + 1, len(edge) - 1)]
        way = unit(b - a) * wide
        y = side * (5.9 + float(push(side)(edge[i : i + 1])[0]))
        flap(m, (edge[i][0] - 0.8, y, edge[i][1]), (0.35, side * 0.15, -1) if long > 9 else (0.7, side * 0.3, -0.6), (way[0], 0, way[1]), long, r, (0.35, side, 0), curl, look="flap")
    # Pieces of board that hang on their paper.
    for side, z, (w, h), swing, tilt in chunks:
        edge = edges[side]
        i = int(np.argmin(np.abs(edge[:, 1] - z)))
        o = torn([(0, 0), (w, -h * 0.1), (w * 0.85, -h * 0.75), (w * 0.35, -h), (-w * 0.1, -h * 0.6), (0, 0)], r, 2.2)[:-1]
        piece = Mesh()
        board(piece, o, np.ones(len(o)), lambda f, k: np.stack([f[:, 0], np.asarray(k, float) - 1.25, f[:, 1]], -1), r, front="flap", peel=1.2)
        x, y = edge[i][0] - 2.0, 6 + float(push(side)(edge[i : i + 1])[0])
        way = moved(x, side * y, z) @ (turned("z", 180) if side < 0 else moved()) @ turned("x", swing) @ turned("y", tilt)
        m.join(piece, way)
    for points in cables:
        cable(m, points, 0.55, r=r)
    crumbs(m, r, 26, lambda k: (r.uniform(1, 40), r.uniform(-9, 9), 0.0), (0.7, 4.2))
    put(s, m)
    return s, looks, (1024, 2048)


def wall_torn_end(tex):
    return _wall_end(
        tex,
        front=[(27, 335), (33, 304), (21, 268), (26, 238), (12, 208), (16, 176), (7, 146), (19, 120), (15, 92), (31, 66), (26, 30), (37, 0)],
        rear=[(36, 335), (29, 306), (33, 268), (17, 236), (25, 204), (20, 160), (29, 128), (11, 98), (15, 62), (9, 32), (22, 0)],
        stud=[(27, 0, 0.3), (27.5, 0, 70), (28, 0.5, 140), (32, 2.5, 172), (37, 5.5, 214), (38.5, 8, 252)], seed=101,
        wools=[((7.5, -4.3, 5), (21, 4.3, 112)), ((7.5, -4.2, 226), (23, 4.2, 331))],
        flaps=[(1, 262, 9, 22, 1.0), (1, 200, 7, 12, 1.4), (1, 128, 11, 27, 0.8), (1, 84, 6, 9, 1.6), (-1, 290, 8, 18, 1.0), (-1, 214, 10, 24, 0.9), (-1, 118, 7, 13, 1.5), (-1, 52, 6, 10, 1.2), (1, 312, 5, 8, 1.5)],
        chunks=[(1, 236, (15, 24), -17, 14), (-1, 150, (12, 17), -24, -10)],
        cables=[[(6, 1.5, 216), (15, 3, 215), (23, 6.5, 206), (27, 9.5, 186), (27.5, 10, 166)]])


def wall_torn_end_b(tex):
    return _wall_end(
        tex,
        front=[(43, 335), (38, 306), (44, 282), (29, 250), (32, 224), (18, 206), (22, 170), (13, 152), (17, 124), (5, 100), (9, 74), (6, 44), (13, 22), (10, 0)],
        rear=[(28, 335), (36, 300), (27, 262), (39, 236), (25, 196), (28, 150), (14, 132), (18, 96), (8, 70), (21, 44), (17, 18), (25, 0)],
        stud=[(30, 0, 334.6), (30.2, 0, 246), (32.5, -1.5, 196), (39, -6, 146)], seed=117,
        wools=[((7.5, -4.3, 168), (25, 4.3, 331)), ((7.5, -4.2, 4), (15, 4.2, 64))],
        flaps=[(1, 296, 10, 26, 0.9), (1, 238, 9, 17, 1.3), (1, 186, 12, 31, 0.7), (1, 112, 8, 12, 1.5), (1, 60, 7, 10, 1.4), (-1, 280, 9, 20, 1.1), (-1, 214, 11, 27, 0.8), (-1, 140, 8, 15, 1.2), (-1, 82, 7, 9, 1.6)],
        chunks=[(1, 158, (14, 26), -21, 12), (-1, 246, (13, 19), -18, -12)],
        cables=[[(8, -1, 128), (17, 0, 127), (24, 2, 117), (26, 3, 101), (24, 4, 90)], [(8, 1, 131), (19, 2, 132), (29, 5, 124), (33, 7, 109)]], track=(22, 40))


def wall_torn_top(tex):
    s, r, looks, m = Shape(131), random.Random(131), usual(tex), Mesh()
    lines = {1: [(-100, 13), (-84, 9), (-71, 21), (-55, 17), (-46, 31), (-33, 37), (-17, 26), (-5, 29), (8, 11), (25, 7), (37, 16), (52, 12), (63, 27), (80, 23), (91, 15), (100, 13)],
             -1: [(-100, 9), (-88, 19), (-70, 15), (-58, 6), (-40, 9), (-28, 22), (-12, 34), (4, 31), (20, 23), (33, 28), (47, 19), (60, 8), (74, 13), (88, 5), (100, 9)]}
    edges = {}
    push = lambda side: (lambda f: 1.8 * smooth(f[:, 1], 6, 36) * (0.3 + 0.7 * noise(f, 50, 131 + side, 2)))
    for side, name in ((1, "paintA"), (-1, "paintB")):
        edge = torn(lines[side], r)
        edge[0, 0], edge[-1, 0] = -100, 100
        outline = np.concatenate([[(100, 0), (-100, 0)], edge])
        lo, hi = (-100, -0.5), (100, 41)
        looks[name] = face_look(face_pictures(name, lo, hi, [edge], r, cracks=22))
        span = np.array(hi) - lo
        board(m, outline, np.concatenate([[0, 0], np.ones(len(edge))]), _side(side, bulge=push(side)), r, front=name, src=lambda f: (f - lo) / span, bend=9)
        edges[side] = edge
    for x, way in ((-72, [(-72, 0, 0), (-72, 0.2, 17), (-69, 2.5, 30), (-64, 7, 36)]), (-10, [(-10, 0, 0), (-10, 0, 25), (-12, -1.5, 39)]), (52, [(52, 0, 0), (52.5, 0, 13), (56, -3, 24), (63, -8, 29)])):
        m.sweep(kinked(way, twist=0.4), c_profile(), "steel")
    for x0, x1, top in ((-100, -74, 8), (-64, -12, 15), (-3, 50, 12), (59, 100, 7)):
        wool(m, (x0, -4.2, -0.5), (x1, 4.2, top), r, "+z", rag=6)
    for side, x, wide, long, curl in ((1, -62, 11, 16, 1.0), (1, -26, 9, 13, 1.3), (1, 14, 8, 6, 1.6), (1, 70, 12, 18, 0.9), (-1, -80, 9, 11, 1.2), (-1, -4, 12, 21, 0.8), (-1, 36, 9, 14, 1.2)):
        edge = edges[side]
        i = int(np.argmin(np.abs(edge[:, 0] - x)))
        flap(m, (edge[i][0], side * (6.2 + float(push(side)(edge[i : i + 1])[0])), edge[i][1] - 0.6), (0.1, side * 0.55, -0.8), (wide, 0, 0), long, r, (0, side, 0.2), curl, look="flap")
    cable(m, [(22, 0, 2), (22, 0.5, 18), (25, 3, 33), (34, 8, 36), (41, 11, 27), (43, 12, 15)], 0.5, r=r)
    crumbs(m, r, 34, lambda k: (r.uniform(-97, 97), r.uniform(-3, 3), r.uniform(5, 11)), (0.7, 3.4))
    put(s, m)
    return s, looks, (2048, 1024)


def wall_torn_hole(tex):
    """The way through a wall that was blown open. The hole in the wall itself is a box of 140 x 215."""
    s, r, looks, m = Shape(141), random.Random(141), usual(tex), Mesh()
    lines = {1: [(57, 0), (50, 28), (54, 52), (61, 78), (56, 104), (47, 128), (53, 158), (44, 184), (27, 199), (11, 206), (-9, 196), (-24, 201), (-41, 192), (-54, 168), (-47, 140), (-52, 112), (-61, 82), (-57, 58), (-49, 33), (-55, 0)],
             -1: [(49, 0), (55, 22), (60, 50), (52, 82), (58, 118), (62, 146), (54, 176), (36, 192), (20, 197), (2, 209), (-18, 203), (-33, 190), (-50, 184), (-60, 152), (-55, 124), (-46, 98), (-51, 66), (-60, 38), (-48, 14), (-51, 0)]}
    edges = {}
    push = lambda side: (lambda f: 2.2 * smooth(70 - np.minimum(70 - np.abs(f[:, 0]), (215 - f[:, 1])) * 1.0, 48, 70) * 0 + 2.4 * smooth(np.minimum(70 - np.abs(f[:, 0]), 215 - f[:, 1]), 3, 24) * (0.35 + 0.65 * noise(f, 45, 141 + side, 2)))
    for side, name in ((1, "paintA"), (-1, "paintB")):
        edge = torn(lines[side], r, 2.3)
        edge[0, 1], edge[-1, 1] = 0, 0
        outline = np.concatenate([[(-70, 0), (-70, 215), (70, 215), (70, 0)], edge])
        lo, hi = (-70, 0), (70, 215)
        looks[name] = face_look(face_pictures(name, lo, hi, [edge], r, cracks=26, per_cm=4))
        span = np.array(hi) - lo
        board(m, outline, np.concatenate([[0] * 4, np.ones(len(edge))]), _side(side, bulge=push(side)), r, front=name, src=lambda f: (f - lo) / span, bend=10)
        edges[side] = edge
    m.sweep(bent([(-65, 0, 0.2), (-65, 0, 110), (-65, 0, 215)]), c_profile(), "steel")
    m.sweep(bent([(65, 0, 0.2), (65, 0, 110), (65, 0, 215)], side=(0, -1, 0)), c_profile(), "steel")
    m.sweep(kinked([(-6, 0, 215), (-6, 0, 196), (-2, 5, 181), (6, 12, 172)], twist=0.6), c_profile(), "steel")
    u = [(-4.65, 0), (4.65, 0), (4.65, 4), (4.5, 4), (4.5, 0.15), (-4.5, 0.15), (-4.5, 4), (-4.65, 4)]
    for path in ([(-69.8, 0, 0.05), (-56, 0, 0.05), (-44, 0.8, 1.0)], [(69.8, 0, 0.05), (58, 0, 0.05), (49, -1, 1.8)]):
        m.sweep([(np.array(p, float), np.array([0, 1.0, 0]), np.array([0, 0, 1.0])) for p in path], u, "steel")
    wool(m, (-60, -4.2, 6), (-51, 4.2, 96), r, "+x", rag=5)
    wool(m, (-60, -4.2, 128), (-50, 4.2, 212), r, "+x", rag=6)
    wool(m, (52, -4.2, 58), (60, 4.2, 212), r, "-x", rag=5)
    wool(m, (0, -4.2, 200), (48, 4.2, 214), r, "-z", rag=7)
    for side, at, wide, long, curl in ((1, (-24, 201), 12, 30, 0.7), (1, (27, 199), 10, 21, 1.0), (1, (53, 158), 9, 18, 1.1), (1, (-52, 112), 8, 14, 1.4), (1, (61, 78), 8, 11, 1.5), (-1, (36, 192), 13, 26, 0.8), (-1, (-33, 190), 9, 17, 1.2), (-1, (-46, 98), 9, 19, 1.0), (-1, (58, 118), 7, 12, 1.4), (1, (-49, 33), 6, 9, 1.6)):
        edge = edges[side]
        i = int(np.argmin(np.linalg.norm(edge - np.array(at), axis=1)))
        way = unit(edge[min(i + 1, len(edge) - 1)] - edge[max(i - 1, 0)]) * wide
        out = np.array([-np.sign(at[0]) * 0.3, side * 0.6, 0.0])
        flap(m, (edge[i][0], side * (5.9 + float(push(side)(edge[i : i + 1])[0])), edge[i][1]), out * 0.5 + (0, 0, -1), (way[0], 0, way[1]), long, r, (out[0], side, 0), curl, look="flap")
    cable(m, [(30, 0.5, 214), (30, 1, 203), (27, 3, 188), (24, 5, 170), (26, 6, 152)], 0.55, r=r)
    cable(m, [(34, -0.5, 214), (35, -1, 200), (39, -3, 186), (38, -4, 176)], 0.45, "black", r=r)
    crumbs(m, r, 60, lambda k: (r.choice((-1, 1)) * (70 - 55 * r.random() ** 0.7), r.uniform(-13, 13), 0.0), (0.7, 5.0))
    put(s, m)
    return s, looks, (2048, 2048)


def _cavity(name, r):
    """A photograph of what is behind a board, taken with Blender's own camera: the other board from inside, a stud, wool."""
    scene = bpy.context.scene
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    s, m = Shape(3), Mesh()
    looks = {"paper": (0.33, 0.28, 0.22), "steel": (0.42, 0.44, 0.45), "wool": (0.50, 0.34, 0.075), "gypsum": (0.6, 0.58, 0.53), "cable": (0.35, 0.36, 0.36)}
    m.sheet([[(x, -10.6, z) for x in np.linspace(-45, 45, 12)] for z in np.linspace(-45, 45, 12)], "paper", (0, 1, 0))
    m.sweep(bent([(9, -5.3, -45), (9, -5.3, 45)]), c_profile(), "steel")
    wool(m, (-40, -10.4, -45), (4, -2.6, -4), r, "+z", rag=9, cell=2.4)
    cable(m, [(-30, -6, 45), (-22, -5, 20), (-14, -4, 4), (-9, -3.4, -14)], 0.5, r=r)
    put(s, m)
    for word, colour in looks.items():
        material = bpy.data.materials.get(word)
        if material:
            material.use_nodes = True
            node = material.node_tree.nodes["Principled BSDF"]
            node.inputs["Base Color"].default_value, node.inputs["Roughness"].default_value = (*colour, 1), 0.85
            if word == "wool":
                wave = material.node_tree.nodes.new("ShaderNodeTexNoise")
                wave.inputs["Scale"].default_value, wave.inputs["Detail"].default_value = 160, 8
                push = material.node_tree.nodes.new("ShaderNodeBump")
                push.inputs["Distance"].default_value = 0.01
                material.node_tree.links.new(wave.outputs[0], push.inputs["Height"])
                material.node_tree.links.new(push.outputs[0], node.inputs["Normal"])
    # The intact front board throws its shadow into the cavity: light only falls in through a hole.
    frame = bpy.data.meshes.new("front")
    ring = [(math.cos(a) * 21, math.sin(a) * 20) for a in np.linspace(0, 2 * math.pi, 24, endpoint=False)]
    points = [(x / 100, 0.012, z / 100) for x, z in ring] + [(x * 4 / 100, 0.012, z * 4 / 100) for x, z in ring]
    frame.from_pydata(points, [], [(i, (i + 1) % 24, 24 + (i + 1) % 24, 24 + i) for i in range(24)])
    front = bpy.data.objects.new("front", frame)
    front.visible_camera = False
    scene.collection.objects.link(front)
    lamp = bpy.data.lights.new("lamp", "AREA")
    lamp.energy, lamp.size = 14, 1.6
    o = bpy.data.objects.new("lamp", lamp)
    o.location = (-0.5, -1.5, 1.2)
    o.rotation_euler = (-mathutils.Vector(o.location)).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(o)
    eye = bpy.data.cameras.new("eye")
    eye.type, eye.ortho_scale = "ORTHO", 0.6
    c = bpy.data.objects.new("eye", eye)
    c.location, c.rotation_euler = (0, -3, 0), (math.pi / 2, 0, 0)
    scene.collection.objects.link(c)
    scene.camera = c
    scene.cycles.samples, scene.cycles.use_denoising = 48, True
    scene.view_settings.view_transform = "Standard"
    scene.render.resolution_x = scene.render.resolution_y = 520
    scene.render.image_settings.file_format = "PNG"
    path = scratch() / f"{name}_cavity.png"
    scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    for material in list(bpy.data.materials):
        bpy.data.materials.remove(material)
    return path


def wall_hole_small(tex):
    """A blow from the other side: the board has burst towards the viewer, behind it the cavity, which is a picture."""
    r = random.Random(151)
    cavity = _cavity("WallHoleSmall", r)
    s, looks, m = Shape(151), usual(tex), Mesh()
    n = 34
    ways = np.linspace(0, 2 * math.pi, n, endpoint=False)
    wide = np.array([15.5 + 4.2 * math.sin(2 * a + 0.7) + 2.4 * math.sin(5 * a) + r.uniform(-1.5, 1.5) for a in ways])
    hole = np.stack([np.cos(ways) * wide * 1.06, np.sin(ways) * wide], -1)
    back = np.concatenate([hole * 1.12])
    flat, faces = filled(back)
    m.add(np.stack([flat[:, 0], np.full(len(flat), 0.25), flat[:, 1]], -1), faces, "cavity", (0, 1, 0), src=flat / 60 + 0.5, flat=flat)
    edge = torn([*hole, hole[0]], r, 1.6, rag=0.6)[:-1]
    k = len(edge)
    a = np.arctan2(edge[:, 1], edge[:, 0])
    rim = 26.5 + 2.2 * np.sin(3 * a + 1) + 1.2 * noise(edge, 8, 5)
    outer = np.stack([np.cos(a) * rim, np.sin(a) * rim], -1)
    lo, hi = (-30, -30), (30, 30)
    looks["burst"] = face_look(face_pictures("WallHoleSmall", lo, hi, [np.concatenate([edge, edge[:1]])], r, per_cm=8, cracks=34, reach=11, flake=1.1))
    # Petals: the board lifts off the wall towards the hole, each piece as far as it was pushed.
    lift = 1.3 + 1.0 * noise(np.stack([np.cos(a) * 3, np.sin(a) * 3], -1), 1.5, 9, 2)
    rows = []
    for t in (0, 0.35, 0.65, 0.85, 1.0):
        flat = outer * (1 - t) + edge * t
        rows.append(np.stack([flat[:, 0], 0.05 + (lift + 0.5) * t**1.7 + 0.12 * noise(flat, 4, 3) * t, flat[:, 1]], -1))
    rows = np.array(rows)
    close = lambda x: np.concatenate([x, x[:, :1]], 1)
    around = close(rows)
    src = (around[..., [0, 2]] + 30) / 60
    m.add(around.reshape(-1, 3), [(i * (k + 1) + j, i * (k + 1) + j + 1, (i + 1) * (k + 1) + j + 1, (i + 1) * (k + 1) + j) for i in range(len(rows) - 1) for j in range(k)], "burst", (0, 1, 0), src=src.reshape(-1, 2), flat=around[..., [0, 2]].reshape(-1, 2))
    inward = -unit(np.stack([edge[:, 0], edge[:, 0] * 0, edge[:, 1]], -1))
    chew = 0.35 + 0.45 * np.abs(noise(edge, 2.2, 21, 2))
    top = rows[-1]
    low = top + inward * 0.2
    core = [top, top + inward * chew[:, None] - (0, 0.25, 0) * 1, top + inward * (chew * 0.7)[:, None] - np.array([0, 1, 0]) * 0.75, np.stack([edge[:, 0] * 1.03, np.full(k, 0.2), edge[:, 1] * 1.03], -1)]
    strip = close(np.array(core))
    for start in range(0, k, 30):
        q = slice(start, min(start + 31, k + 1))
        m.sheet(np.transpose(strip[:, q], (1, 0, 2)), "gypsum", np.repeat((close(inward[None])[0][q] + (0, 0.7, 0))[:, None], 4, 1))
    for i in r.sample(range(k), 9):  # paper that hangs over the hole
        out = unit(np.array([-edge[i][0] * 0.4, 12, 0]))
        way = unit(np.array([-edge[i][1], 0, edge[i][0]])) * r.uniform(3, 7)
        flap(m, top[i] + (0, 0.1, 0), (inward[i] * 0.6 + (0, 0.5, -0.6)), way, r.uniform(4, 9), r, out, 1.0, look="flap")
    looks["cavity"] = Skin("#ffffff", 0.95, picture=cavity, dirt=0.0, vary=0.02, smudge=0)
    put(s, m)
    return s, looks, (1024, 1024)


def blockwork_end(tex):
    """Blocks in their bond, broken off or fallen out, plaster torn back from them on both faces."""
    s, r, looks, m = Shape(161), random.Random(161), usual(tex), Mesh()
    looks["block"] = Skin("#8f8c86", 0.93, crumbs=(0.8, 0.09), dirt=0.45, vary=0.08, film=0.2, dust=0.6)
    looks["break"] = Skin("#9d9a93", 0.95, crumbs=(1.7, 0.30), dirt=0.5, vary=0.08, dust=0.5, film=0.12)
    looks["mortar"] = Skin("#a9a59c", 0.95, crumbs=(0.9, 0.16), dirt=0.6, vary=0.06, film=0.15)
    looks["gypsum"] = Skin("#bdb6a9", 0.95, crumbs=(0.9, 0.15), dirt=0.42)
    ends = [38, 30, 39.5, 19.5, 26, 19.5, 39.5, 33, 39.5, 17, 12, 19.5, 8, 19.5, 24, 19.5, 39.5]
    z = 0.0
    for i, long in enumerate(ends):
        top = min(z + 19.0, 335)
        whole = abs(long - 19.5) < 0.1 or abs(long - 39.5) < 0.1
        starts = [0.0] if i % 2 == 0 else [0.0, 20.5]
        for x0 in starts:
            x1 = min(long, 39.5 if i % 2 == 0 else (19.5 if x0 == 0 else 60))
            if x1 - x0 < 2:
                continue
            broken = not (whole or (i % 2 and x0 == 0 and long > 20))
            h, w = 4.7, x1 - x0
            ny, nz = (5, 7) if broken else (2, 2)
            face = np.array([[(x1, y, q) for y in np.linspace(-h, h, ny)] for q in np.linspace(z, top, nz)])
            if broken:
                f = face.reshape(-1, 3)
                push = 3.2 * noise(f, 14, 161 + i, 2) + 1.3 * noise(f, 4, 171 + i, 2) + (f[:, 2] - (z + top) / 2) * r.uniform(-0.25, 0.25)
                f[:, 0] = np.maximum(f[:, 0] + push, x0 + 1)
                face = f.reshape(face.shape)
            else:
                face[..., 0] += 0.25 * noise(face.reshape(-1, 3), 5, i).reshape(face.shape[:2])
            m.sheet(face, "break" if broken else "block", (1, 0, 0))
            for row, out in ((face[:, 0], (0, -1, 0)), (face[:, -1], (0, 1, 0)), (face[0], (0, 0, -1)), (face[-1], (0, 0, 1))):
                near = row.copy()
                near[:, 0] = x0
                m.sheet(np.stack([near, row], 1), "block", out)
        joint = min(long, ends[i + 1] if i + 1 < len(ends) else long) - r.uniform(0.8, 2.5)
        if i + 1 < len(ends) and joint > 1:
            n = max(3, int(joint / 6))
            for y, out in ((-4.4, (0, -1, 0)), (4.4, (0, 1, 0))):
                m.sheet([[(joint * t / n, y, q) for t in range(n + 1)] for q in (z + 18.9, z + 20.1)], "mortar", out)
            m.sheet([[(joint, y, q) for y in (-4.4, 0, 4.4)] for q in (z + 18.9, z + 20.1)], "mortar", (1, 0, 0))
        # What is left of the bed of mortar on a block that lost its neighbour above.
        if i + 1 < len(ends) and long - ends[i + 1] > 6:
            x0, x1 = ends[i + 1] - 1, long - 1.5
            rows = [[(x, y, z + 19.0 + (0.0 if a in (0, 3) or b in (0, 6) else max(0.0, 0.7 + 0.6 * float(noise([[x, y, z]], 4, 7)[0])))) for b, x in enumerate(np.linspace(x0, x1, 7))] for a, y in enumerate(np.linspace(-4.5, 4.5, 4))]
            m.sheet(rows, "mortar", (0, 0, 1))
        z += 20.0
    push = lambda f: 0.5 * smooth(f[:, 0], 6, 30) * (0.5 + 0.5 * noise(f, 40, 7, 2))
    _wall_board(m, "paintA", looks, [(24, 335), (33, 312), (17, 286), (20, 262), (6, 238), (9, 204), (5, 176), (22, 160), (30, 132), (17, 112), (12, 86), (21, 58), (15, 30), (28, 0)], 1, r, bulge=push, cracks=16)
    _wall_board(m, "paintB", looks, [(34, 335), (21, 318), (25, 290), (11, 262), (7, 230), (12, 196), (4, 172), (17, 150), (26, 118), (14, 92), (23, 66), (31, 40), (18, 16), (22, 0)], -1, r, bulge=push, cracks=16)
    crumbs(m, r, 34, lambda k: (r.uniform(1, 44), r.uniform(-11, 11), 0.0), (0.8, 6.0), "break")
    put(s, m)
    return s, looks, (1024, 2048)


# ---------------------------------------------------------------- 2. on the floor


def _scatter(m, r, pieces, spread, drop=(6, 34), grounds=(), flip=0.45, lean=0.5, walls=(), frames=140, **more):
    """Lets pieces fall over an area of `spread` (half sizes, with a thicker middle) and joins them where they came to rest."""
    bodies = []
    for i, p in enumerate(pieces):
        a, d = r.uniform(0, 2 * math.pi), r.random() ** 0.62
        x, y = math.cos(a) * d * spread[0], math.sin(a) * d * spread[1] + (spread[2] if len(spread) > 2 else 0)
        z = drop[0] + (drop[1] - drop[0]) * i / max(1, len(pieces) - 1)
        way = moved(x, y, z) @ turned("z", r.uniform(0, 360)) @ turned("x", r.uniform(-28, 28) * lean + (180 if r.random() < flip else 0)) @ turned("y", r.uniform(-28, 28) * lean)
        bodies.append((p.cloud(), way))
    for p, way in zip(pieces, settle(bodies, grounds, walls=walls, frames=frames, **more)):
        m.join(p, way)
    return m


def _rest(m, r, count, half, big, look="gypsum", power=0.7, centre=(0, 0), points=8, inner=0.0, tint=None):
    """Crumbs that lie on whatever is there already, thicker in the middle."""
    high = over(m)

    def spot(size):
        a, d = r.uniform(0, 2 * math.pi), inner + (1 - inner) * r.random() ** power
        x, y = centre[0] + math.cos(a) * d * half[0], centre[1] + math.sin(a) * d * half[1]
        return x, y, high(x, y)

    return crumbs(m, r, count, spot, big, look, points, tint=tint)


def plaster_pile_small(tex):
    s, r, looks, m = Shape(201), random.Random(201), usual(tex), Mesh()
    base = mound(Mesh(), r, (33, 25), 7.5, sectors=34, rings=7)
    m.join(base)
    pieces = [shard(r, r.uniform(20, 34), r.uniform(14, 24), step=3.2) for _ in range(5)] + [shard(r, r.uniform(9, 17), r.uniform(7, 12), step=2.8) for _ in range(9)]
    _scatter(m, r, pieces, (24, 18), (9, 34), [base])
    _rest(m, r, 70, (40, 31), (0.6, 4.4))
    seen(m)
    put(s, m)
    return s, looks, (1024, 1024)


def plaster_pile_large(tex):
    s, r, looks, m = Shape(205), random.Random(205), usual(tex), Mesh()
    base = mound(Mesh(), r, (86, 57), 25, sectors=52, rings=11, lumps=1.6)
    m.join(base)
    pieces = [shard(r, r.uniform(48, 74), r.uniform(30, 46), step=4.2, straight=0.25) for _ in range(7)]
    pieces += [shard(r, r.uniform(24, 40), r.uniform(16, 27), step=3.6) for _ in range(10)] + [shard(r, r.uniform(10, 20), r.uniform(8, 14), step=3.2) for _ in range(14)]
    r.shuffle(pieces)
    _scatter(m, r, pieces, (62, 40), (26, 96), [base], lean=0.9, frames=170)
    high = over(m)
    path = [(-38, -28, high(-38, -28) - 7), (-16, -14, high(-14, -14) + 2), (6, 4, high(4, 2) + 7), (30, 16, high(24, 12) + 17)]
    m.sweep(kinked(path, side=(0.4, -0.7, 0.5), twist=0.7), c_profile(), "steel")
    bale = wool(Mesh(), (-14, -5, -10), (14, 3, 8), r, "+z", rag=6)
    m.join(bale, moved(-40, 26, high(-40, 26) + 5) @ turned("z", 34) @ turned("x", 62))
    _rest(m, r, 130, (100, 70), (0.8, 6.5))
    seen(m)
    put(s, m)
    return s, looks, (2048, 1024)


def plaster_sheet(tex):
    """A broken board, folded over its crack, on the crumbs that it lies on."""
    s, r, looks, m = Shape(211), random.Random(211), usual(tex), Mesh()
    line = [(-55, -30), (-38, -39), (-6, -33), (20, -41), (47, -34), (56, -12), (44, 6), (53, 30), (30, 41), (4, 35), (-22, 40), (-49, 33), (-43, 8)]
    outline = torn([*line, line[0]], r, 2.6)[:-1]
    crack = torn([(14, -42), (9, -20), (17, 2), (8, 22), (13, 42)], r, 3)
    lo, hi = np.array([-59.0, -44]), np.array([59.0, 45])
    looks["sheet"] = face_look(face_pictures("PlasterSheet", lo, hi, [np.concatenate([outline, outline[:1]]), crack], r, per_cm=5, cracks=30, reach=13, flake=0.75), dust=0.62, film=0.2)

    def to(flat, w):
        x, y = flat[:, 0], flat[:, 1]
        fold = np.interp(y, crack[:, 1], crack[:, 0])
        z = 2.2 + (x + 58) * 0.115 - np.maximum(0, x - fold) * 0.255 + 0.045 * (y + 40) + 0.8 * noise(flat, 34, 5, 2)
        return np.stack([x, y, np.maximum(z, 0.15) + w], -1)

    board(m, outline, np.ones(len(outline)), to, r, front="sheet", src=lambda f: (f - lo) / (hi - lo), bend=6)
    for _ in range(3):
        p = shard(r, r.uniform(12, 20), r.uniform(8, 13), step=2.6)
        m.join(p, moved(r.uniform(-52, 60), r.choice((-46, 47)) + r.uniform(-4, 4), 0.1) @ turned("z", r.uniform(0, 360)) @ turned("x", r.choice((0, 180)), (0, 0, 0.6)))
    crumbs(m, r, 60, lambda k: (r.uniform(-62, 62), r.choice((-1, 1)) * r.uniform(30, 50), 0.0), (0.6, 4.5))
    _rest(m, r, 26, (52, 36), (0.5, 2.2))
    seen(m)
    put(s, m)
    return s, looks, (1024, 1024)


def plaster_chunks(tex):
    s, r, looks, m = Shape(215), random.Random(222), usual(tex), Mesh()
    pieces = [shard(r, r.uniform(26, 44), r.uniform(16, 27), step=3.0) for _ in range(4)] + [shard(r, r.uniform(12, 24), r.uniform(9, 16), step=2.6) for _ in range(8)] + [shard(r, r.uniform(6, 11), r.uniform(5, 8), step=2.4) for _ in range(8)]
    r.shuffle(pieces)
    _scatter(m, r, pieces, (70, 70), (3, 14), lean=0.7, friction=0.95)
    _rest(m, r, 95, (76, 76), (0.5, 3.8), power=0.55)
    seen(m)
    put(s, m)
    return s, looks, (1024, 1024)


def crumbs_wall(tex):
    """Lies along a wall: the wall is at y = 0."""
    s, r, looks, m = Shape(221), random.Random(221), usual(tex), Mesh()
    n, k = 56, 7
    rows = []
    for j in range(k + 1):
        t = j / k
        x = np.linspace(-100, 100, n + 1)
        ends = smooth(100 - np.abs(x), 0, 16)
        wide = (17 + 8 * noise(np.stack([x, x * 0], -1), 34, 5, 3) + 3 * noise(np.stack([x, x * 0], -1), 7, 6, 2)) * (0.25 + 0.75 * ends)
        high = (5.2 + 2.6 * noise(np.stack([x, x * 0], -1), 27, 7, 3)) * ends
        y = wide * t
        z = high * (1 - t) ** 1.5 + 0.7 * noise(np.stack([x, y], -1), 6, 8, 3) * (1 - t) + (0.35 if j < k else -0.5)
        rows.append(np.stack([x, y, np.maximum(z, -0.5)], -1))
    base = Mesh().sheet(rows, "heap", (0, 0, 1), flat=False)
    m.join(base)
    pieces = [shard(r, r.uniform(9, 24), r.uniform(7, 14), step=2.6) for _ in range(11)]
    bodies = [(p.cloud(), moved(-88 + 17.6 * i + r.uniform(-4, 4), r.uniform(6, 13), 12) @ turned("z", r.uniform(-20, 20)) @ turned("x", r.uniform(38, 72))) for i, p in enumerate(pieces)]
    for p, way in zip(pieces, settle(bodies, [base], walls=[((-150, -40, -5), (150, 0, 90))], friction=0.95)):
        if way.translation.y < 27 and abs(way.translation.x) < 92:
            m.join(p, way)
    high_at = over(m)

    def spot(size):
        x, y = r.uniform(-99, 99), size * 0.5 + 34 * r.random() ** 1.7
        return x, y, high_at(x, y)

    crumbs(m, r, 135, spot, (0.5, 4.2))
    m.points = [[x, max(y, 0.0), z] for x, y, z in m.points]
    seen(m)
    put(s, m)
    return s, looks, (2048, 512)


def panel_pictures():
    """The face of a mineral panel: pinholes and short worms. Returns colour and relief of 60 x 60 cm that repeat."""
    r, n = random.Random(4), 1000
    colour, relief = Image.new("RGB", (n, n), "#dcdad4"), Image.new("L", (n, n), 150)
    pen, deep = ImageDraw.Draw(colour), ImageDraw.Draw(relief)
    for _ in range(5200):
        x, y, q = r.uniform(0, n), r.uniform(0, n), r.choice((0.7, 0.9, 1.3))
        pen.ellipse((x - q, y - q, x + q, y + q), fill=r.choice(("#8f8b82", "#a19d93", "#7d7970")))
        deep.ellipse((x - q, y - q, x + q, y + q), fill=20)
    for _ in range(900):
        x, y, a = r.uniform(0, n), r.uniform(0, n), r.uniform(0, 6.3)
        for _ in range(r.randint(2, 6)):
            b = (x + math.cos(a) * 3.4, y + math.sin(a) * 3.4)
            pen.line((x, y, *b), fill=r.choice(("#8a867c", "#7a766d")), width=r.choice((2, 2, 3)))
            deep.line((x, y, *b), fill=10, width=2)
            x, y, a = *b, a + r.uniform(-0.8, 0.8)
    folder = scratch()
    colour.filter(ImageFilter.GaussianBlur(0.6)).save(folder / "panel.png")
    relief.filter(ImageFilter.GaussianBlur(0.5)).save(folder / "panel_relief.png")
    return folder / "panel.png", folder / "panel_relief.png"


def _panel_looks():
    colour, relief = panel_pictures()
    return {"tile": Skin("#ffffff", 0.9, picture=colour, picture_cm=60, relief=(relief, 0.35), dirt=0.3, vary=0.04, film=0.12, dust=0.55), "tilecore": Skin("#b3a68c", 0.96, crumbs=(0.5, 0.10), fibres=(0.2, 1.6, 0.08, "x"), dirt=0.4),
            "tileback": Skin("#a7a090", 0.95, crumbs=(0.6, 0.04), fibres=(0.25, 1.5, 0.03, "x"), dirt=0.3, film=0.25, dust=0.6), "rail": Skin("#cbcbc6", 0.42, dirt=0.35, scratch=0.5, film=0.12, dust=0.5)}


PANEL = ("tile", "tileback", "tilecore")


def _panel_pieces(r, centre, ways, step=2.2):
    out = []
    for outline, ragged in star(59.4, 59.4, centre, ways, r, step):
        out.append(board(Mesh(), outline, ragged, lying, r, 1.6, *PANEL, peel=0.8))
    return out


def ceiling_panel_broken(tex):
    s, r, looks, m = Shape(231), random.Random(231), {**usual(tex), **_panel_looks()}, Mesh()
    pieces = _panel_pieces(r, (-4, 6), (0.35, 2.5, 4.4))
    starts = [moved(11, 9, 1) @ turned("z", 8), moved(-13, 3, 3.6) @ turned("z", -17), moved(4, -14, 6) @ turned("z", 22) @ turned("x", 7)]
    for p, way in zip(pieces, settle([(p.cloud(), w) for p, w in zip(pieces, starts)], friction=0.9)):
        m.join(p, way)
    _rest(m, r, 46, (44, 42), (0.4, 2.6), "tilecore", power=0.5)
    seen(m)
    put(s, m)
    return s, looks, (1024, 1024)


def t_rail():
    """A rail of a hung ceiling: the flange is at the bottom, the web stands on it."""
    return [(-1.2, 0), (1.2, 0), (1.2, 0.14), (0.12, 0.14), (0.12, 3.1), (0.34, 3.1), (0.34, 3.8), (-0.34, 3.8), (-0.34, 3.1), (-0.12, 3.1), (-0.12, 0.14), (-1.2, 0.14)]


def ceiling_panels_fallen(tex):
    s, r, looks, m = Shape(235), random.Random(237), {**usual(tex), **_panel_looks()}, Mesh()
    whole = lambda: board(Mesh(), [(-29.7, -29.7), (29.7, -29.7), (29.7, 29.7), (-29.7, 29.7)], [0] * 4, lying, r, 1.6, *PANEL)
    pieces = [whole(), whole(), *_panel_pieces(r, (6, -3), (0.9, 3.0, 5.2)), *_panel_pieces(r, (-9, 8), (1.9, 4.6)), *_panel_pieces(r, (2, 11), (0.2, 2.2, 3.7, 5.3))[:3]]
    spots = [(-48, 18, 2, 24, 0), (30, -20, 5, -38, 5), (62, 34, 3, 70, 0), (2, 38, 7, 12, 180), (-26, -40, 4, 140, 0), (18, 14, 12, 55, 8), (-70, -28, 4, -20, 180), (-8, -8, 17, 95, -9), (68, -32, 6, 15, 0), (46, 4, 15, 200, 12)]
    starts = [moved(x, y, z) @ turned("z", a) @ turned("x", b) for x, y, z, a, b in spots]
    for p, way in zip(pieces, settle([(p.cloud(), w) for p, w in zip(pieces, starts)], friction=0.9, frames=160)):
        m.join(p, way)
    high = over(m)
    path = [(-84, -8, 2.0), (-30, 2, high(-30, 2) + 1.0), (14, 8, high(14, 8) + 9), (70, -14, high(70, -14) + 1.0), (90, -24, 0.6)]
    m.sweep(kinked(path, side=(0.1, 0.8, 0.45), twist=1.1), t_rail(), "rail")
    m.sweep(kinked([(-30, 62, 0.4), (-22, 34, high(-22, 34) + 0.8), (-12, 2, high(-12, 2) + 5)], side=(0.9, 0.2, 0.2), twist=0.8), t_rail(), "rail")
    _rest(m, r, 80, (96, 66), (0.4, 3.4), "tilecore", power=0.55)
    seen(m)
    put(s, m)
    return s, looks, (2048, 1024)


def _glass_looks():
    return {"rim": Skin("#9fc4b4", 0.10, dirt=0.0, smudge=0.08, vary=0.05), "bit": Skin("#bfd3ca", 0.14, dirt=0.15, smudge=0.1, vary=0.12)}


def _pane(clear, solid, outline, way, thick=0.45, rim="rim"):
    """A piece of glass: its faces belong to the clear part, its broken edge is what one sees of it."""
    o = np.asarray(outline, float)
    if signed(o) < 0:
        o = o[::-1]
    flat, faces = filled(o)
    n = len(o)
    m = np.array(way)
    place = lambda p: np.asarray(p) @ m[:3, :3].T + m[:3, 3]
    for z, up in ((thick, 1), (0, -1)):
        clear.add(place(np.concatenate([flat, np.full((len(flat), 1), z)], 1)), faces, "Glass", m[:3, 2] * up, src=flat)
    ring = np.concatenate([o, o[:1]])
    out = np.concatenate([o - o.mean(0), (o - o.mean(0))[:1]])
    for i in range(n):  # every edge flat and sharp
        rows = [np.concatenate([ring[i : i + 2], np.full((2, 1), z)], 1) for z in (0, thick)]
        d = ring[i + 1] - ring[i]
        solid.sheet([place(q) for q in rows], rim, m[:3, :3] @ np.array([d[1], -d[0], 0]), flat=True)


def _fracture(r, wide, deep, centre, spokes=15, circles=(0.1, 0.24, 0.45, 0.75)):
    """The cells into which a blow breaks a pane: spokes from the point of impact and arcs between them."""
    a = sorted((i + r.uniform(-0.36, 0.36)) * 2 * math.pi / spokes for i in range(spokes))
    c = np.array(centre, float)

    def reach(k):
        d = np.array([math.cos(k), math.sin(k)])
        return min((math.copysign(wide / 2, d[0]) - c[0]) / (d[0] or 1e-9), (math.copysign(deep / 2, d[1]) - c[1]) / (d[1] or 1e-9))

    at = lambda k, t: c + np.array([math.cos(k), math.sin(k)]) * reach(k) * t
    rows = [[t * r.uniform(0.78, 1.24) for _ in a] for t in circles]
    cells = []
    for i in range(spokes):
        j = (i + 1) % spokes
        for q in range(len(circles) + 1):
            low = [0.0, 0.0] if q == 0 else [rows[q - 1][i], rows[q - 1][j]]
            top = [1.0, 1.0] if q == len(circles) else [rows[q][i], rows[q][j]]
            cell = [at(a[i], low[0]), at(a[i], top[0])]
            if q == len(circles):
                for corner in ((wide / 2, deep / 2), (-wide / 2, deep / 2), (-wide / 2, -deep / 2), (wide / 2, -deep / 2)):
                    k = math.atan2(corner[1] - c[1], corner[0] - c[0]) % (2 * math.pi)
                    lo, hi = a[i] % (2 * math.pi), a[j] % (2 * math.pi)
                    if (lo < k < hi) if lo < hi else (k > lo or k < hi):
                        cell.append(np.array(corner))
            cell.append(at(a[j], top[1]))
            if q:
                cell.append(at(a[j], low[1]))
            cells.append((q, np.array(cell)))
    return cells


def glass_shards(tex):
    """What fell out of a window, seen from above: large pieces near the middle, splinters all around."""
    s, r, clear, m = Shape(241), random.Random(241), Mesh(), Mesh()
    for q, cell in _fracture(r, 122, 78, (12, -6), 13):
        if r.random() < (0.5 if q == 0 else 0.10):
            continue
        c = cell.mean(0)
        at = c * np.array([1.0, 1.02]) + [r.gauss(0, 5), r.gauss(0, 5)] + unit(c) * r.uniform(0, 7)
        tilt = r.random() < 0.22
        way = moved(at[0], at[1], 0.05 + (r.uniform(0.3, 1.2) if tilt else 0)) @ turned("z", r.gauss(0, 34)) @ turned("x", r.uniform(2, 7) if tilt else r.uniform(-0.3, 0.3)) @ turned("y", r.uniform(-4, 4) if tilt else 0)
        if r.random() < 0.3 and len(cell) > 3 and q > 1:  # broke once more when it hit the floor
            k = r.randrange(1, len(cell) - 1)
            parts = [np.concatenate([cell[:k + 1], cell[:1] * 0 + cell.mean(0)]), np.concatenate([cell[k:], cell[:1], cell.mean(0)[None]])]
        else:
            parts = [cell]
        for p in parts:
            if abs(signed(p)) > 2.0:
                push = moved(r.uniform(-2, 2), r.uniform(-2, 2), 0) @ turned("z", r.uniform(-14, 14)) if len(parts) > 1 else moved()
                _pane(clear, m, p - c, way @ push)
    for _ in range(150):
        a, d = r.uniform(0, 6.3), r.random() ** 0.6
        size, k = r.uniform(0.35, 1.0) if r.random() < 0.7 else r.uniform(1.0, 3.2), r.uniform(0, 6.3)
        p = np.array([(math.cos(k + b) * size * r.uniform(0.5, 1), math.sin(k + b) * size * r.uniform(0.25, 0.8)) for b in (0, 2.1, 4.2)])
        x, y = math.cos(a) * d * 76, math.sin(a) * d * 51
        m.lump(np.concatenate([np.c_[p, np.zeros(3)], np.c_[p * 0.9, np.full(3, 0.4)]]) + [x, y, 0], "bit")
    put(s, m, smoothly=False)
    put(s, clear, "Glass", smoothly=False)
    return s, _glass_looks(), (512, 512)


def glass_heap(tex):
    """Tempered glass falls into crumbs. Lies below a window: the wall is at y = 0."""
    s, r, m = Shape(245), random.Random(245), Mesh()
    looks = {"bed": Skin("#a9c0b6", 0.22, crumbs=(1.0, 0.34), dirt=0.55, smudge=0.1, vary=0.10), **_glass_looks()}
    n, k, rows = 60, 8, []
    for j in range(k + 1):
        t = j / k
        x = np.linspace(-98, 98, n + 1)
        ends = smooth(98 - np.abs(x), 0, 26)
        line = np.stack([x, x * 0], -1)
        wide = (30 + 9 * noise(line, 30, 3, 3)) * (0.2 + 0.8 * ends)
        y = wide * t
        z = (4.6 + 2.2 * noise(line, 40, 4, 2)) * ends * np.sin(math.pi * min(1.0, 0.30 + 0.70 * t)) ** 1.2 * (1 - 0.3 * t) + 0.5 * noise(np.stack([x, y], -1), 5, 5, 2) + (0.3 if j < k else -0.8)
        rows.append(np.stack([x, y, np.maximum(z, -0.6)], -1))
    m.sheet(rows, "bed", (0, 0, 1), flat=False)
    high = over(m)
    for i in range(330):
        x = r.gauss(0, 46) if r.random() < 0.6 else r.uniform(-100, 100)
        y = 50 * r.random() ** (1.0 if i % 3 else 0.6)
        if abs(x) > 100:
            continue
        a, size = r.uniform(0, 6.3), r.uniform(0.35, 0.72)
        cube = np.array([[(i >> 0 & 1) - 0.5, (i >> 1 & 1) - 0.5, (i >> 2 & 1) - 0.5] for i in range(8)]) * size * 2 * [r.uniform(0.7, 1.3), r.uniform(0.7, 1.1), 0.75]
        cube = cube + np.array([[r.uniform(-0.14, 0.14) for _ in range(3)] for _ in range(8)]) * size
        turn = np.array(turned("z", math.degrees(a)) @ turned("x", r.uniform(-35, 35)))[:3, :3]
        cube = cube @ turn.T
        m.lump(cube + [x, y, high(x, y) - cube[:, 2].min() - 0.12], "bit")
    put(s, m, smoothly=False)
    return s, looks, (1024, 512)


def _block(r, long=39.0, high=19.0, deep=9.4, broken=False):
    """A hollow block of concrete that lies on its broad side: the two holes run along y."""
    m, seed = Mesh(), r.randrange(999)
    xs = np.linspace(-long / 2, long / 2, 9 if long > 25 else 6)
    zs = np.linspace(0, deep, 4)
    ys = np.linspace(-high / 2, high / 2, 6)
    holes = [(-16.5, -1.8), (1.8, 16.5)] if long > 30 else [(-long / 2 + 3, long / 2 - 3 if not broken else long / 2 - 0.5)]

    def rough(p, end=False):
        p = np.array(p, float)
        q = p.reshape(-1, 3)
        near = np.stack([long / 2 - np.abs(q[:, 0]), high / 2 - np.abs(q[:, 1]), np.minimum(q[:, 2], deep - q[:, 2])], -1)
        corner = np.sort(near, 1)[:, 1]  # chips along the edges
        chip = np.clip(1.4 - corner, 0, 1.4) * np.clip(noise(q, 5, seed, 2) + 0.05, 0, 1) * 0.9
        middle = np.array([0, 0, deep / 2])
        q = q - unit(q - middle) * chip[:, None]
        if broken:
            far = smooth(q[:, 0], long / 2 - 7, long / 2)
            q[:, 0] += far * (4.5 * noise(q, 9, seed + 2, 3) - 1.0)
        return q.reshape(p.shape)

    grid = lambda a, b, f: rough([[f(u, v) for v in b] for u in a])
    m.sheet(grid(xs, ys, lambda x, y: (x, y, deep)), "block", (0, 0, 1))
    m.sheet(grid(xs, ys, lambda x, y: (x, y, 0.0)), "block", (0, 0, -1))
    m.sheet(grid(ys, zs, lambda y, z: (-long / 2, y, z)), "block", (-1, 0, 0))
    m.sheet(grid(ys, zs, lambda y, z: (long / 2, y, z)), "break" if broken else "block", (1, 0, 0))
    for sign in (-1, 1):
        y = sign * high / 2
        cuts = sorted({-long / 2, *[k for h in holes for k in h], long / 2})
        for x0, x1 in zip(cuts, cuts[1:]):
            hollow = any(h[0] - 0.01 <= x0 and x1 <= h[1] + 0.01 for h in holes)
            for z0, z1 in ((0, 2.3), (2.3, deep - 2.3), (deep - 2.3, deep)):
                if hollow and z0 == 2.3:
                    m.sheet([[(x0, y - sign * 6.0, z) for z in (z0, z1)], [(x1, y - sign * 6.0, z) for z in (z0, z1)]], "dark", (0, sign, 0))
                    for a, b, out in (((x0, z0), (x1, z0), (0, 0, 1)), ((x0, z1), (x1, z1), (0, 0, -1)), ((x0, z0), (x0, z1), (1, 0, 0)), ((x1, z0), (x1, z1), (-1, 0, 0))):
                        m.sheet([[(*a[:1], y, a[1]), (a[0], y - sign * 6.0, a[1])], [(b[0], y, b[1]), (b[0], y - sign * 6.0, b[1])]], "block", out)
                    continue
                m.sheet(rough([[(x, y, z) for z in (z0, z1)] for x in np.linspace(x0, x1, 2 if x1 - x0 < 6 else 4)]), "block", (0, sign, 0))
    return m


def bricks_loose(tex):
    s, r, looks, m = Shape(251), random.Random(253), usual(tex), Mesh()
    looks["block"] = Skin("#97948d", 0.93, crumbs=(0.7, 0.11), dirt=0.5, vary=0.08, film=0.22, dust=0.6)
    looks["break"] = Skin("#a19e96", 0.95, crumbs=(1.7, 0.32), dirt=0.5, vary=0.08, dust=0.4, film=0.1)
    looks["dark"] = Skin("#4a4844", 0.95, crumbs=(1.0, 0.1), dirt=0.6)
    pieces = [_block(r), _block(r), _block(r), _block(r, 22, broken=True), _block(r, 25, broken=True), _block(r), _block(r, 15, broken=True)]
    spots = [(-22, -12, 1, 14, 0), (24, 8, 2, 62, 0), (2, 20, 14, -20, 90), (-34, 24, 3, 80, 0), (40, -24, 3, 200, 180), (-4, -2, 28, 38, 12), (6, -34, 6, 130, 90)]
    starts = [moved(x, y, z) @ turned("z", a) @ turned("x", b, (0, 0, 4.7)) for x, y, z, a, b in spots]
    for p, way in zip(pieces, settle([(p.cloud(), w) for p, w in zip(pieces, starts)], friction=0.85, frames=170)):
        m.join(p, way)
    _rest(m, r, 70, (62, 48), (0.6, 6.0), "break", power=0.6)
    seen(m)
    put(s, m)
    return s, looks, (1024, 1024)


def dust_heap(tex):
    s, r, looks, m = Shape(255), random.Random(256), usual(tex), Mesh()
    looks["heap"] = Skin("#ffffff", 0.97, photo=(tex["rubble"], 75, 0.5), crumbs=(1.1, 0.10), dirt=0.35, vary=0.08, dust=0.95, film=0.62, dust_tone="#bdb5a7")
    mound(m, r, (43, 31), 11, sectors=46, rings=10, flat=1.05, lumps=0.7, rough=0.22)
    for _ in range(6):
        p = shard(r, r.uniform(7, 15), r.uniform(5, 10), step=2.6)
        x, y = r.uniform(-28, 28), r.uniform(-20, 20)
        m.join(p, moved(x, y, over(m)(x, y) - 0.6) @ turned("z", r.uniform(0, 360)) @ turned("x", r.uniform(-24, 24)))
    _rest(m, r, 80, (50, 38), (0.4, 3.2), power=0.6)
    seen(m)
    put(s, m)
    return s, looks, (1024, 1024)


# ---------------------------------------------------------------- 3. from the ceiling: z = 0 is the ceiling


def ribs_picture():
    """One rib of a corrugated pipe or a reinforcing bar, to be repeated along it."""
    path = scratch() / "ribs.png"
    x = np.linspace(0, 1, 48, endpoint=False)[None]
    y = np.linspace(0, 1, 48, endpoint=False)[:, None]
    wave = np.clip(np.cos((x + 0 * y) * 2 * math.pi) * 1.6, -1, 1)
    Image.fromarray(((wave * 0.5 + 0.5) * 255).astype(np.uint8)).save(path)
    return path


def _cable_looks(tex):
    return usual(tex, white=Skin("#c9c7c0", 0.45, dirt=0.3, film=0.16, dust=0.5), orange=Skin("#b45a20", 0.5, dirt=0.3, film=0.16, dust=0.5), blue=Skin("#2f557f", 0.45, dirt=0.3, film=0.16, dust=0.5),
                 conduit=Skin("#a3a5a5", 0.5, relief=(ribs_picture(), 0.22), picture_cm=0.8, dirt=0.4, film=0.2, dust=0.5))


def _hang(r, x, y, long, sway=9.0, bends=5):
    """Points of a cable that hangs down: stiff, so it never hangs quite straight."""
    points, dx, dy = [(x, y, 0.5)], r.gauss(0, 0.12), r.gauss(0, 0.12)
    for i in range(1, bends + 1):
        t = i / bends
        dx, dy = dx + r.gauss(0, sway / 32), dy + r.gauss(0, sway / 32)
        x, y = x + dx * long / bends, y + dy * long / bends
        points.append((x, y, -long * t + (r.uniform(0, 6) if i == bends else 0)))
    return points


def cables_hanging(tex):
    s, r, looks, m = Shape(301), random.Random(304), _cable_looks(tex), Mesh()
    for i, (long, radius, look) in enumerate(((150, 0.55, "cable"), (64, 0.55, "cable"), (118, 0.42, "white"), (86, 0.30, "blue"), (134, 0.42, "cable"), (72, 0.36, "orange"), (103, 0.30, "blue"), (94, 0.5, "black"))):
        a = i * 0.8
        cable(m, _hang(r, math.cos(a) * r.uniform(1, 7), math.sin(a) * r.uniform(1, 4), long), radius, look, r, open_end=radius > 0.32, n=5, sides=6)
    # Two that are still fixed at both ends.
    m.tube(curve([(-9, 1, 0.5), (-13, 2, -34), (-6, 3, -71), (7, 2, -76), (19, 0, -44), (23, -1, 0.5)], 5), 0.5, "cable", 6)
    m.tube(curve([(5, -3, 0.5), (3, -5, -26), (-8, -6, -47), (-21, -5, -30), (-26, -4, 0.5)], 5), 0.30, "blue", 6)
    m.tube(curve([(9, 3, 0.5), (10, 4, -20), (13, 6, -41), (11, 9, -58)], 5), 1.25, "conduit", 8, end_look="black")
    m.tube(curve([(-7, 0, -8), (-2, 3.4, -8.4), (6, 3.6, -8.2), (10, 1, -8), (6, -3.4, -8.2), (-3, -3.2, -8.4), (-7, 0, -8)], 3), 0.22, "black", 5, ends=False)
    put(s, m)
    return s, looks, (1024, 1024)


def cable_single(tex):
    """The cable of a lamp that is gone."""
    s, r, looks, m = Shape(305), random.Random(309), _cable_looks(tex), Mesh()
    cable(m, [(0, 0, 0.5), (0.6, 0.3, -24), (3, 1, -52), (3.4, 2.4, -80), (-0.5, 3.5, -101), (-5, 3, -112)], 0.42, "white", r, n=7, sides=7)
    m.tube(curve([(-2, 0.5, 0.5), (-4, 1, -9), (-3.5, 2, -19)], 5), 0.42, "cable", 6)
    put(s, m)
    return s, looks, (512, 512)


def insulation_hanging(tex):
    """A batt of glass wool that came through the ceiling and tore under its own weight."""
    s, r, looks, m = Shape(311), random.Random(313), usual(tex), Mesh()
    looks["wool"] = Skin("#c4a146", 0.97, fibres=(0.5, 5, 0.55, "x"), crumbs=(3.0, 0.4), vary=0.16, dirt=0.6, film=0.10, dust=0.25)

    def droop(front, curl):
        def way(p):
            t = np.clip(-p[:, 2] / 60, 0, 1.4)
            q = p.copy()
            q[:, 1] += front + curl * t**2 * 14 + 2.6 * noise(p * [1, 0, 1], 24, 17, 2) * t
            q[:, 0] = p[:, 0] * (1 - 0.13 * t) + 3.5 * noise(p, 30, 19, 2) * t
            q[:, 2] = np.minimum(p[:, 2] * (1 + 0.05 * noise(p * [1, 0, 0], 11, 23)), 0.8)
            return q
        return way

    m.join(wool(Mesh(), (-40, -3.4, -52), (38, 3.4, 1.5), r, "-z", cell=4.6, rag=13), droop(0, 1.0))
    m.join(wool(Mesh(), (-23, -1.8, -40), (31, 1.8, 1.5), r, "-z", cell=4.6, rag=12), droop(5.5, 1.9))
    m.join(wool(Mesh(), (-37, -1.6, -26), (-8, 1.6, 1.5), r, "-z", cell=4.6, rag=9), droop(-5.0, -0.8))
    cloud = m.cloud()
    low = cloud[cloud[:, 2] < -24]
    for _ in range(46):  # strands
        p = low[r.randrange(len(low))]
        long = r.uniform(3, 11)
        m.tube([p + (0, 0, 1.5), p + (r.uniform(-1, 1), r.uniform(-1, 1), -long * 0.5), p + (r.uniform(-3, 3), r.uniform(-2, 3), -long)], [r.uniform(0.7, 1.5), r.uniform(0.35, 0.8), 0.08], "wool", 4, ends=False)
    put(s, m)
    return s, looks, (1024, 1024)


def ceiling_grid_bent(tex):
    """Rails of a hung ceiling, 240 x 120, whose front side came down. z = 0 is where the underside of the whole ceiling was."""
    s, r, looks, m = Shape(321), random.Random(323), {**usual(tex), **_panel_looks()}, Mesh()
    looks["wirerope"] = Skin("#8f9294", 0.4, metal=1.0, dirt=0.3)

    def sink(x, y):
        t = float(smooth(np.array(y), -46, 66))
        return -62 * t * (0.52 + 0.48 * float(smooth(np.array(x), -118, 60))) + 1.4 * float(noise([[x, y, 0]], 40, 5, 2)[0]) * t

    def pull(x, y):  # what hangs down moves in under the place where it still holds
        return y - 0.22 * abs(sink(x, y)) * float(smooth(np.array(y), -40, 60))

    at = lambda x, y: np.array([x, pull(x, y), sink(x, y)])
    for y in (-60, 0, 60):
        stop = 120 if y < 60 else 96
        line = [at(x, y) for x in np.linspace(-120, stop, 13)]
        if y == 60:
            line[-1] += (4, 5, -13)
        m.sweep(bent(line, side=(0, 1, 0), twist=[0.30 * math.sin(i * 0.5) * (y + 60) / 120 for i in range(13)]), t_rail(), "rail")
    for x in (-120, -60, 0, 60, 120):
        for y0, y1 in ((-60, 0), (0, 60)):
            if (x, y0) in ((120, 0),):
                continue
            line = [at(x, y) + (0, 0, 0.1) for y in np.linspace(y0 + 1, y1 - 1, 5)]
            if (x, y0) == (0, 0):  # has lost its hold in front
                line = [p + np.array([0.16 * i * i, 0, -1.5 * i * i]) for i, p in enumerate(line)]
            m.sweep(bent(line, side=(1, 0, 0)), t_rail(), "rail")
    for x, y in ((-118, -60), (-60, -60), (0, -60), (60, -60), (118, -60), (-90, 0), (30, 0)):
        p = at(x, y) + (0, 0, 3.6)
        top = np.array([x + r.uniform(-1.5, 1.5), y + r.uniform(-1, 1), 35.0])
        m.tube([p, (p + top) / 2 + (r.uniform(-1, 1), 0, 0), top], 0.16, "wirerope", 5, ends=False)
    for x, y in ((-40, 60), (52, 60)):  # wires that broke
        p = at(x, y) + (0, 0, 3.6)
        m.tube(curve([p, p + (1, -1, 9), p + (6, -4, 15), p + (12, -4, 11)], 4), 0.16, "wirerope", 5, ends=False)
    # One panel lies in its field, one hangs by its edge, a corner is left of a third.
    whole = [(-29.7, -29.7), (29.7, -29.7), (29.7, 29.7), (-29.7, 29.7)]
    first = board(Mesh(), whole, [0] * 4, lying, r, 1.6, "tileback", "tile", "tilecore")

    def lie(cx, cy, lift=0.35):
        a, b, c = at(cx - 29, cy - 29), at(cx + 29, cy - 29), at(cx - 29, cy + 29)
        ex, ey = unit(b - a), unit(c - a)
        ez = unit(np.cross(ex, ey))
        ey = np.cross(ez, ex)
        q = np.eye(4)
        q[:3, 0], q[:3, 1], q[:3, 2], q[:3, 3] = ex, ey, ez, at(cx, cy) + ez * lift
        return q

    m.join(first, lie(-90, -30))
    second = board(Mesh(), whole, [0] * 4, lying, r, 1.6, "tileback", "tile", "tilecore")
    m.join(second, mathutils.Matrix(lie(30, -30).tolist()))
    piece, ragged = star(59.4, 59.4, (3, 5), (0.5, 2.7, 4.6), r)[1]
    m.join(board(Mesh(), piece, ragged, lying, r, 1.6, "tileback", "tile", "tilecore", peel=0.8), lie(-30, 30))
    hang = board(Mesh(), whole, [0] * 4, lying, r, 1.6, "tileback", "tile", "tilecore")
    edge = at(90, 2)
    m.join(hang, moved(90, edge[1] + 2, edge[2] + 1) @ turned("x", -74) @ turned("z", 4) @ moved(0, 29, 0))
    put(s, m)
    return s, looks, (2048, 1024)


def _duct(m, frames, wide, high, r, look="steel", dents=1.0, seed=3, inside="inner"):
    """A rectangular duct of thin sheet along frames of (origin, across, up), dented."""
    base = []
    for a, b in (((-1, -1), (1, -1)), ((1, -1), (1, 1)), ((1, 1), (-1, 1)), ((-1, 1), (-1, -1))):
        base += [np.array(a) + (np.array(b) - a) * t for t in (0, 0.25, 0.5, 0.75)]
    base = np.array(base + base[:1])
    rows, inner, outs = [], [], []
    for i, (p, x, y, squash, amount) in enumerate(frames):
        ring = base * [wide / 2, high / 2]
        flat = np.stack([ring[:, 0] + i * 0.0, ring[:, 1], np.full(len(ring), i * 14.0)], -1)
        soft = 1 - np.maximum(np.abs(base[:, 0]) >= 0.999, 0) * (np.abs(base[:, 1]) >= 0.999)
        push = (noise(flat, 26, seed, 2) - 0.25) * (2.0 * dents + amount * 9) * soft
        way = unit(base * [1 / 1, 1])
        ring = ring * [1 + (squash - 1) * -0.25, squash] + way * push[:, None] * [1, squash]
        rows.append([p + q[0] * x + q[1] * y for q in ring])
        inner.append([p + q[0] * 0.985 * x + q[1] * 0.975 * y for q in ring])
        outs.append([q[0] * x + q[1] * y for q in way])
    rows, inner, outs = np.array(rows), np.array(inner), np.array(outs)
    for k in range(4):  # the four sides, so that each finds its room on the picture
        q = slice(k * 4, k * 4 + 5)
        side = outs[:, k * 4 + 2 : k * 4 + 3]
        m.sheet(rows[:, q], look, np.repeat(side, 5, 1))
        m.sheet(inner[:, q], inside, -np.repeat(side, 5, 1))
    for end, sign in ((0, -1), (-1, 1)):
        d = rows[end].mean(0) - rows[1 if end == 0 else -2].mean(0)
        m.sheet(np.stack([rows[end], inner[end]], 1), look, d)
    return rows


def duct_fallen(tex):
    """A ventilation duct 45 x 28 whose far end came down. z = 0 is the ceiling 300 above the floor; it lies on the floor at x = 150."""
    s, r, looks, m = Shape(331), random.Random(331), usual(tex), Mesh()
    looks["steel"] = Skin("#b1b6ba", 0.36, metal=1.0, vary=0.13, smudge=0.22, dirt=0.4, film=0.10, dust=0.7, speckle=("#9da3a8", 1.6, 0.35))
    looks["inner"] = Skin("#6d7174", 0.55, metal=0.9, vary=0.1, dirt=0.5, film=0.2, dust=0.4)
    looks["gasket"] = Skin("#2b2c2e", 0.7, dirt=0.3, film=0.2)
    line = curve([(-6, 0, 1), (4, 0, -42), (26, 1, -104), (52, 3, -160), (92, 8, -222), (150, 14, -284)], 4)
    frames, n = [], len(line)
    for i, p in enumerate(line):
        d = unit(line[min(i + 1, n - 1)] - line[max(i - 1, 0)])
        side = unit(np.cross(d, [0, 0, 1.0]) + np.array([0.02, 0, 0]) * i) * -1
        up = np.cross(side, d)
        c, k = math.cos(0.02 * i), math.sin(0.02 * i)
        side, up = side * c + up * k, up * c - side * k
        kink = math.exp(-(((i - 11.5) / 1.5) ** 2))
        frames.append((p, side, up, 1 - 0.42 * kink - (0.30 if i >= n - 2 else 0), 0.45 * kink + (0.5 if i >= n - 2 else 0)))
    rows = _duct(m, frames, 45, 28, r)
    # Flanges where the pieces were joined, one of them gaping.
    for i in (0, 7, 14, n - 1):
        p, x, y, squash, _ = frames[i]
        d = np.cross(x, y)
        ring = rows[i][[0, 4, 8, 12, 0]]
        c = ring[:4].mean(0)
        for a, b in zip(ring, ring[1:]):
            out = unit((a + b) / 2 - c)
            along = unit(b - a)
            for t0, t1, look in ((-1.6, -0.2, "steel"), (-0.2, 0.2, "gasket"), (0.2, 1.6, "steel")):
                a1, b1 = a - along * 0.6, b + along * 0.6
                corner = lambda q, h, t: q + out * h + d * t
                m.sheet([[corner(a1, 0.1, t0), corner(b1, 0.1, t0)], [corner(a1, 2.6, t0), corner(b1, 2.6, t0)], [corner(a1, 2.6, t1), corner(b1, 2.6, t1)], [corner(a1, 0.1, t1), corner(b1, 0.1, t1)]], look,
                        np.array([[-d, -d], [out - d * 0.5, out - d * 0.5], [out + d * 0.5, out + d * 0.5], [d, d]]))
    # The straps that held it.
    for i, y in ((3, 1), (3, -1), (9, 1)):
        p, x, _, _, _ = frames[i]
        a = p + x * y * 23.5
        m.leaf([[a + (0, k, 0) for k in (-1.2, 0, 1.2)], [a + (-1, 0, 12) + (0, k, 0) for k in (-1.2, 0, 1.2)], [a + (-4 - 2 * y, 0, 26 if i == 3 else 19) + (0, k + 1.5, 0) for k in (-1.2, 0, 1.2)]], 0.2, "steel")
    top = np.array(m.points)
    top[:, 2] = np.clip(top[:, 2], -300, 0.5)
    m.points = top.tolist()
    put(s, m)
    return s, looks, (2048, 1024)


def pipe_broken(tex):
    """The end of a water pipe out of the ceiling, bent, its thread torn off."""
    s, r, looks, m = Shape(341), random.Random(341), usual(tex), Mesh()
    looks["pipe"] = Skin("#a4201b", 0.42, dirt=0.4, scratch=0.5, wear=0.4, wear_colour="#7c7e80", wear_metal=1.0, film=0.10, dust=0.5)
    looks["inside"] = Skin("#26221f", 0.8, dirt=0.5)
    line = curve([(0, 0, 0.5), (0, 0, -16), (1.5, 0.5, -30), (9, 2, -41), (20, 4.5, -46)], 5)
    radii = [2.9] * len(line)
    radii[-1] = 3.15
    m.tube(line, radii, "pipe", 14, ends=False)
    d = unit(line[-1] - line[-2])
    side = unit(np.cross(d, [0, 0, 1.0]))
    up = np.cross(side, d)
    a = np.linspace(0, 2 * math.pi, 15)
    way = side * np.cos(a)[:, None] + up * np.sin(a)[:, None]
    jag = np.array([0.4 + 1.6 * abs(math.sin(k * 2.3)) for k in range(14)])
    jag = np.append(jag, jag[0])[:, None]
    rim = line[-1] + way * 3.15
    lip = line[-1] + way * (3.3 + 0.3 * jag / 2) + d * jag
    m.sheet([rim, lip], "pipe", np.stack([way, way]))
    m.sheet([lip, line[-1] + way * 2.75 + d * jag * 0.9, line[-1] + way * 2.6 - d * 5], "inside", np.stack([d + way * 0, d - way, -way]))
    m.add(line[-1] + way[:-1] * 2.6 - d * 4.8, [list(range(14))], "inside", d, flat=np.stack([np.cos(a[:-1]), np.sin(a[:-1])], -1) * 2.6)
    m.tube([(0, 0, -7.0), (0, 0, -9.6)], 3.6, "steel", 14)
    for x in (-1, 1):
        m.tube([(x * 4.2, 0, 0.5), (x * 4.2, 0, -10.5)], 0.4, "steel", 6)
    m.sweep([(np.array([x, 0, -8.4]), np.array([0, 1.0, 0]), np.array([0, 0, 1.0])) for x in (-5.4, 5.4)], [(-1.2, -0.2), (1.2, -0.2), (1.2, 0.2), (-1.2, 0.2)], "steel")
    m.tube([(0, 0, 0.5), (0, 0, -0.6)], [5.2, 4.9], "white", 16)
    looks["white"] = Skin("#c9c8c2", 0.5, dirt=0.4, film=0.2)
    put(s, m)
    return s, looks, (512, 512)


def rebar_bent(tex):
    """Bars that stick out of a broken slab: they come out of its edge at y = 0 and z = 0 is the middle of the bundle."""
    s, r, looks, m = Shape(351), random.Random(353), usual(tex), Mesh()
    looks["bar"] = Skin("#5b5450", 0.62, metal=0.75, relief=(ribs_picture(), 0.16), picture_cm=1.1, vary=0.16, dirt=0.4, film=0.28, dust=0.6)
    looks["concrete"] = Skin("#a29d94", 0.95, crumbs=(1.3, 0.25), dirt=0.45, dust=0.4)
    for i in range(8):
        x = -56 + i * 16 + r.uniform(-3, 3)
        z = 4.5 if i % 2 else -5.0
        long, side, fall = r.uniform(62, 104), r.uniform(-26, 26), r.uniform(-52, 14) if i not in (2, 5) else -64
        points = [(x, -6, z), (x, 6, z), (x + side * 0.12, long * 0.36, z + fall * 0.10), (x + side * 0.45, long * 0.72, z + fall * 0.42), (x + side, long * 0.94, z + fall)]
        m.tube(curve(points, 5), 0.8, "bar", 7)
        if r.random() < 0.6:  # concrete still sits on it
            k = r.uniform(0.35, 0.8)
            line = curve(points, 5)
            p = line[int(k * (len(line) - 1))]
            for _ in range(2):
                cloud = unit(np.array([[r.gauss(0, 1) for _ in range(3)] for _ in range(10)])) * r.uniform(2.2, 4.4)
                m.lump(cloud + p + [r.uniform(-1.5, 1.5) for _ in range(3)], "concrete")
    m.tube(curve([(-58, 7, 5.4), (-20, 9, 5.8), (22, 16, 3.5), (63, 12, 5.5)], 5), 0.5, "bar", 6)
    m.tube(curve([(-60, 14, -4.2), (-10, 26, -9), (34, 21, -4)], 5), 0.5, "bar", 6)
    put(s, m)
    return s, looks, (1024, 512)


def _slab(m, r, wide, deep, thick=18.0, corners=6, bars=6, long=(18, 60)):
    """A piece of a broken floor about the origin, its smooth lower side up: flat, with sharp corners, a coarse grey break and the bars that held it."""
    turn = r.uniform(0, 6.3)
    a = [turn + (i + r.uniform(-0.28, 0.28)) * 2 * math.pi / corners for i in range(corners)]
    p = [np.array([math.cos(k) * wide / 2, math.sin(k) * deep / 2]) * r.uniform(0.8, 1.15) for k in a]
    line = torn([*p, p[0]], r, 7.0, 0.16, 1.6)[:-1]
    if signed(line) < 0:
        line = line[::-1]
    n, seed = len(line), r.randrange(999)
    d = unit(np.roll(line, -1, 0) - np.roll(line, 1, 0))
    out = np.stack([d[:, 1], -d[:, 0]], -1)
    levels = [thick, thick * 0.9, thick * 0.66, thick * 0.4, thick * 0.14, 0.0]
    slant = r.uniform(-5, 5)
    rings = []
    for k, z in enumerate(levels):
        push = 0.0 if k == 0 else 2.6 * noise(line, 15, seed + k // 2, 2) + 1.9 * noise(line, 5, seed + 20 + k, 2) + slant * (1 - z / thick) + 1.2
        rings.append(np.concatenate([line + out * (np.zeros(n) + push)[:, None], np.full((n, 1), z)], 1))
    for ring, look, up in ((rings[0], "face", 1.0), (rings[-1], "break", -1.0)):
        flat, faces = filled(ring[:, :2])
        m.add(np.concatenate([flat, np.full((len(flat), 1), ring[0, 2])], 1), faces, look, np.array([0, 0, up]), flat=flat)
    for start in range(0, n, 10):
        k = [i % n for i in range(start, min(start + 10, n) + 1)]
        m.sheet(np.stack([ring[k] for ring in rings], 1), "break", np.stack([np.concatenate([out[k], np.zeros((len(k), 1))], 1)] * len(rings), 1))
    for _ in range(bars):
        i = r.randrange(n)
        z, far = r.choice((4.0, thick - 4.5)), r.uniform(*long)
        at, way, side = np.array([*line[i], z]), np.array([*out[i], 0.0]), np.array([*d[i], 0.0]) * r.uniform(-0.5, 0.5)
        drop = np.array([0, 0, r.uniform(-0.25, 0.8)])
        m.tube(curve([at - way * 6, at + way * 3, at + way * far * 0.4 + drop * far * 0.12, at + (way + side) * far * 0.75 + drop * far * 0.4, at + (way + side * 2) * far * 0.9 + drop * far * 0.8], 4), 0.75, "bar", 6)
    return m


def _slab_looks(tex):
    looks = usual(tex)
    looks["face"] = Skin("#a3a098", 0.9, crumbs=(2.2, 0.05), dirt=0.5, vary=0.12, film=0.18, dust=0.6)
    looks["break"] = Skin("#86827a", 0.96, crumbs=(1.5, 0.42), dirt=0.6, vary=0.16, dust=0.35, film=0.12)
    looks["bar"] = Skin("#5b4a40", 0.66, metal=0.7, relief=(ribs_picture(), 0.16), picture_cm=1.1, vary=0.16, dirt=0.4, film=0.2, dust=0.4)
    return looks


def slab_piece_a(tex):
    s, r, m = Shape(361), random.Random(364), Mesh()
    _slab(m, r, 190, 130, corners=7, bars=9)
    put(s, m)
    return s, _slab_looks(tex), (1024, 1024)


def slab_piece_b(tex):
    s, r, m = Shape(362), random.Random(371), Mesh()
    _slab(m, r, 125, 92, corners=5, bars=6)
    put(s, m)
    return s, _slab_looks(tex), (1024, 1024)


def slab_chunks(tex):
    """What breaks off between them, as it comes to rest: from the size of a drawer down to gravel."""
    s, r, m = Shape(363), random.Random(377), Mesh()
    pieces = [_slab(Mesh(), r, r.uniform(24, 58), r.uniform(20, 40), corners=r.choice((4, 5)), bars=r.choice((0, 1, 2)), long=(10, 30)) for _ in range(9)]
    starts = [moved(r.uniform(-52, 52), r.uniform(-34, 34), 6 + i * 13) @ turned("z", r.uniform(0, 360)) @ turned("x", r.uniform(-50, 50)) for i in range(9)]
    for p, way in zip(pieces, settle([(p.cloud(), w) for p, w in zip(pieces, starts)], friction=0.9, frames=170)):
        m.join(p, way)
    _rest(m, r, 110, (80, 60), (0.8, 9.0), "break", power=0.6)
    seen(m)
    put(s, m)
    return s, _slab_looks(tex), (1024, 1024)


# ---------------------------------------------------------------- 4. openings


UPRIGHT = turned("x", 90)  # what was drawn on the floor stands up: its y becomes z


def _window(wide=140.0, high=170.0, colour="#3a3d40"):
    """A frame with two sashes. Returns the mesh, its looks and the two clear openings as (x0, x1, z0, z1)."""
    m = Mesh()
    looks = {"frame": Skin(colour, 0.42, grit=0.12, grit_size=0.3, dirt=0.4, film=0.10, dust=0.55, scratch=0.3), "seal": Skin("#141516", 0.75, dirt=0.2), "steel": Skin("#a9adb0", 0.35, metal=1.0, dirt=0.3, film=0.08), **_glass_looks()}
    h = wide / 2

    def bar(x0, x1, z0, z1, y0, y1, look="frame", b=0.35):
        o = [(x0 + b, y0), (x1 - b, y0), (x1, y0 + b), (x1, y1 - b), (x1 - b, y1), (x0 + b, y1), (x0, y1 - b), (x0, y0 + b)]
        if x1 - x0 < z1 - z0:
            m.sweep([(np.array([0, 0, z]), np.array([1.0, 0, 0]), np.array([0, 1.0, 0])) for z in (z0, z1)], o, look)
        else:
            o = [(z0 + b, y0), (z1 - b, y0), (z1, y0 + b), (z1, y1 - b), (z1 - b, y1), (z0 + b, y1), (z0, y1 - b), (z0, y0 + b)]
            m.sweep([(np.array([x, 0, 0]), np.array([0, 0, 1.0]), np.array([0, 1.0, 0])) for x in (x0, x1)], o, look)

    bar(-h, -h + 5, 0, high, -3.5, 2.6)
    bar(h - 5, h, 0, high, -3.5, 2.6)
    bar(-h + 5, h - 5, 0, 5, -3.5, 2.6)
    bar(-h + 5, h - 5, high - 5, high, -3.5, 2.6)
    bar(-2.6, 2.6, 5, high - 5, -3.5, 2.6)
    clear = []
    for x0, x1 in ((-h + 4, -1.6), (1.6, h - 4)):
        for a in ((x0, x0 + 5.6, 4, high - 4), (x1 - 5.6, x1, 4, high - 4), (x0 + 5.6, x1 - 5.6, 4, 9.6), (x0 + 5.6, x1 - 5.6, high - 9.6, high - 4)):
            bar(*a, -2.2, 3.5)
        inner = (x0 + 5.6, x1 - 5.6, 9.6, high - 9.6)
        for a in ((inner[0], inner[0] + 0.5, inner[2], inner[3]), (inner[1] - 0.5, inner[1], inner[2], inner[3]), (inner[0], inner[1], inner[2], inner[2] + 0.5), (inner[0], inner[1], inner[3] - 0.5, inner[3])):
            bar(*a, -1.4, 2.7, "seal", 0.1)
        clear.append(inner)
    # A handle on the right sash.
    x = 1.6 + 2.8
    m.sweep([(np.array([x, 0, z]), np.array([1.0, 0, 0]), np.array([0, 1.0, 0])) for z in (high / 2 - 3.5, high / 2 + 3.5)], [(-1.3, 3.4), (1.3, 3.4), (1.3, 4.6), (-1.3, 4.6)], "steel")
    m.tube([(x, 4.4, high / 2), (x, 6.6, high / 2), (x, 7.0, high / 2 - 1), (x, 7.0, high / 2 - 11.5)], [0.75, 0.75, 0.8, 0.65], "steel", 8)
    return m, looks, clear


def window_broken(tex):
    s, r = Shape(401), random.Random(404)
    m, looks, clear = _window()
    glass = Mesh()
    for (x0, x1, z0, z1), hit, keep in zip(clear, ((-6, 14), (4, -20)), (0.62, 0.30)):
        w, h = x1 - x0 + 1, z1 - z0 + 1
        for layer, y in ((0, -0.6), (1, 1.5)):
            for q, cell in _fracture(r, w, h, (hit[0] + layer * 5, hit[1] - layer * 9), 17 - layer * 3, (0.16, 0.36, 0.58, 0.80)):
                low = cell[:, 1].mean() < -h * 0.22
                chance = (0, 0.02, 0.10 + 0.2 * low, 0.35 * keep + 0.35 * low, 0.55 * keep + 0.42)[q] * (0.75 if layer else 1)
                if r.random() < chance:
                    way = moved((x0 + x1) / 2, y, (z0 + z1) / 2) @ UPRIGHT
                    _pane(glass, m, cell, way, 0.4)
    # Splinters on the sill of the frame.
    for _ in range(46):
        k, size = r.uniform(0, 6.3), r.uniform(0.4, 2.0)
        p = np.array([(math.cos(k + b) * size, math.sin(k + b) * size * 0.6) for b in (0, 2.1, 4.2)])
        m.lump(np.concatenate([np.c_[p, np.zeros(3)], np.c_[p * 0.9, np.full(3, 0.4)]]) + [r.uniform(-60, 60), r.uniform(-0.6, 2.4), 10.1], "bit")
    put(s, m)
    put(s, glass, "Glass", smoothly=False)
    return s, looks, (1024, 1024)


def window_cracked(tex):
    """Still whole: the left pane has a hit with its star, long cracks run through the right one."""
    s, r = Shape(411), random.Random(411)
    m, looks, clear = _window()
    looks["crack"] = Skin("#c8d6cf", 0.25, dirt=0.0, vary=0.1)
    glass = Mesh()

    def line(a, b, y, wide):
        a, b = np.array(a, float), np.array(b, float)
        d = unit(b - a)
        n = np.array([-d[1], d[0]]) * wide / 2
        for sign in (-1, 1):
            m.sheet([[(a[0] + n[0], y + sign * 0.24, a[1] + n[1]), (a[0] - n[0], y + sign * 0.24, a[1] - n[1])], [(b[0] + n[0] * 0.7, y + sign * 0.24, b[1] + n[1] * 0.7), (b[0] - n[0] * 0.7, y + sign * 0.24, b[1] - n[1] * 0.7)]], "crack", (0, sign, 0))

    for number, (x0, x1, z0, z1) in enumerate(clear):
        w, h, c = x1 - x0 + 1, z1 - z0 + 1, np.array([(x0 + x1) / 2, (z0 + z1) / 2])
        for y in (-0.6, 1.5):
            _pane(glass, m, [(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2)], moved(c[0], y - 0.0, c[1]) @ UPRIGHT @ moved(0, 0, -0.2), 0.4)
        if number == 0:
            for q, cell in _fracture(r, w, h, (5, 22), 19, (0.05, 0.13, 0.27, 0.50)):
                wide = (0.34, 0.26, 0.20, 0.15, 0.11)[q]
                line(cell[0] + c, cell[1] + c, 1.5, wide)
                if q < 4 and r.random() < (1, 0.95, 0.8, 0.5, 0)[q]:
                    line(cell[1] + c, cell[-1 if q == 0 else -2] + c, 1.5, wide * 0.8)
            for _ in range(26):
                k, size, d = r.uniform(0, 6.3), r.uniform(0.3, 0.9), r.random() * 2.6
                p = np.array([(math.cos(k + b) * size, math.sin(k + b) * size) for b in (0, 2.1, 4.2)]) + c + [5 + math.cos(k) * d, 22 + math.sin(k) * d]
                m.lump(np.concatenate([np.c_[p[:, 0], np.full(3, 1.2), p[:, 1]], np.c_[p[:, 0], np.full(3, 1.8), p[:, 1]]]), "bit")
        else:
            for a, b in (((-24, 40), (30, 58)), ((-30, -22), (-24, 40)), ((-24, 40), (-12, 76)), ((-3, 47), (6, -20)), ((6, -20), (30, -46)), ((6, -20), (-9, -78))):
                path = torn([a, b], r, 5, sway=0.05, rag=0.25)
                for p, q in zip(path, path[1:]):
                    line(p + c, q + c, 1.5, 0.15)
    put(s, m)
    put(s, glass, "Glass", smoothly=False)
    return s, looks, (1024, 1024)


def _door_looks():
    return {"door": Skin("#cdcac2", 0.42, grit=0.10, grit_size=0.5, dirt=0.35, scratch=0.6, vary=0.05, film=0.10, dust=0.6), "edge": Skin("#b39a78", 0.6, fibres=(0.12, 5, 0.01, "z"), dirt=0.3), "hdf": Skin("#6f5238", 0.92, crumbs=(0.5, 0.05), fibres=(0.2, 1.4, 0.05, "x"), dirt=0.4),
            "comb": Skin("#9a7f5c", 0.93, dirt=0.75, vary=0.1), "splinter": Skin("#b18f64", 0.8, fibres=(0.12, 3, 0.03, "z"), dirt=0.3), "steel": Skin("#b0b3b6", 0.33, metal=1.0, dirt=0.3, film=0.08, dust=0.4), "black": Look("#17181a", 0.5), "gypsum": Skin("#cfcabf", 0.95, crumbs=(1.2, 0.17), dirt=0.42)}


def _door_piece(m, outline, ragged, r, way):
    """Part of a hollow door 4 cm thick: two skins of fibre board, between them a comb of cardboard that shows where it broke."""
    o = np.asarray(outline, float)
    if signed(o) < 0:
        o, ragged = o[::-1], list(ragged)[::-1]
    piece = Mesh()
    for y0, side in ((1.65, 1), (-1.65, -1)):
        skin = lambda f, w, y0=y0, side=side: np.stack([f[:, 0], y0 + side * np.asarray(w, float), f[:, 1]], -1)
        jag = o + (noise(o, 3.2, r.randrange(999), 2) * np.asarray(ragged))[:, None] * unit(np.roll(o, -1, 0) - np.roll(o, 1, 0))[:, ::-1] * [1.1, -1.1]
        board(piece, jag, ragged, skin, r, 0.35, "door", "hdf", "hdf", peel=0.7, plain=True)
    n = len(o)
    for i in range(n):  # the solid rim where the door ends, the comb where it is torn
        a, b = o[i], o[(i + 1) % n]
        d = unit(b - a)
        out = np.array([d[1], 0, -d[0]])
        torn_here = ragged[i] > 0.5 and ragged[(i + 1) % n] > 0.5
        inset = -out * (0.0 if not torn_here else r.uniform(0.6, 2.4))
        rows = [[np.array([p[0], y, p[1]]) + inset for y in (-1.7, 0, 1.7)] for p in (a, b)]
        piece.sheet(rows, "comb" if torn_here else "edge", out)
    m.join(piece, way)


def _splinters(m, line, r, count, way, long=(4, 15), look="splinter"):
    """Slivers of wood along a break."""
    piece = Mesh()
    for _ in range(count):
        k = r.randrange(len(line) - 1)
        p = line[k] + (line[k + 1] - line[k]) * r.random()
        size, wide = r.uniform(*long), r.uniform(0.25, 0.9)
        d = unit(np.array([r.gauss(0, 0.35), r.gauss(0, 0.25), r.choice((-1, 1))]))
        side = unit(np.cross(d, [0.1, 1, 0.2])) * wide
        thin = np.cross(d, unit(side)) * r.uniform(0.12, 0.3)
        c = np.array([p[0], r.uniform(-1.6, 1.6), p[1]])
        piece.lump([c - d * size * 0.35 + side, c - d * size * 0.35 - side, c - d * size * 0.35 + thin, c - d * size * 0.35 - thin, c + d * size * 0.3 + side * 0.7, c + d * size * 0.3 - side * 0.5 + thin, c + d * size * 0.65], look)
    return m.join(piece, way)


def _door_metal(way, side_x, hinges, lever=True):
    """Handle and hinges, from the doors in props_shapes.py."""
    s = Shape(9)
    if lever:
        for side in (1, -1):
            props_shapes._lever(s, -side_x * 37.4, 103.5, side, side_x)
    for z in hinges:
        props_shapes._hinge(s, side_x * 45.4, 2.3, z)
        s.box((min(side_x * 41.5, side_x * 45), 1.9, z - 4.6), (max(side_x * 41.5, side_x * 45), 2.12, z + 4.6), "steel", 0.06)
    return Mesh().join(taken(s), way)


def door_broken(tex):
    """Leans back by 15 degrees, split across above the lock. The origin is the middle of its lower edge."""
    s, r, looks, m = Shape(421), random.Random(424), _door_looks(), Mesh()
    split = torn([(-45, 128), (-30, 121), (-16, 138), (-2, 129), (12, 151), (24, 146), (45, 163)], r, 2.6, sway=0.12, rag=0.8)
    split[0, 0], split[-1, 0] = -45, 45
    lean = turned("x", 15, (0, -2, 0))
    top = lean @ turned("x", 7.5, (0, -2, 142)) @ turned("y", -1.6, (45, 0, 160)) @ moved(0.4, 0, 1.6)
    n = len(split)
    _door_piece(m, [(45, 0), (-45, 0), *split], [0, 0, *[1.0] * n], r, lean)
    _door_piece(m, [(-45, 209), (45, 209), *split[::-1]], [0, 0, *[1.0] * n], r, top)
    _splinters(m, split, r, 34, lean)
    m.join(_door_metal(lean, 1, (20, 104)))
    m.join(_door_metal(top, 1, (), False))
    # The upper hinge was torn out of the leaf and hangs from its last screw.
    m.join(_door_metal(top @ turned("y", 38, (43, 2, 186)) @ moved(0.6, 0.8, -4), 1, (188,), False))
    raw = Mesh()
    hole = torn([(45.0, 181), (41.5, 182.5), (39.4, 186), (40.6, 191), (45.0, 194)], r, 1.6, rag=0.5)
    flat, faces = filled(np.concatenate([hole, [(45.0, 187)]]))
    raw.add(np.stack([flat[:, 0], np.full(len(flat), 2.04), flat[:, 1]], -1), faces, "splinter", (0, 1, 0), flat=flat)
    m.join(raw, top)
    crumbs(m, r, 14, lambda k: (r.uniform(-44, 44), r.uniform(-4, 6), 0.0), (0.6, 2.4), "gypsum")
    put(s, m)
    return s, looks, (1024, 1024)


def door_on_floor(tex):
    """Blown out of its frame: lies on its back, one corner on a lump of plaster, cracked where it hit."""
    s, r, looks, m = Shape(431), random.Random(431), _door_looks(), Mesh()
    looks["door"].dust, looks["door"].film = 0.72, 0.18
    whole = [(-45, 0), (45, 0), (45, 209), (-45, 209)]
    flat = turned("y", 2.4, (45, 0, 0)) @ moved(0, 0, 2.1) @ turned("x", -90) @ moved(0, 0, -104.5)
    flat = turned("z", 0) @ flat
    piece = Mesh()
    _door_piece(piece, whole, [0] * 4, r, moved())
    crack = torn([(-45, 71), (-28, 76), (-11, 66), (4, 73), (17, 64)], r, 2.4, rag=0.6)
    for a, b in zip(crack, crack[1:]):  # a wedge of raw fibre board along the crack
        d = unit(b - a)
        w = np.array([-d[1], d[0]]) * r.uniform(0.25, 1.0)
        piece.sheet([[(a[0] + w[0], 2.03, a[1] + w[1]), (a[0] - w[0], 2.03, a[1] - w[1])], [(b[0] + w[0], 2.03, b[1] + w[1]), (b[0] - w[0], 2.03, b[1] - w[1])]], "hdf", (0, 1, 0))
    m.join(piece, flat)
    _splinters(m, crack, r, 12, flat @ moved(0, 2.0, 0), (2, 6))
    m.join(_door_metal(flat, 1, (20, 104, 188)))
    low = m.cloud()[:, 2].min()
    m.points = [[x, y, z - min(low, 0)] for x, y, z in m.points]
    lump = shard(r, 17, 13, step=2.6)
    m.join(lump, moved(-37, 78, 0.2) @ turned("z", 30))
    crumbs(m, r, 46, lambda k: (r.choice((-1, 1)) * r.uniform(40, 62), r.uniform(-105, 105), 0.0), (0.6, 4.2))
    _rest(m, r, 34, (42, 100), (0.5, 2.6))
    looks.update({k: v for k, v in usual(tex).items() if k not in looks})
    seen(m)
    put(s, m)
    return s, looks, (1024, 2048)
