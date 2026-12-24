// What the crew wears: plate carrier, helmet, goggles, mask. Dark, worn and without a single mark on it.
// Every part is measured on a man standing upright in the body frame of Anatomy.h: origin between the feet, x forward,
// y right, z up, centimetres. GearMounts then carries it along with the zone it is strapped to.
#pragma once

#include <vector>

#include "Anatomy.h"

namespace PeakCore
{
/** Sizes are full extents. A cylinder stands on z, as the engine's does, so the renderer needs no special case. */
enum class GearShape : uint8_t { Box, Cylinder, Sphere };

enum class GearFinish : uint8_t { Cloth, Knit, Carrier, Pouch, Shell, Rubber, Lens, Count };

/** What a bullet meets. Parts without armour are only seen. */
enum class GearArmor : uint8_t { None, Plate, Helmet };

/** Which piece of a leg carries the part. Other zones move as one piece and ignore it. */
enum class LegPiece : uint8_t { Thigh, Knee, Shin, Foot };

struct GearLook
{
	double Red, Green, Blue; // linear
	double Roughness;
};

struct GearPart
{
	Zone Where;
	GearShape Shape;
	GearFinish Finish;
	Vec3 Center;
	Vec3 Size;
	double PitchDeg = 0.0; // the engine's order: roll first, then pitch, then yaw
	double YawDeg = 0.0;
	double RollDeg = 0.0;
	GearArmor Armor = GearArmor::None; // a plate faces away from the body along its own x
	LegPiece Leg = LegPiece::Thigh;
};

/** A part in the body frame for one pose: put a unit shape at Center, turn it to the axes, scale it by Size. */
struct GearPlacement
{
	Vec3 Center;
	Vec3 X, Y, Z;
	Vec3 Size;
};

/** The character makes this many components. Twelve people may be on screen on an integrated GPU. */
inline constexpr int MaxGearParts = 26;

/**
 * Nothing is truly black, because black gear in a dark corridor is a hole without a shape. Neighbours differ by a
 * third or more, just enough to tell plate, cloth and pouch apart. All of it stays darker than the walls, so against
 * any lit surface the man is a dark figure. Only the lens is smooth: it is what glints first.
 */
inline const GearLook& LookOf(GearFinish finish)
{
	static constexpr GearLook Looks[] = {
		{.061, .064, .070, .95}, // cloth, a cold grey: charcoal is right by day, and nobody sees it at night
		{.040, .042, .045, 1.0}, // balaclava
		{.084, .088, .080, .85}, // carrier nylon
		{.120, .119, .104, .90}, // pouches, faded by handling
		{.092, .098, .100, .55}, // painted helmet
		{.034, .034, .036, .50}, // rubber and moulded plastic: mask, muffs, knees, gloves, boots
		{.010, .012, .015, .08}};
	return Looks[static_cast<int>(finish)];
}

/**
 * The finish of the body itself under the gear, so that no skin shows. The capsule is an index into BodyZones, the
 * piece is 0 for its middle, 1 for the cap at A and 2 for the cap at B, as APeakCharacter builds them.
 */
inline GearFinish BodyFinish(int capsule, int piece)
{
	constexpr int Neck = 1, FirstLimb = 6, PerSide = 5, Forearm = 1, Foot = 4;
	if (capsule <= Neck)
	{
		return GearFinish::Knit;
	}
	const int limb = capsule < FirstLimb ? -1 : (capsule - FirstLimb) % PerSide;
	return limb == Foot || (limb == Forearm && piece == 2) ? GearFinish::Rubber : GearFinish::Cloth;
}

/** The big pieces first, so a renderer that runs short drops the small ones. */
inline const std::vector<GearPart>& GearParts()
{
	using enum GearShape;
	using enum GearFinish;
	static const std::vector<GearPart> Parts = {
		// Plate carrier. The front plate is 25 x 30 cm with a deep shooter's cut: the narrow
		// top leaves room for the stock and for the right forearm.
		{Zone::Thorax, Box, Carrier, {12.9, 0, 120.2}, {3.4, 25, 14.4}, 0, 0, 0, GearArmor::Plate},
		{Zone::Thorax, Box, Carrier, {11.4, 0, 135}, {3.4, 18, 16}, 11, 0, 0, GearArmor::Plate},
		{Zone::Thorax, Box, Carrier, {-13.2, 0, 128}, {3.4, 25, 30}, 0, 180, 0, GearArmor::Plate},
		// The side straps are one band around the waist. An oval follows the body where two flat boards would not.
		{Zone::Abdomen, Cylinder, Carrier, {0, 0, 113.8}, {25.8, 37.2, 14.4}},
		// Shoulder straps: discs around the shoulder line, of which only the rim comes out of the body.
		{Zone::Thorax, Cylinder, Carrier, {-1, -8.2, 139}, {23, 23, 5}, 0, 0, 90},
		{Zone::Thorax, Cylinder, Carrier, {-1, 8.2, 139}, {23, 23, 5}, 0, 0, 90},
		// Helmet, tilted back: high over the brow, low at the nape.
		{Zone::Head, Sphere, Shell, {-.2, 0, 171.4}, {25.6, 23.2, 20.2}, 6, 0, 0, GearArmor::Helmet},
		// A magazine is 18 cm tall, a pouch covers most of it.
		{Zone::Abdomen, Box, Pouch, {16.4, -8.1, 115.6}, {3.8, 7.5, 16}},
		{Zone::Abdomen, Box, Pouch, {16.4, 0, 115.6}, {3.8, 7.5, 16}},
		{Zone::Abdomen, Box, Pouch, {16.4, 8.1, 115.6}, {3.8, 7.5, 16}},
		{Zone::Pelvis, Cylinder, Rubber, {0, 0, 102}, {26, 39.4, 4.6}},
		// The mask closes the lower face, so there is no mouth and no expression to read.
		{Zone::Head, Cylinder, Rubber, {4.6, 0, 157.6}, {13, 16.4, 9.4}, -8},
		// Goggles curve around the face: a frame, and the lens standing a little proud of it.
		{Zone::Head, Cylinder, Rubber, {4, 0, 165.4}, {15.8, 18.6, 7.4}},
		{Zone::Head, Cylinder, Lens, {4.6, 0, 165.3}, {16, 16.6, 5.2}},
		// Ear protection in the gap a high cut helmet leaves.
		{Zone::Head, Cylinder, Rubber, {-.6, -10.6, 163.4}, {7, 9, 4.4}, 0, 0, 90},
		{Zone::Head, Cylinder, Rubber, {-.6, 10.6, 163.4}, {7, 9, 4.4}, 0, 0, 90},
		{Zone::LeftLeg, Sphere, Rubber, {6.4, -10, 50}, {10.4, 13.4, 17}, 0, 0, 0, GearArmor::None, LegPiece::Knee},
		{Zone::RightLeg, Sphere, Rubber, {6.4, 10, 50}, {10.4, 13.4, 17}, 0, 0, 0, GearArmor::None, LegPiece::Knee},
		// The holster rides on the thigh, clear of the carrier, and swings with the leg.
		{Zone::RightLeg, Box, Rubber, {.8, 19.4, 80.5}, {6.4, 4.4, 18}},
		{Zone::RightLeg, Box, Shell, {-3, 19.4, 90}, {10, 3, 5}, -20},
		// The radio sits behind the left arm, its antenna clear of helmet and shoulder.
		{Zone::Thorax, Box, Pouch, {-12.4, -15.6, 121}, {4.6, 6.6, 15}},
		{Zone::Thorax, Cylinder, Rubber, {-13.6, -16.6, 143}, {.9, .9, 32}, 4, 0, 3},
		{Zone::Pelvis, Box, Pouch, {-14.6, 3, 101}, {5.4, 16, 10}}, // first aid
		{Zone::Head, Box, Rubber, {-.6, -11.1, 170.4}, {13, 1.6, 2}, 4},
		{Zone::Head, Box, Rubber, {-.6, 11.1, 170.4}, {13, 1.6, 2}, 4},
		{Zone::Head, Box, Rubber, {11, 0, 175.2}, {2, 4.4, 4}, 28}}; // night vision mount
	return Parts;
}

/** The frames that carry the gear in one pose. Make one per person and frame, then place every part with it. */
class GearMounts
{
public:
	explicit GearMounts(const BodyPose& pose)
	{
		const Vec3 torso = pose.TorsoPoint({});
		Frames[Torso] = {torso, pose.TorsoPoint({1, 0, 0}) - torso, pose.TorsoPoint({0, 1, 0}) - torso, pose.TorsoPoint({0, 0, 1}) - torso};
		// Both arms turn around the same line through the shoulders, so they share a frame.
		const Vec3 arms = pose.ArmPoint({});
		Frames[Arms] = {arms, pose.ArmPoint({1, 0, 0}) - arms, pose.ArmPoint({0, 1, 0}) - arms, pose.ArmPoint({0, 0, 1}) - arms};
		for (int side = 0; side < 2; ++side)
		{
			Vec3 joints[4];
			for (int i = 0; i < 4; ++i)
			{
				joints[i] = pose.LegPoint(i, side == 0 ? -1.0 : 1.0);
			}
			const Vec3 thigh = Normalized(joints[0] - joints[1]), shin = Normalized(joints[1] - joints[2]);
			Frame* leg = &Frames[Legs + side * PerLeg];
			leg[static_cast<int>(LegPiece::Thigh)] = Upright(joints[0], thigh);
			// The kneecap faces halfway between the two bones, or a pad would slide off a bent knee.
			leg[static_cast<int>(LegPiece::Knee)] = Upright(joints[1], Normalized(thigh + shin));
			leg[static_cast<int>(LegPiece::Shin)] = Upright(joints[1], shin);
			leg[static_cast<int>(LegPiece::Foot)] = Upright(joints[2], Normalized(joints[2] - joints[3]));
		}
	}

	GearPlacement Place(const GearPart& part) const
	{
		static const GearMounts Rest{BodyPose()};
		const Frame& from = Rest.Frames[MountOf(part)];
		const Frame& to = Frames[MountOf(part)];
		const auto turn = [&](const Vec3& v) { return to.X * Dot(v, from.X) + to.Y * Dot(v, from.Y) + to.Z * Dot(v, from.Z); };
		const double sp = std::sin(part.PitchDeg * DegToRad), cp = std::cos(part.PitchDeg * DegToRad);
		const double sy = std::sin(part.YawDeg * DegToRad), cy = std::cos(part.YawDeg * DegToRad);
		const double sr = std::sin(part.RollDeg * DegToRad), cr = std::cos(part.RollDeg * DegToRad);
		return {to.Origin + turn(part.Center - from.Origin),
			turn({cp * cy, cp * sy, sp}),
			turn({sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp}),
			turn({-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp}), part.Size};
	}

private:
	struct Frame
	{
		Vec3 Origin, X, Y, Z;
	};
	static constexpr int Torso = 0, Arms = 1, Legs = 2, PerLeg = 4;

	/** A leg only bends forwards and backwards, so the body's right fixes the twist around the bone. */
	static Frame Upright(const Vec3& origin, const Vec3& up)
	{
		const Vec3 right = Normalized(Vec3{0, 1, 0} - up * up.y);
		return {origin, Cross(right, up), right, up};
	}

	static int MountOf(const GearPart& part)
	{
		switch (part.Where)
		{
		case Zone::LeftArm: case Zone::RightArm: return Arms;
		case Zone::LeftLeg: return Legs + static_cast<int>(part.Leg);
		case Zone::RightLeg: return Legs + PerLeg + static_cast<int>(part.Leg);
		default: return Torso;
		}
	}

	Frame Frames[Legs + 2 * PerLeg];
};

/** One part for one pose. For a whole person make a GearMounts once instead. */
inline GearPlacement PlaceGear(const GearPart& part, const BodyPose& pose) { return GearMounts(pose).Place(part); }

// ---------------------------------------------------------------- armour
// What the plates and the helmet would really do. An option: nothing in the game calls it yet.

struct ArmorStrike
{
	GearArmor Struck = GearArmor::None;
	bool Stopped = false;
	double Distance = 0.0;   // cm along the ray
	Vec3 Point;
	double AngleDeg = 0.0;   // 0 is square on
	double SpeedAfter = 0.0; // m/s, 0 when stopped
	double Shock = 0.0;      // 0..1, the blow through the armour. Buckshot adds up pellet by pellet
};

namespace ArmorRules
{
/**
 * Energy per area of the bullet's nose decides, not energy alone: that is why a helmet that stops a 9 mm lets a
 * lighter rifle bullet through. In J/mm2 a 9 mm has 8 to 12, an AKM 41, an M4 62, and the .30-06 AP that level IV
 * is tested with 86.
 */
inline constexpr double PlateLimit = 90.0;
inline constexpr double HelmetLimit = 12.5;
/**
 * A rated shell also catches a 9 mm square on, but dents inwards by up to 2.5 cm, which can kill as well. Here a square
 * hit goes through, so a clean shot to the head stays a kill, and only a shot that strikes at an angle is turned away.
 */
inline constexpr double HelmetSquareDeg = 25.0;
inline constexpr double HelmetAbsorbsJ = 300.0;
inline constexpr double PlateShockJ = 2200.0;
inline constexpr double HelmetShockJ = 900.0; // the neck gives way sooner than the chest
}

inline double EnergyJ(const Cartridge& round, double speed) { return .5 * round.MassKg * speed * speed; }
inline double EnergyPerMm2(const Cartridge& round, double speed)
{
	const double diameterMm = round.DiameterM * 1000.0;
	return EnergyJ(round, speed) / (Pi * .25 * diameterMm * diameterMm);
}

/** The first armour a ray with unit direction enters from outside, and what it does to the bullet. Ignores flesh in front. */
inline ArmorStrike StrikeArmor(const BodyPose& pose, const Vec3& origin, const Vec3& dir, double maxDistance, const Cartridge& round, double speed)
{
	ArmorStrike strike;
	double nearest = maxDistance;
	const GearMounts mounts(pose);
	const Vec3 chin = pose.TorsoPoint({1, 0, 162}), crown = pose.TorsoPoint({0, 0, 169}); // the head capsule of BodyZones
	for (const GearPart& part : GearParts())
	{
		if (part.Armor == GearArmor::None)
		{
			continue;
		}
		const GearPlacement place = mounts.Place(part);
		const Vec3 offset = origin - place.Center, half = place.Size * .5;
		const Vec3 from{Dot(offset, place.X), Dot(offset, place.Y), Dot(offset, place.Z)};
		const Vec3 step{Dot(dir, place.X), Dot(dir, place.Y), Dot(dir, place.Z)};
		double distance = -1.0;
		Vec3 normal = place.X;
		if (part.Armor == GearArmor::Plate)
		{
			// Only through the outer face. Past the edge, or from the side, there is no plate in the way.
			if (step.x > -1e-6)
			{
				continue;
			}
			distance = (half.x - from.x) / step.x;
			if (std::fabs(from.y + step.y * distance) > half.y || std::fabs(from.z + step.z * distance) > half.z)
			{
				continue;
			}
		}
		else
		{
			const Vec3 a{from.x / half.x, from.y / half.y, from.z / half.z}, d{step.x / half.x, step.y / half.y, step.z / half.z};
			const double qa = Dot(d, d), qb = Dot(a, d), disc = qb * qb - qa * (Dot(a, a) - 1.0);
			if (disc <= 0.0)
			{
				continue;
			}
			distance = (-qb - std::sqrt(disc)) / qa;
			const Vec3 s = a + d * distance;
			normal = Normalized(place.X * (s.x / half.x) + place.Y * (s.y / half.y) + place.Z * (s.z / half.z));
			// The shape goes on inside the head, the shell does not: whatever enters there came in through the open face.
			const Vec3 point = origin + dir * distance, axis = crown - chin;
			const Vec3 onAxis = chin + axis * Clamp(Dot(point - chin, axis) / Dot(axis, axis), 0.0, 1.0);
			if (Length(point - onAxis) < 9.5)
			{
				continue;
			}
		}
		if (distance > 0.0 && distance < nearest)
		{
			nearest = distance;
			strike.Struck = part.Armor;
			strike.Distance = distance;
			strike.Point = origin + dir * distance;
			strike.AngleDeg = std::acos(Clamp(-Dot(dir, normal), 0.0, 1.0)) * RadToDeg;
		}
	}
	if (strike.Struck == GearArmor::None)
	{
		return strike;
	}
	const bool plate = strike.Struck == GearArmor::Plate;
	const double energy = EnergyJ(round, speed);
	strike.Stopped = EnergyPerMm2(round, speed) <= (plate ? ArmorRules::PlateLimit : ArmorRules::HelmetLimit)
		&& (plate || strike.AngleDeg >= ArmorRules::HelmetSquareDeg);
	// A bullet too strong for a plate would still leave most of its energy there. None of the game's guns gets that far.
	const double kept = strike.Stopped ? 0.0 : std::max(energy - (plate ? .7 * energy : ArmorRules::HelmetAbsorbsJ), 0.0);
	strike.SpeedAfter = std::sqrt(2.0 * kept / round.MassKg);
	strike.Shock = 1.0 - std::exp(-(energy - kept) / (plate ? ArmorRules::PlateShockJ : ArmorRules::HelmetShockJ));
	return strike;
}

struct ArmoredTrack
{
	ArmorStrike Armor;
	TissueTrack Body; // not hit when the armour stopped the bullet and no arm was in the way
};

/** TraceBody for a man in this gear. */
inline ArmoredTrack TraceArmored(const BodyPose& pose, const Vec3& origin, const Vec3& dir, double maxDistance, const Cartridge& round, double speed)
{
	ArmoredTrack track;
	track.Armor = StrikeArmor(pose, origin, dir, maxDistance, round, speed);
	if (track.Armor.Struck == GearArmor::None)
	{
		track.Body = TraceBody(pose, origin, dir, maxDistance, round, speed);
		return track;
	}
	// The arms hold a gun in front of the plate. TraceBody cannot stop halfway, so the flesh before the armour is
	// followed backwards from it. That swaps which end of an arm wound is the wider one, and nothing else.
	const double toArmor = track.Armor.Distance;
	TissueTrack before = TraceBody(pose, track.Armor.Point, -dir, toArmor, round, speed);
	if (before.Hit)
	{
		std::swap(before.EntryPoint, before.ExitPoint);
		const double entry = toArmor - before.ExitDistance;
		before.ExitDistance = toArmor - before.EntryDistance;
		before.EntryDistance = entry;
		if (before.ExitSpeed <= 0.0)
		{
			track.Armor = ArmorStrike();
			track.Body = before;
			return track;
		}
		track.Armor = StrikeArmor(pose, origin, dir, maxDistance, round, before.ExitSpeed);
	}
	track.Body = track.Armor.SpeedAfter > 0.0 ? TraceBody(pose, origin, dir, maxDistance, round, track.Armor.SpeedAfter) : before;
	return track;
}
}
