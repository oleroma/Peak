"""Pictures of house fronts: what the game's own materials will look like, a stretch of pavement and road, and light by day,
at dusk and at night. Only for looking, nothing here ends up in a model.

    import fronts_look as look
    look.scene("night"); look.pavement()
    street.show("Street/FrontTenementBay", at=(0, 0, 406.4))
    street.shoot("a.jpg", (0, 700, 165), (0, 0, 400), fov=80)
"""
import math
import pathlib
import sys

sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent)]
import street_lib as street

import bpy

lib = street.lib
LIT = 0.35  # share of windows with a light on in the pictures


def _node_math(t, op, a, b=None, clamp=False):
    n = t.nodes.new("ShaderNodeMath")
    n.operation, n.use_clamp = op, clamp
    for i, x in enumerate((a, b)):
        if x is None:
            continue
        if isinstance(x, (int, float)):
            n.inputs[i].default_value = x
        else:
            t.links.new(x, n.inputs[i])
    return n.outputs[0]


def _ramp(t, x, lo, hi, a=0.0, b=1.0):
    n = t.nodes.new("ShaderNodeMapRange")
    n.clamp = True
    t.links.new(x, n.inputs[0])
    for i, v in enumerate((lo, hi, a, b)):
        n.inputs[i + 1].default_value = v
    return n.outputs[0]


def room(material):
    """A stand-in for the game's window with a room behind it: some lit, with curtains or a blind, others dark."""
    m = material
    m.use_nodes = True
    t = m.node_tree
    t.nodes.clear()
    new, link = t.nodes.new, t.links.new
    mul = lambda a, b: _node_math(t, "MULTIPLY", a, b)
    add = lambda a, b: _node_math(t, "ADD", a, b)
    luck = new("ShaderNodeObjectInfo").outputs["Random"]

    def dice(k):  # further random numbers of the same window
        return _node_math(t, "FRACT", mul(luck, k))

    uv = new("ShaderNodeUVMap")
    uv.uv_map = "UVMap"
    split = new("ShaderNodeSeparateXYZ")
    link(uv.outputs[0], split.inputs[0])
    u, v = split.outputs[0], split.outputs[1]
    lit = _node_math(t, "LESS_THAN", dice(17.31), LIT)
    # Curtains hang at both sides, a blind comes from the top.
    side = _node_math(t, "ABSOLUTE", _node_math(t, "SUBTRACT", u, 0.5))
    drawn = _node_math(t, "GREATER_THAN", side, _ramp(t, dice(31.7), 0, 1, 0.02, 0.62))
    blind = _node_math(t, "GREATER_THAN", v, _ramp(t, dice(57.3), 0, 1, 0.12, 1.9))
    wave = new("ShaderNodeTexWave")
    wave.inputs["Scale"].default_value, wave.inputs["Distortion"].default_value = 2.6, 2.2
    wave.inputs["Detail Scale"].default_value = 0.6
    scaled = new("ShaderNodeMapping")
    scaled.inputs["Scale"].default_value = (1.0, 0.06, 1.0)
    link(uv.outputs[0], scaled.inputs[0])
    link(scaled.outputs[0], wave.inputs[0])
    folds = _ramp(t, wave.outputs[1], 0, 1, 0.45, 1.0)
    slats = _ramp(t, _node_math(t, "FRACT", mul(v, 34.0)), 0.0, 0.35, 0.55, 1.0)
    cover = _node_math(t, "MAXIMUM", drawn, blind)
    shade = new("ShaderNodeMix")
    shade.data_type = "FLOAT"
    link(blind, shade.inputs[0]); link(folds, shade.inputs[2]); link(slats, shade.inputs[3])
    tissue = shade.outputs[0]
    # The room itself: brighter near its ceiling lamp, darker below.
    fall = _ramp(t, v, 0.0, 1.0, 0.25, 1.0)
    deep = new("ShaderNodeTexNoise")
    deep.inputs["Scale"].default_value, deep.inputs["Detail"].default_value = 5.0, 2.0
    link(uv.outputs[0], deep.inputs[0])
    inside = mul(fall, _ramp(t, deep.outputs[0], 0.35, 0.65, 0.25, 1.0))
    bright = new("ShaderNodeMix")
    bright.data_type = "FLOAT"
    link(cover, bright.inputs[0]); link(inside, bright.inputs[2]); link(mul(tissue, 0.8), bright.inputs[3])
    glow = mul(mul(bright.outputs[0], lit), _ramp(t, dice(91.1), 0, 1, 0.5, 2.6))
    warm = new("ShaderNodeMix")
    warm.data_type = "RGBA"
    link(dice(7.7), warm.inputs[0])
    warm.inputs[6].default_value, warm.inputs[7].default_value = (1.0, 0.50, 0.19, 1), (1.0, 0.78, 0.50, 1)
    b, out = new("ShaderNodeBsdfPrincipled"), new("ShaderNodeOutputMaterial")
    grey = new("ShaderNodeCombineColor")
    cloth = mul(mul(cover, tissue), 0.22)
    for i in range(3):
        link(add(cloth, 0.008), grey.inputs[i])
    link(grey.outputs[0], b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 0.03
    b.inputs["Specular IOR Level"].default_value = 0.6
    # Old panes are never quite flat: each reflects the sky a little differently.
    bump, ripple = new("ShaderNodeBump"), new("ShaderNodeTexNoise")
    ripple.inputs["Scale"].default_value = 1.3
    where = new("ShaderNodeTexCoord")
    link(where.outputs["Object"], ripple.inputs[0])
    bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = 0.25, 0.01
    link(ripple.outputs[0], bump.inputs["Height"])
    link(bump.outputs[0], b.inputs["Normal"])
    link(warm.outputs[2], b.inputs["Emission Color"])
    link(glow, b.inputs["Emission Strength"])
    link(b.outputs[0], out.inputs[0])
    return m


def glass(m):
    """A clear pane: mirrors at a flat angle, lets one look through otherwise."""
    m.use_nodes = True
    t = m.node_tree
    t.nodes.clear()
    new, link = t.nodes.new, t.links.new
    mirror, clear, mix, fresnel, out = (new(k) for k in ("ShaderNodeBsdfGlossy", "ShaderNodeBsdfTransparent", "ShaderNodeMixShader", "ShaderNodeFresnel", "ShaderNodeOutputMaterial"))
    mirror.inputs["Roughness"].default_value = 0.02
    clear.inputs[0].default_value = (0.88, 0.92, 0.90, 1)
    fresnel.inputs[0].default_value = 1.5
    link(fresnel.outputs[0], mix.inputs[0]); link(clear.outputs[0], mix.inputs[1]); link(mirror.outputs[0], mix.inputs[2])
    link(mix.outputs[0], out.inputs[0])
    return m


_plain_look = street._look


def _look(entry, slot):
    """street_lib's look, plus rooms, panes, pictures that shine and tints that differ from place to place."""
    key = f"{entry['id']}:{slot}"
    if key in bpy.data.materials:
        return bpy.data.materials[key]
    given = entry.get("materials", {}).get(slot)
    if given is None and slot in ("Room", "Glass"):
        return {"Room": room, "Glass": glass}[slot](bpy.data.materials.new(key))
    m = _plain_look(entry, slot)
    if not given:
        return m
    t, b = m.node_tree, m.node_tree.nodes["Principled BSDF"]
    if "emissive" in given:
        files = {f["path"]: f for f in entry["files"]}
        i, mix = t.nodes.new("ShaderNodeTexImage"), t.nodes.new("ShaderNodeMix")
        i.image = bpy.data.images.load(str(street.on_disk(files[given["emissive"]])), check_existing=True)
        mix.data_type, mix.blend_type, mix.inputs[0].default_value = "RGBA", "MULTIPLY", 1.0
        t.links.new(i.outputs[0], mix.inputs[6])
        mix.inputs[7].default_value = (*given.get("glow", (1, 1, 1)), 1)
        t.links.new(mix.outputs[2], b.inputs["Emission Color"])
        b.inputs["Emission Strength"].default_value = 1.0
    if given.get("tinted"):
        info, mix = t.nodes.new("ShaderNodeObjectInfo"), t.nodes.new("ShaderNodeMix")
        mix.data_type, mix.blend_type, mix.inputs[0].default_value = "RGBA", "MULTIPLY", 1.0
        socket = b.inputs["Base Color"]
        if socket.links:
            t.links.new(socket.links[0].from_socket, mix.inputs[6])
        else:
            mix.inputs[6].default_value = socket.default_value
        t.links.new(info.outputs["Color"], mix.inputs[7])
        t.links.new(mix.outputs[2], socket)
    return m


street._look = _look


def scene(light="night", threads=None):
    """Empty, with the light of a time of day. At night add lamps with street.lamp or street_lamps."""
    s = street.studio("day" if light == "day" else "night", threads)
    back = s.world.node_tree.nodes["Background"]
    if light == "dusk":
        back.inputs[0].default_value, back.inputs[1].default_value = (0.30, 0.40, 0.62, 1), 0.55
    elif light == "night":
        back.inputs[0].default_value, back.inputs[1].default_value = (0.16, 0.20, 0.30, 1), 0.10
    s.cycles.sample_clamp_indirect = 4.0
    s.cycles.caustics_reflective = s.cycles.caustics_refractive = False
    return s


def pavement(half=3000, road=True):
    """The pavement in front of the wall, a kerb and the road, as high as in the game."""
    def slab(material, tile, x0, x1, y0, y1, z):
        entry = {"id": f"ground {material}", "files": list(street.surface(material).values()),
                 "materials": {"G": {**{r: f["path"] for r, f in street.surface(material).items()}, "roughness": 1.0}}}
        mesh = bpy.data.meshes.new("Slab")
        mesh.from_pydata([tuple(lib.place((x, y, z))) for x, y in ((x0, y0), (x0, y1), (x1, y1), (x1, y0))], [], [(0, 1, 2, 3)])
        uv = mesh.uv_layers.new(name="UVMap")
        for i, (x, y) in enumerate(((x0, y0), (x0, y1), (x1, y1), (x1, y0))):
            uv.data[i].uv = (x / tile, y / tile)
        mesh.materials.append(_plain_look(entry, "G"))
        o = bpy.data.objects.new("Slab", mesh)
        bpy.context.scene.collection.objects.link(o)
        return o
    slab("concrete_pavement", 300, -half, half, -400, 235, 0)
    if road:
        slab("concrete_pavement", 300, -half, half, 235, 250, 0.4)
        for z, y0, y1 in ((-12, 250, 4200),):
            slab("asphalt_02", 400, -half, half, y0, y1, z)
        mesh = bpy.data.meshes.new("Kerb")
        mesh.from_pydata([tuple(lib.place(p)) for p in ((-half, 250, -12), (half, 250, -12), (half, 250, 0.4), (-half, 250, 0.4))], [], [(0, 1, 2, 3)])
        m = bpy.data.materials.new("Kerb")
        m.use_nodes = True
        m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.22, 0.21, 0.20, 1)
        mesh.materials.append(m)
        bpy.context.scene.collection.objects.link(bpy.data.objects.new("Kerb", mesh))


def backing(width, height, z=0, y=-26, x=0):
    """A dark box behind a front, as the game has one."""
    bpy.ops.mesh.primitive_cube_add(size=1)
    o = bpy.context.object
    o.location, o.scale = lib.place((x, y - 100, z + height / 2)), (width / 100, 2.0, height / 100)
    m = bpy.data.materials.get("Backing") or bpy.data.materials.new("Backing")
    m.use_nodes = True
    m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.03, 0.03, 0.03, 1)
    o.data.materials.append(m)
    return o


def street_lamps(xs, y=215, z=720, power=900, colour=(1.0, 0.74, 0.46)):
    """Lamps over the kerb, as in the game's street."""
    for x in xs:
        street.lamp((x, y + 60, z), power, colour, radius=16)


def entries(package):
    """The manifest of a package: name to entry."""
    import json
    return {e["id"].split("/")[1]: e for e in json.loads((street.MANIFESTS / f"street_{package}.json").read_text(encoding="utf-8"))}
