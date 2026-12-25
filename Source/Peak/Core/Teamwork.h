// What fear does to the crew, and how they share the work of a fight and of a search. Pure rules, PeakBot.cpp applies them.
#pragma once

#include <vector>

#include "CityLayout.h"
#include "PeakMath.h"

namespace PeakCore
{
/**
 * Bullets close by, wounds and fallen mates keep a head down. Everything it does grows smoothly from 0 to 1. How soon
 * somebody is shot who shows himself is not touched: that is a matter of what is seen of him and for how long.
 */
class Nerve
{
public:
	static constexpr double CrackCm = 160.0; // a bullet that passes farther away than this frightens nobody

	double Stress() const { return Level; }

	/** A bullet passes the head or strikes something beside it. */
	void Passes(double missCm)
	{
		Add(0.10 + 0.22 * (1.0 - Clamp(missCm / CrackCm, 0.0, 1.0)));
	}
	void IsHit() { Add(0.55); }
	void MateFalls(double distanceCm) { Add(Lerp(0.5, 0.2, Ramp(distanceCm, 300.0, 1500.0))); }

	/** Behind something that stops bullets it comes back quickly. */
	void Step(double dt, bool covered) { Level *= std::exp(-dt / (covered ? 3.0 : 7.0)); }

	/** Keeps low for a moment. */
	bool Ducks() const { return Level > 0.55; }
	/** Goes somewhere else, unless a corner already covers him. */
	bool WantsCover() const { return Level > 0.35; }
	/** Has the courage to leave it again. */
	bool IsSteady() const { return Level < 0.25; }

	/** Behind the corner he stays longer, out of it shorter. */
	double Rest() const { return 1.0 + 0.9 * Level; }
	double Stay() const { return 1.0 - 0.35 * Level; }
	/** The hands shake. */
	double Wander() const { return 1.0 + 0.5 * Level; }

private:
	void Add(double fright) { Level += fright * (1.0 - Level); } // the tenth bullet frightens less than the first
	double Level = 0.0;
};

/** A calm man who suddenly has somebody in front of him needs longer than one who searches with the gun raised. */
inline double CaughtOut(bool calm) { return calm ? 1.25 : 1.0; }

/**
 * What it costs a waiting gun when somebody comes out where it does not point: danger that has to be made up first.
 * The other side of a door, or low instead of high, is worth something, and more the farther off it is.
 */
inline double WrongPlace(double offAimDeg) { return 0.55 * Ramp(offAimDeg, 1.5, 14.0); }

/** Nobody pulls the trigger in the same instant as his neighbour. */
constexpr double ApartSeconds = 0.18;

/** True when a step would lead through the line on which a mate is shooting. All level, in cm. */
inline bool CrossesFire(const Vec3& from, const Vec3& way, double reach, const Vec3& muzzle, const Vec3& target)
{
	const Vec3 line{target.x - muzzle.x, target.y - muzzle.y, 0.0};
	const double length = Length(line);
	if (length < 1.0)
	{
		return false;
	}
	const Vec3 along = line * (1.0 / length), across{-along.y, along.x, 0.0};
	const auto side = [&](const Vec3& p) { return (p.x - muzzle.x) * across.x + (p.y - muzzle.y) * across.y; };
	const auto depth = [&](const Vec3& p) { return (p.x - muzzle.x) * along.x + (p.y - muzzle.y) * along.y; };
	constexpr double Wide = 55.0;
	const Vec3 to = from + way * reach;
	const double here = side(from), there = side(to);
	if (std::fabs(here) < Wide || depth(from) < 40.0 || depth(from) > length + 300.0)
	{
		return false; // in it already: out again is the best he can do
	}
	return std::fabs(there) < Wide || here * there < 0.0;
}
}
