#pragma once

#include "CoreMinimal.h"
#include "Core/LiftDoors.h"
#include "GameFramework/Actor.h"
#include "PeakLift.generated.h"

class APeakCharacter;
class APeakSound;
class APeakStory;
class UBoxComponent;
class UStaticMeshComponent;

/** The doors of the lift shaft that the player can pull open by hand: hold the button for reloading in front of them. */
UCLASS()
class PEAK_API APeakLift : public AActor
{
	GENERATED_BODY()

public:
	APeakLift();

	void Build(const PeakCore::CityLayout& City);
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FDoor
	{
		PeakCore::CityLayout::LiftDoor Place;
		PeakCore::LiftPull Pull;
		int32 First = 0; // of its two leaves
		bool bMoving = false;
	};

	void Set(const FDoor& Door);

	TArray<FDoor> Doors;
	UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Leaves;
	bool bHinted = false;
};
