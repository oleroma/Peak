// The player's own way through the world: stairs, door frames, low walls and jumps, as the eye and the gun go through it.
#include "Check.h"
#include "CityLayout.h"
#include "PlayerStage.h"

using namespace PeakCore;

namespace
{
constexpr double Rates[] = {30, 60, 144};

/** What the ground does to the eye, without the steps of the feet. */
double Carried(const PlayerLegs& p) { return p.Feet.z + p.Ride.Eye(); }

/** Up and down the playground's stairs at any speed the eye goes as on a ramp, and neither over the deck nor under the floor. */
void StairsAreEven()
{
	WalkWorld world;
	world.Boxes = Playground::Boxes();
	for (const double rate : Rates) for (const int way : {1, -1}) for (int pace = 0; pace < 3; ++pace)
	{
		PlayerLegs p;
		p.World = &world;
		p.Feet = {way > 0 ? -100.0 : 950.0, -300, way > 0 ? 0.0 : Playground::Deck};
		p.Yaw = way > 0 ? 0.0 : 180.0;
		WalkWish wish;
		wish.Ahead = 1.0;
		wish.Crouch = pace == 0;
		wish.Sprint = pace == 2;
		double last = Carried(p), slowest = 1e9, fastest = 0.0, high = -1e9, low = 1e9, top = 0.0;
		const double dt = 1.0 / rate;
		for (double t = 0.0; t < 7.0 && (way > 0 ? p.Feet.x < 900.0 : p.Feet.x > 50.0); t += dt)
		{
			p.Step(wish, dt);
			const double now = Carried(p), goes = std::fabs(now - last) / dt;
			last = now;
			high = std::max(high, now);
			low = std::min(low, now);
			EXPECT(p.Grounded);
			if (p.Feet.x > 480.0 && p.Feet.x < 600.0)
			{
				slowest = std::min(slowest, goes);
				fastest = std::max(fastest, goes);
				top = std::max(top, std::hypot(p.Velocity.x, p.Velocity.y));
			}
		}
		if (rate == 144) { std::printf("  stairs %s at %.0f cm/s: eye %.0f to %.0f cm/s, %.1f over the deck, %.1f under the floor\n", way > 0 ? "up" : "down", top, slowest, fastest, high - Playground::Deck, -low); }
		EXPECT(fastest < 1.3 * slowest);
		EXPECT(high < Playground::Deck + 3.5 && low > -3.5);
		const double flat = pace == 0 ? Pace::Crouch : pace == 1 ? Pace::Jog : Pace::Sprint * Pace::Load(3.5);
		EXPECT((pace == 2 ? top < 0.96 * flat && top > 0.6 * flat : top > 0.85 * flat));
	}
}

/** Whoever stands has the eye where the capsule has it: every corner is measured for that. And a kerb is no jump. */
void StandsExactly()
{
	WalkWorld world;
	world.Boxes = {{{-900, -900, -40}, {900, 900, 0}}, {{0, -900, 0}, {900, 900, 14}}};
	for (const double stop : {-60.0, -20.0, 0.0, 15.0})
	{
		PlayerLegs p;
		p.World = &world;
		p.Feet = {-300, 0, 0};
		WalkWish wish;
		double last = 0.0, most = 0.0;
		for (int i = 0; i < 500; ++i)
		{
			wish.Ahead = p.Feet.x < stop - 27.0 ? 1.0 : 0.0;
			p.Step(wish, 1.0 / 144);
			most = std::max(most, std::fabs(Carried(p) - last) * 144);
			last = Carried(p);
		}
		EXPECT_NEAR(p.Ride.Eye(), 0.0, 0.01);
		EXPECT(most < 110.0);
	}
}

/** A drop is not felt before it comes, and a wall ahead lifts nobody. */
void WallsAndDropsCountForNothing()
{
	WalkWorld world;
	world.Boxes = {{{-900, -900, -40}, {300, 900, 0}}, {{-900, 400, 0}, {300, 420, 250}}};
	PlayerLegs p;
	p.World = &world;
	WalkWish wish;
	wish.Ahead = 1.0;
	double most = 0.0;
	while (p.Grounded && p.Feet.x < 800.0) { p.Step(wish, 1.0 / 144); most = std::max(most, std::fabs(p.Ride.Eye())); }
	EXPECT(!p.Grounded);
	EXPECT(most < 1.0 + WalkWorld::Radius); // no more than the round foot itself goes down at the edge
	p = PlayerLegs();
	p.World = &world;
	p.Yaw = 90.0;
	most = 0.0;
	for (int i = 0; i < 400; ++i) { p.Step(wish, 1.0 / 144); most = std::max(most, std::fabs(p.Ride.Eye())); }
	EXPECT(most < 0.01);
}

/** Through a door that the shoulder would catch on, at every speed. Aimed steps stay one's own. */
void DoorsDoNotCatch()
{
	WalkWorld world;
	world.Boxes = {{{-2000, -2000, -40}, {4000, 2000, 0}}, {{300, -400, 0}, {320, -55, 280}}, {{300, 55, 0}, {320, 400, 280}}};
	for (const double rate : Rates) for (const bool sprint : {false, true}) for (const int side : {1, -1}) for (double in = 0.0; in <= 21.0; in += 3.0)
	{
		PlayerLegs p;
		p.World = &world;
		p.Feet = {-300, side * (25.0 + in), 0};
		WalkWish wish;
		wish.Ahead = 1.0;
		wish.Sprint = sprint;
		double slowest = 1e9, aside = 0.0;
		for (double t = 0.0; t < 4.0 && p.Feet.x < 450.0; t += 1.0 / rate)
		{
			p.Step(wish, 1.0 / rate);
			slowest = p.Feet.x > 150.0 ? std::min(slowest, p.Velocity.x) : slowest;
			aside = std::max(aside, std::fabs(p.Velocity.y));
		}
		EXPECT(p.Feet.x >= 450.0);
		EXPECT(slowest > 0.93 * (sprint ? 590.0 : 330.0));
		EXPECT(aside < 150.0);
		EXPECT((in > 0.0 || aside < 40.0));
	}
	PlayerLegs aims;
	aims.World = &world;
	aims.Feet = {0, 40, 0};
	aims.Aim = 1.0;
	WalkWish wish;
	wish.Ahead = 1.0;
	for (int i = 0; i < 100; ++i) { aims.Step(wish, 1.0 / 144); }
	EXPECT_NEAR(aims.Feet.y, 40.0, 1e-6);
}

struct Hop
{
	bool Over = false, OnTop = false;
	double Seconds = 0.0, Eye = 0.0, Jolt = 0.0, Inside = 0.0, After = 0.0;
};
/** Runs at a wall from so far and presses the button there. */
Hop Try(double high, double deep, double pace, double from, double rate, const std::vector<PlayBox>& more = {}, double yaw = 0.0)
{
	WalkWorld world;
	world.Boxes = {{{-4000, -3000, -40}, {4000, 3000, 0}}, {{0, -2500, 0}, {deep, 2500, high}}};
	world.Boxes.insert(world.Boxes.end(), more.begin(), more.end());
	PlayerLegs p;
	p.World = &world;
	p.Yaw = yaw;
	const double along = std::cos(yaw * DegToRad);
	p.Feet = {-(from + (pace > 0.0 ? 700.0 * along : 0.0)), 0, 0};
	WalkWish wish;
	Hop out;
	bool pressed = false;
	const double dt = 1.0 / rate;
	double last = p.EyeZ(), goes = 0.0, since = 0.0;
	for (double t = 0.0; t < 6.0; t += dt)
	{
		wish.Jump = !pressed && p.Feet.x >= -from && t > 0.3;
		pressed |= wish.Jump;
		wish.Ahead = pressed || pace > 0.0 ? 1.0 : 0.0;
		wish.Sprint = pace > 1.0;
		p.Step(wish, dt);
		since += pressed ? dt : 0.0;
		const double now = p.EyeZ(), v = (now - last) / dt;
		if (pressed)
		{
			out.Eye = std::max(out.Eye, now);
			out.Jolt = std::max(out.Jolt, std::fabs(v - goes));
			// No part of the body in the wall.
			Vec3 at = p.Feet, normal;
			out.Inside = world.PushOut(at, 1.0, 120.0, normal) && !p.Grounded ? std::max(out.Inside, std::hypot(at.x - p.Feet.x, at.y - p.Feet.y)) : out.Inside;
		}
		last = now;
		goes = v;
		if (pressed && p.Grounded && !p.Over.Is() && p.Feet.z > high - 1.0 && !out.OnTop)
		{
			out.OnTop = true;
			out.Seconds = since;
		}
		if (pressed && p.Grounded && p.Feet.x > deep + WalkWorld::Radius && p.Feet.z < 1.0)
		{
			out.Over = true;
			out.Seconds = out.OnTop ? out.Seconds : since;
			out.After = std::hypot(p.Velocity.x, p.Velocity.y);
			break;
		}
		if (out.OnTop && deep > 300.0) { break; }
	}
	return out;
}

/** The jump button gets one over every low wall from every distance, without a stop at the near side, and never through it. */
void GetsOverLowWalls()
{
	double longest = 0.0, highest = 0.0;
	for (const double rate : Rates) for (const double high : {50.0, 65.0, 80.0, 95.0, 110.0}) for (const double deep : {10.0, 30.0, 70.0}) for (const double pace : {0.0, 1.0, 2.0}) for (const double from : {32.0, 60.0, 110.0, 180.0, 260.0})
	{
		if ((pace == 0.0 && from > 70.0) || (pace == 1.0 && from > 200.0))
		{
			continue; // that is a jump on the way there, and not yet one over it
		}
		const Hop hop = Try(high, deep, pace, from, rate);
		EXPECT(hop.Over);
		EXPECT(hop.Inside < 2.0);
		EXPECT((hop.Eye < 168.0 + high - 30.0 || high < 60.0)); // the knees come up, not the head
		EXPECT(hop.Seconds < 1.65);
		EXPECT((pace == 0.0 || hop.After > 200.0));
		longest = std::max(longest, hop.Seconds);
		highest = std::max(highest, hop.Eye - high);
	}
	std::printf("  over every low wall within %.2f s, the eye at most %.0f over its top\n", longest, highest);
	// Not straight at it.
	EXPECT(Try(80, 30, 1, 110, 144, {}, 35.0).Over);
	// Something deep is stood on.
	const Hop table = Try(90, 400, 1, 90, 144);
	EXPECT(table.OnTop && !table.Over);
}

void KnowsWhatIsTooMuch()
{
	EXPECT((!Try(150, 30, 1, 90, 144).Over && !Try(150, 30, 1, 90, 144).OnTop));
	// A window that nobody fits through, and a wall right behind it.
	EXPECT(!Try(90, 20, 1, 90, 144, {{{0, -2500, 180}, {20, 2500, 400}}}).Over);
	EXPECT(!Try(80, 20, 1, 90, 144, {{{45, -2500, 0}, {60, 2500, 300}}}).Over);
	// A rail with nothing behind it.
	{
		WalkWorld roof;
		roof.Boxes = {{{-900, -900, -40}, {10, 900, 0}}, {{0, -900, 0}, {10, 900, 100}}};
		PlayerLegs p;
		p.World = &roof;
		p.Feet = {-300, 0, 0};
		WalkWish wish;
		wish.Ahead = 1.0;
		for (int i = 0; i < 400; ++i) { wish.Jump = i == 60; p.Step(wish, 1.0 / 144); EXPECT(!p.Over.Is()); }
		EXPECT(p.Feet.x < 0.0);
	}
	// Whoever pulls back before the edge is not taken over.
	WalkWorld world;
	world.Boxes = {{{-2000, -2000, -40}, {2000, 2000, 0}}, {{0, -900, 0}, {30, 900, 100}}};
	PlayerLegs p;
	p.World = &world;
	p.Feet = {-120, 0, 0};
	WalkWish wish;
	wish.Ahead = 1.0;
	wish.Jump = true;
	for (int i = 0; i < 300; ++i)
	{
		p.Step(wish, 1.0 / 144);
		wish.Jump = false;
		wish.Ahead = i > 15 ? -1.0 : 1.0;
	}
	EXPECT(p.Grounded && p.Feet.x < -30.0 && p.Feet.z < 1.0);
	// And the switch makes it a plain jump again.
	ClamberTuning::On.Set(0.0);
	EXPECT(!Try(90, 30, 1, 90, 144).Over);
	ClamberTuning::On.Reset();
}

/** Ten minutes of stops, starts, turns and crouches: the picture is never thrown by more than a step is worth. */
void NothingJerks()
{
	WalkWorld world;
	world.Boxes = {{{-900000, -900000, -40}, {900000, 900000, 0}}};
	PlayerLegs p;
	p.World = &world;
	constexpr double dt = 1.0 / 144;
	uint32_t seed = 7;
	const auto chance = [&seed] { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0; };
	WalkWish wish;
	double since = 0.0, last = p.EyeZ(), goes = 0.0, worst = 0.0;
	for (int i = 0; i < 144 * 600; ++i)
	{
		since += dt;
		if (since > 0.3 && chance() < 0.01)
		{
			since = 0.0;
			const int what = static_cast<int>(chance() * 6.0);
			wish = WalkWish();
			wish.Ahead = what == 1 || what == 2 || what == 4 ? 1.0 : what == 5 ? -1.0 : 0.0;
			wish.Aside = what == 3 ? 1.0 : 0.0;
			wish.Sprint = what == 2;
			wish.Crouch = what == 4;
		}
		p.Step(wish, dt);
		const double now = p.EyeZ(), v = (now - last) / dt;
		worst = i > 2 ? std::max(worst, std::fabs(v - goes) / dt / 980.0) : worst;
		last = now;
		goes = v;
	}
	std::printf("  the head is never pushed harder than %.1f g\n", worst);
	EXPECT(worst < 2.5);
}

/** Steps, crouching, and the end of a sprint, the same at every frame rate. */
void WeighsTheSame()
{
	WalkWorld world;
	world.Boxes = {{{-900000, -900000, -40}, {900000, 900000, 0}}};
	for (const double rate : {60.0, 144.0})
	{
		const double dt = 1.0 / rate;
		const auto push = [&](PlayerLegs& p, double seconds, const auto& wish)
		{
			double a = p.EyeZ(), b = a, worst = 0.0, low = 1e9, high = -1e9;
			int n = 0;
			for (double t = 0.0; t < seconds; t += dt, ++n)
			{
				p.Step(wish(t), dt);
				const double now = p.EyeZ();
				worst = n > 2 ? std::max(worst, std::fabs(now - 2.0 * b + a) / dt / dt / 981.0) : worst;
				a = b;
				b = now;
				low = std::min(low, now);
				high = std::max(high, now);
			}
			return std::pair{worst, high - low};
		};
		WalkWish sprint, low;
		sprint.Ahead = 1.0;
		sprint.Sprint = true;
		low.Crouch = true;
		PlayerLegs p;
		p.World = &world;
		push(p, 3.0, [&](double) { return sprint; });
		const auto steps = push(p, 3.0, [&](double) { return sprint; });
		const double from = p.Feet.x;
		double came = 0.0, took = 0.0;
		WalkWish creeps = low;
		creeps.Ahead = 1.0;
		for (; took < 2.0 && p.Velocity.x > 1.05 * Pace::Crouch; took += dt) { p.Step(creeps, dt); }
		came = p.Feet.x - from;
		PlayerLegs q;
		q.World = &world;
		push(q, 1.0, [](double) { return WalkWish(); });
		double down = 0.0, up = 0.0;
		for (; q.Motion.Crouch < 0.9; down += dt) { q.Step(low, dt); }
		push(q, 1.0, [&](double) { return low; });
		for (; q.Motion.Crouch > 0.1; up += dt) { q.Step({}, dt); }
		const auto taps = push(q, 6.0, [&](double t) { return std::fmod(t, 0.8) < 0.4 ? low : WalkWish(); });
		std::printf("  at %.0f fps: sprint %.1f g and %.1f cm, crouch down %.0f ms, up %.0f ms, %.1f g, from a sprint down to a creep %.0f cm and %.0f ms\n", rate, steps.first, steps.second, down * 1e3, up * 1e3, taps.first, came, took * 1e3);
		EXPECT(steps.first < 2.5 && steps.second > 3.5);
		EXPECT(down < 0.35 && up < 0.40);
		EXPECT(taps.first < 1.6);
		EXPECT(came > 90.0 && came < 125.0);
	}
}

/** And past a door frame nobody goes much further aside than it takes. */
void GoesNoFurtherAside()
{
	WalkWorld room;
	room.Boxes = {{{-9000, -9000, -40}, {9000, 9000, 0}}, {{300, -400, 0}, {320, -55, 280}}, {{300, 55, 0}, {320, 400, 280}}};
	for (const double rate : {60.0, 144.0}) for (const double off : {30.0, 38.0, 45.0})
	{
		PlayerLegs p;
		p.World = &room;
		p.Feet = {-300, off, 0};
		WalkWish wish;
		wish.Ahead = 1.0;
		wish.Sprint = true;
		for (int n = 0; n < 2.0 * rate && p.Feet.x < 450.0; ++n) { p.Step(wish, 1.0 / rate); }
		const double needs = off + WalkWorld::Radius - 55.0, went = off - p.Feet.y;
		std::printf("  a frame %.0f cm in the way at %.0f fps: %.0f cm aside\n", needs, rate, went);
		EXPECT(p.Feet.x >= 450.0 && went < needs + 5.0);
	}
}

/** A sprint on a long stair, with the steps of the feet in it, high up and below the world's zero. */
void SprintsOnStairs()
{
	for (const double base : {1000.0, -1500.0}) for (const double rate : {60.0, 144.0}) for (const int way : {1, -1})
	{
		WalkWorld world;
		world.Boxes = {{{-900, -900, base - 400}, {0, 900, base}}};
		for (int i = 0; i < 20; ++i)
		{
			world.Boxes.push_back({{i * 28.0, -900, base - 800}, {i == 19 ? 9000.0 : i * 28.0 + 28.0, 900, base + way * (i + 1) * 18.0}});
		}
		PlayerLegs p;
		p.World = &world;
		p.Feet = {-250, 0, base};
		WalkWish wish;
		wish.Ahead = 1.0;
		wish.Sprint = true;
		const double dt = 1.0 / rate;
		double a = 0.0, b = 0.0, worst = 0.0;
		for (int n = 0; n * dt < 2.0; ++n)
		{
			p.Step(wish, dt);
			worst = n > 5 ? std::max(worst, std::fabs(p.EyeZ() - 2.0 * b + a) / dt / dt / 981.0) : 0.0;
			a = b;
			b = p.EyeZ();
		}
		std::printf("  a sprint %s a stair from %.0f at %.0f fps pushes the head by %.1f g\n", way > 0 ? "up" : "down", base, rate, worst);
		EXPECT(worst < 2.5);
	}
}

/** Ground that was found is kept, so walking asks the world for little more than what is new. And what moves away is noticed. */
void AsksForLittle()
{
	for (const double rate : {60.0, 144.0}) for (const double speed : {330.0, 600.0}) for (const int kind : {0, 1, 2})
	{
		// Flat, a stair, and a stair walked in curves.
		int asked = 0, most = 0, all = 0, frames = 0;
		const auto high = [&](double x) { return kind == 0 ? 0.0 : 18.0 * std::floor(x / 28.0); };
		const auto under = [&](double x, double, double from, double to, double& z)
		{
			++asked;
			z = high(x);
			return z <= from && z >= to;
		};
		GroundRide ride;
		Vec3 p;
		const double dt = 1.0 / rate;
		for (double t = 0.0; t < 3.0; t += dt)
		{
			const double turn = kind == 2 ? 0.7 * std::sin(3.0 * t) : 0.0;
			const Vec3 v{speed * std::cos(turn), speed * std::sin(turn), 0};
			p += v * dt;
			p.z = high(p.x);
			asked = 0;
			ride.Update(p, v, true, dt, under);
			if (t > 0.2)
			{
				all += asked;
				++frames;
				most = std::max(most, asked);
			}
		}
		std::printf("  %s at %.0f cm/s and %.0f fps: %.1f looks at the ground a frame, %d at most\n", kind == 0 ? "flat" : kind == 1 ? "stair" : "stair in curves", speed, rate, static_cast<double>(all) / frames, most);
		EXPECT(static_cast<double>(all) / frames < (kind == 2 ? 34.0 : 4.0));
	}
	// The floor ahead is taken away, and comes back.
	bool there = true;
	const auto plank = [&](double x, double, double from, double to, double& z) { z = x > 1000.0 && there ? 30.0 : 0.0; return z <= from && z >= to; };
	GroundRide ride;
	const auto creep = [&](double x, double seconds) { for (double t = 0.0; t < seconds; t += 1.0 / 60) { ride.Update({x, 0, 0}, {330.0, 0, 0}, true, 1.0 / 60, plank); } };
	creep(980.0, 1.0);
	EXPECT(ride.Eye() > 2.0);
	there = false;
	creep(980.0, 1.5);
	EXPECT_NEAR(ride.Eye(), 0.0, 0.3);
}

/** The whole way through the towers: on every link between two places of the real map the eye goes as evenly as a person's. */
void EvenInTheCity()
{
	const CityLayout city;
	BlockIndex index;
	index.Build(city.Blocks);
	const auto under = [&index](double x, double y, double from, double to, double& z) { return index.FindGround(x, y, to, from, z); };
	double worst = 0.0, farthest = 0.0, before = 0.0;
	int links = 0;
	for (size_t i = 0; i < city.Nodes.size(); i += 7) for (const int to : city.Nodes[i].Links)
	{
		const Vec3 a = city.Nodes[i].Position, b = city.Nodes[static_cast<size_t>(to)].Position;
		const double far = std::hypot(b.x - a.x, b.y - a.y);
		if (far < 150.0 || std::fabs(b.z - a.z) < 20.0)
		{
			continue;
		}
		++links;
		const Vec3 way = Vec3{b.x - a.x, b.y - a.y, 0} * (1.0 / far);
		GroundRide ride;
		BodyMotion old;
		MotionInput in;
		constexpr double dt = 1.0 / 144;
		double z = a.z, last = 0.0, goes = 0.0, oldLast = 0.0, oldGoes = 0.0;
		int n = 0;
		for (double at = 0.0; at < far; at += Pace::Jog * dt, ++n)
		{
			const Vec3 p = a + way * at;
			double ground = z;
			z = index.FindGround(p.x, p.y, z - BlockIndex::StepUp, z + BlockIndex::StepUp, ground) ? ground : z;
			ride.Update({p.x, p.y, z}, way * Pace::Jog, true, dt, under);
			in.DeltaSeconds = dt;
			in.Velocity = way * Pace::Jog;
			in.FeetHeight = z;
			in.CameraMotion = 0.0;
			old.Update(in);
			const double eye = z + ride.Eye(), v = (eye - last) / dt, oldEye = z + old.HeadShift.z, oldV = (oldEye - oldLast) / dt;
			if (n > 20)
			{
				worst = std::max(worst, std::fabs(v - goes) / dt / 980.0);
				before = std::max(before, std::fabs(oldV - oldGoes) / dt / 980.0);
				farthest = std::max(farthest, std::fabs(ride.Eye()));
			}
			last = eye;
			goes = v;
			oldLast = oldEye;
			oldGoes = oldV;
		}
	}
	std::printf("  %d sloping ways in the city: the ground pushes the eye by %.1f g at most (%.1f before), %.0f cm off the capsule\n", links, worst, before, farthest);
	EXPECT(links > 20);
	EXPECT(worst < 2.0);
	EXPECT(farthest <= GroundRide::Most);
}
}

int main()
{
	StairsAreEven();
	StandsExactly();
	WallsAndDropsCountForNothing();
	DoorsDoNotCatch();
	GetsOverLowWalls();
	KnowsWhatIsTooMuch();
	NothingJerks();
	WeighsTheSame();
	GoesNoFurtherAside();
	SprintsOnStairs();
	AsksForLittle();
	EvenInTheCity();
	return Report();
}
