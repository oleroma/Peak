// Prints what is solid on one storey of the fallen tower before anything is furnished: bent slabs, leaning walls, columns, rubble.
// For tumble.py, which builds it and lets the furniture fall into it. One box a line: middle, x axis, z axis, half sizes, in the storey's frame.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#define PEAK_BARE_ROOMS
#define private public
#include "CityLayout.h"
using namespace PeakCore;

int main(int count, char** words)
{
	const CityLayout city;
	const Frame g = city.FloorOf(Region::Wreck, count > 1 ? std::atoi(words[1]) : 0);
	const auto way = [&](const Vec3& v) { return Vec3{Dot(v, g.X), Dot(v, g.Y), Dot(v, g.Z)}; };
	for (const Block& b : city.Blocks)
	{
		const Vec3 p = g.ToLocal(b.Box.Origin), x = way(b.Box.X), y = way(b.Box.Y), z = way(b.Box.Z), h = b.Half;
		const auto reach = [&](double a, double c, double e) { return std::fabs(a) * h.x + std::fabs(c) * h.y + std::fabs(e) * h.z; };
		const double low = p.z - reach(x.z, y.z, z.z), high = p.z + reach(x.z, y.z, z.z);
		if (b.When == Moment::Before || high < -60 || low > 330 || std::fabs(p.x) - reach(x.x, y.x, z.x) > 1250 || std::fabs(p.y) - reach(x.y, y.y, z.y) > 1250)
		{
			continue;
		}
		std::printf("%.2f %.2f %.2f %.5f %.5f %.5f %.5f %.5f %.5f %.2f %.2f %.2f\n", p.x, p.y, p.z, x.x, x.y, x.z, z.x, z.y, z.z, h.x, h.y, h.z);
	}
}
