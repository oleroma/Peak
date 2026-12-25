#include "Check.h"
#include "Fires.h"
#include "Quality.h"

#include <cstring>

using namespace PeakCore;

static constexpr Features Everything{true, true, true, true, true, true, true};

static double ValueOf(const char* name, QualityLevel level, const Features& on)
{
	for (const EngineSetting& setting : EngineSettings)
	{
		if (std::strcmp(setting.Name, name) == 0)
		{
			return ValueOf(setting, level, on);
		}
	}
	EXPECT(false);
	return 0.0;
}

/** On a card that can do everything. */
static double ValueOf(const char* name, QualityLevel level) { return ValueOf(name, level, FeaturesFor(level, Everything, true)); }

static void Settings()
{
	for (const EngineSetting& a : EngineSettings)
	{
		int same = 0;
		for (const EngineSetting& b : EngineSettings)
		{
			same += std::strcmp(a.Name, b.Name) == 0 ? 1 : 0;
		}
		EXPECT(same == 1);
		EXPECT(std::strncmp(a.Name, "r.", 2) == 0 || std::strncmp(a.Name, "sg.", 3) == 0);
	}
	// What the 780M needs, whose graphics unit is the limit everywhere.
	EXPECT(ValueOf("r.ScreenPercentage", QualityLevel::Low) == 60);
	EXPECT(ValueOf("r.ViewDistanceScale", QualityLevel::Low) <= 0.5);
	EXPECT(ValueOf("r.AntiAliasingMethod", QualityLevel::Low) == 1);
	EXPECT(ValueOf("r.MaterialQualityLevel", QualityLevel::Low) == 0 && ValueOf("r.MaterialQualityLevel", QualityLevel::High) == 1); // the engine's own number is 1
	for (const char* off : {"r.DynamicGlobalIlluminationMethod", "r.DistanceFieldAO", "r.SSR.Quality", "r.VolumetricFog", "r.BloomQuality"})
	{
		EXPECT(ValueOf(off, QualityLevel::Low) == 0);
	}
	// A set of Epic's holds many of the single ones, so it has to come first.
	EXPECT(std::strncmp(EngineSettings[0].Name, "sg.", 3) == 0 && std::strncmp(EngineSettings[1].Name, "sg.", 3) == 0);
}

static void BigFeatures()
{
	const char* const switches[] = {"r.DynamicGlobalIlluminationMethod", "r.Lumen.HardwareRayTracing", "r.MegaLights.Allowed", "r.Nanite", "r.Shadow.Virtual.Enable"};
	for (const QualityLevel level : {QualityLevel::Low, QualityLevel::Medium})
	{
		EXPECT(FeaturesFor(level, Everything, true) == Features{});
		for (const char* name : switches)
		{
			EXPECT(ValueOf(name, level) == 0);
		}
		EXPECT(ValueOf("r.ReflectionMethod", level) == 2);
	}
	for (const QualityLevel level : {QualityLevel::High, QualityLevel::Ultra})
	{
		const bool sharpMoon = level == QualityLevel::Ultra; // virtual shadows cost High too much of its frame
		Features most = Everything;
		most.VirtualShadows = sharpMoon;
		EXPECT(FeaturesFor(level, Everything, true) == most);
		for (const char* name : switches)
		{
			EXPECT(ValueOf(name, level) == (std::string(name) == "r.Shadow.Virtual.Enable" && !sharpMoon ? 0 : 1));
		}
		EXPECT(ValueOf("r.ReflectionMethod", level) == 1);

		// A card without rays: Lumen in software, and the spot lights, because nothing would keep real lamps in their rooms.
		const Features old = FeaturesFor(level, Everything, false);
		EXPECT(old.Lumen && old.Nanite && old.VirtualShadows == sharpMoon && !old.Rays && !old.MegaLights && !old.RealLamps && !old.WindowLight);
		EXPECT(ValueOf("r.MegaLights.Allowed", level, old) == 0 && ValueOf("r.Lumen.HardwareRayTracing", level, old) == 0);
		EXPECT(ValueOf("r.DynamicGlobalIlluminationMethod", level, old) == 1);
		EXPECT(ProfileOf(level).ShadowedLamps > 0);

		// Each one can be switched off alone, and takes along only what cannot stand without it.
		Features wish = Everything;
		wish.Lumen = false;
		EXPECT(ValueOf("r.ReflectionMethod", level, FeaturesFor(level, wish, true)) == 2 && FeaturesFor(level, wish, true).RealLamps);
		wish = Everything;
		wish.Nanite = false;
		EXPECT(ValueOf("r.Nanite", level, FeaturesFor(level, wish, true)) == 0 && ValueOf("r.Shadow.Virtual.Enable", level, FeaturesFor(level, wish, true)) == (sharpMoon ? 1 : 0));
		wish = Everything;
		wish.RealLamps = false;
		EXPECT(ValueOf("r.MegaLights.Allowed", level, FeaturesFor(level, wish, true)) == 1 && !FeaturesFor(level, wish, true).RealLamps && !FeaturesFor(level, wish, true).WindowLight);
	}
}

static void Lens()
{
	for (int index = 0; index < QualityLevels; ++index)
	{
		const QualityLevel level = static_cast<QualityLevel>(index);
		for (const bool rays : {false, true})
		{
			const Features on = FeaturesFor(level, Everything, rays);
			const LensLook look = LensFor(level, on);
			EXPECT(on.RealLamps ? look.DarkestEv - look.Bias >= -1.05f : look.DarkestEv >= -1.5f); // dark has to stay dark
			EXPECT(look.BrightestEv - look.DarkestEv <= 2.85f); // one glance at a lamp must not blacken the room
			EXPECT(look.Contrast >= 1.0f && look.Contrast <= 1.2f);
			EXPECT((look.Bloom > 0.0f) == (ValueOf("r.BloomQuality", level) > 0));
			EXPECT(on.RealLamps ? look.Ambient * look.SkyLeak < 0.5f && look.Moon > 1.32f : look.Ambient == ProfileOf(level).Ambient && look.Moon == 1.32f && look.MoonBounce == 1.0f);
			EXPECT(on.RealLamps ? look.Bias < 0.0f : look.Highlights == 1.0f && look.Shadows == 1.0f && look.Bias == 1.0f);
		}
	}
}

static void Profiles()
{
	const QualityProfile& low = ProfileOf(QualityLevel::Low);
	EXPECT(low.ShadowedLamps == 0 && low.ShadowedFires == 0 && !low.FlashShadows && !low.Haze);
	EXPECT(low.DarkestEv == 0.0f && low.BrightestEv == 0.0f);
	for (int index = 0; index < QualityLevels; ++index)
	{
		const QualityLevel level = static_cast<QualityLevel>(index);
		const QualityProfile& now = ProfileOf(level);
		EXPECT(now.FlameSheets >= 1 && now.FlameSheets <= MostSheets && now.AshFlakes <= MostAsh);
		EXPECT(now.BrightestEv - now.DarkestEv <= 1.2f); // dark has to stay dark
		EXPECT(now.Haze == (ValueOf("r.VolumetricFog", level) > 0));
		EXPECT((now.Bloom > 0.0f) == (ValueOf("r.BloomQuality", level) > 0));
		if (index > 0)
		{
			const QualityProfile& less = ProfileOf(static_cast<QualityLevel>(index - 1));
			EXPECT(now.ShadowedLamps >= less.ShadowedLamps && now.FireLights >= less.FireLights && now.HeadLights >= less.HeadLights && now.HitDebris >= less.HitDebris);
		}
	}
}

static void Cards()
{
	for (const char* name : {"AMD Radeon 780M Graphics", "AMD Radeon(TM) Graphics", "AMD Radeon(TM) 780M", "Intel(R) UHD Graphics 770",
		"Intel(R) Iris(R) Xe Graphics", "Intel(R) Arc(TM) Graphics", "Intel(R) Arc(TM) 140V GPU (16GB)"})
	{
		EXPECT(IsIntegratedGpu(name));
		EXPECT(QualityFor(name, 8.0) == QualityLevel::Low);
	}
	for (const char* name : {"NVIDIA GeForce RTX 5060 Laptop GPU", "NVIDIA GeForce GTX 1650", "AMD Radeon RX 7600", "AMD Radeon RX 7600M XT",
		"Intel(R) Arc(TM) A380 Graphics", "Intel(R) Arc(TM) B580 Graphics", "AMD Radeon Pro W6600", ""})
	{
		EXPECT(!IsIntegratedGpu(name));
	}
	EXPECT(QualityFor("NVIDIA GeForce RTX 5060 Laptop GPU", 7.8) == QualityLevel::High);
	EXPECT(QualityFor("NVIDIA GeForce RTX 2060", 5.9) == QualityLevel::High);
	EXPECT(QualityFor("NVIDIA GeForce GTX 1650", 3.9) == QualityLevel::Medium);
	EXPECT(QualityFor("NVIDIA GeForce GT 1030", 1.9) == QualityLevel::Low);
	EXPECT(QualityFor("", 0.0) == QualityLevel::Low); // nothing known
}

static void Choice()
{
	EXPECT(QualityToUse(-1, QualityLevel::High) == QualityLevel::High);
	EXPECT(QualityToUse(0, QualityLevel::Ultra) == QualityLevel::Low);
	EXPECT(QualityToUse(3, QualityLevel::Low) == QualityLevel::Ultra);
	EXPECT(QualityToUse(4, QualityLevel::Low) == QualityLevel::Low);
}

int main()
{
	Settings();
	BigFeatures();
	Lens();
	Profiles();
	Cards();
	Choice();
	return Report();
}
