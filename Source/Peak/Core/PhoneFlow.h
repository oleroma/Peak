// Plays the phone's motion as evenly as the hand made it. Radio brings the samples in bursts: nothing for three pictures, then all of
// it in one, and a view that is turned by whatever has just come stands still and jumps. The samples know when they were measured, so
// they are played by that clock, as late as the latest of them usually are and no later. Over a good line that is next to nothing.
#pragma once

#include <algorithm>
#include <array>
#include <deque>
#include <vector>

#include "GyroAim.h"

namespace PeakCore
{
namespace GyroTuning
{
inline TunedSwitch Even{"Gyro", "Phone: even out", true, "Plays the phone's motion as evenly as your hand made it, a few thousandths of a second later. Off: as it arrives, at once and in bursts."};
inline Tuned MostHeld{"Gyro", "Phone: waits at most", 45.0, 5.0, 120.0, 5.0, "ms", "With a poor connection more is smoother, and later."};
}

class PhoneFlow
{
public:
	/** One sample and when it came, in seconds of the computer's clock. No time in it says that what was before does not belong to it. */
	void Feed(const MotionSample& sample, double arrived)
	{
		if (sample.DeltaSeconds <= 0.0 || arrived - LastArrived > Silence)
		{
			// What still waits is played at once, so that no turn of the hand is lost.
			Hurried = End;
			Slots = {};
			Recent = Lately = 1e18;
			Since = arrived;
			Owed = {};
			First = true;
		}
		Span += sample.DeltaSeconds > 0.0 ? (std::min(sample.DeltaSeconds, .03) - Span) * .1 : 0.0;
		End += std::max(sample.DeltaSeconds, 0.0);
		Queue.push_back({sample, End});
		Pace = Pace + (sample.GyroDegPerSec - Pace) * (1.0 - std::exp(-std::max(sample.DeltaSeconds, 0.0) / .008));
		Weighs = sample.AccelG;
		// The quickest of the last seconds shows how far apart the two clocks are. Later ones were held up on their way.
		const double off = arrived - End;
		const long long slot = static_cast<long long>(std::floor(arrived / SlotSeconds));
		for (Slot& one : Slots)
		{
			one = slot - one.Number >= SlotCount ? Slot{} : one;
		}
		Slot& now = Slots[static_cast<size_t>(((slot % SlotCount) + SlotCount) % SlotCount)];
		now.Least = now.Number == slot ? std::min(now.Least, off) : off;
		now.Number = slot;
		Offset = 1e18;
		for (const Slot& one : Slots)
		{
			Offset = one.Number >= 0 ? std::min(Offset, one.Least) : Offset;
		}
		// While the phone lies still its clock may stop, and then even the quickest seem late for ever. A line that is only busy lets one
		// through now and then.
		Recent = arrived - Since > .3 ? Lately : Recent;
		Lately = arrived - Since > .3 ? off : std::min(Lately, off);
		Since = arrived - Since > .3 ? arrived : Since;
		if (Recent < 1e17 && std::min(Recent, Lately) > Offset + .03)
		{
			Slots = {};
			now = {slot, std::min(Recent, Lately)};
			Offset = now.Least;
			Late = 0.0;
		}
		// Quick to wait longer, slow to trust the line again. What is far too late can't be waited for.
		const double late = off - Offset;
		const double bridged = std::min(late, GyroTuning::MostHeld * .001);
		Late = bridged > Late ? Lerp(Late, bridged, .6) : Late * std::exp(-std::max(arrived - LastArrived, 0.0) / 4.0);
		Worst = std::max(Worst, late);
		LongestGap = First ? LongestGap : std::max(LongestGap, arrived - LastArrived);
		LastArrived = arrived;
		First = false;
		++Came;
	}

	/**
	 * Gives out(sample, turns) all that is due at this moment, the last one only in part. Asked once for every picture. After a long
	 * silence of the line the view neither jumps nor does it all again: what is that old comes without turns, to tell how the phone lies.
	 * In a short one the hand is taken to go on as it did, a little, and what it really did is made up for softly afterwards.
	 */
	template <typename Out>
	void Play(double now, Out&& out)
	{
		const double passed = Clamp(now - LastPlayed, 0.0, .25);
		LastPlayed = now;
		if (End <= 0.0 && Queue.empty())
		{
			return;
		}
		const double most = GyroTuning::MostHeld * .001;
		// Both the bursts and the time between two samples have to be bridged.
		const double due = now - Offset - std::min(Late + Span + Spare, most);
		if (!GyroTuning::Even || Offset > 1e17)
		{
			Head = End;
		}
		else if (std::fabs(due - Head) > .25)
		{
			Head = due;
		}
		else
		{
			// A little faster or slower instead of a jump.
			const double wanted = Head + passed;
			Head = wanted + (due - wanted) * (1.0 - std::exp(-passed / .08));
		}
		Head = std::max({Head, Played, Hurried});
		const double dry = GyroTuning::Even ? Head - End : 0.0, till = std::min(Head, End);
		Guesses = Guesses || (dry > 0.0 && dry < Silence);
		const double old = till - Played > Forgets ? till - Recalls : Played;
		Owed = old > Played ? Vec3{} : Owed;
		Now.clear();
		Vec3 turned;
		double lasts = 0.0;
		while (!Queue.empty() && till > Played)
		{
			Waiting& next = Queue.front();
			const bool turns = Played >= old;
			const double left = next.Ends - Played, takes = std::min(left, till - Played);
			MotionSample part = next.Sample;
			part.DeltaSeconds = takes;
			Played = takes >= left ? next.Ends : Played + takes;
			if (turns)
			{
				Now.push_back(part);
				turned = turned + part.GyroDegPerSec * takes;
				lasts += takes;
			}
			else
			{
				out(part, false);
			}
			if (Played >= next.Ends)
			{
				Queue.pop_front();
			}
		}
		Vec3 more;
		if (Guesses)
		{
			const Vec3 goes = Pace * (passed * Clamp(1.0 - (dry - .05) / .1, 0.0, 1.0));
			Owed = Owed + turned - goes;
			if (lasts > 0.0)
			{
				const bool even = dry <= 0.0 && Length(Owed) < .02;
				const Vec3 pays = Owed * (even ? 1.0 : 1.0 - std::exp(-passed / .06));
				Owed = Owed - pays;
				more = (goes + pays - turned) * (1.0 / lasts);
				Guesses = !even;
			}
			else if (Length(goes) > 0.0)
			{
				out(MotionSample{goes * (1.0 / passed), Weighs, passed}, true);
			}
		}
		for (MotionSample& part : Now)
		{
			part.GyroDegPerSec = part.GyroDegPerSec + more;
			out(part, true);
		}
		// Those without any time in them only tell how it lies.
		while (!Queue.empty() && Queue.front().Ends <= Played)
		{
			out(MotionSample{Queue.front().Sample.GyroDegPerSec, Queue.front().Sample.AccelG, 0.0}, false);
			Queue.pop_front();
		}
	}
	void Reset() { *this = PhoneFlow(); }

	/** For the log and the tuning window: since the last call, how many came, the longest time without one, and the latest one, in ms. */
	struct Report
	{
		int Samples = 0;
		double GapMs = 0.0, LateMs = 0.0, WaitMs = 0.0;
	};
	Report Tell()
	{
		const Report out{Came, LongestGap * 1000.0, Worst * 1000.0, std::min((Late + Span + Spare) * 1000.0, GyroTuning::MostHeld.Now())};
		Came = 0;
		LongestGap = Worst = 0.0;
		return out;
	}

private:
	static constexpr double Spare = .002, Silence = .5, SlotSeconds = 1.0;
	static constexpr double Forgets = .25, Recalls = .05; // seconds
	static constexpr int SlotCount = 5;
	struct Waiting
	{
		MotionSample Sample;
		double Ends = 0.0; // on the phone's clock, which begins at 0
	};
	struct Slot
	{
		long long Number = -1;
		double Least = 1e18;
	};
	std::deque<Waiting> Queue;
	std::vector<MotionSample> Now;
	Vec3 Pace, Weighs, Owed; // the hand's turning speed, how the phone lies, and the turning not shown yet
	std::array<Slot, SlotCount> Slots{};
	double End = 0.0, Head = 0.0, Played = 0.0, Hurried = 0.0;
	double Offset = 1e18, Late = 0.0;
	double Span = .005; // of one sample
	double LastArrived = -1e9, LastPlayed = 0.0;
	double Recent = 1e18, Lately = 1e18, Since = -1e9; // the quickest of the last tenths of a second
	double Worst = 0.0, LongestGap = 0.0;
	int Came = 0;
	bool First = true, Guesses = false;
};
}
