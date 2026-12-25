// The office on storey 24, a firm that had stayed late: somebody gave a talk, somebody had a birthday, the rest still sat at their
// desks. Bare concrete overhead with ducts and cables, desks in fours with orange felt between them, a few lamps over the aisle on
// one side and nothing over the other. At the far end the ceiling came down and burns. The manager's room is the only warm light
// behind all that, and beside it are the stairs that still hold.
#pragma once

#include "Common.h"

namespace PeakCore::Rooms
{
constexpr double DeskTop = 74.0;
const Vec3 Rust{0.5, 0.36, 0.34};

inline RoomLook OfficeLook()
{
	RoomLook look;
	look.Walls = "PaintOffice";
	look.Floor = "CarpetOfficeTiles";
	look.Ceiling = "CeilingConcrete";
	look.Skirting = "PaintCharcoal";
	return look;
}

/** A sill, a radiator and a blind, which hangs straight, crooked, or not at all. */
inline void OfficeWindow(RoomKit& r, double x, double y, Way in, double blind, double tilt = 0.0, bool radiator = true, const Vec3& cloth = {1, 1, 1})
{
	DressWindow(r, {x, y, in}, {nullptr, nullptr, {1, 1, 1}, radiator});
	if (blind > 0.0)
	{
		// The columns in the corners of the storey take a hand's breadth of the last windows.
		const bool alongX = in == Way::East || in == Way::West;
		const double at = alongX ? x : y, middle = std::fabs(at) > 1000 ? std::copysign(1082.0, at) : at;
		const Frame f = RoomKit::Turned(r.At(alongX ? middle : x, alongX ? y : middle, 0, in), {0, 0.6, 299.0 - 270.0 * blind}, 0);
		r.Put("Interior/BlindVenetian", RoomKit::Leaning(f, tilt), cloth, {middle == at ? 1.3 : 1.12, 1, blind});
	}
}

/** One desk as it was left, in its own frame: whoever sat there looked towards -y. What lies on it tells one from the next. */
inline void DeskPlace(RoomKit& r, const Frame& desk, int habit)
{
	const auto on = [&](const char* model, double x, double y, double turnDeg = 0.0) { return r.On(desk, model, x, y, DeskTop, turnDeg); };
	const auto chair = [&](const char* model, double x, double y, double turnDeg) { return r.Stand(model, RoomKit::Turned(desk, {x, y, 0}, Pi + turnDeg * DegToRad)); };
	const bool two = habit == 0 || habit == 2;
	static constexpr const char* Screens[] = {"Interior/MonitorOn", "Interior/MonitorOff", "Interior/MonitorOnB", "Interior/MonitorOff", "Interior/MonitorOff", "Interior/MonitorCracked"};
	const double screenTurn = two ? 14 : r.Some(-6, 6), screenX = two ? -30 : r.Some(-8, 4);
	on(Screens[habit], screenX, -14, screenTurn);
	if (two)
	{
		on(habit == 0 ? "Interior/MonitorOnB" : "Interior/MonitorOff", 28, -14, -13);
	}
	const double keysTurn = r.Some(-7, 7), keysX = r.Some(-6, 0);
	on("Interior/Keyboard", keysX, 15, keysTurn);
	const double mouseTurn = r.Some(-20, 10), mouseY = r.Some(13, 19);
	on("Interior/Mouse", 27, mouseY, mouseTurn);
	switch (habit)
	{
	case 0: // still busy when it happened: the lamp burns, the jacket hangs over the chair
	{
		on("Interior/LampOffice", -64, -16, -24);
		on("Interior/MugA", 44, 12, 40);
		on("Interior/NotebookPen", -44, 20, 12);
		on("Interior/PhoneDesk", 63, -12, -16);
		const Frame seat = chair("Interior/ChairOffice", 14, 86, 34);
		r.On(seat, "Interior/JacketChair", 0, -23, 97);
		break;
	}
	case 1: // tidy
		on("Interior/PaperTray", -62, -14);
		on("Interior/PhoneDesk", 60, -12, -14);
		on("Interior/PaperStack", 58, 18, 8);
		on("Interior/GlassWater", 40, 2);
		chair("Interior/ChairOfficeB", -6, 72, -12);
		break;
	case 2: // eats at the desk
		on("Interior/TakeawayBox", 60, 14, 20);
		on("Interior/BottleWater", 70, -8);
		on("Interior/PapersLoose", -48, 16, 24);
		on("Interior/MugB", -66, -8, 70);
		r.Put("Interior/ChairOffice", RoomKit::Tipped(RoomKit::Turned(desk, {-20, 118, 27}, Pi + 0.6), 90));
		break;
	case 3: // drowns in paper
		on("Interior/BinderRow", 40, -20, 0);
		on("Interior/PaperStack", -60, 14, -12);
		on("Interior/PaperStack", -58, -18, 20);
		on("Interior/PapersLoose", 48, 16, 150);
		on("Interior/MugA", -36, 22, 190);
		on("Interior/PizzaBox", -34, -24, 184);
		chair("Interior/ChairOfficeC", 10, 78, 28);
		break;
	case 4: // nobody's
		on("Interior/PhoneDesk", 58, -12, -10);
		chair("Interior/ChairOffice", 0, 62, 4);
		break;
	default: // swept off
		on("Interior/PapersLoose", 40, 8, 60);
		r.Put("Interior/MugB", RoomKit::Tipped(RoomKit::Turned(desk, {-44, 14, DeskTop + 5}, 0.7), 90));
		chair("Interior/ChairOfficeB", 26, 104, 130);
		break;
	}
	if (habit != 4)
	{
		r.Stand("Interior/PedestalDrawers", RoomKit::Turned(desk, {55, 4, 0}, 0));
	}
	r.Put("Interior/PcTower", RoomKit::Turned(desk, {-64, -8, 0}, 0));
	if (habit % 2 == 0)
	{
		r.Put("Interior/WasteBin", RoomKit::Turned(desk, {30, -16, 0}, 0));
	}
}

/** Four desks, two and two face to face, with felt between them. */
inline void DeskGroup(RoomKit& r, double x, double y, const int (&habits)[4], const Vec3& felt = {1, 1, 1})
{
	for (int n = 0; n < 4; ++n)
	{
		const bool front = n < 2;
		const Frame desk = r.Stand("Interior/DeskBench", x + (n % 2 == 0 ? -80.5 : 80.5), y + (front ? 40.5 : -40.5), front ? Way::East : Way::West);
		if (front)
		{
			r.Stand("Interior/DeskScreen", RoomKit::Turned(desk, {0, -40.5, DeskTop}, 0), felt);
		}
		DeskPlace(r, desk, habits[n]);
	}
	r.Stand("Interior/DeskScreen", r.At(x, y, RoomKit::Ground + DeskTop, Way::South), felt);
}

/** What hangs below the bare ceiling: a duct, a tray of cables, water for the fire. The duct ends where the ceiling came down. */
inline void OfficeCeiling(RoomKit& r)
{
	constexpr double High = RoomKit::StoreyTop - RoomKit::Sheet - 30.0; // their rods are 30 long
	for (double x = -1000.0; x <= 800.0; x += 200.0)
	{
		r.Put("Interior/DuctStraight", r.At(x, -130, High, Way::East));
		r.Put("Interior/CableTray", r.At(x, 152, High, Way::East));
		r.Put("Interior/PipeSprinkler", r.At(x, 24, High, Way::East));
	}
	r.Put("Interior/CableTray", r.At(1000, 152, High, Way::East));
	constexpr double Fall = 27.0;
	r.Put("Interior/DuctStraight", RoomKit::Leaning(r.At(900 + 101 * Exact::Cos(Fall * DegToRad), -131, High - 101 * Exact::Sin(Fall * DegToRad), Way::East, -4), Fall));

	// Lines of light over the aisle at the windows, and dead ones everywhere else.
	const double top = RoomKit::StoreyTop - RoomKit::Sheet;
	for (const double x : {800.0, 220.0, -400.0})
	{
		r.CeilingLamp("Interior/LightLinear", x, -200, false, 0, 140, 28, top, 46);
	}
	r.CeilingLamp("Interior/LightLinear", -90, 240, false, 0, 140, 28, top, 46);
	r.CeilingLamp("Interior/LightTube150", -190, -318, true, 0, 140, 25);
	for (const double x : {510.0, -90.0, -700.0, -1000.0})
	{
		r.Below("Interior/LightLinearOff", x, -200);
	}
	for (const double x : {800.0, 510.0, 220.0, -400.0, -700.0, -1000.0})
	{
		r.Below("Interior/LightLinearOff", x, x < -600 ? 330 : 240);
	}
	for (const double x : {620.0, 0.0, -560.0})
	{
		r.Below("Interior/SpeakerCeiling", x, -60);
		r.Below("Interior/SmokeDetector", x - 60, 90);
	}
}

/** The large room: desks, tall cupboards that cut the aisles, and the wall with the plan of the week. */
inline void OfficeFloor(RoomKit& r)
{
	const RoomLook look = OfficeLook();
	r.Room(400, -400, 1200, 400, look);
	r.Room(-1200, -400, -400, 400, look);
	RoomLook core = look; // the two stairs are cast in one piece, and show it
	core.Walls = "ConcreteFair";
	r.Room(-400, -400, 400, 400, core);
	r.Room(-400, 400, 0, 800, core);
	RoomLook clay = look;
	clay.Walls = "PaintClay";
	r.Room(-1200, 400, -400, 800, clay);
	LineWindows(r, Way::North, -400, 800, look.Walls);
	LineWindows(r, Way::South, -400, 400, look.Walls);
	OfficeCeiling(r);

	DeskGroup(r, 800, 0, {5, 1, 2, 5}, Rust);
	DeskGroup(r, 220, 0, {0, 3, 1, 4});
	DeskGroup(r, -400, 0, {2, 4, 0, 1});
	DeskGroup(r, -920, 130, {4, 3, 1, 0}, Rust);

	// Tall cupboards across the ends of the aisles, to stand behind.
	r.Stand("Interior/CabinetOffice", 7.5, -332.4, Way::North);
	r.Stand("Interior/CabinetOffice", -582, -332.4, Way::North);
	const Frame books = r.Stand("Interior/BookcaseTall", 489.5, 352.4, Way::South);
	const Frame files = r.Stand("Interior/BookcaseTall", 490.5, 352.4, Way::North);
	for (const double high : {8.2, 46.0, 81.0, 114.0, 145.0, 173.0})
	{
		if (r.Maybe(0.8))
		{
			r.On(books, "Interior/BinderRow", r.Some(-2, 1), 15, high);
		}
		r.On(files, high > 100 && high < 150 ? "Interior/PaperTray" : "Interior/BinderRow", high > 100 && high < 150 ? -14 : 0, high > 100 && high < 150 ? 14 : 15, high);
	}

	// The plan of the week, under a lamp of its own.
	r.Hang("Interior/WhiteboardWall", -268, -393.6, 150, Way::East);
	r.Hang("Interior/PinboardWall", -96, -393.6, 152, Way::East);
	r.Stand("Interior/VendingMachine", -1172, -215, Way::North);

	// Low cabinets along the kitchen's wall, with what nobody files.
	for (int n = 0; n < 4; ++n)
	{
		const Frame low = r.Stand(n == 2 ? "Interior/CabinetFilesOpen" : "Interior/CabinetFiles", 474 + n * 48.5, -392.6, Way::East);
		if (n != 2)
		{
			r.On(low, n == 0 ? "Interior/BinderRow" : n == 1 ? "Interior/PaperTray" : "Interior/PaperStack", n == 0 ? 4 : 0, 26, 132, r.Some(-8, 8));
		}
	}
	r.Hang("Interior/PinboardWall", 730, -393.6, 154, Way::East);
	r.Hang("Interior/WallClockOffice", 200, -393.6, 236, Way::East);
	r.Hang("Props/PictureNortheaster", 170, -393.6, 160, Way::East);
	r.Hang("Interior/SignExitWallLeft", -520, -393.6, 236, Way::East);
	r.Hang("Interior/SwitchDouble", -738, -393.6, 112, Way::East);

	// The other side: what a firm needs beside the way in.
	for (const double x : {742.0, 790.5, 839.0})
	{
		r.Stand("Interior/CabinetFiles", x + 180, 392.6, Way::West);
	}
	r.On(r.At(970, 392.6, 0, Way::West), "Interior/BinderRow", 6, 26, 132.5);
	r.Put("Interior/PaperStack", RoomKit::Turned(r.Floor, {924, 364, 132.5}, 0.4));
	r.Hang("Props/PictureOxbow", 1080, 393.6, 164, Way::West);
	r.Hang("Interior/FireHoseCabinet", 330, 393.6, 128, Way::West);
	r.Hang("Interior/CallPoint", 276, 393.6, 142, Way::West);
	r.Hang("Interior/SignExitWall", 330, 393.6, 236, Way::West);
	r.Stand("Interior/WaterCooler", 206, 376, Way::West);
	r.Put("Interior/WasteBin", 166, 372, Way::West);
	const Frame bench = r.Stand("Interior/LobbyBench", 70, 366, Way::West);
	r.On(bench, "Interior/MagazinesPile", -34, 0, 45, 20);

	r.Put("Props/Plant", 596, 104, Way::East);
	r.Put("Props/Plant", 446, -96, Way::East, 60);
	r.Put("Props/Plant", -216, -92, Way::East, 130);
	r.Put("Props/Plant", RoomKit::Tipped(r.At(-584, 96, 17, Way::South, 30), 90));
	r.OnFloor("Marks/DirtFloor", -600, 110, 90, 80, 20, 0.9);

	for (const double y : {110.0, 290.0, 510.0, 690.0})
	{
		OfficeWindow(r, -1175, y, Way::North, y == 290.0 ? 0.62 : 1.0, 0, y != 110.0);
	}
	OfficeWindow(r, -1175, -290, Way::North, 0.45);
	OfficeWindow(r, 1175, 110, Way::South, 1.0, 7);
	OfficeWindow(r, 1175, 290, Way::South, 0.8);

	// People ran: paper everywhere, more of it towards the exit.
	static constexpr double Papers[][3] = {{520, -210, 20}, {420, -300, 150}, {60, -180, 80}, {-120, -90, 210}, {-300, -240, 40}, {-520, -170, 300}, {-690, -240, 120}, {-700, -330, 10}, {560, 220, 70}, {330, 300, 190}, {-60, 160, 240}, {640, -140, 95}, {-840, -120, 160}};
	for (const auto& at : Papers)
	{
		r.Put("Interior/PapersLoose", at[0], at[1], Way::South, at[2]);
	}
	r.OnFloor("Marks/PaperScraps", 480, -240, 120, 120, 30);
	r.OnFloor("Marks/PaperScraps", -620, -250, 120, 120, 100);
	r.OnFloor("Marks/WearPath", 100, -240, 700, 90, 0, 0.4, 3.5);
	r.OnFloor("Marks/WearPath", 300, 262, 500, 90, 0, 0.4, 2.5);
	r.Put("Interior/ShoeLost", -560, -230, Way::East, 60);
	r.Put("Interior/PhoneDesk", 372, -138, Way::North, 200);
	r.Put("Interior/CableSpill", 372, 120, Way::East, 30);
}

/** Where the ceiling came down and burns: soot, dust, and the desks next to it. The heap itself is in CityLayout.h. */
inline void OfficeBurning(RoomKit& r)
{
	const Vec3 burnt{0.035, 0.03, 0.028}, singed{0.16, 0.125, 0.10};
	CeilingHole(r, 1086, -280, 250, "ConcreteFracture");
	OfficeWindow(r, 1175, -110, Way::South, 0.0, 0, false);
	OfficeWindow(r, 1175, -290, Way::South, 0.5, 24, false, burnt);
	r.OnCeiling("Marks/SootCeiling", 1070, -150, 340, 300);
	r.OnCeiling("Marks/SootSoft", 900, -60, 200, 200, 40, 0.8);
	r.OnWall("Marks/SootFan", 1174.4, -180, 220, Way::South, 200, 230);
	r.OnWall("Marks/SootStreaks", 1174.4, 20, 206, Way::South, 90, 240, 0.8);
	r.OnWall("Marks/SootCorner", 1080, -393.4, 235, Way::East, 180, 190);
	r.OnFloor("Marks/ScorchFloor", 1090, -130, 250, 240);
	r.OnFloor("Marks/AshScatter", 1000, -90, 220, 220, 30);
	r.OnFloor("Marks/DustSpread", 940, -270, 250, 250, 20);
	r.OnFloor("Marks/DustSpread", 760, -230, 220, 200, 120, 0.8);
	r.OnFloor("Marks/DustFootprints", 660, -250, 100, 250, 80);
	r.Put("Interior/PlasterPileLarge", 960, -330, Way::East, 20, {0.62, 0.62, 0.62});
	r.Put("Interior/PlasterChunks", 930, -230, Way::East, 70, {0.7, 0.7, 0.7});
	r.Put("Interior/PlasterChunks", 1010, -120, Way::East, 160, singed);
	r.Put("Interior/PlasterPileSmall", 985, -205, Way::East, 0, {0.6, 0.6, 0.6});
	r.Put("Interior/CableBundle", RoomKit::Turned(r.Floor, {1010, -300, RoomKit::StoreyTop}, 0.4));
	r.Put("Interior/CableBundle", RoomKit::Turned(r.Floor, {1120, -200, RoomKit::StoreyTop}, 2.0));
	r.Below("Interior/LightTubeHanging", 960, -200 + 120, RoomKit::StoreyTop - RoomKit::Sheet, 70);
	r.Put("Interior/ChairOffice", RoomKit::Tipped(r.At(1040, -40, 26, Way::North, 40), 90), burnt);
	r.Put("Interior/PapersLoose", 1000, 20, Way::East, 40, singed);
	r.Put("Interior/PapersLoose", 1060, 60, Way::East, 140, singed);
	r.Put("Interior/MonitorCracked", RoomKit::Tipped(r.At(700, -128, 6, Way::West, 24), 90));
}

/** Beside the desks a long table for whoever has to talk, and a corner to sit down in. */
inline void OfficeLounge(RoomKit& r)
{
	const Frame table = r.Stand("Interior/TableMeeting", -306, 592, Way::East);
	r.On(table, "Interior/LaptopOpen", -84, 26, 75, 186);
	r.On(table, "Interior/LaptopOpen", 40, -30, 75, 8);
	r.On(table, "Interior/PapersLoose", -20, 8, 75, 30);
	r.On(table, "Interior/PaperStack", 96, 14, 75, 20);
	r.On(table, "Interior/PizzaBox", 0, -8, 75, 14);
	r.On(table, "Interior/MugA", -50, -20, 75, 200);
	r.On(table, "Interior/MugB", 74, -32, 75, 60);
	r.On(table, "Interior/GlassWater", -62, 4, 75);
	r.On(table, "Interior/NotebookPen", 58, 34, 75, 170);
	Pendant(r, "Interior/PendantMetal", -376, 592, 172);
	Pendant(r, "Interior/PendantMetal", -236, 592, 172);
	static constexpr double Seats[][3] = {{-92, 92, 186}, {-10, 104, 160}, {88, 90, 176}, {44, -94, -8}, {-70, -108, 24}};
	for (const auto& seat : Seats)
	{
		r.Stand("Interior/ChairMeeting", RoomKit::Turned(table, {seat[0], seat[1], 0}, seat[2] * DegToRad));
	}
	r.Put("Interior/ChairMeeting", RoomKit::Tipped(r.At(-108, 520, 25, Way::South, 50), 90));
	r.Hang("Interior/WhiteboardWall", -300, 793.6, 150, Way::West);
	r.Stand("Interior/Flipchart", -92, 708, Way::West, 34);
	r.Hang("Interior/PinboardWall", -6.4, 610, 152, Way::South);
	r.Hang("Props/PictureChrysanthemums", -6.4, 480, 164, Way::South);
	r.Put("Interior/PapersLoose", -150, 660, Way::South, 80);
	r.Put("Interior/PapersLoose", -430, 480, Way::South, 200);
	r.OnFloor("Marks/WearPath", -520, 500, 300, 90, 90, 0.4, 1.5);

	// Low shelves divide the two.
	for (const double y : {742.0, 640.0})
	{
		const Frame low = r.Stand("Interior/BookcaseLow", -560, y, Way::North);
		for (const double high : {8.0, 46.0})
		{
			for (const double x : {-26.0, 12.0})
			{
				const double off = r.Some(-3, 6);
				r.On(low, r.Maybe(0.5) ? "Interior/BooksRowB" : "Interior/BooksRowA", x + off, 25, high);
			}
		}
	}
	r.Put("Props/Plant", RoomKit::Turned(r.Floor, {-576, 760, 85.5}, 0.5), {1, 1, 1}, {0.7, 0.7, 0.62});
	r.Put("Interior/MagazinesPile", RoomKit::Turned(r.Floor, {-574, 650, 85.5}, 0.9));

	r.Put("Interior/RugModern", -986, 606, Way::North, 2);
	const Frame sofa = r.Stand("Interior/SofaGrey", -1148, 604, Way::North);
	r.On(sofa, "Interior/CushionA", -70, 34, 42, 10);
	r.On(sofa, "Interior/CushionPattern", 66, 32, 42, -14);
	const Frame low = r.Stand("Interior/CoffeeTableWood", -1000, 604, Way::North);
	r.On(low, "Interior/MagazinesPile", -30, 4, 35.4, 20);
	r.On(low, "Interior/MugB", 18, -10, 35.4, 40);
	r.On(low, "Interior/BottlesBeer", 34, 6, 35.4, 70);
	r.Stand("Interior/ArmchairCosy", -986, 732, Way::West, -18);
	r.Stand("Interior/LampFloor", -1120, 752, Way::North, 30);
	r.Put("Props/Plant", -1126, 446, Way::North);
	r.Hang("Props/PictureVenice", -1040, 793.6, 166, Way::West);
	r.Hang("Props/PictureSunflowers", -690, 793.6, 170, Way::West);
	r.Hang("Interior/SignExitWall", -760, 793.6, 236, Way::West);
	r.DoorLeaf("Interior/DoorOffice", -850, 800, Way::East, false, 172, 130);
}

/** Coats, a counter, and the wall of oak that visitors see first. */
inline void OfficeLanding(RoomKit& r)
{
	RoomLook look = OfficeLook();
	look.Floor = "FloorTerrazzo";
	look.Ceiling = "CeilingWhite";
	r.Room(400, 430, 1200, 800, look);
	look.Walls = "PanelOak";
	r.Room(400, 400, 1200, 430, look);
	LineWindows(r, Way::South, 400, 800, "PaintOffice");
	OfficeWindow(r, 1175, 510, Way::South, 0.7);
	OfficeWindow(r, 1175, 690, Way::South, 1.0);

	const Frame desk = r.Stand("Interior/ReceptionDesk", 900, 534, Way::East);
	r.On(desk, "Interior/MonitorOn", 40, -26, 74, 180);
	r.On(desk, "Interior/PhoneDesk", -26, -20, 74, 186);
	r.On(desk, "Interior/PapersLoose", -80, -22, 74, 20);
	r.On(desk, "Interior/MailPile", -110, 30, 110, 12);
	r.On(desk, "Interior/MenuCard", 110, 28, 110, -14);
	r.Stand("Interior/ChairOfficeC", 930, 444, Way::East, 24);
	r.Hang("Props/PictureCypresses", 1000, 406.6, 170, Way::East);
	r.Hang("Props/PictureRouen", 1080, 406.6, 170, Way::East);
	r.Hang("Interior/WallClockOffice", 900, 406.6, 226, Way::East);
	r.Hang("Interior/SwitchDouble", 706, 406.6, 112, Way::East);
	r.CeilingLamp("Interior/LightLinear", 700, 600, false, 0, 140, 28, RoomKit::StoreyTop - RoomKit::Sheet, 46);
	r.Below("Interior/LightLinearOff", 940, 600);
	r.Below("Interior/SmokeDetector", 820, 660);

	// The coats of a whole department.
	for (int n = 0; n < 4; ++n)
	{
		const Frame hooks = r.At(926 + n * 66.0, 793.4, 172, Way::West);
		r.Put("Interior/WallHooks", RoomKit::Turned(hooks, {0, 0.4, 0}, 0));
		static constexpr const char* Coats[] = {"Interior/CoatHook", "Interior/CoatHookB", "Interior/ScarfHook", "Interior/CoatHook"};
		static constexpr double Tones[][3] = {{1, 1, 1}, {0.5, 0.52, 0.6}, {1, 1, 1}, {0.62, 0.45, 0.34}};
		r.On(hooks, Coats[n], n * 5.0 - 14, 5, 0, 0, {Tones[n][0], Tones[n][1], Tones[n][2]});
		if (n % 2 == 1)
		{
			r.On(hooks, "Interior/CoatHook", 20, 5, 0, 0, {0.34, 0.36, 0.38});
		}
	}
	r.Stand("Interior/BenchHall", 1040, 792, Way::West);
	r.Put("Interior/BootsWinter", 1130, 770, Way::West, 20);
	r.Put("Interior/CoatStand", 1140, 640, Way::South);
	r.Hang("Interior/DirectoryBoard", 660, 793.4, 156, Way::West);
	r.Hang("Interior/SignExitWall", 520, 793.4, 236, Way::West);
	r.Hang("Interior/CallPoint", 450, 793.4, 142, Way::West);
	r.Hang("Interior/Extinguisher", 480, 793.4, 92, Way::West);
	r.Put("Props/Plant", 444, 446, Way::East);
	r.Put("Interior/PapersLoose", 640, 520, Way::East, 40);
	r.Put("Interior/PapersLoose", 760, 690, Way::East, 170);
	r.OnFloor("Marks/DustSpread", 520, 700, 200, 200, 20, 0.8);
	r.OnFloor("Marks/WearPath", 600, 520, 220, 90, 90, 0.4);
	r.DoorLeaf("Interior/DoorOffice", 600, 400, Way::West, false, 172, 130);
}

/** Steel frames around a wall of glass that runs along y, and round the opening in it. */
inline void GlassFrame(RoomKit& r, double x, double y0, double y1, double door, double wide)
{
	const char* steel = "PaintCharcoal";
	const double left = door - wide * 0.5, right = door + wide * 0.5, top = RoomKit::StoreyTop - RoomKit::Sheet;
	const auto post = [&](double y) { r.Board(steel, {x - 6.4, y - 2.2, RoomKit::Ground}, {x + 6.4, y + 2.2, top}); };
	for (const double y : {y0 + 2.4, left, right, y1 - 2.4})
	{
		post(y);
	}
	for (double y = right + 92.0; y < y1 - 40.0; y += 92.0)
	{
		post(y);
	}
	for (double y = left - 92.0; y > y0 + 40.0; y -= 92.0)
	{
		post(y);
	}
	const double rails[][4] = {{y0, left, RoomKit::Ground, 7.0}, {right, y1, RoomKit::Ground, 7.0}, {y0, y1, 213.0, 218.0}, {y0, y1, top - 6.0, top}};
	for (const auto& rail : rails)
	{
		if (rail[1] - rail[0] > 1)
		{
			r.Board(steel, {x - 6.3, rail[0], rail[2]}, {x + 6.3, rail[1], rail[3]});
		}
	}
}

/** Three rooms along the windows: the talk with its last slide, a small one behind glass, and one to read in. */
inline void OfficeMeeting(RoomKit& r)
{
	RoomLook look = OfficeLook();
	look.Floor = "CarpetBeige";
	look.Ceiling = "CeilingPanelsClean";
	r.Room(-350, 800, 250, 1200, look);
	look.Walls = "PaintBlueGrey";
	r.Room(250, 800, 1200, 1200, look);
	RoomLook read = look;
	read.Walls = "PaintSage";
	r.Room(-1200, 800, -350, 1200, read);
	LineWindows(r, Way::West, -1200, -350, read.Walls);
	LineWindows(r, Way::West, -350, 250, "PaintOffice");
	LineWindows(r, Way::West, 250, 1200, look.Walls);
	LineWindows(r, Way::North, 800, 1200, read.Walls);
	LineWindows(r, Way::South, 800, 1200, look.Walls);
	GlassFrame(r, 250, 806, 1175, 895, 110);
	GlassFrame(r, -350, 806, 1175, 1070, 110);
	for (const double x : {-1090.0, -910.0, -690.0, -510.0, -290.0, -110.0, 110.0, 290.0, 510.0, 690.0, 910.0, 1090.0})
	{
		OfficeWindow(r, x, 1175, Way::West, x > 250 ? 1.0 : x > -350 ? 0.55 : x < -800 ? 0.8 : 0.0, x == -110.0 ? -6 : 0);
	}
	OfficeWindow(r, -1175, 910, Way::North, 0.8);
	OfficeWindow(r, -1175, 1090, Way::North, 1.0);
	OfficeWindow(r, 1175, 910, Way::South, 1.0, 0, false);
	OfficeWindow(r, 1175, 1090, Way::South, 1.0, 0, false);

	// The talk.
	const Frame screen = r.Put("Interior/ScreenProjection", r.At(1150, 1000, 176, Way::South));
	for (const double x : {-110.0, 110.0})
	{
		r.Board("BlackPlastic", screen, {x - 0.4, 5, 88}, {x + 0.4, 5.8, RoomKit::StoreyTop - 176 - RoomKit::Sheet});
	}
	r.Put("Interior/ProjectorCeiling", r.At(790, 1000, RoomKit::StoreyTop - RoomKit::Sheet, Way::North));
	for (const double x : {540.0, 821.0})
	{
		const Frame table = r.Stand("Interior/TableMeeting", x, 1050, Way::East);
		const double turn = r.Some(0, 180), papersY = r.Some(-10, 10), papersX = r.Some(-30, 30);
		r.On(table, "Interior/PapersLoose", papersX, papersY, 75, turn);
		r.On(table, "Interior/BottleWater", r.Some(-8, 0), 2, 75);
		r.On(table, "Interior/BottleWater", r.Some(2, 10), 10, 75);
		for (const double side : {-1.0, 1.0})
		{
			for (const double along : {-90.0, 0.0, 88.0})
			{
				const double a = along + r.Some(-8, 8);
				if (r.Maybe(0.6))
				{
					r.On(table, "Interior/NotebookPen", a - 6, side * 40, 75, (side > 0 ? 0 : 180) + r.Some(-14, 14));
				}
				const double cupTurn = r.Some(0, 360), cupY = side * r.Some(30, 40);
				r.On(table, r.Maybe(0.5) ? "Interior/GlassWater" : r.Maybe(0.5) ? "Interior/MugA" : "Interior/MugB", a + 20, cupY, 75, cupTurn);
			}
		}
		r.Below("Interior/LightLinearOff", x, 1050);
	}
	r.On(r.At(821, 1050, RoomKit::Ground, Way::East), "Interior/LaptopOpen", 116, 6, 75, -80);
	// They looked at the screen, then at the windows, and ran.
	static constexpr double Chairs[][3] = {{440, 992, 8}, {548, 986, -14}, {640, 990, 12}, {896, 950, -28}, {464, 1120, 176}, {540, 1121, 188}, {640, 1122, 166}, {742, 1119, 184}, {836, 1121, 174}, {930, 1118, 196}};
	for (size_t n = 0; n < std::size(Chairs); ++n)
	{
		const Frame at = r.At(Chairs[n][0], Chairs[n][1], RoomKit::Ground, Way::East, Chairs[n][2]);
		if (n == 3)
		{
			r.Put("Interior/ChairConference", RoomKit::Tipped(RoomKit::Turned(at, {30, -10, 34}, 0.4), 90));
			continue;
		}
		const Frame chair = r.Stand("Interior/ChairConference", at);
		if (n == 1 || n == 8)
		{
			r.On(chair, "Interior/JacketChair", 0, -30, 88);
		}
	}
	const Frame side = r.Stand("Interior/SideboardWood", 1090, 807.6, Way::East);
	r.On(side, "Interior/KettleElectric", -50, 26, 94, 30);
	r.On(side, "Interior/JarsRow", -10, 24, 94);
	r.On(side, "Interior/PlateStack", 40, 24, 94);
	r.Hang("Props/PictureMatterhorn", 960, 806.4, 170, Way::East);
	r.Hang("Interior/WhiteboardWall", 500, 806.4, 152, Way::East);
	r.Hang("Interior/SwitchDouble", 720, 806.4, 112, Way::East);
	r.Put("Interior/PapersLoose", 760, 890, Way::East, 60);
	r.Put("Interior/PapersLoose", 380, 930, Way::East, 200);
	r.DoorLeaf("Interior/DoorOffice", 800, 800, Way::East, true, 172, 130);

	// The small one: they were still drawing.
	const Frame round = r.Stand("Interior/DiningTableRound", 104, 1082, Way::East, 10);
	r.On(round, "Interior/LaptopOpen", -14, 14, 75, 160);
	r.On(round, "Interior/PapersLoose", 14, -16, 75, 30);
	r.On(round, "Interior/MugA", 34, 12, 75, 60);
	r.Stand("Interior/ChairMeetingB", 22, 1100, Way::North, 14);
	r.Stand("Interior/ChairMeetingB", 186, 1096, Way::South, -20);
	r.Put("Interior/ChairMeetingB", RoomKit::Tipped(r.At(-24, 866, 24, Way::East, 58), 90));
	r.Stand("Interior/Flipchart", -262, 884, Way::East, -40);
	r.Hang("Interior/WhiteboardWall", 110, 806.4, 152, Way::East);
	r.Below("Interior/LightPanel60Off", 110, 1010);
	r.Below("Interior/LightPanel60Off", -190, 1010);

	// To read, and to sleep after lunch.
	for (int n = 0; n < 4; ++n)
	{
		FillBookcase(r, r.Stand("Interior/BookcaseTall", -486 - n * 80.6, 807.6, Way::East), n == 2 ? 0.5 : 0.1);
	}
	r.Put("Interior/BooksStack", -640, 872, Way::East, 40);
	r.Put("Interior/BookOpen", -600, 890, Way::East, 110);
	r.Put("Interior/RugBerber", -970, 1000, Way::East, 90);
	const Frame leather = r.Stand("Interior/SofaLeather", -1146, 1000, Way::North);
	r.On(leather, "Interior/BlanketThrown", -40, 48, 40, 24);
	r.On(leather, "Interior/CushionStriped", 66, 30, 42, 20);
	const Frame small = r.Stand("Interior/CoffeeTableRound", -980, 1010, Way::East);
	r.On(small, "Interior/BookFaceDown", -10, 8, 36, 30);
	r.On(small, "Interior/MugA", 16, -8, 36, 70);
	r.Stand("Interior/LoungeChair", -940, 1112, Way::West, 24);
	r.Stand("Interior/LampArc", -1104, 866, Way::North, 14);
	r.Put("Props/Plant", -396, 1136, Way::West);
	r.Hang("Props/PictureWaterLilies", -1040, 806.4, 162, Way::East);
	r.Hang("Props/PictureIrises", -990, 806.4, 178, Way::East);
	r.Below("Interior/LightPanel60Off", -560, 1000);
	r.Below("Interior/LightPanel60Off", -900, 1000);
}

/** The kitchen. A cake for somebody, one piece gone, and the coffee still hot. */
inline void OfficeKitchen(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintSage";
	look.Floor = "FloorTilesGrey";
	look.Ceiling = "CeilingPanelsClean";
	look.Skirting = "PaintCharcoal";
	r.Room(400, -1200, 1200, -400, look);
	LineWindows(r, Way::East, 400, 1200, "TilesHandmade");
	LineWindows(r, Way::South, -1200, -400, look.Walls);

	static constexpr const char* Units[] = {"Interior/KitchenDrawers60", "Interior/KitchenBase60", "Interior/KitchenBase60", "Interior/KitchenBase60", "Interior/KitchenDrawers60"};
	static constexpr double Places[] = {590, 730, 790, 850, 910};
	for (size_t n = 0; n < std::size(Places); ++n)
	{
		r.Stand(Units[n], Places[n], -1173, Way::East);
	}
	r.Stand("Interior/KitchenSink80", 660, -1173, Way::East);
	r.Stand("Interior/KitchenEnd", 558.8, -1173, Way::East);
	r.Stand("Interior/KitchenEnd", 941.2, -1173, Way::East);
	const Frame top = r.At(750, -1173, 91.4, Way::East);
	r.On(top, "Interior/CoffeeMachineBar", 20, 32, 0, 0);
	r.On(top, "Interior/DishRack", -156, 30, 0, 4);
	r.On(top, "Interior/Toaster", 160, 24, 0, -8);
	r.On(top, "Interior/MilkCarton", 72, 24, 0, 30);
	r.On(top, "Interior/MugA", -38, 40, 0, 20);
	r.On(top, "Interior/MugA", -46, 26, 0, 200);
	r.On(top, "Interior/MugB", 84, 44, 0, 100);
	r.On(top, "Interior/PaperTowel", -118, 20, 0);
	r.OnFloor("Marks/SpillCoffee", 772, -1070, 80, 80, 20, 0.8);
	// Along the wall to the copiers what is taller than a sill.
	r.Stand("Interior/FridgeShut", 406.8, -1046, Way::North);
	r.Stand("Interior/KitchenTall60", 407, -985, Way::North);
	const Frame oven = r.Stand("Interior/KitchenBase60", 407, -924, Way::North);
	r.On(oven, "Interior/Microwave", 0, 34, 91);
	r.Stand("Interior/BinKitchen", 430, -872, Way::North);
	r.Hang("Interior/PinboardWall", 406.4, -780, 152, Way::North);

	// The party.
	const Frame table = r.Stand("Interior/DiningTableWood", 890, -900, Way::East, 6);
	r.On(table, "Interior/CakeBirthday", 4, 2, 75, 30);
	r.On(table, "Interior/PlateStack", 44, 20, 75);
	r.On(table, "Interior/PlateDinner", -40, -22, 75, 20);
	r.On(table, "Interior/PlateDinner", 48, -26, 75, 200);
	r.On(table, "Interior/BottleWine", -34, 14, 75);
	r.On(table, "Interior/BottleWine", -46, 22, 75, 80);
	static constexpr double Glasses[][2] = {{-18, 28}, {22, 30}, {68, 2}, {-66, -6}, {-12, -30}, {26, -28}};
	for (const auto& glass : Glasses)
	{
		r.On(table, "Interior/GlassWine", glass[0], glass[1], 75);
	}
	r.On(table, "Interior/PaperTowel", -72, 20, 75);
	Pendant(r, "Interior/PendantMetal", 846, -905, 168);
	Pendant(r, "Interior/PendantMetal", 934, -895, 168);
	static constexpr double Seats[][3] = {{-52, 74, 188}, {6, 92, 150}, {-30, -78, -10}, {40, -86, 20}, {118, 6, 96}};
	for (const auto& seat : Seats)
	{
		r.Stand("Interior/ChairCanteen", RoomKit::Turned(table, {seat[0], seat[1], 0}, seat[2] * DegToRad));
	}
	r.Put("Interior/ChairCanteen", RoomKit::Tipped(r.At(1010, -780, 24, Way::West, 30), 90));
	r.OnFloor("Marks/Confetti", 880, -800, 180, 180, 20);
	r.OnFloor("Marks/Confetti", 960, -960, 180, 180, 110);
	r.OnFloor("Marks/CrumbsScatter", 890, -900, 200, 170, 40, 0.7);
	r.Put("Interior/PlateDinner", 770, -800, Way::East, 40);

	const Frame other = r.Stand("Interior/DiningTableRound", 610, -900, Way::East, 20);
	r.On(other, "Interior/Newspaper", -10, 6, 75, 30);
	r.On(other, "Interior/FruitBowl", 14, -14, 75);
	r.On(other, "Interior/MugB", 26, 18, 75, 40);
	r.Stand("Interior/ChairCanteen", 612, -814, Way::West, 14);
	r.Stand("Interior/ChairCanteen", 544, -950, Way::East, -50);
	r.Stand("Interior/ChairCanteen", 690, -944, Way::South, 30);

	r.Stand("Interior/VendingMachine", 1172, -560, Way::South);
	r.Stand("Interior/WaterCooler", 1146, -680, Way::South);
	r.Put("Interior/WasteBin", 1140, -470, Way::South);
	r.Put("Props/Plant", 450, -452, Way::East);
	r.Hang("Interior/WallClockOffice", 1040, -406.4, 226, Way::West);
	r.Hang("Props/PictureHarvesters", 740, -406.4, 168, Way::West);
	r.Hang("Props/PictureEjiri", 660, -406.4, 164, Way::West);
	r.Hang("Interior/SwitchDouble", 992, -406.4, 112, Way::West);
	for (const double x : {510.0, 690.0, 910.0, 1090.0})
	{
		OfficeWindow(r, x, -1175, Way::East, x > 1000 ? 1.0 : x > 800 ? 0.4 : 0.6, x == 910.0 ? 5 : 0, x > 1000);
	}
	for (const double y : {-1090.0, -910.0, -690.0, -510.0})
	{
		OfficeWindow(r, 1175, y, Way::South, y < -800 ? 1.0 : 0.0, 0, y < -800);
	}
	r.Below("Interior/LightPanel60Off", 620, -640);
	r.Below("Interior/LightPanel60Off", 980, -640);
	r.Below("Interior/LightPanel60Off", 620, -1000);
	r.Below("Interior/VentCeiling", 800, -640);
	r.Below("Interior/SprinklerHead", 740, -780);
	r.OnFloor("Marks/WearPath", 900, -500, 220, 90, 90, 0.4);
	r.DoorLeaf("Interior/DoorOffice", 900, -400, Way::West, true, 172, 130);
	r.DoorLeaf("Interior/DoorOffice", 400, -600, Way::North, true, 172, 130);
}

/** The copiers, paper by the box, and the letters. A panel of the ceiling lies on the floor. */
inline void OfficeCopies(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintGrey";
	look.Floor = "FloorVinyl";
	look.Ceiling = "CeilingPanelsStained";
	look.Skirting = "PaintCharcoal";
	r.Room(0, -1200, 400, -400, look);
	r.Room(-400, -1200, 0, -800, look);
	LineWindows(r, Way::East, -400, 400, look.Walls);
	for (const double x : {-290.0, -110.0, 110.0, 290.0})
	{
		OfficeWindow(r, x, -1175, Way::East, x == 110.0 ? 0.7 : 1.0, x == -110.0 ? 8 : 0);
	}

	r.Stand("Interior/PrinterFloor", 100, -735, Way::North, 90); // in the middle, to look round
	r.Stand("Interior/PrinterFloor", 46, -540, Way::North);
	r.Put("Interior/PapersLoose", 150, -640, Way::East, 40);
	r.Put("Interior/PapersLoose", 200, -760, Way::East, 160);
	r.Put("Interior/PapersLoose", 70, -640, Way::East, 280);
	r.Put("Interior/PapersLoose", 270, -880, Way::East, 110);
	r.Put("Interior/PaperStack", 196, -690, Way::East, 33);
	r.Put("Interior/PaperStack", 222, -672, Way::East, 118);
	r.Put("Interior/BinderRow", RoomKit::Tipped(r.At(300, -720, 8, Way::East, 50), 90));
	r.Put("Interior/CeilingPanelBroken", 196, -860, Way::East, 20);
	r.OnFloor("Marks/PaperScraps", 220, -760, 180, 160, 20, 0.9);
	r.OnFloor("Marks/DustSpread", 200, -850, 200, 180, 70, 0.8);
	r.Hang("Interior/WhiteboardWall", 6.4, -650, 165, Way::North);
	for (int n = 0; n < 4; ++n)
	{
		const Frame shelf = r.Stand("Interior/BookcaseTall", 392.6, -1108 + n * 80.6, Way::South);
		for (const double high : {8.2, 46.0, 81.0, 114.0, 145.0, 173.0})
		{
			const int what = r.Rng.Index(4);
			if (what == 0)
			{
				r.On(shelf, "Interior/BinderRow", 0, 15, high);
			}
			else if (what < 3)
			{
				r.On(shelf, "Interior/PaperStack", -24, 16, high, r.Some(-6, 6));
				r.On(shelf, "Interior/PaperStack", 4, 16, high, r.Some(-6, 6));
				r.On(shelf, "Interior/PaperStack", 4, 16, high + 6, r.Some(-9, 9));
			}
		}
	}
	r.Stand("Interior/ParcelStack", 60, -1120, Way::East, 10);
	r.Stand("Interior/CabinetFiles", 150, -1172, Way::East);
	r.Stand("Interior/CabinetFiles", 198.5, -1172, Way::East);
	r.On(r.At(174, -1172, 0, Way::East), "Interior/BinderRow", 0, 28, 132.5);

	r.Hang("Interior/Letterboxes", -200, -806.4, 128, Way::West);
	r.Stand("Interior/CabinetFiles", -330, -808, Way::West);
	r.Stand("Interior/CabinetFiles", -281.5, -808, Way::West);
	r.On(r.At(-306, -808, 0, Way::West), "Interior/PaperTray", 4, 26, 132.5, 8);
	r.Stand("Interior/RackShut", -60, -862, Way::West);
	r.Put("Interior/CableSpill", -110, -900, Way::West, 20);
	r.Stand("Interior/ServerTrolley", -330, -1110, Way::East, 12);
	r.Put("Interior/MailPile", -160, -880, Way::West, 30);
	r.Put("Interior/MailPile", -190, -930, Way::West, 130);

	r.CeilingLamp("Interior/LightTube150", 175, -1050, true, 0, 140, 25);
	r.Below("Interior/LightTube150Off", 175, -620);
	r.Below("Interior/LightTube150Off", -200, -985);
	r.Below("Interior/VentCeiling", 260, -780);
	CeilingHole(r, 250, -720, 110);
	r.Put("Interior/CeilingPanelsFallen", 260, -700, Way::East, 24);
	r.OnFloor("Marks/DustSpread", 250, -700, 200, 200, 30, 0.8);
	r.OnCeiling("Marks/StainCeiling", -80, -1010, 160, 150, 30);
	r.OnFloor("Marks/WearPath", 40, -985, 700, 90, 0, 0.45, 3.5);
	r.Hang("Interior/WallClockOffice", 6.4, -640, 226, Way::North);
	r.Hang("Interior/PinboardWall", 6.4, -640, 150, Way::North);
	r.Hang("Interior/SwitchLight", 393.6, -690, 112, Way::South);
	r.OnWall("Marks/ScuffsA", 393.4, -470, 40, Way::South, 120, 60, 0.7);
}

/** The manager's room. Walnut, leather, two lamps that burn. The door beside the shelf leads to the other stairs. */
inline void OfficeManager(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PanelWalnut";
	look.Floor = "FloorHerringbone";
	look.Ceiling = "CeilingWhite";
	look.Skirting = "PanelWalnut";
	r.Room(-1200, -1200, -400, -400, look);
	LineWindows(r, Way::East, -1200, -400, look.Walls);
	LineWindows(r, Way::North, -1200, -400, look.Walls);
	const Vec3 cloth{0.42, 0.40, 0.36};
	for (const double x : {-1090.0, -910.0, -690.0, -510.0})
	{
		DressWindow(r, {x, -1175, Way::East}, {"Interior/CurtainOpen", nullptr, cloth, true, "PanelWalnut"});
	}
	for (const double y : {-1090.0, -910.0, -690.0, -510.0})
	{
		DressWindow(r, {-1175, y, Way::North}, {"Interior/CurtainOpen", nullptr, cloth, y > -1000, "PanelWalnut"});
	}

	r.Put("Interior/RugPersian", -880, -880, Way::East, 45);
	const Frame desk = r.Stand("Interior/DeskExecutive", -950, -960, Way::South, 45);
	r.On(desk, "Interior/LampDesk", -78, -14, 76, 30);
	r.On(desk, "Interior/MonitorOff", 44, -12, 76, -24);
	r.On(desk, "Interior/Keyboard", 30, 22, 76, -10);
	r.On(desk, "Interior/PhoneDesk", -46, -18, 76, 12);
	r.On(desk, "Interior/NotebookPen", -14, 20, 76, 8);
	r.On(desk, "Interior/PapersLoose", 4, -14, 76, 40);
	r.On(desk, "Interior/GlassShort", -56, 14, 76);
	const Frame seat = r.Stand("Interior/LobbyChairB", RoomKit::Turned(desk, {34, 92, 0}, Pi + 0.7));
	r.On(seat, "Interior/JacketChair", 0, -28, 88);
	r.Stand("Interior/ArmchairLeather", RoomKit::Turned(desk, {-48, -116, 0}, 0.25));
	r.Stand("Interior/ArmchairLeather", RoomKit::Turned(desk, {66, -112, 0}, -0.3));

	const Frame bar = r.Stand("Interior/SideboardWood", -1140, -640, Way::North);
	r.On(bar, "Interior/BottlesRow", -30, 20, 94);
	r.On(bar, "Interior/IceBucket", 22, 26, 94);
	r.On(bar, "Interior/GlassShort", 44, 28, 94);
	r.On(bar, "Interior/GlassShort", 54, 18, 94);
	r.Stand("Interior/SofaLeather", -920, -408, Way::West);
	const Frame low = r.Stand("Interior/CoffeeTableWood", -920, -560, Way::West);
	r.On(low, "Interior/MagazinesPile", -28, 0, 35.4, 14);
	r.On(low, "Interior/GlassShort", 14, 8, 35.4);
	r.On(low, "Interior/BottleWater", 30, -6, 35.4);
	r.Stand("Interior/LampFloor", -1076, -478, Way::West, -20);
	FillBookcase(r, r.Stand("Interior/BookcaseTall", -408, -728, Way::South), 0.1);
	FillBookcase(r, r.Stand("Interior/BookcaseTall", -408, -1106, Way::South), 0.3);
	r.Hang("Props/PictureMatterhorn", -920, -406.4, 176, Way::West);
	r.Hang("Props/PictureCypresses", -800, -406.4, 170, Way::West);
	r.Hang("Interior/LampWall", -500, -406.4, 184, Way::West);
	r.Hang("Interior/SwitchDouble", -566, -406.4, 112, Way::West);
	r.Hang("Interior/SignExitWallLeft", -406.4, -500, 236, Way::South);
	r.Put("Props/Plant", -450, -1130, Way::East);
	r.Put("Interior/PapersLoose", -640, -700, Way::East, 60);
	r.Put("Interior/PapersLoose", -560, -860, Way::East, 200);
	r.Put("Interior/BooksStack", -470, -800, Way::East, 30);
	r.Below("Interior/CeilingLampFlatOff", -760, -780);
	r.OnFloor("Marks/WearPath", -610, -560, 240, 90, 80, 0.4);
	r.OnFloor("Marks/DustSpread", -520, -960, 200, 200, 0, 0.7);
	ShakenWall(r, -560, -1174, Way::East, 160, false);
	r.DoorLeaf("Interior/DoorOffice", -650, -400, Way::West, true, 100, 130);
	r.DoorLeaf("Interior/DoorOffice", -400, -985, Way::South, true, 172, 130);
}

/** Everything on the storey of the office. */
inline void FurnishOffice(RoomKit& r)
{
	OfficeFloor(r);
	OfficeBurning(r);
	OfficeLounge(r);
	OfficeLanding(r);
	OfficeMeeting(r);
	OfficeKitchen(r);
	OfficeCopies(r);
	OfficeManager(r);
	r.DoorFrames(-1200, -1200, 1200, 1200, "Interior/DoorFrameSteel", "PaintCharcoal");
}
}
