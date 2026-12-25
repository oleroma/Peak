#pragma once

#include "CoreMinimal.h"
#include "Core/Skyline.h"
#include "GameFramework/Actor.h"
#include "PeakSkyline.generated.h"

class APeakSky;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class USpotLightComponent;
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
	/** From deep night, 0, to the blue hour, 1. */
	void SetHour(double Hour);
	double GetHour() const { return ShownHour; }

	/** False until init_unreal.py has made this material. */
	static bool HasMaterial(const TCHAR* Name);

private:
	/** An upright card that faces the arena. */
	UStaticMeshComponent* AddCard(const FVector& Foot, double Width, double Height, UMaterialInstanceDynamic* Material);
	/** Boxes with their numbers for M_City, eight for each. */
	void AddBoxes(UInstancedStaticMeshComponent* Mesh, const TArray<const PeakCore::SkyBlock*>& Boxes, UMaterialInterface* Material);
	void AddDome(const PeakCore::Skyline& Plan);
	void AddCars(const PeakCore::CityLayout& Layout);
	/** Headlights that really light the street, as many as the graphics level allows. */
	void ShareBeams();
	void Refresh();
	void ShowFlash(const PeakCore::FlashState& Now);

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Districts; // one per PeakCore::District
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> CarLights; // one per PeakCore::CarLight
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Roads;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Ground; // what lies beyond the last of them
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CityLook;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Columns; // smoke, one per fire
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> ColumnLooks;
	UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> Beams;   // headlights in the streets people walk in, the most important first
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Dome; // the night sky with the smoke of the whole city, and what the sky light sees
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> DomeLook;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> FlashCard;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FlashLook;
	UPROPERTY() TObjectPtr<UStaticMesh> CardMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> BallMesh;
	UPROPERTY() TObjectPtr<APeakSky> Sky;

	TArray<FVector> FlashSites;
	TArray<FVector> ColumnFeet;
	double ShownFlash = 0.0;
	double ShownHour = 0.0;
	int32 ShownBeams = INDEX_NONE;
	bool bShadowedBeams = false;
	bool bAfterBlast = true;
	bool bPower = true;
	bool bShown = true;
	bool bSmoke = true;
	bool bRooms = true;
};
