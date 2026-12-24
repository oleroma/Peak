// The real gun models against what the game moves. That they fit the models is checked by Tools/assets/weapon_preview.py.
#include <string>

#include "Check.h"
#include "WeaponRig.h"

using namespace PeakCore;

int main()
{
	for (int i = 0; i < static_cast<int>(WeaponId::Count); ++i)
	{
		const WeaponId id = static_cast<WeaponId>(i);
		const WeaponRig& rig = GetWeaponRig(id);
		if (!rig.Asset)
		{
			continue;
		}
		const auto piece = [&](GunPart part) { return rig.Pieces[static_cast<int>(part)]; };
		EXPECT(piece(GunPart::Body) && std::string(piece(GunPart::Body)).empty());
		// What the hands take or work has to come along with them.
		EXPECT(piece(GunPart::Magazine) || KeepsGenerated(id, GunPart::Magazine));
		EXPECT((GetWeapon(id).Mode == FireMode::Pump) == (piece(GunPart::Handle) != nullptr));
		for (int j = 0; j < GunPartCount; ++j)
		{
			EXPECT(!rig.Pieces[j] || GunHasPart(id, static_cast<GunPart>(j)));
		}
	}
	return Report();
}
