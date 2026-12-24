#pragma once

#include "CoreMinimal.h"
#include "Core/Synth.h"
#include "Core/Weapons.h"
#include "GameFramework/Actor.h"
#include "PeakSound.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundWaveProcedural;

/** Plays the computed sounds. A fixed set of voices, the oldest one gives way. */
UCLASS()
class PEAK_API APeakSound : public AActor
{
	GENERATED_BODY()

public:
	APeakSound();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void Shot(PeakCore::WeaponId Weapon, const FVector& At);
	void Step(const FVector& At, float Volume);
	void Thud(const FVector& At, float Volume);
	void Groan(const FVector& At, float Volume);
	/** One of the crew, in no language. */
	void Shout(const FVector& At, float Volume);
	/** Inside the player's own head. */
	void Ringing();
	void StartMusic(const FVector& At);
	void StopMusic();

private:
	struct FVoice
	{
		TObjectPtr<UAudioComponent> Speaker; // kept alive as a component of this actor
		TObjectPtr<USoundWaveProcedural> Wave; // kept alive by Waves
		double EndsAt = 0.0;
	};

	FVoice MakeVoice();
	void Play(FVoice& Voice, const PeakCore::Synth::Clip& Clip, const FVector& At, float Volume, float Pitch, bool bInSpace);
	void PlayFree(const PeakCore::Synth::Clip& Clip, const FVector& At, float Volume, float Pitch, bool bInSpace = true);
	static void Queue(USoundWaveProcedural& Wave, const PeakCore::Synth::Clip& Clip);

	UPROPERTY() TObjectPtr<USoundAttenuation> Falloff;
	UPROPERTY() TArray<TObjectPtr<USoundWaveProcedural>> Waves;

	TArray<FVoice> Voices;
	FVoice Music;
	bool bMusic = false;

	TArray<PeakCore::Synth::Clip> Shots; // one per weapon
	TArray<PeakCore::Synth::Clip> Steps;
	TArray<PeakCore::Synth::Clip> Shouts;
	PeakCore::Synth::Clip ThudClip;
	PeakCore::Synth::Clip GroanClip;
	PeakCore::Synth::Clip RingClip;
	PeakCore::Synth::Clip MusicClip;
};
