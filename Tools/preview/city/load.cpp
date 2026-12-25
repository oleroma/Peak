// Writes what load.py needs to count the work of a picture: every model outdoors and in the rooms, and how far away the
// nearest wall is in a coarse grid of the picture.
//
//     ./load out.bin s13_quiet_crossing_3
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "Spots.h"

using namespace PeakCore;

namespace
{
constexpr int Wide = 320, Tall = 180;

/** How far along the ray the box begins, or a huge number. */
double Hit(const Block& b, const Vec3& eye, const Vec3& way)
{
	const Vec3 from = b.Box.ToLocal(eye);
	const double at[3] = {from.x, from.y, from.z}, half[3] = {b.Half.x, b.Half.y, b.Half.z};
	const double go[3] = {Dot(way, b.Box.X), Dot(way, b.Box.Y), Dot(way, b.Box.Z)};
	double first = 0.0, last = 1e30;
	for (int k = 0; k < 3; ++k)
	{
		if (std::fabs(go[k]) < 1e-12)
		{
			if (std::fabs(at[k]) > half[k]) return 1e30;
			continue;
		}
		const double a = (-half[k] - at[k]) / go[k], c = (half[k] - at[k]) / go[k];
		first = std::max(first, std::min(a, c));
		last = std::min(last, std::max(a, c));
	}
	return first < last && first > 0.0 ? first : 1e30;
}
}

int main(int count, char** words)
{
	if (count < 3) return 2;
	const CityLayout city;
	const std::vector<Spot> spots = PictureSpots(city);
	const auto found = std::find_if(spots.begin(), spots.end(), [&](const Spot& s) { return s.Name == words[2]; });
	if (found == spots.end())
	{
		std::fprintf(stderr, "there is no spot %s\n", words[2]);
		return 1;
	}
	const Vec3 ahead = Normalized(found->At - found->Eye, {1, 0, 0}), right = Normalized({-ahead.y, ahead.x, 0}, {0, 1, 0});
	const Vec3 up{ahead.y * right.z - ahead.z * right.y, ahead.z * right.x - ahead.x * right.z, ahead.x * right.y - ahead.y * right.x};
	const Vec3 above = up.z < 0 ? up * -1.0 : up;
	const double half = std::tan(found->Fov * 0.5 * DegToRad);

	std::FILE* out = std::fopen(words[1], "wb");
	if (!out) return 1;
	const auto number = [out](double v) { const float f = static_cast<float>(v); std::fwrite(&f, 4, 1, out); };
	const auto whole = [out](int32_t v) { std::fwrite(&v, 4, 1, out); };
	const auto vector = [&](const Vec3& v) { number(v.x); number(v.y); number(v.z); };
	vector(found->Eye), vector(ahead), vector(right), vector(above), number(half);
	whole(Wide), whole(Tall);
	std::vector<const Block*> solid;
	for (const Block& b : city.Blocks)
	{
		const bool clear = b.Material == Surface::Glass || b.Material == Surface::Light || b.Material == Surface::WarmLight || b.Material == Surface::Ember;
		if (!clear && b.When != Moment::Before) solid.push_back(&b);
	}
	for (int row = 0; row < Tall; ++row)
	{
		for (int column = 0; column < Wide; ++column)
		{
			const double x = ((column + 0.5) / Wide * 2.0 - 1.0) * half, y = (1.0 - (row + 0.5) / Tall * 2.0) * half * Tall / Wide;
			const Vec3 way = ahead + right * x + above * y; // as long as one step forward, so the distance is the depth
			double nearest = 1e30;
			for (const Block* b : solid) nearest = std::min(nearest, Hit(*b, found->Eye, way));
			number(nearest);
		}
	}
	std::map<std::string, int> kinds;
	std::vector<std::string> names;
	for (const PlacedList* list : {&city.Outdoor, &city.Decor})
	{
		for (const Placed& p : *list)
		{
			if (kinds.emplace(p.Model, static_cast<int>(names.size())).second) names.push_back(p.Model);
		}
	}
	whole(static_cast<int32_t>(names.size()));
	for (const std::string& name : names)
	{
		whole(static_cast<int32_t>(name.size()));
		std::fwrite(name.data(), 1, name.size(), out);
	}
	whole(static_cast<int32_t>(city.Outdoor.size() + city.Decor.size()));
	whole(static_cast<int32_t>(city.Outdoor.size()));
	for (const PlacedList* list : {&city.Outdoor, &city.Decor})
	{
		for (const Placed& p : *list)
		{
			number(kinds[p.Model]);
			vector(p.At.Origin), vector(p.At.X * p.Scale.x), vector(p.At.Y * p.Scale.y), vector(p.At.Z * p.Scale.z);
		}
	}
	return std::fclose(out);
}
