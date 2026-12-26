// The top floor of Birch, where the game begins: a small flat with the television still on, the corridor with the sentry, an office
// that somebody turned over, the side with the windows and the landing. CityLayout.h builds the walls, the torn front and the lift;
// Tests/OpeningTests.cpp knows what hides the player here and how wide the ways are.
#pragma once

#include "Common.h"

namespace PeakCore::Rooms
{
/** Dinner for two in front of the television: x 414 to 876, y 66 to 400, and the passage to the corridor. */
inline void WakeFlat(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintGreenDeep";
	look.Floor = "FloorHerringbone";
	look.SkirtingHigh = 11;
	look.Cornice = "PaintWhite";
	r.Room(414, 66, 876, 400, look);
	look.Walls = "PaintWarm";
	r.Room(494, -90, 706, 66, look);
	r.CeilingLamp("Interior/CeilingLampFlat", 600, -10);

	// The sofa the player slept on, with the table in front of it.
	r.Put("Interior/RugPersian", 668, 236, Way::East, 1.5);
	const Frame sofa = r.Stand("Interior/SofaTwo", 869.5, 236, Way::South);
	r.On(sofa, "Interior/CushionPattern", -56, 26, 44, 12);
	r.On(sofa, "Interior/CushionA", 58, 26, 44, -14, {0.86, 0.62, 0.28});
	r.On(sofa, "Interior/BlanketThrown", 8, 50, 45, 20, {0.80, 0.74, 0.64});
	const Frame tea = r.Stand("Interior/CoffeeTableWood", 740, 256, Way::South, 3);
	r.On(tea, "Interior/PlaceSettingUsed", -32, 6, 35, 180);
	r.On(tea, "Interior/PlaceSettingUsed", 28, 8, 35, 176);
	r.On(tea, "Interior/BottleWine", 0, -10, 35);
	r.On(tea, "Interior/GlassWine", -12, -16, 35);
	r.On(tea, "Interior/GlassWine", 14, -14, 35);
	r.On(tea, "Interior/CandleGlass", -50, -12, 35);
	r.On(tea, "Interior/CandleGlass", 48, -8, 35);
	r.On(tea, "Interior/BookFaceDown", 44, 16, 35, 30);
	r.Stand("Interior/LampFloor", 842, 118, Way::North, -24);
	const Frame side = r.Stand("Interior/SideTableWood", 838, 342, Way::South);
	r.On(side, "Interior/LampTableB", 0, -4, 59);
	r.On(side, "Interior/MugA", 14, 14, 59, 40);
	r.Put("Interior/CurtainRail", 869.6, 236, Way::South);
	for (const double y : {186.0, 288.0})
	{
		r.Put("Interior/CurtainShut", 869.4, y, Way::South, 0, {0.74, 0.66, 0.52});
	}

	// The television has lost its programme.
	const Frame media = r.Stand("Interior/MediaCabinet", 420.5, 204, Way::North);
	r.On(media, "Props/Television", 0, 16, 58);
	r.On(media, "Interior/BooksRowC", -70, 26, 58);
	r.On(media, "Interior/CandleGlass", 72, 22, 58);
	r.Hang("Props/PictureOxbow", 420.5, 204, 190, Way::North);
	r.Put("Props/Plant", 746, 106, Way::East);
	r.Hang("Props/PictureVenice", 736, 72.5, 164, Way::East);
	r.Hang("Props/PictureEjiri", 818, 72.5, 172, Way::East);
	r.DoorLeaf("Interior/DoorPanelWhite", 600, 66, Way::East, false, 97, 130);
	r.Hang("Interior/SwitchDouble", 690, 72, 106, Way::East);

	// The kitchen along the wall: the pot is still on the hob.
	const Vec3 front{0.88, 0.86, 0.80};
	r.Stand("Interior/FridgeShut", 457, 393.4, Way::West);
	r.Stand("Interior/KitchenHob60", r.At(518, 393.4, 0, Way::West), front);
	r.Stand("Interior/KitchenBase60", r.At(578, 393.4, 0, Way::West), front);
	r.Stand("Interior/KitchenEnd", r.At(609, 393.4, 0, Way::West), front);
	r.Stand("Interior/KitchenHood60", r.At(518, 393.4, 0, Way::West));
	r.Stand("Interior/KitchenWall60Open", r.At(578, 393.4, 0, Way::West), front);
	r.Board("TilesMetro", {488, 392.9, 91}, {610, 393.9, 152});
	const Frame row = r.At(548, 393.4, 0, Way::West);
	r.On(row, "Interior/PotSmall", 16, 22, 91.6, 24);
	r.On(row, "Interior/PanFrying", 42, 42, 91.6, -30);
	r.On(row, "Interior/KettleElectric", -48, 16, 91, 30);
	r.On(row, "Interior/CuttingBoard", -28, 40, 91, 6);
	r.On(row, "Interior/UtensilJar", -8, 12, 91);
	r.On(row, "Interior/PlateStack", -26, 14, 91);
	r.Hang("Interior/WallClockOffice", 660, 393.5, 206, Way::West);
	r.Hang("Props/PictureCypresses", 700, 393.5, 150, Way::West);
	FillBookcase(r, r.Stand("Interior/BookcaseTall", 782, 393.5, Way::West), 0.15);
	r.Put("Interior/BooksStack", 742, 372, Way::West, 24);
	r.CeilingLamp("Interior/CeilingLampFlat", 610, 230);
	r.OnFloor("Marks/CrumbsScatter", 730, 250, 130, 130, 20, 0.7);
	r.OnCeiling("Marks/CrackB", 640, 300, 250, 110, 12);
	r.Put("Interior/PlasterChunks", 560, 296, Way::East, 40);
	r.OnFloor("Marks/DustSpread", 560, 290, 130, 130, 0, 0.8);

	// Coats and shoes at the door.
	r.Hang("Interior/CoatHook", 699.5, -46, 176, Way::South);
	r.Hang("Interior/ScarfHook", 699.5, -16, 176, Way::South);
	r.Hang("Interior/CoatHookB", 699.5, 16, 176, Way::South);
	r.Put("Interior/ShoesMen", 682, -34, Way::South, 8);
	r.Put("Interior/ShoesWomen", 680, 12, Way::South, -14);
	r.Hang("Interior/MirrorHall", 500.5, -10, 152, Way::North);
	r.Put("Interior/DoorMat", 600, -54, Way::West);
	r.Hang("Interior/SwitchLight", 500.5, 44, 106, Way::North);
}

/** The door of a flat that is locked or ajar, with darkness behind it. The hinge is on the left or on the right as seen from the corridor. */
inline void CorridorDoor(RoomKit& r, double x, double y, Way way, bool hingeOnRight, double openDeg)
{
	const Frame f = r.At(x, y, 0, way);
	r.Put("Interior/DoorFrame90", RoomKit::Turned(f, {0, 3.0, 0}, 0), {1, 1, 1}, {1, 0.6, 1});
	r.Board("BlackPlastic", f, {-43, 0.2, 0.6}, {43, 0.9, 213});
	const double side = hingeOnRight ? 43.0 : -43.0, swing = hingeOnRight ? 180.0 + openDeg : -openDeg;
	r.Put("Interior/DoorEntrance", RoomKit::Turned(f, {side, openDeg > 1 ? 9.0 : 5.0, 0.4}, (openDeg > 1 ? (hingeOnRight ? 180.0 - openDeg : openDeg) : swing) * DegToRad), {0.72, 0.56, 0.42}, {86.0 / 90.0, 1, 1});
	r.Put("Interior/DoorMat", RoomKit::Turned(f, {0, 34, RoomKit::Ground}, r.Some(-0.06, 0.06)));
	r.Hang("Interior/SwitchLight", x + RoomKit::Step(way).y * 62 * (way == Way::East ? 1 : way == Way::West ? -1 : 0), y, 118, way);
}

/** The corridor of the top floor: x -1200 to 876, y -316 to -84. Everybody left it at a run. */
inline void WakeCorridor(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintWarm";
	look.Lower = "PanelWalnut";
	look.LowerTo = 112;
	look.Floor = "CarpetHotel";
	look.Cornice = "PaintWhite";
	look.Skirting = "PanelWalnut";
	r.Room(-1200, -316, 876, -84, look);
	LineWindows(r, Way::North, -316, -84, look.Walls);
	DressWindow(r, {-1175, -110, Way::North, 40}, {nullptr, nullptr, {1, 1, 1}, false});
	constexpr double North = -309.5, South = -90.5;
	CorridorDoor(r, -420, South, Way::West, true, 24);
	CorridorDoor(r, 330, South, Way::West, false, 0);
	CorridorDoor(r, -700, North, Way::East, false, 30);
	CorridorDoor(r, -100, North, Way::East, true, 0);
	CorridorDoor(r, 869.5, -200, Way::South, false, 0);
	// Half of the lamps went out. The sentry stands under one that still burns, and between him and the corner it is dark enough to watch him.
	for (const double x : {-560.0, -230.0, 40.0, 420.0, 760.0})
	{
		const bool lit = x < -500.0 || x > 700.0;
		r.Hang(lit ? "Interior/LampWall" : "Interior/LampWallOff", x, North, 186, Way::East);
	}
	r.Hang("Interior/LampWall", -180, South, 186, Way::West);
	for (const double x : {-640.0, 420.0})
	{
		r.CeilingLamp("Interior/CeilingLampFlat", x, -200, false);
	}
	r.Hang("Interior/Extinguisher", 215, South, 92, Way::West);
	r.Hang("Interior/CallPoint", 172, South, 142, Way::West);
	r.Hang("Interior/SignExitWall", 480, South, 240, Way::West);
	r.Below("Interior/SmokeDetector", -260, -200);
	r.Below("Interior/SmokeDetector", 620, -200);
	r.Below("Interior/SprinklerHead", -420, -200);
	r.Below("Interior/SprinklerHead", 250, -200);
	r.Hang("Props/PictureWaterLilies", -480, North, 164, Way::East);
	r.Hang("Props/PictureNortheaster", -330, North, 164, Way::East);
	r.Hang("Props/PictureHarvesters", 560, North, 164, Way::East);
	r.Hang("Props/PictureIrises", 620, North, 164, Way::East);
	r.Hang("Props/PictureRouen", -760, South, 166, Way::West);
	r.Hang("Interior/SocketDouble", 640, North, 28, Way::East);

	// The ceiling came down between the sentry and the door that leads on.
	CeilingHole(r, 123, -200, 150);
	r.Put("Interior/CeilingPanelBroken", RoomKit::Leaning(RoomKit::Turned(r.Floor, {150, -196, 300}, 0.1), 38));
	r.Put("Interior/PlasterSheet", 60, -268, Way::East, 20);
	r.Put("Interior/PlasterChunks", 150, -160, Way::East, 60);
	r.Put("Interior/PlasterChunks", 30, -236, Way::East, 200);
	r.OnFloor("Marks/DustSpread", 118, -200, 230, 200, 10);
	r.OnFloor("Marks/DustFootprints", 260, -196, 90, 220, 90, 0.9);
	r.OnCeiling("Marks/CrackB", 260, -190, 250, 110, 8);
	ShakenWall(r, 90, North, Way::East, 200);
	ShakenWall(r, -40, South, Way::West, 220);
	r.OnWall("Marks/ScuffsB", 120, South, 60, Way::West, 130, 45, 0.6);
	r.OnWall("Marks/HandsDoor", -160, North, 120, Way::East, 60, 70, 0.6);

	// What they dropped.
	r.Stand("Props/Suitcase", 20, -116, Way::West, 8);
	r.Put("Props/Suitcase", 20, -118, Way::West, 8);
	r.Put("Interior/ShoeLost", 440, -152, Way::South, 40);
	r.Put("Interior/PapersLoose", -330, -170, Way::South, 20);
	r.Put("Interior/HatA", -40, -146, Way::South, 20, {0.6, 0.3, 0.26});
	r.Put("Interior/MailPile", 360, -132, Way::West, 10);
	r.Put("Interior/ShoesSport", 372, -112, Way::West, 6);
	r.Put("Interior/Newspaper", -118, -262, Way::East, 12);

	// At its far end it burns.
	r.OnCeiling("Marks/SootCeiling", -930, -196, 300, 214);
	r.OnWall("Marks/SootFanB", -930, North, 210, Way::East, 220, 246);
	r.OnWall("Marks/SootFan", -930, South, 210, Way::West, 220, 246, 0.8);
	r.OnFloor("Marks/ScorchFloor", -930, -180, 220, 200);
	r.OnFloor("Marks/AshScatter", -820, -200, 180, 180, 40);
}

/** The office next door, turned over by somebody in a hurry: x 24 to 876, y -1200 to -316. */
inline void WakeOffice(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintOffice";
	look.Floor = "CarpetOfficeTiles";
	look.Ceiling = "CeilingPanelsClean";
	look.Skirting = "PaintCharcoal";
	r.Room(24, -1200, 876, -316, look);
	LineWindows(r, Way::East, 24, 876, look.Walls);
	for (const double x : {110.0, 290.0, 510.0, 690.0})
	{
		DressWindow(r, {x, -1175, Way::East}, {nullptr});
		r.Put("Interior/BlindVenetian", RoomKit::Turned(r.At(x, -1174.6, 0, Way::East), {0, 0, 28}, 0), {1, 1, 1}, {1.3, 1, 1});
	}
	r.DoorLeaf("Interior/DoorPanelWhite", 205, -316, Way::West, true, 96, 130);
	r.DoorLeaf("Interior/DoorPanelWhite", 876, -700, Way::North, true, 172, 130);

	// Beside the way in low drawers to crouch behind.
	const Frame files = r.Stand("Interior/CabinetFiles", 301, -322.5, Way::West);
	r.Stand("Interior/CabinetFilesOpen", 350, -322.5, Way::West);
	r.On(files, "Interior/BinderRow", 0, 26, 132, 180);
	r.On(files, "Interior/PaperStack", 0, 48, 132, 20);

	// Near the far door tall cupboards that divide the room.
	r.Stand("Interior/CabinetOffice", 738, -557, Way::South);
	r.Stand("Interior/CabinetFiles", 738, -472, Way::South);
	r.On(r.At(738, -472, 0, Way::South), "Interior/BinderRow", 0, 24, 132);
	r.Put("Interior/PaperStack", 660, -470, Way::South, 20);

	// In the middle a table on its side, the top towards the far door.
	r.Stand("Interior/DiningTableWood", RoomKit::Tipped(RoomKit::Turned(r.Floor, {465, -957, 45.5}, 2.09), 90), {0.52, 0.56, 0.56});
	r.Put("Interior/MonitorCracked", RoomKit::Tipped(r.At(606, -944, 12, Way::North, 50), 90)); // on its back, still lit
	r.Put("Interior/Keyboard", 556, -838, Way::South, 30);
	r.Put("Interior/PapersLoose", 600, -850, Way::South, 70);
	r.Put("Interior/MugB", RoomKit::Tipped(r.At(640, -900, 5, Way::North, 20), 90));

	// Two places to work at under the windows.
	for (const double x : {170.0, 360.0})
	{
		const Frame desk = r.Stand("Interior/DeskBench", x, -1109, Way::East); // clear of the column
		r.On(desk, x > 200 ? "Interior/MonitorOn" : "Interior/MonitorOff", -10, -12, 74);
		r.On(desk, "Interior/Keyboard", -10, 16, 74, r.Some(-6, 6));
		r.On(desk, "Interior/Mouse", 20, 18, 74);
		r.On(desk, "Interior/PhoneDesk", 56, -8, 74, -16);
		r.On(desk, "Interior/PaperTray", -58, -10, 74);
		r.On(desk, "Interior/PapersLoose", 44, 18, 74, 30);
		r.On(desk, x > 200 ? "Interior/MugA" : "Interior/LampOffice", 34, -16, 74, 20);
		r.Put("Interior/PcTower", RoomKit::Turned(desk, {-52, -10, RoomKit::Ground}, 0));
	}
	r.Stand("Interior/ChairOffice", 182, -1026, Way::West, 24);
	r.Put("Interior/ChairOffice", RoomKit::Tipped(r.At(404, -992, 26, Way::West, 60), 90));
	r.Stand("Interior/PrinterFloor", 640, -1128, Way::East);
	const Frame board = r.Stand("Interior/CabinetOffice", 790, -1168, Way::East);
	r.On(board, "Interior/BinderRow", -10, 22, 200);

	// Files along the wall, half of them on the floor.
	for (const double y : {-1010.0, -928.0, -846.0})
	{
		const Frame shelf = r.Stand("Interior/BookcaseTall", 30.5, y, Way::North);
		for (const double high : {8.2, 46.0, 81.0, 114.0, 145.0})
		{
			if (r.Maybe(0.62))
			{
				r.On(shelf, "Interior/BinderRow", r.Some(-2, 2), 15, high);
			}
		}
	}
	r.Put("Interior/BinderRow", RoomKit::Tipped(r.At(104, -930, 12, Way::North, 20), 80));
	r.Put("Interior/PapersLoose", 118, -870, Way::North, 40);
	r.Put("Interior/PapersLoose", 140, -960, Way::North, 130);
	r.Put("Interior/PaperStack", 96, -1000, Way::North, 30);
	r.Stand("Interior/CabinetOffice", 30.5, -690, Way::North);
	r.Stand("Interior/CabinetOffice", 30.5, -568, Way::North);

	r.Stand("Interior/WaterCooler", 846, -540, Way::South);
	r.Put("Interior/ChairMeeting", RoomKit::Tipped(r.At(330, -520, 25, Way::South, 30), 90));
	r.Put("Interior/ChairMeeting", RoomKit::Tipped(r.At(690, -1010, 25, Way::East, 40), -90));
	r.Put("Interior/WhiteboardWall", RoomKit::Leaning(r.At(560, -322.5, 150, Way::West), 9));
	r.Hang("Interior/PinboardWall", 869.5, -920, 152, Way::South);
	r.Hang("Interior/WallClockOffice", 30.5, -440, 214, Way::North);
	r.Put("Interior/CoatStand", 846, -360, Way::South);
	r.Put("Props/Plant", 846, -1010, Way::South);
	r.Put("Interior/WasteBin", RoomKit::Tipped(r.At(470, -1090, 15, Way::South, 70), 90));
	static constexpr double Papers[][3] = {{470, -520, 20}, {600, -780, 150}, {430, -760, 80}, {250, -640, 210}};
	for (const auto& at : Papers)
	{
		r.Put("Interior/PapersLoose", at[0], at[1], Way::South, at[2]);
	}
	// What people let go of on the way out, across the middle of the floor. Nothing here stops anyone.
	r.Put("Interior/OfficeDrift", RoomKit::Turned(r.At(560, -640, RoomKit::Ground, Way::East), {0, 0, 0}, 0.5), {1, 1, 1}, {0.7, 1, 1});
	r.Put("Interior/CeilingPanelBroken", 470, -690, Way::East, 60);
	r.Put("Interior/PcTower", RoomKit::Tipped(r.At(520, -770, 10, Way::North, 35), 90));
	r.Put("Interior/CableSpill", 480, -800, Way::East, 20);
	r.Put("Interior/ClothesHeap", 300, -760, Way::East, 130);
	r.Put("Interior/Handbag", 236, -560, Way::East, 40);
	r.Put("Interior/ShoeLost", 330, -640, Way::East, 200);
	r.Put("Interior/BinderRow", RoomKit::Tipped(r.At(640, -680, 12, Way::East, 50), 80));
	r.Put("Interior/PhoneDesk", 420, -600, Way::East, 70);
	r.CeilingLamp("Interior/LightPanel60", 570, -746, false, 0, 56, 56);
	r.CeilingLamp("Interior/LightPanel60", 250, -1000, false, 0, 56, 56);
	r.Below("Interior/VentCeiling", 330, -560);
	r.Board("BlackPlastic", {330, -780, 334.2}, {450, -660, 334.8});
	r.Put("Interior/CeilingPanelsFallen", 372, -716, Way::East, 24);
	r.OnFloor("Marks/DustSpread", 390, -700, 220, 220, 30);
	r.OnWall("Marks/CrackA", 24.5 + 6, -520, 250, Way::North, 90, 150, 0.8);
	ShakenWall(r, 640, -322.5, Way::West, 240, false);
}

/** The side with the windows, one bay of which is gone: x 876 to 1200, y -1200 to 1200. */
inline void WakeGallery(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintWarm";
	look.Floor = "FloorTerrazzo";
	look.Skirting = "PaintCharcoal";
	r.Room(876, -1200, 1200, 800, look);
	LineWindows(r, Way::South, -1200, 0, look.Walls);
	LineWindows(r, Way::South, 400, 800, look.Walls);
	LineWindows(r, Way::East, 876, 1200, look.Walls);
	for (const double y : {-1090.0, -910.0, -690.0, -510.0, -290.0, 510.0, 690.0})
	{
		DressWindow(r, {1175, y, Way::South}, {"Interior/CurtainOpen", nullptr, {0.80, 0.78, 0.72}, true});
	}
	r.Put("Interior/CurtainTorn", RoomKit::Leaning(r.At(1168, -40, 20, Way::South), 14), {0.80, 0.78, 0.72});

	// The dark window of the flat, behind it its drawn curtains.
	const Frame dark = r.At(882.5, 236, 0, Way::North);
	r.Board("BlackPlastic", dark, {-104, 0, 84}, {104, 0.8, 250});
	r.Board("PaintWhite", dark, {-110, 0, 78}, {110, 9, 84});
	r.Board("PaintWhite", dark, {-110, 0, 250}, {110, 4, 256});
	r.Board("PaintWhite", dark, {-110, 0, 84}, {-104, 4, 250});
	r.Board("PaintWhite", dark, {104, 0, 84}, {110, 4, 250});
	r.Board("PaintWhite", dark, {-2.5, 0, 84}, {2.5, 3, 250});

	// Where people used to sit.
	const Frame bench = r.Stand("Interior/BenchHall", 883, 236, Way::North);
	r.On(bench, "Interior/Newspaper", 20, 18, 45, 30);
	r.Stand("Interior/BenchHall", 883, -500, Way::North);
	r.Stand("Interior/LobbyChairB", 1118, -680, Way::South, 12);
	const Frame table = r.Stand("Interior/SideTableWood", 1124, -600, Way::South);
	r.On(table, "Interior/MagazinesPile", 2, 0, 59, 30);
	r.Stand("Interior/LobbyChairB", 1118, -520, Way::South, -14);
	r.Put("Props/Plant", 1130, -790, Way::South);
	r.Put("Props/Plant", 912, -1130, Way::South);
	r.Stand("Interior/VendingMachine", 1010, -1168, Way::East);
	r.Hang("Props/PictureMatterhorn", 882.5, -400, 166, Way::North);
	r.Hang("Props/PictureSunflowers", 882.5, -580, 166, Way::North);
	r.Hang("Props/PictureChrysanthemums", 882.5, -960, 160, Way::North);
	r.Hang("Interior/Extinguisher", 882.5, 470, 92, Way::North);
	r.Hang("Interior/CallPoint", 882.5, 430, 142, Way::North);
	r.Hang("Interior/SignExitWallLeft", 882.5, 690, 240, Way::North);
	r.CeilingLamp("Interior/CeilingLampFlat", 1010, -860, false);
	r.CeilingLamp("Interior/CeilingLampFlat", 1010, 640, false);

	// What the blast threw in.
	r.Put("Interior/GlassHeap", 1080, 110, Way::South, 20);
	r.Put("Interior/GlassShards", 1000, 40, Way::South, 80);
	r.Put("Interior/GlassShards", 960, 280, Way::South, 200);
	r.OnFloor("Marks/GlassScatter", 1040, 170, 220, 220, 30);
	r.OnFloor("Marks/GlassScatter", 980, 380, 180, 180, 110, 0.8);
	r.OnFloor("Marks/DustSpread", 1030, 60, 250, 250);
	r.OnFloor("Marks/DustSpread", 1010, 330, 220, 220, 130, 0.8);
	r.OnFloor("Marks/DustFootprints", 1008, -210, 100, 250, 0, 0.9);
	r.Put("Interior/PlasterChunks", 960, 130, Way::South, 20);
	r.Put("Interior/BricksLoose", 1070, 250, Way::South, 60);
	r.Put("Interior/PapersLoose", 940, -120, Way::South, 60);
	r.OnWall("Marks/CrackA", 882, 60, 250, Way::North, 90, 150);
	r.OnWall("Marks/CrackStair", 882, 360, 130, Way::North, 150, 120, 0.8);
	r.OnCeiling("Marks/CrackB", 1000, -120, 250, 110, 80);
	r.OnWall("Marks/SootSoft", 882, 30, 230, Way::North, 200, 180, 0.6);
	r.OnCeiling("Marks/SootSoft", 1100, 40, 200, 220, 0, 0.8);
}

/** The way down: x 414 to 876, y 400 to 1200. */
inline void WakeLanding(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintGrey";
	look.Lower = "PaintBlueGrey";
	look.LowerTo = 130;
	look.Floor = "FloorTerrazzo";
	look.Skirting = "PaintCharcoal";
	r.Room(400, 400, 876, 1200, look);
	r.DoorLeaf("Interior/DoorFire", 876, 600, Way::South, false, 172, 130);
	r.Hang("Interior/SignExitWall", 520, 406, 262, Way::East);
	r.Hang("Interior/FireHoseCabinet", 869.5, 760, 110, Way::South);
	r.Hang("Interior/LampWall", 799.5, 880, 188, Way::South);
	r.Hang("Interior/DirectoryBoard", 799.5, 980, 155, Way::South);
	r.Stand("Interior/BenchHall", 640, 1174, Way::West);
	r.Put("Props/Plant", RoomKit::Tipped(r.At(740, 850, 17, Way::South, 30), 90));
	r.Put("Interior/PlasterChunks", 760, 800, Way::South, 30);
	r.Put("Interior/ShoeLost", 700, 690, Way::South, 110);
	r.Put("Interior/PapersLoose", 716, 500, Way::South, 60);
	r.Put("Interior/Newspaper", 600, 1130, Way::South, 20);
	r.CeilingLamp("Interior/LightPanel60", 630, 600, false, 0, 56, 56);
	r.Below("Interior/SmokeDetector", 700, 760);
	ShakenWall(r, 560, 406, Way::East, 160, false);
	r.OnWall("Marks/CrackA", 869.5, 700, 250, Way::South, 90, 150);
	r.OnFloor("Marks/DirtFloor", 640, 640, 200, 200, 0, 0.6);
	r.OnWall("Marks/SootFan", 799.5, 1070, 206, Way::South, 200, 250, 0.8);
}

/** Everything on the top floor. */
inline void FurnishWake(RoomKit& r)
{
	WakeFlat(r);
	WakeCorridor(r);
	WakeOffice(r);
	WakeGallery(r);
	WakeLanding(r);
	r.DoorFrames(-1200, -1200, 1200, 1200);
}
}
