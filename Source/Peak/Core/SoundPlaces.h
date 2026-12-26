// Places that sound different because of what happened to them: lift shafts, and storeys that hang on their last bars.
#pragma once

#include <algorithm>
#include <cmath>

#include "CityLayout.h"

namespace PeakCore
{
/** Whether a sound there is made between the walls of a lift shaft, which carry it up and down past every storey. */
inline bool InShaft(const CityLayout& city, const Vec3& world)
{
	using W = CityLayout::LiftWell;
	constexpr double Storey = CityLayout::StoreyHeight, Sill = 20.0; // whoever leans in through the door is in it
	const auto well = [](const Vec3& p) { return p.x > W::West && p.x < W::East && p.y > W::Front - Sill && p.y < W::Back; };
	const Vec3 b = city.FrameOf(Region::Birch).ToLocal(world);
	if (well(b))
	{
		return b.z > -20.0 && b.z < CityLayout::BirchStoreys * Storey;
	}
	const Vec3 a = city.FrameOf(Region::Alder).ToLocal(world);
	if (well(a))
	{
		return a.z > CityLayout::AlderLiftLow * Storey - 20.0 && a.z < (CityLayout::AlderLiftTop + 1) * Storey;
	}
	// Cedar's own shaft snapped where the tower folded: one piece in the upper part, one in the lower, see WallShaft.
	const auto snapped = [&](int low, int top)
	{
		const Vec3 p = city.FrameOf(Region::Wreck, low).ToLocal(world);
		return p.x > 800.0 - Sill && p.x < 1176.0 && p.y > -400.0 && p.y < 0.0 && p.z > low * Storey - 20.0 && p.z < (top + 1) * Storey;
	};
	return snapped(15, 20) || snapped(5, 7);
}

/** How much the building complains there: 0 where it stands firm, 1 beside the fold of the fallen tower. */
inline double StrainAt(const CityLayout& city, const Vec3& world)
{
	constexpr double Storey = CityLayout::StoreyHeight;
	// The lower part leans further, and what is next to the fold carries what the fold no longer does.
	for (const bool lower : {true, false})
	{
		const Vec3 p = city.FrameOf(Region::Wreck, lower ? 0 : CityLayout::WreckStoreys).ToLocal(world);
		const double k = p.z / Storey, away = lower ? CityLayout::WreckBreak - k : k - CityLayout::WreckHead, least = lower ? 0.65 : 0.5;
		if (std::max(std::fabs(p.x), std::fabs(p.y)) < CityLayout::HalfWidth + 150.0 && k > 0.0 && k < CityLayout::WreckStoreys && away > 0.0)
		{
			return Clamp(least + 0.4 * (1.0 - away / 4.0), least, 1.0);
		}
	}
	if (city.TowerAt(world) == Region::Birch)
	{
		const double k = city.FrameOf(Region::Birch).ToLocal(world).z / Storey;
		return k > CityLayout::RuinStorey && k < CityLayout::RestaurantStorey + 2 ? 0.25 : 0.0; // Cedar tore these open
	}
	return 0.0;
}

/** How likely a sole slips when it comes down on a floor that leans this much. Up is the way the floor faces. */
inline double SlipChance(double upZ)
{
	const double degrees = std::acos(Clamp(upZ, -1.0, 1.0)) * 180.0 / Pi;
	return degrees > 50.0 ? 0.0 : 0.55 * Ramp(degrees, 5.0, 24.0);
}
}
