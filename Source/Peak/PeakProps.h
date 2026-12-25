#pragma once

#include "CoreMinimal.h"
#include "Core/CityLayout.h"
#include "GameFramework/Actor.h"
#include "PeakProps.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;

/** Furniture, cars, rubble and trims. They are only looked at: APeakCity keeps the boxes that stop people and bullets. */
UCLASS()
class PEAK_API APeakProps : public AActor
{
	GENERATED_BODY()

public:
	APeakProps();

	/** One instanced component for each model in each colour. False when no model could be built, then boxes are drawn instead. */
	bool Build(const PeakCore::CityLayout& City);

	void SetAfterBlast(bool bAfter);
	/** Lamp shades and candles go dark with everything else. */
	void SetPower(bool bOn);
	/** With lamps that all throw shadows, furniture throws them too. Otherwise only what stands in the moonlight. */
	void SetLampShadows(bool bOn);
	/** Takes the models of one set away: a bottle, or the windows of a car. */
	void Break(int32 Set);

private:
	struct FBreakable
	{
		int32 Batch = 0;    // in Batches
		int32 Instance = 0; // in that batch
	};

	/** The real model of a line of Core/PropRig.h, null when it is not imported. */
	static UStaticMesh* MeshOf(int32 Rig);
	/** The line of Core/PropRig.h whose real model is there to be drawn, INDEX_NONE when the generated one is needed. */
	static int32 RealOf(PeakCore::PropKind Kind, PeakCore::PropPaint Paint);
	UStaticMesh* ModelOf(PeakCore::PropKind Kind);
	UMaterialInstanceDynamic* MaterialOf(const PeakCore::PropLook& Look);
	/** The paint of a placement. On a car it is lacquer that stands in the street, with dirt and ash on it. */
	UMaterialInstanceDynamic* PaintOf(int32 Paint, PeakCore::PropKind Kind, UMaterialInterface* Own = nullptr);
	/** Window glass, thicker and darker in a car. */
	UMaterialInstanceDynamic* PaneOf(PeakCore::PropKind Kind);

	UPROPERTY() TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Batches;
	TArray<PeakCore::Moment> Moments;    // of each batch
	TArray<PeakCore::PropKind> BatchKinds; // the same

	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Models; // one per PeakCore::PropKind, null when the engine could not build it
	TArray<TArray<int32>> Finishes;                     // which finish each material slot of a model takes
	int32 BakedModels = 0;                              // how many of them came from assets

	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> FinishMaterials;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> PaintMaterials;
	UPROPERTY() TMap<FString, TObjectPtr<UMaterialInstanceDynamic>> CarPaints; // by paint and by the picture that a model brings for it
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CarPane;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RoomPane;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Glowing;
	TArray<FLinearColor> GlowColors;

	TMultiMap<int32, FBreakable> Breakables; // by set
};
