"""Draws the surfaces of the game close up, in a corner of a room or on the street, lit by a lamp and with bounced light.

    python Assets/render/closeups.py <folder for the pictures> [office flat tiles ...] [--size 960x600] [--samples 96] [--old <commit>] [--quality low]

Every pixel is worked out by the game's own shader code (shader.py), only the light is Blender's. --old draws the same places with the
materials of an earlier commit. The pictures of surfaces.json have to be there: python Tools/assets/fetch.py. Needs bpy, numpy, Pillow and clang++.
"""
import json
import math
import pathlib
import subprocess
import sys
import tempfile

import bpy
import numpy

sys.dont_write_bytecode = True
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import shader  # noqa: E402

ROOT = shader.ROOT
CLEAN, USED = (0.0, 0.0), (1.0, 0.0)  # soil and wet, as Core/Soil.h gives them to each block
WARM, COOL, SODIUM, FIRE = (1.0, 0.72, 0.45), (0.55, 0.72, 1.0), (1.0, 0.76, 0.52), (1.0, 0.36, 0.08)

# Blocks: surface, centre and half size in centimetres, soil and wet. Lamps: place, what they look at, width in centimetres, watts, colour.
# Views: from, to, degrees across. All with Unreal's axes: x forwards, y to the right, z up.
ROOM = [(280, 0, 130, 10, 400, 150), (0, 0, -10, 300, 400, 10)]
SCENES = {
    "office": dict(wall="Plaster", floor="OfficeCarpet", state=(0.25, 0.0), lamps=[((60, -170, 262), (120, -100, 0), 60, 60, WARM), ((-60, 380, 150), (200, 0, 60), 160, 9, COOL)]),
    "flat": dict(wall="Plaster", floor="WoodFloor", state=(0.15, 0.0), lamps=[((170, -150, 150), (270, -60, 40), 26, 38, WARM), ((40, 390, 150), (200, 0, 30), 170, 14, COOL)]),
    "tiles": dict(wall="KitchenTiles", floor="FloorTiles", state=(0.45, 0.0), lamps=[((90, -150, 262), (150, -90, 0), 60, 55, WARM), ((-40, 380, 150), (200, 0, 40), 160, 12, COOL)]),
    "lobby": dict(wall="Plaster", floor="LobbyStone", state=(0.6, 0.0), lamps=[((90, -150, 262), (150, -90, 0), 60, 55, WARM), ((-40, 380, 150), (200, 0, 40), 160, 12, COOL)]),
    "concrete": dict(wall="Concrete", floor="DarkConcrete", state=(1.0, 0.0), lamps=[((60, -170, 262), (160, -100, 0), 40, 60, WARM), ((-60, 380, 150), (200, 0, 60), 160, 12, COOL)]),
    "ceiling": dict(wall="Plaster", floor="OfficeCarpet", ceiling="CeilingPanels", state=(0.25, 0.0), lamps=[((60, -170, 200), (120, -100, 262), 50, 40, WARM), ((-60, 380, 150), (200, 0, 160), 160, 12, COOL)]),
}
VIEWS = {"1m": ((170, 35, 92), (264, -30, 28), 62), "4m": ((-135, 95, 165), (270, -40, 62), 62), "wall": ((185, 20, 140), (270, -28, 132), 50), "floor": ((165, 30, 100), (205, -10, 0), 50)}
STREET_VIEWS = {"1m": ((-60, 0, 100), (30, 12, 0), 62), "4m": ((-330, 0, 165), (60, 20, 20), 62), "floor": ((0, 0, 110), (45, 8, 0), 50)}
for name, water in (("street_dry", 0.0), ("street_wet", 0.5)):
    SCENES[name] = dict(floor="Street", kerb=True, state=(1.0, 0.0), numbers={"Water": water} if water else {"Water": -1.0}, ground=(-2528.0, -1789.0),
                        lamps=[((420, -230, 520), (260, -60, 0), 40, 900, SODIUM), ((330, 330, 60), (200, 100, 0), 70, 130, FIRE)], glow=[((345, 345, 45), 38, FIRE, 60.0)])


def turn(vector):
    return numpy.asarray(vector, float) / numpy.linalg.norm(vector)


class Camera:
    def __init__(self, view, size):
        (at, to, across), (self.width, self.height) = view, size
        self.at = numpy.array(at, float)
        self.ahead = turn(numpy.array(to, float) - self.at)
        self.right = turn(numpy.cross((0, 0, 1), self.ahead))
        self.up = numpy.cross(self.ahead, self.right)
        self.spread = math.tan(math.radians(across) / 2)
        self.across = across

    def ways(self, x, y):
        """Directions through points of the picture, in pixels from the top left. One step along `ahead` long."""
        a = (x / self.width * 2 - 1) * self.spread
        b = (1 - y / self.height * 2) * self.spread * self.height / self.width
        return self.ahead + a[..., None] * self.right + b[..., None] * self.up


class Face:
    """One side of a block. `side` is the axis it looks along, `sign` which way."""

    def __init__(self, block, side, sign):
        self.name, self.centre, self.half, self.edges, self.state = block
        self.side, self.sign = side, sign
        self.normal = numpy.eye(3)[side] * sign
        self.middle = self.centre + self.normal * self.half[side]

    def corners(self):
        a, b = [axis for axis in range(3) if axis != self.side]
        for s, t in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            point = self.middle.copy()
            point[a] += s * self.half[a]
            point[b] += t * self.half[b]
            yield point

    def look(self, material, points, eyes, depths):
        """points: (count, 3, 3), of the pixel, the one to the right and the one below."""
        scale = self.half * 2 / 100
        return material.run((points - self.centre) / scale, self.normal, eyes, depths, numpy.diag(scale), 0.5, (*self.edges, *self.centre, *self.state))


def seen(face, material, camera, finer):
    """What the camera sees on the face: pictures as large as the view, `finer` times as fine."""
    w, h = camera.width * finer, camera.height * finer
    x, y = numpy.meshgrid((numpy.arange(w) + 0.5) / finer, (numpy.arange(h) + 0.5) / finer)
    points, depths, keep = [], [], numpy.ones((h, w), bool)
    for dx, dy in ((0, 0), (1, 0), (0, 1)):
        ways = camera.ways(x + dx, y + dy)
        facing = ways @ face.normal
        far = ((face.middle - camera.at) @ face.normal) / numpy.where(abs(facing) < 1e-6, -1e-6, facing)
        keep &= (far > 1) & (far < 30000)
        points.append(camera.at + ways * far[..., None])
        depths.append(far)
    slack = 0.03 * depths[0] + 0.5
    for axis in range(3):
        if axis != face.side:
            keep &= abs(points[0][..., axis] - face.centre[axis]) < face.half[axis] + slack
    out = {name: numpy.zeros((h, w, size), "float32") for name, size in shader.OUTPUTS.items()}
    if keep.any():
        at = numpy.stack([point[keep] for point in points], 1)
        eyes = camera.at - at
        eyes /= numpy.linalg.norm(eyes, axis=-1, keepdims=True)
        for name, values in face.look(material, at, eyes, numpy.stack([depth[keep] for depth in depths], 1)).items():
            out[name][keep] = values
    return out, keep


def plain(face, material, step=0.6, most=1024):
    """The whole face from the front, for what is only seen in mirrors and by bounced light."""
    a, b = [axis for axis in range(3) if axis != face.side]
    w, h = (int(min(most, max(4, 2 * face.half[axis] / step))) for axis in (a, b))
    s, t = numpy.meshgrid((numpy.arange(w) + 0.5) / w * 2 - 1, (numpy.arange(h) + 0.5) / h * 2 - 1)
    points = numpy.repeat((numpy.zeros((h * w, 3)) + face.middle)[:, None], 3, 1)
    points[..., a] += (s.reshape(-1, 1) + numpy.array([0, 2 / w, 0])) * face.half[a]
    points[..., b] += (t.reshape(-1, 1) + numpy.array([0, 0, 2 / h])) * face.half[b]
    count = len(points)
    out = face.look(material, points, numpy.broadcast_to(face.normal, (count, 3, 3)), numpy.full((count, 3), step / 0.002))
    return {name: values.reshape(h, w, -1) for name, values in out.items()}


def image(name, values, down=True):
    h, w, size = values.shape
    full = numpy.ones((h, w, 4), "float32")
    full[..., :size] = values
    made = bpy.data.images.new(name, w, h, alpha=False, float_buffer=True, is_data=True)
    made.pixels.foreach_set((full[::-1] if down else full).reshape(-1))
    made.pack()
    return made


BLENDER = numpy.array([1, -1, 1])  # its y points the other way


class Look:
    """A Blender material that shows the worked out pictures."""

    def __init__(self, name, seen_, plain_):
        self.material = bpy.data.materials.new(name)
        self.material.use_nodes = True
        tree = self.material.node_tree
        tree.nodes.clear()
        self.tree = tree
        out, body = self.node("ShaderNodeOutputMaterial"), self.node("ShaderNodeBsdfPrincipled")
        tree.links.new(body.outputs[0], out.inputs[0])
        window, uv = self.node("ShaderNodeTexCoord").outputs["Window"], self.node("ShaderNodeTexCoord").outputs["UV"]
        first = self.node("ShaderNodeLightPath").outputs["Is Camera Ray"]
        pack = lambda values: numpy.dstack([values["MP_ROUGHNESS"], values["MP_METALLIC"], values["MP_SPECULAR"]])  # noqa: E731
        tone = lambda values: values["MP_BASE_COLOR"] * (0.45 + 0.55 * values["MP_AMBIENT_OCCLUSION"])  # noqa: E731
        colour = self.either(first, self.read(name + " c", tone(seen_), window), self.read(name + " d", tone(plain_), uv, False))
        rest = self.either(first, self.read(name + " r", pack(seen_), window), self.read(name + " s", pack(plain_), uv, False))
        parts = self.node("ShaderNodeSeparateColor")
        tree.links.new(rest, parts.inputs[0])
        tree.links.new(colour, body.inputs["Base Color"])
        tree.links.new(parts.outputs[0], body.inputs["Roughness"])
        tree.links.new(parts.outputs[1], body.inputs["Metallic"])
        tree.links.new(parts.outputs[2], body.inputs["Specular IOR Level"])
        bent = self.read(name + " n", seen_["MP_NORMAL"] * BLENDER, window)
        tree.links.new(self.either(first, bent, self.node("ShaderNodeNewGeometry").outputs["Normal"]), body.inputs["Normal"])

    def node(self, kind):
        return self.tree.nodes.new(kind)

    def read(self, name, values, place, down=True):
        node = self.node("ShaderNodeTexImage")
        node.image, node.interpolation, node.extension = image(name, values, down), "Linear", "EXTEND"
        self.tree.links.new(place, node.inputs[0])
        return node.outputs[0]

    def either(self, first, yes, no):
        node = self.node("ShaderNodeMix")
        node.data_type = "RGBA"
        self.tree.links.new(first, node.inputs["Factor"])
        colours = [pin for pin in node.inputs if pin.type == "RGBA"]
        self.tree.links.new(no, colours[0])
        self.tree.links.new(yes, colours[1])
        return next(pin for pin in node.outputs if pin.type == "RGBA")


def quad(name, face, material):
    mesh = bpy.data.meshes.new(name)
    points = [tuple(corner * BLENDER / 100) for corner in face.corners()]
    mesh.from_pydata(points, [], [(0, 1, 2, 3)])
    layer = mesh.uv_layers.new()
    for loop, uv in zip(layer.data, ((0, 0), (1, 0), (1, 1), (0, 1))):
        loop.uv = uv
    mesh.materials.append(material)
    thing = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(thing)
    mesh.update()
    if mesh.polygons[0].normal.dot(tuple(face.normal * BLENDER)) < 0:
        mesh.flip_normals()


def blocks_of(scene, entries):
    """The corner of a room: a wall at the far end and a floor. The edge numbers are the ones that EdgeCover.h would give them."""
    state = scene["state"]
    if "kerb" in scene:
        x, y = scene["ground"]
        return [((scene["floor"], numpy.array([x, y, -30.0]), numpy.array([1500.0, 1500.0, 30.0]), (0.0, 0.0, 0.0), state), [(2, 1)])], numpy.array([x, y, 0.0])
    foot, top = 1 << 10, 1 << 11  # of the wall's near side
    made = [((scene["wall"], numpy.array([280.0, 0, 150]), numpy.array([10.0, 400, 150]), (0.0, float((1 << 2) | (1 << 3)), 0.0), state), [(0, -1)]),
            ((scene["floor"], numpy.array([0.0, 0, -10]), numpy.array([270.0, 400, 10]), (0.0, 0.0, float(1 << 9)), state), [(2, 1)])]
    if "ceiling" in scene:
        made.append(((scene["ceiling"], numpy.array([0.0, 0, 275]), numpy.array([270.0, 400, 5]), (0.0, 0.0, 0.0), state), [(2, -1)]))
    return made, numpy.zeros(3)


def lamp(place, to, width, watts, colour):
    data = bpy.data.lights.new("lamp", "AREA")
    data.size, data.energy, data.color = width / 100, watts, colour
    thing = bpy.data.objects.new("lamp", data)
    bpy.context.scene.collection.objects.link(thing)
    thing.location = tuple(numpy.array(place) * BLENDER / 100)
    way = (numpy.array(to, float) - numpy.array(place)) * BLENDER
    import mathutils
    thing.rotation_euler = mathutils.Vector(way).to_track_quat("-Z", "Y").to_euler()


def draw(name, view_name, view, entries, loaded, target, size, samples, quality="epic", finer=2):
    scene = SCENES[name]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    blocks, shift = blocks_of(scene, entries)
    view = (numpy.array(view[0]) + shift, numpy.array(view[1]) + shift, view[2])
    camera = Camera(view, size)
    for block, sides in blocks:
        entry = entries[block[0]]
        material = shader.surface(entry, loaded, quality, scene.get("numbers") if "street" in entry["materials"]["surface"] else None)
        for side, sign in sides:
            face = Face(block, side, sign)
            shown, keep = seen(face, material, camera, finer)
            colour = shown["MP_BASE_COLOR"][keep]
            if keep.any():
                print(f"  {block[0]}: {material.reads}+{material.in_loops} reads, albedo {colour.mean(0).round(3)}, roughness {shown['MP_ROUGHNESS'][keep].mean():.2f} ({shown['MP_ROUGHNESS'][keep].std():.2f})", flush=True)
            quad(f"{block[0]}{side}", face, Look(f"{block[0]}{side}", shown, plain(face, material)).material)
    for place, to, width, watts, colour in scene["lamps"]:
        lamp(numpy.array(place) + shift, numpy.array(to) + shift, width, watts, colour)
    world = bpy.data.worlds.new("night")
    bpy.context.scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.012, 0.017, 0.03, 1) if "kerb" in scene else (0.05, 0.048, 0.045, 1)
    eye = bpy.data.cameras.new("eye")
    eye.angle, eye.sensor_fit, eye.clip_end = math.radians(view[2]), "HORIZONTAL", 1000
    thing = bpy.data.objects.new("eye", eye)
    bpy.context.scene.collection.objects.link(thing)
    import mathutils
    thing.location = tuple(camera.at * BLENDER / 100)
    axes = [camera.right * BLENDER, camera.up * BLENDER, -camera.ahead * BLENDER]
    thing.rotation_euler = mathutils.Matrix([[axes[c][r] for c in range(3)] for r in range(3)]).to_euler()
    settings = bpy.context.scene
    settings.camera = thing
    settings.render.engine = "CYCLES"
    settings.cycles.samples, settings.cycles.use_denoising, settings.cycles.max_bounces = samples, True, 5
    settings.cycles.use_adaptive_sampling = True
    settings.cycles.adaptive_threshold = 0.03
    settings.cycles.sample_clamp_indirect = 4
    settings.render.threads_mode, settings.render.threads = "FIXED", 2
    settings.render.resolution_x, settings.render.resolution_y = size
    settings.view_settings.view_transform, settings.view_settings.exposure = "AgX", scene.get("exposure", 0.6)
    settings.view_settings.look = "AgX - Medium High Contrast"
    settings.render.image_settings.file_format, settings.render.image_settings.quality = "JPEG", 93
    settings.render.filepath = str(target)
    bpy.ops.render.render(write_still=True)


def main(words):
    options = {}
    names = []
    words = list(words)
    while words:
        word = words.pop(0)
        if word.startswith("--"):
            options[word[2:]] = words.pop(0)
        else:
            names.append(word)
    target = pathlib.Path(names.pop(0))
    target.mkdir(parents=True, exist_ok=True)
    size = tuple(int(part) for part in options.get("size", "960x600").split("x"))
    folder, manifest = None, (ROOT / "Assets" / "manifest" / "surfaces.json").read_text(encoding="utf-8")
    if "old" in options:
        show = lambda path: subprocess.run(["git", "-C", str(ROOT), "show", f"{options['old']}:{path}"], capture_output=True, text=True, check=True).stdout  # noqa: E731
        folder = pathlib.Path(tempfile.mkdtemp())
        for file in ("peak_surface.py", "peak_assets.py"):
            (folder / file).write_text(show(f"Content/Python/{file}"), encoding="utf-8")
        manifest = show("Assets/manifest/surfaces.json")
    entries = {entry["id"].split("/")[1]: entry for entry in json.loads(manifest)}
    loaded = shader.Loaded("peak_surface", folder)
    views = options.get("views", "1m,4m").split(",")
    for name in names or SCENES:
        for view in views:
            path = target / f"{name}_{view}{'_before' if folder else ''}{options.get('mark', '')}.jpg"
            print(path.name, flush=True)
            draw(name, view, (STREET_VIEWS if "kerb" in SCENES[name] else VIEWS)[view], entries, loaded, path, size, int(options.get("samples", 96)), options.get("quality", "epic"))


if __name__ == "__main__":
    main(sys.argv[1:])
