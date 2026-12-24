// The places of the second half of the story: can the player get to them, and is the way out still open?
#include <algorithm>

#include "Check.h"
#include "CityLayout.h"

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
}

int main()
{
	const CityLayout city;
	const CityLayout::Scene& p = city.Places;
	std::printf("%zu blocks\n", city.Blocks.size());
	EXPECT(city.Blocks.size() < 28000);

	EXPECT(Reach(city, p.Sorting, Region::Birch, 28) < 200);
	EXPECT(Reach(city, p.DrilledColumns, Region::Wreck, 17) < 200);
	EXPECT(Reach(city, p.Tomas, Region::Wreck, 9) < 200);
	EXPECT(Reach(city, p.MaraEnd, Region::Alder, 7) < 200);
	EXPECT(Reach(city, p.Proof, Region::Alder, 7) < 200);
	EXPECT(Length(p.TomasLamp - p.Tomas) < 100); // within his reach

	// Nobody but Tomas is walled in, and the spots are on a floor.
	BlockIndex index;
	index.Build(city.Blocks);
	for (const Vec3& spot : {p.Sorting, p.DrilledColumns, p.Tomas, p.MaraEnd, p.Proof})
	{
		double ground = 0.0;
		EXPECT(index.FindGround(spot.x, spot.y, spot.z - 15, spot.z + 15, ground));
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
	EXPECT(!canWalkTo(p.Tomas));

	// One walk leads past all of it: down Birch, through the wreck, up to the party room and out.
	const int wake = city.NearestNode(p.WakeUp), party = city.NearestNode(p.MaraEnd), street = city.NearestNode({0, 3000, 0});
	const std::vector<int> in = city.FindPath(wake, party), out = city.FindPath(party, street);
	EXPECT(!in.empty());
	EXPECT(!out.empty());
	EXPECT(!city.FindPath(wake, street).empty());
	EXPECT(DistanceToRoute(city, in, p.Sorting) < 500);
	EXPECT(DistanceToRoute(city, in, p.DrilledColumns) < 300);
	EXPECT(DistanceToRoute(city, in, p.Tomas) < 1000); // his room opens onto the route, he is at its far end
	const auto drilled = [&](int storey)
	{
		return std::any_of(in.begin(), in.end(), [&](int node)
		{
			const NavNode& n = city.Nodes[static_cast<size_t>(node)];
			return n.Where == Region::Wreck && n.Storey == storey && Things(city, n.Position, 600, Surface::Asphalt, Moment::After) > 20;
		});
	};
	EXPECT(drilled(17) && drilled(16) && drilled(13));

	// All of this happened after the blast. The present is not to be seen during the party.
	EXPECT(Things(city, p.DrilledColumns, 300, Surface::Asphalt, Moment::Always) == 0);
	EXPECT(Things(city, p.Sorting, 500, Surface::Light, Moment::After) >= 2);
	EXPECT(Things(city, p.TomasLamp, 40, Surface::WarmLight, Moment::After) == 1);
	EXPECT(Things(city, p.Proof, 40, Surface::White, Moment::After) > 4);
	EXPECT(Things(city, p.Proof, 25, Surface::White, Moment::Always) == 0);
	EXPECT(Things(city, p.Cake, 110, Surface::WarmLight, Moment::Always) == 3); // the candles still burn
	return Report();
}
