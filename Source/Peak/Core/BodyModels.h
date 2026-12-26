// People as they are drawn. Everything is measured on the hit capsules of Anatomy.h and the gear of Gear.h, and each
// piece moves with the capsule it stands for, so what you see leaning out is still what can be shot. Only the forearms
// and hands follow the gun instead: the capsules end in the air next to it.
#pragma once

#include "SoldierFront.h"
#include "Gear.h"
#include "Shapes.h"
#include "WeaponModels.h"

namespace PeakCore
{
enum class BodyPiece : uint8_t
{
	Head, Torso, Pelvis, LeftUpperArm, RightUpperArm, LeftForearm, RightForearm, LeftHand, RightHand,
	LeftThigh, RightThigh, LeftShin, RightShin, LeftFoot, RightFoot, Count
};

/** The player is dressed like a guest, with finer hands: their own fill the lower half of the screen. */
enum class Attire : uint8_t { Player, Guest, GuestLongHair, Crew, Count };

/** What makes one person differ from the next. Few enough kinds that each mesh is built once: see LookOf. */
struct BodyLook
{
	double Build = 0.0;    // -1 slight, 1 heavy
	double Jaw = 0.0, Nose = 0.0, Brow = 0.0, Cheeks = 0.0, Skull = 0.0; // -1 to 1
	int HairCut = 0;       // 0 full, 1 cropped, 2 combed up
	double Stature = 0.0;  // cm, for GaitInput
	Vec3 Skin{.33, .19, .135}, Hair{.03, .018, .012}, Shirt{.05, .12, .30}, Trousers{.20, .18, .14}; // linear colours
};

/** What a hand is doing. The fingers are part of the mesh, so each of these is a mesh of its own. */
enum class HandShape : uint8_t { Relaxed, RifleGrip, PistolGrip, Cradle, PistolSupport, StockGrip, Count };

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
inline Solid HairCap(bool longHair, int cut = 0)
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
			else if (cut == 1 && row > 0)
			{
				thick = .32; // cropped
			}
			else if (cut == 2 && row > 0)
			{
				thick += 1.1 * t * (1.0 - Ramp(side, 60, 170)) - .35 * Ramp(side, 60, 90) * (1.0 - t); // up from the forehead, short at the sides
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

inline ShapeMesh GuestHead(bool longHair, int cut = 0)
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
	body.Add(HairCap(longHair, cut), Hair, 80);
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
	Solid shirt = Trunk({{97.4, 18.2, 12.1, 12.7}, {98.0, 19.1, 13.2, 13.7}, {100.5, 18.9, 13.1, 13.3}, {103, 18.3, 12.7, 12.7}, {105.5, 18.2, 12.6, 12.4}, {109, 17.2, 11.7, 11.2}, {114, 17.0, 11.6, 10.7}, {121, 17.9, 12.0, 11.3}, {128, 19.1, 12.5, 12.0},
		{134, 19.8, 12.2, 12.3}, {138.5, 20.1, 11.2, 12.0}, {142.2, 19.3, 9.6, 11.2}, {145.4, 16.2, 8.2, 10.1}, {148.2, 11.6, 7.0, 8.8}, {151.0, 7.6, 6.0, 7.4}}, 16, 2.25);
	// Cloth hangs from the shoulders and is pulled around the waist: a few soft folds that run aslant.
	body.Add(shirt.Warp([](const Vec3& p)
	{
		const double around = std::atan2(p.y, p.x), waist = Hill(p.z, 106, 9), hem = Hill(p.z, 98, 4), arms = Hill(p.z, 131, 7) * Ramp(std::fabs(p.y), 9, 17);
		const double fold = .42 * waist * std::sin(5.0 * around + p.z * .55) + .30 * hem * std::sin(7.0 * around + 1.0) + .38 * arms * std::sin(p.z * .8 + std::fabs(p.y) * .5);
		return Vec3{p.x * (1.0 + fold / 13.0), p.y * (1.0 + fold / 18.0), p.z};
	}), Shirt, 80);
	// Collar, the strip with the buttons, a breast pocket.
	body.Add(Arc({-1.3, 0, 149.6}, 7.4, 7.3, 172, 10, .9, [](double d) { return Lerp(1.0, 2.0, Ramp(std::fabs(d), 0, 90)); })
		.Warp([](const Vec3& p) { return Vec3{p.x, p.y, p.z - .28 * std::max(p.x + 1.3, 0.0)}; }), Shirt, 60);
	body.Add(Limb({{{6.6, 0, 147.0}, 1.0, .35}, {{9.6, 0, 142.5}, 1.3, .4}, {{11.2, 0, 139}, 1.4, .4}, {{12.5, 0, 131}, 1.4, .4}, {{11.95, 0, 119}, 1.4, .4},
		{{11.65, 0, 112}, 1.4, .4}, {{12.75, 0, 103}, 1.4, .4}, {{13.2, 0, 98.4}, 1.4, .4}}, {1, 0, 0}, 6), Shirt, 40);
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
	// Down into the belt, so that somebody who leans or steps shows no gap at the waist.
	body.Add(Trunk({{89.5, 12.5, 8.4, 9.0}, {100, 16.5, 10.6, 10.9}, {130, 19.6, 11.9, 11.9}, {136, 20.5, 11.4, 12.0}, {140, 20.7, 10.4, 11.6},
		{143.6, 18.8, 8.8, 10.7}, {147.2, 13.4, 7.4, 9.3}, {151.6, 7.0, 5.9, 7.0}}, 14), Cloth, 80);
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
	// The top is a dome inside the shirt, so the waist can bend without showing a gap.
	body.Add(Trunk({{83.5, 3.0, 3.0, 4.0}, {86, 7.5, 5.4, 7.4}, {90, 13.2, 8.2, 10.6}, {94.5, 16.8, 9.3, 10.9}, {98, 17.0, 10.3, 11.3}, {102.5, 15.4, 9.9, 10.3}, {107, 12.0, 8.3, 8.6}, {110, 7.0, 5.0, 5.0}}, 14), cloth, 80);
	body.AddBoth(Ball({-.2, 8.8, 92.0}, {8.7, 8.7, 8.7}, 10, 5), cloth, 80); // round the hip joint, whichever way the thigh goes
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

// Two pieces meet in a joint with the same ring, and only the upper one ends in a full ball, so a bent elbow or knee stays one sleeve and one trouser leg.

/** Creases that run aslant around cloth near a joint, deepest inside the bend. They fade out where the next piece begins. */
inline Solid Creased(Solid cloth, double joint, double reach, double depth, double inside)
{
	return cloth.Warp([=](const Vec3& p)
	{
		const double away = std::fabs(p.z - joint) / reach;
		if (away >= 1.0)
		{
			return p;
		}
		const double size = std::hypot(p.x, p.y), around = std::atan2(p.y, p.x);
		const double fold = depth * std::sin(Pi * away) * (.6 + .4 * inside * std::cos(around)) * std::sin(p.z * 1.15 + 1.6 * std::sin(around));
		const double wide = size > .5 ? 1.0 + fold / size : 1.0;
		return Vec3{p.x * wide, p.y * wide, p.z};
	});
}

inline constexpr double UpperArmLength = 26.0, ForearmLength = 26.0, ThighLength = 42.1, ShinLength = 42.2;

inline ShapeMesh UpperArm(bool crew, double side)
{
	using namespace BodySlot;
	ShapeBuilder body;
	const int cloth = crew ? static_cast<int>(Cloth) : static_cast<int>(Shirt);
	// The top leans into the shoulder of the shirt and ends on the slope from the neck, so there is no ball at the joint.
	body.Add(Creased(Limb({{{0, 0, 0}, 4.65, 4.65}, {{.1, 0, 3.4}, 4.7, 4.75}, {{.2, 0, 7}, 4.75, 4.95}, {{.3, .1 * side, 12}, 5.0, 5.3}, {{.2, .1 * side, 18}, 5.5, 5.7}, {{.1, -.7 * side, 23}, 5.9, 6.0}, {{0, -2.4 * side, 27}, 5.7, 5.6}, {{-.2, -4.7 * side, 30}, 4.3, 4.6}}, {1, 0, 0}, crew ? 9 : 11, 1.0, .5), 0, 14, .5, 1), cloth, 80);
	if (crew)
	{
		body.Add(Limb({{{-1.2, 0, -3.0}, 3.2, 3.2}, {{-1.0, 0, 1.0}, 4.3, 4.2}, {{-1.2, 0, 6.0}, 3.9, 3.8}}, {1, 0, 0}, 7, .3, .2), Rubber, 80); // elbow pad
	}
	return body.Result();
}

inline ShapeMesh Forearm(bool crew, bool fine)
{
	using namespace BodySlot;
	ShapeBuilder body;
	const int cloth = crew ? static_cast<int>(Cloth) : static_cast<int>(Shirt);
	const double z = ForearmLength;
	body.Add(Creased(Limb({{{0, 0, 1.6}, 2.9, 2.7}, {{0, 0, 2.0}, 3.3, 3.1}, {{0, 0, 4.8}, 3.35, 3.15}, {{0, 0, 7}, 3.4, 3.25}, {{0, 0, z - 12}, 4.25, 4.1}, {{0, 0, z - 7}, 4.6, 4.45}, {{0, 0, z - 4}, 4.65, 4.6}, {{0, 0, z - 1.8}, 4.6, 4.6}, {{0, 0, z}, 4.6, 4.6}}, {1, 0, 0}, fine ? 22 : crew ? 9 : 11, 0, .75), z, 13, .5, 1), cloth, 80);
	return body.Result();
}

inline ShapeMesh Thigh(bool crew, double side)
{
	using namespace BodySlot;
	ShapeBuilder body;
	const double z = ThighLength;
	const int cloth = crew ? static_cast<int>(Cloth) : static_cast<int>(Trousers);
	body.Add(Creased(Limb({{{0, 0, 0}, 6.0, 6.0}, {{.1, 0, 3.6}, 6.05, 6.1}, {{.3, 0, 7.5}, 6.3, 6.4}, {{.5, .2 * side, 13}, 6.8, 7.0}, {{.7, .3 * side, 22}, 7.6, 7.9}, {{.5, .2 * side, 32}, 8.5, 8.7}, {{.1, 0, z - 4}, 9.0, 9.1}, {{0, 0, z}, 9.0, 9.1}}, {1, 0, 0}, 10, 1.0, .95), 0, 17, .7, -1), cloth, 80);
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
		body.Add(Creased(Limb({{{0, 0, 11.6}, 4.9, 4.9}, {{-.1, 0, 13}, 5.8, 5.8}, {{-.7, 0, 24}, 5.8, 6.2}, {{-.4, 0, z - 7}, 5.8, 6.0}, {{0, 0, z}, 5.95, 5.95}}, {1, 0, 0}, 10, 0, .75), z, 20, .6, -1), Cloth, 80);
		body.Add(Limb({{{.4, 0, -4}, 4.2, 4.8}, {{.2, 0, 2}, 4.3, 4.6}, {{-.1, 0, 12.6}, 5.0, 5.3}}, {1, 0, 0}, 10), Rubber, 60); // boot shaft
		// Kneepad: a flat shell with corners, lying close to the knee.
		body.Add(Ball({}, {3.4, 5.4, 7.6}, 8, 5).Warp([z](const Vec3& p)
		{
			const double square = 1.0 + .12 * Ramp(std::fabs(p.y * p.z), 2, 20);
			return Vec3{3.7 + std::min(p.x, 2.1 + p.x * .3) - .035 * p.y * p.y, p.y * square, z - 1.6 + p.z * square * .92};
		}), Rubber, 80);
	}
	else
	{
		body.Add(Creased(Limb({{{.4, 0, -3.2}, 5.1, 5.5}, {{.3, 0, -2.8}, 5.5, 6.0}, {{.4, 0, .4}, 5.25, 5.65}, {{.1, 0, 3.4}, 5.35, 5.75}, {{0, 0, 8}, 5.2, 5.5}, {{-.5, 0, 17}, 5.3, 5.7}, {{-.7, 0, 27}, 5.6, 6.0}, {{-.4, 0, 33}, 5.75, 6.0}, {{-.2, 0, 37}, 5.85, 5.95}, {{0, 0, 39.8}, 5.95, 5.95}, {{0, 0, z}, 5.95, 5.95}}, {1, 0, 0}, 10, 0, .75), z, 18, .6, -1), Trousers, 80);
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
inline void Finger(HandParts& hand, const std::vector<Vec3>& joints, double radius, const Vec3& hint)
{
	std::vector<double> radii;
	for (size_t i = 0; i < joints.size(); ++i)
	{
		radii.push_back(radius * Lerp(1.08, .84, static_cast<double>(i) / static_cast<double>(joints.size() - 1)));
	}
	hand.Digit(joints, radii, hint);
}

/** A right fist around a grip that is 2a deep and 2b wide. The first finger lies on the trigger, or closes like the others. */
inline ShapeMesh Fist(int slot, bool fine, double a, double b, bool trigger, double side)
{
	HandParts body(slot, fine, side);
	// Heel of the hand behind the grip, the back of the hand on its right.
	body.Palm({{{-a - 7.4, 2.2, -1.4}, 2.0, 2.6, 2.3}, {{-a - 5.2, 1.9, -1.0}, 2.05, 2.9, 2.4}, {{-a - 2.6, 1.5, -.3}, 2.1, 3.9, 2.6}, {{-a - .4, b + .7, .1}, 1.65, 4.3, 2.8}, {{.1, b + 1.35, .2}, 1.35, 4.2, 2.8}, {{a * .75, b + 1.2, .2}, 1.0, 3.9, 2.8}}, {0, 0, 1}, 8, 0, .3);
	static constexpr double Radii[] = {.92, .95, .9, .8};
	for (int i = 0; i < 4; ++i)
	{
		const double r = Radii[i], z = 2.95 - 1.95 * i, x = a + r, y = b + r;
		if (i == 0 && trigger)
		{
			Finger(body, {{a * .3, b + 1.35, z}, {a * .8 + .6, b + 1.5, z + .15}, {a + 1.8, b + 1.0, z + .35}, {a + 2.9, b * .55, z + .4}, {a + 3.1, -.5, z + .4}}, r, {0, 0, 1});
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
		Finger(body, joints, r, {0, 0, 1});
	}
	// Thumb over the web and forward along the other side.
	body.Digit({{-a - 2.6, .9, .6}, {-a - 1.5, -.6, 3.0}, {-a * .5, -b - .75, 3.5}, {a * .5, -b - .95, 3.45}, {a + .7, -b - .8, 3.1}}, {1.6, 1.35, 1.05, .98, .8}, {0, 0, 1});
	return body.Result();
}

/** The left hand under a handguard with half sizes b across and c up and down. */
inline ShapeMesh Cradle(int slot, bool fine, double b, double c)
{
	HandParts body(slot, fine, 1.0);
	body.Palm({{{-5.6, -6.6, -c - 3.6}, 2.6, 2.0, 2.3}, {{-4.2, -5.0, -c - 3.0}, 3.0, 2.0, 2.4}, {{-2.0, -2.4, -c - 1.7}, 4.0, 1.75, 2.7}, {{-.4, -.2, -c - 1.05}, 4.3, 1.3, 2.8}, {{.5, 1.7, -c - .7}, 4.1, 1.1, 2.8}}, {0, 0, 1}, 8, 0, .3);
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
		Finger(body, joints, r, {1, 0, 0});
	}
	body.Digit({{-2.4, -2.6, -c - 1.4}, {-.6, -b - 1.2, -c + .6}, {1.0, -b - 1.05, -c * .3}, {2.6, -b - .95, c * .25}, {3.6, -b - .7, c * .55}}, {1.6, 1.3, 1.05, .95, .8}, {1, 0, 0});
	return body.Result();
}

/** An empty hand hanging from the wrist: the fingers point down, the palm faces the body. */
inline ShapeMesh RelaxedHand(int slot, bool fine, double side)
{
	HandParts body(slot, fine, side);
	body.Palm({{{0, 0, 2.5}, 2.1, 2.7, 2.2}, {{0, 0, -.5}, 2.0, 2.7, 2.3}, {{.2, 0, -3}, 1.75, 3.6, 2.6}, {{.3, 0, -6}, 1.5, 4.2, 2.7}, {{.3, -.1, -8.6}, 1.15, 4.0, 2.7}}, {1, 0, 0}, 8, 0, .4);
	static constexpr double Lengths[] = {7.0, 7.8, 7.2, 5.8}, Radii[] = {.88, .92, .88, .78};
	for (int i = 0; i < 4; ++i)
	{
		const double x = 3.2 - 1.95 * i, l = Lengths[i];
		Finger(body, {{x, 0, -7.6}, {x * 1.03, -.1, -9.4}, {x * 1.0, -1.3, -9.4 - l * .36}, {x * .96, -3.0, -9.4 - l * .58}, {x * .92, -4.7, -9.4 - l * .62}}, Radii[i], {1, 0, 0});
	}
	body.Digit({{1.4, -.5, -2.4}, {3.6, -1.4, -4.4}, {4.9, -2.2, -6.6}, {5.3, -2.9, -8.6}}, {1.5, 1.3, 1.0, .8}, {0, 1, 0});
	return body.Result();
}
}

inline ShapeMesh PlainBodyModel(BodyPiece piece, Attire outfit, HandShape hand, int cut)
{
	using namespace BodyShapes;
	const bool crew = outfit == Attire::Crew, fine = outfit == Attire::Player;
	const int skin = crew ? static_cast<int>(BodySlot::Rubber) : static_cast<int>(BodySlot::Skin); // gloves
	switch (piece)
	{
	case BodyPiece::Head: return crew ? CrewHead() : GuestHead(outfit == Attire::GuestLongHair, cut);
	case BodyPiece::Torso: return crew ? CrewTorso() : GuestTorso();
	case BodyPiece::Pelvis: return Pelvis(crew);
	case BodyPiece::LeftUpperArm: return UpperArm(crew, -1);
	case BodyPiece::RightUpperArm: return UpperArm(crew, 1);
	case BodyPiece::LeftForearm: case BodyPiece::RightForearm: return Forearm(crew, fine);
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
	case HandShape::PistolGrip: return HandModels::PistolGrip(skin, fine, side);
	case HandShape::StockGrip: return HandModels::StockGrip(skin, fine, side);
	case HandShape::Cradle: return Cradle(skin, fine, 2.45, 2.85);
	case HandShape::PistolSupport: return HandModels::PistolSupport(skin, fine, side);
	default: return RelaxedHand(skin, fine, side);
	}
}

namespace BodyShapes
{
/** Moves every point of a finished mesh and turns its normals along. */
template <typename Change>
inline void Reshape(ShapeMesh& mesh, const Change& change)
{
	for (ShapeVertex& v : mesh.Vertices)
	{
		const Vec3 n = v.Normal, a = Normalized(Cross(n, std::fabs(n.z) < .8 ? Vec3{0, 0, 1} : Vec3{1, 0, 0})), b = Cross(n, a);
		constexpr double Near = .05;
		const Vec3 to = change(v.At);
		v.Normal = Normalized(Cross(change(v.At + a * Near) - to, change(v.At + b * Near) - to), n);
		v.At = to;
	}
}

inline Vec3 FaceOf(const BodyLook& look, const Vec3& p)
{
	const double front = Ramp(p.x, 2, 7), y = std::fabs(p.y), below = 1.0 - Ramp(p.z, 150, 155); // the neck stays
	Vec3 out = p;
	const double jaw = Hill(p.z, 157.5, 4.0) * (1.0 - below);
	out.y *= 1.0 + .10 * look.Jaw * jaw + .045 * look.Skull * Ramp(p.z, 156, 164) + .05 * look.Cheeks * Hill(p.z, 162.5, 2.5);
	out.x += front * (.75 * look.Jaw * Hill(p.z, 156.5, 2.6) * Hill(y, 0, 4) * (1.0 - below) + .75 * look.Nose * Hill(p.z, 163, 1.7) * Hill(y, 0, 1.6)
		+ .35 * look.Brow * Hill(p.z, 168.2, 1.3) + .45 * look.Cheeks * Hill(p.z, 162.0, 2.2) * Hill(y, 4.6, 2.2));
	out.z += (p.z > 166.5 ? .9 * look.Skull * Ramp(p.z, 168, 177) * -1.0 : 0.0) - .45 * look.Nose * front * Hill(p.z, 162.2, .9) * Hill(y, 0, 1.4)
		- .8 * look.Jaw * Hill(p.z, 155.2, 1.4) * front * .5;
	return out;
}
}

/** One piece of a body. The hand shape matters for the hands alone. */
inline ShapeMesh MakeBodyModel(BodyPiece piece, Attire outfit, HandShape hand, const BodyLook& look = {})
{
	using namespace BodyShapes;
	ShapeMesh mesh = PlainBodyModel(piece, outfit, hand, look.HairCut);
	if (piece == BodyPiece::Head)
	{
		if (outfit != Attire::Crew)
		{
			Reshape(mesh, [&](const Vec3& p) { return FaceOf(look, p); });
		}
	}
	else if (look.Build != 0.0 && piece != BodyPiece::LeftHand && piece != BodyPiece::RightHand && piece != BodyPiece::LeftFoot && piece != BodyPiece::RightFoot)
	{
		const bool trunk = piece == BodyPiece::Torso || piece == BodyPiece::Pelvis;
		Reshape(mesh, [&](const Vec3& p)
		{
			if (!trunk)
			{
				return Vec3{p.x * (1.0 + .07 * look.Build), p.y * (1.0 + .07 * look.Build), p.z};
			}
			// The belly gains more than the shoulders, which have to meet the arms.
			const double belly = 1.0 - Ramp(p.z, 112, 140), wide = 1.0 + .055 * look.Build * belly;
			return Vec3{p.x * (1.0 + (p.x > 0.0 ? .12 : .05) * look.Build * belly), p.y * wide, p.z};
		});
	}
	return mesh;
}

inline constexpr int LookCount = 8;

/** A person out of a crowd. Eight looks, so eight sets of meshes at most; the colours are only for the materials. */
inline BodyLook LookOf(int index)
{
	static const BodyLook Looks[LookCount] = {
		{},
		{.8, .7, .4, .6, -.2, .6, 1, 0.5, {.30, .15, .085}, {.012, .009, .008}, {.30, .29, .26}, {.045, .05, .07}},
		{-.8, -.7, .6, -.3, .7, -.6, 2, -2.0, {.50, .31, .22}, {.16, .085, .035}, {.22, .045, .04}, {.05, .055, .06}},
		{.3, .3, -.8, .3, .3, .2, 0, -3.5, {.13, .065, .038}, {.008, .007, .007}, {.42, .33, .12}, {.09, .075, .06}},
		{-.3, 1.0, .9, 1.0, -.6, -.2, 2, 1.0, {.45, .27, .19}, {.10, .095, .09}, {.06, .15, .12}, {.16, .14, .11}},
		{1.0, -.2, -.4, -.5, 1.0, 1.0, 0, -1.5, {.36, .20, .12}, {.02, .012, .008}, {.55, .55, .52}, {.03, .035, .05}},
		{-.6, -1.0, -.7, -.8, .4, -.3, 1, -4.0, {.20, .10, .058}, {.010, .008, .007}, {.13, .09, .22}, {.12, .115, .11}},
		{.1, .4, 1.0, .2, -.8, -.9, 0, -1.0, {.52, .33, .25}, {.28, .16, .07}, {.035, .05, .09}, {.22, .19, .14}}};
	return Looks[((index % LookCount) + LookCount) % LookCount];
}

// ---------------------------------------------------------------- where the pieces go

/** A piece in the body frame. Length stretches it along its own z, for limbs that change their length with the pose. */
struct BodyPlacement
{
	ShapeFrame At;
	double Length = 1.0;
};

/** The gun in the body frame. Firmness 1 is a proper hold, at 0 the hands have let go of it. */
/**
 * What the player's own arms do beside holding on: shoulders that start before the hand does, elbows that swing with it, and
 * fingers that are never quite still. WeaponMotion fills it. Seen from outside it would be too small to notice.
 */
struct ArmWork
{
	Vec3 Shoulder[2];            // cm along the chest's axes, the left one first
	double ElbowDeg[2] = {0, 0}; // how far each swings outwards
	Vec3 Slip;                   // of the left hand, which does not follow a kick at once. In the gun's frame, cm
	double Trigger = 0.0;        // how far the finger has pulled
	double Bend[2][5] = {};      // degrees that each finger closes further, from the thumb on
};

struct GunHold
{
	ShapeFrame Gun;
	WeaponId Id = WeaponId::M4A1;
	double Firmness = 0.0;
	const struct HandHold* Left = nullptr; // where the left hand is while it works on the gun, else on the handguard
	double Carried = 0.0;  // RunCarry::Share: with a pistol at the chest the elbows stand out
	double Rests = 0.0;    // RunCarry::Rests: standing or walking with it, the hands settle
	double Shouldered = 0.0; // 1 for somebody seen from outside, whose gun is out at ShoulderedHold: elbow tucked in, wrist straight
	bool Soldier = false;  // and he is one of the Soldier ones, with a rig of his own, see SoldierHands.h
	bool Man = false;      // his mesh is one of the Man ones, with hands of their true size, see GuardHands.h
	double Off[2] = {0, 0}; // from BodyBones::Off: hands that do something else
	const ArmWork* Arms = nullptr; // for the player's own arms
	Vec3 Nod{};            // how far his head goes aside for the stock, see StockRest.h
	double ElbowOut = -1.0; // degrees that his firing elbow swings out beside the stock; below zero as far as it has to at once

	double Firm(bool left) const { return Clamp(Firmness, 0.0, 1.0) * (1.0 - Clamp(Off[left ? 0 : 1], 0.0, 1.0)); }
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
	const Vec3 rifle{-8.0, 2.2, -1.2}, pistol = HandModels::PistolWrist, under{-4.8, -5.7, -6.0};
	if (!left)
	{
		switch (id)
		{
		case WeaponId::AKM: return {leaning(-7.5, -7.9, 20), HandShape::RifleGrip, rifle};
		case WeaponId::MP5A3: return {leaning(-7.0, -8.1, 19), HandShape::RifleGrip, rifle};
		case WeaponId::Glock17: return {leaning(-2.5, -6.3, 14), HandShape::PistolGrip, pistol};
		case WeaponId::M870: return {leaning(-10.2, -5.6, 30), HandShape::StockGrip, HandModels::StockWrist}; // low on the wrist of the stock, clear of the sights
		default: return {leaning(-5.8, -7.9, 20), HandShape::RifleGrip, rifle};
		}
	}
	switch (id)
	{
	case WeaponId::AKM: return {{{19.4, 0, -.7}}, HandShape::Cradle, under};
	case WeaponId::MP5A3: return {{{18.4, 0, -.6}}, HandShape::Cradle, under};
	case WeaponId::Glock17: return {leaning(-2.2, -7.2, 14), HandShape::PistolSupport, HandModels::PistolSupportWrist};
	case WeaponId::M870: return {{{25.2, 0, -2.4}}, HandShape::Cradle, under};
	default: return {{{14.9, 0, .1}}, HandShape::Cradle, under};
	}
}

/** The shape of a hand for a hold, to pick its mesh. */
inline HandShape HandShapeOf(const GunHold& hold, bool left)
{
	return hold.Firm(left) < .5 ? HandShape::Relaxed : HoldOf(hold.Id, left).Shape;
}

/**
 * The gun in the right hand alone, of somebody who falls with a finger clamped on the trigger: along the forearm, thrown off it
 * by the spasm, and never with the muzzle or the stock in the floor, which is at the height 0.
 */
inline ShapeFrame GunInHand(const BodyBones& bones, WeaponId id, double yawDeg, double pitchDeg)
{
	const Vec3 wrist = bones.FreeHand[1].Origin, fore = Normalized(wrist - bones.FreeElbow[1], {1, 0, 0});
	const Vec3 high = bones.Chest.Z * .6 + bones.Chest.X * .5 + Vec3{0, 0, .5};
	Vec3 right = Normalized(Cross(high, fore), bones.Chest.Y);
	const Vec3 up = Cross(fore, right);
	Vec3 way = RotateAround(RotateAround(fore, up, Clamp(yawDeg, -35.0, 35.0) * DegToRad), right, -Clamp(pitchDeg, -30.0, 30.0) * DegToRad);
	const bool pistol = id == WeaponId::Glock17;
	const double ahead = pistol ? 20.0 : 58.0, behind = pistol ? 5.0 : 27.0, room = std::max(wrist.z - 4.0, 0.0);
	way.z = Clamp(way.z, -room / ahead, std::max(room / behind, .05));
	way = Normalized(way, fore);
	right = Normalized(Cross(up, way), right);
	ShapeFrame gun{{}, way, right, Cross(way, right)};
	const HandHold grip = HoldOf(id, false);
	gun.Origin = wrist - gun.Point(grip.At.Point(grip.Wrist));
	return gun;
}

/** How people seen from outside stand behind a gun, for GaitInput::Stance: square behind a pistol, side on behind a long stock. */
inline double GunStance(WeaponId id) { return id == WeaponId::Glock17 ? 1.0 : id == WeaponId::M870 ? -1.0 : 0.0; }

/** How far their hands turn around the grip towards the forearm, in degrees: fingers up and fingers to the right. */
struct HandTurn
{
	double Up, Right;
};
inline HandTurn TurnTowardsArm(WeaponId id, bool left)
{
	const bool pistol = id == WeaponId::Glock17;
	return left ? (pistol ? HandTurn{12, 12} : HandTurn{0, 0}) : pistol ? HandTurn{8, -8} : HandTurn{id == WeaponId::M870 ? 31.0 : 18.0, -15};
}

struct BodyPlacements
{
	BodyPlacement Pieces[static_cast<int>(BodyPiece::Count)];
	double ToeBend[2] = {0, 0}; // from BodyBones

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

inline ShapeFrame Mix(const ShapeFrame& a, const ShapeFrame& b, double t)
{
	const Vec3 z = Normalized(a.Z * (1.0 - t) + b.Z * t);
	const Vec3 front = a.X * (1.0 - t) + b.X * t;
	const Vec3 y = Normalized(Cross(z, front), a.Y);
	return {a.Origin * (1.0 - t) + b.Origin * t, Cross(y, z), y, z};
}
}

/**
 * The new men, see GunHold::Man, whose gun StockSettled lowers into the shoulder: the head follows it until the cheek lies on the stock
 * and the eye is behind the sights, and so does what a bullet meets in it. Counted from the gun, so it is the same standing, kneeling and leaning to either side.
 */
inline BoneFrame CheekOnTheStock(const BoneFrame& head, const GunHold& hold)
{
	const Vec3 eye{8, 0, 165}, comes{0, -5.9, 5.9}, rests{0, -6.6, .5}; // how Gait.h brings the eye to the sights, and where it goes from there
	const ShapeFrame& gun = hold.Gun;
	const Vec3 off = head.Point(eye) - gun.Origin;
	const double beside = Dot(off, gun.Y), above = Dot(off, gun.Z) - GetWeapon(hold.Id).SightHeightCm;
	const double away = std::hypot(beside - comes.y, above - comes.z), t = Clamp((30.0 - away) / 27.0, 0.0, 1.0) * hold.Firm(true) * Clamp(hold.Shouldered - hold.Carried, 0.0, 1.0);
	const double amount = t * t * (3.0 - 2.0 * t), meets = amount * amount * amount * std::pow(1.0 + std::pow(away / 4.0, 4.0), -0.25); // the head goes down while the gun comes up, and meets it exactly only at the end
	const double tilt = std::asin(Clamp(Dot(head.Y, gun.Z), -1.0, 1.0)) * RadToDeg; // the head hangs over when he leans, and lies on the stock
	const double rolls = (-9.0 + .25 * (tilt + 5.0) - tilt) * DegToRad;
	const Vec3 pivot = head.Point({0, 0, eye.z});
	const auto turned = [&](const Vec3& v) { return RotateAround(RotateAround(v, head.X, rolls * amount), head.Y, 4.0 * DegToRad * amount); };
	BoneFrame out{{}, turned(head.X), turned(head.Y), turned(head.Z)};
	out.Origin = pivot - out.Z * eye.z + (gun.X * 2.5 + gun.Y * (rests.y - comes.y) + gun.Z * (rests.z - comes.z)) * amount + (gun.Y * (comes.y - beside) + gun.Z * (comes.z - above)) * meets;
	return out;
}

/**
 * The firing elbow hangs where it wants, and swings out from there only as far as the forearm has to in order to pass beside the stock, or under it, and not
 * through it: how many degrees, and in left how many centimetres are left then. middle is the point on the line from shoulder to wrist that the elbow goes round.
 */
inline double ElbowBesideStock(const Vec3& middle, const Vec3& elbow, const Vec3& along, const Vec3& wrist, const GunHold& hold, double& left)
{
	const SoldierFront::Stock stock = SoldierFront::StockOf(hold.Id);
	const auto inside = [&](const Vec3& at) // how far the sleeve goes into the stock
	{
		double most = -10.0;
		for (int step = 0; step <= 8; ++step)
		{
			const double t = step * .1; // the wrist itself is at the grip
			const Vec3 off = at * (1.0 - t) + wrist * t - hold.Gun.Origin;
			const double ahead = Dot(off, hold.Gun.X) - stock.ButtX, sleeve = Lerp(6.8, 5.6, t);
			const int row = std::max(static_cast<int>(std::floor(ahead)), 0);
			if (row >= stock.Rows)
			{
				continue;
			}
			int low = stock.Across, high = -1, half = 0;
			for (int across = 0; across < stock.Across; ++across)
			{
				if (const int wide = stock.Half[row * stock.Across + across])
				{
					low = std::min(low, across);
					high = across;
					half = std::max(half, wide);
				}
			}
			const double up = Dot(off, hold.Gun.Z) - stock.LowZ, over = std::max({low - up, up - high - 1.0, 0.0});
			const double beside = std::max(std::fabs(Dot(off, hold.Gun.Y)) - half * .1, 0.0);
			most = std::max(most, sleeve - std::sqrt(over * over + beside * beside + std::min(ahead, 0.0) * std::min(ahead, 0.0)));
		}
		return most;
	};
	const double hangs = inside(elbow);
	if (hangs <= 0.0)
	{
		left = hangs;
		return 0.0;
	}
	// Close to the grip the cuff may touch however he turns, so it goes to where it is nearly as good as it gets.
	constexpr int Turns = 7; // more would lift the elbow like a wing
	constexpr double StepDeg = 5.0;
	double deep[Turns + 1] = {hangs}, least = hangs;
	const Vec3 arm = elbow - middle, across = Cross(along, arm); // the arm stands at right angles to along
	for (int turn = 1; turn <= Turns && least > 0.0; ++turn)
	{
		deep[turn] = inside(middle + arm * std::cos(turn * StepDeg * DegToRad) + across * std::sin(turn * StepDeg * DegToRad));
		least = std::min(least, deep[turn]);
	}
	left = least;
	const double enough = std::max(least, 0.0) + .2;
	int turn = 0;
	while (deep[turn] > enough)
	{
		++turn;
	}
	const double best = turn > 0 ? (turn - (enough - deep[turn]) / (deep[turn - 1] - deep[turn])) * StepDeg : 0.0;
	return best;
}

/** Puts the hands on the gun, or lets the arms hang, and sets the joints that can be hit accordingly. Call it once for a pose, before BodyZones. */
inline void HoldGun(BodyPose& pose, const GunHold& hold)
{
	using namespace BodyShapes;
	BodyBones& bones = pose.Bones;
	const BoneFrame chest = bones.Body ? bones.Chest : BoneFrame{pose.TorsoPoint({}), pose.TorsoPoint({1, 0, 0}) - pose.TorsoPoint({}),
		pose.TorsoPoint({0, 1, 0}) - pose.TorsoPoint({}), pose.TorsoPoint({0, 0, 1}) - pose.TorsoPoint({})};
	if (!bones.Swinging)
	{
		bones.Arms = false; // so that the joints below are the plain ones
	}
	if (hold.Man && hold.Id != WeaponId::Glock17 && bones.Body && bones.Limp <= 0.0)
	{
		bones.Head = CheekOnTheStock(bones.Head, hold);
		bones.Head.Origin += hold.Nod;
	}
	for (int i = 0; i < 2; ++i)
	{
		const double side = i == 0 ? -1.0 : 1.0, firm = hold.Firm(i == 0);
		const double hangs = hold.Shouldered * hold.Carried, rests = hangs * hold.Rests, settled = hold.Rests * Ramp(hold.Carried, .7, 1.0);
		Vec3 shoulder = chest.Point(bones.Body ? Vec3{0, Lerp(18.5, 20.0, hangs) * side, 141} : Vec3{0, 20 * side, 142}), elbow;
		shoulder += chest.Z * (-hold.Shouldered * Lerp(hold.Id == WeaponId::Glock17 ? 0.0 : 3.0, 1.5, hold.Carried)); // people who are used to a gun let their shoulders hang
		ShapeFrame hand;
		if (bones.Swinging)
		{
			elbow = bones.FreeElbow[i];
			hand = {bones.FreeHand[i].Origin, bones.FreeHand[i].X, bones.FreeHand[i].Y, bones.FreeHand[i].Z};
		}
		else
		{
			elbow = pose.ArmJoint(1, side);
			const Vec3 end = pose.ArmJoint(2, side);
			hand = Along(end - Normalized(end - elbow) * 4.0, elbow, chest.X * .3 + chest.Z);
		}
		Vec3 wrist = hand.Origin, palm = hand.Point({0, 0, -4});
		if (firm > 0.0)
		{
			HandHold grip = i == 0 && hold.Left ? *hold.Left : HoldOf(hold.Id, i == 0);
			double swing = 0.0;
			if (hold.Arms)
			{
				const Vec3& lead = hold.Arms->Shoulder[i];
				shoulder += (chest.X * lead.x + chest.Y * lead.y + chest.Z * lead.z) * firm;
				swing = hold.Arms->ElbowDeg[i] * side * DegToRad;
				grip.At.Origin += i == 0 ? hold.Arms->Slip : Vec3{};
			}
			if (i == 0 && hold.Id != WeaponId::Glock17)
			{
				// With the muzzle down the arm reaches further: the hand goes out to the end of the handguard, and takes it from the side and not from below.
				const double idle = 1.0 - Ramp(Length(grip.At.Origin - HoldOf(hold.Id, true).At.Origin), 0.0, 6.0), free = rests * idle; // unless it is at work
				const double hanging = hold.Id == WeaponId::M4A1 ? 6.0 : hold.Id == WeaponId::MP5A3 ? 2.0 : 3.0;
				if (hold.Man)
				{
					// The smaller hands lie on the middle of the handguard, clear of the magazine.
					const double middle = hold.Id == WeaponId::M4A1 ? 3.6 : hold.Id == WeaponId::AKM ? 5.0 : hold.Id == WeaponId::MP5A3 ? 1.8 : -2.4;
					grip.At.Origin.x += Lerp(middle * hold.Shouldered, hold.Id == WeaponId::M870 ? 1.0 : std::max(middle, hanging), rests) * idle;
				}
				else grip.At.Origin.x += hanging * free;
				const double rolls = (-45.0 * free - (hold.Man ? 85.0 * hold.Shouldered * (1.0 - rests) * idle : 0.0)) * DegToRad;
				grip.At = {grip.At.Origin, grip.At.X, RotateAround(grip.At.Y, grip.At.X, rolls), RotateAround(grip.At.Z, grip.At.X, rolls)};
			}
			ShapeFrame holding = hold.Gun.Inside(grip.At);
			Vec3 held = holding.Point(grip.Wrist);
			const bool pistol = hold.Id == WeaponId::Glock17;
			HandTurn turn = TurnTowardsArm(hold.Id, i == 0);
			if (pistol)
			{
				turn.Up += (i == 0 ? 15.0 : 20.0) * hold.Carried; // close to the chest the wrists stay straight too
				turn.Right += (i == 0 ? 25.0 : -15.0) * hold.Carried;
			}
			else if (i == 1)
			{
				turn.Up += Lerp(hold.Id == WeaponId::M4A1 ? 24.0 : hold.Id == WeaponId::M870 ? 28.0 : 11.0, hold.Id == WeaponId::M870 ? 6.0 : -5.0, settled) * hold.Carried; // loosely, so that the wrist stays straight while the muzzle hangs
			}
			const double carried = pistol ? hold.Carried : 0.0; // a stock stays in the shoulder of somebody who runs
			double outside = hold.Shouldered * (1.0 - carried);
			if (outside > 0.0 && i == 0 && hold.Left)
			{
				outside *= 1.0 - Ramp(Length(hold.Left->At.Origin - HoldOf(hold.Id, true).At.Origin), 0.0, 6.0); // a hand at work is where the work is
			}
			const double tucked = i == 1 && !pistol ? outside : 0.0;
			// Only the shoulder behind the stock comes up, and only as far as the butt needs to sit under the collar bone: the more he
			// aims, the more. The other one hangs and goes forward after its hand. A pistol is held out by both alike. After photographs
			// of soldiers and FM 3-22.9, 7-23: butt firmly in the shoulder, elbow close to the body, shoulders not rolled over.
			shoulder += (chest.X * ((hold.Man ? 4.0 : 3.0) + bones.Shrug) - chest.Y * bones.Shrug + chest.Z * (2.0 + 2.5 * bones.Shrug)) * (tucked * firm);
			shoulder += pistol ? (chest.X * 2.0 + chest.Z * 2.0) * (bones.Shrug * firm) : i == 0 ? chest.Z * (-Lerp(2.0, 0.5, hangs) * outside * firm) : Vec3{};
			const double turning = pistol ? hold.Shouldered : outside;
			if (turning > 0.0 && turn.Up != 0.0)
			{
				// The wrist sinks behind the grip and comes round it towards the elbow.
				const double rise = -turn.Up * turning * DegToRad, aside = turn.Right * turning * DegToRad;
				const Vec3 x = RotateAround(holding.X, holding.Z, aside), y = RotateAround(holding.Y, holding.Z, aside);
				holding = {holding.Origin, RotateAround(x, y, rise), y, RotateAround(holding.Z, y, rise)};
				held = holding.Point(grip.Wrist);
			}
			// The shoulder blade slides forward after a far hand, more so in a chest that stands square behind a stock, and hardly up.
			const double reach = i == 0 && !pistol ? hold.Shouldered : 0.0;
			const Vec3 out = held - shoulder;
			const Vec3 slid = shoulder + Normalized(out - chest.Z * (.7 * reach * Dot(out, chest.Z)))
				* (Clamp((Length(out) - 46.0) * (.5 + .2 * reach), 0.0, 5.0 + 3.0 * reach) + Clamp((Length(out) - 56.0) * .7, 0.0, 6.0));
			const double upper = UpperArmLength * 1.04, fore = ForearmLength * 1.06;
			const double far = std::max(Length(held - slid), 12.0), stretch = std::max(far / (.985 * (upper + fore)), 1.0);
			const double a = upper * stretch, b = fore * stretch, x = (a * a - b * b + far * far) / (2.0 * far);
			// Elbows hang under the gun, the firing one a little further out. Those of a pistol spread, so that the shooter sees
			// it between the forearms and not behind them.
			const double tight = hold.Man && hold.Id == WeaponId::M870 ? 1.1 : hold.Soldier ? .5 : hold.Man ? .27 : .3; // round the neck of a straight stock the hand comes from the side
			const double spread = pistol ? (i == 0 ? 1.0 : 1.5) : Lerp(i == 0 ? (hold.Man ? .6 : .28) : Lerp(.62, tight, tucked), i == 0 ? .6 : .95, rests);
			const Vec3 along = Normalized(held - slid);
			Vec3 down = chest.Z * -1.0 + chest.Y * (side * Lerp(spread, 1.15, carried)) - chest.X * Lerp(.25, .55, carried);
			if (hold.Soldier && i == 0 && !pistol)
			{
				// Under the gun it holds up, however far the chest is turned away behind the stock.
				const double aims = hold.Shouldered * (1.0 - hold.Carried);
				down = down * (1.0 - aims) + (hold.Gun.Z * -1.0 + hold.Gun.Y * (side * .25)) * aims;
			}
			const double deep = std::sqrt(std::max(a * a - x * x, 0.0));
			Vec3 bent = slid + along * x + RotateAround(Normalized(down - along * Dot(down, along)), along, swing) * deep;
			if (hold.Soldier && !pistol && i == 1)
			{
				const Vec3 middle = slid + along * x;
				bones.ElbowOut = hold.ElbowOut < 0.0 ? ElbowBesideStock(middle, bent, along, held, hold, bones.SleeveDeep) : hold.ElbowOut;
				bent = middle + RotateAround(bent - middle, along, bones.ElbowOut * DegToRad);
			}
			shoulder = shoulder * (1.0 - firm) + slid * firm;
			elbow = elbow * (1.0 - firm) + bent * firm;
			wrist = wrist * (1.0 - firm) + held * firm;
			hand = Mix(hand, holding, firm);
			palm = palm * (1.0 - firm) + (holding.Origin + held * .35) * (firm / 1.35);
		}
		bones.Shoulder[i] = shoulder;
		bones.Elbow[i] = elbow;
		bones.Wrist[i] = wrist;
		bones.Hand[i] = {hand.Origin, hand.X, hand.Y, hand.Z};
		bones.Palm[i] = palm;
	}
	bones.Arms = true;
}

/** The pieces on the joints that Gait.h and HoldGun have set. */
inline void PlaceBones(const BodyPose& pose, const GunHold& hold, BodyPlacements& out)
{
	using namespace BodyShapes;
	BodyPose copy;
	const BodyBones* bones = &pose.Bones;
	if (!bones->Arms)
	{
		copy = pose;
		HoldGun(copy, hold);
		bones = &copy.Bones;
	}
	const Vec3 origin = pose.TorsoPoint({});
	const Vec3 front = pose.TorsoPoint({1, 0, 0}) - origin, up = pose.TorsoPoint({0, 0, 1}) - origin;
	for (int i = 0; i < 2; ++i)
	{
		const auto of = [&](BodyPiece leftPiece) -> BodyPlacement& { return out.Pieces[static_cast<int>(leftPiece) + i]; };
		const Vec3 shoulder = bones->Shoulder[i], elbow = bones->Elbow[i], wrist = bones->Wrist[i];
		of(BodyPiece::LeftUpperArm) = {Along(elbow, shoulder, front), Length(shoulder - elbow) / UpperArmLength};
		of(BodyPiece::LeftForearm) = {Along(wrist, elbow, front * .6 + up * .4), Length(elbow - wrist) / ForearmLength};
		of(BodyPiece::LeftHand) = {{bones->Hand[i].Origin, bones->Hand[i].X, bones->Hand[i].Y, bones->Hand[i].Z}, 1.0};
		if (!bones->Body)
		{
			continue;
		}
		const Vec3* leg = bones->Leg[i];
		const auto bone = [&](const Vec3& low, const Vec3& high)
		{
			const Vec3 along = Normalized(high - low), right = Normalized(bones->LegRight[i] - along * Dot(along, bones->LegRight[i]), {0, 1, 0});
			return ShapeFrame{low, Cross(right, along), right, along};
		};
		of(BodyPiece::LeftThigh) = {bone(leg[1], leg[0]), Length(leg[0] - leg[1]) / ThighLength};
		of(BodyPiece::LeftShin) = {bone(leg[2], leg[1]), Length(leg[1] - leg[2]) / ShinLength};
		of(BodyPiece::LeftFoot) = {{bones->Foot[i].Origin, bones->Foot[i].X, bones->Foot[i].Y, bones->Foot[i].Z}, 1.0};
		out.ToeBend[i] = bones->ToeBend[i];
	}
	if (bones->Body)
	{
		const auto frame = [](const BoneFrame& f) { return ShapeFrame{f.Origin, f.X, f.Y, f.Z}; };
		out.Of(BodyPiece::Head).At = frame(bones->Head);
		out.Of(BodyPiece::Torso).At = frame(bones->Chest);
		out.Of(BodyPiece::Pelvis).At = frame(bones->Pelvis);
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
	PlaceBones(pose, hold, out);
	if (pose.Bones.Body)
	{
		return out;
	}
	for (int i = 0; i < 2; ++i)
	{
		const double side = i == 0 ? -1.0 : 1.0;
		const auto of = [&](BodyPiece leftPiece) -> BodyPlacement& { return out.Pieces[static_cast<int>(leftPiece) + i]; };

		// Legs only bend forwards and backwards, so the body's right fixes their twist, as it does for the gear.
		const Vec3 hip = pose.LegPoint(0, side), knee = pose.LegPoint(1, side), ankle = pose.LegPoint(2, side), toes = pose.LegPoint(3, side);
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
