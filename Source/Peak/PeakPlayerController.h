#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/GyroAim.h"
#include "Core/MenuRules.h"
#include "Core/PadReports.h"
#include "Core/Peek.h"
#include "Core/Prompts.h"
#include "GameFramework/PlayerController.h"
#include "PeakDsuClient.h"
#include "PeakPadReader.h"
#include "PeakPlayerController.generated.h"

class APeakCharacter;
class APeakQuality;

/** The settings a fresh game starts with, and what the settings menu goes back to. */
namespace PeakDefaults
{
constexpr float MouseSensitivity = 1.0f;
constexpr float AimSensitivityScale = 0.55f;
constexpr float StickYawDegPerSec = 240.0f;
constexpr float StickPitchDegPerSec = 160.0f;
constexpr float GyroYawSensitivity = 3.0f;
constexpr float GyroPitchSensitivity = 2.5f;
constexpr float GyroLeanSensitivity = 1.25f;
constexpr int32 GraphicsLevel = -1; // chosen from the graphics card at every start
constexpr float Brightness = 1.0f;
constexpr float FieldOfView = 90.0f;
constexpr float CameraMotion = 1.0f;
constexpr float SoundVolume = 1.0f;
}

/** One line of the settings menu. Lines without a value are pressed instead of changed. */
struct FPeakMenuRow
{
	FString Label;
	FString Value;
	float Share = -1.0f; // how far a slider is along its way, 0 to 1. Negative: it is not one
	FString Heading;     // stands above this line
	FString Hint;        // what it does, shown while the line is chosen
};

/** A work by somebody else that the game shows. */
struct FPeakCredit
{
	FString Title;
	FString Terms; // who made it, under which licence, and what we changed
	FString Link;
};

/** Widens or narrows the character's view by the setting. Aiming keeps the magnification it has over the hip. */
UCLASS()
class PEAK_API APeakCamera : public APlayerCameraManager
{
	GENERATED_BODY()

public:
	/** Degrees across, from the hip. */
	float FieldOfView = PeakDefaults::FieldOfView;

protected:
	virtual void UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime) override;
};

/** Where the motion comes from. Only one source drives at a time, or motion would count twice. */
enum class EPeakGyroSource : uint8 { None, SonyPad, Phone };

/** Everything the devices asked for during one frame, before it is turned into look, lean and intent. */
struct FPeakFrameInput
{
	FVector2D Move = FVector2D::ZeroVector; // x forward, y right
	FVector2D Look = FVector2D::ZeroVector; // degrees this frame, x right, y up, before the aiming scale
	double LeanMouseDeg = 0.0;
	double LeanKeys = 0.0;  // -1 left, 1 right
	double LeanStick = 0.0; // -1..1, only with bLeanStick
	bool bLeanMouse = false;
	bool bLeanStick = false;
	bool bFireDown = false;
	bool bFirePressed = false;
	bool bAim = false;
	bool bSprint = false;
	bool bSprintLatch = false;
	bool bCrouch = false;
	bool bCrouchToggle = false;
	bool bJump = false;
	bool bReload = false;
	bool bTreat = false;
	int32 WeaponStep = 0;
	int32 WeaponSlot = INDEX_NONE;
};

/** Polls mouse, keyboard and pads, and applies them in the same tick. */
UCLASS(Config=GameUserSettings)
class PEAK_API APeakPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	APeakPlayerController();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

	bool IsPadConnected() const { return bPadConnected; }
	bool HasSonyLayout() const { return bPadConnected || bPhonePad; }
	/** What the player used last. The names of keys on the screen are for this one. */
	PeakCore::InputDevice GetLastDevice() const { return Device.Now(); }
	FString KeyName(PeakCore::Prompt What) const;
	/** How to lean with the device used last. */
	FString LeanKeys() const;
	/** The one line about leaning in the first minute. */
	bool IsLeanTipVisible() const { return bLeanTip; }
	FString GetPadName() const { return PadReader ? PadReader->GetDeviceName() : FString(); }
	EPeakGyroSource GetGyroSource() const { return GyroSource; }
	/** The phone sends the buttons and sticks too, so no other controller is needed. */
	bool IsPhonePad() const { return bPhonePad; }
	bool IsPhoneServerFound() const { return PhoneClient && PhoneClient->IsServerFound(); }
	bool IsGyroOn() const { return bGyroOn; }
	double GetGyroSensitivity() const { return Gyro.Settings.YawSensitivity; }
	PeakCore::LeanMode GetLeanMode() const { return Gyro.Settings.Mode; }
	bool IsHelpVisible() const { return bHelpVisible; }
	bool IsMenuOpen() const { return bMenuOpen; }
	int32 GetMenuRow() const { return MenuRow; }
	/** The mouse pointer in the menu: pixels at 1080, from the middle and from the top. Only while the mouse is used. */
	bool IsPointerVisible() const { return bPointer; }
	FVector2D GetPointer() const { return Pointer; }
	static PeakCore::MenuShape ShapeOf(const TArray<FPeakMenuRow>& Rows);
	/** The table of controls, opened from the settings. */
	bool AreControlsOpen() const { return bControlsOpen; }
	/** The credits stand in front of the settings while they are open. The first line shown can be moved. */
	bool AreCreditsOpen() const { return bCreditsOpen; }
	int32 GetFirstCredit() const { return FirstCredit; }
	const TArray<FPeakCredit>& GetCredits() const { return Credits; }
	TArray<FPeakMenuRow> DescribeMenu() const;

	/** Multiplies the engine's mouse axis, which is 0.07 per count: 1 turns 0.07 degrees per count. */
	UPROPERTY(Config) float MouseSensitivity = PeakDefaults::MouseSensitivity;
	/** Look speed when fully aimed, for every device. Lean is never scaled. */
	UPROPERTY(Config) float AimSensitivityScale = PeakDefaults::AimSensitivityScale;
	UPROPERTY(Config) float StickYawDegPerSec = PeakDefaults::StickYawDegPerSec;
	UPROPERTY(Config) float StickPitchDegPerSec = PeakDefaults::StickPitchDegPerSec;
	UPROPERTY(Config) float StickDeadzone = 0.12f;
	UPROPERTY(Config) float StickCurve = 1.8f;
	/** The fastest a lean by key gets. It takes a moment to reach and to stop. */
	UPROPERTY(Config) float KeyLeanSpeed = 230.0f;
	UPROPERTY(Config) float GyroYawSensitivity = PeakDefaults::GyroYawSensitivity;
	UPROPERTY(Config) float GyroPitchSensitivity = PeakDefaults::GyroPitchSensitivity;
	UPROPERTY(Config) float GyroLeanSensitivity = PeakDefaults::GyroLeanSensitivity;
	UPROPERTY(Config) bool bGyroOn = true;
	UPROPERTY(Config) bool bGyroLeanRate = false;
	UPROPERTY(Config) bool bInvertGyroPitch = false;
	UPROPERTY(Config) bool bInvertGyroLean = false;
	/** A PeakCore::QualityLevel, or -1 while nobody has chosen one. */
	UPROPERTY(Config) int32 GraphicsLevel = PeakDefaults::GraphicsLevel;
	UPROPERTY(Config) float Brightness = PeakDefaults::Brightness;
	UPROPERTY(Config) float FieldOfView = PeakDefaults::FieldOfView;
	/** How much the head moves with the steps, 0 to 1. */
	UPROPERTY(Config) float CameraMotion = PeakDefaults::CameraMotion;
	UPROPERTY(Config) float SoundVolume = PeakDefaults::SoundVolume;
	/** Listen for a phone or another DSU motion server, such as the GyroPhone companion. */
	UPROPERTY(Config) bool bPhoneGyro = true;
	/** The DSU server's numeric IP address. */
	UPROPERTY(Config) FString PhoneGyroHost = TEXT("127.0.0.1");
	UPROPERTY(Config) int32 PhoneGyroPort = 26760;

private:
	void UpdateGyroSource();
	void ReadMouseAndKeyboard(FPeakFrameInput& Input) const;
	void CollectPadSamples();
	/** A pad with the Sony layout, real or on the phone. */
	void ReadSonyPad(FPeakFrameInput& Input, double DeltaSeconds);
	void ReadOtherPad(FPeakFrameInput& Input, double DeltaSeconds) const;
	void ReadGyroKeys();
	void ReadPhone(FPeakFrameInput& Input);
	void PressGyroButtons(uint32 Edges);
	void StepGyroSensitivity(uint32 Edges);
	void FeedGyro(FPeakFrameInput& Input, const PeakCore::MotionSample& Motion, bool bClutch);
	/** With the shoulder held the right stick leans, for pads without a gyro or with the gyro off. */
	void LeanWithStick(FPeakFrameInput& Input, FVector2D& RightStick) const;
	void AddSticks(FPeakFrameInput& Input, const FVector2D& LeftStick, const FVector2D& RightStick, double DeltaSeconds) const;
	void UpdateHelp(double DeltaSeconds);
	void SetMenuOpen(bool bOpen);
	/** Opens, closes and works the settings menu. */
	void UpdateMenu(double DeltaSeconds);
	/** Pointing, clicking and dragging. Returns true when it did something. */
	bool UpdateMenuMouse();
	/** The number behind a sliding line, or null, and how far it slides. */
	float* SliderOf(int32 Row);
	static PeakCore::SliderRange RangeOf(int32 Row);
	void ChangeSetting(int32 Direction);
	void ApplySettings();
	void PressMenuRow();
	void OpenCredits();
	void ResetSettings();
	void Look(APeakCharacter& Body, const FVector2D& Degrees, float DeltaTime);
	double UpdateLean(const FPeakFrameInput& Input, double DeltaSeconds);
	bool UpdateTrigger(const FPeakFrameInput& Input);
	void Act(APeakCharacter& Body, const FPeakFrameInput& Input, double DeltaSeconds);
	void StandDown();
	void ApplyGyroSettings();
	/** Picture, sound and camera. */
	void ApplyDisplaySettings();

	UPROPERTY() TObjectPtr<APeakQuality> Graphics;

	TUniquePtr<FPeakPadReader> PadReader;
	TArray<FPadSample> PadSamples;
	TUniquePtr<FPeakDsuClient> PhoneClient;
	TArray<PeakCore::MotionSample> PhoneSamples;
	TArray<PeakCore::PadState> PhonePads;
	EPeakGyroSource GyroSource = EPeakGyroSource::None;
	PeakCore::PadState Pad;            // the newest report, kept while no new one arrives
	PeakCore::GyroAim Gyro;
	uint32 PadPressed = 0;             // buttons that went down this frame
	double GyroLeanDeg = 0.0;
	PeakCore::KeyLean KeyLeaning;
	double ManualLeanDeg = 0.0;        // mouse, keys or stick, on top of the gyro
	double HelpSecondsLeft = 6.0; // gone before the first corner, where it would hide the guard
	int32 MenuRow = 0;
	TArray<FPeakCredit> Credits; // read when they are first opened
	int32 FirstCredit = 0;
	bool bCreditsOpen = false;
	double MenuRepeatSeconds = 0.0;    // until a held direction does its work again
	uint32 MenuPadHeld = 0;            // the d-pad and the left stick in the last frame
	PeakCore::LastDevice Device;
	PeakCore::LeanTip Tip;
	FVector2D Pointer = FVector2D(0.0, 540.0);
	int32 DraggedRow = INDEX_NONE;
	bool bPointer = false;
	bool bControlsOpen = false;
	bool bResetAsked = false;          // pressed once: the next press resets
	bool bSettingsChanged = false;     // since they were last saved
	bool bMouseSpent = false;          // the button that closed the menu is still down
	bool bLeanTip = false;
	bool bMenuOpen = false;
	bool bPadConnected = false;
	bool bPhonePad = false;
	bool bHelpVisible = true;
	bool bCrouchToggled = false;
	bool bSprintLatched = false;
	bool bTriggerSent = false;
	bool bTriggerPending = false;
};
