#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PeakSky.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;
class USkyLightComponent;

namespace PeakCore
{
struct LensLook;
struct QualityProfile;
}

/** The moon, the haze, the light of the sky and the camera settings. What the sky looks like is the dome of APeakSkyline. Cheap enough for
 *  integrated graphics on the Low level. */
UCLASS()
class PEAK_API APeakSky : public AActor
{
	GENERATED_BODY()

public:
	APeakSky();

	/** Something flashes on the horizon, 0 to 1. The haze and, faintly, the rooms answer. */
	void SetFlash(double Strength);

	/** From deep night, 0, to the blue hour, 1. Core/Hour.h has the numbers. */
	void SetHour(double Hour);

	void SetQuality(const PeakCore::QualityProfile& Profile, const PeakCore::LensLook& Eye);
	/** Under the open sky the eye adapts less far to the dark than in a room. */
	void SetOutdoors(bool bOutdoors);
	/** The gamma of the picture. It lifts the dark parts and leaves black and white alone. */
	void SetBrightness(float Brightness);

	/** The colour of the haze at an hour while something flashes. The dome and the smoke have to know it, because the haze lies in front of them. */
	static FLinearColor FogColor(double Hour, double Flash = 0.0);

private:
	/** Gives the haze, the sky light and the moon what the hour, the level and a flash make of them. */
	void ShowLight();

	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Haze;
	UPROPERTY() TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY() TObjectPtr<UPostProcessComponent> Lens;
	double ShownFlash = 0.0;
	double ShownHour = 0.0;
	float Ambient = 4.6f; // stands in for bounced light, so rooms stay readable under a dark sky
	float MoonLux = 1.32f;
	float DarkestInside = 0.0f, DarkestOutdoors = 0.0f; // EV
	bool bOpenSky = false;
};
