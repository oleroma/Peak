// The rest of the angled part of Cedar, furnished: 9 a drawing office behind the crack, 7 flats, 5 a small hotel, 4 a dentist and a clinic,
// 3 the laundry of the house, 2 stores and a workshop beside the way out. Tumbled.h holds what fell over; here are the walls, the light,
// what hangs and what drifted into the corners.
#pragma once

#include "Common.h"
#include "Tilted.h"
#include "TiltedFlats.h"
#include "Toppled.h"
#include "TornCover.h"

namespace PeakCore::Rooms
{
enum class Glow { None, Dead, Cold, Warm };

/** What people had in their hands or on a shelf, by the kind of room; small enough to walk over. */
struct Strewn
{
	const char* Models[6];
};

/** The lamps of a storey: one that still burns white, and one that went out. What hangs is plumb, the rest leans with its ceiling. */
struct Lamps
{
	const char *Lit, *Dead;
	bool LitHangs, DeadHangs;
	double Wide, Deep;
};
inline constexpr Lamps
	PanelsTornOut{"Interior/LightPanelHanging", "Interior/LightPanel60Off", true, false, 70, 24},
	LinesOnWires{"Interior/LightLinear", "Interior/LightLinearOff", true, true, 140, 24},
	TubesTornOut{"Interior/LightTubeHanging", "Interior/LightTube150Off", true, false, 140, 25},
	TubesAndBulbs{"Interior/LightTube150", "Interior/PendantBulb", false, true, 140, 12},
	TubesAndGlass{"Interior/LightTube150", "Interior/PendantGlass", false, true, 140, 12},
	TubesOnCeiling{"Interior/LightTube150", "Interior/LightTube150Off", false, false, 140, 12};
inline constexpr Strewn
	OfHome{{"Interior/BooksFallen", "Interior/HoodieFloor", "Interior/CushionStriped", "Interior/ShoesWomen", "Interior/MagazinesPile", "Interior/ShirtDropped"}},
	OfOffice{{"Interior/MailPile", "Interior/NotebookPen", "Interior/CableSpill", "Interior/PhoneDesk", "Interior/BooksFallen", "Interior/ClipboardList"}},
	OfHotel{{"Interior/TowelDropped", "Interior/BlanketThrown", "Interior/ShirtDropped", "Interior/ShoesMen", "Interior/Newspaper", "Interior/SuitcaseOpen"}},
	OfClinic{{"Interior/MedicineSpilled", "Interior/Gloves", "Interior/TowelDropped", "Interior/ClipboardList", "Interior/MailPile", "Interior/CeilingPanelBroken"}},
	OfLaundry{{"Interior/ClothesHeap", "Interior/TowelDropped", "Interior/JeansDropped", "Interior/ShirtDropped", "Interior/SocksPair", "Interior/HoodieFloor"}},
	OfChildren{{"Interior/ToyCars", "Interior/BlocksWooden", "Interior/ShoesChild", "Interior/DrawingsChild", "Interior/BookOpen", "Interior/CushionPattern"}},
	OfStores{{"Interior/BricksLoose", "Interior/CableOrange", "Interior/PlasterPileSmall", "Interior/DustHeap", "Interior/BattensPile", "Interior/CeilingPanelsFallen"}},
	OfSchool{{"Interior/BooksFallen", "Interior/NotebookPen", "Interior/BookOpen", "Interior/HoodieFloor", "Interior/MailPile", "Interior/Headphones"}},
	OfStudio{{"Interior/PaperStrip", "Interior/Headphones", "Interior/CableSpill", "Interior/MagazinesPile", "Interior/BooksFallen", "Interior/ClipboardList"}},
	OfGym{{"Interior/TowelDropped", "Interior/ShoesSport", "Interior/SportsBag", "Interior/Headphones", "Interior/Gloves", "Interior/HoodieFloor"}};

/** One room of a tilted storey. */
struct TiltedRoom
{
	double X0, Y0, X1, Y1;
	const char *Walls, *Floor, *Ceiling, *Lower;
	Glow Lamp;
	const char* Drifts[2];     // what lies along the wall on its low side, y = Y0, and along x = X1
	double AlongX[2], AlongY[2]; // from where to where, nothing where both are the same
	Vec3 Curtains;             // black: none
	double LampX = 0.0, LampY = 0.0; // how far the lamp hangs from the middle
	const Strewn* Own = nullptr;      // where the storey's small things don't fit
};

inline void LayTiltedRooms(RoomKit& r, const Strewn& strewn, const Lamps& lamps, std::initializer_list<TiltedRoom> rooms)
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
		const double x = (t.X0 + t.X1) * 0.5, y = (t.Y0 + t.Y1) * 0.5, turn = r.Some(0.0, 80.0), lampX = x + t.LampX, lampY = y + t.LampY;
		if (t.Lamp == Glow::Dead && lamps.DeadHangs)
		{
			HangPlumb(r, lamps.Dead, lampX, lampY, turn);
		}
		else if (t.Lamp == Glow::Dead)
		{
			r.Below(lamps.Dead, lampX, lampY, RoomKit::StoreyTop - RoomKit::Sheet, turn > 40 ? 90.0 : 0.0);
		}
		else if (t.Lamp == Glow::Cold && lamps.LitHangs)
		{
			HangLamp(r, lamps.Lit, lampX, lampY, false, turn > 40 ? 90.0 : 0.0, lamps.Wide, lamps.Deep);
		}
		else if (t.Lamp == Glow::Cold)
		{
			r.CeilingLamp(lamps.Lit, lampX, lampY, false, turn > 40 ? 90.0 : 0.0, lamps.Wide, lamps.Deep);
		}
		else if (t.Lamp == Glow::Warm)
		{
			HangLamp(r, number % 2 ? "Interior/PendantDrum" : "Interior/PendantMetal", lampX, lampY, true, 0, 40, 40);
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
		// Small things all over the floor, more of them towards the low side: nothing here fell in only one place.
		for (double u = t.X0 + 95; u < t.X1 - 60; u += 130)
		{
			for (double v = t.Y0 + 95; v < t.Y1 - 60; v += 130)
			{
				const double across = r.Some(-50.0, 50.0), along = r.Some(-50.0, 50.0), pick = r.Some(0.0, 1.0), way = r.Some(0.0, 360.0);
				const double low = ((u - t.X0) / (t.X1 - t.X0) + (t.Y1 - v) / (t.Y1 - t.Y0)) * 0.5;
				if (!r.IsSolid(u + across, v + along, -5) || r.IsSolid(u + across, v + along, 60) || pick > 0.35 + 0.5 * low)
				{
					continue;
				}
				static constexpr const char* Small[] = {"Interior/PlasterChunks", "Interior/PapersLoose", "Interior/PlasterPileSmall", "Interior/GlassShards", "Interior/PapersLoose", "Interior/PlasterChunks", "Interior/BookFaceDown", "Interior/CeilingPanelBroken", "Interior/Newspaper"};
				const Strewn& own = t.Own ? *t.Own : strewn;
				const size_t which = static_cast<size_t>(way * 7.0);
				r.Put(which % 5 < 2 ? own.Models[which / 5 % 6] : Small[which % 9], u + across, v + along, Way::East, way);
			}
		}
		++number;
	}
	r.TearWallEnds();
}

inline constexpr Vec3 NoCurtains{0, 0, 0};
inline constexpr const char *Papers = "Interior/PapersDrift", *Desk = "Interior/OfficeDrift", *Books = "Interior/BooksDrift", *China = "Interior/CrockeryDrift", *Pans = "Interior/PansDrift", *Bottles = "Interior/BottlesDrift", *School = "Interior/SchoolDrift";

/** A drawing office; the crack opened its low wall. */
inline void FurnishCedar9(RoomKit& r)
{
	LayTiltedRooms(r, OfOffice, TubesTornOut, {
		{-1200, -1200, -400, 30, "BrickWhite", "FloorHerringbone", "CeilingConcrete", nullptr, Glow::Cold, {Papers, Desk}, {-1150, -430}, {0, 0}, {0.55, 0.57, 0.55}, -190, -270},
		{-400, -1200, 380, -400, "BrickWhite", "FloorHerringbone", "CeilingConcrete", nullptr, Glow::Dead, {Desk, Papers}, {0, 0}, {-640, -420}, NoCurtains},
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
	LayTiltedRooms(r, OfHome, TubesAndBulbs, {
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
	LayTiltedRooms(r, OfHotel, TubesAndGlass, {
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
	LayTiltedRooms(r, OfClinic, PanelsTornOut, {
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
	LayToppled(r, {
		{"Interior/LockersShut", Toppled::OnSide, -851, -28, 68, 92, 51, 185},
		{"Interior/CabinetFilesOpen", Toppled::Standing, -936, -579, 68, 47, 63, 132},
		{"Interior/CabinetOffice", Toppled::OnSide, 743, -779, 35, 120, 45, 200},
		{"Interior/CabinetFilesOpen", Toppled::Standing, -485, 46, 35, 47, 63, 132},
		{"Interior/CabinetFilesOpen", Toppled::Standing, -640, -1030, 88, 47, 63, 132},
		{"Interior/CabinetOffice", Toppled::OnSide, 616, -211, 68, 120, 45, 200},
		{"Interior/VendingMachine", Toppled::OnSide, -823, 589, 118, 92, 78, 183},
		{"Interior/LockersShut", Toppled::OnSide, 884, -237, 150, 92, 51, 185},
		{"Interior/CabinetFiles", Toppled::Standing, -904, -440, 52, 47, 63, 132},
		{"Interior/CabinetOffice", Toppled::OnSide, -637, 800, 12, 120, 45, 200}, {"Interior/CabinetFiles", Toppled::Propped, -20, 0, 0, 47, 63, 132},
		{"Interior/VendingMachine", Toppled::OnSide, 955, 1052, 12, 92, 78, 183},
		{"Interior/CabinetFiles", Toppled::Standing, -943, -995, 88, 47, 63, 132}});
}

/** Where the whole house did its washing, and a children's room. */
inline void FurnishCedar3(RoomKit& r)
{
	const Vec3 sun{0.70, 0.60, 0.34};
	LayTiltedRooms(r, OfLaundry, TubesOnCeiling, {
		{-1200, -1200, 380, 40, "PaintBlueGrey", "FloorTilesGrey", "CeilingConcrete", "TilesMetro", Glow::Cold, {Papers, Books}, {0, 0}, {0, 0}, NoCurtains, -430, 20},
		{-1200, 40, -400, 640, "PaintBlueGrey", "FloorTilesGrey", "CeilingWhite", nullptr, Glow::Dead, {Papers, Books}, {0, 0}, {0, 0}, sun, 0, 0, &OfChildren},
		{-1200, 640, -400, 1200, "WallpaperStripe", "FloorOak", "CeilingWhite", nullptr, Glow::Warm, {Books, School}, {0, 0}, {1000, 1150}, sun, 0, 0, &OfChildren},
		{-400, 400, 400, 1200, "PaintWarm", "FloorOak", "CeilingWhite", nullptr, Glow::Warm, {Books, Papers}, {0, 0}, {0, 0}, sun, 0, 0, &OfHome},
		{-400, -400, 400, 400, "PaintWarm", "FloorOak", "CeilingConcrete", nullptr, Glow::None, {Papers, Books}, {0, 0}, {0, 0}, NoCurtains},
		{380, -1200, 1200, 1200, "BlockworkBare", "FloorScreed", "CeilingConcrete", nullptr, Glow::Dead, {Papers, Books}, {0, 0}, {0, 0}, NoCurtains, 0, 0, &OfStores}});
	// The wash that was waiting: it left its baskets on the way down.
	for (const auto& at : {std::array<double, 3>{-880, -520, 20}, {-800, -640, 140}, {-930, -400, 250}, {-700, -560, 75}, {-820, -330, 310}})
	{
		r.Put("Interior/ClothesHeap", at[0], at[1], Way::East, at[2]);
	}
	r.Put("Interior/LaundryBasket", RoomKit::Tipped(r.At(-845, -590, 18, Way::East, 30), 95));
	r.Put("Interior/LaundryBasket", RoomKit::Tipped(r.At(-740, -470, 18, Way::East, 110), 95));
	r.Put("Interior/TowelDropped", -960, -590, Way::East, 40);
	r.Put("Interior/JeansDropped", -900, -690, Way::East, 160);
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
	LayTiltedRooms(r, OfStores, TubesOnCeiling, {
		{-1200, 0, -400, 1200, "BlockworkBare", "FloorScreed", "CeilingConcrete", nullptr, Glow::Cold, {Papers, Bottles}, {-800, -420}, {740, 840}, NoCurtains},
		{-1200, -1200, -400, 0, "BlockworkBare", "FloorScreed", "CeilingConcrete", nullptr, Glow::Dead, {Papers, Bottles}, {0, 0}, {0, 0}, NoCurtains},
		{-400, -1200, 1200, 1200, "BlockworkBare", "FloorScreed", "CeilingConcrete", nullptr, Glow::Cold, {Papers, Books}, {0, 0}, {0, 0}, NoCurtains}});
	LayTumbled(r, Cedar2());
	LayTumbled(r, Cedar2Room());
	HangOnNail(r, "Interior/PosterGym", -406, 540, 175, Way::South, 40);
	r.Put("Interior/PaperStack", -560, 820, Way::East, 30);
	LayToppled(r, {
		{"Interior/WardrobeOpen", Toppled::OnSide, -790, 700, 12, 120, 62, 210},
		{"Interior/CabinetOffice", Toppled::OnSide, 11, 771, 12, 120, 45, 200}, {"Interior/CabinetFiles", Toppled::Propped, 30, 0, 0, 47, 63, 132},
		{"Interior/VendingMachine", Toppled::OnSide, -950, 412, 52, 92, 78, 183},
		{"Interior/InsulationRolls", Toppled::Standing, -719, 985, 12, 0, 0, 99},
		{"Interior/VendingMachine", Toppled::OnSide, -155, 996, 12, 92, 78, 183},
		{"Interior/LockersShut", Toppled::OnSide, -674, 322, 52, 92, 51, 185},
		{"Interior/CabinetOffice", Toppled::OnSide, -277, -719, 88, 120, 45, 200}});
}

/** A small radio station: it was on the air. The live room with its piano and drums, the desks, the control room. */
inline void FurnishCedar20(RoomKit& r)
{
	const Vec3 rust{0.52, 0.30, 0.20};
	LayTiltedRooms(r, OfStudio, LinesOnWires, {
		{-1200, -1200, -390, 0, "PaintGreenDeep", "FloorPlanksDark", "CeilingConcrete", nullptr, Glow::Warm, {Papers, Books}, {-1150, -830}, {0, 0}, rust, -240, 420},
		{-1200, 0, 400, 400, "PaintCharcoal", "CarpetOfficeTiles", "CeilingPanelsClean", nullptr, Glow::Cold, {Papers, Desk}, {0, 0}, {0, 0}, NoCurtains},
		{-1200, 400, 0, 1200, "BrickRed", "FloorHerringbone", "CeilingConcrete", nullptr, Glow::Warm, {Books, Papers}, {0, 0}, {420, 700}, rust},
		{-390, -1200, 1200, 0, "BrickWhite", "CarpetOfficeTiles", "CeilingConcrete", nullptr, Glow::Cold, {Desk, Papers}, {820, 1140}, {-1140, -440}, NoCurtains, -300, 200},
		{0, 400, 400, 1200, "PaintCharcoal", "CarpetOfficeTiles", "CeilingPanelsClean", "PanelOak", Glow::Cold, {Desk, Papers}, {0, 0}, {0, 0}, NoCurtains},
		{400, 0, 1200, 1200, "PaintClay", "FloorPlanksDark", "CeilingConcrete", nullptr, Glow::Warm, {Papers, Books}, {0, 0}, {40, 1140}, rust, 200, 200}});
	LayTumbled(r, Cedar20());
	HangLamp(r, "Interior/LightLinear", 960, -560, false, 90, 140, 24);
	r.Put("Interior/LampTableB", RoomKit::Tipped(r.At(-270, -560, 17, Way::East, 35), 88));
	r.Put("Interior/LampTableB", RoomKit::Tipped(r.At(-760, -960, 17, Way::East, 200), 88));
	r.Put("Interior/LampTableB", RoomKit::Tipped(r.At(-455, -640, 17, Way::East, 120), 88));
	HangOnNail(r, "Interior/PosterMira", -300, 394, 175, Way::East, 40);
	HangOnNail(r, "Interior/PosterLandings", -900, 394, 175, Way::East, 40);
	HangOnNail(r, "Interior/PosterPigeons", -600, 406, 175, Way::West, 40);
	HangOnNail(r, "Interior/WallClockOffice", 100, 394, 225, Way::East, 12);
	r.Put("Interior/CableSpill", -500, 800, Way::East, 40);
	r.Put("Interior/RugPersianBlue", -640, 820, Way::East, 12);
	LayToppled(r, {
		{"Interior/CabinetOffice", Toppled::OnSide, -835, -10, 88, 120, 45, 200},
		{"Interior/SpeakerStack", Toppled::Standing, -815, 776, 35, 67, 63, 168},
		{"Interior/CabinetFilesOpen", Toppled::Standing, -859, -411, -40, 47, 63, 132},
		{"Interior/LockersShut", Toppled::OnSide, 844, -736, 150, 92, 51, 185},
		{"Interior/CabinetOffice", Toppled::OnSide, -66, -306, 88, 120, 45, 200}, {"Interior/CabinetFiles", Toppled::Propped, 40, 0, 0, 47, 63, 132},
		{"Interior/CabinetFilesOpen", Toppled::Standing, 853, 853, 52, 47, 63, 132},
		{"Interior/LockersShut", Toppled::OnSide, 740, 119, 35, 92, 51, 185}});
}

/** Two flats that shared a landing. */
inline void FurnishCedar19(RoomKit& r)
{
	const Vec3 sea{0.36, 0.48, 0.50}, wheat{0.66, 0.56, 0.38};
	LayTiltedRooms(r, OfHome, TubesAndBulbs, {
		{-1200, -1200, -390, 1200, "PaintBlueGrey", "FloorOak", "CeilingWhite", nullptr, Glow::Warm, {Books, China}, {-1150, -830}, {440, 1140}, sea, 60, 500},
		{-390, -1200, -6, -394, "WallpaperStripe", "CarpetBeige", "CeilingWhite", nullptr, Glow::Warm, {Books, Papers}, {-360, -30}, {0, 0}, wheat},
		{-6, -1200, 1200, -394, "PaintWarm", "FloorTilesGrey", "CeilingWhite", "TilesHandmade", Glow::Dead, {Pans, China}, {820, 1140}, {-1140, -440}, wheat, 380, -230},
		{-390, -394, 400, 420, "WallpaperLeaves", "FloorOak", "CeilingWhite", nullptr, Glow::Warm, {Books, Papers}, {0, 0}, {0, 0}, NoCurtains},
		{-390, 420, 400, 1200, "WallpaperDiamond", "FloorOak", "CeilingWhite", nullptr, Glow::Dead, {Books, School}, {0, 0}, {0, 0}, wheat, 0, 0, &OfChildren},
		{400, -394, 1200, 1200, "PaintClay", "FloorOak", "CeilingWhite", nullptr, Glow::Warm, {China, Books}, {0, 0}, {40, 1140}, sea, 170, -200}});
	LayTumbled(r, Cedar19());
	HangOnNail(r, "Interior/PosterLandings", 0, 414, 175, Way::East, 40);
	HangOnNail(r, "Interior/MirrorHall", -396, 500, 165, Way::South, 40);
	HangOnNail(r, "Interior/PosterPigeons", -200, 426, 175, Way::West, 40);
	HangOnNail(r, "Interior/MirrorRound", -384, 60, 165, Way::North, 30);
	r.Put("Interior/RugPersian", -650, 640, Way::East, 8);
	r.Put("Interior/RugBerber", 60, -60, Way::East, 96);
	r.Put("Interior/RugModern", 940, 700, Way::East, 4);
	LayToppled(r, {
		{"Interior/WardrobeShut", Toppled::OnSide, -663, -186, 88, 120, 62, 210},
		{"Interior/WardrobeOpen", Toppled::Standing, -815, 786, 215, 120, 62, 210},
		{"Interior/WardrobeShut", Toppled::OnSide, 292, 817, 12, 120, 62, 210}, {"Interior/BookcaseTall", Toppled::Propped, -30, 0, 0, 80, 30, 200},
		{"Interior/WardrobeShut", Toppled::OnSide, -55, 84, 12, 120, 62, 210},
		{"Interior/DresserTall", Toppled::Standing, 970, -679, 88, 76, 48, 124},
		{"Interior/DresserTall", Toppled::Standing, 280, -19, 88, 76, 48, 124},
		{"Interior/CabinetOffice", Toppled::OnSide, -572, -990, 12, 120, 45, 200}});
}

/** Insurances. The fire began at the archive, and paper burns well. */
inline void FurnishCedar18(RoomKit& r)
{
	LayTiltedRooms(r, OfOffice, PanelsTornOut, {
		{-1200, -1200, -390, 1200, "PaintOffice", "CarpetOfficeTiles", "CeilingPanelsClean", nullptr, Glow::Cold, {Desk, Papers}, {-1150, -830}, {30, 1140}, NoCurtains, 0, 330},
		{-390, -1200, 400, 400, "PaintGrey", "CarpetOfficeTiles", "CeilingPanelsStained", nullptr, Glow::Cold, {Papers, Desk}, {0, 0}, {0, 0}, NoCurtains, 150, 330},
		{-390, 400, 400, 1200, "PaintOffice", "CarpetOfficeTiles", "CeilingPanelsStained", nullptr, Glow::Dead, {Papers, Desk}, {0, 0}, {0, 0}, NoCurtains},
		{400, -394, 1200, 1200, "PaintSage", "CarpetOfficeTiles", "CeilingPanelsStained", nullptr, Glow::Warm, {Desk, Papers}, {0, 0}, {30, 1140}, NoCurtains, 170, 420},
		{400, -1200, 1200, -394, "PaintGrey", "FloorVinyl", "CeilingPanelsStained", nullptr, Glow::Dead, {Papers, Desk}, {820, 1140}, {-1140, -440}, NoCurtains, 200, 0}});
	LayTumbled(r, Cedar18());
	HangOnNail(r, "Interior/WhiteboardWall", 0, 394, 150, Way::East, 40);
	HangOnNail(r, "Interior/PinboardWall", -396, 560, 160, Way::South, 30);
	HangOnNail(r, "Interior/WallClockOffice", 394, 200, 225, Way::South, 12);
	r.OnWall("Marks/SootFan", 394, 560, 220, Way::South, 300, 240, 0.9);
	r.OnCeiling("Marks/SootCeiling", 240, 720, 420, 380, 0, 0.9);
	r.OnFloor("Marks/AshScatter", 80, 640, 300, 280, 0, 0.9);
	LayToppled(r, {
		{"Interior/CabinetFilesOpen", Toppled::Standing, 662, -766, 35, 47, 63, 132},
		{"Interior/CabinetFilesOpen", Toppled::Standing, -1030, -340, 75, 47, 63, 132},
		{"Interior/CabinetOffice", Toppled::OnSide, -796, 831, 118, 120, 45, 200},
		{"Interior/CabinetFiles", Toppled::Standing, -558, -983, 88, 47, 63, 132},
		{"Interior/CabinetOffice", Toppled::OnSide, -94, 853, 68, 120, 45, 200},
		{"Interior/VendingMachine", Toppled::OnSide, -279, -227, 68, 92, 78, 183},
		{"Interior/CabinetFiles", Toppled::Standing, -753, 444, 52, 47, 63, 132},
		{"Interior/CabinetOffice", Toppled::OnSide, -67, 160, 118, 120, 45, 200}, {"Interior/CabinetFiles", Toppled::Propped, 30, 0, 0, 47, 63, 132}});
}

/** It was being rebuilt: bare walls, plasterboard in stacks, and tools that rolled to the low side. */
inline void FurnishCedar17(RoomKit& r)
{
	LayTiltedRooms(r, OfStores, TubesOnCeiling, {
		{-1200, -1200, 400, 0, "BlockworkBare", "FloorScreed", "CeilingConcrete", nullptr, Glow::Cold, {Papers, Bottles}, {0, 0}, {0, 0}, NoCurtains, -250, 60},
		{-1200, 0, 0, 1200, "BlockworkBare", "FloorScreed", "CeilingConcrete", nullptr, Glow::Dead, {Papers, Bottles}, {0, 0}, {0, 0}, NoCurtains, 300, -420},
		{0, 400, 400, 1200, "BlockworkBare", "FloorScreed", "CeilingConcrete", nullptr, Glow::None, {Papers, Bottles}, {0, 0}, {0, 0}, NoCurtains},
		{0, 0, 400, 400, "PaintWhite", "FloorScreed", "CeilingConcrete", nullptr, Glow::Dead, {Papers, Bottles}, {0, 0}, {0, 0}, NoCurtains},
		{400, -1200, 1200, 0, "BlockworkBare", "FloorScreed", "CeilingConcrete", nullptr, Glow::Dead, {Papers, Bottles}, {0, 0}, {0, 0}, NoCurtains, -200, 430},
		{400, 0, 1200, 1200, "PaintWhite", "FloorScreed", "CeilingConcrete", nullptr, Glow::Cold, {Papers, Bottles}, {0, 0}, {440, 1140}, NoCurtains, 200, 100}});
	LayTumbled(r, Cedar17());
	r.Put("Interior/DrillYellow", -300, -300, Way::East, 40);
	r.Put("Interior/HelmetYellow", -500, -120, Way::East, 70);
	r.Put("Interior/CableOrange", 960, 500, Way::East, 60);
	LayToppled(r, {
		{"Interior/ShelfSpares", Toppled::OnSide, -685, 828, 12, 131, 48, 203},
		{"Interior/InsulationRolls", Toppled::Standing, -86, -794, 35, 0, 0, 99},
		{"Interior/InsulationRolls", Toppled::Standing, -250, 770, 60, 0, 0, 99},
		{"Interior/LockersShut", Toppled::OnSide, -423, -6, 68, 92, 51, 185}, {"Interior/LockersShut", Toppled::Propped, -35, 0, 0, 92, 51, 185},
		{"Interior/ShelfSpares", Toppled::OnSide, -63, -348, 68, 131, 48, 203},
		{"Interior/LockersShut", Toppled::OnSide, -800, 354, 52, 92, 51, 185},
		{"Interior/ShelfSpares", Toppled::OnSide, -425, -965, 118, 131, 48, 203},
		{"Interior/InsulationRolls", Toppled::Standing, -774, -254, 118, 0, 0, 99}});
}

/** The language school: three classrooms in the middle of a lesson, and the room where the teachers sat. */
inline void FurnishCedar16(RoomKit& r)
{
	const Vec3 sand{0.62, 0.55, 0.40};
	LayTiltedRooms(r, OfSchool, PanelsTornOut, {
		{0, -1200, 800, -420, "PaintSage", "FloorVinyl", "CeilingPanelsStained", "PanelOak", Glow::Cold, {School, Papers}, {30, 780}, {0, 0}, sand},
		{-390, 120, 386, 800, "PaintClay", "FloorVinyl", "CeilingPanelsClean", "PanelOak", Glow::Cold, {School, Books}, {30, 370}, {130, 780}, sand},
		{-1200, 240, -390, 800, "PaintBlueGrey", "FloorVinyl", "CeilingPanelsStained", "PanelOak", Glow::Dead, {School, Papers}, {-800, -400}, {250, 780}, sand},
		{820, 0, 1200, 700, "PaintWarm", "CarpetOfficeTiles", "CeilingPanelsClean", nullptr, Glow::Warm, {Papers, Books}, {0, 0}, {440, 690}, sand},
		{-1200, 800, 1200, 1200, "PaintWhite", "FloorTerrazzo", "CeilingPanelsStained", nullptr, Glow::Cold, {Papers, School}, {60, 700}, {0, 0}, NoCurtains},
		{-1200, -1200, 0, 120, "PaintWhite", "FloorTerrazzo", "CeilingPanelsStained", nullptr, Glow::Dead, {Papers, School}, {-700, -180}, {0, 0}, NoCurtains},
		{0, -420, 1200, 800, "PaintWhite", "FloorTerrazzo", "CeilingPanelsStained", nullptr, Glow::Cold, {Papers, School}, {0, 0}, {0, 0}, NoCurtains}});
	LayTumbled(r, Cedar16());
	r.Hang("Interior/BoardGreen", 6, -800, 150, Way::North);
	r.Hang("Interior/BoardGreen", -384, 520, 150, Way::North);
	r.Hang("Interior/BoardGreen", -396, 520, 150, Way::South);
	HangOnNail(r, "Interior/PosterVerbs", 180, -426, 170, Way::West, 38);
	HangOnNail(r, "Interior/PosterHello", 560, -426, 170, Way::West, 38);
	HangOnNail(r, "Interior/PosterHello", 200, 126, 170, Way::East, 38);
	HangOnNail(r, "Interior/PosterVerbs", -620, 246, 170, Way::East, 38);
	HangOnNail(r, "Interior/PinboardWall", 300, 806, 155, Way::East, 30);
	HangOnNail(r, "Interior/WallClockOffice", 500, 794, 220, Way::West, 12);
	LayToppled(r, {
		{"Interior/CabinetOffice", Toppled::OnSide, -601, -859, 12, 120, 45, 200},
		{"Interior/TvCart", Toppled::Standing, -845, -232, 88, 0, 0, 158},
		{"Interior/LockersShut", Toppled::OnSide, 816, -758, 68, 92, 51, 185},
		{"Interior/LockersShut", Toppled::OnSide, -883, -576, 88, 92, 51, 185},
		{"Interior/CabinetOffice", Toppled::OnSide, 332, -723, 118, 120, 45, 200},
		{"Interior/WaterCooler", Toppled::Standing, -155, -174, 88, 0, 0, 135},
		{"Interior/CabinetOffice", Toppled::OnSide, -930, 670, 12, 120, 45, 200},
		{"Interior/TvCart", Toppled::Standing, -274, -686, 52, 0, 0, 158},
		{"Interior/LockersShut", Toppled::OnSide, 147, -147, 35, 92, 51, 185},
		{"Interior/VendingMachine", Toppled::OnSide, 790, 1085, 8, 92, 78, 183},
		{"Interior/CabinetOffice", Toppled::OnSide, -450, -60, 100, 120, 45, 200},
		{"Interior/WaterCooler", Toppled::Standing, -970, -920, 118, 0, 0, 135},
		{"Interior/CabinetOffice", Toppled::OnSide, 470, -60, 12, 120, 45, 200},
		{"Interior/TvCart", Toppled::Standing, -944, 15, 150, 0, 0, 158},
		{"Interior/LockersShut", Toppled::OnSide, 580, -669, 118, 92, 51, 185},
		{"Interior/LockersShut", Toppled::OnSide, -978, 1011, 35, 92, 51, 185}});
}

/** The gym: everything that was not screwed down rolled through it. */
inline void FurnishCedar15(RoomKit& r)
{
	const char* const mats = "Interior/MatsDrift";
	LayTiltedRooms(r, OfGym, LinesOnWires, {
		{-1200, 50, -350, 800, "PaintCharcoal", "FloorRaised", "CeilingConcrete", nullptr, Glow::Cold, {Papers, Bottles}, {0, 0}, {60, 440}, NoCurtains},
		{-350, 300, 386, 800, "PaintGrey", "FloorOak", "CeilingConcrete", nullptr, Glow::Warm, {mats, Bottles}, {-320, -20}, {0, 0}, NoCurtains},
		{-300, -1200, 200, -775, "PaintWhite", "FloorTilesGrey", "CeilingPanelsStained", "TilesMetro", Glow::Cold, {Papers, Bottles}, {0, 0}, {0, 0}, NoCurtains},
		{200, -1200, 600, -775, "PaintWhite", "FloorMosaicOld", "CeilingPanelsStained", "TilesMosaic", Glow::Dead, {Bottles, Papers}, {0, 0}, {0, 0}, NoCurtains},
		{600, -1200, 1200, 0, "PaintCharcoal", "FloorScreed", "CeilingConcrete", nullptr, Glow::Warm, {Bottles, Papers}, {620, 1130}, {0, 0}, NoCurtains},
		{-1200, 800, 1200, 1200, "BrickCharcoal", "FloorScreed", "CeilingConcrete", nullptr, Glow::Cold, {Papers, Bottles}, {0, 0}, {0, 0}, NoCurtains},
		{-1200, -1200, -300, 50, "BrickCharcoal", "FloorScreed", "CeilingConcrete", nullptr, Glow::Cold, {Papers, Bottles}, {0, 0}, {0, 0}, NoCurtains},
		{-300, -775, 600, 300, "BrickCharcoal", "FloorScreed", "CeilingConcrete", nullptr, Glow::None, {Papers, Bottles}, {0, 0}, {0, 0}, NoCurtains},
		{386, 0, 1200, 800, "BrickCharcoal", "FloorScreed", "CeilingConcrete", nullptr, Glow::Cold, {Papers, Bottles}, {0, 0}, {0, 0}, NoCurtains}});
	LayTumbled(r, Cedar15());
	HangPlumb(r, "Interior/PunchBag", -900, 220);
	HangPlumb(r, "Interior/PunchBag", -900, 380, 30);
	HangPlumb(r, "Interior/PunchBag", 180, 640, 60);
	HangOnNail(r, "Interior/PosterGym", 120, 794, 170, Way::West, 40);
	HangOnNail(r, "Interior/PosterGym", 1175, -640, 175, Way::South, 40);
	HangOnNail(r, "Interior/MirrorHall", -344, 380, 160, Way::North, 40);
	HangOnNail(r, "Interior/MirrorHall", 60, 794, 160, Way::West, 40);
	r.Hang("Interior/TowelRail", 206, -860, 130, Way::North);
}
}
