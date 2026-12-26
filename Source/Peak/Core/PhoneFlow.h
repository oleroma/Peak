// Plays the phone's motion as evenly as the hand made it. Radio brings the samples in bursts: nothing for three pictures, then all of
// it in one, and a view that is turned by whatever has just come stands still and jumps. The samples know when they were measured, so
// they are played by that clock, as late as the latest of them usually are and no later. Over a good line that is next to nothing.
#pragma once

#include <algorithm>
#include <array>
#include <deque>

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
			First = true;
		}
		Span += sample.DeltaSeconds > 0.0 ? (std::min(sample.DeltaSeconds, .03) - Span) * .1 : 0.0;
		End += std::max(sample.DeltaSeconds, 0.0);
		Queue.push_back({sample, End});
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
		const double late = off - Offset;
		// Quick to wait longer, slow to trust the line again.
		Late = late > Late ? Lerp(Late, late, .6) : Late * std::exp(-std::max(arrived - LastArrived, 0.0) / 4.0);
		Worst = std::max(Worst, late);
		LongestGap = First ? LongestGap : std::max(LongestGap, arrived - LastArrived);
		LastArrived = arrived;
		First = false;
		++Came;
	}

	/** Gives out(sample) all that is due at this moment, the last one only in part. Asked once for every picture. */
	template <typename Out>
	void Play(double now, Out&& out)
	{
		const double passed = Clamp(now - LastPlayed, 0.0, .25);
		LastPlayed = now;
		if (Queue.empty() && Head >= End)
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
		Head = std::min(std::max({Head, Played, Hurried}), End);
		while (!Queue.empty() && Head > Played)
		{
			Waiting& next = Queue.front();
			const double left = next.Ends - Played, takes = std::min(left, Head - Played);
			MotionSample part = next.Sample;
			part.DeltaSeconds = takes;
			Played = takes >= left ? next.Ends : Played + takes;
			out(part);
			if (Played >= next.Ends)
			{
				Queue.pop_front();
			}
		}
		// Those without any time in them only tell how it lies.
		while (!Queue.empty() && Queue.front().Ends <= Played)
		{
			out(MotionSample{Queue.front().Sample.GyroDegPerSec, Queue.front().Sample.AccelG, 0.0});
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
	std::array<Slot, SlotCount> Slots{};
	double End = 0.0, Head = 0.0, Played = 0.0, Hurried = 0.0;
	double Offset = 1e18, Late = 0.0;
	double Span = .005; // of one sample
	double LastArrived = -1e9, LastPlayed = 0.0;
	double Worst = 0.0, LongestGap = 0.0;
	int Came = 0;
	bool First = true;
};
}
