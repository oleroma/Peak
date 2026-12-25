// Says what to press at the moment it is needed, a few times, and never again once it was done. The game has no other lessons.
#pragma once

#include <algorithm>
#include <cstdint>

namespace PeakCore
{
enum class Lesson : uint8_t { None, Leg, Bandage, Reload, Ratchet, Recentre, Weapon, Hands, Round, Count };

/** What happens to the player in this moment. */
struct CoachView
{
	bool Active = true;     // awake, and not in a menu
	bool Busy = false;      // the opening is showing something itself
	bool Gyro = false;
	bool RatchetHeld = false, Recentred = false;
	double TurnedDeg = 0.0; // by the gyro in this frame, either way
	bool Armed = false, Reloading = false;
	int Rounds = 0, Magazine = 1;
	double Bleeding = 0.0;  // ml/s that a bandage can stop
	bool Treating = false, LegOpen = false;
	int Guns = 0;
	bool Swapped = false;
	bool FarHand = false;   // aims round a corner with the gun on the other side's shoulder
	bool HandsSwapped = false; // by the player
	bool AtCorner = false;  // hidden behind an edge that the gun could go round, where that has a button
	bool WentRound = false; // and it did
};

inline const char* LessonText(Lesson lesson)
{
	switch (lesson)
	{
	case Lesson::Leg: return "{treat} Bandage the leg, or you can't stand";
	case Lesson::Bandage: return "{treat} Stop the bleeding";
	case Lesson::Reload: return "{reload} Reload";
	case Lesson::Ratchet: return "Hold {ratchet} to bring your hands back without turning";
	case Lesson::Recentre: return "{recentre} Make the way you hold it now the middle";
	case Lesson::Weapon: return "{weapon} Change the gun";
	case Lesson::Hands: return "{hands} Gun to the other shoulder";
	case Lesson::Round: return "Hold {round} to shoot round the corner";
	default: return "";
	}
}

class Coach
{
public:
	Lesson Update(const CoachView& v, double dt)
	{
		if (!v.Active)
		{
			return Lesson::None;
		}
		Turned += v.Gyro ? v.TurnedDeg : 0.0;
		HadGuns = std::max(HadGuns, v.Guns);
		// Whoever does it by themselves needs no lesson.
		Learn(Lesson::Ratchet, v.RatchetHeld);
		Learn(Lesson::Recentre, v.Recentred);
		Learn(Lesson::Weapon, v.Swapped);
		Learn(Lesson::Hands, v.HandsSwapped);
		Learn(Lesson::Round, v.WentRound);

		if (Now != Lesson::None && (!Needed(Now, v) || Shown > Longest))
		{
			Now = Lesson::None;
			Pause = 1.5;
		}
		Pause -= dt;
		for (int n = 1; n < static_cast<int>(Lesson::Count); ++n)
		{
			const Lesson next = static_cast<Lesson>(n);
			const bool urgent = next <= Lesson::Bandage;
			if (next == Now || (Now != Lesson::None && !(urgent && n < static_cast<int>(Now))) || Times[n] >= Most(next) || !Needed(next, v)
				|| (v.Busy && !urgent) || (Pause > 0.0 && !urgent))
			{
				continue;
			}
			Now = next;
			Shown = 0.0;
			++Times[n];
			break;
		}
		if (v.Busy && Now > Lesson::Bandage)
		{
			--Times[static_cast<int>(Now)]; // it had no chance
			Now = Lesson::None;
		}
		Shown += dt;
		return Now;
	}

private:
	static constexpr double Longest = 7.0;
	/** Far enough that the hands have run out of room. */
	static constexpr double TurnedFar = 260.0;

	static int Most(Lesson lesson) { return lesson == Lesson::Leg ? 6 : lesson == Lesson::Bandage ? 3 : lesson == Lesson::Reload ? 2 : 1; }

	void Learn(Lesson lesson, bool done)
	{
		if (done)
		{
			Times[static_cast<int>(lesson)] = 99;
			Now = Now == lesson ? Lesson::None : Now;
		}
	}

	bool Needed(Lesson lesson, const CoachView& v) const
	{
		switch (lesson)
		{
		case Lesson::Leg: return v.LegOpen && !v.Treating;
		case Lesson::Bandage: return v.Bleeding > 0.4 && !v.Treating;
		case Lesson::Reload: return v.Armed && !v.Reloading && v.Rounds * 5 <= v.Magazine;
		case Lesson::Ratchet: return v.Gyro && Turned > TurnedFar;
		case Lesson::Recentre: return v.Gyro && Turned > 3.0 * TurnedFar;
		case Lesson::Weapon: return HadGuns > 1;
		case Lesson::Hands: return v.FarHand;
		case Lesson::Round: return v.AtCorner;
		default: return false;
		}
	}

	Lesson Now = Lesson::None;
	double Shown = 0.0, Pause = 0.0, Turned = 0.0;
	int HadGuns = 0;
	int Times[static_cast<int>(Lesson::Count)] = {};
};

/** How long, and how much, somebody has been able to see the player. The last screen of a life says so. */
class EyesOn
{
public:
	/** Share of the outline that he sees, 0 to 1. */
	void Watch(double share, double dt)
	{
		constexpr double forget = 1.2; // a short step back behind the corner does not start it anew
		if (share > 0.01)
		{
			Hidden = 0.0;
			Seconds += dt;
			Sum += share * dt;
			return;
		}
		Hidden += dt;
		if (Hidden > forget)
		{
			*this = EyesOn();
		}
	}
	double For() const { return Seconds; }
	double Share() const { return Seconds > 0.0 ? Sum / Seconds : 0.0; }

private:
	double Seconds = 0.0, Sum = 0.0, Hidden = 0.0;
};
}
