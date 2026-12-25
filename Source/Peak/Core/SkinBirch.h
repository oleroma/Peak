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
	static void Dress(const DeckTile&, PlacedList&) {}

private:
	static constexpr double FirstWindow = 35.0, SecondWindow = 215.0; // their left edges, as in WallPlanOf

	/** 0 to 1, always the same for one tile and one question. */
	static double Roll(const WallTile& tile, int question)
	{
		const double much = (tile.Seed + 0.0173) * (571.0 + 83.17 * question);
		return much - std::floor(much);
	}
};
}
