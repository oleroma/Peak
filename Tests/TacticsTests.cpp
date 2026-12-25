// The crew has to move like people and work together, and the light has to be where the lamps are.
#include "Check.h"
#include "Tactics.h"

using namespace PeakCore;

namespace
{
void TestLightField(const CityLayout& city)
{
	std::printf("light\n");
	LightField field;
	field.Build(city);
	std::printf("  %zu lamps, %zu fires\n", field.Lamps.size(), field.Fires.size());
	EXPECT(field.Lamps.size() > 100 && field.Fires.size() == city.Fires.size());
	for (const LightField::Source& lamp : field.Lamps)
	{
		EXPECT(field.At(lamp.At + lamp.Down * 150.0) > (lamp.Strength < 1.0 ? 0.5 : 0.8)); // the small ones over a pavement are weak
	}
	// What the rules say has to go with what is drawn: at the height of a chest the light in the street is a part of that in a room.
	const auto falls = [](const LampLook& look, double height, double aside) { return LightOnGround(look, height, aside); };
	const double room = falls(CeilingLamp, 323, 0);
	constexpr double Concrete = 0.30, Carpet = 0.085; // what they throw back
	std::printf("  on a floor %.1f, under a street lamp %.1f, 3 m aside %.1f, between two %.2f, under a shop lamp %.1f, a bus lamp %.1f\n", room,
		falls(StreetLamp, 530, 0), falls(StreetLamp, 530, 300), 2 * falls(StreetLamp, 530, 550), falls(PavementLamp, 206, 0), falls(VehicleLamp, 223, 0));
	EXPECT(falls(StreetLamp, 530, 0) * Concrete > 0.7 * room * Carpet && falls(StreetLamp, 530, 0) * Concrete < 1.5 * room * Carpet);
	EXPECT(falls(PavementLamp, 206, 0) * Concrete < 2.0 * room * Carpet);
	EXPECT(2 * falls(StreetLamp, 530, 550) < 0.1 * falls(StreetLamp, 530, 0));
	EXPECT_NEAR(falls(TallStreetLamp, 845, 0), falls(StreetLamp, 530, 0), 0.3);
	LightField lampsOnly = field;
	lampsOnly.Fires.clear();
	int street = 0, pavement = 0, vehicle = 0;
	for (const Block& b : city.Blocks)
	{
		if ((b.Material == Surface::Light || b.Material == Surface::WarmLight) && b.When != Moment::Before && b.Half.z <= 7.5 && std::min(b.Half.x, b.Half.y) >= 12.5)
		{
			const LampLook* look = &LookOfLamp(city, b.Box.Origin, b.Box.Z);
			const bool road = look == &StreetLamp || look == &TallStreetLamp;
			street += road;
			pavement += look == &PavementLamp;
			vehicle += look == &VehicleLamp;
			if (road)
			{
				const Vec3 foot{b.Box.Origin.x, b.Box.Origin.y, 10};
				const double under = lampsOnly.At(foot + Vec3{0, 0, 130});
				EXPECT(under > 0.45 && under < 0.85);
			}
		}
	}
	std::printf("  %d lamps over the street, %d over the pavement, %d in vehicles\n", street, pavement, vehicle);
	EXPECT(street > 8 && pavement >= 4 && vehicle >= 3); // shops, shelters and what builders left lit; the bus, the lorry and every van
	EXPECT(field.At({0, 0, 50000}) == LightField::Moonlight);

	// Neither all dark nor all bright, or light would not matter.
	int dark = 0, bright = 0;
	for (const NavNode& n : city.Nodes)
	{
		const double light = field.At(n.Position + Vec3{0, 0, 130});
		dark += light < 0.3 ? 1 : 0;
		bright += light > 0.7 ? 1 : 0;
		EXPECT(light >= LightField::Moonlight && light <= 1.0);
	}
	std::printf("  of %zu places %d are dark and %d bright\n", city.Nodes.size(), dark, bright);
	EXPECT(dark > 200 && bright > 200);

	const Vec3 fire = field.Fires[0].At, eye = fire + Vec3{1000, 0, 0};
	EXPECT(field.FireBehind(eye, fire + Vec3{300, 0, 0}) >= 0);
	EXPECT(field.FireBehind({0, 0, 50000}, {500, 0, 50000}) == -1);
}

/** Seconds to turn by an angle. Checks on the way that nothing jerks. */
double TurnSeconds(double degrees, double top, double acceleration, double dt)
{
	HeadTurn head;
	double left = degrees, before = 0.0;
	for (double t = 0.0; t < 10.0; t += dt)
	{
		double x = 0.0, y = 0.0;
		head.Step(left, 0.3 * left, top, acceleration, dt, x, y);
		const double rate = std::hypot(head.RateX, head.RateY);
		EXPECT(rate <= top + 1e-6);
		EXPECT(std::fabs(rate - before) <= acceleration * dt + 1e-6);
		before = rate;
		left -= x;
		EXPECT(left > -2.0); // hardly past it
		if (std::fabs(left) < 1.0)
		{
			return t;
		}
	}
	return 10.0;
}

/** Lifts people in lit rooms, and gives nobody away whom the rules hide. */
void TestFillLight()
{
	EXPECT(FillLight(LightField::Moonlight, 200) == 0.0 && FillLight(.3, 200) == 0.0);
	EXPECT_NEAR(FillLight(1, 200), .36, 1e-9);
	double before = 0.0;
	for (double light = 0.0; light <= 1.0; light += .05)
	{
		const double fill = FillLight(light, 200);
		EXPECT(fill >= before && fill <= .36 * light);
		EXPECT(FillLight(light, 2000) <= .31 * fill + 1e-9 && FillLight(light, 900) <= fill);
		before = fill;
	}
}

void TestTurning()
{
	std::printf("turning\n");
	for (const double dt : {1.0 / 30.0, 1.0 / 60.0, 1.0 / 144.0})
	{
		const double calm = TurnSeconds(90.0, 90.0, 260.0, dt), fight = TurnSeconds(90.0, 240.0, 1500.0, dt);
		EXPECT(calm > 1.0 && calm < 2.2);
		EXPECT(fight > 0.4 && fight < 0.9);
		EXPECT(TurnSeconds(170.0, 240.0, 1500.0, dt) > fight);
		EXPECT(TurnSeconds(5.0, 240.0, 1500.0, dt) < 0.35);
	}
	HeadTurn head;
	double x = 0.0, y = 0.0;
	head.Step(90.0, 0.0, 240.0, 1500.0, 0.0, x, y);
	EXPECT(x == 0.0 && y == 0.0);
}

void TestGlances()
{
	std::printf("glances\n");
	for (double side = 0.0; side <= 1.0; side += 0.05)
	{
		for (const bool walking : {false, true})
		{
			for (const CrewMood mood : {CrewMood::Searching, CrewMood::Hunting})
			{
				const Glance g = NextGlance(mood, walking, side, 0.5);
				EXPECT(g.Seconds > 0.4 && g.Seconds < 4.0 && std::fabs(g.YawDeg) <= (walking ? 32.0 : 85.0));
			}
		}
	}
	EXPECT(NextGlance(CrewMood::Searching, false, 0.5, 0.5).YawDeg == 0.0);
	EXPECT(NextGlance(CrewMood::Searching, false, 0.0, 0.5).YawDeg < 0.0 && NextGlance(CrewMood::Searching, false, 1.0, 0.5).YawDeg > 0.0);
	EXPECT(NextGlance(CrewMood::Hunting, false, 1.0, 0.5).Seconds < NextGlance(CrewMood::Searching, false, 1.0, 0.5).Seconds);
}

void TestFront()
{
	// Two mates to the east hold him there, whoever comes from the north is already at his side.
	const Vec3 front = FrontOf({0, 0, 0}, {0, 900, 0}, {{500, 40, 0}, {900, -60, 0}});
	EXPECT(front.x > 0.99 && std::fabs(front.y) < 0.1);
	EXPECT(FrontOf({0, 0, 0}, {0, 900, 0}, {}).y > 0.99);                            // alone: from him
	EXPECT(FrontOf({0, 0, 0}, {0, 900, 0}, {{500, 0, 0}, {-500, 0, 0}}).y > 0.99);     // they stand on both sides
	EXPECT(IsSpared(1.0, false) && !IsSpared(1.0, true) && !IsSpared(6.5, false));
}

void TestWayRound()
{
	std::printf("the way round\n");
	// He stands at 0 and looks along x to somebody at 900. One way leads straight to him, one around through y = 800.
	std::vector<NavNode> nodes;
	const auto add = [&](double x, double y, std::vector<int> links) { NavNode n{}; n.Position = {x, y, 0}; n.Links = std::move(links); nodes.push_back(n); };
	add(900, 0, {1, 2});     // 0, the start
	add(400, 0, {0, 6});     // 1, straight at him
	add(900, 800, {0, 3});   // 2
	add(0, 800, {2, 4});     // 3, at his side
	add(-600, 800, {3, 5});  // 4
	add(-600, 0, {4, 6});    // 5
	add(-300, 0, {5, 1});    // 6
	const std::vector<int> way = WayRound(nodes, 0, {0, 0, 0}, {1, 0, 0});
	EXPECT(way == (std::vector<int>{0, 2, 3}));
	for (const int node : way)
	{
		EXPECT(node != 1);
	}
	nodes[2].Links = {0};
	EXPECT(WayRound(nodes, 0, {0, 0, 0}, {1, 0, 0}).empty()); // only the way through his sight is left
	nodes[2].Links = {0, 3};
	nodes[2].Position.y = 4000;
	EXPECT(WayRound(nodes, 0, {0, 0, 0}, {1, 0, 0}).empty()); // too far
	EXPECT(WayRound(nodes, -1, {0, 0, 0}, {1, 0, 0}).empty());
}

void TestTogether()
{
	std::printf("together\n");
	EXPECT(WaitsForMate(120, 10, 100, 170, 0.0));
	EXPECT(!WaitsForMate(-120, 10, 100, 170, 0.0)); // he is behind
	EXPECT(!WaitsForMate(120, 90, 100, 170, 0.0));  // or beside
	EXPECT(!WaitsForMate(120, 10, -200, 170, 0.0)); // or coming, then waiting blocks both
	EXPECT(!WaitsForMate(120, 10, 0, 170, 2.0));

	FlankFacts f;
	f.SinceSeen = 3.0;
	f.SinceNews = 1.0;
	f.WayToGo = 800.0;
	f.PostToEnemy = 900.0;
	EXPECT(!GoesRound(f)); // nobody holds the front
	f.MateBusy = true;
	EXPECT(GoesRound(f));
	for (int n = 0; n < 4; ++n)
	{
		FlankFacts no = f;
		no.SomebodyGoes = n == 0;
		no.Hurt = n == 1;
		no.SinceSeen = n == 2 ? 0.0 : no.SinceSeen;
		no.SinceNews = n == 3 ? 30.0 : no.SinceNews;
		EXPECT(!GoesRound(no));
	}
	// Six seconds without a sight of him while a mate holds the edge.
	FlankFacts idle = f;
	idle.MateBusy = false;
	idle.EdgeHeld = true;
	EXPECT(!GoesRound(idle));
	idle.SinceSeen = IdleSeconds + 0.5;
	EXPECT(GoesRound(idle));
	idle.EdgeHeld = false;
	EXPECT(!GoesRound(idle));
	EXPECT(KeepsHeadsDown(2.0, 25, 30, true) && !KeepsHeadsDown(2.0, 25, 30, false));
	EXPECT(!KeepsHeadsDown(2.0, 8, 30, true) && !KeepsHeadsDown(0.0, 30, 30, true) && !KeepsHeadsDown(20.0, 30, 30, true));
	EXPECT(SuppressHeight > 200.0); // over the head of somebody who stands

	// The same place again: two looks are free, then something happens, and not always the same.
	FlankFacts alone;
	alone.SinceSeen = 0.5;
	alone.SinceNews = 0.5;
	alone.WayToGo = 900.0;
	alone.PostToEnemy = 900.0;
	EXPECT(!GoesRound(alone));
	alone.Looks = StaleLooks;
	EXPECT(GoesRound(alone));
	CornerFacts corner;
	corner.SinceSeen = 0.5;
	corner.DistanceCm = 900.0;
	corner.Rounds = corner.CanGoRound = corner.SameFloor = true;
	for (int looks = 1; looks <= 6; ++looks)
	{
		corner.Looks = looks;
		int answers[4] = {};
		for (int i = 0; i < 100; ++i)
		{
			++answers[static_cast<int>(AnswerCorner(corner, (i + 0.5) / 100.0))];
		}
		EXPECT(answers[0] == (looks < StaleLooks ? 100 : 0));
		EXPECT(looks < StaleLooks || (answers[1] >= 30 && answers[2] >= 15 && answers[3] >= 10));
	}
	CornerFacts held = corner;
	held.SomebodyMoves = true; // the others keep the edge under fire
	EXPECT(AnswerCorner(held, 0.0) == CornerAnswer::EdgeFire);
	held = corner;
	held.Hurt = true;
	EXPECT(AnswerCorner(held, 0.0) == CornerAnswer::EdgeFire);
	held = corner;
	held.CanGoRound = held.SameFloor = false;
	EXPECT(AnswerCorner(held, 0.0) == CornerAnswer::EdgeFire);
	held = corner;
	held.Rounds = false;
	EXPECT(AnswerCorner(held, 0.0) == CornerAnswer::Wait);
	held = corner;
	held.SinceSeen = 0.1;
	EXPECT(AnswerCorner(held, 0.0) == CornerAnswer::Wait);
	held.SinceSeen = 0.2; // jiggling does not keep the answer away
	EXPECT(AnswerCorner(held, 0.99) == CornerAnswer::EdgeFire);
	held.Looks = StaleLooks;
	EXPECT(AnswerCorner(held, 0.99) == CornerAnswer::Wait);

	EXPECT(PeekRest(0.9, 0.5) > PeekRest(0.1, 0.5));
	EXPECT(PeekRest(0.0, 0.0) >= 0.5 && PeekRest(1.0, 1.0) < 3.5);
	EXPECT(PeekStay(0.0) >= 1.0 && PeekStay(1.0) < 3.0);
}
}

int main()
{
	const CityLayout city;
	TestLightField(city);
	TestFillLight();
	TestTurning();
	TestGlances();
	TestTogether();
	TestFront();
	TestWayRound();
	return Report();
}
