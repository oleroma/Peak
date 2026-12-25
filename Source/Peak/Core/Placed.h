// Models that are only looked at: they stop nobody and nothing, the boxes of CityLayout.h do that.
#pragma once

#include "Frame.h"

#include <vector>

namespace PeakCore
{
struct Placed
{
	const char* Model = ""; // its id in Assets/manifest, such as "Street/TenementBay". Always a literal
	Frame At;
	Vec3 Scale{1, 1, 1};
	Vec3 Tint{1, 1, 1}; // times the colour of the slots that take one
	double Seed = 0.0;  // 0 to 1, for what differs from window to window
};
using PlacedList = std::vector<Placed>;
}
