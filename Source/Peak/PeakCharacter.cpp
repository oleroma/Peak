#include "PeakCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/Gear.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "PeakBallistics.h"
#include "PeakEffects.h"
#include "PeakGameMode.h"
#include "PeakShapes.h"
#include "PeakSound.h"
#include "PeakTypes.h"
#include "UObject/ConstructorHelpers.h"

using namespace PeakCore;

namespace PeakBody
{
// Of the bots. The player has PeakCore::Pace.
constexpr double WalkSpeed = 330.0;
constexpr double SprintSpeed = 620.0;
constexpr double CrouchSpeed = 170.0;
constexpr double LeanDegPerSecond = 420.0;
constexpr double RifleForward = 30.0; // from the eye to the grip while aiming
constexpr double PistolForward = 48.0;

static TAutoConsoleVariable<float> CameraMotion(TEXT("peak.CameraMotion"), 1.0f,
	TEXT("How much walking, landing and breathing move the view: 0 not at all, 0.5 reduced, 1 full. For people it makes sick."), ECVF_Default);
constexpr float HipFov = 90.0f;
constexpr float AimFov = 65.0f;
}

// ---------------------------------------------------------------- the legs

void UPeakMovement::TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	// The controller has read the stick already and the character ticks after this. Asking for the wish here saves a frame.
	if (APeakCharacter* Body = Cast<APeakCharacter>(CharacterOwner))
	{
		Body->PushWalk();
	}
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

void UPeakMovement::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	if (!bHeavy || !IsMovingOnGround() || HasAnimRootMotion())
	{
		Legs.Reset();
		Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
		return;
	}
	if (DeltaTime < MIN_TICK_TIME)
	{
		return;
	}
	// The engine stretches the wish to its own acceleration. Only the direction and the share of the full speed matter here.
	const FVector Wish = Acceleration.GetSafeNormal2D() * FMath::Min(Acceleration.Size2D() / FMath::Max(GetMaxAcceleration(), 1.0f), 1.0) * GetMaxSpeed();
	const Vec3 Next = Legs.Update({Velocity.X, Velocity.Y, 0.0}, {Wish.X, Wish.Y, 0.0}, GunKg, DeltaTime);
	Velocity.X = Next.x;
	Velocity.Y = Next.y;
}

// ---------------------------------------------------------------- birth

APeakCharacter::APeakCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UPeakMovement>(ACharacter::CharacterMovementComponentName))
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
	BoxModel = Cube.Object;
	CylinderModel = Cylinder.Object;
	BallModel = Sphere.Object;
	for (int32 Index = 0; Index < static_cast<int32>(WeaponId::Count); ++Index)
	{
		Guns[Index].Equip(static_cast<WeaponId>(Index));
	}
}

void APeakCharacter::BeginPlay()
{
	Super::BeginPlay();
	static const FLinearColor Dresses[] = {
		FLinearColor(0.35f, 0.05f, 0.06f), FLinearColor(0.05f, 0.12f, 0.3f), FLinearColor(0.6f, 0.58f, 0.52f),
		FLinearColor(0.06f, 0.24f, 0.16f), FLinearColor(0.45f, 0.3f, 0.06f)};
	const FLinearColor ClothColor = Team == 0 ? FLinearColor(0.07f, 0.09f, 0.12f)
		: Dresses[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(Dresses)) - 1)];
	// In the order of BodySlot: first what the crew wears, then what everybody else shows.
	struct FLook { FLinearColor Color; float Roughness; };
	TArray<FLook> Looks;
	for (int32 Index = 0; Index < static_cast<int32>(GearFinish::Count); ++Index)
	{
		const GearLook& Look = LookOf(static_cast<GearFinish>(Index));
		Looks.Add({FLinearColor(static_cast<float>(Look.Red), static_cast<float>(Look.Green), static_cast<float>(Look.Blue)), static_cast<float>(Look.Roughness)});
	}
	static_assert(static_cast<int32>(GearFinish::Count) == static_cast<int32>(BodySlot::Skin), "the gear's finishes come first");
	Looks.Add({FLinearColor(0.42f, 0.24f, 0.16f), 0.6f});    // skin
	Looks.Add({FLinearColor(0.03f, 0.018f, 0.012f), 0.7f});  // hair
	Looks.Add({FLinearColor(0.6f, 0.58f, 0.54f), 0.3f});     // eyes
	Looks.Add({ClothColor, 0.85f});
	Looks.Add({FLinearColor(0.2f, 0.18f, 0.14f), 0.85f});    // trousers
	Looks.Add({FLinearColor(0.03f, 0.02f, 0.015f), 0.45f});  // shoes
	for (int32 Index = 0; Index < Looks.Num(); ++Index)
	{
		const bool bNeeded = (Team == 1) == (Index < static_cast<int32>(BodySlot::Skin));
		UMaterialInstanceDynamic* Material = bNeeded ? Peak::MakeMaterial(this, TEXT("M_Body"), Looks[Index].Color) : nullptr;
		if (Material)
		{
			Material->SetScalarParameterValue(TEXT("Roughness"), Looks[Index].Roughness);
		}
		BodyFinishes.Add(Material);
	}
	Wears = Team == 0 ? Attire::Player : Team == 1 ? Attire::Crew : FMath::RandBool() ? Attire::GuestLongHair : Attire::Guest;
	static const bool bShapes = PeakShapes::BuildAll();
	if (bShapes)
	{
		BuildBodyShapes();
	}
	else
	{
		BuildBodyBoxes();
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

// ---------------------------------------------------------------- what is drawn

UStaticMeshComponent* APeakCharacter::AddModel(USceneComponent* Parent, UStaticMesh* Model)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetupAttachment(Parent);
	Part->SetStaticMesh(Model);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);
	Part->RegisterComponent();
	return Part;
}

void APeakCharacter::Dress(UStaticMeshComponent* Part, const FPeakShape& Shape, const TArray<TObjectPtr<UMaterialInstanceDynamic>>& Finishes)
{
	Part->SetStaticMesh(Shape.Model);
	for (int32 Index = 0; Index < Shape.Finishes.Num(); ++Index)
	{
		if (Finishes.IsValidIndex(Shape.Finishes[Index]))
		{
			Part->SetMaterial(Index, Finishes[Shape.Finishes[Index]]);
		}
	}
}

void APeakCharacter::BuildBodyShapes()
{
	for (int32 Index = 0; Index < static_cast<int32>(BodyPiece::Count); ++Index)
	{
		const BodyPiece Piece = static_cast<BodyPiece>(Index);
		UStaticMeshComponent* Part = AddModel(GetCapsuleComponent(), nullptr);
		if (const FPeakShape* Shape = PeakShapes::Body(Piece, Wears, HandShape::Relaxed))
		{
			Dress(Part, *Shape, BodyFinishes);
		}
		// The camera sits inside the head. The player still sees their own arms, legs and shadow.
		Part->SetOwnerNoSee(Piece == BodyPiece::Head || Piece == BodyPiece::Torso);
		Part->bCastHiddenShadow = true;
		BodyModels.Add(Part);
	}
	Hands[0] = Hands[1] = HandShape::Relaxed;
	WeaponShape = AddModel(WeaponRoot, nullptr);
}

void APeakCharacter::BuildBodyBoxes()
{
	const auto Zones = BodyZones(Pose);
	for (size_t Index = 0; Index < Zones.size(); ++Index)
	{
		const Zone Id = Zones[Index].Id;
		const bool bSkin = Id == Zone::Head || Id == Zone::Neck;
		const bool bLower = Id == Zone::Pelvis || Id == Zone::LeftLeg || Id == Zone::RightLeg;
		for (int32 Piece = 0; Piece < 3; ++Piece)
		{
			UStaticMeshComponent* Part = AddModel(GetCapsuleComponent(), Piece == 0 ? CylinderModel : BallModel);
			Part->SetMaterial(0, BodyFinishes[Team == 1 ? static_cast<int32>(BodyFinish(static_cast<int>(Index), Piece))
				: static_cast<int32>(bSkin ? BodySlot::Skin : bLower ? BodySlot::Trousers : BodySlot::Shirt)]);
			// The camera sits inside the head. The player still sees their own legs and shadow.
			Part->SetOwnerNoSee(!bLower);
			Part->bCastHiddenShadow = true;
			BodyParts.Add(Part);
		}
	}
	if (Team == 1)
	{
		WearGear();
	}
	for (int32 Index = 0; Index < MaxWeaponParts; ++Index)
	{
		WeaponParts.Add(AddModel(WeaponRoot, BoxModel));
	}
}

void APeakCharacter::WearGear()
{
	constexpr int32 ShadowParts = 7; // the small ones are inside the shadow of the big ones
	for (const GearPart& Part : GearParts())
	{
		UStaticMeshComponent* Piece = AddModel(GetCapsuleComponent(), Part.Shape == GearShape::Box ? BoxModel : Part.Shape == GearShape::Cylinder ? CylinderModel : BallModel);
		Piece->SetOwnerNoSee(true);
		Piece->SetCastShadow(Gear.Num() < ShadowParts);
		Piece->SetMaterial(0, BodyFinishes[static_cast<int32>(Part.Finish)]);
		Gear.Add(Piece);
	}
}

void APeakCharacter::BuildWeaponMesh()
{
	if (WeaponShape)
	{
		const FPeakShape* Shape = IsArmed() ? PeakShapes::Weapon(Held) : nullptr;
		WeaponShape->SetVisibility(Shape != nullptr);
		if (Shape)
		{
			Dress(WeaponShape, *Shape, WeaponFinishes);
		}
		// Empty hands are held up like the capsules that stand for them. The player would only see them as in the way.
		for (int32 Index = static_cast<int32>(BodyPiece::LeftUpperArm); Index <= static_cast<int32>(BodyPiece::RightHand); ++Index)
		{
			BodyModels[Index]->SetOwnerNoSee(!IsArmed());
		}
		return;
	}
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
			Block->SetStaticMesh(Part.Shape == PartShape::Cylinder ? CylinderModel : BoxModel);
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

HeldGun APeakCharacter::GunInBody() const
{
	const FTransform Frame = BodyFrame();
	return {Peak::ToCore(Frame.InverseTransformPosition(WeaponRoot->GetComponentLocation())), Peak::ToCore(Frame.InverseTransformPosition(MuzzleLocation()))};
}

FTransform APeakCharacter::BodyFrame() const
{
	const FVector Feet = GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	return FTransform(FRotator(0.0, GetActorRotation().Yaw, 0.0), Feet);
}

FVector APeakCharacter::EyeLocation() const
{
	return BodyFrame().TransformPosition(Peak::ToUnreal(Pose.TorsoPoint({8.0, 0.0, 165.0})));
}

FVector APeakCharacter::ViewPoint() const
{
	return EyeLocation() + BodyFrame().TransformVectorNoScale(Peak::ToUnreal(Motion.HeadShift));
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

FRotator APeakCharacter::ViewTilted() const
{
	FRotator View = ViewRotation();
	View.Roll += Motion.ViewRollDeg;
	return View;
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
	UpdateMotion(Dt, Condition);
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

	const bool bPlayer = IsPlayerControlled();
	const double GunKg = IsArmed() ? Weapon().Spec().LoadedMassKg : 0.0;
	bSprinting = Intent.bSprint && Condition.CanSprint && Intent.Move.X > 0.5 && !bLow && !Intent.bAim;
	Breath.Update(bSprinting && GetVelocity().Size2D() > Pace::Jog, DeltaSeconds);
	double Speed = 0.0;
	if (bPlayer)
	{
		Speed = bLow ? Pace::Crouch : bSprinting ? Pace::Sprint * Pace::Load(GunKg) * Breath.Speed() : Pace::Jog;
		Speed *= Pace::Direction(Intent.Move.X, Intent.Move.Y) * Motion.LandingSpeed();
	}
	else
	{
		Speed = bLow ? PeakBody::CrouchSpeed : bSprinting ? PeakBody::SprintSpeed : PeakBody::WalkSpeed * (Intent.Move.X < -0.1 ? 0.75 : 1.0);
	}
	Speed *= Condition.MoveSpeed * FMath::Lerp(1.0, 0.6, Ads);
	// A hurt leg takes short, quick steps: the body lurches while the weight is on it.
	Speed *= 1.0 - 0.45 * Condition.Limp * FMath::Max(FMath::Sin(Pose.StridePhase) * (Condition.LimpSide < 0.0 ? -1.0 : 1.0), 0.0);
	GetCharacterMovement()->MaxWalkSpeed = static_cast<float>(Speed);
	GetCharacterMovement()->MaxWalkSpeedCrouched = static_cast<float>(Speed);
	if (UPeakMovement* Walk = Cast<UPeakMovement>(GetCharacterMovement()))
	{
		Walk->bHeavy = bPlayer;
		Walk->GunKg = GunKg;
	}

	if (Controller)
	{
		SetActorRotation(FRotator(0.0, GetControlRotation().Yaw, 0.0));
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

void APeakCharacter::PushWalk()
{
	const FVector2D Move = Intent.Move.GetClampedToMaxSize(1.0);
	if (Vitals.Conscious() && !Move.IsNearlyZero())
	{
		const FRotator Facing(0.0, Controller ? GetControlRotation().Yaw : GetActorRotation().Yaw, 0.0);
		AddMovementInput(Facing.RotateVector(FVector(Move.X, Move.Y, 0.0)));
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
	const double Fastest = PeakBody::LeanDegPerSecond * Condition.LeanSpeed;
	Lean.Update(Wanted, Least, Most, Fastest, DeltaSeconds); // one to one for the hands on a pad; keys and bots ease their own
	Pose.Lean.AngleDeg = Lean.AngleDeg;
	GunWeight.Update(Lean.AngleDeg, DeltaSeconds);
	if (IsPlayerControlled())
	{
		WorkCorner(DeltaSeconds, Condition);
	}
}

void APeakCharacter::WorkCorner(double DeltaSeconds, const Function& Condition)
{
	const FTransform Frame = BodyFrame();
	const auto Free = [this, &Frame](const Vec3& From, const Vec3& Direction, double Length) -> double
	{
		const FVector Start = Frame.TransformPosition(Peak::ToUnreal(From));
		const FVector End = Start + Frame.TransformVectorNoScale(Peak::ToUnreal(Direction)) * Length;
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility))
		{
			return Length;
		}
		return Hit.bStartPenetrating ? 0.0 : static_cast<double>(Hit.Distance);
	};

	const WeaponAction& Gun = Weapon();
	PeekInput Feel;
	Feel.LeanDeg = Lean.AngleDeg;
	Feel.Posture = Pose.Lean.Posture;
	Feel.AimPitchDeg = Pose.AimPitchDeg;
	Feel.GunForwardCm = Held == WeaponId::Glock17 ? PeakBody::PistolForward : PeakBody::RifleForward;
	Feel.MuzzleForwardCm = Gun.Spec().MuzzleForwardCm;
	Feel.SpeedCmS = GetVelocity().Size2D();
	Feel.Aiming = Intent.bAim;
	Feel.CanRest = IsArmed() && Condition.Conscious && !Reaction.Shocked() && !Gun.Reloading() && !Vitals.Treating() && GetCharacterMovement()->IsMovingOnGround();
	Corner.Update(Feel, DeltaSeconds, Free);
	const bool bOver = bIsCrouched && Condition.CanStand && Intent.bAim && Feel.CanRest;
	CrouchKept = FMath::FInterpTo(CrouchKept, bOver ? CrouchToShootOver(Pose.AimPitchDeg, Lean.AngleDeg, Free) : 1.0, DeltaSeconds, 12.0);

	if (Corner.JustTouched())
	{
		GunWeight.Knock(-70.0 * Corner.Side());
		const APeakGameMode* Game = APeakGameMode::Get(this);
		if (Game && Game->Sound())
		{
			Game->Sound()->Thud(MuzzleLocation(), 0.12f);
		}
	}
}

void APeakCharacter::UpdateMotion(double DeltaSeconds, const Function& Condition)
{
	const FVector Feet = BodyFrame().GetLocation();
	const FRotator Facing = Controller ? GetControlRotation() : GetActorRotation();
	MotionInput In;
	In.DeltaSeconds = DeltaSeconds;
	In.Velocity = Peak::ToCore(GetVelocity());
	In.FeetHeight = Feet.Z;
	In.YawDeg = Facing.Yaw;
	In.PitchDeg = FRotator::NormalizeAxis(Facing.Pitch);
	In.LeanDeg = Lean.AngleDeg;
	In.Grounded = GetCharacterMovement()->IsMovingOnGround();
	In.Crouched = bIsCrouched;
	In.Sprinting = bSprinting && GetVelocity().Size2D() > Pace::Jog;
	In.Ready = Intent.bTrigger || Intent.bAim;
	In.Aim = Ads;
	In.Strain = FMath::Max(Ramp(Vitals.HeartRate(), 75.0, 160.0), 1.0 - Breath.Left);
	In.GunKg = IsArmed() ? Weapon().Spec().LoadedMassKg : 0.0;
	In.CameraMotion = !Condition.Conscious ? 0.0 : IsPlayerControlled() ? PeakBody::CameraMotion.GetValueOnGameThread() : 1.0;
	Motion.Update(In);

	Pose.StrideAmount = Motion.StrideAmount;
	Pose.StridePhase = Motion.StridePhase;
	Pose.AimPitchDeg = Controller ? FRotator::NormalizeAxis(GetControlRotation().Pitch) : 0.0;
	// Legs that give way after a jump bend like a crouch, so the eye, the body and its hit zones go down together.
	Pose.Lean.Posture.Crouch = FMath::Min(Motion.Crouch * CrouchKept + Motion.Landing / 48.0, 1.0);

	const APeakGameMode* Game = APeakGameMode::Get(this);
	if (Game && Game->Sound())
	{
		for (int32 Index = 0; Index < Motion.PlantCount; ++Index)
		{
			// Crouching is quiet, sprinting is not.
			Game->Sound()->Step(Feet, static_cast<float>(Motion.Plants[Index].Strength) * (bIsCrouched ? 0.25f : 0.6f));
		}
	}
}

void APeakCharacter::UpdateView(double DeltaSeconds, const Function& Condition)
{
	Recoil *= FMath::Exp(-7.0 * DeltaSeconds);
	RecoilShown = FMath::Lerp(RecoilShown, Recoil, 1.0 - FMath::Exp(-45.0 * DeltaSeconds));

	SwayTime += DeltaSeconds;
	const double T = SwayTime;
	const double Steadiness = (bIsCrouched ? 0.65 : 1.0) * Corner.SwayScale();
	Sway.X = Condition.SwayDeg * Steadiness * (0.6 * FMath::Sin(T * 1.13) + 0.3 * FMath::Sin(T * 2.71 + 1.0) + 0.1 * FMath::Sin(T * 7.3));
	Sway.Y = Condition.SwayDeg * Steadiness * (0.6 * FMath::Sin(T * 1.57 + 2.0) + 0.3 * FMath::Sin(T * 3.19) + 0.1 * FMath::Sin(T * 8.9));

	// The whole view turns with the torso, so the horizon tilts by exactly the angle leaned.
	Camera->SetWorldLocationAndRotation(ViewPoint(), ViewTilted() + FRotator(-Pose.FallDeg * 0.8, 0.0, 0.0));
	Camera->SetFieldOfView(static_cast<float>(FMath::Lerp(PeakBody::HipFov, PeakBody::AimFov, Ads)));
}

void APeakCharacter::UpdateWeapon(double DeltaSeconds, const Function& Condition)
{
	WeaponAction& Gun = Guns[static_cast<int32>(Held)];
	const WeaponSpec& Spec = Gun.Spec();
	const bool bBusy = Vitals.Treating() || Gun.Reloading();
	const double AimRate = DeltaSeconds * FMath::Max(Condition.Handling, 0.2) / Spec.AdsSeconds;
	Ads = FMath::Clamp(Ads + ((Intent.bAim || Corner.OnSights()) && IsArmed() && !bBusy ? AimRate : -AimRate), 0.0, 1.0);

	const FVector Eye = ViewPoint();
	const FRotator View = ViewTilted();
	const FQuat Aim = View.Quaternion() * GunOffset();

	// Pull the gun back when a wall is closer than its muzzle.
	const double Eased = FMath::InterpEaseInOut(0.0, 1.0, static_cast<float>(Ads), 2.0f);
	const bool bPistol = Held == WeaponId::Glock17;
	const FVector Hip(bPistol ? 38.0 : 26.0, 13.0, -17.0);
	const FVector Sighted(bPistol ? PeakBody::PistolForward : PeakBody::RifleForward, 0.0, -Spec.SightHeightCm);
	const FVector Held3D = FMath::Lerp(Hip, Sighted, Eased);
	const double Reach = Held3D.X + Spec.MuzzleForwardCm + 4.0;
	// At a corner the gun goes to the edge ahead of the eye, and the hands with it.
	const FTransform Frame = BodyFrame();
	const FVector SightLine = Eye + Aim.RotateVector(FVector(0.0, Held3D.Y, Held3D.Z + Spec.SightHeightCm)); // the eye itself when aimed
	Pose.HandsAside = Corner.GunSlide(Frame.InverseTransformPosition(SightLine).Y);
	GunAside = Frame.GetUnitAxis(EAxis::Y) * Pose.HandsAside;
	GunLine = Eye + GunAside + Aim.RotateVector(FVector(0.0, Held3D.Y, Held3D.Z));
	FHitResult Wall;
	const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Wall, GunLine, GunLine + Aim.GetForwardVector() * Reach, ECC_Visibility);
	const double Needed = FMath::Max(bBlocked ? Reach - Wall.Distance : 0.0, Corner.OnTheWay() ? Retract : 0.0);
	// A gun that leaves its corner has to be back before it is behind the wall.
	Retract = Needed > Retract && Corner.TucksAtOnce() ? Needed : FMath::FInterpTo(Retract, Needed, DeltaSeconds, Needed > Retract ? 45.0 : 25.0);

	const double Kick = FMath::Min(Recoil.Size() * 1.6, 7.0);
	const double Back = FMath::Min(Retract, 34.0);
	FVector Offset = Held3D - FVector(Back + Kick, 0.0, 0.0);
	// What the arms cannot take back, the muzzle does by pointing down.
	double Dip = -FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(1.0 - (Retract - Back) / Spec.MuzzleForwardCm, 0.2, 1.0)));
	if (bBusy)
	{
		Offset.Z -= 9.0;
		Dip = FMath::Min(Dip, -28.0);
	}
	if (!Condition.Conscious)
	{
		Offset.Z -= 60.0 * Pose.FallDeg / 88.0;
	}
	FRotator Carried(Dip, 0.0, 0.0);
	if (IsPlayerControlled())
	{
		// The gun trails behind the hands, but only as it is drawn: the shot goes down the line of sight. At the eye this is
		// zero, and a gun that lies on a corner does not swing.
		const double Loose = 1.0 - Corner.Holding();
		Offset += Peak::ToUnreal(Motion.GunShift) * Loose;
		Carried += FRotator(Motion.GunPitchDeg, Motion.GunYawDeg, Motion.GunRollDeg) * Loose;
	}
	// Recoil, reloading and moving parts (Core/WeaponMotion.h) add to Offset and Carried here.
	// An aimed gun cants about the line of sight as the body leans, which never moves what the sights cover.
	const FQuat Hold = Aim * FRotator(0.0, 0.0, GunWeight.TrailDeg * FMath::Max(Ads, Corner.Holding())).Quaternion();
	WeaponRoot->SetWorldLocationAndRotation(Eye + GunAside + Hold.RotateVector(Offset), Hold * Carried.Quaternion());

	const bool bClamped = Reaction.FingerClamped() && (Condition.Conscious || Vitals.Dying());
	// Whoever goes down lets go of the gun, unless the finger is clamped on it.
	Grasp = FMath::FInterpTo(Grasp, IsArmed() && (Condition.Conscious || bClamped) ? 1.0 : 0.0, DeltaSeconds, 8.0);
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
	const FVector Eye = ViewPoint();
	const FQuat View = ViewTilted().Quaternion() * GunOffset();
	FVector Muzzle = MuzzleLocation();

	// The bore points at the zero distance on the sight line, raised for drop along the gun's own up axis.
	// Leaning cants the gun while gravity stays put, so a canted shot lands low and to the side, as it does in reality.
	const FVector Zero = Eye + GunAside + View.GetForwardVector() * Spec.ZeroRangeM * 100.0;
	const double Rise = ZeroAngleRad(Round, 0.0, Spec.ZeroRangeM);
	FVector Bore = (Zero - Muzzle).GetSafeNormal();
	Bore = FQuat(View.GetRightVector(), -Rise).RotateVector(Bore);

	FHitResult Wall;
	const auto Blocked = [this, &Wall](const FVector& From, const FVector& To) { return GetWorld()->LineTraceSingleByChannel(Wall, From, To, ECC_Visibility); };
	// The arms reach round a corner, the straight line from the eye does not.
	if (Blocked(Eye, Muzzle) && (GunAside.IsNearlyZero() || Blocked(Eye, GunLine) || Blocked(GunLine, Muzzle)))
	{
		Bore = (Muzzle - Eye).GetSafeNormal(); // the muzzle is inside something, so that is what gets hit
		Muzzle = Eye;
	}
	const double Spread = (Spec.DispersionMoa / 60.0 * 0.5 * (1.0 + 0.8 * (1.0 - Ads)) + Corner.ExtraSpreadDeg()) * UE_DOUBLE_PI / 180.0;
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
	const double Up = Spec.MuzzleRiseDeg() * Corner.KickScale() / Control * FMath::FRandRange(0.88, 1.12);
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
	// Poses from Core/Gait.h come in here, fed by Motion: phase, stride length, speed, TorsoPitchDeg and TorsoRollDeg.
	const FTransform Frame = BodyFrame();
	if (BodyModels.Num() > 0)
	{
		const FTransform Gun = WeaponRoot->GetComponentTransform().GetRelativeTransform(Frame);
		GunHold Grip;
		Grip.Gun = {Peak::ToCore(Gun.GetLocation()), Peak::ToCore(Gun.GetUnitAxis(EAxis::X)), Peak::ToCore(Gun.GetUnitAxis(EAxis::Y)), Peak::ToCore(Gun.GetUnitAxis(EAxis::Z))};
		Grip.Id = Held;
		Grip.Firmness = Grasp;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const HandShape Wanted = HandShapeOf(Grip, Side == 0);
			if (Wanted != Hands[Side])
			{
				const int32 Piece = static_cast<int32>(BodyPiece::LeftHand) + Side;
				if (const FPeakShape* Shape = PeakShapes::Body(static_cast<BodyPiece>(Piece), Wears, Wanted))
				{
					Dress(BodyModels[Piece], *Shape, BodyFinishes);
				}
				Hands[Side] = Wanted;
			}
		}
		const BodyPlacements Places = PlaceBody(Pose, Grip);
		for (int32 Index = 0; Index < BodyModels.Num(); ++Index)
		{
			const BodyPlacement& Place = Places.Pieces[Index];
			const FQuat Turn = FMatrix(Peak::ToUnreal(Place.At.X), Peak::ToUnreal(Place.At.Y), Peak::ToUnreal(Place.At.Z), FVector::ZeroVector).ToQuat();
			BodyModels[Index]->SetWorldTransform(FTransform(Frame.GetRotation() * Turn, Frame.TransformPosition(Peak::ToUnreal(Place.At.Origin)), FVector(1.0, 1.0, Place.Length)));
		}
		return;
	}
	const auto Zones = BodyZones(Pose);
	for (size_t Index = 0; Index < Zones.size(); ++Index)
	{
		const BodyCapsule<Zone>& Part = Zones[Index];
		const FVector A = Frame.TransformPosition(Peak::ToUnreal(Part.A)), B = Frame.TransformPosition(Peak::ToUnreal(Part.B));
		const double Width = Part.Radius / 50.0;
		const FQuat Along = FRotationMatrix::MakeFromZ(B - A).ToQuat();
		const int32 First = static_cast<int32>(Index) * 3;
		BodyParts[First]->SetWorldTransform(FTransform(Along, (A + B) * 0.5, FVector(Width, Width, FMath::Max((B - A).Size() / 100.0, 0.001))));
		BodyParts[First + 1]->SetWorldTransform(FTransform(Along, A, FVector(Width)));
		BodyParts[First + 2]->SetWorldTransform(FTransform(Along, B, FVector(Width)));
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
	const double FallCmS = FMath::Abs(GetCharacterMovement()->Velocity.Z);
	Vitals.ApplyFall(FallCmS / 100.0);
	Motion.Land(FallCmS);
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
