// The game's sounds: recordings from Content/Sounds made ready to play, and computed ones for everything else. Mono, 16 bit.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "Hearing.h"
#include "PeakMath.h"
#include "Weapons.h"

namespace PeakCore
{
/** What a boot comes down on. Unknown lets the player of the sound look for itself. */
enum class StepGround : uint8_t { Concrete, Carpet, Wood, Metal, Glass, Rubble, Count, Unknown = Count };
enum class StepGait : uint8_t { Creep, Walk, Run, Land, Count };
/** One click or clack of working a gun. */
enum class GunStage : uint8_t { MagOut, MagIn, BoltBack, BoltHome, PumpBack, PumpForward, ShellIn, DryFire, Count };
/** What the crew has to say. */
enum class Bark : uint8_t { Contact, Order, Moving, Reloading, Doubt, ManDown, Hurt, Dying, Count };
enum class ImpactKind : uint8_t { Stone, Plaster, Glass, Metal, Wood, Cloth, Flesh, Count };

inline StepGround GroundOf(Surface s)
{
	switch (s)
	{
	case Surface::Carpet:
	case Surface::WarmCarpet:
	case Surface::Fabric: return StepGround::Carpet;
	case Surface::Wood: return StepGround::Wood;
	case Surface::Steel: return StepGround::Metal;
	case Surface::Glass:
	case Surface::Light:
	case Surface::WarmLight: return StepGround::Glass;
	case Surface::Rubble:
	case Surface::Drywall:
	case Surface::Ember: return StepGround::Rubble;
	default: return StepGround::Concrete;
	}
}

inline ImpactKind ImpactOf(Surface s)
{
	switch (s)
	{
	case Surface::Drywall: return ImpactKind::Plaster;
	case Surface::Glass:
	case Surface::Light:
	case Surface::WarmLight:
	case Surface::White: return ImpactKind::Glass;
	case Surface::Steel: return ImpactKind::Metal;
	case Surface::Wood: return ImpactKind::Wood;
	case Surface::Carpet:
	case Surface::WarmCarpet:
	case Surface::Fabric: return ImpactKind::Cloth;
	default: return ImpactKind::Stone;
	}
}

/** Which stage of a reload lies between two moments of it, given as shares of the whole. Count when none does. */
inline GunStage ReloadStage(WeaponId id, double before, double after)
{
	struct Mark { double At; GunStage Stage; };
	static constexpr Mark Rifle[] = {{0.16, GunStage::MagOut}, {0.62, GunStage::MagIn}, {0.88, GunStage::BoltHome}};
	static constexpr Mark Handle[] = {{0.16, GunStage::MagOut}, {0.60, GunStage::MagIn}, {0.80, GunStage::BoltBack}, {0.90, GunStage::BoltHome}};
	static constexpr Mark Shell[] = {{0.60, GunStage::ShellIn}};
	const auto find = [&](const auto& marks)
	{
		for (const Mark& m : marks)
		{
			if (before < m.At && after >= m.At)
			{
				return m.Stage;
			}
		}
		return GunStage::Count;
	};
	return id == WeaponId::M870 ? find(Shell) : id == WeaponId::AKM || id == WeaponId::MP5A3 ? find(Handle) : find(Rifle);
}

/** What makes one gun sound unlike another. Times in seconds. */
struct GunVoice
{
	double Pulse;      // until the blast's pressure is back at normal: grows with the powder
	double Crack;      // the sharp part: high muzzle pressure and a fast bullet
	double GasHz;      // where the hiss of the gas ends
	double BodyHz;
	double BodyFall;
	double Body;
	double SubHz;      // the push in the chest, below what small speakers can do
	double Sub;
	double Push;       // 90 to 250 Hz, for a tenth of a second
	double ActionAt[2]; // the bolt stops at the back, then at the front
	double ActionHz;
	double Action;
	double Level;      // against the loudest of them
};

inline const GunVoice& VoiceOf(WeaponId id)
{
	static constexpr GunVoice Voices[] = {
		{.00034, 1.35, 16000, 140, .024, .48, 80, .47, .74, {.030, .066}, 3300, .20, .95},  // M4A1: short barrel, sharp, a buffer spring behind the ear
		{.00058, .72, 6200, 90, .036, .84, 54, .40, .60, {.040, .094}, 1250, .30, .99},     // AKM: deeper, and its long-stroke bolt clatters
		{.00034, .34, 4000, 160, .018, .42, 88, .26, .55, {.026, .058}, 1900, .24, .74},    // MP5A3: a pistol cartridge in a long barrel: a dry pop and the rollers
		{.00028, 1.22, 13500, 240, .012, .34, 104, .36, .44, {.020, .046}, 4300, .22, .82},   // Glock 17: a high snap, a light slide
		{.00110, 1.0, 3700, 56, .046, .92, 38, .50, .38, {0, 0}, 1200, 0, 1.0}};          // Remington 870: all boom
	return Voices[static_cast<int>(id)];
}

class Synth
{
public:
	static constexpr int Rate = 48000; // the crack of a rifle lives above 12000 Hz
	using Clip = std::vector<int16_t>;

	/** A charge going off somewhere in the building: felt more than heard. */
	static Clip Thud(uint64_t seed)
	{
		Random rng(seed);
		Slow rumble(0.02);
		std::vector<double> wave = Sample(2.4, [&](double t)
		{
			const double pitch = 34.0 + 38.0 * std::exp(-t * 9.0);
			const double low = rumble.Noise(rng);
			return std::sin(2.0 * Pi * pitch * t) * std::exp(-t * 2.6) + low * 5.0 * std::exp(-t * 1.7);
		});
		return Finish(wave, 0.9, 16.0);
	}

	/**
	 * A shot as heard beside it, without any room: the blast's own pressure pulse, its reflection from the floor, the gas,
	 * the push in the chest and the bolt. Add the room with Tail.
	 */
	static Clip Shot(const GunVoice& gun, uint64_t seed)
	{
		Random rng(seed);
		std::vector<double> wave = Silence(0.50);
		constexpr double start = 0.0005;
		const double wobble = rng.Range(0.96, 1.04); // no two shots alike
		AddBlast(wave, start, gun.Pulse, gun.Crack + 0.35);
		AddBlast(wave, start + rng.Range(0.0048, 0.0062), gun.Pulse * 2.2, 0.45); // off the floor, 1.5 m down and up
		AddNoise(wave, start, 0.0001, 0.0024, 3500, gun.GasHz * 1.3, 0.80 * gun.Crack, rng); // the first milliseconds hurt
		AddNoise(wave, start, 0.0002, 0.0045 * rng.Range(0.8, 1.25), 1000, gun.GasHz, 1.10 * gun.Crack, rng);
		AddNoise(wave, start, 0.0005, 0.016 * std::sqrt(gun.BodyFall / 0.026), 300, gun.GasHz * 0.6, 0.85, rng);
		AddNoise(wave, start, 0.0015, gun.BodyFall * 1.4, 80, 900, 0.60 * gun.Body, rng);
		AddThump(wave, start, gun.BodyHz * 2.6 * wobble, gun.BodyHz * wobble, 0.018, gun.BodyFall, 0.95 * gun.Body);
		AddPush(wave, start, gun, 1.0, rng);
		// Hot, as a microphone or an ear would take it: short, dense and level at the top.
		for (double& v : wave)
		{
			v = std::tanh(2.1 * v);
		}
		AddAction(wave, gun, wobble, rng);
		return Finish(wave, 0.97 * gun.Level, 24.0);
	}

	/**
	 * A recorded shot made ready for the game. A microphone at a shooting range has the blast but neither the push in the
	 * chest nor the bolt beside the ear.
	 */
	static Clip Dress(const Clip& recorded, const GunVoice& gun, uint64_t seed)
	{
		Random rng(seed * 6151);
		std::vector<double> wave = Silence(0.50);
		const double wobble = rng.Range(0.96, 1.04);
		for (size_t i = 0; i < std::min(recorded.size(), wave.size()); ++i)
		{
			wave[i] = 1.35 * recorded[i] / 32768.0;
		}
		AddNoise(wave, 0.0005, 0.0001, 0.0030, 3000, gun.GasHz * 1.3, 1.05 * gun.Crack, rng); // the range's air took it
		AddNoise(wave, 0.0005, 0.0003, 0.012, 1800, gun.GasHz, 0.40 * gun.Crack, rng);
		AddPush(wave, 0.0005, gun, 0.95, rng);
		for (double& v : wave)
		{
			v = std::tanh(1.6 * v);
		}
		AddAction(wave, gun, wobble, rng);
		return Finish(wave, 0.97 * gun.Level, 24.0);
	}

	/** A shot of that muzzle energy with the echo of bare walls. */
	static Clip Shot(double joules, uint64_t seed)
	{
		const Clip dry = Shot(VoiceOf(joules < 900.0 ? WeaponId::Glock17 : joules < 1900.0 ? WeaponId::M4A1 : WeaponId::AKM), seed);
		Clip out;
		Blend(dry, Tail(RoomKind::Room, seed), 0.3, out);
		return out;
	}

	/** How a room gives a sound back. Falling is the time to -60 dB, Bright where its high tones end. */
	struct RoomEcho { double Falling, First, Bright, Shot, Step; };
	static const RoomEcho& EchoOf(RoomKind room)
	{
		static constexpr RoomEcho Echoes[] = {
			{0.30, 0.003, 7000, 0.50, 0.12},  // Closet
			{0.55, 0.006, 6000, 0.48, 0.12},  // Room
			{1.05, 0.007, 5200, 0.56, 0.18},  // Corridor
			{1.80, 0.022, 3600, 0.50, 0.15},  // Hall
			{2.20, 0.008, 4200, 0.62, 0.24},  // Stairwell
			{3.40, 0.010, 3000, 0.66, 0.34},  // Shaft: four bare walls close by, and thirty storeys above and below
			{2.60, 0.070, 2600, 0.46, 0.02}}; // Street: no room, but the fronts of the houses answer one by one
		return Echoes[static_cast<int>(room)];
	}

	/** What a room or the street adds to a short sound. Soft is for steps: shorter, and nothing sharp in it. */
	static Clip Tail(RoomKind room, uint64_t seed, bool soft = false)
	{
		Random rng(seed);
		const RoomEcho& echo = EchoOf(room);
		const double bright = soft ? echo.Bright * 0.45 : echo.Bright, fall = echo.Falling / 6.91; // to 1/e
		std::vector<double> wave = Silence(std::min(echo.Falling * 1.05, room == RoomKind::Shaft ? (soft ? 1.9 : 3.0) : soft ? 0.9 : 2.4) + 0.06);
		if (room == RoomKind::Street)
		{
			double at = echo.First, loud = 0.8;
			for (int n = 0; n < (soft ? 2 : 9); ++n)
			{
				// Every front is further away than the last: later, softer and duller.
				AddNoise(wave, at, 0.004 + 0.02 * at, 0.022 + 0.09 * at, 90, std::max(bright * std::exp(-1.7 * at), 420.0), loud, rng);
				at += rng.Range(0.05, 0.13) * (1.0 + 1.6 * at);
				loud *= rng.Range(0.62, 0.86);
			}
			AddNoise(wave, 0.05, 0.12, 0.48, 50, 380, soft ? 0.1 : 0.42, rng);
			return Finish(wave, 0.9, 40.0);
		}
		// Single reflections first, which tell the size, then so many that they are noise.
		double at = echo.First;
		for (int n = 0; n < 7; ++n)
		{
			AddNoise(wave, at, 0.0004, 0.004, 200, bright * 1.4, 0.75 * std::exp(-at / fall) * rng.Range(0.5, 1.0), rng);
			at += echo.First * rng.Range(0.4, 1.3);
		}
		const double dense = echo.First * 1.5;
		AddNoise(wave, dense, 0.006, fall * 1.15, 70, 420, 0.42, rng);
		AddNoise(wave, dense, 0.004, fall, 420, bright * 0.5, 0.36, rng);
		AddNoise(wave, dense, 0.002, fall * 0.5, bright * 0.5, bright, 0.22, rng); // plaster and air take the high tones
		if (room == RoomKind::Corridor)
		{
			// Two bare walls opposite each other throw it back and forth: a flutter.
			for (double t = 0.012; t < 0.32; t += 0.0131)
			{
				AddNoise(wave, t, 0.0004, 0.003, 500, bright, 0.42 * std::exp(-t / 0.10), rng);
			}
		}
		if (room == RoomKind::Shaft)
		{
			// Between the walls it rattles as in a pipe, and the bottom, the stuck car and the roof each answer once, late and dull.
			for (double t = 0.010; t < 0.5; t += 0.0192)
			{
				AddNoise(wave, t, 0.0005, 0.004, 260, bright, 0.36 * std::exp(-t / 0.17), rng);
			}
			for (const double metres : {rng.Range(16.0, 24.0), rng.Range(34.0, 48.0), rng.Range(62.0, 80.0)})
			{
				const double back = 2.0 * metres / 343.0;
				AddNoise(wave, back, 0.006 + 0.02 * back, 0.05 + 0.12 * back, 90, std::max(bright * std::exp(-2.6 * back), 380.0), 0.75 * std::exp(-back / 0.33), rng);
			}
		}
		return Finish(wave, 0.9, 45.0);
	}

	/** The same sound with its highest point at that level. For recordings, which come as loud as a file can hold. */
	static Clip Level(const Clip& clip, double level)
	{
		return Scale(std::vector<double>(clip.begin(), clip.end()), level);
	}

	/** The loudest 60 ms of a clip as the ear weighs high and low (IEC 61672, curve A at 48 kHz). 1 would be a square wave at full height. */
	static double Loudness(const Clip& clip)
	{
		static constexpr double Ear[3][5] = {{0.23430179, 0.46860358, 0.23430179, -0.22455846, 0.01260663}, {1.0, -2.0, 1.0, -1.89387049, 0.89515977}, {1.0, -2.0, 1.0, -1.99461446, 0.99462171}};
		constexpr size_t hop = 480, hops = 6;
		double held[3][2] = {}, sums[hops] = {}, loudest = 0.0;
		for (size_t i = 0; i < clip.size() + hop; ++i)
		{
			double v = i < clip.size() ? clip[i] / 32768.0 : 0.0;
			for (int n = 0; n < 3; ++n)
			{
				const double out = Ear[n][0] * v + held[n][0];
				held[n][0] = Ear[n][1] * v - Ear[n][3] * out + held[n][1];
				held[n][1] = Ear[n][2] * v - Ear[n][4] * out;
				v = out;
			}
			double& now = sums[i / hop % hops];
			now = (i % hop == 0 ? 0.0 : now) + v * v;
			if (i % hop == hop - 1)
			{
				double sum = 0.0;
				for (const double part : sums)
				{
					sum += part;
				}
				loudest = std::max(loudest, sum / (hop * hops));
			}
		}
		return std::sqrt(loudest);
	}

	/** The same sound as loud as that for the ear, so that one take does not seem nearer than the next. */
	static Clip Even(const Clip& clip, double loudness)
	{
		int peak = 1;
		for (const int16_t v : clip)
		{
			peak = std::max(peak, std::abs(static_cast<int>(v)));
		}
		return Level(clip, std::min(peak / 32000.0 * loudness / std::max(Loudness(clip), 1e-6), 0.97));
	}

	/** A dry sound and its room in one clip, bent instead of cut off where both peak together. */
	static void Blend(const Clip& dry, const Clip& tail, double gain, Clip& out)
	{
		out.resize(std::max(dry.size(), gain > 0.0 ? tail.size() : size_t{0}));
		constexpr double knee = 26000.0, top = 32000.0;
		for (size_t i = 0; i < out.size(); ++i)
		{
			double v = (i < dry.size() ? dry[i] : 0.0) + (gain > 0.0 && i < tail.size() ? gain * tail[i] : 0.0);
			const double over = std::fabs(v) - knee;
			if (over > 0.0)
			{
				v = std::copysign(knee + (top - knee) * over / (over + top - knee), v);
			}
			out[i] = static_cast<int16_t>(v);
		}
	}

	/**
	 * The same gun from down the street or from another tower. The way has worn off the crack, the ground carries the
	 * boom, and then every tower answers in its own time.
	 */
	static Clip FarShot(const GunVoice& gun, uint64_t seed)
	{
		Random rng(seed * 71);
		std::vector<double> wave = Silence(3.2);
		const double size = gun.BodyFall / 0.026;
		AddNoise(wave, 0.002, 0.0012, 0.016, 500, std::min(gun.GasHz * 0.25, 2200.0), 0.50 * gun.Crack, rng);
		AddNoise(wave, 0.002, 0.004, 0.055 * std::sqrt(size), 90, 850, 0.80, rng);
		AddThump(wave, 0.002, gun.BodyHz * 1.5, gun.SubHz, 0.05, 0.11 * std::sqrt(size), 0.55 + 0.35 * gun.Sub);
		double at = rng.Range(0.14, 0.22), loud = 0.13; // well below the shot, or one sounds like two
		for (int n = 0; n < 7 && at < 2.2; ++n)
		{
			AddNoise(wave, at, 0.012 + 0.03 * at, 0.045 + 0.10 * at, 70, std::max(1500.0 * std::exp(-1.1 * at), 260.0), loud, rng);
			at += rng.Range(0.12, 0.34) * (1.0 + 0.7 * at);
			loud *= rng.Range(0.60, 0.88);
		}
		AddNoise(wave, 0.03, 0.10, 0.62, 45, 300, 0.13, rng);
		return Finish(wave, 0.9, 28.0);
	}

	/** The same shot from another floor: concrete passes the thump and the rumble, never the crack. */
	static Clip DistantShot(double joules, uint64_t seed)
	{
		Random rng(seed);
		const double size = Clamp(std::sqrt(joules / 1800.0), 0.45, 1.3);
		double thump = 0.0, knock = 0.0;
		Slow rumble(0.06), rounder(0.06), rolls(0.0012);
		std::vector<double> wave = Sample(2.2, [&](double t)
		{
			thump += 2.0 * Pi * (46.0 / size + 50.0 * std::exp(-t * 22.0)) / Rate;
			// Small speakers have nothing below 150 Hz, so the thump also needs a part up here.
			knock += 2.0 * Pi * (150.0 + 60.0 * std::exp(-t * 30.0)) / Rate;
			const double lower = rounder.Follow(rumble.Noise(rng));
			// The rumble rolls from storey to storey instead of just fading.
			const double roll = 1.0 + rolls.Noise(rng);
			const double attack = std::min(t * 160.0, 1.0);
			return attack * (std::sin(thump) * std::exp(-t * 11.0 / size) + 0.45 * std::sin(knock) * std::exp(-t * 20.0)
				+ 8.0 * lower * std::exp(-t * 14.0) + 5.0 * size * lower * std::max(roll, 0.2) * std::exp(-t * 2.4));
		});
		Stairwell(wave, 1.6, 0.35);
		return Finish(wave, 0.95, 32.0);
	}

	/**
	 * One footfall without any room. Heel, then sole: a walker rolls over the foot in a tenth of a second, a runner
	 * lands on nearly all of it at once, and whoever creeps sets the edge of the sole down first.
	 */
	static Clip Footstep(StepGround ground, StepGait gait, uint64_t seed)
	{
		// Thump is the body's weight in the floor, Click the edge of the heel, Grit what lies on the floor.
		struct Floor { double ThumpHz, ThumpFall, Thump, ClickLow, ClickHigh, ClickFall, Click, GritLow, GritHigh, Grit; };
		static constexpr Floor Floors[] = {
			{80, .023, .62, 250, 3200, .0085, .95, 1800, 6500, .14},  // Concrete
			{68, .028, .70, 110, 800, .0150, .70, 500, 2600, .09},     // Carpet
			{94, .026, .55, 300, 2600, .0100, .80, 1200, 4500, .07},  // Wood
			{84, .024, .50, 700, 6000, .0055, .70, 2500, 7500, .08},  // Metal
			{80, .022, .55, 300, 4200, .0075, .75, 3000, 9000, .20},  // Glass
			{72, .025, .62, 200, 2400, .0120, .85, 700, 4500, .32}};  // Rubble
		struct Way { double Weight, Sole, SoleShare, Click, Sweep; };
		static constexpr Way Ways[] = {
			{0.45, .150, .85, .28, .060},
			{0.80, .098, .55, 1.0, .030},
			{1.15, .024, .80, .95, .040},
			{1.55, .030, .95, 1.0, .055}};
		Random rng(seed * 131 + static_cast<uint64_t>(ground) * 17 + static_cast<uint64_t>(gait));
		const Floor& f = Floors[static_cast<int>(ground)];
		const Way& w = Ways[static_cast<int>(gait)];
		const bool fast = gait == StepGait::Run || gait == StepGait::Land;
		std::vector<double> wave = Silence(ground == StepGround::Metal || ground == StepGround::Rubble ? 0.62 : fast ? 0.50 : 0.42);
		const double sole = 0.001 + w.Sole * rng.Range(0.85, 1.18), pitch = rng.Range(0.93, 1.07) / std::sqrt(0.6 + 0.4 * w.Weight);
		const double touches[2] = {0.001, sole};
		for (int n = 0; n < 2; ++n)
		{
			const double share = n == 0 ? 1.0 : w.SoleShare, at = touches[n];
			// The slab bends under the weight, and the shoe's edge knocks on it.
			AddThump(wave, at, f.ThumpHz * 2.1 * pitch, f.ThumpHz * pitch, 0.010, f.ThumpFall * (fast ? 1.25 : 1.0), f.Thump * w.Weight * share);
			AddNoise(wave, at, 0.0008, f.ThumpFall * 0.6, 90, 420, 0.75 * f.Thump * w.Weight * share, rng); // small speakers have no bass
			AddNoise(wave, at, n == 0 ? 0.0004 : 0.0015, f.ClickFall * (n == 0 ? 1.0 : 1.5), f.ClickLow, f.ClickHigh * (n == 0 ? 1.0 : 0.7),
				f.Click * w.Click * share, rng);
		}
		// The sole drags a little before it leaves the ground.
		AddNoise(wave, sole + 0.004, w.Sweep * 0.5, w.Sweep, f.GritLow, f.GritHigh, f.Grit * (gait == StepGait::Creep ? 0.7 : 1.0), rng);
		switch (ground)
		{
		case StepGround::Wood: // the board answers with its own tones
			for (const double hz : {148.0, 262.0, 415.0, 690.0})
			{
				AddMode(wave, 0.001, hz * pitch * rng.Range(0.97, 1.03), 9.0 / hz, 42.0 * w.Weight / hz);
				AddMode(wave, sole, hz * pitch * rng.Range(0.97, 1.03), 9.0 / hz, 27.0 * w.Weight / hz);
			}
			if (rng.Chance(0.4))
			{
				AddCreak(wave, sole + 0.03, 0.16, rng.Range(55, 95), rng.Range(380, 640), 0.10, rng);
			}
			break;
		case StepGround::Metal: // an open tread or a plate rings on
			for (const double hz : {176.0, 412.0, 735.0, 1210.0, 1980.0, 3120.0})
			{
				const double tone = hz * rng.Range(0.97, 1.03), ring = 0.20 / (1.0 + hz / 900.0);
				AddMode(wave, 0.001, tone, ring, 0.26 * w.Click * w.Weight / (1.0 + hz / 1500.0));
				AddMode(wave, sole, tone, ring, 0.16 * w.Weight * w.SoleShare / (1.0 + hz / 1500.0));
			}
			break;
		case StepGround::Glass: // splinters break under the heel and again under the sole
			for (int n = 0, count = static_cast<int>(26 * w.Weight) + 8; n < count; ++n)
			{
				const double at = (n % 2 ? sole : 0.001) + rng.Unit() * rng.Unit() * 0.15;
				AddMode(wave, at, rng.Range(2300, 9200), rng.Range(0.002, 0.014), rng.Range(0.04, 0.20));
			}
			break;
		case StepGround::Rubble: // it gives way, and something rolls off
			for (int n = 0, count = static_cast<int>(18 * w.Weight) + 6; n < count; ++n)
			{
				const double at = (n % 2 ? sole : 0.001) + rng.Unit() * rng.Unit() * 0.34, size = rng.Range(0.3, 1.0);
				AddNoise(wave, at, 0.0005, 0.003 + 0.005 * size, 350 / size, 1900 / size, 0.24 * size, rng);
				AddMode(wave, at, rng.Range(500, 900) / size, 0.006, 0.14 * size);
			}
			break;
		default: break;
		}
		// What he wears and carries follows the body, a moment later than the foot.
		AddNoise(wave, sole + 0.01, 0.035, 0.030, 600, 4200, gait == StepGait::Creep ? 0.018 : fast ? 0.075 : 0.032, rng);
		if (fast)
		{
			for (int n = 0, count = 3 + rng.Index(4); n < count; ++n)
			{
				const double at = 0.015 + rng.Unit() * 0.12;
				AddMode(wave, at, rng.Range(1700, 4600), rng.Range(0.003, 0.010), rng.Range(0.03, 0.085)); // sling, buckles
				AddNoise(wave, at, 0.0005, 0.004, 500, 2200, 0.05, rng); // full magazines against each other
			}
		}
		return Finish(wave, StepLevel(ground, gait), 38.0);
	}

	/** How high a computed footfall peaks. */
	static double StepLevel(StepGround ground, StepGait gait)
	{
		static constexpr double Gaits[] = {0.22, 0.50, 0.80, 0.95};
		static constexpr double Loudness[] = {1.0, 0.62, 0.86, 0.92, 1.0, 0.95}; // a carpet swallows most of it
		return Gaits[static_cast<int>(gait)] * Loudness[static_cast<int>(ground)];
	}

	/** The same for recordings, as the ear weighs them (see Loudness): glass and steel stand out, a carpet lies 5 dB below concrete. */
	static double StepLoudness(StepGround ground, StepGait gait)
	{
		static constexpr double Gaits[] = {0.017, 0.038, 0.060, 0.072};
		static constexpr double Floors[] = {1.0, 0.56, 1.15, 1.9, 1.65, 1.7};
		return Gaits[static_cast<int>(gait)] * Floors[static_cast<int>(ground)];
	}

	/** And of a call. On the move and while loading it is only a radio and his kit. */
	static double CallLoudness(Bark bark)
	{
		static constexpr double Calls[] = {0.38, 0.36, 0.15, 0.15, 0.11, 0.38, 0.29, 0.18};
		return Calls[static_cast<int>(bark)];
	}

	/** A boot on concrete with the stairwell behind it. */
	static Clip Step(uint64_t seed, bool running = false)
	{
		const Clip dry = Footstep(StepGround::Concrete, running ? StepGait::Run : StepGait::Walk, seed);
		std::vector<double> wave(dry.begin(), dry.end());
		Stairwell(wave, running ? 0.7 : 0.5, running ? 0.35 : 0.25);
		return Finish(wave, running ? 0.8 : 0.5, 40.0);
	}

	/** One stage of loading: a catch, metal sliding, something heavy arriving. */
	static Clip Handling(WeaponId weapon, GunStage stage, uint64_t seed)
	{
		static constexpr double Sizes[] = {1.0, 1.18, 0.88, 0.70, 1.25}; // heavier parts sound lower
		Random rng(seed * 977 + static_cast<uint64_t>(weapon) * 31 + static_cast<uint64_t>(stage));
		const double size = Sizes[static_cast<int>(weapon)] * rng.Range(0.96, 1.04);
		std::vector<double> wave = Silence(0.34);
		const auto knock = [&](double at, double hz, double gain) { AddKnock(wave, at, hz / size, gain, rng); };
		const auto slide = [&](double at, double seconds, double gain) { AddNoise(wave, at, seconds * 0.6, seconds * 0.35, 900 / size, 5200 / size, gain, rng); };
		double level = 0.6;
		switch (stage)
		{
		case GunStage::MagOut:
			knock(0.001, 2600, 0.35);
			slide(0.012, 0.060, 0.10);
			knock(0.075, 850, 0.45); // hollow: the magazine leaves the well
			level = 0.5;
			break;
		case GunStage::MagIn:
			slide(0.001, 0.050, 0.12);
			knock(0.058, 620, 1.0);
			AddThump(wave, 0.058, 260 / size, 130 / size, 0.010, 0.016, 0.8);
			knock(0.078, 2300, 0.45); // the catch
			level = 0.7;
			break;
		case GunStage::BoltBack:
			slide(0.001, 0.080, 0.20);
			knock(0.085, 1300, 0.8);
			break;
		case GunStage::BoltHome:
			knock(0.001, 1500, 1.0);
			AddThump(wave, 0.001, 380 / size, 170 / size, 0.008, 0.014, 0.7);
			knock(0.013, 2700, 0.40); // it bounces once
			AddMode(wave, 0.002, 3100 / size, 0.045, 0.06); // the spring
			level = 0.75;
			break;
		case GunStage::PumpBack:
			slide(0.001, 0.070, 0.22);
			knock(0.072, 900, 1.0);
			AddThump(wave, 0.072, 300 / size, 140 / size, 0.010, 0.018, 0.7);
			level = 0.8;
			break;
		case GunStage::PumpForward:
			slide(0.001, 0.060, 0.18);
			knock(0.064, 1150, 1.0);
			knock(0.076, 2100, 0.5);
			level = 0.8;
			break;
		case GunStage::ShellIn:
			knock(0.001, 1500, 0.35);
			slide(0.006, 0.070, 0.16);
			knock(0.082, 1900, 0.8); // past the shell stop
			level = 0.5;
			break;
		default:
			knock(0.001, 2500, 0.8);
			level = 0.35;
			break;
		}
		return Finish(wave, level, 70.0);
	}

	/** An empty case on a hard floor. The shorter it is, the higher it rings; a shot shell is plastic. */
	static Clip CaseDrop(WeaponId weapon, uint64_t seed)
	{
		Random rng(seed * 463 + static_cast<uint64_t>(weapon));
		const bool plastic = weapon == WeaponId::M870;
		const double base = plastic ? 780.0 : weapon == WeaponId::M4A1 ? 3700.0 : weapon == WeaponId::AKM ? 3200.0 : 5100.0;
		std::vector<double> wave = Silence(0.62);
		double at = 0.001, gap = rng.Range(0.10, 0.15), loud = 1.0;
		for (int n = 0; n < 7 && at < 0.55; ++n)
		{
			// Lands on its rim, its mouth or its side, so another tone leads each time.
			for (const double part : {1.0, 1.52, 2.09})
			{
				AddMode(wave, at, base * part * rng.Range(0.98, 1.02), plastic ? 0.007 : 0.026 / part, loud * rng.Range(0.2, 0.6));
			}
			AddNoise(wave, at, 0.0002, 0.0015, plastic ? 400 : 2500, plastic ? 3000 : 9500, 0.4 * loud, rng);
			at += gap;
			gap *= rng.Range(0.55, 0.74);
			loud *= rng.Range(0.48, 0.70);
		}
		return Finish(wave, 0.35, 200.0);
	}

	/** A bullet arriving. What it knocks off comes down afterwards. */
	static Clip Impact(ImpactKind kind, uint64_t seed)
	{
		Random rng(seed * 257 + static_cast<uint64_t>(kind));
		std::vector<double> wave = Silence(kind == ImpactKind::Glass || kind == ImpactKind::Metal ? 0.85 : 0.60);
		const auto chips = [&](int count, double low, double high, double fall, double gain)
		{
			for (int n = 0; n < count; ++n)
			{
				AddMode(wave, 0.03 + 0.45 * rng.Unit() * (0.3 + 0.7 * rng.Unit()), rng.Range(low, high), fall, gain * rng.Range(0.3, 1.0));
			}
		};
		constexpr double at = 0.001;
		switch (kind)
		{
		case ImpactKind::Stone:
			AddNoise(wave, at, 0.0002, 0.005, 900, 8500, 1.0, rng);
			AddNoise(wave, at, 0.0010, 0.022, 150, 1500, 0.40, rng);
			AddThump(wave, at, 420, 170, 0.006, 0.014, 0.6);
			AddNoise(wave, 0.015, 0.03, 0.07, 1500, 6000, 0.07, rng); // dust
			chips(12, 1200, 3800, 0.005, 0.10);
			break;
		case ImpactKind::Plaster:
			AddNoise(wave, at, 0.0005, 0.012, 200, 2600, 0.8, rng);
			AddThump(wave, at, 260, 120, 0.010, 0.030, 0.9); // a hollow wall is a drum
			AddNoise(wave, 0.01, 0.04, 0.08, 900, 4000, 0.10, rng);
			break;
		case ImpactKind::Glass:
			AddNoise(wave, at, 0.0002, 0.004, 2000, 10000, 1.0, rng);
			for (int n = 0; n < 60; ++n)
			{
				const double u = rng.Unit();
				AddMode(wave, at + 0.6 * u * u, rng.Range(2400, 10000), rng.Range(0.006, 0.05), 0.22 * (1.1 - u) * rng.Unit());
			}
			break;
		case ImpactKind::Metal:
			AddNoise(wave, at, 0.0002, 0.003, 1500, 9000, 1.0, rng);
			for (const double part : {1.0, 1.58, 2.24, 2.92, 4.15, 5.43})
			{
				AddMode(wave, at, 640 * part * rng.Range(0.93, 1.07), 0.13 / part, 0.45 / std::sqrt(part));
			}
			break;
		case ImpactKind::Wood:
			AddNoise(wave, at, 0.0004, 0.006, 500, 4500, 0.8, rng);
			for (const double hz : {240.0, 470.0, 910.0})
			{
				AddMode(wave, at, hz * rng.Range(0.95, 1.05), 6.0 / hz, 0.6);
			}
			chips(5, 900, 2200, 0.004, 0.08);
			break;
		case ImpactKind::Cloth:
			AddNoise(wave, at, 0.0015, 0.020, 100, 1300, 0.8, rng);
			AddThump(wave, at, 160, 90, 0.010, 0.030, 0.6);
			break;
		default: // a body: heavy and wet, nothing rings
			AddNoise(wave, at, 0.0010, 0.012, 250, 2200, 0.7, rng);
			AddNoise(wave, 0.008, 0.008, 0.030, 500, 1600, 0.20, rng);
			AddThump(wave, at, 210, 85, 0.012, 0.045, 1.0);
			break;
		}
		static constexpr double Levels[] = {0.8, 0.6, 0.75, 0.8, 0.65, 0.4, 0.6};
		return Finish(wave, Levels[static_cast<int>(kind)], 60.0);
	}

	/** A bullet that misses the ear. Faster than sound it drags a shock wave that arrives as a whip crack. */
	static Clip Pass(bool supersonic, uint64_t seed)
	{
		Random rng(seed * 89 + (supersonic ? 1 : 0));
		std::vector<double> wave = Silence(0.40);
		if (supersonic)
		{
			// The shock's own shape: up at once, straight down through normal, back at once. A fifth of a millisecond.
			const size_t first = static_cast<size_t>(0.0008 * Rate), length = static_cast<size_t>(0.00025 * Rate);
			for (size_t i = 0; i <= length; ++i)
			{
				wave[first + i] += 1.0 - 2.0 * static_cast<double>(i) / static_cast<double>(length);
			}
			AddNoise(wave, 0.0009, 0.0002, 0.0022, 1800, 10000, 0.5, rng);
			AddNoise(wave, 0.004, 0.002, 0.016, 500, 5000, 0.12, rng); // the floor and the next wall send it back
		}
		// The air closing behind it, falling in pitch as it goes away.
		double phase = 0.0;
		Filter band;
		const double top = supersonic ? 3600.0 : 2300.0, passes = supersonic ? 0.012 : 0.070;
		for (size_t i = 0; i < wave.size(); ++i)
		{
			const double t = static_cast<double>(i) / Rate, gone = std::max(t - passes, 0.0);
			const double loud = t < passes ? t / passes : std::exp(-gone / 0.055);
			const double hz = top * (0.42 + 0.58 / (1.0 + gone * 28.0));
			phase += 2.0 * Pi * hz * 0.5 / Rate;
			wave[i] += (supersonic ? 0.16 : 0.9) * loud * (band.Band(Hiss(rng), hz, 0.35) + 0.08 * std::sin(phase));
		}
		return Finish(wave, supersonic ? 0.85 : 0.4, 150.0);
	}

	/** A deformed bullet tumbling away from a glancing hit. */
	static Clip Ricochet(uint64_t seed)
	{
		Random rng(seed);
		std::vector<double> wave = Silence(0.75);
		AddNoise(wave, 0.001, 0.0002, 0.004, 1200, 9000, 0.9, rng);
		const double top = rng.Range(2300, 3300), spin = rng.Range(38, 70);
		double phase = 0.0;
		Filter band;
		for (size_t i = 0; i < wave.size(); ++i)
		{
			const double t = static_cast<double>(i) / Rate, hz = top * (0.36 + 0.64 * std::exp(-t * 4.2));
			phase += 2.0 * Pi * hz * (1.0 + 0.018 * std::sin(2.0 * Pi * spin * t)) / Rate;
			const double loud = std::min(t * 60.0, 1.0) * std::exp(-t * 6.5) * (0.72 + 0.28 * std::sin(2.0 * Pi * spin * t));
			wave[i] += loud * (0.26 * std::sin(phase) + 0.07 * std::sin(2.0 * phase) + 0.6 * band.Band(Hiss(rng), hz, 0.18));
		}
		return Finish(wave, 0.55, 150.0);
	}

	/** Air through an open mouth. Effort from 0 to 1 makes it shorter, brighter and rougher. */
	static Clip Breath(bool in, double effort, uint64_t seed)
	{
		Random rng(seed * 53 + (in ? 1 : 0));
		const double seconds = Lerp(in ? 0.85 : 1.0, in ? 0.38 : 0.46, effort) * rng.Range(0.95, 1.05);
		std::vector<double> wave = Silence(seconds + 0.06);
		Filter mouth, throat;
		Slow roughness(0.004);
		for (size_t i = 0; i < wave.size(); ++i)
		{
			const double u = std::min(static_cast<double>(i) / Rate / seconds, 1.0);
			// In: swells and stops. Out: pushed, then it runs dry.
			const double loud = in ? std::pow(std::sin(Pi * std::pow(u, 1.35)), 1.3) : std::pow(std::sin(Pi * std::pow(u, 0.55)), 1.5);
			const double air = Hiss(rng), rough = roughness.Noise(rng);
			const double flutter = 1.0 + 5.0 * effort * rough;
			wave[i] = loud * flutter * (mouth.Band(air, (in ? 1500.0 : 1050.0) + 260.0 * effort + (in ? 500.0 : -250.0) * u, 0.55)
				+ 0.7 * throat.Band(air, in ? 620.0 : 480.0, 0.5));
		}
		return Finish(wave, Lerp(0.35, 0.7, effort), 160.0);
	}

	/** One beat, heard from inside: two valves close. */
	static Clip Heartbeat()
	{
		Random rng(11);
		std::vector<double> wave = Silence(0.52);
		AddThump(wave, 0.004, 82, 52, 0.020, 0.040, 1.0);
		AddNoise(wave, 0.004, 0.010, 0.030, 60, 190, 0.5, rng);
		AddThump(wave, 0.27, 98, 66, 0.015, 0.028, 0.62);
		AddNoise(wave, 0.27, 0.008, 0.022, 70, 230, 0.35, rng);
		return Finish(wave, 0.7, 30.0);
	}

	/** How somebody uses his voice. Pitches against his own, times in seconds. */
	struct Manner
	{
		int Least, Most;           // syllables
		double Short, Long, Gap;   // the last one is the long one
		double First, Last, Drop;  // pitch at the start, on the last syllable, and how far that falls as the air runs out
		double Air, Rough;
		double Level;
	};
	static const Manner& MannerOf(Bark bark)
	{
		static constexpr Manner Manners[] = {
			{2, 2, 0.11, 0.30, 0.045, 1.05, 1.36, 0.16, 0.045, 0.9, 0.90},  // Contact: short, up, loud
			{2, 2, 0.12, 0.24, 0.050, 1.18, 1.10, 0.28, 0.045, 0.7, 0.85},  // Order: a sentence with a full stop
			{1, 2, 0.12, 0.24, 0.060, 0.92, 1.02, 0.22, 0.050, 0.7, 0.80},  // Moving
			{2, 2, 0.10, 0.20, 0.035, 1.05, 1.10, 0.20, 0.050, 0.8, 0.80},  // Reloading: in a hurry
			{1, 1, 0.16, 0.34, 0.080, 0.66, 0.84, -0.10, 0.030, 0.2, 0.45}, // Doubt: half to himself, and the tone goes up
			{2, 2, 0.13, 0.34, 0.050, 1.10, 1.42, 0.30, 0.060, 1.0, 0.90},  // ManDown
			{1, 1, 0.20, 0.34, 0.000, 1.40, 1.50, 0.50, 0.120, 1.5, 0.95},  // Hurt: one cry
			{1, 1, 0.30, 0.50, 0.000, 0.92, 0.88, 0.62, 0.300, 1.6, 0.60}}; // Dying: the air leaves him
		return Manners[static_cast<int>(bark)];
	}

	/** Pushes away the bare throat: what is left of a voice after the cloth and filter of a mask. */
	static void Masked(std::vector<double>& wave)
	{
		Filter mouth, chest;
		for (double& v : wave)
		{
			v = std::tanh(1.6 * (mouth.Band(v, 1500.0, 1.7) + 0.85 * chest.Band(v, 620.0, 0.9)));
		}
	}

	static Clip Shout(uint64_t seed) { return Voice(Bark::Order, seed); }

	/** A man of the crew: a voice and what he feels, but no words anybody could make out. */
	static Clip Voice(Bark bark, uint64_t seed)
	{
		Random rng(seed * 7919 + static_cast<uint64_t>(bark));
		const Manner& how = MannerOf(bark);
		const bool wounded = bark == Bark::Hurt || bark == Bark::Dying;
		// Open mouth, so the first formants lie higher than in calm speech.
		static constexpr double Vowels[5][3] = {{780, 1220, 2550}, {620, 1750, 2500}, {470, 1950, 2600}, {640, 960, 2450}, {500, 1080, 2350}};
		static constexpr double Loci[3] = {850, 1700, 2100}; // where the second formant starts after b, d and g
		struct Syllable { double Start, Length, Pitch, Stress; int Vowel; double Locus; };
		std::vector<Syllable> words;
		const double voice = rng.Range(170, 215); // a man's voice goes up by half when he shouts
		const int count = how.Least + rng.Index(how.Most - how.Least + 1);
		double end = 0.03;
		for (int n = 0; n < count; ++n)
		{
			const bool last = n + 1 == count;
			// The last syllable is the one he leans on.
			const double length = (last ? how.Long : how.Short) * rng.Range(0.88, 1.2);
			const double pitch = (count > 1 ? Lerp(how.First, how.Last, static_cast<double>(n) / (count - 1)) : how.Last) * rng.Range(0.95, 1.06);
			words.push_back({end, length, voice * pitch, last ? 1.0 : rng.Range(0.6, 0.85), wounded ? 3 * rng.Index(2) : rng.Index(5), Loci[rng.Index(3)]});
			end += length + (last ? 0.0 : how.Gap * rng.Range(0.8, 1.6));
		}
		double phase = 0.0, flow = 0.0, drift = 0.0, cycle = 1.0;
		Slow lips(0.5);
		bool odd = false;
		double tract[4][2] = {};
		double formants[4] = {600, 1300, 2500, 3500};
		std::vector<double> wave = Sample(std::min(end + 0.10, 0.69), [&](double t)
		{
			double loud = 0.0, breath = 0.0, pitch = voice;
			for (const Syllable& w : words)
			{
				const double in = t - w.Start, u = in / w.Length;
				if (u < 0.0 || u >= 1.0)
				{
					continue;
				}
				loud = w.Stress * std::min(in * 45.0, 1.0) * std::min((w.Length - in) * (wounded ? 5.0 : 16.0), 1.0);
				breath = 0.5 * w.Stress * std::exp(-in * 90.0);
				// Up quickly, then down as the air runs out.
				pitch = w.Pitch * (0.86 + 0.14 * std::min(u * 4.0, 1.0) - 1.4 * how.Drop * std::max(u - 0.3, 0.0));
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
				drift = 0.7 * drift + how.Rough * rng.Range(-0.020, 0.020);
				cycle = rng.Range(1.0 - 0.16 * how.Rough, 1.0) * (odd ? 1.0 - 0.18 * how.Rough : 1.0);
			}
			// The vocal cords let the air through slowly and shut at once.
			const double before = flow;
			flow = cycle * (phase < 0.42 ? 0.5 - 0.5 * std::cos(Pi * phase / 0.42) : phase < 0.50 ? std::cos(0.5 * Pi * (phase - 0.42) / 0.08) : 0.0);
			const double air = Hiss(rng), burst = lips.Follow(air);
			double v = ((flow - before) * (Rate / 24000.0) + how.Air * air * (0.25 + flow)) * loud + 0.10 * burst * breath;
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
		Slow muffled(0.6), softer(0.6);
		for (double& v : wave)
		{
			v = softer.Follow(muffled.Follow(std::tanh(2.2 * v / peak)));
		}
		Masked(wave);
		return Finish(wave, how.Level, 110.0); // the room comes from the player of the sound
	}

	/** A man in armour going down: knees, trunk, then everything he carries. */
	static Clip BodyFall(uint64_t seed)
	{
		Random rng(seed * 313);
		std::vector<double> wave = Silence(0.95);
		double at = 0.002, weight = 0.55;
		for (int n = 0; n < 3; ++n)
		{
			AddThump(wave, at, 150, 58, 0.014, 0.045, weight);
			AddNoise(wave, at, 0.0015, 0.030, 90, 700, 0.8 * weight, rng);
			AddNoise(wave, at, 0.0010, 0.016, 500, 3200, 0.30 * weight, rng);
			for (int part = 0; part < 4; ++part)
			{
				AddKnock(wave, at + rng.Range(0.0, 0.07), rng.Range(900, 2600), 0.13 * weight * rng.Unit(), rng); // plates, magazines
			}
			at += rng.Range(0.09, 0.19);
			weight = n == 0 ? 1.0 : 0.45;
		}
		AddNoise(wave, 0.05, 0.10, 0.12, 700, 3600, 0.10, rng); // cloth
		return Finish(wave, 0.85, 40.0);
	}

	/** A gun nobody holds any more: it lands on the stock or the muzzle and then lies down. */
	static Clip GunDrop(WeaponId weapon, uint64_t seed)
	{
		Random rng(seed * 577 + static_cast<uint64_t>(weapon));
		const double size = weapon == WeaponId::Glock17 ? 0.6 : 1.1;
		std::vector<double> wave = Silence(0.75);
		double at = 0.001, loud = 1.0;
		for (int n = 0; n < 4; ++n)
		{
			AddKnock(wave, at, rng.Range(620, 1050) / size, 0.9 * loud, rng);
			AddThump(wave, at, 240 / size, 120 / size, 0.010, 0.018, 0.7 * loud);
			AddMode(wave, at, rng.Range(1700, 2600) / size, 0.05, 0.10 * loud); // the barrel rings
			at += rng.Range(0.05, 0.13) * size;
			loud *= rng.Range(0.42, 0.65);
		}
		return Finish(wave, 0.7, 60.0);
	}

	/** The barrel laid against an edge: one dull knock and a little scrape. */
	static Clip GunTouch(WeaponId weapon, uint64_t seed)
	{
		Random rng(seed * 733 + static_cast<uint64_t>(weapon));
		const double size = weapon == WeaponId::Glock17 ? 0.7 : 1.0;
		std::vector<double> wave = Silence(0.22);
		AddKnock(wave, 0.002, rng.Range(700, 950) / size, 0.6, rng);
		AddThump(wave, 0.002, 260, 140, 0.008, 0.014, 0.6);
		AddNoise(wave, 0.012, 0.015, 0.030, 900, 4200, 0.16, rng);
		return Finish(wave, 0.6, 80.0);
	}

	/** One turn of a bandage: torn off, then pulled tight. */
	static Clip Bandage(uint64_t seed)
	{
		Random rng(seed * 641);
		std::vector<double> wave = Silence(0.85);
		for (double at = 0.01; at < 0.24; at += rng.Range(0.002, 0.007)) // threads give one by one
		{
			AddNoise(wave, at, 0.0002, 0.0012, 1800, 9000, 0.45 * std::sin(Pi * at / 0.25) * rng.Range(0.4, 1.0), rng);
		}
		AddNoise(wave, 0.30, 0.10, 0.09, 900, 5200, 0.30, rng);
		AddNoise(wave, 0.56, 0.03, 0.05, 500, 3000, 0.34, rng);
		return Finish(wave, 0.4, 150.0);
	}

	/** Two sides shooting at each other some streets away. */
	static Clip FarFight(uint64_t seed)
	{
		Random rng(seed * 137);
		std::vector<double> wave = Silence(8.0);
		static constexpr double Rates[2] = {0.086, 0.100}; // one kind of rifle answers the other
		double at = 0.05;
		for (int burst = 0; at < 5.2; ++burst)
		{
			const int side = burst % 2;
			const Clip shot = FarShot(VoiceOf(side ? WeaponId::AKM : WeaponId::M4A1), seed + static_cast<uint64_t>(burst));
			const double loud = side ? rng.Range(0.7, 1.0) : rng.Range(0.35, 0.6);
			for (int n = 0, rounds = 2 + rng.Index(5); n < rounds; ++n)
			{
				const size_t start = static_cast<size_t>(at * Rate);
				for (size_t i = 0; i < shot.size() && start + i < wave.size(); ++i)
				{
					wave[start + i] += loud * shot[i] / 32000.0;
				}
				at += Rates[side] * rng.Range(0.96, 1.05);
			}
			at += rng.Range(0.25, 1.3);
		}
		Slow far(0.35);
		for (double& v : wave)
		{
			v = far.Follow(v);
		}
		return Finish(wave, 0.6, 35.0);
	}

	/** A helicopter crossing over the towers: the blades beat the air, and the beat gets dull as it leaves. */
	static Clip Helicopter(uint64_t seed)
	{
		Random rng(seed * 211);
		constexpr double seconds = 16.0;
		const double beat = rng.Range(10.6, 12.4);
		double turn = 0.0, whine = 0.0;
		Filter air, wash;
		std::vector<double> wave = Sample(seconds, [&](double t)
		{
			const double near = std::exp(-Sq((t - 0.45 * seconds) / 3.6)), pitch = 1.0 + 0.05 * std::tanh((0.45 * seconds - t) / 2.0);
			turn += beat * pitch / Rate;
			whine += 2.0 * Pi * 620.0 * pitch / Rate;
			const double u = turn - std::floor(turn), slap = std::exp(-u * 9.0) * std::min(u * 60.0, 1.0);
			const double noise = Hiss(rng);
			return near * (slap * (1.1 * air.Band(noise, 110.0 + 160.0 * near, 1.0) + 0.55 * std::sin(2.0 * Pi * 5.0 * u)) + 0.12 * wash.Band(noise, 700.0, 1.2)
				+ 0.02 * near * std::sin(whine));
		});
		return Finish(wave, 0.6, 30.0);
	}

	/** A building or a fuel tank goes up streets away. It arrives as pressure, and then it rains for a while. */
	static Clip Blast(uint64_t seed)
	{
		Random rng(seed * 401);
		std::vector<double> wave = Silence(5.0);
		AddThump(wave, 0.004, 95, 27, 0.10, 0.55, 1.0);
		AddNoise(wave, 0.004, 0.006, 0.16, 40, 700, 0.9, rng);
		AddNoise(wave, 0.05, 0.25, 0.95, 30, 220, 0.8, rng);
		for (double at = 0.35, loud = 0.4; at < 2.8; at += rng.Range(0.2, 0.6), loud *= 0.72)
		{
			AddNoise(wave, at, 0.05, 0.22, 40, std::max(500.0 - 130.0 * at, 120.0), loud, rng);
		}
		return Finish(wave, 0.9, 20.0);
	}

	/** Everything that burns down there, heard from above: a low roar without any single flame in it. Joins up with its own start. */
	static Clip CityRoar()
	{
		Random rng(33);
		constexpr double seconds = 14.0, seam = 2.0;
		Filter deep, middle;
		return Loop(Sample(seconds + seam, [&](double t)
		{
			const double u = 2.0 * Pi * t / seconds, breath = 0.7 + 0.2 * std::sin(u + 1.0) + 0.1 * std::sin(4.0 * u);
			const double noise = Hiss(rng);
			return breath * deep.Band(noise, 75.0, 1.3) + 0.35 * (1.6 - breath) * middle.Band(noise, 290.0, 1.4);
		}), seam, 0.5, 30.0);
	}

	/** Steel and concrete giving way slowly. */
	static Clip Groan(uint64_t seed)
	{
		Random rng(seed);
		const double base = rng.Range(38.0, 60.0);
		double phase = 0.0;
		Slow rumble(0.03);
		return Render(4.0, 0.6, [&](double t)
		{
			phase += 2.0 * Pi * base * (1.0 + 0.25 * std::sin(t * 1.9) + 0.06 * std::sin(t * 7.0)) / Rate;
			const double low = rumble.Noise(rng);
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
		Slow hiss(0.5);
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
			const double off = std::fmod(beats + 0.5, 1.0) * beat;
			return v + 0.10 * (raw - hiss.Follow(raw)) * std::exp(-off * 60.0);
		});
	}

	/** A siren streets away whose battery is giving up. */
	static Clip Siren(uint64_t seed)
	{
		Random rng(seed);
		constexpr double seconds = 15.0;
		const double period = rng.Range(3.6, 5.2), dies = rng.Range(8.5, 10.5);
		double phase = 0.0, sweep = 0.0;
		Slow air(0.0002);
		std::vector<double> wave = Sample(seconds, [&](double t)
		{
			const double power = 1.0 - 0.72 * Ramp(t, dies, seconds - 0.4);
			sweep += power / period / Rate;
			phase += 2.0 * Pi * (560.0 + 390.0 * (0.5 - 0.5 * std::cos(2.0 * Pi * sweep))) * (0.45 + 0.55 * power) / Rate;
			const double wind = air.Noise(rng); // the air between carries it now better, now worse
			const double loud = std::min(t * 0.5, 1.0) * power * Clamp(1.0 + 45.0 * wind, 0.35, 1.5);
			return loud * (std::sin(phase) + 0.22 * std::sin(2.0 * phase));
		});
		Stairwell(wave, 1.8, 0.35);
		return Finish(wave, 0.5, 200.0);
	}

	/** A parked car that will not stop complaining, and then does. */
	static Clip CarAlarm(uint64_t seed)
	{
		Random rng(seed);
		const double low = rng.Range(780, 860), beat = 0.42;
		const int beeps = 16 + rng.Index(5);
		double phase = 0.0;
		std::vector<double> wave = Sample(beeps * beat + 0.7, [&](double t)
		{
			const int n = static_cast<int>(t / beat);
			const double in = t - n * beat, weak = 1.0 - 0.5 * Ramp(static_cast<double>(n), beeps - 6.0, static_cast<double>(beeps));
			phase += 2.0 * Pi * low * (n % 2 ? 1.26 : 1.0) * (0.86 + 0.14 * weak) / Rate;
			const double loud = n < beeps ? weak * std::min(in * 200.0, 1.0) * Clamp((0.24 - in) * 120.0, 0.0, 1.0) : 0.0;
			return loud * (std::sin(phase) + 0.33 * std::sin(3.0 * phase) + 0.12 * std::sin(5.0 * phase));
		});
		Stairwell(wave, 1.4, 0.30);
		return Finish(wave, 0.5, 200.0);
	}

	/** Steel under load that sticks and slips. */
	static Clip Creak(uint64_t seed)
	{
		Random rng(seed);
		std::vector<double> wave = Silence(3.0);
		double at = 0.05;
		for (int n = 0, count = 1 + rng.Index(3); n < count && at < 1.9; ++n)
		{
			const double length = rng.Range(0.35, 1.0);
			AddCreak(wave, at, length, rng.Range(16, 42), rng.Range(170, 420), rng.Range(0.6, 1.0), rng);
			at += length + rng.Range(0.1, 0.5);
		}
		Stairwell(wave, 1.8, 0.4);
		return Finish(wave, 0.55, 60.0);
	}

	/** Plaster and stones that come loose somewhere. */
	static Clip Debris(uint64_t seed)
	{
		Random rng(seed);
		std::vector<double> wave = Silence(2.6);
		for (int n = 0; n < 46; ++n)
		{
			const double at = 0.02 + 1.9 * rng.Unit() * rng.Unit(), size = rng.Range(0.25, 1.0);
			AddNoise(wave, at, 0.0006, 0.004 + 0.010 * size, 260 / size, 1500 / size, 0.5 * size * size, rng);
			AddMode(wave, at, rng.Range(420, 900) / size, 0.007, 0.25 * size);
		}
		AddNoise(wave, 0.05, 0.25, 0.5, 900, 4000, 0.03, rng);
		Stairwell(wave, 1.1, 0.3);
		return Finish(wave, 0.5, 80.0);
	}

	/** Air drawn past a torn wall high above the street. Joins up with its own start. */
	static Clip Wind()
	{
		Random rng(21);
		constexpr double seconds = 12.0, seam = 1.5;
		Filter low, whistle;
		return Loop(Sample(seconds + seam, [&](double t)
		{
			const double turn = 2.0 * Pi * t / seconds; // whole turns only, so the gusts meet at the seam
			const double gust = 0.55 + 0.25 * std::sin(turn + 0.6) + 0.20 * std::sin(3.0 * turn);
			const double air = Hiss(rng);
			return gust * low.Band(air, 170.0 + 260.0 * gust, 0.9) + 0.10 * gust * gust * whistle.Band(air, 620.0 + 380.0 * gust, 0.10);
		}), seam, 0.5, 45.0);
	}

	static Clip FireLoop()
	{
		Random rng(22);
		constexpr double seconds = 8.0, seam = 0.8;
		Filter roar;
		Slow draught(0.0008);
		std::vector<double> wave = Sample(seconds + seam, [&](double)
		{
			return (0.5 + 9.0 * std::fabs(draught.Noise(rng))) * roar.Band(Hiss(rng), 190.0, 1.1) * 0.55;
		});
		for (double at = 0.05; at < seconds + seam - 0.1; at += -std::log(1.0 - 0.999 * rng.Unit()) * 0.075)
		{
			// Mostly ticks, now and then a knot bursts.
			const double size = std::pow(rng.Unit(), 5.0);
			AddNoise(wave, at, 0.0002, 0.0012 + 0.006 * size, 900 - 600 * size, 8000 - 3500 * size, 0.10 + 1.1 * size, rng);
		}
		return Loop(std::move(wave), seam, 0.6, 50.0);
	}

	/** An old tube and its ballast: twice the mains and what rattles along with it. */
	static Clip Hum()
	{
		return Render(2.0, 0.4, [](double t)
		{
			double v = 0.0;
			static constexpr double Parts[] = {1.0, 0.5, 0.36, 0.22, 0.20, 0.12, 0.10, 0.08};
			for (int n = 0; n < 8; ++n)
			{
				v += Parts[n] * std::sin(2.0 * Pi * 100.0 * (n + 1) * t + n * n);
			}
			return v * (1.0 + 0.10 * std::sin(2.0 * Pi * 1.5 * t));
		});
	}

	/** The ringing that a shot in a small room leaves behind. Joins up with its own start. */
	static Clip Tinnitus()
	{
		return Render(2.0, 0.3, [](double t)
		{
			return (std::sin(2.0 * Pi * 5210.0 * t) + 0.6 * std::sin(2.0 * Pi * 6127.0 * t)) * (1.0 + 0.2 * std::sin(2.0 * Pi * 1.5 * t));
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

	static double Sq(double v) { return v * v; }

	/** White noise of the same loudness per tone at any sample rate. */
	static double Hiss(Random& rng) { return rng.Range(-1, 1) * std::sqrt(Rate / 24000.0); }

	/** Follows its input by a share of the way at every 24000th of a second. */
	struct Slow
	{
		double Share, Up, Value = 0.0;

		explicit Slow(double share) : Share(1.0 - std::pow(1.0 - share, 24000.0 / Rate)), Up(std::sqrt(share / (2.0 - share) * (2.0 - Share) / Share)) {}
		double Follow(double to) { return Value += (to - Value) * Share; }
		/** Slow noise, as strong as it was meant to be. */
		double Noise(Random& rng) { return Up * Follow(rng.Range(-1, 1)); }
	};

	/** Low and band pass in one, steady while its frequency moves. */
	struct Filter
	{
		double S1 = 0.0, S2 = 0.0, LastHz = -1.0, G = 0.0;

		/** The band around hz. Width 1 is about an octave and a half, 0.1 a whistle. Its middle passes unchanged. */
		double Band(double in, double hz, double width)
		{
			if (std::fabs(hz - LastHz) > 0.002 * hz)
			{
				LastHz = hz;
				G = std::tan(Pi * std::min(hz, Rate * 0.45) / Rate);
			}
			const double k = width, high = (in - (G + k) * S1 - S2) / (1.0 + G * (G + k));
			const double band = G * high + S1;
			S1 = band + G * high;
			const double low = G * band + S2;
			S2 = low + G * band;
			return k * band;
		}
	};

	static std::vector<double> Silence(double seconds) { return std::vector<double>(static_cast<size_t>(seconds * Rate), 0.0); }

	/** A burst of noise between two tones: up within the attack, then down to 1/e within each fall. */
	static void AddNoise(std::vector<double>& wave, double at, double attack, double fall, double lowHz, double highHz, double gain, Random& rng)
	{
		const size_t start = static_cast<size_t>(at * Rate);
		const double top = std::min(highHz, 0.45 * Rate);
		const double a = 1.0 - std::exp(-2.0 * Pi * top / Rate), b = 1.0 - std::exp(-2.0 * Pi * lowHz / Rate);
		// A narrow band holds less of the noise, so it is made up for: the gain means about the same everywhere.
		const double level = 1.6 * gain / std::sqrt(std::max(top - lowHz, 50.0) / (0.5 * Rate));
		const double rise = 1.0 / std::max(attack * Rate, 1.0), keep = std::exp(-1.0 / (fall * Rate));
		double x = 0.0, y = 0.0, z = 0.0, up = 0.0, loud = 1.0;
		for (size_t i = start; i < wave.size() && loud > 1e-4; ++i)
		{
			x += (rng.Range(-1, 1) - x) * a;
			y += (x - y) * a;
			z += (y - z) * b;
			if (up < 1.0)
			{
				up = std::min(up + rise, 1.0);
			}
			else
			{
				loud *= keep;
			}
			wave[i] += level * up * loud * (y - z);
		}
	}

	/** One tone of something that was struck. */
	static void AddMode(std::vector<double>& wave, double at, double hz, double fall, double gain)
	{
		if (hz > 0.46 * Rate)
		{
			return;
		}
		const double turn = 2.0 * Pi * hz / Rate, keep = std::exp(-1.0 / (fall * Rate));
		const double b = 2.0 * keep * std::cos(turn), c = keep * keep;
		const size_t start = static_cast<size_t>(at * Rate), end = std::min(wave.size(), start + static_cast<size_t>(9.0 * fall * Rate) + 1);
		double last = 0.0, now = gain * keep * std::sin(turn);
		for (size_t i = start; i < end; ++i)
		{
			wave[i] += last;
			const double next = b * now - c * last;
			last = now;
			now = next;
		}
	}

	/** A tone that drops while it fades: a weight on a floor, a blast in the chest. */
	static void AddThump(std::vector<double>& wave, double at, double fromHz, double toHz, double drop, double fall, double gain)
	{
		const double keep = std::exp(-1.0 / (fall * Rate)), settle = std::exp(-1.0 / (drop * Rate));
		double loud = gain, extra = fromHz - toHz, phase = 0.0;
		for (size_t i = static_cast<size_t>(at * Rate); i < wave.size() && loud > 1e-4 * gain; ++i)
		{
			wave[i] += loud * std::sin(phase);
			phase += 2.0 * Pi * (toHz + extra) / Rate;
			extra *= settle;
			loud *= keep;
		}
	}

	/** The pressure of an explosion: there at once, below normal soon after, then back. */
	static void AddBlast(std::vector<double>& wave, double at, double positive, double gain)
	{
		const size_t start = static_cast<size_t>(at * Rate), end = std::min(wave.size(), start + static_cast<size_t>(9.0 * positive * Rate));
		for (size_t i = start; i < end; ++i)
		{
			const double u = static_cast<double>(i - start) / Rate / positive;
			wave[i] += gain * (1.0 - u) * std::exp(-u);
		}
	}

	/** The weight of a shot: what the chest feels, for a tenth of a second. */
	static void AddPush(std::vector<double>& wave, double at, const GunVoice& gun, double gain, Random& rng)
	{
		const double share = gain * rng.Range(0.92, 1.08);
		AddThump(wave, at + 0.001, gun.SubHz * 2.0, gun.SubHz, 0.022, 0.040 + gun.BodyFall * 0.6, 0.85 * gun.Sub * share);
		AddThump(wave, at + 0.001, gun.BodyHz * 1.8, gun.BodyHz, 0.020, 0.048, 0.42 * gun.Push * share);
		AddNoise(wave, at, 0.004, 0.050, 90, 260, 0.34 * gun.Push * share, rng);
	}

	/** The bolt arrives at the back and at the front. */
	static void AddAction(std::vector<double>& wave, const GunVoice& gun, double wobble, Random& rng)
	{
		for (int n = 0; n < 2 && gun.Action > 0.0; ++n)
		{
			AddKnock(wave, gun.ActionAt[n] * wobble, gun.ActionHz * (n ? 1.12 : 1.0), gun.Action * (n ? 1.0 : 0.7), rng);
		}
	}

	/** Metal or plastic meeting metal. */
	static void AddKnock(std::vector<double>& wave, double at, double hz, double gain, Random& rng)
	{
		for (const double part : {1.0, 1.59, 2.71, 4.13})
		{
			AddMode(wave, at, hz * part * rng.Range(0.96, 1.04), 0.011 / std::sqrt(part), 0.55 * gain / part);
		}
		AddNoise(wave, at, 0.0002, 0.0022, hz, 9500, 0.8 * gain, rng);
	}

	/** Two parts under load that stick and slip: a train of small knocks on a body with its own tones. */
	static void AddCreak(std::vector<double>& wave, double at, double seconds, double slipsHz, double bodyHz, double gain, Random& rng)
	{
		for (double t = 0.0; t < seconds;)
		{
			const double u = t / seconds, loud = gain * std::sin(Pi * u) * rng.Range(0.6, 1.0);
			for (const double part : {1.0, 1.83, 3.1, 4.7})
			{
				AddMode(wave, at + t, bodyHz * part * (1.0 + 0.10 * u), 0.022 / std::sqrt(part), 0.4 * loud / part);
			}
			t += rng.Range(0.8, 1.25) / (slipsHz * (0.7 + 0.8 * std::sin(Pi * u)));
		}
	}

	/** Fades the surplus at the end into the start, so that the clip can follow itself without a seam. */
	static Clip Loop(std::vector<double> wave, double seam, double level, double lowestHz)
	{
		const double follow = 1.0 - std::exp(-2.0 * Pi * lowestHz / Rate);
		double low = 0.0;
		for (double& v : wave)
		{
			low += (v - low) * follow;
			v -= low;
		}
		const size_t lap = static_cast<size_t>(seam * Rate), length = wave.size() - lap;
		for (size_t i = 0; i < lap; ++i)
		{
			const double u = 0.5 * Pi * static_cast<double>(i) / static_cast<double>(lap);
			wave[i] = wave[i] * std::sin(u) + wave[length + i] * std::cos(u);
		}
		wave.resize(length);
		return Scale(wave, level);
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
		static constexpr int Paths[4] = {773, 1087, 1409, 1811}; // samples between two walls, without a common factor
		std::vector<double> echo(wave.size(), 0.0);
		for (const int path : Paths)
		{
			const size_t delay = static_cast<size_t>(path);
			const double keep = std::pow(10.0, -3.0 * path / Rate / seconds);
			std::vector<double> line(wave.size(), 0.0);
			Slow soft(0.45);
			for (size_t i = delay; i < wave.size(); ++i)
			{
				line[i] = soft.Follow(wave[i - delay] + keep * line[i - delay]);
				echo[i] += line[i];
			}
		}
		// Smears the single echoes into one tail.
		for (const size_t delay : {size_t{257}, size_t{89}})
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

/** Every sound of the game. Plan hands out the work, which may be done in any order and side by side. */
struct SoundBank
{
	static constexpr int Guns = static_cast<int>(WeaponId::Count), Stages = static_cast<int>(GunStage::Count), Rooms = static_cast<int>(RoomKind::Count);
	static constexpr int Grounds = static_cast<int>(StepGround::Count), Gaits = static_cast<int>(StepGait::Count), Impacts = static_cast<int>(ImpactKind::Count);
	static constexpr int StepKinds = 5, ShotKinds = 5, TailKinds = 3, Barks = static_cast<int>(Bark::Count), ImpactKinds = 3, BreathKinds = 2, Efforts = 3;
	using Clips = std::vector<Synth::Clip>;

	static constexpr int Men = 4; // with voices of their own

	// From Content/Sounds, see Load. What is missing there is computed.
	Clips Recorded[Guns], RecordedSteps[Grounds][Gaits], RecordedVoices[Men][Barks], RecordedStrains;
	Clips Shots[Guns], FarShots[Guns], DistantShots[Guns], GunDrops[Guns], GunTouches[Guns], Handling[Guns], Cases[Guns]; // Handling by stage, and empty where a gun has no such part
	Clips Steps[Grounds][Gaits], ShotTails[Rooms], StepTails[Rooms], Hits[Impacts];
	Clips Cracks, Whizzes, Ricochets, Groans, Creaks, Debris, Sirens, Alarms, BodyFalls, Bandages, Fights, Helicopters, Blasts;
	Clips Voices[Men][Barks];
	Clips Slips, Snaps; // a sole slipping on a slope, and a slab that gives a little under a boot. Empty without recordings
	Clips LiftPulls, LiftStops;
	Clips Breaths[2][Efforts]; // in, out
	Synth::Clip Thud, Ringing, Music, Heart, Wind, Fire, City, Hum, Tinnitus;

	/** Takes in all recordings, before Plan. Read gives back a file of Content/Sounds by its name without the ending, or an empty clip. */
	template <typename Read>
	int Load(Read&& read)
	{
		static constexpr const char* GunNames[] = {"M4A1", "AKM", "MP5A3", "Glock17", "M870"};
		static constexpr const char* GroundNames[] = {"Concrete", "Carpet", "Wood", "Metal", "Glass", "Rubble"};
		static constexpr const char* GaitNames[] = {"Creep", "Walk", "Run", "Land"};
		static constexpr const char* BarkNames[] = {"Contact", "Order", "Moving", "Reloading", "Doubt", "ManDown", "Hurt", "Dying"};
		static_assert(std::size(GunNames) == Guns && std::size(GroundNames) == Grounds && std::size(GaitNames) == Gaits && std::size(BarkNames) == Barks);
		int count = 0;
		const auto takes = [&](Clips& to, const std::string& name)
		{
			to.clear();
			for (int take = 1; take <= 9; ++take)
			{
				Synth::Clip clip = read(name + "_" + std::to_string(take));
				if (clip.empty())
				{
					break;
				}
				to.push_back(std::move(clip));
				++count;
			}
		};
		for (int gun = 0; gun < Guns; ++gun)
		{
			takes(Recorded[gun], GunNames[gun]);
		}
		for (int ground = 0; ground < Grounds; ++ground)
		{
			for (int gait = 0; gait < Gaits; ++gait)
			{
				takes(RecordedSteps[ground][gait], std::string("Step_") + GroundNames[ground] + "_" + GaitNames[gait]);
			}
		}
		for (int man = 0; man < Men; ++man)
		{
			for (int bark = 0; bark < Barks; ++bark)
			{
				takes(RecordedVoices[man][bark], std::string("Voice_") + BarkNames[bark] + "_" + std::to_string(man + 1));
			}
		}
		takes(RecordedStrains, "Strain");
		takes(Slips, "Slip");
		takes(Snaps, "Crack");
		takes(LiftPulls, "LiftPull");
		takes(LiftStops, "LiftStop");
		return count;
	}

	std::vector<std::function<void()>> Plan()
	{
		std::vector<std::function<void()>> jobs;
		const auto one = [&jobs](Synth::Clip& to, auto make) { jobs.push_back([&to, make] { to = make(); }); };
		const auto fill = [&one](Clips& to, int count, auto make)
		{
			to.resize(static_cast<size_t>(count)); // now, or the jobs would write to clips that have moved
			for (int n = 0; n < count; ++n)
			{
				one(to[static_cast<size_t>(n)], [make, n] { return make(static_cast<uint64_t>(n) + 1); });
			}
		};
		one(Music, [] { return Synth::PartyMusic(); }); // the longest first, or everybody waits for it at the end
		fill(Sirens, 2, [](uint64_t seed) { return Synth::Siren(seed); });
		one(Wind, [] { return Synth::Wind(); });
		one(Ringing, [] { return Synth::Ringing(); });
		fill(Alarms, 2, [](uint64_t seed) { return Synth::CarAlarm(seed); });
		one(Fire, [] { return Synth::FireLoop(); });
		const auto strain = [this, &fill](Clips& to, double level, int otherwise, auto make)
		{
			const Clips& real = RecordedStrains;
			fill(to, real.empty() ? otherwise : static_cast<int>(real.size()), [&real, level, make](uint64_t seed)
			{
				return real.empty() ? make(seed) : Synth::Level(real[static_cast<size_t>(seed - 1)], level);
			});
		};
		strain(Groans, 0.5, 2, [](uint64_t seed) { return Synth::Groan(seed); });
		fill(Helicopters, 1, [](uint64_t seed) { return Synth::Helicopter(seed); });
		one(City, [] { return Synth::CityRoar(); });
		fill(Fights, 2, [](uint64_t seed) { return Synth::FarFight(seed); });
		fill(Blasts, 2, [](uint64_t seed) { return Synth::Blast(seed); });
		for (int n = 0; n < Barks; ++n)
		{
			for (int man = 0; man < Men; ++man)
			{
				const Clips& real = RecordedVoices[man][n];
				fill(Voices[man][n], real.empty() ? 2 : static_cast<int>(real.size()), [&real, man, n](uint64_t seed)
				{
					return real.empty() ? Synth::Voice(static_cast<Bark>(n), seed + 2 * static_cast<uint64_t>(man)) : Synth::Even(real[static_cast<size_t>(seed - 1)], Synth::CallLoudness(static_cast<Bark>(n)));
				});
			}
		}
		fill(BodyFalls, 3, [](uint64_t seed) { return Synth::BodyFall(seed); });
		fill(Bandages, 3, [](uint64_t seed) { return Synth::Bandage(seed); });
		strain(Creaks, 0.8, 4, [](uint64_t seed) { return Synth::Creak(seed); });
		fill(Debris, 3, [](uint64_t seed) { return Synth::Debris(seed); });
		one(Thud, [] { return Synth::Thud(1); });
		one(Hum, [] { return Synth::Hum(); });
		one(Tinnitus, [] { return Synth::Tinnitus(); });
		one(Heart, [] { return Synth::Heartbeat(); });
		for (int n = 0; n < Guns; ++n)
		{
			const WeaponId id = static_cast<WeaponId>(n);
			const Cartridge& round = GetWeapon(id).Round;
			const double joules = 0.5 * round.MassKg * round.Projectiles * round.MuzzleVelocity * round.MuzzleVelocity;
			fill(DistantShots[n], 1, [joules, id](uint64_t) { return Synth::DistantShot(joules, static_cast<uint64_t>(id) + 1); });
			fill(Shots[n], ShotKinds, [this, n, id](uint64_t seed)
			{
				const Clips& real = Recorded[n];
				return real.empty() ? Synth::Shot(VoiceOf(id), seed) : Synth::Dress(real[static_cast<size_t>(seed - 1) % real.size()], VoiceOf(id), seed);
			});
			fill(FarShots[n], 3, [id](uint64_t seed) { return Synth::FarShot(VoiceOf(id), seed); });
			fill(GunTouches[n], 3, [id](uint64_t seed) { return Synth::GunTouch(id, seed); });
			fill(GunDrops[n], 2, [id](uint64_t seed) { return Synth::GunDrop(id, seed); });
			fill(Cases[n], 3, [id](uint64_t seed) { return Synth::CaseDrop(id, seed); });
			fill(Handling[n], Stages, [id](uint64_t seed) { return Synth::Handling(id, static_cast<GunStage>(seed - 1), 1); });
		}
		for (int n = 0; n < Rooms; ++n)
		{
			fill(ShotTails[n], TailKinds, [n](uint64_t seed) { return Synth::Tail(static_cast<RoomKind>(n), seed); });
			fill(StepTails[n], TailKinds, [n](uint64_t seed) { return Synth::Tail(static_cast<RoomKind>(n), seed, true); });
		}
		for (int ground = 0; ground < Grounds; ++ground)
		{
			for (int gait = 0; gait < Gaits; ++gait)
			{
				const Clips& real = RecordedSteps[ground][gait];
				fill(Steps[ground][gait], real.empty() ? StepKinds : static_cast<int>(real.size()), [&real, ground, gait](uint64_t seed)
				{
					const StepGround floor = static_cast<StepGround>(ground);
					const StepGait way = static_cast<StepGait>(gait);
					return real.empty() ? Synth::Footstep(floor, way, seed) : Synth::Even(real[static_cast<size_t>(seed - 1)], Synth::StepLoudness(floor, way));
				});
			}
		}
		for (int n = 0; n < Impacts; ++n)
		{
			fill(Hits[n], ImpactKinds, [n](uint64_t seed) { return Synth::Impact(static_cast<ImpactKind>(n), seed); });
		}
		fill(Cracks, 3, [](uint64_t seed) { return Synth::Pass(true, seed); });
		fill(Whizzes, 3, [](uint64_t seed) { return Synth::Pass(false, seed); });
		fill(Ricochets, 3, [](uint64_t seed) { return Synth::Ricochet(seed); });
		for (int n = 0; n < Efforts; ++n)
		{
			const double effort = static_cast<double>(n) / (Efforts - 1);
			fill(Breaths[0][n], BreathKinds, [effort](uint64_t seed) { return Synth::Breath(true, effort, seed); });
			fill(Breaths[1][n], BreathKinds, [effort](uint64_t seed) { return Synth::Breath(false, effort, seed); });
		}
		return jobs;
	}
};
}
