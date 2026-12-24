"""Tools for build_props.py: building shapes from beveled parts, baking their materials into one set of textures, and
bringing models made by others to our size, axes and triangle counts. Runs in Blender's Python (bpy 4.2 or later).

Shapes are described in the coordinates of CityLayout.h: centimetres, z up, y towards whoever uses the thing. Blender's y
points the other way, `place` turns one into the other.
"""
import math
import pathlib
import random
import tempfile

import bmesh
import bpy
import mathutils
import numpy
from PIL import Image

V = mathutils.Vector


def place(p):
    return V((p[0] / 100, -p[1] / 100, p[2] / 100))


def rgb(code):
    """'#a0b0c0' as the linear colour that Blender works in."""
    c = [int(code[i : i + 2], 16) / 255 for i in (1, 3, 5)]
    return tuple(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c)


def reset(threads=2):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.render.engine = "CYCLES"
    s.cycles.device = "CPU"
    s.render.threads_mode, s.render.threads = "FIXED", threads
    return s


def select(objects):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]


def join(objects, name):
    select(objects)
    if len(objects) > 1:
        bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active
    o.name = o.data.name = name
    return o


def triangles(o):
    o.data.calc_loop_triangles()
    return len(o.data.loop_triangles)


# ---------------------------------------------------------------- shapes


class Shape:
    """Collects parts. Each part has a material from `Materials`, a tint and a grain direction, and goes to a node:
    the body (""), or "Glow", "Glass", "Tail"."""

    def __init__(self, seed=1):
        self.parts, self.random = {}, random.Random(seed)

    def add(self, bm, material, tint=(1, 1, 1), grain="z", node="", edges=(), fit=None, smooth=True, turn=None):
        if turn:
            bmesh.ops.transform(bm, matrix=turn, verts=bm.verts)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        uv, colour = bm.loops.layers.uv.new("src"), bm.loops.layers.float_color.new("tint")
        shift = (self.random.random() * 300, self.random.random() * 300)
        along = "xyz".index(grain)
        for f in bm.faces:
            f.smooth = smooth
            n = [abs(x) for x in f.normal]
            flat = n.index(max(n))
            across = [a for a in range(3) if a != flat]
            v_axis = along if along != flat else across[1]
            u_axis = [a for a in across if a != v_axis][0]
            for l in f.loops:
                p = l.vert.co
                if fit:  # the picture fills this box once: (u axis, u0, u1, v axis, v0, v1)
                    l[uv].uv = ((p[fit[0]] - fit[1]) / (fit[2] - fit[1]), (p[fit[3]] - fit[4]) / (fit[5] - fit[4]))
                else:
                    l[uv].uv = (p[u_axis] + shift[0], p[v_axis] + shift[1])
                l[colour] = (*tint, 1.0 if f in edges else 0.0)
        for v in bm.verts:
            v.co = place(v.co)
        bmesh.ops.reverse_faces(bm, faces=bm.faces)  # the turned y axis mirrors everything
        mesh = bpy.data.meshes.new("part")
        bm.to_mesh(mesh)
        bm.free()
        o = bpy.data.objects.new("part", mesh)
        bpy.context.scene.collection.objects.link(o)
        mesh.materials.append(bpy.data.materials.get(material) or bpy.data.materials.new(material))
        self.parts.setdefault(node, []).append(o)
        return o

    def _bevel(self, bm, bevel, segments, edges=None):
        """The new faces along the edges are remembered: that is where paint wears off."""
        if not bevel:
            return set()
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)  # without normals no edge counts as sharp
        sharp = edges if edges is not None else [e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle(0) > 0.6]
        made = bmesh.ops.bevel(bm, geom=sharp, offset=bevel, segments=segments, profile=0.5, affect="EDGES", clamp_overlap=True)
        return set(made["faces"])

    def box(self, lo, hi, material, bevel=0.25, segments=1, turn=None, taper=None, skip="", **more):
        """`turn` is (axis, degrees, pivot), `taper` scales the top, `skip` leaves out faces nobody sees: "-x+z"."""
        bm = bmesh.new()
        corner = lambda i: V([(lo, hi)[i >> a & 1][a] for a in range(3)])
        vs = [bm.verts.new(corner(i)) for i in range(8)]
        if taper:
            c = V([(a + b) / 2 for a, b in zip(lo, hi)])
            for i in range(4, 8):
                vs[i].co.x, vs[i].co.y = c.x + (vs[i].co.x - c.x) * taper[0], c.y + (vs[i].co.y - c.y) * taper[1]
        for f in ((0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)):
            bm.faces.new([vs[i] for i in f])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        gone = [f for f in bm.faces if any(f.normal["xyz".index(skip[i + 1])] * (1 if skip[i] == "+" else -1) > 0.9 for i in range(0, len(skip), 2))]
        bmesh.ops.delete(bm, geom=gone, context="FACES")
        size = min(b - a for a, b in zip(lo, hi))
        edges = self._bevel(bm, min(bevel, size * 0.3), segments)
        return self.add(bm, material, edges=edges, turn=around(turn), **more)

    def lathe(self, centre, profile, material, sides=24, axis="z", bevel=0, **more):
        """`profile` is a list of (radius, height); radius 0 closes the end."""
        bm = bmesh.new()
        rings = []
        for r, h in profile:
            if r <= 0:
                rings.append([bm.verts.new((0, 0, h))])
            else:
                rings.append([bm.verts.new((r * math.cos(2 * math.pi * i / sides), r * math.sin(2 * math.pi * i / sides), h)) for i in range(sides)])
        for a, b in zip(rings, rings[1:]):
            for i in range(sides):
                j = (i + 1) % sides
                ring = [a[i % len(a)], a[j % len(a)], b[j % len(b)], b[i % len(b)]]
                ring = list(dict.fromkeys(ring))
                if len(ring) > 2:
                    bm.faces.new(ring)
        turn = {"z": mathutils.Matrix(), "x": mathutils.Matrix.Rotation(math.pi / 2, 4, "Y"), "y": mathutils.Matrix.Rotation(-math.pi / 2, 4, "X")}[axis]
        bmesh.ops.transform(bm, matrix=mathutils.Matrix.Translation(centre) @ turn, verts=bm.verts)
        edges = self._bevel(bm, bevel, 1)
        return self.add(bm, material, edges=edges, **more)

    def rod(self, a, b, radius, material, sides=12, bevel=0.12, **more):
        """A round bar from a to b with closed ends."""
        a, b = V(a), V(b)
        long = (b - a).length
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=sides, radius1=radius, radius2=radius, depth=long)
        m = mathutils.Matrix.Translation((a + b) / 2) @ (b - a).to_track_quat("Z", "Y").to_matrix().to_4x4()
        bmesh.ops.transform(bm, matrix=m, verts=bm.verts)
        edges = self._bevel(bm, bevel, 1, [e for e in bm.edges if e.calc_face_angle(0) > 1.2]) if bevel else set()
        return self.add(bm, material, edges=edges, **more)

    def pipe(self, points, radius, material, sides=10, **more):
        """A bent tube through the points."""
        points = [V(p) for p in points]
        radii = radius if isinstance(radius, (list, tuple)) else [radius] * len(points)
        bm = bmesh.new()
        rings, up = [], None
        for i, p in enumerate(points):
            d = (points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]).normalized()
            if up is None:
                up = d.orthogonal().normalized()
            up = (up - d * up.dot(d)).normalized()
            side = d.cross(up)
            rings.append([bm.verts.new(p + (up * math.cos(2 * math.pi * k / sides) + side * math.sin(2 * math.pi * k / sides)) * radii[i]) for k in range(sides)])
        for a, b in zip(rings, rings[1:]):
            for i in range(sides):
                bm.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i]))
        bm.faces.new(rings[0])
        bm.faces.new(rings[-1])
        return self.add(bm, material, **more)

    def profile(self, outline, lo, hi, material, axis="z", bevel=0.2, segments=1, **more):
        """Pushes a flat outline, given across `axis`, from lo to hi."""
        bm = bmesh.new()
        a = "xyz".index(axis)

        def at(p, h):
            q = list(p)
            q.insert(a, h)
            return q

        rows = [[bm.verts.new(at(p, h)) for p in outline] for h in (lo, hi)]
        n = len(outline)
        for i in range(n):
            bm.faces.new((rows[0][i], rows[0][(i + 1) % n], rows[1][(i + 1) % n], rows[1][i]))
        for row in rows:
            bm.faces.new(row)
        edges = self._bevel(bm, bevel, segments)
        return self.add(bm, material, edges=edges, grain=more.pop("grain", axis), **more)

    def grid(self, points, material, **more):
        """A sheet through rows of points, for cloth."""
        bm = bmesh.new()
        rows = [[bm.verts.new(p) for p in row] for row in points]
        for a, b in zip(rows, rows[1:]):
            for i in range(len(a) - 1):
                bm.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
        return self.add(bm, material, **more)


def around(turn):
    if not turn:
        return None
    axis, degrees, pivot = turn
    p = mathutils.Matrix.Translation(pivot)
    return p @ mathutils.Matrix.Rotation(math.radians(degrees), 4, axis.upper()) @ p.inverted()


# ---------------------------------------------------------------- materials


class Look:
    """What a material looks like before it is baked. Lengths are centimetres."""

    def __init__(self, colour="#808080", rough=0.5, metal=0.0, vary=0.06, grit=0.0, grit_size=0.15, dirt=0.35, smudge=0.12,
                 wear=0.0, wear_colour=None, wear_rough=0.35, wear_metal=None, picture=None, picture_rough=None, picture_cm=0,
                 picture_mix=1.0, brushed=None, speckle=None, weave=0.0, scratch=0.0, grime=None):
        self.__dict__.update({k: v for k, v in locals().items() if k != "self"})


def _nodes(material, look, dirt_reach):
    """Builds colour, (occlusion, roughness, metal) and height as sockets of the material's node tree."""
    material.use_nodes = True
    t = material.node_tree
    t.nodes.clear()
    new = t.nodes.new
    link = t.links.new

    def math_node(op, a, b=None, clamp=False):
        n = new("ShaderNodeMath")
        n.operation, n.use_clamp = op, clamp
        for i, x in enumerate((a, b)):
            if x is None:
                continue
            if isinstance(x, (int, float)):
                n.inputs[i].default_value = x
            else:
                link(x, n.inputs[i])
        return n.outputs[0]

    def mix(kind, factor, a, b):
        n = new("ShaderNodeMix")
        n.data_type, n.blend_type = "RGBA", kind
        n.clamp_factor = True
        for s, x in ((n.inputs[0], factor), (n.inputs[6], a), (n.inputs[7], b)):
            if isinstance(x, (int, float)):
                s.default_value = x
            elif isinstance(x, tuple):
                s.default_value = (*x, 1)
            else:
                link(x, s)
        return n.outputs[2]

    def noise(size, stretch=(1, 1, 1), detail=4.0, rough=0.55, uv=False):
        """0..1, about 0.5 on average; `size` in centimetres."""
        m = new("ShaderNodeMapping")
        m.inputs["Scale"].default_value = [s / size * (1 if uv else 100) for s in stretch]
        link(src if uv else where, m.inputs[0])
        n = new("ShaderNodeTexNoise")
        n.inputs["Scale"].default_value, n.inputs["Detail"].default_value, n.inputs["Roughness"].default_value = 1, detail, rough
        link(m.outputs[0], n.inputs[0])
        return n.outputs[0]

    def ramp(x, lo, hi, to_lo=0.0, to_hi=1.0):
        n = new("ShaderNodeMapRange")
        n.clamp = True
        link(x, n.inputs[0])
        for i, v in enumerate((lo, hi, to_lo, to_hi)):
            n.inputs[i + 1].default_value = v
        return n.outputs[0]

    where = new("ShaderNodeTexCoord").outputs["Object"]
    uv = new("ShaderNodeUVMap")
    uv.uv_map = "src"
    src = uv.outputs[0]
    attribute = new("ShaderNodeAttribute")
    attribute.attribute_name = "tint"
    tint, edge = attribute.outputs["Color"], attribute.outputs["Alpha"]

    def picture(path, colour):
        m = new("ShaderNodeMapping")
        k = 1 / look.picture_cm if look.picture_cm else 1
        m.inputs["Scale"].default_value = (k, k, k)
        link(src, m.inputs[0])
        i = new("ShaderNodeTexImage")
        i.image = bpy.data.images.load(str(path), check_existing=True)
        i.image.colorspace_settings.name = "sRGB" if colour else "Non-Color"
        i.extension = "REPEAT" if look.picture_cm else "EXTEND"
        link(m.outputs[0], i.inputs[0])
        return i.outputs[0]

    colour = rgb(look.colour)
    height = 0.0
    if look.picture:
        tone = picture(look.picture, True)
        colour = mix("MULTIPLY", look.picture_mix, tone, colour) if look.colour != "#ffffff" else tone
    colour = mix("MULTIPLY", 1.0, colour, tint)
    wide, fine = noise(45, detail=3), noise(6, detail=5)
    shade = math_node("ADD", ramp(wide, 0.3, 0.7, -look.vary, look.vary), ramp(fine, 0.3, 0.7, 1 - look.vary * 0.5, 1 + look.vary * 0.5))
    grey = new("ShaderNodeCombineColor")
    for i in range(3):
        link(shade, grey.inputs[i])
    colour = mix("MULTIPLY", 1.0, colour, grey.outputs[0])
    rough = look.rough
    if look.picture_rough:
        rough = ramp(picture(look.picture_rough, False), 0, 1, look.rough - 0.2, look.rough + 0.2)
    if look.smudge:
        spots = noise(14, detail=6, rough=0.65)
        rough = math_node("ADD", rough, ramp(spots, 0.35, 0.7, -look.smudge * 0.5, look.smudge))
    if look.speckle:  # stone: (colour, size, share)
        spots = noise(look.speckle[1], detail=2)
        colour = mix("MIX", ramp(spots, 1 - look.speckle[2], 1 - look.speckle[2] + 0.06), colour, rgb(look.speckle[0]))
    if look.brushed:  # stretched along an axis
        lines = noise(0.12, tuple(0.012 if a == look.brushed else 1 for a in "xyz"), detail=2)
        rough = math_node("ADD", rough, ramp(lines, 0.3, 0.7, -0.09, 0.09))
        colour = mix("MULTIPLY", 0.25, colour, lines)
        height = math_node("MULTIPLY", lines, 0.004)
    if look.weave:
        a, b = noise(look.weave, (1, 0.12, 1), detail=1, uv=True), noise(look.weave, (0.12, 1, 1), detail=1, uv=True)
        threads = math_node("MAXIMUM", a, b)
        height = math_node("ADD", height, math_node("MULTIPLY", threads, 0.05))
        colour = mix("MULTIPLY", 0.5, colour, ramp(threads, 0.35, 0.75, 0.45, 1.25))
    if look.grit:
        height = math_node("ADD", height, math_node("MULTIPLY", noise(look.grit_size, detail=2), look.grit * 0.25))
    metal = look.metal
    if look.scratch:
        lines = noise(1.6, (1, 0.03, 1), detail=3, uv=True)
        also = noise(20, detail=2)
        cut = math_node("MULTIPLY", ramp(lines, 0.66, 0.72), ramp(also, 0.45, 0.6, 0, look.scratch))
        rough = math_node("ADD", rough, math_node("MULTIPLY", cut, 0.25))
        colour = mix("SCREEN", math_node("MULTIPLY", cut, 0.35), colour, (0.5, 0.5, 0.5))
    # Edges: the paint is thinner there and hands and boots take it off.
    ao = new("ShaderNodeAmbientOcclusion")
    ao.samples = 6
    ao.inputs["Distance"].default_value = dirt_reach / 100
    if look.wear:
        grime = look.wear if look.grime is None else look.grime
        worn = noise(6, detail=8, rough=0.72)
        open_edge = math_node("MULTIPLY", edge, ramp(ao.outputs["AO"], 0.5, 0.75))  # not in inner corners
        mask = math_node("MULTIPLY", open_edge, ramp(worn, 0.6 - look.wear * 0.2, 0.63 - look.wear * 0.2))
        chips = ramp(noise(7, detail=9, rough=0.74), 0.725 - look.wear * 0.05, 0.735 - look.wear * 0.05)
        low = new("ShaderNodeSeparateXYZ")
        link(where, low.inputs[0])
        mask = math_node("MAXIMUM", mask, math_node("MULTIPLY", chips, ramp(low.outputs[2], 0.5, 1.7, 1, 0.12)))
        # Shoes, bags and furniture leave dark streaks low down, hands leave grease at the height of the handle.
        streaks = ramp(noise(5, (0.16, 0.16, 1.6), detail=5, rough=0.7), 0.6, 0.72)
        streaks = math_node("MULTIPLY", streaks, ramp(low.outputs[2], 0.05, 1.1, grime, grime * 0.12))
        colour = mix("MULTIPLY", streaks, colour, (0.16, 0.15, 0.14))
        hands = math_node("MULTIPLY", ramp(math_node("ABSOLUTE", math_node("SUBTRACT", low.outputs[2], 1.05)), 0.1, 0.65, grime * 0.6, grime * 0.12), ramp(noise(11, detail=7, rough=0.65), 0.38, 0.66))
        colour = mix("MULTIPLY", hands, colour, (0.42, 0.36, 0.28))
        colour = mix("MIX", mask, colour, rgb(look.wear_colour or look.colour))
        rough = mix("MIX", mask, rough if not isinstance(rough, float) else (rough,) * 3, (look.wear_rough,) * 3)
        if look.wear_metal is not None:
            metal = mix("MIX", mask, (look.metal,) * 3, (look.wear_metal,) * 3)
        height = math_node("SUBTRACT", height, math_node("MULTIPLY", mask, 0.02))
    if look.dirt:
        inside = math_node("MULTIPLY", ramp(ao.outputs["AO"], 0.25, 0.85, look.dirt, 0), ramp(fine, 0.3, 0.6, 0.55, 1))
        colour = mix("MULTIPLY", inside, colour, (0.22, 0.19, 0.15))
        rough = math_node("ADD", rough if not isinstance(rough, float) else rough, math_node("MULTIPLY", inside, 0.25))
    orm = new("ShaderNodeCombineColor")
    link(ao.outputs["AO"], orm.inputs[0])
    for i, x in ((1, rough), (2, metal)):
        if isinstance(x, (int, float)):
            orm.inputs[i].default_value = x
        else:
            link(x, orm.inputs[i])
    return colour, orm.outputs[0], height


def bake(o, looks, size, folder, name, samples=4, dirt_reach=14, quality=(88, 88, 84), halve=False):
    """Unwraps the object and bakes its materials into <name>_color, _normal and _orm. Leaves one material on it."""
    width, height = size
    scene = bpy.context.scene
    select([o])
    # Long thin things get a long picture: unwrapped while they are squeezed, the pieces fit a square again.
    squeeze = width / height
    if squeeze != 1:
        o.data.transform(mathutils.Matrix.Diagonal((1, 1, squeeze, 1)) if squeeze < 1 else mathutils.Matrix.Diagonal((1 / squeeze, 1, 1, 1)))
    if halve:  # a long thing gets twice the detail when its lower and upper half lie side by side
        bm = bmesh.new()
        bm.from_mesh(o.data)
        middle = (min(v.co.z for v in bm.verts) + max(v.co.z for v in bm.verts)) / 2
        cut = bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, middle), plane_no=(0, 0, 1))["geom_cut"]
        bmesh.ops.split_edges(bm, edges=[e for e in cut if isinstance(e, bmesh.types.BMEdge)])
        bm.to_mesh(o.data)
        bm.free()
    atlas = o.data.uv_layers.new(name="atlas")
    o.data.uv_layers.active = atlas
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.quads_convert_to_tris(quad_method="BEAUTY", ngon_method="BEAUTY")
    bpy.ops.uv.smart_project(angle_limit=math.radians(62), island_margin=4 / max(size), area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(margin=3 / max(size), rotate=squeeze == 1, shape_method="AABB" if len(o.data.polygons) > 3000 else "CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")
    if squeeze != 1:
        o.data.transform(mathutils.Matrix.Diagonal((1, 1, 1 / squeeze, 1)) if squeeze < 1 else mathutils.Matrix.Diagonal((squeeze, 1, 1, 1)))
    weigh(o)
    scene.cycles.samples = samples
    scene.cycles.use_denoising = False
    scene.render.bake.margin = 6
    sockets = {}
    images = {k: bpy.data.images.new(k, width, height, alpha=False, float_buffer=False, is_data=k != "color") for k in ("color", "normal", "orm")}
    for m in {s.material for s in o.material_slots}:
        colour, orm, bump = _nodes(m, looks[m.name], dirt_reach)
        t = m.node_tree
        emit, bsdf, out, target = (t.nodes.new(k) for k in ("ShaderNodeEmission", "ShaderNodeBsdfPrincipled", "ShaderNodeOutputMaterial", "ShaderNodeTexImage"))
        if not isinstance(bump, float):
            b = t.nodes.new("ShaderNodeBump")
            b.inputs["Distance"].default_value, b.inputs["Strength"].default_value = 0.01, 1.0
            t.links.new(bump, b.inputs["Height"])
            t.links.new(b.outputs[0], bsdf.inputs["Normal"])
        sockets[m.name] = (m, colour, orm, emit, bsdf, out, target)
    files = {}
    for kind in ("color", "orm", "normal"):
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
        if kind == "normal":
            bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT", margin=6, use_clear=True)
        else:
            bpy.ops.object.bake(type="EMIT", margin=6, use_clear=True)
        a = numpy.empty(width * height * 4, numpy.float32)
        images[kind].pixels.foreach_get(a)
        a = (a.reshape(height, width, 4)[::-1, :, :3] * 255 + 0.5).clip(0, 255).astype(numpy.uint8)
        files[kind] = save(Image.fromarray(a), folder, f"{name}_{kind}", quality[("color", "normal", "orm").index(kind)])
    o.data.uv_layers.remove(o.data.uv_layers["src"])
    one_material(o, name)
    for a in list(o.data.color_attributes):
        o.data.color_attributes.remove(a)
    return files


def one_material(o, name):
    m = bpy.data.materials.new(name)
    o.data.materials.clear()
    o.data.materials.append(m)
    for p in o.data.polygons:
        p.material_index = 0


def weigh(o, sharp=40):
    """Large faces decide the normals, so that a flat board shades flat and only its narrow edge is round."""
    select([o])
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(sharp + 10))
    m = o.modifiers.new("w", "WEIGHTED_NORMAL")
    m.keep_sharp, m.weight = True, 60
    bpy.ops.object.modifier_apply(modifier="w")


def save(image, folder, name, quality=88, largest=None):
    folder.mkdir(parents=True, exist_ok=True)
    if largest and max(image.size) > largest:
        k = largest / max(image.size)
        image = image.resize((max(1, round(image.width * k)), max(1, round(image.height * k))), Image.LANCZOS)
    if image.mode == "RGBA":
        path = folder / f"{name}.png"
        image.save(path, optimize=True)
    else:
        path = folder / f"{name}.jpg"
        image.convert("RGB").save(path, quality=quality, optimize=True, subsampling=0 if "normal" in name else 2)
    return path


# ---------------------------------------------------------------- models made by others


def load(path):
    """Imports a glTF file and returns its meshes with the transforms applied, free of parents."""
    old = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(path))
    new = [o for o in bpy.data.objects if o not in old]
    meshes = [o for o in new if o.type == "MESH" and o.data.polygons and not o.name.startswith("Icosphere")]
    select(meshes)
    bpy.ops.object.make_single_user(type="SELECTED_OBJECTS", object=True, obdata=True)
    for o in meshes:
        world = o.matrix_world.copy()
        o.parent = None
        for m in list(o.modifiers):
            o.modifiers.remove(m)
        o.data.transform(world)
        if world.determinant() < 0:
            o.data.flip_normals()
        o.matrix_world = mathutils.Matrix()
    for o in new:
        if o not in meshes:
            bpy.data.objects.remove(o)
    return meshes


def bounds(objects):
    """In layout coordinates, centimetres."""
    n = [numpy.empty(len(o.data.vertices) * 3, numpy.float32) for o in objects]
    for o, a in zip(objects, n):
        o.data.vertices.foreach_get("co", a)
    p = numpy.concatenate([a.reshape(-1, 3) for a in n]) * (100, -100, 100)
    return p.min(0), p.max(0)


def turn(objects, degrees):
    """Seen from above, clockwise in the layout is counterclockwise in Blender's axes; this one is Blender's."""
    for o in objects:
        o.data.transform(mathutils.Matrix.Rotation(math.radians(degrees), 4, "Z"))


def fit(objects, lo, hi, among=None):
    """Moves and stretches the objects so that they fill the box. Returns the stretch of each axis."""
    a, b = bounds(among or objects)
    k = [(hi[i] - lo[i]) / max(b[i] - a[i], 1e-6) for i in range(3)]
    off = [lo[i] - a[i] * k[i] for i in range(3)]
    m = mathutils.Matrix(((k[0], 0, 0, off[0] / 100), (0, k[1], 0, -off[1] / 100), (0, 0, k[2], off[2] / 100), (0, 0, 0, 1)))
    for o in objects:
        o.data.transform(m)
    return k


def slim(o, target, weld=0.0002, keep_borders=True):
    """Fewer triangles, with the texture coordinates kept."""
    select([o])
    if o.data.has_custom_normals:
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
    m = o.modifiers.new("weld", "WELD")
    m.merge_threshold = weld
    bpy.ops.object.modifier_apply(modifier="weld")
    now = triangles(o)
    if now > target:
        m = o.modifiers.new("slim", "DECIMATE")
        m.ratio = target / now
        m.use_collapse_triangulate = True
        m.delimit = {"UV"} if False else set()
        bpy.ops.object.modifier_apply(modifier="slim")
    weigh(o)
    return now, triangles(o)


def pixels(image):
    """A Blender image as a Pillow one."""
    w, h = image.size
    a = numpy.empty(w * h * 4, numpy.float32)
    image.pixels.foreach_get(a)
    a = (a.reshape(h, w, 4)[::-1] * 255 + 0.5).clip(0, 255).astype(numpy.uint8)
    return Image.fromarray(a, "RGBA")


def source_textures(material):
    """The pictures and constants of an imported glTF material."""
    found = dict(color=None, normal=None, orm=None, occlusion=None, emissive=None, base=(1, 1, 1), rough=1.0, metal=0.0, alpha=1.0)
    t = material.node_tree
    bsdf = next((n for n in t.nodes if n.type == "BSDF_PRINCIPLED"), None)
    if not bsdf:
        return found

    def upstream(socket):
        for l in socket.links:
            n = l.from_node
            if n.type == "TEX_IMAGE":
                return n.image
            for s in n.inputs:
                if (r := upstream(s)) is not None:
                    return r
        return None

    i = bsdf.inputs
    found.update(color=upstream(i["Base Color"]), normal=upstream(i["Normal"]), orm=upstream(i["Roughness"]) or upstream(i["Metallic"]), emissive=upstream(i["Emission Color"]))
    found.update(base=tuple(i["Base Color"].default_value)[:3], rough=i["Roughness"].default_value, metal=i["Metallic"].default_value, alpha=i["Alpha"].default_value)
    return found


def export(objects, path):
    """Writes the .glb without pictures: they lie beside it, shared where models share them."""
    select(objects)
    for o in objects:
        while len(o.data.uv_layers) > 1:
            o.data.uv_layers.remove(o.data.uv_layers[1])
    path.parent.mkdir(parents=True, exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=str(path), export_format="GLB", use_selection=True, export_image_format="NONE", export_yup=True,
                              export_apply=True, export_animations=False, export_normals=True, export_tangents=False, export_attributes=False,
                              export_vertex_color="NONE", export_extras=False, export_cameras=False, export_lights=False, export_skins=False, export_morph=False)
    return path
