"""Checks the real gun models against the figures the game aims with, and draws them.

    python Tools/assets/weapon_preview.py             measure only
    python Tools/assets/weapon_preview.py --out DIR   also draw each gun from the side, as aimed, and its sights up close

It needs Blender as a module (pip install bpy) and the files that fetch.py downloads. The model is put in place exactly
as Assets/README.md says: Unreal's own conversion of glTF first, (x, z, y) * 100, then `place`.
"""
import argparse
import json
import math
import pathlib
import re
import sys

import bpy
from mathutils import Matrix, Vector

import fetch

ROOT = pathlib.Path(__file__).resolve().parents[2]
TOLERANCE_CM = .1
AIM_FOV = 65  # PeakBody::AimFov


def rigs():
    """Sight height and muzzle of each gun, read from Core/Weapons.h."""
    text = (ROOT / "Source/Peak/Core/Weapons.h").read_text(encoding="utf-8")
    rows = re.findall(r'FireMode::\w+, [\d.]+, \d+, [\d.]+, [\d.]+, ([\d.]+), ([\d.]+),.*WeaponShapes::(\w+)\(\)', text)
    return {f"Weapons/{name}": (float(sight), float(muzzle)) for sight, muzzle, name in rows}


def eye_x(name):
    return -{"Weapons/M870": 38.0, "Weapons/AKM": 30.0, "Weapons/Glock17": 48.0}.get(name, 24.0)  # as in SightedHold


def blade(name):
    """Where FrontMark of Core/WeaponRig.h puts the black blade on the real model: its back and its front."""
    rows = re.findall(r"\{GunPart::\w+, \{[^}]*\}, \{([\d.]+), ([\d.]+), [\d.]+\}, [\d.]+, [\d.]+\}", (ROOT / "Source/Peak/Core/WeaponRig.h").read_text(encoding="utf-8"))
    back, front = rows[["M4A1", "AKM", "MP5A3", "Glock17", "M870"].index(name.split("/")[1])]
    return float(back), float(front)


def load(entry):
    """Blender ends up with the gun's y (right) on its X, x (forward) on Y and z on Z, in metres."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(fetch.place_of(next(f for f in entry["files"] if f["path"] == entry["main"]))))
    place = entry["place"]
    from_blender = Matrix(((1, 0, 0, 0), (0, -1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1)))  # to Unreal's conversion: glTF (x, z, y)
    to_blender = Matrix(((0, 1, 0, 0), (1, 0, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1)))
    turn = Matrix.Rotation(math.radians(place["yaw_deg"]), 4, "Z")
    move = Matrix.Translation([value / 100 for value in place["offset_cm"]])
    whole = to_blender @ move @ turn @ Matrix.Scale(place["scale"], 4) @ from_blender
    for thing in [thing for thing in bpy.data.objects if thing.parent is None]:
        thing.matrix_world = whole @ thing.matrix_world
    bpy.context.view_layer.update()


def look(eye, right_deg, up_deg):
    """What stands in that direction, as x, y, z in the gun's frame, or None."""
    way = Vector((math.tan(math.radians(right_deg)), 1, math.tan(math.radians(up_deg)))).normalized()
    hit, at, *_ = bpy.context.scene.ray_cast(bpy.context.evaluated_depsgraph_get(), Vector((eye[1], eye[0], eye[2])) / 100, way)
    return (at.y * 100, at.x * 100, at.z * 100) if hit else None


def measure(name, sight, muzzle):
    """Returns what is wrong."""
    points = [thing.matrix_world @ v.co * 100 for thing in bpy.data.objects if thing.type == "MESH" for v in thing.data.vertices]
    front = max(p.y for p in points)
    ring = [p for p in points if p.y > front - .1 and abs(p.x) < 1.4 and abs(p.z) < 1.4]
    side, height = [(max(values) + min(values)) / 2 for values in ([p.x for p in ring], [p.z for p in ring])]
    eye = (eye_x(name), 0, sight)
    up = .3
    while up > -.5 and not look(eye, 0, up):
        up -= .002
    tip = look(eye, 0, up)
    clear = all(not look(eye, right / 20, step / 50) for right in range(-4, 5) for step in range(3, 16))
    print(f"{name}: muzzle {front:.2f} (game {muzzle}), bore off by {side:.2f} right {height:.2f} up, front sight at {tip[0]:.1f} "
          f"with its tip at {tip[2]:.2f} (game {sight}), target {'in plain view' if clear else 'COVERED'}")
    wrong = []
    if abs(front - muzzle) > TOLERANCE_CM:
        wrong.append(f"{name}: muzzle")
    if math.hypot(side, height) > .35:
        wrong.append(f"{name}: bore")
    if abs(tip[2] - sight) > TOLERANCE_CM or tip[0] < 10:
        wrong.append(f"{name}: sights")
    back, front_side = blade(name)
    if not back < look(eye, 0, up - .03)[0] < front_side:
        wrong.append(f"{name}: the glowing dot is not on the post")
    if not clear:
        wrong.append(f"{name}: view")
    return wrong


def stage():
    """A grey room with a soft light from above and a cooler one from the side."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 48
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 4
    scene.render.resolution_x, scene.render.resolution_y = 1280, 720
    world = bpy.data.worlds.new("Room")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (.42, .47, .52, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = .6
    scene.world = world
    for at, watts, size in (((.9, -.3, 1.1), 22, .7), ((-.9, .7, .8), 12, .5), ((.7, 1.1, -.2), 4, .5)):
        light = bpy.data.lights.new("Lamp", "AREA")
        light.energy, light.size = watts, size
        lamp = bpy.data.objects.new("Lamp", light)
        lamp.location = at
        lamp.rotation_euler = (Vector((0, .1, 0)) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
        scene.collection.objects.link(lamp)
    return scene


def draw(scene, path, at, turn, ortho=None, fov=None):
    camera = bpy.data.cameras.new("Camera")
    camera.clip_start = .01
    if ortho:
        camera.type, camera.ortho_scale = "ORTHO", ortho
    else:
        camera.angle = math.radians(fov)
    holder = bpy.data.objects.new("Camera", camera)
    holder.location, holder.rotation_euler = at, turn
    scene.collection.objects.link(holder)
    scene.camera = holder
    scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--out", type=pathlib.Path)
    options = parser.parse_args()
    wrong = []
    for entry in json.loads((ROOT / "Assets/manifest/weapons.json").read_text(encoding="utf-8")):
        name = entry["id"]
        sight, muzzle = rigs()[name]
        load(entry)
        wrong += measure(name, sight, muzzle)
        if options.out:
            options.out.mkdir(parents=True, exist_ok=True)
            points = [thing.matrix_world @ v.co for thing in bpy.data.objects if thing.type == "MESH" for v in thing.data.vertices]
            low, high = min(p.y for p in points), max(p.y for p in points)
            middle = (min(p.z for p in points) + max(p.z for p in points)) / 2
            scene = stage()
            short = name.split("/")[1]
            draw(scene, options.out / f"{short}_side.png", (2, (low + high) / 2, middle), (math.pi / 2, 0, math.pi / 2), ortho=(high - low) * 1.12)
            draw(scene, options.out / f"{short}_aim.png", (0, eye_x(name) / 100, sight / 100), (math.pi / 2, 0, 0), fov=AIM_FOV)
            draw(scene, options.out / f"{short}_sights_close.png", (0, eye_x(name) / 100, sight / 100), (math.pi / 2, 0, 0), fov=12)
    for problem in wrong:
        print("WRONG", problem, file=sys.stderr)
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
