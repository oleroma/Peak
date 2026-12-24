#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PeakSky.generated.h"

class UExponentialHeightFogComponent;
class USkyLightComponent;

/** Moonlit night with teal haze and camera settings. Kept cheap enough for integrated graphics. */
UCLASS()
class PEAK_API APeakSky : public AActor
{
	GENERATED_BODY()

public:
	APeakSky();

	/** Something flashes on the horizon, 0 to 1. The haze and, faintly, the rooms answer. */
	void SetFlash(double Strength);

private:
	UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Haze;
	UPROPERTY() TObjectPtr<USkyLightComponent> SkyLight;
	double ShownFlash = 0.0;
};
