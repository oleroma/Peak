#include "PeakBot.h"

#include "Algo/MinElement.h"
#include "CollisionQueryParams.h"
#include "Core/Cheats.h"
#include "Core/Exposure.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "PeakCharacter.h"
#include "PeakCity.h"
#include "PeakGameMode.h"
#include "PeakSound.h"
#include "PeakTypes.h"

namespace PeakBotDetail
{
static PeakCore::TunedSwitch ClimbsWalls{"Invaders", "Climb low walls", true, "Whoever hunts you goes over a low wall or a desk if that is much shorter."};
constexpr double SearchPace = 0.5;
constexpr double StoreyHeight = PeakCore::CityLayout::StoreyHeight;
constexpr double PeekDeg = 32.0;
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

/** The lamps never move, so one list serves everybody. */
const PeakCore::LightField& LightOf(const PeakCore::CityLayout& Layout)
{
	static PeakCore::LightField Field;
	static const PeakCore::CityLayout* BuiltFor = nullptr;
	if (BuiltFor != &Layout)
	{
		BuiltFor = &Layout;
		Field.Build(Layout);
	}
	return Field;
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

double APeakBot::FillAt(const PeakCore::CityLayout& Layout, const FVector& Chest, double DistanceCm)
{
	return PeakCore::FillLight(PeakBotDetail::LightOf(Layout).At(Peak::ToCore(Chest)), DistanceCm);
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
	if (!bPosted)
	{
		// Known only after the body was made, and then for good.
		if (const PeakCore::CrewPost* Found = Mode->PostOf(Me))
		{
			bPosted = true;
			MyPost = *Found;
			WaitUntil = Now + FMath::FRandRange(1.0, 7.0); // two of them do not walk in step
		}
	}
	if (!Me->IsActive() || PeakCore::Cheats::EnemiesStand)
	{
		Me->Intent = FPeakIntent();
		bBursting = bTriggerWasDown = bVisible = false;
		LeanWish = {};
		bSuppress = false;
		Stride = FVector::ZeroVector;
		Neck.Stop();
		return;
	}
	if (Now >= NextSense)
	{
		// With the gun on a corner every twentieth of a second counts, or a quick look is missed.
		const bool bAtCorner = Enemy.IsValid() && !PeakCore::IsCalm(Mood) && Now - KnownTime < PeakCore::CrewTuning::ExpectedSeconds && WatchesPlace(*Me);
		NextSense = Now + (bExpected && bVisible ? 0.04 : bAtCorner ? 0.05 : FMath::FRandRange(0.1, 0.15));
		Sense(*Me, *Mode);
	}

	const PeakCore::CityLayout& Layout = Mode->City()->Layout();
	MoveWish = FVector::ZeroVector;
	double LeanGoal = 0.0;
	const bool bClimbing = Me->IsClimbing();
	const bool bTreating = !bClimbing && CareForSelf(*Me);
	ClimbNow = INDEX_NONE;
	if (bTreating)
	{
		bExposed = bBursting = false; // the others count who is shooting
	}
	else if (bClimbing)
	{
		// Both his hands and his legs are busy until he is over it.
		MoveWish = Stride = ClimbWay * 0.8;
		StuckAt = PeakBotDetail::FeetOf(*Me);
		StuckSince = LastWalk = Now;
		bExposed = bBursting = false;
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
		else if (Errand == EErrand::Flank)
		{
			DoFlank(*Me);
		}
		else if ((Mood == PeakCore::CrewMood::Fighting && !IsPushing()) || bSuppress)
		{
			DoHold(*Me);
		}
		else
		{
			DoSearch(*Me, Layout);
		}
	}
	else if (Errand == EErrand::Check)
	{
		DoCheck(*Me, Layout);
	}
	else
	{
		DoRounds(*Me, *Mode);
	}

	if (ClimbNow != INDEX_NONE)
	{
		const PeakCore::LowWall& Wall = Mode->City()->Walls().All()[static_cast<size_t>(ClimbNow)].Wall;
		if (Me->Climb(Wall))
		{
			ClimbWay = Peak::ToUnreal(Wall.Way);
		}
		else
		{
			ShutWall(ClimbNow);
		}
	}

	Aim(*Me, DeltaSeconds);
	const bool bTrigger = !bTreating && !Me->IsClimbing() && PullTrigger(*Me, *Mode);
	bTriggerWasDown = bTrigger;
	LeanWish.Step(LeanGoal, DeltaSeconds);

	// The legs follow the wish: a calm man sets off and stops within a step or two, a corner or a fight needs exact steps. What legs can do at all is in GuardLegs.
	const double Ease = PeekSide != 0.0 || bVisible || bRushing || Errand == EErrand::Hide ? 9.0 : Enemy.IsValid() ? 2.4 : 1.1;
	Stride += (MoveWish - Stride).GetClampedToMaxSize(Ease * DeltaSeconds);
	GetUnstuck(*Me, DeltaSeconds);
	const FVector Local = FRotator(0.0, GetControlRotation().Yaw, 0.0).UnrotateVector(Stride);
	FPeakIntent Wish;
	Wish.Move = FVector2D(Local.X, Local.Y);
	Wish.LeanTargetDeg = LeanWish.Deg;
	Wish.bCrouch = bTreating || Now < CrouchUntil;
	const bool bRunning = IsRunning(*Me); // nobody sprints with the gun at the eye
	bGunHidden = HidesGun(*Me);
	Wish.bAim = !bTreating && !Me->IsClimbing() && !bRunning && !bGunHidden && Enemy.IsValid() && Mood != PeakCore::CrewMood::Suspicious && Errand != EErrand::Flank && (bSuppress || Now - KnownTime < 4.0)
		&& FVector::DistSquared(Me->GetActorLocation(), Known) > FMath::Square(400.0);
	Wish.bSprint = bRunning || HasFarToGo();
	Wish.bTrigger = bTrigger;
	Wish.bGunUp = !bRunning && !Me->IsClimbing() && !bGunHidden && (bVisible || Mood == PeakCore::CrewMood::Suspicious || PeekSide != 0.0 || (Enemy.IsValid() && Errand != EErrand::Flank)); // whoever may meet somebody at any step
	Wish.HandSide = Hands.Update(PeekSide < 0.0 ? -1 : PeekSide > 0.0 ? 1 : 0, bVisible, DeltaSeconds);
	Wish.bAlert = !PeakCore::IsCalm(Mood);
	Wish.bFaces = true;
	Wish.FaceYaw = BodyYaw;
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
		// The left one holds the gun farthest out.
		return Body.BodyFrame().TransformPosition(Peak::ToUnreal(Body.BodyPosture().ArmJoint(2, -1.0)));
	}
	// The legs stay planted in a lean, which is what makes leaning safer than stepping out.
	const FVector Feet = PeakBotDetail::FeetOf(Body);
	const double Tall = FMath::Clamp((Body.HeadLocation().Z - Feet.Z) / 166.0, 0.2, 1.0);
	return Feet + FVector(0.0, 0.0, (Part == EPart::Hip ? 92.0 : 45.0) * Tall);
}

FVector APeakBot::MarkOn(const APeakCharacter& Body, EPart Part) const
{
	return Part == EPart::Glimpse ? Body.BodyFrame().TransformPosition(Glimpse) : PartLocation(Body, Part);
}

double APeakBot::VisibleShare(const APeakCharacter& Me, const APeakCharacter& Other, int32 Strips, double Phase, FVector* OutMiddle)
{
	const UWorld* World = Me.GetWorld();
	const FVector Eye = Me.EyeLocation();
	const FTransform Frame = Other.BodyFrame();
	const PeakCore::HeldGun Gun = Other.GunInBody();
	TArray<FVector, TInlineAllocator<64>> Free;
	const double Shows = PeakCore::ExposedOutline(PeakCore::BodyZones(Other.BodyPosture()), Peak::ToCore(Frame.InverseTransformPosition(Eye)), [&](const PeakCore::Vec3& Point)
	{
		const FVector Local = Peak::ToUnreal(Point);
		const bool bFree = ClearLine(World, Eye, Frame.TransformPosition(Local), &Me, &Other);
		if (bFree && OutMiddle)
		{
			Free.Add(Local);
		}
		return bFree;
	}, Other.IsArmed() ? &Gun : nullptr, Strips, Phase);
	if (Free.Num() > 0)
	{
		// A point that was seen, not the mean itself: that may lie behind the wall.
		FVector Mean = FVector::ZeroVector;
		for (const FVector& Point : Free)
		{
			Mean += Point / Free.Num();
		}
		*OutMiddle = *Algo::MinElementBy(Free, [&](const FVector& Point) { return FVector::DistSquared(Point, Mean); });
	}
	return Shows;
}

APeakCharacter* APeakBot::Look(const APeakCharacter& Me, const APeakGameMode& Mode, double& OutRate, double& OutShare, EPart& OutPart, FVector& OutGlimpse) const
{
	const FVector Eye = Me.EyeLocation();
	const FVector Forward = Me.ViewRotation().Vector();
	APeakCharacter* Best = nullptr;
	OutRate = 0.0;
	if (PeakCore::Cheats::EnemiesBlind)
	{
		return nullptr;
	}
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
		EPart First = EPart::Count;
		for (int32 Index = 0; Index < static_cast<int32>(EPart::Count) && First == EPart::Count; ++Index)
		{
			const EPart Part = static_cast<EPart>(Index);
			if (ClearLine(GetWorld(), Eye, PartLocation(*Other, Part), &Me, Other))
			{
				First = Part;
			}
		}
		FVector Middle = FVector::ZeroVector;
		const double Shows = VisibleShare(Me, *Other, NoticeStrips / 2, bOddLook ? 0.75 : 0.25, First == EPart::Count ? &Middle : nullptr);
		View.Exposed = PeakCore::Noticeable(Shows);
		const double Rate = PeakCore::NoticeRate(View, Mood) * ClearnessOf(Me, *Other);
		if (Rate > OutRate)
		{
			OutRate = Rate;
			OutShare = Shows;
			OutPart = First;
			OutGlimpse = Middle;
			Best = Other;
		}
	}
	return Best;
}

double APeakBot::ClearnessOf(const APeakCharacter& Me, APeakCharacter& Other) const
{
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	if (!Mode || !Mode->City())
	{
		return 1.0;
	}
	const FVector Chest = Other.ChestLocation();
	const FHeard* Last = Heard.Find(&Other);
	PeakCore::Lighting Shine;
	Shine.Light = PeakBotDetail::LightOf(Mode->City()->Layout()).At(Peak::ToCore(Chest));
	Shine.Flash = Last ? PeakCore::FlashLeft(Now - Last->LastShot) : 0.0;
	Shine.Backlit = Watched.Get() == &Other ? Backlit : 0.0;
	return PeakCore::Clearness(Shine, FVector::Dist(Chest, Me.EyeLocation()));
}

double APeakBot::FindBacklight(const APeakCharacter& Me, const APeakCharacter& Other) const
{
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	if (!Mode || !Mode->City())
	{
		return 0.0;
	}
	const FVector Eye = Me.EyeLocation(), Chest = Other.ChestLocation();
	const PeakCore::LightField& Field = PeakBotDetail::LightOf(Mode->City()->Layout());
	const int32 Fire = Field.FireBehind(Peak::ToCore(Eye), Peak::ToCore(Chest));
	if (Fire >= 0)
	{
		// Not quite to the middle, where things lie and burn.
		const FVector Flames = Peak::ToUnreal(Field.Fires[static_cast<size_t>(Fire)].At);
		if (ClearLine(GetWorld(), Chest, FMath::Lerp(Chest, Flames, 0.8), &Me, &Other))
		{
			return 1.0;
		}
	}
	constexpr double Outside = 2500.0; // no room is that long: a window or a hole, and the glowing sky
	return ClearLine(GetWorld(), Chest, Chest + (Chest - Eye).GetSafeNormal() * Outside, &Me, &Other) ? 0.7 : 0.0;
}

bool APeakBot::MateMoves(const APeakCharacter& Me, const APeakGameMode& Mode) const
{
	for (const TObjectPtr<APeakCharacter>& Person : Mode.Characters())
	{
		if (IsValid(Person) && Person.Get() != &Me && Person->Team == Me.Team && Person->IsActive())
		{
			const APeakBot* Mate = Cast<APeakBot>(Person->GetController());
			if (Mate && (Mate->Errand == EErrand::Flank || Mate->IsPushing()) && Mate->Enemy == Enemy)
			{
				return true;
			}
		}
	}
	return false;
}

bool APeakBot::NeedsCover(const APeakCharacter& Me, const APeakGameMode& Mode) const
{
	for (const APeakBot* Mate : Partners(Me, Mode))
	{
		const APeakCharacter* Body = Cast<APeakCharacter>(Mate->GetPawn());
		const bool bRuns = (Mate->Errand == EErrand::Flank || Mate->Errand == EErrand::Hide || Mate->IsPushing()) && Mate->RouteIndex < Mate->Route.Num();
		if (bRuns || (Body && (Body->Weapon().Reloading() || Body->Body().Treating())))
		{
			return true;
		}
	}
	return false;
}

void APeakBot::LookForFallen(const APeakCharacter& Me, const APeakGameMode& Mode)
{
	constexpr double Range = 2000.0;
	const FVector Eye = Me.EyeLocation(), Forward = Me.ViewRotation().Vector();
	for (const TObjectPtr<APeakCharacter>& Person : Mode.Characters())
	{
		if (!IsValid(Person) || Person.Get() == &Me || Person->Team != Me.Team || Person->IsActive() || KnownFallen.Contains(Person.Get()))
		{
			continue;
		}
		const FVector Chest = Person->ChestLocation() + FVector(0.0, 0.0, 15.0);
		const FVector Offset = Chest - Eye;
		if (Offset.Size() > Range || FVector::DotProduct(Offset.GetSafeNormal(), Forward) < 0.5)
		{
			continue;
		}
		if (!ClearLine(GetWorld(), Eye, Chest, &Me, Person.Get()))
		{
			return; // one line of sight at a time, the next look comes soon
		}
		KnownFallen.Add(Person.Get());
		Startle(Chest);
		Begin(EErrand::Check);
		Fallen = Person.Get();
		KneelUntil = 0.0;
		// He calls out, and whoever hears it is on edge too.
		for (const TObjectPtr<APeakCharacter>& Other : Mode.Characters())
		{
			if (!IsValid(Other) || Other.Get() == &Me || Other->Team != Me.Team || !Other->IsActive())
			{
				continue;
			}
			const FVector Here = PeakBotDetail::FeetOf(Me), There = PeakBotDetail::FeetOf(*Other);
			APeakBot* Mate = Cast<APeakBot>(Other->GetController());
			const double Reach = PeakCore::HearingRange(PeakCore::Noise::Shout, PeakCore::FloorsBetween(Here.Z, There.Z, PeakBotDetail::StoreyHeight));
			if (Mate && FVector::Dist(Here, There) < Reach)
			{
				Mate->KnownFallen.Add(Person.Get()); // one kneels, the others keep watch
				Mate->Startle(Eye);
			}
		}
		return;
	}
}

void APeakBot::Startle(const FVector& Place)
{
	if (Enemy.IsValid() || !PeakCore::IsCalm(Mood))
	{
		return; // has worse to think about
	}
	Mood = PeakCore::CrewMood::Calming;
	MoodSince = Now;
	NoticeAt = Place;
	StareUntil = Now + FMath::FRandRange(1.0, 2.2);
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
	Nerves.Step(Elapsed, !bVisible && Now - InViewTime > 0.5);
	NoticeLosses(Me, Mode);

	if (Enemy.IsValid() ? !Enemy->IsActive() : !PeakCore::IsCalm(Mood))
	{
		Mood = PeakCore::CrewMood::Calming;
		MoodSince = Now;
		Forget();
	}

	bFreshStart = false;
	for (const TObjectPtr<APeakCharacter>& Entry : Mode.Characters())
	{
		APeakCharacter* Other = Entry.Get();
		if (IsValid(Other) && PeakBotDetail::AreEnemies(Me, *Other) && Other->IsActive())
		{
			Listen(Me, *Other);
			bFreshStart |= PeakCore::IsSpared(Other->GetGameTimeSinceCreation(), Heard.FindOrAdd(Other).bFired);
		}
	}

	double Rate = 0.0, Shows = 0.0;
	bOddLook = !bOddLook;
	EPart Part = EPart::Chest;
	APeakCharacter* Seen = Look(Me, Mode, Rate, Shows, Part, Glimpse);
	if (Seen)
	{
		const bool bNewFace = Watched.Get() != Seen;
		if (bNewFace)
		{
			Watched = Seen;
			Awareness = 0.0;
			NextLight = 0.0;
		}
		if (Now >= NextLight)
		{
			NextLight = Now + FMath::FRandRange(0.3, 0.4);
			Backlit = FindBacklight(Me, *Seen);
		}
		SightClear = ClearnessOf(Me, *Seen);
		Edge = MarkOn(*Seen, Part);
		const double Hidden = Now - InViewTime;
		// Longer than one look apart, or somebody who never left would come out again and again.
		const bool bComesOut = bNewFace || (Hidden > PeakCore::CrewTuning::HiddenLeast && Hidden > Elapsed + 0.01);
		const bool bAppears = bNewFace || Hidden > PeakCore::CrewTuning::HiddenFully;
		Share = bAppears ? Shows : 0.5 * (Shows + HalfShare);
		HalfShare = Shows;
		// An elbow that stuck out before anybody was warned must not count as the moment he appeared.
		if (bAppears || (!bExpected && !bVisible))
		{
			// Decided the moment they appear: everything after that counts as news.
			const FRotator Off = (MarkOn(*Seen, Part) - Me.EyeLocation()).Rotation() - GetControlRotation();
			const double OffAim = FVector2D(FRotator::NormalizeAxis(Off.Yaw), FRotator::NormalizeAxis(Off.Pitch)).Size();
			bExpected = Enemy.Get() == Seen && !bGunDown && PeakCore::IsExpected(Mood, Now - KnownTime, OffAim);
			DangerLimit = PeakCore::DangerNeeded(FMath::FRand());
			Danger = bExpected ? FMath::Max(Danger, 0.0) - PeakCore::WrongPlace(OffAim) : Danger;
		}
		if (bComesOut)
		{
			if (bNewFace)
			{
				Places.Forget();
			}
			Places.Appears(Peak::ToCore(Me.EyeLocation()), Peak::ToCore(Seen->HeadLocation()), Hidden);
			bAnswered = false;
		}
		InViewTime = Now;
	}
	Awareness = Seen && bExpected ? 1.0 : PeakCore::StepAwareness(Awareness, Rate, Now - InViewTime, Elapsed);
	Awareness = bFreshStart ? FMath::Min(Awareness, PeakCore::SparedAwareness) : Awareness; // or he would shoot the moment it is over
	ShownFor = PeakCore::StepShown(ShownFor, Seen ? Share : 0.0, Elapsed);
	Danger = PeakCore::StepDanger(Danger, Seen && bExpected
		? PeakCore::DangerRate(Share, FVector::Dist(Seen->ChestLocation(), Me.EyeLocation()), Places.Repeats) * PeakCore::WatchedClearness(SightClear, Places.Repeats) * PeakCore::StaysOut(ShownFor, Share) : 0.0, Elapsed);

	if (Seen && Awareness >= 1.0)
	{
		// Gone behind a post for a blink is still the same sighting.
		constexpr double Blink = 0.3;
		if (Enemy.Get() != Seen || (!bVisible && Now - LastSeenTime > Blink))
		{
			bWaiting = bExpected;
			SpottedAt = Now;
			Reaction = PeakCore::ReactionSeconds(FMath::FRand()) * PeakCore::CaughtOut(PeakCore::IsCalm(Mood));
			TrackTime = 0.0;
			MissSide = FVector2D(PeakBotDetail::RandomSide(), FMath::FRandRange(-0.3, 0.15));
			NextCall = FMath::Max(NextCall, SpottedAt + Reaction + 1.0);
		}
		Enemy = Seen;
		bVisible = true;
		bGunDown = false;
		TrackTime = bWaiting ? FMath::Max(Danger - DangerLimit, 0.0) : TrackTime;
		const FVector Mark = MarkOn(*Seen, Part), Muzzle = Me.MuzzleLocation();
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
		Nerves.IsHit();
		Say(Me, PeakCore::CrewCall::Hit);
		PushUntil = 0.0;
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
		Say(Me, PeakCore::CrewCall::Contact);
		CallOthers(Me, Mode);
	}
	if (!Enemy.IsValid() && Errand != EErrand::Check && Now >= NextBodyLook)
	{
		NextBodyLook = Now + FMath::FRandRange(0.3, 0.5);
		LookForFallen(Me, Mode);
	}
	AnswerLooks(Me, Mode);
	UseHisReload(Me, Mode);
	ConsiderFlank(Me, Mode);
	bCoversMate = Enemy.IsValid() && !bVisible && !PeakCore::IsCalm(Mood) && NeedsCover(Me, Mode);
	if (bCoversMate && Now >= NextCovering && Now >= EdgeUntil && !bSearched && !IsPushing() && Errand != EErrand::Hide && Errand != EErrand::Flank && !Nerves.Ducks()
		&& Watched == Enemy && Now - LastSeenTime < PeakCore::CoverMemorySeconds && HasRoundsToSpare(Me))
	{
		// Rounds into the edge where he himself saw him last keep the enemy behind it for as long as the mate needs.
		EdgeFrom = Now + FMath::FRandRange(0.1, 0.4);
		EdgeUntil = EdgeFrom + PeakCore::EdgeFireSeconds(FMath::FRand()) + (PeekSide != 0.0 ? 0.5 : 0.0);
		NextCovering = EdgeUntil + FMath::FRandRange(0.6, 1.6);
	}
	const bool bAtEdge = FiresAtEdge();
	bSuppress = Enemy.IsValid() && !bVisible && !PeakCore::IsCalm(Mood) && Errand != EErrand::Hide && Errand != EErrand::Flank && !IsPushing() && !bSearched && !Me.Weapon().Reloading()
		&& FMath::Abs(Known.Z - Me.EyeLocation().Z) < 250.0
		&& (bAtEdge ? HasRoundsToSpare(Me) : PeakCore::KeepsHeadsDown(Now - LastSeenTime, Me.Weapon().Ammo(), Me.Weapon().Spec().MagazineSize, bCoversMate))
		&& ClearLine(GetWorld(), Me.EyeLocation(), FMath::Lerp(Me.EyeLocation(), SuppressMark(), bAtEdge ? 1.0 : 0.7), &Me, Enemy.Get());

	// The moment a corner is reached: upright nothing is visible yet, but a lean would already show it.
	if (Enemy.IsValid() && !bVisible && PeekSide == 0.0 && Errand != EErrand::Hide && Errand != EErrand::Flank && !bSearched && Now >= NextCover && Now >= StareUntil
		&& Now - KnownTime < 10.0 && FMath::Abs(Me.LeanDeg()) < 5.0)
	{
		FindPeek(Me, 0);
	}
}

void APeakBot::BulletFlies(const APeakGameMode& Mode, APeakCharacter& Shooter, const FVector& From, const FVector& To)
{
	const FVector Way = To - From;
	const double Length = FMath::Max(Way.SizeSquared(), 1.0e-6);
	for (const TObjectPtr<APeakCharacter>& Person : Mode.Characters())
	{
		if (!IsValid(Person) || !PeakBotDetail::AreEnemies(*Person, Shooter) || !Person->IsActive())
		{
			continue;
		}
		const FVector Head = Person->HeadLocation();
		const FVector Closest = From + Way * FMath::Clamp(FVector::DotProduct(Head - From, Way) / Length, 0.0, 1.0);
		const double Miss = FVector::Dist(Head, Closest);
		if (Miss < PeakCore::Nerve::CrackCm)
		{
			if (APeakBot* Mind = Cast<APeakBot>(Person->GetController()))
			{
				Mind->DuckFrom(*Person, Shooter, Miss);
			}
		}
	}
}

void APeakBot::DuckFrom(APeakCharacter& Me, APeakCharacter& Shooter, double MissCm)
{
	constexpr double SameShot = 0.06; // one bullet flies in many short steps, and one shell holds nine
	const bool bNew = Now - LastCrack > SameShot;
	if (!bNew)
	{
		return;
	}
	LastCrack = Now;
	Nerves.Passes(MissCm);
	if (!bVisible)
	{
		Suspect(Shooter, 0.12); // the crack tells the side it came from, roughly
		bThreat = true;
	}
	if (Nerves.Ducks() && PeekSide == 0.0 && !IsRunning(Me))
	{
		CrouchUntil = FMath::Max(CrouchUntil, Now + FMath::FRandRange(0.6, 1.3));
	}
	if (Nerves.Ducks() && bExposed && !bBursting)
	{
		PhaseUntil = Now; // back behind the corner
	}
}

void APeakBot::NoticeLosses(const APeakCharacter& Me, const APeakGameMode& Mode)
{
	constexpr double Reach = 1500.0;
	if (PeakCore::IsCalm(Mood))
	{
		return; // finding him is another matter, see LookForFallen
	}
	for (const TObjectPtr<APeakCharacter>& Person : Mode.Characters())
	{
		if (!IsValid(Person) || Person.Get() == &Me || Person->Team != Me.Team || Person->IsActive() || KnownFallen.Contains(Person.Get()))
		{
			continue;
		}
		const FVector Gap = Person->GetActorLocation() - Me.GetActorLocation();
		if (Gap.Size() < Reach && FMath::Abs(Gap.Z) < 250.0)
		{
			KnownFallen.Add(Person.Get());
			Nerves.MateFalls(Gap.Size());
			PushUntil = 0.0;
			Say(Me, PeakCore::CrewCall::ManDown);
		}
	}
}

void APeakBot::Say(const APeakCharacter& Me, PeakCore::CrewCall What)
{
	static TWeakObjectPtr<const UWorld> Where; // a new game starts its clock again
	static double LastShout = 0.0;
	if (Where.Get() != GetWorld() || Now < LastShout)
	{
		Where = GetWorld();
		LastShout = -1000.0;
	}
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	if (Me.Team != 1 || !Mode || !Mode->Sound() || Now - LastShout < PeakCore::WaitsToCall(What))
	{
		return;
	}
	LastShout = Now;
	const auto Voice = [What]()
	{
		switch (What)
		{
		case PeakCore::CrewCall::Contact: return PeakCore::Bark::Contact;
		case PeakCore::CrewCall::Lost: return PeakCore::Bark::Doubt;
		case PeakCore::CrewCall::CoverMe: return PeakCore::Bark::Reloading;
		case PeakCore::CrewCall::Moving: return PeakCore::Bark::Moving;
		case PeakCore::CrewCall::ManDown: return PeakCore::Bark::ManDown;
		case PeakCore::CrewCall::Hit: return PeakCore::Bark::Hurt;
		default: return PeakCore::Bark::Order;
		}
	};
	Mode->Sound()->Speak(Voice(), Me.HeadLocation(), PeakCore::LoudnessOf(What), Me.GetUniqueID());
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
	const APeakCharacter* Me = Cast<APeakCharacter>(GetPawn());
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	if (Next == PeakCore::CrewMood::Hunting && Me && Mode)
	{
		LookedPlaces.Reset();
		if (Mood == PeakCore::CrewMood::Fighting)
		{
			PlanHold(*Me, *Mode);
			Say(*Me, PeakCore::CrewCall::Lost);
		}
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
	Last.LastShot = bShot ? Now : Last.LastShot;
	Last.bFired |= bShot;
	if (!bShot && bFreshStart)
	{
		return; // the first steps of a new life bring nobody
	}
	const bool bReloads = Other.Weapon().Reloading(), bBegins = bReloads && !Last.bReloads;
	Last.bReloads = bReloads;
	if (bBegins)
	{
		const double Gap = FVector::Dist(PeakBotDetail::FeetOf(Other), PeakBotDetail::FeetOf(Me));
		const double Clicks = PeakCore::Loudness(Gap, PeakCore::HearingRange(PeakCore::Noise::Reload, PeakCore::FloorsBetween(PeakBotDetail::FeetOf(Other).Z, PeakBotDetail::FeetOf(Me).Z, PeakBotDetail::StoreyHeight)));
		if (Clicks > 0.0 && !bVisible)
		{
			Suspect(Other, PeakCore::GuessError(Clicks));
			ReloadFrom = PeakCore::IsCalm(Mood) || Mood == PeakCore::CrewMood::Suspicious ? -1.0 : Now + PeakCore::ReloadHeardAfter(FMath::FRand());
		}
	}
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
	Learn(Other, MarkOn(Other, bVisible ? Shown : EPart::Chest), PeakBotDetail::FeetOf(Other), Doubt);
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
	bAnswered = true;
	EdgeUntil = PushUntil = HoldUntil = 0.0;
	ReloadFrom = -1.0;
	LookedPlaces.Reset();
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

bool APeakBot::TakesTurn()
{
	static uint64 Frame = 0;
	static const APeakBot* Thinker = nullptr; // only compared
	if (Frame != GFrameCounter)
	{
		Frame = GFrameCounter;
		Thinker = this;
	}
	return Thinker == this;
}

bool APeakBot::WatchesPlace(const APeakCharacter& Me) const
{
	const FVector Eye = Me.EyeLocation();
	if (!Enemy.IsValid() || bSearched || Errand == EErrand::Flank || IsRunning(Me) || FMath::Abs(Known.Z - Eye.Z) >= 250.0)
	{
		return false;
	}
	return Mood == PeakCore::CrewMood::Fighting || bSuppress || Now < StareUntil || RouteIndex >= Route.Num() || PeekSide != 0.0
		|| FVector::DistSquared(Known, Eye) < FMath::Square(1200.0);
}

bool APeakBot::LooksFirst(const FVector& Way)
{
	const double Off = FMath::Abs(FRotator::NormalizeAxis(Way.Rotation().Yaw - GetControlRotation().Yaw));
	if (Stride.Size() > 0.1 || Off < 50.0)
	{
		TurnSince = 0.0;
		return false;
	}
	if (TurnSince <= 0.0)
	{
		TurnSince = Now;
		GlanceYaw = 0.0;
		GlanceUntil = Now + 1.5;
	}
	return Now - TurnSince < 2.0;
}

bool APeakBot::WaitsBehind(const APeakCharacter& Me, const FVector& Way)
{
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	if (!Mode || Now < YieldFreeUntil)
	{
		return false;
	}
	const double Waited = YieldSince > 0.0 ? Now - YieldSince : 0.0;
	const double Gap = Errand == EErrand::Search ? 300.0 : 170.0; // the second man covers the first, he does not push him
	const FVector Across(-Way.Y, Way.X, 0.0);
	for (const TObjectPtr<APeakCharacter>& Person : Mode->Characters())
	{
		if (!IsValid(Person) || Person.Get() == &Me || Person->Team != Me.Team || !Person->IsActive())
		{
			continue;
		}
		const FVector Offset = Person->GetActorLocation() - Me.GetActorLocation();
		if (FMath::Abs(Offset.Z) < 130.0
			&& PeakCore::WaitsForMate(FVector::DotProduct(Offset, Way), FVector::DotProduct(Offset, Across), FVector::DotProduct(Person->GetVelocity(), Way), Gap, Waited))
		{
			YieldSince = YieldSince > 0.0 ? YieldSince : Now;
			return true;
		}
	}
	if (Waited >= 1.5)
	{
		YieldFreeUntil = Now + 2.0;
	}
	YieldSince = 0.0;
	return false;
}

bool APeakBot::WaitsForFire(const APeakCharacter& Me, const FVector& Way)
{
	constexpr double Most = 1.6, Ahead = 110.0;
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	if (!Mode || !Enemy.IsValid() || Now < FireFreeUntil)
	{
		return false;
	}
	for (const TObjectPtr<APeakCharacter>& Person : Mode->Characters())
	{
		const APeakBot* Mate = IsValid(Person) && Person.Get() != &Me && Person->Team == Me.Team && Person->IsActive() ? Cast<APeakBot>(Person->GetController()) : nullptr;
		if (Mate && Mate->bBursting && FMath::Abs(Person->GetActorLocation().Z - Me.GetActorLocation().Z) < 150.0
			&& PeakCore::CrossesFire(Peak::ToCore(Me.GetActorLocation()), Peak::ToCore(Way), Ahead, Peak::ToCore(Person->GetActorLocation()), Peak::ToCore(Mate->Known)))
		{
			FireWaitSince = FireWaitSince > 0.0 ? FireWaitSince : Now;
			if (Now - FireWaitSince < Most)
			{
				return true;
			}
			FireFreeUntil = Now + 2.0;
			break;
		}
	}
	FireWaitSince = 0.0;
	return false;
}

bool APeakBot::LeavesDoorway(const APeakCharacter& Me)
{
	if (Now < DoorUntil)
	{
		MoveWish = IsFloorAhead(Me, DoorStep * 60.0) ? DoorStep * 0.6 : FVector::ZeroVector;
		return true;
	}
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	if (!Mode || Now < NextDoorLook)
	{
		return false;
	}
	NextDoorLook = Now + 0.5;
	const FVector Hip = Me.GetActorLocation();
	const APeakCharacter* Near = nullptr;
	for (const TObjectPtr<APeakCharacter>& Person : Mode->Characters())
	{
		if (IsValid(Person) && Person.Get() != &Me && Person->Team == Me.Team && Person->IsActive()
			&& FVector::DistSquared(Person->GetActorLocation(), Hip) < FMath::Square(500.0))
		{
			Near = Person.Get();
		}
	}
	const FVector Side = PeakBotDetail::RightOf(*this) * 75.0;
	if (!Near || ClearLine(GetWorld(), Hip, Hip + Side, &Me) || ClearLine(GetWorld(), Hip, Hip - Side, &Me))
	{
		return false;
	}
	// Back, away from the enemy, unless the mate stands right there.
	DoorStep = (Hip - Known).GetSafeNormal2D();
	const FVector ToMate = Near->GetActorLocation() - Hip;
	if (ToMate.Size2D() < 220.0 && FVector::DotProduct(ToMate.GetSafeNormal2D(), DoorStep) > 0.5)
	{
		DoorStep = -DoorStep;
	}
	DoorUntil = Now + 0.7;
	NextDoorLook = Now + 4.0; // a corridor is as narrow as a door, and backing out of it never ends
	return true;
}

void APeakBot::ClearRoute()
{
	Route.Reset();
	RouteClimbs.Reset();
	RouteIndex = 0;
	RouteGoal = INDEX_NONE;
	TurnSince = 0.0;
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
	// Who hunts somebody goes over a low wall, unless he is seen on it. On his round he walks round it.
	const APeakGameMode* const Mode = APeakGameMode::Get(this);
	if (PeakBotDetail::ClimbsWalls && Mode && Mode->City() && Enemy.IsValid() && !bVisible && Me.Body().GetFunction().Limp <= 0.0)
	{
		const PeakCore::LowWalls& Walls = Mode->City()->Walls();
		int32 Last = INDEX_NONE;
		for (const int Node : Walls.FindPath(Start, Goal, [this](int Wall) { return !IsShut(Wall); }))
		{
			const int32 Climb = Last != INDEX_NONE ? Walls.Between(Last, Node) : INDEX_NONE;
			if (Climb != INDEX_NONE)
			{
				const PeakCore::LowWalls::Climb& Over = Walls.All()[static_cast<size_t>(Climb)];
				Route.Add(Peak::ToUnreal(Over.Before));
				Route.Add(Peak::ToUnreal(Over.After));
				RouteClimbs.Add({Route.Num() - 1, Climb});
			}
			Route.Add(Peak::ToUnreal(Layout.Nodes[static_cast<size_t>(Node)].Position));
			Last = Node;
		}
	}
	else
	{
		for (const int Node : Layout.FindPath(Start, Goal))
		{
			Route.Add(Peak::ToUnreal(Layout.Nodes[static_cast<size_t>(Node)].Position));
		}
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

/** Nothing going on and a long way ahead: nobody sees him, and the others wait for him. */
bool APeakBot::HasFarToGo() const
{
	return !Enemy.IsValid() && !bPosted && Errand == EErrand::Patrol && Route.Num() - RouteIndex > 16;
}

/** The fastest that he can go now, in cm/s, and still get round the next corners and stand at the end of his way. */
double APeakBot::PaceAhead(const FVector& Feet) const
{
	constexpr double Looks = 400.0;
	double Most = 1.0e4, Left = -PeakCore::GuardLegs::TurnsOff;
	FVector From = Feet;
	for (int32 Index = RouteIndex; Index < Route.Num() && Left < Looks; ++Index)
	{
		const FVector Leg = Route[Index] - From;
		Left += Leg.Size2D();
		double After = PeakCore::GuardLegs::Before(PeakCore::GuardLegs::TurnsOff, 0.0);
		if (Index + 1 < Route.Num())
		{
			const double Same = FVector::DotProduct(Leg.GetSafeNormal2D(), (Route[Index + 1] - Route[Index]).GetSafeNormal2D());
			After = PeakCore::GuardLegs::RoundCorner(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Same, -1.0, 1.0))));
		}
		Most = FMath::Min(Most, PeakCore::GuardLegs::Before(Left, After));
		From = Route[Index];
	}
	return Most;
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
		if (Offset.Size2D() > (ClimbTo(RouteIndex + 1) != INDEX_NONE ? 25.0 : 60.0) || FMath::Abs(Offset.Z) > 120.0)
		{
			break;
		}
		if (Enemy.IsValid())
		{
			LookedPlaces.Add({Route[RouteIndex], Now});
			if (LookedPlaces.Num() > 40)
			{
				LookedPlaces.RemoveAt(0);
			}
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
	if (Now - StuckSince > 1.2 || FMath::Abs(Offset.Z) > 450.0) // blocked, or fell off
	{
		++StuckCount;
		SidestepUntil = Now + 0.5;
		SidestepSide = PeakBotDetail::RandomSide();
		if (Errand == EErrand::Flank && StuckCount <= PeakCore::FlankTries && FMath::Abs(Offset.Z) <= 450.0)
		{
			return true; // past whoever stands there, and on
		}
		ClearRoute();
		bFreshTrail = true;
		return false;
	}
	const int32 Wall = ClimbTo(RouteIndex);
	if (Wall != INDEX_NONE)
	{
		return GoOver(Me, Wall);
	}
	const FVector Way = Offset.GetSafeNormal2D();
	const bool bHurry = bVisible || bRushing || Errand == EErrand::Hide;
	if (!bHurry && ((!WatchesPlace(Me) && LooksFirst(Way)) || WaitsBehind(Me, Way) || WaitsForFire(Me, Way)))
	{
		StuckSince = Now; // stands because he wants to
		return true;
	}
	// Slower before a corner and before the end of the way, as anybody has to be who weighs something.
	const double Full = (IsRunning(Me) || HasFarToGo() ? PeakCore::GuardLegs::Run : PeakCore::GuardLegs::Walk) * FMath::Max(Me.Body().GetFunction().MoveSpeed, 0.1);
	MoveWish = Way * FMath::Min(Pace, PaceAhead(Feet) / Full);
	return true;
}

int32 APeakBot::ClimbTo(int32 Index) const
{
	for (const TPair<int32, int32>& Climb : RouteClimbs)
	{
		if (Climb.Key == Index)
		{
			return Climb.Value;
		}
	}
	return INDEX_NONE;
}

bool APeakBot::IsShut(int32 Wall) const
{
	for (const TPair<int32, double>& Shut : ShutWalls)
	{
		if (Shut.Key == Wall && Now < Shut.Value)
		{
			return true;
		}
	}
	return false;
}

void APeakBot::ShutWall(int32 Wall)
{
	constexpr double Seconds = 20.0;
	if (ShutWalls.Num() > 8)
	{
		ShutWalls.RemoveAt(0);
	}
	ShutWalls.Add({Wall, Now + Seconds});
	ClearRoute();
	bFreshTrail = true;
}

/** The last steps up to a wall. False if he cannot get over it now: then he looks for another way. */
bool APeakBot::GoOver(const APeakCharacter& Me, int32 Index)
{
	const APeakGameMode* const Mode = APeakGameMode::Get(this);
	const PeakCore::LowWalls::Climb& Climb = Mode->City()->Walls().All()[static_cast<size_t>(Index)];
	const FVector Way = Peak::ToUnreal(Climb.Wall.Way), Middle = Peak::ToUnreal(Climb.Wall.Middle), After = Peak::ToUnreal(Climb.After), Feet = PeakBotDetail::FeetOf(Me);
	const double Ahead = FVector::DotProduct(Middle - Feet, Way), Aside = (Middle - Feet - Way * Ahead).Size2D();
	if (bVisible || Aside > 45.0 || Ahead < PeakCore::Vaulting::Least - 16.0 || Ahead > 350.0)
	{
		ShutWall(Index);
		return false;
	}
	const FVector Looks = FRotator(0.0, GetControlRotation().Yaw, 0.0).Vector();
	if (FVector::DotProduct(Looks, Way) < 0.77)
	{
		StuckSince = Now; // turns towards it first
		MoveWish = FVector::ZeroVector;
		return true;
	}
	MoveWish = Way * 0.8;
	if (Ahead > PeakCore::Vaulting::Run)
	{
		return true;
	}
	bool bFree = true;
	for (const TObjectPtr<APeakCharacter>& Person : Mode->Characters())
	{
		if (IsValid(Person) && Person.Get() != &Me && Person->IsActive() && FMath::Abs(Person->GetActorLocation().Z - Me.GetActorLocation().Z) < 200.0)
		{
			const FVector To = PeakBotDetail::FeetOf(*Person) - Feet;
			const double Along = FVector::DotProduct(To, Way);
			bFree &= Along < -20.0 || Along > Ahead + 200.0 || (To - Way * Along).Size2D() > 75.0;
		}
	}
	// What stands on it or hangs over it is not in the plan of the city.
	const FVector Side(-Way.Y, Way.X, 0.0);
	for (const double Across : {-28.0, 0.0, 28.0})
	{
		for (const double Up : {14.0, 60.0})
		{
			const FVector High = Side * Across + FVector(0.0, 0.0, Climb.Wall.High + Up);
			bFree = bFree && ClearLine(GetWorld(), Middle - Way * 95.0 + High, Middle + Way * 85.0 + High, &Me);
		}
	}
	bFree = bFree && ClearLine(GetWorld(), After + FVector(0.0, 0.0, 170.0), After + FVector(0.0, 0.0, 30.0), &Me);
	if (!bFree)
	{
		ShutWall(Index);
		return false;
	}
	ClimbNow = Index;
	return true;
}

bool APeakBot::HasRoom(const APeakCharacter& Me, const APeakGameMode& Mode, const FVector& Way) const
{
	constexpr double Step = 45.0, Body = 32.0;
	const FVector Hip = Me.GetActorLocation();
	for (const TObjectPtr<APeakCharacter>& Person : Mode.Characters())
	{
		if (IsValid(Person) && Person.Get() != &Me && Person->IsActive() && FMath::Abs(Person->GetActorLocation().Z - Hip.Z) < 150.0)
		{
			const double Then = FVector::Dist2D(Person->GetActorLocation(), Hip + Way * Step);
			if (Then < 2.0 * Body + 4.0 && Then < FVector::Dist2D(Person->GetActorLocation(), Hip))
			{
				return false;
			}
		}
	}
	// Both shoulders have to fit past the edge, not only the middle of him.
	const FVector Across = FVector(-Way.Y, Way.X, 0.0) * (Body - 4.0);
	const FVector Reach = Way * (Step + Body);
	const FVector Shin = PeakBotDetail::FeetOf(Me) + FVector(0.0, 0.0, 54.0); // over what he can step on
	for (const FVector& From : {Hip + Across, Hip - Across, Shin + Across, Shin - Across})
	{
		if (!ClearLine(GetWorld(), From, From + Reach, &Me))
		{
			return false;
		}
	}
	return IsFloorAhead(Me, Way * Step);
}

void APeakBot::GetUnstuck(const APeakCharacter& Me, double DeltaSeconds)
{
	constexpr double Notices = 0.25, Detour = 0.35, Again = 1.2;
	const bool bDetour = Now < DetourUntil;
	if (bDetour)
	{
		Stride = DetourWay * 0.7;
	}
	const bool bPushes = (bDetour || MoveWish.Size() > 0.12) && Stride.Size() > 0.12 && Me.GetVelocity().Size2D() < 60.0 * Stride.Size() * Me.Body().GetFunction().MoveSpeed * (Me.InShock() ? 0.5 : 1.0);
	BlockedFor = bPushes ? BlockedFor + DeltaSeconds : 0.0;
	const APeakGameMode* Mode = BlockedFor > (bDetour ? 0.5 : 1.0) * Notices ? APeakGameMode::Get(this) : nullptr;
	if (!Mode)
	{
		return;
	}
	BlockedFor = 0.0;
	const bool bAgain = Now - DetourUntil < Again;
	DetourTries = bAgain ? DetourTries + 1 : 0;
	if (bAgain)
	{
		// The way round did not help, so whatever he wanted there, he drops it.
		StrafeSide = 0.0;
		DoorUntil = 0.0;
		if (PeekSide != 0.0)
		{
			EndPeek(2.0);
		}
		if (Errand == EErrand::Hide && DetourTries >= 2)
		{
			// The way back is shut, so it has to be fought out here.
			NextHide = Now + 2.5;
			Begin(EErrand::Search);
		}
		else if (Route.Num() > 0 && Errand != EErrand::Hide)
		{
			++StuckCount;
			ClearRoute();
			bFreshTrail = !bSearched;
		}
	}
	// Every further try begins with another direction than the last one.
	const FVector Way = (bDetour ? DetourWay : MoveWish).GetSafeNormal2D();
	const double First = PeakBotDetail::RandomSide();
	const double Turns[] = {50.0 * First, -50.0 * First, 90.0 * First, -90.0 * First, 135.0 * First, -135.0 * First, 180.0};
	for (int32 Try = 0; Try < 7; ++Try)
	{
		const FVector Round = FRotator(0.0, Turns[(Try + 2 * DetourTries) % 7], 0.0).RotateVector(Way);
		if (HasRoom(Me, *Mode, Round))
		{
			DetourWay = Round;
			DetourUntil = Now + Detour;
			Stride = DetourWay * 0.7;
			return;
		}
	}
	// No room at all: stand still for a moment instead of walking on the spot.
	DetourWay = FVector::ZeroVector;
	DetourUntil = Now + Detour;
	Stride = FVector::ZeroVector;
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
	if (Now < StareUntil || bFreshStart)
	{
		return; // something is wrong, or the player has only just come back
	}
	if (bPosted)
	{
		KeepPost(Me, Mode.City()->Layout());
		return;
	}
	const APeakCharacter* Leader = FindLeader(Me, Mode);
	// Slow through the rooms, brisk when the next floor to search is far away.
	const double Pace = Route.Num() - RouteIndex > 8 ? 0.9 : Leader ? 1.2 * PeakBotDetail::SearchPace : PeakBotDetail::SearchPace;
	if (Walk(Me, Pace))
	{
		return;
	}
	if (HasArrived())
	{
		GlanceUntil = 0.0;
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
	if (!TakesTurn())
	{
		return;
	}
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

void APeakBot::KeepPost(const APeakCharacter& Me, const PeakCore::CityLayout& Layout)
{
	if (Walk(Me, 0.85 * PeakBotDetail::SearchPace))
	{
		return;
	}
	if (HasArrived())
	{
		// Longest where he is supposed to stand. First he looks where he should, then about.
		WaitUntil = Now + (bFarEnd ? FMath::FRandRange(2.0, 5.0) : FMath::FRandRange(5.0, 11.0));
		GlanceYaw = 0.0;
		GlanceUntil = Now + FMath::FRandRange(1.2, 2.5);
		ClearRoute();
	}
	const FVector Home = Peak::ToUnreal(MyPost.Feet), Other = Peak::ToUnreal(MyPost.RoundsTo), Here = PeakBotDetail::FeetOf(Me);
	const FVector ToSee = Peak::ToUnreal(MyPost.LookAt) - Here;
	if (ToSee.Size2D() > 100.0)
	{
		LookYaw = ToSee.Rotation().Yaw;
	}
	if (Now < WaitUntil || Now < NextPath)
	{
		return;
	}
	const bool bStands = FVector::DistSquared(Home, Other) < FMath::Square(60.0);
	if (bStands && FVector::DistSquared(Home, Here) < FMath::Square(100.0))
	{
		return;
	}
	if (TakesTurn())
	{
		bFarEnd = !bStands && !bFarEnd;
		SetCourse(Me, Layout, Layout.NearestNode(Peak::ToCore(bFarEnd ? Other : Home)));
	}
}

void APeakBot::DoCheck(const APeakCharacter& Me, const PeakCore::CityLayout& Layout)
{
	const APeakCharacter* Body = Fallen.Get();
	if (!Body || Body->IsActive() || Now - MoodSince > 14.0) // awake again, taken away, or out of reach
	{
		Begin(EErrand::Patrol);
		return;
	}
	if (Now < StareUntil || bFreshStart)
	{
		return;
	}
	if (KneelUntil > 0.0)
	{
		if (Now >= KneelUntil)
		{
			Fallen.Reset();
			MoodSince = Now; // on edge from here on
			WaitUntil = Now + FMath::FRandRange(1.0, 2.0);
			Begin(EErrand::Patrol);
		}
		return;
	}
	const FVector Feet = PeakBotDetail::FeetOf(*Body);
	const bool bThere = FVector::Dist(Feet, PeakBotDetail::FeetOf(Me)) < 150.0;
	if (!bThere && Walk(Me, 0.75))
	{
		return;
	}
	if (bThere || HasArrived())
	{
		// Down beside him, a look at him, then all round: whoever did it may still be here.
		KneelUntil = CrouchUntil = Now + FMath::FRandRange(3.0, 4.5);
		NoticeAt = Body->ChestLocation();
		LookYaw = (NoticeAt - Me.EyeLocation()).Rotation().Yaw;
		StareUntil = Now + 1.3;
		GlanceUntil = 0.0;
		ClearRoute();
		return;
	}
	if (Now >= NextPath && TakesTurn())
	{
		SetCourse(Me, Layout, Layout.NearestNode(Peak::ToCore(Feet)));
	}
}

void APeakBot::ConsiderFlank(const APeakCharacter& Me, const APeakGameMode& Mode)
{
	const bool bKnows = Mood == PeakCore::CrewMood::Fighting || Mood == PeakCore::CrewMood::Hunting;
	if (!bKnows || !Enemy.IsValid() || bVisible || Errand == EErrand::Flank || Errand == EErrand::Hide || Now < NextFlank || Now < NextPath)
	{
		return;
	}
	NextFlank = Now + FMath::FRandRange(0.4, 0.7);
	if (PeakCore::GoesRound(FlankChance(Me, Mode)))
	{
		StartFlank(Me, Mode);
	}
}

/** The way round that belongs to his post counts as long as the enemy is on that floor. */
bool APeakBot::HasPlannedFlank() const
{
	return bPosted && FMath::Abs(KnownFeet.Z - Peak::ToUnreal(MyPost.Feet).Z) <= 250.0;
}

PeakCore::FlankFacts APeakBot::FlankChance(const APeakCharacter& Me, const APeakGameMode& Mode) const
{
	PeakCore::FlankFacts Facts;
	const FVector Home = Peak::ToUnreal(MyPost.Feet);
	const bool bPlanned = HasPlannedFlank();
	Facts.SinceSeen = Now - LastSeenTime;
	Facts.SinceNews = Now - KnownTime;
	// Without a plan StartFlank looks for a way on the map, and whoever is that near needs none.
	Facts.WayToGo = FVector::Dist(bPlanned ? Peak::ToUnreal(MyPost.Flank) : KnownFeet, PeakBotDetail::FeetOf(Me));
	Facts.PostToEnemy = FVector::Dist(bPlanned ? Home : PeakBotDetail::FeetOf(Me), KnownFeet);
	Facts.Hurt = WoundUrgency > PeakBotDetail::SeriousWound;
	Facts.SomebodyGoes = MateMoves(Me, Mode);
	for (const TObjectPtr<APeakCharacter>& Person : Mode.Characters())
	{
		if (IsValid(Person) && Person.Get() != &Me && Person->Team == Me.Team && Person->IsActive())
		{
			const APeakBot* Mate = Cast<APeakBot>(Person->GetController());
			Facts.MateBusy |= Mate && Mate->Enemy == Enemy && (Now - Mate->LastSeenTime < 1.5 || Now - Mate->LastHit < 3.0);
			Facts.EdgeHeld |= Mate && Mate->Enemy == Enemy && (Mate->PeekSide != 0.0 || Mate->FiresAtEdge()) && Now - Mate->LastSeenTime < 8.0;
		}
	}
	return Facts;
}

bool APeakBot::StartFlank(const APeakCharacter& Me, const APeakGameMode& Mode)
{
	if (!TakesTurn())
	{
		return false;
	}
	const PeakCore::CityLayout& Layout = Mode.City()->Layout();
	if (!HasPlannedFlank())
	{
		const FVector Feet = PeakBotDetail::FeetOf(Me);
		std::vector<PeakCore::Vec3> Mates;
		for (const TObjectPtr<APeakCharacter>& Person : Mode.Characters())
		{
			const APeakBot* Mate = IsValid(Person) && Person.Get() != &Me && Person->Team == Me.Team && Person->IsActive() ? Cast<APeakBot>(Person->GetController()) : nullptr;
			if (Mate && Mate->Enemy == Enemy && Now - Mate->LastSeenTime < 8.0)
			{
				Mates.push_back(Peak::ToCore(PeakBotDetail::FeetOf(*Person)));
			}
		}
		const PeakCore::Vec3 Front = PeakCore::FrontOf(Peak::ToCore(KnownFeet), Peak::ToCore(Feet), Mates);
		const std::vector<int> Way = PeakCore::WayRound(Layout.Nodes, Layout.NearestNode(Peak::ToCore(Feet)), Peak::ToCore(KnownFeet), Front);
		if (Way.size() < 2)
		{
			NextFlank = Now + 4.0; // he stays where he is of some use
			return false;
		}
		Say(Me, PeakCore::CrewCall::Moving);
		EndPeek(0.0);
		Begin(EErrand::Flank);
		ClearRoute();
		for (const int Node : Way)
		{
			Route.Add(Peak::ToUnreal(Layout.Nodes[static_cast<size_t>(Node)].Position));
		}
		RouteGoal = Way.back();
		RouteIndex = 1;
		NextPath = Now + 1.0;
		NextFlank = Now + 20.0;
		return true;
	}
	Say(Me, PeakCore::CrewCall::Moving);
	EndPeek(0.0);
	Begin(EErrand::Flank);
	SetCourse(Me, Layout, Layout.NearestNode(MyPost.Flank));
	NextFlank = Now + 20.0;
	if (Route.Num() == 0)
	{
		Begin(EErrand::Search);
		return false;
	}
	return true;
}

bool APeakBot::HasRoundsToSpare(const APeakCharacter& Me) const
{
	return !Me.Weapon().Reloading() && Me.Weapon().Ammo() * 5 > Me.Weapon().Spec().MagazineSize * 2;
}

void APeakBot::AnswerLooks(const APeakCharacter& Me, const APeakGameMode& Mode)
{
	if (bAnswered || bVisible || !Enemy.IsValid() || Watched != Enemy || PeakCore::IsCalm(Mood) || Errand == EErrand::Hide || Errand == EErrand::Flank || IsPushing() || bSearched)
	{
		return;
	}
	PeakCore::CornerFacts Facts;
	Facts.Looks = 1 + FMath::FloorToInt32(Places.Repeats);
	Facts.SinceSeen = Now - InViewTime;
	if (Facts.Looks < PeakCore::StaleLooks)
	{
		return; // spares the rest of the work
	}
	PeakCore::FlankFacts Round = FlankChance(Me, Mode);
	Round.Looks = Facts.Looks;
	Facts.DistanceCm = FVector::Dist(Me.EyeLocation(), Edge);
	Facts.Rounds = HasRoundsToSpare(Me);
	Facts.CanGoRound = PeakCore::GoesRound(Round) && Now >= NextPath;
	Facts.SameFloor = FMath::Abs(KnownFeet.Z - PeakBotDetail::FeetOf(Me).Z) < 100.0;
	Facts.SomebodyMoves = MateMoves(Me, Mode);
	Facts.Hurt = WoundUrgency > PeakBotDetail::SeriousWound;
	PeakCore::CornerAnswer Answer = PeakCore::AnswerCorner(Facts, FMath::FRand());
	if (Answer == PeakCore::CornerAnswer::Wait)
	{
		return;
	}
	bAnswered = true;
	if (Answer == PeakCore::CornerAnswer::GoRound && StartFlank(Me, Mode))
	{
		return;
	}
	if (Answer == PeakCore::CornerAnswer::Push)
	{
		StartPush(Me);
		return;
	}
	EdgeFrom = Now + PeakCore::EdgeFireDelay(FMath::FRand());
	EdgeUntil = EdgeFrom + PeakCore::EdgeFireSeconds(FMath::FRand());
	if (PeekSide != 0.0 && !bExposed)
	{
		PhaseUntil = FMath::Min(PhaseUntil, EdgeFrom); // out for it, he fires from his own corner
		EdgeUntil += 0.5;
	}
}

void APeakBot::StartPush(const APeakCharacter& Me)
{
	constexpr double Gathers = 0.35; // he calls, and then he goes
	Say(Me, PeakCore::CrewCall::Moving);
	EndPeek(2.5);
	Begin(EErrand::Search);
	bFreshTrail = true;
	bSearched = false;
	HoldUntil = EdgeUntil = 0.0;
	StareUntil = Now + Gathers;
	PushUntil = StareUntil + PeakCore::PushSeconds;
}

void APeakBot::UseHisReload(const APeakCharacter& Me, const APeakGameMode& Mode)
{
	if (ReloadFrom < 0.0 || Now < ReloadFrom)
	{
		return;
	}
	const bool bTooLate = Now > ReloadFrom + PeakCore::ReloadUsefulSeconds;
	ReloadFrom = -1.0;
	if (bTooLate || bVisible || !Enemy.IsValid() || Errand == EErrand::Hide || Errand == EErrand::Flank || IsPushing())
	{
		return;
	}
	Say(Me, PeakCore::CrewCall::HeReloads);
	PeakCore::ReloadFacts Facts;
	Facts.DistanceCm = FVector::Dist(KnownFeet, PeakBotDetail::FeetOf(Me));
	Facts.Stress = Nerves.Stress();
	Facts.SameFloor = FMath::Abs(KnownFeet.Z - PeakBotDetail::FeetOf(Me).Z) < 100.0;
	Facts.Rounds = HasRoundsToSpare(Me);
	Facts.Hurt = WoundUrgency > PeakBotDetail::SeriousWound;
	Facts.SomebodyMoves = MateMoves(Me, Mode);
	if (PeakCore::RushesReload(Facts, FMath::FRand()))
	{
		StartPush(Me);
	}
	else if (PeekSide != 0.0 && !bExposed)
	{
		PhaseUntil = Now;
	}
}

TArray<APeakBot*> APeakBot::Partners(const APeakCharacter& Me, const APeakGameMode& Mode) const
{
	TArray<APeakBot*> Found;
	for (const TObjectPtr<APeakCharacter>& Person : Mode.Characters())
	{
		if (IsValid(Person) && Person.Get() != &Me && Person->Team == Me.Team && Person->IsActive())
		{
			APeakBot* Mate = Cast<APeakBot>(Person->GetController());
			if (Mate && Mate->Enemy == Enemy && !PeakCore::IsCalm(Mate->Mood))
			{
				Found.Add(Mate);
			}
		}
	}
	return Found;
}

void APeakBot::AskForCover(const APeakCharacter& Me, const APeakGameMode& Mode)
{
	const TArray<APeakBot*> Mates = Partners(Me, Mode);
	if (Mates.Num() == 0)
	{
		return;
	}
	Say(Me, PeakCore::CrewCall::CoverMe);
	for (APeakBot* Mate : Mates)
	{
		const APeakCharacter* Body = Cast<APeakCharacter>(Mate->GetPawn());
		// He fires where he saw the enemy himself, not where somebody else did.
		if (Body && !Mate->bVisible && !Mate->FiresAtEdge() && Mate->Errand != EErrand::Hide && Mate->Errand != EErrand::Flank && Now - Mate->LastSeenTime < 8.0 && Mate->HasRoundsToSpare(*Body))
		{
			Mate->EdgeFrom = Now + FMath::FRandRange(0.25, 0.6);
			Mate->EdgeUntil = Mate->EdgeFrom + PeakCore::EdgeFireSeconds(FMath::FRand());
			if (Mate->PeekSide != 0.0 && !Mate->bExposed)
			{
				Mate->PhaseUntil = FMath::Min(Mate->PhaseUntil, Mate->EdgeFrom);
			}
			return;
		}
	}
}

void APeakBot::PlanHold(const APeakCharacter& Me, const APeakGameMode& Mode)
{
	const TArray<APeakBot*> Mates = Partners(Me, Mode);
	const auto Weigh = [this](const APeakBot& Mind)
	{
		return PeakCore::Candidate{Mind.GetPawn() ? FVector::Dist(Mind.GetPawn()->GetActorLocation(), Known) : 1.0e6, Mind.Nerves.Stress(), Mind.WoundUrgency > PeakBotDetail::SeriousWound};
	};
	std::vector<PeakCore::Candidate> Others;
	for (const APeakBot* Mate : Mates)
	{
		Others.push_back(Weigh(*Mate));
	}
	PeakCore::HoldFacts Facts;
	Facts.Alone = Others.empty();
	Facts.First = !Facts.Alone && PeakCore::GoesFirst(Weigh(*this), Others);
	Facts.HasLine = ClearLine(GetWorld(), Me.EyeLocation(), Known, &Me, Enemy.Get());
	Facts.Stress = Nerves.Stress();
	HoldUntil = Now + PeakCore::HoldSeconds(Facts, FMath::FRand());
}

int32 APeakBot::PickSearch(const APeakCharacter& Me, const APeakGameMode& Mode)
{
	const PeakCore::CityLayout& Layout = Mode.City()->Layout();
	const int32 Here = Layout.NearestNode(Peak::ToCore(PeakBotDetail::FeetOf(Me)));
	if (Here >= 0)
	{
		// What lies open from here needs nobody to walk there.
		for (const int Link : Layout.Nodes[static_cast<size_t>(Here)].Links)
		{
			const FVector Place = Peak::ToUnreal(Layout.Nodes[static_cast<size_t>(Link)].Position);
			if (ClearLine(GetWorld(), Me.EyeLocation(), Place + FVector(0.0, 0.0, 60.0), &Me, Enemy.Get()))
			{
				LookedPlaces.Add({Place, Now});
			}
		}
		while (LookedPlaces.Num() > 40)
		{
			LookedPlaces.RemoveAt(0);
		}
	}
	std::vector<PeakCore::LookedAt> Seen;
	std::vector<PeakCore::Vec3> Taken;
	const auto Remember = [&](const APeakBot& Mind)
	{
		for (const FLookedAt& Look : Mind.LookedPlaces)
		{
			Seen.push_back({Peak::ToCore(Look.Place), Now - Look.Time});
		}
	};
	Remember(*this);
	for (const APeakBot* Mate : Partners(Me, Mode))
	{
		Remember(*Mate);
		if (Mate->Route.Num() > Mate->RouteIndex)
		{
			Taken.push_back(Peak::ToCore(Mate->Route[Mate->Route.Num() - 1]));
		}
		Taken.push_back(Peak::ToCore(PeakBotDetail::FeetOf(*CastChecked<APeakCharacter>(Mate->GetPawn()))));
	}
	return PeakCore::NextPlace(Layout.Nodes, Layout.NearestNode(Peak::ToCore(KnownFeet)), Now - KnownTime, Peak::ToCore(PeakBotDetail::FeetOf(Me)), Seen, Taken,
		[]() { return static_cast<double>(FMath::FRand()); });
}

void APeakBot::DoFlank(const APeakCharacter& Me)
{
	if (Now < StareUntil || Walk(Me, 0.95))
	{
		return;
	}
	Begin(EErrand::Search); // round there, and now towards him
	bFreshTrail = true;
	bSearched = false;
}

void APeakBot::DoSearch(const APeakCharacter& Me, const PeakCore::CityLayout& Layout)
{
	Begin(EErrand::Search);
	if (Now < StareUntil)
	{
		return;
	}
	const bool bSuspicious = Mood == PeakCore::CrewMood::Suspicious;
	if (Now < HoldUntil && Mood == PeakCore::CrewMood::Hunting && !bRushing && !IsPushing() && !bSearched)
	{
		DoHold(Me);
		return;
	}
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	if (!Mode)
	{
		return;
	}
	if (bFreshTrail && Now >= NextPath && Now >= SidestepUntil)
	{
		if (!TakesTurn())
		{
			return;
		}
		bFreshTrail = bSearched = false;
		// One man looks at the place itself. Whoever else hunts him looks where he can have gone from there.
		bool bTaken = false;
		for (const APeakBot* Mate : bSuspicious || IsPushing() ? TArray<APeakBot*>() : Partners(Me, *Mode))
		{
			bTaken |= Mate->Errand == EErrand::Search && Mate->Route.Num() > Mate->RouteIndex && !Mate->bSearched && FVector::DistSquared(Mate->Route[Mate->Route.Num() - 1], KnownFeet) < FMath::Square(500.0);
		}
		if (bTaken)
		{
			bSearched = true;
			SearchedAt = Now;
			WaitUntil = Now;
			SetCourse(Me, Layout, PickSearch(Me, *Mode));
		}
		else
		{
			if (!bSuspicious && !bRushing && !IsPushing())
			{
				Say(Me, PeakCore::CrewCall::Moving);
			}
			SetCourse(Me, Layout, NodeFacing(Layout, KnownFeet));
		}
	}
	// Slow near the last sighting: rushing round the corner would waste the chance to peek it.
	const bool bNear = bRushing ? !IsRunning(Me) : FVector::DistSquared(PeakBotDetail::FeetOf(Me), KnownFeet) < FMath::Square(1500.0);
	if (Walk(Me, IsPushing() ? 0.7 : bNear || bSuspicious ? PeakBotDetail::SearchPace : 0.8) || (Now < NextPath && !HasArrived()))
	{
		return;
	}
	// Nobody here, or no way there: look around nearby until the memory fades.
	if (!bSearched)
	{
		bSearched = true;
		SearchedAt = Now;
		GlanceUntil = 0.0;
		WaitUntil = Now + FMath::FRandRange(1.0, 2.0);
	}
	if (bSuspicious || Now < WaitUntil || Now < NextPath)
	{
		return; // a noise is worth a look at the place, not at the whole floor
	}
	if (LeavesDoorway(Me) || !TakesTurn())
	{
		return;
	}
	WaitUntil = 0.0;
	SetCourse(Me, Layout, PickSearch(Me, *Mode));
}

void APeakBot::DoHold(const APeakCharacter& Me)
{
	Begin(EErrand::Search);
	if (LeavesDoorway(Me))
	{
		return;
	}
	if (Now >= NextCover && TakesTurn())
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
		// Out of sight there is time to bandage, to reload and to get over it. Still in sight, it has to be fought out.
		if (!bVisible && HasArrived() && (bHelpless || (!Nerves.IsSteady() && Now < HideUntil)))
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
	// Whoever is shot at in the open, or has fired twice from there, wants something in front of him.
	if ((Nerves.WantsCover() || BurstsInOpen >= 2) && !bBursting && Retreat())
	{
		BurstsInOpen = 0;
		return;
	}
	if (Now >= NextCover && TakesTurn())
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
		if (bFreshTrail && Now >= NextPath && TakesTurn())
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
		if (Now >= NextPath && (RouteIndex >= Route.Num() || Now - BlockedSince < 2.0 * SideStepSeconds) && TakesTurn())
		{
			SetCourse(Me, Layout, NodeFacing(Layout, KnownFeet));
			BlockedSince = Now - 2.0 * SideStepSeconds;
		}
		if (Walk(Me, 0.8))
		{
			return;
		}
	}
	if (LeavesDoorway(Me))
	{
		return;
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
	const FVector Feet = PeakBotDetail::FeetOf(Me);
	const int32 Start = Layout.NearestNode(Peak::ToCore(Feet));
	if (Start < 0)
	{
		return false;
	}
	const double Near = FVector::Dist(Feet, KnownFeet);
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
			HideUntil = Now + 7.0;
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
			// Never towards him.
			const double Gap = FVector::Dist(Peak::ToUnreal(Layout.Nodes[static_cast<size_t>(Link)].Position), KnownFeet);
			if (Steps.Num() < 40 && Gap > FMath::Min(Near - 120.0, 600.0) && !Steps.ContainsByPredicate([Link](const FStep& Step) { return Step.Node == Link; }))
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
			const FVector Hip = Me.GetActorLocation();
			const auto CanStandAt = [&](const FVector& There)
			{
				const FVector Way = There.GetSafeNormal() * (There.Size() + 25.0);
				return IsFloorAhead(Me, There) && (Step == 0 || ClearLine(GetWorld(), Hip, Hip + Way, &Me));
			};
			if (!CanStandAt(Shift))
			{
				continue;
			}
			// As far behind the edge as the lean still reaches out of, or a shoulder shows while the head is hidden.
			// Barrel is how much further than the eye the gun has to come out, so that it doesn't go through the wall.
			constexpr double Barrel = 6.0;
			for (const double Deeper : {35.0, 28.0, 21.0, 14.0, 7.0})
			{
				const FVector There = Shift - Right * (Side * Deeper);
				if (LeanNeeded(Me, Side, There - Right * (Side * Barrel)) > 0.0 && CanStandAt(There))
				{
					Shift = There;
					break;
				}
			}
			PeekSide = Side;
			PeekSpot = PeakBotDetail::FeetOf(Me) + Shift;
			PeekMisses = 0;
			LooksLeft = FMath::RandRange(2, 5);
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
		if (bVisible && bMuzzleBlocked && Me.GunAtShoulder())
		{
			PeekLean = FMath::Min(PeekLean + 3.0, PeakCore::LeanPose::FullLeanDeg.Now()); // the gun has to come round the corner too
		}
		// Nobody there: a second is enough to know, unless a mate counts on him.
		if (!bSeenThisPeek && !bCoversMate && !bSuppress && InViewTime < ExposedAt && Now - ExposedAt > PeakCore::EmptyLookSeconds && !bBursting)
		{
			PhaseUntil = FMath::Min(PhaseUntil, Now);
		}
		// Back behind the corner after every burst, and never stay out with nothing to shoot.
		if (Lowers > 0.0 || (bBurstDone && !Me.InShock()) || bEmpty || Gun.Reloading() || bWounded || (Now >= PhaseUntil + (InViewTime == LastSense ? 1.5 : 0.0) && !bBursting))
		{
			// First the muzzle goes down, then he goes back: otherwise it would catch on the corner.
			constexpr double LowersFirst = 0.12;
			Lowers = Lowers > 0.0 ? Lowers : Now;
			if (Now - Lowers < LowersFirst)
			{
				bBurstDone = false;
				return;
			}
			bExposed = false;
			HiddenSince = Now;
			PhaseUntil = Now + PeakCore::PeekRest(FMath::FRand(), FMath::FRand()) * Nerves.Rest();
			--LooksLeft;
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
	// A mate who runs or reloads does not wait until this one feels like it.
	const bool bHelps = bCoversMate && !Nerves.Ducks() && Now - HiddenSince > PeakCore::HelpsAfterSeconds && Now - LastSeenTime < 12.0;
	if ((Now < PhaseUntil && !bHelps) || bEmpty || Gun.Reloading() || bWounded)
	{
		return;
	}
	if (LooksLeft <= 0)
	{
		EndPeek(FMath::FRandRange(0.8, 2.0)); // where he came out so often, a gun waits for him by now
		return;
	}
	if (!Me.HandsReadyFor(PeekSide < 0.0 ? -1 : 1) && Now - HiddenSince < 1.5)
	{
		return; // the gun goes to the shoulder on that side first, out of sight
	}
	const double Needed = LeanNeeded(Me, PeekSide, FVector::ZeroVector);
	PeekLean = FMath::Min((Needed > 0.0 ? Needed : PeakBotDetail::PeekDeg) + 4.0, PeakCore::LeanPose::FullLeanDeg.Now());
	bExposed = true;
	Lowers = 0.0;
	ExposedAt = Now;
	bSeenThisPeek = false;
	PhaseUntil = Now + PeakCore::PeekStay(FMath::FRand()) * Nerves.Stay();
}

bool APeakBot::HidesGun(const APeakCharacter& Me) const
{
	if (PeekSide == 0.0 || bSuppress || FVector::Dist2D(PeekSpot, PeakBotDetail::FeetOf(Me)) > 12.0 || !Me.HandsReadyFor(PeekSide < 0.0 ? -1 : 1))
	{
		return false;
	}
	if (!bExposed)
	{
		return !bVisible;
	}
	// He leans out with the muzzle low, looks, and brings the gun up once he sees somebody and it is past the corner.
	constexpr double LooksFor = 0.45, PastCorner = 0.7;
	const bool bOut = FMath::Abs(Me.LeanDeg()) >= PastCorner * PeekLean;
	return Lowers > 0.0 || (bGunHidden && !(bOut && (bVisible || Now - ExposedAt > LooksFor)));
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
		const APeakGameMode* Mode = APeakGameMode::Get(this);
		bool bMateReloads = false; // two empty guns at once are a gift
		if (Mode && Enemy.IsValid() && Gun.Ammo() > 0)
		{
			for (const APeakBot* Mate : Partners(Me, *Mode))
			{
				const APeakCharacter* Body = Cast<APeakCharacter>(Mate->GetPawn());
				bMateReloads |= Body && Body->Weapon().Reloading();
			}
		}
		if (!bMateReloads)
		{
			Me.Reload();
			if (Mode && Enemy.IsValid() && Gun.Reloading())
			{
				AskForCover(Me, *Mode);
			}
		}
	}
	return false;
}

void APeakBot::Aim(APeakCharacter& Me, double DeltaSeconds)
{
	const FVector Eye = Me.EyeLocation();
	const FRotator Current = GetControlRotation();
	FRotator Want(0.0, LookYaw, 0.0);
	double Glance = 0.0; // what the head does alone
	double Speed = 150.0, Push = 500.0; // degrees per second, and per second squared
	const bool bTrack = bVisible && Enemy.IsValid();
	if (bTrack)
	{
		FVector Point = MarkOn(*Enemy, Shown);
		const double Range = FVector::Dist(Eye, Point);
		Point += Enemy->GetVelocity() * (Range / 100.0 / Me.Weapon().Spec().Round.MuzzleVelocity);
		// The barrel sits below the eye. Up close it has to be held higher, or every shot meant for the chest lands in the belly.
		const FVector Below = FVector::VectorPlaneProject(Me.MuzzleLocation() - Eye, (Point - Eye).GetSafeNormal());
		Point -= Below * FMath::Max(1.0 - Range / (Me.Weapon().Spec().ZeroRangeM * 100.0), 0.0);
		Want = (Point - Eye).Rotation();
		TrackTime += Reacted() && !bWaiting && !Me.InShock() ? DeltaSeconds : 0.0;
		// Sway, slow hands and a weak grip come from the body. This is only the judgement of the eye.
		const double Dark = PeakCore::DarkAim(SightClear) * Nerves.Wander();
		const double Miss = Dark * PeakCore::MissDeg(TrackTime, Range, bWaiting);
		const double Pace = Enemy->GetVelocity().Size();
		const double Wander = Dark * (bWaiting ? PeakCore::WaitingWanderDeg(TrackTime, Range, Pace) : PeakCore::WanderDeg(Range, Pace, Shown == EPart::Head));
		const double Clock = Now + Phase;
		Want.Yaw += Miss * MissSide.X + Wander * (0.7 * FMath::Sin(Clock * 1.9) + 0.3 * FMath::Sin(Clock * 4.7));
		Want.Pitch += Miss * MissSide.Y + 0.7 * Wander * (0.7 * FMath::Sin(Clock * 2.3 + 1.0) + 0.3 * FMath::Sin(Clock * 5.3));
		// Pull the muzzle back down, less than perfectly.
		const FRotator Kick = Me.ViewRotation() - Current;
		Want.Pitch -= 0.6 * FRotator::NormalizeAxis(Kick.Pitch);
		Want.Yaw -= 0.6 * FRotator::NormalizeAxis(Kick.Yaw);
		// Until the reaction time is over the eyes have it, but the hands have not moved.
		Speed = Reacted() ? 240.0 : 40.0;
		Push = 1500.0;
	}
	else
	{
		TrackTime = PeakCore::TrackLeft(TrackTime, DeltaSeconds);
		// Eyes on the place when it is near or they have stopped for it, otherwise on the way there.
		if (WatchesPlace(Me))
		{
			Want = ((bSuppress ? SuppressMark() : Known) - Eye).Rotation();
			LookYaw = Want.Yaw;
			Speed = Mood == PeakCore::CrewMood::Suspicious ? 110.0 : 200.0;
			Push = Mood == PeakCore::CrewMood::Suspicious ? 350.0 : 900.0;
		}
		else if (!Enemy.IsValid() && Now < StareUntil)
		{
			Want = (NoticeAt - Eye).Rotation();
			LookYaw = Want.Yaw;
			Speed = 120.0;
			Push = 350.0;
		}
		else
		{
			const bool bWalks = RouteIndex < Route.Num();
			if (bWalks)
			{
				// Standing, he turns to the first leg. Walking, he already looks round the next corner.
				const int32 Leg = TurnSince > 0.0 ? RouteIndex : FMath::Min(RouteIndex + 1, Route.Num() - 1);
				const FVector Ahead = Route[Leg] + FVector(0.0, 0.0, 155.0) - Eye;
				if (Ahead.Size2D() > (TurnSince > 0.0 ? 30.0 : 80.0))
				{
					Want = Ahead.Rotation();
					LookYaw = Want.Yaw;
				}
				// On a stair eyes and gun go up or down along it, also when the next corner lies level behind it.
				const FVector Near = Route[RouteIndex] + FVector(0.0, 0.0, 155.0) - Eye;
				if (Near.Size2D() > 60.0 && FMath::Abs(Near.Z) > 0.25 * Near.Size2D() && FMath::Abs(Near.Rotation().Pitch) > FMath::Abs(Want.Pitch))
				{
					Want.Pitch = Near.Rotation().Pitch;
				}
			}
			if (Now >= GlanceUntil)
			{
				const PeakCore::Glance Next = PeakCore::NextGlance(Mood, bWalks, FMath::FRand(), FMath::FRand());
				GlanceYaw = Next.YawDeg;
				GlanceUntil = Now + Next.Seconds;
			}
			Glance = GlanceYaw;
			Speed = PeakCore::IsCalm(Mood) ? 90.0 : 140.0;
			Push = PeakCore::IsCalm(Mood) ? 260.0 : 500.0;
		}
	}
	BodyYaw = Want.Yaw;
	Want.Yaw += Glance;
	Want.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Want.Pitch), -80.0, 80.0);

	FVector2D Turn(FRotator::NormalizeAxis(Want.Yaw - Current.Yaw), FRotator::NormalizeAxis(Want.Pitch - Current.Pitch));
	double StepYaw = 0.0, StepPitch = 0.0;
	Neck.Step(Turn.X, Turn.Y, Speed, Push, DeltaSeconds, StepYaw, StepPitch);
	AimOff = (Turn - FVector2D(StepYaw, StepPitch)).Size();
	Turn = FVector2D(StepYaw, StepPitch);
	const FRotator Next(FRotator::NormalizeAxis(Current.Pitch) + Turn.Y, Current.Yaw + Turn.X, 0.0);
	SetControlRotation(Next);
	// Only player and AI controllers turn their pawn by themselves.
	Me.FaceRotation(Next, static_cast<float>(DeltaSeconds));
}

const APeakCharacter* APeakBot::MateInLine(const APeakCharacter& Me, const APeakGameMode& Mode) const
{
	const FVector Eye = Me.EyeLocation();
	const FVector Direction = Me.ViewRotation().Vector();
	const double Reach = FVector::Dist(Eye, Known) + 1500.0; // bullets go through people and thin walls
	for (const TObjectPtr<APeakCharacter>& Person : Mode.Characters())
	{
		if (!IsValid(Person) || Person.Get() == &Me || Person->Team != Me.Team || !Person->Body().Alive())
		{
			continue;
		}
		for (const EPart Part : {EPart::Chest, EPart::Head, EPart::Knees}) // a shot down at somebody close goes through the legs of whoever stands behind
		{
			const FVector Offset = PartLocation(*Person, Part) - Eye;
			const double Along = FVector::DotProduct(Offset, Direction);
			if (Along > 0.0 && Along < Reach && (Offset - Direction * Along).SizeSquared() < FMath::Square(60.0 + 0.02 * Along))
			{
				return Person.Get();
			}
		}
	}
	return nullptr;
}

bool APeakBot::MayShoot(const APeakCharacter& Me, const APeakGameMode& Mode) const
{
	int32 Shooters = 0;
	bool bJustNow = false;
	for (const TObjectPtr<APeakCharacter>& Person : Mode.Characters())
	{
		if (IsValid(Person) && Person.Get() != &Me && Person->Team == Me.Team && Person->Body().Alive())
		{
			const APeakBot* Mate = Cast<APeakBot>(Person->GetController());
			Shooters += Mate && Mate->bBursting ? 1 : 0;
			bJustNow |= Mate && Now - Mate->BurstStart < PeakCore::ApartSeconds;
		}
	}
	return bBursting || (Shooters < PeakCore::CrewTuning::MaxShooters && !bJustNow);
}

bool APeakBot::PullTrigger(const APeakCharacter& Me, const APeakGameMode& Mode)
{
	const PeakCore::WeaponAction& Gun = Me.Weapon();
	const PeakCore::WeaponSpec& Spec = Gun.Spec();
	// A pump gun shoots in the middle of loading, but it should have a few shells by then.
	const bool bReady = Gun.Ammo() > 0 && (!Gun.Reloading() || (Spec.Mode == PeakCore::FireMode::Pump && Gun.Ammo() >= 3));
	// Who comes out into a burst does not stop it.
	const bool bKeepsOn = bSuppress || (bBursting && FiresAtEdge());
	if (PeakCore::Cheats::EnemiesHoldFire || (!Reacted() && !bKeepsOn) || !Enemy.IsValid() || !bReady || bFreshStart || Me.InShock() || (bMuzzleBlocked && !bBursting))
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
		// The first burst at somebody he waited for corrects the second. Whoever is still out there gets it at once.
		NextBurst = Now + (!bVisible ? 1.7 : bWaiting ? PeakCore::CrewTuning::WaitingPause : 1.0) * PeakCore::BurstPause(Range, FMath::FRand());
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
	const APeakCharacter* InTheWay = MateInLine(Me, Mode);
	if (InTheWay)
	{
		// Out from behind him, to the side he is not on.
		StrafeSide = FVector::DotProduct(InTheWay->GetActorLocation() - Me.GetActorLocation(), PeakBotDetail::RightOf(*this)) > 0.0 ? -1.0 : 1.0;
		StrafeUntil = Now + 0.6;
	}
	if (InTheWay || !MayShoot(Me, Mode))
	{
		bBursting = false;
		NextBurst = Now + 0.1;
		return false;
	}
	if (!bBursting)
	{
		bBursting = true;
		BurstStart = Now;
		BurstsInOpen = PeekSide == 0.0 && bVisible ? BurstsInOpen + 1 : 0;
		const int32 Rounds = PeakCore::BurstRounds(Range, FMath::FRand());
		BurstEnd = bAuto ? Now + (Rounds - 0.5) * 60.0 / Spec.RoundsPerMinute
			: Spec.Mode == PeakCore::FireMode::Pump ? Now + 0.3 : Now + FMath::RandRange(2, 4) * 0.25;
		NextPull = Now;
		// Kneeling steadies nothing that is hidden by it, so the lower line is checked first.
		if (bVisible && PeekSide == 0.0 && Now >= CrouchUntil && FMath::FRand() < 0.2f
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
