// The invaders' movement out of whole takes: Core/Takes.h and Core/Mover.h, with the file that the game loads.
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>

#include "../Source/Peak/Core/BrickQueue.h"
#include "../Source/Peak/Core/Mover.h"

using namespace PeakCore;

static int Failures = 0;
#define EXPECT(what) \
	do \
	{ \
		if (!(what)) \
		{ \
			std::printf("  FAILED line %d: %s\n", __LINE__, #what); \
			++Failures; \
		} \
	} while (false)

static Takes All;

static bool Load()
{
	std::ifstream file(PEAK_MOTION, std::ios::binary);
	const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), {});
	std::vector<uint8_t> data(bytes.size());
	std::transform(bytes.begin(), bytes.end(), data.begin(), [](char c) { return static_cast<uint8_t>(c); });
	Takes cut;
	EXPECT(!cut.Read(data.data(), data.size() / 2) && cut.Empty()); // half a file is none, and does no harm
	return All.Read(data.data(), data.size());
}

/** One invader on his way through some seconds, and what is odd about it. */
struct Walk
{
	Mover Moves{&All};
	BodyPose Pose;
	MoverInput In;
	double Dt = 1.0 / 60.0;
	double Slid = 0.0, Shook = 0.0, Lowest = 1e9, Highest = -1e9, Broken = 0.0, Backwards = -1e9;
	Vec3 Ball[2], Hips, Went;
	int Frames = 0;

	template <typename Ground>
	void Go(double seconds, const Vec3& wants, double turnTo, const Ground& ground)
	{
		LegDrive drive;
		Go(seconds, wants, turnTo, ground, drive);
	}
	/** With legs that go on from the last time. */
	template <typename Ground>
	void Go(double seconds, const Vec3& wants, double turnTo, const Ground& ground, LegDrive& drive)
	{
		drive.Guard = true;
		for (int i = 0; i < static_cast<int>(seconds / Dt); ++i)
		{
			In.Wants = wants;
			In.Velocity = drive.Update(In.Velocity, wants, 3.5, Dt);
			In.Position += In.Velocity * Dt;
			In.Position.z = ground(In.Position.x, In.Position.y, 0.0).Z;
			In.FaceDeg = turnTo;
			In.YawDeg += Clamp(std::remainder(turnTo - In.YawDeg, 360.0), -240.0 * Dt, 240.0 * Dt);
			Moves.Update(Pose, In, Dt, ground);
			Look(ground);
		}
	}
	Vec3 World(const Vec3& v) const
	{
		const double c = std::cos(In.YawDeg * DegToRad), s = std::sin(In.YawDeg * DegToRad);
		return In.Position + Vec3{v.x * c - v.y * s, v.x * s + v.y * c, v.z};
	}
	template <typename Ground>
	void Look(const Ground& ground)
	{
		using namespace TakeJoints;
		const Vec3 hips = World(Moves.PlaceOf(Hip)), went = (hips - Hips) * (1.0 / Dt);
		for (int i = 0; i < 2; ++i)
		{
			const int toes = i == 0 ? LeftToes : RightToes;
			const Vec3 ball = World(Moves.PlaceOf(toes));
			const double over = ball.z - ground(ball.x, ball.y, ball.z).Z;
			Lowest = std::min(Lowest, over);
			if (Frames > 30 && (Moves.Holds(i) || over < 4.7))
			{
				Slid += std::hypot(ball.x - Ball[i].x, ball.y - Ball[i].y);
			}
			Ball[i] = ball;
			for (int k = 0; k < 2; ++k)
			{
				const int from = toes - 3 + k;
				Broken = std::max(Broken, std::fabs(Length(Moves.PlaceOf(from + 1) - Moves.PlaceOf(from)) - Length(All.Place(from + 1) - All.Place(from))));
			}
		}
		if (Frames > 30)
		{
			Shook = std::max(Shook, Length(went - Went) / Dt / 981.0);
		}
		for (int i = 0; i < 2; ++i)
		{
			// Knees bend to the front, which is what LegRight tells everybody who reads the bones.
			const Vec3* leg = Pose.Bones.Leg[i];
			const Vec3 out = leg[1] - (leg[0] + leg[2]) * .5;
			Backwards = Length(out) > 4.0 ? std::max(Backwards, Dot(Cross(out, leg[0] - leg[2]), Pose.Bones.LegRight[i])) : Backwards;
		}
		Highest = std::max(Highest, Moves.PlaceOf(Hip).z);
		Hips = hips;
		Went = went;
		++Frames;
	}
};
static GroundPoint Flat(double, double, double) { return {0.0, {0, 0, 1}}; }

/** Feet that stand do not slide, legs keep their length, nothing jerks the hips. */
static void TestMovesLikeOne()
{
	std::printf("walks, runs, stops and turns\n");
	const struct { const char* Name; Vec3 Wants; double Turn, Aim, Slides, Shakes; } moves[] = {
		{"aimed ahead", {110, 0, 0}, 0, 1, 40, 2.0}, {"aimed to the side", {0, 100, 0}, 0, 1, 80, 2.0}, {"aimed back", {-100, 0, 0}, 0, 1, 50, 2.0},
		{"patrol", {165, 0, 0}, 0, 0, 60, 2.5}, {"run", {480, 0, 0}, 0, 0, 160, 4.5}, {"turns right round", {}, 175, 0, 60, 3.0}, {"turns with the gun up", {}, -90, 1, 50, 3.0}};
	for (const auto& move : moves)
	{
		for (const double side : {1.0, -1.0})
		{
			Walk he;
			he.In.Side = side;
			he.In.Aim = move.Aim;
			he.In.Carry = 1.0 - move.Aim;
			he.Go(1.0, {}, 0, Flat);
			he.Go(3.0, move.Wants, move.Turn, Flat);
			he.Go(1.5, {}, move.Turn, Flat);
			std::printf("  %-22s slides %3.0f cm, hips %.1f g, ball %.1f cm over the ground at least, %d changes\n", move.Name, he.Slid, he.Shook, he.Lowest, he.Moves.Changes());
			EXPECT(he.Slid < move.Slides);
			EXPECT(he.Shook < move.Shakes);
			EXPECT(he.Lowest > 1.5);
			EXPECT(he.Broken < .5);
			EXPECT(he.Backwards < 0.0);
			EXPECT(he.Highest < 100);
			EXPECT(he.Moves.Changes() < 40);
		}
	}
}

/** The left-handed one is the right-handed one in a mirror. */
static void TestMirror()
{
	std::printf("the left hand is the mirror of the right one\n");
	Walk right, left;
	left.In.Side = -1.0;
	right.In.Aim = left.In.Aim = 1.0;
	right.Go(.5, {}, 0, Flat);
	left.Go(.5, {}, 0, Flat);
	right.Go(1.5, {90, 40, 0}, 30, Flat);
	left.Go(1.5, {90, -40, 0}, -30, Flat);
	for (int joint = 0; joint < TakeJoints::Count; ++joint)
	{
		const Vec3 a = right.Moves.PlaceOf(joint), b = left.Moves.PlaceOf(TakeJoints::OtherSide(joint));
		EXPECT(Length(Vec3{a.x, -a.y, a.z} - b) < .01);
	}
}

/** Up and down stairs no foot goes through a step, and the hips do not jump as the body frame does. */
static void TestStairs()
{
	std::printf("stairs\n");
	for (const double rise : {17.5, -17.5})
	{
		const auto stairs = [rise](double x, double, double) { return GroundPoint{x < 100.0 ? 0.0 : std::min(std::floor((x - 100.0) / 29.0) + 1.0, 12.0) * rise, {0, 0, 1}}; };
		Walk he;
		he.In.Carry = 1.0;
		he.Go(.5, {}, 0, stairs);
		he.Go(3.0, {150, 0, 0}, 0, stairs);
		std::printf("  %s: hips %.1f g, ball %.1f cm over the step at least\n", rise > 0.0 ? "up" : "down", he.Shook, he.Lowest);
		EXPECT(he.Shook < 4.0);
		EXPECT(he.Lowest > -13.0); // the tip of a foot on its way over an edge
		EXPECT(he.Broken < .5);
	}
}

/** With the sights at his eye the head looks where the gun looks, and a lean moves his eye as far as the game says. */
/** Up a stair his chest is in front of his hips. Waiting at his post he stands at ease, with the gun down. */
static void TestLeansIntoStairs()
{
	std::printf("leans into stairs, stands at ease\n");
	const auto chest = [](const Walk& he) { return he.Moves.PlaceOf(TakeJoints::Neck1).x - he.Moves.PlaceOf(TakeJoints::Hip).x; };
	double level = 0.0, up = 0.0;
	for (const bool stair : {false, true})
	{
		const auto ground = [stair](double x, double, double) { return GroundPoint{stair ? std::floor(x / 29.0) * 17.5 : 0.0, {0, 0, 1}}; };
		Walk he;
		he.In.Carry = 1.0;
		he.In.Alert = true;
		he.Go(1.0, {480, 0, 0}, 0, ground);
		double sum = 0.0;
		for (int i = 0; i < 60; ++i)
		{
			he.Go(1.01 * he.Dt, {480, 0, 0}, 0, ground);
			sum += chest(he) / 60.0;
		}
		(stair ? up : level) = sum;
	}
	Walk calm;
	calm.In.Carry = 1.0;
	calm.Go(5.0, {}, 0, Flat);
	const double apart = Length(calm.Pose.Bones.Leg[0][3] - calm.Pose.Bones.Leg[1][3]);
	std::printf("  neck before the hips: %.0f cm on the level, %.0f up a stair. At ease: feet %.0f cm apart, barrel %.2f down\n", level, up, apart, -calm.Moves.Carried().X.z);
	EXPECT(up > level + 10.0);
	EXPECT(apart < 60.0);
	EXPECT(calm.Moves.Carried().X.z < -.5);
}

static void TestAimAndLean()
{
	std::printf("aims and leans\n");
	Walk he;
	he.In.Aim = 1.0;
	he.Go(1.0, {}, 0, Flat);
	const Vec3 ball = he.Ball[0];
	const double before = he.Pose.EyePoint().y;
	for (int i = 0; i < 60; ++i)
	{
		he.Pose.Lean.AngleDeg = std::min(i, 20);
		he.Moves.Update(he.Pose, he.In, he.Dt, Flat);
		he.Look(Flat);
	}
	LeanPose lean = he.Pose.Lean;
	std::printf("  the eye goes %.1f cm to the side, the foot %.1f\n", he.Pose.EyePoint().y - before, Length(he.Ball[0] - ball));
	EXPECT(std::fabs(he.Pose.EyePoint().y - before - lean.Eye().y) < 4.0);
	EXPECT(Length(he.Ball[0] - ball) < 4.0);
}

/** In place of the model: goes straight from the last pose that was to the first that shall be, or answers nonsense, or not at all. */
struct Straight final : BrickEngine
{
	enum class Kind { None, Good, Broken, Empty, Silent } Is = Kind::Good;
	int Asked = 0, Left = 0;
	std::shared_ptr<BrickAnswer> Answer;

	int Ask(const BrickAsk& ask) override
	{
		Answer = std::make_shared<BrickAnswer>();
		int tokens = 6;
		while (tokens < 16 && ask.MayLast[tokens - 6] == 0)
		{
			++tokens;
		}
		const int between = Bricks::Between(tokens);
		for (int i = 0; i <= between; ++i)
		{
			const float t = static_cast<float>(i) / static_cast<float>(between);
			float* row = Answer->Motion[3 + i];
			for (int k = 0; k < 5; ++k)
			{
				row[k] = ask.Root[3][k] * (1.0f - t) + ask.Root[4][k] * t;
			}
			for (int k = 0; k < BrickAsk::PoseSize; ++k)
			{
				row[5 + k] = Is == Kind::Broken ? NAN : ask.Pose[3][k] * (1.0f - t) + ask.Pose[4][k] * t;
			}
		}
		Answer->Tokens = Is == Kind::Empty ? 0 : tokens;
		Left = 5;
		return ++Asked;
	}
	std::shared_ptr<const BrickAnswer> Answered(int number) override
	{
		return number == Asked && Is != Kind::Silent && --Left <= 0 ? Answer : nullptr;
	}
	void Forget(int) override {}
};

/** What a model makes moves him all the time and fits on both ends. Without a useful answer he goes on by his takes. */
static void TestMadeMovement()
{
	std::printf("made by a model\n");
	const auto stairs = [](double x, double, double) { return GroundPoint{x < 300.0 ? 0.0 : std::floor((x - 300.0) / 29.0) * 17.5 + 17.5, {0, 0, 1}}; };
	double plain[2] = {}, shakes[2] = {}; // by takes alone, up a stair and not
	for (const Straight::Kind kind : {Straight::Kind::None, Straight::Kind::Good, Straight::Kind::Broken, Straight::Kind::Empty, Straight::Kind::Silent})
	{
		for (const bool climbs : {false, true})
		{
			Straight model;
			model.Is = kind;
			Walk he;
			he.In.Carry = 1.0;
			he.Moves.Use(kind == Straight::Kind::None ? nullptr : &model);
			int made = 0;
			for (int i = 0; i < 300; ++i)
			{
				const Vec3 wants = i > 30 && i < 240 ? Vec3{300, 0, 0} : Vec3{};
				climbs ? he.Go(he.Dt * 1.01, wants, 0, stairs) : he.Go(he.Dt * 1.01, wants, 0, Flat);
				made += he.Moves.Made() ? 1 : 0;
			}
			std::printf("  kind %d%s: asked %d times, made %d of 300 frames, hips %.1f g, ball %.1f cm over the ground at least\n", static_cast<int>(kind), climbs ? " up a stair" : "",
				model.Asked, made, he.Shook, he.Lowest);
			if (kind == Straight::Kind::None)
			{
				plain[climbs] = he.Lowest;
				shakes[climbs] = he.Shook;
				continue;
			}
			EXPECT(model.Asked > 1);
			EXPECT(kind == Straight::Kind::Good ? made > 280 : made == 0);
			EXPECT(std::isfinite(he.Shook) && he.Shook < std::max(shakes[climbs], 4.0) + (kind == Straight::Kind::Good ? 1.0 : 2.5)); // from standing still to a run, once nothing came
			EXPECT(he.Broken < .5);
			EXPECT(he.Lowest > plain[climbs] - 6.0); // the tip of a foot past the edge of a step
			EXPECT(he.Moves.PlaceOf(TakeJoints::Hip).z > 60.0);
		}
	}
}

/** Wherever he comes to a stair from, walking or running, up or down, no leg snaps and no boot goes deep into a step. */
static void TestEveryStep()
{
	std::printf("every step\n");
	for (const double pace : {140.0, 480.0})
	{
		for (const double rise : {17.5, -17.5})
		{
			double snaps = 0.0, sinks = 0.0;
			for (int start = 0; start < 12; ++start)
			{
				const auto stairs = [rise](double x, double, double) { return GroundPoint{x < 300.0 ? 0.0 : std::min(std::floor((x - 300.0) / 29.0) + 1.0, 12.0) * rise, {0, 0, 1}}; };
				Straight model;
				model.Is = Straight::Kind::Good;
				Walk he;
				he.Moves.Use(&model);
				he.In.Carry = 1.0;
				he.In.Alert = pace > 200.0;
				he.In.Position.x = start * 17.0;
				he.Go(.5, {}, 0, stairs);
				Vec3 was[2][2];
				LegDrive drive;
				for (int i = 0; i < (pace > 200.0 ? 200 : 360); ++i)
				{
					he.Go(he.Dt * 1.01, {std::min(pace, he.Moves.Fastest(pace)), 0, 0}, 0, stairs, drive);
					for (int side = 0; side < 2; ++side)
					{
						const Vec3 knee = he.World(he.Moves.PlaceOf(side == 0 ? TakeJoints::LeftCalf : TakeJoints::RightCalf));
						snaps = i > 1 && he.In.Position.x > 200.0 ? std::max(snaps, Length(knee - was[side][0] * 2.0 + was[side][1])) : snaps;
						was[side][1] = was[side][0];
						was[side][0] = knee;
						const Vec3 ball = he.World(he.Moves.PlaceOf(side == 0 ? TakeJoints::LeftToes : TakeJoints::RightToes));
						sinks = std::max(sinks, stairs(ball.x, ball.y, ball.z).Z - ball.z);
					}
				}
			}
			std::printf("  %s %s: a knee changes its pace by %.1f cm in a frame at most, a boot sinks %.1f cm\n", pace > 200.0 ? "runs" : "walks", rise > 0.0 ? "up" : "down", snaps, sinks);
			EXPECT(snaps < (pace > 200.0 ? 16.0 : 10.5));
			EXPECT(sinks < 5.0);
		}
	}
}

/** Over a low wall: nothing of him goes through it, the hand lies on it, and he runs on. */
static void TestVault()
{
	for (const double high : {55.0, 78.0, 105.0})
	{
		for (const double side : {1.0, -1.0})
		{
			Walk he;
			he.In.Carry = 1.0;
			he.In.Side = side;
			he.Go(1.0, {250, 0, 0}, 0, Flat);
			LowWall wall;
			wall.Middle = he.In.Position + Vec3{Vaulting::Run, 10, 0};
			wall.High = high;
			constexpr double Deep = 40.0;
			Vaulting over;
			EXPECT(over.Begin(All, wall, he.In.Position, 250.0));
			he.In.Over = &over;
			double deepest = 1e9, hand = 0.0, jumps = 0.0;
			int free = side > 0.0 ? 0 : 1, leant = 0;
			Vec3 toes[2];
			for (int i = 0; over.Is(); ++i)
			{
				over.Update(he.Dt);
				const Vec3 place = over.Place();
				jumps = std::max(jumps, Length(place - he.In.Position));
				he.In.Position = place;
				he.In.Velocity = he.In.Wants = over.Velocity();
				he.In.FaceDeg = over.YawDeg();
				he.Moves.Update(he.Pose, he.In, he.Dt, Flat);
				he.Look(Flat);
				for (int k = 0; k < 2; ++k)
				{
					const int ball = k == 0 ? TakeJoints::LeftToes : TakeJoints::RightToes;
					for (const int joint : {ball, ball - 1})
					{
						const Vec3 at = he.World(he.Moves.PlaceOf(joint));
						const double sole = joint == ball ? 4.0 : 10.0;
						deepest = std::fabs(at.x - wall.Middle.x) < Deep * .5 ? std::min(deepest, at.z - sole - high) : deepest;
					}
					const Vec3 at = he.World(he.Moves.PlaceOf(ball));
					jumps = i > 0 ? std::max(jumps, Length(at - toes[k])) : jumps;
					toes[k] = at;
				}
				if (over.Leans() > .99)
				{
					const Vec3 wrist = he.World(he.Pose.Bones.FreeHand[free].Origin);
					hand = std::max(hand, std::fabs(wrist.z - high - 5.0));
					++leant;
				}
			}
			he.In.Over = nullptr;
			he.Go(1.0, {250, 0, 0}, 0, Flat);
			std::printf("  wall of %.0f cm, gun %s: soles %.1f cm over it at least, hand %.1f cm off, furthest in a frame %.1f cm, hips %.1f g\n", high, side > 0.0 ? "right" : "left", deepest, hand, jumps, he.Shook);
			EXPECT(deepest > -2.0);
			EXPECT(leant > 10 && hand < 4.0);
			EXPECT(jumps < 18.0);
			EXPECT(he.Shook < 9.0);
			EXPECT(he.Broken < .5 && he.Backwards < .0);
			EXPECT(he.Lowest > 3.0);
			EXPECT(he.In.Position.x > wall.Middle.x + 200.0);
		}
	}
}

/** With a model all of the way over the wall is made by it, from the run to the run. */
static void TestMadeVault()
{
	for (const double side : {1.0, -1.0})
	{
		Straight model;
		model.Is = Straight::Kind::Good;
		Walk he;
		he.In.Carry = 1.0;
		he.In.Side = side;
		he.Moves.Use(&model);
		he.Go(1.5, {330, 0, 0}, 0, Flat);
		LowWall wall;
		wall.Middle = he.In.Position + Vec3{Vaulting::Run, 0, 0};
		Vaulting over;
		EXPECT(over.Begin(All, wall, he.In.Position, 330.0));
		he.In.Over = &over;
		double highest = 0.0, hips = 1e9, clears = 1e9;
		while (over.Is())
		{
			over.Update(he.Dt);
			he.In.Position = over.Place();
			he.In.Velocity = he.In.Wants = over.Velocity();
			he.In.FaceDeg = over.YawDeg();
			he.Moves.Update(he.Pose, he.In, he.Dt, Flat);
			he.Look(Flat);
			EXPECT(he.Moves.Made());
			const Vec3 hip = he.World(he.Moves.PlaceOf(TakeJoints::Hip));
			highest = std::max(highest, hip.z);
			hips = std::fabs(hip.x - wall.Middle.x) < 20.0 ? std::min(hips, hip.z - wall.High) : hips;
			for (const int ball : {TakeJoints::LeftToes, TakeJoints::RightToes})
			{
				const Vec3 at = he.World(he.Moves.PlaceOf(ball));
				clears = std::fabs(at.x - wall.Middle.x) < 20.0 ? std::min(clears, at.z - 4.0 - wall.High) : clears;
			}
		}
		he.In.Over = nullptr;
		he.Go(1.0, {330, 0, 0}, 0, Flat);
		std::printf("  made over a wall: hips up to %.0f cm, %.0f cm over it, soles %.1f cm\n", highest, hips, clears);
		EXPECT(he.Moves.Made() && hips > 25.0 && highest < 150.0 && clears > -6.0);
		EXPECT(he.Broken < .5 && he.In.Position.x > wall.Middle.x + 300.0);
	}
}

static void TestWhoIsNext()
{
	BrickQueue queue;
	BrickQueue::Asked next;
	int out = 0;
	const auto ask = [&](int number, double within, bool seen, double now = 10.0)
	{
		BrickAsk one;
		one.Within = within;
		one.Seen = seen;
		return queue.Put(number, one, now, out);
	};
	EXPECT(!queue.Take(next));
	// Whoever has the least left, and whom nobody sees half a second later.
	EXPECT(ask(1, .1, false) && ask(2, .3, true) && ask(3, .2, true) && ask(4, .3, false));
	// A full queue has room for somebody seen, at the cost of an unseen one.
	EXPECT(!ask(5, 0.0, false) && out == 0);
	EXPECT(ask(6, .4, true) && out == 4);
	for (const int number : {3, 2, 6, 1})
	{
		EXPECT(queue.Take(next) && next.Number == number);
	}
	EXPECT(ask(7, .1, true) && ask(8, .1, true, 10.1) && ask(9, 0.0, true) && ask(10, .6, true));
	EXPECT(!ask(11, 0.0, true) && queue.Size() == 4);
	queue.Forget(9);
	EXPECT(queue.Take(next) && next.Number == 7 && next.Ends > 10.09);
	// Nobody waits for ever, seen or not.
	BrickQueue busy;
	BrickAsk seen, unseen;
	seen.Within = .3;
	unseen.Within = .3;
	unseen.Seen = false;
	busy.Put(1, unseen, 0.0, out);
	double t = 0.0;
	for (int number = 2; t < 5.0; ++number, t += .06)
	{
		busy.Put(number, seen, t, out);
		EXPECT(busy.Take(next));
		if (next.Number == 1)
		{
			break;
		}
	}
	EXPECT(t < 1.0);
}

/** With captures he sets off, runs and stops as somebody did. Here the takes stand in for them, as no capture is in the repository. */
static void TestAsCaptured()
{
	for (const double side : {1.0, -1.0})
	{
		Walk walk;
		walk.Moves.Learn(&All);
		walk.In.Carry = 1.0;
		walk.In.Alert = true;
		walk.In.Side = side;
		LegDrive legs;
		walk.Go(1.0, {}, 0.0, Flat, legs);
		EXPECT(!walk.Moves.Captured()); // who only stands is not in any of them
		walk.Go(1.5, {496, 0, 0}, 0.0, Flat, legs);
		EXPECT(walk.Moves.Captured());
		walk.Go(1.0, {351, 351, 0}, 45.0, Flat, legs);
		EXPECT(walk.Moves.Captured());
		walk.Go(.5, {}, 45.0, Flat, legs);
		EXPECT(walk.Moves.Captured()); // he comes to a stop as they did
		walk.Go(2.5, {}, 45.0, Flat, legs);
		EXPECT(!walk.Moves.Captured());
		EXPECT(walk.Shook < 4.5);
		EXPECT(walk.Lowest > 1.5);
		EXPECT(walk.Broken < .5);
		std::printf("  as captured, side %.0f: shook %.1f, slid %.1f, lowest %.1f, broken %.2f\n", side, walk.Shook, walk.Slid, walk.Lowest, walk.Broken);
		walk.Moves.Learn(nullptr);
		walk.Go(1.0, {496, 0, 0}, 0.0, Flat, legs);
		EXPECT(!walk.Moves.Captured());
	}
}

int main()
{
	TestWhoIsNext();
	if (!Load())
	{
		std::printf("no movement in %s (git lfs pull)\n", PEAK_MOTION);
		return Failures ? 1 : 0;
	}
	TestMovesLikeOne();
	TestMirror();
	TestStairs();
	TestAimAndLean();
	TestLeansIntoStairs();
	TestMadeMovement();
	TestEveryStep();
	TestVault();
	TestMadeVault();
	TestAsCaptured();
	std::printf(Failures ? "%d FAILED\n" : "all good\n", Failures);
	return Failures ? 1 : 0;
}
