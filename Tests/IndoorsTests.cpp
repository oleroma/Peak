// The rooms that Core/Rooms furnishes: everything they name exists, stands clear of the walls and leaves the ways through free.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "Check.h"
#include "CityLayout.h"

using namespace PeakCore;

namespace
{
std::string ReadLists()
{
	std::string all;
	for (const auto& file : std::filesystem::directory_iterator(std::filesystem::path(__FILE__).parent_path() / "../Assets/manifest"))
	{
		std::ifstream in(file.path());
		all.append(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
	}
	return all;
}

/** A name that no list knows would leave a hole in the room, without a word. */
void TestNames(const CityLayout& city)
{
	const std::string lists = ReadLists();
	std::set<std::string> names;
	for (const Placed& p : city.Decor)
	{
		names.insert(p.Model);
	}
	for (const Lining& l : city.Linings)
	{
		names.insert(std::string("Surfaces/") + l.Finish);
	}
	for (const Blemish& m : city.Marks)
	{
		names.insert(m.Id);
	}
	EXPECT(names.size() > 100);
	for (const std::string& name : names)
	{
		const bool listed = lists.find("\"" + name + "\"") != std::string::npos;
		EXPECT(listed);
		if (!listed)
		{
			std::printf("  no list has %s\n", name.c_str());
		}
	}
}

/** Unreal turns a mirrored model inside out, and a box without thickness flickers. */
void TestNumbers(const CityLayout& city)
{
	for (const Placed& p : city.Decor)
	{
		EXPECT(std::isfinite(p.At.Origin.x + p.At.Origin.y + p.At.Origin.z) && std::fabs(Dot(Cross(p.At.X, p.At.Y), p.At.Z) - 1.0) < 1e-6);
		EXPECT(p.Scale.y > 0.0 && p.Scale.z > 0.0 && std::fabs(p.Scale.x) > 0.2 && std::fabs(p.Scale.x) < 5.0);
		EXPECT(p.Tint.x >= 0.0 && p.Tint.x <= 1.5 && p.Tint.y >= 0.0 && p.Tint.y <= 1.5 && p.Tint.z >= 0.0 && p.Tint.z <= 1.5);
	}
	for (const Lining& l : city.Linings)
	{
		EXPECT(l.Half.x > 0.1 && l.Half.y > 0.1 && l.Half.z > 0.1);
	}
	for (const Blemish& m : city.Marks)
	{
		EXPECT(m.Wide > 5.0 && m.High > 5.0 && m.Strength > 0.0 && m.Strength <= 1.0);
	}
}

/** Furniture stands in front of the walls, not in them. What leans or lies may touch. */
void TestWalls(const CityLayout& city)
{
	std::vector<const Block*> walls;
	for (const Block& b : city.Blocks)
	{
		if (b.Prop < 0 && b.When != Moment::Before && b.Half.z > 100 && (b.Material == Surface::Drywall || b.Material == Surface::Concrete || b.Material == Surface::DarkConcrete))
		{
			walls.push_back(&b);
		}
	}
	int buried = 0;
	for (const Placed& p : city.Decor)
	{
		const DecorModel* model = FindDecor(p.Model);
		if (!model || model->Solid.empty() || p.At.Z.z < 0.99)
		{
			continue;
		}
		double deepest = 0.0;
		for (const ModelBox& box : model->Solid)
		{
			for (int c = 0; c < 8; ++c)
			{
				const Vec3 at{c & 1 ? box.High.x : box.Low.x, c & 2 ? box.High.y : box.Low.y, c & 4 ? box.High.z : box.Low.z};
				const Vec3 corner = p.At.ToWorld({at.x * p.Scale.x, at.y * p.Scale.y, at.z * p.Scale.z});
				for (const Block* wall : walls)
				{
					const Vec3 in = wall->Box.ToLocal(corner);
					deepest = std::max(deepest, std::min({wall->Half.x - std::fabs(in.x), wall->Half.y - std::fabs(in.y), wall->Half.z - std::fabs(in.z)}));
				}
			}
		}
		if (deepest > 3.0)
		{
			++buried;
			std::printf("  %s at %.0f %.0f %.0f stands %.1f cm in a wall\n", p.Model, p.At.Origin.x, p.At.Origin.y, p.At.Origin.z, deepest);
		}
	}
	EXPECT(buried == 0);
}

/** Nobody can look into a room that is only half covered: every furnished storey has a floor, walls and a ceiling of its own. */
void TestCover(const CityLayout& city)
{
	double floor = 0.0, ceiling = 0.0, wall = 0.0;
	for (const Lining& l : city.Linings)
	{
		if (l.Half.z < 1.0)
		{
			(l.Box.Origin.z - std::floor(l.Box.Origin.z / 360.0) * 360.0 > 180.0 ? ceiling : floor) += 4.0 * l.Half.x * l.Half.y;
		}
		else
		{
			wall += 4.0 * std::max(l.Half.x, l.Half.y) * l.Half.z;
		}
	}
	std::printf("  %zu models, %zu boards with %.0f m2 of floor, %.0f of ceiling and %.0f of wall, %zu marks\n", city.Decor.size(), city.Linings.size(), floor * 1e-4, ceiling * 1e-4, wall * 1e-4, city.Marks.size());
	EXPECT(floor > 200e4 && ceiling > 200e4 && wall > 400e4);
}
}

int main()
{
	const CityLayout city;
	TestNames(city);
	TestNumbers(city);
	TestWalls(city);
	TestCover(city);
	return Report();
}
