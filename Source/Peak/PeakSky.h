#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PeakSky.generated.h"

/** Late sun, atmosphere, dust haze and camera settings. Kept cheap enough for integrated graphics. */
UCLASS()
class PEAK_API APeakSky : public AActor
{
	GENERATED_BODY()

public:
	APeakSky();
};
