// Birch, storey 20: two flats with the hall between them. In the first one six people sat at dinner ten minutes ago.
#pragma once

#include "Common.h"

namespace PeakCore::Rooms
{
/** Living and dining room: from the hall at x 250 to the windows at x 1200, y -200 to 400. */
inline void FirstLivingRoom(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintWarm";
	look.Floor = "FloorHerringbone";
	look.SkirtingHigh = 11;
	look.Cornice = "PaintWhite";
	r.Room(250, -200, 1200, 400, look);
	LineWindows(r, Way::South, -200, 400, look.Walls);
	for (const double y : {-110.0, 110.0, 290.0})
	{
		DressWindow(r, {1175, y, Way::South}, {"Interior/CurtainOpen", nullptr, {0.62, 0.70, 0.66}, y < 100 || y > 120});
	}

	// The table. Somebody jumped up so fast that the chair fell.
	r.Put("Interior/RugFloral", 890, 42, Way::North, 1.5);
	const Frame table = r.Stand("Interior/DiningTableWood", 890, 42, Way::East, 0.6);
	LayTable(r, table, 75, 45, 3, 58, true);
	for (const double x : {-57.0, 1.0, 58.0})
	{
		const double yaw = Pi + r.Some(-0.16, 0.16);
		r.Stand("Interior/DiningChairPadded", RoomKit::Turned(table, {x + r.Some(-3, 3), r.Some(62, 72), 0}, yaw));
	}
	r.Stand("Interior/DiningChairPadded", RoomKit::Turned(table, {-58, -66, 0}, r.Some(-0.1, 0.1)));
	r.Stand("Interior/DiningChairPadded", RoomKit::Turned(table, {4, -84, 0}, 0.45));
	r.Put("Interior/DiningChairPadded", RoomKit::Tipped(r.At(1076, -56, 24, Way::South, 22), 90));
	r.On(table, "Interior/BreadBasket", -30, 2, 75, 25);
	r.On(table, "Interior/BottleWine", 27, 6, 75);
	r.On(table, "Interior/BottleWater", -62, -3, 75);
	r.On(table, "Interior/CandleGlass", 6, -4, 75);
	r.On(table, "Interior/CandleGlass", 47, 1, 75);
	r.On(table, "Interior/PlateDinner", 66, 4, 75, 40);
	r.On(table, "Interior/JacketChair", 57, 78, 79, 180);
	r.OnFloor("Marks/SpillWine", 1010, -40, 80, 80, 30);
	r.OnFloor("Marks/CrumbsScatter", 880, 40, 170, 150, 12);
	Pendant(r, "Interior/PendantDrum", 890, 42, 158);

	// The sofa corner under the pictures.
	r.Put("Interior/RugPersian", 905, 262, Way::North, -1);
	const Frame sofa = r.Stand("Interior/SofaGrey", 880, 391, Way::West);
	r.On(sofa, "Interior/CushionPattern", -72, 24, 44, 8);
	r.On(sofa, "Interior/CushionA", 74, 26, 44, -10, {0.75, 0.42, 0.28});
	r.On(sofa, "Interior/CushionA", 46, 30, 44, 16, {0.55, 0.62, 0.55});
	r.On(sofa, "Interior/BlanketThrown", -30, 52, 45, 24, {0.86, 0.80, 0.70});
	const Frame low = r.Stand("Interior/CoffeeTableRound", 892, 248, Way::East);
	r.On(low, "Interior/MugA", 14, 10, 36, 60);
	r.On(low, "Interior/MugB", -18, -8, 36, 200);
	r.On(low, "Interior/MagazinesPile", 4, -16, 36, 24);
	r.On(low, "Interior/BookFaceDown", -14, 16, 36, -30);
	r.OnFloor("Marks/RingsCoffee", 892, 248, 36, 36);
	r.Stand("Interior/ArmchairCosy", 1092, 262, Way::South, 32);
	r.Stand("Interior/LampFloor", 1018, 362, Way::East, 16);
	const Frame side = r.Stand("Interior/SideTableWood", 738, 356, Way::West);
	r.On(side, "Interior/LampTable", 0, -6, 59, 0);
	r.On(side, "Interior/BookOpen", -14, 16, 59, 14);
	r.Hang("Props/PictureOxbow", 832, 394, 168, Way::West);
	r.Hang("Props/PictureIrises", 912, 394, 178, Way::West);
	r.Hang("Props/PictureWaterLilies", 912, 394, 134, Way::West);
	r.Put("Props/PictureHarvesters", RoomKit::Leaning(r.At(958, 393.5, 158, Way::West), 9));

	// The television over the cabinet on the other side.
	const Frame media = r.Stand("Interior/MediaCabinet", 690, -193, Way::East);
	r.On(media, "Props/Television", 0, 16, 58);
	r.On(media, "Interior/BooksRowB", -70, 30, 58);
	r.On(media, "Interior/CandleGlass", 72, 20, 58);
	r.Put("Interior/OttomanRound", 846, -150, Way::East);
	r.Hang("Props/PictureSunflowers", 512, -194, 172, Way::East);
	r.Hang("Props/PictureVenice", 876, -194, 172, Way::East);
	r.Put("Props/Plant", 556, -150, Way::East);
	r.Hang("Interior/ShelfWall", 690, -194, 206, Way::East);
	const Frame high = r.At(690, -194, 206, Way::East);
	r.On(high, "Interior/BooksRowA", -20, 11, 0);
	r.On(high, "Interior/CandleGlass", 32, 11, 0);

	// Books beside the door from the landing, some of them on the floor.
	for (const double y : {351.0, 270.0})
	{
		FillBookcase(r, r.Stand("Interior/BookcaseTall", 256.5, y, Way::North));
	}
	r.Put("Interior/BookOpen", 332, 300, Way::North, 40);
	r.Put("Interior/BookFaceDown", 350, 262, Way::North, -65);
	r.Put("Interior/BooksStack", 312, 338, Way::North, 15);
	r.Put("Props/Plant", 442, 352, Way::East);

	// By the hall door: where keys and shoes go.
	const Frame console = r.Stand("Interior/ConsoleTable", 256.5, -100, Way::North);
	r.On(console, "Interior/LampTableB", -40, 20, 74);
	r.On(console, "Interior/MailPile", 12, 22, 74, 10);
	r.On(console, "Interior/HatA", 42, 20, 74, 30);
	r.Hang("Interior/MirrorRound", 256, -100, 158, Way::North);
	r.Put("Interior/ShoesMen", 280, -82, Way::North, 8);
	r.Put("Interior/ShoesWomen", 284, -124, Way::North, -14);
	r.Put("Interior/ShoesChild", 330, -146, Way::North, 48);
	r.Put("Interior/Backpack", 306, -166, Way::North, 25);
	r.Put("Interior/RugRunner", 424, 58, Way::East, 90);
	r.Below("Interior/CeilingLampFlatOff", 420, 70); // small lamps make the evening

	// Switches, sockets and what no home is without.
	r.Hang("Interior/SwitchDouble", 256, 132, 106, Way::North);
	r.Hang("Interior/SwitchLight", 648, 394, 106, Way::West);
	r.Hang("Interior/SwitchLight", 910, -194, 106, Way::East);
	r.Hang("Interior/SocketDouble", 596, -194, 28, Way::East);
	r.Hang("Interior/Socket", 770, 394, 28, Way::West);
	r.Hang("Interior/Socket", 256, 190, 28, Way::North);
	r.Below("Interior/SmokeDetector", 590, 110);

	// The house shook. Nothing broke here but plaster at the edges.
	ShakenWall(r, 1080, 394, Way::West, 150);
	r.OnFloor("Marks/DustSpread", 1105, -120, 200, 200, 20, 0.7);
	r.OnWall("Marks/CrackCorner", 1110, 394, 275, Way::West, 120, 140);
	r.OnCeiling("Marks/CrackB", 900, 180, 250, 110, 12);
	r.OnWall("Marks/DirtSkirting", 690, -194, 20, Way::East, 460, 35, 0.35, 2.3);
	r.OnWall("Marks/ScuffsA", 256, 160, 30, Way::North, 90, 50, 0.5);
	r.OnWall("Marks/HandsDoor", 662, 394, 110, Way::West, 60, 70, 0.5);
}

/** Kitchen: x 640 to 1200, y -700 to -200. */
inline void FirstKitchen(RoomKit& r)
{
	const Vec3 front{0.52, 0.60, 0.56};
	RoomLook look;
	look.Walls = "PaintWhite";
	look.Floor = "FloorTilesGrey";
	r.Room(640, -700, 1200, -200, look);
	LineWindows(r, Way::South, -700, -200, look.Walls);

	// Along the windows.
	double y = -664;
	const auto unit = [&](const char* model, double wide)
	{
		const Frame at = r.Stand(model, r.At(1174.5, y + wide * 0.5 - 30, 0, Way::South), front);
		y += wide;
		return at;
	};
	const Frame first = unit("Interior/KitchenBase60", 60);
	const Frame second = unit("Interior/KitchenDrawers60", 60);
	const Frame sink = unit("Interior/KitchenSink80", 80);
	const Frame third = unit("Interior/KitchenBase60", 60);
	const Frame fourth = unit("Interior/KitchenBase60", 60);
	const Frame fifth = unit("Interior/KitchenDrawers60", 60);
	r.On(first, "Interior/Microwave", 0, 28, 91, 0);
	r.On(second, "Interior/JarsRow", -4, 16, 91, 0);
	r.On(second, "Interior/CuttingBoard", 0, 40, 91, 8);
	r.On(sink, "Interior/DishSoap", 34, 16, 91);
	r.On(third, "Interior/DishRack", 2, 30, 91);
	r.On(fourth, "Interior/FruitBowl", -6, 42, 91); // behind them stands a column
	r.On(fourth, "Interior/BottleWine", 21, 34, 91);
	r.On(fifth, "Interior/CoffeeMachineHome", -14, 26, 91);
	r.On(fifth, "Interior/MugA", 10, 34, 91, 130);
	r.On(fifth, "Interior/MugB", 20, 20, 91, 20);
	for (const double at : {-690.0, -510.0, -290.0})
	{
		r.Board("PaintWhite", {1164, at - 77, 91.4}, {1190, at + 77, 94});
	}
	r.Put("Interior/BlindVenetian", RoomKit::Turned(r.At(1174, -510, 26, Way::South), {0, 0, 0}, 0), {1, 1, 1}, {1.25, 1, 1});

	// Along the wall to the living room, with the cooker.
	double x = 688;
	for (const char* model : {"Interior/KitchenDrawers60", "Interior/KitchenHob60", "Interior/KitchenBase60", "Interior/KitchenBase60"})
	{
		r.Stand(model, r.At(x, -206.5, 0, Way::West), front);
		x += 60;
	}
	r.Stand("Interior/KitchenEnd", r.At(899, -206.5, 0, Way::West), front);
	r.Stand("Interior/KitchenEnd", r.At(657, -206.5, 0, Way::West), front);
	r.Stand("Interior/KitchenWall60", r.At(688, -206.5, 0, Way::West), front);
	r.Stand("Interior/KitchenHood60", r.At(748, -206.5, 0, Way::West));
	r.Stand("Interior/KitchenWall60Open", r.At(808, -206.5, 0, Way::West), front);
	r.Stand("Interior/KitchenWall60", r.At(868, -206.5, 0, Way::West), front);
	r.Board("TilesMetro", {657, -207.2, 91}, {898, -206.2, 146});
	const Frame hob = r.At(748, -206.5, 0, Way::West);
	r.On(hob, "Interior/PotLarge", -14, 18, 91.6, 20);
	r.On(hob, "Interior/PanFrying", 14, 42, 91.6, 30);
	r.On(hob, "Interior/TeaTowel", 8, 63.6, 71.6);
	const Frame work = r.At(838, -206.5, 0, Way::West);
	r.On(work, "Interior/KnifeBlock", -48, 14, 91, 0);
	r.On(work, "Interior/UtensilJar", 46, 16, 91);
	r.On(work, "Interior/KettleElectric", 10, 20, 91, 40);
	r.On(work, "Interior/Toaster", -22, 20, 91, 4);
	r.On(work, "Interior/MilkCarton", 30, 40, 91, 24);
	r.On(work, "Interior/PlateDinner", -14, 46, 91);

	// The fridge was left open.
	r.Stand("Interior/KitchenTall60", r.At(1010, -693.5, 0, Way::East), front);
	r.Stand("Interior/FridgeOpen", r.At(944, -693.5, 0, Way::East));
	r.Stand("Interior/BinKitchen", 690, -668, Way::East);
	const Frame table = r.Stand("Interior/DiningTableRound", 1010, -470, Way::East, 20);
	r.Stand("Interior/DiningChairWood", 1010, -548, Way::East, 6);
	r.Stand("Interior/DiningChairWood", 1062, -396, Way::West, -24);
	r.On(table, "Interior/CerealBox", -20, -14, 75, 30);
	r.On(table, "Interior/BowlStack", 6, 18, 75);
	r.On(table, "Interior/Newspaper", 18, -14, 75, -24);
	r.On(table, "Interior/MugA", -8, 26, 75, 70);
	Pendant(r, "Interior/PendantMetal", 1010, -470, 162);
	r.CeilingLamp("Interior/CeilingLampFlat", 830, -450);
	r.Hang("Interior/WallClockOffice", 646, -330, 190, Way::North);
	r.Hang("Interior/SwitchLight", 1052, -206, 106, Way::West);
	r.Hang("Interior/SocketDouble", 806, -207, 112, Way::West);
	r.Below("Interior/SmokeDetector", 700, -600);
	ShakenWall(r, 646, -450, Way::North, 180);
	r.OnFloor("Marks/GlassScatter", 930, -330, 120, 120, 50);
	r.OnWall("Marks/DirtSkirting", 740, -694, 20, Way::East, 180, 35, 0.4);
}

/** Bathroom: x 250 to 640, y -700 to -200. */
inline void FirstBathroom(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintWhite";
	look.Lower = "TilesBath";
	look.LowerTo = 212;
	look.Floor = "FloorHexagon";
	look.Skirting = nullptr;
	r.Room(250, -700, 640, -200, look);
	const Frame tub = r.Stand("Interior/Bathtub", 256.8, -318, Way::North);
	r.On(tub, "Interior/BottlesBath", 70, 8, 68);
	const Frame basin = r.Stand("Interior/BasinCabinet", RoomKit::Turned(r.At(588, -206.6, 0, Way::West), {0, 0, 0}, 0));
	r.On(basin, "Interior/ToothbrushCup", 30, 12, 84);
	r.Hang("Interior/MirrorCabinet", 588, -206, 162, Way::West);
	r.Stand("Interior/Toilet", 633.4, -430, Way::South);
	r.Hang("Interior/ToiletPaper", 634, -382, 74, Way::South);
	r.Hang("Interior/TowelRail", 256, -470, 130, Way::North);
	const Frame machine = r.Stand("Interior/WashingMachine", 380, -693.4, Way::East);
	r.On(machine, "Interior/TowelStack", 0, 30, 85);
	r.Stand("Interior/LaundryBasket", 562, -664, Way::East, 12);
	r.Put("Interior/BathMat", 378, -330, Way::North, 90);
	r.Put("Interior/BathMat", 582, -286, Way::West, 4);
	r.Stand("Interior/ShowerCabin", 482, -693.4, Way::East);
	r.Hang("Interior/ShelfWall", 634, -330, 150, Way::South);
	r.On(r.At(634, -330, 150, Way::South), "Interior/BottlesBath", -10, 11, 0);
	r.On(r.At(634, -330, 150, Way::South), "Interior/TowelStack", 24, 12, 0);
	r.Hang("Interior/CoatHook", 634, -480, 176, Way::South);
	r.CeilingLamp("Interior/CeilingLampFlat", 452, -450);
	r.Hang("Interior/SwitchLight", 458, -206, 106, Way::West);
	r.OnWall("Marks/CrackStair", 400, -694, 120, Way::East, 170, 130, 0.8);
}

/** The hall that belongs to everybody: x 0 to 250, y -794 to 400. */
inline void FlatsHall(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintWarm";
	look.Lower = "PanelOak";
	look.LowerTo = 108;
	look.Floor = "CarpetCorridor";
	look.Skirting = "PanelOak";
	r.Room(0, -794, 250, 400, look);
	for (const double y : {-420.0, 230.0})
	{
		r.Hang("Interior/LampWall", 6, y, 188, Way::North);
		r.Hang("Interior/LampWall", 244, y - 60, 188, Way::South);
	}
	r.CeilingLamp("Interior/CeilingLampFlat", 125, -60);
	r.CeilingLamp("Interior/CeilingLampFlat", 125, -560);
	r.Hang("Interior/Extinguisher", 6, 170, 92, Way::North);
	r.Hang("Interior/CallPoint", 6, 128, 140, Way::North);
	r.Hang("Interior/SignExitWall", 125, 394, 236, Way::West);
	r.Below("Interior/SmokeDetector", 125, 150);
	r.Hang("Interior/ElectricalPanel", 244, -760, 150, Way::South);
	r.Put("Interior/DoorMat", 214, 60, Way::South);
	r.Put("Interior/DoorMat", 36, -250, Way::North);
	r.Put("Interior/ShoesSport", 206, 134, Way::South, 14);
	r.Put("Interior/ShoeLost", 120, -118, Way::South, 70);
	r.Put("Interior/PapersLoose", 110, 300, Way::South, 20);
	r.Put("Interior/PlasterChunks", 60, -640, Way::South, 20);
	ShakenWall(r, 6, -520, Way::North, 300);
	ShakenWall(r, 244, 260, Way::South, 200, false);
	r.OnCeiling("Marks/StainCeiling", 90, -300, 90, 90);
	r.OnWall("Marks/ScuffsB", 6, 60, 62, Way::North, 130, 45, 0.6);
	r.OnFloor("Marks/DustFootprints", 128, -420, 100, 250, 4, 0.8);
}

/** The other flat: x -1200 to -540, y -400 to 400. A family with a child; the door to the landing opens straight into the living room. */
inline void SecondLivingRoom(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintWhite";
	look.Floor = "FloorOak";
	look.SkirtingHigh = 9;
	look.Cornice = "PaintWhite";
	r.Room(-1200, -400, -540, 400, look);
	LineWindows(r, Way::North, -400, 400, look.Walls);
	for (const double y : {-290.0, -110.0, 110.0, 290.0})
	{
		DressWindow(r, {-1175, y, Way::North}, {"Interior/CurtainOpen", y > 0 ? "Interior/CurtainSheer" : nullptr, {0.62, 0.68, 0.72}, std::fabs(y) > 200});
	}

	// The sofa under the windows, and what they were eating.
	r.Put("Interior/RugBerber", -932, 40, Way::East);
	const Frame corner = r.Stand("Interior/SofaCorner", -1158, 60, Way::North);
	r.On(corner, "Interior/CushionStriped", -96, 44, 45, 20, {0.70, 0.76, 0.80});
	r.On(corner, "Interior/CushionA", -30, 30, 44, -6, {0.86, 0.66, 0.30});
	r.On(corner, "Interior/CushionPattern", 60, 30, 44, 10);
	r.On(corner, "Interior/BlanketThrown", 96, 88, 45, 14, {0.72, 0.58, 0.52});
	const Frame low = r.Stand("Interior/CoffeeTableWood", -936, 40, Way::North);
	r.On(low, "Interior/TakeawayBox", -34, 6, 35, 20);
	r.On(low, "Interior/PizzaBox", 22, 2, 35, 6);
	r.On(low, "Interior/BottlesBeer", -8, -10, 35);
	r.On(low, "Interior/MugB", 50, 14, 35, 90);
	r.On(low, "Interior/MagazinesPile", -46, -16, 35, 70);
	r.OnFloor("Marks/CrumbsScatter", -900, 10, 150, 150, 40, 0.8);
	r.Stand("Interior/LampArc", -1130, 236, Way::West, 18);
	r.Stand("Interior/ArmchairLeather", -985, 296, Way::West, -26);
	r.Stand("Interior/LoungeChair", -850, -152, Way::East, 32);
	r.Stand("Interior/OttomanRound", -1012, -140, Way::East, 0, {0.80, 0.62, 0.50});

	// What the sofa looks at: the television, still on, between the books.
	const Frame media = r.Stand("Interior/MediaCabinet", -546.5, -8, Way::South);
	r.On(media, "Props/Television", 0, 16, 58);
	r.On(media, "Interior/BooksRowC", -70, 28, 58);
	r.On(media, "Interior/CandleGlass", 68, 22, 58);
	FillBookcase(r, r.Stand("Interior/BookcaseTall", -546.5, -142, Way::South), 0.15);
	FillBookcase(r, r.Stand("Interior/BookcaseTall", -546.5, 128, Way::South), 0.3);
	r.Put("Interior/BooksStack", -612, 150, Way::South, 30);
	r.Put("Interior/BookOpen", -640, 104, Way::South, -20);

	// Behind the door shoes and coats, and next to it the place where one of them works.
	r.Put("Interior/DoorMat", -700, -356, Way::East);
	const Frame shoes = r.Stand("Interior/ShoeRack", -592, -393.5, Way::East);
	r.On(shoes, "Interior/HatA", 14, 14, 47, 40);
	r.Hang("Interior/CoatHook", -618, -393.5, 176, Way::East);
	r.Hang("Interior/CoatHookB", -584, -393.5, 176, Way::East);
	r.Hang("Interior/ScarfHook", -560, -393.5, 176, Way::East);
	r.Put("Interior/ShoesMen", -622, -340, Way::East, 24);
	const Frame desk = r.Stand("Interior/DeskHome", -950, -393.5, Way::East);
	r.Stand("Interior/ChairDesk", -962, -318, Way::West, 28);
	r.On(desk, "Interior/LaptopOpen", 0, 24, 80, 184);
	r.On(desk, "Interior/LampDesk", -50, 24, 80, -72);
	r.On(desk, "Interior/PapersLoose", 36, 26, 80, 12);
	r.On(desk, "Interior/MugA", 26, 40, 80, 50);
	r.On(desk, "Interior/NotebookPen", -24, 38, 80, -14);
	r.Hang("Interior/PinboardWall", -950, -393.5, 158, Way::East);
	r.Put("Interior/WasteBin", -872, -372, Way::East);
	FillBookcase(r, r.Stand("Interior/BookcaseTall", -1112, -393.5, Way::East), 0.1);
	r.Put("Interior/MailPile", -812, -372, Way::East, 60);

	// The wall with the pictures.
	const Frame drawers = r.Stand("Interior/DresserTall", -668, 393.5, Way::West);
	r.On(drawers, "Interior/LampTable", -16, 24, 124);
	r.On(drawers, "Interior/BooksStack", 18, 24, 124, 12);
	r.Put("Props/Plant", -592, 356, Way::West);
	r.Hang("Props/PictureMatterhorn", -1092, 394, 168, Way::West);
	r.Hang("Props/PictureCypresses", -1002, 394, 168, Way::West);
	r.Hang("Interior/SwitchDouble", -774, 394, 106, Way::West);
	r.Hang("Interior/SocketDouble", -940, 394, 28, Way::West);
	r.Below("Interior/CeilingLampFlatOff", -850, 0);
	r.Below("Interior/SmokeDetector", -640, 100);
	ShakenWall(r, -1010, 394, Way::West, 240, false);
	r.OnCeiling("Marks/CrackB", -760, -140, 250, 110, 30);
	r.OnFloor("Marks/DustSpread", -720, -120, 250, 250, 0, 0.7);
	r.OnFloor("Marks/ScuffsA", -700, -210, 130, 60, 90, 0.4);
}

/** Its kitchen, big enough to eat in: x -540 to 0, y -400 to 400. */
inline void SecondKitchen(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintBlueGrey"; // against the warm lamps
	look.Floor = "FloorTerracotta";
	look.SkirtingHigh = 9;
	look.Cornice = "PaintWhite";
	r.Room(-540, -400, 0, 400, look);
	const Vec3 front{0.86, 0.84, 0.78};
	double x = -424;
	for (const char* model : {"Interior/KitchenTall60", "Interior/KitchenBase60", "Interior/KitchenSink80", "Interior/KitchenDrawers60", "Interior/KitchenHob60", "Interior/KitchenOpen60"})
	{
		const double wide = std::strcmp(model, "Interior/KitchenSink80") == 0 ? 80 : 60;
		r.Stand(model, r.At(x + wide * 0.5, -393.4, 0, Way::East), front);
		x += wide;
	}
	r.Stand("Interior/KitchenTall60", r.At(-454, -393.4, 0, Way::East), front);
	const Frame row = r.At(-200, -393.4, 0, Way::East);
	r.Board("TilesHandmade", {-364, -393.9, 91}, {-44, -392.9, 146});
	for (const double at : {-334.0, -274.0, -74.0})
	{
		r.Stand("Interior/KitchenWall60", r.At(at, -393.4, 0, Way::East), front);
	}
	r.Stand("Interior/KitchenHood60", r.At(-134, -393.4, 0, Way::East));
	r.On(row, "Interior/KettleElectric", 146, 22, 91, 20);
	r.On(row, "Interior/CoffeeMachineHome", 118, 22, 91);
	r.On(row, "Interior/MugA", 98, 42, 91, 30);
	r.On(row, "Interior/PlateStack", -20, 22, 91);
	r.On(row, "Interior/CuttingBoard", 0, 34, 91, 8);
	r.On(row, "Interior/PotSmall", -66, 30, 91.6, 10);
	r.On(row, "Interior/UtensilJar", -112, 14, 91);
	r.On(row, "Interior/CerealBox", -138, 16, 91, -12);
	r.On(row, "Interior/MilkCarton", -128, 40, 91, 20);
	r.Put("Interior/RugRunner", -238, -290, Way::North, 1.5);
	r.Hang("Interior/TeaTowel", -194, -329, 86, Way::East);

	// The table. The laptop is open, the homework lies beside it.
	r.Put("Interior/RugModern", -128, 96, Way::East, 2);
	const Frame table = r.Stand("Interior/DiningTableWood", -128, 96, Way::North);
	for (const double at : {-48.0, 40.0})
	{
		r.Stand("Interior/DiningChairShell", RoomKit::Turned(table, {at, 66, 0}, Pi + r.Some(-0.3, 0.3)));
		r.Stand("Interior/DiningChairShell", RoomKit::Turned(table, {at + 6, -64, 0}, r.Some(-0.3, 0.3)));
	}
	r.On(table, "Interior/LaptopOpen", -46, -16, 75, 176);
	r.On(table, "Interior/PapersLoose", 24, 6, 75, 30);
	r.On(table, "Interior/BookOpen", 44, 24, 75, -12);
	r.On(table, "Interior/MugA", -8, -18, 75, 60);
	r.On(table, "Interior/GlassWater", 18, 30, 75);
	r.On(table, "Interior/FruitBowl", 66, -6, 75);
	r.On(table, "Interior/CandleGlass", -78, 6, 75);
	r.Put("Interior/JacketChair", RoomKit::Turned(table, {-48, 78, 78}, Pi));
	Pendant(r, "Interior/PendantGlass", -128, 60, 166);
	Pendant(r, "Interior/PendantGlass", -128, 132, 166);

	// Where the glasses and the photographs are.
	const Frame board = r.Stand("Interior/SideboardWood", -288, 393.5, Way::West);
	r.On(board, "Interior/LampTable", -56, 24, 94);
	r.On(board, "Interior/BooksRowD", 50, 36, 94);
	r.On(board, "Interior/FruitBowl", 4, 24, 94, 40, {0.8, 0.8, 0.8});
	r.Hang("Props/PictureRouen", -268, 394, 182, Way::West);
	r.Below("Interior/CeilingLampFlatOff", -330, 318); // it was evening: only the small lamps are on
	const Frame trolley = r.Stand("Interior/ServingTrolley", -504, 20, Way::North);
	r.On(trolley, "Interior/BottlesRow", -8, 0, 88);
	r.On(trolley, "Interior/GlassWine", 26, 6, 88);
	r.On(trolley, "Interior/GlassWine", 30, -8, 88);
	r.Hang("Props/PictureWaterLilies", -533.5, 0, 164, Way::North);
	r.Hang("Props/PictureIrises", -533.5, 48, 164, Way::North);
	r.Hang("Props/PictureHarvesters", -533.5, -48, 164, Way::North);
	FillBookcase(r, r.Stand("Interior/BookcaseTall", -533.5, -130, Way::North), 0.35);
	r.Stand("Interior/BinKitchen", -512, 150, Way::North);
	r.Hang("Interior/WallClockOffice", -6.5, 96, 214, Way::South);
	const Frame hall = r.Stand("Interior/ConsoleTable", -6.5, -108, Way::South);
	r.On(hall, "Interior/MailPile", -28, 20, 74, 14);
	r.On(hall, "Interior/LampTableB", 34, 18, 74);
	r.Hang("Interior/MirrorRound", -6.5, -108, 164, Way::South);
	r.Put("Props/Plant", -46, 350, Way::West);
	r.Hang("Interior/SwitchDouble", -6, -176, 106, Way::South);
	r.Below("Interior/CeilingLampFlatOff", -300, -120);

	// They took nothing with them.
	r.Put("Interior/ShoesChild", -60, -170, Way::North, 30);
	r.Put("Interior/ShoesWomen", -36, -150, Way::South, 8);
	r.Put("Interior/ShoeLost", -330, -150, Way::South, 50);
	r.OnFloor("Marks/GlassScatter", -470, -60, 120, 120, 20);
	r.OnFloor("Marks/WearPath", -260, -230, 200, 90, 0, 0.5);
	r.OnCeiling("Marks/CrackC", -160, 250, 160, 160, 60);
	ShakenWall(r, -100, 394, Way::West, 180);
}

/** Behind it the parents' bedroom: x -1200 to -480, y 400 to 800. Its outer wall has no window. */
inline void SecondBedroom(RoomKit& r)
{
	RoomLook look;
	look.Walls = "WallpaperLeaves";
	look.Floor = "FloorOak";
	look.SkirtingHigh = 9;
	look.Cornice = "PaintWhite";
	r.Room(-1200, 400, -480, 800, look);
	r.Put("Interior/RugPersianBlue", -950, 604, Way::North, 2);
	const Frame bed = r.Stand("Interior/BedDoubleMessy", -1174, 604, Way::North);
	for (const double side : {-1.0, 1.0})
	{
		const Frame stand = r.Stand("Interior/Nightstand", -1174, 604 + side * 128, Way::North);
		r.On(stand, "Interior/LampBedside", 0, 20, 61);
		r.On(stand, side > 0 ? "Interior/BookOpen" : "Interior/MugA", 10, 34, 61, 20);
	}
	r.On(bed, "Interior/BookFaceDown", 40, 120, 60, 30);
	r.Hang("Props/PictureVenice", -1174.5, 560, 172, Way::North);
	r.Hang("Props/PictureEjiri", -1174.5, 650, 172, Way::North);
	r.Stand("Interior/WardrobeShut", -720, 406.5, Way::East);
	r.Stand("Interior/WardrobeOpen", -590, 406.5, Way::East);
	r.Put("Interior/JeansDropped", -640, 566, Way::East, 100);
	r.Put("Interior/SocksPair", -706, 640, Way::East, 10);
	const Frame dresser = r.Stand("Interior/DresserWide", -592, 793.5, Way::West);
	r.On(dresser, "Interior/LampTableB", -56, 24, 85);
	r.On(dresser, "Interior/HatA", 30, 26, 85, 20);
	r.On(dresser, "Interior/BooksStack", 58, 20, 85, 8);
	r.Hang("Interior/MirrorRound", -592, 793.5, 160, Way::West);
	const Frame chair = r.Stand("Interior/ArmchairHotel", -960, 748, Way::West, 22);
	r.On(chair, "Interior/BlanketThrown", 0, 30, 46, 10, {0.62, 0.66, 0.70});
	r.Stand("Interior/LaundryBasket", -1120, 446, Way::East, 12);
	const Frame bench = r.Stand("Interior/BenchHall", -934, 604, Way::North);
	r.On(bench, "Interior/BlanketFolded", -30, 18, 45, 6, {0.80, 0.74, 0.62});
	r.Hang("Interior/SwitchLight", -774, 406, 106, Way::East);
	r.Below("Interior/CeilingLampFlatOff", -800, 600);
	r.OnFloor("Marks/DirtFloor", -700, 640, 200, 200, 0, 0.5);
	r.OnWall("Marks/CrackCorner", -1112, 794, 262, Way::West, 120, 140, 0.8);
}

/** The child's room: x -1200 to -480, y 800 to 1200. */
inline void SecondNursery(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintBlueGrey";
	look.Floor = "FloorOak";
	look.SkirtingHigh = 9;
	look.Cornice = "PaintWhite";
	r.Room(-1200, 800, -480, 1200, look);
	LineWindows(r, Way::North, 800, 1200, look.Walls);
	for (const double y : {910.0, 1090.0})
	{
		DressWindow(r, {-1175, y, Way::North}, {"Interior/CurtainOpen", nullptr, {0.86, 0.70, 0.38}, y > 1000});
	}
	r.Stand("Interior/BedChild", -1086, 1174, Way::West);
	const Frame stand = r.Stand("Interior/Nightstand", -1004, 1174, Way::West);
	r.On(stand, "Interior/LampBedside", 0, 20, 61);
	r.On(stand, "Interior/BookFaceDown", 12, 34, 61, 24);
	const Frame shelf = r.Stand("Interior/BookcaseLow", -912, 1174, Way::West);
	r.On(shelf, "Interior/BooksRowB", -24, 18, 85);
	r.On(shelf, "Interior/HatA", 28, 16, 85, 50, {0.85, 0.45, 0.35});
	r.On(shelf, "Interior/BooksRowA", 0, 18, 46);
	r.Hang("Props/PictureSunflowers", -912, 1174, 176, Way::West);
	const Frame desk = r.Stand("Interior/DeskHome", -650, 1174, Way::West);
	r.Stand("Interior/ChairDesk", -640, 1092, Way::East, -34);
	r.On(desk, "Interior/LampDesk", 50, 24, 80, 72);
	r.On(desk, "Interior/BookOpen", -6, 30, 80, 6);
	r.On(desk, "Interior/PapersLoose", -40, 26, 80, -18);
	r.On(desk, "Interior/GlassWater", 26, 34, 80);
	r.Hang("Interior/PinboardWall", -650, 1174, 156, Way::West);
	r.Stand("Interior/DresserTall", -944, 806.5, Way::East);
	FillBookcase(r, r.Stand("Interior/BookcaseTall", -862, 806.5, Way::East), 0.3);
	r.Stand("Interior/WardrobeShut", -580, 806.5, Way::East);
	r.Put("Interior/RugRound", -880, 1000, Way::East, 0, {0.92, 0.80, 0.62});
	r.Stand("Interior/OttomanRound", -1060, 930, Way::East, 0, {0.55, 0.70, 0.72});
	r.Put("Interior/BooksStack", -930, 980, Way::East, 40);
	r.Put("Interior/BookOpen", -870, 1030, Way::East, -30);
	r.Put("Interior/ShoesChild", -806, 1080, Way::North, 60);
	r.Put("Interior/SocksPair", -990, 1060, Way::East, 70);
	r.Put("Interior/PapersLoose", -760, 1060, Way::East, 200);
	r.Below("Interior/CeilingLampFlatOff", -830, 990);
	r.Hang("Interior/SwitchLight", -694, 806, 106, Way::East);
	r.OnFloor("Marks/DustSpread", -640, 1000, 200, 200, 20, 0.7);
	r.OnWall("Marks/CrackB", -790, 1174, 250, Way::West, 230, 100, 0.8);
}

/** A room for guests and for everything else, and the way out of it below the hanging slab: x -480 to 1200, y 400 to 1200. */
inline void SecondGuestRoom(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintWarm";
	look.Floor = "FloorOak";
	look.SkirtingHigh = 9;
	look.Cornice = "PaintWhite";
	r.Room(-480, 400, 0, 1200, look);
	r.Room(0, 800, 800, 1200, look); // beyond it is the shaft of the lifts
	r.Put("Interior/RugPersian", -240, 566, Way::East, -2);
	const Frame sofa = r.Stand("Interior/SofaTwo", -236, 406.5, Way::East);
	r.On(sofa, "Interior/CushionA", -50, 28, 44, 12, {0.50, 0.60, 0.56});
	r.On(sofa, "Interior/BlanketThrown", 30, 44, 45, -16, {0.82, 0.76, 0.66});
	const Frame low = r.Stand("Interior/CoffeeTableRound", -226, 556, Way::East);
	r.On(low, "Interior/GlassWine", 10, 8, 36);
	r.On(low, "Interior/BottleWine", -12, -6, 36);
	r.On(low, "Interior/Newspaper", 0, 20, 36, 24);
	r.Hang("Props/PictureNortheaster", -290, 406, 168, Way::East);
	r.Hang("Props/PictureOxbow", -196, 406, 168, Way::East);
	r.Stand("Interior/LampFloor", -424, 458, Way::West, -30);
	r.Put("Props/Plant", -52, 456, Way::South);
	const Frame desk = r.Stand("Interior/ConsoleTable", -6.5, 660, Way::South);
	r.On(desk, "Interior/LampTable", -40, 20, 74);
	r.On(desk, "Interior/BooksRowC", 26, 26, 74);
	r.Hang("Props/PictureChrysanthemums", -6.5, 690, 158, Way::South);
	for (const double x : {-330.0, -249.0, -168.0})
	{
		FillBookcase(r, r.Stand("Interior/BookcaseTall", x, 1174, Way::West), x > -200 ? 0.5 : 0.1);
	}
	r.Stand("Interior/ArmchairLeather", -406, 1078, Way::West, -40);
	r.Stand("Interior/ParcelStack", -44, 1120, Way::South, 14);
	r.Put("Props/Suitcase", -60, 1040, Way::South, 30);
	r.Below("Interior/CeilingLampFlatOff", -236, 720);
	r.Hang("Interior/SocketDouble", -100, 406, 28, Way::East);
	r.Put("Interior/BooksStack", -250, 1090, Way::West, 30);
	r.Put("Interior/BookOpen", -300, 1060, Way::West, -50);
	r.Put("Interior/PlasterPileSmall", 170, 1090, Way::West);
	r.Put("Interior/PlasterChunks", 60, 900, Way::West, 40);
	ShakenWall(r, 300, 1174, Way::West, 300);
	ShakenWall(r, 200, 806, Way::East, 300, false);
	// Somebody was packing for the morning.
	r.Put("Interior/SuitcaseOpen", -118, 806, Way::South, 14);
	r.Put("Interior/ClothesHeap", -196, 842, Way::East, 40);
	r.Put("Interior/JeansDropped", -160, 730, Way::East, 200);
	r.Put("Interior/ShirtDropped", -300, 790, Way::East, 70);
	r.Put("Interior/Slippers", -330, 520, Way::East, 20);
	r.Put("Interior/BootsWomen", -440, 560, Way::North, -8);
	r.Put("Interior/ShoesWomen", -442, 610, Way::North, 12);
	r.On(desk, "Interior/Handbag", 0, 22, 74, 30);
	r.Put("Interior/ShoppingBag", -34, 740, Way::South, 20);
	r.OnFloor("Marks/DustSpread", 60, 990, 250, 250);
	r.OnFloor("Marks/DustFootprints", -260, 900, 100, 250, 60);
	r.OnCeiling("Marks/CrackB", 20, 960, 250, 110, 80);
}

/** Both landings. */
inline void FlatsLandings(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintGrey";
	look.Lower = "PaintBlueGrey";
	look.LowerTo = 130;
	look.Floor = "FloorTerrazzo";
	look.Skirting = "PaintCharcoal";
	r.Room(400, 400, 876, 800, look);
	r.Room(876, 400, 1200, 800, look);
	r.Room(-1200, -1200, -400, -400, look);
	r.Room(-400, -1200, 0, -800, look);
	LineWindows(r, Way::North, -1200, -400, look.Walls);
	LineWindows(r, Way::East, -1200, 0, look.Walls);
	LineWindows(r, Way::South, 400, 800, look.Walls);
	r.Hang("Interior/SignExitWall", 480, 794, 236, Way::West);
	r.Hang("Interior/Extinguisher", 870, 735, 92, Way::South);
	r.Hang("Interior/CallPoint", 870, 700, 140, Way::South);
	r.Below("Interior/SmokeDetector", 700, 600);
	r.CeilingLamp("Interior/LightPanel60", 640, 600, false, 0, 56, 56);
	r.CeilingLamp("Interior/LightPanel60", 1030, 600, false, 0, 56, 56); // before the lifts
	r.CeilingLamp("Interior/LightPanel60", -780, -700, false, 0, 56, 56);
	r.Hang("Interior/FireHoseCabinet", -406, -600, 110, Way::South);
	r.Put("Interior/PapersLoose", 700, 720, Way::South, 40);
	ShakenWall(r, 700, 406, Way::East, 200);
	ShakenWall(r, -900, -406, Way::West, 300);
}

/** Behind the kitchen everything burns: x 250 to 1200, y -1200 to -700. It was a living room as well. */
inline void FlatsBurning(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PlasterSooty";
	look.Floor = "FloorPlanksDark";
	look.Ceiling = "PlasterSooty";
	look.Skirting = "PaintCharcoal";
	r.Room(0, -1200, 1200, -794, look);
	r.Room(250, -794, 1200, -700, look);
	LineWindows(r, Way::South, -1200, -700, look.Walls);
	LineWindows(r, Way::East, 0, 1200, look.Walls);
	const Vec3 burnt{0.035, 0.03, 0.028}, singed{0.15, 0.115, 0.09}; // right beside a fire anything paler still looks clean
	for (const double x : {490.0, 690.0, 910.0, 1090.0})
	{
		DressWindow(r, {x, -1175, Way::East}, {"Interior/CurtainTorn", nullptr, x > 800 ? burnt : singed, x < 800, "PlasterSooty"});
		r.OnWall("Marks/SootFanB", x, -1174, 214, Way::East, 200, 240, 0.8);
	}
	const Frame sofa = r.Stand("Interior/SofaGrey", 748, -1160, Way::East, 4, burnt);
	r.On(sofa, "Interior/CushionA", 60, 40, 44, 30, burnt);
	r.Stand("Interior/CoffeeTableWood", 742, -1008, Way::East, 14, singed);
	r.Stand("Interior/ArmchairCosy", 868, -880, Way::West, 36, burnt);
	FillBookcase(r, r.Stand("Interior/BookcaseTall", 420, -706.5, Way::West, 0, singed), 0.6);
	r.Stand("Interior/BookcaseTall", 502, -706.5, Way::West, 0, burnt);
	r.Stand("Interior/DresserWide", 620, -706.5, Way::West, 0, burnt);
	r.Put("Interior/LampFloor", RoomKit::Tipped(r.At(420, -900, 6, Way::South, 30), 90), burnt);
	r.Put("Interior/BooksFallen", 410, -770, Way::West, 20, singed);
	r.Put("Interior/PlasterSheet", 330, -1060, Way::West, 40, singed);
	r.Put("Interior/PlasterChunks", 640, -900, Way::West, 10, singed);
	r.Put("Interior/PlasterPileSmall", 1090, -780, Way::West, 0, singed);
	r.Put("Interior/PapersLoose", 380, -960, Way::West, 70, singed);
	r.OnFloor("Marks/ScorchFloor", 930, -960, 380, 360);
	r.OnFloor("Marks/ScorchFloor", 580, -960, 340, 320, 40);
	r.OnFloor("Marks/AshScatter", 760, -1050, 220, 220);
	r.OnFloor("Marks/AshScatter", 420, -880, 200, 200, 70);
	r.OnFloor("Marks/AshScatter", 1080, -1060, 180, 180, 130);
	r.OnFloor("Marks/GlassScatter", 500, -1110, 150, 100, 10);
	r.OnCeiling("Marks/SootCeiling", 980, -980, 400, 390);
	r.OnCeiling("Marks/SootCeiling", 560, -970, 400, 400, 50);
	r.OnWall("Marks/SootStreaks", 800, -706, 206, Way::West, 200, 256, 0.9);
	r.OnWall("Marks/SootFan", 610, -706, 206, Way::West, 220, 256, 0.9);
	r.OnWall("Marks/SootStreaks", 1174, -1000, 206, Way::South, 60, 256, 0.9);
}

inline void FurnishFlats(RoomKit& r)
{
	FirstLivingRoom(r);
	FirstKitchen(r);
	FirstBathroom(r);
	FlatsHall(r);
	SecondLivingRoom(r);
	SecondKitchen(r);
	SecondBedroom(r);
	SecondNursery(r);
	SecondGuestRoom(r);
	FlatsLandings(r);
	FlatsBurning(r);
	r.DoorFrames(-1200, -1200, 1200, 1200);
	r.DoorLeaf("Interior/DoorPanelWhite", 580, 400, Way::West, true, 96);
	r.DoorLeaf("Interior/DoorEntrance", 250, 60, Way::North, true, 100);
	r.DoorLeaf("Interior/DoorPanelWhite", 390, -200, Way::West, false, 74, 100);
	r.DoorLeaf("Interior/DoorPanelWhite", 980, -200, Way::West, false, 100);
	r.DoorLeaf("Interior/DoorPanelWhite", -850, 400, Way::East, false, 88, 120);
}
}
