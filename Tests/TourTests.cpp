#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>

#include "Check.h"
#include "Quality.h"
#include "Spots.h"
#include "Tour.h"

using namespace PeakCore;

static void Speed()
{
	EXPECT(ReportOf({}).Frames == 0 && ReportOf({}).Average == 0.0);

	const FrameReport one = ReportOf({20.0});
	EXPECT(one.Frames == 1);
	EXPECT_NEAR(one.Average, 50.0, 1e-9);
	EXPECT_NEAR(one.Worst01, 50.0, 1e-9);

	// 990 frames of 10 ms, then nine of 20 and one of 100.
	std::vector<double> ms(990, 10.0);
	ms.insert(ms.begin() + 200, 9, 20.0);
	ms.insert(ms.begin() + 700, 100.0);
	const FrameReport report = ReportOf(ms);
	EXPECT(report.Frames == 1000);
	EXPECT_NEAR(report.FrameMs, (9900.0 + 180.0 + 100.0) / 1000.0, 1e-9);
	EXPECT_NEAR(report.Average, 1000.0 / report.FrameMs, 1e-9);
	EXPECT_NEAR(report.Median, 100.0, 1e-9);
	EXPECT_NEAR(report.Worst1, 1000.0 / 28.0, 1e-9); // the ten slowest take 280 ms
	EXPECT_NEAR(report.Worst01, 10.0, 1e-9);
	EXPECT_NEAR(report.LongestMs, 100.0, 1e-9);
	EXPECT(report.Worst01 <= report.Worst1 && report.Worst1 <= report.Average);

	EXPECT_NEAR(ReportOf({10.0, 30.0, 20.0, 40.0}).Median, 40.0, 1e-9); // between 20 and 30 ms
	EXPECT_NEAR(MeanOf({1.0, 2.0, 6.0}), 3.0, 1e-9);
	EXPECT(MeanOf({}) == 0.0);
}

static void Words()
{
	const std::vector<std::string> list = CommaList(" s03, s16 ,, ");
	EXPECT(list.size() == 2 && list[0] == "s03" && list[1] == "s16");
	EXPECT(CommaList("").empty());
	EXPECT(LevelFromName("high") == static_cast<int>(QualityLevel::High));
	EXPECT(LevelFromName(" Low ") == 0);
	EXPECT(LevelFromName("best") == -1 && LevelFromName("") == -1);
	EXPECT(Rounded(59.96) == "60.0" && Rounded(3.14159, 2) == "3.14" && Rounded(30.0, 0) == "30");
	EXPECT(SameValue("1", "1.0") && SameValue("true", "1") && SameValue("0", "False") && SameValue("Lumen", "lumen"));
	EXPECT(!SameValue("1", "2") && !SameValue("", "0") && !SameValue("1x", "1"));
	EXPECT(CsvRow({"a", "b,c", "say \"no\""}) == "a,\"b,c\",\"say \"\"no\"\"\"\n");
	EXPECT(FileWord("No bounced light (Lumen)") == "no_bounced_light_lumen");
	EXPECT(FileWord(" - ").empty());
}

static void Order()
{
	const std::vector<std::string> names = {"s00_lists_1", "s01_office_1", "s01_office_2", "s10_shut_room_1", "s16_street_1"};
	std::vector<std::string> missing;
	EXPECT(TourOrder(names, {}, missing).size() == names.size() && missing.empty());
	// In the order of the way, each once, however they were asked for.
	EXPECT((TourOrder(names, {"s16", "S01", "s01_office_1", "s99"}, missing) == std::vector<int>{1, 2, 4}));
	EXPECT(missing.size() == 1 && missing[0] == "s99");
}

static void Switches()
{
	const SwitchList list = ReadSwitches("\xEF\xBB\xBF# what everything costs\r\n"
		"spots: s01, s16_street\r\n"
		"\r\n"
		"No reflections: r.ReflectionMethod 0 # neither kind\r\n"
		"No fire: hide Flames, hide Smoke\n"
		"Sharp=er: r.ScreenPercentage=100, r.Tonemapper.Sharpen = 0.5\n"
		"nonsense\n"
		"Half: r.One 1, r.Two\n"
		"no  fire: r.Fire 0\n"
		": r.Nameless 1\n");
	EXPECT(list.Spots.size() == 2 && list.Spots[1] == "s16_street");
	EXPECT(list.Switches.size() == 3);
	EXPECT(list.Switches[0].Name == "No reflections" && list.Switches[0].Changes.size() == 1);
	EXPECT(list.Switches[0].Changes[0].What == "r.ReflectionMethod" && list.Switches[0].Changes[0].Value == "0");
	EXPECT(!list.Switches[0].Changes[0].Hides());
	EXPECT(list.Switches[1].Changes.size() == 2 && list.Switches[1].Changes[1].Hides() && list.Switches[1].Changes[1].Value == "Smoke");
	EXPECT(list.Switches[2].Changes[0].Value == "100" && list.Switches[2].Changes[1].Value == "0.5");
	EXPECT(list.Problems.size() == 4);
	EXPECT(!list.Problems.empty() && list.Problems[0].rfind("line 7:", 0) == 0);
	EXPECT(ReadSwitches("").Switches.empty());
}

/** The list that the tour reads. The game sets the engine's variables from its table, so a switch may only name those. */
static void SwitchesOfTheRepo()
{
	std::ifstream file(PEAK_SWITCHES, std::ios::binary);
	std::stringstream text;
	text << file.rdbuf();
	const SwitchList list = ReadSwitches(text.str());
	EXPECT(list.Problems.empty());
	EXPECT(list.Spots.size() == 5);
	EXPECT(list.Switches.size() > 20);
	for (const TourSwitch& one : list.Switches)
	{
		for (const TourChange& change : one.Changes)
		{
			const bool known = change.Hides() || change.What.rfind("peak.", 0) == 0
				|| std::any_of(std::begin(EngineSettings), std::end(EngineSettings), [&](const EngineSetting& setting) { return change.What == setting.Name; });
			if (!known)
			{
				std::printf("%s: %s is not in Quality.h\n", one.Name.c_str(), change.What.c_str());
			}
			EXPECT(known);
			EXPECT(change.What != "r.MegaLights.Allowed" && change.What != "r.MegaLights"); // peak.MegaLights changes the lamps with it
		}
	}
}

static void Waiting()
{
	using Result = QuietWait::Result;
	QuietWait wait(3, 10.0);
	EXPECT(wait.Step(5, 0.1) == Result::Waiting);
	EXPECT(wait.Step(0, 0.1) == Result::Waiting);
	EXPECT(wait.Step(1, 0.1) == Result::Waiting); // the last one has asked for another
	EXPECT(wait.Step(0, 0.1) == Result::Waiting);
	EXPECT(wait.Step(0, 0.1) == Result::Waiting);
	EXPECT(wait.Step(0, 0.1) == Result::Quiet);
	EXPECT_NEAR(wait.Seconds(), 0.6, 1e-9);
	QuietWait forever(3, 10.0);
	EXPECT(forever.Step(9, 9.0) == Result::Waiting);
	EXPECT(forever.Step(9, 2.0) == Result::GaveUp);
}

static void Fights()
{
	const CityLayout city;
	int fights = 0;
	for (const WayStop& stop : city.Way)
	{
		const std::string name = stop.Name;
		if (name != "office" && name != "street")
		{
			continue;
		}
		++fights;
		const std::vector<Vec3> starts = FightStarts(city, stop.Arrive, stop.Where, stop.Storey, 5);
		EXPECT(starts.size() == 5);
		for (size_t i = 0; i < starts.size(); ++i)
		{
			EXPECT(Length(starts[i] - stop.Arrive) >= 600.0);
			EXPECT(std::fabs(starts[i].z - stop.Arrive.z) < 150.0);
			EXPECT(!city.FindPath(city.NearestNode(starts[i]), city.NearestNode(stop.Arrive)).empty());
			for (size_t k = 0; k < i; ++k)
			{
				EXPECT(Length(starts[i] - starts[k]) >= 200.0);
			}
		}
	}
	EXPECT(fights == 2);

	// Whoever only steps from side to side ends where he began.
	double side = 0.0, furthest = 0.0;
	int fired = 0, aimed = 0, ducked = 0;
	constexpr int Frames = 30 * 60;
	for (int frame = 0; frame < Frames; ++frame)
	{
		const TourHands hands = HandsAt(frame / 60.0);
		side += hands.Right / 60.0;
		furthest = std::max(furthest, std::fabs(side));
		fired += hands.Fire ? 1 : 0;
		aimed += hands.Aim ? 1 : 0;
		ducked += hands.Crouch ? 1 : 0;
		EXPECT(hands.Right == 0.0 || hands.LeanDeg == 0.0);
	}
	EXPECT(furthest < 1.0);
	EXPECT(fired > Frames / 4 && fired < Frames * 3 / 4);
	EXPECT(aimed > Frames / 4 && ducked > 0);
}

/** The clock of the tour never has to go back from one place to the next. */
static void Clock()
{
	const CityLayout city;
	const int places = static_cast<int>(PictureSpots(city).size());
	EXPECT(places >= 17);
	for (int place = 1; place < places; ++place)
	{
		EXPECT(TourMoment(place) > TourMoment(place - 1) + 10.0);
	}
}

static void Commits()
{
	const std::string number = "792acb15aefd2da5a6710e4b8f4192594db5f004";
	EXPECT(BranchOf("ref: refs/heads/main\n") == "refs/heads/main");
	EXPECT(BranchOf(number + "\n").empty());
	const std::string packed = "# pack-refs with: peeled fully-peeled sorted\n" + number + " refs/heads/main\n^aaaa\nbbbb refs/remotes/origin/main\n";
	EXPECT(PackedCommit(packed, "refs/heads/main") == number);
	EXPECT(PackedCommit(packed, "refs/heads/other").empty());
}

int main()
{
	Speed();
	Words();
	Order();
	Switches();
	SwitchesOfTheRepo();
	Waiting();
	Fights();
	Clock();
	Commits();
	return Report();
}
