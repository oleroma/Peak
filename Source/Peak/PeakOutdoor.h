#pragma once

#include "CoreMinimal.h"
#include "Core/CityLayout.h"
#include "GameFramework/Actor.h"
#include "PeakOutdoor.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;

/** House fronts, roofs, vehicles, rubble and whatever else stands in the streets, by the names of their models in Assets/manifest. Only looked at. */
UCLASS()
class PEAK_API APeakOutdoor : public AActor
{
	GENERATED_BODY()

public:
	APeakOutdoor();

	/** One instanced component for each model. A model that is not imported leaves a gap and a line in the log. */
	void Build(const PeakCore::CityLayout& City);

private:
	/** The game's own material for a slot of this name, null when the model brings its own. */
	UMaterialInterface* MaterialFor(FName Slot, bool bVehicle);

	UPROPERTY() TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Batches; // one per model
	UPROPERTY() TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> Shared;              // by the name of the slot
};
