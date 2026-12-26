// The start screen's picture: thirty thousand points of light that flow from one figure into the next. The eagle fills the
// screen, the others come in pairs on both sides of the words: animals, signs, and works from Egypt to Rapa Nui. No engine here: Content/Menu/Lights.bin
// (made by Tools/menu/bake.py) goes in, dots and strips of light on a Sheet's 1080 come out. PeakHud and Tests/LightTests.cpp
// paint them.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace PeakCore
{
using LightColour = std::array<float, 3>; // what the screen shows, 0 to 1 and over

/** A soft line of light that is added to what is behind it. */
struct LightStrip
{
	float X0, Y0, X1, Y1, Wide;
	LightColour From, To;
};

/** A soft round point of light, as wide as this. */
struct LightDot
{
	float X, Y, Wide;
	LightColour Ink;
};

/** Where the title stands. The bake draws it this many times as wide as it is high. */
struct LightTitle
{
	static constexpr double Shape = 4.969;
	double Middle = 0.0, Top = 0.0, High = 0.0;
};

class LightArt
{
public:
	/** Words stand here, so the lights behind them are quieter. Around the middle of the picture. */
	struct Calm
	{
		double Top = 0.0, Bottom = 0.0, Half = 0.0;
		double HeadBottom = 0.0, HeadHalf = 0.0; // the title over them is wider
	};

	static constexpr int Scenes = 14;

	bool Read(const uint8_t* bytes, size_t size)
	{
		const auto number = [&](size_t at) { return static_cast<size_t>(bytes[at] | bytes[at + 1] << 8); };
		if (!bytes || size < 12 || bytes[0] != 'L' || bytes[1] != 'I' || bytes[2] != 'T' || bytes[3] != 'E')
		{
			return false;
		}
		const size_t figures = number(4), points = number(6), strands = number(8), letters = number(10);
		if (figures != Scenes * 2 || points < 8 || strands < 8 || letters < 8 || size != 12 + figures * points * 10 + strands * letters)
		{
			return false;
		}
		Each = points;
		Strands = strands;
		LetterRows = letters;
		Points.resize(figures * points);
		for (size_t n = 0; n < Points.size(); ++n)
		{
			const size_t at = 12 + n * 10;
			const auto place = [&](size_t axis) { return static_cast<float>(static_cast<int16_t>(number(at + axis * 2))) / 32767.0f; };
			const auto way = [&](size_t axis) { return static_cast<float>(static_cast<int8_t>(bytes[at + 6 + axis])) / 127.0f; };
			Points[n] = {place(0), place(1), place(2), way(0), way(1), way(2), 0.62f + 0.38f * std::min(static_cast<float>(bytes[at + 9]) / 100.0f, 2.0f)};
		}
		Letters.assign(bytes + size - strands * letters, bytes + size);
		Dice.resize(points * 2);
		uint32_t seed = 9;
		const auto dice = [&seed] { seed = seed * 1664525u + 1013904223u; return static_cast<float>(seed >> 8) / 16777216.0f; };
		for (auto& one : Dice)
		{
			one = {dice(), dice(), dice(), dice()};
		}
		return true;
	}

	bool Ready() const { return !Points.empty(); }
	size_t DotCount() const { return Each * 2; }

	// ---------------------------------------------------------------- the course of it

	/** Lean is how far the player leans, -1 to 1: it looks round the figures, as leaning looks round a corner. */
	void Step(double seconds, double lean)
	{
		const double dt = std::clamp(seconds, 0.0, 0.1);
		Clock += dt;
		Leaning += (std::clamp(lean, -1.0, 1.0) - Leaning) * std::min(1.0, dt * 6.0);
		Plucked *= std::exp(-dt * 2.4);
		Gathered = std::clamp(Gathered + (Leaving ? dt / 1.6 : -dt / 1.6), 0.0, 1.0);
		if (Clock < Opening)
		{
			return;
		}
		For += dt;
		if (For > Lasts)
		{
			Before = Now;
			Now = (Now + 1) % Scenes;
			For = 0.0;
		}
	}

	/** A breath over the lights at this height: the choice in the menu moved. */
	void Pluck(double y, double strength)
	{
		PluckAt = y;
		Plucked = std::min(1.0, Plucked + strength);
	}

	/** The run is about to start: everything goes back into one light. */
	void Leave(bool leaving) { Leaving = leaving; }
	/** How far that is, 0 to 1. The words are gone before the last light is. */
	double Gone() const { return Smooth(0.0, 0.6, Gathered); }
	int Showing() const { return Now; }

	/** For a word that is chosen: the colour of the figures beside it, light enough to read. */
	std::array<double, 3> Accent() const
	{
		const double share = Smooth(0.2, 0.8, For / Forms);
		std::array<double, 3> out{};
		for (size_t c = 0; c < 3; ++c)
		{
			const double old = Before < 0 ? Spark[c] : Looks[static_cast<size_t>(Before)].Left[0][c], is = Looks[static_cast<size_t>(Now)].Left[0][c];
			out[c] = std::min(1.0, 0.42 + 0.58 * (old + (is - old) * share));
		}
		return out;
	}

	// ---------------------------------------------------------------- the lights

	/** The dots from one number to another, so that several cores can share the work. */
	void Shine(size_t first, size_t last, double width, const Calm& calm, std::vector<LightDot>& out) const
	{
		if (!Ready())
		{
			return;
		}
		const float t = static_cast<float>(Clock), formed = static_cast<float>(std::min(1.0, For / Forms)), middle = static_cast<float>(width * 0.5);
		const float gathered = static_cast<float>(Smooth(0.0, 1.0, Gathered)), plucked = static_cast<float>(Plucked), at = static_cast<float>(PluckAt);
		const float awake = static_cast<float>(Smooth(0.0, 1.5, Clock));
		// Two figures now and two before. Every one sways about its best side, and turns with the player's lean.
		std::array<Stage, 4> stages{};
		for (int side = 0; side < 2; ++side)
		{
			stages[static_cast<size_t>(side)] = StageOf(Before, side, width, Clock);
			stages[static_cast<size_t>(side) + 2] = StageOf(Now, side, width, Clock);
		}
		// The eagle is behind the words, so it comes closer to them and shows through the title. The others only pass.
		const float eagle = (Before == 0 ? 1.0f - formed : 0.0f) + (Now == 0 ? formed : 0.0f);
		for (size_t n = first; n < std::min(last, Each * 2); ++n)
		{
			const size_t side = n / Each, one = n % Each;
			const std::array<float, 4>& r = Dice[n];
			// They leave one after the other, from top to bottom, and arrive the same way.
			float d = std::clamp(formed * 1.75f - r[0] * 0.55f - r[1] * 0.2f, 0.0f, 1.0f);
			d = d * d * (3.0f - 2.0f * d);
			const Seen is = See(stages[side + 2], one, r, t), was = d < 1.0f ? See(stages[side], one, r, t) : is;
			const float loose = Sin(3.14159f * d);
			float x = was.X + (is.X - was.X) * d, y = was.Y + (is.Y - was.Y) * d;
			if (loose > 0.001f)
			{
				// On the way they are blown about like snow, each in its own eddy of the same wind.
				const float big = loose * (90.0f + 190.0f * r[2]), small = loose * 38.0f;
				x += big * Sin(y * 0.0042f + t * 0.55f + r[3] * 1.6f) + small * Sin(r[1] * 43.0f + t * (0.8f + r[2]));
				y += big * 0.75f * Sin(x * 0.0036f - t * 0.48f + r[3] * 1.9f) + small * Sin(r[0] * 51.0f + t * (0.7f + r[3]));
			}
			if (plucked > 0.004f)
			{
				const float off = (y - at) / 150.0f, near = plucked * std::exp(-off * off);
				x += (x > middle ? 1.0f : -1.0f) * near * (10.0f + 34.0f * r[2] * r[2]) + near * 5.0f * Sin(t * 9.0f + r[3] * 6.28f);
			}
			if (gathered > 0.0f)
			{
				const float pull = std::clamp(gathered * 1.5f - r[1] * 0.5f, 0.0f, 1.0f), angle = r[3] * 6.28f + t * 2.0f, away = 5.0f * r[2];
				x += (middle + away * Sin(angle) - x) * pull;
				y += (SparkY + away * Sin(angle + 1.5708f) - y) * pull;
			}
			const float light = (was.Light + (is.Light - was.Light) * d) * (1.0f - 0.35f * loose);
			// Now and then one of them glints.
			float glint = std::max(0.0f, Sin(t * (0.5f + r[2]) + r[3] * 6.28f));
			glint *= glint; glint *= glint; glint *= glint; glint *= glint;
			const bool large = r[1] > 0.94f;
			const float strength = light * (0.62f + 0.5f * r[2]) * (1.0f + 1.3f * glint) * awake * (large ? 1.25f : 1.0f) * (1.0f + (Quieter(std::fabs(x - middle) + 100.0f * r[3], y, calm, eagle) - 1.0f) * (1.0f - gathered));
			if (strength < 0.03f || x < -20.0f || x > middle * 2.0f + 20.0f || y < -20.0f || y > 1100.0f)
			{
				continue;
			}
			const float tone = std::clamp(is.Tone * 0.8f + r[3] * 0.25f, 0.0f, 1.0f);
			LightDot dot{x, y, (was.Wide + (is.Wide - was.Wide) * d) * (large ? 1.7f : 0.85f + 0.4f * r[2]), {}};
			for (size_t c = 0; c < 3; ++c)
			{
				const auto of = [&](const Stage& stage) { return stage.Ink[1][c] + (stage.Ink[0][c] - stage.Ink[1][c]) * tone; };
				const float old = of(stages[side]), ink = old + (of(stages[side + 2]) - old) * d;
				dot.Ink[c] = ink * strength;
			}
			out.push_back(dot);
		}
	}

	/** The title: threads come down from the top, straight, and burn where they run through a letter. */
	void Write(const LightTitle& title, double shown, std::vector<LightStrip>& out) const
	{
		if (!Ready() || shown <= 0.0)
		{
			return;
		}
		const double wide = title.High * LightTitle::Shape, pitch = wide / static_cast<double>(Strands), left = title.Middle - wide * 0.5;
		const float row = static_cast<float>(title.High / static_cast<double>(LetterRows)), top = static_cast<float>(title.Top);
		const float t = static_cast<float>(Clock), leaving = static_cast<float>(1.0 - Smooth(0.35, 1.0, Gathered));
		for (size_t s = 0; s < Strands; ++s)
		{
			const float a = Dice[s][0], b = Dice[s][1];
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
				return LightColour{glow * 0.985f, glow * 0.99f, glow};
			};
			const uint8_t* letter = &Letters[s * LetterRows];
			bool any = false;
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
					any = true;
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
	struct Point { float X, Y, Z, WayX, WayY, WayZ, Light; };
	/** A figure's place on the screen, how large it is, how far it sways, and its colours in the light and in the shade. */
	struct Stage
	{
		const Point* From = nullptr; // none: the single light before everything
		float X = 0.0f, Y = 0.0f, Half = 0.0f, Sine = 0.0f, Cosine = 1.0f, Gain = 1.0f;
		std::array<LightColour, 2> Ink{};
	};
	struct Seen { float X, Y, Light, Tone, Wide; };
	/** Colours of the left and the right figure, how large they are and how bright. */
	struct Look { std::array<LightColour, 2> Left, Right; float LeftHalf, RightHalf, LeftGain, RightGain; };

	static constexpr double Opening = 1.8; // seconds of one single light
	static constexpr double Forms = 5.5, Lasts = 14.0;
	static constexpr float SparkY = 540.0f;
	static constexpr LightColour Spark{1.0f, 0.86f, 0.66f};

	static inline const std::array<Look, Scenes> Looks = {{
		{{{{1.00f, 0.80f, 0.52f}, {0.86f, 0.30f, 0.12f}}}, {{{1.00f, 0.80f, 0.52f}, {0.86f, 0.30f, 0.12f}}}, 700.0f, 700.0f, 1.25f, 1.25f}, // a eagle
		{{{{1.00f, 0.95f, 0.84f}, {0.42f, 0.46f, 0.62f}}}, {{{0.66f, 0.80f, 1.00f}, {0.16f, 0.30f, 0.72f}}}, 235.0f, 310.0f, 0.80f, 1.10f}, // the moon, the Capitoline wolf
		{{{{1.00f, 0.93f, 0.80f}, {0.55f, 0.36f, 0.25f}}}, {{{1.00f, 0.93f, 0.86f}, {0.42f, 0.36f, 0.50f}}}, 330.0f, 350.0f, 1.35f, 1.00f}, // a Greek sphinx, the Winged Victory of Samothrace
		{{{{1.00f, 0.78f, 0.42f}, {0.62f, 0.27f, 0.10f}}}, {{{0.66f, 0.95f, 0.50f}, {0.13f, 0.47f, 0.32f}}}, 330.0f, 320.0f, 0.95f, 0.85f}, // a stag, a tree
		{{{{0.50f, 1.00f, 0.70f}, {0.05f, 0.42f, 0.36f}}}, {{{1.00f, 0.72f, 0.52f}, {0.60f, 0.22f, 0.14f}}}, 300.0f, 275.0f, 1.00f, 1.00f}, // a Chinese dragon, the Aztec sun stone
		{{{{1.00f, 0.82f, 0.45f}, {0.67f, 0.35f, 0.10f}}}, {{{0.74f, 0.70f, 1.00f}, {0.30f, 0.17f, 0.62f}}}, 350.0f, 300.0f, 0.75f, 1.05f}, // a key, a raven
		{{{{1.00f, 0.90f, 0.56f}, {0.70f, 0.40f, 0.08f}}}, {{{0.55f, 0.78f, 1.00f}, {0.12f, 0.20f, 0.78f}}}, 295.0f, 290.0f, 0.95f, 1.10f}, // the Gayer-Anderson cat, the Udjat eye
		{{{{1.00f, 0.80f, 0.52f}, {0.72f, 0.30f, 0.12f}}}, {{{1.00f, 0.86f, 0.62f}, {0.20f, 0.34f, 0.60f}}}, 320.0f, 330.0f, 1.00f, 0.95f}, // the falcon of Horus, Nefertiti
		{{{{0.66f, 0.80f, 1.00f}, {0.16f, 0.30f, 0.72f}}}, {{{0.86f, 0.90f, 0.82f}, {0.34f, 0.40f, 0.36f}}}, 310.0f, 340.0f, 1.00f, 0.95f}, // a Viking ship, a moai
		{{{{0.50f, 1.00f, 0.70f}, {0.05f, 0.42f, 0.36f}}}, {{{0.60f, 0.94f, 1.00f}, {0.10f, 0.36f, 0.75f}}}, 350.0f, 285.0f, 0.90f, 0.90f}, // a snake, an eye
		{{{{1.00f, 0.93f, 0.80f}, {0.55f, 0.36f, 0.25f}}}, {{{1.00f, 0.52f, 0.40f}, {0.60f, 0.10f, 0.22f}}}, 350.0f, 285.0f, 0.90f, 0.90f}, // an owl, a labyrinth
		{{{{1.00f, 0.70f, 0.34f}, {0.65f, 0.17f, 0.06f}}}, {{{0.80f, 0.95f, 0.80f}, {0.16f, 0.42f, 0.42f}}}, 320.0f, 280.0f, 1.00f, 1.00f}, // a griffin, the ouroboros
		{{{{1.00f, 0.90f, 0.56f}, {0.70f, 0.40f, 0.08f}}}, {{{1.00f, 0.70f, 0.34f}, {0.65f, 0.17f, 0.06f}}}, 270.0f, 315.0f, 0.85f, 0.95f}, // a crown, a lion
		{{{{1.00f, 0.62f, 0.78f}, {0.52f, 0.14f, 0.52f}}}, {{{0.72f, 0.92f, 1.00f}, {0.22f, 0.36f, 0.62f}}}, 290.0f, 340.0f, 0.95f, 0.85f}, // a butterfly, an hourglass
	}};

	Stage StageOf(int scene, int side, double width, double clock) const
	{
		Stage stage;
		stage.Ink = {Spark, Spark};
		stage.X = static_cast<float>(width * 0.5);
		stage.Y = SparkY;
		if (scene < 0)
		{
			return stage;
		}
		const size_t which = static_cast<size_t>(scene);
		const Look& look = Looks[which];
		stage.From = &Points[(which * 2 + static_cast<size_t>(side)) * Each];
		stage.Ink = side ? look.Right : look.Left;
		stage.Gain = side ? look.RightGain : look.LeftGain;
		stage.Half = side ? look.RightHalf : look.LeftHalf;
		if (scene > 0)
		{
			// In the middle of what the words leave free, and no larger than that.
			const double free = std::max(width * 0.5 - 330.0, 60.0);
			stage.Half = std::min(stage.Half, static_cast<float>(free * 0.62));
			stage.X = static_cast<float>(side ? width - free * 0.5 : free * 0.5);
			stage.Y = 625.0f;
		}
		else
		{
			stage.Half = std::min(stage.Half, static_cast<float>(width * 0.46));
			stage.Y = 738.0f;
		}
		const double away = scene > 0 ? (side ? 1.0 : -1.0) : 0.0;
		const double angle = 0.24 * std::sin(clock * 0.42 + away * 0.5) + Leaning * 0.75;
		stage.Sine = static_cast<float>(std::sin(angle));
		stage.Cosine = static_cast<float>(std::cos(angle));
		return stage;
	}

	/** Where a point of a figure is on the screen, and how much light it gives there. */
	static Seen See(const Stage& stage, size_t one, const std::array<float, 4>& r, float t)
	{
		if (!stage.From)
		{
			const float angle = r[3] * 6.28f + t * 1.4f, away = 1.0f + 5.0f * r[2] * r[2];
			return {stage.X + away * Sin(angle), stage.Y + away * Sin(angle + 1.5708f), r[0] < 0.05f ? 0.7f : 0.0f, 1.0f, 3.2f};
		}
		const Point& p = stage.From[one];
		const float x = p.X * stage.Cosine + p.Z * stage.Sine, z = p.Z * stage.Cosine - p.X * stage.Sine;
		const float wayX = p.WayX * stage.Cosine + p.WayZ * stage.Sine, wayZ = p.WayZ * stage.Cosine - p.WayX * stage.Sine;
		const float near = 1.0f / (1.0f - z * 0.16f);
		const float lit = std::max(0.0f, wayX * -0.5f + p.WayY * 0.62f + wayZ * 0.6f), facing = std::clamp(wayZ * 4.0f + 0.9f, 0.0f, 1.0f);
		const float breath = 1.0f + 0.008f * Sin(t * 0.9f);
		Seen seen;
		seen.X = stage.X + x * near * stage.Half * breath + 1.6f * Sin(t * (0.6f + r[0]) + r[1] * 6.28f);
		seen.Y = stage.Y - p.Y * near * stage.Half * breath + 1.6f * Sin(t * (0.5f + r[2]) + r[3] * 6.28f);
		seen.Light = stage.Gain * p.Light * (0.12f + 0.88f * facing) * (0.42f + 0.75f * lit) * (0.8f + 0.35f * z);
		seen.Tone = lit;
		seen.Wide = (2.6f + 0.0022f * stage.Half) * near;
		// A few never settle and drift around the figure.
		if (r[0] > 0.965f)
		{
			seen.X += (40.0f + 90.0f * r[2]) * Sin(t * 0.23f + r[1] * 40.0f);
			seen.Y += (40.0f + 90.0f * r[3]) * Sin(t * 0.19f + r[2] * 40.0f);
			seen.Light *= 0.6f;
		}
		return seen;
	}

	static double Smooth(double from, double to, double at)
	{
		const double share = std::clamp((at - from) / (to - from), 0.0, 1.0);
		return share * share * (3.0 - 2.0 * share);
	}
	/** Quick and good to a thousandth: this runs a million times a second. */
	static float Sin(float angle)
	{
		float turns = angle * 0.15915494f;
		turns -= std::floor(turns + 0.5f);
		const float rough = turns * (8.0f - 16.0f * std::fabs(turns));
		return rough * (0.775f + 0.225f * std::fabs(rough));
	}
	/** Aside is how far from the middle. */
	static float Quieter(float aside, float y, const Calm& calm, float eagle)
	{
		if (calm.Half <= 0.0)
		{
			return 1.0f;
		}
		const float head = static_cast<float>(Smooth(calm.HeadBottom + 60.0, calm.HeadBottom, y));
		const float floor = 0.2f + eagle * (0.25f * head - 0.07f);
		const float half = static_cast<float>(calm.Half * (1.0 - 0.35 * static_cast<double>(eagle)) + std::max(calm.HeadHalf - calm.Half, 0.0) * head), top = static_cast<float>(calm.Top), bottom = static_cast<float>(calm.Bottom);
		const float beside = std::max(aside - half, 0.0f) / 110.0f, off = std::max(std::max(top - y, y - bottom), 0.0f) / 100.0f;
		const float away = std::min(1.0f, beside * beside + off * off);
		return floor + (1.0f - floor) * away * (2.0f - away);
	}

	std::vector<Point> Points;
	std::vector<uint8_t> Letters;
	std::vector<std::array<float, 4>> Dice;
	size_t Each = 0, Strands = 0, LetterRows = 0;
	double Clock = 0.0, For = 0.0, Leaning = 0.0, Plucked = 0.0, PluckAt = 0.0, Gathered = 0.0;
	int Before = -1, Now = 0;
	bool Leaving = false;
};
}
