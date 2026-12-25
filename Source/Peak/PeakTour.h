// The game goes through the city by itself, takes pictures, measures what every feature costs and how fast a fight runs, and
// quits. Only with -PeakTour on the command line, whose other words are in README.md. The results are in Saved/Tour.
#pragma once

#include "CoreMinimal.h"
#include "Core/Tour.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "PeakTour.generated.h"

class ACameraActor;
class APeakCharacter;
class APeakGameMode;
class APeakPlayerController;
class FPeakTourLog;
class IConsoleVariable;
class USceneComponent;

/** Exists only with -PeakTour: sets the game up before it builds the city, then sends the tour through it. */
UCLASS()
class PEAK_API UPeakTourStart : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Every different warning and error of the engine and the game since the start, with how often it came. */
	TArray<FString> Warnings() const;

private:
	TSharedPtr<FPeakTourLog> Listener;
};

UCLASS()
class PEAK_API APeakTour : public AActor
{
	GENERATED_BODY()

public:
	APeakTour();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	enum class EKind : uint8 { Picture, Switch, Fight };
	/** Start: the game is still being built. Hold: something is loading, the world's clock stands. Settle: light and shadows gather over
	 *  the frames. Shoot: the picture is on its way to the disk. Rest: the game takes note of variables that were put back. */
	enum class EStage : uint8 { Start, Hold, Settle, Measure, Shoot, Rest, Over };

	struct FView
	{
		FString Name;
		FVector Eye = FVector::ZeroVector;
		FRotator Turn = FRotator::ZeroRotator;
		double Fov = 90.0;
	};

	/** One picture and the frames that are measured for it. */
	struct FJob
	{
		EKind Kind = EKind::Picture;
		FString Picture;            // without the ending
		int32 View = INDEX_NONE;    // of Views
		int32 Switch = INDEX_NONE;  // of Switches, none for the full picture
		int32 Stop = INDEX_NONE;    // of the way down, for a fight
		double Moment = 0.0;        // on the world's clock
	};

	/** Milliseconds of every measured frame. */
	struct FSamples
	{
		std::vector<double> Frame, Game, Render, Rhi, Gpu;
		double Guards = 0.0; // on their feet, summed over the frames
	};

	bool SetUp();
	void MakeJobs();
	/** False when there is nothing to measure. */
	bool BeginJob();
	void EndJob();
	void NextJob();
	void Finish(int32 Code, const FString& Reason);

	void PlaceView(const FView& View);
	void PlaceFight(int32 Stop);
	void DriveFight(double DeltaSeconds);
	/** One of the five, where he is furthest from the player. */
	void AddGuard(int32 Number);
	void ClearPeople();

	/** Returns how many of the changes were made, and in OutNote what could not be. */
	int32 TurnOff(const PeakCore::TourSwitch& Switch, FString& OutNote);
	void TurnBack();

	void WriteRow(const FJob& Job, const FString& Note, bool bMeasured);
	void WriteTables() const;
	void WriteAbout(const FString& Result) const;
	void Complain(const FString& What);

	APeakGameMode* Mode() const;
	APeakPlayerController* Controls() const;
	APeakCharacter* Player() const;
	const PeakCore::CityLayout& Layout() const;

	UPROPERTY() TObjectPtr<ACameraActor> Lens;

	FString Folder;
	FString Commit;
	TArray<FView> Views;
	std::vector<PeakCore::TourSwitch> Switches;
	std::vector<std::string> SwitchSpots;
	TArray<FJob> Jobs;
	int32 JobIndex = INDEX_NONE;
	EStage Stage = EStage::Start;
	int32 Frame = 0;                 // of this stage
	PeakCore::QuietWait Loading;
	FSamples Samples;

	double LastTick = 0.0;           // real seconds
	double Spent = 0.0;              // real seconds without compiling shaders
	double Compiling = 0.0;          // real seconds since the last shader or model got ready
	int32 LastPending = 0;
	int64 PictureBytes = 0;

	struct FUndo
	{
		IConsoleVariable* Variable = nullptr;
		FString Value;
	};
	TArray<FUndo> Undo;
	TArray<TWeakObjectPtr<USceneComponent>> HiddenParts;
	FString SwitchNote;

	TArray<TWeakObjectPtr<APeakCharacter>> Guards;
	TArray<double> GuardDown;        // seconds since each of them fell
	std::vector<PeakCore::Vec3> GuardStarts;
	double FightClock = 0.0;
	double NextOrder = 0.0;

	std::string PictureTable, SwitchTable, FightTable; // as they are written to the files
	TArray<FString> Problems;
	bool bMissedPicture = false;
	bool bHud = false, bGun = false, bCrew = false;    // in the pictures
};
