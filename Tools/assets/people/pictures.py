"""Renders the finished people in the poses of the game: python pictures.py OUT WEAPONS [names of pictures]. WEAPONS is the Assets
folder that has the guns. Reads what build_people.py wrote."""
import json
import math
import pathlib
import struct
import sys

import bpy
import numpy as np
from mathutils import Vector

import rig
import weapon
from human import BONES, flip

ROOT = pathlib.Path(__file__).resolve().parents[3]
BUILT = ROOT / "Assets" / "Built" / "People"


class Model:
    """A .glb of ours, back in the work frame."""

    def __init__(self, name):
        raw = (BUILT / name / f"{name}.glb").read_bytes()
        size = struct.unpack("<I", raw[12:16])[0]
        self.doc, blob = json.loads(raw[20:20 + size]), raw[28 + size:]

        def read(i):
            a = self.doc["accessors"][i]
            v = self.doc["bufferViews"][a["bufferView"]]
            kind = {5126: np.float32, 5121: np.uint8, 5123: np.uint16, 5125: np.uint32}[a["componentType"]]
            width = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}[a["type"]]
            return np.frombuffer(blob, kind, a["count"] * width, v["byteOffset"]).reshape(-1, width)

        self.name, self.sections = name, {}
        back = lambda v: np.stack([v[:, 0], -v[:, 2], v[:, 1]], 1).astype(float)
        for p in self.doc["meshes"][0]["primitives"]:
            a = p["attributes"]
            weights = np.zeros((self.doc["accessors"][a["POSITION"]]["count"], len(BONES)))
            np.add.at(weights, (np.arange(len(weights))[:, None], read(a["JOINTS_0"])), read(a["WEIGHTS_0"]) / 65535)
            self.sections[self.doc["materials"][p["material"]]["name"]] = (back(read(a["POSITION"])) * 100, back(read(a["NORMAL"])), read(a["TEXCOORD_0"]), weights, read(p["indices"]).reshape(-1, 3))
        order = np.ix_([0, 2, 1, 3], [0, 2, 1, 3])
        self.inverse = []
        for m in read(self.doc["skins"][0]["inverseBindMatrices"]):
            m = np.linalg.inv(m.reshape(4, 4).T.astype(float))[order]
            m[:3, 3] *= 100
            self.inverse.append(np.linalg.inv(flip(m)))

    def posed(self, now):
        """name to points, normals of each section."""
        moves = np.stack([a @ b for a, b in zip(now, self.inverse)])
        out = {}
        for name, (p, n, _, w, _) in self.sections.items():
            m = np.einsum("nb,bij->nij", w, moves)
            out[name] = np.einsum("nij,nj->ni", m[:, :3, :3], p) + m[:, :3, 3], np.einsum("nij,nj->ni", m[:, :3, :3], n)
        return out


def scene(samples=24, world=(.03, .032, .036), strength=1.0):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.world = bpy.data.worlds.new("w")
    s.world.use_nodes = True
    s.world.node_tree.nodes["Background"].inputs[0].default_value = (*world, 1)
    s.world.node_tree.nodes["Background"].inputs[1].default_value = strength
    s.render.engine, s.cycles.samples, s.cycles.use_denoising = "CYCLES", samples, True
    s.cycles.max_bounces = 4
    s.view_settings.view_transform = "AgX"
    return s


def picture(path, data):
    image = bpy.data.images.load(str(path), check_existing=True)
    image.colorspace_settings.name = "Non-Color" if data else "sRGB"
    return image


def material(folder, name, factor=None):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    t, b = m.node_tree, m.node_tree.nodes["Principled BSDF"]
    if factor:
        b.inputs["Base Color"].default_value = (*factor[0], 1)
        b.inputs["Roughness"].default_value, b.inputs["Metallic"].default_value = factor[1:]
        return m

    def tex(kind, data):
        n = t.nodes.new("ShaderNodeTexImage")
        n.image = picture(folder / f"T_{name}_{kind}.jpg", data)
        return n

    t.links.new(tex("Color", False).outputs[0], b.inputs["Base Color"])
    split = t.nodes.new("ShaderNodeSeparateColor")
    t.links.new(tex("ORM", True).outputs[0], split.inputs[0])
    t.links.new(split.outputs[1], b.inputs["Roughness"])
    t.links.new(split.outputs[2], b.inputs["Metallic"])
    n = t.nodes.new("ShaderNodeNormalMap")
    t.links.new(tex("Normal", True).outputs[0], n.inputs["Color"])
    t.links.new(n.outputs[0], b.inputs["Normal"])
    if not (folder / f"T_{name}_Mask.jpg").exists():
        # The game does not draw the inside of clothes: what shows as a hole there is a hole here.
        front = t.nodes.new("ShaderNodeMath")
        front.operation, front.inputs[0].default_value = "SUBTRACT", 1
        t.links.new(t.nodes.new("ShaderNodeNewGeometry").outputs["Backfacing"], front.inputs[1])
        t.links.new(front.outputs[0], b.inputs["Alpha"])
    else:
        # Cut out, as the game does it.
        cut = t.nodes.new("ShaderNodeMath")
        cut.operation, cut.inputs[1].default_value = "GREATER_THAN", .4
        t.links.new(tex("Mask", True).outputs[0], cut.inputs[0])
        t.links.new(cut.outputs[0], b.inputs["Alpha"])
    return m


def put(name, points, normals, uv, tris, mat):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata((points / 100).tolist(), [], tris.tolist())
    mesh.uv_layers.new(name="UV").data.foreach_set("uv", (np.stack([uv[:, 0], 1 - uv[:, 1]], 1))[tris.ravel()].astype(np.float32).ravel())
    mesh.shade_smooth()
    if normals is not None:
        mesh.normals_split_custom_set_from_vertices((normals / np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-9)).tolist())
    mesh.materials.append(mat)
    ob = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def person(model, now, move=np.eye(4), only=None):
    folder = BUILT / model.name
    for name, (p, n) in model.posed(now).items():
        if only and name not in only:
            continue
        p, n = p @ move[:3, :3].T + move[:3, 3], n @ move[:3, :3].T
        _, _, uv, _, tris = model.sections[name]
        mat = bpy.data.materials.get(name) or material(folder, name)
        put(name, p, n, uv, tris, mat)


def gun(name, at, root, move=np.eye(4)):
    parts, doc, blob = weapon.load(name, root)
    at = move @ at
    for k, (p, uv, which) in enumerate(parts):
        p = p @ at[:3, :3].T + at[:3, 3]
        mat = bpy.data.materials.get(f"{name}{which}") or gun_material(f"{name}{which}", doc, blob, which)
        put(f"{name}{k}", p, None, uv, np.arange(len(p)).reshape(-1, 3), mat)


def gun_material(name, doc, blob, which):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    t, b = m.node_tree, m.node_tree.nodes["Principled BSDF"]
    try:
        d = doc["materials"][which]["pbrMetallicRoughness"]
    except (KeyError, IndexError, TypeError):
        d = {}
    f = d.get("baseColorFactor", [.03, .03, .032, 1])
    b.inputs["Base Color"].default_value = f
    b.inputs["Roughness"].default_value, b.inputs["Metallic"].default_value = max(d.get("roughnessFactor", .5), .35), min(d.get("metallicFactor", .3), .6)

    def tex(i, data):
        source = doc["images"][doc["textures"][i]["source"]]
        v = doc["bufferViews"][source["bufferView"]]
        path = pathlib.Path(bpy.app.tempdir) / f"{name}{i}.bin"
        path.write_bytes(blob[v.get("byteOffset", 0):v.get("byteOffset", 0) + v["byteLength"]])
        n = t.nodes.new("ShaderNodeTexImage")
        n.image = picture(path, data)
        return n

    if "baseColorTexture" in d:
        t.links.new(tex(d["baseColorTexture"]["index"], False).outputs[0], b.inputs["Base Color"])
    if "metallicRoughnessTexture" in d:
        split = t.nodes.new("ShaderNodeSeparateColor")
        t.links.new(tex(d["metallicRoughnessTexture"]["index"], True).outputs[0], split.inputs[0])
        t.links.new(split.outputs[1], b.inputs["Roughness"])
        t.links.new(split.outputs[2], b.inputs["Metallic"])
    return m


def area(at, to, size, power, colour=(1, 1, 1)):
    light = bpy.data.lights.new("area", "AREA")
    light.size, light.energy, light.color = size / 100, power, colour
    ob = bpy.data.objects.new("area", light)
    ob.location = Vector(at) / 100
    ob.rotation_euler = (Vector(to) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(ob)


def box(low, high, colour, rough=.8):
    low, high = np.array(low) / 100, np.array(high) / 100
    bpy.ops.mesh.primitive_cube_add(size=1, location=(low + high) / 2, scale=high - low)
    m = bpy.data.materials.new("box")
    m.use_nodes = True
    m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*colour, 1)
    m.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = rough
    bpy.context.object.data.materials.append(m)


def shoot(path, at, to, lens=None, fov=None, size=(1280, 720), roll=0):
    s = bpy.context.scene
    camera = bpy.data.cameras.new("c")
    camera.clip_start = .01
    if fov:
        camera.angle = math.radians(fov)
    else:
        camera.lens = lens
    ob = bpy.data.objects.new("c", camera)
    ob.location = Vector(at) / 100
    q = (Vector(to) - Vector(at)).to_track_quat("-Z", "Y")
    ob.rotation_euler = q.to_euler()
    ob.rotation_euler.rotate_axis("Z", math.radians(roll))
    s.collection.objects.link(ob)
    s.camera = ob
    s.render.resolution_x, s.render.resolution_y = size
    s.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)


def studio():
    """Plain grey, soft light from the side: nothing hides here."""
    scene(24, (.10, .105, .115))
    bpy.context.scene.view_settings.exposure = .9
    box((-600, -600, -10), (600, 600, 0), (.16, .16, .165))
    area((260, 220, 330), (0, 0, 110), 160, 95, (1, .95, .88))
    area((150, -320, 230), (0, 0, 110), 200, 45, (.8, .9, 1))
    area((-300, 60, 290), (0, 0, 120), 120, 70)


def capsules(zones, move=np.eye(4)):
    """What a bullet can hit, as glass."""
    m = bpy.data.materials.new("glass")
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = b.inputs["Emission Color"].default_value = (1, .25, .05, 1)
    b.inputs["Emission Strength"].default_value, b.inputs["Alpha"].default_value = .5, .16
    for z in zones:
        a, e, r = z[:3], z[3:6], z[6]
        axis = (e - a) / np.linalg.norm(e - a)
        x = np.cross(axis, [1, 0, 0] if abs(axis[0]) < .9 else [0, 1, 0])
        x /= np.linalg.norm(x)
        y, angle, rings = np.cross(axis, x), np.linspace(0, 2 * np.pi, 33)[:-1], []
        for t in np.linspace(-np.pi / 2, 0, 9):
            rings.append(a + axis * np.sin(t) * r + np.cos(t) * r * (np.cos(angle)[:, None] * x + np.sin(angle)[:, None] * y))
        for t in np.linspace(0, np.pi / 2, 9):
            rings.append(e + axis * np.sin(t) * r + np.cos(t) * r * (np.cos(angle)[:, None] * x + np.sin(angle)[:, None] * y))
        n, p = 32, np.concatenate(rings)
        quads = [[i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j] for i in range(len(rings) - 1) for j in range(n)]
        mesh = bpy.data.meshes.new("capsule")
        mesh.from_pydata(((p @ move[:3, :3].T + move[:3, 3]) / 100).tolist(), [], quads)
        mesh.shade_smooth()
        mesh.materials.append(m)
        ob = bpy.data.objects.new("capsule", mesh)
        ob.visible_shadow = False
        bpy.context.scene.collection.objects.link(ob)


def corridor():
    """Two metres and a half wide, a lamp every six metres, most of them off."""
    scene(32, (.02, .025, .035), .35)
    bpy.context.scene.view_settings.exposure = 1.0
    box((-300, -125, -10), (2600, 125, 0), (.10, .095, .09), .45)
    box((-300, -145, 0), (2600, -125, 260), (.34, .33, .31))
    box((-300, 125, 0), (2600, 145, 260), (.34, .33, .31))
    box((-300, -145, 260), (2600, 145, 270), (.4, .4, .4))
    box((2300, -125, 0), (2320, 125, 260), (.22, .20, .18))
    for x, power in ((350, 24), (1290, 34), (2050, 50)):
        area((x, 0, 257), (x + 1, 0, 0), 60, power, (1, .86, .68))
    for x in (800, 1700):
        box((x, -127, 0), (x + 90, -122, 205), (.12, .075, .045), .5)


def turned(degrees, x=0, y=0):
    a = np.radians(degrees)
    m = np.eye(4)
    m[:2, :2] = [[np.cos(a), -np.sin(a)], [np.sin(a), np.cos(a)]]
    m[:2, 3] = x, y
    return m


def main():
    out, weapons, only = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), sys.argv[3:]
    out.mkdir(parents=True, exist_ok=True)
    r = rig.Rig()
    stance = {}  # standing, aiming

    def armed(who, weapon_name="M4A1", move=np.eye(4), **pose):
        now, at = r.pose(weapon=weapon_name, gait=1, **pose)
        person(Model(who), now, move)
        gun(weapon_name, at, weapons, move)

    def standing(who, move):
        # Hands empty, as the game holds them up.
        now, _ = r.pose(aim=0, firmness=0, gait=1)
        person(Model(who), now, move)

    def guard(at, to, lens, **pose):
        def make(path):
            studio()
            armed("Crew", **pose)
            shoot(path, at, to, lens=lens, size=(960, 1080))
        return make

    def eyes(weapon_name, fov=90, **pose):
        def make(path):
            corridor()
            area((-40, 60, 235), (50, 5, 140), 60, 22, (1, .88, .74))
            r.lib.peak_outside(0)
            armed("PlayerArms", weapon_name, **pose)
            r.lib.peak_outside(1)
            lean = np.radians(pose.get("lean", 0))
            shoot(path, (8, 0, 165), (108, 0, 165), fov=fov)
        return make

    def hit(at, to, lens, **pose):
        def make(path):
            studio()
            armed("Crew", **pose)
            capsules(r.zones(gait=1, **pose))
            shoot(path, at, to, lens=lens, size=(960, 1080))
        return make

    def far(fov, size):
        def make(path):
            corridor()
            bpy.context.scene.view_settings.exposure = .2
            armed("Crew", move=turned(180, 1500, 10), **stance)
            shoot(path, (0, 0, 165), (1500, 5, 120 if fov < 40 else 150), fov=fov, size=size)
        return make

    def fallen(which, lens=60):
        def make(path):
            studio()
            now, _ = r.fall(which)
            person(Model("Crew"), now)
            hips, up = now[1][:3, 3], now[1][:3, 2]
            feet = np.array([-up[0], -up[1], 0]) / np.hypot(*up[:2])
            shoot(path, hips + feet * 130 + [0, 0, 170], hips, lens=lens, size=(1080, 960))
        return make

    def guests(path):
        studio()
        standing("GuestMan", turned(-8, 0, 45))
        standing("GuestWoman", turned(10, 0, -55))
        shoot(path, (420, 0, 140), (0, -5, 95), lens=52, size=(1280, 1080))

    def faces(path):
        studio()
        standing("GuestMan", turned(-8, 0, 32))
        standing("GuestWoman", turned(10, 0, -32))
        shoot(path, (170, 0, 166), (0, 0, 158), lens=52)

    def close(weapon_name):
        def make(path):
            studio()
            now, at = r.pose(weapon=weapon_name, aim=0, gait=1)
            person(Model("PlayerArms"), now)
            gun(weapon_name, at, weapons)
            c = at[:3, 3]
            shoot(path, c + [-14, 34, 20], c + [9, 2, -4], lens=40, size=(1280, 720))
        return make

    todo = {
        "guard_front": guard((400, 40, 125), (0, 0, 92), 60, **stance), "guard_side": guard((30, -400, 125), (25, 0, 92), 60, **stance),
        "guard_back": guard((-330, 230, 140), (0, 0, 92), 60, aim=0), "guard_stance": guard((300, 200, 150), (10, 0, 98), 60, **stance),
        "guard_boots": guard((150, 90, 50), (0, 0, 22), 60, **stance), "guard_close": guard((120, 45, 160), (4, 0, 150), 60, **stance), "guard_low_ready": guard((330, -170, 130), (0, 0, 92), 60, aim=0),
        "guard_corridor_15m": far(75, (1280, 720)), "guard_corridor_15m_zoomed": far(13, (1280, 720)),
        "hands_m4_hip": eyes("M4A1", aim=0, view=1), "hands_m4_aimed": eyes("M4A1", 65, aim=1, view=0), "hands_pistol": eyes("Glock17", 65, aim=.75), "hands_shotgun": eyes("M870", aim=0), "hands_close": close("M4A1"), "hands_close_shotgun": close("M870"),
        "capsules_lean_32": hit((420, 0, 110), (0, 0, 88), 58, lean=32), "capsules_lean_16": hit((420, 0, 110), (0, 0, 88), 58, lean=16), "capsules_upright": hit((420, 0, 110), (0, 0, 88), 58),
        "capsules_crouched": hit((300, 260, 110), (0, 0, 65), 55, crouch=1), "capsules_side": hit((0, -420, 110), (15, 0, 88), 58), "guests": guests,
        "fallen_2": fallen(2, 30), "fallen_3": fallen(3, 30), "fallen_4": fallen(4, 30), "fallen_2_close": fallen(2), "fallen_4_close": fallen(4), "fallen_14": fallen(14, 30), **{f"fallen_{k}": fallen(k, 30) for k in (0, 1, 5, 6, 7, 8, 9)}, "guests_close": faces}
    for name, make in todo.items():
        if not only or name in only:
            make(out / f"{name}.png")


if __name__ == "__main__":
    main()
