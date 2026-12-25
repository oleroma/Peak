// The ground plan of the city around the towers: straight streets of any direction, the blocks they leave between them, the
// bases of the towers, and the rows of houses along the blocks. Nothing is built here, CityLayout does that in StreetLayout.h.
//
// To move a tower or a street, change InARow() or write another function like it. Blocks, rows of houses, kerbs, crossings,
// lamps, traffic and the end of the player's world all follow from the streets and the bases.
//
// World axes as everywhere: x east, y south, z up, centimetres. The corners of an outline go round it so that whoever stands
// outside and looks at one of its sides has the first corner of that side on the left.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "Frame.h"

namespace PeakCore
{
using Footprint = std::vector<Vec3>;

/** Out of an outline, square to the side that runs this way. It is also to the right of whoever walks this way. */
constexpr Vec3 Outwards(const Vec3& along) { return {-along.y, along.x, 0}; }

/** In square centimetres, negative when the corners go round the wrong way. */
inline double Area(const Footprint& shape)
{
	double twice = 0.0;
	for (size_t i = 0; i < shape.size(); ++i)
	{
		const Vec3 &a = shape[i], &b = shape[(i + 1) % shape.size()];
		twice += b.x * a.y - a.x * b.y;
	}
	return twice * 0.5;
}

/** Whether a spot lies in an outline of any shape, or this near to it. With a negative margin it has to be that far inside. */
inline bool Inside(const Footprint& shape, const Vec3& p, double margin = 0.0)
{
	bool in = false;
	double nearest = 1e30;
	for (size_t i = 0, j = shape.size() - 1; i < shape.size(); j = i++)
	{
		const Vec3 a{shape[j].x, shape[j].y, 0}, b{shape[i].x, shape[i].y, 0}, way = b - a;
		if ((a.y > p.y) != (b.y > p.y) && p.x < a.x + way.x * (p.y - a.y) / way.y)
		{
			in = !in;
		}
		const Vec3 q{p.x, p.y, 0};
		nearest = std::min(nearest, Length(a + way * Clamp(Dot(q - a, way) / std::max(Dot(way, way), 1e-9), 0.0, 1.0) - q));
	}
	return margin >= 0.0 ? in || nearest < margin : in && nearest > -margin;
}

struct StreetPlan
{
	static constexpr double Ground = -14.0;   // the top of the road
	static constexpr double Pavement = -2.0;  // the top of pavements and squares. The floors of the towers begin at 0
	static constexpr double Kerb = 16.0;      // the width of its stone
	static constexpr double Bend = 300.0;     // how wide the kerb turns at a corner
	static constexpr double Depth = 1200.0;   // of a house that has the room
	static constexpr double Alley = 500.0;    // left free between a house and a tower
	static constexpr double Nose = 480.0;     // the front of a house in the tip of a wedge
	static constexpr double Mouth = 450.0;    // how far one can walk into a street that leads away
	static constexpr double LaneWidth = 345.0;
	static constexpr double LampsApart = 2200.0;

	/** A street reaches from fronts to fronts. One that begins or ends in the middle of another leads into it. */
	struct Street
	{
		Vec3 From, To;         // its middle
		double Half = 900.0;   // from there to the fronts
		double Walk = 350.0;   // the pavement on each side
		bool OneWay = true;    // everybody drives from From to To. Otherwise both ways, each on the right
		double Traffic = 1.0;  // the share of cars that is there
		double Lamps = 550.0;  // the first lamp on the left. Those on the right stand between those on the left

		Vec3 Along() const { return Normalized({To.x - From.x, To.y - From.y, 0}, {1, 0, 0}); }
		double Length() const { return Exact::Hypot(To.x - From.x, To.y - From.y); }
		/** From its middle to the kerb. */
		double Road() const { return Half - Walk; }
		/** The middles of its lanes, seen from its own middle, from left to right. The first and the last are for parking. */
		std::vector<double> Lanes() const
		{
			std::vector<double> lanes{110.0 - Road()};
			const int moving = std::max(static_cast<int>(2.0 * (Road() - 230.0) / LaneWidth), 1);
			for (int n = 0; n < moving; ++n)
			{
				lanes.push_back((n - (moving - 1) * 0.5) * LaneWidth);
			}
			lanes.push_back(Road() - 110.0);
			return lanes;
		}
		/** x along it from its beginning, y to the right of its middle, on the road. */
		Frame Axes() const { return {{From.x, From.y, Ground}, Along(), Outwards(Along()), {0, 0, 1}}; }
		Footprint Shape() const
		{
			const Frame f = Axes();
			const double length = Length();
			return {f.ToWorld({0, -Half, 0}), f.ToWorld({0, Half, 0}), f.ToWorld({length, Half, 0}), f.ToWorld({length, -Half, 0})};
		}
	};

	/** What lies between streets, up to the walls of the houses. Always convex. */
	struct CityBlock
	{
		struct Corner
		{
			Vec3 At;
			int Street = -1; // that the side from here to the next corner looks at. Negative where only the plan ends
		};
		std::vector<Corner> Corners;
		bool Square = false; // paved, and without houses

		int Sides() const { return static_cast<int>(Corners.size()); }
		int After(int side) const { return (side + 1) % Sides(); }
		int Before(int side) const { return (side + Sides() - 1) % Sides(); }
		const Vec3& At(int side) const { return Corners[static_cast<size_t>(side)].At; }
		int StreetOf(int side) const { return Corners[static_cast<size_t>(side)].Street; }
		double LengthOf(int side) const { return Length(At(After(side)) - At(side)); }
		Vec3 Along(int side) const { return Normalized(At(After(side)) - At(side), {1, 0, 0}); }
		/** At the first corner of a side, at the foot of the wall: x along it, y out to the street. */
		Frame Axes(int side) const { return {{At(side).x, At(side).y, Pavement}, Along(side), Outwards(Along(side)), {0, 0, 1}}; }
		Footprint Shape() const
		{
			Footprint shape;
			for (const Corner& c : Corners)
			{
				shape.push_back(c.At);
			}
			return shape;
		}
	};

	/** Houses side by side. */
	struct Row
	{
		int Block = 0, Side = 0;
		double From = 0.0, Length = 0.0;                // along the side of the block
		bool RoundLeft = false, RoundRight = false;     // the first or the last house stands at a corner and has a front there too
		unsigned Seed = 0;
	};

	/** A round heap of rubble. */
	struct Heap { Vec3 At; double Width = 800.0, Height = 300.0; };
	/** A square tower that toppled: the middle of its foot, its axes and half a side, where it leans, how far its lowest floors were pushed out there. */
	struct Wreck { Frame Foot; double Half = 1200.0; Vec3 Way{1, 0, 0}; double Reach = 900.0; };

	std::vector<Street> Streets;
	Footprint Whole;                 // everything that is built. Convex
	std::vector<CityBlock> Blocks;
	std::vector<Footprint> Towers;   // the bases of all that stand or stood
	std::vector<Footprint> Fallen;   // where a tower came down: nothing that stood there is left
	std::vector<Footprint> Kept;     // but here the way leads through
	std::vector<Heap> Heaps;
	std::vector<Wreck> Wrecks;
	Footprint Play;                  // the player's world. Convex
	Frame Last;                    // on the road where the way ends: x the way to go, y from the middle of the street to its right
	/** Tables 2.6 m apart along x, in the parking lane or on the pavement. */
	struct Cafe { Frame First; int Tables = 7; };
	std::vector<Cafe> Cafes;

	/** The three towers on one line, from west to east. A street in the north and one in the south pass the square they stand on. */
	static StreetPlan InARow(double west, double east, double halfTower)
	{
		constexpr double Wall = 3400.0, Inner = 1150.0, Beyond = 8000.0;
		const double left = west - halfTower - 1370.0, right = east + halfTower + 1410.0; // the fronts that look at the square
		const double from = left - Beyond, to = right + Beyond;
		StreetPlan plan;
		const auto street = [&plan](double x0, double y0, double x1, double y1, double half, double traffic, double lamps)
		{
			Street s;
			s.From = {x0, y0, 0};
			s.To = {x1, y1, 0};
			s.Half = half;
			s.Walk = 250.0;
			s.Traffic = traffic;
			s.Lamps = lamps;
			plan.Streets.push_back(s);
		};
		constexpr double Middle = (Wall + Inner) * 0.5, Half = (Wall - Inner) * 0.5;
		street(from, -Middle, to, -Middle, Half, 1.0, 800);
		street(to, Middle, from, Middle, Half, 1.0, 1200);
		street(left + 660, Middle, left + 660, -Middle, 660, 0.0, 1e6);
		street(right - 680, -Middle, right - 680, Middle, 680, 0.0, 1e6);
		for (const double x : {west, (west + east) * 0.5, east})
		{
			plan.Towers.push_back(Box(x - halfTower, -halfTower, x + halfTower, halfTower));
		}
		plan.CutBlocks(Box(from, -Wall - Depth, to, Wall + Depth));
		plan.MakeSquare({(west + east) * 0.5, 0, 0});
		plan.Fallen = {Box(west + halfTower + 80, -1700, east - halfTower - 150, 1700)};
		plan.Kept = {Box(west + halfTower + 80, -100, 1100, 500)};
		plan.Play = Box(left - Mouth, -Wall, right + Mouth, Wall);
		plan.Last = {{0, -Middle, Ground}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
		plan.Cafes = {{{{-1200, -2980, Ground}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, 7}, {{{1500, 2980, Ground}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, 7}};
		return plan;
	}

	/**
	 * The layout Olex chose on 2026-12-25. An L-shaped tower with a paved court, one more in the north, and between them the
	 * junction the third fell into. The way leads out of the court, over the next crossing and south along an avenue, with
	 * all three towers behind. There a wedge of houses splits the avenue from a street that leaves it at an angle.
	 *
	 *                  │ north
	 *     ─── west ────┼──── east ───
	 *      L and court │ fallen one
	 *     ─────────────┼─── cross ───
	 *               ╱  │
	 *        slant ╱   │ avenue
	 */
	static StreetPlan TheCorner(const Footprint& north = {{-1552, -5166, 0}, {-1218, -2789, 0}, {2744, -3346, 0}, {2410, -5723, 0}})
	{
		StreetPlan plan;
		plan.Towers = {
			{{-6600, -1800, 0}, {-6600, 2200, 0}, {-5000, 2200, 0}, {-5000, -200, 0}, {-2600, -200, 0}, {-2600, -1800, 0}},
			Box(-1200, -1200, 1200, 1200), north};
		const Vec3 northWest{-1551, -5166, 0}, southWest{-1217, -2789, 0}, southEast{1951, -3234, 0}; // along the walls of the last
		constexpr double Rim = 17000.0, Cross = 3000.0, Slant = 40.0 * DegToRad;
		const Vec3 junction{-1900, -2600, 0}, crossing{-1900, Cross, 0}, slant{-2858, Cross, 0};
		const auto street = [&plan](const Vec3& from, const Vec3& to, double width, double walk, double traffic, bool oneWay = true)
		{
			Street s;
			s.From = from;
			s.To = to;
			s.Half = width * 0.5;
			s.Walk = walk;
			s.Traffic = traffic;
			s.OneWay = oneWay;
			plan.Streets.push_back(s);
		};
		// Along the walls of the towers. The two that begin at the northern one take its angle.
		const Vec3 up = Normalized(northWest - southWest), along = Normalized(southEast - southWest);
		const Vec3 besideWest = southWest - Outwards(up) * 700.0, besideSouth = southWest + Outwards(along) * 780.0;
		street({-Rim, junction.y, 0}, junction, 1600, 330, 1.0);
		street(junction, crossing, 1400, 300, 0.7);
		street(junction, besideWest + up * ((-Rim - besideWest.y) / up.y), 1400, 300, 1.0);
		street(besideSouth + along * ((junction.x - besideSouth.x) / along.x), besideSouth + along * ((Rim - besideSouth.x) / along.x), 1560, 330, 1.0);
		street({Rim, Cross, 0}, {-Rim, Cross, 0}, 1600, 330, 1.0);
		street(crossing, {crossing.x, Rim, 0}, 2250, 250, 1.0);                                         // the avenue
		street(slant, slant + Vec3{-Exact::Sin(Slant), Exact::Cos(Slant), 0} * ((Rim - Cross) / Exact::Cos(Slant)), 1800, 360, 1.0);
		// The rest of the grid.
		street({-7800, Rim, 0}, {-7800, -Rim, 0}, 2400, 450, 1.0);
		street({6500, -Rim, 0}, {6500, Rim, 0}, 2400, 450, 1.0);
		street({-Rim, -7600, 0}, {Rim, -7600, 0}, 1600, 330, 1.0);
		street({Rim, -13200, 0}, {-Rim, -13200, 0}, 1600, 330, 1.0);
		street({-Rim, 10400, 0}, {Rim, 10400, 0}, 1600, 330, 1.0);
		street({14300, Rim, 0}, {14300, -Rim, 0}, 1800, 380, 1.0);
		street({-14800, -Rim, 0}, {-14800, Rim, 0}, 1800, 380, 1.0);
		plan.CutBlocks(Box(-Rim, -Rim, Rim, Rim));
		plan.MakeSquare({-3800, 1000, 0});
		plan.Fallen = {{{-2700, -1736, 0}, {-1700, 1300, 0}, {-500, 2000, 0}, {2100, 2000, 0}, {2000, -1200, 0}, {900, -2300, 0}, {-1700, -4100, 0}, {-2500, -4000, 0}}};
		plan.Kept = {Box(-2700, -400, -1900, Cross + 1400)};
		// It broke off above its first floors and leans to the north-west, on the corners of both others.
		Wreck wreck;
		wreck.Way = {-0.68, -0.73, 0};
		plan.Wrecks = {wreck};
		// Below the corners it struck, high up.
		plan.Heaps = {{{-2480, -2330, 0}, 760, 250}, {{-1330, -2600, 0}, 700, 230}, {{-1950, -3350, 0}, 420, 140}};
		plan.Play = {{-5600, -4800, 0}, {-5600, 4600, 0}, {-3300, 8700, 0}, {-500, 8700, 0}, {3200, 4200, 0}, {3200, -4200, 0}, {800, -5500, 0}, {-3000, -5700, 0}};
		plan.Last = {{crossing.x, 7200, Ground}, {0, 1, 0}, {-1, 0, 0}, {0, 0, 1}};
		plan.Cafes = {{{plan.Last.ToWorld({-880, -935, Pavement - Ground}), {0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}, 4}}; // outside the deli and the coffee shop
		return plan;
	}

	static Footprint Box(double x0, double y0, double x1, double y1) { return {{x0, y0, 0}, {x0, y1, 0}, {x1, y1, 0}, {x1, y0, 0}}; }

	/**
	 * What the streets leave of this piece of ground. To be called once all streets are there. Every stretch of ground that hangs
	 * together is a block, and the fronts of the streets that touch it are its sides. A street may bend at a crossing as long as
	 * no block gets a corner that points inwards.
	 */
	void CutBlocks(const Footprint& ground)
	{
		constexpr double Cell = 100.0;
		Whole = ground;
		Vec3 low{1e30, 1e30, 0}, high{-1e30, -1e30, 0};
		for (const Vec3& at : ground)
		{
			low = {std::min(low.x, at.x), std::min(low.y, at.y), 0};
			high = {std::max(high.x, at.x), std::max(high.y, at.y), 0};
		}
		const int wide = static_cast<int>((high.x - low.x) / Cell), deep = static_cast<int>((high.y - low.y) / Cell);
		const auto middle = [&](int cell) { return low + Vec3{(cell % wide + 0.5) * Cell, (cell / wide + 0.5) * Cell, 0}; };
		std::vector<char> done(static_cast<size_t>(wide) * static_cast<size_t>(deep));
		for (int cell = 0; cell < wide * deep; ++cell)
		{
			done[static_cast<size_t>(cell)] = !Inside(ground, middle(cell)) || OnStreet(middle(cell));
		}
		Blocks.clear();
		for (int first = 0; first < wide * deep; ++first)
		{
			if (done[static_cast<size_t>(first)])
			{
				continue;
			}
			std::vector<int> open{first}, touches(Streets.size() * 2);
			done[static_cast<size_t>(first)] = true;
			while (!open.empty())
			{
				const int cell = open.back(), x = cell % wide, y = cell / wide;
				open.pop_back();
				for (const std::pair<int, int>& way : {std::pair<int, int>{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
				{
					const int nx = x + way.first, ny = y + way.second, next = ny * wide + nx;
					if (nx < 0 || ny < 0 || nx >= wide || ny >= deep)
					{
						continue;
					}
					if (!done[static_cast<size_t>(next)])
					{
						done[static_cast<size_t>(next)] = true;
						open.push_back(next);
					}
					for (size_t s = 0; s < Streets.size(); ++s)
					{
						const Vec3 at = Streets[s].Axes().ToLocal(middle(next)), from = Streets[s].Axes().ToLocal(middle(cell));
						if (at.x > 0 && at.x < Streets[s].Length() && std::fabs(at.y) < Streets[s].Half && std::fabs(from.y) >= Streets[s].Half)
						{
							++touches[s * 2 + (from.y > 0 ? 1 : 0)];
						}
					}
				}
			}
			CityBlock block;
			for (const Vec3& at : ground)
			{
				block.Corners.push_back({at, -1});
			}
			for (size_t s = 0; s < touches.size() && block.Sides() > 2; ++s)
			{
				if (touches[s] > 2)
				{
					const Street& street = Streets[s / 2];
					const Vec3 out = Outwards(street.Along()) * (s % 2 == 0 ? 1.0 : -1.0);
					block = Without(block, street.From - out * street.Half, out, static_cast<int>(s / 2));
				}
			}
			if (block.Sides() > 2 && Area(block.Shape()) > 4e5) // less is an island for a sign
			{
				CutNoses(block);
				Blocks.push_back(block);
			}
		}
	}

	/** Nobody built on the block with this spot. */
	void MakeSquare(const Vec3& at)
	{
		for (CityBlock& block : Blocks)
		{
			block.Square |= Inside(block.Shape(), at);
		}
	}

	/** All rows, as far as the towers leave room for them. */
	std::vector<Row> Rows() const
	{
		std::vector<Row> rows;
		for (size_t b = 0; b < Blocks.size(); ++b)
		{
			const CityBlock& block = Blocks[b];
			for (int side = 0; side < block.Sides() && !block.Square; ++side)
			{
				if (block.StreetOf(side) < 0)
				{
					continue;
				}
				constexpr double Step = 50.0;
				const double length = block.LengthOf(side);
				double from = -1.0;
				for (double s = 0.0; ; s = std::min(s + Step, length))
				{
					const bool free = !TowerBehind(block, side, s);
					if (free && from < 0.0)
					{
						from = s;
					}
					if (from >= 0.0 && (!free || s >= length))
					{
						const double to = free ? s : s - Step;
						Row row;
						row.Block = static_cast<int>(b);
						row.Side = side;
						row.From = from;
						row.Length = to - from;
						row.RoundLeft = from <= 0.0 && block.StreetOf(block.Before(side)) >= 0 && !TowerBehind(block, block.Before(side), block.LengthOf(block.Before(side)));
						row.RoundRight = to >= length && block.StreetOf(block.After(side)) >= 0 && !TowerBehind(block, block.After(side), 0.0);
						row.Seed = 11u + static_cast<unsigned>(rows.size()) * 13u;
						if (row.Length > 700.0 || row.Length >= length)
						{
							rows.push_back(row);
						}
						from = -1.0;
					}
					if (s >= length)
					{
						break;
					}
				}
			}
		}
		return rows;
	}

	/** Behind a front between two places of a side: how deep it goes before the wall of another front, or an alley beside a tower, comes this near. */
	double RoomBehind(const CityBlock& block, int side, double from, double to, double wall) const
	{
		const Frame f = block.Axes(side);
		double room = 1e9;
		for (int other = 0; other < block.Sides(); ++other)
		{
			const Frame g = block.Axes(other);
			const double turn = Dot(f.Y, g.Y), kept = block.StreetOf(other) < 0 ? 0.0 : wall;
			for (const double s : {from, to})
			{
				const double away = -g.ToLocal(f.ToWorld({s, 0, 0})).y;
				if (other != side && turn < -1e-6)
				{
					room = std::min(room, (away - kept) / -turn);
				}
			}
		}
		for (double depth = 100.0; depth < std::min(room, Depth * 2.0); depth += 100.0)
		{
			for (double s = from; s < to + 200.0; s += 200.0)
			{
				if (InTower(f.ToWorld({std::min(s, to), -depth, 0}), Alley * 0.5))
				{
					return depth - 100.0;
				}
			}
		}
		return room;
	}

	/** How deep the house between two places of a side is. Where a block is thinner than two houses it goes through and has a front on both streets. */
	struct Size { double Depth = 0.0; bool Through = false; };
	Size HouseBehind(const CityBlock& block, int side, double from, double to) const
	{
		Size size{std::min(Depth, RoomBehind(block, side, from, to, 0.0)), false};
		const Frame f = block.Axes(side);
		for (int other = 0; other < block.Sides(); ++other)
		{
			const Frame g = block.Axes(other);
			const double turn = Dot(f.Y, g.Y);
			if (other == side || turn > -1e-6 || block.StreetOf(other) < 0)
			{
				continue;
			}
			const double across = std::min(-g.ToLocal(f.ToWorld({from, 0, 0})).y, -g.ToLocal(f.ToWorld({to, 0, 0})).y) / -turn;
			if (across < 1500.0)
			{
				return {Depth, true};
			}
			size.Depth = std::min(size.Depth, across * 0.5);
		}
		return size;
	}

	/** Boxes behind a stretch of a side, from the wall inwards. Together they fill it even where another side cuts it off at an angle. */
	struct Piece { double From, To, Depth; };
	void Fill(const CityBlock& block, int side, double from, double to, double wall, double depth, double finest, std::vector<Piece>& pieces) const
	{
		const double room = RoomBehind(block, side, from, to, wall);
		if (room < depth && to - from > finest)
		{
			Fill(block, side, from, (from + to) * 0.5, wall, depth, finest, pieces);
			Fill(block, side, (from + to) * 0.5, to, wall, depth, finest, pieces);
		}
		else if (std::min(room, depth) > wall + 10.0)
		{
			pieces.push_back({from, to, std::min(room, depth)});
		}
	}

	/** How far from a corner of a side a wall has to stay that runs this far behind both fronts. */
	static double Inset(const CityBlock& block, int side, bool atEnd, double wall)
	{
		const int other = atEnd ? block.After(side) : block.Before(side);
		if (block.StreetOf(other) < 0)
		{
			return 0.0;
		}
		const double turn = Dot(block.Along(side), block.Along(other));
		return wall * std::sqrt(std::max(1.0 - turn, 0.0) / std::max(1.0 + turn, 1e-3)); // the tangent of half the angle
	}

	bool InTower(const Vec3& p, double margin) const
	{
		return std::any_of(Towers.begin(), Towers.end(), [&](const Footprint& base) { return Inside(base, p, margin); });
	}
	/** Where a tower came down, but not on the way through. */
	bool InWreckage(const Vec3& p, double margin = 0.0) const
	{
		return std::any_of(Fallen.begin(), Fallen.end(), [&](const Footprint& area) { return Inside(area, p, margin); });
	}
	bool OnStreet(const Vec3& p, double margin = 0.0) const { return StreetAt(p, margin) >= 0; }
	/** Any street but this one, or -1. */
	int StreetAt(const Vec3& p, double margin = 0.0, int except = -1) const
	{
		for (size_t s = 0; s < Streets.size(); ++s)
		{
			const Vec3 at = Streets[s].Axes().ToLocal(p);
			if (static_cast<int>(s) != except && at.x > -margin && at.x < Streets[s].Length() + margin && std::fabs(at.y) < Streets[s].Half + margin)
			{
				return static_cast<int>(s);
			}
		}
		return -1;
	}
	/** The pavement before a side of a block, 0 where no street runs. */
	double WalkOf(const CityBlock& block, int side) const { return block.StreetOf(side) < 0 ? 0.0 : Streets[static_cast<size_t>(block.StreetOf(side))].Walk; }
	/** The spot around which the kerb turns at a corner of a block. It lies as far behind both kerbs as the bend is wide. */
	Vec3 Pivot(const CityBlock& block, int corner) const
	{
		const int before = block.Before(corner);
		const Vec3 a = Outwards(block.Along(before)), b = Outwards(block.Along(corner));
		const double da = WalkOf(block, before) - Bend, db = WalkOf(block, corner) - Bend, whole = a.x * b.y - a.y * b.x;
		return {block.At(corner).x + (da * b.y - db * a.y) / whole, block.At(corner).y + (a.x * db - b.x * da) / whole, Pavement};
	}
	/** On a block or on the pavement around it, up to the kerb. */
	bool OnPavement(const Vec3& p) const
	{
		return std::any_of(Blocks.begin(), Blocks.end(), [&](const CityBlock& block)
		{
			for (int side = 0; side < block.Sides(); ++side)
			{
				const Frame f = block.Axes(side);
				const double walk = WalkOf(block, side);
				if (f.ToLocal(p).y > walk)
				{
					return false;
				}
				if (walk > 0.0 && WalkOf(block, block.Before(side)) > 0.0)
				{
					// Beyond the pivot, on the way to the corner, only what the bend leaves.
					const Vec3 pivot = Pivot(block, side), off{p.x - pivot.x, p.y - pivot.y, 0}, before = block.Along(block.Before(side));
					if (Dot(off, before) > 0.0 && Dot(off, f.X) < 0.0 && Length(off) > Bend)
					{
						return false;
					}
				}
			}
			return true;
		});
	}
	/** The top of the road or of the pavement. */
	double HeightAt(const Vec3& p) const { return OnStreet(p) && !OnPavement(p) ? Ground : Pavement; }
	/** On a street, on a square, or between the houses and a tower. */
	bool IsOpen(const Vec3& p) const
	{
		return OnStreet(p) || std::any_of(Blocks.begin(), Blocks.end(), [&](const CityBlock& block) { return IsPaved(block) && Inside(block.Shape(), p); });
	}
	/** A square, or a block a tower stands on. */
	bool IsPaved(const CityBlock& block) const
	{
		return block.Square || std::any_of(Towers.begin(), Towers.end(), [&](const Footprint& base) { return Inside(block.Shape(), Middle(base)); });
	}

	static Vec3 Middle(const Footprint& shape)
	{
		Vec3 sum;
		for (const Vec3& at : shape)
		{
			sum += at;
		}
		return sum * (1.0 / static_cast<double>(shape.size()));
	}

	/** The ground a shape and a block share. The shape has to be convex as well. */
	static Footprint Common(const Footprint& shape, const CityBlock& block)
	{
		CityBlock left;
		for (const Vec3& at : shape)
		{
			left.Corners.push_back({at, -1});
		}
		for (int side = 0; side < block.Sides() && left.Sides() > 2; ++side)
		{
			left = Without(left, block.At(side), Outwards(block.Along(side)), -1);
		}
		return left.Sides() > 2 ? left.Shape() : Footprint{};
	}

	/** Cuts away what lies beyond a line, given by a place on it and the way over it. The new side looks at this street. */
	static CityBlock Without(const CityBlock& block, const Vec3& on, const Vec3& over, int street)
	{
		CityBlock left;
		left.Square = block.Square;
		const auto add = [&left](const Vec3& at, int looksAt)
		{
			if (!left.Corners.empty() && Length(left.Corners.back().At - at) < 1.0)
			{
				left.Corners.back().Street = looksAt; // the side between them is too short to be one
				return;
			}
			left.Corners.push_back({at, looksAt});
		};
		for (int i = 0; i < block.Sides(); ++i)
		{
			const Vec3 &a = block.At(i), &b = block.At(block.After(i));
			const double da = Dot(a - on, over), db = Dot(b - on, over);
			if (da <= 0.0)
			{
				add(a, block.StreetOf(i));
				if (db > 0.0)
				{
					add(a + (b - a) * (da / (da - db)), street);
				}
			}
			else if (db < 0.0)
			{
				add(a + (b - a) * (da / (da - db)), block.StreetOf(i));
			}
		}
		if (left.Corners.size() > 1 && Length(left.Corners.back().At - left.Corners.front().At) < 1.0)
		{
			left.Corners.pop_back();
		}
		return left;
	}

private:
	/** A house keeps an alley's width away from a tower, and wants to be seven metres deep. */
	bool TowerBehind(const CityBlock& block, int side, double s) const
	{
		const Frame f = block.Axes(side);
		for (const double depth : {-350.0, 0.0, 350.0, 700.0})
		{
			if (InTower(f.ToWorld({s, -depth, 0}), Alley))
			{
				return true;
			}
		}
		return false;
	}

	/** No house ends in a point: where two streets meet at a sharp angle, it has a narrow front in the tip. */
	static void CutNoses(CityBlock& block)
	{
		for (int i = 0; i < block.Sides(); ++i)
		{
			const int before = block.Before(i);
			const Vec3 in = block.Along(before), out = block.Along(i);
			if (Dot(in, out) > -0.35 || block.StreetOf(i) < 0 || block.StreetOf(before) < 0) // sharper than 70 degrees
			{
				continue;
			}
			const double sharp = Exact::Acos(Clamp(-Dot(in, out), -1.0, 1.0)), back = Nose * 0.5 / Exact::Sin(sharp * 0.5);
			if (back < block.LengthOf(i) * 0.6 && back < block.LengthOf(before) * 0.6)
			{
				block = Without(block, block.At(i) + out * back, Normalized(in - out), block.StreetOf(i));
			}
		}
	}
};
}
