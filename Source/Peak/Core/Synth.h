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

	/** The same shot from another floor: concrete passes the thump and the rumble, never the crack. */
	static Clip DistantShot(double joules, uint64_t seed)
	{
		Random rng(seed);
		const double size = Clamp(std::sqrt(joules / 1800.0), 0.45, 1.3);
		double thump = 0.0, knock = 0.0, low = 0.0, lower = 0.0, roll = 1.0;
		std::vector<double> wave = Sample(2.2, [&](double t)
		{
			thump += 2.0 * Pi * (46.0 / size + 50.0 * std::exp(-t * 22.0)) / Rate;
			// Small speakers have nothing below 150 Hz, so the thump also needs a part up here.
			knock += 2.0 * Pi * (150.0 + 60.0 * std::exp(-t * 30.0)) / Rate;
			low += (rng.Range(-1, 1) - low) * 0.06;
			lower += (low - lower) * 0.06;
			// The rumble rolls from storey to storey instead of just fading.
			roll += (rng.Range(0.0, 2.0) - roll) * 0.0012;
			const double attack = std::min(t * 160.0, 1.0);
			return attack * (std::sin(thump) * std::exp(-t * 11.0 / size) + 0.45 * std::sin(knock) * std::exp(-t * 20.0)
				+ 8.0 * lower * std::exp(-t * 14.0) + 5.0 * size * lower * std::max(roll, 0.2) * std::exp(-t * 2.4));
		});
		Stairwell(wave, 1.6, 0.35);
		return Finish(wave, 0.95, 32.0);
	}

	/** A boot on concrete with the stairwell behind it. Running puts the whole weight on it at once. */
	static Clip Step(uint64_t seed, bool running = false)
	{
		Random rng(seed);
		const double weight = rng.Range(0.92, 1.08), sole = running ? rng.Range(0.018, 0.028) : rng.Range(0.055, 0.075);
		double thump = 0.0, low = 0.0, band = 0.0;
		std::vector<double> wave = Sample(running ? 0.46 : 0.34, [&](double t)
		{
			const double noise = rng.Range(-1, 1);
			low += (noise - low) * 0.09;
			band += (noise - low - band) * 0.35;
			thump += 2.0 * Pi * ((running ? 68.0 : 88.0) + (running ? 95.0 : 60.0) * std::exp(-t * 55.0)) * weight / Rate;
			const double heel = std::exp(-t * (running ? 26.0 : 48.0));
			const double after = t > sole ? std::exp(-(t - sole) * 70.0) * std::min((t - sole) * 600.0, 1.0) : 0.0;
			return std::min(t * 900.0, 1.0) * (std::sin(thump) * heel * (running ? 1.0 : 0.55)
				+ (running ? 0.55 : 0.4) * std::sin(2.0 * Pi * 235.0 * weight * t) * std::exp(-t * 60.0) // the slab answers
				+ low * 1.6 * std::exp(-t * 50.0) + band * 0.35 * std::exp(-t * 130.0))
				+ after * (low * (running ? 1.5 : 1.0) + band * 0.22); // the sole comes down and grinds the dust
		});
		Stairwell(wave, running ? 0.7 : 0.5, running ? 0.35 : 0.25);
		return Finish(wave, running ? 0.8 : 0.5, 40.0);
	}

	/** A man shouting through walls: a voice, but no words anybody could make out. */
	static Clip Shout(uint64_t seed)
	{
		Random rng(seed);
		// Open mouth, so the first formants lie higher than in calm speech.
		static constexpr double Vowels[5][3] = {{780, 1220, 2550}, {620, 1750, 2500}, {470, 1950, 2600}, {640, 960, 2450}, {500, 1080, 2350}};
		static constexpr double Loci[3] = {850, 1700, 2100}; // where the second formant starts after b, d and g
		struct Syllable { double Start, Length, Pitch, Stress; int Vowel; double Locus; };
		std::vector<Syllable> words;
		const double voice = rng.Range(170, 215); // a man's voice goes up by half when he shouts
		const int count = 2 + rng.Index(3);
		double end = 0.03;
		for (int n = 0; n < count; ++n)
		{
			const bool last = n + 1 == count;
			// The last syllable is the one he leans on.
			const double length = last ? rng.Range(0.30, 0.46) : rng.Range(0.13, 0.20);
			words.push_back({end, length, voice * (last ? rng.Range(1.18, 1.34) : rng.Range(0.95, 1.15)), last ? 1.0 : rng.Range(0.6, 0.85), rng.Index(5), Loci[rng.Index(3)]});
			end += length + (last ? 0.0 : rng.Range(0.05, 0.10));
		}
		double phase = 0.0, flow = 0.0, drift = 0.0, cycle = 1.0, burst = 0.0;
		bool odd = false;
		double tract[4][2] = {};
		double formants[4] = {600, 1300, 2500, 3500};
		std::vector<double> wave = Sample(end + 0.45, [&](double t)
		{
			double loud = 0.0, breath = 0.0, pitch = voice;
			for (const Syllable& w : words)
			{
				const double in = t - w.Start, u = in / w.Length;
				if (u < 0.0 || u >= 1.0)
				{
					continue;
				}
				loud = w.Stress * std::min(in * 45.0, 1.0) * std::min((w.Length - in) * 16.0, 1.0);
				breath = 0.5 * w.Stress * std::exp(-in * 90.0);
				// Up quickly, then down as the air runs out.
				pitch = w.Pitch * (0.86 + 0.14 * std::min(u * 4.0, 1.0) - 0.20 * std::max(u - 0.35, 0.0));
				const double open = 1.0 - std::exp(-in * 38.0);
				const double* vowel = Vowels[w.Vowel];
				formants[0] = Lerp(280.0, vowel[0], open);
				formants[1] = Lerp(w.Locus, vowel[1], open);
				formants[2] = vowel[2];
			}
			phase += pitch * (1.0 + drift) / Rate;
			if (phase >= 1.0)
			{
				phase -= 1.0;
				// No two cycles alike, and every other one weaker: that is what makes it hoarse and not a buzzer.
				odd = !odd;
				drift = 0.7 * drift + rng.Range(-0.016, 0.016);
				cycle = rng.Range(0.86, 1.0) * (odd ? 0.84 : 1.0);
			}
			// The vocal cords let the air through slowly and shut at once.
			const double before = flow;
			flow = cycle * (phase < 0.42 ? 0.5 - 0.5 * std::cos(Pi * phase / 0.42) : phase < 0.50 ? std::cos(0.5 * Pi * (phase - 0.42) / 0.08) : 0.0);
			const double air = rng.Range(-1, 1);
			burst += (air - burst) * 0.5;
			double v = (flow - before + 0.045 * air * (0.25 + flow)) * loud + 0.10 * burst * breath;
			static constexpr double Widths[4] = {140, 150, 220, 300};
			for (int n = 0; n < 4; ++n)
			{
				v = Resonate(v, formants[n], Widths[n], tract[n]);
			}
			return v;
		});
		// He overdrives his own throat, then the walls take the high tones.
		double peak = 1e-9;
		for (const double v : wave)
		{
			peak = std::max(peak, std::fabs(v));
		}
		double muffled = 0.0, softer = 0.0;
		for (double& v : wave)
		{
			muffled += (std::tanh(2.2 * v / peak) - muffled) * 0.6;
			softer += (muffled - softer) * 0.6;
			v = softer;
		}
		Stairwell(wave, 0.9, 0.22);
		return Finish(wave, 0.85, 110.0);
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
	/** Evaluates wave(t) at every sample. */
	template <typename Wave>
	static std::vector<double> Sample(double seconds, Wave&& wave)
	{
		std::vector<double> raw(static_cast<size_t>(seconds * Rate));
		for (size_t i = 0; i < raw.size(); ++i)
		{
			raw[i] = wave(static_cast<double>(i) / Rate);
		}
		return raw;
	}

	/** Scales the wave so that its highest point reaches the level. */
	static Clip Scale(const std::vector<double>& raw, double level)
	{
		double peak = 1e-9;
		for (const double v : raw)
		{
			peak = std::max(peak, std::fabs(v));
		}
		Clip out(raw.size());
		for (size_t i = 0; i < raw.size(); ++i)
		{
			out[i] = static_cast<int16_t>(raw[i] / peak * level * 32000.0);
		}
		return out;
	}

	template <typename Wave>
	static Clip Render(double seconds, double level, Wave&& wave)
	{
		return Scale(Sample(seconds, wave), level);
	}

	/** Takes out what is too low to hear, which would only push the speaker, and ends in silence without a click. */
	static Clip Finish(std::vector<double>& wave, double level, double lowestHz)
	{
		const double follow = 1.0 - std::exp(-2.0 * Pi * lowestHz / Rate);
		const size_t fade = std::min(wave.size(), static_cast<size_t>(Rate / 20));
		double low = 0.0;
		for (size_t i = 0; i < wave.size(); ++i)
		{
			low += (wave[i] - low) * follow;
			wave[i] = (wave[i] - low) * std::min(static_cast<double>(wave.size() - 1 - i) / static_cast<double>(fade), 1.0);
		}
		return Scale(wave, level);
	}

	/** One formant: two poles that leave the lowest tones as they are. */
	static double Resonate(double in, double hz, double width, double (&past)[2])
	{
		const double radius = std::exp(-Pi * width / Rate);
		const double b = 2.0 * radius * std::cos(2.0 * Pi * hz / Rate), c = -radius * radius;
		const double out = (1.0 - b - c) * in + b * past[0] + c * past[1];
		past[1] = past[0];
		past[0] = out;
		return out;
	}

	/** Adds the echo of bare concrete, which falls by 60 dB in the given time and loses its high tones first. */
	static void Stairwell(std::vector<double>& wave, double seconds, double wet)
	{
		static constexpr int Paths[4] = {389, 541, 709, 907}; // samples between two walls, without a common factor
		std::vector<double> echo(wave.size(), 0.0);
		for (const int path : Paths)
		{
			const size_t delay = static_cast<size_t>(path);
			const double keep = std::pow(10.0, -3.0 * path / Rate / seconds);
			std::vector<double> line(wave.size(), 0.0);
			double soft = 0.0;
			for (size_t i = delay; i < wave.size(); ++i)
			{
				soft += (wave[i - delay] + keep * line[i - delay] - soft) * 0.45;
				line[i] = soft;
				echo[i] += soft;
			}
		}
		// Smears the single echoes into one tail.
		for (const size_t delay : {size_t{127}, size_t{43}})
		{
			std::vector<double> line(wave.size(), 0.0);
			for (size_t i = 0; i < wave.size(); ++i)
			{
				const double past = i >= delay ? line[i - delay] : 0.0;
				line[i] = echo[i] + 0.6 * past;
				echo[i] = past - 0.6 * line[i];
			}
		}
		for (size_t i = 0; i < wave.size(); ++i)
		{
			wave[i] += wet * echo[i];
		}
	}
};
}
