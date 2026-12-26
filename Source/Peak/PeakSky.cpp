#include "PeakSky.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Core/Hour.h"
#include "Core/Quality.h"

namespace PeakSkyLook
{
const FLinearColor FlashColor(0.060f, 0.075f, 0.085f);
constexpr float NightMoon = 1.32f; // lux on the lower levels, and what the haze gets on every level
FLinearColor Colour(const PeakCore::Vec3& Light) { return FLinearColor(static_cast<float>(Light.x), static_cast<float>(Light.y), static_cast<float>(Light.z)); }
}

APeakSky::APeakSky()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(RootComponent);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetRelativeRotation(FRotator(-32.0, 52.0, 0.0)); // low enough to reach into the floors
	Moon->Intensity = PeakSkyLook::NightMoon;
	Moon->LightColor = FColor(168, 208, 230); // cold against the fires
	Moon->SetAtmosphereSunLight(false); // the dome is the whole sky, the engine draws none
	Moon->DynamicShadowDistanceMovableLight = 9000.0f;

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->Intensity = Ambient;
	SkyLight->LightColor = FColor(230, 226, 240); // the clouds over the fires are violet. Redder than this, and white furniture is pink wherever no lamp shines
	SkyLight->bRealTimeCapture = true; // of the haze and of the dome, whose material is marked as sky. Without either it would be black
	// Whatever faces down gets what floors throw back. Left black, as it comes, ceilings vanish and people lose their chins.
	SkyLight->bLowerHemisphereIsBlack = true; // the engine means one colour, that of the next line
	const PeakCore::HourLook Night = PeakCore::LookOfHour(0.0);
	SkyLight->LowerHemisphereColor = PeakSkyLook::Colour(Night.Floor);

	Haze = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Haze"));
	Haze->SetupAttachment(RootComponent);
	Haze->FogDensity = static_cast<float>(PeakCore::CityAir::Density);
	Haze->FogHeightFalloff = static_cast<float>(PeakCore::CityAir::Falloff);
	Haze->SecondFogData.FogDensity = static_cast<float>(PeakCore::CityAir::DustDensity); // dust that still hangs over the street
	Haze->SecondFogData.FogHeightFalloff = static_cast<float>(PeakCore::CityAir::DustFalloff);
	Haze->FogMaxOpacity = static_cast<float>(PeakCore::CityAir::Most);
	Haze->SetFogInscatteringColor(FogColor(0.0));

	// What the volumetric fog of the higher levels scatters: concrete dust, which throws light mostly onwards.
	Haze->VolumetricFogAlbedo = FColor(205, 200, 190);
	Haze->VolumetricFogScatteringDistribution = 0.45f;
	Haze->VolumetricFogDistance = 4500.0f;
	Haze->VolumetricFogExtinctionScale = 1.6f;

	Lens = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Lens"));
	Lens->SetupAttachment(RootComponent);
	Lens->bUnbound = true;
	FPostProcessSettings& Look = Lens->Settings;
	Look.bOverride_MotionBlurAmount = true;
	Look.MotionBlurAmount = 0.0f;
	Look.bOverride_FilmGrainIntensity = true;
	Look.FilmGrainIntensity = 0.12f;
	Look.bOverride_VignetteIntensity = true;
	Look.VignetteIntensity = 0.5f;
	// Fixed at EV 0 until a level says otherwise. A freely adapting camera would brighten the night until it looks like day.
	Look.bOverride_AutoExposureMinBrightness = true;
	Look.AutoExposureMinBrightness = 0.0f;
	Look.bOverride_AutoExposureMaxBrightness = true;
	Look.AutoExposureMaxBrightness = 0.0f;
	Look.bOverride_AutoExposureBias = true;
	Look.bOverride_AutoExposureSpeedUp = true;
	Look.AutoExposureSpeedUp = 2.0f;
	Look.bOverride_AutoExposureSpeedDown = true;
	Look.AutoExposureSpeedDown = 0.7f; // eyes take longer to get used to the dark
	Look.bOverride_BloomIntensity = true;
	Look.BloomIntensity = 0.0f;
	// The grade ends up in one small lookup table, so it costs the same on every level: nothing.
	// Cold shadows under warm lamps, a little less colour, and shadows that go down before they go black.
	Look.bOverride_ColorSaturation = true;
	Look.ColorSaturation = FVector4(1.0, 1.0, 1.0, 0.93);
	Look.bOverride_ColorContrast = true;
	Look.bOverride_ColorGainShadows = true;
	Look.ColorGainShadows = FVector4(0.93, 1.0, 1.06, 1.0);
	Look.bOverride_ColorGainHighlights = true;
	Look.ColorGainHighlights = FVector4(1.04, 1.0, 0.95, 1.0);
	// Lumen shuts the sky out of closed rooms. This is how much of it still gets in.
	Look.bOverride_LumenSkylightLeaking = true;
	// The eye sees a lamp and what stands beside it at once, a camera burns out or drowns one of them.
	Look.bOverride_LocalExposureHighlightContrastScale = true;
	Look.bOverride_LocalExposureShadowContrastScale = true;
	Look.bOverride_FilmShoulder = true;
}

void APeakSky::SetQuality(const PeakCore::QualityProfile& Profile, const PeakCore::LensLook& Eye)
{
	Ambient = Eye.Ambient;
	// The haze in the street keeps its brightness, however little the sky gives to the rooms.
	SkyLight->SetVolumetricScatteringIntensity(Profile.Ambient / Eye.Ambient);
	// Beside real lamps the moon has to be stronger. The haze keeps its brightness here too.
	MoonLux = Eye.Moon;
	Moon->SetIndirectLightingIntensity(Eye.MoonBounce);
	Moon->SetVolumetricScatteringIntensity(PeakSkyLook::NightMoon / Eye.Moon);
	ShowLight();
	Haze->SetVolumetricFog(Profile.Haze);
	FPostProcessSettings& Look = Lens->Settings;
	Look.BloomIntensity = Eye.Bloom;
	DarkestInside = Eye.DarkestEv;
	DarkestOutdoors = Eye.DarkestOutdoors;
	SetOutdoors(bOpenSky);
	Look.AutoExposureMaxBrightness = Eye.BrightestEv;
	Look.AutoExposureBias = Eye.Bias;
	Look.ColorContrast = FVector4(1.0, 1.0, 1.0, Eye.Contrast);
	Look.LumenSkylightLeaking = Eye.SkyLeak;
	Look.LocalExposureHighlightContrastScale = Eye.Highlights;
	Look.LocalExposureShadowContrastScale = Eye.Shadows;
	Look.FilmShoulder = Eye.Shoulder;
}

void APeakSky::SetOutdoors(bool bOutdoors)
{
	bOpenSky = bOutdoors;
	Lens->Settings.AutoExposureMinBrightness = bOpenSky ? DarkestOutdoors : DarkestInside;
}

void APeakSky::SetBrightness(float Brightness)
{
	Lens->Settings.bOverride_ColorGamma = true;
	Lens->Settings.ColorGamma = FVector4(1.0, 1.0, 1.0, Brightness);
}

void APeakSky::SetFlash(double Strength)
{
	if (FMath::IsNearlyEqual(Strength, ShownFlash, 0.004) && (Strength > 0.0 || ShownFlash <= 0.0))
	{
		return; // each change rebuilds the fog, and nearly always there is none
	}
	ShownFlash = Strength;
	ShowLight();
}

void APeakSky::SetHour(double Hour)
{
	ShownHour = Hour;
	ShowLight();
}

FLinearColor APeakSky::FogColor(double Hour, double Flash)
{
	return PeakSkyLook::Colour(PeakCore::LookOfHour(Hour).Haze) + PeakSkyLook::FlashColor * static_cast<float>(Flash);
}

void APeakSky::ShowLight()
{
	const PeakCore::HourLook Now = PeakCore::LookOfHour(ShownHour);
	Haze->SetFogInscatteringColor(FogColor(ShownHour, ShownFlash));
	SkyLight->SetIntensity(Ambient * static_cast<float>(Now.SkyLight * (1.0 + 0.25 * ShownFlash)));
	SkyLight->SetLowerHemisphereColor(PeakSkyLook::Colour(Now.Floor));
	Moon->SetIntensity(MoonLux * static_cast<float>(Now.Moon));
	Moon->SetVisibility(Now.Moon > 0.001); // its shadows cost as much without any light
}
