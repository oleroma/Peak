// The models that Core generates, as assets. Only the editor can build what Nanite, Lumen and ray tracing want of a model, so
// init_unreal.py lets it make each one once, and the game finds it by a name that changes with the shape. A shape without its
// asset is built when the game starts, and then Lumen does not see it.
#pragma once

#include "CoreMinimal.h"
#include "Core/PropModels.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "PeakBake.generated.h"

class UMaterialExpression;
class UStaticMesh;
struct FMeshDescription;

namespace PeakModels
{
/** A prop as Core makes it: what is seen from near, what is seen from afar, and the finishes that its material slots take. */
struct FShape
{
	explicit FShape(PeakCore::PropKind Kind);
	bool IsWhole() const { return !Levels[0].Sections.empty() && !Levels[1].Sections.empty(); }

	PeakCore::ShapeMesh Levels[2];
	TArray<int32> Finishes;
};

FName SlotName(int32 Finish);
void Describe(const PeakCore::ShapeMesh& Source, FMeshDescription& Description);
/** How much of the screen a model fills when the simple level takes over: at 9 metres, for cars and other large things later. */
float FarSize(double Radius);
/** Null when nobody has baked this very shape. */
UStaticMesh* FindBaked(PeakCore::PropKind Kind, const FShape& Shape);
}

/** For init_unreal.py. The assets these make are not built yet: the script sets up Nanite, which builds them, and saves them. Null outside the editor. */
UCLASS()
class PEAK_API UPeakBake : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** The cube that walls and floors are made of, solid and 100 cm wide. */
	UFUNCTION(BlueprintCallable, Category = "Peak") static UStaticMesh* MakeBlock();

	UFUNCTION(BlueprintCallable, Category = "Peak") static int32 PropCount();
	/** Where the asset of this prop belongs. */
	UFUNCTION(BlueprintCallable, Category = "Peak") static FString PropPath(int32 Kind);
	/** Nanite draws no glass. */
	UFUNCTION(BlueprintCallable, Category = "Peak") static bool TakesNanite(int32 Kind);
	UFUNCTION(BlueprintCallable, Category = "Peak") static UStaticMesh* MakeProp(int32 Kind);
	/** Joins an output to the strength or the roughness of a material's clear coat. Python has no names for these two inputs. */
	UFUNCTION(BlueprintCallable, Category = "Peak") static bool ConnectCoat(UMaterialExpression* From, const FString& OutputName, bool bRoughness);
};
