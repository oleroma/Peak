#include "PeakSound.h"

#include "Async/Async.h"
#include "Async/ParallelFor.h"
#include "AudioMixerBlueprintLibrary.h"
#include "CollisionQueryParams.h"
#include "Components/AudioComponent.h"
#include "Core/CityLayout.h"
#include "Core/Skyline.h"
#include "Core/SoundPlaces.h"
#include "Core/WavFile.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PeakCity.h"
#include "PeakGameMode.h"
#include "PeakTypes.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"
#include "SubmixEffects/AudioMixerSubmixEffectDynamicsProcessor.h"

using namespace PeakCore;

static TAutoConsoleVariable<int32> CVarPeakVoices(TEXT("peak.Voices"), 1, TEXT("0 keeps the crew silent: they still fight, but nobody calls out."));
static TAutoConsoleVariable<float> CVarPeakEcho(TEXT("peak.Echo"), 1.0f, TEXT("How loud the rooms answer: 0 none, 1 about as in such a room."));
static TAutoConsoleVariable<int32> CVarPeakMaster(TEXT("peak.Master"), 1, TEXT("0 leaves out the compressor and limiter behind all sounds. Read when the game starts."));
static TAutoConsoleVariable<float> CVarPeakMasterThreshold(TEXT("peak.MasterThreshold"), static_cast<float>(MasterBus::ThresholdDb), TEXT("From how many dB on the compressor presses. Read when the game starts, as the next three."));
static TAutoConsoleVariable<float> CVarPeakMasterAttack(TEXT("peak.MasterAttack"), static_cast<float>(MasterBus::AttackMs), TEXT("How many ms the compressor takes to press."));
static TAutoConsoleVariable<float> CVarPeakMasterGain(TEXT("peak.MasterGain"), static_cast<float>(MasterBus::GainDb), TEXT("dB on everything after the compressor, before the limiter."));
static TAutoConsoleVariable<float> CVarPeakMasterCeiling(TEXT("peak.MasterCeiling"), static_cast<float>(MasterBus::CeilingDb), TEXT("From how many dB on the limiter holds everything."));
static TAutoConsoleVariable<int32> CVarPeakSoundSpace(TEXT("peak.SoundSpace"), 1, TEXT("Who puts a sound at its place: 1 the engine, 2 the game itself in stereo when the sound starts, 0 nobody, only its distance counts. Read when the game starts."));
static TAutoConsoleVariable<int32> CVarPeakSoundLog(TEXT("peak.SoundLog"), 0, TEXT("1 writes every shot into the log, with where the engine's ear is."));
static TAutoConsoleVariable<float> CVarPeakAir(TEXT("peak.Air"), 1.0f, TEXT("How loud wind and the burning city are."));
static TAutoConsoleVariable<float> CVarPeakOtherFight(TEXT("peak.OtherFight"), -1.0f, TEXT("How hard the company's guards and the invaders fight elsewhere, 0 to 10. Below 0: as the story has it."));

namespace PeakSoundLimits
{
constexpr int32 VoiceCount = 20; // with the rooms and beds below 32, more than which the engine does not play by itself
constexpr int32 RoomVoiceCount = 8;
constexpr double Late = 0.25;         // seconds after which a room's answer comes too late to belong to its sound
constexpr double KeepAnswers = 40.0;  // seconds a room's answer is kept unused
constexpr double RoomLevel = 0.62;    // of what Echo.h computes: people and things in a room swallow some of it
constexpr double GunRoom = 1.5;       // a shot wakes everything that can ring
constexpr double RoomReach = 0.45;    // the room falls off with distance so much slower than the sound itself, in dB per dB
constexpr float InnerRadius = 250.0f;
constexpr float FalloffDistance = 9000.0f;
constexpr float FarFalloffDistance = 40000.0f;
constexpr double SilenceDb = -60.0; // at the end of either
constexpr double Reach = InnerRadius + FalloffDistance;
constexpr double HeadHeight = 160.0;
constexpr double Beside = 110.0; // closer than this there is no room for a wall
constexpr double AtTheEar = 200.0;
constexpr double Clearance = 30.0;
constexpr double Doorway = 90.0; // how far to the side the ear tries to look round a corner
constexpr double ListenEvery = 0.25; // seconds between two looks at the same long sound
constexpr double ProbeEvery = 0.05;
constexpr double GroundReach = 4000.0; // further away nobody can tell a carpet from concrete
constexpr double PassReach = 450.0;
constexpr float CreepingVolume = 0.15f; // Step tells how somebody walks by its volume alone: crouched stays below
constexpr float RunningVolume = 0.38f;  // walking upright is 0.32, sprinting 0.6
constexpr double PeakWindow = 0.05;
// How little walls take from the volume of each, see MuffleThrough.
constexpr double ShoutCarry = 0.2;
constexpr double GunCarry = 0.4;
constexpr double BuildingCarry = 0.8; // the concrete itself moves
constexpr double GoesOn = 6.5; // of the other fight, see FightStage
constexpr float MusicVolume = 0.55f;
}

APeakSound::APeakSound()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void APeakSound::BeginPlay()
{
	Super::BeginPlay();
	LoadRecordings();
	const std::vector<std::function<void()>> Work = Bank.Plan();
	ParallelFor(static_cast<int32>(Work.size()), [&Work](int32 Index) { Work[static_cast<size_t>(Index)](); });

	const auto MakeFalloff = [this](float Distance)
	{
		USoundAttenuation* Made = NewObject<USoundAttenuation>(this);
		Made->Attenuation.bAttenuate = true;
		Made->Attenuation.bSpatialize = true;
		Made->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		Made->Attenuation.dBAttenuationAtMax = static_cast<float>(PeakSoundLimits::SilenceDb);
		Made->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
		Made->Attenuation.AttenuationShapeExtents = FVector(PeakSoundLimits::InnerRadius);
		Made->Attenuation.FalloffDistance = Distance;
		return Made;
	};
	Falloff = MakeFalloff(PeakSoundLimits::FalloffDistance);
	FarFalloff = MakeFalloff(PeakSoundLimits::FarFalloffDistance);

	SoundSpace = CVarPeakSoundSpace.GetValueOnGameThread();
	MakeMaster();
	for (int32 Index = 0; Index < PeakSoundLimits::VoiceCount; ++Index)
	{
		Voices.Add(MakeVoice(SoundSpace == 2 ? 2 : 1));
	}
	// Shots cannot wait for their echo: two of each gun are made now for every kind of room.
	for (const SoundBank::Clips& Shots : Bank.Shots)
	{
		for (int32 Room = 0; Room < SoundBank::Rooms; ++Room)
		{
			FindAnswer(Shots[0], Room);
			FindAnswer(Shots[1], Room);
		}
	}
	for (int32 Index = 0; Index < PeakSoundLimits::RoomVoiceCount; ++Index)
	{
		RoomVoices.Add(MakeVoice(2));
	}
	const std::vector<int16_t>* const Loops[BedCount] = {&Bank.Music, &Bank.WindPair, &Bank.CityPair, &Bank.Fire, &Bank.Hum, &Bank.Tinnitus};
	for (int32 Index = 0; Index < BedCount; ++Index)
	{
		Beds[Index].Voice = MakeVoice(IsStereo(static_cast<EBed>(Index)) ? 2 : 1);
		Beds[Index].Loop = Loops[Index];
	}

	const APeakGameMode* Game = APeakGameMode::Get(this);
	if (Game && Game->City())
	{
		Paths = MakeUnique<SoundPaths<NavNode>>(Game->City()->Layout().Nodes);
		for (const Block& Piece : Game->City()->Layout().Blocks)
		{
			// Ceiling tubes, not windows, screens or lamps in signs.
			const bool bTube = Piece.Material == Surface::Light && Piece.Half.z < 5.0
				&& FMath::Max(Piece.Half.x, Piece.Half.y) > 50.0 && FMath::Min(Piece.Half.x, Piece.Half.y) > 8.0;
			if (bTube && Piece.When != Moment::Before)
			{
				LampSpots.Add(Peak::ToUnreal(Piece.Box.Origin));
			}
		}
	}
}

void APeakSound::EndPlay(const EEndPlayReason::Type Reason)
{
	for (TFuture<void>& Work : Folding)
	{
		Work.Wait();
	}
	Folding.Reset();
	for (USubmixEffectDynamicsProcessorPreset* Effect : Master)
	{
		UAudioMixerBlueprintLibrary::RemoveMasterSubmixEffect(this, Effect); // the engine keeps its sound over a change of map
	}
	Master.Reset();
	Super::EndPlay(Reason);
}

void APeakSound::LoadRecordings()
{
	const int Count = Bank.Load([](const std::string& Name) -> Synth::Clip
	{
		TArray<uint8> Bytes;
		const FString Path = FPaths::ProjectContentDir() / TEXT("Sounds") / FString(Name.c_str()) + TEXT(".wav");
		if (!FPaths::FileExists(Path) || !FFileHelper::LoadFileToArray(Bytes, *Path))
		{
			return {};
		}
		return ReadWav(Bytes.GetData(), static_cast<size_t>(Bytes.Num()), Synth::Rate);
	});
	UE_LOG(LogTemp, Display, TEXT("Peak: %d recorded sounds."), Count);
}

void APeakSound::MakeMaster()
{
	if (CVarPeakMaster.GetValueOnGameThread() == 0)
	{
		return;
	}
	const auto Add = [this](const FSubmixEffectDynamicsProcessorSettings& Settings)
	{
		USubmixEffectDynamicsProcessorPreset* Effect = NewObject<USubmixEffectDynamicsProcessorPreset>(this);
		Effect->Settings = Settings; // it starts from these, whatever SetSettings has said before
		UAudioMixerBlueprintLibrary::AddMasterSubmixEffect(this, Effect);
		Effect->SetSettings(Settings);
		Master.Add(Effect);
	};
	FSubmixEffectDynamicsProcessorSettings Press;
	Press.DynamicsProcessorType = ESubmixEffectDynamicsProcessorType::Compressor;
	Press.LinkMode = ESubmixEffectDynamicsChannelLinkMode::Peak; // both ears together, or a shot on the left would pull the room over
	Press.PeakMode = ESubmixEffectDynamicsPeakMode::Peak;
	Press.InputGainDb = 0.0f;
	Press.ThresholdDb = CVarPeakMasterThreshold.GetValueOnGameThread();
	Press.Ratio = static_cast<float>(MasterBus::Ratio);
	Press.KneeBandwidthDb = static_cast<float>(MasterBus::KneeDb);
	Press.LookAheadMsec = static_cast<float>(MasterBus::LookAheadMs);
	Press.AttackTimeMsec = CVarPeakMasterAttack.GetValueOnGameThread();
	Press.ReleaseTimeMsec = static_cast<float>(MasterBus::ReleaseMs);
	Press.OutputGainDb = CVarPeakMasterGain.GetValueOnGameThread();
	Add(Press);
	FSubmixEffectDynamicsProcessorSettings Top = Press;
	Top.DynamicsProcessorType = ESubmixEffectDynamicsProcessorType::Limiter;
	Top.ThresholdDb = CVarPeakMasterCeiling.GetValueOnGameThread();
	Top.KneeBandwidthDb = 0.0f;
	Top.AttackTimeMsec = static_cast<float>(MasterBus::CeilingAttackMs);
	Top.ReleaseTimeMsec = static_cast<float>(MasterBus::CeilingReleaseMs);
	Top.OutputGainDb = 0.0f;
	Add(Top);
}

APeakSound::FVoice APeakSound::MakeVoice(int32 Channels)
{
	FVoice Voice;
	Voice.Wave = NewObject<USoundWaveProcedural>(this);
	Voice.Wave->SetSampleRate(Synth::Rate);
	Voice.Wave->NumChannels = Channels;
	Voice.Wave->Duration = INDEFINITELY_LOOPING_DURATION;
	Voice.Wave->bLooping = false;
	Waves.Add(Voice.Wave);

	Voice.Speaker = NewObject<UAudioComponent>(this);
	Voice.Speaker->SetupAttachment(RootComponent);
	Voice.Speaker->bAutoActivate = false;
	Voice.Speaker->bAutoDestroy = false;
	Voice.Speaker->AttenuationSettings = Falloff;
	Voice.Speaker->SetLowPassFilterEnabled(true);
	Voice.Speaker->RegisterComponent();
	Voice.Speaker->SetSound(Voice.Wave);
	return Voice;
}

void APeakSound::Queue(USoundWaveProcedural& Wave, const std::vector<int16_t>& Clip)
{
	Wave.QueueAudio(reinterpret_cast<const uint8*>(Clip.data()), static_cast<int32>(Clip.size() * sizeof(int16)));
}

FVector APeakSound::EarLocation() const
{
	FVector Ear = FVector::ZeroVector;
	FRotator Facing = FRotator::ZeroRotator;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		Player->GetPlayerViewPoint(Ear, Facing);
	}
	return Ear;
}

double APeakSound::SideOf(const FNoise& Heard) const
{
	FVector Ear = FVector::ZeroVector;
	FRotator Facing = FRotator::ZeroRotator;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		Player->GetPlayerViewPoint(Ear, Facing);
	}
	const FVector Way = Heard.Place() - Ear;
	// Close by it is in both ears, whatever way one looks.
	return Heard.bInSpace ? FVector::DotProduct(Way.GetSafeNormal(), FRotationMatrix(Facing).GetUnitAxis(EAxis::Y)) * Ramp(Way.Size(), 30.0, 150.0) : 0.0;
}

double APeakSound::DistanceGain(const FNoise& Heard, const FVector& Ear) const
{
	if (!Heard.bInSpace)
	{
		return 1.0;
	}
	const double Beyond = FVector::Dist(Heard.Place(), Ear) - PeakSoundLimits::InnerRadius;
	const double Share = Beyond / (Heard.bFar ? PeakSoundLimits::FarFalloffDistance : PeakSoundLimits::FalloffDistance);
	return Share >= 1.0 ? 0.0 : FMath::Pow(10.0, FMath::Max(Share, 0.0) * PeakSoundLimits::SilenceDb / 20.0);
}

double APeakSound::TraceWall(const FVector& Ear, const FVector& Source)
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PeakHearing), false);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->GetPawn())
	{
		Params.AddIgnoredActor(Player->GetPawn());
	}
	// It stops short, or a muzzle that touches the wall behind it would count as hidden.
	const FVector Towards = (Source - Ear).GetSafeNormal();
	const FVector End = Source - Towards * PeakSoundLimits::Clearance;
	double Hidden = 0.0;
	if (GetWorld()->LineTraceTestByChannel(Ear, End, ECC_Visibility, Params))
	{
		// Through a door or round a corner most of it still arrives. Two more looks, one from each side of the head.
		Hidden = 1.0;
		const FVector Side = FVector::CrossProduct(Towards, FVector::UpVector).GetSafeNormal() * PeakSoundLimits::Doorway;
		for (const FVector& Aside : {Ear + Side, Ear - Side})
		{
			if (!GetWorld()->LineTraceTestByChannel(Ear, Aside, ECC_Visibility, Params)
				&& !GetWorld()->LineTraceTestByChannel(Aside, End, ECC_Visibility, Params))
			{
				Hidden = 0.45;
				break;
			}
		}
	}

	FKnownWall& Known = KnownWalls[NextKnownWall];
	NextKnownWall = (NextKnownWall + 1) % static_cast<int32>(UE_ARRAY_COUNT(KnownWalls));
	Known.Ear = Ear;
	Known.Source = Source;
	Known.Time = GetWorld()->GetTimeSeconds();
	Known.Hidden = Hidden;
	return Hidden;
}

double APeakSound::HiddenBy(const FVector& Ear, const FVector& Source, double Floors, bool bStep)
{
	if (FVector::DistSquared(Ear, Source) < FMath::Square(PeakSoundLimits::Beside))
	{
		return 0.0; // the player's own steps and shots
	}
	if (bStep && Floors > 1.5)
	{
		return 1.0; // a squad two floors down would use up all the traces to learn what is known anyway
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const auto Nearest = [&](double Within, double MaxAge) -> const FKnownWall*
	{
		const FKnownWall* Best = nullptr;
		double BestGap = Within;
		for (const FKnownWall& Known : KnownWalls)
		{
			const double Gap = FVector::Dist(Known.Source, Source) + FVector::Dist(Known.Ear, Ear);
			if (Now - Known.Time < MaxAge && Gap < BestGap)
			{
				BestGap = Gap;
				Best = &Known;
			}
		}
		return Best;
	};
	if (const FKnownWall* Known = Nearest(120.0, 0.3))
	{
		return Known->Hidden;
	}
	if (Traces.Take(Now, bStep ? 1.0 : 0.0))
	{
		return TraceWall(Ear, Source);
	}
	const FKnownWall* Known = Nearest(500.0, 1.5);
	return Known ? Known->Hidden : Floors > 0.5 ? 1.0 : 0.0;
}

Muffle APeakSound::Listen(FNoise& Heard, double Lift, bool bStep)
{
	const FVector Ear = EarLocation(), Source = Heard.At + FVector(0.0, 0.0, Lift);
	const double Floors = FloorsApart(Ear.Z, Source.Z, CityLayout::StoreyHeight);
	const double Hidden = HiddenBy(Ear, Source, Floors, bStep);
	Heard.bAround = false;
	Muffle Way = MuffleBehind(Floors, Hidden, Heard.Carry);
	if (Hidden >= 1.0)
	{
		Way = ListenAround(Heard, Ear, Source, Way);
	}
	Way.CutoffHz = FMath::Min(Way.CutoffHz, CutoffAfter(FVector::Dist(Ear, Heard.Place()) / 100.0));
	return Way;
}

Muffle APeakSound::ListenAround(FNoise& Heard, const FVector& Ear, const FVector& Source, const Muffle& Through)
{
	const double Falling = Heard.bFar ? PeakSoundLimits::FarFalloffDistance : PeakSoundLimits::FalloffDistance;
	if (!Paths || FVector::DistSquared(Ear, Source) > FMath::Square(SoundPaths<NavNode>::Reach))
	{
		return Through;
	}
	const FVector ToFeet(0.0, 0.0, PeakSoundLimits::HeadHeight);
	Paths->Listen(Peak::ToCore(Ear - ToFeet));
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const SoundWay Way = Paths->From(Peak::ToCore(Source - ToFeet), [&](const Vec3& Point) -> int
	{
		if (!WayTraces.Take(GetWorld()->GetTimeSeconds()))
		{
			return 0;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(PeakOpening), false);
		if (Player && Player->GetPawn())
		{
			Params.AddIgnoredActor(Player->GetPawn());
		}
		return GetWorld()->LineTraceTestByChannel(Ear, Peak::ToUnreal(Point), ECC_Visibility, Params) ? -1 : 1;
	});
	const HeardFrom Best = HearBehind(Peak::ToCore(Ear), Peak::ToCore(Source), Through, Way, Heard.Carry, Falling);
	Heard.bAround = Best.Around;
	Heard.Opening = Peak::ToUnreal(Best.At);
	return Best.Left;
}

const Synth::Clip& APeakSound::Pick(const SoundBank::Clips& Kinds)
{
	// Hearing the same step twice in a row is what gives a machine away.
	const int32 Count = static_cast<int32>(Kinds.size());
	LastPick = Count > 1 ? (LastPick + FMath::RandRange(1, Count - 1)) % Count : 0;
	return Kinds[static_cast<size_t>(LastPick)];
}

void APeakSound::AddRoom(FNoise& Heard, double Gain) const
{
	Heard.Room = static_cast<int32>(bEarInShaft || IsInShaft(Heard.At) ? RoomKind::Shaft : Probe.Kind());
	Heard.RoomGain = Gain;
}

APeakSound::FAnswerPtr APeakSound::FindAnswer(const Synth::Clip& Clip, int32 Room)
{
	const TPair<const Synth::Clip*, int32> Key(&Clip, Room);
	FAnswerPtr& Kept = Answers.FindOrAdd(Key);
	if (!Kept)
	{
		Kept = MakeShared<FAnswer, ESPMode::ThreadSafe>();
		const FAnswerPtr Made = Kept;
		const RoomAnswer* Around = &Bank.Answers[Room];
		Folding.Add(Async(EAsyncExecution::ThreadPool, [Made, Around, Dry = &Clip]()
		{
			Made->Sound = Echo::Fold(*Dry, *Around);
			Made->bReady.store(true, std::memory_order_release);
		}));
	}
	Kept->UsedAt = GetWorld()->GetTimeSeconds();
	return Kept;
}

void APeakSound::Answer(const Synth::Clip& Clip, const FNoise& Heard, const Muffle& Way)
{
	if (Heard.Room < 0 || Heard.Room >= SoundBank::Rooms || CVarPeakEcho.GetValueOnGameThread() <= 0.0f)
	{
		return;
	}
	const FAnswerPtr Found = FindAnswer(Heard.Rings ? *Heard.Rings : Clip, Heard.Room);
	if (Found->bReady.load(std::memory_order_acquire))
	{
		PlayAnswer(*Found, Heard, Way);
		return;
	}
	Awaited.Add({Found, Heard, Way, GetWorld()->GetTimeSeconds()});
}

void APeakSound::PlayAnswer(const FAnswer& Made, const FNoise& Heard, const Muffle& Way)
{
	if (Made.Sound.Samples.empty())
	{
		return;
	}
	FNoise Around = Heard;
	Around.Room = INDEX_NONE;
	Around.Speaker = 0;
	Around.bInSpace = false;
	Around.bFixedWay = true;
	const double Near = DistanceGain(Heard, EarLocation());
	Around.Volume = static_cast<float>(Heard.Volume * FMath::Pow(Near, PeakSoundLimits::RoomReach) * Heard.RoomGain * Made.Sound.Gain
		* PeakSoundLimits::RoomLevel * CVarPeakEcho.GetValueOnGameThread());
	// Nobody would hear it, and there are few voices for it.
	if (Around.Volume * Way.Volume < 0.002f)
	{
		return;
	}
	TArray<VoiceUse, TInlineAllocator<PeakSoundLimits::RoomVoiceCount>> Uses;
	for (const FVoice& Voice : RoomVoices)
	{
		Uses.Add(Voice.Use);
	}
	const int32 Best = PickVoice(Uses.GetData(), Uses.Num(), GetWorld()->GetTimeSeconds(), Heard.Kind);
	if (RoomVoices.IsValidIndex(Best))
	{
		Play(RoomVoices[Best], Made.Sound.Samples, Around, Way);
	}
}

void APeakSound::UpdateAnswers()
{
	const double Now = GetWorld()->GetTimeSeconds();
	Folding.RemoveAll([](const TFuture<void>& Work) { return Work.IsReady(); });
	for (int32 Index = Awaited.Num() - 1; Index >= 0; --Index)
	{
		const bool bReady = Awaited[Index].Answer->bReady.load(std::memory_order_acquire);
		if (!bReady && Now - Awaited[Index].AskedAt < PeakSoundLimits::Late)
		{
			continue;
		}
		const FAwaited Arrived = Awaited[Index];
		Awaited.RemoveAtSwap(Index);
		if (bReady)
		{
			PlayAnswer(*Arrived.Answer, Arrived.Heard, Arrived.Way);
		}
	}
	const auto IsShot = [this](const Synth::Clip* Clip)
	{
		for (const SoundBank::Clips& Shots : Bank.Shots)
		{
			if (Clip == &Shots[0] || Clip == &Shots[1])
			{
				return true;
			}
		}
		return false;
	};
	for (auto Kept = Answers.CreateIterator(); Kept; ++Kept)
	{
		if (Kept.Value()->bReady.load(std::memory_order_acquire) && Now - Kept.Value()->UsedAt > PeakSoundLimits::KeepAnswers && !IsShot(Kept.Key().Key))
		{
			Kept.RemoveCurrent();
		}
	}
}

void APeakSound::Play(FVoice& Voice, const std::vector<int16_t>& Clip, const FNoise& Heard, const Muffle& Way)
{
	if (Clip.empty())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	Voice.Speaker->Stop();
	Voice.Wave->ResetAudio();
	Queue(*Voice.Wave, Clip);

	const size_t Channels = static_cast<size_t>(Voice.Wave->NumChannels), Window = static_cast<size_t>(PeakSoundLimits::PeakWindow * Synth::Rate) * Channels;
	Voice.Peaks.Reset();
	for (size_t Start = 0; Start < Clip.size(); Start += Window)
	{
		int32 Top = 0;
		for (size_t Index = Start; Index < FMath::Min(Start + Window, Clip.size()); ++Index)
		{
			Top = FMath::Max(Top, FMath::Abs(static_cast<int32>(Clip[Index])));
		}
		Voice.Peaks.Add(static_cast<float>(Top) / 32768.0f);
	}

	Voice.Heard = Heard;
	Voice.Way = Way;
	Voice.Wanted = Way;
	Voice.StartedAt = Now;
	Voice.NextListen = Now + PeakSoundLimits::ListenEvery;
	Voice.Use.Kind = Heard.Kind;
	Voice.Use.EndsAt = Now + static_cast<double>(Clip.size() / Channels) / Synth::Rate / Heard.Pitch + 0.2;
	const bool bByEngine = Heard.bInSpace && SoundSpace == 1;
	Voice.Speaker->bAllowSpatialization = bByEngine;
	Voice.Speaker->AttenuationSettings = !bByEngine ? nullptr : Heard.bFar ? FarFalloff.Get() : Falloff.Get();
	Voice.Place = Heard.Place();
	Voice.Speaker->SetWorldLocation(Voice.Place);
	Voice.Speaker->SetPitchMultiplier(Heard.Pitch);
	Mix(0.0f); // before it starts, or its first moment would come on top of all the others
	Voice.Speaker->Play();
}

void APeakSound::PlayFree(const Synth::Clip& Clip, const FNoise& Heard, const Muffle& Way)
{
	if (Heard.Kind == SoundKind::Shot)
	{
		const FVector Ear = EarLocation();
		const double Loud = Heard.Volume * Way.Volume * DistanceGain(Heard, Ear);
		Duck.Push(Loud * Ramp(Way.CutoffHz, 900.0, 6000.0));
		if (FVector::DistSquared(Ear, Heard.At) < FMath::Square(3.0 * PeakSoundLimits::AtTheEar))
		{
			Ears.Blast(Loud, Probe.Kind());
		}
		Place.Hush();
		if (Fight.Strength < PeakSoundLimits::GoesOn)
		{
			Others.Pause(9.0); // our own fight is alone, until theirs is too big to care
		}
	}
	TArray<VoiceUse, TInlineAllocator<PeakSoundLimits::VoiceCount>> Uses;
	for (const FVoice& Voice : Voices)
	{
		Uses.Add(Voice.Use);
	}
	const int32 Best = PickVoice(Uses.GetData(), Uses.Num(), GetWorld()->GetTimeSeconds(), Heard.Kind);
	if (Voices.IsValidIndex(Best))
	{
		Play(Voices[Best], SoundSpace == 2 ? Echo::Pan(Clip, SideOf(Heard)) : Clip, Heard, Way);
		if (Heard.Kind == SoundKind::Shot && CVarPeakSoundLog.GetValueOnGameThread() != 0)
		{
			FVector Listener = FVector::ZeroVector, Front = FVector::ForwardVector, Right = FVector::RightVector;
			if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
			{
				Player->GetAudioListenerPosition(Listener, Front, Right);
			}
			UE_LOG(LogTemp, Display, TEXT("Peak: shot %.1f m from the ear, engine's ear %.1f m from ours, volume %.3f, %.0f Hz, playing %d, virtual %d."),
				FVector::Dist(Heard.Place(), EarLocation()) / 100.0, FVector::Dist(Listener, EarLocation()) / 100.0, Voices[Best].Speaker->VolumeMultiplier,
				Way.CutoffHz, Voices[Best].Speaker->IsPlaying() ? 1 : 0, Voices[Best].Speaker->IsVirtualized() ? 1 : 0);
		}
	}
	Answer(Clip, Heard, Way);
}

void APeakSound::PlayLater(double Delay, const Synth::Clip& Clip, const FNoise& Heard, const Muffle& Way)
{
	if (Delay < 0.02)
	{
		PlayFree(Clip, Heard, Way);
		return;
	}
	FLater Next;
	Next.Time = GetWorld()->GetTimeSeconds() + Delay;
	Next.Sound = &Clip;
	Next.Heard = Heard;
	Next.Way = Way;
	Coming.Add(Next);
}

void APeakSound::ListenAgain()
{
	const double Now = GetWorld()->GetTimeSeconds();
	FVoice* Next = nullptr;
	const auto Consider = [&](FVoice& Voice)
	{
		if (!Voice.Heard.bFixedWay && Voice.NextListen <= Now && (!Next || Voice.NextListen < Next->NextListen))
		{
			Next = &Voice;
		}
	};
	for (FBed& Bed : Beds)
	{
		if (Bed.bPlaying)
		{
			Consider(Bed.Voice);
		}
	}
	for (FVoice& Voice : Voices)
	{
		// Steps and shots are over before it would matter, and the ringing is in the player's own ears.
		if ((Voice.Use.Kind == SoundKind::Voice || Voice.Use.Kind == SoundKind::Ambience) && Voice.Use.EndsAt > Now)
		{
			Consider(Voice);
		}
	}
	// New sounds come first, so some traces stay in reserve for them.
	if (!Next || !Traces.Take(Now, 2.0))
	{
		return;
	}
	Next->NextListen = Now + PeakSoundLimits::ListenEvery;
	Next->Wanted = Listen(Next->Heard);
}

void APeakSound::Mix(float DeltaSeconds)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Ear = EarLocation();
	double Sum = 0.0;
	TArray<TPair<FVoice*, double>, TInlineAllocator<PeakSoundLimits::VoiceCount + PeakSoundLimits::RoomVoiceCount + BedCount>> Playing;
	const auto Include = [&](FVoice& Voice)
	{
		const SoundKind Kind = Voice.Use.Kind;
		const bool bInside = Kind == SoundKind::Ringing || Kind == SoundKind::Body;
		Voice.Way.Volume = FMath::FInterpTo(Voice.Way.Volume, Voice.Wanted.Volume, DeltaSeconds, 7.0);
		Voice.Way.CutoffHz = FMath::FInterpTo(Voice.Way.CutoffHz, Voice.Wanted.CutoffHz, DeltaSeconds, 7.0);
		if (!Voice.Heard.bFixedWay && !Voice.Place.Equals(Voice.Heard.Place(), 5.0))
		{
			// The player has moved on and hears it through another door now.
			Voice.Place = FMath::VInterpTo(Voice.Place, Voice.Heard.Place(), DeltaSeconds, 6.0f);
			Voice.Speaker->SetWorldLocation(Voice.Place);
		}
		const double Pushed = Kind == SoundKind::Shot || bInside ? 1.0 : Kind == SoundKind::Voice ? FMath::Sqrt(Duck.Gain()) : Duck.Gain();
		const double Volume = Voice.Heard.Volume * Voice.Way.Volume * Pushed;
		// This window and the next, since the frame ends somewhere between.
		const int32 Window = FMath::FloorToInt32((Now - Voice.StartedAt) * Voice.Heard.Pitch / PeakSoundLimits::PeakWindow);
		double Top = 0.0;
		for (int32 Index = FMath::Max(Window - 1, 0); Index <= Window + 1; ++Index)
		{
			Top = FMath::Max(Top, Voice.Peaks.IsValidIndex(Index) ? static_cast<double>(Voice.Peaks[Index]) : 0.0);
		}
		Sum += Volume * DistanceGain(Voice.Heard, Ear) * Top;
		Playing.Emplace(&Voice, SoundSpace == 1 ? Volume : Volume * DistanceGain(Voice.Heard, Ear)); // the engine knows the way itself

		const double Deaf = bInside ? Muffle::OpenHz : Kind == SoundKind::Shot ? FMath::Max(Ears.CutoffHz(), 6000.0) : Ears.CutoffHz();
		Voice.Speaker->SetLowPassFilterFrequency(static_cast<float>(FMath::Min(Voice.Way.CutoffHz, Deaf)));
	};
	for (FVoice& Voice : Voices)
	{
		if (Voice.Use.EndsAt > Now)
		{
			Include(Voice);
		}
	}
	for (FVoice& Voice : RoomVoices)
	{
		if (Voice.Use.EndsAt > Now)
		{
			Include(Voice);
		}
	}
	for (FBed& Bed : Beds)
	{
		if (Bed.bPlaying)
		{
			Bed.Voice.StartedAt = Now; // its loudness does not change: one window stands for all
			Include(Bed.Voice);
		}
	}
	const double Safe = SafeGain(Master.Num() > 0 ? Sum * MasterBus::Headroom : Sum);
	Limit = Safe < Limit ? Safe : FMath::FInterpTo(Limit, Safe, DeltaSeconds, 5.0);
	for (const TPair<FVoice*, double>& Entry : Playing)
	{
		Entry.Key->Speaker->SetVolumeMultiplier(static_cast<float>(Entry.Value * Limit));
	}
}

void APeakSound::StopBed(FBed& Bed)
{
	Bed.Level = 0.0f;
	if (Bed.bPlaying)
	{
		Bed.bPlaying = false;
		Bed.Voice.Speaker->Stop();
		Bed.Voice.Wave->ResetAudio();
	}
}

void APeakSound::UpdateBed(EBed Which, const FVector& At, float Level, float DeltaSeconds)
{
	FBed& Bed = Beds[Which];
	if (!Bed.Loop || Bed.Loop->empty())
	{
		return;
	}
	const bool bFollows = IsAroundEar(Which); // it has no place of its own
	// Another fire or lamp is nearer now. The old one fades first, or it would jump across the room.
	const bool bElsewhere = Bed.bPlaying && !bFollows && FVector::DistSquared(Bed.Voice.Heard.At, At) > 100.0;
	Bed.Level = FMath::FInterpConstantTo(Bed.Level, bElsewhere ? 0.0f : Level, DeltaSeconds, 0.6f);
	if (Bed.Level < 0.002f)
	{
		StopBed(Bed);
		return;
	}
	const int32 LoopBytes = static_cast<int32>(Bed.Loop->size() * sizeof(int16));
	if (!Bed.bPlaying)
	{
		FNoise Heard;
		Heard.Kind = Which == RingBed ? SoundKind::Ringing : SoundKind::Ambience;
		Heard.At = At;
		Heard.Volume = Bed.Level;
		Heard.Carry = Which == MusicBed ? PeakSoundLimits::ShoutCarry : 0.0;
		Heard.bInSpace = !bFollows;
		Heard.bFixedWay = bFollows;
		Bed.bPlaying = true;
		const Muffle Way = bFollows ? Muffle() : Listen(Heard);
		Play(Bed.Voice, *Bed.Loop, Heard, Way);
		// One window with the loudest point of all.
		float Top = 0.0f;
		for (const float Value : Bed.Voice.Peaks)
		{
			Top = FMath::Max(Top, Value);
		}
		Bed.Voice.Peaks.Reset();
		Bed.Voice.Peaks.Add(Top);
	}
	else if (Bed.Voice.Wave->GetAvailableAudioByteCount() < LoopBytes / 2)
	{
		Queue(*Bed.Voice.Wave, *Bed.Loop);
	}
	Bed.Voice.Heard.Volume = Bed.Level;
	if (bFollows)
	{
		Bed.Voice.Heard.At = At;
		Bed.Voice.Speaker->SetWorldLocation(At);
	}
}

void APeakSound::ProbeRoom()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Now < NextProbe || !Player)
	{
		return;
	}
	NextProbe = Now + PeakSoundLimits::ProbeEvery;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PeakRoom), false);
	if (Player->GetPawn())
	{
		Params.AddIgnoredActor(Player->GetPawn());
	}
	const FVector Ear = EarLocation(), Direction = Peak::ToUnreal(Probe.Direction());
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Ear, Ear + Direction * RoomProbe::Reach * 100.0, ECC_Visibility, Params))
	{
		Probe.Report(RoomProbe::Reach, false);
		return;
	}
	Surface Material = Surface::Drywall;
	double Thickness = 0.0;
	const APeakGameMode* Game = APeakGameMode::Get(this);
	const bool bCity = Game && Game->City() && Game->City()->Inspect(Hit, Direction, Material, Thickness);
	Probe.Report(static_cast<double>(Hit.Distance) / 100.0, bCity && (Material == Surface::Concrete || Material == Surface::DarkConcrete || Material == Surface::Steel));
}

void APeakSound::UpdatePlace(float DeltaSeconds)
{
	const FVector Ear = EarLocation();
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextLook)
	{
		NextLook = Now + 0.5;
		bEarInShaft = IsInShaft(Ear);
		FireLevel = HumLevel = 0.0f;
		const APeakGameMode* Game = APeakGameMode::Get(this);
		double Best = 2200.0;
		if (Game && Game->City())
		{
			Strained = StrainAt(Game->City()->Layout(), Peak::ToCore(Ear));
			for (const Fire& Flames : Game->City()->Layout().Fires)
			{
				const FVector At = Peak::ToUnreal(Flames.Position);
				const double Distance = FVector::Dist(At, Ear);
				if (Distance < Best && FMath::Abs(At.Z - Ear.Z) < CityLayout::StoreyHeight)
				{
					Best = Distance;
					NearFire = At;
					FireLevel = static_cast<float>(FMath::Clamp(Flames.Size / 90.0, 0.35, 1.0) * 0.6);
				}
			}
		}
		Best = 480.0;
		for (const FVector& Lamp : LampSpots)
		{
			const double Distance = FVector::Dist(Lamp, Ear);
			if (Distance < Best)
			{
				Best = Distance;
				NearLamp = Lamp;
				HumLevel = static_cast<float>(0.05 * (1.0 - Ramp(Distance, 160.0, 480.0)));
			}
		}
	}
	const double Open = Probe.Openness();
	// High up it blows harder than between the houses.
	const double Height = FMath::Lerp(0.5, 1.0, Ramp(Ear.Z, 1000.0, 7000.0));
	// Up a shaft it draws like a chimney.
	const double Draught = bEarInShaft ? 0.40 : 0.0;
	const double Air = bPeace ? 0.0 : CVarPeakAir.GetValueOnGameThread();
	// Every room in a torn house has some of it.
	UpdateBed(WindBed, Ear, static_cast<float>(Air * FMath::Max(FMath::Lerp(0.045, 0.42, Ramp(Open, 0.0, 0.5)) * Height, Draught)), DeltaSeconds);
	// Through closed walls it is still there, as something one feels more than hears.
	UpdateBed(CityBed, Ear, static_cast<float>(Air * FMath::Lerp(0.08, 0.55, Ramp(Open, 0.0, 0.5))), DeltaSeconds);
	UpdateBed(FireBed, NearFire, bPeace ? 0.0f : FireLevel, DeltaSeconds);
	UpdateBed(HumBed, NearLamp, bPeace ? 0.0f : HumLevel, DeltaSeconds);
	if (bPeace)
	{
		return;
	}

	HearFlash(Ear, Open);
	UpdateOtherFight(DeltaSeconds);
	const PlaceClock::Event Next = Place.Update(DeltaSeconds, Strained);
	if (Next == PlaceClock::Event::None)
	{
		return;
	}
	if (Next == PlaceClock::Event::Creak && Strained > 0.0)
	{
		Creak(Ear);
		return;
	}
	if (Fight.Strength <= 0.0 && (Next == PlaceClock::Event::Fight || Next == PlaceClock::Event::Siren || Next == PlaceClock::Event::Alarm || Next == PlaceClock::Event::Helicopter))
	{
		return; // where the story goes silent, all of it does
	}
	// These reach the player through every hole in the city, so one trace could not tell their way.
	const bool bOutside = Next == PlaceClock::Event::Siren || Next == PlaceClock::Event::Alarm || Next == PlaceClock::Event::Thud
		|| Next == PlaceClock::Event::Fight || Next == PlaceClock::Event::Helicopter;
	FNoise Heard;
	Heard.Kind = SoundKind::Ambience;
	Heard.bFar = Heard.bFixedWay = true;
	const FVector Aside = FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0).Vector();
	Heard.At = Ear + Aside * (bOutside ? 5000.0 : 1100.0) + FVector(0.0, 0.0, bOutside ? -FMath::Min(Ear.Z, 2500.0) : FMath::FRandRange(150.0, 700.0));
	if (Next == PlaceClock::Event::Helicopter)
	{
		Heard.At.Z = Ear.Z + 3000.0;
	}
	Heard.Pitch = FMath::FRandRange(0.88f, 1.06f);
	if (bEarInShaft && Next == PlaceClock::Event::Debris)
	{
		Heard.At = Ear - FVector(0.0, 0.0, FMath::FRandRange(900.0, 2600.0)); // something let go further up and falls past every door
		AddRoom(Heard);
		Heard.RoomGain = 1.6;
	}
	const Muffle Way = MuffleBehind(bOutside ? 0.0 : 0.4, bOutside ? 1.0 - 0.85 * Ramp(Open, 0.0, 0.5) : 0.75);
	switch (Next)
	{
	case PlaceClock::Event::Siren:
		Heard.Volume = 0.30f;
		PlayFree(Pick(Bank.Sirens), Heard, Way);
		break;
	case PlaceClock::Event::Alarm:
		Heard.Volume = 0.22f;
		PlayFree(Pick(Bank.Alarms), Heard, Way);
		break;
	case PlaceClock::Event::Fight:
		Heard.Volume = FMath::FRandRange(0.22f, 0.36f) * static_cast<float>(FMath::Lerp(0.5, 1.0, Ramp(Fight.Strength, 1.0, 6.0))); // other streets
		PlayFree(Pick(Bank.Fights), Heard, Way);
		break;
	case PlaceClock::Event::Helicopter:
		Heard.Volume = 0.45f;
		PlayFree(Pick(Bank.Helicopters), Heard, Way);
		break;
	case PlaceClock::Event::Thud:
		Heard.Volume = 0.45f;
		PlayFree(Bank.Thud, Heard, Way);
		break;
	case PlaceClock::Event::Creak:
		Heard.Volume = FMath::FRandRange(0.22f, 0.42f);
		PlayFree(Pick(Bank.Creaks), Heard, Way);
		break;
	default:
		Heard.Volume = FMath::FRandRange(0.18f, 0.35f);
		PlayFree(Pick(Bank.Debris), Heard, Way);
		break;
	}
}

void APeakSound::UpdateOtherFight(float DeltaSeconds)
{
	const APeakGameMode* Game = APeakGameMode::Get(this);
	if (!Game || !Game->City())
	{
		return;
	}
	const FVector Ear = EarLocation();
	Fight = FightAt(Game->City()->Layout(), Peak::ToCore(Ear));
	const float Wanted = CVarPeakOtherFight.GetValueOnGameThread();
	if (Wanted >= 0.0f)
	{
		Fight.Strength = Wanted;
	}
	const OtherFight::Event Next = Others.Update(DeltaSeconds, Fight.Strength);
	if (Next == OtherFight::Event::None)
	{
		return;
	}
	// How loud and dull it is follows the story and not the metres. Only the direction is real, so it plays close to the ear.
	const FVector There = Peak::ToUnreal(Game->City()->Layout().FrameOf(Fight.Where, Fight.Storey).ToWorld({0.0, 0.0, Fight.Storey * CityLayout::StoreyHeight}));
	const double Side = Next == OtherFight::Event::Guards ? 1.0 : -1.0; // the two sides stand some way apart
	const FVector Towards = (There - Ear).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
	const FVector Across = FVector::CrossProduct(Towards, FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
	FNoise Heard;
	Heard.Kind = SoundKind::Ambience;
	Heard.bFixedWay = true;
	Heard.At = Ear + (Towards + Across * Side * FMath::FRandRange(0.1, 0.5)).GetSafeNormal() * PeakSoundLimits::InnerRadius;
	Heard.Volume = static_cast<float>(OtherFight::Volume(Fight.Strength)) * FMath::FRandRange(0.75f, 1.1f);
	Heard.Pitch = FMath::FRandRange(0.93f, 1.05f);
	Muffle Way;
	// Through an open wall one hears more of it than through a closed one.
	Way.CutoffHz = OtherFight::CutoffHz(Fight.Strength) * FMath::Lerp(1.0, 2.5, Ramp(Probe.Openness(), 0.0, 0.5)) * FMath::FRandRange(0.8, 1.2);
	AddRoom(Heard, 0.8);
	if (Next == OtherFight::Event::Grenade)
	{
		Heard.Volume *= 1.3f;
		PlayFree(Bank.Thud, Heard, Way);
		Heard.At = Ear + FVector(FMath::FRandRange(-500.0, 500.0), FMath::FRandRange(-500.0, 500.0), 180.0);
		Heard.Volume = 0.3f;
		PlayLater(FMath::FRandRange(0.3, 0.7), Pick(Bank.Debris), Heard, MuffleBehind(0.0, 0.3)); // dust falls
		return;
	}
	PlayFree(Pick(Next == OtherFight::Event::Guards ? Bank.GuardVolleys : Bank.InvaderVolleys), Heard, Way);
}

void APeakSound::Creak(const FVector& Ear)
{
	// Out of a wall, the ceiling or the floor in sight, so that one can look at what complains.
	const FVector Towards = (FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0).Vector() + FVector(0.0, 0.0, FMath::FRandRange(-0.25, 0.8))).GetSafeNormal();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PeakCreak), false);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->GetPawn())
	{
		Params.AddIgnoredActor(Player->GetPawn());
	}
	FHitResult Hit;
	const bool bWall = GetWorld()->LineTraceSingleByChannel(Hit, Ear, Ear + Towards * 1600.0, ECC_Visibility, Params);
	FNoise Heard;
	Heard.Kind = SoundKind::Ambience;
	Heard.At = bWall ? FVector(Hit.ImpactPoint) - Towards * 5.0 : Ear + Towards * 900.0;
	Heard.Volume = static_cast<float>(FMath::Lerp(0.30, 0.55, Strained)) * FMath::FRandRange(0.7f, 1.1f);
	Heard.Pitch = FMath::FRandRange(0.82f, 1.10f);
	Heard.bFixedWay = true;
	AddRoom(Heard);
	PlayFree(Pick(Bank.Creaks), Heard, Muffle());
	if (FMath::FRand() < 0.4f)
	{
		Heard.Volume *= 0.6f;
		PlayLater(FMath::FRandRange(1.2, 2.6), Pick(Bank.Debris), Heard, Muffle());
	}
}

void APeakSound::HearFlash(const FVector& Ear, double Open)
{
	// Directions of the five places on the horizon where PeakSkyline shows it.
	static constexpr double Angles[] = {0.9, 2.1, 3.3, 4.5, 5.8};
	const FlashState Flash = DistantFlash(GetWorld()->GetTimeSeconds(), static_cast<int>(UE_ARRAY_COUNT(Angles)));
	const bool bBegins = Flash.Strength > 0.0 && !bFlashWas;
	// The light flickers. Only a flash after a quiet moment is a new one.
	bFlashWas = Flash.Strength > 0.0 || (bFlashWas && GetWorld()->GetTimeSeconds() < FlashUntil);
	if (!bBegins)
	{
		return;
	}
	FlashUntil = GetWorld()->GetTimeSeconds() + 3.5;
	FNoise Heard;
	Heard.Kind = SoundKind::Ambience;
	Heard.bFar = Heard.bFixedWay = true;
	Heard.At = Ear + FVector(FMath::Cos(Angles[Flash.Site]), FMath::Sin(Angles[Flash.Site]), 0.0) * 6000.0;
	Heard.Volume = FMath::FRandRange(0.4f, 0.55f);
	Heard.Pitch = FMath::FRandRange(0.85f, 1.0f);
	// The lamps dip and the dust falls at the same moment.
	PlayLater(2.8, Pick(Bank.Blasts), Heard, MuffleBehind(0.0, 1.0 - 0.7 * Ramp(Open, 0.0, 0.5), PeakSoundLimits::BuildingCarry));
}

void APeakSound::UpdateBody(float DeltaSeconds)
{
	if (BodyHeartRate <= 0.0)
	{
		return;
	}
	const int Events = Body.Update(DeltaSeconds, BodyExertion, BodyHeartRate, BodyHurt);
	FNoise Heard;
	Heard.Kind = SoundKind::Body;
	Heard.bInSpace = false;
	if (Events & (BodyClock::In | BodyClock::Out))
	{
		const int32 Effort = FMath::Clamp(FMath::RoundToInt32(Body.Level() * (SoundBank::Efforts - 1)), 0, SoundBank::Efforts - 1);
		Heard.Volume = static_cast<float>(Body.BreathVolume());
		Heard.Pitch = FMath::FRandRange(0.95f, 1.05f);
		PlayFree(Pick(Bank.Breaths[Events & BodyClock::In ? 0 : 1][Effort]), Heard, Muffle());
	}
	if (Events & BodyClock::Beat)
	{
		Heard.Volume = static_cast<float>(Body.BeatVolume());
		Heard.Pitch = 1.0f;
		PlayFree(Bank.Heart, Heard, Muffle());
	}
}

void APeakSound::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = GetWorld()->GetTimeSeconds();
	for (TArray<FVoice>* Kind : {&Voices, &RoomVoices})
	{
		for (FVoice& Voice : *Kind)
		{
			// A procedural wave never ends by itself: it would go on playing silence.
			if (Voice.Use.EndsAt > 0.0 && Now > Voice.Use.EndsAt)
			{
				Voice.Speaker->Stop();
				Voice.Use.EndsAt = 0.0;
			}
		}
	}
	for (int32 Index = Coming.Num() - 1; Index >= 0; --Index)
	{
		if (Coming[Index].Time <= Now)
		{
			const FLater Arrived = Coming[Index];
			Coming.RemoveAtSwap(Index);
			PlayFree(*Arrived.Sound, Arrived.Heard, Arrived.Way);
		}
	}
	Ears.Update(DeltaSeconds);
	Duck.Update(DeltaSeconds);
	ProbeRoom();
	UpdatePlace(DeltaSeconds);
	UpdateAnswers();
	UpdateBody(DeltaSeconds);
	UpdateBed(MusicBed, Beds[MusicBed].Voice.Heard.At, bMusic ? PeakSoundLimits::MusicVolume : 0.0f, DeltaSeconds);
	UpdateBed(RingBed, EarLocation(), static_cast<float>(0.05 * Ears.Ring()), DeltaSeconds);
	ListenAgain();
	Mix(DeltaSeconds);
}

void APeakSound::Shot(WeaponId Weapon, const FVector& At)
{
	const int32 Index = static_cast<int32>(Weapon);
	if (Index < 0 || Index >= SoundBank::Guns)
	{
		return;
	}
	FNoise Heard;
	Heard.Kind = SoundKind::Shot;
	Heard.At = At;
	Heard.Pitch = FMath::FRandRange(0.97f, 1.03f);
	Heard.Carry = PeakSoundLimits::GunCarry;
	Heard.bFar = true;
	const Muffle Way = Listen(Heard);
	const double Metres = FVector::Dist(At, EarLocation()) / 100.0;
	Heard.Volume = static_cast<float>(ShotLevel(Metres));
	const double Delay = Metres < 4.0 ? 0.0 : Metres / SoundMps; // the flash comes first
	// Behind floors the building itself carries it. Far off in the open it keeps its shape and only gets duller.
	const bool bDull = MuffleThrough(FloorsApart(EarLocation().Z, At.Z, CityLayout::StoreyHeight), true).IsDull() && Way.IsDull();
	if (bDull)
	{
		PlayLater(Delay, Pick(Bank.DistantShots[Index]), Heard, Way);
		return;
	}
	if (Metres > FarShotMetres && Probe.Openness() > 0.0)
	{
		PlayLater(Delay, Pick(Bank.FarShots[Index]), Heard, Way); // the towers' answer is part of it
		return;
	}
	AddRoom(Heard, PeakSoundLimits::GunRoom);
	Heard.Rings = &Bank.Shots[Index][static_cast<size_t>(FMath::RandRange(0, 1))]; // these two were made ready
	PlayLater(Delay, Pick(Bank.Shots[Index]), Heard, Way);
	if (Weapon == WeaponId::M870 && Metres < 40.0)
	{
		FNoise Pump;
		Pump.Kind = SoundKind::Impact;
		Pump.At = At;
		Pump.Opening = Heard.Opening;
		Pump.bAround = Heard.bAround;
		Pump.Volume = 0.4f;
		PlayLater(Delay + 0.27, Bank.Handling[Index][static_cast<size_t>(GunStage::PumpBack)], Pump, Way);
		PlayLater(Delay + 0.44, Bank.Handling[Index][static_cast<size_t>(GunStage::PumpForward)], Pump, Way);
	}
}

bool APeakSound::IsInShaft(const FVector& At) const
{
	const APeakGameMode* Game = APeakGameMode::Get(this);
	return Game && Game->City() && InShaft(Game->City()->Layout(), Peak::ToCore(At));
}

StepGround APeakSound::GroundUnder(const FVector& Feet, double* Slope) const
{
	if (FVector::DistSquared(Feet, EarLocation()) > FMath::Square(PeakSoundLimits::GroundReach))
	{
		return StepGround::Concrete;
	}
	for (int32 Index = 0; Index < FMath::Min(ShardCount, static_cast<int32>(UE_ARRAY_COUNT(Shards))); ++Index)
	{
		// The pane was above the floor its splinters lie on.
		const FVector Below = Shards[Index] - Feet;
		if (Below.SizeSquared2D() < FMath::Square(150.0) && Below.Z > -40.0 && Below.Z < 330.0)
		{
			return StepGround::Glass;
		}
	}
	FHitResult Hit;
	Surface Material = Surface::Concrete;
	double Thickness = 0.0;
	const APeakGameMode* Game = APeakGameMode::Get(this);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(PeakGround), false);
	const bool bKnown = Game && Game->City()
		&& GetWorld()->LineTraceSingleByChannel(Hit, Feet + FVector(0.0, 0.0, 45.0), Feet - FVector(0.0, 0.0, 90.0), ECC_Visibility, Params)
		&& Game->City()->Inspect(Hit, FVector::DownVector, Material, Thickness);
	if (Slope && bKnown)
	{
		*Slope = SlipChance(Hit.ImpactNormal.Z);
	}
	return bKnown ? GroundOf(Material) : StepGround::Concrete;
}

void APeakSound::Footstep(const FVector& At, StepGait Gait, float Weight, StepGround Ground)
{
	// Out of reach is silent anyway and would only take a voice.
	if (Gait >= StepGait::Count || FVector::DistSquared(At, EarLocation()) > FMath::Square(PeakSoundLimits::Reach))
	{
		return;
	}
	double Slope = 0.0;
	const StepGround Floor = Ground < StepGround::Count ? Ground : GroundUnder(At, &Slope);
	static constexpr float Volumes[] = {0.34f, 0.60f, 0.85f, 1.00f}; // on top of the clips, which differ by gait already
	FNoise Heard;
	Heard.Kind = SoundKind::Step;
	Heard.At = At;
	Heard.Volume = FMath::Clamp(Volumes[static_cast<int32>(Gait)] * Weight, 0.0f, 1.0f);
	Heard.Pitch = FMath::FRandRange(0.94f, 1.06f) * FMath::Pow(FMath::Clamp(Weight, 0.4f, 2.0f), -0.12f); // heavier is lower
	AddRoom(Heard);
	// Heads tell more than feet about who is behind a wall and on which floor.
	const Muffle Way = Listen(Heard, PeakSoundLimits::HeadHeight, true);
	PlayFree(Pick(Bank.Steps[static_cast<int32>(Floor)][static_cast<int32>(Gait)]), Heard, Way);
	const double Metres = FVector::Dist(At, EarLocation()) / 100.0;
	const bool bHeavy = Gait == StepGait::Run || Gait == StepGait::Land;
	if (Metres < 15.0 && Floor != StepGround::Carpet && !Bank.Slips.empty() && FMath::FRand() < (bHeavy ? 1.0 : 0.6) * Slope)
	{
		// The sole goes a hand's breadth downhill before it holds.
		FNoise Slip = Heard;
		Slip.Volume *= bHeavy ? 0.5f : 0.28f;
		PlayLater(0.05, Pick(Bank.Slips), Slip, Way);
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (bHeavy && Metres < 3.0 && Strained > 0.4 && Now > NextSnap && !Bank.Snaps.empty() && FMath::FRand() < (Gait == StepGait::Land ? 0.6 : 0.10) * Strained)
	{
		NextSnap = Now + 5.0;
		FNoise Snap = Heard;
		Snap.Kind = SoundKind::Impact;
		Snap.Volume = 0.5f;
		Snap.Pitch = FMath::FRandRange(0.85f, 1.1f);
		PlayLater(0.09, Pick(Bank.Snaps), Snap, Way);
	}
}

void APeakSound::Step(const FVector& At, float Volume)
{
	const StepGait Gait = Volume > PeakSoundLimits::RunningVolume ? StepGait::Run : Volume > PeakSoundLimits::CreepingVolume ? StepGait::Walk : StepGait::Creep;
	static constexpr float Usual[] = {0.12f, 0.32f, 0.60f};
	Footstep(At, Gait, FMath::Clamp(Volume / Usual[static_cast<int32>(Gait)], 0.4f, 1.3f));
}

void APeakSound::Land(const FVector& At, double SpeedCmps)
{
	// Stepping off a kerb is 150, a jump comes down at 420, a storey at 840.
	if (SpeedCmps > 120.0)
	{
		Footstep(At, SpeedCmps < 260.0 ? StepGait::Run : StepGait::Land, static_cast<float>(FMath::Clamp(SpeedCmps / 480.0, 0.6, 1.4)));
	}
}

void APeakSound::Handle(WeaponId Weapon, GunStage Stage, const FVector& At)
{
	const int32 Index = static_cast<int32>(Weapon);
	if (Index < 0 || Index >= SoundBank::Guns || Stage >= GunStage::Count)
	{
		return;
	}
	FNoise Heard;
	Heard.Kind = SoundKind::Impact;
	Heard.At = At;
	Heard.Volume = 0.55f; // guards act on it from 9 m, so the player must hear how loud he is
	Heard.Pitch = FMath::FRandRange(0.97f, 1.03f);
	AddRoom(Heard);
	const Muffle Way = Listen(Heard);
	PlayFree(Bank.Handling[Index][static_cast<size_t>(Stage)], Heard, Way);
}

void APeakSound::Reload(WeaponId Weapon, const FVector& At, double Before, double After)
{
	Handle(Weapon, ReloadStage(Weapon, Before, After), At);
}

void APeakSound::CaseDrop(WeaponId Weapon, const FVector& At)
{
	const int32 Index = static_cast<int32>(Weapon);
	// It is a small sound, and a machine gun makes many.
	if (Index < 0 || Index >= SoundBank::Guns || FVector::DistSquared(At, EarLocation()) > FMath::Square(1200.0))
	{
		return;
	}
	const StepGround Floor = GroundUnder(At);
	if (Floor == StepGround::Carpet)
	{
		return;
	}
	FNoise Heard;
	Heard.Kind = SoundKind::Step; // the first to give way
	Heard.At = At;
	Heard.Volume = Floor == StepGround::Rubble ? 0.25f : 0.5f;
	Heard.Pitch = FMath::FRandRange(0.92f, 1.08f);
	const Muffle Way = Listen(Heard, 40.0, true);
	PlayFree(Pick(Bank.Cases[Index]), Heard, Way);
}

void APeakSound::Impact(const FVector& At, Surface Material, double SpeedMps)
{
	const ImpactKind Kind = ImpactOf(Material);
	if (Material == Surface::Glass)
	{
		Shards[ShardCount % static_cast<int32>(UE_ARRAY_COUNT(Shards))] = At;
		++ShardCount;
	}
	if (FVector::DistSquared(At, EarLocation()) > FMath::Square(PeakSoundLimits::Reach))
	{
		return;
	}
	FNoise Heard;
	Heard.Kind = SoundKind::Impact;
	Heard.At = At;
	Heard.Volume = static_cast<float>(FMath::Lerp(0.2, 0.75, Ramp(SpeedMps, 60.0, 800.0)));
	Heard.Pitch = FMath::FRandRange(0.9f, 1.12f);
	AddRoom(Heard);
	const Muffle Way = Listen(Heard);
	PlayFree(Pick(Bank.Hits[static_cast<int32>(Kind)]), Heard, Way);
}

void APeakSound::ImpactBody(const FVector& At)
{
	FNoise Heard;
	Heard.Kind = SoundKind::Impact;
	Heard.At = At;
	Heard.Volume = 0.6f;
	Heard.Pitch = FMath::FRandRange(0.92f, 1.08f);
	const Muffle Way = Listen(Heard);
	PlayFree(Pick(Bank.Hits[static_cast<int32>(ImpactKind::Flesh)]), Heard, Way);
}

void APeakSound::Ricochet(const FVector& At)
{
	FNoise Heard;
	Heard.Kind = SoundKind::Impact;
	Heard.At = At;
	Heard.Volume = 0.5f;
	Heard.Pitch = FMath::FRandRange(0.88f, 1.12f);
	AddRoom(Heard);
	const Muffle Way = Listen(Heard);
	PlayFree(Pick(Bank.Ricochets), Heard, Way);
}

void APeakSound::BulletPass(const FVector& From, const FVector& To, double SpeedMps)
{
	const FVector Ear = EarLocation();
	Vec3 Closest;
	if (!PassesEar(Peak::ToCore(From), Peak::ToCore(To), Peak::ToCore(Ear), PeakSoundLimits::PassReach, Closest))
	{
		return;
	}
	FNoise Heard;
	Heard.Kind = SoundKind::Impact;
	Heard.At = Peak::ToUnreal(Closest);
	const double Near = 1.0 - FVector::Dist(Heard.At, Ear) / PeakSoundLimits::PassReach;
	Heard.Volume = static_cast<float>(FMath::Lerp(0.2, 0.85, Near));
	Heard.Pitch = FMath::FRandRange(0.94f, 1.06f);
	const bool bFast = SpeedMps > SoundMps;
	if (bFast)
	{
		AddRoom(Heard);
	}
	PlayFree(Pick(bFast ? Bank.Cracks : Bank.Whizzes), Heard, Muffle());
}

void APeakSound::SetBody(double Exertion, double HeartRate, double Hurt)
{
	BodyExertion = Exertion;
	BodyHeartRate = HeartRate;
	BodyHurt = Hurt;
}

void APeakSound::Thud(const FVector& At, float Volume)
{
	FNoise Heard;
	Heard.Kind = SoundKind::Ambience;
	Heard.At = At;
	Heard.Volume = Volume;
	Heard.Pitch = FMath::FRandRange(0.94f, 1.0f);
	Heard.Carry = PeakSoundLimits::BuildingCarry;
	Heard.bFar = true;
	const Muffle Way = Listen(Heard);
	PlayFree(Bank.Thud, Heard, Way);
	if (!bPeace)
	{
		// The ceiling answers.
		Heard.bAround = false;
		Heard.At = EarLocation() + FVector(FMath::FRandRange(-600.0, 600.0), FMath::FRandRange(-600.0, 600.0), 200.0);
		Heard.Volume = 0.3f * Volume;
		PlayLater(FMath::FRandRange(0.5, 1.0), Pick(Bank.Debris), Heard, MuffleBehind(0.0, 0.5));
	}
}

void APeakSound::Groan(const FVector& At, float Volume)
{
	FNoise Heard;
	Heard.Kind = SoundKind::Ambience;
	Heard.At = At;
	Heard.Volume = Volume;
	Heard.Pitch = FMath::FRandRange(0.8f, 1.2f);
	Heard.Carry = PeakSoundLimits::BuildingCarry;
	const Muffle Way = Listen(Heard);
	PlayFree(Pick(Bank.Groans), Heard, Way);
}

void APeakSound::LiftDoor(const FVector& At, bool bMoves)
{
	FNoise Heard;
	Heard.Kind = SoundKind::Impact;
	Heard.At = At;
	Heard.Pitch = FMath::FRandRange(0.95f, 1.04f);
	const SoundBank::Clips& Kinds = bMoves ? Bank.LiftPulls : Bank.LiftStops;
	if (Kinds.empty())
	{
		Thud(At, bMoves ? 0.5f : 0.8f);
		return;
	}
	Heard.Volume = bMoves ? 0.55f : 0.65f;
	AddRoom(Heard);
	Heard.Room = static_cast<int32>(RoomKind::Shaft); // what opens is the shaft, and it answers more with every hand's breadth
	Heard.RoomGain = bMoves ? 0.5 : 1.3;
	const Muffle Way = Listen(Heard);
	PlayFree(Pick(Kinds), Heard, Way);
}

void APeakSound::Collapse(const FVector& Feet)
{
	FNoise Heard;
	Heard.Kind = SoundKind::Impact;
	Heard.At = Feet + FVector(0.0, 0.0, 30.0);
	Heard.Volume = 0.7f;
	Heard.Pitch = FMath::FRandRange(0.92f, 1.06f);
	AddRoom(Heard);
	const Muffle Way = Listen(Heard);
	PlayLater(0.45, Pick(Bank.BodyFalls), Heard, Way); // from the knees giving way to the floor
}

void APeakSound::GunDrop(WeaponId Weapon, const FVector& At)
{
	const int32 Index = static_cast<int32>(Weapon);
	if (Index < 0 || Index >= SoundBank::Guns)
	{
		return;
	}
	FNoise Heard;
	Heard.Kind = SoundKind::Impact;
	Heard.At = At + FVector(0.0, 0.0, 10.0);
	Heard.Volume = GroundUnder(At) == StepGround::Carpet ? 0.25f : 0.55f;
	Heard.Pitch = FMath::FRandRange(0.94f, 1.06f);
	AddRoom(Heard);
	const Muffle Way = Listen(Heard);
	PlayFree(Pick(Bank.GunDrops[Index]), Heard, Way);
}

void APeakSound::GunTouch(WeaponId Weapon, const FVector& At)
{
	const int32 Index = static_cast<int32>(Weapon);
	if (Index < 0 || Index >= SoundBank::Guns)
	{
		return;
	}
	FNoise Heard;
	Heard.Kind = SoundKind::Impact;
	Heard.At = At;
	Heard.Volume = 0.16f;
	Heard.Pitch = FMath::FRandRange(0.92f, 1.08f);
	const Muffle Way = Listen(Heard);
	PlayFree(Pick(Bank.GunTouches[Index]), Heard, Way);
}

void APeakSound::Bandage(const FVector& At, double Done)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextBandage || Done > 0.9)
	{
		return;
	}
	NextBandage = Now + FMath::FRandRange(0.95, 1.35);
	FNoise Heard;
	Heard.Kind = SoundKind::Impact;
	Heard.At = At;
	Heard.Volume = 0.35f;
	Heard.Pitch = FMath::FRandRange(0.9f, 1.1f);
	const Muffle Way = Listen(Heard);
	PlayFree(Pick(Bank.Bandages), Heard, Way);
}

void APeakSound::Speak(Bark What, const FVector& At, float Volume, uint32 Who)
{
	if (What >= Bark::Count || CVarPeakVoices.GetValueOnGameThread() == 0)
	{
		return;
	}
	FNoise Heard;
	Heard.Kind = SoundKind::Voice;
	Heard.At = At;
	Heard.Volume = static_cast<float>(CallLevel) * Volume;
	const uint32 Man = Who * 2654435761u >> 24; // one of six men, each a little bigger or smaller
	Heard.Pitch = 0.965f + 0.03f * static_cast<float>(Man / SoundBank::Men % 3) + FMath::FRandRange(-0.01f, 0.01f);
	Heard.Carry = PeakSoundLimits::ShoutCarry;
	Heard.Speaker = Who + 1;
	for (FVoice& Voice : Voices)
	{
		// He has one mouth: a hit takes the word out of it.
		if (Voice.Use.Kind == SoundKind::Voice && Voice.Heard.Speaker == Heard.Speaker && Voice.Use.EndsAt > GetWorld()->GetTimeSeconds())
		{
			Voice.Speaker->Stop();
			Voice.Use.EndsAt = 0.0;
		}
	}
	AddRoom(Heard);
	const Muffle Way = Listen(Heard);
	PlayFree(Pick(Bank.Voices[Man % SoundBank::Men][static_cast<int32>(What)]), Heard, Way);
}

void APeakSound::Shout(const FVector& At, float Volume)
{
	Speak(Bark::Order, At, Volume, static_cast<uint32>(FMath::RandRange(0, 1000)));
}

void APeakSound::Ringing()
{
	bPeace = false;
	Ears.Stun();
	FNoise Heard;
	Heard.Kind = SoundKind::Ringing;
	Heard.Volume = 0.8f;
	Heard.bInSpace = false;
	PlayFree(Bank.Ringing, Heard, Muffle());
}

void APeakSound::StartMusic(const FVector& At)
{
	bMusic = bPeace = true;
	StopBed(Beds[MusicBed]);
	Beds[MusicBed].Voice.Heard.At = At;
	Beds[MusicBed].Level = PeakSoundLimits::MusicVolume;
}

void APeakSound::StopMusic()
{
	bMusic = false; // the city stays quiet until the blast has rung in the ears
	StopBed(Beds[MusicBed]);
}
