// How bodies move: feet that hold their place, joints that stay within their limits, the same steps at any frame rate,
// and falls that come to rest on the floor.
#include <chrono>
#include <vector>

#include "BodyModels.h"
#include "Check.h"
#include "Gait.h"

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
	EXPECT(still < 2.0);
	EXPECT(stepping < 4.0);
	EXPECT(sideways < 1.0);
	EXPECT(straightest > 8.0);
	EXPECT(longest < 1.10);
	EXPECT(slid < .05);
	EXPECT(bounce < 1e-9); // the steps stay in the body, the view and the aim do not feel them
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
			if (seconds < (w.Slope > 0.0 ? 1.4 : 1.2)) // who runs down a slope is still falling after the first second
			{
				downAt = now;
			}
		}
		// A floor holds what lies on it. The pull of the joints once made bodies crawl and spin across the room.
		EXPECT(std::hypot(last.x - downAt.x, last.y - downAt.y) < 45.0);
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
	std::printf("  falls: %.0f cm at most, heads up to %.0f cm above the floor, %d propped up, %d with a limb in the air, %d wrung, %d flat on the back, at rest after %.1f s\n", furthest, highest, upright, raised, wrung, plain, slowest);
	EXPECT(furthest < 600.0); // a sprinter
	EXPECT(upright <= 4);
	EXPECT(raised <= 6);
	EXPECT(wrung <= 6); // the hips turned right away from the shoulders
	EXPECT(folded <= 1); // a thigh beside the ribs or bent far back tears the skin at the hip
	EXPECT(plain <= 15); // not everybody lies there like on a stretcher
	EXPECT(slowest < 6.1);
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
}

int main()
{
	TestSteps();
	TestEyes();
	TestFrameRates();
	TestTurning();
	TestFirstStep();
	TestFalls();
	TestHitsWhatIsSeen();
	TestReactions();
	TestCost();
	return Report();
}
