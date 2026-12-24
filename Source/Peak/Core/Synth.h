// The game's sounds, computed instead of recorded. Mono, 16 bit.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "PeakMath.h"

namespace PeakCore
{
class Synth
{
public:
	static constexpr int Rate = 24000;
	using Clip = std::vector<int16_t>;

	/** A charge going off somewhere in the building: felt more than heard. */
	static Clip Thud(uint64_t seed)
	{
		Random rng(seed);
		double low = 0.0;
		return Render(2.4, 0.9, [&](double t)
		{
			const double pitch = 34.0 + 38.0 * std::exp(-t * 9.0);
			low += (rng.Range(-1, 1) - low) * 0.02;
			return std::sin(2.0 * Pi * pitch * t) * std::exp(-t * 2.6) + low * 5.0 * std::exp(-t * 1.7);
		});
	}

	/** A muzzle blast with its echo from the walls. Joules is the muzzle energy. */
	static Clip Shot(double joules, uint64_t seed)
	{
		Random rng(seed);
		const double size = Clamp(std::sqrt(joules / 1800.0), 0.45, 1.3);
		double smooth = 0.0, echo = 0.0;
		return Render(0.9, 0.95, [&](double t)
		{
			const double noise = rng.Range(-1, 1);
			smooth += (noise - smooth) * (0.10 + 0.6 * std::exp(-t * 60.0));
			echo += (noise - echo) * 0.05;
			const double body = std::sin(2.0 * Pi * (70.0 / size + 90.0 * std::exp(-t * 40.0)) * t) * std::exp(-t * 28.0 / size);
			const double tail = t > 0.03 ? echo * 2.2 * std::exp(-(t - 0.03) * 6.0) : 0.0;
			return noise * std::exp(-t * 220.0) + smooth * 1.6 * std::exp(-t * 22.0 / size) + body + tail * size;
		});
	}

	static Clip Step(uint64_t seed)
	{
		Random rng(seed);
		double low = 0.0;
		return Render(0.16, 0.5, [&](double t)
		{
			low += (rng.Range(-1, 1) - low) * 0.12;
			return low * std::exp(-t * 45.0) + 0.4 * std::sin(2.0 * Pi * 85.0 * t) * std::exp(-t * 60.0);
		});
	}

	/** A man shouting through walls: a voice, but no words anybody could make out. */
	static Clip Shout(uint64_t seed)
	{
		Random rng(seed);
		struct Syllable { double Start, Length, Pitch, First, Second; };
		static constexpr double Vowels[5][2] = {{730, 1090}, {530, 1840}, {390, 1990}, {570, 840}, {440, 1020}};
		std::vector<Syllable> words;
		const double voice = rng.Range(125, 175);
		const int count = 2 + static_cast<int>(rng.Range(0, 2.99));
		double end = 0.02;
		for (int n = 0; n < count; ++n)
		{
			const double* vowel = Vowels[std::min(static_cast<int>(rng.Range(0, 5)), 4)];
			const double length = n + 1 == count ? rng.Range(0.24, 0.4) : rng.Range(0.12, 0.2);
			words.push_back({end, length, voice * rng.Range(1.0, 1.35) * (n + 1 == count ? 0.92 : 1.0), vowel[0], vowel[1]});
			end += length + rng.Range(0.03, 0.09);
		}
		double phase = 0.0, muffled = 0.0, softer = 0.0;
		double state[2][2] = {};
		return Render(end + 0.15, 0.85, [&, words](double t)
		{
			double loud = 0.0, first = 600.0, second = 1200.0, pitch = voice;
			for (const Syllable& w : words)
			{
				const double u = (t - w.Start) / w.Length;
				if (u >= 0.0 && u < 1.0)
				{
					loud = std::min(u * 7.0, 1.0) * std::min((1.0 - u) * 3.5, 1.0);
					first = w.First;
					second = w.Second;
					pitch = w.Pitch * (1.08 - 0.22 * u);
				}
			}
			phase = std::fmod(phase + pitch / Rate, 1.0);
			// Rough, because he shouts: a pressed voice with breath in it.
			const double source = (1.0 - 2.0 * phase + 0.35 * rng.Range(-1, 1)) * loud;
			double sum = 0.0;
			const double formants[2] = {first, second};
			for (int n = 0; n < 2; ++n)
			{
				const double radius = std::exp(-Pi * (n == 0 ? 110.0 : 170.0) / Rate);
				const double y = source + 2.0 * radius * std::cos(2.0 * Pi * formants[n] / Rate) * state[n][0] - radius * radius * state[n][1];
				state[n][1] = state[n][0];
				state[n][0] = y;
				sum += y * (n == 0 ? 1.0 : 0.6);
			}
			// The walls take the high tones.
			muffled += (sum - muffled) * 0.22;
			softer += (muffled - softer) * 0.35;
			return softer;
		});
	}

	/** Steel and concrete giving way slowly. */
	static Clip Groan(uint64_t seed)
	{
		Random rng(seed);
		const double base = rng.Range(38.0, 60.0);
		double phase = 0.0, low = 0.0;
		return Render(4.0, 0.6, [&](double t)
		{
			phase += 2.0 * Pi * base * (1.0 + 0.25 * std::sin(t * 1.9) + 0.06 * std::sin(t * 7.0)) / Rate;
			low += (rng.Range(-1, 1) - low) * 0.03;
			const double swell = std::sin(Pi * t / 4.0);
			return swell * swell * (std::sin(phase) + 0.5 * std::sin(phase * 2.76) + 0.25 * std::sin(phase * 5.4) + 2.0 * low);
		});
	}

	/** Ears after a blast. */
	static Clip Ringing()
	{
		return Render(8.0, 0.22, [](double t)
		{
			return (std::sin(2.0 * Pi * 5200.0 * t) + 0.5 * std::sin(2.0 * Pi * 6130.0 * t)) * std::min(t * 6.0, 1.0) * std::exp(-t * 0.55);
		});
	}

	/** Eight bars of a slow, warm tune that joins up with its own start. */
	static Clip PartyMusic()
	{
		static constexpr int Bars = 8, Beats = 4;
		const double beat = 60.0 / 92.0;
		static constexpr int Roots[4] = {57, 53, 48, 55}; // A minor, F, C, G
		static constexpr int Thirds[4] = {3, 4, 4, 4};
		static constexpr int Tune[16] = {76, 72, 74, 69, 72, 69, 67, 65, 67, 72, 76, 79, 74, 71, 74, 67};
		const auto note = [](int midi) { return 440.0 * std::pow(2.0, (midi - 69) / 12.0); };
		Random rng(3);
		double hiss = 0.0;
		return Render(Bars * Beats * beat, 0.5, [&, beat](double t)
		{
			const double beats = t / beat;
			const int bar = std::min(static_cast<int>(beats / Beats), Bars - 1), chord = bar % 4;
			const double inBar = t - bar * Beats * beat, inBeat = std::fmod(beats, 1.0) * beat;
			double v = 0.0;
			const double pad = std::min(inBar * 8.0, 1.0) * std::min((Beats * beat - inBar) * 8.0, 1.0);
			for (const int step : {0, Thirds[chord], 7})
			{
				v += 0.16 * pad * std::sin(2.0 * Pi * note(Roots[chord] + step) * t);
			}
			v += 0.45 * std::sin(2.0 * Pi * note(Roots[chord] - 12) * t) * std::exp(-inBeat * 4.0) * std::min(inBeat * 200.0, 1.0);
			const double half = std::fmod(beats, 2.0) * beat;
			const double tone = note(Tune[static_cast<size_t>(beats / 2.0) % 16]);
			v += 0.32 * (std::sin(2.0 * Pi * tone * t) + 0.3 * std::sin(4.0 * Pi * tone * t)) * std::exp(-half * 2.2) * std::min(half * 150.0, 1.0);
			const double raw = rng.Range(-1, 1);
			hiss += (raw - hiss) * 0.5;
			const double off = std::fmod(beats + 0.5, 1.0) * beat;
			return v + 0.10 * (raw - hiss) * std::exp(-off * 60.0);
		});
	}

private:
	/** Evaluates wave(t), then scales it so that its highest point reaches the level. */
	template <typename Wave>
	static Clip Render(double seconds, double level, Wave&& wave)
	{
		std::vector<double> raw(static_cast<size_t>(seconds * Rate));
		double peak = 1e-9;
		for (size_t i = 0; i < raw.size(); ++i)
		{
			raw[i] = wave(static_cast<double>(i) / Rate);
			peak = std::max(peak, std::fabs(raw[i]));
		}
		Clip out(raw.size());
		for (size_t i = 0; i < raw.size(); ++i)
		{
			out[i] = static_cast<int16_t>(raw[i] / peak * level * 32000.0);
		}
		return out;
	}
};
}
