"""A stretch of street from the manifests, to look at the ground and at what others put on it:

    python Tools/assets/street/ground_stage.py eye|kerb|down|day picture.jpg [samples]

    import ground_stage as stage
    stage.street()                         # 24 m: road, kerb with a basin, two rows of flags, manholes
    stage.put("Street/Hydrant", (300, -30, 10), yaw=20)
    stage.night(); st.shoot("out.jpg", *stage.VIEWS["eye"], fov=80)

As in CityLayout.h the pavement's box ends at z 10 and the road at z -2. Here x runs along the kerb, y 0 is the kerb line, the road lies at
y > 0 and the house front at y -250.
"""
import json
import math
import sys

import street_lib as st  # first: it brings Blender

import bpy
import mathutils
import numpy as np

PAVED, ROAD, DEEP = 10.0, -2.0, 250.0
# Name: eye, look.
VIEWS = {"eye": ((-560, -95, 165), (500, 70, -10)), "kerb": ((-60, 215, 95), (62, 5, 2)), "down": ((-150, -125, 175), (30, -100, 10)), "road": ((-420, 330, 160), (420, 260, -40)),
         "day": ((-560, -95, 165), (500, 70, -10)), "stones": ((-190, 95, 60), (-60, 0, 5)), "holes": ((-390, 300, 150), (60, 235, -20)),
         "square": ((-420, 200, 140), (-215, 182, -2)), "works": ((420, 260, 160), (900, 330, 60)), "lids": ((190, -170, 150), (330, -30, 5))}
_known, _shapes = {}, {}


def entry(name):
    if not _known:
        for m in sorted(st.MANIFESTS.glob("*.json")):
            _known.update({e["id"]: e for e in json.loads(m.read_text(encoding="utf-8"))})
    return _known[name]


def material(name):
    """A surface of the manifest as a material with its tint; the wear and the dirt are the game's."""
    e = entry(name)
    look = {**e["materials"]["surface"], "tint": e["look"].get("Tint", [1, 1, 1]), "roughness": 1.0}
    return tinted(st._look({"id": name, "materials": {"surface": look}, "files": e["files"]}, "surface"))


def tinted(m):
    """Lets the colour of the object into the material, as the game's data for each instance does."""
    if m.get("tinted") or not m.use_nodes:
        return m
    t, b = m.node_tree, m.node_tree.nodes["Principled BSDF"]
    info, mix = t.nodes.new("ShaderNodeObjectInfo"), t.nodes.new("ShaderNodeMix")
    mix.data_type, mix.blend_type, mix.inputs[0].default_value = "RGBA", "MULTIPLY", 1.0
    into = b.inputs["Base Color"]
    if into.links:
        t.links.new(into.links[0].from_socket, mix.inputs[6])
    else:
        mix.inputs[6].default_value = into.default_value
    t.links.new(info.outputs["Color"], mix.inputs[7])
    t.links.new(mix.outputs[2], into)
    m["tinted"] = True
    return m


def shapes(name):
    """The meshes of a model with the manifest's materials, imported once. "Street/X" is all of it, "Street/X:Lamps" one of its parts,
    "Street/X:" what the game shows without the parts."""
    name, colon, part = name.partition(":")
    if name not in _shapes:
        e, old = entry(name), set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=str(st.BUILT / e["main"]))
        new = [o for o in bpy.data.objects if o not in old]
        bpy.context.view_layer.update()
        _shapes[name] = []
        for o in new:
            if o.type == "MESH":
                for s in o.material_slots:
                    s.material = tinted(st._look(e, s.material.name.split(".")[0]))
                node = o.name.split(".")[0]
                _shapes[name].append((o.data, o.matrix_world.copy(), node if node in e.get("parts", {}) else ""))
        for o in new:
            bpy.data.objects.remove(o)
    return [(data, own) for data, own, node in _shapes[name] if not colon or node == part]


def put(name, at, yaw=0.0, tilt=(0.0, 0.0), tint=1.0, scale=1.0):
    """`at` in cm, `yaw` in degrees as in the game, `tilt` in degrees about x and y."""
    tint = (tint,) * 3 if isinstance(tint, (int, float)) else tint
    turn = mathutils.Matrix.Translation(st.lib.place(at)) @ mathutils.Euler((math.radians(tilt[0]), math.radians(tilt[1]), -math.radians(yaw))).to_matrix().to_4x4() @ mathutils.Matrix.Scale(scale, 4)
    for data, own in shapes(name):
        o = bpy.data.objects.new(name, data)
        o.matrix_world = turn @ own
        o.color = (*tint, 1)
        bpy.context.scene.collection.objects.link(o)


def box(lo, hi, name, edge=None):
    """One of the layout's boxes with a repeating surface, or a sheet with a ragged outline if `edge` gives its points."""
    m, tile = material(name), entry(name)["tile_cm"]
    points = [(x, y, z) for z in (lo[2], hi[2]) for x, y in ((lo[0], lo[1]), (hi[0], lo[1]), (hi[0], hi[1]), (lo[0], hi[1]))]
    faces = [(4, 7, 6, 5), (3, 2, 6, 7), (1, 2, 6, 5), (0, 3, 7, 4), (0, 1, 5, 4)]
    if edge is not None:
        points, faces = [(x, y, hi[2]) for x, y in edge], [tuple(range(len(edge)))[::-1]]
    data = bpy.data.meshes.new(name)
    data.from_pydata([tuple(st.lib.place(p)) for p in points], [], faces)
    layer = data.uv_layers.new(name="UVMap")
    for f in data.polygons:
        flat = max(range(3), key=lambda a: abs(f.normal[a]))
        for i in f.loop_indices:
            p = points[data.loops[i].vertex_index]
            layer.data[i].uv = ((p[1] if flat == 0 else p[0]) / tile, (p[1] if flat == 2 else p[2]) / tile)
    data.materials.append(m)
    o = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(o)
    return o


def ragged(cx, cy, sx, sy, random, rough=1.2, step=6):
    """The outline of an asphalt patch: cut by a saw, broken a little by wheels."""
    pts = []
    corners = [(cx - sx / 2, cy - sy / 2), (cx + sx / 2, cy - sy / 2), (cx + sx / 2, cy + sy / 2), (cx - sx / 2, cy + sy / 2)]
    for (x0, y0), (x1, y1) in zip(corners, corners[1:] + corners[:1]):
        n = max(int(math.hypot(x1 - x0, y1 - y0) / step), 2)
        drift = np.cumsum(random.normal(0, rough * 0.35, n))
        drift = drift - np.linspace(drift[0], drift[-1], n) + random.normal(0, rough * 0.35, n)
        ux, uy = (x1 - x0) / math.hypot(x1 - x0, y1 - y0), (y1 - y0) / math.hypot(x1 - x0, y1 - y0)
        pts += [(x0 + (x1 - x0) * k / n - uy * d, y0 + (y1 - y0) * k / n + ux * d) for k, d in zip(range(n), drift)]
    return pts


def street(x0=-900, x1=1500, seed=3, wide=950, house=True, things=True):
    """The ground from x0 to x1. Everything that varies comes from one hash, the way the game does it."""
    random = np.random.default_rng(seed)
    box((x0, 0, ROAD - 30), (x1, wide, ROAD), "Surfaces/StreetAsphalt")
    box((x0, -DEEP, ROAD - 30), (x1, 16, PAVED), "Surfaces/StreetPavement")
    whole, broken = ["FlagA", "FlagB", "FlagC", "FlagD", "FlagE", "FlagF"], ["FlagCrackedA", "FlagCrackedB", "FlagCrackedC", "FlagPatched"]
    for i in range(int((x1 - x0) / 125)):
        for row in range(2):
            name = whole[random.integers(6)] if random.random() < 0.76 else broken[random.integers(4)]
            put(f"Street/{name}", (x0 + 62.5 + 125 * i, -62.5 - 125 * row, PAVED), yaw=90 * int(random.integers(4)), tilt=tuple(random.normal(0, 0.28, 2).clip(-0.8, 0.8)),
                tint=float(random.uniform(0.78, 1.1)))
    basin = "Street/CatchBasin" in _known or any(e["id"] == "Street/CatchBasin" for m in st.MANIFESTS.glob("street_ground.json") for e in json.loads(m.read_text(encoding="utf-8")))
    for i in range(int((x1 - x0) / 180)):
        x = x0 + 90 + 180 * i
        name = "KerbRamp" if things and abs(x - 810) < 1 else "CatchBasin" if basin and things and abs(x - 90) < 1 else ("KerbA", "KerbB", "KerbC", "KerbD")[(i * 7 + seed) % 4] if i % 9 != 7 else "KerbSteel"
        put(f"Street/{name}", (x, 0, PAVED), tint=float(random.uniform(0.85, 1.08)))
    if things:
        for cx, cy, sx, sy in ((-330, 420, 260, 170), (420, 190, 330, 120), (1240, 620, 210, 260)):
            box((0, 0, 0), (0, 0, ROAD + 0.25), "Surfaces/StreetAsphaltPatch", ragged(cx, cy, sx, sy, random))
        for name, at, yaw in (("ManholeA", (70, 330, ROAD), 20), ("ManholeB", (560, 420, ROAD), 0), ("ManholeC", (-240, 180, ROAD), 70), ("CoverWater", (300, 110, ROAD), 30), ("CoverGas", (-60, 160, ROAD), 0),
                              ("CoverUtility", (320, -70, PAVED + 1.2), 0), ("CoalCover", (-160, -205, PAVED + 1.2), 25), ("RoadPlate", (1010, 330, ROAD), 4), ("SteamStack", (760, 520, ROAD), 0)):
            try:
                put(f"Street/{name}", at, yaw=yaw)
            except KeyError:
                pass
    if house:
        e = {"id": "house", "materials": {"G": {**{r: f["path"] for r, f in st.surface("red_brick_03").items()}, "tint": [0.6, 0.55, 0.52]}}, "files": list(st.surface("red_brick_03").values())}
        data = bpy.data.meshes.new("House")
        data.from_pydata([tuple(st.lib.place(p)) for p in ((x0, -DEEP, 0), (x1, -DEEP, 0), (x1, -DEEP, 500), (x0, -DEEP, 500))], [], [(0, 1, 2, 3)])
        layer = data.uv_layers.new(name="UVMap")
        for i, uv in enumerate(((0, 0), ((x1 - x0) / 203, 0), ((x1 - x0) / 203, 500 / 203), (0, 500 / 203))):
            layer.data[i].uv = uv
        data.materials.append(st._look(e, "G"))
        bpy.context.scene.collection.objects.link(bpy.data.objects.new("House", data))


def night(at=(880, 40, 560), power=3200):
    """One low warm street lamp beyond, so that every unevenness throws its shadow towards us."""
    st.lamp(at, power, (1.0, 0.70, 0.40), radius=12)
    st.lamp((-1700, 500, 700), power * 0.5, (0.80, 0.88, 1.0), radius=20)


if __name__ == "__main__":
    view, out, samples = sys.argv[1], sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 64
    st.studio("day" if view == "day" else "night")
    street()
    if view != "day":
        night()
    eye, look = VIEWS[view]
    st.shoot(out, eye, look, fov=78 if view in ("eye", "day", "road") else 62, size=(1280, 720), samples=samples, exposure=0.0)
