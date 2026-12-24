#include "PeakPlayerController.h"

#include "Core/Lean.h"
#include "Core/Weapons.h"
#include "InputCoreTypes.h"
#include "PeakCharacter.h"
#include "PeakGameMode.h"
#include "PeakStory.h"

using namespace PeakCore;

namespace PeakInput
{
constexpr double FireThreshold = 0.5;
constexpr double AimThreshold = 0.3;
constexpr double MaxPitchDeg = 88.0;
constexpr float SensitivityStep = 0.25f;
constexpr float MinSensitivity = 0.5f;
constexpr float MaxSensitivity = 12.0f;

/** Radial deadzone, rescaled so that motion starts from zero at its edge. */
static FVector2D ShapeStick(const FVector2D& Raw, double Deadzone, double Curve)
{
	const double Size = Raw.Size();
	const double Travel = Ramp(Size, Deadzone, 1.0);
	return Travel > 0.0 ? Raw * (FMath::Pow(Travel, Curve) / Size) : FVector2D::ZeroVector;
}
}

void APeakPlayerController::BeginPlay()
{
	Super::BeginPlay();
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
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
	UpdateGyroSource();
	ReadMouseAndKeyboard(Input);
	ReadSonyPad(Input, DeltaTime);
	if (!bPadConnected)
	{
		// Tools that emulate an Xbox pad for a Sony pad would otherwise deliver every input twice.
		ReadOtherPad(Input, DeltaTime);
	}
	ReadGyroKeys();
	ReadPhone(Input);
	UpdateHelp(DeltaTime);

	const APeakGameMode* Mode = APeakGameMode::Get(this);
	APeakStory* Story = Mode ? Mode->Story() : nullptr;
	if (Story && (WasInputKeyJustPressed(EKeys::Enter) || (PadPressed & PadShare)))
	{
		if (Story->Act() == EPeakAct::End)
		{
			RestartLevel();
			return;
		}
		Story->SkipParty(); // does nothing after the party
	}

	APeakCharacter* Body = Cast<APeakCharacter>(GetPawn());
	if (!Body || !Body->IsActive() || (Story && Story->IsHeld()))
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

void APeakPlayerController::ReadSonyPad(FPeakFrameInput& Input, double DeltaSeconds)
{
	PadPressed = 0;
	if (PadReader)
	{
		PadReader->Drain(PadSamples);
	}
	if (!bPadConnected)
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
	if (!bPadConnected)
	{
		// Same places as on a Sony pad. View stands in for the touchpad, which these pads do not have.
		Edges |= Edge(EKeys::Gamepad_Special_Right, PadOptions) | Edge(EKeys::Gamepad_Special_Left, PadTouch)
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
	const bool bClutch = bPadConnected ? (Pad.Buttons & PadL1) != 0 : IsInputKeyDown(EKeys::Gamepad_LeftShoulder);
	for (const MotionSample& Motion : PhoneSamples)
	{
		FeedGyro(Input, Motion, bClutch);
	}
}

void APeakPlayerController::PressGyroButtons(uint32 Edges)
{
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
	const GyroOutput Turn = Gyro.Update(Motion, bGyroOn && !bClutch);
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
	if (Input.LeanKeys != 0.0)
	{
		ManualLeanDeg = MoveTowards(ManualLeanDeg, Input.LeanKeys > 0.0 ? Highest : Lowest, KeyLeanDegPerSec * DeltaSeconds);
	}
	else if (Input.bLeanStick)
	{
		ManualLeanDeg = Input.LeanStick * Full;
	}
	else if (!Input.bLeanMouse)
	{
		ManualLeanDeg = MoveTowards(ManualLeanDeg, 0.0, KeyLeanDegPerSec * DeltaSeconds);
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
	Gyro.Settings.Mode = bGyroLeanRate ? LeanMode::Rate : LeanMode::Tilt;
	Gyro.Settings.MaxLeanDeg = LeanPose::FullLeanDeg;
}
