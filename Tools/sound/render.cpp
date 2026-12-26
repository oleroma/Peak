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

#include "OtherFight.h"
#include "SoundBank.h"
#include "SoundPaths.h"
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

void Write(const std::string& path, const std::vector<int16_t>& clip, uint32_t channels)
{
	std::ofstream file(path, std::ios::binary);
	const uint32_t bytes = static_cast<uint32_t>(clip.size() * 2);
	file << "RIFF"; Put(file, 36 + bytes, 4); file << "WAVEfmt "; Put(file, 16, 4); Put(file, 1, 2); Put(file, channels, 2);
	Put(file, Synth::Rate, 4); Put(file, Synth::Rate * 2 * channels, 4); Put(file, 2 * channels, 2); Put(file, 16, 2); file << "data"; Put(file, bytes, 4);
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

/** One sound of a mix, as APeakSound plays it: dry from its place, and the room's answer from all around. */
struct Noise
{
	double At = 0.0;
	std::vector<int16_t> Wave;
	int Channels = 1;
	double Left = 1.0, Right = 1.0, CutoffHz = 20000.0;
	bool Shot = false, Loop = false;
};

/** The numbers of PeakSoundLimits that matter here. */
constexpr double RoomLevel = 0.62, GunRoom = 1.5, RoomReach = 0.45;

double DistanceGain(double metres, bool far)
{
	return std::pow(10.0, -3.0 * std::max(metres - 2.5, 0.0) / (far ? 400.0 : 90.0));
}

/** Degrees are to the right of the nose. */
void Play(std::vector<Noise>& to, const SoundBank& bank, double at, const Synth::Clip& clip, double volume, double metres, double degrees, RoomKind room, double roomGain = 1.0, double cutoff = 20000.0, bool shot = false, bool inSpace = true)
{
	const double near = inSpace ? DistanceGain(metres, shot) : 1.0, side = std::sin(degrees * Pi / 180.0), a = (side + 1.0) * Pi / 4.0;
	cutoff = std::min(cutoff, CutoffAfter(metres));
	at += metres < 4.0 ? 0.0 : metres / SoundMps;
	to.push_back({at, clip, 1, volume * near * std::cos(a), volume * near * std::sin(a), cutoff, shot});
	const StereoClip answer = Echo::Fold(clip, bank.Answers[static_cast<int>(room)]);
	const double wet = volume * std::pow(near, RoomReach) * roomGain * answer.Gain * RoomLevel;
	to.push_back({at, answer.Samples, 2, wet, wet, cutoff, shot});
}

/** About what the engine's compressor and limiter do with the numbers of MasterBus. */
void Master(std::vector<double>& sum)
{
	const auto press = [&sum](double threshold, double slope, double knee, double attack, double release, double gainDb)
	{
		const size_t ahead = static_cast<size_t>(MasterBus::LookAheadMs * 0.001 * Synth::Rate);
		const double up = std::exp(-1000.0 / (attack * Synth::Rate)), down = std::exp(-1000.0 / (release * Synth::Rate));
		double level = 0.0;
		for (size_t n = 0; 2 * n < sum.size(); ++n)
		{
			const size_t at = std::min(2 * (n + ahead), sum.size() - 2);
			const double top = std::max(std::fabs(sum[at]), std::fabs(sum[at + 1]));
			level = top + (level - top) * (top > level ? up : down);
			const double over = Db(level) - threshold;
			const double cut = 2.0 * over < -knee ? 0.0 : 2.0 * over > knee ? slope * over : slope * (over + 0.5 * knee) * (over + 0.5 * knee) / (2.0 * knee);
			const double gain = std::pow(10.0, (gainDb - cut) / 20.0);
			sum[2 * n] *= gain;
			sum[2 * n + 1] *= gain;
		}
	};
	for (double& sample : sum)
	{
		sample *= 0.7079; // Windows takes 3 dB from every sound before it gets here, measured in a recording
	}
	press(MasterBus::ThresholdDb, 1.0 - 1.0 / MasterBus::Ratio, MasterBus::KneeDb, MasterBus::AttackMs, MasterBus::ReleaseMs, MasterBus::GainDb);
	press(MasterBus::CeilingDb, 1.0, 1e-9, MasterBus::CeilingAttackMs, MasterBus::CeilingReleaseMs, 0.0);
}

/** Frame by frame at 120 Hz, with the limiter of APeakSound::Mix. Returns the lowest gain it needed. */
double Mix(const std::vector<Noise>& noises, double seconds, std::vector<int16_t>& out)
{
	std::vector<double> sum(static_cast<size_t>(seconds * Synth::Rate) * 2, 0.0);
	std::vector<double> soft(noises.size() * 2, 0.0), softer = soft;
	Ducker duck;
	double limit = 1.0, least = 1.0;
	const size_t frame = Synth::Rate / 120;
	for (size_t start = 0; 2 * (start + frame) <= sum.size(); start += frame)
	{
		const double now = static_cast<double>(start) / Synth::Rate;
		duck.Update(1.0 / 120.0);
		double peaks = 0.0;
		for (const Noise& n : noises)
		{
			const double loud = std::max(n.Left, n.Right), in = now - n.At;
			if (n.Shot && n.Channels == 1 && n.At >= now && n.At < now + 1.0 / 120.0)
			{
				duck.Push(loud * Ramp(n.CutoffHz, 900.0, 6000.0));
			}
			double top = n.Loop ? 0.93 : 0.0;
			for (double t = in - 0.05; !n.Loop && in > -0.01 && t < in + 0.10; t += 0.002)
			{
				const size_t i = t > 0.0 ? static_cast<size_t>(t * Synth::Rate) * static_cast<size_t>(n.Channels) : 0;
				top = i < n.Wave.size() ? std::max(top, std::abs(n.Wave[i]) / 32768.0) : top;
			}
			peaks += loud * top;
		}
		const double safe = SafeGain(peaks * MasterBus::Headroom);
		limit = safe < limit ? safe : limit + (safe - limit) * std::min(5.0 / 120.0, 1.0);
		least = std::min(least, limit);
		for (size_t k = 0; k < noises.size(); ++k)
		{
			const Noise& n = noises[k];
			const double a = 1.0 - std::exp(-2.0 * Pi * std::min(n.CutoffHz, 20000.0) / Synth::Rate), gain = limit * (n.Shot ? 1.0 : duck.Gain());
			const long first = static_cast<long>(start) - static_cast<long>(n.At * Synth::Rate), length = static_cast<long>(n.Wave.size()) / n.Channels;
			for (size_t i = 0; i < frame; ++i)
			{
				long from = first + static_cast<long>(i);
				from = n.Loop && from >= 0 ? from % length : from;
				if (from < 0 || from >= length)
				{
					continue;
				}
				for (size_t ear = 0; ear < 2; ++ear)
				{
					const double v = n.Wave[static_cast<size_t>(from * n.Channels) + (n.Channels == 2 ? ear : 0)] / 32768.0;
					double& x = soft[2 * k + ear];
					double& y = softer[2 * k + ear];
					x += (v - x) * a;
					y += (x - y) * a;
					sum[2 * (start + i) + ear] += gain * (ear == 0 ? n.Left : n.Right) * (n.CutoffHz >= 19000.0 ? v : y);
				}
			}
		}
	}
	Master(sum);
	out.resize(sum.size());
	for (size_t i = 0; i < sum.size(); ++i)
	{
		out[i] = static_cast<int16_t>(Clamp(sum[i], -1.0, 1.0) * 32767.0 * 0.7); // 3 dB of room, or an MP3 of it would crackle
	}
	return least;
}

/** The game's own air, as in PeakSound's UpdatePlace. Open is the share of the horizon without walls. */
void Air(std::vector<Noise>& to, const SoundBank& bank, double open)
{
	const double wind = Lerp(0.045, 0.42, Ramp(open, 0.0, 0.5)), city = Lerp(0.08, 0.55, Ramp(open, 0.0, 0.5));
	to.push_back({0.0, bank.WindPair, 2, wind, wind, 20000.0, false, true});
	to.push_back({0.0, bank.CityPair, 2, city, city, 20000.0, false, true});
}
}

int main(int count, char** arguments)
{
	const std::string folder = count > 1 ? arguments[1] : ".";
	SoundBank bank;
	const auto start = std::chrono::steady_clock::now();
	const int recordings = bank.Load([](const std::string& name) // run it from the root of the project
	{
		std::ifstream file("Content/Sounds/" + name + ".wav", std::ios::binary);
		const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		return ReadWav(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), Synth::Rate);
	});
	for (const std::function<void()>& job : bank.Plan())
	{
		job();
	}
	const auto since = [](std::chrono::steady_clock::time_point then) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - then).count(); };
	std::fprintf(stderr, "%d recordings, ready after %.0f ms on one core\n", recordings, since(start));

	std::printf("| Sound | Peak dBFS | First 5 ms | First 100 ms | Peak after ms | -30 dB after ms | Below 120 Hz | Above 4 kHz |\n|---|---|---|---|---|---|---|---|\n");
	for (int gun = 0; gun < SoundBank::Guns; ++gun)
	{
		Row(GunNames[gun], bank.Shots[gun][0]);
		Row((std::string(GunNames[gun]) + "_80m").c_str(), bank.FarShots[gun][0]);
	}
	std::printf("\n| Room | Echo against the sound itself, dB | Time for one shot, ms |\n|---|---|---|\n");
	static constexpr const char* RoomNames[] = {"closet", "room", "corridor", "hall", "stairwell", "shaft", "street"};
	for (int room = 0; room < SoundBank::Rooms; ++room)
	{
		const auto then = std::chrono::steady_clock::now();
		const StereoClip answer = Echo::Fold(bank.Shots[0][0], bank.Answers[room]);
		const double took = since(then);
		std::printf("| %s | %.1f | %.0f |\n", RoomNames[room], Db(answer.Gain * GunRoom * RoomLevel), took);
	}

	// Half a minute in a corridor high up: somebody has heard us, comes, shoots, is hit; two more follow.
	Random rng(4);
	std::vector<Noise> scene;
	Air(scene, bank, 0.125);
	constexpr RoomKind Here = RoomKind::Corridor;
	const auto pick = [&rng](const SoundBank::Clips& kinds) -> const Synth::Clip& { return kinds[static_cast<size_t>(rng.Index(static_cast<int>(kinds.size())))]; };
	const auto steps = [&](double at, int number, StepGait gait, double gap, double metres, double closer, double degrees, double cutoff)
	{
		static constexpr double Volumes[] = {0.34, 0.60, 0.85, 1.00};
		for (int n = 0; n < number; ++n)
		{
			Play(scene, bank, at, pick(bank.Steps[0][static_cast<int>(gait)]), Volumes[static_cast<int>(gait)], metres, degrees, Here, 1.0, cutoff);
			at += gap * rng.Range(0.94, 1.08);
			metres -= closer;
		}
	};
	const auto say = [&](double at, int man, Bark what, int take, double metres, double degrees, double cutoff = 20000.0, double loud = 1.0)
	{
		Play(scene, bank, at, bank.Voices[man][static_cast<int>(what)][static_cast<size_t>(take)], CallLevel * loud, metres, degrees, Here, 1.0, cutoff);
	};
	const auto burst = [&](double at, WeaponId id, int rounds, double gap, double metres, double degrees)
	{
		for (int n = 0; n < rounds; ++n, at += gap * rng.Range(0.96, 1.05))
		{
			Play(scene, bank, at, pick(bank.Shots[static_cast<int>(id)]), ShotLevel(metres), metres, degrees, Here, GunRoom, 20000.0, true);
			if (metres > 4.0)
			{
				Play(scene, bank, at, pick(bank.Hits[0]), 0.7, rng.Range(1.5, 4.0), rng.Range(-160.0, 160.0), Here);
			}
			else
			{
				Play(scene, bank, at + 0.45, pick(bank.Cases[static_cast<int>(id)]), 0.5, 1.5, 60.0, Here);
			}
		}
	};
	steps(0.8, 9, StepGait::Walk, 0.62, 1.6, 0.0, 0.0, 20000.0);
	Play(scene, bank, 5.0, pick(bank.Creaks), 0.4, 6.0, -40.0, Here);
	say(7.6, 0, Bark::Doubt, 0, 5.0, -60.0, 1500.0);
	steps(9.4, 6, StepGait::Walk, 0.5, 9.0, 0.4, -40.0, 1500.0);
	say(13.0, 0, Bark::Contact, 0, 8.0, -20.0);
	burst(14.4, WeaponId::AKM, 5, 0.1, 8.0, -18.0);
	say(15.4, 1, Bark::Order, 0, 15.0, -28.0);
	burst(16.2, WeaponId::M4A1, 3, 0.2, 0.5, 5.0);
	say(16.8, 0, Bark::Hurt, 2, 8.0, -20.0);
	Play(scene, bank, 17.6, pick(bank.BodyFalls), 0.7, 8.0, -20.0, Here);
	say(18.4, 2, Bark::ManDown, 0, 13.0, -26.0);
	burst(19.8, WeaponId::AKM, 4, 0.1, 13.0, -24.0);
	say(20.8, 2, Bark::Moving, 0, 14.0, -30.0);
	steps(21.0, 9, StepGait::Run, 0.31, 14.0, 0.9, -28.0, 20000.0);
	say(22.0, 1, Bark::Reloading, 0, 13.0, -15.0);
	burst(23.2, WeaponId::M4A1, 2, 0.19, 0.5, -5.0);
	say(26.4, 0, Bark::Dying, 0, 8.0, -20.0, 20000.0, 0.8);
	steps(29.0, 10, StepGait::Run, 0.33, 22.0, 0.8, -55.0, 1500.0);
	std::vector<int16_t> mixed;
	const double least = Mix(scene, 34.0, mixed);
	Write(folder + "/corridor.wav", mixed, 2);
	std::printf("\nLimiter in the corridor: %.1f dB at the most.\n", Db(least));

	// The other fight, half a minute as it is heard in each part of the story.
	std::vector<Noise> others;
	double at = 0.0;
	for (const double strength : {1.0, 2.0, 3.0, 4.0, 5.0, 7.0, 10.0})
	{
		OtherFight fight(7);
		fight.Update(1.0 / 60.0, 0.05); // in the middle of the story, not at its start
		for (double t = 0.0; t < 30.0; t += 1.0 / 60.0)
		{
			const OtherFight::Event next = fight.Update(1.0 / 60.0, strength);
			if (next != OtherFight::Event::None)
			{
				const bool guards = next == OtherFight::Event::Guards;
				const Synth::Clip& clip = next == OtherFight::Event::Grenade ? bank.Thud : pick(guards ? bank.GuardVolleys : bank.InvaderVolleys);
				Play(others, bank, at + t, clip, OtherFight::Volume(strength) * rng.Range(0.75, 1.1), 2.5, guards ? 35.0 : -30.0, Here, 0.8, OtherFight::CutoffHz(strength) * rng.Range(0.8, 1.2));
			}
		}
		at += 30.0;
	}
	Air(others, bank, 0.125);
	Mix(others, at, mixed);
	Write(folder + "/other_fight.wav", mixed, 2);

	std::vector<int16_t> barks;
	for (int kind = 0; kind < SoundBank::Barks; ++kind)
	{
		for (int man = 0; man < SoundBank::Men; ++man)
		{
			std::vector<Noise> one;
			const Synth::Clip& clip = bank.Voices[man][kind][0];
			Play(one, bank, 0.05, clip, CallLevel, 6.0, man * 24.0 - 60.0, Here);
			Mix(one, 0.6 + static_cast<double>(clip.size()) / Synth::Rate, mixed);
			barks.insert(barks.end(), mixed.begin(), mixed.end());
		}
	}
	Write(folder + "/voices.wav", barks, 2);
	Write(folder + "/helicopter.wav", bank.Helicopters[0], 1);
	Write(folder + "/blast.wav", bank.Blasts[0], 1);
	return 0;
}
