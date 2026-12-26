// The rest of the angled part of Cedar, furnished: 9 a drawing office behind the crack, 7 flats, 5 a small hotel, 4 a dentist and a clinic,
// 3 the laundry of the house, 2 stores and a workshop beside the way out. Tumbled.h holds what fell over; here are the walls, the light,
// what hangs and what drifted into the corners.
#pragma once

#include "Common.h"
#include "Tilted.h"
#include "TiltedFlats.h"
#include "TornCover.h"

namespace PeakCore::Rooms
{
enum class Glow { None, Dead, Cold, Warm };

/** One room of a tilted storey. */
struct TiltedRoom
{
	double X0, Y0, X1, Y1;
	const char *Walls, *Floor, *Ceiling, *Lower;
	Glow Lamp;
	const char* Drifts[2];     // what lies along the wall on its low side, y = Y0, and along x = X1
	double AlongX[2], AlongY[2]; // from where to where, nothing where both are the same
	Vec3 Curtains;             // black: none
};

inline void LayTiltedRooms(RoomKit& r, std::initializer_list<TiltedRoom> rooms)
{
	int number = 0;
	for (const TiltedRoom& t : rooms)
	{
		RoomLook look;
		look.Walls = t.Walls;
		look.Bare = t.Walls;
		look.Floor = t.Floor;
		look.Ceiling = t.Ceiling;
		look.Lower = t.Lower;
		look.LowerTo = t.Lower ? 118.0 : 0.0;
		r.Room(t.X0, t.Y0, t.X1, t.Y1, look);
		const double x = (t.X0 + t.X1) * 0.5, y = (t.Y0 + t.Y1) * 0.5, turn = r.Some(0.0, 80.0);
		if (t.Lamp == Glow::Dead)
		{
			HangPlumb(r, "Interior/LightTubeHanging", x, y, turn);
		}
		else if (t.Lamp == Glow::Cold)
		{
			HangLamp(r, "Interior/LightTubeHanging", x, y, false, turn > 40 ? 90.0 : 0.0);
		}
		else if (t.Lamp == Glow::Warm)
		{
			HangLamp(r, number % 2 ? "Interior/PendantDrum" : "Interior/PendantMetal", x, y, true, 0, 40, 40);
		}
		if (t.AlongX[1] - t.AlongX[0] > 60)
		{
			Drift(r, {t.Drifts[0], t.Drifts[1]}, t.AlongX[0], t.Y0 + 6, Way::East, t.AlongX[1] - t.AlongX[0]);
		}
		if (t.AlongY[1] - t.AlongY[0] > 60)
		{
			Drift(r, {t.Drifts[1], t.Drifts[0]}, t.X1 - (t.X1 > 1170 ? 25.0 : 6.0), t.AlongY[0], Way::South, t.AlongY[1] - t.AlongY[0]);
		}
		if (t.Curtains.x + t.Curtains.y + t.Curtains.z > 0.01)
		{
			for (double at = -1000; at <= 1000; at += 400)
			{
				for (const double window : {at - 97.5, at + 97.5})
				{
					const bool inX = window > t.X0 && window < t.X1, inY = window > t.Y0 && window < t.Y1;
					if (inX && t.Y1 > 1170) { TiltedCurtains(r, Way::West, {window}, t.Curtains); }
					if (inX && t.Y0 < -1170) { TiltedCurtains(r, Way::East, {window}, t.Curtains); }
					if (inY && t.X1 > 1170) { TiltedCurtains(r, Way::South, {window}, t.Curtains); }
					if (inY && t.X0 < -1170) { TiltedCurtains(r, Way::North, {window}, t.Curtains); }
				}
			}
		}
		r.OnCeiling(number % 2 ? "Marks/CrackA" : "Marks/CrackB", x + 60, y - 40, 320, 240, turn, 0.8);
		r.OnFloor("Marks/DustSpread", x - 40, y + 30, 320, 260, turn, 0.8);
		r.Put(number % 2 ? "Interior/PlasterChunks" : "Interior/PlasterSheet", x + 70, y - 60, Way::East, turn);
		++number;
	}
}

inline constexpr Vec3 NoCurtains{0, 0, 0};
inline constexpr const char *Papers = "Interior/PapersDrift", *Desk = "Interior/OfficeDrift", *Books = "Interior/BooksDrift", *China = "Interior/CrockeryDrift", *Pans = "Interior/PansDrift", *Bottles = "Interior/BottlesDrift", *School = "Interior/SchoolDrift";

/** A drawing office; the crack opened its low wall. */
inline void FurnishCedar9(RoomKit& r)
{
	LayTiltedRooms(r, {
		{-1200, -1200, -400, 30, "BrickWhite", "FloorScreed", "CeilingConcrete", nullptr, Glow::Cold, {Papers, Desk}, {-1150, -430}, {0, 0}, {0.55, 0.57, 0.55}},
		{-400, -1200, 380, -400, "BrickWhite", "FloorScreed", "CeilingConcrete", nullptr, Glow::Dead, {Desk, Papers}, {0, 0}, {-640, -420}, NoCurtains},
		{380, -1200, 1200, 0, "PaintCharcoal", "FloorScreed", "CeilingConcrete", nullptr, Glow::Warm, {Papers, Desk}, {430, 1130}, {-1130, -440}, {0.30, 0.31, 0.33}},
		{-1200, 30, -400, 1200, "PaintSage", "FloorOak", "CeilingWhite", nullptr, Glow::Warm, {Books, Papers}, {-1150, -420}, {420, 600}, {0.60, 0.58, 0.48}},
		{-400, -400, 400, 1200, "PaintWarm", "FloorOak", "CeilingWhite", nullptr, Glow::Dead, {Papers, Books}, {0, 0}, {0, 0}, {0.60, 0.58, 0.48}},
		{400, 0, 1200, 1200, "PaintSage", "FloorOak", "CeilingWhite", nullptr, Glow::Cold, {Papers, Books}, {0, 0}, {30, 380}, {0.60, 0.58, 0.48}}});
	LayTumbled(r, Cedar9());
	LayTumbled(r, Cedar9Room());
	HangOnNail(r, "Interior/WhiteboardWall", -800, 24, 150, Way::West, 40);
	HangOnNail(r, "Interior/WallClockOffice", -406, -200, 220, Way::South, 12);
	HangOnNail(r, "Interior/PinboardWall", 386, -560, 155, Way::North, 30);
	HangOnNail(r, "Interior/PosterLandings", -406, 1060, 175, Way::South, 40);
	r.Put("Interior/PapersLoose", -760, -640, Way::East, 40);
	r.Put("Interior/PapersLoose", -120, -900, Way::East, 160);
}

/** Flats round the heap that fell from above. */
inline void FurnishCedar7(RoomKit& r)
{
	const Vec3 blue{0.42, 0.47, 0.56}, green{0.52, 0.58, 0.46};
	LayTiltedRooms(r, {
		{-1200, 420, -400, 790, "PaintBlueGrey", "FloorOak", "CeilingWhite", nullptr, Glow::Warm, {Books, School}, {-840, -720}, {0, 0}, blue},
		{-1200, 790, -400, 1200, "WallpaperStripe", "CarpetBeige", "CeilingWhite", nullptr, Glow::Dead, {Books, Papers}, {-640, -420}, {1030, 1150}, blue},
		{-400, 420, 420, 1200, "WallpaperLeaves", "FloorOak", "CeilingWhite", nullptr, Glow::Warm, {Books, Papers}, {0, 0}, {0, 0}, green},
		{420, 470, 1200, 1200, "PaintClay", "FloorOak", "CeilingWhite", nullptr, Glow::Warm, {Books, China}, {760, 1140}, {500, 1130}, green},
		{420, -420, 1200, 470, "PaintWarm", "FloorOak", "CeilingWhite", nullptr, Glow::Cold, {Papers, Books}, {0, 0}, {40, 380}, green},
		{380, -1200, 1200, -420, "PaintWarm", "FloorTilesGrey", "CeilingWhite", "TilesHandmade", Glow::Warm, {Pans, China}, {430, 1130}, {-1130, -440}, {0.72, 0.62, 0.40}},
		{-1200, -1200, 380, -400, "WallpaperGrass", "FloorOak", "CeilingWhite", nullptr, Glow::Dead, {Books, Papers}, {-1150, 350}, {0, 0}, green},
		{-1200, -400, 420, 420, "PaintWarm", "FloorOak", "CeilingWhite", nullptr, Glow::None, {Papers, Books}, {0, 0}, {0, 0}, NoCurtains}});
	LayTumbled(r, Cedar7());
	LayTumbled(r, Cedar7Bed());
	LayTumbled(r, Cedar7Side());
	HangOnNail(r, "Interior/MirrorRound", -640, 426, 165, Way::East, 30);
	HangOnNail(r, "Interior/PosterMira", -406, 500, 175, Way::South, 40);
	HangOnNail(r, "Interior/PosterPigeons", 1175, 1010, 180, Way::South, 40);
	HangOnNail(r, "Interior/MirrorHall", 426, 760, 165, Way::North, 40);
	r.Put("Interior/JeansDropped", -900, 560, Way::East, 40);
	r.Put("Interior/ShirtDropped", -760, 930, Way::East, 200);
	r.Put("Interior/GlassShards", 820, -900, Way::East, 0);
}

/** A small hotel over the shaft: one corridor, rooms, a bar for the guests. */
inline void FurnishCedar5(RoomKit& r)
{
	const Vec3 red{0.42, 0.13, 0.12};
	LayTiltedRooms(r, {
		{-1200, -1200, -400, -420, "WallpaperDamask", "CarpetCorridor", "CeilingWhite", nullptr, Glow::Warm, {Papers, Books}, {-1150, -430}, {0, 0}, red},
		{-1200, -420, -800, 1200, "WallpaperDamask", "CarpetCorridor", "CeilingWhite", nullptr, Glow::Dead, {Papers, Bottles}, {0, 0}, {60, 400}, red},
		{-800, -420, -420, 1200, "WallpaperDiamond", "CarpetHotel", "CeilingWhite", "PanelOak", Glow::Warm, {Papers, Books}, {0, 0}, {0, 0}, red},
		{-400, 400, 400, 1200, "PaintWarm", "FloorOak", "CeilingWhite", nullptr, Glow::Dead, {Books, Papers}, {0, 0}, {0, 0}, red},
		{-400, -1200, 430, -400, "WallpaperDiamond", "CarpetHotel", "CeilingWhite", "PanelOak", Glow::Cold, {Papers, Books}, {0, 0}, {0, 0}, NoCurtains},
		{430, -1200, 1200, -400, "PaintGreenDeep", "FloorPlanksDark", "CeilingWhite", "PanelOak", Glow::Warm, {Bottles, China}, {460, 1130}, {-1130, -440}, red},
		{400, 400, 1200, 1200, "PaintWhite", "FloorTilesGrey", "CeilingConcrete", "TilesMetro", Glow::Cold, {China, Papers}, {0, 0}, {0, 0}, NoCurtains},
		{400, -400, 1200, 400, "WallpaperDiamond", "CarpetHotel", "CeilingWhite", "PanelOak", Glow::Dead, {Papers, Books}, {0, 0}, {0, 0}, NoCurtains}});
	LayTumbled(r, Cedar5());
	LayTumbled(r, Cedar5Room());
	HangOnNail(r, "Interior/MirrorRound", -806, 420, 165, Way::South, 30);
	HangOnNail(r, "Interior/PosterLandings", -426, 260, 175, Way::South, 40);
	HangOnNail(r, "Interior/MirrorHall", 436, -640, 165, Way::North, 40);
	r.Put("Interior/TowelDropped", -940, -760, Way::East, 30);
	r.Put("Interior/ShoesWomen", -700, 40, Way::East, 120);
}

/** A dentist and a small clinic round the hole. */
inline void FurnishCedar4(RoomKit& r)
{
	const Vec3 pale{0.62, 0.68, 0.66};
	LayTiltedRooms(r, {
		{-1200, -1200, -420, -400, "PaintSage", "FloorVinyl", "CeilingPanelsStained", nullptr, Glow::Cold, {Papers, Books}, {-1150, -430}, {0, 0}, pale},
		{-1200, -400, -420, 420, "PaintSage", "FloorVinyl", "CeilingPanelsStained", nullptr, Glow::Dead, {Papers, Desk}, {0, 0}, {60, 380}, pale},
		{-1200, 420, -400, 1200, "PaintWhite", "FloorVinyl", "CeilingPanelsClean", "TilesMetro", Glow::Cold, {Papers, Desk}, {-860, -690}, {700, 880}, pale},
		{-400, -1200, 400, -400, "PaintWhite", "FloorTilesGrey", "CeilingPanelsStained", "TilesMetro", Glow::Cold, {Papers, Desk}, {0, 0}, {0, 0}, pale},
		{390, -1200, 1200, -400, "PaintSage", "FloorVinyl", "CeilingPanelsStained", nullptr, Glow::Dead, {Papers, Desk}, {430, 1130}, {-820, -440}, pale},
		{-400, 420, 820, 1200, "PaintOffice", "CarpetOfficeTiles", "CeilingPanelsStained", nullptr, Glow::Dead, {Desk, Papers}, {0, 0}, {0, 0}, pale},
		{820, -400, 1200, 1200, "PaintBlueGrey", "FloorVinyl", "CeilingPanelsStained", nullptr, Glow::Cold, {Papers, Desk}, {0, 0}, {30, 780}, NoCurtains},
		{-400, -400, 820, 420, "PaintSage", "FloorVinyl", "CeilingConcrete", nullptr, Glow::None, {Papers, Desk}, {0, 0}, {0, 0}, NoCurtains}});
	LayTumbled(r, Cedar4());
	LayTumbled(r, Cedar4Room());
	LayTumbled(r, Cedar4Desk());
	HangOnNail(r, "Interior/EyeChartLit", -406, 560, 170, Way::South, 30);
	HangOnNail(r, "Interior/PosterHand", -426, -150, 175, Way::South, 40);
	HangOnNail(r, "Interior/WallClockOffice", -780, 414, 220, Way::West, 12);
	r.Put("Interior/MedicineSpilled", -700, 620, Way::East, 40);
	r.Put("Interior/Gloves", -640, 720, Way::East, 40);
}

/** Where the whole house did its washing, and a children's room. */
inline void FurnishCedar3(RoomKit& r)
{
	const Vec3 sun{0.70, 0.60, 0.34};
	LayTiltedRooms(r, {
		{-1200, -1200, 380, 40, "PaintBlueGrey", "FloorTilesGrey", "CeilingConcrete", "TilesMetro", Glow::Cold, {Papers, Books}, {0, 0}, {0, 0}, NoCurtains},
		{-1200, 40, -400, 640, "PaintBlueGrey", "FloorTilesGrey", "CeilingWhite", nullptr, Glow::Dead, {Papers, Books}, {0, 0}, {0, 0}, sun},
		{-1200, 640, -400, 1200, "WallpaperStripe", "FloorOak", "CeilingWhite", nullptr, Glow::Warm, {Books, School}, {0, 0}, {1000, 1150}, sun},
		{-400, 400, 400, 1200, "PaintWarm", "FloorOak", "CeilingWhite", nullptr, Glow::Warm, {Books, Papers}, {0, 0}, {0, 0}, sun},
		{-400, -400, 400, 400, "PaintWarm", "FloorOak", "CeilingConcrete", nullptr, Glow::None, {Papers, Books}, {0, 0}, {0, 0}, NoCurtains},
		{380, -1200, 1200, 1200, "BlockworkBare", "FloorScreed", "CeilingConcrete", nullptr, Glow::Dead, {Papers, Books}, {0, 0}, {0, 0}, NoCurtains}});
	LayTumbled(r, Cedar3());
	LayTumbled(r, Cedar3Room());
	HangOnNail(r, "Interior/DrawingsChild", -406, 730, 165, Way::South, 40);
	HangOnNail(r, "Interior/PosterHand", -700, 34, 175, Way::West, 40);
	r.Put("Interior/SocksPair", -760, -400, Way::East, 60);
	r.Put("Interior/ClothesHeap", -540, -300, Way::East, 60);
	r.Put("Interior/ShirtDropped", -880, -620, Way::East, 10);
}

/** Cellars of the flats, the caretaker's workshop, and what the whole tower shook down here. */
inline void FurnishCedar2(RoomKit& r)
{
	LayTiltedRooms(r, {
		{-1200, 0, -400, 1200, "BlockworkBare", "FloorScreed", "CeilingConcrete", nullptr, Glow::Cold, {Papers, Bottles}, {-800, -420}, {740, 840}, NoCurtains},
		{-1200, -1200, -400, 0, "BlockworkBare", "FloorScreed", "CeilingConcrete", nullptr, Glow::Dead, {Papers, Bottles}, {0, 0}, {0, 0}, NoCurtains},
		{-400, -1200, 1200, 1200, "BlockworkBare", "FloorScreed", "CeilingConcrete", nullptr, Glow::Cold, {Papers, Books}, {0, 0}, {0, 0}, NoCurtains}});
	LayTumbled(r, Cedar2());
	LayTumbled(r, Cedar2Room());
	HangOnNail(r, "Interior/PosterGym", -406, 540, 175, Way::South, 40);
	r.Put("Interior/PaperStack", -560, 820, Way::East, 30);
}
}
