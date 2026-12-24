#include "PeakEffects.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "PeakTypes.h"
#include "UObject/ConstructorHelpers.h"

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
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const FVector Eye = Player && Player->PlayerCameraManager ? Player->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	TArray<int32> Nearest;
	for (int32 Index = 0; Index < Fires.Num(); ++Index)
	{
		if (Fires[Index].Radius < PeakEffectLimits::BigFire)
		{
			Nearest.Add(Index);
		}
	}
	Nearest.Sort([this, &Eye](int32 A, int32 B) { return FVector::DistSquared(Fires[A].At, Eye) < FVector::DistSquared(Fires[B].At, Eye); });
	Nearest.SetNum(FMath::Min(Nearest.Num(), PeakEffectLimits::FireLights));

	TArray<FTransform> Tongues, Puffs;
	for (int32 Index = 0; Index < Fires.Num(); ++Index)
	{
		const FFire& Fire = Fires[Index];
		const bool bBig = Fire.Radius >= PeakEffectLimits::BigFire;
		FireLights[Index]->SetVisibility(bBig || Nearest.Contains(Index));
		if (!bBig && FVector::DistSquared(Fire.At, Eye) > FMath::Square(PeakEffectLimits::FireSight))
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
		const double Flicker = 0.8 + 0.13 * FMath::Sin(Now * 11.0 + Fire.Seed) + 0.09 * FMath::Sin(Now * 23.7 + Fire.Seed * 2.0);
		FireLights[Index]->SetIntensity(Fire.Brightness * static_cast<float>(Flicker));
	}
	Flames->BatchUpdateInstancesTransforms(0, Tongues, true, true, true);
	Smoke->BatchUpdateInstancesTransforms(0, Puffs, true, true, true);
}

void APeakEffects::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AnimateFires();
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
