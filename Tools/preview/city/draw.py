"""Draws any place of the real level about the way the game shows it with bounced light and a shadow from every lamp.

    /opt/bl/bin/python Tools/preview/city/draw.py s01_office_1 office.png --draft
    /opt/bl/bin/python Tools/preview/city/draw.py --eye 4290 560 9525 --at 4290 260 9525 --fov 90 here.png

It needs Blender's Python module (pip install bpy numpy pillow), g++ and clang++. README.md beside this file says the rest.
"""
import argparse
import hashlib
import json
import math
import os
import pathlib
import subprocess
import sys
import tempfile
import time

import bpy
import numpy as np
from mathutils import Matrix, Vector
from PIL import Image, ImageFilter

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path[:0] = [str(HERE), str(ROOT / "Tools" / "assets")]

import film  # noqa: E402
import looks  # noqa: E402
import glb  # noqa: E402
from pixels import FLIP, Pixels  # noqa: E402
from sheet import Sheet  # noqa: E402

CACHE = pathlib.Path(os.environ.get("PEAK_PREVIEW_CACHE", pathlib.Path(tempfile.gettempdir()) / "peak_preview"))
CORE = ROOT / "Source" / "Peak" / "Core"
APART = 0.03  # cm


# ---------------------------------------------------------------- the level

def built(source, *folders, mark=""):
    """The program that this source makes. It is compiled again when it or a header in one of the folders has changed."""
    CACHE.mkdir(parents=True, exist_ok=True)
    seen = hashlib.sha256(mark.encode())
    for path in (source, *(header for folder in folders for header in sorted(folder.rglob("*.h")))):
        seen.update(path.name.encode())
        seen.update(path.read_bytes())
    tool = CACHE / f"{source.stem}_{seen.hexdigest()[:16]}"
    if not tool.exists():
        print(f"building {source.name}, about 20 s", flush=True)
        partial = tool.with_name(f"{tool.name}_{os.getpid()}")
        subprocess.run(["g++", "-std=c++20", "-O2", *(f"-I{folder}" for folder in folders), str(source), "-o", str(partial)], check=True)
        partial.replace(tool)
    return tool


def dump_tool():
    return built(HERE / "dump.cpp", CORE)


def read_level(options):
    tool = dump_tool()
    if options.eye:
        place = [str(value) for value in (*options.eye, *options.at, options.fov or 90.0)]
    else:
        place = [options.spot]
    with tempfile.TemporaryDirectory() as folder:
        file = pathlib.Path(folder) / "level.json"
        subprocess.run([str(tool), str(file), *place, str(options.reach), str(options.hour)], check=True)
        level = json.loads(file.read_text(encoding="utf-8"))
    level["fov"] = options.fov or level["fov"]
    return level


def look_around(level, options):
    """Everything beyond the ground plan as the eye sees it, and the dome of the sky alone, drawn with the shaders of the game."""
    build = CACHE / f"skyline_{hashlib.sha256(str(ROOT).encode()).hexdigest()[:8]}"  # every working copy has shaders of its own
    lights = []
    with tempfile.TemporaryDirectory() as folder:
        for only_dome, wide in ((0, 2048 if options.draft else 4096), (1, 256)):
            file = pathlib.Path(folder) / f"light{only_dome}.npy"
            subprocess.run([sys.executable, str(ROOT / "Tools" / "preview" / "skyline" / "view.py"), "--light", str(file), "--eye", *(str(value) for value in level["eye"]),
                            "--size", str(wide), str(wide // 2), "--samples", "2", "--build", str(build), f"hour={options.hour}", f"dome={only_dome}", f"threads={options.threads}"], check=True)
            lights.append(np.load(file))
    rows = len(lights[1])
    share = np.maximum(np.sin((0.5 - (np.arange(rows) + 0.5) / rows) * 2.0 * math.pi), 0.0)  # of the ground's light, from every height
    level["sky"]["mean"] = (lights[1].mean(1) * share[:, None]).sum(0) / share.sum()
    return lights


def as_sky(name, light):
    picture = bpy.data.images.new(name, light.shape[1], light.shape[0], float_buffer=True, is_data=True)
    picture.pixels.foreach_set(np.concatenate([light[::-1], np.ones((*light.shape[:2], 1), np.float32)], 2).ravel())
    return picture


# ---------------------------------------------------------------- boxes

def boxes_to_mesh(name, blocks, which, dice, material, shine=None):
    """One mesh of all boxes with the same surface. Each corner carries the code by which pixels.py knows its face, and for what glows the light that others get from it."""
    data = blocks[which]
    at, axes, half = data[:, 2:5], data[:, 5:14].reshape(-1, 3, 3), data[:, 14:17]
    count = len(data)
    if (np.linalg.det(axes) < 0).any():
        raise RuntimeError("a box is mirrored")
    half = half + dice[which, None] * APART  # boxes of one wall lie in one plane, and rays that start in two faces at once see black
    points, codes = [], []
    for f in range(3):
        a, b = [axis for axis in range(3) if axis != f]
        for fs in range(2):
            outline = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
            if (f == 1) != (fs == 0):  # round the face so that its front is outside, seen in Blender's axes
                outline = outline[::-1]
            local = np.zeros((count, 4, 3))
            local[:, :, a], local[:, :, b] = (half[:, axis, None] * [way[n] for way in outline] for n, axis in enumerate((a, b)))
            local[:, :, f] = half[:, f, None] * (1.0 if fs else -1.0)
            points.append((at[:, None] + np.einsum("nci,nij->ncj", local, axes)) * FLIP * 0.01)
            codes.append(np.repeat(which * 6 + f * 2 + fs + 1, 4))
    mesh = quads(name, np.concatenate(points).reshape(-1, 3))
    corner_layer(mesh, "Code", np.concatenate(codes))
    if shine is not None:
        corner_layer(mesh, "Shine", np.tile(np.repeat(shine, 4, 0), (6, 1)))
    mesh.materials.append(material)
    return show(name, mesh)


def sheets(faces, count):
    """For every point the number of the smooth piece of surface it belongs to."""
    label = np.arange(count)
    while True:
        least = label.copy()
        np.minimum.at(least, faces.ravel(), np.repeat(label[faces].min(1), 3))
        least = least[least]
        if (least == label).all():
            return label
        label = least


def quads(name, points):
    mesh = bpy.data.meshes.new(name)
    count = len(points) // 4
    mesh.vertices.add(len(points))
    mesh.vertices.foreach_set("co", points.astype(np.float32).ravel())
    mesh.loops.add(len(points))
    mesh.loops.foreach_set("vertex_index", np.arange(len(points), dtype=np.int32))
    mesh.polygons.add(count)
    mesh.polygons.foreach_set("loop_start", np.arange(0, len(points), 4, dtype=np.int32))
    mesh.update(calc_edges=True)
    return mesh


def corner_layer(mesh, name, values):
    values = np.asarray(values, dtype=np.float32)
    if values.ndim == 1:
        mesh.attributes.new(name, "FLOAT", "CORNER").data.foreach_set("value", values)
    elif values.shape[1] == 2:
        mesh.attributes.new(name, "FLOAT2", "CORNER").data.foreach_set("vector", values.ravel())
    elif values.shape[1] == 3:
        mesh.attributes.new(name, "FLOAT_VECTOR", "CORNER").data.foreach_set("vector", values.ravel())
    else:
        mesh.attributes.new(name, "FLOAT_COLOR", "CORNER").data.foreach_set("color", values.ravel())


def show(name, data, matrix=None):
    thing = bpy.data.objects.new(name, data)
    if matrix is not None:
        thing.matrix_world = matrix
    bpy.context.scene.collection.objects.link(thing)
    return thing


def with_linings(level, shelf):
    """The blocks, and behind them CityLayout::Linings as blocks of kinds of their own: paint, paper and floors by the name of their finish."""
    finishes = sorted({row[0] for row in level["linings"]})
    shelf.finishes = {len(looks.KINDS) + number: finish for number, finish in enumerate(finishes)}
    kinds = {finish: kind for kind, finish in shelf.finishes.items()}
    sheets = [[kinds[finish], 0, *numbers[:18], 0, 0, 0, 0, 1.0, numbers[18]] for finish, *numbers in level["linings"]]
    return np.array(level["blocks"] + sheets, float)


def draw_blocks(level, shelf):
    blocks = with_linings(level, shelf)
    dice = np.random.default_rng(3).random(len(blocks))
    shelf.pixels.set_blocks(blocks, dice)
    # The boxes of lamps glow for the eye alone: what they give the room comes from a light of their size.
    kinds, group = np.unique(blocks[:, [0, 1, 23]].astype(int), axis=0, return_inverse=True)
    for number, (kind, other, own_light) in enumerate(kinds.tolist()):
        which = np.nonzero(group.ravel() == number)[0]
        material, shine = shelf.on_blocks(kind, other, bool(own_light), which)
        name = shelf.finishes.get(kind) or looks.KINDS[kind]
        thing = boxes_to_mesh(name, blocks, which, dice, material, shine)
        if name == "Glass":
            thing.visible_shadow = False


# ---------------------------------------------------------------- models

def mesh_of(name, points, normals, uvs, faces, slots, materials):
    """Points and normals in Blender's axes, three corners a face."""
    mesh = bpy.data.meshes.new(name)
    points, faces = np.asarray(points, np.float32), np.asarray(faces, np.int32).reshape(-1, 3)
    a, b, c = (points[faces[:, n]] for n in range(3))
    towards = (np.cross(b - a, c - a) * np.asarray(normals, np.float32)[faces].sum(1)).sum(1)
    if (towards < 0).sum() * 2 > len(faces):
        faces = faces[:, ::-1]
    corners = faces.ravel()
    mesh.vertices.add(len(points))
    mesh.vertices.foreach_set("co", points.ravel())
    mesh.loops.add(len(corners))
    mesh.loops.foreach_set("vertex_index", corners)
    mesh.polygons.add(len(faces))
    mesh.polygons.foreach_set("loop_start", np.arange(0, len(corners), 3, dtype=np.int32))
    for material in materials:
        mesh.materials.append(material)
    mesh.polygons.foreach_set("material_index", np.asarray(slots, np.int32))
    if uvs is not None:
        layer = mesh.uv_layers.new(name="UVMap")
        layer.uv.foreach_set("vector", np.asarray(uvs, np.float32)[corners].ravel())
    mesh.update(calc_edges=True)
    mesh.normals_split_custom_set_from_vertices(np.asarray(normals, np.float32))
    return mesh


class Models:
    """Meshes of the real models and of the generated ones, each made once."""

    def __init__(self, level, shelf):
        self.level, self.shelf, self.made, self.files = level, shelf, {}, {}

    def pieces(self, asset):
        if asset not in self.files:
            entry = self.shelf.props.get(asset)
            path = entry and self.shelf.path(entry, entry["main"])
            if not path or not path.is_file() or path.stat().st_size < 300:  # a file that Git LFS has not brought yet is that small
                self.files[asset] = None
                print(f"{asset} is not there, nothing or its generated shape stands in", file=sys.stderr)
            else:
                model = glb.Model(path)
                self.files[asset] = (entry, model, glb.split(model, entry.get("parts"), entry.get("place")))
        return self.files[asset]

    def real(self, prop):
        """The mesh of a line of PropRig.h, None when its file is missing."""
        found = self.pieces(prop["asset"])
        if not found:
            return None
        entry, model, pieces = found
        names = [glb.material_name(model, index) for index in pieces[prop["part"]].by_material]
        paint = tuple(prop["paint"]) if "Paint" in names else None
        key = (prop["asset"], prop["part"], paint, prop["one_paint"], prop["vehicle"], prop["kind"] == self.shelf.car_lights)
        if key not in self.made:
            def material_of(name):
                if name == "Paint":
                    return self.shelf.paint(paint, prop["kind"] in self.shelf.shades, prop["vehicle"])
                if name == "Glass" and not prop["one_paint"]:
                    return self.shelf.paint(self.level["finishes"][self.shelf.glass_finish], vehicle=prop["vehicle"])
                if name == "Room":
                    return self.shelf.room((1.0, 1.0, 1.0))
                if key[-1]:
                    return self.shelf.paint(self.level["finishes"][self.shelf.glow_finish])
                return self.shelf.model_material(entry, name, glb.looks(model)[name])
            self.made[key] = self.join(prop["asset"] + prop["part"], model, pieces[prop["part"]], material_of)
        return self.made[key]

    @staticmethod
    def join(title, model, piece, material_of):
        """One mesh of a part of a model, with a material for each of its slots."""
        points, normals, uvs, faces, slots, materials, first = [], [], [], [], [], [], 0
        for index, (at, way, uv, corners) in piece.by_material.items():
            at, way = np.array(at).reshape(-1, 3), np.array(way).reshape(-1, 3)
            points.append(np.stack([at[:, 0], -at[:, 2], at[:, 1]], 1))  # glTF has y up and is right-handed, as Blender is
            normals.append(np.stack([way[:, 0], -way[:, 2], way[:, 1]], 1))
            uvs.append(np.array(uv).reshape(-1, 2) * (1.0, -1.0) + (0.0, 1.0))
            faces.append(np.array(corners, np.int32).reshape(-1, 3) + first)
            slots.append(np.full(len(faces[-1]), len(materials)))
            first += len(at)
            materials.append(material_of(glb.material_name(model, index)))
        return mesh_of(title, np.concatenate(points), np.concatenate(normals), np.concatenate(uvs), np.concatenate(faces), np.concatenate(slots), materials)

    def placed(self, name):
        """The mesh behind a name such as "Street/CityBus" or "Street/CityBus:Windows", None when its file is missing."""
        key = ("placed", name)
        if key not in self.made:
            asset, _, part = name.partition(":")
            found = self.pieces(asset)
            self.made[key] = None
            if found and part in found[2]:
                entry, model, pieces = found
                own = {"Paint": self.shelf.own_paint, "Room": lambda: self.shelf.room((1.0, 1.0, 1.0)),
                       "Glass": lambda: self.shelf.paint(self.level["finishes"][self.shelf.glass_finish], vehicle=part == "Windows" and asset != "Street/BusShelter")}
                self.made[key] = self.join(name, model, pieces[part],
                                           lambda slot: own[slot]() if slot in own else self.shelf.model_material(entry, slot, glb.looks(model)[slot]))
        return self.made[key]

    def level_of(self, name, turn, move, nearer):
        """The level of detail that the game picks for a model at this place without Nanite, and its share of the triangles."""
        entry, _, pieces = self.pieces(name.partition(":")[0])
        piece = pieces[name.partition(":")[2]]
        shares = entry.get("lods", [1.0]) if piece.triangles > 300 else [1.0]
        low, high = (np.array(corner) for corner in piece.bounds_cm())
        away = np.linalg.norm(turn @ ((low + high) / 2) + move - np.array(self.level["eye"]))
        size = 16 / 9 / math.tan(math.radians(self.level["fov"]) / 2) * np.linalg.norm(high - low) / 2 / max(away, 1.0) / nearer
        sizes = entry.get("lod_sizes", (1.0, 0.25, 0.08, 0.03))
        level = max([0] + [n for n in range(1, len(shares)) if size < sizes[n]])
        return level, shares[level]

    def simpler(self, name, share):
        """The model with this share of its triangles, about as Unreal's own reduction leaves it."""
        key = ("simpler", name, share)
        if key not in self.made:
            thing = bpy.data.objects.new(name, self.placed(name))
            bpy.context.scene.collection.objects.link(thing)
            weld = thing.modifiers.new("Weld", "WELD")
            weld.merge_threshold = 0.0002
            fewer = thing.modifiers.new("Fewer", "DECIMATE")
            fewer.ratio = share
            graph = bpy.context.evaluated_depsgraph_get()
            self.made[key] = bpy.data.meshes.new_from_object(thing.evaluated_get(graph), preserve_all_data_layers=True, depsgraph=graph)
            bpy.data.objects.remove(thing)
        return self.made[key]

    def generated(self, prop):
        source = self.level["models"][str(prop["kind"])]
        painted = any(section["finish"] == 0 for section in source["sections"])
        key = (prop["kind"], tuple(prop["paint"]) if painted else None)
        if key not in self.made:
            faces = [np.array(section["corners"], np.int32).reshape(-1, 3) for section in source["sections"]]
            slots = [np.full(len(part), index) for index, part in enumerate(faces)]
            lamp = prop["kind"] in self.shelf.shades
            materials = [self.shelf.paint(prop["paint"] if section["finish"] == 0 else self.level["finishes"][section["finish"]], lamp, prop["vehicle"])
                         for section in source["sections"]]
            points, normals = (np.array(source[name]).reshape(-1, 3) * FLIP for name in ("points", "normals"))
            faces = np.concatenate(faces)
            points += normals * np.random.default_rng(5).random(len(points))[sheets(faces, len(points)), None] * APART  # parts share planes too
            self.made[key] = mesh_of(f"Kind{prop['kind']}", points * 0.01, normals, np.array(source["parts"]).reshape(-1, 2), faces, np.concatenate(slots), materials)
        return self.made[key]


def matrix_in_blender(turn, move):
    """turn: the columns of a matrix in the game's axes, move in cm."""
    matrix = np.eye(4)
    matrix[:3, :3] = FLIP[:, None] * turn * FLIP
    matrix[:3, 3] = FLIP * move * 0.01
    return Matrix(matrix.tolist())


def place(name, mesh, pixels, turn, move, **facts):
    """A model where it stands, with the number by which pixels.py knows it."""
    thing = show(name, mesh, matrix_in_blender(turn, move))
    thing.pass_index = pixels.model(turn, move, **facts)
    return thing


def draw_placed(places, shelf, models, nearer=0.0):
    """CityLayout::Outdoor and Decor. Tint and chance of a place travel in the colour of the object, where the materials find them.
    With a number for nearer they get the levels of detail of the game without Nanite, that many times closer than usual."""
    for name, *numbers in places:
        mesh = models.placed(name)
        if mesh:
            numbers = np.array(numbers)
            turn = numbers[3:12].reshape(3, 3).T * numbers[12:15]
            if nearer:
                level, share = models.level_of(name, turn, numbers[:3], nearer)
                mesh = models.simpler(name, share) if level else mesh
            thing = place(name, mesh, shelf.pixels, turn, numbers[:3], tint=numbers[15:18], seed=numbers[18])
            thing.color = numbers[15:19]


def draw_marks(level, shelf):
    """CityLayout::Marks: soot, cracks and stains. They darken or hide what pixels.py has worked out for the wall below them."""
    marks = {}
    for name, *numbers in level["marks"]:
        marks.setdefault(name, []).append(numbers)
    for name, rows in marks.items():
        rows = np.array(rows)
        middle, right, up = rows[:, :3], rows[:, 3:6] * rows[:, 12, None] * 0.5, rows[:, 9:12] * rows[:, 13, None] * 0.5
        mesh = quads(name, (np.stack([middle - right - up, middle + right - up, middle + right + up, middle - right + up], 1) * FLIP * 0.01).reshape(-1, 3))
        corner_layer(mesh, "Card", np.stack([np.stack([rows[:, 14] * u, np.full(len(rows), v)], 1) for u, v in ((0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0))], 1).reshape(-1, 2))
        corner_layer(mesh, "Strength", np.repeat(rows[:, 15], 4))
        corner_layer(mesh, "Tint", np.repeat(rows[:, 16:19], 4, 0))
        mesh.materials.append(shelf.mark(name))
        thing = show(name, mesh)
        thing.visible_shadow = thing.visible_diffuse = False


def draw_props(level, shelf, models):
    for prop in level["props"]:
        frame = np.array(prop["frame"])
        turn, move = frame[3:].reshape(3, 3).T * np.array(prop["scale"]), frame[:3]
        mesh = models.real(prop) if "asset" in prop else None
        if mesh:
            half = -1.0 if prop["half_turn"] else 1.0
            fit = np.diag([half, half, 1.0]) * np.array(prop["fit"])
            turn, move = turn @ fit, move + turn @ np.array(prop["offset"])
        else:
            mesh = models.generated(prop)
        place(mesh.name, mesh, shelf.pixels, turn, move)


# ---------------------------------------------------------------- guards

def guards_wanted(level, options):
    """East, south, yaw and pose of each. One who is put before the camera looks at it."""
    words = [str(word) for x, y, yaw, *pose in options.guard for word in (x, y, yaw, *(pose or ["aim"]))]
    eye, at = (np.array(level[name][:2]) for name in ("eye", "at"))
    ahead = (at - eye) / max(np.linalg.norm(at - eye), 1e-6)
    for metres, *more in options.guard_ahead:
        pose = [word for word in more if word[0].isalpha()] or ["aim"]
        side = [float(word) for word in more if not word[0].isalpha()] or [0.0]
        x, y = eye + (ahead * float(metres) + np.array([-ahead[1], ahead[0]]) * side[0]) * 100.0
        words += [str(x), str(y), "eye", pose[0]]
    return words


def guard_meshes(level, wanted):
    """What guard_mesh.cpp has written: name, place, fill, [(material, triangles)], points, normals, coordinates, corners of the triangles."""
    tool = built(HERE.parent / "guard_mesh.cpp", CORE, HERE.parent, mark=str(ROOT))  # it knows by its own path where unpack.py is
    with tempfile.TemporaryDirectory() as folder:
        file = pathlib.Path(folder) / "guards.bin"
        subprocess.run([str(tool), str(file), *(str(value) for value in level["eye"]), *wanted], check=True, env={**os.environ, "PEAK_ROOT": str(ROOT), "PEAK_PREVIEW_CACHE": str(CACHE)})
        data = file.read_bytes()
    at = 0

    def take(kind, *shape):
        nonlocal at
        values = np.frombuffer(data, kind, math.prod(shape), at).reshape(shape)
        at += values.nbytes
        return values
    while at < len(data):
        name, (*spot, fill) = take("S64", 1)[0].decode(), take("<f4", 4).tolist()
        corners, faces, parts = take("<u4", 3).tolist()
        slots = [(take("S64", 1)[0].decode(), int(take("<u4", 1)[0])) for _ in range(parts)]
        yield name, np.array(spot), fill, slots, take("<f4", corners, 3), take("<f4", corners, 3), take("<f4", corners, 2), take("<u4", faces, 3)


def draw_guards(level, shelf, wanted):
    """The same people and guns as in the game, each a model like the others. Gives the numbers of their models, a list for each guard."""
    guards = []
    for name, at, fill, parts, points, normals, uvs, faces in guard_meshes(level, wanted) if wanted else ():
        entry = shelf.props[name]
        own = glb.looks(glb.Model(shelf.path(entry, entry["main"])))
        materials = [shelf.model_material(entry, part, own[part], fill) for part, _ in parts]
        slots = np.repeat(np.arange(len(parts)), [count for _, count in parts])
        mesh = mesh_of(name, points * FLIP * 0.01, normals * FLIP, uvs * (1.0, -1.0) + (0.0, 1.0), faces, slots, materials)
        thing = place(name, mesh, shelf.pixels, np.eye(3), at)
        if name.startswith("People/"):
            guards.append([])
        guards[-1].append(thing.pass_index)
    return guards


def tell_guards(guards, things, shown):
    """How well each can be told from what he stands before. things: which model every point of the first pass has met."""
    high, wide = shown.shape[:2]
    grey = shown @ (0.2126, 0.7152, 0.0722) * 255.0
    for number, own in enumerate(guards):
        covered = np.isin(things, own).reshape(high, things.shape[0] // high, wide, -1).mean((1, 3))
        rows = np.nonzero(covered.any(1))[0]
        if not len(rows):
            print(f"guard {number + 1} is not in the picture")
            continue
        body, tall = covered > 0.99, rows[-1] - rows[0] + 1
        spread = Image.fromarray((covered > 0.0).astype(np.uint8)).filter(ImageFilter.MaxFilter(2 * max(tall // 16, 2) + 1))
        beside = (np.asarray(spread) > 0) & (covered == 0.0)
        upper = np.arange(high)[:, None] < rows[0] + 0.35 * tall
        means = [grey[where].mean() if where.any() else math.nan for where in (body, beside, body & upper, beside & upper)]
        print("guard {}: {} points high, {:.0f} of 255 bright before {:.0f}. Head and shoulders {:.0f} before {:.0f}".format(number + 1, tall, *means))


# ---------------------------------------------------------------- light

def light_like(made, kind, candela, colour, reach, bounce=1.0, doors=None, **shape):
    """A light with the strength in candela, faded out towards its reach the way the engine does it. Blender wants the whole
    flux: a flat lamp of I candela gives pi * I, a ball 4 * pi * I. Bounce is what is left of it on the second surface and all later
    ones, doors are the angle and the length of those around a flat lamp. Equal lamps share one."""
    key = (kind, round(candela, 3), tuple(colour), round(reach), round(bounce, 3), doors, *sorted(shape.items()))
    if key not in made:
        light = bpy.data.lights.new(kind.title(), kind)
        light.energy, light.color = (math.pi if kind == "AREA" else 4.0 * math.pi) * candela, colour
        for name, value in shape.items():
            setattr(light, name, value)
        s = Sheet(light)
        share = s.power(s.ray("Ray Length") * (100.0 / reach), 4.0)
        fade = s.saturate(1.0 - share)
        power = fade * fade
        if doors:
            power = power * past_doors(s, *doors, (shape["size"] + shape["size_y"]) * 50.0)
        if bounce < 1.0:
            power = power * s.lerp(bounce, 1.0, s.calc("LESS_THAN", s.ray("Ray Depth"), 1.5))
        s.finish(s.emission((1.0, 1.0, 1.0), power), "ShaderNodeOutputLight")
        made[key] = light
    return made[key]


def past_doors(s, degrees, length, wide):
    """How much of a flat lamp the doors around it leave to see from this direction, for one as wide as it is long."""
    way = s.node("ShaderNodeNewGeometry")
    steep = s.calc("ABSOLUTE", s.dot(s.out(way, "Normal", True), s.out(way, "Incoming", True)))
    slant = s.power(1.0 - steep * steep, 0.5) / s.most(steep, 0.01)
    out, deep = length * math.sin(math.radians(degrees)), length * math.cos(math.radians(degrees))
    return s.saturate(((wide + out) / deep - slant) / (wide / deep))


def turned(at, down, along):
    """Where a lamp hangs that shines along down, in Blender's axes."""
    back = -Vector(down).normalized()
    side = Vector(along).cross(back).normalized()
    matrix = Matrix((side, back.cross(side), back)).transposed().to_4x4()
    matrix.translation = Vector(at) * 0.01
    return matrix


def draw_lamps(level, made):
    """With the numbers of Core/Lamps.h, whose candela the picture takes for lumen per steradian."""
    strongest = near_the_eye(level)
    for lamp in level["lamps"]:
        at, down, along = (np.array(lamp[name]) * FLIP for name in ("at", "down", "along"))
        if lamp["form"] == "panel":
            doors = (lamp["door"], lamp["door_length"]) if lamp["door_length"] else None
            light = light_like(made, "AREA", lamp["candela"], lamp["colour"], lamp["reach"], lamp["bounce"], doors, shape="RECTANGLE", size=lamp["width"] * 0.01, size_y=lamp["length"] * 0.01)
        else:
            light = light_like(made, "POINT", lamp["candela"], lamp["colour"], lamp["reach"], lamp["bounce"], shadow_soft_size=lamp["radius"] * 0.01, use_soft_falloff=False)
        thing = show(light.name, light, turned(at, down, along))
        thing.visible_camera = False
        belongs_to(thing, lamp["of"] if lamp["of"] in strongest else "others")


def near_the_eye(level, most=8):
    """The kinds of lamps that give the most light around the eye."""
    given = {}
    for lamp in level["lamps"]:
        lamp["of"] = lamp["of"].split("/")[-1]
        given[lamp["of"]] = given.get(lamp["of"], 0.0) + lamp["candela"] / (1.0e4 + np.sum((np.array(lamp["at"]) - level["eye"]) ** 2.0))
    return sorted(given, key=given.get)[-most:]


def belongs_to(thing, group):
    """With --groups the picture keeps the light of each kind of lamp apart, for mix.py."""
    groups = bpy.context.view_layer.lightgroups
    if group not in groups:
        groups.add(name=group)
    thing.lightgroup = group


def draw_fires(level, shelf, made):
    for number, fire in enumerate(level["fires"]):
        foot = np.array(fire["at"]) * FLIP * 0.01
        light = light_like(made, "POINT", fire["candela"], fire["colour"], fire["reach"], shadow_soft_size=fire["radius"] * 0.01, use_soft_falloff=False)
        thing = show("Fire", light, Matrix.Translation(foot + (0.0, 0.0, fire["height"] * 0.01)))
        thing.visible_camera = False
        belongs_to(thing, "fires")
    draw_burning(level, shelf)


def draw_burning(level, shelf):
    """The flipbooks of flames and smoke, on cards that face the eye as PeakEffects.cpp sets them up."""
    eye, sheets = np.array(level["eye"]), {}
    for fire in level["fires"]:
        for sheet, x, y, z, wide, tall, back, picture, mirrored, power in fire["cards"]:
            foot = np.array([x, y, z])
            towards = eye - foot - (0.0, 0.0, tall * 0.4)
            towards /= max(np.linalg.norm(towards), 1e-4)
            up = np.array([0.0, 0.0, 1.0]) - towards * towards[2] * back
            up /= np.linalg.norm(up)
            right = np.cross(up, towards)
            right *= wide * 0.5 / max(np.linalg.norm(right), 1e-4)
            points, uvs, powers = sheets.setdefault(int(sheet), ([], [], []))
            points += [foot - right, foot + right, foot + right + up * tall, foot - right + up * tall]
            across, down = picture % 8, picture // 8
            left, end = (0.996, 0.004) if mirrored else (0.004, 0.996)
            uvs += [((across + u) / 8.0, 1.0 - (down + v) / 8.0) for u, v in ((left, 0.996), (end, 0.996), (end, 0.004), (left, 0.004))]
            powers += [power] * 4
    for sheet, (points, uvs, powers) in sheets.items():
        mesh = quads("Burning", np.array(points) * FLIP * 0.01)
        corner_layer(mesh, "Sheet", uvs)
        corner_layer(mesh, "Power", powers)
        mesh.materials.append(shelf.burning(sheet))
        thing = show("Burning", mesh)
        thing.visible_shadow = thing.visible_diffuse = False
        belongs_to(thing, "flames")


def draw_moon(shelf):
    """The numbers of PeakSky.cpp: FRotator(-32, 52, 0), and as many lux as beside real lamps."""
    light = bpy.data.lights.new("Moon", "SUN")
    light.energy, light.angle = shelf.moon, math.radians(0.5357)
    light.color = [((v / 255.0 + 0.055) / 1.055) ** 2.4 for v in (168, 208, 230)]
    s = Sheet(light)
    s.finish(s.emission((1.0, 1.0, 1.0), s.lerp(shelf.moon_bounce, 1.0, s.calc("LESS_THAN", s.ray("Ray Depth"), 1.5))), "ShaderNodeOutputLight")
    pitch, yaw = math.radians(-32.0), math.radians(52.0)
    way = Vector((math.cos(pitch) * math.cos(yaw), -math.cos(pitch) * math.sin(yaw), math.sin(pitch)))
    belongs_to(show("Moon", light, way.to_track_quat("-Z", "Y").to_matrix().to_4x4()), "moon")


# ---------------------------------------------------------------- the lights of the cars

CAR_LIGHTS = {1: (1.8, 0.12, 0.05), 2: (3.0, 1.1, 0.1)}


def plain_boxes(name, at, axes, half, material):
    corners = np.array([(x, y, z) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)], float)
    world = at[:, None] + np.einsum("ck,nk,nkj->ncj", corners, half, axes)
    sides = np.array([(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)])
    mesh = quads(name, (world[:, sides] * FLIP * 0.01).reshape(-1, 3))
    mesh.materials.append(material)
    thing = show(name, mesh)
    thing.visible_shadow = thing.visible_diffuse = False  # as in the game, where these have a material without light


def draw_cars(level, shelf, made):
    bulbs = np.array(level["bulbs"])
    for kind, colour in CAR_LIGHTS.items():
        these = bulbs[bulbs[:, 0] == kind]
        if len(these):
            plain_boxes(f"CarLight{kind}", these[:, 1:4], these[:, 4:13].reshape(-1, 3, 3), these[:, 13:16] * 0.5, shelf.bulb(f"CarLight{kind}", colour))
    for beam in level["beams"]:
        light = light_like(made, "SPOT", 260.0, (1.0, 0.88, 0.7), 1500.0, spot_size=math.radians(68.0), spot_blend=0.7, shadow_soft_size=0.1)
        show("Beam", light, turned(np.array(beam[:3]) * FLIP, np.array(beam[3:]) * FLIP, (0.0, 0.0, 1.0)))


def fill_with_dust(level, shelf):
    """The engine's volumetric fog on High: lamps and fires light the dust in the air around the eye. It is as thick everywhere here as at the
    height of the eye. Without it a street is clear in the preview, and in the game it is one brown cloud."""
    far = shelf.air["starts"] * 0.01
    eye = np.array(level["eye"], float)
    corners = np.array([(x, y, z) for x in (-far, far) for y in (-far, far) for z in (-far, far)]) + np.array(eye) * FLIP * 0.01
    mesh = bpy.data.meshes.new("Dust")
    mesh.from_pydata(corners.tolist(), [], [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)])  # they look outwards, or nothing is inside
    mesh.materials.append(shelf.dust(eye[2]))
    show("Dust", mesh)


# ---------------------------------------------------------------- the picture

def set_camera(level, size):
    camera = bpy.data.cameras.new("Eye")
    camera.sensor_fit, camera.angle = "HORIZONTAL", math.radians(level["fov"])
    camera.clip_start, camera.clip_end = 0.02, 12000.0
    eye, at = (Vector(np.array(level[name]) * FLIP * 0.01) for name in ("eye", "at"))
    thing = show("Eye", camera, Matrix.Translation(eye) @ (at - eye).to_track_quat("-Z", "Y").to_matrix().to_4x4())
    scene = bpy.context.scene
    scene.camera = thing
    scene.render.resolution_x, scene.render.resolution_y = size


def render(options, size):
    """The light of every pixel in cd/m2, rows from the top."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    cycles = scene.cycles
    cycles.samples = options.samples
    cycles.use_adaptive_sampling, cycles.adaptive_threshold = True, 0.03
    cycles.use_denoising = not options.noisy
    cycles.denoiser = "OPENIMAGEDENOISE"
    cycles.max_bounces, cycles.diffuse_bounces, cycles.glossy_bounces = 6, 4, 3
    cycles.transparent_max_bounces, cycles.transmission_bounces = 24, 4
    cycles.caustics_reflective = cycles.caustics_refractive = False
    cycles.blur_glossy = 1.0
    cycles.sample_clamp_indirect = 8.0
    cycles.use_light_tree = True
    cycles.seed = 1
    scene.render.use_persistent_data = False
    scene.render.threads_mode, scene.render.threads = "FIXED", options.threads
    scene.render.resolution_percentage = 100
    settings = scene.render.image_settings
    settings.file_format, settings.color_mode, settings.color_depth, settings.exr_codec = "OPEN_EXR", "RGB", "32", "ZIP"
    scene.view_settings.view_transform = "Raw"
    if options.draft:
        scene.render.use_simplify = True
        cycles.texture_limit_render = "1024"
    with tempfile.TemporaryDirectory() as folder:
        folder = pathlib.Path(folder)
        scene.render.filepath = str(folder / "light.exr")
        kinds = keep_groups(folder) if options.groups else []
        bpy.ops.render.render(write_still=True)
        light = read_light(folder / "light.exr", size)
        if options.groups:
            parts = {name: read_light(folder / f"of_{name}.exr", size).astype(np.float16) for name in kinds}
            np.savez_compressed(pathlib.Path(options.picture).with_suffix(".npz"), all=light.astype(np.float32), **parts)
        return light


def read_light(file, size):
    picture = bpy.data.images.load(str(file))
    picture.colorspace_settings.name = "Non-Color"
    pixels = np.empty(size[0] * size[1] * picture.channels, np.float32)
    picture.pixels.foreach_get(pixels)
    return pixels.reshape(size[1], size[0], -1)[::-1, :, :3].astype(np.float64)


def keep_groups(folder):
    """Has the light of every kind of lamp written into a file of its own, each through the noise filter."""
    scene, kinds = bpy.context.scene, [group.name for group in bpy.context.view_layer.lightgroups]
    scene.render.compositor_device = "CPU"
    bpy.context.view_layer.cycles.denoising_store_passes = True
    tree = scene.compositing_node_group = bpy.data.node_groups.new("Groups", "CompositorNodeTree")
    layers, out = tree.nodes.new("CompositorNodeRLayers"), tree.nodes.new("CompositorNodeOutputFile")
    out.directory, out.file_name, out.format.media_type = str(folder), "of_", "IMAGE"
    out.format.file_format, out.format.color_mode, out.format.color_depth = "OPEN_EXR", "RGB", "16"
    for name in kinds:
        clean = tree.nodes.new("CompositorNodeDenoise")
        for source, target in ((f"Combined_{name}", "Image"), ("Denoising Albedo", "Albedo"), ("Denoising Normal", "Normal")):
            tree.links.new(layers.outputs[source], clean.inputs[target])
        out.file_output_items.new("RGBA", name)
        tree.links.new(clean.outputs[0], out.inputs[name])
    return kinds


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("spot", nargs="?", help="a place of Core/Spots.h, see --list")
    parser.add_argument("picture", nargs="?", help="the PNG to write")
    parser.add_argument("--list", action="store_true", help="the names of all places")
    parser.add_argument("--eye", type=float, nargs=3, metavar=("X", "Y", "Z"), help="cm, x east, y south, z up")
    parser.add_argument("--at", type=float, nargs=3, metavar=("X", "Y", "Z"))
    parser.add_argument("--fov", type=float, help="degrees across, 90 as in the game")
    parser.add_argument("--draft", action="store_true", help="480 x 270 with few samples")
    parser.add_argument("--size", type=int, nargs=2)
    parser.add_argument("--samples", type=int)
    parser.add_argument("--reach", type=float, default=4000.0, help="cm around the eye that are drawn")
    parser.add_argument("--levels", type=float, default=0.0, metavar="SCALE", help="models as simple as without Nanite, with r.StaticMeshLODDistanceScale at this value: 2 on Low, 1.4 on Medium")
    parser.add_argument("--hour", type=float, default=0.0, help="0 is deep night, 1 the blue hour, as peak.Hour in the game")
    parser.add_argument("--threads", type=int, default=2)
    parser.add_argument("--ev", type=float, help="exposure as EV100, higher is darker; otherwise what the camera of the game settles on")
    parser.add_argument("--noisy", action="store_true", help="without the noise filter")
    parser.add_argument("--keep", action="store_true", help="also saves the light in cd/m2 as <picture>.npy, for other exposures later")
    parser.add_argument("--groups", action="store_true", help="also saves the light of each kind of lamp apart as <picture>.npz, to try other strengths with mix.py")
    parser.add_argument("--guard", action="append", nargs="+", default=[], metavar=("X Y YAW", "POSE"),
                        help="a guard on the floor below the height of the eye, cm, turned by degrees from east towards south or, with the word eye, to the camera. POSE is aim, carry, walk, leanleft or leanright")
    parser.add_argument("--guard-ahead", action="append", nargs="+", default=[], metavar=("METRES", "SIDE POSE"), help="a guard before the camera, SIDE metres to the right, who looks at it")
    parser.add_argument("--outside", action="store_true", help="furnishes no rooms further than 15 m away: for whole towers, which need more memory than there is otherwise")
    parser.add_argument("--clear-air", action="store_true", help="without the light of the lamps on the dust in the air, as on Low and Medium")
    parser.add_argument("--beside", help="a picture of the game: also writes <picture>_beside.jpg")
    options = parser.parse_args()
    if options.list:
        return subprocess.run([str(dump_tool()), "--list"]).returncode
    if options.eye and options.picture is None:
        options.picture, options.spot = options.spot, None
    if not options.picture or bool(options.eye) != bool(options.at) or not (options.eye or options.spot):
        parser.error("name a place or give --eye and --at, and a picture to write")
    if any(len(words) not in (3, 4) for words in options.guard):
        parser.error("--guard wants X Y YAW and perhaps a pose")
    size = tuple(options.size or ((480, 270) if options.draft else (1280, 720)))
    options.samples = options.samples or (32 if options.draft else 128)

    started = time.time()
    level = read_level(options)
    around, dome = look_around(level, options)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    shelf = looks.Shelf(ROOT, level, Pixels(level, size, options.threads))
    shelf.air["starts"] = 0.0 if options.clear_air else looks.dust_numbers()["Distance"]
    draw_blocks(level, shelf)
    if options.outside:
        for kind in ("decor", "marks"):
            level[kind] = [one for one in level[kind] if np.linalg.norm(np.array(one[1:4]) - level["eye"]) < 1500.0]
    models = Models(level, shelf)
    draw_props(level, shelf, models)
    draw_placed(level["outdoor"], shelf, models, options.levels)
    draw_placed(level["decor"], shelf, models, options.levels)
    draw_marks(level, shelf)
    guards = draw_guards(level, shelf, guards_wanted(level, options))
    lights = {}
    draw_lamps(level, lights)
    draw_fires(level, shelf, lights)
    draw_cars(level, shelf, lights)
    draw_moon(shelf)
    if not options.clear_air:
        fill_with_dust(level, shelf)
    shelf.sky(as_sky("Around", around), as_sky("Dome", dome))
    set_camera(level, size)
    things = shelf.pixels.work_out(bpy.context.scene)
    ready = time.time()
    light = render(options, size)
    done = time.time()
    if options.keep:
        np.save(pathlib.Path(options.picture).with_suffix(".npy"), light.astype(np.float32))
    limits = [shelf.film.pop(name) for name in ("darkest", "brightest", "bias")]
    ev = film.exposure(light, *limits) if options.ev is None else options.ev
    shown = film.develop(light, ev=ev, **shelf.film)
    film.save(shown, options.picture)
    tell_guards(guards, things, shown)
    if options.beside:
        film.beside(options.beside, options.picture, pathlib.Path(options.picture).with_name(pathlib.Path(options.picture).stem + "_beside.jpg"))
    print(f"{options.picture}: {ready - started:.0f} s to build, {done - ready:.0f} s to draw ({time.process_time():.0f} s of the processor in all), middle of the picture {np.median(light.mean(2)):.3f} cd/m2, EV {ev:.2f}")
    return 0


if __name__ == "__main__":
    sys.stdout.reconfigure(line_buffering=True)
    sys.exit(main())
