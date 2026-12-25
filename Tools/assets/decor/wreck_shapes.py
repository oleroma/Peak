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


def settle(bodies, grounds=(), frames=140, gravity=4.0, friction=0.75, floor=True, walls=()):
    """Lets things fall and come to rest. `bodies` are (points, matrix), `grounds` are meshes that stay where they are.
    Returns a matrix for each body. The more it falls slowly, the less thin boards slip through each other."""
    scene = bpy.context.scene
    before = set(bpy.data.objects)
    bpy.ops.rigidbody.world_add()
    world = scene.rigidbody_world
    world.point_cache.frame_end = frames + 5
    world.substeps_per_frame, world.solver_iterations = 14, 24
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
            b.linear_damping, b.angular_damping = 0.12, 0.35
            size = np.ptp(np.asarray(points), axis=0)
            b.mass = max(0.05, float(np.prod(np.maximum(size, 1.0))) / 4000)
        return o

    if floor:
        c = np.array([[x, y, z] for x in (-900, 900) for y in (-900, 900) for z in (-60, 0)], float)
        body(c, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], "PASSIVE", "BOX")
    for lo, hi in walls:
        c = np.array([[(lo, hi)[i >> k & 1][k] for k in range(3)] for i in range(8)], float)
        body(c, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], "PASSIVE", "CONVEX_HULL")
    for g in grounds:
        body(g.points, g.faces, "PASSIVE", "MESH")
    falling = []
    for points, matrix in bodies:
        points = np.asarray(points, float)
        middle = points.mean(0)  # a body turns about its middle
        falling.append((body(points - middle, [], "ACTIVE", "CONVEX_HULL", matrix @ moved(*middle)), middle))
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
    for node in material.node_tree.nodes:
        if node.type == "AMBIENT_OCCLUSION":
            node.samples = 14  # one look at each point of the picture is enough then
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
        if kind == "orm":  # few rays: what is between them must not show as grain
            a[..., 0] = np.asarray(Image.fromarray(a[..., 0]).filter(ImageFilter.GaussianBlur(1.3)))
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


def board(m, outline, ragged, to, r, thick=1.25, front="paint", back="paper", core="gypsum", src=None, back_src=None, bend=0, peel=1.6, crumble=1.0, tint=(1, 1, 1)):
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
        out = np.stack([out + lift * 1.2, out + lift, out, out - lift, out - lift * 1.2], 1)
        m.sheet(rows, core, out)
    return m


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
