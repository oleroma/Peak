// The outside of Cedar, the tower that fell: deep window frames of pale concrete, many of them broken, and torn floors.
// TowerWalls.h says where walls and roofs are.
#pragma once

#include "TowerWalls.h"

namespace PeakCore
{
struct SkinCedar
{
	static void Dress(const WallTile&, PlacedList&) {}
	static void Dress(const DeckTile&, PlacedList&) {}
};
}
