// The start screen's picture: threads of light that hang from top to bottom. Seen from the front they are one thing, from the
// side another, and between two pairs all of them run together into a single thread. No engine here: Content/Menu/Threads.bin
// (made by Tools/menu/bake.js) goes in, thin strips of light on a Sheet's 1080 come out. PeakHud and Tests/ThreadTests.cpp paint them.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace PeakCore
{
/** A soft line of light that is added to what is behind it. Colours are what the screen shows, 0 to 1 and over. */
struct LightStrip
{
	float X0, Y0, X1, Y1, Wide;
	std::array<float, 3> From, To;
};

/** Where the title stands. The bake draws it this many times as wide as it is high. */
struct ThreadTitle
{
	static constexpr double Shape = 4.906;
	double Middle = 0.0, Top = 0.0, High = 0.0;
};

class ThreadArt
{
public:
	/** Words stand here, so the threads behind them are quieter. Around the middle of the picture. */
	struct Calm
	{
		double Top = 0.0, Bottom = 0.0, Half = 0.0;
		double HeadBottom = 0.0, HeadHalf = 0.0; // the title over them is wider
	};

	bool Read(const uint8_t* bytes, size_t size)
	{
		const auto number = [&](size_t at) { return static_cast<size_t>(bytes[at] | bytes[at + 1] << 8); };
		if (!bytes || size < 14 || bytes[0] != 'T' || bytes[1] != 'H' || bytes[2] != 'R' || bytes[3] != 'D')
		{
			return false;
		}
		const size_t pictures = number(4), threads = number(6), rows = number(8), strands = number(10), letters = number(12);
		if (pictures != Pairs.size() * 2 || threads < 8 || rows < 8 || strands < 8 || letters < 8 || size != 14 + pictures * threads * rows * 4 + strands * letters)
		{
			return false;
		}
		Threads = threads;
		Rows = rows;
		Strands = strands;
		LetterRows = letters;
		Points.resize(pictures * threads * rows);
		for (size_t n = 0; n < Points.size(); ++n)
		{
			const uint8_t* at = bytes + 14 + n * 4;
			Points[n] = {static_cast<float>(static_cast<int16_t>(number(14 + n * 4))) / 32767.0f, at[3] ? 0.0f : 1.0f, static_cast<float>(at[2]) / 255.0f * 1.6f};
		}
		Letters.assign(bytes + size - strands * letters, bytes + size);
		Dice.resize(threads);
		uint32_t seed = 9;
		const auto dice = [&seed] { seed = seed * 1664525u + 1013904223u; return static_cast<float>(seed >> 8) / 16777216.0f; };
		for (auto& one : Dice)
		{
			one = {dice(), dice()};
		}
		return true;
	}

	bool Ready() const { return !Points.empty(); }
	size_t ThreadCount() const { return Threads; }
	size_t StrandCount() const { return Strands; }

	// ---------------------------------------------------------------- the course of it

	/** Lean is how far the player leans, -1 to 1: it looks round the picture, as leaning looks round a corner. */
	void Step(double seconds, double lean)
	{
		const double dt = std::clamp(seconds, 0.0, 0.1);
		Clock += dt;
		Leaning += (std::clamp(lean, -1.0, 1.0) - Leaning) * std::min(1.0, dt * 6.0);
		Plucked *= std::exp(-dt * 2.6);
		Gathered = std::clamp(Gathered + (Leaving ? dt / 1.6 : -dt / 1.6), 0.0, 1.0);
		if (Clock < Opening)
		{
			return;
		}
		For += dt;
		if (For > Lasts)
		{
			Before = Now;
			Now = (Now + 1) % static_cast<int>(Pairs.size());
			For = 0.0;
		}
	}

	/** A finger through the threads at this height: the choice in the menu moved. */
	void Pluck(double y, double strength)
	{
		PluckAt = (y - 540.0) / HalfHigh;
		Plucked = std::min(1.0, Plucked + strength);
	}

	/** The run is about to start: everything goes back into one thread. */
	void Leave(bool leaving) { Leaving = leaving; }
	int Showing() const { return Now; }

	/** For a word that is chosen: the colour of the picture behind it, light enough to read. */
	std::array<double, 3> Accent() const
	{
		const double share = Smooth(0.0, 1.0, Formed()), side = Smooth(0.2, 0.8, Side());
		std::array<double, 3> out{};
		for (size_t c = 0; c < 3; ++c)
		{
			const auto of = [&](int pair) { const Pair& p = PairOf(pair); return p.Front[1][c] + (p.Side[1][c] - p.Front[1][c]) * side; };
			out[c] = 0.45 + 0.55 * std::min(1.0, of(Before) + (of(Now) - of(Before)) * share);
		}
		return out;
	}

	// ---------------------------------------------------------------- the strips

	/** The threads from one number to another, so that several cores can share the work. */
	void Weave(size_t first, size_t last, double width, const Calm& calm, std::vector<LightStrip>& out) const
	{
		if (!Ready())
		{
			return;
		}
		const float t = static_cast<float>(Clock), formed = static_cast<float>(Formed()), turn = static_cast<float>(Turn());
		const float sine = std::sin(turn), cosine = std::cos(turn);
		const float front = static_cast<float>(1.0 - Smooth(0.2, 0.8, Side()));
		const float gathered = static_cast<float>(Smooth(0.0, 1.0, Gathered)), plucked = static_cast<float>(Plucked);
		const float middle = static_cast<float>(width * 0.5), across = static_cast<float>(std::min(width * 0.5, 960.0) * 0.97);
		const float awake = static_cast<float>(Smooth(0.0, 2.5, Clock));
		const Pair &was = PairOf(Before), &is = PairOf(Now);
		struct Spot { float X, Y, Light; std::array<float, 3> Ink; };
		for (size_t s = first; s < std::min(last, Threads); ++s)
		{
			const float a = Dice[s][0], b = Dice[s][1];
			const size_t other = s * 367 % Threads; // who it is in the picture from the side
			Spot before{};
			bool joined = false;
			int run = 9; // rows the last strip covers already
			for (size_t m = 0; m < Rows; ++m)
			{
				const float down = static_cast<float>(m) / static_cast<float>(Rows - 1), y = 1.0f - down * 2.0f;
				float d = std::clamp(formed * 1.6f - a * 0.45f - 0.075f * (1.0f - y), 0.0f, 1.0f);
				d = d * d * (3.0f - 2.0f * d);
				const Point fromFront = At(Before, 0, s, m), fromSide = At(Before, 1, other, m), toFront = At(Now, 0, s, m), toSide = At(Now, 1, other, m);
				const float knot = Sin(3.14159f * d), pull = std::max(knot * 0.93f, gathered);
				float x = (fromFront.X * was.FrontWide + (toFront.X * is.FrontWide - fromFront.X * was.FrontWide) * d) * (1.0f - pull);
				float z = (fromSide.X * was.SideWide + (toSide.X * is.SideWide - fromSide.X * was.SideWide) * d) * (1.0f - pull);
				if (pull > 0.001f)
				{
					const float round = y * 5.0f + t * 1.3f + a * 6.28f, thick = pull * (0.008f + 0.02f * b);
					x += thick * Sin(round);
					z += thick * Sin(round + 1.5708f);
				}
				x += 0.006f * Sin(t * 0.7f + y * 2.4f + a * 3.0f) + 0.003f * Sin(t * 1.7f + y * 9.0f + b * 6.0f);
				z += 0.006f * Sin(t * 0.63f + y * 2.2f + b * 3.0f + 1.5708f);
				if (plucked > 0.004f)
				{
					const float off = y + static_cast<float>(PluckAt);
					x += plucked * 0.035f * std::exp(-off * off * 14.0f) * Sin(t * 34.0f + a * 2.5f - std::fabs(off) * 14.0f);
				}
				const Point shownFront{0.0f, d < 0.5f ? fromFront.Joined : toFront.Joined, Between(fromFront.Light * was.FrontLight, toFront.Light * is.FrontLight, d)};
				const Point shownSide{0.0f, d < 0.5f ? fromSide.Joined : toSide.Joined, Between(fromSide.Light * was.SideLight, toSide.Light * is.SideLight, d)};
				float light = shownSide.Light + (shownFront.Light - shownSide.Light) * front;
				light = std::max(light * (1.0f - pull * 0.6f), pull * 0.05f);
				const float depth = std::clamp((z * cosine - x * sine) * 0.5f + 0.5f, 0.0f, 1.0f);
				float gleam = std::max(0.0f, Sin(y * 2.2f + a * 6.28f - t * (0.5f + b * 0.5f)));
				gleam *= gleam; gleam *= gleam; gleam *= gleam; gleam *= gleam * gleam; // to the 24th
				light *= (0.75f + 0.5f * depth) * (1.0f + 1.6f * gleam) * awake;
				Spot spot;
				spot.X = middle + (x * cosine + z * sine) * across;
				spot.Y = static_cast<float>(540.0 - y * HalfHigh);
				spot.Light = light * Between(Quieter(spot.X - middle, spot.Y, calm), 1.0f, pull * 0.6f); // the single thread may cross the words
				if (spot.Light > 0.004f)
				{
					const float mixA = std::clamp(a * 0.7f + 0.3f * y + 0.15f, 0.0f, 1.0f), mixB = std::clamp(b * 0.7f + 0.3f * y + 0.15f, 0.0f, 1.0f);
					for (size_t c = 0; c < 3; ++c)
					{
						const auto of = [&](const Pair& p)
						{
							const float ahead = Between(p.Front[0][c], p.Front[1][c], mixA), aside = Between(p.Side[0][c], p.Side[1][c], mixB);
							return aside + (ahead - aside) * front;
						};
						const float old = of(was);
						spot.Ink[c] = (old + (of(is) - old) * d) * spot.Light * Gain;
					}
				}
				else
				{
					spot.Ink = {0.0f, 0.0f, 0.0f};
				}
				if (m > 0 && (joined || pull > 0.5f) && spot.Light + before.Light > 0.02f)
				{
					if (run < 5 && Straight(out.back(), spot.X, spot.Y, spot.Ink))
					{
						out.back().X1 = spot.X;
						out.back().Y1 = spot.Y;
						out.back().To = spot.Ink;
						++run;
					}
					else
					{
						out.push_back({before.X, before.Y, spot.X, spot.Y, 2.6f, before.Ink, spot.Ink});
						run = 1;
					}
				}
				else
				{
					run = 9; // the next one starts afresh
				}
				before = spot;
				joined = (front > 0.5f ? shownFront.Joined : shownSide.Joined) > 0.5f;
			}
		}
	}

	/** The title: the same threads come down from the top, straight, and burn where they run through a letter. */
	void Write(const ThreadTitle& title, double shown, std::vector<LightStrip>& out) const
	{
		if (!Ready() || shown <= 0.0)
		{
			return;
		}
		const double wide = title.High * ThreadTitle::Shape, pitch = wide / static_cast<double>(Strands), left = title.Middle - wide * 0.5;
		const float row = static_cast<float>(title.High / static_cast<double>(LetterRows)), top = static_cast<float>(title.Top);
		const float t = static_cast<float>(Clock), leaving = static_cast<float>(1.0 - Smooth(0.35, 1.0, Gathered));
		for (size_t s = 0; s < Strands; ++s)
		{
			const float a = Dice[s % Threads][0], b = Dice[s % Threads][1];
			// They are lit one after the other, in no order.
			const float lit = static_cast<float>(Smooth(0.0, 0.45, shown - static_cast<double>(b) * 0.55)) * leaving;
			if (lit <= 0.0f)
			{
				continue;
			}
			const float x = static_cast<float>(left + (static_cast<double>(s) + 0.5) * pitch);
			const auto ink = [&](float y, float strength)
			{
				const float glow = strength * lit * (0.9f + 0.1f * Sin(t * (0.6f + a) + b * 6.28f + y * 0.012f));
				return std::array<float, 3>{glow * 0.985f, glow * 0.99f, glow};
			};
			const uint8_t* letter = &Letters[s * LetterRows];
			bool any = false;
			for (size_t r = 0; r < LetterRows; ++r)
			{
				any |= letter[r] > 127;
			}
			for (size_t r = 0; r < LetterRows;)
			{
				if (letter[r] < 24)
				{
					++r;
					continue;
				}
				size_t end = r;
				while (end < LetterRows && letter[end] >= 24)
				{
					++end;
				}
				// The ends of a run are only partly covered, so they are that much shorter.
				const float y0 = top + row * (static_cast<float>(r) + 1.0f - static_cast<float>(letter[r]) / 255.0f), y1 = top + row * (static_cast<float>(end) - 1.0f + static_cast<float>(letter[end - 1]) / 255.0f);
				if (y1 > y0)
				{
					out.push_back({x, y0, x, y1, static_cast<float>(pitch) * 1.55f, ink(y0, 1.0f), ink(y1, 0.9f)});
				}
				r = end;
			}
			if (any && a > 0.45f)
			{
				const float below = top + static_cast<float>(title.High), fall = 30.0f + 130.0f * b * b, rise = top * (0.35f + 0.65f * b);
				out.push_back({x, top - rise, x, top, 2.0f, {0.0f, 0.0f, 0.0f}, ink(top, 0.17f)});
				out.push_back({x, below, x, below + fall, 2.0f, ink(below, 0.15f), {0.0f, 0.0f, 0.0f}});
			}
		}
	}

private:
	struct Point { float X, Joined, Light; };
	using Colour = std::array<float, 3>;
	/** Front and side of a picture: two colours each, how much of the screen's width it takes, how bright it is. */
	struct Pair { std::array<Colour, 2> Front, Side; float FrontWide, SideWide, FrontLight, SideLight; };

	static constexpr double HalfHigh = 525.0; // pixels of 1080
	static constexpr double Opening = 2.2;    // seconds of one single thread
	static constexpr double Forms = 5.0, Turns = 11.0, Turned = 16.5, Lasts = 22.0;
	static constexpr float Gain = 0.6f;

	static constexpr Colour Of(double r, double g, double b) { return {static_cast<float>(r), static_cast<float>(g), static_cast<float>(b)}; }
	static inline const std::array<Pair, 4> Pairs = {{
		{{{Of(1.0, 0.86, 0.70), Of(1.0, 0.47, 0.22)}}, {{Of(0.08, 0.31, 0.87), Of(0.42, 0.86, 1.0)}}, 0.93f, 0.62f, 1.0f, 1.5f}, // a bird, a whale
		{{{Of(1.0, 0.60, 0.08), Of(1.0, 0.91, 0.53)}}, {{Of(1.0, 0.33, 0.11), Of(0.42, 0.59, 1.0)}}, 0.95f, 0.95f, 1.0f, 1.9f},  // wheat, a city
		{{{Of(0.62, 0.52, 1.0), Of(1.0, 0.93, 0.83)}}, {{Of(0.03, 0.53, 0.61), Of(0.78, 1.0, 0.95)}}, 0.95f, 0.90f, 1.0f, 1.3f}, // a mountain, a wave
		{{{Of(0.42, 0.75, 0.21), Of(0.87, 0.68, 0.27)}}, {{Of(0.12, 0.40, 1.0), Of(0.33, 0.91, 1.0)}}, 0.78f, 0.66f, 1.1f, 1.3f}, // a tree, a river
	}};
	static inline const Pair Single = {{{Of(1.0, 0.83, 0.58), Of(1.0, 0.74, 0.40)}}, {{Of(1.0, 0.83, 0.58), Of(1.0, 0.74, 0.40)}}, 1.0f, 1.0f, 1.0f, 1.0f};

	static const Pair& PairOf(int pair) { return pair < 0 ? Single : Pairs[static_cast<size_t>(pair)]; }
	static float Between(float a, float b, float share) { return a + (b - a) * share; }
	static double Smooth(double from, double to, double at)
	{
		const double share = std::clamp((at - from) / (to - from), 0.0, 1.0);
		return share * share * (3.0 - 2.0 * share);
	}
	/** Whether a strip may simply go on to this point: nobody sees a bend of half a pixel, and every strip costs. */
	static bool Straight(const LightStrip& strip, float x, float y, const Colour& ink)
	{
		const float share = (strip.Y1 - strip.Y0) / (y - strip.Y0);
		if (std::fabs(strip.X0 + (x - strip.X0) * share - strip.X1) > 0.6f)
		{
			return false;
		}
		float off = 0.0f;
		for (size_t c = 0; c < 3; ++c)
		{
			off = std::max(off, std::fabs(Between(strip.From[c], ink[c], share) - strip.To[c]) - 0.12f * strip.To[c]);
		}
		return off < 0.02f;
	}
	/** Quick and good to a thousandth: this runs a million times a second. */
	static float Sin(float angle)
	{
		float turns = angle * 0.15915494f;
		turns -= std::floor(turns + 0.5f);
		const float rough = turns * (8.0f - 16.0f * std::fabs(turns));
		return rough * (0.775f + 0.225f * std::fabs(rough));
	}
	static float Quieter(float x, float y, const Calm& calm)
	{
		if (calm.Half <= 0.0)
		{
			return 1.0f;
		}
		const float soft = 130.0f, head = static_cast<float>(Smooth(calm.HeadBottom + 90.0, calm.HeadBottom, y));
		const float half = static_cast<float>(calm.Half + std::max(calm.HeadHalf - calm.Half, 0.0) * head), top = static_cast<float>(calm.Top), bottom = static_cast<float>(calm.Bottom);
		const float aside = std::max(std::fabs(x) - half, 0.0f) / 170.0f, off = std::max(std::max(top - y, y - bottom), 0.0f) / soft;
		const float away = std::min(1.0f, aside * aside + off * off);
		return 0.16f + 0.84f * away * away * (3.0f - 2.0f * away);
	}

	/** Before the first picture there is only the thread in the middle. */
	Point At(int pair, size_t side, size_t thread, size_t row) const
	{
		return pair < 0 ? Point{0.0f, 1.0f, 0.03f} : Points[((static_cast<size_t>(pair) * 2 + side) * Threads + thread) * Rows + row];
	}

	double Formed() const { return std::min(1.0, For / Forms); }
	/** It keeps turning the same way: the next front comes where the last side was. */
	double Turn() const
	{
		return 1.5707963 * (Smooth(Turns, Turned, For) - (Before >= 0 ? 1.0 - Smooth(0.0, Forms, For) : 0.0)) + Leaning * 1.1 + 0.05 * std::sin(Clock * 0.4);
	}
	/** 0 from the front, 1 from the side. */
	double Side() const { return std::fabs(std::sin(Turn())); }

	std::vector<Point> Points;
	std::vector<uint8_t> Letters;
	std::vector<std::array<float, 2>> Dice;
	size_t Threads = 0, Rows = 0, Strands = 0, LetterRows = 0;
	double Clock = 0.0, For = 0.0, Leaning = 0.0, Plucked = 0.0, PluckAt = 0.0, Gathered = 0.0;
	int Before = -1, Now = 0;
	bool Leaving = false;
};
}
