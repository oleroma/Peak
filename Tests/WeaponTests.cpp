// The guns as they look: measured against the real ones, and checked by looking along their sights.
#include <algorithm>
#include <vector>

#include "Check.h"
#include "Weapons.h"

using namespace PeakCore;

namespace
{
/** A part's axes, turned the way Unreal's FRotator turns them: x forward, y right, z up. */
struct Axes
{
	Vec3 X, Y, Z;
};

Axes AxesOf(const WeaponPart& part)
{
	const double sp = std::sin(part.PitchDeg * DegToRad), cp = std::cos(part.PitchDeg * DegToRad);
	const double sy = std::sin(part.YawDeg * DegToRad), cy = std::cos(part.YawDeg * DegToRad);
	const double sr = std::sin(part.RollDeg * DegToRad), cr = std::cos(part.RollDeg * DegToRad);
	return {{cp * cy, cp * sy, sp}, {sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp}, {-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp}};
}

/** How far a part reaches along a direction from its centre. */
double Reach(const WeaponPart& part, const Vec3& along)
{
	const Axes a = AxesOf(part);
	const double x = std::fabs(Dot(a.X, along)) * part.Size.x / 2;
	const double y = std::fabs(Dot(a.Y, along)) * part.Size.y / 2, z = std::fabs(Dot(a.Z, along)) * part.Size.z / 2;
	return x + (part.Shape == PartShape::Box ? y + z : std::hypot(y, z));
}

/** Whether a ray meets the part, and where it enters. */
bool Hits(const WeaponPart& part, const Vec3& from, const Vec3& direction, double& distance)
{
	const Axes a = AxesOf(part);
	const Vec3 offset = from - part.Center;
	const double start[3] = {Dot(offset, a.X), Dot(offset, a.Y), Dot(offset, a.Z)};
	const double step[3] = {Dot(direction, a.X), Dot(direction, a.Y), Dot(direction, a.Z)};
	const double half[3] = {part.Size.x / 2, part.Size.y / 2, part.Size.z / 2};
	double enter = 0.0, leave = 1000.0;
	for (int i = 0; i < (part.Shape == PartShape::Box ? 3 : 1); ++i)
	{
		if (std::fabs(step[i]) < 1e-12)
		{
			if (std::fabs(start[i]) > half[i])
			{
				return false;
			}
			continue;
		}
		const double p = (-half[i] - start[i]) / step[i], q = (half[i] - start[i]) / step[i];
		enter = std::max(enter, std::min(p, q));
		leave = std::min(leave, std::max(p, q));
	}
	if (part.Shape == PartShape::Cylinder)
	{
		const double y = start[1] / half[1], z = start[2] / half[2], dy = step[1] / half[1], dz = step[2] / half[2];
		const double qa = dy * dy + dz * dz, qb = y * dy + z * dz, qc = y * y + z * z - 1.0;
		if (qa < 1e-15)
		{
			if (qc > 0.0)
			{
				return false;
			}
		}
		else
		{
			const double inside = qb * qb - qa * qc;
			if (inside < 0.0)
			{
				return false;
			}
			enter = std::max(enter, (-qb - std::sqrt(inside)) / qa);
			leave = std::min(leave, (-qb + std::sqrt(inside)) / qa);
		}
	}
	distance = enter;
	return enter <= leave;
}

/** Where the aiming eye sits relative to the gun, as in APeakCharacter::UpdateWeapon. */
Vec3 EyeOf(WeaponId id)
{
	return {id == WeaponId::Glock17 ? -48.0 : -30.0, 0, GetWeapon(id).SightHeightCm};
}

/** The first part seen in a direction given in degrees right of and above the sight line, or null for a clear view. */
const WeaponPart* Seen(WeaponId id, double rightDeg, double upDeg)
{
	const Vec3 direction = Normalized({1, std::tan(rightDeg * DegToRad), std::tan(upDeg * DegToRad)});
	const WeaponPart* nearest = nullptr;
	double best = 1e9;
	for (const WeaponPart& part : GetWeapon(id).Parts)
	{
		double distance = 0.0;
		if (Hits(part, EyeOf(id), direction, distance) && distance < best)
		{
			best = distance;
			nearest = &part;
		}
	}
	return nearest;
}

struct RealGun
{
	WeaponId Id;
	double LengthCm;
	double SightRadiusCm; // rear sight to front sight
	bool Aperture;        // looks through a ring, not over a notch
};

// M4A1 stock out 838 mm, AKM 880 mm, MP5A3 stock out 680 mm, Glock 17 204 mm, 870 Police with an 18.5 inch barrel 38.4 inches.
// The sight radius of the 870 is our own: its rifle sights come on barrels of several makes.
const RealGun RealGuns[] = {
	{WeaponId::M4A1, 83.8, 36.8, true}, {WeaponId::AKM, 88.0, 37.8, false}, {WeaponId::MP5A3, 68.0, 34.0, true},
	{WeaponId::Glock17, 20.4, 16.5, false}, {WeaponId::M870, 97.5, 36.0, false}};

void TestParts()
{
	for (const RealGun& gun : RealGuns)
	{
		const std::vector<WeaponPart>& parts = GetWeapon(gun.Id).Parts;
		EXPECT(parts.size() >= 25 && parts.size() <= static_cast<size_t>(MaxWeaponParts));
		for (const WeaponPart& part : parts)
		{
			EXPECT(part.Size.x > 0 && part.Size.y > 0 && part.Size.z > 0);
			EXPECT(part.Finish >= 0 && part.Finish <= 4);
		}
	}
}

void TestLengths()
{
	for (const RealGun& gun : RealGuns)
	{
		const WeaponSpec& spec = GetWeapon(gun.Id);
		double front = -1e9, back = 1e9;
		for (const WeaponPart& part : spec.Parts)
		{
			front = std::max(front, part.Center.x + Reach(part, {1, 0, 0}));
			back = std::min(back, part.Center.x - Reach(part, {1, 0, 0}));
		}
		EXPECT_NEAR(front - back, gun.LengthCm, gun.LengthCm * .02);
		EXPECT_NEAR(front, spec.MuzzleForwardCm, .3); // bullets leave from the end of the barrel
	}
}

void TestSights()
{
	for (const RealGun& gun : RealGuns)
	{
		const double height = GetWeapon(gun.Id).SightHeightCm;
		// The target itself: nothing in the way on the sight line or just above and beside it.
		for (double right = -.2; right <= .21; right += .05)
		{
			for (double up = .03; up <= .31; up += .04)
			{
				EXPECT(Seen(gun.Id, right, up) == nullptr);
			}
		}
		// Just below it the tip of the front sight, standing in the middle.
		const WeaponPart* tip = Seen(gun.Id, 0, -.03);
		EXPECT(tip != nullptr);
		if (!tip)
		{
			continue;
		}
		EXPECT_NEAR(tip->Center.z + Reach(*tip, {0, 0, 1}), height, .01);
		EXPECT_NEAR(tip->Center.y, 0, 1e-9);
		// Light on both sides of the tip, between it and the rear sight.
		EXPECT(Seen(gun.Id, .24, -.03) == nullptr && Seen(gun.Id, -.24, -.03) == nullptr);
		// Further out the rear sight: a whole ring around the target, or a notch open at the top.
		const double out = gun.Aperture ? 1.45 : .75;
		const WeaponPart* rear = Seen(gun.Id, out, -.05);
		EXPECT(rear != nullptr && Seen(gun.Id, -out, -.05) != nullptr);
		if (rear)
		{
			EXPECT_NEAR(tip->Center.x - rear->Center.x, gun.SightRadiusCm, .6);
		}
		for (int i = 0; i < 24; ++i)
		{
			const double angle = i * Pi / 12;
			const double right = 1.45 * std::sin(angle), up = 1.45 * std::cos(angle);
			EXPECT(!gun.Aperture || Seen(gun.Id, right, up) != nullptr);
			EXPECT(gun.Aperture || up < 0.9 || std::fabs(right) > .5 || Seen(gun.Id, right, up) == nullptr);
		}
	}
}
}

int main()
{
	TestParts();
	TestLengths();
	TestSights();
	return Report();
}
