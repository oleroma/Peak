"""What glows and what mirrors: glass, car paint, lamps, screens and the rooms behind windows. It also makes the nodes for the
materials of peak_stuff.py.

    M_Glass    see-through panes. Their reflections come from the engine, on Low from a sky painted in the shader
    M_Paint    lacquer: a clear coat over solid or metallic colour, with the dirt of the street on it
    M_LitPane  every box of Surface::Light and Surface::WarmLight. Its shape says what it is: a ceiling lamp, a window with
               a room behind it, a screen, a cooler, a poster or a strip
    M_Room     that window for a model: a pane with coordinates from 0 to 1 across one window, to the right and down
    M_Shade    the cloth of table, floor and wall lamps, brightest beside the bulb

The code below is run by Unreal and, word for word, by Assets/render/shine.py, which draws it without Unreal. So it keeps to
what hlsl.h there knows. The pictures come from Tools/assets/build_shine.py. Lengths are centimetres.

The materials wait for the pictures: peak_assets.py brings them in and then builds the materials again. Until then the older
ones stay, or, where there are none, these without pictures.

What the game may set: Color (light of a lamp, times the power that is left), Level as number 0 of an instance (one lamp's
own brightness, 0 is off), and for M_Room Lit (share of windows with light) and Bars (1 paints a frame and a cross into it).
Numbers of an instance that is a model: 0 to 2 a colour that M_Paint multiplies its own with, 3 the chance from 0 to 1 by which
M_Room picks a room, 4 whether that room is lit.

A car may bring a picture painted for it, on the slot Paint ("mask" in its manifest entry, see peak_assets.py): red is dust,
green how much of the light around reaches a seam, blue where the lacquer is rubbed off. Its colour stays the game's.
"""
import functools
import pathlib
import re

import peak_stuff
import unreal

ROOT = pathlib.Path(__file__).resolve().parents[2]
PICTURES = {"Rooms": True, "Screens": True, "Smudges": False}  # and whether they hold colours
FOLDER = "/Game/Peak"

CHANCE = """
struct Chance
{
    // Whole numbers go into the sine, or neighbours disagree about the corner they share and seams tear.
    float4 dice(float n) { return frac(sin(n + float4(0.0, 1.0, 57.0, 58.0)) * 43758.5453); }
    float value(float2 p)
    {
        float2 cell = floor(p), f = p - cell;
        f = f * f * (3.0 - 2.0 * f);
        float4 corner = dice(cell.x + cell.y * 57.0);
        return lerp(lerp(corner.x, corner.y, f.x), lerp(corner.z, corner.w, f.x), f.y);
    }
    float4 none(float2 uv, float level) { return float4(0.0, 0.0, 0.0, 1.0); } // instead of a picture that is not imported yet
};
Chance chance;
"""

# The face of a box: at is the point on it from its middle, to the right and up for somebody who stands before it, span its
# size. On a ceiling the first number runs along the longer side.
FACE = """
float3 size = 100.0 * float3(length(AxisX), length(AxisY), length(AxisZ));
float3 ux = AxisX * 100.0 / max(size.x, 0.001), uy = AxisY * 100.0 / max(size.y, 0.001), uz = AxisZ * 100.0 / max(size.z, 0.001);
float3 n = float3(dot(Facing, ux), dot(Facing, uy), dot(Facing, uz));
float3 p = Inside * 0.01 * size;
bool lying = abs(n.z) > 0.6;
bool byX = abs(n.x) > abs(n.y);
bool longX = size.x >= size.y;
float side = byX ? (n.x > 0.0 ? -1.0 : 1.0) : (n.y > 0.0 ? 1.0 : -1.0);
float3 right = lying ? (longX ? ux : uy) : (byX ? uy : ux) * side;
float3 upward = lying ? (longX ? uy : ux) : uz;
float2 at = lying ? (longX ? float2(p.x, p.y) : float2(p.y, p.x)) : float2((byX ? p.y : p.x) * side, p.z);
float2 span = lying ? (longX ? float2(size.x, size.y) : float2(size.y, size.x)) : float2(byX ? size.y : size.x, size.z);
float3 ray = float3(-dot(Eye, right), -dot(Eye, upward), max(dot(Eye, Facing), 0.03)); // the line of sight: right, up, into the face
"""

# A room behind a pane of the size pane at uv, both to the right and down, for the window with the number seed. It is one of the
# pictures of Rooms.png, mirrored or not, seen in true perspective: the line of sight is followed until it is as deep as the picture.
ROOM = """
float4 lots = chance.dice(seed * 3.0 + 5.0), more = chance.dice(seed * 3.0 + 911.0), last = chance.dice(seed * 3.0 + 2203.0);
bool shop = pane.x > 230.0;
float3 hall = shop ? float3(700.0, 300.0, 600.0) : float3(420.0, 270.0, 420.0);
hall *= max(1.0, max(pane.x / (hall.x * 0.9), pane.y / (hall.y * 0.9)));
float sill = max(shop ? 8.0 : min(88.0, hall.y - pane.y - 20.0), 2.0);
float turned = lots.x < 0.5 ? -1.0 : 1.0;
float beside = (lots.y - 0.5) * max(hall.x - pane.x - 60.0, 0.0);
// In the room every side is 1 away from the middle, the far wall 1 from the window.
float3 start = float3((beside + (uv.x - 0.5) * pane.x) * turned * 2.0 / hall.x, (sill + (1.0 - uv.y) * pane.y) * 2.0 / hall.y - 1.0, 0.0);
float3 slope = float3(ray.x * turned * 2.0 / hall.x, ray.y * 2.0 / hall.y, ray.z / hall.z);
float reach = min((slope.x > 0.0 ? 1.0 - start.x : 1.0 + start.x) / max(abs(slope.x), 1.0e-5),
    min((slope.y > 0.0 ? 1.0 - start.y : 1.0 + start.y) / max(abs(slope.y), 1.0e-5), 1.0 / slope.z));
float which = floor(lots.z * (shop ? 4.0 : 8.0));
float4 tile = shop ? float4(fmod(which, 2.0) * 0.5, 0.5 + floor(which * 0.5) * 0.25, 0.5, 0.25) : float4(fmod(which, 4.0) * 0.25, floor(which * 0.25) * 0.25, 0.25, 0.25);
float2 rim = float2(shop ? 0.002 : 0.004, 0.004);
float fine = max(log2(max(Pixel, 0.001) * (shop ? 1024.0 : 512.0) / hall.x), 0.0);
// Depths are read point by point: a mean of the depths of a chair and of the wall behind it would be a surface that is not there.
float level = floor(fine + 0.5), points = 2048.0 / exp2(level);
#define PLACE(SPOT) (tile.xy + tile.zw * clamp(float2(0.5 + (SPOT).x, 0.5 - (SPOT).y), rim, 1.0 - rim))
#define DEPTH(SPOT) Texture2DSampleLevel(Rooms, RoomsSampler, (floor(PLACE(SPOT) * points) + 0.5) / points, level).a
float met = 1.0;
bool close_by = Full > 0.5 && fine < 2.5;
if (close_by)
{
    float before = 0.0, steps = fine < 1.0 ? 30.0 : 18.0;
    for (float k = 0.0; k < steps; k += 1.0)
    {
        float s = (k + Grain) / steps;
        float3 here = start + slope * reach * s;
        float deep = DEPTH(here.xy * (0.75 / (1.5 + here.z)));
        float gap = here.z * 0.98 + 0.02 - deep;
        // Furniture is so thick at most. What is further behind it is behind it, and the line of sight goes on.
        if (gap > 0.010 && gap < 0.055 + 0.28 * deep) { met = s; break; }
        before = s;
    }
    if (met < 1.0)
    {
        for (int m = 0; m < 5; ++m)
        {
            float s = 0.5 * (before + met);
            float3 here = start + slope * reach * s;
            float deep = DEPTH(here.xy * (0.75 / (1.5 + here.z)));
            float gap = here.z * 0.98 + 0.02 - deep;
            if (gap > 0.004 && gap < 0.055 + 0.28 * deep) { met = s; } else { before = s; }
        }
    }
}
float3 there = start + slope * reach * met;
float2 seen = there.xy * (0.75 / (1.5 + there.z));
if (close_by && met >= 1.0 && there.z * 0.98 + 0.02 - DEPTH(seen) > 0.07)
{
    // The picture shows something that stands before this piece of wall. The wall beside it goes on behind it.
    for (int j = 2; j < 16; ++j)
    {
        float2 spot = seen + float2((fmod(float(j), 2.0) * 2.0 - 1.0) * (floor(float(j) * 0.5) - 0.5 + 0.5 * Grain) * (shop ? 0.022 : 0.034), 0.0);
        if (there.z * 0.98 + 0.02 - DEPTH(spot) < 0.03) { seen = spot; break; }
    }
}
float3 stored = Texture2DSampleLevel(Rooms, RoomsSampler, PLACE(seen), fine).rgb;
float3 light = stored / (1.03 - stored);
// Bulbs are between 2700 and 4000 K, few are colder. In room 5 only the television is on.
bool set = !shop && which == 5.0;
float3 tone = more.x < 0.86 ? lerp(float3(1.0, 0.61, 0.30), float3(1.0, 0.80, 0.58), more.x * more.x * 1.3) : float3(0.95, 0.97, 1.0);
tone = shop ? lerp(float3(1.0, 0.82, 0.62), float3(0.94, 0.98, 1.0), step(0.35, more.x)) : set ? float3(0.9, 0.95, 1.0) : tone;
float power = shop ? lerp(1.3, 2.3, more.y) : lerp(1.1, 3.4, more.y * more.y);
if (set)
{
    float cut = chance.dice(floor(Clock * 0.7 + lots.w * 40.0) + seed).x;
    power = 1.9 * (0.55 + 0.6 * cut + 0.1 * sin(Clock * 9.0 + 6.0 * cut));
}
// Without a lamp there is only what comes in from the street, and it does not reach far.
float dim = 0.05 / (1.0 + 7.0 * there.z * there.z);
light = lit > 0.5 ? light * tone * power : light * float3(0.62, 0.8, 1.0) * dim;

// Cloth or slats hang a hand behind the pane, so they move against its frame. Light comes through from the room.
float2 hang = uv + float2(ray.x, -ray.y) / max(ray.z, 0.2) * 9.0 / pane;
float3 blurred = Texture2DSampleLevel(Rooms, RoomsSampler, tile.xy + tile.zw * clamp(float2(0.5 + start.x * 0.5, 0.5 - start.y * 0.5), 0.06, 0.94), 5.5).rgb;
float3 behind = blurred / (1.03 - blurred) * (lit > 0.5 ? tone * power : float3(0.62, 0.8, 1.0) * 0.02);
float cm = hang.x * pane.x;
float wave = cm * (0.34 + 0.2 * lots.w) + 1.9 * sin(cm * 0.09 + seed) + 0.5 * sin(hang.y * 3.0 + cm * 0.2);
float fold = 0.5 + 0.5 * sin(wave);
float3 dye = lerp(float3(0.62, 0.55, 0.44), 0.30 + 0.17 * cos(6.2832 * (last.x + float3(0.0, 0.27, 0.55))), step(0.45, last.y) * 0.62);
float cover = 0.0, passes = 0.3, thick = 1.0;
float hem = min(hang.x, 1.0 - hang.x);
if (!shop && more.z > 0.14)
{
    float drape = lerp(0.10, 0.27, last.z) + 0.05 * hang.y * hang.y + 0.012 * sin(hang.y * 9.0 + seed);
    if (more.z < 0.62)
    {
        cover = smoothstep(0.012, -0.012, hem - drape); // drawn aside
        if (more.z > 0.42 && cover < 0.5) { cover = 0.42 + 0.34 * fold; passes = 0.72; dye = float3(0.72, 0.70, 0.66); thick = 0.6; } // with a net between them
    }
    else if (more.z < 0.76)
    {
        cover = more.w < 0.5 ? 1.0 : smoothstep(0.0, 0.012, abs(hang.x - 0.35 - 0.3 * last.w) - 0.012 - 0.02 * hang.y); // closed, some with a gap
        passes = 0.34;
    }
    else if (more.z < 0.89)
    {
        float end = 0.22 + 0.7 * more.w;
        cover = smoothstep(0.004, -0.004, hang.y - end); // a roller blind
        fold = 0.55 - 0.35 * smoothstep(0.03, 0.0, abs(hang.y - end + 0.02));
        passes = 0.42;
    }
    else
    {
        float end = 0.4 + 0.6 * more.w, slat = frac(hang.y * pane.y / 2.6);
        float open = clamp(0.62 + ray.y / max(ray.z, 0.2) * (last.w - 0.5), 0.2, 0.95); // slats hide more from one side
        cover = (hang.y < end ? 1.0 : 0.0) * lerp(smoothstep(open + 0.08, open - 0.08, slat), open, saturate(Pixel * 1.1 - 0.4));
        fold = 0.35 + 0.5 * slat;
        dye = float3(0.62, 0.60, 0.56);
        passes = 0.3;
    }
}
light = lerp(light, behind * dye * passes * (0.6 + 0.9 * fold), cover);
Base = dye * cover * thick * (0.35 + 0.5 * fold) * 0.7;
"""

# What lies on a pane: dust in streaks, wiped arcs, prints of hands. film is how much light it takes, grease how dull it makes a mirror.
FILM = """
float2 inch = at / 96.0 + frac(seed * 0.618) * float2(3.7, 5.3);
float4 smudge = Texture2DSampleLevel(Smudges, SmudgesSampler, float2(inch.x, -inch.y), log2(max(Pixel * 1024.0 / 96.0, 1.0)));
float2 border = span * 0.5 - abs(at);
float corner = exp(-max(min(border.x, border.y), 0.0) / 7.0);
float film = saturate(smudge.r * smudge.r * 0.9 + 0.25 * corner * (0.4 + smudge.r));
float grease = smudge.g * 0.5 + smudge.b;
"""

# No pane is flat: each leans a little its own way, bulges or is sucked in, and waves run across it. That breaks a reflection from pane to pane.
WARP = """
float4 warp = chance.dice(seed * 5.0 + 77.0) - 0.5;
float2 tilt = warp.xy * 0.012 + at / max(span * 0.5, 1.0) * (warp.z > 0.0 ? 0.010 : -0.007) * (0.4 + abs(warp.w) * 2.0)
    + 0.0022 * float2(sin(at.y * 0.13 + 3.0 * sin(at.x * 0.021 + seed)), sin(at.x * 0.11 + 2.0 * sin(at.y * 0.027 + seed)));
"""

GLASS = CHANCE + FACE + """
bool boxed = Cube > 0.5 && size.z > 0.01;
float shape = floor(Share * 4096.0);
if (!boxed)
{
    // A window of a car, a bottle, a wine glass: nothing says where it ends.
    right = normalize(cross(Facing, abs(Facing.z) > 0.9 ? float3(1.0, 0.0, 0.0) : float3(0.0, 0.0, 1.0)));
    upward = cross(right, Facing);
    at = float2(dot(Inside, float3(0.8, 0.6, 0.0)), Inside.z);
    span = float2(4000.0, 4000.0);
}
float seed = shape;
bool wall = boxed && min(size.x, size.y) > 9.0 && size.z > 250.0; // a partition in an office
if (boxed && abs(span.x - 400.0) < 4.0 && abs(span.y - 245.0) < 4.0)
{
    // Frames cut the windows of the towers in four panes: PropShapes::WindowFrame.
    float part = at.x < -67.0 ? 0.0 : at.x > 67.0 ? 1.0 : at.y < -60.5 ? 2.0 : 3.0;
    seed = shape * 4.0 + part;
    float2 middle = part < 0.5 ? float2(-131.0, 0.0) : part < 1.5 ? float2(131.0, 0.0) : part < 2.5 ? float2(0.0, -90.0) : float2(0.0, 29.0);
    span = part < 1.5 ? float2(127.0, 234.0) : part < 2.5 ? float2(129.0, 55.0) : float2(129.0, 175.0);
    at -= middle;
}
""" + FILM + WARP + """
float away = saturate(dot(Eye, Facing));
float graze = 1.0 - away;
float mirror = graze * graze * graze * graze * graze;
// Rain and hands leave more on some panes than on others. Film without light on it is hardly seen; the engine lights Base.
float dirt = film * lerp(0.35, 1.0, chance.dice(seed + 31.0).x) * Dirt;
float prints = grease * grease * 0.35 * Dirt;
// Soot sinks into the upper corners and thins out below, in clouds.
float cloud = chance.value(at / 34.0 + seed) * 0.65 + chance.value(at / 11.0 - seed) * 0.35;
float soot = saturate(Soot * Burnt * (0.55 + at.y / max(span.y, 1.0) + 1.1 * (cloud - 0.35)) * 1.5) * (1.0 - 0.35 * smudge.g);
// Etched glass, or a band of film at the height of the eyes, so that nobody walks into a glass wall.
float frost = Frost;
if (wall)
{
    float high = at.y + 0.5 * size.z;
    float stripe = smoothstep(0.35, 0.0, abs(high - 118.0) - 26.0) + smoothstep(0.35, 0.0, abs(high - 158.0) - 5.0);
    frost = max(frost, saturate(stripe));
}
float haze = frost * (0.80 + 0.06 * chance.value(at * 2.3));
Base = float3(0.40, 0.37, 0.33) * dirt * 0.30 + float3(0.5, 0.5, 0.48) * prints * 0.16 + float3(0.52, 0.56, 0.54) * haze * 0.8;
Base = lerp(Base, float3(0.010, 0.009, 0.008), soot) + Color * 0.035 * Shade;
// Light crosses more glass the flatter it comes in, and it leaves greenish.
float path = 1.0 / max(away, 0.18);
Base += float3(0.006, 0.020, 0.014) * (path - 1.0) * 0.5 * (1.0 - soot);
Cover = saturate(1.0 - (1.0 - 0.035 * path) * (1.0 - Shade) * (1.0 - 0.92 * mirror) * (1.0 - dirt * 0.32) * (1.0 - prints * 0.12) * (1.0 - haze) * (1.0 - 0.96 * soot));
Rough = saturate(0.035 + Roughness * 0.3 + 0.16 * dirt + 0.30 * prints + 0.48 * frost + 0.55 * soot);
Bend = normalize(Facing + right * tilt.x + upward * tilt.y);
Glow = float3(0.0, 0.0, 0.0);
if (Full < 0.5)
{
    // Nothing is mirrored on Low, so a night is painted: glow over the horizon, dark above, a street with lamps below.
    float3 off = reflect(-Eye, Bend);
    float turn = atan2(off.y, off.x) * 3.0;
    float3 sky = lerp(float3(0.10, 0.075, 0.055), float3(0.012, 0.017, 0.024), saturate(off.z * 2.2));
    float2 pane = floor(float2(turn * 9.0, off.z * 26.0));
    float lamp = chance.dice(pane.x + pane.y * 57.0).x > 0.93 && off.z > -0.05 && off.z < 0.45 ? 0.35 : 0.0;
    sky = off.z < 0.0 ? float3(0.030, 0.026, 0.022) : sky + lamp * float3(1.0, 0.66, 0.35) * (1.0 - 1.8 * off.z);
    Glow = sky * (0.06 + 0.94 * mirror) * (1.0 - soot) * (1.0 - frost);
}
"""

LAMP = """
// A lamp in the ceiling. Seen from below: a frame of sheet metal, and behind a prismatic pane two tubes, one always older.
float4 lots = chance.dice(seed * 3.0 + 5.0), more = chance.dice(seed * 3.0 + 911.0);
float2 rimmed = span * 0.5 - abs(at);
float edge = min(rimmed.x, rimmed.y);
float thickness = size.z;
bool square = span.x < span.y * 1.6;
if (lying)
{
    // The tubes lie 5 cm behind the pane, so they move against it.
    float2 deep = at + ray.xy / max(ray.z, 0.25) * 3.6;
    float metal = smoothstep(1.5 + 0.7 * Pixel, 1.5 - 0.7 * Pixel, edge) * (square ? 0.0 : 1.0);
    float3 glow;
    if (square)
    {
        float2 q = abs(deep) / (0.5 * span);
        float far = dot(deep, deep) / (span.y * span.y * 0.062);
        glow = Color * (0.42 + 2.3 / (1.0 + far * far + 0.7 * far)) * (1.0 - 0.35 * pow(max(q.x, q.y), 6.0));
    }
    else
    {
        float apart = span.y > 22.0 ? span.y * 0.23 : 0.0;
        glow = float3(0.0, 0.0, 0.0);
        for (int k = 0; k < 2; ++k)
        {
            float own = k == 0 ? lots.x : lots.y;
            float off = (deep.y - (k == 0 ? -apart : apart)) / 2.1;
            float body = 1.0 / (1.0 + off * off * (0.6 + 0.4 * off * off));
            float end = span.x * 0.5 - 7.0 - abs(deep.x);
            float along = smoothstep(-7.0, 15.0, end);
            float3 age = lerp(float3(0.96, 1.0, 1.06), float3(1.06, 0.90, 0.66), own * own);
            age = lerp(float3(1.2, 0.55, 0.2), age, smoothstep(-2.0, 14.0, end)); // the ends of old tubes are brown
            float worn = own > 0.94 && lots.z > 0.5 ? 0.12 : lerp(0.82, 1.08, frac(own * 7.0));
            glow += Color * age * worn * along * (2.6 * body + 0.34 / (1.0 + 0.06 * off * off));
        }
        // Every prism bends the light another way. From further off they are one soft white.
        float close = saturate(1.35 - Pixel * 3.6);
        float2 prism = at * 6.2832 / 0.85;
        glow *= 1.0 + close * (0.20 * cos(prism.x) * cos(prism.y) + 0.10 * cos(prism.x * 0.5 + prism.y));
        glow = max(glow, Color * 0.42 * smoothstep(0.0, 9.0, rimmed.x)) * smoothstep(-2.0, 7.0, rimmed.x);
    }
    // Dust in the corners, and what flew in and died there: dark specks where the pane sags.
    glow *= 1.0 - 0.42 * exp(-max(edge - 1.5, 0.0) / 1.9);
    float flies = 0.0;
    for (int f = 0; f < 5; ++f)
    {
        float4 dead = chance.dice(seed * 7.0 + float(f) * 13.0 + 400.0);
        float2 off = at - (dead.xy - 0.5) * (span - 7.0) * float2(1.0, 0.9);
        float2 way = float2(cos(dead.z * 6.2832), sin(dead.z * 6.2832));
        off = float2(dot(off, way), dot(off, float2(-way.y, way.x)));
        float big = 0.28 + 0.34 * dead.w;
        flies = max(flies, smoothstep(1.0, 0.55, length(off / float2(big, big * 0.52))) * step(float(f), floor(more.x * 7.0) - 1.5));
    }
    float spots = saturate(chance.value(at * 0.9 + seed) * 2.6 - 1.9) * 0.3;
    glow *= (1.0 - 0.72 * flies * saturate(1.6 - Pixel)) * (1.0 - spots);
    Glow = glow * (1.0 - metal) * Level * (n.z > 0.0 ? 0.1 : 1.0);
    // Switched off it is dull grey plastic that shows the tubes as two dark lines.
    float shadow = square ? 0.0 : 0.25 / (1.0 + pow((abs(deep.y) - span.y * 0.23) / 2.0, 2.0));
    Base = lerp(float3(0.44, 0.43, 0.40) * (1.0 - shadow) * (1.0 - 0.6 * flies), float3(0.42, 0.42, 0.41), metal);
    Rough = lerp(0.32, 0.38, metal);
    Shine = 0.5;
    float2 bevel = edge < 1.5 && !square ? (rimmed.x < rimmed.y ? float2(at.x > 0.0 ? 1.0 : -1.0, 0.0) : float2(0.0, at.y > 0.0 ? 1.0 : -1.0)) * 0.45 * (1.0 - edge / 1.5) : float2(0.0, 0.0);
    Bend = normalize(Facing + right * bevel.x + upward * bevel.y);
}
else
{
    // Its sides: an opal cover lights them from within, sheet metal stays dark.
    float low = 0.5 - at.y / max(thickness, 0.1);
    Glow = square ? Color * lerp(0.30, 0.95, low * low) * (1.0 - 0.3 * exp(-rimmed.x / 2.0)) * Level : Color * 0.02;
    Base = square ? float3(0.5, 0.48, 0.44) : float3(0.42, 0.42, 0.41);
    Rough = 0.4;
}
"""

SCREEN = """
// A screen: picture number shown of Screens.png, 4 across and 5 down, each 16 to 9.
float4 lots = chance.dice(seed * 3.0 + 5.0), more = chance.dice(seed * 3.0 + 911.0);
float2 uv = float2(at.x / span.x + 0.5, 0.5 - at.y / span.y);
float wide = span.x;
float shown = floor(lots.x * 9.0);
shown = wide > 180.0 ? 12.0 : wide > 98.0 ? 14.0 + floor(lots.x * 5.0) : wide > 58.0 && wide < 61.0 ? 9.0 : wide > 64.0 ? 13.0 : wide > 38.0 && wide < 44.0 ? 11.0 : wide < 23.0 ? 10.0 : shown;
bool office = wide > 45.0 && wide < 56.0;
bool dead = office && more.x < 0.20;
bool broken = office && more.x > 0.91;
float fineness = log2(max(Pixel * 512.0 / wide, 1.0));
float2 corner = float2(fmod(shown, 4.0) * 0.25, floor(shown * 0.25) * 0.140625);
float2 inner = clamp(uv, float2(0.003, 0.005), float2(0.997, 0.995));
float3 picture = Texture2DSampleLevel(Screens, ScreensSampler, corner + inner * float2(0.25, 0.140625), fineness).rgb;
float bright = wide > 98.0 ? 2.1 : lerp(1.15, 1.75, lots.y);
// The light behind the picture is uneven at the edges, and an old panel turns yellow or dim.
float2 margin = min(uv, 1.0 - uv) * span;
float leak = 0.012 + 0.018 * exp(-min(margin.x, margin.y) / 2.5);
float3 white = lerp(float3(0.90, 0.97, 1.08), float3(1.06, 0.98, 0.86), more.y);
float3 glow = (picture * bright * (1.0 - 0.18 * exp(-min(margin.x, margin.y) / 3.0)) + leak) * white;
// Up close every point is three stripes.
float close = saturate(1.4 - Pixel * 34.0);
if (close > 0.0)
{
    float2 dot3 = frac(at / 0.0275);
    float3 stripe = float3(smoothstep(0.30, 0.22, abs(dot3.x - 0.17)), smoothstep(0.30, 0.22, abs(dot3.x - 0.5)), smoothstep(0.30, 0.22, abs(dot3.x - 0.83)));
    glow *= lerp(float3(1.0, 1.0, 1.0), stripe * 1.9 * smoothstep(0.0, 0.08, dot3.y) * smoothstep(1.0, 0.92, dot3.y), close);
}
float crack = 0.0;
if (broken)
{
    // Something hit it: cracks run out from there, and around them the picture is black or only coloured lines.
    float2 hit = (more.zw - 0.5) * span * 0.6;
    float2 out_there = at - hit;
    float ring = length(out_there), turn = atan2(out_there.y, out_there.x) * 2.2282; // 14 sectors
    float sector = floor(turn), part = frac(turn);
    float4 way = chance.dice(seed + sector * 3.0 + 60.0);
    float line_at = 0.2 + 0.6 * way.x + 0.10 * sin(ring * 0.9 + way.y * 6.0);
    crack = smoothstep(0.05 + 0.6 * Pixel, 0.0, abs(part - line_at) * ring * 0.45) * step(ring, 6.0 + 60.0 * way.z);
    float circle = 2.5 + 4.0 * way.w + 9.0 * floor(ring / 11.0);
    crack = max(crack, smoothstep(0.06 + 0.6 * Pixel, 0.0, abs(fmod(ring, 11.0) - fmod(circle, 11.0) - (part - 0.5) * 2.0)) * step(ring, 20.0));
    float blot = smoothstep(0.42, 0.50, chance.value(at / 5.0 + seed) + 0.5 * exp(-ring * ring / 90.0) - 0.08);
    float bars = step(0.88, chance.dice(floor(at.x * 2.2) + seed).x);
    glow = lerp(glow, float3(0.001, 0.001, 0.002), blot) + bars * float3(0.1, 0.9, 0.5) * step(0.5, chance.dice(floor(at.x * 2.2) + seed + 9.0).y) * (1.0 - blot);
    glow = lerp(glow, float3(0.35, 0.37, 0.40), crack * 0.6);
}
Glow = dead ? float3(0.0, 0.0, 0.0) : glow * Level * (dot(Color, float3(0.33, 0.33, 0.33)) > 0.02 ? 1.0 : 0.0);
Base = float3(0.012, 0.012, 0.014) + 0.10 * crack;
Rough = wide > 98.0 || wide < 25.0 ? 0.10 : 0.30;
Shine = 0.5;
"""

COOLER = """
// A cooler full of drinks: a white back wall with a strip of light down each side, and rows of bottles before it. The boxes of
// CityLayout add shelves every 38 cm from the foot of the pane, so the rows stand on those.
float4 lots = chance.dice(seed * 3.0 + 5.0);
float3 cold = lerp(Color / max(max(Color.r, Color.g), Color.b), float3(0.86, 0.95, 1.0), Color.b > 0.5 * Color.r ? 0.8 : 0.45);
float2 back = at + ray.xy / ray.z * 34.0, front = at + ray.xy / ray.z * 7.0;
float2 inside = clamp(back, -0.5 * span, 0.5 * span);
float gap = span.x * 0.5 - abs(inside.x);
float level = frac((back.y + 0.5 * span.y) / 38.0);
float3 behind = cold * (0.55 + 1.3 * exp(-gap / 9.0)) * (0.45 + 0.65 * level) * (abs(back.x) > span.x * 0.5 ? 0.75 : 1.0);
float3 glow = behind;
for (int k = 1; k >= 0; --k)
{
    float2 q = at + ray.xy / ray.z * (7.0 + 13.0 * float(k)); // the second row stands 13 cm deeper
    float row = floor((q.y + 0.5 * span.y) / 38.0), foot = (q.y + 0.5 * span.y) - row * 38.0;
    float cell = floor(q.x / 7.6 + 0.37 * float(k));
    float4 lot = chance.dice(cell * 3.0 + row * 171.0 + seed + 1000.0 * float(k)), kind = chance.dice(floor(cell / 4.0) * 5.0 + row * 57.0 + seed);
    float across = (frac(q.x / 7.6 + 0.37 * float(k)) - 0.5) * 7.6;
    float tall = kind.x < 0.3 ? 12.2 : lerp(21.0, 30.0, kind.y);
    float share = foot / tall;
    float body = kind.x < 0.3 ? 3.2 : lerp(1.25, 3.3, smoothstep(0.98, 0.60, share)); // cans and bottles
    float there = smoothstep(0.12 + 0.6 * Pixel, -0.12 - 0.6 * Pixel, abs(across) - body) * smoothstep(0.5 + Pixel, 0.0, foot - tall) * step(abs(q.x), span.x * 0.5 - 3.0) * step(row, floor(span.y / 38.0) - 1.0 + step(tall, fmod(span.y, 38.0) - 2.0)) * step(0.12, lot.x);
    float round2 = across / body;
    float3 drink = 0.30 + 0.32 * cos(6.2832 * (kind.z + float3(0.0, 0.30, 0.62)));
    float3 through = behind * drink * (0.50 + 0.5 * sqrt(saturate(1.0 - round2 * round2))) * (0.9 + 0.8 * smoothstep(0.55, 0.95, abs(round2)));
    float label = step(0.22, share) * step(share, 0.56);
    float3 paper = lerp(float3(0.8, 0.78, 0.72), 0.35 + 0.35 * cos(6.2832 * (kind.w + float3(0.1, 0.45, 0.8))), step(0.35, frac(share * 9.0 + 0.3 * sin(across))));
    float3 tin = kind.x < 0.3 ? paper * cold * (0.20 + 0.32 * sqrt(saturate(1.0 - round2 * round2))) : lerp(through, paper * cold * 0.30 * sqrt(saturate(1.0 - 0.8 * round2 * round2)), label);
    tin = share > 0.93 && kind.x >= 0.3 ? float3(0.12, 0.02, 0.02) + 0.05 * cold : tin;
    tin += cold * 0.55 * smoothstep(0.16, 0.05, abs(abs(round2) - 0.70)) * (1.0 - label * 0.5);
    glow = lerp(glow, tin * lerp(1.0, 0.72, float(k)), there);
}
Glow = glow * 1.35 * Level * (max(Color.r, Color.g) > 0.02 ? 1.0 : 0.0);
Base = float3(0.05, 0.05, 0.05);
Rough = 0.12;
Shine = 0.7;
"""

POSTER = """
// A poster with light behind it: one of the five at the foot of Screens.png, 400 by 600 points each.
float4 lots = chance.dice(seed * 3.0 + 5.0);
float2 uv = float2(at.x / span.x + 0.5, 0.5 - at.y / span.y);
float shape = span.x / span.y; // the picture is 2 to 3; a wider box shows its middle
uv = shape > 0.6667 ? float2(uv.x, 0.5 + (uv.y - 0.5) * 0.6667 / shape) : float2(0.5 + (uv.x - 0.5) * shape / 0.6667, uv.y);
float shown = floor(lots.x * 5.0);
float3 print = Texture2DSampleLevel(Screens, ScreensSampler, float2(shown * 0.1953125, 0.703125) + clamp(uv, 0.004, 0.996) * float2(0.1953125, 0.29296875), log2(max(Pixel * 400.0 / span.x, 1.0))).rgb;
float2 gap = span * 0.5 - abs(at);
float tubes = 0.86 + 0.14 * cos(at.x * 6.2832 / 24.0);
float3 warm = lerp(Color / max(max(Color.r, Color.g), 0.01), float3(1.0, 0.94, 0.86), 0.7);
Glow = (print * 1.9 + 0.02) * warm * tubes * (1.0 - 0.5 * exp(-gap.x / 5.0)) * (1.0 - 0.45 * exp(-gap.y / 7.0)) * Level * saturate(max(Color.r, Color.g));
Base = print * 0.25;
Rough = 0.16;
Shine = 0.5;
"""

LIT = CHANCE + FACE + """
float seed = floor(Share * 4096.0);
float longest = max(size.x, size.y), narrow = min(size.x, size.y);
Base = float3(0.05, 0.05, 0.05);
Rough = 0.5;
Shine = 0.5;
Bend = Facing;
Glow = float3(0.0, 0.0, 0.0);
bool upright = narrow <= 8.5 && longest >= 20.0 && size.z >= 18.0;
bool front = !lying && span.x > narrow + 2.0;
if (size.z <= 15.0 && narrow >= 12.0)
{
""" + LAMP + """
}
else if (upright && !front)
{
    Glow = Color * 0.05; // the edge of a pane
}
else if (upright && narrow > 2.2 && longest > 100.0 && size.z > 140.0)
{
    float2 pane = span, uv = float2(at.x / span.x + 0.5, 0.5 - at.y / span.y);
    float lit = max(Color.r, Color.g) > 0.02 ? 1.0 : 0.0;
""" + ROOM + FILM + WARP + """
    Glow = light * (1.0 - film * 0.3) * lerp(1.0, saturate(max(Color.r, Color.g)), lit) * Level;
    Base += float3(0.30, 0.28, 0.25) * film * 0.12;
    Rough = saturate(0.05 + 0.2 * film + 0.25 * grease * grease);
    Shine = 1.0; // two faces of glass mirror twice as much as one
    Bend = normalize(Facing + right * tilt.x + upward * tilt.y);
}
else if (upright && size.z < 135.0 && (size.z < 100.0 || longest > 1.35 * size.z))
{
""" + SCREEN + """
}
else if (upright && (narrow < 0.9 || narrow > 2.0))
{
""" + POSTER + """
}
else if (upright)
{
""" + COOLER + """
}
else
{
    // Strips, small bulbs and night lights: a bright heart that fades towards the outline.
    float heart = pow(saturate(dot(Eye, Facing)), 0.7);
    float2 gap = span * 0.5 - abs(at);
    float edge = saturate(min(gap.x, gap.y) / max(0.35 * min(span.x, span.y), 0.01));
    Glow = Color * lerp(0.45, 2.1, heart * (0.4 + 0.6 * edge * (2.0 - edge))) * Level;
}
"""

# M_Room gets its axes from how the picture's coordinates run over the screen, so any flat pane will do and its size is known.
PANE = CHANCE + """
float turnedness = DUvX.x * DUvY.y - DUvX.y * DUvY.x;
turnedness = abs(turnedness) < 1.0e-14 ? 1.0e-14 : turnedness;
float3 across = (DAtX * DUvY.y - DAtY * DUvX.y) / turnedness, down = (DAtY * DUvX.x - DAtX * DUvY.x) / turnedness;
float2 pane = clamp(float2(length(across), length(down)), float2(5.0, 5.0), float2(2000.0, 2000.0)), span = pane;
float3 right = across / max(length(across), 0.0001), upward = -down / max(length(down), 0.0001);
float3 ray = float3(-dot(Eye, right), -dot(Eye, upward), max(dot(Eye, Facing), 0.03));
// Coordinates beyond 1 belong to the next window, which is another room.
float2 cell = floor(Uv), uv = Uv - cell;
float2 at = float2(uv.x - 0.5, 0.5 - uv.y) * pane;
float seed = floor((Seed < 0.0 ? Share : frac(Seed)) * 4096.0) + cell.x * 37.0 + cell.y * 101.0;
float lit = Level >= 0.0 ? step(0.5, Level) : step(chance.dice(seed * 11.0 + 19.0).x, Lit);
lit *= step(0.02, max(Color.r, Color.g));
""" + ROOM + FILM + WARP + """
Glow = light * (1.0 - film * 0.3) * lerp(1.0, max(Color.r, Color.g), lit);
Base += float3(0.30, 0.28, 0.25) * film * 0.12;
Rough = saturate(0.05 + 0.2 * film + 0.25 * grease * grease);
Shine = 1.0;
Bend = normalize(Facing + right * tilt.x + upward * tilt.y);
if (Bars > 0.5 && !shop)
{
    float2 gap = pane * 0.5 - abs(at);
    float2 middle = float2(abs(at.x), abs(at.y - pane.y * 0.21));
    float wood = max(max(4.6 - gap.x, 4.6 - gap.y), max(2.4 - middle.x, 2.0 - middle.y));
    float frame = smoothstep(-0.5 * Pixel, 0.5 * Pixel, wood);
    float shadow = exp(-max(-wood, 0.0) / 1.6);
    Glow *= (1.0 - frame) * (1.0 - 0.5 * shadow);
    Base = lerp(Base, last.w < 0.6 ? float3(0.52, 0.50, 0.46) : float3(0.07, 0.045, 0.03), frame);
    Rough = lerp(Rough, 0.55, frame);
    Shine = lerp(Shine, 0.4, frame);
}
"""

SHADE = CHANCE + """
float3 Bearing = float3(dot(Facing, AxisX), dot(Facing, AxisY), dot(Facing, AxisZ)); // the normal along the lamp's own axes
// Where on the shade: 0 at its lower rim, 1 at the upper one. The heights are those of the lamps in Core/PropModels.h.
float z = Inside.z;
float foot = z < 0.0 ? -115.0 : z < 100.0 ? 22.0 : z < 170.0 ? 132.0 : 184.0, tall = z < 0.0 ? 9.0 : z < 100.0 ? 24.0 : z < 170.0 ? 28.0 : 22.0;
float share = saturate((z - foot) / tall);
float2 out_of = Inside.xy - float2(0.0, z > 170.0 ? 8.0 : 0.0);
float round2 = atan2(out_of.y, out_of.x);
float seed = floor(Share * 4096.0);
float bulb = 0.42, wide = z < 0.0 ? 100.0 : tall * 0.36;
float off = (share - bulb) * tall / wide;
// Straight before the bulb the cloth glows most. Up and down it fades, and the seam and the rims are double cloth.
float near = 1.0 / (1.0 + 1.5 * off * off);
float facing = saturate(dot(Eye, Facing));
float heart = lerp(0.62, 1.0, facing * facing);
float close = saturate(1.6 - Pixel * 7.0);
float warp = sin(round2 * 190.0) * sin(z * 21.0), slub = chance.value(float2(round2 * 60.0, z * 1.3 + seed)) - 0.5 + 0.7 * (chance.value(float2(round2 * 9.0, z * 6.0 + seed)) - 0.5);
float weave = 1.0 + close * 0.13 * warp + saturate(1.6 - Pixel * 2.0) * 0.26 * slub;
float edge = min(share, 1.0 - share) * tall;
float hem = z < 0.0 ? 1.0 : lerp(0.34, 1.0, smoothstep(0.75 - 0.3 * Pixel, 0.95 + 0.6 * Pixel, edge));
float seam = z < 0.0 ? 1.0 : 1.0 - 0.45 * smoothstep(0.045, 0.03, abs(frac(round2 / 6.2832 + 0.21) - 0.5));
float inner = dot(Bearing.xy, out_of) < 0.0 && z > 0.0 ? 1.7 : 1.0;
float3 tone = lerp(Color, Color * float3(1.0, 0.80, 0.56), saturate(abs(off) * 0.8)); // redder where less comes through
Glow = tone * lerp(0.32, 1.75, near) * heart * weave * hem * seam * inner * Level;
Base = float3(0.52, 0.46, 0.36) * (0.8 + 0.2 * weave) * hem;
Rough = 0.95;
if (abs(z) < 12.0)
{
    // A naked bulb: opal glass, brightest in the middle.
    Glow = Color * lerp(0.7, 2.6, facing * facing) * Level;
    Base = float3(0.5, 0.48, 0.44);
    Rough = 0.25;
}
"""

PAINT = CHANCE + """
float3 Bearing = float3(dot(Facing, AxisX) / max(length(AxisX), 0.0001), dot(Facing, AxisY) / max(length(AxisY), 0.0001), dot(Facing, AxisZ) / max(length(AxisZ), 0.0001));
// Lacquer of cars, and with a roughness over 0.4 the plain enamel of doors, cupboards and buses.
float3 at = Inside * float3(length(AxisX), length(AxisY), length(AxisZ));
float seed = floor(Share * 512.0);
float4 lots = chance.dice(seed * 3.0 + 5.0);
float lacquer = smoothstep(0.42, 0.34, Roughness);
float facing = saturate(dot(Eye, Facing)), side = 1.0 - facing;
float level = saturate(Facing.z);
bool ahead = abs(Bearing.x) > abs(Bearing.y);
float2 flat = abs(Bearing.z) > 0.72 ? at.xy : float2(ahead ? at.y : at.x, at.z);
float lod = log2(max(Pixel * 1024.0 / 96.0, 1.0));
float4 smudge = Texture2DSampleLevel(Smudges, SmudgesSampler, float2(flat.x, -flat.y) / 96.0 + lots.xy, lod);
float4 broad = Texture2DSampleLevel(Smudges, SmudgesSampler, float2(flat.x, -flat.y) / 410.0 + lots.zw, max(lod - 2.1, 0.0));
// Flakes: metallic colour is brightest where one looks straight at it, and single flakes light up close by.
float metal = Metallic * lacquer;
float3 tone = Color * lerp(1.0, lerp(1.22, 0.62, sqrt(side)), metal);
float close = saturate(1.3 - Pixel * 9.0) * metal;
if (close > 0.0)
{
    float3 grain = floor(at * 11.0);
    float4 flake = chance.dice(grain.x + grain.y * 57.0 + grain.z * 113.0 + floor(facing * 24.0) * 7.0);
    tone *= 1.0 + close * (0.5 * (flake.x - 0.5) + 2.6 * step(0.985, flake.y));
}
// Road dirt up to the knee, thrown higher behind the wheels, and thin veils that rain has drawn down the doors.
float high = at.z + 26.0 * (broad.r - 0.5) + 10.0 * (smudge.r - 0.5);
float mud = smoothstep(52.0, 12.0, high) * (0.25 + 0.6 * smudge.r) * lerp(0.5, 1.0, lots.x) * Dirt;
float veil = (0.05 + 0.20 * smudge.r * broad.r) * (0.4 + 0.6 * lots.y) * Dirt;
// Ash has been coming down for minutes: a thin grey skin on everything level, in clouds and flakes, wiped where somebody brushed past.
float ash = 0.0;
if (level > 0.4 && Ash > 0.0)
{
    float cloud = 0.6 * chance.value(at.xy / 37.0 + lots.xy * 90.0) + 0.4 * chance.value(at.xy / 9.0 + lots.zw * 90.0);
    float flakes = Texture2DSampleLevel(Smudges, SmudgesSampler, at.yx / 61.0 + lots.zw, max(lod + 0.6, 0.0)).a;
    ash = smoothstep(0.45, 0.97, level) * saturate(0.10 + 0.62 * cloud + 1.1 * flakes) * (1.0 - 0.8 * smudge.g) * Ash;
}
float loose = saturate(max(mud, max(veil, ash * 0.8)));
float cover = max(loose, saturate(Own.r));
float3 dust = lerp(float3(0.115, 0.095, 0.075), float3(0.30, 0.285, 0.265), saturate(ash / max(loose, 0.01)));
dust = lerp(dust, float3(0.16, 0.145, 0.12), saturate(Own.r / max(cover, 0.01) - loose));
// Enamel is rolled on or baked from powder. Either way it has the skin of an orange, and hands leave more on it than on a car.
float enamel = (1.0 - lacquer) * Full;
float3 skin = float3(0.0, 0.0, 0.0);
[branch] if (enamel > 0.01)
{
    skin = Texture2DSampleLevel(Skin, SkinSampler, flat / 15.0 + lots.zw, log2(max(Pixel * 1024.0 / 15.0, 1.0))).rgb * 2.0 - 1.0;
}
tone *= 1.0 + enamel * (0.04 * skin.z + 0.05 * (broad.r - 0.4) - 0.10 * smudge.b);
float bare = saturate(Own.b), scratch = max(saturate(smudge.g * 3.2 - 2.35) * saturate(1.5 - Pixel * 3.0) * lacquer, bare);
Base = lerp(lerp(tone, tone * 0.5 + 0.16, scratch), dust, cover);
Open = lerp(Own.g, 1.0, 0.5 * cover); // dust fills a seam
Metal = metal * (1.0 - cover);
float dull = max(Roughness, 0.2) + enamel * (0.06 * skin.z + 0.10 * (smudge.g - 0.3) + 0.14 * smudge.b + 0.10 * smudge.r * smudge.r);
Rough = lerp(lerp(dull, 0.42, lacquer * 0.7), 0.95, cover);
Coat = lacquer * (1.0 - 0.85 * cover) * (1.0 - 0.7 * bare);
CoatRough = saturate(0.045 + 0.10 * veil + 0.28 * cover * cover + 0.10 * grease_of(smudge.b) + 0.25 * scratch);
// Nobody sprays a car quite smooth: the skin of an orange, a wave every 6 mm. Water stands on it in drops.
float peel = 0.0065 * saturate(1.25 - Pixel * 2.2) * lacquer;
float3 waves = float3(sin(dot(at, float3(9.1, 3.7, 4.3)) + 2.0 * sin(at.z * 3.1)), sin(dot(at, float3(-3.3, 9.7, 2.9)) + 2.0 * sin(at.x * 2.7)), sin(dot(at, float3(2.3, -4.1, 9.9)) + 2.0 * sin(at.y * 2.9)));
float3 slope = waves * peel + 0.0035 * lacquer * float3(sin(at.y * 0.21 + at.z * 0.17), sin(at.x * 0.13 + at.z * 0.23), sin(at.x * 0.19 - at.y * 0.11));
float3 raised = 0.10 * enamel * (abs(Bearing.z) > 0.72 ? float3(skin.xy, 0.0) : ahead ? float3(0.0, skin.xy) : float3(skin.x, 0.0, skin.y));
slope += AxisX * (raised.x / max(length(AxisX), 0.0001)) + AxisY * (raised.y / max(length(AxisY), 0.0001)) + AxisZ * (raised.z / max(length(AxisZ), 0.0001));
float wet = smudge.a * Wet * (1.0 - mud);
Bend = normalize(Facing + slope * (1.0 - cover) + (wet > 0.02 ? (frac(float3(smudge.a * 5.0, smudge.a * 9.0, smudge.a * 13.0)) - 0.5) * 0.5 * saturate(1.4 - Pixel * 4.0) : float3(0.0, 0.0, 0.0)));
CoatRough = lerp(CoatRough, 0.02, saturate(wet * 3.0));
Coat = max(Coat, saturate(wet * 3.0) * lacquer);
""".replace("grease_of(smudge.b)", "smudge.b")

# What goes in, with how many numbers, 0 for a picture, and what comes out.
SPACE = {"Inside": 3, "AxisX": 3, "AxisY": 3, "AxisZ": 3}
VIEW = {"Facing": 3, "Eye": 3, "Pixel": 1, "Share": 1}
RESULT = {"Glow": 3, "Base": 3, "Rough": 1, "Shine": 1, "Bend": 3}
SHADERS = {
    "M_Glass": (GLASS, {**SPACE, **VIEW, "Color": 3, "Roughness": 1, "Cube": 1, "Shade": 1, "Frost": 1, "Soot": 1, "Burnt": 1, "Dirt": 1, "Full": 1, "Smudges": 0},
                {"Base": 3, "Cover": 1, "Rough": 1, "Bend": 3, "Glow": 3}),
    "M_Paint": (PAINT, {**SPACE, **VIEW, "Color": 3, "Own": 3, "Roughness": 1, "Metallic": 1, "Dirt": 1, "Ash": 1, "Wet": 1, "Full": 1, "Smudges": 0, "Skin": 0},
                {"Base": 3, "Metal": 1, "Rough": 1, "Coat": 1, "CoatRough": 1, "Bend": 3, "Open": 1}),
    "M_LitPane": (LIT, {**SPACE, **VIEW, "Color": 3, "Level": 1, "Clock": 1, "Grain": 1, "Full": 1, "Rooms": 0, "Screens": 0, "Smudges": 0}, RESULT),
    "M_Room": (PANE, {"Uv": 2, "DAtX": 3, "DAtY": 3, "DUvX": 2, "DUvY": 2, **VIEW, "Color": 3, "Seed": 1, "Level": 1, "Lit": 1, "Bars": 1, "Clock": 1, "Grain": 1, "Full": 1,
                      "Rooms": 0, "Smudges": 0}, RESULT),
    "M_Shade": (SHADE, {**SPACE, **VIEW, "Color": 3, "Level": 1}, {"Glow": 3, "Base": 3, "Rough": 1}),
    **{name: (CHANCE + code, inputs, results) for name, (code, inputs, results) in peak_stuff.SHADERS.items()},
}


# --- For Unreal ----------------------------------------------------------------------------------------------------

NUMBERS = {
    "M_Glass": {"Roughness": 0.05, "Cube": 1.0, "Shade": 0.0, "Frost": 0.0, "Soot": 0.0, "Dirt": 1.0},
    "M_Paint": {"Roughness": 0.25, "Metallic": 0.0, "Dirt": 0.0, "Ash": 0.0, "Wet": 0.0},
    "M_Room": {"Lit": 0.35, "Bars": 0.0},
    **{name: {"Roughness": 0.85, "Metallic": 0.0, "Cube": 1.0} for name in peak_stuff.SHADERS},  # as in the recipes of init_unreal.py
}
COLOURS = {"M_Glass": (0.32, 0.45, 0.47), "M_Paint": (0.4, 0.4, 0.4), "M_LitPane": (1.5, 1.25, 0.9), "M_Room": (1.0, 1.0, 1.0), "M_Shade": (1.7, 0.85, 0.3),
           **{name: (0.4, 0.4, 0.4) for name in peak_stuff.SHADERS}}
OWN = {"M_Glass": {"Burnt": (0, 1.0)}, "M_LitPane": {"Level": (0, 1.0)}, "M_Shade": {"Level": (0, 1.0)}, "M_Room": {"Seed": (3, -1.0), "Level": (4, -1.0)}}  # custom numbers of an instance: which, and what counts without it
PROPERTIES = {"Base": "MP_BASE_COLOR", "Cover": "MP_OPACITY", "Rough": "MP_ROUGHNESS", "Bend": "MP_NORMAL", "Glow": "MP_EMISSIVE_COLOR", "Metal": "MP_METALLIC",
              "Shine": "MP_SPECULAR", "Coat": "MP_CUSTOM_DATA0", "CoatRough": "MP_CUSTOM_DATA1", "Open": "MP_AMBIENT_OCCLUSION"}
tried = set()


def connect(node, output, name):
    """Joins a node to an input of its material. Python knows no names for those of the clear coat."""
    if name in ("MP_CUSTOM_DATA0", "MP_CUSTOM_DATA1"):
        return unreal.PeakBake.connect_coat(node, output, name == "MP_CUSTOM_DATA1")
    return unreal.MaterialEditingLibrary.connect_material_property(node, output, getattr(unreal.MaterialProperty, name))


@functools.lru_cache(None)
def description(name):
    """How peak_assets.import_texture is asked for a picture: the file, its name there, its role, and the largest size."""
    if name in PICTURES:
        return ROOT / "Assets" / "Built" / "Shine" / f"{name}.png", f"Shine{name}", "color" if PICTURES[name] else "mask", 0
    import peak_surface
    path, most = peak_stuff.file_of(name)
    return path, path.stem, peak_surface.PICTURES[peak_stuff.PICTURES[name][1]][1], most


def picture(name):
    """The texture of a picture, brought in when it is missing or the file has changed."""
    import peak_assets
    path, title, role, most = description(name)
    texture = peak_assets.import_texture(path.read_bytes(), path.suffix.lower(), title, role, "WORLD", most)
    # Unreal cannot tell how large a picture is seen that only shader code reads, so it would load it too small.
    settled = {"never_stream": True}
    if name in PICTURES:
        settled["compression_settings"] = unreal.TextureCompressionSettings.TC_BC7  # soft gradients turn to steps in the usual one
    if any(texture.get_editor_property(key) != value for key, value in settled.items()):
        for key, value in settled.items():
            texture.set_editor_property(key, value)
        if not unreal.EditorAssetLibrary.save_loaded_asset(texture, False):
            raise RuntimeError(f"{name} could not be saved")
    return texture


@functools.lru_cache(None)
def place_of(name):
    """Where the texture of a picture is, or would be. Nothing when its file has not been fetched."""
    import peak_assets
    path, title, role, most = description(name)
    return peak_assets.texture_path(path.read_bytes(), title, role, "WORLD", most)[0] if path.is_file() else None


def missing(material):
    """Whether peak_assets.py has yet to bring in what this material shows. While the editor starts nothing is imported, that can go wrong."""
    if not unreal.is_editor():  # the running game makes no materials, and cannot ask
        return True
    places = [place_of(name) for name, count in SHADERS[material][1].items() if not count]
    return not all(place and unreal.EditorAssetLibrary.does_asset_exist(place) for place in places)


def renew():
    """The last step of peak_assets.py: the pictures, and the materials that have waited for them."""
    place_of.cache_clear()
    for name in {**PICTURES, **peak_stuff.PICTURES}:
        try:
            picture(name)
        except Exception as error:  # the materials that show it stay as they are
            unreal.log_warning(f"Peak: {name} could not be imported: {error}")
    import init_unreal
    init_unreal.MATERIALS = init_unreal.materials()
    init_unreal.main()


def tinted(graph, material):
    """The colour that the game sets. Lacquer also takes one from each instance, for hundreds of cars in one draw call."""
    colour = graph.mask(graph.vector("Color", (*COLOURS[material], 1.0)), "rgb")
    if material != "M_Paint":
        return colour
    return graph.code("return Color * Each;", "FLOAT3", Color=colour, Each=graph.instance_data(0, (1.0, 1.0, 1.0)))


def source(graph, material, name):
    """The node behind one input of a shader."""
    e = unreal
    if name in PICTURES or name in peak_stuff.PICTURES:
        kind = {"color": "COLOR", "normal": "NORMAL"}.get(description(name)[2], "LINEAR_COLOR" if name in PICTURES else "MASKS")
        return graph.node(e.MaterialExpressionTextureObject, texture=picture(name), sampler_type=getattr(e.MaterialSamplerType, f"SAMPLERTYPE_{kind}"))
    if name.startswith("Axis"):
        turn = graph.node(e.MaterialExpressionTransform, transform_source_type=e.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE,
                          transform_type=e.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        return graph.link(graph.constant(*[1.0 if axis == name[-1] else 0.0 for axis in "XYZ"]), turn)
    if name.startswith("D") and name[-1] in "XY":  # how a place or a coordinate changes from one pixel to the next
        what = graph.node(e.MaterialExpressionTextureCoordinate) if name[1:3] == "Uv" else graph.node(
            e.MaterialExpressionWorldPosition, world_position_shader_offset=e.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
        return graph.link(what, graph.node(e.MaterialExpressionDDX if name[-1] == "X" else e.MaterialExpressionDDY))
    if name in OWN.get(material, {}):  # only the vertex shader can read these, so they are handed on from there
        index, default = OWN[material][name]
        return graph.link(graph.node(e.MaterialExpressionPerInstanceCustomData, data_index=index, const_default_value=default), graph.node(e.MaterialExpressionVertexInterpolator))
    if name in NUMBERS.get(material, {}):
        return graph.scalar(name, NUMBERS[material][name])
    return {
        "Inside": lambda: graph.node(e.MaterialExpressionLocalPosition, local_origin=e.LocalPositionOrigin.INSTANCE),
        "Facing": lambda: graph.node(e.MaterialExpressionVertexNormalWS),
        "Eye": lambda: graph.node(e.MaterialExpressionCameraVectorWS),
        "Pixel": lambda: graph.link(graph.node(e.MaterialExpressionPixelDepth), graph.node(e.MaterialExpressionMultiply, const_b=0.002), "A"),  # its width in cm at 720p
        "Share": lambda: graph.node(e.MaterialExpressionPerInstanceRandom),
        "Uv": lambda: graph.node(e.MaterialExpressionTextureCoordinate),
        "Part": lambda: graph.node(e.MaterialExpressionTextureCoordinate),
        "Clock": lambda: graph.node(e.MaterialExpressionTime),
        "Grain": lambda: graph.code("return InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);", "FLOAT1"),  # from 0 to 1, another one in each pixel and frame
        "Full": lambda: graph.cheap(graph.constant(1.0), graph.constant(0.0)),
        "Color": lambda: tinted(graph, material),
        "Own": lambda: graph.code("return lerp(float3(0.0, 1.0, 0.0), Painted, Masked);", "FLOAT3", Painted=(graph.texture("MaskMap", "mask"), "RGB"), Masked=graph.scalar("Masked", 0.0)),
    }[name]()


def shader(material, name, low=None):
    """One node with the code and an output for every result. When Unreal refuses that, init_unreal.py calls a second time,
    and each result gets a node of its own; the compiler finds out that they share their work. low has nodes for some of the
    results, which stand there instead on the level Low."""
    import peak_assets
    graph = peak_assets.Graph(material)
    code, inputs, outputs = SHADERS[name]

    def out(source, key):
        graph.out(graph.cheap(source, low[key]) if key in (low or {}) else source, PROPERTIES[key])
    if missing(name):
        code = re.sub(r"Texture2DSampleLevel\(\w+, \w+, ", "chance.none(", code)
        inputs = {key: count for key, count in inputs.items() if count}
    separate = name in tried
    tried.add(name)
    sources = {key: source(graph, name, key) for key in inputs}
    types = {key: f"float{count}" if count > 1 else "float" for key, count in outputs.items()}
    for first in list(outputs) if separate else list(outputs)[:1]:
        others = [key for key in outputs if key != first]
        pins, more = [], []
        for key in inputs:
            pins.append(unreal.CustomInput())
            pins[-1].set_editor_property("input_name", key)
        for key in others:
            more.append(unreal.CustomOutput())
            more[-1].set_editor_property("output_name", key)
            more[-1].set_editor_property("output_type", getattr(unreal.CustomMaterialOutputType, f"CMOT_FLOAT{outputs[key]}"))
        start = "".join(f"{types[key]} {key} = ({types[key]})0;\n" for key in (outputs if separate else [first]))
        settings = {} if separate else {"additional_outputs": more}
        node = graph.node(unreal.MaterialExpressionCustom, description=name, code=f"{start}{code}\nreturn {first};", inputs=pins,
                          output_type=getattr(unreal.CustomMaterialOutputType, f"CMOT_FLOAT{outputs[first]}"), **settings)
        for key, given in sources.items():
            graph.link(given, node, key)
        out(node, first)
        if not separate:
            for key in others:
                out((node, key), key)
    material.set_editor_property("tangent_space_normal", "Bend" not in outputs)
    return graph


def solid(material, name):
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT if name == "M_Paint" else unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    shader(material, name)


def glass(material):
    """What the pane mirrors is added to what is seen through it, so a clear pane keeps bright reflections. Both of its faces
    mirror 4 percent, which is what a specular of 1 stands for."""
    import peak_assets
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    material.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    peak_assets.optional(material, allow_front_layer_translucency=True)
    graph = shader(material, "M_Glass")
    graph.out(graph.constant(1.0), "MP_SPECULAR")


def over(name, recipe):
    """A material of peak_stuff.py. Its recipe in init_unreal.py gives a node for each result, for Low and for as long as the pictures are missing."""
    def build(material):
        import peak_assets
        plain = recipe(material)
        if not missing(name):
            graph = peak_assets.Graph(material)
            shader(material, name, {"Shine": graph.constant(0.5), "Open": graph.constant(1.0), **plain})
            return
        for key, node in plain.items():
            connect(node, "", PROPERTIES[key])
        material.set_editor_property("tangent_space_normal", False)
    return build


def materials():
    """Name, version and recipe, for the table in init_unreal.py. Raise a version when its shader or its pictures change."""
    rows = (
        ("M_Glass", 3, glass),
        ("M_Paint", 4, lambda material: solid(material, "M_Paint")),
        ("M_LitPane", 3, lambda material: solid(material, "M_LitPane")),
        ("M_Room", 2, lambda material: solid(material, "M_Room")),
        ("M_Shade", 1, lambda material: solid(material, "M_Shade")),
    )
    return tuple(aged(*row) for row in rows)


def aged(name, version, recipe):
    """Without its pictures a material counts as older, so it is built again when they are there."""
    return name, version - missing(name), recipe
