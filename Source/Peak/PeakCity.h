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

	/** Before the blast Cedar stands and nothing leans, burns or lies in the street. */
	void SetAfterBlast(bool bAfter);
	/** Every lamp and lit window in the city. */
	void SetPower(bool bOn);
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
		double NextSwitch = 0.0;
		bool bOn = true;
	};

	/** Real light under the ceiling lamps among these instances. Windows and small bulbs only glow. */
	void AddLamps(int32 Mesh, const TArray<FTransform>& Instances, const FLinearColor& Color, bool bCanFail);
	/** Shows what belongs to the present moment, with or without power. */
	void Refresh();
	bool IsPresent(int32 Mesh) const;

	UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> Lamps;
	TArray<int32> LampMeshes; // the mesh each lamp hangs from
	TArray<FFaultyLamp> FaultyLamps;
	bool bAfterBlast = true;
	bool bPower = true;

	UPROPERTY() TObjectPtr<USceneComponent> CedarRoot;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Surfaces; // one per PeakCore::Surface, for each PeakCore::Moment in turn

	TUniquePtr<PeakCore::CityLayout> City;
};
