// The server floor, storey 12. Everything else in the city went dark, but these machines run on batteries: their own small lights are most
// of the light in the hall. Around it are the guard's hall with the gates, the control room whose wall of screens tells what fell and
// when, and the rooms where the night shift ate and slept. The batteries behind the hall burn. The rule here is that machines glow and
// rooms do not.
#pragma once

#include "Clinic.h"

namespace PeakCore::Rooms
{
const Vec3 ServerPaint{0.62, 0.68, 0.72};

inline RoomLook ServerLook()
{
	RoomLook look;
	look.Walls = "PaintGrey";
	look.Lower = "PaintCharcoal";
	look.LowerTo = 104.0;
	look.Floor = "FloorEpoxy";
	look.Ceiling = "CeilingConcrete";
	look.Skirting = nullptr;
	return look;
}

inline RoomLook NightLook(const char* walls, const char* floor)
{
	RoomLook look;
	look.Walls = walls;
	look.Floor = floor;
	look.Ceiling = "CeilingPanelsClean";
	look.Skirting = "PaintCharcoal";
	look.Hung = ClinicHung;
	return look;
}

inline void ServerTube(RoomKit& r, double x, double y, bool warm, double turnDeg = 0.0) { r.CeilingLamp("Interior/LightTube150", x, y, warm, turnDeg, 140, 25); }

/** A row of racks along x, side by side. `open` counts the ones without a door, `none` is left out. */
inline void RackRow(RoomKit& r, double from, double y, int many, Way way, unsigned open, int none = -1)
{
	for (int n = 0; n < many; ++n)
	{
		if (n != none)
		{
			r.Stand((open >> n) & 1u ? "Interior/RackOpen" : "Interior/RackShut", from + 30.5 + n * 61.0, y, way);
		}
	}
}

/** The stairs, the sign of the hall and what was meant to save it. */
inline void ServerLanding(RoomKit& r)
{
	RoomLook look = ServerLook();
	look.Walls = "BlockworkBare";
	look.Lower = nullptr;
	r.Room(400, 400, 1200, 800, look);
	OfficeWindow(r, 1175, 510, Way::South, 0.0, 0.0, false);
	OfficeWindow(r, 1175, 690, Way::South, 0.0, 0.0, false);
	LineWindows(r, Way::South, 425, 794, "BlockworkBare");
	r.DoorLeaf("Interior/DoorSteelService", 620, 400, Way::East, true, 101, 120, ServerPaint);
	r.Hang("Interior/SignHall", 518, 406, 158, Way::East);
	r.Hang("Interior/DoorCardReader", 546, 406, 112, Way::East);
	r.Hang("Interior/CallPoint", 716, 406, 140, Way::East);
	r.Hang("Interior/Extinguisher", 756, 406, 92, Way::East);
	r.Stand("Interior/GasBottles", 900, 406, Way::East);
	r.Stand("Interior/GasBottles", 1060, 406, Way::East);
	r.Hang("Interior/SignExitWall", 520, 794, 236, Way::West);
	r.Hang("Interior/ElectricalPanel", 760, 794, 150, Way::West);
	r.Hang("Interior/ElectricalPanel", 830, 794, 150, Way::West);
	r.Stand("Interior/HandTruck", r.At(950, 762, RoomKit::Ground, Way::West, 8), {{Surface::Steel, {-24, -10, 0}, {24, 10, 120}}});
	r.Put("Interior/ParcelStack", 1050, 750, Way::West, -9);
	r.Put("Interior/CableReel", 1110, 660, Way::South, 20);
	r.Put("Interior/PapersLoose", 760, 610, Way::East, 60);
	r.Put("Interior/MugB", RoomKit::Tipped(r.At(700, 520, RoomKit::Ground + 4, Way::East, 130), 90));
	r.OnFloor("Marks/SpillCoffee", 712, 536, 50, 44, 60, 0.8);
	ServerTube(r, 640, 600, false);
	constexpr double High = RoomKit::StoreyTop - RoomKit::Sheet - 30.0;
	r.Put("Interior/CableTray", r.At(1000, 470, High, Way::East));
	r.Put("Interior/PipeSprinkler", r.At(1000, 560, High, Way::East));
	r.Put("Interior/PipeSprinkler", r.At(800, 560, High, Way::East));
	r.OnFloor("Marks/WearPath", 610, 540, 110, 260, 0, 0.5);
	r.OnFloor("Marks/DirtFloor", 960, 620, 260, 220, 20, 0.7);
	r.OnWall("Marks/CrackStair", 980, 794, 200, Way::West, 200, 150, 0.7);
	r.OnWall("Marks/ScuffsA", 660, 794, 60, Way::West, 180, 60, 0.6);
}

/** Three rows with a gap across them. The fronts of the first two look at each other, so that aisle is bright and the others are not. */
inline void ServerHall(RoomKit& r)
{
	RoomLook look = ServerLook();
	look.Walls = "SteelPanel";
	look.Lower = nullptr;
	look.Floor = "FloorRaised";
	r.Room(-150, -400, 1200, 400, look);
	for (const double y : {-290.0, -110.0, 110.0, 290.0})
	{
		OfficeWindow(r, 1175, y, Way::South, y == -110.0 ? 0.62 : 1.0, y == -110.0 ? 8.0 : 0.0, false, {0.7, 0.72, 0.75});
	}
	LineWindows(r, Way::South, -394, 394, "PaintGrey");

	RackRow(r, -20, 222, 6, Way::West, 0b010010);
	RackRow(r, 470, 222, 7, Way::East, 0b0100100);
	r.Stand("Interior/CoolingUnit", 943, 222, Way::East);
	RackRow(r, -20, -15, 6, Way::East, 0b000101);
	RackRow(r, 470, -15, 7, Way::East, 0b1001000);
	r.Stand("Interior/CoolingUnit", 943, -15, Way::East);
	r.Stand("Interior/CoolingUnit", 25, -235, Way::East);
	RackRow(r, 71, -235, 5, Way::East, 0b00110);
	RackRow(r, 470, -235, 4, Way::East, 0b1000);
	r.Stand("Interior/RackEmpty", 866, -235, Way::East);
	r.Stand("Interior/RackShut", 927, -235, Way::East);

	// Two racks are taken out for repair. Whoever worked there left everything as it was.
	const Frame trolley = r.Stand("Interior/ServerTrolley", 772, -248, Way::West, 14);
	r.On(trolley, "Interior/MugA", -28, 12, 87.4, 40);
	r.Put("Interior/FloorTileUp", 752, -152, Way::East, 90);
	r.Put("Interior/CableSpill", 800, -196, Way::East, 30);
	r.Put("Interior/CableSpill", 690, -178, Way::East, 0);
	r.Put("Interior/ToolboxMetal", 700, -342, Way::East, 20);
	r.Put("Interior/PapersLoose", 860, -340, Way::East, 120);
	r.Put("Interior/JacketChair", RoomKit::Turned(r.Floor, {866, -186, 190}, 0.0));

	// In the gap across the rows the ceiling came down on somebody's way out.
	r.Put("Interior/CableBundle", RoomKit::Turned(r.Floor, {418, 60, RoomKit::StoreyTop - 6}, 0.5));
	r.Put("Interior/CableSpill", 400, 214, Way::North, 20);
	r.Put("Interior/PapersLoose", 430, 84, Way::East, 200);
	r.Put("Interior/PlasterChunks", 390, -190, Way::East, 40, {0.8, 0.8, 0.8});
	r.Put("Interior/ShoeLost", 1010, 60, Way::East, 70);
	r.Put("Interior/CartonBox", 1130, 366, Way::West, 12);
	r.Put("Interior/CartonBox", 1134, -196, Way::South, -20);
	r.Put("Interior/CableReel", -96, 366, Way::West, 50);
	r.Stand("Interior/LadderAluminium", -122, 236, Way::North);

	constexpr double High = RoomKit::StoreyTop - RoomKit::Sheet - 30.0;
	for (double x = -44.0; x <= 1100.0; x += 200.0)
	{
		for (const double y : {222.0, -15.0, -235.0})
		{
			r.Put("Interior/CableTray", r.At(x, y, High, Way::East));
		}
		r.Put("Interior/DuctRound", r.At(x, -135, High, Way::East));
		r.Put("Interior/PipeSprinkler", r.At(x, 332, High, Way::East));
	}
	for (const double y : {60.0, -60.0})
	{
		r.Put("Interior/CableTray", r.At(405, y, High - 18, Way::North));
	}
	ServerTube(r, 405, 105, true);
	ServerTube(r, 1080, -20, true, 90);
	const double top = RoomKit::StoreyTop - RoomKit::Sheet;
	for (const double x : {120.0, 700.0})
	{
		r.Below("Interior/LightTube150Off", x, 105, top);
		r.Below("Interior/LightTube150Off", x, 370, top);
		r.Below("Interior/LightTube150Off", x, -345, top);
	}
	r.Below("Interior/SmokeDetector", 620, 105, top);
	r.Below("Interior/Camera", -110, 380, top);
	r.Hang("Interior/SignExitWall", -144, 0, 236, Way::North);
	r.Hang("Interior/SignExitDoor", 620, 394, 236, Way::West);
	r.Hang("Interior/CallPoint", 716, 394, 140, Way::West);
	r.Hang("Interior/SignBatteries", 912, -394, 160, Way::East);
	r.Hang("Interior/Extinguisher", 260, -394, 92, Way::East);
	r.DoorLeaf("Interior/DoorSteelService", 1000, -400, Way::East, true, 88, 120, ServerPaint);
	r.OnFloor("Marks/WearPath", 420, 100, 110, 600, 0, 0.4);
	r.OnFloor("Marks/DustFootprints", 405, -240, 100, 260, 0, 0.7);
	r.OnWall("Marks/SootSoft", 1000, -394, 270, Way::East, 220, 110, 0.9);
	r.OnCeiling("Marks/SootCeiling", 1000, -330, 260, 200, 0, 0.9);
	r.OnFloor("Marks/DustSpread", 400, -190, 160, 160, 0, 0.8);
}

/** The batteries that feed all this. One cabinet burnt out, the next ones wait their turn. */
inline void BatteryRoom(RoomKit& r)
{
	const Vec3 black{0.10, 0.09, 0.085}, singed{0.42, 0.38, 0.35};
	RoomLook look = ServerLook();
	look.Lower = nullptr;
	r.Room(0, -1200, 1200, -400, look);
	for (const double x : {110.0, 290.0, 510.0, 690.0, 910.0, 1090.0})
	{
		OfficeWindow(r, x, -1175, Way::East, 0.0, 0.0, false);
	}
	for (const double y : {-1090.0, -910.0, -690.0, -510.0})
	{
		OfficeWindow(r, 1175, y, Way::South, 0.0, 0.0, false);
	}
	LineWindows(r, Way::East, 0, 1200, "PaintGrey");
	LineWindows(r, Way::South, -1200, -406, "PaintGrey");

	r.Stand("Interior/UpsCabinet", 150, -720, Way::West, 0, {0.8, 0.77, 0.74});
	r.Stand("Interior/UpsCabinet", 212, -720, Way::West, 0, singed);
	r.Stand("Interior/UpsCabinet", 274, -718, Way::West, 2, black);
	r.Stand("Interior/UpsBurnt", 392, -724, Way::West, -4);
	r.Stand("Interior/UpsCabinet", 458, -720, Way::West, 0, black);
	r.Stand("Interior/UpsCabinet", 520, -720, Way::West, 0, singed);
	r.Stand("Interior/UpsCabinet", 582, -720, Way::West);
	r.Stand("Interior/UpsCabinet", 644, -720, Way::West);
	r.Stand("Interior/UpsCabinet", 820, -1128, Way::East);
	r.Stand("Interior/UpsCabinet", 882, -1128, Way::East);
	r.Hang("Interior/ElectricalPanel", 754, -900, 150, Way::South);
	r.Hang("Interior/ElectricalPanel", 754, -980, 150, Way::South);
	r.Stand("Interior/GasBottles", 772, -930, Way::North);
	r.Hang("Interior/ElectricalPanel", 860, -406, 150, Way::West);
	r.Hang("Interior/CallPoint", 1096, -406, 140, Way::West);
	r.Hang("Interior/Extinguisher", 1140, -406, 92, Way::West);
	r.Put("Interior/JerrycanGreen", 1130, -760, Way::South, 16);
	r.Stand("Interior/GeneratorSmall", r.At(1120, -860, RoomKit::Ground, Way::South, 10), {{Surface::Steel, {-40, -28, 0}, {40, 28, 56}}});
	r.Put("Interior/CableOrange", 1040, -850, Way::East, 40);
	r.Put("Interior/BucketFiller", 60, -1120, Way::East, 40);

	constexpr double High = RoomKit::StoreyTop - RoomKit::Sheet - 30.0;
	for (const double x : {110.0, 310.0, 510.0, 710.0, 910.0, 1075.0})
	{
		r.Put("Interior/CableTray", r.At(x, -870, High, Way::East), x < 600 ? singed : Vec3{1, 1, 1});
		r.Put("Interior/PipeSprinkler", r.At(x, -990, High, Way::East));
	}
	r.Put("Interior/CableBundle", RoomKit::Turned(r.Floor, {360, -850, RoomKit::StoreyTop - 20}, 0.3), singed);
	r.Below("Interior/LightTubeHanging", 560, -960, High, 24);
	ServerTube(r, 980, -700, true);
	CeilingHole(r, 130, -560, 240, "ConcreteFracture");
	r.OnCeiling("Marks/SootCeiling", 350, -660, 420, 380);
	r.OnCeiling("Marks/SootSoft", 620, -720, 260, 260, 30, 0.9);
	r.OnWall("Marks/SootFan", 340, -406, 220, Way::West, 300, 230);
	r.OnWall("Marks/SootStreaks", 560, -406, 220, Way::West, 160, 220, 0.9);
	r.OnFloor("Marks/ScorchFloor", 340, -640, 300, 240);
	r.OnFloor("Marks/AshScatter", 380, -830, 260, 200, 20);
	r.OnFloor("Marks/DustSpread", 180, -480, 260, 220, 20);
	r.OnFloor("Marks/DustFootprints", 880, -560, 110, 300, 20, 0.8);
	r.OnFloor("Marks/DirtFloor", 520, -1050, 420, 180, 0, 0.7);
	r.OnWall("Marks/LeakRun", 1174, -790, 230, Way::South, 90, 200, 0.7);
	r.Put("Interior/PlasterPileLarge", 236, -440, Way::East, 30, {0.6, 0.6, 0.6});
	r.Put("Interior/PlasterChunks", 270, -560, Way::East, 100, singed);
	r.Put("Interior/SlabChunks", 190, -420, Way::East, 20, {0.6, 0.58, 0.56});
	r.Put("Interior/PapersLoose", 460, -960, Way::East, 40, {0.8, 0.76, 0.7});
	r.Put("Interior/HelmetYellow", 640, -1040, Way::East, 160);
}

/** Between the batteries and the stairs, and the stairs' own hall, where goods come up. */
inline void ServerGoods(RoomKit& r)
{
	RoomLook look = ServerLook();
	r.Room(-400, -1200, 0, -800, look);
	r.Room(-800, -1200, -400, -400, look);
	for (const double x : {-690.0, -510.0, -290.0, -110.0})
	{
		OfficeWindow(r, x, -1175, Way::East, 0.0, 0.0, x < -600);
	}
	LineWindows(r, Way::East, -794, 0, "PaintGrey");
	r.Stand("Interior/VendingMachine", -794, -720, Way::North);
	r.Stand("Interior/WaterCooler", -770, -806, Way::North);
	r.Put("Interior/WasteBin", -776, -860, Way::North);
	r.Stand("Interior/CrateGreen", -746, -1120, Way::East, 4);
	r.Stand("Interior/CrateGreen", r.At(-742, -1122, RoomKit::Ground + 30.1, Way::East, -7), {{Surface::Wood, {-40.8, -26.9, 0}, {40.8, 26.9, 30.1}}});
	r.Put("Interior/ParcelStack", -640, -1120, Way::East, 10);
	r.Stand("Interior/RackEmpty", -470, -1080, Way::West, 24);
	r.Put("Interior/CartonBox", -560, -1010, Way::East, 50);
	r.Hang("Interior/SignExitWallLeft", -406, -600, 236, Way::South);
	r.Hang("Interior/FireHoseCabinet", -200, -806, 128, Way::West);
	r.Hang("Interior/HandrailWall", -330, -806, 92, Way::West);
	r.Stand("Interior/CabinetOffice", -240, -1172, Way::East);
	r.Put("Interior/BucketsShut", -60, -1130, Way::East, 20);
	r.Put("Interior/PapersLoose", -330, -940, Way::East, 40);
	r.Below("Interior/LightTube150Off", -600, -900);
	r.Below("Interior/LightTube150Off", -200, -985);
	constexpr double High = RoomKit::StoreyTop - RoomKit::Sheet - 30.0;
	for (const double x : {-300.0, -100.0})
	{
		r.Put("Interior/CableTray", r.At(x, -870, High, Way::East));
		r.Put("Interior/DuctStraight", r.At(x, -1070, High, Way::East));
	}
	r.OnFloor("Marks/WearPath", -600, -760, 120, 520, 0, 0.5);
	r.OnFloor("Marks/DragMarks", -280, -990, 90, 320, 84, 0.7);
	r.OnFloor("Marks/DirtFloor", -620, -1040, 280, 220, 0, 0.7);
	r.OnWall("Marks/ScuffsB", -794, -560, 60, Way::North, 200, 60, 0.6);
	r.DoorLeaf("Interior/DoorSteelService", -700, -400, Way::East, true, 78, 120, ServerPaint);
}

/** Shelves of parts and a bench at the window, where one machine is still open. */
inline void SpareParts(RoomKit& r)
{
	r.Room(-1200, -1200, -800, -400, ServerLook());
	for (const double y : {-1090.0, -910.0, -690.0, -510.0})
	{
		OfficeWindow(r, -1175, y, Way::North, y > -600 ? 0.7 : 0.0, 0.0, false);
	}
	OfficeWindow(r, -910, -1175, Way::East, 0.0, 0.0, false);
	OfficeWindow(r, -1090, -1175, Way::East, 0.0, 0.0, false);
	LineWindows(r, Way::North, -1200, -406, "PaintGrey");
	LineWindows(r, Way::East, -1200, -806, "PaintGrey");
	const Frame bench = r.Stand("Interior/BenchWork", -806, -930, Way::South);
	r.On(bench, "Interior/LampOffice", 34, 20, 87, 150);
	r.Stand("Interior/StoolClinic", -930, -950, Way::North, 20, {0.4, 0.4, 0.42});
	r.Stand("Interior/ShelfSpares", -872, -407, Way::West);
	r.Stand("Interior/ShelfSpares", -1005, -407, Way::West);
	r.Stand("Interior/ShelfSpares", -1172, -780, Way::North);
	r.Put("Interior/CartonBox", -1090, -470, Way::West, 24);
	r.Put("Interior/CartonBox", -1120, -520, Way::West, -10);
	r.Put("Interior/CableSpill", -960, -860, Way::East, 60);
	r.Stand("Interior/RackEmpty", -1110, -1100, Way::East, 8);
	r.Below("Interior/LightTube150Off", -980, -700);
	r.DoorLeaf("Interior/DoorSteelService", -800, -600, Way::North, false, 168, 110, ServerPaint);
	r.OnFloor("Marks/DirtFloor", -980, -760, 240, 300, 0, 0.6);
	r.OnWall("Marks/ScuffsA", -806, -740, 60, Way::South, 160, 60, 0.6);
}

/** The guard's hall. His chair lies where he jumped up, and the gate for goods stands open towards the edge. */
inline void SecurityHall(RoomKit& r)
{
	RoomLook look = NightLook("PaintOffice", "FloorTerrazzo");
	look.Lower = "PaintBlueGrey";
	look.LowerTo = 112.0;
	r.Room(-1200, -400, -150, 400, look);
	for (const double y : {-290.0, 110.0, 290.0})
	{
		OfficeWindow(r, -1175, y, Way::North, y > 200 ? 0.8 : y > 0 ? 0.4 : 0.0, y > 200 ? 7.0 : 0.0);
	}
	LineWindows(r, Way::North, -394, 394, "PaintOffice");

	const Frame desk = r.Stand("Interior/SecurityDesk", -590, 44, Way::West);
	r.On(desk, "Interior/MugA", 30, -30, 74, 40);
	r.On(desk, "Interior/PhoneDesk", 66, 10, 74, 180);
	r.Put("Interior/ChairOffice", RoomKit::Tipped(r.At(-540, 190, 27, Way::North, 60), 90));
	r.Put("Interior/PapersLoose", -640, 176, Way::East, 40);
	r.Put("Interior/HatA", -690, 150, Way::East, 40, {0.12, 0.13, 0.16});
	r.Stand("Interior/CabinetFiles", -520, 392, Way::West);
	r.Stand("Interior/CabinetFilesOpen", -470, 392, Way::West);
	r.Hang("Interior/PinboardWall", -640, 394, 156, Way::West);
	r.Hang("Interior/WallClockOffice", -760, 394, 214, Way::West);
	r.Hang("Interior/SignHall", -156, -14, 160, Way::South);
	r.Hang("Interior/DoorCardReader", -156, -60, 112, Way::South);

	r.Stand("Interior/SpeedGateOpen", -840, 60, Way::South);
	r.Stand("Interior/SpeedGateNext", -840, 170, Way::South);
	r.Stand("Interior/StairRailing", -840, 304, Way::South);
	r.Stand("Interior/StairRailing", -840, -330, Way::South);
	r.Stand("Props/Plant", r.At(-1130, 340, RoomKit::Ground, Way::East), {{Surface::White, {-15, -15, 0}, {15, 15, 34}}});
	r.Stand("Interior/LobbyBench", -300, -350, Way::East);
	r.Put("Interior/Backpack", -230, -300, Way::East, 40);
	r.Put("Interior/Newspaper", -330, -270, Way::East, 200);
	r.Hang("Interior/DirectoryBoard", -480, -394, 155, Way::East);
	r.Hang("Interior/Extinguisher", -900, -394, 92, Way::East);
	r.Hang("Interior/SignExitWallLeft", -960, -394, 236, Way::East);
	r.Put("Interior/PapersLoose", -960, -120, Way::East, 150);
	r.Put("Interior/PlasterPileSmall", -1100, -330, Way::East, 40);
	r.Put("Interior/PlasterChunks", -1060, -250, Way::East, 200);
	r.Put("Interior/CeilingPanelsFallen", -1010, -40, Way::East, 60);
	r.Put("Interior/ShoeLost", -760, -200, Way::East, 200);

	ClinicLamp(r, -500, -120);
	r.CeilingLamp("Interior/LightPanel60", -950, -190, true, 0, 56, 56, ClinicPanels);
	ClinicLampOff(r, -950, 190);
	ClinicLampOff(r, -500, 220);
	r.Below("Interior/Camera", -780, 200, ClinicPanels);
	r.Below("Interior/VentCeiling", -300, 60, ClinicPanels);
	r.Below("Interior/SignExit", -840, -160, ClinicPanels, 90);
	r.OnFloor("Marks/WearPath", -560, -160, 130, 620, 90, 0.4);
	r.OnFloor("Marks/DustSpread", -1050, -200, 280, 320, 0, 0.9);
	r.OnFloor("Marks/DustFootprints", -900, -200, 110, 280, 90, 0.8);
	r.OnWall("Marks/CrackA", -1060, -394, 200, Way::East, 180, 150, 0.8);
	r.OnWall("Marks/ScuffsA", -300, 394, 60, Way::West, 180, 60, 0.5);
}

/** Where the night shift ate: the pizza is a few minutes old. */
inline void NightKitchen(RoomKit& r)
{
	r.Room(-1200, 400, -560, 800, NightLook("PaintWarm", "FloorVinyl"));
	OfficeWindow(r, -1175, 510, Way::North, 0.0);
	OfficeWindow(r, -1175, 690, Way::North, 0.6, 5.0);
	LineWindows(r, Way::North, 406, 794, "PaintWarm");
	static constexpr const char* Units[] = {"Interior/KitchenBase60", "Interior/KitchenDrawers60", "Interior/KitchenBase60"};
	for (int n = 0; n < 3; ++n)
	{
		r.Stand(Units[n], -1090 + n * 60.0, 793, Way::West);
	}
	r.Stand("Interior/KitchenSink80", -900, 793, Way::West);
	r.Stand("Interior/FridgeShut", -826, 792, Way::West);
	const Frame top = r.At(-1030, 793, 91.4, Way::West);
	r.On(top, "Interior/Microwave", 36, 32, 0);
	r.On(top, "Interior/KettleElectric", -20, 30, 0, 40);
	r.On(top, "Interior/CoffeeMachineHome", -56, 28, 0);
	r.On(top, "Interior/MugB", 2, 44, 0, 30);
	r.Hang("Interior/KitchenWall60Open", -1060, 794, 0, Way::West);

	const Frame table = r.Stand("Interior/TableDark", -960, 590, Way::East, 7);
	r.On(table, "Interior/PizzaBox", -20, 4, 75, 12);
	r.On(table, "Interior/PlateDinner", 40, -16, 75);
	r.On(table, "Interior/GlassWater", 20, -26, 75);
	r.On(table, "Interior/BottleWater", -60, 18, 75);
	r.On(table, "Interior/MugA", -54, -20, 75, 200);
	r.On(table, "Interior/Newspaper", 6, 26, 75, 60);
	r.Stand("Interior/ChairCanteen", -1000, 510, Way::East, 188);
	r.Stand("Interior/ChairCanteen", -900, 688, Way::East, 12);
	r.Put("Interior/ChairCanteen", RoomKit::Tipped(r.At(-1062, 664, 24, Way::North, 200), 90));
	r.Stand("Interior/SofaTwo", -640, 407, Way::East, 0, {0.7, 0.72, 0.76});
	r.Put("Interior/CushionA", r.At(-676, 446, 44, Way::East, 20));
	r.Put("Interior/BlanketThrown", -610, 520, Way::East, 60);
	r.Hang("Interior/WallClockOffice", -960, 406, 206, Way::East);
	r.Hang("Interior/PinboardWall", -1070, 406, 150, Way::East);
	r.CeilingLamp("Interior/LightPanel60", -920, 640, true, 0, 56, 56, ClinicPanels);
	r.Below("Interior/VentCeiling", -700, 600, ClinicPanels);
	r.DoorLeaf("Interior/DoorOffice", -850, 400, Way::East, false, 96, 120, ClinicLeaf);
	r.OnFloor("Marks/CrumbsScatter", -950, 560, 140, 120, 20, 0.8);
	r.OnFloor("Marks/WearPath", -780, 560, 110, 260, 30, 0.4);
	r.OnFloor("Marks/SpillCoffee", -1010, 700, 70, 60, 20, 0.7);
	r.OnWall("Marks/ScuffsB", -760, 794, 60, Way::West, 160, 60, 0.5);
}

/** Lockers and a bunk for the hours between two rounds. Only what falls in through the doors lights it. */
inline void NightBunks(RoomKit& r)
{
	r.Room(-560, 400, 0, 800, NightLook("PaintBlueGrey", "FloorVinyl"));
	r.Stand("Interior/LockersOpen", -190, 407, Way::East);
	r.Stand("Interior/LockersShut", -97, 407, Way::East);
	r.Stand("Interior/BunkBed", -7, 640, Way::South);
	r.Stand("Interior/LockersShut", -500, 793, Way::West);
	r.Stand("Interior/BenchHall", -330, 600, Way::North, 8);
	r.Put("Interior/ShoesMen", -150, 510, Way::East, 40);
	r.Put("Interior/Backpack", -250, 640, Way::East, 60);
	r.Put("Interior/BlanketThrown", -170, 700, Way::East, 10, {0.5, 0.55, 0.45});
	r.Put("Interior/SocksPair", -340, 700, Way::East, 60);
	r.Hang("Interior/MirrorHall", -430, 406, 150, Way::East);
	r.Hang("Interior/CoatHook", -554, 700, 176, Way::North);
	const Frame stool = r.Stand("Interior/Nightstand", -28, 494, Way::South);
	r.On(stool, "Interior/MugB", 4, 22, 50, 20);
	ClinicLampOff(r, -280, 600);
	r.Below("Interior/SmokeDetector", -400, 520, ClinicPanels);
	r.DoorLeaf("Interior/DoorOffice", -300, 400, Way::East, true, 90, 110, ClinicLeaf);
	r.OnFloor("Marks/WearPath", -300, 540, 100, 260, 10, 0.4);
	r.OnWall("Marks/ScuffsA", -270, 794, 60, Way::West, 180, 60, 0.4);
}

/** The control room. The wall of screens is its only light and tells the evening minute by minute. */
inline void ControlRoom(RoomKit& r)
{
	r.Room(-1200, 800, -100, 1200, NightLook("PaintCharcoal", "CarpetOfficeTiles"));
	for (const double x : {-1090.0, -910.0, -690.0, -510.0, -290.0})
	{
		OfficeWindow(r, x, 1175, Way::West, x == -690.0 ? 0.55 : x == -290.0 ? 1.0 : 0.85, x == -690.0 ? 9.0 : 0.0);
	}
	OfficeWindow(r, -1175, 910, Way::North, 0.9);
	OfficeWindow(r, -1175, 1090, Way::North, 0.0);
	LineWindows(r, Way::West, -1200, -106, "PaintCharcoal");
	LineWindows(r, Way::North, 806, 1200, "PaintCharcoal");
	r.Hang("Interior/VideoWall", -106, 1000, 190, Way::South);

	const auto place = [&](double x, double y, int habit)
	{
		const Frame desk = r.Stand("Interior/DeskBench", x, y, Way::South);
		r.On(desk, habit == 1 ? "Interior/MonitorOff" : "Interior/MonitorOnB", -30, -14, 74.3, 7);
		r.On(desk, habit == 2 ? "Interior/MonitorCracked" : "Interior/MonitorOn", 28, -14, 74.3, -7);
		r.On(desk, "Interior/Keyboard", -8, 18, 74.3, 2 + habit * 5);
		r.On(desk, "Interior/Mouse", 26, 20, 74.3, -10);
		r.On(desk, habit == 1 ? "Interior/PhoneDesk" : "Interior/PapersLoose", 58, 14, 74.4, -20 + habit * 40);
		r.On(desk, habit == 2 ? "Interior/TakeawayBox" : "Interior/MugB", -62, 10, 74.3, 60 + habit * 70);
	};
	place(-474, 1088, 0);
	place(-474, 925, 1);
	place(-700, 1088, 2);
	r.Stand("Interior/ChairOfficeB", -556, 1080, Way::North, 12);
	r.Stand("Interior/ChairOfficeB", -576, 900, Way::North, -58);
	r.Put("Interior/ChairOfficeB", RoomKit::Tipped(r.At(-800, 1060, 25, Way::North, 30), 90));
	r.Put("Interior/JacketChair", RoomKit::Turned(r.At(-556, 1080, 0, Way::North, 12), {0, -16, 84}, 0));
	r.Stand("Interior/CabinetOffice", -940, 807, Way::East);
	r.Stand("Interior/CabinetFiles", -1010 - 18, 807, Way::East);
	r.Hang("Interior/WhiteboardWall", -520, 806, 155, Way::East);
	r.Stand("Interior/PrinterFloor", -1100, 1110, Way::West, 0);
	r.Put("Interior/WasteBin", -380, 1150, Way::West);
	r.Put("Interior/PapersLoose", -620, 960, Way::East, 60);
	r.Put("Interior/PapersLoose", -300, 960, Way::East, 160);
	r.Put("Interior/MugA", RoomKit::Tipped(r.At(-330, 1040, RoomKit::Ground + 4, Way::East, 60), 90));
	ClinicLampOff(r, -300, 1000);
	ClinicLampOff(r, -700, 960);
	ClinicLampOff(r, -1020, 960);
	r.Below("Interior/VentCeiling", -520, 900, ClinicPanels);
	r.DoorLeaf("Interior/DoorOffice", -250, 800, Way::East, false, 98, 110, ClinicLeaf);
	r.DoorLeaf("Interior/DoorOffice", -700, 800, Way::East, true, 104, 110, ClinicLeaf);
	r.OnFloor("Marks/WearPath", -640, 870, 100, 620, 90, 0.4);
}

inline void FurnishServer(RoomKit& r)
{
	ServerLanding(r);
	ServerHall(r);
	BatteryRoom(r);
	ServerGoods(r);
	SpareParts(r);
	SecurityHall(r);
	NightKitchen(r);
	NightBunks(r);
	ControlRoom(r);
	// Nobody gets into the rest, but its windows are seen from outside.
	r.Room(-100, 800, 1200, 1200, NightLook("PaintOffice", "CarpetOfficeTiles"));
}
}
