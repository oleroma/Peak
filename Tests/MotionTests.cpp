// Checks how a heavy body starts, stops, turns, steps and lands. "--curves" prints the curves as CSV.
#include <cstring>
#include <vector>

#include "Check.h"
#include "Lean.h"
#include "Motion.h"

using namespace PeakCore;

constexpr double Rates[] = {30, 60, 144, 300};
constexpr double RifleKg = 3.52;

static double Flat(const Vec3& v) { return std::hypot(v.x, v.y); }

struct Runner
{
	LegDrive Legs;
	Vec3 At, Velocity;
	double Fastest = 0.0;

	void Go(const Vec3& wanted, double seconds, double rate, double gunKg = RifleKg)
	{
		const int frames = static_cast<int>(std::lround(seconds * rate));
		for (int n = 0; n < frames; ++n)
		{
			Velocity = Legs.Update(Velocity, wanted, gunKg, 1.0 / rate);
			At += Velocity * (1.0 / rate); // as the engine does it
			Fastest = std::max(Fastest, Flat(Velocity));
		}
	}
	/** Seconds until the speed is on the other side of the limit. */
	double Until(const Vec3& wanted, double limit, double rate, double gunKg = RifleKg)
	{
		const bool rising = Flat(Velocity) < limit;
		double t = 0.0;
		while ((Flat(Velocity) < limit) == rising && t < 10.0)
		{
			Go(wanted, 1.0 / rate, rate, gunKg);
			t += 1.0 / rate;
		}
		return t;
	}
};

static void TestSpring()
{
	MassSpring one, many;
	one.Update(1.0, 12.0, 0.1);
	for (int n = 0; n < 30; ++n)
	{
		many.Update(1.0, 12.0, 0.1 / 30);
	}
	EXPECT_NEAR(one.X, many.X, 1e-12); // exact at any step
	EXPECT_NEAR(one.V, many.V, 1e-10);
	MassSpring kicked;
	kicked.V = MassSpring::KickFor(10.0, 9.0);
	double deepest = 0.0;
	for (int n = 0; n < 1000; ++n)
	{
		kicked.Update(0.0, 9.0, 0.001);
		deepest = std::max(deepest, kicked.X);
		EXPECT(kicked.X >= 0.0);
	}
	EXPECT_NEAR(deepest, 10.0, 0.01);
}

static void TestStartAndStop()
{
	for (const double rate : Rates)
	{
		Runner jog;
		jog.Go({Pace::Jog, 0, 0}, 0.1, rate);
		EXPECT(jog.Velocity.x > 90 && jog.Velocity.x < 200); // felt at once, but no more than a push
		const double start = 0.1 + jog.Until({Pace::Jog, 0, 0}, 0.9 * Pace::Jog, rate);
		EXPECT(start > 0.15 && start < 0.35);
		jog.Go({Pace::Jog, 0, 0}, 2.0, rate);
		EXPECT_NEAR(jog.Velocity.x, Pace::Jog, 1.0);
		EXPECT(jog.Fastest <= Pace::Jog + 0.5);
		const double from = jog.At.x;
		const double stop = jog.Until({}, 1.0, rate);
		EXPECT(stop > 0.16 && stop < 0.45);
		EXPECT_NEAR(jog.At.x - from, 27, 4); // less than one step: a peek needs it exact
		const double rest = jog.At.x;
		jog.Go({}, 1.0, rate);
		EXPECT_NEAR(jog.At.x, rest, 1e-9); // stands
		EXPECT_NEAR(Flat(jog.Velocity), 0.0, 1e-9);

		Runner sprint;
		const double top = Pace::Sprint * Pace::Load(RifleKg);
		EXPECT_NEAR(top, 600, 5);
		const double up = sprint.Until({top, 0, 0}, 0.9 * top, rate);
		EXPECT(up > 0.35 && up < 0.7);
		sprint.Go({top, 0, 0}, 3.0, rate);
		const double run = sprint.At.x;
		sprint.Go({}, 2.0, rate);
		EXPECT_NEAR(sprint.At.x - run, 130, 10); // several
	}
}

/** Weight is felt at speed. Aimed steps at a corner stay exact. */
static void TestWeight()
{
	for (const double rate : Rates)
	{
		Runner aimed;
		aimed.Go({0, 170, 0}, 1.0, rate);
		const double from = aimed.At.y;
		aimed.Go({}, 1.0, rate);
		EXPECT(aimed.At.y - from < 15.0);

		const auto turnRound = [&](double speed)
		{
			Runner r;
			r.Go({0, speed, 0}, 3.0, rate);
			double t = 0.0;
			for (; t < 3.0 && r.Velocity.y > -0.9 * speed; t += 1.0 / rate)
			{
				r.Go({0, -speed, 0}, 1.0 / rate, rate);
			}
			return t;
		};
		EXPECT(turnRound(170) < 0.27);
		EXPECT(turnRound(280) > 0.2 && turnRound(280) < 0.33);
		EXPECT(turnRound(560) > 0.7);
	}
}

static void TestTurning()
{
	for (const double rate : Rates)
	{
		Runner side;
		side.Go({Pace::Jog, 0, 0}, 2.0, rate);
		double slowest = 1e9, angle = 0.0;
		for (double t = 0.0; t < 1.5; t += 1.0 / rate)
		{
			side.Go({0, Pace::Jog, 0}, 1.0 / rate, rate);
			slowest = std::min(slowest, Flat(side.Velocity));
			const double now = std::atan2(side.Velocity.y, side.Velocity.x);
			EXPECT(now >= angle - 0.01); // bends one way
			angle = now;
		}
		EXPECT(slowest < 0.85 * Pace::Jog && slowest > 0.5 * Pace::Jog); // a corner costs speed
		EXPECT_NEAR(side.Velocity.y, Pace::Jog, 3.0);
		EXPECT(side.Fastest <= Pace::Jog + 0.5);

		Runner back;
		back.Go({0, 300, 0}, 2.0, rate);
		const double turn = back.At.y;
		back.Go({0, -300, 0}, 0.1, rate);
		EXPECT(back.Velocity.y > 0.0); // still sliding the old way
		back.Go({0, -300, 0}, 1.5, rate);
		EXPECT(back.Velocity.y > -300.5 && back.Velocity.y < -295);
		EXPECT(back.At.y < turn);
	}
	Runner light, heavy;
	EXPECT(heavy.Until({Pace::Jog, 0, 0}, 300, 300, 10.0) > light.Until({Pace::Jog, 0, 0}, 300, 300, 0.9));
	EXPECT(Pace::Direction(1, 0) > Pace::Direction(0, 1) && Pace::Direction(0, 1) > Pace::Direction(-1, 0));
	EXPECT_NEAR(Pace::Direction(0.01, 1), Pace::Direction(-0.01, 1), 0.01);
	EXPECT_NEAR(Pace::Direction(0.5, 0), 1.0, 1e-9);
}

static void TestSameAtAnyFrameRate()
{
	const auto run = [](double rate)
	{
		Runner r;
		r.Go({600, 0, 0}, 1.0, rate);
		r.Go({0, 300, 0}, 0.4, rate);
		r.Go({-250, 0, 0}, 0.6, rate);
		return r;
	};
	const Runner fine = run(300);
	for (const double rate : Rates)
	{
		const Runner r = run(rate);
		EXPECT(Length(r.Velocity - fine.Velocity) < 4.0);
		// The engine moves by the speed at the end of each frame, which is worth half a frame of it.
		EXPECT(Length(r.At - fine.At) < 6.0 + 600.0 / rate);
	}
}

static void TestAutoSprint()
{
	const auto runsAfter = [](AutoSprinter& legs, const AutoSprintInput& in, double seconds)
	{
		bool runs = false;
		for (double t = 0.0; t < seconds; t += 1.0 / 144) { runs = legs.Update(in, 1.0 / 144); }
		return runs;
	};
	AutoSprintInput on;
	on.Forward = 1.0;
	const AutoSprintInput all = on;
	AutoSprinter legs;
	EXPECT(!runsAfter(legs, all, .03));
	EXPECT(runsAfter(legs, all, .1));
	// A stick is never held quite still.
	AutoSprintInput shaky = all;
	shaky.Forward = .8;
	shaky.Right = .4;
	EXPECT(runsAfter(legs, shaky, 1.0));
	// Whoever leans out of cover does not run off with the gun down.
	{
		AutoSprintInput out = all;
		out.LeanDeg = 15.0;
		AutoSprinter peeks;
		EXPECT(!runsAfter(peeks, out, 1.0));
		out.LeanDeg = 5.0;
		EXPECT(runsAfter(peeks, out, .1));
		out.LeanDeg = -15.0;
		EXPECT(runsAfter(peeks, out, .1)); // a pad is never held quite level
		out.LeanDeg = -20.0;
		EXPECT(!peeks.Update(out, 1.0 / 144));
	}
	// Each of these ends it in the same frame.
	for (int what = 0; what < 4; ++what)
	{
		AutoSprinter one;
		EXPECT(runsAfter(one, all, 1.0));
		AutoSprintInput stop = all;
		stop.Busy = what == 0;
		stop.Low = what == 1;
		stop.Forward = what == 2 ? .5 : 1.0;
		stop.Right = what == 3 ? 1.0 : 0.0;
		EXPECT(!one.Update(stop, 1.0 / 144));
		EXPECT(!runsAfter(one, stop, 2.0));
	}
	// After a shot he stays ready for a moment.
	AutoSprinter shoots;
	AutoSprintInput fires = all;
	fires.Busy = true;
	runsAfter(shoots, fires, .5);
	EXPECT(!runsAfter(shoots, all, .2));
	EXPECT(runsAfter(shoots, all, .1));
	AutoSprintInput back;
	back.Forward = -1.0;
	EXPECT(!runsAfter(shoots, back, 1.0));
}

static void TestBreath()
{
	SprintBreath breath;
	for (int n = 0; n < 30 * 6; ++n)
	{
		breath.Update(true, 1.0 / 30);
	}
	EXPECT_NEAR(breath.Speed(), 1.0, 1e-9); // six seconds cost nothing
	for (int n = 0; n < 30 * 14; ++n)
	{
		breath.Update(true, 1.0 / 30);
	}
	EXPECT_NEAR(breath.Speed(), 0.85, 1e-9);
	for (int n = 0; n < 30 * 12; ++n)
	{
		breath.Update(false, 1.0 / 30);
	}
	EXPECT_NEAR(breath.Left, 1.0, 1e-9);
}

struct Walked
{
	BodyMotion Body;
	MotionInput In;
	std::vector<FootPlant> Plants;
	double Lowest = 0.0, Highest = 0.0;

	void Go(double seconds, double rate, const Vec3& velocity)
	{
		In.DeltaSeconds = 1.0 / rate;
		In.Velocity = velocity;
		const int frames = static_cast<int>(std::lround(seconds * rate));
		for (int n = 0; n < frames; ++n)
		{
			Body.Update(In);
			Plants.insert(Plants.end(), Body.Plants, Body.Plants + Body.PlantCount);
			Lowest = std::min(Lowest, Body.HeadShift.z);
			Highest = std::max(Highest, Body.HeadShift.z);
		}
	}
};

static void TestSteps()
{
	for (const double rate : Rates)
	{
		Walked still;
		still.Go(5.0, rate, {});
		EXPECT(still.Plants.empty());
		EXPECT_NEAR(still.Body.Distance, 0.0, 1e-9);
		EXPECT(still.Highest - still.Lowest > 0.1 && still.Highest - still.Lowest < 1.0); // breathes

		for (const double speed : {Pace::Walk, Pace::Jog.Now(), 600.0})
		{
			Walked w;
			w.Go(10.0, rate, {speed, 0, 0});
			EXPECT_NEAR(w.Body.Distance, speed * 10.0, speed / rate + 1.0);
			const double wanted = 2.0 * w.Body.Distance / Pace::StrideCm(speed, 0.0);
			EXPECT_NEAR(static_cast<double>(w.Plants.size()), wanted, 1.01);
			for (size_t n = 1; n < w.Plants.size(); ++n)
			{
				EXPECT(w.Plants[n].Side * w.Plants[n - 1].Side < 0.0); // left, right, left
			}
			EXPECT(w.Highest - w.Lowest > 1.0 && w.Highest - w.Lowest < 8.0);
			// Stopping closes the step, quietly and only once.
			const size_t before = w.Plants.size();
			w.Go(2.0, rate, {});
			EXPECT(w.Plants.size() <= before + 1);
			EXPECT(w.Body.StrideAmount < 0.01);
		}
	}
	// The right foot lands with the right leg in front, as Anatomy.h draws it.
	Walked first;
	while (first.Plants.empty())
	{
		first.Go(1.0 / 300, 300, {Pace::Jog, 0, 0});
	}
	EXPECT(first.Plants[0].Side > 0.0);
	EXPECT_NEAR(first.Body.StridePhase, Pi / 2, 0.05);
	const double paces = Pace::Jog / Pace::StrideCm(Pace::Jog, 0) * 2 * 60;
	EXPECT(paces > 150 && paces < 200); // steps a minute
}

static void TestLanding()
{
	EXPECT_NEAR(BodyMotion::LandingDepth(50), 0.0, 1e-9); // a stair is no landing
	EXPECT_NEAR(BodyMotion::LandingDepth(380), 13.0, 2.0);
	EXPECT(BodyMotion::LandingDepth(3000) <= BodyMotion::DeepestLanding);
	for (const double rate : Rates)
	{
		Walked w;
		w.Go(1.0, rate, {});
		w.Body.Land(380);
		double deepest = 0.0, when = 0.0;
		for (double t = 0.0; t < 1.0; t += 1.0 / rate)
		{
			w.Go(1.0 / rate, rate, {});
			EXPECT(w.Body.Landing >= 0.0);
			if (w.Body.Landing > deepest)
			{
				deepest = w.Body.Landing;
				when = t;
				EXPECT(w.Body.LandingSpeed() < 1.0);
			}
		}
		EXPECT_NEAR(deepest, BodyMotion::LandingDepth(380), 0.6);
		EXPECT(when < 0.16);
		EXPECT(w.Body.Landing < 0.05);
		EXPECT(w.Plants.size() == 1 && w.Plants[0].Side == 0.0);
	}
}

static void TestHeadAndGun()
{
	const auto play = [](double rate, double intensity, double aim)
	{
		Walked w;
		w.In.CameraMotion = intensity;
		w.In.Aim = aim;
		w.Go(1.0, rate, {});
		w.In.YawDeg = 0.0;
		for (int n = 0; n < static_cast<int>(rate * 0.5); ++n)
		{
			w.In.YawDeg += 90.0 / (rate * 0.5); // across the edge of a turn, too
			w.Go(1.0 / rate, rate, {0, 700.0 * (n + 1) / rate, 0});
		}
		return w;
	};
	const Walked fine = play(300, 1, 0);
	EXPECT(fine.Body.GunYawDeg < -1.0 && fine.Body.GunYawDeg > -4.5); // trails behind
	EXPECT(std::fabs(fine.Body.ViewRollDeg) < 2.0);
	for (const double rate : Rates)
	{
		const Walked w = play(rate, 1, 0);
		EXPECT(Length(w.Body.HeadShift - fine.Body.HeadShift) < 0.5);
		EXPECT_NEAR(w.Body.GunYawDeg, fine.Body.GunYawDeg, 0.15);
		EXPECT_NEAR(w.Body.ViewRollDeg, fine.Body.ViewRollDeg, 0.15);
		const Walked off = play(rate, 0, 0);
		EXPECT_NEAR(Length(off.Body.HeadShift) + Length(off.Body.GunShift) + std::fabs(off.Body.ViewRollDeg) + std::fabs(off.Body.GunYawDeg), 0.0, 1e-9);
		const Walked half = play(rate, 0.5, 0);
		EXPECT_NEAR(half.Body.HeadShift.y, 0.5 * w.Body.HeadShift.y, 0.01);
		const Walked aimed = play(rate, 1, 1);
		EXPECT_NEAR(Length(aimed.Body.GunShift) + std::fabs(aimed.Body.GunYawDeg) + std::fabs(aimed.Body.GunPitchDeg) + std::fabs(aimed.Body.GunRollDeg), 0.0, 1e-9);
	}
	// The short way round, not 358 degrees back.
	Walked round;
	round.In.YawDeg = 179;
	round.Go(1.0, 60, {});
	const double before = round.Body.GunYawDeg;
	round.In.YawDeg = -179;
	round.Go(1.0 / 60, 60, {});
	EXPECT(std::fabs(round.Body.GunYawDeg - before) < 0.6);
	// Speeding up to the right tilts to the right and leaves the head behind.
	Walked right;
	right.Go(0.5, 60, {});
	for (int n = 1; n <= 12; ++n)
	{
		right.Go(1.0 / 60, 60, {0, 15.0 * n, 0});
	}
	EXPECT(right.Body.TorsoRollDeg > 1.0 && right.Body.ViewRollDeg > 0.3);
	EXPECT(right.Body.Acceleration.y > 0.0);
}

static void TestCrouchAndStairs()
{
	for (const double rate : Rates)
	{
		Walked w;
		w.Go(0.5, rate, {});
		w.In.Crouched = true;
		w.Go(0.1, rate, {});
		EXPECT(w.Body.Crouch > 0.25 && w.Body.Crouch < 0.6);
		w.Go(0.4, rate, {});
		EXPECT(w.Body.Crouch > 0.95 && w.Body.Crouch <= 1.0);

		Walked up;
		up.Go(1.0, rate, {});
		up.In.FeetHeight = 18.0;
		up.Go(1.0 / rate, rate, {});
		EXPECT(up.Body.HeadShift.z < -14.0); // the eye does not jump with the feet
		up.Go(0.5, rate, {});
		EXPECT(up.Body.HeadShift.z > -1.0);
		up.In.FeetHeight = 5000.0;
		up.Go(1.0 / rate, rate, {});
		EXPECT(std::fabs(up.Body.HeadShift.z) < 1.0); // carried to another floor
	}
}

/** Down a stair at a jog, 18 cm every 27 cm. The eye goes down about as evenly as on a ramp, and stays near the body. */
static void TestLongStair()
{
	for (const double rate : Rates)
	{
		Walked down;
		down.Go(0.5, rate, {});
		const double steady = 330.0 / 27.0 * 18.0 / rate;
		double last = 0.0, fastest = 0.0, furthest = 0.0, way = 0.0;
		for (int n = 0; n < static_cast<int>(rate * 2.0); ++n)
		{
			way += 330.0 / rate;
			down.In.FeetHeight = -18.0 * std::floor(way / 27.0);
			down.Go(1.0 / rate, rate, {});
			const double eye = down.In.FeetHeight + down.Body.HeadShift.z;
			fastest = n > 0 ? std::max(fastest, std::fabs(eye - last)) : 0.0;
			furthest = std::max(furthest, std::fabs(down.Body.HeadShift.z));
			last = eye;
		}
		EXPECT(fastest < 1.5 * steady + 0.5);
		EXPECT(furthest < 30.0);
		// The legs take a few treads at a time, and look for the ground as far down as they land.
		const double ahead = down.Body.StrideLength * 0.5;
		EXPECT(down.Body.StrideLength < 0.7 * Pace::StrideCm(330.0, 0.0));
		EXPECT(down.Body.FootReach() > ahead * 18.0 / 27.0 + 18.0);
		down.Go(1.5, rate, {});
		EXPECT_NEAR(down.Body.FootReach(), 60.0, 1.0);
	}
}

static void TestLeanFollows()
{
	for (const double rate : Rates)
	{
		LeanMotion lean;
		double furthest = 0.0;
		for (int n = 0; n < static_cast<int>(rate); ++n)
		{
			lean.Follow(20, -32, 32, 420, 1.0 / rate);
			furthest = std::max(furthest, lean.AngleDeg);
		}
		EXPECT_NEAR(lean.AngleDeg, 20, 1e-6);
		EXPECT(furthest <= 20.0 + 1e-9);
		// Rolling the controller at 100 degrees a second.
		LeanMotion hand;
		double wanted = -20.0;
		hand.AngleDeg = wanted;
		for (int n = 0; n < static_cast<int>(rate * 0.3); ++n)
		{
			wanted += 100.0 / rate;
			hand.Follow(wanted, -32, 32, 420, 1.0 / rate);
		}
		const double lateMs = (wanted - hand.AngleDeg) / 100.0 * 1000.0;
		EXPECT(lateMs > 0.0 && lateMs <= 26.0);
		// A wall that comes closer never throws the head past upright.
		LeanMotion wall;
		wall.AngleDeg = 30;
		for (int n = 0; n < static_cast<int>(rate); ++n)
		{
			wall.Follow(30, -32, 5, 420, 1.0 / rate);
			EXPECT(wall.AngleDeg >= 5.0 - 1e-9);
		}
		EXPECT_NEAR(wall.AngleDeg, 5, 1e-6);
	}
}

/** A sprint, a stop, a side step there and back, then a jump's landing. */
static void PrintCurves()
{
	std::printf("rate,t,vx,vy,headx,heady,headz,roll,gunyaw,gunz,landing,crouch,lean\n");
	for (const double rate : Rates)
	{
		LegDrive legs;
		Walked w;
		LeanMotion lean;
		Vec3 v;
		const double dt = 1.0 / rate;
		bool landed = false;
		for (int n = 1; n <= static_cast<int>(7.0 * rate); ++n)
		{
			const double t = n * dt;
			const Vec3 wanted = t < 0.5 ? Vec3{} : t < 1.5 ? Vec3{360, 0, 0} : t < 2.5 ? Vec3{600, 0, 0} : t < 3.5 ? Vec3{}
				: t < 4.2 ? Vec3{0, 306, 0} : t < 4.9 ? Vec3{0, -306, 0} : Vec3{};
			v = legs.Update(v, wanted, RifleKg, dt);
			if (t > 5.8 && !landed)
			{
				w.Body.Land(380);
				landed = true;
			}
			w.In.Crouched = t > 6.4;
			lean.Follow(t > 0.5 && t < 1.0 ? 32 : 0, -32, 32, 420, dt);
			w.Go(dt, rate, v);
			const BodyMotion& b = w.Body;
			std::printf("%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g\n", rate, t, v.x, v.y, b.HeadShift.x, b.HeadShift.y, b.HeadShift.z,
				b.ViewRollDeg, b.GunYawDeg, b.GunShift.z, b.Landing, b.Crouch, lean.AngleDeg);
		}
	}
}

int main(int argc, char** argv)
{
	if (argc > 1 && std::strcmp(argv[1], "--curves") == 0)
	{
		PrintCurves();
		return 0;
	}
	TestSpring();
	TestStartAndStop();
	TestWeight();
	TestTurning();
	TestSameAtAnyFrameRate();
	TestAutoSprint();
	TestBreath();
	TestSteps();
	TestLanding();
	TestHeadAndGun();
	TestCrouchAndStairs();
	TestLongStair();
	TestLeanFollows();
	return Report();
}
