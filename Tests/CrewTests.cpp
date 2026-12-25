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
	EXPECT_NEAR(Noticeable(1.0), 1.0, 1e-9);
	// Popping out for a moment at the same place, over and over, is answered. The first two times are not.
	double danger = 0.0;
	int shot = 0;
	for (int peek = 1; peek <= 6 && shot == 0; ++peek)
	{
		for (int i = 0; i < 20; ++i) { danger = StepDanger(danger, DangerRate(0.19, 900.0, peek - 1), 0.01); }
		shot = danger >= DangerNeeded(0.5) ? peek : 0;
		for (int i = 0; i < 100; ++i) { danger = StepDanger(danger, 0.0, 0.01); }
	}
	EXPECT(shot >= 3 && shot <= 5);
	EXPECT(Noticeable(0.0) == 0.0);
	const Sighting leaning{1500.0, 0.0, Noticeable(0.3), 0.0, false};
	Sighting standing = leaning;
	standing.Exposed = 1.0;
	EXPECT(TimeTo(1.0, leaning, calm) > 3.0);
	EXPECT(TimeTo(1.0, leaning, calm) > 1.5 * TimeTo(1.0, standing, calm));
	EXPECT(TimeTo(GlimpseAt, leaning, calm) > 1.0);
	EXPECT(TimeTo(1.0, leaning, calm) - TimeTo(GlimpseAt, leaning, calm) > 1.0);
	Sighting peeking = leaning;
	peeking.Exposed = Noticeable(0.05);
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

	EXPECT(Hears(Noise::Reload, 600.0, 0.0));
	EXPECT(!Hears(Noise::Reload, 1200.0, 0.0));
	EXPECT(!Hears(Noise::Reload, 200.0, 360.0));          // not through a floor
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
		EXPECT(ReactionSeconds(roll) >= 0.5);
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
	const double seen = TimeTo(1.0, {1000.0, 0.0, 1.0, 330.0, false}, CrewMood::Searching) + ReactionSeconds(0.5);
	double track = 0.0;
	while (std::tan(MissDeg(track, 1000.0, false) * DegToRad) * 1000.0 > 25.0)
	{
		track += 0.05;
	}
	EXPECT(seen + track > 2.0 && seen + track < 5.0);

	EXPECT(IsExpected(CrewMood::Hunting, 3.0, 5.0) && IsExpected(CrewMood::Fighting, 1.0, 5.0));
	EXPECT(!IsExpected(CrewMood::Searching, 0.0, 0.0) && !IsExpected(CrewMood::Suspicious, 0.0, 0.0));
	EXPECT(!IsExpected(CrewMood::Hunting, 60.0, 0.0) && !IsExpected(CrewMood::Hunting, 1.0, 60.0));

	EXPECT(BurstRounds(500.0, 0.0) == 4 && BurstRounds(500.0, 1.0) == 7);
	EXPECT(BurstRounds(5000.0, 1.0) == 3);
	EXPECT(BurstPause(5000.0, 0.5) > BurstPause(300.0, 0.5));
}

/** The less they see and the shorter it lasts, the smaller the chance to be hit. */
void TestDangerOfPeeking()
{
	std::printf("peeking\n");
	constexpr double Head = 0.1, Lean = 0.3, Half = 0.5, Whole = 1.0, Dt = 0.01;
	const auto after = [](double share, double seconds, double range, int repeats = 0)
	{
		double danger = 0.0;
		for (double t = 0.0; t < seconds - 1e-9; t += Dt)
		{
			danger = StepDanger(danger, DangerRate(share, range, repeats), Dt);
		}
		return danger;
	};
	const auto errorCm = [](double danger, double range) { return std::tan(MissDeg(std::max(danger - 1.0, 0.0), range, true) * DegToRad) * range; };
	for (const double range : {600.0, 1200.0})
	{
		EXPECT(after(Head, 0.3, range) < 0.5);  // a sliver for a moment
		EXPECT(after(Lean, 0.3, range) < 0.85); // no shot yet, even from the quickest
		EXPECT(after(Half, 1.0, range) > 1.5 && errorCm(after(Half, 1.0, range), range) < 14.0);
		EXPECT(after(Whole, 1.0, range) > 2.2 && errorCm(after(Whole, 1.0, range), range) < 8.0);
		for (double seconds = 0.1; seconds < 1.0; seconds += 0.1)
		{
			EXPECT(after(Head, seconds, range) < after(Lean, seconds, range));
			EXPECT(after(Lean, seconds, range) < after(Half, seconds, range));
			EXPECT(after(Lean, seconds, range) < after(Lean, seconds + 0.1, range));
		}
	}
	EXPECT(after(Lean, 0.5, 600.0) > after(Lean, 0.5, 1200.0));
	EXPECT(after(Lean, 0.5, 900.0, 2) > 1.3 * after(Lean, 0.5, 900.0)); // the same corner again
	EXPECT(StepDanger(1.0, 0.0, 1.0) < 0.05);
	// Standing, crouched, standing again at one edge is no way out: the fifth look is answered at the latest.
	const Vec3 watcher{0, 0, 160};
	for (const double low : {112.0, 160.0})
	{
		PlaceMemory place;
		double danger = 0.0;
		int answered = 0;
		for (int peek = 1; peek <= 5 && !answered; ++peek)
		{
			place.Appears(watcher, {900, peek % 2 ? 0.0 : 15.0, peek % 2 ? 160.0 : low}, 1.0);
			for (int i = 0; i < 40; ++i) { danger = StepDanger(danger, DangerRate(0.4, 900.0, place.Repeats), 0.01); }
			answered = danger >= DangerNeeded(1.0) ? peek : 0;
			danger = StepDanger(danger, 0.0, 1.0);
		}
		EXPECT(answered > 1);
	}
	PlaceMemory place;
	place.Appears(watcher, {900, 0, 160}, 1.0);
	place.Appears(watcher, {900, 0, 160}, 1.0);
	EXPECT(place.Repeats == 1.0);
	place.Appears(watcher, {900, 120, 160}, 1.0);
	EXPECT(place.Repeats == 0.0); // another edge
	place.Appears(watcher, {900, 120, 160}, 60.0);
	EXPECT(place.Repeats == 0.0); // long ago
	for (int post = 0; post < 12; ++post)
	{
		place.Appears(watcher, {900, 200.0 + 45.0 * post, 160}, 0.4);
		EXPECT(place.Repeats <= 1.0); // walking past posts
	}
	// In the dark the first look is as safe as ever, but not the same edge again and again.
	const double dark = Clearness({0.12}, 1000.0);
	EXPECT(WatchedClearness(dark, 0.0) == dark && WatchedClearness(1.1, 3.0) == 1.1);
	for (const bool knows : {false, true})
	{
		PlaceMemory edge;
		double danger = 0.0;
		int answered = 0;
		for (int peek = 1; peek <= 20 && !answered; ++peek)
		{
			edge.Appears(watcher, {1000, 0, 160}, 1.0);
			const double clear = knows ? WatchedClearness(dark, edge.Repeats) : dark;
			for (int i = 0; i < 20; ++i) { danger = StepDanger(danger, clear * DangerRate(0.19, 1000.0, edge.Repeats), 0.01); }
			answered = danger >= DangerNeeded(1.0) ? peek : 0;
			danger = StepDanger(danger, 0.0, 1.0);
		}
		EXPECT(knows ? answered > 3 && answered <= 8 : answered == 0);
	}
	// Any time in cover: no rhythm of 0.2 s looks at 19 % stays free.
	for (const double in : {0.15, 0.2, 0.25, 0.3, 0.35, 0.6, 1.0})
	{
		PlaceMemory rhythm;
		double danger = 0.0;
		int answered = 0;
		for (int peek = 1; peek <= 6 && !answered; ++peek)
		{
			rhythm.Appears(watcher, {900, 0, 160}, peek == 1 ? 10.0 : in);
			for (int i = 0; i < 20; ++i) { danger = StepDanger(danger, DangerRate(0.19, 900.0, rhythm.Repeats), 0.01); }
			answered = danger >= DangerNeeded(1.0) ? peek : 0;
			danger = StepDanger(danger, 0.0, in);
		}
		EXPECT(answered > 1);
	}

	// Staying out: nothing changes within half a second, and then the danger runs away.
	EXPECT(StaysOut(0.0, 1.0) == 1.0 && StaysOut(0.5, 1.0) == 1.0 && StaysOut(1.0, 1.0) > 4.0);
	EXPECT(StaysOut(1.0, 0.07) < 0.5 * StaysOut(1.0, 0.35));
	const auto fires = [](double share, double range)
	{
		double danger = 0.0, shown = 0.0, t = 0.0;
		for (; danger < DangerNeeded(0.5) && t < 10.0; t += 0.01)
		{
			shown = StepShown(shown, share, 0.01);
			danger = StepDanger(danger, DangerRate(share, range, 0.0) * StaysOut(shown, share), 0.01);
		}
		return t;
	};
	std::printf("  fired at after, 9 m: showing 7%% %.2f s, 12%% %.2f s, 35%% %.2f s, all %.2f s; 25 m, 7%%: %.2f s\n", fires(0.07, 900.0), fires(0.12, 900.0), fires(0.35, 900.0), fires(1.0, 900.0), fires(0.07, 2500.0));
	EXPECT(fires(0.14, 1500.0) > 0.6 && fires(0.14, 1500.0) < 1.1); // a head far away, looking for too long
	EXPECT(fires(0.07, 900.0) >= 2.7 * fires(1.0, 900.0)); // how much shows counts as well as how long
	EXPECT(StepShown(0.5, 0.0, 0.2) < 0.01 && StepShown(0.5, 0.03, 0.2) < 0.01); // behind cover, or only a sleeve out
	EXPECT(DangerRate(0.0, 900.0, 3) == 0.0 && after(Whole, 60.0, 900.0) <= CrewTuning::DangerMost);
	EXPECT(std::tan(WaitingWanderDeg(1.5, 1200.0, 0.0) * DegToRad) * 1200.0 < 14.0);
	EXPECT(WaitingWanderDeg(0.0, 900.0, 0.0) == WanderDeg(900.0, 0.0, false));
}

/** The dark hides, a lamp, a fire behind and the own shots give away. */
void TestLight()
{
	std::printf("light\n");
	const auto at = [](double light, double flash, double backlit, double range) { return Clearness({light, flash, backlit}, range); };
	for (double light = 0.0; light < 0.95; light += 0.1)
	{
		EXPECT(at(light, 0, 0, 1200) <= at(light + 0.1, 0, 0, 1200));
		EXPECT(at(light, 1, 0, 1200) > at(light, 0, 0, 1200) && at(light, 0, 1, 1200) >= at(light, 0, 0, 1200));
	}
	EXPECT(at(0.12, 0, 0, 1200) < 0.5 && at(0.12, 0, 0, 1200) > 0.3); // seen later, not invisible
	EXPECT(at(0.12, 0, 0, 150) >= 1.0);                             // not at arm's length
	EXPECT(at(0.12, 0, 1, 1200) > 0.9 && at(0.12, 1, 0, 1200) > 1.2);
	EXPECT(FlashLeft(0.0) == 1.0 && FlashLeft(0.4) > 0.0 && FlashLeft(1.0) == 0.0 && FlashLeft(1e9) == 0.0);
	EXPECT(DarkAim(1.25) == 1.0 && DarkAim(0.42) > 1.5);

	// Recognised in more than twice the time, and the first shot at a corner comes that much later.
	const Sighting walker{1200.0, 0.0, 1.0, 330.0, false};
	const auto seconds = [&](double clearness) { return 1.0 / (NoticeRate(walker, CrewMood::Searching) * clearness); };
	EXPECT(seconds(at(0.12, 0, 0, 1200)) > 2.0 * seconds(at(1.0, 0, 0, 1200)));
	// Small and short stays safe in the brightest light and right after a shot, big and long stays deadly in the dark.
	for (const double range : {600.0, 1200.0})
	{
		EXPECT(0.3 * DangerRate(0.3, range, 0) * at(1.0, 1.0, 1.0, range) < DangerNeeded(0.0));
		EXPECT(1.5 * DangerRate(1.0, range, 0) * at(0.0, 0.0, 0.0, range) > DangerNeeded(1.0));
	}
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
	TestDangerOfPeeking();
	TestLight();
	TestMoods();
	TestSearch();
	return Report();
}
