// The city, bodies and bullets for the fight, by the rules of Core. What PeakCharacter.cpp and PeakBallistics.cpp do beyond that is only drawn or felt.
#include "World.h"

#include <tuple>

using namespace PeakCore;

APeakCity::APeakCity()
{
	Ground.Build(City.Blocks);
	LowOnes.Build(City);
	Asked.resize(City.Blocks.size());
	for (size_t i = 0; i < City.Blocks.size(); ++i)
	{
		const Block& b = City.Blocks[i];
		if (b.When == Moment::Before)
		{
			continue;
		}
		const auto reach = [&](double x, double y, double z) { return std::fabs(x) * b.Half.x + std::fabs(y) * b.Half.y + std::fabs(z) * b.Half.z; };
		const Vec3 e{reach(b.Box.X.x, b.Box.Y.x, b.Box.Z.x), reach(b.Box.X.y, b.Box.Y.y, b.Box.Z.y), reach(b.Box.X.z, b.Box.Y.z, b.Box.Z.z)};
		const auto cell = [](double v) { return static_cast<int>(std::floor(v / Cell)); };
		for (int x = cell(b.Box.Origin.x - e.x); x <= cell(b.Box.Origin.x + e.x); ++x)
		{
			for (int y = cell(b.Box.Origin.y - e.y); y <= cell(b.Box.Origin.y + e.y); ++y)
			{
				for (int z = cell(b.Box.Origin.z - e.z); z <= cell(b.Box.Origin.z + e.z); ++z)
				{
					Cells[{x, y, z}].push_back(static_cast<int32>(i));
				}
			}
		}
	}
}

namespace
{
/** Where the line enters the box, 0 to 1, or 2. How long it is inside goes to Through. */
double Enters(const Block& b, const Vec3& from, const Vec3& to, double* through = nullptr)
{
	const Vec3 a = b.Box.ToLocal(from), d = b.Box.ToLocal(to) - a;
	const double start[3] = {a.x, a.y, a.z}, step[3] = {d.x, d.y, d.z}, half[3] = {b.Half.x, b.Half.y, b.Half.z};
	double low = 0.0, high = 1e9;
	for (int n = 0; n < 3; ++n)
	{
		if (std::fabs(step[n]) < 1e-9)
		{
			if (std::fabs(start[n]) > half[n]) { return 2.0; }
			continue;
		}
		const double p = (-half[n] - start[n]) / step[n], q = (half[n] - start[n]) / step[n];
		low = std::max(low, std::min(p, q));
		high = std::min(high, std::max(p, q));
	}
	if (through) { *through = high - low; }
	return high > low && low <= 1.0 ? low : 2.0;
}
}

bool APeakCity::FirstHit(const FVector& From, const FVector& To, double& Fraction, int32& Box) const
{
	++Traces;
	++Line;
	const Vec3 a = Peak::ToCore(From), b = Peak::ToCore(To), d = b - a;
	int at[3] = {static_cast<int>(std::floor(a.x / Cell)), static_cast<int>(std::floor(a.y / Cell)), static_cast<int>(std::floor(a.z / Cell))};
	const double start[3] = {a.x, a.y, a.z}, way[3] = {d.x, d.y, d.z};
	double next[3], each[3];
	int step[3];
	for (int n = 0; n < 3; ++n)
	{
		step[n] = way[n] > 0.0 ? 1 : -1;
		each[n] = std::fabs(way[n]) > 1e-9 ? Cell / std::fabs(way[n]) : 1e30;
		next[n] = std::fabs(way[n]) > 1e-9 ? ((at[n] + (way[n] > 0.0 ? 1 : 0)) * Cell - start[n]) / way[n] : 1e30;
	}
	Fraction = 2.0;
	Box = INDEX_NONE;
	for (double reached = 0.0; reached <= 1.0 && reached <= Fraction;)
	{
		const auto cell = Cells.find({at[0], at[1], at[2]});
		if (cell != Cells.end())
		{
			for (const int32 i : cell->second)
			{
				if (Asked[static_cast<size_t>(i)] == Line) { continue; }
				Asked[static_cast<size_t>(i)] = Line;
				const double t = Enters(City.Blocks[static_cast<size_t>(i)], a, b);
				if (t < Fraction) { Fraction = t; Box = i; }
			}
		}
		const int n = next[0] < next[1] ? (next[0] < next[2] ? 0 : 2) : (next[1] < next[2] ? 1 : 2);
		reached = next[n];
		next[n] += each[n];
		at[n] += step[n];
	}
	return Fraction <= 1.0;
}

bool APeakCity::Inspect(const FHitResult& Hit, const FVector& Direction, Surface& OutSurface, double& OutThicknessCm) const
{
	const Block& b = City.Blocks[static_cast<size_t>(Hit.Item)];
	OutSurface = b.Material;
	double through = 0.0;
	Enters(b, Peak::ToCore(Hit.ImpactPoint - Direction * 0.1), Peak::ToCore(Hit.ImpactPoint + Direction * 0.9), &through);
	OutThicknessCm = through;
	return true;
}

bool UWorld::LineTraceSingleByChannel(FHitResult& Hit, const FVector& From, const FVector& To, ECollisionChannel, const FCollisionQueryParams&) const
{
	double Fraction = 0.0;
	if (!APeakGameMode::Only->City()->FirstHit(From, To, Fraction, Hit.Item))
	{
		return false;
	}
	Hit.ImpactPoint = From + (To - From) * Fraction;
	Hit.Distance = FVector::Dist(From, To) * Fraction;
	return true;
}

FRotator APeakCharacter::ViewRotation() const
{
	const FRotator R = Controller ? Controller->GetControlRotation() : Rotation;
	return FRotator(FMath::Clamp(FRotator::NormalizeAxis(R.Pitch) + Recoil.Y + Sway.Y + Reaction.PitchDeg(), -89.0, 89.0), R.Yaw + Recoil.X + Sway.X + Reaction.YawDeg(), 0.0);
}

FVector APeakCharacter::MuzzleLocation() const
{
	const Vec3 Hold = Vec3{18.0, 13.0 * (1.0 - Ads) * Swap.Side(), -Lerp(17.0, Gun.Spec().SightHeightCm, Ads)};
	const double a = Pose.Lean.AngleDeg * DegToRad; // the gun cants with the head
	const FVector Raised = EyeLocation() + ViewRotation().RotateVector(FVector(Hold.x + Gun.Spec().MuzzleForwardCm, Hold.y * std::cos(a) + Hold.z * -std::sin(a), Hold.z * std::cos(a) - Hold.y * std::sin(a)));
	Vec3 Low = RunCarry::Across(Gun.Current()).Point({Gun.Spec().MuzzleForwardCm, 0, 0});
	Low.y *= Swap.Side();
	return Raised + (BodyFrame().TransformPosition(Peak::ToUnreal(Low)) - Raised) * Across.Share();
}

void APeakCharacter::TakeBullet(const TissueTrack& Track, APeakCharacter* Shooter)
{
	LastAttacker = Shooter;
	if (bUnhurt) { return; }
	Vitals.ApplyGunshot(Track);
	const auto Roll = [] { return FMath::Unit(); };
	double Flesh = 0.0;
	for (const double Damage : Track.ZoneDamage) { Flesh += Damage; }
	if (!Vitals.Alive()) { Reaction.Stop(); }
	else if (Vitals.Dying()) { Reaction.Die(Roll); }
	else { Reaction.Shock(Flesh, !IsPlayerControlled(), Roll); }
}

static void Shoot(APeakCharacter& Shooter)
{
	const WeaponSpec& Spec = Shooter.Weapon().Spec();
	const FVector Eye = Shooter.EyeLocation();
	const FRotator View = Shooter.ViewRotation();
	const FVector Zero = Eye + View.Vector() * (Spec.ZeroRangeM * 100.0);
	const APeakCity& City = *APeakGameMode::Only->City();
	double At = 0.0;
	int32 Box = 0;
	FVector Muzzle = Shooter.MuzzleLocation();
	FVector Bore = (Zero - Muzzle).GetSafeNormal();
	if (City.FirstHit(Eye, Muzzle, At, Box)) { Bore = (Muzzle - Eye).GetSafeNormal(); Muzzle = Eye; }
	++Shooter.Shots;
	bool bHit = false, bMate = false; // whoever cramps on the trigger does not mean it
	for (int32 Pellet = 0; Pellet < Spec.Round.Projectiles; ++Pellet)
	{
		const double Spread = Spec.DispersionMoa / 60.0 * 0.5 * DegToRad;
		const FVector Way = (Bore + FVector(FMath::FRandRange(-Spread, Spread), FMath::FRandRange(-Spread, Spread), FMath::FRandRange(-Spread, Spread))).GetSafeNormal();
		FVector From = Muzzle;
		double Left = 12000.0, Speed = Spec.Round.MuzzleVelocity;
		APeakCharacter* Last = nullptr;
		for (int32 Pass = 0; Pass < 8 && Left > 1.0 && Speed > 60.0; ++Pass)
		{
			const FVector To = From + Way * Left;
			const bool bWall = City.FirstHit(From, To, At, Box);
			const double Clear = bWall ? At * Left : Left;
			APeakCharacter* Victim = nullptr;
			TissueTrack Best;
			for (const TObjectPtr<APeakCharacter>& Body : APeakGameMode::Only->Characters())
			{
				if (Body.Get() == &Shooter || Body.Get() == Last) { continue; }
				const TissueTrack Track = TraceBody(Body->BodyPosture(), Peak::ToCore(Body->BodyFrame().InverseTransformPosition(From)),
					Peak::ToCore(Body->BodyFrame().InverseTransformVectorNoScale(Way)), Clear, Spec.Round, Speed);
				if (Track.Hit && (!Victim || Track.EntryDistance < Best.EntryDistance)) { Victim = Body.Get(); Best = Track; }
			}
			const double Until = Victim ? Best.EntryDistance : Clear;
			Fight::OnBulletFlies(Shooter, From, From + Way * Until);
			if (Victim)
			{
				if (Victim->Body().Alive()) { (Victim->Team == Shooter.Team ? bMate : bHit) |= Shooter.Intent.bTrigger || Victim->Team != Shooter.Team; }
				Victim->TakeBullet(Best, &Shooter);
				From = From + Way * (Best.ExitDistance + 0.2);
				Left -= Best.ExitDistance;
				Speed = Best.ExitSpeed;
				Last = Victim;
				continue;
			}
			if (!bWall) { break; }
			FHitResult Hit;
			Hit.Item = Box;
			Hit.ImpactPoint = From + Way * Clear;
			Surface Material{};
			double Thick = 0.0;
			City.Inspect(Hit, Way, Material, Thick);
			Speed = Material == Surface::Glass ? Speed : SpeedAfterPenetration(Spec.Round, Speed, Material, Thick / 100.0);
			From = Hit.ImpactPoint + Way * (Thick + 0.2);
			Left -= Clear + Thick;
			Last = nullptr;
		}
	}
	Shooter.Hits += bHit;
	Shooter.MatesHit += bMate;
	const Function Can = Shooter.Body().GetFunction();
	const double Up = Spec.MuzzleRiseDeg() / std::pow(std::max(Can.Handling, 0.15), 0.7) * FMath::FRandRange(0.88, 1.12), Side = Up * FMath::FRandRange(-0.32, 0.38);
	Shooter.Recoil.X += Side * 0.6;
	Shooter.Recoil.Y += Up * 0.6;
	FRotator Turned = Shooter.GetController()->GetControlRotation();
	Turned.Pitch += Up * 0.4;
	Turned.Yaw += Side * 0.4;
	Shooter.GetController()->SetControlRotation(Turned);
}

bool APeakCharacter::Climb(const LowWall& Wall)
{
	if (IsClimbing() || Reaction.Shocked() || Vitals.Treating() || Gun.Reloading() || Swap.Changing())
	{
		return false;
	}
	ClimbWay = Peak::ToUnreal(Wall.Way);
	ClimbLeft = FVector::DotProduct(Peak::ToUnreal(Wall.Middle) - Feet, ClimbWay) + 112.0;
	++Climbed;
	return true;
}

void APeakCharacter::Step(double Dt)
{
	Vitals.Update(Dt, FMath::Clamp((Velocity.Size2D() - 150.0) / 470.0, 0.0, 1.0));
	Reaction.Update(Dt);
	Function Can = Vitals.GetFunction();
	if (!Can.Conscious)
	{
		Intent = FPeakIntent();
	}
	if (Reaction.Shocked())
	{
		Can.CanSprint = false;
		Can.MoveSpeed *= 0.5;
		Can.Handling *= 0.4;
		Intent.bAim = false;
	}
	Pose.Lean.Posture.Crouch = MoveTowards(Pose.Lean.Posture.Crouch, Intent.bCrouch ? 1.0 : 0.0, Dt / 0.25);
	Pose.Lean.Posture.Down = MoveTowards(Pose.Lean.Posture.Down, Can.CanStand ? 0.0 : 1.0, Dt / 0.6);
	Pose.FallDeg = MoveTowards(Pose.FallDeg, Can.Conscious ? 0.0 : 90.0, 120.0 * Dt);
	Pose.Lean.AngleDeg = MoveTowards(Pose.Lean.AngleDeg, Clamp(Intent.LeanTargetDeg, -LeanPose::FullLeanDeg * Can.LeanLimit, LeanPose::FullLeanDeg * Can.LeanLimit), 420.0 * Can.LeanSpeed * Dt);

	// Legs, as UPeakMovement moves them.
	const bool bLow = Intent.bCrouch || !Can.CanStand;
	const double Most = (bLow ? GuardLegs::Crouch : Intent.bSprint && Can.CanSprint && Intent.Move.X > 0.5 && !Intent.bAim ? GuardLegs::Run : GuardLegs::Walk * (Intent.Move.X < -0.1 ? 0.75 : 1.0)) * Can.MoveSpeed * Lerp(1.0, 0.6, Ads);
	const FVector Wish = FRotator(0.0, Rotation.Yaw, 0.0).RotateVector(FVector(Intent.Move.X, Intent.Move.Y, 0.0)).GetClampedToMaxSize(1.0) * Most;
	Legs.Guard = !IsPlayerControlled();
	const Vec3 Next = Can.Conscious ? Legs.Update({Velocity.X, Velocity.Y, 0.0}, {Wish.X, Wish.Y, 0.0}, Gun.Spec().LoadedMassKg, Dt) : Vec3{};
	Velocity = FVector(Next.x, Next.y, 0.0);
	const BlockIndex& Ground = APeakGameMode::Only->City()->Ground;
	if (ClimbLeft > 0.0)
	{
		// As fast as in the take, and nothing stops him.
		const double Goes = std::min(265.0 * Dt, ClimbLeft);
		ClimbLeft = Can.Conscious ? ClimbLeft - Goes : 0.0;
		double Floor = Feet.Z;
		const FVector To = Feet + ClimbWay * Goes;
		Ground.FindGround(To.X, To.Y, To.Z - 30.0, To.Z + 30.0, Floor);
		Feet = FVector(To.X, To.Y, Floor);
		Velocity = ClimbWay * 265.0;
		Blocked = 0.0;
		Place(Feet);
		return;
	}
	const FVector Before = Feet;
	const auto Go = [&](const FVector& Move)
	{
		const FVector To = Feet + Move;
		double Floor = 0.0;
		if (Move.Size() < 1e-6 || !Ground.FindGround(To.X, To.Y, To.Z - 60.0, To.Z + 46.0, Floor) || !Ground.CanStand({To.X, To.Y, Floor}))
		{
			return false;
		}
		// CanStand looks along two axes only. A body is round, and must not slip in between a post and a wall.
		for (const double DiagonalX : {-20.0, 20.0})
		{
			for (const double DiagonalY : {-20.0, 20.0})
			{
				if (!Ground.CanStand({To.X + DiagonalX, To.Y + DiagonalY, Floor}, 0.0)) { return false; }
			}
		}
		for (const TObjectPtr<APeakCharacter>& Other : APeakGameMode::Only->Characters())
		{
			const FVector Gap = Other->Feet - To;
			if (Other.Get() != this && Other->IsActive() && FMath::Abs(Gap.Z) < 150.0 && Gap.Size2D() < 60.0 && Gap.Size2D() < (Other->Feet - Feet).Size2D()) { return false; }
		}
		Feet = FVector(To.X, To.Y, Floor);
		return true;
	};
	if (Velocity.Size() > 0.0 && !Go(Velocity * Dt))
	{
		if (!Go(FVector(Velocity.X * Dt, 0, 0))) { Go(FVector(0, Velocity.Y * Dt, 0)); }
	}
	const bool bStuck = Wish.Size() > 60.0 && (Feet - Before).Size2D() < 0.2 * Wish.Size() * Dt;
	Blocked = bStuck ? Blocked + Dt : 0.0;
	if (Blocked > LongestBlocked) { LongestBlocked = Blocked; StuckPlace = Feet; StuckAtTime = GWorld->Time; }
	Walked += (Feet - Before).Size2D();
	Velocity = (Feet - Before) * (1.0 / Dt); // what stopped him took his speed, as in the engine
	Velocity.Z = 0.0;
	Place(Feet);

	// Hands.
	const bool bBusy = Vitals.Treating() || Gun.Reloading();
	Ads = MoveTowards(Ads, Intent.bAim && !bBusy ? 1.0 : 0.0, Dt * std::max(Can.Handling, 0.2) / Gun.Spec().AdsSeconds);
	HandInput Holds;
	Holds.Gun = Gun.Current();
	Holds.Handling = Can.Handling;
	Holds.Asked = Intent.HandSide != 0 ? Intent.HandSide : 1;
	Holds.Free = Can.Conscious && !Reaction.Shocked() && !bBusy && Across.AtShoulder();
	Swap.Update(Holds, Dt);
	if (!IsPlayerControlled())
	{
		// As in APeakCharacter::UpdateGait. How hard he brakes comes from the gait there.
		const double Pace = Velocity.Size2D();
		Brakes += (Clamp((LastPace - Pace) / Dt / 560.0, 0.0, 1.0) - Brakes) * (1.0 - std::exp(-12.0 * Dt));
		LastPace = Pace;
		const bool bUsed = Intent.bAim || Intent.bTrigger || bLow || bBusy || Swap.Changing() || !Can.Conscious;
		Across.Update(CarriesAcross(bUsed ? GunWish::Used : Intent.bGunUp ? GunWish::Ready : GunWish::Rests, Pace, Brakes, Across.Share() > 0.5), 0.0, Pace, Dt, Intent.bAlert);
	}
	SwayTime += Dt;
	Sway = FVector2D(Can.SwayDeg * std::sin(SwayTime * 1.3), 0.7 * Can.SwayDeg * std::sin(SwayTime * 1.9 + 1.0));
	Recoil.X *= std::exp(-Dt / 0.12);
	Recoil.Y *= std::exp(-Dt / 0.12);
	const bool bTrigger = (Intent.bTrigger && Can.Conscious && Swap.CanFire() && Across.AtShoulder()) || (Reaction.FingerClamped() && (Can.Conscious || Vitals.Dying()));
	if (bTrigger && Vitals.Treating()) { Vitals.CancelTreatment(); }
	const int Fired = Gun.Update(Dt, bTrigger, Can.Handling);
	for (int i = 0; i < Fired; ++i) { Shoot(*this); }
	if (bTrigger && Gun.Ammo() == 0 && !Gun.Reloading()) { Gun.StartReload(); }
}
