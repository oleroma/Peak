#include "PeakCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/Gear.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "PeakBallistics.h"
#include "PeakBodyMesh.h"
#include "PeakEffects.h"
#include "PeakGameMode.h"
#include "PeakSound.h"
#include "PeakTypes.h"
#include "UObject/ConstructorHelpers.h"

using namespace PeakCore;

namespace PeakBody
{
constexpr double WalkSpeed = 330.0;
constexpr double SprintSpeed = 620.0;
constexpr double CrouchSpeed = 170.0;
constexpr double LeanDegPerSecond = 420.0;
constexpr float HipFov = 90.0f;
constexpr float AimFov = 65.0f;
}

APeakCharacter::APeakCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = false; // Tick turns the body, for player and bots alike

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(30.0f, 90.0f);
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore); // bullets test the body itself

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->NavAgentProps.bCanCrouch = true;
	Movement->SetCrouchedHalfHeight(64.0f);
	Movement->MaxStepHeight = 45.0f;
	Movement->SetWalkableFloorAngle(46.0f);
	Movement->MaxAcceleration = 1700.0f;
	Movement->BrakingDecelerationWalking = 1500.0f;
	Movement->GroundFriction = 7.0f;
	Movement->JumpZVelocity = 380.0f;
	Movement->AirControl = 0.15f;
	Movement->bRunPhysicsWithNoController = true; // guests walk and the dead fall without one

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Capsule);
	Camera->bUsePawnControlRotation = false;
	Camera->SetFieldOfView(PeakBody::HipFov);

	WeaponRoot = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponRoot"));
	WeaponRoot->SetupAttachment(Capsule);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	const auto MakePart = [this](USceneComponent* Parent, const FString& Name, UStaticMesh* Shape)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(*Name);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Shape);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		return Part;
	};
	for (int32 Index = 0; Index < static_cast<int32>(BodyPiece::Count); ++Index)
	{
		BodyParts.Add(MakePart(Capsule, FString::Printf(TEXT("Body%d"), Index), nullptr));
	}
	GearBall = Sphere.Object;
	WeaponBox = Cube.Object;
	WeaponCylinder = Cylinder.Object;
	for (int32 Index = 0; Index < MaxWeaponParts; ++Index)
	{
		WeaponParts.Add(MakePart(WeaponRoot, FString::Printf(TEXT("Weapon%d"), Index), Cube.Object));
	}
	for (int32 Index = 0; Index < static_cast<int32>(WeaponId::Count); ++Index)
	{
		Guns[Index].Equip(static_cast<WeaponId>(Index));
	}
}

void APeakCharacter::BeginPlay()
{
	Super::BeginPlay();
	Dress();
	if (Team == 1)
	{
		WearGear();
	}
	// In the order of WeaponPart::Finish. Worn steel is only partly metallic, because full metal goes black without reflections.
	struct FFinish { FLinearColor Color; float Roughness; float Metallic; };
	static const FFinish Finishes[] = {
		{FLinearColor(0.02f, 0.02f, 0.022f), 0.42f, 0.0f},
		{FLinearColor(0.09f, 0.09f, 0.095f), 0.35f, 0.4f},
		{FLinearColor(0.2f, 0.085f, 0.035f), 0.5f, 0.0f},
		{FLinearColor(0.035f, 0.035f, 0.033f), 0.7f, 0.0f},
		{FLinearColor(0.75f, 0.75f, 0.68f), 0.6f, 0.0f}};
	for (const FFinish& Finish : Finishes)
	{
		UMaterialInstanceDynamic* Material = Peak::MakeMaterial(this, WeaponFinishes.Num() == 4 ? TEXT("M_Glow") : TEXT("M_Body"), Finish.Color); // sight paint glows, or it is lost at night
		if (Material)
		{
			Material->SetScalarParameterValue(TEXT("Roughness"), Finish.Roughness);
			Material->SetScalarParameterValue(TEXT("Metallic"), Finish.Metallic);
		}
		WeaponFinishes.Add(Material);
	}
	BuildWeaponMesh();
	if (APeakGameMode* Game = APeakGameMode::Get(this))
	{
		Game->Register(this);
	}
}

/** Civilian clothes, and which of the pieces this person has at all. */
void APeakCharacter::Dress()
{
	static const FLinearColor Shirts[] = {
		FLinearColor(0.16f, 0.028f, 0.03f), FLinearColor(0.035f, 0.07f, 0.16f), FLinearColor(0.38f, 0.37f, 0.33f),
		FLinearColor(0.04f, 0.11f, 0.08f), FLinearColor(0.2f, 0.13f, 0.05f)};
	static const FLinearColor HairColors[] = {FLinearColor(0.012f, 0.009f, 0.007f), FLinearColor(0.045f, 0.024f, 0.013f), FLinearColor(0.14f, 0.085f, 0.04f), FLinearColor(0.16f, 0.155f, 0.15f)};
	const auto Any = [](const auto& Colors) { return Colors[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(Colors)) - 1)]; };
	// In the order of BodyFabric.
	const FLinearColor Colors[] = {FLinearColor(0.42f, 0.24f, 0.16f), Any(HairColors), Team == 0 ? FLinearColor(0.07f, 0.09f, 0.12f) : Any(Shirts),
		FLinearColor(0.055f, 0.06f, 0.075f), FLinearColor(0.03f, 0.024f, 0.02f)};
	static constexpr float Roughness[] = {0.55f, 0.7f, 0.92f, 0.95f, 0.5f};
	TArray<UMaterialInstanceDynamic*> Fabrics;
	for (int32 Index = 0; Index < static_cast<int32>(BodyFabric::Count); ++Index)
	{
		UMaterialInstanceDynamic* Material = Peak::MakeMaterial(this, TEXT("M_Body"), Colors[Index]);
		if (Material)
		{
			Material->SetScalarParameterValue(TEXT("Roughness"), Roughness[Index]);
		}
		Fabrics.Add(Material);
	}
	for (int32 Index = 0; Index < BodyParts.Num(); ++Index)
	{
		const BodyPiece Piece = static_cast<BodyPiece>(Index);
		// Masks and helmets need a head without a nose or hair, or both would come through.
		const bool bMissing = Team == 1 ? Piece == BodyPiece::Head || Piece == BodyPiece::Hair : Piece == BodyPiece::HoodedHead;
		if (bMissing)
		{
			BodyParts[Index]->SetVisibility(false);
			continue;
		}
		BodyParts[Index]->SetStaticMesh(Peak::BodyMesh(Piece));
		for (int32 Slot = 0; Slot < BodyParts[Index]->GetNumMaterials(); ++Slot)
		{
			BodyParts[Index]->SetMaterial(Slot, Fabrics[Peak::FabricOf(Piece, Slot)]);
		}
		// The camera sits inside the head. The player still sees their own legs and shadow.
		BodyParts[Index]->SetOwnerNoSee(Piece < BodyPiece::Hips || Piece == BodyPiece::Arms);
		BodyParts[Index]->bCastHiddenShadow = true;
	}
}

void APeakCharacter::WearGear()
{
	constexpr int32 ShadowParts = 7; // the small ones are inside the shadow of the big ones
	TArray<UMaterialInstanceDynamic*> Finishes;
	for (int32 Index = 0; Index < static_cast<int32>(GearFinish::Count); ++Index)
	{
		const GearLook& Look = LookOf(static_cast<GearFinish>(Index));
		UMaterialInstanceDynamic* Material = Peak::MakeMaterial(this, TEXT("M_Body"), FLinearColor(static_cast<float>(Look.Red), static_cast<float>(Look.Green), static_cast<float>(Look.Blue)));
		if (Material)
		{
			Material->SetScalarParameterValue(TEXT("Roughness"), static_cast<float>(Look.Roughness));
		}
		Finishes.Add(Material);
	}
	for (int32 Index = 0; Index < BodyParts.Num(); ++Index)
	{
		for (int32 Slot = 0; Slot < BodyParts[Index]->GetNumMaterials(); ++Slot)
		{
			const int32 Fabric = Peak::FabricOf(static_cast<BodyPiece>(Index), Slot);
			BodyParts[Index]->SetMaterial(Slot, Finishes[static_cast<int32>(BodyFinish(static_cast<BodyPiece>(Index), static_cast<BodyFabric>(Fabric)))]);
		}
	}
	for (const GearPart& Part : GearParts())
	{
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
		Piece->SetupAttachment(GetCapsuleComponent());
		Piece->SetStaticMesh(Part.Shape == GearShape::Box ? WeaponBox : Part.Shape == GearShape::Cylinder ? WeaponCylinder : GearBall);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetGenerateOverlapEvents(false);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetOwnerNoSee(true);
		Piece->SetCastShadow(Gear.Num() < ShadowParts);
		Piece->SetMaterial(0, Finishes[static_cast<int32>(Part.Finish)]);
		Piece->RegisterComponent();
		Gear.Add(Piece);
	}
}

void APeakCharacter::BuildWeaponMesh()
{
	const std::vector<WeaponPart>& Parts = Weapon().Spec().Parts;
	for (int32 Index = 0; Index < WeaponParts.Num(); ++Index)
	{
		UStaticMeshComponent* Block = WeaponParts[Index];
		const bool bUsed = IsArmed() && Index < static_cast<int32>(Parts.size());
		Block->SetVisibility(bUsed);
		if (bUsed)
		{
			const WeaponPart& Part = Parts[static_cast<size_t>(Index)];
			FQuat Turn = FRotator(Part.PitchDeg, Part.YawDeg, Part.RollDeg).Quaternion();
			FVector Size = Peak::ToUnreal(Part.Size);
			if (Part.Shape == PartShape::Cylinder)
			{
				// The engine's cylinder stands on z, the gun's lie along x.
				Turn = Turn * FRotator(-90.0, 0.0, 0.0).Quaternion();
				Size = FVector(Size.Z, Size.Y, Size.X);
			}
			Block->SetStaticMesh(Part.Shape == PartShape::Cylinder ? WeaponCylinder : WeaponBox);
			Block->SetRelativeLocationAndRotation(Peak::ToUnreal(Part.Center), Turn);
			Block->SetRelativeScale3D(Size / 100.0);
			// Sights, pins and triggers are too small for their shadows to be seen.
			Block->SetCastShadow(FMath::Max3(Part.Size.x, Part.Size.y, Part.Size.z) > 6.0);
			if (WeaponFinishes.IsValidIndex(Part.Finish))
			{
				Block->SetMaterial(0, WeaponFinishes[Part.Finish]);
			}
		}
	}
}

// ---------------------------------------------------------------- geometry

FTransform APeakCharacter::BodyFrame() const
{
	const FVector Feet = GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	return FTransform(FRotator(0.0, GetActorRotation().Yaw, 0.0), Feet);
}

FVector APeakCharacter::EyeLocation() const
{
	return BodyFrame().TransformPosition(Peak::ToUnreal(Pose.TorsoPoint({8.0, 0.0, 165.0})));
}

FVector APeakCharacter::EyeLocationAtLean(double AngleDeg) const
{
	LeanPose Other = Pose.Lean;
	Other.AngleDeg = AngleDeg;
	return BodyFrame().TransformPosition(Peak::ToUnreal(Other.Eye()));
}

FVector APeakCharacter::ChestLocation() const
{
	return BodyFrame().TransformPosition(Peak::ToUnreal(Pose.TorsoPoint({0.0, 0.0, 130.0})));
}

FVector APeakCharacter::HeadLocation() const
{
	return BodyFrame().TransformPosition(Peak::ToUnreal(Pose.TorsoPoint({0.0, 0.0, 166.0})));
}

FVector APeakCharacter::MuzzleLocation() const
{
	return WeaponRoot->GetComponentTransform().TransformPosition(FVector(Weapon().Spec().MuzzleForwardCm, 0.0, 0.0));
}

FRotator APeakCharacter::ViewRotation() const
{
	const FRotator Control = Controller ? GetControlRotation() : GetActorRotation();
	const double Pitch = FMath::Clamp(FRotator::NormalizeAxis(Control.Pitch) + RecoilShown.Y, -89.0, 89.0);
	return FRotator(Pitch, Control.Yaw + RecoilShown.X, Lean.AngleDeg);
}

TissueTrack APeakCharacter::Probe(const FVector& Start, const FVector& Direction, double LengthCm, const Cartridge& Round, double SpeedMps) const
{
	const FTransform Frame = BodyFrame();
	return TraceBody(Pose, Peak::ToCore(Frame.InverseTransformPosition(Start)),
		Peak::ToCore(Frame.InverseTransformVectorNoScale(Direction)), LengthCm, Round, SpeedMps);
}

// ---------------------------------------------------------------- frame

void APeakCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Dt = DeltaSeconds;
	const double Speed = GetVelocity().Size2D();
	Vitals.Update(Dt, FMath::Clamp((Speed - 150.0) / (PeakBody::SprintSpeed - 150.0), 0.0, 1.0));
	Reaction.Update(Dt);
	Function Condition = Vitals.GetFunction();
	if (!Condition.Conscious)
	{
		Intent = FPeakIntent();
	}
	if (Reaction.Shocked())
	{
		Condition.CanSprint = false;
		Condition.MoveSpeed *= 0.5;
		Condition.Handling *= 0.4;
		Intent.bAim = false;
	}

	UpdateMovement(Dt, Condition);
	UpdateLean(Dt, Condition);
	UpdateView(Dt, Condition);
	UpdateWeapon(Dt, Condition);
	UpdateBodyMeshes();
	Bleed(Dt);
}

void APeakCharacter::UpdateMovement(double DeltaSeconds, const Function& Condition)
{
	const bool bLow = Condition.Conscious ? Intent.bCrouch || !Condition.CanStand : bIsCrouched; // a body falls from the posture it had
	if (bLow && !bIsCrouched)
	{
		Crouch();
	}
	else if (!bLow && bIsCrouched)
	{
		UnCrouch();
	}
	double& Down = Pose.Lean.Posture.Down;
	// Stretched legs would end up under the floor, so sitting ends as the body tips over, and no sooner.
	Down = Condition.Conscious ? FMath::FInterpTo(Down, Condition.CanStand ? 0.0 : 1.0, DeltaSeconds, 7.0) : FMath::Min(Down, 1.0 - Pose.FallDeg / 88.0);
	if (Down > 0.0)
	{
		constexpr double Bent = 30.0, Stretched = 85.0;
		const FVector Hip = BodyFrame().TransformPosition(FVector(0.0, 0.0, 24.0));
		FHitResult Wall;
		const bool bWall = GetWorld()->LineTraceSingleByChannel(Wall, Hip, Hip + GetActorForwardVector() * Stretched, ECC_Visibility);
		Pose.LegRoom = FMath::FInterpTo(Pose.LegRoom, bWall ? FMath::Clamp((Wall.Distance - Bent) / (Stretched - Bent), 0.0, 1.0) : 1.0, DeltaSeconds, 10.0);
	}
	Pose.Lean.Posture.Crouch = FMath::FInterpTo(Pose.Lean.Posture.Crouch, bIsCrouched ? 1.0 : 0.0, DeltaSeconds, 12.0);

	const double Backwards = Intent.Move.X < -0.1 ? 0.75 : 1.0;
	const bool bSprinting = Intent.bSprint && Condition.CanSprint && Intent.Move.X > 0.5 && !bLow && !Intent.bAim;
	double Speed = bLow ? PeakBody::CrouchSpeed : bSprinting ? PeakBody::SprintSpeed : PeakBody::WalkSpeed * Backwards;
	Speed *= Condition.MoveSpeed * FMath::Lerp(1.0, 0.6, Ads);
	// A hurt leg takes short, quick steps: the body lurches while the weight is on it.
	Speed *= 1.0 - 0.45 * Condition.Limp * FMath::Max(FMath::Sin(Pose.StridePhase) * (Condition.LimpSide < 0.0 ? -1.0 : 1.0), 0.0);
	GetCharacterMovement()->MaxWalkSpeed = static_cast<float>(Speed);
	GetCharacterMovement()->MaxWalkSpeedCrouched = static_cast<float>(Speed);

	if (Controller)
	{
		SetActorRotation(FRotator(0.0, GetControlRotation().Yaw, 0.0));
	}
	const FVector2D Move = Intent.Move.GetClampedToMaxSize(1.0);
	if (!Move.IsNearlyZero())
	{
		AddMovementInput(GetActorForwardVector() * Move.X + GetActorRightVector() * Move.Y);
	}

	const double Moving = GetVelocity().Size2D();
	Pose.StrideAmount = FMath::FInterpTo(Pose.StrideAmount, FMath::Clamp(Moving / 450.0, 0.0, 1.0), DeltaSeconds, 10.0);
	const bool bLeftFoot = Pose.StridePhase < UE_DOUBLE_PI;
	Pose.StridePhase = FMath::Fmod(Pose.StridePhase + Moving * DeltaSeconds * 0.028, 2.0 * UE_DOUBLE_PI);
	Pose.AimPitchDeg = Controller ? FRotator::NormalizeAxis(GetControlRotation().Pitch) : 0.0;
	if (bLeftFoot != (Pose.StridePhase < UE_DOUBLE_PI) && Moving > 60.0 && GetCharacterMovement()->IsMovingOnGround())
	{
		const APeakGameMode* Game = APeakGameMode::Get(this);
		if (Game && Game->Sound())
		{
			// Crouching is quiet, sprinting is not.
			Game->Sound()->Step(BodyFrame().GetLocation(), static_cast<float>(FMath::Clamp(Moving / 620.0, 0.1, 1.0)) * (bIsCrouched ? 0.25f : 0.6f));
		}
	}

	if (bOutOfTheWay == Condition.Conscious)
	{
		// A body in a doorway must not close it.
		const ECollisionResponse Response = Condition.Conscious ? ECR_Block : ECR_Ignore;
		if (!Condition.Conscious && GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block)
		{
			bOutOfTheWay = true;
			GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, Response);
		}
		else if (Condition.Conscious)
		{
			bOutOfTheWay = false;
			GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, Response);
		}
	}
	if (Condition.Conscious)
	{
		FallSpeed = 0.0;
		Pose.FallDeg = FMath::FInterpTo(Pose.FallDeg, 0.0, DeltaSeconds, 3.0);
	}
	else
	{
		// The body tips over like a falling pole: slowly at first, then quickly.
		FallSpeed += (60.0 + 5.0 * Pose.FallDeg) * DeltaSeconds;
		Pose.FallDeg = FMath::Min(Pose.FallDeg + FallSpeed * DeltaSeconds, 88.0);
	}
}

void APeakCharacter::UpdateLean(double DeltaSeconds, const Function& Condition)
{
	double Least = -LeanPose::FullLeanDeg * Condition.LeanLimit;
	double Most = -Least;
	const double Wanted = FMath::Clamp(Intent.LeanTargetDeg, Least, Most);
	// The head may only go where there is room for it.
	if (FMath::Abs(Wanted) > 0.1)
	{
		constexpr double HeadRadius = 13.0;
		const FVector Upright = EyeLocationAtLean(0.0);
		FHitResult Hit;
		if (GetWorld()->SweepSingleByChannel(Hit, Upright, EyeLocationAtLean(Wanted), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(static_cast<float>(HeadRadius))))
		{
			const double Room = Hit.bStartPenetrating ? 0.0 : FMath::Abs(Wanted) * Hit.Time;
			Least = FMath::Max(Least, -Room);
			Most = FMath::Min(Most, Room);
		}
	}
	Lean.Update(Wanted, Least, Most, PeakBody::LeanDegPerSecond * Condition.LeanSpeed, DeltaSeconds);
	Pose.Lean.AngleDeg = Lean.AngleDeg;
}

void APeakCharacter::UpdateView(double DeltaSeconds, const Function& Condition)
{
	Recoil *= FMath::Exp(-7.0 * DeltaSeconds);
	RecoilShown = FMath::Lerp(RecoilShown, Recoil, 1.0 - FMath::Exp(-45.0 * DeltaSeconds));

	SwayTime += DeltaSeconds;
	const double T = SwayTime;
	const double Steadiness = bIsCrouched ? 0.65 : 1.0;
	Sway.X = Condition.SwayDeg * Steadiness * (0.6 * FMath::Sin(T * 1.13) + 0.3 * FMath::Sin(T * 2.71 + 1.0) + 0.1 * FMath::Sin(T * 7.3));
	Sway.Y = Condition.SwayDeg * Steadiness * (0.6 * FMath::Sin(T * 1.57 + 2.0) + 0.3 * FMath::Sin(T * 3.19) + 0.1 * FMath::Sin(T * 8.9));

	// The whole view turns with the torso, so the horizon tilts by exactly the angle leaned.
	const FRotator View = ViewRotation();
	Camera->SetWorldLocationAndRotation(EyeLocation(), View + FRotator(-Pose.FallDeg * 0.8, 0.0, 0.0));
	Camera->SetFieldOfView(static_cast<float>(FMath::Lerp(PeakBody::HipFov, PeakBody::AimFov, Ads)));
}

void APeakCharacter::UpdateWeapon(double DeltaSeconds, const Function& Condition)
{
	WeaponAction& Gun = Guns[static_cast<int32>(Held)];
	const WeaponSpec& Spec = Gun.Spec();
	const bool bBusy = Vitals.Treating() || Gun.Reloading();
	const double AimRate = DeltaSeconds * FMath::Max(Condition.Handling, 0.2) / Spec.AdsSeconds;
	Ads = FMath::Clamp(Ads + (Intent.bAim && IsArmed() && !bBusy ? AimRate : -AimRate), 0.0, 1.0);

	const FVector Eye = EyeLocation();
	const FRotator View = ViewRotation();
	const FQuat Aim = View.Quaternion() * GunOffset();

	// Pull the gun back when a wall is closer than its muzzle.
	const double Eased = FMath::InterpEaseInOut(0.0, 1.0, Ads, 2.0);
	const bool bPistol = Held == WeaponId::Glock17;
	const FVector Hip(bPistol ? 38.0 : 26.0, 13.0, -17.0);
	const FVector Sighted(bPistol ? 48.0 : 30.0, 0.0, -Spec.SightHeightCm);
	const FVector Held3D = FMath::Lerp(Hip, Sighted, Eased);
	const double Reach = Held3D.X + Spec.MuzzleForwardCm + 4.0;
	FHitResult Wall;
	const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Wall, Eye, Eye + Aim.GetForwardVector() * Reach, ECC_Visibility);
	Retract = FMath::FInterpTo(Retract, bBlocked ? Reach - Wall.Distance : 0.0, DeltaSeconds, 18.0);

	const double Kick = FMath::Min(Recoil.Size() * 1.6, 7.0);
	FVector Offset = Held3D - FVector(FMath::Min(Retract, 34.0) + Kick, 0.0, FMath::Max(Retract - 34.0, 0.0) * 0.4);
	double Dip = 0.0;
	if (bBusy)
	{
		Offset.Z -= 9.0;
		Dip = -28.0;
	}
	if (!Condition.Conscious)
	{
		Offset.Z -= 60.0 * Pose.FallDeg / 88.0;
	}
	WeaponRoot->SetWorldLocationAndRotation(Eye + Aim.RotateVector(Offset), Aim * FRotator(Dip, 0.0, 0.0).Quaternion());

	const bool bClamped = Reaction.FingerClamped() && (Condition.Conscious || Vitals.Dying());
	const bool bTrigger = IsArmed() && ((Intent.bTrigger && Condition.Conscious) || bClamped);
	if (bTrigger && Vitals.Treating())
	{
		Vitals.CancelTreatment();
	}
	const int32 Shots = Gun.Update(DeltaSeconds, bTrigger, Condition.Handling);
	for (int32 Shot = 0; Shot < Shots; ++Shot)
	{
		Fire(Condition);
	}
	if (bTrigger && Gun.Ammo() == 0)
	{
		Gun.StartReload();
	}
}

void APeakCharacter::Fire(const Function& Condition)
{
	const WeaponSpec& Spec = Weapon().Spec();
	const Cartridge& Round = Spec.Round;
	const FVector Eye = EyeLocation();
	const FQuat View = ViewRotation().Quaternion() * GunOffset();
	FVector Muzzle = MuzzleLocation();

	// The bore points at the zero distance on the sight line, raised for drop along the gun's own up axis.
	// Leaning cants the gun while gravity stays put, so a canted shot lands low and to the side, as it does in reality.
	const FVector Zero = Eye + View.GetForwardVector() * Spec.ZeroRangeM * 100.0;
	const double Rise = ZeroAngleRad(Round, 0.0, Spec.ZeroRangeM);
	FVector Bore = (Zero - Muzzle).GetSafeNormal();
	Bore = FQuat(View.GetRightVector(), -Rise).RotateVector(Bore);

	FHitResult Wall;
	if (GetWorld()->LineTraceSingleByChannel(Wall, Eye, Muzzle, ECC_Visibility))
	{
		Bore = (Muzzle - Eye).GetSafeNormal(); // the muzzle is inside something, so that is what gets hit
		Muzzle = Eye;
	}
	const double Spread = Spec.DispersionMoa / 60.0 * 0.5 * (1.0 + 0.8 * (1.0 - Ads)) * UE_DOUBLE_PI / 180.0;
	if (APeakGameMode* Game = APeakGameMode::Get(this))
	{
		if (Game->Sound())
		{
			Game->Sound()->Shot(Held, Muzzle);
		}
		for (int32 Index = 0; Index < Round.Projectiles; ++Index)
		{
			Game->Ballistics()->Launch(this, Held, Muzzle, FMath::VRandCone(Bore, static_cast<float>(Spread)), Round.MuzzleVelocity * FMath::FRandRange(0.99, 1.01));
		}
	}

	// Recoil lifts the gun along its own up axis, so a lean turns the climb into a diagonal.
	const double Control = FMath::Pow(FMath::Max(Condition.Handling, 0.15), 0.7) * (bIsCrouched ? 1.18 : 1.0) * FMath::Lerp(0.85, 1.0, Ads);
	const double Up = Spec.MuzzleRiseDeg() / Control * FMath::FRandRange(0.88, 1.12);
	const double Side = Up * FMath::FRandRange(-0.32, 0.38);
	const double Roll = FMath::DegreesToRadians(Lean.AngleDeg);
	const FVector2D KickDeg(Up * FMath::Sin(Roll) + Side * FMath::Cos(Roll), Up * FMath::Cos(Roll) - Side * FMath::Sin(Roll));
	Recoil += KickDeg * 0.6;
	if (Controller)
	{
		FRotator Rotation = Controller->GetControlRotation();
		Rotation.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rotation.Pitch) + KickDeg.Y * 0.4, -88.0, 88.0);
		Rotation.Yaw += KickDeg.X * 0.4;
		Controller->SetControlRotation(Rotation);
	}
	MakeNoise(1.0f, this, Muzzle);
}

void APeakCharacter::UpdateBodyMeshes()
{
	const FTransform Frame = BodyFrame();
	for (int32 Index = 0; Index < BodyParts.Num(); ++Index)
	{
		if (BodyParts[Index]->GetStaticMesh())
		{
			const PieceFrame At = FrameOf(static_cast<BodyPiece>(Index), Pose);
			const FQuat Turn = FMatrix(Peak::ToUnreal(At.X), Peak::ToUnreal(At.Y), Peak::ToUnreal(At.Z), FVector::ZeroVector).ToQuat();
			BodyParts[Index]->SetWorldTransform(FTransform(Frame.GetRotation() * Turn, Frame.TransformPosition(Peak::ToUnreal(At.Origin)), FVector(1.0, 1.0, At.Stretch)));
		}
	}
	if (Gear.Num() > 0)
	{
		const GearMounts Mounts(Pose);
		for (int32 Index = 0; Index < Gear.Num(); ++Index)
		{
			const GearPlacement At = Mounts.Place(GearParts()[static_cast<size_t>(Index)]);
			const FQuat Turn = FMatrix(Peak::ToUnreal(At.X), Peak::ToUnreal(At.Y), Peak::ToUnreal(At.Z), FVector::ZeroVector).ToQuat();
			Gear[Index]->SetWorldTransform(FTransform(Frame.GetRotation() * Turn, Frame.TransformPosition(Peak::ToUnreal(At.Center)), Peak::ToUnreal(At.Size) / 100.0));
		}
	}
}

// ---------------------------------------------------------------- wounds

void APeakCharacter::TakeBullet(const TissueTrack& Track, const FVector& WorldDirection, APeakCharacter* Shooter)
{
	if (!Track.Hit)
	{
		return;
	}
	LastAttacker = Shooter;
	Vitals.ApplyGunshot(Track);
	const auto Roll = [] { return static_cast<double>(FMath::FRand()); };
	if (!Vitals.Alive())
	{
		Reaction.Stop();
	}
	else if (Vitals.Dying())
	{
		Reaction.Die(Roll);
	}
	else
	{
		double Flesh = 0.0;
		for (const double Damage : Track.ZoneDamage)
		{
			Flesh += Damage;
		}
		// The player keeps their own finger. Only death takes it from them.
		Reaction.Shock(Flesh, IsArmed() && !IsPlayerControlled(), Roll);
	}
	if (const APeakGameMode* Game = APeakGameMode::Get(this))
	{
		const FTransform Frame = BodyFrame();
		Game->Effects()->SprayBlood(Frame.TransformPosition(Peak::ToUnreal(Track.EntryPoint)), -WorldDirection, 5, 160.0);
		if (Track.ExitSpeed > 0.0)
		{
			Game->Effects()->SprayBlood(Frame.TransformPosition(Peak::ToUnreal(Track.ExitPoint)), WorldDirection, 16, 520.0);
		}
	}
	// The head jerks too, a little.
	Recoil += FVector2D(FMath::FRandRange(-4.0, 4.0), FMath::FRandRange(-1.5, 4.0));
}

void APeakCharacter::Bleed(double DeltaSeconds)
{
	constexpr double DropMl = 2.0;
	UnsteadyBlood += Vitals.ExternalBleedingMlPerSec() * DeltaSeconds;
	if (UnsteadyBlood < DropMl)
	{
		return;
	}
	const Wound* Worst = nullptr;
	for (const Wound& W : Vitals.Wounds())
	{
		if (!Worst || W.External > Worst->External)
		{
			Worst = &W;
		}
	}
	const APeakGameMode* Game = APeakGameMode::Get(this);
	if (Worst && Game)
	{
		for (const BodyCapsule<Zone>& Part : BodyZones(Pose))
		{
			if (Part.Id == Worst->Where)
			{
				Game->Effects()->DripBlood(BodyFrame().TransformPosition(Peak::ToUnreal((Part.A + Part.B) * 0.5)), UnsteadyBlood);
				break;
			}
		}
	}
	UnsteadyBlood = 0.0;
}

void APeakCharacter::Landed(const FHitResult& Hit)
{
	Vitals.ApplyFall(FMath::Abs(GetCharacterMovement()->Velocity.Z) / 100.0);
	Super::Landed(Hit);
}

// ---------------------------------------------------------------- actions

void APeakCharacter::Equip(WeaponId NewWeapon)
{
	if (NewWeapon != Held && NewWeapon < WeaponId::Count && HasWeapon(NewWeapon))
	{
		Held = NewWeapon;
		Ads = 0.0;
		BuildWeaponMesh();
	}
}

void APeakCharacter::EquipNext(int32 Step)
{
	const int32 Count = static_cast<int32>(WeaponId::Count);
	const int32 Way = Step < 0 ? -1 : 1;
	int32 Next = static_cast<int32>(Held);
	for (int32 Try = 0; Try < Count; ++Try)
	{
		Next = (Next + Way + Count) % Count;
		if (HasWeapon(static_cast<WeaponId>(Next)))
		{
			Equip(static_cast<WeaponId>(Next));
			return;
		}
	}
}

void APeakCharacter::Disarm()
{
	Owned = 0;
	Ads = 0.0;
	BuildWeaponMesh();
}

void APeakCharacter::Give(WeaponId NewWeapon)
{
	const bool bEmptyHanded = !IsArmed();
	Owned |= 1u << static_cast<uint32>(NewWeapon);
	if (bEmptyHanded)
	{
		Held = NewWeapon;
		BuildWeaponMesh();
	}
}

void APeakCharacter::Reload()
{
	if (IsActive() && IsArmed())
	{
		Guns[static_cast<int32>(Held)].StartReload();
	}
}

void APeakCharacter::ToggleTreatment()
{
	if (Vitals.Treating())
	{
		Vitals.CancelTreatment();
	}
	else
	{
		Vitals.StartTreatment();
	}
}
