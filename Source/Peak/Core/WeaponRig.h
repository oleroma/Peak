// Which pieces of the real gun models of Assets/manifest/weapons.json are drawn for which part of a gun. Their `place`
// puts sights, bore and grip where Weapons.h has them, so nothing that aims, holds or reloads has to know which is drawn.
// Tools/assets/weapon_preview.py checks that.
#pragma once

#include "WeaponModels.h"

namespace PeakCore
{
/** Asset is null for a gun that has no real model and stays generated. */
struct WeaponRig
{
	const char* Asset;
	const char* Pieces[GunPartCount]; // in the order of GunPart. "" is the whole of the file, null is part of the whole or not there
};

inline const WeaponRig& GetWeaponRig(WeaponId id)
{
	static const WeaponRig Rigs[] = {
		{"Weapons/M4A1", {"", "Bolt", "Magazine", nullptr, nullptr}},
		{"Weapons/AKM", {"", "Bolt", "Magazine", nullptr, nullptr}},
		{"Weapons/MP5A3", {"", "Bolt", "Magazine", nullptr, nullptr}},
		{nullptr, {}}, // the generated one looks more like a Glock than anything that may be used
		{"Weapons/M870", {"", nullptr, nullptr, "Pump", nullptr}}};
	return Rigs[static_cast<int>(id)];
}

/** The shell for the 870 is not a part of its model, so the generated one is drawn with it. */
inline bool KeepsGenerated(WeaponId id, GunPart part) { return id == WeaponId::M870 && part == GunPart::Magazine; }
}
