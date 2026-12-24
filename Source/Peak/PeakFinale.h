#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PeakFinale.generated.h"

class APeakCharacter;
class APeakGameMode;
class APeakStory;
class UPointLightComponent;
class UStaticMeshComponent;

enum class EPeakEnding : uint8 { None, WithMara, WithProof, Alone };

/** The second half of The Guest List: the drilled columns, Tomas, Mara, and what the player leaves with. */
UCLASS()
class PEAK_API APeakFinale : public AActor
{
	GENERATED_BODY()

public:
	APeakFinale();

	void Begin(APeakGameMode& Mode, APeakStory& Teller);
	/** Called by the story while the player is on the way down. */
	void Advance(APeakCharacter& Player, double DeltaSeconds);

	/** What the use button would do here. Empty when nothing. */
	const FString& Offer() const { return Prompt; }
	void Use(APeakCharacter& Player);
	/** Spends the treat button on Mara when she is the one who needs it. */
	bool TreatMara(const APeakCharacter& Player);

	/** Set once the player has left. */
	EPeakEnding Ending() const { return Result; }

private:
	enum class EMara : uint8 { Waiting, Talking, Resting, Following };

	void VisitColumns(const FVector& Here);
	void VisitTomas(const FVector& Here);
	void VisitMara(APeakCharacter& Player, double DeltaSeconds);
	void Follow(const APeakCharacter& Player, double DeltaSeconds);
	void WatchExit(const APeakCharacter& Player);
	bool MaraLives() const;
	bool SeesMara(const APeakCharacter& Player) const;
	double DistanceToMara(const APeakCharacter& Player) const;

	UPROPERTY() TObjectPtr<APeakGameMode> Game;
	UPROPERTY() TObjectPtr<APeakStory> Story;
	UPROPERTY() TObjectPtr<APeakCharacter> Mara;
	UPROPERTY() TObjectPtr<APeakCharacter> Tomas;
	UPROPERTY() TObjectPtr<UPointLightComponent> Lamp;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> LampShade;

	FString Prompt;
	EPeakEnding Result = EPeakEnding::None;
	EMara MaraState = EMara::Waiting;
	double TalkLeft = 0.0;
	double NextWarning = 0.0;
	double WalkedSeconds = 0.0; // since her bandage was last tied
	double NextRoute = 0.0;
	double Clock = 0.0;
	TArray<FVector> Route;
	bool bSawColumns = false;
	bool bMetTomas = false;
	bool bHasProof = false;
	bool bMournedMara = false;
};
