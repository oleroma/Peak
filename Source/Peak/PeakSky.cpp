#include "PeakSky.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"

namespace PeakSkyLook
{
constexpr float Ambient = 4.6f; // stands in for bounced light, so rooms stay readable under a dark sky
// Brighter than the buildings in it, so that they stand out as silhouettes, with a little of the fires' brown in the teal.
const FLinearColor HazeColor(0.010f, 0.030f, 0.028f);
const FLinearColor FlashColor(0.060f, 0.075f, 0.085f);
}

APeakSky::APeakSky()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	UDirectionalLightComponent* Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(RootComponent);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetRelativeRotation(FRotator(-32.0, 52.0, 0.0)); // low enough to reach into the floors
	Moon->Intensity = 1.2f;
	Moon->LightColor = FColor(150, 225, 215);
	Moon->SetAtmosphereSunLight(true);
	Moon->DynamicShadowDistanceMovableLight = 9000.0f;

	USkyAtmosphereComponent* Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(RootComponent);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->Intensity = PeakSkyLook::Ambient;
	SkyLight->LightColor = FColor(255, 205, 195); // takes some of the teal back, or every surface has one colour
	SkyLight->bRealTimeCapture = true;

	Haze = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Haze"));
	Haze->SetupAttachment(RootComponent);
	Haze->FogDensity = 0.022f; // thin enough to see the fires a kilometre away
	Haze->SecondFogData.FogDensity = 0.05f; // dust that still hangs over the street
	Haze->SecondFogData.FogHeightFalloff = 0.25f;
	Haze->SetFogInscatteringColor(PeakSkyLook::HazeColor);
	Haze->FogHeightFalloff = 0.05f;
	Haze->FogMaxOpacity = 0.96f;

	UPostProcessComponent* Camera = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->bUnbound = true;
	Camera->Settings.bOverride_MotionBlurAmount = true;
	Camera->Settings.MotionBlurAmount = 0.0f;
	Camera->Settings.bOverride_FilmGrainIntensity = true;
	Camera->Settings.FilmGrainIntensity = 0.15f;
	// Fixed at EV 0. An adapting camera would brighten the night until it looks like day.
	Camera->Settings.bOverride_AutoExposureMinBrightness = true;
	Camera->Settings.AutoExposureMinBrightness = 0.0f;
	Camera->Settings.bOverride_AutoExposureMaxBrightness = true;
	Camera->Settings.AutoExposureMaxBrightness = 0.0f;
}

void APeakSky::SetFlash(double Strength)
{
	if (FMath::IsNearlyEqual(Strength, ShownFlash, 0.004) && (Strength > 0.0 || ShownFlash <= 0.0))
	{
		return; // each change rebuilds the fog, and nearly always there is none
	}
	ShownFlash = Strength;
	const float Amount = static_cast<float>(Strength);
	Haze->SetFogInscatteringColor(PeakSkyLook::HazeColor + PeakSkyLook::FlashColor * Amount);
	SkyLight->SetIntensity(PeakSkyLook::Ambient * (1.0f + 0.25f * Amount));
}
