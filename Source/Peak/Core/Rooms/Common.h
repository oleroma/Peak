// What several kinds of rooms have in common: dressed windows, filled shelves, laid tables, and what falls down when a building shakes.
#pragma once

#include "../Indoors.h"

namespace PeakCore::Rooms
{
/** Where things look, short: Way::East. Outside this namespace many things are called Way. */
using Way = Quarter;

/** What stands between the windows of an outer wall, for every tile of it along the wall: where the piers are and how high the openings go. */
struct WindowPlan
{
	double Piers[3][2] = {{0, 35}, {185, 215}, {365, 400}}; // Core/TowerWalls.h has the same numbers for the outside
	double Head = 300.0;
};

/** The inner side of an outer wall above its parapet: the piers and the lintel, down to the pane. Where the tower has them as walls of its own nothing is added. */
inline void LineWindows(RoomKit& r, Way in, double from, double to, const char* finish, const WindowPlan& plan = {}, double depth = 11.0)
{
	const bool alongX = in == Way::East || in == Way::West;
	const double out = in == Way::East || in == Way::North ? -1.0 : 1.0, face = out * 1175.0;
	const auto board = [&](double a, double b, double low, double high)
	{
		a = std::max(a, from);
		b = std::min(b, to);
		const double middle = (a + b) * 0.5, inside = face + out * 3.0;
		if (b - a < 1 || (alongX ? r.IsSolid(middle, inside, (low + high) * 0.5) : r.IsSolid(inside, middle, (low + high) * 0.5)))
		{
			return;
		}
		const double near = std::min(face, face + out * depth), far = std::max(face, face + out * depth);
		r.Board(finish, alongX ? Vec3{a, near, low} : Vec3{near, a, low}, alongX ? Vec3{b, far, high} : Vec3{far, b, high});
	};
	for (double tile = -1200.0; tile < 1200.0; tile += 400.0)
	{
		if (tile + 400.0 <= from || tile >= to)
		{
			continue;
		}
		for (const double (&pier)[2] : plan.Piers)
		{
			board(tile + pier[0], tile + pier[1], 90, plan.Head);
		}
		board(tile, tile + 400.0, plan.Head, RoomKit::StoreyTop - RoomKit::Sheet);
	}
}

/** The middle of the lower edge of a window: the inner face of its wall, and the way that looks into the room. */
struct WindowPlace
{
	double X, Y;
	Way In;
	double Wide = 150.0, Sill = 90.0, Head = 300.0;
};

struct WindowLook
{
	const char* Curtain = "Interior/CurtainOpen"; // one on each side, null for none
	const char* Sheer = nullptr;                  // across the glass
	Vec3 Cloth{1, 1, 1};
	bool bRadiator = true;
	const char* Board = "PaintWhite";             // the sill
	double Depth = 11.0;                          // from the pane to the inner face of the wall
};

/** A sill, a radiator below it and what hangs in front of the glass. */
inline void DressWindow(RoomKit& r, const WindowPlace& w, const WindowLook& look)
{
	const Frame f = r.At(w.X, w.Y, 0, w.In);
	r.Board(look.Board, f, {-w.Wide * 0.5 - 2, -look.Depth, w.Sill}, {w.Wide * 0.5 + 2, 4.0, w.Sill + 2.6});
	if (look.bRadiator)
	{
		r.Stand("Interior/RadiatorPanel", RoomKit::Turned(f, {0, 0.4, RoomKit::Ground}, 0));
	}
	const double stretch = (w.Head - 4.0) / 271.0, rail = (w.Wide + 70.0) / 253.0;
	if (look.Curtain || look.Sheer)
	{
		r.Put("Interior/CurtainRail", RoomKit::Turned(f, {0, 0.4, 0}, 0), {1, 1, 1}, {rail, 1, stretch});
	}
	if (look.Sheer)
	{
		for (const double side : {-0.25, 0.25})
		{
			r.Put(look.Sheer, RoomKit::Turned(f, {side * (w.Wide + 40.0), -1.5, 0}, 0), look.Cloth, {(w.Wide + 40.0) / 202.0, 1, stretch});
		}
	}
	if (look.Curtain)
	{
		for (const double side : {-1.0, 1.0})
		{
			const double some = r.Some(0.85, 1.2);
			r.Put(look.Curtain, RoomKit::Turned(f, {side * (w.Wide * 0.5 + 6.0), 2.0, 0}, 0), look.Cloth, {side * some, 1, stretch});
		}
	}
}

/** Books and what lies between them, in a BookcaseTall. Shaken, some shelves have lost theirs. */
inline void FillBookcase(RoomKit& r, const Frame& shelf, double empty = 0.12)
{
	static constexpr double Heights[] = {8.2, 46.0, 81.0, 114.0, 145.0, 173.0};
	static constexpr const char* Low[] = {"Interior/BooksRowA", "Interior/BooksRowB"};
	static constexpr const char* High[] = {"Interior/BooksRowC", "Interior/BooksRowD", "Interior/BooksRowA"};
	for (size_t n = 0; n < std::size(Heights); ++n)
	{
		for (const double x : {-19.0, 18.5})
		{
			if (r.Maybe(empty))
			{
				if (r.Maybe(0.6))
				{
					r.On(shelf, "Interior/BooksStack", x, 14, Heights[n], r.Some(-20, 20));
				}
				continue;
			}
			const char* books = n < 2 ? High[r.Rng.Index(3)] : Low[n < 4 ? r.Rng.Index(2) : 1];
			r.On(shelf, books, x, r.Some(24, 27), Heights[n]);
		}
	}
}

/** Pendant lamp whose lower edge is at this height, on a cord as long as it takes. */
inline void Pendant(RoomKit& r, const char* model, double x, double y, double low, double turnDeg = 0.0, const Vec3& tint = {1, 1, 1})
{
	const DecorModel* lamp = FindDecor(model);
	const double top = low - (lamp ? lamp->Low.z : -90.0);
	r.Below(model, x, y, top, turnDeg, tint);
	if (top < RoomKit::StoreyTop - 1)
	{
		r.Board("BlackPlastic", {x - 0.35, y - 0.35, top - 1}, {x + 0.35, y + 0.35, RoomKit::StoreyTop});
		r.Board("PaintWhite", {x - 5, y - 5, RoomKit::StoreyTop - 3}, {x + 5, y + 5, RoomKit::StoreyTop});
	}
}

/** Plates, glasses and food for so many people on each long side of a table whose top is at this height. */
inline void LayTable(RoomKit& r, const Frame& table, double top, double half, int seats, double step, bool interrupted)
{
	static constexpr const char* Used[] = {"Interior/PlaceSettingUsed", "Interior/PlaceSettingUsed", "Interior/PlaceSettingSpilled"};
	for (const double side : {-1.0, 1.0})
	{
		for (int n = 0; n < seats; ++n)
		{
			const double x = (n - (seats - 1) * 0.5) * step;
			const double turn = (side > 0 ? 0 : 180) + r.Some(-4, 4), off = r.Some(-2, 2);
			r.On(table, interrupted ? Used[r.Rng.Index(3)] : "Interior/PlaceSettingClean", x + off, side * (half - 19), top, turn);
		}
	}
}

/** What a shake brings down along a wall: dust from the ceiling, crumbs of plaster, a crack. */
inline void ShakenWall(RoomKit& r, double x, double y, Way way, double wide, bool cracked = true)
{
	const Vec3 out = RoomKit::Step(way);
	const bool alongX = way == Way::East || way == Way::West;
	r.OnFloor("Marks/DustStrip", x + out.x * 28, y + out.y * 28, wide, 60, alongX ? (way == Way::East ? 180 : 0) : (way == Way::North ? 90 : -90), 0.8, wide / 200.0);
	if (cracked)
	{
		r.OnWall("Marks/CrackA", x + (alongX ? r.Some(-0.2, 0.2) * wide : 0), y + (alongX ? 0 : r.Some(-0.2, 0.2) * wide), 258, way, 90, 150, 0.85);
	}
}

/** Where a piece of the ceiling came down: an uneven black hole with a broken edge, about as wide as this. */
inline void CeilingHole(RoomKit& r, double x, double y, double size, const char* rim = "GypsumBroken")
{
	// Middle and half of its sides as shares of the size, and how far it is turned.
	static constexpr double Cuts[][5] = {{0, 0, 0.40, 0.27, 9}, {0.15, -0.13, 0.27, 0.22, 37}, {-0.17, 0.12, 0.27, 0.20, -21}, {0.20, 0.14, 0.20, 0.17, 66}, {-0.24, -0.11, 0.19, 0.16, 48}, {0.02, 0.24, 0.16, 0.12, 14}};
	const Frame hole = RoomKit::Turned(r.Floor, {x, y, 0}, r.Some(0, 2 * Pi));
	constexpr double High = RoomKit::StoreyTop - RoomKit::Sheet;
	double low = High - 0.2;
	for (const bool edge : {true, false})
	{
		const double more = edge ? 4.5 : 0.0;
		for (const auto& cut : Cuts)
		{
			low -= 0.05; // two in one plane would flicker
			const double wide = cut[2] * size + more, deep = cut[3] * size + more;
			r.Board(edge ? rim : "BlackPlastic", RoomKit::Turned(hole, {cut[0] * size, cut[1] * size, 0}, cut[4] * DegToRad), {-wide, -deep, low}, {wide, deep, High});
		}
	}
}
}
