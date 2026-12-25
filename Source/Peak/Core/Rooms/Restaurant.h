// The restaurant below the flats: dark green above walnut, a floor of old mosaic, a lamp low over every table. Everybody left
// between two courses. Whoever comes in stands before the bar. Booths line the windows, the hall lies where the fallen tower tore
// the edge off, and in the middle is the kitchen, white and cold behind its doors.
// Its lamps are small on purpose: warm pools on white cloths, and walls that fall off into the dark.
#pragma once

#include "Common.h"

namespace PeakCore::Rooms
{
inline RoomLook RestaurantLook()
{
	RoomLook look;
	look.Walls = "PaintGreenDeep";
	look.Lower = "PanelWalnut";
	look.LowerTo = 112;
	look.Floor = "FloorMosaicOld";
	look.Ceiling = "CeilingTinDark";
	look.Skirting = "PanelWalnut";
	look.SkirtingHigh = 12;
	look.Cornice = "PanelWalnut";
	return look;
}

constexpr double TableTop = 75.2;
const Vec3 Linen{0.60, 0.53, 0.41}, Moss{0.62, 0.72, 0.36}, Oxblood{0.058, 0.0105, 0.0085};
constexpr double LampLow = 163.0; // the edge of a lamp over a table: the faces of those who sit there stay out of its light

/** What stands in the middle of a table between those who ate at it: a runner, a light, wine and bread. */
inline void TableMiddle(RoomKit& r, const Frame& table, bool runner = true)
{
	if (runner)
	{
		r.On(table, "Interior/TableRunner", 0, 0, TableTop, 0, Moss);
	}
	const double candleY = r.Some(-3, 3), candleX = r.Some(-8, -2);
	r.On(table, "Interior/CandleGlass", candleX, candleY, TableTop + 0.2);
	const double wineY = r.Some(-4, 4), wineX = r.Some(8, 16);
	r.On(table, "Interior/BottleWine", wineX, wineY, TableTop + 0.2);
	if (r.Maybe(0.55))
	{
		const double turn = r.Some(-20, 20), y = r.Some(-2, 2), x = r.Some(-34, -28);
		r.On(table, "Interior/BreadBasket", x, y, TableTop + 0.2, turn);
	}
	if (r.Maybe(0.45))
	{
		const double turn = r.Some(-40, 40), y = r.Some(-3, 3), x = r.Some(30, 36);
		r.On(table, "Interior/MenuCard", x, y, TableTop + 0.2, turn);
	}
}

/** A table for four in the open room. Three chairs stand as they were pushed back, the fourth may lie on the floor. */
inline Frame DinnerTable(RoomKit& r, double x, double y, Way way, double turnDeg, bool fallen, const char* chair = "Interior/ChairDining")
{
	const Frame table = r.Stand("Interior/TableClothLong", x, y, way, turnDeg);
	LayTable(r, table, TableTop, 40, 2, 62, true);
	TableMiddle(r, table, false);
	Pendant(r, "Interior/PendantMetal", x, y, LampLow);
	int n = 0;
	for (const double side : {-1.0, 1.0})
	{
		for (const double along : {-31.0, 31.0})
		{
			const double yaw = side < 0 ? 0.0 : Pi;
			if (++n == 3 && fallen)
			{
				r.Put(chair, RoomKit::Tipped(RoomKit::Turned(table, {along - 26, side * 108, 26}, yaw + 0.5), 90));
				continue;
			}
			const double turned = yaw + r.Some(-0.22, 0.22);
			r.Stand(chair, RoomKit::Turned(table, {along + r.Some(-3, 3), side * r.Some(62, 78), 0}, turned));
		}
	}
	r.OnFloor("Marks/CrumbsScatter", x, y, 190, 170, r.Some(0, 90), 0.7);
	return table;
}

/** Bench, table, bench along the windows, six times. The backs are as high as somebody who crouches. */
inline void Booths(RoomKit& r)
{
	constexpr double X = 1078.0;
	static constexpr double Backs[] = {394.0, 200.0, 0.0, -200.0, -400.0, -600.0, -794.0};
	for (size_t n = 0; n < std::size(Backs); ++n)
	{
		if (n > 0)
		{
			r.Stand("Interior/BoothBench", X, Backs[n] + 0.6, Way::East, 0, Oxblood);
		}
		if (n + 1 < std::size(Backs))
		{
			r.Stand("Interior/BoothBench", X, Backs[n] - 0.6, Way::West, 0, Oxblood);
		}
		if (n == 0)
		{
			continue;
		}
		const double y = (Backs[n - 1] + Backs[n]) * 0.5;
		if (n == 3)
		{
			// Somebody climbed over this one.
			const Frame turned = RoomKit::Tipped(r.At(X - 58, y + 6, 42, Way::South, 8), 78);
			r.Stand("Interior/TableDark", RoomKit::Turned(turned, {0, 0, -38}, 0));
			r.Put("Interior/PlaceSettingSpilled", X + 24, y + 4, Way::East, 40);
			r.OnFloor("Marks/SpillWine", X - 10, y - 4, 90, 90, 40);
			r.OnFloor("Marks/GlassScatter", X, y, 110, 90, 15);
		}
		else
		{
			const Frame table = r.Stand("Interior/TableDark", X, y, Way::East, r.Some(-1, 1));
			LayTable(r, table, TableTop, 40, 2, 64, true);
			TableMiddle(r, table);
			r.OnFloor("Marks/CrumbsScatter", X - 6, y, 130, 90, r.Some(0, 40), 0.6);
		}
		if (n != 3 && n != 5) // two of them went out
		{
			Pendant(r, "Interior/PendantMetal", X, y, LampLow - 8);
		}
		else
		{
			r.Board("BlackPlastic", {X - 0.35, y - 0.35, n == 3 ? 180.0 : 262.0}, {X + 0.35, y + 0.35, RoomKit::StoreyTop});
		}
	}
	for (const double y : {-690.0, -510.0, -290.0, -110.0, 110.0, 290.0})
	{
		DressWindow(r, {1175, y, Way::South}, {"Interior/CurtainOpen", nullptr, Linen, false, "PanelWalnut"});
	}
}

/** What one sees from the door: a wall of lit bottles, the counter before it and the stools from which people jumped up. */
inline void RestaurantBar(RoomKit& r)
{
	const Frame shelf = r.Stand("Interior/BarBack", 628, -33.4, Way::East);
	r.On(shelf, "Interior/BottlesRow", -58, 38, 94);
	r.On(shelf, "Interior/ShakerSet", 24, 37, 94, 10);
	r.On(shelf, "Interior/PlateStack", 66, 34, 94);
	const Frame cold = r.Stand("Interior/BarFridge", 778, -33.4, Way::East);
	r.On(cold, "Interior/CoffeeMachineBar", 0, 27, 88, 0);
	r.Hang("Interior/NeonBar", 778, -33.6, 226, Way::East);

	for (const double x : {568.0, 688.0})
	{
		r.Stand("Interior/BarCounter", r.At(x, 128, 0, Way::East));
	}
	r.Stand("Interior/BarCounterEnd", r.At(503.2, 128, 0, Way::East));
	r.Stand("Interior/BarCounterEnd", r.At(752.8, 128, 0, Way::East));
	const Frame top = r.At(628, 128, 110, Way::East);
	r.On(top, "Interior/BeerTap", 44, -12, 0, 180);
	r.On(top, "Interior/CashRegister", -92, -8, 0, 180);
	r.On(top, "Interior/IceBucket", 100, 2, 0);
	r.On(top, "Interior/GlassBeer", 8, 16, 0);
	r.On(top, "Interior/GlassBeer", 22, 8, 0);
	r.On(top, "Interior/GlassShort", -36, 18, 0);
	r.On(top, "Interior/BottlesBeer", 74, 12, 0, 20);
	r.On(top, "Interior/MenuCard", -12, 6, 0, 150);
	r.On(top, "Interior/CandleGlass", -56, 14, 0);
	r.On(top, "Interior/CandleGlass", 64, 20, 0);
	r.On(top, "Interior/PlateDinner", -24, 14, 0, 40);
	r.Stand("Interior/GlassRackHanging", RoomKit::Turned(r.Floor, {628, 116, RoomKit::StoreyTop - RoomKit::Sheet}, 0));
	for (const double x : {540.0, 628.0, 716.0})
	{
		Pendant(r, "Interior/PendantBulb", x, 156, 196);
	}
	r.Stand("Interior/BarStoolPadded", 536, 182, Way::West, 12);
	r.Stand("Interior/BarStoolPadded", 596, 190, Way::West, -24);
	r.Stand("Interior/BarStoolPadded", 662, 178, Way::West, 8);
	r.Put("Interior/BarStoolPadded", RoomKit::Tipped(r.At(478, 208, 19, Way::West, 40), 90));
	r.OnFloor("Marks/GlassScatter", 700, 214, 130, 110, 70);
	r.OnFloor("Marks/SpillWine", 640, 236, 70, 70, 10);
	r.OnFloor("Marks/WearPath", 640, 300, 200, 90, 90, 0.5);

	// Bottles stand between those who wait and the booths.
	r.Stand("Interior/WineShelf", 846, 333, Way::South);
	r.Stand("Interior/WineShelf", 847, 333, Way::North);

	const Frame host = r.Stand("Interior/HostStand", 486, 322, Way::East, -22);
	r.On(host, "Interior/MenuCard", -14, -4, 107, 160);
	const Frame trolley = r.Stand("Interior/ServingTrolley", 392, 190, Way::North, 24);
	r.On(trolley, "Interior/PlateStack", -18, 2, 74);
	r.On(trolley, "Interior/PlateDinner", 14, -2, 74, 30);
	r.On(trolley, "Interior/BottleWater", 32, 8, 74);
	r.Stand("Interior/WineBucket", 372, 268, Way::East, 30);
	r.Put("Interior/PlaceSettingSpilled", 424, 120, Way::East, 70);
	r.Hang("Interior/SwitchDouble", 694, 393.5, 112, Way::West);
	r.Hang("Props/PictureHarvesters", 744, 393.5, 172, Way::West);
	r.Hang("Props/PictureOxbow", 1000, 393.5, 206, Way::West);
	r.CeilingLamp("Interior/CeilingLampFlat", 640, 282);
	r.Below("Interior/SmokeDetector", 760, 240);
	r.Below("Interior/SpeakerCeiling", 480, 220);
	r.Hang("Interior/SignExitWall", 600, 393.5, 238, Way::West);
	ShakenWall(r, 450, 393.5, Way::West, 110, false);
}

/** The edge where the other tower came through: pieces of the floor, flat and sharp, thrown over one another. The boxes are in CityLayout.h. */
inline void RestaurantEdge(RoomKit& r)
{
	for (int n = 0; n < 10; ++n)
	{
		const double y = -370 + n * 160.0;
		if (y > 780)
		{
			break; // beyond the wall
		}
		const double turn = r.Some(-24, 24), tilt = r.Some(-9, 9), over = r.Some(60, 120), up = r.Some(14, 30), grey = r.Some(0.62, 0.86);
		const Vec3 tint{grey, grey * 0.98, grey * 0.95};
		r.Put("Interior/SlabPieceA", RoomKit::Tipped(r.At(-372, y, 6, Way::North, turn), tilt), tint, {0.95, 0.6, 1});
		r.Put(n % 3 == 1 ? "Interior/SlabPieceA" : "Interior/SlabPieceB", RoomKit::Tipped(r.At(-366, y + 62, 24, Way::North, over), n % 2 == 0 ? up : -up), tint * 0.9, {0.72, 0.7, 1});
		if (n % 2 == 0)
		{
			r.Put("Interior/SlabChunks", RoomKit::Turned(r.At(-330, y + 40, 2, Way::North, over * 2), {0, 0, 0}, 0), tint, {0.6, 0.6, 0.6});
		}
	}
}

/** The hall in front of the hole: benches back to back, a round table, and what the edge of the fallen tower left of the wall. */
inline void RestaurantHall(RoomKit& r)
{
	for (const double y : {98.0, 244.0})
	{
		for (const Way way : {Way::North, Way::South})
		{
			const double out = way == Way::North ? 1.0 : -1.0;
			r.Stand("Interior/BoothBench", out * 0.6, y, way, 0, Oxblood);
			const Frame table = r.Stand("Interior/TableClothLong", out * 97, y, way, r.Some(-1.5, 1.5));
			LayTable(r, table, TableTop, 40, 2, 62, true);
			TableMiddle(r, table, false);
			if (way == Way::North || y < 200) // one of them went out
			{
				Pendant(r, "Interior/PendantMetal", out * 97, y, LampLow);
			}
			for (const double along : {-31.0, 31.0})
			{
				if (way == Way::South && y > 200 && along > 0)
				{
					r.Put("Interior/ChairDining", RoomKit::Tipped(r.At(-206, 300, 32, Way::South, -34), 90));
					continue;
				}
				const double turned = Pi + r.Some(-0.2, 0.2);
				r.Stand("Interior/ChairDining", RoomKit::Turned(table, {along + r.Some(-3, 3), r.Some(60, 70), 0}, turned));
			}
			r.OnFloor("Marks/CrumbsScatter", out * 100, y, 150, 140, r.Some(0, 90), 0.6);
		}
	}
	DinnerTable(r, 128, -178, Way::East, 7, true);

	const Frame round = r.Stand("Interior/TableClothRound", -168, -186, Way::East, 12);
	for (int n = 0; n < 5; ++n)
	{
		const double turn = (n * 72.0 + 20.0) * DegToRad, away = n == 2 ? 112.0 : r.Some(80, 88);
		if (n == 4)
		{
			r.Put("Interior/ChairDining", RoomKit::Tipped(RoomKit::Turned(round, {Exact::Cos(turn) * 128, Exact::Sin(turn) * 128, 26}, turn + 1.2), 90));
			continue;
		}
		r.Stand("Interior/ChairDining", RoomKit::Turned(round, {Exact::Cos(turn) * away, Exact::Sin(turn) * away, 0}, turn + 0.5 * Pi + r.Some(-0.15, 0.15)));
		r.On(round, n % 2 == 0 ? "Interior/PlaceSettingUsed" : "Interior/PlaceSettingSpilled", Exact::Cos(turn) * 42, Exact::Sin(turn) * 42, TableTop, (turn - 0.5 * Pi) / DegToRad);
	}
	r.On(round, "Interior/CandleGlass", 4, 3, TableTop);
	r.On(round, "Interior/WineBucket", 78, 78, RoomKit::Ground - RoomKit::Ground, 40);
	r.On(round, "Interior/BottleWine", -12, 6, TableTop);
	Pendant(r, "Interior/PendantDrum", -168, -186, 168);

	// Along the kitchen: what the waiters need, between pictures and lamps.
	const Frame side = r.Stand("Interior/SideboardWood", 323.5, -300, Way::South);
	r.On(side, "Interior/PlateStack", -58, 22, 94);
	r.On(side, "Interior/BowlStack", -34, 24, 94);
	for (const double x : {2.0, 13.0, 24.0, 35.0})
	{
		r.On(side, "Interior/GlassWine", x, r.Some(16, 30), 94);
	}
	r.On(side, "Interior/BottleWater", 52, 20, 94);
	r.On(side, "Interior/BottleWater", 62, 26, 94);
	r.Hang("Props/PictureCypresses", 323.6, -150, 168, Way::South);
	r.Hang("Interior/MirrorRound", 323.6, -300, 182, Way::South);
	r.Hang("Interior/LampWall", 323.6, -92, 186, Way::South);
	r.Hang("Interior/LampWall", 323.6, -222, 186, Way::South);
	r.Hang("Interior/Extinguisher", 323.6, -440, 92, Way::South);
	r.Hang("Interior/LampWall", 90, 393.5, 186, Way::West);
	r.Hang("Interior/LampWall", 300, 393.5, 186, Way::West);
	r.Hang("Props/PictureRouen", 196, 393.5, 172, Way::West);
	r.Hang("Props/PictureVenice", -300, -393.5, 172, Way::East);
	r.Hang("Interior/LampWall", -200, -393.5, 186, Way::East);
	r.Hang("Props/PictureEjiri", -100, -393.5, 172, Way::East);

	RestaurantEdge(r);
	r.Put("Interior/PlasterPileSmall", -312, 26, Way::North, 70);
	r.Put("Interior/BricksLoose", -300, 212, Way::North, 80);
	r.Put("Interior/BricksLoose", -306, -70, Way::East, 100);
	r.Put("Interior/PlasterPileSmall", -240, 340, Way::East, 40);
	r.Put("Interior/PlasterSheet", -210, -40, Way::East, 24);
	r.OnFloor("Marks/DustSpread", -230, 60, 240, 240, 30);
	r.OnFloor("Marks/DustSpread", -240, -300, 220, 220, 100);
	r.OnFloor("Marks/DustSpread", -180, 360, 220, 220, 200);
	r.OnFloor("Marks/DustFootprints", 40, 20, 100, 250, 70);
	r.OnFloor("Marks/GlassScatter", -250, 130, 150, 150, 60);
	r.OnCeiling("Marks/DirtCeilingEdge", -300, 0, 200, 60, 90);
	r.OnFloor("Marks/WearPath", 240, 0, 260, 90, 90, 0.5);
	r.Below("Interior/SprinklerHead", 40, -60);
	r.Below("Interior/SprinklerHead", -180, 40);
}

/** A birthday in the corner behind the stairs, with paper stars on the floor. */
inline void RestaurantCorner(RoomKit& r)
{
	for (const double x : {-296.0, -152.0})
	{
		r.Stand("Interior/BoothBench", x, 793.4, Way::West, 0, Oxblood);
		const Frame table = r.Stand("Interior/TableClothLong", x, 696, Way::West);
		LayTable(r, table, TableTop, 40, 2, 62, true);
		TableMiddle(r, table, false);
		for (const double along : {-31.0, 31.0})
		{
			if (x < -200 && along < 0)
			{
				r.Put("Interior/ChairDining", RoomKit::Tipped(r.At(-250, 556, 32, Way::East, 24), -90));
				continue;
			}
			const double turned = Pi + r.Some(-0.2, 0.2);
			r.Stand("Interior/ChairDining", RoomKit::Turned(table, {along + r.Some(-3, 3), r.Some(62, 74), 0}, turned));
		}
	}
	for (const double x : {-330.0, -262.0, -186.0, -118.0})
	{
		Pendant(r, "Interior/PendantBulb", x, 704, x < -300 || x > -150 ? 206 : 192);
	}
	r.OnFloor("Marks/Confetti", -220, 610, 180, 180, 20);
	r.OnFloor("Marks/Confetti", -110, 560, 180, 180, 110);
	r.OnFloor("Marks/PaperScraps", -180, 480, 120, 120, 40);
	r.OnFloor("Marks/CrumbsScatter", -200, 690, 260, 150, 0, 0.7);
	r.Hang("Props/PictureSunflowers", -224, 793.5, 184, Way::West);
	r.Hang("Interior/LampWall", -6.4, 720, 186, Way::South);
	r.Hang("Props/PictureIrises", -6.4, 640, 178, Way::South);
	r.Hang("Props/PictureWaterLilies", -6.4, 590, 160, Way::South);
	const Frame coats = r.At(-6.4, 480, 172, Way::South);
	r.Put("Interior/WallHooks", RoomKit::Turned(coats, {0, 0.4, 0}, 0));
	r.On(coats, "Interior/CoatHook", -20, 5, 0);
	r.On(coats, "Interior/ScarfHook", 6, 5, 0);
	r.On(coats, "Interior/CoatHookB", 24, 5, 0);
	r.Put("Interior/BricksLoose", -318, 520, Way::North, 90);
	r.OnFloor("Marks/DustSpread", -300, 560, 240, 240, 10);
}

/** Between the kitchen and the hole in the floor, where the waiters came out. */
inline void RestaurantBack(RoomKit& r)
{
	r.Stand("Interior/WineShelf", 621, -789, Way::East);
	r.Stand("Interior/WineShelf", 742, -789, Way::East);
	const Frame small = r.Stand("Interior/TableCloth", 430, -694, Way::East, 4);
	for (const double way : {-1.0, 1.0})
	{
		r.On(small, "Interior/PlaceSettingUsed", way * 20, 0, TableTop, way * 90);
		const double turned = way * 0.5 * Pi + r.Some(-0.2, 0.2);
		r.Stand("Interior/ChairDining", RoomKit::Turned(small, {way * r.Some(66, 76), 0, 0}, turned));
	}
	r.On(small, "Interior/CandleGlass", 0, -16, TableTop);
	r.On(small, "Interior/BottleWine", 2, 16, TableTop);
	Pendant(r, "Interior/PendantGlass", 430, -694, 168);
	DinnerTable(r, 124, -672, Way::North, 4, true);
	r.Hang("Interior/LampWall", 372, -526.5, 186, Way::West);
	r.Hang("Interior/LampWall", 590, -526.5, 186, Way::West);
	r.Hang("Props/PictureMatterhorn", 470, -526.5, 182, Way::West);
	r.Hang("Interior/SwitchLight", 642, -526.5, 112, Way::West);
	r.Hang("Props/PictureChrysanthemums", 6.4, -640, 176, Way::North);
	r.Hang("Props/PictureCypresses", 6.4, -720, 170, Way::North);
	r.Hang("Interior/LampWall", 6.4, -560, 186, Way::North);
	r.Put("Interior/PlaceSettingSpilled", 716, -640, Way::East, 200);
	r.OnFloor("Marks/WearPath", 720, -600, 200, 90, 90, 0.6);
	r.OnFloor("Marks/DustStrip", 420, -770, 300, 60, 0, 0.9, 1.5);
	r.OnFloor("Marks/DustSpread", 180, -740, 220, 160, 0);
	r.Put("Interior/PlasterPileSmall", 300, -756, Way::East, 30);
	r.Put("Interior/BricksLoose", 46, -770, Way::East, 10);

	// The wall of the kitchen beside the booths.
	for (const double y : {-460.0, -280.0, -100.0})
	{
		r.Hang("Interior/LampWall", 856.4, y, 186, Way::North);
	}
	r.Hang("Props/PictureOxbow", 856.4, -370, 170, Way::North);
	r.Hang("Interior/MirrorRound", 856.4, -190, 168, Way::North);
	r.Put("Interior/ChairDining", RoomKit::Tipped(r.At(888, -404, 24, Way::East, 6), 90));
	r.Put("Interior/PlaceSettingSpilled", 968, -150, Way::North, 20);
	r.OnFloor("Marks/WearPath", 932, -80, 520, 90, 90, 0.45, 2.6);
	r.OnFloor("Marks/DustFootprints", 936, -620, 100, 250, 176);
	r.OnFloor("Marks/DustSpread", 930, -760, 240, 200, 0);
	r.Below("Interior/SmokeDetector", 932, -300);
}

/** Tiles, steel, and the plates that were just going out. */
inline void RestaurantKitchen(RoomKit& r)
{
	RoomLook look;
	look.Walls = "PaintWhite";
	look.Lower = "TilesMetro";
	look.LowerTo = 200;
	look.Floor = "FloorQuarry";
	look.Ceiling = "CeilingPanelsClean";
	look.Skirting = "SteelPanel";
	look.SkirtingHigh = 10;
	r.Room(330, -520, 850, -40, look);

	// The cook's wall.
	r.Stand("Interior/SteelShelfPots", 408, -513.4, Way::East);
	const Frame range = r.Stand("Interior/RangePro", 566, -513.4, Way::East);
	r.On(range, "Interior/PotLarge", -36, 28, 96);
	r.On(range, "Interior/PanFrying", 6, 52, 96, -70);
	r.On(range, "Interior/PotSmall", -34, 56, 96, 20);
	r.Stand("Interior/HoodPro", RoomKit::Turned(r.Floor, {566, -457, RoomKit::StoreyTop - RoomKit::Sheet}, 0));
	r.Stand("Interior/BinKitchen", 812, -494, Way::East);
	r.OnWall("Marks/DirtCeilingEdge", 566, -513.5, 206, Way::East, 200, 40, 0.5);

	// In the middle the pass, with four plates under the lamps.
	r.Stand("Interior/PassCounter", 566, -272, Way::East);
	r.On(r.At(566, -272, 0, Way::East), "Interior/BowlStack", -74, 18, 90.4);

	const Frame prep = r.Stand("Interior/SteelCounter", 611, -46.6, Way::West);
	r.On(prep, "Interior/CuttingBoard", -30, 38, 90, 8);
	r.On(prep, "Interior/KnifeBlock", 40, 18, 90);
	r.On(prep, "Interior/FruitBowl", 8, 24, 90);
	const Frame pots = r.Stand("Interior/SteelCounter", 767, -46.6, Way::West);
	r.Stand("Interior/StockPots", RoomKit::Turned(pots, {-26, 36, 90}, 0));
	r.On(pots, "Interior/SpiceRack", 44, 14, 90);
	r.Hang("Interior/KnifeRail", 690, -46.6, 152, Way::West);
	r.Stand("Interior/SteelSink", 336.6, -196, Way::North);
	r.On(r.At(336.6, -196, 0, Way::North), "Interior/DishRack", 44, 36, 90);
	r.Hang("Interior/PaperTowel", 337, -88, 130, Way::North);
	r.Stand("Interior/FridgePro", 843.4, -262, Way::South);
	r.Stand("Interior/SteelShelfPots", 843.4, -428, Way::South);
	r.Hang("Interior/WallClockOffice", 843.4, -140, 236, Way::South);

	r.CeilingLamp("Interior/LightPanel60", 640, -170, false, 0, 56, 56);
	r.CeilingLamp("Interior/LightPanel60", 700, -400, false, 0, 56, 56);
	r.Below("Interior/VentCeiling", 470, -170);
	r.Below("Interior/SprinklerHead", 560, -330);
	r.Put("Interior/PanFrying", 640, -392, Way::East, 60);
	r.Put("Interior/PlateDinner", 726, -214, Way::East, 20);
	r.OnFloor("Marks/CrumbsScatter", 640, -390, 150, 150, 20);
	r.OnFloor("Marks/SpillCoffee", 700, -206, 80, 80, 20, 0.8);
	r.OnFloor("Marks/DirtFloor", 600, -400, 200, 200, 0, 0.6);
	r.OnFloor("Marks/DirtFloor", 470, -120, 200, 200, 90, 0.5);
	r.Hang("Interior/SwitchDouble", 540, -46.6, 112, Way::West);
	r.DoorLeaf("Interior/DoorSteelService", 460, -40, Way::West, true, 84, 120);
	r.DoorLeaf("Interior/DoorSteelService", 720, -520, Way::East, true, 96, 120);
}

/** The corner past the last booth burns, and across the hole lies what nobody can reach any more. */
inline void RestaurantBurning(RoomKit& r)
{
	const Vec3 burnt{0.035, 0.03, 0.028}, singed{0.15, 0.115, 0.09}; // right beside a fire anything paler still looks clean
	RoomLook look = RestaurantLook();
	r.Room(800, -1200, 1200, -800, look);
	r.Room(-400, -1200, 0, -800, look);
	r.Room(0, -1200, 800, -800, look);
	LineWindows(r, Way::East, 800, 1200, look.Walls);
	LineWindows(r, Way::East, -400, 400, look.Walls);
	r.Stand("Interior/BoothBench", 1078, -1168, Way::East, 0, {0.10, 0.05, 0.04});
	r.Stand("Interior/TableDark", 1086, -1080, Way::East, 6, burnt);
	r.Stand("Interior/ChairDining", 990, -1130, Way::North, 20, burnt);
	r.Put("Interior/ChairDining", RoomKit::Tipped(r.At(960, -1020, 30, Way::North, 70), 90), singed);
	DressWindow(r, {1175, -910, Way::South}, {"Interior/CurtainTorn", nullptr, burnt, false, "PlasterSooty"});
	DressWindow(r, {1175, -1090, Way::South}, {nullptr, nullptr, burnt, false, "PlasterSooty"});
	DressWindow(r, {910, -1175, Way::East}, {"Interior/CurtainTorn", nullptr, singed, false, "PlasterSooty"});
	DressWindow(r, {1090, -1175, Way::East}, {nullptr, nullptr, burnt, false, "PlasterSooty"});
	r.OnFloor("Marks/ScorchFloor", 1070, -1070, 260, 250);
	r.OnFloor("Marks/AshScatter", 980, -980, 220, 220, 30);
	r.OnFloor("Marks/AshScatter", 1080, -900, 180, 160, 120);
	r.OnCeiling("Marks/SootCeiling", 1020, -1030, 340, 300);
	r.OnWall("Marks/SootFan", 1174.4, -1000, 214, Way::South, 200, 250);
	r.OnWall("Marks/SootFanB", 1000, -1174.4, 214, Way::East, 220, 250);
	r.OnWall("Marks/SootStreaks", 1174.4, -830, 206, Way::South, 100, 250, 0.8);
	r.Put("Interior/PlasterChunks", 900, -870, Way::East, 40, singed);
	r.Put("Interior/PlasterPileSmall", 850, -1120, Way::East, 0, singed);

	const Frame far = r.Stand("Interior/TableDark", -190, -960, Way::East, 9);
	LayTable(r, far, TableTop, 40, 2, 62, true);
	for (const double side : {-1.0, 1.0})
	{
		r.Stand("Interior/ChairDining", RoomKit::Turned(far, {side * 30, side * 74, 0}, side < 0 ? 0.1 : Pi + 0.2));
	}
	DressWindow(r, {-110, -1175, Way::East}, {"Interior/CurtainOpen", nullptr, Linen, true, "PanelWalnut"});
	DressWindow(r, {-290, -1175, Way::East}, {"Interior/CurtainOpen", nullptr, Linen, true, "PanelWalnut"});
	r.OnFloor("Marks/DustSpread", -120, -900, 240, 240, 0);
}

/** Past the edge: this half of the hall went down with its floor. Its walls still stand, with what hung on them. */
inline void RestaurantBeyond(RoomKit& r)
{
	const RoomLook look = RestaurantLook();
	r.Room(-1200, -1200, -400, 1200, look);
	LineWindows(r, Way::North, -1200, 1200, look.Walls);
	LineWindows(r, Way::East, -800, -400, look.Walls);
	for (const double y : {-690.0, -290.0, 110.0, 510.0, 690.0})
	{
		const bool torn = y < 0;
		DressWindow(r, {-1175, y, Way::North}, {torn ? "Interior/CurtainTorn" : "Interior/CurtainOpen", nullptr, Linen, y > 600, "PanelWalnut"});
	}
	for (const double y : {-400.0, 0.0, 400.0})
	{
		r.OnWall("Marks/PlasterOffB", -1174.4, y + 60, 210, Way::North, 60, 120);
		r.OnWall("Marks/CrackCorner", -1174.4, y - 30, 262, Way::North, 120, 140);
	}
	r.OnWall("Marks/PlasterOffB", -300, -393.4, 250, Way::East, 160, 120);
	r.OnWall("Marks/SootStreaks", -1174.4, -200, 214, Way::North, 60, 240, 0.8);
	r.OnWall("Marks/LeakRun", -1174.4, 200, 210, Way::North, 50, 220, 0.8);
	// Lamps over tables that are not there any more. One of them still burns.
	Pendant(r, "Interior/PendantMetal", -560, -190, LampLow);
	r.Board("BlackPlastic", {-560.35, 190, 205}, {-559.65, 190.7, RoomKit::StoreyTop});
	r.Board("BlackPlastic", {-830.35, -20, 176}, {-829.65, -19.3, RoomKit::StoreyTop});
}

/** Before the door: coats, a mirror, and the carpet that led guests in. */
inline void RestaurantFoyer(RoomKit& r)
{
	RoomLook look;
	look.Walls = "WallpaperDamaskRed";
	look.Lower = "PanelWalnut";
	look.LowerTo = 112;
	look.Floor = "FloorTerrazzo";
	look.Skirting = "PanelWalnut";
	look.Cornice = "PanelWalnut";
	r.Room(400, 400, 1200, 800, look);
	LineWindows(r, Way::South, 400, 800, look.Walls);
	for (const double y : {510.0, 690.0})
	{
		DressWindow(r, {1175, y, Way::South}, {"Interior/CurtainOpen", nullptr, Linen, true, "PanelWalnut"});
	}
	r.Put("Interior/RugRunner", 600, 560, Way::East, 2);
	const Frame bench = r.Stand("Interior/BenchHall", 860, 793.4, Way::West);
	r.On(bench, "Interior/HatA", -34, 18, 45, 20);
	const Frame rack = r.At(690, 793.4, 172, Way::West);
	for (const double x : {-34.0, 34.0})
	{
		r.Put("Interior/WallHooks", RoomKit::Turned(rack, {x, 0.4, 0}, 0));
	}
	r.On(rack, "Interior/CoatHook", -52, 5, 0);
	r.On(rack, "Interior/CoatHookB", -14, 5, 0);
	r.On(rack, "Interior/ScarfHook", 18, 5, 0);
	r.On(rack, "Interior/CoatHook", 46, 5, 0, 0, {0.55, 0.42, 0.34});
	r.Put("Interior/RugPersian", 950, 600, Way::East, 5);
	r.Put("Interior/CoatRack", RoomKit::Tipped(r.At(930, 640, 24, Way::South, 26), 90)); // knocked over on the way out
	r.Put("Interior/HatA", 1010, 520, Way::East, 70);
	r.Put("Interior/ClothesHeap", 1050, 590, Way::East, 40, {0.35, 0.3, 0.28});
	r.Hang("Interior/MirrorHall", 1010, 793.4, 152, Way::West);
	r.Hang("Interior/LampWallOff", 800, 793.4, 188, Way::West);
	r.Hang("Interior/LampWall", 940, 793.4, 188, Way::West);
	r.Hang("Interior/LampWallOff", 740, 406.6, 188, Way::East); // the bar behind the door shall be the brighter one
	r.Hang("Interior/LampWallOff", 470, 406.6, 188, Way::East);
	r.Hang("Props/PictureHarvesters", 830, 406.6, 172, Way::East);
	r.Hang("Props/PictureVenice", 920, 406.6, 172, Way::East);
	r.Hang("Props/PictureRouen", 1030, 406.6, 172, Way::East);
	r.Hang("Interior/SignExitWall", 520, 793.4, 262, Way::West);
	r.Hang("Interior/CallPoint", 470, 793.4, 140, Way::West);
	r.Put("Props/Plant", 1120, 460, Way::East);
	r.Put("Interior/ShoeLost", 660, 640, Way::East, 60);
	r.Put("Interior/PapersLoose", 760, 560, Way::East, 40);
	r.Below("Interior/SmokeDetector", 800, 600);
	r.OnFloor("Marks/DustSpread", 720, 700, 200, 200, 20, 0.8);
	ShakenWall(r, 1000, 406.6, Way::East, 200, false);
	r.DoorLeaf("Interior/DoorEntrance", 600, 400, Way::East, false, 100, 130, {0.42, 0.30, 0.22});
}

/** Everything on the storey of the restaurant. */
inline void FurnishRestaurant(RoomKit& r)
{
	const RoomLook look = RestaurantLook();
	r.Room(-400, -400, 330, 400, look);
	// The bar stands before painted bricks.
	RoomLook bar = look;
	bar.Walls = "BrickCharcoal";
	bar.Lower = nullptr;
	r.Room(330, -40, 850, 60, bar);
	r.Room(330, 60, 850, 400, look);
	r.Room(850, -40, 1200, 400, look);
	r.Room(850, -800, 1200, -40, look);
	r.Room(0, -800, 850, -520, look);
	r.Room(0, -520, 330, -400, look);
	r.Room(-400, 400, 0, 800, look);
	LineWindows(r, Way::South, -1200, 400, look.Walls);
	RestaurantBar(r);
	Booths(r);
	RestaurantHall(r);
	RestaurantCorner(r);
	RestaurantBack(r);
	RestaurantKitchen(r);
	RestaurantBurning(r);
	RestaurantBeyond(r);
	RestaurantFoyer(r);
	r.DoorFrames(-1200, -1200, 1200, 1200);
}
}
