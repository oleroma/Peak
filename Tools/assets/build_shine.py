"""Makes the pictures that M_Room, M_LitPane, M_Glass and M_Paint read: rooms behind windows, what is on screens, and the
dirt on glass. Everything in them is drawn here or comes from the project's own CC0 models, so the result is CC0 too.

    g++ -std=c++20 -O1 -I Source/Peak Tools/assets/furniture.cpp -o furniture && mkdir props && ./furniture props
    python Tools/assets/build_shine.py rooms props [number ...]    needs Blender's module (pip install bpy)
    python Tools/assets/build_shine.py sheet                       joins the rooms to Assets/Built/Shine/Rooms.png
    python Tools/assets/build_shine.py screens                     Screens.png
    python Tools/assets/build_shine.py smudges                     Smudges.png

A room is seen from a point in front of its open side, 1.5 times as far away as the room is deep. Red, green and blue are
light / (1 + light), so that a lamp keeps its brightness, and alpha is how deep in the room a point lies, from 0.02 to 1.
Content/Python/peak_shine.py walks along the line of sight until it meets that depth. Eight flats of 4.2 x 2.7 x 4.2 m fill the
upper half, four shops of 7 x 3 x 6 m the lower one.
"""
import math
import pathlib
import random
import re
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = ROOT / "Assets" / "Built" / "Shine"
WORK = ROOT / "Saved" / "Shine"
FLAT, SHOP = (4.2, 2.7, 4.2), (7.0, 3.0, 6.0)
BACK = 1.5  # how far in front of the room the eye stands, in depths of the room


def kinds():
    code = (ROOT / "Source" / "Peak" / "Core" / "PropModels.h").read_text(encoding="utf-8")
    body = re.sub(r"//.*", "", re.search(r"enum class PropKind : uint8_t\s*\{(.*?)\};", code, re.S).group(1))
    return {name.strip(): index for index, name in enumerate(body.split(",")) if name.strip()}


# --- Rooms ---------------------------------------------------------------------------------------------------------

# By PropFinish: colour, roughness, metal, or None for the paint of the placement
FINISH = [None, ((.23, .12, .055), .45, 0), ((.075, .038, .02), .35, 0), ((.3, .31, .33), .35, .9), ((.6, .6, .62), .15, 1), ((.014, .014, .016), .4, 0),
          ((.6, .59, .56), .4, 0), ((.13, .13, .15), .95, 0), ((.55, .52, .45), .9, 0), ((.01, .012, .014), .05, 0), ((.8, .9, .88), .02, -1), ((.045, .11, .03), .55, 0),
          ((.03, .021, .014), 1, 0), ((.3, .285, .265), .9, 0), ((.05, .034, .027), .9, .2), ((.4, .02, .015), .3, 0), ((4, 3, 2), 1, -2), ((.1, 1.1, .4), 1, -2),
          ((.6, .58, .54), .2, 0), ((.33, .31, .275), 1, 0)]


class Stage:
    """One room in Blender: the window at y = 0, the room behind it towards +y, metres."""

    def __init__(self, props, size, seed):
        import bpy
        self.bpy, self.props, self.size, self.pick = bpy, pathlib.Path(props), size, random.Random(seed)
        bpy.ops.wm.read_factory_settings(use_empty=True)
        self.scene, self.kinds, self.meshes, self.looks = bpy.context.scene, kinds(), {}, {}
        self.scene.world = bpy.data.worlds.new("Night")

    def look(self, colour, rough=.6, metal=0.0, glow=0.0, picture=None, scale=None, bump=0.0):
        key = (colour, rough, metal, glow, picture, scale)
        if key in self.looks:
            return self.looks[key]
        material = self.bpy.data.materials.new("m")
        material.use_nodes = True
        nodes, links = material.node_tree.nodes, material.node_tree.links
        shade = nodes["Principled BSDF"]
        shade.inputs["Base Color"].default_value = (*colour, 1)
        shade.inputs["Roughness"].default_value = rough
        shade.inputs["Metallic"].default_value = max(metal, 0)
        if metal == -1:
            shade.inputs["Transmission Weight"].default_value = 1.0
        if metal == -2:
            shade.inputs["Emission Color"].default_value = (*colour, 1)
            shade.inputs["Emission Strength"].default_value = glow or 1.0
        if picture:
            image = nodes.new("ShaderNodeTexImage")
            image.image = self.bpy.data.images.load(str(picture), check_existing=True)
            links.new(image.outputs[0], shade.inputs["Base Color"])
            if metal == -2:
                links.new(image.outputs[0], shade.inputs["Emission Color"])
        if scale:  # boards, tiles or bricks: (kind, length, height, second colour)
            kind, long, high, other = scale
            place, brick = nodes.new("ShaderNodeTexCoord"), nodes.new("ShaderNodeTexBrick")
            brick.inputs["Color1"].default_value, brick.inputs["Color2"].default_value = (*colour, 1), (*other, 1)
            brick.inputs["Mortar"].default_value = (*[c * (0.35 if kind == "boards" else 0.7) for c in colour], 1)
            brick.inputs["Scale"].default_value, brick.inputs["Brick Width"].default_value, brick.inputs["Row Height"].default_value = 1.0, long, high
            brick.inputs["Mortar Size"].default_value, brick.offset = 0.004 if kind == "boards" else 0.006, 0.37 if kind == "boards" else 0.0
            noise = nodes.new("ShaderNodeTexNoise")
            noise.inputs["Scale"].default_value = 7.0
            mix = nodes.new("ShaderNodeMix")
            mix.data_type, mix.blend_type = "RGBA", "MULTIPLY"
            mix.inputs["Factor"].default_value = 0.5
            links.new(place.outputs["Object"], brick.inputs["Vector"])
            links.new(place.outputs["Object"], noise.inputs["Vector"])
            links.new(brick.outputs["Color"], mix.inputs[6])
            links.new(noise.outputs["Fac"], mix.inputs[7])
            links.new(mix.outputs[2], shade.inputs["Base Color"])
        self.looks[key] = material
        return material

    def box(self, low, high, look, bevel=0.0, name="box"):
        bpy = self.bpy
        mesh = bpy.data.meshes.new(name)
        x0, y0, z0, x1, y1, z1 = *low, *high
        at = [(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
        mesh.from_pydata(at, [], [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)])
        mesh.uv_layers.new()
        mesh.materials.append(look)
        thing = bpy.data.objects.new(name, mesh)
        self.scene.collection.objects.link(thing)
        if bevel:
            soft = thing.modifiers.new("soft", "BEVEL")
            soft.width, soft.segments = bevel, 3
            for face in mesh.polygons:
                face.use_smooth = True
        return thing

    def picture(self, path, low, high, axis="y", glow=0.0):
        """A flat picture that faces the window (axis y) or, on a side wall, across the room (x)."""
        bpy = self.bpy
        mesh = bpy.data.meshes.new("picture")
        (x0, y0, z0), (x1, y1, z1) = low, high
        at = [(x0, y0, z0), (x1, y1, z0), (x1, y1, z1), (x0, y0, z1)]
        mesh.from_pydata(at, [], [(0, 1, 2, 3)])
        layer = mesh.uv_layers.new()
        for corner, uv in zip(layer.data, ((0, 0), (1, 0), (1, 1), (0, 1))):
            corner.uv = uv
        mesh.materials.append(self.look((1, 1, 1), .5, -2 if glow else 0, glow, path))
        thing = bpy.data.objects.new("picture", mesh)
        self.scene.collection.objects.link(thing)
        return thing

    def prop(self, kind, x, y, turn=0.0, z=0.0, paint=(.4, .39, .37), rough=.6, scale=(1, 1, 1), glow=0.0):
        """With turn 0 its front looks at the window and its back at the far wall. A glow lights its paint, as in a lamp shade."""
        bpy = self.bpy
        if kind not in self.meshes:
            words = (self.props / f"{self.kinds[kind]:03d}.txt").read_text().split()
            count, sections = int(words[0]), int(words[1])
            points = np.array(words[2:2 + 6 * count], float).reshape(-1, 6)
            at, faces, slots = 2 + 6 * count, [], []
            for _ in range(sections):
                slot, much = int(words[at]), int(words[at + 1])
                index = np.array(words[at + 2:at + 2 + much], int).reshape(-1, 3)
                faces.append(index[:, ::-1])
                slots += [slot] * len(index)
                at += 2 + much
            self.meshes[kind] = (points, np.concatenate(faces), slots)
        points, faces, slots = self.meshes[kind]
        mesh = bpy.data.meshes.new(kind)
        mesh.from_pydata([(p[0] * .01, -p[1] * .01, p[2] * .01) for p in points], [], faces.tolist())
        used = sorted(set(slots))
        for slot in used:
            if FINISH[slot] is None:
                mesh.materials.append(self.look(tuple(paint), rough, -2 if glow else 0, glow))
            else:
                colour, hard, metal = FINISH[slot]
                mesh.materials.append(self.look(colour, hard, metal))
        mesh.polygons.foreach_set("material_index", [used.index(slot) for slot in slots])
        mesh.polygons.foreach_set("use_smooth", [True] * len(faces))
        mesh.normals_split_custom_set_from_vertices([(p[3], -p[4], p[5]) for p in points])
        thing = bpy.data.objects.new(kind, mesh)
        thing.location, thing.rotation_euler, thing.scale = (x, y, z), (0, 0, math.radians(turn)), scale
        thing.visible_shadow = not glow  # light passes through the cloth of a shade
        self.scene.collection.objects.link(thing)
        return thing

    def turned(self, x, y, z, rings, deep, look):
        """A body of rings (height, radius), flatter from front to back by the factor deep."""
        angles = np.linspace(0, 2 * math.pi, 28, endpoint=False)
        points = [(radius * math.cos(a), radius * deep * math.sin(a), high) for high, radius in rings for a in angles]
        faces = [(28 * r + n, 28 * r + (n + 1) % 28, 28 * r + 28 + (n + 1) % 28, 28 * r + 28 + n) for r in range(len(rings) - 1) for n in range(28)]
        mesh = self.bpy.data.meshes.new("turned")
        mesh.from_pydata(points, [], faces)
        mesh.polygons.foreach_set("use_smooth", [True] * len(faces))
        mesh.materials.append(look)
        thing = self.bpy.data.objects.new("turned", mesh)
        thing.location = (x, y, z)
        self.scene.collection.objects.link(thing)

    def lamp(self, x, y, z, watts, colour=(1, 1, 1), radius=.05, kind="POINT", size=None):
        data = self.bpy.data.lights.new("lamp", kind)
        data.energy, data.color = watts, colour
        if kind == "AREA":
            data.shape, data.size, data.size_y = "RECTANGLE", *size
        else:
            data.shadow_soft_size = radius
        thing = self.bpy.data.objects.new("lamp", data)
        thing.location = (x, y, z)
        thing.visible_camera = False
        self.scene.collection.objects.link(thing)
        return thing

    def shell(self, walls, floor, ceiling=(.72, .71, .68), side=None, skirting=(.55, .53, .5), door=None):
        wide, high, deep = self.size
        w = wide / 2
        plain = lambda colour: self.look(colour, .85)  # noqa: E731
        self.box((-w - .1, -.1, -.1), (w + .1, deep + .1, 0), floor)
        self.box((-w - .1, -.1, high), (w + .1, deep + .1, high + .1), plain(ceiling))
        self.box((-w - .1, deep, 0), (w + .1, deep + .1, high), walls if hasattr(walls, "name") else plain(walls))
        for sign in (-1, 1):
            x = sign * w
            self.box((min(x, x + sign * .1), -.1, 0), (max(x, x + sign * .1), deep, high), plain(side or (walls if not hasattr(walls, "name") else (.5, .48, .44))))
            self.box((min(x, x - sign * .015), 0, 0), (max(x, x - sign * .015), deep, .08), plain(skirting))
        self.box((-w, deep - .015, 0), (w, deep, .08), plain(skirting))
        front = self.box((-w - .1, -.12, 0), (w + .1, -.02, high), plain((.6, .58, .55)))  # closes the room for the light, not for the eye
        front.visible_camera = False
        if door is not None:  # a door in the far wall
            self.box((door - .46, deep - .03, 0), (door + .46, deep, 2.08), self.look((.62, .6, .56), .45))
            self.box((door - .4, deep - .045, .02), (door + .4, deep - .02, 2.02), self.look((.55, .52, .47), .4), .01)
            self.box((door + .28, deep - .1, 1.0), (door + .36, deep - .045, 1.03), self.look((.6, .6, .62), .2, 1))

    def render(self, path, width, height, samples):
        bpy, scene = self.bpy, self.scene
        _, _, deep = self.size
        wide, high = self.size[:2]
        data = bpy.data.cameras.new("eye")
        eye = bpy.data.objects.new("eye", data)
        scene.collection.objects.link(eye)
        scene.camera = eye
        eye.location, eye.rotation_euler = (0, -BACK * deep, high / 2), (math.pi / 2, 0, 0)
        # The open side of the room fills the picture exactly, whatever its shape.
        data.sensor_fit, data.sensor_width = "HORIZONTAL", 36
        data.lens = 36 * BACK * deep / wide
        data.clip_start = BACK * deep - .001
        scene.render.resolution_x, scene.render.resolution_y, scene.render.resolution_percentage = width, height, 100
        scene.render.pixel_aspect_x, scene.render.pixel_aspect_y = (1, (high / height) / (wide / width)) if high / height >= wide / width else ((wide / width) / (high / height), 1)
        scene.render.engine = "CYCLES"
        scene.render.threads_mode, scene.render.threads = "FIXED", 2
        cycles = scene.cycles
        cycles.device, cycles.samples, cycles.use_denoising, cycles.max_bounces = "CPU", samples, True, 6
        cycles.sample_clamp_indirect, cycles.caustics_reflective, cycles.caustics_refractive = 4, False, False
        scene.render.image_settings.file_format, scene.render.image_settings.color_depth = "OPEN_EXR", "32"
        scene.view_settings.view_transform = "Raw"
        scene.render.filepath = str(path) + "_light.exr"
        bpy.ops.render.render(write_still=True)
        # The same view again, with everything painted in the colour of its depth.
        paint = bpy.data.materials.new("depth")
        paint.use_nodes = True
        nodes, links = paint.node_tree.nodes, paint.node_tree.links
        nodes.clear()
        place, split, glow, out = (nodes.new(kind) for kind in ("ShaderNodeNewGeometry", "ShaderNodeSeparateXYZ", "ShaderNodeEmission", "ShaderNodeOutputMaterial"))
        links.new(place.outputs["Position"], split.inputs[0])
        links.new(split.outputs["Y"], glow.inputs["Color"])
        links.new(glow.outputs[0], out.inputs[0])
        bpy.context.view_layer.material_override = paint
        cycles.samples, cycles.use_denoising, cycles.pixel_filter_type, cycles.filter_width = 1, False, "BOX", .01
        scene.render.filepath = str(path) + "_depth.exr"
        bpy.ops.render.render(write_still=True)
        light, depth = (self.read(f"{path}_{name}.exr") for name in ("light", "depth"))
        np.savez_compressed(str(path) + ".npz", light=light[..., :3].astype(np.float32), depth=np.clip(depth[..., 0] / deep, 0, 1).astype(np.float32))
        return light

    def read(self, path):
        image = self.bpy.data.images.load(str(path), check_existing=False)
        image.colorspace_settings.name = "Non-Color"
        wide, high = image.size
        data = np.empty(wide * high * 4, np.float32)
        image.pixels.foreach_get(data)
        return data.reshape(high, wide, 4)[::-1]


ART = ROOT / "Assets" / "Built" / "Props"


def art(name):
    return ART / f"Picture{name}" / f"Picture{name}_color.jpg"


def boards(stage, colour=(.27, .15, .075), other=(.2, .105, .05)):
    return stage.look(colour, .35, scale=("boards", 1.2, .12, other))


def tiles(stage, colour=(.5, .48, .44), other=(.46, .44, .4), size=.3, rough=.2):
    return stage.look(colour, rough, scale=("tiles", size, size, other))


def frame(s, x, z, wide, high, tone, picture, y=None):
    """A framed print on the far wall. The colours are its own, no two rooms share one."""
    y = s.size[2] if y is None else y
    s.box((x - wide / 2 - .03, y - .03, z - high / 2 - .03), (x + wide / 2 + .03, y, z + high / 2 + .03), s.look(tone, .4))
    s.box((x - wide / 2, y - .034, z - high / 2), (x + wide / 2, y - .03, z + high / 2), s.look((.75, .73, .68), .8))
    s.box((x - wide * .36, y - .037, z - high * .36), (x + wide * .36, y - .034, z + high * .36), s.look(picture, .7))
    s.box((x - wide * .3, y - .039, z - high * .1), (x + wide * .1, y - .037, z + high * .3), s.look(tuple(c * .45 for c in picture), .7))


def sill(s, *things):
    """What stands on the window sill, right behind the pane."""
    s.box((-1.2, .02, .82), (1.2, .24, .85), s.look((.62, .6, .57), .4), .005)
    for thing, x in things:
        if thing == "plant":
            s.prop("Plant", x, .15, s.pick.uniform(0, 360), .85, scale=(.42, .42, .42))
        elif thing == "cactus":
            s.box((x - .05, .08, .85), (x + .05, .18, .94), s.look((.35, .14, .07), .8), .01)
            s.box((x - .025, .105, .94), (x + .025, .155, 1.12), s.look((.05, .12, .05), .8), .02)
        elif thing == "books":
            for n in range(5):
                s.box((x + n * .035, .07, .85), (x + n * .035 + .03, .2, .85 + s.pick.uniform(.17, .24)), s.look(s.pick.choice(((.3, .05, .04), (.05, .1, .2), (.4, .35, .25), (.08, .16, .1))), .7))
        elif thing == "vase":
            s.prop("Bottle", x, .14, 0, .85, paint=(.1, .16, .2), rough=.15, scale=(1.7, 1.7, .8))
        elif thing == "lamp":
            s.prop("TableLamp", x, .14, 0, .85, paint=(1, .78, .55), glow=2.2, scale=(.75, .75, .75))
            s.lamp(x, .14, 1.12, 7, (1, .85, .7), .05)
        elif thing == "mug":
            s.prop("Mug", x, .13, 40, .85, paint=(.4, .1, .05), rough=.2)


def rug(s, x, y, wide, deep, colour):
    s.box((x - wide / 2, y - deep / 2, 0), (x + wide / 2, y + deep / 2, .012), s.look(colour, 1), .004)
    s.box((x - wide / 2 + .12, y - deep / 2 + .12, .012), (x + wide / 2 - .12, y + deep / 2 - .12, .0135), s.look(tuple(c * 1.6 for c in colour), 1))


def living(s):
    s.shell((.52, .47, .38), boards(s), door=1.55)
    rug(s, -.1, 2.3, 2.2, 1.6, (.16, .05, .04))
    s.prop("Sofa", -.55, 4.15, 0, paint=(.12, .13, .16), rough=.95)
    s.prop("Pillow", -1.1, 3.75, 20, .45, paint=(.45, .2, .05), rough=.9)
    s.prop("Table", -.4, 2.35, 0, scale=(.65, .7, .58), paint=(.2, .11, .05))
    s.prop("Mug", -.2, 2.3, 60, .43, paint=(.6, .58, .5))
    s.prop("Bookcase", -2.1, 2.4, 90, scale=(1, 1, 1), paint=(.23, .12, .055))
    s.prop("Television", 2.05, 2.3, -90, .55)
    s.prop("Sideboard", 2.08, 2.3, -90, paint=(.55, .53, .5))
    s.prop("FloorLamp", -1.75, 3.75, 0, paint=(1, .8, .58), glow=2.6)
    s.lamp(-1.75, 3.75, 1.42, 26, (1, .9, .8), .07)
    s.prop("Plant", 1.7, 3.75, 30)
    frame(s, -.6, 1.75, .9, .6, (.05, .04, .035), (.32, .36, .3))
    frame(s, .35, 1.7, .4, .5, (.4, .28, .12), (.42, .3, .2))
    sill(s, ("plant", -.35), ("books", .2))


def bedroom(s):
    s.shell((.34, .39, .42), boards(s, (.36, .27, .18), (.3, .22, .14)))
    s.prop("Bed", .15, 4.15, 0, paint=(.5, .48, .45), rough=.9)
    s.prop("Pillow", -.25, 3.9, 0, .55, paint=(.6, .58, .54), rough=.9)
    s.prop("NightTable", -1.15, 4.1, 0)
    s.prop("TableLamp", -1.15, 3.95, 0, .5, paint=(1, .76, .5), glow=2.4)
    s.lamp(-1.15, 3.95, .86, 15, (1, .88, .74), .06)
    s.prop("NightTable", 1.45, 4.1, 0)
    s.prop("Cupboard", 2.08, 2.1, -90, paint=(.5, .46, .38), rough=.5)
    s.prop("WallMirror", -2.09, 2.6, 90, .1)
    frame(s, .15, 1.75, 1.1, .5, (.55, .53, .5), (.2, .27, .33))
    s.prop("DiningChair", -1.6, 1.6, 60)
    s.box((-1.85, 1.35, .47), (-1.4, 1.8, .55), s.look((.3, .07, .09), .95), .03)  # clothes over the chair
    rug(s, -1.0, 2.6, 1.0, 1.8, (.25, .23, .2))
    sill(s, ("vase", .4), ("lamp", -.45))


def kitchen(s):
    s.shell((.62, .6, .52), tiles(s, (.42, .3, .2), (.38, .27, .18), .33))
    s.box((-2.1, 4.17, .9), (2.1, 4.19, 1.5), tiles(s, (.66, .66, .62), (.62, .62, .58), .15, .15))
    for x in (-1.5, -.9, -.3, .3):
        s.prop("KitchenUnit", x, 4.18, 0, paint=(.5, .52, .48), rough=.35)
    for x in (-1.5, -.9, .3):
        s.prop("WallUnit", x, 4.18, 0, paint=(.5, .52, .48), rough=.35)
    s.prop("Sink", -.9, 4.18, 0)
    s.prop("Pot", .25, 3.85, 20, .9)
    s.prop("Fridge", 1.2, 4.18, 0)
    s.prop("Table", -.1, 2.0, 0, scale=(.75, 1, 1), paint=(.35, .2, .1))
    s.prop("DiningChair", -.9, 2.0, -90)
    s.prop("DiningChair", .75, 2.05, 100)
    s.prop("DiningChair", .0, 2.75, 5)
    s.prop("PlaceSetting", -.3, 1.95, 0, .75)
    s.prop("Bottle", .15, 2.05, 0, .75, paint=(.02, .06, .02), rough=.1)
    s.prop("WineGlass", .05, 1.9, 0, .75)
    s.prop("PendantLamp", -.1, 2.0, 0, 2.7, paint=(1, .95, .85), glow=6)
    s.lamp(-.1, 2.0, 1.56, 26, (1, .95, .88), .05)
    s.lamp(-.6, 3.95, 1.45, 9, (1, 1, 1), kind="AREA", size=(1.6, .06))
    s.prop("WallClock", 1.65, 4.19, 0, .0)
    sill(s, ("cactus", -.5), ("plant", .1), ("mug", .5))


def dining(s):
    s.shell((.36, .20, .15), boards(s, (.17, .085, .04), (.13, .06, .03)), side=(.40, .25, .19), door=-1.5)
    s.prop("Sideboard", .5, 4.17, 0, paint=(.09, .045, .022))
    s.prop("TableLamp", 1.0, 3.95, 0, .8, paint=(1, .72, .45), glow=1.8)
    s.lamp(1.0, 3.95, 1.16, 8, (1, .85, .7), .06)
    s.prop("ClothTable", 0, 2.1, 0, paint=(.6, .58, .54), rough=.9)
    for x, y, turn in ((-.95, 2.1, -90), (.95, 2.15, 85), (0, 3.05, 0), (.05, 1.2, 175)):
        s.prop("DiningChair", x, y, turn)
    s.prop("Candle", -.1, 2.05, 0, .75)
    s.prop("PendantLamp", 0, 2.1, 0, 2.75, paint=(1, .9, .75), glow=6)
    s.lamp(0, 2.1, 1.6, 24, (1, .9, .78), .06)
    frame(s, .5, 1.75, 1.2, .75, (.45, .32, .12), (.25, .2, .1))
    frame(s, -.55, 1.8, .35, .45, (.45, .32, .12), (.3, .28, .25))
    s.prop("Bookcase", 2.08, 3.1, -90)
    sill(s, ("vase", -.4), ("plant", .45))


def study(s):
    s.shell((.55, .54, .5), s.look((.14, .15, .17), 1))
    s.prop("Desk", -.6, 3.1, 180, paint=(.4, .3, .2))
    s.prop("Computer", -.6, 3.1, 180)
    s.box((-.88, 2.94, .89), (-.32, 2.946, 1.2), s.look((.5, .7, 1), .5, -2, 1.6))
    s.prop("OfficeChair", -.55, 3.8, 190)
    s.prop("Bookcase", .9, 4.17, 0)
    s.prop("Bookcase", 2.08, 2.6, -90)
    s.prop("Filing", -1.75, 4.17, 0, paint=(.3, .31, .32))
    s.box((-.5, 1.9, 2.62), (.5, 2.2, 2.7), s.look((1, 1, 1), .5, -2, 5.0))
    s.lamp(0, 2.05, 2.6, 42, (1, 1, 1), kind="AREA", size=(1.0, .28))
    frame(s, -.55, 1.8, .8, .55, (.03, .03, .03), (.5, .5, .5))
    s.prop("Carton", 1.55, 1.3, 25, paint=(.27, .17, .085), scale=(.45, .4, .35))
    sill(s, ("books", -.6), ("cactus", .5))


def television(s):
    """Nobody switched the set off. It is the only light."""
    s.shell((.45, .42, .36), boards(s, (.2, .13, .08), (.16, .1, .06)), door=1.5)
    s.prop("Sofa", -2.05, 2.5, 90, paint=(.2, .12, .07), rough=.95)
    s.prop("Table", -.7, 2.5, 90, scale=(.6, .7, .58), paint=(.12, .07, .035))
    s.prop("Sideboard", .2, 4.17, 0, paint=(.1, .06, .03))
    s.prop("Television", .2, 3.98, 0, .78)
    s.box((-.42, 3.94, .9), (.82, 3.945, 1.58), s.look((.55, .75, 1), .5, -2, 5.5))
    s.box((-.2, 3.935, 1.0), (.3, 3.94, 1.45), s.look((1, .55, .3), .5, -2, 4.0))
    s.lamp(.2, 3.85, 1.25, 26, (.62, .8, 1), kind="AREA", size=(1.2, .7)).rotation_euler = (math.pi / 2, 0, math.pi)
    s.prop("Armchair", 1.4, 1.9, -60, paint=(.14, .05, .04), rough=.95)
    s.prop("Plant", 1.75, 3.7, 0)
    frame(s, -1.3, 1.75, .6, .8, (.2, .12, .05), (.3, .32, .28))
    sill(s, ("plant", -.5), ("vase", .5))


def nursery(s):
    s.shell((.62, .55, .3), s.look((.3, .33, .36), 1))
    s.prop("Bed", -1.2, 4.15, 0, paint=(.15, .3, .45), rough=.9, scale=(.62, .8, .9))
    s.prop("Bookcase", .3, 4.17, 0, paint=(.6, .59, .56))
    s.prop("Table", 1.55, 2.6, 90, scale=(.6, .8, .9), paint=(.6, .58, .52))
    s.prop("DiningChair", 1.0, 2.6, -80)
    for n, colour in enumerate(((.5, .05, .04), (.05, .2, .45), (.55, .4, .05), (.06, .3, .1), (.5, .05, .04))):
        x, y = s.pick.uniform(-.8, .9), s.pick.uniform(1.0, 2.6)
        s.box((x, y, 0), (x + .11, y + .11, .11), s.look(colour, .4), .006)
    rug(s, 0, 2.1, 2.0, 1.4, (.1, .2, .28))
    ball = s.prop("Bulb", 0, 2.1, 0, 2.25, paint=(1, .92, .78), glow=3.6, scale=(4.2, 4.2, 4.2))
    ball.visible_shadow = False
    s.box((-.004, 2.096, 2.3), (.004, 2.104, 2.7), s.look((.5, .5, .5), .5))
    s.lamp(0, 2.1, 2.2, 34, (1, .95, .86), .14)
    for n in range(7):  # paper flags on a line
        x = -1.4 + n * .45
        s.box((x, 4.14, 2.1 - .12 * math.sin(n / 6 * math.pi)), (x + .2, 4.15, 2.28 - .12 * math.sin(n / 6 * math.pi)), s.look(((.5, .06, .05), (.6, .45, .06), (.06, .25, .5), (.08, .35, .12))[n % 4], .8))
    sill(s, ("cactus", .1), ("books", -.7))


def moving(s):
    """Half unpacked, with a bare bulb."""
    s.shell((.6, .58, .54), boards(s, (.32, .2, .11), (.27, .16, .085)), door=-1.4)
    for x, y, z, turn, size in ((1.4, 3.8, 0, 5, (.6, .5, .45)), (1.35, 3.75, .45, -8, (.5, .45, .4)), (.7, 3.9, 0, 12, (.55, .45, .4)), (1.5, 3.0, 0, 30, (.5, .5, .5)), (-.3, 3.9, 0, -4, (.6, .45, .5)), (-.25, 3.85, .5, 9, (.45, .4, .35)), (.3, 2.4, 0, 40, (.5, .4, .35))):
        s.prop("Carton", x, y, turn, z, paint=(.3, .19, .095), rough=.9, scale=size)
    s.prop("DiningChair", -.9, 2.5, 35)
    s.box((-2.09, 1.8, 0), (-1.95, 3.6, 1.0), s.look((.35, .36, .4), .95), .04)  # a mattress against the wall
    s.prop("Bulb", 0, 2.1, 0, 2.2, paint=(1, .9, .75), glow=14, scale=(1.2, 1.2, 1.2))
    s.box((-.004, 2.096, 2.28), (.004, 2.104, 2.7), s.look((.02, .02, .02), .5))
    s.lamp(0, 2.1, 2.14, 34, (1, .93, .84), .03)
    s.prop("FloorLamp", 1.75, 1.7, 0, paint=(.5, .48, .42))
    sill(s, ("mug", -.2))


def panels(s, places, watts=30, glow=5.0, wide=1.2, deep=.3):
    high = s.size[1]
    for x, y in places:
        s.box((x - wide / 2, y - deep / 2, high - .03), (x + wide / 2, y + deep / 2, high), s.look((1, 1, 1), .5, -2, glow))
        s.lamp(x, y, high - .05, watts, (1, 1, 1), kind="AREA", size=(wide, deep))


def grocer(s):
    s.shell((.55, .56, .53), tiles(s, (.55, .54, .5), (.52, .51, .47), .4, .15), side=(.5, .5, .47))
    for y in (2.2, 3.7):
        for x in (-1.75, 1.6):
            s.prop("ShopShelf", x, y, 90 if x < 0 else 90, scale=(.85, 1, 1))
    s.prop("ShopShelf", 0, 5.6, 0, scale=(1.1, 1, 1))
    s.prop("ShopShelf", -3.3, 3.2, 90)
    for n in range(3):  # coolers along the right wall
        y = 1.6 + n * 1.25
        s.box((2.75, y, 0), (3.48, y + 1.2, 2.1), s.look((.4, .41, .42), .35), .02)
        s.box((2.735, y + .06, .25), (2.745, y + 1.14, 1.98), s.look((.75, .88, 1), .3, -2, 1.7))
        for shelf in range(4):
            for item in range(8):
                z = .3 + shelf * .42
                s.box((2.68, y + .1 + item * .13, z), (2.734, y + .19 + item * .13, z + s.pick.uniform(.14, .28)), s.look(s.pick.choice(((.5, .05, .04), (.05, .25, .1), (.6, .5, .1), (.1, .15, .5), (.6, .6, .58))), .35))
    s.prop("Till", 1.6, .95, 180, scale=(1.1, 1.1, 1))
    s.prop("Carton", -.2, 1.5, 20, scale=(.5, .4, .35), paint=(.3, .19, .095))
    panels(s, [(x, y) for x in (-1.75, 0, 1.75) for y in (1.4, 3.2, 5.0)], 24)
    s.box((-1.3, 5.9, 2.35), (1.3, 5.95, 2.8), s.look((.06, .3, .12), .5, -2, .9))


def boutique(s):
    s.shell((.5, .43, .36), boards(s, (.33, .22, .13), (.28, .18, .1)), side=(.52, .46, .4), door=2.6)
    cloth = ((.05, .06, .09), (.3, .05, .06), (.45, .42, .36), (.12, .16, .12), (.35, .22, .08), (.08, .08, .08), (.4, .28, .28))
    for wall, x in ((90, -3.35), (-90, 3.35)):  # clothes on rails along both sides
        for y0 in (1.3, 3.3):
            s.box((x - .015, y0, 1.6), (x + .015, y0 + 1.6, 1.63), s.look((.5, .5, .52), .2, 1))
            y = y0 + .05
            while y < y0 + 1.5:
                thick, long = s.pick.uniform(.03, .07), s.pick.uniform(.7, 1.1)
                s.box((x - .22, y, 1.58 - long), (x + .22, y + thick, 1.56), s.look(s.pick.choice(cloth), .95), .012)
                y += thick + s.pick.uniform(.01, .05)
    for x in (-1.3, .3):
        s.prop("Table", x, 2.9, 0, scale=(.8, .9, 1), paint=(.45, .33, .22))
        for n in range(4):
            for m in range(s.pick.randint(2, 5)):
                s.box((x - .55 + n * .29, 2.7, .75 + m * .04), (x - .32 + n * .29, 3.0, .785 + m * .04), s.look(s.pick.choice(cloth), .95), .01)
    for x, y, colour in ((-1.9, .75, (.3, .05, .06)), (-.95, .85, (.45, .42, .36)), (1.4, .8, (.05, .06, .09))):  # on their stands in the window
        s.box((x - .16, y - .16, .02), (x + .16, y + .16, .05), s.look((.5, .5, .52), .2, 1), .01)
        s.box((x - .012, y - .012, .05), (x + .012, y + .012, .9), s.look((.5, .5, .52), .2, 1))
        s.turned(x, y, .82, ((0, .17), (.02, .19), (.14, .2), (.26, .165), (.36, .145), (.5, .175), (.6, .185), (.7, .15), (.75, .075), (.8, .06)), .72, s.look(colour, .95))
        s.turned(x, y, .42, ((0, .29), (.02, .3), (.2, .25), (.42, .17)), .75, s.look(colour, .95))  # its skirt
        s.turned(x, y, 1.62, ((0, .06), (.03, .05), (.05, .012), (.07, 0)), .9, s.look((.2, .1, .045), .4))
    s.prop("Reception", 1.9, 4.8, 0, paint=(.5, .48, .44), scale=(.9, 1, 1))
    s.box((-.6, 5.93, .3), (.4, 5.97, 2.1), s.look((.8, .82, .82), .02, 1))
    s.box((-2.4, 5.94, 2.05), (-1.0, 5.97, 2.35), s.look((1, .85, .65), .5, -2, 2.0))
    for x in (-2.2, -.7, .8, 2.3):  # small spots in the ceiling
        for y in (.9, 2.9, 4.8):
            s.box((x - .05, y - .05, 2.985), (x + .05, y + .05, 3.0), s.look((1, .95, .85), .5, -2, 14))
            light = s.lamp(x, y, 2.96, 46, (1, .93, .84), .04, "SPOT")
            light.data.spot_size, light.data.spot_blend = 1.5, .8


def cafe(s):
    s.shell((.16, .2, .17), tiles(s, (.12, .115, .11), (.5, .48, .44), .3, .2), side=(.3, .24, .16), skirting=(.06, .035, .02))
    s.box((-1.9, 4.6, 0), (2.4, 5.2, 1.05), s.look((.2, .1, .045), .4), .01)
    s.box((-1.95, 4.5, 1.05), (2.45, 5.25, 1.1), s.look((.55, .53, .5), .15), .01)
    for z in (1.45, 1.85, 2.25):  # bottles and cups against the lit wall
        s.box((-1.8, 5.75, z), (2.3, 5.98, z + .025), s.look((.2, .1, .045), .5))
        x = -1.7
        while x < 2.2:
            if s.pick.random() < .75:
                s.prop("Bottle", x, 5.85, 0, z + .025, paint=s.pick.choice(((.02, .07, .03), (.09, .035, .01), (.3, .3, .28), (.12, .02, .015))), rough=.1, scale=(1, 1, s.pick.uniform(.8, 1.1)))
            x += s.pick.uniform(.09, .2)
    s.lamp(.2, 5.7, 2.62, 26, (1, .8, .55), kind="AREA", size=(3.6, .08))
    s.box((-1.4, 4.75, 1.1), (-.65, 5.1, 1.5), s.look((.5, .5, .52), .2, 1), .02)  # the coffee machine
    s.box((1.1, 4.62, 1.1), (2.1, 5.1, 1.42), s.look((.8, .85, .8), .05, 0), .01)
    for x, y in ((-2.3, 1.4), (-.7, 1.8), (1.0, 1.3), (2.4, 2.1), (-1.9, 3.1), (1.3, 3.0)):
        s.prop("PedestalTable", x, y, 0, paint=(.3, .16, .07))
        s.prop("DiningChair", x - .62, y + .05, -85 + s.pick.uniform(-15, 15))
        s.prop("DiningChair", x + .62, y, 88 + s.pick.uniform(-15, 15))
        s.prop("Mug", x + .1, y - .08, 30, .75, paint=(.6, .58, .54), rough=.2)
    for x in (-1.6, 0.0, 1.6):
        s.prop("PendantLamp", x, 4.5, 0, 3.0, paint=(1, .75, .45), glow=7)
        s.lamp(x, 4.5, 1.84, 17, (1, .8, .56), .05)
    for x, y in ((-2.3, 1.4), (1.0, 1.3), (-.7, 3.0), (2.4, 2.1)):
        s.prop("PendantLamp", x, y, 0, 3.0, paint=(1, .75, .45), glow=7)
        s.lamp(x, y, 1.84, 15, (1, .8, .56), .05)
    s.box((-3.45, 2.2, 1.2), (-3.42, 3.6, 2.2), s.look((.03, .035, .03), .8))
    for n in range(7):
        s.box((-3.415, 2.35, 1.35 + n * .11), (-3.41, 2.35 + s.pick.uniform(.5, 1.1), 1.375 + n * .11), s.look((.6, .6, .56), .9))


def laundry(s):
    s.shell((.5, .62, .64), tiles(s, (.5, .5, .48), (.32, .42, .45), .3, .15), side=(.55, .64, .65))
    for row, z in enumerate((0, .92)):
        for n in range(8):
            x = -3.1 + n * .78
            s.box((x, 5.3, z), (x + .74, 5.98, z + .9), s.look((.6, .61, .62), .3), .02)
            s.box((x + .06, 5.285, z + .76), (x + .68, 5.3, z + .86), s.look((.05, .06, .08), .3))
            s.box((x + .5, 5.28, z + .79), (x + .62, 5.286, z + .83), s.look((.2, .9, .4) if s.pick.random() < .6 else (1, .25, .1), .5, -2, 2.0))
            for part, colour, out in ((.27, (.5, .5, .52), .0), (.21, (.02, .025, .03), .012)):
                mesh = s.bpy.data.meshes.new("door")
                ring = [(x + .37 + part * math.cos(a), 5.285 - out, z + .4 + part * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 40, endpoint=False)]
                mesh.from_pydata(ring, [], [tuple(range(40))])
                mesh.materials.append(s.look(colour, .15, 1 if out == 0 else 0))
                s.scene.collection.objects.link(s.bpy.data.objects.new("door", mesh))
    for y in (2.4, 3.6):
        s.box((-1.6, y, .4), (1.6, y + .4, .45), s.look((.35, .2, .1), .4), .01)
        for x in (-1.4, 1.4):
            s.box((x - .03, y + .05, 0), (x + .03, y + .35, .4), s.look((.4, .4, .42), .3, 1))
    s.box((-3.48, 1.2, .85), (-2.8, 4.2, .9), s.look((.55, .55, .53), .3), .01)
    s.box((-3.3, 2.0, .9), (-2.9, 2.6, 1.2), s.look((.1, .25, .45), .6), .03)
    s.box((2.9, 2.2, 0), (3.48, 3.0, 1.8), s.look((.15, .25, .4), .4), .02)
    s.box((2.885, 2.3, .8), (2.9, 2.9, 1.6), s.look((.7, .85, 1), .5, -2, 1.6))
    s.prop("Trolley", .9, 1.3, 40, scale=(.8, .8, .8))
    s.prop("WallClock", 0, 5.99, 0, .5)
    panels(s, [(x, y) for x in (-2.0, 0, 2.0) for y in (1.5, 3.6)], 30, 5.5, 1.5, .18)


ROOMS = [living, bedroom, kitchen, dining, study, television, nursery, moving]
SHOPS = [grocer, boutique, cafe, laundry]


def rooms(props, only, width=512, samples=48):
    WORK.mkdir(parents=True, exist_ok=True)
    for index, make in enumerate(ROOMS + SHOPS):
        if only and str(index) not in only and make.__name__ not in only:
            continue
        shop = make in SHOPS
        stage = Stage(props, SHOP if shop else FLAT, 100 + index)
        make(stage)
        light = stage.render(WORK / f"{index:02d}", width * (2 if shop else 1), width, samples)
        print(f"{index} {make.__name__}: middle {np.median(light[..., 1]):.3f}, brightest {light[..., :3].max():.1f}", flush=True)
        preview = np.clip(light[..., :3] / (1 + light[..., :3]), 0, 1) ** (1 / 2.2)
        Image.fromarray((preview * 255).astype(np.uint8)).save(WORK / f"{index:02d}.png")


def encode(linear):
    """sRGB, so that eight bits are enough for the dark parts."""
    return np.where(linear <= .0031308, linear * 12.92, 1.055 * np.maximum(linear, 1e-8) ** (1 / 2.4) - .055)


def sheet():
    picture = np.zeros((2048, 2048, 4))
    for index in range(len(ROOMS) + len(SHOPS)):
        data = np.load(WORK / f"{index:02d}.npz")
        light, depth = np.maximum(data["light"], 0).astype(float), data["depth"].astype(float)
        if index < 8:
            x, y = index % 4 * 512, index // 4 * 512
        else:
            x, y = (index - 8) % 2 * 1024, 1024 + (index - 8) // 2 * 512
        # Every room gives off the same light on average. How much it is in the city, the shader decides.
        light = light * (.30 / max(np.mean(np.minimum(light, 2.0) @ (.3, .59, .11)), 1e-3))
        high, wide = depth.shape
        picture[y:y + high, x:x + wide, :3] = encode(light / (1 + light))
        picture[y:y + high, x:x + wide, 3] = .02 + .98 * depth
    OUT.mkdir(parents=True, exist_ok=True)
    Image.fromarray((np.clip(picture, 0, 1) * 255 + .5).astype(np.uint8)).save(OUT / "Rooms.png", optimize=True)


# --- Screens and posters -------------------------------------------------------------------------------------------

def font(size, kind="LiberationSans-Regular"):
    for folder in ("truetype/liberation", "truetype/dejavu", "opentype/inter", "truetype/jetbrains-mono"):
        for end in (".ttf", ".otf"):
            path = pathlib.Path("/usr/share/fonts") / folder / (kind + end)
            if path.exists():
                return ImageFont.truetype(str(path), size)
    return ImageFont.load_default(size)


BOLD, MONO = "LiberationSans-Bold", "JetBrainsMono-Regular"


def words(pick, count):
    """Text that reads as text from a chair away."""
    stock = "please find the revised plan for the third floor attached before friday we need numbers from every team and a short note on what is still open thanks for the call this morning the lift is out again until monday so use the stairs on the north side budget review moved to two in the large room".split()
    start = pick.randrange(len(stock))
    return " ".join(stock[(start + n) % len(stock)] for n in range(count))


def slope(size, top, bottom):
    ramp = np.linspace(0, 1, size[1])[:, None, None]
    return Image.fromarray((np.array(top) * (1 - ramp) + np.array(bottom) * ramp).repeat(size[0], 1).astype(np.uint8))


def grain(image, amount, seed=1):
    data = np.asarray(image, float) + np.random.default_rng(seed).normal(0, amount, (image.height, image.width, 1))
    return Image.fromarray(np.clip(data, 0, 255).astype(np.uint8))


def desk(draw, title, bar=(38, 84, 140), page=(236, 238, 241)):
    draw.rectangle((0, 0, 1024, 576), fill=page)
    draw.rectangle((0, 0, 1024, 30), fill=bar)
    draw.text((14, 6), title, font=font(16), fill=(235, 240, 246))
    for n in range(3):
        draw.rectangle((924 + n * 34, 11, 936 + n * 34, 20), outline=(220, 228, 238))
    draw.rectangle((0, 546, 1024, 576), fill=(24, 28, 36))
    for n in range(9):
        draw.rounded_rectangle((12 + n * 38, 551, 34 + n * 38, 571), 4, fill=((70, 120, 200), (210, 150, 50), (60, 150, 90), (180, 60, 60), (120, 130, 150))[n % 5])
    draw.text((950, 553), "23:41", font=font(15), fill=(220, 224, 230))


def mail(im, d, k):
    desk(d, "Inbox - 214 unread")
    d.rectangle((0, 30, 170, 546), fill=(222, 226, 232))
    for n, name in enumerate(("Inbox  214", "Drafts  3", "Sent", "Archive", "Junk  58", "Projects", "Building", "Suppliers")):
        d.text((18, 48 + n * 30), name, font=font(16, BOLD if n == 0 else "LiberationSans-Regular"), fill=(40, 50, 66))
    d.rectangle((170, 30, 470, 546), fill=(250, 250, 251))
    for n in range(9):
        y = 40 + n * 56
        if n == 1:
            d.rectangle((170, y - 6, 470, y + 48), fill=(203, 221, 243))
        d.text((184, y), ("M. Ortega", "Facilities", "Lena Brandt", "IT Service", "Reception", "P. Novak", "Canteen", "Security", "HR")[n], font=font(16, BOLD), fill=(30, 34, 40))
        d.text((184, y + 21), words(k, 6)[:38], font=font(14), fill=(96, 102, 112))
    d.text((492, 46), "Re: lifts in the north core", font=font(24, BOLD), fill=(26, 30, 36))
    for n in range(14):
        d.text((492, 96 + n * 27), words(k, 10)[:64] if n % 5 != 4 else "", font=font(16), fill=(58, 62, 70))


def table(im, d, k):
    desk(d, "Costs_2008_final_v7.xls", (32, 104, 66))
    d.rectangle((0, 30, 1024, 84), fill=(228, 231, 228))
    for n in range(16):
        d.rectangle((12 + n * 30, 44, 32 + n * 30, 64), fill=(176, 184, 180))
    for row in range(22):
        y = 84 + row * 21
        if row == 0 or row == 12:
            d.rectangle((0, y, 1024, y + 21), fill=(206, 222, 210))
        d.line((0, y, 1024, y), fill=(202, 206, 204))
        d.text((8, y + 3), str(row + 1), font=font(13), fill=(110, 116, 112))
        for col in range(9):
            x = 40 + col * 108
            d.line((x, 84, x, 546), fill=(212, 216, 214))
            if col == 0:
                d.text((x + 6, y + 2), words(k, 2)[:13], font=font(14), fill=(40, 44, 42))
            elif k.random() < .86:
                text = f"{k.randrange(100, 99999):,}"
                d.text((x + 100 - d.textlength(text, font=font(14)), y + 2), text, font=font(14), fill=(170, 40, 36) if k.random() < .08 else (40, 44, 42))
    d.rectangle((256, 273, 364, 294), outline=(30, 110, 70), width=3)


def code(im, d, k):
    d.rectangle((0, 0, 1024, 576), fill=(24, 27, 33))
    d.rectangle((0, 0, 190, 576), fill=(31, 35, 42))
    for n in range(17):
        d.text((16 + 14 * (n % 3 > 0), 18 + n * 27), words(k, 1) + (".cpp", ".h", "")[n % 3], font=font(14), fill=(150, 158, 170))
    tones = ((198, 120, 221), (97, 175, 239), (152, 195, 121), (229, 192, 123), (171, 178, 191), (224, 108, 117), (92, 99, 112))
    for n in range(26):
        x = 250 + 24 * (abs((n * 7) % 11 - 5) % 4)
        d.text((204, 12 + n * 21), f"{n + 118:3d}", font=font(13, MONO), fill=(82, 90, 104))
        for _ in range(k.randrange(0, 7)):
            word = words(k, 1) + k.choice(("", "(", ");", " =", ",", "->"))
            d.text((x, 12 + n * 21), word, font=font(14, MONO), fill=k.choice(tones))
            x += int(d.textlength(word + " ", font=font(14, MONO)))


def document(im, d, k):
    desk(d, "Minutes of the meeting", (44, 62, 100), (150, 156, 166))
    d.rectangle((230, 48, 794, 546), fill=(248, 248, 246))
    d.text((282, 88), "Minutes, 14 November", font=font(28, BOLD), fill=(28, 30, 34))
    for n in range(17):
        d.text((282, 144 + n * 22), "" if n % 6 == 5 else words(k, 12)[:62], font=font(15, "LiberationSerif-Regular"), fill=(56, 58, 62))


def locked(im, d, k):
    im.paste(slope(im.size, (16, 28, 58), (150, 92, 84)))
    d = ImageDraw.Draw(im)
    for layer, (shade, base, rough) in enumerate((((52, 48, 78), 360, 60), ((30, 32, 56), 420, 46), ((14, 18, 32), 490, 30))):
        ridge = [(x, base - rough * (math.sin(x * .006 + layer * 2) + .5 * math.sin(x * .017 + layer) + .25 * math.sin(x * .05))) for x in range(0, 1030, 6)]
        d.polygon([(0, 576), *ridge, (1024, 576)], fill=shade)
    d.text((60, 380), "23:41", font=font(92), fill=(240, 240, 244))
    d.text((66, 480), "Locked", font=font(26), fill=(224, 224, 232))


def fault(im, d, k):
    d.rectangle((0, 0, 1024, 576), fill=(26, 62, 96))
    for n in range(12):
        d.rounded_rectangle((24 + n // 6 * 84, 20 + n % 6 * 84, 66 + n // 6 * 84, 62 + n % 6 * 84), 6, fill=((80, 130, 190), (200, 190, 120), (90, 160, 110))[n % 3])
        d.text((16 + n // 6 * 84, 66 + n % 6 * 84), words(k, 1)[:8], font=font(12), fill=(220, 226, 236))
    d.rectangle((300, 180, 760, 380), fill=(236, 236, 238), outline=(90, 96, 106))
    d.rectangle((300, 180, 760, 210), fill=(180, 52, 46))
    d.text((314, 186), "Server not responding", font=font(16, BOLD), fill=(250, 240, 240))
    d.ellipse((328, 236, 382, 290), fill=(196, 48, 42))
    d.text((347, 240), "!", font=font(42, BOLD), fill=(250, 250, 250))
    d.text((408, 236), "The connection to the network was lost.", font=font(17), fill=(40, 42, 48))
    d.text((408, 262), "Your last changes are not saved.", font=font(17), fill=(40, 42, 48))
    for x, text in ((520, "Retry"), (640, "Cancel")):
        d.rectangle((x, 326, x + 100, 358), fill=(216, 218, 222), outline=(150, 154, 162))
        d.text((x + 28, 333), text, font=font(16), fill=(40, 42, 48))
    d.rectangle((0, 546, 1024, 576), fill=(20, 24, 32))


def plan(im, d, k):
    d.rectangle((0, 0, 1024, 576), fill=(18, 22, 26))
    for x in range(0, 1024, 32):
        d.line((x, 0, x, 576), fill=(26, 32, 37))
    for y in range(0, 576, 32):
        d.line((0, y, 1024, y), fill=(26, 32, 37))
    d.rectangle((210, 70, 900, 500), outline=(210, 214, 220), width=4)
    for a in ((210, 230, 480, 230), (480, 70, 480, 330), (480, 330, 900, 330), (680, 330, 680, 500), (330, 230, 330, 500)):
        d.line(a, fill=(210, 214, 220), width=3)
    for x, y in ((250, 110), (560, 130), (720, 130), (380, 300), (560, 390), (740, 390)):
        d.rectangle((x, y, x + 96, y + 52), outline=(70, 170, 200), width=2)
        d.text((x + 6, y + 60), f"{k.randrange(12, 48)}.{k.randrange(10, 99)} m2", font=font(14), fill=(200, 170, 70))
    d.line((210, 530, 900, 530), fill=(190, 80, 70), width=2)
    d.rectangle((0, 0, 170, 576), fill=(44, 48, 54))
    for n in range(14):
        d.rectangle((14, 16 + n * 38, 34, 36 + n * 38), fill=k.choice(((200, 80, 70), (70, 170, 200), (200, 170, 70), (160, 164, 170))))
        d.text((46, 17 + n * 38), words(k, 1), font=font(14), fill=(190, 194, 200))


def fires(size, seed):
    """A skyline at night with fires in it, as a camera on a roof sees it."""
    k = random.Random(seed)
    wide, high = size
    im = slope(size, (18, 20, 28), (120, 62, 30))
    d = ImageDraw.Draw(im)
    glow = Image.new("RGB", size)
    g = ImageDraw.Draw(glow)
    spots = [(int(wide * a), int(high * b), int(wide * c)) for a, b, c in ((.24, .66, .10), (.61, .6, .15), (.86, .7, .08))]
    for x, y, r in spots:
        g.ellipse((x - r * 2, y - r * 1.4, x + r * 2, y + r), fill=(200, 84, 18))
        g.ellipse((x - r, y - r * .8, x + r, y + r * .5), fill=(255, 176, 70))
    im = Image.fromarray(np.clip(np.asarray(im, float) + np.asarray(glow.filter(ImageFilter.GaussianBlur(wide // 22)), float), 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    x = 0
    while x < wide:
        w, h = k.randrange(wide // 28, wide // 11), k.randrange(int(high * .16), int(high * .52))
        d.rectangle((x, high * .86 - h, x + w, high), fill=(12 + k.randrange(8), 12 + k.randrange(6), 15))
        for _ in range(w * h // 380):
            a, b = x + k.randrange(w), high * .86 - h + k.randrange(h)
            d.rectangle((a, b, a + 2, b + 2), fill=(210, 170, 100))
        x += w + k.randrange(0, 6)
    smoke = Image.new("L", size)
    s = ImageDraw.Draw(smoke)
    for x, y, r in spots:
        for n in range(26):
            q = r * (.4 + n * .07)
            cx, cy = x + n * wide * .008 + k.uniform(-q, q) * .4, y - n * high * .025
            s.ellipse((cx - q, cy - q * .7, cx + q, cy + q * .7), fill=int(230 - n * 6))
    im.paste((22, 19, 18), (0, 0), smoke.filter(ImageFilter.GaussianBlur(wide // 60)).point(lambda v: int(v * .8)))
    front = Image.new("RGB", size)
    f = ImageDraw.Draw(front)
    for x, y, r in spots:
        for n in range(16):
            a = x + k.uniform(-r, r) * .8
            f.polygon([(a - r * .16, y + r * .3), (a + r * .16, y + r * .3), (a + k.uniform(-.1, .1) * r, y - r * k.uniform(.2, .9))], fill=k.choice(((255, 150, 40), (255, 210, 120), (230, 90, 16))))
    return Image.fromarray(np.clip(np.asarray(im, float) + np.asarray(front.filter(ImageFilter.GaussianBlur(3)), float), 0, 255).astype(np.uint8))


def website(im, d, k):
    desk(d, "City News - Live", (70, 74, 82), (246, 246, 246))
    d.rectangle((0, 30, 1024, 92), fill=(158, 24, 26))
    d.text((40, 42), "CITY NEWS", font=font(36, BOLD), fill=(252, 250, 250))
    im.paste(fires((560, 300), 4), (40, 160))
    d.text((40, 106), "Explosions downtown, thousands leave on foot", font=font(30, BOLD), fill=(20, 20, 24))
    for n in range(15):
        d.text((626, 162 + n * 25), "" if n % 5 == 4 else words(k, 8)[:46], font=font(16), fill=(60, 62, 68))
    d.text((40, 474), words(k, 12), font=font(16), fill=(90, 92, 98))


def week(im, d, k):
    desk(d, "Calendar", (52, 70, 120), (250, 250, 251))
    for col in range(5):
        x = 80 + col * 188
        d.line((x, 40, x, 546), fill=(206, 210, 218))
        d.text((x + 10, 42), ("Mon 17", "Tue 18", "Wed 19", "Thu 20", "Fri 21")[col], font=font(18, BOLD), fill=(60, 66, 80))
        for _ in range(3):
            y, h = 74 + k.randrange(0, 9) * 44, k.choice((42, 86, 130))
            d.rounded_rectangle((x + 5, y, x + 180, min(y + h, 540)), 5, fill=k.choice(((178, 204, 238), (190, 224, 196), (244, 214, 170), (238, 190, 190))))
            d.text((x + 12, y + 8), words(k, 3)[:19], font=font(14), fill=(46, 52, 62))
    for n in range(10):
        d.text((20, 84 + n * 44), f"{8 + n}:00", font=font(14), fill=(130, 136, 146))


def cameras(im, d, k):
    for n in range(4):
        x, y = n % 2 * 512, n // 2 * 288
        view = slope((508, 284), (58, 62, 58), (24, 27, 25))
        v = ImageDraw.Draw(view)
        if n != 2:
            a, b = 180 + 40 * n, 100 + 10 * n  # a corridor, or a deck with columns
            v.polygon([(0, 284), (508, 284), (a + 130, b + 60), (a, b + 60)], fill=(96, 100, 94))
            v.polygon([(0, 0), (a, b), (a, b + 60), (0, 284)], fill=(66, 70, 66))
            v.polygon([(508, 0), (a + 130, b), (a + 130, b + 60), (508, 284)], fill=(52, 56, 52))
            v.rectangle((a, b, a + 130, b + 60), fill=(34, 38, 35))
            for q in range(4):
                s = 1 - q * .24
                v.rectangle((a + 65 - 60 * s, b * (1 - s * .9), a + 65 + 60 * s, b * (1 - s * .9) + 12 * s), fill=(206, 212, 200))
            for q in (0, 1):
                v.rectangle((60 + q * 330, 130, 92 + q * 330, 250), fill=(30, 33, 31))
        else:
            view = Image.new("RGB", (508, 284), (8, 10, 40))
            ImageDraw.Draw(view).text((168, 126), "NO SIGNAL", font=font(30, MONO), fill=(210, 214, 220))
        view = grain(view, 9, n)
        v = ImageDraw.Draw(view)
        v.text((12, 10), ("CAM 03 LOBBY", "CAM 07 DECK 2", "CAM 11 ROOF", "CAM 14 STAIR N")[n], font=font(18, MONO), fill=(226, 230, 222))
        v.text((300, 254), "23:41:0" + str(n), font=font(18, MONO), fill=(226, 230, 222))
        im.paste(view, (x + 2, y + 2))


def till(im, d, k):
    d.rectangle((0, 0, 1024, 576), fill=(20, 30, 44))
    d.rectangle((0, 0, 620, 576), fill=(230, 232, 228))
    for n in range(9):
        d.text((24, 24 + n * 46), words(k, 2)[:18].title(), font=font(26), fill=(40, 44, 50))
        d.text((500, 24 + n * 46), f"{k.randrange(1, 18)}.{k.randrange(10, 99)}", font=font(26), fill=(40, 44, 50))
    d.rectangle((0, 470, 620, 576), fill=(28, 96, 64))
    d.text((24, 494), "TOTAL     42.17", font=font(52, BOLD), fill=(240, 248, 240))
    for n in range(12):
        d.rounded_rectangle((650 + n % 3 * 122, 30 + n // 3 * 132, 760 + n % 3 * 122, 148 + n // 3 * 132), 10, fill=((58, 82, 118), (120, 60, 54), (58, 104, 80))[n % 3])


def payment(im, d, k):
    im.paste(slope(im.size, (12, 60, 122), (6, 26, 62)))
    d = ImageDraw.Draw(im)
    d.text((190, 90), "PLEASE INSERT", font=font(84, BOLD), fill=(244, 248, 252))
    d.text((190, 180), "YOUR TICKET", font=font(84, BOLD), fill=(244, 208, 60))
    d.rounded_rectangle((390, 330, 640, 450), 16, outline=(244, 248, 252), width=8)
    d.polygon([(480, 480), (550, 480), (515, 440)], fill=(244, 208, 60))
    d.text((390, 520), "24 h   cards and coins", font=font(26), fill=(180, 200, 224))


def slide(im, d, k):
    d.rectangle((0, 0, 1024, 576), fill=(244, 245, 247))
    d.rectangle((0, 0, 1024, 8), fill=(22, 74, 128))
    d.text((60, 44), "Third quarter: three towers, one lobby", font=font(42, BOLD), fill=(22, 44, 76))
    for n, h in enumerate((120, 160, 148, 210, 240, 300)):
        d.rectangle((90 + n * 86, 480 - h, 150 + n * 86, 480), fill=(38, 104, 170) if n < 5 else (214, 120, 40))
        d.text((104 + n * 86, 490), f"Q{n % 4 + 1}", font=font(20), fill=(90, 98, 110))
    d.line((76, 480, 620, 480), fill=(120, 126, 136), width=2)
    for n in range(4):
        d.ellipse((670, 176 + n * 74, 684, 190 + n * 74), fill=(214, 120, 40))
        d.text((700, 168 + n * 74), words(k, 3).capitalize(), font=font(26), fill=(50, 56, 66))


def visitors(im, d, k):
    desk(d, "Reception - visitors today", (60, 60, 66))
    for n in range(11):
        y = 44 + n * 44
        d.rectangle((14, y, 1010, y + 40), fill=(250, 250, 250) if n % 2 else (230, 233, 238))
        d.text((30, y + 10), f"{8 + n}:{k.randrange(10, 59)}", font=font(18, MONO), fill=(60, 66, 76))
        d.text((140, y + 10), ("A. Weber", "S. Lindqvist", "J. Okafor", "T. Marek", "C. Duval", "R. Haas", "I. Petrou", "B. Nowak", "E. Conti", "F. Silva", "K. Berg")[n], font=font(18), fill=(40, 44, 52))
        d.text((420, y + 10), f"Floor {k.randrange(2, 29)}", font=font(18), fill=(40, 44, 52))
        d.rounded_rectangle((860, y + 8, 980, y + 32), 10, fill=(96, 170, 110) if k.random() < .6 else (200, 120, 60))


def broadcast(im, d, k, line="CITY CENTRE ON FIRE, BRIDGES CLOSED", seed=8):
    im.paste(grain(fires(im.size, seed), 6))
    d = ImageDraw.Draw(im)
    d.rectangle((0, 440, 1024, 520), fill=(166, 18, 22))
    d.rectangle((0, 520, 1024, 560), fill=(236, 236, 238))
    d.text((36, 452), line, font=font(38, BOLD), fill=(252, 250, 250))
    d.text((36, 528), "Stay indoors. Keep the phone lines free.  +++  " + words(k, 8), font=font(22), fill=(30, 32, 38))
    d.rectangle((36, 32, 150, 72), fill=(166, 18, 22))
    d.text((56, 36), "LIVE", font=font(30, BOLD), fill=(252, 250, 250))
    d.text((840, 36), "CITY 4", font=font(34, BOLD), fill=(236, 238, 242))


def studio(im, d, k):
    im.paste(slope(im.size, (24, 54, 104), (10, 20, 44)))
    im.paste(fires((420, 250), 12), (560, 60))
    d = ImageDraw.Draw(im)
    d.rectangle((556, 56, 984, 314), outline=(196, 210, 230), width=5)
    d.ellipse((236, 116, 330, 238), fill=(186, 134, 106))  # who reads the news
    d.pieslice((228, 96, 338, 210), 180, 360, fill=(52, 36, 26))
    d.polygon([(150, 440), (178, 288), (254, 240), (312, 240), (388, 288), (416, 440)], fill=(28, 34, 52))
    d.polygon([(258, 240), (308, 240), (283, 320)], fill=(222, 224, 230))
    d.polygon([(278, 256), (288, 256), (293, 320), (283, 332), (273, 320)], fill=(150, 26, 30))
    d.rectangle((0, 420, 1024, 576), fill=(70, 88, 122))
    d.rectangle((60, 446, 964, 540), fill=(238, 240, 244))
    d.text((82, 454), "NO WORD YET ON THE CAUSE", font=font(36, BOLD), fill=(24, 34, 56))
    d.text((82, 500), words(k, 9), font=font(22), fill=(74, 82, 98))


def bars(im, d, k):
    for n, colour in enumerate(((190, 190, 190), (190, 190, 10), (10, 190, 190), (10, 190, 10), (190, 10, 190), (190, 10, 10), (10, 10, 190))):
        d.rectangle((n * 147, 0, n * 147 + 147, 400), fill=colour)
    for n in range(16):
        d.rectangle((n * 64, 400, n * 64 + 64, 576), fill=(n * 16,) * 3)
    d.rectangle((330, 220, 694, 300), fill=(8, 8, 8))
    d.text((372, 232), "STAND BY", font=font(56, BOLD), fill=(236, 236, 236))


def lost(im, d, k):
    d.rectangle((0, 0, 1024, 576), fill=(6, 8, 26))
    d.rounded_rectangle((560, 330, 860, 430), 8, fill=(40, 46, 78))
    d.text((604, 356), "No signal", font=font(44), fill=(224, 228, 240))


def film(im, d, k):
    im.paste(slope(im.size, (40, 54, 70), (206, 150, 96)))
    d = ImageDraw.Draw(im)
    d.ellipse((640, 250, 720, 330), fill=(255, 232, 180))
    for layer, (shade, base) in enumerate((((96, 84, 82), 370), ((58, 52, 54), 420), ((22, 22, 26), 470))):
        d.polygon([(0, 576), *[(x, base - 34 * (math.sin(x * .005 + layer) + .4 * math.sin(x * .021 + layer * 3))) for x in range(0, 1030, 6)], (1024, 576)], fill=shade)
    d.rectangle((300, 330, 322, 486), fill=(12, 12, 14))
    d.polygon([(240, 486), (300, 340), (322, 340), (350, 486)], fill=(12, 12, 14))
    d.ellipse((294, 296, 328, 338), fill=(12, 12, 14))
    d.rectangle((0, 0, 1024, 70), fill=(0, 0, 0))
    d.rectangle((0, 506, 1024, 576), fill=(0, 0, 0))


def racks(im, d, k):
    d.rectangle((0, 0, 1024, 576), fill=(14, 18, 24))
    d.text((24, 14), "NODE STATUS", font=font(24, BOLD), fill=(190, 200, 214))
    for n in range(6):
        x, y = 24 + n % 3 * 332, 60 + n // 3 * 256
        d.rectangle((x, y, x + 312, y + 236), fill=(22, 28, 36), outline=(44, 54, 66))
        tone = (230, 74, 60) if n in (1, 4) else (90, 200, 130) if n % 2 else (80, 160, 220)
        level, curve = 120.0, []
        for a in range(0, 312, 6):
            level = min(max(level + k.uniform(-16, 16) + (5 if n in (1, 4) and a > 200 else 0), 14), 196)
            curve.append((x + a, y + 226 - level))
        d.line(curve, fill=tone, width=3)
        d.text((x + 12, y + 8), f"rack {n + 1:02d}   {k.randrange(30, 99)} C", font=font(18, MONO), fill=tone)


def poster(number):
    k, size = random.Random(number), (800, 1200)
    if number == 0:  # a place far away
        im = slope(size, (252, 176, 92), (232, 92, 84))
        d = ImageDraw.Draw(im)
        d.ellipse((270, 330, 530, 590), fill=(255, 236, 190))
        d.rectangle((0, 640, 800, 1200), fill=(24, 92, 122))
        for n in range(22):
            w = 300 - n * 9
            d.rectangle((400 - w + k.randrange(-30, 30), 652 + n * 13, 400 + w, 657 + n * 13), fill=(250, 180, 120))
        d.polygon([(90, 700), (300, 700), (260, 750), (130, 750)], fill=(16, 34, 48))
        d.polygon([(190, 690), (190, 480), (300, 680)], fill=(252, 246, 236))
        d.text((180, 940), "ISLANDS", font=font(104, BOLD), fill=(252, 246, 236))
        d.text((236, 1060), "direct flights from 49", font=font(34), fill=(252, 226, 190))
    elif number == 1:  # a watch
        im = slope(size, (20, 24, 34), (58, 64, 82))
        d = ImageDraw.Draw(im)
        d.rectangle((330, 150, 470, 1000), fill=(52, 34, 24))
        d.ellipse((160, 340, 640, 820), fill=(176, 180, 188))
        d.ellipse((196, 376, 604, 784), fill=(236, 234, 226))
        for n in range(12):
            a = n * math.pi / 6
            d.line((400 + 172 * math.sin(a), 580 - 172 * math.cos(a), 400 + 192 * math.sin(a), 580 - 192 * math.cos(a)), fill=(30, 32, 38), width=9)
        d.line((400, 580, 300, 500), fill=(30, 32, 38), width=13)
        d.line((400, 580, 520, 470), fill=(30, 32, 38), width=9)
        d.text((236, 1050), "HALDEN", font=font(88, "LiberationSerif-Regular"), fill=(226, 228, 234))
    elif number == 2:  # a concert
        im = Image.new("RGB", size, (228, 60, 44))
        d = ImageDraw.Draw(im)
        for n in range(9):
            r = 420 - n * 46
            d.ellipse((400 - r, 560 - r, 400 + r, 560 + r), fill=(20, 20, 26) if n % 2 == 0 else (228, 60, 44))
        d.text((60, 60), "NIGHT", font=font(150, BOLD), fill=(250, 240, 226))
        d.text((60, 1010), "ORCHESTRA", font=font(112, BOLD), fill=(250, 240, 226))
        d.text((64, 1130), "Town Hall, 22 November", font=font(36), fill=(250, 220, 206))
    elif number == 3:  # coffee
        im = slope(size, (244, 236, 220), (226, 206, 176))
        d = ImageDraw.Draw(im)
        d.polygon([(220, 380), (580, 380), (530, 860), (270, 860)], fill=(250, 250, 246))
        d.polygon([(236, 520), (564, 520), (546, 700), (254, 700)], fill=(40, 94, 74))
        d.rounded_rectangle((200, 340, 600, 400), 16, fill=(64, 40, 28))
        for x in (330, 400, 470):
            d.line([(x + 14 * math.sin(y * .035), y) for y in range(150, 320, 4)], fill=(206, 190, 164), width=12)
        d.text((258, 574), "large 2.40", font=font(58, BOLD), fill=(246, 240, 226))
        d.text((150, 960), "Still open.", font=font(108, BOLD), fill=(64, 40, 28))
    else:  # a bank
        im = slope(size, (226, 238, 246), (150, 190, 220))
        d = ImageDraw.Draw(im)
        d.polygon([(150, 700), (400, 470), (650, 700)], fill=(178, 60, 46))
        d.rectangle((200, 700, 600, 940), fill=(250, 246, 236))
        d.rectangle((350, 780, 450, 940), fill=(70, 50, 40))
        for x in (236, 490):
            d.rectangle((x, 760, x + 76, 840), fill=(250, 210, 110))
        d.rectangle((0, 940, 800, 1200), fill=(76, 132, 74))
        d.text((90, 250), "Yours in", font=font(110, BOLD), fill=(24, 54, 92))
        d.text((90, 360), "25 years", font=font(110, BOLD), fill=(24, 54, 92))
        d.text((90, 1040), "Harbour Savings Bank", font=font(56, BOLD), fill=(246, 250, 244))
    return im.resize((400, 600), Image.LANCZOS)


def screens():
    sheet_ = Image.new("RGB", (2048, 2048))
    for index, make in enumerate((mail, table, code, document, locked, fault, plan, website, week, cameras, till, payment, slide, visitors, broadcast, studio, bars, lost, film, racks)):
        im = Image.new("RGB", (1024, 576))
        make(im, ImageDraw.Draw(im), random.Random(300 + index))
        sheet_.paste(im.resize((512, 288), Image.LANCZOS), (index % 4 * 512, index // 4 * 288))
    for number in range(5):
        sheet_.paste(poster(number), (number * 400, 1440))
    OUT.mkdir(parents=True, exist_ok=True)
    sheet_.save(OUT / "Screens.png", optimize=True)


# --- Dirt on glass and lacquer -------------------------------------------------------------------------------------

def waves(size, seed, power, stretch=(1.0, 1.0), low=1.0):
    """Noise that meets itself at the edges, from 0 to 1, with the strength of its waves falling by power."""
    y, x = np.meshgrid(np.fft.fftfreq(size) * size, np.fft.fftfreq(size) * size, indexing="ij")
    far = np.hypot(x * stretch[0], y * stretch[1])
    noise = np.fft.fft2(np.random.default_rng(seed).normal(size=(size, size)))
    noise *= np.where(far < low, 0, np.maximum(far, low) ** -power)
    field = np.real(np.fft.ifft2(noise))
    return np.argsort(np.argsort(field.reshape(-1))).reshape(size, size) / (size * size - 1)  # every value as often as any other


def smudges(size=1024):
    """Red: dust, in streaks where water ran. Green: arcs where a cloth went. Blue: hands and fingers. Alpha: drops of water.
    One repeat is 96 cm on a pane and on a car."""
    k = random.Random(77)
    big = size * 2
    dust = .55 * waves(size, 1, 1.5) + .45 * waves(size, 2, 1.1, (.10, 2.2), 2.0)  # streaks run down
    speck = np.clip((waves(size, 3, .35) - .985) * 60, 0, 1)
    dust = np.clip(dust * dust * 1.15 + speck * .5, 0, 1)

    def wrapped(draw_one, count, soft):
        layer = np.zeros((size, size))
        for _ in range(count):
            im = Image.new("L", (big, big))
            draw_one(ImageDraw.Draw(im))
            data = np.asarray(im.filter(ImageFilter.GaussianBlur(soft)), float) / 255
            layer = np.maximum(layer, sum(data[a:a + size, b:b + size] for a in (0, size) for b in (0, size)))
        return np.clip(layer, 0, 1)

    def arc(d):
        x, y, r, a = k.uniform(500, 1500), k.uniform(500, 1500), k.uniform(120, 420), k.uniform(0, 360)
        for n in range(26):
            d.arc((x - r - n * 3, y - r - n * 3, x + r + n * 3, y + r + n * 3), a + k.uniform(-6, 6), a + k.uniform(40, 95), fill=k.randrange(30, 200), width=k.choice((1, 1, 2)))
        for _ in range(3):  # and a scratch or two
            a0, b0, turn, long = k.uniform(300, 1700), k.uniform(300, 1700), k.uniform(0, 6.3), k.uniform(30, 160)
            d.line((a0, b0, a0 + long * math.cos(turn), b0 + long * math.sin(turn)), fill=255, width=1)

    def hand(d):
        x, y, turn, press = k.uniform(500, 1500), k.uniform(500, 1500), k.uniform(-.7, .7), k.randrange(110, 230)
        whole = k.random() < .35
        for n in range(5 if whole else k.randrange(1, 5)):  # fingertips of 1.4 by 2 cm, 10.7 points a centimetre
            a = turn + (n - 1.6) * .27
            far = (88, 98, 92, 78, 58)[n]
            cx, cy = x + far * math.sin(a), y - far * math.cos(a)
            for r in range(11, 0, -2):  # ridges
                box = [(cx + r * .68 * math.cos(q) * math.cos(a) - r * math.sin(q) * -math.sin(a), cy + r * .68 * math.cos(q) * math.sin(a) + r * math.sin(q) * math.cos(a)) for q in np.linspace(0, 6.3, 20)]
                d.line(box, fill=press, width=1)
        if whole:
            d.ellipse((x - 34, y - 46, x + 34, y + 40), fill=press // 3)

    wiped = np.clip(wrapped(arc, 7, 1.2) * (.45 + .55 * waves(size, 5, .9)), 0, 1)
    prints = np.clip(wrapped(hand, 11, .8) + .25 * np.clip((waves(size, 6, 1.7) - .8) * 5, 0, 1) * waves(size, 7, .6), 0, 1)
    drops = np.zeros((size, size))
    yy, xx = np.mgrid[0:64, 0:64]
    for _ in range(1500):
        r, a, b = min(1.2 + k.expovariate(.55), 9), k.randrange(size), k.randrange(size)
        dome = np.sqrt(np.clip(1 - ((xx - 32) ** 2 + ((yy - 32) * k.uniform(.8, 1)) ** 2) / (r * r), 0, 1)) * min(r / 6, 1)
        rows, cols = (np.arange(64) + a) % size, (np.arange(64) + b) % size
        drops[np.ix_(rows, cols)] = np.maximum(drops[np.ix_(rows, cols)], dome)
    data = np.stack([dust, wiped, prints, .02 + .98 * drops], -1)
    OUT.mkdir(parents=True, exist_ok=True)
    Image.fromarray((np.clip(data, 0, 1) * 255 + .5).astype(np.uint8)).save(OUT / "Smudges.png", optimize=True)


if __name__ == "__main__":
    task = sys.argv[1] if len(sys.argv) > 1 else ""
    if task == "rooms" and len(sys.argv) > 2:
        rooms(sys.argv[2], sys.argv[3:])
    elif task in ("sheet", "screens", "smudges"):
        globals()[task]()
    else:
        sys.exit(__doc__)
