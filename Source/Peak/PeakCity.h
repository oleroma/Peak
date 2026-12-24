#pragma once

#include "CoreMinimal.h"
#include "Core/CityLayout.h"
#include "GameFramework/Actor.h"
#include "PeakCity.generated.h"

class UInstancedStaticMeshComponent;
struct FHitResult;

/** The three towers, drawn and collided as instanced boxes from PeakCore::CityLayout. */
UCLASS()
class PEAK_API APeakCity : public AActor
{
	GENERATED_BODY()

public:
	APeakCity();

	void Build();

	const PeakCore::CityLayout& Layout() const { return *City; }

	/** What a trace hit and how thick it is along the direction, in centimetres. False if it is not part of the city. */
	bool Inspect(const FHitResult& Hit, const FVector& Direction, PeakCore::Surface& OutSurface, double& OutThicknessCm) const;

	/** Breaks a window pane. */
	void Shatter(const FHitResult& Hit);

private:
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Surfaces; // one per PeakCore::Surface

	TUniquePtr<PeakCore::CityLayout> City;
};
