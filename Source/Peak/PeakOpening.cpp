#include "PeakOpening.h"

#include "Components/SpotLightComponent.h"
#include "Core/CityLayout.h"
#include "Core/Encounters.h"
#include "Engine/World.h"
#include "PeakBot.h"
#include "PeakCharacter.h"
#include "PeakCity.h"
#include "PeakGameMode.h"
#include "PeakSound.h"
#include "PeakStory.h"
#include "PeakTypes.h"

using namespace PeakCore;

namespace PeakOpeningRules
{
constexpr double WalkHintAfter = 5.0;    // for whoever has not found out how to walk
constexpr double AmbushAfter = 7.0;      // seconds with the gun before he comes anyway
constexpr double AmbushDistance = 430.0; // from the doorway
constexpr double SquadComes = 4.0;       // after the shot
constexpr double SquadSprint = 3000.0;   // the shortest way they have to run, long enough to hear them come
constexpr double AlarmEnds = 75.0;
constexpr double StoreyHeight = CityLayout::StoreyHeight;
}

APeakOpening::APeakOpening()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Lamp = CreateDefaultSubobject<USpotLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(RootComponent);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(0.0f);
	Lamp->SetAttenuationRadius(2600.0f);
	Lamp->SetInnerConeAngle(8.0f);
	Lamp->SetOuterConeAngle(21.0f);
	Lamp->SetLightColor(FLinearColor(0.85f, 0.93f, 1.0f));
	Lamp->SetCastShadows(true); // it must not shine through the corner the player hides behind
}

FVector APeakOpening::Place(const Vec3& Spot) const
{
	return Peak::ToUnreal(Spot);
}

void APeakOpening::Begin(APeakGameMode& Mode, APeakStory& Teller)
{
	Game = &Mode;
	Story = &Teller;
	const CityLayout::Scene& Places = Mode.City()->Layout().Places;
	SpawnGuard(Place(Places.Guard), Peak::Heading(Places.Top, 180.0));
	Story->SetGoal(TEXT("Find a way out."));

	// Whoever the gun belonged to.
	Dead = Mode.SpawnPerson(Place(Places.Pistol) + Peak::Along(Places.Top, FVector(-55.0, -100.0, 0.0)), Peak::Heading(Places.Top, 200.0), 2);
	if (Dead)
	{
		const FVector Way = Peak::ToUnreal(Places.Top.X);
		const FVector From = Dead->HeadLocation() - Way * 100.0;
		const Cartridge& Round = GetWeapon(WeaponId::M4A1).Round;
		Dead->TakeBullet(Dead->Probe(From, Way, 300.0, Round, Round.MuzzleVelocity), Way, nullptr);
	}
}

void APeakOpening::SpawnGuard(const FVector& Feet, double Yaw)
{
	Guard = Game->SpawnPerson(Feet, Yaw, 1);
	if (Guard)
	{
		Guard->Give(WeaponId::MP5A3);
	}
}

void APeakOpening::Remove(TObjectPtr<APeakCharacter>& Person)
{
	if (IsValid(Person))
	{
		if (AController* Mind = Person->GetController())
		{
			Mind->Destroy();
		}
		Game->Dismiss(Person);
	}
	Person = nullptr;
}

/** How fast this person would recognise the player now. */
double APeakOpening::SeenBy(const APeakCharacter& Watcher, const APeakCharacter& Player) const
{
	const FVector Eye = Watcher.EyeLocation(), Feet = Player.BodyFrame().GetLocation();
	const FVector Offset = Player.ChestLocation() - Eye;
	const double Tall = FMath::Clamp((Player.HeadLocation().Z - Feet.Z) / 166.0, 0.2, 1.0);
	Sighting View;
	View.DistanceCm = Offset.Size();
	View.OffAxisDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Offset.GetSafeNormal(), Watcher.GetActorForwardVector()), -1.0, 1.0)));
	View.SpeedCmS = Player.GetVelocity().Size();
	View.Low = Tall < 0.85;
	View.Exposed = Noticeable(APeakBot::VisibleShare(Watcher, Player, APeakBot::NoticeStrips));
	return SentryWatch::Rate(View);
}

void APeakOpening::Hint(EHint Next)
{
	if (Next <= Shown)
	{
		return; // never back to something already understood
	}
	Shown = Next;
	switch (Next)
	{
	case EHint::Hide:
		Story->SetGoal(TEXT("He hasn't seen you. Get back behind the corner."));
		Story->SetHint(TEXT(""));
		break;
	case EHint::Lean:
		Story->SetGoal(TEXT("Watch him from behind the corner."));
		Story->SetHint(TEXT("{lean right} Lean out"));
		break;
	case EHint::Pass:
		Story->SetGoal(TEXT("When he looks away, slip through the door on the right."));
		Story->SetHint(TEXT("{crouch} Crouch to be quiet"));
		break;
	case EHint::Body:
		Story->SetGoal(TEXT("Somebody is lying there. Take the gun."));
		Story->SetHint(TEXT(""));
		break;
	default:
		break;
	}
}

void APeakOpening::Advance(APeakCharacter& Player, double DeltaSeconds)
{
	if (!Game || !Story)
	{
		return;
	}
	if (LastPlayer.IsStale() || (LastPlayer.IsValid() && LastPlayer.Get() != &Player))
	{
		Restart(Player);
	}
	LastPlayer = &Player;
	AimLamp();
	if (!Player.IsActive())
	{
		return; // the clock waits too, or what should happen meanwhile would be missed
	}
	const double Before = Clock;
	Clock += DeltaSeconds;
	if (Stage == EStage::Over)
	{
		return; // the clock goes on: the next enemies wait for it
	}

	// Whoever fired, everybody in the tower heard it.
	const bool bGuardShot = IsValid(Guard) && Guard->Weapon().Ammo() < GuardRounds;
	const bool bPlayerShot = Player.IsArmed() && Player.Weapon().Ammo() < PlayerRounds;
	GuardRounds = IsValid(Guard) ? Guard->Weapon().Ammo() : 0;
	PlayerRounds = Player.IsArmed() ? Player.Weapon().Ammo() : 0;
	const bool bGuardDown = !IsValid(Guard) || !Guard->IsActive();
	const bool bLeft = Player.GetActorLocation().Z < Game->City()->Layout().Places.WakeUp.z - 0.5 * PeakOpeningRules::StoreyHeight;

	switch (Stage)
	{
	case EStage::Sneak:
		Sneak(Player, DeltaSeconds);
		break;

	case EStage::Waiting:
		if (bPlayerShot)
		{
			Clock = FMath::Max(Clock, PeakOpeningRules::AmbushAfter); // he knows where that came from
		}
		Wait(Player);
		break;

	case EStage::Chase:
	case EStage::Duel:
		// Without a gun there is only running. The others come once the player can answer.
		if (Player.IsArmed() && (bGuardShot || bPlayerShot || bGuardDown || bLeft))
		{
			Stage = EStage::Alarm;
			Clock = 0.0;
			NextOrder = NextShout = 0.0;
			bClose = false;
		}
		break;

	case EStage::Alarm:
		Alarm(Player, Before);
		break;

	default:
		break;
	}
}

void APeakOpening::Restart(APeakCharacter& Player)
{
	const CityLayout::Scene& Places = Game->City()->Layout().Places;
	// Whoever was shot stays where he fell. The others start again from below.
	if (Squad.Num() > 0)
	{
		SquadLeft = 0;
	}
	for (TObjectPtr<APeakCharacter>& Person : Squad)
	{
		SquadLeft += IsValid(Person) && Person->IsActive() ? 1 : 0;
		if (IsValid(Person) && Person->Body().Alive() && !Person->Body().Dying())
		{
			Remove(Person);
		}
	}
	Squad.Reset();
	PlayerRounds = 0;
	Clock = 0.0;
	if (Stage == EStage::Over)
	{
		ClearCheckpoint(Player);
		return;
	}
	const bool bGuardBeaten = Stage == EStage::Alarm && (!IsValid(Guard) || !Guard->IsActive());
	if (bGuardBeaten)
	{
		NextOrder = NextShout = 0.0;
		bClose = false;
		SquadLeft = FirstSquad::Comes(SquadLeft, ++SquadKills);
		Clock = -FirstSquad::Waits(SquadKills);
		if (SquadLeft <= 0)
		{
			Stage = EStage::Over;
			Clock = 0.0;
			Story->SetGoal(TEXT("Get down to the street."));
			ClearCheckpoint(Player);
		}
		return; // only the others come again
	}
	Remove(Guard);
	bStepsOut = bDoubted = false;
	StoodFor = 0.0;
	Story->SetHint(TEXT(""));
	Watch = SentryWatch();
	if (Player.IsArmed())
	{
		Stage = EStage::Waiting;
		Clock = -5.0; // so that he comes six seconds after a new life at the earliest
		SpawnGuard(Place(Places.Ambush), Peak::Heading(Places.Top, 200.0));
		Story->SetGoal(TEXT("Get away from him, through the other door."));
	}
	else
	{
		Stage = EStage::Sneak;
		Shown = EHint::None;
		SpawnGuard(Place(Places.Guard), Peak::Heading(Places.Top, 180.0));
		Story->SetGoal(TEXT("Find a way out."));
	}
}

void APeakOpening::ClearCheckpoint(const APeakCharacter& Player)
{
	constexpr double Near = 2000.0;
	TArray<TObjectPtr<APeakCharacter>> Close;
	for (const TObjectPtr<APeakCharacter>& Person : Game->Characters())
	{
		if (IsValid(Person) && Person->Team == 1 && Person->Body().Alive()
			&& (FVector::Dist(Person->GetActorLocation(), Player.GetActorLocation()) < Near
				|| APeakBot::ClearLine(GetWorld(), Person->EyeLocation(), Player.ChestLocation(), Person, &Player)))
		{
			Close.Add(Person);
		}
	}
	for (TObjectPtr<APeakCharacter>& Person : Close)
	{
		Remove(Person);
	}
}

void APeakOpening::Sneak(APeakCharacter& Player, double DeltaSeconds)
{
	if (!IsValid(Guard))
	{
		return;
	}
	const CityLayout::Scene& Places = Game->City()->Layout().Places;
	const FVector Eye = Player.EyeLocation(), Here = Player.BodyFrame().GetLocation();
	const FVector ToGuard = Guard->ChestLocation() - Eye;
	if (Game->Sound() && ToGuard.SizeSquared() < FMath::Square(1500.0))
	{
		Game->Sound()->QuietOtherFight(5.0); // here one must hear every step of his
	}
	const bool bLooksAtHim = FVector::DotProduct(ToGuard.GetSafeNormal(), Player.ViewRotation().Vector()) > 0.7
		&& APeakBot::ClearLine(GetWorld(), Eye, Guard->ChestLocation(), &Player, Guard);
	const double Across = Places.Top.ToLocal(Peak::ToCore(Here)).y;
	const bool bInNextRoom = Across < Places.Top.ToLocal(Places.RoomDoor).y - 30.0;

	if (Shown == EHint::None)
	{
		const bool bWaited = StoodFor > PeakOpeningRules::WalkHintAfter;
		StoodFor = Player.GetVelocity().Size2D() > 20.0 ? 0.0 : StoodFor + DeltaSeconds;
		const bool bWaits = StoodFor > PeakOpeningRules::WalkHintAfter;
		if (bWaits != bWaited)
		{
			Story->SetHint(bWaits ? TEXT("{move} Walk   {look} Look") : TEXT(""));
		}
	}
	if (bLooksAtHim)
	{
		Watch.Begin();
		Hint(EHint::Hide);
		if (FMath::Abs(Player.LeanDeg()) > 12.0)
		{
			Hint(EHint::Pass);
		}
	}
	else if (Shown == EHint::Hide && Across > Places.Top.ToLocal(Places.Corner).y - 60.0)
	{
		Hint(EHint::Lean);
	}
	if (bInNextRoom)
	{
		Hint(EHint::Body);
	}

	const double Loud = Loudness(FVector::Dist(Here, Guard->BodyFrame().GetLocation()),
		HearingRange(Noise::Steps, 0, Player.GetVelocity().Size2D(), Player.bIsCrouched));
	Watch.Update(SeenBy(*Guard, Player), bInNextRoom ? 0.0 : Loud, DeltaSeconds);
	Guard->SetActorRotation(FRotator(0.0, Peak::Heading(Places.Top, 180.0 * (1.0 - Watch.Turn()) + Watch.Sweep()), 0.0));

	if (Watch.HasSpotted() || !Guard->IsActive())
	{
		if (Guard->IsActive())
		{
			Story->SetGoal(TEXT("He saw you. Run! Find a gun."));
			Story->SetHint(TEXT("{sprint} Run"), 5.0);
		}
		Unleash(EStage::Chase, Player);
	}
	else if (Watch.IsDoubting() && !bDoubted)
	{
		Story->Interrupt(TEXT("He has noticed something."), 2.0);
	}
	bDoubted = Watch.IsDoubting();
}

void APeakOpening::Armed(APeakCharacter& Player)
{
	PlayerRounds = Player.Weapon().Ammo();
	if (Stage == EStage::Chase)
	{
		Stage = EStage::Duel;
		Story->SetGoal(TEXT("Shoot him before he shoots you."));
		Story->SetHint(TEXT("{aim} Aim   {fire} Fire"), 6.0);
		return;
	}
	if (Stage != EStage::Sneak)
	{
		return;
	}
	if (!IsValid(Guard))
	{
		Stage = EStage::Over; // nobody left to meet up here
		return;
	}
	// He has gone round to the other side. The player cannot see the corridor from here.
	const CityLayout::Scene& Places = Game->City()->Layout().Places;
	Guard->TeleportTo(Place(Places.Ambush) + FVector(0.0, 0.0, 93.0), FRotator(0.0, Peak::Heading(Places.Top, 200.0), 0.0), false, true);
	Stage = EStage::Waiting;
	Clock = 0.0;
	Story->SetGoal(TEXT("Get away from him, through the other door."));
	Story->SetHint(TEXT("{aim} Aim   {fire} Fire"), 6.0);
}

void APeakOpening::Wait(APeakCharacter& Player)
{
	if (!IsValid(Guard) || !Guard->IsActive() || !Guard->Body().Wounds().empty())
	{
		Unleash(EStage::Duel, Player);
		return;
	}
	const CityLayout::Scene& Places = Game->City()->Layout().Places;
	const FVector Door = Place(Places.AmbushDoor);
	const FVector Here = Guard->BodyFrame().GetLocation(), There = Player.BodyFrame().GetLocation();
	if (!bStepsOut)
	{
		bStepsOut = Clock > PeakOpeningRules::AmbushAfter || (Clock > 1.0 && FVector::Dist2D(There, Door) < PeakOpeningRules::AmbushDistance && FVector::DotProduct(There - Door, Peak::ToUnreal(Places.Top.X)) > -200.0)
			|| (Clock > 2.5 && FVector::Dist2D(There, Door) < PeakOpeningRules::AmbushDistance);
		return;
	}
	const FVector Way = Door - Here;
	const bool bThere = Way.Size2D() < 25.0;
	const bool bSees = GuardSees(Player);
	const bool bStops = bThere || bSees;
	const FRotator Facing = FMath::RInterpTo(Guard->GetActorRotation(), FRotator(0.0, (bStops ? There - Here : Way).Rotation().Yaw, 0.0), GetWorld()->GetDeltaSeconds(), 12.0f);
	Guard->SetActorRotation(Facing);
	// Still turning, he walks to the door all the same.
	const FVector Move = bStops ? FVector::ZeroVector : Facing.UnrotateVector(Way.GetSafeNormal2D());
	Guard->Intent.Move = FVector2D(Move.X, Move.Y);
	if (bThere && !bSees)
	{
		Unleash(EStage::Duel, Player); // he comes in to look
	}
	else if (bSees && FMath::Abs(FRotator::NormalizeAxis((There - Here).Rotation().Yaw - Facing.Yaw)) < 12.0) // a quarter of a second at most
	{
		Story->SetGoal(TEXT("Shoot!"));
		Unleash(EStage::Duel, Player);
	}
}

bool APeakOpening::GuardSees(const APeakCharacter& Player) const
{
	return APeakBot::ClearLine(GetWorld(), Guard->EyeLocation(), Player.ChestLocation(), Guard, &Player);
}

void APeakOpening::Unleash(EStage Next, APeakCharacter& Player)
{
	Stage = Next;
	Clock = 0.0;
	if (!IsValid(Guard) || !Guard->IsActive())
	{
		return;
	}
	Game->Sound()->Shout(Guard->HeadLocation(), 1.0f);
	GuardRounds = Guard->Weapon().Ammo();
	Guard->Intent = FPeakIntent();
	if (APeakBot* Mind = GetWorld()->SpawnActor<APeakBot>())
	{
		Mind->Possess(Guard);
		if (!GuardSees(Player))
		{
			Mind->HuntDown(Player, false); // he still has to be surprised, which is the chance to shoot first
		}
	}
}

void APeakOpening::SpawnSquad(const APeakCharacter& Player)
{
	const CityLayout& City = Game->City()->Layout();
	const int32 Goal = City.NearestNode(Peak::ToCore(Player.BodyFrame().GetLocation()));
	const int32 Storey = City.Nodes[static_cast<size_t>(Goal)].Storey;
	struct FStart
	{
		double Length = 0.0;
		FVector Feet;
	};
	TArray<FStart> Starts;
	for (int32 Index = 0; Index < static_cast<int32>(City.Nodes.size()); ++Index)
	{
		const NavNode& Node = City.Nodes[static_cast<size_t>(Index)];
		if (Node.Where != Region::Birch || Node.Storey > Storey - 2 || Node.Storey < Storey - 3)
		{
			continue;
		}
		const std::vector<int> Way = City.FindPath(Index, Goal);
		double Length = 0.0;
		for (size_t Leg = 1; Leg < Way.size(); ++Leg)
		{
			Length += PeakCore::Length(City.Nodes[static_cast<size_t>(Way[Leg])].Position - City.Nodes[static_cast<size_t>(Way[Leg - 1])].Position);
		}
		if (Length > PeakOpeningRules::SquadSprint)
		{
			Starts.Add({Length, Peak::ToUnreal(Node.Position)});
		}
	}
	Starts.Sort([](const FStart& A, const FStart& B) { return A.Length < B.Length; });
	static constexpr WeaponId Guns[FirstSquad::Size] = {WeaponId::M4A1, WeaponId::MP5A3, WeaponId::M4A1};
	for (const FStart& Start : Starts)
	{
		if (Squad.Num() >= SquadLeft)
		{
			break;
		}
		if (APeakCharacter* Person = Game->SpawnCrew(Start.Feet, FMath::FRandRange(-180.0, 180.0), Guns[Squad.Num()]))
		{
			Squad.Add(Person);
		}
	}
}

void APeakOpening::Alarm(APeakCharacter& Player, double Before)
{
	const auto Passed = [&](double Moment) { return Before < Moment && Clock >= Moment; };
	const FVector Here = Player.GetActorLocation();
	const FVector Below = Here + Peak::Along(Game->City()->Layout().Places.Top, FVector(-900.0, 500.0, -2.0 * PeakOpeningRules::StoreyHeight));
	if (Passed(1.5))
	{
		Story->SetGoal(TEXT("Get ready. Somebody heard that."));
	}
	if (Passed(3.0))
	{
		Game->Sound()->Shout(Below, 1.0f);
		Story->Tell(TEXT("Shouting, somewhere below."), 3.0);
	}
	// They fire at somebody else on the way.
	for (const double Burst : {5.0, 6.6, 9.5})
	{
		for (int32 Round = 0; Round < 4; ++Round)
		{
			if (Passed(Burst + 0.09 * Round))
			{
				Game->Sound()->Shot(WeaponId::M4A1, Below);
			}
		}
	}
	const double Feet = Player.BodyFrame().GetLocation().Z;
	if (Passed(PeakOpeningRules::SquadComes) && FirstSquad::Meets(Feet, Game->City()->Layout().Places.WakeUp.z)) // else the opening is over below
	{
		SpawnSquad(Player);
		Story->SetGoal(TEXT("They're running up the stairs. Lean out, shoot, get back."));
		Story->SetHint(TEXT("{lean} Lean   {aim} Aim"), 8.0);
	}
	if (Clock < PeakOpeningRules::SquadComes)
	{
		return;
	}

	const APeakCharacter* Nearest = nullptr;
	double Distance = 1.0e9;
	const bool bOrder = Clock >= NextOrder;
	for (const TObjectPtr<APeakCharacter>& Person : Squad)
	{
		if (!IsValid(Person) || !Person->IsActive())
		{
			continue;
		}
		const double Gap = FVector::Dist(Person->GetActorLocation(), Here);
		if (Gap < Distance)
		{
			Distance = Gap;
			Nearest = Person;
		}
		if (APeakBot* Mind = bOrder ? Cast<APeakBot>(Person->GetController()) : nullptr)
		{
			Mind->HuntDown(Player);
		}
	}
	if (bOrder)
	{
		NextOrder = Clock + 2.5;
	}
	if (Nearest && Clock >= NextShout)
	{
		// The closer they are, the more they shout.
		NextShout = Clock + FMath::GetMappedRangeValueClamped(FVector2D(600.0, 2500.0), FVector2D(2.2, 5.0), Distance) * FMath::FRandRange(0.8, 1.3);
		Game->Sound()->Shout(Nearest->HeadLocation(), 0.9f);
	}
	if (Nearest && !bClose && FMath::Abs(Nearest->GetActorLocation().Z - Here.Z) < 0.6 * PeakOpeningRules::StoreyHeight)
	{
		bClose = true;
		Story->Tell(TEXT("They are on this floor."), 3.0);
	}

	const bool bLeft = Here.Z < Game->City()->Layout().Places.WakeUp.z - 2.5 * PeakOpeningRules::StoreyHeight;
	if (!Nearest || Clock > PeakOpeningRules::AlarmEnds || bLeft)
	{
		Stage = EStage::Over;
		Clock = 0.0;
		Story->SetGoal(TEXT("Get down to the street."));
	}
}

void APeakOpening::AimLamp()
{
	const bool bLit = IsValid(Guard) && Guard->IsActive() && Stage != EStage::Over;
	Lamp->SetIntensity(bLit ? 45.0f : 0.0f);
	if (bLit)
	{
		const FRotator View = Guard->GetController() ? Guard->ViewRotation() : FRotator(-4.0, Guard->GetActorRotation().Yaw, 0.0);
		Lamp->SetWorldLocationAndRotation(Guard->ChestLocation() + View.RotateVector(FVector(45.0, 18.0, 0.0)), View);
	}
}
