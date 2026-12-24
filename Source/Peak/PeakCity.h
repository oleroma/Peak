#pragma once

#include "CoreMinimal.h"
#include "Core/CityLayout.h"
#include "GameFramework/Actor.h"
#include "PeakCity.generated.h"

class UInstancedStaticMeshComponent;
class USpotLightComponent;
struct FHitResult;

/** The three towers, drawn and collided as instanced boxes from PeakCore::CityLayout. */
UCLASS()
class PEAK_API APeakCity : public AActor
{
	GENERATED_BODY()

public:
	APeakCity();

	virtual void Tick(float DeltaSeconds) override;

	void Build();

	const PeakCore::CityLayout& Layout() const { return *City; }

	/** What a trace hit and how thick it is along the direction, in centimetres. False if it is not part of the city. */
	bool Inspect(const FHitResult& Hit, const FVector& Direction, PeakCore::Surface& OutSurface, double& OutThicknessCm) const;

	/** Breaks a window pane. */
	void Shatter(const FHitResult& Hit);

private:
	/** A lamp whose supply was damaged. Light and tube go dark together. */
	struct FFaultyLamp
	{
		int32 Index = 0; // of the instance
		TObjectPtr<USpotLightComponent> Light; // kept alive by Lamps
		FTransform Tube;
		double NextSwitch = 0.0;
		bool bOn = true;
	};

	/** Real light under the ceiling lamps among these instances. Windows and small bulbs only glow. */
	void AddLamps(const TArray<FTransform>& Instances, const FLinearColor& Color, bool bCanFail);

	UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> Lamps;
	TArray<FFaultyLamp> FaultyLamps;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Surfaces; // one per PeakCore::Surface

	TUniquePtr<PeakCore::CityLayout> City;
};
