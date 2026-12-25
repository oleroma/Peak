"""Makes the Glock 17 of Core/WeaponModels.h into a model like the other guns: the same shape, with worn steel and stippled
polymer in textures. Writes Assets/Built/Weapons/Glock17.glb and its entry in Assets/manifest/weapons.json.

    pip install bpy numpy
    python Tools/assets/build_glock.py [--size 1024] [--shapes FILE]

No model of this pistol with a licence we may use was found. Everything here is made by us, so it is CC0. Needs g++, or with --shapes
what gun_shapes.cpp printed when another compiler built it.
"""
import argparse
import hashlib
import json
import pathlib
import subprocess
import tempfile

import bpy
import numpy as np

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = ROOT / "Assets" / "Built" / "Weapons" / "Glock17.glb"
MANIFEST = ROOT / "Assets" / "manifest" / "weapons.json"
PARTS = {0: "Glock17", 1: "Bolt", 2: "Magazine", 4: "Trigger"}  # by GunPart
# By finish, in the order of WeaponShapes and GunFinish: colour, roughness, metal, colour of worn edges, how worn, grain of the surface.
FINISHES = {
    "Black": ((.030, .031, .034), .43, 1.0, (.24, .24, .25), .75, .012),
    "Grey": ((.27, .27, .27), .33, 1.0, (.42, .42, .42), .3, .010),
    "Wood": ((.10, .05, .02), .60, 0.0, (.2, .1, .05), .3, .02),
    "Polymer": ((.019, .019, .020), .60, 0.0, (.045, .045, .046), .5, .035),
    "Paint": ((.62, .62, .58), .50, 0.0, (.5, .5, .47), 0.0, 0.0),
    "Brass": ((.55, .36, .13), .28, 1.0, (.7, .5, .2), .3, .005),
    "Hull": ((.3, .02, .02), .5, 0.0, (.3, .02, .02), 0.0, 0.0),
    "Hole": ((.004, .004, .004), .9, 0.0, (.004, .004, .004), 0.0, 0.0)}


def shapes(printed):
    if printed:
        return triangles(pathlib.Path(printed).read_text())
    with tempfile.TemporaryDirectory() as folder:
        tool = pathlib.Path(folder) / "shapes"
        subprocess.run(["g++", "-std=c++20", "-O1", "-I", str(ROOT / "Source/Peak/Core"), str(pathlib.Path(__file__).with_name("gun_shapes.cpp")), "-o", str(tool)], check=True)
        return triangles(subprocess.run([str(tool), "3"], capture_output=True, text=True, check=True).stdout)


def triangles(text):
    rows = np.array([[float(v) for v in line.split()] for line in text.splitlines()])
    return rows[:, 0].astype(int), rows[:, 1].astype(int), rows[:, 2:].reshape(-1, 3, 3)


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
        return self.add("Math", {0: a, 1: b}, operation=operation, use_clamp=operation != "SUBTRACT")

    def ramp(self, value, low, high):
        return self.add("MapRange", {"Value": value, "From Min": low, "From Max": high}, clamp=True)

    def mix(self, share, a, b):
        colour = lambda v: v if isinstance(v, bpy.types.NodeSocket) else (*v, 1.0)
        return self.add("MixRGB", {0: share, 1: colour(a), 2: colour(b)})


def finish(name, want):
    """A material that shows the colour, the packed shading or the bumps of a finish. Lengths are in centimetres here."""
    colour, rough, metal, bare, wear, grain = FINISHES[name]
    material = bpy.data.materials.new(f"{name} {want}")
    material.use_nodes = True
    n = Nodes(material)
    place = n.add("NewGeometry")
    cm = n.add("VectorMath", {0: place, 1: (100, 100, 100)}, operation="MULTIPLY")
    noise = lambda scale, detail=3.0: n.add("TexNoise", {"Vector": cm, "Scale": scale, "Detail": detail})
    flat = n.add("NewGeometry", out=1)
    round_ = n.add("Bevel", {"Radius": .0009}, samples=4)
    # An edge is where the rounded normal leaves the flat one; hands and holster rub it bare here and there.
    edge = n.math("SUBTRACT", 1.0, n.add("VectorMath", {0: flat, 1: round_}, out=1, operation="DOT_PRODUCT"))
    worn = n.math("MULTIPLY", n.math("MULTIPLY", n.ramp(edge, .03, .16), n.ramp(noise(1.7), .40, .62)), wear)
    scratches = n.add("TexNoise", {"Vector": n.add("VectorMath", {0: cm, 1: (.5, 9.0, 14.0)}, operation="MULTIPLY"), "Scale": 1.6, "Detail": 2.0})
    worn = n.math("MAXIMUM", worn, n.math("MULTIPLY", n.ramp(scratches, .70, .76), wear * (.30 if metal else .15)))
    smear = noise(.8, 4.0)
    if want == "colour":
        tone = n.mix(n.math("MULTIPLY", n.ramp(smear, .35, .75), .35), colour, tuple(c * 1.5 for c in colour))
        shown = n.mix(worn, tone, bare)
    elif want == "shade":
        r = n.math("ADD", rough - .09, n.math("MULTIPLY", n.ramp(smear, .3, .7), .18))
        r = n.math("SUBTRACT", r, n.math("MULTIPLY", worn, .12))
        shown = n.add("CombineColor", {0: 1.0, 1: r, 2: metal})
    if want != "bumps":
        out = n.add("Emission", {0: shown})
    else:
        bump = round_
        if grain:
            bump = n.add("Bump", {"Height": noise(26.0, 1.0), "Strength": .5, "Distance": grain * .01, "Normal": bump})
        if name == "Polymer":
            # Stippling on the grip only: small round pits where fingers and palm lie, none on the frame.
            x, y, z = (n.add("SeparateXYZ", {0: cm}, out=i) for i in range(3))
            grip = n.math("MULTIPLY", n.ramp(z, -4.3, -4.9), n.ramp(z, -11.0, -10.6))
            pits = n.ramp(n.add("TexVoronoi", {"Vector": cm, "Scale": 7.5}), .1, .55)
            bump = n.add("Bump", {"Height": n.math("MULTIPLY", pits, grip), "Strength": .8, "Distance": .0004, "Normal": bump})
        out = n.add("BsdfDiffuse", {"Normal": bump})
    n.tree.links.new(out, n.tree.nodes.new("ShaderNodeOutputMaterial").inputs[0])
    return material


def meshes(printed):
    """One object a part, in Blender's frame, where (x, -y, z) is the game's (x, y, z), all unwrapped onto one picture."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    parts, slots, corners = shapes(printed)
    made = []
    for part, name in PARTS.items():
        mine = parts == part
        points, index = np.unique((corners[mine].reshape(-1, 3) * (.01, -.01, .01)).round(7), axis=0, return_inverse=True)
        tris = index.reshape(-1, 3)[:, ::-1]  # the game draws the other side of a triangle than Blender
        whole = (tris[:, 0] != tris[:, 1]) & (tris[:, 1] != tris[:, 2]) & (tris[:, 0] != tris[:, 2])
        mesh = bpy.data.meshes.new(name)
        a, b, c = (points[tris[whole][:, i]] for i in range(3))
        assert np.einsum("ij,ij->", a, np.cross(b, c)) > 0, f"{name} is inside out"
        mesh.from_pydata(points.tolist(), [], tris[whole].tolist())
        for _ in FINISHES:
            mesh.materials.append(None)
        mesh.polygons.foreach_set("material_index", slots[mine][whole])
        ob = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(ob)
        made.append(ob)
    bpy.ops.object.select_all(action="SELECT")
    bpy.context.view_layer.objects.active = made[0]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=np.radians(50), island_margin=.003, area_weight=0.0)
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.shade_smooth_by_angle(angle=np.radians(35))
    return made


def bake(objects, want, size):
    image = bpy.data.images.new(want, size, size, float_buffer=want != "colour")
    image.colorspace_settings.name = "sRGB" if want == "colour" else "Non-Color"
    for name in FINISHES:
        material = finish(name, "colour" if want == "shadow" else want)
        node = material.node_tree.nodes.new("ShaderNodeTexImage")
        node.image = image
        material.node_tree.nodes.active = node
        for ob in objects:
            ob.data.materials[list(FINISHES).index(name)] = material
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples, scene.cycles.use_denoising = (32 if want == "shadow" else 6), False
    if scene.world is None:
        scene.world = bpy.data.worlds.new("bake")
    scene.world.light_settings.distance = .012
    kind = {"colour": "EMIT", "shade": "EMIT", "bumps": "NORMAL", "shadow": "AO"}[want]
    bpy.ops.object.bake(type=kind, margin=6, use_clear=True)
    pixels = np.empty(size * size * 4, np.float32)
    image.pixels.foreach_get(pixels)
    return pixels.reshape(size, size, 4)


def picture(name, pixels, folder, colour=False):
    image = bpy.data.images.new(name, pixels.shape[1], pixels.shape[0])
    image.colorspace_settings.name = "sRGB" if colour else "Non-Color"
    image.pixels.foreach_set(pixels.ravel())
    image.filepath_raw, image.file_format = str(folder / f"{name}.png"), "PNG"
    image.save()
    return image


def main():
    ask = argparse.ArgumentParser()
    ask.add_argument("--size", type=int, default=1024)
    ask.add_argument("--shapes", help="a file with what gun_shapes.cpp prints")
    given = ask.parse_args()
    size = given.size
    objects = meshes(given.shapes)
    maps = {want: bake(objects, want, size) for want in ("colour", "shade", "bumps", "shadow")}
    maps["shade"][..., 0] = .35 + .65 * maps["shadow"][..., 0]  # occlusion, roughness, metal
    with tempfile.TemporaryDirectory() as folder:
        folder = pathlib.Path(folder)
        images = {name: picture(f"Glock17_{name}", maps[name], folder, name == "colour") for name in ("colour", "shade", "bumps")}
        material = bpy.data.materials.new("Glock17")
        material.use_nodes = True
        tree = material.node_tree
        shader = tree.nodes["Principled BSDF"]
        texture = {}
        for name, image in images.items():
            texture[name] = tree.nodes.new("ShaderNodeTexImage")
            texture[name].image = image
        tree.links.new(texture["colour"].outputs[0], shader.inputs["Base Color"])
        parts = tree.nodes.new("ShaderNodeSeparateColor")
        tree.links.new(texture["shade"].outputs[0], parts.inputs[0])
        tree.links.new(parts.outputs[1], shader.inputs["Roughness"])
        tree.links.new(parts.outputs[2], shader.inputs["Metallic"])
        normal = tree.nodes.new("ShaderNodeNormalMap")
        tree.links.new(texture["bumps"].outputs[0], normal.inputs["Color"])
        tree.links.new(normal.outputs[0], shader.inputs["Normal"])
        # Blender's exporter takes the occlusion from a group of this name.
        group = bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree")
        group.interface.new_socket("Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
        node = tree.nodes.new("ShaderNodeGroup")
        node.node_tree = group
        tree.links.new(parts.outputs[0], node.inputs["Occlusion"])
        for ob in objects:
            ob.data.materials.clear()
            ob.data.materials.append(material)
            for p in ob.data.polygons:
                p.material_index = 0
        bpy.ops.object.select_all(action="SELECT")
        bpy.ops.export_scene.gltf(filepath=str(OUT), export_format="GLB", use_selection=True, export_image_format="AUTO", export_yup=True)
    count = {ob.name: len(ob.data.polygons) for ob in objects}
    data = OUT.read_bytes()
    entry = {
        "id": "Weapons/Glock17", "kind": "static_mesh", "title": "Glock 17", "author": "Off Kilter", "licence": "CC0-1.0", "source": "Tools/assets/build_glock.py",
        "changes": "Made by us: the shape of Core/WeaponModels.h with baked steel and polymer",
        "files": [{"path": "Weapons/Glock17.glb", "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)}], "main": "Weapons/Glock17.glb",
        "parts": {name: name for name in PARTS.values() if name != "Glock17"},
        "place": {"scale": 1.0, "yaw_deg": 0, "offset_cm": [0.0, 0.0, 0.0]},
        "triangles": {"whole": sum(count.values()), **{name: n for name, n in count.items() if name != "Glock17"}}, "lods": [1.0, .5], "max_texture": size}
    known = json.loads(MANIFEST.read_text(encoding="utf-8"))
    known = [e for e in known if e["id"] != entry["id"]] + [entry]
    MANIFEST.write_text(json.dumps(known, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"Glock17: {sum(count.values())} triangles, {len(data) / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
