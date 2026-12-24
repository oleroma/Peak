#pragma once

#include "CoreMinimal.h"
#include "Core/Weapons.h"
#include "GameFramework/Actor.h"
#include "PeakBallistics.generated.h"

class APeakCharacter;
struct FHitResult;

/** Flies every bullet in the world: drag, drop, penetration, ricochet, bodies. */
UCLASS()
class PEAK_API APeakBallistics : public AActor
{
	GENERATED_BODY()

public:
	APeakBallistics();
	virtual void Tick(float DeltaSeconds) override;

	/** Launches one projectile. Position in centimetres, direction normalised, speed in m/s. */
	void Launch(APeakCharacter* Shooter, PeakCore::WeaponId Weapon, const FVector& Muzzle, const FVector& Direction, double SpeedMps);

private:
	struct FBullet
	{
		TWeakObjectPtr<APeakCharacter> Shooter;
		PeakCore::WeaponId Weapon = PeakCore::WeaponId::M4A1;
		FVector Position = FVector::ZeroVector; // cm
		FVector Velocity = FVector::ZeroVector; // m/s
		FVector Muzzle = FVector::ZeroVector;   // cm
		TWeakObjectPtr<APeakCharacter> LastBody; // already passed through, not to be hit again on the same line
		double Age = 0.0;
		bool bTracer = false;
		bool bDone = false;
	};

	/** Moves a bullet by one short step and resolves everything it meets on the way. */
	void Step(FBullet& Bullet, double DeltaSeconds);

	/** Glass, ricochet, penetration or the end of the bullet. Speed is the one it arrives with. */
	void StrikeCity(FBullet& Bullet, const FHitResult& Hit, const FVector& Direction, double SpeedMps);

	TArray<FBullet> Bullets;
	int32 LaunchCount = 0;
};
