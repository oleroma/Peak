// The guard of the first corridor: he looks away, then towards the player, and gives a careful person time to pass.
#pragma once

#include "CrewSense.h"

namespace PeakCore
{
class SentryWatch
{
public:
	static constexpr double FirstLookAway = 5.0; // after the player first saw him: to understand, and to get back behind the corner
	static constexpr double LookAway = 7.0;
	static constexpr double Turning = 0.9;
	static constexpr double Watching = 3.5;
	static constexpr double DoubtAt = 0.35;      // he has noticed something and keeps looking
	static constexpr double LoudSteps = 0.25;    // loudness that makes him turn round early

	/** Nothing happens before the player has seen him. */
	void Begin()
	{
		if (!Started)
		{
			Started = true;
			Clock = LookAway - FirstLookAway;
		}
	}

	/** How fast he recognises somebody. Kinder than the rest of the crew, above all to a head at a corner. */
	static double Rate(const Sighting& view)
	{
		return NoticeRate(view, CrewMood::Searching) * (view.Exposed <= 0.56 ? 0.4 : 0.9);
	}

	/** Rate is what he sees this moment, loudness what he hears. */
	void Update(double rate, double loudness, double dt)
	{
		Unseen = rate > 0.0 ? 0.0 : Unseen + dt;
		Doubt = StepAwareness(Doubt, rate, Unseen, dt);
		if (!Started)
		{
			return;
		}
		Heard = loudness > LoudSteps ? Heard + dt : 0.0;
		if (IsLookingAway() && Heard > 0.4)
		{
			Clock = LookAway;
			Heard = 0.0;
		}
		if (IsWatching() && Doubt >= DoubtAt)
		{
			return; // not before he knows what that was
		}
		Clock += dt;
		if (Clock >= LookAway + Watching + 2.0 * Turning)
		{
			Clock = 0.0;
		}
	}

	bool HasBegun() const { return Started; }
	bool IsLookingAway() const { return Clock < LookAway; }
	bool IsWatching() const { return Clock >= LookAway + Turning && Clock < LookAway + Turning + Watching; }
	bool IsDoubting() const { return Doubt >= DoubtAt; }
	bool HasSpotted() const { return Doubt >= 1.0; }

	/** 0 looks away, 1 straight down the corridor. */
	double Turn() const
	{
		const double t = Clock < LookAway + Turning ? (Clock - LookAway) / Turning : 1.0 - (Clock - LookAway - Turning - Watching) / Turning;
		const double c = Clamp(t, 0.0, 1.0);
		return c * c * (3.0 - 2.0 * c);
	}

	/** The lamp on his gun wanders a little, in degrees. */
	double Sweep() const { return 11.0 * std::sin(Clock * 1.7) * Turn(); }

private:
	double Clock = 0.0;
	double Doubt = 0.0;
	double Unseen = 1e9;
	double Heard = 0.0;
	bool Started = false;
};
}
