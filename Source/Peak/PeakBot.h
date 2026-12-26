#pragma once

#include "CoreMinimal.h"
#include "Core/CityLayout.h"
#include "Core/CrewCalls.h"
#include "Core/CrewSense.h"
#include "Core/Encounters.h"
#include "Core/HandSwap.h"
#include "Core/Motion.h"
#include "Core/Tactics.h"
#include "Core/Teamwork.h"
#include "Core/Weapons.h"
#include "GameFramework/Controller.h"
#include "PeakBot.generated.h"

class APeakCharacter;
class APeakGameMode;

/**
 * The mind of one of the crew. It has the player's controls and nothing else: Intent and the control rotation.
 * How sharp its senses and its aim are is decided in Core/CrewSense.h.
 */
UCLASS()
class PEAK_API APeakBot : public AController
{
	GENERATED_BODY()

public:
	APeakBot();
	virtual void Tick(float DeltaSeconds) override;

	/** True when nothing but window glass is in the way. */
	static bool ClearLine(const UWorld* World, const FVector& From, const FVector& To, const AActor* IgnoreA, const AActor* IgnoreB = nullptr);

	/** PeakCore::FillLight for somebody with the chest here, this far from the viewer. */
	static double FillAt(const PeakCore::CityLayout& Layout, const FVector& Chest, double DistanceCm);

	/** How much of somebody's outline shows to me, arms and gun included. Fewer strips cost fewer traces. */
	static double VisibleShare(const APeakCharacter& Me, const APeakCharacter& Other, int32 Strips = NoticeStrips, double Phase = 0.5, FVector* OutMiddle = nullptr);
	static constexpr int32 NoticeStrips = 12;

	PeakCore::CrewMood GetMood() const { return Mood; }
	/** For looking into the head of one of them, see Core/Cheats.h. */
	struct FThoughts
	{
		PeakCore::CrewMood Mood = PeakCore::CrewMood::Searching;
		bool bVisible = false;
		double Awareness = 0.0, Share = 0.0, Danger = 0.0, DangerLimit = 1.0;
	};
	FThoughts GetThoughts() const { return {Mood, bVisible, Awareness, Share, Danger, DangerLimit}; }

	/** Every stretch of every bullet in flight, up to where it stops. The other side hears the crack and what it strikes. */
	static void BulletFlies(const APeakGameMode& Mode, APeakCharacter& Shooter, const FVector& From, const FVector& To);

	/** An order: this person is there, run. Has to be repeated, because people move. */
	void HuntDown(APeakCharacter& Target, bool bGunUp = true);

protected:
	virtual void OnPossess(APawn* InPawn) override;

private:
	enum class EErrand : uint8 { Patrol, Search, Hide, Flank, Check };

	/** Points on a body to look for and to aim at, the best target first. */
	enum class EPart : uint8 { Chest, Hip, Head, Knees, Hands, Count, Glimpse = Count }; // Glimpse: whatever else sticks out, a shoulder or an elbow

	// Senses
	static FVector PartLocation(const APeakCharacter& Body, EPart Part);
	void Sense(APeakCharacter& Me, const APeakGameMode& Mode);
	/** The enemy most easily noticed. Fills in how fast and which part shows. */
	APeakCharacter* Look(const APeakCharacter& Me, const APeakGameMode& Mode, double& OutRate, double& OutShare, EPart& OutPart, FVector& OutGlimpse) const;
	/** Where to aim for that part. */
	FVector MarkOn(const APeakCharacter& Body, EPart Part) const;
	void Listen(const APeakCharacter& Me, APeakCharacter& Other);
	/** News about where someone is now. Doubt is the error of the guess as a share of the distance. */
	void Suspect(APeakCharacter& Other, double Doubt);
	void Learn(APeakCharacter& Other, const FVector& Place, const FVector& Feet, double Doubt);
	void CallOthers(const APeakCharacter& Me, const APeakGameMode& Mode);
	void AnswerCall(APeakCharacter& Target, const FVector& Place, const FVector& Feet, const FVector& Caller);
	/** How well somebody stands out, from the light, their own shots and what is behind them. */
	double ClearnessOf(const APeakCharacter& Me, APeakCharacter& Other) const;
	/** 1 in front of a fire, less in front of the open night. Needs up to two lines of sight. */
	double FindBacklight(const APeakCharacter& Me, const APeakCharacter& Other) const;
	/** A mate on the floor, not found before. */
	void LookForFallen(const APeakCharacter& Me, const APeakGameMode& Mode);
	/** Word of something wrong: stops, looks there and stays on edge. */
	void Startle(const FVector& Place);
	/** A shot at me that went past. */
	void DuckFrom(APeakCharacter& Me, APeakCharacter& Shooter, double MissCm);
	/** Mates who fell where I could see or hear it. */
	void NoticeLosses(const APeakCharacter& Me, const APeakGameMode& Mode);
	/** Calls it out to the others, unless somebody has just shouted. The player hears it too. */
	void Say(const APeakCharacter& Me, PeakCore::CrewCall What);
	void UpdateMood();
	void Forget();
	bool Reacted() const { return bVisible && (bWaiting ? Danger >= DangerLimit : Now >= SpottedAt + Reaction); }

	// Walking
	void SetCourse(const APeakCharacter& Me, const PeakCore::CityLayout& Layout, int32 Goal);
	bool Walk(const APeakCharacter& Me, double Pace);
	/** What is left of the route, in cm. */
	double RouteLeft(const APeakCharacter& Me) const;
	bool IsRunning(const APeakCharacter& Me) const;
	bool HasFarToGo() const;
	double PaceAhead(const FVector& Feet) const;
	/** The node to go to for a look at a place. The nearest one may be behind a wall. */
	int32 NodeFacing(const PeakCore::CityLayout& Layout, const FVector& Feet) const;
	/** Long searches are spread out: only one of the crew does one in a frame. */
	bool TakesTurn();
	/** Eyes on the place where the enemy should be, not on the way. */
	bool WatchesPlace(const APeakCharacter& Me) const;
	/** From standing, nobody walks off before he has turned that way. */
	bool LooksFirst(const FVector& Way);
	bool WaitsBehind(const APeakCharacter& Me, const FVector& Way);
	/** The next steps would lead into a mate's line of fire. */
	bool WaitsForFire(const APeakCharacter& Me, const FVector& Way);
	/** Steps out of a narrow place when a mate stands close by: one burst must not get them all. */
	bool LeavesDoorway(const APeakCharacter& Me);
	/** Is there space for a whole body one step that way? */
	bool HasRoom(const APeakCharacter& Me, const APeakGameMode& Mode, const FVector& Way) const;
	/** Nobody walks on the spot: against a wall or a mate he steps round it at once. */
	void GetUnstuck(const APeakCharacter& Me, double DeltaSeconds);
	bool HasArrived() const { return Route.Num() > 0 && RouteIndex >= Route.Num(); }
	void ClearRoute();
	void Begin(EErrand NewErrand);
	/** The wall over which he comes to that place of his route, or none. */
	int32 ClimbTo(int32 Index) const;
	bool IsShut(int32 Wall) const;
	void ShutWall(int32 Wall);
	bool GoOver(const APeakCharacter& Me, int32 Index);
	bool IsFloorAhead(const APeakCharacter& Me, const FVector& Offset) const;
	/** Goes through the rooms floor by floor, or keeps up with a partner. */
	void DoRounds(const APeakCharacter& Me, const APeakGameMode& Mode);
	/** Up and down between the two ends of his walk. */
	void KeepPost(const APeakCharacter& Me, const PeakCore::CityLayout& Layout);
	void DoCheck(const APeakCharacter& Me, const PeakCore::CityLayout& Layout);
	void ConsiderFlank(const APeakCharacter& Me, const APeakGameMode& Mode);
	bool StartFlank(const APeakCharacter& Me, const APeakGameMode& Mode);
	bool HasPlannedFlank() const;
	PeakCore::FlankFacts FlankChance(const APeakCharacter& Me, const APeakGameMode& Mode) const;
	void DoFlank(const APeakCharacter& Me);
	/** The enemy keeps coming out at one place: fire at that edge, another angle, or straight up to it. */
	void AnswerLooks(const APeakCharacter& Me, const APeakGameMode& Mode);
	bool IsPushing() const { return Now < PushUntil; }
	/** Straight up to the place, gun raised, after a word to the others. */
	void StartPush(const APeakCharacter& Me);
	/** The enemy's magazine is out: a moment to come out, or to run at him. */
	void UseHisReload(const APeakCharacter& Me, const APeakGameMode& Mode);
	/** Somebody who can see the edge keeps the enemy's head down while I reload. */
	void AskForCover(const APeakCharacter& Me, const APeakGameMode& Mode);
	/** How long to stay with the gun on the place where he went out of sight. */
	void PlanHold(const APeakCharacter& Me, const APeakGameMode& Mode);
	/** Mates who are after the same enemy. */
	TArray<APeakBot*> Partners(const APeakCharacter& Me, const APeakGameMode& Mode) const;
	/** The next place to look for him, one that no mate has seen or is on the way to. */
	int32 PickSearch(const APeakCharacter& Me, const APeakGameMode& Mode);
	/** A mate runs, reloads or bandages: somebody has to keep the enemy busy. */
	bool NeedsCover(const APeakCharacter& Me, const APeakGameMode& Mode) const;
	bool HasRoundsToSpare(const APeakCharacter& Me) const;
	/** Round the side or straight at the enemy, while the others keep his head down. */
	bool MateMoves(const APeakCharacter& Me, const APeakGameMode& Mode) const;
	/** Where the shots go that only keep a head down, or wait for it at the edge. */
	bool FiresAtEdge() const { return Now >= EdgeFrom && Now < EdgeUntil; }
	FVector SuppressMark() const { return FiresAtEdge() ? Edge : FVector(Known.X, Known.Y, KnownFeet.Z + PeakCore::SuppressHeight); }
	const APeakCharacter* FindLeader(const APeakCharacter& Me, const APeakGameMode& Mode) const;
	int32 PickRoom(const APeakCharacter& Me, const APeakGameMode& Mode);
	void DoSearch(const APeakCharacter& Me, const PeakCore::CityLayout& Layout);
	/** The enemy has just slipped out of sight: stay put and cover the place. */
	void DoHold(const APeakCharacter& Me);
	void DoFight(const APeakCharacter& Me, const PeakCore::CityLayout& Layout);
	bool FindHiding(const APeakCharacter& Me, const PeakCore::CityLayout& Layout);

	// Peeking
	/** Looks for a place up to Steps * 30 cm to the side where the enemy is hidden upright and visible leaning. */
	bool FindPeek(const APeakCharacter& Me, int32 Steps);
	/** The smallest lean to one side that shows the enemy's position, or 0. */
	double LeanNeeded(const APeakCharacter& Me, double Side, const FVector& Shift) const;
	void DoPeek(const APeakCharacter& Me);
	void EndPeek(double Pause);
	/** Behind the corner the muzzle is down until just before the next look: held up, it would show. */
	bool HidesGun(const APeakCharacter& Me) const;

	// Hands
	/** Bandages and reloads. True while the hands are busy with a wound. */
	bool CareForSelf(APeakCharacter& Me);
	void Aim(APeakCharacter& Me, double DeltaSeconds);
	bool PullTrigger(const APeakCharacter& Me, const APeakGameMode& Mode);
	const APeakCharacter* MateInLine(const APeakCharacter& Me, const APeakGameMode& Mode) const;
	/** False with enough of them shooting already. */
	bool MayShoot(const APeakCharacter& Me, const APeakGameMode& Mode) const;

	double Now = 0.0;
	double NextSense = 0.0;
	double Phase = 0.0; // makes every bot wander differently

	TWeakObjectPtr<APeakCharacter> Enemy;
	PeakCore::CrewMood Mood = PeakCore::CrewMood::Searching;
	double MoodSince = 0.0;
	double StareUntil = 0.0;  // stops and listens before going to look
	bool bClue = false;       // news for the next UpdateMood
	bool bThreat = false;
	double LastSense = 0.0;
	TWeakObjectPtr<APeakCharacter> Watched;
	double Awareness = 0.0;   // 0 to 1, of Watched
	double InViewTime = -1000.0; // when any part of Watched was last in view, recognised or not
	double NextSteps = 0.0;
	double NextCall = 0.0;
	double LastHit = -1000.0;
	PeakCore::Nerve Nerves;
	double LastCrack = -1000.0;
	struct FLookedAt
	{
		FVector Place = FVector::ZeroVector;
		double Time = 0.0;
	};
	TArray<FLookedAt> LookedPlaces; // on this hunt, the newest last
	double HoldUntil = 0.0;
	bool bCoversMate = false;       // see NeedsCover
	double ExposedAt = 0.0;
	double NextCovering = 0.0;
	double ReloadFrom = -1.0;       // when he understands that the enemy reloads, negative when there is nothing to it
	double HideUntil = 0.0;   // the longest that he stays where he took cover
	double FireWaitSince = 0.0;
	double FireFreeUntil = 0.0;
	double BurstStart = -1000.0;
	int32 BurstsInOpen = 0;

	bool bVisible = false;    // in view and recognised
	EPart Shown = EPart::Chest;
	FVector Glimpse = FVector::ZeroVector;    // in the enemy's own frame, in the middle of what shows of him
	bool bRushing = false;    // ordered to run
	bool bFreshTrail = false; // Known changed since the last route was made
	bool bSearched = false;   // Known was reached and nobody was there
	double SearchedAt = 0.0;
	FVector Known = FVector::ZeroVector;     // where the enemy was, the part that showed
	FVector KnownFeet = FVector::ZeroVector;
	double KnownTime = -1000.0;    // last news of any kind
	double LastSeenTime = -1000.0;
	double SpottedAt = 0.0;
	double Reaction = 0.5;
	double TrackTime = 0.0;
	bool bExpected = false;                   // the enemy came into view where the gun already pointed
	bool bWaiting = false;                    // and that still helps the aim
	double Danger = 0.0;                      // to that enemy, see PeakCore::DangerRate
	double ShownFor = 0.0; // seconds of this look, see PeakCore::StaysOut
	double DangerLimit = 1.0;                 // where this finger moves
	PeakCore::PlaceMemory Places;             // where Watched came out, and how often
	double Share = 0.0;                       // of Watched that shows
	double HalfShare = 0.0;                   // the last look alone
	bool bOddLook = false;                    // two looks go over different lines, together they are one good look
	FVector Edge = FVector::ZeroVector;       // where something of the enemy was in view the last time
	bool bAnswered = true;                    // the last look, see AnswerLooks
	double EdgeFrom = 0.0;
	double EdgeUntil = 0.0;
	double PushUntil = 0.0;
	bool bMuzzleBlocked = false;              // the eye sees more than the gun can hit
	double ClearSide = 0.0;                   // the way to step then
	double BlockedSince = 0.0;
	bool bGunDown = false;                    // knows where the enemy is, and is still surprised to meet them
	FVector2D MissSide = FVector2D(1.0, 0.0); // yaw, pitch, of the first shots
	struct FHeard
	{
		double LastShot = -1000.0;
		bool bFired = false; // ever
		bool bReloads = false;
		PeakCore::WeaponId Gun = PeakCore::WeaponId::Count;
		int32 Ammo = 0;
	};
	TMap<TWeakObjectPtr<APeakCharacter>, FHeard> Heard;

	double SightClear = 1.0;                  // of Watched, see PeakCore::Clearness
	double Backlit = 0.0;
	double NextLight = 0.0;
	bool bFreshStart = true;                  // the player has only just come back

	bool bPosted = false;                     // has a place on the way, unlike those who wander
	PeakCore::CrewPost MyPost{};
	bool bFarEnd = false;                     // of his walk
	double NextFlank = 0.0;
	bool bSuppress = false;
	TWeakObjectPtr<APeakCharacter> Fallen;    // the mate to look at
	TArray<TWeakObjectPtr<APeakCharacter>> KnownFallen;
	double NextBodyLook = 0.0;
	double KneelUntil = 0.0;
	FVector NoticeAt = FVector::ZeroVector;   // what a calm man stares at until StareUntil

	EErrand Errand = EErrand::Patrol;
	TArray<FVector> Route;
	TArray<TPair<int32, int32>> RouteClimbs;  // places in it to which he climbs, and over which wall
	TArray<TPair<int32, double>> ShutWalls;   // that he could not get over, and until when he does not try
	int32 ClimbNow = INDEX_NONE;
	FVector ClimbWay = FVector::ZeroVector;
	int32 RouteIndex = 0;
	int32 RouteGoal = INDEX_NONE;
	double NextPath = 0.0;
	double WaitUntil = 0.0;
	double FloorHeight = 0.0; // of the storey being searched
	int32 RoomsLeft = 0;
	TArray<int32> Rooms;      // searched lately
	FVector StuckAt = FVector::ZeroVector;
	double StuckSince = 0.0;
	double LastWalk = 0.0;
	int32 StuckCount = 0;
	double BlockedFor = 0.0;                // pushing against something, see GetUnstuck
	double DetourUntil = -10.0;
	int32 DetourTries = 0;
	FVector DetourWay = FVector::ZeroVector;
	double SidestepUntil = 0.0;
	double SidestepSide = 1.0;
	double StrafeUntil = 0.0;
	double StrafeSide = 0.0;
	FVector MoveWish = FVector::ZeroVector; // world direction times pace
	FVector Stride = FVector::ZeroVector;   // the same, as the legs follow it
	double TurnSince = 0.0;                 // standing and turning before walking off, 0 when not
	double YieldSince = 0.0;                // behind a mate, 0 when not
	double YieldFreeUntil = 0.0;
	double NextDoorLook = 0.0;
	double DoorUntil = 0.0;
	FVector DoorStep = FVector::ZeroVector;

	double PeekSide = 0.0; // -1 left, 1 right, 0 not at a corner
	double PeekLean = 0.0;
	FVector PeekSpot = FVector::ZeroVector;
	bool bExposed = false;
	double Lowers = 0.0; // since when the gun is on its way down to go back behind the corner, 0 while it is not
	bool bGunHidden = false;
	bool bSeenThisPeek = false;
	PeakCore::GuardHands Hands;
	double PhaseUntil = 0.0;
	double HiddenSince = 0.0;
	double PeekGiveUp = 0.0;
	int32 PeekMisses = 0;
	int32 LooksLeft = 3; // from this corner, then another one
	double NextCover = 0.0;
	double NextHide = 0.0;
	PeakCore::GuardLean LeanWish;

	double WoundUrgency = 0.0;
	int32 WoundCount = 0;
	double NextTreatment = 0.0;
	double CrouchUntil = 0.0;

	double AimOff = 180.0; // degrees left to turn
	double LookYaw = 0.0;
	PeakCore::HeadTurn Neck;
	double GlanceYaw = 0.0; // off LookYaw or the way
	double GlanceUntil = 0.0;
	double BodyYaw = 0.0;   // where the body belongs meanwhile
	bool bBursting = false;
	bool bBurstDone = false;
	bool bTriggerWasDown = false;
	double BurstEnd = 0.0;
	double NextBurst = 0.0;
	double NextPull = 0.0;
};
