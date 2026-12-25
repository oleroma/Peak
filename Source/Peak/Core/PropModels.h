// What stands in the rooms and in the street, as it is drawn. The boxes of CityLayout stay what bodies and bullets meet;
// a model is built to fill the boxes it stands for, so cover looks as large as it is.
//
// Every model has two levels: the near one with bevels and small parts, the far one with a fraction of the triangles.
// Units are true centimetres, axes as in the rest of Core. Models that are laid out to size (planks, rods, curtains,
// rubble) are one unit or a round length long and are stretched by the placement.
#pragma once

#include "Shapes.h"

namespace PeakCore
{
/** Materials of the parts. Paint is chosen by each placement, all others are the same everywhere. */
enum class PropFinish : uint8_t { Paint, Wood, DarkWood, Steel, Chrome, Black, White, Cloth, Paper, Window, Glass, Leaf, Soil, Concrete, Rust, RedLamp, Glow, GreenGlow, Dish, Break, Count };

/** Colours of whole things. The first thirteen follow Surface, so a box hands its own colour on to its model. */
enum class PropPaint : uint8_t
{
	Concrete, DarkConcrete, Drywall, Glass, Steel, Asphalt, Wood, Rubble, Light, Fabric, White, WarmLight, Ember,
	CarRed, CarBlue, CarSilver, CarBlack, CarCream, CarGreen, Navy, Olive, Mustard, Linen, Carton, BottleGreen, BottleBrown, Count
};

/** A material by name with its numbers. PeakProps and the viewer both read these. */
struct PropLook
{
	const char* Material;
	double Red, Green, Blue, Roughness, Metallic;
};

inline const PropLook& LookOf(PropFinish finish)
{
	static constexpr PropLook Looks[] = {
		{"M_Body", .4, .4, .4, .7, 0}, // Paint, replaced by the placement
		{"M_Wood", .23, .12, .055, .6, 0}, {"M_Wood", .075, .038, .02, .5, 0}, {"M_Metal", .16, .17, .19, .42, .8}, {"M_Body", .5, .51, .53, .2, 1},
		{"M_Body", .014, .014, .016, .55, 0}, {"M_Body", .43, .42, .39, .38, 0}, {"M_Fabric", .13, .13, .15, .95, 0}, {"M_Body", .42, .398, .337, .9, 0},
		{"M_Body", .006, .008, .01, .06, 0}, {"M_Glass", .32, .45, .47, .06, 0}, {"M_Body", .035, .085, .028, .6, 0}, {"M_Body", .03, .021, .014, 1, 0},
		{"M_Concrete", .3, .285, .265, .95, 0}, {"M_Surface", .05, .034, .027, .95, .2}, {"M_Body", .2, .008, .006, .2, 0}, {"M_Glow", 2.2, 1.15, .42, 1, 0},
		{"M_Glow", .1, 1.1, .4, 1, 0}, {"M_Body", .5, .49, .455, .2, 0}, {"M_Break", .33, .31, .275, 1, 0}};
	static_assert(sizeof(Looks) / sizeof(Looks[0]) == static_cast<size_t>(PropFinish::Count), "one look per finish");
	return Looks[static_cast<size_t>(finish)];
}

inline const PropLook& LookOf(PropPaint paint)
{
	static constexpr PropLook Looks[] = {
		{"M_Concrete", .36, .34, .31, .9, 0}, {"M_Concrete", .16, .155, .15, .9, 0}, {"M_Plaster", .5, .475, .415, .95, 0}, {"M_Glass", .32, .45, .47, .06, 0},
		{"M_Metal", .13, .14, .16, .45, .8}, {"M_Surface", .045, .045, .05, .7, 0}, {"M_Wood", .23, .12, .055, .6, 0}, {"M_Concrete", .27, .25, .225, 1, 0},
		{"M_Glow", 1.5, 1.25, .9, 1, 0}, {"M_Fabric", .17, .07, .06, 1, 0}, {"M_Body", .405, .396, .378, .45, 0}, {"M_Glow", 1.7, .85, .3, 1, 0}, {"M_Glow", 2, .35, .04, 1, 0},
		{"M_Body", .19, .012, .01, .22, .1}, {"M_Body", .018, .045, .11, .22, .2}, {"M_Body", .33, .34, .35, .26, .5}, {"M_Body", .013, .014, .016, .2, .1},
		{"M_Body", .5, .47, .4, .28, 0}, {"M_Body", .02, .055, .04, .24, .2}, {"M_Fabric", .035, .05, .085, 1, 0}, {"M_Fabric", .085, .09, .055, 1, 0},
		{"M_Fabric", .26, .15, .035, 1, 0}, {"M_Fabric", .46, .43, .37, 1, 0}, {"M_Body", .27, .17, .085, .95, 0}, {"M_Body", .01, .05, .02, .1, 0}, {"M_Body", .06, .022, .006, .1, 0}};
	static_assert(sizeof(Looks) / sizeof(Looks[0]) == static_cast<size_t>(PropPaint::Count), "one look per paint");
	return Looks[static_cast<size_t>(paint)];
}

enum class PropKind : uint8_t
{
	// Cars. The windows are models of their own, so that they can break.
	Sedan, Hatch, Offroad, BurntCar, SedanWindows, HatchWindows, OffroadWindows, CarDoor, CarDoorway, CarLights,
	// Seats, tables, beds
	OfficeChair, DiningChair, Stool, Sofa, Armchair, Bed, NightTable, Table, PedestalTable, ClothTable, FoldingTable, Desk, Computer, Laptop,
	// On and around them
	PlaceSetting, WineGlass, Bottle, Mug, Pot, Candle, Cake, TableLamp, FloorLamp, WallLamp, PendantLamp, Bulb, LampHousing, Television,
	// Storage and kitchens
	Bookcase, Books, Cupboard, Sideboard, Filing, KitchenUnit, WallUnit, Sink, Fridge, Carton, Crate, Suitcase, Bag, Curtain, Plant, Pillow, Shoe,
	// Work places
	ServerRack, Reception, BarCounter, PoolTable, ShopShelf, Till, Trolley, Freezer, GymMachine, Stretcher, Blanket, WorkLamp, WorkLampHead, Pram, RoofUnit, Extinguisher,
	// The building
	DoorLeaf, DoorFrame, WindowFrame, Radiator, StairRail, CeilingServices, CeilingGrid, ExitSign, StreetLamp, Rod, Plank,
	// What broke
	RockA, RockB, SlabPiece, SlabCrumbs, BrokenWall, BrokenEdge,
	// The houses across the street, and what stands on their pavement
	HouseWindow, HouseBlind, HouseDoor, ShopFront, ShopShutter, Awning, AirUnit, Manhole, Drain, LitterBin, BusStop, Lorry,
	// The large ones in the street, each made of several models
	BusBody, BusBay, BusSeats, BusDoor, BusTrim, BusWindows, HeavyWheel, VanBody, VanTrim, VanWindows, LorryCab, BusSign, BusCab,
	// Front doors of the cars, closed ones and the open one of the right side
	SedanDoor, HatchDoor, OffroadDoor, SedanDoorRight, HatchDoorRight, OffroadDoorRight, CarDoorRight,
	// Work places and bathrooms, continued
	SpeedGate, GuardDesk, Bathtub, Washstand,
	// What hangs on walls: flat, never to be bumped into. WallSwitch stays the first of them.
	WallSwitch, WallSocket, Thermostat, Landscape, Portrait, Abstract, WallMirror, CoatRack, Whiteboard, NoticeBoard, WallClock, HoseCabinet, WallSign, DoorPlate, WallPanel, WallCrack, Seaside,
	// More pictures, so that no room has the same one twice: two of 70 by 50, three of 70 by 100, three of 30 by 40
	Bridge, Plains, Arches, Blocks, Stem, Couple, Dog, Cottage,
	Count
};

/** How far a kind is drawn, in centimetres. Small things go first; nothing pops at arm's length. */
inline double PropSight(PropKind kind)
{
	switch (kind)
	{
	case PropKind::Sedan: case PropKind::Hatch: case PropKind::Offroad: case PropKind::BurntCar:
	case PropKind::SedanWindows: case PropKind::HatchWindows: case PropKind::OffroadWindows: case PropKind::StreetLamp: case PropKind::RoofUnit:
	case PropKind::HouseWindow: case PropKind::HouseBlind: case PropKind::HouseDoor: case PropKind::ShopFront: case PropKind::ShopShutter: case PropKind::Lorry:
	case PropKind::BusBody: case PropKind::BusBay: case PropKind::BusTrim: case PropKind::BusWindows: case PropKind::VanBody: case PropKind::VanWindows: case PropKind::LorryCab: case PropKind::BusSign: case PropKind::BusCab:
	case PropKind::SedanDoor: case PropKind::HatchDoor: case PropKind::OffroadDoor: case PropKind::SedanDoorRight: case PropKind::HatchDoorRight: case PropKind::OffroadDoorRight:
		return 14000;
	case PropKind::CarDoor: case PropKind::CarDoorRight: case PropKind::CarDoorway: case PropKind::CarLights: case PropKind::RockA: case PropKind::RockB: case PropKind::SlabPiece:
	case PropKind::Awning: case PropKind::BusStop: case PropKind::BusSeats: case PropKind::BusDoor: case PropKind::HeavyWheel: case PropKind::VanTrim:
		return 9000;
	case PropKind::BrokenEdge: case PropKind::WindowFrame: case PropKind::Curtain: case PropKind::PendantLamp: case PropKind::TableLamp:
		return 6000;
	case PropKind::WineGlass: case PropKind::Mug: case PropKind::PlaceSetting: case PropKind::Bottle: case PropKind::Candle: case PropKind::Laptop: case PropKind::Shoe: case PropKind::Books: case PropKind::Pot:
		return 1500;
	case PropKind::WallSwitch: case PropKind::WallSocket: case PropKind::Thermostat: case PropKind::DoorPlate:
		return 1100;
	case PropKind::Portrait: case PropKind::WallClock: case PropKind::CoatRack: case PropKind::WallSign: case PropKind::WallCrack: case PropKind::WallMirror:
	case PropKind::Couple: case PropKind::Dog: case PropKind::Cottage:
		return 1700;
	case PropKind::Landscape: case PropKind::Seaside: case PropKind::Abstract: case PropKind::Whiteboard: case PropKind::NoticeBoard: case PropKind::HoseCabinet: case PropKind::WallPanel:
	case PropKind::Bridge: case PropKind::Plains: case PropKind::Arches: case PropKind::Blocks: case PropKind::Stem:
		return 2200;
	case PropKind::Rod: case PropKind::Bulb:
		return 4000;
	case PropKind::StairRail: case PropKind::CeilingServices: case PropKind::CeilingGrid: case PropKind::ExitSign: case PropKind::Radiator: case PropKind::Plank: case PropKind::DoorFrame:
		return 2400;
	default:
		return 3200;
	}
}

/** Only what is as large as a car is worth a shadow. */
inline bool PropShadow(PropKind kind)
{
	return kind <= PropKind::BurntCar || kind == PropKind::StreetLamp || kind == PropKind::RoofUnit || kind == PropKind::Lorry
		|| kind == PropKind::BusBody || kind == PropKind::VanBody || kind == PropKind::LorryCab;
}

/** Pictures that fill the same frame and can hang in each other's place. Empty for anything else. */
inline std::vector<PropKind> PicturesLike(PropKind kind)
{
	static const std::vector<PropKind> Sizes[] = {{PropKind::Landscape, PropKind::Seaside, PropKind::Bridge, PropKind::Plains},
		{PropKind::Abstract, PropKind::Arches, PropKind::Blocks, PropKind::Stem}, {PropKind::Portrait, PropKind::Couple, PropKind::Dog, PropKind::Cottage}};
	for (const auto& size : Sizes)
	{
		if (std::find(size.begin(), size.end(), kind) != size.end())
		{
			return size;
		}
	}
	return {};
}

namespace PropShapes
{
using namespace Shapes;

/** Collects the parts of one model. The far level gets the same calls and makes simpler solids of them. */
class Maker
{
public:
	explicit Maker(bool fine) : Fine(fine) {}

	const bool Fine;
	ShapeBuilder Mesh;

	void Add(const Solid& solid, PropFinish finish, double crease = 50.0) { Mesh.Add(solid, static_cast<int>(finish), crease); }
	/** With its mirror image on the other side of the x axis. */
	void Pair(Solid solid, PropFinish finish, double crease = 50.0)
	{
		Add(solid, finish, crease);
		Add(solid.Mirror(), finish, crease);
	}
	Solid Block(const Vec3& lo, const Vec3& hi, double bevel) const { return Fine && bevel > 0.0 ? BevelBox(lo, hi, bevel) : SharpBox(lo, hi); }
	void Box(PropFinish finish, const Vec3& lo, const Vec3& hi, double bevel = 0.8) { Add(Block(lo, hi, bevel), finish); }
	/** For what nobody misses from across the room. */
	void Small(PropFinish finish, const Vec3& lo, const Vec3& hi, double bevel = 0.0)
	{
		if (Fine)
		{
			Box(finish, lo, hi, bevel);
		}
	}
	/** Upholstery: a box that is round all over. More power is squarer. */
	Solid Cushion(const Vec3& lo, const Vec3& hi, double power = 5.0, int around = 16, int rows = 8) const
	{
		if (!Fine)
		{
			const Vec3 size = hi - lo;
			return BevelBox(lo, hi, 0.22 * std::min({size.x, size.y, size.z}));
		}
		const Vec3 c = (lo + hi) * 0.5, h = (hi - lo) * 0.5;
		const auto bend = [power](double v) { return std::copysign(std::pow(std::fabs(v), 2.0 / power), v); };
		std::vector<ShapeRing> rings;
		for (int row = 0; row <= rows; ++row)
		{
			const double polar = Pi * row / rows, s = std::sin(polar), up = std::cos(polar);
			ShapeRing ring;
			for (int i = 0; i < (row == 0 || row == rows ? 1 : around); ++i)
			{
				const double a = 2.0 * Pi * i / around;
				ring.push_back(row == 0 || row == rows ? c + Vec3{0, 0, h.z * bend(up)} : c + Vec3{h.x * bend(std::cos(a)) * bend(s), h.y * bend(std::sin(a)) * bend(s), h.z * bend(up)});
			}
			rings.push_back(ring);
		}
		return Loft(rings);
	}
	/**
	 * A sewn cushion: a flat box of foam with piping around its upper seam, a face that is a little domed and has sunk in
	 * where people sit. Its thickness runs along z, or along y for the ones to lean on, whose face is then towards +y.
	 */
	Solid Pad(const Vec3& lo, const Vec3& hi, bool upright = false, double crown = 2.0, double sag = 1.6) const
	{
		const double wide = (hi.x - lo.x) * 0.5, deep = (upright ? hi.z - lo.z : hi.y - lo.y) * 0.5, thick = (upright ? hi.y - lo.y : hi.z - lo.z) - crown;
		const double round = std::min(thick * 0.22, 2.6);
		// How far in from the largest outline, and how high.
		const std::vector<Corner> fine = {{round, 0}, {0.3, round}, {0.0, thick - round - 1.1}, {-0.6, thick - round - 0.7}, {-0.6, thick - round}, {0.4, thick - round + 0.4}, {round * 1.5, thick + 0.2}, {deep * 0.42, thick + crown}, {deep * 0.75, thick + crown - sag}};
		const std::vector<Corner> plain = {{0, 0}, {0, thick - round}, {round * 1.6, thick + crown * 0.4}};
		std::vector<ShapeRing> rings;
		for (const Corner& level : Fine ? fine : plain)
		{
			ShapeRing ring;
			const double u = wide - level.u, v = deep - level.u, r = std::min({4.5, u * 0.5, v * 0.5});
			const auto put = [&](double x, double y)
			{
				// The cloth is held at the corners and gives between them; no two sides give alike.
				const double slack = Fine ? 0.7 * std::sin(x * 0.13 + level.v * 0.2 + lo.x) + 0.5 * std::sin(y * 0.17 + 1.0) : 0.0;
				const double a = x + (std::fabs(x) > u - 0.1 ? slack * 0.8 : 0.0), b = y + (std::fabs(y) > v - 0.1 ? slack * 0.8 : 0.0), h = level.v + (level.v > thick ? slack * 0.7 : 0.0);
				ring.push_back(upright ? Vec3{(lo.x + hi.x) * 0.5 + a, lo.y + h, (lo.z + hi.z) * 0.5 + b} : Vec3{(lo.x + hi.x) * 0.5 + a, (lo.y + hi.y) * 0.5 + b, lo.z + h});
			};
			for (int corner = 0; corner < 4; ++corner)
			{
				const double sx = corner == 0 || corner == 3 ? 1 : -1, sy = corner < 2 ? 1 : -1;
				if (!Fine)
				{
					put(sx * u, sy * v);
					continue;
				}
				const bool first = corner % 2 == 0; // which of the two ends of this corner comes first on the way around
				put(sx * (first ? u : u - r), sy * (first ? v - r : v));
				put(sx * (u - r * 0.29), sy * (v - r * 0.29));
				put(sx * (first ? u - r : u), sy * (first ? v : v - r));
				put(corner % 2 == 0 ? 0 : sx * u, corner % 2 == 0 ? sy * v : 0);
			}
			rings.push_back(ring);
		}
		return Loft(rings);
	}
	void Soft(PropFinish finish, const Vec3& lo, const Vec3& hi, double power = 5.0) { Add(Cushion(lo, hi, power), finish, 70.0); }
	int Round(int around) const { return Fine ? around : std::max(around / 2, 5); }
	void Pole(PropFinish finish, const Vec3& a, const Vec3& b, double r0, double r1 = -1.0, int around = 8)
	{
		const Vec3 hint = std::fabs(Normalized(b - a).z) > 0.9 ? Vec3{1, 0, 0} : Vec3{0, 0, 1};
		Add(Wire({a, b}, {r0, r1 < 0.0 ? r0 : r1}, hint, Round(around)), finish);
	}
	void Path(PropFinish finish, const std::vector<Vec3>& way, double r, const Vec3& hint, int around = 7) { Add(Wire(way, {r}, hint, Round(around)), finish, 70.0); }
	/** Turned around an upright axis: the outline is height and radius. */
	Solid Turned(const Vec3& foot, const Outline& outline, int around) const
	{
		return Lathe(outline, Round(around)).Warp([&](const Vec3& p) { return foot + Vec3{p.z, p.y, p.x}; });
	}
	void Turn(PropFinish finish, const Vec3& foot, const Outline& outline, int around = 14, double crease = 50.0) { Add(Turned(foot, outline, around), finish, crease); }
};

/** A sheet with a thickness: rows of points as they are seen from outside, and the same rows on its back. */
inline Solid Skin(const std::vector<ShapeRing>& outer, const std::vector<ShapeRing>& inner)
{
	std::vector<ShapeRing> rings;
	for (size_t i = 0; i < outer.size(); ++i)
	{
		ShapeRing ring = outer[i];
		ring.insert(ring.end(), inner[i].rbegin(), inner[i].rend());
		rings.push_back(ring);
	}
	return Loft(rings);
}

/** Four corners on a surface with two running numbers: a goes along, b goes up. The upper edge may lean. */
struct Field
{
	double A0, A1, B0, B1; // the lower edge runs from A0 to A1 at height B0
	double TopA0, TopA1; // and the upper one between these
	double EndB0, EndB1; // heights at the A1 end
	Field(double a0, double a1, double b0, double b1) : Field(a0, a1, b0, b1, a0, a1, b0, b1) {}
	Field(double a0, double a1, double b0, double b1, double t0, double t1) : Field(a0, a1, b0, b1, t0, t1, b0, b1) {}
	Field(double a0, double a1, double b0, double b1, double t0, double t1, double e0, double e1) : A0(a0), A1(a1), B0(b0), B1(b1), TopA0(t0), TopA1(t1), EndB0(e0), EndB1(e1) {}
};

/** A piece of a curved surface as a panel of its own, lifted off it: lamps, pillars and seals follow the body this way. */
template <typename Surface>
Solid Panel(const Surface& at, const Field& f, int along, int up, double out, double thick)
{
	std::vector<ShapeRing> outer, inner;
	for (int j = 0; j <= up; ++j)
	{
		ShapeRing o, i;
		const double v = static_cast<double>(j) / up;
		for (int n = 0; n <= along; ++n)
		{
			const double u = static_cast<double>(n) / along;
			const double a = Lerp(Lerp(f.A0, f.A1, u), Lerp(f.TopA0, f.TopA1, u), v), b = Lerp(Lerp(f.B0, f.EndB0, u), Lerp(f.B1, f.EndB1, u), v);
			const Vec3 p = at(a, b), du = at(a + 0.02, b) - at(a - 0.02, b), dv = at(a, b + 0.02) - at(a, b - 0.02);
			Vec3 normal = Normalized(Cross(du, dv));
			normal = Dot(normal, p - Vec3{p.x * 0.6, 0, 60}) < 0.0 ? -normal : normal;
			o.push_back(p + normal * out);
			i.push_back(p + normal * (out - thick));
		}
		outer.push_back(o);
		inner.push_back(i);
	}
	return Skin(outer, inner);
}

// ---------------------------------------------------------------- cars

/** The side view of a car in a few numbers. Heights are above the road, x counts forwards from the middle. */
struct CarShape
{
	double Nose, Hood, Belt, Deck, Tail; // heights of the bonnet at its front and rear, below the windows, of the boot, of its end
	double GlassFront, GlassRear, RoofFront, RoofRear, Roof;
	double Sill, Wheel;
};

inline const CarShape& ShapeOf(PropKind kind)
{
	static constexpr CarShape Shapes[] = {
		{66, 85, 89, 92, 86, 104, -150, 32, -82, 143, 22, 32},   // Sedan
		{67, 86, 91, 95, 88, 108, -200, 38, -164, 147, 22, 32}, // Hatch
		{80, 96, 99, 101, 96, 92, -206, 42, -184, 152, 31, 35}, // Offroad
		{65, 85, 90, 93, 84, 108, -200, 38, -164, 145, 12, 27}}; // BurntCar, on its rims
	return Shapes[kind == PropKind::Offroad || kind == PropKind::OffroadWindows ? 2 : kind == PropKind::Hatch || kind == PropKind::HatchWindows ? 1 : kind == PropKind::BurntCar ? 3 : 0];
}

constexpr double CarAxle = 138.0, CarHalf = 222.0, CarEnd = 186.0; // beyond CarEnd the body is a nose or a tail

/** Half the width: a car is widest between its axles. */
inline double CarSide(double x)
{
	const double end = Ramp(std::fabs(x), 60, CarEnd);
	return 88.0 - 4.5 * end * end;
}
inline double CarTop(const CarShape& s, double x)
{
	if (x > s.GlassFront)
	{
		const double t = Ramp(x, s.GlassFront, CarHalf);
		return Lerp(s.Hood + 2, s.Nose, t * t * 0.75 + t * 0.25);
	}
	if (x < s.GlassRear)
	{
		const double t = Ramp(-x, -s.GlassRear, CarHalf);
		return Lerp(s.Deck, s.Tail, t * t);
	}
	return Lerp(s.Deck, s.Hood + 2, Ramp(x, s.GlassRear, s.GlassFront)) - 1.0;
}

/** The right half of a slice, from the middle of the floor to the middle of the bonnet. The doors are hollow above the
 *  sill and carry a shoulder line, which is what makes them look like pressed metal. */
inline Outline CarSlice(const CarShape& s, double x, double low)
{
	const double w = CarSide(x), top = CarTop(s, x);
	Outline out = {{0, low}, {w - 10, low}, {w - 3, low + 2.5}, {w - 0.4, Lerp(s.Sill, top, 0.25)}, {w - 2.2, Lerp(s.Sill, top, 0.5)}, {w, top - 15}, {w - 2.4, top - 8}, {w - 7.5, top - 1.8}, {w * 0.8, top + 0.3}, {0, top + 2}};
	// Above a wheel only the upper part is left, and it has to stay in the same place.
	const Outline whole = out;
	for (size_t i = 3; i < 7; ++i)
	{
		const double v = std::max(out[i].v, low + 0.5 * static_cast<double>(i));
		size_t k = 3;
		while (k < 7 && whole[k + 1].v < v)
		{
			++k;
		}
		out[i] = {v > whole[3].v ? Lerp(whole[k].u, whole[k + 1].u, Ramp(v, whole[k].v, whole[k + 1].v)) : whole[i].u, v};
	}
	if (low > s.Sill + 8.0)
	{
		out[2] = {out[3].u - 0.4, low + 0.6};
	}
	return out;
}

/** A point on the side of the car, by its height on the slice: 2 is the sill, 5 the shoulder line, 7 the window ledge. */
inline Vec3 CarFlank(const CarShape& s, double x, double level)
{
	const Outline slice = CarSlice(s, x, s.Sill + 2.0);
	const size_t i = static_cast<size_t>(Clamp(std::floor(level), 1.0, 8.0));
	const double t = level - static_cast<double>(i);
	return {x, Lerp(slice[i].u, slice[i + 1].u, t), Lerp(slice[i].v, slice[i + 1].v, t)};
}

constexpr double DoorRear = -16.0, DoorFore = 78.0; // the opening of the front doors

/** The slice where the front doors are: a sill, the floor and a tunnel in the middle. The doors are models of their own. */
inline Outline CarCabin(const CarShape& s, double x)
{
	const double w = CarSide(x), low = s.Sill + 2.0, sill = s.Sill + 9.0;
	return {{0, low}, {w - 10, low}, {w - 3, low + 2.5}, {w - 3.5, sill}, {w - 12, sill + 0.4}, {14, sill + 1}, {12, sill + 17}, {8, sill + 19}, {4, sill + 19.4}, {0, sill + 19.6}};
}

inline Solid CarShell(const CarShape& s, bool fine, bool cabin)
{
	const double arch = s.Wheel + 5.0;
	std::vector<double> stations = {-CarEnd};
	const int steps = fine ? 8 : 4;
	for (const double axle : {-CarAxle, CarAxle})
	{
		stations.push_back(axle - arch - 0.4);
		for (int n = 0; n <= steps; ++n)
		{
			stations.push_back(axle - arch * std::cos(Pi * n / steps));
		}
		stations.push_back(axle + arch + 0.4);
		if (axle < 0.0)
		{
			for (const double x : cabin ? std::vector<double>{DoorRear - 0.2, DoorRear + 0.2, DoorFore - 0.2, DoorFore + 0.2} : std::vector<double>{-40.0, 40.0})
			{
				stations.push_back(x);
			}
		}
	}
	stations.push_back(CarEnd);
	std::vector<ShapeRing> rings;
	for (const double x : stations)
	{
		const double away = std::min(std::fabs(x - CarAxle), std::fabs(x + CarAxle));
		const double low = away < arch ? std::max(s.Sill + 2.0, s.Wheel + std::sqrt(arch * arch - away * away)) : s.Sill + 2.0;
		Outline half = cabin && x > DoorRear && x < DoorFore ? CarCabin(s, x) : CarSlice(s, x, low);
		if (!fine)
		{
			half = {half[0], {half[3].u, half[1].v}, half[5], half[7], half[9]};
		}
		ShapeRing ring;
		for (const Corner& c : Symmetric(half))
		{
			ring.push_back({x, c.u, c.v});
		}
		rings.push_back(ring);
	}
	return Loft(rings);
}

/**
 * The nose (way 1) or the tail (way -1) as one surface that runs around the corners from one front wing to the other:
 * turn goes from 0 on the right side over 6 in the middle to 12 on the left, level from the chin at 0 over the edge of the
 * bumper at 3 and the lamps at 5 to 6 to the rim of the bonnet at 8.
 */
inline Vec3 CarCap(const CarShape& s, double way, double turn, double level)
{
	const double n = s.Nose, t = s.Tail, u = s.Sill;
	const std::array<Corner, 9> nose = {{{213, u + 2}, {219.5, u + 5}, {CarHalf, Lerp(u, n, 0.33)}, {221.4, n - 22}, {217.6, n - 19}, {216.6, n - 15}, {214, n - 3.5}, {209, n + 1.5}, {200, CarTop(s, 200) + 0.3}}};
	const std::array<Corner, 9> tail = {{{211, u + 4}, {218, u + 7}, {CarHalf, u + 16}, {221.6, u + 27}, {217.6, u + 30}, {217, Lerp(u + 30, t, 0.4)}, {216.4, t - 7}, {213, t - 0.5}, {204, CarTop(s, -204) + 0.3}}};
	const std::array<Corner, 9>& front = way > 0.0 ? nose : tail;
	const Outline slice = CarSlice(s, way * CarEnd, s.Sill + 2.0);
	static constexpr double At[] = {1, 2, 3, 3.6, 4, 4.6, 6, 7, 8}; // which points of the slice the rows start from
	// Between whole numbers it is as straight as the triangles of the body are, or what lies on it would sink in.
	const auto row = [&](size_t i, double column)
	{
		const size_t k = std::min(static_cast<size_t>(At[i]), slice.size() - 2);
		const double f = At[i] - static_cast<double>(k), y = Lerp(slice[k].u, slice[k + 1].u, f), z = Lerp(slice[k].v, slice[k + 1].v, f);
		const double angle = column * Pi / 12.0, c = std::cos(angle), d = std::max(std::sin(angle), 0.0), reach = std::pow(d, 0.66);
		return Vec3{way * Lerp(CarEnd, front[i].u, reach), y * std::copysign(std::pow(std::fabs(c), 0.66), c), Lerp(z, front[i].v, std::min(1.0, d * 1.15))};
	};
	const double b = Clamp(level, 0.0, 8.0);
	const size_t i = std::min(static_cast<size_t>(b), size_t{7});
	const double column = Clamp(std::floor(turn), 0.0, 11.0), part = turn - column;
	const Vec3 lo = row(i, column) * (1.0 - part) + row(i, column + 1) * part, hi = row(i + 1, column) * (1.0 - part) + row(i + 1, column + 1) * part;
	return lo + (hi - lo) * (b - static_cast<double>(i));
}

/** The glass house: k runs around it from the middle of the windscreen at 0 along the right side to 12 at the rear, up from 0 to 1. */
inline Vec3 CarGlass(const CarShape& s, double k, double up)
{
	const bool left = k < 0.0;
	k = std::min(std::fabs(k), 12.0);
	const double front = Lerp(s.GlassFront, s.RoofFront, up), rear = Lerp(s.GlassRear, s.RoofRear, up);
	const std::array<Corner, 13> plan = {{{front, 0}, {front - 1.5, 0.36}, {front - 5, 0.68}, {front - 10, 0.89}, {front - 14.5, 0.96}, {front - 20, 0.985}, {Lerp(front, rear, 0.5), 1.02}, {rear + 18, 0.985}, {rear + 12, 0.95},
		{rear + 7, 0.88}, {rear + 3, 0.62}, {rear + 0.8, 0.32}, {rear, 0}}};
	const size_t i = std::min(static_cast<size_t>(k), size_t{11});
	const double t = k - static_cast<double>(i), x = Lerp(plan[i].u, plan[i + 1].u, t);
	const double lean = up * (2.0 - up) * 0.3 + up * 0.7; // the sides curve in towards the roof
	const double y = Lerp(plan[i].v, plan[i + 1].v, t) * Lerp(78.5, 60, lean);
	const double arc = (x - s.RoofFront * 0.6 - s.RoofRear * 0.4) / 110.0; // a roof is highest above the front seats
	return {x, left ? -y : y, Lerp(s.Belt - 3, s.Roof - 5.5 - 5.0 * arc * arc, up)};
}
/** Where on the side of the glass house an x is. */
inline double CarGlassAt(const CarShape& s, double x, double up)
{
	const double front = CarGlass(s, 5, up).x, middle = CarGlass(s, 6, up).x, rear = CarGlass(s, 7, up).x;
	return x > middle ? 6.0 - Ramp(x, middle, front) : 7.0 - Ramp(x, rear, middle);
}
inline ShapeRing CarGlassRing(const CarShape& s, double up, double out, bool fine)
{
	static constexpr double Many[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}, Few[] = {0, 2, 3.4, 5, 7, 8.6, 10, 12};
	const size_t count = fine ? std::size(Many) : std::size(Few);
	ShapeRing ring;
	for (size_t n = 0; n < 2 * count - 2; ++n)
	{
		const size_t i = n < count ? n : 2 * count - 2 - n;
		const double k = fine ? Many[i] : Few[i];
		Vec3 p = CarGlass(s, n < count ? k : -k, up);
		const Vec3 away = Normalized({(p.x - (s.GlassFront + s.GlassRear) * 0.5) * 0.35, p.y, 0});
		ring.push_back(p + away * out);
	}
	return ring;
}

/** Clear glass: the seats and the wheel show behind it, and the windscreen is a surface with a bow. */
inline void CarWindows(Maker& m, PropKind kind)
{
	const CarShape& s = ShapeOf(kind);
	std::vector<ShapeRing> rings;
	const int rows = m.Fine ? 4 : 2;
	for (int n = 0; n <= rows; ++n)
	{
		rings.push_back(CarGlassRing(s, 0.02 + 0.95 * n / rows, -0.4, m.Fine));
	}
	m.Add(Loft(rings), PropFinish::Glass, 40);
}

inline void CarWheel(Maker& m, PropKind kind, double x, double side)
{
	const bool burnt = kind == PropKind::BurntCar;
	const double r = ShapeOf(kind).Wheel, rim = r * 0.68;
	const auto place = [&](Solid solid) { return solid.Warp([&](const Vec3& p) { return Vec3{x + p.y, side * (63.0 + p.x), r + p.z}; }); };
	if (!m.Fine)
	{
		m.Add(place(Lathe({{0, r}, {21, r - 1}, {21.5, rim}, {13, rim * 0.9}}, 7)), burnt ? PropFinish::Rust : PropFinish::Black);
		if (!burnt)
		{
			m.Add(place(Lathe({{12, rim * 0.8}, {17, rim * 0.8}}, 5)), PropFinish::Steel);
		}
		return;
	}
	if (!burnt)
	{
		// The tread is flat, the sidewall bulges and falls back to the rim, and behind the spokes it is dark.
		m.Add(place(Lathe({{3, r}, {18, r}, {20.8, r - 1.8}, {22.6, (r + rim) * 0.5 + 1}, {21.2, rim + 0.4}, {8, rim - 1.5}}, 14)), PropFinish::Black, 40);
	}
	const PropFinish metal = burnt ? PropFinish::Rust : PropFinish::Chrome;
	m.Add(place(Lathe({{burnt ? 0.0 : 12.0, rim - 0.6}, {21.8, rim + 0.5}, {21.4, rim - 1.5}}, 14, true)), metal);
	constexpr int spokes = 7;
	for (int n = 0; n < spokes; ++n)
	{
		const double a = n * 2.0 * Pi / spokes + x * 0.01;
		Solid spoke = SharpBox({16, -2.4, 2}, {19.6, 2.4, rim - 0.6});
		spoke.Warp([&](const Vec3& p)
		{
			const double out = p.z / rim, y = p.y * Lerp(1.25, 0.8, out); // slim at the rim, and dished towards the hub
			return Vec3{p.x + 1.4 * out - 1.2, y * std::cos(a) + p.z * std::sin(a), p.z * std::cos(a) - y * std::sin(a)};
		});
		m.Add(place(spoke), metal);
	}
	m.Add(place(Lathe({{14, 4.6}, {18.8, 4.4}, {19.6, 3}}, 7)), metal);
}

inline void Car(Maker& m, PropKind kind)
{
	const CarShape& s = ShapeOf(kind);
	const bool burnt = kind == PropKind::BurntCar, sedan = kind == PropKind::Sedan, rough = kind == PropKind::Offroad;
	const PropFinish paint = burnt ? PropFinish::Rust : PropFinish::Paint, black = PropFinish::Black, trim = burnt ? PropFinish::Rust : PropFinish::Black;
	m.Add(CarShell(s, m.Fine, !burnt), paint, 46);
	if (burnt)
	{
		m.Box(black, {-205, -64, s.Sill - 3}, {205, 64, s.Sill + 32}, 0);
	}
	else
	{
		m.Box(black, {-205, -64, s.Sill - 3}, {DoorRear - 1, 64, s.Sill + 32}, 0);
		m.Small(black, {DoorFore + 1, -64, s.Sill - 3}, {205, 64, s.Sill + 32});
		m.Small(black, {DoorRear + 0.5, -76, s.Sill}, {DoorFore - 0.5, 76, s.Sill + 11}); // the carpet
	}
	const auto nose = [&](double turn, double level) { return CarCap(s, 1, turn, level); };
	const auto tail = [&](double turn, double level) { return CarCap(s, -1, turn, level); };
	const auto house = [&](double k, double up) { return CarGlass(s, k, up); };
	const auto flank = [&](double x, double level) { return CarFlank(s, x, level); };

	// Nose and tail wrap around the corners.
	for (const double way : {1.0, -1.0})
	{
		std::vector<ShapeRing> rows;
		const int around = m.Fine ? 12 : 6;
		for (const double level : m.Fine ? std::vector<double>{0, 1, 2, 3, 4, 5, 6, 7, 8} : std::vector<double>{0, 2, 4, 6, 8})
		{
			ShapeRing row;
			for (int n = 0; n <= around; ++n)
			{
				row.push_back(CarCap(s, way, 12.0 * n / around, level));
			}
			rows.push_back(row);
		}
		m.Add(Loft(rows), paint, 50);
	}
	// Bonnet and boot lie on the body as sheets of their own, so there is a gap along their edges.
	const auto lid = [&](double from, double to, int rows)
	{
		std::vector<ShapeRing> outer, inner;
		for (int n = 0; n <= rows; ++n)
		{
			const double t = static_cast<double>(n) / rows, x = Lerp(from, to, t), top = CarTop(s, x), wide = CarSide(x) * Lerp(0.79, 0.68, t * t);
			ShapeRing o, i;
			for (const double y : m.Fine ? std::vector<double>{-1, -0.96, -0.6, 0, 0.6, 0.96, 1} : std::vector<double>{-1, 0, 1})
			{
				const double a = std::fabs(y), edge = std::max(n == rows ? 4.0 : 0.0, a > 0.98 ? 0.7 : 0.0);
				const double swell = a < 0.98 && a > 0.3 && a < 0.9 ? 0.7 : 0.0; // two folds run along it
				o.push_back({x + (x > 0 ? 6.0 : -4.0) * t * (1.0 - a * a), y * wide, top + 3.0 + swell - 1.4 * a - edge});
				i.push_back({o.back().x, y * wide, top - (n == rows ? 7.0 : 2.5)});
			}
			outer.push_back(o);
			inner.push_back(i);
		}
		m.Add(Skin(outer, inner), paint, 32);
	};
	lid(s.GlassFront - 3, 203, m.Fine ? 4 : 1);
	if (sedan)
	{
		lid(s.GlassRear + 3, -207, m.Fine ? 3 : 1);
	}

	// The roof reaches down over the upper edge of the windows, one sheet with the frames of the doors.
	std::vector<ShapeRing> roof = {CarGlassRing(s, 0.945, 0.8, m.Fine)};
	const ShapeRing edge = CarGlassRing(s, 1, 0.5, m.Fine);
	const double centre = (s.RoofFront + s.RoofRear) * 0.5;
	for (const auto& step : m.Fine ? std::vector<Corner>{{1, 0}, {0.93, 2.2}, {0.62, 5.2}, {0, 6.3}} : std::vector<Corner>{{1, 0}, {0.8, 4}, {0, 6.3}})
	{
		ShapeRing ring;
		for (const Vec3& p : edge)
		{
			ring.push_back({centre + (p.x - centre) * Lerp(step.u, 1.0, step.u > 0.7 ? 0.35 : 0.0), p.y * step.u, step.u > 0.0 ? p.z + step.v : s.Roof - 5.5 + step.v});
			if (step.u == 0.0)
			{
				ring.back().x = centre;
				break;
			}
		}
		roof.push_back(ring);
	}
	m.Add(Loft(roof), paint, 45);

	// Pillars: narrow sheets that follow the glass, the wide ones between black seals.
	const auto pillar = [&](double low0, double low1, double high0, double high1, PropFinish finish, double seal)
	{
		const int rows = m.Fine ? 2 : 1, wide = m.Fine && std::fabs(low1 - low0) > 1.2 ? 2 : 1;
		m.Pair(Panel(house, {low0, low1, 0.02, 0.97, high0, high1}, wide, rows, 0.9, 2.4), finish, 60);
		if (m.Fine && seal > 0.0)
		{
			m.Pair(Panel(house, {low0 - seal, low0 + 0.05, 0.02, 0.97, high0 - seal, high0 + 0.05}, 1, 1, 0.3, 1.2), black, 60);
			m.Pair(Panel(house, {low1 - 0.05, low1 + seal * 3.0, 0.02, 0.97, high1 - 0.05, high1 + seal * 3.0}, 1, 1, 0.3, 1.2), black, 60);
		}
	};
	const auto on = [&](double x, double up) { return CarGlassAt(s, x, up); };
	pillar(3.2, 4.6, 3.2, 4.6, paint, 0.0);
	pillar(on(-13, 0), on(-22, 0), on(-13, 1), on(-20, 1), trim, 0);
	if (sedan)
	{
		pillar(on(-108, 0), 9.0, on(-66, 1), 9.0, paint, 0.03);
	}
	else
	{
		pillar(on(-102, 0), on(-110, 0), on(-96, 1), on(-103, 1), trim, 0);
		pillar(on(rough ? -174 : -160, 0), 9.0, on(rough ? -162 : -143, 1), 9.0, paint, 0.03);
	}
	if (m.Fine)
	{
		// The rubber below the door windows, and the black field at the foot of the windscreen.
		m.Pair(Panel(house, {4.6, 7.0, 0, 0.09}, 2, 1, 0.7, 2), burnt ? trim : black, 60);
		m.Add(Panel(house, {-3, 3, 0.02, 0.12}, 6, 1, 0.3, 2), black, 60);
	}

	// What shows through the glass: seats, dashboard and wheel in front of a dark floor.
	const PropFinish seat = trim;
	m.Box(black, {s.GlassRear + 24, -66, s.Belt - 3}, {burnt ? s.GlassFront - 18 : DoorRear, 66, s.Deck + 2}, 0);
	for (const double x : {4.0, -76.0})
	{
		if (x < 0.0 && !m.Fine && !burnt)
		{
			break; // nobody makes out the rear seats from that far
		}
		for (const double y : {-33.0, 33.0})
		{
			const bool whole = !burnt && x > 0.0; // the front seats can be seen from the door
			Solid back = SharpBox({x - 9, y - 23, whole ? s.Sill + 22 : s.Belt}, {x + 2, y + 23, s.Belt + 25});
			if (whole && m.Fine)
			{
				m.Add(SharpBox({x + 2, y - 23, s.Sill + 14}, {x + 53, y + 23, s.Sill + 27}).Warp([&](const Vec3& p) { return Vec3{p.x, p.y, p.z + 0.06 * (p.x - x)}; }), seat);
			}
			m.Add(back.Warp([&](const Vec3& p) { return Vec3{p.x - 0.25 * (p.z - s.Belt), y + (p.y - y) * Lerp(1.0, 0.8, Ramp(p.z, s.Belt, s.Belt + 25)), p.z}; }), seat);
			m.Small(seat, {x - 13, y - 11, s.Belt + 27}, {x - 6, y + 11, s.Belt + 38});
		}
	}
	for (const double x : {-CarAxle, CarAxle})
	{
		CarWheel(m, kind, x, 1);
		CarWheel(m, kind, x, -1);
	}
	if (!burnt)
	{
		// The tail lamps go around the corner.
		m.Pair(Panel(tail, sedan ? Field(1, 5, 5, 6, 1, 4.6) : Field(1, 4, 5, 6), m.Fine ? (sedan ? 4 : 3) : 1, 1, 0.8, 2.5), PropFinish::RedLamp, 60);
		m.Pair(Panel(nose, {2, 5, 5, 6}, m.Fine ? 3 : 1, 1, m.Fine ? 0.2 : 0.6, 2), m.Fine ? black : PropFinish::Dish, 60);
	}
	if (!m.Fine)
	{
		m.Add(Panel(nose, {5.1, 6.9, 5.1, 6}, 1, 1, 0.5, 2), black);
		return;
	}
	m.Box(black, {s.GlassFront - 46, -66, burnt ? s.Belt : s.Belt - 24}, {s.GlassFront - 20, 66, s.Belt + 8}, 0);
	Solid steer = Lathe({{-1.2, 16.5}, {0, 17.7}, {1.2, 16.5}, {0, 15.3}}, 9, true);
	m.Add(steer.Pitch(24).Move({s.GlassFront - 56, -33, s.Belt + 7}), black, 80);

	// The lips of the wheel arches stand out from the wings.
	const double arch = s.Wheel + 5.0;
	const auto skinAt = [&](double x, double z)
	{
		const Outline slice = CarSlice(s, x, s.Sill + 2.0);
		size_t k = 2;
		while (k < 6 && slice[k + 1].v < z)
		{
			++k;
		}
		return Lerp(slice[k].u, slice[k + 1].u, Ramp(z, slice[k].v, slice[k + 1].v));
	};
	for (const double axle : {-CarAxle, CarAxle})
	{
		std::vector<ShapeRing> lip;
		for (int n = 0; n <= 7; ++n)
		{
			const double a = Pi * (0.03 + 0.94 * n / 7.0), c = -std::cos(a), d = std::sin(a), proud = rough ? 2.2 : 0.9, wide = rough ? 5.5 : 2.6;
			const auto at = [&](double r, double out) { return Vec3{axle + c * r, skinAt(axle + c * r, s.Wheel + d * r) + out, s.Wheel + d * r}; };
			lip.push_back({at(arch - 0.6, -9), at(arch - 0.6, proud), at(arch + wide * 0.5, proud), at(arch + wide, -1.5)});
		}
		m.Pair(Loft(lip), rough ? trim : paint, 50);
	}
	m.Pair(SharpBox({-99, 79, s.Sill - 1}, {99, 86.2, s.Sill + 4.5}), trim);

	// Bumpers, grille and the gap of the tailgate.
	m.Add(Panel(nose, {1, 11, 0, rough ? 2.0 : 1.0}, 10, 1, 0.35, 2), trim, 60);
	m.Add(Panel(nose, {5.02, 6.98, 5, 6}, 2, 1, 0.3, 2), black, 60);
	m.Add(Panel(nose, {4, 8, 1.2, 1.95, 4.2, 7.8}, 4, 1, 0.3, 2), black, 60);
	const auto line = [&](double x0, double x1, double level0, double level1) { m.Pair(Panel(flank, {x0 - 0.3, x0 + 0.3, level0, level1, x1 - 0.3, x1 + 0.3}, 1, 4, 0.3, 1), black); };
	if (burnt)
	{
		line(78, 80, 3, 7);
		line(-16, -16, 3, 7);
	}
	line(-93, -99, 3, 7);
	m.Add(Panel(tail, {3, 9, 4.0, 4.12}, 6, 1, 0.3, 1), black, 60);
	if (burnt)
	{
		return;
	}
	for (const double level : {5.18, 5.42, 5.66})
	{
		m.Add(Panel(nose, {5.06, 6.94, level, level + 0.09}, 2, 1, 0.9, 1.2), PropFinish::Steel);
	}
	m.Add(Panel(nose, {5, 7, 5.94, 6}, 2, 1, 1.2, 1.6), PropFinish::Chrome);
	m.Pair(Panel(flank, {-87, -69, 5.1, 5.55}, 1, 1, 0.15, 1), black);
	m.Pair(Panel(flank, {-88, -71, 5.28, 5.5}, 1, 1, 2.4, 1.2), paint);
	// Two reflectors behind a clear lens.
	for (const auto& lamp : {std::array<double, 2>{4.3, 5.4}, {3.3, 4.6}})
	{
		const Vec3 at = nose(lamp[0], 5.55);
		Solid bowl = Lathe({{-1.5, lamp[1]}, {0.9, lamp[1]}, {0.1, lamp[1] * 0.5}, {0.9, 0}}, 6);
		m.Pair(bowl.Move(at + Vec3{0.6, 0, 0}), PropFinish::Chrome, 40);
	}
	m.Pair(Panel(nose, {2, 5, 5, 6}, 3, 1, 1.9, 0.8), PropFinish::Glass, 60);
	m.Pair(Panel(tail, sedan ? Field(4, 4.6, 5.3, 5.7) : Field(3, 3.8, 5.1, 5.4), 1, 1, 1.2, 1), PropFinish::Dish);
	// Number plates with something on them.
	const Vec3 ahead = nose(6, 2.7), behind = tail(6, sedan ? 5.4 : 5.1);
	for (const double way : {1.0, -1.0})
	{
		const Vec3 at = way > 0.0 ? ahead : behind;
		m.Add(SharpBox({at.x - 1.2, -26, at.z - 5.6}, {at.x + 1.2, 26, at.z + 5.6}), PropFinish::White);
		for (const double y : {-16.0, -6.5, 5.0, 16.0}) // groups of letters and digits, as far as anyone can read them
		{
			const double tall = 2.7, wide = y == -6.5 ? 1.6 : 4.0;
			m.Add(SharpBox({at.x - 1.3, y - wide, at.z - tall}, {at.x + 1.3, y + wide, at.z + tall}), black);
		}
	}
	// Mirrors on their feet, and the wipers at rest.
	const double stand = s.GlassFront - 29;
	Solid mirror = m.Cushion({stand - 5, 85, s.Belt + 4}, {stand + 6, 101, s.Belt + 15}, 3.6, 7, 4);
	m.Pair(mirror.Warp([&](const Vec3& p) { return Vec3{p.x - 0.25 * (p.y - 85) + (p.x > stand ? -0.2 * std::fabs(p.z - s.Belt - 9) : 0), p.y, p.z}; }), paint, 70);
	m.Pair(SharpBox({stand - 8.6, 87.5, s.Belt + 5.6}, {stand - 7.4, 99, s.Belt + 13.4}), PropFinish::Window);
	m.Pair(SharpBox({stand - 3, 76, s.Belt + 1.5}, {stand + 3, 88, s.Belt + 5.5}), black);
	for (const double k : {-2.7, 0.6})
	{
		const Vec3 foot = CarGlass(s, k, 0.05), tip = CarGlass(s, k + 2.0, 0.14);
		m.Pole(black, foot + Vec3{1.2, 0, 1}, tip + Vec3{1, 0, 1}, 0.6, 0.45, 4);
	}
}

/** A closed front door, a sheet that lies in the opening of its car. Side 1 is the right one. */
inline void ClosedDoor(Maker& m, PropKind car, double side)
{
	const CarShape& s = ShapeOf(car);
	const auto flank = [&](double x, double level) { return CarFlank(s, x, level); };
	const auto put = [&](Solid solid, PropFinish finish) { m.Add(side > 0.0 ? solid : solid.Mirror(), finish, 46); };
	std::vector<ShapeRing> outer, inner;
	for (const double level : m.Fine ? std::vector<double>{2.4, 3, 4, 5, 6, 7, 7.3} : std::vector<double>{2.4, 5, 7.3})
	{
		ShapeRing o, i;
		for (const double x : m.Fine ? std::vector<double>{DoorRear + 0.3, 14, 46, DoorFore - 0.3} : std::vector<double>{DoorRear, DoorFore})
		{
			o.push_back(flank(x, level) + Vec3{0, 0.1, 0});
			i.push_back(o.back() - Vec3{0, 6, 0});
		}
		outer.push_back(o);
		inner.push_back(i);
	}
	put(Skin(outer, inner), PropFinish::Paint);
	put(SharpBox({DoorRear + 6, 74, s.Sill + 20}, {DoorFore - 6, 80, s.Belt - 6}), PropFinish::Cloth);
	if (m.Fine)
	{
		for (const double x : {DoorRear + 0.1, DoorFore - 0.1}) // the gap around it
		{
			put(Panel(flank, {x - 0.3, x + 0.3, 2.6, 7}, 1, 4, 0.3, 1), PropFinish::Black);
		}
		put(Panel(flank, {-7, 11, 5.1, 5.55}, 1, 1, 0.25, 1), PropFinish::Black);
		put(Panel(flank, {-8, 9, 5.28, 5.5}, 1, 1, 2.5, 1.2), PropFinish::Paint);
	}
}

/** An open door: hinge at the origin, the leaf runs along x with its window. The left one has its outside at +y. */
inline void CarDoor(Maker& m, double out)
{
	const auto put = [&](Solid solid, PropFinish finish, double crease = 50.0) { m.Add(out > 0.0 ? solid : solid.Mirror(), finish, crease); };
	// The sheet follows the flank of the car: hollow above the sill, a shoulder below the window.
	std::vector<ShapeRing> rings;
	for (const double x : m.Fine ? std::vector<double>{0, 1.2, 46, 91.8, 93} : std::vector<double>{0, 93})
	{
		const double in = m.Fine && (x < 1.0 || x > 92.0) ? 1.0 : 0.0;
		rings.push_back({{x, -3.5, 33 + in}, {x, 1.5 - in, 33 + in}, {x, 3.6 - in, 45}, {x, 2.2 - in, 60}, {x, 4.2 - in, 74}, {x, 2.0 - in, 82}, {x, -1.5, 88}, {x, -3.5, 88}});
	}
	put(Loft(rings), PropFinish::Paint, 40);
	// The card inside: cloth over plastic, an armrest with the pull, a pocket and the loudspeaker.
	put(SharpBox({4, -5.2, 36}, {89, -3, 87}), PropFinish::Black);
	put(m.Block({8, -6.6, 62}, {86, -4.6, 82}, 0.8), PropFinish::Cloth);
	std::vector<Vec3> frame = {{3, -1, 87}, {40, -3, 131}, {50, -3.6, 135}, {84, -3.6, 136}, {91, -1, 87}};
	put(Wire(frame, {1.8}, {0, 1, 0}, m.Round(6)), PropFinish::Black, 60);
	if (!m.Fine)
	{
		return;
	}
	put(m.Block({22, -12, 58}, {72, -4.6, 64}, 1.6), PropFinish::Black);
	put(m.Block({12, -9.5, 38}, {58, -4.6, 48}, 1.2), PropFinish::Black);
	put(Lathe({{0, 8}, {1.6, 7.4}, {1.0, 5}, {0.4, 0}}, 12).Warp([](const Vec3& p) { return Vec3{74 + p.y, -5.2 - p.x, 46 + p.z}; }).FaceOutwards(), PropFinish::Steel);
	put(SharpBox({28, -8, 70}, {38, -6.4, 73}), PropFinish::Chrome);
	put(SharpBox({72, 2.5, 76}, {88, 6.4, 78.6}), PropFinish::Paint);
	put(SharpBox({92.6, -2, 58}, {93.6, 1, 68}), PropFinish::Chrome); // the lock
	put(SharpBox({0.4, -2.6, 86.5}, {92, -0.2, 89.2}), PropFinish::Black);
}

/** What shows around the opening when the door is open: the sill with its plate and the seals. The same from both ends,
 *  so that it serves for either side. */
inline void CarDoorway(Maker& m)
{
	m.Box(PropFinish::Steel, {DoorRear + 8, -84.6, 31}, {DoorFore - 8, -77, 32}, 0);
	for (const double x : {DoorRear + 0.2, DoorFore - 1.8})
	{
		m.Box(PropFinish::Black, {x, -83.6, 32}, {x + 1.6, -80, 84}, 0);
	}
	m.Small(PropFinish::Black, {DoorRear + 1, -80.6, 31}, {DoorFore - 1, -79, 33.4});
	for (const double z : {46.0, 72.0})
	{
		m.Small(PropFinish::Chrome, {DoorRear + 0.2, -82, z - 2}, {DoorRear + 2.4, -78, z + 2});
		m.Small(PropFinish::Chrome, {DoorFore - 2.4, -82, z - 2}, {DoorFore - 0.2, -78, z + 2});
	}
}

// ---------------------------------------------------------------- seats, tables, beds

/** Sits facing -y, as the box chair does: its back is at +y. */
inline void OfficeChair(Maker& m)
{
	for (int n = 0; n < 5; ++n)
	{
		const double a = n * 0.4 * Pi + 0.3, c = std::cos(a), d = std::sin(a);
		m.Pole(PropFinish::Black, {3 * c, 3 * d, 11}, {29 * c, 29 * d, 7.5}, 2.6, 1.5, 6);
		if (m.Fine)
		{
			Solid wheel = Rod(-2.2, 2.2, 3.3, 0.6, 8);
			m.Add(wheel.Warp([&](const Vec3& p) { return Vec3{29 * c - p.x * d + p.y * c, 29 * d + p.x * c + p.y * d, 3.3 + p.z}; }), PropFinish::Black);
		}
	}
	m.Turn(PropFinish::Chrome, {0, 0, 0}, {{9, 3.6}, {26, 3.6}, {26, 2.2}, {43, 2.2}}, 10);
	m.Box(PropFinish::Black, {-11, -12, 41}, {11, 16, 45}, 1);
	m.Soft(PropFinish::Cloth, {-25, -25, 43.5}, {25, 23, 53}, 4.5);
	Solid back = m.Cushion({-22, 21, 58}, {22, 28, 106}, 4.5);
	m.Add(back.Warp([](const Vec3& p) { return Vec3{p.x, p.y + 0.004 * p.x * p.x * -1.0 + 0.0022 * (p.z - 66) * (p.z - 66), p.z}; }), PropFinish::Cloth, 70);
	m.Path(PropFinish::Black, {{0, 10, 42}, {0, 27, 44}, {0, 30, 54}, {0, 28, 80}}, 2.2, {1, 0, 0}, 6);
	for (const double x : {-27.0, 27.0})
	{
		m.Path(PropFinish::Black, {{x * 0.7, 6, 43}, {x, 6, 46}, {x, 6, 64}}, 1.6, {0, 1, 0}, 6);
		m.Box(PropFinish::Black, {x - 3, -9, 64}, {x + 3, 16, 67}, 1.2);
	}
}

/** Its back is at -x. */
inline void DiningChair(Maker& m)
{
	Solid seat = m.Block({-21, -21.5, 43}, {22, 21.5, 46.5}, 1.4);
	m.Add(seat.Warp([](const Vec3& p) { return Vec3{p.x, p.y * (p.x < 0 ? 0.92 : 1.0), p.z}; }), PropFinish::Paint);
	for (const double y : {-18.5, 18.5})
	{
		m.Path(PropFinish::Paint, {{-22, y, 0}, {-19, y, 44}, {-20.5, y, 70}, {-25, y, 93}}, 1.9, {0, 1, 0}, 6);
		m.Pole(PropFinish::Paint, {20.5, y * 1.08, 0}, {18.5, y, 43}, 1.4, 2.1, 6);
		m.Small(PropFinish::Paint, {-18, y - 0.8, 36}, {18, y + 0.8, 43});
	}
	m.Small(PropFinish::Paint, {17.5, -18, 36.5}, {19, 18, 43});
	const auto rail = [&](double x, double z0, double z1)
	{
		std::vector<ShapeRing> rings;
		for (int n = 0; n <= 4; ++n)
		{
			const double y = -19.5 + n * 9.75, bow = x + 2.6 * (y * y / 380.0 - 1.0);
			rings.push_back({{bow - 0.9, y, z0}, {bow + 0.9, y, z0}, {bow + 0.1, y, z1}, {bow - 1.7, y, z1}});
		}
		m.Add(Loft(rings), PropFinish::Paint);
	};
	rail(-21.8, 82, 93);
	rail(-19.8, 63, 69);
}

inline void Stool(Maker& m)
{
	m.Turn(PropFinish::Cloth, {0, 0, 0}, {{70, 16}, {72, 18}, {76, 18}, {78, 15}, {78.6, 0}});
	m.Turn(PropFinish::Chrome, {0, 0, 0}, {{0, 20}, {1.5, 20}, {4, 5}, {5, 2.4}, {70, 2.4}});
	Solid ring = Lathe({{28.8, 14.2}, {30, 15.4}, {31.2, 14.2}, {30, 13}}, m.Round(16), true);
	m.Add(ring.Warp([](const Vec3& p) { return Vec3{p.z, p.y, p.x}; }), PropFinish::Chrome, 70);
	m.Pole(PropFinish::Chrome, {-14, 0, 30}, {14, 0, 30}, 0.8, 0.8, 5);
}

/** Along x with its back at y = 0, half a length of 95 and arms outside of it. */
inline void Sofa(Maker& m)
{
	const PropFinish cloth = PropFinish::Paint;
	m.Box(cloth, {-93, 5, 8}, {93, 82.5, 22}, 0.8);
	m.Small(PropFinish::DarkWood, {-91, 9, 5}, {91, 77, 8});
	// The frame of the back leans and ends in a narrow rounded edge.
	const Outline back = {{0.5, 8}, {0, 60}, {0.4, 78}, {2.5, 81.4}, {7, 82}, {11, 80.5}, {13, 76}, {20, 20}, {20, 8}};
	m.Add(Bar(m.Fine ? back : Outline{{0, 8}, {0, 80}, {8, 82}, {20, 20}, {20, 8}}, -103, 103, m.Fine ? 1.2 : 0.0), cloth, 40);
	for (const double side : {-1.0, 1.0})
	{
		const Outline arm = {{side * 93, 7}, {side * 110, 7}, {side * 110.5, 54}, {side * 109, 58.4}, {side * 105, 60}, {side * 96, 59.6}, {side * 93.4, 57.4}, {side * 92.6, 52}};
		m.Add(Plate(m.Fine ? arm : Outline{arm[0], arm[1], {side * 110.5, 60}, {side * 92.6, 59}}, 0, 84, m.Fine ? 1.3 : 0.0), cloth, 40);
		// Piping around the front of the arm.
		if (m.Fine)
		{
			Outline seam;
			for (size_t i = 1; i < arm.size(); ++i)
			{
				seam.push_back({side * 101.7 + (arm[i].u - side * 101.7) * 0.93, arm[i].v - (arm[i].v > 50 ? 0.8 : 0.0)});
			}
			std::vector<Vec3> way;
			for (const Corner& c : seam)
			{
				way.push_back({c.u, 84.1, c.v});
			}
			m.Path(cloth, way, 0.55, {0, 1, 0}, 4);
		}
	}
	for (const double x : {-46.2, 46.2})
	{
		m.Add(m.Pad({x - 46, 17, 21.5}, {x + 46, 86, 42}, false, 2.4, 2.8), cloth, 55);
		Solid lean = m.Pad({x - 45.4, 15, 41}, {x + 45.4, 30, 85}, true, 3.4, 1.0);
		m.Add(lean.Warp([&](const Vec3& p) { return Vec3{p.x, p.y + 4.0 - 0.2 * (p.z - 41) + 1.4 * std::sin((p.z - 41) * 0.09), p.z - 1.5 * std::cos((p.x - x) * 0.034) * Ramp(p.z, 60, 84)}; }), cloth, 55);
	}
	for (const double x : {-98.0, 98.0})
	{
		for (const double y : {9.0, 76.0})
		{
			m.Add(m.Block({x - 2.6, y - 2.6, 0}, {x + 2.6, y + 2.6, 8}, 0.5), PropFinish::DarkWood);
		}
	}
}

/** 80 wide along x, its back at y = 65, as deep as the boxes it stands for. */
inline void Armchair(Maker& m)
{
	const PropFinish cloth = PropFinish::Paint;
	m.Box(cloth, {-29, 1, 13}, {29, 54, 25}, 0.8);
	m.Small(PropFinish::DarkWood, {-33, 5, 10}, {33, 58, 13.5}, 0.4);
	// A thin shell for the back: broader at the shoulders than at the seat, bent, and lying back a little.
	const Outline shape = {{-34, 13}, {34, 13}, {36, 52}, {38.5, 78}, {37, 87}, {31, 92}, {18, 93}, {-18, 93}, {-31, 92}, {-37, 87}, {-38.5, 78}, {-36, 52}};
	const auto bend = [](const Vec3& p) { return Vec3{p.x, p.y - 5.0 + 0.075 * (p.z - 13) - 0.0035 * p.x * p.x, p.z}; };
	const Outline few = {{-34, 13}, {34, 13}, {38.5, 80}, {30, 93}, {-30, 93}, {-38.5, 80}};
	Solid shell = Plate(m.Fine ? shape : few, 53, 64.5, m.Fine ? 1.4 : 0.0);
	m.Add(shell.Warp(bend), cloth, 40);
	if (m.Fine)
	{
		// The cloth of the back is a panel of its own with a welt around it.
		Outline panel = Detail::Inset(shape, 3.6);
		Solid rear = Plate(panel, 63, 65.4, 0.7);
		m.Add(rear.Warp(bend), cloth, 30);
		std::vector<Vec3> welt;
		for (size_t i = 1; i < shape.size(); ++i)
		{
			welt.push_back(bend({shape[i].u * 0.975, 64.3, shape[i].v - (shape[i].v > 80 ? 1.0 : 0.0)}));
		}
		welt.push_back(bend({shape[0].u * 0.975, 64.3, shape[0].v}));
		m.Path(cloth, welt, 0.55, {0, 1, 0}, 4);
	}
	m.Add(m.Pad({-28, -2, 24}, {28, 51, 41.5}, false, 2.2, 2.6), cloth, 55);
	Solid lean = m.Pad({-27.5, 38, 40}, {27.5, 53, 86}, true, 3.4, 0.6);
	m.Add(lean.Warp([](const Vec3& p) { return Vec3{p.x * Lerp(1.0, 1.06, Ramp(p.z, 40, 86)), 53.0 - (p.y - 38.0) * 0.85 + 0.09 * (p.z - 55), p.z}; }), cloth, 55);
	for (const double side : {-1.0, 1.0})
	{
		// The arms slope down to the front and are flat on top.
		const Outline arm = {{side * 28.6, 13}, {side * 38, 13}, {side * 40, 54}, {side * 39, 58}, {side * 36, 59}, {side * 31, 58.6}, {side * 28.8, 56}};
		Solid rest = Plate(m.Fine ? arm : Outline{arm[0], arm[1], {side * 40, 59}, {side * 28.8, 59}}, 0, 58, m.Fine ? 1.2 : 0.0);
		m.Add(rest.Warp([](const Vec3& p) { return Vec3{p.x, p.y, p.z - (p.z > 40 ? 5.0 * Ramp(p.y, 50, 0) : 0.0)}; }), cloth, 40);
		m.Pole(PropFinish::DarkWood, {side * 34, 5, 0}, {side * 31, 9, 12}, 1.3, 2.3, 7);
		m.Pole(PropFinish::DarkWood, {side * 33, 62, 0}, {side * 30, 54, 12}, 1.3, 2.3, 7);
	}
}

/** Head at y = 0 against the wall, feet along y, 176 wide. The cover is thrown back on one side. */
inline void Bed(Maker& m)
{
	// A headboard of planks between two posts under a rail, all with the thickness of real timber.
	for (const double x : {-85.0, 85.0})
	{
		m.Box(PropFinish::Wood, {x - 3, 0, 0}, {x + 3, 6, 93}, 0.5);
	}
	m.Box(PropFinish::Wood, {-88, -0.4, 92}, {88, 7, 96}, 0.7);
	m.Box(PropFinish::Wood, {-82, 1.2, 28}, {82, 4.2, 92}, 0);
	for (int n = 0; n < 5 && m.Fine; ++n)
	{
		m.Box(PropFinish::Wood, {-81.6 + n * 32.7, 3.6, 28}, {-49.6 + n * 32.7, 5.3, 91.6}, 0);
	}
	for (const double x : {-86.6, 86.6})
	{
		m.Box(PropFinish::Wood, {x - 1.4, 5, 11}, {x + 1.4, 200, 27}, 0.5);
	}
	m.Box(PropFinish::Wood, {-88, 197, 11}, {88, 200, 30}, 0.6);
	m.Box(PropFinish::Black, {-84, 8, 14}, {84, 196, 24}, 0);
	for (const double x : {-84.0, 84.0})
	{
		m.Box(PropFinish::Wood, {x - 3, 192, 0}, {x + 3, 198, 12}, 0);
	}
	m.Add(m.Pad({-84.5, 7, 24}, {84.5, 196, 45.6}, false, 0.8, 0.4), PropFinish::Dish, 55);
	// Pillows: two sheets sewn together, so they are thin at the hem, pointed at the corners and dented by a head.
	for (const double side : {-1.0, 1.0})
	{
		const int nx = m.Fine ? 9 : 4, ny = m.Fine ? 6 : 3;
		std::vector<ShapeRing> rows;
		for (int j = 0; j <= ny; ++j)
		{
			const double v = 2.0 * j / ny - 1.0;
			ShapeRing over, under;
			for (int i = 0; i <= nx; ++i)
			{
				const double u = 2.0 * i / nx - 1.0, pull = 1.0 - 0.06 * (1.0 - u * u) * v * v, body = std::pow((1.0 - std::pow(std::fabs(u), 3.5)) * (1.0 - std::pow(std::fabs(v), 3.0)), 0.55);
				const double dent = 4.0 * std::exp(-(u * u + v * v) * 5.0), crease = 0.6 * std::sin(u * 7 + v * 5 + side);
				const Vec3 p{side * 42 + 34 * u * (1.0 - 0.05 * (1.0 - v * v) * u * u), 32 + 21 * v * pull, 0};
				const double lift = 0.14 * (32 - p.y); // they lean on the board
				over.push_back({p.x, p.y, 49.5 + lift + 13.0 * body - dent * body + crease * body + 0.5});
				under.push_back({p.x, p.y, 49.5 + lift - 3.0 * body - 0.3});
			}
			rows.push_back(over);
			rows.back().insert(rows.back().end(), under.rbegin(), under.rend());
		}
		m.Add(Loft(rows), PropFinish::Dish, 70);
	}
	// The cover hangs over the edges in folds; its end by the pillows is turned over and shows the lining.
	const auto cover = [&](double from, double to, int along, double lift, double hang, PropFinish finish)
	{
		std::vector<ShapeRing> rings;
		const int wide = m.Fine ? 16 : 6;
		for (int j = 0; j <= along; ++j)
		{
			const double t = static_cast<double>(j) / along, y = Lerp(from, to, t), foot = Ramp(y, 188, 203);
			ShapeRing over, under;
			for (int i = 0; i <= wide; ++i)
			{
				const double u = 2.0 * i / wide - 1.0, a = std::fabs(u), fall = Ramp(a, 0.75, 1.0);
				const double x = std::copysign(a < 0.75 ? a / 0.75 * 86.5 : 86.5 + std::sqrt(fall) * 3.2, u);
				const double drop = fall * (hang + 2.5 * std::sin(y * 0.11 + u * 2)) + 1.8 * (a > 0.7 ? 1 : 0) + foot * foot * 13.0;
				const double puff = (1.5 * std::sin(x * 0.06 + y * 0.045) + 1.1 * std::sin(x * 0.11 - y * 0.075) + 0.8 * std::sin(x * 0.04 + y * 0.19)) * (a < 0.75 ? 1.0 : 0.3);
				const double fold = std::sin(y * 0.27 + u * 3) * fall * 1.3, end = 2.6 * std::sin(x * 0.045 + 0.6) * (j == 0 || finish == PropFinish::Dish ? 1 : 0);
				over.push_back({x + std::copysign(std::max(0.0, fold), u) * (a >= 0.75 ? 1 : 0), y + end, 52.5 + lift + puff - drop});
				under.push_back({x * 0.975, y + end, 47.5 + lift * 0.5 - drop});
			}
			over.insert(over.end(), under.rbegin(), under.rend());
			rings.push_back(over);
		}
		m.Add(Loft(rings), finish, 60);
	};
	cover(70, 203, m.Fine ? 10 : 3, 0, 21, PropFinish::Paint);
	cover(63, 86, m.Fine ? 2 : 1, 2.0, 17, PropFinish::Dish);
}

inline void NightTable(Maker& m)
{
	m.Box(PropFinish::Wood, {-20, -18, 46.5}, {20, 18, 50}, 0.8);
	m.Box(PropFinish::Wood, {-18.5, -16, 14}, {18.5, 16.5, 46.5}, 0.6);
	m.Small(PropFinish::Wood, {-17, -17, 16}, {17, -15.6, 30}, 0.5);
	m.Small(PropFinish::Wood, {-17, -17, 31.5}, {17, -15.6, 45}, 0.5);
	for (const double z : {23.0, 38.0})
	{
		m.Small(PropFinish::Chrome, {-5, -18, z}, {5, -16.6, z + 1.2}, 0.3);
	}
	for (const double x : {-16.0, 16.0})
	{
		m.Pole(PropFinish::Wood, {x, -14, 0}, {x, -14, 15}, 1.1, 1.8, 6);
		m.Pole(PropFinish::Wood, {x, 14, 0}, {x, 14, 15}, 1.1, 1.8, 6);
	}
}

/** 100 by 100 and 75 high, stretched to the table it stands for. */
inline void Table(Maker& m)
{
	m.Box(PropFinish::Paint, {-50, -50, 71}, {50, 50, 75}, 1.1);
	m.Box(PropFinish::Paint, {-45, -45, 63}, {45, 45, 71}, 0);
	for (const double x : {-44.0, 44.0})
	{
		for (const double y : {-44.0, 44.0})
		{
			Solid leg = m.Block({x - 2.6, y - 3.2, 0}, {x + 2.6, y + 3.2, 71}, 0.7);
			m.Add(leg.Warp([&](const Vec3& p) { return Vec3{x + (p.x - x) * Lerp(0.62, 1.0, p.z / 71), y + (p.y - y) * Lerp(0.62, 1.0, p.z / 71), p.z}; }), PropFinish::Paint);
		}
	}
}

inline void PedestalTable(Maker& m)
{
	m.Turn(PropFinish::Paint, {0, 0, 0}, {{71.5, 0}, {71.5, 41}, {72.5, 45}, {74, 45}, {75, 44}, {75, 0}}, 22, 40);
	m.Turn(PropFinish::Steel, {0, 0, 0}, {{0, 24}, {1.2, 24}, {3.5, 14}, {6, 4}, {68, 3.4}, {71.5, 9}}, 16);
}

/** The cloth hangs in folds, and the lamp light catches them. */
inline void ClothTable(Maker& m)
{
	m.Turn(PropFinish::Steel, {0, 0, 0}, {{0, 24}, {1.2, 24}, {3.5, 14}, {6, 4}, {52, 4}}, 12);
	const int around = m.Fine ? 56 : 16;
	std::vector<ShapeRing> rings;
	for (int row = 0; row < 4; ++row)
	{
		ShapeRing ring;
		for (int i = 0; i < around; ++i)
		{
			const double a = 2.0 * Pi * i / around, c = std::cos(a), d = std::sin(a), square = std::pow(std::pow(std::fabs(c), 7.0) + std::pow(std::fabs(d), 7.0), -1.0 / 7.0);
			const double fold = row < 2 ? 0.0 : (row - 1) * 1.1 * std::sin(a * 16.0 + 0.6 * std::sin(a * 3)), r = (row == 0 ? 41.0 : row == 1 ? 42.4 : 41.0 + row * 0.8) * square + fold;
			const double hang = row == 3 ? 50.0 - 5.0 * (square - 1.0) * 2.0 : row == 2 ? 63.0 : row == 1 ? 74.0 : 75.2;
			ring.push_back({r * c, r * d, hang});
		}
		rings.push_back(ring);
	}
	m.Add(Loft(rings), PropFinish::Paint, 62);
}

inline void FoldingTable(Maker& m)
{
	m.Box(PropFinish::White, {-75, -30, 70.5}, {75, 30, 74}, 1.2);
	m.Pair(m.Block({-74, 28.8, 68}, {74, 30.4, 71}, 0), PropFinish::Steel);
	for (const double x : {-62.0, 62.0})
	{
		m.Pole(PropFinish::Steel, {x, -26, 0}, {x, 26, 71}, 1.4);
		m.Pole(PropFinish::Steel, {x + 3, 26, 0}, {x + 3, -26, 71}, 1.4);
		m.Pole(PropFinish::Steel, {x, -27, 1}, {x, 27, 1}, 1.2, 1.2, 6);
	}
	m.Pole(PropFinish::Steel, {-62, 0, 36}, {62, 0, 36}, 1.0, 1.0, 6);
}

/** 140 by 70, drawers on the right. The person sits at +y. */
inline void Desk(Maker& m)
{
	// A board with a dark edge band, on a drawer unit at one end and a steel frame at the other.
	m.Box(PropFinish::Wood, {-69.6, -34.6, 71.4}, {69.6, 34.6, 74}, 0.25);
	m.Box(PropFinish::DarkWood, {-70, -35, 71.2}, {70, 35, 73.5}, 0.2);
	if (m.Fine)
	{
		m.Box(PropFinish::Steel, {-67.5, -31, 66.5}, {-62.5, 31, 71.2}, 0.4);
		m.Box(PropFinish::Steel, {-66.8, -31, 2.4}, {-63.2, -27, 67}, 0.4);
		m.Box(PropFinish::Steel, {-66.8, 27, 2.4}, {-63.2, 31, 67}, 0.4);
		m.Box(PropFinish::Steel, {-67.6, -33, 0.8}, {-62.4, 33, 3.6}, 0.6);
		m.Box(PropFinish::Steel, {-66.2, -27.4, 22}, {-65.2, 27.4, 60}, 0); // stops what the box behind it stops
		m.Box(PropFinish::Steel, {-63, -31, 67.6}, {30, -28.4, 71.2}, 0.3);
		m.Box(PropFinish::Black, {-44, -27, 64}, {14, -17, 65}, 0); // the tray for the cables
		for (const double x : {-44.0, 13.4})
		{
			m.Box(PropFinish::Black, {x, -27, 64}, {x + 0.6, -17, 71.4}, 0);
		}
		m.Turn(PropFinish::Black, {-52, -26, 73.6}, {{0, 3.6}, {0.7, 3.4}, {0.8, 0}}, 12);
	}
	else
	{
		m.Box(PropFinish::Steel, {-67, -33, 0}, {-63, 33, 71.2}, 0);
	}
	m.Box(PropFinish::Steel, {-63, -32, 36}, {30, -30.8, 66}, 0.2);
	m.Box(PropFinish::White, {30, -30, 5.5}, {68, 29.6, 71.2}, 0.35);
	m.Box(PropFinish::Black, {32, -28, 0}, {66, 27.5, 5.5}, 0);
	// Fronts of different height with a dark gap all around, and a bent lip to pull at.
	m.Small(PropFinish::Black, {31, 29.4, 6.4}, {67, 30.1, 70.4});
	double foot = 6.8;
	for (const double tall : {28.6, 19.2, 14.0})
	{
		m.Small(PropFinish::White, {30.9, 30, foot}, {67.1, 32, foot + tall}, 0.35);
		m.Small(PropFinish::Chrome, {41, 31.8, foot + tall - 3.4}, {57, 33.4, foot + tall - 2.9});
		m.Small(PropFinish::Chrome, {41, 32.9, foot + tall - 4.6}, {57, 33.4, foot + tall - 2.9});
		foot += tall + 0.7;
	}
	m.Small(PropFinish::Chrome, {62.4, 31.8, 66.4}, {64.4, 32.5, 68.4}, 0.3);
}

/** What stands on that desk. The lit screen itself is a lamp of the city and stays with it. */
inline void Computer(Maker& m)
{
	m.Box(PropFinish::Black, {-32, -20, 86}, {26, -17.1, 120}, 0.7);
	m.Small(PropFinish::Black, {-20, -23, 93}, {14, -19.5, 113}, 1.4);
	m.Box(PropFinish::Black, {-6, -22.5, 75}, {0, -20.5, 96}, 0.6);
	m.Turn(PropFinish::Black, {-3, -20, 74}, {{0, 11}, {0.8, 11}, {1.6, 9}, {1.6, 0}}, 14);
	Solid keys = m.Block({-26, 2, 74}, {18, 16, 75.8}, 0.4);
	m.Add(keys.Warp([](const Vec3& p) { return Vec3{p.x, p.y, p.z + (p.z > 74.5 ? (16 - p.y) * 0.06 : 0)}; }), PropFinish::Black);
	for (int row = 0; m.Fine && row < 4; ++row)
	{
		m.Box(PropFinish::Cloth, {-24.6, 3.4 + row * 3, 75.4}, {16.6, 5.9 + row * 3, 77.0 - row * 0.18}, 0.3);
	}
	m.Add(m.Cushion({23, 5, 73.6}, {29, 15, 77}, 2.6, 8, 5), PropFinish::Black, 70);
	m.Turn(PropFinish::Dish, {48, 4, 74}, {{0, 3.4}, {0.6, 4}, {9.4, 4.2}, {9.4, 3.6}, {2, 3.4}, {2, 0}}, 12);
}

inline void Laptop(Maker& m)
{
	m.Box(PropFinish::Steel, {-17, -12, 0}, {17, 12, 1.6}, 0.6);
	m.Small(PropFinish::Black, {-15, -8, 1.6}, {15, 3, 1.9});
	m.Small(PropFinish::Black, {-5, 4, 1.6}, {5, 10.5, 1.75});
}

// ---------------------------------------------------------------- on tables, lamps

/** Dinner on a plate; the guest sits at -y. */
inline void PlaceSetting(Maker& m)
{
	m.Turn(PropFinish::Dish, {0, 0, 0}, {{0, 7}, {1.6, 12.4}, {1.9, 12.2}, {0.9, 8}, {0.9, 0}}, 18, 60);
	m.Add(m.Cushion({-6.5, -4, 0.8}, {2, 4.5, 4}, 2.4, 10, 6), PropFinish::DarkWood, 80);
	m.Add(m.Cushion({1, -5.5, 0.8}, {6.5, 0, 3}, 2.2, 8, 5), PropFinish::Leaf, 80);
	m.Box(PropFinish::Chrome, {-17, -10, 0}, {-15.8, 3, 0.5}, 0);
	m.Box(PropFinish::Chrome, {-17.8, 3, 0}, {-15, 10, 0.5}, 0);
	m.Box(PropFinish::Chrome, {14.6, -10, 0}, {16.2, 10, 0.5}, 0);
	m.Add(Plate({{-26, 0}, {-19.5, 0}, {-19.5, 1}, {-26, 1.4}}, -9, 8, 0), PropFinish::Paper);
}

/** 14 high, on its foot at the origin. */
inline void WineGlass(Maker& m)
{
	m.Turn(PropFinish::Glass, {0, 0, 0}, {{0, 3}, {0.4, 3}, {0.8, 0.5}, {6, 0.4}, {7, 2}, {9.5, 3.2}, {14, 2.6}, {14, 2.3}, {9.5, 2.9}, {7.4, 1.2}, {7.2, 0}}, 12, 60);
}

/** 30 high. */
inline void Bottle(Maker& m)
{
	m.Turn(PropFinish::Paint, {0, 0, 0}, {{0, 3.4}, {0.6, 3.8}, {17, 3.8}, {20, 3.0}, {22.5, 1.6}, {29, 1.35}, {30, 1.6}, {30, 0}}, 12, 60);
	m.Turn(PropFinish::Paper, {0, 0, 0}, {{5, 3.85}, {14, 3.85}}, 12);
}

/** 9 high, handle along x. */
inline void Mug(Maker& m)
{
	m.Turn(PropFinish::Paint, {0, 0, 0}, {{0, 3.4}, {0.5, 4}, {9, 4.1}, {9, 3.6}, {1.5, 3.4}, {1.5, 0}}, 12);
	m.Path(PropFinish::Paint, {{3.6, 0, 7.4}, {6.2, 0, 6.8}, {6.4, 0, 3.4}, {3.6, 0, 2.2}}, 0.6, {0, 1, 0}, 5);
}

/** 24 wide and 15 high, with its lid. */
inline void Pot(Maker& m)
{
	m.Turn(PropFinish::Chrome, {0, 0, 0}, {{0, 11}, {1, 12}, {12, 12}, {12.6, 12.4}, {13, 12}, {14.6, 5}, {14.8, 0}}, 18);
	m.Turn(PropFinish::Black, {0, 0, 14.6}, {{0, 1}, {1.2, 1.8}, {2.4, 1.8}, {2.6, 0}}, 8);
	for (const double x : {-12.0, 12.0})
	{
		m.Path(PropFinish::Black, {{x, -3.5, 9}, {x * 1.25, -3, 9.4}, {x * 1.25, 3, 9.4}, {x, 3.5, 9}}, 0.8, {0, 0, 1}, 5);
	}
}

/** 24 high with its flame. */
inline void Candle(Maker& m)
{
	m.Turn(PropFinish::Dish, {0, 0, 0}, {{0, 1.1}, {18, 1}, {19.4, 0.8}, {19, 0}}, 8);
	m.Turn(PropFinish::Glow, {0, 0, 0}, {{19.3, 0}, {20.6, 0.75}, {22, 0.55}, {24, 0}}, 6, 80);
	m.Turn(PropFinish::Chrome, {0, 0, 0}, {{0, 3.4}, {0.5, 3.6}, {1.2, 1.7}, {3, 1.7}}, 10);
}

inline void Cake(Maker& m)
{
	m.Turn(PropFinish::Dish, {0, 0, 0}, {{0, 9}, {0.4, 20}, {1, 20}, {1, 0}}, 20);
	m.Turn(PropFinish::Paper, {0, 0, 0}, {{1, 16}, {12.4, 16.6}, {14, 15.4}, {14, 0}}, 20);
	for (int n = 0; n < 10 && m.Fine; ++n)
	{
		const double a = n * 0.2 * Pi;
		m.Add(m.Cushion({13.4 * std::cos(a) - 1.8, 13.4 * std::sin(a) - 1.8, 13}, {13.4 * std::cos(a) + 1.8, 13.4 * std::sin(a) + 1.8, 16.4}, 2, 7, 4), n % 2 == 0 ? PropFinish::Dish : PropFinish::RedLamp, 80);
	}
}

/** The shade is a cone of cloth that glows when the lamp is on: the placement's paint. 46 high, on its foot. */
inline void TableLamp(Maker& m)
{
	m.Turn(PropFinish::Dish, {0, 0, 0}, {{0, 6}, {1, 6.4}, {3, 4}, {6, 6}, {11, 6.6}, {16, 3.6}, {19, 1.4}, {24, 1.2}}, 14, 70);
	m.Turn(PropFinish::Paint, {0, 0, 0}, {{22, 14}, {22, 13.3}, {45.4, 8.6}, {46, 9.2}}, 20, 40);
}

/** 160 high. */
inline void FloorLamp(Maker& m)
{
	m.Turn(PropFinish::Steel, {0, 0, 0}, {{0, 14}, {1.4, 14}, {2.4, 12}, {3, 1.4}, {136, 1.2}}, 14);
	m.Turn(PropFinish::Paint, {0, 0, 0}, {{132, 16}, {132, 15.2}, {159.4, 9}, {160, 9.8}}, 20, 40);
}

/** On a wall frame: y out of the wall. */
inline void WallLamp(Maker& m)
{
	m.Box(PropFinish::Steel, {-4.5, 0, 178}, {4.5, 1.6, 197}, 0.6);
	m.Path(PropFinish::Steel, {{0, 1, 182}, {0, 7, 181}, {0, 8, 186}}, 0.8, {1, 0, 0}, 6);
	m.Turn(PropFinish::Paint, {0, 8, 0}, {{184, 5}, {184, 4.6}, {205.6, 7}, {206, 7.4}}, 14, 40);
}

/** Hangs from the origin, 115 deep. */
inline void PendantLamp(Maker& m)
{
	m.Turn(PropFinish::Black, {0, 0, 0}, {{-3, 5}, {-0.2, 5}, {0, 0}}, 10);
	m.Pole(PropFinish::Black, {0, 0, -98}, {0, 0, 0}, 0.45, 0.45, 5);
	m.Turn(PropFinish::Black, {0, 0, 0}, {{-114, 13.6}, {-113.4, 14}, {-104, 11}, {-99, 5}, {-94, 2.6}, {-94, 0}}, 18, 60);
	m.Turn(PropFinish::Paint, {0, 0, 0}, {{-115, 0}, {-114, 5}, {-110, 6}, {-106, 4}}, 12, 80);
}

/** A bulb of 8, hanging from its wire. */
inline void Bulb(Maker& m)
{
	m.Turn(PropFinish::Paint, {0, 0, 0}, {{-4, 0}, {-3, 2.4}, {-0.6, 3.6}, {1.6, 2.8}, {3, 1.5}}, 8, 80);
	m.Turn(PropFinish::Black, {0, 0, 0}, {{2.8, 1.6}, {6, 1.6}, {6.4, 0.5}, {10, 0.4}}, 6);
}

/** The metal tray around a ceiling panel of 140 by 28 at its origin, and its fixings. */
inline void LampHousing(Maker& m)
{
	m.Pair(m.Block({-73, 14, -4}, {73, 17, 6}, 0.7), PropFinish::White);
	for (const double x : {-73.0, 70.0})
	{
		m.Box(PropFinish::White, {x, -14, -4}, {x + 3, 14, 6}, 0.7);
	}
	for (int n = 1; n < 10 && m.Fine; ++n)
	{
		m.Box(PropFinish::Chrome, {-70 + n * 14.0 - 0.3, -14, -4}, {-70 + n * 14.0 + 0.3, 14, -3}, 0);
	}
}

/** 130 wide along x, facing +y, with its foot; the picture is a lamp of the city. */
inline void Television(Maker& m)
{
	m.Box(PropFinish::Black, {-65, -2.5, 8}, {65, 1, 82}, 0.8);
	m.Small(PropFinish::Black, {-40, -5, 18}, {40, -2, 60}, 2);
	m.Small(PropFinish::Chrome, {-6, 1, 9.4}, {6, 1.3, 10.4});
	for (const double x : {-42.0, 42.0})
	{
		m.Pole(PropFinish::Black, {x, 0, 9}, {x * 1.1, 11, 0.6}, 0.9, 0.9, 5);
		m.Pole(PropFinish::Black, {x, 0, 9}, {x * 1.1, -11, 0.6}, 0.9, 0.9, 5);
	}
}

// ---------------------------------------------------------------- storage and kitchens

/** Books in a row along x: 100 long, 22 deep from y = 0 and 30 high. Every book has its own size, and the last ones lean. */
inline void Books(Maker& m, const Vec3& at, double length, double height, uint64_t seed)
{
	Random pick(seed);
	static constexpr PropFinish Covers[] = {PropFinish::Cloth, PropFinish::RedLamp, PropFinish::Paper, PropFinish::DarkWood, PropFinish::Leaf, PropFinish::Paper};
	for (double x = 0; x < length - 3;)
	{
		const double thick = pick.Range(2.2, 5.2) * (m.Fine ? 1.0 : 4.0), tall = height * pick.Range(0.68, 1.0), deep = pick.Range(15, 21);
		const PropFinish cover = Covers[pick.Index(6)];
		const double lean = pick.Chance(0.12) ? 0.12 : 0.0;
		Solid book = SharpBox({x, 0, 0}, {std::min(x + thick - 0.25, length), deep, tall});
		m.Add(book.Warp([&](const Vec3& p) { return at + Vec3{p.x + p.z * lean, p.y, p.z}; }), cover);
		if (m.Fine && pick.Chance(0.4))
		{
			m.Box(cover == PropFinish::Paper ? PropFinish::Cloth : PropFinish::Paper, at + Vec3{x + 0.3 + tall * 0.7 * lean, deep - 0.4, tall * 0.68}, at + Vec3{x + thick - 0.6 + tall * 0.7 * lean, deep + 0.12, tall * 0.8}, 0);
		}
		x += thick + (lean > 0 ? tall * lean : 0.0) + (pick.Chance(0.08) ? 8.0 : 0.0);
	}
}

/** 130 wide, its back at y = 0, 30 deep and 190 high. */
inline void Bookcase(Maker& m)
{
	m.Box(PropFinish::Wood, {-65, 0, 0}, {65, 1.5, 190}, 0);
	for (const double x : {-65.0, 62.4})
	{
		m.Box(PropFinish::Wood, {x, 0, 0}, {x + 2.6, 30, 190}, 0.5);
	}
	for (int shelf = 0; shelf < 5; ++shelf)
	{
		m.Box(PropFinish::Wood, {-62.4, 1, 6 + shelf * 45.2}, {62.4, 29, 8.6 + shelf * 45.2}, 0.4);
		if (shelf < 4)
		{
			Books(m, {-60, 5, 8.6 + shelf * 45.2}, shelf % 2 == 0 ? 116 : 78, 32, 70 + static_cast<uint64_t>(shelf));
		}
	}
	m.Box(PropFinish::Wood, {-62.4, 24, 0}, {62.4, 26, 6}, 0);
	m.Box(PropFinish::Dish, {36, 9, 53.8 + 45.2}, {52, 24, 53.8 + 47}, 0.5);
	m.Turn(PropFinish::Dish, {44, 16, 53.8}, {{0, 4}, {5, 7}, {12, 6}, {16, 3}, {20, 3.6}, {20, 0}}, 12, 70);
}

/** A tall double cupboard, 90 wide along x, its front at -y, 50 deep and 200 high. */
inline void Cupboard(Maker& m)
{
	m.Box(PropFinish::Paint, {-45, -23.5, 4}, {45, 25, 200}, 0.9);
	m.Box(PropFinish::Black, {-43, -21, 0}, {43, 23, 4}, 0);
	for (const double side : {-1.0, 1.0})
	{
		m.Box(PropFinish::Paint, {side * 22.3 - 21.6, -25, 6}, {side * 22.3 + 21.6, -23.4, 198}, 0.6);
		m.Small(PropFinish::Chrome, {side * 4.5 - 0.8, -27, 92}, {side * 4.5 + 0.8, -25, 112}, 0.5);
		for (int n = 0; n < 5; ++n)
		{
			m.Small(PropFinish::Black, {side * 22 - 9, -25.3, 178 + n * 2.6}, {side * 22 + 9, -24.8, 179 + n * 2.6});
		}
	}
}

/** 90 wide along x, 45 deep and 75 high, its two doors at -y under a drawer each. */
inline void Sideboard(Maker& m)
{
	m.Box(PropFinish::Paint, {-45, -22.5, 71.6}, {45, 22.5, 75}, 0.8);
	m.Box(PropFinish::Paint, {-44, -20.5, 5}, {44, 22, 71.6}, 0);
	m.Box(PropFinish::Black, {-42, -18, 0}, {42, 20, 5}, 0);
	for (const double side : {-1.0, 1.0})
	{
		m.Box(PropFinish::Paint, {side * 21.8 - 21.2, -22, 6}, {side * 21.8 + 21.2, -20.4, 54}, 0.6);
		m.Box(PropFinish::Paint, {side * 21.8 - 21.2, -22, 55}, {side * 21.8 + 21.2, -20.4, 70.6}, 0.6);
		m.Small(PropFinish::Chrome, {side * 21.8 - 6, -24, 62}, {side * 21.8 + 6, -22.8, 63.2}, 0.4);
		m.Small(PropFinish::Chrome, {side * 4.5 - 0.6, -24, 38}, {side * 4.5 + 0.6, -22.8, 50}, 0.4);
	}
}

/** Two stacks of four drawers: 90 by 50 and 135 high, the fronts at -y. */
inline void Filing(Maker& m)
{
	m.Box(PropFinish::Paint, {-45, -23, 0}, {45, 25, 135}, 0.9);
	for (const double x : {-22.6, 22.6})
	{
		for (int n = 0; n < 4; ++n)
		{
			const double z = 4 + n * 32.6;
			const double out = x > 0 && n == 2 ? 14 : 0; // somebody was looking for something
			m.Box(PropFinish::Paint, {x - 21.4, -25 - out, z}, {x + 21.4, -23, z + 31.4}, 0.7);
			m.Small(PropFinish::Chrome, {x - 7, -27 - out, z + 21}, {x + 7, -25 - out, z + 23}, 0.5);
			m.Small(PropFinish::Paper, {x - 5, -25.3 - out, z + 25}, {x + 5, -24.9 - out, z + 28.6});
		}
	}
}

/** One floor unit with its piece of worktop: 60 long along x, its back at y = 0, 60 deep and 90 high. */
inline void KitchenUnit(Maker& m)
{
	m.Box(PropFinish::White, {-30, 0, 9}, {30, 57, 86}, 0);
	m.Box(PropFinish::Black, {-30, 4, 0}, {30, 52, 9}, 0);
	m.Box(PropFinish::White, {-29.7, 57, 10}, {29.7, 58.8, 68}, 0.6);
	m.Box(PropFinish::White, {-29.7, 57, 68.8}, {29.7, 58.8, 85}, 0.6);
	m.Small(PropFinish::Chrome, {-9, 60, 63}, {9, 61, 64}, 0.3);
	m.Small(PropFinish::Chrome, {-9, 60, 80}, {9, 61, 81}, 0.3);
	m.Box(PropFinish::Wood, {-30, 0, 86}, {30, 62, 90}, 0);
	m.Small(PropFinish::Dish, {-30, 0, 90}, {30, 1.4, 96});
}

/** Hangs on the wall: 60 long, 34 deep, 64 high from its lower edge. */
inline void WallUnit(Maker& m)
{
	m.Box(PropFinish::White, {-30, 0, 0}, {30, 32, 64}, 0);
	m.Box(PropFinish::White, {-29.7, 32, 0.4}, {-0.3, 33.8, 63.6}, 0.6);
	m.Box(PropFinish::White, {0.3, 32, 0.4}, {29.7, 33.8, 63.6}, 0.6);
	m.Small(PropFinish::Chrome, {-4, 34.6, 4}, {-3, 35.4, 16}, 0.3);
	m.Small(PropFinish::Chrome, {3, 34.6, 4}, {4, 35.4, 16}, 0.3);
}

/** On a worktop: the bowl of 50 by 40 and the tap behind it at y = 8. */
inline void Sink(Maker& m)
{
	const auto ring = [](double hx, double y0, double y1, double z) { return ShapeRing{{-hx + 4, y0, z}, {hx - 4, y0, z}, {hx, y0 + 4, z}, {hx, y1 - 4, z}, {hx - 4, y1, z}, {-hx + 4, y1, z}, {-hx, y1 - 4, z}, {-hx, y0 + 4, z}}; };
	m.Add(Loft({ring(26, 12, 53, 0), ring(26, 12, 53, 1), ring(22.5, 15.5, 49.5, 1), ring(21, 17, 48, 0.35)}), PropFinish::Chrome, 30);
	m.Turn(PropFinish::Black, {0, 33, 0.3}, {{0, 3}, {0.3, 3}, {0.3, 0}}, 10);
	m.Path(PropFinish::Chrome, {{0, 8, 0}, {0, 8, 22}, {0, 12, 28}, {0, 20, 29}, {0, 26, 25}, {0, 27, 20}}, 1.2, {1, 0, 0}, 8);
	m.Turn(PropFinish::Chrome, {0, 8, 0}, {{0, 2.6}, {4, 2.2}, {5, 1.4}}, 10);
	m.Pole(PropFinish::Chrome, {0, 8, 7}, {7, 8, 10}, 0.7, 0.5, 6);
}

/** 60 by 60 and 182 high, its door at +y. */
inline void Fridge(Maker& m)
{
	m.Box(PropFinish::White, {-30, -30, 3}, {30, 24, 182}, 1.4);
	m.Box(PropFinish::Black, {-28, -28, 0}, {28, 22, 3}, 0);
	m.Box(PropFinish::Black, {-29, 23, 5}, {29, 25.4, 181}, 0);
	m.Box(PropFinish::White, {-30, 25, 4}, {30, 30, 62}, 1.8);
	m.Box(PropFinish::White, {-30, 25, 63}, {30, 30, 182}, 1.8);
	m.Small(PropFinish::Chrome, {22, 32, 40}, {24, 34, 59}, 0.7);
	m.Small(PropFinish::Chrome, {22, 32, 66}, {24, 34, 100}, 0.7);
	for (const double z : {42.0, 57.0, 68.0, 98.0})
	{
		m.Small(PropFinish::Chrome, {22, 29.5, z - 0.8}, {24, 32.5, z + 0.8});
	}
	m.Small(PropFinish::Paper, {-16, 30, 128}, {-2, 30.3, 147});
	m.Small(PropFinish::RedLamp, {-10.4, 30.2, 144}, {-8, 31, 146.4}, 0.4);
}

/** A cardboard box, 100 in every direction, taped shut. */
inline void Carton(Maker& m)
{
	m.Box(PropFinish::Paint, {-50, -50, 0}, {50, 50, 98.5}, 1.2);
	m.Box(PropFinish::Paint, {-49.5, -49, 98.5}, {49.5, -0.6, 100}, 0);
	m.Box(PropFinish::Paint, {-49.5, 0.6, 98.5}, {49.5, 49, 100}, 0);
	m.Small(PropFinish::Paper, {-50.6, -4, 72}, {50.6, 4, 100.6});
}

inline void Crate(Maker& m)
{
	m.Box(PropFinish::Wood, {-36, -24, 1}, {36, 24, 32.6}, 0);
	for (int n = 0; n < 3; ++n)
	{
		const double z = 1 + n * 10.8;
		m.Pair(m.Block({-38, 24, z}, {38, 26, z + 9.8}, 0.5), PropFinish::Wood);
		m.Box(PropFinish::Wood, {-38, -24, z}, {-36, 24, z + 9.8}, 0.5);
		m.Box(PropFinish::Wood, {36, -24, z}, {38, 24, z + 9.8}, 0.5);
	}
	for (int n = 0; n < 4; ++n)
	{
		m.Box(PropFinish::Wood, {-38, -26 + n * 13.2, 32.6}, {38, -13.8 + n * 13.2, 34}, 0.4);
	}
	for (const double x : {-33.0, 33.0})
	{
		m.Pair(m.Block({x - 3, 25.8, 0}, {x + 3, 27.2, 34}, 0.4), PropFinish::Steel);
	}
	m.Small(PropFinish::Paper, {-12, 26, 10}, {12, 26.4, 24});
}

/** Standing: 68 wide along x, 26 thick and 56 high with its handle. */
inline void Suitcase(Maker& m)
{
	m.Soft(PropFinish::Paint, {-34, -13, 3}, {34, 13, 53}, 9);
	for (int n = 0; n < 5; ++n)
	{
		m.Small(PropFinish::Paint, {-24 + n * 11.0, -13.6, 9}, {-20 + n * 11.0, 13.6, 47}, 0.8);
	}
	m.Pair(m.Block({-33, 0.2, 5}, {33, 0.9, 53.4}, 0), PropFinish::Black);
	m.Path(PropFinish::Black, {{-9, 0, 52}, {-8, 0, 56}, {8, 0, 56}, {9, 0, 52}}, 1.1, {0, 1, 0}, 6);
	for (const double x : {-27.0, 27.0})
	{
		m.Box(PropFinish::Black, {x - 3, -11, 0}, {x + 3, -6, 5}, 0.8);
		m.Box(PropFinish::Black, {x - 3, 6, 0}, {x + 3, 11, 5}, 0.8);
	}
}

/** A holdall of 52 by 26 by 26. */
inline void Bag(Maker& m)
{
	m.Soft(PropFinish::Paint, {-26, -13, 0}, {26, 13, 25}, 3.4);
	m.Small(PropFinish::Black, {-20, -0.5, 23}, {20, 0.5, 25.4});
	for (const double y : {-7.0, 7.0})
	{
		m.Path(PropFinish::Black, {{-13, y * 1.6, 12}, {-12, y, 25}, {-6, y * 0.6, 35}, {6, y * 0.6, 35}, {12, y, 25}, {13, y * 1.6, 12}}, 0.9, {0, 1, 0}, 5);
	}
}

/** Cloth on a rail: x and z from 0 to 100, y from 0 to 10 out of the wall. */
inline void Curtain(Maker& m)
{
	const int wide = m.Fine ? 36 : 12;
	std::vector<ShapeRing> rings;
	for (int i = 0; i <= wide; ++i)
	{
		const double x = 100.0 * i / wide, wave = std::sin(x * 0.0628 * 6.0) * 3.2 + 0.8 * std::sin(x * 0.21);
		const double full = 5.0 + wave, tight = 5.0 + wave * 0.55;
		rings.push_back({{x, full + 0.5, 0}, {x, tight + 0.5, 100}, {x, tight - 0.5, 100}, {x, full - 0.5, 0}});
	}
	m.Add(Loft(rings), PropFinish::Paint, 65);
}

/** A rubber plant in a pot, 100 high. */
inline void Plant(Maker& m)
{
	m.Turn(PropFinish::Dish, {0, 0, 0}, {{0, 11}, {0.8, 12}, {29, 16}, {29.4, 17.2}, {35.4, 17.6}, {36, 17.2}, {36, 16}, {31, 15}, {31, 0}}, 18, 30);
	m.Turn(PropFinish::Soil, {0, 0, 0}, {{30, 15}, {32, 14}, {33, 0}}, 10);
	Random grow(5);
	const int stems = 4, leaves = m.Fine ? 9 : 5;
	for (int stem = 0; stem < stems; ++stem)
	{
		const double a = stem * 1.7 + 0.4, tall = std::array<double, 4>{64, 47, 57, 35}[static_cast<size_t>(stem)], lean = 0.12 + stem * 0.07;
		const Vec3 foot{4 * std::cos(a), 4 * std::sin(a), 31}, sway{std::cos(a), std::sin(a), 0};
		// Stems bow outwards under their leaves.
		const auto on = [&](double t) { return foot + sway * (lean * tall * t * t) + Vec3{0, 0, tall * t}; };
		m.Add(Wire({on(0), on(0.5), on(1)}, {0.95, 0.75, 0.35}, {1, 0, 0}, m.Round(5)), PropFinish::Soil, 70);
		for (int leaf = 0; leaf < leaves; ++leaf)
		{
			const double share = static_cast<double>(leaf) / (leaves - 1), yaw = a + leaf * 2.4 + grow.Range(-0.35, 0.35), size = grow.Range(0.8, 1.15);
			const double reach = Lerp(24, 13, share * share) * size, rise = Lerp(0.25, 1.5, share) + grow.Range(-0.15, 0.2), wide = reach * 0.21, sink = Lerp(0.55, 0.25, share);
			const Vec3 root = on(Lerp(0.22, 1.0, share)), flat{std::cos(yaw), std::sin(yaw), 0}, side{-std::sin(yaw), std::cos(yaw), 0};
			const Vec3 up = Normalized(Vec3{0, 0, 1} - flat * (0.5 * rise));
			// A stalk, then the blade: folded along its rib, broadest before the middle, hanging at the tip.
			const auto rib = [&](double t) { return root + flat * (reach * t) + Vec3{0, 0, reach * (rise * t * (1.0 - 0.45 * t) - sink * t * t)}; };
			const auto across = [&](double t, double w)
			{
				const Vec3 p = rib(t), fold = up * (w * 0.38);
				return ShapeRing{p + side * w + fold, p + up * 0.12, p - side * w + fold, p - up * 0.18};
			};
			if (m.Fine)
			{
				m.Add(Loft({across(0, 0.25), across(0.2, 0.3), across(0.42, wide), across(0.68, wide * 0.86), {rib(1.0)}}), PropFinish::Leaf, 60);
			}
			else
			{
				m.Add(Loft({{rib(0.1)}, across(0.5, wide), {rib(1.0)}}), PropFinish::Leaf, 60);
			}
		}
	}
}

/** From -1 to 1 in x and y and 0 to 1 in z. */
inline void Pillow(Maker& m)
{
	m.Add(m.Cushion({-1, -1, 0}, {1, 1, 1}, 4, 12, 6), PropFinish::Paint, 80);
}

/** Heel at the origin, toe along x: 28 long. */
inline void Shoe(Maker& m)
{
	m.Add(m.Cushion({-0.5, -4.4, 0}, {28, 4.4, 2.6}, 3.4, 12, 4), PropFinish::Black, 70);
	const auto slice = [](double x, double w, double top) { return Slice{{x, 0, 1.6 + top * 0.5}, w, top * 0.5, 2.8, {1, 0, 0}}; };
	m.Add(Limb({slice(0.6, 3.2, 8), slice(5, 3.7, 9), slice(11, 3.8, 8.4), slice(18, 4.1, 5.6), slice(24, 3.8, 4), slice(27, 2.4, 2.6)}, {0, 0, 1}, m.Round(12), 0.3, 0.5), PropFinish::Paint, 75);
	m.Add(m.Cushion({2, -2.6, 8}, {10, 2.6, 11}, 3, 8, 4), PropFinish::Black, 80);
}

// ---------------------------------------------------------------- work places

/** 92 wide along x, 92 deep and 208 high, doors on both sides. */
inline void ServerRack(Maker& m)
{
	m.Box(PropFinish::Black, {-46, -42, 4}, {46, 42, 206}, 1.2);
	m.Box(PropFinish::Black, {-43, -40, 0}, {43, 40, 4}, 0);
	for (const double side : {-1.0, 1.0})
	{
		const auto turned = [side](Solid solid) { return side > 0 ? solid : solid.Warp([](const Vec3& p) { return Vec3{-p.x, -p.y, p.z}; }); };
		for (const double x : {-46.0, 41.0})
		{
			m.Add(turned(m.Block({x, 41, 4}, {x + 5, 46, 206}, 0.7)), PropFinish::Black);
		}
		m.Add(turned(m.Block({-41, 41, 198}, {41, 46, 206}, 0.7)), PropFinish::Black);
		for (int n = 0; n < (m.Fine ? 14 : 5); ++n)
		{
			const double step = m.Fine ? 13.4 : 37.0, z = 9 + n * step;
			m.Add(turned(SharpBox({-40, 41, z}, {40, 43.4, z + step - 1.2})), n % 4 == 3 ? PropFinish::Black : PropFinish::Steel);
			if (m.Fine && n % 4 != 3)
			{
				m.Add(turned(SharpBox({-38, 43.4, z + 2}, {6, 43.9, z + 9})), PropFinish::Black);
				m.Add(turned(SharpBox({30, 43.4, z + 4}, {38, 44.6, z + 7})), PropFinish::Chrome);
			}
			if (m.Fine && n % 3 == 0)
			{
				m.Add(turned(SharpBox({12, 43.4, z + 5}, {13.4, 44, z + 6.2})), n % 2 == 0 ? PropFinish::GreenGlow : PropFinish::Glow);
				m.Add(turned(SharpBox({16, 43.4, z + 5}, {17.4, 44, z + 6.2})), PropFinish::GreenGlow);
			}
		}
	}
}

/** A counter of 100 along x: the guests stand at -y, its top is 76 deep at 115. */
inline void Reception(Maker& m)
{
	m.Box(PropFinish::Wood, {-50, -25, 9}, {50, 25, 110}, 0);
	m.Box(PropFinish::Black, {-50, -20, 0}, {50, 22, 9}, 0);
	for (int n = 0; n < 10; ++n)
	{
		m.Small(PropFinish::Wood, {-49.6 + n * 10, -27, 11}, {-40.4 + n * 10, -25, 104}, 0.7);
	}
	m.Box(PropFinish::Dish, {-50, -36, 110}, {50, 36, 115}, 0);
	m.Box(PropFinish::Chrome, {-50, -27.4, 104.6}, {50, -25, 106.4}, 0);
}

/** A gate that opens to a pass: 120 along x, 24 across and 104 high, one lane on either side. The lit strip in the lid is a box of its own at x -55 to -25. */
inline void SpeedGate(Maker& m)
{
	m.Box(PropFinish::Black, {-58.6, -10.6, 0}, {58.6, 10.6, 99}, 0);
	m.Box(PropFinish::Steel, {-60, -12, 98.4}, {60, 12, 104}, 1.4);
	for (const double end : {-1.0, 1.0})
	{
		// The ends are lids of steel around a dark pane for the sensors.
		m.Box(PropFinish::Paint, {end * 58.6 - 1.4, -12, 8}, {end * 58.6 + 1.4, 12, 72}, 0.7);
		m.Box(PropFinish::Window, {end * 58.3 - 1.4, -11.4, 72.8}, {end * 58.3 + 1.4, 11.4, 97.6}, 0.4);
		for (const double side : {-1.0, 1.0})
		{
			const auto plate = [&](PropFinish finish, double x0, double x1, double z0, double z1, double out)
			{
				m.Box(finish, {std::min(end * x0, end * x1), side * (out - 0.8) - 0.8, z0}, {std::max(end * x0, end * x1), side * (out - 0.8) + 0.8, z1}, 0.5);
			};
			plate(PropFinish::Paint, 8.6, 56.6, 8, 60, 12);
			plate(PropFinish::Window, 8.6, 56.6, 60.8, 72, 11.6);
			plate(PropFinish::Paint, 8.6, 56.6, 72.8, 97.6, 12);
			for (int n = 0; n < 4; ++n)
			{
				const double x = end * (15 + n * 11.5);
				m.Small(PropFinish::RedLamp, {x - 0.9, side * 11.8 - 0.3, 65.5}, {x + 0.9, side * 11.8 + 0.3, 67.3});
			}
			for (int n = 0; n < 6 && end > 0; ++n)
			{
				m.Small(PropFinish::Black, {34, side * 12 - 0.15, 14 + n * 2.6}, {52, side * 12 + 0.15, 15.2 + n * 2.6});
			}
			if (end < 0)
			{
				m.Small(PropFinish::Chrome, {-53, side * 12 - 0.5, 52}, {-50.4, side * 12 + 0.5, 54.6}, 0.4); // the lock of the hatch
			}
		}
	}
	// The wings of glass are drawn back into their slot, only the edges look out.
	for (const double side : {-1.0, 1.0})
	{
		for (const double x : {-5.6, 5.6})
		{
			m.Box(PropFinish::Chrome, {x - 1.8, side * 11 - 1.2, 8}, {x + 1.8, side * 11 + 1.2, 97.6}, 0.6);
		}
		m.Box(PropFinish::Glass, {-0.8, side * 13 - 2.6, 20}, {0.8, side * 13 + 2.6, 94}, 0);
	}
	m.Small(PropFinish::Window, {-57, -5, 103.6}, {-23, 5, 104.2}, 0.2);
	m.Small(PropFinish::Window, {20, -9, 103.6}, {52, 9, 104.5}, 0.4);
	m.Small(PropFinish::Dish, {30, -3.6, 104.3}, {42, 3.6, 104.7}, 0.2); // a card shows where to hold the card
	m.Small(PropFinish::Steel, {30, -2.6, 104.5}, {42, -1.2, 104.8});
}

/** Where the guard sits, at +y: 270 along x and 70 deep, the desk 74 high behind a front of 112 whose face is at y = 0. */
inline void GuardDesk(Maker& m)
{
	m.Box(PropFinish::DarkWood, {-134, 1.6, 8}, {134, 10, 109}, 0);
	m.Box(PropFinish::Black, {-133, 2.6, 0}, {133, 9, 8}, 0);
	m.Box(PropFinish::Steel, {-135, -0.6, 109}, {135, 11, 112}, 0.7);
	for (int n = 0; n < 5; ++n)
	{
		const double x = -108 + n * 54.0;
		m.Box(PropFinish::Wood, {x - 26.5, 0, 9}, {x + 26.5, 1.8, 72}, 0.5);
		m.Box(PropFinish::Wood, {x - 26.5, 0, 76}, {x + 26.5, 1.8, 108}, 0.5);
	}
	m.Small(PropFinish::Chrome, {-134.4, 0.6, 72.8}, {134.4, 1.9, 75.2});
	m.Box(PropFinish::White, {-125, 10, 70.4}, {125, 70, 74}, 0.7);
	m.Box(PropFinish::Black, {-122, 10, 0}, {122, 64, 7}, 0);
	m.Box(PropFinish::Steel, {-124, 10, 7}, {124, 67, 70.4}, 0);
	// Drawers at both ends, between them doors for the recorders with slots for the air.
	for (const double side : {-1.0, 1.0})
	{
		for (int n = 0; n < 3; ++n)
		{
			const double z = 8 + n * 20.8, x = side * 101;
			m.Box(PropFinish::White, {x - 22.4, 67, z}, {x + 22.4, 69, z + 20}, 0.5);
			m.Small(PropFinish::Chrome, {x - 8, 69, z + 14}, {x + 8, 70.4, z + 15.4}, 0.4);
		}
		const double x = side * 38.6;
		m.Box(PropFinish::White, {x - 38, 67, 8}, {x + 38, 68.6, 69.6}, 0.5);
		m.Small(PropFinish::Chrome, {side * 5 - 0.7, 68.6, 34}, {side * 5 + 0.7, 70, 48}, 0.4);
		for (int n = 0; n < 7; ++n)
		{
			m.Small(PropFinish::Black, {x - 20, 68.4, 14 + n * 2.8}, {x + 20, 68.8, 15.4 + n * 2.8});
		}
	}
	// What a night needs: keys to type on, a telephone, the book in which nobody has signed out.
	m.Small(PropFinish::Black, {-66, 36, 74}, {-22, 50, 75.8}, 0.4);
	for (int row = 0; row < 4; ++row)
	{
		m.Small(PropFinish::Steel, {-64.6, 37.4 + row * 3.0, 75.6}, {-23.4, 39.8 + row * 3.0, 76.3});
	}
	m.Small(PropFinish::Paper, {52, 32, 74}, {92, 58, 75.2}, 0);
	m.Small(PropFinish::Black, {71.7, 32, 75}, {72.3, 58, 75.4});
	m.Small(PropFinish::Black, {20, 30, 74}, {38, 50, 77.5}, 0.8);
	m.Small(PropFinish::Black, {20.6, 28.6, 77.5}, {25.4, 51, 80.5}, 1.2);
	m.Small(PropFinish::Dish, {28.6, 34, 77.2}, {36, 43, 78}, 0.2);
}

/** A ring of a round-cornered tray, for tubs and basins. */
inline ShapeRing TrayRing(const Maker& m, const Vec3& middle, double hx, double hy, double round)
{
	ShapeRing ring;
	const int steps = m.Fine ? 5 : 1;
	for (int corner = 0; corner < 4; ++corner)
	{
		const double sx = corner == 0 || corner == 3 ? 1 : -1, sy = corner < 2 ? 1 : -1;
		for (int n = 0; n <= steps; ++n)
		{
			const double a = Pi * 0.5 * (corner + static_cast<double>(n) / steps);
			ring.push_back(middle + Vec3{sx * (hx - round) + round * std::cos(a), sy * (hy - round) + round * std::sin(a), 0});
		}
	}
	return ring;
}

/** 72 by 170 and 56 high, its long side along y and the taps at -y. The water is a box of its own. */
inline void Bathtub(Maker& m)
{
	const auto ring = [&m](double hx, double hy, double round, double z) { return TrayRing(m, {0, 0, z}, hx, hy, round); };
	m.Box(PropFinish::Black, {-32, -81, 0}, {32, 81, 5}, 0);
	m.Add(Loft({ring(34.6, 83.6, 2.5, 4), ring(34.6, 83.6, 2.5, 50), ring(36, 85, 3.5, 50.6), ring(36, 85, 3.5, 55), ring(35, 84, 3.5, 56), ring(28, 77, 13, 56), ring(26.6, 75.6, 13, 54.4), ring(22, 68, 13, 22), ring(17, 62, 11, 15)}), PropFinish::Dish, 40);
	for (const double side : {-1.0, 1.0}) // the panels of the apron
	{
		for (const double y : {-41.5, 41.5})
		{
			m.Small(PropFinish::Dish, {side * 34.8 - 0.7, y - 40, 7}, {side * 34.8 + 0.7, y + 40, 47}, 0.6);
		}
	}
	m.Path(PropFinish::Chrome, {{0, -81, 55}, {0, -81, 70}, {0, -78, 75}, {0, -70, 76}, {0, -65, 73}, {0, -64, 69}}, 1.5, {1, 0, 0}, 8);
	for (const double x : {-9.0, 9.0})
	{
		m.Turn(PropFinish::Chrome, {x, -81, 56}, {{0, 2.4}, {3, 1.4}, {4, 2.6}, {7, 2.6}, {7.6, 0}}, 10);
	}
}

/** A basin on its cupboard: 70 by 70 and 84 high, the doors at -y and the tap at the wall. */
inline void Washstand(Maker& m)
{
	const auto ring = [&m](double y, double hx, double hy, double round, double z) { return TrayRing(m, {0, y, z}, hx, hy, round); };
	m.Box(PropFinish::Black, {-32, -29, 0}, {32, 34, 7}, 0);
	m.Box(PropFinish::White, {-34, -32, 7}, {34, 35, 72}, 0.6);
	for (const double side : {-1.0, 1.0})
	{
		m.Box(PropFinish::White, {side * 17 - 16.7, -34, 8}, {side * 17 + 16.7, -32, 71.4}, 0.6);
		m.Small(PropFinish::Chrome, {side * 4 - 0.6, -35.6, 46}, {side * 4 + 0.6, -34, 60}, 0.4);
	}
	m.Add(Loft({ring(0, 33, 33, 3, 72), ring(0, 35, 35, 4, 74), ring(0, 35, 35, 4, 83), ring(0, 34.2, 34.2, 4, 84), ring(-5, 28.5, 24.5, 12, 84), ring(-5, 27.4, 23.4, 12, 82.6), ring(-5, 21, 17, 11, 75.6), ring(-5, 12, 9, 6, 74)}), PropFinish::Dish, 40);
	m.Turn(PropFinish::Chrome, {0, -5, 73.9}, {{0, 3}, {0.5, 2.6}, {0.5, 0}}, 10);
	m.Path(PropFinish::Chrome, {{0, 27, 83}, {0, 27, 98}, {0, 24, 102}, {0, 15, 102}, {0, 11, 99}}, 1.3, {1, 0, 0}, 8);
	m.Pole(PropFinish::Chrome, {0, 27, 92}, {8, 27, 95}, 0.8, 0.6, 6);
	m.Small(PropFinish::Leaf, {20, 23.5, 84}, {29, 29.5, 87}, 1.2); // soap
}

/** 420 along x, 60 deep, 114 high; the guests stand at -y. */
inline void BarCounter(Maker& m)
{
	m.Box(PropFinish::DarkWood, {-210, -30, 0}, {210, 30, 108}, 0);
	for (int n = 0; n < 7; ++n)
	{
		const double x = -210 + n * 60.0;
		m.Box(PropFinish::Wood, {x + 3, -33, 14}, {x + 57, -30, 17}, 0.8);
		m.Box(PropFinish::Wood, {x + 3, -33, 97}, {x + 57, -30, 101}, 0.8);
		m.Box(PropFinish::Wood, {x + 3, -33, 17}, {x + 9, -30, 97}, 0.8);
		m.Box(PropFinish::Wood, {x + 51, -33, 17}, {x + 57, -30, 97}, 0.8);
		m.Small(PropFinish::Wood, {x + 14, -31.6, 23}, {x + 46, -30, 91}, 1);
		m.Pole(PropFinish::Chrome, {x + 30, -30, 20}, {x + 30, -36, 20}, 1.2, 1.2, 6);
	}
	m.Box(PropFinish::Wood, {-216, -44, 108}, {216, 38, 114}, 2.2);
	m.Pole(PropFinish::Chrome, {-208, -36, 20}, {208, -36, 20}, 2.2, 2.2, 8);
	for (int n = 0; n < 3; ++n) // beer taps
	{
		m.Turn(PropFinish::Chrome, {-14 + n * 14.0, 6, 114}, {{0, 3.6}, {1, 3.6}, {2, 2}, {26, 2}, {27, 0}}, 10);
		m.Pole(PropFinish::Chrome, {-14 + n * 14.0, 6, 136}, {-14 + n * 14.0, -6, 134}, 1.1, 0.8, 6);
		m.Pole(PropFinish::Black, {-14 + n * 14.0, 4, 140}, {-14 + n * 14.0, 2, 152}, 0.9, 1.7, 6);
	}
}

/** 260 by 144, 85 high. */
inline void PoolTable(Maker& m)
{
	m.Box(PropFinish::Paint, {-118, -60, 80}, {118, 60, 85}, 0);
	m.Pair(m.Block({-130, 60, 70}, {130, 72, 90}, 2.2), PropFinish::DarkWood);
	for (const double x : {-130.0, 118.0})
	{
		m.Box(PropFinish::DarkWood, {x, -72, 70}, {x + 12, 72, 90}, 2.2);
	}
	m.Pair(m.Block({-112, 55.5, 84}, {112, 61, 88.6}, 1.4), PropFinish::Paint);
	for (const double x : {-119.0, 0.0, 119.0})
	{
		for (const double y : {-62.0, 62.0})
		{
			m.Turn(PropFinish::Black, {x, y * (x == 0.0 ? 1.03 : 1.0), 0}, {{84, 6.4}, {90.4, 6.8}, {90.4, 0}}, 12);
		}
	}
	m.Box(PropFinish::DarkWood, {-116, -58, 58}, {116, 58, 78}, 2);
	for (const double x : {-104.0, 104.0})
	{
		for (const double y : {-48.0, 48.0})
		{
			m.Turn(PropFinish::DarkWood, {x, y, 0}, {{0, 6}, {2, 7}, {10, 5}, {20, 8.6}, {40, 7}, {48, 10}, {60, 10}}, 12, 60);
		}
	}
}

/** A shelf from both sides, 320 along x, 72 deep and 190 high, half of its goods still in place. */
inline void ShopShelf(Maker& m)
{
	m.Box(PropFinish::Steel, {-160, -2, 0}, {160, 2, 190}, 0);
	for (const double x : {-160.0, -54.0, 52.0, 156.0})
	{
		m.Box(PropFinish::Steel, {x, -4, 0}, {x + 4, 4, 192}, 0.6);
	}
	Random stock(77);
	static constexpr PropFinish Kinds[] = {PropFinish::Dish, PropFinish::RedLamp, PropFinish::Paper, PropFinish::Leaf, PropFinish::Paint, PropFinish::Cloth};
	for (int shelf = 0; shelf < 4; ++shelf)
	{
		const double z = 8 + shelf * 46.0;
		m.Box(PropFinish::White, {-160, -36, z}, {160, 36, z + 2.4}, 0);
		m.Pair(m.Block({-160, 35.6, z - 1.5}, {160, 36.8, z + 3.4}, 0.4), PropFinish::Paper);
		for (const double side : {-1.0, 1.0})
		{
			for (double x = -154; x < 146;)
			{
				const PropFinish pack = Kinds[stock.Index(6)];
				const double w = stock.Range(9, 24), h = stock.Range(13, 33);
				const int row = m.Fine ? 1 + stock.Index(3) : 3;
				if (stock.Chance(0.7))
				{
					for (int n = 0; n < (m.Fine ? row : 1) && x + n * w < 150; ++n)
					{
						const double y = side * 20, wide = m.Fine ? w - 0.7 : w * row - 2;
						if (m.Fine && h < 18 && w < 14)
						{
							m.Turn(pack, {x + n * w + w * 0.5, y + side * 6, z + 2.4}, {{0, w * 0.46}, {h, w * 0.46}, {h, 0}}, 9);
						}
						else
						{
							m.Box(pack, {x + n * w, std::min(y - 11, y + 11), z + 2.4}, {x + n * w + wide, y + 12, z + 2.4 + h}, 0);
						}
					}
				}
				x += w * row + stock.Range(0, 9);
			}
		}
	}
}

/** The end of a conveyor with its till: 110 along x, 56 wide, 88 high and the machine above. */
inline void Till(Maker& m)
{
	m.Box(PropFinish::White, {-55, -28, 6}, {55, 28, 84}, 1.6);
	m.Box(PropFinish::Black, {-53, -26, 0}, {53, 26, 6}, 0);
	m.Box(PropFinish::Steel, {-56, -29, 84}, {56, 29, 88}, 1);
	m.Soft(PropFinish::Black, {-51, -20, 86}, {15, 20, 90}, 9);
	m.Box(PropFinish::Black, {24, -12, 88}, {50, 12, 97}, 1.4);
	m.Box(PropFinish::Black, {43, -1.6, 97}, {46, 1.6, 106}, 0.4);
	Solid screen = m.Block({44.5, -13, 98}, {47.8, 13, 122}, 0.8);
	m.Add(screen, PropFinish::Black);
	m.Small(PropFinish::Glass, {17, -7, 88.2}, {25, 7, 88.6});
}

/** A shopping trolley of wire, 88 along x, its handle at -x. */
inline void Trolley(Maker& m)
{
	const PropFinish wire = PropFinish::Chrome;
	const auto rim = [](double z, double grow) { return std::array<Vec3, 4>{Vec3{-40 - grow, -24 - grow * 0.5, z}, {40 + grow, -20 - grow * 0.5, z}, {40 + grow, 20 + grow * 0.5, z}, {-40 - grow, 24 + grow * 0.5, z}}; };
	const auto low = rim(46, 0), high = rim(92, 4);
	for (size_t i = 0; i < 4; ++i)
	{
		const size_t j = (i + 1) % 4;
		m.Pole(wire, low[i], low[j], 0.6, 0.6, 5);
		m.Pole(wire, high[i], high[j], 0.9, 0.9, 6);
		const int bars = m.Fine ? (i % 2 == 0 ? 9 : 5) : 3;
		for (int n = 0; n <= bars; ++n)
		{
			const double t = static_cast<double>(n) / bars;
			m.Pole(wire, low[i] + (low[j] - low[i]) * t, high[i] + (high[j] - high[i]) * t, 0.28, 0.28, 4);
		}
		for (int row = 1; row < 4 && m.Fine; ++row)
		{
			const double t = row / 4.0;
			m.Pole(wire, low[i] + (high[i] - low[i]) * t, low[j] + (high[j] - low[j]) * t, 0.28, 0.28, 4);
		}
	}
	for (int n = 1; n < (m.Fine ? 8 : 4); ++n)
	{
		const double y = -22 + n * (m.Fine ? 5.5 : 11.0);
		m.Pole(wire, {-40, y, 46}, {40, y, 46}, 0.28, 0.28, 4);
	}
	for (const double y : {-24.0, 24.0})
	{
		m.Path(wire, {{-44, y, 98}, {-42, y, 60}, {-40, y, 20}, {-34, y, 11}, {42, y * 0.85, 11}}, 1.1, {0, 1, 0}, 6);
		m.Pole(wire, {-38, y, 14}, {30, y * 0.85, 46}, 0.8, 0.8, 5);
		for (const double x : {-34.0, 40.0})
		{
			Solid wheel = Rod(-1.3, 1.3, 5, 0.6, m.Round(10));
			m.Add(wheel.Warp([&](const Vec3& p) { return Vec3{x + p.y, y * (x > 0 ? 0.85 : 1.0) + p.x, 5 + p.z}; }), PropFinish::Black);
		}
	}
	m.Pole(PropFinish::RedLamp, {-44, -25, 98}, {-44, 25, 98}, 1.7, 1.7, 8);
}

/** 220 along x, 90 deep, 86 high and open on top, where the city keeps its light. */
inline void Freezer(Maker& m)
{
	m.Box(PropFinish::White, {-110, -45, 8}, {110, 45, 80}, 3);
	m.Box(PropFinish::Black, {-106, -41, 0}, {106, 41, 8}, 0);
	m.Pair(m.Block({-111, 38, 80}, {111, 46.5, 88}, 1.6), PropFinish::Steel);
	for (const double x : {-111.0, 102.5})
	{
		m.Box(PropFinish::Steel, {x, -45, 80}, {x + 8.5, 45, 88}, 1.6);
	}
	m.Pair(m.Block({-100, 45.2, 24}, {100, 46.4, 34}, 0.5), PropFinish::RedLamp);
	m.Small(PropFinish::Black, {60, 45, 12}, {100, 45.6, 20});
}

/** A cable machine of 90 by 50 and 135 high: weights, a bench, a grip on its rope. */
inline void GymMachine(Maker& m)
{
	const PropFinish frame = PropFinish::White;
	for (const double x : {-41.0, 41.0})
	{
		m.Box(frame, {x - 3, -24, 0}, {x + 3, 24, 5}, 1);
		m.Box(frame, {x - 3, 14, 5}, {x + 3, 20, 132}, 1);
	}
	m.Box(frame, {-44, 14, 128}, {44, 20, 135}, 1);
	for (int n = 0; n < 9; ++n)
	{
		m.Box(PropFinish::Black, {-16, 9, 6 + n * 5.2}, {16, 23, 10.6 + n * 5.2}, 0.7);
	}
	for (const double x : {-10.0, 10.0})
	{
		m.Pole(PropFinish::Chrome, {x, 16, 4}, {x, 16, 130}, 1.1);
	}
	m.Pole(PropFinish::Black, {0, 16, 52}, {0, 16, 130}, 0.4, 0.4, 5);
	m.Path(PropFinish::Black, {{0, 16, 130}, {0, 2, 133}, {0, -14, 128}, {0, -14, 108}}, 0.4, {1, 0, 0}, 5);
	m.Path(PropFinish::Chrome, {{-34, -14, 100}, {-24, -14, 107}, {24, -14, 107}, {34, -14, 100}}, 1.5, {0, 1, 0}, 8);
	m.Soft(PropFinish::RedLamp, {-18, -24, 40}, {18, 8, 49}, 5);
	m.Box(frame, {-4, -18, 5}, {4, -10, 41}, 1);
	m.Box(frame, {-41, -13, 0}, {41, -8, 5}, 1);
	m.Pole(PropFinish::Black, {-20, -20, 58}, {20, -20, 58}, 4.4, 4.4, 10);
	m.Box(frame, {-2, -20, 45}, {2, -16, 58}, 0.6);
}

/** Along y, 180 long. */
inline void Stretcher(Maker& m)
{
	for (const double x : {-27.0, 27.0})
	{
		m.Pole(PropFinish::Chrome, {x, -78, 16}, {x, 78, 16}, 1.7);
		m.Pole(PropFinish::Black, {x, -90, 16}, {x, -76, 16}, 2.1);
		m.Pole(PropFinish::Black, {x, 76, 16}, {x, 90, 16}, 2.1);
		for (const double y : {-66.0, 66.0})
		{
			m.Path(PropFinish::Chrome, {{x, y - 5, 15}, {x, y - 3, 1}, {x, y + 3, 1}, {x, y + 5, 15}}, 1.1, {1, 0, 0}, 6);
		}
	}
	std::vector<ShapeRing> rings;
	for (int n = 0; n <= 6; ++n) // the canvas sags
	{
		const double x = -26 + n * 52.0 / 6.0, z = 17.4 - 3.4 * (1.0 - x * x / 676.0);
		rings.push_back({{x, -77, z}, {x, 77, z}, {x, 77, z - 0.7}, {x, -77, z - 0.7}});
	}
	m.Add(Loft(rings), PropFinish::Cloth, 70);
	for (const double y : {-40.0, 36.0})
	{
		m.Small(PropFinish::Black, {-27, y - 2.4, 14}, {27, y + 2.4, 18.2}, 0.4);
	}
}

/** Lies on a stretcher: a pillow and a blanket that keeps the shape of whoever is not there any more. */
inline void Blanket(Maker& m)
{
	m.Soft(PropFinish::Dish, {-20, -77, 16}, {20, -52, 26}, 3.4);
	std::vector<ShapeRing> rings;
	const int along = m.Fine ? 14 : 5, wide = m.Fine ? 9 : 5;
	for (int j = 0; j <= along; ++j)
	{
		const double y = Lerp(-32, 77, static_cast<double>(j) / along);
		ShapeRing over;
		for (int i = 0; i <= wide; ++i)
		{
			const double u = 2.0 * i / wide - 1.0, x = u * 28 + 1.2 * std::sin(y * 0.14);
			over.push_back({x, y + 3 * std::sin(x * 0.1), 16 + 7.0 * (1.0 - u * u * u * u) + 1.6 * std::sin(y * 0.19 + x * 0.12) * (1.0 - u * u) - (std::fabs(u) > 0.99 ? 5 : 0)});
		}
		over.push_back({24, y, 14});
		over.push_back({-24, y, 14});
		rings.push_back(over);
	}
	m.Add(Loft(rings), PropFinish::Paint, 70);
}

/** The stand of a site lamp, 185 high. */
inline void WorkLamp(Maker& m)
{
	m.Pole(PropFinish::Steel, {0, 0, 20}, {0, 0, 110}, 1.9);
	m.Pole(PropFinish::Chrome, {0, 0, 105}, {0, 0, 186}, 1.3);
	m.Turn(PropFinish::Black, {0, 0, 0}, {{104, 2.6}, {111, 2.6}, {112, 1.4}}, 8);
	for (int leg = 0; leg < 3; ++leg)
	{
		const double a = leg * 2.0 * Pi / 3.0, c = std::cos(a), d = std::sin(a);
		m.Pole(PropFinish::Steel, {38 * c, 38 * d, 1}, {2 * c, 2 * d, 62}, 1.2);
		m.Pole(PropFinish::Steel, {21 * c, 21 * d, 30}, {1.5 * c, 1.5 * d, 24}, 0.8, 0.8, 5);
	}
	m.Box(PropFinish::Black, {-7, -7, 28}, {7, 5, 44}, 2);
}

/** The lamp itself: the light leaves it towards -z, cooling fins on its back. */
inline void WorkLampHead(Maker& m)
{
	const auto ring = [](double hx, double hy, double z) { return ShapeRing{{-hx, -hy, z}, {hx, -hy, z}, {hx, hy, z}, {-hx, hy, z}}; };
	m.Add(Loft({ring(20, 16, -7), ring(20.6, 16.6, -4), ring(16, 12, 4), ring(12, 9, 5)}), PropFinish::Black, 30);
	for (int n = 0; n < 7; ++n)
	{
		m.Small(PropFinish::Black, {-11.5 + n * 3.6, -9, 4}, {-10.3 + n * 3.6, 9, 8});
	}
	for (const double x : {-22.0, 22.0})
	{
		m.Path(PropFinish::Steel, {{x, 0, -2}, {x, 0, 9}, {x * 0.3, 0, 13}, {0, 0, 13}}, 0.9, {0, 1, 0}, 5);
	}
}

/** Its handle is at +x, the hood at -x. */
inline void Pram(Maker& m)
{
	std::vector<ShapeRing> tub;
	for (int n = 0; n <= 5; ++n)
	{
		const double t = n / 5.0, r = std::sqrt(0.32 + 0.68 * t);
		ShapeRing ring;
		for (int i = 0; i < m.Round(18); ++i)
		{
			const double a = 2.0 * Pi * i / m.Round(18), square = std::pow(std::pow(std::fabs(std::cos(a)), 3.0) + std::pow(std::fabs(std::sin(a)), 3.0), -1.0 / 3.0);
			ring.push_back({-3 + 34 * r * square * std::cos(a), 20 * r * square * std::sin(a), 41 + 25 * t});
		}
		tub.push_back(ring);
	}
	m.Add(Loft(tub), PropFinish::Paint, 60);
	m.Soft(PropFinish::Dish, {-28, -16, 60}, {24, 16, 69}, 4);
	std::vector<ShapeRing> hood; // ribs that fan out from the hinge
	for (int n = 0; n <= 5; ++n)
	{
		const double fan = Pi * (0.5 + 0.46 * n / 5.0);
		ShapeRing rib;
		for (const double scale : {1.0, 0.95})
		{
			for (int i = 0; i <= 8; ++i)
			{
				const double a = Pi * (scale > 0.99 ? i : 8 - i) / 8.0, up = std::sin(a) * 30 * scale;
				rib.push_back({-6 + std::cos(fan) * up * 1.05, -20.5 * scale * std::cos(a), 65 + std::sin(fan) * up});
			}
		}
		hood.push_back(rib);
	}
	m.Add(Loft(hood), PropFinish::Paint, 40);
	for (const double y : {-19.0, 19.0})
	{
		m.Path(PropFinish::Chrome, {{-28, y, 13}, {-12, y, 30}, {26, y, 46}, {42, y, 80}, {52, y, 98}}, 1.1, {0, 1, 0}, 7);
		m.Pole(PropFinish::Chrome, {28, y, 13}, {-8, y, 42}, 1.1);
		for (const double x : {-28.0, 28.0})
		{
			const auto hub = [&](Solid solid) { return solid.Warp([&](const Vec3& p) { return Vec3{x + p.y, y * 1.1 + p.x, 13 + p.z}; }); };
			m.Add(hub(Lathe({{-1.6, 11.4}, {0, 13}, {1.6, 11.4}, {0, 10.4}}, m.Round(18), true)), PropFinish::Black, 70);
			for (int n = 0; n < 4 && m.Fine; ++n)
			{
				const double a = n * Pi / 4.0;
				m.Pole(PropFinish::Chrome, {x - 11 * std::cos(a), y * 1.1, 13 - 11 * std::sin(a)}, {x + 11 * std::cos(a), y * 1.1, 13 + 11 * std::sin(a)}, 0.3, 0.3, 4);
			}
			m.Add(hub(Rod(-2, 2, 2, 0.4, 8)), PropFinish::Chrome);
		}
	}
	m.Pole(PropFinish::Black, {52, -20, 98}, {52, 20, 98}, 1.7);
}

/** Ventilation on the roof: 100 by 100 by 100, stretched. */
inline void RoofUnit(Maker& m)
{
	m.Box(PropFinish::Paint, {-49, -49, 4}, {49, 49, 92}, 1);
	m.Box(PropFinish::Paint, {-50, -50, 92}, {50, 50, 95}, 0.6);
	m.Box(PropFinish::Black, {-46, -46, 0}, {46, 46, 4}, 0);
	for (int n = 0; n < 9; ++n)
	{
		m.Pair(m.Block({-42, 48.6, 14 + n * 8.0}, {-4, 50, 18 + n * 8.0}, 0.4), PropFinish::Black);
	}
	m.Pair(m.Block({6, 48.8, 12}, {42, 50, 86}, 0.5), PropFinish::Paint);
	for (const double x : {-24.0, 24.0})
	{
		m.Turn(PropFinish::Steel, {x, 0, 0}, {{95, 20}, {100, 20}, {100, 18.6}, {97, 18.6}, {97, 0}}, 18);
		m.Small(PropFinish::Black, {x - 18, -1, 98}, {x + 18, 1, 99});
		m.Small(PropFinish::Black, {x - 1, -18, 98}, {x + 1, 18, 99});
	}
}

/** On a wall frame, 62 to 117 above the floor. */
inline void Extinguisher(Maker& m)
{
	const Vec3 foot{0, 10, 62};
	m.Turn(PropFinish::RedLamp, foot, {{0, 5.6}, {1.6, 7}, {40, 7}, {44, 5.6}, {46.5, 2.4}, {48, 1.8}}, 16, 60);
	m.Turn(PropFinish::Dish, foot, {{16, 7.08}, {29, 7.08}}, 16);
	m.Turn(PropFinish::Black, foot, {{47, 2}, {52, 2.2}, {52, 0}}, 8);
	m.Small(PropFinish::Black, {-1.2, 4, 113.6}, {1.2, 20, 115}, 0.4);
	m.Small(PropFinish::Black, {-1.2, 6, 116.6}, {1.2, 19, 118}, 0.4);
	m.Path(PropFinish::Black, {{2, 10, 112}, {8, 11, 108}, {9.4, 11, 92}, {8, 11, 76}}, 1.0, {0, 1, 0}, 6);
	m.Box(PropFinish::Steel, {-4, 0, 88}, {4, 3.4, 96}, 0.5);
}

// ---------------------------------------------------------------- the building

/** Hinge at the origin, 100 wide along x, 210 high, a lever on both sides. */
inline void DoorLeaf(Maker& m)
{
	m.Box(PropFinish::White, {0, -1.6, 1.5}, {100, 1.6, 210}, 0.4);
	// Two sunk panels: the frame around them stands out.
	for (const double side : {-1.0, 1.0})
	{
		const double a = side > 0 ? 1.6 : -2.6, b = side > 0 ? 2.6 : -1.6;
		m.Box(PropFinish::White, {0, a, 1.5}, {13, b, 210}, 0.4);
		m.Box(PropFinish::White, {87, a, 1.5}, {100, b, 210}, 0.4);
		for (const auto& z : {std::array<double, 2>{1.5, 22}, {88, 112}, {196, 210}})
		{
			m.Box(PropFinish::White, {13, a, z[0]}, {87, b, z[1]}, 0.4);
		}
		m.Small(PropFinish::White, {20, side > 0 ? 1.6 : -2.3, 29}, {80, side > 0 ? 2.3 : -1.6, 81}, 0.7);
		m.Small(PropFinish::White, {20, side > 0 ? 1.6 : -2.3, 119}, {80, side > 0 ? 2.3 : -1.6, 189}, 0.7);
		m.Box(PropFinish::Chrome, {91.6, side > 0 ? 2.4 : -3, 90}, {95.4, side > 0 ? 3 : -2.4, 106}, 0.2);
		m.Path(PropFinish::Chrome, {{93.5, side * 2.6, 101}, {93.5, side * 6.4, 101}, {91, side * 7, 101}, {81, side * 6.6, 101}}, 0.95, {0, 0, 1}, 8);
	}
	for (const double z : {25.0, 185.0})
	{
		m.Pole(PropFinish::Chrome, {0, 0, z}, {0, 0, z + 9}, 1.0, 1.0, 6);
	}
}

/** Around an opening 130 wide along x and 215 high, in a wall 12 thick. */
inline void DoorFrame(Maker& m)
{
	for (const double side : {-1.0, 1.0})
	{
		m.Box(PropFinish::Paint, {side > 0 ? 62.5 : -67, -6.6, 0}, {side > 0 ? 67 : -62.5, 6.6, 216}, 0.4);
		m.Pair(m.Block({side > 0 ? 63.5 : -72, 6, 0}, {side > 0 ? 72 : -63.5, 8.2, 223}, 0.7), PropFinish::Paint);
		m.Pair(m.Block({side > 0 ? 69 : -72.6, 7.6, 0}, {side > 0 ? 72.6 : -69, 9, 223.6}, 0.6), PropFinish::Paint);
	}
	m.Box(PropFinish::Paint, {-67, -6.6, 213.5}, {67, 6.6, 217}, 0.4);
	m.Pair(m.Block({-72, 6, 214.5}, {72, 8.2, 223}, 0.7), PropFinish::Paint);
	m.Pair(m.Block({-72.6, 7.6, 220}, {72.6, 9, 223.6}, 0.6), PropFinish::Paint);
}

/** One bay of the front: 400 along x, from its sill at z = 0 to the ceiling at 245. The pane is at y = 0, the room at +y. */
inline void WindowFrame(Maker& m)
{
	const PropFinish metal = PropFinish::Black;
	if (!m.Fine)
	{
		m.Box(metal, {-3, -3, 0}, {3, 5, 245}, 0);
		m.Box(metal, {-200, -3, 0}, {200, 5, 5}, 0);
		m.Box(metal, {-200, -3, 240}, {200, 5, 245}, 0);
		return;
	}
	for (const double x : {-200.0, 194.0})
	{
		m.Box(metal, {x, -4, 0}, {x + 6, 6, 245}, 0.6);
	}
	for (const double x : {-67.0, 67.0})
	{
		m.Box(metal, {x - 2.6, -4, 0}, {x + 2.6, 6, 245}, 0.6);
	}
	m.Box(metal, {-194, -4, 0}, {194, 6, 5.6}, 0);
	m.Box(metal, {-194, -4, 239}, {194, 6, 245}, 0);
	m.Box(metal, {-64.4, -3.4, 60}, {64.4, 4.6, 64}, 0);
	for (const double x : {-64.4, 60.4}) // the one that opens
	{
		m.Box(metal, {x, 3, 64}, {x + 4, 7.4, 239}, 0);
	}
	m.Box(PropFinish::Chrome, {56, 7, 128}, {58, 9, 142}, 0.4);
	m.Box(PropFinish::White, {-200, 3, -1}, {200, 31, 2.4}, 0.8); // the sill inside
}

/** 100 long along x on a wall frame, 60 high. */
inline void Radiator(Maker& m)
{
	const int ribs = m.Fine ? 14 : 5;
	for (int n = 0; n < ribs; ++n)
	{
		const double w = 100.0 / ribs, x = -50 + n * w;
		m.Box(PropFinish::White, {x + 0.4, 3, 12}, {x + w - 0.8, 11, 68}, 1.6);
	}
	m.Pole(PropFinish::White, {-50, 7, 17}, {50, 7, 17}, 2, 2, 6);
	m.Pole(PropFinish::White, {-50, 7, 63}, {50, 7, 63}, 2, 2, 6);
	m.Path(PropFinish::Chrome, {{49, 7, 17}, {55, 7, 17}, {55, 7, 0}}, 0.9, {0, 1, 0}, 6);
	m.Pole(PropFinish::Dish, {50, 7, 63}, {57, 7, 63}, 2, 2, 8);
}

/** Between two flights of ten steps, 28 by 18. The lower one climbs along x at y < 0, the upper one back at y > 0; the landing is at 280. */
inline void StairRail(Maker& m)
{
	const PropFinish rail = PropFinish::Steel;
	m.Path(rail, {{4, -3, 104}, {276, -3, 279}, {288, -3, 282}, {288, 3, 284}, {276, 3, 292}, {4, 3, 464}}, 2.2, {0, 1, 0}, 8);
	m.Path(rail, {{4, -3, 56}, {278, -3, 233}, {284, 0, 238}, {278, 3, 242}, {4, 3, 416}}, 1.1, {0, 1, 0}, 6);
	const int posts = m.Fine ? 10 : 4;
	for (int n = 0; n <= posts; ++n)
	{
		const double x = Lerp(6, 274, static_cast<double>(n) / posts), up = x / 28.0 * 18.0;
		m.Pole(rail, {x, -3, up + 9}, {x, -3, up + 101}, n % 5 == 0 ? 1.6 : 0.8, -1, 6);
		m.Pole(rail, {x, 3, 180 + (280 - x) / 28.0 * 18.0 + 9}, {x, 3, 180 + (280 - x) / 28.0 * 18.0 + 101}, n % 5 == 0 ? 1.6 : 0.8, -1, 6);
	}
}

/** Under a ceiling at z = 0, 400 along x: an air duct, a tray with cables and two pipes. */
inline void CeilingServices(Maker& m)
{
	m.Box(PropFinish::Steel, {-200, -28, -34}, {200, 12, -8}, 1.4);
	for (const double x : {-133.0, 0.0, 133.0})
	{
		m.Box(PropFinish::Steel, {x - 2, -30, -36}, {x + 2, 14, -6}, 0);
		for (const double y : {-31.0, 15.0})
		{
			m.Pole(PropFinish::Black, {x, y, -36}, {x, y, 0}, 0.5, 0.5, 4);
		}
		m.Box(PropFinish::Black, {x - 1.5, 26, -20}, {x + 1.5, 70, -18}, 0);
		m.Pole(PropFinish::Black, {x, 27, -20}, {x, 27, 0}, 0.5, 0.5, 4);
		m.Pole(PropFinish::Black, {x, 69, -20}, {x, 69, 0}, 0.5, 0.5, 4);
	}
	for (const double y : {30.0, 49.0})
	{
		m.Box(PropFinish::Steel, {-200, y - 0.5, -18}, {200, y + 0.5, -10}, 0);
	}
	m.Box(PropFinish::Steel, {-200, 30, -18}, {200, 49, -17.2}, 0);
	Random lay(9);
	for (int n = 0; n < (m.Fine ? 5 : 2); ++n)
	{
		std::vector<Vec3> cable;
		for (int i = 0; i <= 6; ++i)
		{
			cable.push_back({-200 + i * 400.0 / 6.0, i == 0 || i == 6 ? 33 + n * 3.4 : 33 + n * 3.4 + lay.Range(-1.4, 1.4), -15.8 + lay.Range(0, 0.8)});
		}
		m.Path(n == 2 ? PropFinish::RedLamp : PropFinish::Black, cable, 1.2, {0, 0, 1}, 5);
	}
	m.Pole(PropFinish::Rust, {-200, 57, -13}, {200, 57, -13}, 3.2, 3.2, 10);
	m.Pole(PropFinish::Chrome, {-200, 66, -14}, {200, 66, -14}, 1.6, 1.6, 8);
	m.Pole(PropFinish::Rust, {-40, 57, -13}, {-40, 57, -30}, 1.4, 1.4, 6); // a sprinkler
	m.Small(PropFinish::Chrome, {-42, 55, -32}, {-38, 59, -30}, 0.5);
}

/** The rails of a hung ceiling, 400 by 400, just under it at z = 0. */
inline void CeilingGrid(Maker& m)
{
	const int lines = m.Fine ? 6 : 3;
	for (int n = 0; n < lines; ++n)
	{
		const double at = -200 + n * 400.0 / lines;
		m.Box(PropFinish::White, {at - 1.2, -200, -1.4}, {at + 1.2, 200, 0}, 0);
		m.Box(PropFinish::White, {-200, at - 1.2, -1.2}, {200, at + 1.2, 0}, 0);
	}
	m.Turn(PropFinish::Dish, {33, 33, 0}, {{-4, 0}, {-3.6, 4}, {-1, 5.4}, {0, 5.4}}, 12);
}

/** Hangs under a lintel at z = 0, readable from both sides: x along the sign. */
inline void ExitSign(Maker& m)
{
	m.Box(PropFinish::White, {-19, -2.4, -20}, {19, 2.4, -3}, 0.8);
	m.Pole(PropFinish::Black, {-12, 0, -4}, {-12, 0, 0}, 0.6, 0.6, 5);
	m.Pole(PropFinish::Black, {12, 0, -4}, {12, 0, 0}, 0.6, 0.6, 5);
	m.Box(PropFinish::GreenGlow, {-17.4, -2.7, -18.6}, {17.4, 2.7, -4.4}, 0);
	// The running man and the arrow, white on green.
	for (const double side : {-1.0, 1.0})
	{
		const auto stroke = [&](double x0, double z0, double x1, double z1, double w)
		{
			const double l = std::hypot(x1 - x0, z1 - z0), nx = -(z1 - z0) / l * w, nz = (x1 - x0) / l * w;
			m.Add(Plate({{x0 - nx, z0 - nz}, {x1 - nx, z1 - nz}, {x1 + nx, z1 + nz}, {x0 + nx, z0 + nz}}, side > 0 ? 2.6 : -2.9, side > 0 ? 2.9 : -2.6, 0), PropFinish::Dish);
		};
		stroke(-10, -8.5, -8, -12.5, 1.0);
		stroke(-8, -12.5, -11.5, -16.5, 0.7);
		stroke(-8, -12.5, -5, -14, 0.7);
		stroke(-5, -14, -4.4, -17, 0.7);
		stroke(-9.6, -9.2, -5.6, -10.6, 0.6);
		stroke(-9.6, -7.2, -8.4, -6.2, 0.9);
		stroke(2, -11.5, 13, -11.5, 1.1);
		stroke(9, -8, 13, -11.5, 1.0);
		stroke(9, -15, 13, -11.5, 1.0);
	}
}

/** 560 high, its arm along y. */
inline void StreetLamp(Maker& m)
{
	m.Turn(PropFinish::Steel, {0, 0, -2}, {{0, 12}, {4, 12}, {8, 9}, {70, 8.4}, {74, 6}, {400, 4.6}, {520, 3.8}}, 12);
	m.Path(PropFinish::Steel, {{0, 0, 516}, {0, 6, 540}, {0, 26, 554}, {0, 60, 559}, {0, 96, 558}}, 3.0, {1, 0, 0}, 8);
	const auto ring = [](double y, double hx, double up, double down) { return ShapeRing{{-hx, y, 556 - down}, {hx, y, 556 - down}, {hx * 0.8, y, 556 + up}, {-hx * 0.8, y, 556 + up}}; };
	m.Add(Loft({ring(88, 5, 4, 2), ring(98, 12, 6, 4), ring(134, 13, 5, 4), ring(142, 8, 1, 3.6)}), PropFinish::Steel, 35);
	m.Small(PropFinish::Steel, {-4, -9.4, 32}, {4, -7, 58}, 0.6);
}

/** From 0 to 1 along x, one wide: wires, bars and pipes of every length. */
inline void UnitRod(Maker& m)
{
	m.Add(Lathe({{0, 1}, {1, 1}}, m.Fine ? 8 : 5), PropFinish::Paint, 60);
}
/** One in every direction around the origin: skirting, seams, trims. */
inline void Plank(Maker& m)
{
	m.Add(SharpBox({-0.5, -0.5, -0.5}, {0.5, 0.5, 0.5}), PropFinish::Paint);
}

// ---------------------------------------------------------------- what broke

/** A lump that touches all six sides of a box from -1 to 1, with flat breaks. */
inline Solid Rock(uint64_t seed, int around, int rows)
{
	Random chip(seed);
	std::vector<Vec3> cuts;
	std::vector<double> depth;
	for (int n = 0; n < 11; ++n)
	{
		cuts.push_back(Normalized({chip.Range(-1, 1), chip.Range(-1, 1), chip.Range(-0.8, 1)}));
		depth.push_back(chip.Range(0.86, 1.12));
	}
	std::vector<ShapeRing> rings;
	Vec3 lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};
	for (int row = 0; row <= rows; ++row)
	{
		ShapeRing ring;
		for (int i = 0; i < (row == 0 || row == rows ? 1 : around); ++i)
		{
			const double polar = Pi * row / rows, a = 2.0 * Pi * (i + 0.5 * (row % 2)) / around;
			const Vec3 way{std::sin(polar) * std::cos(a), std::sin(polar) * std::sin(a), std::cos(polar)};
			// Between a ball and a box, then planes cut pieces off.
			double r = 0.96 / std::max({std::fabs(way.x), std::fabs(way.y), std::fabs(way.z)});
			for (size_t c = 0; c < cuts.size(); ++c)
			{
				const double facing = Dot(way, cuts[c]);
				r = facing > 0.2 ? std::min(r, depth[c] / facing) : r;
			}
			const Vec3 p = way * (r * chip.Range(0.95, 1.04));
			lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
			hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
			ring.push_back(p);
		}
		rings.push_back(ring);
	}
	Solid out = Loft(rings);
	return out.Warp([&](const Vec3& p) { return Vec3{(p.x - lo.x) / (hi.x - lo.x) * 2 - 1, (p.y - lo.y) / (hi.y - lo.y) * 2 - 1, (p.z - lo.z) / (hi.z - lo.z) * 2 - 1}; });
}

/** A broken outline between -1 and 1. */
inline Outline Jagged(uint64_t seed, int corners, double rough)
{
	Random tear(seed);
	Outline out;
	double wide = 0, high = 0;
	for (int n = 0; n < corners; ++n)
	{
		const double a = 2.0 * Pi * (n + tear.Range(-0.3, 0.3)) / corners, c = std::cos(a), d = std::sin(a);
		const double r = std::pow(std::pow(std::fabs(c), 6.0) + std::pow(std::fabs(d), 6.0), -1.0 / 6.0) * tear.Range(1.0 - rough, 1.0);
		out.push_back({r * c, r * d});
		wide = std::max(wide, std::fabs(r * c));
		high = std::max(high, std::fabs(r * d));
	}
	for (Corner& c : out)
	{
		c = {c.u / wide, c.v / high};
	}
	return out;
}

/** A stone of a few centimetres. Eight faces are enough for its size. */
inline Solid Pebble(Random& chance, const Vec3& at, double r)
{
	std::vector<ShapeRing> rings = {{at - Vec3{0, 0, r * chance.Range(0.6, 1.0)}}, {}, {at + Vec3{r * chance.Range(-0.3, 0.3), 0, r * chance.Range(0.5, 1.0)}}};
	const double turn = chance.Range(0, Pi);
	for (int n = 0; n < 4; ++n)
	{
		const double a = turn + n * Pi * 0.5 + chance.Range(-0.4, 0.4), reach = r * chance.Range(0.7, 1.15);
		rings[1].push_back(at + Vec3{std::cos(a) * reach, std::sin(a) * reach, r * chance.Range(-0.25, 0.25)});
	}
	return Loft(rings);
}

/** How high a solid reaches above a place, or -1e9 beside it. */
inline double TopAt(const Solid& solid, double x, double y)
{
	double top = -1e9;
	for (const auto& face : solid.Faces)
	{
		const Vec3 &a = solid.Points[static_cast<size_t>(face[0])], &b = solid.Points[static_cast<size_t>(face[1])], &c = solid.Points[static_cast<size_t>(face[2])];
		const double whole = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
		if (std::fabs(whole) < 1e-9)
		{
			continue;
		}
		const double v = ((x - a.x) * (c.y - a.y) - (y - a.y) * (c.x - a.x)) / whole, w = ((b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x)) / whole;
		if (v >= 0.0 && w >= 0.0 && v + w <= 1.0)
		{
			top = std::max(top, a.z + (b.z - a.z) * v + (c.z - a.z) * w);
		}
	}
	return top;
}

/** The faces of a solid that pass a test on their middle and their normal. The rest makes a second call. */
template <typename Test>
Solid Only(const Solid& solid, const Test& test)
{
	Solid out{solid.Points, {}};
	for (const auto& face : solid.Faces)
	{
		const Vec3 &a = solid.Points[static_cast<size_t>(face[0])], &b = solid.Points[static_cast<size_t>(face[1])], &c = solid.Points[static_cast<size_t>(face[2])];
		if (test((a + b + c) * (1.0 / 3.0), Normalized(Cross(b - a, c - a))))
		{
			out.Faces.push_back(face);
		}
	}
	return out;
}

/** Slabs in the street are about this large from the middle, in centimetres. Pieces are modelled at that size, so bars and stones come out round. */
constexpr Vec3 SlabSize{130, 91, 34};

/** Where the outline of a broken slab turns, and how far its upper and its lower half have broken back from there. */
struct SlabCorner
{
	double X, Y, Upper, Lower;
};
inline constexpr SlabCorner SlabLine[] = {{1.0, -.62, .02, .07}, {.97, -.12, .02, .1}, {.82, .08, .09, .02}, {.86, .42, .1, .0}, {.95, .8, .03, .05}, {.62, .95, .0, .08}, {.28, 1.0, .01, .1}, {.13, .85, .1, .02},
	{-.25, .92, .12, .01}, {-.7, .98, .04, .03}, {-.94, .74, .0, .09}, {-1.0, .25, .01, .08}, {-.86, -.04, .08, .02}, {-.94, -.45, .1, .0}, {-.85, -.86, .02, .06}, {-.45, -1.0, .0, .07}, {-.02, -.89, .07, .02},
	{.2, -.96, .1, .01}, {.66, -1.0, .01, .05}, {.9, -.86, .0, .09}};

/** A piece of floor from -1 to 1 in every direction. It broke in two layers, stones stand out of its sides, the skin has cracked and in one corner come off, and the bent steel shows. */
inline void SlabPiece(Maker& m)
{
	const int corners = static_cast<int>(std::size(SlabLine)), cut = m.Fine ? 3 : 1, around = corners * cut;
	Random tear(22);
	std::vector<double> ragged;
	for (int n = 0; n < around; ++n)
	{
		ragged.push_back(m.Fine ? tear.Range(-0.055, 0.03) : 0.0);
	}
	// Up, how much of the inset of either half counts, and an inset of its own. The ledge lies between the halves.
	struct Level
	{
		double Z, Upper, Lower, In, Rough;
	};
	static constexpr Level Near[] = {{-1, 0, 1, .07, 1}, {-.62, 0, 1, .015, 1}, {-.1, 0, 1, 0, 1}, {.12, 0, 1, .03, .6}, {.2, 1, 0, .015, .6}, {.62, 1, 0, 0, 1}, {.9, 1, 0, .012, 1}, {1, 1, 0, .035, 1}, {1, 1, 0, .3, 0}, {1, 1, 0, .62, 0}};
	static constexpr Level Plain[] = {{-1, 0, 1, .07, 0}, {0, 0, .5, 0, 0}, {1, 1, 0, .03, 0}};
	// The corner where the skin came off, as a share from 0 to 1.
	const auto flaked = [](double x, double y) { return Ramp(x * 0.8 - y * 0.75 + 0.1 * std::sin(y * 17.0), 0.98, 1.1); };
	std::vector<ShapeRing> rings;
	const size_t levels = m.Fine ? std::size(Near) : std::size(Plain);
	for (size_t l = 0; l < levels; ++l)
	{
		const Level& level = m.Fine ? Near[l] : Plain[l];
		ShapeRing ring;
		for (int n = 0; n < around; ++n)
		{
			const SlabCorner &a = SlabLine[n / cut], &b = SlabLine[(n / cut + 1) % corners];
			const double t = static_cast<double>(n % cut) / cut, own = ragged[static_cast<size_t>(n)];
			// The halves break back in runs from corner to corner and not in a slope.
			const double back = level.Upper * a.Upper + level.Lower * a.Lower + level.In;
			const double r = 1.0 - back + (level.Rough > 0.0 ? own + (m.Fine ? tear.Range(-0.028, 0.028) * level.Rough : 0.0) : 0.0);
			const double x = Lerp(a.X, b.X, t) * r, y = Lerp(a.Y, b.Y, t) * r;
			double z = level.Z;
			if (m.Fine && l > 0 && z < 0.95)
			{
				z += tear.Range(-0.11, 0.11);
			}
			if (m.Fine && l >= 5)
			{
				const double rolling = 0.035 * std::sin(x * 3.1 + 1.0) * std::cos(y * 2.7) + 0.02 * std::sin(x * 7.0 + y * 6.0);
				z += (z > 0.95 ? rolling - 0.04 - (l == 7 ? tear.Range(0.0, 0.07) : 0.0) : 0.0) - flaked(x, y) * (l == 5 ? 0.12 : l == 6 ? 0.34 : 0.36 + tear.Range(-0.05, 0.05));
			}
			ring.push_back({x, y, z});
		}
		rings.push_back(ring);
	}
	if (m.Fine)
	{
		rings.push_back({{0, 0, 0.99}});
	}
	Solid slab = Loft(rings);
	Vec3 lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};
	for (const Vec3& p : slab.Points)
	{
		lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
		hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
	}
	slab.Warp([&](const Vec3& p) { return Vec3{((p.x - lo.x) / (hi.x - lo.x) * 2 - 1) * SlabSize.x, ((p.y - lo.y) / (hi.y - lo.y) * 2 - 1) * SlabSize.y, ((p.z - lo.z) / (hi.z - lo.z) * 2 - 1) * SlabSize.z}; });
	const auto add = [&m](Solid part, PropFinish finish, double crease)
	{
		for (Vec3& p : part.Points)
		{
			p = {p.x / SlabSize.x, p.y / SlabSize.y, p.z / SlabSize.z};
		}
		m.Add(part, finish, crease);
	};
	const auto skin = [](const Vec3& middle, const Vec3& normal) { return std::fabs(normal.z) > 0.8 && (middle.z < -0.9 * SlabSize.z || middle.z > 0.84 * SlabSize.z); };
	add(Only(slab, skin), PropFinish::Paint, 24);
	const Solid broken = Only(slab, [&](const Vec3& middle, const Vec3& normal) { return !skin(middle, normal); });
	add(broken, PropFinish::Break, 9);
	if (!m.Fine)
	{
		return;
	}
	// Stones that the break went around.
	Random chance(24);
	for (int n = 0; n < 44; ++n)
	{
		const auto& face = broken.Faces[static_cast<size_t>(chance.Range(0, static_cast<double>(broken.Faces.size()) - 0.01))];
		const double v = chance.Range(0.1, 0.5), w = chance.Range(0.1, 0.4);
		const Vec3 at = broken.Points[static_cast<size_t>(face[0])] * (1 - v - w) + broken.Points[static_cast<size_t>(face[1])] * v + broken.Points[static_cast<size_t>(face[2])] * w;
		const double r = chance.Range(1.3, 3.4);
		add(Pebble(chance, {at.x * 0.995, at.y * 0.995, Clamp(at.z, r - SlabSize.z, SlabSize.z - r)}, r), n % 3 == 0 ? PropFinish::Paint : PropFinish::Break, 20);
	}
	// Cracks run from the edges inwards and thin out. They are dark ridges a few millimetres high, which nobody can tell from gaps.
	static constexpr std::array<double, 3> Cracks[][8] = {{{8, 77, 1.5}, {3, 61, 1.3}, {9, 46, 1.2}, {2, 31, 1.1}, {-9, 18, .9}, {-11, 4, .8}, {-22, -9, .6}, {-24, -21, .2}}, {{2, 31, .9}, {15, 24, .9}, {26, 25, .7}, {38, 16, .6}, {47, 15, .5}, {59, 5, .4}, {66, 5, .3}, {74, -1, .1}},
		{{-106, -4, 1.4}, {-94, -9, 1.2}, {-85, -5, 1.1}, {-73, -16, .9}, {-66, -29, .8}, {-54, -33, .6}, {-49, -45, .4}, {-38, -50, .1}}};
	for (const auto& crack : Cracks)
	{
		std::vector<ShapeRing> line;
		for (size_t n = 0; n < std::size(crack); ++n)
		{
			const auto &from = crack[n > 0 ? n - 1 : 0], &to = crack[std::min(n + 1, std::size(crack) - 1)];
			const Vec3 at{crack[n][0], crack[n][1], 0}, way = Normalized({to[0] - from[0], to[1] - from[1], 0}), aside = Vec3{-way.y, way.x, 0} * crack[n][2];
			const double top = TopAt(slab, at.x, at.y);
			if (top < -SlabSize.z)
			{
				continue; // beside the slab
			}
			line.push_back({at + aside + Vec3{0, 0, top - 1.2}, at - aside + Vec3{0, 0, top - 1.2}, at + Vec3{0, 0, top + 0.45}});
		}
		add(Loft(line), PropFinish::Soil, 24);
	}
	// What lies on it.
	for (int n = 0; n < 9; ++n)
	{
		const double x = chance.Range(-95, 100), y = chance.Range(-62, 62), r = chance.Range(2, 6), top = std::max(TopAt(slab, x, y), 0.0);
		add(Pebble(chance, {x, y, top}, std::min(r, SlabSize.z - top + 1.5)), n % 2 ? PropFinish::Paint : PropFinish::Break, 20);
	}
	// A mat of bars half way up, torn off at different lengths and bent by whatever pulled.
	struct Bar
	{
		double Side, At, Out, Drop, Aside; // Side: 1 and -1 along x, 2 and -2 along y
	};
	static constexpr Bar Bars[] = {{1, -42, 24, -9, 6}, {1, -14, 33, 12, -7}, {1, 26, 38, -14, 9}, {-1, 43, 30, 10, 5}, {-1, 17, 17, -4, -3}, {-1, -31, 36, -13, -9}, {2, 58, 22, 9, -5}, {2, -46, 27, -11, 8}, {-2, -72, 20, 6, 4}, {-2, 31, 28, -12, -10}};
	for (const Bar& bar : Bars)
	{
		const double sign = bar.Side > 0 ? 1 : -1;
		const bool along = std::fabs(bar.Side) < 1.5;
		const double edge = along ? SlabSize.x : SlabSize.y;
		const auto put = [&](double out, double aside, double up) { return along ? Vec3{sign * out, bar.At + aside, up} : Vec3{bar.At + aside, sign * out, up}; };
		add(Wire({put(edge * 0.78, 0, 5), put(edge + bar.Out * 0.25, 0, 5), put(edge + bar.Out * 0.7, bar.Aside * 0.4, 5 + bar.Drop * 0.35), put(edge + bar.Out, bar.Aside, 5 + bar.Drop)}, {0.85}, along ? Vec3{0, 1, 0} : Vec3{1, 0, 0}, 5), PropFinish::Rust, 70);
	}
}

/** What crumbled off a slab of that size: lies on the ground at z = 0 around its foot, larger pieces and most of the grit close to it. */
inline void SlabCrumbs(Maker& m)
{
	Random chance(27);
	const auto beside = [&](double out)
	{
		const double a = chance.Range(0, 2.0 * Pi), c = std::cos(a), s = std::sin(a), r = std::pow(std::pow(std::fabs(c), 5.0) + std::pow(std::fabs(s), 5.0), -0.2);
		return Vec3{c * (r * SlabSize.x * 0.94 + out), s * (r * SlabSize.y * 0.94 + out), 0};
	};
	for (int n = 0; n < (m.Fine ? 34 : 9); ++n)
	{
		const double r = n < 9 ? chance.Range(6, 13) : chance.Range(3, 7), turn = chance.Range(0, Pi), flat = chance.Range(0.45, 0.8);
		const Vec3 at = beside(chance.Range(0, n < 9 ? 14 : 30));
		Solid bit = Rock(70 + static_cast<uint64_t>(n), m.Fine && n < 9 ? 7 : 5, m.Fine && n < 9 ? 4 : 3);
		m.Add(bit.Warp([&](const Vec3& p) { return at + Vec3{(p.x * std::cos(turn) - p.y * 0.7 * std::sin(turn)) * r, (p.x * std::sin(turn) + p.y * 0.7 * std::cos(turn)) * r, r * flat * (p.z * 0.9 + 0.65)}; }), n % 3 == 0 ? PropFinish::Break : PropFinish::Paint, 22);
	}
	for (int n = 0; n < 110 && m.Fine; ++n)
	{
		const double r = chance.Range(0.8, 2.4), far = chance.Range(0, 1);
		m.Add(Pebble(chance, beside(far * far * 33 - 6) + Vec3{0, 0, r * 0.25}, r), n % 2 ? PropFinish::Break : PropFinish::Paint, 20);
	}
}

/** What is left of a wall, chest high: 130 along x, 28 thick, 110 high, torn along its top. */
inline void BrokenWall(Maker& m)
{
	// The box that stops bullets is 110 high, so the bites stay shallow. Blockwork breaks along its joints: a long bite, a step where a block has held, and two stumps. Both ends have
	// the same height and are upright, because pieces stand side by side and some of them are turned around.
	struct Break
	{
		double X, Top, Lean; // Lean: how much lower the near side is than the far side
	};
	static constexpr Break Line[] = {{-65, 99, 0}, {-57, 99.7, 4}, {-55.6, 105.2, -3}, {-45, 106.5, 5}, {-43.3, 110, 6}, {-32.5, 110, 3}, {-31, 102.5, -4}, {-25.8, 100.8, -2}, {-24.6, 95.5, 3}, {-15, 93.8, -4}, {-6, 94.9, 3},
		{4, 92.4, 5}, {13, 93.3, -3}, {19.5, 92, 2}, {21.6, 98.1, 5}, {29, 100.1, -3}, {37, 99.5, 4}, {39, 104.1, 6}, {46, 105.2, -2}, {48.4, 100.8, -4}, {57, 98.4, 3}, {65, 99, 0}};
	Random tear(31);
	std::vector<ShapeRing> rings;
	constexpr size_t count = std::size(Line);
	for (size_t n = 0; n < count; ++n)
	{
		const Break& b = Line[n];
		const bool end = n == 0 || n + 1 == count;
		if (!m.Fine && !end && n % 2 == 0 && n != 4 && n != 14)
		{
			continue;
		}
		const double rough = end ? 0.0 : 1.0, chip = 2.0 + rough * tear.Range(0, 3.5);
		const double nearTop = b.Top - std::max(b.Lean, 0.0), farTop = b.Top - std::max(-b.Lean, 0.0);
		if (!m.Fine)
		{
			rings.push_back({{b.X, -14, 0}, {b.X, 14, 0}, {b.X, 14, farTop - 2}, {b.X, 0, b.Top}, {b.X, -14, nearTop - 2}});
			continue;
		}
		const auto off = [&](double most) { return rough * tear.Range(-most, most); };
		rings.push_back({{b.X, -14, 0}, {b.X, 14, 0}, {b.X + off(1.2), 14, farTop - chip}, {b.X + off(1.5), 14 - chip * 0.8, farTop}, {b.X + off(2.2), 5 + off(2), b.Top - rough * tear.Range(0, 5)},
			{b.X + off(2.2), -4 + off(2), b.Top - rough * tear.Range(0, 6)}, {b.X + off(1.5), -14 + chip * 0.9, nearTop}, {b.X + off(1.2), -14, nearTop - chip * 1.3}});
	}
	m.Add(Loft(rings), PropFinish::Paint, 24);
	// Dark joints, every other course moved by half a block. Only where there is wall behind them.
	const auto topAt = [&](double x)
	{
		size_t n = 0;
		while (n + 2 < count && Line[n + 1].X < x)
		{
			++n;
		}
		return std::min(Line[n].Top - std::fabs(Line[n].Lean), Line[n + 1].Top - std::fabs(Line[n + 1].Lean)) - 5.0;
	};
	for (int course = 0; course < 5 && m.Fine; ++course)
	{
		const double z = course * 22.0;
		if (course > 0 && course < 4)
		{
			m.Box(PropFinish::Soil, {-65, -14.12, z - 0.45}, {65, 14.12, z + 0.45}, 0);
		}
		for (double x = -65 + (course % 2 ? 21.7 : 43.3); x < 64; x += 43.3)
		{
			const double top = std::min(topAt(x), z + 22.0);
			if (top > z + 4)
			{
				m.Box(PropFinish::Soil, {x - 0.4, -14.12, z}, {x + 0.4, 14.12, top}, 0);
			}
		}
	}
	// Bars stood in the hollow blocks. Whoever pulled the wall down bent each of them another way.
	m.Path(PropFinish::Rust, {{-51, 3, 86}, {-51, 3, 104}, {-49, 1, 114}, {-42, -4, 121}, {-33, -7, 122}}, 0.75, {0, 1, 0}, 5);
	m.Path(PropFinish::Rust, {{-37, -2, 96}, {-37, -2, 116}, {-38.5, -1, 136}}, 0.75, {0, 1, 0}, 5);
	m.Path(PropFinish::Rust, {{-9, 1, 84}, {-8, 1, 102}, {-4, -6, 109}, {1, -16, 106}, {3, -20, 96}}, 0.75, {0, 1, 0}, 5);
	m.Path(PropFinish::Rust, {{43, 2, 82}, {43.5, 2, 103}, {47, 6, 113}, {48, 14, 117}}, 0.75, {0, 1, 0}, 5);
	if (m.Fine)
	{
		m.Path(PropFinish::Rust, {{26, -3, 88}, {26, -3, 111}, {25, -3, 115}}, 0.75, {0, 1, 0}, 5);
	}
	// What fell off lies in heaps below the bites, and some of it stayed on top.
	struct Lump
	{
		double X, Y, Z, R;
	};
	static constexpr Lump Heap[] = {{-12, -18, 0, 11}, {8, 18, 0, 12}, {3, -17, 0, 6}, {52, -17, 0, 8}, {-19, 17, 0, 5}, {20, -16, 0, 4}, {-6, 2, 92, 7}, {11, -3, 90, 5}, {33, 3, 96, 5}};
	for (size_t n = 0; n < (m.Fine ? std::size(Heap) : size_t{2}); ++n)
	{
		const Lump& l = Heap[n];
		Solid bit = Rock(40 + n, 7, 4);
		m.Add(bit.Warp([&](const Vec3& p) { return Vec3{l.X + p.x * l.R, l.Y + p.y * l.R * 0.7, l.Z + l.R * 0.45 * (p.z + 1)}; }), PropFinish::Paint, 25);
	}
}

/** Along a floor that ends: 400 along x, the floor's surface at z = 0, its broken edge at y = 0 and the void at +y. */
inline void BrokenEdge(Maker& m)
{
	// Slabs break in long flat bites with a corner standing here and there. Both ends are alike, for the next piece.
	struct Break
	{
		double X, Out, Low; // how far the surface and the underside still reach
	};
	static constexpr Break Line[] = {{-200, 8, 13}, {-183, 10, 17}, {-176, 18, 21}, {-158, 20, 14}, {-151, 11, 9}, {-128, 5, 12}, {-101, 3, 16}, {-92, 7, 22}, {-85, 16, 24}, {-79, 15, 15}, {-70, 6, 8}, {-44, 4, 5}, {-20, 6, 11},
		{-9, 13, 20}, {13, 19, 23}, {24, 21, 17}, {30, 12, 9}, {41, 9, 13}, {68, 3, 15}, {90, 4, 7}, {97, 14, 10}, {112, 17, 19}, {133, 12, 24}, {141, 5, 18}, {166, 6, 8}, {181, 11, 10}, {200, 8, 13}};
	Random tear(51);
	std::vector<ShapeRing> rings;
	constexpr size_t count = std::size(Line);
	for (size_t n = 0; n < count; ++n)
	{
		const Break& b = Line[n];
		const bool end = n == 0 || n + 1 == count;
		if (!m.Fine && !end && n % 4 != 2)
		{
			continue;
		}
		const double rough = end ? 0.0 : 1.0;
		rings.push_back({{b.X, -5, 0.4}, {b.X, b.Out * 0.6, 0.2 - rough * tear.Range(0, 1.6)}, {b.X + rough * tear.Range(-2, 2), b.Out, -3 - rough * tear.Range(0, 6)}, {b.X + rough * tear.Range(-3, 3), (b.Out + b.Low) * 0.5 - rough * tear.Range(-2, 5), -12},
			{b.X, b.Low, -19 - rough * tear.Range(0, 3)}, {b.X, b.Low * 0.6, -26 - rough * tear.Range(0, 2)}, {b.X, -5, -25.4}});
	}
	m.Add(Loft(rings), PropFinish::Paint, 24);
	// The steel shows in the bites, in twos and threes where a mat was, each bar torn off at another length.
	static constexpr double Bars[] = {-187, -139, -127, -112, -104, -61, -52, -31, 2, 47, 62, 71, 84, 149, 158, 171};
	for (size_t n = 0; n < std::size(Bars); ++n)
	{
		const double x = Bars[n], out = tear.Range(16, 74) * (n % 5 == 0 ? 0.5 : 1.0), drop = tear.Chance(0.45) ? -tear.Range(14, 52) : tear.Range(-9, 14), aside = tear.Range(-16, 16);
		if (!m.Fine)
		{
			if (n % 5 == 2)
			{
				m.Pole(PropFinish::Rust, {x, -4, -10}, {x + aside, out, -10 + drop}, 0.9, 0.9, 5);
			}
			continue;
		}
		m.Path(PropFinish::Rust, {{x, -4, -10}, {x + aside * 0.1, out * tear.Range(0.35, 0.6), -10}, {x + aside * 0.55, out * 0.85, -10 + drop * 0.4}, {x + aside, out, -10 + drop}}, 0.8, {1, 0, 0}, 5);
	}
}

// ---------------------------------------------------------------- the houses across the street
// All of them stand on a wall at y = 0 with the street at -y, so they fit the hollows CityLayout leaves in its fronts.
// There are a thousand windows: every box counts, and nobody gets close to most of them.

/** 110 wide and 150 high from the sill up. The glass is so thin that a lit pane in front of it hides it. */
inline void HouseWindow(Maker& m)
{
	m.Box(PropFinish::Window, {-55, -0.8, 0}, {55, 0.2, 150}, 0);
	m.Box(PropFinish::Paint, {-2.5, -7, 0}, {2.5, -0.5, 150}, 0);
	m.Box(PropFinish::Paint, {-55, -7, 104}, {55, -0.5, 109}, 0);
	m.Box(PropFinish::Concrete, {-63, -27, -8}, {63, 0, 0}, 0);
	for (const double x : {-55.0, 50.0})
	{
		m.Small(PropFinish::Paint, {x, -8, 0}, {x + 5, -0.5, 150});
	}
	m.Small(PropFinish::Paint, {-50, -8, 145}, {50, -0.5, 150});
	m.Small(PropFinish::Paint, {-50, -8, 0}, {50, -0.5, 6});
}

/** Hangs down from z = 0, one high, for a window of the width above. */
inline void HouseBlind(Maker& m)
{
	m.Box(PropFinish::Paint, {-50, -3.6, -1}, {50, -2.6, 0}, 0);
}

/** The bays of a ground floor are 320 wide and 270 high. This one has the way up to the flats and a window with bars. */
inline void HouseDoor(Maker& m)
{
	m.Box(PropFinish::Concrete, {-160, -14, 0}, {-122, 0, 270}, 0);
	m.Box(PropFinish::Concrete, {-6, -14, 0}, {160, 0, 95}, 0);
	m.Box(PropFinish::Concrete, {-6, -14, 215}, {160, 0, 270}, 0);
	m.Box(PropFinish::Concrete, {-6, -14, 95}, {28, 0, 215}, 0);
	m.Box(PropFinish::Concrete, {132, -14, 95}, {160, 0, 215}, 0);
	m.Box(PropFinish::Concrete, {-122, -14, 252}, {-6, 0, 270}, 0);
	m.Box(PropFinish::Concrete, {-132, -44, 0}, {4, -14, 11}, 1.0); // the step
	m.Box(PropFinish::Paint, {-116, -4, 6}, {-12, 0, 206}, 0);
	m.Box(PropFinish::Window, {-116, -2, 212}, {-12, 0, 246}, 0);
	m.Box(PropFinish::Window, {28, -2, 95}, {132, 0, 215}, 0);
	m.Box(PropFinish::Concrete, {22, -20, 88}, {138, -12, 95}, 0);
	m.Small(PropFinish::White, {-122, -12, 0}, {-116, 0, 252});
	m.Small(PropFinish::White, {-12, -12, 0}, {-6, 0, 252});
	m.Small(PropFinish::White, {-116, -10, 206}, {-12, 0, 212});
	m.Small(PropFinish::White, {-116, -10, 246}, {-12, 0, 252});
	for (const double x : {-108.0, -60.0})
	{
		m.Small(PropFinish::Paint, {x, -7, 20}, {x + 40, -4, 88}, 1.2);
		m.Small(PropFinish::Paint, {x, -7, 100}, {x + 40, -4, 192}, 1.2);
	}
	m.Small(PropFinish::Chrome, {-26, -11, 92}, {-22, -4, 112}, 0.6);
	m.Small(PropFinish::Chrome, {6, -16, 128}, {20, -14, 164}, 0.4); // the bells
	for (int bar = 0; bar < 8; ++bar)
	{
		m.Small(PropFinish::Black, {34.0 + bar * 13, -11, 95}, {36.0 + bar * 13, -9, 215});
	}
	m.Box(PropFinish::Glow, {-72, -24, 256}, {-56, -14, 268}, 2.0);
}

/** Glass from the low wall to the sign, and a glass door on one side. A shop that is still lit has its bright pane right behind the goods. */
inline void ShopFront(Maker& m)
{
	const PropFinish metal = PropFinish::Black;
	m.Box(PropFinish::Window, {-160, -0.8, 0}, {160, 0.2, 222}, 0);
	m.Box(PropFinish::Paint, {-160, -20, 0}, {62, -4, 42}, 0.8);
	m.Box(PropFinish::Paint, {-160, -28, 222}, {160, 0, 262}, 0.8); // the board with the name
	m.Box(PropFinish::Paint, {-160, -33, 262}, {160, 0, 270}, 0);
	m.Box(metal, {-160, -18, 42}, {62, -4, 47}, 0);
	m.Box(metal, {-160, -18, 215}, {160, -4, 222}, 0);
	for (const double x : {-160.0, -52.0, 56.0, 150.0})
	{
		m.Box(metal, {x, -18, x > 0 ? 0.0 : 42.0}, {x + (x > 100 ? 10.0 : 6.0), -4, 216}, 0);
	}
	m.Box(metal, {62, -14, 0}, {150, -6, 16}, 0);
	m.Small(metal, {62, -14, 16}, {69, -6, 215});
	m.Small(metal, {143, -14, 16}, {150, -6, 215});
	m.Small(PropFinish::Chrome, {72, -19, 85}, {75, -16, 135}, 0.6);
	// Goods in the window: nothing but shapes against the light behind them.
	m.Box(PropFinish::Wood, {-154, -14, 96}, {-52, -3.5, 99}, 0);
	static constexpr double Goods[][4] = {{-146, 47, 24, 30}, {-116, 47, 18, 22}, {-92, 47, 30, 38}, {-148, 99, 14, 26}, {-128, 99, 22, 17}, {-98, 99, 12, 31}, {-80, 99, 20, 21}, {-34, 47, 34, 28}, {12, 47, 30, 44}};
	for (const auto& g : Goods)
	{
		m.Box(static_cast<int>(g[0]) % 4 == 0 ? PropFinish::Wood : PropFinish::Cloth, {g[0], -13, g[1]}, {g[0] + g[2], -4, g[1] + g[3]}, 0);
	}
	// A board with offers on the glass, and the net that hides the shop behind the goods.
	m.Box(PropFinish::Paper, {-160, -3.9, 47}, {-46, -3.4, 92}, 0);
	m.Box(PropFinish::Wood, {-46, -3.9, 47}, {56, -3.4, 110}, 0);
	m.Box(PropFinish::Cloth, {69, -5, 16}, {143, -3.4, 74}, 0);
	m.Box(PropFinish::Paper, {84, -7, 132}, {120, -5, 178}, 0);
	if (m.Fine)
	{
		m.Turn(PropFinish::Cloth, {-18, -8.5, 75}, {{0, 1.5}, {30, 2}, {32, 4.4}, {48, 3.8}, {70, 4.4}, {78, 2}, {84, 1.4}}, 8); // a dress on its stand
	}
}

/** Let down for the night. */
inline void ShopShutter(Maker& m)
{
	m.Box(PropFinish::Paint, {-160, -6, 0}, {160, 0, 222}, 0);
	m.Box(PropFinish::Paint, {-160, -26, 222}, {160, 0, 270}, 1.0);
	m.Box(PropFinish::Black, {-160, -15, 0}, {-151, 0, 222}, 0);
	m.Box(PropFinish::Black, {151, -15, 0}, {160, 0, 222}, 0);
	m.Box(PropFinish::Steel, {-151, -13, 0}, {151, -6, 9}, 0);
	for (int slat = 0; slat < 17; ++slat)
	{
		m.Small(PropFinish::Paint, {-151, -9.5, 13.0 + slat * 12.2}, {151, -6, 21.5 + slat * 12.2});
	}
}

/** Canvas over a shop window, 320 wide: its upper edge is at the wall. */
inline void Awning(Maker& m)
{
	m.Add(Bar({{-105, -45}, {0, -4}, {0, 0}, {-105, -42}}, -150, 150, 0), PropFinish::Paint);
	m.Box(PropFinish::Paint, {-150, -106.5, -62}, {150, -104.5, -42}, 0);
	for (const double x : {-140.0, 137.0})
	{
		m.Small(PropFinish::Steel, {x, -102, -47}, {x + 3, 0, -44.5});
	}
}

/** On its brackets below a window. */
inline void AirUnit(Maker& m)
{
	m.Box(PropFinish::White, {-40, -44, 8}, {40, -14, 62}, 1.6);
	m.Pole(PropFinish::Black, {-10, -44.8, 35}, {-10, -43, 35}, 21, 21, m.Fine ? 16 : 8);
	m.Small(PropFinish::Steel, {-32, -45.6, 34}, {12, -44.6, 36});
	m.Small(PropFinish::Steel, {-11, -45.6, 13}, {-9, -44.6, 57});
	m.Box(PropFinish::Black, {-32, -42, 3}, {-28, 0, 8}, 0);
	m.Box(PropFinish::Black, {28, -42, 3}, {32, 0, 8}, 0);
	m.Small(PropFinish::Black, {36, -14, 20}, {39, 0, 23});
}

/** Lies in the road, a few millimetres proud. */
inline void Manhole(Maker& m)
{
	m.Pole(PropFinish::Black, {0, 0, -1}, {0, 0, 0.5}, 39, 39, 20);
	m.Pole(PropFinish::Steel, {0, 0, -1}, {0, 0, 0.9}, 33, 33, 20);
	for (int bar = -2; bar <= 2; ++bar)
	{
		m.Small(PropFinish::Black, {-22, bar * 10.0 - 1.6, 0}, {22, bar * 10.0 + 1.6, 1.3});
	}
}

inline void Drain(Maker& m)
{
	m.Box(PropFinish::Black, {-30, -20, -1}, {30, 20, 0.5}, 0);
	for (int bar = 0; bar < 7; ++bar)
	{
		m.Small(PropFinish::Steel, {-27.0 + bar * 8, -18, 0}, {-22.0 + bar * 8, 18, 1.4});
	}
	m.Box(PropFinish::Steel, {-30, -20, -1}, {30, -17, 1.2}, 0);
	m.Box(PropFinish::Steel, {-30, 17, -1}, {30, 20, 1.2}, 0);
}

inline void LitterBin(Maker& m)
{
	m.Turn(PropFinish::Paint, {0, 0, 0}, {{0, 21}, {5, 22}, {70, 25}, {74, 27}, {80, 27}, {84, 22}}, 14);
	m.Turn(PropFinish::Black, {0, 0, 84}, {{0, 19}, {1.5, 17}}, 12);
	m.Small(PropFinish::Steel, {-9, -26, 42}, {9, -22, 60}, 0.6);
}

/** 300 long with its back at y = 0. The glass and the bright poster are boxes of their own. */
inline void BusStop(Maker& m)
{
	const PropFinish metal = PropFinish::Steel;
	m.Box(metal, {-155, -125, 232}, {155, 5, 242}, 1.5);
	for (const double x : {-150.0, -3.0, 144.0})
	{
		m.Box(metal, {x, -4, 0}, {x + 6, 2, 232}, 0.6);
	}
	m.Box(metal, {-147, -3, 26}, {147, 1, 31}, 0);
	m.Box(metal, {-147, -3, 206}, {147, 1, 211}, 0);
	// Around the poster at one end
	m.Box(metal, {140, -118, 20}, {154, -4, 34}, 0.6);
	m.Box(metal, {140, -118, 206}, {154, -4, 220}, 0.6);
	m.Box(metal, {140, -118, 0}, {154, -110, 232}, 0.6);
	m.Box(metal, {140, -12, 20}, {154, -4, 220}, 0.6);
	// The bench
	m.Box(PropFinish::Wood, {-125, -48, 42}, {90, -14, 47}, 0.8);
	for (const double x : {-105.0, 65.0})
	{
		m.Box(metal, {x, -42, 0}, {x + 5, -20, 42}, 0);
	}
}

// ---------------------------------------------------------------- bus, van and lorry
// Large things made of several models, so that each stays light. They stand on the road with the nose to +x; the boxes
// they fill are in BuildLastStretch and LightTheLastPost. Where a box stops a bullet the model is sheet metal or black
// glass, where nothing but glass stands in the way it is clear.

/** One height of a front or rear: how far it reaches out and half its width. */
struct HullLevel
{
	double Z, X, Half;
};

/** A front (Way 1) or rear (-1) with rounded corners. Its running number across goes from -1 to 1 over the flat face,
 *  to 2 around the corner and to 3 back along the side; the other number is the height. */
struct Hull
{
	std::vector<HullLevel> Levels;
	double Way, Radius, Bow, Back;
	bool Fine = true;

	static constexpr double Many[] = {-3, -2, -1.67, -1.33, -1, 0, 1, 1.33, 1.67, 2, 3}, Few[] = {-3, -2, -1.2, 1.2, 2, 3};

	/** Straight between the columns of the mesh, or what lies on it would sink in. */
	Vec3 operator()(double across, double z) const
	{
		const double* columns = Fine ? Many : Few;
		const size_t count = Fine ? std::size(Many) : std::size(Few);
		size_t i = 0;
		while (i + 2 < count && columns[i + 1] < across)
		{
			++i;
		}
		const double t = Ramp(across, columns[i], columns[i + 1]);
		return Round(columns[i], z) * (1.0 - t) + Round(columns[i + 1], z) * t;
	}
	Vec3 Round(double across, double z) const
	{
		size_t i = 0;
		while (i + 2 < Levels.size() && Levels[i + 1].Z < z)
		{
			++i;
		}
		const double t = (z - Levels[i].Z) / (Levels[i + 1].Z - Levels[i].Z), x = Lerp(Levels[i].X, Levels[i + 1].X, t), half = Lerp(Levels[i].Half, Levels[i + 1].Half, t);
		const double a = std::fabs(across), turn = Clamp(a - 1.0, 0.0, 1.0) * Pi * 0.5, flat = Clamp(a, 0.0, 1.0), corner = x - Bow - Radius;
		double out = x - Bow * flat * flat - Radius * (1.0 - std::cos(turn));
		out = a > 2.0 ? Lerp(corner, std::min(Back, corner - 2.0), a - 2.0) : out;
		return {Way * out, std::copysign(flat * (half - Radius) + Radius * std::sin(turn), across), z};
	}
	ShapeRing Row(double z) const
	{
		ShapeRing row;
		for (size_t n = 0; n < (Fine ? std::size(Many) : std::size(Few)); ++n)
		{
			row.push_back(Round(Fine ? Many[n] : Few[n], z));
		}
		return row;
	}
	/** The part between these heights as a solid, flat at its back. */
	Solid Mass(const std::vector<double>& heights) const
	{
		std::vector<ShapeRing> rows;
		for (const double z : heights)
		{
			rows.push_back(Row(z));
		}
		return Loft(rows);
	}
	/** A sheet that lies on it: lamps, grilles, windows and the black around them. */
	Solid Sheet(double from, double to, double low, double high, double out, double thick) const
	{
		std::vector<double> columns = {from}, rows = {low};
		for (size_t n = 0; n < (Fine ? std::size(Many) : std::size(Few)); ++n)
		{
			const double column = Fine ? Many[n] : Few[n];
			if (column > from + 0.02 && column < to - 0.02)
			{
				columns.push_back(column);
			}
		}
		for (const HullLevel& level : Levels)
		{
			if (Fine && level.Z > low + 0.5 && level.Z < high - 0.5)
			{
				rows.push_back(level.Z);
			}
		}
		columns.push_back(to);
		rows.push_back(high);
		out += Fine ? 0.0 : 1.2; // the far mesh has fewer rows to lie on
		std::vector<ShapeRing> outer, inner;
		for (const double z : rows)
		{
			ShapeRing o, i;
			for (const double column : columns)
			{
				const Vec3 p = (*this)(column, z);
				const double turn = Clamp(std::fabs(column) - 1.0, 0.0, 1.0) * Pi * 0.5; // straight out of the corner
				const Vec3 away{Way * std::cos(turn), std::copysign(std::sin(turn), column), 0};
				o.push_back(p + away * out);
				i.push_back(p + away * (out - thick));
			}
			outer.push_back(o);
			inner.push_back(i);
		}
		return Skin(outer, inner);
	}
};

/** One place along a side wall: the wall stands between these heights there. */
struct WallStation
{
	double X, Low, High;
};

/** A side wall between two ends with round openings for the wheels. The caller lowers its upper edge where a door is. */
inline std::vector<WallStation> WallAlong(double from, double to, double low, double high, const std::vector<double>& axles, double wheel, double arch, bool fine)
{
	std::vector<WallStation> way = {{from, low, high}};
	const int steps = fine ? 10 : 4;
	for (const double axle : axles)
	{
		const double foot = std::sqrt(std::max(arch * arch - (wheel - low) * (wheel - low), 1.0));
		way.push_back({axle - foot - 0.3, low, high});
		for (int n = 0; n <= steps; ++n)
		{
			const double x = -foot * std::cos(Pi * n / steps);
			way.push_back({axle + x, wheel + std::sqrt(std::max(arch * arch - x * x, 0.0)), high});
		}
		way.push_back({axle + foot + 0.3, low, high});
	}
	way.push_back({to, low, high});
	return way;
}

/** The sheet itself on the right side: y by height gives it its belly. */
template <typename Belly>
Solid Wall(const std::vector<WallStation>& way, const Belly& belly, int rows, double thick)
{
	std::vector<ShapeRing> rings;
	for (const WallStation& s : way)
	{
		ShapeRing ring;
		for (int n = 0; n < 2 * rows + 2; ++n)
		{
			const bool out = n <= rows;
			const double z = Lerp(s.Low, std::max(s.High, s.Low + 0.8), static_cast<double>(out ? n : 2 * rows + 1 - n) / rows);
			ring.push_back({s.X, belly(z) - (out ? 0.0 : thick), z});
		}
		rings.push_back(ring);
	}
	return Loft(rings);
}

/** The rim of a wheel arch: a round lip of black plastic, which hides that the opening has corners. */
inline void ArchLip(Maker& m, double axle, double wheel, double arch, double y, double wide = 3.0, double from = 0.04)
{
	std::vector<ShapeRing> lip;
	const int steps = m.Fine ? 9 : 5;
	for (int n = 0; n <= steps; ++n)
	{
		const double a = Pi * (from + (1.0 - 2.0 * from) * n / steps), c = -std::cos(a), d = std::sin(a);
		const auto at = [&](double r, double out) { return Vec3{axle + c * r, y + out, wheel + d * r}; };
		lip.push_back({at(arch - 0.8, -8), at(arch - 0.8, 1.0), at(arch + wide * 0.6, 1.0), at(arch + wide, -1.5)});
	}
	m.Pair(Loft(lip), PropFinish::Black, 50);
}

/** The dark box a wheel turns in, open to the outside and below. */
inline void WheelWell(Maker& m, double axle, double arch, double low, double top, double inner, double outer)
{
	for (const auto& [lo, hi] : {std::pair<Vec3, Vec3>{{axle - arch, inner - 2, low}, {axle + arch, inner, top}}, {{axle - arch, inner, top - 2}, {axle + arch, outer, top}},
		{{axle - arch - 2, inner, low}, {axle - arch, outer, top}}, {{axle + arch, inner, low}, {axle + arch + 2, outer, top}}})
	{
		m.Pair(SharpBox(lo, hi), PropFinish::Black);
	}
}

/** The wheel of a bus or a lorry, 92 high: its middle at the origin, the outer face at y = 0 looks towards +y. */
inline void HeavyWheel(Maker& m)
{
	const auto place = [](Solid solid) { return solid.Warp([](const Vec3& p) { return Vec3{p.y, p.x, p.z}; }); };
	const int around = m.Fine ? 22 : 10;
	if (!m.Fine)
	{
		m.Add(place(Lathe({{-30, 44}, {-28, 46}, {-3, 46}, {0, 40}, {-1.5, 28}}, around)), PropFinish::Black);
		m.Add(place(Lathe({{-8, 27}, {-1, 27}, {-1, 24}, {-6, 12}, {1, 11}}, around)), PropFinish::Steel);
		return;
	}
	m.Add(place(Lathe({{-30, 41}, {-28, 46}, {-4, 46}, {-1.4, 44}, {0, 39}, {-0.4, 33}, {-2, 28.4}, {-14, 27}}, around)), PropFinish::Black, 40);
	for (const double x : {-10.0, -16.0, -22.0}) // grooves around the tread
	{
		m.Add(place(Lathe({{x - 0.8, 46.05}, {x + 0.8, 46.05}, {x + 0.8, 45}, {x - 0.8, 45}}, around, true)), PropFinish::Black);
	}
	// A dished steel rim with its ring, a hub that stands out and ten nuts.
	m.Add(place(Lathe({{-13, 28.5}, {-0.6, 28.8}, {-0.6, 26.4}, {-7, 24.5}, {-9.5, 17}, {-5, 13.5}, {-5, 8.5}, {1.2, 7.8}, {2.6, 5}}, around)), PropFinish::Steel, 40);
	for (int n = 0; n < 10; ++n)
	{
		const double a = n * Pi / 5.0;
		m.Add(place(Rod(-6, -3.2, 1.35, 0, 6).Move({0, 11.2 * std::cos(a), 11.2 * std::sin(a)})), PropFinish::Chrome);
		if (n % 2 == 0)
		{
			m.Add(place(Rod(-10.5, -7.5, 2.6, 0, 7).Move({0, 21 * std::cos(a + 0.3), 21 * std::sin(a + 0.3)})), PropFinish::Black);
		}
	}
}

constexpr double BusRear = -400.0, BusFore = 380.0, BusWheel = 46.0, BusArch = 53.0;

inline Hull BusEnd(double way, bool fine)
{
	return {{{34, 552, 114}, {44, 557.5, 117}, {70, 560, 118}, {120, 560, 118}, {236, way > 0 ? 552.0 : 556.0, 117.4}}, way, 26, way > 0 ? 6.0 : 3.0, 528, fine};
}
/** Above the windows it goes on straight and then turns over into the roof. */
inline Hull BusBrow(double way, bool fine)
{
	const double x = way > 0 ? 552.0 : 556.0;
	return {{{236, x, 117.8}, {266, x - 1, 117.6}, {282, x - 4, 114.5}, {292, x - 10, 108}, {298, x - 20, 97}, {301, x - 42, 74}}, way, 26, way > 0 ? 6.0 : 3.0, 0, fine};
}

/** Skirts with wheel arches, front and rear below the windows, the roof with its round edge, and the floor inside. */
inline void BusBody(Maker& m)
{
	const auto belly = [](double z) { return z < 44 ? Lerp(114.0, 117.0, (z - 34) / 10.0) : z < 70 ? Lerp(117.0, 118.0, (z - 44) / 26.0) : 118.0; };
	m.Pair(Wall(WallAlong(-528, 528, 34, 120, {BusRear, BusFore}, BusWheel, BusArch, m.Fine), belly, m.Fine ? 3 : 1, 5), PropFinish::Paint, 40);
	for (const double way : {1.0, -1.0})
	{
		m.Add(BusEnd(way, m.Fine).Mass(m.Fine ? std::vector<double>{34, 44, 70, 120} : std::vector<double>{34, 60, 120}), PropFinish::Paint, 40);
	}
	std::vector<ShapeRing> roof;
	for (const double z : m.Fine ? std::vector<double>{236, 266, 275, 282, 288, 292, 298, 301} : std::vector<double>{236, 268, 292, 301})
	{
		ShapeRing front = BusBrow(1, m.Fine).Row(z), rear = BusBrow(-1, m.Fine).Row(z), ring(front.begin() + 1, front.end() - 1);
		ring.insert(ring.end(), rear.rbegin() + 1, rear.rend() - 1);
		roof.push_back(ring);
	}
	m.Add(Loft(roof), PropFinish::White, 40);
	// A cooler on the roof and a thin line around it in the colour of the skirts.
	m.Box(PropFinish::Steel, {-330, -66, 299}, {-120, 66, 311}, 3.0);
	m.Pair(SharpBox({-528, 117, 262}, {528, 118.6, 266}), PropFinish::Paint);
	m.Add(BusBrow(-1, m.Fine).Sheet(-2, 2, 262, 266, 0.8, 1.5), PropFinish::Paint);
	// The floor is low, as in every city bus, and the wheels stand in boxes that reach up into the room.
	for (const auto& part : {std::array<double, 3>{-528, BusRear - BusArch, 113}, {BusRear - BusArch, BusRear + BusArch, 62}, {BusRear + BusArch, BusFore - BusArch, 113}, {BusFore - BusArch, BusFore + BusArch, 62}, {BusFore + BusArch, 528, 113}})
	{
		m.Box(PropFinish::Steel, {part[0], -part[2], 28}, {part[1], part[2], 35}, 0);
	}
	for (const double axle : {BusRear, BusFore})
	{
		WheelWell(m, axle, BusArch, 28, 102, 62, 113);
	}
}

/** One window of the side, 185 wide: a black surround with round corners, a sash above it and the pillar at each end. */
inline void BusBay(Maker& m)
{
	const double wide = 92.5, y = 118.4;
	const auto ring = [&](double inset, double low, double high, double r, double at)
	{
		ShapeRing out;
		for (int corner = 0; corner < 4; ++corner)
		{
			const double sx = corner == 0 || corner == 3 ? 1 : -1, sz = corner < 2 ? 1 : -1, x = wide - inset, z = sz > 0 ? high : low;
			const Vec3 a{sx * x, at, z - sz * r}, b{sx * (x - r * 0.29), at, z - sz * r * 0.29}, c{sx * (x - r), at, z};
			for (const Vec3& p : corner % 2 == 0 ? std::array<Vec3, 3>{a, b, c} : std::array<Vec3, 3>{c, b, a})
			{
				out.push_back(p);
			}
		}
		return out;
	};
	if (m.Fine)
	{
		m.Add(Loft({ring(0, 117, 238, 0.6, y - 5), ring(0, 117, 238, 0.6, y), ring(5.0, 125, 230, 9, y + 0.3), ring(6.0, 126, 229, 9, y - 5)}, true), PropFinish::Black, 40);
	}
	else
	{
		m.Box(PropFinish::Black, {-wide, y - 5, 119}, {-wide + 6, y, 238}, 0);
		m.Box(PropFinish::Black, {wide - 6, y - 5, 119}, {wide, y, 238}, 0);
		m.Box(PropFinish::Black, {-wide, y - 5, 230}, {wide, y, 238}, 0);
	}
	m.Box(PropFinish::Black, {-86, y - 3, 197}, {86, y, 199.5}, 0);
	m.Small(PropFinish::Black, {-1, y - 3, 199}, {1, y - 0.5, 229});
	m.Small(PropFinish::Black, {-8, y - 4.5, 195.5}, {8, y - 2.5, 198});
	m.Box(PropFinish::Black, {-wide - 0.35, y - 1, 46}, {-wide + 0.35, y + 0.1, 119}, 0); // the joint between two sheets below
}

/** Two seats side by side against the right wall, looking to +x. Their backs end where the box does
 *  that stops a bullet. The paint is that of the grips on them. */
inline void BusSeats(Maker& m)
{
	for (const double y : {48.0, 91.0})
	{
		Solid back = m.Fine ? m.Cushion({-24, y - 20, 76}, {-17, y + 20, 125}, 4.5, 12, 5) : SharpBox({-24, y - 20, 76}, {-17, y + 20, 125});
		m.Add(back.Warp([](const Vec3& p) { return Vec3{p.x - 0.14 * (p.z - 76), p.y, p.z}; }), PropFinish::Cloth, 70);
		m.Add(m.Fine ? m.Cushion({-22, y - 20, 72}, {24, y + 20, 80}, 4.5, 12, 4) : SharpBox({-22, y - 20, 72}, {24, y + 20, 80}), PropFinish::Cloth, 70);
		m.Small(PropFinish::Black, {-26, y - 18, 66}, {22, y + 18, 73});
		m.Small(PropFinish::Paint, {-33, y - 8, 122.5}, {-29.5, y + 8, 124.5}); // the yellow grip on the back
	}
	m.Box(PropFinish::Steel, {-6, 54, 35}, {4, 84, 67}, 0);
}

/** A door of two leaves, 166 wide, on the right side. Black glass below, where the body of the bus stops a bullet. */
inline void BusDoor(Maker& m)
{
	const double y = 116.5;
	m.Box(PropFinish::Black, {-83, y, 37}, {83, y + 2.6, 122}, 0);
	for (const double side : {-1.0, 1.0})
	{
		const double a = side > 0 ? 2.0 : -81.0, b = a + 79.0;
		m.Box(PropFinish::Window, {a + 5, y + 2, 46}, {b - 5, y + 3.1, 118}, 0);
		// A frame of its own for each leaf up to the lintel.
		for (const double x : {a, b - 4.5})
		{
			m.Box(PropFinish::Black, {x, y, 38}, {x + 4.5, y + 4, 234}, 1.0);
		}
		m.Box(PropFinish::Black, {a, y, 38}, {b, y + 4, 45}, 0);
		m.Box(PropFinish::Black, {a, y, 228}, {b, y + 4, 235}, 0);
		if (m.Fine)
		{
			const double x = side > 0 ? 11.0 : -11.0;
			m.Path(PropFinish::Chrome, {{x, y + 1, 88}, {x, y - 5, 92}, {x, y - 5, 150}, {x, y + 1, 154}}, 1.3, {1, 0, 0}, 5);
			m.Small(PropFinish::RedLamp, {a + 32, y + 3, 124}, {a + 47, y + 4.4, 126});
		}
	}
	m.Small(PropFinish::Steel, {-83, y - 2, 33}, {83, y + 5, 37}); // the step
	m.Small(PropFinish::GreenGlow, {-4, y + 3.8, 238.5}, {4, y + 5, 240.5});
}

/** What makes the two ends of it: pillars, lamps, the display, grille, mirrors, wipers and the driver's place. */
inline void BusTrim(Maker& m)
{
	const PropFinish black = PropFinish::Black;
	for (const double axle : {BusRear, BusFore})
	{
		ArchLip(m, axle, BusWheel, BusArch, 118.2);
	}
	const Hull front = BusEnd(1, m.Fine), rear = BusEnd(-1, m.Fine);
	// Pillars around the corners, and the black field the windscreen and the rear window lie in.
	m.Pair(front.Sheet(1.35, 3, 119, 237, 0.5, 4), black, 60);
	m.Pair(rear.Sheet(0.93, 3, 119, 237, 0.5, 4), black, 60);
	m.Add(rear.Sheet(-0.95, 0.95, 119, 128, 0.5, 4), black);
	m.Add(front.Sheet(-1.35, 1.35, 116, 124, 0.6, 4), black, 60);
	m.Pair(SharpBox({-528, 117.5, 114}, {528, 119.2, 118.5}), black); // the rail all windows stand on
	// Lamps: twin eyes in a dark field, a tower of round red ones behind.
	m.Pair(front.Sheet(0.72, 1.7, 56, 82, 0.5, 3), black, 60);
	m.Add(rear.Sheet(-0.7, 0.7, 52, 88, 0.6, 3), black);
	for (const double side : {-1.0, 1.0})
	{
		for (const double y : {70.0, 88.0})
		{
			const double x = front(y / 92.0, 70).x;
			m.Add(Rod(-2, 1.4, 7.6, 0, m.Round(12)).Move({x, side * y, 70}), PropFinish::Glow);
			if (m.Fine)
			{
				m.Add(Lathe({{0, 9.2}, {2, 9.2}, {2, 7.4}, {0, 7.4}}, 12, true).Move({x, side * y, 70}), PropFinish::Chrome);
			}
		}
		for (const double z : {66.0, 84.0, 102.0})
		{
			m.Add(Rod(-1.8, 3, 7.4, 0, m.Round(12)).Move({rear(0.95, z).x, side * 92, z}), z == 66.0 ? PropFinish::Dish : PropFinish::RedLamp);
		}
	}
}

/** The display over the windscreen, the number at the rear, plates, bumpers and louvres. */
inline void BusSign(Maker& m)
{
	const PropFinish black = PropFinish::Black;
	const Hull front = BusEnd(1, m.Fine), rear = BusEnd(-1, m.Fine);
	m.Add(front.Sheet(-2, 2, 36, 47, 0.8, 3), black, 60);
	m.Add(rear.Sheet(-2, 2, 36, 47, 0.8, 3), black, 60);
	const Hull brow = BusBrow(1, m.Fine), brim = BusBrow(-1, m.Fine);
	m.Add(brow.Sheet(-1.6, 1.6, 236, 270, 0.5, 2), PropFinish::Black, 60);
	m.Add(brim.Sheet(-0.98, -0.55, 240, 263, 0.9, 2), PropFinish::Black, 60);
	// The number and where it goes. Strokes of light, 3 across and 5 high to a letter.
	static constexpr int Shapes[] = {0b111100111001111, 0b111101101101111, 0, 0b111100100100111, 0b010010010010010, 0b111010010010010, 0b101101010010010}; // "50 CITY"
	const auto write = [&](const Hull& at, double way, double left, double dot, double foot, size_t letters)
	{
		for (size_t n = 0; n < letters; ++n)
		{
			for (int row = 0; row < 5; ++row)
			{
				for (int from = 0; from < 3; ++from)
				{
					const auto on = [&](int k) { return k >= 0 && k < 3 && (Shapes[n] >> (14 - row * 3 - k) & 1) != 0; };
					if (!on(from) || on(from - 1))
					{
						continue;
					}
					const int to = on(from + 1) ? (on(from + 2) ? 3 : 2) : from + 1;
					const double y0 = way * (left - (static_cast<double>(n) * 4.2 + from) * dot), y1 = way * (left - (static_cast<double>(n) * 4.2 + to) * dot + 0.5), z = foot + (4 - row) * dot;
					const double x = at((y0 + y1) / 184.0, z + dot * 0.5).x;
					m.Add(SharpBox({x - 1.5, std::min(y0, y1), z + 0.25}, {x + 1.5, std::max(y0, y1), z + dot - 0.25}), PropFinish::Glow);
				}
			}
		}
	};
	if (!m.Fine)
	{
		m.Add(brow.Sheet(-0.6, 0.72, 246, 260, 0.9, 1), PropFinish::Glow);
		return;
	}
	write(brow, 1, 60, 4.3, 243, 7);
	write(brim, -1, 88, 3.6, 244, 2);
	// The engine breathes through louvres, the front has a thin mouth and a plate.
	for (int n = 0; n < 6; ++n)
	{
		m.Add(rear.Sheet(-0.66, 0.66, 55.0 + n * 5.2, 57.2 + n * 5.2, 1.8, 1.8), PropFinish::Steel);
	}
	m.Add(front.Sheet(-0.6, 0.6, 62, 65, 0.6, 2), black);
	m.Add(front.Sheet(-0.6, 0.6, 69, 72, 0.6, 2), black);
	m.Add(SharpBox({558, -26, 48}, {561.6, 26, 59}), PropFinish::White);
	m.Add(SharpBox({-561.6, -26, 98}, {-558, 26, 109}), PropFinish::White);
	for (const double y : {-16.0, -5.0, 6.0, 17.0})
	{
		m.Add(SharpBox({561, y - 3.6, 50.6}, {561.9, y + 3.6, 56.4}), black);
		m.Add(SharpBox({-561.9, y - 3.6, 100.6}, {-561, y + 3.6, 106.4}), black);
	}
}

/** Mirrors and wipers, the driver's place, and what one holds on to inside. */
inline void BusCab(Maker& m)
{
	const PropFinish black = PropFinish::Black;
	const Hull front = BusEnd(1, m.Fine);
	// Mirrors hang from the brow like ears.
	for (const double side : {-1.0, 1.0})
	{
		m.Path(black, {{536, side * 112, 246}, {562, side * 124, 244}, {568, side * 128, 226}}, 2.0, {0, 0, 1}, 6);
		m.Box(black, {562, side * 128 - 9, 180}, {570, side * 128 + 9, 224}, 3.0);
		m.Pole(black, {front(side * 0.2, 126).x + 1.5, side * 16, 126}, {front(side * 0.7, 172).x + 1.5, side * 66, 166}, 0.9, 0.6, 5);
		// Rails under the ceiling to hold on to.
		m.Pole(PropFinish::Chrome, {-500, side * 27, 212}, {470, side * 27, 212}, 1.6, 1.6, 6);
	}
	// The driver sits on the left.
	m.Box(black, {500, -108, 88}, {532, 108, 116}, 2.0);
	m.Add(Lathe({{-1.3, 21}, {0, 22.4}, {1.3, 21}, {0, 19.6}}, 14, true).Pitch(55).Move({490, -62, 112}), black, 80);
	m.Soft(PropFinish::Cloth, {438, -86, 66}, {448, -40, 126});
	m.Box(PropFinish::Steel, {425, -112, 35}, {430, -34, 118}, 0);
	for (const double x : {-416.0, -230.0, -46.0, 50.0, 230.0, 424.0})
	{
		m.Pole(PropFinish::Chrome, {x, x < 100 && x > -100 ? 60.0 : 27.0, 35}, {x, x < 100 && x > -100 ? 60.0 : 27.0, 236}, 1.7, 1.7, 8);
	}
}

/** All panes of the bus as clear sheets; they go together when one is hit, as the box they stand for does. */
inline void BusWindows(Maker& m)
{
	m.Add(BusEnd(1, m.Fine).Sheet(-1.36, 1.36, 123, 236, 0, 0.8), PropFinish::Glass, 60);
	m.Add(BusEnd(-1, m.Fine).Sheet(-0.95, 0.95, 127, 236, 0, 0.8), PropFinish::Glass, 60);
	m.Pair(SharpBox({-530, 115.4, 121}, {530, 116.2, 236}), PropFinish::Glass);
}

constexpr double VanWheel = 33.0, VanArch = 36.0;

inline Hull VanNose(bool fine)
{
	return {{{32, 226, 92}, {44, 234, 95.5}, {64, 236.5, 97.6}, {84, 234.5, 97.8}, {97, 228, 97.2}, {105, 215, 95.8}, {111, 199, 93}, {115, 186, 89}}, 1, 20, 6, 192, fine};
}
inline double VanBelly(double z) { return z < 44 ? Lerp(93.0, 97.0, (z - 30) / 14.0) : z < 110 ? Lerp(97.0, 98.0, (z - 44) / 66.0) : 98.0 - 5.4 * std::pow((z - 110) / 95.0, 2.0); }

/** The sheet metal: right side whole, left side with the opening, roof, nose, bulkhead and rear doors. The walls of the
 *  hold are as light as the outside, for whoever stands before the open door has to stand out. */
inline void VanBody(Maker& m)
{
	const PropFinish paint = PropFinish::Paint;
	const auto wall = [&](bool open)
	{
		std::vector<WallStation> way;
		for (const WallStation& s : WallAlong(-238, 194, 32, 205, {-150, 150}, VanWheel, VanArch, m.Fine))
		{
			const auto at = [&](double x) // steps in the upper edge need two stations, one on each side
			{
				if (!way.empty() && way.back().X < x - 0.4 && s.X > x + 0.4)
				{
					const WallStation& w = way.back();
					const double axle = x < 0 ? -150.0 : 150.0, off = std::fabs(x - axle), low = off < VanArch ? VanWheel + std::sqrt(VanArch * VanArch - off * off) : w.Low;
					way.push_back({x - 0.15, low, w.High});
					way.push_back({x + 0.15, low, w.High});
				}
			};
			at(-130);
			at(50);
			at(130);
			way.push_back(s);
		}
		for (WallStation& s : way)
		{
			s.High = s.X > 130 ? 111 : open && s.X > -130 && s.X < 50 ? 62 : 205;
		}
		return Wall(way, VanBelly, m.Fine ? 5 : 2, 4);
	};
	m.Add(wall(false), paint, 40);
	m.Add(wall(true).Mirror(), paint, 40);
	// The roof turns down over the walls and falls towards the windscreen.
	const Outline half = m.Fine ? Outline{{0, 215.5}, {88, 215.5}, {88.8, 203}, {93.4, 203}, {92, 212}, {88.5, 221}, {81, 227.5}, {66, 231}, {0, 233.5}} : Outline{{0, 215.5}, {88, 215.5}, {88.8, 203}, {93.4, 203}, {87, 223}, {66, 231}, {0, 233.5}};
	std::vector<ShapeRing> roof;
	for (const Corner& at : m.Fine ? std::vector<Corner>{{-240, 4}, {-236, 0}, {-60, 0}, {112, 0}, {126, 2.5}, {137, 9}, {143, 17}} : std::vector<Corner>{{-240, 2}, {112, 0}, {130, 6}, {143, 17}})
	{
		ShapeRing ring;
		for (const Corner& c : Symmetric(half))
		{
			ring.push_back({at.u, c.u * (1.0 - at.v * 0.003), c.v > 215.6 ? std::max(c.v - at.v, 215.5 + (c.v - 215.5) * 0.05) : c.v});
		}
		roof.push_back(ring);
	}
	m.Add(Loft(roof), paint, 40);
	m.Add(VanNose(m.Fine).Mass(m.Fine ? std::vector<double>{32, 44, 64, 84, 97, 105, 111, 115} : std::vector<double>{32, 64, 97, 115}), paint, 40);
	m.Pair(Wire({{190, 90, 109}, {166, 88.6, 160}, {139, 84, 212}}, {4.2, 3.6, 3.6}, {0, 1, 0}, m.Round(7)), paint, 60);
	m.Box(paint, {124, -93, 40}, {130, 93, 216}, 0);
	m.Box(paint, {-240, -94, 34}, {-235, 94, 216.5}, 0);
	m.Box(PropFinish::Wood, {-235, -94, 56}, {124, 94, 62}, 0);
	m.Box(PropFinish::Black, {-232, -60, 28}, {205, 60, 56}, 0);
	for (const double axle : {-150.0, 150.0})
	{
		m.Pair(SharpBox({axle - VanArch, 58, 70}, {axle + VanArch, 93.6, 73}), axle < 0 ? paint : PropFinish::Black);
	}
}

/** The door that is slid back, lamps, bumpers, rails, the rear doors' windows and what shows of the cab. */
inline void VanTrim(Maker& m)
{
	const PropFinish black = PropFinish::Black, paint = PropFinish::Paint;
	const Hull nose = VanNose(m.Fine);
	// The open door stands a hand's breadth off the wall, in front of the rear wheel arch.
	const auto outer = [](double z) { return VanBelly(z) + 6.4; };
	const auto plain = [](double x, double low) { return WallStation{x, low, 203}; };
	std::vector<WallStation> leaf = {plain(-232, 64)};
	for (int n = 0; n <= (m.Fine ? 6 : 2); ++n)
	{
		const double x = -36.0 + 72.0 * n / (m.Fine ? 6 : 2);
		leaf.push_back(plain(-150 + x, std::max(64.0, VanWheel + std::sqrt(std::max(39.0 * 39.0 - x * x, 0.0)))));
	}
	leaf.push_back(plain(-108, 44));
	leaf.push_back(plain(-60, 44));
	m.Add(Wall(leaf, outer, m.Fine ? 4 : 1, 3.4).Mirror(), paint, 40);
	m.Box(black, {-236, -99, 128}, {-128, -96.5, 133}, 0); // the rail it runs in
	// A red band runs along both sides and over the door: the colours of the company.
	const auto band = [&](double x0, double x1, double side, double out)
	{
		m.Add(Plate({{x0, 96}, {x1, 96}, {x1 + 6, 110}, {x0, 110}}, side > 0 ? 97 + out : -98.3 - out, side > 0 ? 98.3 + out : -97 - out, 0), PropFinish::RedLamp);
	};
	band(-236, 124, 1, 0);
	band(-230, -68, -1, 6.4);
	band(54, 124, -1, 0);
	// Bumpers, mouth and lamps.
	m.Add(nose.Sheet(-3, 3, 34, 58, 0.8, 3), black, 60);
	m.Add(nose.Sheet(-0.8, 0.8, 74, 88, 0.5, 3), black, 60);
	m.Pair(nose.Sheet(0.92, 1.95, 70, 92, 0.5, 3), black, 60);
	m.Pair(nose.Sheet(1.0, 1.55, 74, 88, 1.2, 2), PropFinish::Glow, 60);
	m.Box(black, {-245, -92, 36}, {-238, 92, 52}, 0);
	for (const double side : {-1.0, 1.0})
	{
		m.Box(PropFinish::RedLamp, {-242, side > 0 ? 82.0 : -93.5, 84}, {-237, side > 0 ? 93.5 : -82.0, 128}, 1.0);
		m.Box(PropFinish::Window, {-241, side > 0 ? 10.0 : -72.0, 142}, {-239, side > 0 ? 72.0 : -10.0, 196}, 0);
	}
	// The cab ends at the bulkhead: what stands before it is flat, and the seats lean on it.
	m.Box(black, {131, -88, 104}, {184, 88, 114}, 0);
	for (const double y : {-46.0, 46.0})
	{
		m.Add(m.Fine ? m.Cushion({130, y - 24, 100}, {142, y + 24, 164}, 4.5, 10, 5) : SharpBox({130, y - 24, 100}, {142, y + 24, 164}), PropFinish::Cloth, 70);
		m.Small(PropFinish::Cloth, {131, y - 13, 168}, {139, y + 13, 186});
	}
	// The windows of the doors go on in black glass where the bulkhead is.
	const auto sheet = [&](PropFinish finish, double x0, double x1, double low, double high, double out)
	{
		m.Pair(Wall({{x0, low, high}, {x1, low, high}}, [out](double z) { return VanBelly(z) + out; }, m.Fine ? static_cast<int>((high - low) / 34.0) + 1 : 1, 2), finish);
	};
	sheet(PropFinish::Window, 90, 128, 116, 196, m.Fine ? 0.6 : 1.6);
	sheet(black, 126, 134, 112, 206, 0.9);
	if (!m.Fine)
	{
		return;
	}
	sheet(black, 90, 186, 111, 115, 0.9);
	for (const double x : {86.0, 190.0})
	{
		sheet(black, x - 0.35, x + 0.35, 72, x < 100 ? 203 : 110, 0.3);
	}
	sheet(black, 92, 108, 101, 104.5, 2.4);
	m.Add(SharpBox({-78, -107, 118}, {-73, -103, 140}), black);
	m.Box(black, {-240.8, -0.5, 50}, {-239.5, 0.5, 212}, 0);
	m.Box(black, {-242.5, 4, 112}, {-239, 9, 134}, 0);
	for (const double z : {76.0, 190.0})
	{
		m.Pair(SharpBox({-243, 90, z - 4}, {-238, 95.5, z + 4}), black); // hinges
	}
	m.Add(SharpBox({-242, -58, 92}, {-239, -10, 103}), PropFinish::White);
	m.Add(SharpBox({234, -26, 58}, {238.4, 26, 69}), PropFinish::White);
	for (const double y : {-17.0, -6.0, 6.0, 17.0})
	{
		m.Add(SharpBox({238, y - 3.6, 60.6}, {238.8, y + 3.6, 66.4}), black);
		m.Add(SharpBox({-242.4, y * 0.95 - 37.6, 94.6}, {-241.6, y * 0.95 - 31, 100.4}), black);
	}
	for (const double z : {76.0, 80.0, 84.0})
	{
		m.Add(nose.Sheet(-0.77, 0.77, z, z + 1.2, 1.2, 1.4), PropFinish::Steel);
	}
	m.Add(Rod(-1, 1.6, 6.5, 0.5, 11).Move({234.5, 0, 81}), PropFinish::Chrome);
	for (const double way : {-1.0, 1.0})
	{
		ArchLip(m, way * 150, VanWheel, VanArch, 97.2, 3.4, 0.08);
		m.Pole(black, {187, way * 10, 116}, {168, way * 58, 146}, 0.8, 0.6, 5);
		m.Box(black, {166, way > 0 ? 97.0 : -120.0, 126}, {176, way > 0 ? 120.0 : -97.0, 160}, 3.0);
		m.Pole(black, {172, way * 88, 124}, {171, way * 100, 132}, 2.4, 2.0, 6);
	}
	m.Add(Lathe({{-1.2, 17}, {0, 18.2}, {1.2, 17}, {0, 15.8}}, 12, true).Pitch(35).Move({158, -46, 122}), black, 80);
	// Ribs in the hold, a rail to tie things to and the frame of the opening.
	for (const double x : {-190.0, -120.0, -50.0, 20.0, 90.0})
	{
		m.Add(SharpBox({x - 3, 90, 74}, {x + 3, 95, 206}).Warp([](const Vec3& p) { return Vec3{p.x, p.y - (98.0 - VanBelly(p.z)) , p.z}; }), paint);
	}
	m.Add(SharpBox({-232, 91, 118}, {122, 94.6, 123}), PropFinish::Steel);
	m.Add(SharpBox({-130.5, -98.6, 62}, {-128, -90, 206}).Warp([](const Vec3& p) { return Vec3{p.x, p.y + (98.0 - VanBelly(p.z)), p.z}; }), black);
	m.Add(SharpBox({48, -98.6, 62}, {50.5, -90, 206}).Warp([](const Vec3& p) { return Vec3{p.x, p.y + (98.0 - VanBelly(p.z)), p.z}; }), black);
	m.Add(SharpBox({-130, -98.6, 60.5}, {50, -88, 63}), black);
}

inline void VanWindows(Maker& m)
{
	std::vector<ShapeRing> outer, inner;
	for (int row = 0; row <= 2; ++row)
	{
		ShapeRing o, i;
		const int across = m.Fine ? 6 : 2;
		for (int n = 0; n <= across; ++n)
		{
			const double t = row * 0.5, y = 2.0 * n / across - 1.0;
			o.push_back({Lerp(191, 142, t) - 5.0 * y * y + 3.0 * t * (1.0 - t), y * Lerp(87, 82, t), Lerp(113, 215, t)});
			i.push_back(o.back() - Vec3{0.8, 0, 0});
		}
		outer.push_back(o);
		inner.push_back(i);
	}
	m.Add(Skin(outer, inner), PropFinish::Glass, 60);
	Solid side = Plate({{133, 113}, {187, 113}, {143, 205}, {133, 205}}, -1.4, -0.7, 0);
	m.Pair(side.Warp([](const Vec3& p) { return Vec3{p.x, Lerp(94.0, 87.5, Ramp(p.z, 113, 205)) + p.y, p.z}; }), PropFinish::Glass);
}

inline Hull CabNose(bool fine)
{
	return {{{48, 303, 104}, {60, 310, 107}, {100, 312, 108}, {130, 310.5, 108}, {204, 300, 106.5}, {224, 292, 104}, {236, 280, 98}, {243, 258, 86}}, 1, 24, 6, 139, fine};
}

/** The cab of the lorry: rounded, with its wheel arch, windscreen, steps, mirrors and lamps. No bullet goes through it,
 *  so its windows are black. */
inline void LorryCab(Maker& m)
{
	const PropFinish black = PropFinish::Black, paint = PropFinish::Paint;
	const Hull cab = CabNose(m.Fine);
	Hull chin = cab;
	chin.Back = 274;
	m.Add(cab.Mass(m.Fine ? std::vector<double>{100, 130, 204, 216, 224, 230, 236, 240, 243} : std::vector<double>{100, 204, 228, 243}), paint, 40);
	m.Add(chin.Mass(m.Fine ? std::vector<double>{48, 60, 101} : std::vector<double>{48, 101}), paint, 40);
	const auto belly = [](double z) { return z < 60 ? Lerp(104.0, 107.0, (z - 48) / 12.0) : Lerp(107.0, 108.0, (z - 60) / 41.0); };
	m.Pair(Wall(WallAlong(139, 276, 48, 104, {222}, BusWheel, 52, m.Fine), belly, m.Fine ? 2 : 1, 5), paint, 40);
	m.Box(black, {139, -70, 44}, {290, 70, 101}, 0);
	m.Add(cab.Sheet(-1.62, 1.62, 134, 208, 0.6, 3), PropFinish::Window, 60);
	m.Pair(cab.Sheet(2.05, 2.62, 138, 204, 0.6, 3), PropFinish::Window);
	m.Add(cab.Sheet(-1.0, 1.0, 84, 122, 0.5, 3), black, 60);
	m.Add(cab.Sheet(-2.2, 2.2, 49, 66, 1.0, 3), black, 60);
	m.Pair(cab.Sheet(0.62, 1.6, 68, 86, 0.6, 3), black, 60);
	m.Pair(cab.Sheet(0.68, 1.15, 71, 83, 1.3, 2), PropFinish::Glow, 60);
	for (const double side : {-1.0, 1.0})
	{
		m.Box(black, {300, side > 0 ? 112.0 : -130.0, 150}, {309, side > 0 ? 130.0 : -112.0, 200}, 2.5);
	}
	if (!m.Fine)
	{
		return;
	}
	for (int n = 0; n < 4; ++n)
	{
		m.Add(cab.Sheet(-0.95, 0.95, 88.0 + n * 8.6, 92.0 + n * 8.6, 2.0, 2.4), paint, 60);
	}
	m.Pair(cab.Sheet(1.2, 1.55, 71, 83, 1.0, 2), PropFinish::Glass, 60);
	ArchLip(m, 222, BusWheel, 52, 107.6, 4);
	for (const double a : {2.0, 2.68}) // the door
	{
		m.Pair(cab.Sheet(a, a + 0.007, 102, 226, 0.2, 1), black);
	}
	for (const double side : {-1.0, 1.0})
	{
		m.Path(black, {{292, side * 104, 206}, {303, side * 120, 208}, {304, side * 121, 144}, {294, side * 106, 142}}, 1.4, {0, 0, 1}, 5);
		m.Box(black, {188, side > 0 ? 107.0 : -111.0, 124}, {204, side > 0 ? 111.0 : -107.0, 128}, 0.8);
		m.Pole(black, {cab(side * 0.15, 136).x + 1.6, side * 12, 136}, {cab(side * 0.7, 166).x + 1.6, side * 58, 164}, 0.9, 0.6, 5);
		m.Small(PropFinish::Glow, {286, side * 60 - 6, 234}, {291, side * 60 + 6, 237});
	}
	m.Add(cab.Sheet(-1.25, 1.25, 206, 212, 5.0, 5.5), black, 60); // the visor
	m.Add(SharpBox({309, -26, 53}, {314, 26, 64}), PropFinish::White);
	for (const double y : {-17.0, -6.0, 6.0, 17.0})
	{
		m.Add(SharpBox({313.4, y - 3.6, 55.6}, {314.4, y + 3.6, 61.4}), black);
	}
	m.Pole(PropFinish::Steel, {146, -88, 100}, {146, -88, 262}, 5, 5, 8); // the exhaust, between cab and box
}

/** The box of the lorry, open at the back, on its frame. One looks into the white hold with its lamp. */
inline void Lorry(Maker& m)
{
	const PropFinish skin = PropFinish::White, dark = PropFinish::Black, steel = PropFinish::Steel;
	m.Box(PropFinish::Wood, {-306, -116, 94}, {126, 116, 100}, 0);
	m.Box(steel, {-308, -120, 88}, {130, 120, 94}, 0);
	m.Pair(SharpBox({-308, 115.4, 100}, {130, 119, 322}), skin);
	m.Box(skin, {-308, -119, 320}, {130, 119, 325}, 0);
	m.Box(skin, {125, -116, 100}, {129, 116, 321}, 0);
	m.Box(dark, {-300, -38, 62}, {270, 38, 88}, 0);
	// Rounded rails close the edges of the box, as they do on every one of them.
	for (const double side : {-1.0, 1.0})
	{
		for (const auto& [a, b, r] : {std::tuple<Vec3, Vec3, double>{{-311, side * 118, 324}, {132, side * 118, 324}, 4.0}, {{-311, side * 118, 91}, {132, side * 118, 91}, 4.0}, {{130, side * 118, 90}, {130, side * 118, 325}, 3.4}, {{-311, side * 118, 88}, {-311, side * 118, 327}, 5.0}})
		{
			m.Pole(steel, a, b, r, r, 8);
		}
		// The doors are swung right back against the sides.
		m.Box(skin, {-306, side > 0 ? 121.5 : -125.0, 98}, {-192, side > 0 ? 125.0 : -121.5, 319}, 0.6);
		m.Small(dark, {-307, side > 0 ? 121.0 : -125.6, 97}, {-304, side > 0 ? 125.6 : -121.0, 320});
		m.Small(dark, {-194, side > 0 ? 121.0 : -125.6, 97}, {-191, side > 0 ? 125.6 : -121.0, 320});
		m.Box(dark, {-316, side > 0 ? 82.0 : -114.0, 66}, {-310, side > 0 ? 114.0 : -82.0, 84}, 1.0);
		m.Box(PropFinish::RedLamp, {-317.5, side > 0 ? 94.0 : -112.0, 69}, {-315, side > 0 ? 112.0 : -94.0, 81}, 0.8);
		if (m.Fine)
		{
			m.Pole(steel, {-222, side * 127, 106}, {-222, side * 127, 312}, 1.3, 1.3, 6);
			m.Small(steel, {-226, side > 0 ? 125.0 : -129.0, 160}, {-218, side > 0 ? 129.0 : -125.0, 176}, 0.8);
			for (const double z : {120.0, 210.0, 300.0})
			{
				m.Small(steel, {-312, side > 0 ? 120.0 : -126.5, z - 5}, {-296, side > 0 ? 126.5 : -120.0, z + 5}, 0.8);
			}
			m.Small(PropFinish::Glow, {-316.8, side > 0 ? 84.0 : -92.0, 70}, {-314.5, side > 0 ? 92.0 : -84.0, 80});
			m.Small(steel, {-300, side > 0 ? 113.2 : -115.6, 150}, {122, side > 0 ? 115.6 : -113.2, 157});
			m.Small(steel, {-300, side > 0 ? 113.2 : -115.6, 226}, {122, side > 0 ? 115.6 : -113.2, 233});
			for (int n = 0; n < 6; ++n) // the ribs of the walls
			{
				m.Small(skin, {-258.0 + n * 66, side > 0 ? 112.4 : -115.6, 100}, {-254.0 + n * 66, side > 0 ? 115.6 : -112.4, 320});
			}
			m.Small(PropFinish::Glow, {-60, side > 0 ? 122.0 : -123.6, 88}, {-54, side > 0 ? 123.6 : -122.0, 91});
		}
		// Bars between the axles and behind keep cars from sliding under it.
		for (const double z : {48.0, 66.0})
		{
			m.Box(steel, {-128, side > 0 ? 106.0 : -109.0, z}, {132, side > 0 ? 109.0 : -106.0, z + 9}, 0.8);
		}
		for (const double x : {-120.0, 2.0, 124.0})
		{
			m.Small(dark, {x - 3, side > 0 ? 100.0 : -106.0, 46}, {x + 3, side > 0 ? 106.0 : -100.0, 90});
		}
		// Flaps behind the wheels
		m.Box(dark, {-243, side > 0 ? 82.0 : -114.0, 22}, {-241, side > 0 ? 114.0 : -82.0, 88}, 0);
	}
	m.Pole(steel, {-309, -118, 323}, {-309, 118, 323}, 5, 5, 8);
	m.Box(steel, {-314, -116, 86}, {-306, 116, 98}, 1.0);
	m.Box(steel, {-314, -112, 48}, {-309, 112, 60}, 1.2);
	m.Pair(m.Block({-308, 46, 50}, {-298, 54, 92}, 0), dark);
	m.Small(PropFinish::White, {-316, -26, 70}, {-313, 26, 81});
	m.Pole(dark, {-190, -80, 46}, {-190, 80, 46}, 7, 7, 8);
	for (int n = 0; n < 4; ++n)
	{
		m.Small(dark, {-316.6, -20.0 + n * 11, 72.6}, {-315.6, -13.0 + n * 11, 78.4});
	}
}

// ---------------------------------------------------------------- on the walls
// The wall is the plane y = 0, the room at +y, x to the right for whoever looks at it. Nothing reaches further than 6 cm.

/** The middle at the origin, as all that hangs at eye height. One rocker, slightly pressed. */
inline void WallSwitch(Maker& m)
{
	m.Box(PropFinish::Dish, {-4.2, 0, -4.2}, {4.2, 0.55, 4.2}, 0.25);
	m.Small(PropFinish::Black, {-2.9, 0.4, -2.9}, {2.9, 0.6, 2.9});
	m.Add(Plate({{-2.7, -2.7}, {2.7, -2.7}, {2.7, 2.7}, {-2.7, 2.7}}, 0.5, 0.9, m.Fine ? 0.2 : 0.0), PropFinish::White);
}
inline void WallSocket(Maker& m)
{
	m.Box(PropFinish::Dish, {-7.8, 0, -4.2}, {7.8, 0.6, 4.2}, 0.25);
	for (const double x : {-3.7, 3.7})
	{
		const auto disc = [&](double r, double y0, double y1, int around) { return Lathe({{y0, r}, {y1, r}}, m.Round(around)).Warp([x](const Vec3& p) { return Vec3{x - p.y, p.x, p.z}; }); };
		m.Add(disc(2.9, 0.5, 0.95, 14), PropFinish::Dish);
		if (m.Fine)
		{
			m.Add(disc(2.2, 0.8, 1.0, 12), PropFinish::Cloth);
			for (const double hole : {-0.95, 0.95})
			{
				m.Box(PropFinish::Black, {x + hole - 0.3, 0.9, -0.3}, {x + hole + 0.3, 1.05, 0.3}, 0);
			}
		}
	}
}
/** The only thing on the walls that shines by itself, two by one centimetres of it. */
inline void Thermostat(Maker& m)
{
	m.Box(PropFinish::Dish, {-4.4, 0, -5.4}, {4.4, 2.2, 5.4}, 0.6);
	m.Box(PropFinish::Black, {-3, 2, 0.4}, {3, 2.35, 3.8}, 0);
	m.Box(PropFinish::GreenGlow, {-1.1, 2.2, 1.6}, {1.1, 2.45, 2.6}, 0);
	m.Small(PropFinish::Steel, {-2.6, 2, -3.4}, {-0.6, 2.5, -2.2}, 0.1);
	m.Small(PropFinish::Steel, {0.6, 2, -3.4}, {2.6, 2.5, -2.2}, 0.1);
}

/** Four mitred strips around a sheet. The middle is the origin. */
inline void PictureFrame(Maker& m, double w, double h, double strip, double thick)
{
	const auto side = [&](double ax, double az, double bx, double bz) // the outer corners of one strip
	{
		const auto in = [strip](double v) { return v - std::copysign(strip, v); };
		m.Add(Plate({{ax, az}, {bx, bz}, {in(bx), in(bz)}, {in(ax), in(az)}}, 0, thick, m.Fine ? 0.4 : 0.0), PropFinish::Paint);
	};
	side(-w, -h, w, -h);
	side(w, -h, w, h);
	side(w, h, -w, h);
	side(-w, h, -w, -h);
}
/** Flat colours over each other, the way a print is made. */
inline void Print(Maker& m, PropFinish finish, const Outline& shape, double layer) { m.Add(Plate(shape, layer - 0.12, layer, 0), finish); }
inline Outline Oval(double x, double z, double rx, double rz, int around)
{
	Outline out;
	for (int n = 0; n < around; ++n)
	{
		out.push_back({x + rx * std::cos(2.0 * Pi * n / around), z + rz * std::sin(2.0 * Pi * n / around)});
	}
	return out;
}

/** 70 by 50: hills behind a lake, under a pale sun. */
inline void Landscape(Maker& m)
{
	PictureFrame(m, 35, 25, 2.2, 2.4);
	m.Box(PropFinish::Paper, {-33, 0, -23}, {33, 0.9, 23}, 0);
	const double w = 28, h = 18;
	Print(m, PropFinish::Concrete, {{-w, -h}, {w, -h}, {w, h}, {-w, h}}, 1.05);
	Print(m, PropFinish::Dish, Oval(11, 9, 3, 3, m.Round(14)), 1.17);
	const auto ridge = [&](PropFinish finish, uint64_t seed, double foot, double height, double rough, double layer)
	{
		Random hill(seed);
		Outline shape{{-w, foot}, {w, foot}};
		const int steps = m.Fine ? 14 : 5;
		const double phase = hill.Range(0, 6);
		for (int n = steps; n >= 0; --n)
		{
			const double u = static_cast<double>(n) / steps;
			shape.push_back({-w + 2 * w * u, height + rough * (std::sin(phase + u * 5.0) + 0.45 * std::sin(phase * 2 + u * 13.0))});
		}
		Print(m, finish, shape, layer);
	};
	ridge(PropFinish::Steel, 5, -8, 4, 3.4, 1.29);
	ridge(PropFinish::Cloth, 8, -8, -2, 2.2, 1.41);
	ridge(PropFinish::Leaf, 11, -h, -11.5, 1.8, 1.53);
	for (const double x : {-19.0, -16.2, 21.0}) // trees on the near shore
	{
		if (m.Fine)
		{
			Print(m, PropFinish::Leaf, {{x - 1.6, -11}, {x + 1.6, -11}, {x + 0.2, -1.5 - x * 0.05}, {x - 0.2, -1.5 - x * 0.05}}, 1.64);
		}
	}
}

/** 70 by 50 as well: two boats before a row of houses, and a bare shore. */
inline void Seaside(Maker& m)
{
	PictureFrame(m, 35, 25, 2.2, 2.4);
	m.Box(PropFinish::Dish, {-33, 0, -23}, {33, 0.9, 23}, 0);
	Print(m, PropFinish::Paper, {{-29, -19}, {29, -19}, {29, 19}, {-29, 19}}, 1.05);
	Print(m, PropFinish::Steel, {{-29, -9}, {29, -9}, {29, 0}, {-29, 0}}, 1.17);
	Print(m, PropFinish::Wood, {{-29, -19}, {29, -19}, {29, -12}, {6, -8.4}, {-29, -10}}, 1.29);
	Random row(17);
	double x = -29;
	for (int n = 0; n < 5; ++n) // the houses, with their gables
	{
		const double w = row.Range(4, 6), h = row.Range(3.6, 6);
		Print(m, n % 2 ? PropFinish::Rust : PropFinish::Concrete, {{x, -0.4}, {x + w, -0.4}, {x + w, h}, {x + w * 0.5, h + 2.6}, {x, h}}, 1.41);
		x += w;
	}
	const auto boat = [&](double at, double foot, double size)
	{
		Print(m, PropFinish::Black, {{at - 5 * size, foot + 1.6 * size}, {at - 3.6 * size, foot}, {at + 3.8 * size, foot}, {at + 5.4 * size, foot + 2 * size}}, 1.53);
		Print(m, PropFinish::Dish, {{at + 0.4 * size, foot + 2.6 * size}, {at + 4.8 * size, foot + 3 * size}, {at + 0.4 * size, foot + 14 * size}}, 1.53);
		Print(m, PropFinish::Rust, {{at - 4 * size, foot + 3 * size}, {at - 0.2 * size, foot + 2.6 * size}, {at - 0.2 * size, foot + 12 * size}}, 1.53);
	};
	boat(13, -6.5, 1.25);
	boat(-9, -3.4, 0.6);
}

/** 30 by 40, black and white: two people and a child, from the chest up. */
inline void Portrait(Maker& m)
{
	PictureFrame(m, 15, 20, 1.3, 1.9);
	m.Box(PropFinish::Dish, {-13.8, 0, -18.8}, {13.8, 0.8, 18.8}, 0);
	Print(m, PropFinish::Concrete, {{-10, -14}, {10, -14}, {10, 14}, {-10, 14}}, 0.95);
	const auto person = [&](double x, double head, double size, PropFinish clothes, PropFinish hair, double layer)
	{
		const double foot = -14, neck = head - 3.1 * size, wide = 4.4 * size;
		Print(m, clothes, {{std::max(x - wide, -10.0), foot}, {std::min(x + wide, 10.0), foot}, {std::min(x + wide, 10.0), neck - 3.2 * size}, {x + 1.3 * size, neck - 0.4 * size}, {x - 1.3 * size, neck - 0.4 * size}, {std::max(x - wide, -10.0), neck - 3.2 * size}}, layer);
		Print(m, hair, Oval(x, head + 0.7 * size, 2.5 * size, 2.9 * size, m.Round(12)), layer + 0.1);
		if (m.Fine)
		{
			Print(m, PropFinish::Paper, {{x - 0.8 * size, neck - 1.0 * size}, {x + 0.8 * size, neck - 1.0 * size}, {x + 0.8 * size, head - 1.6 * size}, {x - 0.8 * size, head - 1.6 * size}}, layer + 0.2);
			Print(m, PropFinish::Paper, Oval(x, head - 0.4 * size, 1.9 * size, 2.4 * size, 12), layer + 0.3);
		}
	};
	person(-4.6, 5.8, 1.15, PropFinish::Cloth, PropFinish::Black, 1.08);
	person(4.4, 4.0, 1.05, PropFinish::Dish, PropFinish::Cloth, 1.14);
	person(0.2, -3.4, 0.8, PropFinish::Steel, PropFinish::Black, 1.5);
}

/** 70 by 100: a print of large quiet shapes, for halls and offices. */
inline void Abstract(Maker& m)
{
	PictureFrame(m, 35, 50, 1.6, 2.6);
	m.Box(PropFinish::Dish, {-33.6, 0, -48.6}, {33.6, 0.9, 48.6}, 0);
	Print(m, PropFinish::Paper, {{-26, -38}, {26, -38}, {26, 40}, {-26, 40}}, 1.05);
	Print(m, PropFinish::Rust, Oval(7, 15, 14, 14, m.Round(26)), 1.17);
	Print(m, PropFinish::Cloth, {{-26, -38}, {26, -38}, {26, -14}, {4, -6}, {-26, -19}}, 1.29);
	Print(m, PropFinish::Wood, {{-20, -31}, {-7, -31}, {-7, 21}, {-20, 21}}, 1.41);
	Print(m, PropFinish::Black, {{-26, 1.2}, {26, 6.2}, {26, 7}, {-26, 2}}, 1.53);
	if (m.Fine)
	{
		Print(m, PropFinish::Cloth, {{16, -43.4}, {26, -43.4}, {26, -42.6}, {16, -42.6}}, 1.0); // signed
	}
}

/** 70 by 50: a hanging bridge over a wide river at dusk. */
inline void Bridge(Maker& m)
{
	PictureFrame(m, 35, 25, 2.2, 2.4);
	m.Box(PropFinish::Dish, {-33, 0, -23}, {33, 0.9, 23}, 0);
	Print(m, PropFinish::Wood, {{-29, -7}, {29, -7}, {29, 19}, {-29, 19}}, 1.05);
	Print(m, PropFinish::Paper, {{-29, -7}, {29, -7}, {29, 1}, {-29, 3}}, 1.17);
	Print(m, PropFinish::Steel, {{-29, -19}, {29, -19}, {29, -7}, {-29, -7}}, 1.17);
	Print(m, PropFinish::Cloth, {{-29, -7.4}, {-14, -7.4}, {-18, -4}, {-24, -2.6}, {-29, -3.4}}, 1.29);
	Print(m, PropFinish::Black, {{-29, -4}, {29, -4}, {29, -2.8}, {-29, -2.8}}, 1.41);
	const double tower[] = {-13.0, 15.0};
	for (const double x : tower)
	{
		Print(m, PropFinish::Black, {{x - 1.1, -10}, {x + 1.1, -10}, {x + 0.8, 14}, {x - 0.8, 14}}, 1.53);
	}
	const auto cable = [&](double x0, double z0, double x1, double z1, double sag)
	{
		const int steps = m.Fine ? 10 : 4;
		Vec3 last{x0, 0, z0};
		for (int n = 1; n <= steps; ++n)
		{
			const double t = static_cast<double>(n) / steps, x = Lerp(x0, x1, t), z = Lerp(z0, z1, t) - 4.0 * sag * t * (1.0 - t);
			Print(m, PropFinish::Black, {{last.x, last.z - 0.3}, {x, z - 0.3}, {x, z + 0.3}, {last.x, last.z + 0.3}}, 1.45);
			if (m.Fine && n < steps)
			{
				Print(m, PropFinish::Black, {{x - 0.13, -3}, {x + 0.13, -3}, {x + 0.13, z}, {x - 0.13, z}}, 1.45);
			}
			last = {x, 0, z};
		}
	};
	cable(-29, -2, tower[0], 13.5, 2.5);
	cable(tower[0], 13.5, tower[1], 13.5, 14.5);
	cable(tower[1], 13.5, 29, -2, 2.2);
}

/** 70 by 50: fields under a low moon, nothing else. */
inline void Plains(Maker& m)
{
	PictureFrame(m, 35, 25, 2.2, 2.4);
	m.Box(PropFinish::Paper, {-33, 0, -23}, {33, 0.9, 23}, 0);
	Print(m, PropFinish::Cloth, {{-31, -21}, {31, -21}, {31, 21}, {-31, 21}}, 1.05);
	Print(m, PropFinish::Dish, Oval(-13, 7, 5.4, 5.4, m.Round(20)), 1.17);
	Print(m, PropFinish::Steel, {{-31, -5}, {31, -3}, {31, 1.6}, {8, 2.6}, {-31, 0}}, 1.29);
	Print(m, PropFinish::Wood, {{-31, -21}, {31, -21}, {31, -3}, {-31, -5}}, 1.41);
	Print(m, PropFinish::Leaf, {{-31, -21}, {12, -21}, {-6, -4.4}, {-31, -5.2}}, 1.53);
	Print(m, PropFinish::Paper, {{12, -21}, {17, -21}, {-4.6, -4.3}, {-5.4, -4.3}}, 1.64); // the road
}

/** 70 by 100: arches inside each other. */
inline void Arches(Maker& m)
{
	PictureFrame(m, 35, 50, 1.6, 2.6);
	m.Box(PropFinish::Paper, {-33.6, 0, -48.6}, {33.6, 0.9, 48.6}, 0);
	static constexpr PropFinish Colours[] = {PropFinish::Cloth, PropFinish::Dish, PropFinish::Wood, PropFinish::Dish, PropFinish::Rust};
	double wide = 24;
	for (int n = 0; n < 5; ++n)
	{
		Outline arch{{-wide, -34}, {wide, -34}};
		const int around = m.Round(18);
		for (int i = 0; i <= around; ++i)
		{
			const double a = Pi * i / around;
			arch.push_back({wide * std::cos(a), 8 + wide * std::sin(a)});
		}
		Print(m, Colours[n], arch, 1.05 + n * 0.12);
		wide -= n % 2 ? 1.6 : 6.4;
	}
}

/** 70 by 100: two soft fields of colour and a narrow one between them. */
inline void Blocks(Maker& m)
{
	PictureFrame(m, 35, 50, 1.6, 2.6);
	m.Box(PropFinish::Rust, {-33.6, 0, -48.6}, {33.6, 0.9, 48.6}, 0);
	const auto field = [&](PropFinish finish, double z0, double z1, double layer)
	{
		Print(m, finish, {{-28, z0 + 0.8}, {-10, z0}, {27.4, z0 + 0.5}, {28.2, z1 - 1}, {6, z1}, {-28.6, z1 - 0.6}}, layer);
	};
	field(PropFinish::Black, 6, 43, 1.05);
	field(PropFinish::Wood, -3, 2.4, 1.05);
	field(PropFinish::DarkWood, -43, -7, 1.05);
}

/** 70 by 100: one branch with its leaves, pressed and drawn. */
inline void Stem(Maker& m)
{
	PictureFrame(m, 35, 50, 1.6, 2.6);
	m.Box(PropFinish::Dish, {-33.6, 0, -48.6}, {33.6, 0.9, 48.6}, 0);
	const auto bend = [](double z) { return 5.0 * std::sin((z + 40.0) * 0.035) - 3.0; };
	const int steps = m.Fine ? 8 : 3;
	for (int n = 0; n < steps; ++n)
	{
		const double z0 = Lerp(-40, 36, static_cast<double>(n) / steps), z1 = Lerp(-40, 36, (n + 1.0) / steps);
		Print(m, PropFinish::Leaf, {{bend(z0) - 0.5, z0}, {bend(z0) + 0.5, z0}, {bend(z1) + 0.4, z1}, {bend(z1) - 0.4, z1}}, 1.05);
	}
	for (int n = 0; n < 9; ++n)
	{
		const double z = -24.0 + n * 7.0, side = n % 2 ? 1.0 : -1.0, size = 18.0 - n * 1.1, rise = 0.55 + n * 0.05;
		const double c = std::cos(rise) * side, s = std::sin(rise), x = bend(z);
		Outline leaf;
		for (const auto& q : {std::pair{0.0, 0.0}, {0.3, -0.17}, {0.62, -0.15}, {1.0, 0.0}, {0.62, 0.15}, {0.3, 0.17}})
		{
			leaf.push_back({x + size * (q.first * c - q.second * s * side), z + size * (q.first * s + q.second * std::fabs(c))});
		}
		if (side < 0)
		{
			std::reverse(leaf.begin(), leaf.end());
		}
		Print(m, n % 3 == 1 ? PropFinish::Cloth : PropFinish::Leaf, leaf, 1.17 + 0.12 * (n % 2));
	}
}

/** 30 by 40: two people seen from behind, on a beach. */
inline void Couple(Maker& m)
{
	PictureFrame(m, 15, 20, 1.3, 1.9);
	m.Box(PropFinish::Dish, {-13.8, 0, -18.8}, {13.8, 0.8, 18.8}, 0);
	Print(m, PropFinish::Concrete, {{-10, -2}, {10, -2}, {10, 14}, {-10, 14}}, 0.95);
	Print(m, PropFinish::Steel, {{-10, -6}, {10, -6}, {10, -1}, {-10, -1}}, 1.05);
	Print(m, PropFinish::Paper, {{-10, -14}, {10, -14}, {10, -5}, {-10, -6.4}}, 1.15);
	const auto person = [&](double x, double tall, PropFinish top, PropFinish legs)
	{
		const double foot = -10.6;
		Print(m, legs, {{x - 1.3, foot}, {x + 1.3, foot}, {x + 1.5, foot + tall * 0.5}, {x - 1.5, foot + tall * 0.5}}, 1.25);
		Print(m, top, {{x - 1.6, foot + tall * 0.46}, {x + 1.6, foot + tall * 0.46}, {x + 2.1, foot + tall * 0.8}, {x + 0.7, foot + tall * 0.86}, {x - 0.7, foot + tall * 0.86}, {x - 2.1, foot + tall * 0.8}}, 1.35);
		Print(m, PropFinish::Black, Oval(x, foot + tall * 0.93, 1.05, 1.3, m.Round(10)), 1.45);
	};
	person(-2.3, 15.5, PropFinish::Cloth, PropFinish::Black);
	person(2.0, 14.2, PropFinish::Rust, PropFinish::Cloth);
}

/** 30 by 40: the dog of the house, sitting. */
inline void Dog(Maker& m)
{
	PictureFrame(m, 15, 20, 1.3, 1.9);
	m.Box(PropFinish::Dish, {-13.8, 0, -18.8}, {13.8, 0.8, 18.8}, 0);
	Print(m, PropFinish::Leaf, {{-10, -14}, {10, -14}, {10, 14}, {-10, 14}}, 0.95);
	Print(m, PropFinish::Wood, Oval(0, -8.4, 6.2, 5.4, m.Round(14)), 1.05);
	Print(m, PropFinish::Wood, {{-4.2, -9}, {4.2, -9}, {3.2, 3}, {-3.2, 3}}, 1.15);
	Print(m, PropFinish::Dish, {{-1.9, -9}, {1.9, -9}, {1.5, -1}, {-1.5, -1}}, 1.25);
	Print(m, PropFinish::Wood, Oval(0, 4.6, 4.3, 4.5, m.Round(14)), 1.35);
	for (const double s : {-1.0, 1.0})
	{
		const double a = s < 0 ? 1.0 : 0.0; // the outline runs the same way round on both sides
		Print(m, PropFinish::DarkWood, {{s * Lerp(2.6, 5.9, a), Lerp(8.6, 1.6, a)}, {s * 4.2, 0.8}, {s * Lerp(5.9, 2.6, a), Lerp(1.6, 8.6, a)}}, 1.45);
		if (m.Fine)
		{
			Print(m, PropFinish::Black, Oval(s * 1.6, 5.6, 0.55, 0.6, 8), 1.45);
		}
	}
	Print(m, PropFinish::Dish, Oval(0, 2.6, 2.1, 1.9, m.Round(12)), 1.45);
	Print(m, PropFinish::Black, Oval(0, 3.3, 0.9, 0.65, m.Round(8)), 1.55);
}

/** 30 by 40, lying photograph on a tall sheet: a house in the country. */
inline void Cottage(Maker& m)
{
	PictureFrame(m, 15, 20, 1.3, 1.9);
	m.Box(PropFinish::Paper, {-13.8, 0, -18.8}, {13.8, 0.8, 18.8}, 0);
	Print(m, PropFinish::Steel, {{-11, -6}, {11, -6}, {11, 10}, {-11, 10}}, 0.95);
	Print(m, PropFinish::Leaf, {{-11, -6}, {11, -6}, {11, -2.6}, {3, -1.6}, {-11, -2.8}}, 1.05);
	Print(m, PropFinish::Leaf, Oval(7.6, 2.2, 3.0, 4.2, m.Round(12)), 1.05);
	Print(m, PropFinish::Dish, {{-6.4, -3.4}, {4.4, -3.4}, {4.4, 2}, {-6.4, 2}}, 1.15);
	Print(m, PropFinish::Rust, {{-7.4, 1.8}, {5.4, 1.8}, {3.2, 6}, {-5.2, 6}}, 1.25);
	Print(m, PropFinish::Rust, {{-4, 5}, {-2.6, 5}, {-2.6, 8}, {-4, 8}}, 1.25);
	Print(m, PropFinish::Cloth, {{-1.9, -3.4}, {-0.1, -3.4}, {-0.1, 0.4}, {-1.9, 0.4}}, 1.25);
	for (const double x : {-4.6, 2.2})
	{
		Print(m, PropFinish::Black, {{x - 0.9, -1.5}, {x + 0.9, -1.5}, {x + 0.9, 0.5}, {x - 0.9, 0.5}}, 1.25);
	}
}

/** 50 by 120, with a bevelled edge. */
inline void WallMirror(Maker& m)
{
	PictureFrame(m, 25, 60, 2.6, 2.8);
	m.Add(Plate({{-22.8, -57.8}, {22.8, -57.8}, {22.8, 57.8}, {-22.8, 57.8}}, 0, 1.5, m.Fine ? 1.1 : 0.0), PropFinish::Chrome, 5);
}

/** 80 wide. What hangs on it is thin: a scarf, a cloth bag and a jacket pressed against the wall. */
inline void CoatRack(Maker& m)
{
	const double up = 37; // the rail, so that rack and clothes have their middle at the origin
	m.Box(PropFinish::Paint, {-40, 0, up - 4.5}, {40, 1.8, up + 4.5}, 0.5);
	for (int n = 0; n < 5; ++n)
	{
		const double x = -32 + n * 16.0;
		m.Path(PropFinish::Chrome, {{x, 1.4, up + 1}, {x, 4.2, up + 0.2}, {x, 5.2, up + 1.4}, {x, 5.2, up + 3.2}}, 0.55, {1, 0, 0}, 6);
		m.Small(PropFinish::Chrome, {x - 1, 1.6, up - 2.8}, {x + 1, 2.1, up + 2.2}, 0.2);
	}
	// Cloth hangs in folds: rings from the hook down, each wavy in its own way.
	const auto hang = [&](PropFinish finish, double x, double shoulder, double hem, double top, double bottom, double deep, double phase)
	{
		const int around = m.Fine ? 20 : 8, rows = m.Fine ? 7 : 3;
		std::vector<ShapeRing> rings;
		for (int row = 0; row <= rows; ++row)
		{
			const double t = static_cast<double>(row) / rows, wide = Lerp(shoulder, hem, 1.0 - std::pow(t, 0.7)) * (row == rows ? 0.35 : 1.0);
			ShapeRing ring;
			for (int i = 0; i < around; ++i)
			{
				const double a = 2.0 * Pi * i / around, c = std::cos(a), s = std::sin(a);
				const double fold = m.Fine ? 0.6 * std::sin(c * 9.0 + phase + t * 1.5) * (1.0 - t * 0.6) : 0.0;
				ring.push_back({x + wide * c, 0.35 + std::max(0.0, deep * 0.5 * (1.0 + s) + (s > 0 ? fold * s : 0.0)), up + Lerp(bottom, top, t) + (row == 0 ? 0.8 * std::sin(c * 5.0 + phase) : 0.0)});
			}
			rings.push_back(ring);
		}
		m.Add(Loft(rings), finish, 65);
	};
	hang(PropFinish::Cloth, -31, 13, 16, 0.5, -78, 4.4, 0.4);
	hang(PropFinish::Wood, 1, 4, 5, 1.0, -62, 3.2, 2.0);
	hang(PropFinish::Paper, 32, 9, 14, -14, -47, 3.0, 4.1);
	for (const double side : {-1.0, 1.0}) // the straps of the bag
	{
		m.Path(PropFinish::Paper, {{32 + side * 1.0, 4.4, up + 1}, {32 + side * 5.5, 2.4, up - 15}}, 0.6, {0, 1, 0}, 5);
	}
}

/** 180 by 110, half wiped, with a tray for the pens. */
inline void Whiteboard(Maker& m)
{
	m.Box(PropFinish::White, {-89, 0, -54}, {89, 1.4, 54}, 0);
	PictureFrame(m, 90, 55, 1.6, 2.0);
	m.Box(PropFinish::Steel, {-42, 0, -57}, {42, 5.6, -55.6}, 0.3);
	const double y = 1.52;
	const auto line = [&](PropFinish ink, double x0, double z0, double x1, double z1, double w = 0.45)
	{
		const double l = std::hypot(x1 - x0, z1 - z0), nx = -(z1 - z0) / l * w, nz = (x1 - x0) / l * w;
		Print(m, ink, {{x0 - nx, z0 - nz}, {x1 - nx, z1 - nz}, {x1 + nx, z1 + nz}, {x0 + nx, z0 + nz}}, y);
	};
	// A plan with boxes and arrows, and a list beside it.
	for (const auto& b : {std::array<double, 4>{-78, 18, -50, 36}, {-34, 18, -6, 36}, {-56, -22, -28, -4}})
	{
		line(PropFinish::Cloth, b[0], b[1], b[2], b[1]);
		line(PropFinish::Cloth, b[0], b[3], b[2], b[3]);
		line(PropFinish::Cloth, b[0], b[1], b[0], b[3]);
		line(PropFinish::Cloth, b[2], b[1], b[2], b[3]);
	}
	if (m.Fine)
	{
		line(PropFinish::RedLamp, -49, 27, -36, 27);
		line(PropFinish::RedLamp, -39, 29.5, -35.5, 27);
		line(PropFinish::RedLamp, -39, 24.5, -35.5, 27);
		line(PropFinish::RedLamp, -20, 17, -36, -3);
		Random hand(33);
		for (int row = 0; row < 7; ++row) // words, not letters
		{
			double x = 14;
			const double z = 38 - row * 8.5, end = hand.Range(38, 78);
			line(PropFinish::RedLamp, x, z, x + 2.4, z, 0.9);
			x += 5;
			while (x < end)
			{
				const double word = hand.Range(4, 11);
				for (double at = x; at < x + word; at += 3.0)
				{
					line(PropFinish::Black, at, z - 1.3 + hand.Range(-0.3, 0.3), at + 2.6, z + 1.2 + hand.Range(-0.4, 0.8), 0.22);
				}
				x += word + 2.4;
			}
		}
		for (const auto& b : {std::array<double, 2>{-72, 27}, {-28, 27}, {-50, -13}})
		{
			line(PropFinish::Black, b[0], b[1] + 2, b[0] + 15, b[1] + 2.6, 0.5);
			line(PropFinish::Black, b[0], b[1] - 3, b[0] + 10, b[1] - 2.6, 0.5);
		}
		m.Box(PropFinish::Dish, {58, 1.3, -40}, {72, 1.7, -26}, 0); // a note under a magnet
		m.Box(PropFinish::RedLamp, {64, 1.6, -29}, {66, 2.4, -27}, 0.2);
		for (int n = 0; n < 3; ++n)
		{
			m.Pole(n == 1 ? PropFinish::RedLamp : PropFinish::Black, {-30.0 + n * 15, 4, -54.9}, {-18.0 + n * 15, 3.4, -54.9}, 0.7, 0.7, 6);
		}
	}
}

/** 120 by 90: cork, and everything that nobody takes down. */
inline void NoticeBoard(Maker& m)
{
	m.Box(PropFinish::Wood, {-59, 0, -44}, {59, 1, 44}, 0);
	PictureFrame(m, 60, 45, 2, 2.2);
	Random pin(71);
	for (int n = 0; n < 11; ++n)
	{
		const double x = -46 + n % 4 * 29.0 + pin.Range(-3, 3), z = 25 - n / 4 * 26.0 + pin.Range(-2, 2), turn = pin.Range(-0.09, 0.09);
		const double w = n % 3 == 0 ? 7.4 : 10.5, h = n % 3 == 0 ? 10.5 : n % 3 == 1 ? 7.4 : 11.0, c = std::cos(turn), s = std::sin(turn);
		const auto sheet = [&](PropFinish finish, double x0, double z0, double x1, double z1, double layer)
		{
			const auto at = [&](double u, double v) { return Corner{x + u * c - v * s, z + u * s + v * c}; };
			Print(m, finish, {at(x0, z0), at(x1, z0), at(x1, z1), at(x0, z1)}, layer);
		};
		const double up = 1.15 + n % 2 * 0.1;
		sheet(n % 5 == 2 ? PropFinish::Paper : PropFinish::Dish, -w, -h, w, h, up);
		if (m.Fine)
		{
			sheet(n % 4 == 1 ? PropFinish::RedLamp : PropFinish::Black, -w * 0.75, h * 0.62, w * pin.Range(0.1, 0.7), h * 0.76, up + 0.13);
			for (int row = 0; row < (n % 3 == 1 ? 3 : 5); ++row)
			{
				sheet(PropFinish::Steel, -w * 0.75, h * 0.36 - row * 2.6, w * pin.Range(0.2, 0.78), h * 0.36 - row * 2.6 + 0.8, up + 0.13);
			}
			m.Box(n % 2 ? PropFinish::RedLamp : PropFinish::Chrome, {x - 0.5, 1, z + h - 1.7}, {x + 0.5, 2.2, z + h - 0.7}, 0.2);
		}
	}
}

/** 32 across. It is twenty to eleven everywhere tonight. */
inline void WallClock(Maker& m)
{
	const auto disc = [&](PropFinish finish, const Outline& outline, int around) { m.Add(Lathe(outline, m.Round(around)).Warp([](const Vec3& p) { return Vec3{-p.y, p.x, p.z}; }), finish, 40); };
	disc(PropFinish::Paint, {{0, 16}, {2.8, 16}, {3.6, 15}, {3.6, 14.2}, {2.4, 14}}, 28);
	disc(PropFinish::Dish, {{1, 14}, {2.6, 14}}, 28);
	const auto hand = [&](PropFinish finish, double hour, double from, double to, double wide, double layer)
	{
		const double a = hour * Pi / 6.0, x = std::sin(a), z = std::cos(a);
		Print(m, finish, {{x * from - z * wide, z * from + x * wide}, {x * from + z * wide, z * from - x * wide}, {x * to + z * wide * 0.6, z * to - x * wide * 0.6}, {x * to - z * wide * 0.6, z * to + x * wide * 0.6}}, layer);
	};
	for (int n = 0; n < 12 && m.Fine; ++n)
	{
		hand(PropFinish::Black, n, n % 3 == 0 ? 10 : 11.4, 13, n % 3 == 0 ? 0.55 : 0.3, 2.72);
	}
	hand(PropFinish::Black, 10.67, -1.6, 7.4, 0.55, 2.86);
	hand(PropFinish::Black, 8, -2, 11.6, 0.4, 3.0);
}

/** 70 by 80, let into the wall: a red door with a pane, the reel and the bottle behind it. */
inline void HoseCabinet(Maker& m)
{
	m.Box(PropFinish::RedLamp, {-35, 0, -40}, {35, 3.6, 40}, 0.6);
	m.Box(PropFinish::Black, {-28, 3.2, -14}, {28, 3.75, 33}, 0);
	const auto ring = [&](PropFinish finish, double r0, double r1, double y)
	{
		m.Add(Lathe({{3.6, r0}, {y, r0}, {y, r1}, {3.6, r1}}, m.Round(24), true).Warp([](const Vec3& p) { return Vec3{-p.y - 9, p.x, p.z + 9.5}; }), finish, 50);
	};
	ring(PropFinish::Dish, 11, 17.5, 4.3);
	ring(PropFinish::RedLamp, 4, 7, 4.5);
	m.Box(PropFinish::RedLamp, {13, 3.6, -12}, {23, 4.5, 20}, 0.4); // the bottle
	m.Small(PropFinish::Dish, {13.6, 4.3, -2}, {22.4, 4.7, 9});
	m.Small(PropFinish::Steel, {15.6, 3.6, 20}, {20.4, 4.4, 26}, 0.3);
	for (const double x : {-28.0, 26.6}) // the rim of the pane
	{
		m.Box(PropFinish::Steel, {x, 3.4, -14}, {x + 1.4, 4.9, 33}, 0);
	}
	m.Box(PropFinish::Steel, {-26.6, 3.4, -14}, {26.6, 4.9, -12.6}, 0);
	m.Box(PropFinish::Steel, {-26.6, 3.4, 31.6}, {26.6, 4.9, 33}, 0);
	m.Box(PropFinish::Chrome, {27, 3.4, -28}, {30, 5.4, -20}, 0.4);
	m.Box(PropFinish::Dish, {-26, 3.4, -33}, {-6, 3.8, -19}, 0);
	m.Small(PropFinish::RedLamp, {-24, 3.7, -24}, {-8, 3.95, -21.5});
	m.Small(PropFinish::RedLamp, {-24, 3.7, -29}, {-13, 3.95, -27});
}

/** 36 by 18: a white arrow, a figure in a doorway and a line of words, on whatever colour is asked for. */
inline void WallSign(Maker& m)
{
	m.Box(PropFinish::Paint, {-18, 0, -9}, {18, 0.7, 9}, 0.2);
	const double y = 0.84;
	Print(m, PropFinish::Dish, {{-15.5, -6.5}, {-5.5, -6.5}, {-5.5, 6.5}, {-15.5, 6.5}}, y);
	Print(m, PropFinish::Dish, {{-1, 1.7}, {8, 1.7}, {8, -0.7}, {13.5, 3}, {8, 6.7}, {8, 4.3}, {-1, 4.3}}, y);
	Print(m, PropFinish::Dish, {{-1, -5.6}, {13.5, -5.6}, {13.5, -4.0}, {-1, -4.0}}, y);
	if (m.Fine)
	{
		Print(m, PropFinish::Paint, Oval(-9.8, 3.8, 1.3, 1.3, 9), y + 0.12);
		Print(m, PropFinish::Paint, {{-12.6, -5.4}, {-11.2, -5.6}, {-9.9, -2.4}, {-8.4, -5.4}, {-7, -5}, {-8.7, -0.4}, {-7, 0.2}, {-7.2, 1.3}, {-9.4, 2}, {-11.4, 1.8}, {-13.6, -0.6}, {-12.8, -1.5}, {-11.2, 0.0}}, y + 0.12);
	}
}

/** 16 by 7, screwed on beside a door: a name and what is done there. */
inline void DoorPlate(Maker& m)
{
	m.Box(PropFinish::Paint, {-8, 0, -3.5}, {8, 0.5, 3.5}, 0.15);
	Print(m, PropFinish::Black, {{-6, 0.5}, {3.4, 0.5}, {3.4, 1.9}, {-6, 1.9}}, 0.6);
	Print(m, PropFinish::Black, {{-6, -1.9}, {5.2, -1.9}, {5.2, -1.2}, {-6, -1.2}}, 0.6);
	for (const double x : {-7.2, 7.2})
	{
		m.Small(PropFinish::Chrome, {x - 0.3, 0.4, -0.3}, {x + 0.3, 0.75, 0.3});
	}
}

/** 100 along x, from the skirting at z = 0 up to the chair rail at 88: a raised field in a frame. Stretched to fit. */
inline void WallPanel(Maker& m)
{
	m.Box(PropFinish::Paint, {-50, 0, 0}, {50, 0.8, 84}, 0);
	for (const double side : {-1.0, 1.0})
	{
		m.Box(PropFinish::Paint, {side > 0 ? 44.0 : -50.0, 0.6, 0}, {side > 0 ? 50.0 : -44.0, 2, 82}, m.Fine ? 0.35 : 0.0);
	}
	m.Box(PropFinish::Paint, {-44, 0.6, 0}, {44, 2, 10}, 0.35);
	m.Box(PropFinish::Paint, {-44, 0.6, 72}, {44, 2, 82}, 0.35);
	if (m.Fine)
	{
		m.Add(Plate({{-38, 16}, {38, 16}, {38, 66}, {-38, 66}}, 0.4, 1.9, 1.4), PropFinish::Paint, 5);
	}
	m.Add(Bar(m.Fine ? Outline{{0, 81}, {2.4, 81}, {2.8, 83}, {4.2, 84.4}, {4.6, 86}, {4.2, 87.4}, {3.2, 88}, {0, 88}} : Outline{{0, 81}, {2.8, 82}, {4.6, 86}, {3.2, 88}, {0, 88}}, -50, 50, 0), PropFinish::Paint, 35);
}

/** 110 by 130: plaster that came off when the house shook, and what runs from there through the wall. */
inline void WallCrack(Maker& m)
{
	Outline patch = Jagged(47, m.Fine ? 17 : 9, 0.4), rim = patch;
	for (size_t n = 0; n < patch.size(); ++n)
	{
		patch[n] = {patch[n].u * 15 - 6, patch[n].v * 11 + 8};
		rim[n] = {rim[n].u * 16.6 - 6, rim[n].v * 12.4 + 8};
	}
	Print(m, PropFinish::Paint, rim, 0.3);
	Print(m, PropFinish::Concrete, patch, 0.4);
	const auto crack = [&](uint64_t seed, double x, double z, double way, double length, double wide)
	{
		Random split(seed);
		const int steps = m.Fine ? 9 : 4;
		Outline one, other;
		for (int n = 0; n <= steps; ++n)
		{
			const double w = wide * (1.0 - 0.85 * n / steps);
			one.push_back({x - std::sin(way) * w, z + std::cos(way) * w});
			other.push_back({x + std::sin(way) * w, z - std::cos(way) * w});
			const double bend = way + split.Range(-0.75, 0.75);
			x += std::cos(bend) * length / steps;
			z += std::sin(bend) * length / steps;
		}
		for (int n = 0; n < steps; ++n) // short straight pieces, so that no sharp bend folds over
		{
			const size_t a = static_cast<size_t>(n), b = a + 1;
			Print(m, PropFinish::Soil, {other[a], other[b], one[b], one[a]}, 0.2);
		}
	};
	crack(3, 4, 15, 1.0, 58, 0.55);
	crack(4, 6, 6, -0.35, 50, 0.45);
	crack(6, -14, 0, -1.9, 62, 0.6);
	crack(9, -18, 13, 2.75, 36, 0.4);
	if (m.Fine)
	{
		crack(12, 24, 44, 0.2, 26, 0.3);
		crack(15, -28, -28, -2.8, 24, 0.3);
	}
}
}

/** Builds one model. The far level has the same outline and the same finishes with a fraction of the triangles. */
inline ShapeMesh MakePropModel(PropKind kind, bool fine)
{
	using namespace PropShapes;
	Maker m(fine);
	switch (kind)
	{
	case PropKind::Sedan: case PropKind::Hatch: case PropKind::Offroad: case PropKind::BurntCar: Car(m, kind); break;
	case PropKind::SedanWindows: case PropKind::HatchWindows: case PropKind::OffroadWindows: CarWindows(m, kind); break;
	case PropKind::CarDoor: PropShapes::CarDoor(m, 1); break;
	case PropKind::CarDoorway: PropShapes::CarDoorway(m); break;
	case PropKind::CarLights:
		for (const double y : {-59.0, 59.0})
		{
			m.Add(Lathe({{206, 6.2}, {212.4, 5.8}, {214.2, 3.4}, {214.8, 0}}, fine ? 12 : 6).Warp([y](const Vec3& p) { return Vec3{p.x, y + p.y * 1.2, 66 + p.z}; }), PropFinish::Glow, 80);
		}
		break;
	case PropKind::OfficeChair: PropShapes::OfficeChair(m); break;
	case PropKind::DiningChair: PropShapes::DiningChair(m); break;
	case PropKind::Stool: PropShapes::Stool(m); break;
	case PropKind::Sofa: PropShapes::Sofa(m); break;
	case PropKind::Armchair: PropShapes::Armchair(m); break;
	case PropKind::Bed: PropShapes::Bed(m); break;
	case PropKind::NightTable: PropShapes::NightTable(m); break;
	case PropKind::Table: PropShapes::Table(m); break;
	case PropKind::PedestalTable: PropShapes::PedestalTable(m); break;
	case PropKind::ClothTable: PropShapes::ClothTable(m); break;
	case PropKind::FoldingTable: PropShapes::FoldingTable(m); break;
	case PropKind::Desk: PropShapes::Desk(m); break;
	case PropKind::Computer: PropShapes::Computer(m); break;
	case PropKind::Laptop: PropShapes::Laptop(m); break;
	case PropKind::PlaceSetting: PropShapes::PlaceSetting(m); break;
	case PropKind::WineGlass: PropShapes::WineGlass(m); break;
	case PropKind::Bottle: PropShapes::Bottle(m); break;
	case PropKind::Mug: PropShapes::Mug(m); break;
	case PropKind::Pot: PropShapes::Pot(m); break;
	case PropKind::Candle: PropShapes::Candle(m); break;
	case PropKind::Cake: PropShapes::Cake(m); break;
	case PropKind::TableLamp: PropShapes::TableLamp(m); break;
	case PropKind::FloorLamp: PropShapes::FloorLamp(m); break;
	case PropKind::WallLamp: PropShapes::WallLamp(m); break;
	case PropKind::PendantLamp: PropShapes::PendantLamp(m); break;
	case PropKind::Bulb: PropShapes::Bulb(m); break;
	case PropKind::LampHousing: PropShapes::LampHousing(m); break;
	case PropKind::Television: PropShapes::Television(m); break;
	case PropKind::Bookcase: PropShapes::Bookcase(m); break;
	case PropKind::Books: PropShapes::Books(m, {0, 0, 0}, 100, 30, 91); break;
	case PropKind::Cupboard: PropShapes::Cupboard(m); break;
	case PropKind::Sideboard: PropShapes::Sideboard(m); break;
	case PropKind::Filing: PropShapes::Filing(m); break;
	case PropKind::KitchenUnit: PropShapes::KitchenUnit(m); break;
	case PropKind::WallUnit: PropShapes::WallUnit(m); break;
	case PropKind::Sink: PropShapes::Sink(m); break;
	case PropKind::Fridge: PropShapes::Fridge(m); break;
	case PropKind::Carton: PropShapes::Carton(m); break;
	case PropKind::Crate: PropShapes::Crate(m); break;
	case PropKind::Suitcase: PropShapes::Suitcase(m); break;
	case PropKind::Bag: PropShapes::Bag(m); break;
	case PropKind::Curtain: PropShapes::Curtain(m); break;
	case PropKind::Plant: PropShapes::Plant(m); break;
	case PropKind::Pillow: PropShapes::Pillow(m); break;
	case PropKind::Shoe: PropShapes::Shoe(m); break;
	case PropKind::ServerRack: PropShapes::ServerRack(m); break;
	case PropKind::Reception: PropShapes::Reception(m); break;
	case PropKind::SpeedGate: PropShapes::SpeedGate(m); break;
	case PropKind::GuardDesk: PropShapes::GuardDesk(m); break;
	case PropKind::Bathtub: PropShapes::Bathtub(m); break;
	case PropKind::Washstand: PropShapes::Washstand(m); break;
	case PropKind::BarCounter: PropShapes::BarCounter(m); break;
	case PropKind::PoolTable: PropShapes::PoolTable(m); break;
	case PropKind::ShopShelf: PropShapes::ShopShelf(m); break;
	case PropKind::Till: PropShapes::Till(m); break;
	case PropKind::Trolley: PropShapes::Trolley(m); break;
	case PropKind::Freezer: PropShapes::Freezer(m); break;
	case PropKind::GymMachine: PropShapes::GymMachine(m); break;
	case PropKind::Stretcher: PropShapes::Stretcher(m); break;
	case PropKind::Blanket: PropShapes::Blanket(m); break;
	case PropKind::WorkLamp: PropShapes::WorkLamp(m); break;
	case PropKind::WorkLampHead: PropShapes::WorkLampHead(m); break;
	case PropKind::Pram: PropShapes::Pram(m); break;
	case PropKind::RoofUnit: PropShapes::RoofUnit(m); break;
	case PropKind::Extinguisher: PropShapes::Extinguisher(m); break;
	case PropKind::DoorLeaf: PropShapes::DoorLeaf(m); break;
	case PropKind::DoorFrame: PropShapes::DoorFrame(m); break;
	case PropKind::WindowFrame: PropShapes::WindowFrame(m); break;
	case PropKind::Radiator: PropShapes::Radiator(m); break;
	case PropKind::StairRail: PropShapes::StairRail(m); break;
	case PropKind::CeilingServices: PropShapes::CeilingServices(m); break;
	case PropKind::CeilingGrid: PropShapes::CeilingGrid(m); break;
	case PropKind::ExitSign: PropShapes::ExitSign(m); break;
	case PropKind::StreetLamp: PropShapes::StreetLamp(m); break;
	case PropKind::Rod: UnitRod(m); break;
	case PropKind::Plank: PropShapes::Plank(m); break;
	case PropKind::RockA: m.Add(Rock(61, fine ? 17 : 7, fine ? 10 : 4), PropFinish::Paint, 24); break;
	case PropKind::RockB: m.Add(Rock(62, fine ? 17 : 7, fine ? 10 : 4), PropFinish::Paint, 24); break;
	case PropKind::SlabPiece: PropShapes::SlabPiece(m); break;
	case PropKind::SlabCrumbs: PropShapes::SlabCrumbs(m); break;
	case PropKind::BrokenWall: PropShapes::BrokenWall(m); break;
	case PropKind::BrokenEdge: PropShapes::BrokenEdge(m); break;
	case PropKind::HouseWindow: PropShapes::HouseWindow(m); break;
	case PropKind::HouseBlind: PropShapes::HouseBlind(m); break;
	case PropKind::HouseDoor: PropShapes::HouseDoor(m); break;
	case PropKind::ShopFront: PropShapes::ShopFront(m); break;
	case PropKind::ShopShutter: PropShapes::ShopShutter(m); break;
	case PropKind::Awning: PropShapes::Awning(m); break;
	case PropKind::AirUnit: PropShapes::AirUnit(m); break;
	case PropKind::Manhole: PropShapes::Manhole(m); break;
	case PropKind::Drain: PropShapes::Drain(m); break;
	case PropKind::LitterBin: PropShapes::LitterBin(m); break;
	case PropKind::BusStop: PropShapes::BusStop(m); break;
	case PropKind::Lorry: PropShapes::Lorry(m); break;
	case PropKind::BusBody: PropShapes::BusBody(m); break;
	case PropKind::BusBay: PropShapes::BusBay(m); break;
	case PropKind::BusSeats: PropShapes::BusSeats(m); break;
	case PropKind::BusDoor: PropShapes::BusDoor(m); break;
	case PropKind::BusTrim: PropShapes::BusTrim(m); break;
	case PropKind::BusWindows: PropShapes::BusWindows(m); break;
	case PropKind::HeavyWheel: PropShapes::HeavyWheel(m); break;
	case PropKind::VanBody: PropShapes::VanBody(m); break;
	case PropKind::VanTrim: PropShapes::VanTrim(m); break;
	case PropKind::VanWindows: PropShapes::VanWindows(m); break;
	case PropKind::LorryCab: PropShapes::LorryCab(m); break;
	case PropKind::BusSign: PropShapes::BusSign(m); break;
	case PropKind::BusCab: PropShapes::BusCab(m); break;
	case PropKind::SedanDoor: ClosedDoor(m, PropKind::Sedan, -1); break;
	case PropKind::SedanDoorRight: ClosedDoor(m, PropKind::Sedan, 1); break;
	case PropKind::HatchDoor: ClosedDoor(m, PropKind::Hatch, -1); break;
	case PropKind::HatchDoorRight: ClosedDoor(m, PropKind::Hatch, 1); break;
	case PropKind::OffroadDoor: ClosedDoor(m, PropKind::Offroad, -1); break;
	case PropKind::OffroadDoorRight: ClosedDoor(m, PropKind::Offroad, 1); break;
	case PropKind::CarDoorRight: PropShapes::CarDoor(m, -1); break;
	case PropKind::WallSwitch: PropShapes::WallSwitch(m); break;
	case PropKind::WallSocket: PropShapes::WallSocket(m); break;
	case PropKind::Thermostat: PropShapes::Thermostat(m); break;
	case PropKind::Landscape: PropShapes::Landscape(m); break;
	case PropKind::Portrait: PropShapes::Portrait(m); break;
	case PropKind::Abstract: PropShapes::Abstract(m); break;
	case PropKind::WallMirror: PropShapes::WallMirror(m); break;
	case PropKind::CoatRack: PropShapes::CoatRack(m); break;
	case PropKind::Whiteboard: PropShapes::Whiteboard(m); break;
	case PropKind::NoticeBoard: PropShapes::NoticeBoard(m); break;
	case PropKind::WallClock: PropShapes::WallClock(m); break;
	case PropKind::HoseCabinet: PropShapes::HoseCabinet(m); break;
	case PropKind::WallSign: PropShapes::WallSign(m); break;
	case PropKind::DoorPlate: PropShapes::DoorPlate(m); break;
	case PropKind::WallPanel: PropShapes::WallPanel(m); break;
	case PropKind::WallCrack: PropShapes::WallCrack(m); break;
	case PropKind::Seaside: PropShapes::Seaside(m); break;
	case PropKind::Bridge: PropShapes::Bridge(m); break;
	case PropKind::Plains: PropShapes::Plains(m); break;
	case PropKind::Arches: PropShapes::Arches(m); break;
	case PropKind::Blocks: PropShapes::Blocks(m); break;
	case PropKind::Stem: PropShapes::Stem(m); break;
	case PropKind::Couple: PropShapes::Couple(m); break;
	case PropKind::Dog: PropShapes::Dog(m); break;
	case PropKind::Cottage: PropShapes::Cottage(m); break;
	case PropKind::Count: break;
	}
	return m.Mesh.Result();
}
}
