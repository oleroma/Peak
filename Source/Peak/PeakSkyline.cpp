#include "PeakSkyline.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "PeakQuality.h"
#include "PeakSky.h"
#include "PeakTypes.h"
#include "UObject/ConstructorHelpers.h"

static TAutoConsoleVariable<int32> CVarPeakSkyline(TEXT("peak.Skyline"), 1, TEXT("0 hides the city behind the arena, with its fires, smoke and traffic."));
static TAutoConsoleVariable<int32> CVarPeakSkylineSmoke(TEXT("peak.SkylineSmoke"), 1, TEXT("0 hides only the distant smoke, glow and flashes, which are the see-through and so the costly part."));
static TAutoConsoleVariable<int32> CVarPeakSkylineRooms(TEXT("peak.SkylineRooms"), 1, TEXT("0 leaves the rooms behind the windows of the far city out, which costs less when houses fill the picture."));
static TAutoConsoleVariable<float> CVarPeakHour(TEXT("peak.Hour"), 0.0f, TEXT("The light of the sky: 0 is deep night, 1 the blue hour some forty minutes after sunset. Who sees whom stays as it is."));

namespace PeakSkylineLook
{
constexpr double DomeRadius = 1.6e6;
const FVector Wind(1.0, 0.0, 0.0); // the smoke of the fires in the arena drifts the same way

/** What the engine's fog does, for shaders that light the air or stand behind all of it. */
FLinearColor Air()
{
	using PeakCore::CityAir;
	return FLinearColor(static_cast<float>(CityAir::Density / 1000.0), static_cast<float>(CityAir::Falloff / 1000.0),
		static_cast<float>(CityAir::DustDensity / 1000.0), static_cast<float>(CityAir::DustFalloff / 1000.0));
}

/** The numbers of Core/Hour.h for M_City, M_NightSky and M_Column. Each of them takes those it has. */
void SetHour(UMaterialInstanceDynamic* Look, const PeakCore::HourLook& Now)
{
	const auto Set = [Look](const TCHAR* Name, const PeakCore::Vec3& Light)
	{
		Look->SetVectorParameterValue(Name, FLinearColor(static_cast<float>(Light.x), static_cast<float>(Light.y), static_cast<float>(Light.z)));
	};
	Set(TEXT("Mist"), Now.Mist);
	Set(TEXT("SkyHigh"), Now.High);
	Set(TEXT("SkyLow"), Now.Low);
	Set(TEXT("Band"), Now.Band);
	Set(TEXT("Walls"), Now.Walls);
	Set(TEXT("Sunset"), {FMath::Cos(PeakCore::SunsetBearing), FMath::Sin(PeakCore::SunsetBearing), 0.0});
	Look->SetScalarParameterValue(TEXT("Night"), static_cast<float>(Now.Photo));
	Look->SetScalarParameterValue(TEXT("MoonLeft"), static_cast<float>(Now.Moon));
}

/** Writes a list of numbers into vectors named Name0, Name1 and so on, four at a time. */
void SetNumbers(UMaterialInstanceDynamic* Look, const TCHAR* Name, const TArray<double>& Numbers)
{
	for (int32 Group = 0; Group * 4 < Numbers.Num(); ++Group)
	{
		const auto At = [&Numbers, Group](int32 Item) { return Numbers.IsValidIndex(Group * 4 + Item) ? static_cast<float>(Numbers[Group * 4 + Item]) : 0.0f; };
		Look->SetVectorParameterValue(*FString::Printf(TEXT("%s%d"), Name, Group), FLinearColor(At(0), At(1), At(2), At(3)));
	}
}
}

APeakSkyline::APeakSkyline()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Ball(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	CardMesh = Plane.Object;
	BallMesh = Ball.Object;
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
	static const TCHAR* const LightNames[] = {TEXT("HeadLights"), TEXT("TailLights"), TEXT("HazardLights"), TEXT("Beacons"), TEXT("StreetLamps")};
	static_assert(UE_ARRAY_COUNT(LightNames) == static_cast<int32>(PeakCore::CarLight::Count), "one name per kind of car light");
	for (const TCHAR* Name : LightNames)
	{
		CarLights.Add(MakeMesh(Name));
	}
	Roads = MakeMesh(TEXT("Roads"));
	Ground = MakeMesh(TEXT("Ground"));
}

bool APeakSkyline::HasMaterial(const TCHAR* Name)
{
	const FString Path = FString::Printf(TEXT("/Game/Peak/%s.%s"), Name, Name);
	return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet) != nullptr;
}

void APeakSkyline::Build(const PeakCore::CityLayout& Layout)
{
	const PeakCore::Skyline Plan(Layout.Plan);

	CityLook = Peak::MakeMaterial(this, TEXT("M_City"), FLinearColor(0.05f, 0.05f, 0.05f));
	if (CityLook)
	{
		CityLook->SetVectorParameterValue(TEXT("Air"), PeakSkylineLook::Air());
	}
	TArray<TArray<const PeakCore::SkyBlock*>> Boxes;
	Boxes.SetNum(Districts.Num());
	for (const PeakCore::SkyBlock& Block : Plan.Blocks)
	{
		Boxes[static_cast<int32>(Block.Kind)].Add(&Block);
	}
	for (int32 Index = 0; Index < Districts.Num(); ++Index)
	{
		AddBoxes(Districts[Index], Boxes[Index], CityLook);
	}
	TArray<const PeakCore::SkyBlock*> Lots;
	for (const PeakCore::SkyBlock& Road : Plan.Roads)
	{
		Lots.Add(&Road);
	}
	AddBoxes(Roads, Lots, CityLook);
	const PeakCore::SkyBlock Rest = PeakCore::Skyline::Rest();
	AddBoxes(Ground, {&Rest}, CityLook);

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
	CarLights[static_cast<int32>(PeakCore::CarLight::Street)]->SetMaterial(0, Peak::MakeMaterial(this, TEXT("M_Glow"), FLinearColor(2.8f, 1.7f, 0.6f)));
	CarLights[static_cast<int32>(PeakCore::CarLight::Hazard)]->SetMaterial(0,
		Peak::MakeMaterial(this, HasMaterial(TEXT("M_Blink")) ? TEXT("M_Blink") : TEXT("M_Glow"), FLinearColor(3.0f, 1.1f, 0.1f)));
	if (UMaterialInstanceDynamic* Beacon = Peak::MakeMaterial(this, HasMaterial(TEXT("M_Blink")) ? TEXT("M_Blink") : TEXT("M_Glow"), FLinearColor(3.2f, 0.10f, 0.04f)))
	{
		// The red lamps that warn aircraft swell and fade some thirty times a minute.
		Beacon->SetScalarParameterValue(TEXT("Rate"), 0.5f);
		Beacon->SetScalarParameterValue(TEXT("Soft"), 1.0f);
		CarLights[static_cast<int32>(PeakCore::CarLight::Beacon)]->SetMaterial(0, Beacon);
	}
	AddCars(Layout);

	// See-through cards in the engine's grey would look like walls in the sky, so without their materials there are none.
	if (HasMaterial(TEXT("M_Column")))
	{
		const auto AddColumn = [this](const PeakCore::SkyFire& Fire)
		{
			const FVector Foot = Peak::ToUnreal(Fire.Base);
			UMaterialInstanceDynamic* Look = Peak::MakeMaterial(this, TEXT("M_Column"), FLinearColor(0.012f, 0.014f, 0.015f));
			UStaticMeshComponent* Card = AddCard(Foot, Fire.Width, Fire.Height, Look);
			Look->SetScalarParameterValue(TEXT("Heat"), static_cast<float>(Fire.Heat));
			Look->SetScalarParameterValue(TEXT("Seed"), static_cast<float>(Fire.Seed));
			Look->SetScalarParameterValue(TEXT("Tall"), static_cast<float>(Fire.Height / Fire.Width / 1.9));
			Look->SetScalarParameterValue(TEXT("Lean"), static_cast<float>(0.7 * FVector::DotProduct(Card->GetComponentQuat().GetAxisX(), PeakSkylineLook::Wind)));
			Columns.Add(Card);
			ColumnLooks.Add(Look);
			ColumnFeet.Add(Foot);
		};
		for (const PeakCore::SkyFire& Fire : Plan.Fires)
		{
			AddColumn(Fire);
		}
		for (const PeakCore::SkyFire& Smoke : Plan.Smokes)
		{
			AddColumn(Smoke);
		}
	}
	if (HasMaterial(TEXT("M_Horizon")))
	{
		for (const double Bearing : PeakCore::FlashBearings)
		{
			FlashSites.Add(FVector(PeakCore::Skyline::PlotX + FMath::Cos(Bearing) * 95000.0, FMath::Sin(Bearing) * 95000.0, PeakCore::Skyline::GroundZ));
		}
		FlashLook = Peak::MakeMaterial(this, TEXT("M_Horizon"), FLinearColor::Black);
		FlashCard = AddCard(FlashSites[0], 110000.0, 50000.0, FlashLook);
		FlashCard->SetVisibility(false);
	}
	AddDome(Plan);
	SetHour(CVarPeakHour.GetValueOnGameThread());
	Refresh();
}

void APeakSkyline::AddBoxes(UInstancedStaticMeshComponent* Mesh, const TArray<const PeakCore::SkyBlock*>& Boxes, UMaterialInterface* Material)
{
	constexpr int32 PerBox = 8;
	TArray<FTransform> Places;
	Places.Reserve(Boxes.Num());
	for (const PeakCore::SkyBlock* Box : Boxes)
	{
		Places.Add(FTransform(FRotator(Box->LeanToo, Box->Yaw, Box->Lean), Peak::ToUnreal(Box->Centre), Peak::ToUnreal(Box->Half) / 50.0));
	}
	if (Material)
	{
		Mesh->SetMaterial(0, Material);
	}
	Mesh->SetNumCustomDataFloats(PerBox);
	Mesh->AddInstances(Places, false, true);
	for (int32 Item = 0; Item < Boxes.Num(); ++Item)
	{
		const PeakCore::SkyBlock& Box = *Boxes[Item];
		const float Numbers[PerBox] = {
			static_cast<float>(Box.Look), static_cast<float>(Box.Seed), Box.Kind == PeakCore::District::Lit ? 1.0f : 0.0f, static_cast<float>(Box.StreetLight),
			static_cast<float>(Box.Fire.x), static_cast<float>(Box.Fire.y), static_cast<float>(Box.Fire.z), static_cast<float>(Box.BurningStorey)};
		Mesh->SetCustomData(Item, MakeArrayView(Numbers, PerBox), false);
	}
	Mesh->MarkRenderStateDirty();
}

void APeakSkyline::AddDome(const PeakCore::Skyline& Plan)
{
	DomeLook = Peak::MakeMaterial(this, TEXT("M_NightSky"), FLinearColor::Black);
	DomeLook->SetVectorParameterValue(TEXT("Air"), PeakSkylineLook::Air());
	TArray<double> GlowX, GlowY, GlowK, GlowS, FireX, FireY, FireS;
	for (const PeakCore::SkyGlow& Glow : Plan.Glows)
	{
		GlowX.Add(FMath::Cos(Glow.Bearing));
		GlowY.Add(FMath::Sin(Glow.Bearing));
		GlowK.Add(Glow.Tight);
		GlowS.Add(Glow.Strength);
	}
	for (const PeakCore::SkyFire& Fire : Plan.Fires)
	{
		FireX.Add((Fire.Base.x - PeakCore::Skyline::PlotX) / 100.0); // in metres
		FireY.Add(Fire.Base.y / 100.0);
		FireS.Add(Fire.Heat);
	}
	PeakSkylineLook::SetNumbers(DomeLook, TEXT("GlowX"), GlowX);
	PeakSkylineLook::SetNumbers(DomeLook, TEXT("GlowY"), GlowY);
	PeakSkylineLook::SetNumbers(DomeLook, TEXT("GlowK"), GlowK);
	PeakSkylineLook::SetNumbers(DomeLook, TEXT("GlowS"), GlowS);
	PeakSkylineLook::SetNumbers(DomeLook, TEXT("FireX"), FireX);
	PeakSkylineLook::SetNumbers(DomeLook, TEXT("FireY"), FireY);
	PeakSkylineLook::SetNumbers(DomeLook, TEXT("FireS"), FireS);

	Dome = NewObject<UStaticMeshComponent>(this);
	Dome->SetupAttachment(RootComponent);
	Dome->SetMobility(EComponentMobility::Movable);
	Dome->SetStaticMesh(BallMesh);
	Dome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Dome->SetCastShadow(false);
	Dome->bAffectDynamicIndirectLighting = false; // the sky light already stands for it
	Dome->SetMaterial(0, DomeLook);
	Dome->SetWorldTransform(FTransform(FQuat::Identity, FVector(PeakCore::Skyline::PlotX, 0.0, 0.0), FVector(PeakSkylineLook::DomeRadius / 50.0)));
	Dome->RegisterComponent();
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
		if (Car.LightsOn)
		{
			Bulb(Car, {-226.0, -62.0, 62.0}, {4.0, 30.0, 12.0}, PeakCore::CarLight::Red);
			Bulb(Car, {-226.0, 62.0, 62.0}, {4.0, 30.0, 12.0}, PeakCore::CarLight::Red);
		}
	}
	for (const PeakCore::Frame& Lamp : PeakCore::FindBeams(Layout))
	{
		USpotLightComponent* Beam = NewObject<USpotLightComponent>(this);
		Beam->SetupAttachment(RootComponent);
		Beam->SetMobility(EComponentMobility::Movable);
		Beam->SetWorldLocationAndRotation(Peak::ToUnreal(Lamp.Origin), Peak::ToUnreal(Lamp.X).Rotation());
		Beam->SetCastShadows(false);
		Beam->SetIntensityUnits(ELightUnits::Candelas);
		Beam->SetIntensity(static_cast<float>(PeakCore::BeamCandela));
		Beam->SetLightColor(FLinearColor(1.0f, 0.88f, 0.7f));
		Beam->SetAttenuationRadius(static_cast<float>(PeakCore::BeamReach));
		Beam->SetInnerConeAngle(12.0f);
		Beam->SetOuterConeAngle(static_cast<float>(PeakCore::BeamDeg));
		Beam->MaxDrawDistance = 9000.0f;
		Beam->MaxDistanceFadeRange = 1500.0f;
		Beam->RegisterComponent();
		Beams.Add(Beam);
	}
}

void APeakSkyline::ShareBeams()
{
	const int32 Wanted = bShown ? FMath::Min(Peak::Quality().HeadLights, Beams.Num()) : 0;
	const bool bShadows = Peak::Features().MegaLights; // which makes them all for one price
	if (Wanted == ShownBeams && bShadows == bShadowedBeams)
	{
		return;
	}
	ShownBeams = Wanted;
	bShadowedBeams = bShadows;
	for (int32 Index = 0; Index < Beams.Num(); ++Index)
	{
		Beams[Index]->SetCastShadows(bShadows);
		Beams[Index]->SetVisibility(Index < Wanted);
	}
}

void APeakSkyline::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<APeakSky> It(GetWorld()); It; ++It)
	{
		Sky = *It;
		Sky->SetHour(ShownHour);
		break;
	}
}

void APeakSkyline::SetHour(double Hour)
{
	ShownHour = Hour;
	const PeakCore::HourLook Now = PeakCore::LookOfHour(Hour);
	TArray<UMaterialInstanceDynamic*> Looks = {CityLook, DomeLook};
	for (const TObjectPtr<UMaterialInstanceDynamic>& Look : ColumnLooks)
	{
		Looks.Add(Look);
	}
	for (UMaterialInstanceDynamic* Look : Looks)
	{
		if (Look)
		{
			PeakSkylineLook::SetHour(Look, Now);
		}
	}
	if (DomeLook)
	{
		DomeLook->SetVectorParameterValue(TEXT("Fog"), APeakSky::FogColor(Hour, ShownFlash));
	}
	if (Sky)
	{
		Sky->SetHour(Hour);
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
	for (int32 Index = 0; Index < Districts.Num(); ++Index)
	{
		const District Kind = static_cast<District>(Index);
		const bool bPresent = Kind == District::Burning ? bAfterBlast : Kind != District::Whole || !bAfterBlast;
		Districts[Index]->SetVisibility(bShown && bPresent);
	}
	if (CityLook)
	{
		CityLook->SetScalarParameterValue(TEXT("After"), bAfterBlast ? 1.0f : 0.0f);
		CityLook->SetScalarParameterValue(TEXT("Mains"), bPower ? 1.0f : 0.0f);
		CityLook->SetScalarParameterValue(TEXT("Rooms"), bRooms ? 1.0f : 0.0f);
	}
	Roads->SetVisibility(bShown);
	Ground->SetVisibility(bShown);
	for (int32 Index = 0; Index < CarLights.Num(); ++Index)
	{
		CarLights[Index]->SetVisibility(bShown && (bAfterBlast || Index != static_cast<int32>(PeakCore::CarLight::Hazard)));
	}
	ShareBeams();
	const bool bFar = bShown && bSmoke && bAfterBlast;
	for (const TObjectPtr<UStaticMeshComponent>& Card : Columns)
	{
		Card->SetVisibility(bFar);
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
		if (DomeLook)
		{
			DomeLook->SetVectorParameterValue(TEXT("Burst"), FLinearColor(static_cast<float>(-ToArena.X), static_cast<float>(-ToArena.Y), static_cast<float>(Now.Strength * 0.1), 0.0f));
			DomeLook->SetVectorParameterValue(TEXT("Fog"), APeakSky::FogColor(ShownHour, Now.Strength));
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
	const bool bWantRooms = CVarPeakSkylineRooms.GetValueOnGameThread() != 0;
	if (bWanted != bShown || bWantSmoke != bSmoke || bWantRooms != bRooms)
	{
		bShown = bWanted;
		bSmoke = bWantSmoke;
		bRooms = bWantRooms;
		Refresh();
	}
	ShareBeams();
	if (const double Hour = CVarPeakHour.GetValueOnGameThread(); Hour != ShownHour)
	{
		SetHour(Hour);
	}
	if (bShown && bSmoke && bAfterBlast)
	{
		ShowFlash(PeakCore::DistantFlash(GetWorld()->GetTimeSeconds(), FlashSites.Num()));
	}
}
