// The outside of Cedar, the tower that fell: deep window frames of pale concrete, many of them broken, and torn floors.
// TowerWalls.h says where walls and roofs are. The models come from Tools/assets/street/build_towers_cedar.py.
#pragma once

#include "TowerWalls.h"

#include <algorithm>
#include <cmath>

namespace PeakCore
{
struct SkinCedar
{
	static constexpr double Frames = 200.0; // one frame of concrete for each window

	static void Dress(const WallTile& tile, PlacedList& out)
	{
		if (tile.Is == WallTile::State::Whole || tile.Is == WallTile::State::Open)
		{
			for (int n = 0; n < 2; ++n)
			{
				Put(n == 0 ? "Street/CedarFrameL" : "Street/CedarFrameR", tile, n * Frames, 10 + n, out);
			}
			if (tile.Is == WallTile::State::Whole)
			{
				Blinds(tile, out);
			}
		}
		if (tile.Right == WallTile::End::Corner && tile.Is != WallTile::State::Torn)
		{
			Put("Street/CedarCorner", tile, WallPlan::Tile, 12, out);
		}
	}

	static void Dress(const DeckTile&, PlacedList&) {}

private:
	/** 0 to 1, always the same for one tile and one question. */
	static double Roll(const WallTile& tile, int question)
	{
		const double much = (tile.Seed + 0.0137) * (613.0 + 97.31 * question);
		return much - std::floor(much);
	}

	/** Puts a model on the wall, `x` cm from the tile's left end. No two castings had quite the same grey. */
	static void Put(const char* model, const WallTile& tile, double x, int question, PlacedList& out)
	{
		const double shade = 0.90 + 0.14 * Roll(tile, question), warm = 0.985 + 0.03 * Roll(tile, question + 20);
		out.push_back({model, {tile.At.ToWorld({x, 0, 0}), tile.At.X, tile.At.Y, tile.At.Z}, {1, 1, 1}, {shade * warm, shade, shade / warm}, Roll(tile, question + 40)});
	}

	/** Blinds behind the panes. Whoever sat there pulled both alike, mostly. They stay above 205, so nobody hides behind them. */
	static void Blinds(const WallTile& tile, PlacedList& out)
	{
		static constexpr const char* Slats[] = {"Street/CedarBlindLong", "Street/CedarBlindShort", "Street/CedarBlindUp"};
		const double habit = Roll(tile, 1);
		for (int n = 0; n < 2; ++n)
		{
			const double drop = Roll(tile, 2 + n) < 0.65 ? habit : Roll(tile, 4 + n);
			const int kind = tile.Shaken && Roll(tile, 6 + n) < 0.3 ? 1 : drop < 0.35 ? 0 : drop < 0.5 ? 1 : 2;
			Put(Slats[kind], tile, n == 0 ? 102.5 : 297.5, 14 + n, out);
		}
	}
};
}
