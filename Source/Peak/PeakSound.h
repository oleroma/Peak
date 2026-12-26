#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Core/CityLayout.h"
#include "Core/Hearing.h"
#include "Core/OtherFight.h"
#include "Core/SoundBank.h"
#include "Core/SoundPaths.h"
#include "Core/Weapons.h"
#include "GameFramework/Actor.h"
#include <atomic>
#include "PeakSound.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundWaveProcedural;
class USubmixEffectDynamicsProcessorPreset;

/**
 * Plays the recorded and computed sounds, dulled by the walls and floors between them and the player. Each comes from its place,
 * and the room answers from all around, see Echo.h.
 * What the place itself sounds like, tired ears and the limiter need no calls from anybody.
 * A fixed set of voices: the least important and oldest one gives way.
 */
UCLASS()
class PEAK_API APeakSound : public AActor
{
	GENERATED_BODY()

public:
	APeakSound();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	/** At the muzzle. The echo, the way through the air and a pump gun's action come by themselves. */
	void Shot(PeakCore::WeaponId Weapon, const FVector& At);
	/** At the feet. Louder than walking is a runner in heavy boots. */
	void Step(const FVector& At, float Volume);
	/**
	 * One foot coming down, better than Step. Weight is 1 for a man with a rifle; a hurt leg puts less on, a hard fall more.
	 * Unknown ground is looked up below the foot.
	 */
	void Footstep(const FVector& At, PeakCore::StepGait Gait, float Weight = 1.0f, PeakCore::StepGround Ground = PeakCore::StepGround::Unknown);
	/** Both feet after a fall, with the speed they hit the floor at. */
	void Land(const FVector& At, double SpeedCmps);
	/** One click of working a gun, for whoever animates the hands. */
	void Handle(PeakCore::WeaponId Weapon, PeakCore::GunStage Stage, const FVector& At);
	/** The same by the share of the reload done, 0 to 1, before and after this frame. Use this or Handle, not both. */
	void Reload(PeakCore::WeaponId Weapon, const FVector& At, double Before, double After);
	/** An empty case, when and where it reaches the floor. */
	void CaseDrop(PeakCore::WeaponId Weapon, const FVector& At);
	/** A bullet arriving at that speed in m/s. */
	void Impact(const FVector& At, PeakCore::Surface Material, double SpeedMps);
	void ImpactBody(const FVector& At);
	void Ricochet(const FVector& At);
	/** Every step of every bullet in flight. Heard only when it passes close to the ear. */
	void BulletPass(const FVector& From, const FVector& To, double SpeedMps);
	/** Every frame: exertion 0 to 1, beats a minute, and how badly the player is hurt, 0 to 1. A heart rate of 0 stops both. */
	void SetBody(double Exertion, double HeartRate, double Hurt);
	void Thud(const FVector& At, float Volume);
	void Groan(const FVector& At, float Volume);
	/** The doors of a lift, when somebody pulls them into motion and when they come to rest. */
	void LiftDoor(const FVector& At, bool bMoves);
	/** A body in armour going down there. */
	void Collapse(const FVector& Feet);
	/** A gun reaching the floor without its owner. */
	void GunDrop(PeakCore::WeaponId Weapon, const FVector& At);
	/** A gun set down on an edge, on purpose and softly. */
	void GunTouch(PeakCore::WeaponId Weapon, const FVector& At);
	/** Every frame while somebody dresses a wound, with the share done. */
	void Bandage(const FVector& At, double Done);
	/** One of the invaders, in his own language. The same Who always has the same voice, and never says two things at once. */
	void Speak(PeakCore::Bark What, const FVector& At, float Volume, uint32 Who);
	/** The same for somebody who has no name: an order. */
	void Shout(const FVector& At, float Volume);
	/** Inside the player's own head. */
	void Ringing();
	void StartMusic(const FVector& At);
	void StopMusic();
	/** The company's guards and the invaders stop shooting at each other for so long: for whatever must be heard alone. */
	void QuietOtherFight(double Seconds) { Others.Pause(Seconds); }

private:
	/** One sound to play. */
	struct FNoise
	{
		PeakCore::SoundKind Kind = PeakCore::SoundKind::Step;
		FVector At = FVector::ZeroVector;
		FVector Opening = FVector::ZeroVector; // with bAround: where it is heard from instead, see SoundPaths.h
		bool bAround = false;
		float Volume = 1.0f; // before the walls
		float Pitch = 1.0f;
		double Carry = 0.0; // see MuffleThrough
		bool bInSpace = true;
		bool bFar = false;      // carries across the street
		bool bFixedWay = false; // the way to the ear does not change while it plays
		int32 Room = INDEX_NONE; // a RoomKind that answers, or none
		double RoomGain = 1.0;
		const PeakCore::Synth::Clip* Rings = nullptr; // what the room answers to, if not the clip itself
		uint32 Speaker = 0;      // whose mouth it comes out of, for a voice

		const FVector& Place() const { return bAround ? Opening : At; }
	};

	struct FVoice
	{
		TObjectPtr<UAudioComponent> Speaker; // kept alive as a component of this actor
		TObjectPtr<USoundWaveProcedural> Wave; // kept alive by Waves
		PeakCore::VoiceUse Use;
		FNoise Heard;
		PeakCore::Muffle Way;    // as it is now
		PeakCore::Muffle Wanted; // where it is going, so that a corner does not switch the sound
		FVector Place = FVector::ZeroVector; // of the speaker
		double StartedAt = 0.0;
		double NextListen = 0.0;
		TArray<float> Peaks; // the highest point of each twentieth of a second, for the limiter
	};

	/** What a room answers to one clip. Made beside the game, then kept for the next time. */
	struct FAnswer
	{
		PeakCore::StereoClip Sound;
		std::atomic<bool> bReady{false};
		double UsedAt = 0.0;
	};
	using FAnswerPtr = TSharedPtr<FAnswer, ESPMode::ThreadSafe>;

	/** An answer that is still being made. */
	struct FAwaited
	{
		FAnswerPtr Answer;
		FNoise Heard;
		PeakCore::Muffle Way;
		double AskedAt = 0.0;
	};

	/** A sound without an end: it is queued again and again while it can be heard. */
	struct FBed
	{
		FVoice Voice;
		const std::vector<int16_t>* Loop = nullptr;
		float Level = 0.0f;
		bool bPlaying = false;
	};
	enum EBed : int32 { MusicBed, WindBed, CityBed, FireBed, HumBed, RingBed, BedCount };

	/** Still on its way: sound takes a second for 343 metres. */
	struct FLater
	{
		double Time = 0.0;
		const PeakCore::Synth::Clip* Sound = nullptr;
		FNoise Heard;
		PeakCore::Muffle Way;
	};

	/** What a trace has found, good for the next sounds from about the same place. */
	struct FKnownWall
	{
		FVector Ear = FVector::ZeroVector;
		FVector Source = FVector::ZeroVector;
		double Time = -1.0e9;
		double Hidden = 0.0;
	};

	/** Everything in Content/Sounds. What is missing there is computed. */
	void LoadRecordings();
	FVoice MakeVoice(int32 Channels);
	/** A compressor and a limiter behind everything, see MasterBus. */
	void MakeMaster();
	/** Fills the voice and starts it. */
	void Play(FVoice& Voice, const std::vector<int16_t>& Clip, const FNoise& Heard, const PeakCore::Muffle& Way);
	void PlayFree(const PeakCore::Synth::Clip& Clip, const FNoise& Heard, const PeakCore::Muffle& Way);
	void PlayLater(double Delay, const PeakCore::Synth::Clip& Clip, const FNoise& Heard, const PeakCore::Muffle& Way);
	/** Lets the room answer. The gain is against what Echo.h computes for it. */
	void AddRoom(FNoise& Heard, double Gain = 1.0) const;
	/** Plays the room's answer to a clip that starts now, or asks for it. */
	void Answer(const PeakCore::Synth::Clip& Clip, const FNoise& Heard, const PeakCore::Muffle& Way);
	void PlayAnswer(const FAnswer& Made, const FNoise& Heard, const PeakCore::Muffle& Way);
	FAnswerPtr FindAnswer(const PeakCore::Synth::Clip& Clip, int32 Room);
	/** Plays what has been made since the last frame and forgets what nobody has needed for long. */
	void UpdateAnswers();
	/** Around the head in stereo: the air, and what is only in the player's own ears. */
	static bool IsAroundEar(EBed Which) { return Which == WindBed || Which == CityBed || Which == RingBed; }
	static bool IsStereo(EBed Which) { return Which == WindBed || Which == CityBed; }
	void UpdateOtherFight(float DeltaSeconds);
	/** Any but the last one taken. */
	const PeakCore::Synth::Clip& Pick(const PeakCore::SoundBank::Clips& Kinds);
	/** What reaches the player of it, and through which opening. Lift is what is missing up to the height of a head. */
	PeakCore::Muffle Listen(FNoise& Heard, double Lift = 0.0, bool bStep = false);
	/** Through doors, holes and stairs instead of the wall, when that is louder. */
	PeakCore::Muffle ListenAround(FNoise& Heard, const FVector& Ear, const FVector& Source, const PeakCore::Muffle& Through);
	/** How much is in the way: 0 in view, 1 behind a wall, between them round a corner. */
	double HiddenBy(const FVector& Ear, const FVector& Source, double Floors, bool bStep);
	double TraceWall(const FVector& Ear, const FVector& Source);
	/** Slope is set to how likely a sole slips there. */
	PeakCore::StepGround GroundUnder(const FVector& Feet, double* Slope = nullptr) const;
	/** Whether that is in a lift shaft. */
	bool IsInShaft(const FVector& At) const;
	/** One piece of the broken building near the ear moves by a hand's breadth. */
	void Creak(const FVector& Ear);
	/** Follows a long sound, because the player walks on while it plays. */
	void ListenAgain();
	/** Sets the volume of everything: walls, distance, ducking, tired ears and a limit for the sum. */
	void Mix(float DeltaSeconds);
	void UpdateBed(EBed Which, const FVector& At, float Level, float DeltaSeconds);
	void StopBed(FBed& Bed);
	void ProbeRoom();
	/** Wind, fire and lamps around the player, and what the city does by itself. */
	void UpdatePlace(float DeltaSeconds);
	/** The boom of what lit the horizon a moment ago. */
	void HearFlash(const FVector& Ear, double Open);
	void UpdateBody(float DeltaSeconds);
	/** Where it is from the player: -1 left, 0 ahead, behind or at the ear, 1 right. */
	double SideOf(const FNoise& Heard) const;
	/** What is left of a voice's volume at the ear by distance alone, as the engine will work it out. */
	double DistanceGain(const FNoise& Heard, const FVector& Ear) const;
	FVector EarLocation() const;
	static void Queue(USoundWaveProcedural& Wave, const std::vector<int16_t>& Clip);

	int32 SoundSpace = 1; // see peak.SoundSpace
	UPROPERTY() TObjectPtr<USoundAttenuation> Falloff;
	UPROPERTY() TObjectPtr<USoundAttenuation> FarFalloff;
	UPROPERTY() TArray<TObjectPtr<USoundWaveProcedural>> Waves;
	UPROPERTY() TArray<TObjectPtr<USubmixEffectDynamicsProcessorPreset>> Master;

	PeakCore::SoundBank Bank;
	TArray<FVoice> Voices;
	TArray<FVoice> RoomVoices; // stereo, for the answers of the rooms
	TMap<TPair<const PeakCore::Synth::Clip*, int32>, FAnswerPtr> Answers;
	TArray<FAwaited> Awaited;
	TArray<TFuture<void>> Folding; // they read the bank, so nobody may leave before them
	FBed Beds[BedCount];
	TArray<FLater> Coming;
	int32 LastPick = 0;
	double Strained = 0.0; // see StrainAt, for where the ear is
	bool bEarInShaft = false;
	double NextSnap = 0.0;
	double Limit = 1.0;

	PeakCore::TraceBudget Traces;
	PeakCore::TraceBudget WayTraces{40.0, 16.0}; // to find the opening; each is remembered until the player moves on
	TUniquePtr<PeakCore::SoundPaths<PeakCore::NavNode>> Paths;
	FKnownWall KnownWalls[8];
	int32 NextKnownWall = 0;

	PeakCore::RoomProbe Probe;
	PeakCore::EarStrain Ears;
	PeakCore::Ducker Duck;
	PeakCore::BodyClock Body;
	PeakCore::PlaceClock Place{23};
	PeakCore::OtherFight Others{41};
	PeakCore::FightStage Fight;
	bool bPeace = false; // the party: nothing burns, nothing creaks
	bool bMusic = false;
	double BodyExertion = 0.0, BodyHeartRate = 0.0, BodyHurt = 0.0;
	double NextProbe = 0.0;
	double NextBandage = 0.0;
	double FlashUntil = 0.0;
	bool bFlashWas = false;
	double NextLook = 0.0; // for fires and lamps
	FVector NearFire = FVector::ZeroVector;
	FVector NearLamp = FVector::ZeroVector;
	float FireLevel = 0.0f;
	float HumLevel = 0.0f;
	TArray<FVector> LampSpots;
	FVector Shards[12]; // where panes broke lately
	int32 ShardCount = 0;
};
