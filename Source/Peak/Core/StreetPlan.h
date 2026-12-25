// The ground plan of the streets around the three towers: where the square ends, which streets lead away and in what rows
// the houses stand. Nothing is built here, CityLayout does that in StreetLayout.h.
//
//        north row, 270 m of houses that look south
//    ════════════════════════════════════════════════════
//      north street, one way to the east
//    ───────────┐                              ┌─────────
//    west block │   the square, with Alder,    │ east block
//               │   Cedar and Birch on it      │
//    ───────────┘                              └─────────
//      south street, one way to the west
//    ════════════════════════════════════════════════════
//        south row, looks north
//
// World axes as everywhere: x east, y south, z up, centimetres.
#pragma once

#include <vector>

#include "Frame.h"

namespace PeakCore
{
struct StreetPlan
{
	static constexpr double Ground = -2.0;     // the top of the road and of the square
	static constexpr double Pavement = 10.0;   // the top of the pavements along the houses
	static constexpr double PavementWidth = 250.0, Kerb = 16.0;
	static constexpr double Wall = 3400.0;     // how far north and south of the middle the two long rows stand
	static constexpr double Inner = 1150.0;    // the west and the east block look at the two streets from here
	static constexpr double Square = 1400.0;   // the paved square ends here and the road begins
	static constexpr double Beyond = 8000.0;   // how far the streets go on past the square
	static constexpr double Depth = 1200.0;    // of a house in the long rows

	/** The fronts that close the square. They stand a road and a pavement away from the outer towers and move with them. */
	double West = -5000.0, East = 6300.0;
	/** The paved square itself. */
	double SquareWest = -3930.0, SquareEast = 5190.0;

	static StreetPlan Around(double alder, double birch, double halfTower)
	{
		StreetPlan plan;
		plan.West = alder - halfTower - 1370.0;
		plan.East = birch + halfTower + 1410.0;
		plan.SquareWest = alder - halfTower - 300.0;
		plan.SquareEast = birch + halfTower + 300.0;
		return plan;
	}

	double FarWest() const { return West - Beyond; }
	double FarEast() const { return East + Beyond; }

	/** Houses side by side. The frame stands at the left end as seen from the street, at the foot of the wall: x along it, y towards the street. */
	struct Row
	{
		enum class Place : uint8_t { North, South, WestSquare, WestNorth, WestSouth, EastSquare, EastNorth, EastSouth };
		Place Where;
		Frame Start;
		double Length = 0.0, Depth = 0.0;
		unsigned Seed = 0;
	};

	std::vector<Row> Rows() const
	{
		const auto row = [](Row::Place where, double x, double y, const Vec3& street, double length, double depth, unsigned seed)
		{
			return Row{where, {{x, y, Pavement}, Cross(street, {0, 0, 1}), street, {0, 0, 1}}, length, depth, seed};
		};
		const Vec3 north{0, -1, 0}, south{0, 1, 0}, west{-1, 0, 0}, east{1, 0, 0};
		// Walls that meet at a corner stand two centimetres apart, or one would shine through the other.
		constexpr double Step = 2.0;
		return {
			row(Row::Place::North, FarWest(), -Wall, south, FarEast() - FarWest(), Depth, 11),
			row(Row::Place::South, FarEast(), Wall, north, FarEast() - FarWest(), Depth, 23),
			row(Row::Place::WestSquare, West + Step, Inner, east, Inner * 2.0, Depth, 31),
			row(Row::Place::WestNorth, West, -Inner, north, Beyond, Inner, 37),
			row(Row::Place::WestSouth, FarWest(), Inner, south, Beyond, Inner, 41),
			row(Row::Place::EastSquare, East - Step, -Inner, west, Inner * 2.0, Depth, 43),
			row(Row::Place::EastNorth, FarEast(), -Inner, north, Beyond, Inner, 47),
			row(Row::Place::EastSouth, East, Inner, south, Beyond, Inner, 53)};
	}

	/** On one of the two streets, on the ways that link them in the west and the east, or on the square. */
	bool OnPlot(double x, double y, double margin = 0.0) const
	{
		return x > West - margin && x < East + margin && std::fabs(y) < Wall + margin;
	}
	bool InStreet(double x, double y) const { return std::fabs(y) > Inner && std::fabs(y) < Wall && x > FarWest() && x < FarEast(); }
};
}
