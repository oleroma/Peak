#include "PeakSky.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"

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

	USkyLightComponent* SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->Intensity = 3.2f; // stands in for bounced light, so rooms stay readable under a dark sky
	SkyLight->LightColor = FColor(255, 205, 195); // takes some of the teal back, or every surface has one colour
	SkyLight->bRealTimeCapture = true;

	UExponentialHeightFogComponent* Haze = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Haze"));
	Haze->SetupAttachment(RootComponent);
	Haze->FogDensity = 0.035f;
	Haze->SecondFogData.FogDensity = 0.06f; // dust that still hangs over the street
	Haze->SecondFogData.FogHeightFalloff = 0.25f;
	Haze->SetFogInscatteringColor(FLinearColor(0.006f, 0.032f, 0.03f));
	Haze->FogHeightFalloff = 0.05f;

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
