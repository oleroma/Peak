// Strides taken over from people: whole at every speed and phase, the left leg like the right one, and what a guard makes of
// them, seen from outside. Feet that stand do not slide, the heel lands first, and whoever runs folds the leg behind him.
#include <cstring>
#include <vector>

#include "Check.h"
#include "Gait.h"

using namespace PeakCore;

namespace
{
constexpr double Dt = 1.0 / 60.0;

/** The place on the floor that a foot stands on, whether it rests on the heel or on the ball. */
Vec3 Stand(const BoneFrame& foot)
{
	const double pivot = foot.X.z < 0.0 ? 15.0 : -5.0;
	return foot.Point({pivot, 0, -8}) - Normalized({foot.X.x, foot.X.y, 0}) * pivot;
}
double Apart(const MotionFrame::Tilt& a, const MotionFrame::Tilt& b) { return std::fabs(a.Yaw - b.Yaw) + std::fabs(a.Bow - b.Bow) + std::fabs(a.Roll - b.Roll); }

/** The numbers alone, from a slow walk to more than a sprint. */
void TestNumbers()
{
	double foot = 0.0, trunk = 0.0;
	for (double speed = 40.0; speed <= 720.0; speed += 20.0)
	{
		const double length = 60.0 + .55 * speed, duty = RecordedStrides::Duty(speed);
		EXPECT(duty > .2 && duty < .65);
		MotionFrame last = RecordedStrides::At(speed, length, 0.0);
		for (int i = 0; i <= 400; ++i)
		{
			const double cycle = i / 200.0;
			const MotionFrame now = RecordedStrides::At(speed, length, cycle), other = MotionFrame::Mirrored(RecordedStrides::At(speed, length, cycle + .5));
			// Half a stride later the other leg does the same.
			EXPECT(Length(now.Neck - other.Neck) < .05);
			EXPECT(Apart(now.Chest, other.Chest) + Apart(now.Hips, other.Hips) + Apart(now.Head, other.Head) < .2);
			for (int side = 0; side < 2; ++side)
			{
				const MotionFrame::Foot &a = now.Feet[side], &b = other.Feet[side], &before = last.Feet[side];
				EXPECT(a.Stands != b.Stands || (Length(a.At - b.At) < 1e-6 && std::fabs(a.Pitch - b.Pitch) < 1e-6)); // rounding decides in the moment of landing
				EXPECT(std::isfinite(a.At.x) && std::fabs(a.At.x) < length && a.At.z >= 0.0 && a.At.z < 60.0);
				EXPECT(a.Stands < .5 || a.At.z == 0.0);
				foot = std::max(foot, Length(a.At - before.At) / length * 200.0);
			}
			trunk = std::max(trunk, Length(now.Neck - last.Neck));
			last = now;
		}
		// A little faster is a little different, no more.
		const MotionFrame slower = RecordedStrides::At(speed, length, .3), faster = RecordedStrides::At(speed + 1.0, length, .3);
		EXPECT(Length(slower.Feet[0].At - faster.Feet[0].At) < 1.0 && Length(slower.Neck - faster.Neck) < .5);
	}
	std::printf("  the foot goes at most %.1f times as far as the body while it is in the air, the neck %.2f cm in a 200th of a stride\n", foot, trunk);
	EXPECT(foot < 4.5);
	EXPECT(trunk < 1.0);
}

/** A guard who walks and runs straight ahead. */
void TestGuard()
{
	for (const double speed : {100.0, 140.0, 200.0, 330.0, 496.0, 620.0})
	{
		Gait body;
		BodyPose pose;
		GaitInput in;
		in.Hold = in.Shouldered = 1.0;
		in.Carry = speed > 250.0 ? 1.0 : 0.0;
		in.Velocity = {speed, 0, 0};
		bool stood[2] = {};
		Vec3 from[2];
		double slide = 0.0, heel = 1e9, folds = 180.0, low = 1e9, high = -1e9, behind = 0.0, ahead = 0.0, sunk = 0.0;
		int steps = 0, flying = 0, frames = 0;
		for (int i = 0; i < 600; ++i)
		{
			in.Position += in.Velocity * Dt;
			body.Update(pose, in, Dt, [](double, double, double) { return GroundPoint{}; });
			const BodyBones& b = pose.Bones;
			for (int side = 0; side < 2; ++side)
			{
				const bool stands = body.FootPlanted(side);
				const Vec3 at = Stand(b.Foot[side]) + in.Position, thigh = b.Leg[side][0] - b.Leg[side][1], shin = b.Leg[side][2] - b.Leg[side][1];
				if (i > 150)
				{
					if (stands && !stood[side])
					{
						++steps;
						heel = std::min(heel, std::asin(Clamp(b.Foot[side].X.z, -1.0, 1.0)) * RadToDeg);
						ahead = std::max(ahead, b.Leg[side][2].x - b.Pelvis.Origin.x);
					}
					if (stands && stood[side])
					{
						slide = std::max(slide, Length(at - from[side]));
					}
					behind = std::max(behind, stands ? b.Pelvis.Origin.x - b.Leg[side][2].x : 0.0);
					folds = std::min(folds, std::acos(Clamp(Dot(Normalized(thigh), Normalized(shin)), -1.0, 1.0)) * RadToDeg);
					sunk = std::max(sunk, -b.Leg[side][3].z);
				}
				from[side] = stands && !stood[side] ? at : from[side];
				stood[side] = stands;
			}
			if (i > 150)
			{
				const double head = b.Head.Point({8, 0, 165}).z;
				low = std::min(low, head);
				high = std::max(high, head);
				flying += !stood[0] && !stood[1] ? 1 : 0;
				++frames;
			}
		}
		const double minute = steps / (frames * Dt) * 60.0, flight = 100.0 * flying / frames;
		std::printf("  %.0f cm/s: %.0f steps a minute, %.0f %% of the time in the air, a foot lands %.0f cm ahead of the hips with the toes %.0f degrees up, leaves %.0f cm behind and slides %.1f; the knee folds to %.0f degrees, the head goes %.1f cm up and down\n",
			speed, minute, flight, ahead, heel, behind, slide, folds, high - low);
		const bool runs = speed > 300.0;
		EXPECT(slide < 3.0); // of a leg stretched out behind, which comes off the floor a little early
		EXPECT(heel > 3.0);
		EXPECT(runs ? minute > 150.0 && minute < 210.0 : minute > 80.0 && minute < 145.0); // so do soldiers with a load
		EXPECT(runs ? flight > 15.0 && flight < 60.0 : flight < 1.0);
		EXPECT(runs ? folds < 100.0 : folds < 135.0);
		EXPECT(high - low > 2.0 && high - low < 9.0);
		EXPECT(ahead < 50.0 && behind > 25.0);
		EXPECT(sunk < .5);
	}
}

/** The player's own legs, which nobody sees from outside, and people who go aside or low are left to the rules. */
void TestWhom()
{
	for (int who = 0; who < 4; ++who)
	{
		Gait body, plain;
		BodyPose pose, simple;
		GaitInput in;
		in.Hold = 1.0;
		in.Shouldered = who == 0 ? 0.0 : 1.0;
		in.Velocity = who == 1 ? Vec3{0, 200, 0} : who == 2 ? Vec3{-150, 0, 0} : Vec3{200, 0, 0};
		pose.Lean.Posture.Crouch = who == 3 ? 1.0 : 0.0;
		for (int i = 0; i < 240; ++i)
		{
			in.Position += in.Velocity * Dt;
			body.Update(pose, in, Dt, [](double, double, double) { return GroundPoint{}; });
			EXPECT(Length(pose.Sway) == 0.0 && pose.TurnedDeg == 0.0);
		}
	}
}

/** The file that holds whole clips: read as it was written, and refused if it is something else. */
void TestBank()
{
	std::vector<uint8_t> bytes;
	const auto put = [&bytes](const void* from, size_t size)
	{
		const uint8_t* start = static_cast<const uint8_t*>(from);
		bytes.insert(bytes.end(), start, start + size);
	};
	const int32_t counts[] = {1, 2, 58}, clip[] = {0, 2, 1};
	const float rate = 30.0f;
	char name[32] = "walk";
	put("PKM1", 4);
	put(counts, sizeof(counts));
	put(&rate, sizeof(rate));
	put(name, sizeof(name));
	put(clip, sizeof(clip));
	for (int i = 0; i < 2 * 58; ++i)
	{
		const float number = i < 58 ? 1.0f : 3.0f;
		put(&number, sizeof(number));
	}
	MotionBank bank;
	EXPECT(bank.Read(bytes.data(), bytes.size()));
	const MotionBank::Clip* walk = bank.Find("walk");
	EXPECT(walk && walk->Count == 2 && walk->Is == MotionBank::Kind::Carry && !bank.Find("run"));
	if (walk)
	{
		EXPECT_NEAR(bank.At(*walk, .5).Neck.x, 2.0, 1e-6);
		EXPECT_NEAR(bank.At(*walk, 99.0).Chest.Yaw, 3.0, 1e-6);
		EXPECT_NEAR(bank.At(*walk, 0.0).Going.x, 30.0, 1e-6);
	}
	EXPECT(!bank.Read(bytes.data(), bytes.size() - 4));
	bytes[0] = 'X';
	EXPECT(!bank.Read(bytes.data(), bytes.size()));
	EXPECT(!bank.Read(bytes.data(), 3));
}
}

int main()
{
	TestNumbers();
	TestGuard();
	TestWhom();
	TestBank();
	return Report();
}
