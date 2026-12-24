#include "PeakStory.h"

#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/CityLayout.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "PeakCharacter.h"
#include "PeakCity.h"
#include "PeakEffects.h"
#include "PeakGameMode.h"
#include "PeakOpening.h"
#include "PeakSound.h"
#include "PeakTypes.h"
#include "UObject/ConstructorHelpers.h"

using namespace PeakCore;

static TAutoConsoleVariable<int32> CVarPeakParty(TEXT("peak.Party"), 0, TEXT("1 opens with the party. Otherwise the story starts with waking up. -PeakParty on the command line does the same as 1."));

namespace PeakScript
{
constexpr double FlashSeconds = 0.13;
constexpr float FlashBrightness = 3.0f;
constexpr double CakeAt = 55.0;        // when the host stops waiting for the player to find her
constexpr double Blast[3] = {1.6, 3.4, 5.2};
constexpr double CedarTilt[3] = {0.0, 5.0, 12.0};
constexpr double BlastsEnd = 6.6;
constexpr double PanicLead = 0.35;     // people are in full flight by the second flash
constexpr double SilenceSeconds = 7.0;
constexpr double CheckpointDrop = 5.0 * CityLayout::StoreyHeight; // never more floors than this to do again

static FVector At(const Vec3& Place) { return Peak::ToUnreal(Place); }
static uint32 Bit(WeaponId Weapon) { return 1u << static_cast<uint32>(Weapon); }
static double YawTo(const FVector& From, const FVector& To) { return (To - From).Rotation().Yaw; }
}

APeakStory::APeakStory()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	const auto Prop = [this](const TCHAR* Name, const FVector& Size)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetStaticMesh(Cube.Object);
		Mesh->SetRelativeScale3D(Size / 100.0);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Mesh->SetVisibility(false);
		return Mesh;
	};
	NeighbourLamp = Prop(TEXT("NeighbourLamp"), FVector(30.0, 34.0, 40.0));
	Pistol = Prop(TEXT("Pistol"), FVector(19.0, 3.0, 12.0));

	const auto Light = [this](const TCHAR* Name, float Radius, const FLinearColor& Color)
	{
		UPointLightComponent* Bulb = CreateDefaultSubobject<UPointLightComponent>(Name);
		Bulb->SetupAttachment(RootComponent);
		Bulb->SetMobility(EComponentMobility::Movable);
		Bulb->SetCastShadows(false);
		Bulb->SetIntensityUnits(ELightUnits::Candelas);
		Bulb->SetAttenuationRadius(Radius);
		Bulb->SetLightColor(Color);
		Bulb->SetIntensity(0.0f);
		return Bulb;
	};
	Flash = Light(TEXT("Flash"), 9000.0f, FLinearColor(1.0f, 0.93f, 0.82f));
	// Even light over the whole view: by the square of the distance, whatever is near would burn out.
	Flash->SetUseInverseSquaredFalloff(false);
	Flash->SetLightFalloffExponent(1.0f);
	NeighbourLight = Light(TEXT("NeighbourLight"), 900.0f, FLinearColor(1.0f, 0.62f, 0.3f));
}

void APeakStory::Attach(APeakGameMode& Mode)
{
	Game = &Mode;
	if (CVarPeakParty.GetValueOnGameThread() == 0 && !FParse::Param(FCommandLine::Get(), TEXT("PeakParty")))
	{
		Now = EPeakAct::Silence;
		Blackness = 1.0;
		SafePlace = PeakScript::At(Mode.City()->Layout().Places.WakeUp);
	}
}

void APeakStory::Begin()
{
	const CityLayout::Scene& Places = Game->City()->Layout().Places;
	NeighbourLamp->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Glow"), FLinearColor(3.0f, 1.7f, 0.7f)));
	NeighbourLamp->SetWorldLocation(PeakScript::At(Places.NeighbourLamp));
	NeighbourLight->SetWorldLocation(PeakScript::At(Places.NeighbourLamp) - FVector(60.0, 0.0, 0.0));
	Pistol->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Surface"), FLinearColor(0.02f, 0.02f, 0.022f)));
	Pistol->SetWorldLocationAndRotation(PeakScript::At(Places.Pistol) + FVector(0.0, 0.0, 1.6), FRotator(0.0, 35.0, 90.0)); // flat on the floor

	if (Now != EPeakAct::Party)
	{
		Enter(EPeakAct::Silence);
		Say(TEXT("The lights went out. Then the whole city shook."), 6.0);
		return;
	}
	Game->City()->SetAfterBlast(false);
	Game->Effects()->SetFiresBurning(false);
	PlaceGuests();
	Enter(EPeakAct::Party);
}

APeakCharacter* APeakStory::FindPlayer() const
{
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	return Controller ? Cast<APeakCharacter>(Controller->GetPawn()) : nullptr;
}

// ---------------------------------------------------------------- guests

void APeakStory::PlaceGuests()
{
	const CityLayout::Scene& Places = Game->City()->Layout().Places;
	const FVector Centre = PeakScript::At(Places.PartyCentre), Call = PeakScript::At(Places.PhoneCall);
	static const FVector2D Spots[] = {
		{-60.0, -130.0}, {60.0, -120.0}, {-430.0, 60.0}, {-350.0, 150.0}, {330.0, -330.0}, {250.0, -260.0}, {-140.0, 330.0}, {330.0, 230.0}};
	static const FVector2D Facing[] = {
		{60.0, -120.0}, {-60.0, -130.0}, {-350.0, 150.0}, {-430.0, 60.0}, {250.0, -260.0}, {330.0, -330.0}, {-60.0, 430.0}, {600.0, 230.0}};
	static_assert(UE_ARRAY_COUNT(Spots) == UE_ARRAY_COUNT(Facing), "everyone looks somewhere");
	for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Spots)); ++Index)
	{
		const FVector Feet = Centre + FVector(Spots[Index], 0.0);
		if (APeakCharacter* Guest = Game->SpawnPerson(Feet, PeakScript::YawTo(Feet, Centre + FVector(Facing[Index], 0.0)), 2))
		{
			Guests.Add(Guest);
		}
	}
	Host = Game->SpawnPerson(Call, -90.0, 2);
	// Nobody steers around others, so people would block each other and the player in doorways.
	for (APeakCharacter* Guest : Guests)
	{
		Guest->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
	if (Host)
	{
		Host->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
}

void APeakStory::SendTo(APeakCharacter& Person, const FVector& Target, const FVector& LookAt) const
{
	const FVector Here = Person.GetActorLocation();
	const bool bThere = FVector::Dist2D(Here, Target) < 20.0; // closer than any check on the way
	Person.SetActorRotation(FRotator(0.0, PeakScript::YawTo(Here, bThere ? LookAt : Target), 0.0));
	Person.Intent.Move = FVector2D(bThere ? 0.0 : 0.5, 0.0);
}

void APeakStory::UpdateGuests()
{
	const CityLayout::Scene& Places = Game->City()->Layout().Places;
	const FVector Cake = PeakScript::At(Places.Cake), Door = PeakScript::At(Places.Doorway);
	if (Now == EPeakAct::Cake || Now == EPeakAct::Dark)
	{
		if (Host)
		{
			// Through the door first, then to the far side of the table.
			const FVector Here = Host->GetActorLocation();
			const FVector Inside = Door + FVector(0.0, -90.0, 0.0);
			const bool bOutside = Here.Y > Inside.Y + 30.0;
			const bool bLinedUp = FMath::Abs(Here.X - Door.X) < 30.0;
			const FVector Next = bOutside ? (bLinedUp ? Inside : FVector(Door.X, Here.Y, Here.Z)) : Cake + FVector(125.0, 0.0, 0.0);
			SendTo(*Host, Next, Cake);
		}
		for (int32 Index = 0; Index < Guests.Num(); ++Index)
		{
			const double Angle = FMath::DegreesToRadians(-165.0 + 24.0 * Index);
			const double Far = Index % 2 == 0 ? 190.0 : 250.0;
			SendTo(*Guests[Index], Cake + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * Far, Cake);
		}
	}
}

void APeakStory::ScatterGuests()
{
	const FVector Centre = PeakScript::At(Game->City()->Layout().Places.PartyCentre);
	for (APeakCharacter* Guest : Guests)
	{
		const FVector Here = Guest->GetActorLocation();
		const FVector Away = (Centre + FVector(-900.0, FMath::FRandRange(-500.0, 500.0), 0.0) - Here).GetSafeNormal2D();
		Guest->SetActorRotation(Away.Rotation());
		Guest->Intent.Move = FVector2D(1.0, 0.0);
		Guest->Intent.bSprint = true;
		Guest->Intent.bCrouch = FMath::FRand() < 0.3f;
	}
}

// ---------------------------------------------------------------- speech

void APeakStory::Say(const TCHAR* Text, double Seconds)
{
	Speech.Add({Seconds, FString(Text)});
}

void APeakStory::UpdateSpeech(double DeltaSeconds)
{
	if (!Speech.IsEmpty())
	{
		Speech[0].Seconds -= DeltaSeconds;
		if (Speech[0].Seconds <= 0.0)
		{
			Speech.RemoveAt(0);
		}
	}
	Line = Speech.IsEmpty() ? FString() : Speech[0].Text;
}

// ---------------------------------------------------------------- acts

void APeakStory::Enter(EPeakAct Next)
{
	const CityLayout::Scene& Places = Game->City()->Layout().Places;
	Now = Next;
	Clock = 0.0;
	Speech.Empty();
	Goal.Empty();
	switch (Next)
	{
	case EPeakAct::Party:
		Game->Sound()->StartMusic(PeakScript::At(Places.PartyCentre) + FVector(0.0, 0.0, 120.0));
		NeighbourLamp->SetVisibility(true);
		Say(TEXT("Friend: There you are! It's almost time for the cake."), 4.5);
		Say(TEXT("Friend: Our host stepped out for a moment. Go and have a look, will you?"), 5.0);
		Goal = TEXT("Find the host. Lean to look round the door.");
		break;

	case EPeakAct::Cake:
		Say(TEXT("Host: Everybody, come here. Cake!"), 7.0);
		Say(TEXT("Everyone: Happy birthday to you..."), 6.0);
		Say(TEXT("Host: All right, all right. One, two..."), 3.0);
		Goal = TEXT("Join the others at the cake.");
		break;

	case EPeakAct::Dark:
		Game->Sound()->StopMusic();
		Game->City()->SetPower(false);
		NeighbourLamp->SetVisibility(false);
		NeighbourLight->SetIntensity(0.0f);
		Say(TEXT("(laughter, clapping)"), 2.5);
		Say(TEXT("Friend: How did you do that? The whole city!"), 3.0);
		Say(TEXT("Host: That wasn't me."), 2.5);
		break;

	case EPeakAct::Blasts:
	{
		// In the dark everybody ends up at the window, where Cedar's edge can be seen against the sky.
		const FVector Centre = PeakScript::At(Places.PartyCentre);
		Flash->SetWorldLocation(Centre + FVector(680.0, -1300.0, 500.0));
		MovePlayer(Centre + FVector(350.0, -20.0, 0.0), 0.0);
		static const FVector2D AtWindow[] = {{530.0, -160.0}, {490.0, -250.0}, {540.0, -40.0}, {430.0, 120.0}};
		for (int32 Index = 0; Index < FMath::Min(Guests.Num(), static_cast<int32>(UE_ARRAY_COUNT(AtWindow))); ++Index)
		{
			Guests[Index]->TeleportTo(Centre + FVector(AtWindow[Index], 93.0), FRotator(0.0, -30.0, 0.0), false, true);
			Guests[Index]->Intent.Move = FVector2D::ZeroVector;
		}
	}
		break;

	case EPeakAct::Silence:
		Flash->SetIntensity(0.0f);
		Game->Sound()->Ringing();
		for (APeakCharacter* Guest : Guests)
		{
			Game->Dismiss(Guest);
		}
		Guests.Empty();
		Game->Dismiss(Host);
		Host = nullptr;
		Game->City()->SetPower(true);
		Game->City()->SetAfterBlast(true);
		Game->Effects()->SetFiresBurning(true);
		Pistol->SetVisibility(true);
		SafePlace = PeakScript::At(Places.WakeUp);
		MovePlayer(SafePlace, PeakScript::YawTo(SafePlace, PeakScript::At(Places.Corner)));
		break;

	case EPeakAct::Waking:
	{
		Say(TEXT("Radio: Floor thirty, clear."), 4.0);
		Say(TEXT("Radio: Keep going down. Nobody leaves."), 5.0);
		Opening = GetWorld()->SpawnActor<APeakOpening>();
		if (Opening)
		{
			Opening->Begin(*Game, *this);
		}
		const CityLayout& City = Game->City()->Layout();
		const std::vector<int> Path = City.FindPath(City.NearestNode(Places.Pistol), City.NearestNode({0.0, 3000.0, 0.0}));
		for (const int Index : Path)
		{
			const NavNode& Node = City.Nodes[static_cast<size_t>(Index)];
			if (Node.Where == Region::Street)
			{
				break;
			}
			Trail.Add(Peak::ToUnreal(Node.Position));
		}
		break;
	}

	case EPeakAct::Descent:
		Pistol->SetVisibility(false);
		SafePlace = PeakScript::At(Places.Pistol);
		Owned |= PeakScript::Bit(WeaponId::Glock17);
		LastHeld = WeaponId::Glock17;
		if (APeakCharacter* Player = FindPlayer())
		{
			Outfit(*Player);
			if (Opening)
			{
				Opening->Armed(*Player);
			}
		}
		break;

	case EPeakAct::End:
		for (APeakCharacter* Person : TArray<TObjectPtr<APeakCharacter>>(Game->Characters()))
		{
			if (IsValid(Person) && Person->Team == 1)
			{
				if (AController* Mind = Person->GetController())
				{
					Mind->Destroy();
				}
				Game->Dismiss(Person); // nobody shoots into the last lines
			}
		}
		Say(TEXT("You're out."), 5.0);
		Say(TEXT("PEAK          Enter or Share: play again"), 1.0e6);
		break;
	}
}

void APeakStory::SkipParty()
{
	if (Game && CanSkip())
	{
		Game->Sound()->StopMusic();
		NeighbourLamp->SetVisibility(false);
		NeighbourLight->SetIntensity(0.0f);
		Enter(EPeakAct::Silence);
		Clock = PeakScript::SilenceSeconds - 1.5;
	}
}

void APeakStory::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APeakCharacter* Player = FindPlayer();
	if (!Game || !Player)
	{
		return;
	}
	const double Before = Clock;
	Clock += DeltaSeconds;
	UpdateSpeech(DeltaSeconds);
	if (Opening && Now != EPeakAct::End)
	{
		Opening->Advance(*Player, DeltaSeconds);
	}
	UpdateGuests();

	FlashLeft -= DeltaSeconds;
	Flash->SetIntensity(FlashLeft > 0.0 ? PeakScript::FlashBrightness : 0.0f);
	double Wanted = 0.0;

	switch (Now)
	{
	case EPeakAct::Party:
		UpdateParty(*Player);
		break;

	case EPeakAct::Cake:
		if (Clock > 16.0)
		{
			Enter(EPeakAct::Dark);
		}
		break;

	case EPeakAct::Dark:
		Wanted = 0.55;
		if (Passed(Before, 5.5) || Passed(Before, 7.1) || Passed(Before, 8.7))
		{
			Game->Sound()->Thud(Player->GetActorLocation() + FVector(1200.0, 0.0, -2200.0), 1.0f);
		}
		if (Passed(Before, 7.4))
		{
			Say(TEXT("Friend: ...what was that?"), 2.0);
		}
		if (Clock > 9.6)
		{
			Enter(EPeakAct::Blasts);
		}
		break;

	case EPeakAct::Blasts:
		UpdateBlasts(Before);
		Wanted = FlashLeft > 0.0 ? 0.0 : 0.985;
		if (Clock > PeakScript::BlastsEnd)
		{
			Enter(EPeakAct::Silence);
		}
		break;

	case EPeakAct::Silence:
		Wanted = 1.0;
		if (Clock > PeakScript::SilenceSeconds)
		{
			Enter(EPeakAct::Waking);
		}
		break;

	case EPeakAct::Waking:
		// The eyes open, close once more, and stay open.
		Wanted = Clock < 5.0 ? 0.5 + 0.5 * FMath::Cos(Clock * 2.2) * (1.0 - Clock / 5.0) - 0.1 * Clock : 0.0;
		if (Clock > 1.0 && FVector::Dist(Player->GetActorLocation(), Pistol->GetComponentLocation()) < 210.0) // the doorway is within reach, so nobody leaves without it
		{
			Enter(EPeakAct::Descent);
		}
		break;

	case EPeakAct::Descent:
		UpdateDescent(*Player);
		break;

	case EPeakAct::End:
		Wanted = 1.0;
		break;
	}
	Wanted = FMath::Clamp(Wanted, 0.0, 1.0);
	// Flashes cut in at once. Everything else fades.
	Blackness = Now == EPeakAct::Blasts || Now == EPeakAct::Silence ? Wanted : FMath::FInterpTo(Blackness, Wanted, static_cast<double>(DeltaSeconds), 5.0);
}

void APeakStory::UpdateParty(APeakCharacter& Player)
{
	// Somebody across the street plays with the light: two short, one long.
	const double Beat = FMath::Fmod(Clock, 5.0);
	const bool bLit = Beat < 0.35 || (Beat > 0.7 && Beat < 1.05) || (Beat > 1.4 && Beat < 3.4);
	NeighbourLamp->SetVisibility(bLit);
	NeighbourLight->SetIntensity(bLit ? 6.0f : 0.0f);

	if (!bOverheard && Host && FVector::Dist(Player.GetActorLocation(), Host->GetActorLocation()) < 430.0)
	{
		bOverheard = true;
		CallClock = Clock;
		Speech.Empty();
		Say(TEXT("Host: Is it time? I'm coming."), 3.0);
		Goal = TEXT("Go back to the others.");
	}
	if ((bOverheard && Clock > CallClock + 5.0) || (!bOverheard && Clock > PeakScript::CakeAt))
	{
		Enter(EPeakAct::Cake);
	}
}

void APeakStory::UpdateBlasts(double Before)
{
	if (Passed(Before, PeakScript::Blast[1] - PeakScript::PanicLead))
	{
		ScatterGuests();
	}
	for (int32 Index = 0; Index < 3; ++Index)
	{
		if (!Passed(Before, PeakScript::Blast[Index]))
		{
			continue;
		}
		// Everything moves in the dark, so each flash is one still picture.
		Game->City()->SetCedarTilt(PeakScript::CedarTilt[Index]);
		if (Index == 2)
		{
			for (APeakCharacter* Guest : Guests)
			{
				Guest->SetActorHiddenInGame(true);
			}
			if (Host)
			{
				Host->SetActorHiddenInGame(true);
			}
		}
		FlashLeft = PeakScript::FlashSeconds;
		// Everybody stares out of the window, the player too.
		if (APeakCharacter* Player = FindPlayer())
		{
			if (AController* Mind = Player->GetController())
			{
				Mind->SetControlRotation(FRotator(14.0, -26.0, 0.0));
			}
			Game->Sound()->Thud(Player->GetActorLocation() + FVector(700.0, 0.0, 0.0), 1.0f);
			if (Index > 0)
			{
				Game->Sound()->Groan(Player->GetActorLocation() + FVector(900.0, 0.0, 600.0), 1.0f);
			}
		}
	}
}

void APeakStory::UpdateDescent(APeakCharacter& Player)
{
	const CityLayout& City = Game->City()->Layout();
	const FVector Here = Player.GetActorLocation();
	LayBlood(Here);
	TakeWeapons(Player);
	if (Player.IsActive())
	{
		LastHeld = Player.HasWeapon(Player.Weapon().Current()) ? Player.Weapon().Current() : LastHeld;
	}

	if (Clock > NextGroan)
	{
		NextGroan = Clock + FMath::FRandRange(18.0, 45.0);
		Game->Sound()->Groan(FVector(600.0, 0.0, Here.Z + FMath::FRandRange(-800.0, 1200.0)), 0.8f);
	}

	const int32 Nearest = City.NearestNode(Peak::ToCore(Here - FVector(0.0, 0.0, 90.0)));
	if (Nearest < 0)
	{
		return;
	}
	const NavNode& Node = City.Nodes[static_cast<size_t>(Nearest)];
	if (FVector::Dist(Here, Peak::ToUnreal(Node.Position)) > 420.0)
	{
		return; // falling, or somewhere odd
	}
	const double FromAlder = FMath::Max(FMath::Abs(Here.X + 2430.0), FMath::Abs(Here.Y));
	if (Player.IsActive() && Node.Where == Region::Street && Here.Z < 250.0 && FromAlder > CityLayout::HalfWidth + 350.0)
	{
		Enter(EPeakAct::End);
		return;
	}
	const FVector Floor = Peak::ToUnreal(Node.Position);
	if (Player.IsActive() && Node.Where != Region::Bridge && SafePlace.Z - Floor.Z > PeakScript::CheckpointDrop)
	{
		SafePlace = Floor;
	}
	if (Node.Where == Region::Birch && !bSeenCedar && Node.Storey == CityLayout::BurningStorey + 1)
	{
		Goal = TEXT("The stairs are burning. Cross into the tower that fell.");
	}
	else if (Node.Where == Region::Wreck && !bSeenCedar)
	{
		bSeenCedar = true;
		SafePlace = Floor;
		Goal = TEXT("Climb down through the fallen tower.");
	}
	else if (Node.Where == Region::Alder && bSeenCedar && !bSeenAlder)
	{
		bSeenAlder = true;
		SafePlace = Floor;
		Goal = TEXT("Get down to the street. Six floors to go.");
	}
}

void APeakStory::LayBlood(const FVector& Player)
{
	// Only as far ahead as the player can see, so older stains are not used up.
	while (TrailLaid + 1 < Trail.Num() && FVector::Dist(Trail[TrailLaid], Player) < 1500.0)
	{
		const FVector From = Trail[TrailLaid], To = Trail[TrailLaid + 1];
		const int32 Drops = FMath::Max(1, FMath::RoundToInt32(FVector::Dist(From, To) / 85.0));
		// Whoever went this way loses more the further they get.
		const double Volume = FMath::Lerp(5.0, 14.0, static_cast<double>(TrailLaid) / Trail.Num());
		for (int32 Drop = 0; Drop < Drops; ++Drop)
		{
			const FVector Aside(FMath::FRandRange(-22.0, 22.0), FMath::FRandRange(-22.0, 22.0), 45.0);
			Game->Effects()->DripBlood(FMath::Lerp(From, To, static_cast<double>(Drop) / Drops) + Aside, Volume);
		}
		++TrailLaid;
	}
}

void APeakStory::TakeWeapons(APeakCharacter& Player)
{
	if (!Player.IsActive())
	{
		return;
	}
	for (const TObjectPtr<APeakCharacter>& Other : Game->Characters())
	{
		if (!IsValid(Other) || Other->Team != 1 || Other->IsActive() || FVector::Dist(Other->GetActorLocation(), Player.GetActorLocation()) > 150.0)
		{
			continue;
		}
		const WeaponId Found = Other->Weapon().Current();
		if (!(Owned & PeakScript::Bit(Found)))
		{
			Owned |= PeakScript::Bit(Found);
			Player.Give(Found);
			Say(*FString::Printf(TEXT("You take the %s."), ANSI_TO_TCHAR(GetWeapon(Found).Name)), 3.0);
		}
	}
}

void APeakStory::MovePlayer(const FVector& Feet, double Yaw)
{
	APeakCharacter* Player = FindPlayer();
	if (!Player)
	{
		return;
	}
	Player->GetCharacterMovement()->StopMovementImmediately();
	Player->SetActorLocation(Feet + FVector(0.0, 0.0, 93.0), false, nullptr, ETeleportType::TeleportPhysics);
	if (AController* Mind = Player->GetController())
	{
		Mind->SetControlRotation(FRotator(-12.0, Yaw, 0.0));
	}
}

bool APeakStory::EnemiesAllowed() const
{
	return Now == EPeakAct::Descent && Opening && Opening->IsQuietOver();
}

bool APeakStory::WalksSlowly() const
{
	return Now == EPeakAct::Waking && !(Opening && Opening->IsChase());
}

FVector APeakStory::Checkpoint(double& OutYaw) const
{
	const CityLayout::Scene& Places = Game->City()->Layout().Places;
	if (Now < EPeakAct::Silence)
	{
		const FVector Start = PeakScript::At(Places.PartyStart);
		OutYaw = PeakScript::YawTo(Start, PeakScript::At(Places.PartyCentre));
		return Start;
	}
	OutYaw = PeakScript::YawTo(SafePlace, PeakScript::At(Now < EPeakAct::Descent ? Places.Corner : Opening && Opening->IsOver() ? Places.CedarPivot : Places.AmbushDoor));
	return SafePlace;
}

void APeakStory::Outfit(APeakCharacter& Body) const
{
	Body.Disarm();
	for (int32 Index = 0; Index < static_cast<int32>(WeaponId::Count); ++Index)
	{
		if (Owned & PeakScript::Bit(static_cast<WeaponId>(Index)))
		{
			Body.Give(static_cast<WeaponId>(Index));
		}
	}
	Body.Equip(LastHeld);
}
