// The figures of the real gun models. That they fit the models is checked by Tools/assets/weapon_preview.py.
#include <string>

#include "Check.h"
#include "WeaponRig.h"

using namespace PeakCore;

int main()
{
	const char* const names[] = {"Weapons/M4A1", "Weapons/AKM", "Weapons/MP5A3", "Weapons/Glock17", "Weapons/M870"};
	for (int i = 0; i < static_cast<int>(WeaponId::Count); ++i)
	{
		const WeaponId id = static_cast<WeaponId>(i);
		const WeaponRig& rig = GetWeaponRig(id);
		const WeaponSpec& spec = GetWeapon(id);
		EXPECT(std::string(rig.Asset) == names[i]);
		// The aiming code may swap these in without anything else noticing.
		EXPECT(rig.SightHeightCm > 1.0 && rig.SightHeightCm < 7.0);
		EXPECT(rig.MuzzleForwardCm > 10.0 && rig.MuzzleForwardCm <= spec.MuzzleForwardCm + .1);
		EXPECT(rig.GripX < 0.0 && rig.GripZ < -5.0 && rig.GripLeanDeg > 5.0 && rig.GripLeanDeg < 40.0);

		// What each action needs for its animation.
		EXPECT(rig.Has(WeaponPiece::Pump) == (spec.Mode == FireMode::Pump));
		EXPECT(rig.Has(WeaponPiece::Bolt) == (spec.Mode == FireMode::Auto));
		EXPECT(rig.Has(WeaponPiece::Slide) == (spec.Mode == FireMode::Semi));
		EXPECT(rig.Has(WeaponPiece::Magazine) == (spec.Mode != FireMode::Pump)); // the shotgun's is a tube

		for (int j = 0; j < static_cast<int>(WeaponPiece::Count); ++j)
		{
			const WeaponPiece piece = static_cast<WeaponPiece>(j);
			EXPECT_NEAR(Length(rig.OffsetOf(piece, 0.0)), 0.0, 1e-12);
			EXPECT_NEAR(Length(rig.OffsetOf(piece, 2.0) - rig.Travel[j]), 0.0, 1e-12); // never past its stop
			EXPECT(rig.Travel[j].x <= 0.0 && rig.Travel[j].y == 0.0 && rig.Travel[j].z <= 0.0); // back or down
		}
	}
	return Report();
}
