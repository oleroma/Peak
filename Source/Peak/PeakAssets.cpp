#include "PeakAssets.h"

#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/BodySetup.h"

DEFINE_LOG_CATEGORY_STATIC(LogPeakAssets, Log, All);

namespace PeakAssetsDetail
{
/** Looks once per asset, so that a missing one costs nothing later and is reported once. */
template <typename AssetType>
AssetType* Find(const TCHAR* Prefix, const FString& Id, const FString& Part)
{
	static TMap<FString, AssetType*> Known;
	const FString Name = FString(Prefix) + FPaths::GetCleanFilename(Id) + (Part.IsEmpty() ? FString() : TEXT("_") + Part);
	const FString Package = TEXT("/Game/Peak/Real/") + Id + TEXT("/") + Name;
	if (AssetType* const* Found = Known.Find(Package))
	{
		return *Found;
	}
	AssetType* Asset = FPackageName::DoesPackageExist(Package) ? LoadObject<AssetType>(nullptr, *(Package + TEXT(".") + Name)) : nullptr;
	if (Asset)
	{
		Asset->AddToRoot(); // the map above is not seen by the garbage collector
	}
	else
	{
		UE_LOG(LogPeakAssets, Log, TEXT("No %s, the generated shape is drawn instead"), *Package);
	}
	Known.Add(Package, Asset);
	return Asset;
}
}

UStaticMesh* PeakAssets::Mesh(const FString& Id, const FString& Part)
{
	return PeakAssetsDetail::Find<UStaticMesh>(TEXT("SM_"), Id, Part);
}

bool PeakAssets::HasGun(PeakCore::WeaponId Id)
{
	return GunPart(Id, PeakCore::GunPart::Body) != nullptr;
}

UStaticMesh* PeakAssets::GunPart(PeakCore::WeaponId Id, PeakCore::GunPart Part)
{
	const PeakCore::WeaponRig& Rig = PeakCore::GetWeaponRig(Id);
	const char* Piece = Rig.Pieces[static_cast<int32>(Part)];
	return Rig.Asset && Piece ? Mesh(UTF8_TO_TCHAR(Rig.Asset), UTF8_TO_TCHAR(Piece)) : nullptr;
}

USkeletalMesh* PeakAssets::Person(const FString& Id)
{
	return PeakAssetsDetail::Find<USkeletalMesh>(TEXT("SK_"), Id, FString());
}

UMaterialInterface* PeakAssets::Surface(const FString& Id)
{
	return PeakAssetsDetail::Find<UMaterialInterface>(TEXT("MI_"), Id, FString());
}

UStaticMesh* PeakAssets::Block()
{
	static const TCHAR* const Package = TEXT("/Game/Peak/SM_Block");
	UStaticMesh* Cube = FPackageName::DoesPackageExist(Package) ? LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Peak/SM_Block.SM_Block")) : nullptr;
	if (!Cube)
	{
		UE_LOG(LogPeakAssets, Warning, TEXT("No %s, so Lumen does not see walls and floors. Opening the project in the editor makes it"), Package);
		return nullptr;
	}
	// Everybody stands on it. One that has the wrong size or cannot be stood on is worse than none.
	const UBodySetup* Body = Cube->GetBodySetup();
	if (!Body || Body->AggGeom.GetElementCount() == 0 || !Cube->GetBounds().BoxExtent.Equals(FVector(50.0), 0.5))
	{
		UE_LOG(LogPeakAssets, Warning, TEXT("%s is not a solid cube of 100 cm, so the engine's own is drawn"), Package);
		return nullptr;
	}
	return Cube;
}
