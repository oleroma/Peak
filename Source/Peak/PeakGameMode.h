#pragma once

#include "CoreMinimal.h"
#include "Core/Encounters.h"
#include "Core/Weapons.h"
#include "GameFramework/GameModeBase.h"
#include "PeakGameMode.generated.h"

class APeakBallistics;
class APeakCharacter;
class APeakCity;
class APeakEffects;
class APeakPlayground;
class APeakSound;
class APeakStory;

/** Builds the world on any empty map, then keeps the player and the opponents in play. */
UCLASS()
class PEAK_API APeakGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	APeakGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void RestartPlayer(AController* NewPlayer) override;

	/** The running game mode, or null outside a Peak game. */
	static APeakGameMode* Get(const UObject* WorldContext);

	APeakCity* City() const { return CityActor; }
	APeakBallistics* Ballistics() const { return BallisticsActor; }
	APeakEffects* Effects() const { return EffectsActor; }
	APeakSound* Sound() const { return SoundActor; }
	/** Null when the game runs without the story. */
	APeakStory* Story() const { return StoryActor; }
	/** Null but for a game that was started with -PeakPlayground. */
	APeakPlayground* Playground() const { return PlaygroundActor; }

	/** Someone without a mind and without a weapon. */
	APeakCharacter* SpawnPerson(const FVector& Feet, double Yaw, int32 Team);
	void Dismiss(APeakCharacter* Character);
	/** One of the opponents, armed and searching. */
	APeakCharacter* SpawnCrew(const FVector& Feet, double Yaw, PeakCore::WeaponId Weapon);
	/** The same for somebody who waits at a place on the way. Null with peak.Bots 0. */
	APeakCharacter* SpawnPost(const PeakCore::CrewPost& Post);
	/** Where this person waits and walks, or null for those who wander. For the bot, whose body is made before the post is known: ask in Tick. */
	const PeakCore::CrewPost* PostOf(APeakCharacter* Body) const;
	/** Out of the player's sight, unless that does not matter, and at least this far away. */
	bool MayAppear(const FVector& Feet, double Distance, bool bInView = false) const;
	/** Takes all living opponents out of play. */
	void ClearCrew(bool bOnlyUnseen);

	/** Everyone in play, dead bodies included until they are cleared. */
	const TArray<TObjectPtr<APeakCharacter>>& Characters() const { return Everyone; }
	void Register(APeakCharacter* Character);
	void Unregister(APeakCharacter* Character);

	int32 Kills() const { return KillCount; }

private:
	void SpawnBot();
	APeakCharacter* FindPlayer() const;
	/** Someone the player has long passed, who can come back as someone ahead. */
	bool IsLeftBehind(const APeakCharacter& Bot) const;
	/** A place to stand on: feet position of a reachable point, at least MinDistance from Avoid. */
	FVector PickSpawn(const FVector& Avoid, double MinDistance, double MaxDistance) const;

	UPROPERTY() TObjectPtr<APeakCity> CityActor;
	UPROPERTY() TObjectPtr<APeakBallistics> BallisticsActor;
	UPROPERTY() TObjectPtr<APeakEffects> EffectsActor;
	UPROPERTY() TObjectPtr<APeakSound> SoundActor;
	UPROPERTY() TObjectPtr<APeakStory> StoryActor;
	UPROPERTY() TObjectPtr<APeakPlayground> PlaygroundActor;
	UPROPERTY() TArray<TObjectPtr<APeakCharacter>> Everyone;

	TMap<TWeakObjectPtr<APeakCharacter>, double> DeadSince;
	double NextLookBehind = 0.0; // when IsLeftBehind is asked again
	TMap<TWeakObjectPtr<APeakCharacter>, PeakCore::CrewPost> Posts;
	int32 KillCount = 0;
	double LogSeconds = 0.0; // since the last line about how the game runs
	int32 LogFrames = 0;
};
