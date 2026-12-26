// The lights of the start screen: the file is whole, every figure is there, words stay readable in front of it.
//   peak_light_tests --film <seconds> <from second> <frames a second> <height>   writes raw rgb24 pictures to the standard output
#include "Check.h"
#include "LightArt.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>

using namespace PeakCore;

namespace
{
std::vector<uint8_t> File()
{
	std::ifstream file(PEAK_LIGHTS, std::ios::binary);
	return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

const LightArt::Calm Words{190.0, 880.0, 270.0, 390.0, 480.0};
const LightTitle Title{960.0, 196.0, 190.0};

std::vector<LightDot> Picture(const LightArt& art, double width = 1920.0)
{
	std::vector<LightDot> dots;
	art.Shine(0, art.DotCount(), width, Words, dots);
	return dots;
}

void Wait(LightArt& art, double seconds, double lean = 0.0)
{
	for (double left = seconds; left > 1e-9; left -= 1.0 / 30.0)
	{
		art.Step(std::min(left, 1.0 / 30.0), lean);
	}
}

/** Light in a part of the picture. */
double Light(const std::vector<LightDot>& dots, double x0, double y0, double x1, double y1)
{
	double sum = 0.0;
	for (const LightDot& d : dots)
	{
		if (d.X >= x0 && d.X < x1 && d.Y >= y0 && d.Y < y1)
		{
			sum += d.Wide * d.Wide * (d.Ink[0] + d.Ink[1] + d.Ink[2]);
		}
	}
	return sum;
}

double Middle(const std::vector<LightDot>& dots, double from, double to)
{
	double sum = 0.0, all = 0.0;
	for (const LightDot& d : dots)
	{
		if (d.X >= from && d.X < to)
		{
			sum += d.X;
			all += 1.0;
		}
	}
	return sum / std::max(all, 1.0);
}

// ---------------------------------------------------------------- what the canvas does, near enough to judge the picture by

void Paint(const LightDot& dot, std::vector<float>& to, int wide, int high, float unit)
{
	const float half = std::max(dot.Wide * unit * 0.5f, 1.0f), cx = dot.X * unit, cy = dot.Y * unit;
	for (int y = std::max(0, static_cast<int>(cy - half)); y <= std::min(high - 1, static_cast<int>(cy + half)); ++y)
	{
		for (int x = std::max(0, static_cast<int>(cx - half)); x <= std::min(wide - 1, static_cast<int>(cx + half)); ++x)
		{
			const float dx = (static_cast<float>(x) + 0.5f - cx) / half, dy = (static_cast<float>(y) + 0.5f - cy) / half, off = dx * dx + dy * dy;
			for (size_t c = 0; off < 1.0f && c < 3; ++c)
			{
				to[static_cast<size_t>(y * wide + x) * 3 + c] += std::min(1.0f, dot.Ink[c]) * (1.0f - off) * (1.0f - off);
			}
		}
	}
}

void Paint(const LightStrip& s, std::vector<float>& to, int wide, int high, float unit)
{
	const float half = std::max(s.Wide * unit * 0.5f, 1.0f), cx = s.X0 * unit; // they all stand upright
	for (int y = std::max(0, static_cast<int>(s.Y0 * unit)); y <= std::min(high - 1, static_cast<int>(s.Y1 * unit) - 1); ++y)
	{
		const float share = std::clamp((static_cast<float>(y) - s.Y0 * unit) / std::max((s.Y1 - s.Y0) * unit, 1.0f), 0.0f, 1.0f);
		for (int x = std::max(0, static_cast<int>(cx - half)); x <= std::min(wide - 1, static_cast<int>(cx + half)); ++x)
		{
			const float dx = (static_cast<float>(x) + 0.5f - cx) / half, off = dx * dx;
			for (size_t c = 0; off < 1.0f && c < 3; ++c)
			{
				to[static_cast<size_t>(y * wide + x) * 3 + c] += std::min(1.0f, s.From[c] + (s.To[c] - s.From[c]) * share) * (1.0f - off) * (1.0f - off);
			}
		}
	}
}

void Film(LightArt& art, double seconds, double from, double rate, int high)
{
	const int wide = high * 16 / 9;
	const float unit = static_cast<float>(high) / 1080.0f;
	std::vector<uint8_t> out(static_cast<size_t>(wide * high) * 3);
	Wait(art, from);
	for (int n = 0; n < static_cast<int>(seconds * rate); ++n)
	{
		std::vector<float> light(out.size());
		for (size_t i = 0; i < light.size(); i += 3)
		{
			light[i] = 0.012f;
			light[i + 1] = 0.016f;
			light[i + 2] = 0.035f;
		}
		for (const LightDot& dot : Picture(art))
		{
			Paint(dot, light, wide, high, unit);
		}
		std::vector<LightStrip> strips;
		art.Write(Title, (from + n / rate - 0.6) / 2.8, strips);
		for (const LightStrip& strip : strips)
		{
			Paint(strip, light, wide, high, unit);
		}
		for (size_t i = 0; i < light.size(); ++i)
		{
			out[i] = static_cast<uint8_t>(std::min(1.0f, light[i]) * 255.0f + 0.5f);
		}
		std::fwrite(out.data(), 1, out.size(), stdout);
		Wait(art, 1.0 / rate);
	}
}
}

int main(int argc, char** argv)
{
	const std::vector<uint8_t> bytes = File();
	LightArt art;
	EXPECT(!art.Read(nullptr, 0) && !art.Read(bytes.data(), bytes.size() - 1) && !art.Ready());
	EXPECT(art.Read(bytes.data(), bytes.size()) && art.Ready());
	if (argc > 5 && std::strcmp(argv[1], "--film") == 0)
	{
		Film(art, std::atof(argv[2]), std::atof(argv[3]), std::atof(argv[4]), std::atoi(argv[5]));
		return 0;
	}

	// It begins as one light in the middle.
	Wait(art, 1.5);
	const std::vector<LightDot> spark = Picture(art);
	EXPECT(spark.size() > 100);
	for (const LightDot& d : spark)
	{
		EXPECT(std::fabs(d.X - 960.0f) < 20.0f && std::fabs(d.Y - 540.0f) < 20.0f);
	}

	// Then the eagle, on both sides of the title. Behind the words it is quieter.
	Wait(art, 9.0);
	EXPECT(art.Showing() == 0);
	const std::vector<LightDot> eagle = Picture(art);
	std::vector<LightDot> loud;
	art.Shine(0, art.DotCount(), 1920.0, {}, loud);
	const double all = Light(loud, 0.0, 0.0, 1920.0, 1080.0);
	EXPECT(Light(eagle, 100.0, 0.0, 700.0, 1080.0) > 0.1 * all && Light(eagle, 1220.0, 0.0, 1720.0, 1080.0) > 0.1 * all);
	EXPECT(Light(eagle, 700.0, 450.0, 1220.0, 850.0) < 0.6 * Light(loud, 700.0, 450.0, 1220.0, 850.0));

	// Every pair after it leaves the words alone and is on the screen as a whole.
	size_t most = eagle.size();
	for (int scene = 1; scene < LightArt::Scenes; ++scene)
	{
		Wait(art, 14.05);
		EXPECT(art.Showing() == scene);
		std::vector<LightDot> pair;
		art.Shine(0, art.DotCount(), 1920.0, {}, pair);
		const double sum = Light(pair, -50.0, -50.0, 2000.0, 1200.0);
		EXPECT(Light(pair, 0.0, 150.0, 660.0, 1060.0) + Light(pair, 1260.0, 150.0, 1920.0, 1060.0) > 0.95 * sum);
		EXPECT(Light(pair, 0.0, 0.0, 960.0, 1080.0) > 0.2 * sum && Light(pair, 960.0, 0.0, 1920.0, 1080.0) > 0.2 * sum);
		EXPECT(std::fabs(Middle(pair, 0.0, 960.0) - 315.0) < 140.0 && std::fabs(Middle(pair, 960.0, 1920.0) - 1605.0) < 140.0);
		most = std::max(most, pair.size());
		for (const LightDot& d : pair)
		{
			EXPECT(std::isfinite(d.X) && std::isfinite(d.Y) && std::isfinite(d.Ink[0]) && d.Wide > 1.0f && d.Wide < 12.0f);
		}
		for (const double part : art.Accent())
		{
			EXPECT(part >= 0.42 && part <= 1.0);
		}
	}
	EXPECT(most > 12000 && most <= art.DotCount());

	// Shared out over cores it is the same picture, and a narrow window holds it too.
	std::vector<LightDot> parts;
	art.Shine(0, 7777, 1920.0, Words, parts);
	art.Shine(7777, art.DotCount(), 1920.0, Words, parts);
	EXPECT(parts.size() == Picture(art).size());
	EXPECT(Picture(art, 1440.0).size() > 5000);

	// Leaning looks round it, and lets go again.
	const std::vector<LightDot> still = Picture(art);
	LightArt lean = art;
	Wait(art, 1.0);
	Wait(lean, 1.0, 1.0);
	const std::vector<LightDot> level = Picture(art), leant = Picture(lean);
	double moved = 0.0;
	for (size_t n = 0; n < std::min(level.size(), leant.size()); ++n)
	{
		moved += std::fabs(level[n].X - leant[n].X);
	}
	EXPECT(moved / static_cast<double>(std::min(level.size(), leant.size())) > 15.0);

	// The title stands where it should, straight, and before the run starts everything is one light again.
	std::vector<LightStrip> title;
	art.Write(Title, 1.0, title);
	double left = 1e9, right = 0.0;
	for (const LightStrip& s : title)
	{
		EXPECT(s.X0 == s.X1);
		if (s.From[0] > 0.4f)
		{
			left = std::min<double>(left, s.X0);
			right = std::max<double>(right, s.X0);
			EXPECT(s.Y0 >= 195.0f && s.Y1 <= 387.0f);
		}
	}
	EXPECT(std::fabs(left + right - 1920.0) < 8.0 && std::fabs(right - left - 190.0 * LightTitle::Shape) < 10.0);
	art.Leave(true);
	Wait(art, 1.7);
	for (const LightDot& d : Picture(art))
	{
		EXPECT(std::fabs(d.X - 960.0f) < 20.0f && std::fabs(d.Y - 540.0f) < 20.0f);
	}
	return Report();
}
