#pragma once

#include "CoreMinimal.h"
#include "Core/Weapons.h"
#include "GameFramework/Actor.h"
#include "PeakStory.generated.h"

class APeakCharacter;
class APeakFinale;
class APeakGameMode;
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

/** Directs the opening of The Guest List: who stands where, what is said and what the player has to do. */
UCLASS()
class PEAK_API APeakStory : public AActor
{
	GENERATED_BODY()

public:
	APeakStory();

	/** Before the player spawns, who asks for the first Checkpoint. */
	void Attach(APeakGameMode& Mode);
	void Begin();
	virtual void Tick(float DeltaSeconds) override;

	/** Jumps to waking up. */
	void SkipParty();

	/** Where a player who died starts again, and what they carried. */
	FVector Checkpoint(double& OutYaw) const;
	/** Gives a new body what the player owns by now. */
	void Outfit(APeakCharacter& Body) const;

	EPeakAct Act() const { return Now; }
	bool EnemiesAllowed() const { return Now == EPeakAct::Descent && Clock > QuietSeconds; }
	/** The player can neither move nor look. */
	bool IsHeld() const { return Now == EPeakAct::Blasts || Now == EPeakAct::Silence || Now == EPeakAct::End; }
	bool CanSkip() const { return Now < EPeakAct::Silence; }

	double Black() const { return Blackness; }
	const FString& Subtitle() const { return Line; }
	const FString& Objective() const { return Goal; }
	/** What the use button does here, for the player to read. */
	FString Prompt() const;
	void Use(APeakCharacter& Player);
	bool TreatOther(const APeakCharacter& Player);

	/** For the second half, which is told by APeakFinale. */
	void Tell(const TCHAR* Text, double Seconds) { Say(Text, Seconds); }
	/** Said at once, because it answers what just happened. An interrupted line goes on afterwards, unless it was nearly over. */
	void TellNow(const TCHAR* Text, double Seconds);
	void SetGoal(const TCHAR* Text) { Goal = Text; }

private:
	struct FLine
	{
		double Seconds = 0.0; // on screen
		FString Text;
	};
	static constexpr double QuietSeconds = 14.0; // after the pistol, before anyone comes

	void Enter(EPeakAct Next);
	void Say(const TCHAR* Text, double Seconds);
	void UpdateSpeech(double DeltaSeconds);
	void UpdateParty(APeakCharacter& Player);
	void UpdateBlasts(double Before);
	void UpdateDescent(APeakCharacter& Player);
	void UpdateGuests();
	void ScatterGuests();
	void PlaceGuests();
	void MovePlayer(const FVector& Feet, double Yaw);
	void LayBlood(const FVector& Player);
	void TakeWeapons(APeakCharacter& Player);
	void SendTo(APeakCharacter& Person, const FVector& Target, const FVector& LookAt) const;
	bool Passed(double Before, double Moment) const { return Before < Moment && Clock >= Moment; }
	APeakCharacter* FindPlayer() const;

	UPROPERTY() TObjectPtr<APeakGameMode> Game;
	UPROPERTY() TObjectPtr<APeakFinale> Finale;
	UPROPERTY() TObjectPtr<UPointLightComponent> Flash;
	UPROPERTY() TObjectPtr<UPointLightComponent> NeighbourLight;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> NeighbourLamp;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Pistol;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Note;
	UPROPERTY() TObjectPtr<APeakCharacter> Mara;
	UPROPERTY() TArray<TObjectPtr<APeakCharacter>> Guests;

	EPeakAct Now = EPeakAct::Party;
	double Clock = 0.0;      // since this act began
	double Blackness = 0.0;
	double FlashLeft = 0.0;
	bool bOverheard = false;
	double CallClock = -1.0;
	bool bShotHeard = false;
	int32 PistolRounds = 0;

	TArray<FLine> Speech;    // the first one is on screen
	FString Line;
	FString Goal;

	uint32 Owned = 0;        // one bit per weapon
	PeakCore::WeaponId LastHeld = PeakCore::WeaponId::Glock17;
	FVector SafePlace = FVector::ZeroVector;
	bool bSeenCedar = false;
	bool bSeenAlder = false;

	TArray<FVector> Trail;   // Mara's blood, from the top floor to Cedar
	int32 TrailLaid = 0;
	double NextGroan = 20.0;
};
