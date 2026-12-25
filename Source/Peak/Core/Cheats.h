// Switches for trying things out, in the tuning window. All of them are off in a real game.
#pragma once

#include "Tuning.h"

namespace PeakCore
{
namespace Cheats
{
inline TunedSwitch Unhurt{"Cheats", "You can't be hurt", false, "Bullets and falls do nothing to you."};
inline TunedSwitch EndlessRounds{"Cheats", "Endless rounds", false, "Your magazine stays full."};
inline TunedSwitch AllGuns{"Cheats", "All guns", false, "Gives you every gun at once. Off keeps what you have."};
inline TunedSwitch EnemiesStand{"Cheats", "Enemies stand still", false, "They do nothing at all, but can be hit."};
inline TunedSwitch EnemiesHoldFire{"Cheats", "Enemies don't shoot", false, "They move and hunt you as usual."};
inline TunedSwitch EnemiesBlind{"Cheats", "Enemies don't see you", false, "They still hear steps and shots."};
inline Tuned GameSpeed{"Cheats", "Game speed", 1.0, 0.1, 2.0, 0.05, "x", "Slow motion, to look closely at a movement."};
}

/** What is drawn over the game to see how it thinks. */
namespace Views
{
inline TunedSwitch Numbers{"Views", "Numbers", false, "Frame rate, speed, lean, gyro, corner and wounds as they are now."};
inline TunedSwitch Barrel{"Views", "Line of the barrel", false, "Where the gun points, whatever the sights show."};
inline TunedSwitch Bodies{"Views", "Bodies of enemies", false, "The shapes that bullets hit, also through walls."};
inline TunedSwitch Minds{"Views", "What enemies know", false, "Their mood, how much of you they see and the danger."};
}
}
