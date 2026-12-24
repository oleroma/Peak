#include "PeakBot.h"

#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "PeakCharacter.h"
#include "PeakCity.h"
#include "PeakGameMode.h"
#include "PeakTypes.h"

namespace PeakBotDetail
{
constexpr double SightRange = 12000.0;
constexpr double HearingRange = 7000.0;
constexpr double MemorySeconds = 20.0;
constexpr double PeekDeg = 28.0;
constexpr double SeriousWound = 1.2; // ml/s, a hole that will not close in time by itself

FVector FeetOf(const APeakCharacter& Character)
{
	return Character.BodyFrame().GetLocation();
}

FVector RightOf(const AController& Controller)
{
	return FRotator(0.0, Controller.GetControlRotation().Yaw, 0.0).RotateVector(FVector(0.0, 1.0, 0.0));
}

double RandomSide()
{
	return FMath::RandBool() ? 1.0 : -1.0;
}

double RangeInMind(PeakCore::WeaponId Weapon)
{
	switch (Weapon)
	{
	case PeakCore::WeaponId::M870: return 1000.0;
	case PeakCore::WeaponId::Glock17: return 1500.0;
	case PeakCore::WeaponId::MP5A3: return 2500.0;
	default: return 7000.0;
	}
}
}

APeakBot::APeakBot()
{
	PrimaryActorTick.bCanEverTick = true;
	Phase = FMath::FRandRange(0.0, 100.0);
}

void APeakBot::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (InPawn)
	{
		SetControlRotation(FRotator(0.0, InPawn->GetActorRotation().Yaw, 0.0));
		LookYaw = InPawn->GetActorRotation().Yaw;
	}
	// Bots that appear together must not think in the same frame.
	Now = GetWorld()->GetTimeSeconds();
	NextSense = Now + FMath::FRandRange(0.0, 0.15);
	NextPath = Now + FMath::FRandRange(0.0, 1.0);
}

void APeakBot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APeakCharacter* Me = Cast<APeakCharacter>(GetPawn());
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	if (!Me || !Mode || !Mode->City())
	{
		return;
	}
	Now = GetWorld()->GetTimeSeconds();
	if (!Me->IsActive())
	{
		Me->Intent = FPeakIntent();
		bBursting = bTriggerWasDown = bVisible = false;
		LeanWish = 0.0;
		return;
	}
	if (Now >= NextSense)
	{
		NextSense = Now + FMath::FRandRange(0.12, 0.17);
		Sense(*Me, *Mode);
	}

	const PeakCore::CityLayout& Layout = Mode->City()->Layout();
	MoveWish = FVector::ZeroVector;
	double LeanGoal = 0.0;
	const bool bTreating = CareForSelf(*Me);
	if (bTreating)
	{
		bExposed = false;
	}
	else if (PeekSide != 0.0)
	{
		DoPeek(*Me);
		LeanGoal = bExposed ? PeekSide * PeekLean : 0.0;
	}
	else if (Enemy.IsValid())
	{
		if (Errand == EErrand::Hide || bVisible)
		{
			DoFight(*Me, Layout);
		}
		else
		{
			DoSearch(*Me, Layout);
		}
	}
	else
	{
		DoPatrol(*Me, *Mode);
	}

	Aim(*Me, DeltaSeconds);
	const bool bTrigger = !bTreating && PullTrigger(*Me, *Mode);
	bTriggerWasDown = bTrigger;
	// The lean flows like a thumbstick or a tilted pad would move it. The body limits the speed further.
	LeanWish = PeakCore::MoveTowards(LeanWish, LeanGoal, 140.0 * DeltaSeconds);

	const FVector Local = FRotator(0.0, GetControlRotation().Yaw, 0.0).UnrotateVector(MoveWish);
	FPeakIntent Wish;
	Wish.Move = FVector2D(Local.X, Local.Y);
	Wish.LeanTargetDeg = LeanWish;
	Wish.bCrouch = bTreating || Now < CrouchUntil;
	Wish.bAim = !bTreating && Enemy.IsValid() && Now - KnownTime < 4.0 && FVector::DistSquared(Me->GetActorLocation(), Known) > FMath::Square(400.0);
	Wish.bSprint = !Enemy.IsValid() && Errand == EErrand::Patrol && Route.Num() - RouteIndex > 12;
	Wish.bTrigger = bTrigger;
	Me->Intent = Wish;
}

// Senses

bool APeakBot::ClearLine(const UWorld* World, const FVector& From, const FVector& To, const AActor* IgnoreA, const AActor* IgnoreB)
{
	const APeakGameMode* Mode = APeakGameMode::Get(World);
	const APeakCity* City = Mode ? Mode->City() : nullptr;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PeakBotSight), false);
	if (IgnoreA)
	{
		Params.AddIgnoredActor(IgnoreA);
	}
	if (IgnoreB)
	{
		Params.AddIgnoredActor(IgnoreB);
	}
	const FVector Direction = (To - From).GetSafeNormal();
	FVector Start = From;
	for (int32 Pane = 0; Pane < 4; ++Pane)
	{
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, Start, To, ECC_Visibility, Params))
		{
			return true;
		}
		PeakCore::Surface Material = PeakCore::Surface::Concrete;
		double Thickness = 0.0;
		if (!City || !City->Inspect(Hit, Direction, Material, Thickness) || Material != PeakCore::Surface::Glass)
		{
			return false;
		}
		Start = Hit.ImpactPoint + Direction * (Thickness + 0.5);
		if (FVector::DotProduct(To - Start, Direction) <= 0.0)
		{
			return true;
		}
	}
	return false;
}

void APeakBot::Sense(APeakCharacter& Me, const APeakGameMode& Mode)
{
	const std::vector<PeakCore::Wound>& Wounds = Me.Body().Wounds();
	WoundUrgency = 0.0;
	for (const PeakCore::Wound& Wound : Wounds)
	{
		if (!Wound.Treated)
		{
			WoundUrgency = FMath::Max(WoundUrgency, Wound.External + (Wound.ChestOpen ? 4.0 : 0.0));
		}
	}
	const bool bHit = static_cast<int32>(Wounds.size()) > WoundCount;
	WoundCount = static_cast<int32>(Wounds.size());

	if (Enemy.IsValid() ? !Enemy->IsActive() || Now - KnownTime > PeakBotDetail::MemorySeconds : bVisible || PeekSide != 0.0)
	{
		Forget();
	}

	const FVector Eye = Me.EyeLocation();
	const FVector Forward = Me.ViewRotation().Vector();
	APeakCharacter* Seen = nullptr;
	double SeenDistance = PeakBotDetail::SightRange;
	bool bSeenHeadOnly = false;
	for (const TObjectPtr<APeakCharacter>& Entry : Mode.Characters())
	{
		APeakCharacter* Other = Entry.Get();
		if (!IsValid(Other) || Other->Team == Me.Team || !Other->IsActive())
		{
			continue;
		}
		Listen(Me, *Other);
		const FVector Chest = Other->ChestLocation();
		const FVector Offset = Chest - Eye;
		const double Distance = Offset.Size();
		// Someone close enough to be felt needs no look. Otherwise about 110 degrees across.
		if (Distance >= SeenDistance || (Distance > 200.0 && FVector::DotProduct(Offset, Forward) < 0.57 * Distance))
		{
			continue;
		}
		const bool bChest = ClearLine(GetWorld(), Eye, Chest, &Me, Other);
		if (bChest || ClearLine(GetWorld(), Eye, Other->HeadLocation(), &Me, Other))
		{
			Seen = Other;
			SeenDistance = Distance;
			bSeenHeadOnly = !bChest;
		}
	}

	if (Seen)
	{
		if (!bVisible || Enemy.Get() != Seen)
		{
			// Someone who comes back into view where they were expected is noticed sooner.
			const bool bExpected = Enemy.Get() == Seen && Now - LastSeenTime < 4.0;
			SpottedAt = Now;
			Reaction = bExpected ? FMath::FRandRange(0.2, 0.35) : FMath::FRandRange(0.3, 0.7);
			TrackTime = bExpected ? TrackTime : 0.0;
		}
		Enemy = Seen;
		bVisible = true;
		bOnlyHead = bSeenHeadOnly;
		bSeenThisPeek |= bExposed;
		LastSeenTime = Now;
		Suspect(*Seen, 0.0);
	}
	else
	{
		bVisible = false;
		if (Enemy.IsValid() && Now - LastSeenTime < 0.5)
		{
			Suspect(*Enemy, 0.0); // everyone can guess the next few steps
		}
	}

	if (bHit)
	{
		APeakCharacter* Attacker = Me.LastAttacker.Get();
		if (!bVisible && IsValid(Attacker) && Attacker->Team != Me.Team && Attacker->IsActive())
		{
			Suspect(*Attacker, 0.05);
		}
		if (bExposed)
		{
			bExposed = false;
			HiddenSince = Now;
			PhaseUntil = Now + FMath::FRandRange(1.0, 2.0);
		}
	}

	// The moment a corner is reached: upright nothing is visible yet, but a lean would already show it.
	if (Enemy.IsValid() && !bVisible && PeekSide == 0.0 && Errand != EErrand::Hide && !bSearched && Now >= NextCover
		&& Now - KnownTime < 10.0 && FMath::Abs(Me.LeanDeg()) < 5.0)
	{
		FindPeek(Me, 0);
	}
}

void APeakBot::Listen(const APeakCharacter& Me, APeakCharacter& Other)
{
	// A magazine that got lighter since the last look means shots.
	FHeard& Last = Heard.FindOrAdd(&Other);
	const PeakCore::WeaponId Gun = Other.Weapon().Current();
	const int32 Ammo = Other.Weapon().Ammo();
	const bool bShot = Gun == Last.Gun && Ammo < Last.Ammo;
	Last.Gun = Gun;
	Last.Ammo = Ammo;
	const double Distance = FVector::Dist(Me.GetActorLocation(), Other.GetActorLocation());
	if (bShot && Distance < PeakBotDetail::HearingRange && Now - LastSeenTime > 1.0)
	{
		Suspect(Other, 0.12);
	}
}

/** Doubt is the error of the guess as a share of the distance. */
void APeakBot::Suspect(APeakCharacter& Other, double Doubt)
{
	Enemy = &Other;
	KnownTime = Now;
	bFreshTrail = true;
	bSearched = false;
	FVector Error = FVector::ZeroVector;
	if (Doubt > 0.0 && GetPawn())
	{
		const double Reach = Doubt * FVector::Dist(GetPawn()->GetActorLocation(), Other.GetActorLocation());
		Error = FVector(FMath::FRandRange(-Reach, Reach), FMath::FRandRange(-Reach, Reach), 0.0);
	}
	Known = (bVisible && bOnlyHead ? Other.HeadLocation() : Other.ChestLocation()) + Error;
	KnownFeet = PeakBotDetail::FeetOf(Other) + Error;
}

void APeakBot::Forget()
{
	Enemy.Reset();
	bVisible = false;
	TrackTime = 0.0;
	EndPeek(0.0);
	Begin(EErrand::Patrol);
}

// Walking

void APeakBot::ClearRoute()
{
	Route.Reset();
	RouteIndex = 0;
	RouteGoal = INDEX_NONE;
}

void APeakBot::Begin(EErrand NewErrand)
{
	if (Errand != NewErrand)
	{
		Errand = NewErrand;
		ClearRoute();
	}
}

void APeakBot::SetCourse(const APeakCharacter& Me, const PeakCore::CityLayout& Layout, int32 Goal)
{
	if (Now < NextPath || Goal < 0)
	{
		return;
	}
	NextPath = Now + FMath::FRandRange(1.0, 1.4);
	ClearRoute();
	const FVector Feet = PeakBotDetail::FeetOf(Me);
	int32 Start = Layout.NearestNode(Peak::ToCore(Feet));
	if (Start < 0)
	{
		return;
	}
	const std::vector<int>& Links = Layout.Nodes[static_cast<size_t>(Start)].Links;
	if (StuckCount > 0 && !Links.empty())
	{
		// The nearest node may be behind a wall, so another one gets a try.
		Start = Links[static_cast<size_t>(FMath::RandRange(0, static_cast<int32>(Links.size()) - 1))];
	}
	for (const int Node : Layout.FindPath(Start, Goal))
	{
		Route.Add(Peak::ToUnreal(Layout.Nodes[static_cast<size_t>(Node)].Position));
	}
	if (Route.Num() == 0)
	{
		return;
	}
	RouteGoal = Goal;
	if (Route.Num() > 1)
	{
		// Already on the first leg: do not walk back to its start.
		const FVector Leg = Route[1] - Route[0];
		const double Along = FVector::DotProduct(Feet - Route[0], Leg) / FMath::Max(Leg.SizeSquared(), 1.0);
		if (Along > 0.0 && Along <= 1.0 && FVector::DistSquared(Feet, Route[0] + Leg * Along) < FMath::Square(40.0))
		{
			RouteIndex = 1;
		}
	}
}

/** Moves along the route. Returns false when there is nowhere to go. */
bool APeakBot::Walk(const APeakCharacter& Me, double Pace)
{
	const FVector Feet = PeakBotDetail::FeetOf(Me);
	if (Now < SidestepUntil)
	{
		const FVector Side = PeakBotDetail::RightOf(*this) * SidestepSide;
		MoveWish = IsFloorAhead(Me, Side * 60.0) ? Side * 0.7 : FVector::ZeroVector;
		StuckSince = LastWalk = Now;
		return true;
	}
	while (RouteIndex < Route.Num())
	{
		const FVector Offset = Route[RouteIndex] - Feet;
		if (Offset.Size2D() > 60.0 || FMath::Abs(Offset.Z) > 120.0)
		{
			break;
		}
		++RouteIndex;
		StuckCount = 0;
	}
	if (RouteIndex >= Route.Num())
	{
		return false;
	}
	if (Now - LastWalk > 0.3 || FVector::DistSquared(Feet, StuckAt) > FMath::Square(25.0))
	{
		StuckAt = Feet;
		StuckSince = Now;
	}
	LastWalk = Now;
	const FVector Offset = Route[RouteIndex] - Feet;
	if (Now - StuckSince > 1.5 || FMath::Abs(Offset.Z) > 450.0) // blocked, or fell off
	{
		++StuckCount;
		SidestepUntil = Now + 0.5;
		SidestepSide = PeakBotDetail::RandomSide();
		ClearRoute();
		bFreshTrail = true;
		return false;
	}
	MoveWish = Offset.GetSafeNormal2D() * Pace;
	return true;
}

bool APeakBot::IsFloorAhead(const APeakCharacter& Me, const FVector& Offset) const
{
	const FVector Spot = PeakBotDetail::FeetOf(Me) + Offset;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PeakBotFloor), false, &Me);
	FHitResult Hit;
	return GetWorld()->LineTraceSingleByChannel(Hit, Spot + FVector(0.0, 0.0, 60.0), Spot - FVector(0.0, 0.0, 60.0), ECC_Visibility, Params);
}

void APeakBot::DoPatrol(const APeakCharacter& Me, const APeakGameMode& Mode)
{
	Begin(EErrand::Patrol);
	if (Walk(Me, 0.75))
	{
		return;
	}
	if (HasArrived())
	{
		WaitUntil = Now + FMath::FRandRange(0.3, 2.0);
		ClearRoute();
	}
	if (Now < WaitUntil || Now < NextPath)
	{
		return;
	}
	// Patrols gravitate to where the player is, or the two would never meet in 70 storeys.
	const FVector Feet = PeakBotDetail::FeetOf(Me);
	FVector Centre = Feet;
	for (const TObjectPtr<APeakCharacter>& Character : Mode.Characters())
	{
		if (IsValid(Character) && Character->Team != Me.Team && Character->Body().Alive())
		{
			Centre = PeakBotDetail::FeetOf(*Character);
		}
	}
	const std::vector<PeakCore::NavNode>& Nodes = Mode.City()->Layout().Nodes;
	int32 Goal = INDEX_NONE;
	double BestScore = 1.0e30;
	for (int32 Try = 0; Try < 60 && BestScore > 0.0 && !Nodes.empty(); ++Try)
	{
		const int32 Index = FMath::RandRange(0, static_cast<int32>(Nodes.size()) - 1);
		const FVector Place = Peak::ToUnreal(Nodes[static_cast<size_t>(Index)].Position);
		const double Score = FMath::Max(FMath::Abs(Place.Z - Centre.Z) - 400.0, 0.0) * 4.0
			+ FMath::Max(FVector::Dist2D(Place, Centre) - 2500.0, 0.0) + FMath::Max(600.0 - FVector::Dist(Place, Feet), 0.0);
		if (Score < BestScore)
		{
			BestScore = Score;
			Goal = Index;
		}
	}
	SetCourse(Me, Mode.City()->Layout(), Goal);
}

void APeakBot::DoSearch(const APeakCharacter& Me, const PeakCore::CityLayout& Layout)
{
	Begin(EErrand::Search);
	if (bFreshTrail && Now >= NextPath && Now >= SidestepUntil)
	{
		bFreshTrail = false;
		SetCourse(Me, Layout, Layout.NearestNode(Peak::ToCore(KnownFeet)));
	}
	// Slow near the last sighting: rushing round the corner would waste the chance to peek it.
	const bool bNear = FVector::DistSquared(PeakBotDetail::FeetOf(Me), KnownFeet) < FMath::Square(1500.0);
	if (Walk(Me, bNear ? 0.45 : 0.8) || Now < NextPath)
	{
		return;
	}
	// Nobody here, or no way there: look around nearby until the memory fades.
	bSearched = true;
	int32 Goal = HasArrived() ? RouteGoal : Layout.NearestNode(Peak::ToCore(PeakBotDetail::FeetOf(Me)));
	for (int32 Hop = 0; Hop < 4 && Goal >= 0; ++Hop)
	{
		const std::vector<int>& Links = Layout.Nodes[static_cast<size_t>(Goal)].Links;
		if (!Links.empty())
		{
			Goal = Links[static_cast<size_t>(FMath::RandRange(0, static_cast<int32>(Links.size()) - 1))];
		}
	}
	SetCourse(Me, Layout, Goal);
}

void APeakBot::DoFight(const APeakCharacter& Me, const PeakCore::CityLayout& Layout)
{
	const bool bWounded = WoundUrgency > PeakBotDetail::SeriousWound && Now >= NextTreatment;
	const bool bHelpless = bWounded || Me.Weapon().Reloading() || Me.Weapon().Ammo() == 0;
	if (Errand == EErrand::Hide)
	{
		if (Walk(Me, 1.0))
		{
			return;
		}
		// Out of sight there is time to bandage and reload. Still in sight, it has to be fought out.
		if (!bVisible && bHelpless && HasArrived())
		{
			return;
		}
		Begin(EErrand::Search);
		return;
	}
	if (!Reacted())
	{
		return;
	}
	Begin(EErrand::Search);

	if (Now >= NextCover)
	{
		NextCover = Now + FMath::FRandRange(0.7, 1.0);
		if (FindPeek(Me, 5))
		{
			return;
		}
	}
	if (bHelpless && Now >= NextHide)
	{
		NextHide = Now + 1.5;
		if (FindHiding(Me, Layout))
		{
			return;
		}
		CrouchUntil = Now + 1.0;
	}

	if (FVector::Dist(Me.GetActorLocation(), Known) > PeakBotDetail::RangeInMind(Me.Weapon().Current()))
	{
		if (bFreshTrail && Now >= NextPath)
		{
			bFreshTrail = false;
			SetCourse(Me, Layout, Layout.NearestNode(Peak::ToCore(KnownFeet)));
		}
		if (Walk(Me, 0.7))
		{
			return;
		}
	}
	// Standing still is deadly. Half of the time that is a risk worth taking for the aim.
	if (Now >= StrafeUntil)
	{
		StrafeUntil = Now + FMath::FRandRange(0.6, 1.4);
		StrafeSide = FMath::RandBool() ? PeakBotDetail::RandomSide() : 0.0;
	}
	const FVector Side = PeakBotDetail::RightOf(*this) * StrafeSide;
	if (StrafeSide != 0.0 && IsFloorAhead(Me, Side * 70.0))
	{
		MoveWish = Side * 0.5;
	}
}

/** The nearest place a few nodes away that the enemy cannot see. The search tree already is the route. */
bool APeakBot::FindHiding(const APeakCharacter& Me, const PeakCore::CityLayout& Layout)
{
	struct FStep
	{
		int32 Node;
		int32 Parent;
	};
	TArray<FStep> Steps;
	const int32 Start = Layout.NearestNode(Peak::ToCore(PeakBotDetail::FeetOf(Me)));
	if (Start < 0)
	{
		return false;
	}
	Steps.Add({Start, INDEX_NONE});
	for (int32 Index = 0; Index < Steps.Num() && Index < 14; ++Index)
	{
		const PeakCore::NavNode& Node = Layout.Nodes[static_cast<size_t>(Steps[Index].Node)];
		const FVector Place = Peak::ToUnreal(Node.Position);
		if (FVector::DistSquared(Place, KnownFeet) > FMath::Square(300.0)
			&& !ClearLine(GetWorld(), Known, Place + FVector(0.0, 0.0, 150.0), &Me, Enemy.Get())
			&& !ClearLine(GetWorld(), Known, Place + FVector(0.0, 0.0, 70.0), &Me, Enemy.Get()))
		{
			Begin(EErrand::Hide);
			ClearRoute();
			for (int32 At = Index; At != INDEX_NONE; At = Steps[At].Parent)
			{
				Route.Insert(Peak::ToUnreal(Layout.Nodes[static_cast<size_t>(Steps[At].Node)].Position), 0);
			}
			RouteGoal = Steps[Index].Node;
			return true;
		}
		for (const int Link : Node.Links)
		{
			if (Steps.Num() < 40 && !Steps.ContainsByPredicate([Link](const FStep& Step) { return Step.Node == Link; }))
			{
				Steps.Add({Link, Index});
			}
		}
	}
	return false;
}

// Peeking

double APeakBot::LeanNeeded(const APeakCharacter& Me, double Side, const FVector& Shift) const
{
	for (const double Angle : {0.5 * PeakBotDetail::PeekDeg, 0.75 * PeakBotDetail::PeekDeg, PeakBotDetail::PeekDeg})
	{
		if (ClearLine(GetWorld(), Me.EyeLocationAtLean(Side * Angle) + Shift, Known, &Me, Enemy.Get()))
		{
			return Angle;
		}
	}
	return 0.0;
}

bool APeakBot::FindPeek(const APeakCharacter& Me, int32 Steps)
{
	// Leaning moves the eye sideways, so it only tells something about an enemy in front.
	const FVector Upright = Me.EyeLocationAtLean(0.0);
	const double Yaw = GetControlRotation().Yaw;
	if (FMath::Abs(FRotator::NormalizeAxis((Known - Upright).Rotation().Yaw - Yaw)) > 30.0
		|| FVector::DistSquared(Known, Upright) < FMath::Square(200.0))
	{
		return false;
	}
	const FVector Right = PeakBotDetail::RightOf(*this);
	const double FirstSide = PeakBotDetail::RandomSide();
	for (int32 Step = 0; Step <= Steps; ++Step)
	{
		for (const double Side : {FirstSide, -FirstSide})
		{
			FVector Shift = Right * (-Side * 30.0 * Step);
			if (ClearLine(GetWorld(), Upright + Shift, Known, &Me, Enemy.Get()) || LeanNeeded(Me, Side, Shift) == 0.0)
			{
				continue;
			}
			// A bit further behind the edge hides the shoulder as well, if the lean still reaches.
			const FVector Deeper = Shift - Right * (Side * 14.0);
			if (LeanNeeded(Me, Side, Deeper) > 0.0)
			{
				Shift = Deeper;
			}
			const FVector Hip = Me.GetActorLocation();
			const FVector Way = Shift.GetSafeNormal() * (Shift.Size() + 25.0);
			if (!IsFloorAhead(Me, Shift) || (Step > 0 && !ClearLine(GetWorld(), Hip, Hip + Way, &Me)))
			{
				continue;
			}
			PeekSide = Side;
			PeekSpot = PeakBotDetail::FeetOf(Me) + Shift;
			PeekMisses = 0;
			PeekGiveUp = Now + 2.0;
			bExposed = bBurstDone = false;
			// Coming to a corner, the first look follows at once.
			PhaseUntil = bVisible ? Now + 0.4 : Now;
			HiddenSince = Now;
			CrouchUntil = Now < CrouchUntil ? Now + 60.0 : 0.0; // the lines were checked at this height
			ClearRoute();
			return true;
		}
	}
	return false;
}

void APeakBot::EndPeek(double Pause)
{
	if (PeekSide != 0.0)
	{
		CrouchUntil = 0.0;
	}
	PeekSide = 0.0;
	bExposed = false;
	NextCover = FMath::Max(NextCover, Now + Pause);
}

void APeakBot::DoPeek(const APeakCharacter& Me)
{
	const PeakCore::WeaponAction& Gun = Me.Weapon();
	const bool bEmpty = Gun.Ammo() == 0;
	const bool bWounded = WoundUrgency > PeakBotDetail::SeriousWound && Now >= NextTreatment;
	if (bExposed)
	{
		// Back behind the corner after every burst, and never stay out with nothing to shoot.
		if (bBurstDone || bEmpty || Gun.Reloading() || bWounded || (Now >= PhaseUntil && !bBursting))
		{
			bExposed = false;
			HiddenSince = Now;
			PhaseUntil = Now + FMath::FRandRange(0.5, 1.4);
			PeekMisses = bSeenThisPeek ? 0 : PeekMisses + 1;
		}
		bBurstDone = false;
		return;
	}
	bBurstDone = false;

	const FVector Offset = PeekSpot - PeakBotDetail::FeetOf(Me);
	const double Distance = Offset.Size2D();
	if (Distance > 12.0)
	{
		if (Now > PeekGiveUp)
		{
			EndPeek(2.0);
			return;
		}
		MoveWish = Offset.GetSafeNormal2D() * FMath::Clamp(Distance / 80.0, 0.15, 1.0);
		HiddenSince = Now;
		return;
	}
	PeekGiveUp = Now + 2.0;
	if (PeekMisses >= 3)
	{
		EndPeek(3.0); // the enemy has moved on, so go and look
		return;
	}
	if (bVisible && Now - HiddenSince > 0.6)
	{
		EndPeek(0.2); // seen while upright: this corner no longer covers anything
		return;
	}
	if (Now < PhaseUntil || bEmpty || Gun.Reloading() || bWounded)
	{
		return;
	}
	const double Needed = LeanNeeded(Me, PeekSide, FVector::ZeroVector);
	PeekLean = FMath::Min((Needed > 0.0 ? Needed : PeakBotDetail::PeekDeg) + 4.0, PeakCore::LeanPose::FullLeanDeg);
	bExposed = true;
	bSeenThisPeek = false;
	PhaseUntil = Now + FMath::FRandRange(1.3, 2.3);
}

// Hands

bool APeakBot::CareForSelf(APeakCharacter& Me)
{
	const double Unseen = Now - LastSeenTime;
	if (Me.Body().Treating())
	{
		if (!bVisible)
		{
			NextTreatment = Now + 0.5; // the next look at the wounds has to come before another try
			return true;
		}
		Me.ToggleTreatment();
		NextTreatment = Now + 1.0;
		return false;
	}
	if (WoundUrgency > PeakBotDetail::SeriousWound && Now >= NextTreatment && !bVisible && !bExposed && Unseen > (PeekSide != 0.0 ? 0.7 : 1.5))
	{
		Me.ToggleTreatment();
		if (Me.Body().Treating())
		{
			return true;
		}
		NextTreatment = Now + 10.0; // nothing these hands can do
	}

	const PeakCore::WeaponAction& Gun = Me.Weapon();
	const int32 Magazine = Gun.Spec().MagazineSize;
	const bool bSafe = !bVisible && !bExposed && Unseen > (PeekSide != 0.0 ? 0.4 : 2.0);
	if (!Gun.Reloading() && (Gun.Ammo() == 0 || (bSafe && Gun.Ammo() * 2 < Magazine)))
	{
		Me.Reload();
	}
	return false;
}

void APeakBot::Aim(APeakCharacter& Me, double DeltaSeconds)
{
	const FVector Eye = Me.EyeLocation();
	const FRotator Current = GetControlRotation();
	FRotator Want(0.0, LookYaw, 0.0);
	double Speed = 150.0;
	const bool bTrack = bVisible && Enemy.IsValid();
	if (bTrack)
	{
		const PeakCore::Function Condition = Me.Body().GetFunction();
		FVector Point = bOnlyHead ? Enemy->HeadLocation() : Enemy->ChestLocation();
		const double Range = FVector::Dist(Eye, Point);
		Point += Enemy->GetVelocity() * (Range / 100.0 / Me.Weapon().Spec().Round.MuzzleVelocity);
		Want = (Point - Eye).Rotation();
		TrackTime += Reacted() ? DeltaSeconds : 0.0;
		const double Error = (2.4 * FMath::Exp(-TrackTime / 0.8) + 0.65) * (1.0 + Range / 5000.0) + 0.5 * Condition.SwayDeg;
		const double Clock = Now + Phase;
		Want.Yaw += Error * (0.7 * FMath::Sin(Clock * 1.9) + 0.3 * FMath::Sin(Clock * 4.7));
		Want.Pitch += 0.7 * Error * (0.7 * FMath::Sin(Clock * 2.3 + 1.0) + 0.3 * FMath::Sin(Clock * 5.3));
		// Pull the muzzle back down, less than perfectly.
		const FRotator Kick = Me.ViewRotation() - Current;
		Want.Pitch -= 0.6 * FRotator::NormalizeAxis(Kick.Pitch);
		Want.Yaw -= 0.6 * FRotator::NormalizeAxis(Kick.Yaw);
		// Until the reaction time is over the eyes have it, but the hands have not moved.
		Speed = Reacted() ? 260.0 * FMath::Max(Condition.Handling, 0.3) : 40.0;
	}
	else
	{
		TrackTime *= FMath::Exp(-DeltaSeconds / 3.0);
		if (Enemy.IsValid() && !bSearched && FMath::Abs(Known.Z - Eye.Z) < 250.0)
		{
			Want = (Known - Eye).Rotation();
			Speed = 220.0;
		}
		else
		{
			if (RouteIndex < Route.Num())
			{
				const FVector Ahead = Route[FMath::Min(RouteIndex + 1, Route.Num() - 1)] + FVector(0.0, 0.0, 155.0) - Eye;
				if (Ahead.Size2D() > 80.0)
				{
					Want = Ahead.Rotation();
					LookYaw = Want.Yaw;
				}
			}
			Want.Yaw += 30.0 * FMath::Sin((Now + Phase) * 0.9);
		}
	}
	Want.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Want.Pitch), -80.0, 80.0);

	FVector2D Turn(FRotator::NormalizeAxis(Want.Yaw - Current.Yaw), FRotator::NormalizeAxis(Want.Pitch - Current.Pitch));
	const double Left = Turn.Size();
	const double Step = FMath::Min(Left * (1.0 - FMath::Exp(-11.0 * DeltaSeconds)), Speed * DeltaSeconds);
	Turn *= Left > 1.0e-4 ? Step / Left : 0.0;
	AimOff = Left - Step;
	const FRotator Next(FRotator::NormalizeAxis(Current.Pitch) + Turn.Y, Current.Yaw + Turn.X, 0.0);
	SetControlRotation(Next);
	// Only player and AI controllers turn their pawn by themselves.
	Me.FaceRotation(Next, static_cast<float>(DeltaSeconds));
}

bool APeakBot::IsMateInFront(const APeakCharacter& Me, const APeakGameMode& Mode) const
{
	const FVector Eye = Me.EyeLocation();
	const FVector Direction = Me.ViewRotation().Vector();
	const double Reach = FVector::Dist(Eye, Known) + 800.0; // bullets go through people
	for (const TObjectPtr<APeakCharacter>& Character : Mode.Characters())
	{
		if (!IsValid(Character) || Character.Get() == &Me || Character->Team != Me.Team || !Character->Body().Alive())
		{
			continue;
		}
		const FVector Offset = Character->ChestLocation() - Eye;
		const double Along = FVector::DotProduct(Offset, Direction);
		if (Along > 0.0 && Along < Reach && (Offset - Direction * Along).SizeSquared() < FMath::Square(60.0 + 0.02 * Along))
		{
			return true;
		}
	}
	return false;
}

bool APeakBot::PullTrigger(const APeakCharacter& Me, const APeakGameMode& Mode)
{
	const PeakCore::WeaponAction& Gun = Me.Weapon();
	const PeakCore::WeaponSpec& Spec = Gun.Spec();
	// A pump gun shoots in the middle of loading, but it should have a few shells by then.
	const bool bReady = Gun.Ammo() > 0 && (!Gun.Reloading() || (Spec.Mode == PeakCore::FireMode::Pump && Gun.Ammo() >= 3));
	if (!Reacted() || !Enemy.IsValid() || !bReady)
	{
		bBurstDone |= bBursting;
		bBursting = false;
		return false;
	}
	const double Range = FVector::Dist(Me.EyeLocation(), Known);
	const bool bAuto = Spec.Mode == PeakCore::FireMode::Auto;
	if (bBursting && Now >= BurstEnd)
	{
		bBursting = false;
		bBurstDone = true;
		NextBurst = Now + (Range < 800.0 ? FMath::FRandRange(0.15, 0.35) : Range < 2500.0 ? FMath::FRandRange(0.35, 0.7) : FMath::FRandRange(0.6, 1.1));
		return false;
	}
	if (!bBursting && Now < NextBurst)
	{
		return false;
	}
	const double Tolerance = FMath::RadiansToDegrees(FMath::Atan2(22.0, Range)) + 0.4;
	if (!bBursting && (AimOff > Tolerance || (Range > 800.0 && Me.AimAlpha() < 0.7)))
	{
		return false;
	}
	if (IsMateInFront(Me, Mode))
	{
		bBursting = false;
		NextBurst = Now + 0.2;
		return false;
	}
	if (!bBursting)
	{
		bBursting = true;
		const int32 Rounds = Range < 800.0 ? FMath::RandRange(6, 11) : Range < 2500.0 ? FMath::RandRange(3, 6) : FMath::RandRange(2, 3);
		BurstEnd = bAuto ? Now + (Rounds - 0.5) * 60.0 / Spec.RoundsPerMinute
			: Spec.Mode == PeakCore::FireMode::Pump ? Now + 0.3 : Now + FMath::RandRange(2, 4) * 0.25;
		NextPull = Now;
		// Kneeling steadies nothing that is hidden by it, so the lower line is checked first.
		if (PeekSide == 0.0 && Now >= CrouchUntil && FMath::FRand() < 0.2f
			&& ClearLine(GetWorld(), Me.EyeLocation() - FVector(0.0, 0.0, 48.0), Known, &Me, Enemy.Get()))
		{
			CrouchUntil = Now + FMath::FRandRange(1.5, 3.5);
		}
	}
	if (bAuto)
	{
		return true;
	}
	// One pull, one shot: the finger has to come off in between.
	if (bTriggerWasDown || Now < NextPull)
	{
		return false;
	}
	NextPull = Now + (Range < 800.0 ? 0.17 : 0.3);
	return true;
}
