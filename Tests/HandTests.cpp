// The gun in the other hand: that the left side is the right one in a mirror, that a change never drops the gun and never
// jumps, when the hands change by themselves, and that the line from the barrel gives nothing away.
#include <algorithm>

#include "Check.h"
#include "Gait.h"
#include "GunOutline.h"
#include "HandLine.h"
#include "HandSwap.h"
#include "Peek.h"

using namespace PeakCore;

namespace
{
constexpr WeaponId AllGuns[] = {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870};
constexpr double Dt = 1.0 / 240.0;

double Off(const ShapeFrame& a, const ShapeFrame& b)
{
	return Length(a.Origin - b.Origin) + 10.0 * (Length(a.X - b.X) + Length(a.Y - b.Y) + Length(a.Z - b.Z));
}
bool Upright(const ShapeFrame& f)
{
	return std::fabs(Length(f.X) - 1.0) < 1e-6 && std::fabs(Length(f.Y) - 1.0) < 1e-6 && std::fabs(Length(f.Z) - 1.0) < 1e-6 && Length(Cross(f.X, f.Y) - f.Z) < 1e-6;
}

/** Somebody who stands and holds a gun as the player does, this far through the change. */
struct Holder
{
	BodyPose Pose;
	GunHold Hold;
	HeldBody Held;

	Holder(WeaponId id, double change, double aimed, double lean = 0.0)
	{
		Pose.Lean.AngleDeg = lean;
		const ShapeFrame eye{Pose.EyePoint(), Pose.AimPoint({1, 0, 0}) - Pose.AimPoint({}), Pose.AimPoint({0, 1, 0}) - Pose.AimPoint({}), Pose.AimPoint({0, 0, 1}) - Pose.AimPoint({})};
		Hold.Id = id;
		Hold.Firmness = 1.0;
		Hold.Gun = eye.Inside(CarriedOver({HipHold(id) * (1.0 - aimed) + SightedHold(id) * aimed}, id, change));
		Held = HoldEitherWay(Pose, Hold, change);
	}
	PersonPose Bones() const { return PosePerson(Held); }
};

void TheLeftIsTheRightInAMirror()
{
	double worst = 0.0;
	for (const WeaponId id : AllGuns)
	{
		for (const double aimed : {0.0, 1.0})
		{
			for (const double lean : {0.0, 20.0})
			{
				const Holder right(id, 0.0, aimed, lean), left(id, 1.0, aimed, -lean);
				EXPECT(Off(left.Hold.Gun, Mirrored(right.Hold.Gun)) < 1e-6);
				const PersonPose there = Mirrored(right.Bones()), here = left.Bones();
				for (const int bone : std::initializer_list<int>{PersonBones::Hips, PersonBones::Torso, PersonBones::Head, PersonBones::Belly, PersonBones::Spine1, PersonBones::Spine2, PersonBones::Spine3})
				{
					EXPECT(Off(there[static_cast<size_t>(bone)].At, Mirrored(right.Bones()[static_cast<size_t>(bone)].At)) < 1e-6); // what is in the middle stays itself
				}
				for (size_t bone = 0; bone < here.size(); ++bone)
				{
					worst = std::max(worst, Off(here[bone].At, there[bone].At));
				}
				// And so are the arms that bullets hit.
				const auto a = BodyZones(right.Pose), b = BodyZones(left.Pose);
				for (size_t i = 0; i < a.size(); ++i)
				{
					double nearest = 1e9;
					for (const auto& zone : b)
					{
						nearest = std::min({nearest, Length(Mirrored(zone.A) - a[i].A) + Length(Mirrored(zone.B) - a[i].B), Length(Mirrored(zone.B) - a[i].A) + Length(Mirrored(zone.A) - a[i].B)});
					}
					EXPECT(nearest < 1e-6);
				}
			}
		}
	}
	EXPECT(worst < .02); // the bind pose is written with four digits
}

/** From the start to the end one hand or the other has the gun, and neither hand, gun nor finger jumps. */
void SomebodyAlwaysHoldsIt()
{
	for (const WeaponId id : AllGuns)
	{
		for (const double aimed : {0.0, 1.0})
		{
			const double step = Dt / HandSwap::Seconds(id);
			std::vector<Vec3> before;
			double hands = 0.0, fingers = 0.0, elbows = 0.0, loose = 0.0, stretch = 0.0;
			Vec3 gunBefore;
			double gun = 0.0;
			for (double change = 0.0; change <= 1.0 + 1e-9; change += step)
			{
				const Holder now(id, std::min(change, 1.0), aimed);
				const PersonPose bones = now.Bones();
				EXPECT(Upright(now.Hold.Gun));
				std::vector<Vec3> points;
				double nearest = 1e9;
				for (int side = 0; side < 2; ++side)
				{
					const Vec3 wrist = bones[static_cast<size_t>(PersonBones::Of(PersonBones::Hand, side))].At.Origin;
					for (int bone = PersonBones::Hand; bone <= PersonBones::Pinky3; ++bone)
					{
						points.push_back(bones[static_cast<size_t>(PersonBones::Of(static_cast<PersonBones::SideBone>(bone), side))].At.Origin);
						EXPECT(Upright(bones[static_cast<size_t>(PersonBones::Of(static_cast<PersonBones::SideBone>(bone), side))].At));
					}
					points.push_back(bones[static_cast<size_t>(PersonBones::Of(PersonBones::Elbow, side))].At.Origin);
					stretch = std::max(stretch, std::fabs(bones[static_cast<size_t>(PersonBones::Of(PersonBones::ForearmTwist, side))].Stretch - 1.0));
					// How far this hand is from either job.
					const Holder ends[] = {Holder(id, 0.0, 0.0), Holder(id, 1.0, 0.0)};
					for (const Holder& end : ends)
					{
						Vec3 there = PersonRig::SeenFrom(end.Hold.Gun, end.Bones()[static_cast<size_t>(PersonBones::Of(PersonBones::Hand, side))].At).Origin;
						Vec3 here = PersonRig::SeenFrom(now.Hold.Gun, {wrist}).Origin;
						const double slid = std::max(there.x - here.x, 0.0);
						if (slid <= HandSwap::SlideCm(id, 1.0) + .1) { here.x = std::max(here.x, there.x); } // back along the handguard is still on it
						nearest = std::min(nearest, Length(here - there));
					}
				}
				loose = std::max(loose, nearest);
				if (!before.empty())
				{
					for (size_t i = 0; i < points.size(); ++i)
					{
						const double fast = Length(points[i] - before[i]) / Dt;
						double& most = i % 17 == 0 ? hands : i % 17 == 16 ? elbows : fingers;
						most = std::max(most, fast);
					}
					gun = std::max(gun, Length(now.Hold.Gun.Origin - gunBefore) / Dt);
				}
				before = points;
				gunBefore = now.Hold.Gun.Origin;
			}
			std::printf("  %-14s %s: %.2f s, gun %3.0f cm/s, wrists %3.0f, fingers %3.0f, elbows %3.0f, never farther than %.1f cm from a hold, forearm stretched %.0f %%\n",
				GetWeapon(id).Name, aimed > 0.0 ? "aimed" : "hip  ", HandSwap::Seconds(id), gun, hands, fingers, elbows, loose, 100 * stretch);
			EXPECT(hands < 700.0 && gun < 300.0 && elbows < 700.0 && fingers < 1000.0);
			EXPECT(loose < 1.0);
			EXPECT(stretch < .5);
		}
	}
}

/** The gun fires until the finger leaves the grip and as soon as the other one is there. */
void FiresWithAFingerOnTheTrigger()
{
	HandSwap swap;
	HandInput in;
	swap.Update(in, Dt);
	EXPECT(swap.CanFire() && !swap.LeftHanded() && swap.Side() == 1.0);
	swap.Press();
	double without = 0.0, all = 0.0, side = 1.0;
	do
	{
		swap.Update(in, Dt);
		without += swap.CanFire() ? 0.0 : Dt;
		all += Dt;
		EXPECT(swap.Side() <= side + 1e-12 && side - swap.Side() < .05); // one way, without a jump
		side = swap.Side();
		EXPECT(!swap.CanFire() || HandSwap::HandShare(1, swap.Change()) < .001 || HandSwap::HandShare(0, swap.Change()) > .999);
	}
	while (swap.Changing());
	EXPECT(swap.LeftHanded() && swap.Side() == -1.0 && swap.CanFire());
	EXPECT(all < .6 && without < .45);
	std::printf("  M4A1: %.2f s from hand to hand, %.2f s of them without a finger on the trigger\n", all, without);
	// Pressed again half way, it goes back.
	swap.Press();
	for (int i = 0; i < 60; ++i) { swap.Update(in, Dt); }
	const double turned = swap.Change();
	EXPECT(turned > 0.0 && turned < 1.0);
	swap.Press();
	swap.Update(in, Dt);
	EXPECT(swap.Change() > turned && swap.Change() - turned < .02);
	for (int i = 0; i < 240; ++i) { swap.Update(in, Dt); }
	EXPECT(swap.Change() == 1.0);
	// Hands that reload finish that first.
	in.Free = false;
	swap.Press();
	for (int i = 0; i < 240; ++i) { swap.Update(in, Dt); }
	EXPECT(swap.Change() == 1.0);
	in.Free = true;
	for (int i = 0; i < 240; ++i) { swap.Update(in, Dt); }
	EXPECT(swap.Change() == 0.0);
}

/** Olex's rule: round a corner on the right the left hand fires, and only while nobody aims. */
void HandsChangeAtACorner()
{
	const auto run = [](HandSwap& swap, const HandInput& in, double seconds) { for (double t = 0.0; t < seconds; t += Dt) { swap.Update(in, Dt); } };
	for (const int corner : {-1, 1})
	{
		const bool left = corner > 0;
		HandSwap swap;
		HandInput in;
		in.Corner = corner;
		in.Blind = 1.0;
		run(swap, in, 1.0);
		EXPECT(swap.LeftHanded() == left);
		// The head comes out: it keeps the hand it has.
		in.Blind = 0.0;
		run(swap, in, 2.0);
		EXPECT(swap.LeftHanded() == left && !swap.Changing());
		// Away from the edge it goes home, though not while somebody shoots.
		in.Corner = 0;
		in.Trigger = true;
		run(swap, in, 2.0);
		EXPECT(swap.LeftHanded() == left);
		in.Trigger = false;
		run(swap, in, 2.0);
		EXPECT(!swap.LeftHanded() && !swap.Changing());
		in.Corner = corner;
		in.Blind = 1.0;
		// Rolling past quickly changes nothing.
		HandSwap quick;
		in.LeanDegPerSec = 200.0;
		run(quick, in, .3);
		EXPECT(!quick.Changing() && !quick.LeftHanded());
		// The player's own press wins, until the edge is left.
		HandSwap own;
		in.LeanDegPerSec = 0.0;
		run(own, in, 1.0);
		own.Press();
		run(own, in, 2.0);
		EXPECT(own.LeftHanded() != left);
	}
}

/** A guard has the gun in the hand on his side of the corner before he looks out, keeps it for whoever he sees, and then goes back. */
void GuardsChangeHands()
{
	GuardHands mind;
	HandSwap hands;
	const auto run = [&](int side, bool sees, double seconds)
	{
		for (double t = 0.0; t < seconds; t += Dt)
		{
			HandInput in;
			in.Asked = mind.Update(side, sees, Dt);
			hands.Update(in, Dt);
		}
	};
	run(0, false, 3.0);
	EXPECT(hands.ReadyFor(1) && !hands.ReadyFor(-1));
	run(-1, false, .1);
	EXPECT(!hands.ReadyFor(-1) && !hands.ReadyFor(1));
	run(-1, false, .6);
	EXPECT(hands.ReadyFor(-1) && !hands.ReadyFor(1));
	run(0, true, 5.0);
	EXPECT(hands.LeftHanded() && hands.CanFire());
	run(0, false, 1.0); // back for another look before long
	EXPECT(hands.ReadyFor(-1));
	run(0, false, 1.5);
	EXPECT(hands.ReadyFor(1));
	run(1, false, 1.0);
	EXPECT(hands.ReadyFor(1));
}

/** Looking out to the left goes with the left shoulder and to the right with the right one, without a button. */
void TheShoulderFollowsThePeek()
{
	const auto run = [](HandSwap& hands, PeekSide& looks, double seconds, int edge, double edgeY, double lean, double speed, int press = 0)
	{
		for (double t = 0.0; t < seconds; t += Dt)
		{
			HandInput in;
			in.Peek = looks.Update(edge, edgeY, EyeSide(lean, {}), lean, speed, Dt);
			if (press-- == 1) { hands.Press(); }
			hands.Update(in, Dt);
		}
	};
	HandSwap hands;
	PeekSide looks;
	run(hands, looks, 1.0, 0, 0.0, -20.0, 0.0);
	EXPECT(!hands.LeftHanded()); // a lean in the open is no look round anything
	run(hands, looks, 1.0, -1, -20.0, 0.0, 200.0);
	EXPECT(!hands.LeftHanded()); // nor is walking past a door
	run(hands, looks, .45, -1, -10.0, -20.0, 0.0);
	EXPECT(hands.LeftHanded() && hands.CanFire());
	run(hands, looks, .45, 1, 10.0, 20.0, 0.0);
	EXPECT(!hands.LeftHanded() && hands.CanFire());
	run(hands, looks, .7, -1, -12.0, 0.0, 0.0);
	EXPECT(hands.LeftHanded() && hands.CanFire()); // ready behind the edge before the lean
	run(hands, looks, 3.0, 0, 0.0, 0.0, 0.0);
	EXPECT(!hands.LeftHanded() && !hands.Changing()); // and home again in the open
	// The own choice wins at this side, until the other one is looked out to.
	run(hands, looks, .5, 1, 10.0, 20.0, 0.0);
	run(hands, looks, 2.0, 1, 10.0, 20.0, 0.0, 1);
	EXPECT(hands.LeftHanded());
	run(hands, looks, .6, -1, -10.0, -20.0, 0.0);
	EXPECT(hands.LeftHanded());
	run(hands, looks, .6, 1, 10.0, 20.0, 0.0);
	EXPECT(!hands.LeftHanded());
	HandTuning::PeekHand.Set(0.0);
	HandSwap still;
	PeekSide idle;
	run(still, idle, 1.0, -1, -10.0, -20.0, 0.0);
	EXPECT(!still.LeftHanded());
	HandTuning::PeekHand.Set(1.0);
	// In the mode for shooting round the edge its own rule holds.
	HandInput in;
	in.Peek = in.Corner = 1;
	in.Blind = 1.0;
	in.Round = true;
	HandSwap round;
	for (double t = 0.0; t < .8; t += Dt) { round.Update(in, Dt); }
	EXPECT(round.LeftHanded());
}

/** With the aim button held the trigger waits for the eye. */
void AimingWaitsForTheEye()
{
	const auto wall = [](const Vec3& from, const Vec3& way, double length) // a wall 45 cm ahead that ends 20 cm to the right
	{
		if (way.x > .5)
		{
			const double t = (45.0 - from.x) / way.x;
			return t > 0.0 && t < length && from.y + way.y * t < 20.0 ? t : length;
		}
		return length;
	};
	for (const double hand : {1.0, -1.0})
	{
		CornerPeek peek;
		PeekInput in;
		in.HandSide = hand;
		in.GunSideCm = 13.0 * hand;
		in.LeanDeg = 6.0;
		in.Round = true;
		for (int i = 0; i < 240; ++i) { peek.Update(in, Dt, wall); }
		EXPECT(peek.Side() == 1 && peek.Holding() == 1.0);
		EXPECT(peek.Blind() > .5 && !peek.WaitsForTheEye(false) && peek.WaitsForTheEye(true));
		in.Aiming = true;
		in.Round = false;
		in.LeanDeg = 26.0;
		for (int i = 0; i < 240; ++i) { peek.Update(in, Dt, wall); }
		EXPECT(!peek.WaitsForTheEye(true));
	}
}

void TheLineIsOnlyADirection()
{
	HandLine line;
	EXPECT(line.Draw({70, 20, -10}, {1, 0, 0}, 90).empty());
	for (int i = 0; i < 60; ++i) { line.Update(1.0, false, Dt); }
	EXPECT_NEAR(line.Strength(), 1.0, 1e-9);
	const auto pieces = line.Draw({70, 20, -10}, {1, 0, 0}, 90);
	EXPECT(!pieces.empty());
	EXPECT_NEAR(pieces.front().X0, 20.0 / 70.0, 1e-9);
	EXPECT_NEAR(pieces.front().Y0, 10.0 / 70.0, 1e-9);
	EXPECT(std::hypot(pieces.back().X1, pieces.back().Y1) < .03); // it points where the view does
	for (size_t i = 1; i < pieces.size(); ++i)
	{
		EXPECT(std::hypot(pieces[i].X0 - pieces[i - 1].X1, pieces[i].Y0 - pieces[i - 1].Y1) < 1e-12);
		EXPECT(pieces[i].Wide <= pieces[i - 1].Wide + 1e-12);
	}
	EXPECT(pieces.back().Alpha < .01); // without an end that could be taken for something hit
	// A gun that looks elsewhere shows it.
	EXPECT(line.Draw({70, 20, -10}, TurnedFrame({}, {0, 10, 0}).X, 90).back().X1 > .15);
	// Behind the eye, or pointing back past it, there is nothing wild on the screen.
	for (double yaw = -180.0; yaw < 180.0; yaw += 7.0)
	{
		for (const double ahead : {-30.0, 5.0, 60.0})
		{
			for (const HandLinePiece& p : line.Draw({ahead, 15, -8}, TurnedFrame({}, {0, yaw, 0}).X, 90))
			{
				EXPECT(std::isfinite(p.X0 + p.Y0 + p.X1 + p.Y1 + p.Wide + p.Alpha));
			}
		}
	}
	// Aiming ends it at once.
	double seconds = 0.0;
	while (line.Strength() > 0.0 && seconds < 1.0) { line.Update(1.0, true, Dt); seconds += Dt; }
	EXPECT(seconds < .2);
}

/** Round the gun, only where something is in front of it, and none of it in plain view. */
void TheOutlineIsWhereTheWallIs()
{
	for (const WeaponId id : AllGuns) for (const bool mirrored : {false, true})
	{
		WeaponMotion motion;
		GunInput in;
		in.Wanted = id;
		for (int i = 0; i < 400; ++i) { motion.Update(in, Dt); }
		const double hand = mirrored ? -1.0 : 1.0;
		const ShapeFrame gun{{32, 20.0 * hand, -8}, Normalized(Vec3{1, .5 * hand, .05}), Normalized(Vec3{-.5 * hand, 1, 0}), {0, 0, 1}};
		GunOutline outline;
		const std::vector<HandLinePiece> all = outline.Draw(id, gun, motion.Pose(), 90.0, 1.0, [](const Vec3&) { return true; });
		EXPECT(all.size() > 80 && all.size() < 1500);
		double low = 1e9, high = -1e9, longest = 0.0;
		for (const HandLinePiece& p : all)
		{
			low = std::min(low, p.X0);
			high = std::max(high, p.X0);
			longest = std::max(longest, std::hypot(p.X1 - p.X0, p.Y1 - p.Y0));
		}
		// It reaches as far as the muzzle does, and to the other end of the gun.
		const Vec3 muzzle = gun.Point({GetWeapon(id).MuzzleForwardCm, 0, 0});
		EXPECT(low < muzzle.y / muzzle.x + .06 && high > muzzle.y / muzzle.x - .06);
		EXPECT(longest < .03);
		// In plain view there is none of it, and behind an edge only the part behind it.
		EXPECT(outline.Draw(id, gun, motion.Pose(), 90.0, 1.0, [](const Vec3&) { return false; }).empty());
		EXPECT(outline.Draw(id, gun, motion.Pose(), 90.0, 0.0, [](const Vec3&) { return true; }).empty());
		int asked = 0;
		const double middle = .5 * (low + high);
		const std::vector<HandLinePiece> part = outline.Draw(id, gun, motion.Pose(), 90.0, 1.0, [&](const Vec3& at) { ++asked; return at.y / at.x > middle; });
		EXPECT(!part.empty() && part.size() < all.size() && asked < 400);
		for (const HandLinePiece& p : part) { EXPECT(p.X0 > middle - .06); }
	}
}
}

int main()
{
	TheLeftIsTheRightInAMirror();
	SomebodyAlwaysHoldsIt();
	FiresWithAFingerOnTheTrigger();
	HandsChangeAtACorner();
	GuardsChangeHands();
	TheShoulderFollowsThePeek();
	AimingWaitsForTheEye();
	TheLineIsOnlyADirection();
	TheOutlineIsWhereTheWallIs();
	return Report();
}
