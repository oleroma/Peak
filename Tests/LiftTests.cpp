#include <cstdio>

#include "Check.h"
#include "LiftDoors.h"

using namespace PeakCore;

int main()
{
	// Held, they open within a few seconds. Let go, they stay, and a tap moves nothing.
	LiftPull pull;
	pull.Update(true, 0.1);
	EXPECT(pull.Open == 0.0);
	pull.Update(false, 0.1);
	EXPECT(pull.Effort == 0.0);
	double seconds = 0.0;
	while (!pull.IsOpen() && seconds < 10.0)
	{
		pull.Update(true, 1.0 / 60.0);
		seconds += 1.0 / 60.0;
		if (seconds > 1.0 && seconds < 1.02)
		{
			const double half = pull.Open;
			EXPECT(half > 0.0 && !pull.Update(false, 1.0) && pull.Open == half);
		}
	}
	std::printf("open after %.1f s\n", seconds);
	EXPECT(seconds > 1.5 && seconds < 4.0);
	EXPECT(!pull.Update(true, 0.1));

	// Before each door there is a place to stand, on the way, from which it can be pulled open.
	const CityLayout city;
	BlockIndex index;
	index.Build(city.Blocks);
	int doors = 0;
	for (const CityLayout::LiftDoor& door : city.LiftDoors)
	{
		++doors;
		EXPECT(door.bOpens);
		const Vec3 feet = door.At.ToWorld({0, 60, 0}), look = door.At.Y * -1.0;
		EXPECT(LiftPull::Reaches(door, feet, look));
		EXPECT(!LiftPull::Reaches(door, feet, door.At.Y));
		EXPECT(!LiftPull::Reaches(door, door.At.ToWorld({0, 200, 0}), look));
		EXPECT(index.CanStand(feet));
		bool near = false;
		for (const NavNode& n : city.Nodes)
		{
			near = near || (n.Where == Region::Birch && n.Storey == door.Storey && Length(n.Position - feet) < 450.0 && index.CanWalk(n.Position, feet));
		}
		if (!near) { std::printf("storey %d: no way to the doors\n", door.Storey); }
		EXPECT(near);
	}
	EXPECT(doors >= 5);
	return Report();
}
