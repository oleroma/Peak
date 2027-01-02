#include "PeakEffects.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/Lamps.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "PeakAssets.h"
#include "PeakCity.h"
#include "PeakGameMode.h"
#include "PeakQuality.h"
#include "PeakShapes.h"
#include "PeakSkyline.h"
#include "PeakTypes.h"
#include "UObject/ConstructorHelpers.h"

static TAutoConsoleVariable<int32> CVarPeakDrift(TEXT("peak.Drift"), 1, TEXT("0 turns off paper, ash and sparks at the holes in the facades."));
static TAutoConsoleVariable<int32> CVarPeakRebuildEffects(TEXT("peak.RebuildEffects"), 0, TEXT("1 puts the meshes of flames, smoke and sparks into the scene anew every frame, as before. Only to compare."));

namespace PeakEffectLimits
{
constexpr int32 Particles = 400;
constexpr int32 Stains = 1500;
constexpr int32 Holes = 400;             // of each kind
constexpr int32 Pools = 32;
constexpr int32 Tracers = 128;
constexpr int32 Puffs = 48;
constexpr int32 Glints = 4;              // lights for muzzle flashes and sparks
constexpr double GlintSeconds = 0.05;    // gone after two or three frames
constexpr double FlameSeconds = 0.02;
constexpr double Everywhere = 60000.0;   // cm, farther than the city reaches
constexpr int32 StripLights = 3;
constexpr double StripSight = 1600.0;
constexpr double AshReach = 900.0;       // how far around the eye it falls
constexpr int32 OpenHoles = 5;           // the nearest ones have something blowing in
constexpr int32 PapersPerHole = 5;
constexpr int32 AshPerHole = 16;
constexpr double HoleSight = 3200.0;
constexpr int32 LiveWires = 3;
constexpr int32 SparksPerWire = 9;
constexpr double WireSight = 2400.0;
constexpr double WireLength = 95.0;
constexpr int32 SparkingFires = 6;       // the nearest ones throw sparks
constexpr int32 SparksPerFire = 14;
constexpr double EmberBedRadius = 100.0; // of the model Fire/EmberBed, cm
const FLinearColor StripColor(1.0f, 0.13f, 0.04f);
const FTransform Hidden(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);

/** What drifts right in front of the eye would hide a man behind it, so it shrinks away there. What lies on the floor stays. */
double Clear(const FVector& At, const FVector& Eye, double Nearest)
{
	const double Gap = FVector::Dist(At, Eye);
	return At.Z < Eye.Z - 90.0 ? 1.0 : FMath::Clamp((Gap - Nearest) / (Nearest * 0.4), 0.0, 1.0);
}

/** New places for the instances of a mesh. They reach the graphics card by themselves. To mark the mesh as changed as well would take it out of the
 *  scene and put it back in, every frame. */
void Move(UInstancedStaticMeshComponent* Mesh, const TArray<FTransform>& Places)
{
	Mesh->BatchUpdateInstancesTransforms(0, Places, true, CVarPeakRebuildEffects.GetValueOnGameThread() != 0, true);
}

/** Shows these and hides the rest of the instances. What shows nothing and showed nothing before is left alone. */
void ShowOnly(UInstancedStaticMeshComponent* Mesh, TArray<FTransform>& Shown, bool& bWasShown)
{
	const bool bAny = !Shown.IsEmpty();
	if (!bAny && !bWasShown)
	{
		return;
	}
	bWasShown = bAny; // one more pass after the last one hides it
	while (Shown.Num() < Mesh->GetInstanceCount())
	{
		Shown.Add(Hidden);
	}
	Move(Mesh, Shown);
}

/** A card that turns with the eye, and leans back a little when it looks down on it. Its Y axis points down. */
FTransform Upright(const FVector& Eye, const FVector& Foot, double Wide, double Tall, double Back)
{
	const FVector Towards = (Eye - Foot - FVector(0.0, 0.0, Tall * 0.4)).GetSafeNormal(1.0e-4, FVector::ForwardVector);
	const FVector Up = (FVector::UpVector - Towards * Towards.Z * Back).GetSafeNormal(1.0e-4, FVector::UpVector);
	const FVector Right = FVector::CrossProduct(Up, Towards).GetSafeNormal(1.0e-4, FVector::RightVector);
	return FTransform(FRotationMatrix::MakeFromXY(Right, -Up).ToQuat(), Foot + Up * Tall * 0.5, FVector(Wide, Tall, 100.0) / 100.0);
}
}

APeakEffects::APeakEffects()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Card = Plane.Object;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	const auto MakeMesh = [this](const TCHAR* Name, UStaticMesh* Shape)
	{
		UInstancedStaticMeshComponent* Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetStaticMesh(Shape);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		return Mesh;
	};
	static const TCHAR* const BitNames[] = {TEXT("BloodDrops"), TEXT("Grit"), TEXT("Splinters"), TEXT("Shards"), TEXT("HitSparks")};
	static_assert(UE_ARRAY_COUNT(BitNames) == static_cast<int32>(EBit::Count), "one name per kind of bit");
	for (int32 Index = 0; Index < static_cast<int32>(EBit::Count); ++Index)
	{
		Bits.Add(MakeMesh(BitNames[Index], Index == static_cast<int32>(EBit::Blood) ? Sphere.Object : Cube.Object));
	}
	BloodStains = MakeMesh(TEXT("BloodStains"), Cylinder.Object);
	static const TCHAR* const HoleNames[] = {TEXT("StoneHoles"), TEXT("PlasterHoles"), TEXT("WoodHoles"), TEXT("SteelHoles"), TEXT("ClothHoles")};
	static_assert(UE_ARRAY_COUNT(HoleNames) == static_cast<int32>(PeakCore::MarkKind::Count), "one name per kind of mark");
	for (const TCHAR* Name : HoleNames)
	{
		BulletHoles.Add(MakeMesh(Name, Cylinder.Object));
	}
	BloodPools = MakeMesh(TEXT("BloodPools"), Cylinder.Object);
	TracerLines = MakeMesh(TEXT("TracerLines"), Cylinder.Object);
	Flames = MakeMesh(TEXT("Flames"), Sphere.Object);
	Flames->SetTranslucentSortPriority(1); // fire shines through its own smoke
	Smoke = MakeMesh(TEXT("Smoke"), Plane.Object);
	static const TCHAR* const SheetNames[] = {TEXT("GroundFlames"), TEXT("StrongFlames"), TEXT("WideFlames"), TEXT("SmokeColumns"), TEXT("RoomSmoke")};
	static_assert(UE_ARRAY_COUNT(SheetNames) == static_cast<int32>(PeakCore::FireSheet::Count), "one name per flipbook");
	for (int32 Index = 0; Index < static_cast<int32>(PeakCore::FireSheet::Count); ++Index)
	{
		Sheets.Add(MakeMesh(SheetNames[Index], Plane.Object));
		Sheets.Last()->SetTranslucentSortPriority(Index < static_cast<int32>(PeakCore::FireSheet::Column) ? 1 : 0); // fire shines through its own smoke
	}
	FireSparks = MakeMesh(TEXT("FireSparks"), Cube.Object);
	EmberBeds = MakeMesh(TEXT("EmberBeds"), nullptr);
	FallingAsh = MakeMesh(TEXT("FallingAsh"), Cube.Object);
	PuffMeshes.Add(MakeMesh(TEXT("DustPuffs"), Sphere.Object));
	PuffMeshes.Add(MakeMesh(TEXT("Wisps"), Sphere.Object));
	PuffMeshes.Add(MakeMesh(TEXT("Mist"), Sphere.Object));
	MuzzleFire = MakeMesh(TEXT("MuzzleFire"), Sphere.Object);
	MuzzleStar = MakeMesh(TEXT("MuzzleStar"), Plane.Object);
	Strips = MakeMesh(TEXT("Strips"), Cube.Object);
	Paper = MakeMesh(TEXT("Paper"), Cube.Object);
	Ash = MakeMesh(TEXT("Ash"), Cube.Object);
	Wires = MakeMesh(TEXT("Wires"), Cube.Object);
	Sparks = MakeMesh(TEXT("Sparks"), Cube.Object);
	const auto MakeLight = [this](const TCHAR* Name, const FLinearColor& Color, float Radius)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(Name);
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetCastShadows(false);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetLightColor(Color);
		Light->SetAttenuationRadius(Radius);
		Light->SetVisibility(false);
		return Light;
	};
	SparkLight = MakeLight(TEXT("SparkLight"), FLinearColor(0.75f, 0.87f, 1.0f), 700.0f);
	for (int32 Index = 0; Index < PeakEffectLimits::Glints; ++Index)
	{
		GlintLights.Add(MakeLight(*FString::Printf(TEXT("Glint%d"), Index), FLinearColor(1.0f, 0.6f, 0.3f), 1000.0f));
	}
	for (int32 Index = 0; Index < PeakEffectLimits::StripLights; ++Index)
	{
		StripLights.Add(MakeLight(*FString::Printf(TEXT("StripLight%d"), Index), PeakEffectLimits::StripColor, 420.0f));
	}
}

void APeakEffects::BeginPlay()
{
	Super::BeginPlay();
	const FLinearColor Blood(0.018f, 0.002f, 0.0015f);
	Bits[static_cast<int32>(EBit::Blood)]->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Blood"), Blood));
	Bits[static_cast<int32>(EBit::Grit)]->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Body"), FLinearColor(0.45f, 0.42f, 0.37f)));
	Bits[static_cast<int32>(EBit::Splinter)]->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Body"), FLinearColor(0.34f, 0.2f, 0.1f)));
	Bits[static_cast<int32>(EBit::Shard)]->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Glass"), FLinearColor(0.5f, 0.6f, 0.6f)));
	Bits[static_cast<int32>(EBit::Spark)]->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Glow"), FLinearColor(16.0f, 8.0f, 2.4f)));
	BloodStains->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Blood"), Blood));
	BloodPools->SetMaterial(0, BloodStains->GetMaterial(0));
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Kind : BulletHoles)
	{
		Kind->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Surface"), FLinearColor(0.02f, 0.02f, 0.02f)));
	}
	TracerLines->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Glow"), FLinearColor(40.0f, 18.0f, 5.0f)));

	// Marks on cards have ragged shapes of their own. Without the materials they stay plain discs.
	bMarkCards = Card && APeakSkyline::HasMaterial(TEXT("M_Stain")) && APeakSkyline::HasMaterial(TEXT("M_Hole"));
	if (bMarkCards)
	{
		BloodStains->SetStaticMesh(Card);
		BloodStains->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Stain"), FLinearColor(0.04f, 0.0012f, 0.0008f)));
		BloodPools->SetStaticMesh(Card);
		UMaterialInstanceDynamic* Pooled = Peak::MakeMaterial(this, TEXT("M_Stain"), FLinearColor(0.04f, 0.0012f, 0.0008f));
		if (Pooled)
		{
			Pooled->SetScalarParameterValue(TEXT("Pool"), 1.0f);
		}
		BloodPools->SetMaterial(0, Pooled);
		for (int32 Index = 0; Index < BulletHoles.Num(); ++Index)
		{
			const PeakCore::MarkLook& Look = PeakCore::LookOf(static_cast<PeakCore::MarkKind>(Index));
			UMaterialInstanceDynamic* Under = Peak::MakeMaterial(this, TEXT("M_Hole"), FLinearColor(static_cast<float>(Look.Red), static_cast<float>(Look.Green), static_cast<float>(Look.Blue)));
			Under->SetScalarParameterValue(TEXT("Kind"), static_cast<float>(Index));
			BulletHoles[Index]->SetStaticMesh(Card);
			BulletHoles[Index]->SetMaterial(0, Under);
		}
	}

	bSheets = Card != nullptr;
	for (int32 Index = 0; Index < Sheets.Num(); ++Index)
	{
		UMaterialInterface* Look = PeakAssets::Surface(UTF8_TO_TCHAR(PeakCore::FactsOf(static_cast<PeakCore::FireSheet>(Index)).Asset));
		bSheets &= Look != nullptr; // all of them or none, or a fire would have flames of two kinds
		Sheets[Index]->SetMaterial(0, Look);
	}
	TArray<FTransform> Slots;
	for (int32 Index = 0; bSheets && Index < Sheets.Num(); ++Index)
	{
		const bool bFlames = Index < static_cast<int32>(PeakCore::FireSheet::Column);
		Slots.Init(PeakEffectLimits::Hidden, PeakCore::FireSlots * (bFlames ? PeakCore::MostCards : 1));
		Sheets[Index]->SetNumCustomDataFloats(3); // see peak_fire.py
		Sheets[Index]->AddInstances(Slots, false, true);
	}
	for (int32& Index : Drawn)
	{
		Index = INDEX_NONE;
	}
	FireSparks->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Glow"), FLinearColor(20.0f, 6.0f, 0.9f)));
	Slots.Init(PeakEffectLimits::Hidden, PeakEffectLimits::SparkingFires * PeakEffectLimits::SparksPerFire);
	FireSparks->AddInstances(Slots, false, true);
	if (UStaticMesh* Bed = PeakAssets::Mesh(TEXT("Fire/EmberBed")))
	{
		EmberBeds->SetStaticMesh(Bed);
	}

	bFlameCards = Card && APeakSkyline::HasMaterial(TEXT("M_Flame"));
	if (bFlameCards)
	{
		Flames->SetStaticMesh(Card);
		Flames->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Flame"), FLinearColor(1.2f, 1.2f, 1.2f)));
	}
	else
	{
		Flames->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Fire"), FLinearColor(2.6f, 0.8f, 0.12f)));
	}
	if (!bSheets)
	{
		Slots.Init(PeakEffectLimits::Hidden, PeakCore::FireSlots * PeakCore::MostSheets);
		Flames->AddInstances(Slots, false, true);
	}
	if (!bSheets && APeakSkyline::HasMaterial(TEXT("M_Plume"))) // without it there is none: the engine's grey would be a board in the air
	{
		Smoke->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Plume"), FLinearColor(0.016f, 0.0155f, 0.015f)));
		Slots.Init(PeakEffectLimits::Hidden, PeakCore::FireSlots);
		Smoke->AddInstances(Slots, false, true);
	}
	FallingAsh->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Body"), FLinearColor(0.42f, 0.4f, 0.37f)));
	Slots.Init(PeakEffectLimits::Hidden, PeakCore::MostAsh);
	FallingAsh->AddInstances(Slots, false, true);
	Flakes.SetNum(PeakCore::MostAsh);
	for (FFlake& Flake : Flakes)
	{
		Flake.Life = FMath::FRandRange(0.0, 6.0); // or all of them would look for a place in the same frame
	}

	Particles.SetNum(PeakEffectLimits::Particles);
	Glints.SetNum(PeakEffectLimits::Glints);
	TArray<FTransform> Hidden;
	Hidden.Init(PeakEffectLimits::Hidden, PeakEffectLimits::Particles);
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Mesh : Bits)
	{
		Mesh->AddInstances(Hidden, false, true);
	}
	// The engine's grey instead of these would be solid balls in the air, so without their materials there are none.
	if (APeakSkyline::HasMaterial(TEXT("M_Smoke")) && APeakSkyline::HasMaterial(TEXT("M_Fire")))
	{
		// They are not lit, so they stay darker than a wall in the light.
		static const FLinearColor Tones[] = {FLinearColor(0.055f, 0.052f, 0.047f), FLinearColor(0.05f, 0.053f, 0.056f), FLinearColor(0.05f, 0.004f, 0.003f)};
		static const float Covers[] = {0.32f, 0.13f, 0.5f};
		Hidden.SetNum(PeakEffectLimits::Puffs);
		for (int32 Index = 0; Index < PuffMeshes.Num(); ++Index)
		{
			UMaterialInstanceDynamic* Look = Peak::MakeMaterial(this, TEXT("M_Smoke"), Tones[Index]);
			Look->SetScalarParameterValue(TEXT("Opacity"), Covers[Index]);
			PuffMeshes[Index]->SetMaterial(0, Look);
			PuffMeshes[Index]->AddInstances(Hidden, false, true);
			Puffs[Index].SetNum(PeakEffectLimits::Puffs);
		}
		MuzzleFire->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Fire"), FLinearColor(14.0f, 6.0f, 1.8f)));
	}
	bFlashCards = Card && APeakSkyline::HasMaterial(TEXT("M_Flash"));
	if (bFlashCards)
	{
		MuzzleFire->SetStaticMesh(Card);
		for (UInstancedStaticMeshComponent* Mesh : {MuzzleStar.Get(), MuzzleFire.Get()})
		{
			UMaterialInstanceDynamic* Look = Peak::MakeMaterial(this, TEXT("M_Flash"), FLinearColor(3.0f, 3.0f, 3.0f));
			Look->SetScalarParameterValue(TEXT("Kind"), Mesh == MuzzleFire ? 1.0f : 0.0f);
			Mesh->SetMaterial(0, Look);
		}
	}
	if (bFlashCards || APeakSkyline::HasMaterial(TEXT("M_Fire")))
	{
		// The engine decides what is hidden behind walls from where a thing was in the last picture. A flame that waits at the
		// origin and then jumps to the muzzle would miss its first picture, and often has no second. So two corners without
		// any size hold the box of the flames open around the whole city, with the eye always inside.
		Hidden.SetNum(PeakEffectLimits::Glints * 2);
		Hidden.Add(FTransform(FQuat::Identity, FVector(-PeakEffectLimits::Everywhere), FVector::ZeroVector));
		Hidden.Add(FTransform(FQuat::Identity, FVector(PeakEffectLimits::Everywhere), FVector::ZeroVector));
		for (UInstancedStaticMeshComponent* Mesh : {MuzzleStar.Get(), MuzzleFire.Get()})
		{
			if (bFlashCards || Mesh == MuzzleFire)
			{
				Mesh->AddInstances(Hidden, false, true);
			}
			Mesh->SetTranslucentSortPriority(1); // drawn over smoke, whose own box may be nearer
		}
	}
	Hidden.Init(PeakEffectLimits::Hidden, PeakEffectLimits::Tracers);
	TracerLines->AddInstances(Hidden, false, true);
	HangWires();
	HangEmergencyStrips();
}

void APeakEffects::HangWires()
{
	Paper->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Body"), FLinearColor(0.6f, 0.58f, 0.53f)));
	Ash->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Body"), FLinearColor(0.4f, 0.38f, 0.35f)));
	Wires->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Body"), FLinearColor(0.015f, 0.015f, 0.015f)));
	Sparks->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Glow"), FLinearColor(14.0f, 9.0f, 4.0f)));
	const APeakGameMode* Game = APeakGameMode::Get(this);
	if (!Game || !Game->City())
	{
		return;
	}
	for (const PeakCore::Hole& Hole : PeakCore::FindHoles(Game->City()->Layout()))
	{
		Holes.Add(Hole);
		if (Hole.Wire)
		{
			// From the ceiling just inside, straight down whichever way the floor leans.
			const FVector Top = Peak::ToUnreal(Hole.At.ToWorld({90.0, 55.0, 334.0}));
			Wires->AddInstance(FTransform(FQuat::Identity, Top - FVector(0.0, 0.0, PeakEffectLimits::WireLength * 0.5), FVector(0.016, 0.016, PeakEffectLimits::WireLength / 100.0)), true);
		}
	}
	TArray<FTransform> Nothing;
	Nothing.Init(PeakEffectLimits::Hidden, PeakEffectLimits::OpenHoles * PeakEffectLimits::PapersPerHole);
	Paper->AddInstances(Nothing, false, true);
	Nothing.Init(PeakEffectLimits::Hidden, PeakEffectLimits::OpenHoles * PeakEffectLimits::AshPerHole);
	Ash->AddInstances(Nothing, false, true);
	Nothing.Init(PeakEffectLimits::Hidden, PeakEffectLimits::LiveWires * PeakEffectLimits::SparksPerWire);
	Sparks->AddInstances(Nothing, false, true);
}

void APeakEffects::HangEmergencyStrips()
{
	Strips->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Glow"), PeakEffectLimits::StripColor * 1.6f));
	const APeakGameMode* Game = APeakGameMode::Get(this);
	if (!Game || !Game->City())
	{
		return;
	}
	for (const PeakCore::Block& Slab : Game->City()->Layout().Blocks)
	{
		// CityLayout::EmitStairs makes a slab of just this size half-way up every storey.
		if (Slab.Material != PeakCore::Surface::Concrete || Slab.When == PeakCore::Moment::Before
			|| FMath::Abs(Slab.Half.x - 57.0) > 0.5 || FMath::Abs(Slab.Half.y - 192.0) > 0.5 || FMath::Abs(Slab.Half.z - 10.0) > 0.5)
		{
			continue;
		}
		const FQuat Turn = Peak::ToUnreal(Slab.Box).GetRotation();
		for (const double Side : {-1.0, 1.0}) // at the foot of the walls at both ends
		{
			Strips->AddInstance(FTransform(Turn, Peak::ToUnreal(Slab.Box.ToWorld({0.0, Side * 191.0, 24.0})), FVector(0.7, 0.012, 0.025)), true);
		}
		Landings.Add(Peak::ToUnreal(Slab.Box.ToWorld({0.0, 0.0, 45.0})));
	}
}

void APeakEffects::AnimateStrips()
{
	if (Landings.IsEmpty() || GetWorld()->GetTimeSeconds() < StripWait)
	{
		return;
	}
	StripWait = GetWorld()->GetTimeSeconds() + 0.3;
	const FVector View = Eye();
	TArray<FVector> Near;
	for (const FVector& Landing : Landings)
	{
		if (bFiresBurn && FVector::DistSquared(Landing, View) < FMath::Square(PeakEffectLimits::StripSight))
		{
			Near.Add(Landing);
		}
	}
	Near.Sort([&View](const FVector& A, const FVector& B) { return FVector::DistSquared(A, View) < FVector::DistSquared(B, View); });
	for (int32 Index = 0; Index < StripLights.Num(); ++Index)
	{
		const bool bUsed = Index < Near.Num();
		StripLights[Index]->SetVisibility(bUsed);
		if (bUsed)
		{
			StripLights[Index]->SetWorldLocation(Near[Index]);
			StripLights[Index]->SetIntensity(3.5f);
		}
	}
}

FVector APeakEffects::Eye() const
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	return Player && Player->PlayerCameraManager ? Player->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
}

void APeakEffects::AnimateHoles()
{
	const bool bWanted = bFiresBurn && CVarPeakDrift.GetValueOnGameThread() != 0;
	if (bWanted != bHolesShown)
	{
		bHolesShown = bWanted;
		for (UInstancedStaticMeshComponent* Mesh : {Paper.Get(), Ash.Get(), Wires.Get(), Sparks.Get()})
		{
			Mesh->SetVisibility(bWanted);
		}
		SparkLight->SetVisibility(false);
	}
	if (!bWanted || Holes.IsEmpty())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector View = Eye();
	const auto Gap = [this, &View](int32 Index) { return FVector::DistSquared(Peak::ToUnreal(Holes[Index].At.Origin), View); };
	TArray<int32> Near;
	for (int32 Index = 0; Index < Holes.Num(); ++Index)
	{
		if (Gap(Index) < FMath::Square(PeakEffectLimits::HoleSight))
		{
			Near.Add(Index);
		}
	}
	Near.Sort([&Gap](int32 A, int32 B) { return Gap(A) < Gap(B); });

	// What a hole shows depends only on its seed and the clock, so it does not matter which slots it gets.
	TArray<FTransform> Papers, Specks, Bright;
	const auto Place = [](const PeakCore::Hole& Hole, const PeakCore::Drift& Drift, const FVector& Size)
	{
		const FQuat Turn = FQuat(FVector::UpVector, Drift.Yaw) * FQuat(FVector::ForwardVector, Drift.Tilt);
		return FTransform(Peak::ToUnreal(Hole.At).GetRotation() * Turn, Peak::ToUnreal(Hole.At.ToWorld(Drift.Offset)), Size * Drift.Size / 100.0);
	};
	const auto Life = [Now](double Seconds, double Seed, int32 Slot, double& OutSeed)
	{
		const double Cycle = Now / Seconds + PeakCore::Chance01(Seed, Slot);
		OutSeed = Seed + Slot * 0.37 + FMath::Fmod(FMath::FloorToDouble(Cycle), 1000.0) * 0.113;
		return FMath::Frac(Cycle);
	};
	for (int32 Rank = 0; Rank < FMath::Min(Near.Num(), PeakEffectLimits::OpenHoles); ++Rank)
	{
		const PeakCore::Hole& Hole = Holes[Near[Rank]];
		double Seed = 0.0;
		for (int32 Slot = 0; Slot < PeakEffectLimits::PapersPerHole; ++Slot)
		{
			const double Age = Life(17.0, Hole.Seed, Slot, Seed);
			FTransform Sheet = Place(Hole, PeakCore::PaperDrift(Seed, Age), FVector(21.0, 29.7, 0.15));
			Sheet.SetScale3D(Sheet.GetScale3D() * PeakEffectLimits::Clear(Sheet.GetLocation(), View, 220.0));
			Papers.Add(Sheet);
		}
		for (int32 Slot = 0; Slot < PeakEffectLimits::AshPerHole; ++Slot)
		{
			const double Age = Life(11.0, Hole.Seed + 5.0, Slot, Seed);
			Specks.Add(Place(Hole, PeakCore::DustDrift(Seed, Age), FVector(1.1, 0.9, 0.25)));
		}
	}

	bool bArc = false;
	for (const int32 Index : Near)
	{
		const PeakCore::Hole& Hole = Holes[Index];
		if (!Hole.Wire || Gap(Index) > FMath::Square(PeakEffectLimits::WireSight))
		{
			continue;
		}
		if (Bright.Num() >= PeakEffectLimits::LiveWires * PeakEffectLimits::SparksPerWire)
		{
			break;
		}
		double Slice = 0.0;
		const double Age = PeakCore::SparkAge(Hole.Seed, Now, Slice);
		if (Age < 0.0)
		{
			continue;
		}
		const FVector Tip = Peak::ToUnreal(Hole.At.ToWorld({90.0, 55.0, 334.0})) - FVector(0.0, 0.0, PeakEffectLimits::WireLength);
		if (!bArc) // the nearest one lights the room
		{
			bArc = true;
			SparkLight->SetWorldLocation(Tip);
			SparkLight->SetIntensity(static_cast<float>(45.0 * FMath::Exp(-Age * 7.0) * (0.5 + 0.5 * PeakCore::Chance01(Hole.Seed, FMath::FloorToDouble(Now * 30.0)))));
		}
		const double Burst = Hole.Seed + FMath::Fmod(Slice, 1000.0) * 0.271;
		for (int32 Slot = 0; Slot < PeakEffectLimits::SparksPerWire; ++Slot)
		{
			const double Side = PeakCore::Chance01(Burst, Slot) * 2.0 * UE_DOUBLE_PI, Push = 40.0 + 150.0 * PeakCore::Chance01(Burst + 1.0, Slot);
			const FVector Start(FMath::Cos(Side) * Push, FMath::Sin(Side) * Push, 130.0 * PeakCore::Chance01(Burst + 2.0, Slot) - 30.0);
			const FVector Speed = Start - FVector(0.0, 0.0, 980.665 * Age);
			const FVector At = Tip + Start * Age - FVector(0.0, 0.0, 0.5 * 980.665 * Age * Age);
			const double Left = 1.0 - Age / (PeakCore::SparkSeconds * (0.5 + 0.5 * PeakCore::Chance01(Burst + 3.0, Slot)));
			const bool bAbove = Hole.At.ToLocal(Peak::ToCore(At)).z > 0.0;
			Bright.Add(Left > 0.0 && bAbove ? FTransform(FRotationMatrix::MakeFromX(Speed).ToQuat(), At, FVector(0.05 + 0.0002 * Speed.Size(), 0.007, 0.007) * Left) : PeakEffectLimits::Hidden);
		}
	}
	SparkLight->SetVisibility(bArc);

	bool bPaperShown = bDriftShown; // paper and ash come and go together
	PeakEffectLimits::ShowOnly(Paper, Papers, bPaperShown);
	PeakEffectLimits::ShowOnly(Ash, Specks, bDriftShown);
	PeakEffectLimits::ShowOnly(Sparks, Bright, bSparksShown);
}

void APeakEffects::Emit(const FVector& From, const FVector& Velocity, double Size, EBit Kind)
{
	if (Particles.IsEmpty())
	{
		return;
	}
	FParticle& P = Particles[NextParticle];
	NextParticle = (NextParticle + 1) % Particles.Num();
	P.Position = From;
	P.Velocity = Velocity;
	P.Size = Size;
	P.Life = Kind == EBit::Blood ? 4.0 : Kind == EBit::Spark ? FMath::FRandRange(0.12, 0.45) : 0.7;
	P.Kind = Kind;
}

void APeakEffects::Puff(int32 Kind, const FVector& From, const FVector& Velocity, double Size, double Growth, double Seconds)
{
	if (Puffs[Kind].IsEmpty())
	{
		return;
	}
	Puffs[Kind][NextPuff[Kind]] = {From, Velocity, 0.0, Seconds, Size, Growth};
	NextPuff[Kind] = (NextPuff[Kind] + 1) % Puffs[Kind].Num();
}

void APeakEffects::Glint(const FVector& At, const FLinearColor& Color, float Brightness, float Radius, bool bMuzzle)
{
	if (Glints.IsEmpty())
	{
		return;
	}
	UPointLightComponent* Light = GlintLights[NextGlint];
	Light->SetWorldLocation(At);
	Light->SetLightColor(Color);
	Light->SetAttenuationRadius(Radius);
	Light->SetIntensity(Brightness);
	Light->SetCastShadows(bMuzzle && Peak::Quality().FlashShadows);
	Light->SetVisibility(true);
	Glints[NextGlint] = {0.0, Brightness, bMuzzle};
	NextGlint = (NextGlint + 1) % Glints.Num();
}

void APeakEffects::SprayBlood(const FVector& From, const FVector& Direction, int32 Count, double Speed)
{
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Emit(From, FMath::VRandCone(Direction, 0.45f) * Speed * FMath::FRandRange(0.3, 1.0), FMath::FRandRange(0.5, 1.6), EBit::Blood);
	}
}

void APeakEffects::DripBlood(const FVector& From, double VolumeMl)
{
	Emit(From, FVector(FMath::FRandRange(-20.0, 20.0), FMath::FRandRange(-20.0, 20.0), 0.0), 0.9 * FMath::Pow(FMath::Max(VolumeMl, 0.2), 0.5), EBit::Blood);
}

void APeakEffects::Dust(const FVector& At, const FVector& Normal)
{
	PeakCore::Surface Made = PeakCore::Surface::Concrete;
	const APeakGameMode* Game = APeakGameMode::Get(this);
	FHitResult Hit;
	if (Game && Game->City() && GetWorld()->LineTraceSingleByChannel(Hit, At + Normal * 2.0, At - Normal * 2.0, ECC_Visibility))
	{
		double Thickness = 0.0;
		PeakCore::Surface Found = Made;
		if (Game->City()->Inspect(Hit, -Normal, Found, Thickness))
		{
			Made = Found;
		}
	}
	const double Share = Peak::Quality().HitDebris;
	const auto Throw = [&](EBit Kind, double Count, double Slowest, double Fastest, double Smallest, double Largest, float Cone)
	{
		for (int32 Index = 0; Index < FMath::RoundToInt32(Count * Share); ++Index)
		{
			Emit(At + Normal * 2.0, FMath::VRandCone(Normal, Cone) * FMath::FRandRange(Slowest, Fastest), FMath::FRandRange(Smallest, Largest), Kind);
		}
	};
	double Cloud = 0.0;
	switch (Made)
	{
	case PeakCore::Surface::Steel:
		Throw(EBit::Spark, 10.0, 250.0, 1100.0, 0.5, 1.0, 1.1f);
		Glint(At + Normal * 8.0, FLinearColor(1.0f, 0.72f, 0.42f), 9.0f, 320.0f, false);
		break;
	case PeakCore::Surface::Glass:
	case PeakCore::Surface::Light:
	case PeakCore::Surface::WarmLight:
		Throw(EBit::Shard, 11.0, 60.0, 380.0, 0.8, 3.0, 0.9f);
		break;
	case PeakCore::Surface::Wood:
	case PeakCore::Surface::Fabric:
	case PeakCore::Surface::Carpet:
	case PeakCore::Surface::WarmCarpet:
		Throw(EBit::Splinter, 8.0, 80.0, 420.0, 0.6, 2.2, 0.7f);
		Cloud = 0.5;
		break;
	default:
		Throw(EBit::Grit, 8.0, 80.0, 420.0, 0.5, 1.9, 0.7f);
		Cloud = 1.0;
		break;
	}
	if (Cloud > 0.0)
	{
		// First a jet away from the wall, then a cloud that hangs there.
		Puff(0, At + Normal * 4.0, Normal * 260.0, 3.0, 55.0 * Cloud, 0.45);
		Puff(0, At + Normal * 3.0, Normal * 90.0 + FVector(0.0, 0.0, 8.0), 4.0, 22.0 * Cloud, 1.1);
	}
}

void APeakEffects::MuzzleFlash(const FVector& At, const FVector& Direction, double Joules, bool bOwnGun, double Nearer)
{
	const double Power = FMath::Clamp(FMath::Pow(Joules / 1700.0, 0.4), 0.5, 1.4); // 1 for an M4
	const double Luck = FMath::FRandRange(0.7, 1.15); // no two shots burn alike
	Glint(At + Direction * 12.0 * Nearer, FLinearColor(1.0f, 0.62f, 0.3f), static_cast<float>(32.0 * Power * Luck), 1300.0f, true);
	if (MuzzleFire->GetInstanceCount() > 0)
	{
		// A thin tongue and a small bloom: the hider on the muzzle does its work, and the light on the walls does the rest.
		const int32 Slot = ((NextGlint + PeakEffectLimits::Glints - 1) % PeakEffectLimits::Glints) * 2;
		bFlameShown = true;
		if (bFlashCards)
		{
			// One card looks into the fire and turns with the eye, the other lies along the barrel and only rolls around it.
			// Which of the two can be seen follows from where one stands.
			const double Wide = Nearer * Power * Luck * (bOwnGun ? 17.0 : 26.0), Long = Nearer * Power * Luck * (bOwnGun ? 24.0 : 34.0);
			const FVector Eyes = (Eye() - At).GetSafeNormal(1.0e-4, -Direction);
			const FQuat Facing = FQuat(Eyes, FMath::FRandRange(0.0, 2.0 * UE_DOUBLE_PI)) * FRotationMatrix::MakeFromZ(Eyes).ToQuat();
			MuzzleStar->UpdateInstanceTransform(Slot + FMath::RandRange(0, 1), FTransform(Facing, At + Direction * 2.5 * Nearer, FVector(Wide, Wide, 100.0) / 100.0), true, true, true);
			const FVector Side = (Eyes - Direction * FVector::DotProduct(Eyes, Direction)).GetSafeNormal(1.0e-4, FVector::UpVector);
			MuzzleFire->UpdateInstanceTransform(Slot + FMath::RandRange(0, 1), FTransform(FRotationMatrix::MakeFromXZ(Direction, Side).ToQuat(), At + Direction * Long * 0.5, FVector(Long, Long * 0.42, 100.0) / 100.0), true, true, true);
		}
		else
		{
			const double Size = Nearer * Power * Luck * (bOwnGun ? 0.8 : 1.3); // one's own is close to the eye
			const FQuat Along = FRotationMatrix::MakeFromX(Direction).ToQuat();
			MuzzleFire->UpdateInstanceTransform(Slot, FTransform(Along, At + Direction * 11.0 * Size, FVector(0.2, 0.034, 0.034) * Size), true, false, true);
			MuzzleFire->UpdateInstanceTransform(Slot + 1, FTransform(Along, At + Direction * 3.0 * Size, FVector(0.07, 0.055, 0.055) * Size), true, true, true);
		}
	}
	Puff(1, At + Direction * 14.0 * Nearer, Direction * 120.0 * Nearer, 3.0 * Nearer, 24.0 * Nearer, 0.5);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		Puff(1, At + Direction * 2.0 * Nearer, Nearer * FVector(FMath::FRandRange(-5.0, 5.0), FMath::FRandRange(-5.0, 5.0), FMath::FRandRange(14.0, 26.0)), 0.8 * Nearer, 4.5 * Nearer, FMath::FRandRange(0.8, 1.5));
	}
}

void APeakEffects::GunSmoke(const FVector& At, const FVector& Velocity, double Size)
{
	Puff(1, At, Velocity, Size, Size * 5.0, FMath::FRandRange(0.7, 1.3));
}

void APeakEffects::FleshHit(const FVector& Entry, const FVector* Exit, const FVector& Direction)
{
	SprayBlood(Entry, -Direction, 5, 160.0);
	Puff(2, Entry - Direction * 3.0, -Direction * 110.0, 2.5, 30.0, 0.22);
	if (Exit)
	{
		SprayBlood(*Exit, Direction, 16, 520.0);
		Puff(2, *Exit + Direction * 4.0, Direction * 420.0, 3.0, 55.0, 0.30);
		Puff(2, *Exit + Direction * 2.0, Direction * 130.0 + FVector(0.0, 0.0, 10.0), 3.5, 26.0, 0.42);
	}
}

bool APeakEffects::HasRoom(const FTransform& Mark, double RadiusCm) const
{
	constexpr int32 Ways = 8;
	constexpr double IntoWall = 8.0; // thinner than any wall, so that it never shows in the next room
	const FVector Up = Mark.GetUnitAxis(EAxis::Z), Middle = Mark.GetLocation() + Up * 3.0;
	for (int32 Index = 0; Index < Ways; ++Index)
	{
		const FVector Way = Mark.GetRotation().RotateVector(FVector(FMath::Cos(Index * 2.0 * UE_DOUBLE_PI / Ways), FMath::Sin(Index * 2.0 * UE_DOUBLE_PI / Ways), 0.0));
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Middle, Middle + Way * RadiusCm, ECC_Visibility))
		{
			if (RadiusCm - Hit.Distance > IntoWall)
			{
				return false;
			}
			continue;
		}
		const FVector Rim = Middle + Way * RadiusCm * 0.9;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Rim, Rim - Up * 8.0, ECC_Visibility))
		{
			return false; // the floor ends here
		}
	}
	return true;
}

int32 APeakEffects::SpreadPool(int32 Pool, const FVector& Above, const FVector& Side, double VolumeMl)
{
	const double Radius = PeakCore::PoolRadiusCm(VolumeMl), Half = Radius / 0.42; // the blot fills this much of its card
	if (BloodPools->IsValidInstance(Pool))
	{
		FTransform Now;
		BloodPools->GetInstanceTransform(Pool, Now, true);
		const double Was = Now.GetScale3D().X * (bMarkCards ? 50.0 : 120.0) * 0.42;
		Now.AddToTranslation(FVector::VectorPlaneProject(Side, Now.GetUnitAxis(EAxis::Z)) * (Radius - Was) * PeakCore::PoolAside);
		if (!HasRoom(Now, Radius))
		{
			return Pool;
		}
		Now.SetScale3D(bMarkCards ? FVector(Half / 50.0, Half / 50.0, 1.0) : FVector(Half / 120.0, Half / 120.0, 0.001));
		BloodPools->UpdateInstanceTransform(Pool, Now, true, true, true);
		return Pool;
	}
	FHitResult Floor;
	const FVector Start = Above + Side * Radius * PeakCore::PoolAside;
	if (!GetWorld()->LineTraceSingleByChannel(Floor, Start + FVector(0.0, 0.0, 10.0), Start - FVector(0.0, 0.0, 120.0), ECC_Visibility) || Floor.ImpactNormal.Z < 0.7)
	{
		return INDEX_NONE;
	}
	const int32 Mine = NextPool;
	Stamp(BloodPools, NextPool, PeakEffectLimits::Pools, Floor.ImpactPoint + Floor.ImpactNormal * 0.1, Floor.ImpactNormal, Half / 2.4);
	return Mine;
}

void APeakEffects::BulletMark(const FVector& At, const FVector& Normal, PeakCore::Surface Made, double Joules, bool bComesOut)
{
	const int32 Kind = static_cast<int32>(PeakCore::MarkKindOf(Made));
	double Half = PeakCore::MarkHalfCm(Made, Joules, bComesOut);
	// Beside an edge the mark has to be small, or it would stick out into the air.
	FVector Right, Up;
	Normal.FindBestAxisVectors(Right, Up);
	const double Reach = Half * 0.6;
	for (const FVector& Way : {Right, -Right, Up, -Up})
	{
		FHitResult Under;
		const FVector Over = At + Way * Reach + Normal;
		if (!GetWorld()->LineTraceSingleByChannel(Under, Over, Over - Normal * 2.0, ECC_Visibility))
		{
			Half = FMath::Min(Half, 1.4);
			break;
		}
	}
	Stamp(BulletHoles[Kind], NextHole[Kind], PeakEffectLimits::Holes, At, Normal, bMarkCards ? Half / 2.4 : Half * 0.25);
}

void APeakEffects::Stamp(UInstancedStaticMeshComponent* Mesh, int32& Next, int32 Limit, const FVector& At, const FVector& Normal, double RadiusCm)
{
	// A disc a millimetre thick. Each lies at a slightly different height so overlapping ones do not flicker.
	const double Lift = 0.55 + 0.0004 * (Next % 200); // above paint and floorboards (Core/Indoors.h), which are thinner than that and stop no bullet
	FTransform Disc(FRotationMatrix::MakeFromZ(Normal).ToQuat(), At + Normal * Lift, FVector(RadiusCm / 50.0, RadiusCm / 50.0, 0.001));
	if (bMarkCards)
	{
		// The mark itself covers the middle of its card. On a wall the card hangs straight, so that blood runs down.
		const FVector Down = FMath::Abs(Normal.Z) > 0.8 ? FVector(FMath::Cos(Next * 2.4), FMath::Sin(Next * 2.4), 0.0) : -FVector::UpVector;
		Disc.SetRotation(FRotationMatrix::MakeFromZY(Normal, Down).ToQuat());
		Disc.SetScale3D(FVector(RadiusCm * 2.4 / 50.0, RadiusCm * 2.4 / 50.0, 1.0));
	}
	if (Mesh->GetInstanceCount() < Limit)
	{
		Mesh->AddInstance(Disc, true);
	}
	else
	{
		Mesh->UpdateInstanceTransform(Next, Disc, true, true, true);
	}
	Next = (Next + 1) % Limit;
}

void APeakEffects::SetTracers(const TArray<FTransform>& Tracers)
{
	if (Tracers.IsEmpty() && !bTracersShown)
	{
		return; // nothing flies and nothing is left to clear
	}
	bTracersShown = !Tracers.IsEmpty();
	TArray<FTransform> Shown = Tracers;
	Shown.SetNum(FMath::Min(Shown.Num(), PeakEffectLimits::Tracers));
	while (Shown.Num() < PeakEffectLimits::Tracers)
	{
		Shown.Add(PeakEffectLimits::Hidden);
	}
	if (TracerLines->GetInstanceCount() == Shown.Num())
	{
		PeakEffectLimits::Move(TracerLines, Shown);
	}
}

void APeakEffects::AddFire(const PeakCore::CityLayout& City, const PeakCore::Fire& Burning)
{
	FFire& Fire = Fires.AddDefaulted_GetRef();
	Fire.At = Peak::ToUnreal(Burning.Position);
	Fire.Radius = Burning.Size;
	Fire.Seed = Fires.Num() * 7.31;
	Fire.Room = PeakCore::RoomOf(City, Burning);
	Fire.Main = PeakCore::FlameOf(Fire.Radius, Fire.Room, Fire.Seed, 0, 0.0);
	Fire.Smoke = PeakCore::PlumeOf(Fire.Radius, Fire.Room.Above);
	Fire.Shine = PeakCore::ShineOf(Fire.Radius);

	UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
	Light->SetupAttachment(RootComponent);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetCastShadows(false);
	Light->SetVisibility(false);
	Light->RegisterComponent();
	FireLights.Add(Light);
	DressFireLight(FireLights.Num() - 1);
	if (Fire.Room.Debris && EmberBeds->GetStaticMesh())
	{
		EmberBeds->AddInstance(FTransform(FRotator(0.0, Fire.Seed * 57.0, 0.0), Fire.At, FVector(Fire.Radius / PeakEffectLimits::EmberBedRadius)), true);
	}
	RosterWait = 0.0;
}

void APeakEffects::DressFireLight(int32 Index)
{
	const FFire& Fire = Fires[Index];
	UPointLightComponent* Light = FireLights[Index];
	Light->SetUseInverseSquaredFalloff(bRealLight);
	Light->SetIntensityUnits(bRealLight ? ELightUnits::Candelas : ELightUnits::Unitless);
	if (bRealLight)
	{
		const PeakCore::FireLight Real = PeakCore::LightOfFire(Fire.Radius, Fire.Room.Above);
		Light->SetSourceRadius(static_cast<float>(Real.Radius));
		Light->SetSoftSourceRadius(static_cast<float>(Real.Radius));
		Light->SetLightColor(FLinearColor(static_cast<float>(Real.Colour.x), static_cast<float>(Real.Colour.y), static_cast<float>(Real.Colour.z)));
		Light->SetAttenuationRadius(static_cast<float>(Real.Reach));
		return;
	}
	Light->SetWorldLocation(Fire.At + FVector(0.0, 0.0, Fire.Radius * 1.2));
	Light->SetSourceRadius(0.0f);
	Light->SetSoftSourceRadius(0.0f);
	Light->SetLightFalloffExponent(static_cast<float>(Fire.Shine.Falloff));
	Light->SetLightColor(FLinearColor(1.0f, 0.36f, 0.08f));
	Light->SetAttenuationRadius(static_cast<float>(Fire.Shine.Reach));
}

void APeakEffects::SetFiresBurning(bool bBurning)
{
	bFiresBurn = bBurning;
	Strips->SetVisibility(bBurning); // before the blast the ordinary lamps are on
	StripWait = 0.0;
	RosterWait = 0.0;
	Flames->SetVisibility(bBurning);
	Smoke->SetVisibility(bBurning);
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Sheet : Sheets)
	{
		Sheet->SetVisibility(bBurning);
	}
	FireSparks->SetVisibility(bBurning);
	EmberBeds->SetVisibility(bBurning);
	FallingAsh->SetVisibility(bBurning);
	for (int32 Index = 0; Index < Fires.Num(); ++Index)
	{
		Fires[Index].Lit = 0.0f; // the next frames light the ones that are near
		FireLights[Index]->SetVisibility(false);
	}
}

void APeakEffects::AnimateFires(double DeltaSeconds)
{
	if (Fires.IsEmpty() || !bFiresBurn)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector View = Eye();
	const PeakCore::QualityProfile& Allowed = Peak::Quality();
	if (bRealLight != Peak::Features().RealLamps)
	{
		bRealLight = !bRealLight;
		for (int32 Index = 0; Index < Fires.Num(); ++Index)
		{
			DressFireLight(Index);
		}
	}
	const bool bChoose = Now >= RosterWait;
	if (bChoose)
	{
		RosterWait = Now + 0.2;
		std::vector<double> Gaps(static_cast<size_t>(Fires.Num()));
		for (int32 Index = 0; Index < Fires.Num(); ++Index)
		{
			Gaps[static_cast<size_t>(Index)] = Fires[Index].Radius >= PeakCore::BigFire ? -1.0 : FVector::Dist(Fires[Index].At, View);
		}
		Roster.Choose(Gaps);
	}

	TArray<int32> Nearest;
	for (int32 Slot = 0; Slot < PeakCore::FireSlots; ++Slot)
	{
		const int32 Index = Roster.FireIn(Slot);
		if (Index >= 0 && Fires[Index].Radius < PeakCore::BigFire)
		{
			Nearest.Add(Index);
		}
	}
	Nearest.Sort([this, &View](int32 A, int32 B) { return FVector::DistSquared(Fires[A].At, View) < FVector::DistSquared(Fires[B].At, View); });
	Nearest.SetNum(FMath::Min(Nearest.Num(), Allowed.FireLights));
	for (int32 Index = 0; Index < Fires.Num(); ++Index)
	{
		FFire& Fire = Fires[Index];
		const int32 Rank = Nearest.Find(Index);
		const bool bLight = Fire.Radius >= PeakCore::BigFire || Rank != INDEX_NONE;
		if (!bLight && Fire.Lit <= 0.0f)
		{
			continue; // most of the hundred, most of the time
		}
		Fire.Lit = FMath::FInterpConstantTo(Fire.Lit, bLight ? 1.0f : 0.0f, static_cast<float>(DeltaSeconds), 2.5f);
		UPointLightComponent* Light = FireLights[Index];
		if (Light->IsVisible() != (Fire.Lit > 0.0f))
		{
			Light->SetVisibility(Fire.Lit > 0.0f);
		}
		const bool bShadows = bRealLight || (Rank != INDEX_NONE && Rank < Allowed.ShadowedFires); // a real one would shine through floors
		if (Light->CastShadows != bShadows)
		{
			Light->SetCastShadows(bShadows);
		}
		if (bRealLight)
		{
			// The lamp gets brighter with the flames one sees and rises with them, and all shadows go with it.
			const PeakCore::FireLight Real = PeakCore::LightOfFire(Fire.Radius, Fire.Room.Above);
			const PeakCore::FireBeat Beat = PeakCore::BeatOf(Fire.Main, Now);
			const double Sway = 0.05 * FMath::Min(Fire.Radius, 120.0);
			const float Candela = static_cast<float>(Real.Candela) * Beat.Power * Fire.Lit;
			// Every change of a light is work for the renderer. An eye does not see a hundredth more or less, and even less of it far away.
			if (FMath::Abs(Candela - Light->Intensity) < Light->Intensity * (0.03f + static_cast<float>(FVector::Dist(Fire.At, View)) / 50000.0f))
			{
				continue;
			}
			Light->SetWorldLocation(Fire.At + FVector(Sway * FMath::Sin(Now * 5.3 + Fire.Seed), Sway * FMath::Sin(Now * 4.1 + Fire.Seed * 2.0), Real.Height * (0.6 + 0.4 * Beat.Middle)));
			Light->SetIntensity(Candela);
			continue;
		}
		Light->SetIntensity(static_cast<float>(Fire.Shine.Brightness * PeakCore::FireFlicker(Fire.Seed, Now)) * Fire.Lit);
	}
	AnimateFireSparks(Nearest);
	if (bSheets)
	{
		ShowSheets(View);
		return;
	}

	TArray<FTransform> Tongues, Clouds;
	Tongues.Init(PeakEffectLimits::Hidden, PeakCore::FireSlots * PeakCore::MostSheets);
	Clouds.Init(PeakEffectLimits::Hidden, PeakCore::FireSlots);
	for (int32 Slot = 0; Slot < PeakCore::FireSlots; ++Slot)
	{
		const int32 Index = Roster.FireIn(Slot);
		if (Index < 0)
		{
			continue;
		}
		const FFire& Fire = Fires[Index];
		// Sheets of uneven height side by side.
		for (int32 Sheet = 0; Sheet < Allowed.FlameSheets; ++Sheet)
		{
			const double Share = FMath::Frac(FMath::Sin(Sheet * 78.233 + Fire.Seed) * 43758.5453), Turn = Sheet * 2.4 + Fire.Seed;
			const double Tall = Fire.Radius * (Sheet == 0 ? 4.2 : FMath::Lerp(2.0, 3.6, Share)), Wide = Tall * FMath::Lerp(0.6, 0.85, Share);
			const FVector Foot = Fire.At + FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.0) * (Sheet == 0 ? 0.0 : Fire.Radius * 0.55) - FVector(0.0, 0.0, Tall * 0.03);
			FTransform& Place = Tongues[Slot * PeakCore::MostSheets + Sheet];
			Place = PeakEffectLimits::Upright(View, Foot, Wide, Tall, 0.5);
			if (!bFlameCards)
			{
				Place = FTransform(FQuat::Identity, Foot + FVector(0.0, 0.0, Tall * 0.3), FVector(Wide * 0.6, Wide * 0.6, Tall * 0.7) / 100.0);
			}
		}
		Clouds[Slot] = PeakEffectLimits::Upright(View, Fire.At + FVector(0.0, 0.0, Fire.Smoke.Foot), Fire.Smoke.Width, Fire.Smoke.Height, 0.3);
	}
	PeakEffectLimits::Move(Flames, Tongues);
	if (Smoke->GetInstanceCount() == Clouds.Num())
	{
		PeakEffectLimits::Move(Smoke, Clouds);
	}
}

void APeakEffects::ShowSheets(const FVector& View)
{
	const int32 Most = FMath::Min(Peak::Quality().FlameSheets, PeakCore::MostCards);
	constexpr int32 Kinds = static_cast<int32>(PeakCore::FireSheet::Count);
	TArray<FTransform> Shown[Kinds];
	const auto Put = [this, &Shown, &View](const PeakCore::FireCard& What, int32 Instance, const FVector& Foot, double Back)
	{
		TArray<FTransform>& Sheet = Shown[static_cast<int32>(What.Sheet)];
		if (Sheet.IsEmpty())
		{
			Sheet.Init(PeakEffectLimits::Hidden, Sheets[static_cast<int32>(What.Sheet)]->GetInstanceCount());
		}
		Sheet[Instance] = PeakEffectLimits::Upright(View, Foot, What.Width, What.Height, Back);
	};
	const auto Label = [this](const PeakCore::FireCard& What, int32 Instance, float Power)
	{
		const float Own[] = {static_cast<float>(What.Start), Power, static_cast<float>(What.Pace)};
		Sheets[static_cast<int32>(What.Sheet)]->SetCustomData(Instance, MakeArrayView(Own), false); // drawn with the next change of place
	};
	for (int32 Slot = 0; Slot < PeakCore::FireSlots; ++Slot)
	{
		const int32 Index = Roster.FireIn(Slot);
		if (Index < 0)
		{
			Drawn[Slot] = INDEX_NONE;
			continue;
		}
		const FFire& Fire = Fires[Index];
		const FVector Front = FVector(View.X - Fire.At.X, View.Y - Fire.At.Y, 0.0).GetSafeNormal(1.0e-4, FVector::ForwardVector), Side(-Front.Y, Front.X, 0.0);
		const PeakCore::FireCard Cloud = PeakCore::SmokeOf(Fire.Smoke, Fire.Seed);
		for (int32 Number = 0; Number < Most; ++Number)
		{
			const PeakCore::FireCard Flame = PeakCore::FlameOf(Fire.Radius, Fire.Room, Fire.Seed, Number, FMath::Atan2(Side.Y, Side.X));
			const int32 Instance = Slot * PeakCore::MostCards + Number;
			Put(Flame, Instance, Fire.At + Side * Flame.Side + Front * Flame.Front, 0.5);
			if (Drawn[Slot] != Index)
			{
				Label(Flame, Instance, Number == 2 ? 0.8f : 1.0f);
			}
		}
		Put(Cloud, Slot, Fire.At + Front * Cloud.Front + FVector(0.0, 0.0, Cloud.Up), 0.3);
		if (Drawn[Slot] != Index)
		{
			Label(Cloud, Slot, 1.0f);
			Drawn[Slot] = Most == PeakCore::MostCards ? Index : INDEX_NONE; // a higher level later shows cards that have no numbers yet
		}
	}
	for (int32 Kind = 0; Kind < Kinds; ++Kind)
	{
		PeakEffectLimits::ShowOnly(Sheets[Kind], Shown[Kind], bSheetShown[Kind]);
	}
}

void APeakEffects::AnimateFireSparks(const TArray<int32>& Nearest)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const int32 Each = FMath::RoundToInt32(PeakEffectLimits::SparksPerFire * FMath::Min(Peak::Quality().HitDebris, 1.0));
	TArray<FTransform> Shown;
	for (int32 Rank = 0; Rank < FMath::Min(Nearest.Num(), PeakEffectLimits::SparkingFires); ++Rank)
	{
		const FFire& Fire = Fires[Nearest[Rank]];
		for (int32 Number = 0; Number < Each; ++Number)
		{
			const PeakCore::FireSpark Spark = PeakCore::SparkOf(Fire.Seed, Number, Now, Fire.Radius, Fire.Room.Above);
			if (Spark.Size > 0.0)
			{
				// Drawn as long as it flies in a sixtieth of a second, as an eye would see it.
				const FVector Speed = Peak::ToUnreal(Spark.Speed);
				const double Thin = 0.0045 * Spark.Size;
				Shown.Add(FTransform(FRotationMatrix::MakeFromX(Speed).ToQuat(), Fire.At + Peak::ToUnreal(Spark.At), FVector(0.006 + Speed.Size() / 6000.0, Thin, Thin)));
			}
		}
	}
	PeakEffectLimits::ShowOnly(FireSparks, Shown, bFireSparksShown);
}

void APeakEffects::AnimateAsh(double DeltaSeconds)
{
	const int32 Wanted = bFiresBurn && CVarPeakDrift.GetValueOnGameThread() != 0 ? FMath::Min(Peak::Quality().AshFlakes, Flakes.Num()) : 0;
	if (Wanted == 0 && !bFlakesShown)
	{
		return;
	}
	const FVector View = Eye();
	const double Now = GetWorld()->GetTimeSeconds();
	bool bAny = false;
	TArray<FTransform> Shown;
	Shown.Init(PeakEffectLimits::Hidden, Flakes.Num());
	for (int32 Index = 0; Index < Wanted; ++Index)
	{
		FFlake& Flake = Flakes[Index];
		Flake.Life -= DeltaSeconds;
		if (Flake.Life <= 0.0 || (Flake.bOpen && FVector::DistSquared(Flake.Position, View) > FMath::Square(PeakEffectLimits::AshReach * 1.7)))
		{
			// Only what has nothing but sky above it can have ash falling through it.
			Flake.Position = View + FVector(FMath::FRandRange(-1.0, 1.0), FMath::FRandRange(-1.0, 1.0), 0.0) * PeakEffectLimits::AshReach + FVector(0.0, 0.0, FMath::FRandRange(60.0, 520.0));
			FHitResult Hit;
			Flake.bOpen = !GetWorld()->LineTraceSingleByChannel(Hit, Flake.Position, Flake.Position + FVector(0.0, 0.0, 12000.0), ECC_Visibility);
			Flake.Life = Flake.bOpen ? FMath::FRandRange(7.0, 12.0) : FMath::FRandRange(0.8, 1.6);
			if (Flake.bOpen)
			{
				const bool bGround = GetWorld()->LineTraceSingleByChannel(Hit, Flake.Position, Flake.Position - FVector(0.0, 0.0, 1500.0), ECC_Visibility);
				Flake.Floor = bGround ? Hit.ImpactPoint.Z + 0.5 : -1.0e9;
			}
			continue;
		}
		if (!Flake.bOpen)
		{
			continue;
		}
		const double Seed = Index * 1.93;
		const bool bPaper = Index % 11 == 5, bLies = Flake.Position.Z <= Flake.Floor;
		if (!bLies)
		{
			const double Sway = Now * (bPaper ? 1.9 : 1.3) + Seed;
			Flake.Position += FVector(26.0 + 38.0 * FMath::Sin(Sway), 34.0 * FMath::Cos(Sway * 0.83 + Seed), -(bPaper ? 78.0 : 52.0) - 22.0 * FMath::Sin(Sway * 1.7)) * DeltaSeconds;
			Flake.Position.Z = FMath::Max(Flake.Position.Z, Flake.Floor);
		}
		const FQuat Turn = bLies ? FQuat(FVector::UpVector, Seed) : FQuat(FVector::UpVector, Seed + Now * 1.1) * FQuat(FVector::ForwardVector, 0.9 * FMath::Sin(Now * 2.1 + Seed));
		const double Size = (0.7 + 0.8 * FMath::Frac(Seed)) * FMath::Min(1.0, Flake.Life * 2.0);
		Shown[Index] = FTransform(Turn, Flake.Position, (bPaper ? FVector(16.0, 21.0, 0.15) : FVector(1.7, 1.3, 0.3) * Size) * PeakEffectLimits::Clear(Flake.Position, View, bPaper ? 220.0 : 50.0) / 100.0);
		bAny = true;
	}
	if (bAny || bFlakesShown) // one more pass after the last one hides it
	{
		PeakEffectLimits::Move(FallingAsh, Shown);
	}
	bFlakesShown = bAny;
}

void APeakEffects::AnimateTremor()
{
	double Slot = 0.0;
	if (!bFiresBurn || PeakCore::TremorAge(GetWorld()->GetTimeSeconds(), PeakCore::FlashSiteCount, Slot) < 0.0 || Slot == LastTremor)
	{
		return;
	}
	LastTremor = Slot;
	const FVector View = Eye();
	for (int32 Index = 0; Index < 6; ++Index)
	{
		const double Way = Index * UE_DOUBLE_PI / 3.0 + FMath::FRandRange(-0.4, 0.4), Far = FMath::FRandRange(130.0, 650.0);
		const FVector Under = View + FVector(FMath::Cos(Way), FMath::Sin(Way), 0.0) * Far;
		FHitResult Hit;
		if (GetWorld()->LineTraceTestByChannel(View, Under, ECC_Visibility) // behind a wall nobody sees it
			|| !GetWorld()->LineTraceSingleByChannel(Hit, Under, Under + FVector(0.0, 0.0, 450.0), ECC_Visibility) || Hit.ImpactNormal.Z > -0.7)
		{
			continue;
		}
		const FVector Crack = Hit.ImpactPoint + Hit.ImpactNormal * 3.0;
		Puff(false, Crack, FVector(0.0, 0.0, -190.0), 4.0, 26.0, 1.7);
		Puff(false, Crack - FVector(0.0, 0.0, 20.0), FVector(0.0, 0.0, -420.0), 2.0, 15.0, 1.3);
		for (int32 Bit = 0; Bit < 5; ++Bit)
		{
			Emit(Crack + FVector(FMath::FRandRange(-9.0, 9.0), FMath::FRandRange(-9.0, 9.0), 0.0), FVector(0.0, 0.0, FMath::FRandRange(-60.0, 0.0)), FMath::FRandRange(0.5, 1.8), EBit::Grit);
		}
	}
}

void APeakEffects::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AnimateFires(DeltaSeconds);
	AnimateAsh(DeltaSeconds);
	AnimateTremor();
	AnimateHoles();
	AnimateStrips();
	AnimateGlints(DeltaSeconds);
	AnimatePuffs(DeltaSeconds);
	AnimateBits(DeltaSeconds);
	Rehearse(DeltaSeconds);
}

void APeakEffects::Rehearse(double DeltaSeconds)
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (RehearsalSeconds <= 0.0 || !Player || !Player->PlayerCameraManager)
	{
		return;
	}
	RehearsalSeconds -= DeltaSeconds;
	const APlayerCameraManager* Camera = Player->PlayerCameraManager;
	const FTransform Speck(FQuat::Identity, Camera->GetCameraLocation() + Camera->GetCameraRotation().Vector() * 60.0, FVector(1.0e-4));
	TArray<UInstancedStaticMeshComponent*> Troupe = {TracerLines};
	Troupe.Append(Bits);
	Troupe.Append(PuffMeshes);
	TArray<UInstancedStaticMeshComponent*> Marks = {BloodStains.Get()};
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Kind : BulletHoles)
	{
		Marks.Add(Kind.Get());
	}
	for (UInstancedStaticMeshComponent* Mesh : Marks)
	{
		if (Mesh->GetInstanceCount() == 0)
		{
			Mesh->AddInstance(Speck, true);
			RehearsedMarks.Add(Mesh);
		}
		if (RehearsedMarks.Contains(Mesh))
		{
			Troupe.Add(Mesh); // its first mark was put there for this and shows nothing
		}
	}
	if (!bFlameShown)
	{
		Troupe.Add(MuzzleFire);
		Troupe.Add(MuzzleStar);
	}
	// The case that a gun throws out wears the finish of the drawn guns, which nobody may carry.
	UMaterialInterface* Brass = SampleCase || RehearsalSeconds <= 0.0 ? nullptr : LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Peak/M_Gun.M_Gun"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	const FPeakShape* Shape = Brass ? PeakShapes::Cartridge(PeakCore::WeaponId::M4A1, true, true) : nullptr;
	if (Shape)
	{
		SampleCase = NewObject<UStaticMeshComponent>(this);
		SampleCase->SetupAttachment(RootComponent);
		SampleCase->SetStaticMesh(Shape->Model);
		SampleCase->SetMaterial(0, Brass);
		SampleCase->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SampleCase->SetCastShadow(false);
		SampleCase->RegisterComponent();
	}
	if (SampleCase)
	{
		SampleCase->SetWorldTransform(Speck);
		if (RehearsalSeconds <= 0.0)
		{
			SampleCase->DestroyComponent();
			SampleCase = nullptr;
		}
	}
	for (UInstancedStaticMeshComponent* Mesh : Troupe)
	{
		if (Mesh->GetInstanceCount() > 0)
		{
			Mesh->UpdateInstanceTransform(0, RehearsalSeconds > 0.0 ? Speck : PeakEffectLimits::Hidden, true, true, true);
		}
	}
}

void APeakEffects::AnimateGlints(double DeltaSeconds)
{
	bool bFlame = false;
	for (int32 Index = 0; Index < Glints.Num(); ++Index)
	{
		FGlint& Now = Glints[Index];
		if (Now.Brightness <= 0.0f)
		{
			continue;
		}
		// Shots may come before or after this tick, so the first frame always shows the full flash.
		const bool bFirst = Now.Age <= 0.0;
		Now.Age += FMath::Max(DeltaSeconds, 1.0e-4);
		bFlame |= Now.bMuzzle && (bFirst || Now.Age < PeakEffectLimits::FlameSeconds);
		if (!bFirst && Now.Age > PeakEffectLimits::GlintSeconds)
		{
			Now.Brightness = 0.0f;
			GlintLights[Index]->SetVisibility(false);
		}
		else if (!bFirst)
		{
			GlintLights[Index]->SetIntensity(Now.Brightness * static_cast<float>(FMath::Exp(-Now.Age / 0.018)));
		}
	}
	if (bFlameShown && !bFlame)
	{
		bFlameShown = false;
		TArray<FTransform> Nothing;
		Nothing.Init(PeakEffectLimits::Hidden, PeakEffectLimits::Glints * 2); // all but the two that hold the box open
		for (UInstancedStaticMeshComponent* Mesh : {MuzzleFire.Get(), MuzzleStar.Get()})
		{
			if (Mesh->GetInstanceCount() > Nothing.Num())
			{
				PeakEffectLimits::Move(Mesh, Nothing);
			}
		}
	}
}

void APeakEffects::AnimatePuffs(double DeltaSeconds)
{
	for (int32 Kind = 0; Kind < PuffMeshes.Num(); ++Kind)
	{
		const bool bAny = Puffs[Kind].ContainsByPredicate([](const FPuff& P) { return P.Age < P.Seconds; });
		if (!bAny && !bPuffsShown[Kind])
		{
			continue;
		}
		bPuffsShown[Kind] = bAny; // one more pass after the last one hides it
		TArray<FTransform> Balls;
		for (FPuff& P : Puffs[Kind])
		{
			P.Age += DeltaSeconds;
			if (P.Age >= P.Seconds)
			{
				Balls.Add(PeakEffectLimits::Hidden);
				continue;
			}
			P.Velocity *= FMath::Exp(-(Kind == 0 ? 5.0 : Kind == 1 ? 1.2 : 9.0) * DeltaSeconds);
			P.Position += P.Velocity * DeltaSeconds;
			// All share one material, so instead of fading they shrink away at the end.
			const double Left = 1.0 - P.Age / P.Seconds;
			const double Radius = (P.Size + P.Growth * P.Age) * FMath::Sqrt(FMath::Min(1.0, 2.5 * Left));
			Balls.Add(FTransform(FQuat::Identity, P.Position, Kind != 1 ? FVector(Radius / 50.0) : FVector(Radius, Radius, Radius * 2.2) / 50.0));
		}
		PeakEffectLimits::Move(PuffMeshes[Kind], Balls);
	}
}

void APeakEffects::AnimateBits(double DeltaSeconds)
{
	const bool bAnyParticle = Particles.ContainsByPredicate([](const FParticle& P) { return P.Life > 0.0; });
	if (!bAnyParticle && !bParticlesShown)
	{
		return; // most of the time nothing is in the air
	}
	bParticlesShown = bAnyParticle; // one more pass after the last one hides it
	// A moved mesh is made anew for the renderer, so only those with something in the air are touched, and once more to clear them.
	constexpr int32 KindCount = static_cast<int32>(EBit::Count);
	TArray<FTransform> Shown[KindCount];
	bool bDrawn[KindCount] = {};
	for (int32 Kind = 0; Kind < KindCount; ++Kind)
	{
		if (bKindShown[Kind])
		{
			Shown[Kind].Init(PeakEffectLimits::Hidden, Particles.Num());
		}
	}
	for (int32 Index = 0; Index < Particles.Num(); ++Index)
	{
		FParticle& P = Particles[Index];
		if (P.Life <= 0.0)
		{
			continue;
		}
		P.Life -= DeltaSeconds;
		P.Velocity.Z -= 980.665 * DeltaSeconds;
		if (P.Kind != EBit::Blood)
		{
			P.Velocity *= FMath::Exp(-3.0 * DeltaSeconds);
		}
		const FVector Next = P.Position + P.Velocity * DeltaSeconds;
		FHitResult Hit;
		if (P.Kind == EBit::Blood && GetWorld()->LineTraceSingleByChannel(Hit, P.Position, Next, ECC_Visibility))
		{
			P.Life = 0.0;
			Stamp(BloodStains, NextStain, PeakEffectLimits::Stains, Hit.ImpactPoint, Hit.ImpactNormal, P.Size * FMath::FRandRange(2.0, 4.5));
			continue;
		}
		P.Position = Next;
		const int32 Sort = static_cast<int32>(P.Kind);
		bDrawn[Sort] = true;
		if (Shown[Sort].IsEmpty())
		{
			Shown[Sort].Init(PeakEffectLimits::Hidden, Particles.Num());
		}
		FTransform& Place = Shown[Sort][Index];
		if (P.Kind == EBit::Blood)
		{
			// Fast drops are drawn out along their way.
			const double Long = 1.0 + FMath::Min(P.Velocity.Size() / 160.0, 3.5);
			Place = FTransform(FRotationMatrix::MakeFromX(P.Velocity).ToQuat(), Next, FVector(Long, 0.75, 0.75) * P.Size / 60.0);
		}
		else if (P.Kind == EBit::Spark)
		{
			// Drawn as long as it flies in a sixtieth of a second, as an eye would see it.
			const double Thin = 0.004 * FMath::Min(1.0, P.Life * 8.0) * P.Size;
			Place = FTransform(FRotationMatrix::MakeFromX(P.Velocity).ToQuat(), Next, FVector(0.02 + P.Velocity.Size() / 6000.0, Thin, Thin));
		}
		else
		{
			// Flat, long or blocky, and tumbling. The slot in the array serves as chance.
			const FVector Shape = P.Kind == EBit::Splinter ? FVector(2.4, 0.35, 0.3) : P.Kind == EBit::Shard ? FVector(1.3, 0.9, 0.1) : FVector(1.0, 0.7, 0.55);
			const FQuat Tumble = FQuat(FVector::UpVector, Index * 1.7 + P.Life * 9.0) * FQuat(FVector::ForwardVector, Index * 2.3 + P.Life * 13.0);
			Place = FTransform(Tumble, Next, Shape * P.Size / 100.0);
		}
	}
	for (int32 Kind = 0; Kind < Bits.Num(); ++Kind)
	{
		if (!Shown[Kind].IsEmpty())
		{
			PeakEffectLimits::Move(Bits[Kind], Shown[Kind]);
		}
		bKindShown[Kind] = bDrawn[Kind];
	}
}
