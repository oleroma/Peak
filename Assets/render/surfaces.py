"""Renders a corner of the real city with the materials from Assets/manifest/surfaces.json, without Unreal.

    g++ -std=c++20 -O2 -ISource/Peak/Core Assets/render/blocks.cpp -o blocks
    ./blocks 3900 -250 10590 900 > corner.txt
    python Assets/render/surfaces.py corner.txt picture.png --eye 3900 -270 10595 --look 3990 -320 10580 [--fov 75] [--low]

Needs Blender's Python module (pip install bpy). The two .osl files repeat the shader code of M_RealSurface.
"""
import argparse
import json
import math
import pathlib
import random
import re
import shutil
import sys
import tempfile

import bpy
from mathutils import Vector

# Blender's module keeps the reader for compiled shaders where Python does not look.
for folder in (*sys.path, *pathlib.Path(sys.prefix).glob("lib/python3*/*-packages")):
    sys.path.extend(str(found.parent) for found in pathlib.Path(folder).glob("bpy/*/python/lib/python3*/site-packages/oslquery"))

ROOT = pathlib.Path(__file__).resolve().parents[2]
KINDS = ["Concrete", "DarkConcrete", "Drywall", "Glass", "Steel", "Asphalt", "Wood", "Rubble", "Light", "Fabric", "White", "WarmLight", "Ember"]
GLOW = {"Light": ((1.0, 0.80, 0.56), 9.0), "WarmLight": ((1.0, 0.56, 0.24), 9.0), "Ember": ((1.0, 0.22, 0.03), 5.0)}


def names():
    """Which surface each kind of block has: read from PeakCity.cpp, so the picture shows what the game would."""
    code = (ROOT / "Source" / "Peak" / "PeakCity.cpp").read_text(encoding="utf-8")
    tables = []
    for table in ("Real", "RealOther"):
        body = re.search(rf"\* const {table}\[\] = \{{(.*?)\}};", code, re.S).group(1)
        tables.append([None if word == "nullptr" else word[6:-2] for word in re.findall(r'nullptr|TEXT\("\w+"\)', body)])
    return tables


def to_blender(v):
    return Vector((v[0], -v[1], v[2]))


def defaults():
    code = (ROOT / "Content" / "Python" / "peak_surface.py").read_text(encoding="utf-8")
    start, end = code.index("NUMBERS = {"), code.index("# Sorts out")
    space = {}
    exec(code[start:end], space)  # our own two tables, without importing unreal
    return space["NUMBERS"], space["COLOURS"]


def surface_material(entry, pixel, low):
    numbers, colours = defaults()
    look = {**numbers, **colours, **entry["look"], "TileCm": entry["tile_cm"], "Pixel": pixel}
    material = bpy.data.materials.new(entry["id"])
    material.use_nodes = True
    tree = material.node_tree
    tree.nodes.clear()
    new, link = tree.nodes.new, tree.links.new

    def script(name):
        node = new("ShaderNodeScript")
        node.mode = "EXTERNAL"
        node.filepath = shutil.copy(pathlib.Path(__file__).with_name(name), tempfile.gettempdir())  # the compiled one lands beside it
        with bpy.context.temp_override(node=node, edit_text=None):
            import cycles.osl
            cycles.osl.update_script_node(node, lambda kind, text: print("osl:", text))
        for socket in node.inputs:
            if socket.name in look:
                value = look[socket.name]
                socket.default_value = (*value, 1.0) if isinstance(value, (list, tuple)) else value
        return node

    where, shade = script("surface_map.osl"), script("surface_look.osl")
    for name in ("Local", "Half", "Origin", "Edges", "AxisX", "AxisY", "AxisZ", "Share"):
        attribute = new("ShaderNodeAttribute")
        attribute.attribute_name = name
        if name == "Share":
            link(attribute.outputs["Fac"], shade.inputs["Share"])
        else:
            link(attribute.outputs["Vector"], where.inputs[name])

    paths = {file["path"]: ROOT / "Assets" / ("Downloaded" if "url" in file else "Built") / file["path"] for file in entry["files"]}

    def image(path, uv, target, colour=False):
        flip = new("ShaderNodeVectorMath")
        flip.operation = "MULTIPLY"
        flip.inputs[1].default_value = (1.0, -1.0, 1.0)  # Blender counts pictures from the bottom, Unreal from the top
        link(where.outputs[uv], flip.inputs[0])
        node = new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(path), check_existing=True)
        node.image.colorspace_settings.name = "sRGB" if colour else "Non-Color"
        link(flip.outputs[0], node.inputs[0])
        link(node.outputs[0], shade.inputs[target])

    maps = entry["materials"]["surface"]
    image(paths[maps["color"]], "Uv", "Texel", True)
    image(paths[maps["normal"]], "Uv", "Bump")
    if low:
        shade.inputs["Orm"].default_value = (1.0, look["PlainRoughness"], look["PlainMetallic"], 1.0)
    else:
        image(paths[maps["orm"]], "Uv", "Orm")
        for uv in ("Near", "Far"):
            image(ROOT / "Assets" / "Built" / "Surfaces" / "Wear.png", uv, f"Wear{uv}")
    for name in ("Edge", "Bend", "Along", "Across", "Out"):
        link(where.outputs[name], shade.inputs[name])
    out, bsdf = new("ShaderNodeOutputMaterial"), new("ShaderNodeBsdfPrincipled")
    for source, target in (("Base", "Base Color"), ("Rough", "Roughness"), ("Metal", "Metallic"), ("Bent", "Normal")):
        link(shade.outputs[source], bsdf.inputs[target])
    link(bsdf.outputs[0], out.inputs[0])
    return material


def simple_material(kind):
    material = bpy.data.materials.new(kind)
    material.use_nodes = True
    bsdf = material.node_tree.nodes["Principled BSDF"]
    if kind == "Glass":
        bsdf.inputs["Base Color"].default_value = (0.5, 0.6, 0.6, 1)
        bsdf.inputs["Roughness"].default_value = 0.05
        bsdf.inputs["Alpha"].default_value = 0.15
    else:
        colour, strength = GLOW[kind]
        bsdf.inputs["Emission Color"].default_value = (*colour, 1)
        bsdf.inputs["Emission Strength"].default_value = strength
    return material


FACES = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]


def build(path, pixel, low):
    entries = {entry["id"].split("/")[1]: entry for entry in json.loads((ROOT / "Assets" / "manifest" / "surfaces.json").read_text(encoding="utf-8"))}
    tables, groups, dice = names(), {}, random.Random(3)
    for line in open(path):
        kind, other, *v = line.split()
        groups.setdefault((kind, int(other)), []).append([float(word) for word in v])
    for (kind, other), blocks in groups.items():
        # A name in place of the number shows that surface, for looking at one that no block of the city has yet.
        surface = tables[other][int(kind)] if kind.isdigit() else kind
        kind = KINDS[int(kind)] if kind.isdigit() else kind
        points, faces, data = [], [], {name: [] for name in ("Local", "Half", "Origin", "Edges", "AxisX", "AxisY", "AxisZ")}
        share = []
        for v in blocks:
            at, x, y, z, half, centre = (Vector(v[i:i + 3]) for i in range(0, 18, 3))
            first, local, luck = len(points), [], dice.random()
            for corner in range(8):
                l = Vector(((1 if corner & 4 else -1) * half[0], (1 if corner & 2 else -1) * half[1], (1 if corner & 1 else -1) * half[2]))
                local.append(l)
                points.append(to_blender(at + x * l[0] + y * l[1] + z * l[2]) * 0.01)
            for face in FACES:
                corners = face[::-1]
                faces.append([first + corner for corner in corners])
                for corner in corners:
                    data["Local"].append(local[corner])
                    for name, value in (("Half", half), ("Origin", centre), ("Edges", Vector(v[18:21])), ("AxisX", to_blender(x)), ("AxisY", to_blender(y)), ("AxisZ", to_blender(z))):
                        data[name].append(value)
                    share.append(luck)
        mesh = bpy.data.meshes.new(kind)
        mesh.from_pydata(points, [], faces)
        mesh.update()
        # The game's axes are left-handed, so the faces may have come out inside out.
        face, middle = mesh.polygons[0], sum((points[i] for i in range(8)), Vector()) / 8
        if (face.center - middle).dot(face.normal) < 0:
            raise RuntimeError("faces point inwards")
        for name, values in data.items():
            mesh.attributes.new(name, "FLOAT_VECTOR", "CORNER").data.foreach_set("vector", [c for value in values for c in value])
        mesh.attributes.new("Share", "FLOAT", "CORNER").data.foreach_set("value", share)
        mesh.materials.append(surface_material(entries[surface], pixel, low) if surface else simple_material(kind))
        bpy.context.scene.collection.objects.link(bpy.data.objects.new(mesh.name, mesh))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("blocks")
    parser.add_argument("picture")
    parser.add_argument("--eye", type=float, nargs=3, required=True)
    parser.add_argument("--look", type=float, nargs=3, required=True)
    parser.add_argument("--fov", type=float, default=78.0)
    parser.add_argument("--lamp", type=float, nargs=4, action="append", default=[], help="x y z watts")
    parser.add_argument("--cold", type=float, nargs=4, action="append", default=[], help="x y z watts")
    parser.add_argument("--exposure", type=float, default=0.0)
    parser.add_argument("--sky", type=float, default=0.02)
    parser.add_argument("--samples", type=int, default=48)
    parser.add_argument("--size", type=int, nargs=2, default=(1280, 720))
    parser.add_argument("--low", action="store_true")
    options = parser.parse_args()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.shading_system = True
    scene.cycles.samples = options.samples
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 5
    scene.cycles.sample_clamp_indirect = 3.0
    scene.render.threads_mode = "FIXED"
    scene.render.threads = 3
    eye, look = Vector(options.eye), Vector(options.look)
    build(options.blocks, (look - eye).length * 0.0015, options.low)
    for places, colour in ((options.lamp, (1.0, 0.72, 0.42)), (options.cold, (0.55, 0.72, 1.0))):
        for x, y, z, watts in places:
            light = bpy.data.lights.new("Lamp", "POINT")
            light.energy, light.color, light.shadow_soft_size = watts, colour, 0.06
            thing = bpy.data.objects.new("Lamp", light)
            thing.location = to_blender((x, y, z)) * 0.01
            scene.collection.objects.link(thing)
    world = bpy.data.worlds.new("Night")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.25, 0.42, 0.8, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = options.sky
    scene.world = world
    camera = bpy.data.cameras.new("Eye")
    camera.angle, camera.clip_start = math.radians(options.fov), 0.02
    thing = bpy.data.objects.new("Eye", camera)
    thing.location = to_blender(eye) * 0.01
    thing.rotation_euler = (to_blender(look) - to_blender(eye)).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(thing)
    scene.camera = thing
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.exposure = options.exposure
    scene.render.resolution_x, scene.render.resolution_y = options.size
    scene.render.filepath = str(pathlib.Path(options.picture).resolve())
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    sys.exit(main())
