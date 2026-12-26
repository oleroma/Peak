// The screens: does everything stay on the picture, fit every controller, and say the right thing at the right time?
// peak_screen_tests --draw file.json width widths.txt writes every screen out. Tools/screens.py paints them.
#include "Check.h"
#include "Cheats.h"
#include "CityLayout.h"
#include "Coach.h"
#include "CornerShot.h"
#include "CrewSense.h"
#include "Motion.h"
#include "ShotKick.h"
#include "TuneWindow.h"
#include "MenuRules.h"
#include "Screens.h"

#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>

using namespace PeakCore;

namespace
{
/** Close to Roboto, and a little too wide rather than too narrow. */
double Rule(const std::string& words, double size, Face weight)
{
	double wide = 0.0;
	for (const char c : words)
	{
		wide += std::string("iIl.,:;'|![]()").find(c) != std::string::npos ? 0.26 : c >= 'A' && c <= 'Z' ? 0.62 : c == 'm' || c == 'w' ? 0.78 : 0.51;
	}
	return wide * size * 0.86 * (weight == Face::Bold ? 1.04 : weight == Face::Tall ? 0.72 : 1.0);
}

const HandsOn AllHands[] = {
	{InputDevice::Keyboard, false, false}, {InputDevice::Keyboard, true, true}, {InputDevice::SonyPad, true, false}, {InputDevice::SonyPad, true, true}, {InputDevice::SonyPad, false, false},
	{InputDevice::OtherPad, false, false}, {InputDevice::OtherPad, true, true}};

std::vector<CreditLine> Names()
{
	std::ifstream file(PEAK_CREDITS);
	std::stringstream text;
	text << file.rdbuf();
	return ReadCredits(text.str());
}

Screens::MenuView View(MenuPage page, bool title, const HandsOn& hands)
{
	static const char* const names[] = {
		"Play", "Sensitivity and gyro", "Picture and sound", "Controls", "Debug and tuning", "Back to the last checkpoint", "Start screen", "Credits", "Quit",
		"Mouse", "Over the sights", "Stick", "Lean by key", "Gyro", "Turning", "Up and down", "Leaning", "Lean follows", "Invert up and down", "Invert lean", "Pause the gyro (ratchet)", "Recentre", "Reset this page",
		"Graphics", "Brightness", "Field of view", "Camera motion", "Hints", "Volume", "Reset this page", "Back"};
	static_assert(std::size(names) == static_cast<size_t>(MenuItem::Count));
	Screens::MenuView view;
	view.Title = title;
	view.Lights = title;
	view.Accent = title ? Tint::Of(255, 176, 120) : Screens::Ink;
	view.Hands = hands;
	view.Device = hands.Phone ? "Phone: gyro and buttons" : hands.Pad == InputDevice::SonyPad ? "DualSense, gyro on" : "Keyboard and mouse";
	view.Heading = page == MenuPage::Aim ? "Sensitivity and gyro" : page == MenuPage::Picture ? "Picture and sound" : "";
	view.Trial = page == MenuPage::Aim;
	view.TrialLean = page == MenuPage::Home ? 0.35 : 0.4;
	view.TrialX = 0.3;
	view.TrialY = 0.2;
	view.Chosen = page == MenuPage::Aim ? 7 : 0;
	for (const MenuItem item : MenuRows(page, title))
	{
		Screens::MenuLine line;
		line.Label = item == MenuItem::Play && !title ? "Continue" : names[static_cast<int>(item)];
		line.Heading = MenuHeading(item);
		line.Arrows = IsSwitch(item);
		line.Value = IsSlider(item) ? "1.25" : item == MenuItem::Graphics ? "Automatic (Ultra)" : IsSwitch(item) ? "On" : "";
		line.Share = IsSlider(item) ? 0.4 : -1.0;
		view.Lines.push_back(line);
	}
	view.Note = page == MenuPage::Home ? "" : "Turn the controller 10\u00b0 and you turn 30\u00b0: a full turn takes 120\u00b0 of your hand.";
	return view;
}

/** Nothing may stand outside the picture, and no words on top of other words. */
void Inside(const Sheet& sheet, const char* name)
{
	std::vector<Mark> words;
	for (const Mark& mark : sheet.Marks)
	{
		if (mark.Words.empty())
		{
			continue;
		}
		const bool in = mark.X >= 0.0 && mark.X + mark.W <= sheet.Width + 0.5 && mark.Y >= 0.0 && mark.Y + mark.Size <= Sheet::Height;
		if (!in)
		{
			std::printf("  %s, %.0f wide: \"%s\" at %.0f %.0f\n", name, sheet.Width, mark.Words.c_str(), mark.X, mark.Y);
		}
		EXPECT(in);
		EXPECT(mark.Size >= 17.0); // 11 pixels at 720
		for (const Mark& other : words)
		{
			const bool apart = mark.X + mark.W <= other.X + 1.0 || other.X + other.W <= mark.X + 1.0 || mark.Y + mark.Size * 0.9 <= other.Y || other.Y + other.Size * 0.9 <= mark.Y;
			if (!apart)
			{
				std::printf("  %s, %.0f wide: \"%s\" on \"%s\"\n", name, sheet.Width, mark.Words.c_str(), other.Words.c_str());
			}
			EXPECT(apart);
		}
		words.push_back(mark);
	}
}

Screens::DeathView Death(const HandsOn& hands)
{
	Screens::DeathView v;
	v.Seconds = 3.0;
	v.Shot = true;
	v.Where = Zone::Thorax;
	v.Gun = "MP5A3";
	v.Metres = 9.0;
	v.Side = 0.8;
	v.Ahead = 0.4;
	v.SeenShare = 0.62;
	v.SeenSeconds = 1.4;
	v.CanReturn = true;
	v.Hands = hands;
	return v;
}

Screens::BodyView Hurt()
{
	Screens::BodyView v;
	v.BloodShare = 0.74;
	v.BleedingMlPerSec = 14.0;
	v.InsideMlPerSec = 2.0;
	v.Oxygen = 0.88;
	const int leg = static_cast<int>(Zone::RightLeg), arm = static_cast<int>(Zone::LeftArm);
	v.Hurt[leg] = 0.7;
	v.Bleeds[leg] = true;
	v.Broken[leg] = true;
	v.Hurt[arm] = 0.3;
	return v;
}

/** The tuning window with two values changed, in hand or left open beside the game. */
void DrawTuning(Sheet& sheet, const HandsOn& hands, bool inHand)
{
	TuneWindow window;
	if (inHand)
	{
		CornerTuning::HandSpeed.Set(0.8);
		window.Take();
		window.Draw(sheet, hands, 0.0);
		Tuning::ResetAll();
		return;
	}
	Pace::Jog.Set(360.0);
	LegDrive::BrakeRun.Set(900.0);
	window.Take();
	TuneHands keys;
	keys.PageWidth = sheet.Width;
	keys.Seconds = 0.016;
	bool changed = false;
	const auto down = [&](int way)
	{
		keys.Down = way;
		window.Update(keys, changed);
		keys.Down = 0;
		window.Update(keys, changed);
	};
	keys.Leap = 1;
	while (window.GetRows().empty() || window.GetRows()[static_cast<size_t>(window.GetIndex())].Label != "Movement")
	{
		window.Update(keys, changed);
	}
	keys.Leap = 0;
	keys.Press = true;
	window.Update(keys, changed);
	keys.Press = false;
	for (int n = 0; n < 9; ++n)
	{
		down(1);
	}
	window.LetGo();
	window.Draw(sheet, hands, 0.0);
	Tuning::ResetAll();
}

using Painter = std::function<void(Sheet&)>;
std::vector<std::pair<std::string, Painter>> AllScreens(const HandsOn& hands)
{
	using namespace Screens;
	static const std::vector<CreditLine> names = Names();
	return {
		{"start", [=](Sheet& s) { DrawMenu(s, View(MenuPage::Home, true, hands)); }},
		{"pause", [=](Sheet& s) { DrawMenu(s, View(MenuPage::Home, false, hands)); }},
		{"sensitivity", [=](Sheet& s) { DrawMenu(s, View(MenuPage::Aim, false, hands)); }},
		{"picture", [=](Sheet& s) { DrawMenu(s, View(MenuPage::Picture, false, hands)); }},
		{"controls", [=](Sheet& s) { DrawControls(s, hands, hands.Phone ? "Phone: gyro and buttons" : hands.Pad == InputDevice::SonyPad ? "DualSense, gyro on" : "Keyboard and mouse", true); }},
		{"credits", [=](Sheet& s) { DrawCredits(s, names, 0, hands); }},
		{"playing", [=](Sheet& s)
			{
				DrawGoal(s, "Watch him from behind the corner.", 1.0);
				DrawHint(s, "{lean right} Lean out", hands, 1.0);
				DrawLean(s, 0.5, 1.0);
			}},
		{"hurt", [=](Sheet& s)
			{
				DrawHit(s, 0.8, 0.3, 1.0);
				DrawBody(s, Hurt(), 1.0, 1.0);
				DrawGun(s, {"M4A1", 7, 30, false, -1}, 1.0);
				DrawHint(s, LessonText(Lesson::Leg), hands, 1.0);
				DrawSpeech(s, "They are on this floor.", 940.0);
				DrawDot(s, 1.0);
				DrawCross(s, 1.0, true);
				DrawCross(s, 1.0, false);
			}},
		{"tuning", [=](Sheet& s) { DrawTuning(s, hands, true); }},
		{"tuning beside", [=](Sheet& s) { DrawTuning(s, hands, false); }},
		{"death", [=](Sheet& s) { DrawDeath(s, Death(hands)); }},
		{"end", [=](Sheet& s) { DrawEnd(s, {9.0, 1427.0, 212, 71, 6, hands}); }}};
}

void TestScreensFit()
{
	for (const double wide : {1440.0, 1728.0, 1920.0, 2520.0}) // 4:3, 16:10, 16:9 and 21:9
	{
		for (const HandsOn& hands : AllHands)
		{
			for (const auto& [name, paint] : AllScreens(hands))
			{
				Sheet sheet(wide, Rule);
				paint(sheet);
				EXPECT(!sheet.Marks.empty() && sheet.Marks.size() < 700);
				Inside(sheet, name.c_str());
			}
		}
	}
	Sheet sheet(1920.0, Rule);
	Screens::DrawMenu(sheet, View(MenuPage::Aim, false, AllHands[0]));
	EXPECT(sheet.Spots.size() == MenuRows(MenuPage::Aim, false).size());
	const Spot& mouse = sheet.Spots[0];
	EXPECT(mouse.SlideW > 0.0 && mouse.Has(mouse.SlideX, mouse.Y + 5.0));
	EXPECT_NEAR(mouse.Along(mouse.SlideX + 0.25 * mouse.SlideW), 0.25, 1e-9);
}

/** Every name stays left of its bar and every note is shown to its end. */
void TestTuningFits()
{
	const Sheet sheet(1920.0, Rule);
	Tunable::Each([&](const Tunable& one)
	{
		const double name = TuneWindow::Pad + 20.0 + sheet.WidthOf(one.Name, Screens::Smallest), value = sheet.WidthOf(one.TextOf(one.Default) + " " + one.Unit, Screens::Smallest);
		const size_t lines = sheet.Wrap("Default " + one.TextOf(one.Default) + " " + one.Unit + ". " + one.Note, Screens::Smallest, TuneWindow::Wide - 2.0 * TuneWindow::Pad).size();
		const bool fits = one.Slides() ? name < TuneWindow::BarFrom - 8.0 && value < TuneWindow::Wide - TuneWindow::BarFrom - TuneWindow::BarWide - TuneWindow::Pad - 8.0 : name + value < TuneWindow::Wide - 30.0;
		if (!fits || lines > 3)
		{
			std::printf("  too long: %s / %s\n", one.Section, one.Name);
			EXPECT(false);
		}
	});
}

void TestMenuReachesEverything()
{
	for (const bool title : {false, true})
	{
		std::set<MenuItem> seen;
		for (int page = 0; page < static_cast<int>(MenuPage::Count); ++page)
		{
			for (const MenuItem item : MenuRows(static_cast<MenuPage>(page), title))
			{
				EXPECT(seen.insert(item).second || item == MenuItem::Back);
			}
		}
		EXPECT(seen.count(MenuItem::Mouse) && seen.count(MenuItem::GyroYaw) && seen.count(MenuItem::GyroLean) && seen.count(MenuItem::Recentre) && seen.count(MenuItem::Quit));
		EXPECT(MenuRows(MenuPage::Home, title)[1] == MenuItem::Aim); // one press down from the top
	}
}

void TestPrompts()
{
	const HandsOn keys, phone{InputDevice::SonyPad, true, true}, pad{InputDevice::SonyPad, true, false}, other{InputDevice::OtherPad, false, false};
	EXPECT(Prompted("{reload} Reload", keys) == "[R] Reload");
	EXPECT(Prompted("{reload} Reload", other) == "[X] Reload");
	EXPECT(Prompted("Hold {ratchet} now", phone) == "Hold [L1] now");
	EXPECT(Prompted("{lean right}", phone) == "[Roll the phone to the right]");
	EXPECT(Prompted("{lean right}", pad) == "[Roll the controller to the right]");
	EXPECT(Prompted("{lean right}", keys) == "[E]");
	EXPECT(Prompted("no keys", keys) == "no keys" && Prompted("half {open", keys) == "half {open");

	// Every action is known for whatever is in the hands.
	for (const HandsOn& hands : AllHands)
	{
		for (const char* action : {"move", "look", "lean", "lean left", "lean right", "fire", "aim", "sprint", "crouch", "jump", "reload", "weapon", "treat", "recentre", "ratchet",
			"settings", "press", "back", "choose", "change"})
		{
			EXPECT(!Prompt(action, hands).empty());
		}
	}
	EXPECT(Prompt("dance", keys).empty());
	const CityLayout city;
	for (const WayStop& stop : city.Way)
	{
		EXPECT(std::string(stop.Goal).size() < 60); // read in passing
	}
}

/** While playing nothing is drawn over what the player looks at. */
void TestClearView()
{
	using namespace Screens;
	const Sheet::Ruler ruler = [](const std::string& words, double size, Face) { return 0.55 * size * static_cast<double>(words.size()); };
	for (const HandsOn& hands : AllHands)
	{
		for (const double width : {1440.0, 1920.0, 2520.0})
		{
			Sheet sheet(width, ruler);
			DrawGoal(sheet, "When he looks away, slip through the door on the right.", 1.0);
			DrawHint(sheet, "Hold {ratchet} to bring your hands back without turning", hands, 1.0);
			DrawHint(sheet, "{lean right} Lean out", hands, 1.0);
			DrawSpeech(sheet, "They are on this floor.", 940.0);
			DrawBody(sheet, Hurt(), 1.0, 1.0);
			DrawLean(sheet, 1.0, 1.0);
			for (const Mark& mark : sheet.Marks)
			{
				const double x = std::clamp(width * 0.5, mark.X, mark.X + mark.W) - width * 0.5, y = std::clamp(540.0, mark.Y, mark.Y + mark.H) - 540.0;
				EXPECT(std::hypot(x, y) > 0.2 * Sheet::Height);
			}
		}
	}
}

constexpr double Dt = 1.0 / 60.0;

/** Seconds that this lesson is on the picture within the time. */
double Taught(Coach& coach, const CoachView& view, Lesson lesson, double seconds)
{
	double shown = 0.0;
	for (double t = 0.0; t < seconds; t += Dt)
	{
		shown += coach.Update(view, Dt) == lesson ? Dt : 0.0;
	}
	return shown;
}

void TestCoach()
{
	CoachView calm;
	calm.Armed = true;
	calm.Rounds = calm.Magazine = 30;
	calm.Guns = 1;
	Coach quiet;
	EXPECT(Taught(quiet, calm, Lesson::None, 60.0) > 59.9); // nothing to say

	CoachView empty = calm;
	empty.Rounds = 2;
	Coach coach;
	const double once = Taught(coach, empty, Lesson::Reload, 60.0);
	EXPECT(once > 6.0 && once < 16.0); // twice, and then it lets the player be

	// Blood comes before cartridges, and at once.
	CoachView bleeding = empty;
	bleeding.Bleeding = 6.0;
	Coach urgent;
	Taught(urgent, empty, Lesson::Reload, 1.0);
	EXPECT(urgent.Update(bleeding, Dt) == Lesson::Bandage);
	bleeding.Treating = true;
	EXPECT(Taught(urgent, bleeding, Lesson::Bandage, 5.0) < 0.1);

	// The ratchet is explained once the hands have turned far, and never to somebody who has used it.
	CoachView gyro = calm;
	gyro.Gyro = true;
	gyro.TurnedDeg = 1.0;
	Coach still;
	EXPECT(Taught(still, gyro, Lesson::Ratchet, 4.0) == 0.0);
	EXPECT(Taught(still, gyro, Lesson::Ratchet, 8.0) > 5.0);
	EXPECT(Taught(still, gyro, Lesson::Recentre, 20.0) > 5.0);
	Coach knows;
	gyro.RatchetHeld = true;
	knows.Update(gyro, Dt);
	gyro.RatchetHeld = false;
	EXPECT(Taught(knows, gyro, Lesson::Ratchet, 60.0) == 0.0);
	CoachView mouse = calm;
	mouse.TurnedDeg = 5.0;
	Coach none;
	EXPECT(Taught(none, mouse, Lesson::Ratchet, 60.0) + Taught(none, mouse, Lesson::Recentre, 60.0) == 0.0);

	// The opening speaks first. What it held back comes later.
	Coach patient;
	CoachView busy = empty;
	busy.Busy = true;
	EXPECT(Taught(patient, busy, Lesson::Reload, 10.0) == 0.0);
	EXPECT(Taught(patient, empty, Lesson::Reload, 10.0) > 4.0);
}

void TestWatched()
{
	EyesOn eyes;
	for (double t = 0.0; t < 1.0; t += Dt)
	{
		eyes.Watch(0.4, Dt);
	}
	EXPECT_NEAR(eyes.For(), 1.0, 0.03);
	EXPECT_NEAR(eyes.Share(), 0.4, 0.001);
	for (double t = 0.0; t < 0.6; t += Dt)
	{
		eyes.Watch(0.0, Dt);
	}
	eyes.Watch(0.2, Dt);
	EXPECT(eyes.For() > 1.0); // the same peek
	for (double t = 0.0; t < 2.0; t += Dt)
	{
		eyes.Watch(0.0, Dt);
	}
	EXPECT(eyes.For() == 0.0);

	Screens::DeathView death = Death(AllHands[0]);
	EXPECT(Screens::DeathAdvice(death) == "He saw 62 % of you for 1.4 seconds. Lean out instead of stepping out.");
	death.SeenSeconds = 13.6;
	EXPECT(Screens::DeathAdvice(death) == "He saw 62 % of you for 13.6 seconds. Go back sooner.");
	death.SeenSeconds = 1.4;
	death.SeenShare = 0.1;
	EXPECT(Screens::DeathAdvice(death) == "He saw 10 % of you for 1.4 seconds. Go back sooner.");
	death.SeenSeconds = 0.0;
	EXPECT(Screens::DeathAdvice(death) == "He fired where he expected you.");
	EXPECT(std::string(Screens::FromWhere(0.1, -0.9)) == "from behind" && std::string(Screens::FromWhere(-0.9, 0.1)) == "from the left");
}

/** Nobody's name gets lost by grouping, and every name can be scrolled to. */
void TestCredits()
{
	const std::vector<CreditLine> names = Names();
	Sheet sheet(1920.0, Rule);
	std::string page, wide;
	for (const Screens::CreditRow& row : Screens::CreditRows(sheet, names, 1e9))
	{
		page += row.Words + "\n";
	}
	EXPECT(names.size() > 30);
	for (const CreditLine& name : names)
	{
		EXPECT(page.find(name.Author) != std::string::npos && page.find(name.Title) != std::string::npos && page.find(name.Link) != std::string::npos);
		EXPECT(page.find(name.Licence) != std::string::npos && page.find(name.Changes) != std::string::npos);
	}
	const int rows = Screens::DrawCredits(sheet, names, 0, AllHands[0]);
	Sheet last(1920.0, Rule);
	EXPECT(Screens::DrawCredits(last, names, rows - 1, AllHands[0]) == rows);
}

void Export(const char* file, double wide, const char* widths)
{
	std::map<std::string, double> known;
	std::ifstream list(widths);
	for (std::string line; std::getline(list, line);)
	{
		const size_t tab = line.find('\t');
		known[line.substr(tab + 1)] = std::atof(line.c_str());
	}
	std::set<std::string> asked;
	const Sheet::Ruler ruler = [&](const std::string& words, double size, Face weight)
	{
		const std::string key = std::to_string(static_cast<int>(weight)) + words;
		asked.insert(key);
		const auto found = known.find(key);
		return found == known.end() ? Rule(words, size, weight) : found->second * size;
	};
	const auto quoted = [](const std::string& s)
	{
		std::string out;
		for (const char c : s)
		{
			out += c == '"' || c == '\\' ? std::string("\\") + c : std::string(1, c);
		}
		return out;
	};
	std::ofstream f(file);
	f << "{";
	const char* comma = "";
	for (const auto& [suffix, hands] : {std::pair<std::string, HandsOn>{"keys", AllHands[0]}, {"phone", AllHands[3]}})
	{
		for (const auto& [name, paint] : AllScreens(hands))
		{
			Sheet sheet(wide, ruler);
			paint(sheet);
			f << comma << "\n\"" << name << "_" << suffix << "\":[";
			const char* inner = "";
			for (const Mark& m : sheet.Marks)
			{
				f << inner << "[" << m.X << "," << m.Y << "," << m.W << "," << m.H << "," << m.Ink.R << "," << m.Ink.G << "," << m.Ink.B << "," << m.Ink.A << ",\"" << quoted(m.Words)
					<< "\"," << m.Size << "," << static_cast<int>(m.Weight) << "]";
				inner = ",";
			}
			f << "]";
			comma = ",";
		}
	}
	f << "}\n";
	std::ofstream wanted(widths);
	for (const std::string& key : asked)
	{
		wanted << (known.count(key) ? known[key] : 0.0) << '\t' << key << '\n';
	}
}
}

int main(int argc, char** argv)
{
	if (argc == 5 && std::string(argv[1]) == "--draw")
	{
		Export(argv[2], std::atof(argv[3]), argv[4]);
		return 0;
	}
	TestScreensFit();
	TestMenuReachesEverything();
	TestTuningFits();
	TestPrompts();
	TestClearView();
	TestCoach();
	TestWatched();
	TestCredits();
	return Report();
}
