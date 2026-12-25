// The outside of Cedar, the tower that fell: deep window frames of pale concrete, many of them broken, and torn floors.
// TowerWalls.h says where walls and roofs are. The models come from Tools/assets/street/build_towers_cedar.py.
#pragma once

#include "RubblePiles.h"
#include "TowerTorn.h"
#include "TowerWalls.h"

#include <cmath>

namespace PeakCore
{
struct SkinCedar
{
	static constexpr double Frames = 200.0; // one frame of concrete for each window

	static void Dress(const WallTile& tile, PlacedList& out)
	{
		if (tile.Is == WallTile::State::Torn)
		{
			TornTile(tile, out);
			if (tile.At.Y.z < 0.12 && Roll(tile, 60) < 0.4) // where the wall looks up, nothing hangs
			{
				Dangle(tile, 20.0 + 170.0 * Roll(tile, 61), out);
			}
			return;
		}
		const bool open = tile.Is == WallTile::State::Open;
		for (int n = 0; n < 2; ++n)
		{
			const double x = n * Frames;
			switch (tile.Is)
			{
			case WallTile::State::Whole:
			case WallTile::State::Open:
			{
				const bool cracked = Roll(tile, 70 + n) < (open ? 0.36 : tile.Shaken ? 0.22 : 0.0);
				Put(n == 0 ? cracked ? "Street/CedarFrameCrackL" : "Street/CedarFrameL" : cracked ? "Street/CedarFrameCrackR" : "Street/CedarFrameR", tile, x, 10 + n, out);
				if (open && Roll(tile, 72 + n) < 0.8)
				{
					Put(n == 0 ? "Street/CedarShardsL" : "Street/CedarShardsR", tile, x, 74 + n, out);
				}
				break;
			}
			case WallTile::State::Stump:
			{
				static constexpr const char* Stumps[] = {"Street/CedarStumpA", "Street/CedarStumpB", "Street/CedarStumpC"};
				const double high = tile.Seed + 0.24 * (Roll(tile, 76 + n) - 0.5); // the lower the parapet behind it, the lower the frame
				Put(Stumps[high < 0.4 ? 0 : high < 0.72 ? 1 : 2], tile, x, 10 + n, out);
				break;
			}
			case WallTile::State::Blind: Put("Street/CedarFrameShut", tile, x, 10 + n, out); break;
			default: break;
			}
		}
		if (tile.Is == WallTile::State::Whole)
		{
			Blinds(tile, out);
		}
		else if (open && Roll(tile, 78) < 0.35)
		{
			Put("Street/CedarBlindShort", tile, Roll(tile, 79) < 0.5 ? 102.5 : 297.5, 14, out); // one still hangs there, crooked
		}
		else if (tile.Is == WallTile::State::Stump && tile.At.Y.z < 0.12 && Roll(tile, 60) < 0.22)
		{
			Dangle(tile, 20.0 + 170.0 * Roll(tile, 61), out);
		}
		if (tile.Right == WallTile::End::Corner)
		{
			Put("Street/CedarCorner", tile, WallPlan::Tile, 12, out);
		}
	}

	static void Dress(const DeckTile& deck, PlacedList& out)
	{
		if (deck.Top)
		{
			return; // the roof is still to come
		}
		// Here a storey broke off: what is left of its columns, and what came down.
		TornColumns(deck, [&](const Vec3& at, unsigned n) { TornColumnEnd(TornParts::On(deck.At, at), false, TornParts::SeedOf(deck.Seed, 4u) + n, out); });
		Strewn(deck, 0.55, out);
	}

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

	/** The frame of a wall that is gone still hangs from the storey above by its last bolt, a little turned away from the tower. */
	static void Dangle(const WallTile& tile, double x, PlacedList& out)
	{
		const Frame bolt = TornParts::On(TornParts::Plumb(tile.At), {0, 0, 0}, 0.10 + 0.5 * Roll(tile, 62), -0.06);
		const double lean = 0.50 + 0.12 * (Roll(tile, 63) - 0.5), c = Exact::Cos(lean), s = Exact::Sin(lean);
		out.push_back({"Street/CedarFrameHung", {tile.At.ToWorld({x, 16, 322}), bolt.X * c - bolt.Z * s, bolt.Y, bolt.X * s + bolt.Z * c}, {1, 1, 1}, {1, 1, 1}, Roll(tile, 64)});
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
