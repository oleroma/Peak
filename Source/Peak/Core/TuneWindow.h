// The floating window over the running game that shows and changes everything in Tuning.h. Rules and drawing, without the engine:
// PeakTuner.cpp brings the hands to it. Pixels at a height of 1080, like every Sheet.
#pragma once

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Prompts.h"
#include "Screens.h"
#include "Tuning.h"

namespace PeakCore
{
/** What the hands did in this frame. */
struct TuneHands
{
	double Seconds = 0.0;
	double PageWidth = 1920.0;
	int Down = 0, Side = 0; // held: 1 down or right, -1 up or left
	int Leap = 0;           // to the next section or the one before, once
	bool Press = false;
	bool Default = false;   // the chosen line goes back
	double X = 0.0, Y = 0.0; // of the pointer
	bool Moved = false, Click = false, Holds = false, RightClick = false;
	int Wheel = 0;          // 1 down
};

enum class TuneAsk { None, CopyChanged, CopyAll, Paste, LetGo, Close };

class TuneWindow
{
public:
	static constexpr double Wide = 640.0, TitleHigh = 44.0, RowHigh = 34.0, NoteHigh = 143.0, Edge = 24.0, Pad = 16.0;
	static constexpr double BarFrom = 318.0, BarWide = 128.0;
	static constexpr int MostRows = 12;
	static constexpr double RepeatAfter = 0.35, RepeatEvery = 0.05, HurryAfter = 1.6;

	enum class RowKind { Title, Section, Value, Action };
	struct Row
	{
		RowKind Kind = RowKind::Title;
		std::string Label;
		Tunable* Of = nullptr;
		TuneAsk Asks = TuneAsk::None;
		int Action = 0;
	};
	enum Actions { Compare, CopyChanged, CopyAll, Paste, ResetAll };
	static constexpr const char* Last = "Copy, paste and reset";

	/** Shown at all. */
	bool IsOpen() const { return Open; }
	/** Keys and pointer go to the window. Otherwise it only shows, and the game has everything. */
	bool InHand() const { return Open && Taken; }
	bool IsFolded() const { return Folded; }
	bool IsComparing() const { return !Mine.empty(); }
	const std::string& Chosen() const { return At; }
	/** Something is not in the file yet. */
	bool NeedsSaving() const { return Dirty; }
	void WasSaved() { Dirty = false; }

	void Take()
	{
		if (!Open)
		{
			Rebuild();
		}
		Open = Taken = true;
	}
	void LetGo()
	{
		Taken = false;
		Dragging = Sliding = false;
		Sure = false;
	}
	void Shut()
	{
		LetGo();
		EndCompare();
		Open = false;
		Rows.clear(); // nothing is kept while it is closed
	}
	/** What came of copying or pasting, for a few seconds. */
	void Say(const std::string& words)
	{
		News = words;
		NewsLeft = 5.0;
	}
	/** Puts one's own values back before they are copied or saved. */
	void EndCompare()
	{
		for (const auto& [one, value] : Mine)
		{
			one->Set(value);
		}
		Mine.clear();
	}
	void MarkChanged() { Dirty = true; }

	/** Only while it is in hand. Says what the engine has to do, and whether a value is different now. */
	TuneAsk Update(const TuneHands& hands, bool& changed)
	{
		changed = false;
		Rebuild();
		Page = hands.PageWidth;
		PlaceIn();
		if (hands.Moved || hands.Click || hands.Holds || hands.RightClick || Dragging || Sliding)
		{
			if (const TuneAsk ask = UsePointer(hands, changed); ask != TuneAsk::None)
			{
				return ask;
			}
		}
		const int count = static_cast<int>(Rows.size());
		if (hands.Wheel != 0)
		{
			First = std::clamp(First + hands.Wheel * 2, 0, std::max(count - 1 - MostRows, 0)); // the title does not scroll
		}
		const int down = Repeat(hands.Down, DownFor, hands.Seconds);
		const int side = Repeat(hands.Side, SideFor, hands.Seconds);
		if (hands.Leap != 0)
		{
			LeapTo(hands.Leap);
		}
		if (down != 0)
		{
			// Fresh presses go round, a held key stops at the ends.
			const int to = Index + down;
			Choose(DownFor == 0.0 ? (to + count) % count : std::clamp(to, 0, count - 1), true);
		}
		if (side != 0)
		{
			changed |= MoveBy(side, SideFor == 0.0);
		}
		if (hands.Default && Now().Of)
		{
			EndCompare();
			Now().Of->Reset();
			changed = true;
		}
		const TuneAsk ask = hands.Press ? PressRow(changed) : TuneAsk::None;
		Dirty |= changed;
		return ask;
	}

	void Draw(Sheet& sheet, const HandsOn& hands, double seconds)
	{
		using namespace Screens;
		if (!Open)
		{
			return;
		}
		NewsLeft -= seconds;
		Page = sheet.Width;
		PlaceIn();
		const double strong = Taken ? 1.0 : 0.72;
		const double high = High();
		sheet.Box(X, Y, Wide, high, Night.Faded(Taken ? 0.86 : 0.5));
		sheet.Box(X, Y, Wide, TitleHigh, Taken ? Tint::Of(58, 36, 24, 0.95) : Night.Faded(0.5));
		if (Taken)
		{
			sheet.Outline(X, Y, Wide, high, 1.5, Ember.Faded(0.7));
		}
		const int changedNow = IsComparing() ? static_cast<int>(Mine.size()) : Tuning::CountChanged();
		const std::string title = IsComparing() ? "Defaults, to compare" : "Tuning";
		const double titled = sheet.Write(title, X + Pad, Y + 10.0, 24.0, Index == 0 && Taken ? Ember : Ink.Faded(strong), 0.0, Face::Bold);
		sheet.Write(IsComparing() ? Screens::Say("%d of yours are waiting", changedNow) : changedNow == 0 ? std::string("all as they came") : Screens::Say("%d changed", changedNow), X + Pad + titled + 18.0, Y + 12.0, Smallest,
			changedNow > 0 ? Ember.Faded(strong) : Quiet.Faded(strong));
		sheet.Write(Folded ? "+" : "\xE2\x80\x93", X + Wide - 66.0, Y + 9.0, 26.0, Ink.Faded(strong), 0.5, Face::Bold);
		sheet.Write("\xC3\x97", X + Wide - 24.0, Y + 8.0, 28.0, Ink.Faded(strong), 0.5, Face::Bold);
		if (Folded)
		{
			return;
		}
		const int count = static_cast<int>(Rows.size());
		for (int n = First + 1; n < count && n <= First + MostRows; ++n)
		{
			DrawRow(sheet, Rows[static_cast<size_t>(n)], n, TopOf(n), strong);
		}
		if (count - 1 > MostRows)
		{
			const double all = MostRows * RowHigh, piece = all * MostRows / (count - 1);
			sheet.Box(X + Wide - 5.0, Y + TitleHigh + (all - piece) * First / std::max(count - 1 - MostRows, 1), 3.0, piece, Quiet.Faded(0.6 * strong));
		}
		DrawNote(sheet, hands, strong);
	}

	double High() const { return Folded ? TitleHigh : TitleHigh + VisibleRows() * RowHigh + NoteHigh; }
	double Left() const { return X; }
	double Top() const { return Y; }
	bool Covers(double x, double y) const { return Open && x >= X && x < X + Wide && y >= Y && y < Y + High(); }
	const std::vector<Row>& GetRows() const { return Rows; }
	int GetIndex() const { return Index; }
	/** The upper edge of a line, whether it is scrolled into view or not. */
	double TopOf(int row) const { return row == 0 ? Y : Y + TitleHigh + (row - 1 - First) * RowHigh; }

private:
	static std::string KeyOf(const Row& row) { return row.Of ? std::string(row.Of->Section) + "/" + row.Of->Name : row.Kind == RowKind::Title ? std::string() : "/" + row.Label; }
	const Row& Now() const { return Rows[static_cast<size_t>(Index)]; }
	int VisibleRows() const { return std::min(static_cast<int>(Rows.size()) - 1, MostRows); }

	/** Other values may come and go with the level, so the lines are made again and the chosen one is found by its name. */
	void Rebuild()
	{
		Rows.clear();
		Rows.push_back({RowKind::Title, "Tuning"});
		if (!Folded)
		{
			std::string section;
			for (Tunable* one : Tuning::Sorted())
			{
				if (section != one->Section)
				{
					section = one->Section;
					Rows.push_back({RowKind::Section, section});
					if (FirstTime)
					{
						Unfolded.insert(section); // the first section stands open
						FirstTime = false;
						At = KeyOf({RowKind::Value, one->Name, one});
					}
				}
				if (Unfolded.count(section))
				{
					Rows.push_back({RowKind::Value, one->Name, one});
				}
			}
			Rows.push_back({RowKind::Section, Last});
			if (Unfolded.count(Last))
			{
				Rows.push_back({RowKind::Action, IsComparing() ? "Back to my values" : "Compare with the defaults", nullptr, TuneAsk::None, Compare});
				Rows.push_back({RowKind::Action, "Copy what I changed", nullptr, TuneAsk::CopyChanged, CopyChanged});
				Rows.push_back({RowKind::Action, "Copy everything", nullptr, TuneAsk::CopyAll, CopyAll});
				Rows.push_back({RowKind::Action, "Paste values", nullptr, TuneAsk::Paste, Paste});
				Rows.push_back({RowKind::Action, Sure ? "Press again to reset everything" : "Reset everything", nullptr, TuneAsk::None, ResetAll});
			}
		}
		const int count = static_cast<int>(Rows.size());
		int found = -1;
		for (int n = 0; n < count && found < 0; ++n)
		{
			found = KeyOf(Rows[static_cast<size_t>(n)]) == At ? n : -1;
		}
		Index = found >= 0 ? found : std::clamp(Index, 0, count - 1);
		First = std::clamp(First, 0, std::max(count - 1 - MostRows, 0));
	}

	void Choose(int row, bool scroll)
	{
		if (row != Index)
		{
			Sure = false;
		}
		Index = row;
		At = KeyOf(Rows[static_cast<size_t>(row)]);
		if (scroll && row > 0)
		{
			// One line stays visible on either side of the chosen one.
			First = std::clamp(First, row + 1 - MostRows, std::max(row - 2, 0));
			First = std::clamp(First, 0, std::max(static_cast<int>(Rows.size()) - 1 - MostRows, 0));
		}
	}

	void LeapTo(int direction)
	{
		const int count = static_cast<int>(Rows.size());
		for (int n = Index + direction; n >= 0 && n < count; n += direction)
		{
			if (Rows[static_cast<size_t>(n)].Kind == RowKind::Section || n == 0)
			{
				Choose(n, true);
				return;
			}
		}
	}

	/** Steps of a held direction: at once, then after a moment more and more. */
	static int Repeat(int held, double& heldFor, double seconds)
	{
		if (held == 0)
		{
			heldFor = -1.0;
			return 0;
		}
		if (heldFor < 0.0)
		{
			heldFor = 0.0;
			return held;
		}
		const double before = heldFor;
		heldFor += std::min(seconds, 0.1);
		const auto ticks = [](double t) { return t < RepeatAfter ? 0 : 1 + static_cast<int>((t - RepeatAfter) / RepeatEvery); };
		return held * (ticks(heldFor) - ticks(before)) * (heldFor > HurryAfter ? 4 : 1);
	}

	/** Left and right on the chosen line. */
	bool MoveBy(int steps, bool fresh)
	{
		const Row row = Now();
		if (row.Kind == RowKind::Title)
		{
			X = steps > 0 ? Page : 0.0; // to the other side of the picture
			PlaceIn();
			return false;
		}
		if (row.Kind == RowKind::Section)
		{
			steps > 0 ? static_cast<void>(Unfolded.insert(row.Label)) : static_cast<void>(Unfolded.erase(row.Label));
			Rebuild();
			return false;
		}
		if (!row.Of || (!row.Of->Slides() && !fresh)) // a switch must not flicker
		{
			return false;
		}
		EndCompare();
		row.Of->Move(steps);
		return true;
	}

	TuneAsk PressRow(bool& changed)
	{
		const Row row = Now();
		switch (row.Kind)
		{
		case RowKind::Title:
			Folded = !Folded;
			Rebuild();
			return TuneAsk::None;
		case RowKind::Section:
			if (!Unfolded.erase(row.Label))
			{
				Unfolded.insert(row.Label);
			}
			Rebuild();
			return TuneAsk::None;
		case RowKind::Value:
			if (!row.Of->Slides())
			{
				EndCompare();
				row.Of->Move(1);
				changed = true;
			}
			return TuneAsk::None;
		default:
			break;
		}
		if (row.Action == Compare)
		{
			StartOrEndCompare();
			changed = true;
		}
		else if (row.Action == ResetAll)
		{
			if (Sure)
			{
				EndCompare();
				Tuning::ResetAll();
				changed = true;
				Say("Everything is as it came.");
			}
			Sure = !Sure;
		}
		else
		{
			changed = IsComparing();
			EndCompare();
		}
		Rebuild();
		if (row.Action == Compare || row.Action == ResetAll)
		{
			At = KeyOf(Rows[static_cast<size_t>(Index)]); // its words have changed
		}
		return row.Asks;
	}

	void StartOrEndCompare()
	{
		if (IsComparing())
		{
			EndCompare();
			return;
		}
		Tunable::Each([this](Tunable& one)
		{
			if (one.Changed())
			{
				Mine.emplace_back(&one, one.Get());
			}
		});
		Tuning::ResetAll();
		if (Mine.empty())
		{
			Say("Nothing is changed yet.");
		}
	}

	TuneAsk UsePointer(const TuneHands& hands, bool& changed)
	{
		const double x = hands.X, y = hands.Y;
		if (Dragging)
		{
			X = x - GrabX;
			Y = y - GrabY;
			PlaceIn();
			Dragging = hands.Holds;
			return TuneAsk::None;
		}
		if (Sliding)
		{
			if (Tunable* one = Now().Of; one && hands.Moved)
			{
				changed |= SlideTo(*one, x);
			}
			Sliding = hands.Holds;
			return TuneAsk::None;
		}
		if (!Covers(x, y))
		{
			return hands.Click ? TuneAsk::LetGo : TuneAsk::None;
		}
		int over = -1;
		if (y < Y + TitleHigh)
		{
			over = 0;
		}
		else if (const int line = static_cast<int>((y - Y - TitleHigh) / RowHigh); line < VisibleRows())
		{
			over = First + 1 + line;
		}
		if (over < 0)
		{
			return TuneAsk::None; // the note
		}
		if (over != Index && (hands.Moved || hands.Click || hands.RightClick))
		{
			Choose(over, false);
		}
		Tunable* one = Now().Of;
		if (hands.RightClick && one)
		{
			EndCompare();
			one->Reset();
			changed = true;
			return TuneAsk::None;
		}
		if (!hands.Click)
		{
			return TuneAsk::None;
		}
		if (over == 0)
		{
			if (x > X + Wide - 45.0)
			{
				return TuneAsk::Close;
			}
			if (x > X + Wide - 88.0)
			{
				return PressRow(changed);
			}
			Dragging = true;
			GrabX = x - X;
			GrabY = y - Y;
			return TuneAsk::None;
		}
		if (one && one->Slides())
		{
			constexpr double beside = 14.0; // still counts, or the ends could not be reached
			if (x > X + BarFrom - beside && x < X + BarFrom + BarWide + beside)
			{
				Sliding = true;
				changed |= SlideTo(*one, x);
			}
			return TuneAsk::None;
		}
		const TuneAsk ask = PressRow(changed);
		Dirty |= changed;
		return ask;
	}

	bool SlideTo(Tunable& one, double x)
	{
		EndCompare();
		const double before = one.Get();
		one.SlideTo((x - X - BarFrom) / BarWide);
		return one.Get() != before;
	}

	void PlaceIn()
	{
		if (!Placed)
		{
			X = Page;
			Y = 96.0;
			Placed = true;
		}
		X = std::clamp(X, Edge, std::max(Page - Wide - Edge, Edge));
		Y = std::clamp(Y, Edge, std::max(Sheet::Height - High() - Edge, Edge));
	}

	void DrawRow(Sheet& sheet, const Row& row, int n, double top, double strong) const
	{
		using namespace Screens;
		const bool chosen = n == Index && Taken;
		const double words = top + 6.0;
		if (chosen)
		{
			sheet.Box(X + 2.0, top, Wide - 9.0, RowHigh, Tint{1, 1, 1, 0.08});
			sheet.Box(X + 2.0, top, 4.0, RowHigh, Ember);
		}
		if (row.Kind == RowKind::Section)
		{
			const bool open = Unfolded.count(row.Label) > 0;
			sheet.Write(open ? "\xE2\x80\x93" : "+", X + Pad + 6.0, words, Smallest, Quiet.Faded(strong), 0.5, Face::Bold);
			sheet.Write(row.Label, X + Pad + 20.0, words, Smallest, chosen ? Ink : Quiet.Faded(strong), 0.0, Face::Bold);
			int changed = 0;
			Tunable::Each([&](const Tunable& one) { changed += row.Label == one.Section && one.Changed() ? 1 : 0; });
			if (changed > 0)
			{
				sheet.Write(Screens::Say("%d changed", changed), X + Wide - Pad, words, Smallest, Ember.Faded(0.8 * strong), 1.0);
			}
			return;
		}
		sheet.Write(row.Label, X + Pad + 20.0, words, Smallest, Ink.Faded(strong * (chosen ? 1.0 : 0.85)));
		if (!row.Of)
		{
			return;
		}
		const Tunable& one = *row.Of;
		const Tint ink = one.Changed() ? Ember.Faded(strong) : Ink.Faded(strong * 0.85);
		const std::string unit = *one.Unit ? std::string(" ") + one.Unit : std::string();
		if (one.Slides())
		{
			const double bar = X + BarFrom, middle = top + RowHigh * 0.5;
			const double usual = (one.Default - one.Lowest) / (one.Highest - one.Lowest), here = one.Along();
			sheet.Box(bar, middle - 1.5, BarWide, 3.0, Tint{1, 1, 1, 0.16 * strong});
			sheet.Box(bar + BarWide * std::min(usual, here), middle - 1.5, BarWide * std::fabs(here - usual), 3.0, ink);
			sheet.Box(bar + BarWide * usual - 1.0, middle - 7.0, 2.0, 14.0, Quiet.Faded(strong)); // the default
			sheet.Box(bar + BarWide * here - 3.0, middle - 9.0, 6.0, 18.0, ink);
		}
		sheet.Write(one.Text() + unit, X + Wide - Pad, words, Smallest, ink, 1.0);
	}

	void DrawNote(Sheet& sheet, const HandsOn& hands, double strong) const
	{
		using namespace Screens;
		const double top = Y + TitleHigh + VisibleRows() * RowHigh;
		sheet.Box(X + Pad, top + 5.0, Wide - 2.0 * Pad, 1.0, Quiet.Faded(0.35 * strong));
		const Row& row = Now();
		std::string note;
		if (NewsLeft > 0.0)
		{
			note = News;
		}
		else if (row.Of)
		{
			const std::string unit = *row.Of->Unit ? std::string(" ") + row.Of->Unit : std::string();
			note = "Default: " + row.Of->TextOf(row.Of->Default) + unit + ". " + row.Of->Note;
		}
		else if (row.Kind == RowKind::Action)
		{
			note = row.Action == Compare ? "Play with the defaults for a moment, and get your values back."
				: row.Action == CopyChanged ? "To the clipboard, as text for a message. Yours are also kept in Saved/PeakTuning.txt."
				: row.Action == CopyAll ? "The same, with the values that are still as they came."
				: row.Action == Paste ? "Takes the values out of a copied text. Everything that is not in it stays."
				: "Every value, also those that the settings menu has.";
		}
		else
		{
			note = row.Kind == RowKind::Title ? "Left and right move the window, pressing folds it. A mouse can drag it." : "";
		}
		const auto lines = sheet.Wrap(note, Smallest, Wide - 2.0 * Pad);
		for (size_t n = 0; n < lines.size() && n < 3; ++n)
		{
			sheet.Write(lines[n], X + Pad, top + 13.0 + 25.0 * static_cast<double>(n), Smallest, NewsLeft > 0.0 ? Ember.Faded(strong) : Quiet.Faded(strong));
		}
		const char* keys = !Taken ? (hands.Pad == InputDevice::Keyboard ? "[F2] Change values" : hands.Pad == InputDevice::SonyPad ? "[L1] + [Share] Change values" : "[LB] + [View] Change values")
			: hands.Pad == InputDevice::Keyboard ? "[Backspace] Default  [Click beside] Play on  [F2] Close"
			: hands.Pad == InputDevice::SonyPad ? "[Square] Default  [Circle] Play on  [L1] + [Share] Close" : "[X] Default  [B] Play on  [LB] + [View] Close";
		WriteKeys(sheet, keys, X + Pad, top + NoteHigh - 37.0, Smallest, Quiet.Faded(strong));
	}

	bool Open = false, Taken = false, Folded = false, Placed = false;
	bool FirstTime = true, Dirty = false, Sure = false;
	bool Dragging = false, Sliding = false;
	double X = 0.0, Y = 0.0, GrabX = 0.0, GrabY = 0.0, Page = 1920.0;
	double DownFor = -1.0, SideFor = -1.0;
	std::vector<Row> Rows;
	std::set<std::string> Unfolded;
	std::string At; // the chosen line
	int Index = 0;
	int First = 0;  // lines scrolled away above
	std::vector<std::pair<Tunable*, double>> Mine; // while the defaults are being tried
	std::string News;
	double NewsLeft = 0.0;
};
}
