// Watches what the enemies see of the player and where hits come from, for the screens that explain a hit and a death.
#pragma once

#include "CoreMinimal.h"
#include "Core/Anatomy.h"
#include "Core/Coach.h"
#include "Core/Weapons.h"

class APeakCharacter;
class APeakGameMode;

class FPeakWitness
{
public:
	/** Every frame with the player's present body. A new body starts a new life. */
	void Update(const APeakGameMode& Mode, const APeakCharacter& Player, double DeltaSeconds);

	/** The last hit of this life. */
	struct FHit
	{
		bool bShot = false;
		PeakCore::Zone Where = PeakCore::Zone::Thorax;
		PeakCore::WeaponId Gun = PeakCore::WeaponId::Glock17;
		double Metres = 0.0;
		double Side = 0.0;  // where it came from in the player's view: 1 right, -1 left
		double Ahead = 1.0; // 1 in front, -1 behind
		double SeenShare = 0.0;
		double SeenSeconds = 0.0;
	};
	const FHit& LastHit() const { return Hit; }
	double SinceHit() const { return HitAge; }
	/** Since the player went down, or 0 while up. */
	double DownFor() const { return Down; }

private:
	struct FWatcher
	{
		TWeakObjectPtr<const APeakCharacter> Person;
		PeakCore::EyesOn Eyes;
		double Waited = 0.0; // since somebody last looked it up for him
	};

	TWeakObjectPtr<const APeakCharacter> Life;
	TArray<FWatcher> Watchers;
	FHit Hit;
	double HitAge = 1.0e6;
	double Down = 0.0;
	int32 WoundsKnown = 0;
	int32 Turn = 0;
};
