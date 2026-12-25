#include "Check.h"
#include "Fires.h"
#include "Quality.h"

#include <cstring>

using namespace PeakCore;

static double ValueOf(const char* name, QualityLevel level)
{
	for (const EngineSetting& setting : EngineSettings)
	{
		if (std::strcmp(setting.Name, name) == 0)
		{
			return setting.Value[static_cast<int>(level)];
		}
	}
	EXPECT(false);
	return 0.0;
}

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
		EXPECT(std::strncmp(a.Name, "r.", 2) == 0);
	}
	// The light profile the 780M was measured with.
	EXPECT(ValueOf("r.ScreenPercentage", QualityLevel::Low) == 75);
	EXPECT(ValueOf("r.AntiAliasingMethod", QualityLevel::Low) == 1);
	for (const char* off : {"r.DynamicGlobalIlluminationMethod", "r.DistanceFieldAO", "r.SSR.Quality", "r.VolumetricFog", "r.BloomQuality"})
	{
		EXPECT(ValueOf(off, QualityLevel::Low) == 0);
	}
	EXPECT(ValueOf("r.DynamicGlobalIlluminationMethod", QualityLevel::High) == 0);
	EXPECT(ValueOf("r.DynamicGlobalIlluminationMethod", QualityLevel::Ultra) == 1);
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
			EXPECT(now.ShadowedLamps >= less.ShadowedLamps && now.FireLights >= less.FireLights && now.HitDebris >= less.HitDebris);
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
	Profiles();
	Cards();
	Choice();
	return Report();
}
