#include "PeakSound.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"

using namespace PeakCore;

namespace PeakSoundLimits
{
constexpr int32 VoiceCount = 20;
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
	}
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Steps.Add(Synth::Step(static_cast<uint64>(Index) + 1));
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
	Falloff->Attenuation.AttenuationShapeExtents = FVector(250.0);
	Falloff->Attenuation.FalloffDistance = 9000.0f;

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
	Voice.Speaker->RegisterComponent();
	Voice.Speaker->SetSound(Voice.Wave);
	return Voice;
}

void APeakSound::Queue(USoundWaveProcedural& Wave, const Synth::Clip& Clip)
{
	Wave.QueueAudio(reinterpret_cast<const uint8*>(Clip.data()), static_cast<int32>(Clip.size() * sizeof(int16)));
}

void APeakSound::Play(FVoice& Voice, const Synth::Clip& Clip, const FVector& At, float Volume, float Pitch, bool bInSpace)
{
	if (Clip.empty())
	{
		return;
	}
	Voice.Speaker->Stop();
	Voice.Wave->ResetAudio();
	Queue(*Voice.Wave, Clip);
	Voice.Speaker->bAllowSpatialization = bInSpace;
	Voice.Speaker->AttenuationSettings = bInSpace ? Falloff.Get() : nullptr;
	Voice.Speaker->SetWorldLocation(At);
	Voice.Speaker->SetVolumeMultiplier(Volume);
	Voice.Speaker->SetPitchMultiplier(Pitch);
	Voice.Speaker->Play();
	Voice.EndsAt = GetWorld()->GetTimeSeconds() + static_cast<double>(Clip.size()) / Synth::Rate / Pitch + 0.2;
}

void APeakSound::PlayFree(const Synth::Clip& Clip, const FVector& At, float Volume, float Pitch, bool bInSpace)
{
	FVoice* Best = nullptr;
	for (FVoice& Voice : Voices)
	{
		if (!Best || Voice.EndsAt < Best->EndsAt)
		{
			Best = &Voice;
		}
	}
	if (Best)
	{
		Play(*Best, Clip, At, Volume, Pitch, bInSpace);
	}
}

void APeakSound::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = GetWorld()->GetTimeSeconds();
	for (FVoice& Voice : Voices)
	{
		// A procedural wave never ends by itself: it would go on playing silence.
		if (Voice.EndsAt > 0.0 && Now > Voice.EndsAt)
		{
			Voice.Speaker->Stop();
			Voice.EndsAt = 0.0;
		}
	}
	const int32 MusicBytes = static_cast<int32>(MusicClip.size() * sizeof(int16));
	if (bMusic && Music.Wave->GetAvailableAudioByteCount() < MusicBytes / 2)
	{
		Queue(*Music.Wave, MusicClip);
	}
}

void APeakSound::Shot(WeaponId Weapon, const FVector& At)
{
	if (Shots.IsValidIndex(static_cast<int32>(Weapon)))
	{
		PlayFree(Shots[static_cast<int32>(Weapon)], At, 1.0f, FMath::FRandRange(0.96f, 1.04f));
	}
}

void APeakSound::Step(const FVector& At, float Volume)
{
	if (!Steps.IsEmpty())
	{
		PlayFree(Steps[FMath::RandRange(0, Steps.Num() - 1)], At, Volume, FMath::FRandRange(0.9f, 1.1f));
	}
}

void APeakSound::Thud(const FVector& At, float Volume)
{
	PlayFree(ThudClip, At, Volume, FMath::FRandRange(0.94f, 1.0f));
}

void APeakSound::Groan(const FVector& At, float Volume)
{
	PlayFree(GroanClip, At, Volume, FMath::FRandRange(0.8f, 1.2f));
}

void APeakSound::Shout(const FVector& At, float Volume)
{
	if (!Shouts.IsEmpty())
	{
		PlayFree(Shouts[FMath::RandRange(0, Shouts.Num() - 1)], At, Volume, FMath::FRandRange(0.92f, 1.06f));
	}
}

void APeakSound::Ringing()
{
	PlayFree(RingClip, FVector::ZeroVector, 0.8f, 1.0f, false);
}

void APeakSound::StartMusic(const FVector& At)
{
	bMusic = true;
	Play(Music, MusicClip, At, 0.55f, 1.0f, true);
}

void APeakSound::StopMusic()
{
	bMusic = false;
	Music.Speaker->Stop();
	Music.Wave->ResetAudio();
}
