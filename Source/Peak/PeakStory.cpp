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
#include "PeakFinale.h"
#include "PeakGameMode.h"
#include "PeakSound.h"
#include "PeakTypes.h"
#include "UObject/ConstructorHelpers.h"

using namespace PeakCore;

static TAutoConsoleVariable<int32> CVarPeakParty(TEXT("peak.Party"), 0, TEXT("1 opens with the party. Otherwise the story starts with waking up. -PeakParty on the command line does the same as 1."));

namespace PeakScript
{
constexpr double FlashSeconds = 0.13;
constexpr float FlashBrightness = 3.0f;
constexpr double CakeAt = 55.0;        // when Mara stops waiting for the player to find her
constexpr double Blast[3] = {1.6, 3.4, 5.2};
constexpr double CedarTilt[3] = {0.0, 5.0, 12.0};
constexpr double BlastsEnd = 6.6;
constexpr double PanicLead = 0.35;     // people are in full flight by the second flash
constexpr double SilenceSeconds = 7.0;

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
	Note = Prop(TEXT("Note"), FVector(15.0, 21.0, 0.5));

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
	Note->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Surface"), FLinearColor(0.8f, 0.78f, 0.7f)));
	const FVector Box = PeakScript::At(Places.Pistol) + FVector(0.0, 0.0, 38.0);
	Pistol->SetWorldLocationAndRotation(Box + FVector(0.0, -12.0, 1.6), FRotator(0.0, 35.0, 90.0));
	Note->SetWorldLocationAndRotation(Box + FVector(4.0, 16.0, 0.4), FRotator(0.0, -14.0, 0.0));

	if (Now != EPeakAct::Party)
	{
		Enter(EPeakAct::Silence);
		Say(TEXT("Your friend Mara's birthday. At midnight she had something to tell everyone."), 4.0);
		Say(TEXT("Then the lights went out."), 2.6);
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
	Mara = Game->SpawnPerson(Call, -90.0, 2);
	// Nobody steers around others, so people would block each other and the player in doorways.
	for (APeakCharacter* Guest : Guests)
	{
		Guest->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
	if (Mara)
	{
		Mara->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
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
		if (Mara)
		{
			// Through the door first, then to the far side of the table.
			const FVector Here = Mara->GetActorLocation();
			const FVector Inside = Door + FVector(0.0, -90.0, 0.0);
			const bool bOutside = Here.Y > Inside.Y + 30.0;
			const bool bLinedUp = FMath::Abs(Here.X - Door.X) < 30.0;
			const FVector Next = bOutside ? (bLinedUp ? Inside : FVector(Door.X, Here.Y, Here.Z)) : Cake + FVector(125.0, 0.0, 0.0);
			SendTo(*Mara, Next, Cake);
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

void APeakStory::TellNow(const TCHAR* Text, double Seconds)
{
	if (!Speech.IsEmpty() && Speech[0].Seconds < 2.5)
	{
		Speech.RemoveAt(0);
	}
	Speech.Insert({Seconds, FString(Text)}, 0);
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
		Say(TEXT("Friend: There you are! Mara was asking for you."), 4.5);
		Say(TEXT("Friend: She stepped out to make a call. That was a while ago."), 5.0);
		Goal = TEXT("Find Mara. Lean to look round the door.");
		break;

	case EPeakAct::Cake:
		Say(TEXT("Mara: Everybody, come here. The cake first, and at midnight I have something to tell you."), 7.0);
		Say(TEXT("Everyone: Happy birthday, dear Mara..."), 6.0);
		Say(TEXT("Mara: All right, all right. One, two..."), 3.0);
		Goal = TEXT("Join the others at the cake.");
		break;

	case EPeakAct::Dark:
		Game->Sound()->StopMusic();
		Game->City()->SetPower(false);
		NeighbourLamp->SetVisibility(false);
		NeighbourLight->SetIntensity(0.0f);
		Say(TEXT("(laughter, clapping)"), 2.5);
		Say(TEXT("Friend: How did you do that? The whole city!"), 3.0);
		Say(TEXT("Mara: That wasn't me."), 2.5);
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
		Game->Dismiss(Mara);
		Mara = nullptr;
		Game->City()->SetPower(true);
		Game->City()->SetAfterBlast(true);
		Game->Effects()->SetFiresBurning(true);
		Pistol->SetVisibility(true);
		Note->SetVisibility(true);
		SafePlace = PeakScript::At(Places.WakeUp);
		MovePlayer(SafePlace, PeakScript::YawTo(SafePlace, PeakScript::At(Places.Pistol)));
		break;

	case EPeakAct::Waking:
	{
		Say(TEXT("Radio: ...twenty-two found. One missing."), 5.0);
		Say(TEXT("Radio: Check the list again. Floor by floor."), 5.0);
		Goal = TEXT("Something is lying on the box over there.");
		const CityLayout& City = Game->City()->Layout();
		const std::vector<int> Path = City.FindPath(City.NearestNode(Places.Pistol), City.NearestNode(Places.MaraEnd)); // back to the party
		for (const int Index : Path)
		{
			const NavNode& Node = City.Nodes[static_cast<size_t>(Index)];
			Trail.Add(Peak::ToUnreal(Node.Position));
		}
		break;
	}

	case EPeakAct::Descent:
		Pistol->SetVisibility(false);
		Say(TEXT("A note from Mara: They think you're dead. Stay dead. I'm going back for the proof."), 7.0);
		Say(TEXT("There is blood on the floor. It isn't yours. It must be hers."), 5.0);
		Goal = TEXT("Find Mara. Follow the blood down.");
		Owned |= PeakScript::Bit(WeaponId::Glock17);
		LastHeld = WeaponId::Glock17;
		if (APeakCharacter* Player = FindPlayer())
		{
			Outfit(*Player);
			PistolRounds = Player->Weapon().Ammo();
		}
		Finale = GetWorld()->SpawnActor<APeakFinale>();
		if (Finale)
		{
			Finale->Begin(*Game, *this);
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
		switch (Finale ? Finale->Ending() : EPeakEnding::Alone)
		{
		case EPeakEnding::WithMara:
			Say(TEXT("Mara: Look. He's still at it."), 6.0);
			Say(TEXT("High up in Cedar, a lamp blinks. Two short, one long."), 7.0);
			Say(TEXT("They brought Tomas down at four in the morning. You told them about the certificate at five."), 9.0);
			break;
		case EPeakEnding::WithProof:
			Say(TEXT("By morning every paper has the reports, the invoices and the certificate."), 8.0);
			Say(TEXT("All of the names are in them. Yours too."), 7.0);
			Say(TEXT("Mara's is on another list."), 7.0);
			break;
		default:
			Say(TEXT("Radio: Floor thirty. Is the count complete?"), 6.0);
			Say(TEXT("The news calls it a gas explosion."), 6.0);
			Say(TEXT("Behind you a lamp blinks. Two short, one long. Nobody answers."), 8.0);
			break;
		}
		Say(TEXT("THE GUEST LIST          Enter or Share: play again"), 1.0e6);
		break;
	}
}

FString APeakStory::Prompt() const
{
	return Now == EPeakAct::Descent && Finale ? Finale->Offer() : FString();
}

void APeakStory::Use(APeakCharacter& Player)
{
	if (Now == EPeakAct::Descent && Finale)
	{
		Finale->Use(Player);
	}
}

bool APeakStory::TreatOther(const APeakCharacter& Player)
{
	return Now == EPeakAct::Descent && Finale && Finale->TreatMara(Player);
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
		if (Clock > 1.0 && FVector::Dist(Player->GetActorLocation(), Pistol->GetComponentLocation()) < 170.0)
		{
			Enter(EPeakAct::Descent);
		}
		break;

	case EPeakAct::Descent:
		UpdateDescent(*Player);
		if (Now == EPeakAct::Descent && Finale)
		{
			Finale->Advance(*Player, DeltaSeconds);
			if (Finale->Ending() != EPeakEnding::None)
			{
				Enter(EPeakAct::End);
			}
		}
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
	// Tomas says goodnight: two short, one long.
	const double Beat = FMath::Fmod(Clock, 5.0);
	const bool bLit = Beat < 0.35 || (Beat > 0.7 && Beat < 1.05) || (Beat > 1.4 && Beat < 3.4);
	NeighbourLamp->SetVisibility(bLit);
	NeighbourLight->SetIntensity(bLit ? 6.0f : 0.0f);

	if (!bOverheard && Mara && FVector::Dist(Player.GetActorLocation(), Mara->GetActorLocation()) < 430.0)
	{
		bOverheard = true;
		CallClock = Clock;
		Speech.Empty();
		Say(TEXT("Mara, on the phone: I have the test reports. For all three towers."), 5.0);
		Say(TEXT("Mara: No. At midnight. In front of everyone, so nobody can make it disappear."), 5.5);
		Say(TEXT("Mara: ...how do you know who is here tonight?"), 4.5);
		Goal.Empty();
	}
	if ((bOverheard && Clock > CallClock + 16.0) || (!bOverheard && Clock > PeakScript::CakeAt))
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
			if (Mara)
			{
				Mara->SetActorHiddenInGame(true);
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

	if (!bShotHeard && Player.IsActive() && Player.Weapon().Current() == WeaponId::Glock17 && Player.Weapon().Ammo() < PistolRounds)
	{
		bShotHeard = true;
		Say(TEXT("Radio: Shots. That is not one of ours. Count them again."), 5.0);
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
	if (Node.Where == Region::Birch && !bSeenCedar && Node.Storey == CityLayout::BurningStorey + 1)
	{
		Goal = TEXT("The stairs are burning. Cross into the tower that fell.");
	}
	else if (Node.Where == Region::Wreck && !bSeenCedar)
	{
		bSeenCedar = true;
		SafePlace = Peak::ToUnreal(Node.Position);
		Say(TEXT("Everything in here leans, and it is still moving."), 5.0);
		Goal = TEXT("Climb down through Cedar. The blood goes on.");
	}
	else if (Node.Where == Region::Alder && bSeenCedar && !bSeenAlder)
	{
		bSeenAlder = true;
		SafePlace = Peak::ToUnreal(Node.Position);
		Say(TEXT("You know this house. The party was one floor up."), 5.0);
		Goal = TEXT("The blood goes up to the party. The street is six floors down.");
	}
}

void APeakStory::LayBlood(const FVector& Player)
{
	// Only as far ahead as the player can see, so older stains are not used up.
	while (TrailLaid + 1 < Trail.Num() && FVector::Dist(Trail[TrailLaid], Player) < 1500.0)
	{
		const FVector From = Trail[TrailLaid], To = Trail[TrailLaid + 1];
		const int32 Drops = FMath::Max(1, FMath::RoundToInt32(FVector::Dist(From, To) / 85.0));
		// She loses more the further she gets.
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

FVector APeakStory::Checkpoint(double& OutYaw) const
{
	const CityLayout::Scene& Places = Game->City()->Layout().Places;
	if (Now < EPeakAct::Silence)
	{
		const FVector Start = PeakScript::At(Places.PartyStart);
		OutYaw = PeakScript::YawTo(Start, PeakScript::At(Places.PartyCentre));
		return Start;
	}
	OutYaw = PeakScript::YawTo(SafePlace, PeakScript::At(Now < EPeakAct::Descent ? Places.Pistol : Places.CedarPivot));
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
