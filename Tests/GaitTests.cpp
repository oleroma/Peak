// How bodies move: feet that hold their place, joints that stay within their limits, the same steps at any frame rate,
// and falls that come to rest on the floor.
#include <chrono>
#include <vector>

#include "BodyModels.h"
#include "Check.h"
#include "Gait.h"
#include "HandSwap.h"
#include "Motion.h"
#include "RunCarry.h"

using namespace PeakCore;

namespace
{
struct Walker
{
	Gait Body;
	BodyPose Pose;
	GaitInput In;
	Vec3 Going;
	double Turning = 0.0, Slope = 0.0, Tread = 0.0;

	GroundPoint Floor(double x) const
	{
		if (Tread > 0.0)
		{
			return {std::floor(x / 28.0) * Tread, {0, 0, 1}};
		}
		return {x * Slope, Normalized({-Slope, 0, 1})};
	}
	void Step(double dt)
	{
		const Vec3 change = Going - In.Velocity;
		In.Velocity += change * std::min(1700.0 * dt / std::max(Length(change), 1e-9), 1.0);
		if (!In.Conscious)
		{
			In.Velocity = {};
		}
		In.YawDeg += Turning * dt;
		In.Position += In.Velocity * dt;
		In.Position.z = Floor(In.Position.x).Z;
		Body.Update(Pose, In, dt, [this](double x, double, double) { return Floor(x); });
	}
	Vec3 World(const Vec3& p) const { return In.Position + RotateAround(p, {0, 0, 1}, In.YawDeg * DegToRad); }
};

struct Case
{
	Vec3 Velocity;
	double Crouch, Hold, Limp, Slope, Tread;
};
const std::vector<Case> Cases = {{{}, 0, 0, 0, 0, 0}, {{120, 0, 0}, 0, 0, 0, 0, 0}, {{330, 0, 0}, 0, 1, 0, 0, 0}, {{620, 0, 0}, 0, 0, 0, 0, 0}, {{-245, 0, 0}, 0, 1, 0, 0, 0},
	{{0, 330, 0}, 0, 1, 0, 0, 0}, {{0, -330, 0}, 0, 1, 0, 0, 0}, {{233, -233, 0}, 0, 1, 0, 0, 0}, {{-170, 170, 0}, 0, 1, 0, 0, 0}, {{150, 0, 0}, 1, 1, 0, 0, 0}, {{}, 1, 1, 0, 0, 0},
	{{130, 0, 0}, 0, 0, .9, 0, 0}, {{200, 0, 0}, 0, 1, 0, .3, 0}, {{-200, 0, 0}, 0, 1, 0, .3, 0}, {{150, 0, 0}, 0, 1, 0, 0, 17}, {{-150, 0, 0}, 0, 1, 0, 0, 17}};

Walker Make(const Case& c)
{
	Walker w;
	w.Going = c.Velocity;
	w.Pose.Lean.Posture.Crouch = c.Crouch;
	w.In.Hold = c.Hold;
	w.In.Limp = c.Limp;
	w.In.LimpSide = 1;
	w.Slope = c.Slope;
	w.Tread = c.Tread;
	return w;
}

double KneeDeg(const BodyBones& b, int side)
{
	return 180.0 - std::acos(Clamp(Dot(Normalized(b.Leg[side][0] - b.Leg[side][1]), Normalized(b.Leg[side][2] - b.Leg[side][1])), -1.0, 1.0)) * RadToDeg;
}

/** Walks every case, starts and stops included, and looks at each frame. */
void TestSteps()
{
	for (const Case& c : Cases)
	{
		Walker w = Make(c);
		constexpr double Dt = 1.0 / 120.0;
		double slid = 0.0, longest = 0.0, popped = 0.0, under = 0.0, jump = 0.0, air = 0.0, off = 0.0;
		Vec3 lastFoot[2], lastHead, lastKnee[2];
		double lastBend[2] = {};
		bool planted[2] = {};
		int landings = 0;
		for (int frame = 0; frame < 720; ++frame)
		{
			if (frame == 540)
			{
				w.Going = {};
			}
			w.Step(Dt);
			const BodyBones& b = w.Pose.Bones;
			for (int i = 0; i < 2; ++i)
			{
				const Vec3 foot = w.Body.FootAt(i);
				if (planted[i] && w.Body.FootPlanted(i))
				{
					slid = std::max(slid, Length(foot - lastFoot[i]));
				}
				planted[i] = w.Body.FootPlanted(i);
				lastFoot[i] = foot;
				landings += w.Body.Footfall(i) > 0.0 ? 1 : 0;
				const double bend = KneeDeg(b, i);
				const Vec3 knee = w.World(b.Leg[i][1]);
				if (frame > 1)
				{
					popped = std::max(popped, std::fabs(bend - lastBend[i]));
					jump = std::max(jump, Length(knee - lastKnee[i]) - Length(w.In.Velocity) * Dt);
				}
				lastBend[i] = bend;
				lastKnee[i] = knee;
				longest = std::max(longest, (Length(b.Leg[i][0] - b.Leg[i][1]) + Length(b.Leg[i][1] - b.Leg[i][2])) / 84.3);
				const Vec3 toes = w.World(b.Leg[i][3]);
				under = std::max(under, w.Floor(toes.x).Z - toes.z);
			}
			const Vec3 head = b.Head.Point({0, 0, 165});
			if (frame > 1)
			{
				air = std::max(air, Length(w.World(head) - lastHead) - Length(w.In.Velocity) * Dt);
			}
			lastHead = w.World(head);
			off = std::max(off, Length(head - w.Pose.AimPoint({0, 0, 165})));
		}
		std::printf("  v %4.0f %4.0f crouch %.0f: slid %.3f, leg %.3f, knee %.1f deg and %.1f cm a frame, head %.2f and %.1f off, toes %.1f under, %d steps\n", c.Velocity.x, c.Velocity.y, c.Crouch, slid, longest, popped, jump, air, off, under, landings);
		EXPECT(slid < .05);
		EXPECT(off < (c.Tread > 0.0 ? 33.0 : 16.0)); // the head is where the eye is: whoever is seen can also see
		EXPECT(longest < (c.Tread > 0.0 || c.Slope > 0.0 ? 1.20 : 1.11));
		EXPECT(popped < 20.0); // a sprinter's knee turns by 1000 to 2000 degrees a second
		EXPECT(jump < 10.5);
		EXPECT(air < 2.0);
		EXPECT(c.Tread > 0.0 || under < 10.0);
		EXPECT(Length(c.Velocity) > 0.0 ? landings >= 8 : landings <= 1);
	}
}

/** Cover that hides the drawn and hit head hides the view: with a gun the eyes of the body are where the player looks from. */
void TestEyes()
{
	double still = 0.0, stepping = 0.0, sideways = 0.0, longest = 0.0, slid = 0.0, bounce = 0.0;
	double straightest = 180.0;
	for (const double speed : {0.0, 60.0, 150.0, 330.0})
	{
		for (int way = 0; way < (speed > 0.0 ? 8 : 1); ++way)
		{
			for (const double crouch : {0.0, 1.0})
			{
				for (int k = 0; k < 10; ++k)
				{
					Walker w;
					w.In.Hold = 1;
					w.In.Aim = k % 2;
					w.In.Stature = k % 3 - 2.0; // a crowd differs in height, their guns do not
					w.Pose.Lean.AngleDeg = -32.0 + 16.0 * (k / 2);
					w.Pose.Lean.Posture.Crouch = crouch;
					const Vec3 along{std::cos(way * Pi / 4), std::sin(way * Pi / 4), 0};
					const Vec3 eye = w.Pose.EyePoint();
					Vec3 last[2];
					bool planted[2] = {};
					for (int i = 0; i < 480; ++i)
					{
						constexpr double Dt = 1.0 / 120.0;
						w.Going = i < 360 ? along * speed : Vec3{}; // a stop is a step as well
						// The stride of Motion.h, which the game always gives.
						const double now = Length(w.In.Velocity);
						w.In.StrideCm = (75.0 + .47 * now) * Lerp(1.0, .75, crouch);
						w.In.StridePhase = std::fmod(w.In.StridePhase + 2.0 * Pi * now * Dt / w.In.StrideCm, 2.0 * Pi);
						w.Step(Dt);
						const BodyBones& b = w.Pose.Bones;
						const Vec3 off = b.Head.Point({8, 0, 165}) - w.Pose.EyePoint();
						(speed > 0.0 ? stepping : still) = std::max(speed > 0.0 ? stepping : still, std::fabs(off.z));
						sideways = std::max(sideways, std::fabs(off.y));
						bounce = std::max(bounce, Length(w.Pose.EyePoint() - eye));
						for (int side = 0; side < 2; ++side)
						{
							if (planted[side] && w.Body.FootPlanted(side))
							{
								slid = std::max(slid, Length(w.Body.FootAt(side) - last[side]));
							}
							planted[side] = w.Body.FootPlanted(side);
							last[side] = w.Body.FootAt(side);
							if (i >= 120 && i < 360)
							{
								straightest = std::min(straightest, KneeDeg(b, side));
								longest = std::max(longest, (Length(b.Leg[side][0] - b.Leg[side][1]) + Length(b.Leg[side][1] - b.Leg[side][2])) / 84.3);
							}
						}
					}
				}
			}
		}
	}
	std::printf("  eyes: %.1f cm off standing, %.1f stepping, %.1f sideways; knees never under %.0f deg, legs %.3f\n", still, stepping, sideways, straightest, longest);
	EXPECT(still < 2.3);
	EXPECT(stepping < 4.0);
	EXPECT(sideways < 1.0);
	EXPECT(straightest > 8.0);
	EXPECT(longest < 1.12); // with a gun they are 2.4 cm longer, and up to 5.8 to lean over the right foot
	EXPECT(slid < .05);
	EXPECT(bounce < 1e-9); // the steps stay in the body, the view and the aim do not feel them
}

/** Stops, turns round and changes to the side with the legs of Motion.h: feet that stay where they land, bones that keep their length. */
void TestStops()
{
	struct Way
	{
		const char* Name;
		Vec3 Before, After;
		double Turn; // degrees within 0.4 s
	};
	const Way ways[] = {{"sprint, stop", {600, 0, 0}, {}, 0}, {"sprint, turn round", {600, 0, 0}, {-600, 0, 0}, 180}, {"jog, aside", {330, 0, 0}, {0, 281, 0}, 0},
		{"aside, other way", {0, -281, 0}, {0, 281, 0}, 0}, {"jog, stop", {330, 0, 0}, {}, 0}};
	for (const Way& way : ways)
	{
		double slid = 0.0, longest = 0.0, shortest = 1e9, waist = 0.0, ready = 0.0, knees = 0.0, trunk = 0.0, bow = 90.0, hips = 1e9, plantAhead = 0.0, below = 0.0;
		int most = 0;
		for (int phase = 0; phase < 20; ++phase)
		{
			constexpr double Dt = 1.0 / 120.0;
			const double at = 1.5 + phase * .03;
			Walker w;
			LegDrive legs;
			RunCarry carry;
			w.In.Hold = 1;
			Vec3 landed[2], last[4];
			double stood[2] = {};
			int steps = 0;
			for (int i = 0; i * Dt < at + 1.4; ++i)
			{
				const double since = i * Dt - at;
				const bool up = since >= 0.0 && Length(way.After) < 1.0;
				w.In.Velocity = legs.Update(w.In.Velocity, since < 0.0 ? way.Before : way.After, 3.5, Dt);
				const double speed = Length(w.In.Velocity);
				w.In.YawDeg = way.Turn * Clamp(since / .4, 0.0, 1.0);
				w.In.Position += w.In.Velocity * Dt;
				w.In.StrideCm = Pace::StrideCm(speed, 0.0);
				w.In.StridePhase = std::fmod(w.In.StridePhase + 2.0 * Pi * speed * Dt / w.In.StrideCm, 2.0 * Pi);
				carry.Update(CarriesAcross(up ? GunWish::Used : GunWish::Ready, speed, w.Body.Brakes(), carry.Share() > .5), w.Body.Phase(), speed, Dt);
				w.In.Carry = carry.Share();
				w.Body.Update(w.Pose, w.In, Dt, [](double, double, double) { return GroundPoint{}; });
				const BodyBones& b = w.Pose.Bones;
				const Vec3 now[] = {b.Leg[0][1], b.Leg[1][1], b.Chest.Point({0, 0, 125}), b.Pelvis.Point({0, 0, 92})};
				for (int k = 0; k < 4 && since > -.1; ++k)
				{
					double& fast = k < 2 ? knees : trunk;
					fast = std::max(fast, Length(now[k] - last[k]) / Dt);
				}
				std::copy(now, now + 4, last);
				for (int side = 0; side < 2; ++side)
				{
					const Vec3 toes = w.World(b.Leg[side][3]);
					// As drawn: once the sole is flat, the toes stay where they are until the heel is up.
					stood[side] = w.Body.FootPlanted(side) ? stood[side] + Dt : 0.0;
					if (w.Body.Footfall(side) > 0.0)
					{
						steps += since > 0.0 && since < .7 ? 1 : 0;
						plantAhead = since > 0.0 && since < .3 ? std::max(plantAhead, w.Body.FootAt(side).x - w.In.Position.x) : plantAhead;
					}
					if (stood[side] < .06)
					{
						landed[side] = toes;
					}
					else if (since > 0.0 && b.Leg[side][2].z < 13.0)
					{
						slid = std::max(slid, std::hypot(toes.x - landed[side].x, toes.y - landed[side].y));
					}
					below = std::max(below, -toes.z);
					if (since > 0.0)
					{
						longest = std::max({longest, Length(b.Leg[side][0] - b.Leg[side][1]) / 42.1, Length(b.Leg[side][1] - b.Leg[side][2]) / 42.2});
						shortest = std::min({shortest, Length(b.Leg[side][0] - b.Leg[side][1]) / 42.1, Length(b.Leg[side][1] - b.Leg[side][2]) / 42.2});
					}
				}
				const double gap = Length(b.Pelvis.Point({-1.5, 0, 106}) - b.Chest.Point({-1.5, 0, 106}));
				waist = since > 0.0 ? std::max(waist, gap) : waist;
				ready = gap;
				if (since > 0.0 && since < .4)
				{
					bow = std::min(bow, std::asin(b.Chest.Z.x) * RadToDeg);
					hips = std::min(hips, b.Leg[0][0].z);
				}
			}
			most = std::max(most, steps);
		}
		std::printf("  %s: feet slid %.2f cm, bones %.3f to %.3f long, waist gives %.1f cm (%.1f at the end), knees %.0f and trunk %.0f cm/s, bows %.0f deg, hips down to %.0f, foot %.0f cm ahead, %d steps\n",
			way.Name, slid, shortest, longest, waist, ready, knees, trunk, bow, hips, plantAhead, most);
		const bool aside = &way == &ways[3]; // the quickest reversal there is, out of cover and back
		EXPECT(slid < (aside ? 3.0 : 2.0));
		EXPECT(below < 1.0);
		EXPECT(shortest > .99 && longest < 1.075);
		EXPECT(waist < 13.0);
		EXPECT(knees < (aside ? 1100.0 : 1000.0)); // against the body, a sprinter's reach 700
		EXPECT(trunk < 340.0);
		EXPECT(most <= 6);
		if (&way == &ways[0])
		{
			EXPECT(waist < ready + 1.0); // no more than in the stance he ends in
			EXPECT(bow < -8.0);
			EXPECT(hips < 82.0);
			EXPECT(plantAhead > 38.0);
		}
	}
}

/** Thirty frames a second or two hundred: the same body in the same place. */
void TestFrameRates()
{
	for (const Case& c : Cases)
	{
		if (c.Tread > 0.0)
		{
			continue; // a hair earlier or later is another step of the stairs
		}
		std::vector<BodyBones> seen;
		for (const int rate : {30, 60, 180})
		{
			Walker w = Make(c);
			w.In.Velocity = w.Going;
			for (int i = 0; i < rate * 3; ++i)
			{
				w.Step(1.0 / rate);
			}
			seen.push_back(w.Pose.Bones);
		}
		for (size_t i = 1; i < seen.size(); ++i)
		{
			EXPECT(Length(seen[i].Chest.Point({0, 0, 140}) - seen[0].Chest.Point({0, 0, 140})) < 2.5);
			for (int side = 0; side < 2; ++side)
			{
				const double apart = Length(seen[i].Leg[side][2] - seen[0].Leg[side][2]);
				EXPECT(apart < (Length(c.Velocity) > 500.0 ? 14.0 : 9.0));
				if (apart > 9.0)
				{
					std::printf("  v %.0f %.0f: ankle %.1f cm apart\n", c.Velocity.x, c.Velocity.y, apart);
				}
			}
		}
	}
}

void TestTurning()
{
	Walker w;
	w.In.Hold = 1;
	int steps = 0;
	for (int i = 0; i < 240; ++i)
	{
		w.Turning = i < 60 ? 180.0 : 0.0;
		w.Step(1.0 / 120.0);
		steps += (w.Body.Footfall(0) > 0.0 ? 1 : 0) + (w.Body.Footfall(1) > 0.0 ? 1 : 0);
	}
	EXPECT(steps >= 2 && steps <= 6);
	// In the end both feet stand under a body that looks the other way.
	EXPECT(std::fabs(w.Pose.Bones.Foot[0].X.y) < .4 && w.Pose.Bones.Foot[0].X.x > .8);
	EXPECT(w.Pose.Bones.Leg[0][2].y < -5.0 && w.Pose.Bones.Leg[1][2].y > 5.0);
}

/** The head and the gun lead. The feet follow after about 50 degrees, at any speed, and once the turn has stopped. */
void TestFirstStep()
{
	for (const double speed : {60.0, 120.0, 240.0})
	{
		Walker w;
		w.In.Hold = 1;
		w.Step(1.0 / 120.0);
		const double from = w.In.YawDeg;
		w.Turning = speed;
		while (w.Body.FootPlanted(0) && w.Body.FootPlanted(1) && w.In.YawDeg - from < 180.0)
		{
			w.Step(1.0 / 120.0);
		}
		EXPECT(w.In.YawDeg - from > 42.0 && w.In.YawDeg - from < 65.0);
	}
}

void TestFalls()
{
	double furthest = 0.0, highest = 0.0, slowest = 0.0;
	int upright = 0, raised = 0, folded = 0, wrung = 0, plain = 0;
	for (int k = 0; k < 60; ++k)
	{
		Walker w = Make(Cases[static_cast<size_t>(k) % Cases.size()]);
		for (int i = 0; i < 100 + 7 * k; ++i)
		{
			w.Step(1.0 / 60.0);
		}
		const Vec3 before = w.World(w.Pose.Bones.Chest.Point({0, 0, 130}));
		w.Body.Hit(static_cast<Zone>(k % static_cast<int>(Zone::Count)), {std::cos(k * 1.3), std::sin(k * 1.3), 0}, 1.0);
		w.In.Conscious = false;
		double seconds = 0.0;
		Vec3 last = before, downAt = before;
		while (!w.Body.AtRest() && seconds < 8.0)
		{
			w.Step(1.0 / 60.0);
			seconds += 1.0 / 60.0;
			const Vec3 now = w.World(w.Pose.Bones.Chest.Point({0, 0, 130}));
			EXPECT(Length(now - last) < 22.0); // falls, and never jumps
			last = now;
			if (seconds < (w.Slope > 0.0 || Length(w.Going) > 100.0 ? 2.1 : 1.6)) // a collapse takes about a second, and somebody on his way goes on
			{
				downAt = now;
			}
		}
		// A floor holds what lies on it. The pull of the joints once made bodies crawl and spin across the room.
		EXPECT(std::hypot(last.x - downAt.x, last.y - downAt.y) < (w.Tread > 0.0 ? 90.0 : 45.0)); // down a stair he goes on for longer
		slowest = std::max(slowest, seconds);
		if (seconds > 5.0 || std::hypot(last.x - before.x, last.y - before.y) > 450.0)
		{
			std::printf("  fall %d: %.1f s, %.0f cm\n", k, seconds, std::hypot(last.x - before.x, last.y - before.y));
		}
		const BodyBones& b = w.Pose.Bones;
		furthest = std::max(furthest, std::hypot(last.x - before.x, last.y - before.y));
		const double head = w.World(b.Head.Point({0, 0, 166})).z - w.Floor(w.World(b.Head.Point({0, 0, 166})).x).Z;
		highest = std::max(highest, head);
		double limb = 0.0;
		for (int i = 0; i < 2; ++i)
		{
			for (const Vec3& end : {b.Leg[i][2], b.Wrist[i]})
			{
				limb = std::max(limb, w.World(end).z - w.Floor(w.World(end).x).Z);
			}
		}
		raised += limb > 32.0 ? 1 : 0;
		upright += head > 45.0 ? 1 : 0;
		const Vec3 along = Normalized(b.Chest.Z + b.Pelvis.Z);
		wrung += std::fabs(std::atan2(Dot(Cross(b.Pelvis.Y, b.Chest.Y), along), Dot(b.Pelvis.Y, b.Chest.Y))) > 1.15 ? 1 : 0;
		const auto straight = [&](int i) { return Length(b.Leg[i][2] - b.Leg[i][0]) > 79.0; };
		plain += b.Chest.X.z > .6 && straight(0) && straight(1) ? 1 : 0;
		EXPECT(b.Limp == 1.0);
		for (int i = 0; i < 2; ++i)
		{
			EXPECT_NEAR(Length(b.Leg[i][0] - b.Leg[i][1]), 42.1, 2.0);
			EXPECT_NEAR(Length(b.Shoulder[i] - b.Elbow[i]), 26.0, 2.0);
			const Vec3 thigh = Normalized(b.Leg[i][1] - b.Leg[i][0]);
			folded += Dot(thigh, b.Pelvis.Z) > .6 || Dot(thigh, b.Pelvis.X) < -.5 ? 1 : 0;
			const Vec3 knee = w.World(b.Leg[i][1]), toes = w.World(b.Leg[i][3]);
			EXPECT(knee.z > w.Floor(knee.x).Z - (w.Tread > 0.0 ? 40.0 : 3.0));
			EXPECT(toes.z > w.Floor(toes.x).Z - (w.Tread > 0.0 ? 40.0 : 3.0));
		}
		// The arms have let go: a body that was holding a gun does not keep its elbows bent around it.
		HoldGun(w.Pose, {});
		EXPECT(HandShapeOf({}, true) == HandShape::Relaxed);
	}
	std::printf("  falls: %.0f cm at most, heads up to %.0f cm above the floor, %d propped up, %d with a limb in the air, %d wrung, %d folded, %d flat on the back, at rest after %.1f s\n", furthest, highest, upright, raised, wrung, folded, plain, slowest);
	EXPECT(furthest < 600.0); // a sprinter
	EXPECT(upright <= 4);
	EXPECT(raised <= 8); // compilers differ by one or two
	EXPECT(wrung <= 6); // the hips turned right away from the shoulders
	EXPECT(folded <= 2); // a thigh beside the ribs or bent far back tears the skin at the hip
	EXPECT(plain <= 15); // not everybody lies there like on a stretcher
	EXPECT(slowest < 6.7);
}

/** What is drawn can be hit, also where the arms follow a gun. */
void TestHitsWhatIsSeen()
{
	for (const Case& c : Cases)
	{
		for (int w = 0; w < static_cast<int>(WeaponId::Count); ++w)
		{
			Walker walker = Make(c);
			for (int i = 0; i < 130; ++i)
			{
				walker.Step(1.0 / 60.0);
			}
			BodyPose& pose = walker.Pose;
			GunHold hold;
			hold.Id = static_cast<WeaponId>(w);
			hold.Firmness = c.Hold;
			hold.Gun.Origin = pose.EyePoint() + Vec3{30, 5, -14};
			HoldGun(pose, hold);
			const BodyPlacements places = PlaceBody(pose, hold);
			const auto zones = BodyZones(pose);
			for (int i = 0; i < static_cast<int>(BodyPiece::Count); ++i)
			{
				const BodyPiece piece = static_cast<BodyPiece>(i);
				const bool hand = piece == BodyPiece::LeftHand || piece == BodyPiece::RightHand, foot = piece == BodyPiece::LeftFoot || piece == BodyPiece::RightFoot;
				const ShapeMesh mesh = MakeBodyModel(piece, Attire::Guest, hand ? HandShapeOf(hold, piece == BodyPiece::LeftHand) : HandShape::Relaxed);
				double furthest = -1e9;
				for (const ShapeVertex& v : mesh.Vertices)
				{
					const BodyPlacement& place = places.Of(piece);
					const Vec3 p = place.At.Point({v.At.x, v.At.y, v.At.z * place.Length});
					double least = 1e9;
					for (const auto& zone : zones)
					{
						const Vec3 axis = zone.B - zone.A;
						least = std::min(least, Length(p - zone.A - axis * Clamp(Dot(p - zone.A, axis) / Dot(axis, axis), 0.0, 1.0)) - zone.Radius);
					}
					furthest = std::max(furthest, least);
				}
				const double allowed = hand ? 11.0 : foot ? 7.0 : 6.0;
				EXPECT(furthest < allowed);
				if (furthest >= allowed)
				{
					std::printf("  piece %d reaches %.1f cm out, gun %d, v %.0f %.0f, crouch %.0f\n", i, furthest, w, c.Velocity.x, c.Velocity.y, c.Crouch);
				}
			}
			// A shot at the middle of a drawn forearm hits that arm.
			for (int side = 0; side < 2; ++side)
			{
				const Vec3 middle = (pose.Bones.Elbow[side] + pose.Bones.Wrist[side]) * .5, from = middle + Vec3{0, side == 0 ? -200.0 : 200.0, 0};
				const TissueTrack track = TraceBody(pose, from, Normalized(middle - from), 400, GetWeapon(WeaponId::M4A1).Round, 900);
				EXPECT(track.Hit && track.EntryZone == (side == 0 ? Zone::LeftArm : Zone::RightArm));
			}
		}
	}
}

void TestReactions()
{
	// A hit moves the chest away and it comes back; the aim is not touched.
	Walker w;
	w.In.Hold = 1;
	for (int i = 0; i < 120; ++i)
	{
		w.Step(1.0 / 60.0);
	}
	const double still = w.Pose.Bones.Chest.X.z;
	const Vec3 eye = w.Pose.EyePoint();
	w.Body.Hit(Zone::Thorax, {-1, 0, 0}, 1.0);
	double most = 0.0;
	for (int i = 0; i < 120; ++i)
	{
		w.Step(1.0 / 60.0);
		most = std::max(most, w.Pose.Bones.Chest.X.z - still);
		EXPECT(Length(w.Pose.EyePoint() - eye) < 1e-9);
	}
	EXPECT(most > .12);
	EXPECT_NEAR(w.Pose.Bones.Chest.X.z, still, .03);
	// Coming round after a blackout, the body gets back on its feet without a jump.
	w.In.Conscious = false;
	for (int i = 0; i < 180; ++i)
	{
		w.Step(1.0 / 60.0);
	}
	w.In.Conscious = true;
	Vec3 last = w.Pose.Bones.Head.Point({0, 0, 165});
	for (int i = 0; i < 90; ++i)
	{
		w.Step(1.0 / 60.0);
		const Vec3 now = w.Pose.Bones.Head.Point({0, 0, 165});
		EXPECT(Length(now - last) < 9.0);
		last = now;
	}
	EXPECT(last.z > 155.0 && w.Pose.Bones.Limp == 0.0);
	// Sitting with a shot leg: on the floor, not in it.
	w.Pose.Lean.Posture.Down = 1;
	w.In.Limp = w.In.LimpSide = 1;
	w.Step(1.0 / 60.0);
	for (const auto& part : BodyZones(w.Pose))
	{
		EXPECT(std::min(part.A.z, part.B.z) > 1.0);
	}
}

/** Falls take the time that weight needs, end on the floor, and tell the living from the dead. */
void TestCollapse()
{
	const auto low = [](const BodyPose& pose)
	{
		double least = 1e9;
		for (const auto& part : BodyZones(pose))
		{
			least = std::min(least, std::min(part.A.z, part.B.z) - part.Radius);
		}
		return least;
	};
	double soonest = 1e9, latest = 0.0, mean = 0.0, deepest = 0.0, floating = 0.0, jump = 0.0, whip = 0.0;
	int falls = 0;
	for (const Zone where : {Zone::Thorax, Zone::Head, Zone::Abdomen})
	{
		for (int k = 0; k < 48; ++k)
		{
			Walker w = Make(k % 4 == 1 ? Case{{500, 0, 0}, 0, 1, 0, 0, 0} : k % 4 == 2 ? Case{{140, 0, 0}, 0, 1, 0, 0, 0} : Case{{}, 0, 1, 0, 0, 0});
			for (int i = 0; i < 80 + 7 * k; ++i)
			{
				w.Step(1.0 / 60.0);
			}
			w.Body.Hit(where, {std::cos(k * 1.3), std::sin(k * 1.3), 0}, 1.0);
			w.In.Conscious = w.In.Alive = false;
			const double hips = w.Pose.Bones.Pelvis.Point({0, 0, 95}).z, chest = w.Pose.Bones.Chest.Point({0, 0, 130}).z;
			double down = 0.0;
			BodyBones last = w.Pose.Bones;
			for (int i = 1; i <= 300; ++i)
			{
				const double t = i / 60.0;
				w.In.Grip = where == Zone::Thorax && k % 2 == 0 && t < .9;
				if (w.In.Grip && i % 5 == 0)
				{
					w.Body.Kick(2.0);
				}
				w.Step(1.0 / 60.0);
				const BodyBones& b = w.Pose.Bones;
				// Gravity and the little that a stride or the bullet had downwards.
				const double free = 490.5 * t * t + 70.0 * t + 3.0;
				EXPECT(b.Pelvis.Point({0, 0, 95}).z > hips - free);
				EXPECT(b.Chest.Point({0, 0, 130}).z > chest - free);
				down = down <= 0.0 && b.Chest.Point({0, 0, 130}).z < 36.0 ? t : down;
				for (int s = 0; s < 2; ++s)
				{
					jump = std::max({jump, Length(b.Leg[s][1] - last.Leg[s][1]), Length(b.Leg[s][2] - last.Leg[s][2]), Length(b.FreeElbow[s] - last.FreeElbow[s]), Length(b.Shoulder[s] - last.Shoulder[s])});
					whip = std::max(whip, t > .4 ? b.Leg[s][2].z - std::max(b.Leg[s][0].z, 10.0) : 0.0);
				}
				last = b;
			}
			// A runner pitches forward over legs that stay behind, and nothing slows a man down who was hit in the head: a stone takes .44.
			EXPECT(down > (k % 4 == 1 ? .41 : where == Zone::Head ? .44 : .5) && down < 1.6);
			soonest = std::min(soonest, down);
			latest = std::max(latest, down);
			mean += down;
			++falls;
			const double lies = low(w.Pose);
			deepest = std::min(deepest, lies);
			floating = std::max(floating, lies);
			EXPECT(w.Body.AtRest());
			// The dead do not move any more.
			const Vec3 head = w.Pose.Bones.Head.Origin, hand = w.Pose.Bones.FreeHand[0].Origin;
			for (int i = 0; i < 60; ++i)
			{
				w.Step(1.0 / 60.0);
			}
			EXPECT(Length(w.Pose.Bones.Head.Origin - head) + Length(w.Pose.Bones.FreeHand[0].Origin - hand) < .01);
		}
	}
	std::printf("  collapse: chest down after %.2f to %.2f s, %.2f on average; lies %.1f cm in the floor to %.1f above it; joints move %.0f cm a frame at most, feet %.0f above the hips\n", soonest, latest, mean / falls, -deepest, floating, jump, whip);
	EXPECT(mean / falls > .6 && mean / falls < 1.0);
	EXPECT(floating < 2.0 && deepest > -2.7); // the zone of a foot is a little thicker than its boot
	EXPECT(jump < 24.0); // a hand or foot that whips round
	EXPECT(whip < 65.0); // only of a runner who goes over his chest
}

/** Somebody with a shot leg sits down in the time it takes, and is never still while he lives. */
void TestWounded()
{
	Walker w;
	w.In.Hold = 1;
	w.In.Nurses = true;
	for (int i = 0; i < 90; ++i)
	{
		w.Step(1.0 / 60.0);
	}
	w.Body.Hit(Zone::RightLeg, {-1, 0, 0}, 1.0);
	w.In.Limp = .8;
	w.In.LimpSide = 1;
	w.In.Effort = .8;
	Sinking sinking;
	double drop = 0.0, was = 0.0, speed = 0.0, seconds = 0.0;
	Vec3 heads[2] = {{1e9, 1e9, 1e9}, {-1e9, -1e9, -1e9}};
	BodyBones last = w.Pose.Bones;
	double jump = 0.0, still = 0.0, longest = 0.0, hover = 0.0, sunk = 0.0, bone = 0.0, handLow = 1e9;
	const auto wound = [&] { return (w.Pose.Bones.Leg[1][0] + w.Pose.Bones.Leg[1][1]) * .5; };
	for (int i = 0; i < 420; ++i)
	{
		w.Pose.Lean.Posture.Down = drop = sinking.Update(true, 1.0 / 60.0);
		seconds += drop < .98 ? 1.0 / 60.0 : 0.0;
		const double now = (drop - was) * 82.0 * 60.0;
		EXPECT(now - speed < 981.0 / 60.0 + .5);
		speed = now;
		was = drop;
		w.In.BloodLoss = i / 420.0 * .3;
		w.Step(1.0 / 60.0);
		const BodyBones& b = w.Pose.Bones;
		const double moved = Length(b.Head.X - last.Head.X) * 20.0 + Length(b.Chest.Point({0, 0, 130}) - last.Chest.Point({0, 0, 130}));
		if (i > 100)
		{
			still = moved < .02 ? still + 1.0 / 60.0 : 0.0;
			longest = std::max(longest, still);
			const Vec3 nose = b.Head.Point({12, 0, 165});
			heads[0] = {std::min(heads[0].x, nose.x), std::min(heads[0].y, nose.y), std::min(heads[0].z, nose.z)};
			heads[1] = {std::max(heads[1].x, nose.x), std::max(heads[1].y, nose.y), std::max(heads[1].z, nose.z)};
			EXPECT(b.Off[0] > .8 && b.Off[1] == 0.0); // one hand on the wound, the other one on the gun
			EXPECT(Length(b.FreeHand[0].Origin - wound()) < 26.0);
		}
		for (int side = 0; side < 2; ++side)
		{
			// Something of each foot is always on the floor, and a leg that is still under him keeps its length.
			const Vec3 ankle = b.Leg[side][2], toes = b.Leg[side][3], heel = b.Foot[side].Point({-5, 0, -8});
			const double sole = std::min({ankle.z - 5.0, toes.z - 4.0, heel.z});
			hover = std::max(hover, i > 25 ? sole : 0.0);
			sunk = std::min(sunk, std::min(toes.z, heel.z));
			bone = std::max({bone, Length(b.Leg[side][0] - b.Leg[side][1]) / 42.1, Length(b.Leg[side][1] - ankle) / 42.2});
		}
		handLow = std::min(handLow, b.FreeHand[0].Origin.z);
		jump = std::max({jump, Length(b.Leg[0][2] - last.Leg[0][2]), Length(b.Leg[1][2] - last.Leg[1][2]), Length(b.FreeHand[0].Origin - last.FreeHand[0].Origin)});
		last = b;
	}
	std::printf("  sits down: feet %.1f cm above the floor at most and %.1f in it, bones %.3f long, a hand comes down to %.1f cm\n", hover, -sunk, bone, handLow);
	EXPECT(hover < 2.0 && sunk > -2.0);
	EXPECT(bone < 1.045);
	EXPECT(handLow < 9.0); // on the floor behind him
	EXPECT(seconds > .6 && seconds < 1.0);
	EXPECT(jump < 14.0); // the hand on its way to the wound
	EXPECT(longest < .15);
	EXPECT(Length(heads[1] - heads[0]) > 14.0);
	for (const auto& part : BodyZones(w.Pose))
	{
		EXPECT(std::min(part.A.z, part.B.z) > 1.0);
	}
	// Both hands go back to the gun to shoot.
	w.In.Busy = true;
	for (int i = 0; i < 40; ++i)
	{
		w.Step(1.0 / 60.0);
	}
	EXPECT(w.Pose.Bones.Off[0] < .1);
	// Out of the sitting pose he sinks without a jump, and still breathes.
	w.In.Busy = false;
	w.In.Conscious = false;
	last = w.Pose.Bones;
	double least = 1e9, most = -1e9;
	for (int i = 0; i < 700; ++i)
	{
		w.Step(1.0 / 60.0);
		EXPECT(Length(w.Pose.Bones.Chest.Point({0, 0, 130}) - last.Chest.Point({0, 0, 130})) < 9.0);
		last = w.Pose.Bones;
		if (i > 400)
		{
			least = std::min(least, last.Chest.Origin.z);
			most = std::max(most, last.Chest.Origin.z);
		}
	}
	EXPECT(most - least > .5 && most - least < 2.0);
	std::printf("  out cold: the chest rises %.2f cm\n", most - least);
	std::printf("  wounded: sits after %.2f s, never still for more than %.2f s, the head moves within %.0f cm, joints %.1f cm a frame\n", seconds, longest, Length(heads[1] - heads[0]), jump);
}

/** The gun of a dying man stays in his hand and out of the floor. */
void TestCrampedHand()
{
	Walker w;
	w.In.Hold = 1;
	for (int i = 0; i < 60; ++i)
	{
		w.Step(1.0 / 60.0);
	}
	w.Body.Hit(Zone::Thorax, {-1, 0, 0}, 1.0);
	w.In.Conscious = w.In.Alive = false;
	w.In.Grip = true;
	for (int i = 0; i < 80; ++i)
	{
		w.Step(1.0 / 60.0);
		const ShapeFrame gun = GunInHand(w.Pose.Bones, WeaponId::M4A1, 40.0 * std::sin(i * .3), 30.0 * std::cos(i * .2));
		EXPECT(gun.Point({50, 0, 0}).z > -4.0);
		GunHold hold;
		hold.Gun = gun;
		hold.Firmness = 1.0;
		hold.Off[0] = w.Pose.Bones.Off[0];
		hold.Off[1] = w.Pose.Bones.Off[1];
		BodyPose shown = w.Pose;
		HoldGun(shown, hold);
		EXPECT(i < 8 || Length(shown.Bones.Wrist[1] - w.Pose.Bones.FreeHand[1].Origin) < 1.0);
	}
}

void TestCost()
{
	std::vector<Walker> crowd;
	for (int i = 0; i < 32; ++i)
	{
		crowd.push_back(Make(Cases[static_cast<size_t>(i) % Cases.size()]));
	}
	for (int round = 0; round < 2; ++round)
	{
		const auto start = std::chrono::steady_clock::now();
		for (int frame = 0; frame < 60; ++frame)
		{
			for (Walker& w : crowd)
			{
				w.Step(1.0 / 60.0);
			}
		}
		const double micros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / (60.0 * 32.0);
		std::printf("  %.1f us for each person and frame %s\n", micros, round == 0 ? "on their feet" : "falling");
		EXPECT(micros < 100.0); // the aim is 20, the rest is for a busy machine
		for (Walker& w : crowd)
		{
			w.In.Conscious = false;
		}
	}
}

/** Round a corner the back bends and the hips go back under it. The head stays where the eyes are, and the feet on the floor. */
void TestHunches()
{
	Walker w, upright;
	w.In.Hold = upright.In.Hold = 1.0;
	w.In.Hunch = 1.0;
	w.Pose.Lean.Posture.Crouch = upright.Pose.Lean.Posture.Crouch = 18.0 / 48.0;
	for (int i = 0; i < 120; ++i)
	{
		w.Step(1.0 / 60);
		upright.Step(1.0 / 60);
	}
	const BodyBones& bent = w.Pose.Bones;
	const Vec3 chest = bent.Chest.Point({0, 0, 128}), hips = bent.Pelvis.Point({0, 0, 95});
	const double bow = std::atan2(chest.x - hips.x, chest.z - hips.z) * RadToDeg;
	EXPECT(bow > 20.0 && bow < 55.0);
	EXPECT(hips.z > 60.0 && hips.z < 90.0);
	EXPECT(Length(bent.Head.Point({8, 0, 165}) - upright.Pose.Bones.Head.Point({8, 0, 165})) < 4.0);
}

/** Somebody left-handed is the same person in a mirror. While the gun changes shoulders they step round, and nothing slides or jumps. */
void TestLeftHanded()
{
	struct Stand { double Lean, Crouch, Aim, Stance, Corner; };
	const auto settle = [](const Stand& c, double side, int frames)
	{
		Walker w;
		w.In.Hold = w.In.Shouldered = 1.0;
		w.In.Side = side;
		w.In.Aim = c.Aim;
		w.In.Stance = c.Stance;
		w.In.Corner = c.Corner * side;
		w.Pose.Lean.AngleDeg = c.Lean * side;
		w.Pose.Lean.Posture.Crouch = c.Crouch;
		for (int i = 0; i < frames; ++i)
		{
			w.Step(1.0 / 60);
		}
		return w;
	};
	const auto apart = [](const BodyBones& a, const BodyBones& b)
	{
		double most = 0.0;
		for (const Vec3& p : {Vec3{0, 0, 165}, Vec3{10, 0, 165}, Vec3{0, 10, 165}}) { most = std::max(most, Length(a.Head.Point(p) - b.Head.Point(p))); }
		for (const Vec3& p : {Vec3{0, 0, 128}, Vec3{12, 0, 128}, Vec3{0, 18, 128}}) { most = std::max(most, Length(a.Chest.Point(p) - b.Chest.Point(p))); }
		for (const Vec3& p : {Vec3{0, 0, 95}, Vec3{10, 0, 95}, Vec3{0, 14, 95}}) { most = std::max(most, Length(a.Pelvis.Point(p) - b.Pelvis.Point(p))); }
		for (int i = 0; i < 2; ++i)
		{
			most = std::max(most, Length(a.Shoulder[i] - b.Shoulder[i]));
			for (int joint = 0; joint < 4; ++joint) { most = std::max(most, Length(a.Leg[i][joint] - b.Leg[i][joint])); }
		}
		return most;
	};
	double worst = 0.0, fastest = 0.0, slides = 0.0, left = 0.0;
	for (const Stand& c : {Stand{0, 0, 0, 0, 0}, {0, 0, 1, 0, 0}, {25, .3, 1, 0, 1}, {-25, .3, 1, 0, -1}, {0, 1, 1, 0, 0}, {20, 1, 1, 0, 1}, {-20, 1, 1, 0, -1}, {15, .2, 1, 1, 0}, {15, .2, 1, -1, 0}})
	{
		worst = std::max(worst, apart(Mirrored(settle(c, -1.0, 150).Pose).Bones, settle(c, 1.0, 150).Pose.Bones));
		Walker w = settle({0, c.Crouch, c.Aim, c.Stance, 0}, 1.0, 120);
		HandSwap hands;
		hands.Press();
		HandInput change;
		BodyBones before = w.Pose.Bones;
		for (int i = 0; i < 360; ++i)
		{
			constexpr double Dt = 1.0 / 120;
			hands.Update(change, Dt);
			w.In.Side = hands.Side();
			const Vec3 feet[] = {w.Body.BallAt(0), w.Body.BallAt(1)};
			const bool stood[] = {w.Body.FootPlanted(0), w.Body.FootPlanted(1)};
			w.Step(Dt);
			const BodyBones& now = w.Pose.Bones;
			EXPECT(w.Body.FootPlanted(0) || w.Body.FootPlanted(1)); // a step for each foot, and no hop
			for (int side = 0; side < 2; ++side)
			{
				slides = std::max(slides, stood[side] && w.Body.FootPlanted(side) ? Length(w.Body.BallAt(side) - feet[side]) / Dt : 0.0);
			}
			fastest = std::max({fastest, Length(now.Chest.Point({0, 0, 128}) - before.Chest.Point({0, 0, 128})) / Dt, Length(now.Pelvis.Point({0, 0, 95}) - before.Pelvis.Point({0, 0, 95})) / Dt});
			before = now;
		}
		const Walker there = settle({0, c.Crouch, c.Aim, c.Stance, 0}, -1.0, 300); // for as long
		left = std::max(left, apart(w.Pose.Bones, there.Pose.Bones));
	}
	std::printf("left-handed: %.3f cm from the mirror, trunk up to %.0f cm/s in a change, feet slide %.2f cm/s, %.1f cm from where the left-handed stand\n", worst, fastest, slides, left);
	EXPECT(worst < 1e-6);
	EXPECT(fastest < 210.0);
	EXPECT(slides < .01);
	EXPECT(left < .6);
}
}

int main()
{
	TestSteps();
	TestLeftHanded();
	TestHunches();
	TestEyes();
	TestStops();
	TestFrameRates();
	TestTurning();
	TestFirstStep();
	TestFalls();
	TestCollapse();
	TestWounded();
	TestCrampedHand();
	TestHitsWhatIsSeen();
	TestReactions();
	TestCost();
	return Report();
}
