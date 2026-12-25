// The outside of Alder, the tower round the court: bronze frames and dark glass, a lobby two storeys high.
// TowerWalls.h says where walls and roofs are.
#pragma once

#include "TowerWalls.h"

namespace PeakCore
{
struct SkinAlder
{
	static void Dress(const WallTile&, PlacedList&) {}
	static void Dress(const DeckTile&, PlacedList&) {}
};
}
