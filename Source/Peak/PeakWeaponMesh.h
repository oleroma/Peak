// A gun drawn with its real model, its magazine, bolt, slide, pump and trigger as separate components that can move.
#pragma once

#include "Components/SceneComponent.h"
#include "CoreMinimal.h"

#include "Core/WeaponRig.h"

#include "PeakWeaponMesh.generated.h"

class UStaticMeshComponent;

UCLASS()
class UPeakWeaponMesh : public USceneComponent
{
	GENERATED_BODY()

public:
	/** Draws this gun, or nothing when hidden. False when its model is not installed, then the caller draws its own. */
	bool Show(PeakCore::WeaponId Weapon, bool bVisibleNow);

	/** Moves a piece away from where it is with the gun at rest, in the gun's frame, cm. Does nothing for a piece the gun lacks. */
	void SetPartOffset(PeakCore::WeaponPiece Piece, const FVector& OffsetCm, const FRotator& Turn = FRotator::ZeroRotator);
	/** The same along the piece's own way: 0 closed or seated, 1 fully open or out. */
	void SetPartTravel(PeakCore::WeaponPiece Piece, double Share);

	/** Of the model that is drawn: the real one's when it is installed, else the figures of WeaponSpec. */
	static double SightHeightCm(PeakCore::WeaponId Weapon);
	static double MuzzleForwardCm(PeakCore::WeaponId Weapon);

private:
	static bool IsInstalled(PeakCore::WeaponId Weapon);
	UStaticMeshComponent* AddModel();

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Whole;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pieces; // in the order of PeakCore::WeaponPiece
	PeakCore::WeaponId Shown = PeakCore::WeaponId::Count;
};
