"""The materials of everything beyond the houses around the arena: M_City, M_NightSky, M_Column and M_Blink.

init_unreal.py builds them with its own small functions, which arrive here as `kit`. The pictures come from Assets/Built/Sky, drawn by
Tools/assets/build_sky.py, and are imported here when a material that needs them is made. Tools/preview/skyline compiles the same
shader code for the processor, so whoever changes a formula can look at it without Unreal. For that the code keeps to what
Tools/preview/skyline/hlsl.h knows, and every whole number that goes into a hash stays below 4096, or patterns tear.
"""
import hashlib
import pathlib

import unreal

PICTURES = pathlib.Path(__file__).resolve().parents[2] / "Assets" / "Built" / "Sky"
FOLDER = "/Game/Peak/Real/Sky"
TAG = "PeakImport"

# name: compression, sRGB. Lights has a window in every pixel, which no block compression survives.
TEXTURES = {
    "Facades": ("TC_BC7", False),
    "Parts": ("TC_BC7", False),
    "Lights": ("TC_EDITOR_ICON", True),
    "Billows": ("TC_BC7", False),
    "Clouds": ("TC_BC7", True),
}

# What the engine's fog leaves of a light on its way to the eye. Its numbers come from CityAir in Core/Hour.h.
AIR = """
struct Haze
{
    float left(float4 Air, float3 away, float eye)
    {
        float2 fall = Air.yw * away.z;
        float2 thick = Air.xz * exp2(-Air.yw * eye);
        float2 run = float2(abs(fall.x) > 0.0005 ? (1.0 - exp2(-fall.x)) / fall.x : 0.693, abs(fall.y) > 0.0005 ? (1.0 - exp2(-fall.y)) / fall.y : 0.693);
        return max(exp2(-min(dot(thick, run) * length(away), 60.0)), 0.04);
    }
};
Haze haze;
"""

# The clear sky after sunset, which the dome shows and the windows mirror. In deep night all its colours are black. They come from
# LookOfHour in Core/Hour.h.
EVENING = """
struct Evening
{
    float3 sky(float3 way, float3 High, float3 Low, float3 Glow, float2 Sunset)
    {
        float up = max(way.z, 0.0), toward = dot(way.xy / max(length(way.xy), 0.0001), Sunset);
        float3 clear = lerp(High, Low * (0.72 + 0.28 * toward), exp(-up * 4.2));
        clear += Low * float3(0.75, 0.62, 0.30) * exp(-up * 6.5 + (toward - 1.0) * 1.6);
        return clear + Glow * exp(-up * 15.0 + (toward - 1.0) * 2.6);
    }
};
Evening evening;
"""

# A room with one lamp, as the window shows it. The pane is not a picture: the ray goes on to the wall, the floor or the ceiling that
# it meets, so from below one sees ceilings and from above floors, and no two windows look alike.
ROOM = """
struct Room
{
    // at: place in the pane, 0 to 1 to the right and up. ray: the way of the eye, x right, y up, z into the room. size in cm.
    // luck: four numbers of this window. Returns the light, about 1 next to the lamp.
    float office(float2 at, float3 ray, float3 size, float4 luck)
    {
        float3 from = float3(at * size.xy, 0.0);
        float3 way = float3(abs(ray.x) < 0.001 ? 0.001 : ray.x, abs(ray.y) < 0.001 ? 0.001 : ray.y, max(ray.z, 0.05));
        float3 reach = float3(((way.x > 0.0 ? size.x : 0.0) - from.x) / way.x, ((way.y > 0.0 ? size.y : 0.0) - from.y) / way.y, size.z / way.z);
        float close = min(reach.x, min(reach.y, reach.z));
        float3 hit = from + way * close;
        float high = hit.y / size.y;
        if (close == reach.y)
        {
            // Lamps in rows across the ceiling, desks and a dull carpet below.
            float2 tile = frac(float2(hit.x / 120.0, hit.z / 240.0 + luck.x));
            float lamp = step(abs(tile.x - 0.5), 0.36) * step(abs(tile.y - 0.5), 0.13);
            return way.y > 0.0 ? 0.42 + 2.6 * lamp : 0.22 + 0.16 * step(frac(hit.z / 210.0 + luck.y), 0.4);
        }
        float wall = lerp(0.36, 0.72, smoothstep(0.0, 0.85, high)) * (close == reach.z ? 0.85 : 1.0);
        float clutter = step(high, 0.22 + 0.14 * step(0.5, frac(hit.x / 170.0 + luck.z)));
        return wall * (1.0 - 0.45 * clutter);
    }
    float home(float2 at, float3 ray, float3 size, float4 luck)
    {
        float3 from = float3(at * size.xy, 0.0);
        float3 way = float3(abs(ray.x) < 0.001 ? 0.001 : ray.x, abs(ray.y) < 0.001 ? 0.001 : ray.y, max(ray.z, 0.05));
        float3 reach = float3(((way.x > 0.0 ? size.x : 0.0) - from.x) / way.x, ((way.y > 0.0 ? size.y : 0.0) - from.y) / way.y, size.z / way.z);
        float close = min(reach.x, min(reach.y, reach.z));
        float3 hit = from + way * close;
        // Either a shade that hangs from the ceiling or a lamp beside the sofa.
        bool hangs = luck.x > 0.4;
        float3 lamp = float3(size.x * lerp(0.2, 0.8, luck.y), size.y * (hangs ? 0.74 : 0.42), size.z * lerp(0.35, 0.8, luck.z));
        float3 gap = hit - lamp;
        float light = 0.14 + 1.5 / (1.0 + dot(gap, gap) / 9000.0);
        light *= close == reach.y ? (way.y > 0.0 ? 0.9 : 0.45) : 0.8;
        light *= 1.0 - 0.5 * step(hit.y, 85.0 + 60.0 * step(0.62, frac(hit.x / 230.0 + luck.w))); // furniture against the wall
        // The lamp itself, where nothing stands in front of it.
        float3 to = lamp - from;
        float along = dot(to, way) / dot(way, way);
        float3 past = to - way * along;
        light += 3.2 * smoothstep(1.0, 0.45, dot(past, past) / 420.0) * step(along, close);
        // Curtains: drawn, half drawn or none, and they glow like paper.
        float cloth = luck.w < 0.34 ? 1.0 : luck.w < 0.68 ? step(luck.x * 0.3 + 0.12, abs(at.x - 0.5)) : 0.0;
        float folds = 0.82 + 0.18 * sin(at.x * (50.0 + 30.0 * luck.y) + 2.0 * sin(at.x * 9.0 + luck.z * 6.0));
        float glow = folds * lerp(0.34, 0.72, exp(-2.5 * abs(at.y - lamp.y / size.y))) * lerp(0.5, 1.0, luck.z);
        return lerp(light, glow, cloth * 0.92);
    }
};
Room room;
"""

# Look, seed, power and light in the street at its foot, then where fires lie from here and how strong they are, how much
# of their light hangs in the air in front of it, and the storey that burns.
CITY = AIR + EVENING + ROOM + """
static const float Bay[8] = {300.0, 360.0, 360.0, 320.0, 300.0, 240.0, 400.0, 640.0};
static const float Storey[8] = {380.0, 370.0, 360.0, 290.0, 310.0, 370.0, 400.0, 640.0};
static const float Offices[8] = {1.0, 1.0, 1.0, 0.0, 0.0, 0.0, 1.0, 1.0};
static const float Panes[8] = {2.0, 3.0, 2.0, 2.0, 2.0, 2.0, 1.0, 1.0};
static const float Mirror[8] = {0.16, 0.07, 0.07, 0.05, 0.05, 0.05, 0.05, 0.05};
float3 scale = float3(length(AxisX), length(AxisY), length(AxisZ));
float3 ux = AxisX / scale.x, uy = AxisY / scale.y, uz = AxisZ / scale.z;
float3 own = Inside * scale, size = 100.0 * scale;
float3 away = Parameters.WorldPosition_CamRelative;
float far = length(away);
float3 ray = away / far;
int look = int(Data.x + 0.5);
float seed = floor(Data.y + 0.5);
float power = Data.z * After + (1.0 - After);
float sodium = step(0.0, Data.w), street = abs(Data.w) * lerp(1.0, Mains, After);
float4 chance = frac(sin(seed + float4(1.0, 57.0, 113.0, 171.0)) * 43758.5453);
float3 moon = float3(-0.522, -0.668, 0.530), moonlight = float3(0.165, 0.265, 0.332) * MoonLeft;
float3 lamps = lerp(float3(0.62, 0.70, 0.74), float3(1.0, 0.47, 0.13), sodium);
float3 fire = float3(1.0, 0.36, 0.085);
float flicker = 0.88 + 0.08 * sin(Clock * 3.1 + seed) + 0.04 * sin(Clock * 7.3 + seed * 2.0);
float top = Place.z;
float moonlit = smoothstep(800.0, 5200.0, top);
float3 result;
if (look > 7)
{
    // The ground between the houses. Either a lot of the grid with half of the road on every side, or one street along x.
    float2 at = own.xy, edge = 0.5 * size.xy - abs(own.xy);
    float blur = max(length(Dx), length(Dy)), road = 1.0, walk, pool, even = saturate(blur / 900.0);
    if (look > 8)
    {
        // Lamps every 22 m, those on one side between those on the other, where Skyline::DressWay hangs them.
        walk = 1.0 - smoothstep(Data1.w - 15.0, Data1.w + 15.0, edge.y);
        float reach = 0.5 * size.y - Data1.w + 70.0 - (size.y > 2100.0 ? 215.0 : 115.0);
        float2 near = (frac((at.x + 0.5 * size.x + float2(1100.0, 0.0)) / 2200.0 + 0.5) - 0.5) * 2200.0, off = float2(at.y + reach, at.y - reach);
        float2 pools = 1.0 / (1.0 + (near * near + off * off) / 160000.0);
        pool = lerp(dot(pools, pools) * 1.7, 0.42, even);
    }
    else
    {
        road = 1.0 - smoothstep(700.0, 760.0, min(edge.x, edge.y));
        walk = road * smoothstep(430.0, 460.0, min(edge.x, edge.y));
        // A lamp every twenty metres along both kerbs.
        float2 post = float2(edge.x < edge.y ? at.y : at.x, min(edge.x, edge.y) - 420.0);
        float near = (frac(post.x / 2066.0) - 0.5) * 2066.0;
        pool = 1.0 / (1.0 + (near * near + post.y * post.y) / 160000.0);
        pool = lerp(pool * pool * 1.7, 0.30, even);
    }
    float ground = lerp(lerp(0.045, 0.05, chance.x), 0.12, walk);
    float light = road * pool + (1.0 - road) * 0.05;
    result = ground * (float3(0.07, 0.09, 0.10) * Walls + moon.z * moonlight * 0.12);
    result += ground * lamps * street * light * 9.0;
    result += ground * fire * flicker * 1.4 * length(Data1.xy) * (0.4 + 0.6 * road);
}
else
{
    bool level = abs(dot(Facing, uz)) > 0.6;
    float strip = level ? 7.0 : float(look);
    float3 along = level ? ux : normalize(cross(Facing, uz));
    float3 rise = level ? uy : uz;
    float2 spot, wide, dx, dy;
    if (level)
    {
        spot = float2(own.x / 640.0 + 16.0 * chance.x, clamp(own.y, -1240.0, 1240.0) / 640.0 + 2.0);
        dx = float2(dot(Dx, along), dot(Dx, rise)) / 640.0;
        dy = float2(dot(Dy, along), dot(Dy, rise)) / 640.0;
        wide = float2(1.0, 1.0);
    }
    else
    {
        // As many whole windows and storeys as fit, so that no corner cuts one.
        float3 turn = float3(dot(along, ux), dot(along, uy), 0.0);
        float run = abs(turn.x) * size.x + abs(turn.y) * size.y, high = size.z - 100.0;
        wide = float2(max(round(run / Bay[look]), 1.0) / run, max(round(high / Storey[look]), 1.0) / max(high, 100.0));
        spot = float2(dot(own, turn) + 0.5 * run, own.z + 0.5 * size.z) * wide;
        dx = float2(dot(Dx, along), dot(Dx, rise)) * wide;
        dy = float2(dot(Dy, along), dot(Dy, rise)) * wide;
        if (spot.y * wide.y >= 0.0 && own.z > 0.5 * size.z - 100.0)
        {
            strip = 6.0; // the parapet has no windows
            spot.y = 0.5;
        }
    }
    float2 cell = floor(spot);
    float2 blur = max(abs(dx), abs(dy)); // width of a pixel, in windows
    float corner = floor(dot(Facing, float3(3.0, 5.0, 0.0)) + 8.5); // tells the sides of a house apart
    // Rows of a strip follow each other without a seam, but the strip above is another kind of house.
    float row = spot.y + (level ? 0.0 : strip == 6.0 ? 2.0 * step(0.5, chance.y) : floor(chance.y * 4.0));
    float part = strip == 6.0 && !level ? (frac(row * 0.5) + step(0.5, chance.y)) * 0.5 : frac(row * 0.25);
    float guard = min(0.5 * max(blur.y * 0.25, 1.0 / 256.0), 0.25);
    float2 uv = float2(spot.x / 16.0 + floor(chance.z * 16.0) / 16.0 * (level ? 0.0 : 1.0), (strip + 1.0 - clamp(part, guard, 1.0 - guard)) / 8.0);
    float2 ux2 = float2(dx.x / 16.0, -dx.y / 32.0), uy2 = float2(dy.x / 16.0, -dy.y / 32.0);
    float4 lit = 2.0 * Texture2DSampleGrad(Facades, FacadesSampler, uv, ux2, uy2);
    float4 parts = Texture2DSampleGrad(Parts, PartsSampler, uv, ux2, uy2);

    // Plaster, brick, stone and concrete.
    float3 paint = chance.x < 0.3 ? float3(0.86, 0.80, 0.70) : chance.x < 0.5 ? float3(0.62, 0.36, 0.26) : chance.x < 0.7 ? float3(0.74, 0.75, 0.76)
        : chance.x < 0.85 ? float3(0.52, 0.47, 0.41) : float3(0.95, 0.93, 0.88);
    paint *= lerp(0.45, 1.0, chance.w);
    float3 wall = lerp(float3(0.8, 0.8, 0.8), paint, parts.a) * 0.62;

    // Five lights: the sky above and in front, the moon, the lamps in the street and what burns around.
    float3 sky = float3(0.070, 0.088, 0.098) * Walls;
    float face = saturate(dot(moon, Facing));
    float side = dot(moon, along);
    float3 body = wall * sky * (level ? lit.r : 0.55 * lit.r + 0.45 * parts.g);
    float3 fromFire = float3(dot(Data1.xy, along.xy), dot(Data1.xy, Facing.xy), length(Data1.xy));
    float up = max(top, 0.0);
    if (level)
    {
        body += wall * moonlight * moon.z * lit.g * moonlit * 0.8;
        body += wall * fire * flicker * (saturate(-Data1.x) * lit.b + saturate(Data1.x) * lit.a + 0.12 * fromFire.z * lit.r) * 0.8;
    }
    else
    {
        float grazing = face * (saturate(side) * lit.a + saturate(-side) * lit.b + saturate(Facing.z + moon.z) * lit.r) / max(abs(side) + moon.z, 0.2);
        body += wall * moonlight * grazing * moonlit;
        body += wall * lamps * street * 1.5 * (0.6 * lit.g + 0.4 * parts.g) * exp(-up / 1300.0);
        float facing = saturate(fromFire.y + 0.25 * fromFire.z);
        float3 warm = fire * flicker * (facing * parts.g + saturate(fromFire.x) * lit.a * 0.7 + saturate(-fromFire.x) * lit.b * 0.7 + 0.25 * fromFire.z * lit.g);
        body += wall * warm * exp(-up / 9000.0);
    }

    // Windows.
    float2 local = spot - cell;
    float2 page = float2(cell.x + floor(chance.w * 512.0) + corner * 37.0, fmod(cell.y + floor(chance.z * 128.0), 128.0));
    float coarse = saturate(max(blur.x, blur.y) * 1.6 - 0.8);
    float2 centre = float2(0.5, 0.5) + coarse * (local - 0.5);
    float office = Offices[look];
    float block = office > 0.5 ? (power > 0.5 ? 0.0 : 2.0) : (power > 0.5 ? 1.0 : 3.0);
    float reach = min(0.5 * max(blur.y, 1.0), 60.0);
    float2 lightUv = float2((page.x + centre.x) / 512.0, (block + clamp(page.y + centre.y, reach, 128.0 - reach) / 128.0) / 4.0);
    float4 inside = Texture2DSampleGrad(Lights, LightsSampler, lightUv, float2(dx.x / 512.0, dx.y / 512.0) * coarse, float2(dy.x / 512.0, dy.y / 512.0) * coarse);
    float4 luck = frac(inside.a * float4(7.3, 17.9, 31.7, 53.3) + chance);
    float3 glow = inside.rgb * 4.0 * lerp(0.75, 1.3, chance.y);
    // The power is gone in most of them, storey by storey: black bands and whole black towers, with a lit floor left here and there.
    float bands = floor((cell.y + floor(chance.z * 29.0)) / (2.0 + floor(chance.x * 4.0)));
    float fails = frac(sin(bands * 12.9898 + chance.w * 78.233 + chance.y * 37.719) * 43758.5453);
    float left = step(0.42, frac(chance.x * 7.0 + chance.z * 3.0)) * step(0.74, fails);
    glow *= lerp(1.0, level ? 0.5 : max(left, 0.012), After);
    // Without them a tower is a black shape before the smoke.
    float black = level ? 1.0 : lerp(1.0, 0.22, After);
    body *= black;
    float burning = 0.0;
    BRANCH
    if (Data1.w > 0.5 && !level)
    {
        // Three storeys are on fire. Flames stand in the windows, and soot runs up the wall above them.
        float over = cell.y + 0.5 - Data1.w;
        burning = step(abs(over), 1.6) * step(luck.x, 0.86);
        float lick = sin(local.x * 9.0 + luck.y * 40.0 + Clock * 2.3) * sin(local.y * 7.0 - Clock * (5.0 + 3.0 * luck.z) + luck.w * 30.0);
        float heat = saturate(0.75 - 0.6 * local.y + 0.35 * lick * (1.0 - coarse)) * (0.7 + 0.3 * sin(Clock * (4.0 + 5.0 * luck.y) + luck.x * 40.0));
        glow = lerp(glow, float3(2.4, 0.75, 0.12) * (0.35 + 1.3 * heat), burning * After);
        body *= 1.0 - 0.75 * After * smoothstep(-1.0, 1.5, over) * exp(-max(over, 0.0) * 0.13);
        body += wall * fire * flicker * 0.30 * After * parts.g * exp(-abs(over) * 0.45);
    }
    float seen = 0.5;
    BRANCH
    if (!level && coarse < 1.0 && burning < 0.5 && dot(glow, float3(1.0, 1.0, 1.0)) > 0.004 && Rooms > 0.5)
    {
        float3 local_ = float3(dot(ray, along), dot(ray, rise), max(-dot(ray, Facing), 0.02));
        float3 box = float3(Bay[look], Storey[look] - 40.0, lerp(420.0, 900.0, office));
        float shown = office > 0.5 ? room.office(local, local_, box, luck) : room.home(local, local_, box, luck);
        seen = lerp(shown, 0.5, coarse);
    }
    glow *= burning > 0.5 ? 1.0 : seen;
    // Television: blue, and never still.
    float shows = step(0.965, inside.a) * (1.0 - coarse);
    glow *= lerp(1.0, 0.55 + 0.45 * sin(floor(Clock * 3.0 + chance.x * 9.0) * 12.9898 + luck.x * 30.0), shows);
    glow *= lerp(1.0, Mains, After);

    // Glass gives back the sky, the street and the fires, and no pane hangs quite straight.
    float2 pane = floor(float2(spot.x * Panes[look], spot.y));
    float2 tilt = (frac(sin(fmod(pane.x, 61.0) + fmod(pane.y, 53.0) * 61.0 + float2(seed, seed + 7.0)) * 43758.5453) - 0.5) * 0.045 * (1.0 - coarse);
    float3 normal = normalize(Facing + along * tilt.x + rise * tilt.y);
    float3 back = reflect(ray, normal);
    float graze = 1.0 - saturate(-dot(ray, normal));
    float share = lerp(Mirror[look], 1.0, graze * graze * graze * graze * graze) * parts.b * lerp(1.0, 0.5, After);
    float lift = saturate(back.z * 1.6 + 0.12);
    float3 seenSky = lerp(float3(0.0165, 0.0205, 0.0215), float3(0.0085, 0.0115, 0.0145), lift);
    seenSky += fire * 0.055 * saturate(dot(back.xy, Data1.xy)) * exp(-max(back.z, 0.0) * 4.0);
    seenSky += evening.sky(back, SkyHigh, SkyLow, Band, Sunset.xy) * 0.8;
    seenSky += float3(0.39, 0.63, 0.79) * MoonLeft * 0.35 * pow(saturate(dot(back, moon)), 220.0) * moonlit;
    float3 below = lamps * street * 0.05 + float3(0.0035, 0.004, 0.0045);
    float3 image = lerp(below, seenSky, smoothstep(-0.12, 0.05, back.z));
    result = body * (1.0 - 0.9 * parts.b) + image * share + glow * parts.r;
    // Shops, lobbies and headlights at the foot.
    result += level ? float3(0.0, 0.0, 0.0) : lamps * street * 0.10 * parts.r * exp(-up / 420.0);
}
// The fires light the smoke that hangs in front of a house, lowest most. The engine's fog comes on top of all this and swallows
// its share, which the division gives back.
float clear = haze.left(Air, away, Place.z - away.z);
float veil = Data1.z * exp(-max(Place.z, 0.0) / 14000.0) * flicker * After;
return result + (fire * float3(1.0, 1.05, 1.35) * veil) / clear;
"""

# The dome. Behind everything a photographed night with the moon behind broken clouds, or the same clouds before the clear sky after
# sunset. In front of it the smoke of the city, dark, and lit from below where something burns.
SKY = AIR + EVENING + """
float3 dir = normalize(Parameters.WorldPosition_CamRelative);
float up = dir.z, out_ = max(length(dir.xy), 0.0001);
float2 course = dir.xy / out_;
float high = asin(saturate(up)) * 57.29578; // degrees
// The moon of the photograph stands at 39 degrees, the one of the game at 32.
float2 photo = float2(frac(atan2(dir.y, dir.x) / 6.2831853 + Turn + 0.0015 * sin(Clock * 0.021)), 1.0 - (high + 7.0 * sin(3.14159 * pow(high / 90.0, 0.67))) / 90.0);
float pixel = max(length(Dx), length(Dy)); // as an angle
float fine = log2(max(pixel * 652.0, 1.0));
float4 clouds = Texture2DSampleLevel(Clouds, CloudsSampler, float2(photo.x, clamp(photo.y, 0.004, 0.99)), fine);
float3 night = clouds.rgb * 5.0;
float grey = dot(night, float3(0.3, 0.5, 0.2));
night = lerp(float3(grey, grey, grey), night, 0.85) * Night;
// Clouds stand dark before the evening. The sun still reaches their undersides on the side where it went down.
float toward = dot(course, Sunset.xy), relief = saturate(grey * 0.6), bank = clouds.a * smoothstep(0.03, 0.30, up) * 0.85;
float3 under = SkyHigh * (0.30 + 0.5 * relief) + SkyLow * 0.10 * relief + Band * (0.03 + 0.26 * relief) * exp((toward - 1.0) * 2.4 - max(up, 0.0) * 5.5);
night += lerp(evening.sky(dir, SkyHigh, SkyLow, Band, Sunset.xy), under, bank);

// How bright the air is towards the horizon: fires behind it, and districts that still have power.
float4 near0 = course.x * GlowX0 + course.y * GlowY0, near1 = course.x * GlowX1 + course.y * GlowY1, near2 = course.x * GlowX2 + course.y * GlowY2;
float4 wide0 = exp((near0 - 1.0) * GlowK0) * GlowS0, wide1 = exp((near1 - 1.0) * GlowK1) * GlowS1, wide2 = exp((near2 - 1.0) * GlowK2) * GlowS2;
float burnt = dot(wide0 + wide1 + wide2, float4(1.0, 1.0, 1.0, 1.0));
float flicker = 0.94 + 0.04 * sin(Clock * 2.3) + 0.02 * sin(Clock * 7.1);
float3 fire = float3(1.0, 0.36, 0.085) * flicker;
float low = exp(-max(up, 0.0) * 6.0);
float3 colour = night + fire * burnt * (low * 0.45 + clouds.a * (0.2 + grey * 0.5) * exp(-max(up, 0.0) * 2.6) * 0.6);

// Smoke of the whole city on its way with the wind, 700 m up. Billows of 900 m, and torn ones of 260 m in them.
BRANCH
if (up > 0.02)
{
    float2 at = dir.xy / up * 700.0;
    float2 drift = float2(Clock * 5.0, Clock * 1.5);
    float width = pixel * 700.0 / (up * up);
    float4 large = Texture2DSampleLevel(Billows, BillowsSampler, (at - drift) / 3600.0, max(log2(width / 3.5), 0.0));
    float4 small = Texture2DSampleLevel(Billows, BillowsSampler, (at - drift * 1.3) / 930.0 + 0.37, max(log2(width / 0.9), 0.0));
    float cover = smoothstep(0.40, 0.95, large.r * 0.78 + small.r * 0.34 + 0.9 * burnt);
    cover *= smoothstep(0.02, 0.12, up);
    // What hangs lower than the rest is what the light from below reaches first.
    float hang = saturate(0.5 + 2.4 * (large.g - 0.5) + 1.5 * (small.g - 0.5));
    float glow = 0.0;
    float2 pull = float2(0.0, 0.0);
    UNROLL
    for (int n = 0; n < 3; ++n)
    {
        float4 dx = at.x - (n == 0 ? FireX0 : n == 1 ? FireX1 : FireX2), dy = at.y - (n == 0 ? FireY0 : n == 1 ? FireY1 : FireY2);
        float4 heat = (n == 0 ? FireS0 : n == 1 ? FireS1 : FireS2) / (1.0 + (dx * dx + dy * dy) / 70000.0);
        glow += dot(heat, float4(1.0, 1.0, 1.0, 1.0));
        pull -= float2(dot(heat, dx), dot(heat, dy)) / 500.0;
    }
    float2 slope = (large.ba * 0.6 + small.ba * 0.4) * 2.0 - 1.0;
    float side = 1.0 + 1.6 * clamp(dot(slope, pull) / max(glow, 0.03), -0.6, 0.9);
    float3 smoke = lerp(float3(0.0075, 0.0083, 0.0092), float3(0.0170, 0.0184, 0.0198), hang) * Walls + night * 0.35 * (1.0 - cover);
    smoke += fire * (glow * 0.048 + burnt * 0.25 * low) * side * (0.10 + 1.3 * hang * hang);
    colour = lerp(colour, smoke, cover * 0.88);
}
// Towards the horizon all of it goes under in haze.
float3 mist = lerp(Mist, max(Mist, Band * 0.55), exp((toward - 1.0) * 2.6)) + fire * burnt * 0.62;
colour = lerp(colour, mist, exp(-max(up, 0.0) * 9.0) * 0.97);
colour += float3(0.62, 0.72, 0.85) * Burst.z * exp((dot(course, Burst.xy) - 1.0) * 9.0) * (low * 0.5 + 0.15 * clouds.a);
// The engine's fog lies in front of the dome and adds its own colour. What it takes is given back here.
float clear = lerp(1.0, haze.left(Air, dir * 1.6e6, EyeHeight), Fogged);
return max(colour - Fog * (1.0 - clear), 0.0) / clear;
"""

# How far the photograph is turned so that its moon stands where PeakSky.cpp has the moon.
SKY_NUMBERS = {"Turn": 0.9562}

# A smoke column on a card that faces the arena, with the light of its fire. The billows are those of the sky. They grow on their way up as
# the column widens, so the texture is laid out by the logarithm of the width.
COLUMN = """
float up = 1.0 - Card.y, x = Card.x * 2.0 - 1.0;
float middle = Lean * (0.75 * up * sqrt(up) - 0.12 * up) + (0.05 * sin(up * 6.0 + Seed - Clock * 0.03) + 0.03 * sin(up * 13.0 + Seed * 2.0 - Clock * 0.05)) * saturate(up * 5.0);
float spread = 0.10 + 0.50 * up;
float off = (x - middle) / spread;
float2 at = float2(off * 0.21 + Seed * 0.37, -1.6 * Tall * log(1.0 + 5.0 * up) + Clock * 0.010);
float4 big = Texture2DSampleLevel(Billows, BillowsSampler, at, 0.0);
float4 small = Texture2DSampleLevel(Billows, BillowsSampler, at * 2.7 + float2(0.31, Clock * 0.008), 0.0);
float4 fine = Texture2DSampleLevel(Billows, BillowsSampler, at * 6.1 + float2(0.77, Clock * 0.013), 0.0);
// Round, thick in the middle, torn at the rim, and thinner the higher it gets.
float body = 1.0 - off * off;
float dense = big.r * 0.55 + small.r * 0.30 + fine.r * 0.15;
float cover = smoothstep(0.0, 0.50, dense + body * 1.05 - 0.72 - 0.55 * up);
cover *= smoothstep(1.0, 0.8, abs(x)) * (1.0 - smoothstep(0.55, 1.0, up)) * smoothstep(0.0, 0.02, up) * 0.95;
float puff = saturate(0.5 + 2.6 * (big.g - 0.5) + 1.8 * (small.g - 0.5) + 0.9 * (fine.g - 0.5));
float2 slope = (big.ba * 0.5 + small.ba * 0.33 + fine.ba * 0.17) * 2.0 - 1.0;
float flicker = 0.88 + 0.08 * sin(Clock * 3.3 + Seed) + 0.04 * sin(Clock * 9.0 + Seed * 3.0);
float3 fire = float3(1.0, 0.36, 0.075) * Heat * flicker;
// Billows take the fire on the side that faces down to it, and the sky and the moon on the other.
float under = saturate(0.42 + 1.9 * slope.y - 0.5 * off * slope.x);
float3 smoke = lerp(float3(0.0055, 0.0058, 0.0060), float3(0.0200, 0.0210, 0.0215), puff * (0.75 - 0.9 * slope.y)) * Walls;
smoke += fire * (0.60 * exp(-up * 13.0) + 0.075 * exp(-up * 4.0)) * (0.06 + 1.7 * under * (0.25 + puff));
smoke += float3(0.75, 0.85, 1.0) * Flash * (0.15 + puff * puff) * exp(-up * 2.0);
float2 halo = float2(x * 2.4, up * 6.5);
float edge = saturate(1.0 - x * x);
return float4(smoke * cover + fire * 0.10 * exp(-dot(halo, halo)) * edge * edge, cover);
"""

BLINK = """
float beat = frac(Clock * Rate + floor(Share * 64.0) / 64.0);
float wave = 0.5 - 0.5 * cos(6.2831853 * beat);
return Color * lerp(step(beat, 0.5), 0.04 + 0.96 * wave * wave * wave, Soft);
"""


def picture(name):
    """One of the textures. It is imported again when its file has changed."""
    compression, colour = TEXTURES[name]
    source, assets = PICTURES / f"{name}.png", unreal.EditorAssetLibrary
    data = source.read_bytes()
    if not data.startswith(b"\x89PNG"):
        raise RuntimeError(f"{source} is not a picture. Has git lfs fetched it?")
    mark, path = hashlib.sha256(data + repr(TEXTURES[name]).encode()).hexdigest()[:16], f"{FOLDER}/T_{name}"
    texture = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if texture and str(assets.get_metadata_tag(texture, TAG)) == mark:
        return texture
    # Showing it in the content browser brings down an Unreal that runs without windows.
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.SyncToBrowser 0")
    task = unreal.AssetImportTask()
    for key, value in dict(filename=str(source), destination_path=FOLDER, destination_name=f"T_{name}", automated=True, replace_existing=True,
                           replace_existing_settings=True, save=False).items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = assets.load_asset(path)
    if not texture:
        raise RuntimeError(f"{source} could not be imported")
    texture.set_editor_property("srgb", colour)
    texture.set_editor_property("compression_settings", getattr(unreal.TextureCompressionSettings, compression))
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    texture.set_editor_property("virtual_texture_streaming", False)
    # A skyline is there from the first frame on, and nothing says how large it will be seen.
    texture.set_editor_property("never_stream", True)
    assets.set_metadata_tag(texture, TAG, mark)
    assets.save_loaded_asset(texture, False)
    return texture


def pictures(kit, material, *names):
    """Pictures as inputs for shader code, which gets a sampler with each."""
    kinds = unreal.MaterialSamplerType
    return {name: kit.node(material, unreal.MaterialExpressionTextureObjectParameter, -800, -200 - 220 * index, parameter_name=name, texture=picture(name),
                           sampler_type=kinds.SAMPLERTYPE_COLOR if TEXTURES[name][1] else kinds.SAMPLERTYPE_LINEAR_COLOR)
            for index, name in enumerate(names)}


def instance_data(kit, material, y, first):
    """Four numbers of the instance. Only the vertex shader can read them, so they are handed on from there."""
    joined = None
    for index in range(4):
        value = kit.node(material, unreal.MaterialExpressionPerInstanceCustomData, -1500, y + 70 * index, data_index=first + index, const_default_value=0.0)
        if joined is None:
            joined = value
            continue
        pair = kit.node(material, unreal.MaterialExpressionAppendVector, -1300 + 100 * index, y)
        kit.LIB.connect_material_expressions(joined, "", pair, "A")
        kit.LIB.connect_material_expressions(value, "", pair, "B")
        joined = pair
    passed = kit.node(material, unreal.MaterialExpressionVertexInterpolator, -900, y)
    kit.LIB.connect_material_expressions(joined, "", passed, "")
    return passed


def slopes(kit, material, y, source):
    """How a value changes from one pixel to the next."""
    found = {}
    for index, (name, kind) in enumerate((("Dx", unreal.MaterialExpressionDDX), ("Dy", unreal.MaterialExpressionDDY))):
        found[name] = kit.node(material, kind, -900, y + 90 * index)
        kit.LIB.connect_material_expressions(source, "", found[name], "")
    return found


def numbers(kit, material, y, **defaults):
    return {name: kit.scalar(material, -800, y + 80 * index, name, value) for index, (name, value) in enumerate(defaults.items())}


AIR_NUMBERS = (2.2e-5, 5.0e-5, 1.1e-4, 6.0e-4)  # CityAir, which PeakSkyline.cpp writes over them


def hour(kit, material, y, *names):
    """The numbers of Core/Hour.h, here those of the deep night. PeakSkyline.cpp writes the ones of the present hour over them."""
    night = {"Walls": (1.0, 1.0, 1.0), "SkyHigh": (0.0, 0.0, 0.0), "SkyLow": (0.0, 0.0, 0.0), "Band": (0.0, 0.0, 0.0), "Sunset": (-0.9606, 0.2779, 0.0),
             "Mist": (0.0225, 0.0255, 0.0290), "Fog": (0.0200, 0.0265, 0.0330), "Night": 0.0185, "MoonLeft": 1.0}
    return {name: kit.scalar(material, -1000, y + 90 * index, name, night[name]) if isinstance(night[name], float)
            else kit.node(material, unreal.MaterialExpressionVectorParameter, -1000, y + 90 * index, parameter_name=name, default_value=unreal.LinearColor(*night[name], 1.0))
            for index, name in enumerate(names)}


def build_city(kit, material):
    """The buildings and streets behind the arena. Unlit: the lights are few and never change, so the shader knows them all."""
    if not kit.own_space:
        raise RuntimeError("houses need to know their own box")
    kit.unlit(material)
    position = kit.node(material, unreal.MaterialExpressionWorldPosition, -2300, 900)
    place = kit.place_for_code(material, -2100, 900, position)
    look = kit.custom(material, -400, 0, CITY, kit.FLOAT3,
                      Facing=kit.node(material, unreal.MaterialExpressionVertexNormalWS, -800, 0), Place=place,
                      Data=instance_data(kit, material, 1300, 0), Data1=instance_data(kit, material, 1650, 4),
                      Clock=kit.node(material, unreal.MaterialExpressionTime, -800, 100),
                      Air=kit.whole_vector(material, -900, 200, "Air", AIR_NUMBERS),
                      **slopes(kit, material, 1050, place), **numbers(kit, material, 300, After=1.0, Mains=1.0, Rooms=1.0),
                      **hour(kit, material, 2000, "Walls", "MoonLeft", "SkyHigh", "SkyLow", "Band", "Sunset"),
                      **kit.box_inputs(material, -1700, 500, position), **pictures(kit, material, "Facades", "Parts", "Lights"))
    kit.LIB.connect_material_property(look, "", kit.PROP.MP_EMISSIVE_COLOR)


SKY_VECTORS = ("GlowX", "GlowY", "GlowK", "GlowS", "FireX", "FireY", "FireS")


def build_sky(kit, material):
    """The dome. Marked as sky, it is what the sky light catches, so it lights the rooms as well."""
    kit.unlit(material)
    material.set_editor_property("two_sided", True)
    material.set_editor_property("is_sky", True)
    eye = kit.place_for_code(material, -2100, 900, kit.node(material, unreal.MaterialExpressionCameraPositionWS, -2300, 900))
    view = kit.node(material, unreal.MaterialExpressionCameraVectorWS, -1100, 700)
    groups = {f"{name}{part}": kit.whole_vector(material, -1700, 100 * (4 * index + part), f"{name}{part}", (0.0, 0.0, 0.0, 0.0))
              for index, name in enumerate(SKY_VECTORS) for part in range(3)}
    burst = kit.node(material, unreal.MaterialExpressionVectorParameter, -800, 280, parameter_name="Burst", default_value=unreal.LinearColor(1.0, 0.0, 0.0, 1.0))
    look = kit.custom(material, -400, 0, SKY, kit.FLOAT3, EyeHeight=kit.mask(material, -1300, 900, eye, b=True),
                      Clock=kit.node(material, unreal.MaterialExpressionTime, -800, 420),
                      Air=kit.whole_vector(material, -900, 500, "Air", AIR_NUMBERS), Burst=burst, **groups, **slopes(kit, material, 700, view),
                      **hour(kit, material, 2000, "Walls", "Night", "Mist", "Fog", "SkyHigh", "SkyLow", "Band", "Sunset"),
                      **numbers(kit, material, 900, Turn=SKY_NUMBERS["Turn"], Fogged=1.0),
                      **pictures(kit, material, "Clouds", "Billows"))
    kit.LIB.connect_material_property(look, "", kit.PROP.MP_EMISSIVE_COLOR)


def build_column(kit, material):
    """A smoke column with the glow of its fire, on one card: both at once cost one layer instead of two."""
    kit.unlit(material, unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    look = kit.custom(material, -400, 0, COLUMN, kit.FLOAT4,
                      Card=kit.node(material, unreal.MaterialExpressionTextureCoordinate, -800, -120),
                      Clock=kit.node(material, unreal.MaterialExpressionTime, -800, 0),
                      **numbers(kit, material, 80, Heat=1.0, Seed=0.0, Lean=0.6, Tall=1.0, Flash=0.0), **hour(kit, material, 600, "Walls"), **pictures(kit, material, "Billows"))
    kit.LIB.connect_material_property(kit.mask(material, -150, 0, look, r=True, g=True, b=True), "", kit.PROP.MP_EMISSIVE_COLOR)
    kit.LIB.connect_material_property(kit.mask(material, -150, 120, look, a=True), "", kit.PROP.MP_OPACITY)


def build_blink(kit, material):
    """Hazard lights, and the red lamps on high roofs, which swell and fade. Each keeps its own time, and the processor has nothing to do with it."""
    kit.unlit(material)
    look = kit.custom(material, -400, 0, BLINK, kit.FLOAT3,
                      Color=kit.colour(material, -800, -100, (3.0, 1.1, 0.1, 1.0)),
                      Clock=kit.node(material, unreal.MaterialExpressionTime, -800, 100),
                      Share=kit.node(material, unreal.MaterialExpressionPerInstanceRandom, -800, 200), **numbers(kit, material, 300, Rate=1.4, Soft=0.0))
    kit.LIB.connect_material_property(look, "", kit.PROP.MP_EMISSIVE_COLOR)
