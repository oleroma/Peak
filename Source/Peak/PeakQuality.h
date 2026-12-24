#pragma once

#include "CoreMinimal.h"
#include "Core/Quality.h"
#include "GameFramework/Actor.h"
#include "PeakQuality.generated.h"

class USpotLightComponent;

namespace Peak
{
/** What the present graphics level allows. Low until a level was applied. */
const PeakCore::QualityProfile& Quality();

/** The level this PC's graphics card gets when nobody has chosen. */
PeakCore::QualityLevel AutomaticQuality();
}

/** Applies a graphics level while the game runs, and hands the few real shadows to the lamps nearest to the player. */
UCLASS()
class PEAK_API APeakQuality : public AActor
{
	GENERATED_BODY()

public:
	APeakQuality();
	virtual void Tick(float DeltaSeconds) override;

	/** A PeakCore::QualityLevel, or -1 for the automatic one. The console variable peak.Quality outranks it. */
	void Choose(int32 Level);
	/** 1 is as designed, higher lifts the dark parts. */
	void SetBrightness(float Brightness);

private:
	void Apply();
	void ShareShadows();

	TArray<TWeakObjectPtr<USpotLightComponent>> CityLamps;
	TArray<TWeakObjectPtr<USpotLightComponent>> ShadowedLamps;
	int32 Chosen = -1;
	int32 Applied = -1;
	float Gamma = 1.0f;
	bool bLampsFound = false;
};
