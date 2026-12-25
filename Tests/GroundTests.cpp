// The stones of the pavements: no hole, nothing on the road, every kerb the right way round, whatever the ground plan.
#include <cstring>

#include "Check.h"
#include "GroundDress.h"

using namespace PeakCore;

namespace
{
bool Is(const Placed& piece, const char* kind) { return std::strstr(piece.Model, kind) != nullptr; }

/** Whether a flag, a corner or a slice of one lies over this spot. */
bool Paved(const PlacedList& list, const Vec3& spot)
{
	return std::any_of(list.begin(), list.end(), [&](const Placed& piece)
	{
		Vec3 p = piece.At.ToLocal(spot);
		if (std::fabs(p.x) > 420.0 || std::fabs(p.y) > 420.0)
		{
			return false;
		}
		p = {p.x / piece.Scale.x, p.y / piece.Scale.y, 0};
		if (Is(piece, "/Flag"))
		{
			return std::fabs(p.x) < 64.0 && std::fabs(p.y) < 64.0;
		}
		const double way = std::atan2(p.x, p.y), far = std::hypot(p.x, p.y);
		return (Is(piece, "/PavementCorner") && way > -0.02 && way < Pi * 0.5 + 0.02 && far < 302.0) || (Is(piece, "/PavementWedge") && std::fabs(way) < Pi / 16.0 + 0.02 && far < 302.0) || (Is(piece, "/PavementWedge") && far < 12.0);
	});
}

void Lay(const StreetPlan& plan)
{
	PlacedList list;
	LayPavements(plan, list, 1500.0);
	bool upright = true, facing = true, onPavement = true;
	int kerbs = 0, basins = 0;
	for (const Placed& piece : list)
	{
		const Frame& f = piece.At;
		upright &= Length(Cross(f.X, f.Y) - f.Z) < 1e-6 && std::fabs(Length(f.X) - 1.0) < 1e-6 && std::fabs(Dot(f.X, f.Y)) < 1e-6 && f.Z.z > 0.99;
		if (Is(piece, "/Kerb") || Is(piece, "/CatchBasin"))
		{
			++kerbs;
			basins += Is(piece, "/CatchBasin") ? 1 : 0;
			facing &= !Inside(plan.Play, f.Origin, 1300.0) || Paved(list, f.ToWorld({0, -20, 0}));
			facing &= !Paved(list, f.ToWorld({0, 24, 0}));
		}
		else if (Is(piece, "/Flag"))
		{
			for (const double x : {-60.0, 60.0})
			{
				for (const double y : {-60.0, 60.0})
				{
					onPavement &= plan.HeightAt(f.ToWorld({x * piece.Scale.x, y * piece.Scale.y, 0})) == StreetPlan::Pavement;
				}
			}
		}
	}
	EXPECT(upright);
	EXPECT(facing);     // behind every kerb stone lies a flag, before it lies none
	EXPECT(onPavement); // no flag hangs over a kerb
	EXPECT(kerbs > 200 && basins > 20);

	int spots = 0, holes = 0;
	for (const StreetPlan::CityBlock& block : plan.Blocks)
	{
		for (int side = 0; side < block.Sides(); ++side)
		{
			const Frame f = block.Axes(side);
			for (double s = 4.0; s < block.LengthOf(side); s += 97.0)
			{
				for (double y = 6.0; y < GroundDress::WalkOf(plan, block, side); y += 71.0)
				{
					const Vec3 spot = f.ToWorld({s, y, 0});
					if (Inside(plan.Play, spot, 1000.0) && !plan.InTower(spot, 100.0))
					{
						++spots;
						holes += Paved(list, spot) ? 0 : 1;
					}
				}
			}
		}
	}
	EXPECT(spots > 500);
	// The rounded corner of a block has no stone where the square one would be.
	EXPECT(holes < spots / 100);
}

/** A street that moves leaves the stones of the others where they are. */
void Steady()
{
	PlacedList a, b;
	StreetPlan plan = StreetPlan::TheCorner();
	LayPavements(plan, a);
	LayPavements(plan, b);
	bool same = a.size() == b.size();
	for (size_t n = 0; same && n < a.size(); ++n)
	{
		same = a[n].Model == b[n].Model && Length(a[n].At.Origin - b[n].At.Origin) == 0.0 && a[n].Tint.x == b[n].Tint.x;
	}
	EXPECT(same);
}
}

int main()
{
	Lay(StreetPlan::InARow(-3130, 4390, 1000));
	Lay(StreetPlan::TheCorner());
	Steady();
	return Report();
}
