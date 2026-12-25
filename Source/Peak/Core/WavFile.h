// Reads the recordings in Content/Sounds. Anything but 16 bit mono at the game's own rate is refused.
#pragma once

#include <cstdint>
#include <cstring>
#include <vector>

namespace PeakCore
{
/** Empty when it is not such a file, for example the few lines Git LFS leaves where nobody has pulled. */
inline std::vector<int16_t> ReadWav(const uint8_t* bytes, size_t count, uint32_t rate)
{
	const auto number = [bytes](size_t at, int length)
	{
		uint32_t value = 0;
		for (int n = 0; n < length; ++n)
		{
			value |= static_cast<uint32_t>(bytes[at + static_cast<size_t>(n)]) << (8 * n);
		}
		return value;
	};
	std::vector<int16_t> samples;
	if (count < 12 || std::memcmp(bytes, "RIFF", 4) != 0 || std::memcmp(bytes + 8, "WAVE", 4) != 0)
	{
		return samples;
	}
	bool right = false;
	for (size_t at = 12; at + 8 <= count;)
	{
		const size_t length = number(at + 4, 4), start = at + 8;
		if (length > count - start)
		{
			break;
		}
		if (std::memcmp(bytes + at, "fmt ", 4) == 0 && length >= 16)
		{
			right = number(start, 2) == 1 && number(start + 2, 2) == 1 && number(start + 4, 4) == rate && number(start + 14, 2) == 16;
		}
		else if (std::memcmp(bytes + at, "data", 4) == 0 && right)
		{
			samples.resize(length / 2);
			for (size_t n = 0; n < samples.size(); ++n)
			{
				samples[n] = static_cast<int16_t>(number(start + 2 * n, 2));
			}
			break;
		}
		at = start + length + length % 2;
	}
	return samples;
}
}
