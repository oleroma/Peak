// Storey 4 of the tower that still stands: a floor to let, half of it still with the builders, the other half with the movers. A new
// firm was to start here on Monday. The carpet is glued as far as the middle of the hall, the walls behind it are only studs, and the
// desks stand in a heap with their legs in the air. One work lamp was left on, and somebody's radio.
#pragma once

#include "Lists.h"
#include "Office.h"

namespace PeakCore::Rooms
{
inline RoomLook LetLook(const char* walls, const char* floor)
{
	RoomLook look = SiteLook();
	look.Walls = walls;
	look.Floor = floor;
	return look;
}

/** Between the stairs and the hall: doors that wait for their frames, buckets, and the first carton of the new firm. */
inline void QuietLanding(RoomKit& r)
{
	r.Stand("Interior/GypsumStack", 1040, 500, Way::East, 3);
	r.Stand("Interior/GypsumLeaning", 820, 794 - RoomKit::Sheet, Way::West);
	for (int n = 0; n < 4; ++n)
	{
		r.Put("Interior/DoorPanelWhite", RoomKit::Tipped(r.At(960 - n * 2.0, 763 - n * 5.0, RoomKit::Ground, Way::West), 6.0));
	}
	r.Stand("Interior/BucketsShut", 1120, 690, Way::South, 12);
	r.Put("Interior/BucketFiller", 1086, 750, Way::West, 40);
	r.Stand("Interior/LadderAluminium", RoomKit::Tipped(r.At(1146, 610, RoomKit::Ground, Way::South), 9.0));
	r.Put("Interior/CableReel", 770, 446, Way::East, 40);
	r.Put("Interior/BroomPlastic", RoomKit::Tipped(r.At(700, 770, RoomKit::Ground, Way::West), 0));
	r.Hang("Interior/HelmetsHung", 560, 794, 176, Way::West);
	r.Hang("Interior/SignExitWall", 470, 794, 238, Way::West);
	const Frame wall = r.At(660, 794 - RoomKit::Sheet, 188, Way::West);
	r.Figures(4, wall, 58, {0.09, 0.11, 0.14}, 0.95);
	r.CeilingLamp("Interior/LightTube150", 660, 600, false, 0, 140, 25);
	r.OnFloor("Marks/DustFootprints", 600, 580, 100, 250, 4, 0.8);
	r.OnFloor("Marks/DustSpread", 1000, 560, 260, 220, 40, 0.8);
	r.OnFloor("Marks/DirtFloor", 700, 640, 260, 200, 10, 0.8);
	r.OnWall("Marks/ScuffsA", 700, 406, 60, Way::East, 140, 80, 0.7);
}

/** The hall of the movers. What they carried up last stands where they put it down, and it cuts the hall into lanes. */
inline void MoversHall(RoomKit& r)
{
	const Frame first = r.Stand("Interior/DeskBench", 880, 180, Way::East, 4);
	r.Stand("Interior/DeskBench", 880, 96, Way::West, 2);
	r.On(first, "Interior/PcTower", -40, 4, 74.3, 12);
	r.On(first, "Interior/MonitorOff", 34, 8, 74.3, 140);
	r.On(first, "Interior/MonitorOff", 50, -16, 74.3, 155);
	r.Put("Interior/CartonBox", r.At(840, 84, RoomKit::Ground + 74.3, Way::East, 8));
	r.Put("Interior/CartonBox", r.At(900, 92, RoomKit::Ground + 74.3, Way::East, -12));

	r.Stand("Interior/CabinetOffice", 430, 336, Way::West, 2);
	r.Stand("Interior/CabinetOffice", 300, 342, Way::West, -3);
	r.Stand("Interior/CabinetFiles", 200, 384, Way::West);
	r.Stand("Interior/CabinetFiles", 148, 388, Way::West, 5);
	for (int n = 0; n < 3; ++n)
	{
		r.Stand("Interior/ChairOfficeB", 1050 + n * 6.0, -40.0 - n * 72.0, Way::South, 20.0 - n * 34.0);
	}
	r.Put("Interior/ChairOfficeB", RoomKit::Tipped(r.At(930, -110, 25, Way::North, 50), 90));
	r.Stand("Interior/ParcelStack", r.At(300, -110, RoomKit::Ground, Way::East, 6), {{Surface::Wood, {-34, -28, 0}, {34, 28, 70}}});
	r.Put("Interior/ParcelStack", 380, -60, Way::East, 40);
	r.Stand("Interior/HandTruck", r.At(410, -170, RoomKit::Ground, Way::East, -14), {{Surface::Steel, {-24, -10, 0}, {24, 10, 120}}});
	r.Put("Interior/CartonBox", 250, -170, Way::East, 50);
	r.Put("Interior/BlanketFolded", 700, -330, Way::East, 12);
	r.Stand("Interior/SofaGrey", 790, -386, Way::East, 0, {0.8, 0.82, 0.86});
	r.Stand("Interior/PrinterFloor", 1120, -300, Way::South, 6);
	r.Stand("Interior/WaterCooler", 1130, 330, Way::South, -10);
	r.Stand("Props/Plant", r.At(1100, 250, RoomKit::Ground, Way::East, 30), {{Surface::White, {-15, -15, 0}, {15, 15, 34}}});
	r.Stand("Props/Plant", r.At(1140, 180, RoomKit::Ground, Way::East, 80), {{Surface::White, {-15, -15, 0}, {15, 15, 34}}});
	r.Put("Interior/PapersLoose", 560, 60, Way::East, 60);
	r.Put("Interior/PapersLoose", 700, 260, Way::East, 160);

	// As far as this the carpet is down. The rest of it stands in packs.
	r.Board("CarpetOfficeTiles", {406, -394, RoomKit::Ground}, {1175, -100, RoomKit::Ground + 0.8});
	r.Board("CarpetOfficeTiles", {600, -100, RoomKit::Ground}, {1175, 50, RoomKit::Ground + 0.8});
	r.Board("CarpetOfficeTiles", {800, 50, RoomKit::Ground}, {1175, 100, RoomKit::Ground + 0.8});
	r.Put("Interior/TrowelSteel", 580, -60, Way::South, 60);
	r.Put("Interior/BucketFiller", 560, -30, Way::West, 40);
	r.OnFloor("Marks/DustSpread", 500, 120, 300, 260, 40, 0.8);
	r.OnFloor("Marks/DustFootprints", 600, 220, 110, 300, 0, 0.8);
	r.OnFloor("Marks/DragMarks", 240, -40, 90, 300, 80, 0.8);
	r.OnWall("Marks/ScuffsB", 600, -394, 60, Way::East, 200, 60, 0.6);

	constexpr double High = RoomKit::StoreyTop - RoomKit::Sheet - 30.0;
	for (double x = 110.0; x <= 1070.0; x += 200.0)
	{
		r.Put("Interior/DuctStraight", r.At(x, -230, High, Way::East));
		r.Put("Interior/CableTray", r.At(x, 250, High, Way::East));
		r.Put("Interior/PipeSprinkler", r.At(x, 30, High, Way::East));
	}
	r.Put("Interior/CableBundle", RoomKit::Turned(r.Floor, {520, 250, RoomKit::StoreyTop - 26}, 0.3));
	r.CeilingLamp("Interior/LightTube150", 860, 140, false, 0, 140, 25);
	r.Below("Interior/LightTube150Off", 330, 140);
	r.Below("Interior/LightTubeHanging", 330, -140, RoomKit::StoreyTop - RoomKit::Sheet, 30);
}

/** The builders' half: one can look through three walls, because they are only studs. */
inline void StudsHall(RoomKit& r)
{
	r.Stand("Interior/StudWall", -98, 0, Way::East);
	r.Stand("Interior/StudWall", -278, 0, Way::East);
	r.Stand("Interior/StudSingle", -372, 0, Way::East);
	r.Stand("Interior/StudWallHalf", -400, 100, Way::South);
	r.Stand("Interior/StudWall", -400, 280, Way::South);
	r.Stand("Interior/StudWall", -760, 0, Way::East);
	r.Stand("Interior/StudWall", -940, 0, Way::East);
	r.Stand("Interior/StudWallHalf", -1100, 0, Way::East);
	r.Stand("Interior/ScaffoldTower", -220, 250, Way::East, 4);
	r.Put("Interior/BucketFiller", r.At(-260, 246, RoomKit::Ground + 150.6, Way::East, 30));
	r.Put("Interior/DrillYellow", r.At(-180, 252, RoomKit::Ground + 150.6, Way::East, 70));
	r.Stand("Interior/GypsumStack", -960, 300, Way::East, -2);
	r.Put("Interior/BattensPile", -700, 330, Way::East, 1);
	r.Stand("Interior/InsulationRolls", -1090, 110, Way::North, 6);
	r.Stand("Interior/GypsumLeaning", -760, -394 + RoomKit::Sheet, Way::East);
	const Frame saw = FoldingTable(r, -240, -330, Way::East, 4);
	r.On(saw, "Interior/ToolboxMetal", -40, 4, 74, 12);
	r.On(saw, "Interior/RadioSet", 32, 6, 74, -10);
	r.On(saw, "Interior/MugA", 0, -14, 74, 60);
	r.Stand("Interior/CrateGreen", -240, -270, Way::East, 8);
	for (int n = 0; n < 5; ++n)
	{
		r.Put("Interior/CementBag", r.At(-1126, -250 + (n % 3) * 74.0, RoomKit::Ground + n / 3 * 16.5, Way::South, 90 + r.Some(-5, 5)));
	}
	r.Put("Interior/BucketsShut", -1080, -90, Way::South, 20);
	r.Put("Interior/CableReel", -470, 340, Way::East, 60);
	r.Put("Interior/CableOrange", -520, -80, Way::East, 40);
	r.Put("Interior/PlasterSheet", -610, 160, Way::East, 24);
	r.Put("Interior/BinBag", -840, -330, Way::South, 30);
	r.Put("Interior/BinBag", -900, -350, Way::South, 200);
	r.Put("Interior/HelmetYellow", -330, -250, Way::East, 60);
	FloodStand(r, -1090, -345, Way::North, 14, 10);
	Pendant(r, "Interior/PendantBulb", -200, 150, 215);

	constexpr double High = RoomKit::StoreyTop - RoomKit::Sheet - 30.0;
	for (const double x : {-110.0, -310.0, -510.0})
	{
		r.Put("Interior/DuctStraight", r.At(x, -230, High, Way::East));
	}
	for (const double x : {-110.0, -310.0, -510.0, -710.0, -910.0, -1070.0})
	{
		r.Put("Interior/PipeSprinkler", r.At(x, -80, High, Way::East));
		r.Put("Interior/CableTray", r.At(x, 210, High, Way::East));
	}
	r.OnFloor("Marks/DustSpread", -220, 200, 300, 260, 0, 0.9);
	r.OnFloor("Marks/DustSpread", -700, -180, 300, 260, 60, 0.9);
	r.OnFloor("Marks/DustFootprints", -580, -200, 110, 320, 90, 0.9);
	r.OnFloor("Marks/DragMarks", -860, 180, 90, 260, 70, 0.8);
	r.OnFloor("Marks/DirtFloor", -1000, -160, 260, 240, 0, 0.8);
	r.OnFloor("Marks/CrumbsScatter", -300, 80, 160, 150, 20, 0.9);
	r.OnWall("Marks/SprayArrow", -500, -394, 150, Way::East, 110, 56, 0.85, 1.0, {1.0, 0.42, 0.10});
}

/** Before the other stairs: what nobody needs any more, and the way out. */
inline void QuietStairs(RoomKit& r)
{
	r.Stand("Interior/GeneratorSmall", r.At(-1120, -500, RoomKit::Ground, Way::North, 8), {{Surface::Steel, {-40, -28, 0}, {40, 28, 56}}});
	r.Stand("Interior/CabinetOffice", -1168, -720, Way::North);
	r.Put("Interior/ParcelStack", -1110, -880, Way::East, 12);
	r.Put("Interior/CartonBox", -1040, -930, Way::East, 60);
	r.Put("Interior/CartonBox", -1120, -980, Way::East, -8);
	r.Stand("Interior/StudWall", -900, -800, Way::South);
	r.Stand("Interior/StudWallHalf", -900, -980, Way::South);
	r.Stand("Interior/GypsumStack", -700, -1100, Way::East, 2);
	r.Stand("Interior/LadderAluminium", -560, -1160, Way::East);
	r.Put("Interior/BucketFiller", -480, -1110, Way::East, 20);
	r.Put("Interior/PapersLoose", -640, -640, Way::East, 20);
	r.Put("Interior/CableReel", -820, -460, Way::East, 200);
	r.Hang("Interior/FireHoseCabinet", -500, -406, 128, Way::West);
	r.Hang("Interior/SignExitWallLeft", -560, -406, 238, Way::West);
	r.CeilingLamp("Interior/LightTube150", -620, -640, true, 0, 140, 25);
	r.OnFloor("Marks/DustFootprints", -620, -620, 110, 320, 10, 0.8);
	r.OnFloor("Marks/DirtFloor", -760, -900, 300, 260, 0, 0.8);
	r.OnWall("Marks/ScuffsA", -820, -406, 60, Way::West, 160, 60, 0.6);
}

/** The two rooms south of the hall: finished, painted, and full of what belongs into the others. */
inline void QuietRooms(RoomKit& r)
{
	r.Stand("Interior/TableMeeting", 780, -800, Way::East, 3);
	r.Put("Interior/CartonBox", r.At(720, -806, RoomKit::Ground + 75.4, Way::East, 14));
	r.Put("Interior/PapersLoose", r.At(830, -790, RoomKit::Ground + 75.4, Way::East, 14));
	r.Put("Interior/LampOffice", r.At(890, -820, RoomKit::Ground + 75.4, Way::East, 200));
	for (int n = 0; n < 4; ++n)
	{
		r.Stand("Interior/ChairMeeting", 470.0 + n * 62.0, -1120, Way::East, r.Some(-14, 14));
	}
	r.Put("Interior/ChairMeeting", RoomKit::Tipped(r.At(960, -650, 26, Way::North, 20), 90));
	r.Stand("Interior/CabinetOffice", 1000, -407, Way::West);
	r.Stand("Interior/CabinetFiles", 1090, -407, Way::West);
	r.Put("Interior/WhiteboardWall", RoomKit::Leaning(r.At(412, -860, 66, Way::North), 0));
	r.Put("Interior/ParcelStack", 1110, -1080, Way::East, 20);
	r.Put("Interior/ParcelStack", 1100, -960, Way::East, 70);
	r.OnFloor("Marks/DirtFloor", 640, -560, 260, 220, 0, 0.6);

	r.Stand("Interior/BattensPile", 60, -1110, Way::East, 2);
	r.Stand("Interior/InsulationRolls", 290, -1080, Way::East, 8);
	r.Stand("Interior/BucketsShut", -330, -1120, Way::East, 30);
	r.Stand("Interior/GypsumLeaning", -250, -806 - RoomKit::Sheet, Way::West);
	r.Put("Interior/BinBag", -120, -1110, Way::South, 30);
	r.Put("Interior/BroomPlastic", RoomKit::Tipped(r.At(60, -832, RoomKit::Ground, Way::West), 0));
	r.Put("Interior/CableReel", 240, -860, Way::East, 30);
	r.Below("Interior/LightTube150Off", 780, -800);
	r.Below("Interior/LightTube150Off", 0, -985);
	r.OnFloor("Marks/DustFootprints", -40, -980, 110, 340, 90, 0.8);
	r.OnFloor("Marks/DustSpread", 180, -1000, 260, 240, 0, 0.9);
}

inline void FurnishQuiet(RoomKit& r)
{
	const RoomLook site = SiteLook();
	r.Room(400, 400, 1200, 800, site);
	r.Room(0, -400, 1200, 400, LetLook("GypsumTaped", "FloorScreed"));
	r.Room(-1200, -400, 0, 400, site);
	r.Room(-1200, -1200, -400, -400, site);
	r.Room(-400, -1200, 400, -800, site);
	r.Room(400, -1200, 1200, -400, LetLook("PaintOffice", "CarpetOfficeTiles"));
	r.Room(-400, 800, 1200, 1200, site);
	r.DoorFrames(-1200, -1200, 1200, 1200, "Interior/DoorFrameSteel", nullptr);
	QuietLanding(r);
	MoversHall(r);
	StudsHall(r);
	QuietStairs(r);
	QuietRooms(r);
}
}
