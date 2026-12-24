#pragma once

#include "CoreMinimal.h"
#include "Core/HitReaction.h"
#include "Core/Physiology.h"
#include "Core/Weapons.h"
#include "GameFramework/Character.h"
#include "PeakCharacter.generated.h"

class UCameraComponent;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;

/** What a player or a bot wants to do this frame. Controllers fill it in, the character does what its body still can. */
struct FPeakIntent
{
	FVector2D Move = FVector2D::ZeroVector; // x forward, y right, length up to 1
	double LeanTargetDeg = 0.0;             // positive right, up to PeakCore::LeanPose::FullLeanDeg
	bool bSprint = false;
	bool bCrouch = false;
	bool bAim = false;
	bool bTrigger = false;
};

/** A body with a gun. Used by the player and by the bots, with exactly the same rules. */
UCLASS()
class PEAK_API APeakCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	APeakCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Landed(const FHitResult& Hit) override;

	/** Written by the controller every tick. View direction comes from the control rotation. */
	FPeakIntent Intent;

	/** 0 is the player, 1 the opponents, 2 the guests, who have no mind of their own. */
	int32 Team = 0;

	/** Does nothing with a weapon this person does not have. */
	void Equip(PeakCore::WeaponId Weapon);
	/** Everyone starts with every weapon. The story takes them away and hands them out. */
	void Disarm();
	void Give(PeakCore::WeaponId Weapon);
	bool HasWeapon(PeakCore::WeaponId Weapon) const { return (Owned & (1u << static_cast<uint32>(Weapon))) != 0; }
	bool IsArmed() const { return HasWeapon(Held); }
	void EquipNext(int32 Step);
	void Reload();
	void ToggleTreatment();

	/** Applies a projectile's path through the body. Direction is the bullet's, in world space. */
	void TakeBullet(const PeakCore::TissueTrack& Track, const FVector& WorldDirection, APeakCharacter* Shooter);

	/** Runs a ray in world space (cm, unit direction) through the body in its present pose. */
	PeakCore::TissueTrack Probe(const FVector& Start, const FVector& Direction, double LengthCm, const PeakCore::Cartridge& Round, double SpeedMps) const;

	const PeakCore::Physiology& Body() const { return Vitals; }
	const PeakCore::WeaponAction& Weapon() const { return Guns[static_cast<int32>(Held)]; }
	/** Just hit: the aim is gone for a moment. */
	bool InShock() const { return Reaction.Shocked(); }
	double LeanDeg() const { return Lean.AngleDeg; }
	const PeakCore::BodyPose& BodyPosture() const { return Pose; }
	/** 0 at the hip, 1 fully aimed. */
	double AimAlpha() const { return Ads; }
	bool IsActive() const { return Vitals.Conscious(); }

	/** The frame of the body: origin between the feet, x forward, y right, z up. */
	FTransform BodyFrame() const;
	FVector EyeLocation() const;
	/** Where the eye would be at another lean angle, for deciding which way to peek. */
	FVector EyeLocationAtLean(double AngleDeg) const;
	/** A point on the body worth aiming at. */
	FVector ChestLocation() const;
	FVector HeadLocation() const;
	FVector MuzzleLocation() const;
	/** The present view including recoil. */
	FRotator ViewRotation() const;

	/** The last character that hit this one. */
	TWeakObjectPtr<APeakCharacter> LastAttacker;

private:
	void UpdateMovement(double DeltaSeconds, const PeakCore::Function& Condition);
	void UpdateLean(double DeltaSeconds, const PeakCore::Function& Condition);
	void UpdateView(double DeltaSeconds, const PeakCore::Function& Condition);
	void UpdateWeapon(double DeltaSeconds, const PeakCore::Function& Condition);
	void UpdateBodyMeshes();
	void Dress();
	void WearGear();
	void Fire(const PeakCore::Function& Condition);
	void Bleed(double DeltaSeconds);
	void BuildWeaponMesh();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<USceneComponent> WeaponRoot;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BodyParts;   // in the order of PeakCore::BodyPiece, null where there is none
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> WeaponParts;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Gear;        // of the crew only, in the order of PeakCore::GearParts
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> WeaponFinishes;
	UPROPERTY() TObjectPtr<UStaticMesh> GearBall;
	UPROPERTY() TObjectPtr<UStaticMesh> WeaponBox;
	UPROPERTY() TObjectPtr<UStaticMesh> WeaponCylinder;

	/** Where the gun points relative to the view: sway, and whatever a hit does to it. */
	FQuat GunOffset() const { return FRotator(Sway.Y + Reaction.PitchDeg(), Sway.X + Reaction.YawDeg(), 0.0).Quaternion(); }

	PeakCore::Physiology Vitals;
	PeakCore::HitReaction Reaction;
	PeakCore::BodyPose Pose;
	PeakCore::LeanMotion Lean;
	PeakCore::WeaponAction Guns[static_cast<int32>(PeakCore::WeaponId::Count)];
	PeakCore::WeaponId Held = PeakCore::WeaponId::M4A1;

	uint32 Owned = ~0u;                            // one bit per weapon
	double Ads = 0.0;
	double Retract = 0.0;                          // gun pulled back from a wall in front, cm
	double SwayTime = 0.0;
	FVector2D Sway = FVector2D::ZeroVector;        // yaw, pitch in degrees
	FVector2D Recoil = FVector2D::ZeroVector;      // yaw, pitch in degrees, recovering
	FVector2D RecoilShown = FVector2D::ZeroVector;
	double FallSpeed = 0.0;
	bool bOutOfTheWay = false;                     // lying down, others walk over
	double UnsteadyBlood = 0.0;                    // ml waiting to drip
};
