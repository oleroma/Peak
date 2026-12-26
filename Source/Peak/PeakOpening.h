#pragma once

#include "CoreMinimal.h"
#include "Core/Patrol.h"
#include "GameFramework/Actor.h"
#include "PeakOpening.generated.h"

class APeakCharacter;
class APeakGameMode;
class APeakStory;
class USpotLightComponent;

/**
 * The first minutes on the top floor. They teach leaning, hiding and shooting without saying so:
 * a guard to watch and to pass, a gun beside a body, the guard again in a doorway, and then everybody who heard the shot.
 */
UCLASS()
class PEAK_API APeakOpening : public AActor
{
	GENERATED_BODY()

public:
	APeakOpening();

	void Begin(APeakGameMode& Mode, APeakStory& Teller);
	/** Called by the story every frame from waking up on. A new player means that the last one died. */
	void Advance(APeakCharacter& Player, double DeltaSeconds);
	/** The player has the gun. */
	void Armed(APeakCharacter& Player);

	/** The crew searches the towers from here on. */
	bool IsOver() const { return Stage == EStage::Over; }
	/** After a breather. */
	bool IsQuietOver() const { return IsOver() && Clock > 15.0; }
	/** He is after an unarmed player: time to run. */
	bool IsChase() const { return Stage == EStage::Chase; }

private:
	enum class EStage : uint8
	{
		Sneak,   // the guard does not know about the player
		Chase,   // he does, and the player has no gun
		Waiting, // he has gone round and stands behind the far door
		Duel,
		Alarm,   // the shot was heard
		Over
	};
	enum class EHint : uint8 { None, Hide, Lean, Pass, Body };

	void SpawnGuard(const FVector& Feet, double Yaw);
	void Restart(APeakCharacter& Player);
	void Sneak(APeakCharacter& Player, double DeltaSeconds);
	void Wait(APeakCharacter& Player);
	void Alarm(APeakCharacter& Player, double Before);
	/** From now on the guard thinks for himself. */
	void Unleash(EStage Next, APeakCharacter& Player);
	bool GuardSees(const APeakCharacter& Player) const;
	/** Whoever killed the player must not wait where they start again. */
	void ClearCheckpoint(const APeakCharacter& Player);
	void SpawnSquad(const APeakCharacter& Player);
	void Remove(TObjectPtr<APeakCharacter>& Person);
	void AimLamp();
	void Hint(EHint Next);
	double SeenBy(const APeakCharacter& Watcher, const APeakCharacter& Player) const;
	FVector Place(const PeakCore::Vec3& Spot) const;

	UPROPERTY() TObjectPtr<APeakGameMode> Game;
	UPROPERTY() TObjectPtr<APeakStory> Story;
	UPROPERTY() TObjectPtr<APeakCharacter> Guard;
	UPROPERTY() TObjectPtr<APeakCharacter> Dead;
	UPROPERTY() TArray<TObjectPtr<APeakCharacter>> Squad;
	int32 SquadLeft = 3;  // who has not been shot yet, in any life
	int32 SquadKills = 0; // lives that ended while they were coming
	UPROPERTY() TObjectPtr<USpotLightComponent> Lamp;

	TWeakObjectPtr<APeakCharacter> LastPlayer;
	PeakCore::SentryWatch Watch;
	EStage Stage = EStage::Sneak;
	EHint Shown = EHint::None;
	double Clock = 0.0;       // in this stage
	bool bDoubted = false;
	double StoodFor = 0.0;    // without taking a step, before he has seen anything
	bool bStepsOut = false;   // he is on his way into the doorway
	int32 PlayerRounds = 0;
	int32 GuardRounds = 0;
	double NextOrder = 0.0;
	double NextShout = 0.0;
	bool bClose = false;
};
