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

static TAutoConsoleVariable<int32> CVarPeakQuality(TEXT("peak.Quality"), -1, TEXT("0 Low, 1 Medium, 2 High, 3 Ultra. -1 leaves it to the settings menu."));

namespace PeakQualityDetail
{
static PeakCore::QualityLevel Current = PeakCore::QualityLevel::Low;
constexpr double LampSight = 2200.0; // further away nobody misses the shadows
constexpr double Loyalty = 0.75;     // a lamp that has shadows keeps them until another is clearly nearer
}

const PeakCore::QualityProfile& Peak::Quality()
{
	return PeakCore::ProfileOf(PeakQualityDetail::Current);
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
	using namespace PeakCore;
	const QualityLevel Level = QualityToUse(CVarPeakQuality.GetValueOnGameThread(), QualityToUse(Chosen, Peak::AutomaticQuality()));
	if (static_cast<int32>(Level) == Applied)
	{
		return;
	}
	Applied = static_cast<int32>(Level);
	PeakQualityDetail::Current = Level;
	for (const EngineSetting& Setting : EngineSettings)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(ANSI_TO_TCHAR(Setting.Name)))
		{
			// Above the ini files and device profiles, below what somebody types into the console.
			Variable->Set(*FString::SanitizeFloat(Setting.Value[Applied], 0), ECVF_SetByGameOverride);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("Peak: this engine has no %s"), ANSI_TO_TCHAR(Setting.Name));
		}
	}
	for (TActorIterator<APeakSky> It(GetWorld()); It; ++It)
	{
		It->SetQuality(Peak::Quality());
		It->SetBrightness(Gamma);
	}
	ShareShadows();
	UE_LOG(LogTemp, Display, TEXT("Peak: graphics %s"), ANSI_TO_TCHAR(QualityName(Level)));
}

void APeakQuality::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Apply(); // does nothing unless peak.Quality was changed
	ShareShadows();
}

void APeakQuality::ShareShadows()
{
	const int32 Wanted = Peak::Quality().ShadowedLamps;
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
