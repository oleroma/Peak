#include "PeakQuality.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "PeakCity.h"
#include "PeakSky.h"
#include "RHI.h"
#include "RHIGlobals.h"
#include "RHIStats.h"
#include "RenderUtils.h"

static TAutoConsoleVariable<int32> CVarPeakQuality(TEXT("peak.Quality"), -1, TEXT("0 Low, 1 Medium, 2 High, 3 Ultra. -1 leaves it to the settings menu."));
static TAutoConsoleVariable<int32> CVarPeakLumen(TEXT("peak.Lumen"), 1, TEXT("0: no bounced light and only reflections of what is on the screen, on High and Ultra too."));
static TAutoConsoleVariable<int32> CVarPeakRays(TEXT("peak.Rays"), 1, TEXT("0: the card traces no rays. Lumen does without them, MegaLights and real lamps go off with them."));
static TAutoConsoleVariable<int32> CVarPeakMegaLights(TEXT("peak.MegaLights"), 1, TEXT("0: only the nearest lamps throw shadows, and lamps are the simple ones of the lower levels."));
static TAutoConsoleVariable<int32> CVarPeakNanite(TEXT("peak.Nanite"), 1, TEXT("0: models are drawn without Nanite."));
static TAutoConsoleVariable<int32> CVarPeakVirtualShadows(TEXT("peak.VirtualShadows"), 1, TEXT("0: the moon throws its shadows with the cascades of the lower levels."));
static TAutoConsoleVariable<int32> CVarPeakRealLamps(TEXT("peak.RealLamps"), 1, TEXT("0: lamps and fires shine as on the lower levels, without real sizes and units."));
static TAutoConsoleVariable<int32> CVarPeakWindowLight(TEXT("peak.WindowLight"), 1, TEXT("0: no cold light of the night comes in through the windows."));

namespace PeakQualityDetail
{
static PeakCore::QualityLevel Current = PeakCore::QualityLevel::Low;
static PeakCore::Features Running;
constexpr double LampSight = 2200.0; // further away nobody misses the shadows
constexpr double Loyalty = 0.75;     // a lamp that has shadows keeps them until another is clearly nearer

/** Above the ini files and device profiles, below what somebody types into the console. */
static void SetEngine(const TCHAR* Name, double Value)
{
	IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
	if (!Variable)
	{
		UE_LOG(LogTemp, Warning, TEXT("Peak: this engine has no %s"), Name);
		return;
	}
	if (!FMath::IsNearlyEqual(static_cast<double>(Variable->GetFloat()), Value, 1.0e-4))
	{
		Variable->Set(*FString::SanitizeFloat(Value, 0), ECVF_SetByGameOverride);
	}
	if (!FMath::IsNearlyEqual(static_cast<double>(Variable->GetFloat()), Value, 1.0e-4))
	{
		UE_LOG(LogTemp, Warning, TEXT("Peak: %s stays at %s and not %g, something outranks the graphics level"), Name, *Variable->GetString(), Value);
	}
}

static PeakCore::Features Wish()
{
	PeakCore::Features All;
	All.Lumen = CVarPeakLumen.GetValueOnGameThread() != 0;
	All.Rays = CVarPeakRays.GetValueOnGameThread() != 0;
	All.MegaLights = CVarPeakMegaLights.GetValueOnGameThread() != 0;
	All.Nanite = CVarPeakNanite.GetValueOnGameThread() != 0;
	All.VirtualShadows = CVarPeakVirtualShadows.GetValueOnGameThread() != 0;
	All.RealLamps = CVarPeakRealLamps.GetValueOnGameThread() != 0;
	All.WindowLight = CVarPeakWindowLight.GetValueOnGameThread() != 0;
	return All;
}

static const TCHAR* OnOff(bool bOn) { return bOn ? TEXT("on") : TEXT("off"); }
}

const PeakCore::QualityProfile& Peak::Quality()
{
	return PeakCore::ProfileOf(PeakQualityDetail::Current);
}

const PeakCore::Features& Peak::Features()
{
	return PeakQualityDetail::Running;
}

PeakCore::QualityLevel Peak::AutomaticQuality()
{
	// Asked at every start instead of saved: a laptop may start the game on either of its two cards.
	static const PeakCore::QualityLevel Level = []
	{
		const FString& Card = GRHIGlobals.GpuInfo.AdapterName;
		FTextureMemoryStats Stats;
		RHIGetTextureMemoryStats(Stats);
		const double Memory = FMath::Max(static_cast<double>(Stats.DedicatedVideoMemory), 0.0) / (1024.0 * 1024.0 * 1024.0);
		const PeakCore::QualityLevel Found = PeakCore::QualityFor(TCHAR_TO_UTF8(*Card), Memory);
		UE_LOG(LogTemp, Display, TEXT("Peak: graphics card %s with %.1f GB gets %s"), *Card, Memory, ANSI_TO_TCHAR(PeakCore::QualityName(Found)));
		return Found;
	}();
	return Level;
}

APeakQuality::APeakQuality()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true; // the menu pauses the game, and a new level should show behind it
	PrimaryActorTick.TickInterval = 0.25f;
}

void APeakQuality::Choose(int32 Level)
{
	Chosen = Level;
	Apply();
}

void APeakQuality::SetBrightness(float Brightness)
{
	Gamma = Brightness;
	for (TActorIterator<APeakSky> It(GetWorld()); It; ++It)
	{
		It->SetBrightness(Gamma);
	}
}

void APeakQuality::Apply()
{
	using namespace PeakQualityDetail;
	using PeakCore::QualityLevel;
	const QualityLevel Level = PeakCore::QualityToUse(CVarPeakQuality.GetValueOnGameThread(), PeakCore::QualityToUse(Chosen, Peak::AutomaticQuality()));
	const PeakCore::Features Wanted = Wish();
	// Asked for first: the engine only says that the card traces rays while they are switched on.
	const bool bAsk = PeakCore::FeaturesFor(Level, Wanted, true).Rays;
	if (static_cast<int32>(Level) != Applied || bAsk != bAskedForRays)
	{
		bAskedForRays = bAsk;
		SetEngine(TEXT("r.RayTracing.Enable"), bAsk ? 1.0 : 0.0);
	}
	const PeakCore::Features On = PeakCore::FeaturesFor(Level, Wanted, bAsk && IsRayTracingEnabled());
	if (static_cast<int32>(Level) == Applied && On == AppliedFeatures)
	{
		return;
	}
	Applied = static_cast<int32>(Level);
	AppliedFeatures = On;
	Current = Level;
	Running = On;
	for (const PeakCore::EngineSetting& Setting : PeakCore::EngineSettings)
	{
		SetEngine(ANSI_TO_TCHAR(Setting.Name), PeakCore::ValueOf(Setting, Level, On));
	}
	for (TActorIterator<APeakSky> It(GetWorld()); It; ++It)
	{
		It->SetQuality(Peak::Quality(), PeakCore::LensFor(Level, On));
		It->SetBrightness(Gamma);
	}
	for (TActorIterator<APeakCity> It(GetWorld()); It; ++It)
	{
		It->SetRealLamps(On.RealLamps, On.WindowLight);
		It->SetNanite(On.Nanite);
	}
	ShareShadows();
	UE_LOG(LogTemp, Display, TEXT("Peak: graphics %s. Lumen %s, rays %s, MegaLights %s, Nanite %s, virtual shadows %s, real lamps %s, window light %s"), ANSI_TO_TCHAR(PeakCore::QualityName(Level)),
		OnOff(On.Lumen), OnOff(On.Rays), OnOff(On.MegaLights), OnOff(On.Nanite), OnOff(On.VirtualShadows), OnOff(On.RealLamps), OnOff(On.WindowLight));
	if (bAsk && !On.Rays)
	{
		UE_LOG(LogTemp, Warning, TEXT("Peak: this card or its driver traces no rays, so only the %d nearest lamps throw shadows"), Peak::Quality().ShadowedLamps);
	}
}

void APeakQuality::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Apply(); // does nothing unless a console variable was changed
	ShareShadows();
}

void APeakQuality::ShareShadows()
{
	const int32 Wanted = Peak::Features().RealLamps ? 0 : Peak::Quality().ShadowedLamps; // real lamps all have them
	if (Wanted == 0 && ShadowedLamps.IsEmpty())
	{
		return;
	}
	if (!bLampsFound)
	{
		for (TActorIterator<APeakCity> It(GetWorld()); It; ++It)
		{
			TArray<USpotLightComponent*> Found;
			It->GetComponents(Found);
			for (USpotLightComponent* Lamp : Found)
			{
				CityLamps.Add(Lamp);
			}
			bLampsFound = true;
		}
	}
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player || !Player->PlayerCameraManager)
	{
		return;
	}
	const FVector Eye = Player->PlayerCameraManager->GetCameraLocation();
	struct FCandidate { USpotLightComponent* Lamp; double Distance; };
	TArray<FCandidate> Near;
	for (const TWeakObjectPtr<USpotLightComponent>& Weak : CityLamps)
	{
		USpotLightComponent* Lamp = Weak.Get();
		if (!Lamp || !Lamp->IsVisible())
		{
			continue;
		}
		// Lamps of other storeys are behind a floor, so height counts more.
		FVector Way = Lamp->GetComponentLocation() - Eye;
		Way.Z *= 2.5;
		const double Distance = Way.Size() * (ShadowedLamps.Contains(Weak) ? PeakQualityDetail::Loyalty : 1.0);
		if (Distance < PeakQualityDetail::LampSight)
		{
			Near.Add({Lamp, Distance});
		}
	}
	Near.Sort([](const FCandidate& A, const FCandidate& B) { return A.Distance < B.Distance; });

	TArray<TWeakObjectPtr<USpotLightComponent>> Next;
	for (int32 Index = 0; Index < FMath::Min(Near.Num(), Wanted); ++Index)
	{
		Next.Add(Near[Index].Lamp);
	}
	// Each change makes the renderer rebuild the light, so only those that change are touched.
	for (const TWeakObjectPtr<USpotLightComponent>& Weak : ShadowedLamps)
	{
		if (USpotLightComponent* Lamp = Weak.Get(); Lamp && !Next.Contains(Weak))
		{
			Lamp->SetCastShadows(false);
		}
	}
	for (const TWeakObjectPtr<USpotLightComponent>& Weak : Next)
	{
		if (!ShadowedLamps.Contains(Weak))
		{
			Weak->SetCastShadows(true);
		}
	}
	ShadowedLamps = MoveTemp(Next);
}
