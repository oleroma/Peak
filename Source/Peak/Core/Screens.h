// Every screen of the game as marks on a Sheet: the start screen and menus, what is on the picture while playing, dying,
// and the end. Only what the next decision needs is on the picture, and it goes again when nothing happens.
#pragma once

#include <cstdio>
#include <string>
#include <vector>

#include "Anatomy.h"
#include "Credits.h"
#include "Prompts.h"
#include "Sheet.h"

namespace PeakCore
{
namespace Screens
{
inline const Tint Ink = Tint::Of(236, 233, 226);
inline const Tint Quiet = Tint::Of(168, 167, 162);
inline const Tint Ember = Tint::Of(240, 132, 62);
inline const Tint Blood = Tint::Of(226, 74, 54);
inline const Tint Night = Tint::Of(9, 11, 14);
constexpr double Margin = 54.0;
constexpr double Smallest = 21.0; // 14 pixels in a window 720 high

template <typename... Values>
std::string Say(const char* format, Values... values)
{
	char line[256];
	std::snprintf(line, sizeof(line), format, values...);
	return line;
}

// ---------------------------------------------------------------- words with keys in them

/** Width of a text in which [square brackets] are keys. Draws it too when a sheet to draw on is given. */
inline double KeyText(Sheet& sheet, const std::string& text, double x, double y, double size, const Tint& ink, bool draw)
{
	const double pad = size * 0.42, gap = size * 0.26, high = size * 1.42;
	double at = x;
	for (size_t from = 0; from < text.size();)
	{
		if (text[from] == '[')
		{
			const size_t shut = std::min(text.find(']', from), text.size());
			const std::string key = text.substr(from + 1, shut - from - 1);
			const double wide = std::max(sheet.WidthOf(key, size * 0.86, Face::Bold) + 2.0 * pad, high);
			if (draw)
			{
				const double top = y + size * 0.5 - high * 0.5;
				sheet.Box(at, top, wide, high, Night.Faded(0.62 * ink.A));
				sheet.Outline(at, top, wide, high, 1.6, ink.Faded(0.55));
				sheet.Write(key, at + wide * 0.5, y + size * 0.07, size * 0.86, ink, 0.5, Face::Bold);
			}
			at += wide + gap;
			from = shut + 1;
			continue;
		}
		const size_t to = std::min(text.find('[', from), text.size());
		const std::string words = text.substr(from, to - from);
		if (words.find_first_not_of(' ') != std::string::npos)
		{
			const size_t first = words.find_first_not_of(' '), last = words.find_last_not_of(' ');
			at += first > 0 ? gap : 0.0;
			const std::string bare = words.substr(first, last - first + 1);
			at += draw ? sheet.Write(bare, at, y, size, ink) : sheet.WidthOf(bare, size);
			at += words.size() - 1 - last > 1 ? gap * 5.0 : gap * 1.4; // two spaces part what does not belong together
		}
		from = to;
	}
	return at - x;
}

inline void WriteKeys(Sheet& sheet, const std::string& text, double x, double y, double size, const Tint& ink, double align = 0.0)
{
	const double wide = align > 0.0 ? KeyText(sheet, text, 0.0, 0.0, size, ink, false) : 0.0;
	KeyText(sheet, text, x - wide * align, y, size, ink, true);
}

// ---------------------------------------------------------------- menus

struct MenuLine
{
	std::string Label, Value, Heading;
	double Share = -1.0; // how far a slider is along its way, 0 to 1. Negative: it is not one
	bool Off = false;    // changes nothing as things are
	bool Arrows = false; // left and right change it in steps
};

struct MenuView
{
	std::string Heading;  // empty on the first page
	std::string Note;     // about the chosen line
	std::vector<MenuLine> Lines;
	int Chosen = 0;
	bool Title = false;   // the start screen
	bool Lights = false; // LightArt.h is behind it and writes the title itself
	double Shown = 1.0;   // of the first page: its words go when the run starts
	Tint Accent = Ink;    // of the chosen line on the first page: the colour of the lights
	HandsOn Hands;
	std::string Device;   // what is connected
	bool Trial = false;   // shows what the hands do now
	double TrialLean = 0.0, TrialX = 0.0, TrialY = 0.0; // -1 to 1
};

/** Capitals with air between them. Returns how wide they are, and draws nothing without ink. */
inline double Spaced(Sheet& sheet, const std::string& words, double x, double y, double size, const Tint& ink, double air)
{
	double at = x;
	for (const char raw : words)
	{
		const char letter = raw >= 'a' && raw <= 'z' ? static_cast<char>(raw - 'a' + 'A') : raw;
		at += letter == ' ' ? size * 0.3 : sheet.Write(std::string(1, letter), at, y, size, ink, 0.0, Face::Tall) + size * air;
	}
	return at - x - size * air;
}

/** Where the title stands on the start screen, for LightArt.h too. */
constexpr double TitleTop = 196.0, TitleHigh = 190.0;
constexpr double HomeTop = 474.0, HomeRow = 62.0;

/** The start screen and the pause: everything in the middle, one under the other, and nothing around it. */
inline void DrawHome(Sheet& sheet, const MenuView& view)
{
	const double middle = sheet.Width * 0.5, text = 41.0, air = 0.1;
	const auto centred = [&](const std::string& words, double y, double size, const Tint& ink, double space)
	{
		const double wide = Spaced(sheet, words, 0.0, 0.0, size, Tint{0, 0, 0, 0}, space);
		Spaced(sheet, words, middle - wide * 0.5, y, size, ink.Faded(view.Shown), space);
		return wide;
	};
	if (!view.Title)
	{
		sheet.Box(0.0, 0.0, sheet.Width, Sheet::Height, Night.Faded(0.74));
	}
	if (!view.Lights)
	{
		centred("Off Kilter", TitleTop + 20.0, 150.0, Ink, 0.07);
	}
	const double room = Sheet::Height - HomeTop - Margin * 2.0 - 60.0, row = std::min(HomeRow, room / std::max<double>(1.0, static_cast<double>(view.Lines.size())));
	double y = HomeTop;
	for (size_t n = 0; n < view.Lines.size(); ++n, y += row)
	{
		const MenuLine& line = view.Lines[n];
		const bool chosen = static_cast<int>(n) == view.Chosen;
		const double size = chosen ? text * 1.12 : text, top = y + (row - size) * 0.5 - size * 0.07; // its letters sit low in their line
		const double wide = centred(line.Label, top, size, chosen ? view.Accent : line.Off ? Quiet.Faded(0.5) : Quiet, air);
		if (chosen)
		{
			// A line of light on either side of it.
			for (const double side : {-1.0, 1.0})
			{
				sheet.Box(middle + side * (wide * 0.5 + 30.0) - 1.0, y + 5.0, 2.0, row - 10.0, view.Accent.Faded(0.9 * view.Shown));
			}
		}
		if (!line.Value.empty())
		{
			sheet.Write(line.Value, middle + wide * 0.5 + 52.0, y + (row - 26.0) * 0.5, 26.0, Ink);
		}
		sheet.Spots.push_back({middle - 310.0, y, 620.0, row, static_cast<int>(n), 0.0, 0.0});
	}
	const double keys = Sheet::Height - Margin - Smallest;
	if (!view.Note.empty())
	{
		const std::vector<std::string> lines = sheet.Wrap(view.Note, 25.0, std::min(1100.0, sheet.Width - 4.0 * Margin));
		double at = keys - 26.0 - 32.0 * static_cast<double>(lines.size());
		for (const std::string& line : lines)
		{
			sheet.Write(line, middle, at, 25.0, Ink, 0.5);
			at += 32.0;
		}
	}
	WriteKeys(sheet, Prompted("{choose} Choose   {press} Open", view.Hands), Margin, keys, Smallest, Quiet.Faded(0.8));
	sheet.Write(view.Device, sheet.Width - Margin, keys, Smallest, Quiet.Faded(0.8), 1.0);
}

/** Every page behind the first one: its name in the letters of the title. Over the lights they only glimmer. */
inline void DrawPage(Sheet& sheet, const std::string& name, bool overGame, double dark)
{
	sheet.Box(0.0, 0.0, sheet.Width, Sheet::Height, Night.Faded(overGame ? dark : 0.86));
	Spaced(sheet, name, Margin * 2.0, 66.0, 62.0, Ink, 0.1);
}

inline void DrawBottomKeys(Sheet& sheet, const std::string& keys, double x, const HandsOn& hands)
{
	WriteKeys(sheet, Prompted(keys, hands), x, Sheet::Height - Margin - Smallest, Smallest, Quiet);
}

/** The lean and the aim, as the hands move them this moment. */
inline void DrawTrial(Sheet& sheet, const MenuView& view, double x, double y, double wide)
{
	const double high = wide * 0.62, half = wide * 0.5;
	sheet.Box(x, y, wide, high, Tint{1, 1, 1, 0.045});
	sheet.Outline(x, y, wide, high, 1.5, Quiet.Faded(0.35));
	sheet.Box(x + half - 0.75, y + 14.0, 1.5, high - 28.0, Quiet.Faded(0.2));
	sheet.Box(x + 14.0, y + high * 0.5 - 0.75, wide - 28.0, 1.5, Quiet.Faded(0.2));
	const double spotX = x + half + std::clamp(view.TrialX, -1.0, 1.0) * (half - 16.0), spotY = y + high * 0.5 - std::clamp(view.TrialY, -1.0, 1.0) * (high * 0.5 - 16.0);
	sheet.Box(spotX - 6.0, spotY - 6.0, 12.0, 12.0, Ink);
	const double barY = y + high + 46.0;
	sheet.Write("Look", x, y - 34.0, Smallest, Quiet);
	sheet.Write("Lean", x, y + high + 14.0, Smallest, Quiet);
	sheet.Box(x, barY + 9.0, wide, 3.0, Tint{1, 1, 1, 0.14});
	const double lean = std::clamp(view.TrialLean, -1.0, 1.0);
	sheet.Box(lean < 0.0 ? x + half + lean * half : x + half, barY + 9.0, std::fabs(lean) * half, 3.0, view.Accent);
	sheet.Box(x + half - 1.0, barY + 2.0, 2.0, 17.0, Quiet);
	sheet.Box(x + half + lean * (half - 3.0) - 3.0, barY - 2.0, 6.0, 25.0, Ink);
}

inline void DrawMenu(Sheet& sheet, const MenuView& view)
{
	if (view.Heading.empty())
	{
		DrawHome(sheet, view);
		return;
	}
	const double left = Margin * 2.0, wide = 880.0, text = 25.0;
	if (!view.Title)
	{
		sheet.Shade(0.0, 0.0, sheet.Width * 0.9, Sheet::Height, Night.Faded(0.93), 1, 0);
	}
	DrawPage(sheet, view.Heading, !view.Title, 0.62);
	double y = 178.0;

	// Long pages move closer together instead of leaving the screen.
	double headings = 0.0;
	for (const MenuLine& line : view.Lines)
	{
		headings += line.Heading.empty() ? 0.0 : line.Heading == " " ? 14.0 : 46.0;
	}
	const double room = Sheet::Height - y - Margin * 2.0 - 100.0 - headings;
	const double row = std::min(46.0, room / std::max<double>(1.0, static_cast<double>(view.Lines.size())));
	for (size_t n = 0; n < view.Lines.size(); ++n)
	{
		const MenuLine& line = view.Lines[n];
		if (line.Heading == " ")
		{
			y += 14.0;
		}
		else if (!line.Heading.empty())
		{
			Spaced(sheet, line.Heading, left, y + 11.0, 26.0, view.Accent, 0.12);
			y += 46.0;
		}
		const bool chosen = static_cast<int>(n) == view.Chosen;
		const Tint ink = chosen ? Ink : line.Off ? Quiet.Faded(0.5) : Quiet;
		const double middle = y + row * 0.5, words = middle - text * 0.5;
		if (chosen)
		{
			sheet.Box(left - 22.0, y, wide + 44.0, row, Tint{1, 1, 1, 0.07});
			sheet.Box(left - 22.0, y, 2.0, row, view.Accent);
		}
		sheet.Write(line.Label, left, words, text, ink);
		Spot spot{left - 22.0, y, wide + 44.0, row, static_cast<int>(n), 0.0, 0.0};
		const double right = left + wide;
		if (line.Share >= 0.0)
		{
			const double from = left + wide * 0.48, slide = wide * 0.36, at = std::clamp(line.Share, 0.0, 1.0);
			sheet.Box(from, middle - 1.5, slide, 3.0, Tint{1, 1, 1, 0.16});
			sheet.Box(from, middle - 1.5, slide * at, 3.0, chosen ? view.Accent : ink);
			sheet.Box(from + slide * at - 3.0, middle - 9.0, 6.0, 18.0, ink);
			spot.SlideX = from;
			spot.SlideW = slide;
		}
		if (line.Arrows && chosen)
		{
			const double value = sheet.WidthOf(line.Value, text);
			sheet.Write("<", right - value - 30.0, words, text, view.Accent, 0.5);
			sheet.Write(">", right + 16.0, words, text, view.Accent, 0.5);
		}
		sheet.Write(line.Value, right, words, text, ink, 1.0);
		sheet.Spots.push_back(spot);
		y += row;
	}
	if (view.Trial)
	{
		const double x = left + wide + 130.0, trial = std::min(420.0, sheet.Width - x - Margin * 2.0);
		if (trial > 330.0)
		{
			Spaced(sheet, "Try it", x, 178.0 + 11.0, 26.0, view.Accent, 0.12);
			DrawTrial(sheet, view, x, 278.0, trial);
			const std::string how = view.Hands.Gyro ? "{look}  {lean}|{ratchet} Hold to move your hands|{recentre} This is the middle" : "{look} Look|{lean} Lean";
			double line = 278.0 + trial * 0.62 + 118.0;
			for (size_t at = 0; at <= how.size(); line += 44.0)
			{
				const size_t end = std::min(how.find('|', at), how.size());
				WriteKeys(sheet, Prompted(how.substr(at, end - at), view.Hands), x, line, 24.0, Ink);
				at = end + 1;
			}
		}
	}
	if (!view.Note.empty())
	{
		const std::vector<std::string> lines = sheet.Wrap(view.Note, 25.0, std::min(1300.0, sheet.Width - 2.0 * left));
		double at = Sheet::Height - Margin - 34.0 - 32.0 * static_cast<double>(lines.size());
		for (const std::string& line : lines)
		{
			sheet.Write(line, left, at, 25.0, Ink);
			at += 32.0;
		}
	}
	DrawBottomKeys(sheet, "{choose} Choose   {change} Change   {press} Press   {back} Back", left, view.Hands);
}

/** What the controller in the hands can do, and nothing about the others. */
inline void DrawControls(Sheet& sheet, const HandsOn& hands, const std::string& device, bool overGame)
{
	struct Row { const char* Keys; const char* What; };
	static constexpr Row left[] = {
		{"{move}", "Walk"}, {"{look}", "Look"}, {"{lean}", "Lean round a corner"}, {"{aim}", "Aim"}, {"{fire}", "Fire"},
		{"{reload}", "Reload"}, {"{weapon}", "Change the gun"}, {"{hands}", "Gun to the other hand"},
		{"{round}", "Hold: shoot round a corner"}};
	static constexpr Row right[] = {
		{"{crouch}", "Crouch"}, {"{sprint}", "Sprint"}, {"{jump}", "Jump"}, {"{treat}", "Bandage the worst wound"}, {"{settings}", "Menu and sensitivity"}};
	static constexpr Row gyro[] = {
		{"{ratchet}", "Hold: hands move, view stays"}, {"{recentre}", "This grip is the middle"}};
	DrawPage(sheet, "Controls", overGame, 0.72);
	const double x = Margin * 2.0;
	sheet.Write(device, x, 166.0, 23.0, Quiet);
	const auto column = [&](const Row* rows, size_t count, double at, double y)
	{
		for (size_t n = 0; n < count; ++n, y += 58.0)
		{
			WriteKeys(sheet, Prompted(rows[n].Keys, hands), at, y, 23.0, Ink);
			sheet.Write(rows[n].What, at + 300.0, y, 25.0, Quiet);
		}
	};
	const double second = x + std::min(760.0, (sheet.Width - 2.0 * x) * 0.52);
	column(left, std::size(left), x, 250.0);
	column(right, std::size(right), second, 250.0);
	if (hands.Gyro)
	{
		column(gyro, std::size(gyro), second, 250.0 + 58.0 * 5.0);
	}
	const char* corner = "Stand close behind an edge and lean towards it: the gun goes to the edge first, then your eye. The less he sees of you, and the shorter, the better.";
	double y = 780.0;
	for (const std::string& line : sheet.Wrap(corner, 25.0, std::min(1300.0, sheet.Width - 2.0 * x)))
	{
		sheet.Write(line, x, y, 25.0, Ink);
		y += 36.0;
	}
	DrawBottomKeys(sheet, "{back} Back", x, hands);
}

// ---------------------------------------------------------------- credits

/** One line of the page of names, as wide as the page. */
struct CreditRow
{
	enum class Kind : uint8_t { Author, Terms, Work, Link, Gap } What;
	std::string Words;
};

/** Works by the same people under the same terms stand together, so nobody's name is lost in a wall. */
inline std::vector<CreditRow> CreditRows(const Sheet& sheet, const std::vector<CreditLine>& credits, double widest)
{
	using Kind = CreditRow::Kind;
	std::vector<CreditRow> rows;
	std::vector<bool> done(credits.size(), false);
	const auto add = [&](const std::string& words, double size, Kind kind, Face weight)
	{
		for (const std::string& line : sheet.Wrap(words, size, widest, weight))
		{
			rows.push_back({kind, line});
		}
	};
	for (size_t first = 0; first < credits.size(); ++first)
	{
		if (done[first])
		{
			continue;
		}
		const CreditLine& group = credits[first];
		add(group.Author, 30.0, Kind::Author, Face::Bold);
		add(group.Licence + (group.Changes.empty() ? "" : ". Changed: " + group.Changes), 23.0, Kind::Terms, Face::Regular);
		for (size_t n = first; n < credits.size(); ++n)
		{
			const CreditLine& work = credits[n];
			if (!done[n] && work.Author == group.Author && work.Licence == group.Licence && work.Changes == group.Changes)
			{
				done[n] = true;
				add(work.Title, 26.0, Kind::Work, Face::Regular);
				add(work.Link, 21.0, Kind::Link, Face::Regular);
			}
		}
		rows.push_back({Kind::Gap, ""});
	}
	return rows;
}

/** Returns how many lines there are, so that the page can stop at its end. */
inline int DrawCredits(Sheet& sheet, const std::vector<CreditLine>& credits, int firstRow, const HandsOn& hands)
{
	using Kind = CreditRow::Kind;
	DrawPage(sheet, "Credits", true, 0.93);
	const double x = Margin * 2.0, bottom = Sheet::Height - Margin * 2.0 - 30.0;
	sheet.Write("Models and textures by other people", x + 290.0, 102.0, 25.0, Quiet);
	const std::vector<CreditRow> rows = CreditRows(sheet, credits, std::min(1500.0, sheet.Width - 2.0 * x));
	double y = 186.0;
	const int count = static_cast<int>(rows.size());
	int n = std::clamp(firstRow, 0, std::max(count - 1, 0));
	for (; n < count; ++n)
	{
		const CreditRow& row = rows[static_cast<size_t>(n)];
		const double high = row.What == Kind::Author ? 42.0 : row.What == Kind::Terms ? 33.0 : row.What == Kind::Work ? 35.0 : row.What == Kind::Link ? 34.0 : 26.0;
		if (y + high > bottom)
		{
			break;
		}
		switch (row.What)
		{
		case Kind::Author: sheet.Write(row.Words, x, y, 30.0, Ink, 0.0, Face::Bold); break;
		case Kind::Terms: sheet.Write(row.Words, x, y, 23.0, Quiet); break;
		case Kind::Work: sheet.Write(row.Words, x, y, 26.0, Ink); break;
		case Kind::Link: sheet.Write(row.Words, x, y, 21.0, Quiet.Faded(0.8)); break;
		default: break;
		}
		y += high;
	}
	if (count == 0)
	{
		sheet.Write("Assets/CREDITS.md is missing", x, y, 26.0, Ink);
	}
	else
	{
		const double track = bottom - 186.0, share = static_cast<double>(n - firstRow) / count;
		sheet.Box(sheet.Width - Margin, 186.0, 3.0, track, Tint{1, 1, 1, 0.14});
		sheet.Box(sheet.Width - Margin - 1.5, 186.0 + track * firstRow / count, 6.0, track * share, Quiet);
	}
	DrawBottomKeys(sheet, "{choose} Scroll   {change} Faster   {back} Back", x, hands);
	return count;
}

// ---------------------------------------------------------------- while playing

/** Where to go, for a moment after it changes. */
inline void DrawGoal(Sheet& sheet, const std::string& goal, double shown)
{
	if (goal.empty() || shown <= 0.0)
	{
		return;
	}
	sheet.Box(Margin, Margin + 3.0, 4.0, 27.0, Ember.Faded(shown));
	sheet.Write(goal, Margin + 18.0, Margin + 2.0, 27.0, Ink.Faded(shown));
}

/** Dark behind words, soft at both ends, or white walls would swallow them. */
inline void DrawBacking(Sheet& sheet, double from, double y, double wide, double high, double strength)
{
	const double edge = 90.0;
	const Tint dark = Night.Faded(strength);
	sheet.Box(from, y, wide, high, dark);
	sheet.Shade(from - edge, y, edge, high, dark, -1, 0);
	sheet.Shade(from + wide, y, edge, high, dark, 1, 0);
}

/** What to press now. One line under the goal, away from the middle, where the enemy is. */
inline void DrawHint(Sheet& sheet, const std::string& hint, const HandsOn& hands, double shown)
{
	if (hint.empty() || shown <= 0.0)
	{
		return;
	}
	const std::string text = Prompted(hint, hands);
	const double size = 27.0, wide = KeyText(sheet, text, 0.0, 0.0, size, Ink, false), y = Margin + 74.0, from = Margin;
	DrawBacking(sheet, from - 10.0, y - 17.0, wide + 20.0, size + 34.0, 0.6 * shown);
	WriteKeys(sheet, text, from, y, size, Ink.Faded(shown));
}

/** Who speaks stands before a colon and is quieter than what they say. */
inline void DrawSpeech(Sheet& sheet, const std::string& line, double y)
{
	if (line.empty())
	{
		return;
	}
	const size_t colon = line.find(": ");
	const std::string who = colon == std::string::npos || colon > 24 ? "" : line.substr(0, colon + 1), what = who.empty() ? line : line.substr(colon + 2);
	const double size = 29.0, gap = who.empty() ? 0.0 : 10.0;
	const double wide = sheet.WidthOf(who, size) + gap + sheet.WidthOf(what, size), left = (sheet.Width - wide) * 0.5;
	DrawBacking(sheet, left, y - 8.0, wide, size + 18.0, 0.4);
	const double then = left + sheet.Write(who, left, y, size, Quiet) + gap;
	sheet.Write(what, then, y, size, Ink);
}

struct BodyView
{
	/** 0 whole, 1 useless, for each Zone. */
	double Hurt[static_cast<int>(Zone::Count)] = {};
	bool Broken[static_cast<int>(Zone::Count)] = {};
	bool Bleeds[static_cast<int>(Zone::Count)] = {};
	double BloodShare = 1.0, BleedingMlPerSec = 0.0, InsideMlPerSec = 0.0, HeartRate = 70.0, Oxygen = 1.0;
	bool Treating = false;
	double Treated = 0.0; // share of the bandage done
};

/** A small figure with the wounds on it. Its left arm is on the left of the picture, as when looking down at oneself. */
inline void DrawBody(Sheet& sheet, const BodyView& body, double shown, double beat)
{
	if (shown <= 0.0)
	{
		return;
	}
	const double x = Margin, foot = Sheet::Height - Margin, unit = 1.32;
	const Tint dark = Night.Faded(0.86 * shown);
	const double solid = 165.0, across = 620.0, step = 9.0;
	sheet.Shade(0.0, foot - solid, across, solid + Margin, dark, 1, 0);
	constexpr int soft = 10;
	for (int n = 0; n < soft; ++n) // and no hard edge above
	{
		sheet.Shade(0.0, foot - solid - step * (n + 1), across, step, dark.Faded(1.0 - (n + 0.5) / soft), 1, 0);
	}
	const auto part = [&](Zone zone, double left, double top, double wide, double high)
	{
		const int n = static_cast<int>(zone);
		const double hurt = std::clamp(body.Hurt[n], 0.0, 1.0);
		const bool bad = hurt > 0.02 || body.Broken[n] || body.Bleeds[n];
		const double pulse = body.Bleeds[n] ? 0.55 + 0.45 * beat : 0.85;
		const Tint ink = bad ? Blood.Faded((0.5 + 0.5 * hurt) * pulse) : Quiet.Faded(0.42);
		sheet.Box(x + left * unit, foot - 112.0 * unit + top * unit, wide * unit, high * unit, ink.Faded(shown));
		if (body.Broken[n])
		{
			sheet.Box(x + (left - 3.0) * unit, foot - 112.0 * unit + (top + high * 0.5) * unit, (wide + 6.0) * unit, 3.0, Ink.Faded(shown));
		}
	};
	part(Zone::Head, 20, 0, 14, 16);
	part(Zone::Neck, 24, 17, 6, 4);
	part(Zone::Thorax, 15, 22, 24, 20);
	part(Zone::Abdomen, 16, 43, 22, 10);
	part(Zone::Pelvis, 15, 54, 24, 8);
	part(Zone::LeftArm, 6, 22, 7, 38);
	part(Zone::RightArm, 41, 22, 7, 38);
	part(Zone::LeftLeg, 15, 63, 11, 49);
	part(Zone::RightLeg, 28, 63, 11, 49);

	const double left = x + 54.0 * unit + 22.0;
	double y = foot - 27.0;
	// Blood left in the body: under 60 % people pass out. While bandaging, the bar is the bandage.
	const double bar = 190.0, share = body.Treating ? body.Treated : (body.BloodShare - 0.5) / 0.5;
	const bool low = body.BloodShare < 0.8;
	sheet.Box(left, y + 14.0, bar, 5.0, Tint{1, 1, 1, 0.25 * shown});
	sheet.Box(left, y + 14.0, bar * std::clamp(share, 0.0, 1.0), 5.0, (body.Treating ? Ember : low ? Blood : Ink).Faded(shown));
	y -= 24.0;
	// The two worst things, the worst on top.
	struct Trouble { bool Is; std::string Words; };
	const Trouble troubles[] = {
		{body.Treating, "Bandaging"},
		{!body.Treating && body.BleedingMlPerSec > 12.0, "Bleeding badly"},
		{body.InsideMlPerSec > 1.0, "Bleeding inside"},
		{body.Oxygen < 0.92, "Short of breath"},
		{!body.Treating && body.BleedingMlPerSec >= 0.05 && body.BleedingMlPerSec <= 12.0, "Bleeding"},
		{true, Say("Blood %.0f %%", 100.0 * body.BloodShare)}};
	std::vector<std::string> worst;
	for (const Trouble& trouble : troubles)
	{
		if (trouble.Is && worst.size() < 2)
		{
			worst.push_back(trouble.Words);
		}
	}
	for (size_t n = worst.size(); n-- > 0; y -= 36.0)
	{
		sheet.Write(worst[n], left, y, 26.0, Ink.Faded(shown));
	}
}

struct GunView
{
	std::string Name;
	int Rounds = 0, Magazine = 1;
	bool Reloading = false;
	int Spare = -1; // cartridges carried besides, negative when nobody counts
};

inline void DrawGun(Sheet& sheet, const GunView& gun, double shown)
{
	if (shown <= 0.0)
	{
		return;
	}
	const double right = sheet.Width - Margin, y = Sheet::Height - Margin - 58.0;
	const bool low = gun.Rounds * 4 <= gun.Magazine;
	// A full magazine with one more cartridge in the chamber reads 30+1.
	const std::string rounds = gun.Rounds > gun.Magazine ? Say("%d+%d", gun.Magazine, gun.Rounds - gun.Magazine) : Say("%d", gun.Rounds);
	const double spare = gun.Spare >= 0 ? sheet.Write(Say("/ %d", gun.Spare), right, y + 24.0, 27.0, Quiet.Faded(shown), 1.0) + 10.0 : 0.0;
	sheet.Write(rounds, right - spare, y, 58.0, (gun.Rounds == 0 ? Blood : low ? Ember : Ink).Faded(shown), 1.0, Face::Bold);
	sheet.Write(gun.Reloading ? gun.Name + ", reloading" : gun.Name, right, y - 30.0, 23.0, Quiet.Faded(shown), 1.0);
}

/** How far the body leans, -1 to 1. */
inline void DrawLean(Sheet& sheet, double lean, double shown)
{
	if (shown <= 0.0)
	{
		return;
	}
	const double middle = sheet.Width * 0.5, y = Sheet::Height - Margin, half = 105.0, at = std::clamp(lean, -1.0, 1.0);
	sheet.Box(middle - half, y - 1.0, half * 2.0, 2.0, Ink.Faded(0.25 * shown));
	sheet.Box(at < 0.0 ? middle + at * half : middle, y - 1.0, std::fabs(at) * half, 2.0, Ink.Faded(0.8 * shown));
	sheet.Box(middle - 1.0, y - 5.0, 2.0, 10.0, Ink.Faded(0.5 * shown));
	sheet.Box(middle + at * half - 2.0, y - 9.0, 4.0, 18.0, Ink.Faded(shown));
}

inline void DrawDot(Sheet& sheet, double shown)
{
	const double x = sheet.Width * 0.5, y = Sheet::Height * 0.5;
	sheet.Box(x - 3.0, y - 3.0, 6.0, 6.0, Night.Faded(0.35 * shown));
	sheet.Box(x - 2.0, y - 2.0, 4.0, 4.0, Ink.Faded(0.7 * shown));
}

/** The middle of the view while the gun is lowered: a hollow square as long as it has to stay down, filled and with four strokes once aiming would bring it up. */
inline void DrawCross(Sheet& sheet, double shown, bool free)
{
	const double x = sheet.Width * 0.5, y = Sheet::Height * 0.5;
	const auto box = [&](double left, double top, double wide, double high, double alpha)
	{
		sheet.Box(x + left - 1.0, y + top - 1.0, wide + 2.0, high + 2.0, Night.Faded(0.4 * alpha * shown));
		sheet.Box(x + left, y + top, wide, high, Ink.Faded(alpha * shown));
	};
	if (free)
	{
		box(-3.0, -3.0, 6.0, 6.0, 1.0);
		for (const double side : {-19.0, 9.0})
		{
			box(side, -1.0, 10.0, 2.0, 1.0);
			box(-1.0, side, 2.0, 10.0, 1.0);
		}
		return;
	}
	box(-6.0, -6.0, 12.0, 2.0, 0.45);
	box(-6.0, 4.0, 12.0, 2.0, 0.45);
	box(-6.0, -4.0, 2.0, 8.0, 0.45);
	box(4.0, -4.0, 2.0, 8.0, 0.45);
}

/** A hit: the picture darkens from the side the bullet came from. Side is -1 left to 1 right, ahead 1 in front to -1 behind. */
inline void DrawHit(Sheet& sheet, double side, double ahead, double strength)
{
	const double wide = sheet.Width * 0.30, high = Sheet::Height * 0.34;
	const Tint ink = Tint::Of(70, 4, 2, 0.5 * strength);
	sheet.Shade(0.0, 0.0, wide, Sheet::Height, ink.Faded(std::max(-side, 0.0)), 1, 0);
	sheet.Shade(sheet.Width - wide, 0.0, wide, Sheet::Height, ink.Faded(std::max(side, 0.0)), -1, 0);
	sheet.Shade(0.0, 0.0, sheet.Width, high, ink.Faded(std::max(ahead, 0.0) * 0.8), 0, 1);
	sheet.Shade(0.0, Sheet::Height - high, sheet.Width, high, ink.Faded(std::max(-ahead, 0.0) * 0.8), 0, -1);
}

// ---------------------------------------------------------------- dying, and the end

struct DeathView
{
	double Seconds = 0.0;      // since he fell
	bool Unconscious = false;  // may still come round
	std::string Cause;         // what the body died of
	bool Slowly = false;       // and not of the shot itself
	bool Shot = false;
	Zone Where = Zone::Thorax; // of the last wound
	std::string Gun;
	double Metres = 0.0;
	double Side = 0.0, Ahead = 1.0; // where from, seen from the way the player looked
	double SeenShare = 0.0, SeenSeconds = 0.0;
	bool CanReturn = false;
	HandsOn Hands;
};

inline const char* ZoneName(Zone zone)
{
	switch (zone)
	{
	case Zone::Head: return "head";
	case Zone::Neck: return "neck";
	case Zone::Thorax: return "chest";
	case Zone::Abdomen: return "belly";
	case Zone::Pelvis: return "hips";
	case Zone::LeftArm: return "left arm";
	case Zone::RightArm: return "right arm";
	case Zone::LeftLeg: return "left leg";
	default: return "right leg";
	}
}

inline const char* FromWhere(double side, double ahead)
{
	return std::fabs(side) > std::fabs(ahead) ? (side < 0.0 ? "from the left" : "from the right") : ahead >= 0.0 ? "from the front" : "from behind";
}

/** The one thing to do better. */
inline std::string DeathAdvice(const DeathView& view)
{
	if (!view.Shot)
	{
		return "";
	}
	if (view.SeenSeconds < 0.15)
	{
		return "He fired where he expected you.";
	}
	const std::string seen = Say("He saw %.0f %% of you for %.1f seconds.", 100.0 * std::max(view.SeenShare, 0.01), view.SeenSeconds);
	if (view.SeenSeconds > 3.0)
	{
		return seen + " Go back sooner."; // so long is worse than any share
	}
	if (view.SeenShare > 0.45)
	{
		return seen + " Lean out instead of stepping out.";
	}
	return seen + (view.SeenSeconds > 1.2 ? " Go back sooner." : view.SeenShare > 0.2 ? " Show less." : "");
}

inline void DrawDeath(Sheet& sheet, const DeathView& view)
{
	const auto in = [&](double from, double takes) { return std::clamp((view.Seconds - from) / takes, 0.0, 1.0); };
	const double left = Margin * 2.0;
	if (view.Unconscious)
	{
		sheet.Write("You are passing out", sheet.Width * 0.5, 470.0, 44.0, Ink.Faded(in(0.0, 0.6)), 0.5, Face::Bold);
		sheet.Write("You come round if enough blood is left.", sheet.Width * 0.5, 536.0, 26.0, Quiet.Faded(in(0.0, 0.6)), 0.5);
		return;
	}
	sheet.Box(0.0, 0.0, sheet.Width, Sheet::Height, Night.Faded(0.80 * in(0.0, 1.4)));
	const double shown = in(0.25, 0.35);
	const std::string shot = std::string("Shot in the ") + ZoneName(view.Where), head = view.Shot && !view.Slowly ? shot : view.Cause;
	sheet.Box(left, 420.0, 64.0, 4.0, Blood.Faded(shown));
	sheet.Write(head, left, 440.0, 64.0, Ink.Faded(shown), 0.0, Face::Bold);
	if (view.Shot)
	{
		std::string by = (view.Slowly ? shot + ", " : "") + view.Gun + ", ";
		by += view.Metres < 1.5 ? "point blank, " : Say("%.0f metres away, ", view.Metres);
		by += FromWhere(view.Side, view.Ahead);
		sheet.Write(by, left, 520.0, 30.0, Quiet.Faded(shown));
		sheet.Write(DeathAdvice(view), left, 566.0, 30.0, Ink.Faded(shown));
	}
	if (view.CanReturn)
	{
		WriteKeys(sheet, Prompted("{press} Again", view.Hands), left, 660.0, 27.0, Ink.Faded(in(0.8, 0.3)));
	}
}

struct EndView
{
	double Seconds = 0.0; // since the picture went dark
	double Time = 0.0;
	int Shots = 0, Hits = 0, Deaths = 0;
	HandsOn Hands;
};

inline void DrawEnd(Sheet& sheet, const EndView& view)
{
	const auto in = [&](double from) { return std::clamp((view.Seconds - from) / 0.9, 0.0, 1.0); };
	const double left = Margin * 2.0;
	sheet.Box(left, 330.0, 64.0, 4.0, Ember.Faded(in(1.5)));
	sheet.Write("You got out", left, 352.0, 92.0, Ink.Faded(in(1.5)), 0.0, Face::Bold);
	const int whole = static_cast<int>(view.Time);
	struct Row { const char* Name; std::string Value; };
	const Row rows[] = {
		{"Time", Say("%d:%02d", whole / 60, whole % 60)},
		{"Shots", Say("%d", view.Shots)},
		{"On target", view.Shots > 0 ? Say("%.0f %%", 100.0 * view.Hits / view.Shots) : "-"},
		{"Deaths", Say("%d", view.Deaths)}};
	double x = left, when = 2.8;
	for (const Row& row : rows)
	{
		sheet.Write(row.Value, x, 530.0, 56.0, Ink.Faded(in(when)));
		sheet.Write(row.Name, x, 598.0, 24.0, Quiet.Faded(in(when)));
		x += 260.0;
		when += 0.45;
	}
	WriteKeys(sheet, Prompted("{press} Play again   {back} Start screen", view.Hands), left, 730.0, 25.0, Quiet.Faded(in(5.0)));
}
}
}
