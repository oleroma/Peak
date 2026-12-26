#pragma once

#include "CoreMinimal.h"
#include "Core/CityLayout.h"
#include "Core/LowWalls.h"
#include "Core/Lamps.h"
#include "Core/Skyline.h"
#include "GameFramework/Actor.h"
#include "PeakCity.generated.h"

class APeakIndoors;
class APeakLift;
class APeakOutdoor;
class APeakProps;
class APeakSkyline;
class UInstancedStaticMeshComponent;
class ULocalLightComponent;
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
	/** Those that the crew climbs over. */
	const PeakCore::LowWalls& Walls() const { return LowOnes; }

	/** What a trace hit and how thick it is along the direction, in centimetres. False if it is not part of the city. */
	bool Inspect(const FHitResult& Hit, const FVector& Direction, PeakCore::Surface& OutSurface, double& OutThicknessCm) const;

	/** Before the blast Cedar stands and nothing leans, burns or lies in the street. */
	void SetAfterBlast(bool bAfter);
	/** Every lamp and lit window in the city. */
	void SetPower(bool bOn);
	bool HasPower() const { return bPower; }
	/** Lamps with real sizes and units that all throw shadows, or the spot lights of the lower levels, which end at the floor by themselves. With real ones the night may shine in through the windows. */
	void SetRealLamps(bool bReal, bool bWindows);
	/** Without Nanite the models of streets and rooms are set up in parts, so that hidden ones can be skipped. */
	void SetNanite(bool bOn);
	/** Tips the standing Cedar over its north-western corner. */
	void SetCedarTilt(double Degrees);

	/** Breaks a window pane. */
	void Shatter(const FHitResult& Hit);

private:
	/** A lamp has a spot light for the lower levels and one of real size for the higher ones. Only one of the two shines. */
	struct FLamp
	{
		PeakCore::Moment When = PeakCore::Moment::Always;
		float Brightness = 0.0f;  // of the spot light when nothing is wrong
		PeakCore::LampLight Real;
		FTransform Place;         // of the one of real size, which shines along x and is longest along z
		float Fault = 1.0f;       // what a damaged supply leaves of it, 0 when it is out
		float Sag = 1.0f;         // what a shaking building leaves of it. Of a window: how much brighter the sky is than in the deep night
		bool bWindow = false;     // the night outside, which needs no power
		bool bInside = false;     // hangs in a tower, not in the street
		bool bAwake = true;       // could be seen from where the player is
		double Back = 0.0;        // how far outside of its window that light hangs
	};

	/** A lamp whose supply was damaged. Light and tube go dark together. */
	struct FFaultyLamp
	{
		int32 Mesh = 0;  // in Surfaces
		int32 Index = 0; // of the instance
		int32 Lamp = 0;  // in Lamps
		FTransform Tube;
		PeakCore::LampFault Fault = PeakCore::LampFault::None;
		double Seed = 0.0;
	};

	/** Light under the ceiling lamps among these instances. Windows and small bulbs only glow. */
	void AddLamps(int32 Mesh, const TArray<FTransform>& Instances, bool bCanFail);
	/** Lamps on tables, on stands and on cords. On the lower levels only their shades glow. */
	void AddShadeLamps();
	/** The night outside every window and every hole in an outer wall, for the levels with real lamps. */
	void AddWindowLights();
	ULocalLightComponent* MakeRealLight(const FLamp& Lamp);
	ULocalLightComponent* MakeSimpleLight(const FLamp& Lamp, const PeakCore::SimpleLamp& Simple);
	/** Switches and sets both lights of a lamp. Costs nothing when nothing changed. */
	void ShowLamp(int32 Index);
	bool IsPresent(PeakCore::Moment When) const;
	/** The blue hour and whatever blows up on the horizon shine in through the windows. */
	void LightWindows(double Now, const FVector& Eye);
	/** Lamps on storeys nobody can see from here cost as much as those in the room, so they go out. */
	void WakeLamps(const FVector& Eye);
	/** How much of the power there is, 0 to 1, while the building shakes. */
	void DimLamps(float Power, const FVector& Eye);
	/** Gives the tubes, windows and screens the light that ShownPower and bPower leave them. */
	void ShowPower();
	/** Shows what belongs to the present moment, with or without power. */
	void Refresh();
	bool IsPresent(int32 Mesh) const;

	TArray<FLamp> Lamps;
	UPROPERTY() TArray<TObjectPtr<ULocalLightComponent>> SpotLights; // one per lamp, null for windows
	UPROPERTY() TArray<TObjectPtr<ULocalLightComponent>> RealLights; // one per lamp, none at all until a level wants them
	bool bRealLamps = false;
	bool bWindowLight = false;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> LitLooks; // of tubes, windows and screens
	TArray<FLinearColor> LitColors;
	TSet<int32> Dimmed;
	int32 FirstWindow = 0; // in Lamps, where they come last
	double ShownFlash = 0.0;
	float ShownDusk = 1.0f;
	FVector ShownFrom = FVector(1.0e9); // the place of the eye that the windows were last lit for
	FVector WokenFrom = FVector(1.0e9); // the place of the eye that lamps were last woken for
	float ShownPower = 1.0f;
	TArray<FFaultyLamp> FaultyLamps;
	bool bAfterBlast = true;
	bool bPower = true;

	UPROPERTY() TObjectPtr<USceneComponent> CedarRoot;
	UPROPERTY() TObjectPtr<APeakProps> Props;
	UPROPERTY() TObjectPtr<APeakOutdoor> Outdoor; // fronts, vehicles and rubble by the names of their models
	UPROPERTY() TObjectPtr<APeakOutdoor> Decor;   // what stands and lies in the rooms
	UPROPERTY() TObjectPtr<APeakIndoors> Indoors; // paint, paper and floors, and what use and fire left on them
	UPROPERTY() TObjectPtr<APeakLift> Lift;       // the doors of its shaft that open
	UPROPERTY() TObjectPtr<APeakSkyline> Horizon; // the rest of the city

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Surfaces; // one per PeakCore::Surface, for each PeakCore::Moment in turn, then again for the other finish, for lamps, for what is drawn as a model and for rods

	TUniquePtr<PeakCore::CityLayout> City;
	PeakCore::LowWalls LowOnes;
};
