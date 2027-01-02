// How the player's eye goes over uneven ground. The hips of a walker are carried by the foot behind and the foot ahead, so they
// follow the middle of the ground between the two: they rise before the first step of a stair and are level again on its last one.
// So the eye follows the ground as it is for a step ahead and a step behind, and not the jumps of the capsule under it.
// Nothing here knows what a stair is. Kerbs, rubble, ramps and tilted floors are all the same. Centimetres, seconds.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "Motion.h"

namespace PeakCore
{
namespace Pace
{
inline Tuned Uphill{"Movement", "Stairs take, up", 0.10, 0.0, 0.5, 0.02, "x", "Share of the speed that a stair costs at a walk. A sprint loses 2.5 times as much."};
inline Tuned Downhill{"Movement", "Stairs take, down", 0.05, 0.0, 0.5, 0.02, "x", "The same on the way down."};

/** What is left of the speed on a slope. Rise is cm up for each cm ahead, a stair in the towers has 0.64. */
inline double OnSlope(double rise, double speed)
{
	const double steep = Clamp(std::fabs(rise) / 0.64, 0.0, 1.3), runs = Lerp(1.0, 2.5, Ramp(speed, Jog, Sprint));
	return 1.0 - steep * runs * (rise > 0.0 ? Uphill : Downhill);
}
}

class GroundRide
{
public:
	static constexpr double StepsOver = 45.0; // as high as the legs step, up and down
	static constexpr double Apart = 10.0;     // between two looks at the ground
	static constexpr double Most = 65.0;      // that the eye may be off where the capsule has it, more than one step of the legs

	/** How far ahead and behind the ground counts, about one step at any speed. */
	static double Reach(double speed) { return Clamp(14.0 + 0.24 * speed, 34.0, 140.0); }

	/** Under(x, y, from, to, z) finds the first ground from one height down to another. False if there is none. */
	template <typename Ground>
	void Update(const Vec3& feet, const Vec3& velocity, bool grounded, double dt, const Ground& under)
	{
		if (dt <= 0.0)
		{
			return;
		}
		const double speed = std::hypot(velocity.x, velocity.y), climbed = feet.z - LastZ;
		if (!Started || std::fabs(climbed) > 60.0)
		{
			Started = true;
			Off = Goes = 0.0; // carried somewhere else
			Steep = 0.0;
		}
		else if (grounded && WasGrounded)
		{
			Off -= climbed; // the eye stays where it is in the world
		}
		Clock += dt;
		LastZ = feet.z;
		WasGrounded = grounded;
		if (speed > 20.0)
		{
			Way = {velocity.x / speed, velocity.y / speed, 0.0};
		}
		Gone += (feet.x - LastX) * Way.x + (feet.y - LastY) * Way.y;
		LastX = feet.x;
		LastY = feet.y;
		double goal = 0.0, rise = 0.0;
		if (grounded && speed > Slow)
		{
			Look(feet, Reach(speed), under, goal, rise);
			const double counts = Ramp(speed, Slow, 90.0); // whoever stands, stands where every corner is measured for
			goal *= counts;
			rise *= counts;
		}
		// The hips have weight. They go at the climb of the ground, and make up for what is missing no harder than legs can.
		const int steps = MotionSteps(dt);
		const double h = dt / steps, climb = rise * speed, soft = grounded ? 22.0 : 12.0;
		for (int n = 0; n < steps; ++n)
		{
			// Never so fast that it could not be stopped in time again.
			const double lacks = goal - Off, hardest = Hardest * (1.0 + std::max(std::fabs(lacks) - 45.0, 0.0) / 25.0); // far behind, he hurries
			const double back = std::copysign(std::min(0.5 * soft * std::fabs(lacks), std::sqrt(1.4 * hardest * std::fabs(lacks))), lacks);
			Goes += Clamp(2.0 * soft * (back + climb - Goes), -hardest, hardest) * h;
			Off += Goes * h;
		}
		Off = Clamp(Off, -Most, Most);
		Steep += (rise - Steep) * (1.0 - std::exp(-dt / 0.06));
	}

	/** The eye above where the capsule carries it. */
	double Eye() const { return Off; }
	/** Cm up for each cm of the way. */
	double Rise() const { return Steep; }

private:
	static constexpr double Slow = 15.0, Hardest = 1900.0; // cm/s, cm/s2

	/** One place on the ground that was looked at. It stays where it is in the world while the player walks over it. */
	struct Spot
	{
		std::int64_t Key = -1;
		double X = 0.0, Y = 0.0, Z = 0.0, From = 0.0, When = -1e9;
		bool Found = false;
	};
	/** Where the ground jumps between this spot and the next, and the heights that it was found for. */
	struct Edge
	{
		std::int64_t Key = -1;
		double X = 0.0, Y = 0.0, At = 0.0, A = 0.0, B = 0.0, When = -1e9;
	};
	static constexpr int Kept = 32; // more than twice the longest reach over Apart
	static constexpr double Fresh = 0.25, Stale = 0.5; // seconds: one old spot a frame is looked at again, doors and lifts move

	static size_t Slot(std::int64_t key) { return static_cast<size_t>(((key % Kept) + Kept) % Kept); }

	/** The height of the ground at a spot, near a height. At a wall or a drop there is none. */
	template <typename Ground>
	bool High(const Vec3& feet, std::int64_t key, double near, const Ground& under, double& z)
	{
		Spot& s = Spots[Slot(key)];
		const Vec3 p = feet + Way * (static_cast<double>(key) * Apart - Gone);
		const double from = near + StepsOver;
		// What was seen from a height still counts from a little higher, and from lower down as long as the ground is below.
		const bool known = s.Key == key && Clock - s.When < Stale && std::hypot(s.X - p.x, s.Y - p.y) < 3.0 && from - s.From < 20.0
			&& (s.Found ? s.Z < from - 1.0 : s.From - from < 20.0);
		if (!known || (!Again && Clock - s.When > Fresh))
		{
			Again = Again || known;
			s.Key = key;
			s.X = p.x;
			s.Y = p.y;
			s.From = from;
			s.When = Clock;
			s.Found = under(p.x, p.y, from, near - StepsOver, s.Z);
			if (!s.Found)
			{
				const Vec3 beside = p + Way * 1.3 + Vec3{-Way.y, Way.x, 0.0} * 1.3; // it may have gone down a crack between two blocks
				s.Found = under(beside.x, beside.y, from, near - StepsOver, s.Z);
			}
		}
		z = s.Z;
		return s.Found && z < from - 1.0 && z > near - StepsOver;
	}

	/** Where between a spot and the next one the ground goes from a to b, to the half centimetre. */
	template <typename Ground>
	double Jump(const Vec3& feet, std::int64_t key, double a, double b, const Ground& under)
	{
		Edge& e = Edges[Slot(key)];
		const double start = static_cast<double>(key) * Apart;
		const Vec3 was = feet + Way * (e.At - Gone);
		const bool same = e.Key == key && Clock - e.When < Stale && std::fabs(e.A - a) < 1.0 && std::fabs(e.B - b) < 1.0;
		if (same && std::hypot(e.X - was.x, e.Y - was.y) < 1.0)
		{
			e.When = Clock; // the spots on both sides are looked at again, and would tell
			return e.At;
		}
		double low = start, high = start + Apart;
		const auto before = [&](double at) // the edge is still to come there
		{
			const Vec3 p = feet + Way * (at - Gone);
			double z = a;
			return under(p.x, p.y, std::max(a, b) + StepsOver, std::min(a, b) - StepsOver, z) && std::fabs(z - a) < std::fabs(z - b);
		};
		if (same) // in a turn it is found near where it was
		{
			const double near = std::max(e.At - 1.2, start), far = std::min(e.At + 1.2, high);
			(before(near) ? low : high) = near;
			if (low == near)
			{
				(before(far) ? low : high) = far;
			}
		}
		while (high - low > 2.4)
		{
			const double half = 0.5 * (low + high);
			(before(half) ? low : high) = half;
		}
		if (!same)
		{
			const double half = 0.5 * (low + high);
			(before(half) ? low : high) = half;
		}
		e.Key = key;
		e.At = 0.5 * (low + high);
		const Vec3 p = feet + Way * (e.At - Gone);
		e.X = p.x;
		e.Y = p.y;
		e.A = a;
		e.B = b;
		e.When = Clock;
		return e.At;
	}

	template <typename Ground>
	void Look(const Vec3& feet, double reach, const Ground& under, double& height, double& rise)
	{
		// Edges are found to the half centimetre, or the eye would feel the places it looks at instead of the ground.
		double weights = 0.0, slopes = 0.0;
		height = rise = 0.0;
		Again = false;
		const auto weight = [reach](double off) { return 1.0 + std::cos(Pi * off / reach); };
		const auto summed = [reach](double off) { return off + reach / Pi * std::sin(Pi * off / reach); };
		const auto add = [&](double from, double to, double z) // from behind to ahead, along the way
		{
			from = Clamp(from - Gone, -reach, reach);
			to = Clamp(to - Gone, -reach, reach);
			const double w = summed(to) - summed(from);
			weights += w;
			height += w * (z - feet.z);
			slopes -= (weight(to) - weight(from)) * (z - feet.z);
		};
		const auto piece = [&](std::int64_t key, double a, double b) // between a spot and the next
		{
			const double start = static_cast<double>(key) * Apart;
			if (std::fabs(b - a) < 3.0)
			{
				add(start, start + Apart, 0.5 * (a + b));
				return;
			}
			const double at = Jump(feet, key, a, b, under);
			add(start, at, a);
			add(at, start + Apart, b);
		};
		// At a wall or a drop the ground goes on as it was: nobody walks there.
		const std::int64_t here = static_cast<std::int64_t>(std::floor(Gone / Apart));
		double behind = feet.z, ahead = feet.z;
		bool back = High(feet, here, feet.z, under, behind), on = High(feet, here + 1, feet.z, under, ahead);
		behind = back ? behind : on ? ahead : feet.z; // over an edge, with the round foot of the capsule still on it
		ahead = on ? ahead : behind;
		piece(here, behind, ahead);
		for (std::int64_t key = here + 1; static_cast<double>(key) * Apart < Gone + reach; ++key)
		{
			double z = ahead;
			on = on && High(feet, key + 1, ahead, under, z);
			z = on ? z : ahead;
			piece(key, ahead, z);
			ahead = z;
		}
		for (std::int64_t key = here; static_cast<double>(key) * Apart > Gone - reach; --key)
		{
			double z = behind;
			back = back && High(feet, key - 1, behind, under, z);
			z = back ? z : behind;
			piece(key - 1, z, behind);
			behind = z;
		}
		if (weights > 0.0)
		{
			height /= weights;
			rise = slopes / weights;
		}
	}

	std::array<Spot, Kept> Spots;
	std::array<Edge, Kept> Edges;
	double Gone = 0.0, Clock = 0.0, LastX = 0.0, LastY = 0.0; // the way so far, which the spots are counted along
	bool Again = false;
	double Off = 0.0, Goes = 0.0;
	Vec3 Way{1, 0, 0};
	double LastZ = 0.0, Steep = 0.0;
	bool Started = false, WasGrounded = false;
};
}
