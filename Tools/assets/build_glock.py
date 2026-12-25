"""Makes Assets/Built/Weapons/Glock17.glb and its entry in Assets/manifest/weapons.json from a downloaded model.

    pip install bpy numpy
    python Tools/assets/build_glock.py --source Glock17_final_v7.blend [--size 2048] [--samples 6]

The source is Cryptopiy's Glock 17 (CC-BY-4.0), models/Glock 17 Gen5 of the page below, at commit f8c5854c. Only its shapes are used: the
maker's marks are all in its textures. The finish is painted here, and so is the magazine, which the source lacks. The gun is put where the
shape of Core/WeaponModels.h is, for which hands, sights and muzzle flash are placed. Blender's (x, -y, z) is the game's (x, y, z).
"""
import argparse
import hashlib
import json
import math
import pathlib
import tempfile

import bpy
import bmesh  # comes with bpy, after it
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = ROOT / "Assets" / "Built" / "Weapons" / "Glock17.glb"
MANIFEST = ROOT / "Assets" / "manifest" / "weapons.json"
PAGE = "https://github.com/Cryptopiy/Claude-Opus-5.5-Guns-3D-Models/tree/main/models/Glock%2017%20Gen5"
SCALE = 18.7 / 18.6  # the slide is as long as before
MOVE = (-4.75, 0.0, 1.25)  # cm. The bore of the source is nearer to the top of the slide than ours was: this is between the two.
SIGHTS = 1.90  # cm, SightHeightCm
TRIGGER_AHEAD = .5  # cm, to the finger
TRAVEL = 3.9  # cm, BoltTravel
# Object of the source: our part, finish, triangles to keep at most.
PIECES = {
    "Рамка": ("Glock17", "polymer", 6200),
    "Направляющие_рамки": ("Glock17", "steel", 60),
    "Ствол": ("Glock17", "barrel", 900),
    "Направляющая": ("Glock17", "plain", 200),
    "Запорный_блок": ("Glock17", "steel", 150),
    "Корпус_УСМ": ("Glock17", "plain", 120),
    "Отражатель": ("Glock17", "steel", 80),
    "Рычаг_разборки": ("Glock17", "steel", 500),
    "Затворная_задержка_лев": ("Glock17", "steel", 420),
    "Затворная_задержка_прав": ("Glock17", "steel", 420),
    "Кнопка_магазина": ("Glock17", "plain", 480),
    "Штифт_УСМ": ("Glock17", "plain", 80),
    "Штифт_спуска": ("Glock17", "steel", 80),
    "Затвор": ("Bolt", "steel", 1400),
    "Экстрактор": ("Bolt", "steel", 300),
    "Мушка": ("Bolt", "plain", 350),
    "Целик": ("Bolt", "plain", 450),
    "Метка_мушка": ("Bolt", "white", 80),
    "Метка_целик_лев": ("Bolt", "white", 80),
    "Метка_целик_прав": ("Bolt", "white", 80),
    "Спусковой_крючок": ("Trigger", "plain", 750),
    "Клавиша_спуска": ("Trigger", "plain", 350)}


# ------------------------------------------------------------------ shapes

def add(name, part, look, mesh):
    ob = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(ob)
    ob["part"], ob["look"] = part, look
    return ob


def load(source):
    """The wanted objects of the source in the game's frame, everything else of it is gone."""
    bpy.ops.wm.open_mainfile(filepath=str(source), use_scripts=False)
    found = {}
    for name in PIECES:
        ob = bpy.data.objects[name]
        mesh = ob.data.copy()
        points = np.array([ob.matrix_world @ v.co for v in mesh.vertices]) * 100
        if name in ("Мушка", "Целик") or name.startswith("Метка"):
            # Higher feet bring the tops of both sights to the sight line, and the rear one gets the width of the real one.
            base = "Мушка" if name.endswith("мушка") or name == "Мушка" else "Целик"
            top = max((bpy.data.objects[base].matrix_world @ v.co).z for v in bpy.data.objects[base].data.vertices) * 100
            points[points[:, 2] > .015, 2] += (SIGHTS - MOVE[2]) / SCALE - top
            if name == "Целик":
                points[:, 1] += np.sign(points[:, 1]) * .15 * (abs(points[:, 1]) > .5)
        points = points * SCALE + MOVE
        if PIECES[name][0] == "Trigger":
            points[:, 0] += TRIGGER_AHEAD
        found[name] = mesh, points
    data = {name: (points, [tuple(p.vertices) for p in mesh.polygons]) for name, (mesh, points) in found.items()}
    bpy.ops.wm.read_factory_settings(use_empty=True)
    made = []
    for name, (points, faces) in data.items():
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata((points * .01).tolist(), [], faces)
        made.append(add(name, *PIECES[name][:2], mesh))
    return made


def loft(name, part, look, rings, corners):
    """A closed skin over rings of equally many points, in cm."""
    n = corners
    points = [p for ring in rings for p in ring]
    faces = [(r * n + i, r * n + (i + 1) % n, (r + 1) * n + (i + 1) % n, (r + 1) * n + i) for r in range(len(rings) - 1) for i in range(n)]
    faces += [tuple(reversed(range(n))), tuple(range((len(rings) - 1) * n, len(rings) * n))]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata((np.array(points) * .01).tolist(), [], faces)
    shape = bmesh.new()
    shape.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(shape, faces=shape.faces)
    shape.to_mesh(mesh)
    return add(name, part, look, mesh)


def rounded(back, front, half, radius, z, slope=0.0, steps=4):
    """A flat ring with round corners that reaches from back to front along x."""
    ring = []
    for turn, (x, y) in enumerate(((front, half), (back, half), (back, -half), (front, -half))):
        for step in range(steps + 1):
            a = (turn + step / steps) * math.pi / 2
            px = x - math.copysign(radius, x - (back + front) / 2) + radius * math.cos(a)
            ring.append((px, y - math.copysign(radius, y) + radius * math.sin(a), z + slope * px))
    return ring


def magazine():
    """Floor plate, body and the topmost round. The body follows the well, which leans by 17 degrees."""
    middle = lambda z: .18 + (z + 4.8) * .305 - .85
    plate = [(-.10, -11.36), (0, -11.42), (0, -11.72), (-.05, -11.90), (-.17, -11.99)]
    loft("plate", "Magazine", "plain", [rounded(-6.05 - g, -.42 + g, 1.52 + g, .55, z, .012) for g, z in plate], 20)
    body = [(-11.6, 1.5, 1.08, 0), (-9.0, 1.5, 1.08, 0), (-3.1, 1.5, 1.08, -.12), (-2.3, 1.48, 1.02, -.12), (-1.6, 1.42, .72, -.12), (-1.42, 1.40, .60, -.12)]
    loft("body", "Magazine", "plain", [rounded(middle(z) - w, middle(z) + w, h, .3, z, slope) for z, w, h, slope in body], 20)
    ring = lambda x, r: [(x, r * math.cos(a), -1.42 + .12 * (x - .1) + r * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 14, endpoint=False)]
    case = [(-1.02, .40), (-.98, .49), (-.87, .49), (-.85, .42), (-.76, .42), (-.72, .495), (.88, .48)]
    loft("case", "Magazine", "brass", [ring(x, r) for x, r in case], 14)
    loft("bullet", "Magazine", "copper", [ring(x, r) for x, r in ((.87, .45), (1.2, .44), (1.55, .36), (1.78, .22), (1.86, .08))], 14)


def tree(objects):
    points, faces = [], []
    for ob in objects:
        start = len(points)
        points += [v.co * 100 for v in ob.data.vertices]
        faces += [tuple(i + start for i in p.vertices) for p in ob.data.polygons]
    return BVHTree.FromPolygons(points, faces)


def drop_hidden(objects, rays=64):
    """Takes away the faces from which nothing gets out: with the slide closed, half way and back, and without a magazine."""
    slides = tree(o for o in objects if o["part"] == "Bolt")
    others = tree(o for o in objects if o["part"] != "Bolt")
    k = np.arange(rays) + .5
    up, turn = 1 - 2 * k / rays, k * math.pi * (1 + 5 ** .5)
    ways = [Vector(w) for w in np.stack([np.cos(turn) * np.sqrt(1 - up * up), np.sin(turn) * np.sqrt(1 - up * up), up], 1)]

    def seen(face, slide):
        middle = face.calc_center_median() * 100
        spots = [middle] + [middle.lerp(v.co * 100, .85) for v in face.verts]
        for back in (0.0, TRAVEL / 2, TRAVEL):
            shift = Vector((back, 0, 0))
            for spot in spots:
                spot = spot + face.normal * .004
                for way in ways:
                    if way.dot(face.normal) > .02:
                        own, far = (spot, spot - shift) if slide else (spot + shift, spot)
                        if slides.ray_cast(own, way, 30)[0] is None and others.ray_cast(far, way, 30)[0] is None:
                            return True
        return False

    for ob in objects:
        shape = bmesh.new()
        shape.from_mesh(ob.data)
        shape.normal_update()
        gone = [f for f in shape.faces if not seen(f, ob["part"] == "Bolt")]
        bmesh.ops.delete(shape, geom=gone, context="FACES")
        shape.to_mesh(ob.data)
        ob.data.validate()


def lighten(ob, most):
    """Joins what lies flat, then collapses edges down to `most` triangles."""
    mesh = ob.data
    shape = bmesh.new()
    shape.from_mesh(mesh)
    bmesh.ops.dissolve_limit(shape, angle_limit=math.radians(1.0), verts=shape.verts, edges=shape.edges)
    bmesh.ops.triangulate(shape, faces=shape.faces)
    shape.to_mesh(mesh)
    mesh.validate()
    bpy.context.view_layer.objects.active = ob
    if len(mesh.polygons) > most:
        ob.modifiers.new("fewer", "DECIMATE").ratio = most / len(mesh.polygons)
        bpy.ops.object.modifier_apply(modifier="fewer")
        mesh.validate()
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(38))
    weigh = ob.modifiers.new("weigh", "WEIGHTED_NORMAL")
    weigh.keep_sharp, weigh.weight = True, 80
    bpy.ops.object.modifier_apply(modifier="weigh")


def unwrap(objects):
    """Everything on one picture. The slide, which fills the player's view, gets more of it."""
    bpy.ops.object.select_all(action="DESELECT")
    for ob in objects:
        ob.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(55), island_margin=.001, area_weight=0.0)
    bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode="OBJECT")
    for ob in objects:
        layer = ob.data.uv_layers.active.uv
        uv = np.empty(len(layer) * 2, np.float32)
        layer.foreach_get("vector", uv)
        layer.foreach_set("vector", uv * (1.3 if ob["part"] == "Bolt" else 1.0))
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(margin=.002, margin_method="FRACTION", rotate=True, scale=True)
    bpy.ops.object.mode_set(mode="OBJECT")


# ------------------------------------------------------------------ finish

class Nodes:
    """A few shader nodes with less typing. Whatever is not a socket becomes a default value."""

    def __init__(self, material):
        self.tree = material.node_tree
        self.tree.nodes.clear()

    def add(self, kind, inputs=None, out=0, **settings):
        node = self.tree.nodes.new("ShaderNode" + kind)
        for name, value in settings.items():
            setattr(node, name, value)
        for name, value in (inputs or {}).items():
            if isinstance(value, bpy.types.NodeSocket):
                self.tree.links.new(value, node.inputs[name])
            else:
                node.inputs[name].default_value = value
        return node.outputs[out]

    def math(self, operation, a, b=0.0):
        return self.add("Math", {0: a, 1: b}, operation=operation, use_clamp=False)

    def times(self, *values):
        product = values[0]
        for value in values[1:]:
            product = self.math("MULTIPLY", product, value)
        return product

    def ramp(self, value, low, high):
        return self.add("MapRange", {"Value": value, "From Min": low, "From Max": high}, clamp=True)

    def mix(self, share, a, b):
        colour = lambda v: v if isinstance(v, bpy.types.NodeSocket) else (*v, 1.0) if isinstance(v, tuple) else (v, v, v, 1.0)
        return self.add("MixRGB", {0: share, 1: colour(a), 2: colour(b)})


# Colour, roughness, metal, colour where it is rubbed bare.
LOOKS = {
    "steel": ((.048, .049, .053), .43, 1.0, (.55, .54, .51)),
    "barrel": ((.105, .105, .108), .36, 1.0, (.42, .41, .39)),
    "polymer": ((.0125, .0125, .0132), .57, 0.0, (.050, .050, .051)),
    "plain": ((.0125, .0125, .0132), .55, 0.0, (.050, .050, .051)),  # polymer without studs
    "white": ((.60, .60, .55), .50, 0.0, (.60, .60, .55)),
    "brass": ((.62, .42, .16), .30, 1.0, (.75, .55, .26)),
    "copper": ((.52, .24, .13), .32, 1.0, (.65, .36, .22))}


def finish(look, want):
    """A material that shows the colour, the packed shading or the bumps of a finish. Lengths are in centimetres here."""
    colour, rough, metal, bare = LOOKS[look]
    material = bpy.data.materials.new(f"{look} {want}")
    material.use_nodes = True
    n = Nodes(material)
    cm = n.add("VectorMath", {0: n.add("NewGeometry"), 1: (100, 100, 100)}, operation="MULTIPLY")
    stretched = lambda by: n.add("VectorMath", {0: cm, 1: by}, operation="MULTIPLY")
    noise = lambda scale, detail=3.0, at=cm: n.add("TexNoise", {"Vector": at, "Scale": scale, "Detail": detail})
    x, y, z = (n.add("SeparateXYZ", {0: cm}, out=i) for i in range(3))
    flat = n.add("NewGeometry", out=3)
    nx, ny, nz = (n.math("ABSOLUTE", n.add("SeparateXYZ", {0: flat}, out=i)) for i in range(3))
    inside = lambda v, a, b, soft: n.times(n.ramp(v, a, a + soft), n.ramp(v, b, b - soft))
    smear = noise(.9, 4.0)
    if want == "bumps":
        bump = n.add("Bevel", {"Radius": .0004 if look in ("steel", "barrel") else .0006}, samples=8)
        fine = {"steel": (55.0, .0000045), "barrel": (30.0, .000003), "polymer": (34.0, .000022), "plain": (34.0, .000018)}.get(look)
        if fine:
            bump = n.add("Bump", {"Height": noise(fine[0], 1.0), "Strength": 1.0, "Distance": fine[1], "Normal": bump})
        if look == "polymer":
            # Rows of small raised studs along the grip, on its sides, front and back, but not where these meet.
            along = n.math("ADD", n.math("MULTIPLY", x, .956), n.math("MULTIPLY", z, -.292))
            down = n.math("ADD", n.math("MULTIPLY", x, .292), n.math("MULTIPLY", z, .956))
            down = n.math("DIVIDE", down, .150)
            row = n.math("MULTIPLY", n.math("FLOORED_MODULO", n.math("FLOOR", down), 2.0), .5)

            def studs(across):
                far = lambda v: n.math("ABSOLUTE", n.math("SUBTRACT", n.math("FRACT", v), .5))
                edge = n.math("MAXIMUM", far(n.math("ADD", n.math("DIVIDE", across, .150), row)), far(down))
                return n.ramp(edge, .37, .20)

            region = inside(z, -10.35, -4.55, .02)
            side = n.times(studs(along), n.ramp(ny, .93, .95), inside(along, -1.55, 2.15, .02))
            ends = n.times(studs(y), n.ramp(nx, .72, .74), n.math("LESS_THAN", n.math("ABSOLUTE", y), 1.02), n.math("LESS_THAN", along, 4.0))
            bump = n.add("Bump", {"Height": n.times(n.math("MAXIMUM", side, ends), region), "Strength": 1.0, "Distance": .00016, "Normal": bump})
        out = n.add("BsdfDiffuse", {"Normal": bump})
        n.tree.links.new(out, n.tree.nodes.new("ShaderNodeOutputMaterial").inputs[0])
        return material

    # Seen from the inside of the solid, only what lies at an outer edge is shaded.
    edge = n.math("SUBTRACT", 1.0, n.add("AmbientOcclusion", {"Distance": .0011}, out=1, samples=8, inside=True, only_local=True))
    bend = n.add("VectorMath", {0: n.add("NewGeometry", out=1), 1: n.add("Bevel", {"Radius": .0008}, samples=8)}, out=1, operation="DOT_PRODUCT")
    edge = n.math("MULTIPLY", edge, n.ramp(bend, .998, .975))  # not where a wall is only thin
    corner = n.math("SUBTRACT", 1.0, n.add("AmbientOcclusion", {"Distance": .0022}, out=1, samples=8, only_local=True))
    patches = n.ramp(noise(1.3, 5.0), .36, .62)
    worn = 0.0
    if look == "steel":
        port = n.times(inside(x, 2.7, 7.2, .3), inside(z, -.3, 1.5, .3), n.math("LESS_THAN", y, .9))
        muzzle = n.ramp(x, 10.5, 13.9)
        much = n.ramp(n.math("ADD", n.math("ADD", n.math("MULTIPLY", patches, .8), n.math("MULTIPLY", port, .6)), n.math("MULTIPLY", muzzle, .45)), 0.0, 1.0)
        worn = n.times(n.ramp(edge, .11, .28), much)
        thin = n.ramp(noise(1.0, 3.0, stretched((.8, 30, 38))), .64, .69)
        slant = n.ramp(noise(1.0, 3.0, stretched((9, 5, 9))), .70, .74)
        long_ = n.ramp(noise(1.0, 2.0, stretched((.4, 55, 70))), .66, .69)
        worn = n.math("MAXIMUM", worn, n.math("MULTIPLY", n.math("ADD", n.math("MULTIPLY", thin, .5), n.math("MULTIPLY", long_, .5)), n.math("MULTIPLY", patches, .22)))
        worn = n.math("MAXIMUM", worn, n.math("MULTIPLY", slant, .05))
        # The holster polishes the sides toward the muzzle.
        polished = n.times(n.ramp(ny, .8, .95), n.ramp(x, 7.5, 13.5), n.ramp(smear, .35, .65))
    elif look == "barrel":
        rubbed = n.ramp(noise(1.0, 3.0, stretched((.5, 6, 6))), .5, .75)
        worn = n.math("MAXIMUM", n.times(n.ramp(edge, .25, .5), .5), n.math("MULTIPLY", rubbed, .16))
        polished = rubbed
    elif look in ("polymer", "plain"):
        scuffs = n.ramp(noise(1.0, 3.0, stretched((3, 6, 14))), .68, .74)
        worn = n.math("MAXIMUM", n.times(n.ramp(edge, .2, .5), patches, .7), n.math("MULTIPLY", scuffs, .22))
        palm = n.times(inside(z, -10.8, -3.0, 2.0), n.ramp(smear, .4, .65))
        polished = n.math("MULTIPLY", palm, .8)
    else:
        polished = n.ramp(smear, .4, .7)
        worn = n.math("MULTIPLY", polished, .3)
    dust = n.times(n.ramp(corner, .22, .62), n.ramp(noise(2.2, 4.0), .34, .60), .5 if look in ("steel", "polymer", "plain") else .15)
    back_plate = n.times(n.math("LESS_THAN", x, -4.60), n.math("LESS_THAN", n.math("ABSOLUTE", y), .56), n.math("LESS_THAN", z, .95)) if look == "steel" else 0.0
    if want == "colour":
        tone = n.mix(n.math("MULTIPLY", n.ramp(smear, .3, .75), .5), tuple(c * .88 for c in colour), tuple(c * 1.2 for c in colour))
        tone = n.mix(back_plate, tone, LOOKS["polymer"][0])
        shown = n.mix(dust, n.mix(worn, tone, bare), (.085, .076, .062))
    else:
        r = n.math("ADD", rough - .05, n.math("MULTIPLY", n.ramp(noise(3.0, 5.0), .3, .7), .10 if metal else .05))
        r = n.math("SUBTRACT", r, n.math("MULTIPLY", polished, .09))
        r = n.math("SUBTRACT", r, n.math("MULTIPLY", worn, .10))
        r = n.math("ADD", r, n.math("MULTIPLY", dust, .55))
        m = n.times(metal, n.math("SUBTRACT", 1.0, dust), n.math("SUBTRACT", 1.0, back_plate))
        shown = n.add("CombineColor", {0: 1.0, 1: r, 2: m})
    n.tree.links.new(n.add("Emission", {0: shown}), n.tree.nodes.new("ShaderNodeOutputMaterial").inputs[0])
    return material


def bake(objects, want, size, samples):
    image = bpy.data.images.new(want, size, size, float_buffer=want != "colour")
    image.colorspace_settings.name = "sRGB" if want == "colour" else "Non-Color"
    materials = {}
    for look in LOOKS:
        materials[look] = finish(look, "colour" if want == "shadow" else want)
        node = materials[look].node_tree.nodes.new("ShaderNodeTexImage")
        node.image = image
        materials[look].node_tree.nodes.active = node
    for ob in objects:
        ob.data.materials.clear()
        ob.data.materials.append(materials[ob["look"]])
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples, scene.cycles.use_denoising = samples * (3 if want == "shadow" else 1), False
    if scene.world is None:
        scene.world = bpy.data.worlds.new("bake")
    scene.world.light_settings.distance = .012
    kind = {"colour": "EMIT", "shade": "EMIT", "bumps": "NORMAL", "shadow": "AO"}[want]
    # What moves must not leave its shadow on what stays, so each part is baked alone.
    for part in dict.fromkeys(ob["part"] for ob in objects):
        for ob in objects:
            ob.hide_render = ob["part"] != part
            ob.select_set(ob["part"] == part)
        bpy.context.view_layer.objects.active = next(ob for ob in objects if ob["part"] == part)
        bpy.ops.object.bake(type=kind, margin=3, use_clear=part == objects[0]["part"])
    print(f"{want} baked", flush=True)
    pixels = np.empty(size * size * 4, np.float32)
    image.pixels.foreach_get(pixels)
    pixels = pixels.reshape(size, size, 4)
    empty = pixels[..., :3].max(2) == 0.0  # smaller copies of the picture blend this into the edges of the pieces
    pixels[empty] = (*pixels[~empty][:, :3].mean(0), 1.0)
    return pixels


def picture(name, pixels, folder, colour=False):
    image = bpy.data.images.new(name, pixels.shape[1], pixels.shape[0])
    image.colorspace_settings.name = "sRGB" if colour else "Non-Color"
    image.pixels.foreach_set(pixels.ravel())
    image.filepath_raw, image.file_format = str(folder / f"{name}.png"), "PNG"
    image.save()
    return image


def dress(objects, maps, folder):
    """The baked maps as one material on everything, as the exporter wants it."""
    images = {name: picture(f"Glock17_{name}", maps[name], folder, name == "colour") for name in ("colour", "shade", "bumps")}
    material = bpy.data.materials.new("Glock17")
    material.use_nodes = True
    tree_ = material.node_tree
    shader = tree_.nodes["Principled BSDF"]
    texture = {}
    for name, image in images.items():
        texture[name] = tree_.nodes.new("ShaderNodeTexImage")
        texture[name].image = image
    tree_.links.new(texture["colour"].outputs[0], shader.inputs["Base Color"])
    parts = tree_.nodes.new("ShaderNodeSeparateColor")
    tree_.links.new(texture["shade"].outputs[0], parts.inputs[0])
    tree_.links.new(parts.outputs[1], shader.inputs["Roughness"])
    tree_.links.new(parts.outputs[2], shader.inputs["Metallic"])
    normal = tree_.nodes.new("ShaderNodeNormalMap")
    tree_.links.new(texture["bumps"].outputs[0], normal.inputs["Color"])
    tree_.links.new(normal.outputs[0], shader.inputs["Normal"])
    # Blender's exporter takes the occlusion from a group of this name.
    group = bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree")
    group.interface.new_socket("Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
    node = tree_.nodes.new("ShaderNodeGroup")
    node.node_tree = group
    tree_.links.new(parts.outputs[0], node.inputs["Occlusion"])
    for ob in objects:
        ob.hide_render = False
        ob.data.materials.clear()
        ob.data.materials.append(material)


def join(objects):
    made = []
    groups = {part: [ob for ob in objects if ob["part"] == part] for part in dict.fromkeys(ob["part"] for ob in objects)}
    for part, mine in groups.items():
        bpy.ops.object.select_all(action="DESELECT")
        for ob in mine:
            ob.select_set(True)
        bpy.context.view_layer.objects.active = mine[0]
        bpy.ops.object.join()
        mine[0].name = mine[0].data.name = part
        for key in ("part", "look"):
            del mine[0][key]
        made.append(mine[0])
    return made


def main():
    ask = argparse.ArgumentParser()
    ask.add_argument("--source", required=True, type=pathlib.Path, help="Glock17_final_v7.blend")
    ask.add_argument("--size", type=int, default=2048)
    ask.add_argument("--samples", type=int, default=6)
    ask.add_argument("--out", type=pathlib.Path, default=OUT, help="elsewhere: a trial that leaves the manifest alone")
    given = ask.parse_args()
    objects = load(given.source.resolve())
    drop_hidden(objects)
    for ob in objects:
        lighten(ob, PIECES[ob.name][2])
    magazine()
    for ob in bpy.context.scene.objects:
        if ob not in objects:
            lighten(ob, 1000)
            objects.append(ob)
    for ob in objects:
        print(ob.name, len(ob.data.polygons))
    unwrap(objects)
    maps = {want: bake(objects, want, given.size, given.samples) for want in ("colour", "shade", "bumps", "shadow")}
    maps["shade"][..., 0] = .25 + .75 * maps["shadow"][..., 0]  # occlusion, roughness, metal
    with tempfile.TemporaryDirectory() as folder:
        dress(objects, maps, pathlib.Path(folder))
        objects = join(objects)
        bpy.ops.object.select_all(action="SELECT")
        bpy.ops.export_scene.gltf(filepath=str(given.out), export_format="GLB", use_selection=True, export_image_format="JPEG", export_image_quality=93, export_yup=True)
    count = {ob.name: len(ob.data.polygons) for ob in objects}
    data = given.out.read_bytes()
    print(f"Glock17: {sum(count.values())} triangles {count}, {len(data) / 1e6:.1f} MB")
    if given.out != OUT:
        return
    entry = {
        "id": "Weapons/Glock17", "kind": "static_mesh", "title": "Glock 17 Gen5", "author": "Cryptopiy", "licence": "CC-BY-4.0", "source": PAGE,
        "changes": "Off Kilter: only the shapes are used, without the maker's marks; new worn steel and stippled polymer in one set of textures, magazine added, "
                   "sights raised, trigger moved, hidden faces removed, fewer triangles, split into body, slide, magazine and trigger, scaled and moved",
        "files": [{"path": "Weapons/Glock17.glb", "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)}], "main": "Weapons/Glock17.glb",
        "parts": {name: name for name in count if name != "Glock17"},
        "place": {"scale": 1.0, "yaw_deg": 0, "offset_cm": [0.0, 0.0, 0.0]},
        "triangles": {"whole": sum(count.values()), **{name: n for name, n in count.items() if name != "Glock17"}}, "lods": [1.0, .5, .2],
        "max_texture": given.size}
    known = json.loads(MANIFEST.read_text(encoding="utf-8"))
    known = [entry if e["id"] == entry["id"] else e for e in known]
    MANIFEST.write_text(json.dumps(known, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
