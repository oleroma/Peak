// What a bullet leaves in what it hits. The numbers of the kinds are those of M_Hole in Content/Python/init_unreal.py.
#pragma once

#include "Ballistics.h"
#include <utility>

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

/** So much of its radius a pool lies beside the wound: it finds its way out on one side of the body, where it can be seen. */
constexpr double PoolAside = .45;

/** What runs out under somebody who lies. It starts where the body comes to rest, not where the man stood when he was hit. */
class BloodPool
{
public:
	static constexpr double DeadMl = 1000.0;      // runs out of the dead without a heart that beats
	static constexpr double DeadMlPerSec = 115.0; // shows beside the body after about three seconds
	static constexpr double StillSeconds = .35, StillCm = 6.0, OtherPoolCm = 30.0;

	/** Wound is the place of the worst one, bled what has left the body since the last step. True once the blood goes into the pool. */
	bool Step(double dt, const Vec3& wound, bool down, bool alive, double bled)
	{
		if (!down)
		{
			*this = BloodPool();
			return false;
		}
		Still = Seen && Length(wound - Rest) < StillCm ? Still + dt : 0.0;
		if (Still <= 0.0)
		{
			Rest = wound;
			Seen = true;
		}
		if (Still < StillSeconds)
		{
			return false;
		}
		const double away = std::hypot(wound.x - Centre.x, wound.y - Centre.y);
		if (!Begun || away > OtherPoolCm)
		{
			Begun = Fresh = true; // a body that was moved starts another
			Centre = wound;
			Ml = 0.0;
		}
		// Quick at first and slower as less is left.
		const double left = alive ? 0.0 : std::max(1.0 - Ml / DeadMl, 0.0);
		Ml += std::max(bled, left > .03 ? DeadMlPerSec * dt * std::min(left * 2.0, 1.0) : 0.0);
		return true;
	}
	/** True once for every pool that begins. */
	bool Starts() { return std::exchange(Fresh, false); }
	const Vec3& Middle() const { return Centre; }
	double Volume() const { return Ml; }

private:
	Vec3 Rest, Centre;
	double Still = 0.0, Ml = 0.0;
	bool Seen = false, Begun = false, Fresh = false;
};
}
