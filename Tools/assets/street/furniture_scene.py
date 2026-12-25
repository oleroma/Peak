"""A stretch of road, kerb and pavement to judge furniture on, by day or by night. Only for pictures, nothing here goes into the game."""
import json

import street_lib as street
from street_lib import bpy, lib


def slab(lo, hi, look, tile):
    """A box of the ground with a repeating picture on its top and front."""
    kit_shape = lib.Shape(1)
    kit_shape.box(lo, hi, "G", bevel=1.2)
    o = kit_shape.parts[""][0] if "" in kit_shape.parts else list(kit_shape.parts.values())[0][0]
    for layer in list(o.data.uv_layers):
        o.data.uv_layers.remove(layer)
    uv = o.data.uv_layers.new(name="UVMap")
    for p in o.data.polygons:
        n = [abs(c) for c in p.normal]
        flat = n.index(max(n))
        a, b = [k for k in range(3) if k != flat]
        for i in p.loop_indices:
            c = o.data.vertices[o.data.loops[i].vertex_index].co * 100
            uv.data[i].uv = (c[a] / tile, c[b] / tile)
    s = street.surface(look)
    entry = {"id": f"slab {look}", "materials": {"G": {**{r: f["path"] for r, f in s.items()}}}, "files": list(s.values())}
    o.data.materials.clear()
    o.data.materials.append(street._look(entry, "G"))
    return o


def stage(light="day", long=3000, deep=400, hole=None):
    """`hole` is (x0, y0, x1, y1) in the pavement, for stairs down."""
    s = street.studio(light)
    street.ground("asphalt_02", 300, z=-12 if not hole else -200, reach=5000)
    if hole:
        slab((-1500, 0.5, -40), (1500, 1500, -12), "asphalt_02", 300)
    x = -long / 2
    while x < long / 2:  # flags of 150 cm with open joints
        for y in range(0, int(deep), 150):
            a, b = [x + 0.5, -y - 150 + 0.5], [x + 149.5, -y - 0.5 - (16 if y == 0 else 0)]
            parts = [(a, b)]
            if hole and a[0] < hole[2] and b[0] > hole[0] and a[1] < hole[3] and b[1] > hole[1]:
                u0, u1, v0, v1 = max(a[0], hole[0]), min(b[0], hole[2]), max(a[1], hole[1]), min(b[1], hole[3])
                parts = [((a[0], a[1]), (u0, b[1])), ((u1, a[1]), (b[0], b[1])), ((u0, a[1]), (u1, v0)), ((u0, v1), (u1, b[1]))]
            for lo, hi in parts:
                if hi[0] - lo[0] > 1 and hi[1] - lo[1] > 1:
                    slab((*lo, -10), (*hi, 1.2), "concrete_pavement", 260)
        slab((x + 0.4, -15.5, -14), (x + 149.6, 0, 1.2), "concrete_floor_02", 200)
        x += 150
    return s


def put(name, at=(0, 0, 0), yaw=0, light="day", frame=None, power=150, scale=(1, 1, 1), tint=None):
    """Shows a model; what is a screen there shines here too, and a lens of a lamp gives light by night."""
    entry = next(e for m in sorted(street.MANIFESTS.glob("street_*.json")) for e in json.loads(m.read_text(encoding="utf-8")) if e["id"] == name)
    o = street.show(entry, at, yaw, scale, tint, frame)
    for slot, look in entry["materials"].items():
        m = bpy.data.materials.get(f"{name}:{slot}")
        if m and "emissive" in look and not m.get("shines"):
            t = m.node_tree
            n = t.nodes.new("ShaderNodeTexImage")
            n.image = bpy.data.images.load(str(street.BUILT / look["emissive"]), check_existing=True)
            t.links.new(n.outputs[0], t.nodes["Principled BSDF"].inputs["Emission Color"])
            t.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = look.get("glow", [0])[0]
            m["shines"] = 1
        elif m and "glow" in look and light == "day":
            m.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = 0.12
    if light == "night" and "lens" in entry and entry.get("lit", True) and "Lamp" in entry["materials"]:
        bpy.context.view_layer.update()
        p = o.matrix_world @ lib.place(entry["lens"])
        p = (p.x * 100, -p.y * 100, p.z * 100 - 9)
        street.lamp(p, power, look=(p[0], p[1], 0), angle=150, radius=10)
    return o
