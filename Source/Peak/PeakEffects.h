#pragma once

#include "CoreMinimal.h"
#include "Core/Fires.h"
#include "Core/HitMarks.h"
#include "Core/Skyline.h"
#include "GameFramework/Actor.h"
#include "PeakEffects.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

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
	/** Blood that spreads under somebody who lies still. Starts a new one for INDEX_NONE and gives its number, or INDEX_NONE without a floor. Side is where it comes out from under the body. */
	int32 SpreadPool(int32 Pool, const FVector& Above, const FVector& Side, double VolumeMl);
	/** The hole a bullet makes, by what it is made in. Joules is what the bullet had left. */
	void BulletMark(const FVector& At, const FVector& Normal, PeakCore::Surface Made, double Joules, bool bComesOut);
	/** What a bullet throws out of a surface: dust, splinters, shards or sparks, whichever the surface there is made of. */
	void Dust(const FVector& At, const FVector& Normal);
	/** Fire at the muzzle that lights the room for a frame, then a thread of smoke. Joules is the energy of the shot. */
	void MuzzleFlash(const FVector& At, const FVector& Direction, double Joules, bool bOwnGun, double Nearer = 1.0);
	/** A thread of smoke from a hot barrel or an open breech. */
	void GunSmoke(const FVector& At, const FVector& Velocity, double Size);
	/** A fire that burns for the rest of the game. Its smoke fills the room above it, or rises into the open. */
	void AddFire(const PeakCore::CityLayout& City, const PeakCore::Fire& Fire);
	/** Fires neither show nor light anything until the blast has happened. */
	void SetFiresBurning(bool bBurning);
	/** Tracers are drawn for one frame, so they are set again on every tick. */
	void SetTracers(const TArray<FTransform>& Tracers);

private:
	/** Whether a pool this wide still lies on its floor and ends at the walls. */
	bool HasRoom(const FTransform& Mark, double RadiusCm) const;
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
		double Seed = 0.0;
		PeakCore::FireRoom Room;
		PeakCore::FireCard Main; // its tallest flames, whose beat the light follows
		PeakCore::Plume Smoke;
		PeakCore::FireShine Shine;
		float Lit = 0.0f; // its light comes and goes softly, 0 to 1
	};

	/** Ash or a sheet of paper on its way down to the street. */
	struct FFlake
	{
		FVector Position = FVector::ZeroVector;
		double Floor = 0.0;
		double Life = 0.0;
		bool bOpen = false; // under the sky. The others wait and try again
	};

	void AnimateFires(double DeltaSeconds);
	/** The burnt flipbooks of flames and smoke, on cards around each fire that is drawn. */
	void ShowSheets(const FVector& View);
	void AnimateFireSparks(const TArray<int32>& Nearest);
	/** Sets up the lamp of a fire for the present graphics level. */
	void DressFireLight(int32 Index);
	void AnimateAsh(double DeltaSeconds);
	/** The shock of a blast far away: dust comes off the ceilings. */
	void AnimateTremor();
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
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Sheets; // one per PeakCore::FireSheet
	bool bSheets = false; // the flipbooks are imported. They then stand in for Flames and Smoke
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> FireSparks;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> EmberBeds; // what lies at the foot of a fire and glows
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Smoke;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> FallingAsh;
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
	PeakCore::FireRoster Roster; // which of them are drawn
	double RosterWait = 0.0;
	int32 Drawn[PeakCore::FireSlots]; // the fire whose numbers the cards of a slot carry
	bool bSheetShown[static_cast<int32>(PeakCore::FireSheet::Count)] = {};
	bool bFireSparksShown = false;
	bool bRealLight = false; // the lamps of the fires are those of Core/Lamps.h
	TArray<FFlake> Flakes;
	bool bFlakesShown = false;
	double LastTremor = -1.0; // the slot of the last one
	bool bTracersShown = false;
	bool bFiresBurn = true;
	TArray<FParticle> Particles;
	bool bParticlesShown = false;
	bool bKindShown[static_cast<int32>(EBit::Count)] = {}; // whether the mesh of that kind still shows bits from the last frame
	int32 NextParticle = 0;
	bool bDriftShown = false;  // paper and ash
	bool bSparksShown = false; // of the cut cables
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
