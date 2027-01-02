#include "PeakCharacter.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/Cheats.h"
#include "Core/Gear.h"
#include "Core/MotionSwitches.h"
#include "Core/Outline.h"
#include "Core/SoldierMotion.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PeakAssets.h"
#include "PeakBallistics.h"
#include "PeakBot.h"
#include "PeakBricks.h"
#include "PeakCity.h"
#include "PeakEffects.h"
#include "PeakGameMode.h"
#include "PeakPerson.h"
#include "PeakQuality.h"
#include "PeakShapes.h"
#include "PeakSound.h"
#include "PeakTypes.h"
#include "UObject/ConstructorHelpers.h"

using namespace PeakCore;

namespace PeakBody
{
/** How the invaders move, read once from Content/Motion. Without the file they walk by Gait alone. */
static const Takes& InvaderTakes()
{
	static const Takes All = []
	{
		Takes Read;
		TArray<uint8> Bytes;
		const FString Path = FPaths::ProjectContentDir() / TEXT("Motion/Invaders.motion");
		if (!FPaths::FileExists(Path) || !FFileHelper::LoadFileToArray(Bytes, *Path) || !Read.Read(Bytes.GetData(), static_cast<size_t>(Bytes.Num())))
		{
			UE_LOG(LogTemp, Warning, TEXT("Peak: no movement for the invaders in %s."), *Path);
		}
		return Read;
	}();
	return All;
}

/** Captured movement of real people. The file lies beside the game and not in the repository, see Content/Motion/README.md. Without it the model moves them alone. */
static const Takes& InvaderCaptures()
{
	static const Takes All = []
	{
		Takes Read;
		TArray<uint8> Bytes;
		const FString Path = FPaths::ProjectContentDir() / TEXT("Motion/Captured.motion");
		if (!FPaths::FileExists(Path) || !FFileHelper::LoadFileToArray(Bytes, *Path) || !Read.Read(Bytes.GetData(), static_cast<size_t>(Bytes.Num())))
		{
			UE_LOG(LogTemp, Warning, TEXT("Peak: no captured movement for the invaders in %s."), *Path);
		}
		return Read;
	}();
	return All;
}

/** Nobody dies in the playground, and the player of the speed test has to stand until it is over. */
static bool IsUnhurt(const APeakCharacter& Body)
{
	const APeakGameMode* const Mode = APeakGameMode::Get(&Body);
	return Body.IsPlayerControlled() && (Cheats::Unhurt || (Mode && Mode->Playground()));
}

static Tuned LeanDegPerSecond{"Lean", "Fastest lean", 420.0, 60.0, 1000.0, 20.0, "\xC2\xB0/s", "The body follows the hand exactly up to this speed."};
constexpr double RifleForward = 30.0; // from the eye to the grip while aiming
constexpr double PistolForward = 48.0;

FTransform ToTransform(const ShapeFrame& Frame)
{
	return FTransform(FMatrix(Peak::ToUnreal(Frame.X), Peak::ToUnreal(Frame.Y), Peak::ToUnreal(Frame.Z), FVector::ZeroVector).ToQuat(), Peak::ToUnreal(Frame.Origin));
}

/** The boxes of the city around a body that falls: floors, walls, stairs, furniture. Nobody gets caught on the rods, dead or alive. */
SolidBoxes SolidsNear(const UWorld& World, const FVector& Middle, double Reach)
{
	SolidBoxes Solids;
	const auto Add = [&Solids](const UInstancedStaticMeshComponent& Mesh, int32 Index)
	{
		FTransform Box;
		if (Mesh.GetInstanceTransform(Index, Box, true))
		{
			Solids.Boxes.push_back({Peak::ToCore(Box.GetLocation()), Peak::ToCore(Box.GetScale3D() * 50.0), // the engine cube is 100 wide
				Peak::ToCore(Box.GetUnitAxis(EAxis::X)), Peak::ToCore(Box.GetUnitAxis(EAxis::Y)), Peak::ToCore(Box.GetUnitAxis(EAxis::Z))});
		}
	};
	TArray<FOverlapResult> Found;
	World.OverlapMultiByObjectType(Found, Middle, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(static_cast<float>(Reach)));
	for (const FOverlapResult& Each : Found)
	{
		const UInstancedStaticMeshComponent* Mesh = Cast<UInstancedStaticMeshComponent>(Each.GetComponent());
		if (!Mesh || Mesh->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block)
		{
			continue;
		}
		if (Each.ItemIndex != INDEX_NONE)
		{
			Add(*Mesh, Each.ItemIndex);
			continue;
		}
		for (const int32 Index : Mesh->GetInstancesOverlappingSphere(Middle, static_cast<float>(Reach), true))
		{
			Add(*Mesh, Index);
		}
	}
	return Solids;
}

static TAutoConsoleVariable<float> CameraMotion(TEXT("peak.CameraMotion"), 1.0f,
	TEXT("How much walking, landing and breathing move the view: 0 not at all, 0.5 reduced, 1 full. For people it makes sick."), ECVF_Default);
constexpr float HipFov = 90.0f;
static Tuned AimFov{"Aiming", "Field of view", 65.0, 35.0, 90.0, 1.0, "\xC2\xB0", "While aiming, out of 90. Less is closer."};
static Tuned AimTime{"Aiming", "Time to raise the gun", 1.0, 0.2, 3.0, 0.05, "x", "To the eye. Each gun has its own time."};
static Tuned SwaySize{"Aiming", "Gun sways", 1.0, 0.0, 4.0, 0.1, "x", "Of your gun. Wounds and breath add to it."};
static Tuned GunKick{"Recoil", "Gun kicks", 1.0, 0.0, 3.0, 0.05, "x", "How far the gun moves in the hands."};
}

// ---------------------------------------------------------------- the legs

void UPeakMovement::TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	// The controller has read the stick already and the character ticks after this. Asking for the wish here saves a frame.
	if (APeakCharacter* Body = Cast<APeakCharacter>(CharacterOwner))
	{
		Body->PushWalk(DeltaTime);
	}
	bCrouchMaintainsBaseLocation = true; // in the air the engine would pull the feet up, and the eye jumps with them
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

void UPeakMovement::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	Legs.Guard = bGuard;
	Legs.Ready = bReady;
	if (bOver)
	{
		Legs.Reset();
		Velocity = OverVelocity;
		return;
	}
	if (!bLegs || !IsMovingOnGround() || HasAnimRootMotion())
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

bool UPeakMovement::CanCrouchInCurrentState() const
{
	return bOver || Super::CanCrouchInCurrentState(); // knees up on the way over a wall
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
	Capsule->SetGenerateOverlapEvents(false); // there are no triggers, so nobody has to look for them at every step
	GetMesh()->PrimaryComponentTick.bCanEverTick = false; // the engine's own body stays empty, see UPeakPerson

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
	Wears = Team == 0 ? Attire::Player : Team == 1 ? Attire::Crew : FMath::RandBool() ? Attire::GuestLongHair : Attire::Guest;
	LookIndex = FMath::RandRange(0, PeakShapes::LooksOf(Wears) - 1);
	if (Wears == Attire::Crew)
	{
		// One after the other, so that two who come together are never twins.
		static int32 NextLook = FMath::RandRange(0, OutlineData::GuardLooks - 1);
		NextLook = (NextLook + 1) % OutlineData::GuardLooks;
		static const bool bOldGuards = FParse::Param(FCommandLine::Get(), TEXT("PeakOldGuards"));
		PersonLook = NextLook + (bOldGuards ? OutlineData::GuardLooks : 0);
	}
	const BodyLook& Looked = LookOf(LookIndex);
	const auto ColorOf = [](const Vec3& Color) { return FLinearColor(static_cast<float>(Color.x), static_cast<float>(Color.y), static_cast<float>(Color.z)); };
	// In the order of BodySlot: first what the crew wears, then what everybody else shows.
	struct FLook { FLinearColor Color; float Roughness; };
	TArray<FLook> Looks;
	for (int32 Index = 0; Index < static_cast<int32>(GearFinish::Count); ++Index)
	{
		const GearLook& Look = LookOf(static_cast<GearFinish>(Index));
		Looks.Add({FLinearColor(static_cast<float>(Look.Red), static_cast<float>(Look.Green), static_cast<float>(Look.Blue)), static_cast<float>(Look.Roughness)});
	}
	static_assert(static_cast<int32>(GearFinish::Count) == static_cast<int32>(BodySlot::Skin), "the gear's finishes come first");
	Looks.Add({ColorOf(Looked.Skin), 0.6f});
	Looks.Add({ColorOf(Looked.Hair), 0.7f});
	Looks.Add({FLinearColor(0.6f, 0.58f, 0.54f), 0.3f});     // eyes
	Looks.Add({Team == 0 ? FLinearColor(0.07f, 0.09f, 0.12f) : ColorOf(Looked.Shirt), 0.85f});
	Looks.Add({ColorOf(Looked.Trousers), 0.85f});
	Looks.Add({FLinearColor(0.03f, 0.02f, 0.015f), 0.45f});  // shoes
	for (int32 Index = 0; Index < Looks.Num(); ++Index)
	{
		const bool bNeeded = (Team == 1) == (Index < static_cast<int32>(BodySlot::Skin));
		UMaterialInstanceDynamic* Material = bNeeded ? Peak::MakeMaterial(this, TEXT("M_Body"), Looks[Index].Color) : nullptr;
		if (Material)
		{
			Material->SetScalarParameterValue(TEXT("Roughness"), Looks[Index].Roughness);
			Material->SetScalarParameterValue(TEXT("Night"), Team == 1 ? 1.0f : 0.0f);
		}
		BodyFinishes.Add(Material);
	}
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
	GunFinish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Peak/M_Gun.M_Gun"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (IsArmed())
	{
		Handling.Hold(Held);
	}
	if (Team == 0)
	{
		// Unlit, so the blade stays black under any lamp. Dim enough not to bloom.
		const FLinearColor Colors[] = {FLinearColor(0.002f, 0.002f, 0.002f), FLinearColor(0.06f, 0.85f, 0.3f)};
		for (int32 Index = 0; Index < 2; ++Index)
		{
			UStaticMeshComponent* Mark = AddModel(WeaponRoot, Index == 0 ? BoxModel : BallModel);
			Mark->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Glow"), Colors[Index]));
			Mark->SetCastShadow(false);
			Mark->SetOnlyOwnerSee(true);
			SightPieces.Add(Mark);
		}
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
		if (const FPeakShape* Shape = PeakShapes::Body(Piece, Wears, HandShape::Relaxed, LookIndex))
		{
			Dress(Part, *Shape, BodyFinishes);
		}
		// The camera sits inside the head. The player still sees their own arms, legs and shadow.
		Part->SetOwnerNoSee(Piece == BodyPiece::Head || Piece == BodyPiece::Torso);
		Part->bCastHiddenShadow = true;
		BodyModels.Add(Part);
	}
	Person = UPeakPerson::Wear(*this, Wears, PersonLook, BodyModels);
	if (Person && IsSoldier(Wears, PersonLook))
	{
		Moves.Use(&PeakBody::InvaderTakes());
		Moves.Learn(&PeakBody::InvaderCaptures());
		FPeakBricks::Get(); // begins to load it
	}
	Hands[0] = Hands[1] = static_cast<int32>(HandShape::Relaxed);
	WeaponShape = AddModel(WeaponRoot, nullptr);
	// The player's gun always comes in parts, everybody's does when it is a real model.
	const bool bParts = Team == 0 || PeakAssets::HasGun(WeaponId::M4A1);
	for (int32 Index = 0; bParts && Index < GunPartCount; ++Index)
	{
		GunParts.Add(AddModel(WeaponRoot, nullptr));
	}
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

void APeakCharacter::PlaceSightMark()
{
	if (SightPieces.Num() != 2)
	{
		return;
	}
	const PeakCore::SightMark Mark = FrontMark(ShownGun, GunParts.Num() > 0 && PeakAssets::HasGun(ShownGun));
	// On the part that carries the sight, so it goes with the slide of a pistol.
	const int32 Part = static_cast<int32>(Mark.On);
	USceneComponent* Holder = GunParts.IsValidIndex(Part) ? static_cast<USceneComponent*>(GunParts[Part].Get()) : WeaponRoot.Get();
	const FVector Low = Peak::ToUnreal(Mark.Low), High = Peak::ToUnreal(Mark.High);
	constexpr double DotDepth = 0.08;
	for (const TObjectPtr<UStaticMeshComponent>& Piece : SightPieces)
	{
		Piece->AttachToComponent(Holder, FAttachmentTransformRules::KeepRelativeTransform);
		Piece->SetVisibility(IsArmed());
	}
	SightPieces[0]->SetRelativeTransform(FTransform(FQuat::Identity, (Low + High) * 0.5, (High - Low) / 100.0)); // the engine's shapes are 1 m
	SightPieces[1]->SetRelativeTransform(FTransform(FQuat::Identity, Peak::ToUnreal(Mark.Dot), FVector(DotDepth, Mark.DotCm, Mark.DotCm) / 100.0));
}

void APeakCharacter::BuildWeaponMesh()
{
	PlaceSightMark();
	if (WeaponShape)
	{
		// The player's own gun comes in parts that move, everybody else's generated one in one piece.
		const auto Wear = [this](UStaticMeshComponent* Part, const FPeakShape* Shape)
		{
			if (Shape && GunFinish)
			{
				Part->SetStaticMesh(Shape->Model);
				Part->SetMaterial(0, GunFinish);
			}
			else if (Shape)
			{
				Dress(Part, *Shape, WeaponFinishes);
			}
		};
		for (int32 Index = 0; Index < GunParts.Num(); ++Index)
		{
			const GunPart Part = static_cast<GunPart>(Index);
			GunParts[Index]->EmptyOverrideMaterials(); // a real model brings its own
			if (PeakAssets::HasGun(ShownGun) && !KeepsGenerated(ShownGun, Part))
			{
				GunParts[Index]->SetStaticMesh(PeakAssets::GunPart(ShownGun, Part));
			}
			else
			{
				Wear(GunParts[Index], GunHasPart(ShownGun, Part) ? PeakShapes::WeaponPart(ShownGun, Part, GunFinish != nullptr) : nullptr);
			}
			GunParts[Index]->SetVisibility(IsArmed() && GunHasPart(ShownGun, Part));
		}
		if (GunParts.Num() == 0)
		{
			Wear(WeaponShape, PeakShapes::WholeWeapon(ShownGun, GunFinish != nullptr));
			WeaponShape->SetVisibility(IsArmed());
		}
		return;
	}
	const std::vector<WeaponPart>& Parts = GetWeapon(ShownGun).Parts;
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
	return {Peak::ToCore(GunHeld.GetLocation()), Peak::ToCore(GunHeld.TransformPosition(FVector(GetWeapon(ShownGun).MuzzleForwardCm, 0.0, 0.0)))};
}

FTransform APeakCharacter::BodyFrame() const
{
	const FVector Feet = GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	return FTransform(FRotator(0.0, GetActorRotation().Yaw, 0.0), Feet);
}

FVector APeakCharacter::EyeLocation() const
{
	return BodyFrame().TransformPosition(Peak::ToUnreal(Pose.EyePoint()));
}

FVector APeakCharacter::ViewPoint() const
{
	// Where the whole body moves like a person the eye is in its head already, and the gun must not swing against it on a stair.
	return bMoves ? EyeLocation() : EyeLocation() + BodyFrame().TransformVectorNoScale(Peak::ToUnreal(Motion.HeadShift));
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
	return BodyFrame().TransformPosition(Peak::ToUnreal(Pose.TrunkPoint({0.0, 0.0, 166.0})));
}

FTransform APeakCharacter::GunPlace() const
{
	return GunHeld * BodyFrame(); // in its true size, which from the eye looks the same as what is drawn
}

FVector APeakCharacter::MuzzleDirection() const
{
	return WeaponRoot->GetForwardVector();
}

FVector APeakCharacter::MuzzleLocation() const
{
	return WeaponRoot->GetComponentTransform().TransformPosition(FVector(GetWeapon(ShownGun).MuzzleForwardCm, 0.0, 0.0));
}

FRotator APeakCharacter::ViewRotation() const
{
	const FRotator Control = Controller ? GetControlRotation() : GetActorRotation();
	const double Pitch = FMath::Clamp(FRotator::NormalizeAxis(Control.Pitch) + Recoil.PitchDeg() * (1.0 - KickToHand), -89.0, 89.0);
	return FRotator(Pitch, Control.Yaw + Recoil.YawDeg() * (1.0 - KickToHand), Lean.AngleDeg);
}

FRotator APeakCharacter::ViewTilted() const
{
	FRotator View = ViewRotation();
	View.Roll += Motion.ViewRollDeg;
	if (IsPlayerControlled())
	{
		View.Roll += Recoil.RollDeg() * (1.0 - KickToHand) * PeakBody::CameraMotion.GetValueOnGameThread(); // around the line of sight, so nothing goes astray
	}
	return View;
}

FQuat APeakCharacter::EyeTurn() const
{
	const FQuat Upright = ViewTilted().Quaternion();
	if (Pose.Bones.Limp <= 0.0)
	{
		return Upright;
	}
	// Whoever collapses sees what their head sees.
	const BoneFrame& Head = Pose.Bones.Head;
	const FQuat Turned = BodyFrame().GetRotation() * FMatrix(Peak::ToUnreal(Head.X), Peak::ToUnreal(Head.Y), Peak::ToUnreal(Head.Z), FVector::ZeroVector).ToQuat();
	return FQuat::Slerp(Upright, Turned, Pose.Bones.Limp);
}

TissueTrack APeakCharacter::Probe(const FVector& Start, const FVector& Direction, double LengthCm, const Cartridge& Round, double SpeedMps) const
{
	const FTransform Frame = BodyFrame();
	const Vec3 From = Peak::ToCore(Frame.InverseTransformPosition(Start)), Way = Peak::ToCore(Frame.InverseTransformVectorNoScale(Direction));
	if (const PersonPose* Drawn = Person ? Person->DrawnBones() : nullptr)
	{
		return TraceOutlined(Pose, BodyOutline(Wears, *Drawn, Pose, PersonLook), From, Way, LengthCm, Round, SpeedMps);
	}
	return TraceBody(Pose, From, Way, LengthCm, Round, SpeedMps);
}

// ---------------------------------------------------------------- frame

void APeakCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Dt = DeltaSeconds;
	const double Speed = GetVelocity().Size2D();
	Vitals.Update(Dt, FMath::Clamp((Speed - 150.0) / (GuardLegs::Run - 150.0), 0.0, 1.0));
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
	UpdateGait(Dt, Condition);
	UpdateView(Dt, Condition);
	UpdateWeapon(Dt, Condition);
	UpdateBodyMeshes();
	UpdateFill(Dt);
	Bleed(Dt);
}

void APeakCharacter::UpdateFill(double DeltaSeconds)
{
	constexpr double Every = 0.1;
	FillWait -= DeltaSeconds;
	if (Team == 0 || FillWait > 0.0)
	{
		return; // the player's own arms and gun are right as they are
	}
	FillWait = Every;
	const APeakGameMode* Game = APeakGameMode::Get(this);
	const APlayerCameraManager* Viewer = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const FVector Chest = ChestLocation();
	const bool bLit = Game && Game->City() && Game->City()->HasPower() && Viewer;
	const double Wanted = bLit ? APeakBot::FillAt(Game->City()->Layout(), Chest, FVector::Dist(Chest, Viewer->GetCameraLocation())) * (Peak::Features().RealLamps ? PeakCore::RealRoomFill : 1.0) : 0.0;
	if (FMath::Abs(Wanted - Fill) < 0.004 && (Wanted > 0.0 || Fill <= 0.0))
	{
		return; // nobody sees that, and it would go to every part of the body and the gun
	}
	const double Next = FMath::Abs(Wanted - Fill) < 0.01 ? Wanted : FMath::Lerp(Fill, Wanted, 0.35);
	if (Next == Fill)
	{
		return;
	}
	Fill = Next;
	const auto Show = [this](UPrimitiveComponent* Part)
	{
		if (Part)
		{
			Part->SetCustomPrimitiveDataFloat(0, static_cast<float>(Fill)); // "Fill" in the materials
		}
	};
	Show(Person.Get());
	Show(WeaponShape.Get());
	for (const TArray<TObjectPtr<UStaticMeshComponent>>* Parts : {&BodyModels, &GunParts, &BodyParts, &Gear, &WeaponParts})
	{
		for (const TObjectPtr<UStaticMeshComponent>& Part : *Parts)
		{
			Show(Part.Get());
		}
	}
}

bool APeakCharacter::OnFeet() const
{
	return GetCharacterMovement()->IsMovingOnGround() || GetCharacterMovement()->MovementMode == MOVE_None;
}

bool APeakCharacter::Climb(const LowWall& Wall)
{
	UCharacterMovementComponent* const Movement = GetCharacterMovement();
	if (!bMoves || Over.Is() || bIsCrouched || !Movement->IsMovingOnGround() || Reaction.Shocked() || Vitals.Treating() || Weapon().Reloading() || Swap.Changing() || !Handling.Ready() || Vitals.GetFunction().Limp > 0.0
		|| !Over.Begin(PeakBody::InvaderTakes(), Wall, Peak::ToCore(BodyFrame().GetLocation()), GetVelocity().Size2D()))
	{
		return false;
	}
	Movement->SetMovementMode(MOVE_None);
	Movement->Velocity = Peak::ToUnreal(Over.Velocity());
	return true;
}

void APeakCharacter::UpdateClimb(double DeltaSeconds, bool bConscious)
{
	UCharacterMovementComponent* const Movement = GetCharacterMovement();
	if (Movement->MovementMode != MOVE_None)
	{
		return;
	}
	if (!bConscious)
	{
		// Shot on the way over. The body falls onto whatever is under it, and nothing pushes his capsule out of the wall.
		Over.Stop();
		Movement->Velocity = FVector::ZeroVector;
		return;
	}
	const bool bFlew = Over.InAir();
	Over.Update(DeltaSeconds);
	if (!Over.Is())
	{
		Movement->SetMovementMode(MOVE_Walking);
		return;
	}
	SetActorLocation(Peak::ToUnreal(Over.Place()) + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	Movement->Velocity = Peak::ToUnreal(Over.Velocity());
	const APeakGameMode* const Game = APeakGameMode::Get(this);
	if (bFlew && !Over.InAir() && Game && Game->Sound())
	{
		Game->Sound()->Land(BodyFrame().GetLocation(), 260.0);
	}
}

void APeakCharacter::UpdateMovement(double DeltaSeconds, const Function& Condition)
{
	UpdateClimb(DeltaSeconds, Condition.Conscious);
	const bool bLow = Condition.Conscious ? Intent.bCrouch || !Condition.CanStand : bIsCrouched; // a body falls from the posture it had
	const bool bSmall = bLow || Hop.Tucked();
	if (bSmall && !bIsCrouched)
	{
		Crouch();
	}
	else if (!bSmall && bIsCrouched)
	{
		UnCrouch();
	}
	double& Down = Pose.Lean.Posture.Down;
	Down = Condition.Conscious ? Seat.Update(!Condition.CanStand, DeltaSeconds) : Down;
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
	const bool bRan = bSprinting;
	bSprinting = Intent.bSprint && Condition.CanSprint && Intent.Move.X > 0.5 && !bLow && !Intent.bAim;
	if (bPlayer && bSprinting && !bRan)
	{
		Guns[static_cast<int32>(Held)].CancelReload(); // both hands are needed for one or the other
	}
	Breath.Update(bSprinting && GetVelocity().Size2D() > Pace::Jog, DeltaSeconds);
	double Speed = 0.0;
	if (bPlayer)
	{
		Speed = bLow ? Pace::Crouch : bSprinting ? Pace::Sprint * Pace::Load(GunKg) * Breath.Speed() : Pace::Jog;
		Speed *= Pace::Direction(Intent.Move.X, Intent.Move.Y) * Motion.LandingSpeed() * Pace::OnSlope(Ride.Rise(), GetVelocity().Size2D());
	}
	else
	{
		Speed = bLow ? GuardLegs::Crouch : bSprinting ? GuardLegs::Run : GuardLegs::Walk * (Intent.Move.X < -0.1 ? 0.75 : 1.0);
	}
	Speed *= Condition.MoveSpeed * FMath::Lerp(1.0, 0.6, Ads);
	// A hurt leg takes short, quick steps: the body lurches while the weight is on it.
	Speed *= 1.0 - 0.45 * Condition.Limp * FMath::Max(FMath::Sin(Pose.StridePhase) * (Condition.LimpSide < 0.0 ? -1.0 : 1.0), 0.0);
	if (bMoves)
	{
		// On a stair people go slower. He may want only a share of his speed, and of that it depends.
		const double Share = FMath::Clamp(Intent.Move.Size(), 0.05, 1.0);
		Speed = FMath::Min(Speed, Moves.Fastest(Speed * Share) / Share);
	}
	GetCharacterMovement()->MaxWalkSpeed = static_cast<float>(Speed);
	GetCharacterMovement()->MaxWalkSpeedCrouched = static_cast<float>(Speed);
	if (UPeakMovement* Walk = Cast<UPeakMovement>(GetCharacterMovement()))
	{
		Walk->bLegs = bPlayer || Condition.Conscious;
		Walk->bGuard = !bPlayer;
		Walk->GunKg = GunKg;
		Walk->bReady = bPlayer && (Intent.bAim || bLow);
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
			const APeakGameMode* Game = APeakGameMode::Get(this);
			if (Game && Game->Sound() && GetGameTimeSinceCreation() > 2.0f) // the dead who lie there from the start make no noise
			{
				Game->Sound()->Collapse(BodyFrame().GetLocation());
			}
			GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, Response);
		}
		else if (Condition.Conscious)
		{
			bOutOfTheWay = false;
			GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, Response);
		}
	}
}

void APeakCharacter::PushWalk(double DeltaSeconds)
{
	const FVector2D Move = Intent.Move.GetClampedToMaxSize(1.0);
	const bool bMay = Vitals.Conscious() && !Move.IsNearlyZero();
	const FRotator Facing(0.0, Controller ? GetControlRotation().Yaw : GetActorRotation().Yaw, 0.0);
	FVector Way = bMay ? Facing.RotateVector(FVector(Move.X, Move.Y, 0.0)) : FVector::ZeroVector;
	if (IsPlayerControlled())
	{
		WorkLeap(Way, DeltaSeconds);
		// A shoulder that would catch on a door frame goes past it. Never while somebody works a corner.
		const bool bFree = bMay && GetCharacterMovement()->IsMovingOnGround() && !bIsCrouched && !Intent.bAim && !Intent.bRound && Move.X > 0.5 && Move.Size() > 0.8
			&& FMath::Abs(Lean.AngleDeg) < 6.0 && Corner.Holding() <= 0.0;
		const FVector On = Way.GetSafeNormal2D(), Right(-On.Y, On.X, 0.0), Feet = BodyFrame().GetLocation();
		const double Aside = Door.Update(GetVelocity().Size2D(), bFree, DeltaSeconds,
			[&](double Beside, double Up, double Length) { return WayFree(Feet + Right * Beside + FVector(0.0, 0.0, Up), On, Length); });
		Way += Right * (Aside / FMath::Max(static_cast<double>(GetCharacterMovement()->MaxWalkSpeed), 1.0));
	}
	if (bMay)
	{
		AddMovementInput(Way);
	}
}

bool APeakCharacter::GroundUnder(double X, double Y, double From, double To, double& Z) const
{
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(PeakGround), false, this);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, FVector(X, Y, From), FVector(X, Y, To), ECC_Pawn, Query))
	{
		return false;
	}
	Z = Hit.bStartPenetrating ? From : Hit.ImpactPoint.Z;
	return true;
}

double APeakCharacter::WayFree(const FVector& From, const FVector& Direction, double Length) const
{
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(PeakWay), false, this);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, From, From + Direction * Length, ECC_Pawn, Query))
	{
		return Length;
	}
	return Hit.bStartPenetrating ? 0.0 : static_cast<double>(Hit.Distance);
}

void APeakCharacter::WorkLeap(const FVector& Way, double DeltaSeconds)
{
	UPeakMovement* const Walk = Cast<UPeakMovement>(GetCharacterMovement());
	if (!Walk || DeltaSeconds <= 0.0)
	{
		return;
	}
	const bool bPressed = bLeapNew;
	bLeapNew = false;
	LeapAsked = FMath::Max(LeapAsked - DeltaSeconds, 0.0);
	const Vec3 Feet = Peak::ToCore(BodyFrame().GetLocation());
	if (!Hop.Is())
	{
		const Function Able = Vitals.GetFunction();
		const bool bGround = Walk->IsMovingOnGround();
		LeapFloor = bGround ? Feet.z : LeapFloor;
		const bool bAble = Able.Conscious && Able.CanStand && Able.Limp <= 0.3 && !Reaction.Shocked() && !Vitals.Treating() && !Outreach.Steers() && (bGround ? !bIsCrouched : Walk->IsFalling());
		const bool bAsks = bGround ? LeapAsked > 0.0 || (ClamberTuning::ByItself && bSprinting) : !Way.IsNearlyZero();
		Clamber::Answer Wall = Clamber::Answer::No;
		if (bAble && bAsks)
		{
			Wall = Hop.Begin(Feet, Peak::ToCore(Walk->Velocity), Peak::ToCore(Way), bGround, LeapFloor,
				[this](double X, double Y, double From, double To, double& Z) { return GroundUnder(X, Y, From, To, Z); },
				[this](const Vec3& From, const Vec3& Direction, double Length) { return WayFree(Peak::ToUnreal(From), Peak::ToUnreal(Direction), Length); });
		}
		if (Wall == Clamber::Answer::No && bPressed)
		{
			Jump();
		}
		LeapAsked = Wall == Clamber::Answer::Soon ? LeapAsked : 0.0;
		if (Wall != Clamber::Answer::Now)
		{
			return;
		}
		Walk->SetMovementMode(MOVE_Flying); // it still stops at whatever is in the way
		Walk->bOver = true;
	}
	if (!Vitals.Conscious())
	{
		Hop.Stop();
		Walk->bOver = false;
		Walk->SetMovementMode(MOVE_Falling);
		return;
	}
	Walk->OverVelocity = Peak::ToUnreal(Hop.Update(Feet, Peak::ToCore(Way), DeltaSeconds));
	if (!Hop.Is())
	{
		// On top he stands, behind it he falls the rest of the way.
		Walk->bOver = false;
		Walk->Velocity = Walk->OverVelocity;
		Walk->SetMovementMode(Hop.OnTop() ? MOVE_Walking : MOVE_Falling);
	}
}

void APeakCharacter::UpdateLean(double DeltaSeconds, const Function& Condition)
{
	if (IsPlayerControlled())
	{
		// Against the edge and the posture of the last frame: both change slowly, and the lean has to be known before the body moves.
		CornerShotInput Out;
		Out.Held = Intent.bRound;
		Out.Aiming = Intent.bAim;
		Out.Able = IsArmed() && Condition.Conscious && !Reaction.Shocked() && !Weapon().Reloading() && !Vitals.Treating() && GetCharacterMovement()->IsMovingOnGround();
		Out.Edge = Corner.Seen();
		Out.SpeedCmS = GetVelocity().Size2D();
		Out.RollDeg = Intent.LeanTargetDeg;
		Out.LeanDeg = Lean.AngleDeg;
		Out.MostLeanDeg = LeanPose::FullLeanDeg * Condition.LeanLimit;
		Out.Posture = Pose.Lean.Posture;
		Out.MuzzleForwardCm = GetWeapon(Held).MuzzleForwardCm;
		Out.HandSide = Swap.Side();
		Out.GunLevel = Handling.Level();
		Out.Gun = Held;
		Out.OwnCrouch = Motion.Crouch * CrouchKept;
		Out.CanRise = !bIsCrouched || Condition.CanStand;
		Out.ViewPitchDeg = Pose.AimPitchDeg;
		Out.GunForwardCm = Held == WeaponId::Glock17 ? PeakBody::PistolForward : PeakBody::RifleForward;
		Out.GunSideCm = GunSide;
		Out.GunRoomCm = Handling.RoomCm();
		Out.MuzzleDown = Handling.UpDeg() < -8.0;
		const FTransform Frame = BodyFrame();
		Outreach.Update(Out, DeltaSeconds, [this, &Frame](const Vec3& From, const Vec3& Direction, double Length) { return FreeInBody(Frame, From, Direction, Length); });
		KickToHand = MoveTowards(KickToHand, Outreach.Steers() ? 1.0 : 0.0, DeltaSeconds / 0.12);
	}
	double Least = -LeanPose::FullLeanDeg * Condition.LeanLimit;
	double Most = -Least;
	const double Wanted = FMath::Clamp(IsPlayerControlled() ? Outreach.LeanDeg() : Intent.LeanTargetDeg, Least, Most);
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
	else
	{
		HandInput Holds;
		Holds.Gun = Held;
		Holds.Handling = Condition.Handling;
		Holds.Asked = Intent.HandSide != 0 ? Intent.HandSide : 1;
		Holds.Free = IsArmed() && Condition.Conscious && !Reaction.Shocked() && !Weapon().Reloading() && !Vitals.Treating() && Handling.Ready() && Across.AtShoulder();
		Swap.Update(Holds, DeltaSeconds);
	}
}

double APeakCharacter::FreeInBody(const FTransform& Frame, const Vec3& From, const Vec3& Direction, double Length) const
{
	const FVector Start = Frame.TransformPosition(Peak::ToUnreal(From));
	const FVector End = Start + Frame.TransformVectorNoScale(Peak::ToUnreal(Direction)) * Length;
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility))
	{
		return Length;
	}
	return Hit.bStartPenetrating ? 0.0 : static_cast<double>(Hit.Distance);
}

void APeakCharacter::WorkCorner(double DeltaSeconds, const Function& Condition)
{
	const FTransform Frame = BodyFrame();
	const auto Free = [this, &Frame](const Vec3& From, const Vec3& Direction, double Length) { return FreeInBody(Frame, From, Direction, Length); };

	const WeaponAction& Gun = Weapon();
	PeekInput Feel;
	Feel.LeanDeg = Lean.AngleDeg;
	Feel.Posture = Pose.Lean.Posture;
	Feel.AimPitchDeg = Pose.AimPitchDeg;
	Feel.GunForwardCm = Held == WeaponId::Glock17 ? PeakBody::PistolForward : PeakBody::RifleForward;
	Feel.MuzzleForwardCm = Gun.Spec().MuzzleForwardCm;
	Feel.SightHeightCm = Gun.Spec().SightHeightCm;
	Feel.SpeedCmS = GetVelocity().Size2D();
	Feel.GunSideCm = GunSide;
	Feel.HandSide = Swap.Side();
	Feel.GunRoomCm = Handling.RoomCm();
	Feel.UnderEye = Ready.UnderEye();
	Feel.Aiming = Intent.bAim;
	Feel.Round = !Outreach.OverTop() && (Outreach.Steers() || (Intent.bRound && !Intent.bAim));
	const bool bCanRest = IsArmed() && Condition.Conscious && !Reaction.Shocked() && !Gun.Reloading() && !Vitals.Treating() && GetCharacterMovement()->IsMovingOnGround();
	Feel.CanRest = bCanRest && !Outreach.Top().Near(); // the gun is at one of the two
	Corner.Update(Feel, DeltaSeconds, Free);
	const bool bOver = bIsCrouched && Condition.CanStand && Intent.bAim && bCanRest;
	CrouchKept = FMath::FInterpTo(CrouchKept, bOver ? CrouchToShootOver(Pose.AimPitchDeg, Lean.AngleDeg, Free) : 1.0, DeltaSeconds, 12.0);

	HandInput Holds;
	Holds.Gun = Held;
	Holds.Handling = Condition.Handling;
	Holds.Corner = Corner.Side();
	Holds.Blind = Corner.Blind();
	Holds.Round = Outreach.Steers();
	Holds.Aiming = Intent.bAim;
	Holds.Trigger = Intent.bTrigger;
	Holds.LeanDegPerSec = DeltaSeconds > 0.0 ? (Lean.AngleDeg - LastLean) / DeltaSeconds : 0.0;
	Holds.Free = IsArmed() && Condition.Conscious && !Reaction.Shocked() && !Gun.Reloading() && !Vitals.Treating() && Handling.Ready();
	LastLean = Lean.AngleDeg;
	const FrontEdge& Front = Corner.Closest();
	Holds.Peek = PeeksTo.Update(Front.Side, Front.Y, EyeSide(Lean.AngleDeg, Pose.Lean.Posture), Lean.AngleDeg, GetVelocity().Size2D(), DeltaSeconds);
	Swap.Update(Holds, DeltaSeconds);
	Felt.Update(IsArmed() && Condition.Conscious ? BlindShare() : 0.0, Intent.bAim, DeltaSeconds);

	if (Corner.JustTouched())
	{
		GunWeight.Knock(-70.0 * Corner.Side());
		const APeakGameMode* Game = APeakGameMode::Get(this);
		if (Game && Game->Sound())
		{
			Game->Sound()->GunTouch(Held, MuzzleLocation());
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
	In.Grounded = OnFeet();
	In.Crouched = bIsCrouched;
	In.Sprinting = bSprinting && GetVelocity().Size2D() > Pace::Jog;
	In.Ready = Intent.bTrigger || Intent.bAim;
	In.Aim = Ads;
	In.Strain = FMath::Max(Ramp(Vitals.HeartRate(), 75.0, 160.0), 1.0 - Breath.Left);
	In.GunKg = IsArmed() ? Weapon().Spec().LoadedMassKg : 0.0;
	In.CameraMotion = !Condition.Conscious ? 0.0 : IsPlayerControlled() ? PeakBody::CameraMotion.GetValueOnGameThread() : 1.0;
	In.Outside = !IsPlayerControlled();
	In.GunTrails = false;
	if (IsPlayerControlled())
	{
		// The eye goes over stairs as the ground does, and not as the capsule is pushed up their steps.
		Ride.Update(Peak::ToCore(Feet), In.Velocity, GetCharacterMovement()->IsMovingOnGround(), DeltaSeconds,
			[this](double X, double Y, double From, double To, double& Z) { return GroundUnder(X, Y, From, To, Z); });
		In.Rides = true;
		In.Ride = Ride.Eye();
		In.Rise = Ride.Rise();
		In.Climbs = Hop.Is();
	}
	Motion.Update(In);

	Pose.AimPitchDeg = Controller ? FRotator::NormalizeAxis(GetControlRotation().Pitch) : 0.0;
	// Legs that give way after a jump bend like a crouch, so the eye, the body and its hit zones go down together.
	Pose.Lean.Posture.Crouch = FMath::Min(Motion.Crouch * CrouchKept + Motion.Landing / 48.0, 1.0) + Outreach.DuckBy(); // deeper than a crouch behind low cover
	if (!IsPlayerControlled() && Condition.Conscious)
	{
		// Only the guards: this takes their eyes 9 cm down, and the player keeps the height that every corner is measured for.
		Pose.Lean.Posture.Crouch = FMath::Min(Pose.Lean.Posture.Crouch + DuckBehindGun(Grasp, Across.Share(), Ads, Lean.AngleDeg) * (1.0 - Motion.Crouch), 1.0);
	}

	const APeakGameMode* Game = APeakGameMode::Get(this);
	if (Game && Game->Sound())
	{
		for (int32 Index = 0; Index < Motion.PlantCount; ++Index)
		{
			const FootPlant& Plant = Motion.Plants[Index];
			if (Plant.Side == 0.0)
			{
				continue; // both feet after a fall: see Landed
			}
			const double Speed = GetVelocity().Size2D();
			const StepGait Kind = bIsCrouched ? StepGait::Creep : Speed > 420.0 ? StepGait::Run : StepGait::Walk;
			const double Hurt = Plant.Side == Condition.LimpSide ? 0.45 * Condition.Limp : 0.0;
			Game->Sound()->Footstep(Feet, Kind, static_cast<float>((Speed < 60.0 ? 0.5 : 1.0) * (1.0 - Hurt)));
		}
		if (Vitals.Treating())
		{
			Game->Sound()->Bandage(ChestLocation(), Vitals.TreatmentProgress());
		}
		if (IsPlayerControlled())
		{
			Game->Sound()->SetBody(In.Strain, Condition.Alive ? Vitals.HeartRate() : 0.0, FMath::Clamp(Vitals.PainLevel(), 0.0, 1.0));
		}
	}
}

void APeakCharacter::UpdateGait(double DeltaSeconds, const Function& Condition)
{
	if (!IsPlayerControlled())
	{
		const double Pace2D = GetVelocity().Size2D();
		const bool bHandsBusy = !IsArmed() || Vitals.Treating() || Weapon().Reloading() || !Handling.Ready() || Swap.Changing();
		const bool bUsed = Intent.bAim || Intent.bTrigger || bIsCrouched || bHandsBusy || !Condition.Conscious;
		Across.Update(CarriesAcross(bUsed ? GunWish::Used : Intent.bGunUp ? GunWish::Ready : GunWish::Rests, Pace2D, Stride.Brakes(), Across.Share() > 0.5), Stride.Phase(), Pace2D, DeltaSeconds, Intent.bAlert);
	}
	GaitInput In;
	In.Position = Peak::ToCore(BodyFrame().GetLocation());
	In.YawDeg = GetActorRotation().Yaw;
	In.Faces = !IsPlayerControlled() && Intent.bFaces;
	In.FaceDeg = Intent.FaceYaw;
	In.Velocity = Peak::ToCore(GetVelocity());
	In.Wants = GetCharacterMovement()->GetCurrentAcceleration().Size2D() / FMath::Max(GetCharacterMovement()->GetMaxAcceleration(), 1.0f) * GetCharacterMovement()->GetMaxSpeed();
	In.Grounded = OnFeet();
	In.Conscious = Condition.Conscious;
	In.Hold = Grasp;
	In.Aim = Ads;
	In.Carry = Across.Share();
	In.Alert = IsPlayerControlled() || Intent.bAlert ? 1.0 : 0.0;
	In.Shouldered = IsPlayerControlled() ? 0.0 : 1.0;
	In.Stance = GunStance(ShownGun);
	In.Side = Swap.Side();
	In.Corner = Corner.Seen().Side;
	In.Hunch = Outreach.Hunched();
	In.Limp = Condition.Limp;
	In.LimpSide = Condition.LimpSide;
	In.Effort = FMath::Max(Ramp(Vitals.HeartRate(), 75.0, 160.0), 1.0 - Breath.Left);
	In.Stature = LookOf(LookIndex).Stature;
	In.StrideCm = Motion.StrideLength;
	In.StridePhase = Motion.StridePhase;
	const WeaponAction& Gunfire = Guns[static_cast<int32>(Held)];
	In.Alive = Vitals.Alive() && !Vitals.Dying();
	In.Grip = !Condition.Conscious && Vitals.Dying() && IsArmed() && Reaction.Gripping();
	In.Busy = Intent.bTrigger || bTriggerWas || Reaction.FingerClamped() || Vitals.Treating() || Gunfire.Reloading() || (IsArmed() && !Handling.Ready());
	In.Nurses = !IsPlayerControlled();
	In.Weak = 1.0 - Condition.Vision;
	In.BloodLoss = 1.0 - Vitals.BloodMl() / Physiology::FullBloodMl;
	const double Below = Condition.Conscious ? Motion.FootReach() : 160.0;
	const bool bFalls = !Condition.Conscious;
	const auto Ground = [this, Below, bFalls](double X, double Y, double Near)
	{
		if (Over.Is())
		{
			return GroundPoint{BodyFrame().GetLocation().Z, {0.0, 0.0, 1.0}}; // the wall is not for his feet
		}
		// A foot may find a step that is higher than itself. What falls lies on what is under it, and not on the table above.
		const double Above = bFalls ? 5.0 : 60.0;
		GroundPoint Under;
		Under.Z = bFalls ? Near - Below : Near;
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByObjectType(Hit, FVector(X, Y, Near + Above), FVector(X, Y, Near - Below), FCollisionObjectQueryParams(ECC_WorldStatic)) && !Hit.bStartPenetrating)
		{
			Under.Z = Hit.ImpactPoint.Z;
			Under.Normal = Peak::ToCore(Hit.ImpactNormal);
		}
		return Under;
	};
	bMoves = false;
	if (bFalls && !Stride.AtRest())
	{
		Moves.Reset();
		const FVector Hips = BodyFrame().TransformPosition(Peak::ToUnreal(Pose.Bones.Pelvis.Point({0.0, 0.0, 92.0})));
		const SolidBoxes Solids = PeakBody::SolidsNear(*GetWorld(), Hips, 170.0);
		if (!Solids.Boxes.empty())
		{
			Stride.Update(Pose, In, DeltaSeconds, Ground, Solids);
			return;
		}
	}
	Stride.Update(Pose, In, DeltaSeconds, Ground);
	bMoves = !IsPlayerControlled() && Person && IsSoldier(Wears, PersonLook) && Condition.Conscious && In.Grounded
		&& Moves.Works() && Pose.Lean.Posture.Down < Mover::GoneAt;
	if (!bMoves)
	{
		Moves.Reset();
		return;
	}
	// Until it is loaded he goes by his takes.
	FPeakBricks* const Bricks = FPeakBricks::Get();
	if (Moves.Asks() != Bricks)
	{
		Moves.Use(Bricks);
	}
	MoverInput Now;
	Now.Polish = MotionSwitches::Polish();
	Now.Seen = WasRecentlyRendered(0.3f);
	Now.Position = In.Position;
	Now.YawDeg = In.YawDeg;
	Now.PitchDeg = Pose.AimPitchDeg;
	Now.FaceDeg = Over.Is() ? Over.YawDeg() : In.Faces ? In.FaceDeg : In.YawDeg;
	Now.Over = Over.Is() ? &Over : nullptr;
	Now.Velocity = In.Velocity;
	const FVector Push = GetCharacterMovement()->GetCurrentAcceleration();
	Now.Wants = Peak::ToCore(Push.GetSafeNormal2D() * In.Wants);
	Now.Aim = Ads;
	Now.Carry = Across.Share();
	Now.Side = In.Side;
	Now.Alert = Intent.bAlert;
	Now.Low = bIsCrouched;
	Now.Limps = Condition.Limp <= 0.0 ? 0 : Condition.LimpSide < 0.0 ? -1 : 1;
	Now.Down = Pose.Lean.Posture.Down;
	Now.Stock = ShownGun == WeaponId::Glock17 ? 0.0 : 1.0;
	Now.Behind = ButtBehindEye(ShownGun);
	Now.Below = ButtBelowEye(ShownGun);
	Moves.Update(Pose, Now, DeltaSeconds, Ground);
	if (Bricks)
	{
		Bricks->Note(Moves.Made(), DeltaSeconds);
	}
}

void APeakCharacter::UpdateView(double DeltaSeconds, const Function& Condition)
{
	const bool bPlayer = IsPlayerControlled();
	if (Controller)
	{
		FRotator Looks = Controller->GetControlRotation();
		if (bPlayer)
		{
			const bool bHand = Outreach.Steers();
			const ShotKick::Turn Kept = bHand ? Recoil.Answer(HandTurned.X, HandTurned.Y)
				: Recoil.Answer(FRotator::NormalizeAxis(Looks.Yaw - LookedAt.Yaw), FRotator::NormalizeAxis(Looks.Pitch - LookedAt.Pitch));
			HandTurned = FVector2D::ZeroVector;
			Outreach.Kick(Kept.Yaw, Kept.Pitch); // does nothing while the eyes have the controller
			Looks.Yaw += bHand ? 0.0 : Kept.Yaw;
			Looks.Pitch += bHand ? 0.0 : Kept.Pitch;
		}
		ShotKick::Turn Thrown = Recoil.Update(DeltaSeconds);
		if (bPlayer && Outreach.Steers())
		{
			Outreach.Kick(Thrown.Yaw, Thrown.Pitch); // the picture stands still, the gun climbs in the hand
			Thrown = ShotKick::Turn();
		}
		if (FMath::Abs(Thrown.Pitch) + FMath::Abs(Thrown.Yaw) > 1.0e-6 || !Looks.Equals(Controller->GetControlRotation(), 1.0e-6))
		{
			Looks.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Looks.Pitch) + Thrown.Pitch, -88.0, 88.0);
			Looks.Yaw += Thrown.Yaw;
			Controller->SetControlRotation(Looks);
		}
		LookedAt = Controller->GetControlRotation();
	}
	else
	{
		Recoil.Update(DeltaSeconds);
	}

	const HandSway Wander = bPlayer && IsArmed() ? SwayOf(ShownGun) : HandSway{1.0, 1.0};
	SwayTime += DeltaSeconds * Wander.Tempo;
	const double T = SwayTime;
	const double Steadiness = (bIsCrouched ? 0.65 : 1.0) * FMath::Lerp(Corner.SwayScale(), PeekTuning::BlindSway, Outreach.Top().Share()) * Wander.Size * (bPlayer ? PeakBody::SwaySize.Now() : 1.0);
	Sway.X = Condition.SwayDeg * Steadiness * (0.6 * FMath::Sin(T * 1.13) + 0.3 * FMath::Sin(T * 2.71 + 1.0) + 0.1 * FMath::Sin(T * 7.3));
	Sway.Y = Condition.SwayDeg * Steadiness * (0.6 * FMath::Sin(T * 1.57 + 2.0) + 0.3 * FMath::Sin(T * 3.19) + 0.1 * FMath::Sin(T * 8.9));

	// The whole view turns with the torso, so the horizon tilts by exactly the angle leaned.
	Camera->SetWorldLocationAndRotation(ViewPoint(), EyeTurn());
	// The picture draws in together with the gun, which starts and arrives gently, and opens for a moment when a shot shoves the shooter.
	const double Shove = bPlayer ? Recoil.WidenDeg() * PeakBody::CameraMotion.GetValueOnGameThread() : 0.0;
	Camera->SetFieldOfView(static_cast<float>(FMath::Lerp(static_cast<double>(PeakBody::HipFov), PeakBody::AimFov.Now(), AimPathAt(ShownGun, Ads).Share * (bPlayer ? Handling.Level() : 1.0)) + Shove));
}

void APeakCharacter::UpdateWeapon(double DeltaSeconds, const Function& Condition)
{
	WeaponAction& Gun = Guns[static_cast<int32>(Held)];
	const WeaponSpec& Spec = Gun.Spec();
	const bool bBusy = Vitals.Treating() || Gun.Reloading() || (IsArmed() && !Handling.Ready());
	const double AimRate = DeltaSeconds * FMath::Max(Condition.Handling, 0.2) / (Spec.AdsSeconds * PeakBody::AimTime);
	const double AimGoal = Intent.bAim && IsArmed() && !bBusy ? (IsPlayerControlled() ? Corner.AimLimit() : 1.0) : 0.0;
	Ads = MoveTowards(Ads, AimGoal, AimRate);

	const bool bClamped = Reaction.FingerClamped() && (Condition.Conscious || Vitals.Dying());
	// Whoever goes down lets go of the gun, unless the finger is clamped on it.
	const bool bHolds = IsArmed() && (Condition.Conscious || (Vitals.Dying() && Reaction.Gripping()));
	Grasp = FMath::FInterpTo(Grasp, bHolds && Handling.InHand() ? 1.0 : 0.0, DeltaSeconds, 8.0);
	const bool bMine = Swap.CanFire() && !Corner.WaitsForTheEye(Intent.bAim) && (!Outreach.Steers() || Corner.Settled() || Outreach.Top().Settled()); // a held trigger fires as soon as this is over
	const bool bTrigger = IsArmed() && Handling.Ready() && ((bMine && Intent.bTrigger && Condition.Conscious && Across.AtShoulder()) || bClamped);
	if (bTrigger && Vitals.Treating())
	{
		Vitals.CancelTreatment();
	}
	const bool bAims = IsPlayerControlled() && Condition.Conscious;
	const bool bPulls = Patience.Update(bTrigger, bAims && Handling.Levelling(), IsArmed() && Handling.Ready() && Gun.Ammo() > 0 && !Gun.Reloading(), Spec.Mode == FireMode::Auto);
	const int32 Shots = Gun.Update(DeltaSeconds, bPulls, Condition.Handling);
	if (Cheats::EndlessRounds && IsPlayerControlled() && !Gun.Reloading())
	{
		Gun.TopUp();
	}
	const APeakGameMode* Game = APeakGameMode::Get(this);
	if (bTrigger && Gun.Ammo() == 0 && !Gun.Reloading() && Shots == 0)
	{
		if (!bTriggerWas && Game && Game->Sound())
		{
			Game->Sound()->Handle(Held, GunStage::DryFire, WeaponRoot->GetComponentLocation());
		}
		Gun.StartReload();
	}
	bTriggerWas = bTrigger;

	const FVector Eye = ViewPoint();
	const FQuat Straight = EyeTurn() * GunOffset();
	const FQuat Turned = IsPlayerControlled() ? HandTurn() : FQuat::Identity;
	const FQuat Aim = Straight * Turned;
	const FQuat Canted = Straight * FRotator(0.0, 0.0, IsPlayerControlled() ? Corner.CantDeg() : 0.0).Quaternion();
	const FTransform Frame = BodyFrame();

	// At a corner the gun goes to the edge ahead of the eye, and the hands with it.
	const AimPath Path = AimPathAt(ShownGun, Ads);
	const double Share = Path.Share * Handling.Level();
	Vec3 Carry = HipHold(ShownGun) * (1.0 - Share) + SightedHold(ShownGun) * Share;
	const double Hand = Swap.Side(), HipSide = HipHold(ShownGun).y * Hand;
	Carry.y *= Hand;
	GunSide = Carry.y;
	const WeaponSpec& Shown = GetWeapon(ShownGun);
	const FVector SightLine = Eye + Canted.RotateVector(FVector(0.0, Carry.y, Carry.z + Shown.SightHeightCm)); // the eye itself when aimed
	const LowCover& Top = Outreach.Top();
	const bool bCarried = IsPlayerControlled() && !Top.Near() && Corner.Holding() <= 0.0; // by the body alone, not at an edge or over low cover
	double UnderEye = 0.0;
	if (IsPlayerControlled())
	{
		const auto Natural = [&](double S) { Vec3 At = HipHold(ShownGun) * (1.0 - S) + SightedHold(ShownGun) * S; At.y *= Hand; return Frame.InverseTransformVectorNoScale(Canted.RotateVector(Peak::ToUnreal(At))); };
		ReadyInput Near;
		Near.Edge = Corner.Closest();
		Near.EyeY = Frame.InverseTransformPosition(Eye).Y;
		Near.HipY = Near.EyeY + Natural(0.0).Y;
		Near.ReachCm = Carry.x + Shown.MuzzleForwardCm + 4.0;
		FHitResult Ahead;
		const FVector From = Eye + FVector(0.0, 0.0, Natural(Share).Z);
		const double Sees = Near.ReachCm + CornerCarry::SeesCm;
		Near.EyeFreeCm = GetWorld()->LineTraceSingleByChannel(Ahead, From, From + Canted.GetForwardVector() * Sees, ECC_Visibility) ? static_cast<double>(Ahead.Distance) : 1e6;
		const FVector Above = Eye + FVector(0.0, 0.0, LowReady::Over);
		Near.OverFreeCm = Near.EyeFreeCm < Near.ReachCm && GetWorld()->LineTraceSingleByChannel(Ahead, Above, Above + Canted.GetForwardVector() * Near.ReachCm, ECC_Visibility) ? static_cast<double>(Ahead.Distance) : 1e6;
		Near.OverTop = Top.Near() || Outreach.OverTop();
		Near.AtEdge = Corner.Holding() > 0.0;
		Near.LeanDeg = Lean.AngleDeg;
		Near.SpeedCmS = GetVelocity().Size2D();
		Near.Aiming = Intent.bAim;
		Near.Firing = Intent.bTrigger;
		Near.Able = bCarried && !bBusy && Condition.Conscious;
		Near.Down = Handling.Fits() && Handling.UpDeg() < -30.0;
		Ready.Update(Near, DeltaSeconds);
		UnderEye = Ready.UnderEye() * (Share * Natural(1.0).Y - Natural(Share).Y);
	}
	Pose.HandsAside = UnderEye + Corner.GunSlide(Frame.InverseTransformPosition(SightLine).Y + UnderEye) + Outreach.PastCm() * Corner.Holding();
	GunAside = Frame.GetUnitAxis(EAxis::Y) * Pose.HandsAside;
	GunAside += Frame.TransformVectorNoScale(Peak::ToUnreal(Outreach.Raised(Pose.Lean.Posture)));
	GunAside += Frame.TransformVectorNoScale(Peak::ToUnreal(Top.Lifted(Peak::ToCore(Frame.InverseTransformPosition(Eye + GunAside + Canted.RotateVector(Peak::ToUnreal(Carry)))), ShownGun)));
	// The hand turns about the grip, and the line of the barrel is followed back from there to beside the eye.
	GunLine = Eye + GunAside + Canted.RotateVector(Peak::ToUnreal(Carry)) - Aim.GetForwardVector() * Carry.x;

	// How far it is to a wall along the barrel. At an edge the gun only goes straight back, everywhere else it is lowered, or raised by those who are not the player.
	Vec3 Outside = IsPlayerControlled() ? Vec3{} : ShoulderedHold(ShownGun, Share); // the player holds a gun closer, for their own eyes only
	Outside.y *= Hand;
	Outside += !IsPlayerControlled() && Person && IsMan(Wears, PersonLook) ? StockSettled(ShownGun, Share, Pose.Lean.Posture.Crouch, Pose.Lean.AngleDeg, Hand) : Vec3{};
	const double Reach = Carry.x + Outside.x + Shown.MuzzleForwardCm + 4.0;
	FHitResult Wall;
	const bool bWall = GetWorld()->LineTraceSingleByChannel(Wall, GunLine, GunLine + Aim.GetForwardVector() * (Reach + CornerCarry::SeesCm), ECC_Visibility);
	double Free = 1e6, Closing = 0.0;
	if (bWall)
	{
		const Vec3 Along = Peak::ToCore(Aim.GetForwardVector()), Normal = Peak::ToCore(Wall.ImpactNormal);
		const double AtEye = HipSide * (1.0 - Path.Share), AtHip = Handling.Level() < 1.0 ? HipSide : Carry.y;
		Free = CornerCarry::Narrowest(Wall.Distance, AtEye - Carry.y, AtHip - Carry.y, Peak::ToCore(Canted.GetRightVector()), Along, Normal);
		Closing = CornerCarry::Closing(Peak::ToCore(GetVelocity()), Along, Normal);
	}
	// Carried it goes by the line of sight alone: what is beside that is in front of the gun and not in its way, see NearDrawing.
	const double Given = bCarried ? Ready.RoomCm() : Free;
	CornerWay.Update(Top.Near() ? Top.Settled() : Corner.Settled(), Top.Near() || Corner.Near(), Top.Near() ? Top.RoomFor(1e6) : Corner.RoomFor(1e6), Reach, Given, Closing, Shown.MuzzleForwardCm, DeltaSeconds);
	const bool bStill = bCarried && GetVelocity().Size2D() < 60.0;
	const double Elsewhere = FMath::Max(Corner.Holding(), Top.Share());
	Tip.Update(IsPlayerControlled() && FMath::Abs(Handling.UpDeg()) > 8.0 ? Handling.UpDeg() : 0.0, Pose.AimPitchDeg, Elsewhere, DeltaSeconds);

	const FRotator View = ViewTilted();
	GunInput Now;
	Now.Wanted = Held;
	Now.Armed = IsArmed();
	Now.Shots = Shots;
	Now.Ammo = Guns[static_cast<int32>(ShownGun)].Ammo();
	Now.Reloading = Guns[static_cast<int32>(ShownGun)].Reloading();
	Now.Chambering = Guns[static_cast<int32>(ShownGun)].Chambering();
	Now.ReloadShare = Guns[static_cast<int32>(ShownGun)].ReloadShare();
	Now.Trigger = bTrigger;
	Now.Lowered = Vitals.Treating();
	Now.AimAlpha = Ads;
	Now.Handling = Condition.Handling;
	Now.Crouch = bIsCrouched ? 1.0 : 0.0;
	Now.KickScale = KickHeld() * PeakBody::GunKick;
	Now.FreeCm = CornerWay.RoomCm;
	Now.AtEdge = CornerWay.AtEdge;
	Now.Calm = bStill && !Intent.bRound;
	Now.Low = IsPlayerControlled() && Ready.MuzzleDown();
	Now.OpenSide = Corner.Seen().Side;
	Now.UnderEye = Ready.UnderEye();
	Now.Carried = bCarried;
	Now.Haste = IsPlayerControlled() ? Ready.Haste() : 1.0;
	Now.WaitsDeg = IsPlayerControlled() ? Ready.WaitsDeg(Intent.bAim) : 0.0;
	Now.YawDeg = View.Yaw;
	Now.PitchDeg = View.Pitch;
	Now.RollDeg = View.Roll;
	Now.Side = Hand;
	Now.Velocity = Peak::ToCore(View.UnrotateVector(GetVelocity()));
	const GunPose& Held3D = Handling.Update(Now, DeltaSeconds);
	Motion.Nudge({Held3D.Nudge.x, Held3D.Nudge.y * Hand, Held3D.Nudge.z}, Held3D.NudgeRoll * Hand);
	if (Handling.Shown() != ShownGun || Handling.InHand() != bGunOut)
	{
		ShownGun = Handling.Shown();
		bGunOut = Handling.InHand();
		BuildWeaponMesh();
	}

	if (!bHolds && IsArmed())
	{
		DropGun(DeltaSeconds);
	}
	else
	{
		bGunDropped = false;
		FTransform InView = PeakBody::ToTransform(CarriedOver(Held3D.Gun, ShownGun, Swap.Change(), IsPlayerControlled() ? FMath::Max(Corner.Holding(), Ads) : Corner.Holding()));
		FVector Offset = InView.GetLocation() + Peak::ToUnreal(Outside * HeldOut(ShownGun, Held3D)) - FVector(CornerWay.BackCm, 0.0, 0.0);
		FRotator Carried(CornerWay.DipDeg + Tip.UpDeg(), 0.0, MuzzleTip::HangDeg(Lean.AngleDeg, Handling.UpDeg()));
		if (IsPlayerControlled())
		{
			// Steps, landing and the run. At the eye this is zero, and a gun that lies on a corner does not swing.
			const double Loose = 1.0 - Elsewhere;
			Offset += Peak::ToUnreal(Vec3{Motion.GunShift.x, Motion.GunShift.y * Hand, Motion.GunShift.z}) * Loose;
			Carried += FRotator(Motion.GunPitchDeg, Motion.GunYawDeg * Hand, Motion.GunRollDeg * Hand) * Loose;
		}
		else if (Condition.Conscious)
		{
			// With the other hand on a wound the gun sinks until it is needed.
			const double Rests = Pose.Bones.Off[0] * (1.0 - Ads);
			Offset += FVector(-3.0, 2.0 * Hand, -8.0) * Rests;
			Carried += FRotator(-26.0, -12.0 * Hand, 0.0) * Rests;
		}
		// An aimed gun cants about the line of sight as the body leans, which never moves what the sights cover.
		const FQuat Hold = Canted * FRotator(0.0, 0.0, GunWeight.TrailDeg * FMath::Max(Ads, Elsewhere)).Quaternion();
		Offset = Peak::ToUnreal(Carry) + Turned.RotateVector(Offset - Peak::ToUnreal(Carry));
		const FVector Plumb = Frame.GetUnitAxis(EAxis::Y) * (Handling.LoweredCm() * (Canted.GetUpVector() | Frame.GetUnitAxis(EAxis::Y)));
		WeaponRoot->SetWorldLocationAndRotation(Eye + GunAside + Plumb + Hold.RotateVector(Offset), Hold * Turned * Carried.Quaternion() * InView.GetRotation());
		if (IsPlayerControlled())
		{
			const FTransform Seen = WeaponRoot->GetComponentTransform().GetRelativeTransform(FTransform(Canted, Eye));
			const ShapeFrame InSight{Peak::ToCore(Seen.GetLocation()), Peak::ToCore(Seen.GetUnitAxis(EAxis::X)), Peak::ToCore(Seen.GetUnitAxis(EAxis::Y)), Peak::ToCore(Seen.GetUnitAxis(EAxis::Z))};
			const double Under = Passes.Update(ShownGun, InSight, Corner.Holding(), Corner.Settled() || Top.Near(), Swap.Changing(), DeltaSeconds);
			WeaponRoot->AddWorldOffset(Frame.GetUnitAxis(EAxis::Z) * -Under); // straight down, or a lean would take it into the wall
		}
		if (Across.Share() > 0.0 || (!IsPlayerControlled() && Condition.Conscious))
		{
			const FTransform Raised = WeaponRoot->GetComponentTransform().GetRelativeTransform(Frame);
			const ShapeFrame Shouldered{Peak::ToCore(Raised.GetLocation()), Peak::ToCore(Raised.GetUnitAxis(EAxis::X)), Peak::ToCore(Raised.GetUnitAxis(EAxis::Y)), Peak::ToCore(Raised.GetUnitAxis(EAxis::Z))};
			ShapeFrame Carrying = Swap.LeftHanded() ? Mirrored(Across.Place(Mirrored(Shouldered), Mirrored(Pose.Bones.Chest), ShownGun)) : Across.Place(Shouldered, Pose.Bones.Chest, ShownGun);
			if (bMoves)
			{
				// Down it goes to where it is in the movement, and always so that his arms reach it.
				Carrying = Moves.CarriedFrom(Shouldered, Across.Share());
				GunHold Reaches = HoldNow();
				Reaches.Gun = Carrying;
				Carrying = GunInReach(Pose.Bones, Reaches, Swap.LeftHanded());
			}
			if (!IsPlayerControlled() && Condition.Conscious)
			{
				// The stock lies on his vest and never goes into him.
				GunHold Rests = HoldNow();
				Rests.Gun = Carrying;
				Carrying = Rested.Place(Pose, Rests, Swap.Change(), Ads, DeltaSeconds);
				HeadAside = Rests.Nod;
				ElbowOut = Rests.ElbowOut;
			}
			WeaponRoot->SetWorldTransform(PeakBody::ToTransform(Carrying) * Frame);
		}
		Cramped = Condition.Conscious ? 0.0 : FMath::Min(Cramped + DeltaSeconds / 0.2, 1.0);
		if (Cramped > 0.0)
		{
			// Whoever falls dying does not aim any more: the gun goes where the hand goes.
			const ShapeFrame Fist = Swap.LeftHanded() ? Mirrored(GunInHand(Mirrored(Pose).Bones, ShownGun, -Reaction.YawDeg(), Reaction.PitchDeg()))
				: GunInHand(Pose.Bones, ShownGun, Reaction.YawDeg(), Reaction.PitchDeg());
			const FQuat FistTurn = Frame.GetRotation() * FMatrix(Peak::ToUnreal(Fist.X), Peak::ToUnreal(Fist.Y), Peak::ToUnreal(Fist.Z), FVector::ZeroVector).ToQuat();
			const FVector FistAt = Frame.TransformPosition(Peak::ToUnreal(Fist.Origin));
			WeaponRoot->SetWorldLocationAndRotation(FMath::Lerp(WeaponRoot->GetComponentLocation(), FistAt, Cramped), FQuat::Slerp(WeaponRoot->GetComponentQuat(), FistTurn, Cramped));
		}
		DrawNear(Eye, Condition.Conscious ? Elsewhere : 1.0, DeltaSeconds);
	}
	ShowHandling();
	FlyCases(DeltaSeconds);
	for (int32 Shot = 0; Shot < Shots; ++Shot)
	{
		Fire(Condition);
	}
	if (IsPlayerControlled())
	{
		SmokeBarrel(DeltaSeconds, Shots);
	}
}

void APeakCharacter::DrawNear(const FVector& Eye, double Elsewhere, double DeltaSeconds)
{
	GunHeld = WeaponRoot->GetComponentTransform().GetRelativeTransform(BodyFrame());
	GunHeld.SetScale3D(FVector::OneVector);
	SeenFrom = BodyFrame().InverseTransformPosition(Eye);
	WeaponRoot->SetWorldScale3D(FVector::OneVector);
	if (!IsPlayerControlled())
	{
		return;
	}
	const FTransform Gun = WeaponRoot->GetComponentTransform();
	const ShapeFrame InWorld{Peak::ToCore(Gun.GetLocation()), Peak::ToCore(Gun.GetUnitAxis(EAxis::X)), Peak::ToCore(Gun.GetUnitAxis(EAxis::Y)), Peak::ToCore(Gun.GetUnitAxis(EAxis::Z))};
	std::vector<Vec3> Arms;
	Arms.reserve(Sleeves.size());
	for (const Vec3& At : Sleeves)
	{
		Arms.push_back(Peak::ToCore(BodyFrame().TransformPosition(Peak::ToUnreal(At))));
	}
	Nearer.Update(Peak::ToCore(Eye), InWorld, GetWeapon(ShownGun).MuzzleForwardCm, Elsewhere, Corner.ComesBack(), DeltaSeconds, [this](const Vec3& From, const Vec3& Way, double Length)
	{
		FHitResult Wall;
		const FVector Start = Peak::ToUnreal(From);
		return GetWorld()->LineTraceSingleByChannel(Wall, Start, Start + Peak::ToUnreal(Way) * Length, ECC_Visibility) ? static_cast<double>(Wall.Distance) : Length;
	}, Arms);
	WeaponRoot->SetWorldTransform(FTransform(Gun.GetRotation(), Peak::ToUnreal(Nearer.Place(Peak::ToCore(Eye), InWorld.Origin)), FVector(Nearer.Share())));
}

void APeakCharacter::ShowHandling()
{
	const GunPose& Now = Handling.Pose();
	for (int32 Index = 0; Index < GunParts.Num(); ++Index)
	{
		GunParts[Index]->SetRelativeTransform(PeakBody::ToTransform(Now.Parts[Index]));
		GunParts[Index]->SetVisibility(bGunOut && Now.Seen[Index] && GunHasPart(ShownGun, static_cast<GunPart>(Index)));
	}
	if (GunParts.Num() == 0 && WeaponShape)
	{
		WeaponShape->SetVisibility(bGunOut && IsArmed());
	}
	for (const TObjectPtr<UStaticMeshComponent>& Piece : SightPieces)
	{
		Piece->SetVisibility(bGunOut && IsArmed());
	}
	const FTransform Gun = WeaponRoot->GetComponentTransform();
	const APeakGameMode* Game = APeakGameMode::Get(this);
	const bool bPump = ShownGun == WeaponId::M870;
	for (const GunSound Sound : Now.Sounds)
	{
		// The pump after a shot is part of the shot's own sound.
		if (!Game || !Game->Sound() || Sound == GunSound::Draw || (bPump && Sound != GunSound::ShellIn && !Guns[static_cast<int32>(ShownGun)].Reloading()))
		{
			continue;
		}
		const GunStage Stage = Sound == GunSound::MagazineOut ? GunStage::MagOut : Sound == GunSound::MagazineIn ? GunStage::MagIn : Sound == GunSound::ShellIn ? GunStage::ShellIn
			: Sound == GunSound::BoltBack ? (bPump ? GunStage::PumpBack : GunStage::BoltBack) : (bPump ? GunStage::PumpForward : GunStage::BoltHome);
		Game->Sound()->Handle(ShownGun, Stage, Gun.GetLocation());
	}

	const int32 MostCases = IsPlayerControlled() ? 40 : 12; // one's own stay where one stood and fought
	for (const FlyingCase& Out : Now.Cases)
	{
		const FPeakShape* Shape = PeakShapes::Cartridge(Out.From, true, GunFinish != nullptr);
		if (!Shape || BodyModels.Num() == 0)
		{
			continue;
		}
		if (CaseModels.Num() <= NextCase)
		{
			UStaticMeshComponent* Model = AddModel(GetCapsuleComponent(), nullptr);
			Model->SetUsingAbsoluteLocation(true);
			Model->SetUsingAbsoluteRotation(true);
			Model->SetCastShadow(false);
			CaseModels.Add(Model);
			Cases.AddDefaulted();
		}
		UStaticMeshComponent* Model = CaseModels[NextCase];
		if (GunFinish)
		{
			Model->SetStaticMesh(Shape->Model);
			Model->SetMaterial(0, GunFinish);
		}
		else
		{
			Dress(Model, *Shape, WeaponFinishes);
		}
		FCase& Case = Cases[NextCase];
		Case = FCase();
		// It falls in its true size. So it leaves from where the hands have the gun, unless that is in the wall.
		FHitResult Wall;
		const FTransform Frame = BodyFrame();
		Case.At = (GunHeld * Frame).TransformPosition(Peak::ToUnreal(Out.At));
		if (Nearer.Share() < 1.0 && GetWorld()->LineTraceSingleByChannel(Wall, Frame.TransformPosition(SeenFrom), Case.At, ECC_Visibility))
		{
			Case.At = Gun.TransformPosition(Peak::ToUnreal(Out.At));
		}
		Case.Velocity = Gun.TransformVectorNoScale(Peak::ToUnreal(Out.Velocity)) + GetVelocity();
		Case.Spin = FRotator(Out.SpinDeg.x, Out.SpinDeg.y, Out.SpinDeg.z);
		Case.From = Out.From;
		Case.bFlying = true;
		Model->SetWorldLocationAndRotation(Case.At, Gun.GetRotation());
		NextCase = (NextCase + 1) % MostCases;
		if (IsPlayerControlled() && Game && Game->Effects())
		{
			Game->Effects()->GunSmoke(Case.At, Case.Velocity * 0.25, 0.5); // out of the open breech, close to the eye
		}
	}
}

void APeakCharacter::FlyCases(double DeltaSeconds)
{
	for (int32 Index = 0; Index < Cases.Num(); ++Index)
	{
		FCase& Case = Cases[Index];
		if (!Case.bFlying)
		{
			continue;
		}
		Case.Velocity.Z -= 981.0 * DeltaSeconds;
		FVector Next = Case.At + Case.Velocity * DeltaSeconds;
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Case.At, Next, ECC_Visibility))
		{
			Next = Hit.ImpactPoint + Hit.ImpactNormal * 0.6;
			const APeakGameMode* Game = APeakGameMode::Get(this);
			if (!Case.bHeard && Hit.ImpactNormal.Z > 0.5 && Game && Game->Sound())
			{
				Game->Sound()->CaseDrop(Case.From, Next);
				Case.bHeard = true;
			}
			const FVector Bounced = Case.Velocity.MirrorByVector(Hit.ImpactNormal);
			Case.Velocity = Bounced * 0.35;
			Case.Spin *= 0.5;
			Case.bFlying = Hit.ImpactNormal.Z < 0.5 || Case.Velocity.Size() > 45.0;
		}
		Case.At = Next;
		Case.bFlying = Case.bFlying && Case.At.Z > -500.0;
		FRotator Turn = CaseModels[Index]->GetComponentRotation();
		Turn = Case.bFlying ? (Turn.Quaternion() * (Case.Spin * DeltaSeconds).Quaternion()).Rotator() : FRotator(0.0, Turn.Yaw, Turn.Roll);
		CaseModels[Index]->SetWorldLocationAndRotation(Case.At, Turn);
	}
}

void APeakCharacter::DropGun(double DeltaSeconds)
{
	constexpr double HalfThickness = 3.0;
	if (!bGunDropped)
	{
		bGunDropped = true;
		bGunLies = false;
		GunFell = GunHeld * BodyFrame();
		GunFallSpeed = GetVelocity() * 0.7;
	}
	if (!bGunLies)
	{
		GunFallSpeed.Z -= 981.0 * DeltaSeconds;
		const FVector From = GunFell.GetLocation();
		FVector To = From + GunFallSpeed * DeltaSeconds;
		FHitResult Hit;
		if (GetWorld()->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(HalfThickness)) && !Hit.bStartPenetrating)
		{
			To = Hit.Location;
			if (Hit.ImpactNormal.Z > 0.5)
			{
				bGunLies = true;
				const APeakGameMode* Game = APeakGameMode::Get(this);
				if (Game && Game->Sound())
				{
					Game->Sound()->GunDrop(Held, To);
				}
			}
			else
			{
				GunFallSpeed = FVector(0.0, 0.0, FMath::Min(GunFallSpeed.Z, 0.0));
			}
		}
		GunFell.SetLocation(To);
		bGunLies = bGunLies || To.Z < -500.0;
	}
	// The muzzle goes down first, because the hand at the front lets go first. Then it lies on its side.
	const FRotator Flat(bGunLies ? 0.0 : -50.0, GunFell.GetUnitAxis(EAxis::X).Rotation().Yaw, 90.0);
	GunFell.SetRotation(FQuat::Slerp(GunFell.GetRotation(), Flat.Quaternion(), 1.0 - FMath::Exp((bGunLies ? -14.0 : -6.0) * DeltaSeconds)));
	WeaponRoot->SetWorldTransform(GunFell);
}

FVector APeakCharacter::BoreDirection() const
{
	const WeaponSpec& Spec = Weapon().Spec();
	// In a burst the barrel is still up from the shot before. The bullet goes where the player sees the sights, not where they will settle.
	const GunPose& Held3D = Handling.Pose();
	const FRotator Astray = IsPlayerControlled() ? FRotator(Held3D.AimOffPitch, Held3D.AimOffYaw * Swap.Side(), 0.0) : FRotator::ZeroRotator;
	const FQuat View = ViewTilted().Quaternion() * GunOffset() * HandTurn() * Astray.Quaternion();

	// The bore points at the zero distance on the sight line, raised for drop along the gun's own up axis.
	// Leaning cants the gun while gravity stays put, so a canted shot lands low and to the side, as it does in reality.
	const FVector Zero = ViewPoint() + GunAside + View.GetForwardVector() * Spec.ZeroRangeM * 100.0;
	const double Rise = ZeroAngleRad(Spec.Round, 0.0, Spec.ZeroRangeM);
	if (!Vitals.Conscious() || (IsPlayerControlled() && (Handling.Raised() || BlindShare() > 0.15)))
	{
		return MuzzleDirection(); // nobody aims, a wall is too close to, or the gun is held round a corner, where the line on the screen goes on from the barrel: it goes where that points
	}
	return FQuat(View.GetRightVector(), -Rise).RotateVector((Zero - MuzzleLocation()).GetSafeNormal());
}

double APeakCharacter::ClimbHeld() const
{
	const bool bStock = Held != WeaponId::Glock17;
	return FMath::Lerp(Corner.ClimbScale(bStock), PeekTuning::ClimbHeldOut(bStock), Outreach.Top().Share());
}

double APeakCharacter::KickHeld() const
{
	const bool bStock = Held != WeaponId::Glock17;
	return FMath::Lerp(Corner.KickScale(bStock), PeekTuning::KickHeldOut(bStock), Outreach.Top().Share());
}

void APeakCharacter::Fire(const Function& Condition)
{
	const WeaponSpec& Spec = Weapon().Spec();
	const Cartridge& Round = Spec.Round;
	const FVector Eye = ViewPoint();
	FVector Muzzle = MuzzleLocation(), Bore = BoreDirection();

	FHitResult Wall;
	const auto Blocked = [this, &Wall](const FVector& From, const FVector& To) { return GetWorld()->LineTraceSingleByChannel(Wall, From, To, ECC_Visibility); };
	// The arms reach round a corner, the straight line from the eye does not.
	if (Blocked(Eye, Muzzle) && (GunAside.IsNearlyZero() || Blocked(Eye, GunLine) || Blocked(GunLine, Muzzle)))
	{
		Bore = (Muzzle - Eye).GetSafeNormal(); // the muzzle is inside something, so that is what gets hit
		Muzzle = Eye;
	}
	const double Spread = (Spec.DispersionMoa / 60.0 * 0.5 * (1.0 + 0.8 * (1.0 - Ads)) + PeekTuning::BlindSpreadDeg * BlindShare()) * UE_DOUBLE_PI / 180.0;
	if (APeakGameMode* Game = APeakGameMode::Get(this))
	{
		if (Game->Sound())
		{
			Game->Sound()->Shot(Held, Muzzle);
		}
		if (Game->Effects())
		{
			Game->Effects()->MuzzleFlash(MuzzleLocation(), Bore, EnergyJ(Round, Round.MuzzleVelocity) * Round.Projectiles, IsPlayerControlled(), Nearer.Share());
		}
		for (int32 Index = 0; Index < Round.Projectiles; ++Index)
		{
			Game->Ballistics()->Launch(this, Held, Muzzle, FMath::VRandCone(Bore, static_cast<float>(Spread)), Round.MuzzleVelocity * FMath::FRandRange(0.99, 1.01));
		}
	}

	// Recoil lifts the gun along its own up axis, so a lean turns the climb into a diagonal.
	const double Control = FMath::Pow(FMath::Max(Condition.Handling, 0.15), 0.7) * (bIsCrouched ? 1.18 : 1.0) * FMath::Lerp(0.85, 1.0, Ads);
	const double Up = Spec.MuzzleRiseDeg() * ClimbHeld() / Control;
	Recoil.Shot(Held, Up, Lean.AngleDeg, IsPlayerControlled(), [] { return static_cast<double>(FMath::FRand()); });
	Stride.Kick(Up);
	MakeNoise(1.0f, this, Muzzle);
}

GunHold APeakCharacter::HoldNow() const
{
	const FTransform Gun = bGunDropped ? WeaponRoot->GetComponentTransform().GetRelativeTransform(BodyFrame()) : GunHeld;
	GunHold Grip;
	Grip.Gun = {Peak::ToCore(Gun.GetLocation()), Peak::ToCore(Gun.GetUnitAxis(EAxis::X)), Peak::ToCore(Gun.GetUnitAxis(EAxis::Y)), Peak::ToCore(Gun.GetUnitAxis(EAxis::Z))};
	Grip.Id = ShownGun;
	Grip.Firmness = Grasp;
	Grip.Off[0] = Pose.Bones.Off[0];
	Grip.Off[1] = Pose.Bones.Off[1];
	const GunPose& Gunwork = Handling.Pose();
	Grip.Left = &Gunwork.Left;
	Grip.Carried = Across.Share();
	Grip.Rests = Across.Rests();
	Grip.Shouldered = IsPlayerControlled() ? 0.0 : 1.0;
	Grip.Man = Person && IsMan(Wears, PersonLook);
	Grip.Soldier = Person && IsSoldier(Wears, PersonLook);
	Grip.Arms = IsPlayerControlled() ? &Gunwork.Arms : nullptr;
	Grip.Nod = HeadAside;
	Grip.ElbowOut = ElbowOut;
	return Grip;
}

void APeakCharacter::UpdateBodyMeshes()
{
	const FTransform Frame = BodyFrame();
	if (BodyModels.Num() > 0)
	{
		const GunHold Grip = HoldNow();
		const GunPose& Gunwork = Handling.Pose();
		const HeldBody Both = HoldEitherWay(Pose, Grip, Swap.Change());
		if (IsPlayerControlled())
		{
			Sleeves = ArmsOf(Pose.Bones);
		}
		bool bTurned[2] = {false, false};
		for (int32 Side = 0; Side < 2; ++Side)
		{
			// A hand that does the other one's work shows the other one's mesh in a mirror.
			bTurned[Side] = HandSwap::HandShare(Side, Swap.Change()) >= 0.5;
			const bool bFront = (Side == 0) != bTurned[Side];
			const bool bWorks = bFront && Grasp > 0.5 && Gunwork.Grip != LeftGrip::Hold;
			const bool bMagazine = bWorks && Gunwork.Grip == LeftGrip::Magazine;
			const HandShape Wanted = bWorks ? HandShape::Relaxed : HandShapeOf(Grip, bFront);
			const int32 Drawn = (bMagazine ? 100 + static_cast<int32>(ShownGun) : static_cast<int32>(Wanted)) + (bTurned[Side] ? 1000 : 0);
			if (Drawn != Hands[Side])
			{
				const int32 Made = static_cast<int32>(BodyPiece::LeftHand) + (bFront ? 0 : 1);
				const int32 Piece = static_cast<int32>(BodyPiece::LeftHand) + Side;
				if (const FPeakShape* Shape = bMagazine ? PeakShapes::MagazineHand(ShownGun, Wears) : PeakShapes::Body(static_cast<BodyPiece>(Made), Wears, Wanted, LookIndex))
				{
					Dress(BodyModels[Piece], *Shape, BodyFinishes);
				}
				Hands[Side] = Drawn;
			}
		}
		const BodyPlacements& Places = Both.Places;
		for (int32 Index = 0; Index < BodyModels.Num(); ++Index)
		{
			if (!BodyModels[Index]->GetAttachParent())
			{
				continue; // the real person is drawn instead, see UPeakPerson::Wear
			}
			const BodyPlacement& Place = Places.Pieces[Index];
			const int32 HandSide = Index - static_cast<int32>(BodyPiece::LeftHand);
			const bool bMirrors = (HandSide == 0 || HandSide == 1) && bTurned[HandSide];
			const FQuat Turn = FMatrix(Peak::ToUnreal(Place.At.X), Peak::ToUnreal(Place.At.Y), Peak::ToUnreal(Place.At.Z), FVector::ZeroVector).ToQuat();
			BodyModels[Index]->SetWorldTransform(FTransform(Frame.GetRotation() * Turn, Frame.TransformPosition(Peak::ToUnreal(Place.At.Origin)), FVector(1.0, bMirrors ? -1.0 : 1.0, Place.Length)));
			if (Index >= static_cast<int32>(BodyPiece::LeftUpperArm) && Index <= static_cast<int32>(BodyPiece::RightHand) && Nearer.Share() < 1.0)
			{
				const FVector From = Frame.TransformPosition(SeenFrom);
				BodyModels[Index]->SetWorldLocation(FMath::Lerp(From, BodyModels[Index]->GetComponentLocation(), Nearer.Share()));
				BodyModels[Index]->SetWorldScale3D(BodyModels[Index]->GetComponentScale() * Nearer.Share());
			}
		}
		if (Person)
		{
			Person->Follow(Frame, Both, Gunwork.Grip, GetWorld()->GetDeltaSeconds(), IsArmed() || Team != 0, SeenFrom, Nearer.Share());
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
	if (!Track.Hit || !CanBeDamaged() || PeakBody::IsUnhurt(*this))
	{
		return;
	}
	LastAttacker = Shooter;
	Vitals.ApplyGunshot(Track);
	{
		int32 Where = 0;
		double All = 0.0;
		for (int32 Index = 0; Index < static_cast<int32>(Zone::Count); ++Index)
		{
			All += Track.ZoneDamage[Index];
			Where = Track.ZoneDamage[Index] > Track.ZoneDamage[Where] ? Index : Where;
		}
		Stride.Hit(static_cast<Zone>(Where), Peak::ToCore(BodyFrame().InverseTransformVectorNoScale(WorldDirection)), FMath::Clamp(0.3 + All / 40.0, 0.3, 1.3), CutBy(Track));
	}
	const auto Roll = [] { return static_cast<double>(FMath::FRand()); };
	if (!Vitals.Alive())
	{
		Reaction.Stop();
	}
	else if (Vitals.Dying())
	{
		Reaction.Die(Roll);
		const APeakGameMode* Game = APeakGameMode::Get(this);
		if (Game && Game->Sound() && !IsPlayerControlled())
		{
			Game->Sound()->Speak(Bark::Dying, HeadLocation(), 0.8f, GetUniqueID());
		}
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
		const FVector Entry = Frame.TransformPosition(Peak::ToUnreal(Track.EntryPoint)), Exit = Frame.TransformPosition(Peak::ToUnreal(Track.ExitPoint));
		Game->Effects()->FleshHit(Entry, Track.ExitSpeed > 0.0 ? &Exit : nullptr, WorldDirection);
	}
	// The head jerks too, a little.
	Recoil.Jerk(FMath::FRandRange(-4.0, 4.0), FMath::FRandRange(-1.5, 4.0));
}

FVector APeakCharacter::SideWithRoom(const FVector& From) const
{
	constexpr double Room = 70.0;
	const FTransform Frame = BodyFrame();
	const FVector Trunk = Frame.TransformPosition(Peak::ToUnreal(Pose.TrunkPoint({0.0, 0.0, 145.0}))) - Frame.TransformPosition(Peak::ToUnreal(Pose.TrunkPoint({0.0, 0.0, 98.0})));
	FVector Aside = FVector(-Trunk.Y, Trunk.X, 0.0).GetSafeNormal(1.0e-4, FVector::RightVector);
	// Towards whoever plays, if there is room: behind the body nobody would see it.
	const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	const APawn* Watcher = Viewer ? Viewer->GetPawn() : nullptr;
	if (Watcher && Watcher != this ? FVector::DotProduct(Watcher->GetActorLocation() - From, Aside) < 0.0 : FMath::RandBool())
	{
		Aside = -Aside;
	}
	FHitResult Hit;
	return GetWorld()->LineTraceSingleByChannel(Hit, From, From + Aside * Room, ECC_Visibility) ? -Aside : Aside;
}

bool APeakCharacter::FillPool(double DeltaSeconds, const FVector& From)
{
	constexpr double Every = 0.12, LeastMl = 3.0;
	const double Before = Pool.Volume();
	if (!Pool.Step(DeltaSeconds, Peak::ToCore(From), !Vitals.Conscious() || Vitals.Dying(), Vitals.Alive() && !Vitals.Dying(), UnsteadyBlood))
	{
		return false;
	}
	UnsteadyBlood = 0.0;
	if (Pool.Starts())
	{
		PoolMark = INDEX_NONE;
		PoolWait = 0.0;
		PoolSide = SideWithRoom(From);
	}
	PoolWait -= DeltaSeconds;
	const APeakGameMode* Game = APeakGameMode::Get(this);
	if (PoolWait > 0.0 || Pool.Volume() - Before < 1.0e-4 || Pool.Volume() < LeastMl || !Game || !Game->Effects())
	{
		return true;
	}
	PoolWait = Every;
	PoolMark = Game->Effects()->SpreadPool(PoolMark, From, PoolSide, Pool.Volume());
	return true;
}

void APeakCharacter::Bleed(double DeltaSeconds)
{
	constexpr double DropMl = 2.0;
	if (Vitals.Wounds().empty())
	{
		return;
	}
	UnsteadyBlood += Vitals.ExternalBleedingMlPerSec() * DeltaSeconds;
	const Wound* Worst = nullptr;
	for (const Wound& W : Vitals.Wounds())
	{
		if (!Worst || W.External > Worst->External)
		{
			Worst = &W;
		}
	}
	const bool bDown = !Vitals.Conscious() || Vitals.Dying(); // a man shot through the chest bleeds like a dead one long before he is
	if (!Worst || (!bDown && UnsteadyBlood < DropMl))
	{
		return;
	}
	FVector From = ChestLocation();
	for (const BodyCapsule<Zone>& Part : BodyZones(Pose))
	{
		if (Part.Id == Worst->Where)
		{
			From = BodyFrame().TransformPosition(Peak::ToUnreal((Part.A + Part.B) * 0.5));
			break;
		}
	}
	if (FillPool(DeltaSeconds, From) || UnsteadyBlood < DropMl)
	{
		return;
	}
	if (const APeakGameMode* Game = APeakGameMode::Get(this))
	{
		Game->Effects()->DripBlood(From, UnsteadyBlood);
	}
	UnsteadyBlood = 0.0;
}

void APeakCharacter::SmokeBarrel(double DeltaSeconds, int32 Shots)
{
	constexpr double Every = 0.07;
	if (Shots > 0)
	{
		// The more has been fired in a row, the longer it goes on.
		BarrelSmoke = FMath::Min(BarrelSmoke + Shots * (ShownGun == WeaponId::M870 ? 0.7 : ShownGun == WeaponId::Glock17 ? 0.3 : 0.16), 2.2);
		SmokeWait = 0.12;
		return;
	}
	if (BarrelSmoke <= 0.0)
	{
		return;
	}
	BarrelSmoke -= DeltaSeconds;
	SmokeWait -= DeltaSeconds;
	const APeakGameMode* Game = APeakGameMode::Get(this);
	if (SmokeWait > 0.0 || !bGunOut || !Game || !Game->Effects())
	{
		return;
	}
	SmokeWait = Every;
	Game->Effects()->GunSmoke(MuzzleLocation(), FVector(FMath::FRandRange(-3.0, 3.0), FMath::FRandRange(-3.0, 3.0), FMath::FRandRange(16.0, 26.0)) + GetVelocity() * 0.4, (0.35 + 0.35 * FMath::Min(BarrelSmoke, 1.0)) * Nearer.Share());
}

void APeakCharacter::Landed(const FHitResult& Hit)
{
	const double FallCmS = FMath::Abs(GetCharacterMovement()->Velocity.Z);
	if (!PeakBody::IsUnhurt(*this))
	{
		Vitals.ApplyFall(FallCmS / 100.0);
	}
	Motion.Land(IsPlayerControlled() ? Motion.FallOfTheHead(FallCmS) : FallCmS);
	const APeakGameMode* Game = APeakGameMode::Get(this);
	if (Game && Game->Sound() && FallCmS > 120.0)
	{
		Game->Sound()->Land(BodyFrame().GetLocation(), FallCmS);
	}
	Super::Landed(Hit);
}

void APeakCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	if (IsPlayerControlled())
	{
		Motion.TakeOff(GetCharacterMovement()->JumpZVelocity);
	}
}

// ---------------------------------------------------------------- actions

void APeakCharacter::Equip(WeaponId NewWeapon)
{
	if (NewWeapon != Held && NewWeapon < WeaponId::Count && HasWeapon(NewWeapon))
	{
		Guns[static_cast<int32>(Held)].CancelReload();
		Held = NewWeapon; // Handling puts the other one away first
		Ads = 0.0;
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
	Handling.Hold(Held);
	bGunOut = false;
	BuildWeaponMesh();
}

void APeakCharacter::Give(WeaponId NewWeapon)
{
	const bool bEmptyHanded = !IsArmed();
	Owned |= 1u << static_cast<uint32>(NewWeapon);
	if (bEmptyHanded)
	{
		Held = NewWeapon;
	}
}

void APeakCharacter::Reload()
{
	if (IsActive() && IsArmed() && !Swap.Changing()) // two hands cannot do both
	{
		Guns[static_cast<int32>(Held)].StartReload();
		if (Weapon().Reloading())
		{
			Vitals.CancelTreatment(); // both hands are needed for one or the other
		}
	}
}

void APeakCharacter::SwapHands()
{
	if (IsActive() && IsArmed())
	{
		Swap.Press();
	}
}

void APeakCharacter::ToggleTreatment()
{
	if (Vitals.Treating())
	{
		Vitals.CancelTreatment();
	}
	else if (Vitals.StartTreatment())
	{
		Guns[static_cast<int32>(Held)].CancelReload();
	}
}
