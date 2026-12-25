#include "PeakPlayerController.h"

#include "AudioDevice.h"
#include "Core/Credits.h"
#include "Core/Lean.h"
#include "Core/Quality.h"
#include "Core/Weapons.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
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
	RowMouse, RowStick, RowAimScale,
	RowGyroOn, RowGyroYaw, RowGyroPitch, RowGyroLean, RowLeanMode, RowInvertPitch, RowInvertLean,
	RowHoldGyro, RowRecentre,
	RowControls, RowReset, RowCredits, RowResume, RowQuit, RowCount
};

/** A line that holds a setting. The others do something when pressed. */
static bool IsSetting(int32 Row)
{
	return Row < RowHoldGyro;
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

MenuShape APeakPlayerController::ShapeOf(const TArray<FPeakMenuRow>& Rows)
{
	std::vector<bool> Headings;
	for (const FPeakMenuRow& Entry : Rows)
	{
		Headings.push_back(!Entry.Heading.IsEmpty());
	}
	return MenuShape(Headings);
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
	if (bMenuOpen && bSettingsChanged)
	{
		SaveConfig(); // the window was closed with the menu open
	}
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
	Device.SonyPresent(HasSonyLayout());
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

	// A click that closed the menu must not fire the gun, however long the button stays down.
	bMouseSpent = (bMouseSpent || bMenuOpen || bMenuWasOpen) && (IsInputKeyDown(EKeys::LeftMouseButton) || IsInputKeyDown(EKeys::RightMouseButton));
	if (bMouseSpent)
	{
		Input.bFireDown = Input.bFirePressed = Input.bAim = false;
	}

	const APeakGameMode* Mode = APeakGameMode::Get(this);
	APeakStory* Story = Mode ? Mode->Story() : nullptr;
	const bool bOtherShare = !HasSonyLayout() && WasInputKeyJustPressed(EKeys::Gamepad_Special_Left);
	if (Story && !bMenuOpen && !bMenuWasOpen && (WasInputKeyJustPressed(EKeys::Enter) || bOtherShare || (PadPressed & PadShare)))
	{
		if (Story->Act() == EPeakAct::End)
		{
			RestartLevel();
			return;
		}
		Story->SkipParty(); // does nothing after the party
	}

	APeakCharacter* Body = Cast<APeakCharacter>(GetPawn());
	bLeanTip = Tip.Update(Body ? Body->LeanDeg() : 0.0, Body && Body->IsActive() && !bMenuOpen && !bHelpVisible && !(Story && Story->IsHeld()), DeltaTime);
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

bool APeakPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	if (Params.Key.IsGamepadKey())
	{
		// While a Sony pad is read directly, Unreal's gamepad is only its echo.
		const bool bMoved = Params.Event == IE_Axis ? FMath::Abs(Params.AmountDepressed) > 0.25f : Params.Event == IE_Pressed;
		if (bMoved && !HasSonyLayout())
		{
			Device.Use(InputDevice::OtherPad);
		}
	}
	else if (Params.Key == EKeys::MouseX || Params.Key == EKeys::MouseY)
	{
		Device.MouseMoved(FMath::Abs(Params.AmountDepressed));
	}
	else if (Params.Event == IE_Pressed)
	{
		Device.Use(InputDevice::Keyboard);
	}
	return Super::InputKey(Params);
}

FString APeakPlayerController::KeyName(Prompt What) const
{
	return ANSI_TO_TCHAR(KeyOf(What, Device.Now()));
}

FString APeakPlayerController::LeanKeys() const
{
	if (Device.Now() == InputDevice::Keyboard)
	{
		return KeyName(Prompt::Lean);
	}
	// What rolls is the thing with the sensor in it, whatever has the buttons.
	return GyroSource == EPeakGyroSource::None || !bGyroOn ? KeyName(Prompt::LeanByStick)
		: FString(ANSI_TO_TCHAR(KeyOf(Prompt::Lean, GyroSource == EPeakGyroSource::Phone ? InputDevice::OtherPad : InputDevice::SonyPad)));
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
		if (IsPadTouched(Sample.State))
		{
			Device.Use(InputDevice::SonyPad);
		}
		Pressed |= Edges;
		Input.bFirePressed |= Sample.State.RightTrigger > PeakInput::FireThreshold && Pad.RightTrigger <= PeakInput::FireThreshold;
		PressGyroButtons(Edges);
		if (GyroSource == EPeakGyroSource::SonyPad)
		{
			MotionSample Motion;
			Motion.GyroDegPerSec = Sample.State.GyroDegPerSec;
			Motion.AccelG = Sample.State.AccelG;
			Motion.DeltaSeconds = Sample.DeltaSeconds;
			FeedGyro(Input, Motion, (Sample.State.Buttons & PadL1) != 0 || IsInputKeyDown(EKeys::Tab));
		}
		Pad = Sample.State;
	}

	StepGyroSensitivity(Pressed);
	FVector2D RightStick(Pad.RightX, Pad.RightY);
	if (!bGyroOn && (Pad.Buttons & PadL1))
	{
		LeanWithStick(Input, RightStick);
	}
	AddSticks(Input, FVector2D(Pad.LeftX, Pad.LeftY), RightStick, DeltaSeconds);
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
		LeanWithStick(Input, RightStick); // there is no gyro in these pads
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
	const bool bClutch = IsInputKeyDown(EKeys::Tab) || (HasSonyLayout() ? (Pad.Buttons & PadL1) != 0 : IsInputKeyDown(EKeys::Gamepad_LeftShoulder));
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

void APeakPlayerController::LeanWithStick(FPeakFrameInput& Input, FVector2D& RightStick) const
{
	// The stick's position is the lean angle.
	Input.bLeanStick = true;
	Input.LeanStick = PeakInput::ShapeStick(FVector2D(RightStick.X, 0.0), StickDeadzone, 1.0).X;
	RightStick.X = 0.0;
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

SliderRange APeakPlayerController::RangeOf(int32 Row)
{
	switch (Row)
	{
	case PeakInput::RowBrightness: return {0.8, 1.5, 0.05};
	case PeakInput::RowFov: return {70.0, 110.0, 1.0};
	case PeakInput::RowMouse: return {0.05, 10.0, 0.05, 0.01, 0.5, false};
	case PeakInput::RowStick: return {60.0, 600.0, 10.0};
	case PeakInput::RowAimScale: return {0.1, 1.5, 0.05};
	case PeakInput::RowGyroYaw:
	case PeakInput::RowGyroPitch: return {PeakInput::MinSensitivity, PeakInput::MaxSensitivity, PeakInput::SensitivityStep};
	case PeakInput::RowGyroLean: return {0.25, 4.0, 0.05};
	default: return {0.0, 1.0, 0.05};
	}
}

float* APeakPlayerController::SliderOf(int32 Row)
{
	switch (Row)
	{
	case PeakInput::RowBrightness: return &Brightness;
	case PeakInput::RowFov: return &FieldOfView;
	case PeakInput::RowCameraMotion: return &CameraMotion;
	case PeakInput::RowVolume: return &SoundVolume;
	case PeakInput::RowMouse: return &MouseSensitivity;
	case PeakInput::RowStick: return &StickYawDegPerSec;
	case PeakInput::RowAimScale: return &AimSensitivityScale;
	case PeakInput::RowGyroYaw: return &GyroYawSensitivity;
	case PeakInput::RowGyroPitch: return &GyroPitchSensitivity;
	case PeakInput::RowGyroLean: return &GyroLeanSensitivity;
	default: return nullptr;
	}
}

TArray<FPeakMenuRow> APeakPlayerController::DescribeMenu() const
{
	const auto Times = [](float Value) { return FString::Printf(TEXT("%.2f"), Value); };
	const auto Percent = [](float Value) { return FString::Printf(TEXT("%.0f %%"), Value * 100.0f); };
	const auto OnOff = [](bool bOn) { return FString(bOn ? TEXT("On") : TEXT("Off")); };
	const auto Slider = [](int32 Row, float Value) { return static_cast<float>(RangeOf(Row).Along(Value)); };
	const bool bPhone = GyroSource == EPeakGyroSource::Phone;
	const TCHAR* Hand = bPhone ? TEXT("phone") : TEXT("pad"); // the thing that is turned
	// Whoever sits at the keyboard may still have a pad or phone beside it.
	const auto PadKey = [this](Prompt What)
	{
		return Device.Now() == InputDevice::Keyboard ? KeyName(What) + TEXT(" or ") + ANSI_TO_TCHAR(KeyOf(What, InputDevice::SonyPad)) : KeyName(What);
	};
	const FString Sensor = bPhone ? FString(TEXT("phone")) : GyroSource == EPeakGyroSource::SonyPad ? GetPadName() : FString(TEXT("none connected"));

	TArray<FPeakMenuRow> Rows;
	Rows.SetNum(PeakInput::RowCount);
	const FString Level = ANSI_TO_TCHAR(QualityName(QualityToUse(GraphicsLevel, Peak::AutomaticQuality())));
	Rows[PeakInput::RowGraphics] = {TEXT("Graphics"), GraphicsLevel < 0 ? Level + TEXT(" (automatic)") : Level, -1.0f, TEXT("Picture and sound"),
		TEXT("A lower level runs faster. Automatic: chosen for your graphics card.")};
	Rows[PeakInput::RowBrightness] = {TEXT("Brightness"), Percent(Brightness), Slider(PeakInput::RowBrightness, Brightness), FString(),
		TEXT("How bright the whole picture is.")};
	Rows[PeakInput::RowFov] = {TEXT("Field of view"), FString::Printf(TEXT("%.0f\u00b0"), FieldOfView), Slider(PeakInput::RowFov, FieldOfView), FString(),
		TEXT("How much you see to the sides. Wider makes everything look smaller.")};
	Rows[PeakInput::RowCameraMotion] = {TEXT("Camera motion"), Percent(CameraMotion), Slider(PeakInput::RowCameraMotion, CameraMotion), FString(),
		TEXT("How much the view moves with your steps. Lower it if you feel sick.")};
	Rows[PeakInput::RowVolume] = {TEXT("Volume"), Percent(SoundVolume), Slider(PeakInput::RowVolume, SoundVolume), FString(),
		TEXT("How loud the game is.")};
	Rows[PeakInput::RowMouse] = {TEXT("Mouse"), Times(MouseSensitivity), Slider(PeakInput::RowMouse, MouseSensitivity), TEXT("Sensitivity"),
		FString::Printf(TEXT("Now %.0f cm of mouse turn you round once (360\u00b0) at 800 dpi, %.0f cm at 1600 dpi."),
			MouseCmPerTurn(MouseSensitivity, 800.0), MouseCmPerTurn(MouseSensitivity, 1600.0))};
	Rows[PeakInput::RowStick] = {TEXT("Stick"), FString::Printf(TEXT("%.0f\u00b0/s"), StickYawDegPerSec), Slider(PeakInput::RowStick, StickYawDegPerSec), FString(),
		FString::Printf(TEXT("The right stick, pushed all the way, now turns you round once in %.1f s. Up and down is slower."), 360.0f / FMath::Max(StickYawDegPerSec, 1.0f))};
	Rows[PeakInput::RowAimScale] = {TEXT("While aiming"), Percent(AimSensitivityScale), Slider(PeakInput::RowAimScale, AimSensitivityScale), FString(),
		TEXT("Look speed over the sights, for mouse, stick and gyro. 100 % is the same as from the hip. Leaning stays the same.")};
	Rows[PeakInput::RowGyroOn] = {TEXT("Gyro"), OnOff(bGyroOn), -1.0f, TEXT("Gyro: ") + Sensor,
		GyroSource == EPeakGyroSource::None ? TEXT("Aim by moving the pad. Needs a DualSense, a DualShock 4 or a phone (DSU). None is connected now.")
			: TEXT("Turn or tilt it to look, roll it to lean. Off: hold the shoulder button and use the right stick to lean.")};
	Rows[PeakInput::RowGyroYaw] = {TEXT("Turn"), TEXT("x ") + Times(GyroYawSensitivity), Slider(PeakInput::RowGyroYaw, GyroYawSensitivity), FString(),
		FString::Printf(TEXT("Turn the %s 10\u00b0 and you turn %.0f\u00b0. To turn round once (360\u00b0) your hand turns %.0f\u00b0. At x 1.00 both turn the same."), Hand, 10.0f * GyroYawSensitivity, HandDegPerTurn(GyroYawSensitivity))};
	Rows[PeakInput::RowGyroPitch] = {TEXT("Up and down"), TEXT("x ") + Times(GyroPitchSensitivity), Slider(PeakInput::RowGyroPitch, GyroPitchSensitivity), FString(),
		FString::Printf(TEXT("Tilt the %s 10\u00b0 and you look %.0f\u00b0 up or down."), Hand, 10.0f * GyroPitchSensitivity)};
	Rows[PeakInput::RowGyroLean] = {TEXT("Lean"), TEXT("x ") + Times(GyroLeanSensitivity), Slider(PeakInput::RowGyroLean, GyroLeanSensitivity), FString(),
		FString::Printf(TEXT("Roll the %s %.0f\u00b0 to the side to lean all the way (%.0f\u00b0)."), Hand, HandDegForFullLean(Gyro.Settings), Gyro.Settings.MaxLeanDeg)};
	Rows[PeakInput::RowLeanMode] = {TEXT("Lean follows"), bGyroLeanRate ? TEXT("Movement") : TEXT("Tilt"), -1.0f, FString(),
		bGyroLeanRate ? FString::Printf(TEXT("Rolling the %s adds to the lean, and it stays until you roll back or recentre."), Hand)
			: FString::Printf(TEXT("Your lean is as far over as the %s is. Hold it level to stand straight."), Hand)};
	Rows[PeakInput::RowInvertPitch] = {TEXT("Invert up and down"), OnOff(bInvertGyroPitch), -1.0f, FString(),
		FString::Printf(TEXT("On: tilting the %s up looks down."), Hand)};
	Rows[PeakInput::RowInvertLean] = {TEXT("Invert lean"), OnOff(bInvertGyroLean), -1.0f, FString(),
		FString::Printf(TEXT("On: rolling the %s right leans left."), Hand)};
	Rows[PeakInput::RowHoldGyro] = {TEXT("Pause the gyro (ratchet)"), TEXT("Hold ") + PadKey(Prompt::HoldGyro), -1.0f, FString(),
		TEXT("In the game: hold it, bring your hand back to a comfortable place, let go. The view and the lean stay where they are meanwhile.")};
	Rows[PeakInput::RowRecentre] = {TEXT("Recentre the gyro"), PadKey(Prompt::Recentre), -1.0f, FString(),
		FString::Printf(TEXT("How you hold the %s now becomes standing straight. Press here, or use the button in the game."), Hand)};
	Rows[PeakInput::RowControls] = {TEXT("Show all controls"), FString(), -1.0f, TEXT("Game"), TEXT("What every key and button does. F1 shows it in the game.")};
	Rows[PeakInput::RowReset] = {TEXT("Reset all settings"), bResetAsked ? TEXT("Press again to reset") : TEXT(""), -1.0f, FString(), TEXT("Puts every setting on this page back to how the game came.")};
	Rows[PeakInput::RowCredits] = {TEXT("Credits"), FString(), -1.0f, FString(), TEXT("Who made the models and textures.")};
	Rows[PeakInput::RowResume] = {TEXT("Back to the game"), FString(), -1.0f, FString(), TEXT("Your settings are saved when you leave this page.")};
	Rows[PeakInput::RowQuit] = {TEXT("Quit"), FString(), -1.0f, FString(), TEXT("Saves the settings and closes the game.")};
	return Rows;
}

void APeakPlayerController::SetMenuOpen(bool bOpen)
{
	bMenuOpen = bOpen;
	bCreditsOpen = bControlsOpen = bResetAsked = bPointer = false;
	DraggedRow = INDEX_NONE;
	Pointer = FVector2D(0.0, 540.0);
	MenuRepeatSeconds = 0.0;
	SetPause(bOpen);
	if (!bOpen && bSettingsChanged)
	{
		SaveConfig();
		bSettingsChanged = false;
	}
}

void APeakPlayerController::UpdateMenu(double DeltaSeconds)
{
	// The left stick works like the d-pad here.
	constexpr double Pushed = 0.6;
	const uint32 PadHeld = Pad.Buttons | (Pad.LeftY > Pushed ? PadUp : 0u) | (Pad.LeftY < -Pushed ? PadDown : 0u)
		| (Pad.LeftX > Pushed ? PadRight : 0u) | (Pad.LeftX < -Pushed ? PadLeft : 0u);
	const uint32 PadFresh = PadPressed | (PadHeld & ~MenuPadHeld);
	MenuPadHeld = PadHeld;
	const auto Pressed = [this, PadFresh](std::initializer_list<FKey> Keys, uint32 Buttons)
	{
		for (const FKey& Key : Keys)
		{
			if (WasInputKeyJustPressed(Key))
			{
				return true;
			}
		}
		return (PadFresh & Buttons) != 0;
	};
	const auto Held = [this, PadHeld](std::initializer_list<FKey> Keys, uint32 Buttons)
	{
		for (const FKey& Key : Keys)
		{
			if (IsInputKeyDown(Key))
			{
				return true;
			}
		}
		return (PadHeld & Buttons) != 0;
	};

	const APeakGameMode* Mode = APeakGameMode::Get(this);
	const APeakStory* Story = Mode ? Mode->Story() : nullptr;
	// While the party or the end is on, Share skips or restarts instead.
	const bool bShareTaken = Story && (Story->CanSkip() || Story->Act() == EPeakAct::End);
	if (!bMenuOpen)
	{
		if (Pressed({EKeys::Escape}, 0u) || (!bShareTaken && Pressed({EKeys::Gamepad_Special_Left}, PadShare)))
		{
			SetMenuOpen(true);
		}
		return;
	}
	const bool bBack = Pressed({EKeys::Escape, EKeys::RightMouseButton, EKeys::Gamepad_Special_Left, EKeys::Gamepad_Special_Right, EKeys::Gamepad_FaceButton_Right}, PadShare | PadOptions | PadCircle);
	const bool bPress = Pressed({EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom}, PadCross);
	if ((bCreditsOpen || bControlsOpen) && (bBack || bPress || Pressed({EKeys::LeftMouseButton, EKeys::F1}, 0u)))
	{
		bCreditsOpen = bControlsOpen = false; // back to the settings, not to the game
		return;
	}
	if (bBack)
	{
		SetMenuOpen(false);
		return;
	}
	if (bControlsOpen)
	{
		return;
	}

	const auto Across = [](bool bMore, bool bLess) { return (bMore ? 1 : 0) - (bLess ? 1 : 0); };
	const int32 Down = Across(Pressed({EKeys::Down, EKeys::S, EKeys::MouseScrollDown, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down}, PadDown),
		Pressed({EKeys::Up, EKeys::W, EKeys::MouseScrollUp, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up}, PadUp));
	const int32 Side = Across(Pressed({EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right}, PadRight),
		Pressed({EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left}, PadLeft));
	if (bCreditsOpen)
	{
		constexpr int32 Leap = 5;
		const int32 Page = Across(Pressed({EKeys::PageDown}, 0u), Pressed({EKeys::PageUp}, 0u));
		FirstCredit = FMath::Clamp(FirstCredit + Down + (Side + Page) * Leap, 0, FMath::Max(Credits.Num() - 1, 0));
		return;
	}
	if (UpdateMenuMouse())
	{
		return;
	}
	if (Down != 0)
	{
		MenuRow = (MenuRow + Down + PeakInput::RowCount) % PeakInput::RowCount;
	}
	if (Down != 0 || Side != 0)
	{
		bPointer = bResetAsked = false;
		MenuRepeatSeconds = PeakInput::MenuRepeatDelay;
	}
	if (bPress)
	{
		PressMenuRow();
		return;
	}
	if (Side != 0)
	{
		ChangeSetting(Side);
	}

	// Held keys repeat. A switch must not flicker, and nothing runs past the first or last line.
	MenuRepeatSeconds -= DeltaSeconds;
	if (MenuRepeatSeconds <= 0.0)
	{
		MenuRepeatSeconds = PeakInput::MenuRepeatInterval;
		const int32 HeldSide = Across(Held({EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right}, PadRight),
			Held({EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left}, PadLeft));
		const int32 HeldDown = Across(Held({EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down}, PadDown),
			Held({EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up}, PadUp));
		if (HeldDown != 0)
		{
			MenuRow = FMath::Clamp(MenuRow + HeldDown, 0, PeakInput::RowCount - 1);
		}
		else if (HeldSide != 0 && SliderOf(MenuRow))
		{
			ChangeSetting(HeldSide);
		}
	}
}

bool APeakPlayerController::UpdateMenuMouse()
{
	float MouseX = 0.0f;
	float MouseY = 0.0f;
	GetInputMouseDelta(MouseX, MouseY);
	const MenuShape Shape = ShapeOf(DescribeMenu());
	const bool bMoved = MouseX != 0.0f || MouseY != 0.0f;
	if (bMoved)
	{
		// One pixel per count, whatever the sensitivity in the game is.
		int32 Wide = 1920;
		int32 High = 1080;
		GetViewportSize(Wide, High);
		const double HalfWidth = 540.0 * Wide / FMath::Max(High, 1);
		Pointer.X = FMath::Clamp(Pointer.X + MouseX / MouseDegPerCount, -HalfWidth, HalfWidth);
		Pointer.Y = FMath::Clamp(Pointer.Y - MouseY / MouseDegPerCount, 0.0, 1080.0);
		bPointer = true;
	}
	const int32 Under = Shape.RowAt(Pointer.X, Pointer.Y);
	if (bMoved && DraggedRow == INDEX_NONE && Under != INDEX_NONE && Under != MenuRow)
	{
		MenuRow = Under;
		bResetAsked = false;
	}
	const bool bClick = WasInputKeyJustPressed(EKeys::LeftMouseButton);
	if (bClick && !bPointer)
	{
		PressMenuRow(); // chosen with the wheel
		return true;
	}
	if (bClick && Under != INDEX_NONE)
	{
		MenuRow = Under;
		if (!SliderOf(Under))
		{
			PressMenuRow();
			return true;
		}
		DraggedRow = MenuShape::OnBar(Pointer.X) ? Under : INDEX_NONE;
	}
	if (DraggedRow == INDEX_NONE)
	{
		return false;
	}
	float& Value = *SliderOf(DraggedRow);
	const float Wanted = static_cast<float>(RangeOf(DraggedRow).At(MenuShape::BarShare(Pointer.X)));
	if (Wanted != Value)
	{
		Value = Wanted;
		ApplySettings();
	}
	if (!IsInputKeyDown(EKeys::LeftMouseButton))
	{
		DraggedRow = INDEX_NONE;
	}
	return true;
}

void APeakPlayerController::ChangeSetting(int32 Direction)
{
	if (!PeakInput::IsSetting(MenuRow))
	{
		return;
	}
	if (float* Value = SliderOf(MenuRow))
	{
		*Value = static_cast<float>(RangeOf(MenuRow).Next(*Value, Direction));
	}
	switch (MenuRow)
	{
	case PeakInput::RowGraphics:
		GraphicsLevel = (static_cast<int32>(QualityToUse(GraphicsLevel, Peak::AutomaticQuality())) + Direction + QualityLevels) % QualityLevels;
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
	ApplySettings();
}

void APeakPlayerController::ApplySettings()
{
	bSettingsChanged = true;
	if (MenuRow == PeakInput::RowStick)
	{
		StickPitchDegPerSec = StickYawDegPerSec * (PeakDefaults::StickPitchDegPerSec / PeakDefaults::StickYawDegPerSec);
	}
	ApplyGyroSettings();
	ApplyDisplaySettings();
}

void APeakPlayerController::PressMenuRow()
{
	const bool bSure = bResetAsked;
	bResetAsked = false;
	switch (MenuRow)
	{
	case PeakInput::RowRecentre:
		Gyro.Recenter();
		SetMenuOpen(false);
		break;
	case PeakInput::RowControls:
		bControlsOpen = true;
		break;
	case PeakInput::RowReset:
		bResetAsked = !bSure;
		if (bSure)
		{
			ResetSettings();
		}
		break;
	case PeakInput::RowCredits:
		OpenCredits();
		break;
	case PeakInput::RowResume:
		SetMenuOpen(false);
		break;
	case PeakInput::RowQuit:
		SetMenuOpen(false);
		ConsoleCommand(TEXT("quit"));
		break;
	default:
		if (!SliderOf(MenuRow))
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
	GyroLeanDeg = 0.0;
	Gyro.Recenter();
	ApplySettings();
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
