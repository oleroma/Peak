// Cedar 8, the first storey of the angled part: a flat on the high side, a small firm on the low one. Everything went to the +x and -y side
// of its room. Three rooms broke loose: one swung back until it is nearly level, and there almost nothing has moved.
#pragma once

#include "Common.h"
#include "Tilted.h"
#include "TornCover.h"

namespace PeakCore::Rooms
{
/** The curtains of each window along x = +-1175 or y = +-1175. Their rings slid to the low end of the rail, and the cloth hangs, swings or drags as it does in a room that leans. */
inline void TiltedCurtains(RoomKit& r, Way in, std::initializer_list<double> windows, const Vec3& tint)
{
	const bool alongX = in == Way::East || in == Way::West;
	const double wall = in == Way::East || in == Way::North ? -1174.5 : 1174.5;
	const Frame level = r.At(alongX ? 0.0 : wall, alongX ? wall : 0.0, 0.0, in);
	const double slope = -level.X.z, side = slope < 0 ? -1.0 : 1.0; // to which end they slid
	const bool steep = std::fabs(slope) > 0.2, off = level.Y.z < 0; // off the wall that leans over them
	const char* const whole = steep ? (off ? "Interior/CurtainSlidOutA" : "Interior/CurtainSlidInA") : (off ? "Interior/CurtainLeanOut" : "Interior/CurtainLeanIn");
	const char* const hurt = steep ? (off ? "Interior/CurtainSlidOutB" : "Interior/CurtainSlidInB") : (off ? "Interior/CurtainLeanOutTorn" : "Interior/CurtainLeanInTorn");
	for (const double at : windows)
	{
		const double kind = r.Some(0.0, 1.0), first = r.Some(0.85, 1.15), second = r.Some(0.8, 1.05), apart = r.Some(62.0, 96.0), high = r.Some(0.97, 1.0);
		const auto hang = [&](const char* model, double along, double wide)
		{
			Frame f = level;
			f.Origin = level.Origin + level.X * along;
			r.Put(model, f, tint, {side * wide, 1, high});
		};
		const double middle = Dot(r.At(alongX ? at : wall, alongX ? wall : at, 0.0, in).Origin - level.Origin, level.X);
		if (kind < 0.2)
		{
			continue; // torn down altogether
		}
		if (kind < 0.7)
		{
			hang(whole, middle + side * 52.0, first);
		}
		if (kind > 0.5)
		{
			hang(kind > 0.84 || steep ? hurt : whole, middle + side * (kind > 0.7 ? 40.0 : 52.0 - apart), second);
		}
	}
}

/** The landing of the flat and the hall of the firm: coats, shoes and suitcases on one side, a waiting room on the other. */
inline void TiltedHall(RoomKit& r)
{
	LayTumbled(r, FlatsHall());
	Drift(r, {"Interior/PapersDrift", "Interior/OfficeDrift"}, 1150, -370, Way::South, 150);
	Drift(r, {"Interior/OfficeDrift"}, 1040, -584, Way::East, 130);
	r.Put("Interior/ShoesMen", 1130, 900, Way::East, 70);
	r.Put("Interior/ShoesWomen", 1146, 820, Way::South, 20);
	r.Put("Interior/HoodieFloor", 1090, 1000, Way::East, 40);
	r.Put("Interior/PapersLoose", 1080, -120, Way::East, 30);
	TiltedCurtains(r, Way::South, {902.5, 1097.5}, {0.62, 0.66, 0.60});
	HangOnNail(r, "Interior/MirrorHall", 1175, 600, 165, Way::South, 40);
	HangOnNail(r, "Interior/PosterLandings", 806, 180, 175, Way::North, 40);
	HangOnNail(r, "Interior/PinboardWall", 806, -330, 160, Way::North, 30);
	HangOnNail(r, "Interior/WallClockOffice", 1175, -600 + 30, 215, Way::South, 12);
	HangLamp(r, "Interior/LightTubeHanging", 980, 700, false);
	HangPlumb(r, "Interior/LightTubeHanging", 980, 60, 80);
	HangLamp(r, "Interior/LightTubeHanging", 960, -300, false, 90);
	r.OnFloor("Marks/DustSpread", 700, 960, 300, 260, 20, 0.8);
	r.OnWall("Marks/CrackStair", 806, 60, 200, Way::North, 220, 180, 0.8);
	r.OnCeiling("Marks/CrackA", 980, 260, 320, 240, 25, 0.8);
	r.Put("Interior/PlasterChunks", 940, 560, Way::East, 40);
}

inline void TiltedKitchen(RoomKit& r)
{
	LayTumbled(r, FlatsKitchen());
	Drift(r, {"Interior/PansDrift", "Interior/CrockeryDrift"}, -406, 650, Way::South, 280);
	Drift(r, {"Interior/CrockeryDrift"}, -845, 646, Way::East, 120);
	r.Put("Interior/CuttingBoard", -560, 700, Way::East, 30);
	r.Put("Interior/GlassShards", -700, 800, Way::East, 10);
	for (const double y : {700.0, 762.0})
	{
		r.Stand("Interior/KitchenWall60", r.At(-1174.5, y, 0, Way::North));
	}
	HangPlumb(r, "Interior/PendantMetal", -600, 850);
	TiltedCurtains(r, Way::West, {-1097.5, -902.5, -697.5, -502.5}, {0.72, 0.62, 0.40});
	r.OnFloor("Marks/SpillWine", -560, 820, 110, 90, 40, 0.8);
	r.OnCeiling("Marks/CrackB", -780, 900, 300, 260, 60, 0.8);
}

/** The rooms of the firm on the low side: copies, a meeting that broke up, and the room where somebody slept. */
inline void TiltedLowRooms(RoomKit& r)
{
	LayTumbled(r, FlatsCopy());
	Drift(r, {"Interior/OfficeDrift", "Interior/PapersDrift"}, -394, -1169, Way::East, 380);
	r.Put("Interior/PapersLoose", -200, -860, Way::East, 200);
	r.Put("Interior/PapersLoose", -90, -720, Way::East, 20);
	HangOnNail(r, "Interior/WhiteboardWall", -200, -566, 150, Way::West, 40);
	HangPlumb(r, "Interior/LightTubeHanging", -200, -760, 15);

	LayTumbled(r, FlatsMeeting());
	Drift(r, {"Interior/PapersDrift", "Interior/OfficeDrift"}, -1150, -1169, Way::East, 700);
	HangLamp(r, "Interior/LightTubeHanging", -700, -960, false);
	HangOnNail(r, "Interior/PosterMira", -406, -1110, 175, Way::South, 40);
	r.OnFloor("Marks/SpillCoffee", -520, -1070, 90, 80, 30, 0.8);

	LayTumbled(r, FlatsBedroom());
	r.Put("Interior/ClothesHeap", -850, -480, Way::East, 40);
	r.Put("Interior/JeansDropped", -940, -520, Way::East, 150);
	r.Put("Interior/BootsWinter", -840, -250, Way::East, 60);
	TiltedCurtains(r, Way::North, {-502.5, -697.5, -302.5}, {0.40, 0.46, 0.56});
	HangPlumb(r, "Interior/PendantDrum", -960, -480);

	// The low corner of the whole storey, and the strip beside the loose office.
	LayTumbled(r, FlatsCorner());
	Drift(r, {"Interior/OfficeDrift", "Interior/PapersDrift"}, 1175, -1150, Way::South, 300);
	Drift(r, {"Interior/PapersDrift"}, 6, -1175, Way::East, 230);
	r.OnFloor("Marks/DustSpread", 300, -900, 320, 260, 70, 0.8);
	r.OnWall("Marks/CrackCorner", 806, -590, 240, Way::West, 200, 180, 0.7);
}

/** The rooms with a frame of their own, whose floors have their middle at the origin. */
inline void LooseRooms(RoomKit& r, const Frame& living, const Frame& gutter, const Frame& office)
{
	LayTumbled(r, FlatsLiving(), living);
	r.On(living, "Interior/RugPersian", -60, 0, 0.1, 90);
	r.Put("Interior/LampTableB", RoomKit::Tipped(RoomKit::Turned(living, {340, 110, 17}, 0.6), 88));
	r.On(living, "Interior/MagazinesPile", -30, -75, 46, 15);

	// The corridor lies on its corner: what was on its floor is in the gutter, along x = 115.
	const Frame low = RoomKit::Turned(gutter, {115, 0, 0}, Pi * 0.5);
	r.Put("Interior/PapersDrift", RoomKit::Turned(low, {-60, 0, 0}, 0), {1, 1, 1}, {1, 0.35, 0.8});
	r.Put("Interior/BooksDrift", RoomKit::Turned(low, {120, 0, 0}, 0), {1, 1, 1}, {0.8, 0.3, 0.8});
	r.On(gutter, "Interior/ShoesSport", 96, 170, 0, 70);
	r.On(gutter, "Interior/ShoesWomen", 99, -210, 0, 110);
	r.On(gutter, "Interior/ToyCars", 92, 60, 0, 40);
	r.On(gutter, "Interior/Newspaper", 60, -120, 0.1, 30);

	LayTumbled(r, FlatsOffice(), office);
	const Frame wall = RoomKit::Turned(office, {0, -190, 0}, 0.0);
	r.Put("Interior/OfficeDrift", RoomKit::Turned(wall, {-130, 0, 0}, 0), {1, 1, 1}, {1, 0.8, 1});
	r.Put("Interior/PapersDrift", RoomKit::Turned(wall, {20, 0, 0}, 0), {1, 1, 1}, {1, 0.7, 1});
	r.Put("Interior/OfficeDrift", RoomKit::Turned(wall, {140, 0, 0.1}, 0), {1, 1, 1}, {0.95, 0.8, 1});
}

inline void FurnishTiltedFlats(RoomKit& r, const Frame& living, const Frame& gutter, const Frame& office)
{
	TiltedHall(r);
	TiltedKitchen(r);
	TiltedLowRooms(r);
	LooseRooms(r, living, gutter, office);
	r.TearWallEnds();
}
}
