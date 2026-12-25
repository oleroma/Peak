// Prints what lies and stands on the ground of the streets, for ground_map.py. Everything is read from the layout.
//
//     g++ -std=c++20 -O1 -ISource/Peak/Core Tools/assets/street/ground_dump.cpp -o ground_dump
//     ./ground_dump ground.txt ground.mask x0 y0 cm width height
//
// The mask has one byte for each pixel, row 0 at the smallest y: 0 houses, towers and what is outside, 1 road, 2 pavement.
// The text has one thing to a line, in centimetres:
//     way     x y dx dy length kerb oneway lanes...      a street: where it begins, which way, how far the kerbs are from its middle
//     stop    x y dx dy                                  the line where a lane waits before a crossing, and which way the cars look
//     tower   x y x y ...                                its base
//     fallen  x y x y ...                                what lies under the fallen tower
//     fire    x y z size
//     thing   model x y dx dy                            every model on the ground but the paving
#include "CityLayout.h"

#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <vector>

using namespace PeakCore;

int main(int count, char** words)
{
	if (count != 8)
	{
		std::fputs("ground_dump ground.txt ground.mask x0 y0 cm width height\n", stderr);
		return 2;
	}
	const CityLayout city(StreetPlan::TheCorner());
	const StreetPlan& plan = city.Plan;
	std::FILE* out = std::fopen(words[1], "w");
	if (!out)
	{
		return 1;
	}
	for (const StreetPlan::Street& street : plan.Streets)
	{
		const Frame f = street.Axes();
		std::fprintf(out, "way %.1f %.1f %.6f %.6f %.1f %.1f %d", f.Origin.x, f.Origin.y, f.X.x, f.X.y, street.Length(), street.Road(), street.OneWay ? 1 : 0);
		for (const double lane : street.Lanes())
		{
			std::fprintf(out, " %.1f", lane);
		}
		std::fputc('\n', out);
	}
	StreetGround::EachStop(plan, [&](const Frame& at, const StreetPlan::Street&) { std::fprintf(out, "stop %.1f %.1f %.4f %.4f\n", at.Origin.x, at.Origin.y, at.X.x, at.X.y); });
	const auto outline = [&](const char* word, const Footprint& shape)
	{
		std::fputs(word, out);
		for (const Vec3& p : shape)
		{
			std::fprintf(out, " %.0f %.0f", p.x, p.y);
		}
		std::fputc('\n', out);
	};
	for (const Footprint& tower : plan.Towers)
	{
		outline("tower", tower);
	}
	for (const Footprint& area : plan.Fallen)
	{
		outline("fallen", area);
	}
	for (const Fire& fire : city.Fires)
	{
		std::fprintf(out, "fire %.0f %.0f %.0f %.0f\n", fire.Position.x, fire.Position.y, fire.Position.z, fire.Size);
	}
	for (const Placed& p : city.Outdoor)
	{
		const std::string_view model = p.Model;
		const auto is = [&](std::string_view start) { return model.substr(0, start.size()) == start; };
		if (p.At.Origin.z > -30 && p.At.Origin.z < 40 && model.find(':') == std::string_view::npos && !is("Street/Flag") && !is("Street/Kerb") && !is("Street/Mark") && !is("Street/Court"))
		{
			std::fprintf(out, "thing %s %.0f %.0f %.3f %.3f\n", p.Model, p.At.Origin.x, p.At.Origin.y, p.At.X.x, p.At.X.y);
		}
	}
	std::fclose(out);

	const double x0 = std::atof(words[3]), y0 = std::atof(words[4]), cm = std::atof(words[5]);
	const int width = std::atoi(words[6]), height = std::atoi(words[7]);
	std::FILE* mask = std::fopen(words[2], "wb");
	if (!mask)
	{
		return 1;
	}
	std::vector<unsigned char> row(static_cast<size_t>(width));
	for (int y = 0; y < height; ++y)
	{
		for (int x = 0; x < width; ++x)
		{
			const Vec3 p{x0 + (x + 0.5) * cm, y0 + (y + 0.5) * cm, 0};
			row[static_cast<size_t>(x)] = !plan.IsOpen(p) || plan.InTower(p, 0.0) ? 0 : plan.HeightAt(p) > StreetPlan::Ground + 1.0 ? 2 : 1;
		}
		std::fwrite(row.data(), 1, row.size(), mask);
	}
	return std::fclose(mask) == 0 ? 0 : 1;
}
