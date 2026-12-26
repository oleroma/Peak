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
	const Vec3 eye = feet + Vec3{Exact::Cos(a), Exact::Sin(a), 0} * EyeForward + Vec3{0, 0, EyeUp};
	return {name, eye, eye + Vec3{Exact::Cos(a) * Exact::Cos(b), Exact::Sin(a) * Exact::Cos(b), Exact::Sin(b)} * 300.0};
}

/** For every place on the way down three views: one from where a life begins there, two chosen by hand. Then a few of the streets. */
inline std::vector<Spot> PictureSpots(const CityLayout& city)
{
	struct Look
	{
		size_t Place;
		double X, Y, Yaw; // on the storey, in the frame of its tower, in degrees from its x to its y
	};
	// In numbers, because the pictures have to stay where they were when the rooms change. They move along when a tower does.
	static const Look Looks[] = {
		{0, 330, 330, -110}, {0, 740, 1080, 172}, {1, -400, 260, -40}, {1, 900, -290, 160}, {2, -320, 270, -20}, {2, -440, 270, -140},
		{3, -60, -250, 140}, {3, -850, 470, 40}, {4, 330, 330, -100}, {4, -220, 60, -40}, {5, 1000, -1000, 120}, {5, 200, -600, 0},
		{6, 540, -720, -180}, {6, -1080, -180, -40}, {7, -360, -540, -40}, {7, 600, -60, 60}, {8, -900, -540, -40}, {8, 900, -720, -160},
		{9, 550, -300, -80}, {9, -200, -300, -80}, {10, 1000, 200, -180}, {10, 600, 1530, 80}, {11, 1000, 2600, 120}, {11, 600, 200, -100},
		{12, 1000, 600, -160}, {12, 1000, -600, 140}, {13, 180, 360, -40}, {13, 360, -360, 140}, {14, -250, -120, -140}, {14, -900, 200, 40},
		{15, 60, -480, 60}, {15, -950, 130, -80}, {16, 1080, 1080, -120}, {16, 1080, 180, -180}, {17, -1080, -540, 0}, {17, 1080, -540, 140},
		{18, 180, 1080, -60}, {18, -1080, 720, -60}, {19, -1500, 300, 172}, {19, -3900, -500, 90}};
	std::vector<Spot> spots;
	for (size_t place = 0; place < city.Way.size(); ++place)
	{
		const WayStop& stop = city.Way[place];
		char number[16];
		std::snprintf(number, sizeof number, "s%02d_", static_cast<int>(place));
		std::string name = number + std::string(stop.Name);
		std::replace(name.begin(), name.end(), ' ', '_');
		spots.push_back(SpotFrom(name + "_1", stop.Arrive, stop.LookAt + Vec3{0, 0, 130}));
		const Frame& tower = stop.Where == Region::Street ? city.Plan.Last : city.FrameOf(stop.Where, stop.Storey);
		int view = 2;
		for (const Look& look : Looks)
		{
			if (look.Place == place)
			{
				const Vec3 way = tower.X * Exact::Cos(look.Yaw * DegToRad) + tower.Y * Exact::Sin(look.Yaw * DegToRad);
				spots.push_back(SpotTowards(name + "_" + std::to_string(view++), tower.ToWorld({look.X, look.Y, stop.Storey * CityLayout::StoreyHeight}), Exact::Atan2(way.y, way.x) * RadToDeg));
			}
		}
	}
	// The streets: houses, rubble, cars, and a street that leads away. No name begins with s, which stands for a stop of the way.
	spots.push_back(SpotFrom("c01_houses", {-1200, 5600, -2}, {-3100, 7400, 420}));
	spots.push_back(SpotFrom("c02_rubble", {-1800, 3900, -14}, {-1000, 0, 500}));
	spots.push_back(SpotFrom("c03_cars", {-2350, 8700, -14}, {-1900, 4000, 120}));
	spots.push_back(SpotFrom("c04_street_away", {-1700, 8400, -14}, {-1700, 15000, 260}));
	return spots;
}
}
