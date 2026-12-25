"""Draws glass, lacquer, lamps, screens and the rooms behind windows without Unreal, with the shader code of
Content/Python/peak_shine.py itself.

    python Assets/render/shine.py out props scene [scene ...] [wide=960] [samples=64]     needs Blender's module and g++

    scenes: car, hatch, office, panel2, panel8, lamp, front, near, shop, monitor
    props:  the folder that Tools/assets/furniture.cpp fills

First Cycles writes down for every point of the picture which surface is seen and where on it. The shaders run on those numbers
(shaders.py). Then Cycles draws the scene with the results as its materials, so light, shadows and reflections are its own. The
end is Unreal's: exposure for EV 0, bloom and its filmic curve.
"""
import math
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(HERE), str(ROOT / "Tools" / "assets")]
sys.dont_write_bytecode = True

import build_shine  # noqa: E402
import shaders  # noqa: E402

TO_AP1 = np.array([[.6130974, .3395231, .0473795], [.0701937, .9163540, .0134524], [.0206156, .1095698, .8698146]])  # Rec. 709 to ACEScg
GREY = np.array([.2722287, .6740818, .0536895])


def curve(colour, slope=.88, toe=.55, shoulder=.26, black=0.0, white=.04):
    """Unreal's film curve and its loss of colour in bright light, on linear colours, to what a screen gets."""
    c = np.maximum(colour, 0) @ TO_AP1.T
    c = np.maximum(c + ((c @ GREY)[..., None] - c) * .04, 1e-10)
    toe_scale, shoulder_scale = 1 + black - toe, 1 + white - shoulder
    b = (.18 + black) / toe_scale - 1
    toe_match = math.log10(.18) - .5 * math.log((1 + b) / (1 - b)) * (toe_scale / slope)
    straight = (1 - toe) / slope - toe_match
    shoulder_match = shoulder / slope - straight
    x = np.log10(c)
    line = slope * (x + straight)
    low = -black + 2 * toe_scale / (1 + np.exp(-2 * slope / toe_scale * (x - toe_match)))
    high = 1 + white - 2 * shoulder_scale / (1 + np.exp(2 * slope / shoulder_scale * (x - shoulder_match)))
    low, high = np.where(x < toe_match, low, line), np.where(x > shoulder_match, high, line)
    t = np.clip((x - toe_match) / (shoulder_match - toe_match), 0, 1)
    t = 1 - t if shoulder_match < toe_match else t
    t = (3 - 2 * t) * t * t
    c = low * (1 - t) + high * t
    c = c + ((c @ GREY)[..., None] - c) * .07
    c = np.clip(np.maximum(c, 0) @ np.linalg.inv(TO_AP1).T, 0, 1)
    return np.where(c <= .0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - .055)


def bloom(colour, strength):
    """Six wide blurs added to the picture, their widths in percent of it."""
    wide = colour.shape[1]
    grid = [np.fft.fftfreq(n) for n in (colour.shape[0] * 2, wide * 2)]
    far = grid[0][:, None] ** 2 + grid[1][None, :wide + 1] ** 2
    kernel = sum(tint * np.exp(-2 * (math.pi * size * .04 * wide * .16) ** 2 * far) for tint, size in ((.3465, .3), (.138, 1), (.1176, 2), (.066, 10), (.066, 30), (.061, 64)))
    out = np.zeros_like(colour)
    for channel in range(3):
        padded = np.zeros((colour.shape[0] * 2, wide * 2))
        padded[:colour.shape[0], :wide] = np.minimum(colour[..., channel], 60)
        out[..., channel] = np.fft.irfft2(np.fft.rfft2(padded) * kernel, padded.shape)[:colour.shape[0], :wide]
    return colour + strength * out


def flip(v):
    """Between Blender's axes and Unreal's: the second one points the other way."""
    return np.asarray(v, float) * (1, -1, 1)


class Set:
    """A scene in the game's centimetres and axes. A surface is a pair: name of the shader and its numbers."""
    pictures = None

    def __init__(self, props):
        import bpy
        self.bpy, self.props = bpy, props
        self.stage = build_shine.Stage(props, (4, 3, 4), 1)
        self.scene = self.stage.scene
        self.shaded, self.things = [], [None]  # materials with a shader, and objects by number
        if Set.pictures is None:
            built = ROOT / "Assets" / "Built" / "Shine"
            Set.pictures = {name: shaders.picture(built / f"{name}.png", name != "Smudges", name == "Smudges") for name in ("Rooms", "Screens", "Smudges")}

    # --- Things ---

    def surface(self, shader, away=(0, 0, 0), **numbers):
        """away is the light that reflections and other surfaces get from it."""
        material = self.bpy.data.materials.new(shader)
        self.shaded.append((shader, numbers, material, away))
        return material

    def add(self, thing, share=None):
        thing.pass_index = len(self.things)
        self.things.append((thing, len(self.things) * .137 % 1 if share is None else share))
        return thing

    def box(self, middle, size, look, turn=0.0, share=None, bevel=0.0):
        """A cube of the game: 100 cm, scaled and turned."""
        half = np.asarray(size, float) / 200
        thing = self.stage.box(-half, half, look, bevel)
        thing.location, thing.rotation_euler = tuple(flip(middle) / 100), (0, 0, -math.radians(turn))
        thing["size"] = [float(v) for v in size]
        return self.add(thing, share)

    def pane(self, middle, size, look, turn=0.0, share=None, windows=(1, 1)):
        """An upright quad that looks along +x (turn 0), coordinates to the right and down as a viewer sees it."""
        bpy, (wide, high) = self.bpy, (size[0] / 200, size[1] / 200)
        mesh = bpy.data.meshes.new("pane")
        # The right of somebody who looks at a face along +x is the normal crossed with up: -y here in the game, +y in Blender.
        mesh.from_pydata([(0, -wide, -high), (0, wide, -high), (0, wide, high), (0, -wide, high)], [], [(0, 1, 2, 3)])
        layer = mesh.uv_layers.new(name="UVMap")
        for corner, uv in zip(layer.data, ((0, windows[1]), (windows[0], windows[1]), (windows[0], 0), (0, 0))):
            corner.uv = uv
        mesh.materials.append(look)
        thing = bpy.data.objects.new("pane", mesh)
        thing.location, thing.rotation_euler = tuple(flip(middle) / 100), (0, 0, -math.radians(turn))
        self.scene.collection.objects.link(thing)
        return self.add(thing, share)

    def model(self, name, at, turn, slots, share=.5):
        """One of Assets/Built/Props; slots says which of its materials get a shader."""
        bpy = self.bpy
        before = set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=str(ROOT / "Assets" / "Built" / "Props" / name / f"{name}.glb"))
        parts = [o for o in bpy.data.objects if o not in before]
        solid = [o for o in parts if o.type == "MESH"]
        bpy.context.view_layer.update()
        for o in solid:
            o.data.transform(o.matrix_world)
            o.parent = None
            o.matrix_world = self.stage.bpy.data.objects[o.name].matrix_world.Identity(4)
        for o in parts:
            if o.type != "MESH":
                bpy.data.objects.remove(o)
        import json
        entry = next(e for e in json.loads((ROOT / "Assets" / "manifest" / "props.json").read_text(encoding="utf-8")) if e["id"] == f"Props/{name}")
        for o in solid:
            for slot in o.material_slots:
                self.textured(slot.material, entry["materials"].get(slot.material.name.split(".")[0], {}))
                for key, look in slots.items():
                    if slot.material and slot.material.name.split(".")[0] == key:
                        slot.material = look
            o.location, o.rotation_euler = tuple(flip(at) / 100), (0, 0, -math.radians(turn))
            self.add(o, share)
        return solid

    def textured(self, material, pictures):
        """The pictures that the manifest gives to a material of a model."""
        material.use_nodes = True
        nodes, links = material.node_tree.nodes, material.node_tree.links
        nodes.clear()
        shade, out = nodes.new("ShaderNodeBsdfPrincipled"), nodes.new("ShaderNodeOutputMaterial")
        links.new(shade.outputs[0], out.inputs[0])
        for role, path in pictures.items():
            if role not in ("color", "orm"):
                continue
            look = nodes.new("ShaderNodeTexImage")
            look.image = self.bpy.data.images.load(str(ROOT / "Assets" / "Built" / path), check_existing=True)
            if role == "color":
                links.new(look.outputs[0], shade.inputs["Base Color"])
            else:
                look.image.colorspace_settings.name = "Non-Color"
                split = nodes.new("ShaderNodeSeparateColor")
                links.new(look.outputs[0], split.inputs[0])
                links.new(split.outputs["Green"], shade.inputs["Roughness"])
                links.new(split.outputs["Blue"], shade.inputs["Metallic"])

    def prop(self, kind, at, turn=0.0, look=None, finishes=None, **more):
        """A model of Core/PropModels.h. look replaces its paint, finishes others by their number in PropFinish."""
        x, y, z = flip(at) / 100
        thing = self.stage.prop(kind, x, y, -turn, z, **more)
        used = sorted(set(self.stage.meshes[kind][2]))
        for number, new in ({0: look} if look else {}).items() | (finishes or {}).items():
            if number in used:
                thing.data.materials[used.index(number)] = new
        thing.visible_shadow = True
        return self.add(thing)

    def light(self, at, watts, colour=(1, 1, 1), size=None, look=None, radius=5.0):
        """A lamp for the scene; one with a size shines down, or towards look."""
        x, y, z = flip(at) / 100
        thing = self.stage.lamp(x, y, z, watts, colour, radius / 100, "AREA" if size else "POINT", [s / 100 for s in size] if size else None)
        if look is not None:
            from mathutils import Vector
            thing.rotation_euler = (Vector(flip(look) / 100) - thing.location).to_track_quat("-Z", "Y").to_euler()
        thing.visible_glossy = False
        return thing

    def camera(self, at, look, angle=90.0):
        from mathutils import Vector
        data = self.bpy.data.cameras.new("eye")
        data.sensor_fit, data.angle, data.clip_start, data.clip_end = "HORIZONTAL", math.radians(angle), .02, 2000
        eye = self.bpy.data.objects.new("eye", data)
        eye.location = tuple(flip(at) / 100)
        eye.rotation_euler = (Vector(flip(look) / 100) - eye.location).to_track_quat("-Z", "Y").to_euler()
        self.scene.collection.objects.link(eye)
        self.scene.camera, self.eye, self.angle = eye, np.asarray(at, float), angle

    # --- Drawing ---

    def write(self, path, wide, high, samples, clean):
        scene, cycles = self.scene, self.scene.cycles
        scene.render.resolution_x, scene.render.resolution_y, scene.render.resolution_percentage = wide, high, 100
        scene.render.engine, scene.render.threads_mode, scene.render.threads = "CYCLES", "FIXED", 2
        cycles.device, cycles.samples, cycles.use_denoising, cycles.use_adaptive_sampling = "CPU", samples, clean, clean
        cycles.max_bounces, cycles.transparent_max_bounces, cycles.sample_clamp_indirect = 5, 12, 6
        cycles.caustics_reflective = cycles.caustics_refractive = False
        cycles.pixel_filter_type, cycles.filter_width = ("BLACKMAN_HARRIS", 1.5) if clean else ("BOX", .01)
        scene.render.image_settings.file_format, scene.render.image_settings.color_depth = "OPEN_EXR", "32"
        scene.view_settings.view_transform = "Raw"
        scene.render.filepath = str(path)
        self.bpy.ops.render.render(write_still=True)
        return self.stage.read(path)

    def survey(self, folder, wide, high):
        """Twice, with glass and without it: where each point lies, which way it looks, its coordinates and its numbers."""
        ends = {}
        for material in self.bpy.data.materials:
            if not material.users:
                continue
            material.use_nodes = True
            nodes, links = material.node_tree.nodes, material.node_tree.links
            out = next((n for n in nodes if n.type == "OUTPUT_MATERIAL"), None) or nodes.new("ShaderNodeOutputMaterial")
            place, info, uv = nodes.new("ShaderNodeNewGeometry"), nodes.new("ShaderNodeObjectInfo"), nodes.new("ShaderNodeTexCoord")
            split, join = nodes.new("ShaderNodeSeparateXYZ"), nodes.new("ShaderNodeCombineXYZ")
            number = next((i + 1 for i, entry in enumerate(self.shaded) if entry[2] is material), 0)
            links.new(uv.outputs["UV"], split.inputs[0])
            links.new(split.outputs[0], join.inputs[0])
            links.new(split.outputs[1], join.inputs[1])
            code = nodes.new("ShaderNodeMath")  # both numbers in one: object and surface
            code.operation, code.inputs[1].default_value, code.inputs[2].default_value = "MULTIPLY_ADD", 256, number
            links.new(info.outputs["Object Index"], code.inputs[0])
            links.new(code.outputs[0], join.inputs[2])
            shades = {}
            for name, socket in (("place", place.outputs["Position"]), ("normal", place.outputs["Normal"]), ("code", join.outputs[0])):
                shades[name] = nodes.new("ShaderNodeEmission")
                links.new(socket, shades[name].inputs["Color"])
            shades["clear"] = nodes.new("ShaderNodeBsdfTransparent")
            ends[material] = (out, out.inputs[0].links[0].from_socket if out.inputs[0].links else None, shades, number and self.shaded[number - 1][0] == "M_Glass")
        layers = []
        for glassy in (True, False):
            if glassy and not any(end[3] for end in ends.values()):
                layers.append(None)
                continue
            layer = {}
            for name in ("place", "normal", "code"):
                for material, (out, _, shades, glass) in ends.items():
                    material.node_tree.links.new((shades["clear"] if glass and not glassy else shades[name]).outputs[0], out.inputs[0])
                layer[name] = self.write(folder / f"{name}.exr", wide, high, 1, False)[..., :3]
            layers.append(layer)
        for material, (out, socket, _, _) in ends.items():
            if socket:
                material.node_tree.links.new(socket, out.inputs[0])
        return layers

    def run(self, layer, only_glass, clock, full):
        """The shaders on every point of a layer. Gives pictures by the name of the shader's result."""
        high, wide = layer["place"].shape[:2]
        code = np.round(layer["code"][..., 2]).astype(int)
        which, thing = code % 256, code // 256
        world = layer["place"] * (100, -100, 100)
        pixel = np.linalg.norm(world - self.eye, axis=-1)
        # Unreal's PixelDepth is measured along the view, not along the ray.
        forward = -flip(np.array(self.eye_matrix)[:3, 2])
        depth = (world - self.eye) @ forward
        sheets = {}
        for number, (shader, given, _, _) in enumerate(self.shaded, 1):
            if (shader == "M_Glass") != only_glass:
                continue
            rows = np.nonzero((which == number).reshape(-1))[0]
            if not len(rows):
                continue
            _, inputs, outputs = shaders.shaders()[shader]
            at, normal = world.reshape(-1, 3)[rows], (layer["normal"] * (1, -1, 1)).reshape(-1, 3)[rows]
            normal /= np.maximum(np.linalg.norm(normal, axis=1, keepdims=True), 1e-6)
            owner = thing.reshape(-1)[rows]
            numbers = {"Facing": normal, "Eye": (self.eye - at) / pixel.reshape(-1)[rows, None], "Pixel": depth.reshape(-1)[rows, None] * .002 * (960 / wide if self.true_pixels else 1),
                       "Share": np.array([self.things[o][1] if o < len(self.things) and self.things[o] else 0 for o in owner])[:, None], "Clock": clock, "Full": full, "Grain": np.random.default_rng(1).random((len(rows), 1))}
            local, bearing, axes = np.zeros((len(rows), 3)), np.zeros((len(rows), 3)), np.zeros((len(rows), 3, 3))
            for o in np.unique(owner):
                body = self.things[o][0]
                turn = np.array(body.matrix_world)[:3, :3]
                turn = np.diag((1, -1, 1)) @ turn @ np.diag((1, -1, 1))
                mine = owner == o
                inside = (at[mine] - flip(np.array(body.matrix_world)[:3, 3]) * 100) @ np.linalg.inv(turn).T
                size = np.array(body["size"]) if "size" in body else None
                if size is not None:
                    inside = inside / size * 100
                    turn = turn * (size / 100)
                local[mine], bearing[mine], axes[mine] = inside, normal[mine] @ turn / np.maximum(np.linalg.norm(turn, axis=0), 1e-6), turn.T
            numbers |= {"Inside": local, "Bearing": bearing, "AxisX": axes[:, 0], "AxisY": axes[:, 1], "AxisZ": axes[:, 2]}
            if "DUvX" in inputs:
                uv = layer["code"][..., :2]
                numbers["Uv"] = uv.reshape(-1, 2)[rows]
                for name, field in (("DAt", world), ("DUv", uv)):
                    for axis, letter in ((1, "X"), (0, "Y")):
                        ahead, back = np.roll(field, -1, axis) - field, field - np.roll(field, 1, axis)
                        same = (np.roll(code, -1, axis) == code)[..., None]
                        numbers[name + letter] = np.where(same, ahead, back).reshape(-1, field.shape[-1])[rows]
            numbers = {key: value for key, value in (numbers | given).items() if inputs.get(key)}
            result = shaders.Shader(shader, Set.pictures)(len(rows), **numbers)
            for key, value in result.items():
                if not np.isfinite(value).all():
                    print(f"{shader}: {key} is not a number in {np.count_nonzero(~np.isfinite(value).all(-1))} points")
                    value = np.nan_to_num(value)
                sheet = sheets.setdefault((number, key), np.zeros((high, wide, 4), np.float32))
                sheet.reshape(-1, 4)[rows, :value.shape[1]] = value
                sheet.reshape(-1, 4)[rows, 3] = 1
        for sheet in sheets.values():  # a rim of the same colour, or the edges mix with nothing
            for _ in range(2):
                for axis in (0, 1):
                    for step in (-1, 1):
                        beside = np.roll(sheet, step, axis)
                        gap = (sheet[..., 3] == 0) & (beside[..., 3] > 0)
                        sheet[gap] = beside[gap]
        return sheets

    def dress(self, sheets):
        """Materials for Cycles that look up their numbers in the results where the camera sees them."""
        for number, (shader, given, material, away) in enumerate(self.shaded, 1):
            nodes, links = material.node_tree.nodes, material.node_tree.links
            out = next(n for n in nodes if n.type == "OUTPUT_MATERIAL")
            window = nodes.new("ShaderNodeTexCoord")

            def read(key):
                sheet = sheets.get((number, key))
                if sheet is None:
                    return None
                image = self.bpy.data.images.new(f"{number}_{key}", sheet.shape[1], sheet.shape[0], alpha=True, float_buffer=True)
                image.colorspace_settings.name = "Non-Color"
                image.pixels.foreach_set(np.concatenate([sheet[::-1, :, :3], np.ones_like(sheet[..., :1])], -1).reshape(-1))
                image.pack()
                look = nodes.new("ShaderNodeTexImage")
                look.image, look.extension = image, "EXTEND"
                links.new(window.outputs["Window"], look.inputs[0])
                return look.outputs[0]

            shade = nodes.new("ShaderNodeBsdfPrincipled")
            shade.inputs["Emission Strength"].default_value, shade.inputs["Emission Color"].default_value = 1.0, (0, 0, 0, 1)
            sockets = {"Base": "Base Color", "Rough": "Roughness", "Metal": "Metallic", "Coat": "Coat Weight", "CoatRough": "Coat Roughness", "Glow": "Emission Color", "Shine": "Specular IOR Level"}
            seen = False
            for key in shaders.shaders()[shader][2]:
                socket = read(key)
                if socket is None:
                    continue
                seen = True
                if key in sockets:
                    links.new(socket, shade.inputs[sockets[key]])
                elif key == "Bend":
                    turned = nodes.new("ShaderNodeVectorMath")
                    turned.operation = "MULTIPLY"
                    turned.inputs[1].default_value = (1, -1, 1)
                    links.new(socket, turned.inputs[0])
                    links.new(turned.outputs[0], shade.inputs["Normal"])
                    links.new(turned.outputs[0], shade.inputs["Coat Normal"])
            plain = nodes.new("ShaderNodeBsdfPrincipled")  # what other surfaces see of it
            colour = given.get("Color", (.5, .5, .5))
            if shader == "M_Glass":
                shade.inputs["IOR"].default_value = 1.788  # both faces of the pane together mirror 8 percent
                clear, both, turned = nodes.new("ShaderNodeBsdfTransparent"), nodes.new("ShaderNodeAddShader"), nodes.new("ShaderNodeMath")
                turned.operation, turned.inputs[0].default_value = "SUBTRACT", 1.0
                cover = read("Cover")
                if cover:
                    links.new(cover, turned.inputs[1])
                links.new(turned.outputs[0], clear.inputs[0])
                links.new(shade.outputs[0], both.inputs[0])
                links.new(clear.outputs[0], both.inputs[1])
                front, back = both, nodes.new("ShaderNodeBsdfTransparent")
                back.inputs[0].default_value = (*[.86 * (1 - given.get("Shade", 0))] * 3, 1)
            else:
                plain.inputs["Base Color"].default_value = (*(colour if shader == "M_Paint" else (.05, .05, .05)), 1)
                plain.inputs["Roughness"].default_value = .15 if shader in ("M_LitPane", "M_Room") else given.get("Roughness", .9)
                plain.inputs["Metallic"].default_value = given.get("Metallic", 0)
                plain.inputs["Coat Weight"].default_value = 1.0 if shader == "M_Paint" and given["Roughness"] < .4 else 0.0
                plain.inputs["Emission Color"].default_value, plain.inputs["Emission Strength"].default_value = (*away, 1), 1.0
                front, back = shade, plain
            path, mix = nodes.new("ShaderNodeLightPath"), nodes.new("ShaderNodeMixShader")
            links.new(path.outputs["Is Camera Ray"], mix.inputs[0])
            links.new(back.outputs[0], mix.inputs[1])
            links.new((front if seen else back).outputs[0], mix.inputs[2])
            links.new(mix.outputs[0], out.inputs[0])

    def draw(self, path, wide=960, samples=64, shape=9 / 16, clock=3.0, full=1.0, glare=.12, finer=2, true_pixels=False):
        """True pixels are for a picture that is wider or smaller than the game's: then a point counts as wide as it is."""
        path = pathlib.Path(path)
        path.parent.mkdir(parents=True, exist_ok=True)
        folder = build_shine.WORK
        folder.mkdir(parents=True, exist_ok=True)
        high = round(wide * shape / 2) * 2
        self.bpy.context.view_layer.update()
        self.eye_matrix, self.true_pixels = self.scene.camera.matrix_world.copy(), true_pixels
        glass, solid = self.survey(folder, wide * finer, high * finer)
        sheets = self.run(solid, False, clock, full)
        if glass:
            sheets |= self.run(glass, True, clock, full)
        for (number, key), sheet in sheets.items():
            if key == "Glow" and self.shaded[number - 1][0] != "M_Glass":
                light = sheet[..., :3][sheet[..., 3] > 0]
                if light.max() > .05:
                    grey = np.sort(light @ (.2126, .7152, .0722))
                    parts = [grey[int(len(grey) * q)] for q in (.02, .5, .98)]
                    shown = [int(255 * curve(np.full((1, 3), v / 1.2))[0, 0] + .5) for v in parts]
                    print(f"  {self.shaded[number - 1][0]} {number}: light {parts[0]:.2f} / {parts[1]:.2f} / {parts[2]:.2f} (darkest, middle, brightest) is shown as {shown[0]} / {shown[1]} / {shown[2]} of 255")
        self.dress(sheets)
        light = self.write(folder / "final.exr", wide, high, samples, True)[..., :3].astype(float)
        from PIL import Image
        Image.fromarray((curve(bloom(light, glare) / 1.2) * 255 + .5).astype(np.uint8)).save(path, quality=94)
        print(path, flush=True)


# --- Scenes --------------------------------------------------------------------------------------------------------

LIGHT, WARM = (1.5, 1.25, .9), (1.7, .85, .3)  # the colours of Surface::Light and Surface::WarmLight in PeakCity.cpp
FACES = dict(Roughness=.05, Cube=1, Shade=0, Frost=0, Soot=0, Burnt=1, Dirt=1, Color=(.32, .45, .47))
CAR = dict(Dirt=1, Ash=1, Wet=.6, Own=(0, 1, 0))


def lamp(s, middle, size, colour=LIGHT, level=1.0, watts=0.0, share=None, look=None, tone=None):
    """A box of light as CityLayout sets it, and the light that it throws into the room."""
    look = look or s.surface("M_LitPane", tuple(c * 1.3 * level for c in colour), Color=colour, Level=level)
    if watts:
        s.light((middle[0], middle[1], middle[2] - size[2] / 2 - 2), watts, tone or tuple(c / max(colour) for c in colour), size[:2])
    return s.box(middle, size, look, share=share)


def ground(s, colour=(.045, .045, .047), wet=.5):
    """Asphalt with worn and wet places."""
    look = s.stage.look(colour, .8, bump=wet)
    nodes, links = look.node_tree.nodes, look.node_tree.links
    shade, place = nodes["Principled BSDF"], nodes.new("ShaderNodeTexCoord")
    fine, broad = nodes.new("ShaderNodeTexNoise"), nodes.new("ShaderNodeTexNoise")
    fine.inputs["Scale"].default_value, broad.inputs["Scale"].default_value, broad.inputs["Detail"].default_value = 160, .7, 6
    dry, tone, bump = nodes.new("ShaderNodeMapRange"), nodes.new("ShaderNodeMapRange"), nodes.new("ShaderNodeBump")
    for node, low, high, first, second in ((dry, .42, .62, .22, .8), (tone, .3, .75, .4, 1.9)):
        for name, value in zip(("From Min", "From Max", "To Min", "To Max"), (low, high, first, second)):
            node.inputs[name].default_value = value
    bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = .5, .004
    mix = nodes.new("ShaderNodeVectorMath")
    mix.operation, mix.inputs[0].default_value = "SCALE", colour
    for node in (fine, broad):
        links.new(place.outputs["Object"], node.inputs["Vector"])
    links.new(broad.outputs[0], dry.inputs[0])
    links.new(fine.outputs[0], tone.inputs[0])
    links.new(fine.outputs[0], bump.inputs["Height"])
    links.new(bump.outputs[0], shade.inputs["Normal"])
    links.new(dry.outputs[0], shade.inputs["Roughness"])
    links.new(tone.outputs[0], mix.inputs["Scale"])
    links.new(mix.outputs[0], shade.inputs["Base Color"])
    return look


def fire(s, at, wide=120, high=170, watts=900):
    """Flames as thin glowing tongues: enough to be mirrored, and the light of them."""
    import random
    pick = random.Random(5)
    look = s.stage.look((1, .3, .05), 1, -2, 1)
    nodes, links = look.node_tree.nodes, look.node_tree.links
    place, ramp, split = nodes.new("ShaderNodeTexCoord"), nodes.new("ShaderNodeValToRGB"), nodes.new("ShaderNodeSeparateXYZ")
    links.new(place.outputs["Generated"], split.inputs[0])
    links.new(split.outputs[2], ramp.inputs[0])
    links.new(ramp.outputs[0], nodes["Principled BSDF"].inputs["Emission Color"])
    ramp.color_ramp.elements[0].color, ramp.color_ramp.elements[1].color = (9, 5.2, 1.6, 1), (.5, .05, .005, 1)
    ramp.color_ramp.elements.new(.45).color = (6, 2.0, .3, 1)
    for _ in range(26):
        x, y = pick.gauss(0, wide * .2), pick.gauss(0, wide * .2)
        tall = high * pick.uniform(.3, 1) * math.exp(-(x * x + y * y) / (wide * wide * .16))
        rings = [(tall / 100 * t, wide / 100 * .11 * (math.sin(math.pi * min(t * .8 + .2, 1)) ** 1.3 + .01) * (1 + .3 * pick.random())) for t in np.linspace(0, 1, 9)]
        s.stage.turned((at[0] + x) / 100, -(at[1] + y) / 100, at[2] / 100, rings, .8, look)
    for o in list(s.scene.objects):
        if o.name.startswith("turned"):
            o.visible_shadow = False
    s.light((at[0], at[1], at[2] + high * .45), watts, (1, .42, .12), radius=35)


def front(s, x, turn, middle, columns, rows, wide=140, high=150, across=230, up=290, low=130, wall=(.30, .25, .21), lit=.4, bars=1, first=0.0, share0=.05, look=None, deep=14):
    """A house front whose windows are models of the streets thread: panes with the surface M_Room, 14 cm back in the wall."""
    away = math.radians(turn)
    out, side = np.array((math.cos(away), math.sin(away), 0)), np.array((math.sin(away), -math.cos(away), 0))
    room = look or s.surface("M_Room", (.5, .33, .16), Color=(1, 1, 1), Seed=-1, Level=-1, Lit=lit, Bars=bars)
    body, stone = s.stage.look(wall, .85), s.stage.look((.42, .40, .36), .7)
    origin = np.array((x, middle, 0.0))
    total, tall = columns * across + 60, low + rows * up
    marks = [(-total / 2, total / 2, 0, low)]
    for row in range(rows):
        z = low + row * up
        edges = [-total / 2] + [e for c in range(columns) for e in ((c - (columns - 1) / 2) * across - wide / 2, (c - (columns - 1) / 2) * across + wide / 2)] + [total / 2]
        marks += [(a, b, z, z + high) for a, b in zip(edges[::2], edges[1::2])] + [(-total / 2, total / 2, z + high, z + up)]
    for a, b, bottom, top in marks:
        s.box(origin - out * 20 + side * (a + b) / 2 + (0, 0, first + (bottom + top) / 2), (40, b - a, top - bottom), body, turn)
    for row in range(rows):
        for column in range(columns):
            at = origin + side * (column - (columns - 1) / 2) * across + (0, 0, first + low + row * up)
            s.pane(at - out * deep + (0, 0, high / 2), (wide, high), room, turn, (share0 + (row * columns + column) * .381966) % 1)
            s.box(at + out * 1 + (0, 0, -4), (12, wide + 18, 8), stone, turn, bevel=.01)
            s.box(at + (0, 0, high + 7), (6, wide + 24, 14), stone, turn, bevel=.01)


def street(s, colours=True):
    s.box((0, 0, -10), (6000, 6000, 20), ground(s))
    s.box((-330, 0, 7), (300, 6000, 14), s.stage.look((.2, .195, .19), .75), bevel=.02)
    front(s, -480, 0, 0, 9, 3, lit=.45, low=120)
    front(s, 1500, 180, 0, 7, 2, lit=.6, low=420, wide=170, first=0)  # behind the camera, for the mirror
    front(s, 1500, 180, 0, 4, 1, 320, 222, 430, 380, 40, (.12, .13, .12), 1, 0, share0=.33)


def car(s, name="CarSedanOpen", paint=(.66, .655, .63), rough=.22, metal=0.0, eye=(330, 215, 150)):
    street(s)
    paint, glass = s.surface("M_Paint", Color=paint, Roughness=rough, Metallic=metal, **CAR), s.surface("M_Glass", **{**FACES, "Cube": 0, "Shade": .35})
    s.model(name, (0, 0, 0), 90, {"Paint": paint, "Glass": glass})
    lamp(s, (-150, 420, 520), (28, 50, 8), WARM, 1, 160, tone=(1, .6, .3))
    lamp(s, (-150, -900, 520), (28, 50, 8), WARM, 1, 160, tone=(1, .6, .3))
    s.light((900, -500, 900), 900, (.55, .7, 1), (900, 900), (0, 0, 0))
    fire(s, (150, -560, 0))
    s.camera(eye, (0, -20, 62), 62)


def office(s, eye=(470, 60, 160), look=(0, -40, 150), angle=80, power=1.0):
    """A corner room of a tower at night: window front at x = 0, 290 cm high, towers beyond it."""
    paint, dark = s.stage.look((.56, .55, .52), .8), s.stage.look((.05, .052, .058), .4, .6)
    tiles_, carpet = s.stage.look((.62, .61, .58), .9, scale=("tiles", .6, .6, (.6, .59, .56))), s.stage.look((.075, .08, .09), 1)
    s.box((330, 0, -10), (700, 1000, 20), carpet)
    s.box((330, 0, 300), (700, 1000, 20), tiles_)
    s.box((680, 0, 145), (20, 1000, 290), paint)
    for y in (-500, 500):
        s.box((330, y, 145), (700, 20, 290), paint)
    glass = s.surface("M_Glass", **FACES)
    for n, y in enumerate((-400, 0, 400)):  # WindowFrame: panes of 400 x 245 with mullions at 67 and a bar
        s.box((0, y, 153), (2, 400, 245), glass, share=.31 + n * .27)
        for off in (-200, -67, 67, 200):
            s.box((0, y + off, 153), (12, 6, 245), dark, bevel=.004)
        s.box((0, y, 153 + 62), (10, 134, 5), dark, bevel=.004)
        for z in (31, 276):
            s.box((0, y, z), (14, 400, 7), dark, bevel=.004)
    s.box((0, 0, 15), (24, 1000, 30), paint)
    s.box((0, 0, 285), (24, 1000, 14), paint)
    share = .11
    for x in (150, 410, 590):
        for y in (-320, 0, 320):
            share += .173
            lamp(s, (x, y, 287), (140, 28, 6), LIGHT, power, 34 * power, share % 1, tone=(1, .9, .75))
    s.prop("Desk", (120, -170, 0), 90, paint=(.35, .22, .12))
    screens_ = s.surface("M_LitPane", (.5, .55, .6), Color=LIGHT, Level=1.0)
    s.box((92, -170, 106), (1, 52, 30), screens_, share=.03)
    s.box((90, -170, 106), (3, 55, 33), s.stage.look((.015, .015, .017), .4), bevel=.004)
    s.box((88, -170, 82), (4, 6, 18), dark)
    s.prop("OfficeChair", (185, -170, 0), -90, paint=(.03, .03, .035))
    s.prop("Plant", (60, 200, 0), 40)
    s.prop("Filing", (60, 330, 0), 90, paint=(.4, .4, .38))
    import random
    pick = random.Random(3)
    for n in range(44):  # towers of the city beyond
        x, y, wide, high = pick.uniform(-30000, -7000), pick.uniform(-16000, 16000), pick.uniform(1800, 3400), pick.uniform(4000, 17000)
        s.box((x, y, high / 2 - 7000), (wide, wide, high), city(s, n))
    s.camera(eye, look, angle)


def city(s, n):
    """A tower far away: dark, with rows of windows of which some are lit."""
    look = s.stage.look((.02 + n * 1e-5, .022, .026), .6)
    nodes, links = look.node_tree.nodes, look.node_tree.links
    place, brick, grid, mix = nodes.new("ShaderNodeNewGeometry"), nodes.new("ShaderNodeTexWhiteNoise"), nodes.new("ShaderNodeVectorMath"), nodes.new("ShaderNodeMath")
    grid.operation, grid.inputs[1].default_value = "SNAP", (3.0, 3.0, 3.6)
    links.new(place.outputs["Position"], grid.inputs[0])
    links.new(grid.outputs[0], brick.inputs["Vector"])
    # Lit is one window in six, and between two of them is wall.
    inside, split, gaps = nodes.new("ShaderNodeVectorMath"), nodes.new("ShaderNodeSeparateXYZ"), []
    inside.operation, inside.inputs[1].default_value = "MODULO", (3.0, 3.0, 3.6)
    move = nodes.new("ShaderNodeVectorMath")
    move.inputs[1].default_value = (3000, 3000, 3600)
    links.new(place.outputs["Position"], move.inputs[0])
    links.new(move.outputs[0], inside.inputs[0])
    links.new(inside.outputs[0], split.inputs[0])
    across = nodes.new("ShaderNodeMath")
    across.operation = "MAXIMUM"  # one of the two runs along the wall, the other is the same everywhere on it
    links.new(split.outputs[0], across.inputs[0])
    links.new(split.outputs[1], across.inputs[1])
    for socket, edge in ((across.outputs[0], 1.3), (split.outputs[2], 1.9)):
        gap = nodes.new("ShaderNodeMath")
        gap.operation, gap.inputs[1].default_value = "GREATER_THAN", edge
        links.new(socket, gap.inputs[0])
        gaps.append(gap)
    chosen, both = nodes.new("ShaderNodeMath"), nodes.new("ShaderNodeMath")
    chosen.operation, chosen.inputs[1].default_value = "GREATER_THAN", .84
    both.operation = mix.operation = "MULTIPLY"
    links.new(brick.outputs["Value"], chosen.inputs[0])
    links.new(gaps[0].outputs[0], both.inputs[0])
    links.new(gaps[1].outputs[0], both.inputs[1])
    links.new(chosen.outputs[0], mix.inputs[0])
    links.new(both.outputs[0], mix.inputs[1])
    tone = nodes.new("ShaderNodeVectorMath")
    tone.operation, tone.inputs[0].default_value = "SCALE", (.55, .36, .18)
    links.new(mix.outputs[0], tone.inputs["Scale"])
    links.new(tone.outputs[0], nodes["Principled BSDF"].inputs["Emission Color"])
    nodes["Principled BSDF"].inputs["Emission Strength"].default_value = 1
    return look


def bedside(s):
    s.box((0, 0, -5), (600, 600, 10), s.stage.look((.16, .09, .05), .5))
    s.box((-60, 0, 140), (10, 600, 280), s.stage.look((.42, .40, .34), .9))
    s.box((-25, 0, 25), (44, 50, 50), s.stage.look((.13, .07, .035), .35), bevel=.01)
    shade = s.surface("M_Shade", (1.4, .75, .3), Color=WARM, Level=1.0)
    s.prop("TableLamp", (-22, 0, 50), 0, shade)
    s.light((-22, 0, 86), 7, (1, .6, .3), radius=4)
    s.prop("Mug", (-8, 16, 50), 30, paint=(.5, .48, .42))
    s.camera((75, 18, 92), (-22, 1, 78), 45)


SCENES = {
    "car": lambda s: car(s),
    "hatch": lambda s: car(s, "CarHatchback"),
    "office": lambda s: office(s),
    "panel2": lambda s: office(s, (330, 60, 165), (410, 0, 287), 60),
    "panel8": lambda s: office(s, (660, 440, 165), (60, -160, 235), 60),
    "lamp": bedside,
    "front": lambda s: (s.box((0, 0, -10), (8000, 8000, 20), ground(s)), front(s, 0, 0, 0, 5, 4, lit=.55), s.light((900, 300, 700), 700, (1, .62, .32), (60, 60), (0, 0, 300)),
                        s.camera((1250, -220, 170), (0, 0, 590), 62)),
    "near": lambda s: (s.box((0, 0, -10), (8000, 8000, 20), ground(s)), front(s, 0, 0, 0, 3, 1, lit=1, low=95, share0=.24), s.light((400, 300, 500), 90, (1, .62, .32), (60, 60), (0, 0, 100)),
                       s.camera((330, -210, 165), (0, 20, 165), 75)),
    "shop": lambda s: (s.box((0, 0, -10), (8000, 8000, 20), ground(s)), front(s, 0, 0, 0, 2, 1, 320, 222, 380, 330, 30, (.08, .10, .09), 1, 0, share0=.33), s.light((400, 500, 500), 90, (1, .62, .32), (60, 60), (0, 0, 100)),
                       s.camera((470, -160, 165), (0, 0, 150), 80)),
    "monitor": lambda s: desk(s),
}


def desk(s):
    s.box((0, 0, 70), (90, 260, 4), s.stage.look((.45, .33, .2), .4), bevel=.005)
    s.box((-60, 0, 140), (10, 700, 280), s.stage.look((.42, .42, .40), .9))
    look, black = s.surface("M_LitPane", (.4, .45, .5), Color=LIGHT, Level=1.0), s.stage.look((.015, .015, .017), .4)
    for n, (y, turn, share) in enumerate(((66, -18, .037), (0, 0, .5), (-66, 18, .93))):
        away = math.radians(turn)
        back = np.array((-22 + 6 * abs(y) / 60, y, 102))
        s.box(back, (3, 55, 33), black, turn, bevel=.004)
        s.box(back + (1.2 * math.cos(away), 1.2 * math.sin(away), 0), (1, 52, 30), look, turn, share)
        s.box(back - (3, 0, 20), (4, 6, 26), black)
        s.box(back - (0, 0, 29), (18, 26, 1.4), black, bevel=.003)
    s.box((14, 0, 73), (15, 45, 2), black, bevel=.004)
    s.prop("Mug", (12, 42, 72), 30, paint=(.5, .1, .05))
    lamp(s, (120, 0, 287), (140, 28, 6), LIGHT, 1, 40, tone=(1, .9, .75))
    s.camera((78, 8, 122), (-20, 0, 99), 80)


if __name__ == "__main__":
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    out_, props_, *names_ = sys.argv[1:]
    more_ = {name.split("=")[0]: float(name.split("=")[1]) if "." in name else int(name.split("=")[1]) for name in names_ if "=" in name}
    for name_ in names_:
        if "=" not in name_:
            print(name_)
            set_ = Set(props_)
            SCENES[name_](set_)
            set_.draw(pathlib.Path(out_) / f"{name_}.jpg", **more_)
