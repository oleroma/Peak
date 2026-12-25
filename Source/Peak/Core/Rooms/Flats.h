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
		r.Stand("Interior/DiningChairPadded", RoomKit::Turned(table, {x + r.Some(-3, 3), r.Some(62, 72), 0}, Pi + r.Some(-0.16, 0.16)));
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
	r.Stand("Interior/LampFloor", 1132, 352, Way::South, 30);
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
	r.CeilingLamp("Interior/CeilingLampFlat", 420, 70);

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
	r.On(fourth, "Interior/FruitBowl", -4, 30, 91);
	r.On(fourth, "Interior/BottleWine", 22, 18, 91);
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
	r.CeilingLamp("Interior/CeilingLampFlat", 440, -440);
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

/** The other flat: one long room with the kitchen at its end, x -1200 to 0, y -400 to 400. A family with a child. */
inline void SecondLivingRoom(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintWhite";
	look.Floor = "FloorOak";
	look.SkirtingHigh = 9;
	r.Room(-1200, -400, 0, 400, look);
	LineWindows(r, Way::North, -400, 400, look.Walls);
	for (const double y : {-290.0, -110.0, 110.0, 290.0})
	{
		DressWindow(r, {-1175, y, Way::North}, {"Interior/CurtainOpen", y > 0 ? "Interior/CurtainSheer" : nullptr, {0.86, 0.84, 0.78}, std::fabs(y) > 200});
	}

	// The end with the sofas, and shelves that divide the room.
	r.Put("Interior/RugBerber", -900, 40, Way::East);
	const Frame corner = r.Stand("Interior/SofaCorner", -1158, 60, Way::North);
	r.On(corner, "Interior/CushionStriped", -96, 44, 45, 20, {0.70, 0.76, 0.80});
	r.On(corner, "Interior/CushionA", -30, 30, 44, -6, {0.86, 0.66, 0.30});
	r.On(corner, "Interior/CushionPattern", 60, 30, 44, 10);
	r.On(corner, "Interior/BlanketFolded", 110, 90, 45, 14, {0.72, 0.58, 0.52});
	const Frame low = r.Stand("Interior/CoffeeTableWood", -960, 40, Way::North);
	r.On(low, "Interior/TakeawayBox", -34, 6, 35, 20);
	r.On(low, "Interior/PizzaBox", 22, 2, 35, 6);
	r.On(low, "Interior/BottlesBeer", -8, -10, 35);
	r.On(low, "Interior/MugB", 50, 14, 35, 90);
	r.Stand("Interior/LampArc", -1130, 236, Way::West, 18);
	r.Stand("Interior/LoungeChair", -880, -200, Way::East, 24);
	r.Stand("Interior/ArmchairLeather", -820, 250, Way::West, 38);
	for (const double y : {-79.5, 0.5, 80.5})
	{
		FillBookcase(r, r.Stand("Interior/BookcaseTall", -539.5, y, Way::South), 0.25);
		r.Stand("Interior/BookcaseLow", -540.5, y * 1.0, Way::North);
	}
	r.Put("Interior/BooksStack", -500, -20, Way::North, 30);
	r.Put("Interior/BookOpen", -470, 60, Way::North, -20);
	const Frame media = r.Stand("Interior/MediaCabinet", -900, 393.5, Way::West);
	r.On(media, "Interior/BooksRowA", 62, 30, 58);
	r.Hang("Props/PictureMatterhorn", -1060, 394, 172, Way::West);
	r.Hang("Props/PictureCypresses", -980, 394, 172, Way::West);

	// Kitchen units along the wall of the stairs, and the table in front of them.
	const Vec3 front{0.80, 0.78, 0.72};
	double x = -364;
	int number = 0;
	for (const char* model : {"Interior/KitchenBase60", "Interior/KitchenSink80", "Interior/KitchenDrawers60", "Interior/KitchenHob60", "Interior/KitchenOpen60"})
	{
		const double wide = number == 1 ? 80 : 60;
		x += number == 0 ? 0 : wide * 0.5;
		r.Stand(model, r.At(x, -393.4, 0, Way::East), front);
		x += wide * 0.5 + (number == 0 ? 30 - wide * 0.5 : 0);
		++number;
	}
	const Frame row = r.At(-200, -393.4, 0, Way::East);
	r.Board("TilesHandmade", {-394, -393.9, 91}, {-54, -392.9, 146});
	for (const double at : {-364.0, -304.0, -244.0})
	{
		r.Stand("Interior/KitchenWall60", r.At(at, -393.4, 0, Way::East), front);
	}
	r.Stand("Interior/FridgeShut", -24, -393.4, Way::East);
	r.On(row, "Interior/KettleElectric", -150, 20, 91, 20);
	r.On(row, "Interior/CoffeeMachineHome", -128, 22, 91);
	r.On(row, "Interior/PlateStack", 60, 24, 91);
	r.On(row, "Interior/PotSmall", 26, 30, 91.6, 10);
	const Frame table = r.Stand("Interior/DiningTableWood", -128, 96, Way::North);
	for (const double at : {-48.0, 40.0})
	{
		r.Stand("Interior/DiningChairShell", RoomKit::Turned(table, {at, 66, 0}, Pi + r.Some(-0.3, 0.3)));
		r.Stand("Interior/DiningChairShell", RoomKit::Turned(table, {at + 6, -64, 0}, r.Some(-0.3, 0.3)));
	}
	r.On(table, "Interior/LaptopOpen", -46, -16, 75, 176);
	r.On(table, "Interior/PapersLoose", 24, 6, 75, 30);
	r.On(table, "Interior/MugA", -8, -18, 75, 60);
	r.On(table, "Interior/FruitBowl", 58, 8, 75);
	Pendant(r, "Interior/PendantGlass", -128, 60, 166);
	Pendant(r, "Interior/PendantGlass", -128, 132, 166);
	const Frame board = r.Stand("Interior/SideboardWood", -270, 393.5, Way::West);
	r.On(board, "Interior/LampTable", -56, 24, 94);
	r.On(board, "Interior/BooksRowD", 50, 36, 94);
	r.Hang("Props/PictureRouen", -240, 394, 178, Way::West);
	r.CeilingLamp("Interior/CeilingLampFlat", -300, 0);
	r.CeilingLamp("Interior/CeilingLampFlat", -850, 0);
	r.Put("Props/Plant", -46, 350, Way::West);
	r.Hang("Interior/SwitchDouble", -6, -170, 106, Way::South);
	r.Hang("Interior/SocketDouble", -620, 394, 28, Way::West);
	r.Below("Interior/SmokeDetector", -620, 0);

	// They took nothing with them.
	r.Put("Interior/ShoesChild", -60, -170, Way::North, 30);
	r.Put("Interior/ShoesWomen", -40, -140, Way::South, 8);
	r.Put("Interior/JacketChair", RoomKit::Turned(table, {-48, 78, 78}, Pi));
	ShakenWall(r, -600, -394, Way::East, 260);
	ShakenWall(r, -480, 394, Way::West, 200);
	r.OnCeiling("Marks/CrackB", -700, -100, 250, 110, 30);
	r.OnFloor("Marks/DustSpread", -640, -260, 250, 250, 0, 0.8);
}

/** The bedroom behind it: x -1200 to -100, y 400 to 1200. */
inline void SecondBedroom(RoomKit& r)
{
	RoomLook look;
	look.Walls = "WallpaperLeaves";
	look.Floor = "FloorOak";
	r.Room(-1200, 400, 0, 1200, look);
	RoomLook way = look;
	way.Walls = "PaintWarm";
	way.Floor = "FloorOak";
	r.Room(0, 800, 1200, 1200, way);
	LineWindows(r, Way::North, 400, 1200, look.Walls);
	LineWindows(r, Way::West, -1200, 0, look.Walls);
	LineWindows(r, Way::West, 0, 1200, "PaintWarm");
	LineWindows(r, Way::South, 800, 1200, "PaintWarm");
	for (const double y : {510.0, 690.0, 910.0, 1090.0})
	{
		DressWindow(r, {-1175, y, Way::North}, {"Interior/CurtainOpen", y < 700 ? "Interior/CurtainSheer" : nullptr, {0.70, 0.62, 0.66}, y > 600 && y < 1000});
	}
	r.Put("Interior/RugPersianBlue", -960, 640, Way::North);
	const Frame bed = r.Stand("Interior/BedDoubleMessy", -1172, 640, Way::North);
	for (const double side : {-1.0, 1.0})
	{
		const Frame stand = r.Stand("Interior/Nightstand", -1173, 640 + side * 128, Way::North);
		r.On(stand, "Interior/LampBedside", 0, 22, 61);
		r.On(stand, side > 0 ? "Interior/BookOpen" : "Interior/MugA", 10, 34, 61, 20);
	}
	r.On(bed, "Interior/BookFaceDown", 40, 120, 60, 30);
	r.Stand("Interior/WardrobeOpen", -470, 407, Way::East);
	r.Stand("Interior/WardrobeShut", -350, 407, Way::East);
	r.Put("Interior/ShirtDropped", -520, 610, Way::East, 40);
	r.Put("Interior/JeansDropped", -640, 700, Way::East, 100);
	r.Put("Interior/SocksPair", -720, 560, Way::East, 10);
	const Frame dresser = r.Stand("Interior/DresserWide", -700, 1168, Way::West);
	r.On(dresser, "Interior/LampTableB", -56, 24, 85);
	r.On(dresser, "Interior/HatA", 30, 26, 85, 20);
	r.Hang("Interior/MirrorRound", -700, 1174, 160, Way::West);
	r.Stand("Interior/BedChild", -1172, 1040, Way::North);
	r.Stand("Interior/BookcaseLow", -960, 1172, Way::West);
	r.Stand("Interior/ArmchairHotel", -420, 1090, Way::West, 30);
	r.CeilingLamp("Interior/CeilingLampFlat", -720, 720);
	r.Hang("Interior/SwitchLight", -780, 406, 106, Way::East);
	ShakenWall(r, -600, 1174, Way::West, 240);
	r.Put("Interior/PlasterPileSmall", -180, 1060, Way::West);
	r.OnFloor("Marks/DustSpread", -120, 980, 250, 250);
	r.OnFloor("Marks/DustFootprints", -330, 820, 100, 250, 60);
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
	r.Hang("Interior/Extinguisher", 870, 700, 92, Way::South);
	r.Hang("Interior/CallPoint", 870, 640, 140, Way::South);
	r.Below("Interior/SmokeDetector", 700, 600);
	r.CeilingLamp("Interior/LightPanel60", 640, 600, false, 0, 56, 56);
	r.CeilingLamp("Interior/LightPanel60", -780, -700, false, 0, 56, 56);
	r.Hang("Interior/FireHoseCabinet", -406, -600, 110, Way::South);
	r.Put("Interior/PapersLoose", 700, 720, Way::South, 40);
	ShakenWall(r, 700, 406, Way::East, 200);
	ShakenWall(r, -900, -406, Way::West, 300);
}

/** Behind the kitchen everything burns. */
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
	r.OnFloor("Marks/ScorchFloor", 900, -950, 260, 260);
	r.OnFloor("Marks/ScorchFloor", 560, -960, 220, 220, 40);
	r.OnFloor("Marks/AshScatter", 760, -1050, 200, 200);
}

inline void FurnishFlats(RoomKit& r)
{
	FirstLivingRoom(r);
	FirstKitchen(r);
	FirstBathroom(r);
	FlatsHall(r);
	SecondLivingRoom(r);
	SecondBedroom(r);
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
