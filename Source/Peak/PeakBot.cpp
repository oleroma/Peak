#include "PeakBot.h"

#include "CollisionQueryParams.h"
#include "Core/Exposure.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "PeakCharacter.h"
#include "PeakCity.h"
#include "PeakGameMode.h"
#include "PeakTypes.h"

namespace PeakBotDetail
{
constexpr double SearchPace = 0.5;
constexpr double StoreyHeight = PeakCore::CityLayout::StoreyHeight;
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

/** Guests are nobody's enemy. */
bool AreEnemies(const APeakCharacter& A, const APeakCharacter& B)
{
	return A.Team != B.Team && A.Team != 2 && B.Team != 2;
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
	Now = LastSense = MoodSince = GetWorld()->GetTimeSeconds();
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
		// With the gun on a corner every twentieth of a second counts.
		NextSense = Now + (bExpected && bVisible ? 0.04 : FMath::FRandRange(0.1, 0.15));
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
		else if (Mood == PeakCore::CrewMood::Fighting)
		{
			DoHold(*Me);
		}
		else
		{
			DoSearch(*Me, Layout);
		}
	}
	else
	{
		DoRounds(*Me, *Mode);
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
	const bool bRunning = IsRunning(*Me); // nobody sprints with the gun at the eye
	Wish.bAim = !bTreating && !bRunning && Enemy.IsValid() && Mood != PeakCore::CrewMood::Suspicious && Now - KnownTime < 4.0 && FVector::DistSquared(Me->GetActorLocation(), Known) > FMath::Square(400.0);
	Wish.bSprint = (!Enemy.IsValid() && Errand == EErrand::Patrol && Route.Num() - RouteIndex > 16) || bRunning;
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

FVector APeakBot::PartLocation(const APeakCharacter& Body, EPart Part)
{
	if (Part == EPart::Chest)
	{
		return Body.ChestLocation();
	}
	if (Part == EPart::Head)
	{
		return Body.HeadLocation();
	}
	if (Part == EPart::Hands)
	{
		// Zones 6 and 7 are the left arm, which holds the gun farthest out.
		return Body.BodyFrame().TransformPosition(Peak::ToUnreal(PeakCore::BodyZones(Body.BodyPosture())[7].B));
	}
	// The legs stay planted in a lean, which is what makes leaning safer than stepping out.
	const FVector Feet = PeakBotDetail::FeetOf(Body);
	const double Tall = FMath::Clamp((Body.HeadLocation().Z - Feet.Z) / 166.0, 0.2, 1.0);
	return Feet + FVector(0.0, 0.0, (Part == EPart::Hip ? 92.0 : 45.0) * Tall);
}

double APeakBot::VisibleShare(const APeakCharacter& Me, const APeakCharacter& Other) const
{
	const FVector Eye = Me.EyeLocation();
	const FTransform Frame = Other.BodyFrame();
	return PeakCore::ExposedOutline(PeakCore::BodyZones(Other.BodyPosture()), Peak::ToCore(Frame.InverseTransformPosition(Eye)), [&](const PeakCore::Vec3& Point)
	{
		return ClearLine(GetWorld(), Eye, Frame.TransformPosition(Peak::ToUnreal(Point)), &Me, &Other);
	});
}

APeakCharacter* APeakBot::Look(const APeakCharacter& Me, const APeakGameMode& Mode, double& OutRate, EPart& OutPart) const
{
	const FVector Eye = Me.EyeLocation();
	const FVector Forward = Me.ViewRotation().Vector();
	APeakCharacter* Best = nullptr;
	OutRate = 0.0;
	for (const TObjectPtr<APeakCharacter>& Entry : Mode.Characters())
	{
		APeakCharacter* Other = Entry.Get();
		if (!IsValid(Other) || !PeakBotDetail::AreEnemies(Me, *Other) || !Other->IsActive())
		{
			continue;
		}
		const FVector Offset = Other->ChestLocation() - Eye;
		PeakCore::Sighting View;
		View.DistanceCm = Offset.Size();
		View.OffAxisDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Offset.GetSafeNormal(), Forward), -1.0, 1.0)));
		View.SpeedCmS = Other->GetVelocity().Size();
		View.Low = Other->HeadLocation().Z - PeakBotDetail::FeetOf(*Other).Z < 140.0;
		if (PeakCore::NoticeRate(View, Mood) <= OutRate)
		{
			continue; // not in view at all, or harder to notice than the last one: no traces needed
		}
		bool bShows[static_cast<int32>(EPart::Count)] = {};
		EPart First = EPart::Count;
		for (int32 Index = 0; Index < static_cast<int32>(EPart::Count); ++Index)
		{
			const EPart Part = static_cast<EPart>(Index);
			bShows[Index] = ClearLine(GetWorld(), Eye, PartLocation(*Other, Part), &Me, Other);
			if (bShows[Index] && First == EPart::Count)
			{
				First = Part;
			}
		}
		View.Exposed = PeakCore::ExposedShare(bShows[static_cast<int32>(EPart::Head)], bShows[static_cast<int32>(EPart::Chest)],
			bShows[static_cast<int32>(EPart::Hip)], bShows[static_cast<int32>(EPart::Knees)]);
		if (bShows[static_cast<int32>(EPart::Hands)])
		{
			View.Exposed = FMath::Max(View.Exposed, 0.05); // a gun held round a corner
		}
		const double Rate = PeakCore::NoticeRate(View, Mood);
		if (Rate > OutRate)
		{
			OutRate = Rate;
			OutPart = First;
			Best = Other;
		}
	}
	return Best;
}

void APeakBot::Sense(APeakCharacter& Me, const APeakGameMode& Mode)
{
	const double Elapsed = FMath::Min(Now - LastSense, 0.5);
	LastSense = Now;
	const std::vector<PeakCore::Wound>& Wounds = Me.Body().Wounds();
	WoundUrgency = 0.0;
	for (const PeakCore::Wound& Wound : Wounds)
	{
		if (!Wound.Treated)
		{
			WoundUrgency = FMath::Max(WoundUrgency, Wound.External);
			// A shot leg keeps them on the floor until it is bandaged.
			const bool bLeg = Wound.Where == PeakCore::Zone::LeftLeg || Wound.Where == PeakCore::Zone::RightLeg;
			WoundUrgency = FMath::Max(WoundUrgency, bLeg ? PeakBotDetail::SeriousWound + 0.1 : 0.0);
		}
	}
	const bool bHit = static_cast<int32>(Wounds.size()) > WoundCount;
	WoundCount = static_cast<int32>(Wounds.size());

	if (Enemy.IsValid() ? !Enemy->IsActive() : !PeakCore::IsCalm(Mood))
	{
		Mood = PeakCore::CrewMood::Calming;
		MoodSince = Now;
		Forget();
	}

	for (const TObjectPtr<APeakCharacter>& Entry : Mode.Characters())
	{
		APeakCharacter* Other = Entry.Get();
		if (IsValid(Other) && PeakBotDetail::AreEnemies(Me, *Other) && Other->IsActive())
		{
			Listen(Me, *Other);
		}
	}

	double Rate = 0.0;
	EPart Part = EPart::Chest;
	APeakCharacter* Seen = Look(Me, Mode, Rate, Part);
	if (Seen)
	{
		const bool bNewFace = Watched.Get() != Seen;
		if (bNewFace)
		{
			Watched = Seen;
			Awareness = 0.0;
		}
		if (Now - InViewTime > 0.3 || bNewFace)
		{
			// Decided the moment they appear: everything after that counts as news.
			const FRotator Off = (PartLocation(*Seen, Part) - Me.EyeLocation()).Rotation() - GetControlRotation();
			const double OffAim = FVector2D(FRotator::NormalizeAxis(Off.Yaw), FRotator::NormalizeAxis(Off.Pitch)).Size();
			bExpected = Enemy.Get() == Seen && !bGunDown && PeakCore::IsExpected(Mood, Now - KnownTime, OffAim);
			const FVector Head = Seen->HeadLocation();
			Repeats = FVector::Dist(Head, LastHead) < PeakCore::CrewTuning::SamePlaceCm ? Repeats + 1 : 0;
			LastHead = Head;
			DangerLimit = PeakCore::DangerNeeded(FMath::FRand());
		}
		InViewTime = Now;
	}
	Awareness = Seen && bExpected ? 1.0 : PeakCore::StepAwareness(Awareness, Rate, Now - InViewTime, Elapsed);
	Danger = PeakCore::StepDanger(Danger, Seen && bExpected
		? PeakCore::DangerRate(VisibleShare(Me, *Seen), FVector::Dist(Seen->ChestLocation(), Me.EyeLocation()), Repeats) : 0.0, Elapsed);

	if (Seen && Awareness >= 1.0)
	{
		// Gone behind a post for a blink is still the same sighting.
		constexpr double Blink = 0.3;
		if (Enemy.Get() != Seen || (!bVisible && Now - LastSeenTime > Blink))
		{
			bWaiting = bExpected;
			SpottedAt = Now;
			Reaction = PeakCore::ReactionSeconds(FMath::FRand());
			TrackTime = 0.0;
			MissSide = FVector2D(PeakBotDetail::RandomSide(), FMath::FRandRange(-0.3, 0.15));
			NextCall = FMath::Max(NextCall, SpottedAt + Reaction + 1.0);
		}
		Enemy = Seen;
		bVisible = true;
		bGunDown = false;
		TrackTime = bWaiting ? FMath::Max(Danger - DangerLimit, 0.0) : TrackTime;
		const FVector Mark = PartLocation(*Seen, Part), Muzzle = Me.MuzzleLocation();
		const bool bWasBlocked = bMuzzleBlocked;
		// The barrel itself may be past the edge of a wall. The eye sees round it, the bullet does not.
		const FVector Eye = Me.EyeLocation();
		bMuzzleBlocked = !ClearLine(GetWorld(), Eye, Muzzle, &Me, Seen) || !ClearLine(GetWorld(), Muzzle, Mark, &Me, Seen);
		if (bMuzzleBlocked)
		{
			BlockedSince = bWasBlocked && Reacted() ? BlockedSince : Now; // nobody steps aside before he has reacted
			const FVector Side = PeakBotDetail::RightOf(*this) * 35.0;
			const auto Clears = [&](const FVector& Step) { return ClearLine(GetWorld(), Eye + Step, Muzzle + Step, &Me, Seen) && ClearLine(GetWorld(), Muzzle + Step, Mark, &Me, Seen); };
			const bool bRight = Clears(Side), bLeft = Clears(-Side);
			ClearSide = bRight == bLeft ? PeekSide : bRight ? 1.0 : -1.0;
		}
		Shown = Part;
		bSeenThisPeek |= bExposed && !bMuzzleBlocked; // a look without a shot is no reason to come back here
		LastSeenTime = Now;
		Suspect(*Seen, 0.0);
	}
	else
	{
		bVisible = bMuzzleBlocked = false;
		if (Seen && Awareness >= PeakCore::GlimpseAt)
		{
			Suspect(*Seen, 0.05);
		}
		else if (Enemy.IsValid() && Now - LastSeenTime < 0.5)
		{
			Suspect(*Enemy, 0.0); // everyone can guess the next few steps
		}
	}

	if (bHit)
	{
		LastHit = Now;
		TrackTime = 0.0; // the shock threw the aim off, so it starts again
		if (bWaiting)
		{
			SpottedAt = Now;
			Reaction = 0.0; // the shock itself is delay enough
		}
		bExpected = bWaiting = false;
		Danger = 0.0;
		// Fight first and bandage later.
		NextTreatment = FMath::Max(NextTreatment, Now + FMath::FRandRange(4.0, 7.0));
		APeakCharacter* Attacker = Me.LastAttacker.Get();
		if (!bVisible && IsValid(Attacker) && PeakBotDetail::AreEnemies(Me, *Attacker) && Attacker->IsActive())
		{
			Suspect(*Attacker, 0.1);
			bThreat = true;
			// Shot at from somewhere: anywhere else is better than here.
			if (PeekSide == 0.0 && Errand != EErrand::Hide && Now >= NextHide)
			{
				NextHide = Now + 1.5;
				FindHiding(Me, Mode.City()->Layout());
			}
		}
		if (bExposed)
		{
			PhaseUntil = Now + FMath::FRandRange(2.0, 3.5); // stay out and answer
		}
	}

	UpdateMood();
	if (Reacted() && Now >= NextCall)
	{
		NextCall = Now + FMath::FRandRange(5.0, 8.0);
		CallOthers(Me, Mode);
	}

	// The moment a corner is reached: upright nothing is visible yet, but a lean would already show it.
	if (Enemy.IsValid() && !bVisible && PeekSide == 0.0 && Errand != EErrand::Hide && !bSearched && Now >= NextCover && Now >= StareUntil
		&& Now - KnownTime < 10.0 && FMath::Abs(Me.LeanDeg()) < 5.0)
	{
		FindPeek(Me, 0);
	}
}

void APeakBot::UpdateMood()
{
	PeakCore::CrewFacts Facts;
	Facts.SeesEnemy = bVisible;
	Facts.Clue = bClue;
	Facts.Threat = bThreat;
	Facts.SinceSeen = Now - LastSeenTime;
	Facts.SinceNews = Now - KnownTime;
	Facts.LookedAround = bSearched ? Now - SearchedAt : 0.0;
	Facts.InMood = Now - MoodSince;
	bClue = bThreat = false;
	const PeakCore::CrewMood Next = PeakCore::NextMood(Mood, Facts);
	if (Next == Mood)
	{
		return;
	}
	if (Next == PeakCore::CrewMood::Suspicious)
	{
		StareUntil = Now + FMath::FRandRange(1.0, 2.0);
		ClearRoute();
	}
	else if (Next == PeakCore::CrewMood::Fighting)
	{
		StareUntil = 0.0;
	}
	Mood = Next;
	MoodSince = Now;
	if (PeakCore::IsCalm(Next) && Enemy.IsValid())
	{
		Forget();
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
	if (Now - LastSeenTime < 1.0 || (!bShot && Now < NextSteps))
	{
		return; // the eyes know better, and nobody follows single steps by ear
	}
	const FVector Feet = PeakBotDetail::FeetOf(Other);
	const FVector MyFeet = PeakBotDetail::FeetOf(Me);
	const int32 Floors = PeakCore::FloorsBetween(Feet.Z, MyFeet.Z, PeakBotDetail::StoreyHeight);
	const bool bLow = Other.HeadLocation().Z - Feet.Z < 140.0;
	const double Range = PeakCore::HearingRange(bShot ? PeakCore::Noise::Gunshot : PeakCore::Noise::Steps, Floors, Other.GetVelocity().Size2D(), bLow);
	const double Loudness = PeakCore::Loudness(FVector::Dist(Feet, MyFeet), Range);
	if (Loudness > 0.0)
	{
		NextSteps = Now + FMath::FRandRange(1.5, 2.5);
		Suspect(Other, PeakCore::GuessError(Loudness));
	}
}

void APeakBot::Suspect(APeakCharacter& Other, double Doubt)
{
	Learn(Other, PartLocation(Other, bVisible ? Shown : EPart::Chest), PeakBotDetail::FeetOf(Other), Doubt);
}

void APeakBot::Learn(APeakCharacter& Other, const FVector& Place, const FVector& Feet, double Doubt)
{
	Enemy = &Other;
	KnownTime = Now;
	bClue = true;
	bFreshTrail = true;
	bSearched = false;
	FVector Error = FVector::ZeroVector;
	if (Doubt > 0.0 && GetPawn())
	{
		const double Reach = Doubt * FVector::Dist(GetPawn()->GetActorLocation(), Place);
		Error = FVector(FMath::FRandRange(-Reach, Reach), FMath::FRandRange(-Reach, Reach), 0.0);
	}
	Known = Place + Error;
	KnownFeet = Feet + Error;
}

void APeakBot::CallOthers(const APeakCharacter& Me, const APeakGameMode& Mode)
{
	APeakCharacter* Target = Enemy.Get();
	for (const TObjectPtr<APeakCharacter>& Person : Mode.Characters())
	{
		if (Target && IsValid(Person) && Person.Get() != &Me && Person->Team == Me.Team && Person->IsActive())
		{
			if (APeakBot* Mate = Cast<APeakBot>(Person->GetController()))
			{
				Mate->AnswerCall(*Target, Known, KnownFeet, PeakBotDetail::FeetOf(Me));
			}
		}
	}
}

void APeakBot::AnswerCall(APeakCharacter& Target, const FVector& Place, const FVector& Feet, const FVector& Caller)
{
	const APeakCharacter* Me = Cast<APeakCharacter>(GetPawn());
	if (!Me || bVisible)
	{
		return;
	}
	const FVector MyFeet = PeakBotDetail::FeetOf(*Me);
	const int32 Floors = PeakCore::FloorsBetween(Caller.Z, MyFeet.Z, PeakBotDetail::StoreyHeight);
	const double Loudness = PeakCore::Loudness(FVector::Dist(Caller, MyFeet), PeakCore::HearingRange(PeakCore::Noise::Shout, Floors));
	if (Loudness > 0.0)
	{
		Learn(Target, Place, Feet, PeakCore::GuessError(Loudness));
		bThreat = true;
	}
}

void APeakBot::HuntDown(APeakCharacter& Target, bool bGunUp)
{
	bRushing = true;
	bGunDown = !bGunUp;
	if (!bVisible)
	{
		Learn(Target, PartLocation(Target, EPart::Chest), PeakBotDetail::FeetOf(Target), 0.0);
		bThreat = true;
	}
}

void APeakBot::Forget()
{
	bRushing = false;
	Enemy.Reset();
	bVisible = false;
	bSearched = false;
	Awareness = 0.0;
	TrackTime = 0.0;
	StareUntil = 0.0;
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

double APeakBot::RouteLeft(const APeakCharacter& Me) const
{
	double Left = 0.0;
	FVector From = PeakBotDetail::FeetOf(Me);
	for (int32 Index = RouteIndex; Index < Route.Num(); ++Index)
	{
		Left += FVector::Dist(From, Route[Index]);
		From = Route[Index];
	}
	return Left;
}

bool APeakBot::IsRunning(const APeakCharacter& Me) const
{
	constexpr double LastSteps = 550.0; // taken slowly, with the gun up
	return bRushing && !bVisible && Mood != PeakCore::CrewMood::Fighting && PeekSide == 0.0 && RouteLeft(Me) > LastSteps;
}

int32 APeakBot::NodeFacing(const PeakCore::CityLayout& Layout, const FVector& Feet) const
{
	constexpr double Reach = 900.0;
	const FVector Chest = Feet + FVector(0.0, 0.0, 120.0);
	int32 Best = INDEX_NONE;
	double Nearest = Reach;
	for (int32 Index = 0; Index < static_cast<int32>(Layout.Nodes.size()); ++Index)
	{
		const FVector Node = Peak::ToUnreal(Layout.Nodes[static_cast<size_t>(Index)].Position);
		const double Distance = FVector::Dist(Node, Feet);
		if (Distance < Nearest && FMath::Abs(Node.Z - Feet.Z) < 150.0 && ClearLine(GetWorld(), Node + FVector(0.0, 0.0, 150.0), Chest, GetPawn(), Enemy.Get()))
		{
			Nearest = Distance;
			Best = Index;
		}
	}
	return Best != INDEX_NONE ? Best : Layout.NearestNode(Peak::ToCore(Feet));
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

const APeakCharacter* APeakBot::FindLeader(const APeakCharacter& Me, const APeakGameMode& Mode) const
{
	const APeakCharacter* Previous = nullptr;
	int32 Index = 0;
	for (const TObjectPtr<APeakCharacter>& Person : Mode.Characters())
	{
		if (!IsValid(Person) || Person->Team != Me.Team || !Person->IsActive())
		{
			continue;
		}
		if (Person.Get() == &Me)
		{
			return PeakCore::LeaderOf(Index) >= 0 ? Previous : nullptr;
		}
		Previous = Person.Get();
		++Index;
	}
	return nullptr;
}

int32 APeakBot::PickRoom(const APeakCharacter& Me, const APeakGameMode& Mode)
{
	const FVector Feet = PeakBotDetail::FeetOf(Me);
	// The search is drawn to the part of the city the player is in, or the two would never meet in 70 storeys.
	FVector Lure = Feet;
	for (const TObjectPtr<APeakCharacter>& Person : Mode.Characters())
	{
		if (IsValid(Person) && PeakBotDetail::AreEnemies(Me, *Person) && Person->Body().Alive())
		{
			Lure = PeakBotDetail::FeetOf(*Person);
		}
	}
	if (RoomsLeft <= 0 || FMath::Abs(Lure.Z - FloorHeight) > 5.0 * PeakBotDetail::StoreyHeight)
	{
		FloorHeight = Rooms.Num() == 0 && FMath::Abs(Lure.Z - Feet.Z) < 3.0 * PeakBotDetail::StoreyHeight
			? Feet.Z : PeakCore::NextFloorHeight(Feet.Z, Lure.Z, PeakBotDetail::StoreyHeight, FMath::FRand());
		RoomsLeft = FMath::RandRange(4, 7);
	}
	const std::vector<PeakCore::NavNode>& Nodes = Mode.City()->Layout().Nodes;
	int32 Goal = INDEX_NONE;
	double BestScore = 1.0e30;
	for (int32 Index = 0; Index < static_cast<int32>(Nodes.size()); ++Index)
	{
		const FVector Place = Peak::ToUnreal(Nodes[static_cast<size_t>(Index)].Position);
		const double Far = FVector::Dist(Place, Feet);
		const double Score = FMath::Max(FMath::Abs(Place.Z - FloorHeight) - 120.0, 0.0) * 6.0
			+ FMath::Max(FVector::Dist2D(Place, Lure) - 3000.0, 0.0) * 2.0
			+ FMath::Max(500.0 - Far, 0.0) * 4.0 + FMath::Max(Far - 900.0, 0.0) + FMath::FRandRange(0.0, 700.0);
		if (Score < BestScore && !Rooms.Contains(Index))
		{
			BestScore = Score;
			Goal = Index;
		}
	}
	return Goal;
}

void APeakBot::DoRounds(const APeakCharacter& Me, const APeakGameMode& Mode)
{
	Begin(EErrand::Patrol);
	const APeakCharacter* Leader = FindLeader(Me, Mode);
	// Slow through the rooms, brisk when the next floor to search is far away.
	const double Pace = Route.Num() - RouteIndex > 8 ? 0.9 : Leader ? 1.2 * PeakBotDetail::SearchPace : PeakBotDetail::SearchPace;
	if (Walk(Me, Pace))
	{
		return;
	}
	if (HasArrived())
	{
		PauseSince = Now;
		WaitUntil = Now + (Leader ? 0.4 : FMath::FRandRange(2.5, 5.5));
		if (!Leader)
		{
			--RoomsLeft;
			Rooms.Add(RouteGoal);
			if (Rooms.Num() > 14)
			{
				Rooms.RemoveAt(0);
			}
		}
		ClearRoute();
	}
	if (Now < WaitUntil || Now < NextPath)
	{
		return;
	}
	const PeakCore::CityLayout& Layout = Mode.City()->Layout();
	if (!Leader)
	{
		SetCourse(Me, Layout, PickRoom(Me, Mode));
		return;
	}
	const FVector Offset = PeakBotDetail::FeetOf(*Leader) - PeakBotDetail::FeetOf(Me);
	if (Offset.Size() < 650.0)
	{
		NextPath = Now + 0.5;
		LookYaw = FRotator::NormalizeAxis(Offset.Rotation().Yaw + 180.0); // watches the way they came
		return;
	}
	SetCourse(Me, Layout, Layout.NearestNode(Peak::ToCore(PeakBotDetail::FeetOf(*Leader))));
	if (Route.Num() > 1)
	{
		Route.Pop(); // one room behind, not on their heels
	}
}

void APeakBot::DoSearch(const APeakCharacter& Me, const PeakCore::CityLayout& Layout)
{
	Begin(EErrand::Search);
	if (Now < StareUntil)
	{
		return;
	}
	const bool bSuspicious = Mood == PeakCore::CrewMood::Suspicious;
	if (bFreshTrail && Now >= NextPath && Now >= SidestepUntil)
	{
		bFreshTrail = bSearched = false;
		SetCourse(Me, Layout, NodeFacing(Layout, KnownFeet));
	}
	// Slow near the last sighting: rushing round the corner would waste the chance to peek it.
	const bool bNear = bRushing ? !IsRunning(Me) : FVector::DistSquared(PeakBotDetail::FeetOf(Me), KnownFeet) < FMath::Square(1500.0);
	if (Walk(Me, bNear || bSuspicious ? PeakBotDetail::SearchPace : 0.8) || (Now < NextPath && !HasArrived()))
	{
		return;
	}
	// Nobody here, or no way there: look around nearby until the memory fades.
	if (!bSearched)
	{
		bSearched = true;
		SearchedAt = PauseSince = Now;
		WaitUntil = Now + FMath::FRandRange(1.0, 2.0);
	}
	if (bSuspicious || Now < WaitUntil || Now < NextPath)
	{
		return; // a noise is worth a look at the place, not at the whole floor
	}
	WaitUntil = 0.0;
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

void APeakBot::DoHold(const APeakCharacter& Me)
{
	Begin(EErrand::Search);
	if (Now >= NextCover)
	{
		NextCover = Now + FMath::FRandRange(0.7, 1.0);
		FindPeek(Me, 5);
	}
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

	const auto Retreat = [&]()
	{
		if (Now < NextHide)
		{
			return false;
		}
		NextHide = Now + 1.5;
		return FindHiding(Me, Layout);
	};
	// A bleeding wound needs more time than a corner gives.
	if (bWounded && Retreat())
	{
		return;
	}
	if (Now >= NextCover)
	{
		NextCover = Now + FMath::FRandRange(0.7, 1.0);
		if (FindPeek(Me, 5))
		{
			return;
		}
	}
	if (bHelpless)
	{
		if (Retreat())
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
	if (bMuzzleBlocked)
	{
		constexpr double SideStepSeconds = 0.5;
		const FVector Step = PeakBotDetail::RightOf(*this) * ClearSide;
		if (ClearSide != 0.0 && Now - BlockedSince < SideStepSeconds && IsFloorAhead(Me, Step * 50.0))
		{
			MoveWish = Step * 0.7;
			return;
		}
		// A step to the side did not help, so round the door frame and closer.
		if (Now >= NextPath && (RouteIndex >= Route.Num() || Now - BlockedSince < 2.0 * SideStepSeconds))
		{
			SetCourse(Me, Layout, NodeFacing(Layout, KnownFeet));
			BlockedSince = Now - 2.0 * SideStepSeconds;
		}
		if (Walk(Me, 0.8))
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
		if (bVisible && bMuzzleBlocked)
		{
			PeekLean = FMath::Min(PeekLean + 3.0, PeakCore::LeanPose::FullLeanDeg); // the gun has to come round the corner too
		}
		// Back behind the corner after every burst, and never stay out with nothing to shoot.
		if ((bBurstDone && !Me.InShock()) || bEmpty || Gun.Reloading() || bWounded || (Now >= PhaseUntil + (InViewTime == LastSense ? 1.5 : 0.0) && !bBursting))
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
	if (PeekMisses >= (Mood == PeakCore::CrewMood::Suspicious ? 1 : 3))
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
	const bool bRetreating = Errand == EErrand::Hide && RouteIndex < Route.Num() && Now - LastHit < 8.0;
	if (WoundUrgency > PeakBotDetail::SeriousWound && Now >= NextTreatment && !bVisible && !bExposed && !bRetreating
		&& Now - LastHit > 1.5 && Unseen > (PeekSide != 0.0 ? 0.7 : 1.5))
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
		FVector Point = PartLocation(*Enemy, Shown);
		const double Range = FVector::Dist(Eye, Point);
		Point += Enemy->GetVelocity() * (Range / 100.0 / Me.Weapon().Spec().Round.MuzzleVelocity);
		// The barrel sits below the eye. Up close it has to be held higher, or every shot meant for the chest lands in the belly.
		const FVector Below = FVector::VectorPlaneProject(Me.MuzzleLocation() - Eye, (Point - Eye).GetSafeNormal());
		Point -= Below * FMath::Max(1.0 - Range / (Me.Weapon().Spec().ZeroRangeM * 100.0), 0.0);
		Want = (Point - Eye).Rotation();
		TrackTime += Reacted() && !bWaiting && !Me.InShock() ? DeltaSeconds : 0.0;
		// Sway, slow hands and a weak grip come from the body. This is only the judgement of the eye.
		const double Miss = PeakCore::MissDeg(TrackTime, Range, bWaiting);
		const double Pace = Enemy->GetVelocity().Size();
		const double Wander = bWaiting ? PeakCore::WaitingWanderDeg(TrackTime, Range, Pace) : PeakCore::WanderDeg(Range, Pace, Shown == EPart::Head);
		const double Clock = Now + Phase;
		Want.Yaw += Miss * MissSide.X + Wander * (0.7 * FMath::Sin(Clock * 1.9) + 0.3 * FMath::Sin(Clock * 4.7));
		Want.Pitch += Miss * MissSide.Y + 0.7 * Wander * (0.7 * FMath::Sin(Clock * 2.3 + 1.0) + 0.3 * FMath::Sin(Clock * 5.3));
		// Pull the muzzle back down, less than perfectly.
		const FRotator Kick = Me.ViewRotation() - Current;
		Want.Pitch -= 0.6 * FRotator::NormalizeAxis(Kick.Pitch);
		Want.Yaw -= 0.6 * FRotator::NormalizeAxis(Kick.Yaw);
		// Until the reaction time is over the eyes have it, but the hands have not moved.
		Speed = Reacted() ? 240.0 : 40.0;
	}
	else
	{
		TrackTime = PeakCore::TrackLeft(TrackTime, DeltaSeconds);
		// Eyes on the place when it is near or they have stopped for it, otherwise on the way there.
		const bool bWatch = !IsRunning(Me) && (Mood == PeakCore::CrewMood::Fighting || Now < StareUntil || RouteIndex >= Route.Num() || PeekSide != 0.0
			|| FVector::DistSquared(Known, Eye) < FMath::Square(1200.0));
		if (Enemy.IsValid() && !bSearched && bWatch && FMath::Abs(Known.Z - Eye.Z) < 250.0)
		{
			Want = (Known - Eye).Rotation();
			LookYaw = Want.Yaw;
			Speed = Mood == PeakCore::CrewMood::Suspicious ? 110.0 : 200.0;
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
				Want.Yaw += 25.0 * FMath::Sin((Now + Phase) * 0.9);
			}
			else
			{
				Want.Yaw += 80.0 * FMath::Sin((Now - PauseSince) * 1.1); // standing, they take in the whole room
			}
			Speed = PeakCore::IsCalm(Mood) ? 90.0 : 130.0;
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

bool APeakBot::MayShoot(const APeakCharacter& Me, const APeakGameMode& Mode) const
{
	const FVector Eye = Me.EyeLocation();
	const FVector Direction = Me.ViewRotation().Vector();
	const double Reach = FVector::Dist(Eye, Known) + 800.0; // bullets go through people
	int32 Shooters = 0;
	for (const TObjectPtr<APeakCharacter>& Person : Mode.Characters())
	{
		if (!IsValid(Person) || Person.Get() == &Me || Person->Team != Me.Team || !Person->Body().Alive())
		{
			continue;
		}
		const APeakBot* Mate = Cast<APeakBot>(Person->GetController());
		Shooters += Mate && Mate->bBursting ? 1 : 0;
		const FVector Offset = Person->ChestLocation() - Eye;
		const double Along = FVector::DotProduct(Offset, Direction);
		if (Along > 0.0 && Along < Reach && (Offset - Direction * Along).SizeSquared() < FMath::Square(60.0 + 0.02 * Along))
		{
			return false;
		}
	}
	return bBursting || Shooters < PeakCore::CrewTuning::MaxShooters;
}

bool APeakBot::PullTrigger(const APeakCharacter& Me, const APeakGameMode& Mode)
{
	const PeakCore::WeaponAction& Gun = Me.Weapon();
	const PeakCore::WeaponSpec& Spec = Gun.Spec();
	// A pump gun shoots in the middle of loading, but it should have a few shells by then.
	const bool bReady = Gun.Ammo() > 0 && (!Gun.Reloading() || (Spec.Mode == PeakCore::FireMode::Pump && Gun.Ammo() >= 3));
	if (!Reacted() || !Enemy.IsValid() || !bReady || Me.InShock() || (bMuzzleBlocked && !bBursting))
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
		NextBurst = Now + PeakCore::BurstPause(Range, FMath::FRand());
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
	if (!MayShoot(Me, Mode))
	{
		bBursting = false;
		NextBurst = Now + 0.2;
		return false;
	}
	if (!bBursting)
	{
		bBursting = true;
		const int32 Rounds = PeakCore::BurstRounds(Range, FMath::FRand());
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
	NextPull = Now + (Range < 800.0 ? 0.25 : 0.4);
	return true;
}
