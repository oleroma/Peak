#include "PeakCity.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Core/Bars.h"
#include "Core/EdgeCover.h"
#include "Core/Fires.h"
#include "Core/Skyline.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "PeakAssets.h"
#include "PeakOutdoor.h"
#include "PeakProps.h"
#include "PeakSkyline.h"
#include "PeakTypes.h"
#include "UObject/ConstructorHelpers.h"

using namespace PeakCore;

namespace PeakCityMeshes
{
constexpr int32 Kinds = static_cast<int32>(Surface::Count);
constexpr int32 Moments = static_cast<int32>(Moment::Count);
static Surface KindOf(int32 Mesh) { return static_cast<Surface>(Mesh % Kinds); }
static Moment MomentOf(int32 Mesh) { return static_cast<Moment>(Mesh / Kinds % Moments); }
constexpr int32 PerLayer = Kinds * Moments;
/** Every surface has four meshes: its usual finish, another one such as floorboards, the boxes of furniture, cars and rubble, which are solid but drawn by APeakProps, and the rods among those, which nobody gets caught on. */
constexpr int32 OtherFinish = PerLayer, Dressed = PerLayer * 2, Rods = PerLayer * 3, AllMeshes = PerLayer * 4;
static bool IsDressed(int32 Mesh) { return Mesh >= Dressed; }
constexpr double SagSight = 3000.0;     // lamps this near dim when a blast far away shakes the mains
constexpr double FlickerSight = 6000.0; // beyond this a lamp keeps the state it had
}

APeakCity::APeakCity()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
	static const TCHAR* const Names[] = {
		TEXT("Concrete"), TEXT("DarkConcrete"), TEXT("Drywall"), TEXT("Glass"), TEXT("Steel"), TEXT("Asphalt"), TEXT("Wood"), TEXT("Rubble"), TEXT("Light"),
		TEXT("Fabric"), TEXT("White"), TEXT("WarmLight"), TEXT("Ember"), TEXT("TileFloor"), TEXT("Carpet"), TEXT("WarmCarpet")};
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(Surface::Count), "one name per surface");
	CedarRoot = CreateDefaultSubobject<USceneComponent>(TEXT("CedarRoot"));
	CedarRoot->SetupAttachment(RootComponent);
	CedarRoot->SetMobility(EComponentMobility::Movable);
	static const TCHAR* const Prefixes[] = {TEXT(""), TEXT("Before"), TEXT("After")};
	static_assert(UE_ARRAY_COUNT(Prefixes) == static_cast<int32>(Moment::Count), "one prefix per moment");
	static const TCHAR* const LayerNames[] = {TEXT(""), TEXT("Other"), TEXT("Dressed"), TEXT("Rods")};
	for (int32 Index = 0; Index < PeakCityMeshes::AllMeshes; ++Index)
	{
		const bool bCedar = PeakCityMeshes::MomentOf(Index) == Moment::Before;
		const FString Name = FString(LayerNames[Index / PeakCityMeshes::PerLayer]) + Prefixes[Index / PeakCityMeshes::Kinds % PeakCityMeshes::Moments] + Names[Index % PeakCityMeshes::Kinds];
		UInstancedStaticMeshComponent* Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(*Name);
		Mesh->SetupAttachment(bCedar ? CedarRoot.Get() : RootComponent.Get());
		// Panes are removed one by one when they break and faulty lamps switch, everything else never changes.
		const Surface Kind = PeakCityMeshes::KindOf(Index);
		const bool bChanges = bCedar || Kind == Surface::Glass || Kind == Surface::Light;
		Mesh->SetMobility(bChanges ? EComponentMobility::Movable : EComponentMobility::Static);
		Mesh->SetStaticMesh(Cube.Object);
		Mesh->SetCollisionProfileName(TEXT("BlockAll"));
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetCanEverAffectNavigation(false); // the bots have their own nodes in CityLayout
		if (Index >= PeakCityMeshes::Rods)
		{
			Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		}
		Mesh->SetCastShadow(Kind != Surface::Glass && Kind != Surface::Light && Kind != Surface::WarmLight && Kind != Surface::Ember
			&& Kind < Surface::TileFloor && !PeakCityMeshes::IsDressed(Index)); // what lies flat on a floor throws none
		Surfaces.Add(Mesh);
	}
}

void APeakCity::Build()
{
	City = MakeUnique<CityLayout>();

	// The second material stands in when init_unreal.py has not made the first yet.
	struct FLook { const TCHAR* Material; const TCHAR* Spare; FLinearColor Color; float Roughness; float Metallic; };
	static const FLook Looks[] = {
		{TEXT("M_Concrete"), TEXT("M_Surface"), FLinearColor(0.36f, 0.34f, 0.31f), 0.9f, 0.0f},
		{TEXT("M_Concrete"), TEXT("M_Surface"), FLinearColor(0.16f, 0.155f, 0.15f), 0.9f, 0.0f},
		{TEXT("M_Plaster"), TEXT("M_Surface"), FLinearColor(0.5f, 0.475f, 0.415f), 0.95f, 0.0f},
		{TEXT("M_Glass"), TEXT("M_Glass"), FLinearColor(0.32f, 0.45f, 0.47f), 0.06f, 0.0f},
		{TEXT("M_Metal"), TEXT("M_Surface"), FLinearColor(0.13f, 0.14f, 0.16f), 0.45f, 0.8f},
		{TEXT("M_Surface"), TEXT("M_Surface"), FLinearColor(0.045f, 0.045f, 0.05f), 0.85f, 0.0f},
		{TEXT("M_Wood"), TEXT("M_Surface"), FLinearColor(0.23f, 0.12f, 0.055f), 0.7f, 0.0f},
		{TEXT("M_Surface"), TEXT("M_Surface"), FLinearColor(0.24f, 0.22f, 0.195f), 1.0f, 0.0f},
		{TEXT("M_LitPane"), TEXT("M_Glow"), FLinearColor(1.5f, 1.25f, 0.9f), 1.0f, 0.0f},
		{TEXT("M_Fabric"), TEXT("M_Surface"), FLinearColor(0.17f, 0.07f, 0.06f), 1.0f, 0.0f},
		{TEXT("M_Plaster"), TEXT("M_Surface"), FLinearColor(0.455f, 0.446f, 0.429f), 0.4f, 0.0f},
		{TEXT("M_LitPane"), TEXT("M_Glow"), FLinearColor(1.7f, 0.85f, 0.3f), 1.0f, 0.0f},
		{TEXT("M_Glow"), TEXT("M_Glow"), FLinearColor(2.0f, 0.35f, 0.04f), 1.0f, 0.0f},
		{TEXT("M_Tiles"), TEXT("M_Surface"), FLinearColor(0.33f, 0.31f, 0.275f), 0.34f, 0.0f},
		{TEXT("M_Fabric"), TEXT("M_Surface"), FLinearColor(0.07f, 0.08f, 0.092f), 1.0f, 0.0f},
		{TEXT("M_Fabric"), TEXT("M_Surface"), FLinearColor(0.135f, 0.1f, 0.07f), 1.0f, 0.0f}};
	static_assert(UE_ARRAY_COUNT(Looks) == static_cast<int32>(Surface::Count), "one look per surface");

	// The real material for each, by its name in Assets/manifest/surfaces.json, with its usual finish and with the other one.
	// The street keeps its own, for the puddles, and so do tiled floors, for the joints.
	static const TCHAR* const Real[] = {
		TEXT("Concrete"), TEXT("DarkConcrete"), TEXT("Plaster"), nullptr, TEXT("Steel"), nullptr, TEXT("Wood"), TEXT("Rubble"), nullptr, TEXT("Fabric"), TEXT("White"), nullptr, nullptr,
		nullptr, TEXT("OfficeCarpet"), TEXT("Carpet")};
	static const TCHAR* const RealOther[] = {
		TEXT("Concrete"), TEXT("OfficeCarpet"), TEXT("FloorTiles"), nullptr, TEXT("Steel"), TEXT("BlackPlastic"), TEXT("WoodFloor"), TEXT("Wool"), nullptr, TEXT("Carpet"), TEXT("White"), nullptr, nullptr,
		nullptr, TEXT("OfficeCarpet"), TEXT("Carpet")};
	static_assert(UE_ARRAY_COUNT(Real) == static_cast<int32>(Surface::Count) && UE_ARRAY_COUNT(RealOther) == static_cast<int32>(Surface::Count), "one per surface");

	TArray<TArray<FTransform>> Instances;
	TArray<TArray<float>> Edges; // six numbers per instance for the real materials
	const EdgeCover Cover(City->Blocks);
	Instances.SetNum(Surfaces.Num());
	Edges.SetNum(Surfaces.Num());
	CedarRoot->SetWorldLocation(Peak::ToUnreal(City->Places.CedarPivot));
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Props = GetWorld()->SpawnActor<APeakProps>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	const bool bModels = Props && Props->Build(*City);
	for (const Block& B : City->Blocks)
	{
		FTransform Transform = Peak::ToUnreal(B.Box);
		Transform.SetScale3D(Peak::ToUnreal(B.Half) / 50.0); // the engine cube is 100 wide
		const int32 Layer = bModels && GivesWay(B) ? PeakCityMeshes::Rods : bModels && B.Prop >= 0 ? PeakCityMeshes::Dressed : HasOtherFinish(B) ? PeakCityMeshes::OtherFinish : 0;
		const int32 Mesh = Layer + static_cast<int32>(B.When) * PeakCityMeshes::Kinds + static_cast<int32>(B.Material);
		Instances[Mesh].Add(Transform);
		const EdgeData Edge = Cover.Look(B);
		Edges[Mesh].Append({static_cast<float>(Edge.Open), static_cast<float>(Edge.Corners[0]), static_cast<float>(Edge.Corners[1]),
			static_cast<float>(Edge.Centre.x), static_cast<float>(Edge.Centre.y), static_cast<float>(Edge.Centre.z)});
	}
	for (int32 Index = 0; Index < Surfaces.Num(); ++Index)
	{
		const FLook& Look = Looks[Index % PeakCityMeshes::Kinds];
		UMaterialInstanceDynamic* Material = Peak::MakeMaterial(this, APeakSkyline::HasMaterial(Look.Material) ? Look.Material : Look.Spare, Look.Color);
		if (Material)
		{
			Material->SetScalarParameterValue(TEXT("Roughness"), Look.Roughness);
			Material->SetScalarParameterValue(TEXT("Metallic"), Look.Metallic);
			// Rain lies in the street. Indoors people lived a few minutes ago, and their floors are dry.
			const Surface Kind = PeakCityMeshes::KindOf(Index);
			Material->SetScalarParameterValue(TEXT("Wet"), Kind == Surface::Asphalt || Kind == Surface::Rubble ? 1.0f : 0.0f);
			if (Kind >= Surface::TileFloor)
			{
				Material->SetScalarParameterValue(TEXT("Dust"), 0.25f); // somebody cleaned here this morning
			}
			Surfaces[Index]->SetMaterial(0, Material);
			if (Kind == Surface::Light || Kind == Surface::WarmLight)
			{
				LitLooks.Add(Material);
				LitColors.Add(Look.Color);
			}
		}
		Surfaces[Index]->AddInstances(Instances[Index], false, true);
		const TCHAR* RealName = PeakCityMeshes::IsDressed(Index) ? nullptr : (Index < PeakCityMeshes::OtherFinish ? Real : RealOther)[Index % PeakCityMeshes::Kinds];
		if (UMaterialInterface* RealMaterial = RealName ? PeakAssets::Surface(FString(TEXT("Surfaces/")) + RealName) : nullptr)
		{
			Surfaces[Index]->SetMaterial(0, RealMaterial);
			Surfaces[Index]->SetNumCustomDataFloats(6);
			for (int32 Item = 0; Item < Instances[Index].Num(); ++Item)
			{
				Surfaces[Index]->SetCustomData(Item, MakeArrayView(&Edges[Index][Item * 6], 6), false);
			}
			Surfaces[Index]->MarkRenderStateDirty();
		}
	}
	for (int32 Index = 0; Index < Surfaces.Num(); ++Index)
	{
		// What is drawn as a model is lit by its shade alone, as it was when it was a box.
		if (PeakCityMeshes::KindOf(Index) == Surface::Light)
		{
			AddLamps(Index, Instances[Index], true);
		}
		else if (PeakCityMeshes::KindOf(Index) == Surface::WarmLight)
		{
			AddLamps(Index, Instances[Index], false);
		}
	}
	Outdoor = GetWorld()->SpawnActor<APeakOutdoor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Outdoor)
	{
		Outdoor->Build(*City);
	}
	for (const Block& B : City->Fences) // only people stop here, bullets and glances pass
	{
		UBoxComponent* Fence = NewObject<UBoxComponent>(this);
		Fence->SetupAttachment(RootComponent);
		Fence->SetMobility(EComponentMobility::Static);
		Fence->SetWorldTransform(Peak::ToUnreal(B.Box));
		Fence->SetBoxExtent(Peak::ToUnreal(B.Half), false);
		Fence->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Fence->SetCollisionObjectType(ECC_WorldStatic);
		Fence->SetCollisionResponseToAllChannels(ECR_Ignore);
		Fence->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Fence->SetGenerateOverlapEvents(false);
		Fence->SetCanEverAffectNavigation(false);
		Fence->RegisterComponent();
	}
	Horizon = GetWorld()->SpawnActor<APeakSkyline>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Horizon)
	{
		Horizon->Build(*City);
	}
	Refresh();
}

bool APeakCity::IsPresent(int32 Mesh) const
{
	const Moment When = PeakCityMeshes::MomentOf(Mesh);
	return When == Moment::Always || (When == Moment::After) == bAfterBlast;
}

void APeakCity::Refresh()
{
	for (int32 Index = 0; Index < Surfaces.Num(); ++Index)
	{
		const Surface Kind = PeakCityMeshes::KindOf(Index);
		const bool bLamp = Kind == Surface::Light || Kind == Surface::WarmLight;
		Surfaces[Index]->SetVisibility(IsPresent(Index) && (bPower || !bLamp) && !PeakCityMeshes::IsDressed(Index));
		Surfaces[Index]->SetCollisionEnabled(IsPresent(Index) ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	if (Props)
	{
		Props->SetAfterBlast(bAfterBlast);
		Props->SetPower(bPower);
	}
	for (int32 Index = 0; Index < Lamps.Num(); ++Index)
	{
		Lamps[Index]->SetVisibility(bPower && IsPresent(LampMeshes[Index]));
	}
	for (const FFaultyLamp& Lamp : FaultyLamps)
	{
		Lamps[Lamp.Lamp]->SetVisibility(bPower && Lamp.Level > 0.0f && IsPresent(Lamp.Mesh));
	}
}

void APeakCity::SetAfterBlast(bool bAfter)
{
	bAfterBlast = bAfter;
	Refresh();
	if (Horizon)
	{
		Horizon->SetAfterBlast(bAfter);
	}
}

void APeakCity::SetPower(bool bOn)
{
	bPower = bOn;
	Refresh();
	if (Horizon)
	{
		Horizon->SetPower(bOn);
	}
}

void APeakCity::SetCedarTilt(double Degrees)
{
	CedarRoot->SetWorldRotation(FRotator(-Degrees, 0.0, 0.0)); // the top goes east
}

void APeakCity::AddLamps(int32 Mesh, const TArray<FTransform>& Instances, bool bCanFail)
{
	FRandomStream Random(11);
	for (int32 Index = 0; Index < Instances.Num(); ++Index)
	{
		const FTransform& Tube = Instances[Index];
		const FVector Size = Tube.GetScale3D();
		if (Size.Z > 0.15 || FMath::Min(Size.X, Size.Y) < 0.25)
		{
			continue;
		}
		USpotLightComponent* Lamp = NewObject<USpotLightComponent>(this);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetMobility(EComponentMobility::Movable);
		// No shadows, so the cone ends at the floor instead of lighting the storey below.
		const FVector Down = -Tube.GetRotation().GetUpVector();
		Lamp->SetWorldLocationAndRotation(Tube.GetLocation() + Down * 8.0, Down.Rotation());
		Lamp->SetCastShadows(false);
		// Not by the square of the distance: next to a wall that burns the picture out, and the floor stays dark.
		Lamp->SetUseInverseSquaredFalloff(false);
		// Rooms, the street and what stands in it each have their own brightness.
		const LampLook& Shine = LookOfLamp(*City, Peak::ToCore(Tube.GetLocation()), Peak::ToCore(Tube.GetRotation().GetUpVector()));
		Lamp->SetLightFalloffExponent(static_cast<float>(Shine.Falloff));
		Lamp->SetIntensity(static_cast<float>(Shine.Brightness));
		const bool bCosy = !bCanFail && Shine.Falloff < 1.5; // the lamps of flats and hotels
		Lamp->SetLightColor(bCosy ? FLinearColor(1.0f, 0.6f, 0.28f) : FLinearColor(static_cast<float>(Shine.Colour.x), static_cast<float>(Shine.Colour.y), static_cast<float>(Shine.Colour.z)));
		Lamp->SetAttenuationRadius(static_cast<float>(Shine.Reach));
		Lamp->SetInnerConeAngle(static_cast<float>(LampInnerDeg));
		Lamp->SetOuterConeAngle(static_cast<float>(LampOuterDeg));
		Lamp->SetSpecularScale(0.3f);
		Lamp->MaxDrawDistance = 9000.0f; // from the far side of the plot the glowing tube is enough
		Lamp->MaxDistanceFadeRange = 1500.0f;
		Lamp->RegisterComponent();
		Lamps.Add(Lamp);
		LampMeshes.Add(Mesh);
		LampBrightness.Add(static_cast<float>(Shine.Brightness));

		// Most lamps in the leaning tower are failing, few in the standing ones.
		const bool bTilted = Tube.GetRotation().GetUpVector().Z < 0.99;
		const float Luck = Random.FRand();
		const double Seed = Random.FRandRange(0.0f, 50.0f);
		LampFault Fault = bTilted
			? (Luck < 0.15f ? LampFault::Dead : Luck < 0.3f ? LampFault::Dying : Luck < 0.55f ? LampFault::Stutter : Luck < 0.65f ? LampFault::Buzzing : LampFault::None)
			: (Luck < 0.04f ? LampFault::Dead : Luck < 0.07f ? LampFault::Dying : Luck < 0.13f ? LampFault::Stutter : Luck < 0.17f ? LampFault::Buzzing : LampFault::None);
		// The story was lit by hand: around the guard, and wherever somebody set up lamps after the blast, they work.
		const bool bNeeded = PeakCityMeshes::MomentOf(Mesh) != Moment::Always || FVector::Dist(Tube.GetLocation(), Peak::ToUnreal(City->Places.Guard)) < 1500.0;
		if (bNeeded && (Fault == LampFault::Dead || Fault == LampFault::Dying))
		{
			Fault = LampFault::Stutter;
		}
		if (bCanFail && Fault != LampFault::None)
		{
			FFaultyLamp& Faulty = FaultyLamps.AddDefaulted_GetRef();
			Faulty.Mesh = Mesh;
			Faulty.Index = Index;
			Faulty.Lamp = Lamps.Num() - 1;
			Faulty.Tube = Tube;
			Faulty.Fault = Fault;
			Faulty.Seed = Seed;
			Faulty.Brightness = static_cast<float>(Shine.Brightness);
		}
	}
}

void APeakCity::DimLamps(float Power, const FVector& Eye)
{
	if (FMath::IsNearlyEqual(Power, ShownPower, 0.01f) && (Power < 1.0f || ShownPower >= 1.0f))
	{
		return; // nearly always
	}
	ShownPower = Power;
	TMap<int32, float> Levels;
	for (const FFaultyLamp& Lamp : FaultyLamps)
	{
		Levels.Add(Lamp.Lamp, Lamp.Level);
	}
	for (int32 Index = 0; Index < Lamps.Num(); ++Index)
	{
		// Those further away only show their tubes, which all dim together.
		const bool bNear = FVector::DistSquared(Lamps[Index]->GetComponentLocation(), Eye) < FMath::Square(PeakCityMeshes::SagSight);
		if (Power < 1.0f ? bNear : Dimmed.Contains(Index))
		{
			const float* Level = Levels.Find(Index);
			Lamps[Index]->SetIntensity(LampBrightness[Index] * (Level ? *Level : 1.0f) * Power);
			Dimmed.Add(Index);
		}
	}
	if (Power >= 1.0f)
	{
		Dimmed.Reset();
	}
	for (int32 Index = 0; Index < LitLooks.Num(); ++Index)
	{
		LitLooks[Index]->SetVectorParameterValue(TEXT("Color"), LitColors[Index] * Power);
	}
}

void APeakCity::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = GetWorld()->GetTimeSeconds();
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const FVector Eye = Player && Player->PlayerCameraManager ? Player->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	double Shock = 0.0;
	DimLamps(bAfterBlast ? static_cast<float>(PowerInTremor(TremorAge(Now, FlashSiteCount, Shock))) : 1.0f, Eye);
	if (!bPower)
	{
		return;
	}
	TArray<int32, TInlineAllocator<4>> Switched;
	for (FFaultyLamp& Lamp : FaultyLamps)
	{
		if (!IsPresent(Lamp.Mesh) || FVector::DistSquared(Lamp.Tube.GetLocation(), Eye) > FMath::Square(PeakCityMeshes::FlickerSight))
		{
			continue;
		}
		const float Level = static_cast<float>(LampLevel(Lamp.Fault, Lamp.Seed, Now));
		if (Level == Lamp.Level)
		{
			continue;
		}
		const bool bOn = Level > 0.0f, bWasOn = Lamp.Level > 0.0f;
		Lamp.Level = Level;
		if (bOn)
		{
			Lamps[Lamp.Lamp]->SetIntensity(Lamp.Brightness * Level * ShownPower);
		}
		if (bOn == bWasOn)
		{
			continue;
		}
		Lamps[Lamp.Lamp]->SetVisibility(bOn);
		FTransform Tube = Lamp.Tube;
		if (!bOn)
		{
			Tube.SetScale3D(FVector(1.0e-3));
		}
		Surfaces[Lamp.Mesh]->UpdateInstanceTransform(Lamp.Index, Tube, true, false, true);
		Switched.AddUnique(Lamp.Mesh);
	}
	for (const int32 Mesh : Switched)
	{
		Surfaces[Mesh]->MarkRenderStateDirty();
	}
}

bool APeakCity::Inspect(const FHitResult& Hit, const FVector& Direction, Surface& OutSurface, double& OutThicknessCm) const
{
	const int32 Index = Surfaces.IndexOfByPredicate(
		[&Hit](const TObjectPtr<UInstancedStaticMeshComponent>& Mesh) { return Mesh.Get() == Hit.GetComponent(); });
	FTransform Box;
	if (Index == INDEX_NONE || !Surfaces[Index]->GetInstanceTransform(Hit.Item, Box, true))
	{
		return false;
	}
	OutSurface = PeakCityMeshes::KindOf(Index);
	const FVector Half = Box.GetScale3D() * 50.0;
	const FVector Local = Box.GetRotation().UnrotateVector(Hit.ImpactPoint - Box.GetLocation());
	const FVector Ray = Box.GetRotation().UnrotateVector(Direction);
	double Exit = 1.0e6;
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		if (FMath::Abs(Ray[Axis]) > 1.0e-6)
		{
			const double Face = Ray[Axis] > 0.0 ? Half[Axis] : -Half[Axis];
			Exit = FMath::Min(Exit, (Face - Local[Axis]) / Ray[Axis]);
		}
	}
	OutThicknessCm = FMath::Max(Exit, 0.0);
	return true;
}

void APeakCity::Shatter(const FHitResult& Hit)
{
	for (int32 Index = static_cast<int32>(Surface::Glass); Index < Surfaces.Num(); Index += PeakCityMeshes::Kinds)
	{
		UInstancedStaticMeshComponent* Glass = Surfaces[Index];
		if (Hit.GetComponent() == Glass && Glass->IsValidInstance(Hit.Item))
		{
			FTransform Box;
			if (PeakCityMeshes::IsDressed(Index) && Props && Glass->GetInstanceTransform(Hit.Item, Box, true))
			{
				// The numbers of the instances change with every broken pane, their places do not.
				for (const Block& B : City->Blocks)
				{
					if (B.Prop >= 0 && B.Material == Surface::Glass && FVector::DistSquared(Peak::ToUnreal(B.Box.Origin), Box.GetLocation()) < 0.25)
					{
						Props->Break(B.Prop);
						break;
					}
				}
			}
			Glass->RemoveInstance(Hit.Item);
			return;
		}
	}
}
