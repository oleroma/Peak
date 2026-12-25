// Pictures of Stage.h become clips and sheets. ffmpeg does the work.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#include "Letters.h"

namespace Preview
{
struct Image
{
	int Width = 0, Height = 0;
	std::vector<uint8_t> Rgb; // rows from the top, three bytes a point
};

/** White letters with a dark edge below and right, which keeps them readable on a light floor. A letter is 6 x 7 times the size. */
inline void WriteOn(Image& picture, int x, int y, const std::string& text, int size = 2)
{
	for (const char c : text)
	{
		const unsigned char* rows = Letter(c);
		for (int k = 0; k < 2 * 35 * size * size; ++k)
		{
			const bool light = k >= 35 * size * size; // over the dark ones
			const int point = k % (35 * size * size), across = point % (5 * size), down = point / (5 * size);
			const int px = x + across + (light ? 0 : 1), py = y + down + (light ? 0 : 1);
			if ((rows[down / size] >> (4 - across / size) & 1) != 0 && px >= 0 && py >= 0 && px < picture.Width && py < picture.Height)
			{
				std::fill_n(&picture.Rgb[(static_cast<size_t>(py) * static_cast<size_t>(picture.Width) + static_cast<size_t>(px)) * 3], 3, static_cast<uint8_t>(light ? 245 : 30));
			}
		}
		x += 6 * size;
	}
}

namespace FilmDetail
{
inline std::FILE* Pipe(int width, int height, double framesPerSecond, const std::string& rest)
{
	char input[160];
	std::snprintf(input, sizeof(input), "ffmpeg -nostdin -y -loglevel error -f rawvideo -pix_fmt rgb24 -s %dx%d -r %g -i - ", width, height, framesPerSecond);
	std::FILE* pipe = popen((input + rest).c_str(), "w");
	if (!pipe)
	{
		throw std::runtime_error("ffmpeg does not start");
	}
	return pipe;
}
}

/** A clip of h264. The file is finished when the film goes away. */
class Film
{
public:
	Film(const std::string& mp4, int width, int height, int framesPerSecond)
		: Wide(width), High(height), To(FilmDetail::Pipe(width, height, framesPerSecond, "-vf scale=out_color_matrix=bt709:out_range=tv,format=yuv420p -c:v libx264 -preset veryfast -crf 18 -threads 2 "
			"-colorspace bt709 -color_primaries bt709 -color_trc bt709 -movflags +faststart '" + mp4 + "'"))
	{
	}
	Film(const Film&) = delete;
	Film& operator=(const Film&) = delete;
	~Film() { pclose(To); }

	void Add(const Image& picture)
	{
		if (picture.Width != Wide || picture.Height != High)
		{
			throw std::runtime_error("a picture of another size in a film");
		}
		std::fwrite(picture.Rgb.data(), 1, picture.Rgb.size(), To);
	}

private:
	int Wide, High;
	std::FILE* To;
};

/** A part of a picture. What lies outside is black. */
inline Image Cut(const Image& from, int x, int y, int width, int height)
{
	Image out{width, height, std::vector<uint8_t>(static_cast<size_t>(width) * static_cast<size_t>(height) * 3)};
	const int first = std::max(0, -x), last = std::min(width, from.Width - x);
	for (int row = std::max(0, -y); row < std::min(height, from.Height - y) && first < last; ++row)
	{
		const auto start = from.Rgb.begin() + (static_cast<std::ptrdiff_t>(row + y) * from.Width + x + first) * 3;
		std::copy(start, start + (last - first) * 3, out.Rgb.begin() + (static_cast<std::ptrdiff_t>(row) * width + first) * 3);
	}
	return out;
}

/** A half, a third and so on of the size. */
inline Image Smaller(const Image& from, int times)
{
	Image out{from.Width / times, from.Height / times, {}};
	out.Rgb.resize(static_cast<size_t>(out.Width) * static_cast<size_t>(out.Height) * 3);
	for (int y = 0; y < out.Height; ++y)
	{
		for (int x = 0; x < out.Width; ++x)
		{
			for (int c = 0; c < 3; ++c)
			{
				int sum = 0;
				for (int k = 0; k < times * times; ++k)
				{
					sum += from.Rgb[(static_cast<size_t>(y * times + k / times) * static_cast<size_t>(from.Width) + static_cast<size_t>(x * times + k % times)) * 3 + static_cast<size_t>(c)];
				}
				out.Rgb[(static_cast<size_t>(y) * static_cast<size_t>(out.Width) + static_cast<size_t>(x)) * 3 + static_cast<size_t>(c)] = static_cast<uint8_t>((sum + times * times / 2) / (times * times));
			}
		}
	}
	return out;
}

/** All pictures on one sheet, row by row, with a dark line between them. They have the size of the first. */
inline void SaveStrip(const std::string& png, const std::vector<Image>& pictures, int columns)
{
	if (pictures.empty())
	{
		return;
	}
	const int count = static_cast<int>(pictures.size()), across = std::min(columns, count), down = (count + columns - 1) / columns;
	const int wide = pictures[0].Width, high = pictures[0].Height, width = across * wide, height = down * high;
	std::vector<uint8_t> sheet(static_cast<size_t>(width) * static_cast<size_t>(height) * 3);
	for (int index = 0; index < count; ++index)
	{
		const Image& picture = pictures[static_cast<size_t>(index)];
		for (int y = 0; y < std::min(high, picture.Height); ++y)
		{
			const auto to = sheet.begin() + (static_cast<std::ptrdiff_t>(index / columns * high + y) * width + index % columns * wide) * 3;
			const auto from = picture.Rgb.begin() + static_cast<std::ptrdiff_t>(y) * picture.Width * 3;
			std::copy(from, from + std::min(wide, picture.Width) * 3, to);
			std::fill(to, to + (y == 0 ? wide * 3 : 3), static_cast<uint8_t>(20));
		}
	}
	std::FILE* pipe = FilmDetail::Pipe(width, height, 1.0, "-frames:v 1 -update 1 '" + png + "'");
	std::fwrite(sheet.data(), 1, sheet.size(), pipe);
	pclose(pipe);
}
}
