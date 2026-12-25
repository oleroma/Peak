#include "Check.h"
#include "Prompts.h"

#include <cstring>

using namespace PeakCore;

static bool HelpNames(const char* action, InputDevice device, const char* key)
{
	for (const HelpLine& line : HelpLines)
	{
		if (std::strcmp(line.Action, action) == 0)
		{
			return std::strstr(line.Keys[static_cast<int>(device)], key) != nullptr;
		}
	}
	return false;
}

static void Names()
{
	for (int d = 0; d < InputDevices; ++d)
	{
		const InputDevice device = static_cast<InputDevice>(d);
		for (int p = 0; p < static_cast<int>(Prompt::Count); ++p)
		{
			EXPECT(std::strlen(KeyOf(static_cast<Prompt>(p), device)) > 0);
		}
		// The short lines and the table must name the same key.
		EXPECT(HelpNames("Bandage a wound", device, KeyOf(Prompt::Bandage, device)));
		EXPECT(HelpNames("Pause the gyro (ratchet)", device, KeyOf(Prompt::HoldGyro, device)));
		EXPECT(HelpNames("Recentre the gyro", device, KeyOf(Prompt::Recentre, device)));
		EXPECT(HelpNames("Settings", device, KeyOf(Prompt::Settings, device)));
	}
	for (const HelpLine& line : HelpLines)
	{
		// The columns are 300 pixels wide on a screen 1080 high.
		EXPECT(std::strlen(line.Action) <= 26);
		for (const char* keys : line.Keys)
		{
			EXPECT(std::strlen(keys) <= 34);
		}
	}
}

static void Devices()
{
	LastDevice last;
	EXPECT(last.Now() == InputDevice::Keyboard);
	last.SonyPresent(true);
	EXPECT(last.Now() == InputDevice::SonyPad);
	last.Use(InputDevice::Keyboard);
	last.SonyPresent(true); // lying on the table
	EXPECT(last.Now() == InputDevice::Keyboard);
	last.Use(InputDevice::SonyPad);
	last.MouseMoved(3.0); // a nudge
	EXPECT(last.Now() == InputDevice::SonyPad);
	last.MouseMoved(20.0);
	EXPECT(last.Now() == InputDevice::Keyboard);
	last.Use(InputDevice::SonyPad);
	last.SonyPresent(false); // unplugged
	EXPECT(last.Now() == InputDevice::Keyboard);
	last.Use(InputDevice::OtherPad);
	last.SonyPresent(false);
	EXPECT(last.Now() == InputDevice::OtherPad);
}

static TissueTrack Hit(Zone where, double damage)
{
	TissueTrack track;
	track.Hit = true;
	track.EntryZone = where;
	track.ZoneDamage[static_cast<int>(where)] = damage;
	return track;
}

static void Wounds()
{
	Physiology body;
	EXPECT(AdviceFor(body) == WoundAdvice::None);
	body.ApplyGunshot(Hit(Zone::LeftArm, 40.0));
	EXPECT(AdviceFor(body) == WoundAdvice::Bleeding);
	body.ApplyGunshot(Hit(Zone::RightLeg, 40.0));
	EXPECT(AdviceFor(body) == WoundAdvice::Leg);
	// Following the advice until there is none leaves nothing that the key could still do.
	int bandages = 0;
	while (AdviceFor(body) != WoundAdvice::None && bandages < 5)
	{
		EXPECT(body.StartTreatment());
		EXPECT(AdviceFor(body) == WoundAdvice::None); // busy
		for (int i = 0; i < 60 * 60 && body.Treating(); ++i)
		{
			body.Update(1.0 / 60.0, 0.0);
		}
		++bandages;
	}
	EXPECT(bandages == 2);
	EXPECT(!body.LegWoundOpen() && !body.StartTreatment());
}

static void Tip()
{
	constexpr double dt = 1.0 / 60.0;
	LeanTip tip;
	EXPECT(!tip.Update(0.0, false, 100.0)); // time behind the menu does not count
	double shown = 0.0;
	for (int i = 0; i < 60 * 60; ++i)
	{
		shown += tip.Update(0.0, true, dt) ? dt : 0.0;
	}
	EXPECT_NEAR(shown, LeanTip::Seconds, 0.1);
	LeanTip known;
	EXPECT(known.Update(5.0, true, dt));
	EXPECT(!known.Update(-20.0, true, dt)); // the player leans: nothing left to tell
	EXPECT(!known.Update(0.0, true, dt));
	LeanTip early;
	EXPECT(!early.Update(20.0, false, dt)); // found while the help was still in front
	EXPECT(!early.Update(0.0, true, dt));
}

int main()
{
	Names();
	Devices();
	Wounds();
	Tip();
	return Report();
}
