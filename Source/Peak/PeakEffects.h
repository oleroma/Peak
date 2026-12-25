#pragma once

#include "CoreMinimal.h"
#include "Core/HitMarks.h"
#include "Core/Skyline.h"
#include "GameFramework/Actor.h"
#include "PeakEffects.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UStaticMesh;

/** Blood in the air and on surfaces, bullet marks, dust, tracers, fires, and what blows in through the holes. Instanced, with fixed limits. */
UCLASS()
class PEAK_API APeakEffects : public AActor
{
	GENERATED_BODY()

public:
	APeakEffects();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Throws droplets that fall and leave stains where they land. */
	void SprayBlood(const FVector& From, const FVector& Direction, int32 Count, double Speed);
	/** A drop straight down from a bleeding body. Volume is in millilitres. */
	void DripBlood(const FVector& From, double VolumeMl);
	/** A bullet through a body: a red mist that can be seen across a room, and drops both ways. Without an exit, Exit is null. */
	void FleshHit(const FVector& Entry, const FVector* Exit, const FVector& Direction);
	/** Blood that spreads under somebody who lies still. Starts a new one for INDEX_NONE and gives its number, or INDEX_NONE without a floor. */
	int32 SpreadPool(int32 Pool, const FVector& Above, double VolumeMl);
	/** The hole a bullet makes, by what it is made in. Joules is what the bullet had left. */
	void BulletMark(const FVector& At, const FVector& Normal, PeakCore::Surface Made, double Joules, bool bComesOut);
	/** What a bullet throws out of a surface: dust, splinters, shards or sparks, whichever the surface there is made of. */
	void Dust(const FVector& At, const FVector& Normal);
	/** Fire at the muzzle that lights the room for a frame, then a thread of smoke. Joules is the energy of the shot. */
	void MuzzleFlash(const FVector& At, const FVector& Direction, double Joules, bool bOwnGun);
	/** A thread of smoke from a hot barrel or an open breech. */
	void GunSmoke(const FVector& At, const FVector& Velocity, double Size);
	/** A fire that burns for the rest of the game. Smoke rises to SmokeHeight above it, or not at all at 0. */
	void AddFire(const FVector& At, double RadiusCm, double SmokeHeightCm);
	/** Fires neither show nor light anything until the blast has happened. */
	void SetFiresBurning(bool bBurning);
	/** Tracers are drawn for one frame, so they are set again on every tick. */
	void SetTracers(const TArray<FTransform>& Tracers);

private:
	enum class EBit : uint8 { Blood, Grit, Splinter, Shard, Spark, Count };

	struct FParticle
	{
		FVector Position = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		double Life = 0.0;
		double Size = 0.0;
		EBit Kind = EBit::Grit;
	};

	/** A soft ball of dust or powder smoke that spreads and thins. */
	struct FPuff
	{
		FVector Position = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		double Age = 0.0;
		double Seconds = 0.0;
		double Size = 0.0;   // radius at the start, cm
		double Growth = 0.0; // cm per second
	};

	/** A light that is there for a moment. */
	struct FGlint
	{
		double Age = 1.0;
		float Brightness = 0.0f; // candela
		bool bMuzzle = false;
	};

	struct FFire
	{
		FVector At = FVector::ZeroVector;
		double Radius = 0.0;
		double SmokeHeight = 0.0;
		double Seed = 0.0;
		float Brightness = 0.0f;
	};

	void AnimateFires();
	/** Paper and ash in the holes near the player, and sparks where cables were cut. */
	void AnimateHoles();
	void HangWires();
	FVector Eye() const;
	/** Dim red strips on the landings of the stairs. They run on batteries, so they outlast the power. */
	void HangEmergencyStrips();
	void AnimateStrips();
	void AnimateBits(double DeltaSeconds);
	void AnimatePuffs(double DeltaSeconds);
	void AnimateGlints(double DeltaSeconds);
	/** Unreal leaves out what it draws for the first time, so every effect is drawn once at the start, too small to see. */
	void Rehearse(double DeltaSeconds);
	void Emit(const FVector& From, const FVector& Velocity, double Size, EBit Kind);
	void Puff(int32 Kind, const FVector& From, const FVector& Velocity, double Size, double Growth, double Seconds);
	/** Lights up for a moment. The oldest one gives way. */
	void Glint(const FVector& At, const FLinearColor& Color, float Brightness, float Radius, bool bMuzzle);
	void Stamp(UInstancedStaticMeshComponent* Mesh, int32& Next, int32 Limit, const FVector& At, const FVector& Normal, double RadiusCm);

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Bits; // one per EBit
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> BloodStains;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> BulletHoles; // one per PeakCore::MarkKind
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> BloodPools;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> TracerLines;

	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Flames;
	UPROPERTY() TObjectPtr<UStaticMesh> Card;
	bool bMarkCards = false;
	bool bFlameCards = false; // sheets of fire, or plain blobs without their material
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Smoke;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> FireLights; // one per fire
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> PuffMeshes; // dust, powder smoke, mist of blood
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> MuzzleFire; // the tongue from the side
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> MuzzleStar; // the same fire looking into the muzzle
	bool bFlashCards = false; // or plain blobs without their material
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> GlintLights;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Strips;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> StripLights;

	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Paper;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Ash;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Wires;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Sparks;
	UPROPERTY() TObjectPtr<UPointLightComponent> SparkLight;
	TArray<PeakCore::Hole> Holes;
	bool bHolesShown = true;

	TArray<FFire> Fires;
	bool bFiresBurn = true;
	TArray<FParticle> Particles;
	bool bParticlesShown = false;
	int32 NextParticle = 0;
	TArray<FPuff> Puffs[3]; // in the order of PuffMeshes
	int32 NextPuff[3] = {0, 0, 0};
	bool bPuffsShown[3] = {false, false, false};
	TArray<FGlint> Glints;  // one per GlintLights
	int32 NextGlint = 0;
	bool bFlameShown = false;
	double RehearsalSeconds = 2.0; // left of the start, see Rehearse
	TArray<FVector> Landings;
	double StripWait = 0.0;
	int32 NextStain = 0;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> SampleCase; // there only for the rehearsal
	TArray<UInstancedStaticMeshComponent*> RehearsedMarks; // only compared and moved in the first two seconds
	int32 NextHole[static_cast<int32>(PeakCore::MarkKind::Count)] = {};
	int32 NextPool = 0;
};
