// Nobody who runs through a door catches on its frame: they see it coming and go a hand's breadth to the side. So does the player,
// with eyes on the fight. Only for a shoulder that would just catch on an edge, only while they go ahead at speed, and never
// while they aim, lean or stand at a corner, where each centimetre is their own. Centimetres, seconds.
#pragma once

#include <algorithm>
#include <cmath>

#include "Motion.h"

namespace PeakCore
{
class DoorEase
{
public:
	static inline Tuned Most{"Movement", "Past door frames", 22.0, 0.0, 28.0, 1.0, "cm", "How much of a shoulder that would catch on an edge is turned away by itself. 0 is off."};
	static constexpr double Shoulder = 30.0, Spare = 1.0, Slowest = 220.0, Fastest = 130.0, Coasts = 0.13;

	/** How fast to go aside, cm/s, right is positive. Free(ahead of the feet, to the right, height, length) says how far it is free along the way. */
	template <typename Rays>
	double Update(double speed, bool may, double dt, const Rays& free)
	{
		double goal = 0.0;
		if (may && speed > Slowest && Most > 0.0)
		{
			const double sees = Shoulder + 0.28 * speed;
			const auto clear = [&](double aside) { return std::min(free(aside, 55.0, sees), free(aside, 125.0, sees)); };
			const double left = clear(-Shoulder), right = clear(Shoulder);
			if ((left < sees) != (right < sees))
			{
				const double side = left < sees ? 1.0 : -1.0, gap = std::min(left, right); // away from it
				for (double in = 3.0; in < Most + 2.9; in += 3.0)
				{
					if (clear(-side * (Shoulder - in)) >= sees)
					{
						// There has to be room for the other shoulder.
						if (clear(side * (Shoulder + in + Spare)) >= sees)
						{
							// The legs go on a little after they are told to stop.
							goal = in + Spare > Coasts * std::fabs(Aside) ? side * std::min((in + Spare) * speed / std::max(gap - 12.0, 10.0), Fastest) : 0.0;
						}
						break;
					}
				}
			}
		}
		Aside += (goal - Aside) * (1.0 - std::exp(-dt / 0.03));
		return Aside;
	}

private:
	double Aside = 0.0;
};
}
