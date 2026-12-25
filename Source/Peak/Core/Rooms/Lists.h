// Storey 26, one below the flat: the builders had stripped it, and somebody used it to sort people. Between the stairs and the hall
// stand only the studs of a wall, so the first thing one sees through them is a floodlight on twenty-four folding chairs. They stand
// in rows that were measured out, each with a number on the floor before it and a tray on its seat with what was in somebody's
// pockets. One lies on its side. Everybody is gone, the lamps still burn, and in a crate somewhere telephones ring.
#pragma once

#include "Common.h"

namespace PeakCore::Rooms
{
/** Plasterboard with filled joints, bare concrete, a cement floor with dust on it, and a gap below the boards instead of a skirting. */
inline RoomLook SiteLook()
{
	RoomLook look;
	look.Walls = "GypsumTaped";
	look.Bare = "ConcreteFair";
	look.Floor = "FloorScreed";
	look.Ceiling = "CeilingConcrete";
	look.Skirting = "BlackPlastic";
	look.SkirtingHigh = 1.4;
	return look;
}

/** Two lamps on a stand as builders have them, turned down by so many degrees. */
inline Frame FloodStand(RoomKit& r, double x, double y, Way way, double turnDeg = 0.0, double down = 12.0)
{
	const Frame stand = r.Stand("Interior/FloodLightStand", x, y, way, turnDeg);
	r.Beam(RoomKit::Tipped(RoomKit::Turned(stand, {-5, 31, 157}, 0), -down), 60, 25.4, true); // halogen: yellow, and none of them fails
	return stand;
}

/** Two lamps on the floor, which throw everything before them up the walls. */
inline Frame FloodFloor(RoomKit& r, double x, double y, Way way, double turnDeg = 0.0, double up = 14.0)
{
	const Frame lamp = r.Stand("Interior/FloodLightFloor", x, y, way, turnDeg);
	r.Beam(RoomKit::Tipped(RoomKit::Turned(lamp, {0, 12, 22}, 0), up), 60, 25.4, true);
	return lamp;
}

/** The folding table of the older rooms with its legs. Its top is at 74. */
inline Frame FoldingTable(RoomKit& r, double x, double y, Way way, double turnDeg = 0.0)
{
	std::vector<ModelBox> boxes{{Surface::White, {-75, -30, 71}, {75, 30, 74}}};
	for (const double side : {-67.5, 67.5})
	{
		boxes.push_back({Surface::Steel, {side - 1.5, -26, 0}, {side + 1.5, -22.5, 71}});
		boxes.push_back({Surface::Steel, {side - 1.5, 22.5, 0}, {side + 1.5, 26, 71}});
	}
	return r.Stand("Props/FoldingTable", r.At(x, y, RoomKit::Ground, way, turnDeg), boxes);
}

/** The number that somebody sprayed on the floor in front of a chair. */
inline void ChairNumber(RoomKit& r, double x, double y, int number) { r.Figures(number, x, y + 43, Way::East, 15, {0.95, 0.9, 0.82}, 0.92); }

/** A chair of the sorted ones, and what lies on its seat. */
inline void NumberedChair(RoomKit& r, double x, double y, int number, const char* tray, double turnDeg = 0.0)
{
	static const Vec3 Ink{0.06, 0.06, 0.065};
	// One draw at a time: in the arguments of one call every compiler takes them in its own order.
	const double left = r.Some(-0.6, 0.6), near = r.Some(-0.6, 0.6), turned = r.Some(-1.2, 1.2);
	const Frame chair = r.Stand("Interior/ChairFolding", x + left, y + near, Way::East, turnDeg + turned);
	if (tray)
	{
		const double aside = r.Some(-0.8, 0.8), askew = r.Some(-2.5, 2.5);
		const Frame things = r.On(chair, tray, aside, 1.5, 46.2, askew);
		// The card stands at the left of the tray's front, leaning back.
		const Frame card = RoomKit::Tipped(RoomKit::Turned(things, {-10.4, 10.26, 0.5}, 0), 17);
		r.Figures(number, {card.ToWorld({0, 0.05, 3.3}), card.X, card.Y, card.Z}, 4.0, Ink);
	}
}

/** One that went over when somebody jumped up. It lies on its back and points where the turn says, and its tray lies beside it. */
inline void FallenChair(RoomKit& r, double x, double y, double turnDeg, const char* tray, double trayX, double trayY)
{
	r.Put("Interior/ChairFolding", RoomKit::Tipped(r.At(x, y, 20.5, Way::East, turnDeg), 90));
	r.Put(tray, RoomKit::Tipped(r.At(trayX, trayY, 14, Way::South, turnDeg * 0.5 + 20), 160)); // upside down over what was in it
}

/** What hangs below the slab while a storey is being rebuilt: the new duct as far as they got, cable trays, water for the fire. */
inline void SiteCeiling(RoomKit& r)
{
	constexpr double High = RoomKit::StoreyTop - RoomKit::Sheet - 30.0; // their rods are 30 long
	for (double x = 110.0; x <= 910.0; x += 200.0)
	{
		r.Put("Interior/DuctStraight", r.At(x, -150, High, Way::East));
	}
	for (double x = 110.0; x <= 1110.0; x += 200.0)
	{
		r.Put("Interior/PipeSprinkler", r.At(x, 60, High, Way::East));
		r.Put("Interior/CableTray", r.At(std::min(x, 1070.0), 250, High, Way::East));
		if (x > 400)
		{
			r.Put("Interior/PipeSprinkler", r.At(x, 640, High, Way::East));
			r.Put("Interior/CableTray", r.At(std::min(x, 1070.0), -1040, High, Way::East));
			r.Put("Interior/DuctStraight", r.At(std::min(x, 1070.0), -620, High, Way::East));
		}
		r.Put("Interior/CableTray", r.At(std::min(x, 1070.0), 1120, High, Way::East));
	}
}

/** Where the player comes down the stairs. Stacks of board, a ladder and doors that wait for their frames, and an arrow on the floor. */
inline void SiteLanding(RoomKit& r)
{
	// The wall that is not there yet: two pieces of bare studs, and one with the first boards on the far side.
	r.Stand("Interior/StudSingle", 662, 400, Way::East);
	r.Stand("Interior/StudWall", 757, 400, Way::East);
	r.Stand("Interior/StudWall", 937, 400, Way::East);
	r.Stand("Interior/StudWallHalf", r.At(1088.5, 400, 0, Way::East), {1, 1, 1}, {0.683, 1, 1});

	r.OnFloor("Marks/SprayArrow", 545, 505, 120, 60, -90, 0.9, 1.0, {1.0, 0.42, 0.10});
	r.OnWall("Marks/SprayTallyFive", 662, 794, 150, Way::West, 48, 48, 0.9, 1.0, {0.85, 0.16, 0.08});
	r.OnWall("Marks/SprayTallyThree", 706, 794, 149, Way::West, 40, 48, 0.9, 1.0, {0.85, 0.16, 0.08});
	const Frame wall = r.At(500, 794 - RoomKit::Sheet, 188, Way::West);
	r.Figures(26, wall, 58, {0.09, 0.11, 0.14}, 0.95);

	r.Stand("Interior/GypsumStack", 1086, 545, Way::South);
	r.Stand("Interior/GypsumLeaning", 780, 794 - RoomKit::Sheet, Way::West, 0);
	for (int n = 0; n < 3; ++n)
	{
		r.Put("Interior/DoorPanelWhite", RoomKit::Tipped(r.At(918 - n * 2.0, 794 - 31 - n * 5.0, RoomKit::Ground, Way::West, 0), 6.0));
	}
	r.Stand("Interior/LadderAluminium", RoomKit::Tipped(r.At(1140, 700, RoomKit::Ground, Way::South, 0), 9.0));
	r.Stand("Interior/BucketsShut", 1112, 452, Way::South, 20);
	r.Put("Interior/BucketFiller", 968, 690, Way::West, 30);
	r.Put("Interior/BroomPlastic", RoomKit::Tipped(r.At(842, 768, RoomKit::Ground, Way::West), 0));
	r.Hang("Interior/HelmetsHung", 590, 794, 176, Way::West);
	r.Put("Interior/CableReel", 706, 444, Way::East, 24);
	r.Put("Interior/CableOrange", 700, 330, Way::East, 70);
	r.Put("Interior/TrowelSteel", 1060, 500, Way::South, 60);

	Pendant(r, "Interior/PendantBulb", 1010, 640, 205);
	r.OnFloor("Marks/DustFootprints", 545, 610, 100, 250, 4, 0.8);
	r.OnFloor("Marks/DustSpread", 1010, 500, 230, 200, 40, 0.8);
	r.OnFloor("Marks/DirtFloor", 640, 600, 260, 200, 10, 0.8);
	r.OnFloor("Marks/CrumbsScatter", 900, 730, 150, 110, 70, 0.8);
	r.OnWall("Marks/ScuffsA", 830, 794, 60, Way::West, 120, 80, 0.7);
}

/** The hall: a table for those who asked the questions, and everybody else opposite it with the lamp in their eyes. */
inline void SortingHall(RoomKit& r)
{
	const Frame table = FoldingTable(r, 600, 215, Way::East);
	r.On(table, "Interior/ListSheets", 4, 9, 74.1, 180);
	r.On(table, "Interior/RadioSet", -50, -10, 74.1, 168);
	r.On(table, "Interior/ClipboardNames", -26, -15, 74.1, 172);
	r.On(table, "Interior/Megaphone", 62, 16, 74.1, 205);
	r.Stand("Interior/ChairFolding", 562, 291, Way::West, 3);
	r.Stand("Interior/ChairFolding", 660, 306, Way::West, -32);

	// Three and three with a way between them, four rows. In the right half nobody has sat yet.
	static constexpr const char* Trays[] = {"Interior/TrayMan", "Interior/TrayWoman", "Interior/TrayOld", "Interior/TrayWoman", "Interior/TrayMan", "Interior/TrayChild", "Interior/TrayOld", "Interior/TrayMan"};
	static constexpr double Columns[] = {560, 650, 740, 900, 990, 1080};
	int number = 0;
	for (int row = 0; row < 4; ++row)
	{
		for (const double x : Columns)
		{
			++number;
			const double y = -12 - row * 85.0;
			ChairNumber(r, x, y, number);
			const char* tray = number == 10 || number == 24 ? nullptr : Trays[(number * 5 + row) % 8];
			switch (number) // not all of them sat still
			{
			case 5: NumberedChair(r, x + 6, y + 9, number, tray, -27); break;
			case 6: FallenChair(r, x + 4, y + 2, 163, tray, x - 48, y + 74); break;
			case 8: FallenChair(r, x + 3, y + 12, 9, tray, x + 45, y - 34); break;
			case 13: r.Put("Interior/ChairFolding", RoomKit::Leaning(r.At(x - 14, y - 10, 22.5, Way::East, -8), 90)); break;
			case 14: NumberedChair(r, x + 17, y - 18, number, tray, 24); break;
			case 17: FallenChair(r, 846, -292, 118, tray, 930, -214); break; // this one got as far as the aisle
			case 20: NumberedChair(r, x - 5, y - 7, number, tray, 17); break;
			default: NumberedChair(r, x, y, number, tray); break;
			}
		}
	}
	r.Put("Interior/ShoeLost", 812, -232, Way::East, 40);
	r.OnFloor("Marks/DragMarks", 905, -330, 74, 210, -62, 0.9);
	r.Put("Interior/JacketChair", RoomKit::Turned(r.At(740, -97, 0, Way::East), {0, -19, 83}, 0));
	r.Put("Interior/HatA", 700, -308, Way::East, 60);

	// The lamps stand far enough back for the backs of the chairs to fall as shadows on the floor and on the wall behind the last row.
	FloodStand(r, 812, 128, Way::West, -4, 15);
	FloodStand(r, 1040, 344, Way::West, 24, 13);
	r.Put("Interior/CableOrange", 850, 230, Way::East, 10);

	r.Stand("Interior/CrateGreen", 886, 356, Way::West, 3);
	r.Stand("Interior/CrateGreen", r.At(884, 358, RoomKit::Ground + 30.2, Way::West, -4), {0.92, 0.95, 0.9});
	r.Put("Interior/MedicalBox", r.At(888, 356, RoomKit::Ground + 60.6, Way::West, 10));
	r.Stand("Interior/CratePlastic", 1134, 262, Way::South, -4);
	r.Put("Interior/CratePlasticOpen", 1136, 206, Way::South, 7);

	// The line to stand on, and a cross for whoever is asked.
	r.OnFloor("Marks/SprayLine", 600, 142, 190, 13, 0, 0.9, 0.95, {1.0, 0.42, 0.10});
	r.OnFloor("Marks/SprayCross", 600, 96, 46, 46, 8, 0.9, 1.0, {1.0, 0.42, 0.10});
	r.OnFloor("Marks/DirtFloor", 620, 60, 300, 260, 0, 0.9);
	r.OnFloor("Marks/DustFootprints", 480, 60, 100, 250, 0, 0.8);
	r.OnFloor("Marks/DustSpread", 1080, 330, 240, 170, 20, 0.8);
	r.OnFloor("Marks/DustStrip", 700, -366, 400, 56, 0, 0.8, 2.0);
	r.OnFloor("Marks/ScuffsA", 850, -140, 200, 160, 30, 0.6);

	for (const double y : {-290.0, -110.0, 110.0, 290.0})
	{
		DressWindow(r, {1175, y, Way::South}, {nullptr, nullptr, {1, 1, 1}, false, "ConcreteFair"});
	}
}

/** Behind the studs on the left, where hardly any light gets: what they had taken from people, in rows as well. */
inline void TakenThings(RoomKit& r)
{
	// Studs, the far half of them with boards.
	r.Stand("Interior/StudWallHalf", 400, -285, Way::North);
	r.Stand("Interior/StudWall", 400, -105, Way::North);
	r.Stand("Interior/StudSingle", 400, -10, Way::North);

	const Frame table = FoldingTable(r, 104, 236, Way::North, 0);
	r.On(table, "Interior/PhonesCrate", -34, 2, 74.1, 6);
	r.On(table, "Interior/TrayOld", 14, -6, 74.1, -3);
	r.On(table, "Interior/TrayWoman", 54, -5, 74.1, 2);
	r.On(table, "Interior/PaperStack", 34, 22, 74.1, 90);

	// Shoes in pairs, and behind them bags and cases, all of them an arm's length apart.
	static constexpr const char* Shoes[] = {"Interior/ShoesMen", "Interior/ShoesWomen", "Interior/ShoesSport", "Interior/ShoesChild", "Interior/ShoesMen", "Interior/BootsWinter", "Interior/ShoesWomen", "Interior/ShoesSport", "Interior/ShoesMen"};
	int n = 0;
	for (double y = 100; y > -330; y -= 52, ++n)
	{
		r.Put(Shoes[n % 9], 122, y, Way::North, r.Some(-3, 3));
		r.Figures(n + 1, 154, y, Way::North, 12, {0.95, 0.9, 0.82}, 0.85);
	}
	static const Vec3 Cases[] = {{0.55, 0.62, 0.72}, {0.75, 0.32, 0.28}, {0.35, 0.36, 0.38}, {0.72, 0.68, 0.55}, {0.30, 0.42, 0.36}};
	for (int k = 0; k < 5; ++k)
	{
		r.Stand("Props/Suitcase", r.At(36, 60 - k * 78.0, RoomKit::Ground, Way::North, r.Some(-2, 2)), {{Surface::Fabric, {-24, -11, 4}, {24, 11, 58}}}, Cases[k]);
	}
	r.Put("Interior/CoatStand", 52, -346, Way::North, 0);
	r.Put("Interior/JacketChair", r.At(52, -346, 158, Way::North, 20));
	r.Put("Interior/ScarfHook", r.At(66, -346, 160, Way::North, 90));
	r.Stand("Interior/CratePlastic", 340, 356, Way::West, 2);
	r.Put("Interior/BlanketFolded", r.At(340, 356, RoomKit::Ground + 25.5, Way::West, 4));
	r.Stand("Interior/CrateArmy", 300, -356, Way::East, 0);
	r.Put("Interior/BlanketFolded", r.At(280, -354, RoomKit::Ground + 46.6, Way::East, 3), {0.8, 0.8, 0.86});
	r.Put("Interior/BlanketFolded", r.At(326, -356, RoomKit::Ground + 46.6, Way::East, -5), {0.9, 0.84, 0.8});

	r.OnFloor("Marks/SprayLine", 176, -110, 460, 12, 90, 0.8, 2.3, {1.0, 0.42, 0.10});
	r.OnFloor("Marks/DirtFloor", 250, 60, 280, 280, 30, 0.9);
	r.OnFloor("Marks/DustStrip", 34, -100, 560, 56, 90, 0.7, 2.8);
}

/** The side with the windows: stretchers in a row, blankets on some, and a wheelchair that is turned to the wall. */
inline void StretcherRow(RoomKit& r)
{
	for (int n = 0; n < 5; ++n)
	{
		const double x = 130 + n * 112.0;
		r.Stand("Interior/Stretcher", x, 936, Way::East, n == 3 ? 5.0 : r.Some(-0.6, 0.6));
		r.OnFloor(n < 2 ? "Marks/SprayCross" : "Marks/SprayTallyThree", x, 1070, 34, n < 2 ? 34 : 40, 180, 0.9, 1.0, n < 2 ? Vec3{0.85, 0.16, 0.08} : Vec3{0.95, 0.9, 0.82});
	}
	r.Put("Interior/BlanketThrown", r.At(354, 930, RoomKit::Ground + 19, Way::East, 20), {0.62, 0.66, 0.74});
	r.Put("Interior/BlanketFolded", r.At(242, 985, RoomKit::Ground + 19.5, Way::East, 2));
	r.Put("Interior/BlanketFolded", r.At(130, 985, RoomKit::Ground + 19.5, Way::East, -2), {0.85, 0.85, 0.9});
	r.Stand("Interior/Wheelchair", 742, 900, Way::West, 16);
	r.Stand("Interior/CrateGreenOpen", 1122, 1096, Way::South, 4);
	r.Put("Interior/MedicalBox", r.At(1120, 906, RoomKit::Ground, Way::South, 12));
	r.Put("Interior/MedicalBox", r.At(1122, 908, RoomKit::Ground + 9.9, Way::South, 4));
	r.Put("Interior/JerrycanGreen", 1146, 1010, Way::South, -8);
	r.Put("Interior/ClipboardNames", r.At(690, 1150, 93, Way::West, 14));
	FloodFloor(r, 62, 1120, Way::North, 7, 6);
	r.Put("Interior/CableOrange", 180, 1140, Way::West, 0);
	r.OnFloor("Marks/DustFootprints", 760, 1080, 100, 250, 84, 0.8);
	r.OnFloor("Marks/DirtFloor", 960, 1000, 260, 260, 60, 0.9);
	r.OnFloor("Marks/DustSpread", 480, 1130, 240, 120, 10, 0.7);
	for (const double x : {110.0, 290.0, 510.0, 690.0, 910.0, 1090.0})
	{
		DressWindow(r, {x, 1175, Way::West}, {nullptr, nullptr, {1, 1, 1}, false, "ConcreteFair"});
	}
	for (const double y : {910.0, 1090.0})
	{
		DressWindow(r, {1175, y, Way::South}, {nullptr, nullptr, {1, 1, 1}, false, "ConcreteFair"});
	}
	for (const double y : {510.0, 690.0})
	{
		DressWindow(r, {1175, y, Way::South}, {nullptr, nullptr, {1, 1, 1}, false, "ConcreteFair"});
	}
}

/** What the builders had to clear out of the hall. The generator that feeds the lamps stands here too. */
inline void BuildersStore(RoomKit& r)
{
	r.Stand("Interior/ScaffoldTower", 800, -800, Way::East, 6);
	r.Put("Interior/BucketFiller", r.At(760, -792, RoomKit::Ground + 150.6, Way::East, 40));
	r.Put("Interior/DrillYellow", r.At(830, -806, RoomKit::Ground + 150.6, Way::East, 70));
	r.Stand("Interior/GypsumStack", 556, -474, Way::East, 1.5);
	r.Stand("Interior/InsulationRolls", 1050, -1098, Way::East, 4);
	r.Put("Interior/InsulationRolls", r.At(850, -1102, RoomKit::Ground, Way::East, -6), {0.95, 0.95, 0.95});
	for (int n = 0; n < 6; ++n)
	{
		r.Put("Interior/CementBag", r.At(462 + (n % 2) * 3.0, -1080 + (n % 3) * 78.0, RoomKit::Ground + n / 3 * 16.5, Way::East, n < 3 ? r.Some(-3, 3) : 180 + r.Some(-6, 6)));
	}
	r.Put("Interior/CementBag", r.At(560, -1064, RoomKit::Ground, Way::South, 24));
	r.Put("Interior/BattensPile", 610, -1130, Way::East, 2);
	r.Stand("Interior/HandTruck", RoomKit::Tipped(r.At(464, -870, RoomKit::Ground, Way::North, 4), 8));
	r.Stand("Interior/GeneratorSmall", 1112, -560, Way::South, 6);
	r.Put("Interior/JerrycanGreen", 1140, -650, Way::South, 10);
	r.Put("Interior/JerrycanGreen", 1136, -684, Way::South, -14);
	r.Put("Interior/CableReel", 1070, -480, Way::West, 30);
	r.Put("Interior/CableOrange", 1000, -396, Way::North, 20);
	r.Put("Interior/ToolboxMetal", 690, -720, Way::East, 24);
	r.Put("Interior/CableBundle", r.At(960, -1040, RoomKit::StoreyTop - 34, Way::East));
	r.Stand("Interior/GypsumLeaning", 406 + RoomKit::Sheet, -640, Way::North);
	r.Stand("Interior/BucketsShut", 700, -430, Way::East, -10);
	r.Put("Interior/BinBag", 1130, -850, Way::South, 30);
	r.Put("Interior/BinBag", 1118, -912, Way::South, 200);
	Pendant(r, "Interior/PendantBulb", 640, -820, 212);
	r.OnFloor("Marks/DragMarks", 1000, -520, 74, 230, 6, 0.9);
	r.OnFloor("Marks/DustSpread", 520, -1010, 260, 260, 0, 0.9);
	r.OnFloor("Marks/DirtFloor", 860, -640, 300, 260, 15, 0.9);
	r.OnFloor("Marks/CrumbsScatter", 820, -900, 150, 150, 30, 0.9);
	r.OnFloor("Marks/DustStrip", 700, -1140, 500, 60, 180, 0.8, 2.5);
	for (const double x : {510.0, 690.0, 910.0, 1090.0})
	{
		DressWindow(r, {x, -1175, Way::East}, {nullptr, nullptr, {1, 1, 1}, false, "ConcreteFair"});
	}
	for (const double y : {-1090.0, -910.0, -690.0, -510.0})
	{
		DressWindow(r, {1175, y, Way::South}, {nullptr, nullptr, {1, 1, 1}, false, "ConcreteFair"});
	}
}

inline void FurnishLists(RoomKit& r)
{
	const RoomLook look = SiteLook();
	r.Room(400, 400, 1200, 800, look);
	r.Room(0, -400, 1200, 400, look);
	r.Room(0, 800, 1200, 1200, look);
	r.Room(400, -1200, 1200, -400, look);
	LineWindows(r, Way::South, -1200, 1200, look.Bare);
	LineWindows(r, Way::West, 0, 1200, look.Bare);
	LineWindows(r, Way::East, 400, 1200, look.Bare);
	r.DoorFrames(400, -410, 1200, 810, "Interior/DoorFrameSteel", nullptr);

	SiteCeiling(r);
	SiteLanding(r);
	SortingHall(r);
	TakenThings(r);
	StretcherRow(r);
	BuildersStore(r);
}
}
