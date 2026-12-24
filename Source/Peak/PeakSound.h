#pragma once

#include "CoreMinimal.h"
#include "Core/Hearing.h"
#include "Core/Synth.h"
#include "Core/Weapons.h"
#include "GameFramework/Actor.h"
#include "PeakSound.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundWaveProcedural;

/**
 * Plays the computed sounds, dulled by the walls and floors between them and the player.
 * A fixed set of voices: the least important and oldest one gives way.
 */
UCLASS()
class PEAK_API APeakSound : public AActor
{
	GENERATED_BODY()

public:
	APeakSound();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void Shot(PeakCore::WeaponId Weapon, const FVector& At);
	/** At the feet. Louder than walking is a runner in heavy boots. */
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
		PeakCore::VoiceUse Use;
		FVector Source = FVector::ZeroVector;
		float Volume = 0.0f; // before the walls
		double Carry = 0.0;
		double NextListen = 0.0;
	};

	/** One sound to play. */
	struct FNoise
	{
		PeakCore::SoundKind Kind = PeakCore::SoundKind::Step;
		FVector At = FVector::ZeroVector;
		float Volume = 1.0f;
		float Pitch = 1.0f;
		double Carry = 0.0; // see MuffleThrough
		bool bInSpace = true;
	};

	/** What a trace has found, good for the next sounds from about the same place. */
	struct FKnownWall
	{
		FVector Ear = FVector::ZeroVector;
		FVector Source = FVector::ZeroVector;
		double Time = -1.0e9;
		bool bWall = false;
	};

	FVoice MakeVoice();
	void Play(FVoice& Voice, const PeakCore::Synth::Clip& Clip, const FNoise& Heard, const PeakCore::Muffle& Way);
	void PlayFree(const PeakCore::Synth::Clip& Clip, const FNoise& Heard, const PeakCore::Muffle& Way);
	/** What reaches the player from there. The source is at the height of a head. */
	PeakCore::Muffle Listen(const FVector& Source, double Carry, bool bStep = false);
	bool IsWalled(const FVector& Ear, const FVector& Source, double Floors, bool bStep);
	bool TraceWall(const FVector& Ear, const FVector& Source);
	/** Follows a long sound, because the player walks on while it plays. */
	void ListenAgain();
	FVector EarLocation() const;
	static void Queue(USoundWaveProcedural& Wave, const PeakCore::Synth::Clip& Clip);

	UPROPERTY() TObjectPtr<USoundAttenuation> Falloff;
	UPROPERTY() TArray<TObjectPtr<USoundWaveProcedural>> Waves;

	TArray<FVoice> Voices;
	FVoice Music;
	bool bMusic = false;

	PeakCore::TraceBudget Traces;
	FKnownWall KnownWalls[8];
	int32 NextKnownWall = 0;

	TArray<PeakCore::Synth::Clip> Shots; // one per weapon
	TArray<PeakCore::Synth::Clip> DistantShots; // the same from another floor
	TArray<PeakCore::Synth::Clip> Steps;
	TArray<PeakCore::Synth::Clip> RunningSteps;
	TArray<PeakCore::Synth::Clip> Shouts;
	PeakCore::Synth::Clip ThudClip;
	PeakCore::Synth::Clip GroanClip;
	PeakCore::Synth::Clip RingClip;
	PeakCore::Synth::Clip MusicClip;
};
