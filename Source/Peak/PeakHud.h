#pragma once

#include "CoreMinimal.h"
#include "Core/GunOutline.h"
#include "Core/Sheet.h"
#include "Core/LightArt.h"
#include "GameFramework/HUD.h"
#include "PeakHud.generated.h"

class APeakCharacter;
class APeakPlayerController;
class APeakStory;
class UTexture2D;

/** Puts the screens of Core/Screens.h on the canvas, and decides what is on them while playing: only what matters now. */
UCLASS()
class PEAK_API APeakHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Where the mouse can press in the menu drawn last, in pixels at 1080. */
	const std::vector<PeakCore::Spot>& GetSpots() const { return Spots; }

private:
	/** Something that comes when it matters and goes when nothing happens. */
	struct FReading
	{
		float Shown = 0.0f;   // 0 to 1
		float Seconds = 0.0f; // that it stays after it last mattered

		/** Returns how visible it is now. */
		float Update(bool bMatters, float Stay, float Delta);
	};

	void DrawMenus(PeakCore::Sheet& Page, APeakPlayerController& Controls, const APeakStory* Story);
	/** The points of light behind the start screen, and the title. bHome: the first page, with words in the middle. */
	void DrawLights(const PeakCore::Sheet& Page, const APeakPlayerController& Controls, bool bHome);
	/** While the lights fill the screen nobody sees the city, so it is not drawn and the picture does not run faster than it needs to. */
	void HideWorld(bool bHide);
	void DrawPlay(PeakCore::Sheet& Page, const APeakPlayerController& Controls, const APeakStory* Story);
	void DrawVitals(PeakCore::Sheet& Page, const APeakCharacter& Body);
	/** The direction of a gun that the eye cannot see, over everything. */
	void DrawFeltAim(const APeakCharacter& Body);
	PeakCore::GunOutline Outline;
	void DrawWeapon(PeakCore::Sheet& Page, const APeakCharacter& Body);
	void DrawLoss(PeakCore::Sheet& Page, const APeakPlayerController& Controls, const APeakCharacter& Body);
	/** Where to go, what to press and what is said. */
	void DrawWords(PeakCore::Sheet& Page, const APeakPlayerController& Controls, const APeakStory* Story);
	/** The controller and, without a story, the kills: for a moment after they change. */
	void DrawStatus(PeakCore::Sheet& Page, const APeakPlayerController& Controls, bool bStory);
	void Paint(const PeakCore::Sheet& Page);
	/** Tip in screen pixels. */
	void DrawPointer(const FVector2D& Tip);

	float Unit = 1.0f; // screen pixels per pixel at 1080
	std::vector<PeakCore::Spot> Spots;

	FReading VitalsShown, WeaponShown, LeanShown, StatusShown, KillsShown, GoalShown, HintShown;
	FString LastStatus;
	FString LastGoal;
	std::string LastHint;
	double LastBlood = 0.0;
	double BeatPhase = 0.0;
	double GoneFor = 0.0;      // since there was no coming round any more
	double TitleFor = 0.0;     // since the start screen came up
	PeakCore::LightArt Lights;
	bool bLightsTried = false;
	bool bWorldHidden = false;
	float FormerMaxFps = 0.0f;
	int32 LastMenuRow = 0;
	/** Bright in the middle and dark at both sides, so that a light has no hard edge. */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> SoftLine;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> SoftDot;

	const void* LastGun = nullptr;
	int32 LastRounds = -1;
	int32 LastKills = 0;
};
