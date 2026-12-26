// The body as it is hit: outer zones, and the organs, bones and arteries inside them.
// The visible body is drawn from the same joints, so what you see leaning out is exactly what can be shot.
// Body frame: origin between the feet, x forward, y right, z up, centimetres.
#pragma once

#include <vector>

#include "Ballistics.h"
#include "Lean.h"

namespace PeakCore
{
enum class Zone : uint8_t { Head, Neck, Thorax, Abdomen, Pelvis, LeftArm, RightArm, LeftLeg, RightLeg, Count };

enum class Organ : uint8_t
{
	Brain, Airway, CervicalSpine, LeftCarotid, RightCarotid,
	Heart, Aorta, LeftLung, RightLung, ThoracicSpine,
	Liver, Spleen, Gut, LeftKidney, RightKidney, LumbarSpine,
	LeftHumerus, RightHumerus, LeftBrachial, RightBrachial,
	LeftFemur, RightFemur, LeftTibia, RightTibia, LeftFemoral, RightFemoral, Count
};

/** Carries points given as on the upright body to where one rigid part of it is. */
struct BoneFrame
{
	Vec3 Origin;
	Vec3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};

	Vec3 Turn(const Vec3& v) const { return X * v.x + Y * v.y + Z * v.z; }
	Vec3 Point(const Vec3& standing) const { return Origin + Turn(standing); }

	/** Between two places of the same part. Around is the standing point that goes straight from one to the other. */
	static BoneFrame Mix(const BoneFrame& a, const BoneFrame& b, double t, const Vec3& around = {})
	{
		const Vec3 up = Normalized(a.Z * (1.0 - t) + b.Z * t, b.Z), front = a.X * (1.0 - t) + b.X * t;
		const Vec3 right = Normalized(Cross(up, front), b.Y);
		BoneFrame out{{}, Cross(right, up), right, up};
		out.Origin = a.Point(around) * (1.0 - t) + b.Point(around) * t - out.Turn(around);
		return out;
	}
};

/**
 * Every joint as it is drawn in this frame. Gait.h fills it, HoldGun of BodyModels.h puts the hands on the gun, and
 * from then on the drawn body and the body that can be shot are the same. Index 0 is left, 1 right.
 */
struct BodyBones
{
	bool Body = false;  // trunk, head and legs are set
	bool Arms = false;  // arms are set
	double Limp = 0.0;  // 0 on its feet, 1 fallen in a heap: the eye goes with the head then
	BoneFrame Head, Chest, Pelvis;
	Vec3 Shoulder[2], Elbow[2], Wrist[2];
	BoneFrame Hand[2];  // origin and axes of the hand's mesh
	Vec3 Palm[2];       // middle of the hand
	Vec3 Leg[2][4];     // hip, knee, ankle, toes
	Vec3 LegRight[2];   // the hinge of the knee
	BoneFrame Foot[2];  // origin at the ankle
	double ToeBend[2] = {0, 0}; // degrees that the toes are bent up against the foot
	double Shrug = 0.0;    // 1 for somebody who aims with the shoulder pushed up and forward into the stock
	double ElbowOut = 0.0; // degrees that the firing elbow swings out beside the stock
	double SleeveDeep = 0.0; // centimetres that the sleeve would go into the stock even so
	bool Swinging = false; // the free arms below are set
	double Off[2] = {0, 0}; // 1 for a hand that is not on the gun though the gun is held: pressed to a wound, or let go in a fall
	Vec3 FreeElbow[2];     // where the arms are when no gun is held
	BoneFrame FreeHand[2];
};

struct BodyPose
{
	LeanPose Lean;
	double AimPitchDeg = 0.0;
	double StridePhase = 0.0;  // radians
	double StrideAmount = 0.0; // 0 standing still, 1 running
	double FallDeg = 0.0;      // 0 upright, 90 lying on the ground
	double LegRoom = 1.0;      // 1 when somebody sitting can stretch their legs, 0 at a wall
	double HandsAside = 0.0;   // cm to the right that a gun rested on a corner takes the hands
	// Somebody whose movement is recorded, never the player: how far it carries the head, and turns the trunk with a gun that is not aimed.
	Vec3 Sway;
	double TurnedDeg = 0.0;
	BodyBones Bones;           // empty unless somebody animates this body

	/** The chest and what is strapped to it. */
	Vec3 TorsoPoint(const Vec3& standing) const { return Bones.Body ? Bones.Chest.Point(standing) : AimPoint(standing); }

	/** The upright torso leaned and nothing else. No step or breath moves it, so it carries the eye and the gun. */
	Vec3 AimPoint(const Vec3& standing) const
	{
		return Fallen(Lean.Torso({standing.x, standing.y, standing.z - Lean.Posture.TorsoDrop()}));
	}

	/** Steady while aiming; someone who collapses sees what their head sees. */
	Vec3 EyePoint(const Vec3& standing = {8, 0, 165}) const
	{
		const double c = std::cos(TurnedDeg * DegToRad), s = std::sin(TurnedDeg * DegToRad);
		const Vec3 steady = AimPoint({standing.x * c - standing.y * s, standing.x * s + standing.y * c, standing.z}) + Sway;
		return Bones.Body ? steady * (1.0 - Bones.Limp) + Bones.Head.Point(standing) * Bones.Limp : steady;
	}

	/** Any point between the hips and the crown, following the bend of the spine. */
	Vec3 TrunkPoint(const Vec3& standing) const
	{
		if (!Bones.Body)
		{
			return AimPoint(standing);
		}
		const double head = Ramp(standing.z, 147, 156), hips = 1.0 - Ramp(standing.z, 101, 117);
		return Bones.Head.Point(standing) * head + Bones.Pelvis.Point(standing) * hips + Bones.Chest.Point(standing) * (1.0 - head - hips);
	}

	/** Joint 0 is the shoulder, 1 the elbow, 2 the middle of the hand. Side is -1 left, 1 right. */
	Vec3 ArmJoint(int joint, double side) const
	{
		const int i = side < 0 ? 0 : 1;
		if (Bones.Arms)
		{
			return joint == 0 ? Bones.Shoulder[i] : joint == 1 ? Bones.Elbow[i] : Bones.Palm[i];
		}
		static constexpr Vec3 Left[] = {{0, -20, 142}, {20, -17, 126}, {42, 6, 140}}, Right[] = {{0, 20, 142}, {4, 24, 117}, {22, 10, 138}};
		return ArmPoint(side < 0 ? Left[joint] : Right[joint]);
	}

	Vec3 ArmPoint(const Vec3& standing) const
	{
		const Vec3 shoulder{0, standing.y, 143};
		const Vec3 raised = shoulder + RotateAround(standing - shoulder, {0, -1, 0}, AimPitchDeg * DegToRad);
		// The shoulder stays, the hand goes all the way with the gun.
		const double along = Clamp(Length(standing - shoulder) / 40.0, 0.0, 1.0);
		return TorsoPoint(raised) + Vec3{0, HandsAside * along, 0};
	}

	/** Joint 0 is the hip, 1 the knee, 2 the ankle, 3 the toes. Side is -1 left, 1 right. */
	Vec3 LegPoint(int joint, double side) const
	{
		if (Bones.Body)
		{
			return Bones.Leg[side < 0 ? 0 : 1][joint];
		}
		static constexpr Vec3 Standing[] = {{0, 9, 92}, {2, 10, 50}, {-2, 10, 8}, {13, 11, 4}};
		static constexpr Vec3 Crouched[] = {{-2, 9, 44}, {36, 12, 50}, {12, 11, 8}, {27, 12, 4}};
		static constexpr Vec3 Stretched[] = {{-2, 9, 14}, {38, 13, 27}, {74, 14, 7}, {77, 15, 22}};
		static constexpr Vec3 Bent[] = {{-2, 9, 14}, {19, 13, 47}, {13, 14, 7}, {24, 15, 4}}; // with a wall in front
		static constexpr double Swing[] = {0, 16, 34, 34};
		const double crouch = Lean.Posture.Crouch;
		Vec3 p = Standing[joint] * (1.0 - crouch) + Crouched[joint] * crouch;
		const Vec3 sitting = Stretched[joint] * LegRoom + Bent[joint] * (1.0 - LegRoom);
		p = p * (1.0 - Lean.Posture.Down) + sitting * Lean.Posture.Down;
		const double step = std::sin(StridePhase) * side * StrideAmount * (1.0 - 0.7 * Lean.Posture.Down);
		p.x += Swing[joint] * step;
		p.z += joint >= 2 ? 10.0 * std::max(std::cos(StridePhase) * side, 0.0) * StrideAmount : 0.0;
		p.y = p.y * side + (joint == 0 ? Lean.HipShift() : 0.0);
		return Fallen(p);
	}

private:
	Vec3 Fallen(const Vec3& p) const
	{
		if (FallDeg <= 0.0)
		{
			return p;
		}
		const Vec3 hinge{0, 0, 13};
		return hinge + RotateAround(p - hinge, {0, 1, 0}, FallDeg * DegToRad);
	}
};

template <typename Part>
struct BodyCapsule
{
	Vec3 A, B;
	double Radius;
	Part Id;
};

inline std::vector<BodyCapsule<Zone>> BodyZones(const BodyPose& pose)
{
	std::vector<BodyCapsule<Zone>> z;
	z.reserve(20);
	const auto torso = [&](Vec3 a, Vec3 b, double r, Zone id) { z.push_back({pose.TrunkPoint(a), pose.TrunkPoint(b), r, id}); };
	torso({1, 0, 162}, {0, 0, 169}, 9.5, Zone::Head);
	torso({-1, 0, 147}, {0, 0, 156}, 6.0, Zone::Neck);
	torso({-1, -10, 139}, {-1, 10, 139}, 10.5, Zone::Thorax);
	torso({0, -8, 127}, {0, 8, 127}, 12.0, Zone::Thorax);
	torso({0, -6, 112}, {0, 6, 112}, 11.5, Zone::Abdomen);
	torso({0, -7, 98}, {0, 7, 98}, 12.0, Zone::Pelvis);
	for (const double side : {-1.0, 1.0})
	{
		const Zone arm = side < 0 ? Zone::LeftArm : Zone::RightArm;
		const Vec3 shoulder = pose.ArmJoint(0, side), elbow = pose.ArmJoint(1, side), hand = pose.ArmJoint(2, side);
		z.push_back({shoulder, elbow, 5.2, arm});
		z.push_back({elbow, hand, 4.0, arm});
		const Zone leg = side < 0 ? Zone::LeftLeg : Zone::RightLeg;
		z.push_back({pose.LegPoint(0, side), pose.LegPoint(1, side), 7.8, leg});
		z.push_back({pose.LegPoint(1, side), pose.LegPoint(2, side), 5.4, leg});
		z.push_back({pose.LegPoint(2, side), pose.LegPoint(3, side), 4.0, leg});
	}
	return z;
}

inline std::vector<BodyCapsule<Organ>> BodyOrgans(const BodyPose& pose)
{
	std::vector<BodyCapsule<Organ>> o;
	o.reserve(32);
	const auto torso = [&](Vec3 a, Vec3 b, double r, Organ id) { o.push_back({pose.TrunkPoint(a), pose.TrunkPoint(b), r, id}); };
	torso({-2, 0, 167}, {2, 0, 168}, 6.6, Organ::Brain);
	torso({3, 0, 146}, {3, 0, 156}, 1.3, Organ::Airway);
	torso({-3, 0, 146}, {-2, 0, 159}, 1.5, Organ::CervicalSpine);
	torso({2, -3.2, 146}, {2, -3.2, 157}, .8, Organ::LeftCarotid);
	torso({2, 3.2, 146}, {2, 3.2, 157}, .8, Organ::RightCarotid);
	torso({4, -3, 125}, {3, -1, 131}, 4.3, Organ::Heart);
	torso({-4, -1, 102}, {-4, -1, 136}, 1.2, Organ::Aorta);
	torso({0, -9, 122}, {-1, -8, 139}, 6.2, Organ::LeftLung);
	torso({0, 9, 122}, {-1, 8, 139}, 6.4, Organ::RightLung);
	torso({-8, 0, 120}, {-8, 0, 146}, 1.9, Organ::ThoracicSpine);
	torso({3, 2, 115}, {2, 9, 116}, 5.2, Organ::Liver);
	torso({-3, -10, 116}, {-2, -10, 119}, 3.2, Organ::Spleen);
	torso({4, -6, 103}, {4, 6, 105}, 6.2, Organ::Gut);
	torso({-5, -6, 109}, {-5, -6, 114}, 2.7, Organ::LeftKidney);
	torso({-5, 6, 108}, {-5, 6, 113}, 2.7, Organ::RightKidney);
	torso({-8, 0, 96}, {-8, 0, 120}, 2.1, Organ::LumbarSpine);
	for (const double side : {-1.0, 1.0})
	{
		const bool left = side < 0;
		const Vec3 shoulder = pose.ArmJoint(0, side), elbow = pose.ArmJoint(1, side);
		const Vec3 inward = pose.TorsoPoint({0, -2.4 * side, 142}) - pose.TorsoPoint({0, 0, 142});
		o.push_back({shoulder, elbow, 1.3, left ? Organ::LeftHumerus : Organ::RightHumerus});
		o.push_back({shoulder + inward, elbow + inward, .7, left ? Organ::LeftBrachial : Organ::RightBrachial});
		const Vec3 hip = pose.LegPoint(0, side), knee = pose.LegPoint(1, side), ankle = pose.LegPoint(2, side);
		const Vec3 medial{1.5, -3.2 * side, 0};
		o.push_back({hip, knee, 1.7, left ? Organ::LeftFemur : Organ::RightFemur});
		o.push_back({knee, ankle, 1.5, left ? Organ::LeftTibia : Organ::RightTibia});
		o.push_back({hip + medial, knee + medial * .6, .8, left ? Organ::LeftFemoral : Organ::RightFemoral});
	}
	return o;
}

struct Interval
{
	double Enter = 1e30, Exit = -1e30;
	bool Valid() const { return Exit > Enter; }
	void Include(double a, double b) { Enter = std::min(Enter, a); Exit = std::max(Exit, b); }
};

/** Where a ray with unit direction runs inside a capsule. */
inline Interval IntersectCapsule(const Vec3& origin, const Vec3& dir, const Vec3& a, const Vec3& b, double radius)
{
	Interval result;
	for (const Vec3& centre : {a, b})
	{
		const Vec3 m = origin - centre;
		const double half = Dot(m, dir);
		const double disc = half * half - (Dot(m, m) - radius * radius);
		if (disc > 0.0)
		{
			result.Include(-half - std::sqrt(disc), -half + std::sqrt(disc));
		}
	}
	const Vec3 ab = b - a;
	const double len = Length(ab);
	if (len > 1e-6)
	{
		const Vec3 axis = ab * (1.0 / len);
		const Vec3 m = origin - a;
		const double along0 = Dot(m, axis), alongRate = Dot(dir, axis);
		const Vec3 mp = m - axis * along0, dp = dir - axis * alongRate;
		const double qa = Dot(dp, dp), qb = Dot(mp, dp), qc = Dot(mp, mp) - radius * radius;
		double enter = -1e30, exit = 1e30;
		if (qa > 1e-12)
		{
			const double disc = qb * qb - qa * qc;
			if (disc <= 0.0)
			{
				return result;
			}
			enter = (-qb - std::sqrt(disc)) / qa;
			exit = (-qb + std::sqrt(disc)) / qa;
		}
		else if (qc > 0.0)
		{
			return result;
		}
		if (std::fabs(alongRate) > 1e-12)
		{
			const double t0 = -along0 / alongRate, t1 = (len - along0) / alongRate;
			enter = std::max(enter, std::min(t0, t1));
			exit = std::min(exit, std::max(t0, t1));
		}
		else if (along0 < 0.0 || along0 > len)
		{
			return result;
		}
		if (exit > enter)
		{
			result.Include(enter, exit);
		}
	}
	return result;
}

struct TissueTrack
{
	bool Hit = false;
	double EntryDistance = 0.0;
	double ExitDistance = 0.0;
	Vec3 EntryPoint, ExitPoint;
	Zone EntryZone = Zone::Thorax;
	double ExitSpeed = 0.0;
	/** Tissue destroyed per zone and per organ, in cubic centimetres. */
	double ZoneDamage[static_cast<int>(Zone::Count)] = {};
	double OrganDamage[static_cast<int>(Organ::Count)] = {};
	bool OrganHit[static_cast<int>(Organ::Count)] = {};

	double In(Organ o) const { return OrganDamage[static_cast<int>(o)]; }
	bool Struck(Organ o) const { return OrganHit[static_cast<int>(o)]; }
};

inline bool IsBone(Organ o)
{
	switch (o)
	{
	case Organ::CervicalSpine: case Organ::ThoracicSpine: case Organ::LumbarSpine:
	case Organ::LeftHumerus: case Organ::RightHumerus: case Organ::LeftFemur: case Organ::RightFemur:
	case Organ::LeftTibia: case Organ::RightTibia:
		return true;
	default:
		return false;
	}
}

/** Organs without elastic give are torn by the pressure wave of a rifle bullet passing close by. */
inline bool IsInelastic(Organ o)
{
	return o == Organ::Brain || o == Organ::Liver || o == Organ::Spleen || o == Organ::LeftKidney || o == Organ::RightKidney;
}

/** Follows one projectile through these zones and the organs until it stops or leaves. After deepest cm of tissue it meets no more. */
inline TissueTrack TraceZones(const std::vector<BodyCapsule<Zone>>& zones, const BodyPose& pose, const Vec3& origin, const Vec3& dir,
	double maxDistance, const Cartridge& round, double speed, double deepest = 1e9)
{
	constexpr double StopSpeed = 60.0, Step = 0.25;
	TissueTrack track;
	std::vector<Interval> zoneSpans(zones.size());
	Interval body;
	for (size_t i = 0; i < zones.size(); ++i)
	{
		zoneSpans[i] = IntersectCapsule(origin, dir, zones[i].A, zones[i].B, zones[i].Radius);
		if (zoneSpans[i].Valid() && zoneSpans[i].Exit > 0.0 && zoneSpans[i].Enter < maxDistance)
		{
			body.Include(std::max(zoneSpans[i].Enter, 0.0), zoneSpans[i].Exit);
		}
	}
	if (!body.Valid())
	{
		return track;
	}

	const auto organs = BodyOrgans(pose);
	const double pressureReach = 2.5 * Ramp(speed, 550.0, 850.0);
	std::vector<Interval> organSpans(organs.size());
	for (size_t i = 0; i < organs.size(); ++i)
	{
		const double reach = round.CavityCm * 0.5 + (IsInelastic(organs[i].Id) ? pressureReach : 0.0);
		organSpans[i] = IntersectCapsule(origin, dir, organs[i].A, organs[i].B, organs[i].Radius + reach);
	}

	const bool fragments = round.FragmentVelocity > 0.0 && speed > round.FragmentVelocity;
	const double decay = std::log(round.MuzzleVelocity / StopSpeed) / round.GelPenetrationCm;
	double depth = 0.0;
	double t = body.Enter;
	for (; t < body.Exit && speed > StopSpeed && depth < deepest; t += Step)
	{
		const double mid = t + Step * 0.5;
		int zone = -1;
		for (size_t i = 0; i < zones.size() && zone < 0; ++i)
		{
			if (zoneSpans[i].Enter <= mid && mid <= zoneSpans[i].Exit)
			{
				zone = static_cast<int>(zones[i].Id);
			}
		}
		if (zone < 0)
		{
			continue; // air between an arm and the chest
		}
		if (!track.Hit)
		{
			track.Hit = true;
			track.EntryDistance = t;
			track.EntryPoint = origin + dir * t;
			track.EntryZone = static_cast<Zone>(zone);
		}
		depth += Step;
		double cavity = round.CavityCm * Lerp(0.5, 1.0, Ramp(speed, StopSpeed, 350.0));
		if (fragments && depth > 4.0)
		{
			cavity *= 2.4;
		}
		const double volume = Pi * 0.25 * cavity * cavity * Step;
		track.ZoneDamage[zone] += volume;
		double resistance = 1.0;
		for (size_t i = 0; i < organs.size(); ++i)
		{
			const bool behind = deepest < 1e8 && (organs[i].Id == Organ::Heart || organs[i].Id == Organ::ThoracicSpine); // what only grazes stays outside the ribs
			if (!behind && organSpans[i].Enter <= mid && mid <= organSpans[i].Exit)
			{
				const int id = static_cast<int>(organs[i].Id);
				track.OrganHit[id] = true;
				track.OrganDamage[id] += volume;
				resistance = std::max(resistance, IsBone(organs[i].Id) ? 6.0 : 1.0);
			}
		}
		speed *= std::exp(-decay * resistance * Step);
	}
	track.ExitDistance = std::min(t, body.Exit);
	track.ExitPoint = origin + dir * track.ExitDistance;
	track.ExitSpeed = (t >= body.Exit || depth >= deepest) && speed > StopSpeed ? speed : 0.0;
	return track;
}

/** Follows one projectile through the body until it stops or leaves. Speed is in m/s, distances in cm. */
inline TissueTrack TraceBody(const BodyPose& pose, const Vec3& origin, const Vec3& dir, double maxDistance,
	const Cartridge& round, double speed)
{
	return TraceZones(BodyZones(pose), pose, origin, dir, maxDistance, round, speed);
}
}
