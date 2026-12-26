// Checks the skeleton of the real people against the placements and the capsules it has to follow.
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "Check.h"
#include "Gait.h"
#include "PersonRig.h"
#include "SoldierMotion.h"

using namespace PeakCore;

namespace
{
/** A point of the drawn skin in the bind pose. */
struct SkinPoint
{
	const char* Part;
	Vec3 At;
	int Bones[4];
	double Weights[4];
};
#include "CrewSkin.inl"
#include "GuestManSkin.inl"

struct Named
{
	const char* Name;
	BodyPose Pose;
};

BodyPose Leaning(double lean, double crouch)
{
	BodyPose pose;
	pose.Lean.AngleDeg = lean;
	pose.Lean.Posture.Crouch = crouch;
	return pose;
}

/** As Gait.h poses somebody after some time on flat ground. */
BodyPose Moving(const Vec3& velocity, double crouch, double hold, bool conscious = true)
{
	Gait gait;
	BodyPose pose = Leaning(0, crouch);
	GaitInput in;
	in.Hold = hold;
	in.Velocity = velocity;
	for (int frame = 0; frame < 250; ++frame)
	{
		constexpr double Dt = 1.0 / 120.0;
		if (frame == 100 && !conscious)
		{
			in.Conscious = false;
			in.Velocity = {};
		}
		in.Position += in.Velocity * Dt;
		gait.Update(pose, in, Dt, [](double, double, double) { return GroundPoint{0.0, {0, 0, 1}}; });
	}
	return pose;
}

std::vector<Named> Stances()
{
	return {{"standing in the game", Moving({}, 0, 1)}, {"walking", Moving({150, 0, 0}, 0, 1)}, {"running", Moving({520, 0, 0}, 0, 1)}, {"sidestep", Moving({0, 250, 0}, 0, 1)}, {"crouched walk", Moving({120, 0, 0}, 1, 1)},
		{"upright", Leaning(0, 0)}, {"lean 16", Leaning(16, 0)}, {"lean 32", Leaning(32, 0)}, {"lean -32", Leaning(-32, 0)}, {"crouched", Leaning(0, 1)},
		{"crouched, lean 32", Leaning(32, 1)}};
}

std::vector<BodyPose> Poses()
{
	std::vector<BodyPose> poses;
	for (const Named& stance : Stances())
	{
		poses.push_back(stance.Pose);
	}
	BodyPose pose;
	pose.StrideAmount = 1;
	pose.StridePhase = 1.3;
	poses.push_back(pose);
	pose = BodyPose();
	pose.Lean.Posture.Down = 1;
	poses.push_back(pose);
	pose.LegRoom = 0;
	poses.push_back(pose);
	poses.push_back(Moving({330, 0, 0}, 0, 0));
	poses.push_back(Moving({330, 0, 0}, 0, 1, false));
	pose = BodyPose();
	pose.FallDeg = 88;
	poses.push_back(pose);
	return poses;
}

GunHold Holding(const BodyPose& pose, WeaponId id, double aim, double firmness)
{
	const bool pistol = id == WeaponId::Glock17;
	const Vec3 hip{pistol ? 38.0 : 26.0, 13, -17}, sighted{pistol ? 48.0 : 30.0, 0, -GetWeapon(id).SightHeightCm};
	const Vec3 origin = pose.TorsoPoint({});
	GunHold hold;
	hold.Id = id;
	hold.Firmness = firmness;
	hold.Gun = {pose.TorsoPoint({8, 0, 165}), pose.TorsoPoint({1, 0, 0}) - origin, pose.TorsoPoint({0, 1, 0}) - origin, pose.TorsoPoint({0, 0, 1}) - origin};
	hold.Gun.Origin = hold.Gun.Point(hip * (1.0 - aim) + sighted * aim);
	return hold;
}

bool IsFrame(const ShapeFrame& f)
{
	return std::fabs(Dot(f.X, f.Y)) < 1e-6 && std::fabs(Dot(f.Y, f.Z)) < 1e-6 && std::fabs(Dot(f.X, f.Z)) < 1e-6
		&& Length(Cross(f.X, f.Y) - f.Z) < 1e-6 && std::fabs(Length(f.X) - 1.0) < 1e-6;
}

Vec3 Skinned(const SkinPoint& point, const PersonPose& person)
{
	Vec3 out;
	double total = 0;
	for (int i = 0; i < 4; ++i)
	{
		const auto bone = static_cast<size_t>(point.Bones[i]);
		const ShapeFrame& rest = PersonData::Bind()[bone];
		const Vec3 d = point.At - rest.Origin;
		out = out + person[bone].At.Point({Dot(d, rest.X), Dot(d, rest.Y), Dot(d, rest.Z) * person[bone].Stretch}) * point.Weights[i];
		total += point.Weights[i];
	}
	return out * (1.0 / total);
}

/** By how much a shot at this drawn point misses the body, for somebody who looks along view. Negative is a hit. */
double Miss(const std::vector<BodyCapsule<Zone>>& zones, const Vec3& p, const Vec3& view)
{
	const auto flat = [&](const Vec3& v) { return v - view * Dot(v, view); };
	double least = 1e9;
	for (const auto& zone : zones)
	{
		const Vec3 a = flat(zone.A), axis = flat(zone.B) - a, d = flat(p) - a;
		const double along = Dot(axis, axis) > 1e-9 ? Clamp(Dot(d, axis) / Dot(axis, axis), 0.0, 1.0) : 0.0;
		least = std::min(least, Length(d - axis * along) - zone.Radius);
	}
	return least;
}

bool OnArm(const SkinPoint& p) { return PersonBones::OfArm(p.Bones[0]); }

void TestSkeleton()
{
	std::map<std::string, int> names;
	for (int bone = 0; bone < PersonBones::Count; ++bone)
	{
		++names[PersonBones::Name(bone)];
		EXPECT(Length(Cross(PersonData::Bind()[static_cast<size_t>(bone)].X, PersonData::Bind()[static_cast<size_t>(bone)].Y) - PersonData::Bind()[static_cast<size_t>(bone)].Z) < 1e-6);
	}
	EXPECT(names.size() == static_cast<size_t>(PersonBones::Count));
	EXPECT(names.count("LeftHand") == 1 && names.count("RightFoot") == 1);
	EXPECT(!PersonBones::OfArm(PersonBones::Head) && PersonBones::OfArm(PersonBones::Of(PersonBones::Pinky3, 1)) && !PersonBones::OfArm(PersonBones::Of(PersonBones::Thigh, 0)));

	for (const BodyPose& pose : Poses())
	{
		for (int w = 0; w < static_cast<int>(WeaponId::Count); ++w)
		{
			for (const double aim : {0.0, 1.0})
			{
				for (const double firmness : {0.0, .5, 1.0})
				{
					const GunHold hold = Holding(pose, static_cast<WeaponId>(w), aim, firmness);
					const BodyPlacements places = PlaceBody(pose, hold);
					const PersonPose person = PosePerson(places, hold);
					bool frames = true;
					double shortest = 9, longest = 0;
					for (const PersonBone& bone : person)
					{
						frames = frames && IsFrame(bone.At);
						shortest = std::min(shortest, bone.Stretch);
						longest = std::max(longest, bone.Stretch);
					}
					EXPECT(frames);
					EXPECT(shortest > .35 && longest < 2.4);
					// Limbs meet: thigh and shin at the knee, upper arm and forearm at the elbow.
					for (int side = 0; side < 2; ++side)
					{
						const auto at = [&](PersonBones::SideBone which) -> const PersonBone& { return person[static_cast<size_t>(PersonBones::Of(which, side))]; };
						const PersonBone& lower = at(PersonBones::Forearm);
						EXPECT(Length(lower.At.Point({0, 0, BodyShapes::ForearmLength * lower.Stretch}) - at(PersonBones::UpperArmTwist).At.Origin) < 1e-6);
						EXPECT(Length(at(PersonBones::Hand).At.Origin - lower.At.Origin) < 1e-6);
						const PersonBone& shin = at(PersonBones::Shin);
						EXPECT(Length(shin.At.Point({0, 0, BodyShapes::ShinLength * shin.Stretch}) - at(PersonBones::Thigh).At.Origin) < .5);
					}
				}
			}
		}
	}
}

/** A small change of the pose is a small change of every bone: nothing flips. */
/** The waist, the shoulder blades and the toes, which later meshes have. */
void TestLateBones()
{
	using namespace PersonBones;
	const auto& bind = PersonData::Bind();
	for (int bone = 0; bone < Count; ++bone)
	{
		EXPECT(bone >= Belly ? Instead(bone) < Belly && !OfArm(bone) : Instead(bone) == bone);
	}
	for (const double lean : {-32.0, 0.0, 20.0, 32.0})
	{
		BodyPose pose = Moving({}, 0.0, 1.0);
		pose.Lean.AngleDeg = lean;
		pose.Lean.Posture.Crouch = DuckBehindGun(1.0, 0.0, 1.0, lean);
		Gait gait;
		GaitInput in;
		in.Hold = in.Shouldered = in.Aim = 1.0;
		for (int frame = 0; frame < 240; ++frame)
		{
			gait.Update(pose, in, 1.0 / 60.0, [](double, double, double) { return GroundPoint{0.0, {0, 0, 1}}; });
		}
		pose.Bones.ToeBend[0] = 25.0;
		const GunHold hold = [&]
		{
			GunHold out;
			out.Firmness = out.Shouldered = 1.0;
			const Vec3 eye = pose.AimPoint({8, 0, 165}), at = pose.AimPoint({});
			out.Gun = {eye, pose.AimPoint({1, 0, 0}) - at, pose.AimPoint({0, 1, 0}) - at, pose.AimPoint({0, 0, 1}) - at};
			out.Gun.Origin = out.Gun.Point(SightedHold(out.Id) + ShoulderedHold(out.Id, 1.0));
			return out;
		}();
		HoldGun(pose, hold);
		const PersonPose person = PosePerson(PlaceBody(pose, hold), hold);
		const auto carried = [&](int bone, const Vec3& at) { return PersonRig::Carried(person[static_cast<size_t>(bone)].At, bind[static_cast<size_t>(bone)], {at}).Origin; };
		// The waist hangs in the middle between the hips below and the torso above.
		const Vec3 low = carried(Belly, {0, 0, 97}) - carried(Hips, {0, 0, 97}), high = carried(Belly, {0, 0, 113}) - carried(Torso, {0, 0, 113});
		EXPECT(Length(low + high) < .1 && Length(low) < 5.4);
		// A back in three: it grows out of the hips, ends as the torso, and no joint takes much more than its share, also of a hollow back.
		EXPECT(Length(carried(Spine1, {-3, 0, 104}) - carried(Hips, {-3, 0, 104})) < 1e-6);
		EXPECT(Length(carried(Spine3, {5, 7, 125}) - carried(Torso, {5, 7, 125})) < 1e-6);
		const auto angle = [&](int a, int b) { return std::acos(std::clamp(Dot(person[static_cast<size_t>(a)].At.Z, person[static_cast<size_t>(b)].At.Z), -1.0, 1.0)) * RadToDeg; };
		const double whole = angle(Hips, Spine3);
		std::printf("joints of the back %.1f %.1f %.1f, ", angle(Hips, Spine1), angle(Spine1, Spine2), angle(Spine2, Spine3));
		for (const double part : {angle(Hips, Spine1), angle(Spine1, Spine2), angle(Spine2, Spine3)})
		{
			EXPECT(part < .45 * whole + 5.0);
		}
		const double height = Length(carried(Spine2, {-3.5, 0, 118}) - carried(Spine1, {-3, 0, 104})) + Length(carried(Spine3, {-4, 0, 132}) - carried(Spine2, {-3.5, 0, 118}));
		std::printf("lean %.0f: back bends %.1f degrees, %.1f cm long\n", lean, whole, height);
		// At rest it is 28 cm. A far lean still draws the torso away from the hips; the poses have to win that back.
		EXPECT(height > 26.0 && height < 41.0);
		for (int side = 0; side < 2; ++side)
		{
			// A shoulder blade points at its shoulder, and stays a hand's breadth from where it is at rest.
			const Vec3 shoulder = pose.Bones.Shoulder[side], blade = carried(LeftClavicle + side, {0, side == 0 ? -20.0 : 20.0, 142});
			EXPECT(Length(blade - shoulder) < 5.0 && Length(blade - carried(Torso, {0, side == 0 ? -20.0 : 20.0, 142})) < 11.5);
		}
		const Vec3 toe = carried(LeftToes, {19, -11, 3}), flat = carried(Of(Foot, 0), {19, -11, 3});
		EXPECT_NEAR(Length(toe - flat), 2.0 * 8.0 * std::sin(12.5 * DegToRad), .2);
		EXPECT(toe.z > flat.z + 2.5);
		EXPECT(Length(carried(RightToes, {19, 11, 3}) - carried(Of(Foot, 1), {19, 11, 3})) < 1e-6);
	}
}

void TestSmooth()
{
	for (const double aim : {0.0, 1.0})
	{
		PersonPose before{};
		double furthest = 0, turned = 1;
		for (int step = -64; step <= 64; ++step)
		{
			const BodyPose pose = Leaning(step * .5, 0);
			const GunHold hold = Holding(pose, WeaponId::M4A1, aim, 1.0);
			const PersonPose now = PosePerson(PlaceBody(pose, hold), hold);
			for (size_t bone = 0; step > -64 && bone < now.size(); ++bone)
			{
				furthest = std::max(furthest, Length(now[bone].At.Origin - before[bone].At.Origin));
				turned = std::min(turned, Dot(now[bone].At.X, before[bone].At.X));
			}
			before = now;
		}
		EXPECT(furthest < 2.5);
		EXPECT(turned > .99);
	}
	// Aiming down from the hip as well, with the head coming over to the stock.
	PersonPose before{};
	double turned = 1;
	for (int step = 0; step <= 100; ++step)
	{
		const GunHold hold = Holding(BodyPose(), WeaponId::M4A1, step * .01, 1.0);
		const PersonPose now = PosePerson(PlaceBody(BodyPose(), hold), hold);
		for (size_t bone = 0; step > 0 && bone < now.size(); ++bone)
		{
			turned = std::min(turned, Dot(now[bone].At.X, before[bone].At.X));
		}
		before = now;
	}
	EXPECT(turned > .985);
}

/** What is drawn lies near the standard body of Core/Anatomy.h, by which guards judge how much of someone shows. Bullets hit the
    outline of the very model instead, which OutlineTests.cpp holds to closer limits. The tip of the thumb on the handguard is the worst point of the arms. Pouches, helmet mount, holster and antenna stand off the body, so they get more room, and so does a guard's loose cloth. */
template <size_t N>
void TestOnTheCapsules(const char* who, const SkinPoint (&skin)[N])
{
	struct Room
	{
		double Most, Within; // cm for the worst point and for 95 of 100
	};
	const std::map<std::string, Room> rooms = {{"vest", {9.5, 4.8}}, {"gear", {13.5, 8.5}}, {"trousers", {6.5, 3.2}}, {"suit", {6.0, 3.0}}, {"shoes", {6.0, 3.6}}, {"shirt", {8.0, 3.3}},
		{"balaclava", {8.0, 2.4}}, {"skin", {3.5, 2.0}}, {"hair", {3.0, 2.0}}, {"eyes", {2.0, 2.0}}, {"eyebrows", {2.0, 2.0}}, {"arm", {6.5, 3.0}}};
	for (Named& stance : Stances())
	{
		const GunHold hold = Holding(stance.Pose, WeaponId::M4A1, 1.0, 1.0);
		HoldGun(stance.Pose, hold);
		const PersonPose person = PosePerson(PlaceBody(stance.Pose, hold), hold);
		const auto zones = BodyZones(stance.Pose);
		std::map<std::string, std::vector<double>> misses;
		int close = 0, all = 0;
		for (const SkinPoint& point : skin)
		{
			const std::string part = OnArm(point) ? "arm" : point.Part;
			const Vec3 p = Skinned(point, person);
			for (const double deg : {0.0, 45.0, 90.0, 135.0})
			{
				const double miss = Miss(zones, p, {std::cos(deg * DegToRad), std::sin(deg * DegToRad), 0});
				misses[part].push_back(miss);
				++all;
				close += miss <= 2.0;
			}
		}
		std::printf("%s, %s: %.1f%% of the drawn points within 2 cm of what can be hit\n ", who, stance.Name, 100.0 * close / all);
		EXPECT(close >= all * .88);
		for (auto& [part, list] : misses)
		{
			std::sort(list.begin(), list.end());
			const double within = list[list.size() * 95 / 100], most = list.back();
			std::printf(" %s %.1f/%.1f", part.c_str(), within, most);
			const auto room = rooms.find(part);
			EXPECT(room != rooms.end() && within <= room->second.Within && most <= room->second.Most);
		}
		std::printf("\n");
	}
}

/** And the other way round: seen from the front, no capsule stands out next to the drawn body. */
template <size_t N>
void TestNothingInvisible(const SkinPoint (&skin)[N])
{
	for (const double crouch : {0.0, 1.0})
	{
		const BodyPose pose = Leaning(0, crouch);
		const GunHold hold = Holding(pose, WeaponId::M4A1, 0.0, 1.0);
		const PersonPose person = PosePerson(PlaceBody(pose, hold), hold);
		for (const auto& zone : BodyZones(pose))
		{
			if (zone.Id == Zone::LeftArm || zone.Id == Zone::RightArm || zone.Id == Zone::Neck)
			{
				continue; // the neck disappears between collar and mask
			}
			const Vec3 middle = (zone.A + zone.B) * .5;
			const double side = middle.y < -1 ? -1 : 1;
			const double edge = std::max(zone.A.y * side, zone.B.y * side) + zone.Radius;
			double drawn = -1e9;
			for (const SkinPoint& point : skin)
			{
				const Vec3 p = Skinned(point, person);
				// Low shoulders belong to the arm in the model, and are what covers the chest's top corners.
				const bool shoulder = zone.Id == Zone::Thorax && (point.Bones[0] == PersonBones::Of(PersonBones::UpperArm, 0) || point.Bones[0] == PersonBones::Of(PersonBones::UpperArm, 1));
				if ((!OnArm(point) || shoulder) && std::fabs(p.z - middle.z) < 6.0)
				{
					drawn = std::max(drawn, p.y * side);
				}
			}
			EXPECT(drawn > edge - 3.5);
			if (drawn <= edge - 3.5)
			{
				std::printf("  zone %d at %.0f cm: drawn to %.1f, hit to %.1f\n", static_cast<int>(zone.Id), middle.z, drawn, edge);
			}
		}
	}
}

/** Fingers lie in the hand that holds, open in the one that let go, and are data that can be edited. */
void TestHands()
{
	for (int s = 0; s < PersonHands::Count; ++s)
	{
		const HandPose& hand = PersonData::Hand(s);
		EXPECT(Length(Cross(hand.Wrist.X, hand.Wrist.Y) - hand.Wrist.Z) < 1e-6);
		for (int f = 0; f < 5; ++f)
		{
			const FingerPose& finger = hand.Fingers[f];
			EXPECT(std::fabs(finger.Spread) <= 60 && finger.Bend1 >= -40 && finger.Bend1 <= 100 && finger.Bend2 >= -20 && finger.Bend2 <= 115 && finger.Bend3 >= -25 && finger.Bend3 <= 90);
		}
	}
	const auto tip = [](double firmness, int side, PersonBones::SideBone bone)
	{
		const GunHold hold = Holding(BodyPose(), WeaponId::M4A1, 0, firmness);
		return PosePerson(PlaceBody(BodyPose(), hold), hold)[static_cast<size_t>(PersonBones::Of(bone, side))].At.Origin;
	};
	// Closed around the grip, the ends of the fingers are nearer to the wrist than when the hand hangs open.
	for (const auto bone : {PersonBones::Middle3, PersonBones::Ring3, PersonBones::Pinky3})
	{
		const double open = Length(tip(0, 1, bone) - tip(0, 1, PersonBones::Hand)), closed = Length(tip(1, 1, bone) - tip(1, 1, PersonBones::Hand));
		EXPECT(closed < open - .5);
	}
}

/** Each hand closes on the gun it holds: fingers lie along the handguard and reach round the grip, instead of a fist beside it. */
void TestFingersOnEachGun()
{
	// The handguard as drawn, across and up and down, where the hand lies.
	struct Guard { WeaponId Id; double Half, Low, High; };
	const auto joint = [](WeaponId id, int side, PersonBones::SideBone bone, double shouldered = 0.0)
	{
		GunHold hold = Holding(BodyPose(), id, 0, 1);
		hold.Shouldered = shouldered;
		return PersonRig::SeenFrom(hold.Gun, PosePerson(PlaceBody(BodyPose(), hold), hold)[static_cast<size_t>(PersonBones::Of(bone, side))].At).Origin;
	};
	for (const Guard& g : {Guard{WeaponId::M4A1, 2.6, -2.5, 2.5}, Guard{WeaponId::AKM, 2.0, -2.4, 4.4}, Guard{WeaponId::MP5A3, 2.5, -3.5, 3.7}, Guard{WeaponId::M870, 2.0, -5.2, 1.2}})
	{
		const auto away = [&](const Vec3& p) { return std::hypot(std::max(std::fabs(p.y) - g.Half, 0.0), std::max({g.Low - p.z, p.z - g.High, 0.0})); };
		for (const auto bone : {PersonBones::Index2, PersonBones::Index3, PersonBones::Middle2, PersonBones::Middle3, PersonBones::Ring2, PersonBones::Ring3, PersonBones::Pinky3})
		{
			const Vec3 at = joint(g.Id, 0, bone);
			EXPECT(at.y > 1.5 && away(at) > .25 && away(at) < 2.9); // half a finger is .8 and a knuckle stands out a little
		}
		const Vec3 thumb = joint(g.Id, 0, PersonBones::Thumb3);
		EXPECT(thumb.y < -1.5 && away(thumb) > .25 && away(thumb) < 2.4);
	}
	for (int w = 0; w < static_cast<int>(WeaponId::Count); ++w)
	{
		const WeaponId id = static_cast<WeaponId>(w);
		for (const double shouldered : {0.0, .5, 1.0})
		{
			EXPECT(joint(id, 1, PersonBones::Middle3, shouldered).y < 1.0); // round the front of the grip
			const Vec3 thumb = joint(id, 1, PersonBones::Thumb3, shouldered);
			if (id != WeaponId::M870)
			{
				EXPECT(thumb.y < -.8); // and the thumb over its back
			}
			else if (shouldered == 0.0)
			{
				EXPECT(thumb.y > 1.6 && thumb.z < 0.0); // beside the straight stock: across its top it would stand right before the player's eye
			}
			const Vec3 index = joint(id, 1, PersonBones::Index3, shouldered);
			EXPECT(index.x > -2.5 && index.x < 5.2 && index.z < -2.0 && index.z > -8.0); // in the trigger guard
		}
		for (const bool left : {false, true})
		{
			const HandPose& hand = GunHand(id, left);
			EXPECT(Length(Cross(hand.Wrist.X, hand.Wrist.Y) - hand.Wrist.Z) < 1e-6);
			const ShapeFrame& firm = ShoulderedHand(id, left).Wrist;
			EXPECT(Length(Cross(firm.X, firm.Y) - firm.Z) < 1e-6);
			EXPECT(Length(hand.Wrist.Origin - PersonData::Hand(HoldOf(id, left).Shape).Wrist.Origin) < 7.0); // the arm that can be hit ends there
		}
	}
}

/** The men have smaller hands of their own, closed on each gun as it hangs, is aimed and is carried ready. */
void TestHandsOfTheMen(bool soldier)
{
	for (int w = 0; w < static_cast<int>(WeaponId::Count); ++w)
	{
		const WeaponId id = static_cast<WeaponId>(w);
		for (int g = 0; g < static_cast<int>(GuardGrip::Count); ++g)
		{
			const GuardGrip grip = static_cast<GuardGrip>(g);
			GunHold hold = Holding(BodyPose(), id, 0, 1);
			hold.Man = true;
			hold.Soldier = soldier;
			hold.Shouldered = 1.0;
			hold.Carried = grip == GuardGrip::Aimed ? 0.0 : 1.0;
			hold.Rests = grip == GuardGrip::Calm ? 1.0 : 0.0;
			const PersonPose person = PosePerson(PlaceBody(BodyPose(), hold), hold);
			const auto joint = [&](int side, PersonBones::SideBone bone) { return PersonRig::SeenFrom(hold.Gun, person[static_cast<size_t>(PersonBones::Of(bone, side))].At).Origin; };
			for (const bool left : {false, true})
			{
				const HandPose& hand = soldier ? SoldierHand(id, left, grip) : GuardHand(id, left, grip);
				EXPECT(Length(Cross(hand.Wrist.X, hand.Wrist.Y) - hand.Wrist.Z) < 1e-4);
				EXPECT(std::fabs(Length(hand.Wrist.X) - 1.0) < 1e-4 && std::fabs(Dot(hand.Wrist.X, hand.Wrist.Y)) < 1e-4);
				// No finger bends further than one can, and backwards only a pointing one a little.
				for (int f = 0; f < 5; ++f)
				{
					const FingerPose& finger = hand.Fingers[f];
					EXPECT(f == 0 || (finger.Bend1 > (f == 1 && !left ? -14.0 : -6.0) && finger.Bend2 > 0.0 && finger.Bend3 > 0.0));
					EXPECT(finger.Bend1 < 90.0 && finger.Bend2 < 102.0 && finger.Bend3 < 62.0);
				}
			}
			const Vec3 middle = joint(1, PersonBones::Middle3), thumb = joint(1, PersonBones::Thumb3), index = joint(1, PersonBones::Index3);
			const Vec3 support = joint(0, PersonBones::Middle3), over = joint(0, PersonBones::Thumb3);
			// The fingers go round the front of the grip and round the handguard, both with the thumb on the other side, the index is at the trigger or above it.
			EXPECT(middle.y < .5 && thumb.y < (soldier ? 4.7 : 4.0)); // his gloves are thicker
			// On the straight stock of the shotgun the thumb crosses over the top of the neck. The soldier's thick one lies along its side.
			EXPECT(soldier || id != WeaponId::M870 || grip == GuardGrip::Calm || thumb.y < 2.0);
			EXPECT(index.x > -3.0 && index.x < 5.6 && index.z < -.5 && index.z > -8.0);
			EXPECT(support.y > .8 && over.y < (id == WeaponId::Glock17 ? 0.0 : -.5));
		}
	}
}

/** The rig that came with the soldier: every bone is a turned frame, both sides are alike, and his limbs are as long as those that the game moves and shoots at. */
void TestRigOfTheSoldier()
{
	using namespace PersonBones;
	const auto& bind = SoldierBind();
	for (const ShapeFrame& bone : bind)
	{
		EXPECT(Length(Cross(bone.X, bone.Y) - bone.Z) < 1e-4 && std::fabs(Length(bone.X) - 1.0) < 1e-4 && std::fabs(Dot(bone.X, bone.Y)) < 1e-4);
	}
	for (int side = 0; side < 2; ++side)
	{
		const auto at = [&](SideBone bone) -> const ShapeFrame& { return bind[static_cast<size_t>(Of(bone, side))]; };
		EXPECT(std::fabs(Length(at(UpperArm).Origin - at(Forearm).Origin) - BodyShapes::ForearmLength) < .01);
		EXPECT(Length(at(Forearm).Origin - at(Hand).Origin) < .01);
		EXPECT(std::fabs(Length(at(Thigh).Origin - at(Shin).Origin) - BodyShapes::ShinLength) < .8);
		EXPECT(Length(at(UpperArm).Point({0, 0, BodyShapes::UpperArmLength}) - Vec3{0, side == 0 ? -20.0 : 20.0, 142}) < 5.0);
		EXPECT(Length(at(Thigh).Point({0, 0, BodyShapes::ThighLength}) - Vec3{0, side == 0 ? -9.0 : 9.0, 92}) < 2.0);
	}
	for (int bone = UpperArm; bone < PerSide; ++bone)
	{
		EXPECT(Length(PersonRig::Mirrored(bind[static_cast<size_t>(Of(static_cast<SideBone>(bone), 0))]).Origin - bind[static_cast<size_t>(Of(static_cast<SideBone>(bone), 1))].Origin) < 1.5);
	}
}

/** Movement for the soldier's joints: no turn is his pose at rest, turned limbs keep their length, and his hands come to the gun. */
void TestMotionOfTheSoldier()
{
	using namespace PersonBones;
	namespace J = SoldierJoints;
	const auto& bind = SoldierBind();
	SoldierTurns still;
	still.Along = 1.0;
	GunHold hold;
	hold.Soldier = hold.Man = true;
	{
		BodyPose pose;
		pose.Bones = BonesOf(still);
		HoldGun(pose, hold);
		const PersonPose he = PosePerson(PlaceBody(pose, hold), hold);
		for (const int bone : {static_cast<int>(Hips), static_cast<int>(Torso), static_cast<int>(Head), static_cast<int>(Neck), static_cast<int>(Spine1), static_cast<int>(Spine2), static_cast<int>(Spine3),
			Of(Thigh, 0), Of(Thigh, 1), Of(Shin, 0), Of(Shin, 1), Of(Foot, 0), Of(Foot, 1), static_cast<int>(LeftToes), static_cast<int>(LeftToes) + 1, Of(UpperArm, 0), Of(UpperArm, 1), Of(Hand, 0), Of(Hand, 1)})
		{
			const ShapeFrame &is = he[static_cast<size_t>(bone)].At, &was = bind[static_cast<size_t>(bone)];
			const bool upper = bone == Of(UpperArm, 0) || bone == Of(UpperArm, 1); // follows only part of the arm's turn
			EXPECT(Length(is.Origin - was.Origin) < 1.0 && Dot(is.Z, was.Z) > (upper ? .99 : .999) && (upper || Dot(is.X, was.X) > .995));
		}
	}
	const auto turned = [](const Vec3& axis, double degrees) { return PersonRig::Turned({}, Normalized(axis), degrees * DegToRad); };
	SoldierTurns run;
	run.Hips = {3, 1, 86};
	run.Turn[J::Hips] = turned({.3, 1, .4}, 14);
	run.Turn[J::Chest] = turned({.1, 1, -.5}, 26);
	run.Turn[J::Neck] = turned({0, 1, 0}, 12);
	run.Turn[J::Head] = turned({0, 1, 0}, 4);
	run.Turn[J::LeftThigh] = turned({0, 1, .1}, -70);
	run.Turn[J::LeftShin] = turned({0, 1, .1}, 20);
	run.Turn[J::RightThigh] = turned({0, 1, 0}, 22);
	run.Turn[J::RightShin] = turned({0, 1, 0}, 95);
	run.Turn[J::RightFoot] = turned({0, 1, 0}, 80);
	run.Turn[J::RightToes] = turned({0, 1, 0}, 60);
	const BodyBones bones = BonesOf(run);
	for (int side = 0; side < 2; ++side)
	{
		EXPECT(std::fabs(Length(bones.Leg[side][0] - bones.Leg[side][1]) - BodyShapes::ThighLength) < .8 && std::fabs(Length(bones.Leg[side][1] - bones.Leg[side][2]) - BodyShapes::ShinLength) < .8);
	}
	EXPECT(bones.Leg[0][1].x > bones.Leg[0][0].x + 30.0); // the left knee is in front
	EXPECT(std::fabs(bones.ToeBend[1] - 20.0) < 1.0);
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::M870, WeaponId::Glock17})
	{
		// A gun that the movement holds too far out, and one that it holds in his chest.
		for (const double ahead : {62.0, 8.0})
		{
			GunHold carry;
			carry.Soldier = carry.Man = true;
			carry.Id = id;
			carry.Firmness = carry.Shouldered = carry.Carried = 1.0;
			carry.Gun = {bones.Chest.Point({ahead, 0, 125}), bones.Chest.Turn({.6, -.7, -.39}), {}, {}};
			carry.Gun = PersonRig::Orthonormal(carry.Gun.Origin, carry.Gun.X, bones.Chest.Turn({.5, 0, .85}));
			carry.Gun = GunInReach(bones, carry);
			BodyPose pose;
			pose.Bones = bones;
			HoldGun(pose, carry);
			for (int side = 0; side < 2; ++side)
			{
				const double arm = Length(pose.Bones.Shoulder[side] - pose.Bones.Elbow[side]) + Length(pose.Bones.Elbow[side] - pose.Bones.Wrist[side]);
				EXPECT(arm < 1.09 * (BodyShapes::UpperArmLength + BodyShapes::ForearmLength));
			}
			const Vec3 receiver = carry.Gun.Origin - bones.Chest.Origin;
			EXPECT(id == WeaponId::Glock17 || Dot(receiver, bones.Chest.X) > 16.0);
			const PersonPose he = PosePerson(PlaceBody(pose, carry), carry);
			EXPECT(std::isfinite(he[static_cast<size_t>(Of(Hand, 0))].At.Origin.x) && Length(he[static_cast<size_t>(Of(Hand, 1))].At.Origin - carry.Gun.Origin) < 22.0);
		}
	}
}

/** With the stock in the shoulder the wrist behind the grip is as straight as the arm allows, and the elbow stays beside the chest. */
void TestShoulderedArm()
{
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::M870})
	{
		double bent = 0.0, ahead = 0.0;
		for (const double lean : {-32.0, -16.0, 0.0, 16.0, 32.0})
		{
			for (const double crouch : {0.0, 1.0})
			{
				BodyPose pose;
				Gait gait;
				GaitInput stand;
				stand.Hold = stand.Aim = stand.Shouldered = 1.0;
				stand.Stance = GunStance(id);
				pose.Lean.AngleDeg = lean;
				pose.Lean.Posture.Crouch = crouch;
				for (int i = 0; i < 90; ++i)
				{
					gait.Update(pose, stand, 1.0 / 60.0, [](double, double, double) { return GroundPoint{0.0, {0, 0, 1}}; });
				}
				const Vec3 origin = pose.AimPoint({});
				GunHold hold;
				hold.Id = id;
				hold.Firmness = hold.Shouldered = 1.0;
				hold.Gun = {{}, pose.AimPoint({1, 0, 0}) - origin, pose.AimPoint({0, 1, 0}) - origin, pose.AimPoint({0, 0, 1}) - origin};
				hold.Gun.Origin = pose.AimPoint(Vec3{8, 0, 165} + SightedHold(id) + ShoulderedHold(id, 1.0));
				HoldGun(pose, hold);
				const PersonPose person = PosePerson(PlaceBody(pose, hold), hold);
				const auto at = [&](PersonBones::SideBone bone) -> const ShapeFrame& { return person[static_cast<size_t>(PersonBones::Of(bone, 1))].At; };
				bent = std::max(bent, std::acos(Clamp(Dot(at(PersonBones::Hand).Z, at(PersonBones::Forearm).Z), -1.0, 1.0)) * RadToDeg);
				const BoneFrame& chest = pose.Bones.Chest;
				ahead = std::max(ahead, Dot(pose.Bones.Elbow[1] - pose.Bones.Shoulder[1], chest.X));
			}
		}
		std::printf("%s in the shoulder: wrist bent %.0f deg at most, elbow %.1f cm ahead of the shoulder\n", GetWeapon(id).Name, bent, ahead);
		EXPECT(bent < (id == WeaponId::M870 ? 80.0 : 60.0));
		EXPECT(ahead < 24.0);
	}
}

/** Aiming a pistol, each hand stands on its own side and its forearm leaves the view to its own side, not up the middle. */
void TestPistolIsSeen()
{
	BodyPose pose;
	Gait gait;
	GaitInput stand;
	stand.Hold = stand.Aim = 1.0;
	for (int i = 0; i < 120; ++i)
	{
		gait.Update(pose, stand, 1.0 / 60.0, [](double, double, double) { return GroundPoint{0.0, {0, 0, 1}}; });
	}
	const Vec3 eye = pose.AimPoint({8, 0, 165});
	GunHold hold;
	hold.Id = WeaponId::Glock17;
	hold.Firmness = 1.0;
	hold.Gun.Origin = eye + SightedHold(hold.Id);
	HoldGun(pose, hold);
	const PersonPose person = PosePerson(PlaceBody(pose, hold), hold);
	for (int side = 0; side < 2; ++side)
	{
		const double out = side == 0 ? -1.0 : 1.0;
		const Vec3 wrist = person[static_cast<size_t>(PersonBones::Of(PersonBones::Hand, side))].At.Origin - eye;
		const Vec3 elbow = person[static_cast<size_t>(PersonBones::Of(PersonBones::Elbow, side))].At.Origin - eye;
		EXPECT(wrist.y * out > .5);
		EXPECT(wrist.x > 20.0 && elbow.x > 10.0); // far from the near plane
		// Where the forearm crosses the lower edge of the picture, at 65 degrees across and 16 to 9.
		constexpr double Edge = .358;
		const Vec3 way = elbow - wrist;
		const double t = (-wrist.z - Edge * wrist.x) / (way.z + Edge * way.x);
		const Vec3 leaves = wrist + way * t;
		EXPECT(t > 0.0 && t < 1.0 && leaves.y * out / leaves.x > .1);
	}
}

/** Reloading, the left hand stays where the generated one would be, and no finger jumps when it takes the magazine. */
void TestReload()
{
	for (int w = 0; w < static_cast<int>(WeaponId::Count); ++w)
	{
		const WeaponId id = static_cast<WeaponId>(w);
		LeftHandWork work;
		std::vector<Vec3> before;
		double furthest = 0, off = 0;
		for (int frame = 0; frame < 240; ++frame)
		{
			const LeftGrip grip = frame < 40 ? LeftGrip::Hold : frame < 80 ? LeftGrip::Open : frame < 120 ? LeftGrip::Magazine : frame < 160 ? LeftGrip::Open : LeftGrip::Hold;
			HandPoint at = GunHandling::RestHand(id);
			at.Grip = grip;
			const HandHold left = GunHandling::ToHold(id, at);
			GunHold hold = Holding(BodyPose(), id, 0, 1);
			hold.Left = &left;
			work.Step(grip, 1.0 / 120.0);
			const PersonPose person = PosePerson(PlaceBody(BodyPose(), hold), hold, work);
			std::vector<Vec3> now;
			for (int bone = PersonBones::Hand; bone <= PersonBones::Pinky3; ++bone)
			{
				now.push_back(person[static_cast<size_t>(PersonBones::Of(static_cast<PersonBones::SideBone>(bone), 0))].At.Origin);
			}
			off = std::max(off, Length(now[0] - hold.Gun.Point(at.Wrist)));
			for (size_t i = 0; i < before.size(); ++i)
			{
				furthest = std::max(furthest, Length(now[i] - before[i]));
			}
			before = now;
		}
		std::printf("%s: reloading, the wrist is at most %.1f cm from the generated one, a finger moves %.1f cm in a frame\n", GetWeapon(id).Name, off, furthest);
		EXPECT(off < 5.0 && furthest < 2.5);
	}
}
}

int main()
{
	TestSkeleton();
	TestLateBones();
	TestSmooth();
	TestOnTheCapsules("guard", CrewSkin);
	TestOnTheCapsules("guest", GuestManSkin);
	TestNothingInvisible(CrewSkin);
	TestHands();
	TestFingersOnEachGun();
	TestHandsOfTheMen(false);
	TestHandsOfTheMen(true);
	TestRigOfTheSoldier();
	TestMotionOfTheSoldier();
	TestShoulderedArm();
	TestPistolIsSeen();
	TestReload();
	return Report();
}
