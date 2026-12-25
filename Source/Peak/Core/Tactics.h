// How the crew moves, looks about and works together, and how much light there is on somebody. Pure rules, PeakBot.cpp applies them.
#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

#include "CityLayout.h"
#include "CrewSense.h"
#include "Skyline.h"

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
	/** A fire four times as big shines eight times as strong in PeakEffects.cpp, so it is felt less than three times as far. */
	static double FireReach(double size) { return size <= 90.0 ? std::max(12.0 * size, 620.0) : 1080.0 * std::pow(size / 90.0, 0.65); }

	struct Source
	{
		Vec3 At;
		Vec3 Down; // where a lamp shines. Zero for a fire
		double Reach;
		double Strength;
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
				const LampLook& look = LookOfLamp(city, b.Box.Origin, b.Box.Z);
				Lamps.push_back({b.Box.Origin, -b.Box.Z, look.Sight, look.Strength});
			}
		}
		for (const Fire& fire : city.Fires)
		{
			Fires.push_back({fire.Position + Vec3{0, 0, 0.5 * fire.Size}, {}, FireReach(fire.Size), 1.2});
		}
	}

	/** From 0 in the dark to 1 under a lamp in a room. Under a street lamp it is about 0.6. */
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
				light += s.Strength * cone * (1.0 - distance / s.Reach);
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

/**
 * The light that a lit room throws back at the front of somebody, seen from the eye: walls and floor do that, and the game's
 * lamps do not. As a share of the colour of clothes, for the materials of people. There is none where the rules call it dark,
 * and less far away, so nobody is easier to see than the light at his place says.
 */
inline double FillLight(double light, double distanceCm)
{
	constexpr double Full = 0.6; // about what the walls of a lit office shine with
	return Full * Ramp(light, 0.3, 1.0) * Lerp(1.0, 0.3, Ramp(distanceCm, 400.0, 2000.0));
}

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
	bool EdgeHeld = false;    // a mate keeps his gun on the place where the enemy went out of sight
	bool SomebodyGoes = false;
	bool Hurt = false;
};
constexpr double IdleSeconds = 6.0; // out of sight for this long while a mate holds the edge, a man is of more use elsewhere

/** To go round while a mate has the enemy's attention. One at a time, or nobody holds the front. */
inline bool GoesRound(const FlankFacts& f)
{
	// Somebody who always comes out at one place holds himself there, no mate has to do it.
	const bool stale = f.Looks >= StaleLooks;
	const bool idle = f.EdgeHeld && f.SinceSeen > IdleSeconds;
	return (f.MateBusy || stale || idle) && !f.SomebodyGoes && !f.Hurt && f.SinceSeen > (stale ? 0.4 : 1.2) && f.SinceNews < 12.0 && f.WayToGo > 250.0 && f.PostToEnemy < 2200.0;
}

/** Where an enemy has to look: the level direction from him to the men who fight him. Away from it is his side or his back. */
inline Vec3 FrontOf(const Vec3& enemy, const Vec3& me, const std::vector<Vec3>& mates)
{
	Vec3 sum{0.0, 0.0, 0.0};
	const auto add = [&](const Vec3& man)
	{
		const Vec3 way{man.x - enemy.x, man.y - enemy.y, 0.0};
		const double length = Length(way);
		if (length > 1.0)
		{
			sum = sum + way * (1.0 / length);
		}
	};
	for (const Vec3& mate : mates)
	{
		add(mate);
	}
	if (Length(sum) < 0.3)
	{
		add(me); // nobody else, or they are all around him
	}
	const double length = Length(sum);
	return length > 1e-6 ? sum * (1.0 / length) : Vec3{1.0, 0.0, 0.0};
}

/** Whoever has only just come back is not shot at before he shoots himself. */
inline bool IsSpared(double secondsBack, bool hasFired)
{
	return secondsBack < CrewTuning::FreshStartSeconds && !hasFired;
}

constexpr double SparedAwareness = 0.6; // of 1, how far he can notice them until then

constexpr int FlankTries = 3; // a mate in the way is no reason to turn back

/**
 * A way to the side or the back of an enemy who looks along the front, a level direction of length 1. It keeps out of his
 * sight as well as a map can tell: never nearer to him in front than the start is. Empty when there is none worth walking.
 */
inline std::vector<int> WayRound(const std::vector<NavNode>& nodes, int from, const Vec3& enemy, const Vec3& front)
{
	constexpr double Longest = 4500.0, Nearest = 220.0, Reach = 900.0;
	std::vector<int> path;
	if (from < 0 || from >= static_cast<int>(nodes.size()))
	{
		return path;
	}
	const auto place = [&](int i) -> const Vec3& { return nodes[static_cast<size_t>(i)].Position; };
	const auto ahead = [&](const Vec3& p, double& distance) // 1 right in front of him, -1 at his back
	{
		const Vec3 way{p.x - enemy.x, p.y - enemy.y, 0.0};
		distance = Length(way);
		return distance > 1.0 ? Dot(way, front) / distance : 1.0;
	};
	double begin = 0.0;
	ahead(place(from), begin);
	std::vector<double> cost(nodes.size(), 1e30);
	std::vector<int> previous(nodes.size(), -1);
	using Entry = std::pair<double, int>;
	std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
	cost[static_cast<size_t>(from)] = 0.0;
	open.push({0.0, from});
	while (!open.empty())
	{
		const auto [length, node] = open.top();
		open.pop();
		if (length > cost[static_cast<size_t>(node)])
		{
			continue;
		}
		double distance = 0.0;
		const double facing = ahead(place(node), distance);
		if (node != from && facing < 0.1 && distance < Reach && std::fabs(place(node).z - enemy.z) < 120.0)
		{
			for (int i = node; i >= 0; i = previous[static_cast<size_t>(i)])
			{
				path.push_back(i);
			}
			std::reverse(path.begin(), path.end());
			return path;
		}
		for (const int next : nodes[static_cast<size_t>(node)].Links)
		{
			double there = 0.0;
			const double inView = ahead(place(next), there);
			const double total = length + Length(place(next) - place(node));
			if (total > Longest || (std::fabs(place(next).z - enemy.z) < 200.0 && (there < Nearest || (inView > 0.5 && there < begin * 0.85))))
			{
				continue;
			}
			if (total < cost[static_cast<size_t>(next)])
			{
				cost[static_cast<size_t>(next)] = total;
				previous[static_cast<size_t>(next)] = node;
				open.push({total, next});
			}
		}
	}
	return path;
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
