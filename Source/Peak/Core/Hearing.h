// What walls and floors do to a sound, and which voice may be taken for the next one.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "PeakMath.h"

namespace PeakCore
{
/** What is left of a sound on its way to the ear. */
struct Muffle
{
	static constexpr double OpenHz = 20000.0; // nothing is taken away

	double Volume = 1.0;
	double CutoffHz = OpenHz;

	/** So much is gone that a shot is a thump and no longer a crack. One floor is enough, a wall is not. */
	bool IsDull() const { return CutoffHz < 1800.0; }
};

/**
 * Floors between the ear and a mouth or an ear-high point over somebody's feet.
 * Goes up smoothly, so that whoever climbs the stairs gets clearer with every step. The first quarter of a storey
 * is a crouch or a sloping floor and does not count.
 */
inline double FloorsApart(double heightA, double heightB, double storeyHeight)
{
	const double storeys = std::fabs(heightA - heightB) / storeyHeight;
	return storeys < 1.0 ? Ramp(storeys, 0.25, 1.0) : storeys;
}

/**
 * The rule. In view everything arrives. Behind a wall each floor takes a third of the volume and more than half of the
 * remaining tones.
 * Carry is 0 for a voice or a step and 1 for what no wall can make quieter: a gun, or a blast that shakes the building.
 */
inline Muffle MuffleThrough(double floors, bool wall, double carry = 0.0)
{
	Muffle m;
	if (wall)
	{
		m.Volume = Lerp(0.8 * std::pow(0.66, floors), 1.0, Clamp(carry, 0.0, 1.0));
		m.CutoffHz = std::max(3200.0 * std::pow(0.45, floors), 220.0);
	}
	return m;
}

/**
 * The same with something between: hidden is 0 in view, 1 behind a closed wall, and about a half when the sound can
 * come round a corner or through an open door.
 */
inline Muffle MuffleBehind(double floors, double hidden, double carry = 0.0)
{
	const Muffle wall = MuffleThrough(floors, true, carry);
	Muffle m;
	m.Volume = Lerp(1.0, wall.Volume, hidden);
	m.CutoffHz = Muffle::OpenHz * std::pow(wall.CutoffHz / Muffle::OpenHz, hidden); // tones are heard in ratios
	return m;
}

/** Air and dust take the high tones on a long way: a shot three streets away has no crack left. */
inline double CutoffAfter(double metres)
{
	return metres < 12.0 ? Muffle::OpenHz : std::max(Muffle::OpenHz * std::pow(12.0 / metres, 0.75), 900.0);
}

constexpr double SoundMps = 343.0;

/**
 * How loud a gun is played for its distance, on top of what the engine takes off. The player's own is the loudest thing
 * there is. Real shots differ by far more, but then nothing else could be heard beside them.
 */
inline double ShotLevel(double metres) { return metres < 1.5 ? 1.0 : std::max(0.66 * std::pow(3.0 / std::max(metres, 3.0), 0.42), 0.14); }

/** How loud a call is played, before what the engine takes off. In a recording of the game twice this was louder than a rifle at the same place. */
constexpr double CallLevel = 0.25;

/** From here on a shot in the open is the boom and the answer of the towers, no longer a crack. */
constexpr double FarShotMetres = 38.0;

/** The room answers louder than the shot itself when that is further off. */
inline double RoomShare(double metres) { return Lerp(1.0, 1.7, Ramp(metres, 3.0, 20.0)); }

/** Where a bullet's step comes closest to the ear. False when it does not pass: it starts here, or goes on beyond. */
inline bool PassesEar(const Vec3& from, const Vec3& to, const Vec3& ear, double reach, Vec3& closest)
{
	const Vec3 way = to - from;
	const double squared = Dot(way, way), t = squared > 1e-9 ? Dot(ear - from, way) / squared : 0.0;
	if (t <= 0.0 || t > 1.0)
	{
		return false;
	}
	closest = from + way * t;
	return Length(ear - closest) < reach;
}

enum class RoomKind : uint8_t { Closet, Room, Corridor, Hall, Stairwell, Shaft, Street, Count };

/** Feels out the space around the ear, one trace after another, to know how it echoes and where the wind comes in. */
class RoomProbe
{
public:
	static constexpr int Around = 8, Up = Around, Down = Around + 1, Directions = Around + 2;
	static constexpr double Depth = 6.0;  // metres to a floor that is not the one the listener stands on
	static constexpr double Reach = 30.0; // metres. Nothing within that is open air

	/** To be traced next, as a unit vector. */
	Vec3 Direction() const
	{
		// Some degrees off the axes of the houses, or a trace could run along a wall.
		const double angle = Next * 2.0 * Pi / Around + 0.12;
		return Next == Up ? Vec3{0, 0, 1} : Next == Down ? Vec3{0, 0, -1} : Vec3{std::cos(angle), std::sin(angle), 0};
	}

	/** Metres to what the trace hit, or Reach. Bare stone or steel throws sound back, plaster does not. */
	void Report(double metres, bool hard)
	{
		Metres[Next] = metres;
		Hard[Next] = hard;
		Next = (Next + 1) % Directions;
		Known = std::min(Known + 1, Directions);
	}

	/** The share of the horizon that is open. */
	double Openness() const
	{
		int open = 0;
		for (int n = 0; n < Around; ++n)
		{
			open += Metres[n] >= Reach ? 1 : 0;
		}
		return static_cast<double>(open) / Around;
	}

	/** Towards the open side, or zero. */
	Vec3 Hole() const
	{
		Vec3 sum;
		for (int n = 0; n < Around; ++n)
		{
			const double angle = n * 2.0 * Pi / Around + 0.12;
			sum += Vec3{std::cos(angle), std::sin(angle), 0} * (Metres[n] >= Reach ? 1.0 : 0.0);
		}
		return Normalized(sum, {});
	}

	RoomKind Kind() const
	{
		if (Known < Directions)
		{
			return RoomKind::Room;
		}
		double sum = 0.0, narrow = 1e9, wide = 0.0;
		int bare = 0;
		for (int n = 0; n < Around; ++n)
		{
			sum += Metres[n];
			bare += Hard[n] ? 1 : 0;
		}
		for (int n = 0; n < Around / 2; ++n)
		{
			const double across = Metres[n] + Metres[n + Around / 2];
			narrow = std::min(narrow, across);
			wide = std::max(wide, across);
		}
		const double mean = sum / Around;
		if ((Metres[Up] > 12.0 || Metres[Down] > Depth) && wide < 8.0)
		{
			return RoomKind::Shaft; // walls all round, and nothing above or below
		}
		if (Metres[Up] > 12.0)
		{
			return RoomKind::Street;
		}
		if (bare >= Around - 1 && wide < 6.0)
		{
			return RoomKind::Stairwell; // small and all of concrete
		}
		return narrow < 3.2 && wide > 9.0 ? RoomKind::Corridor : mean > 7.0 ? RoomKind::Hall : mean < 1.4 ? RoomKind::Closet : RoomKind::Room;
	}

private:
	double Metres[Directions] = {};
	bool Hard[Directions] = {};
	int Next = 0, Known = 0;
};

/** The player's ears after a shot between walls: dull for some seconds, with a thin ringing. */
class EarStrain
{
public:
	/** Loud is 1 for a rifle at the shoulder. Walls keep the blast in, open air lets it go. */
	void Blast(double loud, RoomKind room)
	{
		const double walls = room == RoomKind::Street ? 0.015 : room == RoomKind::Hall ? 0.04 : room == RoomKind::Room ? 0.08 : 0.11;
		Strain += (1.0 - Strain) * Clamp(loud * walls, 0.0, 1.0);
	}
	void Stun() { Strain = 1.0; }
	void Update(double dt) { Strain *= std::exp(-dt / 4.5); }
	/** The highest tone that still gets through. Never so low that steps are lost. */
	double CutoffHz() const { return Muffle::OpenHz * std::pow(2200.0 / Muffle::OpenHz, Ramp(Strain, 0.05, 0.9)); }
	double Ring() const { const double r = Ramp(Strain, 0.15, 1.0); return r * r; }

private:
	double Strain = 0.0;
};

/** A near shot pushes everything else aside for a moment. */
class Ducker
{
public:
	void Push(double loud) { Depth = std::max(Depth, 0.65 * Clamp(loud, 0.0, 1.0)); Hold = 0.09; }
	void Update(double dt)
	{
		const double over = std::max(dt - Hold, 0.0);
		Hold = std::max(Hold - dt, 0.0);
		Depth *= std::exp(-over / 0.28);
	}
	double Gain() const { return 1.0 - Depth; }

private:
	double Depth = 0.0, Hold = 0.0;
};

/** Volume for everything, so that even all peaks at the same instant stay below the top. */
inline double SafeGain(double sumOfPeaks) { return sumOfPeaks > 0.95 ? 0.95 / sumOfPeaks : 1.0; }

/**
 * What the whole mix goes through, as in a film: a shot pushes everything else down for a moment instead of being turned down
 * itself, and nothing gets past the top. The engine does the work, see APeakSound::MakeMaster.
 */
struct MasterBus
{
	static constexpr double ThresholdDb = -4.0, Ratio = 2.0, KneeDb = 6.0, ReleaseMs = 180.0;
	static constexpr double AttackMs = 0.2; // a shot is at its top in less than a millisecond: with 3 ms it was through before anything pressed
	static constexpr double GainDb = 0.0; // calm stays as it is: every dB here lifts voices and steps towards the guns, which are at the top already
	static constexpr double CeilingDb = -3.0, CeilingAttackMs = 0.05, LookAheadMs = 3.0, CeilingReleaseMs = 60.0;
	static constexpr double Headroom = 0.35; // peaks rarely meet, and what does is the limiter's work: only a real pile-up is turned down before
};

/** When the player breathes audibly and when his heart is heard. */
class BodyClock
{
public:
	enum Event { None = 0, In = 1, Out = 2, Beat = 4 };

	/** Exertion from 0 to 1, heart in beats a minute, hurt from 0 to 1. Returns the events of this moment, or-ed. */
	int Update(double dt, double exertion, double heartRate, double hurt)
	{
		int events = None;
		Effort = Clamp(std::max(exertion, 0.55 * hurt), 0.0, 1.0);
		Fear = Clamp(std::max(hurt, Ramp(heartRate, 135.0, 185.0)), 0.0, 1.0);
		const double was = Breath;
		Breath += dt * (14.0 + 28.0 * Effort) / 60.0; // breaths a minute: 14 at rest, 42 after a sprint
		if (Effort > 0.22)
		{
			events |= Breath >= 1.0 ? In : was < 0.45 && Breath >= 0.45 ? Out : None;
		}
		Breath -= std::floor(Breath);
		Pulse += dt * heartRate / 60.0;
		if (Pulse >= 1.0)
		{
			Pulse -= std::floor(Pulse);
			events |= Fear > 0.25 ? Beat : None;
		}
		return events;
	}
	double BreathVolume() const { return 0.05 + 0.30 * Effort * Effort; }
	double BeatVolume() const { return 0.55 * Ramp(Fear, 0.15, 1.0); }
	double Level() const { return Effort; }

private:
	double Breath = 0.0, Pulse = 0.0, Effort = 0.0, Fear = 0.0;
};

/** What the ruined city does by itself, one thing at a time, with long silences between. */
class PlaceClock
{
public:
	enum class Event { None, Siren, Alarm, Thud, Creak, Debris, Fight, Helicopter, Count }; // the blasts belong to the flashes, see DistantFlash

	explicit PlaceClock(uint64_t seed) : Rng(seed), Wait(Rng.Range(8.0, 16.0)) {}
	/** A shot: the city holds its breath, and whoever survives hears the silence. */
	void Hush() { Wait = std::max(Wait, 11.0); }

	/** Strained is 0 where the building stands firm and 1 where it hangs on its last bars: there the concrete speaks far more often. */
	Event Update(double dt, double strained = 0.0)
	{
		Age += dt;
		Wait -= dt * (1.0 + 1.0 * strained);
		if (Wait > 0.0)
		{
			return Event::None;
		}
		if (strained > 0.0 && Rng.Chance(0.75 * strained))
		{
			Last = Last == Event::Creak && Rng.Chance(0.4) ? Event::Debris : Event::Creak;
			Wait = Rng.Range(12.0, 34.0);
			return Last;
		}
		// The first minutes are full of sirens. Nobody comes to switch them off, so the batteries do.
		const double alive = std::exp(-Age / 420.0);
		const double pick = Rng.Unit() * (1.0 + 1.4 * alive);
		// Every second thing comes from the city, where others still fight.
		if (Rng.Chance(0.5))
		{
			const double which = Rng.Unit();
			Event far = which < 0.72 ? Event::Fight : Event::Helicopter;
			far = far != Last ? far : far == Event::Fight ? Event::Creak : Event::Fight;
			Last = far;
			Wait = Rng.Range(12.0, 30.0) + (far == Event::Helicopter ? 16.0 : 8.0);
			return far;
		}
		Event next = pick < 0.22 ? Event::Thud : pick < 0.62 ? Event::Creak : pick < 1.0 ? Event::Debris : pick < 1.0 + 0.9 * alive ? Event::Siren : Event::Alarm;
		if (next == Last)
		{
			next = next == Event::Creak ? Event::Debris : Event::Creak;
		}
		Last = next;
		Wait = Rng.Range(14.0, 38.0) + (next == Event::Siren ? 16.0 : next == Event::Alarm ? 9.0 : 0.0) + (Rng.Chance(0.2) ? 30.0 : 0.0);
		return next;
	}

private:
	Random Rng;
	double Wait, Age = 0.0;
	Event Last = Event::None;
};

/** Looking for walls costs a trace. So many a second are allowed, and a few more at once after a quiet moment. */
class TraceBudget
{
public:
	explicit TraceBudget(double perSecond = 10.0, double burst = 5.0) : PerSecond(perSecond), Burst(burst), Left(burst) {}

	/** False when there is none to spare. Reserve is how many must stay behind for more urgent sounds. */
	bool Take(double now, double reserve = 0.0)
	{
		Left = std::min(Left + std::max(now - Last, 0.0) * PerSecond, Burst);
		Last = now;
		if (Left < 1.0 + reserve)
		{
			return false;
		}
		Left -= 1.0;
		return true;
	}

private:
	double PerSecond, Burst, Left;
	double Last = 0.0;
};

/** In order of importance: nobody may take the voice of a later one. */
enum class SoundKind : uint8_t { Step, Impact, Ambience, Shot, Body, Voice, Ringing };

struct VoiceUse
{
	double EndsAt = 0.0;
	SoundKind Kind = SoundKind::Step;
};

/** Which voice plays the next sound, or -1 when everything that plays is more important. */
inline int PickVoice(const VoiceUse* voices, int count, double now, SoundKind kind)
{
	// A squad on the stairs or a machine gun would otherwise fill every voice with its echoes.
	constexpr int mostOfAKind = 9;
	const bool limited = kind == SoundKind::Step || kind == SoundKind::Impact || kind == SoundKind::Shot;
	int idle = -1, same = 0, oldest = -1, victim = -1;
	for (int n = 0; n < count; ++n)
	{
		const VoiceUse& v = voices[n];
		if (v.EndsAt <= now)
		{
			idle = n;
			continue;
		}
		if (v.Kind == kind)
		{
			++same;
			if (oldest < 0 || v.EndsAt < voices[oldest].EndsAt)
			{
				oldest = n;
			}
		}
		if (v.Kind <= kind && (victim < 0 || v.Kind < voices[victim].Kind
			|| (v.Kind == voices[victim].Kind && v.EndsAt < voices[victim].EndsAt)))
		{
			victim = n;
		}
	}
	if (limited && same >= mostOfAKind)
	{
		return oldest;
	}
	return idle >= 0 ? idle : victim;
}
}
