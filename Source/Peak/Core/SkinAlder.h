// The outside of Alder, the tower round the court: bronze bars before dark glass, as offices were built in 1967.
// TowerWalls.h says where walls and roofs are, Tools/assets/street/build_alder.py makes the pieces.
#pragma once

#include "TowerWalls.h"

#include <iterator>

namespace PeakCore
{
struct SkinAlder
{
	static void Dress(const WallTile& tile, PlacedList& out)
	{
		const auto put = [&](const char* model) { out.push_back({model, tile.At, {1, 1, 1}, {1, 1, 1}, tile.Seed}); };
		if (const char* wall = WallOf(tile))
		{
			put(wall);
		}
		if (const char* lamps = LampsOf(tile))
		{
			put(lamps);
		}
		if (const char* hangs = BehindTheGlass(tile))
		{
			put(hangs);
		}
		if (tile.Is == State::Open && tile.Storey > 2)
		{
			static constexpr const char* Shards[] = {"Street/AlderShardsA", "Street/AlderShardsB", "Street/AlderShardsC"};
			put(Shards[Pick(tile.Seed, 1, 3)]);
		}
		if (tile.Last)
		{
			put(tile.Left == End::Corner ? "Street/AlderTopCornerLeft" : tile.Right == End::Corner ? "Street/AlderTopCornerRight" : "Street/AlderTop");
		}
	}
	/** Tar paper on the slabs, which would shine in the moonlight without it. */
	static void Dress(const DeckTile& deck, PlacedList& out)
	{
		constexpr double Sheet = 800.0 / 3.0;
		for (int n = 0; n < 9; ++n)
		{
			Placed p;
			p.Model = Pick(deck.Seed, 20 + n, 9) == 0 ? "Street/FrontRoofDeckPatched" : "Street/FrontRoofDeck";
			p.At = deck.At;
			p.At.Origin = deck.At.ToWorld({(n % 3 - 1) * Sheet, (n / 3 - 1) * Sheet, 0.4});
			p.Scale = {Sheet / 300.0, Sheet / 300.0, 1};
			p.Seed = deck.Seed;
			out.push_back(p);
		}
	}

private:
	using State = WallTile::State;
	using End = WallTile::End;

	/** Two halves of a bar meet at each joint between tiles, so a whole tile looks the same everywhere but for the dents in its sheets. */
	static const char* WallOf(const WallTile& tile)
	{
		static constexpr const char* Plain[] = {"Street/AlderWallA", "Street/AlderWallB", "Street/AlderWallC"};
		static constexpr const char* Bent[] = {"Street/AlderOpenA", "Street/AlderOpenB"};
		static constexpr const char* Torn[] = {"Street/AlderStumpA", "Street/AlderStumpB"};
		if (tile.Is == State::Torn)
		{
			return nullptr;
		}
		if (tile.Storey <= 2)
		{
			return FootOf(tile);
		}
		if (tile.Is == State::Stump)
		{
			return tile.Left == End::Corner ? "Street/AlderStumpCornerLeft" : tile.Right == End::Corner ? "Street/AlderStumpCornerRight" : Torn[Pick(tile.Seed, 0, 2)];
		}
		if (tile.Is == State::Door)
		{
			return "Street/AlderDoorTerrace";
		}
		if (tile.Is == State::Blind)
		{
			return tile.Left == End::Corner ? "Street/AlderShutWallCornerLeft" : tile.Right == End::Corner ? "Street/AlderShutWallCornerRight" : "Street/AlderShutWall";
		}
		if (tile.Left != End::GoesOn)
		{
			return tile.Left == End::Corner ? "Street/AlderWallCornerLeft" : "Street/AlderWallNookLeft";
		}
		if (tile.Right != End::GoesOn)
		{
			return tile.Right == End::Corner ? "Street/AlderWallCornerRight" : "Street/AlderWallNookRight";
		}
		if (tile.Shaken && tile.Is == State::Open && Pick(tile.Seed, 2, 10) < 7)
		{
			return Bent[Pick(tile.Seed, 0, 2)];
		}
		return tile.Shaken && Pick(tile.Seed, 2, 10) < 3 ? "Street/AlderLoose" : Plain[Pick(tile.Seed, 0, 3)];
	}
	/** Granite piers through two storeys with glass between them, and the bronze edge over them. */
	static const char* FootOf(const WallTile& tile)
	{
		const int end = tile.Left == End::Corner ? 1 : tile.Right == End::Corner ? 2 : 0;
		static constexpr const char* Foot[] = {"Street/AlderFoot", "Street/AlderFootCornerLeft", "Street/AlderFootCornerRight"};
		static constexpr const char* Hall[] = {"Street/AlderHall", "Street/AlderHallCornerLeft", "Street/AlderHallCornerRight"};
		static constexpr const char* Edge[] = {"Street/AlderEdge", "Street/AlderEdgeCornerLeft", "Street/AlderEdgeCornerRight"};
		if (tile.Storey == 0 && (tile.Is == State::Door || tile.Is == State::Shut))
		{
			return tile.Is == State::Door ? "Street/AlderDoor" : "Street/AlderShut";
		}
		return tile.Storey == 0 ? Foot[end] : tile.Storey == 1 ? Hall[end] : Edge[end];
	}
	/** The light over the doors still burns, the line of light round the foot has gaps. */
	static const char* LampsOf(const WallTile& tile)
	{
		if (tile.Storey == 0 && (tile.Is == State::Door || tile.Is == State::Shut))
		{
			return tile.Is == State::Door ? "Street/AlderDoor:Lamps" : "Street/AlderShut:Lamps";
		}
		if (tile.Storey != 2 || tile.Is == State::Torn || tile.Shaken || Pick(tile.Seed, 3, 10) > 7)
		{
			return nullptr;
		}
		return tile.Left == End::Corner ? "Street/AlderEdgeCornerLeft:Lamps" : tile.Right == End::Corner ? "Street/AlderEdgeCornerRight:Lamps" : "Street/AlderEdge:Lamps";
	}

	/** Office blinds stop in three places, as the architect wanted it. Where people live each window is their own. */
	static const char* BehindTheGlass(const WallTile& tile)
	{
		static constexpr const char* Office[] = {"Street/AlderBlindsA", "Street/AlderBlindsB", "Street/AlderBlindsB", "Street/AlderBlindsC", "Street/AlderBlindsD", "Street/AlderBlindsD", nullptr, nullptr, nullptr};
		static constexpr const char* Flat[] = {"Street/AlderCurtainsA", "Street/AlderCurtainsA", "Street/AlderCurtainsB", "Street/AlderCurtainsC", "Street/AlderCurtainsD", "Street/AlderSill", nullptr, nullptr};
		if (tile.Is != State::Whole || tile.Storey < 2)
		{
			return nullptr;
		}
		if (tile.Shaken && !tile.Home && Pick(tile.Seed, 4, 10) < 4)
		{
			return "Street/AlderBlindsLoose";
		}
		return tile.Home ? Flat[Pick(tile.Seed, 5, std::size(Flat))] : Office[Pick(tile.Seed, 5, std::size(Office))];
	}

	/** One of `count` things. Another `salt` gives a choice that has nothing to do with the first. */
	static size_t Pick(double seed, int salt, size_t count)
	{
		const double turned = seed * 7919.0 + salt * 0.6180339887498949;
		return static_cast<size_t>((turned - std::floor(turned)) * static_cast<double>(count));
	}
};
}
