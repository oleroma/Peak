// How the crew moves, looks about and works together, and how much light there is on somebody. Pure rules, PeakBot.cpp applies them.
#pragma once

#include <vector>

#include "CityLayout.h"
#include "CrewSense.h"

namespace PeakCore
{
namespace CrewTuning
{
constexpr double FreshStartSeconds = 6.0; // after coming back nobody walks up to the player, and steps are not heard
}

// Light

/** Lamps and fires as the game draws them: lamps shine through walls there too, so no lines of sight are needed. */
class LightField
{
public:
	static constexpr double Moonlight = 0.12;
	static constexpr double LampReach = 430.0;
	static constexpr double FireReach = 12.0; // times its size

	struct Source
	{
		Vec3 At;
		Vec3 Down; // where a lamp shines. Zero for a fire
		double Reach;
	};
	std::vector<Source> Lamps, Fires;

	void Build(const CityLayout& city)
	{
		Lamps.clear();
		Fires.clear();
		for (const Block& b : city.Blocks)
		{
			// Only flat ones hang from a ceiling and give light, windows and small bulbs just glow.
			if ((b.Material == Surface::Light || b.Material == Surface::WarmLight) && b.When != Moment::Before
				&& b.Half.z <= 7.5 && std::min(b.Half.x, b.Half.y) >= 12.5)
			{
				Lamps.push_back({b.Box.Origin, -b.Box.Z, LampReach});
			}
		}
		for (const Fire& fire : city.Fires)
		{
			Fires.push_back({fire.Position + Vec3{0, 0, 0.5 * fire.Size}, {}, FireReach * fire.Size});
		}
	}

	/** From 0 in the dark to 1 under a lamp. */
	double At(const Vec3& spot) const
	{
		double light = Moonlight;
		for (const std::vector<Source>* list : {&Lamps, &Fires})
		{
			for (const Source& s : *list)
			{
				const Vec3 way = spot - s.At;
				const double squared = Dot(way, way);
				if (squared >= s.Reach * s.Reach)
				{
					continue;
				}
				const double distance = std::sqrt(squared);
				const bool lamp = list == &Lamps;
				const double cone = lamp ? Ramp(Dot(way, s.Down) / std::max(distance, 1.0), 0.24, 0.6) : 1.0;
				light += (lamp ? 1.6 : 1.2) * cone * (1.0 - distance / s.Reach);
			}
		}
		return std::min(light, 1.0);
	}

	/** The fire that somebody stands in front of, seen from this eye, or -1. Whether it can be seen is another question. */
	int FireBehind(const Vec3& eye, const Vec3& body) const
	{
		constexpr double Within = 0.97; // cosine, 14 degrees
		const Vec3 way = body - eye;
		const double distance = Length(way);
		for (size_t i = 0; i < Fires.size(); ++i)
		{
			const Vec3 to = Fires[i].At - eye;
			const double beyond = Length(to);
			if (beyond > distance && beyond < distance + 1500.0 && Dot(to, way) > Within * beyond * distance)
			{
				return static_cast<int>(i);
			}
		}
		return -1;
	}
};

// Turning and standing

/**
 * Turns a head like a head: it has to get going and slows down before it is there. Left is the way still to go,
 * in degrees, returns this frame's step. Two numbers, so that a slanted turn is a straight line.
 */
struct HeadTurn
{
	double RateX = 0.0, RateY = 0.0; // degrees per second

	void Stop() { RateX = RateY = 0.0; }

	void Step(double leftX, double leftY, double topSpeed, double acceleration, double dt, double& stepX, double& stepY)
	{
		stepX = stepY = 0.0;
		if (dt <= 0.0)
		{
			return;
		}
		const double left = std::hypot(leftX, leftY);
		// Braking begins early enough to stop in time. Close by it follows softly, as an eye follows a moving thing.
		const double speed = std::min({topSpeed, 11.0 * left, std::sqrt(1.4 * acceleration * left), left / dt});
		const double wantX = left > 1e-6 ? leftX / left * speed : 0.0, wantY = left > 1e-6 ? leftY / left * speed : 0.0;
		const double changeX = wantX - RateX, changeY = wantY - RateY, change = std::hypot(changeX, changeY);
		const double share = change > acceleration * dt ? acceleration * dt / change : 1.0;
		RateX += changeX * share;
		RateY += changeY * share;
		stepX = RateX * dt;
		stepY = RateY * dt;
	}
};

struct Glance { double YawDeg, Seconds; };

/** Where somebody looks next, off the middle, and for how long. People look at a thing and then at another, they do not swing like a fan. */
inline Glance NextGlance(CrewMood mood, bool walking, double rollSide, double rollSeconds)
{
	const double side = 2.0 * rollSide - 1.0;
	if (std::fabs(side) < (walking ? 0.45 : 0.25))
	{
		return {0.0, Lerp(1.0, walking ? 3.0 : 3.8, rollSeconds)}; // straight ahead, most of all while walking
	}
	const double widest = walking ? 32.0 : IsCalm(mood) ? 62.0 : 85.0;
	return {side * widest, IsCalm(mood) ? Lerp(0.8, walking ? 1.5 : 2.8, rollSeconds) : Lerp(0.45, 1.1, rollSeconds)};
}

// Together

/** Someone walks behind a mate instead of into him, and never for ever. Along and aside are where the mate is, in cm. */
inline bool WaitsForMate(double along, double aside, double mateSpeedAlong, double gap, double waited)
{
	return along > 0.0 && along < gap && std::fabs(aside) < 70.0 && mateSpeedAlong > -40.0 && waited < 1.5;
}

constexpr int StaleLooks = 3; // from this look at one place on it gets an answer, however short the looks are

struct FlankFacts
{
	int Looks = 0;            // how often the enemy came out at the same place
	double SinceSeen = 1e9;   // by this man
	double SinceNews = 1e9;
	double WayToGo = 0.0;     // straight, to the other side
	double PostToEnemy = 1e9; // the way round was planned for an enemy at this place
	bool MateBusy = false;    // he sees the enemy or was just hit
	bool SomebodyGoes = false;
	bool Hurt = false;
};

/** To go round while a mate has the enemy's attention. One at a time, or nobody holds the front. */
inline bool GoesRound(const FlankFacts& f)
{
	// Somebody who always comes out at one place holds himself there, no mate has to do it.
	const bool stale = f.Looks >= StaleLooks;
	return (f.MateBusy || stale) && !f.SomebodyGoes && !f.Hurt && f.SinceSeen > (stale ? 0.4 : 1.2) && f.SinceNews < 12.0 && f.WayToGo > 250.0 && f.PostToEnemy < 2200.0;
}

/** Fire that keeps a head down while a mate moves. It goes over the place, not into it: somebody who stays there or peeks shortly is not hit by chance. */
constexpr double SuppressHeight = 215.0; // above the floor
inline bool KeepsHeadsDown(double sinceSeen, int rounds, int magazine, bool mateMoves)
{
	return mateMoves && sinceSeen > 0.7 && sinceSeen < 7.0 && rounds * 5 > magazine * 2; // the rest is for himself
}

// The same place again

enum class CornerAnswer : uint8_t
{
	Wait,
	EdgeFire, // at the edge itself, where the next look will be
	GoRound,
	Push      // walks up to it with the gun raised
};

struct CornerFacts
{
	int Looks = 0;          // at the same place, this one included
	double SinceSeen = 0.0; // since anything of the enemy was in view
	double DistanceCm = 0.0;
	bool Rounds = false;    // enough of them
	bool CanGoRound = false;
	bool SameFloor = false;
	bool SomebodyMoves = false;
	bool Hurt = false;
};

/** Asked once after every look. The first two cost nothing but danger, then the place itself is no longer safe. */
inline CornerAnswer AnswerCorner(const CornerFacts& f, double roll)
{
	// Normally he waits a moment whether it goes on. Somebody who never stays in for that long gets it at once.
	const double pause = f.Looks > StaleLooks ? CrewTuning::HiddenLeast : 0.4;
	if (f.Looks < StaleLooks || f.SinceSeen < pause || !f.Rounds)
	{
		return CornerAnswer::Wait;
	}
	const double moves = f.Looks == StaleLooks ? 0.4 : 0.65;
	if (roll < moves && !f.SomebodyMoves && !f.Hurt)
	{
		const bool canPush = f.SameFloor && f.DistanceCm > 300.0 && f.DistanceCm < 2500.0;
		if (f.CanGoRound && (roll < 0.6 * moves || !canPush))
		{
			return CornerAnswer::GoRound;
		}
		if (canPush)
		{
			return CornerAnswer::Push;
		}
	}
	return CornerAnswer::EdgeFire;
}

/** When the fire at the edge begins and how long it goes on. Never the same, so that nobody can count along. */
inline double EdgeFireDelay(double roll) { return Lerp(0.0, 0.7, roll); }
inline double EdgeFireSeconds(double roll) { return Lerp(0.9, 1.8, roll); }
constexpr double PushSeconds = 6.0;

// The corner

/** Behind the corner between two looks. Mostly short, sometimes long, so that nobody can count along. */
inline double PeekRest(double rollKind, double roll, bool rattled)
{
	return (rollKind < 0.75 ? Lerp(0.5, 1.5, roll) : Lerp(1.5, 3.2, roll)) * (rattled ? 1.4 : 1.0);
}

inline double PeekStay(double roll) { return Lerp(1.0, 2.4, roll); }
}
