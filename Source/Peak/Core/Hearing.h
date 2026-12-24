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

/** Looking for walls costs a trace. Ten a second are allowed, and a few more at once after a quiet moment. */
class TraceBudget
{
public:
	static constexpr double PerSecond = 10.0, Burst = 5.0;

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
	double Left = Burst;
	double Last = 0.0;
};

/** In order of importance: nobody may take the voice of a later one. */
enum class SoundKind : uint8_t { Step, Ambience, Shot, Voice, Ringing };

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
	const bool limited = kind == SoundKind::Step || kind == SoundKind::Shot;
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
