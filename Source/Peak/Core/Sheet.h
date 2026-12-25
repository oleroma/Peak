// A sheet to draw a screen on, without the engine: boxes and words in the order they are painted. PeakHud puts it on the
// canvas, and Tests/ScreenTests.cpp --draw writes it out for a picture. Every sheet is 1080 high, whatever the window is.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace PeakCore
{
/** Linear light, as the canvas wants it. */
struct Tint
{
	double R = 1.0, G = 1.0, B = 1.0, A = 1.0;

	Tint Faded(double share) const { return {R, G, B, A * share}; }
	/** From the values an image editor shows, 0 to 255. */
	static Tint Of(double r, double g, double b, double a = 1.0)
	{
		const auto linear = [](double v) { return v <= 10.31475 ? v / 3294.6 : std::pow((v / 255.0 + 0.055) / 1.055, 2.4); };
		return {linear(r), linear(g), linear(b), a};
	}
};

enum class Face : uint8_t { Regular, Light, Bold };

/** One thing on the sheet. Without words it is a filled box. */
struct Mark
{
	double X = 0.0, Y = 0.0, W = 0.0, H = 0.0;
	Tint Ink;
	std::string Words;
	double Size = 0.0; // of the words, the height of a line
	Face Weight = Face::Regular;
	double Turn = 0.0; // of the words round their middle, in degrees, clockwise
};

/** Where a mouse can press, and what that means to whoever drew it. */
struct Spot
{
	double X = 0.0, Y = 0.0, W = 0.0, H = 0.0;
	int Row = 0;
	/** The part of it that slides, from SlideX on, SlideW wide. Zero where nothing does. */
	double SlideX = 0.0, SlideW = 0.0;

	bool Has(double x, double y) const { return x >= X && x < X + W && y >= Y && y < Y + H; }
	double Along(double x) const { return SlideW > 0.0 ? std::clamp((x - SlideX) / SlideW, 0.0, 1.0) : 0.0; }
};

class Sheet
{
public:
	static constexpr double Height = 1080.0;
	using Ruler = std::function<double(const std::string& words, double size, Face weight)>;

	Sheet(double width, Ruler ruler) : Width(width), Measure(std::move(ruler)) {}

	const double Width;
	std::vector<Mark> Marks;
	std::vector<Spot> Spots;

	void Box(double x, double y, double w, double h, const Tint& ink)
	{
		if (ink.A > 0.002 && w > 0.0 && h > 0.0)
		{
			Marks.push_back({x, y, w, h, ink, {}, 0.0, Face::Regular, 0.0});
		}
	}

	/** Four thin boxes. */
	void Outline(double x, double y, double w, double h, double thick, const Tint& ink)
	{
		Box(x, y, w, thick, ink);
		Box(x, y + h - thick, w, thick, ink);
		Box(x, y + thick, thick, h - 2.0 * thick, ink);
		Box(x + w - thick, y + thick, thick, h - 2.0 * thick, ink);
	}

	/** Align is the share of the words that lies left of x. Returns how wide they are. */
	double Write(const std::string& words, double x, double y, double size, const Tint& ink, double align = 0.0, Face weight = Face::Regular, double turn = 0.0)
	{
		if (words.empty())
		{
			return 0.0;
		}
		const double wide = Measure(words, size, weight);
		if (ink.A > 0.002)
		{
			Marks.push_back({x - wide * align, y, wide, size, ink, words, size, weight, turn});
		}
		return wide;
	}

	double WidthOf(const std::string& words, double size, Face weight = Face::Regular) const { return Measure(words, size, weight); }

	/** Darkness that comes from one side of the box and fades towards the other. */
	void Shade(double x, double y, double w, double h, const Tint& ink, int towardsX, int towardsY)
	{
		constexpr int strips = 36;
		for (int n = 0; n < strips; ++n)
		{
			const double left = 1.0 - (n + 0.5) / strips;
			const Tint part = ink.Faded(left * left * (3.0 - 2.0 * left));
			if (towardsX != 0)
			{
				const double step = w / strips;
				Box(towardsX > 0 ? x + step * n : x + w - step * (n + 1), y, step, h, part);
			}
			else
			{
				const double step = h / strips;
				Box(x, towardsY > 0 ? y + step * n : y + h - step * (n + 1), w, step, part);
			}
		}
	}

	/** Breaks a line between words so that no part gets wider than this. */
	std::vector<std::string> Wrap(const std::string& line, double size, double widest, Face weight = Face::Regular) const
	{
		std::vector<std::string> lines;
		for (size_t at = 0; at < line.size();)
		{
			const size_t end = std::min(line.find(' ', at), line.size());
			const std::string word = line.substr(at, end - at);
			at = end + 1;
			if (word.empty())
			{
				continue;
			}
			const std::string longer = lines.empty() ? word : lines.back() + " " + word;
			if (!lines.empty() && Measure(longer, size, weight) <= widest)
			{
				lines.back() = longer;
			}
			else
			{
				lines.push_back(word);
			}
		}
		return lines;
	}

private:
	Ruler Measure;
};
}
