#include "PeakTour.h"

#include "Core/CityLayout.h"
#include "Core/Quality.h"
// Core/Sheet.h, which comes with the HUD, has another Spot.
#define Spot PictureSpot
#include "Core/Spots.h"
#undef Spot

#include "AssetCompilingManager.h"
#include "AudioDevice.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "ContentStreaming.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GPUProfiler.h"
#include "GameFramework/HUD.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/OutputDevice.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "PeakBot.h"
#include "PeakCharacter.h"
#include "PeakCity.h"
#include "PeakGameMode.h"
#include "PeakPlayerController.h"
#include "PeakQuality.h"
#include "PeakTypes.h"
#include "PeakVideoMemory.h"
#include "RHI.h"
#include "RHIGlobals.h"
#include "RHIStats.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogPeakTour, Log, All);

// How long each thread worked on the last frame, in cycles. The engine keeps them for "stat unit".
extern RENDERCORE_API uint32 GGameThreadTime;
extern RENDERCORE_API uint32 GRenderThreadTime;
extern RENDERCORE_API uint32 GRHIThreadTime;

namespace PeakTourDetail
{
constexpr double FrameSeconds = 1.0 / 60.0; // of the world, however long a frame really takes
constexpr int32 HoldFrames = 20;            // without anything loading
constexpr int32 SettleFrames = 120;         // bounced light, shadows and anti-aliasing gather over the frames
constexpr int32 PictureFrames = 120;
constexpr int32 FightStart = 5 * 60;        // measured by nobody: the first shots load their effects
constexpr int32 FightFrames = 30 * 60;
constexpr int32 GuardCount = 5;
constexpr double MostSeconds = 45.0 * 60.0;
constexpr double MostStreaming = 15.0;      // seconds at one place. Some textures never come when the memory is full
constexpr double MostCompiling = 15.0 * 60.0; // seconds for a single shader
constexpr int32 MostShootFrames = 900;
constexpr int32 RestFrames = 30;            // PeakQuality.cpp looks at its own variables four times a second
constexpr int32 Seed = 1912;

static FRHIGPUFrameTimeHistory::FState GpuHistory;

static FString Text(const std::string& Words) { return UTF8_TO_TCHAR(Words.c_str()); }
static std::string Plain(const FString& Words) { return TCHAR_TO_UTF8(*Words); }

static bool Has(const TCHAR* Word) { return FParse::Param(FCommandLine::Get(), Word); }

/** What follows -PeakTour...= on the command line, commas included. */
static FString Option(const TCHAR* Name)
{
	FString Value;
	FParse::Value(FCommandLine::Get(), Name, Value, false);
	return Value;
}

static bool SetVariable(const TCHAR* Name, const FString& Value)
{
	IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
	if (Variable)
	{
		Variable->Set(*Value, ECVF_SetByGameOverride); // as PeakQuality.cpp does, so both can change it back
	}
	return Variable != nullptr;
}

static int32 StillCompiling()
{
	int32 Count = FAssetCompilingManager::Get().GetNumRemainingAssets();
	if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
	{
		Count += FMath::Max(1, GShaderCompilingManager->GetNumRemainingJobs());
	}
	return Count;
}

static void SaveText(const FString& Path, const FString& Words)
{
	FFileHelper::SaveStringToFile(Words, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

/** The commit this folder is on, in short, or nothing without git. */
static FString FindCommit()
{
	const FString Git = FPaths::ProjectDir() / TEXT(".git");
	FString Head, Words;
	if (!FFileHelper::LoadFileToString(Head, *(Git / TEXT("HEAD"))))
	{
		return FString();
	}
	const FString Branch = Text(PeakCore::BranchOf(Plain(Head)));
	if (Branch.IsEmpty())
	{
		return Head.TrimStartAndEnd().Left(7);
	}
	if (FFileHelper::LoadFileToString(Words, *(Git / Branch)))
	{
		return Words.TrimStartAndEnd().Left(7);
	}
	FFileHelper::LoadFileToString(Words, *(Git / TEXT("packed-refs")));
	return Text(PeakCore::PackedCommit(Plain(Words), Plain(Branch))).Left(7);
}

/** The level that was applied, which the game does not tell by name. */
static int32 LevelNow()
{
	for (int32 Level = 0; Level < PeakCore::QualityLevels; ++Level)
	{
		if (&PeakCore::ProfileOf(static_cast<PeakCore::QualityLevel>(Level)) == &Peak::Quality())
		{
			return Level;
		}
	}
	return 0;
}

static FString SettingsNow()
{
	FString All;
	for (const PeakCore::EngineSetting& Setting : PeakCore::EngineSettings)
	{
		const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(ANSI_TO_TCHAR(Setting.Name));
		All += FString::Printf(TEXT("%s=%s "), ANSI_TO_TCHAR(Setting.Name), Variable ? *Variable->GetString() : TEXT("unknown"));
	}
	return All.TrimEnd();
}

static std::vector<std::string> Joined(std::vector<std::string> First, const std::vector<std::string>& Second, const std::vector<std::string>& Third)
{
	First.insert(First.end(), Second.begin(), Second.end());
	First.insert(First.end(), Third.begin(), Third.end());
	return First;
}

/** The columns that all three tables have. */
static const std::vector<std::string>& NumberNames()
{
	static const std::vector<std::string> Names = {
		"fps", "median_fps", "worst1_fps", "worst01_fps", "frame_ms", "longest_ms", "game_ms", "render_ms", "rhi_ms", "gpu_ms", "frames", "video_mb", "video_limit_mb"};
	return Names;
}
}

/** Remembers the warnings and errors that go by in the log. */
class FPeakTourLog : public FOutputDevice
{
public:
	virtual void Serialize(const TCHAR* Line, ELogVerbosity::Type Verbosity, const FName& Category) override
	{
		const int32 Level = static_cast<int32>(Verbosity) & static_cast<int32>(ELogVerbosity::VerbosityMask);
		if (Level == static_cast<int32>(ELogVerbosity::NoLogging) || Level > static_cast<int32>(ELogVerbosity::Warning))
		{
			return;
		}
		constexpr int32 MostLines = 300;
		const FString Words = Category.ToString() + (Level == static_cast<int32>(ELogVerbosity::Warning) ? TEXT(": ") : TEXT(": ERROR ")) + Line;
		FScopeLock Lock(&Guard);
		if (int32* Times = Counts.Find(Words))
		{
			++*Times;
		}
		else if (Counts.Num() < MostLines)
		{
			Counts.Add(Words, 1);
		}
	}

	TArray<FString> Lines() const
	{
		FScopeLock Lock(&Guard);
		TArray<FString> All;
		for (const TPair<FString, int32>& Entry : Counts)
		{
			All.Add(Entry.Value > 1 ? FString::Printf(TEXT("%d x %s"), Entry.Value, *Entry.Key) : Entry.Key);
		}
		return All;
	}

private:
	mutable FCriticalSection Guard;
	TMap<FString, int32> Counts;
};

bool UPeakTourStart::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && PeakTourDetail::Has(TEXT("PeakTour")) && Super::ShouldCreateSubsystem(Outer);
}

void UPeakTourStart::Initialize(FSubsystemCollectionBase& Collection)
{
	using namespace PeakTourDetail;
	Super::Initialize(Collection);
	Listener = MakeShared<FPeakTourLog>();
	GLog->AddOutputDevice(Listener.Get());
	FMath::RandInit(Seed);
	FMath::SRandInit(Seed);
	// Nobody plays: the city after the blast, without the story and without anybody in it.
	SetVariable(TEXT("peak.Story"), TEXT("0"));
	SetVariable(TEXT("peak.Bots"), TEXT("0"));
	const FString Level = Option(TEXT("PeakTourLevel="));
	const int32 Found = PeakCore::LevelFromName(Plain(Level));
	if (Found >= 0)
	{
		SetVariable(TEXT("peak.Quality"), FString::FromInt(Found));
	}
	else if (!Level.IsEmpty())
	{
		UE_LOG(LogPeakTour, Warning, TEXT("There is no graphics level %s"), *Level);
	}
}

void UPeakTourStart::Deinitialize()
{
	if (Listener && GLog)
	{
		GLog->RemoveOutputDevice(Listener.Get());
	}
	Super::Deinitialize();
}

void UPeakTourStart::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	InWorld.SpawnActor<APeakTour>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
}

TArray<FString> UPeakTourStart::Warnings() const
{
	return Listener ? Listener->Lines() : TArray<FString>();
}

APeakTour::APeakTour()
{
	PrimaryActorTick.bCanEverTick = true;
}

APeakGameMode* APeakTour::Mode() const
{
	return APeakGameMode::Get(this);
}

APeakPlayerController* APeakTour::Controls() const
{
	return Cast<APeakPlayerController>(GetWorld()->GetFirstPlayerController());
}

APeakCharacter* APeakTour::Player() const
{
	const APeakPlayerController* Hands = Controls();
	return Hands ? Cast<APeakCharacter>(Hands->GetPawn()) : nullptr;
}

const PeakCore::CityLayout& APeakTour::Layout() const
{
	return Mode()->City()->Layout();
}

void APeakTour::Complain(const FString& What)
{
	UE_LOG(LogPeakTour, Warning, TEXT("%s"), *What);
	Problems.Add(What);
}

/** Once the player is there. False when the tour cannot go on. */
bool APeakTour::SetUp()
{
	using namespace PeakTourDetail;
	Commit = FindCommit();
	const FString Level = ANSI_TO_TCHAR(PeakCore::QualityName(static_cast<PeakCore::QualityLevel>(LevelNow())));
	Folder = Option(TEXT("PeakTourOut="));
	if (Folder.IsEmpty())
	{
		Folder = FDateTime::Now().ToString(TEXT("%Y-%m-%d_%H-%M-%S")) + (Commit.IsEmpty() ? FString() : TEXT("_") + Commit) + TEXT("_") + Level;
	}
	if (FPaths::IsRelative(Folder))
	{
		Folder = FPaths::ProjectSavedDir() / TEXT("Tour") / Folder;
	}
	Folder = FPaths::ConvertRelativePathToFull(Folder);
	if (!IFileManager::Get().MakeDirectory(*Folder, true))
	{
		Finish(5, TEXT("no folder ") + Folder);
		return false;
	}
	bHud = Has(TEXT("PeakTourHud"));
	bGun = Has(TEXT("PeakTourGun"));
	bCrew = Has(TEXT("PeakTourGuards"));

	APeakPlayerController* Hands = Controls();
	// The same picture whatever the settings menu was left at, and frames as fast as they come.
	for (TActorIterator<APeakQuality> It(GetWorld()); It; ++It)
	{
		It->SetBrightness(1.0f);
	}
	if (APeakCamera* Eye = Cast<APeakCamera>(Hands->PlayerCameraManager))
	{
		Eye->FieldOfView = PeakDefaults::FieldOfView;
	}
	if (FAudioDeviceHandle Speakers = GetWorld()->GetAudioDevice())
	{
		Speakers->SetTransientPrimaryVolume(0.0f);
	}
	SetVariable(TEXT("peak.CameraMotion"), TEXT("1"));
	SetVariable(TEXT("r.VSync"), TEXT("0"));
	SetVariable(TEXT("t.MaxFPS"), TEXT("0"));
	GEngine->Exec(GetWorld(), TEXT("DisableAllScreenMessages")); // about.txt has them, a picture must not
	FApp::SetUseFixedTimeStep(true);
	FApp::SetFixedDeltaTime(FrameSeconds);

	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Lens = GetWorld()->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!Lens)
	{
		Finish(5, TEXT("no camera"));
		return false;
	}
	Lens->GetCameraComponent()->bConstrainAspectRatio = false;
	// The controller writes what the player wants, the tour writes over it, then the body moves.
	APeakCharacter* Body = Player();
	AddTickPrerequisiteActor(Hands);
	Body->GetCharacterMovement()->AddTickPrerequisiteActor(this);
	Body->AddTickPrerequisiteActor(this);
	Body->SetCanBeDamaged(false);

	PictureTable = PeakCore::CsvRow(Joined({"place"}, NumberNames(), {"loading_s", "picture"}));
	SwitchTable = PeakCore::CsvRow(Joined({"place", "switch", "changes", "note"}, NumberNames(), {"picture"}));
	FightTable = PeakCore::CsvRow(Joined({"fight", "level", "seconds", "guards"}, NumberNames(), {"picture", "settings"}));

	MakeJobs();
	if (Jobs.IsEmpty())
	{
		Finish(6, TEXT("nothing to do: no place has such a name, or every part is skipped"));
		return false;
	}
	UE_LOG(LogPeakTour, Display, TEXT("%d pictures and measurements go to %s"), Jobs.Num(), *Folder);
	return true;
}

void APeakTour::MakeJobs()
{
	using namespace PeakTourDetail;
	std::vector<std::string> Names;
	for (const auto& Place : PeakCore::PictureSpots(Layout()))
	{
		FView View;
		View.Name = Text(Place.Name);
		View.Eye = Peak::ToUnreal(Place.Eye);
		View.Turn = (Peak::ToUnreal(Place.At) - View.Eye).Rotation();
		View.Fov = Place.Fov;
		Views.Add(View);
		Names.push_back(Place.Name);
	}
	const std::vector<std::string> Only = PeakCore::CommaList(Plain(Option(TEXT("PeakTourOnly="))));
	const std::vector<std::string> Skip = PeakCore::CommaList(PeakCore::Lowered(Plain(Option(TEXT("PeakTourSkip=")))));
	const auto Wants = [&Skip](const char* Part) { return std::find(Skip.begin(), Skip.end(), Part) == Skip.end(); };
	std::vector<std::string> Missing;
	const std::vector<int> Order = PeakCore::TourOrder(Names, Only, Missing);
	for (const std::string& Name : Missing)
	{
		Complain(TEXT("No place is called ") + Text(Name));
	}
	if (Wants("pictures"))
	{
		for (const int Index : Order)
		{
			FJob& Job = Jobs.AddDefaulted_GetRef();
			Job.View = Index;
			Job.Picture = Views[Index].Name;
			Job.Moment = PeakCore::TourMoment(Index);
		}
	}
	// Every later part has later moments: much in the game waits for a time on the world's clock, which must not run back.
	int32 Moments = Views.Num();
	if (Wants("switches"))
	{
		FString Path = Option(TEXT("PeakTourSwitches=")), Words;
		Path = Path.IsEmpty() ? FPaths::ProjectDir() / TEXT("Tools/tour/switches.txt") : Path;
		if (!FFileHelper::LoadFileToString(Words, *Path))
		{
			Complain(TEXT("Cannot read ") + Path);
		}
		const PeakCore::SwitchList List = PeakCore::ReadSwitches(Plain(Words));
		for (const std::string& Problem : List.Problems)
		{
			Complain(FPaths::GetCleanFilename(Path) + TEXT(", ") + Text(Problem));
		}
		Switches = List.Switches;
		Missing.clear();
		std::vector<int> Places;
		for (const std::string& Wanted : Only.empty() ? List.Spots : Only)
		{
			const std::vector<int> Fitting = PeakCore::TourOrder(Names, {Wanted}, Missing);
			if (!Fitting.empty() && std::find(Places.begin(), Places.end(), Fitting.front()) == Places.end())
			{
				Places.push_back(Fitting.front()); // one view of each is enough
			}
		}
		for (const std::string& Name : Missing)
		{
			Complain(TEXT("No place for the switches is called ") + Text(Name));
		}
		for (const int Index : Places)
		{
			// The full picture comes twice, first and last. What differs between the two is noise.
			for (int32 Number = -1; Number <= static_cast<int32>(Switches.size()); ++Number)
			{
				const bool bFull = Number < 0 || Number == static_cast<int32>(Switches.size());
				FJob& Job = Jobs.AddDefaulted_GetRef();
				Job.Kind = EKind::Switch;
				Job.View = Index;
				Job.Switch = bFull ? INDEX_NONE : Number;
				const std::string Word = !bFull ? PeakCore::FileWord(Switches[static_cast<size_t>(Number)].Name) : Number < 0 ? "full" : "full_again";
				Job.Picture = TEXT("switch_") + Views[Index].Name + TEXT("__") + Text(Word);
				Job.Moment = PeakCore::TourMoment(Moments);
			}
			++Moments;
		}
	}
	if (Wants("fight"))
	{
		for (const char* Name : {"street", "office"})
		{
			const std::vector<PeakCore::WayStop>& Way = Layout().Way;
			for (size_t Stop = 0; Stop < Way.size(); ++Stop)
			{
				if (std::string(Way[Stop].Name) == Name)
				{
					FJob& Job = Jobs.AddDefaulted_GetRef();
					Job.Kind = EKind::Fight;
					Job.Stop = static_cast<int32>(Stop);
					Job.Picture = TEXT("fight_") + Text(Name);
					Job.Moment = PeakCore::TourMoment(Moments);
					Moments += 1 + FMath::CeilToInt32((FightStart + FightFrames) * FrameSeconds / (PeakCore::TourMoment(1) - PeakCore::TourMoment(0)));
				}
			}
		}
	}
}

void APeakTour::PlaceView(const FView& View)
{
	APeakPlayerController* Hands = Controls();
	APeakCharacter* Body = Player();
	UCharacterMovementComponent* Legs = Body->GetCharacterMovement();
	Legs->StopMovementImmediately();
	Body->Intent = FPeakIntent();
	Body->SetActorEnableCollision(bGun);
	Legs->SetMovementMode(bGun ? MOVE_Walking : MOVE_None);
	// Without a gun in the picture the player waits under the ground, where not even their shadow is seen.
	const FVector Middle = bGun ? View.Eye - FVector(0.0, 0.0, 165.0 - 93.0) : FVector(0.0, 0.0, -6000.0);
	Body->SetActorLocation(Middle, false, nullptr, ETeleportType::TeleportPhysics);
	Hands->SetControlRotation(View.Turn);
	Lens->SetActorLocationAndRotation(View.Eye, View.Turn);
	Lens->GetCameraComponent()->SetFieldOfView(static_cast<float>(View.Fov));
	AActor* Seen = bGun ? static_cast<AActor*>(Body) : static_cast<AActor*>(Lens.Get());
	Hands->SetViewTarget(Seen);
	if (Hands->PlayerCameraManager)
	{
		Hands->PlayerCameraManager->SetGameCameraCutThisFrame(); // nothing of the last place may linger in the picture
	}
	if (AHUD* Hud = Hands->GetHUD())
	{
		Hud->bShowHUD = bHud;
	}
	ClearPeople();
	const std::vector<PeakCore::WayStop>& Way = Layout().Way;
	const int32 Stop = View.Name.StartsWith(TEXT("s")) ? FCString::Atoi(*View.Name.Mid(1, 2)) : INDEX_NONE;
	if (bCrew && Stop >= 0 && Stop < static_cast<int32>(Way.size()))
	{
		for (const PeakCore::CrewPost& Post : Way[static_cast<size_t>(Stop)].Crew)
		{
			const FVector Feet = Peak::ToUnreal(Post.Feet);
			if (APeakCharacter* Guard = Mode()->SpawnPerson(Feet, (Peak::ToUnreal(Post.LookAt) - Feet).Rotation().Yaw, 1))
			{
				Guard->Give(Post.Gun);
			}
		}
	}
}

void APeakTour::ClearPeople()
{
	TArray<APeakCharacter*> Leaving; // clearing changes the list
	for (const TObjectPtr<APeakCharacter>& Person : Mode()->Characters())
	{
		if (IsValid(Person) && Person.Get() != Player())
		{
			Leaving.Add(Person.Get());
		}
	}
	for (APeakCharacter* Person : Leaving)
	{
		AController* Mind = Person->GetController();
		Mode()->Dismiss(Person);
		if (IsValid(Mind))
		{
			Mind->Destroy();
		}
	}
	Guards.Reset();
	GuardDown.Reset();
}

void APeakTour::PlaceFight(int32 Stop)
{
	const PeakCore::WayStop& Place = Layout().Way[static_cast<size_t>(Stop)];
	const FVector Feet = Peak::ToUnreal(Place.Arrive);
	APeakPlayerController* Hands = Controls();
	APeakCharacter* Body = Player();
	ClearPeople();
	Body->SetActorEnableCollision(true);
	Body->GetCharacterMovement()->StopMovementImmediately();
	Body->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Body->SetActorLocation(Feet + FVector(0.0, 0.0, 93.0), false, nullptr, ETeleportType::TeleportPhysics);
	Body->Equip(PeakCore::WeaponId::M4A1);
	Hands->SetControlRotation(FRotator(0.0, (Peak::ToUnreal(Place.LookAt) - Feet).Rotation().Yaw, 0.0));
	Hands->SetViewTarget(Body);
	if (Hands->PlayerCameraManager)
	{
		Hands->PlayerCameraManager->SetGameCameraCutThisFrame();
	}
	if (AHUD* Hud = Hands->GetHUD())
	{
		Hud->bShowHUD = true; // it belongs to the price of a fight
	}
	GuardStarts = PeakCore::FightStarts(Layout(), Place.Arrive, Place.Where, Place.Storey, PeakTourDetail::GuardCount);
	if (static_cast<int32>(GuardStarts.size()) < PeakTourDetail::GuardCount)
	{
		Complain(FString::Printf(TEXT("Only %d places for guards at %s"), static_cast<int32>(GuardStarts.size()), ANSI_TO_TCHAR(Place.Name)));
	}
	FightClock = NextOrder = 0.0;
}

void APeakTour::AddGuard(int32 Number)
{
	APeakCharacter* Body = Player();
	if (GuardStarts.empty() || !Body)
	{
		return;
	}
	FVector Feet = Peak::ToUnreal(GuardStarts[static_cast<size_t>(Number) % GuardStarts.size()]);
	if (Guards.IsValidIndex(Number))
	{
		// Instead of somebody who fell: not beside the player.
		for (const PeakCore::Vec3& Start : GuardStarts)
		{
			const FVector Other = Peak::ToUnreal(Start);
			if (FVector::DistSquared(Other, Body->GetActorLocation()) > FVector::DistSquared(Feet, Body->GetActorLocation()))
			{
				Feet = Other;
			}
		}
	}
	const PeakCore::WeaponId Gun = static_cast<PeakCore::WeaponId>((Number + 1) % static_cast<int32>(PeakCore::WeaponId::Count));
	APeakCharacter* Guard = Mode()->SpawnCrew(Feet, (Body->GetActorLocation() - Feet).Rotation().Yaw, Gun);
	if (Guards.IsValidIndex(Number))
	{
		Guards[Number] = Guard;
		GuardDown[Number] = 0.0;
	}
	else
	{
		Guards.Add(Guard);
		GuardDown.Add(0.0);
	}
}

void APeakTour::DriveFight(double DeltaSeconds)
{
	constexpr double ReplaceSeconds = 3.0, OrderSeconds = 2.5;
	APeakPlayerController* Hands = Controls();
	APeakCharacter* Body = Player();
	if (!Body)
	{
		return;
	}
	FightClock += DeltaSeconds;
	while (Guards.Num() < PeakTourDetail::GuardCount && !GuardStarts.empty())
	{
		AddGuard(Guards.Num());
	}
	const bool bOrder = FightClock >= NextOrder;
	NextOrder = bOrder ? FightClock + OrderSeconds : NextOrder;
	const APeakCharacter* Nearest = nullptr;
	for (int32 Number = 0; Number < Guards.Num(); ++Number)
	{
		APeakCharacter* Guard = Guards[Number].Get();
		if (!IsValid(Guard) || !Guard->IsActive())
		{
			GuardDown[Number] += DeltaSeconds;
			if (GuardDown[Number] > ReplaceSeconds)
			{
				AddGuard(Number);
			}
			continue;
		}
		GuardDown[Number] = 0.0;
		Samples.Guards += 1.0;
		if (APeakBot* Mind = bOrder ? Cast<APeakBot>(Guard->GetController()) : nullptr)
		{
			Mind->HuntDown(*Body);
		}
		if (!Nearest || FVector::DistSquared(Guard->GetActorLocation(), Body->GetActorLocation()) < FVector::DistSquared(Nearest->GetActorLocation(), Body->GetActorLocation()))
		{
			Nearest = Guard;
		}
	}
	const PeakCore::TourHands Wish = PeakCore::HandsAt(FightClock);
	Body->Intent = FPeakIntent();
	Body->Intent.Move = FVector2D(0.0, Wish.Right);
	Body->Intent.LeanTargetDeg = Wish.LeanDeg;
	Body->Intent.bCrouch = Wish.Crouch;
	Body->Intent.bAim = Wish.Aim;
	Body->Intent.bTrigger = Wish.Fire && Nearest;
	if (Body->Weapon().Ammo() == 0)
	{
		Body->Reload();
	}
	if (Nearest)
	{
		constexpr float TurnDegPerSec = 260.0f;
		const FRotator Aim = (Nearest->ChestLocation() - Body->EyeLocation()).Rotation() + FRotator(0.0, Wish.AsideDeg, 0.0);
		Hands->SetControlRotation(FMath::RInterpConstantTo(Hands->GetControlRotation(), Aim, static_cast<float>(DeltaSeconds), TurnDegPerSec));
	}
}

int32 APeakTour::TurnOff(const PeakCore::TourSwitch& Switch, FString& OutNote)
{
	using namespace PeakTourDetail;
	int32 Done = 0;
	const auto Note = [&OutNote](const FString& Words) { OutNote += (OutNote.IsEmpty() ? TEXT("") : TEXT("; ")) + Words; };
	for (const PeakCore::TourChange& Change : Switch.Changes)
	{
		const FString What = Text(Change.What), Value = Text(Change.Value);
		if (Change.Hides())
		{
			int32 Parts = 0;
			for (TActorIterator<AActor> It(GetWorld()); It; ++It)
			{
				TInlineComponentArray<USceneComponent*> All(*It);
				for (USceneComponent* Part : All)
				{
					if (Part->GetName().StartsWith(Value) && !Part->bHiddenInGame)
					{
						Part->SetHiddenInGame(true);
						HiddenParts.Add(Part);
						++Parts;
					}
				}
			}
			Done += Parts > 0 ? 1 : 0;
			if (Parts == 0)
			{
				Note(TEXT("nothing is called ") + Value);
			}
			continue;
		}
		IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*What);
		if (!Variable)
		{
			Note(TEXT("this engine has no ") + What);
			continue;
		}
		const FString Before = Variable->GetString();
		if (PeakCore::SameValue(Plain(Before), Change.Value))
		{
			Note(What + TEXT(" is ") + Value + TEXT(" already"));
			continue;
		}
		Undo.Add({Variable, Before});
		Variable->Set(*Value, ECVF_SetByGameOverride);
		if (PeakCore::SameValue(Plain(Variable->GetString()), Change.Value))
		{
			++Done;
		}
		else
		{
			Note(What + TEXT(" stays at ") + Variable->GetString());
		}
	}
	return Done;
}

void APeakTour::TurnBack()
{
	for (int32 Index = Undo.Num() - 1; Index >= 0; --Index)
	{
		Undo[Index].Variable->Set(*Undo[Index].Value, ECVF_SetByGameOverride);
	}
	Undo.Reset();
	for (const TWeakObjectPtr<USceneComponent>& Part : HiddenParts)
	{
		if (Part.IsValid())
		{
			Part->SetHiddenInGame(false);
		}
	}
	HiddenParts.Reset();
}

bool APeakTour::BeginJob()
{
	using namespace PeakTourDetail;
	const FJob& Job = Jobs[JobIndex];
	SwitchNote.Reset();
	if (Job.Switch != INDEX_NONE)
	{
		const PeakCore::TourSwitch& Switch = Switches[static_cast<size_t>(Job.Switch)];
		const int32 Done = TurnOff(Switch, SwitchNote);
		if (Done == 0)
		{
			TurnBack();
			SwitchNote = TEXT("skipped: ") + SwitchNote;
			UE_LOG(LogPeakTour, Warning, TEXT("%s is %s"), *Text(Switch.Name), *SwitchNote);
			WriteRow(Job, SwitchNote, false);
			return false;
		}
	}
	const bool bSamePlace = JobIndex > 0 && Job.Kind == EKind::Switch && Jobs[JobIndex - 1].Kind == EKind::Switch && Jobs[JobIndex - 1].View == Job.View;
	if (Job.Kind == EKind::Fight)
	{
		PlaceFight(Job.Stop);
	}
	else if (!bSamePlace)
	{
		PlaceView(Views[Job.View]);
	}
	Stage = EStage::Hold;
	Frame = 0;
	Compiling = 0.0;
	Loading = PeakCore::QuietWait(HoldFrames, MostStreaming);
	return true;
}

void APeakTour::NextJob()
{
	while (++JobIndex < Jobs.Num())
	{
		if (BeginJob())
		{
			return;
		}
	}
	Finish(bMissedPicture ? 4 : 0, bMissedPicture ? TEXT("complete, but a picture is missing") : TEXT("complete"));
}

void APeakTour::Tick(float DeltaSeconds)
{
	using namespace PeakTourDetail;
	Super::Tick(DeltaSeconds);
	const double Real = FPlatformTime::Seconds();
	const double RealSeconds = LastTick > 0.0 ? Real - LastTick : 0.0;
	LastTick = Real;
	const bool bMeasures = Stage == EStage::Measure;
	uint64 GpuCycles = 0;
	while (GpuHistory.PopFrameCycles(GpuCycles) != FRHIGPUFrameTimeHistory::EResult::Empty)
	{
		if (bMeasures)
		{
			Samples.Gpu.push_back(FPlatformTime::ToMilliseconds64(GpuCycles));
		}
	}
	if (Stage == EStage::Over)
	{
		return;
	}
	const int32 Pending = StillCompiling();
	Compiling = Pending > 0 && Pending == LastPending ? Compiling + RealSeconds : 0.0;
	LastPending = Pending;
	Spent += Pending > 0 ? 0.0 : RealSeconds;
	if (Spent > MostSeconds || Compiling > MostCompiling)
	{
		Finish(3, Compiling > MostCompiling ? FString::Printf(TEXT("%d shaders or models do not get ready"), Pending) : FString(TEXT("it takes too long")));
		return;
	}
	if (Stage == EStage::Start)
	{
		const APeakGameMode* Game = Mode();
		if (!Game || !Game->City() || !Player())
		{
			if (Spent > 300.0)
			{
				Finish(2, TEXT("the game does not start"));
			}
		}
		else if (SetUp())
		{
			WriteTables();
			WriteAbout(TEXT("still running, or it broke off"));
			NextJob();
		}
		return;
	}

	const FJob& Job = Jobs[JobIndex];
	const bool bFight = Job.Kind == EKind::Fight;
	if (Stage == EStage::Hold || Job.Kind == EKind::Switch)
	{
		// The world does not wait, but its clock does: every run shows the same flames, and every switch exactly the same ones.
		GetWorld()->TimeSeconds = Job.Moment;
	}
	if (bFight && Stage != EStage::Hold)
	{
		DriveFight(DeltaSeconds);
	}
	++Frame;
	switch (Stage)
	{
	case EStage::Hold:
	{
		if (Pending > 0)
		{
			Loading = PeakCore::QuietWait(HoldFrames, MostStreaming);
			return;
		}
		if (Loading.Step(IStreamingManager::Get().GetNumWantingResources(), RealSeconds) == PeakCore::QuietWait::Result::Waiting)
		{
			return;
		}
		if (bFight)
		{
			GEngine->ForceGarbageCollection(true); // its long frame belongs to no fight
		}
		FMath::RandInit(Seed);
		FMath::SRandInit(Seed);
		Stage = EStage::Settle;
		Frame = 0;
		return;
	}
	case EStage::Settle:
		if (Pending > 0 && !bFight)
		{
			Stage = EStage::Hold; // something came into view that is not ready yet
			Loading = PeakCore::QuietWait(HoldFrames, MostStreaming);
			return;
		}
		if (Frame >= (bFight ? FightStart : SettleFrames))
		{
			Samples = FSamples();
			Stage = EStage::Measure;
			Frame = 0;
		}
		return;
	case EStage::Measure:
		Samples.Frame.push_back(RealSeconds * 1000.0);
		Samples.Game.push_back(FPlatformTime::ToMilliseconds(GGameThreadTime));
		Samples.Render.push_back(FPlatformTime::ToMilliseconds(GRenderThreadTime));
		Samples.Rhi.push_back(FPlatformTime::ToMilliseconds(GRHIThreadTime));
		if (Frame >= (bFight ? FightFrames : PictureFrames))
		{
			const FString Path = Folder / Job.Picture + TEXT(".png");
			IFileManager::Get().Delete(*Path); // of an earlier run into the same folder
			PictureBytes = 0;
			FScreenshotRequest::RequestScreenshot(Path, false, false);
			Stage = EStage::Shoot;
			Frame = 0;
		}
		return;
	case EStage::Shoot:
	{
		const int64 Bytes = IFileManager::Get().FileSize(*(Folder / Job.Picture + TEXT(".png")));
		const bool bWritten = Bytes > 0 && Bytes == PictureBytes;
		PictureBytes = Bytes;
		if (!bWritten && Frame < MostShootFrames)
		{
			return;
		}
		if (!bWritten)
		{
			bMissedPicture = true;
			Complain(TEXT("The engine did not save ") + Job.Picture);
		}
		EndJob();
		Stage = EStage::Rest;
		Frame = 0;
		return;
	}
	case EStage::Rest:
		if (Frame >= RestFrames)
		{
			NextJob();
		}
		return;
	default:
		return;
	}
}

void APeakTour::EndJob()
{
	const FJob& Job = Jobs[JobIndex];
	if (Job.Kind == EKind::Fight)
	{
		Player()->Intent = FPeakIntent();
	}
	WriteRow(Job, SwitchNote, true);
	WriteTables();
	TurnBack();
}

void APeakTour::WriteRow(const FJob& Job, const FString& Note, bool bMeasured)
{
	using namespace PeakTourDetail;
	using PeakCore::MeanOf;
	using PeakCore::Rounded;
	const PeakCore::FrameReport Report = PeakCore::ReportOf(Samples.Frame);
	std::vector<std::string> Numbers(NumberNames().size());
	std::string Picture;
	if (bMeasured)
	{
		const Peak::FVideoMemory Memory = Peak::VideoMemory();
		Numbers = {Rounded(Report.Average), Rounded(Report.Median), Rounded(Report.Worst1), Rounded(Report.Worst01), Rounded(Report.FrameMs, 2), Rounded(Report.LongestMs, 2),
			Rounded(MeanOf(Samples.Game), 2), Rounded(MeanOf(Samples.Render), 2), Rounded(MeanOf(Samples.Rhi), 2), Rounded(MeanOf(Samples.Gpu), 2), std::to_string(Report.Frames), Rounded(Memory.Used, 0), Rounded(Memory.Allowed, 0)};
		Picture = Plain(Job.Picture + TEXT(".png"));
		UE_LOG(LogPeakTour, Display, TEXT("%d of %d, %s: %.1f fps, worst 1 %% %.1f, GPU %.2f ms, %.0f MB on the card"), JobIndex + 1, Jobs.Num(), *Job.Picture, Report.Average, Report.Worst1, MeanOf(Samples.Gpu),
			Memory.Used);
	}
	if (Job.Kind == EKind::Picture)
	{
		PictureTable += PeakCore::CsvRow(Joined({Plain(Views[Job.View].Name)}, Numbers, {Rounded(Loading.Seconds()), Picture}));
	}
	else if (Job.Kind == EKind::Switch)
	{
		std::string Name = Job.Picture.EndsWith(TEXT("again")) ? "full again" : "full", Changes;
		if (Job.Switch != INDEX_NONE)
		{
			const PeakCore::TourSwitch& Switch = Switches[static_cast<size_t>(Job.Switch)];
			Name = Switch.Name;
			for (const PeakCore::TourChange& Change : Switch.Changes)
			{
				Changes += (Changes.empty() ? "" : ", ") + Change.What + " " + Change.Value;
			}
		}
		SwitchTable += PeakCore::CsvRow(Joined({Plain(Views[Job.View].Name), Name, Changes, Plain(Note)}, Numbers, {Picture}));
	}
	else
	{
		const double Standing = Report.Frames > 0 ? Samples.Guards / Report.Frames : 0.0;
		const std::string Fight = Layout().Way[static_cast<size_t>(Job.Stop)].Name, Level = PeakCore::QualityName(static_cast<PeakCore::QualityLevel>(LevelNow()));
		FightTable += PeakCore::CsvRow(Joined({Fight, Level, Rounded(FightFrames * FrameSeconds, 0), Rounded(Standing)}, Numbers, {Picture, Plain(SettingsNow())}));
	}
}

void APeakTour::WriteTables() const
{
	using namespace PeakTourDetail;
	SaveText(Folder / TEXT("tour.csv"), Text(PictureTable));
	SaveText(Folder / TEXT("switches.csv"), Text(SwitchTable));
	SaveText(Folder / TEXT("fight.csv"), Text(FightTable));
}

void APeakTour::WriteAbout(const FString& Result) const
{
	using namespace PeakTourDetail;
	const auto Value = [](const TCHAR* Name)
	{
		const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
		return Variable ? Variable->GetString() : FString(TEXT("unknown"));
	};
	int32 Wide = 0, High = 0;
	if (const APeakPlayerController* Hands = Controls())
	{
		Hands->GetViewportSize(Wide, High);
	}
	FTextureMemoryStats Memory;
	RHIGetTextureMemoryStats(Memory);
	const auto& Card = GRHIGlobals.GpuInfo;
	FString Page;
	const auto Say = [&Page](const TCHAR* Name, const FString& Words) { Page += FString::Printf(TEXT("%s: %s\n"), Name, *Words); };
	Say(TEXT("result"), Result);
	Say(TEXT("date"), FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M")));
	Say(TEXT("commit"), Commit.IsEmpty() ? FString(TEXT("unknown")) : Commit);
	Say(TEXT("engine"), FApp::GetBuildVersion());
	Say(TEXT("level"), ANSI_TO_TCHAR(PeakCore::QualityName(static_cast<PeakCore::QualityLevel>(LevelNow()))));
	Say(TEXT("resolution"), FString::Printf(TEXT("%d x %d"), Wide, High));
	Say(TEXT("graphics card"), Card.AdapterName);
	Say(TEXT("driver"), Card.AdapterUserDriverVersion + TEXT(" (") + Card.AdapterInternalDriverVersion + TEXT(", ") + Card.AdapterDriverDate + TEXT(")"));
	Say(TEXT("video memory"), FString::Printf(TEXT("%.1f GB"), FMath::Max(static_cast<double>(Memory.DedicatedVideoMemory), 0.0) / (1024.0 * 1024.0 * 1024.0)));
	Say(TEXT("hardware ray tracing"), FString::Printf(TEXT("the card %s, r.RayTracing %s, r.RayTracing.Enable %s, r.Lumen.HardwareRayTracing %s"),
		GRHIGlobals.RayTracing.Supported ? TEXT("can") : TEXT("cannot"), *Value(TEXT("r.RayTracing")), *Value(TEXT("r.RayTracing.Enable")), *Value(TEXT("r.Lumen.HardwareRayTracing"))));
	Say(TEXT("processor"), FPlatformMisc::GetCPUBrand());
	Say(TEXT("memory"), FString::Printf(TEXT("%.0f GB"), static_cast<double>(FPlatformMemory::GetConstants().TotalPhysical) / (1024.0 * 1024.0 * 1024.0)));
	Say(TEXT("in the pictures"), FString(bHud ? TEXT("HUD, ") : TEXT("no HUD, ")) + (bGun ? TEXT("gun, ") : TEXT("no gun, ")) + (bCrew ? TEXT("guards") : TEXT("no guards")));
	Say(TEXT("command line"), FCommandLine::Get());

	Page += TEXT("\n[engine settings]\n");
	for (const PeakCore::EngineSetting& Setting : PeakCore::EngineSettings)
	{
		Page += FString::Printf(TEXT("%s = %s\n"), ANSI_TO_TCHAR(Setting.Name), *Value(ANSI_TO_TCHAR(Setting.Name)));
	}
	Page += TEXT("\n[switches]\n");
	TSet<FString> Written;
	for (const PeakCore::TourSwitch& Switch : Switches)
	{
		for (const PeakCore::TourChange& Change : Switch.Changes)
		{
			const FString Name = Text(Change.What);
			if (!Change.Hides() && !Written.Contains(Name))
			{
				Written.Add(Name);
				Page += FString::Printf(TEXT("%s = %s\n"), *Name, *Value(*Name));
			}
		}
	}
	Page += TEXT("\n[problems of the tour]\n");
	for (const FString& Problem : Problems)
	{
		Page += Problem + TEXT("\n");
	}
	Page += TEXT("\n[warnings of the engine and the game]\n");
	if (const UPeakTourStart* Start = GetWorld()->GetSubsystem<UPeakTourStart>())
	{
		for (const FString& Warning : Start->Warnings())
		{
			Page += Warning + TEXT("\n");
		}
	}
	SaveText(Folder / TEXT("about.txt"), Page);
}

void APeakTour::Finish(int32 Code, const FString& Reason)
{
	Stage = EStage::Over;
	TurnBack(); // about.txt tells the values of the full picture
	UE_CLOG(Code == 0, LogPeakTour, Display, TEXT("The tour is %s: %s"), *Reason, *Folder);
	UE_CLOG(Code != 0, LogPeakTour, Error, TEXT("The tour ends with code %d: %s"), Code, *Reason);
	GLog->Flush();
	if (!Folder.IsEmpty())
	{
		WriteAbout(Reason);
	}
	// At once, because the code of an ordinary end is lost, and so that nothing of the tour gets into the saved settings.
	FPlatformMisc::RequestExitWithStatus(true, static_cast<uint8>(Code), TEXT("PeakTour"));
}

void APeakTour::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Stage != EStage::Over && !Folder.IsEmpty())
	{
		WriteAbout(TEXT("the window was closed"));
	}
	Super::EndPlay(EndPlayReason);
}
