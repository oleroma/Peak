// The values that can be changed while the game runs, and the window that changes them.
#include "Check.h"
#include "Cheats.h"
#include "CornerShot.h"
#include "CrewSense.h"
#include "HandLine.h"
#include "HandSwap.h"
#include "HitReaction.h"
#include "Motion.h"
#include "Physiology.h"
#include "ShotKick.h"
#include "TuneWindow.h"

#include <set>

using namespace PeakCore;

namespace
{
Tuned Reach{"Test", "Reach", 32.0, 10.0, 60.0, 5.0, "cm", "How far."};
Tuned Below{"Test", "Below", -4.0, -20.0, 20.0, 0.5};
TunedSwitch Line{"Test", "Line", true};
TunedChoice Start{"Test", "Start", 0, {"Hold the button", "By itself at a corner"}};

void Values()
{
	EXPECT(Reach == 32.0 && Line && Start == 0 && !Reach.Changed());
	Reach.Move(1);
	EXPECT_NEAR(Reach, 35.0, 1e-9);
	Reach.Move(-1);
	EXPECT_NEAR(Reach, 32.0, 1e-9); // the default is never jumped over
	Reach.Move(-1);
	EXPECT_NEAR(Reach, 30.0, 1e-9);
	Reach.Move(100);
	EXPECT_NEAR(Reach, 32.0, 1e-9);
	Reach.Move(100);
	EXPECT_NEAR(Reach, 60.0, 1e-9);
	Reach.Set(std::nan(""));
	EXPECT_NEAR(Reach, 60.0, 1e-9);
	Start.Move(-1);
	EXPECT(Start == 1);
	Start.Move(1);
	EXPECT(Start == 0);
	Tuning::ResetAll();
	EXPECT(Tuning::CountChanged() == 0);
	int before = 0, during = 0, after = 0;
	double elsewhere = 3.0;
	Tunable::Each([&](Tunable&) { ++before; });
	{
		TunedLink link("Test", "Link", 1.0, 0.0, 5.0, 1.0, "", "", [&] { return elsewhere; }, [&](double v) { elsewhere = v; });
		Tunable::Each([&](Tunable&) { ++during; });
		EXPECT(link.Changed());
		Tuning::ResetAll();
		EXPECT_NEAR(elsewhere, 1.0, 1e-9);
	}
	Tunable::Each([&](Tunable&) { ++after; });
	EXPECT(during == before + 1 && after == before);
}

/** What every line of the game has to keep. */
void AllLines()
{
	std::set<std::string> names;
	Tunable::Each([&](const Tunable& one)
	{
		const std::string name = std::string(one.Section) + " / " + one.Name;
		if (!names.insert(name).second || std::string(one.Name).find(" = ") != std::string::npos || !(one.Lowest <= one.Default && one.Default <= one.Highest) || one.Step <= 0.0
			|| one.Changed() || !one.Slides() == one.Choices.empty())
		{
			std::printf("  bad line: %s\n", name.c_str());
			EXPECT(false);
		}
	});
	EXPECT(names.size() > 40);
}

void Texts()
{
	Reach.Set(47.0);
	Below.Set(-7.5);
	Start.Set(1);
	Line.Set(0);
	const std::string mine = Tuning::Write(false);
	EXPECT(mine.find("Test / Reach = 47 cm (default 32)") != std::string::npos);
	EXPECT(mine.find("Off Kilter tuning, 4 values changed") == 0);
	Tuning::ResetAll();
	Tuning::ReadResult result = Tuning::Read(mine);
	EXPECT(result.Taken == 4 && result.Unknown == 0 && Reach == 47.0 && Below == -7.5 && Start == 1 && !Line);
	Tuning::ResetAll();
	// After a messenger: quoted, listed, other line ends, words around it, and a value from a newer game.
	result = Tuning::Read("Here you go!\r\n> Test / Reach = 47 cm (default 32)\r\n- Test / Below = -7.5 (default -4.0)\r\nTest / Start = By itself at a corner\r\nTest / Gone = 3\r\nTest / Line = Maybe\r\n");
	EXPECT(result.Taken == 3 && result.Unknown == 2 && Reach == 47.0 && Below == -7.5 && Start == 1 && Line);
	Tuning::ResetAll();
	result = Tuning::Read("Test / Reach = 900 cm");
	EXPECT(result.Taken == 1 && Reach == 60.0); // no more than the window allows
	Tuning::ResetAll();
	const std::string all = Tuning::Write(true);
	EXPECT(Tuning::Read(all).Unknown == 0 && Tuning::CountChanged() == 0); // rounding for the text changes nothing
}

double Wide(const std::string& words, double size, Face) { return static_cast<double>(words.size()) * size * 0.5; }

struct Player
{
	TuneWindow Window;
	TuneHands Hands;
	bool Changed = false;

	TuneAsk Once(TuneHands hands)
	{
		hands.Seconds = 1.0 / 60.0;
		const TuneAsk ask = Window.Update(hands, Changed);
		bool none = false;
		TuneHands rest;
		rest.Seconds = 1.0 / 60.0;
		Window.Update(rest, none); // the key is let go
		return ask;
	}
	TuneAsk Press() { TuneHands h; h.Press = true; return Once(h); }
	void Down(int way) { TuneHands h; h.Down = way; Once(h); }
	void Side(int way) { TuneHands h; h.Side = way; Once(h); }
	bool GoTo(const std::string& label)
	{
		for (int n = 0; n < 300; ++n)
		{
			if (Window.GetRows()[static_cast<size_t>(Window.GetIndex())].Label == label)
			{
				return true;
			}
			Down(1);
		}
		return false;
	}
	double Y(int row) const { return Window.TopOf(row) + 10.0; }
};

void ByKeys()
{
	Player p;
	p.Window.Take();
	EXPECT(p.Window.InHand() && p.Window.GetRows()[static_cast<size_t>(p.Window.GetIndex())].Kind == TuneWindow::RowKind::Value); // ready at the first value
	EXPECT(p.GoTo("Test"));
	EXPECT(p.Press() == TuneAsk::None);
	EXPECT(p.GoTo("Reach"));
	p.Side(1);
	EXPECT(p.Changed && Reach == 35.0 && p.Window.NeedsSaving());
	TuneHands hold;
	hold.Side = 1;
	hold.Seconds = 1.0 / 60.0;
	for (int n = 0; n < 60; ++n)
	{
		p.Window.Update(hold, p.Changed);
	}
	EXPECT(Reach == 60.0);
	TuneHands back;
	back.Default = true;
	p.Once(back);
	EXPECT(p.Changed && Reach == 32.0);
	// A held key does not make a switch flicker.
	EXPECT(p.GoTo("Line"));
	int flips = 0;
	for (int n = 0; n < 120; ++n)
	{
		p.Window.Update(hold, p.Changed);
		flips += p.Changed ? 1 : 0;
	}
	EXPECT(flips == 1 && !Line);
	Line.Reset();
	// Every line can be reached, and is in view when it is chosen.
	Reach.Set(50.0);
	EXPECT(p.GoTo(TuneWindow::Last));
	const double bottom = p.Window.Top() + p.Window.High();
	EXPECT(p.Window.TopOf(p.Window.GetIndex()) > p.Window.Top() && p.Window.TopOf(p.Window.GetIndex()) < bottom - TuneWindow::NoteHigh);
	p.Press();
	EXPECT(p.GoTo("Compare with the defaults"));
	p.Press();
	EXPECT(p.Window.IsComparing() && Reach == 32.0);
	p.Press();
	EXPECT(!p.Window.IsComparing() && Reach == 50.0);
	EXPECT(p.GoTo("Compare with the defaults"));
	p.Press();
	EXPECT(p.GoTo("Copy what I changed"));
	EXPECT(p.Press() == TuneAsk::CopyChanged && Reach == 50.0); // one's own values are copied, not the defaults
	EXPECT(p.GoTo("Compare with the defaults"));
	p.Press();
	p.Window.Shut();
	EXPECT(Reach == 50.0 && !p.Window.IsOpen() && p.Window.GetRows().empty());
	p.Window.Take();
	EXPECT(p.GoTo("Reset everything"));
	p.Press();
	EXPECT(Reach == 50.0); // asked twice
	p.Press();
	EXPECT(Reach == 32.0 && Tuning::CountChanged() == 0);
	EXPECT(p.GoTo("Tuning"));
	p.Press();
	EXPECT(p.Window.IsFolded() && p.Window.GetRows().size() == 1);
	p.Down(1);
	p.Down(-1);
	p.Side(-1);
	EXPECT(p.Window.Left() < 100.0);
}

void ByMouse()
{
	Player p;
	p.Window.Take();
	p.Down(1);
	const auto at = [&](double x, double y, bool click)
	{
		TuneHands h;
		h.X = p.Window.Left() + x;
		h.Y = y;
		h.Moved = h.Holds = true;
		h.Click = click;
		return h;
	};
	EXPECT(p.GoTo("Test"));
	p.Press();
	EXPECT(p.GoTo("Reach"));
	const int row = p.Window.GetIndex();
	// Drag the bar past its end and back to the default.
	p.Window.Update(at(TuneWindow::BarFrom + 70.0, p.Y(row), true), p.Changed);
	EXPECT(p.Changed && Reach > 30.0 && Reach < 38.0);
	p.Window.Update(at(5000.0, 20.0, false), p.Changed);
	EXPECT(Reach == 60.0 && p.Window.GetIndex() == row);
	const double usual = (32.0 - 10.0) / 50.0 * TuneWindow::BarWide;
	p.Window.Update(at(TuneWindow::BarFrom + usual + 0.4, 20.0, false), p.Changed);
	EXPECT(Reach == 32.0);
	p.Once({});
	Reach.Set(40.0);
	TuneHands right = at(50.0, p.Y(row), false);
	right.Holds = false;
	right.RightClick = true;
	p.Once(right);
	EXPECT(Reach == 32.0);
	// The title drags the window, but never out of the picture.
	p.Window.Update(at(100.0, p.Window.Top() + 5.0, true), p.Changed);
	TuneHands far;
	far.X = -4000.0;
	far.Y = 9000.0;
	far.Moved = far.Holds = true;
	p.Window.Update(far, p.Changed);
	EXPECT(p.Window.Left() >= 0.0 && p.Window.Top() + p.Window.High() <= Sheet::Height);
	p.Once({});
	TuneHands beside = at(-20.0, p.Window.Top() + 60.0, true);
	beside.X = p.Window.Left() + TuneWindow::Wide + 50.0;
	EXPECT(p.Once(beside) == TuneAsk::LetGo);
	EXPECT(p.Once(at(TuneWindow::Wide - 20.0, p.Window.Top() + 10.0, true)) == TuneAsk::Close);
	Tuning::ResetAll();
}

/** Nothing leaves the window, in any picture, for any controller. */
void Fits()
{
	for (const double wide : {1440.0, 1920.0, 2560.0})
	{
		for (const InputDevice pad : {InputDevice::Keyboard, InputDevice::SonyPad, InputDevice::OtherPad})
		{
			Player p;
			p.Hands.PageWidth = wide;
			p.Window.Take();
			const size_t sections = Tuning::SectionOrder().size() + 2;
			for (size_t n = 0; n < sections; ++n)
			{
				TuneHands leap;
				leap.PageWidth = wide;
				leap.Leap = 1;
				p.Once(leap);
				if (n > 0)
				{
					p.Press();
				}
				Sheet sheet(wide, Wide);
				HandsOn hands;
				hands.Pad = pad;
				p.Window.Draw(sheet, hands, 0.0);
				EXPECT(!sheet.Marks.empty());
				for (const Mark& m : sheet.Marks)
				{
					EXPECT(m.X >= p.Window.Left() - 0.1 && m.X + m.W <= p.Window.Left() + TuneWindow::Wide + 0.1 && m.Y >= p.Window.Top() - 0.1 && m.Y + m.H <= p.Window.Top() + p.Window.High() + 0.1);
				}
			}
		}
	}
	TuneWindow closed;
	Sheet sheet(1920.0, Wide);
	closed.Draw(sheet, HandsOn(), 0.0);
	EXPECT(sheet.Marks.empty() && closed.GetRows().empty());
}
}

int main()
{
	AllLines();
	Values();
	Texts();
	ByKeys();
	ByMouse();
	Fits();
	return Report();
}
