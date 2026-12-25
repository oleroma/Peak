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
	/** Boxes with their numbers for M_City, eight for each. */
	void AddBoxes(UInstancedStaticMeshComponent* Mesh, const TArray<const PeakCore::SkyBlock*>& Boxes, UMaterialInterface* Material);
	void AddDome(const PeakCore::Skyline& Plan);
	void AddOldSky(const PeakCore::Skyline& Plan);
	void AddCars(const PeakCore::CityLayout& Layout);
	void Refresh();
	void ShowFlash(const PeakCore::FlashState& Now);

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Districts; // one per PeakCore::District
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> CarLights; // one per PeakCore::CarLight
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Roads;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Ground; // what lies beyond the last of them
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CityLook;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Columns; // smoke, one per fire
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> ColumnLooks;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Beams;        // headlights near the towers
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Dome; // the night sky with the smoke of the whole city, and what the sky light sees
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> DomeLook;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Pall; // only the smoke, on a flat sheet, as long as M_NightSky is missing
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> PallLook;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> FlashCard;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FlashLook;
	UPROPERTY() TObjectPtr<UStaticMesh> CardMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> BallMesh;
	UPROPERTY() TObjectPtr<APeakSky> Sky;

	TArray<FVector> FlashSites;
	TArray<FVector> ColumnFeet;
	double ShownFlash = 0.0;
	bool bAfterBlast = true;
	bool bPower = true;
	bool bShown = true;
	bool bSmoke = true;
	bool bRooms = true;
};
