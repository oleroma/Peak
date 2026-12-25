// Birch, storey 22: a hotel. A long corridor, a suite whose guests had packed, a room where somebody was asleep, one that was just
// being made, the lifts, and a lounge along the windows that has fallen in.
//
// Paused and not in the game yet: BuildHotel in CityLayout.h does not call it. To switch it on, BuildHotel needs these two lines
// after its walk nodes and before AddCollapse, and must lose its own boxes from "The corridor" on:
//
//     RoomKit kit = KitFor(Region::Birch, K);
//     Rooms::FurnishHotel(kit);
//
// The bathrooms get real doorways with it: {{-10, 90}} in the wall at x -920 and {{0, 90}} in the one at x -150.
// Still to do: numbers beside the doors, a look at every room but the corridor, all rule programs.
#pragma once

#include "Common.h"

namespace PeakCore::Rooms
{
/** The lower side of the corridor's ceiling, which hangs below the slab. */
constexpr double HotelHung = 60.0, HotelCeiling = RoomKit::StoreyTop - HotelHung - 1.5;
constexpr Vec3 HotelFrames{0.30, 0.19, 0.12};

inline RoomLook HotelLook(const char* walls, const char* floor)
{
	RoomLook look;
	look.Walls = walls;
	look.Floor = floor;
	look.Skirting = "PanelWalnut";
	look.SkirtingHigh = 10;
	return look;
}

/** A guest's door that stays shut, seen from the corridor. The wall goes on behind it, so frame and leaf stand a little out of it. */
inline void ShutGuestDoor(RoomKit& r, double x, double face, Way way, bool leaveMeAlone)
{
	const Frame at = r.At(x, face, 0, way);
	r.Stand("Interior/DoorFrame90", RoomKit::Turned(at, {0, -2.6, 0}, 0), HotelFrames, {1.045, 1, 1.005});
	r.Board("BlackPlastic", at, {-46, 0, 0}, {46, 0.9, 211});
	r.Stand("Interior/DoorHotel", RoomKit::Turned(at, {-45, 1.0, 0}, 0));
	if (leaveMeAlone)
	{
		r.Board("PaintClay", RoomKit::Leaning(RoomKit::Turned(at, {37, 9.2, 101}, 0), 4), {-4, 0, -23}, {4, 0.3, 0});
	}
}

/** The corridor, x -1200 to 1200, y -400 to -190. */
inline void HotelCorridor(RoomKit& r)
{
	RoomLook look = HotelLook("WallpaperDiamond", "CarpetHotel");
	look.Lower = "PanelWalnut";
	look.LowerTo = 96;
	look.Hung = HotelHung;
	r.Room(-1200, -400, 1200, -190, look);
	r.Board("PaintWhite", {906, -191, HotelCeiling}, {1175, -189, RoomKit::StoreyTop}); // the lounge behind it is higher

	// Guests' doors. What they put out in the evening is still there.
	ShutGuestDoor(r, 150, -394, Way::East, false);
	ShutGuestDoor(r, 480, -394, Way::East, true);
	ShutGuestDoor(r, 960, -394, Way::East, false);
	r.Put("Interior/Newspaper", 164, -364, Way::East, 9);
	const Frame tray = r.At(572, -366, RoomKit::Ground, Way::East, 7);
	r.Board("SteelPanel", tray, {-31, -21, 0}, {31, 21, 1.6});
	r.On(tray, "Interior/PlaceSettingUsed", 5, 1, 1.6);
	r.On(tray, "Interior/BottleWine", 26, -13, 1.6);
	r.Put("Interior/ShoesMen", 1012, -374, Way::East, 172);

	// Whoever was cleaning left everything.
	const Frame cart = r.Stand("Interior/ServingTrolley", -262, -368, Way::East, 3);
	r.On(cart, "Interior/TowelStack", -18, 1, 74, 4, {0.96, 0.96, 0.98});
	r.On(cart, "Interior/PaperTowel", 9, -9, 74);
	r.On(cart, "Interior/BottlesBath", 24, 6, 74, 100);
	r.On(cart, "Interior/BlanketFolded", -10, 0, 30, 3, {0.95, 0.95, 0.96});
	r.On(cart, "Interior/TowelStack", 20, 1, 30, -5);
	r.Stand("Interior/LaundryBasket", -338, -365, Way::East, 16);
	r.Put("Interior/BlanketThrown", r.At(-332, -362, 47, Way::East, 40), {0.96, 0.96, 0.97});
	r.Put("Interior/TowelDropped", -196, -328, Way::East, 35, {0.96, 0.96, 0.98});

	// The linen cupboard is as good as a wall to stand behind.
	r.Stand("Interior/WardrobeShut", r.At(375, -196.5, 0, Way::West), {1, 1, 1}, {0.75, 0.70, 0.90});

	// Along the walls.
	const Frame console = r.Stand("Interior/ConsoleTable", -496, -393.5, Way::East);
	r.On(console, "Interior/LampTableB", -38, 20, 74);
	r.On(console, "Interior/MagazinesPile", 8, 22, 74, 14);
	r.On(console, "Interior/PhoneDesk", 42, 18, 74, 8);
	r.Hang("Interior/MirrorRound", -496, -394, 158, Way::East);
	for (const double x : {-1010.0, -615.0, -170.0, 118.0, 505.0, 790.0})
	{
		r.Hang("Interior/LampWall", x, -196, 186, Way::West);
	}
	for (const double x : {-800.0, 315.0, 720.0})
	{
		r.Hang("Interior/LampWall", x, -394, 186, Way::East);
	}
	r.Hang("Props/PictureVenice", -520, -196, 162, Way::West);
	r.Hang("Props/PictureNortheaster", -330, -196, 162, Way::West);
	r.Put("Props/PictureOxbow", RoomKit::Leaning(r.At(250, -196.4, 160, Way::West), -7));
	r.Hang("Props/PictureEjiri", -960, -394, 162, Way::East);
	r.Hang("Props/PictureRouen", -96, -394, 166, Way::East);
	r.Hang("Interior/FireHoseCabinet", -1096, -394, 112, Way::East);
	r.Hang("Interior/CallPoint", -1034, -394, 138, Way::East);
	r.Hang("Interior/Extinguisher", 60, -394, 78, Way::East);
	r.Hang("Interior/SignExitWall", -650, -394, 238, Way::East);
	r.Below("Interior/SignExit", 730, -295, HotelCeiling, 90);
	r.Hang("Interior/SocketDouble", 700, -394, 26, Way::East);
	r.Hang("Interior/Socket", -420, -196, 26, Way::West);

	// Overhead.
	for (const double x : {-900.0, -430.0, 150.0, 610.0})
	{
		r.CeilingLamp("Interior/CeilingLampFlat", x, -295, true, 0, 40, 40, HotelCeiling);
	}
	for (const double x : {-1060.0, -690.0, -270.0, 330.0, 860.0})
	{
		r.Below("Interior/SprinklerHead", x, -302, HotelCeiling);
	}
	r.Below("Interior/SmokeDetector", -560, -286, HotelCeiling);
	r.Below("Interior/SmokeDetector", 455, -288, HotelCeiling);
	r.Below("Interior/VentCeiling", -140, -296, HotelCeiling);
	r.Below("Interior/SpeakerCeiling", 270, -262, HotelCeiling);

	// The window at the quiet end, with a bench.
	DressWindow(r, {-1175, -290, Way::North, 150, 90, 273}, {"Interior/CurtainOpen", "Interior/CurtainSheer", {0.62, 0.50, 0.38}, false});
	r.Stand("Interior/BenchHall", -1173, -290, Way::North);
	r.Put("Props/Plant", -1128, -372, Way::North);

	// Years of suitcases, and one bad evening.
	r.OnFloor("Marks/WearPath", -100, -296, 1900, 90, 0, 0.5, 9.5);
	r.OnWall("Marks/ScuffsB", -250, -196, 58, Way::West, 130, 45, 0.6);
	r.OnWall("Marks/ScuffsA", 260, -394, 28, Way::East, 90, 50, 0.6);
	r.OnWall("Marks/DirtSkirting", 330, -394, 22, Way::East, 200, 35, 0.4);
	ShakenWall(r, -260, -196, Way::West, 240, false);
	ShakenWall(r, 780, -394, Way::East, 200, false);
	ShakenWall(r, 240, -196, Way::West, 200, false);
	r.OnWall("Marks/CrackA", 744, -394, 200, Way::East, 90, 150, 0.9);
	r.OnWall("Marks/CrackCorner", -10, -196, 236, Way::West, 100, 74);
	r.OnCeiling("Marks/CrackB", -330, -290, 250, 110, 6, 1, HotelCeiling);
	r.OnCeiling("Marks/StainCeilingB", 480, -330, 120, 80, 0, 0.9, HotelCeiling);

	// Towards the end where the glass is gone it gets worse.
	r.OnCeiling("Marks/PlasterOff", 900, -290, 130, 130, 30, 1, HotelCeiling);
	r.Put("Interior/PlasterChunks", 884, -270, Way::East, 20);
	r.Put("Interior/PlasterPileSmall", 846, -218, Way::East, 60);
	r.OnFloor("Marks/DustSpread", 880, -280, 250, 200, 0, 0.9);
	r.OnFloor("Marks/DustFootprints", 700, -290, 100, 250, 88, 0.8);
	r.Put("Interior/PapersLoose", 770, -318, Way::East, 50);
	r.Put("Interior/CeilingPanelsFallen", 1080, -232, Way::East, 15);
	r.OnFloor("Marks/GlassScatter", 1100, -330, 150, 150, 40);
}

/** The bathroom of the suite: x -1200 to -920, y -190 to 60. */
inline void SuiteBathroom(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintWhite";
	look.Lower = "TilesBath";
	look.LowerTo = 212;
	look.Floor = "FloorHexagon";
	look.Skirting = nullptr;
	look.Hung = 80;
	r.Room(-1200, -190, -920, 60, look);
	const double high = RoomKit::StoreyTop - look.Hung - 1.5;
	r.Stand("Interior/ShowerCabin", -1116, -183, Way::East);
	const Frame basin = r.Stand("Interior/BasinCabinet", r.At(-984, -183.4, 0, Way::East));
	r.On(basin, "Interior/ToothbrushCup", -29, 13, 84);
	r.On(basin, "Interior/BottlesBath", 26, 10, 84);
	r.Hang("Interior/MirrorCabinet", -984, -184, 162, Way::East);
	r.Stand("Interior/Toilet", -1162.4, -2, Way::North);
	r.Hang("Interior/ToiletPaper", -1108, 54, 74, Way::West);
	r.Hang("Interior/TowelRail", -926, -118, 130, Way::South);
	r.Put("Interior/BathMat", -1112, -62, Way::East, 4);
	r.Put("Interior/TowelDropped", -1006, -84, Way::East, 22, {0.96, 0.96, 0.98});
	r.CeilingLamp("Interior/CeilingLampFlat", -1036, -60, true, 0, 40, 40, high);
	r.Hang("Interior/SwitchLight", -914, 48, 106, Way::North);
	r.Below("Interior/VentCeiling", -1090, 10, high);
}

/** The suite: x -1200 to -400, y -190 to 400, without its bathroom. They had packed. */
inline void HotelSuite(RoomKit& r)
{
	const RoomLook look = HotelLook("PaintWarm", "CarpetBeige");
	r.Room(-920, -190, -400, 60, look);
	r.Room(-1200, 60, -400, 400, look);
	r.Board("WallpaperDamask", {-1174, 393.2, 10}, {-406, 393.9, RoomKit::StoreyTop - 1}); // behind the bed
	for (const double y : {110.0, 290.0})
	{
		DressWindow(r, {-1175, y, Way::North}, {"Interior/CurtainOpen", y > 200 ? "Interior/CurtainSheer" : nullptr, {0.56, 0.50, 0.44}, true});
	}

	const Frame bed = r.Stand("Interior/BedHotel", -985, 393, Way::West);
	const Frame left = r.Stand("Interior/NightstandHotel", -836, 393, Way::West), right = r.Stand("Interior/NightstandHotel", -1134, 393, Way::West);
	r.On(left, "Interior/LampBedside", -4, 22, 58);
	r.On(left, "Interior/PhoneDesk", 12, 32, 58, 12);
	r.On(right, "Interior/LampBedside", 4, 22, 58);
	r.On(right, "Interior/BookOpen", -8, 34, 58, 24);
	r.On(bed, "Interior/ShirtDropped", 46, 128, 60, 30);
	r.On(bed, "Interior/HatA", -52, 170, 62, 40);
	r.Hang("Props/PictureVenice", -985, 393, 184, Way::West);
	const Frame rack = r.Stand("Interior/LuggageRack", -742, 370, Way::West);
	r.Put("Props/Suitcase", RoomKit::Tipped(RoomKit::Turned(rack, {-33, 0, 65}, Pi * 0.5), 90));
	r.Put("Props/Suitcase", -690, 366, Way::West, 14, {0.45, 0.40, 0.36});

	// What the bed looks at.
	const Frame media = r.Stand("Interior/MediaCabinet", -1034, 66.5, Way::East);
	r.On(media, "Props/Television", 0, 12, 58);
	r.On(media, "Interior/MagazinesPile", -70, 22, 58, 12);
	r.On(media, "Interior/GlassWater", 72, 24, 58);

	// A corner to sit in, with drinks.
	r.Put("Interior/RugModern", -596, -40, Way::East, 90);
	const Frame sofa = r.Stand("Interior/SofaTwo", -596, -183, Way::East);
	r.On(sofa, "Interior/CushionA", 52, 24, 44, 10, {0.62, 0.40, 0.20});
	r.On(sofa, "Interior/JacketChair", -44, 26, 84, 8);
	const Frame low = r.Stand("Interior/CoffeeTableRound", -600, -18, Way::East, 25);
	r.On(low, "Interior/MugA", 12, 14, 36, 80);
	r.On(low, "Interior/MugB", -17, -4, 36, 210);
	r.On(low, "Interior/Newspaper", 6, -14, 36, 33);
	r.Stand("Interior/LampFloor", -466, -140, Way::South);
	const Frame bar = r.Stand("Interior/BarFridge", -406.5, -38, Way::South);
	r.On(bar, "Interior/CoffeeMachineHome", -26, 26, 88);
	r.On(bar, "Interior/IceBucket", 22, 26, 88, 20);
	r.On(bar, "Interior/GlassWine", 2, 36, 88);
	const Frame desk = r.Stand("Interior/DeskHome", -406.5, 92, Way::South);
	r.On(desk, "Interior/LampDesk", 44, 20, 76, -30);
	r.On(desk, "Interior/PapersLoose", -14, 26, 76, 12);
	r.On(desk, "Interior/NotebookPen", 16, 30, 76, -18);
	r.Stand("Interior/ChairDesk", -494, 104, Way::North, 26);
	r.Hang("Interior/MirrorHall", -406, 92, 158, Way::South);

	// By the doors.
	r.Stand("Interior/WardrobeShut", r.At(-913.5, -124, 0, Way::North), {1, 1, 1}, {1, 0.8, 1});
	const Frame board = r.Stand("Interior/SideboardWood", -562, 393, Way::West);
	r.On(board, "Interior/LampTable", 50, 22, 94);
	r.On(board, "Interior/FruitBowl", -6, 26, 94);
	r.On(board, "Interior/BottleWine", -38, 20, 94);
	r.On(board, "Interior/MailPile", -56, 32, 94, -14);
	r.Hang("Props/PictureSunflowers", -562, 393, 186, Way::West);
	r.CeilingLamp("Interior/CeilingLampFlat", -800, -110);
	r.CeilingLamp("Interior/CeilingLampFlat", -640, 200);
	r.Hang("Interior/SwitchDouble", -700, -184, 106, Way::East);
	r.Hang("Interior/Thermostat", -676, -184, 146, Way::East);
	r.Hang("Interior/VentWall", -800, -184, 262, Way::East);
	r.Hang("Interior/SocketDouble", -406, 24, 26, Way::South);
	r.Below("Interior/SmokeDetector", -760, 60);
	r.Put("Interior/ShoesWomen", -876, -30, Way::North, 24);
	r.Put("Interior/PapersLoose", -700, 190, Way::North, 70);

	ShakenWall(r, -600, 393, Way::West, 200, false);
	r.OnWall("Marks/CrackA", -640, -184, 250, Way::East, 90, 150, 0.8);
	r.OnCeiling("Marks/CrackB", -820, 200, 250, 110, 24);
	r.OnFloor("Marks/WearPath", -790, 0, 380, 90, 82, 0.45, 1.9);
	r.OnWall("Marks/HandsDoor", -706, -184, 108, Way::East, 60, 70, 0.5);
}

/** The bathroom of the second room: x -400 to -150, y -190 to 60. */
inline void SecondHotelBathroom(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintWhite";
	look.Lower = "TilesBath";
	look.LowerTo = 212;
	look.Floor = "FloorHexagon";
	look.Skirting = nullptr;
	look.Hung = 80;
	r.Room(-400, -190, -150, 60, look);
	const double high = RoomKit::StoreyTop - look.Hung - 1.5;
	const Frame tub = r.Stand("Interior/Bathtub", -393.4, -96, Way::North);
	r.On(tub, "Interior/BottlesBath", 68, 8, 68);
	const Frame basin = r.Stand("Interior/BasinCabinet", r.At(-226, -183.4, 0, Way::East));
	r.On(basin, "Interior/ToothbrushCup", 29, 13, 84);
	r.On(basin, "Interior/BottlesBath", -24, 10, 84, 14);
	r.Hang("Interior/MirrorCabinet", -226, -184, 162, Way::East);
	r.Stand("Interior/Toilet", -298, 53.4, Way::West);
	r.Hang("Interior/ToiletPaper", -254, 54, 74, Way::West);
	r.Hang("Interior/TowelRail", -156, -112, 130, Way::South);
	r.Put("Interior/BathMat", -286, -110, Way::North, 3);
	r.Put("Interior/TowelDropped", -236, -44, Way::North, 60, {0.96, 0.96, 0.98});
	r.CeilingLamp("Interior/CeilingLampFlat", -262, -66, true, 0, 40, 40, high);
	r.Hang("Interior/SwitchLight", -144, 56, 106, Way::North);
	r.OnWall("Marks/CrackStair", -330, -184, 130, Way::East, 120, 92, 0.8);
}

/** The second room: x -400 to 400, y -190 to 400, without its bathroom. Somebody was asleep. */
inline void SecondHotelRoom(RoomKit& r)
{
	const RoomLook look = HotelLook("PaintWarm", "CarpetBeige");
	r.Room(-150, -190, 400, 60, look);
	r.Room(-400, 60, 400, 400, look);
	r.Board("PaintGreenDeep", {-394, 393.2, 10}, {394, 393.9, RoomKit::StoreyTop - 1});

	r.Put("Interior/RugPersianBlue", 66, 196, Way::West);
	const Frame bed = r.Stand("Interior/BedDoubleMessy", 60, 393, Way::West);
	r.On(bed, "Interior/BookFaceDown", -42, 118, 57, 30);
	const Frame left = r.Stand("Interior/NightstandHotel", 194, 393, Way::West), right = r.Stand("Interior/NightstandHotel", -62, 393, Way::West);
	r.On(left, "Interior/LampBedside", -4, 22, 58);
	r.On(left, "Interior/GlassWater", 14, 32, 58);
	r.On(right, "Interior/LampBedside", 4, 22, 58);
	r.On(right, "Interior/PhoneDesk", -10, 32, 58, -20);
	r.Hang("Props/PictureNortheaster", 66, 393, 186, Way::West);
	r.Put("Interior/ShoesMen", 6, 138, Way::East, 30);
	r.Put("Interior/JeansDropped", 206, 236, Way::East, 60);
	r.Put("Interior/SocksPair", 150, 118, Way::East, 15);
	r.Put("Interior/HoodieFloor", -150, 338, Way::East, 110);

	const Frame media = r.Stand("Interior/MediaCabinet", 112, -183.5, Way::East);
	r.On(media, "Props/Television", 0, 12, 58);
	r.On(media, "Interior/KettleElectric", 68, 22, 58, 20);
	r.On(media, "Interior/MugA", 50, 30, 58, 130);
	r.Stand("Interior/WardrobeOpen", 393.5, 292, Way::South);
	const Frame desk = r.Stand("Interior/DeskHome", 393.5, 136, Way::South);
	r.On(desk, "Interior/LaptopOpen", 4, 24, 76, 172);
	r.On(desk, "Interior/LampDesk", 46, 18, 76, -24);
	r.On(desk, "Interior/TakeawayBox", -40, 26, 76, 20);
	r.Stand("Interior/ChairDesk", 302, 146, Way::North, -34);
	r.Hang("Interior/MirrorHall", 394, 136, 158, Way::South);
	const Frame arm = r.Stand("Interior/ArmchairHotel", 348, 10, Way::South, 18);
	r.On(arm, "Interior/JacketChair", 0, -30, 84, 180);
	r.Put("Props/Suitcase", -336, 86, Way::East, 8);
	r.Put("Interior/Backpack", -372, 118, Way::North, 20);
	r.Put("Props/Plant", -352, 352, Way::West);

	r.CeilingLamp("Interior/CeilingLampFlat", -60, -130);
	r.Hang("Interior/SwitchDouble", 14, -184, 106, Way::East);
	r.Hang("Interior/Thermostat", 206, -184, 146, Way::East);
	r.Hang("Interior/VentWall", -60, -184, 262, Way::East);
	r.Hang("Interior/SocketDouble", 250, -184, 26, Way::East);
	r.Below("Interior/SmokeDetector", 40, 60);
	r.Hang("Interior/WallHooks", -144, -132, 172, Way::North);
	r.Hang("Interior/CoatHook", -144, -126, 166, Way::North);

	ShakenWall(r, 280, -184, Way::East, 200);
	ShakenWall(r, -270, 393, Way::West, 200);
	r.OnCeiling("Marks/CrackB", 80, 160, 250, 110, -18);
	r.Put("Interior/PlasterChunks", 270, 330, Way::East, 50);
	r.OnFloor("Marks/WearPath", -60, 0, 340, 90, 86, 0.45, 1.7);
}

/** The third room: x 400 to 900, y -190 to 400. It was just being made. */
inline void ThirdHotelRoom(RoomKit& r)
{
	r.Room(400, -190, 900, 400, HotelLook("PaintWarm", "CarpetBeige"));
	r.Board("WallpaperGrass", {893.2, -184, 10}, {893.9, 224, RoomKit::StoreyTop - 1});

	const Frame bed = r.Stand("Interior/BedHotel", 893, 40, Way::South);
	r.On(bed, "Interior/BlanketThrown", 44, 156, 61, 20, {0.96, 0.96, 0.97});
	r.On(bed, "Interior/TowelStack", -48, 176, 62, 12);
	r.On(bed, "Interior/BlanketFolded", -40, 120, 62, -6, {0.95, 0.95, 0.96});
	const Frame left = r.Stand("Interior/NightstandHotel", 893, 189, Way::South), right = r.Stand("Interior/NightstandHotel", 893, -109, Way::South);
	r.On(left, "Interior/LampBedside", -4, 22, 58);
	r.On(right, "Interior/LampBedside", 4, 22, 58);
	r.On(right, "Interior/PhoneDesk", -12, 32, 58, 14);
	r.Hang("Props/PictureOxbow", 893, 40, 184, Way::South);
	r.Stand("Interior/WardrobeOpen", 776, -183.5, Way::East);

	const Frame media = r.Stand("Interior/MediaCabinet", 406.5, 64, Way::North);
	r.On(media, "Props/Television", 0, 12, 58);
	r.On(media, "Interior/BooksRowB", 70, 30, 58);
	const Frame desk = r.Stand("Interior/DeskHome", 406.5, 238, Way::North);
	r.On(desk, "Interior/LampDesk", -46, 18, 76, 24);
	r.On(desk, "Interior/TowelStack", 34, 26, 76, 8);
	r.Stand("Interior/ChairDesk", 486, 226, Way::South, 38);
	r.Hang("Interior/MirrorHall", 406, 238, 158, Way::North);
	r.Stand("Interior/ArmchairHotel", 452, 352, Way::West, -34);
	r.Stand("Interior/LaundryBasket", 772, 364, Way::West, 10);
	r.Put("Interior/BlanketThrown", r.At(768, 360, 47, Way::West, 70), {0.96, 0.96, 0.97});
	r.Put("Interior/TowelDropped", 700, 344, Way::West, 25, {0.96, 0.96, 0.98});
	r.Stand("Interior/BinKitchen", 560, -160, Way::East, 12);

	r.CeilingLamp("Interior/CeilingLampFlat", 640, -120);
	r.CeilingLamp("Interior/CeilingLampFlat", 640, 220);
	r.Hang("Interior/SwitchDouble", 712, -184, 106, Way::East);
	r.Hang("Interior/Thermostat", 540, -184, 146, Way::East);
	r.Hang("Interior/VentWall", 640, -184, 262, Way::East);
	r.Hang("Interior/SocketDouble", 406, 172, 26, Way::North);
	r.Below("Interior/SmokeDetector", 600, 60);
	r.Hang("Props/PictureCypresses", 500, 394, 172, Way::West);

	ShakenWall(r, 800, 394, Way::West, 180);
	ShakenWall(r, 500, -184, Way::East, 180, false);
	r.OnFloor("Marks/DustSpread", 830, 300, 200, 200, 30, 0.8);
	r.OnFloor("Marks/DustFootprints", 740, 286, 100, 250, 90, 0.8);
	r.OnCeiling("Marks/CrackB", 760, 260, 250, 110, 40);
}

/** The lounge along the windows: x 900 to 1200, y -190 to 800. A piece of the storey above lies in it. */
inline void HotelLounge(RoomKit& r)
{
	RoomLook look = HotelLook("WallpaperDiamond", "CarpetHotel");
	look.Lower = "PanelWalnut";
	look.LowerTo = 96;
	r.Room(900, -190, 1200, 800, look);
	for (const double y : {290.0, 510.0, 690.0})
	{
		DressWindow(r, {1175, y, Way::South}, {y < 400 ? "Interior/CurtainTorn" : "Interior/CurtainOpen", nullptr, {0.62, 0.50, 0.38}, true});
	}

	// Who came for a last drink sat here.
	const Frame first = r.Stand("Interior/ArmchairLeather", 1112, 553, Way::South, -14);
	r.On(first, "Interior/CushionPattern", 0, -16, 44, 6);
	const Frame side = r.Stand("Interior/SideTableWood", 1124, 642, Way::South);
	r.On(side, "Interior/LampTable", 6, -8, 59);
	r.On(side, "Interior/GlassShort", -14, 14, 59);
	r.On(side, "Interior/GlassWine", 4, 20, 59);
	const Frame console = r.Stand("Interior/ConsoleTable", 906.5, 440, Way::North);
	r.On(console, "Interior/LampTableB", 36, 20, 74);
	r.On(console, "Interior/BottlesRow", -18, 18, 74);
	r.Hang("Props/PictureMatterhorn", 906, 440, 172, Way::North);
	r.Hang("Interior/LampWall", 906, 720, 186, Way::North);
	r.Put("Props/Plant", 1140, 764, Way::West);
	r.Put("Interior/ArmchairLeather", RoomKit::Tipped(r.At(948, -84, 38, Way::East, 60), 84)); // thrown over when the ceiling came
	r.CeilingLamp("Interior/CeilingLampFlat", 1040, 600);
	r.Below("Interior/SmokeDetector", 1000, 480);

	// What came down with the slab, and the fire behind it.
	r.Stand("Interior/PlasterPileLarge", 988, -12, Way::East, 12);
	r.Put("Interior/PlasterSheet", 936, 40, Way::East, 70);
	r.Put("Interior/CeilingPanelsFallen", 1100, -110, Way::East, 40);
	r.Put("Interior/GlassHeap", 1172, -100, Way::South);
	r.Put("Interior/PlasterPileSmall", 948, 220, Way::East, 130);
	r.Put("Interior/PlasterChunks", 990, 300, Way::East, 20);
	r.OnFloor("Marks/DustSpread", 1020, -110, 250, 250, 20);
	r.OnFloor("Marks/DustSpread", 1000, 300, 250, 250, 70, 0.9);
	r.OnFloor("Marks/DustFootprints", 1010, 400, 100, 250, 8, 0.8);
	r.OnFloor("Marks/ScorchFloor", 1064, 222, 230, 200, 20);
	r.OnFloor("Marks/AshScatter", 1040, 270, 200, 200, 45);
	r.OnCeiling("Marks/SootCeiling", 1050, 230, 270, 300);
	r.OnWall("Marks/SootStreaks", 906, 130, 190, Way::North, 170, 260);
	r.OnWall("Marks/SootCorner", 906, 366, 250, Way::North, 110, 160, 0.8);
	r.OnWall("Marks/CrackA", 906, 700, 240, Way::North, 90, 150, 0.8);
	ShakenWall(r, 906, 440, Way::North, 200, false);
	ShakenWall(r, 1040, 794, Way::West, 240);
}

/** Both landings with the lifts. */
inline void HotelLandings(RoomKit& r)
{
	RoomLook look = HotelLook("WallpaperGrass", "FloorMarble");
	look.Lower = "PanelWalnut";
	look.LowerTo = 96;
	r.Room(-1200, -800, -400, -400, look);
	r.Room(400, 400, 900, 800, look);

	// The one by which they come up.
	for (const double x : {-930.0, -750.0})
	{
		r.Stand("Interior/LiftDoorsShut", x, -793.6, Way::East);
		r.Hang("Interior/LiftIndicator", x, -794, 246, Way::East);
	}
	r.Hang("Interior/LiftPanel", -840, -794, 112, Way::East);
	for (const double y : {-690.0, -510.0})
	{
		DressWindow(r, {-1175, y, Way::North}, {"Interior/CurtainOpen", nullptr, {0.62, 0.50, 0.38}, true});
	}
	r.Put("Interior/RugPersian", -1010, -590, Way::North);
	const Frame sofa = r.Stand("Interior/SofaLeather", -1154, -596, Way::North);
	r.On(sofa, "Interior/CushionPattern", 78, 26, 44, -8);
	r.On(sofa, "Interior/HatA", -40, 44, 45, 30);
	const Frame low = r.Stand("Interior/CoffeeTableRound", -1002, -590, Way::East, 10);
	r.On(low, "Interior/Newspaper", -8, 10, 36, 28);
	r.On(low, "Interior/MugA", 16, -10, 36, 50);
	r.On(low, "Interior/MagazinesPile", 4, -20, 36, -30);
	r.Stand("Interior/ArmchairHotel", -958, -462, Way::West, 16);
	r.Stand("Interior/LampFloor", -1116, -446, Way::North, 20);
	r.Put("Props/Plant", -1130, -754, Way::East);
	const Frame console = r.Stand("Interior/ConsoleTable", -496, -406.5, Way::West);
	r.On(console, "Interior/LampTableB", 34, 20, 74);
	r.On(console, "Interior/MenuCard", -8, 20, 74, 8);
	r.On(console, "Interior/MailPile", -38, 22, 74, 20);
	r.Hang("Interior/MirrorRound", -496, -406, 158, Way::West);
	r.Hang("Interior/SignExitWall", -1040, -406, 236, Way::West);
	r.Hang("Interior/CallPoint", -770, -406, 138, Way::West);
	r.Hang("Interior/Extinguisher", -820, -406, 78, Way::West);
	r.Hang("Props/PictureOxbow", -1050, -406, 164, Way::West);
	r.CeilingLamp("Interior/CeilingLampFlat", -700, -600);
	r.CeilingLamp("Interior/CeilingLampFlat", -1010, -600);
	r.Below("Interior/SmokeDetector", -860, -560);
	r.Put("Interior/ShoeLost", -640, -520, Way::West, 40);
	r.Put("Interior/PapersLoose", -760, -690, Way::East, 60);
	ShakenWall(r, -600, -794, Way::East, 200);
	r.OnFloor("Marks/DustFootprints", -640, -500, 100, 250, 4, 0.7);
	r.OnCeiling("Marks/CrackB", -900, -700, 250, 110, 14);
	r.OnWall("Marks/HandsDoor", -840, -794, 112, Way::East, 60, 70, 0.6);

	// The one by which they leave.
	r.Stand("Interior/LiftDoorsShut", 560, 793.6, Way::West);
	r.Hang("Interior/LiftIndicator", 560, 794, 246, Way::West);
	r.Hang("Interior/LiftPanel", 650, 794, 112, Way::West);
	const Frame board = r.Stand("Interior/SideboardWood", 794, 793, Way::West);
	r.On(board, "Interior/LampTable", -48, 24, 94);
	r.On(board, "Interior/PlateStack", 20, 26, 94);
	r.On(board, "Interior/BowlStack", 52, 24, 94);
	r.Hang("Props/PictureChrysanthemums", 770, 794, 166, Way::West);
	r.Hang("Props/PictureIrises", 818, 794, 166, Way::West);
	const Frame trolley = r.Stand("Interior/ServingTrolley", 866, 466, Way::South, 7);
	r.On(trolley, "Interior/PlaceSettingUsed", -8, 0, 74, 10);
	r.On(trolley, "Interior/BreadBasket", 24, 4, 74, 70);
	r.On(trolley, "Interior/PlateStack", -14, 0, 30);
	r.Hang("Interior/Extinguisher", 460, 406, 78, Way::East);
	r.Hang("Interior/CallPoint", 494, 406, 138, Way::East);
	r.Hang("Interior/SignExitWall", 640, 406, 238, Way::East);
	r.CeilingLamp("Interior/CeilingLampFlat", 700, 600);
	r.Below("Interior/SmokeDetector", 560, 560);
	r.Put("Interior/Newspaper", 742, 520, Way::West, 30);
	r.Put("Interior/PlasterPileSmall", 850, 706, Way::West, 20);
	ShakenWall(r, 780, 406, Way::East, 160);
	ShakenWall(r, 894, 730, Way::South, 120, false);
	r.OnFloor("Marks/DustFootprints", 560, 660, 100, 250, 62, 0.7);
	r.OnCeiling("Marks/StainCeiling", 830, 460, 90, 90);
}

inline void FurnishHotel(RoomKit& r)
{
	HotelLandings(r);
	HotelCorridor(r);
	SuiteBathroom(r);
	HotelSuite(r);
	SecondHotelBathroom(r);
	SecondHotelRoom(r);
	ThirdHotelRoom(r);
	HotelLounge(r);
	r.DoorFrames(-1200, -420, 1200, 820, "Interior/DoorFrame90", "PanelWalnut", HotelFrames);
	r.DoorLeaf("Interior/DoorHotel", -800, -190, Way::East, true, 92);
	r.DoorLeaf("Interior/DoorHotel", -60, -190, Way::East, false, 96);
	r.DoorLeaf("Interior/DoorHotel", 640, -190, Way::East, true, 90);
	r.DoorLeaf("Interior/DoorPanelWhite", -400, 270, Way::South, true, 94);
	r.DoorLeaf("Interior/DoorPanelWhite", 400, -100, Way::North, true, 95);
	r.DoorLeaf("Interior/DoorHotel", 900, 280, Way::South, true, 93);
	r.DoorLeaf("Interior/DoorHotel", 640, 400, Way::East, true, 97);
	r.DoorLeaf("Interior/DoorPanelWhite", -920, -10, Way::South, true, 88, 90);
	r.DoorLeaf("Interior/DoorPanelWhite", -150, 0, Way::South, true, 91, 90);
}
}
