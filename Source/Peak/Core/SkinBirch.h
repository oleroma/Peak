// The outside of Birch, the stepped tower of 1931: buff brick piers that run up without a break, cast reliefs between the windows, pale stone
// where it steps back. TowerWalls.h says where walls and roofs are, Tools/assets/street/build_birch.py makes the pieces.
#pragma once

#include "TowerWalls.h"

#include <cmath>

namespace PeakCore
{
struct SkinBirch
{
	static void Dress(const WallTile& tile, PlacedList& out)
	{
		using State = WallTile::State;
		using End = WallTile::End;
		const bool left = tile.Left == End::Corner, right = tile.Right == End::Corner;
		const auto put = [&](const char* model, double x = 0.0)
		{
			out.push_back({model, {tile.At.ToWorld({x, 0, 0}), tile.At.X, tile.At.Y, tile.At.Z}, {1, 1, 1}, {1, 1, 1}, Roll(tile, 30 + static_cast<int>(x))});
		};
		const auto wall = [&] { put(left ? "Street/BirchWallCornerLeft" : right ? "Street/BirchWallCornerRight" : "Street/BirchWall"); };
		const auto piers = [&]
		{
			put(left ? "Street/BirchPierCornerLeft" : "Street/BirchPierLeft");
			put(right ? "Street/BirchPierCornerRight" : "Street/BirchPierRight");
		};
		switch (tile.Is)
		{
		case State::Whole:
			wall();
			put("Street/BirchWindows");
			Shade(tile, 0, out);
			Shade(tile, 1, out);
			break;
		case State::Open: // the sashes are bent, and glass still sits in them
		{
			static constexpr const char* Shot[] = {"Street/BirchShotA", "Street/BirchShotB", "Street/BirchShotC"};
			const int first = static_cast<int>(Roll(tile, 1) * 3.0), next = first + 1 + static_cast<int>(Roll(tile, 2) * 2.0);
			wall();
			put(Shot[first], FirstWindow);
			put(Shot[next % 3], SecondWindow);
			break;
		}
		case State::Stump: // the box behind it is 20 + 55 * Seed high
		{
			const double high = 20.0 + 55.0 * tile.Seed;
			put(high <= 38.0 ? "Street/BirchStumpLow" : high <= 57.0 ? "Street/BirchStumpMid" : "Street/BirchStumpHigh");
			break;
		}
		case State::Blind:
			piers();
			put("Street/BirchBlind");
			break;
		case State::Door:
			piers();
			put("Street/BirchDoor");
			break;
		case State::Shut:
			piers();
			put("Street/BirchDoorShut");
			break;
		case State::Torn: break; // TowerTorn.h
		}
		if (tile.Last)
		{
			put(left ? "Street/BirchBandCornerLeft" : right ? "Street/BirchBandCornerRight" : "Street/BirchBand");
		}
	}

	static void Dress(const DeckTile& deck, PlacedList& out)
	{
		const Vec3 ways[] = {deck.At.X, deck.At.Y, deck.At.X * -1.0, deck.At.Y * -1.0};
		const auto put = [&](const char* model, const Vec3& at, const Vec3& x, const Vec3& y) { out.push_back({model, {deck.At.ToWorld(at), x, y, deck.At.Z}, {1, 1, 1}, {1, 1, 1}, deck.Seed}); };
		if (deck.Top)
		{
			// The highest roof has four bays. Each carries a quarter of the crown, turned to its own two edges.
			for (size_t n = 0; n < 4; ++n)
			{
				if (deck.Edge[n] && deck.Edge[(n + 1) % 4] && !deck.Edge[(n + 2) % 4])
				{
					put("Street/BirchCrown", {0, 0, 0}, ways[n], ways[(n + 1) % 4]);
					put("Street/BirchCrown:Lamps", {0, 0, 0}, ways[n], ways[(n + 1) % 4]);
					if (n == 0)
					{
						put("Street/BirchMast", {-400, -400, 0}, ways[0], ways[1]);
						put("Street/BirchMast:Lamps", {-400, -400, 0}, ways[0], ways[1]);
					}
				}
			}
			return;
		}
		put("Street/BirchDeck", {0, 0, 0}, ways[0], ways[1]);
		// Along the parapet stand boxes with shrubs, and a bench here and there. The middle stays free.
		for (size_t n = 0; n < 4; ++n)
		{
			for (int side = -1; deck.Edge[n] && side <= 1; side += 2)
			{
				const double luck = Roll(deck.Seed, static_cast<int>(n) * 2 + side + 3);
				const bool corner = deck.Edge[(n + (side > 0 ? 1 : 3)) % 4];
				if (luck < 0.72)
				{
					const Vec3 outwards = n == 0 ? Vec3{1, 0, 0} : n == 1 ? Vec3{0, 1, 0} : n == 2 ? Vec3{-1, 0, 0} : Vec3{0, -1, 0}, along = {-outwards.y, outwards.x, 0};
					const bool bench = luck < 0.16;
					put(bench ? "Street/Bench" : "Street/Planter", outwards * (bench ? 318.0 : 348.0) + along * (side * (corner ? 170.0 : 200.0)), ways[(n + 1) % 4], ways[(n + 2) % 4]);
				}
			}
		}
	}

private:
	static constexpr double FirstWindow = 35.0, SecondWindow = 215.0; // their left edges, as in WallPlanOf

	/** A roller blind behind a window, or none. Where somebody can be, they end above 205, so nobody hides behind them. */
	static void Shade(const WallTile& tile, int window, PlacedList& out)
	{
		static constexpr Vec3 Cloths[] = {{1.0, 1.0, 1.0}, {1.0, 0.95, 0.82}, {0.86, 0.80, 0.66}, {0.62, 0.70, 0.58}};
		static constexpr double High[] = {24, 40, 58, 74, 88}, Low[] = {30, 62, 98, 104, 150, 196};
		const double luck = Roll(tile, 5 + window);
		if (luck < (tile.Shaken ? 0.6 : 0.3))
		{
			return;
		}
		const double pick = Roll(tile, 7 + window), drop = tile.Storey >= 11 ? High[static_cast<size_t>(pick * 5.0)] : Low[static_cast<size_t>(pick * 6.0)];
		const Frame at{tile.At.ToWorld({window == 0 ? FirstWindow : SecondWindow, 0, 297}), tile.At.X, tile.At.Y, tile.At.Z};
		out.push_back({"Street/BirchShade", at, {1, 1, drop / 100.0}, Cloths[static_cast<size_t>(Roll(tile, 9) * 4.0)], Roll(tile, 11 + window)});
	}

	/** 0 to 1, always the same for one seed and one question. */
	static double Roll(const WallTile& tile, int question) { return Roll(tile.Seed, question); }
	static double Roll(double seed, int question)
	{
		const double much = (seed + 0.0173) * (571.0 + 83.17 * question);
		return much - std::floor(much);
	}
};
}
