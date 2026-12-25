"""What furniture, doors, panelling, pipes and broken walls are made of: photographs on the shapes that the game builds by itself.

    M_Wood      veneer: oak, or walnut where the colour is a dark one
    M_Metal     brushed steel
    M_Fabric    a coarse weave
    M_Concrete  worn concrete
    M_Break     where it broke: gravel in cement
    M_Plastic   moulded plastic, enamel and china

The shapes of Core/PropModels.h have no coordinates for a picture. So it is laid on them from their sides, in centimetres along
their own axes: nothing swims, and nothing is stretched with them. Where a shape is round, one side fades into the next. In place
of coordinates they say how long, wide and high each part is (PartOf in PropModels.h). Grain and brushing follow the longer way of
a part, upright where it is a panel, and every part and every instance is cut from another place of the photograph.

The photographs are those of the walls and floors in Assets/manifest/surfaces.json, so they cost no memory of their own. The mean
colour is the one that the game sets as Color, whatever the photograph has. A flat side costs three reads of pictures and one for
its dirt, a round one six.

Unreal runs this code, and so do Assets/render/shaders.py and the preview of the city. On Low the recipes of init_unreal.py stay as
they are, and also until peak_assets.py has brought the pictures in. peak_shine.py makes the nodes, and lends the code its chance.
"""
import functools
import json
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
ROLES = {"Color": "color", "Normal": "normal", "Orm": "orm"}
SETS = {  # the surface in surfaces.json, one repeat in centimetres, the mean colour (linear) and roughness, and whether the grain runs along its width
    "Oak": ("WoodFloor", 183.0, (0.3604, 0.2117, 0.0988), 0.53, False),
    "Walnut": ("Wood", 120.0, (0.2557, 0.143, 0.082), 0.576, False),
    "Steel": ("BrushedMetal", 60.0, (0.2886, 0.2991, 0.314), 0.469, True),
    "Weave": ("Fabric", 36.0, (0.113, 0.1109, 0.1125), 0.728, False),
    "Worn": ("DarkConcrete", 190.0, (0.0931, 0.0948, 0.0891), 0.541, False),
    "Gravel": ("Rubble", 90.0, (0.3593, 0.293, 0.2494), 0.895, False),
}
PICTURES = {f"{name}{role}": (SETS[name][0], kind) for name in SETS for role, kind in ROLES.items()}
PICTURES["Skin"] = ("Plaster", "detail")  # paint from close by: its relief, and in blue lighter and darker, all around the middle


@functools.lru_cache(None)
def entries():
    return {entry["id"].split("/")[1]: entry for entry in json.loads((ROOT / "Assets" / "manifest" / "surfaces.json").read_text(encoding="utf-8"))}


def file_of(name):
    """The file of a picture, and the largest size it is imported with."""
    surface, role = PICTURES[name]
    entry = entries()[surface]
    path = entry["materials"]["surface"][role]
    file = next(file for file in entry["files"] if file["path"] == path)
    return ROOT / "Assets" / ("Downloaded" if "url" in file else "Built") / path, 0 if role == "detail" else entry.get("max_texture", 0)


# Where a point lies on its thing, in centimetres, and how large the part is that it belongs to. All of it along the thing's own axes.
OWN = """
float3 scale = float3(length(AxisX), length(AxisY), length(AxisZ));
float3 ux = AxisX / max(scale.x, 0.0001), uy = AxisY / max(scale.y, 0.0001), uz = AxisZ / max(scale.z, 0.0001);
float3 p = Inside * scale;
float3 n = float3(dot(Facing, ux), dot(Facing, uy), dot(Facing, uz)), e = float3(dot(Eye, ux), dot(Eye, uy), dot(Eye, uz));
float3 part = (Cube > 0.5 ? float3(1.0, 1.0, 1.0) : float3(exp2(Part.x), exp2(Part.y), 1.0)) * scale;
float number = floor(Share * 512.0) + floor(Part.x * 16.0 + 0.5) * 7.0 + floor(Part.y * 16.0 + 0.5) * 131.0;
float4 lots = chance.dice(number * 3.0 + 5.0), more = chance.dice(floor(Share * 512.0) * 3.0 + 911.0); // of this part, of the whole thing
float side = 1.0 - saturate(dot(n, e));
// What a pixel covers here, one way and the other. The pictures are read with it, so they stay sharp also where one looks along them.
float3 broad = cross(n, e);
broad = dot(broad, broad) > 0.0001 ? normalize(broad) : normalize(cross(n, abs(n.z) < 0.9 ? float3(0.0, 0.0, 1.0) : float3(1.0, 0.0, 0.0)));
float3 deep = cross(n, broad) * (0.6 * Pixel / max(1.0 - side, 0.1));
broad *= 0.6 * Pixel;
"""

# The photographs from up to three sides. READ gives texel, bent and orm at the coordinates at, which change by dx and dy.
LAID = """
float3 weigh = n * n;
weigh *= weigh;
weigh *= weigh;
weigh /= weigh.x + weigh.y + weigh.z;
float3 tone = float3(0.0, 0.0, 0.0), bump = float3(0.0, 0.0, 0.0);
float dull = 0.0, open = 0.0, whole = 0.0;
[loop] for (int k = 0; k < 3; ++k)
{
    float much = k == 0 ? weigh.x : k == 1 ? weigh.y : weigh.z;
    [branch] if (much > 0.03)
    {
        float3 a = k == 0 ? float3(0.0, 1.0, 0.0) : float3(1.0, 0.0, 0.0), b = k == 2 ? float3(0.0, 1.0, 0.0) : float3(0.0, 0.0, 1.0);
        bool upright = dot(part, b) > dot(part, a) * (k == 2 ? 1.0 : 0.45);
        float3 along = upright ? b : a, across = upright ? a : b;
        float2 at = float2(dot(p, across), dot(p, along)) / TILE + lots.xy + float(k) * 0.37;
        float2 dx = float2(dot(broad, across), dot(broad, along)) / TILE, dy = float2(dot(deep, across), dot(deep, along)) / TILE;
        float3 texel, bent, orm;
READ
        tone += texel * much;
        bump += (across * bent.x + along * bent.y) * much;
        dull += orm.g * much;
        open += orm.r * much;
        whole += much;
    }
}
tone /= whole;
bump /= whole;
dull /= whole;
Open = open / whole;
// What hands and rags leave: dust in streaks, wiped arcs, grease.
float2 flat = weigh.z > 0.5 ? p.xy : float2(weigh.x > weigh.y ? p.y : p.x, p.z);
float4 smudge = Texture2DSampleLevel(Smudges, SmudgesSampler, float2(flat.x, -flat.y) / 96.0 + more.xy, log2(max(Pixel * 1024.0 / 96.0, 1.0)));
float dust = smudge.r * smudge.r;
"""

# Nothing is quite flat, or a lamp would draw a perfect circle on it.
END = """
float lag = dot(p, float3(0.031, -0.023, 0.038)) + number;
bump += 0.004 * cos(dot(p, float3(0.071, 0.087, 0.061)) + 1.7 * sin(lag)) * float3(0.7, -0.6, 0.65);
float3 own = normalize(n + bump);
Bend = normalize(ux * own.x + uy * own.y + uz * own.z);
"""


def read(name):
    """HLSL that reads one set of photographs. Colour and roughness come out around 1, to be multiplied with the wanted ones."""
    _, _, mean, rough, wide = SETS[name]

    def place(role):
        return f"{name}{role}.SampleGrad({name}{role}Sampler, {'at.yx, dx.yx, dy.yx' if wide else 'at, dx, dy'})"
    turned = "bent = bent.yxz; " if wide else ""
    return (f"texel = {place('Color')}.rgb / float3({mean[0]}, {mean[1]}, {mean[2]}); "
            f"bent = UnpackNormalMap({place('Normal')}).xyz; {turned}orm = {place('Orm')}.rgb / float3(1.0, {rough}, 1.0);")


def laid(reading, tile):
    return OWN + LAID.replace("READ", "        " + reading).replace("TILE", tile)


WOOD = """
bool dark = dot(Color, float3(0.333, 0.333, 0.333)) < 0.14;
""" + laid(f"[branch] if (dark) {{ {read('Walnut')} }} else {{ {read('Oak')} }}", f"(dark ? {SETS['Walnut'][1]} : {SETS['Oak'][1]})") + """
// The sheets in the photographs are even ones. The walnut of a joiner is livelier, and no two parts are quite the same.
tone = max(float3(1.0, 1.0, 1.0) + (tone - 1.0) * (dark ? 1.45 : 1.1), float3(0.15, 0.15, 0.15));
Base = Color * tone * lerp(0.90, 1.10, lots.z) * lerp(0.94, 1.06, more.z);
Base = lerp(Base, float3(0.30, 0.28, 0.25), 0.22 * dust * smoothstep(0.6, 0.95, Facing.z));
Rough = saturate(Roughness * dull + 0.10 * (smudge.g - 0.3) + 0.14 * smudge.b + 0.12 * dust);
Metal = 0.0;
Shine = 0.5;
bump *= 1.4;
""" + END

METAL = laid(read("Steel"), str(SETS["Steel"][1])) + """
Base = Color * tone * lerp(0.93, 1.07, more.z);
Base = lerp(Base, float3(0.20, 0.185, 0.165), 0.30 * dust);
Rough = saturate(Roughness * dull + 0.12 * (smudge.g - 0.3) + 0.16 * smudge.b + 0.2 * dust);
Metal = Metallic * (1.0 - 0.5 * dust);
Shine = 0.5;
""" + END

FABRIC = laid(read("Weave"), str(SETS["Weave"][1])) + """
tone = float3(1.0, 1.0, 1.0) + (tone - 1.0) * 0.55; // tablecloths and curtains are finer than the cloth in the photograph
// Loose fibres catch the light along the outline.
Base = Color * tone * lerp(0.92, 1.08, more.z) * (1.0 + 0.9 * side * side * side) * (1.0 + 0.10 * (smudge.r - 0.4));
Rough = saturate(Roughness * lerp(1.0, dull, 0.4));
Metal = 0.0;
Shine = 0.2;
bump *= 0.8;
""" + END

STONE = """
Base = Color * tone * lerp(0.92, 1.08, more.z);
Base = lerp(Base, float3(0.30, 0.28, 0.25), 0.5 * smudge.r * smoothstep(0.5, 0.95, Facing.z));
Rough = saturate(max(Roughness, 0.8) * lerp(1.0, dull, 0.5));
Metal = 0.0;
Shine = 0.35;
"""
CONCRETE = laid(read("Worn"), str(SETS["Worn"][1])) + "tone = max(float3(1.0, 1.0, 1.0) + (tone - 1.0) * 1.5, float3(0.2, 0.2, 0.2));" + STONE + "bump *= 1.5;" + END
BREAK = laid(read("Gravel"), str(SETS["Gravel"][1])) + STONE + "bump *= 1.3;" + END

# One picture of paint does for all that is moulded, sprayed or glazed: the skin of an orange, finer the smoother it is.
PLASTIC = laid("float3 skin = Skin.SampleGrad(SkinSampler, at, dx, dy).rgb * 2.0 - 1.0; texel = float3(1.0, 1.0, 1.0) * (1.0 + 0.05 * skin.z); "
               "bent = float3(skin.xy, 1.0); orm = float3(1.0, 1.0 + 0.2 * skin.z, 0.0);", "15.0") + """
Base = Color * tone * (1.0 - 0.10 * smudge.b) * (1.0 + 0.05 * (smudge.r - 0.4));
Base = lerp(Base, float3(0.30, 0.28, 0.25), 0.18 * dust * smoothstep(0.6, 0.95, Facing.z));
Rough = saturate(Roughness * dull + 0.10 * (smudge.g - 0.3) + 0.14 * smudge.b + 0.12 * dust);
Metal = Metallic;
Shine = 0.5;
bump *= 0.16 * smoothstep(0.1, 0.45, Roughness);
""" + END

GIVEN = {"Inside": 3, "AxisX": 3, "AxisY": 3, "AxisZ": 3, "Facing": 3, "Eye": 3, "Pixel": 1, "Share": 1, "Part": 2, "Color": 3, "Roughness": 1, "Metallic": 1, "Cube": 1, "Smudges": 0}
RESULT = {"Base": 3, "Rough": 1, "Metal": 1, "Shine": 1, "Bend": 3, "Open": 1}


def shader(code, *sets):
    return code, {**GIVEN, **{f"{name}{role}": 0 for name in sets for role in (ROLES if name in SETS else ("",))}}, RESULT


SHADERS = {
    "M_Wood": shader(WOOD, "Oak", "Walnut"),
    "M_Metal": shader(METAL, "Steel"),
    "M_Fabric": shader(FABRIC, "Weave"),
    "M_Concrete": shader(CONCRETE, "Worn"),
    "M_Break": shader(BREAK, "Gravel"),
    "M_Plastic": shader(PLASTIC, "Skin"),
}
