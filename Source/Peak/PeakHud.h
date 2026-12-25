#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "PeakHud.generated.h"

class APeakCharacter;
class APeakPlayerController;
class APeakStory;

/** Plain readings on the edge of the view. Everything is sized for a 1080 pixel high screen and scaled. */
UCLASS()
class PEAK_API APeakHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	/** A reading that comes when it matters and goes when nothing happens. */
	struct FReading
	{
		float Shown = 0.0f;   // 0 to 1
		float Seconds = 0.0f; // that it stays after it last mattered

		/** Returns how visible it is now. */
		float Update(bool bMatters, float Stay, float Delta);
	};

	/** Align is the share of the text's width that lies left of X. */
	void Write(const FString& Line, float X, float Y, float Pixels, const FLinearColor& Ink, float Align = 0.0f);
	void DrawVitals(const APeakCharacter& Body);
	void DrawWeapon(const APeakCharacter& Body);
	void DrawLean(const APeakCharacter& Body);
	void DrawCollapse(const APeakCharacter& Body);
	/** The controller and the kills, for a moment after they change. */
	void DrawStatus(const APeakPlayerController* Controls);
	void DrawStory(const APeakStory& Story);
	void DrawMenu(const APeakPlayerController& Controls);
	void DrawCredits(const APeakPlayerController& Controls);
	/** Breaks a line between words, so that none gets wider than this many screen pixels. */
	TArray<FString> Wrap(const FString& Line, float Pixels, float Widest);
	void DrawHelp(const APeakPlayerController& Controls);
	void DrawLeanTip(const APeakPlayerController* Controls);

	float Unit = 1.0f;      // screen pixels per pixel at 1080
	float FontScale = 1.0f; // font scale for text one pixel high

	FReading VitalsShown, WeaponShown, LeanShown, StatusShown, KillsShown, GoalShown;
	FString LastStatus;
	FString LastGoal;
	double LastBlood = 0.0;
	const void* LastGun = nullptr;
	int32 LastRounds = -1;
	int32 LastKills = 0;
};
