// Which hand and shoulder have the gun, and how it goes from one to the other.
//
// Everything about holding, aiming and reloading is made for somebody right-handed. The other side is the same thing in a
// mirror: the body and the gun's place are turned over, asked, and turned back. Only the gun itself stays as it is built.
// Halfway, both answers are mixed for each hand on its own, so one hand always has the gun and nothing jumps, whenever the
// player changes their mind.
#pragma once

#include "PersonRig.h"
#include "Tuning.h"

namespace PeakCore
{
namespace HandTuning
{
inline TunedChoice BlindHand{"Corners", "Hand round a corner", 0, {"The far one: left at a right corner", "The near one: right at a right corner", "The one that has the gun"},
	"Which hand fires while the head stays hidden. The gun goes there by itself."};
inline TunedSwitch PeekHand{"Corners", "Shoulder follows the peek", true, "Looking out to the left puts the gun at the left shoulder, to the right at the right one. Behind an edge it is there before you lean."};
inline Tuned SwapTime{"Corners", "Changing hands", 1.0, .3, 3.0, .05, "x", "How long it takes. 1 is .36 s for the pistol and about .55 s for a rifle."};
constexpr double BlindSeconds = .12;    // the lean has to rest behind an edge this long: who only rolls past keeps their hands
constexpr double RestingDegPerSec = 60.0;
constexpr double HomeSeconds = .6;      // and away from the edge the gun waits this long before it goes back
constexpr double GuardHomeSeconds = 1.5; // the same for a guard, who often comes back for another look
constexpr double PeekLeanDeg = 4.0;     // towards an edge: that is a look out
constexpr double PeekWithinCm = 45.0;   // and who stands this close behind an edge will look out there
constexpr double PeekRestSeconds = .1;  // but not who only passes
constexpr double PeekAhead = .15;       // a lean is seen coming by so many seconds
constexpr double PeekHurry = 1.25;      // the hands know what is coming
constexpr double PeekRush = 1.7;        // and with the aim held or the trigger pulled there is no time to lose
constexpr double PeekHomeSeconds = 1.5; // away from all edges the gun goes back to the own hand
constexpr double Firm = .24, FirmAgain = .12; // of the change, at its start and its end: a trigger finger is there
}

// ---------------------------------------------------------------- the mirror

inline Vec3 Mirrored(const Vec3& v) { return {v.x, -v.y, v.z}; }
inline ShapeFrame Mirrored(const ShapeFrame& f) { return PersonRig::Mirrored(f); }
inline BoneFrame Mirrored(const BoneFrame& f) { return {Mirrored(f.Origin), Mirrored(f.X), -Mirrored(f.Y), Mirrored(f.Z)}; }

/** The same body in a mirror: its left hand is the right one of the other. Off stays, because it counts by what a hand does and not by its side. */
inline BodyPose Mirrored(const BodyPose& pose)
{
	BodyPose out = pose;
	out.Lean.AngleDeg = -pose.Lean.AngleDeg;
	out.StridePhase = pose.StridePhase + Pi;
	out.HandsAside = -pose.HandsAside;
	const BodyBones& from = pose.Bones;
	BodyBones& to = out.Bones;
	to.Head = Mirrored(from.Head);
	to.Chest = Mirrored(from.Chest);
	to.Pelvis = Mirrored(from.Pelvis);
	for (int i = 0; i < 2; ++i)
	{
		const int o = 1 - i;
		to.Shoulder[i] = Mirrored(from.Shoulder[o]);
		to.Elbow[i] = Mirrored(from.Elbow[o]);
		to.Wrist[i] = Mirrored(from.Wrist[o]);
		to.Hand[i] = Mirrored(from.Hand[o]);
		to.Palm[i] = Mirrored(from.Palm[o]);
		for (int joint = 0; joint < 4; ++joint)
		{
			to.Leg[i][joint] = Mirrored(from.Leg[o][joint]);
		}
		to.LegRight[i] = -Mirrored(from.LegRight[o]); // still to the right
		to.Foot[i] = Mirrored(from.Foot[o]);
		to.ToeBend[i] = from.ToeBend[o];
		to.FreeElbow[i] = Mirrored(from.FreeElbow[o]);
		to.FreeHand[i] = Mirrored(from.FreeHand[o]);
	}
	return out;
}

inline PersonPose Mirrored(const PersonPose& pose)
{
	using namespace PersonBones;
	PersonPose out;
	for (int bone = 0; bone < Count; ++bone)
	{
		int other = bone;
		if (bone >= FirstSide && bone < Belly)
		{
			other = bone < Of(UpperArm, 1) ? bone + PerSide : bone - PerSide;
		}
		else if (bone > Belly && bone < Spine1)
		{
			other = bone == LeftClavicle ? RightClavicle : bone == RightClavicle ? LeftClavicle : bone == LeftToes ? RightToes : LeftToes;
		}
		const PersonBone& from = pose[static_cast<size_t>(other)];
		out[static_cast<size_t>(bone)] = {Mirrored(from.At), from.Stretch};
	}
	return out;
}

// ---------------------------------------------------------------- the change

/** What decides about the hands in this frame. */
struct HandInput
{
	WeaponId Gun = WeaponId::M4A1;
	double Handling = 1.0;
	int Corner = 0;             // the side of the edge that the gun is held at, 0 for none
	double Blind = 0.0;         // CornerPeek::Blind
	bool Round = false;         // CornerShot::Steers: it is meant, nothing to wait for
	bool Aiming = false;
	bool Trigger = false;
	double LeanDegPerSec = 0.0;
	int Peek = 0;               // PeekSide: the side that is looked out to, 0 for none
	bool Free = true;           // the hands do nothing else with the gun
	int Asked = 0;              // 1 or -1 of somebody who decides that alone: a guard, see GuardHands
};

/** The side that somebody looks out to or is about to: that of a lean towards an edge, or of the edge that they stand still behind. */
class PeekSide
{
public:
	/** The edge of the closest wall and the eye in the body frame. */
	int Update(int edgeSide, double edgeY, double eyeY, double leanDeg, double speedCmS, double dt)
	{
		using namespace HandTuning;
		const double past = edgeSide * (eyeY - edgeY);
		const double rate = dt > 0.0 ? Clamp((leanDeg - Was) / dt, -300.0, 300.0) : 0.0;
		Was = leanDeg;
		Rate += (rate - Rate) * (1.0 - std::exp(-30.0 * dt));
		// On the way to an edge the hands begin before the lean is there.
		const double soon = std::fabs(Rate) > 30.0 ? leanDeg + Rate * PeekAhead : leanDeg;
		const bool leans = edgeSide != 0 && std::max(leanDeg * edgeSide, soon * edgeSide) > PeekLeanDeg && soon * edgeSide > -PeekLeanDeg;
		const bool waits = edgeSide != 0 && std::fabs(leanDeg) <= PeekLeanDeg && past < 0.0 && past > -PeekWithinCm && speedCmS < 60.0;
		Rests = waits && edgeSide == Before ? Rests + dt : 0.0;
		Before = edgeSide;
		Since = edgeSide != 0 ? 0.0 : Since + dt;
		Side = leans || Rests > PeekRestSeconds ? edgeSide : Since > PeekHomeSeconds ? 0 : Side;
		return PeekHand ? Side : 0;
	}

private:
	int Side = 0, Before = 0;
	double Rests = 0.0, Since = 10.0, Was = 0.0, Rate = 0.0;
};

class HandSwap
{
public:
	/** The player wants it in the other hand. During a change that is the one it came from. At an edge this wins over the rule for firing round it. */
	void Press()
	{
		Own = -Wanted;
		Wanted = Own;
		ByHand = true;
		Pressed = true;
	}

	void Update(const HandInput& in, double dt)
	{
		using namespace HandTuning;
		// The own choice holds for this side, until somebody looks out to the other one.
		PeekWas = Pressed ? in.Peek : PeekWas;
		Pressed = false;
		if (in.Peek != 0 && in.Peek != PeekWas && in.Corner == 0)
		{
			ByHand = false;
			AtEdge = 0;
		}
		PeekWas = in.Peek;
		SinceEdge = in.Corner != 0 || in.Aiming || in.Trigger ? 0.0 : SinceEdge + dt;
		const bool blind = in.Corner != 0 && in.Blind > .5 && !in.Aiming && BlindHand != 2;
		const bool steady = std::fabs(in.LeanDegPerSec) < RestingDegPerSec;
		Waited = in.Round && in.Corner != 0 && BlindHand != 2 ? BlindSeconds : blind && steady ? Waited + dt : 0.0;
		if (Waited >= BlindSeconds)
		{
			AtEdge = BlindHand == 0 ? -in.Corner : in.Corner;
		}
		// Who pulls the gun back in changes at once, or it would cross the picture on its way to the far shoulder.
		else if (SinceEdge > HomeSeconds || (in.Peek != 0 && AtEdge == -in.Peek && !in.Round && !in.Aiming && !in.Trigger))
		{
			// Never with the head out: either shoulder is good for that, and a change would cost the shot.
			AtEdge = 0;
			ByHand = ByHand && in.Peek != 0;
		}
		const int natural = AtEdge != 0 ? AtEdge : in.Peek;
		Wanted = natural == 0 || ByHand ? Own : natural;
		if (in.Asked != 0)
		{
			Wanted = Own = in.Asked;
			AtEdge = 0;
		}
		if (in.Free)
		{
			Goal = Wanted;
		}
		const bool follows = natural != 0 && AtEdge == 0 && !ByHand && in.Asked == 0;
		// Who is firing goes on from the shoulder that has the gun, and changes when that is over.
		if (follows && in.Trigger && (Goal > 0 ? At >= 1.0 - FirmAgain : At <= Firm))
		{
			return;
		}
		At = MoveTowards(At, Goal > 0 ? 0.0 : 1.0, dt * (!follows ? (in.Round && !ByHand ? PeekHurry : 1.0) : in.Aiming || in.Trigger ? PeekRush : PeekHurry) * std::max(in.Handling, .2) / Seconds(in.Gun));
	}

	/** Whoever starts anew, has the gun in the right hand. */
	void Reset() { *this = HandSwap(); }

	/** How long practised hands take. */
	static double Seconds(WeaponId id)
	{
		return HandTuning::SwapTime * (id == WeaponId::Glock17 ? .36 : .42 + .03 * GetWeapon(id).LoadedMassKg);
	}

	/** 0 right-handed, 1 left-handed. */
	double Change() const { return At; }
	/** The side of the gun: 1 the right shoulder, -1 the left one, and all between on the way. */
	double Side() const { return 1.0 - 2.0 * Crossed(At); }
	/** The hand on the trigger, or the one that had it last. */
	bool LeftHanded() const { return At > .5; }
	bool Changing() const { return At > 0.0 && At < 1.0; }
	/** A finger is on the trigger and the stock is where it belongs. */
	bool CanFire() const { return At <= HandTuning::Firm || At >= 1.0 - HandTuning::FirmAgain; }
	/** The gun is in the hand for a look out to this side and stays there. */
	bool ReadyFor(int side) const { return CanFire() && LeftHanded() == (side < 0) && Goal == (side < 0 ? -1 : 1); }

	/** How far the gun is across the chest. */
	static double Crossed(double change) { return HandEase(Ramp(change, .16, .84)); }
	/**
	 * How far each hand is on its way from one job to the other. First the left one comes back along the handguard and has the
	 * gun alone. The right one goes from the grip to the front, and once it holds, the left one takes the grip.
	 */
	static double HandShare(int hand, double change) { return hand == 0 ? HandEase(Ramp(change, .56, .88)) : HandEase(Ramp(change, .26, .56)); }
	/** How far back the left hand comes for that, up to the magazine well. */
	static double SlideCm(WeaponId id, double change)
	{
		static constexpr double Most[] = {3.0, 5.0, 4.0, 0.0, 7.0};
		return Most[static_cast<int>(id)] * HandEase(Ramp(change, 0.0, .24));
	}

private:
	double At = 0.0;
	int Own = 1, Wanted = 1, Goal = 1; // 1 right, -1 left
	int AtEdge = 0;                    // the hand for firing round the edge, 0 for no wish
	int PeekWas = 0;
	bool ByHand = false, Pressed = false;
	double Waited = 0.0, SinceEdge = 10.0;
};

/** Which hand a guard wants: the one on the side that he leans out to, and the right one again when that is over. */
class GuardHands
{
public:
	/** The side he looks out at, 0 for none, and whether somebody is in sight, for whom he keeps the gun as it is. */
	int Update(int peekSide, bool sees, double dt)
	{
		Since = peekSide != 0 || sees ? 0.0 : Since + dt;
		Side = peekSide != 0 ? peekSide : Since > HandTuning::GuardHomeSeconds ? 1 : Side;
		return Side;
	}

private:
	int Side = 1;
	double Since = 10.0;
};

/** A gun held by a right-handed person, in any frame whose y is to the right, on its way to the other shoulder. Quiet 1 is for one that lies on an edge, or that somebody is aiming with. */
inline ShapeFrame CarriedOver(const ShapeFrame& right, WeaponId id, double change, double quiet = 0.0)
{
	const double c = HandSwap::Crossed(change);
	if (c <= 0.0 || c >= 1.0)
	{
		return c <= 0.0 ? right : Mirrored(right);
	}
	// Close to the body and with the muzzle up, as it is handed over.
	const bool pistol = id == WeaponId::Glock17;
	const double bump = 16.0 * c * c * (1.0 - c) * (1.0 - c) * (1.0 - .75 * quiet);
	ShapeFrame out = BodyShapes::Mix(right, Mirrored(right), c).Inside(TurnedFrame(Vec3{pistol ? -9.0 : -4.0, 0, pistol ? -1.0 : -2.5} * bump, {(pistol ? 10.0 : 13.0) * bump, 0, 0}));
	// A lowered one passes under the picture, or its stock would come between the eye and everything else.
	out.Origin.z -= StockInView(id, out) * Ramp(-out.X.z, .1, .3) * std::min(8.0 * c * (1.0 - c), 1.0);
	return out;
}

// ---------------------------------------------------------------- the body

/** Both ways to hold one gun, for PosePerson. The second is seen in the mirror. */
struct HeldBody
{
	BodyPlacements Places; // as drawn and hit
	BodyPlacements Ways[2];
	GunHold Holds[2];
	double Change = 0.0;
};

/** Both sides of the sleeves, which may meet a wall, for NearDrawing. */
inline std::vector<Vec3> ArmsOf(const BodyBones& bones)
{
	std::vector<Vec3> out;
	for (int i = 0; i < 2; ++i)
	{
		for (const double t : {0.0, .5, .8, 1.0}) for (const double side : {-5.0, 5.0}) { out.push_back(bones.Elbow[i] + (bones.Wrist[i] - bones.Elbow[i]) * t + Vec3{0, side, 0}); }
	}
	return out;
}

/** HoldGun and PlaceBody for hands that may be changing. The gun is where it really is, and hold.Left is the hand in front as somebody right-handed has it. */
inline HeldBody HoldEitherWay(BodyPose& pose, const GunHold& hold, double change)
{
	HeldBody out;
	out.Change = Clamp(change, 0.0, 1.0);
	HandHold front = hold.Left ? *hold.Left : HoldOf(hold.Id, true);
	const BodyPose before = pose;
	if (out.Change < 1.0)
	{
		HandHold slid = front;
		slid.At.Origin.x -= HandSwap::SlideCm(hold.Id, out.Change);
		out.Holds[0] = hold;
		out.Holds[0].Left = &slid;
		HoldGun(pose, out.Holds[0]);
		out.Ways[0] = PlaceBody(pose, out.Holds[0]);
		out.Holds[0].Left = nullptr;
		if (out.Change <= 0.0)
		{
			out.Places = out.Ways[0];
			return out;
		}
	}
	BodyPose mirror = Mirrored(before);
	out.Holds[1] = hold;
	out.Holds[1].Gun = Mirrored(hold.Gun);
	out.Holds[1].Nod.y = -hold.Nod.y;
	out.Holds[1].Left = &front;
	HoldGun(mirror, out.Holds[1]);
	out.Ways[1] = PlaceBody(mirror, out.Holds[1]);
	out.Holds[1].Left = nullptr;
	const BodyBones other = Mirrored(mirror).Bones;
	BodyBones& bones = pose.Bones;
	bones.Arms = true;
	bones.ElbowOut = out.Change >= 1.0 ? other.ElbowOut : std::max(bones.ElbowOut, other.ElbowOut);
	bones.SleeveDeep = out.Change >= 1.0 ? mirror.Bones.SleeveDeep : std::max(bones.SleeveDeep, mirror.Bones.SleeveDeep);
	if (hold.Man)
	{
		const auto framed = [](const BoneFrame& f) { return ShapeFrame{f.Origin, f.X, f.Y, f.Z}; };
		const ShapeFrame head = BodyShapes::Mix(framed(bones.Head), framed(other.Head), HandSwap::Crossed(out.Change)); // the other cheek
		bones.Head = {head.Origin, head.X, head.Y, head.Z};
	}
	for (int i = 0; i < 2; ++i)
	{
		const double t = out.Change >= 1.0 ? 1.0 : HandSwap::HandShare(i, out.Change);
		const auto mix = [t](const Vec3& a, const Vec3& b) { return a * (1.0 - t) + b * t; };
		// The mesh of a hand changes at once, so it stays that of one way and only its wrist is carried along.
		const Vec3 wrist = mix(bones.Wrist[i], other.Wrist[i]);
		const BoneFrame hand = t < .5 ? bones.Hand[i] : other.Hand[i];
		const Vec3 moved = wrist - (t < .5 ? bones.Wrist[i] : other.Wrist[i]);
		bones.Hand[i] = {hand.Origin + moved, hand.X, hand.Y, hand.Z};
		bones.Wrist[i] = wrist;
		bones.Shoulder[i] = mix(bones.Shoulder[i], other.Shoulder[i]);
		bones.Elbow[i] = mix(bones.Elbow[i], other.Elbow[i]);
		bones.Palm[i] = mix(bones.Palm[i], other.Palm[i]);
	}
	out.Places = PlaceBody(pose, hold);
	return out;
}

/** All bones of somebody whose hands may be changing. The work is that of the hand in front, whichever it is. */
inline PersonPose PosePerson(const HeldBody& held, const LeftHandWork& work = {})
{
	using namespace PersonBones;
	using namespace PersonRig;
	if (held.Change <= 0.0)
	{
		return PosePerson(held.Ways[0], held.Holds[0], work);
	}
	const PersonPose left = Mirrored(PosePerson(held.Ways[1], held.Holds[1], work));
	if (held.Change >= 1.0)
	{
		return left;
	}
	PersonPose out = PosePerson(held.Ways[0], held.Holds[0], work);
	const auto mix = [](const PersonBone& a, const PersonBone& b, double t) { return PersonBone{BodyShapes::Mix(a.At, b.At, t), Lerp(a.Stretch, b.Stretch, t)}; };
	const double crossed = HandSwap::Crossed(held.Change);
	for (const Bone bone : {Neck, Head})
	{
		out[bone] = mix(out[bone], left[bone], crossed); // the other cheek, and the other eye
	}
	for (int side = 0; side < 2; ++side)
	{
		const double t = HandSwap::HandShare(side, held.Change), open = .7 * 4.0 * t * (1.0 - t);
		const size_t hand = static_cast<size_t>(Of(Hand, side)), blade = static_cast<size_t>(LeftClavicle + side);
		const ShapeFrame from = out[hand].At, to = left[hand].At;
		out[blade] = mix(out[blade], left[blade], t);
		for (int which = UpperArm; which <= Hand; ++which)
		{
			const size_t bone = static_cast<size_t>(Of(static_cast<SideBone>(which), side));
			out[bone] = mix(out[bone], left[bone], t);
		}
		for (int f = 0; f < 5; ++f)
		{
			// In the hand's own frame, or fingers would shrink while it turns. They open between one hold and the next.
			const std::array<ShapeFrame, 3> loose = Finger(out[hand].At, f, PersonData::Hand(HandShape::Relaxed).Fingers[f], side, RestOf(held.Holds[0]));
			for (int joint = 0; joint < 3; ++joint)
			{
				const size_t bone = static_cast<size_t>(Of(static_cast<SideBone>(Thumb1 + 3 * f + joint), side));
				const ShapeFrame closed = out[hand].At.Inside(BodyShapes::Mix(SeenFrom(from, out[bone].At), SeenFrom(to, left[bone].At), t));
				out[bone].At = BodyShapes::Mix(closed, loose[static_cast<size_t>(joint)], open);
			}
		}
	}
	return out;
}
}
