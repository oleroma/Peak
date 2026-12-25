// Draws the far city and the night sky without Unreal: the plan of Core/Skyline.h, one ray per sample, and for every sample the
// shader code of the game itself, which view.py cuts out of Content/Python/peak_skyline.py. Fog, exposure and film curve follow the
// engine's. The arena in front is only drawn as dark boxes.
//
// It also draws what the eye sees all around, or only the dome, as the light itself: Tools/preview/city takes that for its sky.
//
//   skyline_view <folder with the pictures as .bin> <out.raw> <w> <h> <samples> <time> <fov> <eye x y z> <yaw> <pitch> [option=value ...]
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <thread>

#include "Skyline.h"
// The shader code comes last: its float3(...) is a macro.
#include "hlsl.h"

using PeakCore::Vec3;

namespace
{
std::map<std::string, double> Options;
double Option(const char* name, double otherwise) { const auto found = Options.find(name); return found == Options.end() ? otherwise : found->second; }

struct PixelParameters { float3 WorldPosition_CamRelative; };

Texture2D Load(const std::string& path)
{
	Texture2D t;
	FILE* file = std::fopen(path.c_str(), "rb");
	if (!file) { std::fprintf(stderr, "no %s\n", path.c_str()); std::exit(1); }
	int head[3];
	if (std::fread(head, 4, 3, file) != 3) { std::exit(1); }
	std::vector<unsigned char> bytes(size_t(head[0]) * size_t(head[1]) * 4);
	if (std::fread(bytes.data(), 1, bytes.size(), file) != bytes.size()) { std::exit(1); }
	std::fclose(file);
	Texture2D::Level top;
	top.W = head[0];
	top.H = head[1];
	top.Texels.resize(size_t(top.W) * size_t(top.H));
	for (size_t i = 0; i < top.Texels.size(); ++i)
	{
		float v[4];
		for (size_t c = 0; c < 4; ++c)
		{
			v[c] = float(bytes[i * 4 + c]) / 255.0f;
			if (head[2] && c < 3)
			{
				v[c] = v[c] <= 0.04045f ? v[c] / 12.92f : std::pow((v[c] + 0.055f) / 1.055f, 2.4f);
			}
		}
		top.Texels[i] = float4(v[0], v[1], v[2], v[3]);
	}
	t.Levels.push_back(std::move(top));
	while (t.Levels.back().W > 1 || t.Levels.back().H > 1)
	{
		const Texture2D::Level& a = t.Levels.back();
		Texture2D::Level b;
		b.W = std::max(a.W / 2, 1);
		b.H = std::max(a.H / 2, 1);
		b.Texels.resize(size_t(b.W) * size_t(b.H));
		for (int y = 0; y < b.H; ++y)
		{
			for (int x = 0; x < b.W; ++x)
			{
				b.Texels[size_t(y) * size_t(b.W) + size_t(x)] = 0.25f * (t.At(a, x * 2, y * 2) + t.At(a, x * 2 + 1, y * 2) + t.At(a, x * 2, y * 2 + 1) + t.At(a, x * 2 + 1, y * 2 + 1));
			}
		}
		t.Levels.push_back(std::move(b));
	}
	return t;
}

Texture2D Facades, Parts, Lights, Billows, Clouds;
const SamplerState FacadesSampler, PartsSampler, LightsSampler, BillowsSampler, CloudsSampler;

float4 AirNumbers;
float After = 1.0f, Mains = 1.0f;
float3 Fog, Mist, Walls, SkyHigh, SkyLow, Band, Sunset; // of Core/Hour.h, by the names they have in the shaders
float Night, MoonLeft;
using Twelve = std::array<float4, 3>;
Twelve GlowX, GlowY, GlowK, GlowS, FireX, FireY, FireS;

#include "shaders.inc"

enum class Kind : unsigned char { City, Lamp, Arena, ArenaLight };

struct Item
{
	float3 Centre, X, Y, Z, Half; // unit axes
	float3 Low, High;
	Kind What = Kind::City;
	float4 Data, Data1;
	float3 Colour;
};

struct Node { float3 Low, High; int Left = -1, Right = -1, First = 0, Count = 0; };

std::vector<Item> Items;
std::vector<Node> Nodes;

float3 F(const Vec3& v) { return float3(float(v.x), float(v.y), float(v.z)); }

void Bound(Item& item)
{
	const float3 reach = abs(item.X) * item.Half.x + abs(item.Y) * item.Half.y + abs(item.Z) * item.Half.z;
	item.Low = item.Centre - reach;
	item.High = item.Centre + reach;
}

/** The axes of Unreal's rotator. */
void Turn(Item& item, double pitch, double yaw, double roll)
{
	using namespace PeakCore;
	const double sp = std::sin(pitch * DegToRad), cp = std::cos(pitch * DegToRad), sy = std::sin(yaw * DegToRad), cy = std::cos(yaw * DegToRad);
	const double sr = std::sin(roll * DegToRad), cr = std::cos(roll * DegToRad);
	item.X = F({cp * cy, cp * sy, sp});
	item.Y = F({sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp});
	item.Z = F({-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp});
}

int Build(int first, int count)
{
	Node node;
	node.Low = Items[size_t(first)].Low;
	node.High = Items[size_t(first)].High;
	for (int i = first; i < first + count; ++i)
	{
		node.Low = min(node.Low, Items[size_t(i)].Low);
		node.High = max(node.High, Items[size_t(i)].High);
	}
	node.First = first;
	node.Count = count;
	const int index = int(Nodes.size());
	Nodes.push_back(node);
	if (count > 3)
	{
		const float3 size = node.High - node.Low;
		const int axis = size.x > size.y && size.x > size.z ? 0 : size.y > size.z ? 1 : 2;
		const auto middle = Items.begin() + first + count / 2;
		std::nth_element(Items.begin() + first, middle, Items.begin() + first + count, [axis](const Item& a, const Item& b)
		{
			const float3 p = a.Low + a.High, q = b.Low + b.High;
			return axis == 0 ? p.x < q.x : axis == 1 ? p.y < q.y : p.z < q.z;
		});
		const int left = Build(first, count / 2), right = Build(first + count / 2, count - count / 2);
		Nodes[size_t(index)].Left = left;
		Nodes[size_t(index)].Right = right;
		Nodes[size_t(index)].Count = 0;
	}
	return index;
}

struct Hit { float T = 1.0e30f; int Which = -1; float3 Normal; };

Hit Trace(float3 from, float3 way)
{
	Hit best;
	const float3 one = 1.0f / way;
	int stack[64], depth = 0;
	stack[depth++] = 0;
	while (depth > 0)
	{
		const Node& node = Nodes[size_t(stack[--depth])];
		const float3 a = (node.Low - from) * one, b = (node.High - from) * one;
		const float3 low = min(a, b), high = max(a, b);
		const float enter = std::max({low.x, low.y, low.z, 0.0f}), leave = std::min({high.x, high.y, high.z});
		if (enter > leave || enter > best.T)
		{
			continue;
		}
		if (node.Left >= 0)
		{
			stack[depth++] = node.Left;
			stack[depth++] = node.Right;
			continue;
		}
		for (int i = node.First; i < node.First + node.Count; ++i)
		{
			const Item& item = Items[size_t(i)];
			const float3 gap = from - item.Centre;
			const float3 p = float3(dot(gap, item.X), dot(gap, item.Y), dot(gap, item.Z)), d = float3(dot(way, item.X), dot(way, item.Y), dot(way, item.Z));
			const float3 inv = 1.0f / d, m = -p * inv, k = abs(inv) * item.Half;
			const float3 t0 = m - k, t1 = m + k;
			const float in = std::max({t0.x, t0.y, t0.z}), out = std::min({t1.x, t1.y, t1.z});
			if (in > out || in < 1.0f || in > best.T)
			{
				continue;
			}
			best.T = in;
			best.Which = i;
			best.Normal = in == t0.x ? item.X * -sign(d.x) : in == t0.y ? item.Y * -sign(d.y) : item.Z * -sign(d.z);
		}
	}
	return best;
}

float3 Albedo(PeakCore::Surface s)
{
	using PeakCore::Surface;
	switch (s)
	{
	case Surface::Concrete: return float3(0.36, 0.34, 0.31);
	case Surface::DarkConcrete: return float3(0.16, 0.155, 0.15);
	case Surface::Drywall: return float3(0.5, 0.475, 0.415);
	case Surface::White: return float3(0.45, 0.44, 0.42);
	case Surface::Asphalt: return float3(0.045, 0.045, 0.05);
	default: return float3(0.17, 0.15, 0.13);
	}
}

// ---------------------------------------------------------------- the camera

/** The engine's film curve with its defaults, on colours of the display. */
float3 Film(float3 colour)
{
	const auto times = [](const float (&m)[3][3], float3 v) { return float3(dot(float3(m[0][0], m[0][1], m[0][2]), v), dot(float3(m[1][0], m[1][1], m[1][2]), v), dot(float3(m[2][0], m[2][1], m[2][2]), v)); };
	static const float ToAp1[3][3] = {{0.6131324224f, 0.3395380158f, 0.0474166960f}, {0.0701243808f, 0.9163940113f, 0.0134515240f}, {0.0205876575f, 0.1095745716f, 0.8697854040f}};
	static const float FromAp1[3][3] = {{1.7048586763f, -0.6217160219f, -0.0832993717f}, {-0.1300768242f, 1.1407357748f, -0.0105598017f}, {-0.0239640729f, -0.1289755083f, 1.1530140189f}};
	const float3 luma = float3(0.2722287168f, 0.6740817658f, 0.0536895174f);
	float3 c = max(times(ToAp1, colour), 0.0f);
	// The grade of PeakSky.cpp: a little less colour, a little more contrast, cold shadows and warm lights.
	float y = dot(c, luma);
	c = max(lerp(splat<float3>(y), c, 0.93f), 0.0f);
	c = pow(c / 0.18f, 1.05f) * 0.18f;
	y = dot(c, luma);
	const float shade = 1.0f - smoothstep(0.0f, 0.09f, y), light = smoothstep(0.5f, 1.0f, y);
	c = c * lerp(splat<float3>(1.0f), float3(0.93, 1.0, 1.06), shade) * lerp(splat<float3>(1.0f), float3(1.04, 1.0, 0.95), light);
	c = max(lerp(splat<float3>(dot(c, luma)), c, 0.96f), 1.0e-6f);
	constexpr float Slope = 0.88f, Toe = 0.55f, Shoulder = 0.26f, White = 0.04f;
	const float toe = 1.0f - Toe, shoulder = 1.0f + White - Shoulder;
	const float bt = 0.18f / toe - 1.0f;
	const float toeMatch = std::log10(0.18f) - 0.5f * std::log((1.0f + bt) / (1.0f - bt)) * (toe / Slope);
	const float straightMatch = (1.0f - Toe) / Slope - toeMatch, shoulderMatch = Shoulder / Slope - straightMatch;
	const auto curve = [&](float v)
	{
		const float l = std::log10(v), straight = Slope * (l + straightMatch);
		const float low = l < toeMatch ? 2.0f * toe / (1.0f + std::exp(-2.0f * Slope / toe * (l - toeMatch))) : straight;
		const float high = l > shoulderMatch ? 1.0f + White - 2.0f * shoulder / (1.0f + std::exp(2.0f * Slope / shoulder * (l - shoulderMatch))) : straight;
		float t = saturate((l - toeMatch) / (shoulderMatch - toeMatch));
		t = shoulderMatch < toeMatch ? 1.0f - t : t;
		return lerp(low, high, t * t * (3.0f - 2.0f * t));
	};
	c = float3(curve(c.x), curve(c.y), curve(c.z));
	c = max(lerp(splat<float3>(dot(c, luma)), c, 0.93f), 0.0f);
	c = saturate(times(FromAp1, c));
	const auto coded = [](float v) { return v <= 0.0031308f ? v * 12.92f : 1.055f * std::pow(v, 1.0f / 2.4f) - 0.055f; };
	return float3(coded(c.x), coded(c.y), coded(c.z));
}

float Now = 0.0f;
std::vector<PeakCore::SkyFire> Smokes;
air::Haze Air;

void Four(Twelve& into, size_t n, double value)
{
	float all[4] = {into[n / 4].x, into[n / 4].y, into[n / 4].z, into[n / 4].w};
	all[n % 4] = float(value);
	into[n / 4] = float4(all[0], all[1], all[2], all[3]);
}

float3 Dome(float3 way, float3 eye, float3 dx, float3 dy)
{
	PixelParameters at;
	at.WorldPosition_CamRelative = way * 1.6e6f;
	return M_NightSky(at, eye.z, dx, dy, Now);
}

/** What the engine does to everything that is not see-through. */
float3 Fogged(float3 colour, float3 away, float eye)
{
	const float left = Air.left(AirNumbers, away, eye);
	return colour * left + Fog * (1.0f - left);
}

/** The cards of smoke between the eye and what it sees, the farthest first. */
float3 Smoky(float3 colour, float3 eye, float3 way, float until)
{
	struct Layer { float T; float4 Look; };
	Layer layers[24];
	int count = 0;
	const auto card = [&](const PeakCore::SkyFire& fire)
	{
		const float3 foot = F(fire.Base);
		const float3 normal = normalize(float3(float(PeakCore::Skyline::PlotX) - foot.x, -foot.y, 0.0));
		const float t = dot(foot - eye, normal) / dot(way, normal);
		if (t <= 0.0f || t > until || count >= 24)
		{
			return;
		}
		// The engine's plane, its face to the arena and its Y axis down.
		const float3 down = float3(0.0, 0.0, -1.0), across = cross(down, normal), at = eye + way * t - foot;
		const float u = dot(at, across) / float(fire.Width) + 0.5f, v = 1.0f - at.z / float(fire.Height);
		if (u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f)
		{
			return;
		}
		PixelParameters pixel;
		pixel.WorldPosition_CamRelative = way * t;
		float4 look = M_Column(pixel, float2(u, v), Now, float(fire.Heat), float(fire.Seed), 0.7f * across.x, float(fire.Height / fire.Width / 1.9));
		const float left = Air.left(AirNumbers, way * t, eye.z);
		look.xyz = look.xyz * left + Fog * (1.0f - left) * look.w;
		layers[count++] = {t, look};
	};
	if (After > 0.5f && Option("smoke", 1) > 0)
	{
		for (const PeakCore::SkyFire& fire : Smokes) { card(fire); }
	}
	std::sort(layers, layers + count, [](const Layer& a, const Layer& b) { return a.T > b.T; });
	for (int n = 0; n < count; ++n)
	{
		colour = colour * (1.0f - layers[n].Look.w) + layers[n].Look.xyz;
	}
	return colour;
}

float3 Shade(const Hit& hit, float3 eye, float3 way, float3 dirX, float3 dirY)
{
	const Item& item = Items[size_t(hit.Which)];
	const float3 away = way * hit.T, place = eye + away;
	// Where the neighbouring pixels meet the same plane.
	const float plane = dot(away, hit.Normal);
	const auto next = [&](float3 d) { const float across = dot(d, hit.Normal); return (std::fabs(across) < 1.0e-4f ? d * hit.T : d * (plane / across)) - away; };
	const float3 dx = next(dirX), dy = next(dirY);
	float3 colour = 0.0f;
	if (item.What == Kind::City)
	{
		PixelParameters at;
		at.WorldPosition_CamRelative = away;
		const float3 gap = place - item.Centre;
		const float3 inside = 50.0f * float3(dot(gap, item.X), dot(gap, item.Y), dot(gap, item.Z)) / item.Half;
		colour = City(at, inside, item.X * item.Half.x / 50.0f, item.Y * item.Half.y / 50.0f, item.Z * item.Half.z / 50.0f, hit.Normal, place, dx, dy, item.Data, item.Data1, Now);
	}
	else if (item.What == Kind::Arena)
	{
		const float moon = std::max(dot(hit.Normal, float3(-0.522, -0.668, 0.530)), 0.0f) * (Option("room", 0) > 0 ? 0.0f : 1.0f);
		colour = item.Colour * ((0.6f + 0.4f * hit.Normal.z) * float3(0.05, 0.058, 0.062) * Walls * float(Option("ambient", 1.0)) + moon * MoonLeft * float3(0.165, 0.265, 0.332));
	}
	else
	{
		colour = item.Colour;
	}
	return Fogged(colour, away, eye.z);
}
}

int main(int argc, char** argv)
{
	using namespace PeakCore;
	if (argc < 13)
	{
		return 1;
	}
	const std::string folder = argv[1];
	const int w = std::atoi(argv[3]), h = std::atoi(argv[4]), samples = std::atoi(argv[5]);
	Now = float(std::atof(argv[6]));
	const double fov = std::atof(argv[7]);
	const float3 eye = float3(std::atof(argv[8]), std::atof(argv[9]), std::atof(argv[10]));
	const double yaw = std::atof(argv[11]) * DegToRad, pitch = std::atof(argv[12]) * DegToRad;
	for (int n = 13; n < argc; ++n)
	{
		const std::string word = argv[n];
		const size_t at = word.find('=');
		Options[word.substr(0, at)] = at == std::string::npos ? 1.0 : std::atof(word.c_str() + at + 1);
	}
	Facades = Load(folder + "/Facades.bin");
	Parts = Load(folder + "/Parts.bin");
	Lights = Load(folder + "/Lights.bin");
	Billows = Load(folder + "/Billows.bin");
	Clouds = Load(folder + "/Clouds.bin");

	// The game's ground plan and what stands on it, or the one to come, of which there are only streets and houses.
	const CityLayout city = Option("corner", 0) > 0 ? CityLayout(StreetPlan::TheCorner()) : CityLayout();
	const Skyline plan(city.Plan);
	AirNumbers = float4(CityAir::Density / 1000.0, CityAir::Falloff / 1000.0, CityAir::DustDensity / 1000.0, CityAir::DustFalloff / 1000.0);
	const HourLook hour = LookOfHour(Option("hour", 0));
	Fog = F(hour.Haze);
	Mist = F(hour.Mist);
	Walls = F(hour.Walls);
	SkyHigh = F(hour.High);
	SkyLow = F(hour.Low);
	Band = F(hour.Band);
	Sunset = float3(std::cos(SunsetBearing), std::sin(SunsetBearing), 0.0);
	Night = float(hour.Photo);
	MoonLeft = float(hour.Moon);
	After = float(Option("after", 1));
	Mains = float(Option("mains", 1));
	for (size_t n = 0; n < plan.Glows.size(); ++n)
	{
		Four(GlowX, n, std::cos(plan.Glows[n].Bearing));
		Four(GlowY, n, std::sin(plan.Glows[n].Bearing));
		Four(GlowK, n, plan.Glows[n].Tight);
		Four(GlowS, n, plan.Glows[n].Strength);
	}
	for (size_t n = 0; n < plan.Fires.size(); ++n)
	{
		Four(FireX, n, (plan.Fires[n].Base.x - Skyline::PlotX) / 100.0);
		Four(FireY, n, plan.Fires[n].Base.y / 100.0);
		Four(FireS, n, plan.Fires[n].Heat);
	}
	const auto add = [](const SkyBlock& b)
	{
		if (b.Kind == District::Whole ? After > 0.5f : b.Kind == District::Burning && After < 0.5f)
		{
			return;
		}
		Item item;
		item.Centre = F(b.Centre);
		item.Half = F(b.Half);
		Turn(item, b.LeanToo, b.Yaw, b.Lean);
		item.Data = float4(float(b.Look), float(b.Seed), b.Kind == District::Lit ? 1.0f : 0.0f, float(b.StreetLight));
		item.Data1 = float4(float(b.Fire.x), float(b.Fire.y), float(b.Fire.z), float(b.BurningStorey));
		Bound(item);
		Items.push_back(item);
	};
	for (const SkyBlock& b : plan.Blocks) { add(b); }
	for (const SkyBlock& b : plan.Roads) { add(b); }
	add(plan.Rest());
	for (const SkyLamp& lamp : plan.Lamps)
	{
		static const float3 Colours[] = {float3(2.5, 2.3, 1.9), float3(1.8, 0.12, 0.05), float3(3.0, 1.1, 0.1), float3(3.2, 0.10, 0.04), float3(2.8, 1.7, 0.6)};
		Item item;
		item.What = Kind::Lamp;
		item.Centre = F(lamp.At);
		item.Half = float3(lamp.Size, lamp.Size, lamp.Size * 0.5) * 0.5f;
		item.X = float3(1, 0, 0);
		item.Y = float3(0, 1, 0);
		item.Z = float3(0, 0, 1);
		item.Colour = Colours[int(lamp.Kind)];
		Bound(item);
		Items.push_back(item);
	}
	if (Option("arena", 1) > 0)
	{
		for (const Block& b : city.Blocks)
		{
			if (b.Material == Surface::Glass || b.When == (After > 0.5f ? Moment::Before : Moment::After))
			{
				continue;
			}
			Item item;
			const bool glows = b.Material == Surface::Light || b.Material == Surface::WarmLight || b.Material == Surface::Ember;
			item.What = glows ? Kind::ArenaLight : Kind::Arena;
			item.Centre = F(b.Box.Origin);
			item.X = F(b.Box.X);
			item.Y = F(b.Box.Y);
			item.Z = F(b.Box.Z);
			item.Half = F(b.Half);
			item.Colour = b.Material == Surface::Light ? float3(1.5, 1.25, 0.9) * 0.5f : glows ? float3(1.7, 0.85, 0.3) * 0.5f : Albedo(b.Material);
			Bound(item);
			Items.push_back(item);
		}
	}
	else
	{
		// Bare ground where it would stand, or the sky shows through from below.
		Vec3 low = city.Plan.Whole.front(), high = low;
		for (const Vec3& corner : city.Plan.Whole)
		{
			low = {std::min(low.x, corner.x), std::min(low.y, corner.y), 0};
			high = {std::max(high.x, corner.x), std::max(high.y, corner.y), 0};
		}
		Item item;
		item.What = Kind::Arena;
		item.Centre = F({(low.x + high.x) * 0.5, (low.y + high.y) * 0.5, Skyline::GroundZ - 10.0});
		item.X = float3(1, 0, 0);
		item.Y = float3(0, 1, 0);
		item.Z = float3(0, 0, 1);
		item.Half = float3((high.x - low.x) * 0.5, (high.y - low.y) * 0.5, 5.0);
		item.Colour = Albedo(Surface::Asphalt);
		Bound(item);
		Items.push_back(item);
	}
	Smokes = plan.Fires;
	Smokes.insert(Smokes.end(), plan.Smokes.begin(), plan.Smokes.end());
	Nodes.reserve(Items.size() * 2);
	Build(0, int(Items.size()));

	if (Option("ambient_only", 0) > 0)
	{
		// The light that falls on level ground from the sky as the sky light sees it, with the fog in front, divided by pi.
		float3 sum = 0.0f, plain = 0.0f;
		double weight = 0.0, all = 0.0;
		for (int j = 0; j < 90; ++j)
		{
			for (int i = 0; i < 360; ++i)
			{
				const double el = (j + 0.5) * DegToRad, az = i * DegToRad;
				const float3 way = float3(std::cos(el) * std::cos(az), std::cos(el) * std::sin(az), std::sin(el));
				const float3 seen = Fogged(Dome(way, float3(0, 0, 0), way * 0.0f, way * 0.0f), way * 1.6e6f, 0.0f);
				sum += seen * float(std::cos(el) * std::sin(el));
				weight += std::cos(el) * std::sin(el);
				plain += seen * float(std::cos(el));
				all += std::cos(el);
			}
		}
		sum = sum / float(weight);
		plain = plain / float(all);
		std::printf("sky, weighted by the cosine: %.4f %.4f %.4f, plain mean %.4f %.4f %.4f\n", double(sum.x), double(sum.y), double(sum.z), double(plain.x), double(plain.y), double(plain.z));
		return 0;
	}

	// Everything around the eye, as Blender lays out a sky: up at the top, the game's west in the middle and north to the left of it.
	const bool around = Option("around", 0) > 0, dome = Option("dome", 0) > 0;
	const auto direction = [&](double px, double py)
	{
		const double turn = (px / w - 0.5) * 2.0 * Pi, rise = (0.5 - py / h) * Pi;
		return float3(-std::cos(turn) * std::cos(rise), -std::sin(turn) * std::cos(rise), std::sin(rise));
	};
	const float3 ahead = float3(std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch));
	const float3 right = float3(-std::sin(yaw), std::cos(yaw), 0.0), above = cross(ahead, right);
	const float tx = float(std::tan(fov * 0.5 * DegToRad)), ty = tx * float(h) / float(w);
	std::vector<float> picture(size_t(w) * size_t(h) * 3);
	std::atomic<int> row{0};
	// This much makes old pictures of the game and of this program agree: a level of High, looking at the night.
	const float exposure = float(std::exp2(-Option("ev", -1.5)) / 1.2);
	const auto work = [&]()
	{
		for (int y = row++; y < h; y = row++)
		{
			for (int x = 0; x < w; ++x)
			{
				float3 sum = 0.0f;
				for (int s = 0; s < samples; ++s)
				{
					const double a = samples == 1 ? 0.5 : std::fmod(0.5 + s * 0.7548776662, 1.0), b = samples == 1 ? 0.5 : std::fmod(0.5 + s * 0.5698402909, 1.0);
					const auto point = [&](double px, double py) { return around ? direction(px, py) : normalize(ahead + right * float((px / w * 2.0 - 1.0)) * tx - above * float((py / h * 2.0 - 1.0)) * ty); };
					const float3 way = point(x + a, y + b), wx = point(x + a + 1, y + b), wy = point(x + a, y + b + 1);
					const Hit hit = dome ? Hit() : Trace(eye, way);
					float3 colour = hit.Which >= 0 ? Shade(hit, eye, way, wx, wy) : Fogged(Dome(way, eye, wx - way, wy - way), way * 1.6e6f, eye.z);
					colour = dome ? colour : Smoky(colour, eye, way, hit.Which >= 0 ? hit.T : 1.0e9f);
					// Averaged as the eye sees it, or a single bright sample wins the pixel. The game's anti-aliasing does the same.
					sum += colour / (1.0f + dot(colour, float3(0.3, 0.5, 0.2)));
				}
				sum = sum / float(samples);
				sum = sum / std::max(1.0f - dot(sum, float3(0.3, 0.5, 0.2)), 0.02f);
				// Vignette of 0.5, as the engine works it out.
				const float vx = (float(x) + 0.5f) / float(w) * 2.0f - 1.0f, vy = ((float(y) + 0.5f) / float(h) * 2.0f - 1.0f) * float(h) / float(w);
				const float tangent = std::sqrt(vx * vx + vy * vy) * 0.5f, cosine = 1.0f / (1.0f + tangent * tangent);
				const float3 shown = around ? sum : Film(sum * exposure * cosine * cosine);
				float* to = &picture[(size_t(y) * size_t(w) + size_t(x)) * 3];
				to[0] = shown.x;
				to[1] = shown.y;
				to[2] = shown.z;
			}
		}
	};
	std::vector<std::thread> threads;
	for (int n = 0; n < int(Option("threads", 2)); ++n)
	{
		threads.emplace_back(work);
	}
	for (std::thread& t : threads)
	{
		t.join();
	}
	FILE* out = std::fopen(argv[2], "wb");
	std::fwrite(picture.data(), 4, picture.size(), out);
	std::fclose(out);
	return 0;
}
