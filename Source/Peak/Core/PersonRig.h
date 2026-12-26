// The skeleton of the real people: where each bone goes for one pose. PlaceBody in BodyModels.h stays the only driver. Its
// pieces say where shoulders, elbows, hands, hips, knees and feet are, and here they become bones that bend, so that the
// skin has no gaps and still lies on the capsules that a bullet meets.
#pragma once

#include <array>

#include "WeaponMotion.h"

namespace PeakCore
{
namespace PersonBones
{
enum Bone { Root, Hips, Torso, Neck, Head, FirstSide };
/** Added to FirstSide, and to FirstSide + PerSide for the right. The first joint of a finger is the one at the palm. */
enum SideBone
{
	UpperArm, UpperArmTwist, Elbow, Forearm, ForearmTwist, Hand,
	Thumb1, Thumb2, Thumb3, Index1, Index2, Index3, Middle1, Middle2, Middle3, Ring1, Ring2, Ring3, Pinky1, Pinky2, Pinky3,
	Thigh, Knee, Shin, Foot, PerSide
};
/** Later additions, behind all others. Nothing hangs from them, and a mesh made without them keeps to the bone they branch from. */
enum LateBone
{
	Belly = FirstSide + 2 * PerSide, // between the hips and the torso, where a waist bends
	LeftClavicle, RightClavicle,     // the top of the shoulder, which comes up to a stock
	LeftToes, RightToes,             // from the ball of the foot on, flat on the ground while the heel lifts
	Spine1, Spine2, Spine3,          // a back that rounds, for meshes that have these instead of the belly and the torso
	Count
};
constexpr int Of(SideBone bone, int side) { return FirstSide + side * PerSide + bone; }
constexpr bool OfArm(int bone) { return bone >= FirstSide && bone < Belly && (bone - FirstSide) % PerSide <= Pinky3; }
/** The bone that moves the skin of a mesh without the late bones. */
constexpr int Instead(int bone) { return bone == LeftToes ? Of(Foot, 0) : bone == RightToes ? Of(Foot, 1) : bone >= Belly ? static_cast<int>(Torso) : bone; }

/** As the bones are called in the files. */
inline const char* Name(int bone)
{
#define PEAK_SIDE_BONES(side) \
	side "UpperArm", side "UpperArmTwist", side "Elbow", side "Forearm", side "ForearmTwist", side "Hand", \
	side "Thumb1", side "Thumb2", side "Thumb3", side "Index1", side "Index2", side "Index3", side "Middle1", side "Middle2", side "Middle3", \
	side "Ring1", side "Ring2", side "Ring3", side "Pinky1", side "Pinky2", side "Pinky3", side "Thigh", side "Knee", side "Shin", side "Foot"
	static const char* const Names[] = {"Root", "Hips", "Torso", "Neck", "Head", PEAK_SIDE_BONES("Left"), PEAK_SIDE_BONES("Right"),
		"Belly", "LeftClavicle", "RightClavicle", "LeftToes", "RightToes", "Spine1", "Spine2", "Spine3"};
#undef PEAK_SIDE_BONES
	static_assert(sizeof(Names) / sizeof(Names[0]) == Count);
	return Names[bone];
}
}

/** Degrees. Bend closes the finger towards the palm, Spread moves it towards the thumb. */
struct FingerPose
{
	double Spread = 0.0, Bend1 = 0.0, Bend2 = 0.0, Bend3 = 0.0, Twist = 0.0;
};

/**
 * One HandShape for skin and bones. Wrist and the axes stand in the frame of HandHold, and everything is for the hand
 * that the shape belongs to: the left for Cradle and PistolSupport, the right for the others.
 */
struct HandPose
{
	ShapeFrame Wrist;
	FingerPose Fingers[5]; // from the thumb
};

/** What a hand does in PersonData: the HandShapes, and then what LeftGrip::Magazine means for most guns and for the 870. */
namespace PersonHands
{
enum Kind { Magazine = static_cast<int>(HandShape::Count), Shell, Count };
}
}

#include "PersonData.h"
#include "GunHands.h"
#include "GuardHands.h"
#include "SoldierHands.h"

namespace PeakCore
{
/** Where the bones are at rest in the mesh of whoever holds this. */
inline const std::array<ShapeFrame, PersonBones::Count>& RestOf(const GunHold& hold)
{
	return hold.Soldier ? SoldierBind() : hold.Man ? ManBind() : PersonData::Bind();
}

/** A bone in the body frame. Stretch scales it along its own z, for limbs whose length changes with the pose. */
struct PersonBone
{
	ShapeFrame At;
	double Stretch = 1.0;
};
using PersonPose = std::array<PersonBone, PersonBones::Count>;

namespace PersonRig
{
/** Upside down is what a bent wrist must not become, so this turns by the shorter way. */
inline ShapeFrame Turned(const ShapeFrame& frame, const Vec3& axis, double radians)
{
	// Fifty times a pose, so without the exact sine that the map needs.
	const double c = std::cos(radians), s = std::sin(radians);
	const auto turned = [&](const Vec3& v) { return v * c + Cross(axis, v) * s + axis * (Dot(axis, v) * (1.0 - c)); };
	return {frame.Origin, turned(frame.X), turned(frame.Y), turned(frame.Z)};
}

/** The turn around z that brings a's x to b's x as closely as possible. */
inline double TwistBetween(const ShapeFrame& a, const ShapeFrame& b)
{
	return std::atan2(Dot(b.X, a.Y) - Dot(b.Y, a.X), Dot(b.X, a.X) + Dot(b.Y, a.Y));
}

/** A child as the bind pose has it, carried along by its parent. */
inline ShapeFrame Carried(const ShapeFrame& parent, const ShapeFrame& parentBind, const ShapeFrame& childBind)
{
	const auto local = [&](const Vec3& v) { return Vec3{Dot(v, parentBind.X), Dot(v, parentBind.Y), Dot(v, parentBind.Z)}; };
	return parent.Inside({local(childBind.Origin - parentBind.Origin), local(childBind.X), local(childBind.Y), local(childBind.Z)});
}

inline ShapeFrame Orthonormal(const Vec3& origin, const Vec3& front, const Vec3& up)
{
	const Vec3 z = Normalized(up), y = Normalized(Cross(z, front), {0, 1, 0});
	return {origin, Cross(y, z), y, z};
}

/** The same shape for the other hand: y points the other way. */
inline ShapeFrame Mirrored(const ShapeFrame& f)
{
	const auto m = [](const Vec3& v) { return Vec3{v.x, -v.y, v.z}; };
	return {m(f.Origin), m(f.X), -m(f.Y), m(f.Z)};
}

inline bool BelongsLeft(HandShape shape) { return shape == HandShape::Cradle || shape == HandShape::PistolSupport; }

/** A bend of the finger's own joint. The hinge is x, and y points out of the back of a right hand and into the palm of a left one. */
inline ShapeFrame Bent(const ShapeFrame& bone, double bend, double spread, double twist, bool left)
{
	const double inwards = left ? 1.0 : -1.0;
	ShapeFrame out = Turned(bone, bone.Y, -spread * DegToRad);
	out = Turned(out, bone.Z, twist * inwards * DegToRad);
	return Turned(out, out.X, bend * inwards * DegToRad);
}

/** The three joints of one finger, counted from the thumb, on a hand that is where the first argument says. */
inline std::array<ShapeFrame, 3> Finger(const ShapeFrame& hand, int finger, const FingerPose& pose, int side, const std::array<ShapeFrame, PersonBones::Count>& bind = PersonData::Bind())
{
	using namespace PersonBones;
	const auto rest = [&](int which) -> const ShapeFrame& { return bind[static_cast<size_t>(FirstSide + side * PerSide + which)]; };
	const double bends[] = {pose.Bend1, pose.Bend2, pose.Bend3};
	std::array<ShapeFrame, 3> out;
	ShapeFrame parent = hand;
	int parentBone = Hand;
	for (int joint = 0; joint < 3; ++joint)
	{
		const int which = Thumb1 + 3 * finger + joint;
		const ShapeFrame straight = Carried(parent, rest(parentBone), rest(which));
		parent = Bent(straight, bends[joint], joint == 0 ? pose.Spread : 0.0, joint == 0 ? pose.Twist : 0.0, side == 0);
		out[static_cast<size_t>(joint)] = parent;
		parentBone = which;
	}
	return out;
}

/** Seen from another frame. */
inline ShapeFrame SeenFrom(const ShapeFrame& frame, const ShapeFrame& f)
{
	const auto local = [&](const Vec3& v) { return Vec3{Dot(v, frame.X), Dot(v, frame.Y), Dot(v, frame.Z)}; };
	return {local(f.Origin - frame.Origin), local(f.X), local(f.Y), local(f.Z)};
}

/** The wrist of a mesh of the left hand with the axes of a bone: y out of the palm and z away from the fingers. */
inline ShapeFrame MeshWrist(WeaponId id, LeftGrip grip)
{
	const HandPoint hand = GunHandling::MeshHand(id, grip);
	const Vec3 z = -Normalized(hand.Fingers), y = Normalized(hand.Palm - z * Dot(hand.Palm, z));
	return {hand.Wrist, Cross(y, z), y, z};
}

inline FingerPose Between(const FingerPose& a, const FingerPose& b, double t)
{
	return {Lerp(a.Spread, b.Spread, t), Lerp(a.Bend1, b.Bend1, t), Lerp(a.Bend2, b.Bend2, t), Lerp(a.Bend3, b.Bend3, t), Lerp(a.Twist, b.Twist, t)};
}
}

namespace PersonRig
{
/** Aiming, the head goes over to the stock: the chin to the left and the right eye behind the sight. Little enough to stay in its capsule. */
inline ShapeFrame OnTheStock(const ShapeFrame& head, const GunHold& hold)
{
	if (hold.Man && hold.Id != WeaponId::Glock17)
	{
		return head; // HoldGun has brought it there
	}
	constexpr double RollDeg = 10.0, ShiftCm = 1.5, Reach = 9.0;
	const double far = Reach + 5.0 * hold.Shouldered; // Gait.h has moved the head to the left of the stock already
	const Vec3 eye{8, 0, 165};
	const Vec3 gun = hold.Gun.Origin - head.Point(eye);
	const double down = hold.Id == WeaponId::Glock17 ? 0.0 : 4.0 * hold.Shouldered; // as in ShoulderedHold
	const double beside = Dot(gun, head.Y), below = Dot(gun, head.Z) + GetWeapon(hold.Id).SightHeightCm + down;
	const double upright = hold.Id == WeaponId::Glock17 ? hold.Shouldered : 0.0; // a pistol comes up to the eye instead
	const double t = Clamp(1.0 - std::hypot(beside, below) / far, 0.0, 1.0) * hold.Firm(true) * (1.0 - upright);
	const double amount = t * t * (3.0 - 2.0 * t);
	const Vec3 pivot = head.Point({0, 0, eye.z});
	ShapeFrame out = Turned(head, head.X, -RollDeg * DegToRad * amount);
	out.Origin = pivot - out.Z * eye.z - head.Y * (ShiftCm * amount) + (head.X * .8 - head.Z) * (down * amount);
	return out;
}
}

/** What the left hand does while a gun is handled. Its mesh is exchanged at once, but fingers take a moment. */
struct LeftHandWork
{
	LeftGrip Now = LeftGrip::Hold; // the one GunHold::Left was made for
	double Share[3] = {1, 0, 0};   // how much of each LeftGrip the fingers show, together 1

	void Step(LeftGrip grip, double dt)
	{
		constexpr double Seconds = .045;
		Now = grip;
		const double keep = std::exp(-dt / Seconds);
		for (int i = 0; i < 3; ++i)
		{
			Share[i] = Share[i] * keep + (i == static_cast<int>(grip) ? 1.0 - keep : 0.0);
		}
	}
};

namespace PersonRig
{
/** A hand on the gun, before the player's own eyes or as others hold it. */
inline HandPose OnTheGun(const GunHold& hold, bool left)
{
	HandPose out = GunHand(hold.Id, left);
	const auto towards = [&out](const HandPose& other, double t)
	{
		if (t <= 0.0)
		{
			return;
		}
		out.Wrist = BodyShapes::Mix(out.Wrist, other.Wrist, t);
		for (int f = 0; f < 5; ++f)
		{
			out.Fingers[f] = Between(out.Fingers[f], other.Fingers[f], t);
		}
	};
	const double seen = Clamp(hold.Shouldered, 0.0, 1.0), raised = Clamp(hold.Shouldered * (1.0 - hold.Carried), 0.0, 1.0);
	if (hold.Man)
	{
		const auto hand = [&](GuardGrip grip) -> const HandPose& { return hold.Soldier ? SoldierHand(hold.Id, left, grip) : GuardHand(hold.Id, left, grip); };
		towards(hand(GuardGrip::Ready), seen);
		towards(hand(GuardGrip::Aimed), raised);
		towards(hand(GuardGrip::Calm), Clamp(hold.Shouldered * hold.Carried * hold.Rests, 0.0, 1.0));
	}
	else
	{
		towards(ShoulderedHand(hold.Id, left), raised);
	}
	return out;
}

/** The left hand on the gun, on a magazine, open, or on the way between them, in the frame of its hold. */
inline HandPose Working(const GunHold& hold, const LeftHandWork& work)
{
	const WeaponId id = hold.Id;
	const HandPose onGun = OnTheGun(hold, true);
	HandPose out;
	double sum = 0.0;
	for (int i = 0; i < 3; ++i)
	{
		const LeftGrip grip = static_cast<LeftGrip>(i);
		if (work.Share[i] < 1e-4)
		{
			continue;
		}
		const bool magazine = grip == LeftGrip::Magazine, shell = id == WeaponId::M870;
		const HandPose& pose = magazine ? PersonData::Hand(shell ? PersonHands::Shell : PersonHands::Magazine)
			: grip == LeftGrip::Hold ? onGun : hold.Arms ? ReachingHand() : PersonData::Hand(HandShape::Relaxed);
		// The pose around a magazine was found on that of the M4, and goes along with the wrist for the others.
		const ShapeFrame wrist = SeenFrom(MeshWrist(magazine && !shell ? WeaponId::M4A1 : id, grip), pose.Wrist);
		sum += work.Share[i];
		const double t = work.Share[i] / sum;
		out.Wrist = BodyShapes::Mix(out.Wrist, wrist, t);
		for (int f = 0; f < 5; ++f)
		{
			out.Fingers[f] = Between(out.Fingers[f], pose.Fingers[f], t);
		}
	}
	out.Wrist = MeshWrist(id, work.Now).Inside(out.Wrist);
	return out;
}
}

namespace PersonRig
{
/** Fingers that close and open a little on what they hold, and the one that pulls the trigger. */
inline void LiveFingers(HandPose& hand, const ArmWork& arms, int side)
{
	for (int f = 0; f < 5; ++f)
	{
		const double more = arms.Bend[side][f], pull = side == 1 && f == 1 ? arms.Trigger : 0.0;
		FingerPose& finger = hand.Fingers[f];
		finger.Bend1 += .5 * more + 2.0 * pull;
		finger.Bend2 += more + 13.0 * pull;
		finger.Bend3 += .7 * more + 9.0 * pull;
	}
}
}

/** All bones for one person and frame. The hold is the one that PlaceBody was given. */
inline PersonPose PosePerson(const BodyPlacements& places, const GunHold& hold, const LeftHandWork& work = {})
{
	using namespace PersonBones;
	using namespace PersonRig;
	PersonPose out;
	const ShapeFrame& torso = places.Of(BodyPiece::Torso).At;
	const auto& bind = RestOf(hold);
	out[Torso].At = torso;
	out[Head].At = OnTheStock(places.Of(BodyPiece::Head).At, hold);
	{
		const ShapeFrame a = Carried(torso, bind[Torso], bind[Neck]), b = Carried(out[Head].At, bind[Head], bind[Neck]);
		out[Neck].At = Orthonormal(a.Origin, a.X + b.X, a.Z + b.Z);
	}
	const auto high = [&](BodyPiece piece, int side, double length)
	{
		const BodyPlacement& place = places.Pieces[static_cast<int>(piece) + side];
		return place.At.Point({0, 0, length * place.Length});
	};

	// The hips stay between the torso and the legs, so that neither a lean nor a deep crouch folds the skin at the waist.
	const Vec3 hipLeft = high(BodyPiece::LeftThigh, 0, BodyShapes::ThighLength), hipRight = high(BodyPiece::LeftThigh, 1, BodyShapes::ThighLength);
	const Vec3 legs = Normalized(places.Of(BodyPiece::LeftThigh).At.Z + places.Of(BodyPiece::RightThigh).At.Z);
	const ShapeFrame& pelvis = places.Of(BodyPiece::Pelvis).At;
	const Vec3 right = Normalized(Normalized(hipRight - hipLeft) + torso.Y);
	const Vec3 front = Normalized(Cross(right, torso.Z));
	const double bent = std::atan2(Dot(-legs, front), Dot(legs, Cross(front, right)));
	const Vec3 up = Cross(front, right);
	constexpr double Follow = .22;
	if (Length(pelvis.Origin - torso.Origin) + Length(pelvis.X - torso.X) + Length(pelvis.Z - torso.Z) > 1e-6)
	{
		out[Hips].At = Carried(pelvis, bind[Torso], bind[Hips]); // Gait.h moves it on its own
	}
	else out[Hips].At = {(hipLeft + hipRight) * .5, RotateAround(front, right, -bent * Follow), right, RotateAround(up, right, -bent * Follow)};

	for (int side = 0; side < 2; ++side)
	{
		const bool left = side == 0;
		const auto piece = [&](BodyPiece leftPiece) -> const BodyPlacement& { return places.Pieces[static_cast<int>(leftPiece) + side]; };
		const auto bone = [&](SideBone which) -> PersonBone& { return out[static_cast<size_t>(Of(which, side))]; };
		const auto rest = [&](SideBone which) -> const ShapeFrame& { return bind[static_cast<size_t>(Of(which, side))]; };

		// The hand first: the forearm has to reach it.
		const HandShape shape = HandShapeOf({hold.Gun, hold.Id, 1.0}, left);
		const double grip = hold.Firm(left);
		const HandPose& open = PersonData::Hand(HandShape::Relaxed);
		HandPose closed = left ? Working(hold, work) : OnTheGun(hold, false);
		if (hold.Arms)
		{
			LiveFingers(closed, *hold.Arms, side);
		}
		const auto own = [&](const ShapeFrame& f, HandShape of) { return BelongsLeft(of) == left ? f : Mirrored(f); };
		const ShapeFrame wristOpen = own(open.Wrist, HandShape::Relaxed), wristClosed = own(closed.Wrist, shape);
		const ShapeFrame inPiece = BodyShapes::Mix(wristOpen, wristClosed, grip);
		const ShapeFrame hand = piece(BodyPiece::LeftHand).At.Inside(inPiece);
		bone(Hand).At = hand;
		for (int f = 0; f < 5; ++f)
		{
			const auto joints = Finger(hand, f, Between(open.Fingers[f], closed.Fingers[f], grip), side, bind);
			for (int joint = 0; joint < 3; ++joint)
			{
				bone(static_cast<SideBone>(Thumb1 + 3 * f + joint)).At = joints[static_cast<size_t>(joint)];
			}
		}

		// Both halves of the arm have x on the side the elbow closes to. Straight arms have no such side, so the piece helps.
		const Vec3 shoulder = high(BodyPiece::LeftUpperArm, side, BodyShapes::UpperArmLength);
		const Vec3 elbow = piece(BodyPiece::LeftUpperArm).At.Origin, wrist = hand.Origin;
		const Vec3 upperAxis = Normalized(shoulder - elbow), lowerAxis = Normalized(elbow - wrist);
		const Vec3 upperFront = Normalized(piece(BodyPiece::LeftUpperArm).At.X * .12 - (lowerAxis - upperAxis * Dot(lowerAxis, upperAxis)));
		// Both halves share the elbow's hinge. Projecting the front of the upper arm instead would turn the forearm half around once the elbow closes past a right angle.
		const Vec3 lowerFront = Normalized(Cross(Cross(upperAxis, upperFront), lowerAxis), piece(BodyPiece::LeftForearm).At.X);
		const ShapeFrame upper = Orthonormal(elbow, upperFront, upperAxis), lower = Orthonormal(wrist, lowerFront, lowerAxis);
		bone(UpperArmTwist) = {upper, Length(shoulder - elbow) / BodyShapes::UpperArmLength};
		bone(Elbow).At = Orthonormal(elbow, upper.X + lower.X, upper.Z + lower.Z); // keeps a bent arm as thick as a straight one
		// At the shoulder the skin follows the arm's direction but only part of its turn.
		{
			const ShapeFrame hanging = Carried(torso, bind[Torso], rest(UpperArm));
			const Vec3 axis = Cross(hanging.Z, upperAxis);
			const double sine = Length(axis), angle = std::atan2(sine, Dot(hanging.Z, upperAxis));
			ShapeFrame swung = sine > 1e-6 ? Turned(hanging, axis * (1.0 / sine), angle) : hanging;
			swung.Origin = elbow;
			bone(UpperArm) = {Turned(swung, upperAxis, .35 * TwistBetween(swung, upper)), bone(UpperArmTwist).Stretch};
		}
		const double lowerStretch = Length(elbow - wrist) / BodyShapes::ForearmLength;
		{
			// The bones of the forearm turn with the hand, all of it at the wrist and little at the elbow.
			const ShapeFrame carried = Carried(lower, rest(Forearm), rest(Hand));
			const Vec3 axis = Cross(carried.Z, hand.Z);
			const double sine = Length(axis);
			const ShapeFrame bentOnly = sine > 1e-6 ? Turned(carried, axis * (1.0 / sine), std::atan2(sine, Dot(carried.Z, hand.Z))) : carried;
			// Skin between two bones that differ by a wide turn is drawn in like a wrung cloth, so the turn is spread along the arm.
			const double turn = TwistBetween(bentOnly, hand);
			bone(Forearm) = {Turned(lower, lower.Z, .3 * turn), lowerStretch};
			bone(ForearmTwist) = {Turned(lower, lower.Z, .8 * turn), lowerStretch};
		}

		const BodyPlacement &thigh = piece(BodyPiece::LeftThigh), &shin = piece(BodyPiece::LeftShin);
		bone(Thigh) = {thigh.At, thigh.Length};
		bone(Shin) = {shin.At, shin.Length};
		bone(Knee).At = Orthonormal(thigh.At.Origin, thigh.At.X + shin.At.X, thigh.At.Z + shin.At.Z);
		bone(Foot).At = piece(BodyPiece::LeftFoot).At;

		const ShapeFrame toes = Carried(bone(Foot).At, rest(Foot), bind[static_cast<size_t>(LeftToes + side)]);
		out[static_cast<size_t>(LeftToes + side)].At = Turned(toes, toes.Y, -places.ToeBend[side] * DegToRad);
		// The shoulder blade turns after the shoulder, wherever HoldGun has moved it.
		const ShapeFrame& bladeRest = bind[static_cast<size_t>(LeftClavicle + side)];
		const ShapeFrame blade = Carried(torso, bind[Torso], bladeRest);
		const Vec3 before = Normalized(blade.Turn(rest(UpperArm).Point({0, 0, BodyShapes::UpperArmLength}) - bladeRest.Origin)), after = Normalized(shoulder - blade.Origin);
		const Vec3 across = Cross(before, after);
		const double sine = Length(across);
		constexpr double MostDeg = 35.0;
		out[static_cast<size_t>(LeftClavicle + side)].At = sine > 1e-6
			? Turned(blade, across * (1.0 / sine), std::min(std::atan2(sine, Dot(before, after)), MostDeg * DegToRad)) : blade;
	}
	{
		// The waist joins a point of the hips to a point of the torso, whatever has moved between them.
		constexpr double Below = 97.0, Above = 113.0;
		const Vec3 low = Carried(out[Hips].At, bind[Hips], {{0, 0, Below}}).Origin, top = torso.Point({0, 0, Above});
		out[Belly].At = Orthonormal((low + top) * .5, out[Hips].At.X + torso.X, top - low);
	}
	{
		// The lowest joint of the spine sits on the hips and the highest is part of the torso. Between them runs one smooth curve,
		// so shoulders that hang back over a tilted pelvis make the small of the back hollow, and a bow makes all of it round.
		const ShapeFrame& hips = out[Hips].At;
		const Vec3 low = Carried(hips, bind[Hips], bind[Spine1]).Origin;
		out[Spine3].At = Carried(torso, bind[Torso], bind[Spine3]);
		const Vec3 top = out[Spine3].At.Origin, straight = bind[Spine3].Origin - bind[Spine1].Origin;
		const double far = Length(top - low);
		// Upright, the way from the lowest joint to the highest is not quite the z of either.
		const auto rest = [&](const ShapeFrame& f) { return Normalized(f.Turn(straight)); };
		const auto between = [&](const Vec3& origin, double t)
		{
			const Vec3 along = (top - low) * (4.0 / (3.0 * far)) - rest(t < .5 ? torso : hips) * (1.0 / 3.0); // the curve at a third and at two thirds
			// That curve alone would leave most of a far lean to the lowest joint, so half of it is shared out evenly.
			const Vec3 even = Normalized(rest(hips) * (1.0 - t) + rest(torso) * t);
			const ShapeFrame joint = Orthonormal(origin, hips.X * (1.0 - t) + torso.X * t, Normalized(along) + even);
			return Turned(joint, joint.Y, -std::atan2(straight.x, straight.z));
		};
		out[Spine1].At = between(low, 1.0 / 3.0);
		out[Spine2].At = between((low + top) * .5 + (rest(hips) - rest(torso)) * (far * .125), 2.0 / 3.0);
	}
	return out;
}
}
