#include "PeakLift.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "PeakAssets.h"
#include "PeakCharacter.h"
#include "PeakGameMode.h"
#include "PeakSound.h"
#include "PeakStory.h"
#include "PeakTypes.h"

namespace PeakLiftDetail
{
constexpr double LeafWide = 57.5; // cm
constexpr double LeafHigh = 220.0;
constexpr double LeafThick = 3.0;
}

APeakLift::APeakLift()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void APeakLift::Build(const PeakCore::CityLayout& City)
{
	using namespace PeakLiftDetail;
	for (const PeakCore::CityLayout::LiftDoor& Place : City.LiftDoors)
	{
		FDoor Door;
		Door.Place = Place;
		Door.Pull.Open = Place.Open;
		Door.First = Leaves.Num();
		for (int32 Side = 0; Side < 2; ++Side)
		{
			// A box to walk against and to shoot at, and the model on it. Its zero is where the two leaves meet.
			UBoxComponent* Leaf = NewObject<UBoxComponent>(this);
			Leaf->SetupAttachment(RootComponent);
			Leaf->SetMobility(EComponentMobility::Movable);
			Leaf->SetBoxExtent(FVector(LeafWide, LeafThick, LeafHigh) * 0.5, false);
			Leaf->SetCollisionProfileName(TEXT("BlockAll"));
			Leaf->SetGenerateOverlapEvents(false);
			Leaf->SetCanEverAffectNavigation(false);
			Leaf->RegisterComponent();
			Leaves.Add(Leaf);

			UStaticMeshComponent* Model = NewObject<UStaticMeshComponent>(this);
			Model->SetupAttachment(Leaf);
			Model->SetMobility(EComponentMobility::Movable);
			Model->SetStaticMesh(PeakAssets::Mesh(Side == 0 ? TEXT("Interior/ShaftLeafLeft") : TEXT("Interior/ShaftLeafRight")));
			Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Model->SetCanEverAffectNavigation(false);
			Model->SetRelativeLocation(FVector(Side == 0 ? LeafWide * 0.5 : -LeafWide * 0.5, LeafThick * 0.5, -LeafHigh * 0.5));
			Model->RegisterComponent();
		}
		Set(Door);
		Doors.Add(Door);
	}
}

void APeakLift::Set(const FDoor& Door)
{
	using namespace PeakLiftDetail;
	const FTransform At = Peak::ToUnreal(Door.Place.At);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double Middle = (Side == 0 ? -1.0 : 1.0) * (Door.Pull.Open + LeafWide * 0.5);
		const FVector Local(Middle, -PeakCore::CityLayout::LiftWell::Behind - LeafThick * 0.5, LeafHigh * 0.5);
		Leaves[Door.First + Side]->SetWorldLocationAndRotation(At.TransformPosition(Local), At.GetRotation());
	}
}

void APeakLift::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APeakGameMode* Game = APeakGameMode::Get(this);
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	const APeakCharacter* Player = Controller ? Cast<APeakCharacter>(Controller->GetPawn()) : nullptr;
	const bool bAble = Player && Player->IsActive();
	const PeakCore::Vec3 Feet = bAble ? Peak::ToCore(Player->BodyFrame().GetLocation()) : PeakCore::Vec3();
	const PeakCore::Vec3 Look = bAble ? Peak::ToCore(FRotator(0.0, Controller->GetControlRotation().Yaw, 0.0).Vector()) : PeakCore::Vec3();
	bool bBefore = false;
	for (FDoor& Door : Doors)
	{
		const bool bReaches = bAble && !Door.Pull.IsOpen() && PeakCore::LiftPull::Reaches(Door.Place, Feet, Look);
		bBefore |= bReaches;
		const bool bMoves = Door.Pull.Update(bReaches && Player->Intent.bPull, DeltaSeconds);
		if (bMoves)
		{
			Set(Door);
		}
		if (bMoves != Door.bMoving && Game && Game->Sound())
		{
			Game->Sound()->Thud(Peak::ToUnreal(Door.Place.At.ToWorld({0, 0, 110})), bMoves ? 0.5f : 0.8f);
		}
		Door.bMoving = bMoves;
	}
	if (bBefore != bHinted && Game && Game->Story())
	{
		Game->Story()->SetHint(bBefore ? TEXT("{reload} Hold to pull the doors open") : TEXT(""));
		bHinted = bBefore;
	}
}
