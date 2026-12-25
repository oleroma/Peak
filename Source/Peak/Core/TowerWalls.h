// How the outer walls of the three towers are cut, and what is left of them after the fall. CityLayout.h builds a tower from boxes:
// floors, columns, parapets, piers and panes. For every 4 m of outer wall it writes down where that is (WallTile), and the same for
// every bay of a roof or a terrace (DeckTile). TowerSkin.h covers them with models. Those stop nobody and nothing, the boxes behind
// them do that, so both keep to the openings of WallPlanOf().
#pragma once

#include "Placed.h"

#include <array>
#include <vector>

namespace PeakCore
{
enum class TowerLook : uint8_t
{
	Alder, // the L at the court: bronze and dark glass, smooth, from the time of the big plazas
	Birch, // steps back three times: pale brick and stone with upright lines, from the thirties
	Cedar  // fell: deep window frames of pale concrete, from the seventies
};

/** Where an outer wall is open. A tile is 400 cm long, measured from its left end as seen from outside. Heights are above the floor. */
struct WallPlan
{
	struct Pier
	{
		double From, To; // solid from the parapet to the lintel
	};

	static constexpr double Tile = 400.0, Ceiling = 335.0;

	double Sill = 90.0;     // the top of the parapet
	double Head = Ceiling;  // the lower edge of the lintel
	double Pane = 2.0;      // the front of a pane lies this far behind the outer plane of the wall
	int PierCount = 0;
	std::array<Pier, 3> Piers{};
};

/**
 * Two windows in a tile where the wall has piers in its middle, one where it has none. Bars between panes are thin and stop no bullet.
 * The hall at the foot of Alder, two storeys high, is glass down to the floor between granite piers.
 */
constexpr WallPlan WallPlanOf(TowerLook look, int storey = 2)
{
	switch (look)
	{
	case TowerLook::Birch: return {90.0, 300.0, 14.0, 3, {{{0.0, 35.0}, {185.0, 215.0}, {365.0, 400.0}}}};
	case TowerLook::Cedar: return {90.0, 305.0, 6.0, 3, {{{0.0, 20.0}, {185.0, 215.0}, {380.0, 400.0}}}};
	case TowerLook::Alder: break;
	}
	return storey < 2 ? WallPlan{10.0, WallPlan::Ceiling, 2.0, 2, {{{0.0, 35.0}, {365.0, 400.0}, {}}}} : WallPlan{};
}

/** The wall round roofs and terraces, above the top of their slab. Its outer face lies in the plane of the wall below. */
inline constexpr double RoofWallHeight = 105.0, RoofWallThickness = 20.0;

/** What stays free in a tile with a door, along the tile and above the floor. */
struct DoorWay
{
	static constexpr double From = 110.0, To = 290.0, Height = 240.0;
};

/** 4 m of the outer wall of one storey. */
struct WallTile
{
	enum class State : uint8_t
	{
		Whole, // parapet, piers and panes
		Open,  // the panes are gone
		Stump, // so are the piers, and what is left of the parapet has a ragged top
		Torn,  // no wall at all: the floor ends at a broken edge
		Blind, // a wall without a window
		Door,  // the way leads through it, at the foot of a tower or onto a terrace. CityLayout.h leaves it open from pier to pier;
		       // the model brings its own boxes (StreetThings.h) and keeps out of DoorWay
		Shut   // a door as well, to the left or right of that one, but it does not open. Its boxes are those of a whole tile
	};
	enum class End : uint8_t
	{
		GoesOn, // the wall goes on in the same plane
		Corner, // it turns away from the one who looks at it
		Nook    // it turns towards them, as in the inner corner of the L
	};

	Frame At;              // the lower left corner as seen from outside, on the floor and on the outer plane: x along the wall, y out, z up
	TowerLook Look = TowerLook::Alder;
	State Is = State::Whole;
	End Left = End::GoesOn, Right = End::GoesOn;
	int Storey = 0;        // 0 at the street
	bool Last = false;     // a roof or a terrace begins above it
	bool Home = false;     // people live behind it: curtains and blinds, not office blinds
	bool Shaken = false;   // beside something torn, or where two towers touch: loose, bent, cracked
	double Seed = 0.0;     // 0 to 1, for what differs from tile to tile
};

/** A bay of 8 x 8 m of a roof or a terrace. */
struct DeckTile
{
	Frame At;              // its middle, on top of the slab
	TowerLook Look = TowerLook::Alder;
	bool Top = false;      // the highest one of its tower: machines, masts, tanks. Otherwise a terrace
	std::array<bool, 4> Edge{}; // where it ends in the open, towards +x, +y, -x and -y. Elsewhere it goes on, or a wall of the tower rises
	bool Shaken = false;
	double Seed = 0.0;
};
}
