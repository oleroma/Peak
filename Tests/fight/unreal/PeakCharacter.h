#pragma once
#include "PeakTypes.h"
#include "Core/Anatomy.h"
#include "Core/Exposure.h"
#include "Core/HandSwap.h"
#include "Core/HitReaction.h"
#include "Core/Motion.h"
#include "Core/Physiology.h"
#include "Core/RunCarry.h"
#include "Core/Weapons.h"

struct FPeakIntent
{
	FVector2D Move;
	double LeanTargetDeg = 0.0;
	bool bSprint = false, bCrouch = false, bAim = false, bTrigger = false, bGunUp = false, bAlert = true, bFaces = false;
	int32 HandSide = 0;
	double FaceYaw = 0.0;
};

/** A body that walks, leans, shoots and is hit by the rules of Core, without anything that is only drawn. */
class APeakCharacter : public APawn
{
public:
	FPeakIntent Intent;
	int32 Team = 0;
	TWeakObjectPtr<APeakCharacter> LastAttacker;

	void Step(double Dt);
	bool Climb(const PeakCore::LowWall& Wall);
	bool IsClimbing() const { return ClimbLeft > 0.0; }
	void Equip(PeakCore::WeaponId Id) { Gun.Equip(Id); }
	void Reload() { if (IsActive()) { Gun.StartReload(); if (Gun.Reloading()) { Vitals.CancelTreatment(); } } }
	void ToggleTreatment() { if (Vitals.Treating()) { Vitals.CancelTreatment(); } else if (Vitals.StartTreatment()) { Gun.CancelReload(); } }
	void TakeBullet(const PeakCore::TissueTrack& Track, APeakCharacter* Shooter);

	const PeakCore::Physiology& Body() const { return Vitals; }
	const PeakCore::WeaponAction& Weapon() const { return Gun; }
	bool InShock() const { return Reaction.Shocked(); }
	double LeanDeg() const { return Pose.Lean.AngleDeg; }
	const PeakCore::BodyPose& BodyPosture() const { return Pose; }
	double AimAlpha() const { return Ads; }
	bool IsActive() const { return Vitals.Conscious(); }
	bool IsArmed() const { return true; }
	bool IsPlayerControlled() const { return Team == 0; }
	FVector GetVelocity() const { return Velocity; }
	FTransform BodyFrame() const { return FTransform(FRotator(0.0, Rotation.Yaw, 0.0), Feet); }
	PeakCore::HeldGun GunInBody() const { return {{25, 8 * Swap.Side(), 138 - Pose.Lean.Posture.TorsoDrop()}, Peak::ToCore(BodyFrame().InverseTransformPosition(MuzzleLocation()))}; }
	FVector EyeLocation() const { return BodyFrame().TransformPosition(Peak::ToUnreal(Pose.EyePoint())); }
	FVector EyeLocationAtLean(double Deg) const { PeakCore::LeanPose Other = Pose.Lean; Other.AngleDeg = Deg; return BodyFrame().TransformPosition(Peak::ToUnreal(Other.Eye())); }
	FVector ChestLocation() const { return BodyFrame().TransformPosition(Peak::ToUnreal(Pose.TorsoPoint({0, 0, 130}))); }
	FVector HeadLocation() const { return BodyFrame().TransformPosition(Peak::ToUnreal(Pose.TrunkPoint({0, 0, 166}))); }
	FVector MuzzleLocation() const;
	const PeakCore::HandSwap& GunHands() const { return Swap; }
	bool HandsReadyFor(int32 Side) const { return Swap.ReadyFor(Side); }
	bool GunAtShoulder() const { return Across.AtShoulder(); }
	FRotator ViewRotation() const;

	void Place(const FVector& At) { Feet = At; Location = At + FVector(0, 0, 90); }

	PeakCore::Physiology Vitals;
	PeakCore::HitReaction Reaction;
	PeakCore::BodyPose Pose;
	PeakCore::WeaponAction Gun;
	PeakCore::HandSwap Swap;
	PeakCore::RunCarry Across;
	PeakCore::LegDrive Legs;
	FVector Feet, Velocity;
	FVector2D Recoil, Sway;
	bool bUnhurt = false;
	double Ads = 0.0, SwayTime = 0.0;
	double LastPace = 0.0, Brakes = 0.0;
	int32 Shots = 0, Hits = 0, MatesHit = 0;
	double Blocked = 0.0; // seconds of wanting to walk and standing still
	FVector StuckPlace;
	double StuckAtTime = 0.0;
	double LongestBlocked = 0.0, Walked = 0.0;
	double ClimbLeft = 0.0; // cm on the way over a wall
	FVector ClimbWay;
	int32 Climbed = 0;
};
