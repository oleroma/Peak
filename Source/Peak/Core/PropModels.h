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
enum class PropFinish : uint8_t { Paint, Wood, DarkWood, Steel, Chrome, Black, White, Cloth, Paper, Window, Glass, Leaf, Soil, Concrete, Rust, RedLamp, Glow, GreenGlow, Dish, Count };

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
		{"M_Body", .014, .014, .016, .55, 0}, {"M_Body", .55, .54, .5, .38, 0}, {"M_Fabric", .13, .13, .15, .95, 0}, {"M_Body", .62, .59, .5, .9, 0},
		{"M_Body", .006, .008, .01, .06, 0}, {"M_Glass", .32, .45, .47, .06, 0}, {"M_Body", .035, .085, .028, .6, 0}, {"M_Body", .03, .021, .014, 1, 0},
		{"M_Concrete", .3, .285, .265, .95, 0}, {"M_Surface", .05, .034, .027, .95, .2}, {"M_Body", .2, .008, .006, .2, 0}, {"M_Glow", 2.2, 1.15, .42, 1, 0},
		{"M_Glow", .1, 1.1, .4, 1, 0}, {"M_Body", .66, .65, .6, .2, 0}};
	static_assert(sizeof(Looks) / sizeof(Looks[0]) == static_cast<size_t>(PropFinish::Count), "one look per finish");
	return Looks[static_cast<size_t>(finish)];
}

inline const PropLook& LookOf(PropPaint paint)
{
	static constexpr PropLook Looks[] = {
		{"M_Concrete", .36, .34, .31, .9, 0}, {"M_Concrete", .16, .155, .15, .9, 0}, {"M_Plaster", .58, .55, .48, .95, 0}, {"M_Glass", .32, .45, .47, .06, 0},
		{"M_Metal", .13, .14, .16, .45, .8}, {"M_Surface", .045, .045, .05, .7, 0}, {"M_Wood", .23, .12, .055, .6, 0}, {"M_Concrete", .27, .25, .225, 1, 0},
		{"M_Glow", 1.5, 1.25, .9, 1, 0}, {"M_Fabric", .17, .07, .06, 1, 0}, {"M_Body", .6, .59, .56, .45, 0}, {"M_Glow", 1.7, .85, .3, 1, 0}, {"M_Glow", 2, .35, .04, 1, 0},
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
	RockA, RockB, SlabPiece, BrokenWall, BrokenEdge,
	// The houses across the street, and what stands on their pavement
	HouseWindow, HouseBlind, HouseDoor, ShopFront, ShopShutter, Awning, AirUnit, Manhole, Drain, LitterBin, BusStop, Lorry,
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
		return 14000;
	case PropKind::CarDoor: case PropKind::CarLights: case PropKind::RockA: case PropKind::RockB: case PropKind::SlabPiece:
	case PropKind::Awning: case PropKind::BusStop:
		return 9000;
	case PropKind::BrokenEdge: case PropKind::WindowFrame: case PropKind::Curtain: case PropKind::PendantLamp: case PropKind::TableLamp:
		return 6000;
	case PropKind::WineGlass: case PropKind::Mug: case PropKind::PlaceSetting: case PropKind::Bottle: case PropKind::Candle: case PropKind::Laptop: case PropKind::Shoe: case PropKind::Books: case PropKind::Pot:
		return 1500;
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
	return kind <= PropKind::BurntCar || kind == PropKind::StreetLamp || kind == PropKind::RoofUnit || kind == PropKind::Lorry;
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
		{66, 85, 89, 91, 86, 98, -142, 30, -78, 143, 22, 32},   // Sedan
		{67, 86, 91, 95, 88, 104, -196, 38, -146, 147, 22, 32}, // Hatch
		{80, 96, 99, 101, 96, 88, -204, 34, -176, 152, 31, 35}, // Offroad
		{65, 85, 90, 93, 84, 104, -196, 38, -146, 145, 12, 27}}; // BurntCar, on its rims
	return Shapes[kind == PropKind::Offroad || kind == PropKind::OffroadWindows ? 2 : kind == PropKind::Hatch || kind == PropKind::HatchWindows ? 1 : kind == PropKind::BurntCar ? 3 : 0];
}

constexpr double CarAxle = 138.0, CarHalf = 222.0;

/** Half the width: the ends are drawn in, which rounds the corners of the car seen from above. */
inline double CarSide(double x)
{
	const double end = Ramp(std::fabs(x), 150.0, CarHalf);
	return 88.0 - 1.5 * Ramp(std::fabs(x), 60, 160) - 15.0 * end * end * end;
}
/** The ends bulge: the middle of a bumper is further out than its corners. */
inline double CarBow(double x, double y)
{
	const double out = Clamp(std::fabs(y) / 88.0, 0.0, 1.0);
	return x - std::copysign(1.0, x) * Ramp(std::fabs(x), 150.0, CarHalf) * 17.0 * out * out * out;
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

inline Solid CarShell(const CarShape& s, bool fine)
{
	const double arch = s.Wheel + 5.0;
	std::vector<double> stations = {-CarHalf, -CarHalf + 3, -CarHalf + 12};
	const int steps = fine ? 8 : 3;
	const auto wheel = [&](double axle)
	{
		stations.push_back(axle - arch - 0.4);
		for (int n = 0; n <= steps; ++n)
		{
			stations.push_back(axle - arch * std::cos(Pi * n / steps));
		}
		stations.push_back(axle + arch + 0.4);
	};
	wheel(-CarAxle);
	for (const double x : {-60.0, 0.0, 60.0})
	{
		stations.push_back(x);
	}
	wheel(CarAxle);
	for (const double x : {CarHalf - 12, CarHalf - 3, CarHalf})
	{
		stations.push_back(x);
	}
	std::vector<ShapeRing> rings;
	for (const double x : stations)
	{
		const double end = Ramp(std::fabs(x), CarHalf - 12, CarHalf), away = std::min(std::fabs(x - CarAxle), std::fabs(x + CarAxle));
		double low = s.Sill + 2.0 + 10.0 * end;
		if (away < arch)
		{
			low = std::max(low, s.Wheel + std::sqrt(arch * arch - away * away));
		}
		const double w = CarSide(x) - 2.0 * end, top = CarTop(s, x) - 5.0 * end, crease = std::max(Lerp(s.Sill, s.Belt, 0.42), low + 3.0), shoulder = std::max(top - 11.0, crease + 1.0);
		const Outline section = !fine ? Symmetric({{0, low}, {w, low + 1}, {w, shoulder}, {w - 6.5, top - 2}, {0, top + 2}}) : Symmetric({{0, low}, {w - 7, low}, {w - 1.5, low + 1.5}, {w, crease}, {w - 1.2, shoulder}, {w - 6.5, top - 3}, {w * 0.62, top + 0.8}, {0, top + 2}});
		ShapeRing ring;
		for (const Corner& c : section)
		{
			ring.push_back({CarBow(x, c.u), c.u, c.v});
		}
		rings.push_back(ring);
	}
	return Loft(rings);
}

/** One ring around the windows, at a share of their height. */
inline ShapeRing CarGlassRing(const CarShape& s, double up, double out)
{
	const double lean = up * (2.0 - up) * 0.35 + up * 0.65; // the sides curve in towards the roof
	const double z = Lerp(s.Belt - 2, s.Roof - 5, up), front = Lerp(s.GlassFront, s.RoofFront, up) + out, rear = Lerp(s.GlassRear, s.RoofRear, up) - out;
	const double wide = Lerp(77, 60, lean) + out, middle = Lerp(front, rear, 0.52);
	ShapeRing ring;
	for (const auto& p : {std::array<double, 2>{front, 0}, {front - 2, 0.5}, {front - 9, 0.9}, {front - 19, 1}, {middle, 1.015}, {rear + 17, 1}, {rear + 7, 0.88}, {rear + 1, 0.5}, {rear, 0}})
	{
		ring.push_back({p[0], p[1] * wide, z});
	}
	for (size_t i = 7; i >= 1; --i)
	{
		ring.push_back({ring[i].x, -ring[i].y, z});
	}
	return ring;
}

inline void CarWindows(Maker& m, PropKind kind)
{
	const CarShape& s = ShapeOf(kind);
	m.Add(Loft({CarGlassRing(s, 0, 0), CarGlassRing(s, 0.5, 0), CarGlassRing(s, 1, 0)}), PropFinish::Window, 40);
}

inline void CarWheel(Maker& m, double x, double side, double r, bool burnt)
{
	const auto place = [&](Solid solid) { return solid.Warp([&](const Vec3& p) { return Vec3{x + p.y, side * (64.0 + p.x), r + p.z}; }); };
	const double rim = r * 0.64;
	if (!m.Fine)
	{
		m.Add(place(Lathe({{0, 0}, {0, r}, {21, r}, {21, rim}, {14, 0}}, 10)), burnt ? PropFinish::Rust : PropFinish::Black);
		return;
	}
	constexpr int around = 16;
	if (!burnt)
	{
		m.Add(place(Lathe({{0, rim}, {0, r - 3}, {2.5, r}, {18, r}, {21, r - 2.5}, {21.5, rim + 2.5}, {19, rim}}, around)), PropFinish::Black);
	}
	const PropFinish metal = burnt ? PropFinish::Rust : PropFinish::Chrome;
	m.Add(place(Lathe({{13, 0}, {13, rim - 2}, {20, rim}, {20.5, rim - 1.6}, {15, rim - 4}, {14.5, 0}}, around)), burnt ? metal : PropFinish::Steel);
	for (int n = 0; n < 5; ++n)
	{
		const double a = n * 0.4 * Pi + x * 0.01;
		Solid spoke = SharpBox({15, -3.4, 2}, {19.4, 3.4, rim - 1});
		spoke.Warp([&](const Vec3& p) { return Vec3{p.x - 0.12 * p.z * 0.4, p.y * std::cos(a) + p.z * std::sin(a), p.z * std::cos(a) - p.y * std::sin(a)}; });
		m.Add(place(spoke), metal);
	}
	m.Add(place(Rod(14, 20, 4.5, 1, 10)), metal);
}

inline void Car(Maker& m, PropKind kind)
{
	const CarShape& s = ShapeOf(kind);
	const bool burnt = kind == PropKind::BurntCar;
	const PropFinish paint = burnt ? PropFinish::Rust : PropFinish::Paint, black = PropFinish::Black, trim = burnt ? PropFinish::Rust : PropFinish::Black;
	m.Add(CarShell(s, m.Fine), paint, 38);
	m.Box(black, {-205, -66, s.Sill - 3}, {205, 66, s.Sill + 32}, 0);

	// The roof and the posts that carry it.
	const ShapeRing edge = CarGlassRing(s, 1, 1.2);
	std::vector<ShapeRing> roof = {edge};
	const double centre = (s.RoofFront + s.RoofRear) * 0.5;
	for (const auto& step : {std::array<double, 2>{0.995, 1.8}, {0.93, 4.2}, {0.62, 5.8}, {0.0, 6.6}})
	{
		ShapeRing ring;
		for (const Vec3& p : edge)
		{
			ring.push_back({centre + (p.x - centre) * step[0], p.y * step[0], p.z + step[1]});
			if (step[0] == 0.0)
			{
				break;
			}
		}
		roof.push_back(ring);
	}
	m.Add(Loft(roof), paint, 45);
	const ShapeRing low = CarGlassRing(s, 0, 0.5), mid = CarGlassRing(s, 0.5, 0.5), high = CarGlassRing(s, 1, 0.5);
	const auto post = [&](size_t i, double r, PropFinish finish) { m.Pair(Wire({low[i], mid[i], high[i]}, {r, r * 0.9, r * 0.9}, {1, 0, 0}, m.Round(6)), finish, 70); };
	post(3, 3.4, paint);
	post(4, 3.0, trim);
	post(5, kind == PropKind::Sedan ? 5.5 : 5.0, paint);
	if (kind != PropKind::Sedan)
	{
		post(6, 5.0, paint);
	}

	// Seats show when the windows are gone.
	const PropFinish seat = burnt ? PropFinish::Rust : PropFinish::Cloth;
	for (const double x : {8.0, -72.0})
	{
		for (const double y : {-34.0, 34.0})
		{
			m.Box(seat, {x - 8, y - 22, s.Belt - 8}, {x + 6, y + 22, s.Belt + 20}, 5);
			m.Small(seat, {x - 8, y - 11, s.Belt + 22}, {x + 1, y + 11, s.Belt + 37}, 3);
		}
	}
	for (const double x : {-CarAxle, CarAxle})
	{
		CarWheel(m, x, 1, s.Wheel, burnt);
		CarWheel(m, x, -1, s.Wheel, burnt);
	}
	if (!m.Fine)
	{
		if (!burnt)
		{
			m.Pair(SharpBox({203, 44, s.Nose - 14}, {213, 74, s.Nose - 4}), PropFinish::Dish);
			m.Pair(SharpBox({-214, 46, s.Tail - 20}, {-203, 74, s.Tail - 8}), PropFinish::RedLamp);
		}
		return;
	}

	// Black mouldings: sills, bumpers, arches, the seams of the doors.
	const auto bowed = [](Solid solid) { return solid.Warp([](const Vec3& p) { return Vec3{CarBow(p.x, p.y), p.y, p.z}; }); };
	const auto across = [&](double x0, double x1, double wide, double z0, double z1, PropFinish finish)
	{
		std::vector<ShapeRing> rings;
		for (int n = 0; n <= 8; ++n)
		{
			const double y = wide * (n / 4.0 - 1.0);
			rings.push_back({{CarBow(x0, y), y, z0}, {CarBow(x1, y), y, z0}, {CarBow(x1, y), y, z1}, {CarBow(x0, y), y, z1}});
		}
		m.Add(Loft(rings), finish);
	};
	across(206, 223.5, 71, s.Sill + 9, s.Sill + 22, trim);
	across(-223.5, -206, 71, s.Sill + 9, s.Sill + 24, trim);
	across(212, 222.6, 44, s.Nose - 15, s.Nose - 6, black);
	m.Pair(m.Block({-94, 83, s.Sill}, {94, 88.4, s.Sill + 7}, 1.5), trim);
	for (const double axle : {-CarAxle, CarAxle})
	{
		Outline arc;
		for (int n = 0; n <= 8; ++n)
		{
			const double a = Pi * (0.04 + 0.92 * n / 8.0);
			arc.push_back({axle - (s.Wheel + 5.6) * std::cos(a), s.Wheel + (s.Wheel + 5.6) * std::sin(a)});
		}
		m.Pair(Strip(arc, 3.4, 82.5, 87.4), kind == PropKind::Offroad ? trim : paint, 70);
	}
	const auto seam = [&](double x0, double z0, double x1, double z1)
	{
		const bool upright = std::fabs(x1 - x0) < std::fabs(z1 - z0);
		const double ax = upright ? 0.35 : 0, az = upright ? 0 : 0.35;
		m.Pair(Loft({{{x0 - ax, 85, z0 - az}, {x0 + ax, 85, z0 + az}, {x0 + ax, CarSide(x0) + 0.15, z0 + az}, {x0 - ax, CarSide(x0) + 0.15, z0 - az}},
			{{x1 - ax, 83, z1 - az}, {x1 + ax, 83, z1 + az}, {x1 + ax, CarSide(x1) - 0.9, z1 + az}, {x1 - ax, CarSide(x1) - 0.9, z1 - az}}}), black);
	};
	const double middle = Lerp(s.Sill, s.Belt, 0.42);
	for (const double x : {76.0, -12.0, -92.0})
	{
		seam(x, middle, x + (x < -50 ? 5 : 0), s.Belt - 10);
		seam(x, middle, x + (x < -50 ? 12 : 0), s.Sill + 8);
	}
	if (burnt)
	{
		return;
	}
	for (const double x : {-6.0, -88.0})
	{
		m.Pair(BevelBox({x, 85, s.Belt - 15}, {x + 15, 89.3, s.Belt - 12}, 0.8), PropFinish::Chrome);
	}
	// Lamps, plates and mirrors.
	Solid lens = BevelBox({205, 40, s.Nose - 16}, {221.5, 76, s.Nose - 3}, 3);
	m.Pair(bowed(lens), PropFinish::Dish);
	Solid tail = BevelBox({-221.8, 45, s.Tail - 22}, {-204, 77, s.Tail - 8}, 2);
	m.Pair(bowed(tail), PropFinish::RedLamp);
	m.Box(PropFinish::White, {221.5, -26, s.Sill + 10}, {224.2, 26, s.Sill + 21}, 0.4);
	m.Box(PropFinish::White, {-224.2, -26, s.Sill + 26}, {-220.5, 26, s.Sill + 37}, 0.4);
	m.Pair(m.Cushion({s.GlassFront - 32, 82, s.Belt + 1}, {s.GlassFront - 22, 100, s.Belt + 14}, 4, 10, 6), paint, 70);
	m.Pair(SharpBox({s.GlassFront - 32.4, 85, s.Belt + 3}, {s.GlassFront - 31, 98, s.Belt + 12}), PropFinish::Window);
	for (const double y : {-34.0, 18.0}) // wipers
	{
		m.Pole(black, {CarBow(s.GlassFront, y) + 1, y, s.Belt}, {CarBow(s.GlassFront, y) - 11, y + 32, s.Belt + 7.5}, 0.6, 0.5, 4);
	}
}

/** An open door: hinge at the origin, the leaf runs along x with its window. */
inline void CarDoor(Maker& m)
{
	const Outline side = {{0, 32}, {96, 32}, {103, 48}, {104, 88}, {0, 88}};
	m.Add(Plate(side, -3.4, 3.4, m.Fine ? 1.6 : 0), PropFinish::Paint);
	m.Pair(m.Block({8, 2.6, 40}, {94, 4.6, 80}, 1.5), PropFinish::Cloth);
	m.Path(PropFinish::Black, {{2, 0, 88}, {42, 0, 134}, {92, 0, 137}, {103, 0, 88}}, 1.8, {0, 1, 0}, 6);
	m.Small(PropFinish::Chrome, {82, -5.2, 76}, {97, 5.2, 79}, 0.8);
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
	m.Box(cloth, {-103, 4, 7}, {103, 80, 24}, 3);
	m.Soft(cloth, {-104, 0, 6}, {104, 24, 82}, 7);
	for (const double x : {-101.0, 101.0})
	{
		m.Soft(cloth, {x - 9.5, 0, 6}, {x + 9.5, 84, 60}, 6);
	}
	for (const double x : {-46.5, 46.5})
	{
		m.Soft(cloth, {x - 47, 16, 21}, {x + 47, 85, 43.5}, 7);
		Solid back = m.Cushion({x - 45, 13, 40}, {x + 45, 33, 84}, 5);
		m.Add(back.Warp([](const Vec3& p) { return Vec3{p.x, p.y - 0.16 * (p.z - 44), p.z}; }), cloth, 70);
	}
	for (const double x : {-96.0, 96.0})
	{
		for (const double y : {10.0, 74.0})
		{
			m.Pole(PropFinish::DarkWood, {x, y, 0}, {x, y, 8}, 1.8, 2.6, 6);
		}
	}
}

/** 80 wide along x, its back at y = 65, as deep as the boxes it stands for. */
inline void Armchair(Maker& m)
{
	m.Box(PropFinish::Paint, {-36, 2, 8}, {36, 62, 26}, 3);
	m.Soft(PropFinish::Paint, {-28, -2, 22}, {28, 52, 43.5}, 5);
	Solid back = m.Cushion({-39, 44, 8}, {39, 66, 93}, 5);
	m.Add(back, PropFinish::Paint, 70);
	for (const double x : {-34.0, 34.0})
	{
		m.Soft(PropFinish::Paint, {x - 7, 0, 8}, {x + 7, 60, 59}, 5);
		m.Pole(PropFinish::DarkWood, {x, 6, 0}, {x, 6, 9}, 1.6, 2.4, 6);
		m.Pole(PropFinish::DarkWood, {x, 58, 0}, {x, 58, 9}, 1.6, 2.4, 6);
	}
}

/** Head at y = 0 against the wall, feet along y, 176 wide. The cover is thrown back on one side. */
inline void Bed(Maker& m)
{
	m.Box(PropFinish::Wood, {-88, 0, 0}, {88, 5, 96}, 1.4);
	m.Small(PropFinish::Wood, {-82, 4.5, 58}, {-3, 6.6, 91}, 1);
	m.Small(PropFinish::Wood, {3, 4.5, 58}, {82, 6.6, 91}, 1);
	m.Box(PropFinish::Wood, {-88, 5, 10}, {88, 200, 26}, 1.4);
	for (const double x : {-80.0, 80.0})
	{
		m.Box(PropFinish::Wood, {x - 4, 190, 0}, {x + 4, 198, 11}, 0.8);
	}
	Solid mattress = m.Cushion({-86, 7, 24}, {86, 199, 48}, 9);
	m.Add(mattress, PropFinish::Dish, 70);
	for (const double side : {-1.0, 1.0})
	{
		m.Add(m.Cushion({side * 44 - 33, 12, 46}, {side * 44 + 33, 54, 61}, 3.4), PropFinish::Dish, 70);
	}
	// The cover hangs over the edges in folds.
	std::vector<ShapeRing> rings;
	const int along = m.Fine ? 9 : 3, wide = m.Fine ? 12 : 6;
	for (int j = 0; j <= along; ++j)
	{
		const double t = static_cast<double>(j) / along, y = Lerp(66, 203, t);
		ShapeRing over, under;
		for (int i = 0; i <= wide; ++i)
		{
			const double u = 2.0 * i / wide - 1.0, a = std::fabs(u);
			const double x = std::copysign(a < 0.75 ? a / 0.75 * 86.0 : 86.0 + (a - 0.75) * 14.0, u);
			const double drop = a < 0.75 ? 0.0 : (a - 0.75) / 0.25 * (22 + 3.0 * std::sin(y * 0.21 + u * 2));
			const double puff = 1.8 * std::sin(x * 0.06 + y * 0.045) + 1.3 * std::sin(x * 0.031 - y * 0.09) + (j == 0 ? 2.5 : 0.0);
			over.push_back({x + (a >= 0.75 ? u * 1.5 * std::sin(y * 0.3) : 0), y + (j == 0 ? 5 * std::sin(x * 0.05) : 0), 54 + puff * (a < 0.75 ? 1 : 0.4) - drop});
			under.push_back({x * 0.97, y, 47 - drop});
		}
		over.insert(over.end(), under.rbegin(), under.rend());
		rings.push_back(over);
	}
	m.Add(Loft(rings), PropFinish::Paint, 60);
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
	m.Box(PropFinish::Wood, {-70, -35, 71}, {70, 35, 74}, 0.7);
	m.Box(PropFinish::Steel, {-68, -33, 0}, {-65, 33, 71}, 0.6);
	m.Box(PropFinish::Steel, {-65, -32, 38}, {30, -30.5, 71}, 0);
	m.Box(PropFinish::White, {30, -30, 5}, {68, 30.5, 71}, 0.8);
	m.Box(PropFinish::Black, {32, -28, 0}, {66, 28, 5}, 0);
	for (int n = 0; n < 3; ++n)
	{
		m.Small(PropFinish::White, {31, 30, 7 + n * 21.4}, {67, 32, 26.8 + n * 21.4}, 0.6);
		m.Small(PropFinish::Chrome, {42, 32, 22 + n * 21.4}, {56, 33.2, 23.4 + n * 21.4}, 0.4);
	}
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
	m.Turn(PropFinish::Dish, {0, 0, 0}, {{0, 12}, {0.8, 12.8}, {31, 17}, {34, 17.4}, {36, 17}, {36, 15.6}, {31, 15}, {31, 0}}, 18);
	m.Turn(PropFinish::Soil, {0, 0, 0}, {{30, 15}, {32, 14}, {32.4, 0}}, 10);
	Random grow(5);
	for (int stem = 0; stem < 4; ++stem)
	{
		const double a = stem * 1.7 + 0.4, tilt = 0.10 + stem * 0.05, tall = grow.Range(42, 60);
		const Vec3 foot{4 * std::cos(a), 4 * std::sin(a), 31}, up = Normalized({tilt * std::cos(a), tilt * std::sin(a), 1});
		m.Pole(PropFinish::Soil, foot, foot + up * tall, 0.9, 0.4, 5);
		for (int leaf = 0; leaf < (m.Fine ? 8 : 5); ++leaf)
		{
			const double share = m.Fine ? leaf / 7.0 : leaf / 4.0, yaw = a + leaf * 2.4, reach = Lerp(25, 14, share), rise = Lerp(0.15, 0.9, share);
			const Vec3 root = foot + up * (tall * Lerp(0.18, 1.0, share)), out = Normalized({std::cos(yaw), std::sin(yaw), rise}), side = Normalized(Cross({0, 0, 1}, out)), top = Cross(out, side);
			const auto rib = [&](double t, double w, double sink) { return ShapeRing{root + out * (reach * t) + side * w - top * (sink - 1.0), root + out * (reach * t) - top * (sink + 0.4), root + out * (reach * t) - side * w - top * (sink - 1.0), root + out * (reach * t) - top * (sink - 0.2)}; };
			m.Add(Loft({rib(0, 0.3, 0), rib(0.35, 4.6, 0.6), rib(0.7, 4.2, 3), {root + out * reach - top * 6.5}}), PropFinish::Leaf, 75);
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

/** A piece of floor from -1 to 1 in every direction, with crumbled edges and the steel showing. */
inline void SlabPiece(Maker& m)
{
	const Outline shape = Jagged(21, m.Fine ? 18 : 9, 0.16);
	Random crumble(22);
	std::vector<ShapeRing> rings;
	for (const auto& level : {std::array<double, 2>{-1.0, 0.9}, {-0.5, 0.97}, {0.55, 1.0}, {1.0, 0.95}})
	{
		ShapeRing ring;
		for (const Corner& c : shape)
		{
			const double in = level[1] * crumble.Range(0.94, 1.0);
			ring.push_back({c.u * in, c.v * in, level[0]});
		}
		rings.push_back(ring);
	}
	m.Add(Loft(rings), PropFinish::Paint, 32);
	for (int n = 0; n < 5 && m.Fine; ++n)
	{
		const double y = -0.7 + n * 0.34;
		m.Path(PropFinish::Rust, {{0.8, y, 0.1}, {1.08, y, 0.1}, {1.2 + n % 2 * 0.1, y + 0.05, n % 3 * 0.7 - 0.5}}, 0.014, {0, 1, 0}, 4);
	}
}

/** What is left of a wall, chest high: 130 along x, 28 thick, 110 high, torn along its top. */
inline void BrokenWall(Maker& m)
{
	Random tear(31);
	const int steps = m.Fine ? 16 : 7;
	std::vector<ShapeRing> rings;
	for (int n = 0; n <= steps; ++n)
	{
		const double x = -65 + 130.0 * n / steps, top = tear.Range(94, 110) - (n == 0 || n == steps ? 34 : 0), chip = tear.Range(0, 5);
		rings.push_back({{x + tear.Range(-2, 2), -14, 0}, {x + tear.Range(-2, 2), 14, 0}, {x, 14, top - 14 - chip}, {x, 9 - chip, top}, {x, -4, top - chip * 0.6}, {x, -14, top - 9}});
	}
	m.Add(Loft(rings), PropFinish::Paint, 30);
	for (int n = 0; n < 6; ++n)
	{
		const double x = -52 + n * 21.0;
		m.Path(PropFinish::Rust, {{x, 0, 88}, {x + 1, 1, 112}, {x + tear.Range(-12, 12), tear.Range(-10, 10), tear.Range(118, 138)}}, 0.75, {0, 1, 0}, 5);
	}
	for (int n = 0; n < (m.Fine ? 7 : 3); ++n)
	{
		const double r = tear.Range(4, 12), x = tear.Range(-60, 60), y = tear.Chance(0.5) ? 17.0 : -17.0;
		Solid bit = Rock(40 + static_cast<uint64_t>(n), 7, 4);
		m.Add(bit.Warp([&](const Vec3& p) { return Vec3{x + p.x * r, y + p.y * r * 0.7, r * 0.45 * (p.z + 1)}; }), PropFinish::Paint, 25);
	}
}

/** Along a floor that ends: 400 along x, the floor's surface at z = 0, its broken edge at y = 0 and the void at +y. */
inline void BrokenEdge(Maker& m)
{
	Random tear(51);
	const int steps = m.Fine ? 24 : 6;
	std::vector<ShapeRing> rings;
	for (int n = 0; n <= steps; ++n)
	{
		const double x = -200 + 400.0 * n / steps, bite = tear.Range(2, 17) + 5 * std::sin(n * 0.9), low = tear.Range(3, 24);
		rings.push_back({{x, -5, 0.4}, {x, bite * 0.55, 0.3 - tear.Range(0, 2)}, {x, bite, -6 - tear.Range(0, 5)}, {x, low, -17}, {x, low * 0.6, -26 - tear.Range(0, 3)}, {x, -5, -25.4}});
	}
	m.Add(Loft(rings), PropFinish::Paint, 28);
	for (int n = 0; n < (m.Fine ? 14 : 3); ++n)
	{
		const double x = -190 + n * (m.Fine ? 28.0 : 150.0) + tear.Range(-5, 5), out = tear.Range(24, 72), drop = tear.Chance(0.3) ? -tear.Range(20, 50) : tear.Range(-12, 9);
		if (!m.Fine)
		{
			m.Pole(PropFinish::Rust, {x, -4, -10}, {x, out, -10 + drop}, 0.9, 0.9, 5);
			continue;
		}
		m.Path(PropFinish::Rust, {{x, -4, -10}, {x, out * 0.5, -10}, {x + tear.Range(-7, 7), out * 0.85, -10 + drop * 0.35}, {x + tear.Range(-12, 12), out, -10 + drop}}, 0.8, {1, 0, 0}, 5);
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

/** A delivery lorry, 620 long, nose to +x. The back stands open and one looks into the white hold. */
inline void Lorry(Maker& m)
{
	const PropFinish skin = PropFinish::White, dark = PropFinish::Black;
	m.Box(PropFinish::Paint, {-310, -120, 92}, {130, 120, 100}, 0);
	m.Box(skin, {-310, -120, 100}, {130, -115, 320}, 0);
	m.Box(skin, {-310, 115, 100}, {130, 120, 320}, 0);
	m.Box(skin, {-310, -120, 320}, {130, 120, 326}, 0);
	m.Box(skin, {124, -115, 100}, {130, 115, 320}, 0);
	// The frame of the opening, rails along the walls and the doors, swung right back
	for (const double side : {-1.0, 1.0})
	{
		m.Box(PropFinish::Steel, {-314, side > 0 ? 112.0 : -122.0, 90}, {-308, side > 0 ? 122.0 : -112.0, 328}, 0.6);
		m.Box(skin, {-306, side > 0 ? 122.0 : -126.0, 100}, {-192, side > 0 ? 126.0 : -122.0, 320}, 0.6);
		m.Small(PropFinish::Steel, {-300, side > 0 ? 112.5 : -115.0, 168}, {120, side > 0 ? 115.0 : -112.5, 174});
		m.Small(PropFinish::Steel, {-250, side > 0 ? 126.0 : -128.0, 108}, {-247, side > 0 ? 128.0 : -126.0, 312});
		m.Box(PropFinish::RedLamp, {-315, side > 0 ? 88.0 : -110.0, 74}, {-309, side > 0 ? 110.0 : -88.0, 84}, 0.8);
	}
	m.Box(PropFinish::Steel, {-314, -112, 320}, {-308, 112, 328}, 0);
	m.Box(dark, {-314, -112, 70}, {-300, 112, 88}, 1.0);
	m.Box(dark, {-300, -38, 62}, {270, 38, 92}, 0);
	// The cab
	m.Add(Plate({{138, 48}, {306, 48}, {310, 128}, {282, 226}, {262, 242}, {138, 242}}, -108, 108, m.Fine ? 5.0 : 0.0), PropFinish::Paint, 30);
	m.Add(Plate({{308.5, 134}, {314.5, 134}, {287, 222}, {281, 222}}, -94, 94, 0), PropFinish::Window);
	for (const double side : {-1.0, 1.0})
	{
		const double y0 = side > 0 ? 106.0 : -109.5, y1 = side > 0 ? 109.5 : -106.0;
		m.Add(Plate({{182, 136}, {290, 136}, {268, 220}, {182, 220}}, y0, y1, 0), PropFinish::Window);
		m.Small(dark, {176, side > 0 ? 107.0 : -108.8, 58}, {178, side > 0 ? 108.8 : -107.0, 224});
		m.Small(dark, {292, side > 0 ? 110.0 : -128.0, 150}, {300, side > 0 ? 128.0 : -110.0, 192}, 1.5);
		m.Box(PropFinish::Glow, {306, side > 0 ? 66.0 : -96.0, 72}, {311.5, side > 0 ? 96.0 : -66.0, 88}, 1.0);
		for (const double x : {-190.0, 222.0})
		{
			m.Pole(dark, {x, side * 78, 46}, {x, side * 112, 46}, 46, 46, 18);
			m.Pole(PropFinish::Steel, {x, side * 111, 46}, {x, side * 114, 46}, 25, 21, 12);
		}
	}
	m.Box(dark, {300, -100, 44}, {313, 100, 66}, 2.0);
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
	case PropKind::CarDoor: PropShapes::CarDoor(m); break;
	case PropKind::CarDoorway: m.Add(Plate({{-52, 30}, {52, 30}, {52, 84}, {-48, 84}}, -88.7, -83, 0), PropFinish::Black); break;
	case PropKind::CarLights:
		for (const double y : {-59.0, 59.0})
		{
			m.Add(Lathe({{208, 6.4}, {213.4, 6}, {215.4, 3.4}, {216, 0}}, fine ? 12 : 6).Warp([y](const Vec3& p) { return Vec3{p.x, y + p.y * 1.7, 66 + p.z}; }), PropFinish::Glow, 80);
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
	case PropKind::RockA: m.Add(Rock(61, fine ? 12 : 7, fine ? 7 : 4), PropFinish::Paint, 24); break;
	case PropKind::RockB: m.Add(Rock(62, fine ? 11 : 7, fine ? 7 : 4), PropFinish::Paint, 24); break;
	case PropKind::SlabPiece: PropShapes::SlabPiece(m); break;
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
	case PropKind::Count: break;
	}
	return m.Mesh.Result();
}
}
