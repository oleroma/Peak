// The crew has to be beatable by listening, leaning and hiding. These checks hold the rules to that.
#include "Check.h"
#include "CrewSense.h"

using namespace PeakCore;

namespace
{
/** Seconds of looking until awareness reaches a level, or 60. */
double TimeTo(double level, const Sighting& s, CrewMood mood)
{
	double awareness = 0.0;
	constexpr double Dt = 0.05;
	for (int i = 0; i < 1200; ++i)
	{
		awareness = StepAwareness(awareness, NoticeRate(s, mood), 0.0, Dt);
		if (awareness >= level)
		{
			return (i + 1) * Dt;
		}
	}
	return 60.0;
}

bool Hears(Noise noise, double across, double heightDifference, double speed = 0.0, bool low = false)
{
	const double range = HearingRange(noise, FloorsBetween(0.0, heightDifference, 360.0), speed, low);
	return Loudness(std::hypot(across, heightDifference), range) > 0.0;
}

void TestSight()
{
	std::printf("sight\n");
	const CrewMood calm = CrewMood::Searching;
	const Sighting walker{1000.0, 0.0, 1.0, 330.0, false};
	const double open = TimeTo(1.0, walker, calm);
	EXPECT(open > 0.6 && open < 1.5);

	Sighting s = walker;
	s.DistanceCm = 4000.0;
	EXPECT(TimeTo(1.0, s, calm) > 3.0 * open);
	s.DistanceCm = SightRangeCm + 1.0;
	EXPECT(NoticeRate(s, calm) == 0.0);

	s = walker;
	s.OffAxisDeg = 50.0;
	EXPECT(NoticeRate(s, calm) < 0.5 * NoticeRate(walker, calm) && NoticeRate(s, calm) > 0.0);
	s.OffAxisDeg = 90.0;
	EXPECT(NoticeRate(s, calm) == 0.0);
	s.DistanceCm = 100.0;
	EXPECT(NoticeRate(s, calm) > 0.0); // bumping into someone from behind

	s = walker;
	s.Low = true;
	EXPECT(NoticeRate(s, calm) < NoticeRate(walker, calm));
	s = walker;
	s.SpeedCmS = 0.0;
	EXPECT(NoticeRate(s, calm) < NoticeRate(walker, calm));
	s.Exposed = 0.0;
	EXPECT(NoticeRate(s, CrewMood::Fighting) == 0.0);

	// Leaning out to look at someone 15 m away leaves time for it, and a glimpse comes well before being recognised.
	EXPECT_NEAR(ExposedShare(true, true, true, true), 1.0, 1e-9);
	const Sighting leaning{1500.0, 0.0, ExposedShare(true, true, false, false), 0.0, false};
	Sighting standing = leaning;
	standing.Exposed = 1.0;
	EXPECT(TimeTo(1.0, leaning, calm) > 3.0);
	EXPECT(TimeTo(1.0, leaning, calm) > 1.5 * TimeTo(1.0, standing, calm));
	EXPECT(TimeTo(GlimpseAt, leaning, calm) > 1.0);
	EXPECT(TimeTo(1.0, leaning, calm) - TimeTo(GlimpseAt, leaning, calm) > 1.0);
	Sighting peeking = leaning;
	peeking.Exposed = ExposedShare(true, false, false, false);
	EXPECT(TimeTo(1.0, peeking, calm) > TimeTo(1.0, leaning, calm));

	// An alarmed crew is quicker, but never instant, not even face to face.
	EXPECT(NoticeRate(walker, CrewMood::Suspicious) > NoticeRate(walker, calm));
	EXPECT(NoticeRate(walker, CrewMood::Calming) > NoticeRate(walker, calm));
	EXPECT(NoticeRate(walker, CrewMood::Hunting) > NoticeRate(walker, CrewMood::Suspicious));
	EXPECT(TimeTo(1.0, {0.0, 0.0, 1.0, 620.0, false}, CrewMood::Fighting) >= 0.25);

	EXPECT_NEAR(StepAwareness(0.8, 0.0, 1.0, 0.5), 0.8, 1e-9); // one step behind a pillar changes nothing
	EXPECT_NEAR(StepAwareness(0.8, 0.0, 2.0, 0.5), 0.7, 1e-9);
	EXPECT_NEAR(StepAwareness(0.05, 0.0, 2.0, 5.0), 0.0, 1e-9);
	EXPECT_NEAR(StepAwareness(0.9, 4.0, 0.0, 1.0), 1.0, 1e-9);
}

void TestHearing()
{
	std::printf("hearing\n");
	EXPECT(FloorsBetween(0.0, 200.0, 360.0) == 0);
	EXPECT(FloorsBetween(360.0, 0.0, 360.0) == 1);
	EXPECT(FloorsBetween(0.0, 1080.0, 360.0) == 3);

	EXPECT(Hears(Noise::Gunshot, 8000.0, 0.0));
	EXPECT(Hears(Noise::Gunshot, 1000.0, 1080.0));
	EXPECT(!Hears(Noise::Gunshot, 0.0, 10.0 * 360.0));

	EXPECT(Hears(Noise::Steps, 1800.0, 0.0, 620.0));       // running
	EXPECT(Hears(Noise::Steps, 500.0, 360.0, 620.0));      // running overhead
	EXPECT(!Hears(Noise::Steps, 0.0, 720.0, 620.0));       // two floors are enough
	EXPECT(!Hears(Noise::Steps, 1800.0, 0.0, 330.0));      // walking
	EXPECT(!Hears(Noise::Steps, 500.0, 0.0, 170.0, true)); // sneaking past
	EXPECT(Hears(Noise::Steps, 120.0, 0.0, 170.0, true));
	EXPECT(!Hears(Noise::Steps, 50.0, 0.0, 0.0));          // standing still
	EXPECT(Hears(Noise::Shout, 2000.0, 0.0) && !Hears(Noise::Shout, 2000.0, 360.0));

	EXPECT(GuessError(1.0) < GuessError(0.1));
	EXPECT_NEAR(Loudness(0.0, 100.0), 1.0, 1e-9);
	EXPECT_NEAR(Loudness(10.0, 0.0), 0.0, 1e-9);
}

void TestShooting()
{
	std::printf("shooting\n");
	for (const double roll : {0.0, 0.5, 1.0})
	{
		EXPECT(ReactionSeconds(false, roll) > ReactionSeconds(true, roll));
		EXPECT(ReactionSeconds(true, roll) >= 0.25);
	}
	// The first shot passes a body by at any range, a long look finds it.
	for (const double range : {250.0, 500.0, 1000.0, 3000.0})
	{
		const double first = std::tan(MissDeg(0.0, range, false) * DegToRad) * range;
		EXPECT(first > 50.0);
		EXPECT(std::tan(MissDeg(5.0, range, false) * DegToRad) * range < 10.0);
		EXPECT(MissDeg(0.5, range, false) < MissDeg(0.0, range, false));
		EXPECT(MissDeg(0.0, range, true) < 0.5 * MissDeg(0.0, range, false));
	}
	EXPECT(WanderDeg(1000.0, 600.0, false) > WanderDeg(1000.0, 0.0, false));
	EXPECT(WanderDeg(3000.0, 0.0, false) > WanderDeg(1000.0, 0.0, false));
	EXPECT(WanderDeg(1000.0, 0.0, true) > WanderDeg(1000.0, 0.0, false));
	EXPECT(TrackLeft(3.0, 2.0) < 1.0 && TrackLeft(3.0, 0.0) == 3.0);

	// Walking into an unaware man's view at 10 m: over two seconds before a bullet can hit, and not for ever.
	const double seen = TimeTo(1.0, {1000.0, 0.0, 1.0, 330.0, false}, CrewMood::Searching) + ReactionSeconds(false, 0.5);
	double track = 0.0;
	while (std::tan(MissDeg(track, 1000.0, false) * DegToRad) * 1000.0 > 25.0)
	{
		track += 0.05;
	}
	EXPECT(seen + track > 2.0 && seen + track < 5.0);

	// A corner they already aim at: half a second is safe from the settled aim, a whole one is not.
	EXPECT(IsExpected(CrewMood::Hunting, 3.0, 5.0) && IsExpected(CrewMood::Fighting, 1.0, 5.0));
	EXPECT(!IsExpected(CrewMood::Searching, 0.0, 0.0) && !IsExpected(CrewMood::Suspicious, 0.0, 0.0));
	EXPECT(!IsExpected(CrewMood::Hunting, 60.0, 0.0) && !IsExpected(CrewMood::Hunting, 1.0, 60.0));
	for (const double range : {600.0, 900.0, 1200.0})
	{
		const double early = std::max(0.5 - ReactionSeconds(true, 0.5), 0.0), late = 1.2 - ReactionSeconds(true, 0.5);
		EXPECT(std::tan(MissDeg(early, range, true) * DegToRad) * range > 15.0);
		EXPECT(std::tan(MissDeg(late, range, true) * DegToRad) * range < 6.0);
		// A head at that corner is recognised at a glance, and the settled gun stays on it.
		EXPECT(ExpectedRate(NoticeRate({range, 0.0, 0.2, 0.0, false}, CrewMood::Hunting), range) * 0.17 > 1.0);
		EXPECT(std::tan(WaitingWanderDeg(1.0, range, 0.0) * DegToRad) * range < 12.0);
		EXPECT(WaitingWanderDeg(0.0, range, 0.0) == WanderDeg(range, 0.0, false));
	}

	EXPECT(BurstRounds(500.0, 0.0) == 4 && BurstRounds(500.0, 1.0) == 7);
	EXPECT(BurstRounds(5000.0, 1.0) == 3);
	EXPECT(BurstPause(5000.0, 0.5) > BurstPause(300.0, 0.5));
}

void TestMoods()
{
	std::printf("moods\n");
	constexpr CrewMood All[] = {CrewMood::Searching, CrewMood::Suspicious, CrewMood::Fighting, CrewMood::Hunting, CrewMood::Calming};
	CrewFacts sees;
	sees.SeesEnemy = true;
	sees.SinceSeen = sees.SinceNews = 0.0;
	for (const CrewMood mood : All)
	{
		EXPECT(NextMood(mood, sees) == CrewMood::Fighting);
	}

	CrewFacts clue;
	clue.Clue = true;
	clue.SinceNews = 0.0;
	EXPECT(NextMood(CrewMood::Searching, {}) == CrewMood::Searching);
	EXPECT(NextMood(CrewMood::Searching, clue) == CrewMood::Suspicious);
	EXPECT(NextMood(CrewMood::Calming, clue) == CrewMood::Suspicious);
	EXPECT(NextMood(CrewMood::Hunting, clue) == CrewMood::Hunting); // a noise does not calm anyone
	CrewFacts threat = clue;
	threat.Threat = true;
	EXPECT(NextMood(CrewMood::Searching, threat) == CrewMood::Hunting);
	EXPECT(NextMood(CrewMood::Suspicious, threat) == CrewMood::Hunting);

	CrewFacts looking;
	looking.SinceNews = 10.0;
	EXPECT(NextMood(CrewMood::Suspicious, looking) == CrewMood::Suspicious);
	looking.LookedAround = 6.0;
	EXPECT(NextMood(CrewMood::Suspicious, looking) == CrewMood::Calming);
	looking.Clue = true;
	EXPECT(NextMood(CrewMood::Suspicious, looking) == CrewMood::Suspicious);
	CrewFacts unreachable;
	unreachable.SinceNews = 40.0;
	EXPECT(NextMood(CrewMood::Suspicious, unreachable) == CrewMood::Calming);

	// Someone who gets away is hunted, then given up, and in the end forgotten.
	CrewMood mood = CrewMood::Fighting;
	double inMood = 0.0, hunted = -1.0, calmed = -1.0, searched = -1.0;
	for (double t = 0.0; t < 120.0; t += 0.15)
	{
		CrewFacts facts;
		facts.SinceSeen = facts.SinceNews = t;
		facts.InMood = inMood;
		const CrewMood next = NextMood(mood, facts);
		inMood = next == mood ? inMood + 0.15 : 0.0;
		if (next != mood)
		{
			(next == CrewMood::Hunting ? hunted : next == CrewMood::Calming ? calmed : searched) = t;
		}
		mood = next;
	}
	EXPECT(hunted > 2.0 && calmed > hunted + 10.0 && searched > calmed + 10.0);
	EXPECT(searched < 60.0);
	EXPECT(IsCalm(CrewMood::Searching) && IsCalm(CrewMood::Calming) && !IsCalm(CrewMood::Suspicious) && !IsCalm(CrewMood::Hunting));
}

void TestSearch()
{
	std::printf("search\n");
	EXPECT(LeaderOf(0) == -1 && LeaderOf(1) == 0 && LeaderOf(2) == -1 && LeaderOf(3) == 2);
	// From far away straight to the player's part of the building, but not to the player's floor.
	EXPECT_NEAR(NextFloorHeight(0.0, 3600.0, 360.0, 0.5), 3600.0 - 720.0, 1e-9);
	EXPECT_NEAR(NextFloorHeight(7200.0, 3600.0, 360.0, 0.5), 3600.0 + 720.0, 1e-9);
	// Nearby one floor at a time, mostly the right way.
	EXPECT_NEAR(NextFloorHeight(3240.0, 3600.0, 360.0, 0.3), 3600.0, 1e-9);
	EXPECT_NEAR(NextFloorHeight(3240.0, 3600.0, 360.0, 0.9), 2880.0, 1e-9);
	EXPECT_NEAR(NextFloorHeight(3960.0, 3600.0, 360.0, 0.3), 3600.0, 1e-9);
}
}

int main()
{
	TestSight();
	TestHearing();
	TestShooting();
	TestMoods();
	TestSearch();
	return Report();
}
