#include "PeakOutdoor.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Core/Vehicles.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PeakAssets.h"
#include "PeakSkyline.h"
#include "PeakTypes.h"

DEFINE_LOG_CATEGORY_STATIC(LogPeakOutdoor, Log, All);

namespace PeakOutdoorLook
{
/** Sight and shadow by size: a thing goes when it would be about four pixels wide in full HD. */
constexpr double SightPerRadius = 480.0, NearestSight = 1500.0, SmallestShadow = 8.0;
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
			Material->SetScalarParameterValue(TEXT("Dirt"), 1.0f);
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
	for (int32 Index = 0; Index < Lit.Num(); ++Index)
	{
		Lit[Index]->SetVectorParameterValue(TEXT("Emissive"), bOn ? LitColors[Index] : FLinearColor::Black);
	}
}

void APeakOutdoor::Build(const PeakCore::PlacedList& Things, const TCHAR* What)
{
	const double Started = FPlatformTime::Seconds();
	struct FBatch
	{
		UStaticMesh* Mesh = nullptr;
		TArray<FTransform> Places;
		TArray<float> Numbers;
	};
	TMap<FName, FBatch> Found; // by the name of the model
	TSet<FName> Missing;
	for (const PeakCore::Placed& Place : Things)
	{
		const FName Name(UTF8_TO_TCHAR(Place.Model));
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
		}
		if (!Batch->Mesh)
		{
			continue;
		}
		FTransform Transform = Peak::ToUnreal(Place.At);
		Transform.SetScale3D(Peak::ToUnreal(Place.Scale));
		Batch->Places.Add(Transform);
		Batch->Numbers.Append({static_cast<float>(Place.Tint.x), static_cast<float>(Place.Tint.y), static_cast<float>(Place.Tint.z), static_cast<float>(Place.Seed)});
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
		UHierarchicalInstancedStaticMeshComponent* Mesh = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetMobility(EComponentMobility::Static);
		Mesh->SetStaticMesh(Batch.Mesh);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(Radius > PeakOutdoorLook::SmallestShadow);
		const int32 Sight = static_cast<int32>(FMath::Max(Radius * PeakOutdoorLook::SightPerRadius, PeakOutdoorLook::NearestSight) * Reach);
		Mesh->SetCullDistances(Sight * 9 / 10, Sight);
		Mesh->SetNumCustomDataFloats(PeakOutdoorLook::PlaceNumbers);
		const bool bVehicle = PeakOutdoorLook::IsVehicleGlass(Line.Key);
		for (int32 Slot = 0; Slot < Batch.Mesh->GetStaticMaterials().Num(); ++Slot)
		{
			// A slot the importer already gave a material of its own keeps it.
			UMaterialInterface* Now = Batch.Mesh->GetMaterial(Slot);
			const UMaterial* Base = Now ? Now->GetMaterial() : nullptr;
			if (!Base || Base->GetName().StartsWith(TEXT("M_RealModel")))
			{
				if (UMaterialInterface* Own = MaterialFor(Batch.Mesh->GetStaticMaterials()[Slot].MaterialSlotName, bVehicle))
				{
					Mesh->SetMaterial(Slot, Own);
					continue;
				}
			}
			FLinearColor Glow = FLinearColor::Black;
			if (Now && !Line.Key.ToString().Contains(TEXT("Candle")) && Now->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Emissive")), Glow) && Glow.GetMax() > 0.0f)
			{
				UMaterialInstanceDynamic* Shining = UMaterialInstanceDynamic::Create(Now, this);
				Mesh->SetMaterial(Slot, Shining);
				Lit.Add(Shining);
				LitColors.Add(Glow);
			}
		}
		Mesh->RegisterComponent();
		Mesh->AddInstances(Batch.Places, false, true, false);
		for (int32 Index = 0; Index < Batch.Places.Num(); ++Index)
		{
			Mesh->SetCustomData(Index, MakeArrayView(&Batch.Numbers[Index * PeakOutdoorLook::PlaceNumbers], PeakOutdoorLook::PlaceNumbers), false);
		}
		Mesh->MarkRenderStateDirty();
		Batches.Add(Mesh);
		Count += Batch.Places.Num();
	}
	for (const FName& Name : Missing)
	{
		UE_LOG(LogPeakOutdoor, Warning, TEXT("%s is not imported, its places stay empty"), *Name.ToString());
	}
	UE_LOG(LogPeakOutdoor, Log, TEXT("%d %s models of %d kinds, built in %.2f s"), Count, What, Batches.Num(), FPlatformTime::Seconds() - Started);
}
