#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/Coach.h"
#include "Core/Credits.h"
#include "Core/GyroAim.h"
#include "Core/MenuRules.h"
#include "Core/Motion.h"
#include "Core/PadReports.h"
#include "Core/Peek.h"
#include "Core/PhoneFlow.h"
#include "Core/Prompts.h"
#include "GameFramework/PlayerController.h"
#include "PeakDsuClient.h"
#include "PeakPadReader.h"
#include "PeakWitness.h"

#include <memory>

#include "PeakPlayerController.generated.h"

class APeakCharacter;
class ACameraActor;
class APeakQuality;
class APeakStory;
class FPeakTuner;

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
constexpr float KeyLeanDepth = 1.0f;
constexpr float KeyLeanSpeed = 230.0f;
constexpr float StickDeadzone = 0.12f;
constexpr float StickCurve = 1.8f;
}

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
	bool bPull = false; // the same button, held
	bool bSwapHands = false;
	bool bRound = false;
	bool bTreat = false;
	int32 WheelStep = 0;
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
	/** What the player has in the hands. The names of keys on the screen are for this. */
	PeakCore::HandsOn GetHands() const;
	/** What to press now, unless hints are off. */
	PeakCore::Lesson GetLesson() const { return bHints ? Teaching : PeakCore::Lesson::None; }
	bool ShowsHints() const { return bHints; }
	/** The tuning window. Null before the game began. */
	FPeakTuner* GetTuner() const { return Tuner.get(); }
	const FPeakWitness& GetWitness() const { return Witness; }
	/** The controller and where motion comes from, in a few words. */
	FString DescribeDevice() const;
	FString GetPadName() const { return PadReader ? PadReader->GetDeviceName() : FString(); }
	EPeakGyroSource GetGyroSource() const { return GyroSource; }
	/** The phone sends the buttons and sticks too, so no other controller is needed. */
	bool IsPhonePad() const { return bPhonePad; }
	bool IsPhoneServerFound() const { return PhoneClient && PhoneClient->IsServerFound(); }
	bool IsGyroOn() const { return bGyroOn; }
	bool IsMenuOpen() const { return bMenuOpen; }
	PeakCore::MenuPage GetMenuPage() const { return Page; }
	PeakCore::Screens::MenuView DescribeMenu() const;
	/** The mouse pointer in the menu: pixels at 1080, from the middle and from the top. Only while the mouse is used. */
	bool IsPointerVisible() const { return bPointer; }
	FVector2D GetPointer() const { return Pointer; }
	int32 GetMenuRow() const { return MenuRow; }
	/** How far the hands lean on the start screen, -1 to 1. */
	double GetTrialLean() const { return TrialLeanDeg / PeakCore::LeanPose::FullLeanDeg; }
	/** Play is pressed, and the threads of the start screen come together. */
	bool IsWaitingToPlay() const { return bWantsToPlay; }
	int32 GetFirstCredit() const { return FirstCredit; }
	/** Whoever draws them knows how many lines they take. */
	void SetCreditRows(int32 Count) { CreditRows = Count; }
	const std::vector<PeakCore::CreditLine>& GetCredits() const { return Credits; }

	/** Multiplies the engine's mouse axis, which is 0.07 per count: 1 turns 0.07 degrees per count. */
	UPROPERTY(Config) float MouseSensitivity = PeakDefaults::MouseSensitivity;
	/** Look speed when fully aimed, for every device. Lean is never scaled. */
	UPROPERTY(Config) float AimSensitivityScale = PeakDefaults::AimSensitivityScale;
	UPROPERTY(Config) float StickYawDegPerSec = PeakDefaults::StickYawDegPerSec;
	UPROPERTY(Config) float StickPitchDegPerSec = PeakDefaults::StickPitchDegPerSec;
	UPROPERTY(Config) float StickDeadzone = PeakDefaults::StickDeadzone;
	UPROPERTY(Config) float StickCurve = PeakDefaults::StickCurve;
	/** The fastest a lean by key gets. It takes a moment to reach and to stop. */
	UPROPERTY(Config) float KeyLeanSpeed = PeakDefaults::KeyLeanSpeed;
	/** How far a lean by key goes, as a share of the full lean. The wheel changes it while a key is held. */
	UPROPERTY(Config) float KeyLeanDepth = PeakDefaults::KeyLeanDepth;
	/** What to press, at the moment it is needed. */
	UPROPERTY(Config) bool bHints = true;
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
	friend class FPeakTuner; // it changes the settings while the game runs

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
	void FeedGyro(FPeakFrameInput& Input, const PeakCore::MotionSample& Motion, bool bClutchDown, bool bTurns = true);
	/** With the shoulder held the right stick leans, for pads without a gyro or with the gyro off. */
	void LeanWithStick(FPeakFrameInput& Input, FVector2D& RightStick) const;
	void AddSticks(FPeakFrameInput& Input, const FVector2D& LeftStick, const FVector2D& RightStick, double DeltaSeconds) const;
	APeakStory* FindStory() const;
	/** The tuning window has answered this frame's keys already. */
	bool TunerTookKeys() const;
	void SetMenuOpen(bool bOpen);
	void OpenPage(PeakCore::MenuPage Next);
	/** One page back, or back to the game. */
	void LeavePage();
	/** Opens, closes and works the menu. */
	void UpdateMenu(double DeltaSeconds);
	/** Pointing, clicking and dragging. Returns true when it did something. */
	bool UpdateMenuMouse();
	PeakCore::MenuItem ChosenItem() const;
	/** The number behind a sliding line, or null, and how far it slides. */
	float* SliderOf(PeakCore::MenuItem Item);
	static PeakCore::SliderRange RangeOf(PeakCore::MenuItem Item);
	FString NoteOn(PeakCore::MenuItem Item) const;
	void ChangeSetting(int32 Direction);
	void ApplySettings();
	void PressMenuItem();
	void ReadCreditsOnce();
	void ResetAiming();
	void ResetPicture();
	/** The start screen: the burning city from above the roofs, which leans with the hands. */
	void UpdateTitle(double DeltaSeconds);
	void StartPlaying();
	bool bWantsToPlay = false; // has pressed Play, but the threads still come together or shaders are being prepared
	double WaitedToPlay = 0.0;
	void StartOver(bool bAtOnce);
	/** In the menu the hands may show what they would do in the game. */
	bool IsTrying() const;
	void UpdateTrial(const FPeakFrameInput& Input, double DeltaSeconds);
	void UpdateLesson(const APeakCharacter& Body, double DeltaSeconds);
	/** Pressing something brings a dead player back sooner. Returns true when it did. */
	bool UpdateReturn(const APeakCharacter& Body, const FPeakFrameInput& Input);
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
	TArray<FPeakPhoneSample> PhoneSamples;
	PeakCore::PhoneFlow PhoneMotion; // plays them evenly
	double PhoneTold = 0.0;          // when the log was last told how they come
	TArray<PeakCore::PadState> PhonePads;
	EPeakGyroSource GyroSource = EPeakGyroSource::None;
	PeakCore::PadState Pad;            // the newest report, kept while no new one arrives
	PeakCore::GyroAim Gyro;
	uint32 PadPressed = 0;             // buttons that went down this frame
	double GyroLeanDeg = 0.0;
	PeakCore::KeyLean KeyLeaning;
	double ManualLeanDeg = 0.0;        // mouse, keys or stick, on top of the gyro
	UPROPERTY() TObjectPtr<ACameraActor> TitleCamera;
	double TitleClock = 0.0;
	double TrialLeanDeg = 0.0;
	FVector2D TrialLook = FVector2D::ZeroVector; // degrees
	PeakCore::MenuPage Page = PeakCore::MenuPage::Home;
	int32 MenuRow = 0;                 // of the page
	int32 HomeRow = 0;
	bool bPageAlone = false;           // opened from the game: leaving it goes back there
	std::vector<PeakCore::CreditLine> Credits; // read when they are first opened
	int32 FirstCredit = 0;
	int32 CreditRows = 0;
	double MenuRepeatSeconds = 0.0;    // until a held direction does its work again
	uint32 MenuPadHeld = 0;            // the d-pad and the left stick in the last frame
	PeakCore::LastDevice Device;
	PeakCore::Coach Teacher;
	PeakCore::Lesson Teaching = PeakCore::Lesson::None;
	double GyroTurnedDeg = 0.0;        // in this frame, either way
	bool bRecentred = false;           // in this frame
	bool bSwappedHands = false;        // in this frame
	bool bRatchetHeld = false;
	bool bRatchetOn = false;           // stays on by itself when the button works as a switch
	bool bClutchWasDown = false;
	std::shared_ptr<FPeakTuner> Tuner; // shared, because only the cpp file knows how to delete it
	PeakCore::WeaponId LastGun = PeakCore::WeaponId::Count;
	FPeakWitness Witness;
	FVector2D Pointer = FVector2D(0.0, 540.0);
	int32 DraggedRow = INDEX_NONE;
	bool bPointer = false;
	PeakCore::MenuItem Asked = PeakCore::MenuItem::Count; // pressed once: the next press does it
	bool bSettingsChanged = false;     // since they were last saved
	bool bMouseSpent = false;          // the button that closed the menu is still down
	bool bMenuOpen = false;
	bool bPadConnected = false;
	bool bPhonePad = false;
	bool bCrouchToggled = false;
	bool bSprintLatched = false;
	PeakCore::AutoSprinter AutoRun;
	bool bTriggerSent = false;
	bool bTriggerPending = false;
};
