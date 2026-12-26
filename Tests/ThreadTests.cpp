// The threads of light on the start screen: the file is whole, every picture is there, words stay readable in front of it.
//   peak_thread_tests --film <seconds> <from second> <frames a second> <height>   writes raw rgb24 pictures to the standard output
#include "Check.h"
#include "ThreadArt.h"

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
	std::ifstream file(PEAK_THREADS, std::ios::binary);
	return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

const ThreadArt::Calm Words{190.0, 880.0, 320.0, 390.0, 480.0};
const ThreadTitle Title{960.0, 196.0, 190.0};

std::vector<LightStrip> Picture(const ThreadArt& art, double width = 1920.0)
{
	std::vector<LightStrip> strips;
	art.Weave(0, art.ThreadCount(), width, Words, strips);
	return strips;
}

/** Light in a part of the picture, as strips of it times their length. */
double Light(const std::vector<LightStrip>& strips, double x0, double y0, double x1, double y1)
{
	double sum = 0.0;
	for (const LightStrip& s : strips)
	{
		if (s.X0 >= x0 && s.X0 < x1 && s.Y0 >= y0 && s.Y0 < y1)
		{
			sum += std::hypot(s.X1 - s.X0, s.Y1 - s.Y0) * (s.From[0] + s.From[1] + s.From[2]);
		}
	}
	return sum;
}

/** What the canvas does with a soft strip, near enough to judge the picture by. */
void Paint(const std::vector<LightStrip>& strips, std::vector<float>& to, int wide, int high)
{
	const float unit = static_cast<float>(high) / 1080.0f;
	for (const LightStrip& s : strips)
	{
		const float x0 = s.X0 * unit, y0 = s.Y0 * unit, x1 = s.X1 * unit, y1 = s.Y1 * unit, half = std::max(s.Wide * unit * 0.5f, 1.0f);
		const float dx = x1 - x0, dy = y1 - y0, length = std::max(std::hypot(dx, dy), 0.01f);
		const int top = std::max(0, static_cast<int>(std::min(y0, y1) - half)), bottom = std::min(high - 1, static_cast<int>(std::max(y0, y1) + half));
		const int left = std::max(0, static_cast<int>(std::min(x0, x1) - half)), right = std::min(wide - 1, static_cast<int>(std::max(x0, x1) + half));
		for (int y = top; y <= bottom; ++y)
		{
			for (int x = left; x <= right; ++x)
			{
				const float px = static_cast<float>(x) + 0.5f - x0, py = static_cast<float>(y) + 0.5f - y0;
				const float along = (px * dx + py * dy) / length, off = std::fabs(px * dy - py * dx) / length / half;
				if (along < 0.0f || along >= length || off >= 1.0f)
				{
					continue;
				}
				const float soft = (1.0f - off * off) * (1.0f - off * off), share = along / length;
				for (size_t c = 0; c < 3; ++c)
				{
					to[static_cast<size_t>(y * wide + x) * 3 + c] += std::min(1.0f, s.From[c] + (s.To[c] - s.From[c]) * share) * soft;
				}
			}
		}
	}
}

void Film(ThreadArt& art, double seconds, double from, double rate, int high)
{
	const int wide = high * 16 / 9;
	std::vector<uint8_t> out(static_cast<size_t>(wide * high) * 3);
	for (double at = 0.0; at < from; at += 1.0 / 30.0)
	{
		art.Step(1.0 / 30.0, 0.0);
	}
	for (int n = 0; n < static_cast<int>(seconds * rate); ++n)
	{
		std::vector<float> light(out.size());
		for (size_t i = 0; i < light.size(); i += 3)
		{
			light[i] = 0.012f;
			light[i + 1] = 0.016f;
			light[i + 2] = 0.035f;
		}
		std::vector<LightStrip> strips = Picture(art);
		art.Write(Title, (from + n / rate) / 3.0, strips);
		Paint(strips, light, wide, high);
		for (size_t i = 0; i < light.size(); ++i)
		{
			out[i] = static_cast<uint8_t>(std::min(1.0f, light[i]) * 255.0f + 0.5f);
		}
		std::fwrite(out.data(), 1, out.size(), stdout);
		for (double left = 1.0 / rate; left > 1e-9; left -= 0.1)
		{
			art.Step(std::min(left, 0.1), 0.0);
		}
	}
}
}

int main(int argc, char** argv)
{
	const std::vector<uint8_t> bytes = File();
	ThreadArt art;
	EXPECT(!art.Read(nullptr, 0) && !art.Read(bytes.data(), bytes.size() - 1) && !art.Ready());
	EXPECT(art.Read(bytes.data(), bytes.size()) && art.Ready());
	if (argc > 5 && std::strcmp(argv[1], "--film") == 0)
	{
		Film(art, std::atof(argv[2]), std::atof(argv[3]), std::atof(argv[4]), std::atoi(argv[5]));
		return 0;
	}

	// It begins as one thread in the middle, and nothing stands outside of the screen at any time.
	for (int n = 0; n < 45; ++n)
	{
		art.Step(1.0 / 30.0, 0.0);
	}
	for (const LightStrip& s : Picture(art))
	{
		EXPECT(std::fabs(s.X0 - 960.0f) < 60.0f);
	}
	size_t most = 0;
	int shown = -1, pictures = 0;
	for (int second = 0; second < 100; ++second)
	{
		for (int n = 0; n < 30; ++n)
		{
			art.Step(1.0 / 30.0, 0.0);
		}
		const std::vector<LightStrip> strips = Picture(art);
		most = std::max(most, strips.size());
		for (const LightStrip& s : strips)
		{
			EXPECT(std::isfinite(s.X0) && std::isfinite(s.From[0]) && s.X0 > -500.0f && s.X0 < 2420.0f && s.Y0 >= 0.0f && s.Y1 <= 1080.0f);
		}
		if (art.Showing() != shown)
		{
			shown = art.Showing();
			++pictures;
		}
		for (const double part : art.Accent())
		{
			EXPECT(part >= 0.45 && part <= 1.0);
		}
	}
	EXPECT(pictures >= 4 && most > 8000 && most < 72000);

	// The picture is there: light far to both sides, and less behind the words than beside them.
	ThreadArt bird;
	EXPECT(bird.Read(bytes.data(), bytes.size()));
	for (int n = 0; n < 300; ++n)
	{
		bird.Step(1.0 / 30.0, 0.0);
	}
	const std::vector<LightStrip> wings = Picture(bird);
	std::vector<LightStrip> loud;
	bird.Weave(0, bird.ThreadCount(), 1920.0, {}, loud);
	EXPECT(Light(wings, 0.0, 0.0, 600.0, 1080.0) > 2000.0 && Light(wings, 1320.0, 0.0, 1920.0, 1080.0) > 2000.0);
	EXPECT(Light(wings, 700.0, 350.0, 1220.0, 850.0) < 0.25 * Light(loud, 700.0, 350.0, 1220.0, 850.0));

	// Shared out over cores it is the same picture.
	std::vector<LightStrip> parts;
	bird.Weave(0, 100, 1920.0, Words, parts);
	bird.Weave(100, bird.ThreadCount(), 1920.0, Words, parts);
	EXPECT(parts.size() == wings.size());

	// Leaning looks round it, and lets go again.
	for (int n = 0; n < 60; ++n)
	{
		bird.Step(1.0 / 30.0, 1.0);
	}
	EXPECT(Light(Picture(bird), 0.0, 0.0, 600.0, 1080.0) < 0.8 * Light(wings, 0.0, 0.0, 600.0, 1080.0));

	// The title stands where it should, straight, and before the run starts everything is one thread again.
	std::vector<LightStrip> title;
	bird.Write(Title, 1.0, title);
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
	EXPECT(std::fabs(left + right - 1920.0) < 8.0 && std::fabs(right - left - 190.0 * ThreadTitle::Shape) < 10.0);
	bird.Leave(true);
	for (int n = 0; n < 75; ++n)
	{
		bird.Step(1.0 / 30.0, 0.0);
	}
	for (const LightStrip& s : Picture(bird))
	{
		EXPECT(std::fabs(s.X0 - 960.0f) < 60.0f);
	}
	return Report();
}
