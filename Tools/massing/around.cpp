// Builds the streets and houses of a plan and writes them as plain boxes. around.py feeds it and reads the result.
//
//     g++ -std=c++20 -O2 -ISource/Peak/Core Tools/massing/around.cpp -o around
//     ./around < plan.txt > boxes.txt
//
// The plan, one thing a line, in centimetres, x east and y south:
//
//     ground  x y  x y ...            what is built at all, convex
//     street  x y  x y  half walk oneway traffic lamps
//     tower   x y  x y ...            the base of one
//     fallen  x y  x y ...            where a tower came down
//     square  x y                     nobody built on the block with this spot
//     play    x y  x y ...            the player's world, convex
//     last    x y  x y                the road where the way ends, and the way to go
//     layout  corner  x y  x y ...    instead of all that: StreetPlan::TheCorner() with this base of the northern tower
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>

#include "CityLayout.h"

using namespace PeakCore;

namespace
{
Footprint ReadFootprint(std::istringstream& line)
{
	Footprint shape;
	for (double x = 0.0, y = 0.0; line >> x >> y;)
	{
		shape.push_back({x, y, 0});
	}
	if (Area(shape) < 0.0)
	{
		std::reverse(shape.begin(), shape.end());
	}
	return shape;
}

const char* KindOf(const CityLayout& city, const Block& b, double top)
{
	switch (b.Material)
	{
	case Surface::Asphalt: return b.Half.z > 20.0 && b.Half.x > 300.0 ? "road" : "car";
	case Surface::White: return b.Half.z < 1.0 ? "paint" : "car";
	case Surface::Glass: return "pane";
	case Surface::WarmLight:
	case Surface::Light:
	case Surface::Ember: return "light";
	case Surface::Concrete: return "pavement";
	case Surface::DarkConcrete: return top < 1.0 ? "kerb" : b.Half.z > 80.0 ? "house" : "car";
	case Surface::Rubble: return "rubble";
	default: return b.Half.z > 200.0 || b.Box.Origin.z > 500.0 ? "lamp" : "car";
	}
	(void)city;
}
}

int main()
{
	StreetPlan plan;
	Footprint ground;
	std::vector<Vec3> squares;
	bool ready = false;
	for (std::string text; std::getline(std::cin, text);)
	{
		std::istringstream line(text);
		std::string what;
		line >> what;
		if (what == "layout")
		{
			line >> what;
			const Footprint north = ReadFootprint(line);
			plan = north.empty() ? StreetPlan::TheCorner() : StreetPlan::TheCorner(north);
			ready = true;
		}
		else if (what == "ground")
		{
			ground = ReadFootprint(line);
		}
		else if (what == "street")
		{
			StreetPlan::Street s;
			int oneWay = 1;
			line >> s.From.x >> s.From.y >> s.To.x >> s.To.y >> s.Half >> s.Walk >> oneWay >> s.Traffic >> s.Lamps;
			s.OneWay = oneWay != 0;
			plan.Streets.push_back(s);
		}
		else if (what == "tower")
		{
			plan.Towers.push_back(ReadFootprint(line));
		}
		else if (what == "fallen")
		{
			plan.Fallen.push_back(ReadFootprint(line));
		}
		else if (what == "play")
		{
			plan.Play = ReadFootprint(line);
		}
		else if (what == "square")
		{
			Vec3 at;
			line >> at.x >> at.y;
			squares.push_back(at);
		}
		else if (what == "last")
		{
			Vec3 from, to;
			line >> from.x >> from.y >> to.x >> to.y;
			const Vec3 along = Normalized(to - from, {1, 0, 0});
			plan.Last = {{from.x, from.y, StreetPlan::Ground}, along, Outwards(along), {0, 0, 1}};
		}
	}
	if (!ready)
	{
		plan.CutBlocks(ground);
	}
	for (const Vec3& at : squares)
	{
		plan.MakeSquare(at);
	}
	const CityLayout city(plan);
	std::printf("# kind x y z  half_x half_y half_z  the way its x points: x y z  the way its z points: x y z\n");
	for (const Block& b : city.Blocks)
	{
		const Vec3& c = b.Box.Origin;
		std::printf("%s %.1f %.1f %.1f %.1f %.1f %.1f %.5f %.5f %.5f %.5f %.5f %.5f\n", KindOf(city, b, c.z + b.Half.z), c.x, c.y, c.z, b.Half.x, b.Half.y, b.Half.z,
			b.Box.X.x, b.Box.X.y, b.Box.X.z, b.Box.Z.x, b.Box.Z.y, b.Box.Z.z);
	}
	// The fronts of the houses, for windows: the middle of the foot, the way along, width and height.
	for (const FrontLot& lot : city.Houses)
	{
		std::printf("front %.1f %.1f %.1f %.5f %.5f %.1f %.1f %u\n", lot.Foot.Origin.x, lot.Foot.Origin.y, lot.Foot.Origin.z, lot.Foot.X.x, lot.Foot.X.y, lot.Width, lot.Height, lot.Seed);
	}
	std::fprintf(stderr, "%zu boxes, %zu fronts, %zu blocks\n", city.Blocks.size(), city.Houses.size(), plan.Blocks.size());
	return 0;
}
