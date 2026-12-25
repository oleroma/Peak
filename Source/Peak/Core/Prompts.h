// What to press, in the words of the controller that is in the player's hands, and which one that is. A text names the action in braces,
// "{reload} Reload", and Prompted turns that into "[R] Reload" or "[Square] Reload". Square brackets are drawn as a key.
#pragma once

#include <algorithm>
#include <string>

#include "Physiology.h"

namespace PeakCore
{
/** Other pads have their buttons named as on an Xbox pad. A phone whose preset sends a Sony pad's buttons counts as one. */
enum class InputDevice { Keyboard, SonyPad, OtherPad };

struct HandsOn
{
	InputDevice Pad = InputDevice::Keyboard;
	bool Gyro = false;  // motion arrives and is switched on
	bool Phone = false; // and it comes from a phone

	bool operator==(const HandsOn& o) const { return Pad == o.Pad && Gyro == o.Gyro && Phone == o.Phone; }
	bool operator!=(const HandsOn& o) const { return !(*this == o); }
};

namespace PromptText
{
struct Entry
{
	const char* Action;
	const char* Keys;
	const char* Sony;
	const char* Other;
};

inline constexpr Entry Buttons[] = {
	{"move", "[W][A][S][D]", "[Left stick]", "[Left stick]"},
	{"fire", "[Left button]", "[R2]", "[RT]"},
	{"aim", "[Right button]", "[L2]", "[LT]"},
	{"sprint", "[Shift]", "[L3]", "[LS]"},
	{"crouch", "[C]", "[Circle]", "[B]"},
	{"jump", "[Space]", "[Cross]", "[A]"},
	{"reload", "[R]", "[Square]", "[X]"},
	{"round", "[Mouse 4]", "[R1]", "[RB]"},
	{"hands", "[F]", "[R3]", "[RS]"},
	{"weapon", "[Wheel]", "[Triangle]", "[Y]"},
	{"treat", "[H]", "[D-pad up]", "[D-pad up]"},
	{"ratchet", "[Tab]", "[L1]", "[LB]"},
	{"recentre", "[T]", "[Options]", "[Menu]"},
	{"settings", "[Esc]", "[Share]", "[View]"},
	{"press", "[Enter]", "[Cross]", "[A]"},
	{"back", "[Esc]", "[Circle]", "[B]"},
	{"choose", "[W][S]", "[D-pad]", "[D-pad]"},
	{"change", "[A][D]", "[D-pad]", "[D-pad]"}};

inline std::string Pick(const Entry& entry, InputDevice pad)
{
	return pad == InputDevice::Keyboard ? entry.Keys : pad == InputDevice::SonyPad ? entry.Sony : entry.Other;
}
}

/** The keys for one action, or nothing for a name that does not exist. */
inline std::string Prompt(const std::string& action, const HandsOn& hands)
{
	const std::string device = hands.Phone ? "phone" : "controller";
	const bool keys = hands.Pad == InputDevice::Keyboard;
	if (action == "look")
	{
		return hands.Gyro ? "[Turn the " + device + "]" : keys ? "[Mouse]" : "[Right stick]";
	}
	const bool right = action == "lean right", left = action == "lean left";
	if (right || left || action == "lean")
	{
		if (hands.Gyro)
		{
			return "[Roll the " + device + (right ? " to the right]" : left ? " to the left]" : "]");
		}
		return keys ? (right ? "[E]" : left ? "[Q]" : "[Q][E]")
			: std::string(hands.Pad == InputDevice::SonyPad ? "[L1]" : "[LB]") + (right ? " and [Right stick right]" : left ? " and [Right stick left]" : " and [Right stick]");
	}
	for (const PromptText::Entry& entry : PromptText::Buttons)
	{
		if (action == entry.Action)
		{
			return PromptText::Pick(entry, hands.Pad);
		}
	}
	return {};
}

inline std::string Prompted(const std::string& text, const HandsOn& hands)
{
	std::string out;
	for (size_t at = 0; at < text.size();)
	{
		const size_t open = text.find('{', at), shut = open == std::string::npos ? open : text.find('}', open);
		if (shut == std::string::npos)
		{
			return out + text.substr(at);
		}
		out += text.substr(at, open - at) + Prompt(text.substr(open + 1, shut - open - 1), hands);
		at = shut + 1;
	}
	return out;
}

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
}
