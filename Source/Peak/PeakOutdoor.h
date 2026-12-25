#pragma once

#include "CoreMinimal.h"
#include "Core/Placed.h"
#include "GameFramework/Actor.h"
#include "PeakOutdoor.generated.h"

class UInstancedStaticMeshComponent;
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

	/** A model that is not imported leaves a gap and a line in the log. What names them there. The list has to live as long as this. */
	void Build(const PeakCore::PlacedList& InThings, const TCHAR* InWhat);

	/** Without Nanite the models of the city are cut into parts, so that those behind houses can be skipped. Sets them up anew when that changes, which takes a moment. */
	void SetNanite(bool bOn);

	/** Lamps, screens and signs go dark with the lamps of the city. Candles burn on. */
	void SetPower(bool bOn);

private:
	/** One instanced component for each model, or for each model in each part of the city. */
	void Place(bool bWithNanite);

	/** The game's own material for a slot of this name, null when the model brings its own. */
	UMaterialInterface* MaterialFor(FName Slot, bool bVehicle);

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Batches;             // one per model and part of the city
	UPROPERTY() TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> Shared;              // by the name of the slot
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Lit;                      // what glows on mains power
	TArray<FLinearColor> LitColors;
	const PeakCore::PlacedList* Things = nullptr;
	FString What;
	bool bNanite = false, bPower = true;
};
