#include "PeakPlayerController.h"

#include "AudioDevice.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Core/Lean.h"
#include "Core/Quality.h"
#include "Core/Screens.h"
#include "Core/Weapons.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PeakCharacter.h"
#include "PeakGameMode.h"
#include "PeakHud.h"
#include "PeakPlayground.h"
#include "PeakQuality.h"
#include "PeakStory.h"
#include "PeakTuner.h"
#include "ShaderCompiler.h"
#include "ShaderPipelineCache.h"

#include <algorithm>
#include <initializer_list>

using namespace PeakCore;

namespace PeakInput
{
constexpr double LongestWaitToPlay = 90.0;

/** What the engine still has to translate for the graphics card. Whoever plays before that sees the picture stop for a moment at every new material. */
static int32 ShadersLeft()
{
	int32 Left = static_cast<int32>(FShaderPipelineCache::NumPrecompilesRemaining());
#if WITH_EDITOR
	if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
	{
		Left += FMath::Max(1, GShaderCompilingManager->GetNumRemainingJobs());
	}
#endif
	return Left;
}

constexpr double FireThreshold = 0.5;
constexpr double AimThreshold = 0.3;
constexpr double MaxPitchDeg = 88.0;
constexpr float SensitivityStep = 0.25f;
constexpr float MinSensitivity = 0.5f;
constexpr float MaxSensitivity = 12.0f;
constexpr double MenuRepeatDelay = 0.4;
constexpr double MenuRepeatInterval = 0.07;

constexpr double MinKeyLean = 0.2;
constexpr double WheelLean = 0.1;       // one click, as a share of the full lean
constexpr double TrialReachDeg = 60.0;  // from the middle of the field to its edge
constexpr double EndReadSeconds = 3.0;  // nobody skips the last screen by accident
constexpr double ReturnAfter = 0.8;     // seconds dead before a press counts, or the last shot would be one
// Above the roofs south of the towers, with the fallen one leaning in the right half of the picture.
const FVector TitleFrom(-1500.0, 7000.0, 6000.0);
const FRotator TitleTowards(-9.0, -86.0, 0.0);
constexpr float TitleFov = 80.0f;
constexpr double LightsGather = 1.7; // seconds, see LightArt::Leave

// The buttons that work the tuning window while it is in hand. Everything else goes on playing.
constexpr uint32 TunerButtons = PadUp | PadDown | PadLeft | PadRight | PadCross | PadCircle | PadSquare;

static TunedChoice RatchetWorks{"Gyro", "Ratchet", 0, {"While held", "Press on, press off"}, "How the button that pauses the gyro works."};
static TunedSwitch RatchetHoldsLean{"Gyro", "Ratchet holds the lean", true, "Off: with the ratchet on, rolling still leans."};
static Tuned LeanDeadzone{"Gyro", "Lean starts at", 1.5, 0.0, 10.0, 0.25, "\xC2\xB0", "A roll smaller than this does nothing."};
static Tuned Tightening{"Gyro", "Hides hand tremor", 1.2, 0.0, 10.0, 0.1, "\xC2\xB0/s", "Slower motion than this is made smaller, without delay."};
static Tuned SmoothBelow{"Gyro", "Smooths slow motion", 2.5, 0.0, 20.0, 0.5, "\xC2\xB0/s", "Below this speed. Faster motion always goes through raw."};
static Tuned SmoothFor{"Gyro", "Smoothing time", 0.06, 0.0, 0.25, 0.01, "s", "More is calmer, and later."};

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
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	const APeakStory* Story = Mode ? Mode->Story() : nullptr;
	const double Lying = Story && Cast<APeakCharacter>(OutVT.Target) ? Story->Lying() : 0.0;
	if (Lying > 0.0)
	{
		// Waking up on the floor. Only the picture lies there: the body stands already and can walk at any moment.
		OutVT.POV.Location.Z -= 78.0 * Lying;
		OutVT.POV.Rotation.Roll += 26.0 * Lying;
		OutVT.POV.Rotation.Pitch += 14.0 * Lying;
	}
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
	Tuner = std::make_shared<FPeakTuner>(*this);
}

void APeakPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Tuner.reset(); // saves what was tuned
	if (bSettingsChanged)
	{
		SaveConfig(); // the window was closed with the menu open, or the wheel changed the lean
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
	GyroTurnedDeg = 0.0;
	bRecentred = bRatchetHeld = bSwappedHands = false;
	const bool bTunerHadMouse = Tuner && Tuner->HasMouse();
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
	if (Tuner)
	{
		Tuner->Update(Pad.Buttons, PadPressed);
	}
	UpdateTitle(DeltaTime);
	UpdateMenu(DeltaTime);

	// A click that closed the menu must not fire the gun, however long the button stays down.
	bMouseSpent = (bMouseSpent || bMenuOpen || bMenuWasOpen || bTunerHadMouse) && (IsInputKeyDown(EKeys::LeftMouseButton) || IsInputKeyDown(EKeys::RightMouseButton));
	if (bMouseSpent)
	{
		Input.bFireDown = Input.bFirePressed = Input.bAim = false;
	}

	APeakStory* Story = FindStory();
	const bool bOtherShare = !HasSonyLayout() && WasInputKeyJustPressed(EKeys::Gamepad_Special_Left);
	if (Story && !bMenuOpen && !bMenuWasOpen && !TunerTookKeys() && (WasInputKeyJustPressed(EKeys::Enter) || bOtherShare || (PadPressed & PadShare)))
	{
		Story->SkipParty(); // does nothing after the party
	}

	APeakCharacter* Body = Cast<APeakCharacter>(GetPawn());
	if (IsTrying())
	{
		UpdateTrial(Input, DeltaTime);
		if (Body)
		{
			Body->Intent = FPeakIntent();
		}
		return;
	}
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	if (Body && Mode && !bMenuOpen)
	{
		Witness.Update(*Mode, *Body, DeltaTime);
		if (UpdateReturn(*Body, Input))
		{
			bMouseSpent = true; // that press must not fire the new gun
			StandDown();
			return;
		}
	}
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
	UpdateLesson(*Body, DeltaTime);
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

HandsOn APeakPlayerController::GetHands() const
{
	HandsOn Hands;
	Hands.Pad = Device.Now();
	// A pad that lies beside the keyboard is not what the player leans with. A phone may well be.
	Hands.Gyro = bGyroOn && GyroSource != EPeakGyroSource::None && !(Hands.Pad == InputDevice::Keyboard && GyroSource == EPeakGyroSource::SonyPad);
	Hands.Phone = GyroSource == EPeakGyroSource::Phone;
	return Hands;
}

FString APeakPlayerController::DescribeDevice() const
{
	if (GyroSource == EPeakGyroSource::Phone)
	{
		return FString(bPhonePad ? TEXT("Phone: gyro and buttons") : TEXT("Phone: gyro")) + (bGyroOn ? TEXT("") : TEXT(", turned off"));
	}
	if (bPadConnected)
	{
		return GetPadName() + (bGyroOn ? TEXT(", gyro on") : TEXT(", gyro off"));
	}
	if (IsPhoneServerFound())
	{
		return TEXT("GyroPhone found, but the phone sends nothing yet");
	}
	return Device.Now() == InputDevice::OtherPad ? TEXT("Controller without gyro") : TEXT("Keyboard and mouse");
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
		PhoneMotion.Reset();
		PhoneTold = 0.0;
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

	const bool bFree = !Tuner || !Tuner->HasMouse();
	float MouseX = 0.0f;
	float MouseY = 0.0f;
	if (bFree)
	{
		GetInputMouseDelta(MouseX, MouseY);
	}
	Input.bLeanMouse = IsInputKeyDown(EKeys::LeftAlt);
	(Input.bLeanMouse ? Input.LeanMouseDeg : Input.Look.X) += static_cast<double>(MouseX) * MouseSensitivity;
	Input.Look.Y += static_cast<double>(MouseY) * MouseSensitivity;

	Input.bFireDown |= bFree && IsInputKeyDown(EKeys::LeftMouseButton);
	Input.bFirePressed |= bFree && WasInputKeyJustPressed(EKeys::LeftMouseButton);
	Input.bAim |= bFree && IsInputKeyDown(EKeys::RightMouseButton);
	Input.bSprint |= IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
	Input.bCrouch |= IsInputKeyDown(EKeys::C) || IsInputKeyDown(EKeys::LeftControl);
	Input.bJump |= WasInputKeyJustPressed(EKeys::SpaceBar);
	Input.bReload |= WasInputKeyJustPressed(EKeys::R);
	Input.bPull |= IsInputKeyDown(EKeys::R);
	Input.bSwapHands |= WasInputKeyJustPressed(EKeys::F);
	Input.bRound |= IsInputKeyDown(EKeys::ThumbMouseButton) || IsInputKeyDown(EKeys::V);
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
	Input.WheelStep += bFree && WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1 : 0;
	Input.WheelStep -= bFree && WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1 : 0;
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

	const uint32 Taken = Tuner && Tuner->IsInHand() ? PeakInput::TunerButtons : 0u;
	for (const FPadSample& Sample : PadSamples)
	{
		// Comparing neighbouring reports finds presses that begin and end within one frame.
		const uint32 Edges = Sample.State.Buttons & ~Pad.Buttons;
		if (IsPadTouched(Sample.State))
		{
			Device.Use(InputDevice::SonyPad);
		}
		PadPressed |= Edges;
		Input.bFirePressed |= Sample.State.RightTrigger > PeakInput::FireThreshold && Pad.RightTrigger <= PeakInput::FireThreshold;
		PressGyroButtons(Edges & ~Taken);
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

	const uint32 Pressed = PadPressed & ~Taken;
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
	Input.bPull |= (Pad.Buttons & PadSquare) != 0;
	Input.bSwapHands |= (Pressed & PadR3) != 0;
	Input.bRound |= (Pad.Buttons & PadR1) != 0;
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
	Input.WeaponStep += WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top) ? 1 : 0;
	Input.bSwapHands |= WasInputKeyJustPressed(EKeys::Gamepad_RightThumbstick);
	Input.bRound |= IsInputKeyDown(EKeys::Gamepad_RightShoulder);
	if (Tuner && Tuner->IsInHand())
	{
		return; // the others work the tuning window
	}
	Input.bCrouchToggle |= WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right);
	Input.bJump |= WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
	Input.bReload |= WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left);
	Input.bPull |= IsInputKeyDown(EKeys::Gamepad_FaceButton_Left);
	Input.bTreat |= WasInputKeyJustPressed(EKeys::Gamepad_DPad_Up);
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
		if (Tuner && Tuner->IsInHand())
		{
			Edges &= ~PeakInput::TunerButtons;
		}
		else
		{
			StepGyroSensitivity(Edge(EKeys::Gamepad_DPad_Left, PadLeft) | Edge(EKeys::Gamepad_DPad_Right, PadRight));
		}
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
	for (const FPeakPhoneSample& Sample : PhoneSamples)
	{
		PhoneMotion.Feed(Sample.Motion, Sample.Arrived);
	}
	const double Now = FPlatformTime::Seconds();
	PhoneMotion.Play(Now, [this, &Input, bClutch](const MotionSample& Motion, bool bTurns) { FeedGyro(Input, Motion, bClutch, bTurns); });
	if (Now - PhoneTold > 10.0)
	{
		const PhoneFlow::Report Told = PhoneMotion.Tell();
		if (PhoneTold > 0.0)
		{
			UE_LOG(LogTemp, Display, TEXT("Peak: phone motion: %.0f samples a second, longest gap %.0f ms, latest %.0f ms late, played %.0f ms later."),
				Told.Samples / (Now - PhoneTold), Told.GapMs, Told.LateMs, Told.WaitMs);
		}
		PhoneTold = Now;
	}
}

void APeakPlayerController::PressGyroButtons(uint32 Edges)
{
	if (bMenuOpen)
	{
		if (IsTrying() && (Edges & PadOptions))
		{
			Gyro.Recenter();
			TrialLook = FVector2D::ZeroVector;
		}
		return; // the same buttons work the menu
	}
	if (Edges & PadTouch)
	{
		bGyroOn = !bGyroOn;
		if (!bGyroOn)
		{
			GyroLeanDeg = 0.0;
		}
		Gyro.Recenter(); // the present grip becomes the middle, instead of resuming an old lean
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
		bRecentred = true;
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

void APeakPlayerController::FeedGyro(FPeakFrameInput& Input, const MotionSample& Motion, bool bClutchDown, bool bTurns)
{
	bRatchetOn = PeakInput::RatchetWorks == 1 ? bRatchetOn != (bClutchDown && !bClutchWasDown) : bClutchDown;
	bClutchWasDown = bClutchDown;
	const bool bClutch = bRatchetOn;
	// Fed even while the gyro is off, so that gravity and bias stay known.
	Gyro.Settings.LevelDeg = GyroTuning::Level;
	const bool bLive = bGyroOn && (!bMenuOpen || IsTrying());
	const GyroOutput Turn = Gyro.Update(Motion, bLive && !bClutch && bTurns, bLive && (!bClutch || !PeakInput::RatchetHoldsLean));
	GyroTurnedDeg += FMath::Abs(Turn.YawDeltaDeg);
	bRatchetHeld |= bClutch && bGyroOn;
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

bool APeakPlayerController::TunerTookKeys() const
{
	return Tuner && Tuner->TookKeys();
}

APeakStory* APeakPlayerController::FindStory() const
{
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	return Mode ? Mode->Story() : nullptr;
}

SliderRange APeakPlayerController::RangeOf(MenuItem Item)
{
	switch (Item)
	{
	case MenuItem::Brightness: return {0.8, 1.5, 0.05};
	case MenuItem::Fov: return {70.0, 110.0, 1.0};
	case MenuItem::Mouse: return {0.05, 10.0, 0.05, 0.01, 0.5, false};
	case MenuItem::Stick: return {60.0, 600.0, 10.0};
	case MenuItem::AimScale: return {0.1, 1.5, 0.05};
	case MenuItem::KeyDepth: return {PeakInput::MinKeyLean, 1.0, 0.05};
	case MenuItem::GyroYaw:
	case MenuItem::GyroPitch: return {PeakInput::MinSensitivity, PeakInput::MaxSensitivity, PeakInput::SensitivityStep};
	case MenuItem::GyroLean: return {0.25, 4.0, 0.05};
	default: return {0.0, 1.0, 0.05};
	}
}

float* APeakPlayerController::SliderOf(MenuItem Item)
{
	switch (Item)
	{
	case MenuItem::Brightness: return &Brightness;
	case MenuItem::Fov: return &FieldOfView;
	case MenuItem::CameraMotion: return &CameraMotion;
	case MenuItem::Volume: return &SoundVolume;
	case MenuItem::Mouse: return &MouseSensitivity;
	case MenuItem::Stick: return &StickYawDegPerSec;
	case MenuItem::AimScale: return &AimSensitivityScale;
	case MenuItem::KeyDepth: return &KeyLeanDepth;
	case MenuItem::GyroYaw: return &GyroYawSensitivity;
	case MenuItem::GyroPitch: return &GyroPitchSensitivity;
	case MenuItem::GyroLean: return &GyroLeanSensitivity;
	default: return nullptr;
	}
}

MenuItem APeakPlayerController::ChosenItem() const
{
	const APeakStory* Story = FindStory();
	const std::vector<MenuItem> Rows = MenuRows(Page, Story && Story->IsAtTitle());
	return MenuRow >= 0 && MenuRow < static_cast<int32>(Rows.size()) ? Rows[static_cast<size_t>(MenuRow)] : MenuItem::Count;
}

FString APeakPlayerController::NoteOn(MenuItem Item) const
{
	const TCHAR* Hand = GyroSource == EPeakGyroSource::Phone ? TEXT("phone") : TEXT("controller"); // the thing that is turned
	switch (Item)
	{
	case MenuItem::Tuning: return TEXT("A small window over the running game that changes how everything feels. F2, or L1 and Share on a pad, opens it at any time.");
	case MenuItem::Checkpoint: return TEXT("Start again at the last place you reached.");
	case MenuItem::Title: return TEXT("Leaves this run. What you did in it is lost.");
	case MenuItem::Graphics: return TEXT("A lower level runs faster. Automatic: chosen for your graphics card.");
	case MenuItem::Fov: return TEXT("How much you see to the sides. Wider makes everything look smaller.");
	case MenuItem::CameraMotion: return TEXT("How much the view moves with your steps. Lower it if you feel sick.");
	case MenuItem::Hints: return TEXT("What to press, at the moment you need it for the first time.");
	case MenuItem::Mouse:
		return FString::Printf(TEXT("Now %.0f cm of mouse turn you round once (360\u00b0) at 800 dpi, %.0f cm at 1600 dpi."), MouseCmPerTurn(MouseSensitivity, 800.0), MouseCmPerTurn(MouseSensitivity, 1600.0));
	case MenuItem::Stick:
		return FString::Printf(TEXT("The right stick, pushed all the way, turns you round once in %.1f s. Up and down is slower."), 360.0f / FMath::Max(StickYawDegPerSec, 1.0f));
	case MenuItem::AimScale: return TEXT("Look speed over the sights, for mouse, stick and gyro. 100 % is the same as from the hip. Leaning stays the same.");
	case MenuItem::KeyDepth: return TEXT("How far Q and E lean you. Turn the mouse wheel while you hold one to change it in the game. Alt and the mouse lean you by hand.");
	case MenuItem::GyroOn:
		return GyroSource == EPeakGyroSource::None ? FString(TEXT("Aim by moving the controller. Needs a DualSense, a DualShock 4 or a phone with GyroPhone. None is connected now."))
			: FString::Printf(TEXT("Turn or tilt the %s to look, roll it to lean. Off: hold the shoulder button and use the right stick to lean."), Hand);
	case MenuItem::GyroYaw:
		return FString::Printf(TEXT("Turn the %s 10\u00b0 and you turn %.0f\u00b0: a full turn takes %.0f\u00b0 of your hand."), Hand, 10.0f * GyroYawSensitivity, HandDegPerTurn(GyroYawSensitivity));
	case MenuItem::GyroPitch:
		return FString::Printf(TEXT("Tilt the %s 10\u00b0 and you look %.0f\u00b0 up or down."), Hand, 10.0f * GyroPitchSensitivity);
	case MenuItem::GyroLean:
		return FString::Printf(TEXT("Roll the %s %.0f\u00b0 to the side to lean all the way (%.0f\u00b0)."), Hand, HandDegForFullLean(Gyro.Settings), Gyro.Settings.MaxLeanDeg);
	case MenuItem::LeanFollows:
		return bGyroLeanRate ? FString::Printf(TEXT("Rolling the %s adds to the lean, and it stays until you roll back or recentre. The ratchet works as for turning."), Hand)
			: FString::Printf(TEXT("Your lean is how far the %s really is tilted against the ground. Level is always upright."), Hand);
	case MenuItem::InvertPitch: return FString::Printf(TEXT("On: tilting the %s up looks down."), Hand);
	case MenuItem::InvertLean: return FString::Printf(TEXT("On: rolling the %s right leans left."), Hand);
	case MenuItem::Ratchet: return TEXT("Hold it, bring your hands back to a comfortable place, let go. The view and the lean stay where they are meanwhile.");
	case MenuItem::Recentre: return bGyroLeanRate ? FString::Printf(TEXT("How you hold the %s now becomes standing straight. Press here, or use the button in the game."), Hand)
		: FString::Printf(TEXT("Where the %s points now becomes straight ahead. Upright needs no setting, it comes from the ground."), Hand);
	default: return FString();
	}
}

Screens::MenuView APeakPlayerController::DescribeMenu() const
{
	const auto Text = [](const FString& Words) { return std::string(TCHAR_TO_UTF8(*Words)); };
	const auto Times = [](float Value) { return Screens::Say("x %.2f", Value); };
	const auto Percent = [](float Value) { return Screens::Say("%.0f %%", Value * 100.0f); };
	const auto OnOff = [](bool bOn) { return std::string(bOn ? "On" : "Off"); };
	// Key names without the brackets that are drawn as keys.
	const auto Key = [this](const char* Action)
	{
		std::string Name = Prompt(Action, GetHands());
		Name.erase(std::remove_if(Name.begin(), Name.end(), [](char C) { return C == '[' || C == ']'; }), Name.end());
		return Name;
	};
	const APeakStory* Story = FindStory();
	const bool bNoGyro = GyroSource == EPeakGyroSource::None;

	Screens::MenuView View;
	View.Title = Story && Story->IsAtTitle();
	View.Heading = Page == MenuPage::Aim ? "Sensitivity and gyro" : Page == MenuPage::Picture ? "Picture and sound" : "";
	View.Chosen = MenuRow;
	View.Hands = GetHands();
	View.Device = Text(DescribeDevice());
	View.Note = Text(NoteOn(ChosenItem()));
	View.Trial = Page == MenuPage::Aim;
	View.TrialLean = TrialLeanDeg / LeanPose::FullLeanDeg;
	View.TrialX = TrialLook.X / PeakInput::TrialReachDeg;
	View.TrialY = TrialLook.Y / PeakInput::TrialReachDeg;
	for (const MenuItem Item : MenuRows(Page, View.Title))
	{
		Screens::MenuLine Line;
		Line.Heading = MenuHeading(Item);
		Line.Arrows = IsSwitch(Item);
		if (const float* Value = const_cast<APeakPlayerController*>(this)->SliderOf(Item))
		{
			Line.Share = RangeOf(Item).Along(*Value);
		}
		switch (Item)
		{
		case MenuItem::Play:
			Line.Label = View.Title ? "Play" : "Continue";
			if (View.Title && bWantsToPlay && PeakInput::ShadersLeft() > 0)
			{
				Line.Value = Screens::Say("Preparing the picture, %d left", PeakInput::ShadersLeft());
			}
			break;
		case MenuItem::Aim: Line.Label = "Sensitivity and gyro"; break;
		case MenuItem::Picture: Line.Label = "Picture and sound"; break;
		case MenuItem::Controls: Line.Label = "Controls"; break;
		case MenuItem::Tuning: Line.Label = "Debug and tuning"; break;
		case MenuItem::Checkpoint: Line.Label = "Back to the last checkpoint"; break;
		case MenuItem::Title: Line.Label = "Start screen"; break;
		case MenuItem::Credits: Line.Label = "Credits"; break;
		case MenuItem::Quit: Line.Label = "Quit"; break;
		case MenuItem::Mouse: Line.Label = "Mouse"; Line.Value = Times(MouseSensitivity); break;
		case MenuItem::AimScale: Line.Label = "While aiming"; Line.Value = Percent(AimSensitivityScale); break;
		case MenuItem::Stick: Line.Label = "Stick"; Line.Value = Screens::Say("%.0f\xC2\xB0/s", StickYawDegPerSec); break;
		case MenuItem::KeyDepth: Line.Label = "Lean by key"; Line.Value = Percent(KeyLeanDepth); break;
		case MenuItem::GyroOn: Line.Label = "Gyro"; Line.Value = bNoGyro ? "Not connected" : OnOff(bGyroOn); break;
		case MenuItem::GyroYaw: Line.Label = "Turn"; Line.Value = Times(GyroYawSensitivity); break;
		case MenuItem::GyroPitch: Line.Label = "Up and down"; Line.Value = Times(GyroPitchSensitivity); break;
		case MenuItem::GyroLean: Line.Label = "Lean"; Line.Value = Times(GyroLeanSensitivity); break;
		case MenuItem::LeanFollows: Line.Label = "Lean follows"; Line.Value = bGyroLeanRate ? "Ratchet" : "Ground"; break;
		case MenuItem::InvertPitch: Line.Label = "Invert up and down"; Line.Value = OnOff(bInvertGyroPitch); break;
		case MenuItem::InvertLean: Line.Label = "Invert lean"; Line.Value = OnOff(bInvertGyroLean); break;
		case MenuItem::Ratchet: Line.Label = "Pause the gyro (ratchet)"; Line.Value = "Hold " + Key("ratchet"); break;
		case MenuItem::Recentre: Line.Label = "Recentre the gyro"; Line.Value = Key("recentre"); break;
		case MenuItem::Graphics:
			Line.Label = "Graphics";
			Line.Value = QualityName(QualityToUse(GraphicsLevel, Peak::AutomaticQuality()));
			Line.Value += GraphicsLevel < 0 ? " (automatic)" : "";
			break;
		case MenuItem::Brightness: Line.Label = "Brightness"; Line.Value = Percent(Brightness); break;
		case MenuItem::Fov: Line.Label = "Field of view"; Line.Value = Screens::Say("%.0f\xC2\xB0", FieldOfView); break;
		case MenuItem::CameraMotion: Line.Label = "Camera motion"; Line.Value = Percent(CameraMotion); break;
		case MenuItem::Hints: Line.Label = "Hints"; Line.Value = OnOff(bHints); break;
		case MenuItem::Volume: Line.Label = "Volume"; Line.Value = Percent(SoundVolume); break;
		case MenuItem::ResetAim:
		case MenuItem::ResetPicture: Line.Label = "Reset this page"; break;
		default: Line.Label = "Back"; break;
		}
		Line.Off = bNoGyro && Item >= MenuItem::GyroOn && Item <= MenuItem::Recentre;
		if (Asked == Item)
		{
			Line.Value = "Press again";
		}
		View.Lines.push_back(Line);
	}
	return View;
}

void APeakPlayerController::SetMenuOpen(bool bOpen)
{
	const APeakStory* Story = FindStory();
	bMenuOpen = bOpen;
	bPointer = bPageAlone = false;
	Page = MenuPage::Home;
	MenuRow = HomeRow = 0;
	Asked = MenuItem::Count;
	DraggedRow = INDEX_NONE;
	Pointer = FVector2D(0.0, 540.0);
	MenuRepeatSeconds = 0.0;
	TrialLook = FVector2D::ZeroVector;
	SetPause(bOpen && !(Story && Story->IsAtTitle())); // behind the start screen the city burns on
	if (!bOpen && bSettingsChanged)
	{
		SaveConfig();
		bSettingsChanged = false;
	}
}

void APeakPlayerController::OpenPage(MenuPage Next)
{
	if (Page == MenuPage::Home)
	{
		HomeRow = MenuRow;
	}
	if (Next == MenuPage::Credits)
	{
		ReadCreditsOnce();
	}
	Page = Next;
	MenuRow = 0;
	FirstCredit = 0;
	Asked = MenuItem::Count;
	DraggedRow = INDEX_NONE;
	TrialLook = FVector2D::ZeroVector;
}

void APeakPlayerController::LeavePage()
{
	const APeakStory* Story = FindStory();
	if (Page != MenuPage::Home && !bPageAlone)
	{
		const int32 Row = HomeRow;
		OpenPage(MenuPage::Home);
		MenuRow = Row;
	}
	else if (!(Story && Story->IsAtTitle()))
	{
		SetMenuOpen(false);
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

	const APeakStory* Story = FindStory();
	if (!bMenuOpen && TunerTookKeys())
	{
		return;
	}
	const bool bPress = Pressed({EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom}, PadCross);
	if (!bMenuOpen)
	{
		if (Story && Story->Act() == EPeakAct::End)
		{
			const bool bLeave = Pressed({EKeys::Escape, EKeys::Gamepad_Special_Left, EKeys::Gamepad_FaceButton_Right}, PadShare | PadCircle);
			if (Story->ActSeconds() > PeakInput::EndReadSeconds && (bPress || bLeave))
			{
				StartOver(bPress);
			}
			return;
		}
		// While the party is on, Share skips it instead.
		const bool bShareTaken = Story && Story->CanSkip();
		if (Pressed({EKeys::Escape}, 0u) || (!bShareTaken && Pressed({EKeys::Gamepad_Special_Left}, PadShare)))
		{
			SetMenuOpen(true);
		}
		else if (Pressed({EKeys::F1}, 0u))
		{
			SetMenuOpen(true);
			OpenPage(MenuPage::Controls);
			bPageAlone = true;
		}
		return;
	}
	if (Pressed({EKeys::Escape, EKeys::RightMouseButton, EKeys::Gamepad_Special_Left, EKeys::Gamepad_FaceButton_Right}, PadShare | PadCircle))
	{
		LeavePage();
		return;
	}
	if (Page == MenuPage::Controls)
	{
		if (bPress || Pressed({EKeys::LeftMouseButton, EKeys::F1}, 0u))
		{
			LeavePage();
		}
		return;
	}

	const auto Across = [](bool bMore, bool bLess) { return (bMore ? 1 : 0) - (bLess ? 1 : 0); };
	const int32 Down = Across(Pressed({EKeys::Down, EKeys::S, EKeys::MouseScrollDown, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down}, PadDown),
		Pressed({EKeys::Up, EKeys::W, EKeys::MouseScrollUp, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up}, PadUp));
	const int32 Side = Across(Pressed({EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right}, PadRight),
		Pressed({EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left}, PadLeft));
	const auto HeldDown = [&]
	{
		return Across(Held({EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down}, PadDown),
			Held({EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up}, PadUp));
	};
	if (Down != 0 || Side != 0)
	{
		MenuRepeatSeconds = PeakInput::MenuRepeatDelay;
	}
	MenuRepeatSeconds -= DeltaSeconds;
	const bool bRepeat = MenuRepeatSeconds <= 0.0;
	if (bRepeat)
	{
		MenuRepeatSeconds = PeakInput::MenuRepeatInterval;
	}
	if (Page == MenuPage::Credits)
	{
		constexpr int32 Leap = 12;
		const int32 Leaps = Across(Pressed({EKeys::PageDown}, 0u), Pressed({EKeys::PageUp}, 0u));
		FirstCredit = FMath::Clamp(FirstCredit + Down + (Side + Leaps) * Leap + (bRepeat ? HeldDown() : 0), 0, FMath::Max(CreditRows - 1, 0));
		return;
	}
	if (UpdateMenuMouse())
	{
		return;
	}
	const int32 Rows = static_cast<int32>(MenuRows(Page, Story && Story->IsAtTitle()).size());
	if (Down != 0)
	{
		MenuRow = (MenuRow + Down + Rows) % Rows;
	}
	if (Down != 0 || Side != 0)
	{
		bPointer = false;
		Asked = MenuItem::Count;
	}
	if (bPress)
	{
		PressMenuItem();
		return;
	}
	if (Side != 0)
	{
		ChangeSetting(Side);
	}
	else if (bRepeat && HeldDown() != 0)
	{
		MenuRow = FMath::Clamp(MenuRow + HeldDown(), 0, Rows - 1); // held keys do not run past the first or last line
	}
	else if (bRepeat && SliderOf(ChosenItem())) // a switch must not flicker
	{
		const int32 HeldSide = Across(Held({EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right}, PadRight),
			Held({EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left}, PadLeft));
		if (HeldSide != 0)
		{
			ChangeSetting(HeldSide);
		}
	}
}

bool APeakPlayerController::UpdateMenuMouse()
{
	const APeakHud* Screen = Cast<APeakHud>(GetHUD());
	if (!Screen)
	{
		return false;
	}
	float MouseX = 0.0f;
	float MouseY = 0.0f;
	GetInputMouseDelta(MouseX, MouseY);
	int32 Wide = 1920;
	int32 High = 1080;
	GetViewportSize(Wide, High);
	const double HalfWidth = 540.0 * Wide / FMath::Max(High, 1);
	const bool bMoved = MouseX != 0.0f || MouseY != 0.0f;
	if (bMoved)
	{
		// One pixel per count, whatever the sensitivity in the game is.
		Pointer.X = FMath::Clamp(Pointer.X + MouseX / MouseDegPerCount, -HalfWidth, HalfWidth);
		Pointer.Y = FMath::Clamp(Pointer.Y - MouseY / MouseDegPerCount, 0.0, 1080.0);
		bPointer = true;
	}
	// What was drawn last is what the player points at.
	const std::vector<Spot>& Spots = Screen->GetSpots();
	const double X = Pointer.X + HalfWidth;
	const auto Under = std::find_if(Spots.begin(), Spots.end(), [&](const Spot& Place) { return Place.Has(X, Pointer.Y); });
	const bool bUnder = Under != Spots.end();
	if (bMoved && DraggedRow == INDEX_NONE && bUnder && Under->Row != MenuRow)
	{
		MenuRow = Under->Row;
		Asked = MenuItem::Count;
	}
	const bool bClick = WasInputKeyJustPressed(EKeys::LeftMouseButton);
	if (bClick && !bPointer)
	{
		PressMenuItem(); // chosen with the wheel
		return true;
	}
	if (bClick && bUnder)
	{
		MenuRow = Under->Row;
		if (!SliderOf(ChosenItem()))
		{
			PressMenuItem();
			return true;
		}
		constexpr double Beside = 24.0; // still counts, or the ends could not be reached
		DraggedRow = X > Under->SlideX - Beside && X < Under->SlideX + Under->SlideW + Beside ? Under->Row : INDEX_NONE;
	}
	if (DraggedRow == INDEX_NONE)
	{
		return false;
	}
	const auto Dragged = std::find_if(Spots.begin(), Spots.end(), [this](const Spot& Place) { return Place.Row == DraggedRow; });
	float* Value = SliderOf(ChosenItem());
	if (Value && Dragged != Spots.end())
	{
		const float Wanted = static_cast<float>(RangeOf(ChosenItem()).At(Dragged->Along(X)));
		if (Wanted != *Value)
		{
			*Value = Wanted;
			ApplySettings();
		}
	}
	if (!Value || !IsInputKeyDown(EKeys::LeftMouseButton))
	{
		DraggedRow = INDEX_NONE;
	}
	return true;
}

void APeakPlayerController::ChangeSetting(int32 Direction)
{
	const MenuItem Item = ChosenItem();
	if (float* Value = SliderOf(Item))
	{
		*Value = static_cast<float>(RangeOf(Item).Next(*Value, Direction));
	}
	else if (!IsSwitch(Item))
	{
		return;
	}
	switch (Item)
	{
	case MenuItem::Graphics:
	{
		// Automatic comes before the first level and after the last.
		const int32 Place = (GraphicsLevel + 1 + Direction + QualityLevels + 1) % (QualityLevels + 1);
		GraphicsLevel = Place - 1;
		break;
	}
	case MenuItem::GyroOn:
		bGyroOn = !bGyroOn;
		GyroLeanDeg = 0.0;
		Gyro.Recenter();
		break;
	case MenuItem::LeanFollows:
		bGyroLeanRate = !bGyroLeanRate;
		Gyro.Recenter();
		break;
	case MenuItem::InvertPitch: bInvertGyroPitch = !bInvertGyroPitch; break;
	case MenuItem::InvertLean:
		bInvertGyroLean = !bInvertGyroLean;
		Gyro.Recenter();
		break;
	case MenuItem::Hints: bHints = !bHints; break;
	default: break;
	}
	ApplySettings();
}

void APeakPlayerController::ApplySettings()
{
	bSettingsChanged = true;
	if (ChosenItem() == MenuItem::Stick)
	{
		StickPitchDegPerSec = StickYawDegPerSec * (PeakDefaults::StickPitchDegPerSec / PeakDefaults::StickYawDegPerSec);
	}
	ApplyGyroSettings();
	ApplyDisplaySettings();
}

void APeakPlayerController::PressMenuItem()
{
	const MenuItem Item = ChosenItem();
	APeakGameMode* Mode = APeakGameMode::Get(this);
	APeakStory* Story = FindStory();
	const bool bTitle = Story && Story->IsAtTitle();
	// These lose something, so they are asked twice.
	const bool bRisky = Item == MenuItem::ResetAim || Item == MenuItem::ResetPicture || Item == MenuItem::Title || Item == MenuItem::Checkpoint || (Item == MenuItem::Quit && !bTitle);
	if (bRisky && Asked != Item)
	{
		Asked = Item;
		return;
	}
	Asked = MenuItem::Count;
	switch (Item)
	{
	case MenuItem::Play:
		if (!bTitle)
		{
			SetMenuOpen(false);
		}
		else if (bWantsToPlay)
		{
			StartPlaying(); // whoever presses it twice does not want to wait
		}
		else
		{
			bWantsToPlay = true;
			WaitedToPlay = 0.0;
		}
		break;
	case MenuItem::Aim: OpenPage(MenuPage::Aim); break;
	case MenuItem::Picture: OpenPage(MenuPage::Picture); break;
	case MenuItem::Controls: OpenPage(MenuPage::Controls); break;
	case MenuItem::Tuning:
		SetMenuOpen(false);
		if (Tuner)
		{
			Tuner->Open();
		}
		break;
	case MenuItem::Credits: OpenPage(MenuPage::Credits); break;
	case MenuItem::Checkpoint:
		SetMenuOpen(false);
		if (Mode)
		{
			if (Story)
			{
				Story->GaveUp();
			}
			Mode->RestartPlayer(this);
		}
		break;
	case MenuItem::Title: StartOver(false); break;
	case MenuItem::Quit:
		SetMenuOpen(false);
		ConsoleCommand(TEXT("quit"));
		break;
	case MenuItem::Recentre:
		Gyro.Recenter();
		TrialLook = FVector2D::ZeroVector;
		break;
	case MenuItem::ResetAim: ResetAiming(); break;
	case MenuItem::ResetPicture: ResetPicture(); break;
	case MenuItem::Back: LeavePage(); break;
	default:
		if (IsSwitch(Item))
		{
			ChangeSetting(1);
		}
		break;
	}
}

void APeakPlayerController::ReadCreditsOnce()
{
	if (Credits.empty())
	{
		TArray<uint8> Bytes;
		FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectDir() / TEXT("Assets/CREDITS.md")));
		Credits = ReadCredits(std::string(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num())));
	}
}

void APeakPlayerController::ResetAiming()
{
	MouseSensitivity = PeakDefaults::MouseSensitivity;
	AimSensitivityScale = PeakDefaults::AimSensitivityScale;
	StickYawDegPerSec = PeakDefaults::StickYawDegPerSec;
	StickPitchDegPerSec = PeakDefaults::StickPitchDegPerSec;
	KeyLeanDepth = PeakDefaults::KeyLeanDepth;
	GyroYawSensitivity = PeakDefaults::GyroYawSensitivity;
	GyroPitchSensitivity = PeakDefaults::GyroPitchSensitivity;
	GyroLeanSensitivity = PeakDefaults::GyroLeanSensitivity;
	bGyroOn = true;
	bGyroLeanRate = false;
	bInvertGyroPitch = false;
	bInvertGyroLean = false;
	GyroLeanDeg = 0.0;
	Gyro.Recenter();
	ApplySettings();
}

void APeakPlayerController::ResetPicture()
{
	GraphicsLevel = PeakDefaults::GraphicsLevel;
	Brightness = PeakDefaults::Brightness;
	FieldOfView = PeakDefaults::FieldOfView;
	CameraMotion = PeakDefaults::CameraMotion;
	SoundVolume = PeakDefaults::SoundVolume;
	bHints = true;
	ApplySettings();
}

// ---------------------------------------------------------------- start screen, trying and learning

void APeakPlayerController::UpdateTitle(double DeltaSeconds)
{
	const APeakStory* Story = FindStory();
	if (!Story || !Story->IsAtTitle())
	{
		return;
	}
	if (!bMenuOpen)
	{
		SetMenuOpen(true);
	}
	if (!TitleCamera)
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		TitleCamera = GetWorld()->SpawnActor<ACameraActor>(PeakInput::TitleFrom, PeakInput::TitleTowards, Params);
		if (!TitleCamera)
		{
			return;
		}
		TitleCamera->GetCameraComponent()->bConstrainAspectRatio = false;
		TitleCamera->GetCameraComponent()->SetFieldOfView(PeakInput::TitleFov);
	}
	if (GetViewTarget() != TitleCamera)
	{
		SetViewTarget(TitleCamera); // a new pawn takes the view for itself
	}
	// It hangs in the air like a helicopter that does not quite keep still, and leans as the player's hands do.
	TitleClock += DeltaSeconds;
	const double Lean = TrialLeanDeg / LeanPose::FullLeanDeg;
	const FVector Right = FRotationMatrix(PeakInput::TitleTowards).GetScaledAxis(EAxis::Y);
	const FVector Drift(130.0 * FMath::Sin(TitleClock * 0.11), 0.0, 60.0 * FMath::Sin(TitleClock * 0.17));
	const FRotator Turn = PeakInput::TitleTowards + FRotator(0.25 * FMath::Sin(TitleClock * 0.23), 0.8 * FMath::Sin(TitleClock * 0.07), TrialLeanDeg * 0.5);
	TitleCamera->SetActorLocationAndRotation(PeakInput::TitleFrom + Drift + Right * (Lean * 420.0), Turn);
	if (bWantsToPlay)
	{
		WaitedToPlay += DeltaSeconds;
		if ((PeakInput::ShadersLeft() == 0 && WaitedToPlay > PeakInput::LightsGather) || WaitedToPlay > PeakInput::LongestWaitToPlay)
		{
			StartPlaying();
		}
	}
}

void APeakPlayerController::StartPlaying()
{
	bWantsToPlay = false;
	SetMenuOpen(false);
	if (APeakStory* Story = FindStory())
	{
		Story->Start();
	}
	if (GetPawn())
	{
		SetViewTarget(GetPawn());
	}
	if (TitleCamera)
	{
		TitleCamera->Destroy();
		TitleCamera = nullptr;
	}
	Gyro.Recenter(); // the hands have just settled
}

void APeakPlayerController::StartOver(bool bAtOnce)
{
	SetMenuOpen(false); // saves, and ends the pause
	APeakStory::SkipTitleOnce(bAtOnce);
	RestartLevel();
}

bool APeakPlayerController::IsTrying() const
{
	const APeakStory* Story = FindStory();
	return bMenuOpen && (Page == MenuPage::Aim || (Story && Story->IsAtTitle()));
}

void APeakPlayerController::UpdateTrial(const FPeakFrameInput& Input, double DeltaSeconds)
{
	TrialLeanDeg = UpdateLean(Input, DeltaSeconds);
	TrialLook.X = FMath::Clamp(TrialLook.X + Input.Look.X, -PeakInput::TrialReachDeg, PeakInput::TrialReachDeg);
	TrialLook.Y = FMath::Clamp(TrialLook.Y + Input.Look.Y, -PeakInput::TrialReachDeg, PeakInput::TrialReachDeg);
}

void APeakPlayerController::UpdateLesson(const APeakCharacter& Body, double DeltaSeconds)
{
	const APeakStory* Story = FindStory();
	const WoundAdvice Advice = AdviceFor(Body.Body());
	CoachView View;
	View.Busy = Story && !Story->Hint().IsEmpty();
	View.Gyro = GetHands().Gyro;
	View.RatchetHeld = bRatchetHeld;
	View.Recentred = bRecentred;
	View.TurnedDeg = GyroTurnedDeg;
	View.Armed = Body.IsArmed();
	View.Reloading = Body.Weapon().Reloading();
	View.Rounds = Body.Weapon().Ammo();
	View.Magazine = Body.Weapon().Spec().MagazineSize;
	View.Bleeding = Advice == WoundAdvice::Bleeding ? Body.Body().ExternalBleedingMlPerSec() : 0.0;
	View.LegOpen = Advice == WoundAdvice::Leg;
	View.Treating = Body.Body().Treating();
	View.FarHand = !HandTuning::PeekHand && Body.IsArmed() && Body.AimAlpha() > 0.5 && Body.Peeking().Seen().Side * Body.GunHands().Side() < 0.0;
	View.HandsSwapped = bSwappedHands;
	View.AtCorner = Body.IsArmed() && (Body.HiddenAtEdge() || Body.Peeking().Blind() > 0.5);
	View.WentRound = Body.RoundCorner().Steers();
	for (int32 Index = 0; Index < static_cast<int32>(WeaponId::Count); ++Index)
	{
		View.Guns += Body.HasWeapon(static_cast<WeaponId>(Index)) ? 1 : 0;
	}
	View.Swapped = LastGun != WeaponId::Count && LastGun != Body.Weapon().Current() && View.Guns > 1;
	LastGun = Body.Weapon().Current();
	Teaching = Teacher.Update(View, DeltaSeconds);
}

bool APeakPlayerController::UpdateReturn(const APeakCharacter& Body, const FPeakFrameInput& Input)
{
	APeakGameMode* Mode = APeakGameMode::Get(this);
	const bool bGone = !Body.Body().Alive() || Body.Body().Dying();
	const bool bPress = !TunerTookKeys() && (WasInputKeyJustPressed(EKeys::LeftMouseButton) || Input.bJump || WasInputKeyJustPressed(EKeys::Enter));
	if (!Mode || !bGone || !bPress || Witness.DownFor() < PeakInput::ReturnAfter)
	{
		return false;
	}
	Mode->RestartPlayer(this);
	return true;
}

void APeakPlayerController::Look(APeakCharacter& Body, const FVector2D& Degrees, float DeltaTime)
{
	const double Scale = Lerp(1.0, AimSensitivityScale, Body.AimAlpha());
	if (Body.RoundCorner().Steers())
	{
		Body.TurnHand(Degrees);
		return;
	}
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
	const double Full = LeanPose::FullLeanDeg;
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
		const double Depth = Full * Clamp(KeyLeanDepth, PeakInput::MinKeyLean, 1.0);
		ManualLeanDeg = KeyLeaning.Step(ManualLeanDeg, Clamp(Input.LeanKeys * Depth, Lowest, Highest), KeyLeanSpeed, DeltaSeconds);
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
	AutoSprintInput Legs;
	Legs.Forward = Move.X;
	Legs.Right = Move.Y;
	Legs.Busy = Input.bAim || Input.bFireDown || Input.bFirePressed || Input.bRound || Input.bPull || Body.Weapon().Reloading() || Body.Body().Treating();
	Legs.Low = Input.bCrouch || bCrouchToggled;
	Legs.LeanDeg = Body.Intent.LeanTargetDeg;
	const bool bRunsAlone = AutoRun.Update(Legs, DeltaSeconds);
	Body.Intent.bSprint = !bDazed && (Input.bSprint || bSprintLatched || bRunsAlone);
	Body.Intent.bCrouch = Input.bCrouch || bCrouchToggled;
	Body.Intent.bAim = Input.bAim;
	Body.Intent.bRound = Input.bRound;
	Body.Intent.bPull = Input.bPull;
	Body.Intent.bTrigger = UpdateTrigger(Input);

	int32 WeaponStep = Input.WeaponStep;
	if (Input.LeanKeys == 0.0)
	{
		WeaponStep += Input.WheelStep;
	}
	else if (Input.WheelStep != 0)
	{
		// Up leans farther out.
		KeyLeanDepth = static_cast<float>(Clamp(KeyLeanDepth - PeakInput::WheelLean * Input.WheelStep, PeakInput::MinKeyLean, 1.0));
		bSettingsChanged = true;
	}

	if (Input.WeaponSlot != INDEX_NONE)
	{
		Body.Equip(static_cast<WeaponId>(Input.WeaponSlot));
	}
	else if (WeaponStep != 0)
	{
		Body.EquipNext(WeaponStep);
	}
	const APeakGameMode* const Game = APeakGameMode::Get(this);
	const bool bPlays = Game && Game->Playground();
	if (bPlays && WasInputKeyJustPressed(EKeys::N))
	{
		APeakPlayground::NextSpeed();
	}
	if (Input.bReload)
	{
		Body.Reload();
	}
	if (Input.bSwapHands)
	{
		Body.SwapHands();
		bSwappedHands = true;
	}
	if (Input.bTreat && bPlays)
	{
		APeakPlayground::NextMovement(); // nobody bleeds there, so the button is free
	}
	else if (Input.bTreat)
	{
		Body.ToggleTreatment();
	}
	if (bJump && Body.Body().GetFunction().CanStand)
	{
		Body.Leap();
	}
}

void APeakPlayerController::StandDown()
{
	KeyLeaning = KeyLean();
	ManualLeanDeg = 0.0;
	bCrouchToggled = false;
	bSprintLatched = false;
	AutoRun = {};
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
	Gyro.Settings.LeanDeadzoneDeg = PeakInput::LeanDeadzone;
	Gyro.Settings.TighteningDegPerSec = PeakInput::Tightening;
	Gyro.Settings.SmoothingDegPerSec = PeakInput::SmoothBelow;
	Gyro.Settings.SmoothingSeconds = PeakInput::SmoothFor;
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
