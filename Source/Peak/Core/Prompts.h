// Which key does what on which device, and which device the names on the screen are for.
#pragma once

#include <algorithm>

#include "Physiology.h"

namespace PeakCore
{
enum class InputDevice { Keyboard, SonyPad, OtherPad };
inline constexpr int InputDevices = 3;

/** A control that is named in a short line on the screen. */
enum class Prompt { Bandage, Lean, LeanByStick, HoldGyro, Recentre, Skip, Settings, Press, Back, Count };

/** Short names, for the middle of a sentence. One per InputDevice. */
inline const char* KeyOf(Prompt what, InputDevice device)
{
	static constexpr const char* names[static_cast<int>(Prompt::Count)][InputDevices] = {
		{"H", "D-pad up", "D-pad up"},
		{"hold Q or E", "roll the pad", "roll the phone"},
		{"hold Q or E", "hold L1 and move the right stick", "hold LB and move the right stick"},
		{"Tab", "L1", "LB"},
		{"T", "Options", "Menu"},
		{"Enter", "Share", "View"},
		{"Esc", "Share", "View"},
		{"Enter", "Cross", "A"},
		{"Esc", "Circle", "B"}};
	return names[static_cast<int>(what)][static_cast<int>(device)];
}

struct HelpLine
{
	const char* Action;
	const char* Keys[InputDevices];
};

/** The table of all controls. */
inline constexpr HelpLine HelpLines[] = {
	{"Move", {"W A S D", "Left stick", "Left stick"}},
	{"Look", {"Mouse", "Turn and tilt the pad, right stick", "Right stick, or phone"}},
	{"Lean", {"Hold Q or E, or Alt + mouse", "Roll the pad", "LB + right stick, or roll phone"}},
	{"Lean with the gyro off", {"", "L1 + right stick", "LB + right stick"}},
	{"Fire / aim", {"Left / right button", "R2 / L2", "RT / LT"}},
	{"Sprint", {"Shift", "L3", "Left stick press"}},
	{"Crouch", {"C or Ctrl, hold", "Circle, press again to stand", "B, press again to stand"}},
	{"Jump", {"Space", "Cross", "A"}},
	{"Reload", {"R", "Square", "X"}},
	{"Weapon", {"1 - 5, wheel", "Triangle", "Y"}},
	{"Bandage a wound", {"H", "D-pad up", "D-pad up"}},
	{"Pause the gyro (ratchet)", {"Tab, hold", "L1, hold", "LB, hold (phone)"}},
	{"Recentre the gyro", {"T", "Options", "Menu (phone)"}},
	{"Gyro on, off", {"G", "Touchpad click", "In the settings"}},
	{"Gyro speed", {"In the settings", "D-pad left, right", "D-pad left, right (phone)"}},
	{"Lean by tilt or by speed", {"In the settings", "D-pad down", "D-pad down (phone)"}},
	{"Settings", {"Esc", "Share / Create", "View"}},
	{"This help", {"F1", "In the settings", "In the settings"}}};

/** The device whose key names are shown: the one used last. */
class LastDevice
{
public:
	/** A nudged table moves the mouse by a few counts. That is nobody playing with it. */
	static constexpr double MouseCounts = 8.0;

	InputDevice Now() const { return Device; }

	void Use(InputDevice device)
	{
		Device = device;
		Used = true;
	}
	void MouseMoved(double counts)
	{
		if (counts >= MouseCounts)
		{
			Use(InputDevice::Keyboard);
		}
	}
	/** Before anything was touched a connected pad is the better guess. A pad that is gone names nothing. */
	void SonyPresent(bool present)
	{
		if (present && !Used)
		{
			Device = InputDevice::SonyPad;
		}
		else if (!present && Device == InputDevice::SonyPad)
		{
			Device = InputDevice::Keyboard;
		}
	}

private:
	InputDevice Device = InputDevice::Keyboard;
	bool Used = false;
};

/** What the bandage key would do for this body now. */
enum class WoundAdvice { None, Leg, Bleeding };

inline WoundAdvice AdviceFor(const Physiology& body)
{
	if (!body.Conscious() || body.Treating())
	{
		return WoundAdvice::None;
	}
	if (body.LegWoundOpen())
	{
		return WoundAdvice::Leg;
	}
	const auto& wounds = body.Wounds();
	const bool outside = std::any_of(wounds.begin(), wounds.end(), [](const Wound& w) { return !w.Treated && w.External > 0.0; });
	return outside ? WoundAdvice::Bleeding : WoundAdvice::None; // blood lost inside cannot be bandaged
}

/** Tells about leaning once in the first minute, unless the player has found it already. */
struct LeanTip
{
	static constexpr double Seconds = 8.0;
	static constexpr double FoundDeg = 12.0;

	double Left = Seconds;

	/** Playing is false while something else is in front. Returns whether to show it. */
	bool Update(double leanDeg, bool playing, double dt)
	{
		if (std::fabs(leanDeg) > FoundDeg)
		{
			Left = 0.0;
		}
		if (!playing || Left <= 0.0)
		{
			return false;
		}
		Left -= dt;
		return true;
	}
};
}
