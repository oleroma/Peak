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

// Laying them out while guns never run dry would promise something that is not so.
static TAutoConsoleVariable<int32> CVarPeakSupplies(TEXT("peak.Supplies"), 0, TEXT("1 lays out cartridges and bandages. For when reloading and bandaging take from the story's bag."));
static TAutoConsoleVariable<int32> CVarPeakParty(TEXT("peak.Party"), 0, TEXT("1 opens with the party. Otherwise the story starts with waking up. -PeakParty on the command line does the same as 1."));

static TAutoConsoleVariable<int32> CVarPeakTitle(TEXT("peak.Title"), 1, TEXT("0 starts without the start screen. So does -PeakNoTitle on the command line, for tests that play by themselves."));

namespace PeakScript
{
static bool bSkipTitleNext = false; // survives loading the level again
constexpr double RiseFrom = 1.2, RiseTo = 4.4; // seconds of waking up
constexpr double FlashSeconds = 0.13;
constexpr float FlashBrightness = 3.0f;
constexpr double CakeAt = 55.0;        // when the host stops waiting for the player to find her
constexpr double Blast[3] = {1.6, 3.4, 5.2};
constexpr double CedarTilt[3] = {0.0, 5.0, 12.0};
constexpr double BlastsEnd = 6.6;
constexpr double PanicLead = 0.35;     // people are in full flight by the second flash
constexpr double SilenceSeconds = 4.6; // long enough for one line
constexpr double CrewAhead = 1500.0;   // they are in their places before the player comes down the stairs
constexpr double CrewNear = 600.0;     // and never appear closer than this
constexpr int32 CrewAlive = 6;         // more than this at once is no fight any more
constexpr double ReachAcross = 130.0;  // to pick something up
constexpr double StreetQuiet = 1500.0; // from the end of the way
constexpr double StreetEnd = 350.0;
constexpr double StreetFar = 5500.0;   // walked in the street. Whoever takes another direction gets away too
constexpr double DarkAfter = 2.5;
constexpr double LastSeconds = 7.0;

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
	bAtTitle = CVarPeakTitle.GetValueOnGameThread() != 0 && !PeakScript::bSkipTitleNext && !FParse::Param(FCommandLine::Get(), TEXT("PeakNoTitle"));
	PeakScript::bSkipTitleNext = false;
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
	Pistol->SetWorldLocationAndRotation(PeakScript::At(Places.Pistol) + FVector(0.0, 0.0, 1.6), FRotator(0.0, Peak::Heading(Places.Top, 35.0), 90.0)); // flat on the floor
	LayOutFinds();
	for (int32 Stop = 0; Stop < static_cast<int32>(Way().size()); ++Stop)
	{
		for (int32 Index = 0; Index < static_cast<int32>(Way()[static_cast<size_t>(Stop)].Crew.size()); ++Index)
		{
			FPost Post;
			Post.Stop = Stop;
			Post.Index = Index;
			Posts.Add(Post);
		}
	}

	if (bAtTitle)
	{
		Game->City()->SetAfterBlast(true);
		Game->Effects()->SetFiresBurning(true);
		bBlastShown = true;
		return;
	}
	Start();
}

void APeakStory::SkipTitleOnce(bool bSkip)
{
	PeakScript::bSkipTitleNext = bSkip;
}

double APeakStory::Lying() const
{
	if (bAtTitle || Now < EPeakAct::Silence || Now > EPeakAct::Waking || Score.Deaths > 0)
	{
		return 0.0;
	}
	return Now == EPeakAct::Silence ? 1.0 : 1.0 - FMath::SmoothStep(PeakScript::RiseFrom, PeakScript::RiseTo, Clock);
}

void APeakStory::Start()
{
	bAtTitle = false;
	if (Now != EPeakAct::Party)
	{
		Enter(EPeakAct::Silence);
		Say(TEXT("The lights went out. Then the whole city shook."), 4.0);
		return;
	}
	bBlastShown = false;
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
		const FVector Feet = Centre + Peak::Along(Places.Party, FVector(Spots[Index], 0.0));
		if (APeakCharacter* Guest = Game->SpawnPerson(Feet, PeakScript::YawTo(Feet, Centre + Peak::Along(Places.Party, FVector(Facing[Index], 0.0))), 2))
		{
			Guests.Add(Guest);
		}
	}
	Host = Game->SpawnPerson(Call, Peak::Heading(Places.Party, -90.0), 2);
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
			const Vec3 Here = Places.Party.ToLocal(Peak::ToCore(Host->GetActorLocation())), Way = Places.Party.ToLocal(Places.Doorway);
			const bool bOutside = Here.y > Way.y - 60.0;
			const bool bLinedUp = FMath::Abs(Here.x - Way.x) < 30.0;
			const FVector Next = bOutside ? (bLinedUp ? Door + Peak::Along(Places.Party, FVector(0.0, -90.0, 0.0)) : Peak::ToUnreal(Places.Party.ToWorld({Way.x, Here.y, Here.z})))
				: Cake + Peak::Along(Places.Party, FVector(125.0, 0.0, 0.0));
			SendTo(*Host, Next, Cake);
		}
		for (int32 Index = 0; Index < Guests.Num(); ++Index)
		{
			const double Angle = FMath::DegreesToRadians(-165.0 + 24.0 * Index);
			const double Far = Index % 2 == 0 ? 190.0 : 250.0;
			SendTo(*Guests[Index], Cake + Peak::Along(Places.Party, FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0)) * Far, Cake);
		}
	}
}

void APeakStory::ScatterGuests()
{
	const CityLayout::Scene& Places = Game->City()->Layout().Places;
	const FVector Centre = PeakScript::At(Places.PartyCentre);
	for (APeakCharacter* Guest : Guests)
	{
		const FVector Here = Guest->GetActorLocation();
		const FVector Away = (Centre + Peak::Along(Places.Party, FVector(-900.0, FMath::FRandRange(-500.0, 500.0), 0.0)) - Here).GetSafeNormal2D();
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
	Advice.Empty();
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
		Flash->SetWorldLocation(Centre + Peak::Along(Places.Party, FVector(680.0, -1300.0, 500.0)));
		MovePlayer(Centre + Peak::Along(Places.Party, FVector(350.0, -20.0, 0.0)), Peak::Heading(Places.Party, 0.0));
		static const FVector2D AtWindow[] = {{530.0, -160.0}, {490.0, -250.0}, {540.0, -40.0}, {430.0, 120.0}};
		for (int32 Index = 0; Index < FMath::Min(Guests.Num(), static_cast<int32>(UE_ARRAY_COUNT(AtWindow))); ++Index)
		{
			Guests[Index]->TeleportTo(Centre + Peak::Along(Places.Party, FVector(AtWindow[Index], 93.0)), FRotator(0.0, Peak::Heading(Places.Party, -30.0), 0.0), false, true);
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
		if (!bBlastShown)
		{
			Game->City()->SetPower(true);
			Game->City()->SetAfterBlast(true);
			Game->Effects()->SetFiresBurning(true);
		}
		Pistol->SetVisibility(true);
		SafePlace = PeakScript::At(Places.WakeUp);
		MovePlayer(SafePlace, PeakScript::YawTo(SafePlace, PeakScript::At(Places.Corner)));
		break;

	case EPeakAct::Waking:
	{
		Opening = GetWorld()->SpawnActor<APeakOpening>();
		if (Opening)
		{
			Opening->Begin(*Game, *this);
		}
		PlanTrail();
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
		Game->ClearCrew(false); // nobody shoots into the last screen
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
	if (!Game || !Player || bAtTitle)
	{
		return;
	}
	AdviceLeft -= DeltaSeconds;
	if (AdviceLeft <= 0.0)
	{
		Advice.Empty();
	}
	const double Before = Clock;
	Clock += DeltaSeconds;
	UpdateSpeech(DeltaSeconds);
	if (Now == EPeakAct::Waking || Now == EPeakAct::Descent)
	{
		Score.Seconds += DeltaSeconds;
		if (LastPlayer.Get() != Player)
		{
			const bool bFirst = LastPlayer.IsExplicitlyNull();
			LastPlayer = Player;
			if (!bFirst)
			{
				StartAgain();
			}
		}
	}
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
		UpdateDescent(*Player, DeltaSeconds);
		Wanted = (QuietFor - PeakScript::DarkAfter) / (PeakScript::LastSeconds - PeakScript::DarkAfter - 1.0);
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
				Mind->SetControlRotation(FRotator(14.0, Peak::Heading(Game->City()->Layout().Places.Party, -26.0), 0.0));
			}
			Game->Sound()->Thud(Player->GetActorLocation() + FVector(700.0, 0.0, 0.0), 1.0f);
			if (Index > 0)
			{
				Game->Sound()->Groan(Player->GetActorLocation() + FVector(900.0, 0.0, 600.0), 1.0f);
			}
		}
	}
}

void APeakStory::UpdateDescent(APeakCharacter& Player, double DeltaSeconds)
{
	const CityLayout& City = Game->City()->Layout();
	const FVector Here = Player.GetActorLocation();
	LayBlood(Here);
	TakeWeapons(Player);
	TakeFinds(Player);
	Count(Player);
	if (Player.IsActive())
	{
		LastHeld = Player.HasWeapon(Player.Weapon().Current()) ? Player.Weapon().Current() : LastHeld;
	}

	const bool bInStreet = Reached >= 0 && Reached == static_cast<int32>(Way().size()) - 1;
	if (Clock > NextGroan && !bInStreet)
	{
		NextGroan = Clock + FMath::FRandRange(18.0, 45.0);
		Game->Sound()->Groan(FVector(-600.0, -600.0, Here.Z + FMath::FRandRange(-800.0, 1200.0)), 0.8f);
	}
	if (!Opening || !Opening->IsOver())
	{
		return; // the opening has its own goals, people and place to start again
	}

	SendCrew(Player);
	if (bInStreet)
	{
		UpdateLastSteps(Player, DeltaSeconds);
		if (Now != EPeakAct::Descent)
		{
			return;
		}
	}
	const int32 Nearest = City.NearestNode(Peak::ToCore(Here - FVector(0.0, 0.0, 90.0)));
	if (Nearest < 0 || !Player.IsActive())
	{
		return;
	}
	const NavNode& Node = City.Nodes[static_cast<size_t>(Nearest)];
	if (FVector::Dist(Here, Peak::ToUnreal(Node.Position)) > 420.0)
	{
		return; // falling, or somewhere odd
	}
	Where = Node.Where;
	Storey = Node.Storey;
	const int32 Next = ReachedStop(Way(), Reached, Where, Storey);
	if (Next != Reached)
	{
		Arrive(Next);
	}
}

const std::vector<WayStop>& APeakStory::Way() const
{
	return Game->City()->Layout().Way;
}

void APeakStory::Arrive(int32 Next)
{
	const WayStop& Stop = Way()[static_cast<size_t>(Next)];
	Reached = Next;
	SafePlace = PeakScript::At(Stop.Arrive);
	Goal = ANSI_TO_TCHAR(Stop.Goal);
	BagAtCheckpoint = Bag;
	for (FFind& Find : Finds)
	{
		Find.bKept = Find.bTaken;
	}
	NextCrew = 0.0;
}

void APeakStory::SendCrew(const APeakCharacter& Player)
{
	if (Clock < NextCrew || bLastSteps || !Player.IsActive())
	{
		return;
	}
	NextCrew = Clock + 0.25;
	// Whoever has just come back finds the guards of this place where they waited, also those in plain view. Later on
	// nobody appears out of thin air.
	const bool bJustBack = bCameBack && Player.GetGameTimeSinceCreation() < 1.0f;
	int32 Alive = 0;
	for (const TObjectPtr<APeakCharacter>& Person : Game->Characters())
	{
		Alive += IsValid(Person) && Person->Team == 1 && Person->Body().Alive() ? 1 : 0;
	}
	for (FPost& Post : Posts)
	{
		if (Post.bSent && !Post.bBeaten)
		{
			const APeakCharacter* Person = Post.Person.Get();
			Post.bBeaten = !Person || !Person->Body().Alive() || Person->Body().Dying();
		}
		if (Post.bSent || Post.bBeaten || Alive >= PeakScript::CrewAlive || Post.Stop < Reached || Post.Stop > Reached + 1)
		{
			continue;
		}
		const WayStop& Stop = Way()[static_cast<size_t>(Post.Stop)];
		const FVector Gap = Player.GetActorLocation() - PeakScript::At(Stop.Arrive);
		const bool bComing = Gap.Size2D() < PeakScript::CrewAhead && Gap.Z > -200.0 && Gap.Z < 1.5 * CityLayout::StoreyHeight;
		const CrewPost& Place = Stop.Crew[static_cast<size_t>(Post.Index)];
		if ((Post.Stop > Reached && !bComing) || !Game->MayAppear(PeakScript::At(Place.Feet), PeakScript::CrewNear, bJustBack && Post.Stop == Reached))
		{
			continue;
		}
		if (APeakCharacter* Person = Game->SpawnPost(Place))
		{
			Post.Person = Person;
			Post.bSent = true;
			++Alive;
		}
	}
}

void APeakStory::StartAgain()
{
	Score.Deaths += bGaveUp ? 0 : 1;
	bGaveUp = false;
	bCameBack = true;
	Blackness = 1.0; // and fades, as after a blink
	Speech.Empty();
	Score.Forget();
	StreetWalked = QuietFor = 0.0;
	LastStep = FVector::ZeroVector;
	bLastSteps = false;
	if (!Opening || !Opening->IsOver())
	{
		return;
	}
	// Whoever is left goes back to where they waited. Nobody has to be beaten twice.
	for (FPost& Post : Posts)
	{
		const APeakCharacter* Person = Post.Person.Get();
		Post.bBeaten = Post.bBeaten || (Post.bSent && (!Person || !Person->Body().Alive() || Person->Body().Dying()));
		Post.bSent = false;
		Post.Person = nullptr;
	}
	Game->ClearCrew(false);
	Bag = BagAtCheckpoint;
	for (FFind& Find : Finds)
	{
		if (Find.bTaken && !Find.bKept && SupplyOf(Find).Kind != SupplyKind::Weapon) // guns stay with the player
		{
			Find.bTaken = false;
			ShowFind(Find, true);
		}
	}
	NextCrew = 0.0;
}

void APeakStory::Count(const APeakCharacter& Player)
{
	if (Player.IsActive() && Player.IsArmed())
	{
		Score.Watch(Player.Weapon().Current(), Player.Weapon().Ammo());
	}
	for (const TObjectPtr<APeakCharacter>& Person : Game->Characters())
	{
		if (!IsValid(Person) || Person->Team != 1)
		{
			continue;
		}
		const int32 Wounds = static_cast<int32>(Person->Body().Wounds().size());
		int32& Seen = WoundsSeen.FindOrAdd(TWeakObjectPtr<APeakCharacter>(Person.Get()));
		const APeakCharacter* Attacker = Person->LastAttacker.Get();
		if (Wounds > Seen && Attacker && Attacker->Team == 0)
		{
			Score.Hit(); // a load of shot is one hit
		}
		Seen = Wounds;
	}
}

void APeakStory::UpdateLastSteps(const APeakCharacter& Player, double DeltaSeconds)
{
	if (!Player.IsActive())
	{
		QuietFor = 0.0;
		return;
	}
	const FVector Here = Player.GetActorLocation();
	const double Step = FVector::Dist2D(Here, LastStep);
	StreetWalked += LastStep.IsZero() || Step > 200.0 ? 0.0 : Step;
	LastStep = Here;
	const double Left = FVector::Dist2D(Here, PeakScript::At(Way().back().Leave));
	if (!bLastSteps && (Left < PeakScript::StreetQuiet || StreetWalked > PeakScript::StreetFar - PeakScript::StreetQuiet))
	{
		bLastSteps = true;
		Goal.Empty();
	}
	if (bLastSteps)
	{
		Game->ClearCrew(true); // nobody follows, and nobody is seen to vanish
	}
	if (QuietFor > 0.0 || Left < PeakScript::StreetEnd || StreetWalked > PeakScript::StreetFar)
	{
		QuietFor += DeltaSeconds; // the player still walks while it gets dark
	}
	if (QuietFor > PeakScript::LastSeconds)
	{
		Enter(EPeakAct::End);
	}
}

void APeakStory::PlanTrail()
{
	const CityLayout& City = Game->City()->Layout();
	int From = City.NearestNode(City.Places.Pistol);
	for (const WayStop& Stop : Way())
	{
		for (const Vec3& Spot : {Stop.Arrive, Stop.Leave}) // through every place, as the player is meant to go
		{
			const int To = City.NearestNode(Spot);
			for (const int Index : City.FindPath(From, To))
			{
				const NavNode& Node = City.Nodes[static_cast<size_t>(Index)];
				if (Node.Where == Region::Street)
				{
					return;
				}
				const FVector Point = Peak::ToUnreal(Node.Position);
				if (Trail.IsEmpty() || !Trail.Last().Equals(Point, 1.0))
				{
					Trail.Add(Point);
				}
			}
			From = To;
		}
	}
}

// ---------------------------------------------------------------- things to pick up

bool APeakStory::SuppliesCount()
{
	return CVarPeakSupplies.GetValueOnGameThread() != 0;
}

const Supply& APeakStory::SupplyOf(const FFind& Find) const
{
	return Way()[static_cast<size_t>(Find.Stop)].Supplies[static_cast<size_t>(Find.Index)];
}

void APeakStory::LayOutFinds()
{
	UMaterialInstanceDynamic* Dark = Peak::MakeMaterial(this, TEXT("M_Surface"), FLinearColor(0.02f, 0.02f, 0.022f));
	UMaterialInstanceDynamic* Wood = Peak::MakeMaterial(this, TEXT("M_Surface"), FLinearColor(0.16f, 0.07f, 0.03f));
	UMaterialInstanceDynamic* Card = Peak::MakeMaterial(this, TEXT("M_Surface"), FLinearColor(0.35f, 0.22f, 0.08f));
	UMaterialInstanceDynamic* Linen = Peak::MakeMaterial(this, TEXT("M_Surface"), FLinearColor(0.75f, 0.73f, 0.68f));
	for (int32 Stop = 0; Stop < static_cast<int32>(Way().size()); ++Stop)
	{
		const WayStop& Place = Way()[static_cast<size_t>(Stop)];
		for (int32 Index = 0; Index < static_cast<int32>(Place.Supplies.size()); ++Index)
		{
			const Supply& Thing = Place.Supplies[static_cast<size_t>(Index)];
			if (Thing.Kind != SupplyKind::Weapon && !SuppliesCount())
			{
				continue;
			}
			FFind Find;
			Find.Stop = Stop;
			Find.Index = Index;
			Find.First = FindModels.Num();
			// Flat on whatever it lies on, each turned another way.
			const FVector Up = Peak::ToUnreal(Place.Up);
			const double Turn = 1.9 * Finds.Num();
			const FQuat Lying = FRotationMatrix::MakeFromZX(Up, FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.0)).ToQuat();
			const auto Box = [&](const FVector& Size, const FVector& Middle, UMaterialInterface* Finish)
			{
				UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
				Part->SetupAttachment(RootComponent);
				Part->SetStaticMesh(Pistol->GetStaticMesh());
				Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Part->SetCastShadow(false);
				Part->SetCullDistance(3000.0f);
				Part->SetMaterial(0, Finish);
				Part->SetWorldTransform(FTransform(Lying, PeakScript::At(Thing.Position) + Lying.RotateVector(Middle), Size / 100.0));
				Part->RegisterComponent();
				FindModels.Add(Part);
			};
			switch (Thing.Kind)
			{
			case SupplyKind::Weapon:
			{
				UMaterialInterface* Stock = Thing.Gun == WeaponId::M4A1 ? Dark : Wood;
				Box(FVector(34.0, 6.0, 4.5), FVector(4.0, 0.0, 2.5), Dark);     // receiver
				Box(FVector(40.0, 2.4, 2.4), FVector(40.0, 1.0, 2.5), Dark);    // barrel
				Box(FVector(20.0, 4.6, 4.0), FVector(30.0, 0.0, 2.3), Stock);    // fore-end
				Box(FVector(26.0, 9.0, 3.6), FVector(-25.0, -2.5, 2.2), Stock);
				Box(FVector(4.0, 10.0, 3.0), FVector(-7.0, -7.0, 2.0), Stock);   // grip
				if (Thing.Gun != WeaponId::M870)
				{
					Box(FVector(6.0, 17.0, 2.6), FVector(11.0, -10.0, 2.0), Dark); // magazine
				}
				break;
			}
			case SupplyKind::Rounds:
				Box(FVector(12.0, 8.0, 6.0), FVector(0.0, 0.0, 3.0), Card);
				Box(FVector(12.4, 8.4, 1.5), FVector(0.0, 0.0, 5.2), Dark);
				break;
			case SupplyKind::Bandage:
				Box(FVector(13.0, 7.0, 7.0), FVector(0.0, 0.0, 3.5), Linen);
				break;
			}
			Find.Parts = FindModels.Num() - Find.First;
			Finds.Add(Find);
		}
	}
}

void APeakStory::ShowFind(const FFind& Find, bool bShow)
{
	for (int32 Part = Find.First; Part < Find.First + Find.Parts; ++Part)
	{
		FindModels[Part]->SetVisibility(bShow);
	}
}

void APeakStory::TakeFinds(APeakCharacter& Player)
{
	if (!Player.IsActive())
	{
		return;
	}
	const FVector Feet = Player.BodyFrame().GetLocation();
	for (FFind& Find : Finds)
	{
		const Supply& Thing = SupplyOf(Find);
		const FVector Gap = PeakScript::At(Thing.Position) - Feet;
		if (Find.bTaken || Gap.Size2D() > PeakScript::ReachAcross || Gap.Z < -60.0 || Gap.Z > 170.0)
		{
			continue;
		}
		const bool bWeapon = Thing.Kind == SupplyKind::Weapon;
		const bool bNew = bWeapon && !(Owned & PeakScript::Bit(Thing.Gun));
		if (bNew)
		{
			Owned |= PeakScript::Bit(Thing.Gun);
			Player.Give(Thing.Gun);
			Say(*FString::Printf(TEXT("You take the %s."), ANSI_TO_TCHAR(GetWeapon(Thing.Gun).Name)), 3.0);
		}
		else if (!SuppliesCount() || (Thing.Kind == SupplyKind::Bandage ? Bag.Bandages() >= SupplyBag::MostBandages : Bag.Rounds(Thing.Gun) >= SupplyBag::MostRounds))
		{
			continue; // no use for it, so it stays where it is
		}
		else if (Thing.Kind == SupplyKind::Bandage)
		{
			Say(TEXT("A bandage."), 2.0);
		}
		else
		{
			Say(*FString::Printf(TEXT("%d cartridges."), Thing.Count), 2.0);
		}
		if (bWeapon)
		{
			Bag.AddRounds(Thing.Gun, Thing.Count);
		}
		else
		{
			Bag.Add(Thing);
		}
		Find.bTaken = true;
		ShowFind(Find, false);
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
	return Now == EPeakAct::Descent && Opening && Opening->IsQuietOver() && !bLastSteps;
}

int32 APeakStory::Wanderers() const
{
	return WanderersWanted(Way(), Reached, Where, Storey);
}

WeaponId APeakStory::WandererGun() const
{
	for (size_t Stop = static_cast<size_t>(FMath::Max(Reached, 0)); Stop < Way().size(); ++Stop)
	{
		const std::vector<CrewPost>& Crew = Way()[Stop].Crew;
		if (!Crew.empty())
		{
			return Crew[static_cast<size_t>(FMath::RandRange(0, static_cast<int32>(Crew.size()) - 1))].Gun;
		}
	}
	return WeaponId::Glock17;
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
	if (Reached >= 0)
	{
		OutYaw = PeakScript::YawTo(SafePlace, PeakScript::At(Way()[static_cast<size_t>(Reached)].LookAt));
		return SafePlace;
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
