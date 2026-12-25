"""Draws any place of the real level about the way the game shows it with bounced light and a shadow from every lamp.

    /opt/bl/bin/python Tools/preview/city/draw.py s01_office_1 office.png --draft
    /opt/bl/bin/python Tools/preview/city/draw.py --eye 4290 560 9525 --at 4290 260 9525 --fov 90 here.png

It needs Blender's Python module (pip install bpy numpy pillow) and g++. README.md beside this file says the rest.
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

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path[:0] = [str(HERE), str(ROOT / "Tools" / "assets")]

import film  # noqa: E402
import looks  # noqa: E402
import glb  # noqa: E402
from sheet import Sheet  # noqa: E402

CACHE = pathlib.Path(os.environ.get("PEAK_PREVIEW_CACHE", pathlib.Path(tempfile.gettempdir()) / "peak_preview"))
CORE = ROOT / "Source" / "Peak" / "Core"
FLIP = np.array([1.0, -1.0, 1.0])  # the game's axes are left-handed, Blender's are not


# ---------------------------------------------------------------- the level

def dump_tool():
    """The compiled dump.cpp. It is built again when it or a header of Core has changed."""
    CACHE.mkdir(parents=True, exist_ok=True)
    seen = hashlib.sha256()
    for path in (HERE / "dump.cpp", *sorted(CORE.rglob("*.h"))):
        seen.update(path.name.encode())
        seen.update(path.read_bytes())
    tool = CACHE / f"dump_{seen.hexdigest()[:16]}"
    if not tool.exists():
        print("building dump.cpp, about 20 s", flush=True)
        partial = tool.with_name(f"{tool.name}_{os.getpid()}")
        subprocess.run(["g++", "-std=c++20", "-O2", f"-I{CORE}", str(HERE / "dump.cpp"), "-o", str(partial)], check=True)
        partial.replace(tool)
    return tool


def read_level(options):
    tool = dump_tool()
    if options.eye:
        place = [str(value) for value in (*options.eye, *options.at, options.fov or 90.0)]
    else:
        place = [options.spot]
    with tempfile.TemporaryDirectory() as folder:
        file = pathlib.Path(folder) / "level.json"
        subprocess.run([str(tool), str(file), *place, str(options.reach)], check=True)
        level = json.loads(file.read_text(encoding="utf-8"))
    level["fov"] = options.fov or level["fov"]
    return level


# ---------------------------------------------------------------- boxes

OPEN_SIDES = {  # for each axis across the face: which edge its lower and its upper side are, EdgeCover.h has the order
    0: (lambda fs, sa: 8 + fs + 2 * sa, lambda fs, sb: 4 + fs + 2 * sb),
    1: (lambda fs, sa: 8 + sa + 2 * fs, lambda fs, sb: fs + 2 * sb),
    2: (lambda fs, sa: 4 + sa + 2 * fs, lambda fs, sb: sb + 2 * fs)}
NOTHING = 1000.0  # cm to an edge that is not there
APART = 0.03  # cm


def boxes_to_mesh(name, blocks, material, tile, grain):
    """One mesh of all boxes with the same surface; tile is 0 where that is not a scanned one. What M_RealSurface works out for each pixel (Content/Python/peak_surface.py)
    changes evenly over a face, so it is worked out here once for each corner."""
    data = np.asarray(blocks, dtype=np.float64)
    at, axes, half, centre = data[:, 2:5], data[:, 5:14].reshape(-1, 3, 3), data[:, 14:17], data[:, 17:20]
    bits = data[:, 20:23].astype(np.int64)
    count = len(data)
    dice = np.random.default_rng(3).random(count)
    half = half + dice[:, None] * APART  # boxes of one wall lie in one plane, and rays that start in two faces at once see black
    points, uvs, nears, edges, corners, alongs, acrosses, shares, cards = ([] for _ in range(9))
    for f in range(3):
        a, b = [axis for axis in range(3) if axis != f]
        for fs in range(2):
            sign = 1.0 if fs else -1.0
            ha, hb = half[:, a], half[:, b]
            # Round the face so that its front is outside, seen in Blender's axes.
            outline = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
            hand = np.linalg.det(axes)
            if (f == 1) != (fs == 0):
                outline = outline[::-1]
            pa = np.stack([ha * way[0] for way in outline], 1)
            pb = np.stack([hb * way[1] for way in outline], 1)
            local = np.zeros((count, 4, 3))
            local[:, :, a], local[:, :, b], local[:, :, f] = pa, pb, (sign * half[:, f])[:, None]
            world = at[:, None] + np.einsum("nci,nij->ncj", local, axes)
            if (hand < 0).any():
                raise RuntimeError("a box is mirrored")
            points.append(world * FLIP * 0.01)
            qa, qb = pa + centre[:, a, None], pb + centre[:, b, None]
            if f != 2:
                qb = -qb
            plane = np.floor((sign * half[:, f] + centre[:, f]) / 8.0 + 0.37) + 57.0 * f + 131.0 * fs
            start = np.stack([np.sin(plane * 12.9898 + 1.7), np.sin(plane * 78.233 + 0.3)], 1) * 43758.5453
            start -= np.floor(start)
            turned = (grain > 0.5) & ((hb > ha) == (grain < 1.5))
            u, v = np.where(turned[:, None], qb, qa), np.where(turned[:, None], qa, qb)
            uv = np.stack([u / (tile or 100.0) + start[:, 0, None], v / (tile or 100.0) + start[:, 1, None]], 2)
            near = np.stack([qa / 97.0 + start[:, 1, None], qb / 97.0 + start[:, 0, None]], 2)
            uvs.append(uv)
            nears.append(near)
            # Centimetres to each side: along +a, -a, +b, -b.
            sides = np.stack([ha[:, None] - pa, ha[:, None] + pa, hb[:, None] - pb, hb[:, None] + pb], 2)
            side = f * 2 + fs
            word, first = bits[:, 1 if side < 3 else 2], (side if side < 3 else side - 3) * 4
            for_a, for_b = OPEN_SIDES[f]
            is_open = np.stack([(bits[:, 0] >> bit) & 1 for bit in (for_a(fs, 1), for_a(fs, 0), for_b(fs, 1), for_b(fs, 0))], 1)
            stands = np.stack([(word >> (first + bit)) & 1 for bit in (1, 0, 3, 2)], 1)
            edge = np.where(is_open[:, None, :] == 1, sides, NOTHING)
            corner = np.where(stands[:, None, :] == 1, sides, NOTHING)
            # The edges in the order of the texture's two ways: +along, -along, +across, -across.
            down = 1.0 if f == 2 else -1.0
            way_a, way_b = axes[:, a], axes[:, b] * down
            order_plain = [0, 1, 2, 3] if f == 2 else [0, 1, 3, 2]
            order_turned = [2, 3, 0, 1] if f == 2 else [3, 2, 0, 1]
            edges.append(np.where(turned[:, None, None], edge[:, :, order_turned], edge[:, :, order_plain]))
            corners.append(corner)
            alongs.append(np.repeat(np.where(turned[:, None], way_b, way_a)[:, None] * FLIP, 4, 1))
            acrosses.append(np.repeat(np.where(turned[:, None], way_a, way_b)[:, None] * FLIP, 4, 1))
            shares.append(np.repeat(dice[:, None], 4, 1))
            cards.append(np.stack([pa / ha[:, None], -pb / hb[:, None]], 2) * 0.5 + 0.5)
    mesh = quads(name, np.concatenate(points).reshape(-1, 3))
    corner_layer(mesh, "Uv", np.concatenate(uvs).reshape(-1, 2) * (1.0, -1.0))
    corner_layer(mesh, "Near", np.concatenate(nears).reshape(-1, 2) * (1.0, -1.0))
    corner_layer(mesh, "Edges", np.concatenate(edges).reshape(-1, 4))
    corner_layer(mesh, "Corners", np.concatenate(corners).reshape(-1, 4))
    corner_layer(mesh, "Along", np.concatenate(alongs).reshape(-1, 3))
    corner_layer(mesh, "Across", np.concatenate(acrosses).reshape(-1, 3))
    corner_layer(mesh, "Share", np.concatenate(shares).reshape(-1))
    if not tile:
        # M_LitPane draws a dim picture on everything that has the size of a screen.
        size = data[:, 14:17] * 2.0
        wide = size[:, :2].max(1)
        screen = (size[:, :2].min(1) < 1.7) & (size[:, 2] > 18.0) & (size[:, 2] < 62.0) & (wide > 28.0) & (wide < 130.0)
        corner_layer(mesh, "Card", np.concatenate(cards).reshape(-1, 2))
        corner_layer(mesh, "Screen", np.tile(np.repeat(screen, 4), 6).astype(np.float32))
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


def draw_blocks(level, shelf):
    groups = {}
    for block in level["blocks"]:
        kind, other, has_light = block[0], block[1], block[23]
        surface = shelf.surface_of(kind, other)
        # The boxes of lamps glow for the eye alone: what they give the room comes from a light of their size.
        key = ("surface", surface) if surface else ("kind", kind, bool(has_light), round(block[24], 2))
        groups.setdefault(key, []).append(block)
    for key, blocks in groups.items():
        if key[0] == "surface":
            entry = shelf.surfaces[key[1]]
            boxes_to_mesh(key[1], blocks, shelf.real_surface(key[1]), entry["tile_cm"], entry.get("look", {}).get("Grain", 0.0))
        else:
            _, kind, has_light, level_of = key
            thing = boxes_to_mesh(looks.KINDS[kind], blocks, shelf.simple_surface(kind, has_light, level_of), 0.0, 0.0)
            if looks.KINDS[kind] == "Glass":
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
        paint = prop["paint"] if "Paint" in names else -1
        key = (prop["asset"], prop["part"], paint, prop["one_paint"], prop["kind"] == self.shelf.car_lights)
        if key not in self.made:
            def material_of(name):
                if name == "Paint":
                    return self.shelf.paint(self.level["paints"][paint])
                if name == "Glass" and not prop["one_paint"]:
                    return self.shelf.paint(self.level["finishes"][self.shelf.glass_finish])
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
                own = {"Paint": self.shelf.own_paint, "Room": self.shelf.room,
                       "Glass": lambda: self.shelf.paint(self.level["finishes"][self.shelf.glass_finish])}
                self.made[key] = self.join(name, model, pieces[part],
                                           lambda slot: own[slot]() if slot in own else self.shelf.model_material(entry, slot, glb.looks(model)[slot]))
        return self.made[key]

    def generated(self, prop):
        source = self.level["models"][str(prop["kind"])]
        painted = any(section["finish"] == 0 for section in source["sections"])
        key = (prop["kind"], prop["paint"] if painted else -1)
        if key not in self.made:
            faces = [np.array(section["corners"], np.int32).reshape(-1, 3) for section in source["sections"]]
            slots = [np.full(len(part), index) for index, part in enumerate(faces)]
            lamp = prop["kind"] in self.shelf.shades
            materials = [self.shelf.paint(self.level["paints"][prop["paint"]] if section["finish"] == 0 else self.level["finishes"][section["finish"]], lamp)
                         for section in source["sections"]]
            points, normals = (np.array(source[name]).reshape(-1, 3) * FLIP for name in ("points", "normals"))
            faces = np.concatenate(faces)
            points += normals * np.random.default_rng(5).random(len(points))[sheets(faces, len(points)), None] * APART  # parts share planes too
            self.made[key] = mesh_of(f"Kind{prop['kind']}", points * 0.01, normals, None, faces, np.concatenate(slots), materials)
        return self.made[key]


def matrix_in_blender(turn, move):
    """turn: the columns of a matrix in the game's axes, move in cm."""
    matrix = np.eye(4)
    matrix[:3, :3] = FLIP[:, None] * turn * FLIP
    matrix[:3, 3] = FLIP * move * 0.01
    return Matrix(matrix.tolist())


def draw_placed(places, models):
    """CityLayout::Outdoor and Decor. Tint and chance of a place travel in the colour of the object, where the materials find them."""
    for name, *numbers in places:
        mesh = models.placed(name)
        if mesh:
            numbers = np.array(numbers)
            thing = show(name, mesh, matrix_in_blender(numbers[3:12].reshape(3, 3).T * numbers[12:15], numbers[:3]))
            thing.color = numbers[15:19]


def draw_covers(level, shelf):
    """CityLayout::Linings and Marks: the paint, paper and floors of Core/Indoors.h and the soot, cracks and stains on them."""
    sheets = {}
    for finish, *numbers in level.get("linings", ()):
        sheets.setdefault(finish, []).append([0, 0, *numbers, 0, 0, 0])
    for finish, rows in sheets.items():
        entry = shelf.surfaces[finish]
        boxes_to_mesh(finish, rows, shelf.real_surface(finish), entry["tile_cm"], entry.get("look", {}).get("Grain", 0.0))
    marks = {}
    for name, *numbers in level.get("marks", ()):
        marks.setdefault(name, []).append(numbers)
    for name, rows in marks.items():
        rows = np.array(rows)
        right, up = rows[:, 3:6] * rows[:, 12, None] * 0.5, rows[:, 9:12] * rows[:, 13, None] * 0.5
        middle = rows[:, :3]
        mesh = quads(name, (np.stack([middle + right - up, middle - right - up, middle - right + up, middle + right + up], 1) * FLIP * 0.01).reshape(-1, 3))
        along = rows[:, 14]
        # Seen from the front the frame's x points to the left, because y comes out of the surface and the axes are left-handed.
        corner_layer(mesh, "Card", np.stack([np.stack([along * u, np.full(len(rows), v)], 1) for u, v in ((0, 0), (1, 0), (1, 1), (0, 1))], 1).reshape(-1, 2))
        corner_layer(mesh, "Strength", np.repeat(rows[:, 15], 4))
        corner_layer(mesh, "Tint", np.repeat(rows[:, 16:19], 4, 0))
        mesh.materials.append(shelf.mark(name))
        thing = show(name, mesh)
        thing.visible_shadow = False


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
        show(mesh.name, mesh, matrix_in_blender(turn, move))


# ---------------------------------------------------------------- light

def light_like(made, kind, candela, colour, reach, **shape):
    """A light with the strength in candela, faded out towards its reach the way the engine does it. Blender wants the whole
    flux: a flat lamp of I candela gives pi * I, a ball 4 * pi * I. Equal lamps share one."""
    key = (kind, round(candela, 3), tuple(colour), round(reach), *sorted(shape.items()))
    if key not in made:
        light = bpy.data.lights.new(kind.title(), kind)
        light.energy, light.color = (math.pi if kind == "AREA" else 4.0 * math.pi) * candela, colour
        for name, value in shape.items():
            setattr(light, name, value)
        s = Sheet(light)
        share = s.power(s.ray("Ray Length") * (100.0 / reach), 4.0)
        fade = s.saturate(1.0 - share)
        s.finish(s.emission((1.0, 1.0, 1.0), fade * fade), "ShaderNodeOutputLight")
        made[key] = light
    return made[key]


def turned(at, down, along):
    """Where a lamp hangs that shines along down, in Blender's axes."""
    back = -Vector(down).normalized()
    side = Vector(along).cross(back).normalized()
    matrix = Matrix((side, back.cross(side), back)).transposed().to_4x4()
    matrix.translation = Vector(at) * 0.01
    return matrix


def draw_lamps(level, made):
    """With the numbers of Core/Lamps.h, whose candela the picture takes for lumen per steradian."""
    for lamp in level["lamps"]:
        at, down, along = (np.array(lamp[name]) * FLIP for name in ("at", "down", "along"))
        if lamp["form"] == "panel":
            light = light_like(made, "AREA", lamp["candela"], lamp["colour"], lamp["reach"], shape="RECTANGLE", size=lamp["width"] * 0.01, size_y=lamp["length"] * 0.01)
        else:
            light = light_like(made, "POINT", lamp["candela"], lamp["colour"], lamp["reach"], shadow_soft_size=lamp["radius"] * 0.01, use_soft_falloff=False)
        show(light.name, light, turned(at, down, along)).visible_camera = False


def draw_fires(level, shelf, made):
    for number, fire in enumerate(level["fires"]):
        foot = np.array(fire["at"]) * FLIP * 0.01
        light = light_like(made, "POINT", fire["candela"], fire["colour"], fire["reach"], shadow_soft_size=fire["radius"] * 0.01, use_soft_falloff=False)
        thing = show("Fire", light, Matrix.Translation(foot + (0.0, 0.0, fire["height"] * 0.01)))
        thing.visible_camera = False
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


def draw_moon(shelf):
    """The numbers of PeakSky.cpp: FRotator(-32, 52, 0), and as many lux as beside real lamps."""
    light = bpy.data.lights.new("Moon", "SUN")
    light.energy, light.angle = shelf.moon, math.radians(0.5357)
    light.color = [((v / 255.0 + 0.055) / 1.055) ** 2.4 for v in (168, 208, 230)]
    pitch, yaw = math.radians(-32.0), math.radians(52.0)
    way = Vector((math.cos(pitch) * math.cos(yaw), -math.cos(pitch) * math.sin(yaw), math.sin(pitch)))
    show("Moon", light, way.to_track_quat("-Z", "Y").to_matrix().to_4x4())


# ---------------------------------------------------------------- the city behind the arena

WINDOW = (1.3, 0.75, 0.32)
DISTRICTS = {0: ("Lit", 0.10, WINDOW, 0.10, 0.0), 1: ("Dark", 0.07, WINDOW, 0.006, 0.0), 2: ("Burning", (0.06, 0.055, 0.05), (2.2, 0.7, 0.12), 0.2, 1.0)}
CAR_LIGHTS = {0: (2.5, 2.3, 1.9), 1: (1.8, 0.12, 0.05), 2: (3.0, 1.1, 0.1)}


def only_seen(thing):
    """It throws no shadow and no light, as in the game, where the far city has a material without light."""
    thing.visible_shadow = thing.visible_diffuse = False
    return thing


def plain_boxes(name, at, axes, half, material):
    count, dice = len(at), np.random.default_rng(7).random(len(at))
    corners = np.array([(x, y, z) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)], float)
    world = at[:, None] + np.einsum("ck,nk,nkj->ncj", corners, half, axes)
    sides = np.array([(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)])
    mesh = quads(name, (world[:, sides] * FLIP * 0.01).reshape(-1, 3))
    corner_layer(mesh, "Share", np.repeat(dice, 24))
    mesh.materials.append(material)
    return only_seen(show(name, mesh))


def card(name, foot, middle, width, height, make):
    """APeakSkyline::AddCard: it faces the arena. make gets the way it goes to the right."""
    to_arena = np.array([middle[0] - foot[0], -foot[1], 0.0])
    to_arena /= np.linalg.norm(to_arena)
    right = np.array([to_arena[1], -to_arena[0], 0.0])
    low, high = foot - right * width * 0.5, foot + right * width * 0.5
    up = np.array([0.0, 0.0, height])
    mesh = quads(name, np.stack([low, high, high + up, low + up]) * FLIP * 0.01)
    corner_layer(mesh, "Card", [(0, 0), (1, 0), (1, 1), (0, 1)])
    mesh.materials.append(make(right))
    only_seen(show(name, mesh))


def draw_far(level, shelf, made):
    far = level["far"]
    middle = np.array(far["middle"])
    rows = np.array(far["blocks"])
    pitch, yaw, roll = np.radians(rows[:, 8]), np.radians(rows[:, 9]), np.radians(rows[:, 7])
    (sp, sy, sr), (cp, cy, cr) = np.sin([pitch, yaw, roll]), np.cos([pitch, yaw, roll])
    axes = np.stack([np.stack([cp * cy, cp * sy, sp], 1), np.stack([sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp], 1),
                     np.stack([-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp], 1)], 1)  # FRotationMatrix
    for kind, (name, colour, window, lit, fire) in DISTRICTS.items():
        these = rows[:, 0] == kind
        if these.any():
            plain_boxes(name, rows[these, 1:4], axes[these], rows[these, 4:7], shelf.district(name, colour, window, lit, fire))
    wide = far["reach"] * 1.4
    plain_boxes("Ground", middle[None] - (0.0, 0.0, 20.0), np.eye(3)[None], np.array([[wide, wide, 20.0]]), shelf.district("Ground", 0.03, WINDOW, 0.0, 0.0))
    lights = np.array(far["lights"])
    for kind, colour in CAR_LIGHTS.items():
        these = lights[lights[:, 0] == kind]
        if len(these):
            plain_boxes(f"CarLight{kind}", these[:, 1:4], these[:, 4:13].reshape(-1, 3, 3), these[:, 13:16] * 0.5, shelf.bulb(f"CarLight{kind}", colour))
    for beam in far["beams"]:
        light = light_like(made, "SPOT", 260.0, (1.0, 0.88, 0.7), 1500.0, spot_size=math.radians(68.0), spot_blend=0.7, shadow_soft_size=0.1)
        show("Beam", light, turned(np.array(beam[:3]) * FLIP, np.array(beam[3:]) * FLIP, (0.0, 0.0, 1.0)))
    for number, (x, y, z, width, height, heat, seed) in enumerate(far["fires"]):
        card("Smoke", np.array([x, y, z]), middle, width, height, lambda right: shelf.column(number, z, height, heat, seed, 0.7 * right[0]))
    for number, (bearing, strength) in enumerate(((0.4, 0.15), (2.6, 0.11), (4.4, 0.18))):
        foot = middle + np.array([math.cos(bearing), math.sin(bearing), 0.0]) * 125000.0
        card("Glow", foot, middle, 190000.0, 42000.0, lambda right: shelf.horizon(number, tuple(v * strength for v in (1.0, 0.34, 0.09)), middle[2], 42000.0))
    high, half = 90000.0, 8.0e5
    mesh = quads("Pall", (np.array([(-half, -half, high), (half, -half, high), (half, half, high), (-half, half, high)]) + (middle[0], 0.0, 0.0)) * FLIP * 0.01)
    mesh.materials.append(shelf.pall(middle, far["fires"]))
    only_seen(show("Pall", mesh))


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
    settings.file_format, settings.color_mode, settings.color_depth = "OPEN_EXR", "RGB", "32"
    scene.view_settings.view_transform = "Raw"
    if options.draft:
        scene.render.use_simplify = True
        cycles.texture_limit_render = "1024"
    with tempfile.TemporaryDirectory() as folder:
        scene.render.filepath = str(pathlib.Path(folder) / "light.exr")
        bpy.ops.render.render(write_still=True)
        picture = bpy.data.images.load(scene.render.filepath)
        picture.colorspace_settings.name = "Non-Color"
        pixels = np.empty(size[0] * size[1] * picture.channels, np.float32)
        picture.pixels.foreach_get(pixels)
        return pixels.reshape(size[1], size[0], -1)[::-1, :, :3].astype(np.float64)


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
    parser.add_argument("--threads", type=int, default=2)
    parser.add_argument("--ev", type=float, default=-0.6, help="exposure as EV100, higher is darker")
    parser.add_argument("--noisy", action="store_true", help="without the noise filter")
    parser.add_argument("--keep", action="store_true", help="also saves the light in cd/m2 as <picture>.npy, for other exposures later")
    parser.add_argument("--beside", help="a picture of the game: also writes <picture>_beside.jpg")
    options = parser.parse_args()
    if options.list:
        return subprocess.run([str(dump_tool()), "--list"]).returncode
    if options.eye and options.picture is None:
        options.picture, options.spot = options.spot, None
    if not options.picture or bool(options.eye) != bool(options.at) or not (options.eye or options.spot):
        parser.error("name a place or give --eye and --at, and a picture to write")
    size = tuple(options.size or ((480, 270) if options.draft else (1280, 720)))
    options.samples = options.samples or (32 if options.draft else 128)

    started = time.time()
    level = read_level(options)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    shelf = looks.Shelf(ROOT, level)
    draw_blocks(level, shelf)
    models = Models(level, shelf)
    draw_props(level, shelf, models)
    draw_placed(level.get("outdoor", ()), models)
    draw_placed(level.get("decor", ()), models)
    draw_covers(level, shelf)
    lights = {}
    draw_lamps(level, lights)
    draw_fires(level, shelf, lights)
    draw_far(level, shelf, lights)
    draw_moon(shelf)
    shelf.sky()
    set_camera(level, size)
    ready = time.time()
    light = render(options, size)
    done = time.time()
    if options.keep:
        np.save(pathlib.Path(options.picture).with_suffix(".npy"), light.astype(np.float32))
    shown = film.develop(light, ev=options.ev)
    film.save(shown, options.picture)
    if options.beside:
        film.beside(options.beside, options.picture, pathlib.Path(options.picture).with_name(pathlib.Path(options.picture).stem + "_beside.jpg"))
    print(f"{options.picture}: {ready - started:.0f} s to build, {done - ready:.0f} s to draw ({time.process_time():.0f} s of the processor in all), middle of the picture {np.median(light.mean(2)):.3f} cd/m2")
    return 0


if __name__ == "__main__":
    sys.stdout.reconfigure(line_buffering=True)
    sys.exit(main())
