// Finds the real models and materials that Content/Python/peak_assets.py imports. All of them are optional: when one
// is missing, these return null and the caller draws the shape that Core generates.
#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class USkeletalMesh;
class UStaticMesh;

namespace PeakAssets
{
/** The id is the one in Assets/manifest, such as "Weapons/M4A1". A part is one of its named pieces, such as "Magazine". */
UStaticMesh* Mesh(const FString& Id, const FString& Part = FString());
USkeletalMesh* Person(const FString& Id);
UMaterialInterface* Surface(const FString& Id);
}
