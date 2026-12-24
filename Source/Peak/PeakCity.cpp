#include "PeakCity.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "PeakTypes.h"
#include "UObject/ConstructorHelpers.h"

using namespace PeakCore;

APeakCity::APeakCity()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
	static const TCHAR* const Names[] = {
		TEXT("Concrete"), TEXT("DarkConcrete"), TEXT("Drywall"), TEXT("Glass"), TEXT("Steel"), TEXT("Asphalt"), TEXT("Wood"), TEXT("Rubble"), TEXT("Light"),
		TEXT("Fabric"), TEXT("White"), TEXT("WarmLight"), TEXT("Ember")};
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(Surface::Count), "one name per surface");
	for (int32 Index = 0; Index < static_cast<int32>(Surface::Count); ++Index)
	{
		UInstancedStaticMeshComponent* Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Names[Index]);
		Mesh->SetupAttachment(RootComponent);
		// Panes are removed one by one when they break, everything else never changes.
		Mesh->SetMobility(static_cast<Surface>(Index) == Surface::Glass ? EComponentMobility::Movable : EComponentMobility::Static);
		Mesh->SetStaticMesh(Cube.Object);
		Mesh->SetCollisionProfileName(TEXT("BlockAll"));
		const Surface Kind = static_cast<Surface>(Index);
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
		{TEXT("M_Glow"), FLinearColor(5.0f, 6.0f, 5.0f), 1.0f, 0.0f},
		{TEXT("M_Surface"), FLinearColor(0.17f, 0.07f, 0.06f), 1.0f, 0.0f},
		{TEXT("M_Surface"), FLinearColor(0.7f, 0.69f, 0.66f), 0.4f, 0.0f},
		{TEXT("M_Glow"), FLinearColor(7.0f, 4.2f, 1.9f), 1.0f, 0.0f},
		{TEXT("M_Glow"), FLinearColor(6.0f, 1.3f, 0.15f), 1.0f, 0.0f}};
	static_assert(UE_ARRAY_COUNT(Looks) == static_cast<int32>(Surface::Count), "one look per surface");

	TArray<TArray<FTransform>> Instances;
	Instances.SetNum(static_cast<int32>(Surface::Count));
	for (const Block& B : City->Blocks)
	{
		FTransform Transform = Peak::ToUnreal(B.Box);
		Transform.SetScale3D(Peak::ToUnreal(B.Half) / 50.0); // the engine cube is 100 wide
		Instances[static_cast<int32>(B.Material)].Add(Transform);
	}
	for (int32 Index = 0; Index < Surfaces.Num(); ++Index)
	{
		const FLook& Look = Looks[Index];
		UMaterialInstanceDynamic* Material = Peak::MakeMaterial(this, Look.Material, Look.Color);
		if (Material)
		{
			Material->SetScalarParameterValue(TEXT("Roughness"), Look.Roughness);
			Material->SetScalarParameterValue(TEXT("Metallic"), Look.Metallic);
			Surfaces[Index]->SetMaterial(0, Material);
		}
		Surfaces[Index]->AddInstances(Instances[Index], false, true);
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
	OutSurface = static_cast<Surface>(Index);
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
	UInstancedStaticMeshComponent* Glass = Surfaces[static_cast<int32>(Surface::Glass)];
	if (Hit.GetComponent() == Glass && Glass->IsValidInstance(Hit.Item))
	{
		Glass->RemoveInstance(Hit.Item);
	}
}
