// What rooms are made of besides the boxes of CityLayout.h: surfaces, models by the names in Assets/manifest, and the marks that
// use, fire and collapse leave behind. RoomKit furnishes one storey with them. The rooms themselves are in Core/Rooms, one file for
// each kind.
//
// CityLayout builds the shell and the walls of a storey first. The kit looks at them, so paint and paper always follow what is
// really there, end at doorways and go round columns.
//
// The frame of a storey: x to the north, y to the east, z up from the floor, the middle of the tower at 0, 0. Models look along
// their y, so Quarter says where the front of a thing looks to. All lengths are centimetres.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <vector>

#include "Ballistics.h"
#include "DecorModels.h"
#include "Frame.h"
#include "PeakMath.h"
#include "Placed.h"

namespace PeakCore
{
/** Paint, paper, tiles or boards: a thin closed sheet in front of a box. Only looked at. */
struct Lining
{
	Frame Box; // the origin is the middle
	Vec3 Half;
	const char* Finish; // its name in finishes.json or surfaces.json, such as "PaintWarm"
};

/** Soot, cracks, stains and dust: a picture that lies on a surface. x to the right, z up, y out of the surface. */
struct Blemish
{
	const char* Id; // its entry in marks.json, such as "Marks/SootFan"
	Frame At;       // its middle
	double Wide, High;
	double Along = 1.0;    // how often the picture repeats along its width
	double Strength = 1.0; // 0 to 1
	Vec3 Tint{1, 1, 1};
};

/** The model of this name, null when there is none. */
inline const DecorModel* FindDecor(const char* id)
{
	const std::vector<DecorModel>& all = DecorModels();
	const auto found = std::lower_bound(all.begin(), all.end(), id, [](const DecorModel& m, const char* name) { return std::strcmp(m.Id, name) < 0; });
	return found != all.end() && std::strcmp(found->Id, id) == 0 ? &*found : nullptr;
}

/** Where a thing looks to. */
enum class Quarter : uint8_t { East, South, West, North }; // a quarter turn from one to the next

/** What a room is covered with. A name of nothing leaves the box below as it is. */
struct RoomLook
{
	const char* Walls = "PaintWhite";
	const char* Bare = nullptr; // on columns, stair wells and outer walls, where it is not the same as on the partitions
	const char* Floor = "FloorOak";
	const char* Ceiling = "CeilingWhite";
	const char* Lower = nullptr; // panels or tiles on the lower part of the walls
	double LowerTo = 0.0;
	const char* Skirting = "PaintWhite";
	double SkirtingHigh = 8.0;
	const char* Cornice = nullptr; // a moulding between wall and ceiling
	double Hung = 0.0;             // how far a hung ceiling lies below the slab
};

class RoomKit
{
public:
	static constexpr double StoreyTop = 335.0; // the lower side of the slab above
	static constexpr double Sheet = 0.4;       // how thick paint and paper are
	static constexpr double Ground = 0.5;      // the top of a floor, on which things stand

	/** A box of the storey in its own frame: a wall, a column, a parapet or a slab. */
	struct Piece
	{
		Vec3 Low, High;
		Surface Material;
	};
	struct Lists
	{
		PlacedList& Decor;
		std::vector<Lining>& Linings;
		std::vector<Blemish>& Marks;
	};
	/** Adds the boxes of one thing, which stop people and bullets but are not drawn. */
	using SolidMaker = std::function<void(const Frame&, const std::vector<ModelBox>&)>;

	RoomKit(const Frame& floor, std::vector<Piece> shell, Lists lists, SolidMaker solid, uint64_t seed)
		: Floor(floor), Shell(std::move(shell)), Rng(seed), Out(lists), Solid(std::move(solid))
	{
	}

	const Frame Floor;
	const std::vector<Piece> Shell;
	Random Rng;

	// ---------------------------------------------------------------- where

	static double Yaw(Quarter way, double turnDeg = 0.0) { return static_cast<int>(way) * 0.5 * Pi + turnDeg * DegToRad; }
	static Frame Turned(const Frame& f, const Vec3& at, double yaw)
	{
		const double c = Exact::Cos(yaw), s = Exact::Sin(yaw);
		return {f.ToWorld(at), f.X * c + f.Y * s, f.Y * c - f.X * s, f.Z};
	}
	Frame At(double x, double y, double z, Quarter way, double turnDeg = 0.0) const { return Turned(Floor, {x, y, z}, Yaw(way, turnDeg)); }
	/** Tipped over: lying on its back when positive, on its face when negative. 90 lies flat. */
	static Frame Tipped(const Frame& f, double deg)
	{
		const double c = Exact::Cos(deg * DegToRad), s = Exact::Sin(deg * DegToRad);
		return {f.Origin, f.X, f.Y * c + f.Z * s, f.Z * c - f.Y * s};
	}
	/** Leaning to its right, or to its left when negative. */
	static Frame Leaning(const Frame& f, double deg)
	{
		const double c = Exact::Cos(deg * DegToRad), s = Exact::Sin(deg * DegToRad);
		return {f.Origin, f.X * c - f.Z * s, f.Y, f.Z * c + f.X * s};
	}
	double Some(double least, double most) { return Rng.Range(least, most); }
	bool Maybe(double chance) { return Rng.Chance(chance); }

	// ---------------------------------------------------------------- things

	/** A model that is only looked at. */
	Frame Put(const char* model, const Frame& at, const Vec3& tint = {1, 1, 1}, const Vec3& scale = {1, 1, 1})
	{
		Out.Decor.push_back({model, at, scale, tint, Rng.Unit()});
		return at;
	}
	/** A model with the boxes that stop people and bullets. */
	Frame Stand(const char* model, const Frame& at, const Vec3& tint = {1, 1, 1}, const Vec3& scale = {1, 1, 1})
	{
#ifndef PEAK_BARE_ROOMS // Tools/assets/decor/shell.cpp asks for a storey without its furniture
		if (const DecorModel* known = FindDecor(model); known && !known->Solid.empty())
		{
			std::vector<ModelBox> boxes = known->Solid;
			for (ModelBox& box : boxes)
			{
				box.Low = {box.Low.x * scale.x, box.Low.y * scale.y, box.Low.z * scale.z};
				box.High = {box.High.x * scale.x, box.High.y * scale.y, box.High.z * scale.z};
			}
			Solid(at, boxes);
		}
#endif
		return Put(model, at, tint, scale);
	}
	/** A model from outside this kit, whose boxes are not in DecorModels.h. */
	Frame Stand(const char* model, const Frame& at, const std::vector<ModelBox>& boxes, const Vec3& tint = {1, 1, 1})
	{
		Solid(at, boxes);
		return Put(model, at, tint);
	}
	Frame Stand(const char* model, double x, double y, Quarter way, double turnDeg = 0.0, const Vec3& tint = {1, 1, 1})
	{
		return Stand(model, At(x, y, Ground, way, turnDeg), tint);
	}
	Frame Put(const char* model, double x, double y, Quarter way, double turnDeg = 0.0, const Vec3& tint = {1, 1, 1})
	{
		return Put(model, At(x, y, Ground, way, turnDeg), tint);
	}
	/** Something on a table, a shelf or a bed, in the frame of that. */
	Frame On(const Frame& what, const char* model, double x, double y, double z, double turnDeg = 0.0, const Vec3& tint = {1, 1, 1})
	{
		return Put(model, Turned(what, {x, y, z}, turnDeg * DegToRad), tint);
	}
	/** On a wall. x and y are a point on it, z is the height, and the way is the one the wall looks. */
	Frame Hang(const char* model, double x, double y, double z, Quarter way, const Vec3& tint = {1, 1, 1}, const Vec3& scale = {1, 1, 1})
	{
		return Put(model, Turned(Floor, Vec3{x, y, z} + Step(way) * Sheet, Yaw(way)), tint, scale);
	}
	/** Below the ceiling, on a cord or flat. */
	Frame Below(const char* model, double x, double y, double high = StoreyTop - Sheet, double turnDeg = 0.0, const Vec3& tint = {1, 1, 1})
	{
		return Put(model, Turned(Floor, {x, y, high}, turnDeg * DegToRad), tint);
	}
	/** A flat lamp with the box of light that the rules for being seen know, see LightField in Tactics.h. `drop` is the length of its wires. */
	void CeilingLamp(const char* model, double x, double y, bool warm = true, double turnDeg = 0.0, double wide = 40.0, double deep = 40.0, double high = StoreyTop - Sheet, double drop = 0.0)
	{
		const Frame at = Below(model, x, y, high, turnDeg);
		Solid(at, {{warm ? Surface::WarmLight : Surface::Light, {-wide * 0.5, -deep * 0.5, -7.0 - drop}, {wide * 0.5, deep * 0.5, -1.0 - drop}}});
	}
	/** What a floodlight gives off that a model shows: it shines along the y of this frame, and whoever stands in it can be seen. */
	void Beam(const Frame& at, double wide, double high, bool warm = false)
	{
		// The lower side of a box of light is the one that shines.
		Solid({at.Origin, at.X, at.Z, at.Y * -1.0}, {{warm ? Surface::WarmLight : Surface::Light, {-wide * 0.5, -high * 0.5, -1.0}, {wide * 0.5, high * 0.5, 1.0}}});
	}
	/** A plain box of its own finish: a shelf board, a threshold, a sill. Only looked at. */
	void Board(const char* finish, const Frame& f, const Vec3& low, const Vec3& high)
	{
		Frame box = f;
		box.Origin = f.ToWorld((low + high) * 0.5);
		Out.Linings.push_back({box, (high - low) * 0.5, finish});
	}
	void Board(const char* finish, const Vec3& low, const Vec3& high) { Board(finish, Floor, low, high); }

	// ---------------------------------------------------------------- marks

	void Stain(const char* id, const Frame& at, double wide, double high, double strength = 1.0, double along = 1.0, const Vec3& tint = {1, 1, 1})
	{
		// Plaster dust is white as it comes from the ceiling, and grey once it lies on a floor.
		const bool dust = std::strncmp(id, "Marks/Dust", 10) == 0;
		// A crack drawn at full strength reads as a twig that lies on the wall.
		const bool crack = std::strncmp(id, "Marks/Crack", 11) == 0;
		Out.Marks.push_back({id, at, wide, high, along, strength * (dust ? 0.7 : crack ? 0.6 : 1.0), dust ? Vec3{tint.x * 0.74, tint.y * 0.71, tint.z * 0.66} : tint});
	}
	/** On a wall, around a point at this height. Beyond the wall's end it would hang in the air. */
	void OnWall(const char* id, double x, double y, double z, Quarter way, double wide, double high, double strength = 1.0, double along = 1.0, const Vec3& tint = {1, 1, 1})
	{
		Stain(id, Turned(Floor, Vec3{x, y, z} + Step(way) * (Sheet + Lift()), Yaw(way)), wide, high, strength, along, tint);
	}
	void OnFloor(const char* id, double x, double y, double wide, double deep, double turnDeg = 0.0, double strength = 1.0, double along = 1.0, const Vec3& tint = {1, 1, 1})
	{
		const Frame f = Turned(Floor, {x, y, Ground + Lift()}, turnDeg * DegToRad);
		Stain(id, {f.Origin, f.X, f.Z, f.Y * -1.0}, wide, deep, strength, along, tint);
	}
	/** A number in stencilled figures of this height. Seen from the front of the frame x points to the right and z up. */
	void Figures(int number, const Frame& at, double high, const Vec3& tint = {1, 1, 1}, double strength = 1.0)
	{
		static constexpr const char* Ids[] = {"Marks/Figure0", "Marks/Figure1", "Marks/Figure2", "Marks/Figure3", "Marks/Figure4", "Marks/Figure5", "Marks/Figure6", "Marks/Figure7", "Marks/Figure8", "Marks/Figure9"};
		int digits[8], count = 0;
		for (int rest = number; count == 0 || (rest > 0 && count < 8); rest /= 10)
		{
			digits[count++] = rest % 10;
		}
		for (int n = 0; n < count; ++n)
		{
			// The pictures are 30 x 40 cm with a figure of 30 in the middle.
			const double x = ((count - 1) * 0.5 - n) * 0.74 * high;
			Stain(Ids[digits[n]], {at.ToWorld({x, Lift(), 0}), at.X, at.Y, at.Z}, high, high * 4.0 / 3.0, strength, 1.0, tint);
		}
	}
	/** The same on the floor, to be read from where the way looks. */
	void Figures(int number, double x, double y, Quarter way, double high, const Vec3& tint = {1, 1, 1}, double strength = 1.0)
	{
		const Frame f = At(x, y, Ground, way);
		Figures(number, {f.Origin, f.X, f.Z, f.Y * -1.0}, high, tint, strength);
	}
	void OnCeiling(const char* id, double x, double y, double wide, double deep, double turnDeg = 0.0, double strength = 1.0, double high = StoreyTop - Sheet)
	{
		const Frame f = Turned(Floor, {x, y, high - Lift()}, turnDeg * DegToRad);
		Stain(id, {f.Origin, f.X, f.Z * -1.0, f.Y}, wide, deep, strength);
	}

	// ---------------------------------------------------------------- rooms

	/**
	 * Covers a room from the middle of one wall to the middle of the other, or to the outside of an outer wall: its floor wherever
	 * there is a slab, its ceiling, every face of a wall or column that looks into it, and the skirting below them.
	 */
	void Room(double x0, double y0, double x1, double y1, const RoomLook& look)
	{
		const double top = StoreyTop - look.Hung;
		for (const Piece& p : Shell)
		{
			const double a0 = std::max(p.Low.x, x0), a1 = std::min(p.High.x, x1), b0 = std::max(p.Low.y, y0), b1 = std::min(p.High.y, y1);
			const bool slab = p.High.x - p.Low.x > 150 && p.High.y - p.Low.y > 150;
			if (slab)
			{
				if (a1 - a0 < 1 || b1 - b0 < 1)
				{
					continue;
				}
				if (look.Floor && std::fabs(p.High.z) < 1)
				{
					Board(look.Floor, {a0, b0, 0.0}, {a1, b1, Ground});
				}
				if (look.Ceiling && std::fabs(p.Low.z - StoreyTop) < 1)
				{
					Board(look.Ceiling, {a0, b0, top - (look.Hung > 0 ? 1.5 : Sheet)}, {a1, b1, top});
				}
				continue;
			}
			if (!look.Walls || p.High.z - p.Low.z < 15 || p.Low.z > StoreyTop - 5 || p.High.z < 5)
			{
				continue;
			}
			const double z0 = std::max(p.Low.z, 0.0), z1 = std::min(p.High.z, top);
			for (const Quarter way : {Quarter::East, Quarter::South, Quarter::West, Quarter::North})
			{
				const bool alongX = way == Quarter::East || way == Quarter::West;
				const double face = way == Quarter::East ? p.High.y : way == Quarter::West ? p.Low.y : way == Quarter::North ? p.High.x : p.Low.x;
				const double out = way == Quarter::East || way == Quarter::North ? 1.0 : -1.0;
				if (alongX ? (face + out <= y0 || face + out >= y1) : (face + out <= x0 || face + out >= x1))
				{
					continue;
				}
				const double from = alongX ? a0 : b0, to = alongX ? a1 : b1;
				if (to - from < 1 || Hidden(p, way, face, from, to, z0, z1))
				{
					continue;
				}
				// Round a corner the sheets of both sides close the edge.
				const bool fromFree = from > (alongX ? x0 : y0) + 0.1, toFree = to < (alongX ? x1 : y1) - 0.1;
				const auto sheet = [&](const char* finish, double low, double high, double thick)
				{
					if (!finish || high - low < 0.5)
					{
						return;
					}
					const double near = face - (out < 0 ? thick : 0.0), far = face + (out > 0 ? thick : 0.0), start = from - (fromFree ? thick : 0.0), end = to + (toFree ? thick : 0.0);
					Board(finish, alongX ? Vec3{start, near, low} : Vec3{near, start, low}, alongX ? Vec3{end, far, high} : Vec3{far, end, high});
				};
				const double split = look.Lower ? Clamp(look.LowerTo, z0, z1) : z0;
				sheet(look.Lower, z0, split, Sheet);
				sheet(look.Bare && p.Material != Surface::Drywall ? look.Bare : look.Walls, split, z1, Sheet);
				if (look.Lower && split < z1 - 1 && split > z0 + 1)
				{
					sheet(look.Skirting, split - 1.5, split + 1.5, 1.6); // the rail or the edge between the two
				}
				if (look.Cornice && z1 > top - 1 && z1 - z0 > 20)
				{
					sheet(look.Cornice, z1 - 11.0, z1 - 5.0, 3.0);
					sheet(look.Cornice, z1 - 5.0, z1, 8.0);
				}
				if (z0 < 1 && z1 - z0 > look.SkirtingHigh * 2)
				{
					sheet(look.Skirting, Ground, Ground + look.SkirtingHigh, 1.5);
				}
			}
		}
	}

	/** Frames round all doorways inside this rectangle, a board on their thresholds, and nothing in them. */
	void DoorFrames(double x0, double y0, double x1, double y1, const char* frame = "Interior/DoorFrame90", const char* threshold = "FloorPlanksDark", const Vec3& tint = {1, 1, 1})
	{
		for (const Piece& p : Shell)
		{
			const double wide = std::max(p.High.x - p.Low.x, p.High.y - p.Low.y), x = (p.Low.x + p.High.x) * 0.5, y = (p.Low.y + p.High.y) * 0.5;
			if (!IsLintel(p) || x < x0 || x > x1 || y < y0 || y > y1)
			{
				continue;
			}
			const bool alongX = p.High.x - p.Low.x > p.High.y - p.Low.y;
			const Frame at = Turned(Floor, {x, y, 0}, alongX ? 0.0 : 0.5 * Pi);
			// The boxes that stop bullets leave this much free (AddWall in CityLayout.h), so the picture does the same.
			const double free = wide * (1.0 - 5.0 / 130.0);
			Put(frame, at, tint, {free / 87.0, 1.0, 1.02});
			if (threshold)
			{
				Board(threshold, at, {-free * 0.5, -6.5, 0.0}, {free * 0.5, 6.5, 1.1});
			}
		}
	}
	/** The leaf of the doorway whose middle is here. The side is that of the hinge, seen from where the way looks; it opens towards there. */
	Frame DoorLeaf(const char* model, double x, double y, Quarter way, bool hingeOnRight, double openDeg, double wide = 110.0, const Vec3& tint = {1, 1, 1})
	{
		const double free = wide * (1.0 - 5.0 / 130.0), side = hingeOnRight ? 0.5 : -0.5;
		// The models have their hinge at x 0 and the leaf towards +x.
		const Frame hinge = Turned(Floor, {x, y, 0}, Yaw(way));
		const double swing = hingeOnRight ? 180.0 - openDeg : openDeg;
		return Stand(model, Turned(hinge, {side * free, 5.0, 0}, swing * DegToRad), tint, {free / 90.0, 1.0, 1.0});
	}

	/** Whether there is a wall, a column or a slab at this place. */
	bool IsSolid(double x, double y, double z) const
	{
		return std::any_of(Shell.begin(), Shell.end(), [x, y, z](const Piece& p) { return x > p.Low.x && x < p.High.x && y > p.Low.y && y < p.High.y && z > p.Low.z && z < p.High.z; });
	}

	/** Where a partition just stops, at a doorway without a frame or at a hole, it was torn off: board, wool and studs stick out of it. */
	void TearWallEnds(double fromX = -1e6, double fromY = -1e6, double toX = 1e6, double toY = 1e6)
	{
		const std::vector<Piece> walls = Shell;
		for (const Piece& p : walls)
		{
			const double wide = p.High.x - p.Low.x, deep = p.High.y - p.Low.y;
			if (p.Low.z > 5 || p.High.z < StoreyTop - 5 || std::fabs(std::min(wide, deep) - 12) > 0.6 || std::max(wide, deep) < 40)
			{
				continue;
			}
			const bool alongX = wide > deep;
			for (const double out : {-1.0, 1.0})
			{
				const double end = out < 0 ? (alongX ? p.Low.x : p.Low.y) : (alongX ? p.High.x : p.High.y), middle = alongX ? (p.Low.y + p.High.y) * 0.5 : (p.Low.x + p.High.x) * 0.5;
				const double x = alongX ? end : middle, y = alongX ? middle : end, far = 24 * out;
				if (x < fromX || x > toX || y < fromY || y > toY || IsSolid(x + (alongX ? 3 * out : 0), y + (alongX ? 0 : 3 * out), 160) || IsSolid(x + (alongX ? far : 0), y + (alongX ? 0 : far), 160))
				{
					continue;
				}
				Frame f;
				f.Origin = Floor.ToWorld({x, y, 0});
				f.X = (alongX ? Floor.X : Floor.Y) * out;
				f.Z = Floor.Z;
				f.Y = Cross(f.Z, f.X);
				const double length = Some(0.45, 0.85);
				const bool first = Some(0.0, 1.0) < 0.5;
				Put(first ? "Interior/WallTornEnd" : "Interior/WallTornEndB", f, {1, 1, 1}, {length, 1, 1});
			}
		}
	}

	static bool IsLintel(const Piece& p)
	{
		const double thin = std::min(p.High.x - p.Low.x, p.High.y - p.Low.y), wide = std::max(p.High.x - p.Low.x, p.High.y - p.Low.y);
		return std::fabs(p.Low.z - 215) < 1.5 && std::fabs(thin - 12) < 0.5 && wide < 170 && p.High.z > StoreyTop - 5;
	}

	/** One step out of a wall that looks this way. */
	static Vec3 Step(Quarter way)
	{
		return way == Quarter::East ? Vec3{0, 1, 0} : way == Quarter::South ? Vec3{-1, 0, 0} : way == Quarter::West ? Vec3{0, -1, 0} : Vec3{1, 0, 0};
	}

private:
	/** Marks lie a little above each other, or two in one place would flicker. */
	double Lift()
	{
		Layer = (Layer + 1) % 12;
		return 0.15 + Layer * 0.03;
	}
	/** Whether another piece covers all of a face. */
	bool Hidden(const Piece& own, Quarter way, double face, double from, double to, double low, double high) const
	{
		const bool alongX = way == Quarter::East || way == Quarter::West;
		const double probe = face + (way == Quarter::East || way == Quarter::North ? 0.5 : -0.5);
		for (const Piece& p : Shell)
		{
			if (&p == &own || p.Low.z > low + 0.5 || p.High.z < high - 0.5)
			{
				continue;
			}
			if (alongX ? (p.Low.y < probe && p.High.y > probe && p.Low.x < from + 0.5 && p.High.x > to - 0.5) : (p.Low.x < probe && p.High.x > probe && p.Low.y < from + 0.5 && p.High.y > to - 0.5))
			{
				return true;
			}
		}
		return false;
	}

	Lists Out;
	SolidMaker Solid;
	int Layer = 0;
};
}
