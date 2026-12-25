"""Turns free models of vehicles into ours: front along +x, wheels on the ground, sizes in centimetres, split into the body
and the parts Windows, Door and Lamps, with few slots. Builds on street_lib.py; build_vehicles.py says what is made of what.

In Blender's axes a vehicle looks along +x and its left side, where an American driver sits, is +y. In the layout that is y negative.

    v = Vehicle("Taxi", "baird", turn=90)
    v.drop(names=["Badge*"])
    v.fit((-245, -92), (245, 92), top=146, among=v.find(materials=["body"]))
    v.part("Windows", v.find(materials=["glass"]), glass=0.45)
    v.finish()
"""
import fnmatch
import hashlib
import math
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent)]
sys.dont_write_bytecode = True

import bpy  # first: it brings the others
import bmesh
import mathutils
import numpy
from PIL import Image

import props_lib as lib
import street_lib as st

V, Matrix = mathutils.Vector, mathutils.Matrix
FROM = "https://huggingface.co/datasets/allenai/objaverse/resolve/main/glbs/{folder}/{uid}.glb"
LAMPS = {"LampWhite": (9.0, 8.2, 6.8), "LampRed": (6.0, 0.16, 0.08), "LampAmber": (6.0, 2.0, 0.15), "LampBlue": (0.3, 1.2, 9.0), "LampRoom": (4.5, 4.2, 3.6)}


def source(spec):
    """The model as its maker gave it to the public, fetched once and compared with what we looked at."""
    path = st._kept(FROM.format(**spec), st.CACHE / "vehicles" / f"{spec['uid']}.glb")
    found = hashlib.sha256(path.read_bytes()).hexdigest()
    if spec.get("sha256") and found != spec["sha256"]:
        raise ValueError(f"{spec['title']} is not the file we know: {found}")
    return path


def carry(o, m):
    """Moves the points of a mesh and keeps the normals its maker gave it, also where the matrix mirrors or stretches."""
    mesh = o.data
    n = numpy.empty(len(mesh.loops) * 3, numpy.float32)
    mesh.corner_normals.foreach_get("vector", n)
    kept = mesh.attributes.new("kept", "FLOAT_VECTOR", "CORNER")
    kept.data.foreach_set("vector", n)
    mesh.transform(m)
    if m.determinant() < 0:
        mesh.flip_normals()  # turns the corners round, and what is stored with them
    kept = mesh.attributes["kept"]
    kept.data.foreach_get("vector", n)
    n = n.reshape(-1, 3) @ numpy.array(m.to_3x3().inverted())  # rows times the inverse are the columns of its transposed
    n /= numpy.maximum(numpy.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    mesh.attributes.remove(kept)
    mesh.normals_split_custom_set(n.tolist())


def points(o):
    p = numpy.empty(len(o.data.vertices) * 3, numpy.float32)
    o.data.vertices.foreach_get("co", p)
    return p.reshape(-1, 3)


def span(objects):
    """The box of the objects in Blender's axes, metres."""
    p = numpy.concatenate([points(o) for o in objects])
    return p.min(0), p.max(0)


def only(o, name):
    """One material for the whole object, the same one for every object that asks for this name."""
    o.data.materials.clear()
    o.data.materials.append(bpy.data.materials.get(name) or bpy.data.materials.new(name))
    o.data.polygons.foreach_set("material_index", numpy.zeros(len(o.data.polygons), numpy.int32))


def whole(o, distance=0.0005):
    """Joins the points that the file format has split along the seams of the picture."""
    b = bmesh.new()
    b.from_mesh(o.data)
    bmesh.ops.remove_doubles(b, verts=b.verts, dist=distance)
    b.to_mesh(o.data)
    b.free()


def split(o, choose, name):
    """Takes the faces out of a mesh for which `choose(centre, normal, material name)` is true and returns them as a new object, or None."""
    names = [m.name if m else "" for m in o.data.materials]
    mine = [bool(choose(p.center, p.normal, names[p.material_index] if names else "")) for p in o.data.polygons]
    if not any(mine):
        return None
    made = o.copy()
    made.data, made.name = o.data.copy(), name
    bpy.context.scene.collection.objects.link(made)
    for q, gone in ((o, True), (made, False)):
        n = numpy.empty(len(q.data.loops) * 3, numpy.float32)
        q.data.corner_normals.foreach_get("vector", n)
        kept = q.data.attributes.new("kept", "FLOAT_VECTOR", "CORNER")
        kept.data.foreach_set("vector", n)
        b = bmesh.new()
        b.from_mesh(q.data)
        b.faces.ensure_lookup_table()
        bmesh.ops.delete(b, geom=[b.faces[i] for i, m in enumerate(mine) if m == gone], context="FACES")
        b.to_mesh(q.data)
        b.free()
        n = numpy.empty(len(q.data.loops) * 3, numpy.float32)
        q.data.attributes["kept"].data.foreach_get("vector", n)
        q.data.attributes.remove(q.data.attributes["kept"])
        q.data.normals_split_custom_set(n.reshape(-1, 3).tolist())
    return made


def weld(o, distance=0.00005):
    """Joins the points that lie on each other, but every face keeps its corners' normals: the same look from a third of the file."""
    n = numpy.empty(len(o.data.loops) * 3, numpy.float32)
    o.data.corner_normals.foreach_get("vector", n)
    kept = o.data.attributes.new("kept", "FLOAT_VECTOR", "CORNER")
    kept.data.foreach_set("vector", n)
    b = bmesh.new()
    b.from_mesh(o.data)
    bmesh.ops.remove_doubles(b, verts=b.verts, dist=distance)
    b.to_mesh(o.data)
    b.free()
    n = numpy.empty(len(o.data.loops) * 3, numpy.float32)
    o.data.attributes["kept"].data.foreach_get("vector", n)
    o.data.attributes.remove(o.data.attributes["kept"])
    o.data.normals_split_custom_set(n.reshape(-1, 3).tolist())


def islands(o):
    """The number of its loose piece for each face, points at the same place counted as one."""
    p = numpy.round(points(o), 4)
    _, same = numpy.unique(p, axis=0, return_inverse=True)
    same = same.reshape(-1)
    up = list(range(same.max() + 1))

    def root(i):
        while up[i] != i:
            up[i] = up[up[i]]
            i = up[i]
        return i

    for f in o.data.polygons:
        a = root(int(same[f.vertices[0]]))
        for k in f.vertices[1:]:
            up[root(int(same[k]))] = a
    roots = [root(int(same[f.vertices[0]])) for f in o.data.polygons]
    number = {r: i for i, r in enumerate(sorted(set(roots)))}
    return numpy.array([number[r] for r in roots])


def flat(o):
    """Presses an emblem into a plain disc."""
    p = points(o)
    middle = p.mean(0)
    _, _, axes = numpy.linalg.svd(p - middle, full_matrices=False)
    n = axes[2] * numpy.sign(axes[2] @ middle)
    p = p - numpy.outer((p - middle) @ n, n)
    o.data.vertices.foreach_set("co", p.astype(numpy.float32).reshape(-1))
    o.data.update()
    o.data.normals_split_custom_set([tuple(float(x) for x in n)] * len(o.data.loops))


def solid(o, thickness):
    """A sheet becomes a closed pane, `thickness` in cm, growing inwards. Sheets that had a second one for their back lose it first."""
    whole(o)
    b = bmesh.new()
    b.from_mesh(o.data)
    b.verts.ensure_lookup_table()
    known, again = {}, []
    for f in b.faces:
        key = frozenset(v.index for v in f.verts)
        if key in known:
            again.append(f)
        known[key] = f
    bmesh.ops.delete(b, geom=again, context="FACES_ONLY")
    b.normal_update()
    way = sum((f.calc_center_median() * f.calc_area() for f in b.faces), V()) / max(sum(f.calc_area() for f in b.faces), 1e-9)
    if sum(f.normal.dot(V((way.x, way.y, 0))) * f.calc_area() for f in b.faces) < 0:  # panes look away from the middle of the car
        bmesh.ops.reverse_faces(b, faces=b.faces)
    b.to_mesh(o.data)
    b.free()
    lib.select([o])
    m = o.modifiers.new("solid", "SOLIDIFY")
    m.thickness, m.offset, m.use_even_offset, m.use_rim = thickness / 100, -1, False, True
    bpy.ops.object.modifier_apply(modifier="solid")
    lib.weigh(o)


def fewer(o, target):
    """Fewer triangles for things full of tiny ones, such as seats made for films."""
    whole(o)
    now = lib.triangles(o)
    if now > target:
        lib.select([o])
        m = o.modifiers.new("slim", "DECIMATE")
        m.ratio, m.use_collapse_triangulate = target / now, True
        bpy.ops.object.modifier_apply(modifier="slim")
    lib.weigh(o)


def slim(o, ratio):
    """Fewer triangles for a mesh that keeps its shading: every corner takes its normal along."""
    if ratio >= 1:
        return
    n = numpy.empty(len(o.data.loops) * 3, numpy.float32)
    o.data.corner_normals.foreach_get("vector", n)
    kept = o.data.attributes.new("kept", "FLOAT_VECTOR", "CORNER")
    kept.data.foreach_set("vector", n)
    b = bmesh.new()
    b.from_mesh(o.data)
    bmesh.ops.remove_doubles(b, verts=b.verts, dist=0.00005)
    b.to_mesh(o.data)
    b.free()
    lib.select([o])
    m = o.modifiers.new("slim", "DECIMATE")
    m.ratio, m.use_collapse_triangulate = ratio, True
    bpy.ops.object.modifier_apply(modifier="slim")
    n = numpy.empty(len(o.data.loops) * 3, numpy.float32)
    o.data.attributes["kept"].data.foreach_get("vector", n)
    o.data.attributes.remove(o.data.attributes["kept"])
    n = n.reshape(-1, 3)
    o.data.normals_split_custom_set((n / numpy.maximum(numpy.linalg.norm(n, axis=1, keepdims=True), 1e-9)).tolist())


class Vehicle:
    """A model by somebody else on its way to being ours."""

    def __init__(self, name, spec, turn=0, mirror=False):
        """`turn` in degrees about z brings its front to +x; `mirror` swaps left and right, for cars from the other side of the road."""
        lib.reset(2)
        self.name, self.spec, self.parts, self.rules = name, spec, {}, {}
        bpy.ops.import_scene.gltf(filepath=str(source(spec)))
        bpy.context.view_layer.update()
        new = list(bpy.data.objects)
        meshes = [o for o in new if o.type == "MESH" and o.data.polygons and not o.name.startswith("Icosphere")]
        world = {o: o.matrix_world.copy() for o in meshes}  # all of them first: meshes may be children of meshes
        way = Matrix.Rotation(math.radians(turn), 4, "Z")
        way = Matrix.Scale(-1, 4, (0, 1, 0)) @ way if mirror else way
        for o in meshes:
            if o.data.users > 1:
                o.data = o.data.copy()
        for o in meshes:
            if o.data.shape_keys:
                o.shape_key_clear()
            o.parent = None
            o.matrix_world = Matrix()
            carry(o, way @ world[o])
        for o in new:
            if o not in meshes:
                bpy.data.objects.remove(o)
        self.objects = meshes

    # ---- choosing

    def find(self, names=("*",), materials=("*",), where=None):
        """Objects by the name patterns of the source, of the object and of its materials; `where(lo, hi)` in metres narrows it down."""
        out = []
        for o in self.objects:
            if any(fnmatch.fnmatch(o.name, n) for n in names) and any(fnmatch.fnmatch(m.name if m else "", p) for m in o.data.materials for p in materials):
                if where is None or where(*span([o])):
                    out.append(o)
        return out

    def drop(self, objects):
        for o in objects:
            self.objects.remove(o)
            bpy.data.objects.remove(o)

    def cut(self, objects, choose, name):
        """Faces of some objects become objects of their own, see `split`."""
        out = [q for q in (split(o, choose, name) for o in objects) if q]
        for o in [o for o in objects if not o.data.polygons]:
            self.drop([o])
        self.objects += out
        return out

    def loose(self, objects, choose, name):
        """Whole loose pieces of some objects become objects of their own: `choose(lo, hi, faces)` in metres."""
        out = []
        for o in list(objects):
            number, p = islands(o), points(o)
            of = numpy.repeat(number, [len(f.vertices) for f in o.data.polygons])
            corner = numpy.empty(len(o.data.loops), numpy.int32)
            o.data.loops.foreach_get("vertex_index", corner)
            n = number.max() + 1
            lo, hi = numpy.full((n, 3), 1e9), numpy.full((n, 3), -1e9)
            numpy.minimum.at(lo, of, p[corner])
            numpy.maximum.at(hi, of, p[corner])
            faces = numpy.bincount(number, minlength=n)
            wanted = {i for i in range(n) if choose(lo[i], hi[i], int(faces[i]))}
            if not wanted:
                continue
            each = iter(number.tolist())
            out += self.cut([o], lambda centre, normal, material: next(each) in wanted, name)
        return out

    def within(self, lo, hi, objects=None):
        """Whole loose pieces that lie inside a box, in the layout's cm, as objects of their own."""
        a, b = (min(lo[0], hi[0]), min(-lo[1], -hi[1]), min(lo[2], hi[2])), (max(lo[0], hi[0]), max(-lo[1], -hi[1]), max(lo[2], hi[2]))
        inside = lambda p, q, n: all(p[k] * 100 >= a[k] and q[k] * 100 <= b[k] for k in range(3))
        return self.loose(objects or self.objects, inside, "piece")

    def adopt(self, shape):
        """What a props_lib.Shape has built, in the layout's cm, joins this vehicle."""
        out = [o for parts in shape.parts.values() for o in parts]
        for o in out:
            for a in list(o.data.color_attributes):
                o.data.color_attributes.remove(a)
            lib.weigh(o)
        return self.take(out)

    def band(self, objects, z0, z1, material):
        """A painted stripe between two heights, in cm: the sheet metal is cut along its edges."""
        m = bpy.data.materials.get(material) or bpy.data.materials.new(material)
        for o in objects:
            lo, hi = span([o])
            if hi[2] * 100 <= z0 or lo[2] * 100 >= z1:
                continue
            n = numpy.empty(len(o.data.loops) * 3, numpy.float32)
            o.data.corner_normals.foreach_get("vector", n)
            kept = o.data.attributes.new("kept", "FLOAT_VECTOR", "CORNER")
            kept.data.foreach_set("vector", n)
            b = bmesh.new()
            b.from_mesh(o.data)
            for z in (z0, z1):
                bmesh.ops.bisect_plane(b, geom=b.verts[:] + b.edges[:] + b.faces[:], plane_co=(0, 0, z / 100), plane_no=(0, 0, 1))
            o.data.materials.append(m)
            slot = len(o.data.materials) - 1
            for f in b.faces:
                if z0 < f.calc_center_median().z * 100 < z1 and abs(f.normal.z) < 0.8:
                    f.material_index = slot
            b.to_mesh(o.data)
            b.free()
            n = numpy.empty(len(o.data.loops) * 3, numpy.float32)
            o.data.attributes["kept"].data.foreach_get("vector", n)
            o.data.attributes.remove(o.data.attributes["kept"])
            o.data.normals_split_custom_set(n.reshape(-1, 3).tolist())

    def take(self, objects):
        """Things that we add: finished Blender objects in metres."""
        self.objects += objects
        return objects

    # ---- size and place

    def move(self, m, objects=None):
        for o in objects or self.objects:
            carry(o, m)

    def fit(self, lo, hi, top, among=None, wheels=()):
        """`among` (without mirrors and aerials) fills the box: lo and hi are (x, y) in cm, `top` its height above the ground. `wheels` are lists
        of objects that stay round. Returns the stretch of each axis."""
        ground = span(self.objects)[0][2]
        a, b = span(among or self.objects)
        k = [(hi[0] - lo[0]) / 100 / (b[0] - a[0]), (hi[1] - lo[1]) / 100 / (b[1] - a[1]), top / 100 / (b[2] - ground)]
        at = [lo[0] / 100 - a[0] * k[0], lo[1] / 100 - a[1] * k[1], -ground * k[2]]
        m = Matrix(((k[0], 0, 0, at[0]), (0, k[1], 0, at[1]), (0, 0, k[2], at[2]), (0, 0, 0, 1)))
        turning = {o for w in wheels for o in w}
        self.move(m, [o for o in self.objects if o not in turning])
        for w in wheels:  # round, as high as the car's height made them
            a, b = span(w)
            c, d = (a + b) / 2, k[2]
            to = [c[0] * k[0] + at[0], c[1] * k[1] + at[1], c[2] * k[2] + at[2]]
            self.move(Matrix(((d, 0, 0, to[0] - c[0] * d), (0, k[1], 0, to[1] - c[1] * k[1]), (0, 0, d, to[2] - c[2] * d), (0, 0, 0, 1))), w)
        rolls = []
        for w in wheels:
            a, b = span(w)
            rolls.append([round(float(x), 1) for x in ((a[0] + b[0]) * 50, (a[1] + b[1]) * -50, (b[2] - a[2]) * 50, (b[1] - a[1]) * 100)])
        print(f"{self.name}: stretched by {k[0] / k[2]:.3f} {k[1] / k[2]:.3f} against its height, wheels (x, y, radius, width) {sorted(rolls)}", flush=True)
        return k

    def slice_out(self, x0, x1, objects=None):
        """Takes a piece out of the length, in cm: what lies between disappears, what is behind moves up."""
        a, b = x0 / 100, x1 / 100
        for o in objects or self.objects:
            lo, hi = span([o])
            if lo[0] >= b:
                continue
            if hi[0] > a:
                m = bmesh.new()
                m.from_mesh(o.data)
                for x in (a, b):
                    bmesh.ops.bisect_plane(m, geom=m.verts[:] + m.edges[:] + m.faces[:], plane_co=(x, 0, 0), plane_no=(1, 0, 0))
                bmesh.ops.delete(m, geom=[f for f in m.faces if a < f.calc_center_median().x < b], context="FACES")
                m.to_mesh(o.data)
                m.free()
            p = points(o)
            p[p[:, 0] <= a + 1e-5, 0] += b - a
            o.data.vertices.foreach_set("co", p.reshape(-1))
            o.data.update()
        for o in [o for o in self.objects if not o.data.polygons]:
            self.drop([o])

    # ---- looks

    def look(self, material, slot=None, colour=None, rough=None, metal=None, tint=None, size=512, edit=None):
        """How a material of the source ends up: in one of the game's slots, as a plain colour, or with its pictures as a square of `size`
        pixels in the vehicle's one sheet, after `edit`, a function that takes the colour picture as an array and gives it back changed. Without
        a word it keeps what it has."""
        self.rules[material] = {k: v for k, v in dict(slot=slot, colour=colour, rough=rough, metal=metal, tint=tint, size=size, edit=edit).items() if v is not None}

    def part(self, name, objects, glass=0.0):
        """Objects that are a part of their own; with `glass` their sheets become panes of so many cm."""
        for o in objects:
            if o in self.objects:
                self.objects.remove(o)
            if glass:
                solid(o, glass)
        self.parts.setdefault(name, []).extend(objects)
        return objects

    def shine(self, slot, objects, choose=None, out=0.4, between=None):
        """A copy of lenses, `out` cm in front of them, that shines: it goes to the part Lamps, so a place can leave it out. `choose(centre,
        normal, colour)` narrows it down to some faces; the colour is that of the maker's picture there, 0 to 1. `between` two heights in cm
        cuts a field out of a lens with several colours."""
        made = []
        for o in objects:
            q = o.copy()
            q.data, q.name = o.data.copy(), "lamp"
            bpy.context.scene.collection.objects.link(q)
            if between:
                b = bmesh.new()
                b.from_mesh(q.data)
                for z, way in zip(between, (-1, 1)):
                    bmesh.ops.bisect_plane(b, geom=b.verts[:] + b.edges[:] + b.faces[:], plane_co=(0, 0, z / 100), plane_no=(0, 0, way), clear_outer=True)
                b.to_mesh(q.data)
                b.free()
            if choose:
                colours = self._colours(q)
                b = bmesh.new()
                b.from_mesh(q.data)
                b.faces.ensure_lookup_table()
                bmesh.ops.delete(b, geom=[f for f in b.faces if not choose(f.calc_center_median(), f.normal, colours[f.index])], context="FACES")
                b.to_mesh(q.data)
                b.free()
            if not q.data.polygons:
                bpy.data.objects.remove(q)
                continue
            whole(q)
            n = numpy.empty(len(q.data.vertices) * 3, numpy.float32)
            q.data.vertices.foreach_get("normal", n)
            q.data.vertices.foreach_set("co", (points(q) + n.reshape(-1, 3) * out / 100).reshape(-1))
            only(q, slot)
            made.append(q)
        return self.part("Lamps", made)

    def seen(self, o):
        """Red, green, blue and alpha of the maker's picture in the middle of each face, 0 to 1."""
        n = len(o.data.polygons)
        count, slot, corner = (numpy.empty(k, numpy.int32) for k in (n, n, len(o.data.loops)))
        o.data.polygons.foreach_get("loop_total", count)
        o.data.polygons.foreach_get("material_index", slot)
        out, middle = numpy.full((n, 4), 0.5, numpy.float32), numpy.zeros((n, 2))
        if o.data.uv_layers:
            uv = numpy.empty(len(corner) * 2, numpy.float32)
            o.data.uv_layers[0].data.foreach_get("uv", uv)
            of = numpy.repeat(numpy.arange(n), count)
            middle = numpy.stack([numpy.bincount(of, uv.reshape(-1, 2)[:, k], n) / count for k in (0, 1)], 1) % 1
        for i, s in enumerate(o.material_slots):
            known, mine = lib.source_textures(s.material), slot == i
            if known["color"] is None or not o.data.uv_layers:
                out[mine] = (*known["base"][:3], 1)
                continue
            image = numpy.asarray(lib.pixels(known["color"]))
            h, w = image.shape[:2]
            out[mine] = image[((1 - middle[mine, 1]) * h).astype(int).clip(0, h - 1), (middle[mine, 0] * w).astype(int).clip(0, w - 1)] / 255
        return out

    def _colours(self, o):
        """The colour of the maker's picture in the middle of each face."""
        return [tuple(float(x) for x in c) for c in self.seen(o)[:, :3]]

    def pick(self, objects, mask, name):
        """Faces become objects of their own: `mask(o)` gives a truth value for each face of an object."""
        out = []
        for o in list(objects):
            each = iter(numpy.asarray(mask(o)).tolist())
            out += self.cut([o], lambda centre, normal, material: next(each), name)
        return out

    def whole(self, name):
        """All objects as one, for sources that come in random pieces."""
        o = lib.join(self.objects, name)
        self.objects = [o]
        return o

    CELLS, PALETTE = 8, 256  # colours in a row of the palette and its size in pixels

    def _plan(self, objects):
        """Which materials bring pictures and which colours there are; then every square gets its place in the sheet."""
        self.tiles, self.colours = {}, []
        for o in objects:
            for s in o.material_slots:
                m = s.material
                rule = self.rules.get(m.name, {})
                if any(n in st.SLOTS_OF_OURS or n in LAMPS or n in self.tiles for n in (rule.get("slot"), m.name)):
                    continue
                known = lib.source_textures(m)
                if known["color"] and "colour" not in rule:
                    self.tiles[m.name] = {"known": known, "size": rule.get("size", 512), "rule": rule}
                    continue
                colour = lib.rgb(rule["colour"]) if "colour" in rule else known["base"]
                key = (tuple(round(float(c), 3) for c in colour[:3]), round(float(rule.get("rough", known["rough"])), 2), round(float(rule.get("metal", known["metal"])), 2))
                if key not in self.colours:
                    self.colours.append(key)
                m["cell"] = self.colours.index(key)
        if len(self.colours) > self.CELLS ** 2:
            raise ValueError(f"{self.name}: too many plain colours")
        if self.colours:
            self.tiles["palette"] = {"size": self.PALETTE}
        area, at = sum(t["size"] ** 2 for t in self.tiles.values()), 0
        side = 256
        while side * side < area:
            side *= 2
        self.sheet = (side, side // 2 if area * 2 <= side * side else side)
        for t in sorted(self.tiles.values(), key=lambda t: -t["size"]):  # squares of powers of two, along Morton's curve, leave no gaps
            i, x, y, bit = at // t["size"] ** 2, 0, 0, 0
            while i >> (2 * bit):
                x |= (i >> (2 * bit) & 1) << bit
                y |= (i >> (2 * bit + 1) & 1) << bit
                bit += 1
            t["at"] = (x * t["size"], y * t["size"])
            at += t["size"] ** 2

    def _dress(self, o):
        """Every face goes to one of our few slots; those of the sheet get their place in it."""
        if not o.data.uv_layers:
            o.data.uv_layers.new(name="UVMap")
        layer = o.data.uv_layers[0]
        layer.name = "UVMap"
        uv = numpy.empty(len(o.data.loops) * 2, numpy.float32)
        layer.data.foreach_get("uv", uv)
        uv = uv.reshape(-1, 2)
        start, count, which = (numpy.empty(len(o.data.polygons), numpy.int32) for _ in range(3))
        o.data.polygons.foreach_get("loop_start", start)
        o.data.polygons.foreach_get("loop_total", count)
        o.data.polygons.foreach_get("material_index", which)
        of = numpy.repeat(numpy.arange(len(start)), count)  # corners lie face by face
        width, height = self.sheet
        names = []
        for i, s in enumerate(o.material_slots):
            m = s.material
            slot = self.rules.get(m.name, {}).get("slot") or (m.name if m.name in LAMPS or m.name in st.SLOTS_OF_OURS else "Body")
            mine = which[of] == i
            if slot in LAMPS:
                self.lamps.add(slot)
            if slot == "Body" and mine.any():
                t = self.tiles.get(m.name) or self.tiles["palette"]
                if m.name in self.tiles:
                    q, f = uv[mine], of[mine]
                    low = numpy.full((len(start), 2), 1e9, numpy.float32)
                    numpy.minimum.at(low, f, q)
                    q = numpy.clip(q - numpy.floor(low[f] + 1e-4), 0, 1)  # a picture that repeats comes back into its square
                    edge = 1.5 / t["size"]
                    q = edge + q * (1 - 2 * edge)
                else:
                    q = numpy.tile([[(m["cell"] % self.CELLS + 0.5) / self.CELLS, 1 - (m["cell"] // self.CELLS + 0.5) / self.CELLS]], (int(mine.sum()), 1))
                x, y = t["at"]
                uv[mine] = numpy.stack([(x + q[:, 0] * t["size"]) / width, 1 - (y + (1 - q[:, 1]) * t["size"]) / height], 1)
            names.append(slot)
        layer.data.foreach_set("uv", uv.reshape(-1))
        for i, slot in enumerate(names):
            o.material_slots[i].link = "DATA"
            o.data.materials[i] = bpy.data.materials.get(f"slot {slot}") or bpy.data.materials.new(f"slot {slot}")

    def _draw(self, folder):
        """The sheet's three pictures."""
        width, height = self.sheet
        sheet = {"color": Image.new("RGB", (width, height), (90, 90, 90)), "orm": Image.new("RGB", (width, height), (255, 150, 0)), "normal": Image.new("RGB", (width, height), (128, 128, 255))}
        curved = False
        for name, t in self.tiles.items():
            size, at = t["size"], t["at"]
            if name == "palette":
                n = self.CELLS
                colour, orm = numpy.zeros((n, n, 3), numpy.uint8), numpy.full((n, n, 3), 255, numpy.uint8)
                for i, (c, rough, metal) in enumerate(self.colours):
                    colour[i // n, i % n] = [min(255, max(0, round(255 * (12.92 * x if x <= 0.0031308 else 1.055 * x ** (1 / 2.4) - 0.055)))) for x in c]
                    orm[i // n, i % n] = (255, round(255 * min(rough, 1)), round(255 * min(metal, 1)))
                for role, a in (("color", colour), ("orm", orm)):
                    sheet[role].paste(Image.fromarray(a).resize((size, size), Image.NEAREST), at)
                continue
            known, rule = t["known"], t["rule"]
            for role in ("color", "orm", "normal"):
                if known[role]:
                    a = numpy.asarray(lib.pixels(known[role]).convert("RGB")).copy()
                    if role == "orm" and a[..., 0].max() < 8:  # the format leaves the first channel free where the maker had no occlusion
                        a[..., 0] = 255
                    if role == "color" and "tint" in rule:
                        a = (a * numpy.array(rule["tint"])).clip(0, 255).astype(numpy.uint8)
                    if role == "color" and "edit" in rule:
                        a = rule["edit"](a)
                    curved |= role == "normal"
                    sheet[role].paste(Image.fromarray(a).resize((size, size), Image.LANCZOS), at)
                elif role == "orm":
                    sheet[role].paste((255, round(255 * min(1, rule.get("rough", known["rough"]))), round(255 * min(1, rule.get("metal", known["metal"])))), (*at, at[0] + size, at[1] + size))
        made = {}
        for role, quality in (("color", 86), ("orm", 80), ("normal", 84)):
            if role != "normal" or curved:
                made[role] = lib.save(sheet[role], folder, f"{self.name}_{role}", quality)
        return made

    def finish(self, changes, package="vehicles", lods=None, extra=None, sources=None):
        """Joins everything, writes the pictures, the .glb and the entry in Assets/manifest/street_vehicles.json."""
        folder = st.BUILT / "Street" / self.name
        for old in folder.glob("*"):
            old.unlink()
        self.parts, self.lamps = {"": self.objects, **self.parts}, set()
        self._plan([o for objects in self.parts.values() for o in objects])
        out = []
        for name, objects in self.parts.items():
            for o in objects:
                o.data.validate()  # some makers left faces lying on each other
                self._dress(o)
            o = lib.join(objects, name or self.name)
            st.tidy(o)
            weld(o)
            out.append(o)
        count = sum(lib.triangles(o) for o in out)  # a jam has hundreds of cars: from afar each is a handful
        lods = lods or [1.0, round(min(0.4, 30000 / count), 3), round(min(0.12, 2800 / count), 4)]
        files, materials = {}, {}
        if self.tiles:
            materials["Body"] = {}
            for role, path in self._draw(folder).items():
                data = path.read_bytes()
                rel = path.resolve().relative_to(st.BUILT.resolve()).as_posix()
                files[rel] = {"path": rel, "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)}
                materials["Body"][role] = rel
        for slot in sorted(self.lamps):
            materials[slot] = {"tint": [0.8, 0.8, 0.8], "roughness": 0.15, "metallic": 0.0, "glow": list(LAMPS[slot])}
        for s in {s.material.name for o in out for s in o.material_slots}:
            slot = s.removeprefix("slot ")
            if slot in bpy.data.materials:
                bpy.data.materials[slot].name = f"old {slot}"
            bpy.data.materials[s].name = slot
        credit = {"title": self.spec["title"], "author": self.spec["author"], "licence": self.spec.get("licence", "CC-BY-4.0"),
                  "source": f"https://sketchfab.com/3d-models/{self.spec['uid']}", "changes": changes}
        entry = st.write(self.name, package, out, materials, files, credit, lods, 4096, sources, extra)
        print(f"{self.name}: sheet {self.sheet}, pictures {sum(f['bytes'] for f in files.values()) / 1e6:.2f} MB", flush=True)
        return entry


# ---------------------------------------------------------------- seeing it

def clear_glass():
    """In the previews of street_lib the panes are dark mirrors. This makes them glass that one sees through, slightly green."""
    for m in bpy.data.materials:
        if m.name.endswith(":Glass") and m.use_nodes and not m.get("clear"):
            t = m.node_tree
            t.nodes.clear()
            out, mix, glossy, through, fresnel = (t.nodes.new(k) for k in ("ShaderNodeOutputMaterial", "ShaderNodeMixShader", "ShaderNodeBsdfGlossy", "ShaderNodeBsdfTransparent", "ShaderNodeFresnel"))
            glossy.inputs["Roughness"].default_value, through.inputs[0].default_value, fresnel.inputs[0].default_value = 0.02, (0.78, 0.86, 0.83, 1), 1.45
            t.links.new(fresnel.outputs[0], mix.inputs[0])
            t.links.new(through.outputs[0], mix.inputs[1])
            t.links.new(glossy.outputs[0], mix.inputs[2])
            t.links.new(mix.outputs[0], out.inputs[0])
            m["clear"] = True


def paint(entry_id, colour):
    """The preview's colour for the slot Paint of a model."""
    m = bpy.data.materials.get(f"{entry_id}:Paint")
    if m:
        b = m.node_tree.nodes["Principled BSDF"].inputs
        b["Base Color"].default_value, b["Roughness"].default_value, b["Metallic"].default_value = (*lib.rgb(colour), 1), 0.35, 0.3
        b["Coat Weight"].default_value, b["Coat Roughness"].default_value = 1.0, 0.04
