// The outsides of the three towers: models from the outer plane of the walls outwards, and what stands on roofs and terraces.
//
//     std::vector<WallTile> walls; std::vector<DeckTile> decks;   // filled while the towers are built
//     DressTowers(walls, decks, Outdoor);
#pragma once

#include "SkinAlder.h"
#include "SkinBirch.h"
#include "SkinCedar.h"
#include "TowerTorn.h"

namespace PeakCore
{
inline void DressTowers(const std::vector<WallTile>& walls, const std::vector<DeckTile>& decks, PlacedList& out)
{
	for (const WallTile& tile : walls)
	{
		if (tile.Is == WallTile::State::Torn)
		{
			TornTile(tile, out);
			continue;
		}
		switch (tile.Look)
		{
		case TowerLook::Alder: SkinAlder::Dress(tile, out); break;
		case TowerLook::Birch: SkinBirch::Dress(tile, out); break;
		case TowerLook::Cedar: SkinCedar::Dress(tile, out); break;
		}
	}
	for (const DeckTile& deck : decks)
	{
		switch (deck.Look)
		{
		case TowerLook::Alder: SkinAlder::Dress(deck, out); break;
		case TowerLook::Birch: SkinBirch::Dress(deck, out); break;
		case TowerLook::Cedar: SkinCedar::Dress(deck, out); break;
		}
	}
}
}
