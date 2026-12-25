// What the crew shout to each other. In no language: the sound says how urgent it is, not what the words are.
#pragma once

#include <cstdint>

namespace PeakCore
{
enum class CrewCall : uint8_t
{
	Contact,   // there he is
	Lost,      // he is gone
	CoverMe,   // reloading
	Moving,    // going round, or straight at him
	HeReloads, // now
	ManDown,
	Hit,       // the one who calls
	Count
};

/** The loudest things are said when it is worst. */
inline float LoudnessOf(CrewCall what)
{
	switch (what)
	{
	case CrewCall::Contact: case CrewCall::ManDown: return 1.0f;
	case CrewCall::HeReloads: case CrewCall::Hit: return 0.9f;
	case CrewCall::CoverMe: return 0.8f;
	default: return 0.65f;
	}
}

/** Seconds of quiet that somebody leaves after the last shout of anybody. What matters most does not wait. */
inline double WaitsToCall(CrewCall what)
{
	return what == CrewCall::Contact || what == CrewCall::ManDown ? 0.4 : what == CrewCall::Lost || what == CrewCall::Moving ? 1.6 : 1.0;
}
}
