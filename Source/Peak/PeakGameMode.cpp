#include "PeakGameMode.h"

#include "Core/Fires.h"

#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "PeakBallistics.h"
#include "PeakBot.h"
#include "PeakCharacter.h"
#include "PeakCity.h"
#include "PeakEffects.h"
#include "PeakHud.h"
#include "PeakPlayerController.h"
#include "PeakPlayground.h"
#include "PeakSky.h"
#include "PeakSound.h"
#include "PeakStory.h"
#include "PeakTypes.h"

static TAutoConsoleVariable<int32> CVarPeakBots(TEXT("peak.Bots"), 4, TEXT("How many opponents are kept in play."));
static TAutoConsoleVariable<int32> CVarPeakStory(TEXT("peak.Story"), 1, TEXT("0 starts in the leaning tower with every weapon and no story. So does -PeakArena on the command line."));

namespace PeakGameModeDetail
{
constexpr double BodySeconds = 40.0; // time to walk over and take the weapon
constexpr double LeftBehindDistance = 6500.0;
constexpr double LeftBehindFloors = 3.6;
constexpr double PlayerRespawnSeconds = 5.0;
constexpr double BotReplaceSeconds = 4.0;
constexpr double StoryReplaceSeconds = 20.0; // a breather after a fight on the way down

template <typename ActorType>
ActorType* SpawnFixture(UWorld* World)
{
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<ActorType>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
}

/** The body is finished by hand so that its team is known in BeginPlay. */
APeakCharacter* SpawnBody(UWorld* World, UClass* Class, const FVector& Feet, double Yaw, int32 Team)
{
	const double HalfHeight = GetDefault<APeakCharacter>(Class)->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FTransform At(FRotator(0.0, Yaw, 0.0), Feet + FVector(0.0, 0.0, HalfHeight + 3.0));
	APeakCharacter* Body = World->SpawnActorDeferred<APeakCharacter>(
		Class, At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (Body)
	{
		Body->Team = Team;
		Body->FinishSpawning(At);
	}
	return Body;
}

double YawTowards(const FVector& From, const FVector& To)
{
	return (To - From).Rotation().Yaw;
}

/** The foot of the climb through the fallen tower. */
FVector WreckEntrance(const PeakCore::CityLayout& Layout)
{
	const PeakCore::NavNode* Lowest = nullptr;
	for (const PeakCore::NavNode& Node : Layout.Nodes)
	{
		if (Node.Where == PeakCore::Region::Wreck && (!Lowest || Node.Position.z < Lowest->Position.z))
		{
			Lowest = &Node;
		}
	}
	return Lowest ? Peak::ToUnreal(Lowest->Position) : FVector(1200.0, 0.0, 3600.0);
}

/** A random place on the lower storeys of the leaning tower. */
bool PickLeaningTower(const PeakCore::CityLayout& Layout, FVector& OutFeet)
{
	TArray<FVector> Places;
	for (const PeakCore::NavNode& Node : Layout.Nodes)
	{
		if (Node.Where == PeakCore::Region::Wreck && Node.Storey >= 9 && Node.Storey <= 12)
		{
			Places.Add(Peak::ToUnreal(Node.Position));
		}
	}
	if (Places.IsEmpty())
	{
		return false;
	}
	OutFeet = Places[FMath::RandRange(0, Places.Num() - 1)];
	return true;
}
}

APeakGameMode::APeakGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = APeakCharacter::StaticClass();
	PlayerControllerClass = APeakPlayerController::StaticClass();
	HUDClass = APeakHud::StaticClass();
}

APeakGameMode* APeakGameMode::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetAuthGameMode<APeakGameMode>() : nullptr;
}

void APeakGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	// The player is spawned before BeginPlay and needs a floor by then.
	UWorld* World = GetWorld();
	PeakGameModeDetail::SpawnFixture<APeakSky>(World);
	CityActor = PeakGameModeDetail::SpawnFixture<APeakCity>(World);
	if (CityActor)
	{
		CityActor->Build();
	}
	EffectsActor = PeakGameModeDetail::SpawnFixture<APeakEffects>(World);
	if (CityActor && EffectsActor)
	{
		for (const PeakCore::Fire& Fire : CityActor->Layout().Fires)
		{
			EffectsActor->AddFire(CityActor->Layout(), Fire);
		}
	}
	BallisticsActor = PeakGameModeDetail::SpawnFixture<APeakBallistics>(World);
	SoundActor = PeakGameModeDetail::SpawnFixture<APeakSound>(World);
	if (FParse::Param(FCommandLine::Get(), TEXT("PeakPlayground")))
	{
		PlaygroundActor = PeakGameModeDetail::SpawnFixture<APeakPlayground>(World);
		PlaygroundActor->Build();
	}
	else if (CVarPeakStory.GetValueOnGameThread() != 0 && !FParse::Param(FCommandLine::Get(), TEXT("PeakArena")))
	{
		StoryActor = PeakGameModeDetail::SpawnFixture<APeakStory>(World);
		StoryActor->Attach(*this);
	}
}

void APeakGameMode::StartPlay()
{
	Super::StartPlay();
	if (StoryActor && CityActor && EffectsActor && SoundActor)
	{
		StoryActor->Begin(); // opponents come when it is time for them
	}
	else if (!PlaygroundActor)
	{
		const int32 Wanted = CVarPeakBots.GetValueOnGameThread();
		for (int32 Index = 0; Index < Wanted; ++Index)
		{
			SpawnBot();
		}
	}
#if WITH_EDITOR
	// Without a packaged game Unreal prepares a material when it is first seen, so the first shot had no flame.
	if (FApp::CanEverRender())
	{
		const double From = FPlatformTime::Seconds();
		UMaterialInterface::SubmitRemainingJobsForWorld(GetWorld(), EMaterialShaderPrecompileMode::Synchronous);
		UE_LOG(LogTemp, Display, TEXT("Materials ready after %.1f s"), FPlatformTime::Seconds() - From);
	}
#endif
}

void APeakGameMode::Register(APeakCharacter* Character)
{
	if (Character)
	{
		Everyone.AddUnique(Character);
	}
}

void APeakGameMode::Unregister(APeakCharacter* Character)
{
	Everyone.Remove(Character);
	DeadSince.Remove(Character);
	Posts.Remove(Character);
}

void APeakGameMode::RestartPlayer(AController* NewPlayer)
{
	if (!NewPlayer || NewPlayer->IsPendingKillPending() || !CityActor)
	{
		return;
	}
	const PeakCore::CityLayout& Layout = CityActor->Layout();
	APawn* OldPawn = NewPlayer->GetPawn();
	FVector Feet;
	double StoryYaw = 0.0;
	if (StoryActor)
	{
		Feet = StoryActor->Checkpoint(StoryYaw);
	}
	else if (PlaygroundActor)
	{
		Feet = PlaygroundActor->Start();
	}
	if (OldPawn)
	{
		if (!StoryActor && !PlaygroundActor)
		{
			Feet = PickSpawn(OldPawn->GetActorLocation(), 2000.0, 8000.0);
		}
		NewPlayer->UnPossess();
		// A corpse stays where it fell. A living body without a mind would only be in the way.
		APeakCharacter* OldBody = Cast<APeakCharacter>(OldPawn);
		if (!OldBody || (OldBody->Body().Alive() && !OldBody->Body().Dying()))
		{
			Unregister(OldBody);
			OldPawn->Destroy();
		}
	}
	else if (!StoryActor && !PlaygroundActor && !PeakGameModeDetail::PickLeaningTower(Layout, Feet))
	{
		Feet = PickSpawn(FVector::ZeroVector, 0.0, 1.0e6);
	}

	const double Yaw = StoryActor || PlaygroundActor ? StoryYaw : PeakGameModeDetail::YawTowards(Feet, PeakGameModeDetail::WreckEntrance(Layout));
	// The stock spawn refuses to place a pawn that touches anything, so the body is made here and handed over.
	APeakCharacter* Body = PeakGameModeDetail::SpawnBody(GetWorld(), APeakCharacter::StaticClass(), Feet, Yaw, 0);
	if (Body)
	{
		Register(Body);
		if (StoryActor)
		{
			StoryActor->Outfit(*Body);
		}
		NewPlayer->SetPawn(Body);
		RestartPlayerAtTransform(NewPlayer, Body->GetActorTransform());
		if (OldPawn && GEngine)
		{
			GEngine->ForceGarbageCollection(false); // a long frame that nobody notices now, see DefaultEngine.ini
		}
	}
}

APeakCharacter* APeakGameMode::SpawnPerson(const FVector& Feet, double Yaw, int32 Team)
{
	APeakCharacter* Body = PeakGameModeDetail::SpawnBody(GetWorld(), APeakCharacter::StaticClass(), Feet, Yaw, Team);
	if (Body)
	{
		Register(Body);
		Body->Disarm();
	}
	return Body;
}

void APeakGameMode::Dismiss(APeakCharacter* Character)
{
	if (IsValid(Character))
	{
		Unregister(Character);
		Character->Destroy();
	}
}

APeakCharacter* APeakGameMode::SpawnCrew(const FVector& Feet, double Yaw, PeakCore::WeaponId Weapon)
{
	APeakCharacter* Body = PeakGameModeDetail::SpawnBody(GetWorld(), APeakCharacter::StaticClass(), Feet, Yaw, 1);
	if (!Body)
	{
		return nullptr;
	}
	Register(Body);
	Body->Equip(Weapon);
	if (APeakBot* Mind = PeakGameModeDetail::SpawnFixture<APeakBot>(GetWorld()))
	{
		Mind->Possess(Body);
	}
	return Body;
}

APeakCharacter* APeakGameMode::SpawnPost(const PeakCore::CrewPost& Post)
{
	if (CVarPeakBots.GetValueOnGameThread() <= 0)
	{
		return nullptr;
	}
	const FVector Feet = Peak::ToUnreal(Post.Feet);
	APeakCharacter* Body = SpawnCrew(Feet, PeakGameModeDetail::YawTowards(Feet, Peak::ToUnreal(Post.LookAt)), Post.Gun);
	if (Body)
	{
		Posts.Add(Body, Post);
	}
	return Body;
}

const PeakCore::CrewPost* APeakGameMode::PostOf(APeakCharacter* Body) const
{
	return Posts.Find(Body);
}

APeakCharacter* APeakGameMode::FindPlayer() const
{
	const APlayerController* Controls = GetWorld()->GetFirstPlayerController();
	return Controls ? Cast<APeakCharacter>(Controls->GetPawn()) : nullptr;
}

bool APeakGameMode::MayAppear(const FVector& Feet, double Distance, bool bInView) const
{
	const APeakCharacter* Player = FindPlayer();
	if (!Player || FVector::Dist(Player->GetActorLocation(), Feet) < Distance)
	{
		return false;
	}
	if (bInView)
	{
		return true;
	}
	const FVector Eye = Player->EyeLocation();
	return !APeakBot::ClearLine(GetWorld(), Eye, Feet + FVector(0.0, 0.0, 165.0), Player)
		&& !APeakBot::ClearLine(GetWorld(), Eye, Feet + FVector(0.0, 0.0, 60.0), Player);
}

void APeakGameMode::ClearCrew(bool bOnlyUnseen)
{
	const APeakCharacter* Player = FindPlayer();
	TArray<APeakCharacter*> Leaving; // clearing changes the list
	for (const TObjectPtr<APeakCharacter>& Character : Everyone)
	{
		if (IsValid(Character) && Character->Team == 1 && Character->Body().Alive()
			&& !(bOnlyUnseen && Player && APeakBot::ClearLine(GetWorld(), Player->EyeLocation(), Character->ChestLocation(), Player, Character.Get())))
		{
			Leaving.Add(Character.Get());
		}
	}
	for (APeakCharacter* Character : Leaving)
	{
		AController* Mind = Character->GetController();
		Dismiss(Character);
		if (IsValid(Mind))
		{
			Mind->Destroy();
		}
	}
}

void APeakGameMode::SpawnBot()
{
	if (!CityActor)
	{
		return;
	}
	FVector Player(0.0, 0.0, 8.0 * PeakCore::CityLayout::StoreyHeight);
	for (const TObjectPtr<APeakCharacter>& Character : Everyone)
	{
		if (IsValid(Character) && Character->Team == 0)
		{
			Player = Character->GetActorLocation(); // the newest one is last, so an old corpse does not count
		}
	}
	const FVector Feet = PickSpawn(Player, 1500.0, 6000.0);
	const PeakCore::WeaponId Any = static_cast<PeakCore::WeaponId>(FMath::RandRange(0, static_cast<int32>(PeakCore::WeaponId::Count) - 1));
	SpawnCrew(Feet, FMath::FRandRange(-180.0, 180.0), StoryActor ? StoryActor->WandererGun() : Any);
}

FVector APeakGameMode::PickSpawn(const FVector& Avoid, double MinDistance, double MaxDistance) const
{
	const std::vector<PeakCore::NavNode>& Nodes = CityActor->Layout().Nodes;
	if (Nodes.empty())
	{
		return Avoid;
	}
	const UWorld* World = GetWorld();
	const auto IsTaken = [this, World](const FVector& Feet)
	{
		for (const TObjectPtr<APeakCharacter>& Character : Everyone)
		{
			if (!IsValid(Character) || !Character->Body().Alive())
			{
				continue;
			}
			if (FVector::DistSquared(Character->GetActorLocation(), Feet) < FMath::Square(400.0))
			{
				return true;
			}
			// Nobody may see a person appear, whichever way they happen to look.
			const FVector Eye = Character->EyeLocation();
			if (APeakBot::ClearLine(World, Eye, Feet + FVector(0.0, 0.0, 165.0), Character.Get())
				|| APeakBot::ClearLine(World, Eye, Feet + FVector(0.0, 0.0, 60.0), Character.Get()))
			{
				return true;
			}
		}
		return false;
	};

	// Give up the preferences one at a time: first the height, then the distance.
	const double Rise = 3.0 * PeakCore::CityLayout::StoreyHeight + 100.0;
	for (int32 Pass = 0; Pass < 3; ++Pass)
	{
		int32 Checks = 0;
		for (int32 Try = 0; Try < 1500 && Checks < 60; ++Try)
		{
			const FVector Feet = Peak::ToUnreal(Nodes[static_cast<size_t>(FMath::RandRange(0, static_cast<int32>(Nodes.size()) - 1))].Position);
			const double Distance = FVector::Dist(Feet, Avoid);
			if (Distance < MinDistance || (Pass < 2 && Distance > MaxDistance) || (Pass == 0 && FMath::Abs(Feet.Z - Avoid.Z) > Rise))
			{
				continue;
			}
			++Checks;
			if (!IsTaken(Feet))
			{
				return Feet;
			}
		}
	}
	// Practically unreachable: the far end of the city is always out of sight.
	FVector Farthest = Avoid;
	for (const PeakCore::NavNode& Node : Nodes)
	{
		const FVector Feet = Peak::ToUnreal(Node.Position);
		if (FVector::DistSquared(Feet, Avoid) > FVector::DistSquared(Farthest, Avoid))
		{
			Farthest = Feet;
		}
	}
	return Farthest;
}

bool APeakGameMode::IsLeftBehind(const APeakCharacter& Bot) const
{
	const APeakBot* Mind = Cast<APeakBot>(Bot.GetController());
	const APeakCharacter* Player = FindPlayer();
	if (!StoryActor || !Mind || !Player || !Player->IsActive() || Mind->GetMood() != PeakCore::CrewMood::Searching)
	{
		return false;
	}
	const FVector Gap = Bot.GetActorLocation() - Player->GetActorLocation();
	const bool bFar = Gap.Size() > PeakGameModeDetail::LeftBehindDistance || FMath::Abs(Gap.Z) > PeakGameModeDetail::LeftBehindFloors * PeakCore::CityLayout::StoreyHeight;
	return bFar && !APeakBot::ClearLine(GetWorld(), Player->EyeLocation(), Bot.ChestLocation(), Player, &Bot);
}

void APeakGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = GetWorld()->GetTimeSeconds();

	// Spawning and clearing change the list, so the loop only decides.
	TArray<APeakCharacter*> Expired;
	TArray<AController*> Waiting;
	int32 Bots = 0;
	const double ReplaceSeconds = StoryActor ? PeakGameModeDetail::StoryReplaceSeconds : PeakGameModeDetail::BotReplaceSeconds;
	Everyone.RemoveAll([](const TObjectPtr<APeakCharacter>& Character) { return !IsValid(Character); });
	const bool bLookBehind = Now >= NextLookBehind;
	NextLookBehind = bLookBehind ? Now + 0.25 : NextLookBehind;
	for (const TObjectPtr<APeakCharacter>& Character : Everyone)
	{
		double DeadFor = 0.0;
		if (bLookBehind && Character->Team == 1 && Character->Body().Alive() && IsLeftBehind(*Character))
		{
			Expired.Add(Character.Get());
			continue;
		}
		if (!Character->Body().Alive() || Character->Body().Dying()) // unconscious people may still wake up, these will not
		{
			if (const double* Since = DeadSince.Find(Character.Get()))
			{
				DeadFor = Now - *Since;
			}
			else
			{
				DeadSince.Add(Character.Get(), Now);
				const APeakCharacter* Killer = Character->LastAttacker.Get();
				if (Character->Team == 0)
				{
					const FVector Feet = Character->GetActorLocation();
					UE_LOG(LogTemp, Display, TEXT("Peak: the player dies at %s, %d wounds, cause %d, last hit from %.0f cm"), *Feet.ToCompactString(),
						static_cast<int32>(Character->Body().Wounds().size()), static_cast<int32>(Character->Body().Death()), Killer ? FVector::Dist(Feet, Killer->GetActorLocation()) : -1.0);
				}
				KillCount += Character->Team == 1 && Killer && Killer->Team == 0 ? 1 : 0;
			}
		}
		Bots += Character->Team == 1 && DeadFor < ReplaceSeconds ? 1 : 0;
		if (DeadFor > PeakGameModeDetail::PlayerRespawnSeconds && Cast<APlayerController>(Character->GetController()))
		{
			Waiting.Add(Character->GetController());
		}
		else if (DeadFor > PeakGameModeDetail::BodySeconds && Character->Team != 2) // the story's dead stay where they are
		{
			Expired.Add(Character.Get());
		}
	}

	for (APeakCharacter* Corpse : Expired)
	{
		AController* Mind = Corpse->GetController();
		Unregister(Corpse);
		Corpse->Destroy();
		if (IsValid(Mind))
		{
			Mind->Destroy();
		}
	}
	for (AController* Player : Waiting)
	{
		RestartPlayer(Player);
	}
	const int32 Most = CVarPeakBots.GetValueOnGameThread();
	if (!PlaygroundActor && (!StoryActor || StoryActor->EnemiesAllowed()) && Bots < (StoryActor ? FMath::Min(Most, StoryActor->Wanderers()) : Most))
	{
		SpawnBot(); // one a frame is enough
	}
	LogSeconds += DeltaSeconds;
	++LogFrames;
	if (LogSeconds >= 30.0)
	{
		UE_LOG(LogTemp, Display, TEXT("Peak: %.0f frames a second, %d enemies in play, %d kills"), LogFrames / LogSeconds, Bots, KillCount);
		LogSeconds = 0.0;
		LogFrames = 0;
	}
}
