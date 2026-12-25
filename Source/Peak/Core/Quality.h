// The graphics levels as plain numbers, and which one a graphics card gets when nobody has chosen.
#pragma once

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

/** One of Unreal's console variables with its value on every level. All levels name all of them, so nothing is left over after a change. */
struct EngineSetting
{
	const char* Name;
	double Value[QualityLevels];
};

/** Only what can change while the game runs. Low is what the 780M ran before there were levels. */
inline constexpr EngineSetting EngineSettings[] = {
	// Sharpness. 1 is FXAA, 2 TAA, 4 TSR, which also rebuilds detail from earlier frames.
	{"r.ScreenPercentage", {75, 80, 85, 100}},
	{"r.AntiAliasingMethod", {1, 2, 4, 4}},
	{"r.TSR.History.ScreenPercentage", {100, 100, 100, 200}}, // 200 cost a third of the frame on an RTX 5060
	{"r.Tonemapper.Sharpen", {0, 0.35, 0.25, 0.25}},
	// Shadows of the moon, then of lamps.
	{"r.Shadow.CSM.MaxCascades", {2, 2, 3, 3}},
	{"r.Shadow.MaxCSMResolution", {1024, 1024, 2048, 2048}},
	{"r.Shadow.DistanceScale", {0.6, 0.8, 1, 1.2}},
	{"r.Shadow.MaxResolution", {1024, 1024, 1024, 2048}},
	{"r.Shadow.RadiusThreshold", {0.03, 0.03, 0.02, 0.01}},
	{"r.ShadowQuality", {4, 4, 5, 5}},
	// 1 is Lumen. It also needs r.GenerateMeshDistanceFields, which is only read when the engine starts.
	{"r.DynamicGlobalIlluminationMethod", {0, 0, 0, 1}},
	{"r.ReflectionMethod", {2, 2, 2, 1}},
	{"r.Lumen.ScreenProbeGather.DownsampleFactor", {32, 32, 32, 32}},
	{"r.DistanceFieldAO", {0, 0, 0, 0}}, // it would switch itself on together with the distance fields
	{"r.SSR.Quality", {0, 1, 2, 2}},
	{"r.AmbientOcclusionLevels", {1, 2, 3, 3}},
	{"r.VolumetricFog", {0, 0, 1, 1}},
	{"r.VolumetricFog.GridPixelSize", {16, 16, 16, 8}},
	{"r.VolumetricFog.GridSizeZ", {64, 64, 64, 96}},
	{"r.BloomQuality", {0, 3, 4, 5}},
	{"r.ViewDistanceScale", {0.8, 0.9, 1, 1.2}}, // of small things that have a distance at which they vanish
};

constexpr int MostAsh = 72;

/** What the game itself does more or less of. */
struct QualityProfile
{
	int ShadowedLamps;  // the nearest ceiling lamps throw shadows
	int ShadowedFires;
	int FireLights;     // small fires that light their surroundings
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
		{0, 0, 8, 2, 28, 0.7, false, false, 4.6f, 0.0f, 0.0f, 0.0f},
		{2, 0, 8, 3, 40, 1.0, false, false, 4.3f, 0.30f, -0.4f, 0.5f},
		{4, 1, 12, 3, 56, 1.4, true, true, 4.1f, 0.34f, -0.5f, 0.6f},
		{8, 2, 16, 4, MostAsh, 1.8, true, true, 4.6f, 0.34f, -0.5f, 0.6f},
	};
	static_assert(sizeof(profiles) / sizeof(profiles[0]) == static_cast<size_t>(QualityLevels), "one profile per level");
	return profiles[static_cast<int>(level)];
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
