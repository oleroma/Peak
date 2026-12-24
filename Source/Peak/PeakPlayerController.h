#pragma once

#include "CoreMinimal.h"
#include "Core/GyroAim.h"
#include "Core/PadReports.h"
#include "GameFramework/PlayerController.h"
#include "PeakPadReader.h"
#include "PeakPlayerController.generated.h"

class APeakCharacter;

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
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PlayerTick(float DeltaTime) override;

	bool IsPadConnected() const { return bPadConnected; }
	FString GetPadName() const { return PadReader ? PadReader->GetDeviceName() : FString(); }
	bool IsGyroOn() const { return bGyroOn; }
	double GetGyroSensitivity() const { return Gyro.Settings.YawSensitivity; }
	PeakCore::LeanMode GetLeanMode() const { return Gyro.Settings.Mode; }
	bool IsHelpVisible() const { return bHelpVisible; }

	/** Multiplies the engine's mouse axis, which is 0.07 per count: 1 turns 0.07 degrees per count. */
	UPROPERTY(Config) float MouseSensitivity = 1.0f;
	/** Look speed when fully aimed, for every device. Lean is never scaled. */
	UPROPERTY(Config) float AimSensitivityScale = 0.55f;
	UPROPERTY(Config) float StickYawDegPerSec = 240.0f;
	UPROPERTY(Config) float StickPitchDegPerSec = 160.0f;
	UPROPERTY(Config) float StickDeadzone = 0.12f;
	UPROPERTY(Config) float StickCurve = 1.8f;
	UPROPERTY(Config) float KeyLeanDegPerSec = 110.0f;
	UPROPERTY(Config) float GyroYawSensitivity = 3.0f;
	UPROPERTY(Config) float GyroPitchSensitivity = 2.5f;
	UPROPERTY(Config) float GyroLeanSensitivity = 1.25f;
	UPROPERTY(Config) bool bGyroOn = true;
	UPROPERTY(Config) bool bGyroLeanRate = false;

private:
	void ReadMouseAndKeyboard(FPeakFrameInput& Input) const;
	void ReadSonyPad(FPeakFrameInput& Input, double DeltaSeconds);
	void ReadOtherPad(FPeakFrameInput& Input, double DeltaSeconds) const;
	void AddSticks(FPeakFrameInput& Input, const FVector2D& LeftStick, const FVector2D& RightStick, double DeltaSeconds) const;
	void UpdateHelp(double DeltaSeconds);
	void Look(APeakCharacter& Body, const FVector2D& Degrees, float DeltaTime);
	double UpdateLean(const FPeakFrameInput& Input, double DeltaSeconds);
	bool UpdateTrigger(const FPeakFrameInput& Input);
	void Act(APeakCharacter& Body, const FPeakFrameInput& Input, double DeltaSeconds);
	void StandDown();
	void ApplyGyroSettings();

	TUniquePtr<FPeakPadReader> PadReader;
	TArray<FPadSample> PadSamples;
	PeakCore::PadState Pad;            // the newest report, kept while no new one arrives
	PeakCore::GyroAim Gyro;
	uint32 PadPressed = 0;             // buttons that went down this frame
	double GyroLeanDeg = 0.0;
	double ManualLeanDeg = 0.0;        // mouse, keys or stick, on top of the gyro
	double HelpSecondsLeft = 12.0;
	bool bPadConnected = false;
	bool bHelpVisible = true;
	bool bCrouchToggled = false;
	bool bSprintLatched = false;
	bool bTriggerSent = false;
	bool bTriggerPending = false;
};
