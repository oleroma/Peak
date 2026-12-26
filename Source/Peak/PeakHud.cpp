#include "PeakHud.h"

#include "Async/ParallelFor.h"
#include "BatchedElements.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Core/Lean.h"
#include "Core/Screens.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PeakCharacter.h"
#include "PeakGameMode.h"
#include "PeakPlayerController.h"
#include "PeakPlayground.h"
#include "PeakStory.h"
#include "PeakTuner.h"
#include "PeakTypes.h"
#include "Rendering/SlateRenderer.h"

using namespace PeakCore;

namespace PeakHudStyle
{
constexpr double LinesPerEm = 1.172; // height of a line of Roboto over its size
constexpr double SpeechY = 940.0; // below the gun and whatever it points at
constexpr double HitSeconds = 1.1;
constexpr double TitleFade = 1.6;
constexpr double WorldStays = 4.0; // seconds behind the lights, for what the first pictures of a level still load
constexpr float LightsMaxFps = 120.0f;
constexpr int32 SoftAcross = 32; // texels of a soft edge

static std::string Text(const FString& Words)
{
	return std::string(TCHAR_TO_UTF8(*Words));
}

static FString Text(const std::string& Words)
{
	return FString(UTF8_TO_TCHAR(Words.c_str()));
}

/** The narrow letters of the start screen, read from Content/Menu. Null without the file. */
static UFont* TallFont()
{
	static UFont* const Made = []() -> UFont*
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("Menu/Antonio-Light.ttf");
		if (!FPaths::FileExists(Path))
		{
			UE_LOG(LogTemp, Warning, TEXT("Peak: no letters for the start screen in %s."), *Path);
			return nullptr;
		}
		UFont* Letters = NewObject<UFont>(GetTransientPackage(), NAME_None, RF_Transient);
		Letters->AddToRoot();
		Letters->FontCacheType = EFontCacheType::Runtime;
		Letters->GetMutableInternalCompositeFont().DefaultTypeface.AppendFont(TEXT("Regular"), Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		return Letters;
	}();
	return Made;
}

/** Pixels is the height of a line on the screen. */
static FSlateFontInfo Font(double Pixels, Face Weight)
{
	if (UFont* const Tall = Weight == Face::Tall ? TallFont() : nullptr)
	{
		return FSlateFontInfo(Tall, static_cast<float>(Pixels / LinesPerEm * 0.75), TEXT("Regular"));
	}
	const FName Name = Weight == Face::Bold ? FName(TEXT("Bold")) : Weight == Face::Light ? FName(TEXT("Light")) : FName(TEXT("Regular"));
	// The same Roboto as FCoreStyle's, but as an asset: the canvas draws nothing at all from a font without one.
	return FSlateFontInfo(GEngine->GetLargeFont(), static_cast<float>(Pixels / LinesPerEm * 0.75), Name); // in points, at 96 to the inch
}

static const char* CauseText(CauseOfDeath Cause)
{
	switch (Cause)
	{
	case CauseOfDeath::BloodLoss: return "You bled to death";
	case CauseOfDeath::HeartFailure: return "Your heart stopped";
	case CauseOfDeath::Suffocation: return "You suffocated";
	case CauseOfDeath::Fall: return "The fall killed you";
	default: return "You died";
	}
}
}

float APeakHud::FReading::Update(bool bMatters, float Stay, float Delta)
{
	Seconds = bMatters ? Stay : FMath::Max(Seconds - Delta, 0.0f);
	// Quickly in, slowly out.
	Shown = FMath::Clamp(Shown + (Seconds > 0.0f ? Delta / 0.12f : -Delta / 0.9f), 0.0f, 1.0f);
	return Shown;
}

void APeakHud::DrawHUD()
{
	Super::DrawHUD();
	APeakPlayerController* Controls = Cast<APeakPlayerController>(GetOwningPlayerController());
	if (!Canvas || !Controls || Canvas->ClipY < 1.0f || !FSlateApplication::IsInitialized())
	{
		return;
	}
	Unit = Canvas->ClipY / static_cast<float>(Sheet::Height);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const double Scale = Unit;
	Sheet Page(Canvas->ClipX / Scale, [Measure, Scale](const std::string& Words, double Size, Face Weight)
	{
		return static_cast<double>(Measure->Measure(PeakHudStyle::Text(Words), PeakHudStyle::Font(Size * Scale, Weight)).X) / Scale;
	});

	const APeakGameMode* Mode = APeakGameMode::Get(this);
	const APeakStory* Story = Mode ? Mode->Story() : nullptr;
	HideWorld(Controls->IsMenuOpen() && Story && Story->IsAtTitle() && Lights.Ready() && TitleFor > PeakHudStyle::WorldStays && !Controls->IsWaitingToPlay());
	if (Controls->IsMenuOpen())
	{
		DrawMenus(Page, *Controls, Story);
	}
	else
	{
		if (const APeakCharacter* Body = Cast<APeakCharacter>(Controls->GetPawn()))
		{
			DrawFeltAim(*Body);
		}
		DrawPlay(Page, *Controls, Story);
		if (FPeakTuner* Tuner = Controls->GetTuner())
		{
			Tuner->Draw(*this, Page, Unit);
		}
	}
	Spots = Page.Spots;
	Paint(Page);
	if (Controls->IsMenuOpen() && Controls->IsPointerVisible())
	{
		DrawPointer(FVector2D(Canvas->ClipX * 0.5 + Controls->GetPointer().X * Unit, Controls->GetPointer().Y * Unit));
	}
	else if (const FPeakTuner* Tuner = Controls->GetTuner(); !Controls->IsMenuOpen() && Tuner && Tuner->HasMouse())
	{
		DrawPointer(Tuner->GetPointer() * Unit);
	}
}

void APeakHud::Paint(const Sheet& Page)
{
	for (const PeakCore::Mark& Entry : Page.Marks) // every engine object has a Mark of its own
	{
		const FLinearColor Ink(static_cast<float>(Entry.Ink.R), static_cast<float>(Entry.Ink.G), static_cast<float>(Entry.Ink.B), static_cast<float>(Entry.Ink.A));
		if (Entry.Words.empty())
		{
			const double High = Entry.H * Unit, Wide = Entry.W * Unit;
			// Thin lines stay one whole pixel in a small window.
			DrawRect(Ink, static_cast<float>(Entry.X * Unit), static_cast<float>(Entry.Y * Unit), static_cast<float>(FMath::Max(Wide, 1.0)), static_cast<float>(FMath::Max(High, 1.0)));
			continue;
		}
		// Whole pixels keep the letters sharp.
		const FVector2D Place(FMath::RoundToDouble(Entry.X * Unit), FMath::RoundToDouble(Entry.Y * Unit));
		FCanvasTextItem Item(Place, FText::FromString(PeakHudStyle::Text(Entry.Words)), PeakHudStyle::Font(Entry.Size * Unit, Entry.Weight), Ink);
		Item.EnableShadow(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f * Ink.A)); // readable against the sky
		Canvas->DrawItem(Item);
	}
}

void APeakHud::DrawPointer(const FVector2D& Tip)
{
	const double Scale = Unit;
	FCanvasTriangleItem Arrow(Tip, Tip + FVector2D(0.0, 24.0) * Scale, Tip + FVector2D(17.0, 17.0) * Scale, GWhiteTexture);
	Arrow.SetColor(FLinearColor(0.86f, 0.86f, 0.82f, 1.0f));
	Canvas->DrawItem(Arrow);
}

void APeakHud::HideWorld(bool bHide)
{
	UGameViewportClient* const View = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (!View || !GEngine || bHide == bWorldHidden)
	{
		return;
	}
	bWorldHidden = bHide;
	View->bDisableWorldRendering = bHide;
	if (bHide)
	{
		FormerMaxFps = GEngine->GetMaxFPS();
	}
	GEngine->SetMaxFPS(bHide ? (FormerMaxFps > 0.0f ? FMath::Min(FormerMaxFps, PeakHudStyle::LightsMaxFps) : PeakHudStyle::LightsMaxFps) : FormerMaxFps);
}

void APeakHud::EndPlay(const EEndPlayReason::Type Reason)
{
	HideWorld(false);
	Super::EndPlay(Reason);
}

/** White that is bright in the middle and dark at the rim: a line with one row, a round spot with as many rows as columns. */
static UTexture2D* MakeSoft(int32 Rows)
{
	constexpr int32 Across = PeakHudStyle::SoftAcross;
	UTexture2D* const Soft = UTexture2D::CreateTransient(Across, Rows, PF_B8G8R8A8);
	if (!Soft)
	{
		return nullptr;
	}
	Soft->SRGB = false;
	Soft->Filter = TF_Bilinear;
	Soft->AddressX = Soft->AddressY = TA_Clamp;
	FTexture2DMipMap& Mip = Soft->GetPlatformData()->Mips[0];
	FColor* const Texels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
	for (int32 Texel = 0; Texel < Across * Rows; ++Texel)
	{
		const double OffX = (Texel % Across + 0.5) / Across * 2.0 - 1.0, OffY = (Texel / Across + 0.5) / Rows * 2.0 - 1.0;
		// The canvas turns linear light into what the screen shows, so this is the wanted curve to the power of 2.2.
		const double Shown = FMath::Square(FMath::Max(0.0, 1.0 - OffX * OffX - OffY * OffY));
		const uint8 Value = static_cast<uint8>(FMath::RoundToInt(255.0 * FMath::Pow(Shown, 2.2)));
		Texels[Texel] = FColor(Value, Value, Value, 255);
	}
	Mip.BulkData.Unlock();
	Soft->UpdateResource();
	return Soft;
}

void APeakHud::DrawLights(const Sheet& Page, const APeakPlayerController& Controls, bool bHome)
{
	const bool bPlaying = Controls.IsWaitingToPlay();
	Lights.Leave(bPlaying);
	Lights.Step(RenderDelta, Controls.GetTrialLean());
	if (bHome && Controls.GetMenuRow() != LastMenuRow)
	{
		LastMenuRow = Controls.GetMenuRow();
		Lights.Pluck(Screens::HomeTop + Screens::HomeRow * (LastMenuRow + 0.5), 0.6);
	}
	if (!SoftLine)
	{
		SoftLine = MakeSoft(1);
	}
	if (!SoftDot)
	{
		SoftDot = MakeSoft(PeakHudStyle::SoftAcross);
	}
	DrawRect(FLinearColor(0.0007f, 0.0009f, 0.0024f), 0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY);
	if (!SoftLine || !SoftDot || !SoftLine->GetResource() || !SoftDot->GetResource())
	{
		return;
	}

	LightArt::Calm Words;
	if (bHome)
	{
		Words = {Screens::TitleTop - 6.0, 880.0, 260.0, Screens::TitleTop + Screens::TitleHigh + 4.0, 430.0};
	}
	constexpr int32 Shares = 16;
	std::array<std::vector<LightDot>, Shares> Dots;
	const size_t Each = Lights.DotCount() / Shares + 1;
	ParallelFor(Shares, [this, &Dots, &Page, &Words, Each](int32 Index)
	{
		Dots[Index].reserve(Each);
		Lights.Shine(Each * Index, Each * (Index + 1), Page.Width, Words, Dots[Index]);
	});

	size_t Count = 0;
	for (const std::vector<LightDot>& Part : Dots)
	{
		Count += Part.size();
	}
	const auto Ink = [](const std::array<float, 3>& Shown)
	{
		const auto Linear = [](float Value) { Value = FMath::Clamp(Value, 0.0f, 1.0f); return Value * Value * (0.2f * Value + 0.8f); }; // near to the power of 2.2
		return FLinearColor(Linear(Shown[0]), Linear(Shown[1]), Linear(Shown[2]), 1.0f);
	};
	// Straight into the canvas' list: its own triangle item would copy a hundred bytes for every light twice.
	const auto Open = [this](const UTexture2D& Soft, int32 Triangles)
	{
		FBatchedElements* const List = Canvas->Canvas->GetBatchedElements(FCanvas::ET_Triangle, nullptr, Soft.GetResource(), SE_BLEND_Additive);
		List->AddReserveTriangles(Triangles, Soft.GetResource(), SE_BLEND_Additive);
		List->AddReserveVertices(Triangles * 3);
		return List;
	};
	const auto Corner = [](FBatchedElements& List, double X, double Y, double U, double V, const FLinearColor& Colour)
	{
		return List.AddVertex(FVector4(X, Y, 0.0, 1.0), FVector2D(U, V), Colour, FHitProxyId());
	};
	if (Count > 0)
	{
		const FTexture* const Texture = SoftDot->GetResource();
		FBatchedElements& List = *Open(*SoftDot, static_cast<int32>(Count));
		for (const std::vector<LightDot>& Part : Dots)
		{
			for (const LightDot& Dot : Part)
			{
				// One triangle round each spot. Beyond its rim the texture stays dark.
				constexpr double Aside = 1.7320508;
				const double X = Dot.X * Unit, Y = Dot.Y * Unit, Half = FMath::Max(Dot.Wide * Unit * 0.5, 1.0);
				const FLinearColor Colour = Ink(Dot.Ink);
				const int32 Top = Corner(List, X, Y - Half * 2.0, 0.5, -0.5, Colour);
				const int32 Right = Corner(List, X + Half * Aside, Y + Half, 0.5 + 0.5 * Aside, 1.0, Colour);
				const int32 Left = Corner(List, X - Half * Aside, Y + Half, 0.5 - 0.5 * Aside, 1.0, Colour);
				List.AddTriangle(Top, Right, Left, Texture, SE_BLEND_Additive);
			}
		}
	}
	if (bHome)
	{
		std::vector<LightStrip> Strips;
		Lights.Write({Page.Width * 0.5, Screens::TitleTop, Screens::TitleHigh}, (TitleFor - 0.6) / 2.8, Strips);
		if (!Strips.empty())
		{
			const FTexture* const Texture = SoftLine->GetResource();
			FBatchedElements& List = *Open(*SoftLine, static_cast<int32>(Strips.size() * 2));
			for (const LightStrip& Strip : Strips) // they all stand upright
			{
				const double X = Strip.X0 * Unit, Half = FMath::Max(Strip.Wide * Unit * 0.5, 1.0), Top = Strip.Y0 * Unit, Bottom = Strip.Y1 * Unit;
				const FLinearColor Above = Ink(Strip.From), Below = Ink(Strip.To);
				const int32 A = Corner(List, X - Half, Top, 0.0, 0.5, Above), B = Corner(List, X + Half, Top, 1.0, 0.5, Above);
				const int32 C = Corner(List, X - Half, Bottom, 0.0, 0.5, Below), D = Corner(List, X + Half, Bottom, 1.0, 0.5, Below);
				List.AddTriangle(A, B, C, Texture, SE_BLEND_Additive);
				List.AddTriangle(C, B, D, Texture, SE_BLEND_Additive);
			}
		}
	}
}

void APeakHud::DrawMenus(Sheet& Page, APeakPlayerController& Controls, const APeakStory* Story)
{
	const bool bTitle = Story && Story->IsAtTitle();
	if (bTitle && !bLightsTried)
	{
		bLightsTried = true;
		TArray<uint8> Bytes;
		const FString Path = FPaths::ProjectContentDir() / TEXT("Menu/Lights.bin");
		if (!FPaths::FileExists(Path) || !FFileHelper::LoadFileToArray(Bytes, *Path) || !Lights.Read(Bytes.GetData(), static_cast<size_t>(Bytes.Num())))
		{
			UE_LOG(LogTemp, Warning, TEXT("Peak: no lights for the start screen in %s."), *Path);
		}
	}
	const bool bLights = bTitle && Lights.Ready();
	if (bLights)
	{
		DrawLights(Page, Controls, Controls.GetMenuPage() == MenuPage::Home);
	}
	switch (Controls.GetMenuPage())
	{
	case MenuPage::Controls:
		Screens::DrawControls(Page, Controls.GetHands(), PeakHudStyle::Text(Controls.DescribeDevice()), !bTitle);
		break;
	case MenuPage::Credits:
		Controls.SetCreditRows(Screens::DrawCredits(Page, Controls.GetCredits(), Controls.GetFirstCredit(), Controls.GetHands()));
		break;
	default:
	{
		Screens::MenuView View = Controls.DescribeMenu();
		View.Lights = bLights;
		if (bLights)
		{
			const std::array<double, 3> Colour = Lights.Accent();
			View.Shown = 1.0 - Lights.Gone();
			View.Accent = Tint::Of(Colour[0] * 255.0, Colour[1] * 255.0, Colour[2] * 255.0);
		}
		Screens::DrawMenu(Page, View);
		break;
	}
	}
	if (bTitle)
	{
		// The first pictures of a level are still being put together.
		TitleFor += FMath::Min(static_cast<double>(RenderDelta), 0.05);
		Page.Box(0.0, 0.0, Page.Width, Sheet::Height, Tint{0.0, 0.0, 0.0, 1.0 - FMath::SmoothStep(0.3, PeakHudStyle::TitleFade, TitleFor)});
	}
}

void APeakHud::DrawPlay(Sheet& Page, const APeakPlayerController& Controls, const APeakStory* Story)
{
	const APeakCharacter* Body = Cast<APeakCharacter>(GetOwningPawn());
	const double Dark = Story ? (Story->IsAtTitle() ? 1.0 : Story->Black()) : 0.0;
	Page.Box(0.0, 0.0, Page.Width, Sheet::Height, Tint{0.0, 0.0, 0.0, Dark});
	if (Story && Story->Act() == EPeakAct::End)
	{
		const Tally& Result = Story->Result();
		Screens::EndView View;
		View.Seconds = Story->ActSeconds();
		View.Time = Result.Seconds;
		View.Shots = static_cast<int>(Result.Shots());
		View.Hits = static_cast<int>(Result.Hits());
		View.Deaths = static_cast<int>(Result.Deaths);
		View.Hands = Controls.GetHands();
		Screens::DrawEnd(Page, View);
		return;
	}
	const bool bBeforeWaking = Story && Story->Act() < EPeakAct::Waking; // a party needs no wounds on the screen
	if (Body && !bBeforeWaking)
	{
		Page.Box(0.0, 0.0, Page.Width, Sheet::Height, Tint{0.0, 0.0, 0.0, FMath::Clamp(1.0 - Body->Body().GetFunction().Vision, 0.0, 1.0)});
		const double Strength = 1.0 - Controls.GetWitness().SinceHit() / PeakHudStyle::HitSeconds;
		if (Strength > 0.0 && Controls.GetWitness().LastHit().bShot)
		{
			Screens::DrawHit(Page, Controls.GetWitness().LastHit().Side, Controls.GetWitness().LastHit().Ahead, Strength);
		}
		if (!Body->IsActive())
		{
			DrawLoss(Page, Controls, *Body);
			return;
		}
		GoneFor = 0.0;
		Screens::DrawLean(Page, Body->LeanDeg() / LeanPose::FullLeanDeg, LeanShown.Update(FMath::Abs(Body->LeanDeg()) > 1.5, 0.5f, RenderDelta));
		DrawVitals(Page, *Body);
		if (Body->IsArmed())
		{
			DrawWeapon(Page, *Body);
		}
	}
	if (!bBeforeWaking)
	{
		DrawStatus(Page, Controls, Story != nullptr);
	}
	DrawWords(Page, Controls, Story);
	if (const APeakGameMode* const Mode = APeakGameMode::Get(this); Mode && Mode->Playground())
	{
		const double ToPage = Sheet::Height / FMath::Max(static_cast<double>(Canvas->ClipY), 1.0);
		for (const APeakCharacter* const Man : Mode->Playground()->Invaders())
		{
			if (!IsValid(Man) || !Man->IsActive())
			{
				continue;
			}
			const FVector Feet = Man->BodyFrame().GetLocation();
			const double Tall = Man->bIsCrouched ? 125.0 : 175.0;
			const FVector Over = Canvas->Project(Feet + FVector(0.0, 0.0, Tall + 30.0));
			// Not through walls: his head or his chest has to be in sight.
			const FVector From = Controls.PlayerCameraManager ? Controls.PlayerCameraManager->GetCameraLocation() : Feet;
			const auto Hidden = [this, &From, &Feet](double Height)
			{
				return GetWorld()->LineTraceTestByObjectType(From, Feet + FVector(0.0, 0.0, Height), FCollisionObjectQueryParams(ECC_WorldStatic));
			};
			if (Over.Z > 0.0 && !(Hidden(Tall) && Hidden(Tall - 50.0)))
			{
				Page.Write(PeakHudStyle::Text(APeakPlayground::DescribeMan(*Man)), Over.X * ToPage, Over.Y * ToPage, 20.0, Man->MovesByModel() ? Screens::Ink : Screens::Quiet, 0.5);
			}
		}
		Page.Write(PeakHudStyle::Text(APeakPlayground::Describe()), Page.Width * 0.5, Screens::Margin, 40.0, Screens::Ink, 0.5);
		const bool bKeys = Controls.GetHands().Pad == InputDevice::Keyboard;
		Page.Write(bKeys ? "H turns our polish off and on.  N slows time down.  F2 has every polish step by itself." : "Up on the pad turns our polish off and on.  L1 and Share have slow motion and every polish step.", Page.Width * 0.5, Screens::Margin + 52.0, 22.0, Screens::Quiet, 0.5);
	}
}

void APeakHud::DrawWords(Sheet& Page, const APeakPlayerController& Controls, const APeakStory* Story)
{
	const HandsOn Hands = Controls.GetHands();
	std::string Hint = LessonText(Controls.GetLesson());
	if (Story)
	{
		const FString Goal = Story->Objective();
		const bool bNew = Goal != LastGoal;
		LastGoal = Goal;
		Screens::DrawGoal(Page, PeakHudStyle::Text(Goal), GoalShown.Update(bNew, 8.0f, RenderDelta));
		Screens::DrawSpeech(Page, PeakHudStyle::Text(Story->Subtitle()), PeakHudStyle::SpeechY);
		if (Story->CanSkip())
		{
			const char* Key = Hands.Pad == InputDevice::Keyboard ? "[Enter] Skip" : Hands.Pad == InputDevice::SonyPad ? "[Share] Skip" : "[View] Skip";
			Screens::WriteKeys(Page, Key, Page.Width - Screens::Margin, Sheet::Height - Screens::Margin - Screens::Smallest, Screens::Smallest, Screens::Quiet, 1.0);
		}
		if (Controls.ShowsHints() && !Story->Hint().IsEmpty())
		{
			Hint = PeakHudStyle::Text(Story->Hint());
		}
	}
	const float Shown = HintShown.Update(!Hint.empty(), 0.0f, RenderDelta * 2.0f);
	LastHint = Hint.empty() ? LastHint : Hint; // it stays while it fades
	Screens::DrawHint(Page, LastHint, Hands, Shown);
}

void APeakHud::DrawVitals(Sheet& Page, const APeakCharacter& Body)
{
	const Physiology& Vitals = Body.Body();
	Screens::BodyView View;
	View.BloodShare = Vitals.BloodMl() / Physiology::FullBloodMl;
	View.BleedingMlPerSec = Vitals.ExternalBleedingMlPerSec();
	View.InsideMlPerSec = Vitals.BleedingMlPerSec() - Vitals.ExternalBleedingMlPerSec();
	View.HeartRate = Vitals.HeartRate();
	View.Oxygen = Vitals.Oxygen();
	View.Treating = Vitals.Treating();
	View.Treated = Vitals.TreatmentProgress();
	for (const Wound& Entry : Vitals.Wounds())
	{
		const int32 Where = static_cast<int32>(Entry.Where);
		View.Hurt[Where] = FMath::Max(View.Hurt[Where], 0.35);
		View.Bleeds[Where] |= !Entry.Treated && Entry.External > 0.0;
	}
	for (const Zone Limb : {Zone::LeftArm, Zone::RightArm, Zone::LeftLeg, Zone::RightLeg})
	{
		const int32 Where = static_cast<int32>(Limb);
		View.Hurt[Where] = FMath::Max(View.Hurt[Where], Vitals.LimbDamage(Limb));
		View.Broken[Where] = Vitals.Broken(Limb);
	}
	// A healthy body feels like nothing. The figure comes with the first drop of blood lost.
	const bool bMatters = Vitals.BleedingMlPerSec() >= 0.05 || Vitals.Treating() || Vitals.LegWoundOpen() || Vitals.BloodMl() < LastBlood - 0.5
		|| View.Oxygen < 0.92 || View.BloodShare < 0.8;
	LastBlood = Vitals.BloodMl();
	BeatPhase = FMath::Fmod(BeatPhase + RenderDelta * View.HeartRate / 60.0, 1.0);
	Screens::DrawBody(Page, View, VitalsShown.Update(bMatters, 6.0f, RenderDelta), 0.5 + 0.5 * FMath::Cos(BeatPhase * UE_DOUBLE_TWO_PI));
}

void APeakHud::DrawFeltAim(const APeakCharacter& Body)
{
	if (Body.FeltAim().Strength() <= 0.0 || !PlayerOwner)
	{
		return;
	}
	FVector Eye;
	FRotator Look;
	PlayerOwner->GetPlayerViewPoint(Eye, Look);
	// How wide the picture really is comes from the picture: the camera's angle may count for its height.
	const FVector2D Middle(Canvas->ClipX * 0.5, Canvas->ClipY * 0.5);
	const double Aside = (Canvas->Project(Eye + Look.RotateVector(FVector(100.0, 50.0, 0.0))).X - Middle.X) / Middle.X;
	if (Aside <= 0.0)
	{
		return;
	}
	const double Fov = 2.0 * FMath::RadiansToDegrees(FMath::Atan(0.5 / Aside));
	const auto Paint = [&](const std::vector<HandLinePiece>& Pieces)
	{
		for (const HandLinePiece& Piece : Pieces)
		{
			FCanvasLineItem Line(Middle + FVector2D(Piece.X0, Piece.Y0) * Middle.X, Middle + FVector2D(Piece.X1, Piece.Y1) * Middle.X);
			Line.LineThickness = static_cast<float>(FMath::Max(Piece.Wide * Middle.X, 1.0));
			Line.SetColor(FLinearColor(1.0f, 0.93f, 0.78f, static_cast<float>(Piece.Alpha)));
			Line.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Line);
		}
	};
	const auto Seen = [&Look](const FVector& Way) { return Peak::ToCore(Look.UnrotateVector(Way)); };
	Paint(Body.FeltAim().Draw(Seen(Body.MuzzleLocation() - Eye), Seen(Body.BoreDirection()), Fov));

	const FTransform Gun = Body.GunPlace();
	const ShapeFrame Held{Seen(Gun.GetLocation() - Eye), Seen(Gun.GetUnitAxis(EAxis::X)), Seen(Gun.GetUnitAxis(EAxis::Y)), Seen(Gun.GetUnitAxis(EAxis::Z))};
	FCollisionQueryParams Skip(NAME_None, false, &Body);
	Paint(Outline.Draw(Body.GunShown(), Held, Body.GunPosed(), Fov, Body.FeltAim().Strength(), [&](const Vec3& At)
	{
		FHitResult Wall;
		return GetWorld()->LineTraceSingleByChannel(Wall, Eye, Eye + Look.RotateVector(Peak::ToUnreal(At)), ECC_Visibility, Skip);
	}));
}

void APeakHud::DrawWeapon(Sheet& Page, const APeakCharacter& Body)
{
	const WeaponAction& Gun = Body.Weapon();
	const bool bChanged = &Gun != LastGun || Gun.Ammo() != LastRounds;
	LastGun = &Gun;
	LastRounds = Gun.Ammo();
	Screens::GunView View;
	View.Name = Gun.Spec().Name;
	View.Rounds = Gun.Ammo();
	View.Magazine = Gun.Spec().MagazineSize;
	View.Reloading = Gun.Reloading();
	const bool bLow = View.Rounds * 4 <= View.Magazine;
	Screens::DrawGun(Page, View, WeaponShown.Update(bChanged || bLow || View.Reloading, 3.5f, RenderDelta));
	const double Down = Body.GunDown(), Seen = 1.0 - Body.Peeking().Blind();
	if (Down * Seen > 0.0)
	{
		Screens::DrawCross(Page, Down * Seen, Body.GunWouldRise());
	}
	Screens::DrawDot(Page, (1.0 - Down) * (1.0 - Ramp(Body.SightsUp(), 0.0, 0.3)) * (1.0 - Body.Peeking().Blind())); // it marks where a gun shoots that the eye follows
}

void APeakHud::DrawLoss(Sheet& Page, const APeakPlayerController& Controls, const APeakCharacter& Body)
{
	const Physiology& Vitals = Body.Body();
	const FPeakWitness& Witness = Controls.GetWitness();
	const FPeakWitness::FHit& Hit = Witness.LastHit();
	const CauseOfDeath Cause = Vitals.Death();
	Screens::DeathView View;
	View.Unconscious = Vitals.Alive() && !Vitals.Dying();
	GoneFor = View.Unconscious ? 0.0 : GoneFor + RenderDelta;
	View.Seconds = View.Unconscious ? Witness.DownFor() : GoneFor;
	View.Cause = PeakHudStyle::CauseText(Cause);
	View.Slowly = Cause == CauseOfDeath::BloodLoss || Cause == CauseOfDeath::Suffocation;
	View.Shot = Hit.bShot && Cause != CauseOfDeath::Fall;
	View.Where = Hit.Where;
	View.Gun = GetWeapon(Hit.Gun).Name;
	View.Metres = Hit.Metres;
	View.Side = Hit.Side;
	View.Ahead = Hit.Ahead;
	View.SeenShare = Hit.SeenShare;
	View.SeenSeconds = Hit.SeenSeconds;
	View.CanReturn = true;
	View.Hands = Controls.GetHands();
	Screens::DrawDeath(Page, View);
}

void APeakHud::DrawStatus(Sheet& Page, const APeakPlayerController& Controls, bool bStory)
{
	const double Right = Page.Width - Screens::Margin;
	const FString Status = Controls.DescribeDevice();
	const float Known = StatusShown.Update(!LastStatus.IsEmpty() && Status != LastStatus, 4.0f, RenderDelta);
	LastStatus = Status;
	Page.Write(PeakHudStyle::Text(Status), Right, Screens::Margin, 23.0, Screens::Quiet.Faded(Known), 1.0);
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	if (Mode && !bStory) // the story keeps no score
	{
		const float Fresh = KillsShown.Update(Mode->Kills() != LastKills, 4.0f, RenderDelta);
		LastKills = Mode->Kills();
		Page.Write(Screens::Say("Kills  %d", static_cast<int>(LastKills)), Right, Screens::Margin + 36.0, 27.0, Screens::Ink.Faded(Fresh), 1.0);
	}
}
