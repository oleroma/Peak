"""Creates the project's materials the first time the editor opens, and the models that need the editor to be built.

Unreal runs this file on startup. Materials are binary assets, so generating them from here keeps the
repository readable. Each material remembers the version of the recipe it was made from. One of the current
version is left alone, so edit it freely in the editor; raising the version below rebuilds it in place.
The game falls back to a plain engine material when they are missing.
"""
import unreal

FOLDER = "/Game/Peak"
LIB = unreal.MaterialEditingLibrary
PROP = unreal.MaterialProperty
VERSION_TAG = "PeakVersion"


def node(material, kind, x, y, **properties):
    expression = LIB.create_material_expression(material, kind, x, y)
    for name, value in properties.items():
        expression.set_editor_property(name, value)
    return expression


def colour(material, x, y, default):
    return node(material, unreal.MaterialExpressionVectorParameter, x, y,
                parameter_name="Color", default_value=unreal.LinearColor(*default))


def whole_vector(material, x, y, name, default):
    """A parameter with four numbers. The usual output of one has only three."""
    parameter = node(material, unreal.MaterialExpressionVectorParameter, x, y,
                     parameter_name=name, default_value=unreal.LinearColor(*default))
    joined = node(material, unreal.MaterialExpressionAppendVector, x + 160, y)
    LIB.connect_material_expressions(parameter, "", joined, "A")
    if not LIB.connect_material_expressions(parameter, "A", joined, "B"):
        raise RuntimeError(f"{name} has no fourth number")
    return joined


def scalar(material, x, y, name, default):
    return node(material, unreal.MaterialExpressionScalarParameter, x, y,
                parameter_name=name, default_value=default)


def noise(material, x, y, position, footprint, **properties):
    """Unreal's cheapest noise: one lookup per level in a small texture that the engine always has."""
    expression = node(material, unreal.MaterialExpressionNoise, x, y,
                      noise_function=unreal.NoiseFunction.NOISEFUNCTION_GRADIENT_TEX3D, turbulence=False, **properties)
    LIB.connect_material_expressions(position, "", expression, "Position")
    if not LIB.connect_material_expressions(footprint, "", expression, "FilterWidth"):
        unreal.log_warning("Peak: noise is not filtered, so distant walls may flicker")
    return expression


def blend(material, x, y, low, high, amount):
    """Between two colours."""
    ends = [node(material, unreal.MaterialExpressionConstant3Vector, x - 250, y + 90 * index,
                 constant=unreal.LinearColor(*end)) for index, end in enumerate((low, high))]
    mix = node(material, unreal.MaterialExpressionLinearInterpolate, x, y)
    LIB.connect_material_expressions(ends[0], "", mix, "A")
    LIB.connect_material_expressions(ends[1], "", mix, "B")
    LIB.connect_material_expressions(amount, "", mix, "Alpha")
    return mix


def times(material, x, y, a, b=None, **properties):
    product = node(material, unreal.MaterialExpressionMultiply, x, y, **properties)
    LIB.connect_material_expressions(a, "", product, "A")
    if b is not None:
        LIB.connect_material_expressions(b, "", product, "B")
    return product


def custom(material, x, y, code, output, **inputs):
    """A node with shader code. Inputs are named after the arguments, and a missing connection is an error: the game
    then falls back to a simpler material instead of showing a broken one."""
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    expression = node(material, unreal.MaterialExpressionCustom, x, y, code=code, output_type=output, inputs=pins)
    for name, source in inputs.items():
        if not LIB.connect_material_expressions(source, "", expression, name):
            raise RuntimeError(f"{name} could not be connected")
    return expression


def mask(material, x, y, source, **channels):
    channels = {channel: channel in channels for channel in "rgba"}
    expression = node(material, unreal.MaterialExpressionComponentMask, x, y, **channels)
    LIB.connect_material_expressions(source, "", expression, "")
    return expression


def place_for_code(material, x, y, position):
    """The world position as a plain float3. World positions have a type of their own that shader code cannot take;
    the fraction of one is ordinary. It repeats every 5 km, far outside the city."""
    period = 524288.0
    parts = times(material, x, y, position, const_b=1.0 / period)
    centred = node(material, unreal.MaterialExpressionAdd, x + 150, y, const_b=0.5)
    LIB.connect_material_expressions(parts, "", centred, "A")
    fraction = node(material, unreal.MaterialExpressionFrac, x + 300, y)
    LIB.connect_material_expressions(centred, "", fraction, "")
    back = node(material, unreal.MaterialExpressionAdd, x + 450, y, const_b=-0.5)
    LIB.connect_material_expressions(fraction, "", back, "A")
    return times(material, x + 600, y, back, const_b=period)


def fill_light(material, x, y):
    """How much light the room throws back at this person. PeakCharacter.cpp writes it into the mesh; on everything else it is 0."""
    return node(material, unreal.MaterialExpressionScalarParameter, x, y, parameter_name="Fill", default_value=0.0,
                use_custom_primitive_data=True, primitive_data_index=0)


own_space = True  # main() turns it off for a second try when a material fails with it


def place_in(material, x, y, position, space):
    """The world position as seen from the thing it belongs to, as a plain float3."""
    own = node(material, unreal.MaterialExpressionTransformPosition, x, y,
                   transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                   transform_type=getattr(unreal.MaterialPositionTransformSource, f"TRANSFORMPOSSOURCE_{space}"))
    LIB.connect_material_expressions(position, "", own, "")
    return own


def box_inputs(material, x, y, position):
    """Where in its box a point lies, from -50 to 50 along each axis, and those axes in the world, as long as the box is
    scaled. All zero when the engine cannot say, and the patterns then do without edges."""
    if not own_space:
        nothing = node(material, unreal.MaterialExpressionConstant3Vector, x, y, constant=unreal.LinearColor(0.0, 0.0, 0.0, 0.0))
        return {"Inside": nothing, "AxisX": nothing, "AxisY": nothing, "AxisZ": nothing}
    pins = {"Inside": place_in(material, x + 200, y, position, "INSTANCE")}
    for index, name in enumerate(("AxisX", "AxisY", "AxisZ")):
        axis = [0.0, 0.0, 0.0, 0.0]
        axis[index] = 1.0
        turned = node(material, unreal.MaterialExpressionTransform, x + 200, y + 90 * (index + 1),
                      transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE,
                      transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        LIB.connect_material_expressions(node(material, unreal.MaterialExpressionConstant3Vector, x, y + 90 * (index + 1),
                                              constant=unreal.LinearColor(*axis)), "", turned, "")
        pins[name] = turned
    return pins


if unreal.is_editor():  # the running game has no such type
    FLOAT1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
    FLOAT3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
    FLOAT4 = unreal.CustomMaterialOutputType.CMOT_FLOAT4


def between(start, end):
    """Factor and offset that turn start into 0 and end into 1."""
    return 1.0 / (end - start), -start / (end - start)


def ramp(material, x, y, source, factor, offset):
    """source * factor + offset, held between 0 and 1."""
    moved = node(material, unreal.MaterialExpressionAdd, x + 80, y, const_b=offset)
    LIB.connect_material_expressions(times(material, x, y, source, const_b=factor), "", moved, "A")
    held = node(material, unreal.MaterialExpressionSaturate, x + 160, y)
    LIB.connect_material_expressions(moved, "", held, "")
    return held


def ease(material, x, y, source):
    """x * x * (3 - 2 * x): the ramp starts and ends without a kink."""
    rest = node(material, unreal.MaterialExpressionAdd, x + 60, y + 60, const_b=3.0)
    LIB.connect_material_expressions(times(material, x, y + 60, source, const_b=-2.0), "", rest, "A")
    return times(material, x + 120, y, times(material, x + 60, y, source, source), rest)


def build_surface(material):
    """Concrete, plaster, metal and wood: grime, grain and a slightly uneven face, all in world space, so blocks never repeat."""
    position = node(material, unreal.MaterialExpressionWorldPosition, -1900, 100)
    # The width of a pixel in the world at 720p. Noise finer than that fades out instead of flickering.
    footprint = times(material, -1700, 500, node(material, unreal.MaterialExpressionPixelDepth, -1900, 500), const_b=0.002)

    # Grime is stretched downwards, the way rain draws it.
    stretch = node(material, unreal.MaterialExpressionConstant3Vector, -1900, -60, constant=unreal.LinearColor(1.0, 1.0, 0.4, 0.0))
    grime = noise(material, -1400, -60, times(material, -1650, -60, position, stretch), footprint,
                  scale=0.006, levels=3, output_min=0.0, output_max=1.0)
    grain = noise(material, -1400, 160, position, footprint, scale=0.09, levels=2, output_min=0.84, output_max=1.1)

    tint = blend(material, -1000, -100, (0.55, 0.51, 0.46, 0.0), (1.17, 1.16, 1.15, 0.0), grime)
    base = times(material, -600, -160, colour(material, -900, -300, (0.4, 0.4, 0.4, 1.0)), times(material, -800, -60, tint, grain))

    # Puddles in the dirtiest places of whatever lies level: dark, smooth, and full of the fires' light. Around them the
    # ground is damp: a little darker, still rough. It dries out slowly over a step or two. A narrow, dark band looked like an
    # ink line drawn around every puddle.
    upward = mask(material, -1150, 140, node(material, unreal.MaterialExpressionVertexNormalWS, -1300, 140), b=True)
    flat = ramp(material, -900, 140, upward, 12.0, -11.0)
    wetness = scalar(material, -800, 0, "Wet", 0.0)
    level = times(material, -700, 100, flat, wetness)
    damp = times(material, -600, 60, ease(material, -800, 60, ramp(material, -1000, 60, grime, *between(0.46, 0.24))), level)
    wet = times(material, -600, 160, ease(material, -800, 160, ramp(material, -1000, 160, grime, *between(0.32, 0.22))), level)
    darker = node(material, unreal.MaterialExpressionLinearInterpolate, -500, 0, const_a=1.0, const_b=0.66)
    LIB.connect_material_expressions(damp, "", darker, "Alpha")
    LIB.connect_material_property(times(material, -350, -160, base, darker), "", PROP.MP_BASE_COLOR)
    # Half smooth ground would mirror the whole sky in a pale blur, and that drew a light line around every puddle. So the
    # rim hardly reflects, and the reflection only comes where the water is already smooth, whose own is weaker than that of dry ground.
    dull = node(material, unreal.MaterialExpressionLinearInterpolate, -500, 480, const_a=0.5, const_b=0.02)
    LIB.connect_material_expressions(damp, "", dull, "Alpha")
    shine = node(material, unreal.MaterialExpressionLinearInterpolate, -400, 480, const_b=0.3)
    LIB.connect_material_expressions(dull, "", shine, "A")
    LIB.connect_material_expressions(ramp(material, -560, 560, wet, *between(0.65, 1.0)), "", shine, "Alpha")
    LIB.connect_material_property(shine, "", PROP.MP_SPECULAR)

    # Dirty places shine a little more, as if still damp.
    damp = node(material, unreal.MaterialExpressionLinearInterpolate, -1000, 260, const_a=0.78, const_b=1.08)
    LIB.connect_material_expressions(grime, "", damp, "Alpha")
    dry = times(material, -600, 260, scalar(material, -900, 380, "Roughness", 0.85), times(material, -800, 200, damp, grain))
    rough = node(material, unreal.MaterialExpressionLinearInterpolate, -400, 260, const_b=0.1)
    LIB.connect_material_expressions(dry, "", rough, "A")
    LIB.connect_material_expressions(ramp(material, -560, 340, wet, *between(0.0, 0.65)), "", rough, "Alpha")
    LIB.connect_material_property(rough, "", PROP.MP_ROUGHNESS)
    LIB.connect_material_property(scalar(material, -600, 420, "Metallic", 0.0), "", PROP.MP_METALLIC)

    # Two noises tilt the surface. They use the axes unevenly, so every wall, floor and slope gets some of it.
    tilts = []
    for index, offset in enumerate((37.0, 91.0)):
        shifted = node(material, unreal.MaterialExpressionAdd, -1650, 640 + 160 * index, const_b=offset)
        LIB.connect_material_expressions(position, "", shifted, "A")
        tilts.append(noise(material, -1400, 640 + 160 * index, shifted, footprint,
                           scale=0.035, levels=1, output_min=-1.0, output_max=1.0))
    directions = []
    for index, (tilt, direction) in enumerate(zip(tilts, ((0.8, -0.5, 0.33, 0.0), (0.45, 0.8, -0.4, 0.0)))):
        axis = node(material, unreal.MaterialExpressionConstant3Vector, -1200, 700 + 160 * index, constant=unreal.LinearColor(*direction))
        directions.append(times(material, -1000, 640 + 160 * index, tilt, axis))
    bend = node(material, unreal.MaterialExpressionAdd, -800, 700)
    LIB.connect_material_expressions(directions[0], "", bend, "A")
    LIB.connect_material_expressions(directions[1], "", bend, "B")
    normal = node(material, unreal.MaterialExpressionAdd, -400, 640)
    LIB.connect_material_expressions(node(material, unreal.MaterialExpressionVertexNormalWS, -600, 560), "", normal, "A")
    smooth = node(material, unreal.MaterialExpressionLinearInterpolate, -700, 800, const_a=1.0, const_b=0.12)
    LIB.connect_material_expressions(wet, "", smooth, "Alpha")
    LIB.connect_material_expressions(times(material, -600, 700, bend, times(material, -650, 860, smooth,
                                           scalar(material, -800, 860, "Unevenness", 0.12))), "", normal, "B")
    unit = node(material, unreal.MaterialExpressionNormalize, -250, 640)
    LIB.connect_material_expressions(normal, "", unit, "")
    material.set_editor_property("tangent_space_normal", False)
    LIB.connect_material_property(unit, "", PROP.MP_NORMAL)


# Each pattern gives the brightness of the paint, the roughness, how much dust lies there and how wet it is. Facing is
# the normal, Pixel the width of a pixel in centimetres: detail finer than that fades out, or it would flicker.
# Everything in the city is a box, so the shader knows how far the nearest edge and the foot of a wall are.
PATTERN_START = """
bool level = abs(Facing.z) > 0.6;
float2 at = level ? Place.xy : float2(abs(Facing.x) > abs(Facing.y) ? Place.y : Place.x, Place.z);
float3 scale = float3(length(AxisX), length(AxisY), length(AxisZ));
bool boxed = Cube > 0.5 && scale.z > 0.0001; // a model has no such edges, and only a box says where they are
float3 rim3 = boxed ? (50.0 - abs(Inside)) * scale : float3(1000.0, 1000.0, 1000.0);
float edge = max(min(rim3.x, rim3.y), min(max(rim3.x, rim3.y), rim3.z)); // the smallest is the face itself, the next the edge
float foot = boxed && !level && scale.z > 1.5 ? (50.0 + Inside.z) * scale.z : 1000.0;
if (boxed && AxisZ.z < 0.998 * scale.z)
{
    // In a leaning tower the pattern leans along.
    float3 own = Inside * scale;
    at = level ? own.xy : float2(rim3.x < rim3.y ? own.y : own.x, own.z);
}
// Two waves that push each other about never repeat visibly, and cost far less than a noise.
float ragged = 0.5 + 0.3 * sin(dot(Place, float3(0.17, 0.21, 0.13)) + 4.0 * sin(dot(Place, float3(0.071, -0.053, 0.093))))
    + 0.2 * sin(dot(Place, float3(-0.81, 0.67, 0.73)) + 3.0 * sin(dot(Place, float3(0.23, 0.31, -0.19))));
float shade = 1.0;
float rough = 1.0;
float wear = 0.0; // how far from an edge it is chipped or rubbed, cm
float bare = 1.0; // brightness of what shows there
float bareRough = 1.0;
float soak = 0.0; // whether water stays on it
float settle = 1.0; // how much of the dust shows
"""
PATTERN_END = """
float up = saturate((Facing.z - 0.9) * 12.0);
// Most of an edge is only rubbed. A few places are really chipped.
float bite = wear * (0.12 + 1.3 * smoothstep(0.74, 1.0, ragged) * (1.0 - smoothstep(0.45, 0.58, Grime)));
float chip = saturate((bite - edge) / max(0.2, Pixel) + 0.5) * saturate(wear / max(Pixel, 0.01));
chip = wear > 0.0 ? chip : 0.0;
shade = lerp(shade, bare, chip);
rough = lerp(rough, bareRough, chip);
// Shoes, mops and rising damp darken the foot of a wall.
float low = exp(-max(foot, 0.0) / 20.0) * saturate(1.25 - Grime);
shade *= 1.0 - 0.5 * low;
float damp = Wet * soak * up * (1.0 - smoothstep(0.37, 0.47, Grime));
float wet = Wet * soak * up * (1.0 - smoothstep(0.36, 0.39, Grime));
shade *= 1.0 - 0.32 * damp - 0.18 * wet;
float dust = Facing.z > 0.7 ? saturate(Grime * 1.7 - 0.5) * 0.6 * settle : 0.0;
return float4(shade, lerp(rough + dust * 0.2, 0.1, wet), dust * (1.0 - damp), wet);
"""

# Stains and pale patches of 25 and 7 centimetres, from -0.8 to 0.8. Grime is metres wide and leaves anything smaller blank.
MOTTLE = """
float mottle = 0.0;
for (int k = 0; k < 2; ++k)
{
    float grid = k == 0 ? 25.0 : 7.0;
    float2 spot = float2(dot(at, float2(0.8, 0.6)), dot(at, float2(-0.6, 0.8))) / grid + 17.3 * float(k);
    float2 home = floor(spot);
    float2 part = spot - home;
    part = part * part * (3.0 - 2.0 * part);
    // Whole numbers, so that neighbours agree to the last digit about the corner they share. Anything else tears.
    float4 luck = frac(sin(home.x + home.y * 57.0 + float4(0.0, 1.0, 57.0, 58.0)) * 43758.5453);
    mottle += (lerp(lerp(luck.x, luck.y, part.x), lerp(luck.z, luck.w, part.x), part.y) - 0.5) * (k == 0 ? 1.0 : 0.6) * saturate(0.5 * grid / max(Pixel, 0.01) - 0.5);
}
"""

# The gravel in concrete, where it broke: brightness of light and dark stones of 3 and 1 centimetres.
GRAVEL = """
float gravel = 1.0;
for (int j = 0; j < 2; ++j)
{
    float mesh = j == 0 ? 4.1 : 1.7;
    float2 place = at / mesh + 5.3 * float(j) + 0.2 * sin(at.yx * 2.3 / mesh);
    float2 nest = floor(place);
    float3 chance = frac(sin(float3(dot(nest, float2(127.1, 311.7)), dot(nest, float2(269.5, 183.3)), dot(nest, float2(419.2, 371.9)))) * 43758.5453);
    float radius = 0.18 + 0.26 * chance.z;
    float2 away = place - nest - 0.5 - (chance.xy - 0.5) * (1.0 - 2.0 * radius);
    float stone = saturate((radius - length(away)) * mesh / max(0.3, Pixel) + 0.5) * saturate(0.5 * mesh / max(Pixel, 0.01) - 0.5);
    gravel *= lerp(1.0, lerp(0.62, 1.5, frac(chance.x * 7.0 + chance.y)), stone);
}
"""

# Cast in panels: seams, the holes of the formwork ties, and no two panels quite the same grey. A broken piece has none of
# them, but stains, and bald spots where the gravel shows.
CONCRETE = MOTTLE + """
bool block = Cube > 0.5;
float2 size = level ? float2(400.0, 400.0) : float2(240.0, 120.0);
float2 cell = floor(at / size);
float2 inside = at - cell * size;
float tone = block ? frac(sin(dot(cell, float2(12.9898, 78.233))) * 43758.5453) : 0.6;
float2 rim = min(inside, size - inside);
float seam = block ? saturate(1.6 - min(rim.x, rim.y) / max(1.0, Pixel)) * saturate(1.5 / max(Pixel, 0.01)) : 0.0;
float tie = level || !block ? 0.0 : saturate(2.6 - length(float2(abs(inside.x - 120.0) - 70.0, inside.y - 60.0))) * saturate(2.0 - Pixel);
shade = lerp(0.88, 1.08, tone) * (1.0 - 0.4 * seam) * (1.0 - 0.6 * tie) * (1.0 + (block ? 0.14 : 0.42) * mottle);
rough = lerp(0.92, 1.05, tone);
settle = saturate(0.8 + (block ? 0.4 : 1.3) * mottle);
if (!block)
{
""" + GRAVEL + """
    shade *= lerp(1.0, 1.08 * gravel, 0.8 * smoothstep(0.66, 0.9, ragged));
    shade *= 1.0 - 0.3 * smoothstep(0.1, 0.4, -mottle);
    settle *= saturate((Facing.z - 0.7) * 5.0); // on a slope it thins out, or every facet would end in a line
}
wear = 2.4;
bare = 1.22;
soak = 1.0;
"""

# Where concrete broke: rough, pale, and full of gravel.
BREAK = MOTTLE + GRAVEL + """
shade = gravel * (1.0 + 0.35 * mottle) * lerp(0.86, 1.08, ragged);
rough = 1.0;
settle = saturate(0.5 + mottle);
"""

# Rolled paint: nearly even, a little darker towards the floor where hands and shoes reach it.
PLASTER = """
float roll = sin(at.x * 0.31 + 2.0 * sin(at.y * 0.013)) * saturate(1.5 - Pixel * 0.2);
shade = 1.0 + 0.007 * roll;
wear = 1.1;
bare = 0.62; // the board under the paint
"""

# Boards with their own tone, and rings that wander along them.
WOOD = """
float2 board = level ? at : at.yx;
// Furniture and door frames are veneer in wide sheets. Narrow boards would cut a beam into bricks.
float wide = boxed ? 14.0 : 60.0;
float row = floor(board.y / wide);
// On a floor every row is laid from boards of 2.2 m, and no two rows end at the same place.
bool laid = level && boxed && min(scale.x, scale.y) > 1.5;
float reach = laid ? board.x / 220.0 + frac(sin(row * 78.233) * 9341.7) : 0.0;
float tone = frac(sin(row * 12.9898 + 4.1 + floor(reach) * 7.7) * 43758.5453);
float across = board.y + 1.6 * sin(board.x * 0.012 + tone * 6.3) + 0.22 * sin(board.x * 0.047 + tone * 17.0);
// Rings of half a centimetre to two, strong and weak by turns, and fibres finer than a millimetre between them.
float ring = sin(across * 4.7 + 2.4 * sin(across * 0.83 + tone * 9.0)) * (0.55 + 0.45 * sin(across * 0.57 + tone * 31.0)) * saturate(1.3 - Pixel * 2.0);
float fibre = sin(board.y * 31.0 + 3.0 * sin(board.x * 0.31 + board.y * 1.7)) * saturate(1.0 - Pixel * 9.0);
float gap = (boxed ? 1.0 : 0.35) * saturate(1.4 - (board.y - row * wide) / max(0.4, Pixel)) * saturate(0.8 / max(Pixel, 0.01));
gap = laid ? max(gap, saturate(1.4 - frac(reach) * 220.0 / max(0.3, Pixel)) * saturate(0.6 / max(Pixel, 0.01))) : gap;
shade = lerp(boxed ? 0.82 : 0.94, boxed ? 1.14 : 1.04, tone) * (1.0 + 0.1 * ring + 0.05 * fibre) * (1.0 - 0.45 * gap);
rough = 1.0 + 0.12 * ring;
wear = 0.7;
bare = 1.7;
bareRough = 1.15;
"""

# Brushed in one direction, with worn patches that shine.
METAL = """
float strip = floor(at.x * 2.5);
float brush = (frac(sin(strip * 12.9898) * 43758.5453) - 0.5) * saturate(1.0 - Pixel * 1.5);
float worn = saturate(Grime * 2.0 - 0.9);
shade = 1.0 + 0.16 * brush + 0.35 * worn;
rough = 1.0 + 0.3 * brush - 0.3 * worn;
wear = 0.6;
bare = 2.4;
bareRough = 0.65;
"""

# A plain weave. It is gone two metres away, and the pile then only looks uneven.
FABRIC = """
float weave = sin(at.x * 9.0) * sin(at.y * 9.0) * saturate(1.0 - Pixel * 3.0);
// A carpet lies flat: no folds, but tufts of half a centimetre that do not all take the light alike. Pale dust on dark pile
// would read as fog, so hardly any of it shows.
float2 tuft = floor(at / 0.6);
float2 clump = floor(at / 2.6);
float pile = (frac(sin(dot(tuft, float2(12.9898, 78.233))) * 43758.5453) - 0.5) * saturate(1.7 - Pixel * 2.0)
    + 0.3 * (frac(sin(dot(clump, float2(39.346, 11.135))) * 24634.6345) - 0.5) * saturate(1.4 - Pixel * 0.55);
float fold = level ? 0.0 : sin(at.x * 0.11 + 3.0 * sin(at.y * 0.017)) * saturate(1.5 - Pixel * 0.1);
shade = 1.0 + 0.28 * weave + 0.07 * fold + (level ? 0.26 * pile : 0.0);
settle = 0.1;
"""

# Glazed tiles in grey grout: 30 cm in kitchens and halls, and clouded slabs of stone on the ground floor.
TILES = """
bool stone = level && Place.z < 200.0;
float size = stone ? 80.0 : 30.0;
float2 cell = floor(at / size);
float2 inside = at - cell * size;
float tone = frac(sin(dot(cell, float2(12.9898, 78.233))) * 43758.5453);
float2 rim = min(inside, size - inside);
float grout = saturate((0.2 - min(rim.x, rim.y)) / max(0.15, Pixel) + 0.5) * saturate(0.8 / max(Pixel, 0.01));
float2 turned = (tone < 0.5 ? at : at.yx) + tone * 700.0; // no slab goes on where the next one ends
float cloud = sin(dot(turned, float2(0.047, 0.029)) + 1.7 * sin(dot(turned, float2(-0.036, 0.061)))) + 0.5 * sin(dot(turned, float2(0.13, -0.11)) + 2.0 * sin(turned.x * 0.09));
cloud *= stone ? 0.035 : 0.01;
shade = lerp(0.95, 1.04, tone) * (1.0 + cloud);
shade = lerp(shade, 0.42, grout);
rough = lerp(lerp(0.85, 1.15, tone) + 0.35 * saturate(Grime * 1.6 - 0.4), 2.5, grout); // dull where people walk
"""


def build_patterned(material, pattern, low, high, unevenness):
    """What the city is built and furnished with. Grime between the colours low and high lies over a pattern in shader
    code. It costs no more than M_Surface, which has a texture lookup more for its grain."""
    position = node(material, unreal.MaterialExpressionWorldPosition, -1900, 100)
    footprint = times(material, -1700, 500, node(material, unreal.MaterialExpressionPixelDepth, -1900, 500), const_b=0.002)
    facing = node(material, unreal.MaterialExpressionVertexNormalWS, -1400, 420)
    stretch = node(material, unreal.MaterialExpressionConstant3Vector, -1900, -60, constant=unreal.LinearColor(1.0, 1.0, 0.4, 0.0))
    grime = noise(material, -1400, -60, times(material, -1650, -60, position, stretch), footprint,
                  scale=0.006, levels=3, output_min=0.0, output_max=1.0)
    look = custom(material, -1000, 200, PATTERN_START + pattern + PATTERN_END, FLOAT4,
                  Place=place_for_code(material, -1900, 260, position), Facing=facing, Pixel=footprint, Grime=grime,
                  Wet=scalar(material, -1200, 340, "Wet", 0.0),
                  Cube=scalar(material, -1200, 400, "Cube", 1.0), **box_inputs(material, -1900, 900, position))

    tint = times(material, -700, -100, blend(material, -1000, -100, low, high, grime), mask(material, -850, 140, look, r=True))
    clean = times(material, -550, -160, colour(material, -900, -300, (0.4, 0.4, 0.4, 1.0)), tint)
    base = node(material, unreal.MaterialExpressionLinearInterpolate, -350, -160)
    LIB.connect_material_expressions(clean, "", base, "A")
    LIB.connect_material_expressions(node(material, unreal.MaterialExpressionConstant3Vector, -550, -20,
                                          constant=unreal.LinearColor(0.3, 0.28, 0.25, 0.0)), "", base, "B")
    LIB.connect_material_expressions(times(material, -550, 80, mask(material, -850, 320, look, b=True),
                                           scalar(material, -750, 400, "Dust", 1.0)), "", base, "Alpha")
    LIB.connect_material_property(base, "", PROP.MP_BASE_COLOR)
    rough = times(material, -550, 240, scalar(material, -750, 500, "Roughness", 0.85), mask(material, -850, 230, look, g=True))
    LIB.connect_material_property(rough, "", PROP.MP_ROUGHNESS)
    LIB.connect_material_property(scalar(material, -550, 420, "Metallic", 0.0), "", PROP.MP_METALLIC)

    # One slow noise tips the surface, so a lamp does not draw a perfect circle on it.
    tilt = noise(material, -1400, 640, position, footprint, scale=0.035, levels=1, output_min=-1.0, output_max=1.0)
    axis = node(material, unreal.MaterialExpressionConstant3Vector, -1200, 760, constant=unreal.LinearColor(0.75, 0.6, -0.35, 0.0))
    bend = times(material, -800, 640, times(material, -1000, 640, tilt, axis), scalar(material, -1000, 800, "Unevenness", unevenness))
    # Standing water is level, whatever lies under it.
    calm = node(material, unreal.MaterialExpressionLinearInterpolate, -800, 780, const_a=1.0, const_b=0.12)
    LIB.connect_material_expressions(mask(material, -950, 880, look, a=True), "", calm, "Alpha")
    bend = times(material, -700, 700, bend, calm)
    normal = node(material, unreal.MaterialExpressionAdd, -600, 640)
    LIB.connect_material_expressions(facing, "", normal, "A")
    LIB.connect_material_expressions(bend, "", normal, "B")
    unit = node(material, unreal.MaterialExpressionNormalize, -400, 640)
    LIB.connect_material_expressions(normal, "", unit, "")
    material.set_editor_property("tangent_space_normal", False)
    LIB.connect_material_property(unit, "", PROP.MP_NORMAL)


def build_concrete(material):
    build_patterned(material, CONCRETE, (0.52, 0.49, 0.45, 0.0), (1.17, 1.16, 1.15, 0.0), 0.13)


def build_break(material):
    build_patterned(material, BREAK, (0.72, 0.69, 0.65, 0.0), (1.16, 1.15, 1.13, 0.0), 0.3)


def build_plaster(material):
    build_patterned(material, PLASTER, (0.8, 0.77, 0.72, 0.0), (1.07, 1.06, 1.05, 0.0), 0.05)


def build_wood(material):
    build_patterned(material, WOOD, (0.78, 0.76, 0.74, 0.0), (1.12, 1.1, 1.06, 0.0), 0.05)


def build_metal(material):
    build_patterned(material, METAL, (0.72, 0.66, 0.6, 0.0), (1.08, 1.09, 1.1, 0.0), 0.04)


def build_fabric(material):
    build_patterned(material, FABRIC, (0.88, 0.88, 0.89, 0.0), (1.06, 1.05, 1.04, 0.0), 0.05)


def build_tiles(material):
    build_patterned(material, TILES, (0.8, 0.78, 0.74, 0.0), (1.06, 1.05, 1.04, 0.0), 0.02)


def build_body(material):
    """People and guns. Everything is measured from the thing itself, or the pattern would slide over it as it moves.
    Which kind of surface it is follows from the roughness and the metal it is given, so one material does for all."""
    position = node(material, unreal.MaterialExpressionWorldPosition, -1700, 200)
    footprint = times(material, -1500, 420, node(material, unreal.MaterialExpressionPixelDepth, -1700, 420), const_b=0.002)
    here = place_in(material, -1500, 200, position, "LOCAL") if own_space else place_for_code(material, -1500, 200, position)
    spot = noise(material, -1200, 200, here, footprint, scale=0.16, levels=2, output_min=0.0, output_max=1.0)
    inputs = {
        "Color": colour(material, -1200, -300, (0.4, 0.4, 0.4, 1.0)),
        "Roughness": scalar(material, -1200, -100, "Roughness", 0.75),
        "Metallic": scalar(material, -1200, 0, "Metallic", 0.0),
        "Spot": spot,
        # From Core/SkinSurface.h: how near a fingernail, how near the fold of a joint. Zero on everything but the player's hands.
        "Mark": node(material, unreal.MaterialExpressionTextureCoordinate, -1200, 640),
    }
    grain = noise(material, -1200, 720, here, footprint, scale=1.7, levels=2, output_min=0.0, output_max=1.0)
    facing = node(material, unreal.MaterialExpressionVertexNormalWS, -1200, 820)
    kinds = """
float cloth = saturate((Roughness - 0.74) * 12.0) * (1.0 - Metallic);
float skin = step(0.5, Roughness) * step(Roughness, 0.66) * step(0.25, Color.r) * step(Color.b * 1.7, Color.r) * (1.0 - Metallic);
float nail = skin * smoothstep(0.46, 0.54, Mark.x);
float cuticle = skin * smoothstep(0.30, 0.46, Mark.x) * (1.0 - nail);
float fold = skin * saturate(Mark.y) * (1.0 - nail);
"""
    # Folds run around the finger in a few uneven lines.
    lines = "float crease = fold * pow(saturate(0.5 + 0.5 * sin(Mark.y * 17.0 + Spot * 9.0)), 5.0) * saturate(1.6 - Pixel * 7.0);\n"
    paint = custom(material, -700, -200, kinds + lines + """
float side = 1.0 - saturate(dot(Facing, Eye));
float weave = sin(Here.x * 23.0 + Here.y * 23.0) * sin(Here.z * 27.0) * saturate(1.0 - Pixel * 5.0);
float3 tone = Color * lerp(0.86, 1.14, Spot);
// Blood shows through where skin is thin and where light grazes it.
tone *= lerp(float3(1.0, 1.0, 1.0), float3(1.12, 0.9, 0.86), skin * saturate(side * side * 0.8 + (Spot - 0.5)));
tone *= lerp(float3(1.0, 1.0, 1.0), float3(1.0, 0.78, 0.74), 0.55 * fold);
tone *= 1.0 - 0.42 * crease - 0.35 * cuticle;
tone *= lerp(1.0, lerp(0.86, 1.10, Grain), skin * saturate(1.5 - Pixel * 5.0));
tone = lerp(tone, tone * float3(1.12, 1.10, 1.12) + 0.015, nail);
// Loose fibres catch the light along the outline.
return tone * (1.0 + cloth * (0.22 * weave + 0.9 * side * side * side));
""", FLOAT3, **inputs, Facing=node(material, unreal.MaterialExpressionVertexNormalWS, -1200, 340),
                   Eye=node(material, unreal.MaterialExpressionCameraVectorWS, -1200, 420), Here=here, Pixel=footprint, Grain=grain)
    LIB.connect_material_property(paint, "", PROP.MP_BASE_COLOR)
    # Pores, folds and threads as real relief. The slope comes from the neighbouring pixels, so it needs no texture.
    relief = custom(material, -700, 860, kinds + lines + """
float close = saturate(1.5 - Pixel * 6.0);
float weave = sin(Here.x * 23.0 + Here.y * 23.0) * sin(Here.z * 27.0) * saturate(1.0 - Pixel * 5.0);
float height = close * (skin * (1.0 - nail) * 0.045 * Grain + cloth * (0.012 * weave + 0.05 * Grain)) - 0.05 * crease - 0.05 * cuticle;
float3 place = Parameters.WorldPosition_CamRelative;
float3 dx = ddx(place), dy = ddy(place);
float3 a = cross(dy, Facing), b = cross(Facing, dx);
float area = dot(dx, a);
float3 slope = sign(area) * (ddx(height) * a + ddy(height) * b);
return normalize(max(abs(area), 1.0e-9) * Facing - slope);
""", FLOAT3, **inputs, Facing=facing, Here=here, Pixel=footprint, Grain=grain)
    material.set_editor_property("tangent_space_normal", False)
    LIB.connect_material_property(relief, "", PROP.MP_NORMAL)
    # People have to be told from the dark behind them at fifteen metres. What little light a night has, their outline catches.
    rim = custom(material, -700, 420, """
float side = 1.0 - saturate(dot(Facing, Eye));
return (Color * 0.06 + 0.006) * float3(0.8, 1.0, 1.08) * (0.25 + side * side * 1.6) * Night + Color * Fill * (1.0 - side);
""", FLOAT3, Color=inputs["Color"], Night=scalar(material, -1200, 520, "Night", 0.0), Fill=fill_light(material, -1200, 580),
                 Facing=node(material, unreal.MaterialExpressionVertexNormalWS, -1200, 600), Eye=node(material, unreal.MaterialExpressionCameraVectorWS, -1200, 680))
    LIB.connect_material_property(rim, "", PROP.MP_EMISSIVE_COLOR)
    # Fingers and sweat leave no surface evenly dull.
    rough = custom(material, -700, 60, kinds + "return lerp(Roughness * lerp(0.84, 1.16, lerp(Spot, 1.0 - Spot, skin)), 0.32, nail);", FLOAT1, **inputs)
    LIB.connect_material_property(rough, "", PROP.MP_ROUGHNESS)
    # At the usual half, cloth and skin shine like plastic.
    shine = custom(material, -700, 220, kinds + "return lerp(lerp(0.5, 0.18, cloth), 0.34, skin);", FLOAT1, **inputs)
    LIB.connect_material_property(shine, "", PROP.MP_SPECULAR)
    LIB.connect_material_property(inputs["Metallic"], "", PROP.MP_METALLIC)


def build_paint(material):
    """Lacquer on cars and buses. One even colour, because stains on it look like marble, and a clear coat that mirrors more
    from the side. It is only a number less rough there, so it costs no more than the plainest material."""
    LIB.connect_material_property(colour(material, -500, -200, (0.4, 0.4, 0.4, 1.0)), "", PROP.MP_BASE_COLOR)
    side = node(material, unreal.MaterialExpressionFresnel, -900, 200, exponent=3.0, base_reflect_fraction=0.0)
    rough = custom(material, -500, 100, "return max(Roughness * (1.0 - 0.45 * Side), 0.08);", FLOAT1,
                   Roughness=scalar(material, -900, 60, "Roughness", 0.25), Side=side)
    LIB.connect_material_property(rough, "", PROP.MP_ROUGHNESS)
    LIB.connect_material_property(scalar(material, -500, 300, "Metallic", 0.0), "", PROP.MP_METALLIC)
    LIB.connect_material_property(node(material, unreal.MaterialExpressionConstant, -500, 420, r=0.6), "", PROP.MP_SPECULAR)


def build_glass(material):
    """Clear in the middle, dusty in streaks, and more of a mirror from the side."""
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    position = node(material, unreal.MaterialExpressionWorldPosition, -1500, 200)
    footprint = times(material, -1300, 420, node(material, unreal.MaterialExpressionPixelDepth, -1500, 420), const_b=0.002)
    stretch = node(material, unreal.MaterialExpressionConstant3Vector, -1500, 320, constant=unreal.LinearColor(1.0, 1.0, 0.25, 0.0))
    streaks = noise(material, -1050, 200, times(material, -1250, 200, position, stretch), footprint,
                    scale=0.02, levels=2, output_min=0.0, output_max=1.0)
    side = node(material, unreal.MaterialExpressionFresnel, -1050, 500, exponent=4.0, base_reflect_fraction=0.0)
    cover = custom(material, -700, 200, "return saturate(Opacity * (0.5 + 1.4 * Streaks * Streaks) + 0.35 * Side);", FLOAT1,
                   Opacity=scalar(material, -1050, 360, "Opacity", 0.2), Streaks=streaks, Side=side)
    LIB.connect_material_property(colour(material, -400, -100, (0.32, 0.45, 0.47, 1.0)), "", PROP.MP_BASE_COLOR)
    LIB.connect_material_property(cover, "", PROP.MP_OPACITY)
    rough = custom(material, -700, 400, "return Roughness + 0.3 * Streaks * Streaks;", FLOAT1,
                   Roughness=scalar(material, -1050, 620, "Roughness", 0.06), Streaks=streaks)
    LIB.connect_material_property(rough, "", PROP.MP_ROUGHNESS)


GUN = """
// Side: x and z on the gun in cm. Across: y and the finish. Pixel: width of a pixel in cm.
float3 At = float3(Side.x, Across.x, Side.y);
int kind = int(Across.y + 0.5);
float close = saturate(1.6 - Pixel * 9.0);
float speck = (frac(sin(dot(floor(At * 9.0), float3(12.9898, 78.233, 37.719))) * 43758.5453) - 0.5) * close;
float worn = 0.5 + 0.25 * (sin(At.x * 0.61 + 2.1 * sin(At.z * 0.9)) + sin(At.x * 0.23 - At.z * 1.3 + At.y));
float3 tone = float3(0.048, 0.049, 0.054);          // blued or phosphated steel
float rough = 0.50 - 0.10 * worn + 0.10 * speck;
float metal = 0.55;
if (kind == 1)                                      // bare steel, brushed along the gun
{
    float brush = (frac(sin(floor(At.z * 14.0) * 12.9898 + floor(At.y * 14.0) * 4.1) * 43758.5453) - 0.5) * close;
    tone = float3(0.175, 0.175, 0.185) * (1.0 + 0.25 * brush);
    rough = 0.36 + 0.12 * brush;
    metal = 0.85;
}
else if (kind == 2)                                 // oiled wood with its grain along the gun
{
    float across = At.z + 0.35 * sin(At.x * 0.17 + 0.6) + 0.12 * sin(At.x * 0.55 + At.z) + 0.5 * At.y;
    float ring = sin(across * 5.0 + 1.6 * sin(across * 1.7 + At.x * 0.04));
    float pore = frac(sin(floor(At.x * 0.9) * 12.9898 + floor(across * 13.0) * 78.233) * 43758.5453) * close;
    tone = lerp(float3(0.105, 0.036, 0.013), float3(0.165, 0.060, 0.021), 0.5 + 0.5 * ring) * (1.0 - 0.3 * pore * pore);
    rough = 0.44 - 0.06 * ring + 0.10 * pore;
    metal = 0.0;
}
else if (kind == 3)                                 // moulded polymer, finely stippled
{
    tone = float3(0.026, 0.026, 0.025) * (1.0 + 0.5 * speck);
    rough = 0.74 + 0.16 * speck;
    metal = 0.0;
}
else if (kind == 4) { tone = float3(0.75, 0.75, 0.68); rough = 0.6; metal = 0.0; }    // sight paint
else if (kind == 5) { tone = float3(0.62, 0.40, 0.14); rough = 0.30; metal = 1.0; }   // brass
else if (kind == 6) { tone = float3(0.33, 0.018, 0.013); rough = 0.42; metal = 0.0; } // shotgun hull
else if (kind == 7) { tone = float3(0.004, 0.004, 0.004); rough = 1.0; metal = 0.0; } // inside
float glow = kind == 4 ? 0.6 : 0.0;
float3 shine = float3(saturate(rough), metal, glow);
return tone;
"""


def build_gun(material):
    """The guns of Core/WeaponModels.h in one draw call a part: the mesh carries the place on the gun and the finish."""
    side = node(material, unreal.MaterialExpressionTextureCoordinate, -1400, 0, coordinate_index=0)
    across = node(material, unreal.MaterialExpressionTextureCoordinate, -1400, 160, coordinate_index=1)
    footprint = times(material, -1400, 320, node(material, unreal.MaterialExpressionPixelDepth, -1600, 320), const_b=0.002)

    def look(y, last):
        return custom(material, -900, y, GUN.replace("return tone;", last), FLOAT3,
                      Side=side, Across=across, Pixel=footprint)
    base, shine = look(-100, "return tone;"), look(250, "return shine;")
    LIB.connect_material_property(base, "", PROP.MP_BASE_COLOR)
    LIB.connect_material_property(mask(material, -500, 200, shine, r=True), "", PROP.MP_ROUGHNESS)
    LIB.connect_material_property(mask(material, -500, 300, shine, g=True), "", PROP.MP_METALLIC)
    glow = custom(material, -300, 400, "return Tone * (Shine.b + Fill * saturate(dot(Facing, Eye)));", FLOAT3, Tone=base, Shine=shine,
                  Fill=fill_light(material, -500, 480), Facing=node(material, unreal.MaterialExpressionVertexNormalWS, -500, 560),
                  Eye=node(material, unreal.MaterialExpressionCameraVectorWS, -500, 640))
    LIB.connect_material_property(glow, "", PROP.MP_EMISSIVE_COLOR)


def build_blood(material):
    LIB.connect_material_property(colour(material, -400, -100, (0.018, 0.002, 0.0015, 1.0)), "", PROP.MP_BASE_COLOR)
    LIB.connect_material_property(scalar(material, -400, 120, "Roughness", 0.18), "", PROP.MP_ROUGHNESS)


SPLAT = """
struct Splat
{
    float dice(float2 p) { return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453); }
    float value(float2 p)
    {
        float2 cell = floor(p), f = p - cell;
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(dice(cell), dice(cell + float2(1, 0)), f.x), lerp(dice(cell + float2(0, 1)), dice(cell + float2(1, 1)), f.x), f.y);
    }
};
Splat splat;
float seed = floor(Share * 512.0);
float2 at = Card * 2.0 - 1.0;
"""


MENISCUS = """
// Blood stands on the floor with a rounded rim, which is where a lamp glints. Edge falls outwards, so its slope is the way down.
float2 dx = ddx(Card), dy = ddy(Card);
float turned = dx.x * dy.y - dx.y * dy.x;
float2 slope = abs(turned) < 1.0e-12 ? float2(0.0, 0.0) : float2(ddx(Edge) * dy.y - ddy(Edge) * dx.y, ddy(Edge) * dx.x - ddx(Edge) * dy.x) / turned;
slope *= 0.55 * smoothstep(0.075, 0.0, Edge) / max(1.0, length(slope));
return normalize(float3(-slope, 1.0));
"""

BULLET_HOLE = """
float turn = atan2(at.y, at.x);
float chips = splat.value(at * 3.7 + seed) - 0.5, teeth = splat.value(at * 8.0 - seed) - 0.5;
float r = length(at);
float3 black = float3(0.004, 0.004, 0.004);
if (Kind < 0.5)
{
    // Concrete: a small crater of broken stone, deepest at the hole. Hairline cracks run straight out of it.
    float fine = splat.value(at * 27.0 + seed) - 0.5;
    float rim = 0.31 + 0.22 * chips + 0.14 * teeth + 0.05 * fine - r;
    float hole = 0.12 + 0.06 * chips + 0.03 * teeth - r;
    float crack = -1.0;
    for (int i = 0; i < 4; ++i)
    {
        float2 lot = float2(splat.dice(float2(seed, i + 41.0)), splat.dice(float2(i + 57.0, seed)));
        float way = (i + 0.7 * lot.x) * 1.5708 + seed, far = lerp(0.40, 0.92, lot.y * lot.y);
        float2 along = float2(cos(way), sin(way));
        float out_there = dot(at, along), beside = dot(at, float2(-along.y, along.x)) + 0.05 * (splat.value(float2(out_there * 9.0 + seed, i * 7.0)) - 0.5);
        crack = max(crack, min(0.013 * (1.0 - out_there / far) - abs(beside), out_there));
    }
    float grit = 0.82 + 0.30 * splat.value(at * 31.0 + seed) + 0.22 * splat.value(at * 67.0 - seed);
    float3 broken = Color * grit * lerp(1.12, 0.40, smoothstep(0.32, 0.10, r - 0.10 * chips));
    float dark = max(smoothstep(-0.05, 0.03, hole), step(rim, 0.0) * 0.85);
    return float4(lerp(broken, black, dark), max(rim, crack));
}
if (Kind < 1.5)
{
    // Plasterboard: a clean hole, white powder around it, and the paint torn off in flakes.
    float flake = 0.36 + 0.50 * (splat.value(at * 2.6 + seed) - 0.5) + 0.12 * teeth - r;
    float hole = 0.17 + 0.05 * chips - r;
    float3 white = Color * lerp(0.72, 1.1, smoothstep(0.0, 0.06, flake)) * (0.9 + 0.2 * splat.value(at * 23.0));
    return float4(lerp(white, black, smoothstep(-0.03, 0.02, hole)), flake);
}
if (Kind < 2.5)
{
    // Wood: long pale splinters along the grain.
    float across = at.x, along = at.y;
    float fibre = splat.value(float2(across * 15.0 + seed, along * 1.3)) - 0.5;
    float torn = 0.30 + 0.50 * fibre + 0.10 * chips - length(float2(across * 1.25, along * 0.52));
    float hole = 0.13 + 0.06 * fibre - length(float2(across, along * 0.75));
    float3 pale = Color * (0.72 + 0.6 * splat.value(float2(across * 30.0, along * 2.0 + seed)));
    return float4(lerp(pale, black, smoothstep(-0.05, 0.02, hole)), torn);
}
if (Kind < 3.5)
{
    // Steel: a dent that is never quite round, with paint sprung off unevenly and scratched away to the side the bullet left by.
    float2 way = float2(cos(seed), sin(seed));
    float2 turned = float2(dot(at, way), dot(at, float2(-way.y, way.x)));
    float oval = length(turned * float2(lerp(0.74, 0.95, splat.dice(float2(seed, 3.0))), 1.0) + 0.03 * chips);
    float ring = 0.29 + 0.26 * chips + 0.14 * teeth - oval;
    float hole = 0.16 + 0.07 * chips + 0.03 * teeth - oval;
    float lip = smoothstep(0.09, 0.0, abs(hole + 0.05)) * saturate(0.55 + 1.6 * (splat.value(turned * 2.2 + seed) - 0.3));
    float line_of = splat.value(float2(turned.x * 1.6 + seed, turned.y * 24.0));
    float scratch = min(min(turned.x - 0.12, 0.30 + 0.55 * line_of - turned.x), min(0.20 - abs(turned.y), (line_of - 0.66) * 0.3));
    return float4(lerp(Color * lerp(0.42, 1.7, max(lip, 0.7 * step(ring, 0.0))), black, smoothstep(-0.02, 0.02, hole)), max(ring, scratch));
}
// Cloth and carpet: a small dark hole with loose threads.
float thread = 0.17 + 0.05 * chips + 0.16 * pow(splat.value(float2(turn * 5.0 + seed, 1.0)), 3.0) - r;
return float4(lerp(Color, black, smoothstep(0.0, 0.05, thread)), thread);
"""

MUZZLE_FLASH = """
float burst = splat.dice(float2(seed, floor(Clock * 90.0)));
float3 deep = float3(0.55, 0.10, 0.012), warm = float3(1.0, 0.42, 0.09), hot = float3(1.5, 1.15, 0.62);
if (Kind < 0.5)
{
    float r = length(at), turn = atan2(at.y, at.x);
    float number = 3.0 + floor(splat.dice(float2(seed, 5.0)) * 3.0);
    // Each petal has its own length, and noise tears its edge.
    float around = turn / 6.2831853 + 0.5;
    float which = floor(around * number), part = frac(around * number) - 0.5;
    float reach = lerp(0.38, 0.95, splat.dice(float2(which + seed, burst * 37.0)));
    float torn = splat.value(at * 5.0 + burst * 19.0) - 0.5, fine = splat.value(at * 13.0 - burst * 23.0) - 0.5;
    float wide = (0.30 - 0.24 * saturate(r / reach)) * smoothstep(0.0, 0.10, r);
    float petal = saturate((wide - abs(part) + 0.16 * torn + 0.10 * fine) * 5.0) * smoothstep(reach, reach * 0.35, r + 0.22 * torn);
    float ball = exp(-r * r * 60.0) * 1.3 + 0.07 * exp(-r * r * 6.0) * (1.0 + 0.9 * torn);
    float heat = petal * (0.25 + 0.75 * exp(-r * 4.0)) * (0.75 + 1.1 * fine) + ball;
    float3 tone = lerp(lerp(deep, warm, smoothstep(0.05, 0.5, heat)), hot, smoothstep(0.55, 1.3, heat));
    return tone * heat * Color * smoothstep(1.0, 0.8, r);
}
// Along the card from the muzzle at the left.
float x = Card.x, y = at.y;
float coarse = splat.value(float2(x * 5.0 - burst * 31.0, y * 2.2 + seed)) - 0.5, small = splat.value(float2(x * 13.0 + burst * 17.0, y * 6.0)) - 0.5;
float width = 0.16 + 0.34 * exp(-pow((x - 0.24) * 6.5, 2.0)) + 0.40 * exp(-pow((x - 0.52) * 4.2, 2.0));
width *= smoothstep(0.0, 0.04, x) * smoothstep(1.0, 0.45, x + 0.35 * coarse);
float body = saturate((width - abs(y) + 0.5 * coarse * x + 0.26 * small) * 1.5);
float heat = body * lerp(1.5, 0.45, x) * (0.8 + 0.9 * small);
float3 tone = lerp(lerp(deep, warm, smoothstep(0.05, 0.45, heat)), hot, smoothstep(0.6, 1.2, heat));
return tone * heat * Color * smoothstep(1.0, 0.85, abs(y));
"""


def build_stain(material):
    """Blood where it landed: a ragged blot with drops around it, and runs below it on a wall. Down the wall is down the card."""
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    code = SPLAT + """
float wall = step(abs(Facing.z), 0.6);
float2 blot = at + float2(0.0, 0.35 * wall);
float edge = 0.36 + 0.12 * (Share - 0.5) - length(blot * float2(1.0, lerp(0.8, 1.2, splat.dice(float2(seed, 1.0)))));
edge += 0.34 * (splat.value(blot * 3.1 + seed * 1.37) - 0.5) + 0.12 * (splat.value(blot * 9.0 + seed) - 0.5);
for (int i = 0; i < 7; ++i)
{
    float2 lot = float2(splat.dice(float2(seed, i + 2.0)), splat.dice(float2(i + 9.0, seed)));
    float turn = lot.x * 6.2832, away = lerp(0.42, 0.62, lot.y) + 0.03 * i * wall;
    float2 off = blot - away * float2(cos(turn), sin(turn));
    // Drops thrown outwards are longer that way.
    float2 along = float2(cos(turn), sin(turn));
    off = float2(dot(off, along) * 0.55, dot(off, float2(-along.y, along.x)));
    edge = max(edge, 0.018 + 0.05 * lot.x * lot.y - length(off));
}
for (int k = 0; k < 3; ++k)
{
    float2 lot = float2(splat.dice(float2(seed + k, 21.0)), splat.dice(float2(33.0, seed + k)));
    float x = (lot.x - 0.5) * 0.45, end = -0.15 + 0.95 * lot.y;
    float bend = 0.02 * sin(at.y * 9.0 + seed + k);
    float run = 0.022 + 0.012 * lot.x - abs(at.x - x - bend);
    run = min(run, min(end - at.y, at.y + 0.45));
    run = max(run, 0.035 + 0.012 * lot.x - length((at - float2(x + bend, end)) * float2(1.0, 0.7)));
    edge = lerp(edge, max(edge, run), wall * step(0.35, Share + 0.3 * (2 - k)));
}
return edge;
"""
    card = node(material, unreal.MaterialExpressionTextureCoordinate, -1300, 100)
    shape = custom(material, -900, 0, code, FLOAT1,
                   Share=node(material, unreal.MaterialExpressionPerInstanceRandom, -1300, 0),
                   Card=card,
                   Facing=node(material, unreal.MaterialExpressionVertexNormalWS, -1300, 200))
    # Cut clean, so that nothing crawls when the eye moves. It looks soft because the thin rim lets the floor's light through.
    LIB.connect_material_property(custom(material, -500, 200, "return Edge > 0.0 ? 1.0 : 0.0;", FLOAT1, Edge=shape), "", PROP.MP_OPACITY_MASK)
    tone = custom(material, -500, -100, "return lerp(float3(0.036, 0.0028, 0.0020), Color, sqrt(smoothstep(0.0, 0.11, Edge)));", FLOAT3,
                  Color=colour(material, -900, -200, (0.018, 0.0020, 0.0015, 1.0)), Edge=shape)
    LIB.connect_material_property(tone, "", PROP.MP_BASE_COLOR)
    LIB.connect_material_property(custom(material, -500, 320, "return lerp(0.24, 0.05, smoothstep(0.0, 0.05, Edge));", FLOAT1, Edge=shape), "", PROP.MP_ROUGHNESS)
    LIB.connect_material_property(custom(material, -500, 440, MENISCUS, FLOAT3, Card=card, Edge=shape), "", PROP.MP_NORMAL)


def build_hole(material):
    """Where a bullet went in. Kind says into what, as in Core/HitMarks.h: 0 concrete breaks out in a crater, 1 plaster tears
    its paint around a white rim, 2 wood splinters along its grain, 3 steel is dented and shines, 4 cloth only frays."""
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    inputs = {
        "Share": node(material, unreal.MaterialExpressionPerInstanceRandom, -1300, 0),
        "Card": node(material, unreal.MaterialExpressionTextureCoordinate, -1300, 100),
        "Kind": scalar(material, -1300, 200, "Kind", 0.0),
        "Color": colour(material, -1300, -200, (0.26, 0.25, 0.235, 1.0)),
    }
    # Colour, and how far inside its outline a point lies.
    look = custom(material, -900, 0, SPLAT + BULLET_HOLE, FLOAT4, **inputs)
    LIB.connect_material_property(custom(material, -500, 200, "return Look.a > 0.0 ? 1.0 : 0.0;", FLOAT1, Look=look), "", PROP.MP_OPACITY_MASK)
    LIB.connect_material_property(mask(material, -500, -100, look, r=True, g=True, b=True), "", PROP.MP_BASE_COLOR)
    LIB.connect_material_property(custom(material, -500, 320, "return Kind > 2.5 && Kind < 3.5 ? 0.38 : 0.95;", FLOAT1, Kind=inputs["Kind"]), "", PROP.MP_ROUGHNESS)


def build_flash(material):
    """Burning powder at a muzzle, on a card that is there for a frame or two. Kind 0 looks into it: a white heart and torn
    petals from the slots of the flash hider. Kind 1 sees it from the side: a tongue with a knot where the gas catches fire."""
    unlit(material, unreal.BlendMode.BLEND_ADDITIVE)
    look = custom(material, -400, 0, SPLAT + MUZZLE_FLASH, FLOAT3,
                  Color=colour(material, -800, -200, (3.0, 3.0, 3.0, 1.0)),
                  Share=node(material, unreal.MaterialExpressionPerInstanceRandom, -800, 0),
                  Card=node(material, unreal.MaterialExpressionTextureCoordinate, -800, 100),
                  Kind=scalar(material, -800, 200, "Kind", 0.0),
                  Clock=node(material, unreal.MaterialExpressionTime, -800, 280))
    LIB.connect_material_property(look, "", PROP.MP_EMISSIVE_COLOR)


def build_glow(material):
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    LIB.connect_material_property(colour(material, -400, -100, (40.0, 18.0, 5.0, 1.0)), "", PROP.MP_EMISSIVE_COLOR)


def build_blob(material, blend_mode, target, opacity, soft_against_walls=False):
    """Soft-edged and unlit: spheres that fade towards their outline read as flames and smoke."""
    material.set_editor_property("blend_mode", blend_mode)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    edge = node(material, unreal.MaterialExpressionFresnel, -900, 100, exponent=1.0, base_reflect_fraction=0.0)
    middle = node(material, unreal.MaterialExpressionOneMinus, -700, 100)
    LIB.connect_material_expressions(edge, "", middle, "")
    soft = node(material, unreal.MaterialExpressionPower, -520, 100, const_exponent=2.5)
    LIB.connect_material_expressions(middle, "", soft, "Base")
    fade = node(material, unreal.MaterialExpressionMultiply, -300, 100)
    LIB.connect_material_expressions(soft, "", fade, "A")
    LIB.connect_material_expressions(scalar(material, -520, 260, "Opacity", opacity), "", fade, "B")
    if soft_against_walls:
        behind = node(material, unreal.MaterialExpressionDepthFade, -300, 260, opacity_default=1.0, fade_distance_default=14.0)
        fade = times(material, -150, 100, fade, behind)
    LIB.connect_material_property(fade, "", PROP.MP_OPACITY)
    LIB.connect_material_property(colour(material, -400, -100, target), "", PROP.MP_EMISSIVE_COLOR)


def build_fire(material):
    build_blob(material, unreal.BlendMode.BLEND_ADDITIVE, (9.0, 2.6, 0.45, 1.0), 0.6)


AIR = """
struct Air
{
    // Whole numbers go into the sine, so neighbours agree to the last digit about the corner they share, whatever order
    // the graphics card adds in. Anything else tears.
    float4 dice(float2 cell) { return frac(sin(cell.x + cell.y * 57.0 + float4(0.0, 1.0, 57.0, 58.0)) * 43758.5453); }
    float value(float2 p)
    {
        float2 cell = floor(p), f = p - cell;
        f = f * f * (3.0 - 2.0 * f);
        float4 corner = dice(cell);
        return lerp(lerp(corner.x, corner.y, f.x), lerp(corner.z, corner.w, f.x), f.y);
    }
    float torn(float2 p) { return 0.55 * value(p) + 0.29 * value(p * 2.1 + 7.3) + 0.16 * value(p * 4.3 + 3.1); }
};
Air air;
"""


def build_flame(material):
    """A sheet of fire that faces the eye. It is torn by noise that rises through it, dark where it is thin, with sparks above."""
    unlit(material, unreal.BlendMode.BLEND_ADDITIVE)
    code = AIR + """
float seed = floor(Share * 64.0) * 1.7;
float clock = fmod(Clock, 600.0) * lerp(0.85, 1.15, Share) + seed;
float x = Card.x * 2.0 - 1.0, y = 1.0 - Card.y;
// The whole flame sways more the higher it gets.
float bent = x + (air.value(float2(y * 1.7 - clock * 1.3, seed)) - 0.5) * 0.9 * y + (Share - 0.5) * 0.35 * y;
// Licks are drawn out along their way up, and pushed about by slower air.
float coarse = air.torn(float2(bent * 3.1 + seed, y * 1.5 - clock * 1.7));
float fine = air.torn(float2(bent * 8.0 - seed + 1.6 * coarse, y * 3.2 - clock * 2.9));
float tall = 0.66 + 0.6 * (air.value(float2(bent * 3.4 + seed, clock * 1.2)) - 0.5);
float wide = 0.66 * sqrt(saturate(1.0 - y / tall)) * smoothstep(-0.10, 0.10, y);
float foot = 0.02 + 0.10 * bent * bent + 0.05 * air.value(float2(bent * 6.0, clock * 1.6)); // it does not stand on a line
float body = wide - abs(bent) * 0.95;
float heat = saturate((body + (coarse - 0.55) * (0.5 + 1.9 * y) + (fine - 0.5) * (0.35 + 0.5 * y)) * 1.7);
heat *= smoothstep(foot - 0.02, foot + 0.09, y) * smoothstep(1.0, 0.8, abs(x)) * smoothstep(1.0, 0.85, y);
// Soot shows between the licks: only the middle of the foot is really yellow, and nothing is white.
float core = smoothstep(0.35, 0.95, heat) * (1.0 - 0.75 * y);
float3 tone = lerp(float3(0.30, 0.030, 0.002), float3(1.0, 0.27, 0.022), smoothstep(0.05, 0.5, heat));
tone = lerp(tone, float3(1.4, 0.56, 0.095), core);
float3 look = tone * smoothstep(0.02, 0.5, heat) * lerp(0.35, 1.2, fine * fine * 1.7);
// Sparks ride up faster than the flame and go out on the way.
float2 grid = float2(x * 7.0 + 0.8 * sin(y * 5.0 + clock), y * 8.0 - clock * 3.4);
float2 cell = floor(grid);
float4 lots = air.dice(cell + floor(Share * 64.0));
float lot = lots.x;
float2 spot = grid - cell - 0.5 - 0.3 * (frac(lots.yz * 97.0) - 0.5);
look += float3(2.4, 0.75, 0.10) * step(0.90, lot) * smoothstep(0.10, 0.02, length(spot * float2(1.0, 0.55))) * smoothstep(0.15, 0.4, y) * smoothstep(1.0, 0.6, y) * smoothstep(0.85, 0.5, abs(x));
return look * Color * Behind;
"""
    look = custom(material, -400, 0, code, FLOAT3,
                  Color=colour(material, -800, -200, (4.0, 4.0, 4.0, 1.0)),
                  Share=node(material, unreal.MaterialExpressionPerInstanceRandom, -800, 0),
                  Clock=node(material, unreal.MaterialExpressionTime, -800, 80),
                  Card=node(material, unreal.MaterialExpressionTextureCoordinate, -800, 160),
                  Behind=node(material, unreal.MaterialExpressionDepthFade, -800, 260, opacity_default=1.0, fade_distance_default=25.0))
    LIB.connect_material_property(look, "", PROP.MP_EMISSIVE_COLOR)


def build_plume(material):
    """The smoke of one fire on one card that faces the eye, lit from below by the air. In the open it leans with the wind
    and thins out. In a room, whose card is lower than five metres, it spreads under the ceiling instead."""
    unlit(material, unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    code = AIR + """
float share = floor(Share * 64.0) / 64.0, seed = share * 109.0;
float high = 100.0 * length(AxisY); // of the card, cm
float room = step(1.0, high) * step(high, 500.0);
float x = Card.x * 2.0 - 1.0, up = 1.0 - Card.y;
float clock = fmod(Clock, 900.0);
float lean = AxisX.x / max(length(AxisX), 0.0001); // the wind blows along X, whichever side one looks from
float middle = lerp(0.42 * lean * up * up, 0.0, room) + 0.05 * sin(up * 9.0 - clock * 0.7 + seed) * up;
float spread = lerp(lerp(0.10, 0.50, sqrt(up)), 0.16 + 0.2 * up + 0.62 * smoothstep(0.72, 0.98, up), room);
float2 p = float2((x - middle) * 2.6, up * lerp(6.5, 3.0, room) - clock * lerp(0.42, 0.55, room)) + seed;
float warp = air.value(p * 0.9 + float2(3.7, clock * 0.05));
p += 0.7 * (warp - 0.5);
float puff = 0.52 * air.value(p) + 0.30 * air.value(p * 2.1 + 5.2) + 0.18 * air.value(p * 4.4 + 9.1);
float off = (x - middle) / spread;
float cover = smoothstep(0.05, 0.62, puff + 0.22 - 0.60 * off * off);
cover *= smoothstep(0.03, 0.16, up) * smoothstep(1.0, 0.8, abs(x)) * lerp(1.0 - smoothstep(0.45, 1.0, up), smoothstep(1.0, 0.94, up) * 0.75, room);
// Nobody gets a wall in the face who walks through it.
cover = saturate(cover * Opacity * Near * Behind);
float flicker = 0.82 + 0.12 * sin(clock * 7.0 + seed) + 0.08 * sin(clock * 17.3 + seed * 3.0);
// Billows catch the fire on the side that faces down to it. The rest is soot against the sky.
float lower = air.value(p + float2(0.0, 0.28));
float facing = saturate(0.45 + 1.9 * (puff - lower));
float3 hot = float3(1.0, 0.30, 0.055) * flicker * exp(-up * lerp(4.6, 2.2, room)) * (0.12 + facing * facing);
float3 smoke = Color * (0.45 + 1.1 * puff) + hot * Heat;
// Embers ride in it, and go out on the way.
float2 grid = float2(x * 11.0 + 1.2 * sin(up * 7.0 + clock * 0.6), up * lerp(17.0, 6.0, room) - clock * lerp(1.1, 0.9, room));
float2 cell = floor(grid);
float4 lots = air.dice(cell + floor(Share * 64.0));
float lot = lots.x;
float2 spot = grid - cell - 0.5 - 0.5 * (frac(lots.yz * 97.0) - 0.5);
float ember = step(0.93, lot) * smoothstep(0.075, 0.02, length(spot)) * smoothstep(0.75, 0.15, up) * smoothstep(1.25, 0.5, abs(off)) * Near;
return float4(smoke * cover + float3(2.2, 0.62, 0.08) * ember, cover);
"""
    depth = node(material, unreal.MaterialExpressionPixelDepth, -1200, 500)
    position = node(material, unreal.MaterialExpressionWorldPosition, -1700, 700)
    look = custom(material, -400, 0, code, FLOAT4,
                  Color=colour(material, -800, -300, (0.016, 0.0155, 0.015, 1.0)),
                  Card=node(material, unreal.MaterialExpressionTextureCoordinate, -800, -120),
                  Share=node(material, unreal.MaterialExpressionPerInstanceRandom, -800, -40),
                  Clock=node(material, unreal.MaterialExpressionTime, -800, 40),
                  Near=ramp(material, -900, 500, depth, *between(70.0, 320.0)),
                  Behind=node(material, unreal.MaterialExpressionDepthFade, -800, 600, opacity_default=1.0, fade_distance_default=60.0),
                  Heat=scalar(material, -800, 120, "Heat", 0.55), Opacity=scalar(material, -800, 200, "Opacity", 0.85),
                  **{name: pin for name, pin in box_inputs(material, -1500, 700, position).items() if name in ("AxisX", "AxisY")})
    LIB.connect_material_property(mask(material, -150, 0, look, r=True, g=True, b=True), "", PROP.MP_EMISSIVE_COLOR)
    LIB.connect_material_property(mask(material, -150, 120, look, a=True), "", PROP.MP_OPACITY)


def build_pall(material):
    """The smoke of a whole city, hanging over it as one sheet: black where nothing burns, and lit from below where something
    does. Opaque, so it costs a sky and nothing on top. PeakSkyline.cpp tells it where the fires are."""
    unlit(material)
    material.set_editor_property("two_sided", True)
    fires = range(9)
    code = AIR + """
float2 at = (Card - 0.5) * Size; // metres from the middle of the sheet
float2 p = at / 310.0 + float2(fmod(Clock, 36000.0) * -0.004, 0.0) + 200.0;
p += 0.9 * (float2(air.value(p * 0.8 + 3.1), air.value(p * 0.8 + 41.7)) - 0.5);
float distant = saturate(length(at) / 2600.0); // small billows go first, or they flicker
float puff = 0.52 * air.value(p) + 0.30 * air.value(p * 2.2 + 5.2) + (0.18 * lerp(air.value(p * 4.9 + 9.1), 0.5, distant));
float hang = smoothstep(0.30, 0.72, puff); // how low the smoke hangs there, and so how much light it gets
float glow = 0.0;
""" + "".join(f"""{{ float2 away = (at - Fire{n}.xy) / Fire{n}.z; float reach = 1.0 / (1.0 + dot(away, away)); glow += Fire{n}.w * reach * reach; }}
""" for n in fires) + """
// The haze in front swallows what is low over the horizon, but far fires still shine through it: this gives back most of it.
float slant = sqrt(810000.0 + dot(at, at)) / 900.0;
glow *= min(exp(0.36 * (slant - 1.0)), 9.0);
float flicker = 0.93 + 0.05 * sin(Clock * 2.3) + 0.02 * sin(Clock * 7.1);
float2 burst = (at - FlashAt.xy) / 520.0;
float3 look = Color * (0.45 + 1.1 * hang) + Warm * glow * flicker * (0.10 + 1.25 * hang * hang);
return look + float3(0.62, 0.72, 0.85) * FlashAt.z * (0.12 + hang) / (1.0 + dot(burst, burst));
"""
    look = custom(material, -400, 0, code, FLOAT3,
                  Color=colour(material, -800, -300, (0.012, 0.0135, 0.0145, 1.0)),
                  Warm=node(material, unreal.MaterialExpressionVectorParameter, -800, -180,
                            parameter_name="Warm", default_value=unreal.LinearColor(0.34, 0.112, 0.03, 1.0)),
                  Card=node(material, unreal.MaterialExpressionTextureCoordinate, -800, -60),
                  Clock=node(material, unreal.MaterialExpressionTime, -800, 0),
                  Size=scalar(material, -800, 60, "Size", 16000.0),
                  FlashAt=node(material, unreal.MaterialExpressionVectorParameter, -800, 120,
                               parameter_name="FlashAt", default_value=unreal.LinearColor(0.0, 0.0, 0.0, 0.0)),
                  **{f"Fire{n}": whole_vector(material, -1000, 200 + 120 * n, f"Fire{n}", (0.0, 0.0, 300.0, 0.0)) for n in fires})
    LIB.connect_material_property(look, "", PROP.MP_EMISSIVE_COLOR)


def build_smoke(material):
    build_blob(material, unreal.BlendMode.BLEND_TRANSLUCENT, (0.02, 0.022, 0.022, 1.0), 0.55, soft_against_walls=True)


def unlit(material, blend_mode=None):
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    if blend_mode is not None:
        material.set_editor_property("blend_mode", blend_mode)
        material.set_editor_property("two_sided", True)


def build_lit_pane(material):
    """Lamps, lit windows and screens. No two are equally bright. Windows have a blind, a curtain or a frame, screens a dim
    picture: a white one would be the brightest thing in a dark room."""
    unlit(material)
    code = """
float share = floor(Share * 64.0) / 64.0;
float light = lerp(0.6, 1.25, share);
float3 size = 100.0 * float3(length(AxisX), length(AxisY), length(AxisZ));
float wide = max(size.x, size.y);
if (abs(Facing.z) < 0.6 && min(size.x, size.y) < 1.7 && size.z > 18.0 && size.z < 62.0 && wide > 28.0 && wide < 130.0)
{
    float2 at = saturate(Card);
    float row = floor(at.y * 22.0);
    float text = step(frac(at.y * 22.0), 0.45) * step(0.24, at.x) * step(at.x, 0.3 + 0.62 * frac(sin(row * 12.9898 + share * 9.0) * 43758.5453)) * step(0.14, at.y);
    float3 shown = float3(0.10, 0.13, 0.17) + 0.16 * text;
    shown = at.x < 0.2 ? float3(0.05, 0.07, 0.10) : shown;
    shown = at.y < 0.09 ? float3(0.06, 0.12, 0.2) : shown;
    return shown * lerp(0.8, 1.2, share);
}
if (abs(Facing.z) < 0.5)
{
    float bar = share > 0.5 ? smoothstep(0.03, 0.05, abs(Card.x - 0.5)) : 1.0;
    float curtain = share < 0.3 ? 0.75 + 0.25 * sin(Card.x * 40.0) : 1.0;
    light *= lerp(0.35, 1.0, bar) * curtain * lerp(1.1, 0.7, Card.y);
}
return Color * light;
"""
    look = custom(material, -400, 0, code, FLOAT3,
                  Color=colour(material, -800, -200, (1.5, 1.35, 1.05, 1.0)),
                  Share=node(material, unreal.MaterialExpressionPerInstanceRandom, -800, 0),
                  Facing=node(material, unreal.MaterialExpressionVertexNormalWS, -800, 120),
                  Card=node(material, unreal.MaterialExpressionTextureCoordinate, -800, 240),
                  **box_inputs(material, -1200, 400, node(material, unreal.MaterialExpressionWorldPosition, -1400, 400)))
    LIB.connect_material_property(look, "", PROP.MP_EMISSIVE_COLOR)


def build_city(material):
    """The buildings behind the arena: a silhouette in moonlight with windows in it. Unlit, so it costs no light pass."""
    unlit(material)
    code = """
float share = floor(Share * 64.0) / 64.0;
float3 body = Color * (float3(0.11, 0.145, 0.16) + float3(0.22, 0.31, 0.345) * saturate(dot(Facing, float3(-0.522, -0.668, 0.530)))) * lerp(0.6, 1.3, share);
if (Facing.z > 0.6)
{
    return body;
}
float2 size = float2(310.0, 350.0);
bool sideways = abs(Facing.x) > abs(Facing.y);
float2 at = float2(sideways ? Place.y : Place.x, Place.z) / size;
float2 cell = floor(at);
float2 inside = at - cell;
float2 wide = max(Pixel / size, 0.0001);
// How much of the pixel the pane covers. Far away, where pixels are larger than windows, all of it turns into an even shimmer.
float2 cover = saturate((min(inside + wide * 0.5, float2(0.82, 0.74)) - max(inside - wide * 0.5, float2(0.18, 0.28))) / wide);
float pane = cover.x * cover.y;
float distant = smoothstep(0.5, 1.3, wide.y);
float dice = frac(sin(dot(cell, float2(12.9898, 78.233)) + share * 40.0 + (sideways ? 3.0 : 0.0)) * 43758.5453);
float kind = frac(dice * 997.0);
float3 tone = lerp(Window, float3(0.75, 0.95, 1.0) * dot(Window, float3(0.4, 0.4, 0.2)), step(0.8, kind) * (1.0 - Fire));
float burn = lerp(1.0, 0.6 + 0.4 * sin(Clock * (5.0 + 6.0 * kind) + kind * 40.0), Fire);
float lit = lerp(step(dice, Lit) * pane * (0.4 + kind), Lit * 0.27, distant);
float3 result = body * (1.0 - 0.45 * pane * (1.0 - distant)) + tone * lit * burn;
// Streets on fire light the walls from below.
return result + Window * Fire * 0.10 * exp(-max(Place.z, 0.0) / 1600.0);
"""
    position = node(material, unreal.MaterialExpressionWorldPosition, -1900, 100)
    look = custom(material, -400, 0, code, FLOAT3,
                  Color=colour(material, -800, -300, (0.1, 0.1, 0.1, 1.0)),
                  Window=node(material, unreal.MaterialExpressionVectorParameter, -800, -120,
                              parameter_name="Window", default_value=unreal.LinearColor(1.3, 0.75, 0.32, 1.0)),
                  Lit=scalar(material, -800, 60, "Lit", 0.1),
                  Fire=scalar(material, -800, 140, "Fire", 0.0),
                  Share=node(material, unreal.MaterialExpressionPerInstanceRandom, -800, 220),
                  Clock=node(material, unreal.MaterialExpressionTime, -800, 300),
                  Facing=node(material, unreal.MaterialExpressionVertexNormalWS, -800, 380),
                  Place=place_for_code(material, -1700, 100, position),
                  Pixel=times(material, -800, 560, node(material, unreal.MaterialExpressionPixelDepth, -1000, 560), const_b=0.002))
    LIB.connect_material_property(look, "", PROP.MP_EMISSIVE_COLOR)


def build_column(material):
    """A smoke column with the glow of its fire, on one card: both at once cost one layer instead of two."""
    unlit(material, unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    code = """
float up = saturate((Place.z - BaseZ) / Height);
float x = Card.x * 2.0 - 1.0;
float middle = Lean * 0.5 * up * sqrt(up);
float spread = lerp(0.10, 0.44, sqrt(up));
float2 p = float2((x - middle) * 3.2, up * 9.0 - Clock * 0.10) + Seed;
float puff = 0.0;
float weight = 0.55;
for (int octave = 0; octave < 3; octave++)
{
    float2 cell = floor(p);
    float2 f = p - cell;
    f = f * f * (3.0 - 2.0 * f);
    float2 next = cell + 1.0; // computed the same way in both cells that share a corner, or a seam shows
    float4 dice = frac(sin(float4(cell.x, next.x, cell.x, next.x) * 12.9898 + float4(cell.y, cell.y, next.y, next.y) * 78.233) * 43758.5453);
    puff += weight * lerp(lerp(dice.x, dice.y, f.x), lerp(dice.z, dice.w, f.x), f.y);
    weight *= 0.5;
    p = p * 2.03 + 17.3;
}
float off = (x - middle) / spread;
float cover = smoothstep(0.0, 0.45, puff + 0.12 - 0.62 * off * off) * (1.0 - smoothstep(0.55, 1.0, up)) * smoothstep(1.0, 0.85, abs(x)) * Opacity;
float flicker = 0.85 + 0.1 * sin(Clock * 7.0 + Seed) + 0.05 * sin(Clock * 17.0 + Seed * 3.0);
float3 hot = float3(1.0, 0.34, 0.07) * Heat * flicker;
float3 smoke = Color * (0.5 + puff) + hot * (0.2 + puff * puff * 1.8) * exp(-up * 9.0) * 1.2;
smoke += float3(0.75, 0.85, 1.0) * Flash * (0.15 + puff * puff) * exp(-up * 2.0);
float2 glow = float2(x * 2.6, up * 6.0);
float edge = 1.0 - x * x;
return float4(smoke * cover + hot * 0.55 * exp(-dot(glow, glow)) * edge * edge, cover);
"""
    position = node(material, unreal.MaterialExpressionWorldPosition, -1900, 100)
    look = custom(material, -400, 0, code, FLOAT4,
                  Color=colour(material, -800, -300, (0.012, 0.014, 0.015, 1.0)),
                  Card=node(material, unreal.MaterialExpressionTextureCoordinate, -800, -120),
                  Place=place_for_code(material, -1700, 100, position),
                  Clock=node(material, unreal.MaterialExpressionTime, -800, 0),
                  **{name: scalar(material, -800, 80 + 80 * index, name, default) for index, (name, default) in enumerate((
                      ("BaseZ", 0.0), ("Height", 40000.0), ("Lean", 0.6), ("Seed", 0.0), ("Heat", 1.0), ("Flash", 0.0), ("Opacity", 0.9)))})
    LIB.connect_material_property(mask(material, -150, 0, look, r=True, g=True, b=True), "", PROP.MP_EMISSIVE_COLOR)
    LIB.connect_material_property(mask(material, -150, 120, look, a=True), "", PROP.MP_OPACITY)


def build_horizon(material):
    """Light in the haze above something that burns or flashes. The engine's fog would hide it, and it is that fog."""
    unlit(material, unreal.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property("use_translucency_vertex_fog", False)
    code = """
float2 at = float2(Card.x * 2.0 - 1.0, saturate((Place.z - BaseZ) / Height));
float edge = saturate(1.0 - at.x * at.x);
return Color * edge * edge * exp(-at.y * 4.5) * saturate((1.0 - at.y) * 3.0);
"""
    position = node(material, unreal.MaterialExpressionWorldPosition, -1900, 100)
    look = custom(material, -400, 0, code, FLOAT3,
                  Color=colour(material, -800, -200, (0.12, 0.04, 0.01, 1.0)),
                  Card=node(material, unreal.MaterialExpressionTextureCoordinate, -800, 0),
                  Place=place_for_code(material, -1700, 100, position),
                  BaseZ=scalar(material, -800, 160, "BaseZ", 0.0),
                  Height=scalar(material, -800, 240, "Height", 40000.0))
    LIB.connect_material_property(look, "", PROP.MP_EMISSIVE_COLOR)


def build_blink(material):
    """Hazard lights. Each car keeps its own time, and the processor has nothing to do with it."""
    unlit(material)
    look = custom(material, -400, 0, "return Color * step(frac(Clock * 1.4 + floor(Share * 64.0) / 64.0), 0.5);", FLOAT3,
                  Color=colour(material, -800, -100, (3.0, 1.1, 0.1, 1.0)),
                  Clock=node(material, unreal.MaterialExpressionTime, -800, 100),
                  Share=node(material, unreal.MaterialExpressionPerInstanceRandom, -800, 200))
    LIB.connect_material_property(look, "", PROP.MP_EMISSIVE_COLOR)


def version_of(material):
    """Materials from before versions were kept have no tag and count as the first."""
    tag = str(unreal.EditorAssetLibrary.get_metadata_tag(material, VERSION_TAG))
    return int(tag) if tag.isdigit() else 1


def clear(material):
    """Empties a material for rebuilding, keeping the asset and so everything that points to it."""
    for _ in range(20):  # a single call can leave some behind
        if LIB.get_num_material_expressions(material) == 0:
            return
        LIB.delete_all_material_expressions(material)
    raise RuntimeError("old nodes could not be removed")


# Raise a version to replace the materials that older copies of this script left on someone's disk.
MATERIALS = (
    ("M_Surface", 6, build_surface),
    ("M_Body", 6, build_body),
    ("M_Gun", 2, build_gun),
    ("M_Concrete", 4, build_concrete),
    ("M_Break", 1, build_break),
    ("M_Plaster", 3, build_plaster),
    ("M_Wood", 6, build_wood),
    ("M_Metal", 3, build_metal),
    ("M_Fabric", 4, build_fabric),
    ("M_Tiles", 1, build_tiles),
    ("M_Paint", 1, build_paint),
    ("M_Glass", 2, build_glass),
    ("M_Blood", 2, build_blood),
    ("M_Stain", 6, build_stain),
    ("M_Hole", 3, build_hole),
    ("M_Flash", 1, build_flash),
    ("M_Glow", 1, build_glow),
    ("M_Fire", 1, build_fire),
    ("M_Flame", 2, build_flame),
    ("M_Plume", 1, build_plume),
    ("M_Pall", 1, build_pall),
    ("M_Smoke", 2, build_smoke),
    ("M_LitPane", 2, build_lit_pane),
    ("M_City", 2, build_city),
    ("M_Column", 1, build_column),
    ("M_Horizon", 1, build_horizon),
    ("M_Blink", 1, build_blink),
)


def make(material, path, version, build):
    material.set_editor_property("used_with_instanced_static_meshes", True)
    try:
        material.set_editor_property("used_with_static_mesh", True)
    except Exception:  # older engines have no such switch and need none
        pass
    build(material)
    errors = LIB.recompile_material(material)
    if errors:
        raise RuntimeError("; ".join(str(error) for error in errors))
    unreal.EditorAssetLibrary.set_metadata_tag(material, VERSION_TAG, str(version))
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"Peak: created {path}, version {version}")


def allow_nanite(path):
    """Nanite draws a mesh in plain grey when its material lacks this flag. It cannot draw what one sees through."""
    material = unreal.EditorAssetLibrary.load_asset(path)
    if not material or material.get_editor_property("used_with_nanite"):
        return
    if material.get_editor_property("blend_mode") not in (unreal.BlendMode.BLEND_OPAQUE, unreal.BlendMode.BLEND_MASKED):
        return
    material.set_editor_property("used_with_nanite", True)
    LIB.recompile_material(material)
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"Peak: {path} can be drawn by Nanite")


def build_mesh(mesh, with_nanite):
    """Builds a mesh that PeakBake has described. The simple copy that rays and Lumen meet keeps every triangle: ours are few."""
    tools = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    settings = tools.get_nanite_settings(mesh)
    settings.set_editor_property("enabled", with_nanite)
    settings.set_editor_property("fallback_target", unreal.NaniteFallbackTarget.PERCENT_TRIANGLES)
    settings.set_editor_property("fallback_percent_triangles", 1.0)
    settings.set_editor_property("fallback_relative_error", 0.0)
    tools.set_nanite_settings(mesh, settings, True)  # this builds it


BLOCK_VERSION = 1


def bake():
    """The cube of the city and every generated prop, as assets. The game builds the props itself when these are missing, but
    then Lumen does not see them."""
    assets = unreal.EditorAssetLibrary
    path = f"{FOLDER}/SM_Block"
    if not assets.does_asset_exist(path) or str(assets.get_metadata_tag(assets.load_asset(path), VERSION_TAG)) != str(BLOCK_VERSION):
        if assets.does_asset_exist(path):
            assets.delete_asset(path)
        block = unreal.PeakBake.make_block()
        build_mesh(block, True)
        assets.set_metadata_tag(block, VERSION_TAG, str(BLOCK_VERSION))
        assets.save_loaded_asset(block, False)
        unreal.log(f"Peak: created {path}")

    count, wanted, made = unreal.PeakBake.prop_count(), set(), 0
    with unreal.ScopedSlowTask(count, "Building the props of the city") as task:
        task.make_dialog(False)
        for kind in range(count):
            task.enter_progress_frame(1)
            path = unreal.PeakBake.prop_path(kind)
            wanted.add(path)
            if assets.does_asset_exist(path):
                continue
            try:
                mesh = unreal.PeakBake.make_prop(kind)
                if mesh:
                    build_mesh(mesh, unreal.PeakBake.takes_nanite(kind))
                    assets.save_loaded_asset(mesh, False)
                    made += 1
            except Exception as error:  # the game builds this one itself
                unreal.log_warning(f"Peak: could not bake prop {kind}: {error}")
    if made:
        unreal.log(f"Peak: baked {made} of {count} props")
    # The name says which shape an asset was made from, so nobody asks for the old ones again.
    for found in assets.list_assets(f"{FOLDER}/Shapes", False):
        if found.split(".")[0] not in wanted:
            assets.delete_asset(found)


def prepare_for_nanite():
    for name, _, _ in MATERIALS:
        try:
            allow_nanite(f"{FOLDER}/{name}")
        except Exception as error:
            unreal.log_warning(f"Peak: {name} stays without Nanite: {error}")
    try:
        bake()
    except Exception as error:
        unreal.log_warning(f"Peak: walls and props stay without Nanite: {error}")


def main():
    global own_space
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    for name, version, build in MATERIALS:
        path = f"{FOLDER}/{name}"
        try:
            if unreal.EditorAssetLibrary.does_asset_exist(path):
                material = unreal.EditorAssetLibrary.load_asset(path)
                if version_of(material) >= version:
                    continue
                clear(material)
            else:
                material = tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
            own_space = True
            try:
                make(material, path, version, build)
            except Exception as error:
                unreal.log_warning(f"Peak: {path} is made without worn edges: {error}")
                own_space = False
                clear(material)
                make(material, path, version, build)
        except Exception as error:  # the game still runs on its fallback material
            unreal.EditorAssetLibrary.delete_asset(path)
            unreal.log_warning(f"Peak: could not create {path}: {error}")


# "UnrealEditor.exe -game" runs this file too, and the asset functions crash there.
if unreal.is_editor():
    main()
    prepare_for_nanite()
    try:
        import peak_fire
        peak_fire.prepare()
    except Exception as error:  # the game then draws its fires with M_Flame and M_Plume
        unreal.log_warning(f"Peak: the burnt fires are not imported: {error}")
