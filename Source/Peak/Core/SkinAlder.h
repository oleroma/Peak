// The outside of Alder, the tower round the court: bronze bars before dark glass, as offices were built in 1967.
// TowerWalls.h says where walls and roofs are, Tools/assets/street/build_alder.py makes the pieces.
#pragma once

#include "TowerWalls.h"

namespace PeakCore
{
struct SkinAlder
{
	static void Dress(const WallTile& tile, PlacedList& out)
	{
		using State = WallTile::State;
		using End = WallTile::End;
		if (tile.Is == State::Torn)
		{
			return;
		}
		const auto put = [&](const char* model) { out.push_back({model, tile.At, {1, 1, 1}, {1, 1, 1}, tile.Seed}); };
		// Two bars that meet at a joint between tiles make one, so every tile looks the same but for the dents in its sheets.
		static constexpr const char* Plain[] = {"Street/AlderWallA", "Street/AlderWallB", "Street/AlderWallC"};
		put(tile.Left == End::Corner    ? "Street/AlderWallCornerLeft"
			: tile.Right == End::Corner ? "Street/AlderWallCornerRight"
			: tile.Left == End::Nook    ? "Street/AlderWallNookLeft"
			: tile.Right == End::Nook   ? "Street/AlderWallNookRight"
										: Plain[Pick(tile.Seed, 0, 3)]);
		if (tile.Last)
		{
			put(tile.Left == End::Corner ? "Street/AlderTopCornerLeft" : tile.Right == End::Corner ? "Street/AlderTopCornerRight" : "Street/AlderTop");
		}
	}
	static void Dress(const DeckTile&, PlacedList&) {}

private:
	/** One of `count` things. Another `salt` gives a choice that has nothing to do with the first. */
	static size_t Pick(double seed, int salt, size_t count)
	{
		const double turned = seed * 7919.0 + salt * 0.6180339887498949;
		return static_cast<size_t>((turned - std::floor(turned)) * static_cast<double>(count));
	}
};
}
