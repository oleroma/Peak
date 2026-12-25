#include "PeakOutdoor.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Core/Vehicles.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PeakAssets.h"
#include "PeakQuality.h"
#include "PeakSkyline.h"
#include "PeakTypes.h"

DEFINE_LOG_CATEGORY_STATIC(LogPeakOutdoor, Log, All);

static TAutoConsoleVariable<float> CVarPeakCityCells(TEXT("peak.CityCells"), 1.0f,
	TEXT("Without Nanite: how large the parts are into which the models of the city are cut, times the usual size. 0: one part for each model. Counts from the next change of the graphics level on."));

namespace PeakOutdoorLook
{
/** Sight and shadow by size: a thing goes when it would be about four pixels wide in full HD. */
constexpr double SightPerRadius = 480.0, NearestSight = 1500.0;
constexpr double SmallestShadow = 8.0;
/** Without Nanite the city is cut into cubes, cm, with one component for each model in each cube. Only a whole component can be
 *  skipped when a house hides it. Models with many triangles get small cubes, the others large ones, or there would be too many
 *  components. Nanite looks at every place by itself, and each component costs time on the processor, so there it is one for each model.
 *  Tools/preview/city/load.py counts what that saves and has the same numbers. */
constexpr double HeavyCell = 1000.0, LightCell = 3500.0;
constexpr int32 HeavyTriangles = 2000;
constexpr int32 PlaceNumbers = 4; // tint and chance, what the materials read for each place

/** The panes of a car, a bus or a lorry, not those of a shelter. */
bool IsVehicleGlass(const FName& Model)
{
	using namespace PeakCore::Vehicles;
	for (const PeakCore::VehicleSpec* Vehicle : {&CarSaloon, &CarTaxi, &CarPolice, &CarHatchback, &CarEstate, &CarSuv, &CarPickup,
		&BoxLorry, &DeliveryVan, &CityBus, &WreckTaxiSide, &WreckBonnetUp})
	{
		if (Model == FName(UTF8_TO_TCHAR(Vehicle->Windows)))
		{
			return true;
		}
	}
	return false;
}
}

namespace PeakOutdoorLook
{
/**
 * Whether anybody would miss the shadow of a model on the levels without Nanite. There one map with texels of about 12 cm holds
 * all shadows of the moon, and everything in it is drawn from its triangles once more, whether it can be seen or not.
 */
bool IsShadowMissed(const FString& Model, const FBoxSphereBounds& Bounds)
{
	constexpr double Smallest = 60.0, Flattest = 11.0; // radius and half of the height, cm
	if (Bounds.SphereRadius < Smallest || Bounds.BoxExtent.Z < Flattest || Model.EndsWith(TEXT(":Lamps")) || Model.EndsWith(TEXT(":Windows")))
	{
		return false;
	}
	// Rods too thin for the map, windows in walls and rims of floors that throw shadows themselves, and what stands on roofs above everybody's head.
	static const TCHAR* const Unmissed[] = {TEXT("FrontRoof"), TEXT("FrontParapet"), TEXT("FrontSideWallWindows"), TEXT("FrontSash"), TEXT("TornEdge"),
		TEXT("TornCables"), TEXT("TornBars"), TEXT("TornCeiling"), TEXT("CedarFrameCrack"), TEXT("RubbleBars")};
	for (const TCHAR* Start : Unmissed)
	{
		if (Model.StartsWith(FString(TEXT("Street/")) + Start))
		{
			return false;
		}
	}
	return true;
}
}

APeakOutdoor::APeakOutdoor()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

UMaterialInterface* APeakOutdoor::MaterialFor(FName Slot, bool bVehicle)
{
	struct FOwn { const TCHAR* Slot; const TCHAR* Material; const TCHAR* Spare; FLinearColor Color; float Roughness; };
	static const FOwn Own[] = {
		{TEXT("Paint"), TEXT("M_Paint"), TEXT("M_Surface"), FLinearColor(1.0f, 1.0f, 1.0f), 0.3f},
		{TEXT("Glass"), TEXT("M_Glass"), TEXT("M_Glass"), FLinearColor(0.32f, 0.45f, 0.47f), 0.06f},
		{TEXT("Room"), TEXT("M_Room"), TEXT("M_LitPane"), FLinearColor(1.0f, 1.0f, 1.0f), 0.1f}};
	for (const FOwn& Line : Own)
	{
		if (Slot != FName(Line.Slot))
		{
			continue;
		}
		TObjectPtr<UMaterialInstanceDynamic>& Material = Shared.FindOrAdd(bVehicle ? FName(*FString::Printf(TEXT("Vehicle%s"), *Slot.ToString())) : Slot);
		if (!Material)
		{
			const bool bPaint = Slot == FName(TEXT("Paint")); // only cars and vans have this slot
			Material = Peak::MakeMaterial(this, APeakSkyline::HasMaterial(Line.Material) ? Line.Material : Line.Spare, Line.Color);
			Material->SetScalarParameterValue(TEXT("Roughness"), Line.Roughness);
			Material->SetScalarParameterValue(TEXT("Cube"), 0.0f);
			Material->SetScalarParameterValue(TEXT("PerPlace"), 1.0f); // the colour comes from the numbers of each place
			Material->SetScalarParameterValue(TEXT("Dirt"), bVehicle ? 0.35f : 1.0f); // people wash their cars, and more of it looks like scratches
			Material->SetScalarParameterValue(TEXT("Ash"), bPaint ? 1.0f : 0.0f);
			Material->SetScalarParameterValue(TEXT("Wet"), bPaint ? 0.5f : 0.0f);
			Material->SetScalarParameterValue(TEXT("Shade"), bVehicle ? 0.35f : 0.0f);
		}
		return Material;
	}
	return nullptr;
}

void APeakOutdoor::SetPower(bool bOn)
{
	bPower = bOn;
	for (int32 Index = 0; Index < Lit.Num(); ++Index)
	{
		Lit[Index]->SetVectorParameterValue(TEXT("Emissive"), bOn ? LitColors[Index] : FLinearColor::Black);
	}
}

void APeakOutdoor::Build(const PeakCore::PlacedList& InThings, const TCHAR* InWhat)
{
	Things = &InThings;
	What = InWhat;
	Place(Peak::Features().Nanite);
}

void APeakOutdoor::SetNanite(bool bOn)
{
	if (Things && bOn != bNanite)
	{
		Place(bOn);
	}
}

void APeakOutdoor::Place(bool bWithNanite)
{
	bNanite = bWithNanite;
	for (UInstancedStaticMeshComponent* Old : Batches)
	{
		Old->DestroyComponent();
	}
	Batches.Reset();
	Lit.Reset();
	LitColors.Reset();
	const double CellSize = bNanite ? 0.0 : FMath::Clamp(static_cast<double>(CVarPeakCityCells.GetValueOnGameThread()), 0.0, 100.0);
	const double Started = FPlatformTime::Seconds();
	struct FCell
	{
		TArray<FTransform> Places;
		TArray<float> Numbers;
	};
	struct FBatch
	{
		UStaticMesh* Mesh = nullptr;
		FVector Middle = FVector::ZeroVector;
		double Cell = 0.0;
		TMap<FIntVector, FCell> Cells;
	};
	TMap<FName, FBatch> Found; // by the name of the model
	TSet<FName> Missing;
	for (const PeakCore::Placed& Thing : *Things)
	{
		const FName Name(UTF8_TO_TCHAR(Thing.Model));
		FBatch* Batch = Found.Find(Name);
		if (!Batch)
		{
			FString Id = Name.ToString(), Part;
			Name.ToString().Split(TEXT(":"), &Id, &Part);
			UStaticMesh* Model = PeakAssets::Mesh(Id, Part);
			if (!Model)
			{
				Missing.Add(Name);
			}
			Batch = &Found.Add(Name);
			Batch->Mesh = Model;
			if (Model)
			{
				Batch->Middle = Model->GetBounds().Origin;
				Batch->Cell = CellSize * (Model->GetNumTriangles(0) < PeakOutdoorLook::HeavyTriangles ? PeakOutdoorLook::LightCell : PeakOutdoorLook::HeavyCell);
			}
		}
		if (!Batch->Mesh)
		{
			continue;
		}
		FTransform Transform = Peak::ToUnreal(Thing.At);
		Transform.SetScale3D(Peak::ToUnreal(Thing.Scale));
		const FVector Where = Batch->Cell > 0.0 ? Transform.TransformPosition(Batch->Middle) / Batch->Cell : FVector::ZeroVector;
		FCell& Cell = Batch->Cells.FindOrAdd(FIntVector(FMath::FloorToInt32(Where.X), FMath::FloorToInt32(Where.Y), FMath::FloorToInt32(Where.Z)));
		Cell.Places.Add(Transform);
		Cell.Numbers.Append({static_cast<float>(Thing.Tint.x), static_cast<float>(Thing.Tint.y), static_cast<float>(Thing.Tint.z), static_cast<float>(Thing.Seed)});
	}

	static const IConsoleVariable* SightVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("peak.PropSight"));
	const double Reach = SightVariable ? FMath::Clamp(static_cast<double>(SightVariable->GetFloat()), 0.2, 4.0) : 1.0;
	int32 Count = 0;
	for (const TPair<FName, FBatch>& Line : Found)
	{
		const FBatch& Batch = Line.Value;
		if (!Batch.Mesh)
		{
			continue;
		}
		const double Radius = Batch.Mesh->GetBounds().SphereRadius;
		const int32 Sight = static_cast<int32>(FMath::Max(Radius * PeakOutdoorLook::SightPerRadius, PeakOutdoorLook::NearestSight) * Reach);
		TArray<UMaterialInterface*> Materials; // for all cells the same, null where the model's own stays
		const bool bVehicle = PeakOutdoorLook::IsVehicleGlass(Line.Key);
		const bool bShadow = bNanite ? Radius > PeakOutdoorLook::SmallestShadow : PeakOutdoorLook::IsShadowMissed(Line.Key.ToString(), Batch.Mesh->GetBounds());
		for (int32 Slot = 0; Slot < Batch.Mesh->GetStaticMaterials().Num(); ++Slot)
		{
			// A slot the importer already gave a material of its own keeps it.
			UMaterialInterface* Now = Batch.Mesh->GetMaterial(Slot);
			const UMaterial* Base = Now ? Now->GetMaterial() : nullptr;
			if (!Base || Base->GetName().StartsWith(TEXT("M_RealModel")))
			{
				if (UMaterialInterface* Own = MaterialFor(Batch.Mesh->GetStaticMaterials()[Slot].MaterialSlotName, bVehicle))
				{
					Materials.Add(Own);
					continue;
				}
			}
			Materials.Add(nullptr);
			FLinearColor Glow = FLinearColor::Black;
			if (Now && !Line.Key.ToString().Contains(TEXT("Candle")) && Now->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Emissive")), Glow) && Glow.GetMax() > 0.0f)
			{
				UMaterialInstanceDynamic* Shining = UMaterialInstanceDynamic::Create(Now, this);
				Materials.Last() = Shining;
				Lit.Add(Shining);
				LitColors.Add(Glow);
			}
		}
		for (const TPair<FIntVector, FCell>& Part : Batch.Cells)
		{
			const FCell& Cell = Part.Value;
			// Not the hierarchical kind: that draws whole groups, up to 1024 places, where this one lets the card choose for each place.
			UInstancedStaticMeshComponent* Mesh = NewObject<UInstancedStaticMeshComponent>(this);
			Mesh->SetupAttachment(RootComponent);
			Mesh->SetMobility(EComponentMobility::Static);
			Mesh->SetStaticMesh(Batch.Mesh);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetCanEverAffectNavigation(false);
			Mesh->SetCastShadow(bShadow);
			Mesh->SetCullDistances(Sight * 9 / 10, Sight);
			Mesh->bUseGpuLodSelection = true;
			Mesh->SetNumCustomDataFloats(PeakOutdoorLook::PlaceNumbers);
			for (int32 Slot = 0; Slot < Materials.Num(); ++Slot)
			{
				if (Materials[Slot])
				{
					Mesh->SetMaterial(Slot, Materials[Slot]);
				}
			}
			Mesh->RegisterComponent();
			Mesh->AddInstances(Cell.Places, false, true, false);
			for (int32 Index = 0; Index < Cell.Places.Num(); ++Index)
			{
				Mesh->SetCustomData(Index, MakeArrayView(&Cell.Numbers[Index * PeakOutdoorLook::PlaceNumbers], PeakOutdoorLook::PlaceNumbers), false);
			}
			Mesh->MarkRenderStateDirty();
			Batches.Add(Mesh);
			Count += Cell.Places.Num();
		}
	}
	SetPower(bPower);
	for (const FName& Name : Missing)
	{
		UE_LOG(LogPeakOutdoor, Warning, TEXT("%s is not imported, its places stay empty"), *Name.ToString());
	}
	UE_LOG(LogPeakOutdoor, Log, TEXT("%d %s models of %d kinds in %d parts, built in %.2f s"), Count, *What, Found.Num() - Missing.Num(), Batches.Num(), FPlatformTime::Seconds() - Started);
}
