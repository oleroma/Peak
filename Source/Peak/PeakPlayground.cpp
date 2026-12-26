#include "PeakPlayground.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/Cheats.h"
#include "Core/MotionSwitches.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "PeakBricks.h"
#include "PeakCharacter.h"
#include "PeakGameMode.h"
#include "PeakTypes.h"
#include "UObject/ConstructorHelpers.h"

using namespace PeakCore;

namespace PeakPlaygroundDetail
{
const FVector Middle(0.0, 0.0, 40000.0); // far above the roofs, where nothing of the city is in the way
constexpr double ReplaceSeconds = 4.0;
constexpr double LoadSeconds = 25.0; // it takes about 6

FVector FeetOf(const APeakCharacter& Character)
{
	return Character.BodyFrame().GetLocation();
}
}

// ---------------------------------------------------------------- the men

APeakRunner::APeakRunner()
{
	PrimaryActorTick.bCanEverTick = true;
}

void APeakRunner::Begin(const FVector& InOrigin, const std::vector<PlayPoint>& Round)
{
	Origin = InOrigin;
	Runner = PlayRunner(Round);
	Follower.Lose();
	if (const APawn* const Body = GetPawn())
	{
		SetControlRotation(FRotator(0.0, Body->GetActorRotation().Yaw, 0.0));
	}
}

void APeakRunner::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APeakCharacter* const Me = Cast<APeakCharacter>(GetPawn());
	if (!Me)
	{
		return;
	}
	if (!Me->IsActive() || Cheats::EnemiesStand)
	{
		Me->Intent = FPeakIntent();
		Neck.Stop();
		return;
	}
	const Vec3 Feet = Peak::ToCore(PeakPlaygroundDetail::FeetOf(*Me) - Origin);
	const FRotator Current = GetControlRotation();
	PlayWish Wish;
	if (!Runner.Empty())
	{
		Wish = Runner.Update(Feet, Current.Yaw, Me->IsClimbing(), DeltaSeconds);
	}
	else if (const APeakCharacter* const Player = Cast<APeakCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Wish = Follower.Update(Feet, Peak::ToCore(PeakPlaygroundDetail::FeetOf(*Player) - Origin), Current.Yaw);
	}
	if (Wish.Climbs)
	{
		LowWall Wall = Playground::Wall();
		Wall.Middle += Peak::ToCore(Origin);
		Me->Climb(Wall);
	}
	if (Me->IsClimbing())
	{
		Wish.Move = Playground::Wall().Way * 0.8;
	}

	// As APeakBot turns.
	const double Speed = Wish.Runs ? 240.0 : 140.0, Push = Wish.Runs ? 1500.0 : 500.0;
	double Yaw = 0.0, Pitch = 0.0;
	Neck.Step(FRotator::NormalizeAxis(Wish.YawDeg - Current.Yaw), FRotator::NormalizeAxis(Wish.PitchDeg - Current.Pitch), Speed, Push, DeltaSeconds, Yaw, Pitch);
	const FRotator Next(FRotator::NormalizeAxis(Current.Pitch) + Pitch, Current.Yaw + Yaw, 0.0);
	SetControlRotation(Next);
	Me->FaceRotation(Next, DeltaSeconds);

	const FVector Local = FRotator(0.0, Next.Yaw, 0.0).UnrotateVector(Peak::ToUnreal(Wish.Move));
	FPeakIntent Intent;
	Intent.Move = FVector2D(Local.X, Local.Y);
	Intent.bSprint = Wish.Runs;
	Intent.bAim = Intent.bGunUp = Wish.Aims;
	Intent.bAlert = Wish.Alert;
	Intent.bFaces = true;
	Intent.FaceYaw = Wish.YawDeg;
	Me->Intent = Intent;
}

// ---------------------------------------------------------------- the place

APeakPlayground::APeakPlayground()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Found(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Cube = Found.Object;
}

FVector APeakPlayground::Start() const
{
	return PeakPlaygroundDetail::Middle + Peak::ToUnreal(Playground::Start);
}

void APeakPlayground::Build()
{
	for (const PlayBox& Box : Playground::Boxes())
	{
		UStaticMeshComponent* const Part = NewObject<UStaticMeshComponent>(this);
		Part->SetupAttachment(RootComponent);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetStaticMesh(Cube);
		Part->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Surface"), FLinearColor(static_cast<float>(Box.Shade), static_cast<float>(Box.Shade), static_cast<float>(Box.Shade * 1.03))));
		Part->SetCollisionProfileName(TEXT("BlockAll"));
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetWorldTransform(FTransform(FQuat::Identity, PeakPlaygroundDetail::Middle + Peak::ToUnreal((Box.Low + Box.High) * 0.5), Peak::ToUnreal(Box.High - Box.Low) / 100.0));
		Part->RegisterComponent();
	}
	// Even light, so that every step can be seen, and shadows of two lamps to show whether a boot stands.
	for (int32 Index = 0; Index < 6; ++Index)
	{
		UPointLightComponent* const Lamp = NewObject<UPointLightComponent>(this);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetWorldLocation(PeakPlaygroundDetail::Middle + FVector((Index % 3 - 1) * 1150.0, Index < 3 ? -750.0 : 750.0, 620.0));
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(600.0f);
		Lamp->SetLightColor(FLinearColor(1.0f, 0.95f, 0.88f));
		Lamp->SetAttenuationRadius(2400.0f);
		Lamp->SetSourceRadius(12.0f);
		Lamp->SetCastShadows(Index == 1 || Index == 5);
		Lamp->RegisterComponent();
	}
	const int32 Count = static_cast<int32>(Playground::Rounds().size()) + 1;
	Men.SetNum(Count);
	GoneFor.Init(PeakPlaygroundDetail::ReplaceSeconds - 1.0, Count);
	Cheats::GameSpeed.Reset();
	Loads = 0.0;
}

void APeakPlayground::SendMan(int32 Index)
{
	APeakGameMode* const Mode = APeakGameMode::Get(this);
	const std::vector<std::vector<PlayPoint>> Rounds = Playground::Rounds();
	const bool bFollows = Index >= static_cast<int32>(Rounds.size());
	const std::vector<PlayPoint> Round = bFollows ? std::vector<PlayPoint>() : Rounds[static_cast<size_t>(Index)];
	const FVector Feet = PeakPlaygroundDetail::Middle + (bFollows ? FVector(-650.0, 250.0, 0.0) : Peak::ToUnreal(Round.back().At));
	APeakCharacter* const Man = Mode ? Mode->SpawnPerson(Feet, 0.0, 1) : nullptr;
	if (!Man)
	{
		return;
	}
	Man->Give(WeaponId::M4A1);
	Man->Equip(WeaponId::M4A1);
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (APeakRunner* const Mind = GetWorld()->SpawnActor<APeakRunner>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
	{
		Mind->Possess(Man);
		Mind->Begin(PeakPlaygroundDetail::Middle, Round);
	}
	Men[Index] = Man;
	GoneFor[Index] = 0.0;
}

void APeakPlayground::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(this), Cheats::GameSpeed.Now(), 0.001))
	{
		UGameplayStatics::SetGlobalTimeDilation(this, static_cast<float>(Cheats::GameSpeed.Now()));
	}
	// Nobody comes before the model can move him.
	Loads = FPeakBricks::Get() ? 0.0 : Loads + DeltaSeconds;
	const bool bLoading = Loads > 0.0 && Loads < PeakPlaygroundDetail::LoadSeconds;
	for (int32 Index = 0; Index < Men.Num() && !bLoading; ++Index)
	{
		const APeakCharacter* const Man = Men[Index];
		GoneFor[Index] = IsValid(Man) && Man->Body().Alive() && !Man->Body().Dying() ? 0.0 : GoneFor[Index] + DeltaSeconds;
		if (GoneFor[Index] >= PeakPlaygroundDetail::ReplaceSeconds)
		{
			SendMan(Index);
		}
	}
	// Whoever got over the edge comes back.
	APawn* const Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Player && Player->GetActorLocation().Z < PeakPlaygroundDetail::Middle.Z - 400.0)
	{
		Player->TeleportTo(Start() + FVector(0.0, 0.0, 100.0), Player->GetActorRotation());
		if (APeakCharacter* const Body = Cast<APeakCharacter>(Player))
		{
			Body->GetCharacterMovement()->Velocity = FVector::ZeroVector;
		}
	}
}

void APeakPlayground::NextMovement()
{
	MotionSwitches::Movement.Move(1);
}

void APeakPlayground::NextSpeed()
{
	const double Now = Cheats::GameSpeed;
	Cheats::GameSpeed.Set(Now > 0.9 ? 0.4 : Now > 0.3 ? 0.15 : 1.0);
}

FString APeakPlayground::Describe()
{
	FString Words = UTF8_TO_TCHAR(MotionSwitches::Movement.Text().c_str());
	if (!FPeakBricks::Get())
	{
		Words += Loads < PeakPlaygroundDetail::LoadSeconds ? TEXT(" (loading, the invaders come in a moment)") : TEXT(" (does not run here, so this is the old movement)");
	}
	if (Cheats::GameSpeed < 0.95)
	{
		Words += FString::Printf(TEXT(", %.0f%% speed"), Cheats::GameSpeed * 100.0);
	}
	return Words;
}

FString APeakPlayground::DescribeMan(const APeakCharacter& Man)
{
	if (Man.MovesByModel())
	{
		return TEXT("MotionBricks");
	}
	if (Man.IsClimbing())
	{
		return TEXT("old movement, climbing");
	}
	switch (Man.LacksModel())
	{
	case Mover::Lack::Waits: return TEXT("old movement, MotionBricks is asked");
	case Mover::Lack::Late: return TEXT("old movement, MotionBricks was too late");
	case Mover::Lack::Full: return TEXT("old movement, MotionBricks is busy");
	default: return TEXT("old movement");
	}
}
