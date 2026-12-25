// Which pieces of the real gun models of Assets/manifest/weapons.json are drawn for which part of a gun. Their `place`
// puts sights, bore and grip where Weapons.h has them, so nothing that aims, holds or reloads has to know which is drawn.
// Tools/assets/weapon_preview.py checks that.
#pragma once

#include "WeaponModels.h"

namespace PeakCore
{
/** Asset is null for a gun that stays generated. */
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
		{"Weapons/Glock17", {"", "Bolt", "Magazine", nullptr, "Trigger"}}, // the generated shape, see build_glock.py
		{"Weapons/M870", {"", nullptr, nullptr, "Pump", nullptr}}};
	return Rigs[static_cast<int>(id)];
}

/** The shell for the 870 is not a part of its model, so the generated one is drawn with it. */
inline bool KeepsGenerated(WeaponId id, GunPart part) { return id == WeaponId::M870 && part == GunPart::Magazine; }

/**
 * What the player finds the front sight by at night: a dead black blade over the post, so that it stands out from its ears and
 * from every wall, with a small glowing dot at its tip, as tritium sights have. The same for the generated guns and the real
 * models, only the post stands a little elsewhere on those. In the gun's frame, cm.
 */
struct SightMark
{
	GunPart On; // the part it moves with
	Vec3 Low, High; // the blade
	Vec3 Dot;       // its middle, on the side of the eye
	double DotCm;   // across
};

inline SightMark FrontMark(WeaponId id, bool real)
{
	struct Post { double Back, Front, Foot; };
	struct Row { GunPart On; Post Generated, Real; double Width, Dot; };
	// Width and dot are 5 to 6.5 and 4 to 5 pixels of a picture 1280 wide, aimed. The farther from the eye, the bigger.
	static const Row Rows[] = {
		{GunPart::Body, {30.74, 31.14, 5.0}, {31.50, 31.85, 5.3}, .32, .25},
		{GunPart::Body, {50.24, 50.66, 4.4}, {54.48, 54.92, 4.4}, .48, .36},
		{GunPart::Body, {27.54, 27.96, 4.2}, {28.05, 28.57, 4.7}, .30, .24},
		{GunPart::Bolt, {12.48, 13.24, 1.3}, {12.48, 13.24, 1.3}, .40, .27},
		{GunPart::Body, {57.05, 58.45, 2.0}, {57.40, 59.40, 2.0}, .46, .38}};
	const Row& row = Rows[static_cast<int>(id)];
	const Post& post = real ? row.Real : row.Generated;
	const double tip = GetWeapon(id).SightHeightCm;
	constexpr double Rim = .03; // black above the dot, so the point of aim stays a sharp edge
	return {row.On, {post.Back, -.5 * row.Width, post.Foot}, {post.Front, .5 * row.Width, tip}, {post.Back, 0, tip - Rim - .5 * row.Dot}, row.Dot};
}
}
