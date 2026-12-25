"""Plain pictures of a city from around.py: one even colour per kind of thing, daylight, no surfaces. For judging shape and proportion.

    /opt/bl/bin/python Tools/massing/clay.py city.json street.png --eye 0 6000 165 --at -400 -2000 3500 --fov 75
    /opt/bl/bin/python Tools/massing/clay.py city.json above.png --eye 9000 14000 16000 --at 0 0 1500 --fov 45

Centimetres, x east, y south, z up, as in the game. It needs Blender's Python module (pip install bpy numpy).
Windows are painted on the fronts, storey by storey, so that the size of a house can be read. Towers without boxes of their own
are drawn from their base and height.
"""
import argparse
import json
import math

import bpy
import numpy as np
from mathutils import Matrix, Vector

SCALE = 0.01
COLOURS = {
    "house": (0.62, 0.60, 0.57), "pavement": (0.55, 0.55, 0.54), "kerb": (0.42, 0.42, 0.42), "road": (0.16, 0.165, 0.175),
    "paint": (0.75, 0.75, 0.73), "car": (0.45, 0.47, 0.50), "pane": (0.08, 0.09, 0.10), "light": (0.95, 0.80, 0.50),
    "lamp": (0.20, 0.21, 0.22), "rubble": (0.50, 0.48, 0.45), "tower": (0.70, 0.71, 0.73), "fallen": (0.78, 0.60, 0.50),
    "window": (0.13, 0.145, 0.165)}
CORNERS = np.array([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)], float)
FACES = np.array([[0, 1, 3, 2], [4, 6, 7, 5], [0, 4, 5, 1], [2, 3, 7, 6], [0, 2, 6, 4], [1, 5, 7, 3]])


def flip(points):
    """The game's axes are left-handed, Blender's are not."""
    return points * np.array([SCALE, -SCALE, SCALE])


def mesh(name, points, faces, colour, shades=None):
    """One object for many faces of four corners. shades: a factor for each face."""
    data = bpy.data.meshes.new(name)
    data.vertices.add(len(points))
    data.vertices.foreach_set("co", flip(points).astype(np.float32).ravel())
    data.loops.add(faces.size)
    data.loops.foreach_set("vertex_index", faces.astype(np.int32).ravel())
    data.polygons.add(len(faces))
    data.polygons.foreach_set("loop_start", np.arange(0, faces.size, faces.shape[1], dtype=np.int32))
    layer = data.color_attributes.new("shade", "FLOAT_COLOR", "CORNER")
    colours = np.ones((faces.size, 4), np.float32)
    colours[:, :3] = np.array(colour, np.float32)
    if shades is not None:
        colours[:, :3] *= np.repeat(np.asarray(shades, np.float32), faces.shape[1])[:, None]
    layer.data.foreach_set("color", colours.ravel())
    data.update()
    data.validate()
    data.shade_flat()
    thing = bpy.data.objects.new(name, data)
    thing.data.materials.append(clay())
    bpy.context.scene.collection.objects.link(thing)
    return thing


def clay():
    found = bpy.data.materials.get("clay")
    if found:
        return found
    material = bpy.data.materials.new("clay")
    material.use_nodes = True
    nodes, links = material.node_tree.nodes, material.node_tree.links
    shader = nodes["Principled BSDF"]
    shader.inputs["Roughness"].default_value = 0.9
    colour = nodes.new("ShaderNodeAttribute")
    colour.attribute_name = "shade"
    links.new(colour.outputs["Color"], shader.inputs["Base Color"])
    return material


def boxes(rows):
    """Corners and faces of boxes given as in city.json."""
    rows = np.asarray(rows, float).reshape(-1, 12)
    x, z = rows[:, 6:9], rows[:, 9:12]
    y = np.cross(z, x)
    axes = np.stack([x, y, z], 1) * rows[:, 3:6, None]
    points = rows[:, None, :3] + np.einsum("ck,nkd->ncd", CORNERS, axes)
    faces = FACES[None] + np.arange(len(rows))[:, None, None] * 8
    return points.reshape(-1, 3), faces.reshape(-1, 4)


def windows(fronts):
    """Dark panes on every front, a storey 3.35 m high above shops of 4.06 m."""
    quads = []
    for x, y, z, ax, ay, width, height, seed in fronts:
        along, out = np.array([ax, ay, 0.0]), np.array([-ay, ax, 0.0])
        foot, up = np.array([x, y, z]), np.array([0, 0, 1.0])
        count = max(int(round(width / (250 + int(seed) % 3 * 35))), 1)
        bay, storeys = width / count, max(int(round((height - 100 - 406) / 335)), 0)
        wide = bay * (0.38 + 0.06 * (int(seed) % 4))
        shops = z < 100  # what stands on a roof has none
        if not shops:
            storeys = max(int(round((height - 100) / 335)), 0)
        rows = [((406 if shops else 0) + n * 335 + 85, 175) for n in range(storeys)]
        for column in range(count):
            middle = (column + 0.5) * bay - width / 2
            for low, tall in rows:
                quads.append([middle - wide / 2, middle + wide / 2, low, low + tall, *foot, *along, *out])
        panes = max(int(round(width / 480)), 1) if shops else 0
        for n in range(panes):
            a, b = n * width / panes - width / 2 + 30, (n + 1) * width / panes - width / 2 - 30
            quads.append([a, b, 45, 330, *foot, *along, *out])
    quads = np.asarray(quads, float)
    foot, along, out = quads[:, 4:7], quads[:, 7:10], quads[:, 10:13]
    up = np.array([0, 0, 1.0])
    corner = lambda side, level: foot + along * quads[:, side, None] + up * quads[:, level, None] + out * 2.0
    points = np.stack([corner(0, 2), corner(1, 2), corner(1, 3), corner(0, 3)], 1).reshape(-1, 3)
    return points, np.arange(len(points)).reshape(-1, 4)


def bands(rows):
    """A dark band of windows on the four walls of every room of a tower that is given room by room."""
    rows = np.asarray(rows, float).reshape(-1, 12)
    rows = rows[(rows[:, 3] > 300) & (rows[:, 4] > 300)]
    x, z = rows[:, 6:9], rows[:, 9:12]
    y = np.cross(z, x)
    quads = []
    for out, along, depth, half in ((x, y, 3, 4), (-x, -y, 3, 4), (y, -x, 4, 3), (-y, x, 4, 3)):
        middle = rows[:, :3] + out * (rows[:, depth, None] + 3)
        side, high = along * (rows[:, half, None] - 25), z * rows[:, 5, None]
        quads.append(np.stack([middle - side - high * 0.5, middle + side - high * 0.5, middle + side + high * 0.78, middle - side + high * 0.78], 1))
    points = np.concatenate(quads).reshape(-1, 3)
    return points, np.arange(len(points)).reshape(-1, 4)


def prism(base, low, high):
    """An upright solid over any outline: walls as quads, top as one face."""
    base = np.asarray(base, float)
    n = len(base)
    points = np.vstack([np.column_stack([base, np.full(n, low)]), np.column_stack([base, np.full(n, high)])])
    walls = np.array([[i, (i + 1) % n, (i + 1) % n + n, i + n] for i in range(n)])
    return points, walls


def tower(entry):
    parts = entry.get("parts") or [{"base": entry["base"], "from": 0, "to": entry["height"]}]
    colour = COLOURS["fallen" if entry.get("falls") else "tower"]
    for index, part in enumerate(parts):
        points, walls = prism(part["base"], part["from"], part["to"])
        mesh(f"{entry['name']}{index}", points, walls, colour)
        top = bpy.data.meshes.new("top")
        top.from_pydata([tuple(p) for p in flip(points[len(points) // 2:])], [], [list(range(len(points) // 2))])
        layer = top.color_attributes.new("shade", "FLOAT_COLOR", "CORNER")
        layer.data.foreach_set("color", np.tile(np.array([*colour, 1.0], np.float32), len(points) // 2))
        thing = bpy.data.objects.new("top", top)
        thing.data.materials.append(clay())
        bpy.context.scene.collection.objects.link(thing)
        base = np.asarray(part["base"], float)
        quads, storeys = [], int((part["to"] - part["from"]) / 360)
        turn = np.sum(base[:, 0] * np.roll(base[:, 1], -1) - np.roll(base[:, 0], -1) * base[:, 1])
        for a, b in zip(base, np.roll(base, -1, 0)):
            way = (b - a) / np.linalg.norm(b - a)
            out = np.array([-way[1], way[0]]) * (1 if turn < 0 else -1)
            for storey in range(storeys):
                z = part["from"] + storey * 360
                p, q = a + way * 25 + out * 3, b - way * 25 + out * 3
                quads.append([[*p, z + 90], [*q, z + 90], [*q, z + 330], [*p, z + 330]])
        points = np.asarray(quads, float).reshape(-1, 3)
        mesh("bands", points, np.arange(len(points)).reshape(-1, 4), COLOURS["window"])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("city")
    parser.add_argument("picture")
    parser.add_argument("--eye", type=float, nargs=3, required=True)
    parser.add_argument("--at", type=float, nargs=3, required=True)
    parser.add_argument("--fov", type=float, default=75.0)
    parser.add_argument("--size", type=int, nargs=2, default=(1600, 900))
    parser.add_argument("--samples", type=int, default=24)
    parser.add_argument("--threads", type=int, default=4)
    parser.add_argument("--sun", type=float, nargs=2, default=(215.0, 38.0), help="compass bearing it shines from, and height, degrees")
    parser.add_argument("--rooms", help='towers room by room instead: {"boxes": {"standing": [...], "wreck": [...]}}')
    options = parser.parse_args()

    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    city = json.load(open(options.city))
    for kind, rows in city["boxes"].items():
        if kind in ("house", "kerb", "pavement"):  # two that overlap at the same height would flicker black
            rows = np.asarray(rows, float).reshape(-1, 12)
            rows[:, 5] += np.arange(len(rows)) % 11 * 0.4
        points, faces = boxes(rows)
        shades = None
        if kind == "house":  # neighbours differ a little, by the height of their roofs
            tops = np.round(np.asarray(rows)[:, 2] + np.asarray(rows)[:, 5])
            shades = np.repeat(0.72 + 0.34 * ((tops * 0.618034) % 1.0), 6)
        mesh(kind, points, faces, COLOURS[kind], shades)
    if city["fronts"]:
        points, faces = windows(city["fronts"])
        mesh("windows", points, faces, COLOURS["window"])
    if options.rooms:
        for kind, rows in json.load(open(options.rooms))["boxes"].items():
            points, faces = boxes(rows)
            mesh(kind, points, faces, COLOURS["tower" if kind == "standing" else "fallen"])
            points, faces = bands(rows)
            mesh(f"{kind} windows", points, faces, COLOURS["window"])
    else:
        for entry in city["towers"]:
            tower(entry)

    world = bpy.data.worlds.new("sky")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.62, 0.74, 0.92, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.75
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy, sun.data.angle, sun.data.color = 3.6, math.radians(1.5), (1.0, 0.93, 0.82)
    bearing, height = map(math.radians, options.sun)
    way = Vector((math.sin(bearing) * math.cos(height), math.cos(bearing) * math.cos(height), math.sin(height)))
    sun.rotation_euler = way.to_track_quat("Z", "Y").to_euler()
    scene.collection.objects.link(sun)

    camera = bpy.data.objects.new("eye", bpy.data.cameras.new("eye"))
    eye, at = (Vector(flip(np.array(v, float))) for v in (options.eye, options.at))
    camera.data.angle = math.radians(options.fov)
    camera.data.clip_end = 5000
    camera.matrix_world = Matrix.Translation(eye) @ (at - eye).to_track_quat("-Z", "Y").to_matrix().to_4x4()
    scene.collection.objects.link(camera)
    scene.camera = camera

    scene.render.engine = "CYCLES"
    scene.cycles.samples = options.samples
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 3
    scene.render.threads_mode, scene.render.threads = "FIXED", options.threads
    scene.render.resolution_x, scene.render.resolution_y = options.size
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.render.filepath = options.picture
    scene.render.image_settings.file_format = "JPEG" if options.picture.endswith(".jpg") else "PNG"
    scene.render.image_settings.quality = 90
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    main()
