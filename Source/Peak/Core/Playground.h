// A small place to look at the invaders' movement: stairs up and down, corners, a low wall, and men who go round it for ever. And covers to peek from.
// Lengths in cm, from the middle of its floor. No Unreal here, so the men can be tried out without the game.
#pragma once

#include <deque>
#include <vector>

#include "Motion.h"
#include "Vaults.h"

namespace PeakCore
{
struct PlayBox
{
	Vec3 Low, High;
	double Shade = .3; // how light its paint is
};

/** The next place of a man's round. */
struct PlayPoint
{
	enum class Pace { Walks, Runs, Aims };
	Vec3 At;
	Pace Goes = Pace::Runs; // on the way there
	double Rests = 0.0;     // seconds that he stands there
	bool Over = false;      // the low wall is on the way there
};

struct PlayWish
{
	Vec3 Move; // in the world, a share of the full speed
	bool Runs = false, Aims = false, Alert = false, Climbs = false;
	double YawDeg = 0.0, PitchDeg = 0.0;
};

namespace Playground
{
constexpr double StepHigh = 18.0, StepDeep = 28.0, Deck = 180.0; // as in the towers
constexpr double Wide = 1900.0, Long = 1500.0;                    // half of the floor
constexpr Vec3 Start{-250, 0, 0};                                 // of the player, who looks along x at the stairs

/** The low wall, along the way of whoever runs round there. */
inline LowWall Wall() { return {{-700, -1000, 0}, {1, 0, 0}, 80.0, 0.0}; }

/** The four posts in the first row, from their middle. The first is a little wider than somebody who stands behind it, so a lean alone shows either side. */
struct PlayPost { double Y, Wide; };
inline constexpr PlayPost Posts[] = {{640, 75}, {880, 60}, {1130, 90}, {1360, 40}};
constexpr double CoverAt = 560.0; // the side of all covers that one stands at, looking along x

/** Things to hide behind and boards to shoot at, on both sides of the stairs and off everybody's round. */
inline std::vector<PlayBox> Covers()
{
	std::vector<PlayBox> out;
	const auto stands = [&](double x, double deep, double fromY, double toY, double low, double high, double shade) { out.push_back({{x, fromY, low}, {x + deep, toY, high}, shade}); };
	for (const PlayPost& post : Posts)
	{
		stands(CoverAt, 40, post.Y - post.Wide * .5, post.Y + post.Wide * .5, 0, 230, .5);
	}
	// To go on to from there: up to the waist, up to the chest, and a wall that is broken off in steps.
	stands(1050, 30, 620, 820, 0, 100, .42);
	stands(1050, 60, 930, 1050, 0, 130, .46);
	stands(1050, 25, 1180, 1250, 0, 90, .42);
	stands(1050, 25, 1250, 1320, 0, 135, .42);
	stands(1050, 25, 1320, 1400, 0, 190, .42);
	// On the other side a wall with a door and a window.
	stands(CoverAt, 20, -680, -600, 0, 280, .45);
	stands(CoverAt, 20, -770, -680, 210, 280, .45);
	stands(CoverAt, 20, -870, -770, 0, 280, .45);
	stands(CoverAt, 20, -990, -870, 0, 100, .45);
	stands(CoverAt, 20, -990, -870, 210, 280, .45);
	stands(CoverAt, 20, -1060, -990, 0, 280, .45);
	// As high as a car: the bonnet and the roof.
	stands(CoverAt, 170, -1270, -1150, 0, 95, .36);
	stands(CoverAt, 170, -1420, -1270, 0, 145, .36);
	// Boards as big as a man.
	for (const Vec3 at : {Vec3{1700, 620, 0}, Vec3{1700, 900, 0}, Vec3{1700, 1180, 0}, Vec3{1700, 1400, 0}, Vec3{1400, 760, 0}, Vec3{1700, -640, 0}, Vec3{1700, -920, 0}, Vec3{1700, -1180, 0}, Vec3{1700, -1400, 0}, Vec3{1300, -1050, 0}})
	{
		stands(at.x, 5, at.y - 23, at.y + 23, 0, 150, .8);
		stands(at.x, 5, at.y - 9, at.y + 9, 150, 178, .8);
	}
	return out;
}

inline std::vector<PlayBox> Boxes()
{
	std::vector<PlayBox> out;
	out.push_back({{-Wide, -Long, -40}, {Wide, Long, 0}, .22});
	// A stair up and one down again, with a deck between them.
	for (int step = 0; step < 10; ++step)
	{
		const double x = 400.0 + step * StepDeep, top = (step + 1) * StepHigh, shade = step % 2 == 0 ? .42 : .34;
		out.push_back({{x, -420, 0}, {x + StepDeep, -180, top}, shade});
		out.push_back({{x, 180, 0}, {x + StepDeep, 420, top}, shade});
	}
	out.push_back({{680, -420, 0}, {1000, 420, Deck}, .3});
	out.push_back({{680, -430, 0}, {1000, -420, Deck + 105}, .5});
	out.push_back({{680, 420, 0}, {1000, 430, Deck + 105}, .5});
	out.push_back({{1000, -430, 0}, {1010, 430, Deck + 105}, .5});
	out.push_back({{680, -180, Deck}, {690, 180, Deck + 105}, .5});
	// Corners as in rooms.
	out.push_back({{-1250, 700, 0}, {-650, 720, 280}, .45});
	out.push_back({{-650, 700, 0}, {-630, 1150, 280}, .45});
	out.push_back({{-1250, 720, 0}, {-1230, 1150, 280}, .45});
	// The low wall, and what stands beside it.
	const LowWall wall = Wall();
	out.push_back({{wall.Middle.x - 15, -1150, 0}, {wall.Middle.x + 15, -850, wall.High}, .5});
	const std::vector<PlayBox> covers = Covers();
	out.insert(out.end(), covers.begin(), covers.end());
	// Nobody falls off.
	out.push_back({{-Wide - 20, -Long - 20, -40}, {-Wide, Long + 20, 130}, .16});
	out.push_back({{Wide, -Long - 20, -40}, {Wide + 20, Long + 20, 130}, .16});
	out.push_back({{-Wide, -Long - 20, -40}, {Wide, -Long, 130}, .16});
	out.push_back({{-Wide, Long, -40}, {Wide, Long + 20, 130}, .16});
	return out;
}

/** Three men who do always the same. Each begins at his last place. */
inline std::vector<std::vector<PlayPoint>> Rounds()
{
	using enum PlayPoint::Pace;
	return {
		// Up the one stair and down the other: at a run, then the other way round at a walk with the gun up.
		{{{200, -300, 0}, Runs}, {{820, -300, Deck}, Runs}, {{820, 300, Deck}, Runs}, {{200, 300, 0}, Runs}, {{100, 300, 0}, Walks, 1.2},
			{{820, 300, Deck}, Aims}, {{820, -300, Deck}, Aims, .8}, {{200, -300, 0}, Aims}, {{100, -300, 0}, Walks, .8}, {{100, 300, 0}, Runs},
			{{820, 300, Deck}, Runs}, {{820, -300, Deck}, Runs}, {{200, -300, 0}, Runs}, {{100, -300, 0}, Runs, 1.0}},
		// Over the low wall and round it.
		{{{-1050, -1000, 0}, Runs}, {{-350, -1000, 0}, Runs, 0.0, true}, {{0, -1000, 0}, Runs}, {{0, -650, 0}, Runs}, {{-1200, -650, 0}, Runs}, {{-1200, -1000, 0}, Runs, .8}},
		// Round the corners of a room: on his round, at a run, and with the gun up.
		{{{-1350, 600, 0}, Walks}, {{-530, 600, 0}, Walks, 1.5}, {{-530, 1250, 0}, Walks}, {{-1350, 1250, 0}, Walks, 1.0}, {{-1350, 600, 0}, Runs}, {{-530, 600, 0}, Runs},
			{{-530, 1250, 0}, Runs}, {{-1350, 1250, 0}, Runs, 1.0}, {{-1350, 600, 0}, Aims}, {{-530, 600, 0}, Aims, 1.0}, {{-530, 1250, 0}, Aims}, {{-1350, 1250, 0}, Aims, 1.0}}};
}
}

/** Takes somebody from place to place as APeakBot walks: slower before a corner and before a place where he stops. */
class PlayRunner
{
public:
	explicit PlayRunner(std::vector<PlayPoint> round = {}) : Round(std::move(round)) {}

	bool Empty() const { return Round.empty(); }
	/** Climbing says that he is on his way over the wall already. */
	PlayWish Update(const Vec3& feet, double yawDeg, bool climbing, double dt)
	{
		PlayWish out;
		out.YawDeg = Yaw;
		if (Round.empty())
		{
			return out;
		}
		const PlayPoint* to = &Round[Next];
		if (Waits > 0.0)
		{
			Waits -= dt;
			out.Alert = out.Aims = to->Goes == PlayPoint::Pace::Aims;
			return out;
		}
		// A place counts when he is there, but not one that is a storey higher.
		if (std::hypot(to->At.x - feet.x, to->At.y - feet.y) < GuardLegs::TurnsOff && std::fabs(to->At.z - feet.z) < 60.0)
		{
			Waits = to->Rests;
			Next = (Next + 1) % Round.size();
			to = &Round[Next];
		}
		const bool runs = to->Goes == PlayPoint::Pace::Runs;
		const double full = runs ? GuardLegs::Run : GuardLegs::Walk;
		out.Runs = runs;
		out.Aims = to->Goes == PlayPoint::Pace::Aims;
		out.Alert = to->Goes != PlayPoint::Pace::Walks;
		double most = 1e4, left = -GuardLegs::TurnsOff;
		Vec3 from = Level(feet);
		for (size_t i = Next, seen = 0; seen < 3; ++seen)
		{
			const size_t after = (i + 1) % Round.size();
			const Vec3 leg = Level(Round[i].At) - from, then = Level(Round[after].At) - Level(Round[i].At);
			left += Length(leg);
			const bool stops = Round[i].Rests > 0.0;
			const double turns = std::acos(Clamp(Dot(Normalized(leg), Normalized(then)), -1.0, 1.0)) * RadToDeg;
			most = std::min(most, GuardLegs::Before(left, stops ? GuardLegs::Before(GuardLegs::TurnsOff, 0.0) : GuardLegs::RoundCorner(turns)));
			if (stops)
			{
				break;
			}
			from = Level(Round[i].At);
			i = after;
		}
		const Vec3 gap = Level(to->At) - Level(feet), way = Normalized(gap, {1, 0, 0});
		Yaw = std::atan2(way.y, way.x) * RadToDeg;
		out.YawDeg = Yaw;
		const double far = Length(gap), climbs = to->At.z - feet.z;
		out.PitchDeg = far > 60.0 && std::fabs(climbs) > .25 * far ? std::atan2(climbs, far) * RadToDeg : 0.0;
		// From standing he turns first.
		const bool turned = std::fabs(std::remainder(Yaw - yawDeg, 360.0)) < 50.0 || Goes;
		Goes = turned;
		out.Move = turned ? way * std::min(runs ? .8 : .5, most / full) : Vec3{};
		if (to->Over)
		{
			const LowWall wall = Playground::Wall();
			const double before = Dot(wall.Middle - (feet - Vec3{0, 0, feet.z}), wall.Way);
			out.Climbs = !climbing && before < Vaulting::Run && before > Vaulting::Least;
		}
		Goes = Goes && Waits <= 0.0;
		return out;
	}

private:
	static Vec3 Level(const Vec3& v) { return {v.x, v.y, 0}; }
	std::vector<PlayPoint> Round;
	size_t Next = 0;
	double Waits = .5, Yaw = 0.0;
	bool Goes = false;
};

/** Goes after somebody in his own footsteps, so he finds every stair that the other one took. */
class PlayFollower
{
public:
	static constexpr double Keeps = 260.0, Hurries = 620.0;

	PlayWish Update(const Vec3& feet, const Vec3& him, double yawDeg)
	{
		if (Trail.empty() || Length(him - Trail.back()) > 45.0)
		{
			Trail.push_back(him);
		}
		while (Trail.size() > 1 && std::hypot(Trail.front().x - feet.x, Trail.front().y - feet.y) < 55.0 && std::fabs(Trail.front().z - feet.z) < 90.0)
		{
			Trail.pop_front();
		}
		// He cuts the corner where the other one went to and fro.
		for (size_t i = Trail.size(); i-- > 1;)
		{
			if (std::hypot(Trail[i].x - feet.x, Trail[i].y - feet.y) < 90.0 && std::fabs(Trail[i].z - feet.z) < 30.0)
			{
				Trail.erase(Trail.begin(), Trail.begin() + static_cast<std::ptrdiff_t>(i));
				break;
			}
		}
		const double far = Length(him - feet);
		Runs = far > Hurries || (Runs && far > Keeps + 140.0);
		Goes = far > Keeps + 90.0 || (Goes && far > Keeps);
		PlayWish out;
		out.Alert = true;
		const Vec3 gap{him.x - feet.x, him.y - feet.y, 0}, step{Trail.front().x - feet.x, Trail.front().y - feet.y, 0}, way = Normalized(step, {1, 0, 0});
		const Vec3 looks = Goes ? way : Normalized(gap, {1, 0, 0});
		out.YawDeg = std::atan2(looks.y, looks.x) * RadToDeg;
		out.Aims = !Goes;
		out.PitchDeg = Goes ? 0.0 : Clamp(std::atan2(him.z - feet.z, std::max(Length(gap), 60.0)) * RadToDeg, -50.0, 50.0);
		out.Runs = Goes && Runs;
		if (Goes && std::fabs(std::remainder(out.YawDeg - yawDeg, 360.0)) < 100.0)
		{
			// Slower before a corner, or he would be carried past it.
			double most = 1e4, left = 0.0;
			Vec3 from{feet.x, feet.y, 0};
			for (size_t i = 0; i + 4 < Trail.size() && left < 400.0; i += 2)
			{
				const Vec3 at{Trail[i].x, Trail[i].y, 0}, then{Trail[i + 4].x, Trail[i + 4].y, 0};
				left += Length(at - from);
				const double turns = std::acos(Clamp(Dot(way, Normalized(then - at, way)), -1.0, 1.0)) * RadToDeg;
				most = std::min(most, GuardLegs::Before(left - 50.0, GuardLegs::RoundCorner(std::min(turns, 120.0))));
				from = at;
			}
			out.Move = way * std::min(Runs ? .8 : .5, most / (Runs ? GuardLegs::Run : GuardLegs::Walk));
		}
		return out;
	}
	void Lose() { Trail.clear(); }

private:
	std::deque<Vec3> Trail;
	bool Runs = false, Goes = false;
};
}
