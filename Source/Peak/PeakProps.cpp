#include "PeakProps.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Core/PropRig.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescription.h"
#include "PeakAssets.h"
#include "PeakBake.h"
#include "PeakSkyline.h"
#include "PeakTypes.h"
#include "StaticMeshResources.h"

DEFINE_LOG_CATEGORY_STATIC(LogPeakProps, Log, All);

static TAutoConsoleVariable<float> CVarPeakPropSight(TEXT("peak.PropSight"), 1.0f,
	TEXT("How far furniture, cars and trims are drawn, 1 is normal. Read when the city is built."));

namespace PeakPropsDetail
{
/** The way PeakShapes builds guns and people, but with a second level for the distance. Null when any step fails. */
UStaticMesh* BuildModel(UObject* Outer, const PeakModels::FShape& Shape)
{
	if (!Shape.IsWhole())
	{
		return nullptr;
	}
	FMeshDescription Descriptions[2];
	UStaticMesh* Model = NewObject<UStaticMesh>(Outer, NAME_None, RF_Transient);
	for (const int32 Finish : Shape.Finishes)
	{
		const FName Name = PeakModels::SlotName(Finish);
		Model->GetStaticMaterials().Add(FStaticMaterial(nullptr, Name, Name));
	}
	for (int32 Level = 0; Level < 2; ++Level)
	{
		PeakModels::Describe(Shape.Levels[Level], Descriptions[Level]);
	}
	Model->bGenerateMeshDistanceField = false;
	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bFastBuild = true;
	Params.bMarkPackageDirty = false;
	Params.bBuildSimpleCollision = false;
	Params.bCommitMeshDescription = false;
	const TArray<const FMeshDescription*> Levels = {&Descriptions[0], &Descriptions[1]};
	if (!Model->BuildFromMeshDescriptions(Levels, Params))
	{
		return nullptr;
	}
	FStaticMeshRenderData* Data = Model->GetRenderData();
	if (!Data || Data->LODResources.Num() != 2)
	{
		return nullptr;
	}
	for (int32 Level = 0; Level < 2; ++Level)
	{
		const std::vector<PeakCore::ShapeSection>& Sections = Shape.Levels[Level].Sections;
		const int32 SectionCount = static_cast<int32>(Sections.size());
		if (Data->LODResources[Level].Sections.Num() != SectionCount)
		{
			return nullptr;
		}
		for (int32 Index = 0; Index < SectionCount; ++Index)
		{
			// Sections come out in the order of their groups. Outside the editor nothing else ties them to the slots.
			Data->LODResources[Level].Sections[Index].MaterialIndex = Shape.Finishes.IndexOfByKey(Sections[static_cast<size_t>(Index)].Slot);
		}
	}
	Data->ScreenSize[0].Default = 1.0f;
	Data->ScreenSize[1].Default = PeakModels::FarSize(Model->GetBounds().SphereRadius);
	return Model;
}
}

APeakProps::APeakProps()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

UStaticMesh* APeakProps::ModelOf(PeakCore::PropKind Kind)
{
	const int32 Index = static_cast<int32>(Kind);
	if (Finishes[Index].Num() == 0) // tried once, also when it fails
	{
		const PeakModels::FShape Shape(Kind);
		Finishes[Index] = Shape.Finishes;
		UStaticMesh* Baked = PeakModels::FindBaked(Kind, Shape);
		BakedModels += Baked ? 1 : 0;
		Models[Index] = Baked ? Baked : PeakPropsDetail::BuildModel(this, Shape);
		if (!Models[Index])
		{
			Finishes[Index].Init(0, 1);
			UE_LOG(LogPeakProps, Warning, TEXT("Could not build model %d"), Index);
		}
	}
	return Models[Index];
}

UMaterialInstanceDynamic* APeakProps::MaterialOf(const PeakCore::PropLook& Look)
{
	const FString Name(Look.Material);
	const FLinearColor Color(static_cast<float>(Look.Red), static_cast<float>(Look.Green), static_cast<float>(Look.Blue));
	UMaterialInstanceDynamic* Material = Peak::MakeMaterial(this, APeakSkyline::HasMaterial(*Name) ? *Name : Name == TEXT("M_Shade") ? TEXT("M_Glow") : TEXT("M_Surface"), Color);
	if (Material)
	{
		Material->SetScalarParameterValue(TEXT("Roughness"), static_cast<float>(Look.Roughness));
		Material->SetScalarParameterValue(TEXT("Metallic"), static_cast<float>(Look.Metallic));
		Material->SetScalarParameterValue(TEXT("Cube"), 0.0f); // the patterns must not look for the edges of a box here
		if (Name == TEXT("M_Glow") || Name == TEXT("M_Shade"))
		{
			Glowing.Add(Material);
			GlowColors.Add(Color);
		}
	}
	return Material;
}

UMaterialInstanceDynamic* APeakProps::PaintOf(int32 Paint, PeakCore::PropKind Kind, UMaterialInterface* Own)
{
	using namespace PeakCore;
	if (!IsVehicle(Kind) || FCStringAnsi::Strcmp(LookOf(static_cast<PropPaint>(Paint)).Material, "M_Paint") != 0)
	{
		return PaintMaterials[Paint];
	}
	const bool bCar = Kind <= PropKind::CarLights || Kind >= PropKind::SedanDoor;
	const int32 Lacquer = bCar && Paint == static_cast<int32>(PropPaint::White) ? static_cast<int32>(PropPaint::CarCream) : Paint; // white cars shine, white doors do not
	// A model with dust and wear painted for it alone brings an instance of M_Paint with that picture.
	const UMaterial* Base = Own ? Own->GetMaterial() : nullptr;
	UMaterialInterface* Painted = Base && Base->GetName() == TEXT("M_Paint") ? Own : nullptr;
	TObjectPtr<UMaterialInstanceDynamic>& Material = CarPaints.FindOrAdd(FString::Printf(TEXT("%d %s"), Lacquer, *GetNameSafe(Painted)));
	if (!Material)
	{
		const PropLook& Look = LookOf(static_cast<PropPaint>(Lacquer));
		Material = Painted ? UMaterialInstanceDynamic::Create(Painted, this) : MaterialOf(Look);
		if (Material)
		{
			if (Painted)
			{
				Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(static_cast<float>(Look.Red), static_cast<float>(Look.Green), static_cast<float>(Look.Blue)));
				Material->SetScalarParameterValue(TEXT("Roughness"), static_cast<float>(Look.Roughness));
				Material->SetScalarParameterValue(TEXT("Metallic"), static_cast<float>(Look.Metallic));
			}
			Material->SetScalarParameterValue(TEXT("Dirt"), 1.0f);
			Material->SetScalarParameterValue(TEXT("Ash"), 1.0f);
			Material->SetScalarParameterValue(TEXT("Wet"), 0.5f);
		}
	}
	return Material;
}

UMaterialInstanceDynamic* APeakProps::PaneOf(PeakCore::PropKind Kind)
{
	if (!PeakCore::IsVehicle(Kind))
	{
		return FinishMaterials[static_cast<int32>(PeakCore::PropFinish::Glass)];
	}
	if (!CarPane)
	{
		CarPane = MaterialOf(PeakCore::LookOf(PeakCore::PropFinish::Glass));
		if (CarPane)
		{
			CarPane->SetScalarParameterValue(TEXT("Shade"), 0.35f);
		}
	}
	return CarPane;
}

UStaticMesh* APeakProps::MeshOf(int32 Rig)
{
	const PeakCore::PropRig& Line = PeakCore::GetPropRig(Rig);
	return PeakAssets::Mesh(UTF8_TO_TCHAR(Line.Asset), UTF8_TO_TCHAR(Line.Part));
}

int32 APeakProps::RealOf(PeakCore::PropKind Kind, PeakCore::PropPaint Paint)
{
	const int32 Rig = PeakCore::FindPropRig(Kind, Paint);
	return Rig >= 0 && MeshOf(Rig) ? Rig : INDEX_NONE;
}

bool APeakProps::Build(const PeakCore::CityLayout& City)
{
	using namespace PeakCore;
	const double Started = FPlatformTime::Seconds();
	Models.SetNum(static_cast<int32>(PropKind::Count));
	Finishes.SetNum(static_cast<int32>(PropKind::Count));
	for (int32 Index = 0; Index < static_cast<int32>(PropFinish::Count); ++Index)
	{
		FinishMaterials.Add(MaterialOf(LookOf(static_cast<PropFinish>(Index))));
	}
	for (int32 Index = 0; Index < static_cast<int32>(PropPaint::Count); ++Index)
	{
		PaintMaterials.Add(MaterialOf(LookOf(static_cast<PropPaint>(Index))));
	}

	// A model that cannot be built would leave a hole where something solid stands. Then all of the city stays boxes.
	for (const PropPlace& Place : City.Props)
	{
		if (RealOf(Place.Kind, Place.Paint) == INDEX_NONE && !ModelOf(Place.Kind))
		{
			return false;
		}
	}

	TSet<int32> GlassSets;
	for (const Block& B : City.Blocks)
	{
		if (B.Prop >= 0 && B.Material == Surface::Glass)
		{
			GlassSets.Add(B.Prop);
		}
	}
	const FName PaintSlot(TEXT("Paint")), GlassSlot(TEXT("Glass")); // of real cars
	const FName RoomSlot(TEXT("Room")); // the windows of house fronts, with a room behind each
	constexpr int32 PaintCount = static_cast<int32>(PropPaint::Count);
	TMap<int32, int32> BatchOf; // kind, colour or real model, and moment
	TArray<TArray<FTransform>> Places;
	TArray<bool> Changes;
	TArray<PropKind> Kinds;
	TArray<int32> Paints;
	TArray<int32> Reals; // the line of PropRig.h, INDEX_NONE for a generated model
	for (const PropPlace& Place : City.Props)
	{
		const int32 Real = RealOf(Place.Kind, Place.Paint);
		if (Real != INDEX_NONE && GetPropRig(Real).Nothing)
		{
			continue;
		}
		const bool bPainted = Real == INDEX_NONE ? Finishes[static_cast<int32>(Place.Kind)].Contains(static_cast<int32>(PropFinish::Paint)) : MeshOf(Real)->GetMaterialIndex(PaintSlot) != INDEX_NONE;
		const int32 Paint = bPainted ? static_cast<int32>(Place.Paint) : 0;
		const int32 Dress = (Real + 1) * PaintCount + Paint; // INDEX_NONE is -1
		const int32 Key = (static_cast<int32>(Place.Kind) * (PropRigCount + 1) * PaintCount + Dress) * static_cast<int32>(Moment::Count) + static_cast<int32>(Place.When);
		int32& Batch = BatchOf.FindOrAdd(Key, INDEX_NONE);
		if (Batch == INDEX_NONE)
		{
			Batch = Places.AddDefaulted();
			Changes.Add(false);
			Kinds.Add(Place.Kind);
			Paints.Add(Paint);
			Reals.Add(Real);
			Moments.Add(Place.When);
		}
		FTransform Transform = Peak::ToUnreal(Place.At);
		Transform.SetScale3D(Peak::ToUnreal(Place.Scale));
		if (Real != INDEX_NONE)
		{
			const PropRig& Rig = GetPropRig(Real);
			const FRotator Turn(0.0, Rig.HalfTurn ? 180.0 : 0.0, 0.0);
			Transform = FTransform(Turn, Peak::ToUnreal(Rig.Offset), Peak::ToUnreal(Rig.Scale)) * Transform;
		}
		const int32 Instance = Places[Batch].Add(Transform);
		if (Place.Set >= 0 && GlassSets.Contains(Place.Set))
		{
			Changes[Batch] = true;
			Breakables.Add(Place.Set, FBreakable{Batch, Instance});
		}
	}

	const double Reach = FMath::Clamp(CVarPeakPropSight.GetValueOnGameThread(), 0.2f, 4.0f);
	for (int32 Batch = 0; Batch < Places.Num(); ++Batch)
	{
		const PropKind Kind = Kinds[Batch];
		UHierarchicalInstancedStaticMeshComponent* Mesh = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetMobility(Changes[Batch] ? EComponentMobility::Movable : EComponentMobility::Static);
		const bool bReal = Reals[Batch] != INDEX_NONE;
		Mesh->SetStaticMesh(bReal ? MeshOf(Reals[Batch]) : Models[static_cast<int32>(Kind)].Get());
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(PropShadow(Kind));
		// A lit shade has a light in it. If Lumen counted its glow too, the room would be twice as bright.
		const bool bShade = Kind == PropKind::TableLamp || Kind == PropKind::FloorLamp || Kind == PropKind::WallLamp || Kind == PropKind::PendantLamp;
		// And what glows and is as small as a flame makes the bounced light flicker.
		Mesh->SetAffectDynamicIndirectLighting(!bShade && Kind != PropKind::Bulb && Kind != PropKind::Candle);
		const int32 Sight = static_cast<int32>(PropSight(Kind) * Reach);
		Mesh->SetCullDistances(Sight * 9 / 10, Sight);
		const TArray<int32>& Slots = Finishes[static_cast<int32>(Kind)];
		if (bReal)
		{
			// Only the paint and the panes of a car are ours. Panes made for one paint alone are not to be seen through.
			const int32 Painted = Mesh->GetStaticMesh()->GetMaterialIndex(PaintSlot), Pane = Mesh->GetStaticMesh()->GetMaterialIndex(GlassSlot);
			if (Painted != INDEX_NONE)
			{
				Mesh->SetMaterial(Painted, PaintOf(Paints[Batch], Kind, Mesh->GetStaticMesh()->GetMaterial(Painted)));
			}
			if (const int32 Window = Mesh->GetStaticMesh()->GetMaterialIndex(RoomSlot); Window != INDEX_NONE && APeakSkyline::HasMaterial(TEXT("M_Room")))
			{
				RoomPane = RoomPane ? RoomPane.Get() : Peak::MakeMaterial(this, TEXT("M_Room"), FLinearColor::White);
				Mesh->SetMaterial(Window, RoomPane);
			}
			if (Kind == PropKind::CarLights) // only the lenses
			{
				Mesh->SetMaterial(0, FinishMaterials[static_cast<int32>(PropFinish::Glow)]);
			}
			if (Pane != INDEX_NONE && GetPropRig(Reals[Batch]).Only == PropPaint::Count)
			{
				Mesh->SetMaterial(Pane, PaneOf(Kind));
			}
		}
		for (int32 Slot = 0; !bReal && Slot < Slots.Num(); ++Slot) // a real model brings its own materials
		{
			const PropFinish Finish = static_cast<PropFinish>(Slots[Slot]);
			Mesh->SetMaterial(Slot, Finish == PropFinish::Paint ? PaintOf(Paints[Batch], Kind) : Finish == PropFinish::Glass ? PaneOf(Kind) : FinishMaterials[Slots[Slot]].Get());
		}
		Mesh->RegisterComponent();
		Mesh->AddInstances(Places[Batch], false, true, false);
		Batches.Add(Mesh);
		BatchKinds.Add(Kind);
	}
	UE_LOG(LogPeakProps, Display, TEXT("%d models in %d batches, built in %.2f s. %d kinds are generated, %d of them have an asset for Nanite and Lumen"),
		static_cast<int32>(City.Props.size()), Batches.Num(), FPlatformTime::Seconds() - Started, Models.FilterByPredicate([](const TObjectPtr<UStaticMesh>& Model) { return Model != nullptr; }).Num(), BakedModels);
	return true;
}

void APeakProps::SetAfterBlast(bool bAfter)
{
	for (int32 Batch = 0; Batch < Batches.Num(); ++Batch)
	{
		Batches[Batch]->SetVisibility(Moments[Batch] == PeakCore::Moment::Always || (Moments[Batch] == PeakCore::Moment::After) == bAfter);
	}
}

void APeakProps::SetLampShadows(bool bOn)
{
	for (int32 Batch = 0; Batch < Batches.Num(); ++Batch)
	{
		Batches[Batch]->SetCastShadow(PeakCore::PropShadow(BatchKinds[Batch]) || (bOn && PeakCore::PropShadowOfLamps(BatchKinds[Batch])));
	}
}

void APeakProps::SetPower(bool bOn)
{
	for (int32 Index = 0; Index < Glowing.Num(); ++Index)
	{
		Glowing[Index]->SetVectorParameterValue(TEXT("Color"), bOn ? GlowColors[Index] : FLinearColor(0.01f, 0.01f, 0.01f));
	}
	if (RoomPane)
	{
		RoomPane->SetVectorParameterValue(TEXT("Color"), bOn ? FLinearColor::White : FLinearColor::Black);
	}
}

void APeakProps::Break(int32 Set)
{
	TArray<FBreakable> Parts;
	Breakables.MultiFind(Set, Parts);
	for (const FBreakable& Part : Parts)
	{
		// Shrunk instead of removed, so that the numbers of all others stay.
		FTransform Place;
		if (Batches[Part.Batch]->GetInstanceTransform(Part.Instance, Place, true))
		{
			Place.SetScale3D(FVector(1.0e-3));
			Batches[Part.Batch]->UpdateInstanceTransform(Part.Instance, Place, true, true, true);
		}
	}
	Breakables.Remove(Set);
}
