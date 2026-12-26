"""What small_shapes.py builds with: parts in groups that turn together, scans as parts of a larger thing, cloth that really
falls, boxes that really tumble, and drawn pictures. Lengths are centimetres, x to the right, y towards the viewer, z up.
"""
import contextlib
import math
import pathlib
import random

import bmesh
import bpy
import mathutils
import numpy as np
import props_lib as lib
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont
from props_lib import Look, Shape

Matrix, V = mathutils.Matrix, mathutils.Vector
PLACE = Matrix.Diagonal((0.01, -0.01, 0.01, 1))  # from our centimetres to Blender's metres
DENSE = []  # meshes with every fold, whose normals `bake` puts on the light one
FONTS = {
    "sans": "/usr/share/fonts/opentype/inter/Inter-Medium.otf", "bold": "/usr/share/fonts/opentype/inter/Inter-Bold.otf", "black": "/usr/share/fonts/opentype/inter/InterDisplay-Black.otf",
    "light": "/usr/share/fonts/opentype/inter/InterDisplay-Light.otf", "serif": "/usr/share/fonts/truetype/crosextra/Caladea-Regular.ttf", "serifbold": "/usr/share/fonts/truetype/crosextra/Caladea-Bold.ttf",
    "italic": "/usr/share/fonts/truetype/crosextra/Caladea-Italic.ttf", "round": "/usr/share/fonts/truetype/crosextra/Carlito-Bold.ttf", "book": "/usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf",
    "mono": "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
}


def font(kind, size):
    return ImageFont.truetype(FONTS[kind], max(4, round(size)))


# ---------------------------------------------------------------- shapes


class Scan(Look):
    """A look that is taken from pictures as they are, for the works of others."""

    def __init__(self, colour, normal=None, orm=None, rough=0.7, metal=0.0, tint=(1, 1, 1), weight=1.0, depth=0.3):
        super().__init__()
        self.scan, self.colour_image, self.normal_image, self.orm_image, self.rough, self.metal, self.tint = True, colour, normal, orm, rough, metal, tint
        self.weight, self.depth = weight, depth


class Kit(Shape):
    """A Shape whose parts can stand in groups, and that knows its own looks."""

    def __init__(self, seed=1):
        super().__init__(seed)
        self.looks, self.pictures, self.stack = {}, {}, [Matrix()]

    @contextlib.contextmanager
    def at(self, x=0, y=0, z=0, yaw=0, pitch=0, roll=0, scale=1.0, mirror=False):
        """Everything added inside is turned about its own origin (roll about y, pitch about x, then yaw) and moved."""
        turn = lambda degrees, axis: Matrix.Rotation(math.radians(degrees), 4, axis)
        m = Matrix.Translation((x, y, z)) @ turn(yaw, "Z") @ turn(pitch, "X") @ turn(roll, "Y") @ Matrix.Scale(scale, 4)
        if mirror:
            m = m @ Matrix.Diagonal((-1, 1, 1, 1))
        self.stack.append(self.stack[-1] @ m)
        try:
            yield self
        finally:
            self.stack.pop()

    def move(self, o):
        m = self.stack[-1]
        o.data.transform(PLACE @ m @ PLACE.inverted())
        if m.determinant() < 0:
            o.data.flip_normals()
        return o

    def add(self, bm, material, **more):
        return self.move(super().add(bm, material, **more))

    def mesh(self, points, faces, uvs, material, tint=(1, 1, 1), node="", smooth=False, outward=True):
        """Faces with their places in the picture given. `tint` is one colour or one for each face."""
        bm = bmesh.new()
        vertices = [bm.verts.new(p) for p in points]
        uv, colour = bm.loops.layers.uv.new("src"), bm.loops.layers.float_color.new("tint")
        many = isinstance(tint, list)
        for i, face in enumerate(faces):
            f = bm.faces.new([vertices[j] for j in face])
            f.smooth = smooth
            for l, at in zip(f.loops, uvs[i] if uvs else [(0.5, 0.5)] * len(face)):
                l[uv].uv, l[colour] = at, (*(tint[i] if many else tint), 0.0)
        if outward:
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        for v in bm.verts:
            v.co = lib.place(v.co)
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
        mesh = bpy.data.meshes.new("part")
        bm.to_mesh(mesh)
        bm.free()
        o = bpy.data.objects.new("part", mesh)
        bpy.context.scene.collection.objects.link(o)
        mesh.materials.append(bpy.data.materials.get(material) or bpy.data.materials.new(material))
        self.parts.setdefault(node, []).append(o)
        return self.move(o)

    def card(self, corners, material, uv=((0, 0), (1, 0), (1, 1), (0, 1)), thick=0.0, back=None, **more):
        """A sheet through four corners, given anticlockwise as its face is seen; with `thick` it has a back and edges."""
        corners = [V(c) for c in corners]
        if not thick:
            return self.mesh(corners, [(0, 1, 2, 3)], [uv], material, outward=False, **more)
        n = (corners[1] - corners[0]).cross(corners[3] - corners[0]).normalized() * thick
        behind = [c + n for c in corners]  # our axes are left-handed: the cross product points away from the face
        edge = lambda i, j: [uv[i], uv[j], uv[j], uv[i]]
        faces = [(0, 1, 2, 3), (4, 5, 6, 7)] + [(i, (i + 1) % 4, 4 + (i + 1) % 4, 4 + i) for i in range(4)]
        return self.mesh(corners + behind, faces, [list(uv), list(back or uv)] + [edge(i, (i + 1) % 4) for i in range(4)], material, **more)

    def tube(self, points, radius, material, sides=8, **more):
        """A pipe through a smooth curve between the points."""
        return self.pipe(curve(points, more.pop("steps", 5)), radius, material, sides=sides, **more)

    def scan(self, path, tris, name, size=None, pick=None, drop=None, tint=(1, 1, 1), rough=None, tilt=None, yaw=0, node="", heal=(), foot=True, normals=True, floor=None):
        """A model by somebody else as a part: slimmed, its foot at the origin of the group, `size` its longest side.
        `heal` names spots of its picture that are painted over, as (left, top, right, bottom) from 0 to 1."""
        import re

        objects = lib.load(pathlib.Path(path))
        kept = [o for o in objects if (not pick or re.search(pick, o.name)) and not (drop and re.search(drop, o.name))]
        for o in objects:
            if o not in kept:
                bpy.data.objects.remove(o)
        pieces = []
        for o in kept:
            lib.select([o])
            if len(o.data.materials) > 1:
                bpy.ops.object.mode_set(mode="EDIT")
                bpy.ops.mesh.separate(type="MATERIAL")
                bpy.ops.object.mode_set(mode="OBJECT")
            pieces += [p for p in bpy.context.selected_objects if p.type == "MESH" and p.data.polygons]
        if tilt:
            for o in pieces:
                o.data.transform(Matrix.Rotation(math.radians(tilt[1]), 4, tilt[0].upper()))
        lib.turn(pieces, -yaw)
        a, b = lib.bounds(pieces)
        k = 1.0 if size is None else size / max(float(b[i] - a[i]) for i in range(3))
        middle = [(float(a[i]) + float(b[i])) / 2 for i in range(3)]
        m = Matrix.Scale(k, 4) @ Matrix.Translation((-middle[0], -middle[1], -float(a[2]) if foot else -middle[2]))
        total, out = sum(lib.triangles(o) for o in pieces), []
        for i, o in enumerate(pieces):
            o.data.transform(PLACE @ m @ PLACE.inverted())
            material = o.data.materials[min(o.data.polygons[0].material_index, len(o.data.materials) - 1)] if o.data.materials else None
            t = lib.source_textures(material) if material else dict(color=None, normal=None, orm=None, base=(0.5, 0.5, 0.5), rough=0.6, metal=0.0)
            key = f"{name}{material.name if material else i}"
            if key not in self.looks:
                picture = t["color"]
                if picture is not None and heal:
                    picture = as_image(healed(lib.pixels(picture).convert("RGB"), heal), key)
                self.looks[key] = Scan(picture, t["normal"] if normals else None, t["orm"] if rough is None else None, t["rough"] if rough is None else rough, t["metal"] if rough is None else 0.0, t["base"] if picture is None else (1, 1, 1))
            drop_pockets(o)
            if total > tris:
                lib.slim(o, max(12, lib.triangles(o) / total * tris))
            else:
                lib.weigh(o)
            finish(o, key, tint)
            self.parts.setdefault(node, []).append(o)
            out.append(self.move(o))
        return out

    @contextlib.contextmanager
    def loose(self, into):
        """What is added inside becomes one object of its own in the list `into`, so that it can fall."""
        parts = self.parts.setdefault("", [])
        n = len(parts)
        yield self
        into.append(lib.join(parts[n:], "loose"))
        del parts[n:]

    def leaf(self, rows, material, uv=(0, 0, 1, 1), thick=0.08, back=None, node="", tint=(1, 1, 1), under=None):
        """A bent sheet through rows of points, with a back and closed edges. `uv` is the part of the picture on its face
        (left, foot, right, top), `back` that of its other side."""
        rows = [[V(p) for p in row] for row in rows]
        n, m = len(rows), len(rows[0])
        normal = lambda j, i: (rows[min(j + 1, n - 1)][i] - rows[max(j - 1, 0)][i]).cross(rows[j][min(i + 1, m - 1)] - rows[j][max(i - 1, 0)]).normalized()
        points = [p for row in rows for p in row] + [rows[j][i] - normal(j, i) * thick * (1 if normal(j, i).z >= 0 else -1) for j in range(n) for i in range(m)]
        down, across = [0.0], [0.0]  # how far along the sheet each row and column lies
        for j in range(1, n):
            down.append(down[-1] + sum((a - b).length for a, b in zip(rows[j], rows[j - 1])))
        for i in range(1, m):
            across.append(across[-1] + sum((row[i] - row[i - 1]).length for row in rows))
        place = lambda box, j, i, turned=False: (box[0] + (box[2] - box[0]) * (1 - across[i] / across[-1] if turned else across[i] / across[-1]), box[1] + (box[3] - box[1]) * down[j] / down[-1])
        faces, uvs = [], []
        for j in range(n - 1):
            for i in range(m - 1):
                ring = ((j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i))
                faces.append([a * m + b for a, b in ring])
                uvs.append([place(uv, a, b) for a, b in ring])
                faces.append([n * m + a * m + b for a, b in ring][::-1])
                uvs.append([place(back or uv, a, b, True) for a, b in ring][::-1])
        rim = [(0, i) for i in range(m)] + [(j, m - 1) for j in range(1, n)] + [(n - 1, i) for i in range(m - 2, -1, -1)] + [(j, 0) for j in range(n - 2, 0, -1)]
        for (a, b), (c, d) in zip(rim, rim[1:] + rim[:1]):
            faces.append([a * m + b, c * m + d, n * m + c * m + d, n * m + a * m + b])
            uvs.append([place(uv, a, b), place(uv, c, d), place(uv, c, d), place(uv, a, b)])
        return self.mesh(points, faces, uvs, material, tint=tint, node=node, smooth=True)

    def take(self, o, material, tint=(1, 1, 1), node=""):
        """An object that was made elsewhere, already in Blender's metres and with its picture's coordinates."""
        finish(o, material, tint)
        self.parts.setdefault(node, []).append(o)
        return self.move(o)

    def done(self, width=512, height=None):
        return self, self.looks, (width, height or width)


def finish(o, material, tint):
    """The two layers that `bake` reads, and one material."""
    while len(o.data.uv_layers) > 1:
        o.data.uv_layers.remove(o.data.uv_layers[1])
    if not o.data.uv_layers:
        o.data.uv_layers.new(name="src")
    o.data.uv_layers[0].name = "src"
    for a in list(o.data.color_attributes):
        if a.name != "tint":
            o.data.color_attributes.remove(a)
    if "tint" not in o.data.color_attributes:
        layer = o.data.color_attributes.new("tint", "FLOAT_COLOR", "CORNER")
        layer.data.foreach_set("color", np.tile(np.array((*tint, 0.0), np.float32), len(o.data.loops)))
    o.data.materials.clear()
    o.data.materials.append(bpy.data.materials.get(material) or bpy.data.materials.new(material))
    o.data.polygons.foreach_set("material_index", np.zeros(len(o.data.polygons), np.int32))


def curve(points, steps=5):
    """More points on a smooth line through the given ones (Catmull-Rom)."""
    points = [V(p) for p in points]
    ends = [points[0] * 2 - points[1]] + points + [points[-1] * 2 - points[-2]]
    out = []
    for i in range(1, len(ends) - 2):
        a, b, c, d = ends[i - 1 : i + 3]
        for k in range(steps):
            t = k / steps
            out.append(0.5 * ((2 * b) + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return out + [points[-1]]


def rounded(x0, y0, x1, y1, r, steps=4):
    """The outline of a rectangle with round corners, anticlockwise."""
    out = []
    for cx, cy, a0 in ((x1 - r, y0 + r, -90), (x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180)):
        out += [(cx + r * math.cos(math.radians(a0 + 90 * k / steps)), cy + r * math.sin(math.radians(a0 + 90 * k / steps))) for k in range(steps + 1)]
    return out


# ---------------------------------------------------------------- pictures


def healed(image, spots):
    """Paints over marks: the spot is filled from its rim, with the grain of what lies beside it."""
    a = np.asarray(image, np.float32).copy()
    h, w, _ = a.shape
    r = np.random.default_rng(3)
    for x0, y0, x1, y1 in spots:
        x0, x1, y0, y1 = max(1, int(x0 * w)), min(w - 2, int(x1 * w)), max(1, int(y0 * h)), min(h - 2, int(y1 * h))
        u, v = np.linspace(0, 1, x1 - x0)[None, :, None], np.linspace(0, 1, y1 - y0)[:, None, None]
        edge = lambda part, axis: np.mean(part, axis=axis, keepdims=True)
        blur = lambda line, n: np.stack([np.convolve(np.pad(line[:, c], n, "edge"), np.ones(2 * n + 1) / (2 * n + 1), "valid") for c in range(3)], 1)
        left, right = blur(a[y0:y1, x0 - 1], 3)[:, None], blur(a[y0:y1, x1 + 1], 3)[:, None]
        top, under = blur(a[y0 - 1, x0:x1], 3)[None], blur(a[y1 + 1, x0:x1], 3)[None]
        across, down = left * (1 - u) + right * u, top * (1 - v) + under * v
        wx, wy = 1 / (np.minimum(u, 1 - u) + 0.05), 1 / (np.minimum(v, 1 - v) + 0.05)
        fill = (across * wx + down * wy) / (wx + wy)
        a[y0:y1, x0:x1] = fill + r.normal(0, 2.2, fill.shape[:2] + (1,))
    return Image.fromarray(a.clip(0, 255).astype(np.uint8))


def as_image(picture, name="drawn"):
    """A Pillow picture as one of Blender's."""
    a = np.asarray(picture.convert("RGBA"), np.float32)[::-1] / 255
    image = bpy.data.images.new(name, picture.width, picture.height, alpha=False)
    image.pixels.foreach_set(a.ravel())
    image.pack()
    return image


def drawn(picture, rough=0.7, metal=0.0, normal=None, orm=None, **more):
    """A look from a picture we drew: `src` runs over it from 0 to 1."""
    return Scan(as_image(picture), as_image(normal, "relief") if normal else None, as_image(orm, "gloss") if orm else None, rough, metal, **more)


def weighed(look, weight):
    """`weight` 0.3 gives its faces a third of the dots for each centimetre."""
    look.weight = weight
    return look


def photo(path, kind="diff"):
    """A picture, also when only the material that it belongs to is named."""
    path = pathlib.Path(path)
    if path.suffix == ".gltf":
        path = next(p for p in sorted(path.parent.rglob("*.*")) if f"_{kind}_" in p.name and p.suffix in (".jpg", ".png"))
    return Image.open(path).convert("RGB")


def cloth(path, cm, size, dots, colour=None, strength=1.0):
    """A woven picture that covers `size` cm with `dots` for each cm: the photograph is `cm` wide, `colour` dyes it."""
    tile = photo(path)
    side = max(8, round(cm * dots))
    tile = tile.resize((side, side), Image.LANCZOS)
    if colour:
        grey = np.asarray(tile.convert("L"), np.float32)
        grey = 1 + (grey / max(grey.mean(), 1) - 1) * strength
        dye = np.array([int(colour[i : i + 2], 16) for i in (1, 3, 5)], np.float32)
        tile = Image.fromarray((grey[..., None] * dye).clip(0, 255).astype(np.uint8))
    out = Image.new("RGB", (round(size[0] * dots), round(size[1] * dots)))
    for x in range(0, out.width, side):
        for y in range(0, out.height, side):
            out.paste(tile, (x, y))
    return out


def mottled(size, colour, amount=8, grain=24, seed=1, fine=3):
    """A plain colour that is not plain: slow clouds and a little noise."""
    r = np.random.default_rng(seed)
    w, h = size
    slow = Image.fromarray((r.random((max(2, h // grain), max(2, w // grain))) * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC)
    a = (np.asarray(slow, np.float32) / 255 - 0.5) * 2 * amount + r.normal(0, fine, (h, w))
    base = np.array([int(colour[i : i + 2], 16) for i in (1, 3, 5)], np.float32)
    return Image.fromarray((base + a[..., None]).clip(0, 255).astype(np.uint8))


def shade(colour, k):
    """The same colour, darker or lighter, as a word for Pillow."""
    c = [int(colour[i : i + 2], 16) for i in (1, 3, 5)]
    return "#%02x%02x%02x" % tuple(max(0, min(255, round(v * k))) for v in c)


def bumps(grey, strength=2.0):
    """A normal picture (y up) from heights."""
    a = np.asarray(grey.convert("L"), np.float32) / 255 * strength
    dx, dy = np.gradient(a, axis=1), np.gradient(a, axis=0)
    n = np.stack([-dx, dy, np.ones_like(a) / 8], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return Image.fromarray(((n * 0.5 + 0.5) * 255 + 0.5).clip(0, 255).astype(np.uint8))


def lines_of_text(pen, box, size, colour, r, face="serif", gap=1.45, last=0.6):
    """Rows of grey strokes like small print that nobody can read, words and all."""
    x0, y0, x1, y1 = box
    y = y0
    while y + size < y1:
        x, stop = x0, x1 if r.random() > 0.14 else x0 + (x1 - x0) * r.uniform(0.3, 0.9)
        while x < stop:
            wide = size * r.choice((0.9, 1.3, 1.8, 2.4, 3.1, 3.8))
            if x + wide > x1:
                break
            pen.rectangle((x, y + size * 0.28, x + wide, y + size * 0.72), fill=colour)
            x += wide + size * 0.42
        y += size * gap


# ---------------------------------------------------------------- baking


def bake(o, looks, size, folder, name, samples=2, dirt_reach=6, quality=(88, 88, 84)):
    """Like props_lib.bake, and: scans keep the islands of their picture and their normal maps, cloth its cut, and the
    normals of the meshes in DENSE go onto the light one."""
    width, height = size
    scene = bpy.context.scene
    lib.select([o])
    mesh = o.data
    islands = [i for i, slot in enumerate(o.material_slots) if getattr(looks[slot.material.name], "scan", False)]
    atlas = mesh.uv_layers.new(name="atlas")
    mesh.uv_layers.active = atlas
    index = np.empty(len(mesh.polygons), np.int32)
    mesh.polygons.foreach_get("material_index", index)
    scanned = np.isin(index, islands)
    if not scanned.all():
        mesh.polygons.foreach_set("select", ~scanned)
        bpy.context.scene.tool_settings.mesh_select_mode = (False, False, True)
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.quads_convert_to_tris(quad_method="BEAUTY", ngon_method="BEAUTY")
        bpy.ops.uv.smart_project(angle_limit=math.radians(62), island_margin=4 / max(size), area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
        bpy.ops.object.mode_set(mode="OBJECT")
    mesh = o.data
    index = np.empty(len(mesh.polygons), np.int32)
    mesh.polygons.foreach_get("material_index", index)
    if islands:
        loops, uv = np.zeros(len(mesh.loops), bool), np.empty(len(mesh.loops) * 2, np.float32)
        for p in mesh.polygons:
            if index[p.index] in islands:
                loops[p.loop_start : p.loop_start + p.loop_total] = True
        source = np.empty(len(mesh.loops) * 2, np.float32)
        mesh.uv_layers["src"].uv.foreach_get("vector", source)
        mesh.uv_layers["atlas"].uv.foreach_get("vector", uv)
        uv = uv.reshape(-1, 2)
        uv[loops] = source.reshape(-1, 2)[loops]
        mesh.uv_layers["atlas"].uv.foreach_set("vector", uv.ravel())
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode="OBJECT")
    weights = [getattr(looks[slot.material.name], "weight", 1.0) for slot in o.material_slots]
    if min(weights) != max(weights):  # what nobody looks at gets less of the picture
        uv = np.empty(len(mesh.loops) * 2, np.float32)
        mesh.uv_layers["atlas"].uv.foreach_get("vector", uv)
        uv = uv.reshape(-1, 2)
        for p in mesh.polygons:
            uv[p.loop_start : p.loop_start + p.loop_total] *= weights[p.material_index]
        mesh.uv_layers["atlas"].uv.foreach_set("vector", uv.ravel())
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(margin=3 / max(size), rotate=True, shape_method="AABB" if len(mesh.polygons) > 3000 else "CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")
    lib.weigh(o)
    scene.cycles.samples, scene.cycles.use_denoising, scene.render.bake.margin = samples, False, 6
    half = {"color": 1, "normal": 1, "orm": 2}  # nobody sees that gloss and occlusion have half the dots
    images = {k: bpy.data.images.new(f"out_{k}", width // n, height // n, alpha=False, float_buffer=False, is_data=k != "color") for k, n in half.items()}
    raised = bool(DENSE)
    sockets = {}
    for m in {s.material for s in o.material_slots}:
        look = looks[m.name]
        if getattr(look, "scan", False):
            colour, orm, bump, normal = scan_nodes(m, look, dirt_reach)
        else:
            (colour, orm, bump), normal = lib._nodes(m, look, dirt_reach), None
        t = m.node_tree
        emit, bsdf, out, target = (t.nodes.new(k) for k in ("ShaderNodeEmission", "ShaderNodeBsdfPrincipled", "ShaderNodeOutputMaterial", "ShaderNodeTexImage"))
        for node in t.nodes:
            if node.type == "AMBIENT_OCCLUSION":
                node.samples = 5
        if normal is not None:
            raised = True
            t.links.new(normal, bsdf.inputs["Normal"])
        elif not isinstance(bump, float):
            raised = True
            b = t.nodes.new("ShaderNodeBump")
            b.inputs["Distance"].default_value, b.inputs["Strength"].default_value = 0.01, 1.0
            t.links.new(bump, b.inputs["Height"])
            t.links.new(b.outputs[0], bsdf.inputs["Normal"])
        sockets[m.name] = (m, colour, orm, emit, bsdf, out, target)
    files = {}
    for kind in ("color", "orm", "normal"):
        scene.cycles.samples = 1 if kind == "normal" else samples
        if kind == "normal" and not raised:
            files[kind] = lib.save(Image.new("RGB", (32, 32), (128, 128, 255)), folder, f"{name}_{kind}", 88)
            break
        for m, colour, orm, emit, bsdf, out, target in sockets.values():
            t = m.node_tree
            target.image = images[kind]
            t.nodes.active = target
            if kind == "normal":
                t.links.new(bsdf.outputs[0], out.inputs[0])
            else:
                x = colour if kind == "color" else orm
                if isinstance(x, tuple):
                    emit.inputs[0].default_value = (*x, 1)
                else:
                    t.links.new(x, emit.inputs[0])
                t.links.new(emit.outputs[0], out.inputs[0])
        for dense in DENSE:
            dense.hide_render = kind != "normal"
        if kind == "normal" and DENSE:
            lib.select(DENSE + [o])
            bpy.context.view_layer.objects.active = o
            bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT", margin=6, use_clear=True, use_selected_to_active=True, cage_extrusion=0.006, max_ray_distance=0.02)
        elif kind == "normal":
            bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT", margin=6, use_clear=True)
        else:
            bpy.ops.object.bake(type="EMIT", margin=6, use_clear=True)
        w, h = images[kind].size
        a = np.empty(w * h * 4, np.float32)
        images[kind].pixels.foreach_get(a)
        a = (a.reshape(h, w, 4)[::-1, :, :3] * 255 + 0.5).clip(0, 255).astype(np.uint8)
        if kind == "normal":  # where no ray met the dense mesh there is nothing: flat is right
            a[a.sum(-1) < 90] = (128, 128, 255)
        files[kind] = lib.save(Image.fromarray(a), folder, f"{name}_{kind}", quality[("color", "normal", "orm").index(kind)])
    for dense in DENSE:
        bpy.data.objects.remove(dense)
    DENSE.clear()
    lib.select([o])
    o.data.uv_layers.remove(o.data.uv_layers["src"])
    lib.one_material(o, name)
    for a in list(o.data.color_attributes):
        o.data.color_attributes.remove(a)
    return files


lib.bake = bake  # decor.py calls props_lib.bake; every model is built in a process of its own, so nobody else sees this


def scan_nodes(material, look, dirt_reach):
    """Colour, (occlusion, roughness, metal), no height and the normal of a look made of pictures."""
    material.use_nodes = True
    t = material.node_tree
    t.nodes.clear()
    new, link = t.nodes.new, t.links.new
    uv = new("ShaderNodeUVMap")
    uv.uv_map = "src"
    tint = new("ShaderNodeAttribute")
    tint.attribute_name = "tint"

    def picture(image, colour):
        node = new("ShaderNodeTexImage")
        node.image = image
        node.image.colorspace_settings.name = "sRGB" if colour else "Non-Color"
        link(uv.outputs[0], node.inputs[0])
        return node.outputs[0]

    mix = new("ShaderNodeMix")
    mix.data_type, mix.blend_type = "RGBA", "MULTIPLY"
    mix.inputs[0].default_value = 1.0
    if look.colour_image is not None:
        link(picture(look.colour_image, True), mix.inputs[6])
    else:
        mix.inputs[6].default_value = (*look.tint, 1)
    link(tint.outputs["Color"], mix.inputs[7])
    ao = new("ShaderNodeAmbientOcclusion")
    ao.samples = 8
    ao.inputs["Distance"].default_value = dirt_reach / 100
    fold = new("ShaderNodeMix")  # folds and gaps are darker, also where the game's own light is too coarse to see them
    fold.data_type, fold.blend_type = "RGBA", "MULTIPLY"
    fold.inputs[0].default_value = look.depth
    link(mix.outputs[2], fold.inputs[6])
    link(ao.outputs["AO"], fold.inputs[7])
    orm = new("ShaderNodeCombineColor")
    link(ao.outputs["AO"], orm.inputs[0])
    if look.orm_image is not None:
        split = new("ShaderNodeSeparateColor")
        link(picture(look.orm_image, False), split.inputs[0])
        link(split.outputs[1], orm.inputs[1])
        link(split.outputs[2], orm.inputs[2])
    else:
        orm.inputs[1].default_value, orm.inputs[2].default_value = look.rough, look.metal
    normal = None
    if look.normal_image is not None:
        node = new("ShaderNodeNormalMap")
        node.uv_map = "src"
        link(picture(look.normal_image, False), node.inputs["Color"])
        normal = node.outputs[0]
    return fold.outputs[2], orm.outputs[0], 0.0, normal


# ---------------------------------------------------------------- cloth


def panel(outline, step, inside=()):
    """Points and triangles that fill an outline evenly. The first points are those of the rim."""
    rim = []
    for a, b in zip(outline, outline[1:] + outline[:1]):
        n = max(1, round(math.dist(a, b) / step))
        rim += [(a[0] + (b[0] - a[0]) * k / n, a[1] + (b[1] - a[1]) * k / n) for k in range(n)]

    def within(x, y, gap):
        odd, near = False, 1e9
        for (x0, y0), (x1, y1) in zip(rim, rim[1:] + rim[:1]):
            if (y0 > y) != (y1 > y) and x < (x1 - x0) * (y - y0) / (y1 - y0) + x0:
                odd = not odd
            near = min(near, math.hypot(x - x0, y - y0))
        return odd and near > gap

    xs, ys = [p[0] for p in rim], [p[1] for p in rim]
    points, row, y = list(rim), 0, min(ys) + step / 2
    while y < max(ys):
        x = min(xs) + step * (0.25 if row % 2 else 0.75)
        while x < max(xs):
            if within(x, y, step * 0.6):
                points.append((x, y))
            x += step
        y += step * 0.866
        row += 1
    edges = [(i, (i + 1) % len(rim)) for i in range(len(rim))]
    found, _, faces, *_ = mathutils.geometry.delaunay_2d_cdt([V(p) for p in points], edges, [], 1, 1e-4)
    return [(p.x, p.y) for p in found], [tuple(f) for f in faces], len(rim)


def garment(outline, step=2.0, gap=0.5, puff=0.0, single=False):
    """A flat piece of clothing in the plane y = 0, its front towards +y: two layers sewn together at the rim, or one.
    `src` shows the front in the left half of its picture and the back, as seen from behind, in the right half."""
    points, faces, rim = panel(outline, step)
    if not single:  # a corner between three points of the rim would be the same triangle in front and behind
        faces = [f for f in faces if any(i >= rim for i in f)]
    xs, ys = [p[0] for p in points], [p[1] for p in points]
    x0, x1, z0, z1 = min(xs), max(xs), min(ys), max(ys)
    where = lambda p, back: ((0.5 + (x1 - p[0]) / (x1 - x0) / 2) if back else (p[0] - x0) / (x1 - x0) / 2, (p[1] - z0) / (z1 - z0))
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("src")

    def layer(side, shared):
        out = []
        for i, (x, z) in enumerate(points):
            if i < rim and shared:
                out.append(shared[i])
                continue
            far = min(math.dist((x, z), points[j]) for j in range(rim)) if puff and i >= rim else 0
            out.append(bm.verts.new((x, side * (gap / 2 + puff * min(1, far / 12) ** 0.6) if i >= rim or single else 0, z)))
        return out

    front = layer(1, None)
    layers = [(front, False)] if single else [(front, False), (layer(-1, front), True)]
    for vertices, back in layers:
        for f in faces:
            face = bm.faces.new([vertices[i] for i in (f if back else f[::-1])])
            face.smooth = True
            for l, i in zip(face.loops, f if back else f[::-1]):
                l[uv].uv = where(points[i], back) if not single else ((points[i][0] - x0) / (x1 - x0), (points[i][1] - z0) / (z1 - z0))
    mesh = bpy.data.meshes.new("cloth")
    bmesh.ops.transform(bm, matrix=PLACE, verts=bm.verts)
    bmesh.ops.reverse_faces(bm, faces=bm.faces)
    if not single:
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    bm.to_mesh(mesh)
    bm.free()
    o = bpy.data.objects.new("cloth", mesh)
    bpy.context.scene.collection.objects.link(o)
    return o


def shift(o, x=0, y=0, z=0, yaw=0, pitch=0, roll=0, crumple=0.0, seed=1, scale=9.0):
    """Moves a mesh in our centimetres; `crumple` pushes its points about, so that it does not fall like a board."""
    turn = lambda degrees, axis: Matrix.Rotation(math.radians(degrees), 4, axis)
    if crumple:
        away = V((seed * 7.1, seed * 3.3, seed * 1.7))
        for v in o.data.vertices:
            v.co += mathutils.noise.noise_vector(v.co * (100 / scale) + away) * crumple / 100
    o.data.transform(PLACE @ Matrix.Translation((x, y, z)) @ turn(yaw, "Z") @ turn(pitch, "X") @ turn(roll, "Y") @ PLACE.inverted())
    return o


STUFFS = {  # mass of a point in kg, resistance to stretch, to bending, damping of the bend
    "cotton": (0.12, 15, 1.0, 0.5), "jersey": (0.15, 8, 0.7, 0.5), "denim": (0.35, 40, 3.5, 1.0), "wool": (0.4, 25, 2.6, 1.0), "leather": (0.5, 60, 8.0, 2.0), "terry": (0.3, 12, 1.0, 1.0), "down": (0.2, 20, 5.0, 2.0),
}


def fall(cloths, frames=70, stuff="cotton", floor=True, walls=(), solids=(), pins=None, pressure=0.0, quality=6, apart=0.4, wind=0.0, keep=False, limp=1.0, air=1.5):
    """Lets cloths fall one after the other, each onto those before it. `walls` are boxes, `solids` other objects. With `limp` below 1
    a cloth bends more easily: worn clothes do not stand up by themselves."""
    scene = bpy.context.scene
    scene.render.fps = 25
    still = list(solids)
    if floor:
        still.append(block((-300, -300, -20), (300, 300, 0)))
    still += [block(*w) for w in walls]
    for o in still:
        blocks(o)
    for i, o in enumerate(cloths):
        kind = stuff[i] if isinstance(stuff, (list, tuple)) else stuff
        mass, stretch, bend, damp = STUFFS[kind]
        m = o.modifiers.new("cloth", "CLOTH")
        c, hit = m.settings, m.collision_settings
        c.quality, c.mass, c.air_damping = quality, mass, air
        c.tension_stiffness = c.compression_stiffness = stretch
        c.shear_stiffness, c.bending_stiffness, c.bending_damping = stretch * 0.6, bend * limp, damp * limp
        c.tension_damping = c.compression_damping = 8
        if pressure:
            c.use_pressure, c.uniform_pressure_force = True, pressure
        if pins and pins[i]:
            group = o.vertex_groups.new(name="pin")
            group.add([v.index for v in o.data.vertices if pins[i](v.co.x * 100, -v.co.y * 100, v.co.z * 100)], 1.0, "REPLACE")
            c.vertex_group_mass = "pin"
        hit.collision_quality, hit.use_collision, hit.distance_min = 3, True, apart / 100 * 0.8
        hit.use_self_collision, hit.self_distance_min, hit.self_friction = True, apart / 100, 8
        hit.friction = 18
        n = frames[i] if isinstance(frames, (list, tuple)) else frames
        m.point_cache.frame_start, m.point_cache.frame_end = 1, n
        scene.frame_start, scene.frame_end = 1, n
        for f in range(1, n + 1):
            scene.frame_set(f)
        fixed = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        o.modifiers.clear()
        o.data = fixed
        scene.frame_set(1)
        blocks(o, 0.3)
    for o in cloths:
        o.modifiers.clear()
    for o in still:
        if not (keep and o in solids):
            bpy.data.objects.remove(o)
    return cloths


def blocks(o, thick=0.25):
    if "hit" in o.modifiers:
        return
    o.modifiers.new("hit", "COLLISION")
    o.collision.thickness_outer, o.collision.thickness_inner = thick / 100, 0.02
    o.collision.cloth_friction = 18
    o.collision.damping = 0.6


def block(lo, hi):
    mesh = bpy.data.meshes.new("block")
    corners = [lib.place([(lo, hi)[i >> k & 1][k] for k in range(3)]) for i in range(8)]
    mesh.from_pydata(corners, [], [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)])
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    o = bpy.data.objects.new("block", mesh)
    bpy.context.scene.collection.objects.link(o)
    return o


def drop_pockets(o):
    """Takes closed hollows out of a scan, such as the one between a sole and its lining: shells that face inwards, which nobody can see."""
    mesh = bmesh.new()
    mesh.from_mesh(o.data)
    number = mesh.faces.layers.int.new("number")
    for index, face in enumerate(mesh.faces):
        face[number] = index
    bmesh.ops.remove_doubles(mesh, verts=mesh.verts, dist=1e-6)  # the seams of the picture are no gaps
    seen, gone, total = set(), set(), len(mesh.faces)
    for first in mesh.faces:
        if first in seen:
            continue
        shell, todo, shut = [], [first], True
        seen.add(first)
        while todo:
            face = todo.pop()
            shell.append(face)
            for edge in face.edges:
                shut = shut and len(edge.link_faces) == 2
                for other in edge.link_faces:
                    if other not in seen:
                        seen.add(other)
                        todo.append(other)
        corners = ((face.verts[0].co, face.verts[i].co, face.verts[i + 1].co) for face in shell for i in range(1, len(face.verts) - 1))
        if shut and sum(a.dot(b.cross(c)) for a, b, c in corners) < 0:
            gone.update(face[number] for face in shell)
    mesh.free()
    if gone and len(gone) < total:
        mesh = bmesh.new()
        mesh.from_mesh(o.data)
        bmesh.ops.delete(mesh, geom=[face for index, face in enumerate(mesh.faces) if index in gone], context="FACES")
        mesh.to_mesh(o.data)
        mesh.free()


def lighten(o, tris, thick=0.0, relax=0, fine=1):
    """A light copy of a cloth; the dense one stays for its normals. `thick` gives a single sheet a back."""
    if thick:
        m = o.modifiers.new("thick", "SOLIDIFY")
        m.thickness, m.offset, m.use_even_offset = thick / 100, 0.0, False
    if fine:
        m = o.modifiers.new("fine", "SUBSURF")
        m.levels = m.render_levels = fine
    dense = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    o.modifiers.clear()
    o.data = dense
    light = o.copy()
    light.data = dense.copy()
    bpy.context.scene.collection.objects.link(light)
    lib.select([light])
    now = lib.triangles(light)
    if now > tris:
        m = light.modifiers.new("slim", "DECIMATE")
        m.ratio, m.use_collapse_triangulate = tris / now, True
        bpy.ops.object.modifier_apply(modifier="slim")
    for mesh in (light.data, dense):
        mesh.polygons.foreach_set("use_smooth", np.ones(len(mesh.polygons), bool))
    o.data.materials.clear()
    DENSE.append(o)
    return light


# ---------------------------------------------------------------- things that fall in a heap


def tumble(objects, frames=90, walls=(), friction=0.6, bounce=0.1, hull="CONVEX_HULL", keep=(), start=None):
    """Lets loose parts drop onto the floor and onto each other, and leaves them where they come to rest."""
    scene = bpy.context.scene
    if not scene.rigidbody_world:
        bpy.ops.rigidbody.world_add()
    world = scene.rigidbody_world
    world.substeps_per_frame, world.solver_iterations = 12, 20
    still = [block((-300, -300, -20), (300, 300, 0))] + [block(*w) for w in walls] + list(keep)
    for o in objects:  # turn about the middle of each
        middle = sum((V(c) for c in o.bound_box), V()) / 8
        o.data.transform(Matrix.Translation(-middle))
        o.matrix_world = Matrix.Translation(middle)
    for o in still + objects:
        lib.select([o])
        bpy.ops.rigidbody.object_add()
        body = o.rigid_body
        body.type = "ACTIVE" if o in objects else "PASSIVE"
        body.collision_shape = hull if o in objects else "MESH"  # a "BOX" would lie about the object's origin
        body.friction, body.restitution, body.use_margin, body.collision_margin = friction, bounce, True, 0.0004
        body.mass = 0.3
        if start and o in objects:
            start(o)
    world.point_cache.frame_start, world.point_cache.frame_end = 1, frames
    scene.frame_start, scene.frame_end = 1, frames
    for f in range(1, frames + 1):
        scene.frame_set(f)
    places = [o.evaluated_get(bpy.context.evaluated_depsgraph_get()).matrix_world.copy() for o in objects]
    for o in still + objects:
        lib.select([o])
        bpy.ops.rigidbody.object_remove()
    for o, m in zip(objects, places):
        o.matrix_world = Matrix()
        o.data.transform(m)
    for o in still:
        if o not in keep:
            bpy.data.objects.remove(o)
    scene.frame_set(1)
    return objects
