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

constexpr double EyeUp = 165.0, EyeForward = 8.0; // of somebody who stands, from the feet. Lean.h has the same

/** What somebody sees who stands there upright and looks at a point. */
inline Spot SpotFrom(const std::string& name, const Vec3& feet, const Vec3& at)
{
	const Vec3 way = Normalized({at.x - feet.x, at.y - feet.y, 0.0}, {1, 0, 0});
	return {name, feet + way * EyeForward + Vec3{0, 0, EyeUp}, at};
}

/** The same with a direction instead, in degrees from east towards south, a little downwards. */
inline Spot SpotTowards(const std::string& name, const Vec3& feet, double yaw, double pitch = -6.5)
{
	const double a = yaw * DegToRad, b = pitch * DegToRad;
	const Vec3 eye = feet + Vec3{std::cos(a), std::sin(a), 0} * EyeForward + Vec3{0, 0, EyeUp};
	return {name, eye, eye + Vec3{std::cos(a) * std::cos(b), std::sin(a) * std::cos(b), std::sin(b)} * 300.0};
}

/** For every place on the way down the three views that the pictures of 25 December had, then a few of the city itself. */
inline std::vector<Spot> PictureSpots(const CityLayout& city)
{
	struct Look
	{
		size_t Place;
		Vec3 Feet;
		double Yaw;
	};
	// In numbers, because the pictures have to stay where they were when the rooms change.
	static const Look Looks[] = {
		{0, {2690, 200, 10080}, 300}, {0, {2690, -600, 10080}, 60}, {1, {3290, 260, 9360}, 320}, {1, {4590, -290, 9360}, 160},
		{2, {3370, 270, 8640}, 340}, {2, {3250, 270, 8640}, 220}, {3, {3630, -250, 7920}, 140}, {3, {2840, 470, 7920}, 40},
		{4, {4020, 330, 7200}, 260}, {4, {3470, 60, 7200}, 320}, {5, {4690, -1000, 6480}, 120}, {5, {3890, -600, 6480}, 0},
		{6, {1232, -200, 6274}, 340}, {6, {2004, -200, 6067}, 0}, {7, {4690, -600, 5400}, 120}, {7, {3890, -600, 5400}, 80},
		{8, {2690, 300, 4680}, 320}, {8, {2690, -200, 4680}, 20}, {9, {-97, -300, 4021}, 20}, {9, {-97, 200, 4021}, 60},
		{10, {486, 200, 3492}, 320}, {10, {486, -600, 3492}, 60}, {11, {-469, -300, 2630}, 20}, {11, {1366, 60, 2138}, 0},
		{12, {-3430, -1000, 2160}, 60}, {12, {-1430, -1000, 2160}, 160}, {13, {-3430, -200, 1440}, 340}, {13, {-1430, -200, 1440}, 120},
		{14, {-1430, -650, 720}, 80}, {14, {-1630, -125, 720}, 0}, {15, {-2990, 200, 0}, 100}, {15, {-2630, 960, 0}, 200},
		{16, {-300, -1900, -2}, 160}, {16, {-700, -1100, -2}, 240}};
	std::vector<Spot> spots;
	for (size_t place = 0; place < city.Way.size(); ++place)
	{
		const WayStop& stop = city.Way[place];
		char number[16];
		std::snprintf(number, sizeof number, "s%02d_", static_cast<int>(place));
		std::string name = number + std::string(stop.Name);
		std::replace(name.begin(), name.end(), ' ', '_');
		spots.push_back(SpotFrom(name + "_1", stop.Arrive, stop.LookAt + Vec3{0, 0, 130}));
		int view = 2;
		for (const Look& look : Looks)
		{
			if (look.Place == place)
			{
				spots.push_back(SpotTowards(name + "_" + std::to_string(view++), look.Feet, look.Yaw));
			}
		}
	}
	// The streets: houses, rubble, cars, and a street that leads away. No name begins with s, which stands for a stop of the way.
	spots.push_back(SpotFrom("c01_houses", {-2600, 1290, -2}, {-4400, 3400, 420}));
	spots.push_back(SpotFrom("c02_rubble", {-1700, 2100, -14}, {500, 300, 260}));
	spots.push_back(SpotFrom("c03_cars", {-2500, 2450, -14}, {-6000, 2330, 120}));
	spots.push_back(SpotFrom("c04_street_away", {6300, -2275, -14}, {12000, -2275, 260}));
	return spots;
}
}
