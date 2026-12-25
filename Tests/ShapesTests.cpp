// The generated guns and people: closed, lit from the right side, light enough, as large as the real thing, and with
// sights that still line up with the aiming code.
#include <algorithm>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

#include "BodyModels.h"
#include "Check.h"
#include "WeaponModels.h"
#include "WeaponMotion.h"
#include "WeaponRig.h"

using namespace PeakCore;
using namespace PeakCore::Shapes;

namespace
{
const Vec3& At(const ShapeMesh& mesh, int index) { return mesh.Vertices[static_cast<size_t>(index)].At; }

/** Calls the visitor with the three indices of every triangle. */
template <typename Visit>
void EachTriangle(const ShapeMesh& mesh, const Visit& visit)
{
	for (const ShapeSection& section : mesh.Sections)
	{
		for (size_t i = 0; i + 2 < section.Indices.size(); i += 3)
		{
			visit(section.Indices[i], section.Indices[i + 1], section.Indices[i + 2], section.Slot);
		}
	}
}

struct Extent
{
	Vec3 Low{1e9, 1e9, 1e9}, High{-1e9, -1e9, -1e9};
};
Extent ExtentOf(const ShapeMesh& mesh)
{
	Extent e;
	for (const ShapeVertex& v : mesh.Vertices)
	{
		e.Low = {std::min(e.Low.x, v.At.x), std::min(e.Low.y, v.At.y), std::min(e.Low.z, v.At.z)};
		e.High = {std::max(e.High.x, v.At.x), std::max(e.High.y, v.At.y), std::max(e.High.z, v.At.z)};
	}
	return e;
}

/** What every mesh has to be, whatever it shows. */
void CheckMesh(const ShapeMesh& mesh, int slots)
{
	bool numbers = true, unit = true, inside = true, area = true, lit = true, used = true;
	std::vector<bool> seen(mesh.Vertices.size(), false);
	for (const ShapeVertex& v : mesh.Vertices)
	{
		for (const double value : {v.At.x, v.At.y, v.At.z, v.Normal.x, v.Normal.y, v.Normal.z})
		{
			numbers = numbers && std::isfinite(value) && std::fabs(value) < 250.0;
		}
		unit = unit && std::fabs(Length(v.Normal) - 1.0) < 1e-6;
	}
	// A closed surface runs along every edge as often one way as the other.
	std::map<std::tuple<long, long, long>, int> corners;
	std::map<std::pair<int, int>, int> edges;
	const auto corner = [&](int index)
	{
		const Vec3& p = At(mesh, index);
		const auto key = std::make_tuple(std::lround(p.x * 1e5), std::lround(p.y * 1e5), std::lround(p.z * 1e5));
		return corners.emplace(key, static_cast<int>(corners.size())).first->second;
	};
	double volume = 0.0;
	EachTriangle(mesh, [&](int a, int b, int c, int slot)
	{
		const int count = static_cast<int>(mesh.Vertices.size());
		if (std::min({a, b, c}) < 0 || std::max({a, b, c}) >= count || slot < 0 || slot >= slots)
		{
			inside = false;
			return;
		}
		const Vec3 cross = Cross(At(mesh, b) - At(mesh, a), At(mesh, c) - At(mesh, a));
		area = area && Length(cross) > 1e-5;
		volume += Dot(At(mesh, a), Cross(At(mesh, b), At(mesh, c)));
		for (const int i : {a, b, c})
		{
			seen[static_cast<size_t>(i)] = true;
			lit = lit && Dot(mesh.Vertices[static_cast<size_t>(i)].Normal, Normalized(cross)) > .05;
		}
		const int ka = corner(a), kb = corner(b), kc = corner(c);
		++edges[{ka, kb}];
		++edges[{kb, kc}];
		++edges[{kc, ka}];
	});
	int open = 0;
	for (const auto& [edge, count] : edges)
	{
		const auto back = edges.find({edge.second, edge.first});
		open += back == edges.end() || back->second != count ? 1 : 0;
	}
	for (const bool s : seen)
	{
		used = used && s;
	}
	EXPECT(mesh.Triangles() > 0);
	EXPECT(numbers && unit && inside && used);
	EXPECT(area);          // no triangle without a surface
	EXPECT(lit);           // normals on the outer side of their own triangles
	EXPECT(open == 0);     // no gaps
	EXPECT(volume > 0.0);  // the outside is outside
}

/** One solid at a time, where the direction of each face can be told for certain. */
void TestPrimitives()
{
	const std::vector<std::pair<Solid, double>> solids = {
		{BevelBox({-1, -2, -3}, {1, 2, 3}, .1), 48.0}, {SharpBox({-1, -2, -3}, {1, 2, 3}), 48.0}, {Rod(-5, 5, 2, .1, 24), Pi * 40},
		{Plate({{0, 0}, {4, 0}, {4, 1}, {1, 1}, {1, 4}, {0, 4}}, -1, 1, .05), 14.0}, {Bar({{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}, 0, 6, .05), 24.0},
		{Lathe({{-1, 2}, {-1, 3}, {1, 3}, {1, 2}}, 32, true), 2 * Pi * 5}, {Ball({3, 2, 1}, {1, 2, 3}, 32, 16), 4.0 / 3.0 * Pi * 6},
		{Limb({{{0, 0, 0}, 1, 2}, {{0, 0, 10}, 1, 2}}, {1, 0, 0}, 32), 2 * Pi * 10}, {Strip({{0, 0}, {5, 0}, {5, 5}}, .4, -.5, .5), 4.0},
		{Tube(0, 10, 2, 1, 3, .1, 32), Pi * (40 - 3)}};
	for (const auto& [solid, volume] : solids)
	{
		EXPECT_NEAR(solid.Volume(), volume, volume * .05);
		Solid mirrored = solid;
		EXPECT_NEAR(mirrored.Mirror().Volume(), solid.Volume(), 1e-9);
		CheckMesh(ShapeBuilder().Add(solid, 0).Result(), 1);
	}
	// The top of a bevelled box is flat to the light in spite of its round edges.
	const ShapeMesh box = ShapeBuilder().Add(BevelBox({-1, -2, -3}, {1, 2, 3}, .1), 0).Result();
	for (const ShapeVertex& v : box.Vertices)
	{
		EXPECT(std::max({std::fabs(v.Normal.x), std::fabs(v.Normal.y), std::fabs(v.Normal.z)}) > .93);
	}
}

// ---------------------------------------------------------------- guns

struct Seen
{
	double Distance = 1e9; // forward from the eye, 1e9 for a clear view
	Vec3 Point;
};

/** The first surface seen from the aiming eye, as in APeakCharacter::UpdateWeapon, in degrees right of and above the sight line. */
Seen Look(const ShapeMesh& mesh, WeaponId id, double rightDeg, double upDeg)
{
	const Vec3 eye{-SightedHold(id).x, 0, GetWeapon(id).SightHeightCm};
	const Vec3 direction{1, std::tan(rightDeg * DegToRad), std::tan(upDeg * DegToRad)};
	Seen seen;
	EachTriangle(mesh, [&](int a, int b, int c, int)
	{
		const Vec3 e1 = At(mesh, b) - At(mesh, a), e2 = At(mesh, c) - At(mesh, a), p = Cross(direction, e2), from = eye - At(mesh, a);
		const double det = Dot(e1, p);
		if (std::fabs(det) < 1e-12)
		{
			return;
		}
		const double u = Dot(from, p) / det;
		const Vec3 q = Cross(from, e1);
		const double v = Dot(direction, q) / det, t = Dot(e2, q) / det;
		if (u >= 0.0 && v >= 0.0 && u + v <= 1.0 && t > 0.0 && t < seen.Distance)
		{
			seen = {t, eye + direction * t};
		}
	});
	return seen;
}
bool Clear(const Seen& seen) { return seen.Distance > 1e8; }

struct RealGun
{
	WeaponId Id;
	double LengthCm, HeightCm, WidthCm;
	double SightRadiusCm;
	bool Aperture;
};
// Lengths and sight radii as in WeaponTests.cpp. Heights are the makers' with the magazine in, widths without charging handles.
const RealGun RealGuns[] = {
	{WeaponId::M4A1, 83.8, 26.5, 7.5, 36.8, true}, {WeaponId::AKM, 88.0, 28.5, 7.5, 37.8, false}, {WeaponId::MP5A3, 68.0, 26.0, 6.5, 34.0, true},
	{WeaponId::Glock17, 20.4, 13.9, 3.4, 16.5, false}, {WeaponId::M870, 97.5, 15.5, 5.0, 36.0, false}};

void TestWeapons()
{
	for (const RealGun& gun : RealGuns)
	{
		const WeaponSpec& spec = GetWeapon(gun.Id);
		const ShapeMesh mesh = MakeWeaponModel(gun.Id);
		CheckMesh(mesh, 5);
		EXPECT(mesh.Triangles() >= 1500 && mesh.Triangles() <= 6000);
		EXPECT(mesh.Sections.size() <= 5); // each is a draw call

		const Extent size = ExtentOf(mesh);
		EXPECT_NEAR(size.High.x - size.Low.x, gun.LengthCm, gun.LengthCm * .025);
		EXPECT_NEAR(size.High.x, spec.MuzzleForwardCm, .3); // bullets leave from the end of the barrel
		EXPECT_NEAR(size.High.z - size.Low.z, gun.HeightCm, gun.HeightCm * .08);
		EXPECT_NEAR(size.High.y - size.Low.y, gun.WidthCm, gun.WidthCm * .3);

		// The muzzle is a hole, not a plug.
		const ShapeMesh& m = mesh;
		bool open = true;
		EachTriangle(m, [&](int a, int b, int c, int)
		{
			const Vec3 middle = (At(m, a) + At(m, b) + At(m, c)) * (1.0 / 3.0);
			open = open && !(middle.x > spec.MuzzleForwardCm - .3 && std::hypot(middle.y, middle.z) < .25);
		});
		EXPECT(open);

		// The target itself, and a little around it, is in plain view.
		for (double right = -.2; right <= .21; right += .05)
		{
			for (double up = .03; up <= .31; up += .04)
			{
				EXPECT(Clear(Look(mesh, gun.Id, right, up)));
			}
		}
		// Just below it stands the front sight, with light on both sides.
		const Seen tip = Look(mesh, gun.Id, 0, -.03);
		EXPECT(!Clear(tip));
		EXPECT_NEAR(tip.Point.z, spec.SightHeightCm, .1);
		EXPECT(Clear(Look(mesh, gun.Id, .24, -.03)) && Clear(Look(mesh, gun.Id, -.24, -.03)));
		// Around it the rear sight: a whole ring, or a notch open at the top.
		const double out = gun.Aperture ? 2.45 : .75;
		const Seen rear = Look(mesh, gun.Id, out, -.05);
		EXPECT(!Clear(rear) && !Clear(Look(mesh, gun.Id, -out, -.05)));
		EXPECT_NEAR(tip.Point.x - rear.Point.x, gun.SightRadiusCm, 1.0);
		for (int i = 0; i < 24; ++i)
		{
			const double angle = i * Pi / 12;
			const Seen seen = Look(mesh, gun.Id, (gun.Aperture ? 2.45 : 1.45) * std::sin(angle), (gun.Aperture ? 2.45 : 1.45) * std::cos(angle));
			EXPECT(!gun.Aperture || !Clear(seen));
			EXPECT(gun.Aperture || 1.45 * std::cos(angle) < .9 || std::fabs(1.45 * std::sin(angle)) > .5 || Clear(seen));
		}
	}
}

/** The glowing dot stands at the tip of the front sight and never above the point of aim, on both kinds of gun. */
void TestFrontMarks()
{
	for (const RealGun& gun : RealGuns)
	{
		const double height = GetWeapon(gun.Id).SightHeightCm, eye = -SightedHold(gun.Id).x;
		const Seen tip = Look(MakeWeaponModel(gun.Id), gun.Id, 0, -.03);
		for (const bool real : {false, true})
		{
			const SightMark mark = FrontMark(gun.Id, real);
			EXPECT_NEAR(mark.High.z, height, 1e-9); // the blade ends at the line of sight
			EXPECT_NEAR(mark.Low.y, -mark.High.y, 1e-9);
			EXPECT_NEAR(mark.Dot.y, 0, 1e-9);
			const double top = mark.Dot.z + .5 * mark.DotCm;
			EXPECT(top < height && top > height - .05 && mark.Dot.z > height - .25);
			EXPECT(mark.DotCm < mark.High.y - mark.Low.y); // black all round it
			EXPECT_NEAR(mark.Dot.x, mark.Low.x, 1e-9);
			// In pixels of a picture 1280 wide with the 65 degrees of an aimed gun.
			const double perCm = 640.0 / std::tan(32.5 * DegToRad) / (mark.Dot.x - eye);
			EXPECT(mark.DotCm * perCm >= 3.8 && mark.DotCm * perCm <= 6.0);
			EXPECT((mark.High.y - mark.Low.y) * perCm <= 7.0);
			EXPECT(mark.High.y < .24 * DegToRad * (mark.Dot.x - eye)); // TestWeapons wants light from there on
		}
		// The generated post is inside the blade. Tools/assets/weapon_preview.py looks at the real ones.
		const SightMark mark = FrontMark(gun.Id, false);
		EXPECT(tip.Point.x > mark.Low.x && tip.Point.x < mark.High.x);
		EXPECT(mark.On == (gun.Id == WeaponId::Glock17 ? GunPart::Bolt : GunPart::Body));
	}
}

// ---------------------------------------------------------------- people

constexpr int Pieces = static_cast<int>(BodyPiece::Count);

/** How far a point is outside the nearest hit capsule. */
double Outside(const std::vector<BodyCapsule<Zone>>& zones, const Vec3& p)
{
	double least = 1e9;
	for (const auto& zone : zones)
	{
		const Vec3 axis = zone.B - zone.A;
		const Vec3 nearest = zone.A + axis * Clamp(Dot(p - zone.A, axis) / Dot(axis, axis), 0.0, 1.0);
		least = std::min(least, Length(p - nearest) - zone.Radius);
	}
	return least;
}

std::vector<BodyPose> Poses()
{
	std::vector<BodyPose> poses(9);
	poses[1].Lean.AngleDeg = 32;
	poses[2].Lean.AngleDeg = -32;
	poses[2].Lean.Posture.Crouch = 1;
	poses[3].StrideAmount = 1;
	poses[3].StridePhase = 1.3;
	poses[4].StrideAmount = 1;
	poses[4].StridePhase = 3.9;
	poses[5].Lean.Posture.Down = 1;
	poses[6].Lean.Posture.Down = 1;
	poses[6].LegRoom = 0;
	poses[7].FallDeg = 88;
	poses[8].AimPitchDeg = 60;
	return poses;
}

void TestBodies()
{
	for (int o = 0; o < static_cast<int>(Attire::Count); ++o)
	{
		const Attire outfit = static_cast<Attire>(o);
		for (int h = 0; h < static_cast<int>(HandShape::Count); ++h)
		{
			int triangles = 0;
			size_t calls = 0;
			for (int i = 0; i < Pieces; ++i)
			{
				const ShapeMesh mesh = MakeBodyModel(static_cast<BodyPiece>(i), outfit, static_cast<HandShape>(h));
				triangles += mesh.Triangles();
				calls += mesh.Sections.size();
				const bool hand = i == static_cast<int>(BodyPiece::LeftHand) || i == static_cast<int>(BodyPiece::RightHand);
				if (h == 0 || hand)
				{
					CheckMesh(mesh, BodySlot::Count);
				}
			}
			EXPECT(triangles <= (outfit == Attire::Player ? 32000 : 6000));
			EXPECT(calls <= 32);
		}
	}
}

/** What is drawn is what can be shot, apart from gear standing off the body and from arms that follow a gun. */
void TestOnTheCapsules()
{
	for (const BodyPose& pose : Poses())
	{
		const auto zones = BodyZones(pose);
		const BodyPlacements places = PlaceBody(pose, {});
		for (const Attire outfit : {Attire::Guest, Attire::Crew})
		{
			for (int i = 0; i < Pieces; ++i)
			{
				const BodyPiece piece = static_cast<BodyPiece>(i);
				const ShapeMesh mesh = MakeBodyModel(piece, outfit, HandShape::Relaxed);
				const bool hand = piece == BodyPiece::LeftHand || piece == BodyPiece::RightHand;
				const bool foot = piece == BodyPiece::LeftFoot || piece == BodyPiece::RightFoot; // a shoe is longer than its capsule
				const double allowed = outfit == Attire::Crew ? 8.5 : hand ? 9.0 : foot ? 7.0 : 5.0;
				double furthest = -1e9;
				for (const ShapeVertex& v : mesh.Vertices)
				{
					const BodyPlacement& place = places.Of(piece);
					const Vec3 p = place.At.Point({v.At.x, v.At.y, v.At.z * place.Length});
					if (outfit == Attire::Crew && piece == BodyPiece::Torso && v.At.x < -13.0 && v.At.z > 128.0)
					{
						continue; // the antenna
					}
					furthest = std::max(furthest, Outside(zones, p));
				}
				EXPECT(furthest <= allowed);
				if (furthest > allowed)
				{
					std::printf("  piece %d of outfit %d reaches %.1f cm out\n", i, static_cast<int>(outfit), furthest);
				}
			}
		}
	}
	// Standing, the soles are on the ground and the head is as high as before.
	const BodyPlacements stand = PlaceBody(BodyPose(), {});
	const BodyPlacement& right = stand.Of(BodyPiece::RightFoot);
	double low = 1e9;
	for (const ShapeVertex& v : MakeBodyModel(BodyPiece::RightFoot, Attire::Guest, HandShape::Relaxed).Vertices)
	{
		low = std::min(low, right.At.Point(v.At).z);
	}
	EXPECT_NEAR(low, 0.0, .3);
	EXPECT_NEAR(ExtentOf(MakeBodyModel(BodyPiece::Head, Attire::Guest, HandShape::Relaxed)).High.z, 178.5, 1.0);
}

bool IsFrame(const ShapeFrame& f)
{
	return std::fabs(Dot(f.X, f.Y)) < 1e-6 && std::fabs(Dot(f.Y, f.Z)) < 1e-6 && std::fabs(Dot(f.X, f.Z)) < 1e-6
		&& Length(Cross(f.X, f.Y) - f.Z) < 1e-6 && std::fabs(Length(f.X) - 1.0) < 1e-6;
}

void TestHolds()
{
	for (const BodyPose& pose : Poses())
	{
		for (int w = 0; w < static_cast<int>(WeaponId::Count); ++w)
		{
			const WeaponId id = static_cast<WeaponId>(w);
			for (const double aim : {0.0, 1.0})
			{
				const bool pistol = id == WeaponId::Glock17;
				const Vec3 hip{pistol ? 38.0 : 26.0, 13, -17}, sighted = SightedHold(id);
				GunHold hold;
				hold.Id = id;
				hold.Gun.Origin = pose.TorsoPoint({8, 0, 165}) + hip * (1.0 - aim) + sighted * aim;
				for (const double firmness : {0.0, .3, .7, 1.0})
				{
					hold.Firmness = firmness;
					const BodyPlacements places = PlaceBody(pose, hold);
					for (const BodyPlacement& place : places.Pieces)
					{
						EXPECT(IsFrame(place.At));
						EXPECT_NEAR(place.Length, 1.4, 1.0);
					}
					EXPECT((HandShapeOf(hold, true) == HandShape::Relaxed) == (firmness < .5));
				}
				if (pose.FallDeg > 0.0 || pose.AimPitchDeg > 0.0)
				{
					continue; // nobody holds a level gun in these
				}
				hold.Firmness = 1.0;
				const BodyPlacements places = PlaceBody(pose, hold);
				for (const bool left : {true, false})
				{
					const HandHold grip = HoldOf(id, left);
					const BodyPlacement& hand = places.Of(left ? BodyPiece::LeftHand : BodyPiece::RightHand);
					const BodyPlacement& forearm = places.Of(left ? BodyPiece::LeftForearm : BodyPiece::RightForearm);
					const BodyPlacement& upper = places.Of(left ? BodyPiece::LeftUpperArm : BodyPiece::RightUpperArm);
					EXPECT(Length(hand.At.Origin - hold.Gun.Point(grip.At.Origin)) < 1e-6);
					EXPECT(Length(forearm.At.Origin - hand.At.Point(grip.Wrist)) < 1e-6); // the sleeve ends at the hand
					const Vec3 elbow = forearm.At.Point({0, 0, BodyShapes::ForearmLength * forearm.Length});
					EXPECT(Length(elbow - upper.At.Origin) < 1e-6);
					const double reach = Length(forearm.At.Origin - upper.At.Point({0, 0, BodyShapes::UpperArmLength * upper.Length}));
					EXPECT(reach < 70.0); // an arm that long still looks like one
				}
			}
		}
	}
}

/** Aiming, the player looks along the sights: no hand or sleeve may stand in that line. */
void TestClearSights()
{
	const BodyPose pose;
	for (int w = 0; w < static_cast<int>(WeaponId::Count); ++w)
	{
		GunHold hold;
		hold.Id = static_cast<WeaponId>(w);
		hold.Firmness = 1.0;
		const Vec3 eye = pose.TorsoPoint({8, 0, 165});
		hold.Gun.Origin = eye + SightedHold(hold.Id);
		const BodyPlacements places = PlaceBody(pose, hold);
		double highest = -1e9;
		for (const BodyPiece piece : {BodyPiece::LeftForearm, BodyPiece::RightForearm, BodyPiece::LeftHand, BodyPiece::RightHand})
		{
			const bool left = piece == BodyPiece::LeftForearm || piece == BodyPiece::LeftHand;
			const ShapeMesh mesh = MakeBodyModel(piece, Attire::Player, HandShapeOf(hold, left));
			const BodyPlacement& place = places.Of(piece);
			for (const ShapeVertex& vertex : mesh.Vertices)
			{
				const Vec3 seen = place.At.Point({vertex.At.x, vertex.At.y, vertex.At.z * place.Length}) - eye;
				if (seen.x > 5.0 && std::fabs(seen.y) < seen.x * .15)
				{
					highest = std::max(highest, seen.z / seen.x);
				}
			}
		}
		EXPECT(highest < -.02);
	}
}
}

int main()
{
	TestPrimitives();
	TestWeapons();
	TestFrontMarks();
	TestBodies();
	TestOnTheCapsules();
	TestHolds();
	TestClearSights();
	return Report();
}
