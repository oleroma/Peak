#pragma once

#include "CoreMinimal.h"
#include "Core/Placed.h"
#include "GameFramework/Actor.h"
#include "PeakOutdoor.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;

/** Things by the names of their models in Assets/manifest: house fronts, vehicles and rubble in the streets, and what stands and lies in the rooms. Only looked at. */
UCLASS()
class PEAK_API APeakOutdoor : public AActor
{
	GENERATED_BODY()

public:
	APeakOutdoor();

	/** One instanced component for each model. A model that is not imported leaves a gap and a line in the log. What names them there. */
	void Build(const PeakCore::PlacedList& Things, const TCHAR* What);

	/** Lamps, screens and signs go dark with the lamps of the city. Candles burn on. */
	void SetPower(bool bOn);

private:
	/** The game's own material for a slot of this name, null when the model brings its own. */
	UMaterialInterface* MaterialFor(FName Slot, bool bVehicle);

	UPROPERTY() TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Batches; // one per model
	UPROPERTY() TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> Shared;              // by the name of the slot
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Lit;                      // what glows on mains power
	TArray<FLinearColor> LitColors;
};
