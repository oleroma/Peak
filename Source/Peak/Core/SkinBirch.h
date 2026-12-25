// The outside of Birch, the tower that steps back: pale brick and stone with upright lines, terraces and a crown.
// TowerWalls.h says where walls and roofs are.
#pragma once

#include "TowerWalls.h"

namespace PeakCore
{
struct SkinBirch
{
	static void Dress(const WallTile&, PlacedList&) {}
	static void Dress(const DeckTile&, PlacedList&) {}
};
}
