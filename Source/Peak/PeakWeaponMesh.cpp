#include "PeakWeaponMesh.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"

#include "PeakAssets.h"
#include "PeakTypes.h"

using namespace PeakCore;

bool UPeakWeaponMesh::IsInstalled(WeaponId Weapon)
{
	static TOptional<bool> Known[static_cast<int32>(WeaponId::Count)]; // asked every frame
	TOptional<bool>& Answer = Known[static_cast<int32>(Weapon)];
	if (!Answer.IsSet())
	{
		Answer = PeakAssets::Mesh(UTF8_TO_TCHAR(GetWeaponRig(Weapon).Asset)) != nullptr;
	}
	return Answer.GetValue();
}

double UPeakWeaponMesh::SightHeightCm(WeaponId Weapon)
{
	return IsInstalled(Weapon) ? GetWeaponRig(Weapon).SightHeightCm : GetWeapon(Weapon).SightHeightCm;
}

double UPeakWeaponMesh::MuzzleForwardCm(WeaponId Weapon)
{
	return IsInstalled(Weapon) ? GetWeaponRig(Weapon).MuzzleForwardCm : GetWeapon(Weapon).MuzzleForwardCm;
}

UStaticMeshComponent* UPeakWeaponMesh::AddModel()
{
	UStaticMeshComponent* Model = NewObject<UStaticMeshComponent>(GetOwner());
	Model->SetupAttachment(this);
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Model->SetGenerateOverlapEvents(false);
	Model->SetCanEverAffectNavigation(false);
	Model->RegisterComponent();
	return Model;
}

bool UPeakWeaponMesh::Show(WeaponId Weapon, bool bVisibleNow)
{
	const bool bInstalled = IsInstalled(Weapon);
	if (bInstalled && Weapon != Shown)
	{
		if (!Whole)
		{
			Whole = AddModel();
			for (int32 Index = 0; Index < static_cast<int32>(WeaponPiece::Count); ++Index)
			{
				Pieces.Add(AddModel());
			}
			// Too small for its shadow to be seen.
			Pieces[static_cast<int32>(WeaponPiece::Trigger)]->SetCastShadow(false);
		}
		const WeaponRig& Rig = GetWeaponRig(Weapon);
		const FString Asset = UTF8_TO_TCHAR(Rig.Asset);
		Whole->SetStaticMesh(PeakAssets::Mesh(Asset));
		for (int32 Index = 0; Index < Pieces.Num(); ++Index)
		{
			const WeaponPiece Piece = static_cast<WeaponPiece>(Index);
			Pieces[Index]->SetStaticMesh(Rig.Has(Piece) ? PeakAssets::Mesh(Asset, UTF8_TO_TCHAR(NameOf(Piece))) : nullptr);
			Pieces[Index]->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		}
		Shown = Weapon;
	}
	SetVisibility(bInstalled && bVisibleNow, true);
	return bInstalled;
}

void UPeakWeaponMesh::SetPartOffset(WeaponPiece Piece, const FVector& OffsetCm, const FRotator& Turn)
{
	if (Pieces.IsValidIndex(static_cast<int32>(Piece)))
	{
		Pieces[static_cast<int32>(Piece)]->SetRelativeLocationAndRotation(OffsetCm, Turn);
	}
}

void UPeakWeaponMesh::SetPartTravel(WeaponPiece Piece, double Share)
{
	if (Shown != WeaponId::Count)
	{
		SetPartOffset(Piece, Peak::ToUnreal(GetWeaponRig(Shown).OffsetOf(Piece, Share)));
	}
}
