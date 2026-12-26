// The angled part: what fills the lower half of the fallen tower, which leans by 23 degrees towards +x and -y of its own frame.
// The middle of every storey has fallen in, and one goes round it on the high side or on the low one. Some rooms broke loose and
// lie at angles of their own. A part of CityLayout. Only the shells: Rooms/ says what lies in them.
#pragma once

#include "Rooms/TiltedFlats.h"
#include "BentLayout.h"
#include "TornMiddle.h"
#include "TowerTorn.h"

namespace PeakCore
{
/** Cedar 8, the first storey below the ledge: flats on the high side, a small office on the low one. */
inline void CityLayout::BuildTiltedFlats()
{
	constexpr int K = TiltedStorey;
	constexpr double None = BentRoom::NoDoor;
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

	// What is left of the bedroom's wall towards the hole.
	static constexpr double Left[][2] = {{-774, 212}, {-668, 176}, {-560, 138}, {-431, 151}, {-322, 196}, {-206, 0}};
	for (size_t n = 0; n + 1 < std::size(Left); ++n)
	{
		Add(g, {-806, Left[n][0], 0}, {-794, Left[n + 1][0], Left[n][1]}, Surface::Drywall);
	}
	// The living room swung back until it stands almost straight: one looks out of it at a building that leans.
	BentRoom living{Rolled(Place(g, {0, 1098, 6}, 0.0), -14.5, 0.0), 700, 500, 260, {0, 0, 0, 0}, {250, 250, 190, 250}, 125, false, "WallpaperLeaves", "FloorOak", "PlasterPeeling",
		-800, 400, 800, 1200, {false, false, true, false}, "FloorOak", "FloorTilesGrey"};
	living.At.Origin = living.At.ToWorld({0, -living.Deep * 0.5, 0});
	living.Doors[0] = living.Doors[1] = living.Deep * 0.5 - 66;
	living.Doors[2] = living.Doors[3] = None;
	// The corridor rolled over: the floor and one wall are a gutter now.
	BentRoom gutter{Rolled(Place(g, {-890, 365, 4}, 0.0), 0.0, 15.0), 230, 520, 236, {None, None, 0, 0}, {236, 236, 236, 236}, 216, true, "PaintSage", "CarpetHotel", "PlasterPeeling",
		-1200, 0, -400, 800, {true, false, false, false}, "FloorOak"};
	gutter.At.Origin = gutter.At.ToWorld({-gutter.Wide * 0.5, 0, 0});
	// The office twisted and sank towards the low corner.
	BentRoom office{Rolled(Place(g, {640, -880, 52}, 20.0 * DegToRad), 14.0, 0.0), 430, 380, 250, {-45, -45, None, None}, {236, 236, 236, 180}, 240, false, "PaintOffice", "CarpetOfficeTiles", "PlasterPeeling",
		400, -1200, 1200, -400, {false, false, false, true}, "CarpetOfficeTiles"};
	for (BentRoom* s : {&gutter, &living, &office})
	{
		TakeBent(K, *s);
	}
	RoomKit kit = KitFor(Region::Wreck, K);
	uint64_t seed = 810;
	for (const BentRoom* s : {&living, &gutter, &office})
	{
		AddBentRoom(K, *s, kit, seed++);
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
	FillMiddle(K, 81, true, 0);
	Rooms::CoverCracks(kit, Joints, K, [](double x, double y) { return y < -400 ? Rooms::Cover::Tiles : y > 640 && x < -400 ? Rooms::Cover::None : Rooms::Cover::Boards; });
	Stage = Moment::Always;
}
}
