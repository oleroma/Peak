#pragma once

#include "CoreMinimal.h"
#include "Core/CityLayout.h"
#include "Core/Weapons.h"
#include "GameFramework/Controller.h"
#include "PeakBot.generated.h"

class APeakCharacter;
class APeakGameMode;

/** An opponent's mind. It has the player's controls and nothing else: Intent and the control rotation. */
UCLASS()
class PEAK_API APeakBot : public AController
{
	GENERATED_BODY()

public:
	APeakBot();
	virtual void Tick(float DeltaSeconds) override;

	/** True when nothing but window glass is in the way. */
	static bool ClearLine(const UWorld* World, const FVector& From, const FVector& To, const AActor* IgnoreA, const AActor* IgnoreB = nullptr);

protected:
	virtual void OnPossess(APawn* InPawn) override;

private:
	enum class EErrand : uint8 { Patrol, Search, Hide };

	// Senses
	void Sense(APeakCharacter& Me, const APeakGameMode& Mode);
	void Listen(const APeakCharacter& Me, APeakCharacter& Other);
	void Suspect(APeakCharacter& Other, double Doubt);
	void Forget();
	bool Reacted() const { return bVisible && Now >= SpottedAt + Reaction; }

	// Walking
	void SetCourse(const APeakCharacter& Me, const PeakCore::CityLayout& Layout, int32 Goal);
	bool Walk(const APeakCharacter& Me, double Pace);
	bool HasArrived() const { return Route.Num() > 0 && RouteIndex >= Route.Num(); }
	void ClearRoute();
	void Begin(EErrand NewErrand);
	bool IsFloorAhead(const APeakCharacter& Me, const FVector& Offset) const;
	void DoPatrol(const APeakCharacter& Me, const APeakGameMode& Mode);
	void DoSearch(const APeakCharacter& Me, const PeakCore::CityLayout& Layout);
	void DoFight(const APeakCharacter& Me, const PeakCore::CityLayout& Layout);
	bool FindHiding(const APeakCharacter& Me, const PeakCore::CityLayout& Layout);

	// Peeking
	/** Looks for a place up to Steps * 30 cm to the side where the enemy is hidden upright and visible leaning. */
	bool FindPeek(const APeakCharacter& Me, int32 Steps);
	/** The smallest lean to one side that shows the enemy's position, or 0. */
	double LeanNeeded(const APeakCharacter& Me, double Side, const FVector& Shift) const;
	void DoPeek(const APeakCharacter& Me);
	void EndPeek(double Pause);

	// Hands
	/** Bandages and reloads. True while the hands are busy with a wound. */
	bool CareForSelf(APeakCharacter& Me);
	void Aim(APeakCharacter& Me, double DeltaSeconds);
	bool PullTrigger(const APeakCharacter& Me, const APeakGameMode& Mode);
	bool IsMateInFront(const APeakCharacter& Me, const APeakGameMode& Mode) const;

	double Now = 0.0;
	double NextSense = 0.0;
	double Phase = 0.0; // makes every bot wander differently

	TWeakObjectPtr<APeakCharacter> Enemy;
	bool bVisible = false;
	bool bOnlyHead = false;
	bool bFreshTrail = false; // Known changed since the last route was made
	bool bSearched = false;   // Known was reached and nobody was there
	FVector Known = FVector::ZeroVector;     // where the enemy was, chest or head
	FVector KnownFeet = FVector::ZeroVector;
	double KnownTime = -1000.0;    // last news of any kind
	double LastSeenTime = -1000.0;
	double SpottedAt = 0.0;
	double Reaction = 0.5;
	double TrackTime = 0.0;
	struct FHeard
	{
		PeakCore::WeaponId Gun = PeakCore::WeaponId::Count;
		int32 Ammo = 0;
	};
	TMap<TWeakObjectPtr<APeakCharacter>, FHeard> Heard;

	EErrand Errand = EErrand::Patrol;
	TArray<FVector> Route;
	int32 RouteIndex = 0;
	int32 RouteGoal = INDEX_NONE;
	double NextPath = 0.0;
	double WaitUntil = 0.0;
	FVector StuckAt = FVector::ZeroVector;
	double StuckSince = 0.0;
	double LastWalk = 0.0;
	int32 StuckCount = 0;
	double SidestepUntil = 0.0;
	double SidestepSide = 1.0;
	double StrafeUntil = 0.0;
	double StrafeSide = 0.0;
	FVector MoveWish = FVector::ZeroVector; // world direction times pace

	double PeekSide = 0.0; // -1 left, 1 right, 0 not at a corner
	double PeekLean = 0.0;
	FVector PeekSpot = FVector::ZeroVector;
	bool bExposed = false;
	bool bSeenThisPeek = false;
	double PhaseUntil = 0.0;
	double HiddenSince = 0.0;
	double PeekGiveUp = 0.0;
	int32 PeekMisses = 0;
	double NextCover = 0.0;
	double NextHide = 0.0;
	double LeanWish = 0.0;

	double WoundUrgency = 0.0;
	int32 WoundCount = 0;
	double NextTreatment = 0.0;
	double CrouchUntil = 0.0;

	double AimOff = 180.0; // degrees left to turn
	double LookYaw = 0.0;
	bool bBursting = false;
	bool bBurstDone = false;
	bool bTriggerWasDown = false;
	double BurstEnd = 0.0;
	double NextBurst = 0.0;
	double NextPull = 0.0;
};
