"""Carries the detail of a dense mesh into the texture of a light one. Cycles on the processor, one picture at a time."""
import bpy
import numpy as np

from garment import select_only


def prepare(samples):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples, scene.cycles.use_denoising = samples, False
    scene.render.bake.margin = 0
    scene.render.bake.use_clear = True
    if scene.world is None:
        scene.world = bpy.data.worlds.new("bake")


def target(ob, size):
    image = bpy.data.images.new("bake", *((size, size) if np.isscalar(size) else size), float_buffer=True)
    image.colorspace_settings.name = "Non-Color"
    material = bpy.data.materials.new("bake")
    material.use_nodes = True
    node = material.node_tree.nodes.new("ShaderNodeTexImage")
    node.image = image
    material.node_tree.nodes.active = node
    ob.data.materials.clear()
    ob.data.materials.append(material)
    for p in ob.data.polygons:
        p.material_index = 0
    return image


def read(image):
    a = np.empty(len(image.pixels), np.float32)
    image.pixels.foreach_get(a)
    width, height = image.size
    bpy.data.images.remove(image)
    return a.reshape(height, width, 4)[::-1, :, :3].copy()


def bake(kind, low, high=None, size=1024, samples=1, out=.6, reach=1.6, distance=None):
    """kind: NORMAL, AO or EMIT. out and reach in cm: how far above the light mesh to start and how far down to look."""
    prepare(samples)
    image = target(low, size)
    if distance:
        bpy.context.scene.world.light_settings.distance = distance / 100
    select_only(*([high, low] if high else [low]))
    settings = dict(type=kind, use_selected_to_active=bool(high), margin=0, use_clear=True)
    if high:
        settings.update(cage_extrusion=out / 100, max_ray_distance=reach / 100)
    if kind == "NORMAL":
        settings["normal_space"] = "TANGENT"
    bpy.ops.object.bake(**settings)
    return read(image)


def emit(ob, colours):
    """One plain glowing material for each slot, to find out in the texture which part a texel shows."""
    for i, c in enumerate(colours):
        m = bpy.data.materials.new("id")
        m.use_nodes = True
        nodes = m.node_tree.nodes
        nodes.clear()
        e, o = nodes.new("ShaderNodeEmission"), nodes.new("ShaderNodeOutputMaterial")
        e.inputs[0].default_value = (*c, 1)
        m.node_tree.links.new(e.outputs[0], o.inputs[0])
        if i < len(ob.data.materials):
            ob.data.materials[i] = m
        else:
            ob.data.materials.append(m)


def edges(ob):
    """A glowing material that shows how much the surface bulges: above .5 on edges, below in corners."""
    m = bpy.data.materials.new("edges")
    m.use_nodes = True
    nodes = m.node_tree.nodes
    nodes.clear()
    geometry, e, o = nodes.new("ShaderNodeNewGeometry"), nodes.new("ShaderNodeEmission"), nodes.new("ShaderNodeOutputMaterial")
    m.node_tree.links.new(geometry.outputs["Pointiness"], e.inputs[0])
    m.node_tree.links.new(e.outputs[0], o.inputs[0])
    slots = np.zeros(len(ob.data.polygons), np.int32)
    ob.data.materials.clear()
    ob.data.materials.append(m)
    ob.data.polygons.foreach_set("material_index", slots)
