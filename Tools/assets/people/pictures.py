"""Renders the finished people in the poses of the game: python pictures.py OUT [names]. Reads what build_people.py wrote."""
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
    if (folder / f"T_{name}_Mask.jpg").exists():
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
    box((-600, -600, -10), (600, 600, 0), (.16, .16, .165))
    area((260, 220, 330), (0, 0, 110), 160, 95, (1, .95, .88))
    area((150, -320, 230), (0, 0, 110), 200, 45, (.8, .9, 1))
    area((-300, 60, 290), (0, 0, 120), 120, 70)
