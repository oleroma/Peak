// The player gets over a low wall, or onto something as high, in one go and with the speed they bring. Nothing of it is a take:
// every moment the legs push the body as high as it still has to go, and it goes ahead as fast as that lets it pass
// the edge. So it fits every height, every run-up and every moment of a jump. The view stays with the hands all the way.
// Centimetres, seconds. Ways are level.
#pragma once

#include <algorithm>
#include <cmath>

#include "Motion.h"

namespace PeakCore
{
namespace ClamberTuning
{
inline TunedSwitch On{"Movement", "Climb over low walls", true, "The jump button in front of a low wall takes you over it. Off: a plain jump."};
inline TunedSwitch ByItself{"Movement", "Run over low walls", false, "A sprint at a low wall goes over it without the button."};
inline Tuned Fastest{"Movement", "Speed over a wall", 480.0, 200.0, 700.0, 10.0, "cm/s", "The most that is kept of a run."};
inline Tuned Lift{"Movement", "Lift over a wall", 330.0, 200.0, 500.0, 10.0, "cm/s", "How fast the legs bring the body up. Less feels heavier."};
}

class Clamber
{
public:
	static constexpr double Radius = 30.0, Low = 128.0;      // of the capsule while it is tucked up
	static constexpr double Least = 46.0, Highest = 118.0;   // above the floor: below this one steps, above it one needs both hands
	static constexpr double FromAir = 92.0;                  // above the feet of somebody who has jumped already
	static constexpr double Deepest = 95.0;                  // deeper than this and one stands on it
	static constexpr double DeepBehind = 160.0;              // that the floor behind it may be lower
	static constexpr double Gravity = 980.0;
	static constexpr double Patience = 0.30;                 // seconds that a jump waits for the wall

	enum class Answer { No, Soon, Now };

	/**
	 * Looks for something to get over that way, and begins if it is near enough. Soon: it comes within the next strides, so whoever asks
	 * for a jump runs on and asks again instead of jumping in front of it. Top(x, y, from, to, z) finds the first surface from one height
	 * down to another, and gives From itself when that is inside of something. Floor is how high the feet stood last. Free(from, way, length) says how far a ray goes.
	 */
	template <typename Tops, typename Rays>
	Answer Begin(const Vec3& feet, const Vec3& velocity, const Vec3& wish, bool grounded, double floor, const Tops& top, const Rays& free)
	{
		const double wants = std::hypot(wish.x, wish.y), speed = std::hypot(velocity.x, velocity.y);
		if (On || !ClamberTuning::On || (wants < 0.3 && speed < 60.0))
		{
			return Answer::No;
		}
		const Vec3 way = wants >= 0.3 ? Vec3{wish.x / wants, wish.y / wants, 0} : Vec3{velocity.x / speed, velocity.y / speed, 0};
		const double along = std::max(Dot(velocity, way), 0.0), near = Radius + 22.0 + (grounded ? 0.30 : 0.16) * along, reach = near + (grounded ? Patience * std::max(along, 160.0) : 0.0);
		const double most = grounded ? Highest : std::min(FromAir, floor + Highest - feet.z), least = grounded ? Least : 3.0;
		const Vec3 side{-way.y, way.x, 0};
		const auto height = [&](double at)
		{
			double high = -1e9;
			for (const double aside : {-16.0, 0.0, 16.0})
			{
				double z = 0.0;
				const Vec3 p = feet + way * at + side * aside;
				high = top(p.x, p.y, feet.z + most + 25.0, feet.z - 60.0, z) ? std::max(high, z - feet.z) : high;
			}
			return high;
		};
		double face = -1.0, back = -1.0, high = 0.0;
		for (double at = 0.0; at < reach || (face >= 0.0 && at < face + Deepest + Look); at += Look)
		{
			const double z = height(at);
			if (z > most)
			{
				if (face < 0.0 || at < face + 2.0 * Radius + Look)
				{
					return Answer::No; // a wall, or one behind this that leaves no place to stand
				}
				break;
			}
			if (face < 0.0 && z > least)
			{
				face = at;
			}
			if (face >= 0.0)
			{
				if (z < high - 25.0)
				{
					back = at;
					break;
				}
				high = std::max(high, z);
			}
		}
		if (face < 0.0)
		{
			return Answer::No;
		}
		const bool over = back >= 0.0;
		// The body goes along above it, tucked up, and has to fit there. Behind it there has to be room as well, or one stands on it.
		const double end = over ? back + Radius + 4.0 : face + 2.0 * Radius;
		for (const double aside : {-24.0, 0.0, 24.0})
		{
			for (const double up : {12.0, 65.0, Low - 4.0})
			{
				if (free(feet + side * aside + Vec3{0, 0, high + up}, way, end) < end)
				{
					return Answer::No;
				}
			}
			const double middle = over ? (face + back) * 0.5 : face + Radius;
			if (free(feet + way * middle + side * aside + Vec3{0, 0, high + 8.0}, {0, 0, 1}, Low - 8.0) < Low - 8.0)
			{
				return Answer::No;
			}
		}
		if (face > near)
		{
			return Answer::Soon;
		}
		if (over)
		{
			// Over a rail at the edge of a tower one has to jump on purpose.
			const Vec3 p = feet + way * (back + Radius + 15.0);
			double behind = 0.0;
			if (!top(p.x, p.y, feet.z + high + 20.0, std::min(feet.z, floor) - DeepBehind, behind))
			{
				return Answer::No;
			}
		}
		On = true;
		Over = over;
		From = feet;
		Way = way;
		Face = face;
		Back = over ? back : 1e9;
		Top = feet.z + high;
		Ahead = along;
		Keeps = Clamp(along, 210.0, ClamberTuning::Fastest.Now());
		Up = velocity.z;
		Aside = velocity - way * Dot(velocity, way);
		Aside.z = 0.0;
		Lets = Stands = false;
		Lasts = Stuck = 0.0;
		Furthest = -1e9;
		return Answer::Now;
	}

	/** The velocity for this frame, from where the body really is. */
	Vec3 Update(const Vec3& feet, const Vec3& wish, double dt)
	{
		if (!On || dt <= 0.0)
		{
			return {};
		}
		const int steps = MotionSteps(dt);
		const double h = dt / steps, start = Dot(feet - From, Way);
		double at = start, z = feet.z;
		for (int n = 0; n < steps; ++n)
		{
			Step(at, z, h);
			at += Ahead * h;
			z += Up * h;
		}
		Aside = Aside * std::exp(-12.0 * dt);
		Lasts += dt;
		const double came = at + z;
		Stuck = came > Furthest + 20.0 * dt ? 0.0 : Stuck + dt;
		Furthest = std::max(Furthest, came);
		const double behind = start - Back;
		Lets = behind > -4.0;
		Stands = !Over && start > Face + 12.0 && feet.z > Top - 3.0;
		const bool turnsBack = Dot(wish, Way) < -0.3 && start < Face - 4.0;
		if (Stands || behind > Radius || turnsBack || Stuck > 0.25 || Lasts > 1.8)
		{
			On = false; // from here the engine's own walking or falling goes on with this speed
		}
		return Way * ((at - start) / dt) + Aside + Vec3{0, 0, (z - feet.z) / dt};
	}
	void Stop() { On = false; }

	bool Is() const { return On; }
	/** Knees up. They reach for the floor again as soon as the body is past the far edge. */
	bool Tucked() const { return On && !Lets; }
	/** It ended with both feet on top. */
	bool OnTop() const { return Stands; }

private:
	static constexpr double Look = 6.0;

	/** The lowest that the round foot of the capsule can be beside an edge. */
	double Edge(double at) const
	{
		const double d = std::max({Face - at, at - Back, 0.0});
		return d >= Radius ? -1e9 : Top - Radius + std::sqrt(Radius * Radius - d * d);
	}
	void Step(double at, double z, double h)
	{
		const bool rises = at < Back;
		const double goal = Top + 1.5, left = goal - z, most = ClamberTuning::Lift;
		constexpr double Arrives = 90.0;
		if (rises)
		{
			// As a throw that comes to rest up there, and the push that it takes to get that fast.
			const double wants = left > 0.0 ? std::min(std::sqrt(2.0 * Gravity * left + Arrives * Arrives), most) : std::max(10.0 * left, -120.0);
			Up = MoveTowards(Up, wants, (wants > Up ? 4200.0 : 1500.0) * h);
		}
		else
		{
			// The legs reach down faster than the body falls.
			Up = std::max(Up - 2.6 * Gravity * h, (Edge(at + Ahead * h) - z) / h);
		}
		double goes = Keeps;
		const double clears = Top - 9.0; // the round foot is then past the edge
		if (rises && z < clears)
		{
			// No faster than that the edge comes when the body is over it.
			const double flat = (most * most - Arrives * Arrives) / (2.0 * Gravity), rest = goal - clears;
			const double slow = std::min(left, flat), fast = std::max(left - flat, 0.0);
			const double takes = fast / most + (std::sqrt(2.0 * Gravity * slow + Arrives * Arrives) - std::sqrt(2.0 * Gravity * rest + Arrives * Arrives)) / Gravity + std::max(most * 0.8 - Up, 0.0) / 4200.0;
			goes = std::min(goes, std::max(Face - 23.0 - at, 0.0) / std::max(takes, 0.02));
		}
		Ahead = MoveTowards(Ahead, goes, (goes < Ahead ? 3000.0 : 1300.0) * h);
	}

	Vec3 From, Way{1, 0, 0}, Aside;
	double Face = 0.0, Back = 0.0, Top = 0.0;
	double Ahead = 0.0, Up = 0.0, Keeps = 0.0;
	double Lasts = 0.0, Stuck = 0.0, Furthest = 0.0;
	bool On = false, Over = false, Stands = false, Lets = false;
};
}
