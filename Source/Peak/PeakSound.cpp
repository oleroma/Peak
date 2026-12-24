#include "PeakSound.h"

#include "CollisionQueryParams.h"
#include "Components/AudioComponent.h"
#include "Core/CityLayout.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"

using namespace PeakCore;

namespace PeakSoundLimits
{
constexpr int32 VoiceCount = 20;
constexpr float InnerRadius = 250.0f;
constexpr float FalloffDistance = 9000.0f;
constexpr double Reach = InnerRadius + FalloffDistance;
constexpr double HeadHeight = 160.0;
constexpr double Beside = 110.0; // closer than this there is no room for a wall
constexpr double Clearance = 30.0;
constexpr double ListenEvery = 0.25; // seconds between two looks at the same long sound
constexpr float RunningVolume = 0.38f; // walking upright is 0.32, sprinting 0.6
// How little walls take from the volume of each, see MuffleThrough.
constexpr double ShoutCarry = 0.2;
constexpr double GunCarry = 0.4;
constexpr double BuildingCarry = 0.8; // the concrete itself moves
}

APeakSound::APeakSound()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void APeakSound::BeginPlay()
{
	Super::BeginPlay();
	for (int32 Index = 0; Index < static_cast<int32>(WeaponId::Count); ++Index)
	{
		const Cartridge& Round = GetWeapon(static_cast<WeaponId>(Index)).Round;
		const double Joules = 0.5 * Round.MassKg * Round.Projectiles * Round.MuzzleVelocity * Round.MuzzleVelocity;
		Shots.Add(Synth::Shot(Joules, static_cast<uint64>(Index) + 1));
		DistantShots.Add(Synth::DistantShot(Joules, static_cast<uint64>(Index) + 1));
	}
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Steps.Add(Synth::Step(static_cast<uint64>(Index) + 1));
		RunningSteps.Add(Synth::Step(static_cast<uint64>(Index) + 1, true));
	}
	for (int32 Index = 0; Index < 6; ++Index)
	{
		Shouts.Add(Synth::Shout(static_cast<uint64>(Index) + 1));
	}
	ThudClip = Synth::Thud(1);
	GroanClip = Synth::Groan(1);
	RingClip = Synth::Ringing();
	MusicClip = Synth::PartyMusic();

	Falloff = NewObject<USoundAttenuation>(this);
	Falloff->Attenuation.bAttenuate = true;
	Falloff->Attenuation.bSpatialize = true;
	Falloff->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	Falloff->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
	Falloff->Attenuation.AttenuationShapeExtents = FVector(PeakSoundLimits::InnerRadius);
	Falloff->Attenuation.FalloffDistance = PeakSoundLimits::FalloffDistance;

	for (int32 Index = 0; Index < PeakSoundLimits::VoiceCount; ++Index)
	{
		Voices.Add(MakeVoice());
	}
	Music = MakeVoice();
}

APeakSound::FVoice APeakSound::MakeVoice()
{
	FVoice Voice;
	Voice.Wave = NewObject<USoundWaveProcedural>(this);
	Voice.Wave->SetSampleRate(Synth::Rate);
	Voice.Wave->NumChannels = 1;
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

void APeakSound::Queue(USoundWaveProcedural& Wave, const Synth::Clip& Clip)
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

bool APeakSound::TraceWall(const FVector& Ear, const FVector& Source)
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PeakHearing), false);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->GetPawn())
	{
		Params.AddIgnoredActor(Player->GetPawn());
	}
	// It stops short, or a muzzle that touches the wall behind it would count as hidden.
	const FVector End = Source + (Ear - Source).GetSafeNormal() * PeakSoundLimits::Clearance;

	FKnownWall& Known = KnownWalls[NextKnownWall];
	NextKnownWall = (NextKnownWall + 1) % static_cast<int32>(UE_ARRAY_COUNT(KnownWalls));
	Known.Ear = Ear;
	Known.Source = Source;
	Known.Time = GetWorld()->GetTimeSeconds();
	Known.bWall = GetWorld()->LineTraceTestByChannel(Ear, End, ECC_Visibility, Params);
	return Known.bWall;
}

bool APeakSound::IsWalled(const FVector& Ear, const FVector& Source, double Floors, bool bStep)
{
	if (FVector::DistSquared(Ear, Source) < FMath::Square(PeakSoundLimits::Beside))
	{
		return false; // the player's own steps and shots
	}
	if (bStep && Floors > 1.5)
	{
		return true; // a squad two floors down would use up all the traces to learn what is known anyway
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
		return Known->bWall;
	}
	if (Traces.Take(Now, bStep ? 1.0 : 0.0))
	{
		return TraceWall(Ear, Source);
	}
	const FKnownWall* Known = Nearest(500.0, 1.5);
	return Known ? Known->bWall : Floors > 0.5;
}

Muffle APeakSound::Listen(const FVector& Source, double Carry, bool bStep)
{
	const FVector Ear = EarLocation();
	const double Floors = FloorsApart(Ear.Z, Source.Z, CityLayout::StoreyHeight);
	return MuffleThrough(Floors, IsWalled(Ear, Source, Floors, bStep), Carry);
}

void APeakSound::Play(FVoice& Voice, const Synth::Clip& Clip, const FNoise& Heard, const Muffle& Way)
{
	if (Clip.empty())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	Voice.Speaker->Stop();
	Voice.Wave->ResetAudio();
	Queue(*Voice.Wave, Clip);
	Voice.Speaker->bAllowSpatialization = Heard.bInSpace;
	Voice.Speaker->AttenuationSettings = Heard.bInSpace ? Falloff.Get() : nullptr;
	Voice.Speaker->SetWorldLocation(Heard.At);
	Voice.Speaker->SetVolumeMultiplier(Heard.Volume * static_cast<float>(Way.Volume));
	Voice.Speaker->SetPitchMultiplier(Heard.Pitch);
	Voice.Speaker->SetLowPassFilterFrequency(static_cast<float>(Way.CutoffHz));
	Voice.Speaker->Play();
	Voice.Source = Heard.At;
	Voice.Volume = Heard.Volume;
	Voice.Carry = Heard.Carry;
	Voice.NextListen = Now + PeakSoundLimits::ListenEvery;
	Voice.Use.Kind = Heard.Kind;
	Voice.Use.EndsAt = Now + static_cast<double>(Clip.size()) / Synth::Rate / Heard.Pitch + 0.2;
}

void APeakSound::PlayFree(const Synth::Clip& Clip, const FNoise& Heard, const Muffle& Way)
{
	TArray<VoiceUse, TInlineAllocator<PeakSoundLimits::VoiceCount>> Uses;
	for (const FVoice& Voice : Voices)
	{
		Uses.Add(Voice.Use);
	}
	const int32 Best = PickVoice(Uses.GetData(), Uses.Num(), GetWorld()->GetTimeSeconds(), Heard.Kind);
	if (Voices.IsValidIndex(Best))
	{
		Play(Voices[Best], Clip, Heard, Way);
	}
}

void APeakSound::ListenAgain()
{
	const double Now = GetWorld()->GetTimeSeconds();
	FVoice* Next = bMusic && Music.NextListen <= Now ? &Music : nullptr;
	for (FVoice& Voice : Voices)
	{
		// Steps and shots are over before it would matter, and the ringing is in the player's own ears.
		const bool bLong = Voice.Use.Kind == SoundKind::Voice || Voice.Use.Kind == SoundKind::Ambience;
		if (bLong && Voice.Use.EndsAt > Now && Voice.NextListen <= Now && (!Next || Voice.NextListen < Next->NextListen))
		{
			Next = &Voice;
		}
	}
	// New sounds come first, so some traces stay in reserve for them.
	if (!Next || !Traces.Take(Now, 2.0))
	{
		return;
	}
	Next->NextListen = Now + PeakSoundLimits::ListenEvery;
	const FVector Ear = EarLocation();
	const Muffle Way = MuffleThrough(FloorsApart(Ear.Z, Next->Source.Z, CityLayout::StoreyHeight), TraceWall(Ear, Next->Source), Next->Carry);
	Next->Speaker->SetVolumeMultiplier(Next->Volume * static_cast<float>(Way.Volume));
	Next->Speaker->SetLowPassFilterFrequency(static_cast<float>(Way.CutoffHz));
}

void APeakSound::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = GetWorld()->GetTimeSeconds();
	for (FVoice& Voice : Voices)
	{
		// A procedural wave never ends by itself: it would go on playing silence.
		if (Voice.Use.EndsAt > 0.0 && Now > Voice.Use.EndsAt)
		{
			Voice.Speaker->Stop();
			Voice.Use.EndsAt = 0.0;
		}
	}
	ListenAgain();
	const int32 MusicBytes = static_cast<int32>(MusicClip.size() * sizeof(int16));
	if (bMusic && Music.Wave->GetAvailableAudioByteCount() < MusicBytes / 2)
	{
		Queue(*Music.Wave, MusicClip);
	}
}

void APeakSound::Shot(WeaponId Weapon, const FVector& At)
{
	const int32 Index = static_cast<int32>(Weapon);
	if (Shots.IsValidIndex(Index))
	{
		const FNoise Heard{SoundKind::Shot, At, 1.0f, FMath::FRandRange(0.96f, 1.04f), PeakSoundLimits::GunCarry};
		const Muffle Way = Listen(At, Heard.Carry);
		PlayFree(Way.IsDull() ? DistantShots[Index] : Shots[Index], Heard, Way);
	}
}

void APeakSound::Step(const FVector& At, float Volume)
{
	// Out of reach is silent anyway and would only take a voice.
	if (Steps.IsEmpty() || FVector::DistSquared(At, EarLocation()) > FMath::Square(PeakSoundLimits::Reach))
	{
		return;
	}
	const TArray<Synth::Clip>& Boots = Volume > PeakSoundLimits::RunningVolume ? RunningSteps : Steps;
	const FNoise Heard{SoundKind::Step, At, Volume, FMath::FRandRange(0.9f, 1.1f)};
	// Heads tell more than feet about who is behind a wall and on which floor.
	const Muffle Way = Listen(At + FVector(0.0, 0.0, PeakSoundLimits::HeadHeight), Heard.Carry, true);
	PlayFree(Boots[FMath::RandRange(0, Boots.Num() - 1)], Heard, Way);
}

void APeakSound::Thud(const FVector& At, float Volume)
{
	const FNoise Heard{SoundKind::Ambience, At, Volume, FMath::FRandRange(0.94f, 1.0f), PeakSoundLimits::BuildingCarry};
	PlayFree(ThudClip, Heard, Listen(At, Heard.Carry));
}

void APeakSound::Groan(const FVector& At, float Volume)
{
	const FNoise Heard{SoundKind::Ambience, At, Volume, FMath::FRandRange(0.8f, 1.2f), PeakSoundLimits::BuildingCarry};
	PlayFree(GroanClip, Heard, Listen(At, Heard.Carry));
}

void APeakSound::Shout(const FVector& At, float Volume)
{
	if (!Shouts.IsEmpty())
	{
		const FNoise Heard{SoundKind::Voice, At, Volume, FMath::FRandRange(0.92f, 1.06f), PeakSoundLimits::ShoutCarry};
		PlayFree(Shouts[FMath::RandRange(0, Shouts.Num() - 1)], Heard, Listen(At, Heard.Carry));
	}
}

void APeakSound::Ringing()
{
	PlayFree(RingClip, FNoise{SoundKind::Ringing, FVector::ZeroVector, 0.8f, 1.0f, 0.0, false}, Muffle());
}

void APeakSound::StartMusic(const FVector& At)
{
	bMusic = true;
	const FNoise Heard{SoundKind::Ambience, At, 0.55f, 1.0f, PeakSoundLimits::ShoutCarry};
	Play(Music, MusicClip, Heard, Listen(At, Heard.Carry));
}

void APeakSound::StopMusic()
{
	bMusic = false;
	Music.Speaker->Stop();
	Music.Wave->ResetAudio();
}
