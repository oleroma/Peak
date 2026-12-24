#pragma once

#include "CoreMinimal.h"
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
	void BulletMark(const FVector& At, const FVector& Normal, double RadiusCm);
	void Dust(const FVector& At, const FVector& Normal);
	/** A fire that burns for the rest of the game. Smoke rises to SmokeHeight above it, or not at all at 0. */
	void AddFire(const FVector& At, double RadiusCm, double SmokeHeightCm);
	/** Fires neither show nor light anything until the blast has happened. */
	void SetFiresBurning(bool bBurning);
	/** Tracers are drawn for one frame, so they are set again on every tick. */
	void SetTracers(const TArray<FTransform>& Tracers);

private:
	struct FParticle
	{
		FVector Position = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		double Life = 0.0;
		double Size = 0.0;
		bool bBlood = false;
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
	void Emit(const FVector& From, const FVector& Velocity, double Size, bool bBlood);
	void Stamp(UInstancedStaticMeshComponent* Mesh, int32& Next, int32 Limit, const FVector& At, const FVector& Normal, double RadiusCm);

	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> BloodDrops;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> DustGrains;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> BloodStains;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> BulletHoles;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> TracerLines;

	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Flames;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Smoke;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> FireLights; // one per fire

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
	int32 NextStain = 0;
	int32 NextHole = 0;
};
