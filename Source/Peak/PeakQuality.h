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

/** Which of the big features really run at present. With RealLamps every lamp and fire takes its light from Core/Lamps.h and throws shadows. */
const PeakCore::Features& Features();

/** The level this PC's graphics card gets when nobody has chosen. */
PeakCore::QualityLevel AutomaticQuality();
}

/** Applies a graphics level while the game runs. Where only a few lamps can throw shadows, it hands them to those nearest to the player. */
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
	PeakCore::Features AppliedFeatures;
	bool bAskedForRays = false;
	float Gamma = 1.0f;
	bool bLampsFound = false;
};
