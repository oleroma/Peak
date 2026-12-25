#pragma once

#include "CoreMinimal.h"
#include "Core/TuneWindow.h"

#include <memory>
#include <vector>

class APeakHud;
class APeakPlayerController;

/**
 * The floating window for trying out values while the game runs: brings keys, pads and the mouse to PeakCore::TuneWindow, keeps the
 * values in Saved/PeakTuning.txt and draws the views of Core/Cheats.h. New values need nothing here, see Core/Tuning.h.
 * While it is closed it only looks at two keys.
 */
class FPeakTuner
{
public:
	explicit FPeakTuner(APeakPlayerController& InControls);
	~FPeakTuner();

	/** Once a frame, before the game reads this frame's keys. PadFresh are the buttons of a Sony pad that just went down. */
	void Update(uint32 PadHeld, uint32 PadFresh);
	void Open();
	bool IsInHand() const { return Window.InHand(); }
	/** The mouse moves the pointer and not the view. A pad that opened the window leaves the mouse alone. */
	bool HasMouse() const { return Window.InHand() && bMouse; }
	/** It opened, closed or answered a key in this frame, so nothing else may. */
	bool TookKeys() const { return bTook; }
	FVector2D GetPointer() const { return Pointer; }

	/** UnitPixels: screen pixels per pixel at 1080. */
	void Draw(APeakHud& Hud, PeakCore::Sheet& Page, double UnitPixels);

private:
	void AddLinks();
	void Load();
	void Save();
	/** For what does not read its value every time. */
	void ApplyAll();
	void Answer(PeakCore::TuneAsk Ask);
	void DrawViews(APeakHud& Hud, PeakCore::Sheet& Page, double UnitPixels);
	void DrawNumbers(PeakCore::Sheet& Page);

	APeakPlayerController& Controls;
	PeakCore::TuneWindow Window;
	std::vector<std::unique_ptr<PeakCore::TunedLink>> Links; // to the settings of the menu and to console variables
	FVector2D Pointer = FVector2D(960.0, 540.0);
	bool bMouse = false;
	bool bTook = false;
	double FrameSeconds = 0.016; // smoothed
	double LastLean = 0.0;
	double LeanSpeed = 0.0;
};
