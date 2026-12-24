"""M_RealSurface: photographed materials on the blocks the city is made of.

The blocks are one cube, instanced and stretched to any size. So the texture can't come from the cube's own coordinates.
It is laid on each face in centimetres along the axes of the block: it keeps its real size, never stretches, tilts with
the leaning tower, and runs on without a break into the next block of the same wall. Every other wall and floor starts
at another place of the texture.

Corners are rounded in the shading, chipped and dirty. EdgeCover.h tells which edges of a block are really open, which
run on into another block, and where another block stands on the face. It arrives as per-instance data:
0 to 2 the edges, 3 to 5 the centre of the block along its own axes. Without them every edge counts as open.

Texture samples: 5, and 2 when r.MaterialQualityLevel is 0. Assets/render/surface.osl is the same thing for Blender, for looking
at the result without Unreal. A change here belongs there too.
"""
import pathlib

import unreal

WEAR_MAP = pathlib.Path(__file__).resolve().parents[2] / "Assets" / "Built" / "Surfaces" / "Wear.png"

# What an entry in surfaces.json may set under "look", with what it means and what it is otherwise.
NUMBERS = {
    "TileCm": 200.0,       # from tile_cm
    "Grain": 0.0,          # 1: the texture's grain runs along its width, 2: along its height. It then follows the longer side of a face
    "EdgeCm": 0.35,        # radius of a rounded edge
    "WearCm": 1.2,         # how far chips reach from an open edge
    "Wear": 0.6,           # how much of the edge is chipped, 0 to 1
    "WearRoughness": 0.9,
    "WearMetallic": 0.0,
    "DirtCm": 9.0,         # how far dirt spreads from a corner that something stands in
    "Dirt": 0.5,
    "Dust": 0.5,           # on what faces upwards
    "Vary": 0.03,          # difference in brightness from block to block
    "Blotches": 0.2,       # difference in brightness within a wall
    "Roughness": 1.0,      # factor on the texture
    "PlainRoughness": 0.8, # used on low, where the texture for it is not read
    "PlainMetallic": 0.0,
    "NormalStrength": 1.0,
}
COLOURS = {"Tint": (1.0, 1.0, 1.0), "WearColor": (0.55, 0.53, 0.5), "DirtColor": (0.09, 0.075, 0.06), "DustColor": (0.36, 0.34, 0.31)}

# Sorts out the block and the face. Afterwards A and B are the two directions along the face and F the one out of it.
FRAME = """
float3 size = float3(length(AxisX), length(AxisY), length(AxisZ));
float3 ux = AxisX / size.x, uy = AxisY / size.y, uz = AxisZ / size.z;
float3 p = Local * size, h = 50.0 * size;
float3 n = float3(dot(Facing, ux), dot(Facing, uy), dot(Facing, uz));
int f = abs(n.z) > 0.6 ? 2 : abs(n.x) > abs(n.y) ? 0 : 1;
float3 P = f == 0 ? p.yzx : f == 1 ? p.xzy : p;
float3 H = f == 0 ? h.yzx : f == 1 ? h.xzy : h;
float3 A = f == 0 ? uy : ux;
float3 B = f == 2 ? uy : uz;
float3 F = f == 0 ? ux * sign(n.x) : f == 1 ? uy * sign(n.y) : uz * sign(n.z);
int fs = (f == 0 ? n.x : f == 1 ? n.y : n.z) > 0.0 ? 1 : 0;
int sa = P.x > 0.0 ? 1 : 0;
int sb = P.y > 0.0 ? 1 : 0;
"""

# Where on the texture: xy for the material, zw for the map of wear.
MAPPING = FRAME + """
float3 o = f == 0 ? Origin.yzx : f == 1 ? Origin.xzy : Origin;
float2 q = P.xy + o.xy;
float plane = floor((P.z + o.z) / 8.0 + 0.37) + 57.0 * f + 131.0 * fs;
float2 start = frac(sin(float2(plane * 12.9898 + 1.7, plane * 78.233 + 0.3)) * 43758.5453);
if (f != 2) q.y = -q.y;
bool turned = Grain > 0.5 && (H.y > H.x) == (Grain < 1.5);
return float4((turned ? q.yx : q) / TileCm + start, q / 97.0 + start.yx);
"""

# x: distance to the nearest open edge, y: to the nearest corner with something standing in it, both in centimetres,
# z: 1 where that corner is the foot of a wall.
EDGES = FRAME + """
int open = (int)round(Edges.x);
int ea = f == 0 ? 8 + fs + 2 * sa : f == 1 ? 8 + sa + 2 * fs : 4 + sa + 2 * fs;
int eb = f == 0 ? 4 + fs + 2 * sb : f == 1 ? fs + 2 * sb : sb + 2 * fs;
int side = f * 2 + fs;
int corners = (int)round(side < 3 ? Edges.y : Edges.z);
int first = (side < 3 ? side : side - 3) * 4;
float2 d = max(H.xy - abs(P.xy), 0.0);
float edge = min((open >> ea) & 1 ? d.x : 1000.0, (open >> eb) & 1 ? d.y : 1000.0);
float ca = (corners >> (first + sa)) & 1 ? d.x : 1000.0;
float cb = (corners >> (first + 2 + sb)) & 1 ? d.y : 1000.0;
return float3(edge, min(ca, cb), f != 2 && sb == 0 && cb <= ca ? 1.0 : 0.0);
"""

NORMAL = FRAME + """
int open = (int)round(Edges.x);
int ea = f == 0 ? 8 + fs + 2 * sa : f == 1 ? 8 + sa + 2 * fs : 4 + sa + 2 * fs;
int eb = f == 0 ? 4 + fs + 2 * sb : f == 1 ? fs + 2 * sb : sb + 2 * fs;
float2 d = max(H.xy - abs(P.xy), 0.0);
float radius = min(EdgeCm, 0.4 * min(H.x, H.y));
float2 round2 = saturate(1.0 - d / max(radius, 0.01));
round2 *= round2 * float2((open >> ea) & 1, (open >> eb) & 1) * saturate(2.0 * radius / max(Pixel, 0.001) - 0.5);
bool turned = Grain > 0.5 && (H.y > H.x) == (Grain < 1.5);
float3 down = f == 2 ? B : -B;
float3 along = turned ? down : A, across = turned ? A : down;
float2 bump = Texel.xy * NormalStrength;
return normalize(F * max(Texel.z, 0.2) + along * bump.x + across * bump.y + A * (sa ? round2.x : -round2.x) + B * (sb ? round2.y : -round2.y));
"""

# rgb the colour, a how much of the metal, or whatever is under the paint, shows.
COLOUR = """
// Chips come in groups with long clean stretches between them, or they look like a printed border.
float bite = WearCm * saturate(WearNear.g * 4.0 - 2.6 + Wear) * saturate(WearNear.r * 4.0 - 2.4 + Wear);
float chip = saturate((bite - Edge.x) / max(0.4, Pixel)) * saturate(bite * 4.0) * saturate(Wear * 5.0) * 0.6;
float rub = Wear * 0.35 * saturate(1.0 - Edge.x / max(WearCm * 0.6, 0.01)) * saturate(1.5 - Pixel);
float worn = saturate(max(chip, rub));
float reach = DirtCm * (0.35 + 1.3 * WearNear.r) * (0.6 + 0.8 * Edge.z);
float dirt = Dirt * exp(-Edge.y / max(reach, 0.1)) * (0.55 + 0.45 * Edge.z);
float streak = Dirt * 0.35 * saturate(WearFar.b * 2.0 - 1.0) * saturate(1.0 - abs(Facing.z) * 2.0);
float dust = Facing.z > 0.7 ? Dust * saturate(WearFar.r * 1.6 - 0.35) * (0.8 + 0.4 * WearNear.g) : 0.0;
float share = floor(Share * 64.0) / 64.0;
float3 c = Texel * Tint * (1.0 + Vary * (2.0 * share - 1.0)) * (1.0 + Blotches * (WearFar.r - 0.5) * 2.0);
c = lerp(c, WearColor * (0.75 + 0.5 * WearNear.r), worn);
c = lerp(c, c * 0.35 + DirtColor * 0.5, saturate(dirt + streak));
return float4(lerp(c, DustColor, dust), worn);
"""

# Shading: occlusion, roughness, metallic.
SHADE = """
float dirt = Dirt * exp(-Edge.y / max(DirtCm, 0.1));
float dust = Facing.z > 0.7 ? Dust * saturate(WearFar.r * 1.6 - 0.35) : 0.0;
float rough = lerp(saturate(Orm.g * Roughness + 0.12 * (WearFar.g - 0.5)), WearRoughness, Look.a);
rough = lerp(rough, 0.95, saturate(dirt * 0.7 + dust));
return float3(Orm.r * (1.0 - 0.45 * saturate(exp(-Edge.y / 3.0))), rough, lerp(Orm.b, WearMetallic, Look.a) * (1.0 - saturate(dirt + dust)));
"""


def build(graph):
    e = unreal
    graph.material.set_editor_property("tangent_space_normal", False)
    numbers = {name: graph.scalar(name, value) for name, value in NUMBERS.items()}
    colours = {name: graph.mask(graph.vector(name, (*value, 1.0)), "rgb") for name, value in COLOURS.items()}

    axes = {}
    for index, name in enumerate(("AxisX", "AxisY", "AxisZ")):
        turn = graph.node(e.MaterialExpressionTransform, transform_source_type=e.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE,
                          transform_type=e.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        axes[name] = graph.link(graph.constant(*[1.0 if axis == index else 0.0 for axis in range(3)]), turn)

    def instance_data(first, defaults):
        """Three numbers of the instance. Only the vertex shader can read them, so they are handed on from there."""
        joined = None
        for index, default in enumerate(defaults):
            value = graph.node(e.MaterialExpressionPerInstanceCustomData, data_index=first + index, const_default_value=default)
            if joined is None:
                joined = value
            else:
                pair = graph.node(e.MaterialExpressionAppendVector)
                graph.link(joined, pair, "A")
                joined = graph.link(value, pair, "B")
        return graph.link(joined, graph.node(e.MaterialExpressionVertexInterpolator))

    edges, origin = instance_data(0, (4095.0, 0.0, 0.0)), instance_data(3, (0.0, 0.0, 0.0))
    frame = dict(Local=graph.node(e.MaterialExpressionLocalPosition, local_origin=e.LocalPositionOrigin.INSTANCE),
                 Facing=graph.node(e.MaterialExpressionVertexNormalWS), **axes)
    # The width of a pixel on the surface at 720p. What is finer than that has to fade out, or it flickers.
    pixel = graph.link(graph.node(e.MaterialExpressionPixelDepth), graph.node(e.MaterialExpressionMultiply, const_b=0.002), "A")

    mapping = graph.code(MAPPING, "FLOAT4", **frame, Origin=origin, TileCm=numbers["TileCm"], Grain=numbers["Grain"])
    uv, near = graph.mask(mapping, "rg"), graph.mask(mapping, "ba")
    far = graph.link(near, graph.node(e.MaterialExpressionMultiply, const_b=0.23), "A")
    colour, normal, orm = (graph.texture(name, role, uv) for name, role in (("ColorMap", "color"), ("NormalMap", "normal"), ("OrmMap", "orm")))
    middle = graph.constant(0.5, 0.5, 0.5)
    wear_near = graph.cheap((graph.texture("WearMap", "mask", near), "RGB"), middle)
    wear_far = graph.cheap((graph.texture("WearMap", "mask", far), "RGB"), middle)
    plain = graph.code("return float3(1.0, Rough, Metal);", "FLOAT3", Rough=numbers["PlainRoughness"], Metal=numbers["PlainMetallic"])
    shine = graph.cheap((orm, "RGB"), plain)

    edge = graph.code(EDGES, "FLOAT3", **frame, Edges=edges)
    pick = lambda *names: {name: numbers[name] for name in names}  # noqa: E731
    look = graph.code(COLOUR, "FLOAT4", Texel=(colour, "RGB"), WearNear=wear_near, WearFar=wear_far, Edge=edge, Facing=frame["Facing"], Pixel=pixel,
                      Share=graph.node(e.MaterialExpressionPerInstanceRandom), **colours, **pick("Wear", "WearCm", "Dirt", "DirtCm", "Dust", "Vary", "Blotches"))
    shade = graph.code(SHADE, "FLOAT3", Orm=shine, WearFar=wear_far, Edge=edge, Facing=frame["Facing"], Look=look,
                       **pick("Dirt", "DirtCm", "Dust", "Roughness", "WearRoughness", "WearMetallic"))
    bent = graph.code(NORMAL, "FLOAT3", **frame, Edges=edges, Texel=(normal, "RGB"), Pixel=pixel, **pick("EdgeCm", "Grain", "NormalStrength"))
    graph.out(graph.mask(look, "rgb"), "MP_BASE_COLOR")
    graph.out(graph.mask(shade, "r"), "MP_AMBIENT_OCCLUSION")
    graph.out(graph.mask(shade, "g"), "MP_ROUGHNESS")
    graph.out(graph.mask(shade, "b"), "MP_METALLIC")
    graph.out(bent, "MP_NORMAL")


def parameters(entry):
    """The numbers and colours of one surface."""
    look = {**entry.get("look", {}), "TileCm": entry["tile_cm"]}
    unknown = set(look) - set(NUMBERS) - set(COLOURS)
    if unknown:
        raise ValueError(f"look has unknown fields {sorted(unknown)}")
    return ({name: look.get(name, value) for name, value in NUMBERS.items()}, {name: look.get(name, value) for name, value in COLOURS.items()})
