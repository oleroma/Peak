// Where pictures of the city are taken: the same places in the game (-PeakTour), in the cloud preview (Tools/preview) and
// beside real photos, so that before and after can be compared. Only for looking, no rule uses it.
#pragma once

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "CityLayout.h"

namespace PeakCore
{
struct Spot
{
	std::string Name; // also the file name of the picture
	Vec3 Eye;
	Vec3 At;            // what the middle of the picture shows
	double Fov = 90.0; // across, in degrees
};

/** For every place on the way down, as many views as the pictures of 25 December had. */
inline std::vector<Spot> PictureSpots(const CityLayout& city)
{
	std::vector<Spot> spots;
	int place = 0;
	for (const WayStop& stop : city.Way)
	{
		char number[16];
		std::snprintf(number, sizeof number, "s%02d_", place++);
		std::string name = number + std::string(stop.Name);
		std::replace(name.begin(), name.end(), ' ', '_');
		const Vec3 up = stop.Up * 165.0; // where the eyes are
		spots.push_back({name + "_1", stop.Arrive + up, stop.LookAt + up});
	}
	return spots;
}
}
