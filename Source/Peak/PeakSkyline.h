#pragma once

#include "CoreMinimal.h"
#include "Core/Skyline.h"
#include "GameFramework/Actor.h"
#include "PeakSkyline.generated.h"

class APeakSky;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;

/** The city behind the arena, its fires and its traffic. The materials do the moving, so a frame costs the processor nothing. */
UCLASS()
class PEAK_API APeakSkyline : public AActor
{
	GENERATED_BODY()

public:
	APeakSkyline();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void Build(const PeakCore::CityLayout& Layout);
	/** Before the blast every district has light and nothing burns. */
	void SetAfterBlast(bool bAfter);
	void SetPower(bool bOn);

	/** False until init_unreal.py has made this material. */
	static bool HasMaterial(const TCHAR* Name);

private:
	/** An upright card that faces the arena. */
	UStaticMeshComponent* AddCard(const FVector& Foot, double Width, double Height, UMaterialInstanceDynamic* Material);
	void AddCars(const PeakCore::CityLayout& Layout);
	void Refresh();
	void ShowFlash(const PeakCore::FlashState& Now);

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Districts; // one per PeakCore::District
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> CarLights; // one per PeakCore::CarLight
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Ground;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> DistrictLooks;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Columns; // smoke, one per fire
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> ColumnLooks;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Glows;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Beams;        // headlights near the towers
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Pall; // the smoke of the whole city, above everything
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> PallLook;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> FlashCard;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FlashLook;
	UPROPERTY() TObjectPtr<UStaticMesh> CardMesh;
	UPROPERTY() TObjectPtr<APeakSky> Sky;

	TArray<FVector> FlashSites;
	TArray<FVector> ColumnFeet;
	double ShownFlash = 0.0;
	bool bAfterBlast = true;
	bool bPower = true;
	bool bShown = true;
	bool bSmoke = true;
};
