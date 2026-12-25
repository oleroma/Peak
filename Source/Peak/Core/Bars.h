#pragma once

// Loose reinforcement and other rods as thick as a finger: they stop a bullet, but one bends them aside in passing.
// As solid boxes they caught whoever walked past, at a height nobody looks at.

#include <algorithm>

#include "CityLayout.h"

namespace PeakCore
{
/** Whether people push past this box. Only what is drawn as a model, so that nothing seen as a wall gives way. */
inline bool GivesWay(const Block& b)
{
	constexpr double Thick = 2.1, Short = 25.0; // half of its thickness, half of its length
	double half[3] = {b.Half.x, b.Half.y, b.Half.z};
	std::sort(half, half + 3);
	return b.Prop >= 0 && b.Material == Surface::Steel && half[1] <= Thick && half[2] >= Short;
}
}
