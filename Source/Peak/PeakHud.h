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
	/** Align is the share of the text's width that lies left of X. */
	void Write(const FString& Line, float X, float Y, float Pixels, const FLinearColor& Ink, float Align = 0.0f);
	void DrawVitals(const APeakCharacter& Body);
	void DrawWeapon(const APeakCharacter& Body);
	void DrawLean(const APeakCharacter& Body);
	void DrawCollapse(const APeakCharacter& Body);
	void DrawStatus(const APeakPlayerController* Controls);
	void DrawStory(const APeakStory& Story);
	void DrawMenu(const APeakPlayerController& Controls);
	void DrawHelp(const APeakPlayerController& Controls);

	float Unit = 1.0f;      // screen pixels per pixel at 1080
	float FontScale = 1.0f; // font scale for text one pixel high
};
