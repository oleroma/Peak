// What a room does to a sound, in stereo: every sound is folded with the measured answer of such a room, once for each ear.
#pragma once

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

#include "Synth.h"

namespace PeakCore
{
/** Left and right by turns. A gain of 1 makes it as loud against the dry sound as it was in the measured room. */
struct StereoClip
{
	std::vector<int16_t> Samples;
	double Gain = 0.0; // of the file against the dry clip, which keeps 16 bits enough for a faint echo
};

/** How a kind of room answers, for the left and the right ear, without the direct sound. */
struct RoomAnswer
{
	std::vector<float> Left, Right;

	/** From two recordings that hold twice the answer, see rooms() in Tools/sound/recordings.py. */
	static RoomAnswer Measured(const Synth::Clip& left, const Synth::Clip& right)
	{
		const auto half = [](const Synth::Clip& clip)
		{
			std::vector<float> out;
			for (const int16_t v : clip)
			{
				out.push_back(static_cast<float>(v / 65534.0));
			}
			return out;
		};
		return {half(left), half(right)};
	}

	/** Computed, where nothing was measured. Two seeds, or it would be a point between the ears. */
	static RoomAnswer Computed(RoomKind room, double size = 0.6)
	{
		const auto ear = [&](uint64_t seed)
		{
			const Synth::Clip tail = Synth::Tail(room, seed);
			double sum = 0.0;
			for (const int16_t v : tail)
			{
				sum += static_cast<double>(v) * v;
			}
			const double scale = size / std::sqrt(std::max(sum, 1.0));
			std::vector<float> out;
			for (const int16_t v : tail)
			{
				out.push_back(static_cast<float>(v * scale));
			}
			return out;
		};
		return {ear(1), ear(2)};
	}

	/** A lift shaft: a bare stairwell, and the bottom, the stuck car and the roof, which answer once more each, late and dull. */
	static RoomAnswer Shaft(const RoomAnswer& stairs)
	{
		RoomAnswer out = stairs;
		const auto add = [](std::vector<float>& ear, const std::vector<float>& from, double seconds, double loud, double hz)
		{
			const size_t first = static_cast<size_t>(seconds * Synth::Rate);
			ear.resize(std::max(ear.size(), first + from.size()), 0.0f);
			const double take = 1.0 - std::exp(-2.0 * Pi * hz / Synth::Rate);
			double low = 0.0, lower = 0.0;
			for (size_t n = 0; n < from.size(); ++n)
			{
				low += take * (from[n] - low);
				lower += take * (low - lower);
				ear[first + n] += static_cast<float>(loud * lower);
			}
		};
		static constexpr struct { double Metres, Loud, Hz; } Ends[] = {{20.0, 1.4, 1500}, {41.0, 1.3, 1000}, {71.0, 1.1, 700}};
		for (const auto& end : Ends)
		{
			add(out.Left, stairs.Left, 2.0 * end.Metres / 343.0, end.Loud, end.Hz);
			add(out.Right, stairs.Right, 2.0 * end.Metres / 343.0 + 0.004, end.Loud, end.Hz);
		}
		return out;
	}
};

class Echo
{
public:
	/** The answer alone. Some milliseconds for a step, some tens for a long shout: not for the thread that draws the picture. */
	static StereoClip Fold(const Synth::Clip& dry, const RoomAnswer& room)
	{
		StereoClip out;
		const size_t answer = std::max(room.Left.size(), room.Right.size());
		if (dry.empty() || answer == 0)
		{
			return out;
		}
		const size_t length = dry.size() + answer - 1;
		size_t size = 1;
		while (size < length)
		{
			size *= 2;
		}
		// The sound has no imaginary part, so left and right can go through together as the two parts of one number.
		std::vector<Number> sound(size), ears(size);
		for (size_t n = 0; n < dry.size(); ++n)
		{
			sound[n] = static_cast<float>(dry[n] / 32768.0);
		}
		for (size_t n = 0; n < answer; ++n)
		{
			ears[n] = {n < room.Left.size() ? room.Left[n] : 0.0f, n < room.Right.size() ? room.Right[n] : 0.0f};
		}
		const std::vector<Number> turns = Turns(size);
		Forward(sound, turns);
		Forward(ears, turns);
		for (size_t n = 0; n < size; ++n)
		{
			sound[n] = Times(sound[n], ears[n]);
		}
		Backward(sound, turns);
		float top = 0.0f;
		for (size_t n = 0; n < length; ++n)
		{
			top = std::max({top, std::fabs(sound[n].real()), std::fabs(sound[n].imag())});
		}
		top /= static_cast<float>(size);
		if (top < 1e-6f)
		{
			return out;
		}
		const float scale = 32000.0f / top / static_cast<float>(size);
		size_t last = length;
		while (last > 1 && std::fabs(sound[last - 1].real()) * scale < 16.0f && std::fabs(sound[last - 1].imag()) * scale < 16.0f)
		{
			--last; // 66 dB below its loudest: silence that would only keep a voice busy
		}
		const size_t fade = std::min<size_t>(last, Synth::Rate / 50);
		out.Samples.reserve(2 * last);
		for (size_t n = 0; n < last; ++n)
		{
			const float out_of = n + fade > last ? static_cast<float>(last - n) / static_cast<float>(fade) : 1.0f;
			out.Samples.push_back(static_cast<int16_t>(sound[n].real() * scale * out_of));
			out.Samples.push_back(static_cast<int16_t>(sound[n].imag() * scale * out_of));
		}
		out.Gain = top * 32768.0 / 32000.0;
		return out;
	}

	/** Two mono clips of the same length side by side. */
	static std::vector<int16_t> Pair(const Synth::Clip& left, const Synth::Clip& right)
	{
		std::vector<int16_t> out;
		const size_t length = std::min(left.size(), right.size());
		out.reserve(2 * length);
		for (size_t n = 0; n < length; ++n)
		{
			out.push_back(left[n]);
			out.push_back(right[n]);
		}
		return out;
	}

private:
	using Number = std::complex<float>;

	static Number Times(Number a, Number b) // the library's own looks after infinities, which takes far longer
	{
		return {a.real() * b.real() - a.imag() * b.imag(), a.real() * b.imag() + a.imag() * b.real()};
	}

	static std::vector<Number> Turns(size_t size)
	{
		std::vector<Number> out(size / 2);
		for (size_t n = 0; n < out.size(); ++n)
		{
			const double angle = -2.0 * Pi * static_cast<double>(n) / static_cast<double>(size);
			out[n] = {static_cast<float>(std::cos(angle)), static_cast<float>(std::sin(angle))};
		}
		return out;
	}

	/** Leaves the tones in a shuffled order, which Backward takes in. Nobody looks at them in between. */
	static void Forward(std::vector<Number>& x, const std::vector<Number>& turns)
	{
		for (size_t half = x.size() / 2, step = 1; half >= 1; half /= 2, step *= 2)
		{
			for (size_t start = 0; start < x.size(); start += 2 * half)
			{
				for (size_t n = 0; n < half; ++n)
				{
					const Number a = x[start + n], b = x[start + n + half];
					x[start + n] = a + b;
					x[start + n + half] = Times(a - b, turns[n * step]);
				}
			}
		}
	}

	static void Backward(std::vector<Number>& x, const std::vector<Number>& turns)
	{
		for (size_t half = 1, step = x.size() / 2; half < x.size(); half *= 2, step /= 2)
		{
			for (size_t start = 0; start < x.size(); start += 2 * half)
			{
				for (size_t n = 0; n < half; ++n)
				{
					const Number a = x[start + n], b = Times(x[start + n + half], std::conj(turns[n * step]));
					x[start + n] = a + b;
					x[start + n + half] = a - b;
				}
			}
		}
	}
};
}
