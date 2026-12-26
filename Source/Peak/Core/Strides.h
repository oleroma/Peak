// How people run and walk: whole strides, one for each speed, for Core/Gait.h to follow. They come from a model that learned to
// move from recordings of people, see Assets/manifest/motion.json, and not from rules somebody made up. Where the feet
// land and leave the ground, how the heel comes up behind and the knee drives forward, how hips and shoulders turn against each
// other and the head rises and sinks. Tools/assets/motion/strides.py writes the numbers into StrideData.h.
#pragma once

#include <iterator>

#include "MotionBank.h"

namespace PeakCore
{
/** One stride straight ahead. Its second half is the first one mirrored, so only the right leg is kept. */
struct RecordedStride
{
	static constexpr int Phases = 24, Stands = 8, Swings = 20;

	double Speed, Length; // cm/s, and cm from one landing of a foot to its next
	double Duty;          // the share of it that a foot stands
	double Lands;         // cm ahead of the hips where a foot comes down
	double Aside, Yaw;    // cm beside the middle, and degrees that the toes point outwards, of a foot that stands
	float Trunk[Phases][12];  // from the landing of the right foot on: neck x y z, then yaw, bow and roll of chest, hips and head
	float Stand[Stands + 1][1]; // the pitch of a foot from landing to leaving, positive with the heel up
	float Swing[Swings + 1][5]; // from leaving to landing: share of the way, cm aside, cm that the ankle is up, yaw and pitch
};
}

#include "StrideData.h"

namespace PeakCore
{
class RecordedStrides
{
public:
	/** The share of a stride at this speed that a foot stands. */
	static double Duty(double speed)
	{
		const Pair at = Near(speed);
		return Lerp(at.A->Duty, at.B->Duty, at.T);
	}
	static double Slowest() { return Recorded[0].Speed; }

	/**
	 * What somebody who goes straight ahead does in this moment, with x along the way. Cycle runs from 0 to 1: the right foot
	 * lands at 0, the left one halfway. Length is how far a stride goes here, which need not be as far as the recorded one.
	 */
	static MotionFrame At(double speed, double length, double cycle)
	{
		const Pair at = Near(speed);
		const RecordedStride &a = *at.A, &b = *at.B;
		const double t = at.T, duty = Lerp(a.Duty, b.Duty, t);
		MotionFrame out;
		double v[12];
		for (int i = 0; i < 12; ++i)
		{
			v[i] = Lerp(Round(a, i, cycle), Round(b, i, cycle), t);
		}
		out.Going = {speed, 0, 0};
		out.Neck = {v[0], v[1], v[2]};
		out.Chest = {v[3], v[4], v[5]};
		out.Hips = {v[6], v[7], v[8]};
		out.Head = {v[9], v[10], v[11]};
		const double lands = Lerp(a.Lands / a.Length, b.Lands / b.Length, t) * length;
		for (int i = 0; i < 2; ++i)
		{
			MotionFrame::Foot& foot = out.Feet[i];
			const double s = i == 0 ? -1.0 : 1.0, phase = i == 0 ? cycle + .5 : cycle, share = phase - std::floor(phase);
			if (share < duty)
			{
				foot.At = {lands - share * length, s * Lerp(a.Aside, b.Aside, t), 0};
				foot.Yaw = s * Lerp(a.Yaw, b.Yaw, t);
				foot.Pitch = Lerp(Along(a.Stand, share / duty, 0), Along(b.Stand, share / duty, 0), t);
				foot.Done = foot.Stands = 1.0;
				continue;
			}
			const double done = (share - duty) / (1.0 - duty);
			double w[5];
			for (int k = 0; k < 5; ++k)
			{
				w[k] = Lerp(Along(a.Swing, done, k), Along(b.Swing, done, k), t);
			}
			// The sole hangs from the ankle, as in Gait::SoleAt.
			const double tip = w[4] * DegToRad, sole = w[2] + 8.0 - 8.0 * std::cos(tip) - (tip > 0.0 ? 15.0 : -5.0) * std::sin(tip);
			foot.At = {lands - duty * length * (1.0 - w[0]), s * w[1], std::max(sole, 0.0)};
			foot.Yaw = s * w[3];
			foot.Pitch = w[4];
			foot.Done = done;
			foot.Stands = 0.0;
		}
		return out;
	}

private:
	struct Pair
	{
		const RecordedStride *A, *B;
		double T;
	};
	static Pair Near(double speed)
	{
		constexpr int Count = static_cast<int>(std::size(Recorded));
		int i = 1;
		while (i < Count - 1 && speed > Recorded[i].Speed)
		{
			++i;
		}
		// Slow at both ends, so that nothing in the body jolts when somebody who gets faster or slower goes from one pair to the next.
		const double t = Ramp(speed, Recorded[i - 1].Speed, Recorded[i].Speed);
		return {&Recorded[i - 1], &Recorded[i], t * t * (3.0 - 2.0 * t)};
	}
	/** A smooth line through the points. */
	static double Curve(double before, double from, double to, double after, double t)
	{
		return from + .5 * t * (to - before + t * (2.0 * before - 5.0 * from + 4.0 * to - after + t * (3.0 * (from - to) + after - before)));
	}
	static double Round(const RecordedStride& stride, int column, double cycle)
	{
		constexpr int N = RecordedStride::Phases;
		const double at = (cycle - std::floor(cycle)) * N;
		const int i = std::min(static_cast<int>(at), N - 1);
		const auto row = [&](int k) { return static_cast<double>(stride.Trunk[(i + k + N) % N][column]); };
		return Curve(row(-1), row(0), row(1), row(2), at - i);
	}
	template <size_t Rows, size_t Wide>
	static double Along(const float (&numbers)[Rows][Wide], double share, int column)
	{
		constexpr int Last = static_cast<int>(Rows) - 1;
		const double at = Clamp(share, 0.0, 1.0) * Last;
		const int i = std::min(static_cast<int>(at), Last - 1);
		const auto row = [&](int k) { return static_cast<double>(numbers[std::min(std::max(k, 0), Last)][column]); };
		return Curve(row(i - 1), row(i), row(i + 1), row(i + 2), at - i);
	}
};
}
