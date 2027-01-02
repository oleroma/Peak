// How the player's eye goes over uneven ground. The hips of a walker are carried by the foot behind and the foot ahead, so they
// follow the middle of the ground between the two: they rise before the first step of a stair and are level again on its last one.
// So the eye follows the ground as it is for a step ahead and a step behind, and not the jumps of the capsule under it.
// Nothing here knows what a stair is. Kerbs, rubble, ramps and tilted floors are all the same. Centimetres, seconds.
#pragma once

#include <algorithm>
#include <cmath>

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
	static constexpr double Most = 45.0;      // that the eye may be off where the capsule has it

	/** How far ahead and behind the ground counts, about one step at any speed. */
	static double Reach(double speed) { return Clamp(26.0 + 0.16 * speed, 34.0, 110.0); }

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
		LastZ = feet.z;
		WasGrounded = grounded;
		if (speed > 20.0)
		{
			Way = {velocity.x / speed, velocity.y / speed, 0.0};
		}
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
			Goes += Clamp(soft * soft * (goal - Off) + 2.0 * soft * (climb - Goes), -Hardest, Hardest) * h;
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
	static constexpr double Slow = 15.0, Hardest = 3500.0; // cm/s, cm/s2

	template <typename Ground>
	void Look(const Vec3& feet, double reach, const Ground& under, double& height, double& rise) const
	{
		// Edges are found to the half centimetre, or the eye would feel the places it looks at instead of the ground.
		double weights = 0.0, slopes = 0.0;
		height = rise = 0.0;
		const auto weight = [reach](double off) { return 1.0 + std::cos(Pi * off / reach); };
		const auto summed = [reach](double off) { return off + reach / Pi * std::sin(Pi * off / reach); };
		const auto add = [&](double from, double to, double z)
		{
			const double w = std::fabs(summed(to) - summed(from));
			weights += w;
			height += w * z;
			slopes -= (weight(std::max(from, to)) - weight(std::min(from, to))) * z;
		};
		for (const double step : {Apart, -Apart})
		{
			double near = 0.0, at = 0.0;
			// At a wall or a drop the ground goes on as it was: nobody walks there.
			const auto ground = [&](double off, double& z)
			{
				const Vec3 p = feet + Way * off;
				const bool found = under(p.x, p.y, feet.z + near + StepsOver, feet.z + near - StepsOver, z) && z < feet.z + near + StepsOver - 1.0;
				z -= feet.z;
				return found;
			};
			bool goes = ground(0.0, near);
			near = goes ? near : 0.0; // over an edge, with the round foot of the capsule still on it
			while (std::fabs(at) < reach)
			{
				const double next = Clamp(at + step, -reach, reach);
				double z = near;
				if (goes && !ground(next, z))
				{
					goes = false;
					z = near;
				}
				if (std::fabs(z - near) < 3.0)
				{
					add(at, next, 0.5 * (near + z));
				}
				else
				{
					double low = at, high = next;
					for (int i = 0; i < 4; ++i)
					{
						double between = near;
						const double half = 0.5 * (low + high);
						(ground(half, between) && std::fabs(between - near) < std::fabs(between - z) ? low : high) = half;
					}
					add(at, 0.5 * (low + high), near);
					add(0.5 * (low + high), next, z);
				}
				near = z;
				at = next;
			}
		}
		if (weights > 0.0)
		{
			height /= weights;
			rise = slopes / weights;
		}
	}

	double Off = 0.0, Goes = 0.0;
	Vec3 Way{1, 0, 0};
	double LastZ = 0.0, Steep = 0.0;
	bool Started = false, WasGrounded = false;
};
}
