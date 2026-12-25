// Fronts and roofs of the houses along the streets: how a row is split into houses, and which models each house is made of.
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
			{182.88, 304.80, 135.5, 0, 4, 5, 4, 5, 0.22},
			{203.20, 304.80, 189.7, 0, 4, 6, 3, 6, 0.17},
			{243.84, 352.21, 165.0, 0, 3, 3, 3, 4, 0.09},
			{274.32, 390.00, 175.0, 42, 3, 5, 3, 5, 0.15},
			{304.80, 345.00, 330.0, 0, 4, 6, 6, 9, 0.10},
			{406.40, 365.76, 162.6, 0, 2, 4, 3, 6, 0.12},
			{365.76, 270.93, 121.9, 0, 3, 4, 7, 11, 0.07},
			{284.48, 331.89, 162.6, 0, 3, 5, 1, 1, 0.08},
		};
		return All[std::clamp(kit, 0, Count - 1)];
	}
};

/** Puts one house together. The same lot always gives the same house. */
class FrontBuilder
{
public:
	static constexpr double Shops = 406.4; // height of the ground floor
	static constexpr double Deck = 100.0;  // the roof lies this far below the top of the front

	FrontBuilder(const FrontLot& lot, PlacedList& out)
		: Lot(lot), Out(out), Style(FrontStyle::Of(lot.Kit)), Kind(std::clamp(lot.Kit, 0, FrontStyle::Count - 1))
	{
		Base = Lot.Upper ? 0.0 : Shops;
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
	}

	/** Shops and doors side by side, as wide together as the lot. */
	void GroundFloor(std::vector<ShopLight>& lights)
	{
		double x = -Lot.Width * 0.5;
		const Row row = Units();
		for (int n = 0; n < row.Count; ++n)
		{
			const Unit& unit = *row.Of[n];
			const double wide = unit.Width * row.Stretch;
			Put(unit.Model, x + wide * 0.5, 0, 0, {row.Stretch, 1, 1}, {1, 1, 1}, Luck(Lot.Seed, 11, n));
			if (unit.Light > 0.0)
			{
				lights.push_back({{x + wide * 0.5, 14.0, unit.LightAt}, {unit.Light * row.Stretch, 3.0, 2.0}, unit.Warm});
			}
			x += wide;
		}
	}

	void Solids(std::vector<FrontSolid>& solids) const
	{
		double x = -Lot.Width * 0.5;
		const Row row = Units();
		for (int n = 0; n < row.Count; ++n)
		{
			const Unit& unit = *row.Of[n];
			const double middle = x + unit.Width * row.Stretch * 0.5;
			for (const FrontSolid& s : unit.Stands)
			{
				if (s.High.z > 0.0)
				{
					solids.push_back({{middle + s.Low.x * row.Stretch, s.Low.y, s.Low.z}, {middle + s.High.x * row.Stretch, s.High.y, s.High.z}, s.Material});
				}
			}
			x += unit.Width * row.Stretch;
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
				Put(Decks[kind + (Luck(Lot.Seed, 22, i, j) < 0.3 ? 1 : 0)], -half + (i + 0.5) * wide, -(j + 0.5) * deep, deck, {wide / 300.0, deep / 300.0, 1});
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
	struct Unit
	{
		const char* Model;
		double Width;
		double Light, LightAt; // half the length of its lamp, and how high it hangs
		bool Warm;
		FrontSolid Stands[3]; // what stands on the pavement
	};
	struct Row
	{
		const Unit* Of[12];
		int Count = 0;
		double Stretch = 1.0;
	};

	enum { DoorA, DoorB, DoorC, Shut380, Shut380B, Shut480, Shut480B, Coffee380, Bar480, Deli600 };
	static const Unit& UnitOf(int n)
	{
		static const Unit All[] = {
			{"Street/FrontDoorA140", 140, 0, 0, true, {{{-64, 0, 0}, {64, 60, 15}, Surface::Concrete}, {{-64, 0, 15}, {64, 30, 30}, Surface::Concrete}}},
			{"Street/FrontDoorB140", 140, 0, 0, true, {}},
			{"Street/FrontDoorC140", 140, 0, 0, true, {}},
			{"Street/FrontShopShut380", 380, 0, 0, true, {}},
			{"Street/FrontShopShut380B", 380, 0, 0, true, {}},
			{"Street/FrontShopShut480", 480, 0, 0, true, {}},
			{"Street/FrontShopShut480B", 480, 0, 0, true, {}},
			{"Street/FrontShopCoffee380", 380, 130, 296, true, {{{-135, 38, 0}, {-65, 86, 93}, Surface::Wood}, {{-60, 26, 0}, {50, 52, 46}, Surface::Wood}}},
			{"Street/FrontShopBar480", 480, 160, 296, true, {}},
			{"Street/FrontShopDeli600", 600, 220, 262, false, {{{-272, 0, 0}, {-64, 82, 97}, Surface::Wood}, {{60, 0, 0}, {192, 70, 105}, Surface::Steel}, {{194, 0, 0}, {262, 38, 130}, Surface::Wood}}},
		};
		return All[n];
	}

	/** Finds the shops and doors whose widths add up best to that of the lot. */
	Row Units() const
	{
		double best = 1e9;
		int doors = 0, small = 0, middle = 0, large = 0;
		const int most = static_cast<int>(Lot.Width / 380.0) + 1;
		for (int d = Lot.Width < 520 ? 0 : 1; d <= (Lot.Width > 1300 ? 2 : 1); ++d)
		{
			for (int a = 0; a <= most; ++a)
			{
				for (int b = 0; b <= most; ++b)
				{
					for (int c = 0; c <= (Lot.LitShops ? most : 0); ++c)
					{
						const double sum = 140.0 * d + 380.0 * a + 480.0 * b + 600.0 * c;
						if (sum <= 0.0 || d + a + b + c > 12)
						{
							continue;
						}
						// All that come close are as good as each other.
						const double off = std::max(std::fabs(sum / Lot.Width - 1.0), 0.05) + 0.03 * Luck(Lot.Seed, 31, a * 16 + b, c * 16 + d) + (Lot.LitShops && c != 1 ? 0.02 : 0.0);
						if (off < best)
						{
							best = off;
							doors = d, small = a, middle = b, large = c;
						}
					}
				}
			}
		}
		Row row;
		double sum = 0.0;
		const auto take = [&](int unit)
		{
			row.Of[row.Count++] = &UnitOf(unit);
			sum += UnitOf(unit).Width;
		};
		const bool first = Luck(Lot.Seed, 32) < 0.5; // which end the first door is at
		const int door = Kind == FrontStyle::Office ? DoorC : Kind == FrontStyle::White ? DoorB : static_cast<int>(Luck(Lot.Seed, 33) * 3.0);
		for (int n = 0; n < doors - (first ? 0 : 1); ++n)
		{
			take(door);
		}
		while (small + middle + large > 0)
		{
			const int pick = static_cast<int>(Luck(Lot.Seed, 34, row.Count) * (small + middle + large));
			if (pick < small)
			{
				--small;
				take(Lot.LitShops ? Coffee380 : Luck(Lot.Seed, 35, row.Count) < 0.5 ? Shut380 : Shut380B);
			}
			else if (pick < small + middle)
			{
				--middle;
				take(Lot.LitShops ? Bar480 : Luck(Lot.Seed, 35, row.Count) < 0.5 ? Shut480 : Shut480B);
			}
			else
			{
				--large;
				take(Deli600);
			}
		}
		if (doors > 0 && !first)
		{
			take(door);
		}
		row.Stretch = Lot.Width / sum;
		return row;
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

	double MiddleOf(int bay) const { return (bay + 0.5 - Bays * 0.5) * Wide; }
	double FloorOf(int storey) const { return Base + storey * High; }
	template <size_t N> const Vec3& Pick(const Vec3 (&from)[N], unsigned question) const { return from[static_cast<size_t>(Luck(Lot.Seed, question) * N)]; }
	double Lamp(int bay, int storey, unsigned question = 41) const { return Luck(Lot.Seed * 31u + static_cast<unsigned>(std::lround(Lot.Width)), question, bay, storey); }

	const Vec3& FrameColour() const
	{
		static constexpr Vec3 All[] = {{1, 1, 1}, {0.07, 0.10, 0.075}, {0.05, 0.05, 0.055}, {0.24, 0.13, 0.08}, {0.86, 0.80, 0.66}, {1, 1, 1}, {0.16, 0.20, 0.22}};
		return Pick(All, 51);
	}
	const Vec3& MetalColour() const
	{
		static constexpr Vec3 All[] = {{0.15, 0.20, 0.16}, {0.27, 0.12, 0.09}, {0.52, 0.48, 0.40}, {0.07, 0.07, 0.075}, {0.90, 0.86, 0.76}, {0.30, 0.24, 0.18}};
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
	void FireEscape(bool wide, double middle, double stretch)
	{
		static constexpr Vec3 Irons[] = {{0.10, 0.10, 0.11}, {0.16, 0.10, 0.08}, {0.09, 0.13, 0.11}, {0.06, 0.06, 0.065}};
		const Vec3& iron = Pick(Irons, 53);
		for (int n = 0; n < Storeys; ++n)
		{
			const bool low = n == 0 && !Lot.Upper, last = n == Storeys - 1 && Storeys > 1;
			const char* model = wide ? (last ? "Street/FrontFireEscapeBTop" : low ? "Street/FrontFireEscapeBDrop" : "Street/FrontFireEscapeB")
				: (last ? "Street/FrontFireEscapeATop" : low ? "Street/FrontFireEscapeADrop" : "Street/FrontFireEscapeA");
			Put(model, middle, 0, FloorOf(n), {stretch, 1, High / 304.8}, iron);
		}
	}

	/** Puts the same model on every bay at one height. */
	void AllAlong(const char* model, double z, const Vec3& tint, double up = 1.0, double out = 1.0)
	{
		for (int i = 0; i < Bays; ++i)
		{
			Put(model, MiddleOf(i), 0, z, {Across, out, up}, tint, Lamp(i, 99));
		}
	}

	void TenementWalls()
	{
		static constexpr Vec3 Bricks[] = {{1, 1, 1}, {0.72, 0.66, 0.66}, {1.15, 0.95, 0.80}, {0.62, 0.52, 0.50}, {0.95, 0.78, 0.70}};
		static constexpr const char* Sashes[] = {"Street/FrontSash", "Street/FrontSashTwo", "Street/FrontSashSix"};
		const Vec3& brick = Pick(Bricks, 54);
		const char* sash = Sashes[static_cast<size_t>(Luck(Lot.Seed, 55) * 3.0)];
		const char* wall = Luck(Lot.Seed, 56) < 0.55 ? "Street/FrontTenementBay" : "Street/FrontTenementBayArch";
		for (int n = 0; n < Storeys; ++n)
		{
			for (int i = 0; i < Bays; ++i)
			{
				Put(wall, MiddleOf(i), 0, FloorOf(n), {Across, 1, Up}, brick);
				Window(sash, "Street/FrontSashOpen", i, n, 74.5, true);
			}
			if (n == 0 || n == Storeys - 1)
			{
				AllAlong("Street/FrontTenementBand", FloorOf(n), {1, 1, 1});
			}
		}
		const Vec3& metal = MetalColour();
		AllAlong("Street/FrontTenementTop", TopAt, metal);
		for (const double side : {-1.0, 1.0})
		{
			Put("Street/FrontTenementTopEnd", side * (Lot.Width * 0.5 - 16.0), 0, TopAt, {1, 1, 1}, metal);
		}
		if (Bays > 3 && Luck(Lot.Seed, 57) < 0.4)
		{
			Put("Street/FrontTenementGable", 0, 0, Lot.Height, {Across, 1, 1}, metal);
		}
		if (Bays > 3)
		{
			FireEscape(false, Bays % 2 == 0 ? 0.0 : (Luck(Lot.Seed, 58) < 0.5 ? -0.5 : 0.5) * Wide, Across);
		}
	}

	void ArchWalls()
	{
		static constexpr Vec3 Bricks[] = {{1, 1, 1}, {0.80, 0.70, 0.58}, {0.62, 0.36, 0.28}, {1.10, 1.04, 0.92}, {0.45, 0.42, 0.40}};
		const Vec3& brick = Pick(Bricks, 54);
		for (int n = 0; n < Storeys; ++n)
		{
			for (int i = 0; i < Bays; ++i)
			{
				Put("Street/FrontArchBay", MiddleOf(i), 0, FloorOf(n), {Across, 1, Up}, brick);
				Window("Street/FrontSashArch", nullptr, i, n, 67.7, true);
			}
		}
		AllAlong("Street/FrontArchTop", TopAt, brick);
		if (Bays > 3 && Luck(Lot.Seed, 57) < 0.65)
		{
			Put("Street/FrontArchGable", 0, 0, Lot.Height - 6.0, {Across, 1, 1}, brick);
		}
		if (Bays > 3 && Luck(Lot.Seed, 59) < 0.75)
		{
			FireEscape(true, Bays % 2 == 0 ? 0.0 : (Luck(Lot.Seed, 58) < 0.5 ? -0.5 : 0.5) * Wide, Across);
		}
	}

	void BrownstoneWalls()
	{
		static constexpr Vec3 Stones[] = {{1, 1, 1}, {1.35, 1.25, 1.15}, {0.75, 0.68, 0.66}, {2.2, 2.35, 2.4}};
		const Vec3& stone = Pick(Stones, 54);
		for (int n = 0; n < Storeys; ++n)
		{
			const char* wall = n == 0 ? "Street/FrontBrownstoneBayBow" : n == 1 ? "Street/FrontBrownstoneBayGable" : "Street/FrontBrownstoneBay";
			for (int i = 0; i < Bays; ++i)
			{
				Put(wall, MiddleOf(i), 0, FloorOf(n), {Across, 1, Up}, stone);
				Window("Street/FrontSashTall", nullptr, i, n, 62.0, false);
			}
		}
		AllAlong("Street/FrontBrownstoneTop", TopAt, MetalColour());
	}

	void IronWalls()
	{
		static constexpr Vec3 Irons[] = {{1, 1, 1}, {0.80, 0.74, 0.60}, {0.30, 0.38, 0.34}, {0.085, 0.09, 0.10}, {0.46, 0.20, 0.15}, {0.52, 0.60, 0.66}};
		const Vec3& iron = Pick(Irons, 54);
		const double end = (Lot.Width - Style.End) * 0.5;
		for (int n = 0; n < Storeys; ++n)
		{
			for (int i = 0; i < Bays; ++i)
			{
				Put("Street/FrontIronBay", MiddleOf(i), 0, FloorOf(n), {Across, 1, Up}, iron, Lamp(i, n));
				if (i > 0)
				{
					Put("Street/FrontIronColumn", MiddleOf(i) - Wide * 0.5, 0, FloorOf(n), {1, 1, Up}, iron);
				}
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
		static constexpr Vec3 Stones[] = {{1, 1, 1}, {1.25, 1.22, 1.15}, {0.82, 0.70, 0.56}, {0.62, 0.62, 0.62}, {1.05, 0.82, 0.66}};
		const Vec3& stone = Pick(Stones, 54);
		for (int n = 0; n < Storeys; ++n)
		{
			for (int i = 0; i < Bays; ++i)
			{
				Put(n == 0 && !Lot.Upper ? "Street/FrontOfficeBase" : "Street/FrontOfficeBay", MiddleOf(i), 0, FloorOf(n), {Across, 1, Up}, stone, Lamp(i, n));
			}
		}
		AllAlong("Street/FrontOfficeTop", TopAt, stone);
	}

	void LoftWalls()
	{
		static constexpr Vec3 Bricks[] = {{1, 1, 1}, {0.70, 0.62, 0.58}, {1.2, 1.0, 0.82}, {0.50, 0.47, 0.46}};
		const Vec3& brick = Pick(Bricks, 54);
		for (int n = 0; n < Storeys; ++n)
		{
			for (int i = 0; i < Bays; ++i)
			{
				Put("Street/FrontLoftBay", MiddleOf(i), 0, FloorOf(n), {Across, 1, Up}, brick, Lamp(i, n));
			}
		}
		AllAlong("Street/FrontLoftTop", TopAt, brick);
		if (Bays > 1 && Luck(Lot.Seed, 57) < 0.6)
		{
			Put("Street/FrontLoftGable", 0, 0, Lot.Height - 4.0, {Across, 1, 1}, brick);
		}
		if (Luck(Lot.Seed, 59) < 0.6)
		{
			FireEscape(true, MiddleOf(static_cast<int>(Luck(Lot.Seed, 58) * Bays)), Across);
		}
	}

	void WhiteWalls()
	{
		static constexpr Vec3 Bricks[] = {{1, 1, 1}, {0.85, 0.80, 0.70}, {0.62, 0.42, 0.33}, {0.72, 0.76, 0.78}};
		const Vec3& brick = Pick(Bricks, 54);
		const int balcony = static_cast<int>(Luck(Lot.Seed, 58) * Bays); // one stack of them, two in a wide house
		for (int n = 0; n < Storeys; ++n)
		{
			for (int i = 0; i < Bays; ++i)
			{
				const bool out = n > 0 && (i == balcony || (Bays > 3 && i == Bays - 1 - balcony));
				Put(out ? "Street/FrontWhiteBayBalcony" : "Street/FrontWhiteBay", MiddleOf(i), 0, FloorOf(n), {Across, 1, Up}, brick, Lamp(i, n));
			}
		}
		AllAlong("Street/FrontWhiteTop", TopAt, brick);
	}

	void LowWalls()
	{
		static constexpr Vec3 Bricks[] = {{1, 1, 1}, {1.2, 1.12, 0.95}, {0.62, 0.50, 0.46}, {0.86, 0.60, 0.46}};
		const Vec3& brick = Pick(Bricks, 54);
		for (int n = 0; n < Storeys; ++n)
		{
			for (int i = 0; i < Bays; ++i)
			{
				Put("Street/FrontLowBay", MiddleOf(i), 0, FloorOf(n), {Across, 1, Up}, brick, Lamp(i, n));
			}
		}
		AllAlong("Street/FrontLowTop", TopAt, brick);
		if (Luck(Lot.Seed, 57) < 0.7)
		{
			Put("Street/FrontLowGable", 0, 0, Lot.Height - 3.0, {Across, 1, 1}, brick);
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
		const auto place = [&](const char* model, double halfX, double halfY, double fromEdge, double yaw = 0.0, double scale = 1.0)
		{
			const double freeX = half - halfX - 45.0, near = -fromEdge - halfY, far = -depth + halfY + 45.0;
			if (freeX < 0.0 || far > near)
			{
				return false;
			}
			for (int n = 0; n < 12; ++n)
			{
				++tries;
				const double x = (Luck(Lot.Seed, 61, tries) * 2.0 - 1.0) * freeX, y = near + (far - near) * Luck(Lot.Seed, 62, tries);
				const bool free = std::none_of(taken.begin(), taken.end(), [&](const Spot& s) { return std::fabs(s.X - x) < s.HalfX + halfX + 40.0 && std::fabs(s.Y - y) < s.HalfY + halfY + 40.0; });
				if (free)
				{
					Frame f;
					f.Origin = {x, y, deck};
					f.X = {std::cos(yaw), std::sin(yaw), 0};
					f.Y = {-std::sin(yaw), std::cos(yaw), 0};
					PutAt(model, f, {scale, scale, scale}, {1, 1, 1}, Luck(Lot.Seed, 63, tries));
					taken.push_back({x, y, halfX, halfY});
					return true;
				}
			}
			return false;
		};
		const bool tall = Lot.Height > 1700.0 || Lot.Upper;
		if (tall && Luck(Lot.Seed, 24) < 0.75)
		{
			place(Luck(Lot.Seed, 25) < 0.8 ? "Street/FrontWaterTank" : "Street/FrontWaterTankLow", 200, 200, 190);
		}
		if (Lot.Width > 420.0)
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
			place("Street/FrontRoofHvac", 110, 80, 200, 1.5708);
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
		// The next kind: never the one next door, and never two low houses close to each other.
		const auto free = [&](int kit) { return kit != before && !(kit == FrontStyle::Low && (n == 0 || (n > 1 && plans[n - 2].Kit == kit))); };
		double all = 0.0;
		for (int kit = 0; kit < FrontStyle::Count; ++kit)
		{
			all += free(kit) ? FrontStyle::Of(kit).Share : 0.0;
		}
		double pick = luck(1, n) * all;
		int kit = -1;
		for (int k = 0; k < FrontStyle::Count && (kit < 0 || pick > 0.0); ++k)
		{
			if (free(k))
			{
				kit = k;
				pick -= FrontStyle::Of(k).Share;
			}
		}
		const FrontStyle& style = FrontStyle::Of(kit);
		const int bays = style.FewBays + static_cast<int>(luck(2, n) * (style.ManyBays - style.FewBays + 1));
		int storeys = style.FewStoreys + static_cast<int>(luck(3, n) * (style.ManyStoreys - style.FewStoreys + 1));
		const auto height = [&style](int count) { return FrontBuilder::Shops + count * style.Storey + style.Top; };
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
		plan.Seed = seed * 1000u + n;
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

inline void FrontSolids(const FrontLot& lot, std::vector<FrontSolid>& solids)
{
	if (!lot.Upper)
	{
		PlacedList none;
		FrontBuilder(lot, none).Solids(solids);
	}
}
}
