#include "PeakPlayerController.h"

#include "AudioDevice.h"
#include "Core/Credits.h"
#include "Core/Lean.h"
#include "Core/Quality.h"
#include "Core/Weapons.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PeakCharacter.h"
#include "PeakGameMode.h"
#include "PeakQuality.h"
#include "PeakStory.h"

#include <initializer_list>

using namespace PeakCore;

namespace PeakInput
{
constexpr double FireThreshold = 0.5;
constexpr double AimThreshold = 0.3;
constexpr double MaxPitchDeg = 88.0;
constexpr float SensitivityStep = 0.25f;
constexpr float MinSensitivity = 0.5f;
constexpr float MaxSensitivity = 12.0f;
constexpr double MenuRepeatDelay = 0.4;
constexpr double MenuRepeatInterval = 0.07;

/** The lines of the settings menu, from top to bottom. */
enum EMenuRow : int32
{
	RowGraphics, RowBrightness, RowFov, RowCameraMotion, RowVolume,
	RowMouse, RowAimScale, RowStick,
	RowGyroOn, RowGyroYaw, RowGyroPitch, RowGyroLean, RowLeanMode, RowInvertPitch, RowInvertLean,
	RowRecentre, RowReset, RowCredits, RowResume, RowQuit, RowCount
};

/** A line whose value slides, and keeps sliding while the key is held. */
static bool IsSlider(int32 Row)
{
	return (Row >= RowBrightness && Row <= RowStick) || (Row >= RowGyroYaw && Row <= RowGyroLean);
}

/** Radial deadzone, rescaled so that motion starts from zero at its edge. */
static FVector2D ShapeStick(const FVector2D& Raw, double Deadzone, double Curve)
{
	const double Size = Raw.Size();
	const double Travel = Ramp(Size, Deadzone, 1.0);
	return Travel > 0.0 ? Raw * (FMath::Pow(Travel, Curve) / Size) : FVector2D::ZeroVector;
}
}

void APeakCamera::UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime)
{
	Super::UpdateViewTarget(OutVT, DeltaTime);
	const float Zoom = FMath::Tan(FMath::DegreesToRadians(FieldOfView * 0.5f)) / FMath::Tan(FMath::DegreesToRadians(PeakDefaults::FieldOfView * 0.5f));
	OutVT.POV.FOV = FMath::RadiansToDegrees(2.0f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(OutVT.POV.FOV * 0.5f)) * Zoom));
}

APeakPlayerController::APeakPlayerController()
{
	PlayerCameraManagerClass = APeakCamera::StaticClass();
}

void APeakPlayerController::BeginPlay()
{
	Super::BeginPlay();
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Graphics = GetWorld()->SpawnActor<APeakQuality>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	ApplyDisplaySettings();
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
	bShouldPerformFullTickWhenPaused = true; // the settings menu pauses the game and is worked from PlayerTick
	ApplyGyroSettings();
	PadReader = MakeUnique<FPeakPadReader>();
	if (bPhoneGyro)
	{
		PhoneClient = MakeUnique<FPeakDsuClient>(PhoneGyroHost, PhoneGyroPort);
	}
}

void APeakPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	PadReader.Reset(); // joins the reading thread
	PhoneClient.Reset();
	Super::EndPlay(EndPlayReason);
}

void APeakPlayerController::PlayerTick(float DeltaTime)
{
	// Super collects this frame's key and mouse events. RotationInput stays empty, so it does not turn the view.
	Super::PlayerTick(DeltaTime);

	FPeakFrameInput Input;
	const bool bMenuWasOpen = bMenuOpen; // the press that closes the menu must not also do something in the game
	UpdateGyroSource();
	ReadMouseAndKeyboard(Input);
	ReadSonyPad(Input, DeltaTime);
	if (!HasSonyLayout())
	{
		// Tools that emulate an Xbox pad for a Sony pad would otherwise deliver every input twice.
		ReadOtherPad(Input, DeltaTime);
	}
	ReadGyroKeys();
	ReadPhone(Input);
	UpdateMenu(DeltaTime);
	UpdateHelp(DeltaTime);

	const APeakGameMode* Mode = APeakGameMode::Get(this);
	APeakStory* Story = Mode ? Mode->Story() : nullptr;
	if (Story && !bMenuOpen && !bMenuWasOpen && (WasInputKeyJustPressed(EKeys::Enter) || (PadPressed & PadShare)))
	{
		if (Story->Act() == EPeakAct::End)
		{
			RestartLevel();
			return;
		}
		Story->SkipParty(); // does nothing after the party
	}

	APeakCharacter* Body = Cast<APeakCharacter>(GetPawn());
	if (!Body || !Body->IsActive() || bMenuOpen || bMenuWasOpen || (Story && Story->IsHeld()))
	{
		StandDown();
		if (Body)
		{
			Body->Intent = FPeakIntent();
		}
		return;
	}
	Look(*Body, Input.Look, DeltaTime);
	Act(*Body, Input, DeltaTime);
}

void APeakPlayerController::UpdateGyroSource()
{
	bPadConnected = PadReader && PadReader->IsConnected();
	// A phone tool may also emulate a Sony pad that repeats the same motion. That pad then only has buttons.
	const EPeakGyroSource Best = PhoneClient && PhoneClient->IsStreaming() ? EPeakGyroSource::Phone
		: bPadConnected ? EPeakGyroSource::SonyPad : EPeakGyroSource::None;
	if (Best != GyroSource)
	{
		// Nothing may stay leaning, and every sensor has its own bias and grip.
		GyroSource = Best;
		Gyro = GyroAim();
		GyroLeanDeg = 0.0;
		ApplyGyroSettings();
		UE_LOG(LogTemp, Display, TEXT("Peak: motion now comes from %s"), Best == EPeakGyroSource::Phone ? TEXT("the phone")
			: Best == EPeakGyroSource::SonyPad ? TEXT("the pad") : TEXT("nothing"));
	}
}

void APeakPlayerController::ReadMouseAndKeyboard(FPeakFrameInput& Input) const
{
	const auto Axis = [this](const FKey& Positive, const FKey& Negative)
	{
		return (IsInputKeyDown(Positive) ? 1.0 : 0.0) - (IsInputKeyDown(Negative) ? 1.0 : 0.0);
	};
	Input.Move += FVector2D(Axis(EKeys::W, EKeys::S), Axis(EKeys::D, EKeys::A));
	Input.LeanKeys = Axis(EKeys::E, EKeys::Q);

	float MouseX = 0.0f;
	float MouseY = 0.0f;
	GetInputMouseDelta(MouseX, MouseY);
	Input.bLeanMouse = IsInputKeyDown(EKeys::LeftAlt);
	(Input.bLeanMouse ? Input.LeanMouseDeg : Input.Look.X) += static_cast<double>(MouseX) * MouseSensitivity;
	Input.Look.Y += static_cast<double>(MouseY) * MouseSensitivity;

	Input.bFireDown |= IsInputKeyDown(EKeys::LeftMouseButton);
	Input.bFirePressed |= WasInputKeyJustPressed(EKeys::LeftMouseButton);
	Input.bAim |= IsInputKeyDown(EKeys::RightMouseButton);
	Input.bSprint |= IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
	Input.bCrouch |= IsInputKeyDown(EKeys::C) || IsInputKeyDown(EKeys::LeftControl);
	Input.bJump |= WasInputKeyJustPressed(EKeys::SpaceBar);
	Input.bReload |= WasInputKeyJustPressed(EKeys::R);
	Input.bTreat |= WasInputKeyJustPressed(EKeys::H);

	const FKey Slots[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five};
	static_assert(UE_ARRAY_COUNT(Slots) == static_cast<int32>(WeaponId::Count), "one key per weapon");
	for (int32 Index = 0; Index < static_cast<int32>(WeaponId::Count); ++Index)
	{
		if (WasInputKeyJustPressed(Slots[Index]))
		{
			Input.WeaponSlot = Index;
		}
	}
	Input.WeaponStep += WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1 : 0;
	Input.WeaponStep -= WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1 : 0;
}

void APeakPlayerController::CollectPadSamples()
{
	PadSamples.Reset();
	if (PadReader)
	{
		PadReader->Drain(PadSamples);
	}
	PhonePads.Reset();
	if (PhoneClient)
	{
		PhoneClient->DrainPad(PhonePads);
	}
	const bool bWasPhonePad = bPhonePad;
	// The first touch hands the controls to the phone, until it stops sending. A virtual pad that the same
	// phone feeds would otherwise repeat every press. A phone that only sends motion never takes over.
	bPhonePad = GyroSource == EPeakGyroSource::Phone && (bPhonePad || PhonePads.ContainsByPredicate(IsPadTouched));
	if (bPhonePad != bWasPhonePad)
	{
		Pad = PadState(); // nothing stays pressed on the pad that was left
	}
	if (bPhonePad)
	{
		PadSamples.Reset();
		for (const PadState& State : PhonePads)
		{
			PadSamples.Add({State, 0.0});
		}
	}
}

void APeakPlayerController::ReadSonyPad(FPeakFrameInput& Input, double DeltaSeconds)
{
	PadPressed = 0;
	CollectPadSamples();
	if (!HasSonyLayout())
	{
		Pad = PadState(); // nothing may stay pressed
		return;
	}

	uint32& Pressed = PadPressed;
	for (const FPadSample& Sample : PadSamples)
	{
		// Comparing neighbouring reports finds presses that begin and end within one frame.
		const uint32 Edges = Sample.State.Buttons & ~Pad.Buttons;
		Pressed |= Edges;
		Input.bFirePressed |= Sample.State.RightTrigger > PeakInput::FireThreshold && Pad.RightTrigger <= PeakInput::FireThreshold;
		PressGyroButtons(Edges);
		if (GyroSource == EPeakGyroSource::SonyPad)
		{
			MotionSample Motion;
			Motion.GyroDegPerSec = Sample.State.GyroDegPerSec;
			Motion.AccelG = Sample.State.AccelG;
			Motion.DeltaSeconds = Sample.DeltaSeconds;
			FeedGyro(Input, Motion, (Sample.State.Buttons & PadL1) != 0);
		}
		Pad = Sample.State;
	}

	StepGyroSensitivity(Pressed);
	AddSticks(Input, FVector2D(Pad.LeftX, Pad.LeftY), FVector2D(Pad.RightX, Pad.RightY), DeltaSeconds);
	Input.bFireDown |= Pad.RightTrigger > PeakInput::FireThreshold;
	Input.bAim |= Pad.LeftTrigger > PeakInput::AimThreshold;
	Input.bSprintLatch |= (Pressed & PadL3) != 0;
	Input.bCrouchToggle |= (Pressed & PadCircle) != 0;
	Input.bJump |= (Pressed & PadCross) != 0;
	Input.bReload |= (Pressed & PadSquare) != 0;
	Input.bTreat |= (Pressed & PadUp) != 0;
	Input.WeaponStep += (Pressed & PadTriangle) ? 1 : 0;
}

void APeakPlayerController::ReadOtherPad(FPeakFrameInput& Input, double DeltaSeconds) const
{
	const FVector2D LeftStick(GetInputAnalogKeyState(EKeys::Gamepad_LeftX), GetInputAnalogKeyState(EKeys::Gamepad_LeftY));
	FVector2D RightStick(GetInputAnalogKeyState(EKeys::Gamepad_RightX), GetInputAnalogKeyState(EKeys::Gamepad_RightY));
	const bool bPhoneAims = GyroSource == EPeakGyroSource::Phone && bGyroOn; // then the shoulder is the clutch
	if (!bPhoneAims && IsInputKeyDown(EKeys::Gamepad_LeftShoulder))
	{
		// There is no gyro in these pads: the stick's position is the lean angle.
		Input.bLeanStick = true;
		Input.LeanStick = PeakInput::ShapeStick(FVector2D(RightStick.X, 0.0), StickDeadzone, 1.0).X;
		RightStick.X = 0.0;
	}
	AddSticks(Input, LeftStick, RightStick, DeltaSeconds);

	Input.bFireDown |= IsInputKeyDown(EKeys::Gamepad_RightTrigger);
	Input.bFirePressed |= WasInputKeyJustPressed(EKeys::Gamepad_RightTrigger);
	Input.bAim |= GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis) > PeakInput::AimThreshold;
	Input.bSprintLatch |= WasInputKeyJustPressed(EKeys::Gamepad_LeftThumbstick);
	Input.bCrouchToggle |= WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right);
	Input.bJump |= WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
	Input.bReload |= WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left);
	Input.bTreat |= WasInputKeyJustPressed(EKeys::Gamepad_DPad_Up);
	Input.WeaponStep += WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top) ? 1 : 0;
}

void APeakPlayerController::ReadGyroKeys()
{
	if (GyroSource == EPeakGyroSource::None)
	{
		return;
	}
	const auto Edge = [this](const FKey& Key, uint32 Button) { return WasInputKeyJustPressed(Key) ? Button : 0u; };
	uint32 Edges = Edge(EKeys::T, PadOptions) | Edge(EKeys::G, PadTouch);
	if (!HasSonyLayout())
	{
		// Same places as on a Sony pad. There is no touchpad: the settings menu turns the gyro on and off.
		Edges |= Edge(EKeys::Gamepad_Special_Right, PadOptions)
			| Edge(EKeys::Gamepad_DPad_Down, PadDown);
		StepGyroSensitivity(Edge(EKeys::Gamepad_DPad_Left, PadLeft) | Edge(EKeys::Gamepad_DPad_Right, PadRight));
	}
	PressGyroButtons(Edges);
}

void APeakPlayerController::ReadPhone(FPeakFrameInput& Input)
{
	if (!PhoneClient)
	{
		return;
	}
	PhoneClient->Drain(PhoneSamples);
	if (GyroSource != EPeakGyroSource::Phone)
	{
		return;
	}
	const bool bClutch = HasSonyLayout() ? (Pad.Buttons & PadL1) != 0 : IsInputKeyDown(EKeys::Gamepad_LeftShoulder);
	for (const MotionSample& Motion : PhoneSamples)
	{
		FeedGyro(Input, Motion, bClutch);
	}
}

void APeakPlayerController::PressGyroButtons(uint32 Edges)
{
	if (bMenuOpen)
	{
		return; // the same buttons work the menu
	}
	if (Edges & PadTouch)
	{
		bGyroOn = !bGyroOn;
		if (!bGyroOn)
		{
			GyroLeanDeg = 0.0;
		}
		Gyro.Recenter(); // the present grip becomes upright, instead of resuming an old lean
		SaveConfig();
	}
	if (Edges & PadDown)
	{
		bGyroLeanRate = !bGyroLeanRate;
		ApplyGyroSettings();
		Gyro.Recenter();
		SaveConfig();
	}
	if (Edges & PadOptions)
	{
		Gyro.Recenter();
	}
}

void APeakPlayerController::StepGyroSensitivity(uint32 Edges)
{
	if (bMenuOpen)
	{
		return;
	}
	const float Step = ((Edges & PadRight) ? PeakInput::SensitivityStep : 0.0f) - ((Edges & PadLeft) ? PeakInput::SensitivityStep : 0.0f);
	if (Step != 0.0f)
	{
		GyroYawSensitivity = FMath::Clamp(GyroYawSensitivity + Step, PeakInput::MinSensitivity, PeakInput::MaxSensitivity);
		GyroPitchSensitivity = FMath::Clamp(GyroPitchSensitivity + Step, PeakInput::MinSensitivity, PeakInput::MaxSensitivity);
		ApplyGyroSettings();
		SaveConfig();
	}
}

void APeakPlayerController::FeedGyro(FPeakFrameInput& Input, const MotionSample& Motion, bool bClutch)
{
	// Fed even while the gyro is off, so that gravity and bias stay known.
	const GyroOutput Turn = Gyro.Update(Motion, bGyroOn && !bClutch && !bMenuOpen);
	Input.Look += FVector2D(Turn.YawDeltaDeg, Turn.PitchDeltaDeg);
	GyroLeanDeg = bGyroOn ? Turn.LeanTargetDeg : 0.0;
}

void APeakPlayerController::AddSticks(FPeakFrameInput& Input, const FVector2D& LeftStick, const FVector2D& RightStick, double DeltaSeconds) const
{
	const FVector2D Walk = PeakInput::ShapeStick(LeftStick, StickDeadzone, 1.0);
	const FVector2D Turn = PeakInput::ShapeStick(RightStick, StickDeadzone, StickCurve);
	Input.Move += FVector2D(Walk.Y, Walk.X);
	Input.Look += FVector2D(Turn.X * StickYawDegPerSec, Turn.Y * StickPitchDegPerSec) * DeltaSeconds;
}

void APeakPlayerController::UpdateHelp(double DeltaSeconds)
{
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	if (WasInputKeyJustPressed(EKeys::F1))
	{
		bHelpVisible = !bHelpVisible;
		HelpSecondsLeft = 0.0;
	}
	else if (HelpSecondsLeft > 0.0 && !(Mode && Mode->Story() && Mode->Story()->IsHeld())) // nobody can read it on the black screen
	{
		HelpSecondsLeft -= DeltaSeconds;
		bHelpVisible = HelpSecondsLeft > 0.0;
	}
}

TArray<FPeakMenuRow> APeakPlayerController::DescribeMenu() const
{
	const auto Times = [](float Value) { return FString::Printf(TEXT("%.2f"), Value); };
	const auto Percent = [](float Value) { return FString::Printf(TEXT("%.0f %%"), Value * 100.0f); };
	const auto OnOff = [](bool bOn) { return FString(bOn ? TEXT("On") : TEXT("Off")); };
	const auto Along = [](float Value, float Lowest, float Highest) { return FMath::Clamp((Value - Lowest) / (Highest - Lowest), 0.0f, 1.0f); };
	const auto GyroAlong = [&Along](float Value) { return Along(Value, PeakInput::MinSensitivity, PeakInput::MaxSensitivity); };
	TArray<FPeakMenuRow> Rows;
	Rows.SetNum(PeakInput::RowCount);
	const FString Level = ANSI_TO_TCHAR(QualityName(QualityToUse(GraphicsLevel, Peak::AutomaticQuality())));
	Rows[PeakInput::RowGraphics] = {TEXT("Graphics"), GraphicsLevel < 0 ? Level + TEXT(" (automatic)") : Level, -1.0f, TEXT("Picture and sound")};
	Rows[PeakInput::RowBrightness] = {TEXT("Brightness"), Percent(Brightness), Along(Brightness, 0.8f, 1.5f)};
	Rows[PeakInput::RowFov] = {TEXT("Field of view"), FString::Printf(TEXT("%.0f\u00b0"), FieldOfView), Along(FieldOfView, 70.0f, 110.0f)};
	Rows[PeakInput::RowCameraMotion] = {TEXT("Camera motion"), Percent(CameraMotion), CameraMotion};
	Rows[PeakInput::RowVolume] = {TEXT("Volume"), Percent(SoundVolume), SoundVolume};
	Rows[PeakInput::RowMouse] = {TEXT("Mouse sensitivity"), Times(MouseSensitivity), Along(MouseSensitivity, 0.05f, 10.0f), TEXT("Aiming")};
	Rows[PeakInput::RowAimScale] = {TEXT("Look speed while aiming"), Percent(AimSensitivityScale), Along(AimSensitivityScale, 0.1f, 1.5f)};
	Rows[PeakInput::RowStick] = {TEXT("Stick turning speed"), FString::Printf(TEXT("%.0f"), StickYawDegPerSec), Along(StickYawDegPerSec, 60.0f, 600.0f)};
	Rows[PeakInput::RowGyroOn] = {TEXT("Gyro"), OnOff(bGyroOn), -1.0f, TEXT("Gyro")};
	Rows[PeakInput::RowGyroYaw] = {TEXT("Turning"), Times(GyroYawSensitivity), GyroAlong(GyroYawSensitivity)};
	Rows[PeakInput::RowGyroPitch] = {TEXT("Up and down"), Times(GyroPitchSensitivity), GyroAlong(GyroPitchSensitivity)};
	Rows[PeakInput::RowGyroLean] = {TEXT("Leaning"), Times(GyroLeanSensitivity), Along(GyroLeanSensitivity, 0.25f, 4.0f)};
	Rows[PeakInput::RowLeanMode] = {TEXT("Lean follows"), bGyroLeanRate ? TEXT("Rolling speed") : TEXT("Tilt")};
	Rows[PeakInput::RowInvertPitch] = {TEXT("Invert up and down"), OnOff(bInvertGyroPitch)};
	Rows[PeakInput::RowInvertLean] = {TEXT("Invert lean"), OnOff(bInvertGyroLean)};
	Rows[PeakInput::RowRecentre] = {TEXT("Recentre the gyro"), FString()};
	Rows[PeakInput::RowReset] = {TEXT("Reset all to default"), FString(), -1.0f, TEXT("Game")};
	Rows[PeakInput::RowCredits] = {TEXT("Credits"), FString()};
	Rows[PeakInput::RowResume] = {TEXT("Back to the game"), FString()};
	Rows[PeakInput::RowQuit] = {TEXT("Quit"), FString()};
	return Rows;
}

void APeakPlayerController::SetMenuOpen(bool bOpen)
{
	bMenuOpen = bOpen;
	bCreditsOpen = false;
	MenuRepeatSeconds = 0.0;
	SetPause(bOpen);
	if (!bOpen)
	{
		SaveConfig();
	}
}

void APeakPlayerController::UpdateMenu(double DeltaSeconds)
{
	const auto Pressed = [this](std::initializer_list<FKey> Keys, uint32 Buttons)
	{
		for (const FKey& Key : Keys)
		{
			if (WasInputKeyJustPressed(Key))
			{
				return true;
			}
		}
		return (PadPressed & Buttons) != 0;
	};

	const APeakGameMode* Mode = APeakGameMode::Get(this);
	const APeakStory* Story = Mode ? Mode->Story() : nullptr;
	// While the party or the end is on, Share skips or restarts instead.
	const bool bShareTaken = Story && (Story->CanSkip() || Story->Act() == EPeakAct::End);
	if (!bMenuOpen)
	{
		if (Pressed({EKeys::Escape, EKeys::Gamepad_Special_Left}, bShareTaken ? 0u : PadShare))
		{
			SetMenuOpen(true);
		}
		return;
	}
	const bool bBack = Pressed({EKeys::Escape, EKeys::Gamepad_Special_Left, EKeys::Gamepad_FaceButton_Right}, PadShare | PadOptions | PadCircle);
	const bool bPress = Pressed({EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom}, PadCross);
	if (bCreditsOpen && (bBack || bPress))
	{
		bCreditsOpen = false; // back to the settings, not to the game
		return;
	}
	if (bBack)
	{
		SetMenuOpen(false);
		return;
	}

	const int32 Down = (Pressed({EKeys::Down, EKeys::S, EKeys::MouseScrollDown, EKeys::Gamepad_DPad_Down}, PadDown) ? 1 : 0)
		- (Pressed({EKeys::Up, EKeys::W, EKeys::MouseScrollUp, EKeys::Gamepad_DPad_Up}, PadUp) ? 1 : 0);
	if (bCreditsOpen)
	{
		constexpr int32 Leap = 5;
		const int32 Across = (Pressed({EKeys::Right, EKeys::D, EKeys::PageDown, EKeys::Gamepad_DPad_Right}, PadRight) ? Leap : 0)
			- (Pressed({EKeys::Left, EKeys::A, EKeys::PageUp, EKeys::Gamepad_DPad_Left}, PadLeft) ? Leap : 0);
		FirstCredit = FMath::Clamp(FirstCredit + Down + Across, 0, FMath::Max(Credits.Num() - 1, 0));
		return;
	}
	MenuRow = (MenuRow + Down + PeakInput::RowCount) % PeakInput::RowCount;
	if (bPress)
	{
		PressMenuRow();
		return;
	}

	const auto Held = [this](const FKey& Arrow, const FKey& Letter, const FKey& PadKey, uint32 Button)
	{
		return IsInputKeyDown(Arrow) || IsInputKeyDown(Letter) || IsInputKeyDown(PadKey) || (Pad.Buttons & Button) != 0;
	};
	const int32 Direction = (Held(EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right, PadRight) ? 1 : 0)
		- (Held(EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left, PadLeft) ? 1 : 0);
	const bool bFresh = Pressed({EKeys::Left, EKeys::Right, EKeys::A, EKeys::D, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right}, PadLeft | PadRight);
	MenuRepeatSeconds -= DeltaSeconds;
	const bool bSlider = PeakInput::IsSlider(MenuRow); // a switch must not flicker while the key is held
	if (Direction != 0 && (bFresh || (bSlider && MenuRepeatSeconds <= 0.0)))
	{
		MenuRepeatSeconds = bFresh ? PeakInput::MenuRepeatDelay : PeakInput::MenuRepeatInterval;
		ChangeSetting(Direction);
	}
}

void APeakPlayerController::ChangeSetting(int32 Direction)
{
	const auto Slide = [Direction](float& Value, float Step, float Lowest, float Highest)
	{
		Value = FMath::Clamp(FMath::GridSnap(Value + Step * static_cast<float>(Direction), Step), Lowest, Highest);
	};
	switch (MenuRow)
	{
	case PeakInput::RowGraphics:
		GraphicsLevel = (static_cast<int32>(QualityToUse(GraphicsLevel, Peak::AutomaticQuality())) + Direction + QualityLevels) % QualityLevels;
		break;
	case PeakInput::RowBrightness: Slide(Brightness, 0.05f, 0.8f, 1.5f); break;
	case PeakInput::RowFov: Slide(FieldOfView, 1.0f, 70.0f, 110.0f); break;
	case PeakInput::RowCameraMotion: Slide(CameraMotion, 0.05f, 0.0f, 1.0f); break;
	case PeakInput::RowVolume: Slide(SoundVolume, 0.05f, 0.0f, 1.0f); break;
	case PeakInput::RowMouse: Slide(MouseSensitivity, 0.05f, 0.05f, 10.0f); break;
	case PeakInput::RowAimScale: Slide(AimSensitivityScale, 0.05f, 0.1f, 1.5f); break;
	case PeakInput::RowGyroYaw: Slide(GyroYawSensitivity, 0.25f, PeakInput::MinSensitivity, PeakInput::MaxSensitivity); break;
	case PeakInput::RowGyroPitch: Slide(GyroPitchSensitivity, 0.25f, PeakInput::MinSensitivity, PeakInput::MaxSensitivity); break;
	case PeakInput::RowGyroLean: Slide(GyroLeanSensitivity, 0.05f, 0.25f, 4.0f); break;
	case PeakInput::RowStick:
		Slide(StickYawDegPerSec, 10.0f, 60.0f, 600.0f);
		StickPitchDegPerSec = StickYawDegPerSec * (PeakDefaults::StickPitchDegPerSec / PeakDefaults::StickYawDegPerSec);
		break;
	case PeakInput::RowGyroOn:
		bGyroOn = !bGyroOn;
		GyroLeanDeg = 0.0;
		Gyro.Recenter();
		break;
	case PeakInput::RowLeanMode:
		bGyroLeanRate = !bGyroLeanRate;
		Gyro.Recenter();
		break;
	case PeakInput::RowInvertPitch: bInvertGyroPitch = !bInvertGyroPitch; break;
	case PeakInput::RowInvertLean:
		bInvertGyroLean = !bInvertGyroLean;
		Gyro.Recenter();
		break;
	default: break;
	}
	ApplyGyroSettings();
	ApplyDisplaySettings();
}

void APeakPlayerController::PressMenuRow()
{
	switch (MenuRow)
	{
	case PeakInput::RowRecentre:
		Gyro.Recenter();
		SetMenuOpen(false);
		break;
	case PeakInput::RowReset:
		ResetSettings();
		break;
	case PeakInput::RowCredits:
		OpenCredits();
		break;
	case PeakInput::RowResume:
		SetMenuOpen(false);
		break;
	case PeakInput::RowQuit:
		SaveConfig();
		ConsoleCommand(TEXT("quit"));
		break;
	default:
		if (!PeakInput::IsSlider(MenuRow))
		{
			ChangeSetting(1);
		}
		break;
	}
}

void APeakPlayerController::OpenCredits()
{
	if (Credits.Num() == 0)
	{
		TArray<uint8> Bytes;
		FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectDir() / TEXT("Assets/CREDITS.md")));
		for (const CreditLine& Entry : ReadCredits(std::string(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num()))))
		{
			const FString Changes = Entry.Changes.empty() ? FString() : TEXT(" Changed: ") + FString(UTF8_TO_TCHAR(Entry.Changes.c_str()));
			Credits.Add({UTF8_TO_TCHAR(Entry.Title.c_str()), FString(TEXT("By ")) + UTF8_TO_TCHAR(Entry.Author.c_str()) + TEXT(". ") + UTF8_TO_TCHAR(Entry.Licence.c_str()) + TEXT(".") + Changes, UTF8_TO_TCHAR(Entry.Link.c_str())});
		}
	}
	FirstCredit = 0;
	bCreditsOpen = true;
}

void APeakPlayerController::ResetSettings()
{
	MouseSensitivity = PeakDefaults::MouseSensitivity;
	AimSensitivityScale = PeakDefaults::AimSensitivityScale;
	StickYawDegPerSec = PeakDefaults::StickYawDegPerSec;
	StickPitchDegPerSec = PeakDefaults::StickPitchDegPerSec;
	GyroYawSensitivity = PeakDefaults::GyroYawSensitivity;
	GyroPitchSensitivity = PeakDefaults::GyroPitchSensitivity;
	GyroLeanSensitivity = PeakDefaults::GyroLeanSensitivity;
	bGyroOn = true;
	bGyroLeanRate = false;
	bInvertGyroPitch = false;
	bInvertGyroLean = false;
	GraphicsLevel = PeakDefaults::GraphicsLevel;
	Brightness = PeakDefaults::Brightness;
	FieldOfView = PeakDefaults::FieldOfView;
	CameraMotion = PeakDefaults::CameraMotion;
	SoundVolume = PeakDefaults::SoundVolume;
	ApplyGyroSettings();
	ApplyDisplaySettings();
	Gyro.Recenter();
}

void APeakPlayerController::Look(APeakCharacter& Body, const FVector2D& Degrees, float DeltaTime)
{
	const double Scale = Lerp(1.0, AimSensitivityScale, Body.AimAlpha());
	FRotator View = GetControlRotation();
	View.Yaw = FRotator::NormalizeAxis(View.Yaw + Degrees.X * Scale);
	View.Pitch = Clamp(FRotator::NormalizeAxis(View.Pitch) + Degrees.Y * Scale, -PeakInput::MaxPitchDeg, PeakInput::MaxPitchDeg);
	View.Roll = 0.0;
	SetControlRotation(View);
	// Super turned the body to last frame's view already. Without this it would trail by a frame.
	Body.FaceRotation(View, DeltaTime);
}

double APeakPlayerController::UpdateLean(const FPeakFrameInput& Input, double DeltaSeconds)
{
	constexpr double Full = LeanPose::FullLeanDeg;
	// The room left on both sides of the gyro's lean, so every source reaches the full angle and none winds up past it.
	const double Lowest = -Full - GyroLeanDeg;
	const double Highest = Full - GyroLeanDeg;
	ManualLeanDeg += Input.LeanMouseDeg;
	if (Input.LeanKeys == 0.0 && (Input.bLeanStick || Input.bLeanMouse))
	{
		KeyLeaning = KeyLean();
	}
	if (Input.LeanKeys != 0.0)
	{
		ManualLeanDeg = KeyLeaning.Step(ManualLeanDeg, Input.LeanKeys > 0.0 ? Highest : Lowest, KeyLeanSpeed, DeltaSeconds);
	}
	else if (Input.bLeanStick)
	{
		ManualLeanDeg = Input.LeanStick * Full;
	}
	else if (!Input.bLeanMouse)
	{
		ManualLeanDeg = KeyLeaning.Step(ManualLeanDeg, 0.0, KeyLeanSpeed, DeltaSeconds);
	}
	ManualLeanDeg = Clamp(ManualLeanDeg, Lowest, Highest);
	return Clamp(GyroLeanDeg + ManualLeanDeg, -Full, Full);
}

bool APeakPlayerController::UpdateTrigger(const FPeakFrameInput& Input)
{
	bool bPull = Input.bFireDown || Input.bFirePressed || bTriggerPending;
	bTriggerPending = false;
	if (Input.bFirePressed && bTriggerSent)
	{
		// Released and pulled again within one frame: the gun has to see the release before the next shot.
		bPull = false;
		bTriggerPending = true;
	}
	bTriggerSent = bPull;
	return bPull;
}

void APeakPlayerController::Act(APeakCharacter& Body, const FPeakFrameInput& Input, double DeltaSeconds)
{
	const double Length2D = Input.Move.Size();
	const FVector2D Move = Length2D > 1.0 ? Input.Move / Length2D : Input.Move;

	bool bJump = Input.bJump;
	if (Input.bCrouchToggle)
	{
		bCrouchToggled = !bCrouchToggled;
	}
	else if (bJump && bCrouchToggled)
	{
		bCrouchToggled = false; // the first press only stands up
		bJump = false;
	}
	if (Input.bSprintLatch)
	{
		bSprintLatched = true;
		bCrouchToggled = false;
	}
	// A pad sprint lasts until the stick is let go, so the thumb does not have to keep pressing it in.
	bSprintLatched = bSprintLatched && Move.X > 0.3 && !Input.bAim && !bCrouchToggled;

	const APeakGameMode* Mode = APeakGameMode::Get(this);
	const bool bDazed = Mode && Mode->Story() && Mode->Story()->WalksSlowly();
	Body.Intent.Move = bDazed && !Body.bIsCrouched ? Move * 0.5 : Move;
	Body.Intent.LeanTargetDeg = UpdateLean(Input, DeltaSeconds);
	Body.Intent.bSprint = !bDazed && (Input.bSprint || bSprintLatched);
	Body.Intent.bCrouch = Input.bCrouch || bCrouchToggled;
	Body.Intent.bAim = Input.bAim;
	Body.Intent.bTrigger = UpdateTrigger(Input);

	if (Input.WeaponSlot != INDEX_NONE)
	{
		Body.Equip(static_cast<WeaponId>(Input.WeaponSlot));
	}
	else if (Input.WeaponStep != 0)
	{
		Body.EquipNext(Input.WeaponStep);
	}
	if (Input.bReload)
	{
		Body.Reload();
	}
	if (Input.bTreat)
	{
		Body.ToggleTreatment();
	}
	if (bJump && Body.Body().GetFunction().CanStand)
	{
		Body.Jump();
	}
}

void APeakPlayerController::StandDown()
{
	KeyLeaning = KeyLean();
	ManualLeanDeg = 0.0;
	bCrouchToggled = false;
	bSprintLatched = false;
	bTriggerSent = false;
	bTriggerPending = false;
}

void APeakPlayerController::ApplyGyroSettings()
{
	Gyro.Settings.YawSensitivity = GyroYawSensitivity;
	Gyro.Settings.PitchSensitivity = GyroPitchSensitivity;
	Gyro.Settings.LeanSensitivity = GyroLeanSensitivity;
	Gyro.Settings.InvertPitch = bInvertGyroPitch;
	Gyro.Settings.InvertLean = bInvertGyroLean;
	Gyro.Settings.Mode = bGyroLeanRate ? LeanMode::Rate : LeanMode::Tilt;
	Gyro.Settings.MaxLeanDeg = LeanPose::FullLeanDeg;
}

void APeakPlayerController::ApplyDisplaySettings()
{
	if (Graphics)
	{
		Graphics->Choose(GraphicsLevel);
		Graphics->SetBrightness(Brightness);
	}
	if (APeakCamera* Eye = Cast<APeakCamera>(PlayerCameraManager))
	{
		Eye->FieldOfView = FMath::Clamp(FieldOfView, 70.0f, 110.0f); // the file can hold anything
	}
	if (IConsoleVariable* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("peak.CameraMotion")))
	{
		Motion->Set(CameraMotion, ECVF_SetByGameOverride);
	}
	if (FAudioDeviceHandle Speakers = GetWorld()->GetAudioDevice())
	{
		Speakers->SetTransientPrimaryVolume(SoundVolume);
	}
}
