// Finds the real models and materials that Content/Python/peak_assets.py imports. All of them are optional: when one
// is missing, these return null and the caller draws the shape that Core generates.
#pragma once

#include "CoreMinimal.h"

#include "Core/WeaponRig.h"

class UMaterialInterface;
class USkeletalMesh;
class UStaticMesh;

namespace PeakAssets
{
/** The id is the one in Assets/manifest, such as "Weapons/M4A1". A part is one of its named pieces, such as "Magazine". */
UStaticMesh* Mesh(const FString& Id, const FString& Part = FString());
/** Whether this gun is drawn with its real model. Then every part comes from GunPart, except those PeakCore::KeepsGenerated names. */
bool HasGun(PeakCore::WeaponId Id);
/** Null for a part that is one with the body of the real model. */
UStaticMesh* GunPart(PeakCore::WeaponId Id, PeakCore::GunPart Part);
USkeletalMesh* Person(const FString& Id);
UMaterialInterface* Surface(const FString& Id);
/** The cube of the city with Nanite, distance field and cards for Lumen, which init_unreal.py makes. Null without it, then the engine's own does. */
UStaticMesh* Block();
}
