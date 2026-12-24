#include "PeakFinale.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/CityLayout.h"
#include "Engine/StaticMesh.h"
#include "PeakCharacter.h"
#include "PeakCity.h"
#include "PeakGameMode.h"
#include "PeakSound.h"
#include "PeakStory.h"
#include "PeakTypes.h"
#include "UObject/ConstructorHelpers.h"

using namespace PeakCore;

namespace PeakEndgame
{
constexpr double TalkSeconds = 17.0;
constexpr double BandageHolds = 70.0;     // seconds of walking before it slips
constexpr double Near = 230.0;            // close enough to help her
constexpr double Reach = 160.0;           // close enough to take something, and not through a wall
constexpr double Together = 1500.0;       // she counts as with the player
constexpr double LeftBehind = 3600.0;     // from the middle of Alder: nobody waits this far away
constexpr double FirstBleedingMlPerSec = 13.0;
constexpr double LaterBleedingMlPerSec = 3.5;
}

APeakFinale::APeakFinale()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	LampShade = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LampShade"));
	LampShade->SetupAttachment(RootComponent);
	LampShade->SetStaticMesh(Cube.Object);
	LampShade->SetRelativeScale3D(FVector(0.26, 0.26, 0.24));
	LampShade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LampShade->SetCastShadow(false);
	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(RootComponent);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetCastShadows(false);
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(0.0f);
	Lamp->SetAttenuationRadius(1100.0f);
	Lamp->SetLightColor(FLinearColor(1.0f, 0.62f, 0.3f));
}

void APeakFinale::Begin(APeakGameMode& Mode, APeakStory& Teller)
{
	Game = &Mode;
	Story = &Teller;
	const CityLayout::Scene& Places = Mode.City()->Layout().Places;
	const FVector LampAt = Peak::ToUnreal(Places.TomasLamp);
	LampShade->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Glow"), FLinearColor(2.0f, 1.1f, 0.45f)));
	LampShade->SetWorldLocation(LampAt);
	Lamp->SetWorldLocation(LampAt + FVector(0.0, 0.0, 30.0));

	Tomas = Mode.SpawnPerson(Peak::ToUnreal(Places.Tomas), 180.0, 2);
	const FVector Seat = Peak::ToUnreal(Places.MaraEnd);
	Mara = Mode.SpawnPerson(Seat, (Peak::ToUnreal(Places.PartyCentre) - Seat).Rotation().Yaw, 2);
	for (APeakCharacter* Person : {Tomas.Get(), Mara.Get()})
	{
		if (Person)
		{
			Person->Intent.bCrouch = true;
		}
	}
}

bool APeakFinale::MaraLives() const
{
	return IsValid(Mara) && Mara->Body().Alive();
}

double APeakFinale::DistanceToMara(const APeakCharacter& Player) const
{
	return IsValid(Mara) ? FVector::Dist(Player.GetActorLocation(), Mara->GetActorLocation()) : 1.0e9;
}

bool APeakFinale::SeesMara(const APeakCharacter& Player) const
{
	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(&Player);
	Params.AddIgnoredActor(Mara);
	return !GetWorld()->LineTraceSingleByChannel(Hit, Player.EyeLocation(), Mara->EyeLocation(), ECC_Visibility, Params);
}

void APeakFinale::Advance(APeakCharacter& Player, double DeltaSeconds)
{
	if (!Game || !Story || Result != EPeakEnding::None)
	{
		return;
	}
	Clock += DeltaSeconds;
	Prompt.Empty();

	// Two short, one long: he has not stopped saying goodnight.
	const double Beat = FMath::Fmod(Clock, 5.0);
	const bool bLit = Beat < 0.35 || (Beat > 0.7 && Beat < 1.05) || (Beat > 1.4 && Beat < 3.4);
	Lamp->SetIntensity(bLit ? 8.0f : 0.0f);
	LampShade->SetVisibility(bLit);

	if (!Player.IsActive())
	{
		return;
	}
	const FVector Here = Player.GetActorLocation();
	VisitColumns(Here);
	VisitTomas(Here);
	VisitMara(Player, DeltaSeconds);
	WatchExit(Player);
}

void APeakFinale::VisitColumns(const FVector& Here)
{
	if (!bSawColumns && FVector::Dist(Here, Peak::ToUnreal(Game->City()->Layout().Places.DrilledColumns)) < 450.0)
	{
		bSawColumns = true;
		Story->Tell(TEXT("Drill holes, in rows. Wires. A tag on every column: 13, 14..."), 5.5);
		Story->Tell(TEXT("The tags are three weeks old. This tower did not fall. It was dropped."), 6.0);
	}
}

void APeakFinale::VisitTomas(const FVector& Here)
{
	if (!bMetTomas && IsValid(Tomas) && FVector::Dist(Here, Tomas->GetActorLocation()) < 420.0)
	{
		bMetTomas = true;
		Tomas->SetActorRotation(FRotator(0.0, (Here - Tomas->GetActorLocation()).Rotation().Yaw, 0.0));
		Story->Tell(TEXT("Tomas: Mara? ...No. I'm Tomas. I blink her goodnight from here, every evening."), 6.0);
		Story->Tell(TEXT("Tomas: She came through before you. She was holding her leg."), 5.0);
		Story->Tell(TEXT("Tomas: She went back for something she hid at the party. I told her to run."), 6.0);
		Story->Tell(TEXT("Tomas: That beam won't move, so I keep the lamp going. Send somebody, will you?"), 6.0);
		Story->SetGoal(TEXT("Mara went back to the party. Seventh floor of Alder."));
	}
}

void APeakFinale::VisitMara(APeakCharacter& Player, double DeltaSeconds)
{
	const CityLayout::Scene& Places = Game->City()->Layout().Places;
	const double Distance = DistanceToMara(Player);

	if (!MaraLives())
	{
		if (MaraState != EMara::Waiting && !bMournedMara)
		{
			bMournedMara = true;
			Story->Tell(TEXT("Mara is dead."), 5.0);
			Story->SetGoal(bHasProof ? TEXT("Get the proof out.") : TEXT("Get out."));
		}
	}
	else if (MaraState == EMara::Waiting && Distance < 380.0 && SeesMara(Player))
	{
		MaraState = EMara::Talking;
		TalkLeft = PeakEndgame::TalkSeconds;
		// Her bandage has held until now. From here on her life runs on the same rules as the player's.
		Mara->Hurt(Zone::LeftLeg, 0.5, PeakEndgame::FirstBleedingMlPerSec, 700.0);
		Story->Tell(TEXT("Mara: You were supposed to stay dead."), 4.0);
		Story->Tell(TEXT("Mara: They built all three towers with cheap steel and faked the tests. The proof is in the present under the cake."), 6.0);
		Story->Tell(TEXT("Mara: Read the last page. Then decide what to do with me."), 5.0);
		Story->SetGoal(TEXT("Stop Mara's bleeding (treat). Take the proof from under the cake table."));
	}
	else if (MaraState == EMara::Talking)
	{
		TalkLeft -= DeltaSeconds;
		MaraState = TalkLeft > 0.0 ? EMara::Talking : EMara::Resting;
	}

	if (MaraLives() && MaraState != EMara::Waiting && Mara->Body().BleedingMlPerSec() > 1.0 && !Mara->Body().Treating() && MaraState != EMara::Talking && Clock > NextWarning)
	{
		NextWarning = Clock + 30.0;
		Story->TellNow(TEXT("Mara: I'm bleeding again..."), 3.0);
	}
	if (MaraState == EMara::Following && MaraLives())
	{
		Follow(Player, DeltaSeconds);
	}

	const bool bByProof = !bHasProof && (MaraState > EMara::Talking || !MaraLives()) && FVector::Dist2D(Player.GetActorLocation(), Peak::ToUnreal(Places.Proof)) < PeakEndgame::Reach
		&& FMath::Abs(Player.GetActorLocation().Z - Places.Proof.z) < 200.0;
	if (bByProof)
	{
		Prompt = TEXT("Use: take the proof");
	}
	else if (MaraLives() && Mara->IsActive() && Distance < PeakEndgame::Near && MaraState == EMara::Resting)
	{
		Prompt = Mara->Body().BleedingMlPerSec() > 1.0 ? TEXT("Treat: stop her bleeding.  Use: help her up") : TEXT("Use: help her up");
	}
	else if (MaraLives() && Mara->IsActive() && Distance < PeakEndgame::Near && (MaraState == EMara::Following || MaraState == EMara::Talking))
	{
		Prompt = Mara->Body().BleedingMlPerSec() > 1.0 ? TEXT("Treat: stop her bleeding") : TEXT("");
	}
}

void APeakFinale::Use(APeakCharacter& Player)
{
	if (!Game || Prompt.IsEmpty() || !Player.IsActive())
	{
		return;
	}
	if (!bHasProof && Prompt.Contains(TEXT("proof")))
	{
		bHasProof = true;
		Story->Tell(TEXT("Test reports. Invoices. On the last page, the safety certificate."), 5.0);
		Story->Tell(TEXT("The signature on it is yours."), 5.0);
		Story->Tell(TEXT("You remember that day. You never read it."), 5.0);
		if (MaraLives())
		{
			Story->Tell(TEXT("Mara: That's why I invited you. You can still leave me here. I'd understand."), 6.0);
		}
		Story->SetGoal(MaraLives() && MaraState == EMara::Following ? TEXT("Bring Mara down to the street.") : MaraLives() ? TEXT("Help Mara up, or leave without her. The way out is the street.") : TEXT("Get the proof out."));
		Game->Sound()->Thud(Player.GetActorLocation() + FVector(0.0, 0.0, -1500.0), 0.9f);
	}
	else if (MaraState == EMara::Resting && MaraLives() && DistanceToMara(Player) < PeakEndgame::Near)
	{
		MaraState = EMara::Following;
		Mara->Intent.bCrouch = false;
		Story->TellNow(TEXT("Mara: Slowly. Don't let me out of your sight."), 4.0);
		Story->SetGoal(bHasProof ? TEXT("Bring Mara down to the street.") : TEXT("Bring Mara down to the street. The proof is still under the cake."));
	}
}

bool APeakFinale::TreatMara(const APeakCharacter& Player)
{
	if (!MaraLives() || MaraState == EMara::Waiting || DistanceToMara(Player) > PeakEndgame::Near)
	{
		return false;
	}
	// The player's own wounds come first when they are worse.
	if (Mara->Body().Treating() || Mara->Body().BleedingMlPerSec() <= FMath::Max(0.3, Player.Body().BleedingMlPerSec()))
	{
		return false;
	}
	Mara->ToggleTreatment();
	WalkedSeconds = 0.0;
	Story->TellNow(TEXT("You press the bandage down and tie it tight. Mara holds still."), 5.0);
	return true;
}

void APeakFinale::Follow(const APeakCharacter& Player, double DeltaSeconds)
{
	const CityLayout& City = Game->City()->Layout();
	const FVector Here = Mara->GetActorLocation(), Goal = Player.GetActorLocation();
	const bool bResting = Mara->Body().Treating() || !Mara->IsActive();
	if (bResting || (FVector::Dist2D(Here, Goal) < 190.0 && FMath::Abs(Here.Z - Goal.Z) < 120.0))
	{
		Mara->Intent.Move = FVector2D::ZeroVector;
		return;
	}

	WalkedSeconds += DeltaSeconds;
	if (WalkedSeconds > PeakEndgame::BandageHolds)
	{
		WalkedSeconds = 0.0;
		Mara->Hurt(Zone::LeftLeg, 0.5, PeakEndgame::LaterBleedingMlPerSec, 0.0);
	}

	if (Clock > NextRoute)
	{
		NextRoute = Clock + 0.8;
		Route.Reset();
		const Vec3 Feet{0.0, 0.0, 90.0};
		const int32 From = City.NearestNode(Peak::ToCore(Here) - Feet), To = City.NearestNode(Peak::ToCore(Goal) - Feet);
		if (From >= 0 && To >= 0)
		{
			for (const int Index : City.FindPath(From, To))
			{
				Route.Add(Peak::ToUnreal(City.Nodes[static_cast<size_t>(Index)].Position));
			}
		}
		// She may already be past the first point of the new route.
		if (Route.Num() > 1 && FVector::Dist2D(Here, Route[1]) < FVector::Dist2D(Route[0], Route[1]) + 20.0)
		{
			Route.RemoveAt(0);
		}
	}
	while (!Route.IsEmpty() && FVector::Dist2D(Here, Route[0]) < 40.0)
	{
		Route.RemoveAt(0);
	}
	const FVector Next = Route.IsEmpty() ? Goal : Route[0];
	Mara->SetActorRotation(FRotator(0.0, (Next - Here).Rotation().Yaw, 0.0));
	Mara->Intent.Move = FVector2D(0.85, 0.0);
}

void APeakFinale::WatchExit(const APeakCharacter& Player)
{
	const FVector Here = Player.GetActorLocation();
	const FVector Alder(-2430.0, 0.0, 0.0);
	const double Out = FMath::Max(FMath::Abs(Here.X - Alder.X), FMath::Abs(Here.Y - Alder.Y));
	if (Here.Z > 250.0 || Out < CityLayout::HalfWidth + 350.0)
	{
		return;
	}
	const bool bExpected = MaraState == EMara::Following && MaraLives();
	if (bExpected && DistanceToMara(Player) < PeakEndgame::Together)
	{
		Result = EPeakEnding::WithMara;
	}
	else if (bExpected && Out < PeakEndgame::LeftBehind)
	{
		Story->SetGoal(TEXT("Mara is still behind you. Wait for her, or keep walking."));
	}
	else
	{
		Result = bHasProof ? EPeakEnding::WithProof : EPeakEnding::Alone;
	}
}
