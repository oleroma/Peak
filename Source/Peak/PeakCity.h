#pragma once

#include "CoreMinimal.h"
#include "Core/CityLayout.h"
#include "Core/Skyline.h"
#include "GameFramework/Actor.h"
#include "PeakCity.generated.h"

class APeakOutdoor;
class APeakProps;
class APeakSkyline;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class USpotLightComponent;
struct FHitResult;

/** The three towers, collided as instanced boxes from PeakCore::CityLayout. Walls and floors are drawn as these boxes, the rest by APeakProps. */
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

	/** Before the blast Cedar stands and nothing leans, burns or lies in the street. */
	void SetAfterBlast(bool bAfter);
	/** Every lamp and lit window in the city. */
	void SetPower(bool bOn);
	bool HasPower() const { return bPower; }
	/** Tips the standing Cedar over its eastern edge. */
	void SetCedarTilt(double Degrees);

	/** Breaks a window pane. */
	void Shatter(const FHitResult& Hit);

private:
	/** A lamp whose supply was damaged. Light and tube go dark together. */
	struct FFaultyLamp
	{
		int32 Mesh = 0;  // in Surfaces
		int32 Index = 0; // of the instance
		int32 Lamp = 0;  // in Lamps
		FTransform Tube;
		PeakCore::LampFault Fault = PeakCore::LampFault::None;
		double Seed = 0.0;
		float Brightness = 0.0f; // of the light when nothing is wrong
		float Level = 1.0f; // of the light, 0 when it is out
	};

	/** Real light under the ceiling lamps among these instances. Windows and small bulbs only glow. */
	void AddLamps(int32 Mesh, const TArray<FTransform>& Instances, bool bCanFail);
	/** How much of the power there is, 0 to 1, while the building shakes. */
	void DimLamps(float Power, const FVector& Eye);
	/** Shows what belongs to the present moment, with or without power. */
	void Refresh();
	bool IsPresent(int32 Mesh) const;

	UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> Lamps;
	TArray<int32> LampMeshes; // the mesh each lamp hangs from
	TArray<float> LampBrightness;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> LitLooks; // of tubes, windows and screens
	TArray<FLinearColor> LitColors;
	TSet<int32> Dimmed;
	float ShownPower = 1.0f;
	TArray<FFaultyLamp> FaultyLamps;
	bool bAfterBlast = true;
	bool bPower = true;

	UPROPERTY() TObjectPtr<USceneComponent> CedarRoot;
	UPROPERTY() TObjectPtr<APeakProps> Props;
	UPROPERTY() TObjectPtr<APeakOutdoor> Outdoor; // fronts, vehicles and rubble by the names of their models
	UPROPERTY() TObjectPtr<APeakSkyline> Horizon; // the rest of the city

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Surfaces; // one per PeakCore::Surface, for each PeakCore::Moment in turn, then again for the other finish, for what is drawn as a model and for rods

	TUniquePtr<PeakCore::CityLayout> City;
};
