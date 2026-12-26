#include "PeakCity.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Core/Bars.h"
#include "Core/EdgeCover.h"
#include "Core/Fires.h"
#include "Core/Hour.h"
#include "Core/Skyline.h"
#include "Core/Soil.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/Material.h"
#include "PeakAssets.h"
#include "PeakIndoors.h"
#include "PeakLift.h"
#include "PeakOutdoor.h"
#include "PeakProps.h"
#include "PeakQuality.h"
#include "PeakSky.h"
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
/** Every surface has five meshes: its usual finish, another one such as floorboards, the glowing panels that have a light of their own, the boxes of furniture, cars and rubble, which are solid but drawn by APeakProps, and the rods among those, which nobody gets caught on. */
constexpr int32 OtherFinish = PerLayer, Panels = PerLayer * 2, Dressed = PerLayer * 3, Rods = PerLayer * 4, AllMeshes = PerLayer * 5;
static bool IsDressed(int32 Mesh) { return Mesh >= Dressed; }
constexpr double SagSight = 3000.0;     // lamps this near dim when a blast far away shakes the mains
constexpr double WindowSight = 3200.0;  // the cold light of a window is not worth its price from further away
constexpr double FlickerSight = 6000.0; // beyond this a lamp keeps the state it had

/** How much soot the nearest fire has left on a pane, 0 to 1. It rises, so panes above a fire get more than those beside it. */
static float SootAt(const CityLayout& City, const FVector& Place)
{
	double Most = 0.0;
	for (const Fire& Flames : City.Fires)
	{
		FVector Away = Place - Peak::ToUnreal(Flames.Position);
		Away.Z *= Away.Z > 0.0 ? 0.45 : 1.5;
		Most = FMath::Max(Most, 1.3 * (1.0 - Away.Size() / (150.0 + 3.0 * Flames.Size)));
	}
	return static_cast<float>(FMath::Min(Most, 1.0));
}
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
	static const TCHAR* const LayerNames[] = {TEXT(""), TEXT("Other"), TEXT("Panel"), TEXT("Dressed"), TEXT("Rods")};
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
		// Lumen gets the light of a lamp from its light. With the glowing panel as well it would count twice.
		Mesh->bAffectDynamicIndirectLighting = Index < PeakCityMeshes::Panels || Index >= PeakCityMeshes::Dressed;
		Surfaces.Add(Mesh);
	}
}

void APeakCity::Build()
{
	City = MakeUnique<CityLayout>();
	LowOnes.Build(*City);

	// The second material stands in when init_unreal.py has not made the first yet.
	struct FLook { const TCHAR* Material; const TCHAR* Spare; FLinearColor Color; float Roughness; float Metallic; };
	static const FLook Looks[] = {
		{TEXT("M_Concrete"), TEXT("M_Surface"), FLinearColor(0.36f, 0.34f, 0.31f), 0.9f, 0.0f},
		{TEXT("M_Concrete"), TEXT("M_Surface"), FLinearColor(0.16f, 0.155f, 0.15f), 0.9f, 0.0f},
		{TEXT("M_Plaster"), TEXT("M_Surface"), FLinearColor(0.5f, 0.475f, 0.415f), 0.95f, 0.0f},
		{TEXT("M_Glass"), TEXT("M_Glass"), FLinearColor(0.32f, 0.45f, 0.47f), 0.06f, 0.0f},
		{TEXT("M_Metal"), TEXT("M_Surface"), FLinearColor(0.13f, 0.14f, 0.16f), 0.45f, 0.8f},
		{TEXT("M_Surface"), TEXT("M_Surface"), FLinearColor(0.045f, 0.045f, 0.05f), 0.85f, 0.0f},
		{TEXT("M_Wood"), TEXT("M_Surface"), FLinearColor(0.14f, 0.09f, 0.058f), 0.7f, 0.0f},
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

	// The real material for each, by its name in Assets/manifest/surfaces.json, with its usual finish and with the other one (HasOtherFinish).
	static const TCHAR* const Real[] = {
		TEXT("Concrete"), TEXT("DarkConcrete"), TEXT("Plaster"), nullptr, TEXT("Steel"), TEXT("Street"), TEXT("Wood"), TEXT("Rubble"), nullptr, TEXT("Fabric"), TEXT("White"), nullptr, nullptr,
		TEXT("FloorTiles"), TEXT("OfficeCarpet"), TEXT("Carpet")};
	static const TCHAR* const RealOther[] = {
		TEXT("Pavement"), TEXT("OfficeCarpet"), TEXT("Plaster"), nullptr, TEXT("Steel"), TEXT("BlackPlastic"), TEXT("WoodFloor"), TEXT("Wool"), nullptr, TEXT("Carpet"), TEXT("CeilingPanels"), nullptr, nullptr,
		TEXT("LobbyStone"), TEXT("OfficeCarpet"), TEXT("Carpet")};
	static_assert(UE_ARRAY_COUNT(Real) == static_cast<int32>(Surface::Count) && UE_ARRAY_COUNT(RealOther) == static_cast<int32>(Surface::Count), "one per surface");

	TArray<TArray<FTransform>> Instances;
	constexpr int32 PerInstance = 8;
	TArray<TArray<float>> Edges; // so many numbers for each instance of the real materials, peak_surface.py lists them
	const EdgeCover Cover(City->Blocks);
	const Soil Dirt(*City);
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
		Transform.SetScale3D(Peak::ToUnreal(B.Half) / 50.0); // the cube is 100 wide
		const int32 Layer = bModels && GivesWay(B) ? PeakCityMeshes::Rods : bModels && B.Prop >= 0 ? PeakCityMeshes::Dressed : IsPanelLamp(B) ? PeakCityMeshes::Panels
			: HasOtherFinish(B) ? PeakCityMeshes::OtherFinish : 0;
		const int32 Mesh = Layer + static_cast<int32>(B.When) * PeakCityMeshes::Kinds + static_cast<int32>(B.Material);
		Instances[Mesh].Add(Transform);
		const EdgeData Edge = Cover.Look(B, Dirt.ZeroOf(B));
		Edges[Mesh].Append({static_cast<float>(Edge.Open), static_cast<float>(Edge.Corners[0]), static_cast<float>(Edge.Corners[1]),
			static_cast<float>(Edge.Centre.x), static_cast<float>(Edge.Centre.y), static_cast<float>(Edge.Centre.z), static_cast<float>(Dirt.Of(B)), 0.0f});
	}
	UStaticMesh* Cube = PeakAssets::Block();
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
		const TCHAR* RealName = PeakCityMeshes::IsDressed(Index) ? nullptr : (Index < PeakCityMeshes::OtherFinish ? Real : RealOther)[Index % PeakCityMeshes::Kinds];
		UMaterialInterface* RealMaterial = RealName ? PeakAssets::Surface(FString(TEXT("Surfaces/")) + RealName) : nullptr;
		if (RealMaterial)
		{
			Surfaces[Index]->SetMaterial(0, RealMaterial);
		}
		// Lumen only sees instances of a cube with Nanite. Without the flag on its material Nanite would draw it in plain grey.
		const UMaterialInterface* Shown = Surfaces[Index]->GetMaterial(0);
		const UMaterial* Base = Shown ? Shown->GetMaterial() : nullptr;
		if (Cube && Base && Base->bUsedWithNanite && !PeakCityMeshes::IsDressed(Index))
		{
			Surfaces[Index]->SetStaticMesh(Cube);
		}
		Surfaces[Index]->AddInstances(Instances[Index], false, true);
		if (const Surface Own = PeakCityMeshes::KindOf(Index); Own == Surface::Light || Own == Surface::WarmLight || Own == Surface::Glass)
		{
			// The number that peak_shine.py reads: how bright this lamp is, or how much soot is on this pane.
			Surfaces[Index]->SetNumCustomDataFloats(1);
			for (int32 Item = 0; Item < Instances[Index].Num(); ++Item)
			{
				Surfaces[Index]->SetCustomDataValue(Item, 0, Own == Surface::Glass ? PeakCityMeshes::SootAt(*City, Instances[Index][Item].GetLocation()) : 1.0f, false);
			}
		}
		if (RealMaterial)
		{
			Surfaces[Index]->SetNumCustomDataFloats(PerInstance);
			for (int32 Item = 0; Item < Instances[Index].Num(); ++Item)
			{
				Surfaces[Index]->SetCustomData(Item, MakeArrayView(&Edges[Index][Item * PerInstance], PerInstance), false);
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
	AddShadeLamps();
	AddWindowLights();
	Outdoor = GetWorld()->SpawnActor<APeakOutdoor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Outdoor)
	{
		Outdoor->Build(City->Outdoor, TEXT("outdoor"));
	}
	Decor = GetWorld()->SpawnActor<APeakOutdoor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Decor)
	{
		Decor->Build(City->Decor, TEXT("indoor"));
	}
	Indoors = GetWorld()->SpawnActor<APeakIndoors>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Indoors)
	{
		Indoors->Build(*City, Dirt);
	}
	Lift = GetWorld()->SpawnActor<APeakLift>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Lift)
	{
		Lift->Build(*City);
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
	SetRealLamps(Peak::Features().RealLamps, Peak::Features().WindowLight);
}

bool APeakCity::IsPresent(Moment When) const
{
	return When == Moment::Always || (When == Moment::After) == bAfterBlast;
}

bool APeakCity::IsPresent(int32 Mesh) const
{
	return IsPresent(PeakCityMeshes::MomentOf(Mesh));
}

void APeakCity::Refresh()
{
	for (int32 Index = 0; Index < Surfaces.Num(); ++Index)
	{
		const Surface Kind = PeakCityMeshes::KindOf(Index);
		Surfaces[Index]->SetVisibility(IsPresent(Index) && !PeakCityMeshes::IsDressed(Index));
		if (UMaterialInstanceDynamic* Pane = Kind == Surface::Glass ? Cast<UMaterialInstanceDynamic>(Surfaces[Index]->GetMaterial(0)) : nullptr)
		{
			Pane->SetScalarParameterValue(TEXT("Soot"), bAfterBlast ? 1.0f : 0.0f);
		}
		Surfaces[Index]->SetCollisionEnabled(IsPresent(Index) ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	ShowPower();
	if (Props)
	{
		Props->SetAfterBlast(bAfterBlast);
		Props->SetPower(bPower);
	}
	if (Decor)
	{
		Decor->SetPower(bPower);
	}
	for (int32 Index = 0; Index < Lamps.Num(); ++Index)
	{
		ShowLamp(Index);
	}
}

void APeakCity::ShowLamp(int32 Index)
{
	const FLamp& Lamp = Lamps[Index];
	const float Share = Lamp.Fault * Lamp.Sag;
	const auto Show = [bLit = (Lamp.bWindow ? bWindowLight : bPower) && Lamp.bAwake && Share > 0.0f && IsPresent(Lamp.When)](ULocalLightComponent* Light, bool bUsed, float Intensity)
	{
		if (Light)
		{
			if (bUsed && bLit)
			{
				Light->SetIntensity(Intensity);
			}
			Light->SetVisibility(bUsed && bLit);
		}
	};
	Show(SpotLights[Index].Get(), !bRealLamps, Lamp.Brightness * Share);
	Show(RealLights.IsValidIndex(Index) ? RealLights[Index].Get() : nullptr, bRealLamps, static_cast<float>(Lamp.Real.Candela) * Share);
}

void APeakCity::SetRealLamps(bool bReal, bool bWindows)
{
	bRealLamps = bReal;
	bWindowLight = bWindows;
	for (int32 Index = RealLights.Num(); bReal && Index < Lamps.Num(); ++Index)
	{
		RealLights.Add(MakeRealLight(Lamps[Index]));
	}
	if (Props)
	{
		Props->SetLampShadows(bReal);
	}
	Refresh();
}

ULocalLightComponent* APeakCity::MakeSimpleLight(const FLamp& Lamp, const PeakCore::SimpleLamp& Simple)
{
	UPointLightComponent* Light = nullptr;
	if (Simple.ConeDeg > 0.0)
	{
		USpotLightComponent* Cone = NewObject<USpotLightComponent>(this, MakeUniqueObjectName(this, USpotLightComponent::StaticClass(), TEXT("SmallLampCone")));
		Cone->SetInnerConeAngle(static_cast<float>(Simple.ConeDeg * 0.5));
		Cone->SetOuterConeAngle(static_cast<float>(Simple.ConeDeg));
		Light = Cone;
	}
	else
	{
		Light = NewObject<UPointLightComponent>(this, MakeUniqueObjectName(this, UPointLightComponent::StaticClass(), TEXT("SmallLamp")));
	}
	Light->SetupAttachment(RootComponent);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetWorldTransform(Lamp.Place);
	Light->SetCastShadows(false);
	Light->SetUseInverseSquaredFalloff(false);
	Light->SetLightFalloffExponent(1.5f);
	Light->SetIntensity(Lamp.Brightness);
	Light->SetLightColor(FLinearColor(static_cast<float>(Lamp.Real.Colour.x), static_cast<float>(Lamp.Real.Colour.y), static_cast<float>(Lamp.Real.Colour.z)));
	Light->SetAttenuationRadius(static_cast<float>(Simple.Reach));
	Light->SetSpecularScale(0.3f);
	Light->MaxDrawDistance = 1800.0f; // further away the glowing shade is enough
	Light->MaxDistanceFadeRange = 500.0f;
	Light->SetVisibility(false);
	Light->RegisterComponent();
	return Light;
}

ULocalLightComponent* APeakCity::MakeRealLight(const FLamp& Lamp)
{
	ULocalLightComponent* Light = nullptr;
	if (Lamp.Real.Form == LampLight::Shape::Panel)
	{
		URectLightComponent* Panel = NewObject<URectLightComponent>(this, MakeUniqueObjectName(this, URectLightComponent::StaticClass(), TEXT("LampPanel")));
		Panel->SetSourceWidth(static_cast<float>(Lamp.Real.Width));
		Panel->SetSourceHeight(static_cast<float>(Lamp.Real.Length));
		Panel->SetBarnDoorAngle(static_cast<float>(Lamp.Real.DoorDeg));
		Panel->SetBarnDoorLength(static_cast<float>(Lamp.Real.DoorLength));
		Light = Panel;
	}
	else
	{
		UPointLightComponent* Bulb = NewObject<UPointLightComponent>(this, MakeUniqueObjectName(this, UPointLightComponent::StaticClass(), TEXT("LampBulb")));
		Bulb->SetSourceRadius(static_cast<float>(Lamp.Real.Radius));
		Bulb->SetSoftSourceRadius(static_cast<float>(Lamp.Real.Radius));
		Light = Bulb;
	}
	Light->SetupAttachment(RootComponent);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetWorldTransform(Lamp.Place);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(static_cast<float>(Lamp.Real.Candela));
	Light->SetLightColor(FLinearColor(static_cast<float>(Lamp.Real.Colour.x), static_cast<float>(Lamp.Real.Colour.y), static_cast<float>(Lamp.Real.Colour.z)));
	Light->SetAttenuationRadius(static_cast<float>(Lamp.Real.Reach));
	Light->SetIndirectLightingIntensity(static_cast<float>(Lamp.Real.Bounce)); // Lumen reads it
	Light->SetCastShadows(true);
	Light->MaxDrawDistance = Lamp.bWindow ? static_cast<float>(PeakCityMeshes::WindowSight) : 12000.0f; // the pools of light down the street belong to the picture
	Light->MaxDistanceFadeRange = Lamp.bWindow ? 1000.0f : 2000.0f;
	if (Lamp.bWindow)
	{
		Light->SetSpecularScale(0.3f); // on polished floors it would be brighter than the window one sees
	}
	Light->SetVisibility(false);
	Light->RegisterComponent();
	return Light;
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

void APeakCity::SetNanite(bool bOn)
{
	for (APeakOutdoor* Models : {Outdoor.Get(), Decor.Get()})
	{
		if (Models)
		{
			Models->SetNanite(bOn);
		}
	}
}

void APeakCity::SetCedarTilt(double Degrees)
{
	const FVector Over = FVector(-1.0, -1.0, 0.0).GetSafeNormal(); // the top goes north-west, between the two others
	CedarRoot->SetWorldRotation(FQuat(FVector::CrossProduct(FVector::UpVector, Over), FMath::DegreesToRadians(Degrees)));
}

void APeakCity::AddLamps(int32 Mesh, const TArray<FTransform>& Instances, bool bCanFail)
{
	FRandomStream Random(11);
	for (int32 Index = 0; Index < Instances.Num(); ++Index)
	{
		const FTransform& Tube = Instances[Index];
		const Vec3 Half = Peak::ToCore(Tube.GetScale3D() * 50.0);
		if (!IsPanelLamp({{}, Half, PeakCityMeshes::KindOf(Mesh)}))
		{
			continue;
		}
		USpotLightComponent* Light = NewObject<USpotLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		// No shadows, so the cone ends at the floor instead of lighting the storey below.
		const FVector Down = -Tube.GetRotation().GetUpVector();
		Light->SetWorldLocationAndRotation(Tube.GetLocation() + Down * 8.0, Down.Rotation());
		Light->SetCastShadows(false);
		// Not by the square of the distance: next to a wall that burns the picture out, and the floor stays dark.
		Light->SetUseInverseSquaredFalloff(false);
		// Rooms, the street and what stands in it each have their own brightness.
		const LampLook& Shine = LookOfLamp(*City, Peak::ToCore(Tube.GetLocation()), Peak::ToCore(Tube.GetRotation().GetUpVector()));
		Light->SetLightFalloffExponent(static_cast<float>(Shine.Falloff));
		Light->SetIntensity(static_cast<float>(Shine.Brightness));
		const bool bCosy = !bCanFail && Shine.Falloff < 1.5; // the lamps of flats and hotels
		const Vec3 Colour = bCosy ? Vec3{1.0, 0.6, 0.28} : Shine.Colour;
		Light->SetLightColor(FLinearColor(static_cast<float>(Colour.x), static_cast<float>(Colour.y), static_cast<float>(Colour.z)));
		Light->SetAttenuationRadius(static_cast<float>(Shine.Reach));
		Light->SetInnerConeAngle(static_cast<float>(LampInnerDeg));
		Light->SetOuterConeAngle(static_cast<float>(LampOuterDeg));
		Light->SetSpecularScale(0.3f);
		Light->MaxDrawDistance = 9000.0f; // from the far side of the plot the glowing tube is enough
		Light->MaxDistanceFadeRange = 1500.0f;
		Light->RegisterComponent();
		SpotLights.Add(Light);

		FLamp& Lamp = Lamps.AddDefaulted_GetRef();
		Lamp.When = PeakCityMeshes::MomentOf(Mesh);
		Lamp.Brightness = static_cast<float>(Shine.Brightness);
		Lamp.Real = LightOfLamp(Shine, Half, bCosy);
		const FVector Long = Half.x > Half.y ? Tube.GetRotation().GetAxisX() : Tube.GetRotation().GetAxisY();
		Lamp.Place = FTransform(FRotationMatrix::MakeFromXZ(Down, Long).ToQuat(), Tube.GetLocation() + Down * 8.0);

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
		}
	}
}

void APeakCity::AddShadeLamps()
{
	for (const ShadeLamp& Shade : ShadeLampsOf(*City))
	{
		FLamp& Lamp = Lamps.AddDefaulted_GetRef();
		Lamp.When = Shade.When;
		Lamp.Real = Shade.Light;
		const FVector Down = Peak::ToUnreal(Shade.Down), Along = Peak::ToUnreal(Shade.Along);
		Lamp.Place = FTransform((Along.IsNearlyZero() ? FRotationMatrix::MakeFromX(Down) : FRotationMatrix::MakeFromXZ(Down, Along)).ToQuat(), Peak::ToUnreal(Shade.At));
		const SimpleLamp Simple = SimpleOf(Shade.Light);
		Lamp.Brightness = static_cast<float>(Simple.Brightness);
		SpotLights.Add(MakeSimpleLight(Lamp, Simple));
	}
}

void APeakCity::AddWindowLights()
{
	FirstWindow = Lamps.Num();
	for (const WindowLight& Window : WindowLightsOf(*City))
	{
		FLamp& Lamp = Lamps.AddDefaulted_GetRef();
		Lamp.Real = Window.Light;
		Lamp.Place = FTransform(FRotationMatrix::MakeFromXZ(Peak::ToUnreal(Window.In), Peak::ToUnreal(Window.Along)).ToQuat(), Peak::ToUnreal(Window.At - Window.In * Window.Back));
		Lamp.Back = Window.Back;
		Lamp.bWindow = true;
		SpotLights.Add(nullptr);
	}
}

void APeakCity::LightWindows(double Now, const FVector& Eye)
{
	const FlashState Flash = bAfterBlast ? DistantFlash(Now, FlashSiteCount) : FlashState();
	const float Dusk = static_cast<float>(LookOfHour(Horizon ? Horizon->GetHour() : 0.0).Windows);
	if (!bWindowLight || (Flash.Strength <= 0.0 && ShownFlash <= 0.0 && Dusk == ShownDusk && FVector::DistSquared(Eye, ShownFrom) < 400.0))
	{
		return; // whenever nobody moves
	}
	ShownFlash = Flash.Strength;
	ShownDusk = Dusk;
	ShownFrom = Eye;
	for (int32 Index = FirstWindow; Index < Lamps.Num(); ++Index)
	{
		FLamp& Window = Lamps[Index];
		const Vec3 In = Peak::ToCore(Window.Place.GetRotation().GetAxisX()), At = Peak::ToCore(Window.Place.GetLocation()) + In * Window.Back, From = Peak::ToCore(Eye);
		const double Share = Length(At - From) < PeakCityMeshes::WindowSight ? WindowShare(At, In, From) : 0.0;
		const float Level = Share > 0.0 ? static_cast<float>(Dusk * Share * FlashInWindow(In, Flash)) : 0.0f;
		if (FMath::Abs(Level - Window.Sag) > 0.01f || (Level > 0.0f) != (Window.Sag > 0.0f))
		{
			Window.Sag = Level;
			ShowLamp(Index);
		}
	}
}

void APeakCity::WakeLamps(const FVector& Eye)
{
	if (FVector::DistSquared(Eye, WokenFrom) < 2500.0)
	{
		return;
	}
	if (WokenFrom.X > 1.0e8)
	{
		for (int32 Index = 0; Index < FirstWindow; ++Index)
		{
			Lamps[Index].bInside = InsideTower(*City, Peak::ToCore(Lamps[Index].Place.GetLocation()));
		}
	}
	WokenFrom = Eye;
	const Vec3 From = Peak::ToCore(Eye);
	const bool bEyeInside = InsideTower(*City, From);
	for (TActorIterator<APeakSky> It(GetWorld()); It; ++It)
	{
		It->SetOutdoors(!bEyeInside);
	}
	for (int32 Index = 0; Index < FirstWindow; ++Index) // those of the windows have a rule of their own
	{
		FLamp& Lamp = Lamps[Index];
		const bool bAwake = LampMatters(Peak::ToCore(Lamp.Place.GetLocation()), Lamp.bInside, From, bEyeInside);
		if (bAwake != Lamp.bAwake)
		{
			Lamp.bAwake = bAwake;
			ShowLamp(Index);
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
	for (int32 Index = 0; Index < FirstWindow; ++Index)
	{
		// Those further away only show their tubes, which all dim together.
		const bool bNear = FVector::DistSquared(Lamps[Index].Place.GetLocation(), Eye) < FMath::Square(PeakCityMeshes::SagSight);
		if (Power < 1.0f ? bNear : Dimmed.Contains(Index))
		{
			Lamps[Index].Sag = Power;
			ShowLamp(Index);
			Dimmed.Add(Index);
		}
	}
	if (Power >= 1.0f)
	{
		Dimmed.Reset();
	}
	ShowPower();
}

void APeakCity::ShowPower()
{
	for (int32 Index = 0; Index < LitLooks.Num(); ++Index)
	{
		LitLooks[Index]->SetVectorParameterValue(TEXT("Color"), LitColors[Index] * (bPower ? ShownPower : 0.0f));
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
	WakeLamps(Eye);
	LightWindows(Now, Eye);
	if (!bPower)
	{
		return;
	}
	TArray<int32, TInlineAllocator<4>> Switched;
	for (const FFaultyLamp& Lamp : FaultyLamps)
	{
		if (!IsPresent(Lamp.Mesh) || FVector::DistSquared(Lamp.Tube.GetLocation(), Eye) > FMath::Square(PeakCityMeshes::FlickerSight))
		{
			continue;
		}
		const float Level = static_cast<float>(LampLevel(Lamp.Fault, Lamp.Seed, Now));
		float& Shown = Lamps[Lamp.Lamp].Fault;
		if (Level == Shown)
		{
			continue;
		}
		const bool bOn = Level > 0.0f, bWasOn = Shown > 0.0f;
		Shown = Level;
		ShowLamp(Lamp.Lamp);
		Surfaces[Lamp.Mesh]->SetCustomDataValue(Lamp.Index, 0, Level, false); // a tube that is out stays hanging there, dark
		if (bOn == bWasOn)
		{
			continue;
		}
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
