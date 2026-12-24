#include "PeakSky.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"

APeakSky::APeakSky()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	UDirectionalLightComponent* Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-24.0, 52.0, 0.0)); // low enough to reach deep into the floors
	Sun->Intensity = 9.0f;
	Sun->SetAtmosphereSunLight(true);
	Sun->DynamicShadowDistanceMovableLight = 9000.0f;

	USkyAtmosphereComponent* Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(RootComponent);

	USkyLightComponent* SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->Intensity = 1.4f; // stands in for bounced light
	SkyLight->bRealTimeCapture = true;

	UExponentialHeightFogComponent* Haze = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Haze"));
	Haze->SetupAttachment(RootComponent);
	Haze->FogDensity = 0.012f;
	Haze->FogHeightFalloff = 0.05f;

	UPostProcessComponent* Camera = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->bUnbound = true;
	Camera->Settings.bOverride_MotionBlurAmount = true;
	Camera->Settings.MotionBlurAmount = 0.0f;
	Camera->Settings.bOverride_FilmGrainIntensity = true;
	Camera->Settings.FilmGrainIntensity = 0.15f;
	Camera->Settings.bOverride_AutoExposureSpeedUp = true;
	Camera->Settings.AutoExposureSpeedUp = 4.0f;
}
