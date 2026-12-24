// People as they are drawn. Everything is measured on the hit capsules of Anatomy.h and the gear of Gear.h, and each
// piece moves with the capsule it stands for, so what you see leaning out is still what can be shot. Only the forearms
// and hands follow the gun instead: the capsules end in the air next to it.
#pragma once

#include "Gear.h"
#include "Shapes.h"
#include "Weapons.h"

namespace PeakCore
{
enum class BodyPiece : uint8_t
{
	Head, Torso, Pelvis, LeftUpperArm, RightUpperArm, LeftForearm, RightForearm, LeftHand, RightHand,
	LeftThigh, RightThigh, LeftShin, RightShin, LeftFoot, RightFoot, Count
};

/** The player is dressed like a guest, with finer hands: their own fill the lower half of the screen. */
enum class Attire : uint8_t { Player, Guest, GuestLongHair, Crew, Count };

/** What a hand is doing. The fingers are part of the mesh, so each of these is a mesh of its own. */
enum class HandShape : uint8_t { Relaxed, RifleGrip, PistolGrip, Cradle, PistolSupport, Count };

/** Finishes of a body: those of the gear in the order of GearFinish, then what a guest shows. */
namespace BodySlot
{
enum Slot { Cloth, Knit, Carrier, Pouch, Shell, Rubber, Lens, Skin, Hair, EyeWhite, Shirt, Trousers, Leather, Count };
}

namespace BodyShapes
{
using namespace Shapes;

inline double Hill(double value, double middle, double width)
{
	const double t = (value - middle) / width;
	return std::exp(-t * t);
}

// ---------------------------------------------------------------- head

struct HeadRow
{
	double Z, Front, Back, Side;
};
/** From the throat around the chin up to the crown, on an axis over the neck. The eyes sit where the goggles are. */
inline constexpr HeadRow HeadRows[] = {
	{157.4, 4.0, 5.4, 4.0}, {154.8, 7.2, 5.4, 2.9}, {155.0, 8.4, 5.6, 3.9}, {156.1, 9.0, 6.2, 5.0}, {157.6, 8.75, 7.0, 5.8},
	{158.7, 9.15, 7.6, 6.2}, {159.4, 9.05, 8.0, 6.45}, {160.1, 9.3, 8.3, 6.65}, {161.3, 9.15, 8.7, 6.95}, {162.6, 9.2, 9.1, 7.2},
	{164.0, 9.1, 9.5, 7.3}, {165.3, 9.0, 9.8, 7.35}, {166.5, 8.95, 10.0, 7.4}, {167.8, 9.35, 10.1, 7.45}, {169.4, 9.5, 10.1, 7.6},
	{171.6, 9.35, 10.0, 7.65}, {174.2, 8.6, 9.5, 7.3}, {176.2, 6.9, 8.2, 6.2}, {177.8, 4.3, 5.8, 4.2}};
inline constexpr int HeadRowCount = static_cast<int>(sizeof(HeadRows) / sizeof(HeadRows[0]));
inline constexpr double Crown = 178.5, EyeLine = 166.0;

/** A point of the head, angle 0 in the middle of the face, positive to the right. Flat faces are for under a mask. */
inline Vec3 HeadPoint(double angle, const HeadRow& row, double features, double grow = 0.0)
{
	const double c = std::cos(angle), s = std::sin(angle);
	const auto round = [](double v) { return std::copysign(std::pow(std::fabs(v), .9), v); };
	Vec3 p{round(c) * ((c > 0.0 ? row.Front : row.Back) + grow), round(s) * (row.Side + grow), row.Z};
	if (c > 0.0 && features > 0.0)
	{
		const double y = std::fabs(p.y), z = p.z;
		const double nose = z < 161.9 ? 0.0 : Lerp(2.2, .35, Ramp(z, 162.4, 166.8)) * Ramp(z, 161.2, 162.4) * (1.0 - Ramp(z, 166.8, 168.0));
		double out = nose * Hill(y, 0.0, Lerp(1.5, .85, Ramp(z, 162.0, 165.0)));
		out -= 1.25 * Hill(y, 3.1, 1.6) * Hill(z, EyeLine, 1.25);
		out += .4 * Hill(y, 2.8, 2.6) * Hill(z, 168.1, 1.0);
		out += .4 * Hill(y, 4.9, 1.6) * Hill(z, 163.3, 1.6);
		out -= .4 * Hill(y, 0.0, 2.9) * Hill(z, 159.4, .4);
		out += .16 * Hill(y, 0.0, 2.2) * (Hill(z, 160.1, .5) + Hill(z, 158.7, .5));
		out -= .35 * Hill(y, 5.4, 1.4) * Hill(z, 159.5, 1.6);
		p.x += out * features;
	}
	return p;
}

inline HeadRow HeadRowAt(double z)
{
	for (int i = 3; i < HeadRowCount; ++i)
	{
		const HeadRow &a = HeadRows[i - 1], &b = HeadRows[i];
		if (z <= b.Z)
		{
			const double t = Clamp((z - a.Z) / (b.Z - a.Z), 0.0, 1.0);
			return {z, Lerp(a.Front, b.Front, t), Lerp(a.Back, b.Back, t), Lerp(a.Side, b.Side, t)};
		}
	}
	const HeadRow& last = HeadRows[HeadRowCount - 1];
	const double t = std::sqrt(Clamp((Crown - z) / (Crown - last.Z), 0.0, 1.0));
	return {z, last.Front * t, last.Back * t, last.Side * t};
}

/** Angles around the head, closer together over the face. */
inline double HeadAngle(int i, int around)
{
	const double t = 2.0 * Pi * i / around;
	return t - .4 * std::sin(t);
}

/** Without features it is the plain shape for under a balaclava. */
inline Solid Skull(int around, double features, double upTo = 200.0)
{
	std::vector<ShapeRing> rings;
	for (const HeadRow& row : HeadRows)
	{
		if (row.Z > upTo)
		{
			return Loft(rings); // the rest is under a helmet
		}
		if (features <= 0.0 && rings.size() > 2 && row.Z - rings.back().front().z < 2.4)
		{
			continue; // nothing to see between the mask and the goggles
		}
		ShapeRing ring;
		for (int i = 0; i < around; ++i)
		{
			ring.push_back(HeadPoint(HeadAngle(i, around), row, features));
		}
		rings.push_back(ring);
	}
	rings.push_back({{-.8, 0, Crown}});
	return Loft(rings);
}

/** Hair as a shell over the skull. Its edge runs from the forehead over the ears to the nape. */
inline Solid HairCap(bool longHair)
{
	constexpr int Around = 18, Rows = 5;
	std::vector<ShapeRing> rings;
	for (int row = 0; row < Rows; ++row)
	{
		const double t = static_cast<double>(row) / Rows;
		ShapeRing ring;
		for (int i = 0; i < Around; ++i)
		{
			const double angle = HeadAngle(i, Around), side = std::fabs(angle > Pi ? angle - 2.0 * Pi : angle) * RadToDeg;
			double edge = side < 48 ? 172.9 - .012 * side : side < 72 ? Lerp(172.3, 166.5, Ramp(side, 48, 72)) : side < 100 ? 166.8 : Lerp(166.8, 160.4, Ramp(side, 100, 135));
			double thick = row == 0 ? -.35 : 1.0 - .35 * t;
			if (longHair && side > 60.0)
			{
				edge = Lerp(166.5, 150.5, Ramp(side, 60, 84));
				thick = row == 0 ? .3 : Lerp(1.9, .9, t);
			}
			const double z = Lerp(edge, Crown - .4, std::sin(t * Pi / 2));
			HeadRow at = HeadRowAt(std::max(z, 163.0)); // below the ears long hair hangs straight
			at.Z = z;
			ring.push_back(HeadPoint(angle, at, 0.0, thick) + Vec3{0, 0, .55 * t});
		}
		rings.push_back(ring);
	}
	rings.push_back({{-.8, 0, Crown + .6}});
	return Loft(rings);
}

/** A band bent around the z axis: goggles, straps, belts. Half heights are given per degree from the front. */
template <typename Height>
inline Solid Arc(const Vec3& centre, double radiusX, double radiusY, double halfAngleDeg, int pieces, double thickness, const Height& height)
{
	std::vector<ShapeRing> rings;
	const bool circle = halfAngleDeg >= 180.0;
	for (int i = 0; i < pieces + (circle ? 0 : 1); ++i)
	{
		const double degrees = Lerp(-halfAngleDeg, halfAngleDeg, static_cast<double>(i) / pieces), a = degrees * DegToRad;
		const double h = height(degrees), bevel = std::min(thickness, h) * .4;
		const auto at = [&](double out, double up) { return centre + Vec3{(radiusX - out) * std::cos(a), (radiusY - out) * std::sin(a), up}; };
		rings.push_back({at(thickness, h - bevel), at(thickness, -h + bevel), at(bevel, -h), at(0, -h + bevel), at(0, h - bevel), at(bevel, h)});
	}
	return Loft(rings, circle);
}

inline void AddNeck(ShapeBuilder& body, int slot)
{
	body.Add(Limb({{{-1.6, 0, 143}, 7.4, 6.8}, {{-1.4, 0, 147}, 5.9, 5.9}, {{-.2, 0, 155}, 5.4, 5.7}, {{.2, 0, 159}, 5.4, 5.8}}, {1, 0, 0}, 9), slot, 80);
}

inline ShapeMesh GuestHead(bool longHair)
{
	using namespace BodySlot;
	ShapeBuilder body;
	AddNeck(body, Skin);
	body.Add(Skull(20, 1.0), Skin, 80);
	for (const double side : {-1.0, 1.0})
	{
		if (!longHair)
		{
			body.Add(Ball({}, {1.75, .75, 3.0}, 7, 4).Pitch(-12).Warp([&](const Vec3& p) { return Vec3{p.x - .9, side * (7.75 + p.y - p.x * .3), p.z + 164.4}; }), Skin, 80);
		}
		body.Add(Ball({7.35, 3.1 * side, EyeLine}, {1.2, 1.3, .95}, 8, 4), EyeWhite, 80);
		body.Add(Ball({8.25, 3.05 * side, EyeLine}, {.45, .58, .58}, 6, 4), Hair, 80);
		// Half of the line between the lips.
		body.Add(Wire({{8.75, 0, 159.42}, {8.6, 1.2 * side, 159.45}, {7.95, 2.5 * side, 159.3}}, {.24, .22, .1}, {0, 0, 1}, 5), Hair, 80);
		// Eyelid and eyebrow give the eyes a direction to look in.
		body.Add(Wire({{8.0, 1.75 * side, EyeLine + .25}, {8.6, 2.5 * side, EyeLine + .85}, {8.35, 3.7 * side, EyeLine + .85}, {7.3, 4.6 * side, EyeLine + .1}}, {.28, .42, .42, .25}, {0, 0, 1}, 6, .5, .5), Skin, 80);
		body.Add(Limb({{{9.55, 1.4 * side, 168.0}, .2, .38}, {{9.35, 3.0 * side, 168.5}, .22, .4}, {{8.1, 4.9 * side, 168.0}, .18, .2}}, {0, 0, 1}, 6, .5, .5), Hair, 80);
	}
	body.Add(HairCap(longHair), Hair, 80);
	return body.Result();
}

/** Balaclava, helmet, goggles, mask and ear protection. */
inline ShapeMesh CrewHead()
{
	using namespace BodySlot;
	ShapeBuilder body;
	AddNeck(body, Knit);
	body.Add(Skull(12, 0, 172), Knit, 80);
	// The shell stands high over the brow, clears the ear cups and reaches down to the nape.
	constexpr int Around = 14, Rows = 5;
	const Vec3 centre{-.2, 0, 171.4}, radii{12.8, 11.6, 10.1};
	std::vector<ShapeRing> shell{{centre + Vec3{0, 0, radii.z}}};
	for (int row = 1; row <= Rows + 1; ++row)
	{
		ShapeRing ring;
		for (int i = 0; i < Around; ++i)
		{
			const double a = 2.0 * Pi * i / Around, side = std::fabs(a > Pi ? a - 2.0 * Pi : a) * RadToDeg;
			const double brim = side < 40 ? 170.6 : side < 70 ? Lerp(170.6, 169.4, Ramp(side, 40, 70)) : side < 105 ? 169.4 : Lerp(169.4, 163.2, Ramp(side, 105, 140));
			const double lowest = std::acos(Clamp((brim - centre.z) / radii.z, -1.0, 1.0));
			const double polar = lowest * std::min(row, Rows) / Rows, in = row > Rows ? .9 : 0.0;
			const double flare = row >= Rows ? .15 : 0.0;
			ring.push_back(centre + Vec3{(radii.x - in + flare) * std::sin(polar) * std::cos(a), (radii.y - in + flare) * std::sin(polar) * std::sin(a), radii.z * std::cos(polar)});
		}
		shell.push_back(ring);
	}
	body.Add(Loft(shell).Pitch(4, centre), Shell, 60);
	body.AddBoth(SharpBox({-6.6, 10.7, 169.9}, {5.4, 11.95, 171.6}), Rubber);                  // rails
	body.Add(Plate({{10.4, 172.6}, {12.9, 171.9}, {12.7, 175.0}, {10.9, 177.2}, {9.6, 176.4}}, -2.0, 2.0, .35), Rubber); // night vision mount
	// Goggles: a frame that thins out towards the ear cups, the lens standing proud of it, a notch for the nose.
	body.Add(Arc({2.6, 0, 165.5}, 9.4, 9.1, 84, 8, 2.6, [](double d) { return 3.7 - 1.7 * Ramp(std::fabs(d), 50, 84); }), Rubber, 60);
	body.Add(Arc({2.8, 0, 165.7}, 9.45, 9.15, 58, 6, 1.0, [](double d) { return 2.55 - .9 * Hill(d, 0, 9) * .6 - 1.0 * Ramp(std::fabs(d), 44, 58); }), Lens, 70);
	// Mask: follows the jaw, with a ridge over nose and chin and a filter on each cheek.
	std::vector<ShapeRing> mask;
	constexpr int Steps = 8;
	for (int i = 0; i <= Steps; ++i)
	{
		const double a = Lerp(-88.0, 88.0, static_cast<double>(i) / Steps), edge = std::fabs(a) > 80 ? .35 : 1.0;
		const double top = Lerp(163.4, 161.6, Ramp(std::fabs(a), 0, 60)), low = Lerp(153.9, 157.0, Ramp(std::fabs(a), 20, 88));
		ShapeRing ring;
		for (int k = 0; k < 5; ++k)
		{
			const double t = k / 4.0, z = Lerp(low, top, t);
			const double ridge = 1.5 * Hill(a, 0, 16) * Ramp(t, 0, .35);
			ring.push_back(HeadPoint(a * DegToRad, HeadRowAt(std::max(z, 155.2)), 0, k == 0 || k == 4 ? .2 : 1.35 * edge) + Vec3{ridge, 0, std::min(z - 155.2, 0.0)});
		}
		ring.push_back(HeadPoint(a * DegToRad, HeadRowAt(158.5), 0, -1.2));
		mask.push_back(ring);
	}
	body.Add(Loft(mask), Rubber, 70);
	for (const double side : {-1.0, 1.0})
	{
		body.Add(Lathe({{-.6, 2.1}, {1.2, 2.0}, {.9, 1.3}}, 7).Warp([&](const Vec3& p)
		{
			return RotateAround(p, {0, 0, 1}, 48 * side * DegToRad) + Vec3{8.0, 5.6 * side, 157.8};
		}), Rubber, 40);
	}
	// Ear cups with their hollow outer face, and the band to the helmet rail.
	const auto cup = [](const Vec3& p) { return Vec3{-.6 + p.y * .8, 8.0 + p.x, 163.4 + p.z}; };
	body.AddBoth(Lathe({{0, 3.8}, {2.9, 4.4}, {4.2, 3.4}, {4.0, 2.0}}, 8).Warp(cup), Rubber, 40);
	body.AddBoth(Limb({{{-.6, 11.2, 166.5}, .5, .9}, {{-.6, 11.7, 170.5}, .4, .8}}, {1, 0, 0}, 4), Rubber);
	return body.Result();
}

// ---------------------------------------------------------------- torso

struct TorsoRow
{
	double Z, Side, Front, Back;
};
inline Solid Trunk(const std::vector<TorsoRow>& rows, int around, double power = 2.35)
{
	std::vector<Slice> slices;
	for (const TorsoRow& row : rows)
	{
		slices.push_back({{0, 0, row.Z}, row.Side, row.Back, power, {0, 0, 1}, row.Front / row.Back});
	}
	return Limb(slices, {1, 0, 0}, around);
}

inline ShapeMesh GuestTorso()
{
	using namespace BodySlot;
	ShapeBuilder body;
	// Open below the waist like a shirt worn loose, with a little fullness over the belt.
	body.Add(Trunk({{96.5, 18.0, 11.9, 12.4}, {97.0, 18.9, 12.7, 13.2}, {103, 18.2, 12.2, 12.2}, {108, 17.2, 11.6, 11.0}, {114, 17.0, 11.5, 10.6}, {121, 17.9, 11.9, 11.2}, {128, 19.2, 12.4, 12.0}, {134, 20.2, 12.2, 12.3},
		{139, 21.0, 11.0, 12.0}, {143, 20.4, 9.2, 11.2}, {146, 17.0, 7.6, 10.0}, {148.2, 12.0, 6.4, 8.6}, {149.6, 7.6, 5.6, 7.6}}, 16), Shirt, 80);
	// Collar, the strip with the buttons, a breast pocket.
	body.Add(Arc({-1.3, 0, 149.6}, 7.4, 7.3, 172, 10, .9, [](double d) { return Lerp(1.0, 2.0, Ramp(std::fabs(d), 0, 90)); })
		.Warp([](const Vec3& p) { return Vec3{p.x, p.y, p.z - .28 * std::max(p.x + 1.3, 0.0)}; }), Shirt, 60);
	body.Add(Limb({{{6.6, 0, 147.0}, 1.0, .35}, {{9.6, 0, 142.5}, 1.3, .4}, {{11.2, 0, 139}, 1.4, .4}, {{12.5, 0, 131}, 1.4, .4}, {{11.95, 0, 119}, 1.4, .4},
		{{11.65, 0, 112}, 1.4, .4}, {{12.3, 0, 103}, 1.4, .4}, {{12.75, 0, 97.2}, 1.4, .4}}, {1, 0, 0}, 6), Shirt, 40);
	body.Add(BevelBox({-.3, -4.6, -4.8}, {.35, 4.6, 4.8}, .25).Warp([](const Vec3& p) { return Vec3{11.6 + p.x - .035 * p.y * p.y - .12 * (p.y + p.z * .4), 8.6 + p.y * .95, 132.5 + p.z}; }), Shirt);
	return body.Result();
}

/** A plate bag: the outline of Gear.h with the shooter's cut, bent around the chest. */
inline Solid PlateBag(double x0, double x1, double low, double high, double wide, double top)
{
	const double cut = Lerp(low, high, .56);
	return Bar({{-wide + 1.2, low}, {wide - 1.2, low}, {wide, low + 1.4}, {wide, cut}, {top, high - 1.5}, {top - 1.4, high}, {-top + 1.4, high}, {-top, high - 1.5}, {-wide, cut}, {-wide, low + 1.4}}, x0, x1, .8)
		.Warp([&](const Vec3& p) { return Vec3{p.x - (x0 > 0.0 ? 1.0 : -1.0) * .011 * p.y * p.y - (x0 > 0.0 ? .20 : 0.0) * std::max(p.z - cut, 0.0), p.y, p.z}; });
}

inline ShapeMesh CrewTorso()
{
	using namespace BodySlot;
	ShapeBuilder body;
	body.Add(Trunk({{100, 16.6, 11, 11}, {130, 19.6, 11.9, 11.9}, {136, 20.5, 11.4, 12.0}, {140, 20.8, 10.4, 11.6},
		{143.5, 19.8, 8.8, 10.8}, {146.2, 16.2, 7.2, 9.6}, {149.6, 7.4, 5.4, 7.4}}, 14), Cloth, 80);
	body.Add(PlateBag(10.6, 14.6, 113, 143, 12.5, 8.6), Carrier);
	body.Add(PlateBag(-15.0, -11.0, 113, 143, 12.5, 9.4), Carrier);
	body.Add(Trunk({{106.8, 17.8, 11.9, 12.0}, {107.4, 18.5, 12.7, 12.8}, {120.2, 18.7, 12.9, 12.9}, {120.9, 18.0, 12.1, 12.1}}, 14, 2.6), Carrier, 60); // side straps
	body.AddBoth(Strip({{10.0, 141.0}, {8.0, 147.0}, {2.0, 151.0}, {-6.5, 150.4}, {-11.8, 145.0}, {-13.0, 140.0}}, 1.5, 5.6, 10.8), Carrier, 60);
	for (const double z : {131.4, 135.8})
	{
		// Webbing across the chest, following the slope of the plate.
		body.Add(SharpBox({-.3, -8.2, -.95}, {.45, 8.2, .95}).Warp([&](const Vec3& p)
		{
			return Vec3{14.55 + p.x - .011 * p.y * p.y - .20 * std::max(z + p.z - 129.8, 0.0), p.y, z + p.z};
		}), Pouch);
	}
	for (const double y : {-8.1, 0.0, 8.1})
	{
		// A pouch bulges in the middle, and its flap laps over the front.
		const double yaw = y * .022, x = 16.2 - .011 * y * y;
		const auto place = [&](const Vec3& p) { return RotateAround(p, {0, 0, 1}, yaw) + Vec3{x, y, 115.6}; };
		body.Add(BevelBox({-2.0, -3.7, -8}, {1.9, 3.7, 7.0}, .7).Warp(place), Pouch);
		body.Add(Plate({{-2.0, 8.3}, {1.9, 8.0}, {2.5, 7.2}, {2.45, 2.6}, {-2.0, 2.4}}, -3.85, 3.85, .25).Warp(place), Pouch);
	}
	// Radio behind the left arm, its antenna clear of helmet and shoulder.
	body.Add(BevelBox({-15.6, -18.9, 113.5}, {-10.4, -12.3, 128.5}, .8), Pouch);
	body.Add(SharpBox({-14.8, -18.2, 128}, {-11.4, -13.6, 131}), Rubber);
	body.Add(Wire({{-13.8, -16.6, 130}, {-14.2, -16.9, 146}, {-14.9, -17.4, 159}}, {.6, .45, .35}, {1, 0, 0}, 5), Rubber);
	return body.Result();
}

inline ShapeMesh Pelvis(bool crew)
{
	using namespace BodySlot;
	ShapeBuilder body;
	const int cloth = crew ? static_cast<int>(Cloth) : static_cast<int>(Trousers);
	body.Add(Trunk({{83.5, 3.0, 3.0, 4.0}, {86, 7.5, 5.4, 7.4}, {90, 13.2, 8.2, 10.4}, {94.5, 17.0, 10.3, 12.0}, {99, 17.7, 11.4, 12.0}, {104.5, 16.6, 11.0, 11.0}}, 14), cloth, 80);
	if (crew)
	{
		body.Add(Arc({0, 0, 102}, 13.2, 19.6, 180, 10, 2.2, [](double) { return 2.3; }), Rubber, 60);
		body.Add(SharpBox({12.4, -2.8, 99.8}, {13.9, 2.8, 104.2}), Rubber);
		body.Add(BevelBox({-17.4, -5, 96}, {-11.8, 11, 106}, 1.1), Pouch);                           // first aid
		body.AddBoth(BevelBox({-6.5, 17.4, 95.8}, {1.5, 21.2, 104.6}, .9), Pouch);
	}
	return body.Result();
}

// ---------------------------------------------------------------- limbs
// Drawn along their own bone: z runs up it, from the wrist to the elbow or from the ankle to the knee, x is the front.

inline constexpr double UpperArmLength = 26.0, ForearmLength = 26.0, ThighLength = 42.1, ShinLength = 42.2;

inline ShapeMesh UpperArm(bool crew, double side)
{
	using namespace BodySlot;
	ShapeBuilder body;
	const int cloth = crew ? static_cast<int>(Cloth) : static_cast<int>(Shirt);
	body.Add(Limb({{{0, 0, 0}, 4.35, 4.5}, {{.3, 0, 8}, 4.7, 5.1}, {{.4, .1 * side, 14}, 5.0, 5.5}, {{.1, .3 * side, 20}, 5.7, 6.1}, {{0, .1 * side, 23}, 5.8, 6.1}, {{-.2, -.5 * side, 26}, 5.1, 5.7}}, {1, 0, 0}, crew ? 9 : 11, .9, .7), cloth, 80);
	if (crew)
	{
		body.Add(Limb({{{-.8, 0, -2.4}, 3.0, 3.1}, {{-1.5, 0, 1.0}, 4.4, 4.5}, {{-1.0, 0, 4.4}, 3.4, 3.6}}, {1, 0, 0}, 7, .4, .3), Rubber, 80); // elbow pad
	}
	return body.Result();
}

inline ShapeMesh Forearm(bool crew)
{
	using namespace BodySlot;
	ShapeBuilder body;
	const int cloth = crew ? static_cast<int>(Cloth) : static_cast<int>(Shirt);
	const double z = ForearmLength;
	body.Add(Limb({{{0, 0, 1.6}, 2.9, 2.7}, {{0, 0, 2.0}, 3.3, 3.1}, {{0, 0, 4.8}, 3.35, 3.15}, {{0, 0, 5.4}, 3.2, 3.0}, {{0, 0, z - 9}, 4.5, 4.4}, {{0, 0, z - 4}, 4.7, 4.6}, {{0, 0, z}, 4.4, 4.5}}, {1, 0, 0}, crew ? 10 : 12, 0, .9), cloth, 80);
	return body.Result();
}

inline ShapeMesh Thigh(bool crew, double side)
{
	using namespace BodySlot;
	ShapeBuilder body;
	const double z = ThighLength;
	const int cloth = crew ? static_cast<int>(Cloth) : static_cast<int>(Trousers);
	body.Add(Limb({{{0, 0, 0}, 5.7, 5.8}, {{.5, .2 * side, 12}, 6.7, 7.0}, {{.7, .4 * side, 22}, 7.6, 8.0}, {{.5, .3 * side, 32}, 8.4, 8.8}, {{0, 0, z - 2}, 8.7, 9.4}, {{-.3, 0, z + 2}, 8.1, 9.2}}, {1, 0, 0}, crew ? 10 : 12, .85, .6), cloth, 80);
	if (crew && side > 0.0)
	{
		// Drop holster with the pistol's grip out at the back, a strap around the leg.
		body.Add(Plate({{-1.6, 39}, {5.0, 38.6}, {5.2, 34}, {4.2, 32}, {3.8, 22.5}, {2.9, 21.4}, {-.9, 21.4}, {-1.7, 22.6}}, 7.7, 11.6, .7), Rubber);
		body.Add(Plate({{-1.2, 40.6}, {-1.5, 37.4}, {-7.6, 39.8}, {-8.6, 41.4}, {-7.6, 43.4}, {-6.6, 43.6}}, 8.3, 11.0, .5), Shell);
		body.Add(Arc({.6, .3, 27}, 8.7, 8.3, 180, 8, 1.0, [](double) { return 1.5; }), Rubber, 60);
	}
	else if (crew)
	{
		body.Add(BevelBox({-5.6, -9.6, 17}, {5.4, -6.4, 30}, .9), Cloth);                            // cargo pocket
	}
	return body.Result();
}

inline ShapeMesh Shin(bool crew)
{
	using namespace BodySlot;
	ShapeBuilder body;
	const double z = ShinLength;
	if (crew)
	{
		body.Add(Limb({{{0, 0, 11.6}, 4.9, 4.9}, {{0, 0, 12.4}, 5.6, 5.6}, {{-.4, 0, 17}, 5.7, 5.9}, {{-1.0, 0, 26}, 5.7, 6.3}, {{0, 0, z}, 5.6, 5.7}}, {1, 0, 0}, 10, 0, .9), Cloth, 80);
		body.Add(Limb({{{.4, 0, -4}, 4.2, 4.8}, {{.2, 0, 2}, 4.3, 4.6}, {{-.1, 0, 12.6}, 5.0, 5.3}}, {1, 0, 0}, 10), Rubber, 60); // boot shaft
		// Kneecap: a hard shell.
		body.Add(Ball({3.9, 0, z - 1.2}, {4.4, 6.2, 8.2}, 8, 5).Warp([](const Vec3& p) { return Vec3{p.x > 6.6 ? 6.6 + (p.x - 6.6) * .6 : p.x, p.y, p.z}; }), Rubber, 80);
	}
	else
	{
		body.Add(Limb({{{.4, 0, -3.2}, 5.1, 5.5}, {{.3, 0, -2.8}, 5.4, 5.9}, {{0, 0, 6}, 5.0, 5.4}, {{-.5, 0, 16}, 5.1, 5.6}, {{-.8, 0, 27}, 5.4, 6.0}, {{-.4, 0, 35}, 5.4, 5.8}, {{0, 0, z}, 5.6, 5.7}}, {1, 0, 0}, 12, 0, .9), Trousers, 80);
	}
	return body.Result();
}

/** The ground is 8 cm below the ankle. */
inline ShapeMesh Foot(bool crew, double side)
{
	using namespace BodySlot;
	ShapeBuilder body;
	struct Row { double X, Bottom, Top, Side, Off; };
	const double high = crew ? 1.0 : 0.0;
	const Row rows[] = {{-6.0, -6.6, -1.2, 2.2, 0}, {-5.3, -7.0, 1.2 + high, 3.2, 0}, {-2.0, -7.0, 3.2 + high, 3.8, 0}, {1.0, -7.0, 3.2 + high, 3.8, 0}, {5.0, -7.0, .1 + high, 3.8, .1}, {9.0, -7.0, -2.3 + high * .6, 4.3, .2},
		{14.0, -7.0, -3.4 + high * .5, 4.6, .1}, {17.6, -6.9, -4.2 + high * .4, 3.9, -.2}, {19.4, -6.7, -5.1 + high * .3, 2.4, -.5}};
	std::vector<Slice> upper;
	std::vector<ShapeRing> sole(2);
	for (const Row& row : rows)
	{
		upper.push_back({{row.X, row.Off * side, (row.Bottom + row.Top) / 2}, row.Side, (row.Top - row.Bottom) / 2, 2.4, {1, 0, 0}});
	}
	body.Add(Limb(upper, {0, 0, 1}, crew ? 8 : 9, 0, .35), crew ? static_cast<int>(Rubber) : static_cast<int>(Leather), 80);
	const double levels[2][2] = {{-6.6, .35}, {-8.0, .4}};
	for (size_t level = 0; level < sole.size(); ++level)
	{
		for (const double y : {1.0, -1.0})
		{
			for (int i = 0; i < 9; ++i)
			{
				const Row& row = rows[y > 0 ? i : 8 - i];
				const double grow = levels[level][1], end = row.X < -5.9 ? -grow : row.X > 19 ? grow : 0.0;
				const double arch = level == 1 && row.X > .5 && row.X < 6 ? .7 : 0.0;
				sole[level].push_back({row.X + end, row.Off * side + y * (row.Side + grow), levels[level][0] + arch});
			}
		}
	}
	body.Add(Loft(sole), crew ? static_cast<int>(Rubber) : static_cast<int>(Leather), 50);
	return body.Result();
}

// ---------------------------------------------------------------- hands
// A gripping hand is drawn around what it holds: the origin is in the middle of the grip or handguard.

/** One finger through its joints. */
inline Solid Finger(const std::vector<Vec3>& joints, double radius, const Vec3& hint, bool fine)
{
	std::vector<double> radii;
	for (size_t i = 0; i < joints.size(); ++i)
	{
		radii.push_back(radius * Lerp(1.08, .84, static_cast<double>(i) / static_cast<double>(joints.size() - 1)));
	}
	return Wire(joints, radii, hint, fine ? 7 : 5, 0, .8);
}

/** A right fist around a grip that is 2a deep and 2b wide. The first finger lies on the trigger, or closes like the others. */
inline ShapeMesh Fist(int slot, bool fine, double a, double b, bool trigger, double side)
{
	ShapeBuilder body;
	const auto add = [&](Solid solid)
	{
		if (side < 0.0)
		{
			solid.Mirror();
		}
		body.Add(solid, slot, 80);
	};
	// Heel of the hand behind the grip, the back of the hand on its right.
	add(Limb({{{-a - 7.4, 2.2, -1.4}, 2.0, 2.6, 2.3}, {{-a - 5.2, 1.9, -1.0}, 2.05, 2.9, 2.4}, {{-a - 2.6, 1.5, -.3}, 2.1, 3.9, 2.6}, {{-a - .4, b + .7, .1}, 1.65, 4.3, 2.8}, {{.1, b + 1.35, .2}, 1.35, 4.2, 2.8}, {{a * .75, b + 1.2, .2}, 1.0, 3.9, 2.8}}, {0, 0, 1}, fine ? 12 : 8, fine ? .3 : 0, .3));
	static constexpr double Radii[] = {.92, .95, .9, .8};
	for (int i = 0; i < 4; ++i)
	{
		const double r = Radii[i], z = 2.95 - 1.95 * i, x = a + r, y = b + r;
		if (i == 0 && trigger)
		{
			add(Finger({{a * .3, b + 1.35, z}, {a * .8 + .6, b + 1.5, z + .15}, {a + 1.8, b + 1.0, z + .35}, {a + 2.9, b * .55, z + .4}, {a + 3.1, -.5, z + .4}}, r, {0, 0, 1}, fine));
			continue;
		}
		std::vector<Vec3> joints{{a * .3, b + 1.3, z}};
		static const std::vector<double> Fine{38.0, -2.0, -42.0, -78.0, -104.0}, Plain{38.0, -30.0, -90.0};
		for (const double degrees : fine ? Fine : Plain)
		{
			// Knuckles are corners, not a circle, so the fingers stand out a little there.
			const double out = degrees == 38.0 || degrees == -42.0 || degrees == -30.0 ? 1.08 : 1.0;
			joints.push_back({x * std::cos(degrees * DegToRad) * out, y * std::sin(degrees * DegToRad) * out, z - .1 * i});
		}
		add(Finger(joints, r, {0, 0, 1}, fine));
	}
	// Thumb over the web and forward along the other side.
	add(Wire({{-a - 2.6, .9, .6}, {-a - 1.5, -.6, 3.0}, {-a * .5, -b - .75, 3.5}, {a * .5, -b - .95, 3.45}, {a + .7, -b - .8, 3.1}}, {1.6, 1.35, 1.05, .98, .8}, {0, 0, 1}, fine ? 8 : 5, 0, .8));
	return body.Result();
}

/** The left hand under a handguard with half sizes b across and c up and down. */
inline ShapeMesh Cradle(int slot, bool fine, double b, double c)
{
	ShapeBuilder body;
	body.Add(Limb({{{-5.6, -6.6, -c - 3.6}, 2.6, 2.0, 2.3}, {{-4.2, -5.0, -c - 3.0}, 3.0, 2.0, 2.4}, {{-2.0, -2.4, -c - 1.7}, 4.0, 1.75, 2.7}, {{-.4, -.2, -c - 1.05}, 4.3, 1.3, 2.8}, {{.5, 1.7, -c - .7}, 4.1, 1.1, 2.8}}, {0, 0, 1}, fine ? 12 : 8, fine ? .3 : 0, .3), slot, 80);
	static constexpr double Radii[] = {.92, .95, .9, .8};
	for (int i = 0; i < 4; ++i)
	{
		const double r = Radii[i], x = 3.9 - 1.95 * i, y = b + r, z = c + r;
		std::vector<Vec3> joints{{x - .2, .9, -c - .85}};
		for (const double degrees : {38.0, 64.0, 92.0, 120.0 - 6.0 * i})
		{
			const double out = degrees == 64.0 || degrees == 92.0 ? 1.05 : 1.0;
			joints.push_back({x + .012 * degrees, y * std::sin(degrees * DegToRad) * out, -z * std::cos(degrees * DegToRad) * out});
		}
		body.Add(Finger(joints, r, {1, 0, 0}, fine), slot, 80);
	}
	body.Add(Wire({{-2.4, -2.6, -c - 1.4}, {-.6, -b - 1.2, -c + .6}, {1.0, -b - 1.05, -c * .3}, {2.6, -b - .95, c * .25}, {3.6, -b - .7, c * .55}}, {1.6, 1.3, 1.05, .95, .8}, {1, 0, 0}, fine ? 8 : 5, 0, .8), slot, 80);
	return body.Result();
}

/** An empty hand hanging from the wrist: the fingers point down, the palm faces the body. */
inline ShapeMesh RelaxedHand(int slot, bool fine, double side)
{
	ShapeBuilder body;
	const auto add = [&](Solid solid)
	{
		if (side < 0.0)
		{
			solid.Mirror();
		}
		body.Add(solid, slot, 80);
	};
	add(Limb({{{0, 0, 2.5}, 2.1, 2.7, 2.2}, {{0, 0, -.5}, 2.0, 2.7, 2.3}, {{.2, 0, -3}, 1.75, 3.6, 2.6}, {{.3, 0, -6}, 1.5, 4.2, 2.7}, {{.3, -.1, -8.6}, 1.15, 4.0, 2.7}}, {1, 0, 0}, fine ? 12 : 8, 0, .4));
	static constexpr double Lengths[] = {7.0, 7.8, 7.2, 5.8}, Radii[] = {.88, .92, .88, .78};
	for (int i = 0; i < 4; ++i)
	{
		const double x = 3.2 - 1.95 * i, l = Lengths[i];
		add(Finger({{x, 0, -7.6}, {x * 1.03, -.1, -9.4}, {x * 1.0, -1.3, -9.4 - l * .36}, {x * .96, -3.0, -9.4 - l * .58}, {x * .92, -4.7, -9.4 - l * .62}}, Radii[i], {1, 0, 0}, fine));
	}
	add(Wire({{1.4, -.5, -2.4}, {3.6, -1.4, -4.4}, {4.9, -2.2, -6.6}, {5.3, -2.9, -8.6}}, {1.5, 1.3, 1.0, .8}, {0, 1, 0}, fine ? 8 : 5, 0, .8));
	return body.Result();
}
}

/** One piece of a body. The hand shape matters for the hands alone. */
inline ShapeMesh MakeBodyModel(BodyPiece piece, Attire outfit, HandShape hand)
{
	using namespace BodyShapes;
	const bool crew = outfit == Attire::Crew, fine = outfit == Attire::Player;
	const int skin = crew ? static_cast<int>(BodySlot::Rubber) : static_cast<int>(BodySlot::Skin); // gloves
	switch (piece)
	{
	case BodyPiece::Head: return crew ? CrewHead() : GuestHead(outfit == Attire::GuestLongHair);
	case BodyPiece::Torso: return crew ? CrewTorso() : GuestTorso();
	case BodyPiece::Pelvis: return Pelvis(crew);
	case BodyPiece::LeftUpperArm: return UpperArm(crew, -1);
	case BodyPiece::RightUpperArm: return UpperArm(crew, 1);
	case BodyPiece::LeftForearm: case BodyPiece::RightForearm: return Forearm(crew);
	case BodyPiece::LeftThigh: return Thigh(crew, -1);
	case BodyPiece::RightThigh: return Thigh(crew, 1);
	case BodyPiece::LeftShin: case BodyPiece::RightShin: return Shin(crew);
	case BodyPiece::LeftFoot: return Foot(crew, -1);
	case BodyPiece::RightFoot: return Foot(crew, 1);
	default: break;
	}
	const double side = piece == BodyPiece::LeftHand ? -1 : 1;
	switch (hand)
	{
	case HandShape::RifleGrip: return Fist(skin, fine, 1.75, 1.35, true, side);
	case HandShape::PistolGrip: return Fist(skin, fine, 2.55, 1.45, true, side);
	case HandShape::Cradle: return Cradle(skin, fine, 2.45, 2.85);
	case HandShape::PistolSupport: return Fist(skin, fine, 3.9, 2.9, false, side);
	default: return RelaxedHand(skin, fine, side);
	}
}

// ---------------------------------------------------------------- where the pieces go

/** A piece in the body frame. Length stretches it along its own z, for limbs that change their length with the pose. */
struct BodyPlacement
{
	ShapeFrame At;
	double Length = 1.0;
};

/** The gun in the body frame. Firmness 1 is a proper hold, at 0 the hands have let go of it. */
struct GunHold
{
	ShapeFrame Gun;
	WeaponId Id = WeaponId::M4A1;
	double Firmness = 0.0;
};

struct HandHold
{
	ShapeFrame At;    // in the gun's frame
	HandShape Shape;
	Vec3 Wrist;       // in the hand's frame
};

/** Where each hand holds each gun: the grip, and as far out on the handguard as the arm reaches while aiming. */
inline HandHold HoldOf(WeaponId id, bool left)
{
	const auto leaning = [](double x, double z, double degrees)
	{
		const double s = std::sin(degrees * DegToRad), c = std::cos(degrees * DegToRad);
		return ShapeFrame{{x, 0, z}, {c, 0, -s}, {0, 1, 0}, {s, 0, c}};
	};
	const Vec3 rifle{-8.0, 2.2, -1.2}, pistol{-8.8, 2.2, -1.2}, under{-4.8, -5.7, -6.0};
	if (!left)
	{
		switch (id)
		{
		case WeaponId::AKM: return {leaning(-7.5, -7.9, 20), HandShape::RifleGrip, rifle};
		case WeaponId::MP5A3: return {leaning(-7.0, -8.1, 19), HandShape::RifleGrip, rifle};
		case WeaponId::Glock17: return {leaning(-2.5, -6.3, 14), HandShape::PistolGrip, pistol};
		case WeaponId::M870: return {leaning(-10.2, -5.6, 30), HandShape::RifleGrip, rifle}; // low on the wrist of the stock, clear of the sights
		default: return {leaning(-5.8, -7.9, 20), HandShape::RifleGrip, rifle};
		}
	}
	switch (id)
	{
	case WeaponId::AKM: return {{{19.4, 0, -.7}}, HandShape::Cradle, under};
	case WeaponId::MP5A3: return {{{18.4, 0, -.6}}, HandShape::Cradle, under};
	case WeaponId::Glock17: return {leaning(-2.2, -7.2, 14), HandShape::PistolSupport, {-9.6, -2.4, -1.2}};
	case WeaponId::M870: return {{{25.2, 0, -2.4}}, HandShape::Cradle, under};
	default: return {{{14.9, 0, .1}}, HandShape::Cradle, under};
	}
}

/** The shape of a hand for a hold, to pick its mesh. */
inline HandShape HandShapeOf(const GunHold& hold, bool left)
{
	return hold.Firmness < .5 ? HandShape::Relaxed : HoldOf(hold.Id, left).Shape;
}

struct BodyPlacements
{
	BodyPlacement Pieces[static_cast<int>(BodyPiece::Count)];

	BodyPlacement& Of(BodyPiece piece) { return Pieces[static_cast<int>(piece)]; }
	const BodyPlacement& Of(BodyPiece piece) const { return Pieces[static_cast<int>(piece)]; }
};

namespace BodyShapes
{
/** A frame whose z runs from one joint to another, with x as close to the hint as that allows. */
inline ShapeFrame Along(const Vec3& from, const Vec3& to, const Vec3& front)
{
	const Vec3 z = Normalized(to - from);
	const Vec3 y = Normalized(Cross(z, front), {0, 1, 0});
	return {from, Cross(y, z), y, z};
}

/** Where the elbow is drawn: on its capsule while the forearm reaches the wrist from there, otherwise as near as an arm can bend. */
inline Vec3 Elbow(const Vec3& shoulder, const Vec3& capsule, const Vec3& wrist)
{
	constexpr double Longest = 29.5;
	if (Length(wrist - capsule) <= Longest)
	{
		return capsule;
	}
	const double upper = Length(capsule - shoulder), reach = Length(wrist - shoulder);
	const Vec3 along = Normalized(wrist - shoulder);
	if (reach >= upper + Longest)
	{
		return shoulder + along * (reach * upper / (upper + Longest)); // stretched out, and a little longer than real
	}
	const double x = (upper * upper - Longest * Longest + reach * reach) / (2.0 * reach);
	const Vec3 out = capsule - shoulder, away = Normalized(out - along * Dot(out, along));
	return shoulder + along * x + away * std::sqrt(std::max(upper * upper - x * x, 0.0));
}

inline ShapeFrame Mix(const ShapeFrame& a, const ShapeFrame& b, double t)
{
	const Vec3 z = Normalized(a.Z * (1.0 - t) + b.Z * t);
	const Vec3 front = a.X * (1.0 - t) + b.X * t;
	const Vec3 y = Normalized(Cross(z, front), a.Y);
	return {a.Origin * (1.0 - t) + b.Origin * t, Cross(y, z), y, z};
}
}

/** Everything that UpdateBodyMeshes needs for one person and frame. */
inline BodyPlacements PlaceBody(const BodyPose& pose, const GunHold& hold)
{
	using namespace BodyShapes;
	BodyPlacements out;
	const Vec3 origin = pose.TorsoPoint({});
	const ShapeFrame torso{origin, pose.TorsoPoint({1, 0, 0}) - origin, pose.TorsoPoint({0, 1, 0}) - origin, pose.TorsoPoint({0, 0, 1}) - origin};
	for (const BodyPiece piece : {BodyPiece::Head, BodyPiece::Torso, BodyPiece::Pelvis})
	{
		out.Of(piece).At = torso;
	}
	const auto zones = BodyZones(pose);
	constexpr size_t FirstLimb = 6, PerSide = 5;
	for (int i = 0; i < 2; ++i)
	{
		const bool left = i == 0;
		const size_t first = FirstLimb + PerSide * static_cast<size_t>(i);
		const auto of = [&](BodyPiece leftPiece) -> BodyPlacement& { return out.Pieces[static_cast<int>(leftPiece) + i]; };

		// Arms: the capsules say where the shoulder is and which way the elbow points.
		const Vec3 shoulder = zones[first].A, handEnd = zones[first + 1].B;
		Vec3 elbow = zones[first].B;
		const Vec3 reach = Normalized(handEnd - elbow);
		const ShapeFrame relaxed = Along(handEnd - reach * 4.0, elbow, torso.X * .3 + torso.Z);
		ShapeFrame hand = relaxed;
		Vec3 wrist = relaxed.Origin;
		if (hold.Firmness > 0.0)
		{
			const HandHold grip = HoldOf(hold.Id, left);
			const ShapeFrame holding = hold.Gun.Inside(grip.At);
			hand = Mix(relaxed, holding, hold.Firmness);
			wrist = wrist * (1.0 - hold.Firmness) + holding.Point(grip.Wrist) * hold.Firmness;
			elbow = Elbow(shoulder, elbow, wrist);
		}
		const Vec3 bend = torso.X * .6 + torso.Z * .4;
		of(BodyPiece::LeftUpperArm) = {Along(elbow, shoulder, torso.X), Length(shoulder - elbow) / UpperArmLength};
		of(BodyPiece::LeftForearm) = {Along(wrist, elbow, bend), Length(elbow - wrist) / ForearmLength};
		of(BodyPiece::LeftHand) = {hand, 1.0};

		// Legs only bend forwards and backwards, so the body's right fixes their twist, as it does for the gear.
		const Vec3 hip = zones[first + 2].A, knee = zones[first + 2].B, ankle = zones[first + 3].B, toes = zones[first + 4].B;
		const auto leg = [&](const Vec3& low, const Vec3& high)
		{
			const Vec3 up = Normalized(high - low), right = Normalized(Vec3{0, 1, 0} - up * up.y);
			return ShapeFrame{low, Cross(right, up), right, up};
		};
		of(BodyPiece::LeftThigh) = {leg(knee, hip), Length(hip - knee) / ThighLength};
		of(BodyPiece::LeftShin) = {leg(ankle, knee), Length(knee - ankle) / ShinLength};
		// Standing, the line from ankle to toes points down by this much while the sole is flat.
		constexpr double Slope = .2606;
		const Vec3 forward = Normalized(toes - ankle), right = Normalized(Vec3{0, 1, 0} - forward * forward.y);
		const Vec3 flat = RotateAround(forward, right, -Slope);
		of(BodyPiece::LeftFoot) = {{ankle, flat, right, Cross(flat, right)}, 1.0};
	}
	return out;
}
}
