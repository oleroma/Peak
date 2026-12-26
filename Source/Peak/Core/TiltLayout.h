// The angled part: what fills the lower half of the fallen tower, which leans by 23 degrees towards +x and -y of its own frame.
// The middle of every storey has fallen in, and one goes round it on the high side or on the low one. Some rooms broke loose and
// lie at angles of their own. A part of CityLayout. Only the shells: Rooms/ says what lies in them.
#pragma once

#include "Rooms/TiltedFlats.h"
#include "TowerTorn.h"

namespace PeakCore
{
/** A room that broke loose: a floor with walls, and a ceiling where there is still one. */
struct LooseShell
{
	Frame At;                 // the middle of its floor, on top
	double Wide, Deep, High;  // inside, along x, y and z
	double Doors[4];          // middle of the gap in the walls at -x, +x, -y and +y, along the wall. NoDoor where there is none
	double Low[4];            // how high these walls still are
	double DoorWide;          // the steeper it lies, the wider: people stand upright in it
	bool Ceiling;
	const char* Walls;
	const char* Floor;
	const char* Outside;
	static constexpr double NoDoor = 1e6, Thick = 11.0;
};

/** Where a loose room was torn out of the building: an edge of its floor or the top of one of its walls. TornLayout.h breaks it. */
struct LooseRim
{
	Vec3 From, To; // along the edge, on the side one sees from the room: the top of the floor, the inner face of the wall
	Vec3 Out;      // away from what is left: sideways for a floor, up for a wall
	Vec3 Face;     // what one sees of it from the room: up for a floor, into the room for a wall
	double Thick;  // from there to the other side
	bool Wall;
	int Storey;
};

/** Turns a frame about its x, then about its y axis, in degrees. */
inline Frame Rolled(const Frame& f, double aboutX, double aboutY)
{
	const double a = aboutX * DegToRad, b = aboutY * DegToRad;
	const Frame g{f.Origin, f.X, f.Y * Exact::Cos(a) + f.Z * Exact::Sin(a), f.Z * Exact::Cos(a) - f.Y * Exact::Sin(a)};
	return {g.Origin, g.X * Exact::Cos(b) - g.Z * Exact::Sin(b), g.Y, g.Z * Exact::Cos(b) + g.X * Exact::Sin(b)};
}

inline void CityLayout::AddLooseShell(const LooseShell& s, RoomKit& kit)
{
	const double x = s.Wide * 0.5, y = s.Deep * 0.5, t = LooseShell::Thick, half = s.DoorWide * 0.5;
	const int storey = static_cast<int>(std::floor(Wreck.ToLocal(s.At.Origin).z / StoreyHeight + 0.3));
	const auto rim = [&](const Vec3& from, const Vec3& to, const Vec3& out, const Vec3& face, double thick, bool wall)
	{
		const auto way = [&](const Vec3& v) { return s.At.X * v.x + s.At.Y * v.y + s.At.Z * v.z; };
		Rims.push_back({s.At.ToWorld(from), s.At.ToWorld(to), way(out), way(face), thick, wall, storey});
	};
	for (const double side : {-1.0, 1.0})
	{
		rim({side * (x + t), -side * (y + t), 0}, {side * (x + t), side * (y + t), 0}, {side, 0, 0}, {0, 0, 1}, 16, false);
		rim({side * (x + t), side * (y + t), 0}, {-side * (x + t), side * (y + t), 0}, {0, side, 0}, {0, 0, 1}, 16, false);
	}
	const size_t made = Blocks.size();
	const auto plate = [&](const Vec3& lo, const Vec3& hi, const char* top, const char* under)
	{
		Add(s.At, lo, hi, Surface::Concrete);
		kit.Board(under, s.At, lo, {hi.x, hi.y, hi.z - 1.0});
		kit.Board(top, s.At, {lo.x, lo.y, hi.z - 1.0}, hi);
	};
	plate({-x - t, -y - t, -16}, {x + t, y + t, 0}, s.Floor, "ConcreteFracture");
	if (s.Ceiling)
	{
		const Vec3 lo{-x - t, -y - t, s.High}, hi{x + t, y + t, s.High + 12};
		Add(s.At, lo, hi, Surface::Concrete);
		kit.Board("ConcreteFracture", s.At, {lo.x, lo.y, lo.z + 1}, hi);
		kit.Board("CeilingWhite", s.At, lo, {hi.x, hi.y, lo.z + 1});
	}
	for (int side = 0; side < 4; ++side)
	{
		const bool alongY = side < 2;
		const double out = side % 2 == 0 ? -1.0 : 1.0, reach = alongY ? y : x + t, face = alongY ? x : y, door = s.Doors[side], high = s.Low[side];
		const auto piece = [&](double from, double to, double low, double top)
		{
			if (to - from < 1 || top - low < 1)
			{
				return;
			}
			const auto box = [&](double near, double far, const char* finish)
			{
				const double a = std::min(near * out, far * out), b = std::max(near * out, far * out);
				const Vec3 lo = alongY ? Vec3{a, from, low} : Vec3{from, a, low}, hi = alongY ? Vec3{b, to, top} : Vec3{to, b, top};
				if (finish)
				{
					kit.Board(finish, s.At, lo, hi);
				}
				else
				{
					Add(s.At, lo, hi, Surface::Drywall);
				}
			};
			if (!s.Ceiling || top < s.High - 1)
			{
				const Vec3 a = alongY ? Vec3{face * out, from, top} : Vec3{from, face * out, top}, b = alongY ? Vec3{face * out, to, top} : Vec3{to, face * out, top};
				rim(a, b, {0, 0, 1}, alongY ? Vec3{-out, 0, 0} : Vec3{0, -out, 0}, t, true);
			}
			box(face, face + t, nullptr);
			box(face, face + 1.2, s.Walls);
			box(face + 1.2, face + t, s.Outside);
		};
		if (door > LooseShell::NoDoor * 0.5)
		{
			piece(-reach, reach, 0, high);
			continue;
		}
		piece(-reach, door - half, 0, high);
		piece(door + half, reach, 0, high);
		piece(door - half, door + half, 212, high);
	}
	Hide(made);
}

/** Cedar 8, the first storey below the ledge: flats on the high side, a small office on the low one. */
inline void CityLayout::BuildTiltedFlats()
{
	constexpr int K = TiltedStorey;
	constexpr double None = LooseShell::NoDoor;
	Stage = Moment::After;
	// The slab that came down from the storey above is the way in.
	const auto above = [&](const Block& b)
	{
		const Vec3 p = Wreck.ToLocal(b.Box.Origin);
		return std::fabs(b.Half.x - Tile * 0.5) < 1 && std::fabs(b.Half.y - Tile * 0.5) < 1 && std::fabs(p.z - (K + 1) * StoreyHeight + SlabThickness * 0.5) < 1 && p.x > 400 && p.x < 800 && p.y > 0 && p.y < 800;
	};
	Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), above), Blocks.end());
	EmitHangingSlab(K);
	ClearFloor(Region::Wreck, K);
	const Frame g = FloorOf(Region::Wreck, K);
	// The middle fell on the storey below.
	const auto middle = [&](const Block& b)
	{
		const Vec3 p = g.ToLocal(b.Box.Origin);
		return std::fabs(b.Half.x - Tile * 0.5) < 1 && std::fabs(b.Half.y - Tile * 0.5) < 1 && std::fabs(p.z + SlabThickness * 0.5) < 1 && std::fabs(p.x) < 400 && std::fabs(p.y) < 400;
	};
	Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), middle), Blocks.end());

	// The high side: a landing, a living room, a kitchen, a corridor.
	AddWall(g, true, 400, 560, 950); // the rest of it lies on the floor
	AddWall(g, true, -400, 640, 940);
	AddWall(g, false, 560, -400, 400, {{225, 200}});
	AddWall(g, false, 640, -1175, -400, {{-960, 230}, {-625, 200}});
	AddWall(g, true, -790, 90, 640);
	// The low side: a hall, an office, two small rooms.
	AddWall(g, true, 800, -590, 330, {{-35, 200}});
	AddWall(g, false, -590, 400, 1175, {{935, 200}});
	AddWall(g, false, -560, -400, 400, {{35, 200}});
	AddWall(g, true, 0, -1175, -560, {{-935, 200}});
	AddWall(g, true, -400, -1175, -800, {{-960, 200}});
	AddWall(g, false, -780, -1175, -800, {{-1010, 200}});
	AddWall(g, false, -200, -1175, -800, {{-1010, 200}});

	AddWalk(g, Region::Wreck, K, {{600, 900}, {600, 1085}, {480, 1035}, {-460, 1035}, {-700, 950}, {-1000, 900}, {-980, 700}, {-985, 40}, {-800, 40}, {-640, 40}, {-600, 560}, {-600, 300},
		{980, 900}, {1000, 700}, {1000, 200}, {1000, -300}, {960, -520}, {960, -680}, {965, -890}, {375, -1085}, {250, -1000}, {90, -960}, {-120, -960}, {-330, -985}, {-560, -985}, {-1000, -900}, {-1000, -650}, {-1000, -300}, {-1000, -90}, {600, -300}, {600, -60}, {920, -60}, {60, -680}, {60, -480}});

	RoomKit kit = KitFor(Region::Wreck, K);
	// The living room swung back until it stands almost straight: one looks out of it at a building that leans.
	LooseShell living{Rolled(Place(g, {0, 1098, 6}, 0.0), -14.5, 0.0), 700, 500, 260, {0, 0, 0, 0}, {250, 250, 190, 250}, 125, false, "WallpaperLeaves", "FloorOak", "BlockworkBare"};
	living.At.Origin = living.At.ToWorld({0, -living.Deep * 0.5, 0});
	living.Doors[0] = living.Doors[1] = living.Deep * 0.5 - 66;
	living.Doors[2] = living.Doors[3] = None;
	AddLooseShell(living, kit);
	// The corridor rolled over: the floor and one wall are a gutter now.
	LooseShell gutter{Rolled(Place(g, {-890, 365, 4}, 0.0), 0.0, 15.0), 230, 520, 236, {None, None, 0, 0}, {236, 236, 236, 236}, 216, true, "PaintSage", "CarpetHotel", "BlockworkBare"};
	gutter.At.Origin = gutter.At.ToWorld({-gutter.Wide * 0.5, 0, 0});
	gutter.Doors[2] = gutter.Doors[3] = 0.0;
	AddLooseShell(gutter, kit);
	// The office twisted and slid on towards the low corner.
	LooseShell office{Rolled(Place(g, {640, -880, 52}, 20.0 * DegToRad), 14.0, 0.0), 430, 380, 250, {-45, -45, None, None}, {236, 236, 236, 180}, 240, false, "PaintOffice", "CarpetOfficeTiles", "PlasterPeeling"};
	AddLooseShell(office, kit);
	// A piece of its slab broke off below the lower door: a step down, or people would not get past the edge.
	const Frame step = Rolled(Place(g, {425, -1050, 0}, 8.0 * DegToRad), 3.0, 4.0);
	const size_t broken = Blocks.size();
	Add(step, {-62, -95, -4}, {62, 95, 22}, Surface::Concrete);
	Hide(broken);
	kit.Board("ConcreteFracture", step, {-62, -95, -4}, {62, 95, 21});
	kit.Board("CarpetOfficeTiles", step, {-62, -95, 21}, {62, 95, 22});
	for (const LooseShell* s : {&living, &gutter, &office})
	{
		const bool along = s == &gutter;
		const double line = along ? 55.0 : s == &living ? s->Doors[0] : -95.0, reach = (along ? s->Deep : s->Wide) * 0.5 - 30;
		for (const double t : {-1.0, -0.4, 0.4, 1.0})
		{
			AddNode(s->At.ToWorld(along ? Vec3{line, t * reach, 0} : Vec3{t * reach, line, 0}), Region::Wreck, K);
		}
	}

	RoomLook flat, work;
	flat.Walls = "PaintWarm";
	flat.Bare = "PlasterCracked";
	flat.Floor = "FloorOak";
	flat.Ceiling = "CeilingWhite";
	work.Walls = "PaintOffice";
	work.Bare = "ConcreteFair";
	work.Floor = "CarpetOfficeTiles";
	work.Ceiling = "CeilingPanelsStained";
	RoomLook kitchen = flat;
	kitchen.Walls = "PaintBlueGrey";
	kitchen.Floor = "FloorTilesGrey";
	RoomLook pit = flat;
	pit.Walls = "PlasterCracked";
	pit.Floor = "FloorScreed";
	pit.Ceiling = "CeilingConcrete";
	kit.Room(400, 330, 1200, 1200, flat);
	kit.Room(-400, 560, 400, 1200, flat);
	kit.Room(-1200, 640, -400, 1200, kitchen);
	kit.Room(-1200, -200, -790, 640, flat);
	kit.Room(-790, -560, 800, 560, pit);
	kit.Room(800, -590, 1200, 330, work);
	kit.Room(0, -1200, 1200, -590, work);
	kit.Room(-1200, -1200, 0, -560, work);

	Rooms::FurnishTiltedFlats(kit, living.At, gutter.At, office.At);
	AddFire(FloorOf(Region::Wreck, K - 1).ToWorld({160, -60, 0}), 80);
	Stage = Moment::Always;
}
}
