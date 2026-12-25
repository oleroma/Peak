#include "PeakBallistics.h"

#include "Core/Gear.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "PeakBot.h"
#include "PeakCharacter.h"
#include "PeakCity.h"
#include "PeakEffects.h"
#include "PeakGameMode.h"
#include "PeakSound.h"
#include "PeakTypes.h"

namespace PeakBulletLimits
{
constexpr double StepSeconds = 0.005;
constexpr double LifeSeconds = 3.0;
constexpr double SlowestMps = 50.0;
constexpr double LowestZ = -500.0;
constexpr int32 HitsPerStep = 12;
constexpr double BodyReach = 250.0;  // no part of a body, standing or fallen, is farther than this from its actor
constexpr double Clearance = 0.2;    // cm beyond a face, so the next trace does not meet it again
constexpr int32 TracerEvery = 5;
constexpr double TracerLength = 150.0;
constexpr double TracerThickness = 1.0;
constexpr double TracerFromMuzzle = 300.0;
}

APeakBallistics::APeakBallistics()
{
	PrimaryActorTick.bCanEverTick = true;
	// After the characters, so a bullet flies in the frame it was fired and meets bodies where they are drawn.
	PrimaryActorTick.TickGroup = TG_PostPhysics;
}

void APeakBallistics::Launch(APeakCharacter* Shooter, PeakCore::WeaponId Weapon, const FVector& Muzzle, const FVector& Direction, double SpeedMps)
{
	FBullet Bullet;
	Bullet.Shooter = Shooter;
	Bullet.Weapon = Weapon;
	Bullet.Position = Muzzle;
	Bullet.Muzzle = Muzzle;
	Bullet.Velocity = Direction.GetSafeNormal() * SpeedMps;
	LaunchCount = (LaunchCount + 1) % PeakBulletLimits::TracerEvery;
	Bullet.bTracer = LaunchCount == 0;
	Bullets.Add(Bullet);
}

void APeakBallistics::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Bullets fly in a list of their own, so anything a hit sets off may launch new ones safely.
	TArray<FBullet> Flying = MoveTemp(Bullets);
	Bullets.Reset();
	const int32 Steps = FMath::Max(1, FMath::CeilToInt32(DeltaSeconds / PeakBulletLimits::StepSeconds));
	const double StepTime = DeltaSeconds / Steps;
	TArray<FTransform> Tracers;
	for (FBullet& Bullet : Flying)
	{
		for (int32 Index = 0; Index < Steps && !Bullet.bDone; ++Index)
		{
			Step(Bullet, StepTime);
		}
		if (Bullet.bDone)
		{
			continue;
		}
		if (Bullet.bTracer)
		{
			// The streak trails the bullet. All of it stays clear of the muzzle, or it would flash across the sights.
			const FVector Along = Bullet.Velocity.GetSafeNormal();
			const FVector Centre = Bullet.Position - Along * (PeakBulletLimits::TracerLength * 0.5);
			const FVector Tail = Bullet.Position - Along * PeakBulletLimits::TracerLength;
			if (FMath::PointDistToSegment(Bullet.Muzzle, Tail, Bullet.Position) >= PeakBulletLimits::TracerFromMuzzle)
			{
				const double Width = PeakBulletLimits::TracerThickness / 100.0;
				Tracers.Add(FTransform(FRotationMatrix::MakeFromZ(Along).ToQuat(), Centre, FVector(Width, Width, PeakBulletLimits::TracerLength / 100.0)));
			}
		}
		Bullets.Add(Bullet);
	}

	const APeakGameMode* Mode = APeakGameMode::Get(this);
	if (Mode && Mode->Effects())
	{
		Mode->Effects()->SetTracers(Tracers); // also when empty, to clear the last one
	}
}

void APeakBallistics::Step(FBullet& Bullet, double DeltaSeconds)
{
	const PeakCore::Cartridge& Round = PeakCore::GetWeapon(Bullet.Weapon).Round;
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	Bullet.Age += DeltaSeconds;

	double TimeLeft = DeltaSeconds;
	for (int32 Count = 0; Count < PeakBulletLimits::HitsPerStep && !Bullet.bDone; ++Count)
	{
		PeakCore::BulletState State{Peak::ToCore(Bullet.Position / 100.0), Peak::ToCore(Bullet.Velocity)};
		PeakCore::StepBullet(Round, State, TimeLeft);
		const FVector Start = Bullet.Position;
		const FVector End = Peak::ToUnreal(State.Position) * 100.0;
		const FVector EndVelocity = Peak::ToUnreal(State.Velocity);
		const double Length = FVector::Dist(Start, End);
		if (Length < 1.0e-3)
		{
			Bullet.Velocity = EndVelocity;
			break;
		}
		const FVector Direction = (End - Start) / Length;

		// The trace looks past the end of the step, because a body entered in this step is followed right through
		// and must not be followed through a wall.
		FHitResult Wall;
		const bool bWall = GetWorld()->LineTraceSingleByChannel(Wall, Start, End + Direction * PeakBulletLimits::BodyReach, ECC_Visibility);
		const double Clear = bWall ? static_cast<double>(Wall.Distance) : Length + PeakBulletLimits::BodyReach;
		double Nearest = FMath::Min(Clear, Length);

		APeakCharacter* Victim = nullptr;
		PeakCore::TissueTrack Track;
		if (Mode && Clear > 0.0)
		{
			for (const TObjectPtr<APeakCharacter>& Entry : Mode->Characters())
			{
				APeakCharacter* Candidate = Entry.Get();
				if (!IsValid(Candidate) || Candidate == Bullet.Shooter.Get() || Candidate == Bullet.LastBody.Get()
					|| FMath::PointDistToSegmentSquared(Candidate->GetActorLocation(), Start, End) > FMath::Square(PeakBulletLimits::BodyReach))
				{
					continue;
				}
				const double SpeedMps = Bullet.Velocity.Size();
				const PeakCore::TissueTrack Found = Candidate->Probe(Start, Direction, Clear, Round, SpeedMps);
				if (Found.Hit && Found.EntryDistance <= Nearest)
				{
					Nearest = Found.EntryDistance;
					Track = Found;
					Victim = Candidate;
				}
			}
		}

		if (Mode && Bullet.Shooter.IsValid())
		{
			APeakBot::BulletFlies(*Mode, *Bullet.Shooter, Start, Start + Direction * Nearest);
		}
		if (!Victim && (!bWall || Clear > Length))
		{
			if (Mode && Mode->Sound() && !(Bullet.Shooter.IsValid() && Bullet.Shooter->IsPlayerControlled()))
			{
				Mode->Sound()->BulletPass(Start, End, EndVelocity.Size());
			}
			Bullet.Position = End;
			Bullet.Velocity = EndVelocity;
			break;
		}

		const double Fraction = FMath::Clamp(Nearest / Length, 0.0, 1.0);
		TimeLeft *= 1.0 - Fraction;
		if (Victim)
		{
			// Remembered before the hit is applied, which may remove the character from play.
			Bullet.LastBody = Victim;
			Bullet.Position = Start + Direction * (Track.ExitDistance + PeakBulletLimits::Clearance);
			Bullet.Velocity = Direction * Track.ExitSpeed;
			Bullet.bDone = Track.ExitSpeed <= 0.0;
			if (Mode && Mode->Sound())
			{
				Mode->Sound()->ImpactBody(Start + Direction * Track.EntryDistance);
			}
			Victim->TakeBullet(Track, Direction, Bullet.Shooter.Get());
		}
		else
		{
			StrikeCity(Bullet, Wall, Direction, FMath::Lerp(Bullet.Velocity.Size(), EndVelocity.Size(), Fraction));
		}
	}

	if (Bullet.Age > PeakBulletLimits::LifeSeconds || Bullet.Velocity.Size() < PeakBulletLimits::SlowestMps
		|| Bullet.Position.Z < PeakBulletLimits::LowestZ)
	{
		Bullet.bDone = true;
	}
}

void APeakBallistics::StrikeCity(FBullet& Bullet, const FHitResult& Hit, const FVector& Direction, double SpeedMps)
{
	const PeakCore::Cartridge& Round = PeakCore::GetWeapon(Bullet.Weapon).Round;
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	APeakCity* City = Mode ? Mode->City() : nullptr;
	APeakEffects* Effects = Mode ? Mode->Effects() : nullptr;
	const FVector Normal = Hit.ImpactNormal;
	const auto Mark = [Effects, &Round](const FVector& At, const FVector& Facing, PeakCore::Surface Made, double Speed, bool bComesOut)
	{
		if (Effects)
		{
			Effects->BulletMark(At, Facing, Made, PeakCore::EnergyJ(Round, Speed), bComesOut);
			Effects->Dust(At, Facing);
		}
	};

	PeakCore::Surface Material = PeakCore::Surface::Concrete;
	double ThicknessCm = 0.0;
	if (!City || !City->Inspect(Hit, Direction, Material, ThicknessCm))
	{
		Mark(Hit.ImpactPoint, Normal, Material, SpeedMps, false);
		Bullet.Position = Hit.ImpactPoint;
		Bullet.bDone = true;
		return;
	}

	// Beyond an obstacle, or thrown back by it, the bullet is on a new line and may meet the same body again.
	Bullet.LastBody.Reset();
	const FVector Exit = Hit.ImpactPoint + Direction * ThicknessCm;

	if (Mode && Mode->Sound() && !Hit.bStartPenetrating)
	{
		Mode->Sound()->Impact(Hit.ImpactPoint, Material, SpeedMps);
	}

	if (Material == PeakCore::Surface::Glass)
	{
		if (Effects)
		{
			Effects->Dust(Hit.ImpactPoint, Normal);
		}
		City->Shatter(Hit);
		Bullet.Position = Exit + Direction * PeakBulletLimits::Clearance;
		Bullet.Velocity = FMath::VRandCone(Direction, 0.004f) * (SpeedMps * 0.97);
		return;
	}

	// Blocks touch and overlap, so a bullet leaving one may already be inside the next, where there is no face to mark.
	if (!Hit.bStartPenetrating)
	{
		Mark(Hit.ImpactPoint, Normal, Material, SpeedMps, false);
		if (PeakCore::Ricochets(Material, Peak::ToCore(Direction), Peak::ToCore(Normal)))
		{
			if (Mode && Mode->Sound())
			{
				Mode->Sound()->Ricochet(Hit.ImpactPoint);
			}
			FVector Away = FMath::VRandCone(Direction.MirrorByVector(Normal), 0.06f);
			// Scatter must not send it back into the surface.
			Away += Normal * FMath::Max(0.02 - FVector::DotProduct(Away, Normal), 0.0);
			Bullet.Position = Hit.ImpactPoint + Normal * PeakBulletLimits::Clearance;
			Bullet.Velocity = Away.GetSafeNormal() * (SpeedMps * FMath::FRandRange(0.5, 0.7));
			return;
		}
	}

	const double ExitSpeed = PeakCore::SpeedAfterPenetration(Round, SpeedMps, Material, ThicknessCm / 100.0);
	if (ExitSpeed <= 0.0)
	{
		Bullet.Position = Hit.ImpactPoint;
		Bullet.bDone = true;
		return;
	}

	// A look back from just outside finds the way the far face points, or that another block covers it.
	const FVector Beyond = Exit + Direction * PeakBulletLimits::Clearance;
	FHitResult Back;
	if (GetWorld()->LineTraceSingleByChannel(Back, Beyond, Exit - Direction * PeakBulletLimits::Clearance, ECC_Visibility) && !Back.bStartPenetrating)
	{
		Mark(Back.ImpactPoint, Back.ImpactNormal, Material, FMath::Max(ExitSpeed, 0.5 * SpeedMps), true);
	}
	// The more the material took out of the bullet, the more it turns it.
	const double Deflection = 0.005 + 0.08 * (1.0 - ExitSpeed / SpeedMps);
	Bullet.Position = Beyond;
	Bullet.Velocity = FMath::VRandCone(Direction, static_cast<float>(Deflection)) * ExitSpeed;
}
