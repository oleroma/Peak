"""Cloth: a garment is cut out of the skin, made a little too large, and left to fall and crease on the body in the pose
that people are mostly seen in, aiming. The creases are then carried back into the bind pose.
"""
import bpy  # before bmesh, which only exists once it is loaded
import bmesh
import numpy as np


def new_object(name, points, faces, uvs=None, face_uvs=None):
    """Points in cm; Blender gets metres, which its cloth expects."""
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata((np.asarray(points) / 100).tolist(), [], [list(map(int, f)) for f in faces])
    if uvs is not None:
        layer = mesh.uv_layers.new(name="UV")
        layer.data.foreach_set("uv", np.asarray(uvs)[np.concatenate([np.ravel(f) for f in face_uvs]).astype(int)].astype(np.float32).ravel())
    mesh.shade_smooth()
    ob = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def points_of(ob, evaluated=False):
    if evaluated:
        ob = ob.evaluated_get(bpy.context.evaluated_depsgraph_get())
        mesh = ob.to_mesh()
    else:
        mesh = ob.data
    out = np.empty(len(mesh.vertices) * 3, np.float32)
    mesh.vertices.foreach_get("co", out)
    return out.reshape(-1, 3).astype(float) * 100


def normals_of(ob):
    out = np.empty(len(ob.data.vertices) * 3, np.float32)
    ob.data.vertices.foreach_get("normal", out)
    return out.reshape(-1, 3).astype(float)


def select_only(*obs):
    bpy.context.view_layer.update()
    for o in bpy.context.view_layer.objects:
        o.select_set(o in obs)
    bpy.context.view_layer.objects.active = obs[-1]


def apply(ob, kind, **settings):
    m = ob.modifiers.new(kind, kind)
    for key, value in settings.items():
        setattr(m, key, value)
    select_only(ob)
    bpy.ops.object.modifier_apply(modifier=m.name)


def store_weights(ob, weights):
    """As attributes, so that they survive subdividing and decimating."""
    for b in np.nonzero(weights.any(0))[0]:
        a = ob.data.attributes.new(f"bone{b}", "FLOAT", "POINT")
        a.data.foreach_set("value", weights[:, b].astype(np.float32))


def read_weights(ob, bones):
    out = np.zeros((len(ob.data.vertices), bones))
    for a in ob.data.attributes:
        if a.name.startswith("bone"):
            v = np.empty(len(out), np.float32)
            a.data.foreach_get("value", v)
            out[:, int(a.name[4:])] = v
    return out / np.maximum(out.sum(1, keepdims=True), 1e-9)


def cut(points, faces, keep):
    """The faces whose corners are all kept, with points numbered anew. Also returns the old numbers."""
    used = [f for f in faces if all(keep[i] for i in f)]
    old = np.unique(np.concatenate([np.ravel(f) for f in used]))
    number = np.full(len(points), -1)
    number[old] = np.arange(len(old))
    return points[old], [number[np.array(f)] for f in used], old


def unwrap(ob, seam, margin=.01):
    """seam(a, b) says for the two ends of an edge whether the cloth is sewn there."""
    p = points_of(ob)
    for e in ob.data.edges:
        e.use_seam = bool(seam(p[e.vertices[0]], p[e.vertices[1]]))
    select_only(ob)
    if not ob.data.uv_layers:
        ob.data.uv_layers.new(name="UV")
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.unwrap(method="ANGLE_BASED", margin=margin)
    bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(margin=margin, rotate=True)
    bpy.ops.object.mode_set(mode="OBJECT")


def fall(ob, rest, body, pins, frames=70, stiff=6.0, bend=.35, mass=.25, gap=.35, shrink=0.0, self_collision=True, pressure=0.0, quality=5):
    """ob lies in the pose, rest is the shape its cloth was cut to. body is a list of (points, faces) in the pose."""
    scene = bpy.context.scene
    colliders = []
    for i, (p, faces) in enumerate(body):
        c = new_object(f"collider{i}", p, faces)
        c.modifiers.new("Collision", "COLLISION")
        c.collision.thickness_outer = gap / 100
        c.collision.thickness_inner = .02
        c.collision.cloth_friction = 12
        colliders.append(c)
    ob.shape_key_add(name="Basis")
    key = ob.shape_key_add(name="Rest")
    key.data.foreach_set("co", (rest / 100).astype(np.float32).ravel())
    key.value = 0
    group = ob.vertex_groups.new(name="pin")
    for w in np.unique(np.round(pins, 2)):
        if w > 0:
            group.add(np.nonzero(np.round(pins, 2) == w)[0].tolist(), float(w), "REPLACE")
    m = ob.modifiers.new("Cloth", "CLOTH")
    s = m.settings
    s.quality, s.mass, s.air_damping = quality, mass, 2.0
    s.tension_stiffness = s.compression_stiffness = stiff
    s.shear_stiffness, s.bending_stiffness = stiff * .5, bend
    s.tension_damping = s.compression_damping = s.shear_damping = 8
    s.vertex_group_mass, s.rest_shape_key, s.shrink_min = "pin", key, shrink
    if pressure:
        s.use_pressure, s.uniform_pressure_force = True, pressure
    m.collision_settings.collision_quality = 2
    m.collision_settings.distance_min = gap / 100
    m.collision_settings.use_self_collision = self_collision
    m.collision_settings.self_distance_min = .003
    m.point_cache.frame_start, m.point_cache.frame_end = 1, frames
    scene.frame_start, scene.frame_end = 1, frames
    for f in range(1, frames + 1):
        scene.frame_set(f)
    out = points_of(ob, True)
    ob.modifiers.remove(m)
    ob.shape_key_clear()
    ob.data.vertices.foreach_set("co", (out / 100).astype(np.float32).ravel())
    ob.data.update()
    for c in colliders:
        bpy.data.objects.remove(c)
    scene.frame_set(1)
    return out
