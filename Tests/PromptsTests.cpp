#include "Check.h"
#include "Prompts.h"

using namespace PeakCore;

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

int main()
{
	Devices();
	Wounds();
	return Report();
}
