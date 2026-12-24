#include "PeakEffects.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "PeakTypes.h"
#include "UObject/ConstructorHelpers.h"

namespace PeakEffectLimits
{
constexpr int32 Particles = 400;
constexpr int32 Stains = 1500;
constexpr int32 Holes = 800;
constexpr int32 Tracers = 128;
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

void APeakEffects::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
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
