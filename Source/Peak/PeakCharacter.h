#pragma once

#include "CoreMinimal.h"
#include "Core/BodyModels.h"
#include "Core/Exposure.h"
#include "Core/Clamber.h"
#include "Core/CornerShot.h"
#include "Core/DoorEase.h"
#include "Core/Gait.h"
#include "Core/GroundRide.h"
#include "Core/HandLine.h"
#include "Core/HandSwap.h"
#include "Core/WeaponMotion.h"
#include "Core/HitMarks.h"
#include "Core/HitReaction.h"
#include "Core/Motion.h"
#include "Core/Mover.h"
#include "Core/Peek.h"
#include "Core/Physiology.h"
#include "Core/RunCarry.h"
#include "Core/ShotKick.h"
#include "Core/StockRest.h"
#include "Core/Weapons.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "PeakCharacter.generated.h"

class UCameraComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;
struct FPeakShape;

/** What a player or a bot wants to do this frame. Controllers fill it in, the character does what its body still can. */
struct FPeakIntent
{
	FVector2D Move = FVector2D::ZeroVector; // x forward, y right, length up to 1
	double LeanTargetDeg = 0.0;             // positive right, up to PeakCore::LeanPose::FullLeanDeg
	bool bSprint = false;
	bool bCrouch = false;
	bool bAim = false;
	bool bTrigger = false;
	bool bRound = false;                    // shoot round the corner with the head hidden
	bool bPull = false;                     // hold on to what is in front, of the player: the doors of the lift
	bool bGunUp = false;                    // has the gun at the shoulder because somebody may come, of the bots
	int32 HandSide = 0;                     // the hand that a bot wants on the trigger: 1 the right one, -1 the left one
	bool bAlert = true;                     // a bot without it expects nobody: he stands at ease and looks round with his head
	bool bFaces = false;                    // the body stands to FaceYaw while a bot looks elsewhere
	double FaceYaw = 0.0;                   // in the world
};

/** Walks with the legs of Core/Motion.h and not with the engine's: 85 kg when a person plays, and what GuardLegs can do for the crew. */
UCLASS()
class PEAK_API UPeakMovement : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
	virtual bool CanCrouchInCurrentState() const override;

	/** Written by the character every tick. */
	bool bLegs = false;  // somebody conscious stands on them
	bool bGuard = false; // and he is one of the crew
	double GunKg = 0.0;
	bool bReady = false; // aims or crouches, so a run ends sooner
	bool bOver = false;  // the player gets over a low wall, with this velocity
	FVector OverVelocity = FVector::ZeroVector;

private:
	PeakCore::LegDrive Legs;
};

/** A body with a gun. Used by the player and by the bots, with exactly the same rules. */
UCLASS()
class PEAK_API APeakCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	APeakCharacter(const FObjectInitializer& ObjectInitializer);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void OnJumped_Implementation() override;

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
	/** The gun goes to the other hand and shoulder, and back again if that is just happening. */
	void SwapHands();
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
	/** Sets off over a wall that is straight ahead, if his body can just now. */
	bool Climb(const PeakCore::LowWall& Wall);
	bool IsClimbing() const { return Over.Is(); }
	/** The jump button of the player: over a low wall if there is one ahead, or a plain jump. */
	void Leap() { LeapAsked = PeakCore::Clamber::Patience + 0.05; bLeapNew = true; }
	/** Whether MotionBricks made what this invader does right now. */
	bool MovesByModel() const { return bMoves && Moves.Made(); }
	PeakCore::Mover::Lack LacksModel() const { return bMoves ? Moves.Lacking() : PeakCore::Mover::Lack::Nothing; }
	/** 0 at the hip, 1 fully aimed. */
	double AimAlpha() const { return Ads; }
	/** The same, but 0 with the gun lowered in front of a wall. */
	double SightsUp() const { return Ads * Handling.Level(); }
	bool IsActive() const { return Vitals.Conscious(); }
	/** What the gun is doing at a corner. Only the player's gun rests on corners. */
	const PeakCore::CornerPeek& Peeking() const { return Corner; }
	const PeakCore::CornerShot& RoundCorner() const { return Outreach; }
	/** While the gun is out round a corner, looking turns the hand instead of the view. */
	void TurnHand(const FVector2D& Degrees) { Outreach.Turn(Degrees.X, Degrees.Y); HandTurned += Degrees * PeakCore::CornerTuning::HandSpeed.Now(); }
	const PeakCore::HandSwap& GunHands() const { return Swap; }
	/** How much the gun fires where the eye does not look: round an edge or over low cover. */
	/** Behind an edge that the button for it takes the gun round. */
	bool HiddenAtEdge() const { return Ready.Hidden(); }
	/** For the crosshair: how much of it is to be seen while a wall keeps the gun off level, and whether aiming or firing would bring it up from here. */
	double GunDown() const { return PeakCore::PeekTuning::ShowsClear && Handling.InHand() ? PeakCore::Ramp(FMath::Abs(Handling.UpDeg()), 8.0, 25.0) : 0.0; }
	bool GunWouldRise() const { return Ready.Free(); }
	double BlindShare() const { return FMath::Max(Corner.Blind(), Outreach.Top().Share()); }
	/** How hard the gun kicks as it is held now, against a shoulder. */
	double ClimbHeld() const;
	double KickHeld() const;
	/** The gun is in the hand for a look out to this side, 1 right or -1 left. */
	bool HandsReadyFor(int32 Side) const { return Swap.ReadyFor(Side); }
	/** The gun of a bot is up, and not down in front of the chest. */
	bool GunAtShoulder() const { return Across.AtShoulder(); }
	/** What the hands feel of where a gun round a corner points. Only of the player. */
	const PeakCore::HandLine& FeltAim() const { return Felt; }
	/** The gun as it is drawn now, for its outline round a corner. */
	PeakCore::WeaponId GunShown() const { return ShownGun; }
	const PeakCore::GunPose& GunPosed() const { return Handling.Pose(); }
	FTransform GunPlace() const;
	/** The way a bullet leaves the barrel now, before it spreads. */
	FVector BoreDirection() const;
	/** How the body moves: velocity, acceleration, distance walked, phase of the steps, feet that landed this frame, landing. */
	const PeakCore::BodyMotion& BodyInMotion() const { return Motion; }
	/** Hands this frame's wish to walk to the movement component, just before it moves. */
	void PushWalk(double DeltaSeconds);

	/** The frame of the body: origin between the feet, x forward, y right, z up. */
	FTransform BodyFrame() const;
	/** The gun as others see it. Only means something while armed. */
	PeakCore::HeldGun GunInBody() const;
	FVector EyeLocation() const;
	/** Where the eye would be at another lean angle, for deciding which way to peek. */
	FVector EyeLocationAtLean(double AngleDeg) const;
	/** A point on the body worth aiming at. */
	FVector ChestLocation() const;
	FVector HeadLocation() const;
	FVector MuzzleLocation() const;
	/** Where the barrel points. The sights may show something else, right after a shot or at a corner. */
	FVector MuzzleDirection() const;
	/** The present view including recoil. */
	FRotator ViewRotation() const;

	/** The last character that hit this one. */
	TWeakObjectPtr<APeakCharacter> LastAttacker;

private:
	void UpdateClimb(double DeltaSeconds, bool bConscious);
	/** Starts, goes on with and ends the way over a low wall, before the movement component moves. */
	void WorkLeap(const FVector& Way, double DeltaSeconds);
	/** What the player's capsule would stand on, and what it would run into. */
	bool GroundUnder(double X, double Y, double From, double To, double& Z) const;
	double WayFree(const FVector& From, const FVector& Direction, double Length) const;
	void UpdateMovement(double DeltaSeconds, const PeakCore::Function& Condition);
	void UpdateLean(double DeltaSeconds, const PeakCore::Function& Condition);
	/** Feels for the corner or cover in front and lets the gun, the hips and a crouch answer to it. */
	void WorkCorner(double DeltaSeconds, const PeakCore::Function& Condition);
	/** How far it is free from a place in the body frame, cm. */
	double FreeInBody(const FTransform& Frame, const PeakCore::Vec3& From, const PeakCore::Vec3& Direction, double Length) const;
	/** Steps, landing, crouch, and what they do to the head and the gun. */
	void UpdateMotion(double DeltaSeconds, const PeakCore::Function& Condition);
	/** The legs, the trunk and the arms: steps, hits and falls. */
	void UpdateGait(double DeltaSeconds, const PeakCore::Function& Condition);
	void UpdateView(double DeltaSeconds, const PeakCore::Function& Condition);
	void UpdateWeapon(double DeltaSeconds, const PeakCore::Function& Condition);
	/** Clicks, empty cases and the moving parts, after the gun has been placed. */
	void ShowHandling();
	void FlyCases(double DeltaSeconds);
	/** The gun is where the hands have it. For the player it is then drawn so near to the eye that no wall is in front of it. */
	void DrawNear(const FVector& Eye, double Elsewhere, double DeltaSeconds);
	/** A gun that nobody holds falls and lies there. */
	void DropGun(double DeltaSeconds);
	void UpdateBodyMeshes();
	/** The gun and the hands on it, as they are now. */
	PeakCore::GunHold HoldNow() const;
	void BuildBodyShapes();
	/** The body as boxes and balls, for when the engine cannot build the generated meshes. */
	void BuildBodyBoxes();
	void WearGear();
	void Fire(const PeakCore::Function& Condition);
	void Bleed(double DeltaSeconds);
	/** Across the body, away from a wall. */
	FVector SideWithRoom(const FVector& From) const;
	/** What runs out under a body that lies still. True once it goes there instead of dripping. */
	bool FillPool(double DeltaSeconds, const FVector& From);
	/** Smoke from the muzzle once the shooting stops. The player sees it against the light, right behind the front sight. */
	void SmokeBarrel(double DeltaSeconds, int32 Shots);
	void BuildWeaponMesh();
	/** Puts the glowing dot and its black blade on the front sight of the gun in hand. */
	void PlaceSightMark();
	/** Light that the room throws back at people, for their materials. */
	void UpdateFill(double DeltaSeconds);
	/** Everything drawn on a character starts here: it touches nothing and can be seen by all. */
	UStaticMeshComponent* AddModel(USceneComponent* Parent, UStaticMesh* Model);
	/** Gives a generated mesh to a component, each of its finishes from the list. */
	void Dress(UStaticMeshComponent* Part, const FPeakShape& Shape, const TArray<TObjectPtr<UMaterialInstanceDynamic>>& Finishes);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<USceneComponent> WeaponRoot;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BodyModels;  // in the order of PeakCore::BodyPiece, empty when boxes are drawn
	UPROPERTY() TObjectPtr<class UPeakPerson> Person;                 // the real model, drawn instead of BodyModels when it was imported
	UPROPERTY() TObjectPtr<UStaticMeshComponent> WeaponShape;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> BodyFinishes; // in the order of PeakCore::BodySlot
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> WeaponFinishes;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> GunParts;  // of the player, in the order of PeakCore::GunPart
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> SightPieces; // of the player: the blade, then the dot. Nobody else sees them
	UPROPERTY() TObjectPtr<UMaterialInterface> GunFinish;           // M_Gun; without it the parts wear WeaponFinishes
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> CaseModels; // in the order of Cases

	// The boxes. All of these stay empty while the generated meshes work.
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BodyParts;   // cylinder, cap, cap for each body capsule
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> WeaponParts;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Gear;        // of the crew only, in the order of PeakCore::GearParts
	UPROPERTY() TObjectPtr<UStaticMesh> BoxModel;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderModel;
	UPROPERTY() TObjectPtr<UStaticMesh> BallModel;

	/** Where the gun points relative to the view: sway, and whatever a hit does to it. */
	/** The hand against the view, for a gun round a corner. */
	FQuat HandTurn() const { return FRotator(Outreach.PitchDeg() + Recoil.PitchDeg() * KickToHand, Outreach.YawDeg() + Recoil.YawDeg() * KickToHand, Outreach.RollDeg()).Quaternion(); }
	FQuat GunOffset() const { return FRotator(Sway.Y + Reaction.PitchDeg(), Sway.X + Reaction.YawDeg(), 0.0).Quaternion(); }

	/** The eye with the body's movement in it. The camera, the gun and the shot all start here, so they always agree. */
	FVector ViewPoint() const;
	/** The line of sight of ViewRotation, with the head tilted around it by a turn. */
	FRotator ViewTilted() const;
	/** The same, or the turn of the head of somebody who collapses. */
	FQuat EyeTurn() const;

	PeakCore::Physiology Vitals;
	PeakCore::HitReaction Reaction;
	PeakCore::BodyPose Pose;
	PeakCore::LeanMotion Lean;
	PeakCore::CornerPeek Corner;
	PeakCore::LeanWeight GunWeight;
	PeakCore::HandSwap Swap;                       // which hand and shoulder have the gun
	PeakCore::PeekSide PeeksTo;                    // and the side that asks for one
	double LastLean = 0.0;                         // degrees at the last frame, for how fast the lean goes
	PeakCore::HandLine Felt;
	PeakCore::CornerShot Outreach;                 // the gun out alone, and the controller with it
	FVector2D HandTurned = FVector2D::ZeroVector;  // by the player, since the last frame
	double KickToHand = 0.0;                       // 1 while a shot throws the hand and not the head
	PeakCore::BodyMotion Motion;
	PeakCore::GroundRide Ride;  // of the player: the eye over stairs and kerbs
	PeakCore::Clamber Hop;      // over low walls
	PeakCore::DoorEase Door;    // past the frames of doors
	double LeapAsked = 0.0;     // seconds that the jump button still counts
	double LeapFloor = 0.0;     // where the feet stood last
	bool bLeapNew = false;      // and it was pressed just now
	PeakCore::Gait Stride;
	PeakCore::Mover Moves; // the invaders' own movement, laid over Stride while nothing hurts
	PeakCore::Vaulting Over; // a low wall, and until he is behind it nothing else moves him
	bool OnFeet() const;     // or on the way over a wall, which is no fall
	bool bMoves = false;   // and it has set this frame's bones
	PeakCore::StockRest Rested;   // an invader's stock lies on his vest and never goes into him
	PeakCore::Vec3 HeadAside;     // how far his head goes aside for it
	double ElbowOut = -1.0;       // and his firing elbow, degrees
	PeakCore::RunCarry Across;                     // the gun of somebody else who runs; the player's own is in Motion
	PeakCore::Sinking Seat;                        // to the floor, when a leg gives way
	PeakCore::WeaponMotion Handling;
	PeakCore::WeaponId ShownGun = PeakCore::WeaponId::M4A1; // differs from Held while one is put away for the other
	bool bGunOut = true;
	PeakCore::PatientTrigger Patience;
	bool bTriggerWas = false;
	bool bGunDropped = false;
	bool bGunLies = false;
	FTransform GunFell;
	FVector GunFallSpeed = FVector::ZeroVector;

	struct FCase
	{
		FVector At = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		FRotator Spin = FRotator::ZeroRotator; // degrees a second
		PeakCore::WeaponId From = PeakCore::WeaponId::M4A1;
		bool bFlying = false;
		bool bHeard = false;
	};
	TArray<FCase> Cases;
	int32 NextCase = 0;
	double BarrelSmoke = 0.0;                      // seconds that a hot barrel goes on smoking
	double SmokeWait = 0.0;
	PeakCore::BloodPool Pool;                      // under somebody who lies
	FVector PoolSide = FVector::ZeroVector;        // where it comes out from under the body
	int32 PoolMark = INDEX_NONE;                   // the mark that shows it
	double PoolWait = 0.0;
	PeakCore::SprintBreath Breath;
	bool bSprinting = false;
	PeakCore::WeaponAction Guns[static_cast<int32>(PeakCore::WeaponId::Count)];
	PeakCore::WeaponId Held = PeakCore::WeaponId::M4A1;

	PeakCore::Attire Wears = PeakCore::Attire::Guest;
	int32 PersonLook = 0;                          // which of the guards of OutlineData::Guard
	int32 LookIndex = 0;                           // of PeakCore::LookOf
	int32 Hands[2] = {-1, -1};                     // left and right, as drawn now: a HandShape, or 100 and the gun for a hand with its magazine, and 1000 more for the mesh of the other hand in a mirror
	double Grasp = 0.0;                            // 1 with both hands on the gun, 0 when they have let go
	double Cramped = 0.0;                          // 1 when only a dying hand still holds the gun

	uint32 Owned = ~0u;                            // one bit per weapon
	double Ads = 0.0;
	double GunSide = 13.0;                         // of the eye, without a corner, cm to the right, negative in the left hand
	PeakCore::LowReady Ready;                      // the gun near a wall, without a button
	PeakCore::MuzzleTip Tip;                       // and how steeply it points down there for who looks up or down
	PeakCore::StockPasses Passes;                  // a gun that is taken to a corner or back goes past under the picture
	std::vector<PeakCore::Vec3> Sleeves;           // both arms in the last frame, in the body's frame
	PeakCore::NearDrawing Nearer;                  // draws it and the arms in front of whatever they would be in
	FTransform GunHeld = FTransform::Identity;     // where the hands have it, in the body's frame and in its true size
	FVector SeenFrom = FVector::ZeroVector;        // and the eye that it is drawn for
	PeakCore::CornerCarry CornerWay;               // keeps the gun out of the wall beside a corner
	FVector GunAside = FVector::ZeroVector;        // the gun pushed out to a corner, cm in the world
	FVector GunLine = FVector::ZeroVector;         // beside the eye, where the line of the barrel begins
	double CrouchKept = 1.0;                       // less when aiming over low cover
	double SwayTime = 0.0;
	FVector2D Sway = FVector2D::ZeroVector;        // yaw, pitch in degrees
	PeakCore::ShotKick Recoil;                     // of the view
	FRotator LookedAt = FRotator::ZeroRotator;     // the control rotation as it was left last frame, to know what the hands did since
	bool bOutOfTheWay = false;                     // lying down, others walk over
	double Fill = 0.0;                             // of PeakCore::FillLight, as drawn
	double FillWait = 0.0;                         // seconds until it is looked up again
	double UnsteadyBlood = 0.0;                    // ml waiting to drip
};
