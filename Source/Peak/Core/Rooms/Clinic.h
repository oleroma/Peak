// The evening clinic on storey 16. A lit sign over the door, an aquarium that still runs, and nobody at the desk. From the waiting room
// a corridor leads past an examination room, a doctor's room and the store to the hall where people were treated. The far end of that
// hall is gone: the tower that fell took the outer wall with it, and it is the way across. The rule here is one small light a room, each
// of another colour, and the dark between them.
#pragma once

#include "Office.h"

namespace PeakCore::Rooms
{
constexpr double ClinicHung = 30.0;
constexpr double ClinicPanels = RoomKit::StoreyTop - ClinicHung - 1.5; // the lower side of the hung ceiling
const Vec3 ClinicLeaf{0.62, 0.74, 0.72}, ClinicBlue{0.55, 0.68, 0.8};

inline RoomLook ClinicLook(const char* lower = "PaintSage")
{
	RoomLook look;
	look.Walls = "PaintOffice";
	look.Lower = lower;
	look.LowerTo = 112.0;
	look.Floor = "FloorVinyl";
	look.Ceiling = "CeilingPanelsClean";
	look.Skirting = "PaintCharcoal";
	look.Hung = ClinicHung;
	return look;
}

/** A panel of light in the hung ceiling. */
inline void ClinicLamp(RoomKit& r, double x, double y) { r.CeilingLamp("Interior/LightPanel60", x, y, false, 0, 56, 56, ClinicPanels); }
inline void ClinicLampOff(RoomKit& r, double x, double y) { r.Below("Interior/LightPanel60Off", x, y, ClinicPanels); }

/** Where one comes up the stairs: dark but for the sign over the door. */
inline void ClinicLanding(RoomKit& r)
{
	RoomLook look = ClinicLook();
	look.Hung = 0.0;
	look.Ceiling = "CeilingConcrete";
	r.Room(400, 400, 1200, 800, look);
	OfficeWindow(r, 1175, 510, Way::South, 0.0);
	OfficeWindow(r, 1175, 690, Way::South, 0.85, 7.0);
	LineWindows(r, Way::South, 425, 794, "PaintOffice");
	r.Hang("Interior/SignClinic", 600, 406, 246, Way::East);
	r.DoorLeaf("Interior/DoorOffice", 600, 400, Way::West, false, 96, 110, ClinicLeaf); // opens into the waiting room
	r.Put("Interior/SanitizerPost", 716, 432, Way::East, 8);
	r.Hang("Interior/Extinguisher", 820, 406, 92, Way::East);
	r.Hang("Interior/PosterChest", 930, 406, 150, Way::East);
	r.Stand("Interior/Wheelchair", 1040, 470, Way::South, 24);
	r.Below("Interior/SignExit", 520, 600, RoomKit::StoreyTop - RoomKit::Sheet, 90);
	r.Put("Interior/PapersLoose", 700, 560, Way::East, 40);
	r.Put("Interior/ShoeLost", 540, 690, Way::East, 110);
	r.OnFloor("Marks/WearPath", 600, 560, 110, 300, 0, 0.6);
	r.OnFloor("Marks/DirtFloor", 860, 620, 260, 220, 20, 0.7);
	r.OnWall("Marks/ScuffsA", 1010, 406, 50, Way::East, 180, 60, 0.6);
	ShakenWall(r, 900, 794, Way::West, 260);
}

inline void WaitingRoom(RoomKit& r)
{
	r.Room(0, -200, 1200, 400, ClinicLook());
	for (const double y : {-110.0, 110.0, 290.0})
	{
		OfficeWindow(r, 1175, y, Way::South, y < 0 ? 0.95 : y < 200 ? 0.35 : 0.8, y > 200 ? -9.0 : 0.0);
	}
	LineWindows(r, Way::South, -194, 394, "PaintOffice");

	// The desk, and what is behind it.
	const Frame desk = r.Stand("Interior/ReceptionDesk", 215, 0, Way::East, 0, {0.92, 0.95, 0.95});
	r.On(desk, "Interior/MonitorOnB", 46, 6, 74, 166);
	r.On(desk, "Interior/Keyboard", 48, -20, 74, 180);
	r.On(desk, "Interior/PhoneDesk", 4, -8, 74, 196);
	r.On(desk, "Interior/PaperTray", -50, 4, 74, 180);
	r.On(desk, "Interior/BinderRow", -108, 8, 74, 180);
	r.On(desk, "Interior/MugA", 84, -14, 74, 60);
	r.On(desk, "Interior/LampOffice", 94, 12, 74, 170);
	r.On(desk, "Interior/ClipboardNames", 20, 27, 110, -14);
	r.Put("Interior/ChairOffice", RoomKit::Tipped(r.At(330, -104, 27, Way::North, 28), 90));
	for (const double x : {60.0, 108.0, 156.0})
	{
		r.Stand(x > 100 && x < 120 ? "Interior/CabinetFilesOpen" : "Interior/CabinetFiles", x, -193, Way::East);
	}
	r.Put("Interior/ModelSpine", r.At(60, -168, 132.6, Way::East, 25));
	r.Put("Interior/BinderRow", r.At(150, -170, 132.6, Way::East));
	r.Hang("Interior/PinboardWall", 270, -194, 160, Way::East);
	r.Hang("Interior/WallClockOffice", 400, -194, 214, Way::East);
	r.Hang("Interior/NumberLed", 6, 106, 252, Way::North);
	r.Hang("Interior/DefibCabinet", 6, 218, 140, Way::North);
	r.Stand("Interior/WaterCooler", 26, 300, Way::North);
	r.Put("Interior/WasteBin", 30, 354, Way::North);
	r.Put("Interior/PapersLoose", 300, 112, Way::East, 200);
	r.Stand("Interior/Wheelchair", 352, 262, Way::North, -38);
	r.Put("Interior/BlanketThrown", 330, 330, Way::East, 25, ClinicBlue);
	r.Put("Interior/MagazinesPile", 180, 296, Way::East, 70);
	r.Put("Interior/MugA", RoomKit::Tipped(r.At(238, 226, RoomKit::Ground + 4, Way::East, 40), 90));
	r.OnFloor("Marks/SpillCoffee", 226, 210, 60, 50, 20, 0.8);
	r.Put("Interior/PapersLoose", 420, -96, Way::East, 77);

	// Seen through the door from the stairs.
	r.Stand("Interior/Aquarium", 600, -193, Way::East);
	r.Stand("Props/Plant", r.At(706, -160, RoomKit::Ground, Way::East), {{Surface::White, {-15, -15, 0}, {15, 15, 34}}});

	// Seats along the walls, and two rows back to back.
	r.Stand("Interior/SeatRow3", 870, 392, Way::West);
	r.Stand("Interior/SeatRow3", 1040, 392, Way::West);
	r.Stand("Interior/SeatRow3", 1150, 70, Way::South);
	r.Stand("Interior/SeatRow3", 870, 108, Way::East, 2);
	r.Stand("Interior/SeatRow3", 874, 98, Way::West, -1);
	r.Stand("Interior/LobbyTable", 1040, 264, Way::East, 12);
	r.Put("Interior/MagazinesPile", r.At(1034, 268, RoomKit::Ground + 39.2, Way::East, 40));
	r.Put("Interior/MugB", RoomKit::Tipped(r.At(1060, 246, RoomKit::Ground + 44, Way::East, 70), 90));
	r.Hang("Interior/LeafletRack", 722, 394, 135, Way::West);
	r.Hang("Interior/PosterHand", 1000, 394, 158, Way::West);
	r.Put("Interior/JacketChair", RoomKit::Turned(r.At(816, 392, 0, Way::West), {0, 1, 84}, 0));
	r.Put("Interior/Backpack", 926, 330, Way::West, 24);
	r.Put("Interior/MagazinesPile", 890, 200, Way::East, 130);
	r.Put("Interior/CrutchesPair", 716, 390, Way::West);
	r.Put("Interior/ShoesChild", 860, -40, Way::East, 60);

	// The corner of the children.
	r.Put("Interior/RugRound", 960, -98, Way::East, 0, {0.9, 0.95, 1.0});
	const Frame low = r.Stand("Interior/TableChild", 965, -100, Way::East);
	r.On(low, "Interior/DrawingsChild", 0, 0, 47.1, 24);
	r.Put("Interior/BeadMaze", 1066, -166, Way::East, 18);
	r.Stand("Interior/ChairChild", 906, -92, Way::North, 14, {0.75, 0.2, 0.14});
	r.Put("Interior/ChairChild", RoomKit::Tipped(r.At(984, -26, 14.5, Way::East, 150), 90), {0.2, 0.38, 0.62});
	r.Put("Interior/BlocksWooden", 850, -128, Way::East, 60);
	r.Hang("Interior/PinboardWall", 960, -194, 142, Way::East, {0.9, 0.95, 1.0});

	ClinicLamp(r, 270, 130);
	ClinicLampOff(r, 600, 130);
	ClinicLampOff(r, 960, 130);
	r.Below("Interior/VentCeiling", 440, -60, ClinicPanels);
	r.Below("Interior/SmokeDetector", 780, 60, ClinicPanels);
	r.Put("Interior/CeilingPanelBroken", 700, 250, Way::East, 33);
	r.OnFloor("Marks/WearPath", 420, 150, 120, 420, 74, 0.55);
	r.OnFloor("Marks/DustSpread", 700, 250, 200, 170, 10, 0.8);
	r.OnFloor("Marks/DirtFloor", 960, 230, 250, 200, 0, 0.6);
	r.OnWall("Marks/DirtSkirting", 480, -194, 30, Way::East, 180, 60, 0.6);
	r.OnWall("Marks/CrackCorner", 1090, -194, 250, Way::East, 100, 90, 0.8);
	r.Hang("Interior/SwitchDouble", 520, 394, 112, Way::West);
}

/** Twelve metres with a window at the end, one lamp at each third and only the first of them alive. */
inline void ClinicCorridor(RoomKit& r)
{
	r.Room(-1200, 6, 0, 206, ClinicLook());
	OfficeWindow(r, -1175, 110, Way::North, 0.0);
	LineWindows(r, Way::North, 12, 200, "PaintOffice");
	ClinicLamp(r, -330, 106);
	r.Below("Interior/LightPanelHanging", -690, 106, ClinicPanels, 12);
	ClinicLampOff(r, -1020, 106);
	r.Put("Interior/CeilingPanelsFallen", -742, 92, Way::East, 70);
	r.OnFloor("Marks/DustSpread", -740, 100, 260, 170, 90, 0.9);

	// A stretcher that got as far as this, on its wheels no more.
	r.Stand("Interior/Stretcher", -470, 166, Way::South, 3);
	r.Put("Interior/BlanketThrown", -468, 150, Way::South, 20, ClinicBlue);
	r.Put("Interior/DripStand", RoomKit::Leaning(r.At(-560, 146, 9, Way::East, 12), 83));
	r.Stand("Interior/SeatRow3", -1010, 197, Way::West);
	r.Stand("Interior/OxygenCart", -844, 40, Way::East, 200);
	r.Put("Interior/PapersLoose", -266, 74, Way::East, 15);
	r.Put("Interior/TowelStack", -520, 60, Way::East, 30);
	r.Hang("Interior/HandrailWall", -330, 200, 92, Way::West);
	r.Hang("Interior/HandrailWall", -510, 200, 92, Way::West);
	r.Hang("Interior/HandrailWall", -390, 12, 92, Way::East);
	r.Hang("Interior/DispensersWall", -56, 12, 138, Way::East);
	r.Hang("Interior/FireHoseCabinet", -870, 200, 128, Way::West);
	r.Hang("Interior/PosterHand", -960, 12, 152, Way::East);
	r.Below("Interior/SignExit", -480, 106, ClinicPanels, 90);
	r.Below("Interior/SprinklerHead", -160, 106, ClinicPanels);
	r.OnFloor("Marks/WearPath", -400, 100, 120, 560, 90, 0.6);
	r.OnFloor("Marks/DragMarks", -590, 100, 80, 260, 82, 0.8);
	r.OnFloor("Marks/DirtFloor", -960, 104, 260, 160, 0, 0.7);
	r.OnWall("Marks/ScuffsB", -300, 200, 60, Way::West, 200, 60, 0.7);
	r.OnWall("Marks/ScuffsA", -470, 12, 58, Way::East, 200, 60, 0.7);
	r.OnWall("Marks/CrackB", -830, 200, 230, Way::West, 130, 110, 0.8);
}

/** A couch under a lamp, a chart to read from the other side, and a desk that was in use a moment ago. */
inline void ExaminationRoom(RoomKit& r)
{
	r.Room(-406, 206, 0, 620, ClinicLook("PaintWhite"));
	r.DoorLeaf("Interior/DoorPanelWhite", -120, 206, Way::East, true, 100, 110, ClinicLeaf);
	r.Stand("Interior/ExamCouch", -196, 612, Way::West);
	r.Stand("Interior/LampExam", -238, 500, Way::East, 8);
	r.Stand("Interior/StoolClinic", -158, 498, Way::East);
	r.Hang("Interior/EyeChartLit", -352, 614, 152, Way::West);
	r.Hang("Interior/PosterHand", -110, 614, 158, Way::West);
	const Frame desk = r.Stand("Interior/DeskBench", -358, 374, Way::North);
	r.On(desk, "Interior/MonitorOnB", -24, -14, 74.2, 12);
	r.On(desk, "Interior/Keyboard", -20, 14, 74.2, 4);
	r.On(desk, "Interior/DoctorThings", 40, 6, 74.2, 14);
	r.On(desk, "Interior/PaperStack", -62, 4, 74.2, 8);
	r.Stand("Interior/ChairOfficeB", -284, 376, Way::South, 32);
	r.Stand("Interior/ChairVisitor", -350, 500, Way::North, -20);
	r.Stand("Interior/ScaleHeight", -8, 480, Way::South);
	r.Stand("Interior/TrolleyDrawers", -40, 562, Way::South, 6);
	r.Stand("Interior/SinkClinic", -262, 214, Way::East);
	r.Hang("Interior/DispensersWall", -262, 212, 164, Way::East);
	r.Hang("Interior/GloveBoxes", -340, 212, 150, Way::East);
	r.Stand("Interior/BinPedal", -330, 234, Way::East);
	r.Hang("Interior/CoatWhite", -6, 330, 176, Way::South);
	r.Put("Interior/PapersLoose", -250, 300, Way::East, 60);
	ClinicLampOff(r, -200, 400);
	r.OnFloor("Marks/DirtFloor", -180, 380, 220, 200, 30, 0.5);
	r.OnWall("Marks/DirtSkirting", -200, 614, 30, Way::West, 200, 60, 0.5);
}

/** The doctor's own room: books, a warm lamp, and a spine that is somebody until one looks twice. */
inline void DoctorsRoom(RoomKit& r)
{
	RoomLook look = ClinicLook(nullptr);
	look.Walls = "PaintBlueGrey";
	look.Floor = "FloorOak";
	look.Skirting = "PaintWhite";
	r.Room(-826, 206, -406, 620, look);
	r.DoorLeaf("Interior/DoorPanelWhite", -700, 206, Way::East, false, 104, 110, ClinicLeaf);
	r.Put("Interior/RugPersianBlue", -610, 430, Way::East, 3);
	const Frame desk = r.Stand("Interior/DeskExecutive", -600, 470, Way::West);
	r.On(desk, "Interior/LampDesk", 66, -12, 76, 200);
	r.On(desk, "Interior/ModelSpine", -70, -4, 76, 160);
	r.On(desk, "Interior/DoctorThings", 4, 14, 76, 190);
	r.On(desk, "Interior/BooksStack", 34, -20, 76, 10);
	r.Stand("Interior/ChairOfficeC", -590, 556, Way::West, 24);
	r.Stand("Interior/ChairVisitor", -590, 384, Way::East, 16);
	r.Put("Interior/ChairVisitor", RoomKit::Tipped(r.At(-520, 350, 33, Way::East, -40), 90));
	for (const double x : {-770.0, -688.0})
	{
		FillBookcase(r, r.Stand("Interior/BookcaseTall", x, 613, Way::West));
	}
	r.Hang("Interior/PosterChest", -500, 614, 158, Way::West);
	r.Hang("Props/PictureOxbow", -412, 470, 160, Way::South);
	r.Stand("Interior/CabinetOffice", -470, 214, Way::East);
	r.Stand("Props/Plant", r.At(-440, 570, RoomKit::Ground, Way::East), {{Surface::White, {-15, -15, 0}, {15, 15, 34}}});
	r.Put("Interior/PapersLoose", -700, 330, Way::East, 100);
	r.Put("Interior/BookOpen", -600, 300, Way::East, 40);
	ClinicLampOff(r, -616, 410);
}

/** Medicine behind glass, half of it on the floor. It joins the corridor and the hall. */
inline void ClinicStore(RoomKit& r)
{
	r.Room(-400, -400, 0, 6, ClinicLook("TilesMetro"));
	r.DoorLeaf("Interior/DoorPanelWhite", -200, 6, Way::West, true, 88, 110, ClinicLeaf);
	r.Stand("Interior/CabinetMedicine", -120, -392, Way::East);
	r.Stand("Interior/CabinetMedicine", -206, -392, Way::East, 0, {0.96, 0.97, 1.0});
	r.Put("Interior/MedicineSpilled", -168, -296, Way::East, 12);
	r.Put("Interior/MedicineSpilled", -236, -238, Way::East, 200);
	const Frame bench = r.Stand("Interior/SteelCounter", -10, -170, Way::South);
	r.On(bench, "Interior/SwabJars", -40, 22, 90.4, 6);
	r.On(bench, "Interior/TrayInstruments", 6, 34, 90.4, 10);
	r.On(bench, "Interior/SharpsBin", 54, 24, 90.4, 180);
	r.Stand("Interior/FridgeShut", -46, -300, Way::South);
	r.Hang("Interior/GloveBoxes", -6, -190, 150, Way::South);
	r.Stand("Interior/OxygenCart", -350, -366, Way::East, 160);
	r.Stand("Interior/OxygenCart", -318, -372, Way::East, 190);
	r.Put("Interior/ParcelStack", -346, -44, Way::North, 8);
	ClinicLamp(r, -200, -190);
	r.Below("Interior/VentCeiling", -90, -90, ClinicPanels);
	r.OnFloor("Marks/DirtFloor", -200, -160, 200, 220, 0, 0.6);
	r.OnWall("Marks/LeakStrip", -300, -394, 230, Way::East, 120, 120, 0.7);
}

/** Three couches between curtains. The first is lit by two radiographs, the second by a lamp somebody left on, the third hangs over the edge. */
inline void TreatmentHall(RoomKit& r)
{
	constexpr double Torn = -820.0;
	r.Room(Torn, -400, -400, 6, ClinicLook());
	RoomLook bare = ClinicLook();
	bare.Hung = 0.0;
	bare.Ceiling = "CeilingConcrete";
	r.Room(-1200, -400, Torn, 6, bare);
	r.DoorFrames(-1170, -390, 0, 210, "Interior/DoorFrame90", nullptr, {0.86, 0.9, 0.9});
	r.DoorLeaf("Interior/DoorOffice", -610, 6, Way::West, true, 171, 110, ClinicLeaf);

	r.Hang("Interior/XrayBoxOn", -478, 0, 152, Way::West);
	r.Stand("Interior/ExamCouch", -462, -286, Way::South);
	r.Stand("Interior/StoolClinic", -516, -166, Way::East);
	r.Stand("Interior/CurtainClinicOpen", -632, -308, Way::South);
	r.Stand("Interior/MonitorPatient", -426, -152, Way::South, -20);

	r.Stand("Interior/ExamCouch", -700, -284, Way::South);
	r.Stand("Interior/LampExam", -790, -300, Way::North, -14);
	r.Stand("Interior/TrolleyDrawers", -672, -196, Way::East, 24);
	r.Stand("Interior/CurtainClinic", -866, -308, Way::South);
	r.Stand("Interior/CurtainClinicOpen", -550, -214, Way::West);
	r.Put("Interior/BlanketThrown", RoomKit::Turned(r.At(-732, -250, RoomKit::Ground + 66, Way::South), {0, 0, 0}, 0.3), ClinicBlue);
	r.Hang("Interior/GloveBoxes", -590, -394, 146, Way::East);

	// The last one was thrown towards the gap, and its paper leads there.
	r.Stand("Interior/ExamCouch", -930, -330, Way::East, -13);
	r.Put("Interior/PaperStrip", -1010, -190, Way::West, -14);
	r.Stand("Interior/CurtainClinicTorn", -960, -212, Way::East, -3);
	r.Put("Interior/DripStand", RoomKit::Leaning(r.At(-1060, -110, 9, Way::East, 200), 83));
	r.Put("Interior/StoolClinic", RoomKit::Tipped(r.At(-960, -96, 18.5, Way::East, 50), 90));
	r.Put("Interior/TrayInstruments", RoomKit::Leaning(r.At(-900, -120, 1, Way::East, 40), 4));
	r.Put("Interior/MedicineSpilled", -880, -80, Way::East, 60);
	r.Put("Interior/PapersLoose", -1060, -60, Way::East, 150);
	r.Put("Interior/PlasterPileSmall", -1110, -350, Way::East, 40);
	r.Put("Interior/PlasterChunks", -1080, -290, Way::East, 200);
	r.Put("Interior/CrumbsWall", -980, -14, Way::West);
	r.Put("Interior/CeilingPanelsFallen", -880, -190, Way::East, 15);
	r.Hang("Interior/WallTornEnd", -1174, 0, 0, Way::West);

	// What was above the panels.
	constexpr double High = RoomKit::StoreyTop - RoomKit::Sheet - 30.0;
	r.Put("Interior/CableTray", r.At(-920, -60, High, Way::East));
	r.Put("Interior/PipeSprinkler", r.At(-920, -130, High, Way::East));
	r.Put("Interior/DuctStraight", RoomKit::Leaning(r.At(-930, -250, High - 26, Way::East, 4), 12));
	r.Put("Interior/CeilingPanelBroken", RoomKit::Leaning(r.At(-832, -120, ClinicPanels - 28, Way::East, 4), 58));
	r.Put("Interior/CeilingPanelBroken", RoomKit::Leaning(r.At(-836, -336, ClinicPanels - 24, Way::East, 92), 47));
	r.Below("Interior/LightTubeHanging", -960, -60, High - 8, 60);
	ClinicLampOff(r, -700, -100);
	ClinicLampOff(r, -500, -200);

	r.Stand("Interior/BinPedal", -790, -24, Way::West);
	r.OnFloor("Marks/DragMarks", -1040, -230, 90, 260, 80, 0.9);
	r.OnFloor("Marks/DustSpread", -1040, -200, 300, 340, 0, 0.9);
	r.OnFloor("Marks/DustFootprints", -760, -110, 110, 300, 90, 0.7);
	r.OnFloor("Marks/PaperScraps", -960, -150, 200, 160, 30, 0.8);
	r.OnWall("Marks/CrackA", -1000, -394, 210, Way::East, 180, 160, 0.9);
	r.OnWall("Marks/PlasterOff", -1090, 0, 190, Way::West, 110, 130, 0.9);
	r.OnWall("Marks/SootSoft", -1120, -394, 230, Way::East, 160, 170, 0.6);
}

inline void FurnishClinic(RoomKit& r)
{
	ClinicLanding(r);
	WaitingRoom(r);
	ClinicCorridor(r);
	ExaminationRoom(r);
	DoctorsRoom(r);
	ClinicStore(r);
	TreatmentHall(r);
}
}
