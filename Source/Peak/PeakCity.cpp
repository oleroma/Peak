#include "PeakCity.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "PeakTypes.h"
#include "UObject/ConstructorHelpers.h"

using namespace PeakCore;

namespace PeakCityMeshes
{
constexpr int32 Kinds = static_cast<int32>(Surface::Count);
constexpr int32 Moments = static_cast<int32>(Moment::Count);
static Surface KindOf(int32 Mesh) { return static_cast<Surface>(Mesh % Kinds); }
static Moment MomentOf(int32 Mesh) { return static_cast<Moment>(Mesh / Kinds); }
}

APeakCity::APeakCity()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
	static const TCHAR* const Names[] = {
		TEXT("Concrete"), TEXT("DarkConcrete"), TEXT("Drywall"), TEXT("Glass"), TEXT("Steel"), TEXT("Asphalt"), TEXT("Wood"), TEXT("Rubble"), TEXT("Light"),
		TEXT("Fabric"), TEXT("White"), TEXT("WarmLight"), TEXT("Ember")};
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(Surface::Count), "one name per surface");
	CedarRoot = CreateDefaultSubobject<USceneComponent>(TEXT("CedarRoot"));
	CedarRoot->SetupAttachment(RootComponent);
	CedarRoot->SetMobility(EComponentMobility::Movable);
	static const TCHAR* const Prefixes[] = {TEXT(""), TEXT("Before"), TEXT("After")};
	static_assert(UE_ARRAY_COUNT(Prefixes) == static_cast<int32>(Moment::Count), "one prefix per moment");
	for (int32 Index = 0; Index < PeakCityMeshes::Kinds * PeakCityMeshes::Moments; ++Index)
	{
		const bool bCedar = PeakCityMeshes::MomentOf(Index) == Moment::Before;
		const FString Name = FString(Prefixes[Index / PeakCityMeshes::Kinds]) + Names[Index % PeakCityMeshes::Kinds];
		UInstancedStaticMeshComponent* Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(*Name);
		Mesh->SetupAttachment(bCedar ? CedarRoot.Get() : RootComponent.Get());
		// Panes are removed one by one when they break and faulty lamps switch, everything else never changes.
		const Surface Kind = PeakCityMeshes::KindOf(Index);
		const bool bChanges = bCedar || Kind == Surface::Glass || Kind == Surface::Light;
		Mesh->SetMobility(bChanges ? EComponentMobility::Movable : EComponentMobility::Static);
		Mesh->SetStaticMesh(Cube.Object);
		Mesh->SetCollisionProfileName(TEXT("BlockAll"));
		Mesh->SetCastShadow(Kind != Surface::Glass && Kind != Surface::Light && Kind != Surface::WarmLight && Kind != Surface::Ember);
		Surfaces.Add(Mesh);
	}
}

void APeakCity::Build()
{
	City = MakeUnique<CityLayout>();

	struct FLook { const TCHAR* Material; FLinearColor Color; float Roughness; float Metallic; };
	static const FLook Looks[] = {
		{TEXT("M_Surface"), FLinearColor(0.36f, 0.34f, 0.31f), 0.9f, 0.0f},
		{TEXT("M_Surface"), FLinearColor(0.16f, 0.155f, 0.15f), 0.9f, 0.0f},
		{TEXT("M_Surface"), FLinearColor(0.58f, 0.55f, 0.48f), 0.95f, 0.0f},
		{TEXT("M_Glass"), FLinearColor(0.32f, 0.45f, 0.47f), 0.06f, 0.0f},
		{TEXT("M_Surface"), FLinearColor(0.13f, 0.14f, 0.16f), 0.45f, 0.8f},
		{TEXT("M_Surface"), FLinearColor(0.045f, 0.045f, 0.05f), 0.85f, 0.0f},
		{TEXT("M_Surface"), FLinearColor(0.23f, 0.12f, 0.055f), 0.7f, 0.0f},
		{TEXT("M_Surface"), FLinearColor(0.24f, 0.22f, 0.195f), 1.0f, 0.0f},
		{TEXT("M_Glow"), FLinearColor(1.5f, 1.35f, 1.05f), 1.0f, 0.0f},
		{TEXT("M_Surface"), FLinearColor(0.17f, 0.07f, 0.06f), 1.0f, 0.0f},
		{TEXT("M_Surface"), FLinearColor(0.7f, 0.69f, 0.66f), 0.4f, 0.0f},
		{TEXT("M_Glow"), FLinearColor(1.7f, 0.85f, 0.3f), 1.0f, 0.0f},
		{TEXT("M_Glow"), FLinearColor(2.0f, 0.35f, 0.04f), 1.0f, 0.0f}};
	static_assert(UE_ARRAY_COUNT(Looks) == static_cast<int32>(Surface::Count), "one look per surface");

	TArray<TArray<FTransform>> Instances;
	Instances.SetNum(Surfaces.Num());
	CedarRoot->SetWorldLocation(Peak::ToUnreal(City->Places.CedarPivot));
	for (const Block& B : City->Blocks)
	{
		FTransform Transform = Peak::ToUnreal(B.Box);
		Transform.SetScale3D(Peak::ToUnreal(B.Half) / 50.0); // the engine cube is 100 wide
		Instances[static_cast<int32>(B.When) * PeakCityMeshes::Kinds + static_cast<int32>(B.Material)].Add(Transform);
	}
	for (int32 Index = 0; Index < Surfaces.Num(); ++Index)
	{
		const FLook& Look = Looks[Index % PeakCityMeshes::Kinds];
		UMaterialInstanceDynamic* Material = Peak::MakeMaterial(this, Look.Material, Look.Color);
		if (Material)
		{
			Material->SetScalarParameterValue(TEXT("Roughness"), Look.Roughness);
			Material->SetScalarParameterValue(TEXT("Metallic"), Look.Metallic);
			Surfaces[Index]->SetMaterial(0, Material);
		}
		Surfaces[Index]->AddInstances(Instances[Index], false, true);
	}
	for (int32 Index = 0; Index < Surfaces.Num(); ++Index)
	{
		if (PeakCityMeshes::KindOf(Index) == Surface::Light)
		{
			AddLamps(Index, Instances[Index], FLinearColor(1.0f, 0.84f, 0.64f), true);
		}
		else if (PeakCityMeshes::KindOf(Index) == Surface::WarmLight)
		{
			AddLamps(Index, Instances[Index], FLinearColor(1.0f, 0.6f, 0.28f), false);
		}
	}
	Refresh();
}

bool APeakCity::IsPresent(int32 Mesh) const
{
	const Moment When = PeakCityMeshes::MomentOf(Mesh);
	return When == Moment::Always || (When == Moment::After) == bAfterBlast;
}

void APeakCity::Refresh()
{
	for (int32 Index = 0; Index < Surfaces.Num(); ++Index)
	{
		const Surface Kind = PeakCityMeshes::KindOf(Index);
		const bool bLamp = Kind == Surface::Light || Kind == Surface::WarmLight;
		Surfaces[Index]->SetVisibility(IsPresent(Index) && (bPower || !bLamp));
		Surfaces[Index]->SetCollisionEnabled(IsPresent(Index) ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	for (int32 Index = 0; Index < Lamps.Num(); ++Index)
	{
		Lamps[Index]->SetVisibility(bPower && IsPresent(LampMeshes[Index]));
	}
	for (const FFaultyLamp& Lamp : FaultyLamps)
	{
		Lamps[Lamp.Lamp]->SetVisibility(bPower && Lamp.bOn && IsPresent(Lamp.Mesh));
	}
}

void APeakCity::SetAfterBlast(bool bAfter)
{
	bAfterBlast = bAfter;
	Refresh();
}

void APeakCity::SetPower(bool bOn)
{
	bPower = bOn;
	Refresh();
}

void APeakCity::SetCedarTilt(double Degrees)
{
	CedarRoot->SetWorldRotation(FRotator(-Degrees, 0.0, 0.0)); // the top goes east
}

void APeakCity::AddLamps(int32 Mesh, const TArray<FTransform>& Instances, const FLinearColor& Color, bool bCanFail)
{
	FRandomStream Random(11);
	for (int32 Index = 0; Index < Instances.Num(); ++Index)
	{
		const FTransform& Tube = Instances[Index];
		const FVector Size = Tube.GetScale3D();
		if (Size.Z > 0.15 || FMath::Min(Size.X, Size.Y) < 0.25)
		{
			continue;
		}
		USpotLightComponent* Lamp = NewObject<USpotLightComponent>(this);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetMobility(EComponentMobility::Movable);
		// No shadows, so the cone ends at the floor instead of lighting the storey below.
		const FVector Down = -Tube.GetRotation().GetUpVector();
		Lamp->SetWorldLocationAndRotation(Tube.GetLocation() + Down * 8.0, Down.Rotation());
		Lamp->SetCastShadows(false);
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(80.0f);
		Lamp->SetLightColor(Color);
		Lamp->SetAttenuationRadius(430.0f);
		Lamp->SetInnerConeAngle(30.0f);
		Lamp->SetOuterConeAngle(76.0f);
		Lamp->SetSpecularScale(0.3f);
		Lamp->RegisterComponent();
		Lamps.Add(Lamp);
		LampMeshes.Add(Mesh);

		// Most lamps in the leaning tower are failing, few in the standing ones.
		const bool bTilted = Tube.GetRotation().GetUpVector().Z < 0.99;
		if (bCanFail && Random.FRand() < (bTilted ? 0.6f : 0.08f))
		{
			FaultyLamps.Add({Mesh, Index, Lamps.Num() - 1, Tube, Random.FRandRange(0.0f, 4.0f), true});
		}
	}
}

void APeakCity::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bPower)
	{
		return;
	}
	TArray<int32, TInlineAllocator<4>> Switched;
	for (FFaultyLamp& Lamp : FaultyLamps)
	{
		if (Now < Lamp.NextSwitch || !IsPresent(Lamp.Mesh))
		{
			continue;
		}
		Lamp.bOn = !Lamp.bOn;
		// A few quick stutters, then a longer spell in either state.
		Lamp.NextSwitch = Now + (FMath::FRand() < 0.7f ? FMath::FRandRange(0.04, 0.2) : FMath::FRandRange(1.0, 7.0));
		Lamps[Lamp.Lamp]->SetVisibility(Lamp.bOn);
		FTransform Tube = Lamp.Tube;
		if (!Lamp.bOn)
		{
			Tube.SetScale3D(FVector(1.0e-3));
		}
		Surfaces[Lamp.Mesh]->UpdateInstanceTransform(Lamp.Index, Tube, true, false, true);
		Switched.AddUnique(Lamp.Mesh);
	}
	for (const int32 Mesh : Switched)
	{
		Surfaces[Mesh]->MarkRenderStateDirty();
	}
}

bool APeakCity::Inspect(const FHitResult& Hit, const FVector& Direction, Surface& OutSurface, double& OutThicknessCm) const
{
	const int32 Index = Surfaces.IndexOfByPredicate(
		[&Hit](const TObjectPtr<UInstancedStaticMeshComponent>& Mesh) { return Mesh.Get() == Hit.GetComponent(); });
	FTransform Box;
	if (Index == INDEX_NONE || !Surfaces[Index]->GetInstanceTransform(Hit.Item, Box, true))
	{
		return false;
	}
	OutSurface = PeakCityMeshes::KindOf(Index);
	const FVector Half = Box.GetScale3D() * 50.0;
	const FVector Local = Box.GetRotation().UnrotateVector(Hit.ImpactPoint - Box.GetLocation());
	const FVector Ray = Box.GetRotation().UnrotateVector(Direction);
	double Exit = 1.0e6;
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		if (FMath::Abs(Ray[Axis]) > 1.0e-6)
		{
			const double Face = Ray[Axis] > 0.0 ? Half[Axis] : -Half[Axis];
			Exit = FMath::Min(Exit, (Face - Local[Axis]) / Ray[Axis]);
		}
	}
	OutThicknessCm = FMath::Max(Exit, 0.0);
	return true;
}

void APeakCity::Shatter(const FHitResult& Hit)
{
	for (int32 Index = static_cast<int32>(Surface::Glass); Index < Surfaces.Num(); Index += PeakCityMeshes::Kinds)
	{
		UInstancedStaticMeshComponent* Glass = Surfaces[Index];
		if (Hit.GetComponent() == Glass && Glass->IsValidInstance(Hit.Item))
		{
			Glass->RemoveInstance(Hit.Item);
			return;
		}
	}
}
