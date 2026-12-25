#pragma once

#include "CoreMinimal.h"
#include "Core/CityLayout.h"
#include "Core/Soil.h"
#include "GameFramework/Actor.h"
#include "PeakIndoors.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

/** What covers the rooms that PeakCore::RoomKit furnishes: paint, paper and boards, and the soot, cracks and stains on them. Only looked at. */
UCLASS()
class PEAK_API APeakIndoors : public AActor
{
	GENERATED_BODY()

public:
	APeakIndoors();

	/** One instanced component for each finish and each mark. What is not imported shows the plain wall below it. */
	void Build(const PeakCore::CityLayout& City, const PeakCore::Soil& Dirt);

private:
	/** Shows this mesh at all these places, with so many numbers for each. */
	UInstancedStaticMeshComponent* Show(UStaticMesh* Mesh, UMaterialInterface* Material, const TArray<FTransform>& Places, const TArray<float>& Numbers);

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Covers;
};
