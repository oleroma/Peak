// How the invaders' movement is made and what is done with it afterwards, to be changed while the game runs. In the tuning window, and in
// the playground (Playground.h) on a key.
#pragma once

#include "Mover.h"
#include "Tuning.h"

namespace PeakCore
{
namespace MotionSwitches
{
enum { Polished, Raw, ByTakes, Count };
inline TunedChoice Movement{"Movement", "Invaders move by", 0, {"MotionBricks, polished", "MotionBricks alone", "The old movement"}, "Alone: as NVIDIA's model makes it, with nothing done to it but soft joins. The lines below then change nothing."};
inline TunedSwitch Smooth{"Movement", "Polish: no trembling", true, "Smooths what trembles from frame to frame."};
inline TunedSwitch Joins{"Movement", "Polish: soft joins", true, "One made movement goes over into the next softly."};
inline TunedSwitch Feet{"Movement", "Polish: feet stay put", true, "A foot that stands stays where it is, on whatever is under it."};
inline TunedSwitch Steps{"Movement", "Polish: steps on stairs", true, "Every foot gets its own step."};
inline TunedSwitch Posture{"Movement", "Polish: posture", true, "He leans into his way and up a stair, and does not run half sitting."};
inline TunedSwitch Rifle{"Movement", "Polish: rifle", true, "It hangs low on his round and stays below his chin on the run."};

inline bool UsesModel() { return Movement != ByTakes; }
inline MoverPolish Polish()
{
	if (Movement == ByTakes)
	{
		return {}; // as it always was
	}
	const bool raw = Movement == Raw; // the joins stay: without them he jumps where our game puts two movements together, which is not the model's doing
	return {Smooth && !raw, Joins || raw, Feet && !raw, Steps && !raw, Posture && !raw, Rifle && !raw};
}
}
}
