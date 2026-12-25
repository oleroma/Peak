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

int main()
{
	TestNerve();
	TestWrongPlace();
	TestCrossing();
	TestCalls();
	return Report();
}
