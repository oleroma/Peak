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

// Out of sight

struct HoldFacts
{
	bool Alone = false;   // nobody else is after him
	bool First = false;   // the one who goes, see GoesFirst
	bool HasLine = false; // to the place where the enemy went out of sight
	double Stress = 0.0;
};

/** How long somebody keeps his gun on the place before he goes and looks. While one goes the others stay, or nobody covers him. */
inline double HoldSeconds(const HoldFacts& f, double roll)
{
	const double hold = f.First ? Lerp(0.6, 1.8, roll) : f.Alone ? Lerp(2.5, 7.0, roll) : Lerp(5.0, 9.0, roll);
	return hold * (f.HasLine ? 1.0 : 0.5) + 3.0 * f.Stress;
}

constexpr double EmptyLookSeconds = 0.9;  // out of the corner without anybody to see
constexpr double CoverMemorySeconds = 10.0; // fire for a mate goes where he saw the enemy himself, this long ago at most
constexpr double HelpsAfterSeconds = 0.3; // behind it, when a mate needs him

struct Candidate
{
	double DistanceCm = 0.0;
	double Stress = 0.0;
	bool Hurt = false;
};

/** The nearest who still has his nerve and is whole. Mates are asked at the same time, so the answer must not depend on who asks. */
inline bool GoesFirst(const Candidate& me, const std::vector<Candidate>& mates)
{
	const auto worth = [](const Candidate& c) { return c.DistanceCm * (1.0 + 2.0 * c.Stress) + (c.Hurt ? 1e5 : 0.0); };
	for (const Candidate& mate : mates)
	{
		if (worth(mate) < worth(me))
		{
			return false;
		}
	}
	return !me.Hurt;
}

/** A place somebody has looked at, so many seconds ago. */
struct LookedAt
{
	Vec3 Place;
	double Ago = 0.0;
};
constexpr double LooksAgainSeconds = 28.0; // he may have come back by then

/**
 * Where to look next for somebody who was lost at one node some time ago: a place he can have reached by now, near the one
 * who looks, that nobody has seen lately and no mate is on the way to. -1 when there is none. Roll returns 0 to 1.
 */
template <typename Roll>
int NextPlace(const std::vector<NavNode>& nodes, int lost, double sinceLost, const Vec3& me, const std::vector<LookedAt>& looked, const std::vector<Vec3>& taken, Roll&& roll)
{
	constexpr size_t MostNodes = 90;
	const double reach = Clamp(500.0 + 260.0 * sinceLost, 800.0, 3500.0);
	if (lost < 0 || lost >= static_cast<int>(nodes.size()))
	{
		return -1;
	}
	struct Step { int Node; double Way; };
	std::vector<Step> steps{{lost, 0.0}};
	int best = -1;
	double least = 1e30;
	for (size_t i = 0; i < steps.size(); ++i)
	{
		const Step step = steps[i];
		const NavNode& node = nodes[static_cast<size_t>(step.Node)];
		double cost = Length(node.Position - me) + 0.4 * step.Way + 450.0 * roll();
		cost += Length(node.Position - me) < 160.0 ? 3000.0 : 0.0;
		for (const LookedAt& l : looked)
		{
			cost += Length(l.Place - node.Position) < 230.0 ? 3000.0 * std::max(1.0 - l.Ago / LooksAgainSeconds, 0.0) : 0.0;
		}
		for (const Vec3& t : taken)
		{
			cost += 1800.0 * (1.0 - Ramp(Length(t - node.Position), 250.0, 700.0));
		}
		if (cost < least)
		{
			least = cost;
			best = step.Node;
		}
		for (const int next : node.Links)
		{
			const double way = step.Way + Length(nodes[static_cast<size_t>(next)].Position - node.Position);
			bool known = false;
			for (const Step& s : steps) { known |= s.Node == next; }
			if (!known && way < reach && steps.size() < MostNodes)
			{
				steps.push_back({next, way});
			}
		}
	}
	return best;
}

// His gun is empty

struct ReloadFacts
{
	double DistanceCm = 0.0;
	double Stress = 0.0;
	bool SameFloor = false;
	bool Rounds = false;
	bool Hurt = false;
	bool SomebodyMoves = false;
};

/** Whether hearing him reload is a reason to run at him. Otherwise it is only a good moment to look round the corner. */
inline bool RushesReload(const ReloadFacts& f, double roll)
{
	return f.SameFloor && f.Rounds && !f.Hurt && !f.SomebodyMoves && f.Stress < 0.3 && f.DistanceCm > 300.0 && f.DistanceCm < 1000.0 && roll < 0.5;
}
/** To understand what it was, and to call it out. */
inline double ReloadHeardAfter(double roll) { return Lerp(0.35, 0.7, roll); }
constexpr double ReloadUsefulSeconds = 1.6;
}
