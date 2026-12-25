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

/** Moonlit night with teal haze and camera settings. Cheap enough for integrated graphics on the Low level. */
UCLASS()
class PEAK_API APeakSky : public AActor
{
	GENERATED_BODY()

public:
	APeakSky();

	/** Something flashes on the horizon, 0 to 1. The haze and, faintly, the rooms answer. */
	void SetFlash(double Strength);

	void SetQuality(const PeakCore::QualityProfile& Profile, const PeakCore::LensLook& Eye);
	/** The gamma of the picture. It lifts the dark parts and leaves black and white alone. */
	void SetBrightness(float Brightness);

private:
	void ShowFlash();

	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Haze;
	UPROPERTY() TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY() TObjectPtr<UPostProcessComponent> Lens;
	double ShownFlash = 0.0;
	float Ambient = 4.6f; // stands in for bounced light, so rooms stay readable under a dark sky
};
