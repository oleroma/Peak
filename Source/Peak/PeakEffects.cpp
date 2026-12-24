#include "PeakEffects.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "PeakCity.h"
#include "PeakGameMode.h"
#include "PeakTypes.h"
#include "UObject/ConstructorHelpers.h"

static TAutoConsoleVariable<int32> CVarPeakDrift(TEXT("peak.Drift"), 1, TEXT("0 turns off paper, ash and sparks at the holes in the facades."));

namespace PeakEffectLimits
{
constexpr int32 Particles = 400;
constexpr int32 Stains = 1500;
constexpr int32 Holes = 800;
constexpr int32 Tracers = 128;
constexpr int32 FlamesPerFire = 9;
constexpr int32 PuffsPerFire = 9;
constexpr int32 FireLights = 8;          // small fires that really light their surroundings
constexpr double FireSight = 6000.0;     // small fires further away than this rest
constexpr double BigFire = 250.0;        // these are landmarks and never rest
constexpr int32 OpenHoles = 5;           // the nearest ones have something blowing in
constexpr int32 PapersPerHole = 5;
constexpr int32 AshPerHole = 16;
constexpr double HoleSight = 3200.0;
constexpr int32 LiveWires = 3;
constexpr int32 SparksPerWire = 9;
constexpr double WireSight = 2400.0;
constexpr double WireLength = 95.0;
const FTransform Hidden(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
}

APeakEffects::APeakEffects()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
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
	BloodDrops = MakeMesh(TEXT("BloodDrops"), Sphere.Object);
	DustGrains = MakeMesh(TEXT("DustGrains"), Sphere.Object);
	BloodStains = MakeMesh(TEXT("BloodStains"), Cylinder.Object);
	BulletHoles = MakeMesh(TEXT("BulletHoles"), Cylinder.Object);
	TracerLines = MakeMesh(TEXT("TracerLines"), Cylinder.Object);
	Flames = MakeMesh(TEXT("Flames"), Sphere.Object);
	Smoke = MakeMesh(TEXT("Smoke"), Sphere.Object);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Paper = MakeMesh(TEXT("Paper"), Cube.Object);
	Ash = MakeMesh(TEXT("Ash"), Cube.Object);
	Wires = MakeMesh(TEXT("Wires"), Cube.Object);
	Sparks = MakeMesh(TEXT("Sparks"), Cube.Object);
	SparkLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("SparkLight"));
	SparkLight->SetupAttachment(RootComponent);
	SparkLight->SetMobility(EComponentMobility::Movable);
	SparkLight->SetCastShadows(false);
	SparkLight->SetIntensityUnits(ELightUnits::Candelas);
	SparkLight->SetLightColor(FLinearColor(0.75f, 0.87f, 1.0f));
	SparkLight->SetAttenuationRadius(700.0f);
	SparkLight->SetVisibility(false);
}

void APeakEffects::BeginPlay()
{
	Super::BeginPlay();
	const FLinearColor Blood(0.11f, 0.003f, 0.002f);
	BloodDrops->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Blood"), Blood));
	BloodStains->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Blood"), Blood));
	DustGrains->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Surface"), FLinearColor(0.45f, 0.42f, 0.37f)));
	BulletHoles->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Surface"), FLinearColor(0.02f, 0.02f, 0.02f)));
	TracerLines->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Glow"), FLinearColor(40.0f, 18.0f, 5.0f)));

	Flames->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Fire"), FLinearColor(2.6f, 0.8f, 0.12f)));
	Smoke->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Smoke"), FLinearColor(0.02f, 0.022f, 0.022f)));

	Particles.SetNum(PeakEffectLimits::Particles);
	TArray<FTransform> Hidden;
	Hidden.Init(PeakEffectLimits::Hidden, PeakEffectLimits::Particles);
	BloodDrops->AddInstances(Hidden, false, true);
	DustGrains->AddInstances(Hidden, false, true);
	Hidden.SetNum(PeakEffectLimits::Tracers);
	TracerLines->AddInstances(Hidden, false, true);
	HangWires();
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
	TArray<FTransform> Sheets, Flakes, Bright;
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
			Sheets.Add(Place(Hole, PeakCore::PaperDrift(Seed, Age), FVector(21.0, 29.7, 0.15)));
		}
		for (int32 Slot = 0; Slot < PeakEffectLimits::AshPerHole; ++Slot)
		{
			const double Age = Life(11.0, Hole.Seed + 5.0, Slot, Seed);
			Flakes.Add(Place(Hole, PeakCore::DustDrift(Seed, Age), FVector(1.1, 0.9, 0.25)));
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

	const auto Show = [](UInstancedStaticMeshComponent* Mesh, TArray<FTransform>& Shown)
	{
		while (Shown.Num() < Mesh->GetInstanceCount())
		{
			Shown.Add(PeakEffectLimits::Hidden);
		}
		Mesh->BatchUpdateInstancesTransforms(0, Shown, true, true, true);
	};
	Show(Paper, Sheets);
	Show(Ash, Flakes);
	Show(Sparks, Bright);
}

void APeakEffects::Emit(const FVector& From, const FVector& Velocity, double Size, bool bBlood)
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
	P.Life = bBlood ? 4.0 : 0.7;
	P.bBlood = bBlood;
}

void APeakEffects::SprayBlood(const FVector& From, const FVector& Direction, int32 Count, double Speed)
{
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Emit(From, FMath::VRandCone(Direction, 0.45f) * Speed * FMath::FRandRange(0.3, 1.0), FMath::FRandRange(0.5, 1.6), true);
	}
}

void APeakEffects::DripBlood(const FVector& From, double VolumeMl)
{
	Emit(From, FVector(FMath::FRandRange(-20.0, 20.0), FMath::FRandRange(-20.0, 20.0), 0.0), 0.9 * FMath::Pow(FMath::Max(VolumeMl, 0.2), 0.5), true);
}

void APeakEffects::Dust(const FVector& At, const FVector& Normal)
{
	for (int32 Index = 0; Index < 7; ++Index)
	{
		Emit(At + Normal * 2.0, FMath::VRandCone(Normal, 0.7f) * FMath::FRandRange(80.0, 420.0), FMath::FRandRange(0.6, 2.2), false);
	}
}

void APeakEffects::BulletMark(const FVector& At, const FVector& Normal, double RadiusCm)
{
	Stamp(BulletHoles, NextHole, PeakEffectLimits::Holes, At, Normal, RadiusCm);
}

void APeakEffects::Stamp(UInstancedStaticMeshComponent* Mesh, int32& Next, int32 Limit, const FVector& At, const FVector& Normal, double RadiusCm)
{
	// A disc a millimetre thick. Each lies at a slightly different height so overlapping ones do not flicker.
	const double Lift = 0.05 + 0.0004 * (Next % 200);
	const FTransform Disc(FRotationMatrix::MakeFromZ(Normal).ToQuat(), At + Normal * Lift, FVector(RadiusCm / 50.0, RadiusCm / 50.0, 0.001));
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
	TArray<FTransform> Shown = Tracers;
	Shown.SetNum(FMath::Min(Shown.Num(), PeakEffectLimits::Tracers));
	while (Shown.Num() < PeakEffectLimits::Tracers)
	{
		Shown.Add(PeakEffectLimits::Hidden);
	}
	if (TracerLines->GetInstanceCount() == Shown.Num())
	{
		TracerLines->BatchUpdateInstancesTransforms(0, Shown, true, true, true);
	}
}

void APeakEffects::AddFire(const FVector& At, double RadiusCm, double SmokeHeightCm)
{
	FFire& Fire = Fires.AddDefaulted_GetRef();
	Fire.At = At;
	Fire.Radius = RadiusCm;
	Fire.SmokeHeight = SmokeHeightCm;
	Fire.Seed = Fires.Num() * 7.31;
	Fire.Brightness = static_cast<float>(FMath::Pow(RadiusCm / 50.0, 1.3) * 45.0); // candela

	UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
	Light->SetupAttachment(RootComponent);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetWorldLocation(At + FVector(0.0, 0.0, RadiusCm * 1.2));
	Light->SetCastShadows(false);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(Fire.Brightness);
	Light->SetLightColor(FLinearColor(1.0f, 0.36f, 0.08f));
	Light->SetAttenuationRadius(static_cast<float>(RadiusCm * 12.0));
	Light->RegisterComponent();
	FireLights.Add(Light);

	TArray<FTransform> Hidden;
	Hidden.Init(PeakEffectLimits::Hidden, PeakEffectLimits::FlamesPerFire);
	Flames->AddInstances(Hidden, false, true);
	Hidden.SetNum(PeakEffectLimits::PuffsPerFire);
	Smoke->AddInstances(Hidden, false, true);
}

void APeakEffects::SetFiresBurning(bool bBurning)
{
	bFiresBurn = bBurning;
	Flames->SetVisibility(bBurning);
	Smoke->SetVisibility(bBurning);
	for (const TObjectPtr<UPointLightComponent>& Light : FireLights)
	{
		Light->SetVisibility(bBurning); // the next frame picks the ones that stay on
	}
}

void APeakEffects::AnimateFires()
{
	if (Fires.IsEmpty() || !bFiresBurn)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector View = Eye();
	TArray<int32> Nearest;
	for (int32 Index = 0; Index < Fires.Num(); ++Index)
	{
		if (Fires[Index].Radius < PeakEffectLimits::BigFire)
		{
			Nearest.Add(Index);
		}
	}
	Nearest.Sort([this, &View](int32 A, int32 B) { return FVector::DistSquared(Fires[A].At, View) < FVector::DistSquared(Fires[B].At, View); });
	Nearest.SetNum(FMath::Min(Nearest.Num(), PeakEffectLimits::FireLights));

	TArray<FTransform> Tongues, Puffs;
	for (int32 Index = 0; Index < Fires.Num(); ++Index)
	{
		const FFire& Fire = Fires[Index];
		const bool bBig = Fire.Radius >= PeakEffectLimits::BigFire;
		FireLights[Index]->SetVisibility(bBig || Nearest.Contains(Index));
		if (!bBig && FVector::DistSquared(Fire.At, View) > FMath::Square(PeakEffectLimits::FireSight))
		{
			for (int32 Blob = 0; Blob < PeakEffectLimits::FlamesPerFire; ++Blob)
			{
				Tongues.Add(PeakEffectLimits::Hidden);
			}
			for (int32 Blob = 0; Blob < PeakEffectLimits::PuffsPerFire; ++Blob)
			{
				Puffs.Add(PeakEffectLimits::Hidden);
			}
			continue;
		}
		// Every blob repeats the same short life, each at its own moment, so nothing has to be stored.
		const auto Life = [&Fire, Now](int32 Blob, int32 Count, double Seconds, double& OutAge, double& OutSide)
		{
			const double Cycle = Now / Seconds + static_cast<double>(Blob) / Count + Fire.Seed;
			OutAge = FMath::Frac(Cycle);
			OutSide = FMath::Frac(FMath::Sin(FMath::Floor(Cycle) * 12.9898 + Blob * 78.233 + Fire.Seed) * 43758.5453) * 2.0 * UE_DOUBLE_PI;
		};
		for (int32 Blob = 0; Blob < PeakEffectLimits::FlamesPerFire; ++Blob)
		{
			double Age, Side;
			Life(Blob, PeakEffectLimits::FlamesPerFire, 0.9, Age, Side);
			const double Size = Fire.Radius * 0.85 * FMath::Sin(UE_DOUBLE_PI * FMath::Pow(Age, 0.6));
			const FVector At = Fire.At + FVector(FMath::Cos(Side), FMath::Sin(Side), 0.0) * Fire.Radius * 0.6 * (1.0 - Age) + FVector(0.0, 0.0, Fire.Radius * 2.6 * Age);
			Tongues.Add(FTransform(FQuat::Identity, At, FVector(Size, Size, Size * 1.9) / 100.0));
		}
		for (int32 Blob = 0; Blob < PeakEffectLimits::PuffsPerFire; ++Blob)
		{
			double Age, Side;
			Life(Blob, PeakEffectLimits::PuffsPerFire, 6.0 + Fire.SmokeHeight / 400.0, Age, Side);
			if (Fire.SmokeHeight <= 0.0)
			{
				Puffs.Add(PeakEffectLimits::Hidden);
				continue;
			}
			const double Size = FMath::Min(Fire.Radius, Fire.SmokeHeight) * (1.2 + 4.0 * Age) * FMath::Min(1.0, 6.0 * FMath::Min(Age, 1.0 - Age));
			const FVector Drift(0.25 * Fire.SmokeHeight * Age * Age, 0.0, Fire.Radius * 1.5 + Fire.SmokeHeight * Age);
			Puffs.Add(FTransform(FQuat::Identity, Fire.At + Drift + FVector(FMath::Cos(Side), FMath::Sin(Side), 0.0) * Fire.Radius * Age, FVector(Size / 100.0)));
		}
		FireLights[Index]->SetIntensity(Fire.Brightness * static_cast<float>(PeakCore::FireFlicker(Fire.Seed, Now)));
	}
	Flames->BatchUpdateInstancesTransforms(0, Tongues, true, true, true);
	Smoke->BatchUpdateInstancesTransforms(0, Puffs, true, true, true);
}

void APeakEffects::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AnimateFires();
	AnimateHoles();
	const bool bAnyParticle = Particles.ContainsByPredicate([](const FParticle& P) { return P.Life > 0.0; });
	if (!bAnyParticle && !bParticlesShown)
	{
		return; // most of the time nothing is in the air
	}
	bParticlesShown = bAnyParticle; // one more pass after the last one hides it
	TArray<FTransform> Blood, Dirt;
	Blood.Init(PeakEffectLimits::Hidden, Particles.Num());
	Dirt.Init(PeakEffectLimits::Hidden, Particles.Num());
	for (int32 Index = 0; Index < Particles.Num(); ++Index)
	{
		FParticle& P = Particles[Index];
		if (P.Life <= 0.0)
		{
			continue;
		}
		P.Life -= DeltaSeconds;
		P.Velocity.Z -= 980.665 * DeltaSeconds;
		if (!P.bBlood)
		{
			P.Velocity *= FMath::Exp(-3.0 * DeltaSeconds);
		}
		const FVector Next = P.Position + P.Velocity * DeltaSeconds;
		FHitResult Hit;
		if (P.bBlood && GetWorld()->LineTraceSingleByChannel(Hit, P.Position, Next, ECC_Visibility))
		{
			P.Life = 0.0;
			Stamp(BloodStains, NextStain, PeakEffectLimits::Stains, Hit.ImpactPoint, Hit.ImpactNormal, P.Size * FMath::FRandRange(2.0, 4.5));
			continue;
		}
		P.Position = Next;
		(P.bBlood ? Blood : Dirt)[Index] = FTransform(FQuat::Identity, Next, FVector(P.Size / 50.0));
	}
	BloodDrops->BatchUpdateInstancesTransforms(0, Blood, true, true, true);
	DustGrains->BatchUpdateInstancesTransforms(0, Dirt, true, true, true);
}
