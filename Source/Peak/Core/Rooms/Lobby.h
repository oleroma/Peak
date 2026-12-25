// Alder, storey 0: the hall of a tower of 1967. Green marble, bronze and travertine, two storeys high behind the glass. People left it
// running: their bags stand by the lifts, the doors to the court hang open, and the wall of bronze bars still has its light.
//
//      x 1175 +--shutter--+-----glass-----+--shutter--+-----------+
//             | mail room |  lift hall    |  strip    |           |
//             |   (fire)  L               +-stairs----+   court   |
//             |           L     bench     |  (player) |   side    |
//             |           L               +-----------+           |
//         400 |        door    planter    |  stairs up            |
//             |           |  directory    |                       |
//           0 +--door--+--+--key wall-----+                 cafe  |
//             | way    | burnt  gates desk    planter      counter|
//        -400 +        + stairs ====  L--+----+----------glass----+
//             |                          |    | doors
//             |   entrance, two storeys high  == to the court
//             |  seats     wall of bars       |
//     x -1175 +-------------------------------+
//          y -1175                           400                 1175
#pragma once

#include "Common.h"

namespace PeakCore::Rooms
{
/** The middle of each lift along the wall at y -400, from the way in to the glass front. 1 is jammed, 2 open. */
constexpr double LiftAt(int n) { return 470.0 + n * 180.0; }
/** How wide the opening of the burnt stairs is. */
inline constexpr double FireDoors = 186.0;

namespace LobbyParts
{
constexpr double High = 360.0 + RoomKit::StoreyTop; // the ceiling of the entrance

inline RoomLook Stone()
{
	RoomLook look;
	look.Walls = "StoneLobby";
	look.Floor = "FloorTerrazzo";
	look.Ceiling = "PaintCharcoal";
	look.Skirting = nullptr;
	return look;
}

/** Four metres of dark ceiling, and the joints of the floor below them. */
inline void Bay(RoomKit& r, const char* ceiling, double x, double y, double high = RoomKit::StoreyTop, bool lit = false)
{
	if (lit)
	{
		r.CeilingLamp(ceiling, x, y, true, 0, 50, 50, high - RoomKit::Sheet);
	}
	else
	{
		r.Below(ceiling, x, y, high - RoomKit::Sheet);
	}
	r.Put("Interior/LobbyStrips", x, y, Way::East);
}

inline void Column(RoomKit& r, double x, double y, bool upper = false)
{
	r.Stand("Interior/LobbyColumn", r.At(x, y, 0, Way::East));
	if (upper)
	{
		r.Stand("Interior/LobbyColumnHigh", r.At(x, y, 360, Way::East));
	}
}

/** A trough of granite with ferns and one small tree. */
inline void Planter(RoomKit& r, double x, double y, Way way, bool tree)
{
	const Frame box = r.Stand("Interior/LobbyPlanter", r.At(x, y, 0, way));
	r.On(box, tree ? "Interior/PlantPachira" : "Interior/PlantCalathea", -34, 1, 62, r.Some(0, 360));
	r.On(box, "Interior/PlantFern", 22, -1, 62, r.Some(0, 360));
	r.On(box, "Interior/PlantCalatheaSmall", -4, 6, 62, r.Some(0, 360));
	r.On(box, "Interior/PlantFernSmall", 50, 3, 62, r.Some(0, 360));
	r.On(box, "Interior/PlantFernSmall", -56, -4, 62, r.Some(0, 360));
}

/**
 * The city as bars of bronze on the southern wall, 13 m wide: blocks of bars that end at one height are its houses. Where the wall
 * was shaken some have come down and lie on the floor.
 */
inline void WallOfBars(RoomKit& r, double wall)
{
	constexpr double Pitch = 10.5, From = -1085.0, To = 270.0;
	double top = 300, foot = 110, out = 1.0;
	int left = 0;
	for (double y = From; y < To; y += Pitch)
	{
		if (left-- <= 0)
		{
			left = 2 + static_cast<int>(r.Rng.Index(7));
			const double middle = 1.0 - std::fabs(y + 330.0) / 760.0; // the towers stand near the middle
			top = 215.0 + 330.0 * std::max(middle, 0.0) * r.Some(0.35, 1.0) + r.Some(0, 60);
			foot = 70.0 + r.Some(0, 70);
			out = r.Some(0.5, 1.5);
			y += r.Maybe(0.35) ? Pitch : 0.0;
		}
		const bool fell = y > -905 && y < -845;
		const double lift = r.Some(0, 14);
		if (!fell)
		{
			r.Put("Interior/LobbyBar", r.At(wall, y, foot + lift, Way::North), {1, 1, 1}, {1, out, (top - foot - lift + r.Some(-9, 9)) * 0.01});
		}
	}
	for (const double x : {0.0, 26.0, 44.0, 95.0})
	{
		const Frame lying = RoomKit::Tipped(r.At(wall + 95 + x, -840 + x * 0.8, 3.5, Way::West, 8 + x * 0.6), -90);
		r.Put("Interior/LobbyBar", lying, {1, 1, 1}, {1, 1, 2.2});
	}
}

/** From the doors to the wall of bars, two storeys high. */
inline void Entrance(RoomKit& r)
{
	constexpr double South = -1175.0, Edge = -400.0;
	RoomLook look = Stone();
	r.Room(-1200, -1200, Edge, 400, look);
	// What Room() does not reach: the upper storey.
	r.Board("StoneLobby", {South, -1175, RoomKit::StoreyTop}, {South + RoomKit::Sheet, 376, High});
	r.Board("StoneLobby", {Edge - 6 - RoomKit::Sheet, -800, RoomKit::StoreyTop}, {Edge - 6, -400, High});
	r.Board("StoneLobby", {Edge - 0.5 - RoomKit::Sheet, -800, RoomKit::StoreyTop - 1}, {Edge - 0.5, -400, 362});
	for (const double y : {-1000.0, -200.0, 200.0})
	{
		r.Stand("Interior/LobbyScreen", r.At(Edge, y, 360, Way::South));
	}
	for (const double x : {-1000.0, -600.0})
	{
		for (const double y : {-1000.0, -600.0, -200.0, 200.0})
		{
			const bool lit = x < -900 && (y == -600.0 || y == -200.0);
			Bay(r, x > -900 && y == -600.0 ? "Interior/LobbyCeilingTorn" : lit ? "Interior/LobbyCeiling" : "Interior/LobbyCeilingDark", x, y, High, lit);
		}
	}
	for (const double y : {-1175.0, -400.0, 400.0})
	{
		Column(r, -1175, y, true);
		Column(r, Edge, y, true);
	}

	WallOfBars(r, South + RoomKit::Sheet);
	for (const double y : {-985.0, -585.0, -185.0, 175.0})
	{
		r.Stand("Interior/LobbyCove", r.At(South + RoomKit::Sheet, y, 0, Way::North), {1, 1, 1}, y > 0 ? Vec3{0.98, 1, 1} : Vec3{1, 1, 1});
	}
	r.Stand("Interior/LobbyShutter", r.At(-600, -1192, 0, Way::East));

	// Seats before the wall, and more by the glass.
	r.Put("Interior/RugModern", -996, 118, Way::East, 1.0, {0.8, 0.72, 0.62});
	r.Stand("Interior/SofaLeather", -846, 130, Way::South, 0.6);
	r.Stand("Interior/SofaLeather", -1149, 126, Way::North, -0.8);
	const Frame low = r.Stand("Interior/LobbyTable", -998, 128, Way::East);
	r.On(low, "Interior/MagazinesPile", -14, 6, 39, 30);
	r.On(low, "Interior/MugB", 18, -10, 39, 120);
	r.On(low, "Interior/Newspaper", 8, 18, 39, -12);
	r.Put("Interior/RugModern", -1000, -970, Way::East, 91.0, {0.8, 0.72, 0.62});
	r.Stand("Interior/LobbyChair", -1106, -975, Way::North, 8);
	r.Stand("Interior/LobbyChair", -1010, -1090, Way::East, -10);
	r.Stand("Interior/LobbyChair", -884, -1000, Way::South, 24);
	const Frame other = r.Stand("Interior/LobbyTable", -1000, -978, Way::East);
	r.On(other, "Interior/NotebookPen", -6, 10, 39, 20);
	r.On(other, "Interior/MugA", 16, -8, 39, 40);
	Planter(r, -780, -120, Way::East, true);
	Planter(r, -845, -1138, Way::East, false);

	// The way out.
	r.Put("Interior/LobbyMat", r.At(-600, 288, RoomKit::Ground, Way::West));
	r.Put("Interior/GlassShards", -640, 318, Way::West, 20);
	r.Put("Interior/GlassShards", -540, 250, Way::West, 140);
	r.Put("Interior/GlassHeap", -735, 372, Way::West, 2);
	r.OnFloor("Marks/DustSpread", -590, 260, 420, 300, 6, 1.0);
	r.OnFloor("Marks/DustFootprints", -600, 60, 120, 340, 4, 0.8);
	r.OnFloor("Marks/DustFootprints", -470, -300, 120, 340, 152, 0.6);
	r.OnFloor("Marks/PaperScraps", -660, -20, 260, 260, 40);
	r.Hang("Interior/SignExitDoor", -600, 374, 262, Way::West);

	// What fell down, and what was dropped.
	r.Put("Interior/PlasterChunks", -610, -560, Way::East, 35);
	r.Put("Interior/CeilingPanelsFallen", -560, -650, Way::East, 70, {0.25, 0.22, 0.2});
	r.OnFloor("Marks/DustSpread", -600, -600, 340, 340, 80, 0.9);
	r.OnFloor("Marks/GlassScatter", -700, 330, 240, 160, 10);
	static constexpr double Bags[][3] = {{-1140, -742, 12}, {-1086, -706, 48}, {-700, 118, 80}};
	for (const auto& bag : Bags)
	{
		r.Stand("Props/Suitcase", bag[0], bag[1], Way::East, bag[2]);
	}
	r.Put("Interior/PapersLoose", -520, -60, Way::East, 25);
	r.Put("Interior/PapersLoose", -838, -420, Way::East, 160);
	r.Put("Interior/ShoeLost", -560, -820, Way::East, 110);
	r.Put("Interior/HatA", -660, 196, Way::East, 60);
	r.Put("Interior/ScarfHook", RoomKit::Tipped(r.At(-742, -286, 4, Way::East, 40), 90));
	r.Put("Interior/Backpack", RoomKit::Tipped(r.At(-930, 236, 10, Way::South, 30), 80));
}

/** The desk, the wall behind it with the name and the clocks, and the gates beside it. */
inline void Reception(RoomKit& r)
{
	constexpr double Wall = 54.0; // the southern face of the key wall
	r.Room(-400, -400, 60, 400, Stone());
	r.Board("PanelWalnut", {Wall - 1.6, -58, 0}, {Wall - 0.5, 328, 326});
	const Frame wall = r.At(Wall - 1.6, 135, 0, Way::South);
	r.Put("Interior/LobbyClocks", RoomKit::Turned(wall, {0, 0, 262}, 0));
	r.Put("Interior/LobbyName", RoomKit::Turned(wall, {0, 0, 186}, 0));

	const Frame desk = r.Stand("Interior/LobbyDesk", r.At(-344, 150, 0, Way::South));
	r.On(desk, "Interior/MonitorOnB", -92, -70, 74, 186);
	r.On(desk, "Interior/Keyboard", -90, -92, 74, 180);
	r.On(desk, "Interior/MonitorOff", 24, -68, 74, 172);
	r.On(desk, "Interior/Keyboard", 22, -90, 74, 177);
	r.On(desk, "Interior/PhoneDesk", -34, -74, 74, 190);
	r.On(desk, "Interior/PaperTray", 88, -70, 74, 180);
	r.On(desk, "Interior/LampOffice", -150, -82, 74, 150);
	r.On(desk, "Interior/MugA", -118, -44, 115, 30);
	r.On(desk, "Interior/NotebookPen", 52, -26, 115, 8);
	r.On(desk, "Interior/PapersLoose", 104, -30, 115.2, 4);
	r.Stand("Interior/ChairOfficeC", -190, 96, Way::South, 34);
	r.Put("Interior/ChairOfficeB", RoomKit::Tipped(r.At(-6, 268, 27, Way::East, 150), 90));
	r.Put("Interior/PapersLoose", -150, 210, Way::East, 70);

	for (const double y : {-200.0, 200.0})
	{
		Bay(r, "Interior/LobbyCeilingDark", -200, y);
	}
	// With the power gone the gates stand open.
	r.Stand("Interior/SpeedGateOpen", r.At(-330, -307, RoomKit::Ground, Way::South));
	r.Stand("Interior/SpeedGateOpen", r.At(-330, -197, RoomKit::Ground, Way::South));
	r.Stand("Interior/BarrierPost", -422, -30, Way::East);
	r.Put("Interior/SignExit", r.At(-396, -86, RoomKit::StoreyTop - 2, Way::North));
	r.OnFloor("Marks/WearPath", -330, -250, 220, 420, 90, 0.5);

	// The burnt stairs. Something behind the doors still burns.
	r.DoorLeaf("Interior/DoorFire", -400, -646.5, Way::South, false, 4, 93);
	r.DoorLeaf("Interior/DoorFire", -400, -553.5, Way::South, true, 17, 93);
	r.OnWall("Marks/SootFan", -406, -600, 268, Way::South, 300, 180);
	r.OnWall("Marks/SootStreaks", -406, -600, 420, Way::South, 260, 300, 0.8);
	r.OnFloor("Marks/ScorchFloor", -450, -570, 180, 120, 20, 0.8);
	r.Hang("Interior/SignExitDoor", -406, -600, 236, Way::South);
	r.Hang("Interior/FireHoseCabinet", -406, -452, 128, Way::South);
}

/** Four lifts under a ceiling of light that went out, the board with all names, somewhere to wait. */
inline void LiftHall(RoomKit& r)
{
	r.Room(60, -400, 1200, 400, Stone());
	static constexpr const char* Doors[] = {"Interior/LiftBronzeShut", "Interior/LiftBronzeJammed", "Interior/LiftBronzeOpen", "Interior/LiftBronzeShut"};
	for (int n = 0; n < 4; ++n)
	{
		r.Stand(Doors[n], r.At(LiftAt(n), -394, RoomKit::Ground, Way::East));
		if (n < 3)
		{
			r.Hang("Interior/LiftPanel", LiftAt(n) + 90, -394, 112, Way::East, {1.0, 0.76, 0.5});
			r.Stand("Interior/LobbyUrn", r.At(LiftAt(n) + 90, -374, RoomKit::Ground, Way::East));
		}
	}
	for (const double x : {200.0, 600.0, 1000.0})
	{
		for (const double y : {-200.0, 200.0})
		{
			const bool lit = x > 900 && y < 0;
			Bay(r, lit ? "Interior/LobbyOpalLit" : "Interior/LobbyOpal", x, y, RoomKit::StoreyTop, lit);
		}
	}
	for (const double x : {400.0, 1175.0})
	{
		for (const double y : {-400.0, 400.0})
		{
			Column(r, x, y);
		}
	}
	r.Stand("Interior/LobbyDirectory", RoomKit::Turned(r.At(66.4, 134, 0, Way::North), {0, 0, 168}, 0));
	Planter(r, 480, 60, Way::East, false);
	r.Stand("Interior/LobbyBench", 770, 362, Way::West);
	r.Stand("Interior/LobbyBench", 1085, 0, Way::South);
	r.Hang("Interior/SignExitWallLeft", 480, 394, 236, Way::West);
	r.Hang("Interior/Extinguisher", 706, 394, 96, Way::West);
	r.Hang("Interior/LightEmergency", 440, 394, 262, Way::West);

	// Six people waited here.
	r.Stand("Props/Suitcase", 742, -262, Way::East, 24);
	r.Stand("Props/Suitcase", 900, -330, Way::East, -40);
	r.Put("Interior/Backpack", 560, -300, Way::East, 200);
	r.Put("Interior/ShoesWomen", 690, -190, Way::East, 60);
	r.Put("Interior/PapersLoose", 610, -236, Way::East, 15);
	r.Put("Interior/PapersLoose", 820, 90, Way::East, 200);
	r.Put("Interior/Newspaper", 806, 356, Way::West, 12);
	r.On(r.At(742, 362, 44.5, Way::West), "Interior/HatA", 0, 0, 0, 30);
	r.OnFloor("Marks/SpillCoffee", 660, -150, 90, 70, 30);
	r.Put("Interior/CeilingPanelBroken", 218, 96, Way::East, 30, {1.2, 1.15, 1.0});
	r.OnFloor("Marks/DustSpread", 240, 120, 300, 300, 0, 0.8);
	r.OnFloor("Marks/GlassScatter", 240, 130, 180, 160, 60);
	r.OnFloor("Marks/WearPath", 560, -180, 700, 260, 0, 0.45);
	r.OnWall("Marks/CrackA", 170, 394, 250, Way::West, 90, 150);
}

/** Between the lifts and the court: chairs along the glass, and a counter for coffee under the windows of the inner corner. */
inline void CourtSide(RoomKit& r)
{
	r.Room(876, 400, 1200, 800, Stone());
	r.Room(0, 800, 1200, 1200, Stone());
	r.Room(-400, 400, 0, 1200, Stone());
	Bay(r, "Interior/LobbyCeilingDark", 1000, 600);
	for (const double x : {1000.0, 600.0, 200.0, -200.0})
	{
		Bay(r, "Interior/LobbyCeilingDark", x, 1000);
	}
	Bay(r, "Interior/LobbyCeiling", -200, 600, RoomKit::StoreyTop, true);
	Column(r, -400, 1175);
	Column(r, 400, 1175);
	Column(r, 1175, 1175);
	r.Stand("Interior/LobbyShutter", r.At(1192, 600, 0, Way::South));

	Planter(r, -260, 480, Way::East, true);
	// The counter: whoever made the coffee stood with their back to the court.
	double y = 640;
	for (int n = 0; n < 3; ++n, y += 120)
	{
		const Frame unit = r.Stand("Interior/BarCounter", r.At(-286, y, RoomKit::Ground, Way::North));
		if (n == 0)
		{
			r.On(unit, "Interior/CoffeeMachineBar", -8, -2, 110, 180);
		}
		else if (n == 1)
		{
			r.On(unit, "Interior/CashRegister", 30, -4, 110, 180);
			r.On(unit, "Interior/MugB", -34, 14, 110, 70);
			r.On(unit, "Interior/PlateStack", -8, 6, 110);
		}
		else
		{
			r.On(unit, "Interior/TakeawayBox", -20, 8, 110, 20);
			r.On(unit, "Interior/FruitBowl", 24, 2, 110);
			r.On(unit, "Interior/MugA", 2, 16, 110, 200);
		}
	}
	r.Stand("Interior/BarCounterEnd", r.At(-286, 575.4, RoomKit::Ground, Way::North));
	r.Stand("Interior/BarCounterEnd", r.At(-286, 944.6, RoomKit::Ground, Way::North));
	r.Stand("Interior/BarStoolPadded", -222, 700, Way::South, 12);
	r.Stand("Interior/BarStoolPadded", -226, 780, Way::South, -20);
	r.Put("Interior/BarStoolPadded", RoomKit::Tipped(r.At(-196, 868, 18, Way::East, 40), 90));
	r.Stand("Interior/VendingMachine", r.At(-372, 1088, RoomKit::Ground, Way::North));

	// Two tables, and the seats that look at the stairs.
	r.Stand("Interior/LobbyTable", 330, 1090, Way::East);
	r.Stand("Interior/LobbyChairB", 262, 1104, Way::North, 10);
	r.Stand("Interior/LobbyChairB", 398, 1086, Way::South, -14);
	r.Put("Interior/MugA", r.At(338, 1084, 39.5, Way::East, 20));
	r.Stand("Interior/LobbyBench", 960, 1140, Way::West);
	r.Stand("Interior/LobbyBench", 1140, 830, Way::South);
	Planter(r, 160, 836, Way::East, false);
	r.Hang("Interior/SignExitWall", 760, 806, 236, Way::East);
	r.OnFloor("Marks/SpillCoffee", -160, 830, 120, 90, 70);
	r.OnFloor("Marks/DustSpread", 40, 980, 300, 260, 30, 0.7);
	r.Put("Interior/GlassShards", -330, 1010, Way::North, 60);
	r.Put("Interior/PapersLoose", 480, 940, Way::East, 60);
	r.Put("Interior/JeansDropped", 790, 960, Way::East, 60);
	r.Stand("Props/Suitcase", 806, 1020, Way::East, 62);
}

/** Where the stairs from above end: paint, one lamp, and two doors. */
inline void StairLobby(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintOffice";
	look.Floor = "FloorTerrazzo";
	look.Lower = "PaintBlueGrey";
	look.LowerTo = 120;
	look.Skirting = "PaintCharcoal";
	r.Room(400, 400, 876, 800, look);
	r.DoorFrames(400, 390, 876, 410, "Interior/DoorFrameSteel", "SteelPanel");
	r.DoorFrames(400, 790, 876, 810, "Interior/DoorFrameSteel", "SteelPanel");
	r.DoorLeaf("Interior/DoorSteelService", 640, 800, Way::West, true, 96, 130);
	r.CeilingLamp("Interior/CeilingLampFlat", 770, 600);
	r.Hang("Interior/SignExitWallLeft", 720, 406, 236, Way::East);
	r.Hang("Interior/Extinguisher", 850, 406, 96, Way::East);
	r.Hang("Interior/SwitchLight", 700, 406, 106, Way::East);
	r.OnWall("Marks/HandsDoor", 520, 406, 115, Way::East, 60, 70, 0.7);
	r.OnWall("Marks/CrackB", 870, 600, 210, Way::South, 200, 90);
	r.OnWall("Marks/DirtSkirting", 780, 794, 20, Way::West, 180, 35, 0.6);
	r.OnFloor("Marks/DustFootprints", 600, 560, 110, 300, 10, 0.7);
	r.Put("Interior/PlasterPileSmall", 830, 740, Way::East, 40);
}

/** Behind the lifts: parcels, a trolley, a table to sort letters, and the ceiling that came down burning. */
inline void MailRoom(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintOffice";
	look.Floor = "FloorVinyl";
	look.Ceiling = "CeilingPanelsStained";
	look.Skirting = "PaintCharcoal";
	r.Room(0, -1200, 1200, -606, look);
	r.Room(0, -606, 394, -400, look);
	r.DoorFrames(0, -1200, 380, -390, "Interior/DoorFrameSteel", "SteelPanel");
	r.CeilingLamp("Interior/CeilingLampFlat", 240, -620);
	static constexpr double Parcels[][3] = {{452, -640, 5}, {540, -646, 182}, {630, -642, -6}, {330, -1130, 95}, {90, -800, 88}, {720, -650, 174}, {980, -700, 30}};
	for (const auto& p : Parcels)
	{
		r.Stand("Interior/ParcelStack", p[0], p[1], Way::West, p[2]);
	}
	const Frame table = r.Stand("Interior/DiningTableWood", 930, -900, Way::South, 2);
	r.On(table, "Interior/MailPile", -40, 6, 75, 10);
	r.On(table, "Interior/PaperTray", 30, -6, 75, 4);
	r.Stand("Interior/ServerTrolley", 332, -760, Way::South, 14);
	r.Stand("Interior/Letterboxes", RoomKit::Turned(r.At(6.4, -520, 0, Way::North), {0, 0, 120}, 0));
	r.Put("Interior/MailPile", 230, -860, Way::East, 40);
	r.Put("Interior/PapersLoose", 300, -930, Way::East, 120);
	r.OnWall("Marks/SootCorner", 1175, -1100, 250, Way::South, 160, 160);
	r.OnCeiling("Marks/SootCeiling", 620, -960, 420, 340);
	r.OnFloor("Marks/ScorchFloor", 600, -960, 380, 240, 12);

	// The way from there to the entrance.
	r.Room(-400, -1200, 0, -800, Stone());
	Bay(r, "Interior/LobbyCeilingDark", -200, -1000);
	r.Hang("Interior/LightEmergency", -200, -806, 250, Way::West);
	r.Stand("Interior/WasteBin", -46, -1120, Way::East);
	r.OnWall("Marks/HandsDoor", -6, -890, 115, Way::South, 60, 70, 0.6);
	r.OnFloor("Marks/DragMarks", -250, -985, 260, 120, 90, 0.6);
}
}

inline void FurnishLobby(RoomKit& r)
{
	LobbyParts::Entrance(r);
	LobbyParts::Reception(r);
	LobbyParts::LiftHall(r);
	LobbyParts::CourtSide(r);
	LobbyParts::StairLobby(r);
	LobbyParts::MailRoom(r);
}
}
