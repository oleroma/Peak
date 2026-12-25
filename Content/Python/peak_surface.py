"""M_RealSurface and M_RealStreet: photographed materials on the blocks the city is made of.

The blocks are one cube, instanced and stretched to any size. So the texture can't come from the cube's own coordinates.
It is laid on each face in centimetres along the axes of the block: it keeps its real size, never stretches, tilts with
the leaning tower, and runs on without a break into the next block of the same wall.

No room shows a repeat. A surface without joints is laid twice, each time from another place of the photograph, and slow
waves decide where one of the two takes over from the other. A surface with joints is cut into tiles, boards or panels
(CellX and CellY), and each of them is a piece from another place of the photograph, with its own tone, gloss and tilt. Joints
and edges are drawn by the shader, so they stay sharp at any distance.

Corners are rounded in the shading, chipped and dirty. EdgeCover.h tells which edges of a block are really open, which
run on into another block, and where another block stands on the face. It arrives as per-instance data:
0 to 2 the edges, 3 to 5 the centre of the block along its own axes, 6 how much of the disaster has reached it (Soil.h), 7 how
wet it is. Without them every edge counts as open, everything is dirty and nothing is wet.

Texture samples on r.MaterialQualityLevel 1 (High) and 3 (Epic): 9, or 6 with joints, and up to 10 more within 2 m where a height map gives relief.
On 2 (Medium) 5, on 0 (Low) 2. The street: 13, 6 and 3.

Assets/render runs this very code without Unreal, for looking at the result.
"""
import pathlib

import unreal

BUILT = pathlib.Path(__file__).resolve().parents[2] / "Assets" / "Built" / "Surfaces"
WEAR_MAP = BUILT / "Wear.png"

# What an entry in surfaces.json may set under "look", with what it means and what it is otherwise.
NUMBERS = {
    "TileCm": 200.0,       # from tile_cm
    "Grain": 0.0,          # 1: the texture's grain runs along its width, 2: along its height. It then follows the longer side of a face
    "Mixed": 1.0,          # 0: the photograph is laid once and repeats, for those with lines of their own
    "EdgeCm": 0.35,        # radius of a rounded edge
    "WearCm": 1.2,         # how far chips reach from an open edge
    "Wear": 0.6,           # how much of the edge is chipped, 0 to 1
    "WearRoughness": 0.9,
    "WearMetallic": 0.0,
    "DirtCm": 9.0,         # how far dirt spreads from a corner that something stands in
    "Dirt": 0.5,
    "Dust": 0.5,           # on what faces upwards, where the disaster was
    "Vary": 0.03,          # difference in brightness from block to block
    "Blotches": 0.2,       # difference in brightness within a wall, where the disaster was. An untouched room has a third of it
    "Roughness": 1.0,      # factor on the texture
    "RoughVary": 0.06,     # difference in gloss within a surface
    "Paths": 0.0,          # on floors, where people walk: duller, or below 0 polished
    "Tread": 0.0,          # how much of its brightness a floor loses under shoes and tyres. For what floors and walls are both made of
    "PlainRoughness": 0.8, # used on low, where the texture for it is not read
    "PlainMetallic": 0.0,
    "NormalStrength": 1.0,
    "Unevenness": 0.003,   # how far the whole surface leans in slow waves of half a metre, so that no reflection is a straight line
    "DetailCm": 25.0,      # one repeat of the close-up picture "detail"
    "DetailNormal": 0.5,   # its relief
    "DetailTone": 0.25,    # how much it shows in the colour
    "DetailRough": 0.1,    # and in the gloss
    "ReliefCm": 0.0,       # depth of the picture "height"
    "CellX": 0.0,          # size of a tile, board or panel. 0: no joints
    "CellY": 0.0,
    "Bond": 0.0,           # how far each row is shifted, along the longer side: 0.5 half a tile, 1 by chance
    "CellTurn": 0.0,       # 1: pieces are also laid a quarter turn round
    "CellVary": 0.06,      # difference in brightness from piece to piece
    "CellRough": 0.05,     # in gloss
    "CellTilt": 0.003,     # how far a piece leans, which breaks the reflections from one to the next
    "JointCm": 0.3,
    "JointDeep": 0.15,     # how far the joint lies below the pieces. Below 0 it is a bar that stands out
    "JointRoughness": 0.9,
    "BevelCm": 0.12,       # width of the rounded edge of a piece
    "Wet": 0.0,            # added to what the block says: 0.5 has puddles, 1 is flooded
    "Film": 0.0,           # outdoors, how much of it is still damp from the rain
}
COLOURS = {"Tint": (1.0, 1.0, 1.0), "WearColor": (0.55, 0.53, 0.5), "DirtColor": (0.09, 0.075, 0.06), "DustColor": (0.36, 0.34, 0.31),
           "JointColor": (0.3, 0.29, 0.27)}

# The street, whose map says where it was mended, driven on, dusty and low.
STREET_NUMBERS = {
    "TileCm": 120.0,
    "PatchCm": 160.0,      # one repeat of the second asphalt
    "Roughness": 1.0,
    "NormalStrength": 1.0,
    "DetailCm": 25.0,
    "DetailNormal": 0.5,
    "DetailTone": 0.3,
    "Blotches": 0.15,
    "Dust": 0.8,
    "Marks": 0.6,          # how black tyres and oil are
    "Water": 0.3,          # what lies lower than this on the map stands under water
    "Damp": 0.14,          # and this much more is damp
    "Film": 0.8,           # how much of the plain road is still dark and glossy from the rain. Where ash lies it is dry
    "PlainRoughness": 0.85,
}
STREET_COLOURS = {"Tint": (1.0, 1.0, 1.0), "PatchTint": (1.0, 1.0, 1.0), "TarColor": (0.012, 0.012, 0.013), "DustColor": (0.165, 0.155, 0.14)}
# What part of the city the map covers: the smallest x and y, and how long and wide it is, in centimetres. Row 0 is the smallest y.
# Tools/assets/street/ground_map.py writes the same numbers into StreetMap.json.
PLOT = (-8000.0, -6000.0, 15564.8, 15564.8)

# The pictures an entry of the manifest may name: the parameter, and how it is imported.
PICTURES = {
    "color": ("ColorMap", "color"), "normal": ("NormalMap", "normal"), "orm": ("OrmMap", "orm"), "height": ("HeightMap", "mask"), "detail": ("DetailMap", "mask"),
    "patch_color": ("PatchColorMap", "color"), "patch_normal": ("PatchNormalMap", "normal"), "patch_orm": ("PatchOrmMap", "orm"), "street": ("StreetMap", "mask"),
}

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

# Where a point lies on its wall, in centimetres: x along the width of the texture, y down its height. z: a whole number for
# the plane the face is in. w: 1 where the texture is laid a quarter turn round.
LAID = FRAME + """
float3 o = f == 0 ? Origin.yzx : f == 1 ? Origin.xzy : Origin;
float2 q = P.xy + o.xy;
float plane = floor((P.z + o.z) / 8.0 + 0.37) + 57.0 * f + 131.0 * fs;
if (f != 2) q.y = -q.y;
bool turned = Grain > 0.5 && (H.y > H.x) == (Grain < 1.5);
// All boards of a storey run the same way, however its floor is cut into blocks.
if (f == 2 && CellX > 0.0) turned = frac(plane * 0.618) > 0.5;
return float4(turned ? q.yx : q, plane, turned ? 1.0 : 0.0);
"""

# Models of stone and iron that lie flat in the rain: flags, kerb stones, drains and the paving of the court. Their tops are damp in the same
# large patches as the ground between them. The names are the beginnings of ids in Assets/manifest.
RAINED = ("Street/Flag", "Street/Kerb", "Street/Pavement", "Street/CatchBasin", "Street/Cover", "Street/Manhole", "Street/RoadPlate", "Street/CourtPaver",
          "Street/CourtBand", "Street/CourtGrate", "Street/CourtStage", "Street/SubwayEntrance", "Street/RubbleRoad", "Street/RubbleSlab")
RAIN = 0.8
# How damp a spot is, from its place in the city and from how level it lies. A half of it goes to the colour, the rest makes it smooth.
RAIN_FILM = "return Film * saturate(1.15 - 4.0 * (Far.r - 0.5) - 1.4 * (Near.r - 0.5)) * saturate(Up * 5.0 - 3.5);"
RAIN_SHADE = "return float2(lerp(1.0, 0.5, Rain), lerp(Rough, 0.45, 0.85 * Rain));"


def is_rained(entry):
    return entry["id"].startswith(RAINED)


# Photographed clothes are often as dark as coal, and a man in them is a black hole in a lit room. Worn cloth throws back 4 to 8 % of the light.
# This brings the darkest up to there and leaves alone what is pale. It keeps the colour.
LIFT_DARK = "return Plain * (1.0 + Lift / (dot(Plain, float3(0.2126, 0.7152, 0.0722)) + 0.02));"
LIFT = 0.045


def lift_of(entry):
    return LIFT if entry["id"].startswith("People/") else 0.0


# Slow waves that push each other about. The whole part says which two places of the photograph are laid, the rest how far
# the second has taken over.
WAVE = """
float2 q = Laid.xy * (200.0 / TileCm);
return Laid.z + 0.95 * sin(dot(q, float2(0.0131, 0.0087)) + 1.9 * sin(dot(q, float2(-0.0071, 0.0113))))
    + 0.85 * sin(dot(q, float2(-0.0093, 0.0142)) + 2.1 * sin(dot(q, float2(0.0127, 0.0049))));
"""

# Where on the texture, and which way it is turned there. Only whole numbers go into the sine, or seams would tear.
PLACE = """
float4 luck = frac(sin((floor(Wave) + Next) * 127.0 + float4(11.0, 47.0, 83.0, 131.0)) * 43758.5453);
float flip = Grain < 0.5 && luck.z > 0.5 ? -1.0 : 1.0;
return float4(Laid.xy * flip / TileCm + luck.xy, flip, 0.0);
"""

# Which tile, board or panel: xy from its middle in centimetres, zw its two whole numbers.
CELL = """
float2 size = float2(CellX, CellY);
float2 at = Laid.xy / size;
bool tall = CellY > CellX;
float row = floor(tall ? at.x : at.y);
float push = Bond > 0.75 ? frac(sin(row * 127.0 + Laid.z * 17.0) * 43758.5453) : Bond * frac(row * 0.5) * 2.0;
at += tall ? float2(0.0, push) : float2(push, 0.0);
float2 cell = floor(at);
return float4((at - cell - 0.5) * size, cell);
"""

# Four numbers from 0 to 1 that each piece has for itself: tone, gloss, and the two ways it leans.
LUCK = "return frac(sin(Cell.z * 127.0 + Cell.w * 311.0 + Laid.z * 17.0 + float4(3.0, 19.0, 37.0, 71.0)) * 43758.5453);"

PLACE_IN_CELL = """
float4 luck = frac(sin(Cell.z * 131.0 + Cell.w * 313.0 + Laid.z * 23.0 + float4(5.0, 13.0, 29.0, 53.0)) * 43758.5453);
float quarter = CellTurn > 0.5 ? floor(luck.z * 4.0) : 2.0 * floor(luck.z * 2.0);
float2 t = quarter < 0.5 ? float2(1.0, 0.0) : quarter < 1.5 ? float2(0.0, 1.0) : quarter < 2.5 ? float2(-1.0, 0.0) : float2(0.0, -1.0);
return float4(float2(Cell.x * t.x - Cell.y * t.y, Cell.x * t.y + Cell.y * t.x) / TileCm + luck.xy, t);
"""

# x: how much of the pixel is joint, y: how much light reaches the bottom of it, zw: which way the edge of the piece falls off.
JOINT = """
float2 rim = 0.5 * float2(CellX, CellY) - abs(Cell.xy);
float2 off = rim - 0.5 * JointCm;
float beside = min(off.x, off.y), wide = max(Pixel, 0.03);
float joint = saturate(0.5 - beside / wide) * min(1.0, 2.0 * JointCm / (Pixel + JointCm));
float2 lean = saturate(1.0 - max(off, 0.0) / max(BevelCm, 0.01));
lean *= lean * sign(max(off, 0.0)) * saturate(2.0 - Pixel / max(BevelCm, 0.01));
float shade = JointDeep >= 0.0 ? 1.0 - joint * saturate(JointDeep / max(JointCm, 0.01)) * 0.75 : 1.0 - 0.6 * exp(max(beside, 0.0) / JointDeep) * (1.0 - joint);
return float4(joint, shade, lean * sign(Cell.xy) * (JointDeep >= 0.0 ? 0.6 : -0.3));
"""

TURN = """
struct Turn
{
    float2 by(float2 p, float2 t) { return float2(p.x * t.x - p.y * t.y, p.x * t.y + p.y * t.x); }
    float2 back(float2 p, float2 t) { return float2(p.x * t.x + p.y * t.y, p.y * t.x - p.x * t.y); }
};
Turn turn;
"""
# Slope is how far the point moves from one pixel to the next: xy to the right, zw down. The texture is read with it, because at
# the edge of a piece the graphics card would see a jump and take the blurriest level.
ONE = TURN + """
float4 step_ = float4(turn.by(Slope.xy, PlaceA.zw), turn.by(Slope.zw, PlaceA.zw)) / TileCm;
float4 a = Map.SampleGrad(MapSampler, PlaceA.xy + turn.by(Off, PlaceA.zw) / TileCm, step_.xy, step_.zw);
"""
TWO = ONE + "float4 b = Map.SampleGrad(MapSampler, PlaceB.xy + turn.by(Off, PlaceB.zw) / TileCm, step_.xy, step_.zw);\n"
# The colour, and in w how far the second place has taken over: the paler of two stones comes first, so there is no soft fade.
COLOUR_ONE = ONE + "return float4(a.rgb, 0.0);"
COLOUR_TWO = TWO + """
float paler = dot(b.rgb - a.rgb, float3(1.0, 1.0, 1.0)) / max(dot(a.rgb + b.rgb, float3(1.0, 1.0, 1.0)), 0.02);
float share = saturate((frac(Wave) - 0.5) * 5.0 + 0.5 + clamp(paler * 4.0, -1.4, 1.4));
return float4(lerp(a.rgb, b.rgb, share), share);
"""
NORMAL_ONE = ONE + """
float3 na = UnpackNormalMap(a).xyz;
return float3(turn.back(na.xy, PlaceA.zw), na.z);
"""
NORMAL_TWO = TWO + """
float3 na = UnpackNormalMap(a).xyz, nb = UnpackNormalMap(b).xyz;
return lerp(float3(turn.back(na.xy, PlaceA.zw), na.z), float3(turn.back(nb.xy, PlaceB.zw), nb.z), Share);
"""
ORM_ONE = ONE + "return a.rgb;"
ORM_TWO = TWO + "return lerp(a.rgb, b.rgb, Share);"

# What a surface is like within arm's reach. xy the relief, z lighter or darker, all from -1 to 1. It lies askew, or its repeat
# would line up with the wall. In a tile or board it goes along with the piece.
DETAIL = TURN + """
float2 t = float2(0.857, 0.515);
float4 step_ = float4(turn.by(Slope.xy, t), turn.by(Slope.zw, t)) / DetailCm;
float3 d = Map.SampleGrad(MapSampler, turn.by(Laid.xy + Off, t) / DetailCm, step_.xy, step_.zw).rgb * 2.0 - 1.0;
return float3(turn.back(d.xy, t), d.z);
"""
DETAIL_IN_CELL = TURN + """
float4 step_ = float4(turn.by(Slope.xy, PlaceA.zw), turn.by(Slope.zw, PlaceA.zw)) / DetailCm;
float3 d = Map.SampleGrad(MapSampler, PlaceA.xy * TileCm / DetailCm, step_.xy, step_.zw).rgb * 2.0 - 1.0;
return float3(turn.back(d.xy, PlaceA.zw), d.z);
"""

# How far the eye's ray runs on along the wall before it meets the stone, in centimetres. Too far away to be seen, it is not looked for.
RELIEF = FRAME + TURN + """
float deep = ReliefCm * saturate(2.0 - 4.0 * Pixel / max(ReliefCm, 0.01));
if (deep <= 0.0) return float2(0.0, 0.0);
float3 down = f == 2 ? B : -B;
bool turned = Laid.w > 0.5;
float2 way = -float2(dot(Eye, turned ? down : A), dot(Eye, turned ? A : down)) / max(dot(Eye, F), 0.3);
float4 place = frac(Wave) > 0.5 ? PlaceB : PlaceA;
float4 step_ = Slope / TileCm;
float2 run = turn.by(way, place.zw) / TileCm;
float above = 1.0, last = 0.0, found = deep;
for (int i = 1; i <= 10; ++i)
{
    float now = deep * i / 10.0;
    float stone = deep * (1.0 - Map.SampleGrad(MapSampler, place.xy + run * now, step_.xy, step_.zw).r);
    if (now >= stone)
    {
        found = lerp(last, now, above / max(above + now - stone, 0.0001));
        break;
    }
    above = stone - now;
    last = now;
}
return way * found;
"""

# Where on the map of wear: xy near, zw far.
WORN_PLACE = """
float2 q = Laid.w > 0.5 ? Laid.yx : Laid.xy;
float2 start = frac(sin(Laid.z * float2(127.0, 311.0) + float2(3.0, 7.0)) * 43758.5453);
return float4(q / 97.0 + start, q / 421.7 + start.yx);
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

# What lies over the material. x: how much of the metal, or whatever is under the paint, shows. y: dirt. z: dust.
# w: up to a half damp, from there on under water.
COVER = """
// Chips come in groups with long clean stretches between them, or they look like a printed border.
float bite = WearCm * (0.4 + 0.6 * Soil) * saturate(WearNear.g * 4.0 - 2.6 + Wear) * saturate(WearNear.r * 4.0 - 2.4 + Wear);
float chip = saturate((bite - Edge.x) / max(0.25, Pixel)) * saturate(bite * 4.0) * saturate(Wear * 5.0) * 0.75;
float rub = Wear * 0.35 * saturate(1.0 - Edge.x / max(WearCm * 0.6, 0.01)) * saturate(1.5 - Pixel);
float reach = DirtCm * (0.35 + 1.3 * WearNear.r) * (0.6 + 0.8 * Edge.z);
float dirt = Dirt * (0.25 + 0.75 * Soil) * exp(-Edge.y / max(reach, 0.1)) * (0.55 + 0.45 * Edge.z);
float streak = Dirt * 0.35 * Soil * saturate(WearFar.b * 2.0 - 1.0) * saturate(1.0 - abs(Facing.z) * 2.0);
bool level = Facing.z > 0.7;
// Nobody walks along the walls, so dust stays there longest.
float dust = level ? Dust * Soil * saturate(WearFar.r * 1.6 - 0.35 + 0.5 * exp(-Edge.y / 16.0)) * (0.8 + 0.4 * WearNear.g) : 0.0;
float water = (Wet + WetHere) * 1.4 - 0.2 - WearFar.r - 0.12 * WearNear.r;
float wet = level ? 0.5 * saturate(water * 5.0 + 0.9) + 0.5 * saturate(water * 22.0) : 0.0;
wet = level ? max(wet, 0.5 * Film * saturate(1.15 - 4.0 * (WearFar.r - 0.5) - 1.4 * (WearNear.r - 0.5))) : wet;
return float4(saturate(max(chip, rub)), saturate(dirt + streak), saturate(dust) * (1.0 - saturate(wet * 2.0)), wet);
"""

COLOUR = """
float share = floor(Share * 64.0) / 64.0;
float3 c = Texel * Tint * (1.0 + Vary * (2.0 * share - 1.0)) * (1.0 + CellVary * (2.0 * Luck.x - 1.0));
c *= (1.0 + Blotches * (0.35 + 0.65 * Soil) * (2.0 * WearFar.r - 1.0)) * (1.0 + DetailTone * Detail.z);
c *= 1.0 - saturate(Tread * (Facing.z > 0.7 ? 0.5 + 0.5 * smoothstep(0.35, 0.8, WearFar.r) + 0.4 * saturate(WearNear.g * 4.0 - 2.7) : 0.0));
c = lerp(c, JointColor * (0.8 + 0.4 * WearNear.r), Joint.x);
c = lerp(c, WearColor * (0.75 + 0.5 * WearNear.r), Cover.x);
c = lerp(c, c * 0.35 + DirtColor * 0.5, saturate(Cover.y + Joint.x * Dirt * 0.5 * Soil));
c = lerp(c, DustColor * (0.9 + 0.2 * WearNear.g), Cover.z);
return c * lerp(1.0, 0.55, saturate(Cover.w * 2.0));
"""

# Occlusion, roughness, metallic.
SHADE = """
float rough = Orm.g * Roughness + RoughVary * (1.2 * WearFar.g + 0.8 * WearNear.r - 1.0) + DetailRough * Detail.z
    + CellRough * (2.0 * Luck.y - 1.0) + Paths * (Facing.z > 0.7 ? smoothstep(0.35, 0.65, WearFar.r) - 0.5 : 0.0);
rough = lerp(lerp(rough, JointRoughness, Joint.x), WearRoughness, Cover.x);
rough = lerp(rough, 0.95, saturate(Cover.y * 0.7 + Cover.z));
rough = lerp(lerp(rough, 0.45, saturate(Cover.w * 2.0) * 0.8), 0.04, saturate(Cover.w * 2.0 - 1.0));
float metal = lerp(Orm.b, WearMetallic, Cover.x) * (1.0 - Joint.x) * (1.0 - saturate(Cover.y + Cover.z));
return float3(Orm.r * Joint.y * (1.0 - 0.45 * saturate(exp(-Edge.y / 3.0))), clamp(rough, 0.03, 1.0), metal);
"""

NORMAL = FRAME + """
int open = (int)round(Edges.x);
int ea = f == 0 ? 8 + fs + 2 * sa : f == 1 ? 8 + sa + 2 * fs : 4 + sa + 2 * fs;
int eb = f == 0 ? 4 + fs + 2 * sb : f == 1 ? fs + 2 * sb : sb + 2 * fs;
float2 d = max(H.xy - abs(P.xy), 0.0);
float radius = min(EdgeCm, 0.4 * min(H.x, H.y));
float2 round2 = saturate(1.0 - d / max(radius, 0.01));
round2 *= round2 * float2((open >> ea) & 1, (open >> eb) & 1) * saturate(2.0 * radius / max(Pixel, 0.001) - 0.5);
float3 down = f == 2 ? B : -B;
float3 along = Laid.w > 0.5 ? down : A, across = Laid.w > 0.5 ? A : down;
float2 bump = Texel.xy * NormalStrength + Detail.xy * DetailNormal;
bump = bump * (1.0 - 0.5 * Joint.x) + Joint.zw + CellTilt * (2.0 * Luck.zw - 1.0);
// Slow waves, as their own slope: no wall is a mirror.
float lag = dot(Laid.xy, float2(-0.023, 0.038)) + Laid.z;
bump += Unevenness * cos(dot(Laid.xy, float2(0.087, 0.061)) + 1.7 * sin(lag)) * (float2(0.82, 0.57) + 1.7 * cos(lag) * float2(-0.22, 0.36));
bump *= 1.0 - 0.97 * saturate(Cover.w * 2.0 - 1.0);
return normalize(F * max(Texel.z, 0.2) + along * bump.x + across * bump.y + A * (sa ? round2.x : -round2.x) + B * (sb ? round2.y : -round2.y));
"""

# --- The street -----------------------------------------------------------------------------------------------------------

# The map knows 3 cm. What is finer comes from the stones and from the map of wear, which pushes its lines about a little.
STREET_PLACE = """
float2 size = float2(%.1f, %.1f);
return Map.SampleGrad(MapSampler, (Laid.xy + 5.0 * (WearNear.rg - 0.5) - float2(%.1f, %.1f)) / size, Slope.xy / size, Slope.zw / size);
""" % (PLOT[2], PLOT[3], PLOT[0], PLOT[1])

PATCH = """
float2 at = float2(Laid.x * 0.883 - Laid.y * 0.469, Laid.x * 0.469 + Laid.y * 0.883) / PatchCm;
float4 a = Map.SampleGrad(MapSampler, at, Slope.xy / PatchCm, Slope.zw / PatchCm);
"""
PATCH_COLOUR = PATCH + "return a.rgb;"
PATCH_NORMAL = PATCH + "float3 na = UnpackNormalMap(a).xyz; return float3(na.x * 0.883 + na.y * 0.469, na.y * 0.883 - na.x * 0.469, na.z);"

# x: the second asphalt, y: tar along its edges and in the cracks, z: dust, w: up to a half damp, from there on under water.
# High is how high the stones stand here. Water leaves their tips dry, and dust lies between them.
GROUND = """
float red = Street.r + 0.24 * (High - 0.5);
float mended = saturate((red - 0.5) / max(Pixel * 0.12, 0.10) + 0.5);
float tar = saturate(1.0 - abs(Street.r - 0.46) * 6.5) * saturate(1.2 - 0.6 * High);
float low = Street.a + 0.09 * (High - 0.5) + 0.05 * (WearNear.r - 0.5);
float damp = saturate((Water + Damp - low) / max(Damp, 0.01) * 1.3);
float water = saturate((Water - low) / max(0.02, Pixel * 0.015));
float ash = Dust * saturate(Street.b * 1.7 - 0.9 * High + 0.5 * (WearFar.r - 0.5) + 0.2 * (WearNear.r - 0.5));
float film = Film * saturate(0.75 + 4.0 * (WearFar.r - 0.5) + 1.4 * (WearNear.r - 0.5) - 0.8 * (High - 0.5)) * saturate(1.0 - 2.0 * ash);
return float4(mended, tar, ash * (1.0 - damp), 0.5 * max(damp, film) + 0.5 * water);
"""
STREET_COLOUR = """
float damp = saturate(Ground.w * 2.0), water = saturate(Ground.w * 2.0 - 1.0);
float3 c = lerp(Texel * Tint, Patch * PatchTint, Ground.x) * (1.0 + DetailTone * Detail.z) * (1.0 + Blotches * (2.0 * WearFar.r - 1.0));
c = lerp(c, TarColor, Ground.y * 0.8);
c *= 1.0 - Marks * Street.g * saturate(0.6 + 0.6 * High); // rubber stays on the tips of the stones
c = lerp(c, DustColor * (0.75 + 0.5 * WearNear.g), Ground.z);
return c * lerp(1.0, 0.45, damp) * lerp(1.0, 0.6, water);
"""
# Occlusion, roughness, and how much it mirrors at all: water mirrors half as much as stone, but like a mirror.
STREET_SHADE = """
float damp = saturate(Ground.w * 2.0), water = saturate(Ground.w * 2.0 - 1.0);
float rough = lerp(Orm.g, PatchOrm.g, Ground.x) * Roughness;
rough = lerp(lerp(rough, 0.45, 0.7 * Ground.y), 0.5, 0.6 * Street.g);
rough = lerp(lerp(rough, 0.95, Ground.z), 0.30, 0.85 * damp);
return float3(lerp(lerp(Orm.r, PatchOrm.r, Ground.x), 1.0, water), clamp(lerp(rough, 0.02, water), 0.02, 1.0), lerp(0.5, 0.25, water));
"""
STREET_NORMAL = FRAME + """
float water = saturate(Ground.w * 2.0 - 1.0);
float2 bump = lerp(Texel.xy, Patch.xy, Ground.x) * NormalStrength + Detail.xy * DetailNormal;
bump *= (1.0 - 0.5 * Ground.y) * (1.0 - 0.6 * Ground.z) * (1.0 - 0.3 * saturate(Ground.w * 2.0));
float lag = dot(Laid.xy, float2(-0.011, 0.017));
bump += 0.006 * cos(dot(Laid.xy, float2(0.031, 0.022)) + 1.7 * sin(lag)) * (float2(0.82, 0.57) + 1.7 * cos(lag) * float2(-0.22, 0.36));
bump *= 1.0 - water;
return normalize(F * max(Texel.z, 0.2) + A * bump.x + (f == 2 ? B : -B) * bump.y);
"""


class Block:
    """What both materials know about the block and the face a pixel lies on."""

    def __init__(self, graph):
        e = unreal
        self.graph = graph
        axes = {}
        for index, name in enumerate(("AxisX", "AxisY", "AxisZ")):
            turn = graph.node(e.MaterialExpressionTransform, transform_source_type=e.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE,
                              transform_type=e.MaterialVectorCoordTransform.TRANSFORM_WORLD)
            axes[name] = graph.link(graph.constant(*[1.0 if axis == index else 0.0 for axis in range(3)]), turn)
        self.edges, self.origin = graph.instance_data(0, (4095.0, 0.0, 0.0)), graph.instance_data(3, (0.0, 0.0, 0.0))
        self.facing = graph.node(e.MaterialExpressionVertexNormalWS)
        self.frame = dict(Local=graph.node(e.MaterialExpressionLocalPosition, local_origin=e.LocalPositionOrigin.INSTANCE), Facing=self.facing, **axes)
        # The width of a pixel on the surface at 720p. What is finer than that has to fade out, or it flickers.
        self.pixel = graph.link(graph.node(e.MaterialExpressionPixelDepth), graph.node(e.MaterialExpressionMultiply, const_b=0.002), "A")

    def lay(self, **numbers):
        """The place on the wall, and how far it moves from one pixel to the next."""
        graph = self.graph
        self.laid = graph.code(LAID, "FLOAT4", **self.frame, Origin=self.origin, **numbers)
        at = graph.mask(self.laid, "rg")
        right, below = (graph.link(at, graph.node(kind), "", "Value") for kind in (unreal.MaterialExpressionDDX, unreal.MaterialExpressionDDY))
        self.slope = graph.link(below, graph.link(right, graph.node(unreal.MaterialExpressionAppendVector), "A"), "B")
        place = graph.code(WORN_PLACE, "FLOAT4", Laid=self.laid)
        middle = graph.constant(0.5, 0.5, 0.5)
        self.wear_near, self.wear_far = (graph.cheap((graph.texture("WearMap", "mask", graph.mask(place, channels)), "RGB"), middle) for channels in ("rg", "ba"))


def switch(graph, name, default, yes, no):
    """One of two, chosen for each surface when its shader is made, so the other costs nothing."""
    node = graph.node(unreal.MaterialExpressionStaticSwitchParameter, parameter_name=name, default_value=default)
    graph.link(yes, node, "True", "A")
    return graph.link(no, node, "False", "B")


def rain_of(graph, number):
    """Half smooth ground needs real reflections. Without them it would mirror the whole sky, also below a roof, so on the lower levels it is dry."""
    return graph.best(number["Film"], graph.constant(0.0))


def build(graph):
    graph.material.set_editor_property("tangent_space_normal", False)
    number = {name: graph.scalar(name, value) for name, value in NUMBERS.items() if name != "Mixed"}
    colours = {name: graph.mask(graph.vector(name, (*value, 1.0)), "rgb") for name, value in COLOURS.items()}
    pick = lambda *names: {name: number[name] for name in names}  # noqa: E731
    cells = lambda yes, no: switch(graph, "Cells", False, yes, no)  # noqa: E731
    block = Block(graph)
    state = graph.instance_data(6, (1.0, 0.0))
    soil, wet = graph.mask(state, "r"), graph.mask(state, "g")
    block.lay(**pick("Grain", "CellX"))
    laid, slope = block.laid, block.slope

    cell = graph.code(CELL, "FLOAT4", Laid=laid, **pick("CellX", "CellY", "Bond"))
    luck = cells(graph.code(LUCK, "FLOAT4", Laid=laid, Cell=cell), graph.code("return float4(0.5, 0.5, 0.5, 0.5);", "FLOAT4"))
    joint = cells(graph.code(JOINT, "FLOAT4", Cell=cell, Pixel=block.pixel, **pick("CellX", "CellY", "JointCm", "JointDeep", "BevelCm")),
                  graph.code("return float4(0.0, 1.0, 0.0, 0.0);", "FLOAT4"))
    in_cell = graph.code(PLACE_IN_CELL, "FLOAT4", Laid=laid, Cell=cell, **pick("TileCm", "CellTurn"))
    wave = graph.code(WAVE, "FLOAT1", Laid=laid, TileCm=number["TileCm"])
    still = graph.mask(laid, "b")  # a whole number: the photograph is laid once
    place = lambda where, following: graph.code(PLACE, "FLOAT4", Laid=laid, Wave=where, Next=graph.constant(following), **pick("TileCm", "Grain"))  # noqa: E731
    once, first, second = cells(in_cell, place(still, 0.0)), place(wave, 0.0), place(wave, 1.0)

    flat = graph.code("return float2(0.0, 0.0);", "FLOAT2")
    relief = lambda a, b, w: graph.code(RELIEF, "FLOAT2", **block.frame, Map=graph.picture("HeightMap", "mask"), Laid=laid, Slope=slope, PlaceA=a, PlaceB=b, Wave=w,  # noqa: E731
                                        Eye=graph.node(unreal.MaterialExpressionCameraVectorWS), Pixel=block.pixel, **pick("ReliefCm", "TileCm"))
    off = graph.best(switch(graph, "Relief", False, switch(graph, "Twice", True, relief(first, second, wave), relief(once, once, graph.constant(0.0))), flat), flat)

    def photograph(name, role, one, two, output, **more):
        """The picture laid once, or on high settings twice where there are no joints."""
        spots = dict(Map=graph.picture(name, role), Slope=slope, Off=off, TileCm=number["TileCm"])
        plain = graph.code(one, output, PlaceA=once, **spots)
        twice = graph.code(two, output, PlaceA=first, PlaceB=second, **spots, **more)
        return graph.best(switch(graph, "Twice", True, twice, plain), plain)
    colour = photograph("ColorMap", "color", COLOUR_ONE, COLOUR_TWO, "FLOAT4", Wave=wave)
    share = graph.mask(colour, "a")
    normal = photograph("NormalMap", "normal", NORMAL_ONE, NORMAL_TWO, "FLOAT3", Share=share)
    orm = photograph("OrmMap", "orm", ORM_ONE, ORM_TWO, "FLOAT3", Share=share)
    orm = graph.cheap(orm, graph.code("return float3(1.0, PlainRoughness, PlainMetallic);", "FLOAT3", **pick("PlainRoughness", "PlainMetallic")))
    close = dict(Map=graph.picture("DetailMap", "mask"), Slope=slope, DetailCm=number["DetailCm"])
    none = graph.constant(0.0, 0.0, 0.0)
    detail = cells(graph.code(DETAIL_IN_CELL, "FLOAT3", PlaceA=in_cell, TileCm=number["TileCm"], **close), graph.code(DETAIL, "FLOAT3", Laid=laid, Off=off, **close))
    detail = graph.best(switch(graph, "Detail", True, detail, none), none)

    edge = graph.code(EDGES, "FLOAT3", **block.frame, Edges=block.edges)
    worn = dict(WearNear=block.wear_near, WearFar=block.wear_far)
    cover = graph.code(COVER, "FLOAT4", **worn, Edge=edge, Facing=block.facing, Pixel=block.pixel, Soil=soil, WetHere=wet,
                       Film=rain_of(graph, number), **pick("Wear", "WearCm", "Dirt", "DirtCm", "Dust", "Wet"))
    look = graph.code(COLOUR, "FLOAT3", Texel=graph.mask(colour, "rgb"), Detail=detail, Joint=joint, Luck=luck, Cover=cover, **worn, Soil=soil,
                      Share=graph.node(unreal.MaterialExpressionPerInstanceRandom), Facing=block.facing, **colours,
                      **pick("Vary", "CellVary", "Blotches", "DetailTone", "Dirt", "Tread"))
    shade = graph.code(SHADE, "FLOAT3", Orm=orm, Detail=detail, Joint=joint, Luck=luck, Cover=cover, **worn, Edge=edge, Facing=block.facing,
                       **pick("Roughness", "RoughVary", "CellRough", "DetailRough", "Paths", "JointRoughness", "WearRoughness", "WearMetallic"))
    bent = graph.code(NORMAL, "FLOAT3", **block.frame, Edges=block.edges, Laid=laid, Texel=normal, Detail=detail, Joint=joint, Luck=luck, Cover=cover, Pixel=block.pixel,
                      **pick("EdgeCm", "NormalStrength", "DetailNormal", "CellTilt", "Unevenness"))
    graph.out(look, "MP_BASE_COLOR")
    graph.out(graph.mask(shade, "r"), "MP_AMBIENT_OCCLUSION")
    graph.out(graph.mask(shade, "g"), "MP_ROUGHNESS")
    graph.out(graph.mask(shade, "b"), "MP_METALLIC")
    graph.out(bent, "MP_NORMAL")


def build_street(graph):
    graph.material.set_editor_property("tangent_space_normal", False)
    number = {name: graph.scalar(name, value) for name, value in STREET_NUMBERS.items()}
    colours = {name: graph.mask(graph.vector(name, (*value, 1.0)), "rgb") for name, value in STREET_COLOURS.items()}
    pick = lambda *names: {name: number[name] for name in names}  # noqa: E731
    block = Block(graph)
    zero = graph.constant(0.0)
    block.lay(Grain=zero, CellX=zero)
    laid, slope = block.laid, block.slope
    worn = dict(WearNear=block.wear_near, WearFar=block.wear_far)
    wave = graph.code(WAVE, "FLOAT1", Laid=laid, TileCm=number["TileCm"])
    place = lambda where, following: graph.code(PLACE, "FLOAT4", Laid=laid, Wave=where, Next=graph.constant(following), Grain=zero, TileCm=number["TileCm"])  # noqa: E731
    once, first, second = place(graph.mask(laid, "b"), 0.0), place(wave, 0.0), place(wave, 1.0)
    flat = graph.code("return float2(0.0, 0.0);", "FLOAT2")

    def photograph(name, role, one, two, output, **more):
        spots = dict(Map=graph.picture(name, role), Slope=slope, Off=flat, TileCm=number["TileCm"])
        return graph.best(graph.code(two, output, PlaceA=first, PlaceB=second, **spots, **more), graph.code(one, output, PlaceA=once, **spots))
    colour = photograph("ColorMap", "color", COLOUR_ONE, COLOUR_TWO, "FLOAT4", Wave=wave)
    share = graph.mask(colour, "a")
    normal = photograph("NormalMap", "normal", NORMAL_ONE, NORMAL_TWO, "FLOAT3", Share=share)
    plain = graph.code("return float3(1.0, PlainRoughness, 0.5);", "FLOAT3", PlainRoughness=number["PlainRoughness"])
    orm = graph.cheap(photograph("OrmMap", "orm", ORM_ONE, ORM_TWO, "FLOAT3", Share=share), plain)  # the height of the stones is in its blue channel
    high = graph.mask(orm, "b")
    mended = lambda name, role, code: graph.code(code, "FLOAT3", Map=graph.picture(name, role), Laid=laid, Slope=slope, PatchCm=number["PatchCm"])  # noqa: E731
    texel = graph.mask(colour, "rgb")
    patch = graph.best(mended("PatchColorMap", "color", PATCH_COLOUR), graph.code("return Texel * 0.7;", "FLOAT3", Texel=texel))
    patch_normal = graph.best(mended("PatchNormalMap", "normal", PATCH_NORMAL), normal)
    patch_orm = graph.best(mended("PatchOrmMap", "orm", PATCH_COLOUR), orm)
    detail = graph.best(graph.code(DETAIL, "FLOAT3", Map=graph.picture("DetailMap", "mask"), Laid=laid, Off=flat, Slope=slope, DetailCm=number["DetailCm"]),
                        graph.constant(0.0, 0.0, 0.0))

    street = graph.code(STREET_PLACE, "FLOAT4", Map=graph.picture("StreetMap", "mask"), Laid=laid, Slope=slope, WearNear=block.wear_near)
    ground = graph.code(GROUND, "FLOAT4", Street=street, High=high, **worn, Pixel=block.pixel, Film=rain_of(graph, number), **pick("Water", "Damp", "Dust"))
    look = graph.code(STREET_COLOUR, "FLOAT3", Texel=texel, Patch=patch, Street=street, Ground=ground, High=high, Detail=detail, **worn, **colours,
                      **pick("Blotches", "DetailTone", "Marks"))
    shade = graph.code(STREET_SHADE, "FLOAT3", Orm=orm, PatchOrm=patch_orm, Street=street, Ground=ground, Roughness=number["Roughness"])
    bent = graph.code(STREET_NORMAL, "FLOAT3", **block.frame, Laid=laid, Texel=normal, Patch=patch_normal, Detail=detail, Ground=ground, **pick("NormalStrength", "DetailNormal"))
    graph.out(look, "MP_BASE_COLOR")
    graph.out(graph.mask(shade, "r"), "MP_AMBIENT_OCCLUSION")
    graph.out(graph.mask(shade, "g"), "MP_ROUGHNESS")
    graph.out(graph.mask(shade, "b"), "MP_SPECULAR")
    graph.out(bent, "MP_NORMAL")


def is_street(entry):
    return "street" in entry["materials"]["surface"]


def parameters(entry):
    """The numbers and colours of one surface."""
    numbers, colours = (STREET_NUMBERS, STREET_COLOURS) if is_street(entry) else (NUMBERS, COLOURS)
    look = {**entry.get("look", {}), "TileCm": entry["tile_cm"]}
    unknown = set(look) - set(numbers) - set(colours)
    if unknown:
        raise ValueError(f"look has unknown fields {sorted(unknown)}")
    if "detail" not in entry["materials"]["surface"]:
        look.update({name: 0.0 for name in ("DetailNormal", "DetailTone", "DetailRough") if name in numbers})
    scalars = {name: look.get(name, value) for name, value in numbers.items() if name != "Mixed"}
    return (scalars, {name: look.get(name, value) for name, value in colours.items()})


def switches(entry):
    """What is decided when the shader is made: joints, laid twice, relief."""
    if is_street(entry):
        return {}
    look = entry.get("look", {})
    cells = look.get("CellX", 0.0) > 0.0
    if cells and look.get("CellY", 0.0) <= 0.0:
        raise ValueError("look has CellX without CellY")
    return {"Cells": cells, "Twice": not cells and look.get("Mixed", 1.0) > 0.5,
            "Detail": "detail" in entry["materials"]["surface"], "Relief": "height" in entry["materials"]["surface"] and look.get("ReliefCm", 0.0) > 0.0}
