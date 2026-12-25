#include "PeakTuner.h"

#include "Core/Cheats.h"
#include "Core/PadReports.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PeakBot.h"
#include "PeakCharacter.h"
#include "PeakGameMode.h"
#include "PeakHud.h"
#include "PeakPlayerController.h"
#include "PeakTypes.h"

#include <initializer_list>

using namespace PeakCore;

namespace PeakTunerDetail
{
static FString FilePath()
{
	return FPaths::ProjectSavedDir() / TEXT("PeakTuning.txt");
}

static std::string Narrow(const FString& Words)
{
	return std::string(TCHAR_TO_UTF8(*Words));
}

static FString Widen(const std::string& Words)
{
	return FString(UTF8_TO_TCHAR(Words.c_str()));
}

static const char* MoodName(CrewMood Mood)
{
	switch (Mood)
	{
	case CrewMood::Searching: return "Searching";
	case CrewMood::Suspicious: return "Suspicious";
	case CrewMood::Fighting: return "Fighting";
	case CrewMood::Hunting: return "Hunting";
	default: return "Calming down";
	}
}
}

FPeakTuner::FPeakTuner(APeakPlayerController& InControls) : Controls(InControls)
{
	AddLinks();
	// Once per start: the values live on through a new level. Tests that play by themselves get the game as it is meant to be.
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		if (!FParse::Param(FCommandLine::Get(), TEXT("PeakNoTitle")))
		{
			Load();
		}
	}
	ApplyAll();
}

FPeakTuner::~FPeakTuner()
{
	Window.Shut(); // one's own values, if the defaults were being tried
	Save();
}

void FPeakTuner::AddLinks()
{
	const auto Setting = [this](const char* Section, const char* Name, float* Value, double Default, double Low, double High, double Step, const char* Unit, const char* Note, bool bPicture)
	{
		Links.push_back(std::make_unique<TunedLink>(Section, Name, Default, Low, High, Step, Unit, Note, [Value] { return static_cast<double>(*Value); }, [this, Value, bPicture](double Wanted)
		{
			*Value = static_cast<float>(Wanted);
			Controls.bSettingsChanged = true;
			if (bPicture)
			{
				Controls.ApplyDisplaySettings();
			}
			else
			{
				Controls.ApplyGyroSettings();
			}
		}));
	};
	const auto Switch = [this](const char* Section, const char* Name, bool* Value, bool bDefault, const char* Note, std::vector<const char*> Words = {"Off", "On"})
	{
		Links.push_back(std::make_unique<TunedLink>(Section, Name, bDefault ? 1.0 : 0.0, 0.0, 1.0, 1.0, "", Note, [Value] { return *Value ? 1.0 : 0.0; }, [this, Value](double Wanted)
		{
			*Value = Wanted > 0.5;
			Controls.bSettingsChanged = true;
			Controls.GyroLeanDeg = 0.0;
			Controls.Gyro.Recenter(); // as in the menu: the present grip is upright
			Controls.ApplyGyroSettings();
		}, std::move(Words)));
	};
	const auto Console = [this](const char* Section, const char* Name, const TCHAR* Variable, double Default, double Low, double High, double Step, const char* Note, std::vector<const char*> Words = {})
	{
		if (IConsoleVariable* Found = IConsoleManager::Get().FindConsoleVariable(Variable))
		{
			Links.push_back(std::make_unique<TunedLink>(Section, Name, Default, Low, High, Step, "", Note, [Found] { return static_cast<double>(Found->GetFloat()); },
				[Found](double Wanted) { Found->Set(static_cast<float>(Wanted), ECVF_SetByConsole); }, std::move(Words), true));
		}
	};
	APeakPlayerController& C = Controls;
	Setting("Gyro", "Turn", &C.GyroYawSensitivity, PeakDefaults::GyroYawSensitivity, 0.5, 12.0, 0.25, "x", "Degrees in the game for one of your hand.", false);
	Setting("Gyro", "Up and down", &C.GyroPitchSensitivity, PeakDefaults::GyroPitchSensitivity, 0.5, 12.0, 0.25, "x", "Degrees in the game for one of your hand.", false);
	Setting("Gyro", "Roll to lean", &C.GyroLeanSensitivity, PeakDefaults::GyroLeanSensitivity, 0.25, 4.0, 0.05, "x", "Degrees of lean for one of your hand.", false);
	Switch("Lean", "Lean follows", &C.bGyroLeanRate, false, "Ground: as far over as the phone is. Ratchet: adds up like turning.", {"Ground", "Ratchet"});
	Switch("Gyro", "Gyro", &C.bGyroOn, true, "Off: hold the shoulder button and lean with the right stick.");
	Setting("Mouse and stick", "Look while aiming", &C.AimSensitivityScale, PeakDefaults::AimSensitivityScale, 0.1, 1.5, 0.05, "x", "For mouse, stick and gyro. Leaning stays the same.", false);
	Setting("Mouse and stick", "Mouse", &C.MouseSensitivity, PeakDefaults::MouseSensitivity, 0.05, 10.0, 0.05, "x", "", false);
	Setting("Mouse and stick", "Stick, to the sides", &C.StickYawDegPerSec, PeakDefaults::StickYawDegPerSec, 60.0, 600.0, 10.0, "\xC2\xB0/s", "Pushed all the way.", false);
	Setting("Mouse and stick", "Stick, up and down", &C.StickPitchDegPerSec, PeakDefaults::StickPitchDegPerSec, 40.0, 400.0, 10.0, "\xC2\xB0/s", "Pushed all the way.", false);
	Setting("Mouse and stick", "Stick deadzone", &C.StickDeadzone, PeakDefaults::StickDeadzone, 0.0, 0.4, 0.01, "", "What a resting thumb may move it.", false);
	Setting("Mouse and stick", "Stick curve", &C.StickCurve, PeakDefaults::StickCurve, 1.0, 4.0, 0.1, "", "More is finer in the middle.", false);
	Setting("Lean", "Lean by key", &C.KeyLeanDepth, PeakDefaults::KeyLeanDepth, 0.2, 1.0, 0.05, "x", "How far Q and E lean, of the farthest lean.", false);
	Setting("Lean", "Speed of a key's lean", &C.KeyLeanSpeed, PeakDefaults::KeyLeanSpeed, 40.0, 600.0, 10.0, "\xC2\xB0/s", "The fastest that Q and E get.", false);
	Links.push_back(std::make_unique<TunedLink>("Graphics", "Quality", PeakDefaults::GraphicsLevel, -1.0, 3.0, 1.0, "", "From -1, chosen for the graphics card, over 0, low, to 3, ultra.",
		[&C] { return static_cast<double>(C.GraphicsLevel); }, [&C](double Wanted)
		{
			C.GraphicsLevel = FMath::RoundToInt32(Wanted);
			C.bSettingsChanged = true;
			C.ApplyDisplaySettings();
		}));
	Setting("Graphics", "Brightness", &C.Brightness, PeakDefaults::Brightness, 0.8, 1.5, 0.05, "x", "", true);
	Setting("Graphics", "Field of view", &C.FieldOfView, PeakDefaults::FieldOfView, 70.0, 110.0, 1.0, "\xC2\xB0", "From the hip.", true);
	Setting("Graphics", "Camera moves with steps", &C.CameraMotion, PeakDefaults::CameraMotion, 0.0, 1.0, 0.05, "x", "Also with landings and shots.", true);
	Console("Graphics", "Furniture seen from", TEXT("peak.PropSight"), 1.0, 0.2, 3.0, 0.1, "Distance at which things in rooms appear. Less is faster.");
	Console("Graphics", "City outside", TEXT("peak.Skyline"), 1.0, 0.0, 1.0, 1.0, "The burning city behind the towers.", {"Off", "On"});
	Console("Graphics", "Paper, ash and sparks", TEXT("peak.Drift"), 1.0, 0.0, 1.0, 1.0, "At the holes in the walls.", {"Off", "On"});
	Setting("Sound", "Volume", &C.SoundVolume, PeakDefaults::SoundVolume, 0.0, 1.0, 0.05, "x", "", true);
	Console("Sound", "Enemies call out", TEXT("peak.Voices"), 1.0, 0.0, 1.0, 1.0, "", {"Off", "On"});
	Console("Enemies", "How many in the arena", TEXT("peak.Bots"), 4.0, 0.0, 12.0, 1.0, "Without the story. In the story each has his place.");
}

void FPeakTuner::Load()
{
	FString Text;
	if (FFileHelper::LoadFileToString(Text, *PeakTunerDetail::FilePath()))
	{
		const Tuning::ReadResult Result = Tuning::Read(PeakTunerDetail::Narrow(Text));
		UE_LOG(LogTemp, Display, TEXT("Peak: %d tuned values from %s, %d not known"), Result.Taken, *PeakTunerDetail::FilePath(), Result.Unknown);
	}
}

void FPeakTuner::Save()
{
	if (!Window.NeedsSaving() || Window.IsComparing())
	{
		return;
	}
	if (FFileHelper::SaveStringToFile(PeakTunerDetail::Widen(Tuning::Write(false, true)), *PeakTunerDetail::FilePath(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		Window.WasSaved();
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("Peak: could not write %s"), *PeakTunerDetail::FilePath());
	}
	if (Controls.bSettingsChanged)
	{
		Controls.SaveConfig(); // the linked settings live there
		Controls.bSettingsChanged = false;
	}
}

void FPeakTuner::ApplyAll()
{
	Controls.ApplyGyroSettings();
	if (UWorld* World = Controls.GetWorld())
	{
		UGameplayStatics::SetGlobalTimeDilation(World, static_cast<float>(Cheats::GameSpeed.Now()));
	}
}

void FPeakTuner::Open()
{
	bMouse = Controls.GetHands().Pad == InputDevice::Keyboard;
	Window.Take();
}

void FPeakTuner::Update(uint32 PadHeld, uint32 PadFresh)
{
	bTook = false;
	if (Cheats::AllGuns)
	{
		if (APeakCharacter* Body = Cast<APeakCharacter>(Controls.GetPawn()))
		{
			for (int32 Index = 0; Index < static_cast<int32>(WeaponId::Count); ++Index)
			{
				if (!Body->HasWeapon(static_cast<WeaponId>(Index)))
				{
					Body->Give(static_cast<WeaponId>(Index));
				}
			}
		}
	}
	if (Controls.IsMenuOpen())
	{
		if (Window.InHand())
		{
			Window.LetGo();
			Save();
		}
		return;
	}
	const auto Fresh = [this](std::initializer_list<FKey> Keys)
	{
		for (const FKey& Key : Keys)
		{
			if (Controls.WasInputKeyJustPressed(Key))
			{
				return true;
			}
		}
		return false;
	};
	const auto Held = [this](std::initializer_list<FKey> Keys)
	{
		for (const FKey& Key : Keys)
		{
			if (Controls.IsInputKeyDown(Key))
			{
				return true;
			}
		}
		return false;
	};
	const bool bSony = Controls.HasSonyLayout();
	const bool bKey = Fresh({EKeys::F2});
	const bool bChord = bSony ? (PadHeld & PadL1) && (PadFresh & PadShare) : Held({EKeys::Gamepad_LeftShoulder}) && Fresh({EKeys::Gamepad_Special_Left});
	if (bKey || bChord)
	{
		bTook = true;
		if (Window.InHand())
		{
			Answer(TuneAsk::Close);
		}
		else
		{
			bMouse = bKey;
			Window.Take();
		}
		return;
	}
	if (!Window.InHand())
	{
		return;
	}
	bTook = true;
	// A Sony pad may also arrive as one of the engine's pads, and then every press would count twice.
	const auto PadKey = [bSony, &Held](std::initializer_list<FKey> Keys) { return !bSony && Held(Keys); };
	const auto PadPress = [bSony, &Fresh](std::initializer_list<FKey> Keys) { return !bSony && Fresh(Keys); };
	const auto Way = [](bool bMore, bool bLess) { return (bMore ? 1 : 0) - (bLess ? 1 : 0); };
	if (Fresh({EKeys::Escape}) || PadPress({EKeys::Gamepad_FaceButton_Right}) || (PadFresh & PadCircle))
	{
		Answer(TuneAsk::LetGo);
		return;
	}

	int32 Wide = 1920;
	int32 High = 1080;
	Controls.GetViewportSize(Wide, High);
	TuneHands Hands;
	Hands.Seconds = FApp::GetDeltaTime(); // slow motion does not slow the window
	Hands.PageWidth = Sheet::Height * Wide / FMath::Max(High, 1);
	Hands.Down = Way(Held({EKeys::Down}) || PadKey({EKeys::Gamepad_DPad_Down}) || (PadHeld & PadDown), Held({EKeys::Up}) || PadKey({EKeys::Gamepad_DPad_Up}) || (PadHeld & PadUp));
	Hands.Side = Way(Held({EKeys::Right}) || PadKey({EKeys::Gamepad_DPad_Right}) || (PadHeld & PadRight), Held({EKeys::Left}) || PadKey({EKeys::Gamepad_DPad_Left}) || (PadHeld & PadLeft));
	Hands.Leap = Way(Fresh({EKeys::PageDown}), Fresh({EKeys::PageUp}));
	Hands.Press = Fresh({EKeys::Enter}) || PadPress({EKeys::Gamepad_FaceButton_Bottom}) || (PadFresh & PadCross);
	Hands.Default = Fresh({EKeys::BackSpace}) || PadPress({EKeys::Gamepad_FaceButton_Left}) || (PadFresh & PadSquare);
	if (bMouse)
	{
		float MouseX = 0.0f;
		float MouseY = 0.0f;
		Controls.GetInputMouseDelta(MouseX, MouseY);
		Hands.Moved = MouseX != 0.0f || MouseY != 0.0f;
		// One pixel per count, whatever the sensitivity in the game is.
		Pointer.X = FMath::Clamp(Pointer.X + MouseX / MouseDegPerCount, 0.0, Hands.PageWidth);
		Pointer.Y = FMath::Clamp(Pointer.Y - MouseY / MouseDegPerCount, 0.0, Sheet::Height);
		Hands.Click = Fresh({EKeys::LeftMouseButton});
		Hands.Holds = Held({EKeys::LeftMouseButton});
		Hands.RightClick = Fresh({EKeys::RightMouseButton});
		Hands.Wheel = Way(Fresh({EKeys::MouseScrollDown}), Fresh({EKeys::MouseScrollUp}));
	}
	Hands.X = Pointer.X;
	Hands.Y = Pointer.Y;
	bool bChanged = false;
	const TuneAsk Ask = Window.Update(Hands, bChanged);
	if (bChanged)
	{
		ApplyAll();
	}
	Answer(Ask);
}

void FPeakTuner::Answer(TuneAsk Ask)
{
	switch (Ask)
	{
	case TuneAsk::CopyChanged:
	case TuneAsk::CopyAll:
	{
		const bool bAll = Ask == TuneAsk::CopyAll;
		FPlatformApplicationMisc::ClipboardCopy(*PeakTunerDetail::Widen(Tuning::Write(bAll)));
		Window.Say(bAll || Tuning::CountChanged() > 0 ? "Copied. Paste it into a message." : "Copied, but nothing is changed yet.");
		Save();
		ApplyAll();
		break;
	}
	case TuneAsk::Paste:
	{
		FString Text;
		FPlatformApplicationMisc::ClipboardPaste(Text);
		const Tuning::ReadResult Result = Tuning::Read(PeakTunerDetail::Narrow(Text));
		Window.Say(Result.Taken == 0 && Result.Unknown == 0 ? std::string("There are no values in what was copied last.")
			: Screens::Say("%d values taken", Result.Taken) + (Result.Unknown > 0 ? Screens::Say(", %d not understood.", Result.Unknown) : std::string(".")));
		if (Result.Taken > 0)
		{
			Window.MarkChanged();
		}
		Save();
		ApplyAll();
		break;
	}
	case TuneAsk::LetGo:
		Window.LetGo();
		Save();
		break;
	case TuneAsk::Close:
		Window.Shut();
		Save();
		ApplyAll();
		break;
	default:
		break;
	}
}

void FPeakTuner::Draw(APeakHud& Hud, Sheet& Page, double UnitPixels)
{
	DrawViews(Hud, Page, UnitPixels);
	if (Window.IsOpen())
	{
		Window.Draw(Page, Controls.GetHands(), FApp::GetDeltaTime());
	}
}

void FPeakTuner::DrawViews(APeakHud& Hud, Sheet& Page, double UnitPixels)
{
	const APeakCharacter* Body = Cast<APeakCharacter>(Controls.GetPawn());
	if (Views::Numbers)
	{
		DrawNumbers(Page);
	}
	const auto Line = [&Hud](const FVector& From, const FVector& To, const FLinearColor& Color, double Thick)
	{
		const FVector A = Hud.Project(From), B = Hud.Project(To); // no depth: behind the eye
		if (A.Z > 0.0 && B.Z > 0.0)
		{
			Hud.DrawLine(static_cast<float>(A.X), static_cast<float>(A.Y), static_cast<float>(B.X), static_cast<float>(B.Y), Color, static_cast<float>(Thick));
		}
	};
	if (Views::Barrel && Body && Body->IsArmed())
	{
		const FVector Muzzle = Body->MuzzleLocation();
		Line(Muzzle, Muzzle + Body->MuzzleDirection() * 3000.0, FLinearColor(1.0f, 0.25f, 0.1f, 0.8f), 1.5 * UnitPixels);
	}
	const APeakGameMode* Mode = APeakGameMode::Get(&Controls);
	if (!Mode || (!Views::Bodies && !Views::Minds))
	{
		return;
	}
	for (const TObjectPtr<APeakCharacter>& Entry : Mode->Characters())
	{
		const APeakCharacter* Other = Entry.Get();
		if (!IsValid(Other) || Other == Body || Other->Team != 1)
		{
			continue;
		}
		if (Views::Bodies)
		{
			const FTransform Frame = Other->BodyFrame();
			for (const BodyCapsule<Zone>& Part : BodyZones(Other->BodyPosture()))
			{
				const FVector A = Frame.TransformPosition(Peak::ToUnreal(Part.A)), B = Frame.TransformPosition(Peak::ToUnreal(Part.B));
				const FVector Aside = FVector::CrossProduct(B - A, A - Controls.PlayerCameraManager->GetCameraLocation()).GetSafeNormal() * Part.Radius;
				const bool bDeadly = Part.Id == Zone::Head || Part.Id == Zone::Neck || Part.Id == Zone::Thorax;
				const FLinearColor Color = bDeadly ? FLinearColor(1.0f, 0.15f, 0.05f, 0.9f) : FLinearColor(0.2f, 0.8f, 1.0f, 0.8f);
				const double Thick = 1.5 * UnitPixels;
				Line(A + Aside, B + Aside, Color, Thick);
				Line(A - Aside, B - Aside, Color, Thick);
				Line(A + Aside, A - Aside, Color, Thick);
				Line(B + Aside, B - Aside, Color, Thick);
			}
		}
		const APeakBot* Bot = Cast<APeakBot>(Other->GetController());
		if (Views::Minds && Bot && Other->IsActive())
		{
			const FVector Over = Hud.Project(Other->HeadLocation() + FVector(0.0, 0.0, 30.0));
			if (Over.Z > 0.0)
			{
				const APeakBot::FThoughts Mind = Bot->GetThoughts();
				const double X = Over.X / UnitPixels, Y = Over.Y / UnitPixels;
				Page.Write(PeakTunerDetail::MoodName(Mind.Mood), X, Y - 50.0, Screens::Smallest, Mind.bVisible ? Screens::Blood : Screens::Ink, 0.5, Face::Bold);
				Page.Write(Screens::Say("noticed %.0f%%  sees %.0f%%  danger %.2f of %.2f", Mind.Awareness * 100.0, Mind.Share * 100.0, Mind.Danger, Mind.DangerLimit), X, Y - 26.0, Screens::Smallest, Screens::Ink, 0.5);
			}
		}
	}
}

void FPeakTuner::DrawNumbers(Sheet& Page)
{
	using namespace Screens;
	FrameSeconds += (FApp::GetDeltaTime() - FrameSeconds) * 0.05;
	std::vector<std::string> Lines;
	Lines.push_back(Screens::Say("%.0f fps  %.1f ms", 1.0 / FMath::Max(FrameSeconds, 1e-4), FrameSeconds * 1000.0));
	if (const APeakCharacter* Body = Cast<APeakCharacter>(Controls.GetPawn()))
	{
		const double Delta = FMath::Max(Controls.GetWorld()->GetDeltaSeconds(), 1e-4f);
		LeanSpeed += ((Body->LeanDeg() - LastLean) / Delta - LeanSpeed) * 0.2;
		LastLean = Body->LeanDeg();
		const FRotator View = Controls.GetControlRotation();
		const CornerPeek& Corner = Body->Peeking();
		const Physiology& Vitals = Body->Body();
		Lines.push_back(Screens::Say("speed %.0f cm/s", Body->GetVelocity().Size2D()));
		Lines.push_back(Screens::Say("lean %.1f\xC2\xB0  %.0f\xC2\xB0/s", Body->LeanDeg(), LeanSpeed));
		Lines.push_back(Screens::Say("view %.1f\xC2\xB0  %.1f\xC2\xB0  aimed %.0f%%", FRotator::NormalizeAxis(View.Yaw), FRotator::NormalizeAxis(View.Pitch), Body->AimAlpha() * 100.0));
		Lines.push_back(Screens::Say("gyro lean %.1f\xC2\xB0", Controls.GyroLeanDeg) + (Controls.bRatchetHeld ? "  ratchet" : ""));
		Lines.push_back(!Corner.Near() ? std::string("no corner") : Screens::Say("corner %s  rested %.0f%%", Corner.Side() < 0 ? "left" : "right", Corner.Holding() * 100.0) + (Corner.OnSights() ? "  on sights" : ""));
		Lines.push_back(Screens::Say("blood %.0f ml  loses %.1f ml/s  heart %.0f", Vitals.BloodMl(), Vitals.BleedingMlPerSec(), Vitals.HeartRate()));
	}
	const double Top = 330.0, High = 27.0;
	Page.Box(Margin - 14.0, Top - 12.0, 470.0, High * static_cast<double>(Lines.size()) + 24.0, Night.Faded(0.55));
	for (size_t Index = 0; Index < Lines.size(); ++Index)
	{
		Page.Write(Lines[Index], Margin, Top + High * static_cast<double>(Index), Smallest, Ink);
	}
}
