#include "PeakSkyline.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "PeakSky.h"
#include "PeakTypes.h"
#include "UObject/ConstructorHelpers.h"

static TAutoConsoleVariable<int32> CVarPeakSkyline(TEXT("peak.Skyline"), 1, TEXT("0 hides the city behind the arena, with its fires, smoke and traffic."));
static TAutoConsoleVariable<int32> CVarPeakSkylineSmoke(TEXT("peak.SkylineSmoke"), 1, TEXT("0 hides only the distant smoke, glow and flashes, which are the see-through and so the costly part."));

namespace PeakSkylineLook
{
constexpr double PallHigh = 90000.0, PallWide = 1.6e6; // over the tops of the smoke columns, and out to where the haze hides its edge
constexpr int32 Beams = 4; // cars whose headlights really light the street
constexpr float LitAfter = 0.10f, DarkAfter = 0.006f, LitBefore = 0.3f, BurningShare = 0.2f;
const FLinearColor WindowColor(1.3f, 0.75f, 0.32f);
const FVector Wind(1.0, 0.0, 0.0); // the smoke of the fires in the arena drifts the same way
}

APeakSkyline::APeakSkyline()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	CardMesh = Plane.Object;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	const auto MakeMesh = [this](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetStaticMesh(Cube.Object);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		return Mesh;
	};
	static const TCHAR* const DistrictNames[] = {TEXT("LitDistricts"), TEXT("DarkDistricts"), TEXT("BurningDistricts"), TEXT("WholeDistricts")};
	static_assert(UE_ARRAY_COUNT(DistrictNames) == static_cast<int32>(PeakCore::District::Count), "one name per kind of district");
	for (const TCHAR* Name : DistrictNames)
	{
		Districts.Add(MakeMesh(Name));
	}
	static const TCHAR* const LightNames[] = {TEXT("HeadLights"), TEXT("TailLights"), TEXT("HazardLights")};
	static_assert(UE_ARRAY_COUNT(LightNames) == static_cast<int32>(PeakCore::CarLight::Count), "one name per kind of car light");
	for (const TCHAR* Name : LightNames)
	{
		CarLights.Add(MakeMesh(Name));
	}
	Ground = MakeMesh(TEXT("Ground"));
}

bool APeakSkyline::HasMaterial(const TCHAR* Name)
{
	const FString Path = FString::Printf(TEXT("/Game/Peak/%s.%s"), Name, Name);
	return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet) != nullptr;
}

void APeakSkyline::Build(const PeakCore::CityLayout& Layout)
{
	const PeakCore::Skyline Plan;

	TArray<TArray<FTransform>> Boxes;
	Boxes.SetNum(Districts.Num());
	for (const PeakCore::SkyBlock& Block : Plan.Blocks)
	{
		Boxes[static_cast<int32>(Block.Kind)].Add(FTransform(
			FRotator(Block.LeanToo, 0.0, Block.Lean), Peak::ToUnreal(Block.Centre), Peak::ToUnreal(Block.Half) / 50.0));
	}
	static const FLinearColor Walls[] = {
		FLinearColor(0.10f, 0.10f, 0.10f), FLinearColor(0.07f, 0.07f, 0.07f), FLinearColor(0.06f, 0.055f, 0.05f), FLinearColor(0.08f, 0.08f, 0.08f)};
	static_assert(UE_ARRAY_COUNT(Walls) == static_cast<int32>(PeakCore::District::Count), "one colour per kind of district");
	for (int32 Index = 0; Index < Districts.Num(); ++Index)
	{
		const bool bBurning = Index == static_cast<int32>(PeakCore::District::Burning);
		UMaterialInstanceDynamic* Look = Peak::MakeMaterial(this, TEXT("M_City"), Walls[Index]);
		if (Look)
		{
			Look->SetVectorParameterValue(TEXT("Window"), bBurning ? FLinearColor(2.2f, 0.7f, 0.12f) : PeakSkylineLook::WindowColor);
			Look->SetScalarParameterValue(TEXT("Fire"), bBurning ? 1.0f : 0.0f);
			Districts[Index]->SetMaterial(0, Look);
		}
		DistrictLooks.Add(Look);
		Districts[Index]->AddInstances(Boxes[Index], false, true);
	}

	UMaterialInstanceDynamic* Asphalt = Peak::MakeMaterial(this, TEXT("M_City"), FLinearColor(0.03f, 0.03f, 0.03f));
	if (Asphalt)
	{
		Asphalt->SetScalarParameterValue(TEXT("Lit"), 0.0f);
		Ground->SetMaterial(0, Asphalt);
	}
	const double Across = PeakCore::Skyline::Reach * 1.4;
	Ground->AddInstance(FTransform(FQuat::Identity, FVector(PeakCore::Skyline::PlotX, 0.0, PeakCore::Skyline::GroundZ - 20.0), FVector(Across / 50.0, Across / 50.0, 0.4)), true);

	TArray<TArray<FTransform>> Lamps;
	Lamps.SetNum(CarLights.Num());
	for (const PeakCore::SkyLamp& Lamp : Plan.Lamps)
	{
		Lamps[static_cast<int32>(Lamp.Kind)].Add(FTransform(FQuat::Identity, Peak::ToUnreal(Lamp.At), FVector(Lamp.Size, Lamp.Size, Lamp.Size * 0.5) / 100.0));
	}
	for (int32 Index = 0; Index < CarLights.Num(); ++Index)
	{
		CarLights[Index]->AddInstances(Lamps[Index], false, true);
	}
	CarLights[static_cast<int32>(PeakCore::CarLight::White)]->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Glow"), FLinearColor(2.5f, 2.3f, 1.9f)));
	CarLights[static_cast<int32>(PeakCore::CarLight::Red)]->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Glow"), FLinearColor(1.8f, 0.12f, 0.05f)));
	CarLights[static_cast<int32>(PeakCore::CarLight::Hazard)]->SetMaterial(0,
		Peak::MakeMaterial(this, HasMaterial(TEXT("M_Blink")) ? TEXT("M_Blink") : TEXT("M_Glow"), FLinearColor(3.0f, 1.1f, 0.1f)));
	AddCars(Layout);

	// See-through cards in the engine's grey would look like walls in the sky, so without their materials there are none.
	if (HasMaterial(TEXT("M_Column")))
	{
		for (const PeakCore::SkyFire& Fire : Plan.Fires)
		{
			const FVector Foot = Peak::ToUnreal(Fire.Base);
			UMaterialInstanceDynamic* Look = Peak::MakeMaterial(this, TEXT("M_Column"), FLinearColor(0.012f, 0.014f, 0.015f));
			UStaticMeshComponent* Card = AddCard(Foot, Fire.Width, Fire.Height, Look);
			Look->SetScalarParameterValue(TEXT("Heat"), static_cast<float>(Fire.Heat));
			Look->SetScalarParameterValue(TEXT("Seed"), static_cast<float>(Fire.Seed));
			Look->SetScalarParameterValue(TEXT("Lean"), static_cast<float>(0.7 * FVector::DotProduct(Card->GetComponentQuat().GetAxisX(), PeakSkylineLook::Wind)));
			Columns.Add(Card);
			ColumnLooks.Add(Look);
			ColumnFeet.Add(Foot);
		}
	}
	if (HasMaterial(TEXT("M_Horizon")))
	{
		// Whole quarters burn below the horizon. Three wide cards, so hardly ever two behind each other.
		static const double Bearings[] = {0.4, 2.6, 4.4};
		static const float Strengths[] = {0.15f, 0.11f, 0.18f};
		for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Bearings)); ++Index)
		{
			const FVector Foot(PeakCore::Skyline::PlotX + FMath::Cos(Bearings[Index]) * 125000.0, FMath::Sin(Bearings[Index]) * 125000.0, PeakCore::Skyline::GroundZ);
			Glows.Add(AddCard(Foot, 190000.0, 42000.0, Peak::MakeMaterial(this, TEXT("M_Horizon"), FLinearColor(1.0f, 0.34f, 0.09f) * Strengths[Index])));
		}
		for (const double Bearing : PeakCore::FlashBearings)
		{
			FlashSites.Add(FVector(PeakCore::Skyline::PlotX + FMath::Cos(Bearing) * 95000.0, FMath::Sin(Bearing) * 95000.0, PeakCore::Skyline::GroundZ));
		}
		FlashLook = Peak::MakeMaterial(this, TEXT("M_Horizon"), FLinearColor::Black);
		FlashCard = AddCard(FlashSites[0], 110000.0, 50000.0, FlashLook);
		FlashCard->SetVisibility(false);
	}
	if (HasMaterial(TEXT("M_Pall")))
	{
		PallLook = Peak::MakeMaterial(this, TEXT("M_Pall"), FLinearColor(0.012f, 0.0135f, 0.0145f));
		PallLook->SetScalarParameterValue(TEXT("Size"), static_cast<float>(PeakSkylineLook::PallWide / 100.0)); // in metres from here on
		for (int32 Index = 0; Index < static_cast<int32>(Plan.Fires.size()); ++Index)
		{
			const PeakCore::SkyFire& Fire = Plan.Fires[static_cast<size_t>(Index)];
			PallLook->SetVectorParameterValue(*FString::Printf(TEXT("Fire%d"), Index), FLinearColor(
				static_cast<float>((Fire.Base.x - PeakCore::Skyline::PlotX) / 100.0), static_cast<float>(Fire.Base.y / 100.0),
				static_cast<float>(170.0 + Fire.Height / 250.0), static_cast<float>(Fire.Heat)));
		}
		Pall = NewObject<UStaticMeshComponent>(this);
		Pall->SetupAttachment(RootComponent);
		Pall->SetMobility(EComponentMobility::Movable);
		Pall->SetStaticMesh(CardMesh);
		Pall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Pall->SetCastShadow(false);
		Pall->bAffectDynamicIndirectLighting = false; // the sky light already stands for it
		Pall->SetMaterial(0, PallLook);
		Pall->SetWorldTransform(FTransform(FQuat::Identity, FVector(PeakCore::Skyline::PlotX, 0.0, PeakSkylineLook::PallHigh), FVector(PeakSkylineLook::PallWide / 100.0, PeakSkylineLook::PallWide / 100.0, 1.0)));
		Pall->RegisterComponent();
	}
	Refresh();
}

UStaticMeshComponent* APeakSkyline::AddCard(const FVector& Foot, double Width, double Height, UMaterialInstanceDynamic* Material)
{
	const FVector ToArena = FVector(PeakCore::Skyline::PlotX - Foot.X, -Foot.Y, 0.0).GetSafeNormal();
	UStaticMeshComponent* Card = NewObject<UStaticMeshComponent>(this);
	Card->SetupAttachment(RootComponent);
	Card->SetMobility(EComponentMobility::Movable);
	Card->SetStaticMesh(CardMesh);
	Card->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Card->SetCastShadow(false);
	Card->SetMaterial(0, Material);
	// The engine's plane lies flat and is 100 wide. Its face turns to the arena, its Y axis down.
	Card->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZY(ToArena, FVector(0.0, 0.0, -1.0)).ToQuat(),
		Foot + FVector(0.0, 0.0, Height * 0.5), FVector(Width / 100.0, Height / 100.0, 1.0)));
	Card->RegisterComponent();
	Material->SetScalarParameterValue(TEXT("BaseZ"), static_cast<float>(Foot.Z));
	Material->SetScalarParameterValue(TEXT("Height"), static_cast<float>(Height));
	return Card;
}

void APeakSkyline::AddCars(const PeakCore::CityLayout& Layout)
{
	const auto Bulb = [this](const PeakCore::ParkedCar& Car, const PeakCore::Vec3& At, const PeakCore::Vec3& Size, PeakCore::CarLight Kind)
	{
		FTransform Place = Peak::ToUnreal(Car.At);
		Place.SetLocation(Peak::ToUnreal(Car.At.ToWorld(At)));
		Place.SetScale3D(Peak::ToUnreal(Size) / 100.0);
		CarLights[static_cast<int32>(Kind)]->AddInstance(Place, true);
	};
	int32 Number = 0;
	for (const PeakCore::ParkedCar& Car : PeakCore::FindCars(Layout))
	{
		++Number;
		if (Car.Burning)
		{
			continue;
		}
		if (Car.LightsOn || Number % 2 == 0)
		{
			for (const double End : {-222.0, 222.0})
			{
				Bulb(Car, {End, -84.0, 72.0}, {10.0, 14.0, 9.0}, PeakCore::CarLight::Hazard);
				Bulb(Car, {End, 84.0, 72.0}, {10.0, 14.0, 9.0}, PeakCore::CarLight::Hazard);
			}
		}
		if (!Car.LightsOn)
		{
			continue;
		}
		Bulb(Car, {-226.0, -62.0, 62.0}, {4.0, 30.0, 12.0}, PeakCore::CarLight::Red);
		Bulb(Car, {-226.0, 62.0, 62.0}, {4.0, 30.0, 12.0}, PeakCore::CarLight::Red);
		if (Beams.Num() >= PeakSkylineLook::Beams)
		{
			continue;
		}
		USpotLightComponent* Beam = NewObject<USpotLightComponent>(this);
		Beam->SetupAttachment(RootComponent);
		Beam->SetMobility(EComponentMobility::Movable);
		Beam->SetWorldLocationAndRotation(Peak::ToUnreal(Car.At.ToWorld({240.0, 0.0, 62.0})), Peak::ToUnreal(Car.At.X - Car.At.Z * 0.06).Rotation());
		Beam->SetCastShadows(false);
		Beam->SetIntensityUnits(ELightUnits::Candelas);
		Beam->SetIntensity(260.0f);
		Beam->SetLightColor(FLinearColor(1.0f, 0.88f, 0.7f));
		Beam->SetAttenuationRadius(1500.0f);
		Beam->SetInnerConeAngle(12.0f);
		Beam->SetOuterConeAngle(34.0f);
		Beam->MaxDrawDistance = 9000.0f;
		Beam->MaxDistanceFadeRange = 1500.0f;
		Beam->RegisterComponent();
		Beams.Add(Beam);
	}
}

void APeakSkyline::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<APeakSky> It(GetWorld()); It; ++It)
	{
		Sky = *It;
		break;
	}
}

void APeakSkyline::SetAfterBlast(bool bAfter)
{
	bAfterBlast = bAfter;
	Refresh();
}

void APeakSkyline::SetPower(bool bOn)
{
	bPower = bOn;
	Refresh();
}

void APeakSkyline::Refresh()
{
	using PeakCore::District;
	const float Shares[] = {
		bAfterBlast ? PeakSkylineLook::LitAfter : PeakSkylineLook::LitBefore,
		bAfterBlast ? PeakSkylineLook::DarkAfter : PeakSkylineLook::LitBefore,
		PeakSkylineLook::BurningShare,
		PeakSkylineLook::LitBefore};
	for (int32 Index = 0; Index < Districts.Num(); ++Index)
	{
		const District Kind = static_cast<District>(Index);
		const bool bPresent = Kind == District::Burning ? bAfterBlast : Kind != District::Whole || !bAfterBlast;
		Districts[Index]->SetVisibility(bShown && bPresent);
		if (DistrictLooks.IsValidIndex(Index) && DistrictLooks[Index])
		{
			DistrictLooks[Index]->SetScalarParameterValue(TEXT("Lit"), bPower || Kind == District::Burning ? Shares[Index] : 0.0f);
		}
	}
	Ground->SetVisibility(bShown);
	for (int32 Index = 0; Index < CarLights.Num(); ++Index)
	{
		CarLights[Index]->SetVisibility(bShown && (bAfterBlast || Index != static_cast<int32>(PeakCore::CarLight::Hazard)));
	}
	for (const TObjectPtr<USceneComponent>& Beam : Beams)
	{
		Beam->SetVisibility(bShown);
	}
	const bool bFar = bShown && bSmoke && bAfterBlast;
	for (const TObjectPtr<UStaticMeshComponent>& Card : Columns)
	{
		Card->SetVisibility(bFar);
	}
	for (const TObjectPtr<UStaticMeshComponent>& Card : Glows)
	{
		Card->SetVisibility(bFar);
	}
	if (Pall)
	{
		Pall->SetVisibility(bFar);
	}
	if (!bFar)
	{
		ShowFlash(PeakCore::FlashState());
	}
}

void APeakSkyline::ShowFlash(const PeakCore::FlashState& Now)
{
	if (Now.Strength <= 0.0 && ShownFlash <= 0.0)
	{
		return;
	}
	ShownFlash = Now.Strength;
	if (FlashSites.IsValidIndex(Now.Site) && FlashCard)
	{
		const FVector Site = FlashSites[Now.Site];
		const FVector ToArena = FVector(PeakCore::Skyline::PlotX - Site.X, -Site.Y, 0.0).GetSafeNormal();
		FlashCard->SetWorldLocationAndRotation(FVector(Site.X, Site.Y, FlashCard->GetComponentLocation().Z),
			FRotationMatrix::MakeFromZY(ToArena, FVector(0.0, 0.0, -1.0)).ToQuat());
		FlashCard->SetVisibility(Now.Strength > 0.0);
		FlashLook->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.55f, 0.62f, 0.72f) * static_cast<float>(Now.Strength));
		if (PallLook)
		{
			PallLook->SetVectorParameterValue(TEXT("FlashAt"), FLinearColor(static_cast<float>((Site.X - PeakCore::Skyline::PlotX) / 100.0),
				static_cast<float>(Site.Y / 100.0), static_cast<float>(Now.Strength * 0.5), 0.0f));
		}
		for (int32 Index = 0; Index < ColumnLooks.Num(); ++Index)
		{
			const double Gap = FVector::Dist2D(ColumnFeet[Index], Site) / 45000.0;
			ColumnLooks[Index]->SetScalarParameterValue(TEXT("Flash"), static_cast<float>(Now.Strength * 0.8 / (1.0 + Gap * Gap)));
		}
	}
	if (Sky)
	{
		Sky->SetFlash(Now.Strength);
	}
}

void APeakSkyline::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const bool bWanted = CVarPeakSkyline.GetValueOnGameThread() != 0, bWantSmoke = CVarPeakSkylineSmoke.GetValueOnGameThread() != 0;
	if (bWanted != bShown || bWantSmoke != bSmoke)
	{
		bShown = bWanted;
		bSmoke = bWantSmoke;
		Refresh();
	}
	if (bShown && bSmoke && bAfterBlast)
	{
		ShowFlash(PeakCore::DistantFlash(GetWorld()->GetTimeSeconds(), FlashSites.Num()));
	}
}
