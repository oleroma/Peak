// What a room does to a sound, in stereo: every sound is folded with the answer of such a room, computed once for each ear.
#pragma once

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

#include "Synth.h"

namespace PeakCore
{
/** Left and right by turns. A gain of 1 makes it as loud against the dry sound as the room makes it. */
struct StereoClip
{
	std::vector<int16_t> Samples;
	double Gain = 0.0; // of the file against the dry clip, which keeps 16 bits enough for a faint echo
};

/** How a kind of room answers, for the left and the right ear, without the direct sound. */
struct RoomAnswer
{
	std::vector<float> Left, Right;

	/** Computed from the size and the surfaces of such a room in the game. */
	static RoomAnswer Of(RoomKind room)
	{
		return room == RoomKind::Shaft ? Shaft(Of(Shapes[static_cast<int>(RoomKind::Stairwell)])) : room == RoomKind::Street ? Street() : Of(Shapes[static_cast<int>(room)]);
	}

	/** A box of so many metres, and the time in which it falls silent by 60 dB: below 500 Hz, up to 3500, above. */
	struct Shape
	{
		double Width, Length, Height, Falling[3];
		double End; // how much the walls at both ends of its length give back beside the others: less where a door stands open
	};

	/**
	 * Every wall is a mirror, so for the first tenth of a second each reflection is a sound of its own from behind the walls,
	 * with its delay and side for either ear. After that they are too many to count, and noise that dies away takes over with
	 * the same strength.
	 */
	static RoomAnswer Of(const Shape& shape)
	{
		constexpr double Speed = 343.0, Counted = 0.10, Mixing = 0.06, HalfHead = 0.09;
		const double size[3] = {shape.Width, shape.Length, shape.Height};
		const double volume = size[0] * size[1] * size[2], walls = 2.0 * (size[0] * size[1] + size[1] * size[2] + size[0] * size[2]);
		// Somebody stands off the middle and hears a sound from a little further on, as nobody ever stands in the very middle.
		const double ear[3] = {0.42 * size[0], 0.37 * size[1], std::min(1.62, 0.6 * size[2])};
		const double from[3] = {0.61 * size[0], std::min(ear[1] + 1.5, 0.85 * size[1]), std::min(1.35, 0.5 * size[2])};
		const double direct = std::sqrt((from[0] - ear[0]) * (from[0] - ear[0]) + (from[1] - ear[1]) * (from[1] - ear[1]) + (from[2] - ear[2]) * (from[2] - ear[2]));
		const size_t length = static_cast<size_t>((*std::max_element(shape.Falling, shape.Falling + 3) + 0.05) * Synth::Rate);
		Random rng(static_cast<uint64_t>(volume * 1000.0));
		std::vector<double> bands[2][3];
		for (auto& side : bands)
		{
			for (std::vector<double>& band : side)
			{
				band.assign(length, 0.0);
			}
		}

		// Between two walls a sound flies this long on average, so the fall in time tells what one wall leaves of it.
		const double flight = 4.0 * volume / walls / Speed;
		double keep[3];
		for (int n = 0; n < 3; ++n)
		{
			keep[n] = std::pow(10.0, -3.0 * flight / shape.Falling[n]);
		}
		const int reach[3] = {static_cast<int>(Counted * Speed / (2.0 * size[0])) + 1, static_cast<int>(Counted * Speed / (2.0 * size[1])) + 1, static_cast<int>(Counted * Speed / (2.0 * size[2])) + 1};
		for (int x = -reach[0]; x <= reach[0]; ++x)
		{
			for (int y = -reach[1]; y <= reach[1]; ++y)
			{
				for (int z = -reach[2]; z <= reach[2]; ++z)
				{
					for (int mirrored = 0; mirrored < 8; ++mirrored)
					{
						const int cell[3] = {x, y, z};
						double to[3];
						int bounces = 0, ends = 0;
						for (int axis = 0; axis < 3; ++axis)
						{
							const int flip = mirrored >> axis & 1;
							to[axis] = 2.0 * cell[axis] * size[axis] + (flip ? -from[axis] : from[axis]) - ear[axis];
							const int hits = std::abs(2 * cell[axis] - flip);
							bounces += hits;
							ends += axis == 1 ? hits : 0;
						}
						if (bounces == 0)
						{
							continue; // the sound itself
						}
						const double way = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]) + rng.Range(0.0, 0.03) * bounces; // no wall is quite flat
						const double late = (way - direct) / Speed, fades = 1.0 - Ramp(late, Mixing, Counted);
						if (late <= 0.0 || fades <= 0.0)
						{
							continue;
						}
						const double side = to[0] / way;
						for (int right = 0; right < 2; ++right)
						{
							const double towards = right ? side : -side;
							const double at = (late - HalfHead * towards / Speed) * Synth::Rate;
							const size_t first = static_cast<size_t>(std::max(at, 0.0));
							const double part = std::max(at, 0.0) - static_cast<double>(first);
							for (int n = 0; n < 3 && first + 1 < length; ++n)
							{
								// The head stands in the way of the high tones only.
								const double shade = 1.0 - 0.5 * (1.0 - towards) * (n == 0 ? 0.05 : n == 1 ? 0.35 : 0.75);
								const double loud = std::sqrt(fades) * shade * direct / way * std::pow(keep[n], bounces) * std::pow(shape.End, ends);
								bands[right][n][first] += loud * (1.0 - part);
								bands[right][n][first + 1] += loud * part;
							}
						}
					}
				}
			}
		}

		RoomAnswer out;
		for (int right = 0; right < 2; ++right)
		{
			for (int n = 0; n < 3; ++n)
			{
				// So many mirrors pass by in each moment, each as strong as its way is long: together this much, whatever the time.
				const double strength = direct * std::sqrt(4.0 * Pi * Speed / volume / Synth::Rate * 3.0) * (n == 0 ? 0.97 : n == 1 ? 0.83 : 0.65) * std::pow(shape.End, 2.0);
				for (size_t i = static_cast<size_t>(Mixing * Synth::Rate); i < length; ++i)
				{
					const double t = static_cast<double>(i) / Synth::Rate;
					bands[right][n][i] += strength * std::sqrt(Ramp(t, Mixing, Counted)) * std::pow(10.0, -3.0 * (t + direct / Speed) / shape.Falling[n]) * rng.Range(-1.0, 1.0);
				}
			}
			std::vector<float>& to = right ? out.Right : out.Left;
			to.reserve(length);
			const double low = 1.0 - std::exp(-2.0 * Pi * 500.0 / Synth::Rate), high = 1.0 - std::exp(-2.0 * Pi * 3500.0 / Synth::Rate);
			const double air = 1.0 - std::exp(-2.0 * Pi * 9000.0 / Synth::Rate), rumble = 1.0 - std::exp(-2.0 * Pi * 45.0 / Synth::Rate);
			double a = 0.0, b = 0.0, c = 0.0, d = 0.0, e = 0.0, f = 0.0;
			for (size_t i = 0; i < length; ++i)
			{
				a += low * (bands[right][0][i] - a);
				b += low * (bands[right][1][i] - b);
				c += high * (bands[right][1][i] - c);
				d += high * (bands[right][2][i] - d);
				e += air * (a + (c - b) + (bands[right][2][i] - d) - e); // plaster, cloth and dust take the very top at the first touch
				f += rumble * (e - f);
				const double ends = std::min(static_cast<double>(length - i) / (0.05 * Synth::Rate), 1.0);
				to.push_back(static_cast<float>((e - f) * ends));
			}
		}
		return out.Limited(1.0);
	}

	/** No louder than that against the sound itself, both ears together. In a closet the echo would drown it. */
	RoomAnswer Limited(double most) const
	{
		RoomAnswer out = *this;
		double sum = 0.0;
		for (const std::vector<float>* side : {&Left, &Right})
		{
			for (const float v : *side)
			{
				sum += static_cast<double>(v) * v;
			}
		}
		const double loud = std::sqrt(0.5 * sum);
		for (std::vector<float>* side : {&out.Left, &out.Right})
		{
			for (float& v : *side)
			{
				v *= static_cast<float>(loud > most ? most / loud : 1.0);
			}
		}
		return out;
	}

	/** No room, but the fronts of the houses answer one by one. Two seeds, or it would be a point between the ears. */
	static RoomAnswer Street(double loud = 0.6)
	{
		const auto side = [&](uint64_t seed)
		{
			const Synth::Clip tail = Synth::Tail(RoomKind::Street, seed);
			double sum = 0.0;
			for (const int16_t v : tail)
			{
				sum += static_cast<double>(v) * v;
			}
			const double scale = loud / std::sqrt(std::max(sum, 1.0));
			std::vector<float> out;
			for (const int16_t v : tail)
			{
				out.push_back(static_cast<float>(v * scale));
			}
			return out;
		};
		return {side(1), side(2)};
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

private:
	// As they are built in the towers: closed storeys are 3.35 m high, and a stair goes on above and below.
	static constexpr Shape Shapes[] = {
		{1.8, 1.4, 2.4, {0.34, 0.30, 0.22}, 1.0},     // Closet
		{5.2, 4.2, 3.35, {0.60, 0.50, 0.34}, 0.9},    // Room: carpet, beds, curtains, one door
		{1.9, 18.0, 3.35, {1.15, 1.00, 0.60}, 0.8},   // Corridor: hard sides, doors at both ends
		{14.0, 11.0, 3.35, {1.45, 1.30, 0.80}, 0.9},  // Hall
		{2.8, 5.2, 15.0, {2.60, 2.40, 1.30}, 1.0}};   // Stairwell: bare concrete and steel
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

	/** A mono clip in stereo: -1 is left, 0 the middle, 1 right. As loud everywhere, 3 dB less in each ear in the middle. */
	static std::vector<int16_t> Pan(const Synth::Clip& clip, double side)
	{
		const double angle = (Clamp(side, -1.0, 1.0) + 1.0) * Pi / 4.0, left = std::cos(angle), right = std::sin(angle);
		std::vector<int16_t> out;
		out.reserve(2 * clip.size());
		for (const int16_t v : clip)
		{
			out.push_back(static_cast<int16_t>(v * left));
			out.push_back(static_cast<int16_t>(v * right));
		}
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
