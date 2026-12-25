"""What the game's own shaders give for every point of the picture.

Cycles first writes down what the eye meets at each point: the number of the surface, the place, the normal and the coordinates, once with the
panes and once without them. On these points the shader code of Content/Python/peak_surface.py and peak_shine.py runs without Unreal, by way of
Assets/render, with the numbers that the game gives to each block and model. The results are maps as large as the view, twice as fine as the
picture. The materials of looks.py look themselves up in them where the camera sees them.

Everything here is in the axes and centimetres of the game.
"""
import pathlib
import struct
import sys
import tempfile
import time

import bpy
import numpy as np

ROOT = pathlib.Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "Assets" / "render"))

import shader  # noqa: E402
import shaders  # noqa: E402
from closeups import Camera  # noqa: E402

FLIP = np.array([1.0, -1.0, 1.0])  # the game's axes are left-handed, Blender's are not
FINER = 2  # points of the maps for one of the picture, each way
SLOTS = 128  # more than there are surfaces on models
STAGE = "peak_stage"  # of the scene, for the materials: 1 while the panes are written down, 2 for what is behind them, 0 for the picture
MAPS = {"Base": ("Base", "Rough"), "Bend": ("Bend", "Metal"), "Glow": ("Glow", "Shine"), "Code": ("Code", "Coat", "CoatRough", "Cover")}
OTHERWISE = {"Rough": 0.5, "Shine": 0.5}
CLOCK = 3.0  # seconds, for the television and what else moves
AT_ONCE = 250000  # points


class Points:
    """Points on surfaces. beside holds each with the ones that the next pixels to the right and below see."""

    def __init__(self, pixels, thing, normal, beside, eye, ahead):
        to = eye - beside
        away = np.linalg.norm(to, axis=-1)
        self.thing, self.normal, self.beside, self.count = thing, normal, beside, len(thing)
        self.eyes, self.depths = to / away[..., None], -(to * ahead).sum(-1)
        self.axes, self.chance, self.numbers = pixels.axes[thing], pixels.chance[thing], pixels.numbers[thing]
        self.level, self.tint, self.seed = pixels.level[thing], pixels.tint[thing], pixels.seed[thing]
        self.inside = np.einsum("nki,nij->nkj", beside - pixels.origin[thing][:, None], pixels.back[thing])
        self.uv = None  # with how it changes to the right and down


class Pixels:
    def __init__(self, level, size, threads):
        self.size, self.threads = (size[0] * FINER, size[1] * FINER), threads
        self.eye = np.array(level["eye"])
        self.camera = Camera((level["eye"], level["at"], level["fov"]), size)
        self.skins, self.models, self.pictures, self.known = [None], [], {}, {}  # code 0 is for what has no such surface
        self.maps = {layer: {name: self.blank(f"{layer} {name}") for name in MAPS} for layer in ("solid", "pane")}
        self.panes = set()  # which surfaces are looked through

    def blank(self, name):
        image = bpy.data.images.new(name, *self.size, alpha=True, float_buffer=True, is_data=True)
        image.alpha_mode, image.use_half_precision = "CHANNEL_PACKED", False
        return image

    # ------------------------------------------------------------ what stands there

    def set_blocks(self, rows, chance):
        """The blocks of dump.cpp. The code of a face is its block * 6 + face + 1."""
        self.blocks = len(rows)
        self.half, self.owner = rows[:, 14:17], np.zeros(len(rows), int)
        units = rows[:, 5:14].reshape(-1, 3, 3)
        self.units = units
        self.origin, self.axes, self.chance = rows[:, 2:5], units * (self.half * 0.02)[..., None], chance
        self.numbers = np.column_stack([rows[:, 20:23], rows[:, 17:20], rows[:, 25], np.zeros(len(rows))])  # peak_surface.py says what they are
        self.level, self.tint, self.seed = rows[:, 24], np.ones((len(rows), 3)), np.full(len(rows), -1.0)
        self.back = np.linalg.inv(self.axes)

    def model(self, turn, move, chance=None, tint=(1.0, 1.0, 1.0), seed=-1.0):
        """The number of a model for its pass_index; turn has its axes as columns. The code of its surface is -(number * SLOTS + slot)."""
        self.models.append((turn.T, move, (len(self.models) * 0.618034) % 1.0 if chance is None else chance, tint, seed))
        return len(self.models) - 1

    def skin(self, run, pane=False):
        """A new surface with the shader run. Gives its number."""
        self.skins.append(run)
        if pane:
            self.panes.add(len(self.skins) - 1)
        return len(self.skins) - 1

    def close(self):
        """All models are there: they follow the blocks in every table."""
        if self.models:
            axes, origin, chance, tint, seed = (np.array(column, float) for column in zip(*self.models))
            count = len(axes)
            self.axes, self.origin = np.concatenate([self.axes, axes]), np.concatenate([self.origin, origin])
            self.back = np.concatenate([self.back, np.linalg.inv(axes)])
            self.chance, self.seed = np.concatenate([self.chance, chance]), np.concatenate([self.seed, seed])
            self.tint, self.level = np.concatenate([self.tint, tint]), np.concatenate([self.level, np.ones(count)])
            self.numbers = np.concatenate([self.numbers, np.zeros((count, 8))])
            self.models = []

    # ------------------------------------------------------------ the shaders

    def surface(self, entry):
        """M_RealSurface or M_RealStreet with the pictures and numbers of an entry of surfaces.json."""
        if "real" not in self.known:
            self.known["real"] = shader.Loaded("peak_surface")
        material = shader.surface(entry, self.known["real"])

        def run(p):
            out = material.run(p.inside, p.normal[:, None], p.eyes, p.depths, p.axes, p.chance, p.numbers, self.threads)
            shade = 0.45 + 0.55 * out["MP_AMBIENT_OCCLUSION"]
            return {"Base": out["MP_BASE_COLOR"] * shade, "Rough": out["MP_ROUGHNESS"], "Metal": out["MP_METALLIC"], "Shine": out["MP_SPECULAR"], "Bend": out["MP_NORMAL"]}
        return run

    def shine(self, name, **given):
        """One of the shaders of peak_shine.py with what its material instance sets."""
        if not self.pictures:
            built = ROOT / "Assets" / "Built" / "Shine"
            self.pictures = {each: shaders.picture(built / f"{each}.png", each != "Smudges", each == "Smudges") for each in ("Rooms", "Screens", "Smudges")}
        made = shaders.Shader(name, self.pictures)
        grain = np.random.default_rng(1)

        def run(p):
            numbers = {"Facing": p.normal, "Eye": p.eyes[:, 0], "Pixel": p.depths[:, :1] * 0.002, "Share": p.chance[:, None], "Clock": CLOCK, "Full": 1.0,
                       "Grain": grain.random((p.count, 1)), "Inside": p.inside[:, 0], "AxisX": p.axes[:, 0], "AxisY": p.axes[:, 1], "AxisZ": p.axes[:, 2],
                       "Level": p.level[:, None], "Burnt": p.level[:, None], "Seed": p.seed[:, None], **given}
            if "Uv" in made.inputs:
                numbers |= {"Uv": p.uv[:, 0], "DUvX": p.uv[:, 1], "DUvY": p.uv[:, 2], "DAtX": p.beside[:, 1] - p.beside[:, 0], "DAtY": p.beside[:, 2] - p.beside[:, 0]}
            if name == "M_Paint":
                numbers["Color"] = np.asarray(given["Color"]) * p.tint
            out = made(p.count, **{key: value for key, value in numbers.items() if made.inputs.get(key)})
            if "Open" in out:
                out["Base"] = out["Base"] * (0.45 + 0.55 * out["Open"])
            return {key: np.nan_to_num(value) for key, value in out.items()}
        return run

    def mean(self, run, blocks, points=96):
        """What each of these blocks looks like from afar, for bounced light and mirrors: colour and glow in the middle of many points."""
        dice, side = np.random.default_rng(9), np.repeat(blocks, points)
        half = self.half[side]
        area = np.stack([half[:, 1] * half[:, 2], half[:, 0] * half[:, 2], half[:, 0] * half[:, 1]], 1)
        face = (np.cumsum(area, 1) / area.sum(1, keepdims=True) < dice.random((len(side), 1))).sum(1).clip(0, 2)
        local = dice.uniform(-1.0, 1.0, (len(side), 3))
        way = np.where(dice.random(len(side)) < 0.5, -1.0, 1.0)
        local[np.arange(len(side)), face] = way
        units = self.units[side]
        at = self.origin[side] + np.einsum("ni,nij->nj", local * half, units)
        normal = units[np.arange(len(side)), face] * way[:, None]
        beside = np.stack([at, at + units[np.arange(len(side)), (face + 1) % 3], at + units[np.arange(len(side)), (face + 2) % 3]], 1)
        out = run(Points(self, side, normal, beside, (at + normal * 500.0)[:, None], -normal[:, None]))
        return [out[key].reshape(len(blocks), points, 3).mean(1) if key in out else np.zeros((len(blocks), 3)) for key in ("Base", "Glow")]

    # ------------------------------------------------------------ the first pass

    def survey(self, scene):
        """{layer: code, place, normal and coordinates of every point}"""
        view = scene.view_layers[0]
        view.use_pass_position = view.use_pass_object_index = True
        view.pass_alpha_threshold = 0.5
        for name, kind in (("Code", "VALUE"), ("Facing", "COLOR"), ("Uv", "COLOR")):
            aov = view.aovs.add()
            aov.name, aov.type = name, kind
        # Lamps, flames and what is far away have nothing to tell.
        away = [thing for thing in scene.objects if not thing.hide_render and (thing.type == "LIGHT" or not thing.visible_diffuse)]
        for thing in away:
            thing.hide_render = True
        cycles, settings = scene.cycles, scene.render.image_settings
        scene.render.engine, cycles.samples, cycles.use_denoising, cycles.max_bounces, cycles.use_adaptive_sampling = "CYCLES", 1, False, 0, False
        cycles.pixel_filter_type, cycles.filter_width, cycles.transparent_max_bounces = "BOX", 0.01, 24
        scene.render.resolution_x, scene.render.resolution_y = self.size
        scene.render.threads_mode, scene.render.threads = "FIXED", self.threads
        settings.media_type, settings.file_format, settings.color_depth = "MULTI_LAYER_IMAGE", "OPEN_EXR_MULTILAYER", "32"
        settings.exr_codec, settings.use_exr_interleave = "NONE", True
        layers = {}
        with tempfile.TemporaryDirectory() as folder:
            scene.render.filepath = str(pathlib.Path(folder) / "survey.exr")
            for stage, layer in ((1, "pane"), (2, "solid")):
                if stage == 2 or self.panes:
                    scene[STAGE] = float(stage)
                    bpy.ops.render.render(write_still=True)
                    layers[layer] = read_layers(scene.render.filepath)
        scene[STAGE] = 0.0
        for thing in away:
            thing.hide_render = False
        while view.aovs:
            view.active_aov_index = 0
            bpy.ops.scene.view_layer_remove_aov()
        view.use_pass_position = view.use_pass_object_index = False
        cycles.pixel_filter_type, cycles.filter_width = "BLACKMAN_HARRIS", 1.5
        settings.media_type = "IMAGE"
        scene.render.resolution_x, scene.render.resolution_y = (length // FINER for length in self.size)
        return layers

    def work_out(self, scene):
        """Fills the maps. Gives the number of the model that each of their points shows, 0 also for what is none."""
        started = time.time()
        self.close()
        layers = self.survey(scene)
        done = time.time()
        for layer, found in layers.items():
            code = np.rint(found["Code.X"]).astype(int).ravel()
            thing = np.where(code > 0, (code - 1) // 6, self.blocks + -code // SLOTS)
            slot = np.where(code > 0, self.owner[np.minimum(thing, self.blocks - 1)], -code % SLOTS)
            maps = {name: np.zeros((len(code), 4), np.float32) for name in MAPS}
            for number in np.unique(slot[code != 0]):
                if (number in self.panes) != (layer == "pane"):
                    continue
                rows = np.nonzero((code != 0) & (slot == number))[0]
                for first in range(0, len(rows), AT_ONCE):
                    some = rows[first:first + AT_ONCE]
                    self.fill(maps, some, self.skins[number](self.points(found, some, code, thing[some])), code[some])
            for name, values in maps.items():
                image = self.maps[layer][name]
                image.pixels.foreach_set(values.reshape(self.size[1], self.size[0], 4)[::-1].ravel())
                image.update()
        print(f"{done - started:.0f} s to survey, {time.time() - done:.0f} s for the game's shaders")
        return np.rint(layers["solid"]["Object Index.X"]).astype(int)

    def points(self, found, rows, code, thing):
        """The points of some pixels, whose surface goes on flat to the next ones."""
        wide = self.size[0]
        x, y = rows % wide + 0.5, rows // wide + 0.5
        boxed = code[rows[0]] > 0
        if boxed:
            face = (code[rows] - 1) % 6
            normal = self.units[thing, face // 2] * np.where(face % 2, 1.0, -1.0)[:, None]
            on = self.origin[thing] + normal * self.half[thing, face // 2][:, None]
        else:
            normal = np.stack([found[f"Facing.{part}"].ravel()[rows] for part in "RGB"], 1) * FLIP
            normal = normal / np.maximum(np.linalg.norm(normal, axis=1, keepdims=True), 1e-6)
            on = np.stack([found[f"Position.{part}"].ravel()[rows] for part in "XYZ"], 1) * FLIP * 100.0
        deep, beside = ((on - self.eye) * normal).sum(1), []
        for right, below in ((0, 0), (1, 0), (0, 1)):
            way = self.camera.ways((x + right) / FINER, (y + below) / FINER)
            along = (way * normal).sum(1)
            reach = deep / np.where(np.abs(along) < 1e-6, -1e-6, along)
            if right or below:
                reach = np.clip(np.where(reach > 0.0, reach, 1e9), beside[0][1] * 0.6, beside[0][1] * 1.7)
            beside.append((self.eye + way * reach[:, None], reach))
        points = Points(self, thing, normal, np.stack([at for at, _ in beside], 1), self.eye, self.camera.ahead)
        if not boxed:
            uv = np.stack([found[f"Uv.{part}"].ravel() for part in "RG"], 1)
            points.uv = np.stack([uv[rows], *(self.change(uv, code, rows, step) for step in (1, wide))], 1)
        return points

    @staticmethod
    def change(uv, code, rows, step):
        """How the coordinates change to the next pixel, or from the last one where the surface ends."""
        after, before = np.minimum(rows + step, len(code) - 1), np.maximum(rows - step, 0)
        return np.where((code[after] == code[rows])[:, None], uv[after] - uv[rows], np.where((code[before] == code[rows])[:, None], uv[rows] - uv[before], 0.0))

    @staticmethod
    def fill(maps, rows, out, code):
        out = {**out, "Code": code[:, None]}
        if "Bend" in out:
            out["Bend"] = out["Bend"] * FLIP
        for name, parts in MAPS.items():
            at = 0
            for part in parts:
                wide = 3 if part in ("Base", "Bend", "Glow") else 1
                maps[name][rows, at:at + wide] = out.get(part, OTHERWISE.get(part, 0.0))
                at += wide


def read_layers(path):
    """The channels of a picture that Blender wrote without compression, by name, rows from the top."""
    data = pathlib.Path(path).read_bytes()

    def word(at):
        end = data.index(b"\0", at)
        return data[at:end].decode(), end + 1
    at, facts = 8, {}
    while data[at]:
        name, at = word(at)
        _, at = word(at)
        size, = struct.unpack_from("<i", data, at)
        facts[name] = at + 4
        at += 4 + size
    left, top, right, bottom = struct.unpack_from("<4i", data, facts["dataWindow"])
    wide, high, names, place = right - left + 1, bottom - top + 1, [], facts["channels"]
    while data[place]:
        name, place = word(place)
        names.append(name.split(".", 1)[1])
        place += 16
    first, = struct.unpack_from("<Q", data, at + 1)
    rows = np.frombuffer(data, "<f4", offset=first, count=high * (2 + wide * len(names))).reshape(high, -1)[:, 2:].reshape(high, len(names), wide)
    return {name: rows[:, number] for number, name in enumerate(names)}
