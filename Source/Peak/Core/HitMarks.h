// What a bullet leaves in what it hits. The numbers of the kinds are those of M_Hole in Content/Python/init_unreal.py.
#pragma once

#include "Ballistics.h"

namespace PeakCore
{
enum class MarkKind : uint8_t { Stone, Plaster, Wood, Steel, Cloth, Count };

inline MarkKind MarkKindOf(Surface s)
{
	switch (s)
	{
	case Surface::Drywall:
	case Surface::White:
		return MarkKind::Plaster;
	case Surface::Wood:
		return MarkKind::Wood;
	case Surface::Steel:
		return MarkKind::Steel;
	case Surface::Fabric:
	case Surface::Carpet:
	case Surface::WarmCarpet:
		return MarkKind::Cloth;
	default:
		return MarkKind::Stone;
	}
}

struct MarkLook
{
	double HalfCm;          // of the card, for a rifle bullet
	double Red, Green, Blue; // of what comes to light under the surface
};
inline const MarkLook& LookOf(MarkKind kind)
{
	static const MarkLook Looks[] = {{4.4, .27, .26, .24}, {2.7, .60, .59, .56}, {3.1, .40, .26, .13}, {2.0, .34, .34, .35}, {2.1, .025, .025, .025}};
	return Looks[static_cast<int>(kind)];
}

/** Half the width of the card for a mark, in cm. A bullet that comes out breaks off more than one that goes in. */
inline double MarkHalfCm(Surface s, double joules, bool comesOut)
{
	return LookOf(MarkKindOf(s)).HalfCm * Clamp(std::pow(std::max(joules, 1.0) / 1700.0, .3), .45, 1.25) * (comesOut ? 1.35 : 1.0);
}

/** How far blood has spread on a floor, in cm. It stands two millimetres deep and stops where it dries. */
inline double PoolRadiusCm(double millilitres) { return std::min(std::sqrt(std::max(millilitres, 0.0) / (Pi * .2)), 42.0); }
}
