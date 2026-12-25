// Stands in until the real house fronts are there: rows are split into lots, but nothing is put on their walls yet.
#pragma once

#include <algorithm>
#include <vector>

#include "Ballistics.h"
#include "Placed.h"

namespace PeakCore
{
struct FrontLot
{
	Frame Foot; // the middle of the lot at the foot of the wall, on the pavement: x to the right as seen from the street, y out of the wall
	double Width = 0.0, Height = 0.0;
	int Kit = 0;
	unsigned Seed = 0;
	bool LitShops = false;
	bool Upper = false; // the part of a tall house that steps back: it stands on a roof and has no shops
};
struct FrontPlan
{
	double From = 0.0, To = 0.0, Height = 0.0; // along the row, from its left end
	int Kit = 0;
	unsigned Seed = 0;
};
struct ShopLight
{
	Vec3 At, Half; // in the frame of the lot
	bool Warm = true;
};
struct FrontSolid
{
	Vec3 Low, High; // in the frame of the lot
	Surface Material = Surface::Concrete;
};

inline std::vector<FrontPlan> PlanRow(double length, unsigned seed)
{
	std::vector<FrontPlan> plans;
	Random luck(seed);
	const int count = std::max(static_cast<int>(length / 760.0), 1);
	for (int n = 0; n < count; ++n)
	{
		plans.push_back({n * length / count, (n + 1) * length / count, 406.4 + 335.0 * (3 + luck.Index(5)) + 120.0, luck.Index(4), seed * 100 + static_cast<unsigned>(n)});
	}
	return plans;
}
inline void BuildFront(const FrontLot&, PlacedList&, std::vector<ShopLight>&) {}
inline void BuildRoof(const FrontLot&, double, PlacedList&) {}
inline void FrontSolids(const FrontLot&, std::vector<FrontSolid>&) {}
}
