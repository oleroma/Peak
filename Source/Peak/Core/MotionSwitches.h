// How the invaders' movement is made and what is done with it afterwards, to be changed while the game runs. In the tuning window, and in
// the playground (Playground.h) on a key.
#pragma once

#include "Mover.h"
#include "Tuning.h"

namespace PeakCore
{
namespace MotionSwitches
{
enum { Polished, Raw, Count };
inline TunedChoice Movement{"Movement", "Invaders move by", 0, {"MotionBricks, polished", "MotionBricks alone"}, "Alone: as NVIDIA's model makes it, with soft joins and with his feet kept where they stand. Trembling, posture and rifle are then left as they are."};
inline TunedSwitch Smooth{"Movement", "Polish: no trembling", true, "Smooths what trembles from frame to frame."};
inline TunedSwitch Joins{"Movement", "Polish: soft joins", true, "One made movement goes over into the next softly."};
inline TunedSwitch Feet{"Movement", "Feet stay put", true, "A foot that stands stays where it is, on whatever is under it."};
inline TunedSwitch Steps{"Movement", "A step for each foot", true, "Every foot gets its own step."};
inline TunedSwitch Posture{"Movement", "Polish: posture", true, "He leans into his way and up a stair, and does not run half sitting."};
inline TunedSwitch Rifle{"Movement", "Polish: rifle", true, "It hangs low on his round and stays below his chin on the run."};

inline MoverPolish Polish()
{
	// Joins and feet stay. He jumps where our game puts two movements together, and skates where it moves him at another pace than his
	// legs have, and neither is the model's doing. It knows no steps either.
	const bool raw = Movement == Raw;
	return {Smooth && !raw, Joins || raw, Feet, Steps, Posture && !raw, Rifle && !raw};
}
}
}
