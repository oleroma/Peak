# Writes Core/Outline.h from what fit.cpp has found.
import re
import os,pathlib
ROOT=pathlib.Path(__file__).resolve().parents[3]; WORK=pathlib.Path(os.environ.get('PEAK_OUTLINE',ROOT/'build'/'outline'))
order=[('PlayerArms','Player'),('GuestMan','Guest'),('GuestWoman','GuestLongHair'),('SoldierOlive','Soldier'),('SoldierGrey','SoldierBareHead'),('ManTan','ManTan'),('ManBlack','ManBlack'),('ManGreen','ManGreen'),('ManGrey','ManGrey'),('ManCap','ManCap'),('Crew','Crew'),('CrewDark','CrewDark'),('CrewCamo','CrewCamo'),('CrewHeavy','CrewHeavy'),('CrewBrown','CrewBrown')]
s='''// The outline of the people as they are drawn, for bullets: what you see is what you can hit. Capsules laid into the skin of
// the models in Assets/Built/People, each end on one of the bones that carry the skin. A shot has to meet one of them. What it
// does inside is still up to the zones and organs of Anatomy.h; where it only meets cloth, helmet or skin beside them, it grazes.
// The tables were fitted by Tools/assets/outline/run.py. After a change of a model run it again; Tests/OutlineTests.cpp tells.
#pragma once

#include "PersonRig.h"

namespace PeakCore
{
/** Places in the bind pose of PersonData.h. With both sides set it is given for the right and mirrored for the left. */
struct OutlinePart
{
	int BoneA;
	Vec3 A;
	int BoneB;
	Vec3 B;
	double Radius;
	Zone Id;
	bool BothSides;
};

namespace OutlineData
{
using namespace PersonBones;
constexpr int R(SideBone bone) { return Of(bone, 1); }

'''
for f,n in order:
    s+=f'inline const std::vector<OutlinePart>& {n}()\n{{\n\tstatic const std::vector<OutlinePart> Parts = {{\n'
    for l in open(WORK/f'fit_{f}.txt'):
        if not l.startswith('\t{'): continue
        l=l.split('//')[0].rstrip()
        m=re.match(r'\t\{(\w+), (\{.*?\}), (\w+), (\{.*?\}), ([\d.]+), Zone::(\w+), (\w+)\},',l); a,A,b,B,r,z,both=m.groups()
        c=lambda x: x if x in('Head','Neck','Torso','Hips','Belly','Spine1','Spine2','Spine3') else 'Right'+x if x in('Clavicle','Toes') else f'R({x})'
        z={'Arm':'RightArm','Leg':'RightLeg'}.get(z,z)
        A,B=(re.sub(r'(\d)\.0\b',r'\1',x).replace('-0,','0,').replace('-0}','0}') for x in (A,B))
        s+=f'\t\t{{{c(a)}, {A}, {c(b)}, {B}, {r}, Zone::{z}, {both}}},\n'
    s+='\t};\n\treturn Parts;\n}\n\n'
s+='''/** The guards are five different people, in the order of PeakPerson.cpp. After them come the five men before them, which -PeakOldGuards brings back, and the five before those. */
inline constexpr int GuardLooks = 5;

inline const std::vector<OutlinePart>& Guard(int look)
{
	switch (look)
	{
	case 1: return Soldier();
	case 2: return Soldier();
	case 3: return SoldierBareHead();
	case 4: return Soldier();
	case 5: return ManTan();
	case 6: return ManBlack();
	case 7: return ManGreen();
	case 8: return ManGrey();
	case 9: return ManCap();
	case 10: return Crew();
	case 11: return CrewDark();
	case 12: return CrewCamo();
	case 13: return CrewHeavy();
	case 14: return CrewBrown();
	default: return Soldier();
	}
}

inline const std::vector<OutlinePart>& Of(Attire outfit, int look)
{
	switch (outfit)
	{
	case Attire::Player: return Player();
	case Attire::GuestLongHair: return GuestLongHair();
	case Attire::Crew: return Guard(look);
	default: return Guest();
	}
}
}

/** Whether a guard is the soldier with his own rig, see SoldierHands.h. */
inline bool IsSoldier(Attire outfit, int look) { return outfit == Attire::Crew && look < OutlineData::GuardLooks; }

/** Whether a guard's hands are those of his mesh: the soldier's, or those of the men before him, see GuardHands.h. */
inline bool IsMan(Attire outfit, int look) { return outfit == Attire::Crew && look < 2 * OutlineData::GuardLooks; }

/** Where the bones of somebody's mesh are at rest. */
inline const std::array<ShapeFrame, PersonBones::Count>& RestOf(Attire outfit, int look)
{
	return IsSoldier(outfit, look) ? SoldierBind() : IsMan(outfit, look) ? ManBind() : PersonData::Bind();
}

/** The outline in the body frame, for bones that PosePerson has placed for this pose. look says which of the guards it is. */
inline std::vector<BodyCapsule<Zone>> BodyOutline(Attire outfit, const PersonPose& person, const BodyPose& pose, int look = 0)
{
	using namespace PersonBones;
	const std::vector<OutlinePart>& parts = OutlineData::Of(outfit, look);
	const auto& bind = RestOf(outfit, look);
	std::vector<BodyCapsule<Zone>> out;
	out.reserve(parts.size() * 2);
	// The player's model has no head. Their shadow shows a generated one, which does not come over to the stock.
	PersonBone head = person[Head];
	if (outfit == Attire::Player && pose.Bones.Body)
	{
		head.At = {pose.Bones.Head.Origin, pose.Bones.Head.X, pose.Bones.Head.Y, pose.Bones.Head.Z};
	}
	const auto carried = [&](int bone, const Vec3& p)
	{
		const ShapeFrame& rest = bind[static_cast<size_t>(bone)];
		const PersonBone& now = bone == Head ? head : person[static_cast<size_t>(bone)];
		const Vec3 d = p - rest.Origin;
		return now.At.Point({Dot(d, rest.X), Dot(d, rest.Y), Dot(d, rest.Z) * now.Stretch}); // as the skin is
	};
	const auto left = [](const Vec3& p) { return Vec3{p.x, -p.y, p.z}; };
	const auto leftBone = [](int bone) { return bone == RightClavicle || bone == RightToes ? bone - 1 : bone >= FirstSide && bone < Belly ? bone - PerSide : bone; };
	for (const OutlinePart& part : parts)
	{
		out.push_back({carried(part.BoneA, part.A), carried(part.BoneB, part.B), part.Radius, part.Id});
		if (part.BothSides)
		{
			const Zone other = part.Id == Zone::RightArm ? Zone::LeftArm : part.Id == Zone::RightLeg ? Zone::LeftLeg : part.Id;
			out.push_back({carried(leftBone(part.BoneA), left(part.A)), carried(leftBone(part.BoneB), left(part.B)), part.Radius, other});
		}
	}
	return out;
}

/** What a shot finds in the outline beside the zones is a shallow wound, however thick the helmet or the boot is there. */
inline constexpr double GrazeCm = 4.0;

/**
 * TraceBody for somebody who is drawn with a real model. Whatever passes the outline misses, and whatever meets the zones inside
 * it does there exactly what TraceBody says.
 */
inline TissueTrack TraceOutlined(const BodyPose& pose, const std::vector<BodyCapsule<Zone>>& outline, const Vec3& origin, const Vec3& dir,
	double maxDistance, const Cartridge& round, double speed)
{
	const bool drawn = std::any_of(outline.begin(), outline.end(), [&](const BodyCapsule<Zone>& part)
	{
		const Interval span = IntersectCapsule(origin, dir, part.A, part.B, part.Radius);
		return span.Valid() && span.Exit > 0.0 && span.Enter < maxDistance;
	});
	if (!drawn)
	{
		return {};
	}
	const TissueTrack inside = TraceBody(pose, origin, dir, maxDistance, round, speed);
	return inside.Hit ? inside : TraceZones(outline, pose, origin, dir, maxDistance, round, speed, GrazeCm);
}
}
'''
open(ROOT/'Source/Peak/Core/Outline.h','w',encoding='utf8',newline='\n').write(s)
