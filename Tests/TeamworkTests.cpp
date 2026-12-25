// Fear has to show and pass, and the crew must not get in each other's way.
#include "Check.h"
#include "CrewCalls.h"
#include "CrewSense.h"
#include "Teamwork.h"

using namespace PeakCore;

namespace
{
void TestNerve()
{
	std::printf("nerve\n");
	Nerve calm;
	EXPECT(calm.Stress() == 0.0 && calm.IsSteady() && !calm.WantsCover() && calm.Rest() == 1.0 && calm.Stay() == 1.0 && calm.Wander() == 1.0);
	Nerve close, wide;
	close.Passes(10.0);
	wide.Passes(140.0);
	EXPECT(close.Stress() > wide.Stress() && wide.Stress() > 0.0 && !close.WantsCover());
	EXPECT(!wide.WantsCover());
	// The second close one sends him to cover, a burst and he ducks.
	int bullets = 0;
	for (; !close.WantsCover(); ++bullets) { close.Passes(30.0); }
	EXPECT(bullets == 1);
	for (; !close.Ducks(); ++bullets) { close.Passes(30.0); }
	EXPECT(bullets <= 4);
	for (int i = 0; i < 100; ++i) { close.Passes(0.0); }
	EXPECT(close.Stress() <= 1.0 && close.Rest() < 2.0 && close.Stay() > 0.6 && close.Wander() <= 1.5);
	Nerve hit;
	hit.IsHit();
	EXPECT(hit.WantsCover());
	Nerve near, far;
	near.MateFalls(200.0);
	far.MateFalls(1500.0);
	EXPECT(near.WantsCover() && !far.WantsCover());

	// In cover he comes back within a few seconds, in the open it takes longer, and nobody stays frightened.
	const auto steady = [](Nerve n, bool covered) { double t = 0.0; for (; !n.IsSteady() && t < 60.0; t += 0.1) { n.Step(0.1, covered); } return t; };
	EXPECT(steady(close, true) > 2.0 && steady(close, true) < 6.0 && steady(close, false) > 1.5 * steady(close, true) && steady(close, false) < 12.0);
	Nerve slow = close, quick = close;
	slow.Step(1.0, true);
	for (int i = 0; i < 100; ++i) { quick.Step(0.01, true); }
	EXPECT_NEAR(slow.Stress(), quick.Stress(), 1e-9);
}

/** Coming out elsewhere has to be worth it, and standing in the open must not become safe. */
void TestWrongPlace()
{
	std::printf("another edge\n");
	const auto seconds = [](double off, double share, double range)
	{
		double danger = -WrongPlace(off), t = 0.0;
		for (; danger < DangerNeeded(0.5) && t < 10.0; t += 0.01) { danger = StepDanger(danger, DangerRate(share, range, 0.0), 0.01); }
		return t;
	};
	EXPECT(WrongPlace(0.0) == 0.0);
	for (double off = 0.0; off < 20.0; off += 1.0) { EXPECT(WrongPlace(off + 1.0) >= WrongPlace(off)); }
	EXPECT(seconds(0.0, 1.0, 900.0) < 0.5);
	const double door = std::atan2(100.0, 600.0) * RadToDeg, crouch = std::atan2(48.0, 600.0) * RadToDeg;
	std::printf("  a head at 6 m: the same edge %.2f s, low %.2f s, the other side of a door %.2f s\n", seconds(0, 0.15, 600), seconds(crouch, 0.15, 600), seconds(door, 0.15, 600));
	EXPECT(seconds(door, 0.15, 600.0) > 1.3 * seconds(0.0, 0.15, 600.0));
	EXPECT(seconds(crouch, 0.15, 600.0) > 1.08 * seconds(0.0, 0.15, 600.0));
	EXPECT(seconds(20.0, 1.0, 900.0) < 0.7);
	EXPECT(StepDanger(-0.5, 0.0, 1.0) <= 0.0 && StepDanger(-0.5, 0.0, 1.0) > -0.1);
}

void TestCrossing()
{
	std::printf("the line of fire\n");
	const Vec3 gun{0, 0, 0}, target{1000, 0, 0};
	EXPECT(CrossesFire({500, -120, 0}, {0, 1, 0}, 110, gun, target));
	EXPECT(!CrossesFire({500, -120, 0}, {0, -1, 0}, 110, gun, target)); // away from it
	EXPECT(!CrossesFire({500, -120, 0}, {1, 0, 0}, 110, gun, target));  // along it
	EXPECT(!CrossesFire({500, 20, 0}, {0, 1, 0}, 110, gun, target));    // in it: out again
	EXPECT(!CrossesFire({-80, -120, 0}, {0, 1, 0}, 110, gun, target));  // behind the shooter
	EXPECT(!CrossesFire({1600, -120, 0}, {0, 1, 0}, 110, gun, target));
	EXPECT(!CrossesFire({500, -120, 0}, {0, 1, 0}, 110, gun, gun));
}

void TestCalls()
{
	for (int i = 0; i < static_cast<int>(CrewCall::Count); ++i)
	{
		const CrewCall call = static_cast<CrewCall>(i);
		EXPECT(LoudnessOf(call) > 0.5f && LoudnessOf(call) <= 1.0f && WaitsToCall(call) >= 0.4 && WaitsToCall(call) < 2.0);
	}
	EXPECT(CaughtOut(true) > CaughtOut(false) && CaughtOut(true) * ReactionSeconds(1.0) < 1.4);
}
}

namespace
{
void TestHolding()
{
	std::printf("holding and going\n");
	for (double roll = 0.0; roll <= 1.0; roll += 0.25)
	{
		HoldFacts first, other, alone;
		first.First = first.HasLine = other.HasLine = alone.HasLine = alone.Alone = true;
		EXPECT(HoldSeconds(first, 1.0) < HoldSeconds(other, roll)); // he goes while the others still watch
		EXPECT(HoldSeconds(alone, roll) > HoldSeconds(first, roll));
		HoldFacts blind = other, scared = other;
		blind.HasLine = false;
		scared.Stress = 0.8;
		EXPECT(HoldSeconds(blind, roll) < HoldSeconds(other, roll)); // nothing to watch from here
		EXPECT(HoldSeconds(scared, roll) > HoldSeconds(other, roll));
	}
	const Candidate close{400.0, 0.0, false}, away{900.0, 0.0, false}, scared{400.0, 0.9, false}, hurt{200.0, 0.0, true};
	EXPECT(GoesFirst(close, {away}) && !GoesFirst(away, {close}));
	EXPECT(GoesFirst(away, {scared}) && !GoesFirst(scared, {away}));
	EXPECT(GoesFirst(away, {hurt}) && !GoesFirst(hurt, {away}));
	EXPECT(!GoesFirst(hurt, {}));
	EXPECT(EmptyLookSeconds < 1.0 && HelpsAfterSeconds < 0.5);
}

void TestSearch()
{
	std::printf("where to look next\n");
	// A corridor of nine places, 400 cm apart. He was lost in the middle.
	std::vector<NavNode> nodes(9);
	for (int i = 0; i < 9; ++i)
	{
		nodes[static_cast<size_t>(i)].Position = {400.0 * i, 0.0, 0.0};
		if (i > 0) { nodes[static_cast<size_t>(i)].Links.push_back(i - 1); }
		if (i < 8) { nodes[static_cast<size_t>(i)].Links.push_back(i + 1); }
	}
	const auto even = []() { return 0.5; };
	const Vec3 me = nodes[4].Position;
	const int free = NextPlace(nodes, 4, 5.0, me, {}, {}, even);
	EXPECT(free == 3 || free == 5); // the next one, and not where he stands
	EXPECT(NextPlace(nodes, 4, 5.0, me, {{nodes[3].Position, 1.0}}, {}, even) == 5);
	EXPECT(NextPlace(nodes, 4, 5.0, me, {{nodes[5].Position, 1.0}}, {}, even) == 3);
	EXPECT(NextPlace(nodes, 4, 5.0, me, {}, {nodes[2].Position}, even) == 5); // a mate looks there
	EXPECT(NextPlace(nodes, 4, 5.0, me, {{nodes[3].Position, 30.0}, {nodes[5].Position, 2.0}}, {}, even) == 3); // long ago
	EXPECT(NextPlace(nodes, -1, 5.0, me, {}, {}, even) == -1);
	// Nobody looks where he cannot be yet.
	const int soon = NextPlace(nodes, 0, 0.0, nodes[8].Position, {}, {}, even);
	EXPECT(soon >= 0 && soon <= 2);
	// Six looks in a row see six places.
	std::vector<LookedAt> looked;
	std::vector<bool> seen(9, false);
	Vec3 at = me;
	for (int i = 0; i < 6; ++i)
	{
		const int next = NextPlace(nodes, 4, 8.0 + 2.0 * i, at, looked, {}, even);
		EXPECT(next >= 0 && !seen[static_cast<size_t>(next)]);
		if (next < 0) { break; }
		seen[static_cast<size_t>(next)] = true;
		at = nodes[static_cast<size_t>(next)].Position;
		for (LookedAt& l : looked) { l.Ago += 2.0; }
		looked.push_back({at, 0.0});
	}
}

void TestHisReload()
{
	std::printf("his reload\n");
	ReloadFacts f;
	f.DistanceCm = 600.0;
	f.SameFloor = f.Rounds = true;
	EXPECT(RushesReload(f, 0.2) && !RushesReload(f, 0.8)); // not every time
	const auto never = [](ReloadFacts g) { EXPECT(!RushesReload(g, 0.0)); };
	ReloadFacts g = f; g.DistanceCm = 1500.0; never(g);
	g = f; g.SameFloor = false; never(g);
	g = f; g.Rounds = false; never(g);
	g = f; g.Hurt = true; never(g);
	g = f; g.SomebodyMoves = true; never(g);
	g = f; g.Stress = 0.5; never(g);
	EXPECT(ReloadHeardAfter(0.0) > 0.3 && ReloadHeardAfter(1.0) < ReloadUsefulSeconds);
}
}

int main()
{
	TestNerve();
	TestWrongPlace();
	TestCrossing();
	TestCalls();
	TestHolding();
	TestSearch();
	TestHisReload();
	return Report();
}
