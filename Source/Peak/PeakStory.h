#pragma once

#include "CoreMinimal.h"
#include "Core/Encounters.h"
#include "Core/Weapons.h"
#include "GameFramework/Actor.h"
#include "PeakStory.generated.h"

class APeakCharacter;
class APeakGameMode;
class APeakOpening;
class UPointLightComponent;
class UStaticMeshComponent;

/** The parts of the opening, in the order they happen. */
enum class EPeakAct : uint8
{
	Party,
	Cake,
	Dark,    // the lights are out and people still laugh
	Blasts,  // frozen pictures between flashes
	Silence,
	Waking,  // unarmed, until the pistol is found
	Descent,
	End      // black, with the last lines
};

/** Directs the way from waking up to the street, and the party before it: what is said, where to go and where to start again. */
UCLASS()
class PEAK_API APeakStory : public AActor
{
	GENERATED_BODY()

public:
	APeakStory();

	/** Before the player spawns, who asks for the first Checkpoint. */
	void Attach(APeakGameMode& Mode);
	void Begin();
	/** Behind the start screen nothing happens yet, but the city burns. */
	bool IsAtTitle() const { return bAtTitle; }
	/** Leaves the start screen. */
	void Start();
	/** The next level that is loaded begins without the start screen. */
	static void SkipTitleOnce(bool bSkip);
	virtual void Tick(float DeltaSeconds) override;

	/** Jumps to waking up. */
	void SkipParty();

	/** Where a player who died starts again, and what they carried. */
	FVector Checkpoint(double& OutYaw) const;
	/** Gives a new body what the player owns by now. */
	void Outfit(APeakCharacter& Body) const;

	EPeakAct Act() const { return Now; }
	double ActSeconds() const { return Clock; }
	const PeakCore::Tally& Result() const { return Score; }
	/** 1 on the floor, 0 on one's feet. Only the picture knows. */
	double Lying() const;
	/** The next new life was the player's wish and counts as no death. */
	void GaveUp() { bGaveUp = true; }
	/** Not before the opening on the top floor is over. */
	bool EnemiesAllowed() const;
	/** How many opponents there may be here before somebody new wanders in. */
	int32 Wanderers() const;
	/** One of the guns of the place the player is at, or of the next one with people in it. */
	PeakCore::WeaponId WandererGun() const;
	/** Cartridges and bandages the player carries. Only filled with peak.Supplies 1. */
	PeakCore::SupplyBag& Supplies() { return Bag; }
	static bool SuppliesCount();
	/** Still dazed. */
	bool WalksSlowly() const;
	/** The player can neither move nor look. */
	bool IsHeld() const { return bAtTitle || Now == EPeakAct::Blasts || Now == EPeakAct::Silence || Now == EPeakAct::End; }
	bool CanSkip() const { return !bAtTitle && Now < EPeakAct::Silence; }

	double Black() const { return Blackness; }
	const FString& Subtitle() const { return Line; }
	const FString& Objective() const { return Goal; }
	void Tell(const TCHAR* Text, double Seconds) { Say(Text, Seconds); }
	/** Does not wait for the radio to finish. */
	void Interrupt(const TCHAR* Text, double Seconds) { Speech.Empty(); Say(Text, Seconds); }
	void SetGoal(const TCHAR* Text) { Goal = Text; }
	/** What to press now, with the actions in braces, see Core/Prompts.h. Without a time it stays until the next one. */
	void SetHint(const TCHAR* Text, double Seconds = 1.0e6) { Advice = Text; AdviceLeft = Seconds; }
	const FString& Hint() const { return Advice; }

private:
	struct FLine
	{
		double Seconds = 0.0; // on screen
		FString Text;
	};

	/** One of the crew at a place on the way. */
	struct FPost
	{
		int32 Stop = 0;
		int32 Index = 0;
		bool bSent = false;
		bool bBeaten = false; // and stays so when the player dies
		TWeakObjectPtr<APeakCharacter> Person;
	};
	/** Something lying about, drawn as Parts models from First on. */
	struct FFind
	{
		int32 Stop = 0;
		int32 Index = 0;
		int32 First = 0;
		int32 Parts = 0;
		bool bTaken = false;
		bool bKept = false; // taken before the checkpoint
	};

	void Enter(EPeakAct Next);
	void Say(const TCHAR* Text, double Seconds);
	void UpdateSpeech(double DeltaSeconds);
	void UpdateParty(APeakCharacter& Player);
	void UpdateBlasts(double Before);
	void UpdateDescent(APeakCharacter& Player, double DeltaSeconds);
	void UpdateGuests();
	void ScatterGuests();
	void PlaceGuests();
	void MovePlayer(const FVector& Feet, double Yaw);
	void LayBlood(const FVector& Player);
	void TakeWeapons(APeakCharacter& Player);
	void LayOutFinds();
	void ShowFind(const FFind& Find, bool bShow);
	void TakeFinds(APeakCharacter& Player);
	const PeakCore::Supply& SupplyOf(const FFind& Find) const;
	void PlanTrail();
	/** The place the player has got to: a checkpoint and the next short goal. */
	void Arrive(int32 Next);
	void SendCrew(const APeakCharacter& Player);
	/** The player died and starts again at the checkpoint. */
	void StartAgain();
	void Count(const APeakCharacter& Player);
	/** The end of the street: nobody follows any more, and it slowly gets dark. */
	void UpdateLastSteps(const APeakCharacter& Player, double DeltaSeconds);
	const std::vector<PeakCore::WayStop>& Way() const;
	void SendTo(APeakCharacter& Person, const FVector& Target, const FVector& LookAt) const;
	bool Passed(double Before, double Moment) const { return Before < Moment && Clock >= Moment; }
	APeakCharacter* FindPlayer() const;

	UPROPERTY() TObjectPtr<APeakGameMode> Game;
	UPROPERTY() TObjectPtr<APeakOpening> Opening;
	UPROPERTY() TObjectPtr<UPointLightComponent> Flash;
	UPROPERTY() TObjectPtr<UPointLightComponent> NeighbourLight;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> NeighbourLamp;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Pistol;
	UPROPERTY() TObjectPtr<APeakCharacter> Host;
	UPROPERTY() TArray<TObjectPtr<APeakCharacter>> Guests;

	EPeakAct Now = EPeakAct::Party;
	double Clock = 0.0;      // since this act began
	double Blackness = 0.0;
	double FlashLeft = 0.0;
	bool bOverheard = false;
	double CallClock = -1.0;

	TArray<FLine> Speech;    // the first one is on screen
	FString Line;
	FString Goal;
	FString Advice;
	double AdviceLeft = 0.0;
	bool bAtTitle = false;
	bool bGaveUp = false;
	bool bCameBack = false;   // this is not the first life
	bool bBlastShown = false; // the city already looks as it does afterwards

	uint32 Owned = 0;        // one bit per weapon
	PeakCore::WeaponId LastHeld = PeakCore::WeaponId::Glock17;
	FVector SafePlace = FVector::ZeroVector;
	int32 Reached = -1;      // the place on the way, -1 on the top floors
	PeakCore::Region Where = PeakCore::Region::Birch; // the player's floor
	int32 Storey = 0;
	TArray<FPost> Posts;
	double NextCrew = 0.0;
	TWeakObjectPtr<APeakCharacter> LastPlayer;

	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> FindModels;
	TArray<FFind> Finds;
	PeakCore::SupplyBag Bag;
	PeakCore::SupplyBag BagAtCheckpoint;

	PeakCore::Tally Score;
	TMap<TWeakObjectPtr<APeakCharacter>, int32> WoundsSeen;
	FVector LastStep = FVector::ZeroVector;
	double StreetWalked = 0.0;
	double QuietFor = 0.0;
	bool bLastSteps = false;

	TArray<FVector> Trail;   // somebody's blood, from the top floor to the street
	int32 TrailLaid = 0;
	double NextGroan = 20.0;
};
