// The outside of Birch, the stepped tower of 1931: buff brick piers that run up without a break, cast reliefs between the windows, pale stone
// where it steps back. TowerWalls.h says where walls and roofs are, Tools/assets/street/build_birch.py makes the pieces.
#pragma once

#include "TowerWalls.h"

namespace PeakCore
{
struct SkinBirch
{
	static void Dress(const WallTile& tile, PlacedList& out)
	{
		using State = WallTile::State;
		using End = WallTile::End;
		const auto put = [&](const char* model) { out.push_back({model, tile.At, {1, 1, 1}, {1, 1, 1}, tile.Seed}); };
		if (tile.Is != State::Torn)
		{
			put(tile.Left == End::Corner ? "Street/BirchWallCornerLeft" : tile.Right == End::Corner ? "Street/BirchWallCornerRight" : "Street/BirchWall");
		}
		if (tile.Last)
		{
			put(tile.Left == End::Corner ? "Street/BirchBandCornerLeft" : tile.Right == End::Corner ? "Street/BirchBandCornerRight" : "Street/BirchBand");
		}
	}
	static void Dress(const DeckTile&, PlacedList&) {}
};
}
