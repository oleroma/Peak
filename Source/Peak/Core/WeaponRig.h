// The real models of the guns: where their sights, muzzles and grips are, and how far their moving pieces go.
// Measured on the models of Assets/manifest/weapons.json after their `place`, by Tools/assets/weapon_preview.py.
// Same frame as Weapons.h: centimetres, x forward along the bore, y right, z up, origin at the bore over the trigger.
#pragma once

#include "Weapons.h"

namespace PeakCore
{
enum class WeaponPiece { Magazine, Bolt, Slide, Pump, Trigger, Count };

inline const char* NameOf(WeaponPiece piece)
{
	static const char* const Names[] = {"Magazine", "Bolt", "Slide", "Pump", "Trigger"};
	return Names[static_cast<int>(piece)];
}

struct WeaponRig
{
	const char* Asset;      // in Assets/manifest
	double SightHeightCm;   // use instead of WeaponSpec's while the real model is drawn
	double MuzzleForwardCm; // likewise
	double GripX, GripZ, GripLeanDeg; // the middle of the grip at the height of the palm, and how far its lower end leans back
	/** From closed to fully open or, for the magazine, clear of the gun. Zero for what the model has no piece for. */
	Vec3 Travel[static_cast<int>(WeaponPiece::Count)];

	bool Has(WeaponPiece piece) const
	{
		const Vec3& way = Travel[static_cast<int>(piece)];
		return Dot(way, way) > 0.0;
	}
	/** 0 is closed, seated or released, 1 fully open, out or pulled. */
	Vec3 OffsetOf(WeaponPiece piece, double share) const
	{
		return Travel[static_cast<int>(piece)] * std::min(std::max(share, 0.0), 1.0);
	}
};

inline const WeaponRig& GetWeaponRig(WeaponId id)
{
	// Magazine, bolt, slide, pump, trigger.
	static const WeaponRig Rigs[] = {
		{"Weapons/M4A1", 4.50, 39.71, -5.4, -9.5, 31, {{0, 0, -22}, {-7, 0, 0}, {}, {}, {}}},
		{"Weapons/AKM", 5.70, 57.0, -5.5, -7.9, 21, {{0, 0, -26}, {-8, 0, 0}, {}, {}, {}}},
		{"Weapons/MP5A3", 5.22, 33.0, -6.3, -10.6, 28, {{0, 0, -24}, {-5, 0, 0}, {}, {}, {}}},
		{"Weapons/Glock17", 1.70, 14.0, -3.3, -6.3, 11, {{-2, 0, -13}, {}, {-4.5, 0, 0}, {}, {-.5, 0, 0}}},
		{"Weapons/M870", 1.78, 61.0, -5.6, -8.4, 23, {{}, {}, {}, {-9, 0, 0}, {}}}};
	return Rigs[static_cast<int>(id)];
}
}
