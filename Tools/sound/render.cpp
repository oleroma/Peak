// Writes the game's own gunfire to WAV files and measures it, so that it can be judged without Unreal.
//
//     g++ -std=c++20 -O2 -ISource/Peak/Core Tools/sound/render.cpp -o /tmp/render && /tmp/render <folder>
//
// It mixes as PeakSound.cpp does: level by distance, the room, walls, ducking and the limiter for the sum.
#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "SoundPaths.h"
#include "Synth.h"
#include "WavFile.h"

using namespace PeakCore;

namespace
{
constexpr const char* GunNames[] = {"m4a1", "akm", "mp5", "glock", "870"};

void Put(std::ofstream& file, uint32_t value, int bytes)
{
	for (int n = 0; n < bytes; ++n)
	{
		file.put(static_cast<char>(value >> (8 * n) & 255));
	}
}

void Write(const std::string& path, const Synth::Clip& clip)
{
	std::ofstream file(path, std::ios::binary);
	const uint32_t bytes = static_cast<uint32_t>(clip.size() * 2);
	file << "RIFF"; Put(file, 36 + bytes, 4); file << "WAVEfmt "; Put(file, 16, 4); Put(file, 1, 2); Put(file, 1, 2);
	Put(file, Synth::Rate, 4); Put(file, Synth::Rate * 2, 4); Put(file, 2, 2); Put(file, 16, 2); file << "data"; Put(file, bytes, 4);
	file.write(reinterpret_cast<const char*>(clip.data()), bytes);
}

double Db(double v) { return 20.0 * std::log10(std::max(v, 1e-6)); }

double Rms(const Synth::Clip& clip, double from, double to)
{
	const size_t a = static_cast<size_t>(from * Synth::Rate), b = std::min(static_cast<size_t>(to * Synth::Rate), clip.size());
	double sum = 0.0;
	for (size_t i = a; i < b; ++i)
	{
		sum += static_cast<double>(clip[i]) * clip[i];
	}
	return b > a ? std::sqrt(sum / static_cast<double>(b - a)) / 32768.0 : 0.0;
}

/** Share of the energy below and above a tone. */
double Below(const Synth::Clip& clip, double hz)
{
	const double k = 1.0 - std::exp(-2.0 * Pi * hz / Synth::Rate);
	double a = 0.0, b = 0.0, low = 0.0, all = 1.0;
	for (const int16_t v : clip)
	{
		a += (v - a) * k;
		b += (a - b) * k;
		low += b * b;
		all += static_cast<double>(v) * v;
	}
	return low / all;
}

void Row(const char* name, const Synth::Clip& clip)
{
	double peak = 0.0;
	size_t top = 0;
	for (size_t i = 0; i < clip.size(); ++i)
	{
		if (std::abs(clip[i]) / 32768.0 > peak)
		{
			peak = std::abs(clip[i]) / 32768.0;
			top = i;
		}
	}
	double last = 0.0;
	const double first = Rms(clip, 0.0, 0.02);
	for (double t = 0.0; t + 0.02 < static_cast<double>(clip.size()) / Synth::Rate; t += 0.01)
	{
		last = Rms(clip, t, t + 0.02) > first * 0.0316 ? t : last; // 30 dB below the blast
	}
	std::printf("| %s | %.1f | %.1f | %.1f | %.1f | %.0f | %.0f%% | %.0f%% |\n", name, Db(peak), Db(Rms(clip, 0.0, 0.005)), Db(Rms(clip, 0.0, 0.1)),
		1000.0 * static_cast<double>(top) / Synth::Rate, last * 1000.0, 100.0 * Below(clip, 120.0), 100.0 * (1.0 - Below(clip, 4000.0)));
}

/** One sound of a mix. */
struct Noise
{
	double At;
	Synth::Clip Wave;
	double Volume, CutoffHz;
	bool Shot;
};

Synth::Clip Roomed(const Synth::Clip& dry, const Synth::Clip& tail, double gain)
{
	int top = 0;
	for (const int16_t v : dry)
	{
		top = std::max(top, std::abs(static_cast<int>(v)));
	}
	Synth::Clip out;
	Synth::Blend(dry, tail, gain * top / 32000.0, out);
	return out;
}

/** Frame by frame at 120 Hz, with the limiter of APeakSound::Mix. Returns the lowest gain it needed. */
double Mix(const std::vector<Noise>& noises, double seconds, Synth::Clip& out)
{
	std::vector<double> sum(static_cast<size_t>(seconds * Synth::Rate), 0.0);
	std::vector<double> soft(noises.size(), 0.0), softer = soft;
	Ducker duck;
	double limit = 1.0, least = 1.0;
	const size_t frame = Synth::Rate / 120;
	for (size_t start = 0; start + frame <= sum.size(); start += frame)
	{
		const double now = static_cast<double>(start) / Synth::Rate;
		duck.Update(1.0 / 120.0);
		double peaks = 0.0;
		for (const Noise& n : noises)
		{
			if (n.Shot && n.At >= now && n.At < now + 1.0 / 120.0)
			{
				duck.Push(n.Volume * Ramp(n.CutoffHz, 900.0, 6000.0));
			}
			const double in = now - n.At;
			double top = 0.0;
			for (double t = in - 0.05; t < in + 0.10; t += 0.002)
			{
				const size_t i = t > 0.0 ? static_cast<size_t>(t * Synth::Rate) : 0;
				top = in > -0.01 && i < n.Wave.size() ? std::max(top, std::abs(n.Wave[i]) / 32768.0) : top;
			}
			peaks += n.Volume * top;
		}
		const double safe = SafeGain(peaks);
		limit = safe < limit ? safe : limit + (safe - limit) * std::min(5.0 / 120.0, 1.0);
		least = std::min(least, limit);
		for (size_t k = 0; k < noises.size(); ++k)
		{
			const Noise& n = noises[k];
			const double a = 1.0 - std::exp(-2.0 * Pi * std::min(n.CutoffHz, 20000.0) / Synth::Rate), gain = n.Volume * limit * (n.Shot ? 1.0 : duck.Gain());
			const long first = static_cast<long>(start) - static_cast<long>(n.At * Synth::Rate);
			for (size_t i = 0; i < frame; ++i)
			{
				const long from = first + static_cast<long>(i);
				if (from < 0 || from >= static_cast<long>(n.Wave.size()))
				{
					continue;
				}
				soft[k] += (n.Wave[static_cast<size_t>(from)] / 32768.0 - soft[k]) * a;
				softer[k] += (soft[k] - softer[k]) * a;
				sum[start + i] += gain * (n.CutoffHz >= 19000.0 ? n.Wave[static_cast<size_t>(from)] / 32768.0 : softer[k]);
			}
		}
	}
	out.resize(sum.size());
	for (size_t i = 0; i < sum.size(); ++i)
	{
		out[i] = static_cast<int16_t>(Clamp(sum[i], -1.0, 1.0) * 32767.0);
	}
	return least;
}
}

int main(int count, char** arguments)
{
	const std::string folder = count > 1 ? arguments[1] : ".";
	SoundBank bank;
	const char* const files[] = {"M4A1", "AKM", "MP5A3", "Glock17", "M870"}; // run it from the root of the project
	for (int gun = 0; gun < SoundBank::Guns; ++gun)
	{
		for (int take = 1; take < 10; ++take)
		{
			std::ifstream file("Content/Sounds/" + std::string(files[gun]) + "_" + std::to_string(take) + ".wav", std::ios::binary);
			const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
			const Synth::Clip clip = ReadWav(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), Synth::Rate);
			if (!clip.empty())
			{
				bank.Recorded[gun].push_back(clip);
			}
		}
		std::fprintf(stderr, "%s: %zu recordings\n", files[gun], bank.Recorded[gun].size());
	}
	for (const std::function<void()>& job : bank.Plan())
	{
		job();
	}
	std::printf("| Sound | Peak dBFS | First 5 ms | First 100 ms | Peak after ms | -30 dB after ms | Below 120 Hz | Above 4 kHz |\n|---|---|---|---|---|---|---|---|\n");
	struct Place { const char* Name; RoomKind Room; };
	for (int gun = 0; gun < SoundBank::Guns; ++gun)
	{
		for (const Place& place : {Place{"corridor", RoomKind::Corridor}, Place{"office", RoomKind::Room}, Place{"street", RoomKind::Street}})
		{
			const std::string name = std::string(GunNames[gun]) + "_" + place.Name;
			const Synth::Clip clip = Roomed(bank.Shots[gun][0], bank.ShotTails[static_cast<int>(place.Room)][0], Synth::EchoOf(place.Room).Shot);
			Row(name.c_str(), clip);
			Write(folder + "/" + name + ".wav", clip);
		}
		const std::string far = std::string(GunNames[gun]) + "_80m";
		Row(far.c_str(), bank.FarShots[gun][0]);
		Write(folder + "/" + far + ".wav", bank.FarShots[gun][0]);
	}

	// Ten seconds in a corridor: four guards at 9, 14, 20 and 26 m, the last behind a corner, and the player answers.
	Random rng(4);
	std::vector<Noise> fight;
	const auto shoot = [&](double at, WeaponId id, double metres, double cutoff)
	{
		const int gun = static_cast<int>(id);
		const Synth::Clip& tail = bank.ShotTails[static_cast<int>(RoomKind::Corridor)][static_cast<size_t>(rng.Index(SoundBank::TailKinds))];
		fight.push_back({at + metres / SoundMps, Roomed(bank.Shots[gun][static_cast<size_t>(rng.Index(SoundBank::ShotKinds))], tail, Synth::EchoOf(RoomKind::Corridor).Shot * RoomShare(metres)),
			ShotLevel(metres), std::min(cutoff, CutoffAfter(metres)), true});
	};
	struct Man { WeaponId Gun; double Metres, CutoffHz, Gap; };
	const Man men[] = {{WeaponId::M4A1, 0.5, 20000, 0.0857}, {WeaponId::AKM, 9, 20000, 0.1}, {WeaponId::MP5A3, 14, 20000, 0.075}, {WeaponId::M870, 20, 20000, 0.9}, {WeaponId::AKM, 26, 6000, 0.1}};
	for (int man = 0; man < 5; ++man)
	{
		double at = man == 0 ? 1.2 : 0.4 + 0.5 * man;
		while (at < 8.0)
		{
			for (int n = 0, rounds = men[man].Gun == WeaponId::M870 ? 1 : 3 + rng.Index(3); n < rounds; ++n)
			{
				shoot(at, men[man].Gun, men[man].Metres, men[man].CutoffHz);
				at += men[man].Gap;
			}
			at += rng.Range(0.7, 1.8);
		}
	}
	for (double at = 0.0; at < 9.8; at += 0.36) // a guard walks up all the while
	{
		const Synth::Clip& step = bank.Steps[0][static_cast<int>(StepGait::Run)][static_cast<size_t>(rng.Index(SoundBank::StepKinds))];
		fight.push_back({at, Roomed(step, bank.StepTails[static_cast<int>(RoomKind::Corridor)][0], Synth::EchoOf(RoomKind::Corridor).Step), 0.6 * 0.55, 6000.0, false});
	}
	fight.push_back({0.2, bank.Voices[static_cast<int>(Bark::Contact)][0], 0.3, 9000.0, false});
	fight.push_back({4.4, bank.Voices[static_cast<int>(Bark::Hurt)][1], 0.35, 12000.0, false});
	fight.push_back({8.8, bank.Voices[static_cast<int>(Bark::Order)][2], 0.3, 6000.0, false});
	Synth::Clip mixed;
	const double least = Mix(fight, 10.0, mixed);
	Row("fight_five_men", mixed);
	Write(folder + "/fight_five_men.wav", mixed);
	std::printf("\nLimiter in the fight: %.1f dB at the most. Loudness of the whole fight: %.1f dBFS.\n", Db(least), Db(Rms(mixed, 0.0, 10.0)));

	Synth::Clip barks;
	for (int kind = 0; kind < SoundBank::Barks; ++kind)
	{
		for (int n = 0; n < 2; ++n)
		{
			const Synth::Clip one = Roomed(bank.Voices[kind][static_cast<size_t>(n)], bank.StepTails[static_cast<int>(RoomKind::Corridor)][0], 0.18);
			barks.insert(barks.end(), one.begin(), one.end());
			barks.resize(barks.size() + Synth::Rate / 3, 0);
		}
	}
	Write(folder + "/voices.wav", barks);
	Write(folder + "/far_fight.wav", bank.Fights[0]);
	Write(folder + "/helicopter.wav", bank.Helicopters[0]);
	Write(folder + "/blast.wav", bank.Blasts[0]);

	// What a frame pays for one shot: the blend with the room and the search for its peaks.
	Synth::Clip out;
	const auto start = std::chrono::steady_clock::now();
	for (int n = 0; n < 200; ++n)
	{
		Synth::Blend(bank.Shots[0][0], bank.ShotTails[static_cast<int>(RoomKind::Corridor)][0], 0.5, out);
	}
	std::printf("Blending a shot with its room: %.0f us.\n", std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / 200);
	return 0;
}
