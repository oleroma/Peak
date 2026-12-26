#pragma once

#include "CoreMinimal.h"
#include "Core/Playground.h"
#include "Core/Tactics.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "PeakPlayground.generated.h"

class APeakCharacter;
class UStaticMesh;

/** The mind of a man of the playground: he goes his round, or after the player, and never shoots. */
UCLASS()
class PEAK_API APeakRunner : public AController
{
	GENERATED_BODY()

public:
	APeakRunner();
	virtual void Tick(float DeltaSeconds) override;

	/** From the middle of the playground's floor. Without a round he follows the player. */
	void Begin(const FVector& InOrigin, const std::vector<PeakCore::PlayPoint>& Round);

private:
	FVector Origin = FVector::ZeroVector;
	PeakCore::PlayRunner Runner;
	PeakCore::PlayFollower Follower;
	PeakCore::HeadTurn Neck;
};

/** Core/Playground.h in the game, high above the city: started with -PeakPlayground. */
UCLASS()
class PEAK_API APeakPlayground : public AActor
{
	GENERATED_BODY()

public:
	APeakPlayground();

	void Build();
	virtual void Tick(float DeltaSeconds) override;

	/** Where the player stands at first, on the floor. He looks along x. */
	FVector Start() const;
	/** Goes on to the next way of moving the invaders. */
	static void NextMovement();
	/** Slow motion, slower still, and back to full speed. */
	static void NextSpeed();
	/** Which one is on, for the screen. */
	static FString Describe();
	const TArray<TObjectPtr<APeakCharacter>>& Invaders() const { return Men; }
	/** What moves this one right now, to be written over his head. */
	static FString DescribeMan(const APeakCharacter& Man);

private:
	void SendMan(int32 Index);

	UPROPERTY() TArray<TObjectPtr<APeakCharacter>> Men;
	TArray<double> GoneFor;
	static inline double Loads = 0.0; // so long the model has not been there, in seconds
	UPROPERTY() TObjectPtr<UStaticMesh> Cube;
};
