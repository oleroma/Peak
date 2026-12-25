// Bodies that fall, on floors and stairs, against walls, over kerbs and car bonnets. What is checked is what one would see: no jump
// when the legs let go, nothing that sinks into a floor or hangs in the air, joints that bend as a man's do, and an end to it.
#include <algorithm>
#include <chrono>
#include <cstdio>

#include "BoxWorld.h"
#include "Check.h"
#include "RunCarry.h"
#include "WeaponMotion.h"

using namespace PeakCore;

namespace
{
constexpr double Dt = 1.0 / 60.0;

BoxWorld WorldOf(int which)
{
	BoxWorld w;
	switch (which)
	{
	default: return w.Box({-900, -600, -60}, {900, 600, 0});
	case 1: return w.Box({-900, -600, -60}, {30, 600, 0}).Stairs(30, 12, 28, 17);
	case 2: return w.Box({-900, -600, -60}, {30, 600, 0}).Stairs(30, 12, 28, -17);
	case 3: return w.Box({-900, -600, -60}, {900, 600, 0}).Box({45, -600, 0}, {75, 600, 280}); // a wall in front
	case 4: return w.Box({-900, -600, -60}, {900, 600, 0}).Box({-60, -600, 0}, {-34, 600, 280}); // one behind
	case 5: return w.Box({-900, -600, -60}, {25, 600, 0}).Box({25, -600, -60}, {900, 600, 14}); // a kerb
	case 6: return w.Slope({0, 0, 0}, {900, 600, 30}, 17);
	case 7: return w.Slope({0, 0, 0}, {900, 600, 30}, -17);
	case 8: return w.Box({-900, -600, -60}, {900, 600, 0}).Box({38, -600, 0}, {62, 600, 95}); // a low wall
	case 9: return w.Box({-900, -600, -60}, {900, 600, 0}).Box({38, -90, 25}, {150, 90, 78}); // the bonnet of a car
	case 10: return w.Box({-900, -600, -60}, {900, 600, 0}).Box({-600, 32, 0}, {600, 60, 280}); // a wall to the right
	}
}
constexpr int Worlds = 11;

/** A guard as the game moves him: the gait, and the gun in his hands, down when he runs. */
struct Actor
{
	BoxWorld World;
	Gait Body;
	GaitInput In;
	BodyPose Pose;
	RunCarry Carry;
	double Grasp = 1.0;

	explicit Actor(const BoxWorld& world) : World(world) { In.Hold = In.Shouldered = 1.0; }

	void Step(double dt = Dt)
	{
		if (In.Conscious)
		{
			In.Position += In.Velocity * dt;
			In.Position.z = World.Under(In.Position.x, In.Position.y, In.Position.z).Z;
		}
		else
		{
			In.Velocity = {};
			Grasp *= std::exp(-8.0 * dt);
		}
		const double speed = Length(In.Velocity);
		Carry.Update(CarriesAcross(!In.Conscious || In.Aim > 0.0 ? GunWish::Used : GunWish::Rests, speed, Body.Brakes(), Carry.Share() > .5), Body.Phase(), speed, dt);
		In.Carry = Carry.Share();
		Body.Update(Pose, In, dt, [this](double x, double y, double z) { return World.Under(x, y, z); }, World);
		GunHold hold;
		hold.Firmness = Grasp;
		hold.Shouldered = 1.0;
		hold.Off[0] = Pose.Bones.Off[0];
		hold.Off[1] = Pose.Bones.Off[1];
		const Vec3 origin = Pose.AimPoint({});
		hold.Gun = {Pose.AimPoint({8, 0, 165}), Pose.AimPoint({1, 0, 0}) - origin, Pose.AimPoint({0, 1, 0}) - origin, Pose.AimPoint({0, 0, 1}) - origin};
		hold.Gun.Origin = hold.Gun.Point(SightedHold(hold.Id) + ShoulderedHold(hold.Id, 1.0));
		hold.Gun = Carry.Place(hold.Gun, Pose.Bones.Chest, hold.Id);
		hold.Carried = Carry.Share();
		hold.Rests = Carry.Rests();
		HoldGun(Pose, hold);
	}
	Vec3 Out(const Vec3& p) const { return In.Position + RotateAround(p, {0, 0, 1}, In.YawDeg * DegToRad); }
};

struct Joints
{
	Vec3 At[15];
};
constexpr const char* JointNames[] = {"head", "chest", "hips", "shoulder", "elbow", "wrist", "knee", "ankle", "toes"};

Joints JointsOf(const Actor& who)
{
	const BodyBones& b = who.Pose.Bones;
	Joints out{{b.Head.Point({0, 0, 166}), b.Chest.Point({0, 0, 130}), b.Pelvis.Point({0, 0, 95}), b.Shoulder[0], b.Shoulder[1], b.Elbow[0], b.Elbow[1], b.Wrist[0], b.Wrist[1],
		b.Leg[0][1], b.Leg[1][1], b.Leg[0][2], b.Leg[1][2], b.Leg[0][3], b.Leg[1][3]}};
	for (Vec3& p : out.At)
	{
		p = who.Out(p);
	}
	return out;
}
const char* NameOf(int joint) { return JointNames[joint < 3 ? joint : 3 + (joint - 3) / 2]; }

/** Many falls, no two the same. */
void TestManyFalls()
{
	constexpr Zone zones[] = {Zone::Head, Zone::Thorax, Zone::Abdomen, Zone::Thorax, Zone::RightLeg, Zone::Head, Zone::Thorax, Zone::LeftLeg, Zone::Count, Zone::Pelvis};
	constexpr Vec3 ways[] = {{-1, 0, 0}, {-1, 0, 0}, {-1, 0, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {-1, 0, 0}, {0, 0, 0}, {-.7, .7, 0}};
	constexpr double speeds[] = {0, 0, 140, 0, 330, 140, 0, 496, 0, 250};
	constexpr double radius[] = {8.5, 11.0, 11.0, 5.0, 4.0, 3.0, 5.0, 4.0, 2.5};
	const int count = 22 * 10;
	double jump = 0.0, sunk = 0.0, bent = 0.0, longest = 0.0, mean = 0.0, highest = 0.0;
	int late = 0, propped = 0, backs = 0, fronts = 0;
	for (int k = 0; k < count; ++k)
	{
		Actor who(WorldOf(k / 10 % Worlds));
		who.In.YawDeg = k % 3 * 25.0 - 25.0;
		const Vec3 going = RotateAround({k / 10 % Worlds == 4 ? 0.0 : speeds[(k * 7 + k / 10) % 10], 0, 0}, {0, 0, 1}, who.In.YawDeg * DegToRad); // nobody comes out of a wall
		const int frames = 60 + k % 7 * 8;
		who.In.Velocity = going;
		who.In.Position = going * (-frames * Dt);
		who.In.Position.z = who.World.Highest(who.In.Position.x, who.In.Position.y);
		who.In.Aim = Length(going) > 0.0 ? 0.0 : 1.0;
		for (int i = 0; i < frames; ++i)
		{
			who.Step();
		}
		const Zone where = zones[k % 10];
		if (where != Zone::Count)
		{
			who.Body.Hit(where, ways[k % 10], 1.0, where == Zone::Head ? NervesCut::All : NervesCut::None);
		}
		who.In.Conscious = who.In.Alive = false;
		Joints last = JointsOf(who);
		double seconds = 0.0;
		while (!who.Body.AtRest() && seconds < 8.0)
		{
			who.Step();
			seconds += Dt;
			const Joints now = JointsOf(who);
			for (int j = 0; j < 15; ++j)
			{
				// Faster than a sprinter's foot and the fall together nothing moves.
				const double moved = Length(now.At[j] - last.At[j]);
				EXPECT(moved < 30.0);
				if (moved >= 30.0)
				{
					std::printf("  fall %d: the %s moves %.0f cm in a frame after %.2f s\n", k, NameOf(j), moved, seconds);
				}
				jump = std::max(jump, moved);
			}
			last = now;
		}
		mean += seconds / count;
		longest = std::max(longest, seconds);
		late += seconds > 4.5 ? 1 : 0;
		bent = std::max(bent, who.Body.Fell().Overbent());
		double low = 1e9;
		for (int j = 0; j < 15; ++j)
		{
			const NearPlanes near = who.World(last.At[j], 60.0);
			for (int each = 0; each < near.Count; ++each)
			{
				const double free = near.Planes[each].Distance - radius[j < 3 ? j : 3 + (j - 3) / 2];
				EXPECT(free > -5.0);
				if (free <= -5.0)
				{
					std::printf("  fall %d in world %d: the %s lies %.1f cm in something\n", k, k / 10 % Worlds, NameOf(j), -free);
				}
				sunk = std::min(sunk, free);
				low = j < 3 && near.Planes[each].Normal.z > .7 ? std::min(low, near.Planes[each].Distance) : low;
			}
		}
		highest = std::max(highest, low < 1e8 ? low : 0.0);
		const BodyBones& b = who.Pose.Bones;
		propped += b.Chest.Z.z > .8 ? 1 : 0;
		backs += b.Chest.X.z > .6 ? 1 : 0;
		fronts += b.Chest.X.z < -.6 ? 1 : 0;
		// The dead do not move any more.
		for (int i = 0; i < 30; ++i)
		{
			who.Step();
		}
		const Joints after = JointsOf(who);
		for (int j = 0; j < 15; ++j)
		{
			EXPECT(Length(after.At[j] - last.At[j]) < .01);
		}
	}
	std::printf("  %d falls: at rest after %.2f s, the last after %.2f s, %d later than 4.5 s; joints move %.0f cm a frame at most and lie %.1f cm in the floor, %.1f degrees over a limit; the lowest part of a trunk is %.0f cm up at most; %d on the back, %d on the front, %d sit\n",
		count, mean, longest, late, jump, -sunk, bent, highest, backs, fronts, propped);
	EXPECT(mean > 1.6 && mean < 3.4);
	EXPECT(longest < 7.0);
	EXPECT(late <= count / 20);
	EXPECT(bent < 8.0);
	EXPECT(highest < 46.0); // on his knees against a low wall
	EXPECT(propped <= count / 6);
	EXPECT(backs < count * .55 && fronts < count * .55);
}

/** Nothing jumps in the frame in which the legs let go, whatever the gun and the arms were doing. */
void TestStartsWhereHeStood()
{
	double most = 0.0;
	for (const double speed : {0.0, 140.0, 330.0, 496.0})
	{
		for (int k = 0; k < 12; ++k)
		{
			Actor who(WorldOf(0));
			who.In.Velocity = {speed, 0, 0};
			for (int i = 0; i < 60 + 3 * k; ++i)
			{
				who.Step();
			}
			const Joints before = JointsOf(who);
			who.Step();
			const Joints now = JointsOf(who);
			who.In.Conscious = false;
			who.Step();
			const Joints fallen = JointsOf(who);
			for (int j = 0; j < 15; ++j)
			{
				// Goes on as it went, but for what one frame of weight and a grip that opens can change.
				const double off = Length(fallen.At[j] - now.At[j] - (now.At[j] - before.At[j]));
				most = std::max(most, j < 5 || j > 8 ? off : 0.0); // the arms are still on the gun for a tenth of a second, which stops here
			}
		}
	}
	std::printf("  the first frame is %.1f cm off the way that everything went before\n", most);
	EXPECT(most < 5.0);
}

/** The same fall at every frame rate, give or take: the steps inside are always the same. */
void TestFrameRates()
{
	Vec3 hips[3];
	int each = 0;
	for (const double rate : {30.0, 60.0, 144.0})
	{
		Actor who(WorldOf(0));
		RagdollStart start;
		for (int i = 0; i < 60; ++i)
		{
			who.Step();
		}
		start.Now = start.Before = who.Pose.Bones;
		start.Hit = true;
		start.Way = {-1, 0, 0};
		start.Seed = 7;
		Ragdoll doll;
		doll.Begin(start);
		BodyPose pose = who.Pose;
		for (double t = 0.0; t < 1.0; t += 1.0 / rate)
		{
			doll.Update(pose, {}, 1.0 / rate, who.World);
		}
		hips[each++] = doll.PartAt(RagdollPart::Pelvis);
	}
	std::printf("  after a second the hips of 30 and of 144 frames are %.1f and %.1f cm from those of 60\n", Length(hips[0] - hips[1]), Length(hips[2] - hips[1]));
	EXPECT(Length(hips[0] - hips[1]) < 30.0 && Length(hips[2] - hips[1]) < 30.0);
}

/** Whoever dies with a clamped finger keeps the gun in the hand that had it, and each shot throws that arm. */
void TestCrampedHands()
{
	for (const double side : {-1.0, 1.0})
	{
		Actor who(WorldOf(0));
		who.In.Side = side;
		for (int i = 0; i < 90; ++i)
		{
			who.Step();
		}
		who.Body.Hit(Zone::Thorax, {-1, 0, 0}, 1.0);
		who.In.Conscious = false;
		who.In.Grip = true;
		const int fist = side < 0.0 ? 0 : 1;
		double thrown = 0.0, other = 0.0;
		for (int i = 1; i <= 60; ++i)
		{
			Vec3 before[2], after[2];
			for (int each = 0; each < 2; ++each)
			{
				before[each] = who.Body.Fell().SpeedOf(each == 0 ? RagdollPart::LeftHand : RagdollPart::RightHand);
			}
			if (i % 6 == 0)
			{
				who.Body.Kick(2.0);
				for (int each = 0; each < 2; ++each)
				{
					after[each] = who.Body.Fell().SpeedOf(each == 0 ? RagdollPart::LeftHand : RagdollPart::RightHand);
				}
				thrown = std::max(thrown, Length(after[fist] - before[fist]));
				other = std::max(other, Length(after[1 - fist] - before[1 - fist]));
			}
			who.Step();
			EXPECT(who.Pose.Bones.Off[1] == 0.0); // the hand that has the grip, whichever that is
			EXPECT(i < 15 || who.Pose.Bones.Off[0] > .99);
		}
		EXPECT(thrown > 30.0 && other == 0.0);
	}
}

/** Two bones, a wall between them and a man who falls against it: he does not end up in it or behind it. */
void TestWallsHold()
{
	int through = 0;
	for (int k = 0; k < 24; ++k)
	{
		Actor who(WorldOf(3));
		who.In.Velocity = {k % 2 == 0 ? 496.0 : 200.0, 0, 0};
		who.In.Position = {30.0 - 90.0 * who.In.Velocity.x * Dt - k, 0, 0};
		for (int i = 0; i < 80; ++i)
		{
			who.Step();
		}
		who.Body.Hit(k % 3 == 0 ? Zone::Head : Zone::Thorax, {1, 0, 0}, 1.0);
		who.In.Conscious = false;
		for (int i = 0; i < 240; ++i)
		{
			who.Step();
		}
		const Joints rest = JointsOf(who);
		for (const Vec3& joint : rest.At)
		{
			through += joint.x > 47.0 ? 1 : 0;
		}
	}
	EXPECT(through == 0);
}

void TestCost()
{
	std::vector<Actor> crowd;
	for (int i = 0; i < 24; ++i)
	{
		crowd.emplace_back(WorldOf(i % Worlds));
		for (int k = 0; k < 30 + i; ++k)
		{
			crowd.back().Step();
		}
		crowd.back().In.Conscious = false;
	}
	const auto start = std::chrono::steady_clock::now();
	for (int frame = 0; frame < 60; ++frame)
	{
		for (Actor& who : crowd)
		{
			who.Step();
		}
	}
	const double micros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / (60.0 * 24.0);
	std::printf("  %.0f us for each body and frame while it falls\n", micros);
	EXPECT(micros < 400.0); // the aim is 80, the rest is for a busy machine
}
}

int main()
{
	TestManyFalls();
	TestStartsWhereHeStood();
	TestFrameRates();
	TestCrampedHands();
	TestWallsHold();
	TestCost();
	return Report();
}
