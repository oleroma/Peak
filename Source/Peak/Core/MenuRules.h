// The menu without its drawing: which lines each page has, how the sliders move, and what the sensitivities mean for a real
// hand. The controller knows what the lines do, Screens.h how they look.
#pragma once

#include <cstdint>
#include <vector>

#include "GyroAim.h"

namespace PeakCore
{
namespace Screens { struct MenuView; }

enum class MenuPage : uint8_t { Home, Aim, Picture, Controls, Credits, Count };

enum class MenuItem : uint8_t
{
	// Home
	Play, Aim, Picture, Controls, Tuning, Checkpoint, Title, Credits, Quit,
	// Aim: in the order a new player needs them
	Mouse, AimScale, Stick, KeyDepth, GyroOn, GyroYaw, GyroPitch, GyroLean, LeanFollows, InvertPitch, InvertLean, Ratchet, Recentre, ResetAim,
	// Picture
	Graphics, Brightness, Fov, CameraMotion, Hints, Volume, ResetPicture,
	Back,
	Count
};

/** Title: the start screen, where there is no game to go back to. */
inline std::vector<MenuItem> MenuRows(MenuPage page, bool title)
{
	switch (page)
	{
	case MenuPage::Home:
		return title ? std::vector<MenuItem>{MenuItem::Play, MenuItem::Aim, MenuItem::Picture, MenuItem::Controls, MenuItem::Credits, MenuItem::Quit}
			: std::vector<MenuItem>{MenuItem::Play, MenuItem::Aim, MenuItem::Picture, MenuItem::Controls, MenuItem::Tuning, MenuItem::Checkpoint, MenuItem::Title, MenuItem::Quit};
	case MenuPage::Aim:
		return {MenuItem::Mouse, MenuItem::AimScale, MenuItem::Stick, MenuItem::KeyDepth, MenuItem::GyroOn, MenuItem::GyroYaw, MenuItem::GyroPitch, MenuItem::GyroLean,
			MenuItem::LeanFollows, MenuItem::InvertPitch, MenuItem::InvertLean, MenuItem::Ratchet, MenuItem::Recentre, MenuItem::ResetAim, MenuItem::Back};
	case MenuPage::Picture:
		return {MenuItem::Graphics, MenuItem::Brightness, MenuItem::Fov, MenuItem::CameraMotion, MenuItem::Hints, MenuItem::Volume, MenuItem::ResetPicture, MenuItem::Back};
	default:
		return {}; // these are only read
	}
}

/** A line whose value slides, and keeps sliding while the key is held. */
inline bool IsSlider(MenuItem item)
{
	switch (item)
	{
	case MenuItem::Mouse: case MenuItem::AimScale: case MenuItem::Stick: case MenuItem::KeyDepth:
	case MenuItem::GyroYaw: case MenuItem::GyroPitch: case MenuItem::GyroLean:
	case MenuItem::Brightness: case MenuItem::Fov: case MenuItem::CameraMotion: case MenuItem::Volume:
		return true;
	default:
		return false;
	}
}

/** Changes by left and right, but in steps. */
inline bool IsSwitch(MenuItem item)
{
	return item == MenuItem::GyroOn || item == MenuItem::LeanFollows || item == MenuItem::InvertPitch || item == MenuItem::InvertLean
		|| item == MenuItem::Graphics || item == MenuItem::Hints;
}

/** Stands above the line. */
inline const char* MenuHeading(MenuItem item)
{
	switch (item)
	{
	case MenuItem::Mouse: return "MOUSE, STICK AND KEYS";
	case MenuItem::GyroOn: return "GYRO";
	case MenuItem::ResetAim: return " ";
	case MenuItem::Graphics: return "PICTURE";
	case MenuItem::Volume: return "SOUND";
	case MenuItem::ResetPicture: return " ";
	default: return "";
	}
}

struct SliderRange
{
	double Lowest = 0.0;
	double Highest = 1.0;
	double Step = 0.05;
	double FineStep = 0.0;  // used below FineBelow
	double FineBelow = 0.0;
	bool Even = true;       // false: the bar gives every doubling the same length

	double Along(double value) const
	{
		const double v = Clamp(value, Lowest, Highest);
		return Even ? (v - Lowest) / (Highest - Lowest) : std::log(v / Lowest) / std::log(Highest / Lowest);
	}
	/** The value at a place on the bar, 0 to 1. */
	double At(double share) const
	{
		const double s = Clamp(share, 0.0, 1.0);
		return Snap(Even ? Lowest + s * (Highest - Lowest) : Lowest * std::pow(Highest / Lowest, s));
	}
	/** One step up (1) or down (-1). */
	double Next(double value, int direction) const
	{
		const bool fine = direction < 0 ? value <= FineBelow + 1e-6 : value < FineBelow - 1e-6;
		const double step = fine ? FineStep : Step;
		return Clamp(std::round(value / step + direction) * step, Lowest, Highest);
	}

private:
	double Snap(double value) const
	{
		const double step = value < FineBelow ? FineStep : Step;
		return Clamp(std::round(value / step) * step, Lowest, Highest);
	}
};

/** Unreal's mouse axis: this many degrees per count at a sensitivity of 1. */
inline constexpr double MouseDegPerCount = 0.07;

/** Centimetres the mouse moves for one turn in the game. */
inline double MouseCmPerTurn(double sensitivity, double dotsPerInch)
{
	return 360.0 / (MouseDegPerCount * std::max(sensitivity, 0.01)) / dotsPerInch * 2.54;
}

/** Degrees the hand turns for one turn in the game. */
inline double HandDegPerTurn(double sensitivity)
{
	return 360.0 / std::max(sensitivity, 0.01);
}

/** Degrees the hand rolls from upright to the full lean. */
inline double HandDegForFullLean(const GyroSettings& s)
{
	return s.MaxLeanDeg / std::max(s.LeanSensitivity, 0.01) + (s.Mode == LeanMode::Tilt ? s.LeanDeadzoneDeg : 0.0);
}
}
