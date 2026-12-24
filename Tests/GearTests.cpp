// What the crew wears: measured against real gear, against the body and the gun it must not get in the way of, and shot at.
#include <algorithm>
#include <vector>

#include "Check.h"
#include "Gear.h"
#include "Weapons.h"

using namespace PeakCore;

namespace
{
std::vector<BodyPose> SomePoses()
{
	std::vector<BodyPose> poses(6);
	poses[1].Lean.AngleDeg = -LeanPose::FullLeanDeg;
	poses[2].Lean.AngleDeg = 20;
	poses[2].Lean.Posture.Crouch = 1;
	poses[3].StrideAmount = 1;
	poses[3].StridePhase = 1.3;
	poses[4].Lean.Posture.Crouch = .5;
	poses[4].AimPitchDeg = 25;
	poses[5].FallDeg = 88;
	poses[5].Lean.AngleDeg = 10;
	return poses;
}

/** Where a point is in the part's own space, in half sizes: 1 is on the surface along that axis. */
Vec3 Within(const GearPlacement& place, const Vec3& point)
{
	const Vec3 offset = point - place.Center;
	return {Dot(offset, place.X) * 2 / place.Size.x, Dot(offset, place.Y) * 2 / place.Size.y, Dot(offset, place.Z) * 2 / place.Size.z};
}

bool Contains(const GearPart& part, const GearPlacement& place, const Vec3& point)
{
	const Vec3 w = Within(place, point);
	switch (part.Shape)
	{
	case GearShape::Sphere: return Dot(w, w) < 1;
	case GearShape::Cylinder: return std::fabs(w.z) < 1 && w.x * w.x + w.y * w.y < 1;
	default: return std::max({std::fabs(w.x), std::fabs(w.y), std::fabs(w.z)}) < 1;
	}
}

/** Points spread over the surface of a part. */
std::vector<Vec3> SurfaceOf(const GearPart& part, const GearPlacement& place)
{
	std::vector<Vec3> points;
	const auto add = [&](double x, double y, double z)
	{
		points.push_back(place.Center + place.X * (x * place.Size.x / 2) + place.Y * (y * place.Size.y / 2) + place.Z * (z * place.Size.z / 2));
	};
	constexpr int N = 24;
	for (int i = 0; i <= N; ++i)
	{
		for (int j = 0; j <= N; ++j)
		{
			const double u = 2.0 * i / N - 1, v = 2.0 * j / N - 1, c = std::cos(v * Pi), s = std::sin(v * Pi);
			if (part.Shape == GearShape::Box)
			{
				for (const double end : {-1.0, 1.0})
				{
					add(end, u, v);
					add(u, end, v);
					add(u, v, end);
				}
			}
			else if (part.Shape == GearShape::Sphere)
			{
				const double ring = std::sqrt(1 - u * u);
				add(ring * c, ring * s, u);
			}
			else
			{
				add(c, s, u);
				add(u * c, u * s, 1);
				add(u * c, u * s, -1);
			}
		}
	}
	return points;
}

double ToCapsule(const Vec3& point, const BodyCapsule<Zone>& capsule)
{
	const Vec3 axis = capsule.B - capsule.A;
	const double along = Clamp(Dot(point - capsule.A, axis) / std::max(Dot(axis, axis), 1e-9), 0.0, 1.0);
	return Length(point - capsule.A - axis * along) - capsule.Radius;
}

bool IsHeadgear(const GearPart& part) { return part.Where == Zone::Head; }
bool IsArm(Zone zone) { return zone == Zone::LeftArm || zone == Zone::RightArm; }

void TestParts()
{
	const std::vector<GearPart>& parts = GearParts();
	EXPECT(parts.size() <= static_cast<size_t>(MaxGearParts));
	int pouches = 0;
	for (const GearPart& part : parts)
	{
		EXPECT(part.Size.x > 0 && part.Size.y > 0 && part.Size.z > 0);
		EXPECT(part.Where < Zone::Count && part.Finish < GearFinish::Count);
		pouches += part.Finish == GearFinish::Pouch && part.Where == Zone::Abdomen;
	}
	EXPECT(pouches == 3);
}

void TestRealSizes()
{
	const BodyPose pose;
	double plateTop = 0, plateBottom = 1e9, plateWidth = 0, tallest = 0;
	for (const GearPart& part : GearParts())
	{
		if (part.Armor == GearArmor::Helmet)
		{
			// A size L high cut shell: about 27 x 23 cm.
			EXPECT_NEAR(part.Size.x, 26, 1.5);
			EXPECT_NEAR(part.Size.y, 23, 1.5);
		}
		for (const Vec3& point : SurfaceOf(part, PlaceGear(part, pose)))
		{
			if (part.Armor == GearArmor::Plate && point.x > 0)
			{
				plateTop = std::max(plateTop, point.z);
				plateBottom = std::min(plateBottom, point.z);
				plateWidth = std::max(plateWidth, 2 * point.y);
			}
			tallest = std::max(tallest, point.z);
			EXPECT(point.z > 0);
		}
	}
	EXPECT_NEAR(plateWidth, 25, .5);
	EXPECT_NEAR(plateTop - plateBottom, 30, 1);
	EXPECT(tallest > 180 && tallest < 183); // the helmet, not the antenna: he still fits a doorway
}

/** The head has to stay inside the helmet, and everything on it has to come clearly out of it: no flickering surfaces. */
void TestHead()
{
	const BodyPose pose;
	const BodyCapsule<Zone> head = BodyZones(pose)[0];
	EXPECT(head.Id == Zone::Head);
	for (const GearPart& part : GearParts())
	{
		if (!IsHeadgear(part))
		{
			continue;
		}
		const GearPlacement place = PlaceGear(part, pose);
		double out = -1e9;
		for (const Vec3& point : SurfaceOf(part, place))
		{
			out = std::max(out, ToCapsule(point, head));
		}
		EXPECT(out > 1 && out < 5);
		if (part.Armor == GearArmor::Helmet)
		{
			for (int i = 0; i < 2000; ++i)
			{
				const double up = 1 - 2 * (i + .5) / 2000, turn = i * 2.39996, ring = std::sqrt(1 - up * up);
				const Vec3 point = (up > 0 ? head.B : head.A) + Vec3{ring * std::cos(turn), ring * std::sin(turn), up} * (head.Radius + .3);
				EXPECT(point.z < 170 || Contains(part, place, point));
				EXPECT(point.z > 164 || point.x < 0 || !Contains(part, place, point)); // the eyes stay free
			}
		}
	}
}

/** Gear leaves room for the arms from level upwards. Aiming down, the elbows sink into the bare chest already, with or without gear. */
void TestArmsAreFree()
{
	for (const double pitch : {0.0, 20.0, 45.0})
	{
		for (const BodyPose& base : SomePoses())
		{
			BodyPose pose = base;
			pose.AimPitchDeg = pitch;
			const auto zones = BodyZones(pose);
			const GearMounts mounts(pose);
			for (const GearPart& part : GearParts())
			{
				if (part.Where == Zone::LeftLeg || part.Where == Zone::RightLeg)
				{
					continue;
				}
				double nearest = 1e9;
				for (const Vec3& point : SurfaceOf(part, mounts.Place(part)))
				{
					for (const auto& zone : zones)
					{
						nearest = IsArm(zone.Id) ? std::min(nearest, ToCapsule(point, zone)) : nearest;
					}
				}
				EXPECT(nearest > -.6); // cloth may touch
			}
		}
	}
}

/** Every gun, at the hip and aimed, as APeakCharacter::UpdateWeapon holds it. */
void TestGunIsFree()
{
	const BodyPose pose;
	const Vec3 eye = pose.TorsoPoint({8, 0, 165});
	for (int id = 0; id < static_cast<int>(WeaponId::Count); ++id)
	{
		const WeaponSpec& gun = GetWeapon(static_cast<WeaponId>(id));
		const bool pistol = static_cast<WeaponId>(id) == WeaponId::Glock17;
		for (const bool aimed : {false, true})
		{
			const Vec3 grip = eye + (aimed ? Vec3{pistol ? 48.0 : 30.0, 0, -gun.SightHeightCm} : Vec3{pistol ? 38.0 : 26.0, 13, -17});
			for (const GearPart& part : GearParts())
			{
				const GearPlacement place = PlaceGear(part, pose);
				int touching = 0;
				for (const WeaponPart& piece : gun.Parts)
				{
					const GearPart shape{Zone::Head, GearShape::Box, GearFinish::Rubber, grip + piece.Center, piece.Size, piece.PitchDeg, piece.YawDeg, piece.RollDeg};
					for (const Vec3& point : SurfaceOf(shape, PlaceGear(shape, pose)))
					{
						// An aimed stock is pressed against the cheek, so there only the gun in front of the face counts.
						touching += (!aimed || !IsHeadgear(part) || point.x > 14) && Contains(part, place, point);
					}
				}
				EXPECT(touching == 0);
			}
		}
	}
	// Nothing hangs in front of the eyes but the goggles.
	for (const GearPart& part : GearParts())
	{
		for (const Vec3& point : SurfaceOf(part, PlaceGear(part, pose)))
		{
			EXPECT(point.x < 14 || point.z < 160);
		}
	}
}

/** Each part keeps its place relative to the zone it is strapped to, in every pose. */
void TestFollowsBody()
{
	const BodyPose rest;
	const auto restZones = BodyZones(rest);
	for (const BodyPose& pose : SomePoses())
	{
		const auto zones = BodyZones(pose);
		const GearMounts mounts(pose);
		for (const GearPart& part : GearParts())
		{
			const GearPlacement place = mounts.Place(part), before = PlaceGear(part, rest);
			EXPECT_NEAR(Length(place.X), 1, 1e-9);
			EXPECT_NEAR(Dot(place.X, place.Y), 0, 1e-9);
			EXPECT_NEAR(Length(Cross(place.X, place.Y) - place.Z), 0, 1e-9); // turned, never mirrored
			double now = 1e9, then = 1e9;
			for (size_t i = 0; i < zones.size(); ++i)
			{
				if (zones[i].Id == part.Where)
				{
					now = std::min(now, ToCapsule(place.Center, zones[i]));
					then = std::min(then, ToCapsule(before.Center, restZones[i]));
				}
			}
			EXPECT_NEAR(now, then, part.Leg == LegPiece::Knee ? 1.5 : .5);
		}
	}
	// Standing still, a part is exactly where it was measured.
	for (const GearPart& part : GearParts())
	{
		EXPECT_NEAR(Length(PlaceGear(part, rest).Center - part.Center), 0, 1e-9);
	}
	// Crouched, the kneecaps look forward and up. Fallen on his face, the back plate looks at the sky.
	BodyPose low, fallen;
	low.Lean.Posture.Crouch = 1;
	fallen.FallDeg = 90;
	for (const GearPart& part : GearParts())
	{
		if (part.Leg == LegPiece::Knee)
		{
			const Vec3 front = PlaceGear(part, low).X;
			EXPECT(front.x > .5 && front.z > .2);
		}
		if (part.Armor == GearArmor::Plate && part.Center.x < 0)
		{
			EXPECT_NEAR(PlaceGear(part, fallen).X.z, 1, 1e-9);
		}
	}
	// Arms carry nothing yet, but a part put there has to follow them.
	const GearPart watch{Zone::LeftArm, GearShape::Box, GearFinish::Rubber, {42, 6, 140}, {3, 3, 3}};
	BodyPose up;
	up.AimPitchDeg = 40;
	EXPECT_NEAR(Length(PlaceGear(watch, up).Center - up.ArmPoint({42, 6, 140})), 0, 1e-9);
}

double Brightness(GearFinish finish)
{
	const GearLook& look = LookOf(finish);
	return .2126 * look.Red + .7152 * look.Green + .0722 * look.Blue;
}

void TestLooks()
{
	for (int i = 0; i < static_cast<int>(GearFinish::Count); ++i)
	{
		const GearFinish finish = static_cast<GearFinish>(i);
		EXPECT(Brightness(finish) > .009 && Brightness(finish) < .12); // dark concrete is .155
		EXPECT(LookOf(finish).Roughness > 0 && LookOf(finish).Roughness <= 1);
	}
	const auto apart = [](GearFinish light, GearFinish dark) { return Brightness(light) / Brightness(dark); };
	EXPECT(apart(GearFinish::Carrier, GearFinish::Cloth) > 1.33);
	EXPECT(apart(GearFinish::Pouch, GearFinish::Carrier) > 1.33);
	EXPECT(apart(GearFinish::Shell, GearFinish::Knit) > 1.33);
	EXPECT(apart(GearFinish::Cloth, GearFinish::Rubber) > 1.33);
	EXPECT(apart(GearFinish::Pouch, GearFinish::Cloth) < 3); // slight, not a pattern

	// The capsule numbers in BodyFinish have to match the order of BodyZones.
	const BodyPose pose;
	const auto zones = BodyZones(pose);
	EXPECT(zones.size() == 16);
	for (size_t i = 0; i < zones.size(); ++i)
	{
		const int index = static_cast<int>(i);
		const bool face = zones[i].Id == Zone::Head || zones[i].Id == Zone::Neck;
		const bool foot = zones[i].A.z < 10 && zones[i].B.z < 10;
		const bool hand = IsArm(zones[i].Id) && zones[i].B.x > 21;
		EXPECT((BodyFinish(index, 0) == GearFinish::Knit) == face);
		EXPECT((BodyFinish(index, 0) == GearFinish::Rubber) == foot);
		EXPECT((BodyFinish(index, 2) == GearFinish::Rubber) == (foot || hand));
		EXPECT((BodyFinish(index, 1) == GearFinish::Rubber) == foot);
	}
}

// ---------------------------------------------------------------- armour

ArmorStrike Strike(const BodyPose& pose, const Vec3& target, const Vec3& from, WeaponId weapon)
{
	const Cartridge& round = GetWeapon(weapon).Round;
	const Vec3 dir = Normalized(target - from);
	return StrikeArmor(pose, from, dir, 2000, round, round.MuzzleVelocity);
}

void TestPlates()
{
	for (const BodyPose& pose : SomePoses())
	{
		const auto at = [&](Vec3 upright) { return pose.TorsoPoint(upright); };
		for (int id = 0; id < static_cast<int>(WeaponId::Count); ++id)
		{
			const WeaponId weapon = static_cast<WeaponId>(id);
			for (const double side : {-1.0, 1.0}) // back, front
			{
				const Vec3 heart{0, -2, 128}, high{0, 0, 139};
				for (const Vec3& target : {heart, high})
				{
					const ArmorStrike hit = Strike(pose, at(target), at(target + Vec3{side * 400, 0, 0}), weapon);
					EXPECT(hit.Struck == GearArmor::Plate && hit.Stopped && hit.SpeedAfter == 0.0);
					EXPECT(hit.Shock > .1 && hit.Shock < .7); // stopped, not shrugged off
				}
				// Open: throat, armpit, belly under the plate, pelvis.
				for (const Vec3& target : {Vec3{0, 0, 151}, Vec3{0, 16, 137}, Vec3{0, -15, 130}, Vec3{0, 0, 109}, Vec3{0, 4, 98}})
				{
					EXPECT(Strike(pose, at(target), at(target + Vec3{side * 400, 0, 0}), weapon).Struck == GearArmor::None);
				}
				// From the side there is no plate, only the arm and then the chest.
				EXPECT(Strike(pose, at(heart), at(heart + Vec3{0, side * 400, 0}), weapon).Struck == GearArmor::None);
			}
		}
	}
	const BodyPose pose;
	EXPECT(Strike(pose, {0, 0, 128}, {400, 0, 128}, WeaponId::AKM).Shock > Strike(pose, {0, 0, 128}, {400, 0, 128}, WeaponId::Glock17).Shock);

	// Level IV is defined by a .30-06 AP bullet at 878 m/s. An anti-materiel rifle is beyond any vest.
	Cartridge test = GetWeapon(WeaponId::AKM).Round;
	test.MassKg = .0108;
	test.DiameterM = .00782;
	EXPECT(StrikeArmor(pose, {400, 0, 128}, {-1, 0, 0}, 2000, test, 878).Stopped);
	test.MassKg = .042;
	test.DiameterM = .01295;
	const ArmorStrike through = StrikeArmor(pose, {400, 0, 128}, {-1, 0, 0}, 2000, test, 890);
	EXPECT(!through.Stopped && through.SpeedAfter > 300 && through.SpeedAfter < 890);
	// Out of reach or flying away, nothing is struck.
	EXPECT(StrikeArmor(pose, {400, 0, 128}, {-1, 0, 0}, 300, test, 890).Struck == GearArmor::None);
	EXPECT(StrikeArmor(pose, {400, 0, 128}, {1, 0, 0}, 2000, test, 890).Struck == GearArmor::None);
}

void TestHelmet()
{
	for (const BodyPose& pose : SomePoses())
	{
		const auto shoot = [&](Vec3 target, Vec3 way, WeaponId weapon) { return Strike(pose, pose.TorsoPoint(target), pose.TorsoPoint(target + way * 400), weapon); };
		// Glancing off the side of the crown.
		const Vec3 glancing{0, 8, 175}, ahead{1, 0, 0};
		const ArmorStrike pistol = shoot(glancing, ahead, WeaponId::MP5A3), rifle = shoot(glancing, ahead, WeaponId::M4A1);
		EXPECT(pistol.Struck == GearArmor::Helmet && pistol.AngleDeg > ArmorRules::HelmetSquareDeg && pistol.Stopped);
		EXPECT(pistol.Shock > .3);
		EXPECT(rifle.Struck == GearArmor::Helmet && !rifle.Stopped && rifle.SpeedAfter > 700);
		EXPECT(!shoot(glancing, ahead, WeaponId::AKM).Stopped);
		// Square on the side a pistol round gets in, slowed.
		const ArmorStrike square = shoot({0, 0, 171.5}, {0, 1, 0}, WeaponId::Glock17);
		EXPECT(square.Struck == GearArmor::Helmet && square.AngleDeg < 10 && !square.Stopped);
		EXPECT(square.SpeedAfter > 150 && square.SpeedAfter < 300);
		// The face and the throat are open, and so is the way up under the chin.
		for (const Vec3& target : {Vec3{0, 0, 164}, Vec3{0, 0, 158}, Vec3{0, 0, 151}})
		{
			EXPECT(shoot(target, ahead, WeaponId::Glock17).Struck == GearArmor::None);
		}
		EXPECT(shoot({0, 0, 166}, Normalized({.6, 0, -.8}), WeaponId::Glock17).Struck != GearArmor::Helmet);
	}
}

void TestTraceArmored()
{
	const BodyPose pose;
	const auto shoot = [&](Vec3 from, Vec3 dir, WeaponId weapon)
	{
		const Cartridge& round = GetWeapon(weapon).Round;
		return TraceArmored(pose, from, dir, 2000, round, round.MuzzleVelocity);
	};
	// Between the arms the plate leaves the body whole.
	const ArmoredTrack plate = shoot({400, 0, 122}, {-1, 0, 0}, WeaponId::AKM);
	EXPECT(plate.Armor.Stopped && !plate.Body.Hit);
	// Where the forearm crosses the plate it is hit, and the chest behind it is not.
	const ArmoredTrack arm = shoot({400, -4, 135}, {-1, 0, 0}, WeaponId::M4A1);
	EXPECT(arm.Armor.Stopped && arm.Body.Hit);
	EXPECT(arm.Body.ZoneDamage[static_cast<int>(Zone::LeftArm)] > 0);
	EXPECT(arm.Body.ZoneDamage[static_cast<int>(Zone::Thorax)] == 0);
	EXPECT(arm.Body.EntryPoint.x > arm.Body.ExitPoint.x);
	EXPECT(arm.Body.ExitDistance > arm.Body.EntryDistance && arm.Body.ExitDistance < arm.Armor.Distance);
	EXPECT(arm.Armor.Shock < shoot({400, 0, 122}, {-1, 0, 0}, WeaponId::M4A1).Armor.Shock); // the arm took some of it
	// From the side the chest is as open as without a vest.
	const ArmoredTrack side = shoot({0, 300, 137}, {0, -1, 0}, WeaponId::M4A1);
	EXPECT(side.Armor.Struck == GearArmor::None && side.Body.Struck(Organ::RightLung));
	// Head: face and rifle kill, a pistol round square on the helmet kills, a glancing one does not.
	EXPECT(shoot({400, 0, 165}, {-1, 0, 0}, WeaponId::Glock17).Body.Struck(Organ::Brain));
	EXPECT(shoot({0, 400, 171}, {0, -1, 0}, WeaponId::Glock17).Body.Struck(Organ::Brain));
	EXPECT(shoot({400, 5, 172}, {-1, 0, 0}, WeaponId::M4A1).Body.Struck(Organ::Brain));
	const ArmoredTrack glancing = shoot({400, 8, 175}, {-1, 0, 0}, WeaponId::Glock17);
	EXPECT(glancing.Armor.Stopped && !glancing.Body.Hit);
}
}

int main()
{
	TestParts();
	TestRealSizes();
	TestHead();
	TestArmsAreFree();
	TestGunIsFree();
	TestFollowsBody();
	TestLooks();
	TestPlates();
	TestHelmet();
	TestTraceArmored();
	return Report();
}
