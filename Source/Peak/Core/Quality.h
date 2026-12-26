// The graphics levels as plain numbers, and which one a graphics card gets when nobody has chosen.
#pragma once

#include <algorithm>
#include <cctype>
#include <string>

namespace PeakCore
{
enum class QualityLevel : int { Low, Medium, High, Ultra, Count };
constexpr int QualityLevels = static_cast<int>(QualityLevel::Count);

inline const char* QualityName(QualityLevel level)
{
	static const char* const names[] = {"Low", "Medium", "High", "Ultra"};
	static_assert(sizeof(names) / sizeof(names[0]) == static_cast<size_t>(QualityLevels), "one name per level");
	return names[static_cast<int>(level)];
}

/** The big features of High and Ultra. PeakQuality.cpp gives each of them a console variable, so that a slow or a black
 *  picture can be traced to one of them. */
struct Features
{
	bool Lumen = false;          // light that bounces, and reflections of what is not on the screen
	bool Rays = false;           // traced by the card against the real shapes, for Lumen and for shadows
	bool MegaLights = false;     // every lamp and every fire throws shadows, for one price
	bool Nanite = false;
	bool VirtualShadows = false; // of the moon, sharp down to a railing
	bool RealLamps = false;      // lamps and fires in the units and sizes of Core/Lamps.h
	bool WindowLight = false;    // beside them the cold light of the night, one more lamp for every window near the player

	bool operator==(const Features&) const = default;
};

/** What really runs: the wish, without what the level leaves out and what the card cannot do. */
inline Features FeaturesFor(QualityLevel level, const Features& wish, bool cardTracesRays)
{
	const bool full = level >= QualityLevel::High;
	Features on;
	on.Lumen = full && wish.Lumen; // without rays it traces distance fields, which is coarser
	on.Rays = full && wish.Rays && cardTracesRays;
	on.MegaLights = on.Rays && wish.MegaLights;
	on.Nanite = full && wish.Nanite;
	on.VirtualShadows = full && wish.VirtualShadows; // with Nanite they are the cheaper ones: plain shadow maps cost an RTX 5060 3 ms more
	// Lamps with real units shine through floors when they throw no shadows. The spot lights of the lower levels end there.
	on.RealLamps = on.MegaLights && wish.RealLamps;
	on.WindowLight = on.RealLamps && wish.WindowLight;
	return on;
}

/** One of Unreal's console variables with its value on every level. All levels name all of them, so nothing is left over after a change. */
struct EngineSetting
{
	const char* Name;
	double Value[QualityLevels];
	bool Features::*Needs = nullptr; // without this feature the value is that of Medium
};

inline double ValueOf(const EngineSetting& setting, QualityLevel level, const Features& on)
{
	return setting.Value[static_cast<int>(setting.Needs && !(on.*setting.Needs) ? std::min(level, QualityLevel::Medium) : level)];
}

/** Only what can change while the game runs. Low is for the 780M: 60 frames a second in the worst 1 %, measured at 1920 x 1080. Config/DefaultEngine.ini
 *  compiles the shaders for all of it. PeakQuality.cpp switches r.RayTracing.Enable itself, before it asks what the card can do. */
inline constexpr EngineSetting EngineSettings[] = {
	// Epic's own sets for Lumen. 2 is made for 60 frames a second, 3 for 30. What stands below outranks them.
	{"sg.GlobalIlluminationQuality", {3, 3, 2, 3}},
	{"sg.ReflectionQuality", {3, 3, 2, 3}},
	// Which branch the materials take: 0 a few texture samples, 2 without relief close by, 1 all of it.
	{"r.MaterialQualityLevel", {0, 2, 1, 1}},
	// Sharpness. 1 is FXAA, 2 TAA, 4 TSR, which also rebuilds detail from earlier frames.
	{"r.ScreenPercentage", {67, 80, 67, 100}}, // bounced light and rays cost by the pixel, and TSR hides the difference
	{"r.AntiAliasingMethod", {1, 2, 4, 4}},
	{"r.TSR.History.ScreenPercentage", {100, 100, 100, 200}}, // 200 cost a third of the frame on an RTX 5060
	{"r.Tonemapper.Sharpen", {0, 0.35, 0.25, 0.25}},
	// Shadows of the moon, then of lamps.
	// One cascade is enough on Low. A higher RadiusThreshold there leaves out the shadow of whole houses, and moonlight lies on the road in streaks.
	{"r.Shadow.CSM.MaxCascades", {1, 2, 3, 3}},
	{"r.Shadow.MaxCSMResolution", {2048, 1024, 2048, 2048}}, // Low has one map for everything. With 1024 the light of a window lies on the floor in steps
	{"r.Shadow.DistanceScale", {0.6, 0.8, 1, 1.2}},
	{"r.Shadow.MaxResolution", {1024, 1024, 1024, 2048}},
	{"r.Shadow.RadiusThreshold", {0.01, 0.03, 0.02, 0.01}},
	{"r.ShadowQuality", {3, 4, 5, 5}},
	{"r.Nanite", {0, 0, 1, 1}, &Features::Nanite},
	// The moon alone uses them, the lamps have MegaLights. 2048 pages take 128 MB of video memory or more.
	{"r.Shadow.Virtual.Enable", {0, 0, 1, 1}, &Features::VirtualShadows},
	{"r.Shadow.Virtual.MaxPhysicalPages", {2048, 2048, 2048, 4096}},
	{"r.Shadow.Virtual.ResolutionLodBiasDirectional", {0, 0, -0.5, -1.5}},
	{"r.MegaLights.Allowed", {0, 0, 1, 1}, &Features::MegaLights},
	{"r.MegaLights.NumSamplesPerPixel", {4, 4, 2, 4}}, // 4 is the engine's own number
	// 1 is Lumen for bounced light, and 1 is Lumen for reflections, where 2 is what the screen shows.
	{"r.DynamicGlobalIlluminationMethod", {0, 0, 1, 1}, &Features::Lumen},
	{"r.ReflectionMethod", {2, 2, 1, 1}, &Features::Lumen},
	{"r.Lumen.HardwareRayTracing", {0, 0, 1, 1}, &Features::Rays},
	{"r.Lumen.ScreenProbeGather.DownsampleFactor", {32, 32, 16, 16}}, // pixels between two probes. 32 blurs small rooms
	{"r.Lumen.TranslucencyReflections.FrontLayer.Allow", {0, 0, 0, 1}, &Features::Lumen}, // fires in a window pane, for a whole second pass of reflections
	// Rays go no further than the towers. What is behind them is painted.
	{"r.RayTracing.Culling", {3, 3, 3, 3}},
	{"r.RayTracing.Culling.Radius", {10000, 10000, 10000, 20000}},
	{"r.RayTracing.Culling.Angle", {1, 1, 0.5, 0.5}},
	{"r.DistanceFieldAO", {0, 0, 0, 0}}, // it would switch itself on together with the distance fields
	{"r.SSR.Quality", {0, 1, 2, 2}},
	{"r.AmbientOcclusionLevels", {0, 2, 3, 3}}, // its dots need several frames to blur, which FXAA on Low does not have
	{"r.VolumetricFog", {0, 0, 1, 1}},
	{"r.VolumetricFog.GridPixelSize", {16, 16, 16, 8}},
	{"r.VolumetricFog.GridSizeZ", {64, 64, 64, 128}},
	{"r.BloomQuality", {0, 3, 4, 5}},
	{"r.InstanceCulling.OcclusionCull", {1, 0, 0, 0}}, // leaves out models behind walls: 1 to 2.4 ms on the 780M. It looks at the last frame, so take it out if things pop in at corners
	{"r.ViewDistanceScale", {0.8, 0.9, 1, 1.2}}, // of small things that have a distance at which they vanish
	{"r.StaticMeshLODDistanceScale", {2, 1.4, 1, 1}}, // the higher, the sooner a model gets simpler. Nanite does not ask
};

constexpr int MostAsh = 72;
constexpr int MostBeams = 16; // cars whose headlights light the street

/** What the game itself does more or less of. */
struct QualityProfile
{
	int ShadowedLamps;  // the nearest ceiling lamps throw shadows
	int ShadowedFires;
	int FireLights;     // small fires that light their surroundings
	int HeadLights;     // cars whose headlights light the street, FindBeams in Skyline.h says which
	int FlameSheets;    // per fire, one behind the other
	int AshFlakes;      // that fall around the player under the open sky
	double HitDebris;   // times the usual number of grains and sparks per bullet
	bool FlashShadows;  // the player's muzzle flash throws shadows
	bool Haze;          // lamps and fires draw cones in the dusty air
	float Ambient;      // light from the sky, standing in for bounced light
	float Bloom;
	float DarkestEv, BrightestEv; // how far the eye adapts. Equal: not at all, which is also free
};

inline const QualityProfile& ProfileOf(QualityLevel level)
{
	static constexpr QualityProfile profiles[] = {
		{0, 0, 6, 2, 2, 20, 0.7, false, false, 4.6f, 0.0f, 0.0f, 0.0f},
		{2, 0, 8, 6, 3, 40, 1.0, false, false, 4.3f, 0.30f, -0.4f, 0.5f},
		{4, 1, 12, 12, 3, 56, 1.4, true, true, 4.1f, 0.34f, -0.5f, 0.6f},
		{8, 2, 16, MostBeams, 4, MostAsh, 1.8, true, true, 4.6f, 0.34f, -0.5f, 0.6f},
	};
	static_assert(sizeof(profiles) / sizeof(profiles[0]) == static_cast<size_t>(QualityLevels), "one profile per level");
	return profiles[static_cast<int>(level)];
}

/** The sky and the lens. */
struct LensLook
{
	float Ambient;               // light from the sky. Without Lumen it also stands in for bounced light
	float SkyLeak;               // how much of it Lumen lets into closed rooms
	float Bloom;
	float DarkestEv, BrightestEv; // how far the eye adapts. Equal: not at all, which is also free
	float Highlights, Shadows;   // contrast left between a lamp, a dark corner and the rest of the picture. 1: all of it
	float Shoulder;              // of the film: how softly what is too bright ends in white
	float Moon;                  // lux
	float MoonBounce;            // times what floors and walls throw back of it. Where a wall is gone it is all the light there is
	float Bias;                  // EV, how much brighter than a middle grey the eye shows what it got used to. The engine's own number is 1, a night looks like one below 0
	float Contrast;              // of the grade: what is darker than a middle grey gets darker, and what is brighter brighter. 1: as the light left it
	float DarkestOutdoors;       // EV. In the street the eye does not get used to the dark as far as in a room, or it makes day of every night
};

/** Real lamps are far brighter close by than on the floor, and Lumen lights the rooms. So the sky lets in no more than it takes to tell a shape from the dark behind it. */
inline LensLook LensFor(QualityLevel level, const Features& on)
{
	const QualityProfile& profile = ProfileOf(level);
	if (!on.RealLamps)
	{
		return {profile.Ambient, 0.35f, profile.Bloom, profile.DarkestEv, profile.BrightestEv, 1.0f, 1.0f, 0.26f, 1.32f, 1.0f, 1.0f, 1.05f, profile.DarkestEv};
	}
	return {4.5f, 0.1f, 0.4f, -1.7f, 1.0f, 0.75f, 0.7f, 0.32f, 2.5f, 4.5f, -0.8f, 1.13f, -0.5f};
}

/** Graphics built into the processor. The memory says nothing: some of them claim 8 GB of the PC's own. */
inline bool IsIntegratedGpu(const std::string& name)
{
	std::string lower;
	for (const char letter : name)
	{
		lower += static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
	}
	const auto has = [&lower](const char* part) { return lower.find(part) != std::string::npos; };
	if (has("nvidia") || has("geforce"))
	{
		return false;
	}
	if (has("intel"))
	{
		// Arc cards are called A380, B580 and so on. An Arc without such a number is part of a processor.
		for (size_t at = 0; at + 3 < lower.size(); ++at)
		{
			const bool starts = at == 0 || lower[at - 1] == ' ';
			if (starts && (lower[at] == 'a' || lower[at] == 'b') && std::isdigit(static_cast<unsigned char>(lower[at + 1]))
				&& std::isdigit(static_cast<unsigned char>(lower[at + 2])) && std::isdigit(static_cast<unsigned char>(lower[at + 3])))
			{
				return false;
			}
		}
		return true;
	}
	// AMD's cards are Radeon RX, Pro or VII. "Radeon 780M Graphics" and "Radeon(TM) Graphics" are processors.
	return (has("radeon") || has("amd")) && !has(" rx ") && !has(" pro ") && !has(" vii");
}

/** The level for a card nobody has chosen one for. */
inline QualityLevel QualityFor(const std::string& gpu, double videoMemoryGb)
{
	if (IsIntegratedGpu(gpu) || videoMemoryGb < 3.5)
	{
		return QualityLevel::Low;
	}
	// Cards with 8 GB can be set to Ultra by hand. They get it by themselves once it is measured to be fast enough.
	return videoMemoryGb < 5.5 ? QualityLevel::Medium : videoMemoryGb < 9.0 ? QualityLevel::High : QualityLevel::Ultra;
}

/** What the settings hold: a level, or anything else for "never chosen". The choice always wins. */
inline QualityLevel QualityToUse(int chosen, QualityLevel automatic)
{
	return chosen >= 0 && chosen < QualityLevels ? static_cast<QualityLevel>(chosen) : automatic;
}
}
