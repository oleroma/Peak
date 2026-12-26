// Cedar 14, a bar with a pool hall, a small stage and a snug, 10 degrees off level. It was full when it happened: glasses on the counter,
// a set of drums that rolled off the stage, coats still on their racks. The lamps hang straight and make it plain that nothing else does.
#pragma once

#include "Common.h"
#include "Tilted.h"
#include "Toppled.h"

namespace PeakCore::Rooms
{
inline RoomLook BarLook(const char* walls, const char* lower, const char* floor = "FloorPlanksDark", const char* ceiling = "PaintCharcoal")
{
	RoomLook look;
	look.Walls = walls;
	look.Bare = walls;
	look.Lower = lower;
	look.LowerTo = lower ? 112.0 : 0.0;
	look.Floor = floor;
	look.Ceiling = ceiling;
	look.Skirting = "PanelWalnut";
	look.SkirtingHigh = 12.0;
	return look;
}

/** The entrance: coats, a bench, the stand where somebody took the names, and the rope that kept the queue in order. */
inline void BarEntrance(RoomKit& r)
{
	r.Room(-400, 740, 1200, 1200, BarLook("PaintGreenDeep", "PanelWalnut", "FloorMosaicOld"));
	LayTumbled(r, BarHall());
	r.Put("Interior/ClothesHeap", -40, 1040, Way::East, 30);
	r.Put("Interior/HoodieFloor", 90, 1060, Way::East, 120);
	r.Hang("Interior/NeonBar", -180, 746, 190, Way::East);
	HangOnNail(r, "Interior/PosterLandings", 330, 1175, 175, Way::West, 40);
	HangOnNail(r, "Interior/PosterPigeons", 100, 746, 175, Way::East, 40);
	HangOnNail(r, "Interior/PosterMira", 900, 746, 175, Way::East, 40);
	HangLamp(r, "Interior/PendantGlass", 90, 950, true, 0, 40, 40);
	HangPlumb(r, "Interior/PendantGlass", -230, 950);
	HangLamp(r, "Interior/PendantGlass", 960, 960, true, 0, 40, 40);
	r.OnFloor("Marks/GlassScatter", -60, 920, 160, 140, 20, 0.9);
	r.OnFloor("Marks/DustSpread", 640, 1000, 300, 260, 10, 0.7);
}

/** The counter with its stools, the shelves behind it, and tables down to the torn edge. */
inline void BarCounterRoom(RoomKit& r)
{
	const RoomLook look = BarLook("BrickRed", "PanelWalnut");
	r.Room(-1200, 130, -400, 1200, look);
	r.Room(-400, 130, 60, 740, look);
	r.Room(-1200, -380, -400, 130, look);
	LayTumbled(r, BarMain());
	Drift(r, {"Interior/BottlesDrift"}, 14, 260, Way::South, 380);
	Drift(r, {"Interior/BottlesDrift"}, -190, 240, Way::South, 160);
	r.Put("Interior/GlassHeap", -40, 180, Way::East, 40);
	r.Put("Interior/GlassShards", -330, 520, Way::East, 10);
	for (const double y : {330.0, 520.0})
	{
		HangPlumb(r, "Interior/GlassRackHanging", -160, y, 90);
	}
	HangOnNail(r, "Interior/BeerBoard", -120, 130, 170, Way::West, 50);
	HangOnNail(r, "Interior/BeerBoard", -406, 600, 175, Way::South, 50);
	r.Hang("Interior/NeonBar", 54, 676, 200, Way::South);
	for (const double y : {260.0, 420.0, 580.0})
	{
		HangLamp(r, "Interior/PendantMetal", -270, y, true, 0, 40, 40);
	}
	HangLamp(r, "Interior/PendantMetal", -480, -130, true, 0, 40, 40);
	HangPlumb(r, "Interior/LightsString", -600, 480, 90);
	r.OnFloor("Marks/SpillWine", -300, 420, 120, 100, 30, 0.8);
	r.OnFloor("Marks/GlassScatter", -430, 260, 180, 150, 60, 0.9);
	r.OnFloor("Marks/WearPath", -300, 420, 120, 420, 0, 0.6);
	r.OnWall("Marks/CrackStair", -406, 760, 220, Way::South, 240, 200, 0.8);
}

/** Behind the counter: kegs, crates, and the fire that began here. */
inline void BarStore(RoomKit& r)
{
	r.Room(60, 0, 400, 740, BarLook("BlockworkBare", nullptr, "FloorScreed", "CeilingConcrete"));
	LayTumbled(r, BarKegs());
	Drift(r, {"Interior/BottlesDrift"}, 394, 20, Way::South, 290);
	HangPlumb(r, "Interior/LightTubeHanging", 230, 590, 90);
	r.OnWall("Marks/SootFan", 394, 200, 210, Way::South, 260, 240, 0.9);
	r.OnCeiling("Marks/SootCeiling", 320, 200, 300, 280, 0, 0.9);
	r.OnFloor("Marks/AshScatter", 320, 200, 200, 180, 0, 0.9);
}

inline void BarBackPassage(RoomKit& r)
{
	r.Room(400, 0, 1200, 740, BarLook("WallpaperDamaskRed", "PanelWalnut", "CarpetHotel"));
	r.Room(-400, -300, 1200, 0, BarLook("WallpaperDamaskRed", "PanelWalnut", "CarpetHotel"));
	r.Room(-400, 0, 60, 130, BarLook("WallpaperDamaskRed", "PanelWalnut", "CarpetHotel"));
	LayTumbled(r, BarPassage());
	LayTumbled(r, BarBack());
	HangOnNail(r, "Interior/PosterMira", 1175, 680, 175, Way::South, 40);
	HangOnNail(r, "Interior/MirrorRound", 1175, 210, 165, Way::South, 30);
	HangOnNail(r, "Interior/PosterLandings", 300, -6, 175, Way::West, 40);
	HangLamp(r, "Interior/PendantDrum", 980, 330, true, 0, 40, 40);
	HangLamp(r, "Interior/PendantDrum", 300, -150, true, 0, 40, 40);
	HangPlumb(r, "Interior/PendantDrum", 950, -150);
	r.Put("Interior/PlasterPileSmall", 1060, -210, Way::East, 40);
	r.Put("Interior/PlasterChunks", 700, -200, Way::East, 10);
	r.OnCeiling("Marks/CrackA", 700, -150, 320, 240, 25, 0.8);
}

inline void BarPoolHall(RoomKit& r)
{
	r.Room(400, -1200, 1200, -300, BarLook("PaintGreenDeep", "PanelWalnut"));
	LayTumbled(r, BarPool());
	r.Put("Interior/PoolBalls", r.At(955, -500, RoomKit::Ground + 77, Way::East, -90));
	r.Put("Interior/PoolBalls", 1130, -480, Way::South, 20);
	r.Hang("Interior/CueRack", 760, -306, 150, Way::West);
	r.Hang("Interior/DartBoard", 1175, -820, 173, Way::South);
	HangOnNail(r, "Interior/BeerBoard", 406, -820, 165, Way::North, 50);
	HangOnNail(r, "Interior/PosterPigeons", 940, -306, 175, Way::West, 40);
	HangLamp(r, "Interior/PendantMetal", 800, -560, true, 0, 40, 40);
	HangLamp(r, "Interior/PendantMetal", 930, -560, true, 0, 40, 40);
	HangPlumb(r, "Interior/PendantMetal", 860, -920);
	Drift(r, {"Interior/BottlesDrift"}, 1175, -1120, Way::South, 300);
	r.OnFloor("Marks/SpillWine", 1000, -780, 110, 100, 70, 0.7);
	r.OnFloor("Marks/GlassScatter", 1090, -1040, 160, 150, 10, 0.9);
}

inline void BarStageRoom(RoomKit& r)
{
	r.Room(-400, -1200, 400, -300, BarLook("PaintCharcoal", "PanelWalnut"));
	r.Board("FloorPlanksDark", {-300, -1175, RoomKit::Ground}, {300, -960, 28.0});
	r.Stand("Interior/DrumsFallen", RoomKit::Turned(r.Floor, {30, -1172, 28.4}, 0));
	LayTumbled(r, BarStage());
	r.Stand("Interior/SpeakerStack", RoomKit::Tipped(r.At(-250, -935, 63.5, Way::East, 14), -90)); // off the stage, on its face
	r.OnFloor("Marks/DragMarks", -250, -850, 160, 120, 100, 0.5);
	HangPlumb(r, "Interior/MirrorBall", 0, -720);
	HangPlumb(r, "Interior/LightsString", 0, -900);
	HangLamp(r, "Interior/PendantGlass", -160, -480, true, 0, 40, 40);
	HangOnNail(r, "Interior/PosterMira", -394, -480, 175, Way::North, 40);
	HangOnNail(r, "Interior/PosterLandings", 394, -480, 175, Way::South, 40);
	r.Put("Interior/CableSpill", r.At(-60, -1040, 28.2, Way::East, 20));
	r.OnFloor("Marks/Confetti", 40, -720, 300, 260, 20, 0.9);
	r.OnFloor("Marks/WearPath", 0, -640, 200, 300, 90, 0.6);
}

/** Armchairs and books, the quiet end. Beyond its torn wall is the way on. */
inline void BarSnugRoom(RoomKit& r)
{
	r.Room(-1200, -1200, -400, -380, BarLook("WallpaperDamask", "PanelWalnut", "FloorHerringbone"));
	LayTumbled(r, BarSnug());
	r.Put("Interior/RugPersian", -900, -920, Way::South, 4);
	r.Put("Interior/BooksFallen", -1040, -720, Way::East, 30);
	r.Put("Interior/BooksFallen", -960, -640, Way::East, 140);
	HangOnNail(r, "Interior/MirrorHall", -406, -960, 165, Way::South, 40);
	HangOnNail(r, "Interior/PosterPigeons", -1000, -386, 175, Way::West, 40);
	HangLamp(r, "Interior/PendantDrum", -900, -940, true, 0, 40, 40);
	HangPlumb(r, "Interior/PendantDrum", -620, -560);
	r.OnWall("Marks/CrackStair", -900, -1175, 220, Way::East, 240, 200, 0.8);
}

/** Every window here has deep wooden sides and a sill to put a glass on. The openings are BuildBar's. */
inline void BarWindows(RoomKit& r)
{
	r.Put("Interior/WindowPub", r.At(1175, -620, 0.0, Way::South));
	r.Put("Interior/WindowPub", r.At(1175, 640, 0.0, Way::South));
	r.Put("Interior/WindowPub", r.At(940, -1175, 0.0, Way::East));
	r.Put("Interior/WindowPub", r.At(130, 1175, 0.0, Way::West));
	r.Put("Interior/WindowPub", r.At(960, 1175, 0.0, Way::West));
	r.Put("Interior/WindowPub", r.At(-1175, -560, 0.0, Way::North));
}

inline void FurnishBar(RoomKit& r)
{
	BarEntrance(r);
	BarCounterRoom(r);
	BarStore(r);
	BarBackPassage(r);
	BarPoolHall(r);
	BarStageRoom(r);
	BarSnugRoom(r);
	BarWindows(r);
	LayToppled(r, {
		{"Interior/DresserTall", Toppled::Standing, -694, -29, 35, 76, 48, 124},
		{"Interior/BoothBench", Toppled::BackToBack, -926, 777, 35, 140, 62, 111},
		{"Interior/TableHigh", Toppled::Standing, 819, -673, 88, 0, 0, 108},
		{"Interior/BoothBench", Toppled::BackToBack, 60, -650, 100, 140, 62, 111},
		{"Interior/BoothBench", Toppled::BackToBack, -773, 353, 118, 140, 62, 111},
		{"Interior/DresserTall", Toppled::Standing, 755, 82, 35, 76, 48, 124},
		{"Interior/BoothBench", Toppled::BackToBack, -886, -691, 12, 140, 62, 111},
		{"Interior/DresserTall", Toppled::Standing, -435, 28, 118, 76, 48, 124},
		{"Interior/HostStand", Toppled::Standing, 669, 866, 88, 0, 0, 136},
		{"Interior/BoothBench", Toppled::BackToBack, -1035, 162, 35, 140, 62, 111},
		{"Interior/BoothBench", Toppled::BackToBack, -642, 941, 52, 140, 62, 111},
		{"Interior/TableHigh", Toppled::Standing, 656, -899, 88, 0, 0, 108},
		{"Interior/DresserTall", Toppled::Standing, -1076, -120, 52, 76, 48, 124},
		{"Interior/BoothBench", Toppled::BackToBack, 168, -468, 12, 140, 62, 111},
		{"Interior/DresserTall", Toppled::Standing, -1079, 920, 52, 76, 48, 124}});
}
}
