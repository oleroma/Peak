#include "PeakIndoors.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "PeakAssets.h"
#include "PeakShapes.h"
#include "PeakTypes.h"

DEFINE_LOG_CATEGORY_STATIC(LogPeakIndoors, Log, All);

namespace PeakIndoorsDetail
{
constexpr int32 MarkSight = 4000; // cm

/** All places of one finish or one mark. */
struct FCover
{
	TArray<FTransform> Places;
	TArray<float> Numbers;
};
}

APeakIndoors::APeakIndoors()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

UInstancedStaticMeshComponent* APeakIndoors::Show(UStaticMesh* Mesh, UMaterialInterface* Material, const TArray<FTransform>& Places, const TArray<float>& Numbers)
{
	const int32 Each = Numbers.Num() / FMath::Max(Places.Num(), 1);
	UInstancedStaticMeshComponent* Cover = NewObject<UInstancedStaticMeshComponent>(this);
	Cover->SetupAttachment(RootComponent);
	Cover->SetMobility(EComponentMobility::Static);
	Cover->SetStaticMesh(Mesh);
	Cover->SetMaterial(0, Material);
	Cover->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cover->SetCanEverAffectNavigation(false);
	Cover->SetCastShadow(false); // the wall below it throws the same one
	Cover->SetNumCustomDataFloats(Each);
	Cover->RegisterComponent();
	Cover->AddInstances(Places, false, true, false);
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		Cover->SetCustomData(Index, MakeArrayView(&Numbers[Index * Each], Each), false);
	}
	Cover->MarkRenderStateDirty();
	Covers.Add(Cover);
	return Cover;
}

void APeakIndoors::Build(const PeakCore::CityLayout& City, const PeakCore::Soil& Dirt)
{
	using namespace PeakCore;
	const double Started = FPlatformTime::Seconds();
	int32 Missing = 0;

	TMap<FString, PeakIndoorsDetail::FCover> Finishes;
	for (const Lining& Sheet : City.Linings)
	{
		PeakIndoorsDetail::FCover& Cover = Finishes.FindOrAdd(UTF8_TO_TCHAR(Sheet.Finish));
		FTransform Place = Peak::ToUnreal(Sheet.Box);
		Place.SetScale3D(Peak::ToUnreal(Sheet.Half) / 50.0); // the cube is 100 wide
		Cover.Places.Add(Place);
		// The numbers that peak_surface.py lists: no open edges, where its texture starts, how dirty its storey is, and dry.
		const Block Like{Sheet.Box, Sheet.Half, Surface::White};
		const Vec3 At = Sheet.Box.Origin - Dirt.ZeroOf(Like);
		Cover.Numbers.Append({0.0f, 0.0f, 0.0f, static_cast<float>(Dot(At, Sheet.Box.X)), static_cast<float>(Dot(At, Sheet.Box.Y)), static_cast<float>(Dot(At, Sheet.Box.Z)),
			static_cast<float>(Dirt.Of(Like)), 0.0f});
	}
	UStaticMesh* const Block100 = PeakAssets::Block();
	UStaticMesh* const Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	for (const TPair<FString, PeakIndoorsDetail::FCover>& Line : Finishes)
	{
		UMaterialInterface* Material = PeakAssets::Surface(TEXT("Surfaces/") + Line.Key);
		const UMaterial* Base = Material ? Material->GetMaterial() : nullptr;
		if (!Base)
		{
			++Missing;
			continue;
		}
		Show(Block100 && Base->bUsedWithNanite ? Block100 : Cube, Material, Line.Value.Places, Line.Value.Numbers);
	}

	TMap<FString, PeakIndoorsDetail::FCover> Marks;
	for (const Blemish& Stain : City.Marks)
	{
		PeakIndoorsDetail::FCover& Cover = Marks.FindOrAdd(UTF8_TO_TCHAR(Stain.Id));
		FTransform Place = Peak::ToUnreal(Stain.At);
		Place.SetScale3D(FVector(Stain.Wide / 100.0, 1.0, Stain.High / 100.0));
		Cover.Places.Add(Place);
		// peak_marks.py reads them.
		Cover.Numbers.Append({static_cast<float>(Stain.Tint.x), static_cast<float>(Stain.Tint.y), static_cast<float>(Stain.Tint.z), static_cast<float>(Stain.Strength), static_cast<float>(Stain.Along)});
	}
	const FPeakShape* const Card = PeakShapes::Card();
	for (const TPair<FString, PeakIndoorsDetail::FCover>& Line : Marks)
	{
		UMaterialInterface* Material = Card ? PeakAssets::Surface(Line.Key) : nullptr;
		if (!Material)
		{
			++Missing;
			continue;
		}
		Show(Card->Model, Material, Line.Value.Places, Line.Value.Numbers)->SetCullDistances(PeakIndoorsDetail::MarkSight * 9 / 10, PeakIndoorsDetail::MarkSight);
	}
	UE_LOG(LogPeakIndoors, Log, TEXT("%d linings of %d finishes and %d marks of %d kinds, %d kinds not imported, built in %.2f s"), static_cast<int32>(City.Linings.size()), Finishes.Num(),
		static_cast<int32>(City.Marks.size()), Marks.Num(), Missing, FPlatformTime::Seconds() - Started);
}
