// Recorded or made movement for the soldier's own joints, as the bones that everything else reads: hits, falls, HoldGun and PosePerson.
#pragma once

#include "HandSwap.h"
#include "PersonRig.h"

namespace PeakCore
{
/** The joints that movement comes for. Arms, fingers and helper joints follow from the gun. */
namespace SoldierJoints
{
enum Joint { Hips, Chest, Neck, Head, LeftThigh, RightThigh, LeftShin, RightShin, LeftFoot, RightFoot, LeftToes, RightToes, LeftUpperArm, RightUpperArm, LeftForearm, RightForearm, LeftHand, RightHand, Count };
}

/** How far each joint is turned away from SoldierBind(), in the body frame and not against its parent, and where the hips are. */
struct SoldierTurns
{
	ShapeFrame Turn[SoldierJoints::Count]; // only the axes count
	Vec3 Hips{0, 0, 92};                   // where the point between the hip joints is, at rest 92 cm over the feet
	double Along = 0.0;                    // 1 if the arms are to be as they came, for hands that are not on a gun
};

namespace SoldierMotion
{
/** A place in the upright body, carried by a joint that has gone from Rest to At and turned. */
struct Moved
{
	ShapeFrame Turn;
	Vec3 Rest, At;

	Vec3 Point(const Vec3& standing) const { return At + Turn.Turn(standing - Rest); }
	BoneFrame Frame() const { return {Point({}), Turn.X, Turn.Y, Turn.Z}; }
	BoneFrame Frame(const ShapeFrame& bone) const { return {Point(bone.Origin), Turn.Turn(bone.X), Turn.Turn(bone.Y), Turn.Turn(bone.Z)}; }
};

/** Halfway between two turns, for the waist. */
inline ShapeFrame Halfway(const ShapeFrame& a, const ShapeFrame& b) { return PersonRig::Orthonormal({}, a.X + b.X, a.Z + b.Z); }
}

/** Trunk, head and legs as the movement has them. The arms too if they came along, else HoldGun puts them on the gun. */
inline BodyBones BonesOf(const SoldierTurns& turns)
{
	using namespace SoldierMotion;
	namespace J = SoldierJoints;
	const auto& bind = SoldierBind();
	const auto rest = [&](PersonBones::SideBone bone, int side) -> const ShapeFrame& { return bind[static_cast<size_t>(PersonBones::Of(bone, side))]; };
	const auto turn = [&](int joint) -> const ShapeFrame& { return turns.Turn[joint]; };
	BodyBones out;
	out.Body = true;

	const Moved hips{turn(J::Hips), {0, 0, 92}, turns.Hips};
	const Vec3 low = bind[PersonBones::Spine1].Origin, high = bind[PersonBones::Spine3].Origin;
	const Moved waist{Halfway(turn(J::Hips), turn(J::Chest)), low, hips.Point(low)};
	const Moved chest{turn(J::Chest), high, waist.Point(high)};
	const Vec3 nape = bind[PersonBones::Neck].Origin, skull = nape + Vec3{1.5, 0, 8.0};
	const Moved neck{turn(J::Neck), nape, chest.Point(nape)};
	const Moved head{turn(J::Head), skull, neck.Point(skull)};
	out.Pelvis = hips.Frame();
	out.Chest = chest.Frame();
	out.Head = head.Frame();

	for (int side = 0; side < 2; ++side)
	{
		using namespace PersonBones;
		const ShapeFrame &thigh = rest(Thigh, side), &shin = rest(Shin, side), &foot = rest(Foot, side), &toes = bind[static_cast<size_t>(LeftToes + side)];
		const Vec3 hip = thigh.Point({0, 0, BodyShapes::ThighLength});
		const Moved upper{turn(J::LeftThigh + side), hip, hips.Point(hip)};
		const Moved lower{turn(J::LeftShin + side), thigh.Origin, upper.Point(thigh.Origin)};
		const Moved sole{turn(J::LeftFoot + side), shin.Origin, lower.Point(shin.Origin)};
		out.Leg[side][0] = upper.At;
		out.Leg[side][1] = lower.At;
		out.Leg[side][2] = sole.At;
		out.Leg[side][3] = sole.Point(toes.Origin);
		out.LegRight[side] = Normalized(upper.Turn.Turn(thigh.Y) + lower.Turn.Turn(shin.Y), {0, 1, 0});
		out.Foot[side] = sole.Frame(foot);
		const ShapeFrame& bent = turn(J::LeftToes + side);
		out.ToeBend[side] = std::asin(Clamp(Dot(bent.X, sole.Turn.Z), -1.0, 1.0)) * RadToDeg;

		if (turns.Along > 0.0)
		{
			const ShapeFrame &arm = rest(UpperArm, side), &fore = rest(Forearm, side);
			const Vec3 shoulder = arm.Point({0, 0, BodyShapes::UpperArmLength});
			const Moved above{turn(J::LeftUpperArm + side), shoulder, chest.Point(shoulder)};
			const Moved below{turn(J::LeftForearm + side), arm.Origin, above.Point(arm.Origin)};
			const Moved palm{turn(J::LeftHand + side), fore.Origin, below.Point(fore.Origin)};
			// The hand of a body piece and the wrist of the rig are not the same frame. An open hand lies like this in the piece.
			const ShapeFrame open = PersonData::Hand(HandShape::Relaxed).Wrist, own = PersonRig::BelongsLeft(HandShape::Relaxed) == (side == 0) ? open : PersonRig::Mirrored(open);
			const BoneFrame is = palm.Frame(rest(Hand, side));
			const ShapeFrame wrist{is.Origin, is.X, is.Y, is.Z};
			const auto across = [&](const Vec3& v) { return wrist.Turn({Dot(v, own.X), Dot(v, own.Y), Dot(v, own.Z)}); };
			const Vec3 x = across({1, 0, 0}), y = across({0, 1, 0}), z = across({0, 0, 1});
			out.Swinging = true;
			out.FreeElbow[side] = below.At;
			out.FreeHand[side] = {wrist.Origin - (x * own.Origin.x + y * own.Origin.y + z * own.Origin.z), x, y, z};
		}
	}
	return out;
}

/** The gun brought in to him where an arm is too short for it, and kept off his plate: the movement comes from a man of another size without a vest. */
inline ShapeFrame GunInReach(const BodyBones& bones, const GunHold& hold, bool leftHanded = false)
{
	constexpr double Arm = (BodyShapes::UpperArmLength + BodyShapes::ForearmLength) * .985;
	// Somebody left-handed is somebody right-handed in a mirror.
	ShapeFrame gun = leftHanded ? Mirrored(hold.Gun) : hold.Gun;
	const BoneFrame chest = leftHanded ? Mirrored(bones.Chest) : bones.Chest;
	if (hold.Id != WeaponId::Glock17)
	{
		// The receiver and the grip against the front of the vest, which bulges where the magazines are. Not a gun in the shoulder, which touches it.
		double need = 0.0;
		for (const Vec3& at : {Vec3{-10, 0, -3}, Vec3{0, 0, 0}, Vec3{12, 0, 0}, Vec3{6, 0, -18}})
		{
			const Vec3 off = gun.Point(at) - chest.Origin;
			const double ahead = Dot(off, chest.X), aside = std::fabs(Dot(off, chest.Y)), up = Dot(off, chest.Z);
			const double before = Lerp(26.0, 20.0, Ramp(up, 122.0, 134.0));
			need = std::max(need, (before - ahead) * (1.0 - Ramp(aside, 14.0, 20.0)) * Ramp(up, 98.0, 106.0) * (1.0 - Ramp(up, 138.0, 146.0)));
		}
		gun.Origin += chest.X * need;
	}
	for (int round = 0; round < 6; ++round)
	{
		for (int side = 0; side < 2; ++side)
		{
			const HandHold grip = side == 0 && hold.Left ? *hold.Left : HoldOf(hold.Id, side == 0);
			const Vec3 out = gun.Inside(grip.At).Point(grip.Wrist) - chest.Point({4, side == 0 ? -19.0 : 19.0, 141});
			gun.Origin += Normalized(out) * (-std::max(Length(out) - Arm, 0.0) * hold.Firm(side == 0));
		}
	}
	return leftHanded ? Mirrored(gun) : gun;
}
}
