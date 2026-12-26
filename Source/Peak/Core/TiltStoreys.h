// The rest of the angled part, storey by storey: 9 with the crack, 7 where the middle of the two above lies in a heap, the lift shaft
// from there to 5, and 5 to 2, where the low corner lies in the street. A part of CityLayout, after TiltLayout.h. Bare rooms only.
#pragma once

#include "TiltLayout.h"
#include "Rooms/TiltedStoreys.h"
#include "WayPoints.h"

namespace PeakCore
{
/** Empties a storey of the angled part and lays its floor again. The middle has fallen in, or it is where that came down. */
inline void CityLayout::OpenTilted(int k, bool fallen)
{
	ClearFloor(Region::Wreck, k);
	FillHoles(Region::Wreck, k, Surface::Concrete);
	if (fallen)
	{
		TakeTiles(k, -400, 400, -400, 400);
	}
}

/** Takes the tiles of a storey of Cedar whose middles lie between these lines. */
inline void CityLayout::TakeTiles(int k, double fromX, double toX, double fromY, double toY, Region where)
{
	const Frame g = FloorOf(where, k);
	const auto goes = [&](const Block& b)
	{
		const Vec3 p = g.ToLocal(b.Box.Origin);
		return b.When != Moment::Before && std::fabs(b.Half.x - Tile * 0.5) < 1 && std::fabs(b.Half.y - Tile * 0.5) < 1 && std::fabs(p.z + SlabThickness * 0.5) < 1 && p.x > fromX && p.x < toX && p.y > fromY && p.y < toY;
	};
	Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), goes), Blocks.end());
}

/** Takes the slab away that hangs down to this storey of Cedar, and closes the hole it came from. */
inline void CityLayout::DropHangingSlab(int k)
{
	const Frame g = FloorOf(Region::Wreck, k);
	const auto hangs = [&](const Vec3& world)
	{
		const Vec3 p = g.ToLocal(world);
		return p.z > 1.0 && p.z < StoreyHeight - 1.0 && std::fabs(p.x) < HalfWidth && std::fabs(p.y) < HalfWidth;
	};
	Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), [&](const Block& b) { return b.Material == Surface::DarkConcrete && std::fabs(b.Half.x - 438.6) < 1.0 && std::fabs(b.Half.y - (Tile * 0.5 - 30)) < 1 && hangs(b.Box.Origin); }), Blocks.end());
	Slabs.erase(std::remove_if(Slabs.begin(), Slabs.end(), [&](const FallenSlab& s) { return !s.Crossing && hangs(s.At.ToWorld({s.Length * 0.5, 0, 0})); }), Slabs.end());
	Nodes.erase(std::remove_if(Nodes.begin(), Nodes.end(), [&](const NavNode& n) { return n.Where == Region::Wreck && n.Storey == k && hangs(n.Position); }), Nodes.end());
	const bool odd = (k + 1) % 2 == 1;
	for (const int j : {odd ? 3 : 1, odd ? 4 : 2})
	{
		const double x = TileStart(odd ? 4 : 1), y = TileStart(j);
		Add(g, {x, y, StoreyHeight - SlabThickness}, {x + Tile, y + Tile, StoreyHeight}, Surface::Concrete);
	}
}

/** What is left of the middle of a storey: it fell on the one below, or is stuck between the rims. */
inline void CityLayout::FillMiddle(int k, unsigned seed, bool lands, int down)
{
	RubbleBoxes boxes;
	FallenMiddle(FloorOf(Region::Wreck, k), seed, lands, down, Outdoor, &boxes);
	const size_t made = Blocks.size();
	for (const RubbleBox& box : boxes)
	{
		Add(box.At, box.Half * -1.0, box.Half, Surface::Rubble);
	}
	Hide(made);
}

/** The crack in the low wall of Cedar, from storey 9 up to 11: its tiles go, and the edges are torn. */
inline void CityLayout::OpenCrack()
{
	const Frame g = FloorOf(Region::Wreck, LedgeStorey);
	const auto gone = [&](const Vec3& world, double least)
	{
		const Vec3 p = g.ToLocal(world);
		const double up = p.z / StoreyHeight;
		return p.y < -1150 && p.y > -1260 && up > 0.0 && up < 3.0 && std::fabs(p.z - std::round(up) * StoreyHeight) > least && p.x > -400 && p.x < (up < 1 ? 400 : 800);
	};
	Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), [&](const Block& b) { return b.When != Moment::Before && b.Half.z > 15 && b.Half.z < 200 && Dot(b.Box.Z, g.Z) > 0.999 && gone(b.Box.Origin, 8.0); }), Blocks.end());
	Walls.erase(std::remove_if(Walls.begin(), Walls.end(), [&](const WallTile& t) { return gone(t.At.ToWorld({200, 0, 150}), 0.0); }), Walls.end());
	RubbleBoxes boxes;
	const Frame line{g.ToWorld({0, -HalfWidth, 0}), g.X * -1.0, g.Y * -1.0, g.Z};
	TornCrack(line, {{{-400, 400, -400, 200}, {-800, 400, -440, 190}, {-800, 400, -640, 60}}, -520, -300}, 91, Outdoor, &boxes);
	const size_t made = Blocks.size();
	for (const RubbleBox& box : boxes)
	{
		Add(box.At, box.Half * -1.0, box.Half, Surface::Rubble);
	}
	Hide(made);
}

/** Points on a slab one walks on and just before its ends, in three rows: where it leans, a body keeps to one side. */
inline void CityLayout::WalkSlab(const Frame& slab, double length, Region where, int k)
{
	const Vec3 up = FrameOf(where, k).Z, along = Normalized(slab.X - up * Dot(slab.X, up));
	for (const double aside : {-85.0, 0.0, 85.0})
	{
		for (const double t : {0.05, 0.28, 0.5, 0.72, 0.95})
		{
			AddNode(slab.ToWorld({length * t, aside, 0}), where, k);
		}
		AddNode(slab.ToWorld({0, aside, 0}) - along * 70.0, where, k);
		AddNode(slab.ToWorld({length, aside, 0}) + along * 70.0, where, k + 1);
	}
}

/** Hangs two tiles of the storey above down to this one, along y: from its foot upwards. */
inline void CityLayout::HangTilted(int k, double x, double foot, double top, Region where)
{
	TakeTiles(k + 1, x - 199, x + 199, std::min(foot, top), std::max(foot, top), where);
	const double way = top > foot ? 1.0 : -1.0, run = std::fabs(top - foot), angle = Exact::Atan2(StoreyHeight, run);
	const Frame g = FloorOf(where, k);
	Frame slab;
	slab.Origin = g.ToWorld({x, foot, 0});
	slab.X = g.Y * (way * Exact::Cos(angle)) + g.Z * Exact::Sin(angle);
	slab.Y = g.X * -way;
	slab.Z = Cross(slab.X, slab.Y);
	AddSlab(slab, Exact::Hypot(run, StoreyHeight), Tile * 0.5 - 30.0, Surface::DarkConcrete);
	WalkSlab(slab, Exact::Hypot(run, StoreyHeight), where, k);
}

/** Points to walk on all over a storey. Those nobody gets to drop out when they are joined. */
inline void CityLayout::WalkTilted(int k)
{
	const Frame g = FloorOf(Region::Wreck, k);
	for (double x = -1080; x <= 1080; x += 180)
	{
		for (double y = -1080; y <= 1080; y += 180)
		{
			AddNode(g.ToWorld({x, y, 0}), Region::Wreck, k);
		}
	}
}

/** Points along the middle of a loose room, from one end to the other. */
inline void CityLayout::WalkThrough(const BentRoom& s, int k, bool alongY, double aside)
{
	const double reach = (alongY ? s.Deep : s.Wide) * 0.5 - 25;
	for (const double t : {-1.0, -0.4, 0.4, 1.0})
	{
		AddNode(s.At.ToWorld(alongY ? Vec3{aside, t * reach, 0} : Vec3{t * reach, aside, 0}), Region::Wreck, k);
	}
}

/** A lift shaft of Cedar, seen from storey k: one tile, walls all round, with a way in through its high wall where that is asked for. */
inline void CityLayout::WallShaft(int k, bool door, bool floor)
{
	const Frame g = FloorOf(Region::Wreck, k);
	constexpr double Top = StoreyHeight - SlabThickness, X0 = 800, X1 = 1176, Y0 = -400, Y1 = 0;
	const auto inside = [&](const Vec3& world, double low)
	{
		const Vec3 p = g.ToLocal(world);
		return p.x > X0 - 7 && p.x < X1 && p.y > Y0 - 7 && p.y < Y1 + 7 && p.z > low && p.z < Top;
	};
	const auto goes = [&](const Block& b)
	{
		const bool column = b.Material == Surface::Concrete && std::fabs(b.Half.x - 25) < 0.1 && std::fabs(b.Half.y - 25) < 0.1;
		return b.When != Moment::Before && !column && inside(b.Box.Origin, 0.0);
	};
	Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), goes), Blocks.end());
	Nodes.erase(std::remove_if(Nodes.begin(), Nodes.end(), [&](const NavNode& n) { return inside(n.Position, -20.0); }), Nodes.end());
	if (!floor)
	{
		TakeTiles(k, X0, HalfWidth, Y0, Y1);
	}
	const auto wall = [&](const Vec3& lo, const Vec3& hi) { Add(g, lo, hi, Surface::Concrete); };
	const double low = floor ? 0.0 : -SlabThickness;
	wall({X0 - 6, Y0 - 6, low}, {X1, Y0 + 6, Top});
	wall({X0 - 6, Y1 - 6, low}, {X1, Y1 + 6, Top});
	if (door)
	{
		if (!floor)
		{
			wall({X0 - 6, Y0 + 6, low}, {X0 + 6, Y1 - 6, 0});
		}
		wall({X0 - 6, Y0 + 6, 268}, {X0 + 6, Y1 - 6, Top}); // the doors and the wall between them are gone
	}
	else
	{
		wall({X0 - 6, Y0 + 6, low}, {X0 + 6, Y1 - 6, Top});
	}
}

/** What fell down the shaft got stuck across it, and that is a way from this storey down past the next to the one after. */
inline void CityLayout::ClimbShaft(int k)
{
	const Frame g = FloorOf(Region::Wreck, k);
	// Round and round along its walls: gently on the two sides that lean downhill, steeply on the others, with a level piece in every corner.
	struct Leg { double X0, Y0, Z0, X1, Y1, Z1, Half; };
	static constexpr Leg Legs[] = {
		{806, -80, -3, 924, -80, -3, 72}, {920, -80, -3, 1062, -80, -62, 72}, {1058, -80, -62, 1176, -80, -62, 72}, // away from the door
		{1117, -150, -62, 1117, -252, -104, 58}, {1058, -322, -104, 1176, -322, -104, 72}, {1062, -322, -104, 918, -322, -320, 72}, {806, -322, -320, 922, -322, -320, 72},
		{898, -252, -320, 898, -148, -470, 92}, {806, -80, -470, 990, -80, -470, 72}, {986, -80, -470, 1062, -80, -502, 72}, {1058, -80, -502, 1176, -80, -502, 72},
		{1117, -150, -502, 1117, -252, -544, 58}, {1058, -322, -544, 1176, -322, -544, 72}, {1062, -322, -544, 945, -322, -720, 72}};
	for (const Leg& leg : Legs)
	{
		const Vec3 a = g.ToWorld({leg.X0, leg.Y0, leg.Z0}), b = g.ToWorld({leg.X1, leg.Y1, leg.Z1});
		const Vec3 low = b.z < a.z ? b : a, high = b.z < a.z ? a : b;
		Frame slab;
		slab.Origin = low;
		slab.X = Normalized(high - low);
		slab.Y = Normalized(Cross(g.Z, slab.X));
		slab.Z = Cross(slab.X, slab.Y);
		AddSlab(slab, Length(high - low), leg.Half, Surface::DarkConcrete);
		AddNode((a + b) * 0.5 + g.X * (leg.X0 < 900 ? 34.0 : 0.0) + g.Y * (leg.Y0 > -100 ? -28.0 : 0.0), Region::Wreck, k);
	}
}

/** The shaft leans as the tower does. It leads from storey 7 to storey 5, and nothing else does. */
inline void CityLayout::BuildTiltedShaft()
{
	WallShaft(6, false, false); // 7 and 5 wall it themselves
	ClimbShaft(7);
}

/** Cedar 9: one comes in through the crack, and has to go up first. The other half is reached from above. */
inline void CityLayout::BuildCrackStorey()
{
	constexpr int K = LedgeStorey;
	constexpr double None = BentRoom::NoDoor;
	const Frame g = FloorOf(Region::Wreck, K);
	OpenTilted(K, false);
	OpenCrack();
	TakeTiles(K, -400, 0, -400, 400);
	HangTilted(K, 1000, 800, 0);
	AddWall(g, false, -400, 0, 1175);
	AddWall(g, false, 30, -1175, -400);
	AddWall(g, true, -400, -400, 30, {}, Surface::Drywall);
	AddWall(g, true, 380, -1175, -400, {{-770, 220}});
	AddWall(g, true, -400, 400, 1175, {{735, 220}});
	AddWall(g, false, 420, -1175, -400, {{-800, 220}});
	AddWall(g, true, 400, 480, 1175, {{960, 230}});
	BentRoom room{Rolled(Place(g, {-20, 850, 22}, -24.0 * DegToRad), -12.0, 0.0), 520, 460, 250, {0, 0, None, None}, {250, 210, 250, 120}, 214, false, "PaintSage", "FloorOak", "PlasterPeeling",
		-800, 400, 800, 1200, {false, false, true, false}, "FloorOak"};
	TakeBent(K, room);
	RoomKit kit = KitFor(Region::Wreck, K);
	AddBentRoom(K, room, kit, 910);
	WalkThrough(room, K, false, -30);
	Rooms::FurnishCedar9(kit);
	Rooms::CoverCracks(kit, Joints, K, [](double x, double y) { return x > 380 && y < 0 ? Rooms::Cover::None : Rooms::Cover::Boards; });
	WalkTilted(K);
}

/** Cedar 7: the middle of the storeys above came to rest here and burns. */
inline void CityLayout::BuildHeapStorey()
{
	constexpr int K = 7;
	constexpr double None = BentRoom::NoDoor;
	const Frame g = FloorOf(Region::Wreck, K);
	OpenTilted(K, false);
	for (const int j : {3, 4}) // no way down to 6 here
	{
		Add(g, {400, TileStart(j), -SlabThickness}, {800, TileStart(j) + Tile, 0}, Surface::Concrete);
	}
	AddFire(g.ToWorld({360, -60, 0}), 80);
	AddFire(g.ToWorld({-60, -390, 0}), 60);
	AddCollapse(g, {60, -1170, 0}, {330, -420, 0}, 702);
	AddWall(g, true, 380, -1175, -420);
	AddWall(g, false, 420, -1175, 0, {{-985, 230}, {-600, 210}});
	AddWall(g, true, -400, 430, 1175, {{615, 210}, {965, 210}});
	AddWall(g, false, 790, -1175, -400, {{-770, 220}});
	AddWall(g, true, 420, 420, 1175, {{560, 210}, {920, 230}});
	AddWall(g, false, 470, 420, 1175, {{620, 230}});
	BentRoom side{Rolled(Place(g, {-985, -170, 4}, 0.0), 6.0, -13.0), 236, 420, 240, {None, None, 0, 0}, {240, 200, 240, 240}, 220, true, "WallpaperLeaves", "CarpetHotel", "PlasterPeeling",
		-1200, -400, -800, 400, {true, false, false, false}, "FloorOak"};
	TakeBent(K, side);
	BentRoom bed{Rolled(Place(g, {10, 850, 26}, 14.0 * DegToRad), -13.0, 0.0), 560, 460, 250, {-20, -20, None, None}, {250, 250, 190, 120}, 214, false, "WallpaperLeaves", "CarpetHotel", "PlasterPeeling",
		-800, 400, 800, 1200, {false, false, false, true}, "FloorOak"};
	TakeBent(K, bed);
	WallShaft(K, true, false); // before the floor is laid, or it would cover the hole
	RoomKit kit = KitFor(Region::Wreck, K);
	AddBentRoom(K, side, kit, 710);
	WalkThrough(side, K, true, 35);
	AddBentRoom(K, bed, kit, 720);
	WalkThrough(bed, K, false, -45);
	Rooms::FurnishCedar7(kit);
	Rooms::CoverCracks(kit, Joints, K, [](double x, double y) { return x > 380 && y < -420 ? Rooms::Cover::None : Rooms::Cover::Boards; });
	WalkTilted(K);
}

/** Cedar 5: out of the shaft, and all the way round to the slab on the high side. */
inline void CityLayout::BuildCorridorStorey()
{
	constexpr int K = 5;
	constexpr double None = BentRoom::NoDoor;
	const Frame g = FloorOf(Region::Wreck, K);
	OpenTilted(K, true);
	DropHangingSlab(K);
	DropHangingSlab(K - 1); // it hangs the other way round here
	HangTilted(K - 1, 600, 0, 800);
	AddWall(g, false, 6, 800, 1175);
	AddWall(g, false, -420, -400, 800, {{-150, 210}, {620, 230}});
	AddWall(g, false, -800, -400, 1175, {{-130, 210}, {930, 220}});
	AddWall(g, true, -420, -800, 430, {{-620, 210}});
	AddWall(g, false, -20, -1175, -420, {{-980, 220}, {-640, 210}});
	AddWall(g, false, 430, -1175, -420, {{-840, 230}});
	AddWall(g, true, -400, 430, 1175, {{690, 220}});
	AddWall(g, true, 390, 800, 1175, {{960, 220}});
	BentRoom gutter{Rolled(Place(g, {-30, -1012, 6}, 0.0), 12.0, 0.0), 640, 236, 240, {0, 0, None, None}, {240, 240, 240, 240}, 226, true, "PaintSage", "CarpetHotel", "PlasterPeeling",
		-800, -1200, 800, -400, {false, false, false, true}, "CarpetHotel"};
	TakeBent(K, gutter);
	BentRoom room{Rolled(Place(g, {-20, 850, 24}, 34.0 * DegToRad), -10.0, 0.0), 470, 430, 250, {-20, -20, None, None}, {250, 200, 250, 110}, 214, false, "PaintWarm", "FloorOak", "PlasterPeeling",
		-800, 400, 800, 1200, {false, false, true, false}, "FloorOak"};
	TakeBent(K, room);
	WallShaft(K, true, true);
	RoomKit kit = KitFor(Region::Wreck, K);
	AddBentRoom(K, gutter, kit, 510);
	WalkThrough(gutter, K, false, -40);
	AddBentRoom(K, room, kit, 520);
	WalkThrough(room, K, false, -40);
	FillMiddle(K, 85, false, 1);
	Rooms::FurnishCedar5(kit);
	Rooms::CoverCracks(kit, Joints, K, [](double, double y) { return y > 400 ? Rooms::Cover::Boards : Rooms::Cover::None; });
	WalkTilted(K);
}

/** Cedar 4: two ways round the hole, and a room on the low side that swung back. */
inline void CityLayout::BuildRingStorey()
{
	constexpr int K = 4;
	constexpr double None = BentRoom::NoDoor;
	const Frame g = FloorOf(Region::Wreck, K);
	OpenTilted(K, true);
	AddWall(g, false, -420, -400, 800, {{-110, 210}, {600, 230}});
	AddWall(g, true, 390, -1175, -420, {{-800, 230}});
	AddWall(g, true, -400, -1175, -420, {{-980, 220}});
	AddWall(g, true, 820, 0, 1175, {{960, 220}});
	AddWall(g, false, 420, -1175, 400, {{-960, 220}, {-600, 210}, {60, 210}});
	AddWall(g, true, -400, 430, 1175, {{640, 210}, {980, 210}});
	BentRoom level{Rolled(Place(g, {0, -830, 26}, -16.0 * DegToRad), -13.0, 0.0), 540, 450, 250, {-20, -20, None, None}, {250, 250, 210, 120}, 210, false, "WallpaperLeaves", "CarpetHotel", "PlasterPeeling",
		-400, -1200, 400, -400, {false, false, true, false}, "FloorTilesGrey"};
	TakeBent(K, level);
	BentRoom steep{Rolled(Place(g, {180, 860, 22}, 8.0 * DegToRad), 0.0, -12.0), 560, 420, 250, {-20, -20, None, None}, {190, 250, 250, 120}, 214, false, "PaintOffice", "CarpetOfficeTiles", "PlasterPeeling",
		-400, 400, 800, 1200, {false, false, false, true}, "CarpetOfficeTiles"};
	TakeBent(K, steep);
	RoomKit kit = KitFor(Region::Wreck, K);
	AddBentRoom(K, level, kit, 410);
	WalkThrough(level, K, false, -45);
	AddBentRoom(K, steep, kit, 420);
	WalkThrough(steep, K, false, -40);
	FillMiddle(K, 84, false, 0);
	Rooms::FurnishCedar4(kit);
	Rooms::CoverCracks(kit, Joints, K, [](double, double y) { return y > 400 ? Rooms::Cover::Tiles : Rooms::Cover::None; });
	WalkTilted(K);
}

/** Cedar 3: the street already lies outside its low corner, but the way there is one storey further down. */
inline void CityLayout::BuildLowStorey()
{
	constexpr int K = 3;
	constexpr double None = BentRoom::NoDoor;
	const Frame g = FloorOf(Region::Wreck, K);
	OpenTilted(K, true);
	DropHangingSlab(K - 1); // it ended in the rubble of the street
	TakeTiles(K, 400, 800, 0, 1200);
	Add(g, {400, 865, -SlabThickness}, {800, 1200, 0}, Surface::Concrete);
	HangTilted(K - 1, 572, 185, 865); // clear of the heap in the street, which reaches in here
	AddCollapse(g, {60, -1170, 0}, {330, -420, 0}, 703);
	AddFire(g.ToWorld({20, -700, 0}), 60);
	AddWall(g, true, 380, -1175, -420);
	AddWall(g, false, -1150, -1175, 60); // boarded up, or one would climb out of the windows here
	AddWall(g, false, 40, -1175, -420, {{-960, 240}});
	AddWall(g, false, 640, -1175, -400, {{-950, 220}, {-590, 210}});
	AddWall(g, true, -400, 430, 1175, {{615, 210}, {930, 220}});
	AddWall(g, true, 396, 0, 1175, {{950, 220}});
	AddWall(g, false, -8, 400, 1175);
	AddWall(g, true, 812, 0, 1175);
	BentRoom gutter{Rolled(Place(g, {-930, 340, 8}, 0.0), 0.0, 13.0), 236, 500, 240, {None, None, 0, 0}, {240, 240, 240, 240}, 220, true, "PaintBlueGrey", "FloorTilesGrey", "PlasterPeeling",
		-1200, 0, -400, 800, {false, true, false, false}, "FloorTilesGrey"};
	TakeBent(K, gutter);
	BentRoom steep{Rolled(Place(g, {-45, 850, 24}, -20.0 * DegToRad), 9.0, 0.0), 520, 440, 250, {-20, -20, None, None}, {250, 220, 250, 120}, 216, false, "PaintWarm", "FloorOak", "PlasterPeeling",
		-800, 400, 400, 1200, {false, false, true, false}, "FloorOak"};
	TakeBent(K, steep);
	RoomKit kit = KitFor(Region::Wreck, K);
	AddBentRoom(K, gutter, kit, 310);
	WalkThrough(gutter, K, true, 45);
	AddBentRoom(K, steep, kit, 320);
	WalkThrough(steep, K, false, -40);
	Rooms::FurnishCedar3(kit);
	Rooms::CoverCracks(kit, Joints, K, [](double x, double y) { return y > 400 && x > -400 ? Rooms::Cover::Boards : Rooms::Cover::None; });
	WalkTilted(K);
}

/** Cedar 2: everything ended up here. Its low corner lies in the street, and that is the way out. */
inline void CityLayout::BuildStreetStorey()
{
	constexpr int K = 2;
	constexpr double None = BentRoom::NoDoor;
	const Frame g = FloorOf(Region::Wreck, K);
	OpenTilted(K, false);
	AddCollapse(g, {-330, -330, 0}, {150, 200, 0}, 704);
	AddFire(g.ToWorld({-240, 250, 0}), 70);
	AddFire(g.ToWorld({-380, -100, 0}), 60);
	AddWall(g, true, -400, 430, 1175, {{640, 210}, {960, 220}});
	AddWall(g, false, 0, -1175, -430, {{-840, 220}});
	BentRoom room{Rolled(Place(g, {-800, -560, 24}, 24.0 * DegToRad), 0.0, -12.0), 460, 520, 250, {None, None, 0, 0}, {210, 120, 250, 250}, 214, false, "PaintBlueGrey", "FloorTilesGrey", "PlasterPeeling",
		-1200, -1200, -400, 0, {true, false, false, false}, "FloorTilesGrey"};
	TakeBent(K, room);
	RoomKit kit = KitFor(Region::Wreck, K);
	AddBentRoom(K, room, kit, 210);
	WalkThrough(room, K, true, 35);
	Rooms::FurnishCedar2(kit);
	WalkTilted(K);
	// Out over a slab that slid off the heap, down to the street.
	const Vec3 top = g.ToWorld({-1050, -1165, -2}), beyond = g.ToWorld({-1050, -2300, 0});
	AddSlope(top, {beyond.x, beyond.y, -12}, 150, Surface::Rubble, false);
	for (const double t : {0.02, 0.3, 0.6, 0.9})
	{
		AddNode(top + (Vec3{beyond.x, beyond.y, -12} - top) * t, Region::Wreck, K);
	}
	AddNode({beyond.x + (beyond.x - top.x) * 0.1, beyond.y + (beyond.y - top.y) * 0.1, -14}, Region::Street, 0);
}

inline void CityLayout::BuildTiltedStoreys()
{
	Stage = Moment::After;
	BuildCrackStorey();
	BuildHeapStorey();
	BuildCorridorStorey();
	BuildRingStorey();
	BuildLowStorey();
	BuildStreetStorey();
	BuildTiltedShaft();
	for (const WayPoint& p : WayPoints)
	{
		AddNode(FloorOf(Region::Wreck, p.Storey).ToWorld({p.X, p.Y, p.Z}), Region::Wreck, p.Storey);
	}
	Stage = Moment::Always;
}
}
