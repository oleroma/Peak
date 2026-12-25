// The places of the second half of the story: can the player get to them, and is the way out still open?
#include <algorithm>
#include <cmath>
#include <string>

#include "Check.h"
#include "CityLayout.h"
#include "Spots.h"

using namespace PeakCore;

namespace
{
/** Distance to the nearest walkable point of the right floor. Every node is reachable from the street. */
double Reach(const CityLayout& city, const Vec3& spot, Region where, int storey)
{
	double best = 1e30;
	for (const NavNode& n : city.Nodes)
	{
		if (n.Where == where && n.Storey == storey)
		{
			best = std::min(best, Length(n.Position - spot));
		}
	}
	return best;
}

double DistanceToRoute(const CityLayout& city, const std::vector<int>& route, const Vec3& spot)
{
	double best = 1e30;
	for (const int node : route)
	{
		best = std::min(best, Length(city.Nodes[static_cast<size_t>(node)].Position - spot));
	}
	return best;
}

/** Counts blocks whose centre is close to a spot. */
int Things(const CityLayout& city, const Vec3& spot, double radius, Surface material, Moment when)
{
	return static_cast<int>(std::count_if(city.Blocks.begin(), city.Blocks.end(), [&](const Block& b)
	{
		return b.Material == material && b.When == when && Length(b.Box.Origin - spot) < radius;
	}));
}

/** How far a point is outside of a block, 0 inside. */
double Gap(const Block& b, const Vec3& point)
{
	const Vec3 p = b.Box.ToLocal(point);
	return Length(Vec3{std::max(std::fabs(p.x) - b.Half.x, 0.0), std::max(std::fabs(p.y) - b.Half.y, 0.0), std::max(std::fabs(p.z) - b.Half.z, 0.0)});
}

/** Where a ray enters a block, or 1e30 if it misses. */
double Enters(const Block& b, const Vec3& from, const Vec3& way)
{
	const Vec3 p = b.Box.ToLocal(from);
	const double at[3] = {p.x, p.y, p.z}, along[3] = {Dot(way, b.Box.X), Dot(way, b.Box.Y), Dot(way, b.Box.Z)}, half[3] = {b.Half.x, b.Half.y, b.Half.z};
	double in = 0.0, out = 1e30;
	for (int i = 0; i < 3; ++i)
	{
		if (std::fabs(along[i]) < 1e-9)
		{
			if (std::fabs(at[i]) > half[i])
			{
				return 1e30;
			}
			continue;
		}
		const double a = (-half[i] - at[i]) / along[i], c = (half[i] - at[i]) / along[i];
		in = std::max(in, std::min(a, c));
		out = std::min(out, std::max(a, c));
	}
	return in <= out ? in : 1e30;
}

/** What is wrong with a place for a picture, or nothing. The player comes after the attack, so what it destroyed is left out. */
std::string Complaint(const CityLayout& city, const BlockIndex& index, const Spot& spot)
{
	double ground = 0.0;
	if (!index.FindGround(spot.Eye.x, spot.Eye.y, spot.Eye.z - 190, spot.Eye.z - 140, ground))
	{
		return "nothing to stand on";
	}
	const Vec3 way = Normalized(spot.At - spot.Eye, {1, 0, 0}), right = Normalized(Cross({0, 0, 1}, way), {0, 1, 0}), up = Cross(way, right);
	const double wide = std::tan(spot.Fov * 0.5 * DegToRad), high = wide * 9.0 / 16.0;
	int seen = 0;
	for (int ray = 0; ray < 15; ++ray)
	{
		const Vec3 to = Normalized(way + right * (wide * (ray % 5 - 2) / 2.5) + up * (high * (ray / 5 - 1) / 1.5), {1, 0, 0});
		double nearest = 1e30;
		for (const Block& b : city.Blocks)
		{
			if (b.When != Moment::Before && b.Material != Surface::Glass)
			{
				nearest = std::min(nearest, Enters(b, spot.Eye, to));
			}
		}
		if (nearest < 90)
		{
			return "something stands right before the lens";
		}
		seen += nearest < 1e29;
	}
	if (seen < 8)
	{
		return "mostly sky";
	}
	return std::any_of(city.Blocks.begin(), city.Blocks.end(), [&](const Block& b) { return b.When != Moment::Before && Gap(b, spot.Eye) < 25; }) ? "a block at the eye" : "";
}
}

int main()
{
	const CityLayout city;
	const CityLayout::Scene& p = city.Places;
	std::printf("%zu blocks\n", city.Blocks.size());
	EXPECT(city.Blocks.size() < 46000);

	EXPECT(Reach(city, p.Sorting, Region::Birch, CityLayout::ListsStorey) < 200);
	EXPECT(Reach(city, p.DrilledColumns, Region::Wreck, CityLayout::ColumnsStorey) < 200);
	EXPECT(Reach(city, p.ShutRoom, Region::Wreck, CityLayout::ShutRoomStorey) < 200);
	EXPECT(Length(p.ShutRoomLamp - p.ShutRoom) < 100); // on its window sill

	// Only the shut room is walled in, and the spots are on a floor.
	BlockIndex index;
	index.Build(city.Blocks);
	for (const Vec3& spot : {p.Sorting, p.DrilledColumns, p.ShutRoom})
	{
		double ground = 0.0;
		EXPECT(index.FindGround(spot.x, spot.y, spot.z - 15, spot.z + 15, ground));
	}
	// Every picture of the tour is taken from a free place and shows something.
	for (const Spot& spot : PictureSpots(city))
	{
		const std::string complaint = Complaint(city, index, spot);
		if (!complaint.empty())
		{
			std::printf("%s: %s\n", spot.Name.c_str(), complaint.c_str());
		}
		EXPECT(complaint.empty());
	}
	const auto canWalkTo = [&](const Vec3& spot)
	{
		return std::any_of(city.Nodes.begin(), city.Nodes.end(), [&](const NavNode& n)
		{
			return Length(n.Position - spot) < 450 && index.CanWalk(n.Position, spot);
		});
	};
	EXPECT(canWalkTo(p.Sorting));
	EXPECT(canWalkTo(p.DrilledColumns));
	EXPECT(!canWalkTo(p.ShutRoom));

	// One walk leads past all of it: down Birch, through the wreck, up to the party room and out.
	const int wake = city.NearestNode(p.WakeUp), party = city.NearestNode(p.PartyCentre), street = city.NearestNode(city.Way.back().Leave);
	const std::vector<int> in = city.FindPath(wake, party), out = city.FindPath(party, street);
	EXPECT(!in.empty());
	EXPECT(!out.empty());
	EXPECT(!city.FindPath(wake, street).empty());
	EXPECT(DistanceToRoute(city, in, p.Sorting) < 500);
	EXPECT(DistanceToRoute(city, in, p.DrilledColumns) < 300);
	EXPECT(DistanceToRoute(city, in, p.ShutRoom) < 1000); // the room opens onto the route, this is its far end
	const auto drilled = [&](int storey)
	{
		return std::any_of(in.begin(), in.end(), [&](int node)
		{
			const NavNode& n = city.Nodes[static_cast<size_t>(node)];
			return n.Where == Region::Wreck && n.Storey == storey && Things(city, n.Position, 600, Surface::Asphalt, Moment::After) > 20;
		});
	};
	EXPECT(drilled(18) && drilled(17) && drilled(16));

	// All of this happened after the blast.
	EXPECT(Things(city, p.DrilledColumns, 300, Surface::Asphalt, Moment::Always) == 0);
	EXPECT(Things(city, p.Sorting, 600, Surface::Light, Moment::Always) >= 2);
	EXPECT(Things(city, p.ShutRoomLamp, 40, Surface::WarmLight, Moment::After) == 1);
	EXPECT(Things(city, p.Cake, 110, Surface::WarmLight, Moment::Always) == 3); // the candles still burn
	return Report();
}
