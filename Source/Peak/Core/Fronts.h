// Fronts, sides and roofs of the houses along the streets: how a row is split into houses, and which models each house is made of.
// The models come from Tools/assets/street/build_fronts*.py. All sizes here are theirs, in centimetres.
#pragma once

#include "Ballistics.h"
#include "Placed.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace PeakCore
{
struct FrontLot
{
	Frame Foot; // the middle of the lot at the foot of the wall, on the pavement: x to the right as seen from the street, y out of the wall
	double Width = 0.0, Height = 0.0;
	int Kit = 0;
	unsigned Seed = 0;
	bool LitShops = false;
	bool Upper = false; // stands on the roof of a wider part of the same house, so it has no shops
	double TurnLeft = 0.0, TurnRight = 0.0; // where another front of the same house goes on: how far the wall turns there, in radians
};
struct FrontPlan
{
	double From = 0.0, To = 0.0, Height = 0.0; // along the row, from its left end
	int Kit = 0;
	unsigned Seed = 0;
};
struct ShopLight
{
	Vec3 At, Half; // in the frame of the lot
	bool Warm = true;
};
struct FrontSolid
{
	Vec3 Low, High; // in the frame of the lot
	Surface Material = Surface::Concrete;
};

/** The kinds of houses. A house is a ground floor, storeys made of equal bays, and a top that ends at its height. */
struct FrontStyle
{
	enum Kind { Tenement, Arches, Brownstone, Iron, Office, Loft, White, Low, Count };

	double Bay, Storey, Top; // width of a bay, height of a storey, height of the top
	double End;              // width of the pier at each side, for the kinds that have one
	int FewBays, ManyBays, FewStoreys, ManyStoreys; // storeys above the shops
	double Share;            // how often it stands in a row

	static const FrontStyle& Of(int kit)
	{
		static constexpr FrontStyle All[Count] = {
			{182.88, 304.80, 135.5, 0, 4, 5, 4, 5, 0.20},
			{203.20, 304.80, 189.7, 0, 4, 6, 3, 6, 0.17},
			{243.84, 352.21, 165.0, 0, 3, 3, 3, 4, 0.10},
			{274.32, 390.00, 175.0, 42, 3, 5, 3, 5, 0.15},
			{304.80, 345.00, 330.0, 0, 4, 6, 6, 9, 0.10},
			{406.40, 365.76, 162.6, 0, 2, 4, 3, 6, 0.12},
			{365.76, 270.93, 121.9, 0, 3, 4, 7, 11, 0.07},
			{284.48, 331.89, 162.6, 0, 3, 5, 1, 1, 0.09},
		};
		return All[std::clamp(kit, 0, Count - 1)];
	}
};

/** Puts one house together. The same lot always gives the same house. */
class FrontBuilder
{
public:
	static constexpr double Shops = 406.4; // height of the ground floors as they were built
	static constexpr double Deck = 100.0;  // the roof lies this far below the top of the front

	FrontBuilder(const FrontLot& lot, PlacedList& out)
		: Lot(lot), Out(out), Style(FrontStyle::Of(lot.Kit)), Kind(std::clamp(lot.Kit, 0, FrontStyle::Count - 1))
	{
		Base = Lot.Upper ? 0.0 : GroundOf(Lot.Seed);
		const double inner = Lot.Width - 2.0 * Style.End, rise = std::max(Lot.Height - Base - Style.Top, 200.0);
		Bays = std::max(static_cast<int>(std::lround(inner / Style.Bay)), 1);
		Storeys = std::max(static_cast<int>(std::lround(rise / Style.Storey)), 1);
		Wide = inner / Bays;
		High = rise / Storeys;
		Across = Wide / Style.Bay;
		Up = High / Style.Storey;
		TopAt = Lot.Height - Style.Top;
	}

	/** 0 to 1. The same house, question and place always give the same answer. */
	static double Luck(unsigned seed, unsigned question, unsigned a = 0, unsigned b = 0)
	{
		unsigned h = seed * 0x9E3779B1u ^ question * 0x85EBCA77u ^ a * 0xC2B2AE3Du ^ b * 0x27D4EB2Fu;
		h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
		h = (h ^ (h >> 12)) * 0x297A2D39u;
		return ((h ^ (h >> 15)) & 0xFFFFFFu) / 16777216.0;
	}

	/** Ground floors are not all as high, or their signs would stand in one line down the street. */
	static double GroundOf(unsigned seed) { return Shops * (0.97 + 0.17 * Luck(seed, 12)); }

	void Walls()
	{
		switch (Kind)
		{
		case FrontStyle::Tenement: TenementWalls(); break;
		case FrontStyle::Arches: ArchWalls(); break;
		case FrontStyle::Brownstone: BrownstoneWalls(); break;
		case FrontStyle::Iron: IronWalls(); break;
		case FrontStyle::Office: OfficeWalls(); break;
		case FrontStyle::Loft: LoftWalls(); break;
		case FrontStyle::White: WhiteWalls(); break;
		default: LowWalls(); break;
		}
		Corners();
	}

	/** Shops and doors side by side, or the ground floor that the house was built with. */
	void GroundFloor(std::vector<ShopLight>& lights)
	{
		const double up = Base / Shops;
		unsigned n = 0;
		for (const Part& part : Ground())
		{
			const Unit& unit = *part.Of;
			++n;
			const Vec3 tint = unit.Look == Unit::Wood ? Pick(WoodPaints, 71, n) : unit.Look == Unit::Tile ? Pick(TilePaints, 72, n) : unit.Look == Unit::House ? WallColour() : Vec3{1, 1, 1};
			Put(unit.Model, part.At, 0, 0, {part.Stretch, 1, up}, tint, Luck(Lot.Seed, 11, n));
			if (unit.AwningAt > 0.0 && Luck(Lot.Seed, 73, n) < 0.6)
			{
				const char* awning = Luck(Lot.Seed, 74, n) < 0.7 ? "Street/FrontAwningShed" : "Street/FrontAwningRound";
				Put(awning, part.At, 0, unit.AwningAt * up, {(unit.Width - 44.0) * part.Stretch / 240.0, 1, 1}, Pick(Cloths, 75, n));
			}
			if (unit.Light > 0.0)
			{
				lights.push_back({{part.At, 14.0, unit.LightAt * up}, {unit.Light * part.Stretch, 3.0, 2.0}, unit.Warm});
			}
			if (unit.Look == Unit::House && Kind == FrontStyle::Iron && n > 1)
			{
				Put("Street/FrontIronColumn", part.At - Wide * 0.5, 0, 0, {1, 1, Base / Style.Storey}, tint);
			}
		}
		for (const double side : {-1.0, 1.0})
		{
			const bool brick = Kind != FrontStyle::Iron && Kind != FrontStyle::Office && Kind != FrontStyle::Brownstone;
			PutAt("Street/FrontGroundSide", SideFrame(side, {side * Lot.Width * 0.5, -102.5, 0}), {1, 1, up}, brick ? WallColour() : Vec3{0.8, 0.8, 0.8});
			if (OwnGround())
			{
				if (Style.End > 0.0)
				{
					Put("Street/FrontIronEnd", side * (Lot.Width - Style.End) * 0.5, 0, 0, {1, 1, Base / Style.Storey}, WallColour());
				}
				Corner(side, 0.0, Base / Style.Storey, false);
			}
		}
	}

	void Solids(std::vector<FrontSolid>& solids) const
	{
		for (const Part& part : Ground())
		{
			for (const FrontSolid& s : part.Of->Stands)
			{
				if (s.High.z > 0.0)
				{
					solids.push_back({{part.At + s.Low.x * part.Stretch, s.Low.y, s.Low.z}, {part.At + s.High.x * part.Stretch, s.High.y, s.High.z}, s.Material});
				}
			}
		}
	}

	/** Brick on both sides, from the height at which they can be seen. */
	void Sides(double depth, double left, double right)
	{
		const double high = Lot.Height - Deck;
		const int rows = std::max(static_cast<int>(std::lround(high / 304.8)), 1), columns = std::max(static_cast<int>(std::lround(depth / 600.0)), 1);
		const double tall = high / rows, wide = depth / columns;
		const Vec3& brick = Pick(CommonBricks, 81);
		for (const double side : {-1.0, 1.0})
		{
			const double from = side < 0.0 ? left : right;
			const unsigned which = side < 0.0 ? 0u : 1u;
			const int flue = Luck(Lot.Seed, 82, which) < 0.45 && Lot.Height > 1200.0 ? static_cast<int>(Luck(Lot.Seed, 83, which) * columns) : -1;
			for (int row = 0; row < rows; ++row)
			{
				if ((row + 1) * tall <= from)
				{
					continue;
				}
				for (int column = 0; column < columns; ++column)
				{
					const Frame f = SideFrame(side, {side * (Lot.Width * 0.5 + 0.4), -(column + 0.5) * wide, row * tall});
					const bool windows = column != flue && row > 1 && row * tall > from + 100.0 && Luck(Lot.Seed, 84, which * 64 + static_cast<unsigned>(column)) < 0.5;
					PutAt(windows ? "Street/FrontSideWallWindows" : "Street/FrontSideWall", f, {wide / 600.0, 1, tall / 304.8}, brick, Luck(Lot.Seed, 85, static_cast<unsigned>(row * 8 + column), which));
					if (column == flue)
					{
						PutAt("Street/FrontSideFlue", f, {1, 1, tall / 304.8}, brick);
					}
				}
			}
			if (flue >= 0 && from < high)
			{
				PutAt("Street/FrontSideFlueTop", SideFrame(side, {side * Lot.Width * 0.5, -(flue + 0.5) * wide, high}), {1, 1, 1}, brick);
			}
		}
	}

	void Roof(double depth)
	{
		const double deck = Lot.Height - Deck, half = Lot.Width * 0.5;
		// Tar in squares. Each house has its own kind.
		static constexpr const char* Decks[] = {"Street/FrontRoofDeck", "Street/FrontRoofDeckPatched", "Street/FrontRoofDeckSilver", "Street/FrontRoofDeckSilverPatched"};
		const int kind = Luck(Lot.Seed, 21) < 0.35 ? 2 : 0;
		const int across = std::max(static_cast<int>(std::lround(Lot.Width / 300.0)), 1), back = std::max(static_cast<int>(std::lround(depth / 300.0)), 1);
		const double wide = Lot.Width / across, deep = depth / back;
		for (int i = 0; i < across; ++i)
		{
			for (int j = 0; j < back; ++j)
			{
				const bool patched = Luck(Lot.Seed, 22, static_cast<unsigned>(i), static_cast<unsigned>(j)) < 0.3;
				Put(Decks[kind + (patched ? 1 : 0)], -half + (i + 0.5) * wide, -(j + 0.5) * deep, deck, {wide / 300.0, deep / 300.0, 1});
			}
		}
		// Low walls at the sides and at the back.
		const char* edge = Kind == FrontStyle::Office || Kind == FrontStyle::Iron || Luck(Lot.Seed, 23) < 0.3 ? "Street/FrontParapetSideStone" : "Street/FrontParapetSide";
		const auto wall = [&](const Vec3& from, const Vec3& to, const Vec3& out)
		{
			const Vec3 along = to - from;
			const double length = std::sqrt(Dot(along, along));
			const int count = std::max(static_cast<int>(std::lround(length / 304.8)), 1);
			for (int n = 0; n < count; ++n)
			{
				Frame f;
				f.Origin = from + along * ((n + 0.5) / count);
				f.X = along * (1.0 / length);
				f.Y = out;
				PutAt(edge, f, {length / count / 304.8, 1, 1});
			}
		};
		// x runs to the right as seen from outside, as it does in the front.
		wall({half, 0, deck}, {half, -depth, deck}, {1, 0, 0});
		wall({-half, -depth, deck}, {-half, 0, deck}, {-1, 0, 0});
		wall({half, -depth, deck}, {-half, -depth, deck}, {0, -1, 0});
		RoofThings(deck, depth);
	}

private:
	/** A shop, a door or a bay of a ground floor. */
	struct Unit
	{
		enum Colours { Own, Wood, Tile, House };

		const char* Model;
		double Width;
		Colours Look = Own;
		double AwningAt = 0.0;             // how high an awning may hang, 0 for none
		double Light = 0.0, LightAt = 0.0; // half the length of its lamp, and how high it hangs
		bool Warm = true;
		FrontSolid Stands[3] = {};         // what stands on the pavement
	};
	struct Part
	{
		const Unit* Of;
		double At, Stretch;
	};

	enum { DoorA, DoorB, DoorC, Shut380, Wood380, Shut380B, Metal380, Shut480, Metal480, Shut480B, Wood480, Metal600, Coffee380, Bar480, Deli600,
		IronBay, IronDoor, OfficeBay, OfficeDoor, LoftBay, LoftGate, WhiteBay, WhiteDoor, BrownBay, BrownDoor };
	static const Unit& UnitOf(int n)
	{
		static const Unit All[] = {
			{"Street/FrontDoorA140", 140, Unit::Own, 0, 0, 0, true, {{{-64, 0, 0}, {64, 60, 15}, Surface::Concrete}, {{-64, 0, 15}, {64, 30, 30}, Surface::Concrete}}},
			{"Street/FrontDoorB140", 140},
			{"Street/FrontDoorC140", 140},
			{"Street/FrontShopShut380", 380},
			{"Street/FrontShopWood380", 380, Unit::Wood, 316},
			{"Street/FrontShopShut380B", 380},
			{"Street/FrontShopMetal380", 380, Unit::Tile, 314},
			{"Street/FrontShopShut480", 480},
			{"Street/FrontShopMetal480", 480, Unit::Tile, 314},
			{"Street/FrontShopShut480B", 480},
			{"Street/FrontShopWood480", 480, Unit::Wood, 316},
			{"Street/FrontShopMetal600", 600, Unit::Tile, 314},
			{"Street/FrontShopCoffee380", 380, Unit::Own, 0, 130, 296, true, {{{-135, 38, 0}, {-65, 86, 93}, Surface::Wood}, {{-60, 26, 0}, {50, 52, 46}, Surface::Wood}}},
			{"Street/FrontShopBar480", 480, Unit::Own, 0, 160, 296, true},
			{"Street/FrontShopDeli600", 600, Unit::Own, 0, 220, 262, false, {{{-272, 0, 0}, {-64, 82, 97}, Surface::Wood}, {{60, 0, 0}, {192, 70, 105}, Surface::Steel}, {{194, 0, 0}, {262, 38, 130}, Surface::Wood}}},
			{"Street/FrontGroundIron", 274.32, Unit::House},
			{"Street/FrontGroundIronDoor", 274.32, Unit::House, 0, 0, 0, true, {{{-116, 0, 0}, {116, 34, 14}, Surface::Concrete}}},
			{"Street/FrontGroundOffice", 304.8, Unit::House},
			{"Street/FrontGroundOfficeDoor", 304.8, Unit::House},
			{"Street/FrontGroundLoft", 406.4, Unit::House},
			{"Street/FrontGroundLoftGate", 406.4, Unit::House, 0, 0, 0, true, {{{-163, 25, 0}, {-146, 43, 100}, Surface::Steel}, {{146, 25, 0}, {163, 43, 100}, Surface::Steel}}},
			{"Street/FrontGroundWhite", 365.76, Unit::House, 0, 0, 0, true, {{{-168, 0, 0}, {168, 46, 44}, Surface::Concrete}, {{-164, 2, 44}, {164, 44, 88}, Surface::Fabric}}},
			{"Street/FrontGroundWhiteDoor", 365.76, Unit::House},
			{"Street/FrontGroundBrown", 243.84, Unit::House},
			{"Street/FrontGroundBrownDoor", 243.84, Unit::House, 0, 0, 0, true, {{{-78, 0, 0}, {78, 96, 15}, Surface::Concrete}, {{-78, 0, 15}, {78, 64, 30}, Surface::Concrete}, {{-78, 0, 30}, {78, 32, 45}, Surface::Concrete}}},
		};
		return All[n];
	}

	/** Whether the house still has the ground floor it was built with. Where shops have to shine it has not. */
	bool OwnGround() const
	{
		static constexpr double Share[FrontStyle::Count] = {0.0, 0.0, 0.6, 0.55, 0.8, 0.65, 1.0, 0.0};
		return !Lot.Upper && !Lot.LitShops && Luck(Lot.Seed, 13) < Share[Kind];
	}

	std::vector<Part> Ground() const
	{
		return OwnGround() ? BuiltGround() : ShopGround();
	}
	std::vector<Part> BuiltGround() const
	{
		std::vector<Part> parts;
		const int entrance = Kind == FrontStyle::Office ? Bays / 2 : static_cast<int>(Luck(Lot.Seed, 14) * Bays);
		for (int i = 0; i < Bays; ++i)
		{
			const bool door = i == entrance;
			int unit = door ? BrownDoor : BrownBay;
			switch (Kind)
			{
			case FrontStyle::Iron: unit = door ? IronDoor : IronBay; break;
			case FrontStyle::Office: unit = door ? OfficeDoor : OfficeBay; break;
			case FrontStyle::Loft: unit = door || Luck(Lot.Seed, 15, static_cast<unsigned>(i)) < 0.4 ? LoftGate : LoftBay; break;
			case FrontStyle::White: unit = door ? WhiteDoor : WhiteBay; break;
			default: break;
			}
			parts.push_back({&UnitOf(unit), MiddleOf(i), Across});
		}
		return parts;
	}
	std::vector<Part> ShopGround() const
	{
		// Lights are on in one shop, in two if the house is wide. The houses next door have others.
		const int first = static_cast<int>(Lot.Seed % 3u), second = Lot.Width > 1100.0 ? (first + 1) % 3 : first;
		const auto lit = [&](int kind) { return Lot.LitShops && (kind == first || kind == second); };
		const bool deli = lit(0);
		double best = 1e9;
		int doors = 0, small = 0, middle = 0, large = 0;
		const int most = static_cast<int>(Lot.Width / 380.0) + 1;
		for (int d = Lot.Width < 520.0 ? 0 : 1; d <= (Lot.Width > 1300.0 ? 2 : 1); ++d)
		{
			for (int a = 0; a <= most; ++a)
			{
				for (int b = 0; b <= most; ++b)
				{
					for (int c = deli ? 1 : 0; c <= 1; ++c)
					{
						const double sum = 140.0 * d + 380.0 * a + 480.0 * b + 600.0 * c;
						if (sum <= 0.0)
						{
							continue;
						}
						// All that come close are as good as each other, but a light should not be left out.
						const double off = std::max(std::fabs(sum / Lot.Width - 1.0), 0.05) + 0.03 * Luck(Lot.Seed, 31, static_cast<unsigned>(a * 16 + b), static_cast<unsigned>(d * 2 + c))
							+ (lit(1) && b == 0 ? 0.04 : 0.0) + (lit(2) && a == 0 ? 0.04 : 0.0);
						if (off < best)
						{
							best = off;
							doors = d, small = a, middle = b, large = c;
						}
					}
				}
			}
		}
		const double stretch = Lot.Width / (140.0 * doors + 380.0 * small + 480.0 * middle + 600.0 * large);
		double x = -Lot.Width * 0.5;
		std::vector<Part> parts;
		const auto take = [&](int unit)
		{
			const double wide = UnitOf(unit).Width * stretch;
			parts.push_back({&UnitOf(unit), x + wide * 0.5, stretch});
			x += wide;
		};
		const bool atLeft = Luck(Lot.Seed, 32) < 0.5; // which end the first door is at
		const int door = Kind == FrontStyle::Office ? DoorC : Kind == FrontStyle::White ? DoorB : static_cast<int>(Luck(Lot.Seed, 33) * 3.0);
		for (int n = 0; n < doors - (atLeft ? 0 : 1); ++n)
		{
			take(door);
		}
		// No two shops of a house are alike.
		int smalls = static_cast<int>(Luck(Lot.Seed, 35) * 4.0), middles = static_cast<int>(Luck(Lot.Seed, 36) * 4.0);
		bool coffee = lit(2), bar = lit(1);
		while (small + middle + large > 0)
		{
			const int pick = static_cast<int>(Luck(Lot.Seed, 34, static_cast<unsigned>(small * 64 + middle * 8 + large)) * (small + middle + large));
			if (pick < small)
			{
				--small;
				take(coffee ? Coffee380 : Shut380 + smalls++ % 4);
				coffee = false;
			}
			else if (pick < small + middle)
			{
				--middle;
				take(bar ? Bar480 : Shut480 + middles++ % 4);
				bar = false;
			}
			else
			{
				--large;
				take(deli ? Deli600 : Metal600);
			}
		}
		if (doors > 0 && !atLeft)
		{
			take(door);
		}
		return parts;
	}

	void PutAt(const char* model, const Frame& f, const Vec3& scale = {1, 1, 1}, const Vec3& tint = {1, 1, 1}, double seed = 0.0)
	{
		const Frame& foot = Lot.Foot;
		const auto turn = [&foot](const Vec3& v) { return foot.X * v.x + foot.Y * v.y + foot.Z * v.z; };
		Placed p;
		p.Model = model;
		p.At.Origin = foot.ToWorld(f.Origin);
		p.At.X = turn(f.X);
		p.At.Y = turn(f.Y);
		p.At.Z = turn(f.Z);
		p.Scale = scale;
		p.Tint = tint;
		p.Seed = seed;
		Out.push_back(p);
	}
	void Put(const char* model, double x, double y, double z, const Vec3& scale = {1, 1, 1}, const Vec3& tint = {1, 1, 1}, double seed = 0.0)
	{
		Frame f;
		f.Origin = {x, y, z};
		PutAt(model, f, scale, tint, seed);
	}
	/** Turned so that a wall looks out of the left (-1) or the right (1) side of the house. */
	static Frame SideFrame(double side, const Vec3& at)
	{
		Frame f;
		f.Origin = at;
		f.X = {0, -side, 0};
		f.Y = {side, 0, 0};
		return f;
	}

	double MiddleOf(int bay) const { return (bay + 0.5 - Bays * 0.5) * Wide; }
	double FloorOf(int storey) const { return Base + storey * High; }
	template <size_t N> const Vec3& Pick(const Vec3 (&from)[N], unsigned question, unsigned n = 0) const { return from[static_cast<size_t>(Luck(Lot.Seed, question, n) * N)]; }
	/** A number of its own for each window, also on the other fronts of the same house. */
	double Lamp(int bay, int storey, unsigned question = 41) const
	{
		return Luck(Lot.Seed * 31u + static_cast<unsigned>(std::lround(Lot.Width)), question, static_cast<unsigned>(bay), static_cast<unsigned>(storey));
	}

	static constexpr Vec3 WoodPaints[] = {{0.05, 0.12, 0.08}, {0.32, 0.06, 0.05}, {0.05, 0.06, 0.09}, {0.72, 0.68, 0.56}, {0.10, 0.19, 0.28}, {0.20, 0.11, 0.06}, {0.03, 0.03, 0.032}, {0.36, 0.40, 0.34}};
	static constexpr Vec3 TilePaints[] = {{0.55, 0.09, 0.06}, {0.70, 0.52, 0.14}, {0.09, 0.30, 0.21}, {0.10, 0.20, 0.42}, {0.85, 0.85, 0.82}, {0.07, 0.07, 0.08}, {0.52, 0.22, 0.08}, {0.35, 0.42, 0.45}};
	static constexpr Vec3 Cloths[] = {{0.06, 0.16, 0.10}, {0.42, 0.06, 0.05}, {0.07, 0.10, 0.22}, {0.75, 0.70, 0.55}, {0.05, 0.05, 0.055}, {0.45, 0.27, 0.10}, {0.28, 0.08, 0.12}};
	static constexpr Vec3 CommonBricks[] = {{1.0, 1.0, 1.0}, {1.7, 1.45, 1.3}, {2.4, 2.3, 2.1}, {1.5, 1.0, 0.85}};

	/** What the walls are painted or built with. All fronts of one house share it. */
	const Vec3& WallColour() const
	{
		static constexpr Vec3 Tenement[] = {{1, 1, 1}, {0.72, 0.66, 0.66}, {1.15, 0.95, 0.80}, {0.62, 0.52, 0.50}, {0.95, 0.78, 0.70}};
		static constexpr Vec3 Arches[] = {{1, 1, 1}, {0.80, 0.70, 0.58}, {0.62, 0.36, 0.28}, {1.10, 1.04, 0.92}, {0.45, 0.42, 0.40}};
		static constexpr Vec3 Brown[] = {{1, 1, 1}, {1.35, 1.25, 1.15}, {0.75, 0.68, 0.66}, {2.2, 2.35, 2.4}};
		static constexpr Vec3 Iron[] = {{1, 1, 1}, {0.80, 0.74, 0.60}, {0.30, 0.38, 0.34}, {0.085, 0.09, 0.10}, {0.46, 0.20, 0.15}, {0.52, 0.60, 0.66}};
		static constexpr Vec3 Office[] = {{1, 1, 1}, {1.25, 1.22, 1.15}, {0.82, 0.70, 0.56}, {0.62, 0.62, 0.62}, {1.05, 0.82, 0.66}};
		static constexpr Vec3 Loft[] = {{0.90, 0.88, 0.88}, {0.62, 0.55, 0.54}, {1.05, 1.0, 0.92}, {0.45, 0.44, 0.45}};
		static constexpr Vec3 White[] = {{1, 1, 1}, {0.85, 0.80, 0.70}, {0.62, 0.42, 0.33}, {0.72, 0.76, 0.78}};
		static constexpr Vec3 Low[] = {{1, 1, 1}, {0.62, 0.34, 0.27}, {0.50, 0.44, 0.44}, {0.85, 0.88, 0.95}};
		switch (Kind)
		{
		case FrontStyle::Tenement: return Pick(Tenement, 54);
		case FrontStyle::Arches: return Pick(Arches, 54);
		case FrontStyle::Brownstone: return Pick(Brown, 54);
		case FrontStyle::Iron: return Pick(Iron, 54);
		case FrontStyle::Office: return Pick(Office, 54);
		case FrontStyle::Loft: return Pick(Loft, 54);
		case FrontStyle::White: return Pick(White, 54);
		default: return Pick(Low, 54);
		}
	}
	const Vec3& FrameColour() const
	{
		static constexpr Vec3 All[] = {{1, 1, 1}, {0.07, 0.10, 0.075}, {0.05, 0.05, 0.055}, {0.24, 0.13, 0.08}, {0.86, 0.80, 0.66}, {1, 1, 1}, {0.16, 0.20, 0.22}};
		return Pick(All, 51);
	}
	const Vec3& MetalColour() const
	{
		static constexpr Vec3 All[] = {{0.15, 0.20, 0.16}, {0.27, 0.12, 0.09}, {0.52, 0.48, 0.40}, {0.07, 0.07, 0.075}, {0.90, 0.86, 0.76}, {0.30, 0.24, 0.18}, {0.22, 0.42, 0.36}};
		return Pick(All, 52);
	}

	/** One sash window in each opening. Some stand open, some have an old air conditioner. */
	void Window(const char* model, const char* open, int bay, int storey, double sill, bool units)
	{
		const double x = MiddleOf(bay), z = FloorOf(storey) + sill * Up, luck = Lamp(bay, storey, 42);
		Put(luck < 0.07 && open ? open : model, x, 0, z, {Across, 1, Up}, FrameColour(), Lamp(bay, storey));
		if (units && luck > 0.93)
		{
			Put(luck > 0.965 ? "Street/FrontWindowAirUnitOld" : "Street/FrontWindowAirUnit", x, 0, z, {Across, 1, 1});
		}
	}

	/** Iron stairs before two bays, from the first storey above the shops to the roof. */
	void FireEscape(bool wide, double middle)
	{
		static constexpr Vec3 Irons[] = {{0.10, 0.10, 0.11}, {0.16, 0.10, 0.08}, {0.09, 0.13, 0.11}, {0.06, 0.06, 0.065}};
		const Vec3& iron = Pick(Irons, 53);
		for (int n = 0; n < Storeys; ++n)
		{
			const bool low = n == 0 && !Lot.Upper, last = n == Storeys - 1 && Storeys > 1;
			const char* model = wide ? (last ? "Street/FrontFireEscapeBTop" : low ? "Street/FrontFireEscapeBDrop" : "Street/FrontFireEscapeB")
				: (last ? "Street/FrontFireEscapeATop" : low ? "Street/FrontFireEscapeADrop" : "Street/FrontFireEscapeA");
			Put(model, middle, 0, FloorOf(n), {Across, 1, High / 304.8}, iron);
		}
	}
	/** Between two bays, near the middle of the house. */
	double StairsAt() const { return Bays % 2 == 0 ? 0.0 : (Luck(Lot.Seed, 58) < 0.5 ? -0.5 : 0.5) * Wide; }

	/** Bay windows one above the other. They end one storey below the cornice. */
	void Oriel(int bay)
	{
		const double x = MiddleOf(bay), wide = std::min(Wide * 0.95 / 206.0, 1.15);
		const Vec3& metal = MetalColour();
		const int top = std::max(Storeys - 1, 1);
		Put("Street/FrontOrielFoot", x, 0, FloorOf(0), {wide, 1, 0.9}, metal);
		for (int n = 0; n < top; ++n)
		{
			Put("Street/FrontOriel", x, 0, FloorOf(n), {wide, 1, High / 304.8}, metal, Lamp(bay, n));
		}
		Put("Street/FrontOrielTop", x, 0, FloorOf(top), {wide, 1, 1}, metal);
	}

	/** Puts the same model on every bay at one height. */
	void AllAlong(const char* model, double z, const Vec3& tint)
	{
		for (int i = 0; i < Bays; ++i)
		{
			Put(model, MiddleOf(i), 0, z, {Across, 1, 1}, tint, Lamp(i, 99));
		}
	}
	/** Walls that have their windows in them. */
	void AllBays(const char* model)
	{
		for (int n = 0; n < Storeys; ++n)
		{
			for (int i = 0; i < Bays; ++i)
			{
				Put(model, MiddleOf(i), 0, FloorOf(n), {Across, 1, Up}, WallColour(), Lamp(i, n));
			}
		}
	}

	double TurnAt(double side) const { return side < 0.0 ? Lot.TurnLeft : Lot.TurnRight; }

	/** Carries what stands out of the wall round a corner: piers and mouldings of a storey, or the top. */
	void Corner(double side, double z, double up, bool top)
	{
		const int end = side < 0.0 ? 0 : 1;
		static constexpr const char* Tops[FrontStyle::Count][2] = {{"Street/FrontTenementTopLeft", "Street/FrontTenementTopRight"}, {"Street/FrontArchTopLeft", "Street/FrontArchTopRight"},
			{"Street/FrontBrownstoneTopLeft", "Street/FrontBrownstoneTopRight"}, {"Street/FrontIronTopLeft", "Street/FrontIronTopRight"}, {"Street/FrontOfficeTopLeft", "Street/FrontOfficeTopRight"},
			{"Street/FrontLoftTopLeft", "Street/FrontLoftTopRight"}, {}, {}};
		static constexpr const char* Piers[FrontStyle::Count][2] = {{}, {}, {}, {"Street/FrontIronCornerLeft", "Street/FrontIronCornerRight"}, {"Street/FrontOfficeCornerLeft", "Street/FrontOfficeCornerRight"},
			{"Street/FrontLoftCornerLeft", "Street/FrontLoftCornerRight"}, {}, {}};
		const char* model = top ? Tops[Kind][end] : Piers[Kind][end];
		if (model && TurnAt(side) > 0.05)
		{
			const bool metal = Kind == FrontStyle::Tenement || Kind == FrontStyle::Brownstone;
			Put(model, side * Lot.Width * 0.5, 0, z, {std::tan(std::min(TurnAt(side), 2.2) * 0.5), 1, up}, metal ? MetalColour() : WallColour());
		}
	}
	void Corners()
	{
		for (const double side : {-1.0, 1.0})
		{
			for (int n = 0; n < Storeys; ++n)
			{
				Corner(side, FloorOf(n), Up, false);
			}
			Corner(side, TopAt, 1.0, true);
		}
	}

	void TenementWalls()
	{
		static constexpr const char* Sashes[] = {"Street/FrontSash", "Street/FrontSashTwo", "Street/FrontSashSix"};
		const char* sash = Sashes[static_cast<size_t>(Luck(Lot.Seed, 55) * 3.0)];
		const char* wall = Luck(Lot.Seed, 56) < 0.55 ? "Street/FrontTenementBay" : "Street/FrontTenementBayArch";
		const bool oriels = Bays > 3 && Storeys > 2 && Luck(Lot.Seed, 60) < 0.2;
		for (int n = 0; n < Storeys; ++n)
		{
			for (int i = 0; i < Bays; ++i)
			{
				Put(wall, MiddleOf(i), 0, FloorOf(n), {Across, 1, Up}, WallColour());
				if (!(oriels && (i == 0 || i == Bays - 1) && n < Storeys - 1))
				{
					Window(sash, "Street/FrontSashOpen", i, n, 74.5, true);
				}
			}
			if (n == 0 || n == Storeys - 1)
			{
				AllAlong("Street/FrontTenementBand", FloorOf(n), {1, 1, 1});
			}
		}
		if (oriels)
		{
			Oriel(0);
			Oriel(Bays - 1);
		}
		const Vec3& metal = MetalColour();
		AllAlong("Street/FrontTenementTop", TopAt, metal);
		for (const double side : {-1.0, 1.0})
		{
			if (TurnAt(side) < 0.05)
			{
				Put("Street/FrontTenementTopEnd", side * (Lot.Width * 0.5 - 16.0), 0, TopAt, {1, 1, 1}, metal);
			}
		}
		if (Bays > 3 && Luck(Lot.Seed, 57) < 0.4)
		{
			Put("Street/FrontTenementGable", 0, 0, Lot.Height, {Across, 1, 1}, metal);
		}
		if (Bays > 3)
		{
			FireEscape(false, StairsAt());
		}
	}

	void ArchWalls()
	{
		const bool oriels = Bays > 3 && Storeys > 2 && Luck(Lot.Seed, 60) < 0.4;
		AllBays("Street/FrontArchBay");
		for (int n = 0; n < Storeys; ++n)
		{
			for (int i = 0; i < Bays; ++i)
			{
				if (!(oriels && (i == 0 || i == Bays - 1) && n < Storeys - 1))
				{
					Window("Street/FrontSashArch", nullptr, i, n, 67.7, true);
				}
			}
		}
		if (oriels)
		{
			Oriel(0);
			Oriel(Bays - 1);
		}
		AllAlong("Street/FrontArchTop", TopAt, WallColour());
		if (Bays > 3 && Luck(Lot.Seed, 57) < 0.65)
		{
			Put("Street/FrontArchGable", 0, 0, Lot.Height - 6.0, {Across, 1, 1}, WallColour());
		}
		if (Bays > 3 && Luck(Lot.Seed, 59) < 0.6)
		{
			FireEscape(true, StairsAt());
		}
	}

	void BrownstoneWalls()
	{
		const int oriel = Storeys > 2 && Luck(Lot.Seed, 60) < 0.35 ? static_cast<int>(Luck(Lot.Seed, 58) * Bays) : -1;
		for (int n = 0; n < Storeys; ++n)
		{
			const char* wall = n == 0 ? "Street/FrontBrownstoneBayBow" : n == 1 ? "Street/FrontBrownstoneBayGable" : "Street/FrontBrownstoneBay";
			for (int i = 0; i < Bays; ++i)
			{
				const bool behind = i == oriel && n < Storeys - 1;
				Put(behind ? "Street/FrontBrownstoneBay" : wall, MiddleOf(i), 0, FloorOf(n), {Across, 1, Up}, WallColour());
				if (!behind)
				{
					Window("Street/FrontSashTall", nullptr, i, n, 62.0, false);
				}
			}
		}
		if (oriel >= 0)
		{
			Oriel(oriel);
		}
		AllAlong("Street/FrontBrownstoneTop", TopAt, MetalColour());
	}

	void IronWalls()
	{
		const Vec3& iron = WallColour();
		const double end = (Lot.Width - Style.End) * 0.5;
		AllBays("Street/FrontIronBay");
		for (int n = 0; n < Storeys; ++n)
		{
			for (int i = 1; i < Bays; ++i)
			{
				Put("Street/FrontIronColumn", MiddleOf(i) - Wide * 0.5, 0, FloorOf(n), {1, 1, Up}, iron);
			}
			Put("Street/FrontIronEnd", -end, 0, FloorOf(n), {1, 1, Up}, iron);
			Put("Street/FrontIronEnd", end, 0, FloorOf(n), {1, 1, Up}, iron);
		}
		AllAlong("Street/FrontIronTop", TopAt, iron);
		Put("Street/FrontIronTopEnd", -end, 0, TopAt, {1, 1, 1}, iron);
		Put("Street/FrontIronTopEnd", end, 0, TopAt, {1, 1, 1}, iron);
		if (Bays > 1 && Luck(Lot.Seed, 57) < 0.6)
		{
			Put("Street/FrontIronPediment", 0, 0, Lot.Height, {Across, 1, 1}, iron);
		}
	}

	void OfficeWalls()
	{
		for (int n = 0; n < Storeys; ++n)
		{
			for (int i = 0; i < Bays; ++i)
			{
				Put(n == 0 && !Lot.Upper ? "Street/FrontOfficeBase" : "Street/FrontOfficeBay", MiddleOf(i), 0, FloorOf(n), {Across, 1, Up}, WallColour(), Lamp(i, n));
			}
		}
		AllAlong("Street/FrontOfficeTop", TopAt, WallColour());
	}

	void LoftWalls()
	{
		AllBays("Street/FrontLoftBay");
		AllAlong("Street/FrontLoftTop", TopAt, WallColour());
		if (Bays > 1 && Luck(Lot.Seed, 57) < 0.6)
		{
			Put("Street/FrontLoftGable", 0, 0, Lot.Height - 4.0, {Across, 1, 1}, WallColour());
		}
		if (Luck(Lot.Seed, 59) < 0.6)
		{
			FireEscape(true, MiddleOf(static_cast<int>(Luck(Lot.Seed, 58) * Bays)));
		}
	}

	void WhiteWalls()
	{
		const int balcony = static_cast<int>(Luck(Lot.Seed, 58) * Bays); // one stack of them, two in a wide house
		for (int n = 0; n < Storeys; ++n)
		{
			for (int i = 0; i < Bays; ++i)
			{
				const bool out = n > 0 && (i == balcony || (Bays > 3 && i == Bays - 1 - balcony));
				Put(out ? "Street/FrontWhiteBayBalcony" : "Street/FrontWhiteBay", MiddleOf(i), 0, FloorOf(n), {Across, 1, Up}, WallColour(), Lamp(i, n));
			}
		}
		AllAlong("Street/FrontWhiteTop", TopAt, WallColour());
	}

	void LowWalls()
	{
		AllBays("Street/FrontLowBay");
		AllAlong("Street/FrontLowTop", TopAt, WallColour());
		if (Luck(Lot.Seed, 57) < 0.7)
		{
			Put("Street/FrontLowGable", 0, 0, Lot.Height - 3.0, {Across, 1, 1}, WallColour());
		}
	}

	/** Stair house, water tank and the rest, each where nothing else stands yet. */
	void RoofThings(double deck, double depth)
	{
		struct Spot
		{
			double X, Y, HalfX, HalfY;
		};
		std::vector<Spot> taken;
		const double half = Lot.Width * 0.5;
		unsigned tries = 0;
		const auto place = [&](const char* model, double halfX, double halfY, double fromEdge, double yaw = 0.0)
		{
			const double freeX = half - halfX - 45.0, near = -fromEdge - halfY, far = -depth + halfY + 45.0;
			for (int n = 0; n < 12 && freeX >= 0.0 && far <= near; ++n)
			{
				++tries;
				const double x = (Luck(Lot.Seed, 61, tries) * 2.0 - 1.0) * freeX, y = near + (far - near) * Luck(Lot.Seed, 62, tries);
				if (std::none_of(taken.begin(), taken.end(), [&](const Spot& s) { return std::fabs(s.X - x) < s.HalfX + halfX + 40.0 && std::fabs(s.Y - y) < s.HalfY + halfY + 40.0; }))
				{
					Frame f;
					f.Origin = {x, y, deck};
					f.X = {std::cos(yaw), std::sin(yaw), 0};
					f.Y = {-std::sin(yaw), std::cos(yaw), 0};
					PutAt(model, f, {1, 1, 1}, {1, 1, 1}, Luck(Lot.Seed, 63, tries));
					taken.push_back({x, y, halfX, halfY});
					return;
				}
			}
		};
		// A top storey that stands back, with the machines of the lift.
		static constexpr double Backs[FrontStyle::Count] = {0.0, 0.1, 0.0, 0.25, 0.85, 0.4, 0.9, 0.0};
		bool stairs = Lot.Width > 420.0;
		if (Lot.Width > 820.0 && depth > 900.0 && Luck(Lot.Seed, 28) < Backs[Kind])
		{
			const double x = (Luck(Lot.Seed, 29) * 2.0 - 1.0) * (half - 370.0), y = -300.0 - Luck(Lot.Seed, 30) * (depth - 800.0);
			Put("Street/FrontRoofHouse", x, y, deck, {1, 1, 1}, Pick(CommonBricks, 81), Luck(Lot.Seed, 63));
			taken.push_back({x, y - 220.0, 325.0, 225.0});
			stairs = false;
		}
		// A board for advertisements, on low roofs where one sees it from the street.
		if (Lot.Width > 760.0 && Luck(Lot.Seed, 37) < (Kind == FrontStyle::Low ? 0.6 : Lot.Height < 1900.0 && !Lot.Upper ? 0.15 : 0.0))
		{
			static constexpr Vec3 Boards[] = {{0.80, 0.74, 0.60}, {0.50, 0.09, 0.07}, {0.08, 0.15, 0.32}, {0.85, 0.85, 0.85}, {0.75, 0.50, 0.10}};
			const double wide = std::min((Lot.Width - 60.0) / 624.0, 1.35), x = (Luck(Lot.Seed, 38) - 0.5) * std::max(Lot.Width - 60.0 - 624.0 * wide, 0.0);
			Put("Street/FrontRoofBillboard", x, -130.0, deck, {wide, 1, 1}, Pick(Boards, 39));
			taken.push_back({x, -150.0, 312.0 * wide, 150.0});
		}
		if ((Lot.Height > 1700.0 || Lot.Upper) && Luck(Lot.Seed, 24) < 0.5)
		{
			place(Luck(Lot.Seed, 25) < 0.8 ? "Street/FrontWaterTank" : "Street/FrontWaterTankLow", 200, 200, 190);
		}
		if (stairs)
		{
			place("Street/FrontRoofBulkhead", 142, 206, 260);
		}
		if (Kind == FrontStyle::Office || Kind == FrontStyle::White || Kind == FrontStyle::Loft)
		{
			place("Street/FrontRoofAirHandler", 180, 120, 240);
			place("Street/FrontRoofHvac", 110, 80, 200);
		}
		else
		{
			place("Street/FrontChimney", 73, 43, 200);
			place("Street/FrontSkylight", 110, 90, 200);
		}
		place("Street/FrontRoofFan", 50, 50, 150);
		place("Street/FrontRoofVentPipes", 60, 40, 150);
		if (Luck(Lot.Seed, 26) < 0.5)
		{
			place("Street/FrontRoofAntenna", 60, 40, 60);
		}
		if (Luck(Lot.Seed, 27) < 0.5)
		{
			place("Street/FrontRoofHvac", 110, 110, 200, Pi * 0.5);
		}
	}

	const FrontLot& Lot;
	PlacedList& Out;
	const FrontStyle& Style;
	const int Kind;
	int Bays = 1, Storeys = 1;
	double Base = 0.0, Wide = 0.0, High = 0.0, Across = 1.0, Up = 1.0, TopAt = 0.0;
};

/** Splits a row into houses of different kinds, widths and heights that fill it from end to end. */
inline std::vector<FrontPlan> PlanRow(double length, unsigned seed)
{
	const auto luck = [seed](unsigned question, unsigned a) { return FrontBuilder::Luck(seed, question, a); };
	std::vector<FrontPlan> plans;
	double x = 0.0;
	int before = -1;
	for (unsigned n = 0; x < length - 1.0; ++n)
	{
		// The next kind: never the one next door, rarely the one before that. Low houses stand far apart and not at the start of a row.
		const auto share = [&](int kit)
		{
			const bool again = n > 1 && plans[n - 2].Kit == kit;
			const bool near = n == 0 || std::any_of(plans.end() - std::min(n, 5u), plans.end(), [](const FrontPlan& p) { return p.Kit == FrontStyle::Low; });
			return kit == before || (kit == FrontStyle::Low && near) ? 0.0 : FrontStyle::Of(kit).Share * (again ? 0.25 : 1.0);
		};
		double all = 0.0;
		for (int k = 0; k < FrontStyle::Count; ++k)
		{
			all += share(k);
		}
		double pick = luck(1, n) * all;
		int kit = 0;
		while (kit < FrontStyle::Count - 1 && pick >= share(kit))
		{
			pick -= share(kit++);
		}
		const FrontStyle& style = FrontStyle::Of(kit);
		const int bays = style.FewBays + static_cast<int>(luck(2, n) * (style.ManyBays - style.FewBays + 1));
		int storeys = style.FewStoreys + static_cast<int>(luck(3, n) * (style.ManyStoreys - style.FewStoreys + 1));
		const unsigned own = seed * 1000u + n;
		const auto height = [&style, own](int count) { return FrontBuilder::GroundOf(own) + count * style.Storey + style.Top; };
		// Roof lines that almost meet look like a mistake.
		if (n > 0 && std::fabs(height(storeys) - plans.back().Height) < 130.0)
		{
			storeys += storeys < style.ManyStoreys ? 1 : -1;
		}
		FrontPlan plan;
		plan.From = x;
		plan.To = x + bays * style.Bay + 2.0 * style.End;
		plan.Height = height(std::max(storeys, 1));
		plan.Kit = kit;
		plan.Seed = own;
		plans.push_back(plan);
		x = plan.To;
		before = kit;
	}
	// The last house may run past the end. Drop it if the others fill the row better without it, then stretch them all alike.
	if (plans.size() > 1 && x - length > length - plans.back().From)
	{
		x = plans.back().From;
		plans.pop_back();
	}
	const double stretch = x > 0.0 ? length / x : 1.0;
	for (FrontPlan& plan : plans)
	{
		plan.From *= stretch;
		plan.To *= stretch;
	}
	return plans;
}

inline void BuildFront(const FrontLot& lot, PlacedList& out, std::vector<ShopLight>& lights)
{
	FrontBuilder house(lot, out);
	if (!lot.Upper)
	{
		house.GroundFloor(lights);
	}
	house.Walls();
}

/** `depth` is how far the house reaches back from its front. */
inline void BuildRoof(const FrontLot& lot, double depth, PlacedList& out)
{
	FrontBuilder(lot, out).Roof(depth);
}

/** Brick on the side walls. `left` and `right` say from which height above the foot one can see them, such as that of the roof next door.
	Something like 1e9 leaves a side out. */
inline void BuildSides(const FrontLot& lot, double depth, double left, double right, PlacedList& out)
{
	FrontBuilder(lot, out).Sides(depth, left, right);
}

inline void FrontSolids(const FrontLot& lot, std::vector<FrontSolid>& solids)
{
	if (!lot.Upper)
	{
		PlacedList none;
		FrontBuilder(lot, none).Solids(solids);
	}
}
}
