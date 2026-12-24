#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "PeakGameMode.generated.h"

class APeakBallistics;
class APeakCharacter;
class APeakCity;
class APeakEffects;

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

	/** Everyone in play, dead bodies included until they are cleared. */
	const TArray<TObjectPtr<APeakCharacter>>& Characters() const { return Everyone; }
	void Register(APeakCharacter* Character);
	void Unregister(APeakCharacter* Character);

	int32 Kills() const { return KillCount; }

private:
	void SpawnBot();
	/** A place to stand on: feet position of a reachable point, at least MinDistance from Avoid. */
	FVector PickSpawn(const FVector& Avoid, double MinDistance, double MaxDistance) const;

	UPROPERTY() TObjectPtr<APeakCity> CityActor;
	UPROPERTY() TObjectPtr<APeakBallistics> BallisticsActor;
	UPROPERTY() TObjectPtr<APeakEffects> EffectsActor;
	UPROPERTY() TArray<TObjectPtr<APeakCharacter>> Everyone;

	TMap<TWeakObjectPtr<APeakCharacter>, double> DeadSince;
	int32 KillCount = 0;
};
