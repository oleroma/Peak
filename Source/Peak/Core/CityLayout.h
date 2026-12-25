// Builds the map: three towers on a small plot, joined high above the street.
//
//   Alder   27 storeys, standing, in the west.
//   Cedar   in the middle. It snapped at street level and stuck between the others: its foot is jammed
//           against Alder, and its top, 22 storeys up, rests on Birch. This is Region::Wreck.
//   Birch   30 storeys, standing, in the east.
//
// Cedar is the same tower code in a frame tilted by 15 degrees. Its stairwells are useless at
// that angle, so the way up is over floor slabs that broke loose and hang down to the storey below.
// Passages lists the openings through which it can be entered from both neighbours.
//
// The disaster is minutes old. Each floor of the standing towers is a mix of flats that nobody has touched,
// with the lamps still on, and parts that are torn open and burning. Fires lists where it burns.
//
// World axes: x east, y south, z up, centimetres. Everything is a box, so one description drives
// collision, bullet penetration, bot navigation and the tests. The picture shows most boxes too, but furniture,
// cars and rubble are drawn as the models of PropModels.h: Props says where, and a box with a Prop is not drawn.
#pragma once

#include <cstdint>
#include <queue>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Ballistics.h"
#include "Encounters.h"
#include "Frame.h"
#include "Fronts.h"
#include "Placed.h"
#include "PropModels.h"
#include "StreetPlan.h"
#include "TowerWalls.h"
#include "Vehicles.h"

namespace PeakCore
{
/** Most of the city is always there. The leaning tower exists after the blast, the standing one before it. */
enum class Moment : uint8_t { Always, Before, After, Count };

struct Block
{
	Frame Box; // origin is the centre
	Vec3 Half;
	Surface Material;
	Moment When = Moment::Always;
	int Prop = -1; // the set of models drawn instead of this box, negative when the box itself is drawn
};

/** A model that is only looked at. */
struct PropPlace
{
	PropKind Kind;
	PropPaint Paint;
	Frame At;
	Vec3 Scale{1, 1, 1};
	Moment When = Moment::Always;
	int Set = -1; // the boxes it stands for carry the same number; negative when it only decorates
};

struct Fire
{
	Vec3 Position; // at the base of the flames
	double Size;   // rough radius
};

struct NavNode
{
	Vec3 Position; // on the walking surface
	Region Where;
	int Storey;
	std::vector<int> Links;
};

/** Spatial lookup used to check where a person can stand and walk. */
class BlockIndex
{
public:
	static constexpr double StepUp = 46.0;
	static constexpr double BodyRadius = 28.0;
	static constexpr double BodyHeight = 178.0;
	static constexpr double StepLength = 5.0; // well below the thinnest wall, or a way leads straight through it

	void Build(const std::vector<Block>& blocks)
	{
		Blocks = &blocks;
		Cells.clear();
		for (size_t i = 0; i < blocks.size(); ++i)
		{
			const Block& b = blocks[i];
			if (b.When == Moment::Before)
			{
				continue; // people only have to find their way after the blast
			}
			const Vec3 e{
				std::fabs(b.Box.X.x) * b.Half.x + std::fabs(b.Box.Y.x) * b.Half.y + std::fabs(b.Box.Z.x) * b.Half.z,
				std::fabs(b.Box.X.y) * b.Half.x + std::fabs(b.Box.Y.y) * b.Half.y + std::fabs(b.Box.Z.y) * b.Half.z,
				std::fabs(b.Box.X.z) * b.Half.x + std::fabs(b.Box.Y.z) * b.Half.y + std::fabs(b.Box.Z.z) * b.Half.z};
			const Vec3 lo = b.Box.Origin - e, hi = b.Box.Origin + e;
			for (int x = Cell(lo.x); x <= Cell(hi.x); ++x)
			{
				for (int y = Cell(lo.y); y <= Cell(hi.y); ++y)
				{
					for (int z = Cell(lo.z); z <= Cell(hi.z); ++z)
					{
						Cells[Key(x, y, z)].push_back(static_cast<int>(i));
					}
				}
			}
		}
	}

	/** Highest surface at this spot between bottom and top. Returns false over a void. */
	bool FindGround(double x, double y, double bottom, double top, double& ground) const
	{
		bool found = false;
		ForVertical(x, y, bottom, top, [&](double, double high)
		{
			if (high <= top && high >= bottom && (!found || high > ground))
			{
				ground = high;
				found = true;
			}
		});
		return found;
	}

	/** True when something fills any part of a vertical segment. */
	bool SegmentBlocked(double x, double y, double bottom, double top) const
	{
		bool blocked = false;
		ForVertical(x, y, bottom, top, [&](double low, double high) { blocked |= low < top && high > bottom; });
		return blocked;
	}

	bool CanStand(const Vec3& feet, double radius = BodyRadius) const
	{
		const double lo = feet.z + StepUp + 4.0, hi = feet.z + BodyHeight;
		return !SegmentBlocked(feet.x, feet.y, lo, hi)
			&& !SegmentBlocked(feet.x + radius, feet.y, lo, hi) && !SegmentBlocked(feet.x - radius, feet.y, lo, hi)
			&& !SegmentBlocked(feet.x, feet.y + radius, lo, hi) && !SegmentBlocked(feet.x, feet.y - radius, lo, hi);
	}

	/** Walks a straight line in small steps the way a character would. */
	bool CanWalk(const Vec3& from, const Vec3& to, double radius = BodyRadius) const
	{
		const double distance = std::hypot(to.x - from.x, to.y - from.y);
		const int steps = std::max(static_cast<int>(std::ceil(distance / StepLength)), 1);
		double z = from.z;
		for (int i = 0; i <= steps; ++i)
		{
			const double t = static_cast<double>(i) / steps;
			const double x = Lerp(from.x, to.x, t), y = Lerp(from.y, to.y, t);
			double ground = 0.0;
			if (!FindGround(x, y, z - StepUp, z + StepUp, ground) || !CanStand({x, y, ground}, radius))
			{
				return false;
			}
			z = ground;
		}
		return std::fabs(z - to.z) < StepUp;
	}

private:
	static constexpr double CellSize = 300.0;
	static int Cell(double v) { return static_cast<int>(std::floor(v / CellSize)); }
	static int64_t Key(int x, int y, int z)
	{
		return (static_cast<int64_t>(x + 512) << 40) | (static_cast<int64_t>(y + 512) << 20) | static_cast<int64_t>(z + 512);
	}

	/** Calls visit(low, high) for each block crossed by the vertical line, once per cell it is listed in. */
	template <typename Visitor>
	void ForVertical(double x, double y, double bottom, double top, Visitor&& visit) const
	{
		for (int cz = Cell(bottom); cz <= Cell(top); ++cz)
		{
			const auto it = Cells.find(Key(Cell(x), Cell(y), cz));
			if (it == Cells.end())
			{
				continue;
			}
			for (const int index : it->second)
			{
				const Block& b = (*Blocks)[static_cast<size_t>(index)];
				const Vec3 p = b.Box.ToLocal({x, y, 0.0});
				double low = -1e30, high = 1e30;
				if (Clip(p.x, b.Box.X.z, b.Half.x, low, high) && Clip(p.y, b.Box.Y.z, b.Half.y, low, high)
					&& Clip(p.z, b.Box.Z.z, b.Half.z, low, high))
				{
					visit(low, high);
				}
			}
		}
	}

	static bool Clip(double start, double rate, double half, double& low, double& high)
	{
		if (std::fabs(rate) < 1e-9)
		{
			return std::fabs(start) <= half + 1e-6; // tiles of a tower that stands askew meet without a gap
		}
		const double a = (-half - start) / rate, b = (half - start) / rate;
		low = std::max(low, std::min(a, b));
		high = std::min(high, std::max(a, b));
		return high > low;
	}

	const std::vector<Block>* Blocks = nullptr;
	std::unordered_map<int64_t, std::vector<int>> Cells;
};

class CityLayout
{
public:
	static constexpr int Tiles = 6;
	static constexpr double Tile = 400.0;
	static constexpr double HalfWidth = Tiles * Tile * 0.5;
	static constexpr double StoreyHeight = 360.0;
	static constexpr double SlabThickness = 25.0;
	static constexpr double WallThickness = 25.0;

	static constexpr int AlderStoreys = 22;
	static constexpr int BirchStoreys = 28;  // as far as one gets inside. The narrow top above them is shut
	static constexpr int BirchTop = 34;
	static constexpr int WreckStoreys = 22;
	static constexpr int WreckStump = 2;     // Cedar's storeys below this one still stand
	static constexpr int WreckBreak = 13;    // and from this one up it folded back against both neighbours
	static constexpr int WreckHead = 14;     // the first whole storey of the upper part

	/** The storeys that were laid out by hand. */
	static constexpr int WakeStorey = 27, ListsStorey = 26, OfficeStorey = 24, HotelStorey = 22, FlatsStorey = 20, RestaurantStorey = 18, CrossingStorey = 16, RuinStorey = 14, ServerStorey = 12; // Birch
	static constexpr int ColumnsStorey = 17, BarStorey = 14, ShutRoomStorey = 11, ShopStorey = 10, LedgeStorey = 9; // Cedar
	static constexpr int UntouchedStorey = 6, QuietStorey = 4, DeckStorey = 2;                                    // Alder

	std::vector<Block> Blocks;
	std::vector<NavNode> Nodes;
	std::vector<Fire> Fires;
	std::vector<PropPlace> Props;
	/** The streets around the towers, every house along them, and all models that stand outdoors and are only looked at. */
	StreetPlan Plan;
	std::vector<FrontLot> Houses;
	PlacedList Outdoor;
	/** The outer walls, roofs and terraces of the towers as they stand and lie now, for DressTowers() in TowerSkin.h. */
	std::vector<WallTile> Walls;
	std::vector<DeckTile> Decks;
	/** Where the player's world ends. Only people stop there: nobody sees these, and bullets fly through. */
	std::vector<Block> Fences;

	/** A piece of floor that broke loose and is a way now. Its box is hidden: TornLayout.h puts models there. */
	struct FallenSlab
	{
		bool Crossing;       // from one tower into the next, otherwise from a storey to the one above
		Frame At;            // the middle of its lower end, on the surface: x up along it, y across
		double Length, Half; // Half to both sides
	};
	std::vector<FallenSlab> Slabs;
	/** A room that came to rest on its own, its origin in the middle of the floor. Its boxes are still drawn. */
	struct LooseRoom
	{
		Frame At;
		bool Floor;
		bool Torn; // in strips: pushed out of the break
	};
	std::vector<LooseRoom> LooseRooms;

	/** Spots the story needs, all on the floor. */
	struct Scene
	{
		Frame Party, Top;    // which way the two floors below look: x to the north
		Vec3 PartyStart, PartyCentre, Cake, Doorway, PhoneCall;
		Vec3 NeighbourLamp;  // in a window of the tower across
		Vec3 CedarPivot;     // the corner the standing Cedar falls over
		// The top floor of Birch, in the order the player gets to them.
		Vec3 WakeUp;
		Vec3 Corner;         // the last place out of the guard's sight
		Vec3 Guard;          // where he stands in the corridor
		Vec3 RoomDoor;       // the way past him, into the next room
		Vec3 Pistol;         // beside the body
		Vec3 Ambush;         // out of sight behind the far door
		Vec3 AmbushDoor;     // in that door
		Vec3 Sorting;        // Birch, storey 26: between the lists and the stretchers
		Vec3 DrilledColumns; // Wreck, storey 17: beside the open tool case, two drilled columns in view
		Vec3 ShutRoom;       // Wreck, storey 11: a corner nobody can reach, behind the fallen beam
		Vec3 ShutRoomLamp;   // Wreck, storey 11: still lit, on the window sill of that room, facing Birch
	} Places;

	/** The way from the top floor to the street, place by place: checkpoints, crew and supplies. */
	std::vector<WayStop> Way;

	/** Fire has taken the stairs from this storey of Birch up to the next. */
	static constexpr int BurningStorey = CrossingStorey - 1;

	/** Storeys with no way further down. Cedar leads round the first, and only Alder leads round the other two. */
	static bool IsDeadEnd(Region where, int k)
	{
		return where == Region::Birch ? k == CrossingStorey || k == ServerStorey : where == Region::Wreck && k == LedgeStorey;
	}

	explicit CityLayout(uint64_t seed = 7) : Rng(seed), Extra(seed + 1912)
	{
		// All three look the same way: x to the north, y to the east. The core of each is a square of 6 by 6 tiles, see Stands().
		constexpr double Turned = 8.0 * DegToRad; // Birch stands along another street
		const Vec3 north{0, -1, 0}, east{1, 0, 0};
		Alder = {{-5400, -600, 0}, north, east, {0, 0, 1}};
		Birch = {{-196.7, -4144.3, 0}, {-std::sin(Turned), -std::cos(Turned), 0}, {std::cos(Turned), -std::sin(Turned), 0}, {0, 0, 1}};
		Cedar = {{0, 0, 0}, north, east, {0, 0, 1}};
		// How it came to rest in the simulation, see Tools/collapse. The origins are those of storey 0, though both parts begin further up.
		const auto lying = [](const Vec3& origin, const Vec3& x, const Vec3& up)
		{
			Frame f;
			f.Origin = origin;
			f.Z = Normalized(up);
			f.X = Normalized(x - f.Z * Dot(x, f.Z));
			f.Y = Cross(f.Z, f.X);
			return f;
		};
		Wreck = lying({470, 488.3, -13.6}, {0.0431, -0.9573, -0.2859}, {-0.2694, -0.2867, 0.9194});
		WreckTop = lying({-604.3, -578.1, -645.8}, {0.0104, -0.9905, -0.137}, {-0.1061, -0.1373, 0.9848});

		Plan = StreetPlan::TheCorner({{-1552, -5166, 0}, {-1218, -2789, 0}, {2744, -3346, 0}, {2410, -5723, 0}});
		BuildStreet();
		BuildTower(Region::Birch, Birch, BirchStoreys);
		BuildTower(Region::Alder, Alder, AlderStoreys);
		BuildStandingCedar();
		Stage = Moment::After;
		BuildWreck();
		Stage = Moment::Always;
		SetPlaces();
		BuildStoryPlaces();
		BuildWay();
		CutCorners();
		BuildShells();
		CoverTowers();
		LinkNavigation();
		KeepFiresOffRoutes();
		DropWhatHangs();
		ClearCrossings();
		// Only the picture changes from here on.
		KeepWholeSets();
		DressSmallThings();
		DressBuilding();
		TearOpen();
		LayFloors();
		DressWalls();
	}

	/** Only the streets and houses of a plan, for pictures of a city whose towers are still being shaped. */
	explicit CityLayout(const StreetPlan& plan) : Plan(plan), Rng(7), Extra(1919)
	{
		BuildStreet();
		BuildLastStretch();
	}

	/** Shortest walking route between two nodes, both included. Empty when there is none. */
	std::vector<int> FindPath(int from, int to) const
	{
		std::vector<double> cost(Nodes.size(), 1e30);
		std::vector<int> previous(Nodes.size(), -1);
		using Entry = std::pair<double, int>;
		std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
		const auto at = [&](int i) -> const NavNode& { return Nodes[static_cast<size_t>(i)]; };
		const auto estimate = [&](int i) { return Length(at(i).Position - at(to).Position); };
		cost[static_cast<size_t>(from)] = 0.0;
		open.push({estimate(from), from});
		while (!open.empty())
		{
			const Entry top = open.top();
			open.pop();
			const int node = top.second;
			if (node == to)
			{
				break;
			}
			const double base = cost[static_cast<size_t>(node)];
			if (top.first > base + estimate(node) + 1e-6)
			{
				continue;
			}
			for (const int next : at(node).Links)
			{
				const double c = base + Length(at(next).Position - at(node).Position);
				if (c < cost[static_cast<size_t>(next)])
				{
					cost[static_cast<size_t>(next)] = c;
					previous[static_cast<size_t>(next)] = node;
					open.push({c + estimate(next), next});
				}
			}
		}
		std::vector<int> path;
		if (from != to && previous[static_cast<size_t>(to)] < 0)
		{
			return path;
		}
		for (int i = to; i >= 0; i = previous[static_cast<size_t>(i)])
		{
			path.push_back(i);
		}
		std::reverse(path.begin(), path.end());
		return path;
	}

	int NearestNode(const Vec3& p) const
	{
		int best = -1;
		double bestDistance = 1e30;
		for (size_t i = 0; i < Nodes.size(); ++i)
		{
			Vec3 d = Nodes[i].Position - p;
			d.z *= 4.0; // a node one storey up is not nearby
			const double distance = Dot(d, d);
			if (distance < bestDistance)
			{
				bestDistance = distance;
				best = static_cast<int>(i);
			}
		}
		return best;
	}

	const Frame& FrameOf(Region where, int k = 0) const { return where == Region::Alder ? Alder : where == Region::Birch ? Birch : k >= WreckBreak ? WreckTop : Wreck; }

	/**
	 * Which tiles of a storey exist. The core is 0 to 5 both ways. Alder is an L up to storey 8 and a bar above, Birch steps back
	 * three times, and both reach beyond their cores. What lies outside a core is only a shell, but some of it can be walked.
	 */
	static constexpr bool Stands(Region where, int k, int i, int j)
	{
		if (k < 0)
		{
			return false;
		}
		const bool core = i >= 0 && i < Tiles && j >= 0 && j < Tiles;
		switch (where)
		{
		case Region::Alder:
			return k < AlderStoreys && ((i >= 2 && i < Tiles && j >= 0 && j < 10) || (k < 9 && i >= -4 && i < Tiles && j >= 0 && j < 4));
		case Region::Birch:
			return k < 9 ? i >= 0 && i < Tiles && j >= 0 && j < 10 : k < 22 ? i >= 0 && i < Tiles && j >= 0 && j < 8 : k < BirchStoreys ? core : k < BirchTop && i >= 2 && i < Tiles && j >= 0 && j < 4;
		case Region::Wreck: // the far side of storey 12 was crushed, and nothing is left of 13
			return core && k < WreckStoreys && k != WreckBreak && (k != WreckBreak - 1 || j / 2 - i / 2 <= 0);
		default:
			return false;
		}
	}
	/** Where one can walk on from the core into what lies beside it. Everywhere else a wall stands in between. */
	static constexpr bool IsWingOpen(Region where, int k) { return where == Region::Alder && (k == 7 || (k >= 12 && k < 20)); }

	/** The part of the wreck in which up is this way. */
	const Frame& PartOf(const Vec3& up) const { return Dot(up, WreckTop.Z) > Dot(up, Wreck.Z) ? WreckTop : Wreck; }

	/** From a spot in an outer wall to the middle of the tile behind it. */
	Vec3 Inwards(const Vec3& world, const Vec3& up) const
	{
		const bool leaning = up.z < 0.999;
		const Region where = leaning ? Region::Wreck : TowerAt(world);
		if (where == Region::Street)
		{
			return Cedar.Origin - world;
		}
		const Frame& tower = leaning ? PartOf(up) : FrameOf(where);
		Vec3 p = tower.ToLocal(world);
		p.x = TileCentre(static_cast<int>(std::floor((p.x + HalfWidth) / Tile)));
		p.y = TileCentre(static_cast<int>(std::floor((p.y + HalfWidth) / Tile)));
		return tower.ToWorld(p) - world;
	}

	/**
	 * A way between a storey of the wreck and one of a standing tower. Birch lies at the wreck's northern face (+x), Alder at its
	 * western one (-y). Row is the wreck's tile along that face, At the middle of the opening along the wall of the tower.
	 */
	struct Passage
	{
		int WreckStorey;
		Region Tower;
		int TowerStorey;
		int Row;
		double At;
	};
	static constexpr Passage Passages[] = {
		{18, Region::Birch, CrossingStorey, 5, -200}, {17, Region::Birch, 15, 5, -200}, {16, Region::Birch, RuinStorey, 5, -200}, {BarStorey, Region::Birch, ServerStorey, 5, -200},
		{18, Region::Alder, 16, 1, 200}, {17, Region::Alder, 15, 1, 200}, {16, Region::Alder, 14, 1, 200}, {15, Region::Alder, 13, 1, 200},
		{LedgeStorey, Region::Alder, 7, 3, 0}};

	/** Which standing tower a spot is in, or Region::Street. */
	Region TowerAt(const Vec3& world, double margin = 1.0) const
	{
		for (const Region where : {Region::Birch, Region::Alder})
		{
			const Vec3 p = FrameOf(where).ToLocal(world);
			const int k = static_cast<int>(Clamp(std::floor(p.z / StoreyHeight), 0.0, 99.0));
			for (const double dx : {-margin, margin})
			{
				for (const double dy : {-margin, margin})
				{
					const int i = static_cast<int>(std::floor((p.x + dx + HalfWidth) / Tile)), j = static_cast<int>(std::floor((p.y + dy + HalfWidth) / Tile));
					if (Stands(where, k, i, j) || Stands(where, k - 1, i, j))
					{
						return where;
					}
				}
			}
		}
		return Region::Street;
	}

private:
	enum class Facade : uint8_t { Window, Solid, Open, Missing };
	enum Side { West, East, North, South };

	/** Whether a passage needs this tile of the tower's wall gone. */
	static bool IsOpened(const Passage& p, int tile) { return std::fabs(TileCentre(tile) - p.At) < Tile * 0.5 + 165.0; }

	struct Storey
	{
		bool Slab[Tiles][Tiles];
		Facade Outer[4][Tiles];
		bool WallEast[Tiles][Tiles] = {};  // between tile i and i + 1
		bool WallSouth[Tiles][Tiles] = {}; // between tile j and j + 1
		bool Home[Tiles][Tiles] = {};      // untouched and furnished
		int RampTile = -1;                 // row 5: a fallen slab from this storey up to the next
	};

	// Two enclosed stairwells. The tile in front of each is always intact.
	static constexpr int StairI[2] = {2, 3}, StairJ[2] = {1, 4}, StairFront[2] = {1, 4};
	static bool IsStair(int i, int j)
	{
		return (i == StairI[0] && j == StairJ[0]) || (i == StairI[1] && j == StairJ[1]);
	}
	/** Tiles that join both stairs, the bridges and the wreck. Damage never removes them. */
	static bool IsProtected(int i, int j)
	{
		return j == 2 || (i == 1 && j == 1) || (i == 4 && j >= 2 && j <= 4) || (i == 2 && j >= 2) || (i <= 2 && j == 0) || (i == 1 && j == 3) || ((i == 0 || i == 3) && j == 3);
	}
	static bool IsOuter(Side side, int i, int j)
	{
		return side == West ? i == 0 : side == East ? i == Tiles - 1 : side == North ? j == 0 : j == Tiles - 1;
	}
	static double TileStart(int i) { return -HalfWidth + i * Tile; }
	static double TileCentre(int i) { return TileStart(i) + Tile * 0.5; }

	void Add(const Frame& f, const Vec3& lo, const Vec3& hi, Surface s)
	{
		Block b;
		b.Box = f;
		b.Box.Origin = f.ToWorld((lo + hi) * 0.5);
		b.Half = (hi - lo) * 0.5;
		b.Material = s;
		b.When = Stage;
		Blocks.push_back(b);
	}

	// ---------------------------------------------------------------- models instead of boxes

	/** Lamps light rooms and glass breaks on its own, so neither belongs to the furniture around it. */
	static bool StaysItself(const Block& b) { return b.Material == Surface::Light || b.Material == Surface::Glass; }

	/** The boxes added since then are one thing from now on, drawn by the models shown for the set. */
	int Dress(size_t from)
	{
		const int set = SetCount++;
		for (size_t i = from; i < Blocks.size(); ++i)
		{
			if (Blocks[i].Prop == -1 && !StaysItself(Blocks[i]))
			{
				Blocks[i].Prop = set;
				++SetSizes[set];
			}
		}
		return set;
	}
	void Show(int set, PropKind kind, const Frame& at, PropPaint paint = PropPaint::White, const Vec3& scale = {1, 1, 1})
	{
		Props.push_back({kind, paint, at, scale, Stage, set});
	}
	void DressAs(size_t from, PropKind kind, const Frame& at, PropPaint paint = PropPaint::White, const Vec3& scale = {1, 1, 1})
	{
		Show(Dress(from), kind, at, paint, scale);
	}
	/** Every box since then becomes a cushion of its size. */
	void Soften(size_t from)
	{
		for (size_t i = from; i < Blocks.size(); ++i)
		{
			if (Blocks[i].Prop == -1 && !StaysItself(Blocks[i]))
			{
				ShowInside(Blocks[i], PropKind::Pillow, PaintOf(Blocks[i].Material));
			}
		}
	}
	/** A model from -1 to 1, or with its foot at 0, fills the box. */
	void ShowInside(Block& b, PropKind kind, PropPaint paint, bool onFoot = true)
	{
		b.Prop = SetCount++;
		SetSizes[b.Prop] = 1;
		Frame at = b.Box;
		if (onFoot)
		{
			at.Origin = at.Origin - at.Z * b.Half.z;
		}
		Props.push_back({kind, paint, at, {b.Half.x, b.Half.y, b.Half.z * (onFoot ? 2.0 : 1.0)}, b.When, b.Prop});
	}

	static_assert(static_cast<int>(Surface::Ember) == static_cast<int>(PropPaint::Ember), "paints start with the surfaces");
	static PropPaint PaintOf(Surface s) { return s < Surface::TileFloor ? static_cast<PropPaint>(s) : PropPaint::Linen; } // no thing is made of flooring
	/** Chance without touching the random numbers that place things: the same spot always gives the same answer. */
	static double Luck(const Vec3& at, int salt = 0)
	{
		const double v = std::sin(std::floor(at.x) * 0.129898 + std::floor(at.y) * 0.78233 + std::floor(at.z) * 0.37719 + salt * 1.713) * 43758.5453;
		return v - std::floor(v);
	}
	static PropPaint Cloth(const Vec3& at)
	{
		static constexpr PropPaint Paints[] = {PropPaint::Fabric, PropPaint::Navy, PropPaint::Olive, PropPaint::Mustard, PropPaint::Linen, PropPaint::Fabric};
		return Paints[static_cast<size_t>(Luck(at, 3) * 6.0)];
	}

	/** Tables side by side under a top between these corners. */
	void ShowTables(int set, const Frame& f, const Vec3& lo, const Vec3& hi, PropPaint paint = PropPaint::Wood)
	{
		const bool alongX = hi.x - lo.x > hi.y - lo.y;
		const double length = alongX ? hi.x - lo.x : hi.y - lo.y, across = alongX ? hi.y - lo.y : hi.x - lo.x;
		const int count = std::max(static_cast<int>(std::ceil(length / 190.0)), 1);
		for (int n = 0; n < count; ++n)
		{
			const double along = (n + 0.5) * length / count;
			const Vec3 at = alongX ? Vec3{lo.x + along, (lo.y + hi.y) * 0.5, 0} : Vec3{(lo.x + hi.x) * 0.5, lo.y + along, 0};
			Show(set, PropKind::Table, Place(f, at, alongX ? 0.0 : Pi * 0.5), paint, {length / count / 100.0, across / 100.0, hi.z / 75.0});
		}
	}
	/** Kitchen units in a row: the frame stands at the wall at one end, x along the row and y into the room. */
	void ShowUnits(int set, const Frame& f, double length, double depth)
	{
		const int count = static_cast<int>(std::lround(length / 60.0));
		for (int n = 0; n < count; ++n)
		{
			Show(set, PropKind::KitchenUnit, Place(f, {(n + 0.5) * length / count, 0, 0}), PropPaint::White, {length / count / 60.0, depth / 62.0, 1});
		}
	}

	/** Bent bars stick out of the broken edges, but none where one steps from one tower into the next. */
	void ClearCrossings()
	{
		const auto trips = [this](const Block& b)
		{
			if (b.Material != Surface::Steel || std::min({b.Half.x, b.Half.y, b.Half.z}) > 4.0)
			{
				return false;
			}
			return std::any_of(Slabs.begin(), Slabs.end(), [&](const FallenSlab& slab)
			{
				const Vec3 p = slab.At.ToLocal(b.Box.Origin);
				return slab.Crossing && p.x > -120.0 && p.x < slab.Length + 120.0 && std::fabs(p.y) < slab.Half && p.z > -40.0 && p.z < 190.0;
			});
		};
		Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), trips), Blocks.end());
	}

	/** Later work may have removed parts of a thing. Then what is left of it is drawn as boxes. */
	void KeepWholeSets()
	{
		std::vector<int> made(static_cast<size_t>(SetCount), 0), left = made;
		for (const auto& [set, count] : SetSizes)
		{
			made[static_cast<size_t>(set)] = count;
		}
		for (const Block& b : Blocks)
		{
			if (b.Prop >= 0)
			{
				++left[static_cast<size_t>(b.Prop)];
			}
		}
		const auto whole = [&](int set) { return set < 0 || set == Unseen || (left[static_cast<size_t>(set)] > 0 && left[static_cast<size_t>(set)] == made[static_cast<size_t>(set)]); };
		Props.erase(std::remove_if(Props.begin(), Props.end(), [&](const PropPlace& p) { return !whole(p.Set); }), Props.end());
		for (Block& b : Blocks)
		{
			b.Prop = whole(b.Prop) ? b.Prop : -1;
		}
	}

	/** An upright box with its own frame turned so that x is its longer side and -y looks into the room. */
	struct Standing
	{
		Frame Foot;
		double Long, Deep, High;
	};
	Standing StandingBox(const Block& b) const
	{
		Standing s{b.Box, b.Half.x * 2.0, b.Half.y * 2.0, b.Half.z * 2.0};
		if (b.Half.y > b.Half.x)
		{
			s.Foot.X = b.Box.Y;
			s.Foot.Y = b.Box.X * -1.0;
			std::swap(s.Long, s.Deep);
		}
		const Region where = b.Box.Z.z < 0.999 ? Region::Wreck : TowerAt(b.Box.Origin);
		const Frame& tower = where == Region::Wreck ? PartOf(b.Box.Z) : where == Region::Street ? Cedar : FrameOf(where);
		if (Dot(b.Box.Origin - (tower.Origin + tower.Z * Dot(b.Box.Origin - tower.Origin, tower.Z)), s.Foot.Y) < 0.0)
		{
			s.Foot.X = s.Foot.X * -1.0;
			s.Foot.Y = s.Foot.Y * -1.0;
		}
		s.Foot.Origin = b.Box.Origin - b.Box.Z * b.Half.z;
		return s;
	}

	/** Whether this is the way up in one of the two parts of the wreck. */
	bool Leans(const Vec3& up) const { return std::fabs(Dot(up, Wreck.Z)) > 0.999 || std::fabs(Dot(up, WreckTop.Z)) > 0.999; }

	/** Single boxes that are clearly one thing: bottles, cups, bars, cabinets and everything that broke off. */
	void DressSmallThings()
	{
		const auto turned = [](const Block& b, int axis) // z along that axis of the box, from its lower end
		{
			const Vec3 way = axis == 0 ? b.Box.X : axis == 1 ? b.Box.Y : b.Box.Z;
			Frame f = axis == 0 ? Frame{{}, b.Box.Y, b.Box.Z, b.Box.X} : axis == 1 ? Frame{{}, b.Box.Z, b.Box.X, b.Box.Y} : b.Box;
			f.Origin = b.Box.Origin - way * (axis == 0 ? b.Half.x : axis == 1 ? b.Half.y : b.Half.z);
			return f;
		};
		std::vector<Block> parts; // what a slab consists of besides its first box
		for (Block& b : Blocks)
		{
			if (b.Prop >= 0 || b.When == Moment::Before)
			{
				continue;
			}
			const Vec3 h = b.Half;
			const int axis = h.x >= h.y && h.x >= h.z ? 0 : h.y >= h.z ? 1 : 2; // the longest
			const double longest = axis == 0 ? h.x : axis == 1 ? h.y : h.z, a = axis == 0 ? h.y : h.x, c = axis == 2 ? h.y : h.z;
			const double least = std::min({h.x, h.y, h.z});
			const auto become = [&](PropKind kind, const Frame& at, PropPaint paint, const Vec3& scale)
			{
				b.Prop = SetCount++;
				Props.push_back({kind, paint, at, scale, b.When, b.Prop});
			};
			const bool dark = b.Material == Surface::DarkConcrete, glass = b.Material == Surface::Glass;
			if ((dark || glass) && a > 2.5 && a < 5.0 && c > 2.5 && c < 5.0 && longest > 10.0 && longest < 16.0)
			{
				become(PropKind::Bottle, turned(b, axis), dark ? PropPaint::BottleBrown : PropPaint::BottleGreen, {a / 3.9, c / 3.9, longest / 15.0});
			}
			else if (glass && a > 2.0 && a < 5.0 && c > 2.0 && c < 5.0 && longest > 5.0 && longest <= 10.0)
			{
				become(PropKind::WineGlass, turned(b, axis), PropPaint::White, {a / 3.2, c / 3.2, longest / 7.0});
			}
			else if ((b.Material == Surface::White || b.Material == Surface::Fabric) && b.Box.Z.z > 0.9 && h.x > 3.0 && h.x < 5.5 && h.y > 3.0 && h.y < 6.5 && h.z > 3.0 && h.z < 5.5)
			{
				become(PropKind::Mug, turned(b, 2), b.Material == Surface::White ? PropPaint::White : PropPaint::CarRed, {h.x / 4.1, h.x / 4.1, h.z / 4.5});
			}
			else if (b.Material == Surface::WarmLight && std::fabs(h.x - 4) < 0.1 && std::fabs(h.y - 4) < 0.1 && std::fabs(h.z - 4) < 0.1)
			{
				become(PropKind::Bulb, b.Box, PropPaint::WarmLight, {1, 1, 1});
			}
			else if (!StaysItself(b) && b.Material != Surface::WarmLight && b.Material != Surface::Ember && a < 3.6 && c < 3.6 && std::max(a, c) < 1.6 * std::min(a, c) && longest > 5.0 * std::max(a, c))
			{
				Frame rod = turned(b, axis);
				rod = {rod.Origin, rod.Z, rod.X, rod.Y};
				become(PropKind::Rod, rod, PaintOf(b.Material), {longest * 2.0, axis == 0 ? a : c, axis == 0 ? c : a});
			}
			else if ((b.Material == Surface::Rubble || (dark && std::fabs(b.Box.Z.z) < 0.995 && !Leans(b.Box.Z))) && longest < 155.0 && longest > 2.0 && least > 0.9)
			{
				if (least < 0.36 * longest)
				{
					// The thin way is up for the model.
					const int thin = h.z <= h.x && h.z <= h.y ? 2 : h.x <= h.y ? 0 : 1;
					Frame flat = turned(b, thin);
					flat.Origin = b.Box.Origin;
					const Vec3 half = thin == 0 ? Vec3{h.y, h.z, h.x} : thin == 1 ? Vec3{h.z, h.x, h.y} : h;
					const int shape = std::min(static_cast<int>(Luck(b.Box.Origin, 5) * SlabShapes), SlabShapes - 1);
					become(static_cast<PropKind>(static_cast<int>(PropKind::SlabPiece) + shape), flat, PaintOf(b.Material), half);
					// Bullets stop where there is concrete, and fly through the corners that are gone.
					const Block all = b;
					SetSizes[b.Prop] = static_cast<int>(SlabParts(shape).size());
					for (const SlabPart& part : SlabParts(shape))
					{
						const Vec3 middle = (part.Low + part.High) * 0.5, size = (part.High - part.Low) * 0.5;
						Block piece = all;
						piece.Box = flat;
						piece.Box.Origin = flat.ToWorld({middle.x * half.x, middle.y * half.y, middle.z * half.z});
						piece.Half = {size.x * half.x, size.y * half.y, size.z * half.z};
						if (&part == &SlabParts(shape).front())
						{
							b = piece;
						}
						else
						{
							parts.push_back(piece);
						}
					}
				}
				else
				{
					ShowInside(b, Luck(b.Box.Origin) < 0.5 ? PropKind::RockA : PropKind::RockB, PaintOf(b.Material), false);
				}
			}
			else if ((b.Box.Z.z > 0.999 || (b.Box.Z.z > 0.0 && Leans(b.Box.Z))) && longest < 170.0 && least > 17.0
				&& (b.Material == Surface::Steel || b.Material == Surface::Wood || b.Material == Surface::White))
			{
				const Standing s = StandingBox(b);
				const auto row = [&](PropKind kind, double wide, double deep, double high, PropPaint paint)
				{
					b.Prop = SetCount++;
					const int count = std::max(static_cast<int>(std::lround(s.Long / wide)), 1);
					for (int n = 0; n < count; ++n)
					{
						Props.push_back({kind, paint, Place(s.Foot, {(n + 0.5) * s.Long / count - s.Long * 0.5, 0, 0}), {s.Long / count / wide, s.Deep / deep, s.High / high}, b.When, b.Prop});
					}
				};
				if (b.Material == Surface::White && s.High > 170 && s.High < 195 && s.Long < 80)
				{
					row(PropKind::Fridge, 60, 60, 182, PropPaint::White);
					Props.back().At = Place(s.Foot, {0, 0, 0}, Pi); // its door is on the other side
				}
				else if (b.Material != Surface::White && s.High > 150 && s.High < 215 && s.Deep < 110)
				{
					row(PropKind::Cupboard, 90, 50, 200, PaintOf(b.Material));
				}
				else if (b.Material != Surface::White && s.High > 48 && s.High < 112 && s.Deep > 30 && s.Deep < 90)
				{
					row(PropKind::Sideboard, 90, 45, 75, PaintOf(b.Material));
				}
			}
		}
		Blocks.insert(Blocks.end(), parts.begin(), parts.end());
	}

	/** Frames, skirting, rails, pipes and torn edges: what gives walls and floors their size. None of it can be touched. */
	void DressBuilding()
	{
		BlockIndex index;
		index.Build(Blocks);
		const double sill = 90.0, top = StoreyHeight - SlabThickness;
		const int hidden = SetCount++;
		const auto regionOf = [this](const Vec3& p) { return TowerAt(p); };
		constexpr int Levels = 32;
		std::vector<char> floor(static_cast<size_t>(3 * Levels * Tiles * Tiles), 0);
		const auto cell = [](int tower, int k, int i, int j) { return static_cast<size_t>(((tower * Levels + k) * Tiles + i) * Tiles + j); };
		const Region towers[3] = {Region::Alder, Region::Birch, Region::Wreck};
		for (Block& b : Blocks)
		{
			if (b.When == Moment::Before || b.Prop >= 0)
			{
				continue;
			}
			const Vec3 h = b.Half;
			const double thin = std::min(h.x, h.y), wide = std::max(h.x, h.y);
			const auto is = [](double value, double wanted) { return std::fabs(value - wanted) < 0.1; };
			// x along the box, for whatever is longer than thick.
			Frame along = b.Box;
			if (h.y > h.x)
			{
				along.X = b.Box.Y;
				along.Y = b.Box.X * -1.0;
			}
			const auto show = [&](PropKind kind, const Frame& at, PropPaint paint, const Vec3& scale) { Props.push_back({kind, paint, at, scale, b.When, -1}); };
			const bool leaning = b.Box.Z.z < 0.999;
			if (b.Material == Surface::Drywall && is(thin, 6) && is(h.z, top * 0.5))
			{
				show(PropKind::Plank, Place(along, {0, 0, 5 - h.z}), leaning ? PropPaint::DarkConcrete : PropPaint::White, {wide * 2.0 + 0.6, 14.4, 10});
			}
			else if ((b.Material == Surface::Drywall || b.Material == Surface::DarkConcrete || b.Material == Surface::Glass) && is(thin, 6) && is(h.z, (top - 215) * 0.5) && wide < 80)
			{
				const Frame under = Place(along, {0, 0, -h.z - 215});
				show(PropKind::DoorFrame, under, b.Material == Surface::Drywall ? (leaning ? PropPaint::DarkConcrete : PropPaint::Linen) : PropPaint::Steel, {wide / 65.0, 1, 1});
				const Region where = regionOf(b.Box.Origin);
				if (!leaning && where != Region::Street)
				{
					const Vec3 p = FrameOf(where).ToLocal(b.Box.Origin);
					if (InStairwell(p, 330.0) && Luck(b.Box.Origin) < 0.7)
					{
						show(PropKind::ExitSign, Place(under, {0, 0, 214}), PropPaint::White, {1, 1, 1});
					}
				}
			}
			else if (b.Material == Surface::Wood && is(h.z, 109.5) && is(std::min(h.x, h.y), 5) && is(wide, 9))
			{
				b.Prop = hidden; // the plain jambs, now part of a real frame
			}
			else if (b.Material == Surface::Wood && is(h.z, 5) && is(thin, 9) && wide > 50 && wide < 80)
			{
				b.Prop = hidden;
			}
			else if (b.Material == Surface::Glass && is(thin, 1) && wide > 60 && h.z > 90 && std::fabs(Dot(Inwards(b.Box.Origin, b.Box.Z), along.Y)) > 180)
			{
				if (Dot(Inwards(b.Box.Origin, b.Box.Z), along.Y) < 0.0)
				{
					along.X = along.X * -1.0;
					along.Y = along.Y * -1.0;
				}
				show(PropKind::WindowFrame, Place(along, {0, 0, -h.z}), PropPaint::White, {wide / (Tile * 0.5), 1, h.z / ((top - sill) * 0.5)});
				const Frame wall = Place(along, {0, WallThickness - 1.0, -h.z - sill});
				bool free = Luck(b.Box.Origin) < 0.45 && h.z < 150; // not where the glass reaches down to the floor
				for (const double x : {-60.0, -20.0, 20.0, 60.0})
				{
					const Vec3 spot = wall.ToWorld({x, 9, 0});
					free = free && !leaning && !index.SegmentBlocked(spot.x, spot.y, spot.z + 14, spot.z + 66);
				}
				if (free)
				{
					show(PropKind::Radiator, wall, PropPaint::White, {1, 1, 1});
				}
			}
			else if (b.Material == Surface::Light && is(h.z, 3) && is(wide, 70) && is(thin, 14))
			{
				show(PropKind::LampHousing, along, PropPaint::White, {1, 1, 1});
			}
			else if (b.Material == Surface::Rubble && is(thin, WallThickness * 0.5) && is(wide, Tile * 0.5) && h.z < 40)
			{
				b.Prop = SetCount++;
				for (int n = 0; n < 3; ++n)
				{
					const double turn = Luck(b.Box.Origin, n) < 0.5 ? 0.0 : Pi;
					Props.push_back({PropKind::BrokenWall, PropPaint::Rubble, Place(along, {(n - 1) * 133.3, 0, -h.z}, turn), {1.026, 0.89, h.z / 52.0}, b.When, b.Prop});
				}
			}
			else if (b.Material == Surface::Concrete && is(h.x, 57) && is(h.y, 192) && is(h.z, 10))
			{
				// The landing between two flights. The way up leads towards it, from the side with the open front.
				const Region where = regionOf(b.Box.Origin);
				const Vec3 p = FrameOf(where).ToLocal(b.Box.Origin);
				const bool eastward = p.x > TileCentre(static_cast<int>(std::floor((p.x + HalfWidth) / Tile)));
				show(PropKind::StairRail, Place(b.Box, {eastward ? -337.0 : 337.0, 0, -170}, eastward ? 0.0 : Pi), PropPaint::Steel, {1, 1, 1});
			}
			if (is(h.x, Tile * 0.5) && is(h.y, Tile * 0.5) && is(h.z, SlabThickness * 0.5))
			{
				const int tower = leaning ? 2 : regionOf(b.Box.Origin) == Region::Birch ? 1 : 0;
				const Vec3 p = (tower == 2 ? PartOf(b.Box.Z) : FrameOf(towers[tower])).ToLocal(b.Box.Origin);
				const int i = static_cast<int>(std::floor((p.x + HalfWidth) / Tile)), j = static_cast<int>(std::floor((p.y + HalfWidth) / Tile)), k = static_cast<int>(std::lround((p.z + SlabThickness * 0.5) / StoreyHeight));
				if (i >= 0 && i < Tiles && j >= 0 && j < Tiles && k >= 0 && k < Levels)
				{
					floor[cell(tower, k, i, j)] = 1;
				}
			}
		}

		// Where a floor stops, it is broken off. Below a floor hang the pipes of the storey underneath.
		for (int tower = 0; tower < 3; ++tower)
		{
			const Moment when = tower == 2 ? Moment::After : Moment::Always;
			const std::vector<Storey>& plan = Plans[static_cast<int>(towers[tower])];
			for (int k = 1; k < Levels; ++k)
			{
				const Frame& f = FrameOf(towers[tower], k);
				for (int n = 0; n < Tiles * Tiles; ++n)
				{
					const int i = n / Tiles, j = n % Tiles;
					if (!floor[cell(tower, k, i, j)])
					{
						continue;
					}
					const Vec3 centre{TileCentre(i), TileCentre(j), k * StoreyHeight};
					for (int side = 0; side < 4; ++side)
					{
						const int di = side == West ? -1 : side == East ? 1 : 0, dj = side == North ? -1 : side == South ? 1 : 0;
						const bool outer = IsOuter(static_cast<Side>(side), i, j);
						if (outer && (Stands(towers[tower], k, i + di, j + dj) || Stands(towers[tower], k - 1, i + di, j + dj)))
						{
							continue;
						}
						if (!outer && (floor[cell(tower, k, i + di, j + dj)] || (tower != 2 && IsStair(i + di, j + dj))))
						{
							continue;
						}
						const Vec3 rim = centre + Vec3{di * 188.0, dj * 188.0, 0};
						bool walled = false;
						for (const double along : {-60.0, 60.0})
						{
							const Vec3 p = f.ToWorld(rim + Vec3{dj * along, di * along, 0});
							walled = walled || ((outer || !Stands(towers[tower], k, i + di, j + dj)) && index.SegmentBlocked(p.x, p.y, p.z + 6, p.z + 120));
						}
						if (!walled)
						{
							const Frame edge = Place(f, centre + Vec3{di * 200.0, dj * 200.0, 0}, std::atan2(dj, di) - Pi * 0.5);
							Props.push_back({PropKind::BrokenEdge, Luck(centre, side) < 0.6 ? PropPaint::Concrete : PropPaint::Rubble, edge, {Luck(centre, side + 9) < 0.5 ? 1.0 : 0.985, 1, 1}, when, -1});
						}
					}
					const bool home = plan.size() >= static_cast<size_t>(k) && plan[static_cast<size_t>(k - 1)].Home[i][j];
					const bool hung = (towers[tower] == Region::Birch && (k == OfficeStorey + 1 || k == HotelStorey + 1 || k == WakeStorey + 1)) || (towers[tower] == Region::Alder && k == 1);
					const Frame below = Place(f, centre - Vec3{0, 0, SlabThickness});
					if (hung)
					{
						Props.push_back({PropKind::CeilingGrid, PropPaint::White, below, {1, 1, 1}, when, -1});
					}
					else if (!home && (j == 2 || Luck(centre) < 0.22) && !(towers[tower] == Region::Birch && (k == FlatsStorey + 1 || k == RestaurantStorey + 1)))
					{
						Props.push_back({PropKind::CeilingServices, PropPaint::Steel, Place(below, {0, -110, 0}), {1, 1, 1}, when, -1});
					}
				}
			}
		}
	}

	// ---------------------------------------------------------------- floors and ceilings

	/** A part of a storey and what lies on it, in centimetres from the middle. Concrete is the bare slab. */
	struct Covering
	{
		double X0, Y0, X1, Y1;
		Surface Kind;
	};

	/** What people walked on in the storeys that were laid out by hand. Later entries lie over earlier ones. Empty for all others. */
	static std::vector<Covering> CoveringsOf(Region where, int k)
	{
		constexpr double W = HalfWidth;
		using enum Surface;
		const auto is = [&](Region tower, int storey) { return where == tower && k == storey; };
		const Covering northLanding{-W, -800, -400, -400, TileFloor}, southLanding{400, 400, W, 800, TileFloor};
		if (is(Region::Birch, WakeStorey)) // the corridor, the flat, the room next door and the side with the windows
		{
			return {{-W, -W, W, W, Carpet}, {-W, -316, 876, -84, TileFloor}, {-W, -84, 876, 400, Wood}, {876, -W, W, W, Wood}, {414, 400, 876, W, TileFloor}};
		}
		if (is(Region::Birch, ListsStorey) || is(Region::Birch, ListsStorey - 1)) // where the lists were kept, somebody tidied up first
		{
			return {{-W, -W, W, W, Carpet}, southLanding};
		}
		if (is(Region::Birch, OfficeStorey))
		{
			return {{-W, -W, W, W, Carpet}, {400, -W, W, -400, TileFloor}, {-W, 800, W, W, WarmCarpet}, northLanding, southLanding};
		}
		if (is(Region::Birch, HotelStorey))
		{
			return {{-W, -W, W, W, WarmCarpet}, northLanding, southLanding};
		}
		if (is(Region::Birch, FlatsStorey)) // kitchen and bathroom lie side by side, the hall is everybody's
		{
			return {{-W, -W, W, W, Wood}, {250, -700, W, -200, TileFloor}, {0, -W, 250, 400, WarmCarpet}, northLanding, southLanding};
		}
		if (is(Region::Birch, RestaurantStorey)) // where Cedar tore the edge off, nothing is left on the slab
		{
			return {{-335, -W, W, W, Wood}, {330, -520, 850, -40, TileFloor}, {-335, 400, 400, W, Wood}, southLanding};
		}
		if (is(Region::Birch, ServerStorey)) // machines stand on concrete, the guard and the night shift do not
		{
			return {{-W, -400, -150, 400, TileFloor}, {-W, 400, 400, W, Carpet}, northLanding, southLanding};
		}
		if (k == 0)
		{
			return {{-W, -W, W, W, TileFloor}, {0, -W, W, -400, Concrete}}; // the post room is none of the guests' business
		}
		if (is(Region::Alder, DeckStorey))
		{
			return {{-W, -W, W, W, Concrete}}; // cars
		}
		return {};
	}

	/** Cuts overlapping parts into as few boxes as a simple search finds, so that no two faces lie in one plane. */
	void Lay(const Frame& f, double low, double high, const std::vector<Covering>& parts)
	{
		std::vector<double> xs, ys;
		for (const Covering& c : parts)
		{
			xs.insert(xs.end(), {c.X0, c.X1});
			ys.insert(ys.end(), {c.Y0, c.Y1});
		}
		for (std::vector<double>* cuts : {&xs, &ys})
		{
			std::sort(cuts->begin(), cuts->end());
			cuts->erase(std::unique(cuts->begin(), cuts->end(), [](double a, double b) { return b - a < 0.01; }), cuts->end());
		}
		if (xs.size() < 2 || ys.size() < 2)
		{
			return;
		}
		const size_t wide = xs.size() - 1, deep = ys.size() - 1;
		std::vector<Surface> cells(wide * deep, Surface::Concrete);
		const auto at = [&](size_t x, size_t y) -> Surface& { return cells[x * deep + y]; };
		for (const Covering& c : parts)
		{
			for (size_t x = 0; x < wide; ++x)
			{
				for (size_t y = 0; y < deep; ++y)
				{
					const double mx = (xs[x] + xs[x + 1]) * 0.5, my = (ys[y] + ys[y + 1]) * 0.5;
					if (mx > c.X0 && mx < c.X1 && my > c.Y0 && my < c.Y1)
					{
						at(x, y) = c.Kind;
					}
				}
			}
		}
		for (;;)
		{
			// The largest rectangle of one kind that is left.
			size_t from[2] = {}, to[2] = {};
			double most = 0.0;
			for (size_t x = 0; x < wide; ++x)
			{
				for (size_t y = 0; y < deep; ++y)
				{
					const Surface kind = at(x, y);
					size_t end = deep;
					for (size_t x2 = x; x2 < wide && kind != Surface::Concrete && at(x2, y) == kind; ++x2)
					{
						size_t y2 = y;
						while (y2 < end && at(x2, y2) == kind)
						{
							++y2;
						}
						end = y2;
						const double area = (xs[x2 + 1] - xs[x]) * (ys[end] - ys[y]);
						if (area > most)
						{
							most = area;
							from[0] = x, from[1] = y, to[0] = x2 + 1, to[1] = end;
						}
					}
				}
			}
			if (most <= 0.0)
			{
				return;
			}
			Add(f, {xs[from[0]], ys[from[1]], low}, {xs[to[0]], ys[to[1]], high}, at(from[0], from[1]));
			for (size_t x = from[0]; x < to[0]; ++x)
			{
				for (size_t y = from[1]; y < to[1]; ++y)
				{
					at(x, y) = Surface::Concrete;
				}
			}
		}
	}

	/**
	 * Boards, carpets and tiles in the standing towers, and plaster under the slabs above. The bare slab stays where nobody lived
	 * or worked: in stairwells, between machines and cars, and along everything that broke off. Everything here is flatter than
	 * the rugs and papers that lie at 0.5 cm and more, so it never shows through them, and nobody feels a step.
	 */
	void LayFloors()
	{
		constexpr double Thick = 0.4;
		constexpr int Levels = 32;
		const auto cell = [](int k, int i, int j) { return static_cast<size_t>((k * Tiles + i) * Tiles + j); };
		BlockIndex index;
		index.Build(Blocks);
		for (const Region where : {Region::Alder, Region::Birch})
		{
			const Frame& f = FrameOf(where);
			const std::vector<Storey>& plan = Plans[static_cast<int>(where)];
			const auto tileAt = [&](const Vec3& world, int& i, int& j, int& k)
			{
				const Vec3 p = f.ToLocal(world);
				i = static_cast<int>(std::floor((p.x + HalfWidth) / Tile));
				j = static_cast<int>(std::floor((p.y + HalfWidth) / Tile));
				k = static_cast<int>(std::floor((p.z + SlabThickness) / StoreyHeight));
				return i >= 0 && i < Tiles && j >= 0 && j < Tiles && k >= 0 && k < Levels;
			};
			std::vector<char> whole(cell(Levels, 0, 0), 0), kitchen = whole, burnt = whole;
			int i = 0, j = 0, k = 0;
			for (const Block& b : Blocks)
			{
				// Slabs of rubble fill holes and stay as they are.
				if (b.When != Moment::Before && b.Material == Surface::Concrete && b.Box.Z.z > 0.999 && std::fabs(b.Half.x - Tile * 0.5) < 0.1 && std::fabs(b.Half.y - Tile * 0.5) < 0.1
					&& std::fabs(b.Half.z - SlabThickness * 0.5) < 0.1 && tileAt(b.Box.Origin, i, j, k))
				{
					whole[cell(k, i, j)] = 1;
				}
			}
			for (const PropPlace& p : Props)
			{
				if (p.Kind == PropKind::KitchenUnit && tileAt(p.At.Origin + Vec3{0, 0, 5}, i, j, k))
				{
					kitchen[cell(k, i, j)] = 1;
				}
			}
			for (const Fire& fire : Fires)
			{
				if (tileAt(fire.Position + Vec3{0, 0, 5}, i, j, k))
				{
					burnt[cell(k, i, j)] = 1;
				}
			}
			const auto isWhole = [&](int storey, int x, int y) { return x >= 0 && x < Tiles && y >= 0 && y < Tiles && whole[cell(storey, x, y)]; };
			// Where a slab ends in the open, its covering is torn off a little earlier. Under a wall it may go on.
			const auto keepOff = [&](std::vector<Covering>& parts, int storey, bool stairsToo)
			{
				for (int n = 0; n < Tiles * Tiles; ++n)
				{
					const int x = n / Tiles, y = n % Tiles;
					const double x0 = TileStart(x), y0 = TileStart(y), x1 = x0 + Tile, y1 = y0 + Tile;
					if (!isWhole(storey, x, y))
					{
						parts.push_back({x0, y0, x1, y1, Surface::Concrete});
						continue;
					}
					for (int side = 0; side < 4; ++side)
					{
						const int di = side == West ? -1 : side == East ? 1 : 0, dj = side == North ? -1 : side == South ? 1 : 0;
						if (isWhole(storey, x + di, y + dj) || (IsOuter(static_cast<Side>(side), x, y) && Stands(where, storey, x + di, y + dj) && IsWingOpen(where, storey)))
						{
							continue;
						}
						const Vec3 centre{(x0 + x1) * 0.5, (y0 + y1) * 0.5, storey * StoreyHeight};
						double off = Luck(centre, side + 20) < 0.5 ? 22.0 : 48.0;
						if (IsStair(x + di, y + dj))
						{
							off = stairsToo ? 8.0 : 0.0;
						}
						else if (IsOuter(static_cast<Side>(side), x, y) || !Stands(where, storey, x + di, y + dj))
						{
							int walled = 0;
							for (const double along : {-120.0, 0.0, 120.0})
							{
								const Vec3 p = f.ToWorld(centre + Vec3{di * 188.0 + dj * along, dj * 188.0 + di * along, 0});
								walled += index.SegmentBlocked(p.x, p.y, p.z + 6, p.z + 60) ? 1 : 0;
							}
							off = walled == 3 ? 12.0 : off;
						}
						if (off > 0.0)
						{
							parts.push_back({di > 0 ? x1 - off : x0, dj > 0 ? y1 - off : y0, di < 0 ? x0 + off : x1, dj < 0 ? y0 + off : y1, Surface::Concrete});
						}
					}
				}
			};
			for (int storey = 0; storey < static_cast<int>(plan.size()); ++storey)
			{
				const Storey& s = plan[static_cast<size_t>(storey)];
				const Frame g = FloorOf(where, storey);
				const bool ruin = where == Region::Birch && IsRuin(storey);
				std::vector<Covering> parts = CoveringsOf(where, storey), above;
				const bool byHand = !parts.empty();
				// Whoever rented a storey chose one floor for all its rooms; homes have boards.
				const double taste = Luck({0, 0, storey * StoreyHeight}, static_cast<int>(where) + 30);
				const Surface common = taste < 0.35 ? Surface::Carpet : taste < 0.65 ? Surface::WarmCarpet : taste < 0.8 ? Surface::TileFloor : Surface::Wood;
				const bool plastered = where == Region::Birch && (storey == RestaurantStorey || storey == FlatsStorey);
				const bool hung = where == Region::Birch ? storey == WakeStorey || storey == OfficeStorey || storey == HotelStorey : storey == 0;
				for (int n = 0; n < Tiles * Tiles; ++n)
				{
					const int x = n / Tiles, y = n % Tiles;
					const double x0 = TileStart(x), y0 = TileStart(y), x1 = x0 + Tile, y1 = y0 + Tile;
					const bool home = !byHand && s.Home[x][y];
					if (home || plastered || hung)
					{
						above.push_back({x0, y0, x1, y1, hung ? Surface::White : Surface::Drywall});
					}
					if (byHand)
					{
						continue;
					}
					const auto gone = [&](int x2, int y2) { return x2 >= 0 && x2 < Tiles && y2 >= 0 && y2 < Tiles && !IsStair(x2, y2) && !isWhole(storey, x2, y2); };
					const bool torn = gone(x - 1, y) || gone(x + 1, y) || gone(x, y - 1) || gone(x, y + 1);
					const bool bare = !home && (burnt[cell(storey, x, y)] || Luck({x0, y0, storey * StoreyHeight}, 40) < (ruin ? 0.55 : torn ? 0.3 : 0.0));
					parts.push_back({x0, y0, x1, y1, bare ? Surface::Concrete : home ? Surface::Wood : common});
					if (home && kitchen[cell(storey, x, y)])
					{
						// Tiles in front of the units, which stand at the first outer wall EmitHome finds.
						constexpr double Deep = 200.0;
						parts.push_back(x == 0 ? Covering{x0, y0, x0 + Deep, y1, Surface::TileFloor} : x == Tiles - 1 ? Covering{x1 - Deep, y0, x1, y1, Surface::TileFloor}
							: y == 0 ? Covering{x0, y0, x1, y0 + Deep, Surface::TileFloor} : Covering{x0, y1 - Deep, x1, y1, Surface::TileFloor});
					}
				}
				keepOff(parts, storey, true);
				Lay(g, 0.0, Thick, parts);
				// Plaster, or white panels, hide the slab above. They end above the lamps, whose tops are 1 cm below the slab, and between the rails of a hung ceiling.
				keepOff(above, storey + 1, false);
				Lay(g, StoreyHeight - SlabThickness - Thick, StoreyHeight - SlabThickness, above);
			}
		}
	}

	// ---------------------------------------------------------------- what hangs on the walls

	/** What a wall belongs to decides what hangs on it. */
	enum class WallUse : uint8_t { Flat, WetRoom, Hall, HotelRoom, HotelCorridor, Restaurant, Office, Lobby, Service, Shaft, Ruin };

	/** The storeys of Birch that Cedar struck. */
	static constexpr bool IsRuin(int k) { return k >= RuinStorey - 1 && k <= RestaurantStorey - 1; }

	static WallUse WallUseAt(Region where, int k, double x, double y, bool home)
	{
		const auto within = [x, y](double x0, double y0, double x1, double y1) { return x > x0 && x < x1 && y > y0 && y < y1; };
		if (x > -HalfWidth && y > -HalfWidth && x < HalfWidth && y < HalfWidth && IsStair(static_cast<int>((x + HalfWidth) / Tile), static_cast<int>((y + HalfWidth) / Tile)))
		{
			return WallUse::Shaft;
		}
		if (where == Region::Birch)
		{
			switch (k)
			{
			case WakeStorey: return within(-HalfWidth, -316, 876, -84) || y > 400 ? WallUse::Hall : WallUse::Flat;
			case ListsStorey: case ListsStorey - 1: case OfficeStorey: return WallUse::Office;
			case HotelStorey: return within(-HalfWidth, -400, HalfWidth, -190) || y < -400 || y > 400 ? WallUse::HotelCorridor : WallUse::HotelRoom;
			case FlatsStorey: return within(250, -700, HalfWidth, -200) ? WallUse::WetRoom : within(0, -800, 250, 400) || y > 400 || (x < -400 && y < -400) ? WallUse::Hall : WallUse::Flat;
			case RestaurantStorey: return within(330, -520, 850, -40) ? WallUse::Service : WallUse::Restaurant;
			case ServerStorey: return y > 400 && x < 400 ? WallUse::Office : WallUse::Service;
			default:
				if (IsRuin(k))
				{
					return WallUse::Ruin;
				}
				break;
			}
		}
		if (where == Region::Alder && k == 0)
		{
			return y < -400 && x > 0 ? WallUse::Service : WallUse::Lobby;
		}
		if (where == Region::Alder && k == DeckStorey)
		{
			return WallUse::Service;
		}
		return home ? WallUse::Flat : WallUse::Office;
	}

	/** One side of a wall from end to end, seen from the room, with everything that already covers a part of it. */
	struct WallFace
	{
		struct Patch { double U0, U1, Z0, Z1, Room = 0.0; }; // Room is what is kept clear on both sides of it

		Frame Floor; // of the storey
		bool AlongY = false;
		double Face = 0.0, Out = 1.0; // where the surface lies, and which way the room is
		std::vector<std::array<double, 2>> Solid, Doors;
		std::vector<Patch> Taken;

		static constexpr double Edge = 25.0; // guns rest on edges, so nothing hangs there

		/** x to the right for whoever looks at it, y into the room. */
		Frame At(double u, double z) const
		{
			const Vec3 out = AlongY ? Vec3{Out, 0, 0} : Vec3{0, Out, 0};
			return {Floor.ToWorld(AlongY ? Vec3{Face, u, z} : Vec3{u, Face, z}), Floor.X * (AlongY ? 0.0 : Out) + Floor.Y * (AlongY ? -Out : 0.0), Floor.X * out.x + Floor.Y * out.y, Floor.Z};
		}
		double Right() const { return AlongY ? -Out : Out; }
		bool Free(double u0, double u1, double z0, double z1, double edge = Edge) const
		{
			bool solid = false;
			for (const auto& s : Solid)
			{
				solid = solid || (u0 >= s[0] + edge && u1 <= s[1] - edge);
			}
			for (const Patch& t : Taken)
			{
				const double room = std::min(t.Room, edge);
				solid = solid && (u1 <= t.U0 - room || u0 >= t.U1 + room || z1 <= t.Z0 || z0 >= t.Z1);
			}
			return solid;
		}
		void Take(double u0, double u1, double z0, double z1) { Taken.push_back({u0 - 5, u1 + 5, z0 - 5, z1 + 5}); }
		/** The stretches where nothing is in the way between two heights. */
		std::vector<std::array<double, 2>> Stretches(double z0, double z1, double least) const
		{
			std::vector<std::array<double, 2>> out;
			for (const auto& s : Solid)
			{
				double from = s[0] + Edge;
				std::vector<std::array<double, 2>> cuts;
				for (const Patch& t : Taken)
				{
					if (z1 > t.Z0 && z0 < t.Z1)
					{
						cuts.push_back({t.U0 - t.Room, t.U1 + t.Room});
					}
				}
				std::sort(cuts.begin(), cuts.end());
				cuts.push_back({s[1] - Edge, 1e9});
				for (const auto& cut : cuts)
				{
					const double to = std::min(cut[0], s[1] - Edge);
					if (to - from >= least)
					{
						out.push_back({from, to});
					}
					from = std::max(from, cut[1]);
				}
			}
			return out;
		}
	};

	/** Every full wall of the storeys with both its sides. Walls in one line are one, or something would hang across a joint. */
	std::vector<WallFace> FindWalls(Region where, int k) const
	{
		constexpr double Top = StoreyHeight - SlabThickness, Thin = 6.0;
		constexpr double Reach = 14.0, TallReach = 60.0; // whatever stands this close hides the wall, a cupboard from further away
		struct Near { Vec3 Low, High; };
		struct Line { bool AlongY; double Middle; std::vector<std::array<double, 2>> Solid, Doors; };
		std::vector<Near> near;
		std::vector<Line> lines;
		const Frame g = FloorOf(where, k);
		for (const Block& b : Blocks)
		{
			const Vec3 middle = g.ToLocal(b.Box.Origin);
			if (b.When == Moment::Before || std::fabs(middle.x) > HalfWidth + 300 || std::fabs(middle.y) > HalfWidth + 300 || std::fabs(middle.z - Top * 0.5) > 400)
			{
				continue;
			}
			const auto reach = [&b](const Vec3& way) { return std::fabs(Dot(b.Box.X, way)) * b.Half.x + std::fabs(Dot(b.Box.Y, way)) * b.Half.y + std::fabs(Dot(b.Box.Z, way)) * b.Half.z; };
			const Vec3 half{reach(g.X), reach(g.Y), reach(g.Z)}, low = middle - half, high = middle + half;
			if (high.z < 2.0 || low.z > Top - 1.0)
			{
				continue;
			}
			near.push_back({low, high});
			const bool alongY = half.y > half.x;
			const double thin = alongY ? half.x : half.y;
			if ((b.Material != Surface::Drywall && b.Material != Surface::DarkConcrete) || std::fabs(thin - Thin) > 0.05 || std::fabs(high.z - Top) > 0.5)
			{
				continue;
			}
			const bool full = low.z < 0.5;
			if (!full && std::fabs(low.z - 215) > 1.0)
			{
				continue;
			}
			const double line = alongY ? middle.x : middle.y;
			auto found = std::find_if(lines.begin(), lines.end(), [&](const Line& l) { return l.AlongY == alongY && std::fabs(l.Middle - line) < 0.05; });
			if (found == lines.end())
			{
				lines.push_back({alongY, line, {}, {}});
				found = lines.end() - 1;
			}
			(full ? found->Solid : found->Doors).push_back(alongY ? std::array<double, 2>{low.y, high.y} : std::array<double, 2>{low.x, high.x});
		}
		std::vector<WallFace> faces;
		for (Line& line : lines)
		{
			std::sort(line.Solid.begin(), line.Solid.end());
			std::vector<std::array<double, 2>> solid;
			for (const auto& s : line.Solid)
			{
				if (!solid.empty() && s[0] < solid.back()[1] + 0.5)
				{
					solid.back()[1] = std::max(solid.back()[1], s[1]);
				}
				else
				{
					solid.push_back(s);
				}
			}
			for (const double out : {-1.0, 1.0})
			{
				WallFace face{g, line.AlongY, line.Middle + out * Thin, out, solid, line.Doors, {}};
				for (const Near& n : near)
				{
					const double a = line.AlongY ? n.Low.x : n.Low.y, b = line.AlongY ? n.High.x : n.High.y;
					const double off = (out > 0 ? a : -b) - face.Face * out;
					if ((out > 0 ? b : -a) <= face.Face * out + 0.05 || off >= (n.High.z > 125 ? TallReach : Reach))
					{
						continue;
					}
					// Beside what reaches the ceiling or frames a door is a corner to lean round as well.
					const double room = n.High.z - n.Low.z > 200 && off < Reach ? WallFace::Edge : 5.0;
					face.Taken.push_back({line.AlongY ? n.Low.y : n.Low.x, line.AlongY ? n.High.y : n.High.x, n.Low.z - 4, n.High.z + 4, room});
				}
				faces.push_back(std::move(face));
			}
		}
		return faces;
	}

	/** A number in the seven strokes of AddDigit, but only to look at. Its middle is the frame. */
	void ShowNumber(const Frame& f, int number, double high, PropPaint paint)
	{
		static constexpr int Strokes[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
		const std::string text = std::to_string(number);
		const double wide = high * 0.5, t = high * 0.13, step = wide + high * 0.34;
		for (size_t n = 0; n < text.size(); ++n)
		{
			const double x = (static_cast<double>(n) - (static_cast<double>(text.size()) - 1.0) * 0.5) * step, w = wide * 0.5, h = high * 0.5;
			const double bars[7][4] = {{x, h, wide + t, t}, {x + w, h * 0.5, t, h - t}, {x + w, -h * 0.5, t, h - t}, {x, -h, wide + t, t}, {x - w, -h * 0.5, t, h - t}, {x - w, h * 0.5, t, h - t}, {x, 0, wide - t, t}};
			for (int bit = 0; bit < 7; ++bit)
			{
				if (Strokes[text[n] - '0'] >> bit & 1)
				{
					Show(-1, PropKind::Plank, Place(f, {bars[bit][0], 0.2, bars[bit][1]}), paint, {bars[bit][2], 0.4, bars[bit][3]});
				}
			}
		}
	}

	/**
	 * Plain walls get what people hang on them, so that a doorway is part of a home, a hotel or an office and not a hole in a
	 * cream surface. All of it is only looked at: it lies flat on the wall, and stays off every edge that somebody can lean
	 * round. Switches are the exception, they belong beside doors and are thinner than the door frame.
	 */
	void DressWalls()
	{
		for (const Region where : {Region::Alder, Region::Birch})
		{
			const std::vector<Storey>& plan = Plans[static_cast<int>(where)];
			for (int k = 0; k < static_cast<int>(plan.size()); ++k)
			{
				for (WallFace& face : FindWalls(where, k))
				{
					DressWall(face, where, k, plan[static_cast<size_t>(k)]);
				}
			}
		}
		// In the fallen tower hardly anything is left on its nail, and what is hangs the way down is now.
		Stage = Moment::After;
		for (int k = 5; k < WreckStoreys; k += 1)
		{
			for (WallFace& face : FindWalls(Region::Wreck, k))
			{
				for (const auto& s : face.Solid)
				{
					const double u = (s[0] + s[1]) * 0.5;
					const Frame at = face.At(u, 160);
					if (!face.AlongY && Luck(at.Origin, 60) < 0.3 && face.Free(u - 46, u + 46, 120, 200))
					{
						const double turn = std::asin(Clamp(at.X.z, -1.0, 1.0));
						if (const PropKind picture = PickPicture(PropKind::Landscape, at); picture != PropKind::Count)
						{
							Show(-1, picture, Crooked(at, -turn), PropPaint::Wood);
						}
					}
				}
			}
		}
		Stage = Moment::Always;
	}

	/**
	 * Of the pictures of one size the one whose last copy hangs furthest away, so that no room has the same one twice.
	 * None (Count) where all of them are in sight already.
	 */
	PropKind PickPicture(PropKind kind, const Frame& at)
	{
		PropKind best = PropKind::Count;
		double furthest = -1.0;
		for (const PropKind other : PicturesLike(kind))
		{
			double nearest = 1e9;
			for (const auto& hung : Pictures)
			{
				const Vec3 apart = hung.second.Origin - at.Origin;
				if (hung.first == other && std::fabs(apart.z) < 200.0 && Dot(at.Y, apart) > -2.0 && Dot(hung.second.Y, apart) < 2.0) // they face each other or the same way
				{
					nearest = std::min(nearest, Length(apart));
				}
			}
			if (nearest < 650.0)
			{
				continue;
			}
			nearest = std::min(nearest, 3000.0) + 200.0 * Luck(at.Origin, 90 + static_cast<int>(other)); // far enough is far enough
			if (nearest > furthest)
			{
				furthest = nearest;
				best = other;
			}
		}
		if (best != PropKind::Count)
		{
			Pictures.push_back({best, at});
		}
		return best;
	}

	void DressWall(WallFace& face, Region where, int k, const Storey& s)
	{
		// Rooms that were laid out by hand are on the way. Elsewhere a few things have to do.
		const bool byHand = !CoveringsOf(where, k).empty();
		const auto useAt = [&](double u)
		{
			const double off = face.Face + face.Out * 30.0, x = face.AlongY ? off : u, y = face.AlongY ? u : off;
			const int i = static_cast<int>(Clamp((x + HalfWidth) / Tile, 0.0, Tiles - 1.0)), j = static_cast<int>(Clamp((y + HalfWidth) / Tile, 0.0, Tiles - 1.0));
			return std::fabs(x) > HalfWidth || std::fabs(y) > HalfWidth ? WallUse::Ruin : WallUseAt(where, k, x, y, !byHand && s.Home[i][j]);
		};
		for (const Fire& fire : Fires)
		{
			const Vec3 p = face.Floor.ToLocal(fire.Position);
			const double off = (face.AlongY ? p.x : p.y) - face.Face, u = face.AlongY ? p.y : p.x;
			if (std::fabs(off) < 170 && p.z > -50 && p.z < 200)
			{
				face.Take(u - 150, u + 150, 0, StoreyHeight); // burnt
			}
		}
		const auto luck = [&](double u, int salt) { return Luck(face.At(u, 100).Origin, salt); };
		const PropPaint frames = luck(0, 70) < 0.45 ? PropPaint::CarBlack : PropPaint::Wood;
		// Hangs something with its middle at u and z, when all of it fits.
		const auto hang = [&](PropKind kind, double u, double z, double halfWide, double halfHigh, PropPaint paint, double scale = 1.0, double edge = WallFace::Edge)
		{
			halfWide *= scale;
			halfHigh *= scale;
			if (!face.Free(u - halfWide, u + halfWide, z - halfHigh, z + halfHigh, edge))
			{
				return false;
			}
			Frame at = face.At(u, z);
			const bool framed = !PicturesLike(kind).empty();
			const double chance = luck(u, 71);
			if (framed && chance < 0.05 && halfHigh < 40 && face.Free(u - halfWide, u + halfWide, 12, halfHigh * 2 + 6))
			{
				// It fell, and leans where it landed. Only the nail is missed.
				const double lean = std::asin(3.4 / (halfHigh * 2.0));
				at = face.At(u, halfHigh * std::cos(lean) + 0.6);
				at = {at.Origin + at.Y * 1.75, at.X, at.Y * std::cos(lean) + at.Z * std::sin(lean), at.Z * std::cos(lean) - at.Y * std::sin(lean)};
				face.Take(u - halfWide, u + halfWide, 0, halfHigh * 2 + 6);
			}
			else if (framed && chance < 0.2 && face.Free(u - halfWide - 5, u + halfWide + 5, z - halfHigh - 3, z + halfHigh + 3, edge))
			{
				at = Crooked(at, (chance < 0.12 ? -1.0 : 1.0) * (0.035 + 0.5 * std::fabs(chance - 0.12)));
			}
			if (framed && (kind = PickPicture(kind, at)) == PropKind::Count)
			{
				return false;
			}
			Show(-1, kind, at, paint, {scale, 1, scale});
			face.Take(u - halfWide, u + halfWide, z - halfHigh, z + halfHigh);
			return true;
		};
		// Nobody buys the same picture twice, or hangs two clocks on one wall.
		std::array<int, static_cast<size_t>(PropKind::Count)> hung{};
		PropKind last = PropKind::Count;
		const auto near = [&](PropKind kind, double u, double z, double halfWide, double halfHigh, PropPaint paint, double scale = 1.0)
		{
			if (hung[static_cast<size_t>(kind)] > 0 && (kind == PropKind::WallClock || kind == PropKind::Whiteboard || kind == PropKind::HoseCabinet || kind == PropKind::WallMirror))
			{
				return false;
			}
			if (kind == PropKind::Abstract && last == kind)
			{
				return false;
			}
			for (const double off : {0.0, -25.0, 25.0, -50.0, 50.0, -80.0, 80.0})
			{
				if (hang(kind, u + off, z, halfWide, halfHigh, paint, scale))
				{
					++hung[static_cast<size_t>(kind)];
					last = kind;
					return true;
				}
			}
			return false;
		};

		// Beside the doors.
		for (const auto& door : face.Doors)
		{
			const double middle = (door[0] + door[1]) * 0.5, side = luck(middle, 72) < 0.5 ? -1.0 : 1.0;
			const WallUse use = useAt(middle);
			if (use == WallUse::Ruin || (!byHand && luck(middle, 73) > 0.36))
			{
				continue;
			}
			for (const double way : {side, -side})
			{
				if (hang(PropKind::WallSwitch, middle + way * ((door[1] - door[0]) * 0.5 + 19.0), 105, 4.2, 4.2, PropPaint::White, 1.0, 8.0))
				{
					const double beside = middle + way * ((door[1] - door[0]) * 0.5 + 40.0);
					if ((use == WallUse::Flat || use == WallUse::HotelRoom || use == WallUse::Office) && luck(middle, 74) < (byHand ? 0.4 : 0.12))
					{
						hang(PropKind::Thermostat, beside, 148, 4.4, 5.4, PropPaint::White);
					}
					break;
				}
			}
			const double plate = middle - side * ((door[1] - door[0]) * 0.5 + 35.0);
			if (use == WallUse::HotelCorridor)
			{
				if (face.Free(plate - 13, plate + 13, 142, 168))
				{
					const Frame at = face.At(plate, 160);
					Show(-1, PropKind::DoorPlate, Place(at, {0, 0, -12}), PropPaint::Steel);
					ShowNumber(at, k * 100 + 1 + static_cast<int>((middle + HalfWidth) / 300.0), 7, PropPaint::Wood);
					face.Take(plate - 13, plate + 13, 142, 168);
				}
			}
			else if ((use == WallUse::Office || use == WallUse::Service) && (byHand || luck(middle, 81) < 0.4))
			{
				hang(PropKind::DoorPlate, plate, 158, 8, 3.5, PropPaint::Steel);
			}
			if (use == WallUse::Flat && where == Region::Birch && luck(middle, 75) < 0.5)
			{
				near(PropKind::CoatRack, middle + side * ((door[1] - door[0]) * 0.5 + 78.0), 134, 48, 42, frames);
			}
		}

		// Panels first: pictures hang above them.
		for (const auto& part : face.Stretches(10, 100, 80))
		{
			const WallUse use = useAt((part[0] + part[1]) * 0.5);
			if (use != WallUse::HotelCorridor && use != WallUse::Restaurant && use != WallUse::Lobby)
			{
				continue;
			}
			const double length = part[1] - part[0];
			const int count = std::max(static_cast<int>(std::lround(length / 105.0)), 1);
			for (int n = 0; n < count; ++n)
			{
				Show(-1, PropKind::WallPanel, face.At(part[0] + (n + 0.5) * length / count, 10), use == WallUse::HotelCorridor ? PropPaint::White : PropPaint::Wood, {length / count / 100.0, 1, 1});
			}
			face.Take(part[0] + 5, part[1] - 5, 10, 96);
		}

		for (const auto& part : face.Solid)
		{
			const double usable = part[1] - part[0] - 2.0 * WallFace::Edge;
			if (usable < 16)
			{
				continue;
			}
			const WallUse whole = useAt((part[0] + part[1]) * 0.5);
			const double spacing = whole == WallUse::Flat ? 215.0 : whole == WallUse::Restaurant || whole == WallUse::HotelRoom ? 230.0 : 270.0;
			const int bays = std::max(static_cast<int>(std::lround(usable / spacing)), 1);
			for (int bay = 0; bay < bays; ++bay)
			{
				const double wide = usable / bays, u = part[0] + WallFace::Edge + (bay + 0.5) * wide, chance = luck(u, 76), other = luck(u, 77);
				const WallUse use = useAt(u);
				const double socket = u + (other < 0.5 ? -0.32 : 0.32) * wide;
				if (use != WallUse::Ruin && use != WallUse::Shaft && luck(u, 78) < (byHand ? 0.65 : 0.06))
				{
					hang(PropKind::WallSocket, socket, 28, 7.8, 4.2, PropPaint::White);
				}
				if (luck(u, 79) < (use == WallUse::Ruin ? 0.4 : 0.035) && near(PropKind::WallCrack, u, 190, 44, 62, PropPaint::White, wide < 100 ? 0.6 : 1.0))
				{
					continue;
				}
				if (!byHand && luck(u, 82) < 0.75)
				{
					continue;
				}
				const auto gallery = [&]
				{
					// One wide picture and photographs of the family beside it, the way they collect over the years.
					if (wide > 170 && near(luck(u, 83) < 0.5 ? PropKind::Landscape : PropKind::Seaside, u - 22, 160, 35, 25, frames, 1.15))
					{
						const double from = face.Taken.back().U1; // beside where it ended up
						hang(PropKind::Portrait, from + 20, 172, 15, 20, frames, 0.85);
						hang(PropKind::Portrait, from + 17, 136, 15, 20, frames, 0.62);
						hang(PropKind::Portrait, from + 48, 158, 15, 20, frames, 1.0);
						return true;
					}
					return false;
				};
				switch (use)
				{
				case WallUse::Flat:
					if (byHand ? chance < 0.55 : chance < 0.3)
					{
						if (gallery())
						{
							break;
						}
					}
					else if (chance < 0.72)
					{
						if (near(PropKind::WallMirror, u, 142, 25, 60, frames))
						{
							break;
						}
					}
					else if (!byHand && chance > 0.85)
					{
						break;
					}
					if (wide < 75 || !near(chance < 0.5 ? PropKind::Abstract : other < 0.5 ? PropKind::Landscape : PropKind::Seaside, u, 158, 35, chance < 0.5 ? 50 : 25, frames, chance < 0.5 ? 0.8 : 1.0))
					{
						if (near(PropKind::Portrait, u, 160, 15, 20, frames) && wide > 60)
						{
							hang(PropKind::Portrait, face.Taken.back().U1 + 14, 154, 15, 20, frames, 0.7);
						}
					}
					break;
				case WallUse::WetRoom:
					near(chance < 0.5 ? PropKind::WallMirror : PropKind::WallClock, u, chance < 0.5 ? 145 : 205, chance < 0.5 ? 25 : 16, chance < 0.5 ? 60 : 16, PropPaint::White);
					break;
				case WallUse::HotelRoom:
					if (chance < 0.4 && near(PropKind::WallMirror, u, 142, 25, 60, PropPaint::Wood))
					{
						break;
					}
					if (!near(PropKind::Abstract, u, 164, 35, 50, PropPaint::Wood, 0.9))
					{
						near(PropKind::Seaside, u, 170, 35, 25, PropPaint::Wood);
					}
					break;
				case WallUse::HotelCorridor: case WallUse::Restaurant: case WallUse::Lobby:
					if (wide > 200 && chance < 0.6 && near(PropKind::Landscape, u, 164, 35, 25, PropPaint::Wood, 1.6))
					{
						break;
					}
					if (wide < 84 || !near(PropKind::Abstract, u, 164, 35, 50, PropPaint::CarBlack, 1.05))
					{
						near(PropKind::Portrait, u, 162, 15, 20, PropPaint::Wood, 1.2);
					}
					break;
				case WallUse::Hall:
					if (chance < 0.35 && near(PropKind::NoticeBoard, u, 155, 60, 45, PropPaint::Wood, 0.85))
					{
						break;
					}
					if (chance < 0.6 && near(PropKind::HoseCabinet, u, 125, 35, 40, PropPaint::White))
					{
						hang(PropKind::WallSign, face.Taken.back().U0 + 40, 188, 18, 9, PropPaint::CarRed);
						break;
					}
					if (!near(PropKind::Landscape, u, 160, 35, 25, frames, 1.2))
					{
						near(PropKind::WallSign, u, 175, 18, 9, PropPaint::CarGreen);
					}
					break;
				case WallUse::Office:
					if (chance < (byHand ? 0.28 : 0.14) && face.Out > 0 && wide > 190 && near(PropKind::Whiteboard, u, 150, 90, 57, PropPaint::Steel))
					{
						break;
					}
					if (chance < (byHand ? 0.52 : 0.3) && near(PropKind::NoticeBoard, u, 152, 60, 45, PropPaint::Steel))
					{
						if (other < 0.5)
						{
							hang(PropKind::WallClock, (face.Taken.back().U0 + face.Taken.back().U1) * 0.5, 226, 16, 16, PropPaint::CarBlack);
						}
						break;
					}
					if (chance < 0.64 && near(PropKind::HoseCabinet, u, 125, 35, 40, PropPaint::White))
					{
						hang(PropKind::WallSign, face.Taken.back().U0 + 40, 188, 18, 9, PropPaint::CarRed);
						break;
					}
					if (chance < 0.72)
					{
						near(PropKind::WallClock, u, 214, 16, 16, PropPaint::CarBlack);
					}
					else if ((byHand || chance > 0.84) && !near(PropKind::Abstract, u, 158, 35, 50, PropPaint::CarBlack))
					{
						near(PropKind::WallSign, u, 175, 18, 9, PropPaint::CarGreen);
					}
					break;
				case WallUse::Service:
					if (chance < 0.4 && near(PropKind::HoseCabinet, u, 125, 35, 40, PropPaint::White))
					{
						hang(PropKind::WallSign, face.Taken.back().U0 + 40, 188, 18, 9, PropPaint::CarRed);
					}
					else if (chance < 0.6)
					{
						near(PropKind::NoticeBoard, u, 152, 60, 45, PropPaint::Steel, 0.8);
					}
					else
					{
						near(PropKind::WallSign, u, 175, 18, 9, chance < 0.8 ? PropPaint::CarGreen : PropPaint::Navy, 1.3);
					}
					break;
				case WallUse::Shaft: case WallUse::Ruin:
					break;
				}
			}
			if (whole == WallUse::Shaft && !face.AlongY)
			{
				// The number of the storey, where the flight up begins.
				for (const double u : {part[0] + 60, part[1] - 60})
				{
					if (face.Free(u - 34, u + 34, 120, 172) && !face.Free(u - 34, u + 34, 8, 60))
					{
						ShowNumber(face.At(u, 146), k, 38, PropPaint::White);
						face.Take(u - 34, u + 34, 120, 172);
						break;
					}
				}
			}
		}

		// Cables on the wall, where nobody minds: a tray below the ceiling with drops to whatever needs them.
		for (const auto& part : face.Stretches(262, 280, 120))
		{
			const double middle = (part[0] + part[1]) * 0.5, length = part[1] - part[0];
			if (useAt(middle) != WallUse::Service)
			{
				continue;
			}
			Show(-1, PropKind::Plank, Place(face.At(middle, 270), {0, 2.5, 0}), PropPaint::Steel, {length, 5, 9});
			for (int n = 0; n < static_cast<int>(length / 260.0) + 1; ++n)
			{
				const double u = part[0] + 30 + luck(part[0] + n * 40.0, 80) * (length - 60);
				if (face.Free(u - 8, u + 8, 100, 262))
				{
					Show(-1, PropKind::Plank, Place(face.At(u, 192), {0, 1.2, 0}), PropPaint::Steel, {3, 2.4, 147});
					Show(-1, PropKind::Plank, Place(face.At(u, 112), {0, 2.4, 0}), PropPaint::White, {13, 4.8, 17});
					face.Take(u - 8, u + 8, 100, 262);
				}
			}
		}
	}

	void AddNode(const Vec3& p, Region where, int storey)
	{
		Nodes.push_back({p, where, storey, {}});
	}

	double Damage(Region where, int k) const
	{
		switch (where)
		{
		case Region::Alder: return 0.03;
		case Region::Birch: return k >= RuinStorey && k <= RestaurantStorey + 1 ? 0.2 : 0.06 + 0.005 * k;
		default: return 0.35;
		}
	}

	/** What share of the outer walls of a fallen storey is torn off, broken down to a stump, or has lost its panes. */
	struct Hurt
	{
		double Torn, Stump, Open;
	};
	/** Worst beside a break, almost whole four storeys away: it fell, and was not only tilted. */
	static Hurt HurtOf(int k)
	{
		static constexpr Hurt Away[] = {{0.42, 0.32, 0.24}, {0.10, 0.28, 0.42}, {0.02, 0.12, 0.48}, {0.0, 0.03, 0.34}, {0.0, 0.0, 0.14}};
		const int away = k >= WreckHead ? k - WreckHead : std::min(k - WreckStump, WreckBreak - 1 - k);
		return Away[std::clamp(away, 0, 4)];
	}

	/** Cedar tore the edge off the restaurant. */
	static bool IsTorn(Region where, int k, int i) { return where == Region::Birch && k == RestaurantStorey && i < 2; }

	Storey PlanStorey(Region where, int k, int storeys)
	{
		Storey s;
		const double damage = Damage(where, k);
		for (int i = 0; i < Tiles; ++i)
		{
			for (int j = 0; j < Tiles; ++j)
			{
				s.Slab[i][j] = k == 0 || IsProtected(i, j) || !Rng.Chance(damage);
				if (IsStair(i, j) || !Stands(where, k, i, j) || IsTorn(where, k, i))
				{
					s.Slab[i][j] = false;
				}
				s.WallEast[i][j] = i + 1 < Tiles && Rng.Chance(0.34);
				s.WallSouth[i][j] = j + 1 < Tiles && Rng.Chance(0.34);
			}
		}
		for (int side = 0; side < 4; ++side)
		{
			for (int n = 0; n < Tiles; ++n)
			{
				const double roll = Rng.Unit();
				const double gone = where == Region::Wreck ? HurtOf(k).Torn + HurtOf(k).Stump : damage;
				s.Outer[side][n] = roll < gone ? Facade::Missing : roll < gone + 0.1 ? Facade::Solid : Facade::Window;
				if (k == 0)
				{
					s.Outer[side][n] = n == 1 || n == 4 ? Facade::Open : Facade::Window;
				}
			}
		}
		// Whole corners of a floor are either untouched or not, so the two meet at a wall.
		const double untouched = where == Region::Alder ? 0.6 : where == Region::Birch && (k < RuinStorey || k > RestaurantStorey + 1) ? 0.4 : 0.0;
		for (int corner = 0; corner < 4 && k > 0; ++corner)
		{
			const bool party = where == Region::Alder && k == PartyStorey && corner == PartyCorner;
			if (!Rng.Chance(untouched) && !party)
			{
				continue;
			}
			for (int n = 0; n < 9; ++n)
			{
				const int i = corner % 2 * 3 + n % 3, j = corner / 2 * 3 + n / 3;
				if (IsStair(i, j) || !Stands(where, k, i, j))
				{
					continue;
				}
				s.Home[i][j] = s.Slab[i][j] = true;
				if (party)
				{
					// One big room.
					s.WallEast[i][j] = false;
					s.WallSouth[i][j] = j == 2;
					s.WallEast[2][j] = true;
				}
				for (int side = 0; side < 4; ++side)
				{
					if (IsOuter(static_cast<Side>(side), i, j))
					{
						s.Outer[side][side == West || side == East ? j : i] = Facade::Window;
					}
				}
			}
		}
		// Slabs that dropped at one end make extra ways up through the damaged towers.
		// Not where one of them would lead round a part of the way.
		if (where == Region::Birch && k + 1 < storeys && (k == ListsStorey || k == FlatsStorey || k == ServerStorey || (k < 11 && k % 3 == 1)))
		{
			s.RampTile = 3;
		}
		return s;
	}

	void BuildTower(Region where, const Frame& f, int storeys)
	{
		std::vector<Storey> plan;
		for (int k = 0; k < storeys; ++k)
		{
			plan.push_back(PlanStorey(where, k, storeys));
		}
		OpenPassages(where, plan);
		for (int k = 0; k < storeys; ++k)
		{
			Storey& s = plan[static_cast<size_t>(k)];
			if (s.RampTile < 0)
			{
				continue;
			}
			const int r = s.RampTile;
			Storey& above = plan[static_cast<size_t>(k + 1)];
			for (int i = r - 1; i <= r + 1; ++i)
			{
				s.Slab[i][5] = true;
				s.Home[i][5] = above.Home[i][5] = false;
				s.WallEast[i][5] = false;
			}
			above.Slab[r][5] = above.Slab[r + 1][5] = false;
			above.Slab[r + 2][5] = true;
			above.Home[r + 2][5] = false;
			above.WallEast[r + 1][5] = false;
		}
		for (int k = 0; k < storeys; ++k)
		{
			const size_t blocks = Blocks.size(), nodes = Nodes.size(), fires = Fires.size(), walls = Walls.size();
			EmitStorey(f, plan[static_cast<size_t>(k)], k, where);
			if (where == Region::Birch && k == storeys - 1)
			{
				// Laid out by hand. The random one is only made so that everything after it stays the same.
				Blocks.resize(blocks);
				Nodes.resize(nodes);
				Fires.resize(fires);
				Walls.resize(walls);
				BuildTopFloor(k);
			}
		}
		Plans[static_cast<int>(where)] = std::move(plan);
	}

	/**
	 * The first minutes of the game. A room, a corridor with somebody in it, and only one way on:
	 *
	 *      y -1175 +------------+---------------+-----+
	 *              |  (closed)  |  next room  body door
	 *         -316 +------------+--door---------+     |
	 *              | corridor     guard   |     | win |
	 *          -84 +----------------------+ P +-+ dow |
	 *              |  (closed)            |room | side|
	 *          400 +---------+ stairs +---------+     |
	 *              |         |        <- landing door |
	 *              +---------+----------------+-------+
	 */
	void BuildTopFloor(int k)
	{
		const double z = k * StoreyHeight, top = z + StoreyHeight - SlabThickness, in = HalfWidth - WallThickness;
		const Frame& f = Birch;
		const Random before = Rng;
		for (int i = 0; i < Tiles; ++i)
		{
			for (int j = 0; j < Tiles; ++j)
			{
				if (!IsStair(i, j))
				{
					Add(f, {TileStart(i), TileStart(j), z - SlabThickness}, {TileStart(i + 1), TileStart(j + 1), z}, Surface::Concrete);
				}
			}
		}
		EmitColumns(f, z, top, Region::Birch, k);
		for (int side = 0; side < 4; ++side)
		{
			for (int n = 0; n < Tiles; ++n)
			{
				// One hole in the outer wall, beside the way down: the first look at the burning city.
				EmitFacade(f, static_cast<Side>(side), OuterI(side, n), OuterJ(side, n), z, side == East && n == 3 ? Facade::Missing : Facade::Window, Region::Birch, k, side != South);
			}
		}
		for (int stair = 0; stair < 2; ++stair)
		{
			const double x0 = TileStart(StairI[stair]), y0 = TileStart(StairJ[stair]), back = stair == 0 ? x0 + Tile : x0;
			Add(f, {x0, y0 - 6, z}, {x0 + Tile, y0 + 6, top}, Surface::DarkConcrete);
			Add(f, {x0, y0 + Tile - 6, z}, {x0 + Tile, y0 + Tile + 6, top}, Surface::DarkConcrete);
			Add(f, {back - 6, y0, z}, {back + 6, y0 + Tile, top}, Surface::DarkConcrete);
			EmitStairs(f, stair, z, Region::Birch, k);
		}

		// Walls along x at y, and along y at x, each with one doorway or none.
		const auto wall = [&](bool alongY, double at, double from, double to, double door = 0.0, double width = 0.0)
		{
			const auto piece = [&](double a, double b, double lo, Surface s)
			{
				if (b > a)
				{
					Add(f, alongY ? Vec3{at - 6, a, lo} : Vec3{a, at - 6, lo}, alongY ? Vec3{at + 6, b, top} : Vec3{b, at + 6, top}, s);
				}
			};
			if (width <= 0.0)
			{
				piece(from, to, z, Surface::Drywall);
				return;
			}
			const double a = door - width * 0.5, b = door + width * 0.5;
			piece(from, a, z, Surface::Drywall);
			piece(b, to, z, Surface::Drywall);
			piece(a, b, z + 215, Surface::Drywall);
			for (const double edge : {a, b}) // the frame shows where the opening is
			{
				Add(f, alongY ? Vec3{at - 9, edge - 5, z} : Vec3{edge - 5, at - 9, z}, alongY ? Vec3{at + 9, edge + 5, z + 219} : Vec3{edge + 5, at + 9, z + 219}, Surface::Wood);
			}
			Add(f, alongY ? Vec3{at - 9, a - 5, z + 214} : Vec3{a - 5, at - 9, z + 214}, alongY ? Vec3{at + 9, b + 5, z + 224} : Vec3{b + 5, at + 9, z + 224}, Surface::Wood);
		};
		constexpr double NorthWall = -316, SouthWall = -84, EastWall = 876, PassageWest = 494, PassageEast = 706, RoomTop = 66;
		wall(false, NorthWall, -in, EastWall, 205, 130);
		wall(false, SouthWall, -in, PassageWest);
		wall(false, SouthWall, PassageEast, EastWall);
		wall(true, PassageWest, SouthWall - 6, RoomTop);
		wall(true, PassageEast, SouthWall - 6, RoomTop);
		wall(false, RoomTop, 414, EastWall, 600, 130);
		wall(true, 414, RoomTop, 400);
		wall(false, 400, 400, EastWall);
		wall(true, 414, 800, in);
		wall(true, 24, -in, NorthWall);
		wall(true, EastWall, -in, NorthWall, -700, 130);
		wall(true, EastWall, NorthWall, 400);
		wall(true, EastWall, 400, in, 600, 130);
		const auto spot = [&](double x, double y) { return f.ToWorld({x, y, z}); };
		Places.WakeUp = spot(640, 260);
		Places.Corner = spot(555, -40);
		Places.Guard = spot(-150, -200);
		Places.RoomDoor = spot(205, -330);
		Places.Pistol = spot(690, -700);
		Places.Ambush = spot(1010, -540);
		Places.AmbushDoor = spot(915, -700);
		static constexpr double Ways[][2] = {
			{640, 200}, {600, 0}, {600, -200}, {205, -200}, {-150, -200}, {-650, -200}, {205, -430}, {520, -640}, {760, -700}, {1010, -700},
			{1010, -300}, {1010, 150}, {1010, 600}, {660, 600}, {600, 700}, {1010, -1000}, {300, -950}};
		for (const auto& way : Ways)
		{
			AddNode(spot(way[0], way[1]), Region::Birch, k);
		}

		Stage = Moment::Always;
		const Frame floor = Place(f, {0, 0, z});
		FurnishLivingRoom(floor);
		FurnishCorridor(floor);
		FurnishNextRoom(floor);
		FurnishWindowSide(floor);
		FurnishLanding(floor);
		Rng = before;
	}

	// The furniture of the top floor. Its frames start at floor level, the ceiling is 335 above. The walking
	// routes (Ways) keep 60 cm to each side, and what the player can hide behind is checked in OpeningTests.

	/** Turned in its own plane: a picture that hangs crooked. */
	static Frame Crooked(const Frame& f, double angle)
	{
		return {f.Origin, f.X * std::cos(angle) + f.Z * std::sin(angle), f.Y, f.Z * std::cos(angle) - f.X * std::sin(angle)};
	}

	/** One end up or down: x climbs by the angle. */
	static Frame Sloped(const Frame& f, const Vec3& at, double yaw, double angle)
	{
		return Crooked(Place(f, at, yaw), angle);
	}

	/** A door leaf with panels and handles on both sides. The hinge is at the origin, the leaf runs along x. */
	void AddDoorLeaf(const Frame& f, double width)
	{
		const size_t from = Blocks.size();
		Add(f, {0, -1.8, 1.5}, {width, 1.8, 210}, Surface::White);
		Add(f, {13, -2.5, 22}, {width - 13, 2.5, 88}, Surface::White);
		Add(f, {13, -2.5, 112}, {width - 13, 2.5, 196}, Surface::White);
		Add(f, {width - 19, -6, 99}, {width - 6, 6, 102}, Surface::Steel); // the handles
		DressAs(from, PropKind::DoorLeaf, f, PropPaint::White, {width / 100.0, 1, 1});
	}

	/** The closed or ajar door of another flat, in a deep frame. Behind it is only darkness. The hinge is left (-1) or right (1). */
	void AddFlatDoor(const Frame& wall, double hinge, double open)
	{
		Add(wall, {-47, 0, 0}, {47, 1.2, 212}, Surface::Asphalt);
		Add(wall, {-56, 0, 0}, {-46, 11, 212}, Surface::Wood);
		Add(wall, {46, 0, 0}, {56, 11, 212}, Surface::Wood);
		Add(wall, {-56, 0, 211}, {56, 11, 221}, Surface::Wood);
		DressAs(Blocks.size() - 3, PropKind::DoorFrame, Place(wall, {0, 5.5, 0}), PropPaint::Linen, {0.725, 0.61, 0.985});
		AddDoorLeaf(Place(wall, {hinge * 45.0, 3.6, 0}, hinge < 0.0 ? open : Pi - open), 89);
	}

	void AddWallLamp(const Frame& wall, bool lit)
	{
		const size_t from = Blocks.size();
		Add(wall, {-4, 0, 178}, {4, 5, 196}, Surface::Steel);
		Add(wall, {-7, 4, 184}, {7, 12, 206}, lit ? Surface::WarmLight : Surface::White);
		DressAs(from, PropKind::WallLamp, wall, lit ? PropPaint::WarmLight : PropPaint::White);
	}

	void AddExtinguisher(const Frame& wall)
	{
		const size_t from = Blocks.size();
		Add(wall, {-7, 3, 62}, {7, 17, 108}, Surface::Fabric);
		Add(wall, {-5, 1, 62.5}, {5, 19, 107.5}, Surface::Fabric);
		Add(wall, {-3, 7, 108}, {3, 13, 114}, Surface::Steel);
		Add(wall, {-2, 5, 114}, {2, 20, 117}, Surface::Asphalt);
		AddLine(wall, {3, 10, 112}, {10, 11, 78}, 1.1, Surface::Asphalt);
		DressAs(from, PropKind::Extinguisher, wall);
	}

	/** Heel at the origin, toe along x. */
	void AddShoe(const Frame& f, Surface s)
	{
		const size_t from = Blocks.size();
		Add(f, {0, -4.5, 0}, {28, 4.5, 6}, s);
		Add(f, {0.5, -4, 6}, {13, 4, 11}, s);
		DressAs(from, PropKind::Shoe, f, PaintOf(s));
	}

	/** A snake plant: stiff upright leaves in a pot. */
	void AddPlant(const Frame& f, double size)
	{
		const size_t from = Blocks.size();
		const double r = 0.17 * size, rim = 0.36 * size;
		Add(f, {-r, -r, 0}, {r, r, rim}, Surface::White);
		Add(f, {-r * 0.85, -r * 0.85, rim}, {r * 0.85, r * 0.85, rim + 1}, Surface::Asphalt);
		for (int leaf = 0; leaf < 6; ++leaf)
		{
			const double yaw = leaf * 2.4, width = 0.055 * size;
			const Frame blade = Sloped(f, {r * 0.4 * std::cos(yaw), r * 0.4 * std::sin(yaw), rim}, yaw, -0.09 - leaf % 3 * 0.09);
			Add(blade, {-0.01 * size, -width, 0}, {0.01 * size, width, (0.5 + leaf * 5 % 7 * 0.05) * size}, Surface::DarkConcrete);
		}
		DressAs(from, PropKind::Plant, f, PropPaint::White, Vec3{1, 1, 1} * (size / 100.0));
	}

	/** A desk with a computer; the person sits on the side of +y. */
	void AddWorkplace(const Frame& f)
	{
		const size_t from = Blocks.size();
		Add(f, {-70, -35, 71}, {70, 35, 74}, Surface::Wood);
		Add(f, {-68, -33, 0}, {-65, 33, 71}, Surface::Steel);
		Add(f, {30, -30, 8}, {68, 32, 71}, Surface::White); // drawers
		Add(f, {-32, -20, 86}, {26, -17, 120}, Surface::Asphalt);
		Add(f, {-30, -17, 88}, {24, -16.6, 118}, Surface::Light);
		Add(f, {-10, -26, 74}, {4, -14, 88}, Surface::Asphalt);
		Add(f, {-26, 2, 74}, {18, 16, 76}, Surface::DarkConcrete); // keyboard
		Add(f, {44, 0, 74}, {52, 8, 84}, Surface::White);
		const int set = Dress(from);
		Show(set, PropKind::Desk, f);
		Show(set, PropKind::Computer, f);
	}

	void AddOfficeChair(const Frame& f)
	{
		const size_t from = Blocks.size();
		AddLine(f, {-28, 0, 5}, {28, 0, 5}, 2.5, Surface::Asphalt);
		AddLine(f, {0, -28, 5}, {0, 28, 5}, 2.5, Surface::Asphalt);
		Add(f, {-3, -3, 5}, {3, 3, 44}, Surface::Steel);
		Add(f, {-24, -24, 44}, {24, 24, 52}, Surface::DarkConcrete);
		Add(f, {-22, 21, 60}, {22, 27, 104}, Surface::DarkConcrete);
		DressAs(from, PropKind::OfficeChair, f);
	}

	/** Curtains on a rail, seen from the room: x along the window, y into the room. Each entry is a fold of cloth. */
	void AddCurtain(const Frame& wall, double left, double to, double bottom, double height, int folds, Surface s)
	{
		const size_t from = Blocks.size();
		for (int n = 0; n < folds; ++n)
		{
			const double w = (to - left) / folds, x = left + n * w, deep = n % 2 == 0 ? 2.0 : 5.5;
			Add(wall, {x, deep, bottom}, {x + w, deep + 4.5, height}, s);
		}
		DressAs(from, PropKind::Curtain, Place(wall, {left, 0, bottom}), s == Surface::White ? PropPaint::Linen : PaintOf(s), {(to - left) / 100.0, 1, (height - bottom) / 100.0});
	}

	/** Dinner for two in front of the television. The hob is still on. */
	void FurnishLivingRoom(const Frame& g)
	{
		Add(g, {420, 72, 0}, {870, 394, 1}, Surface::Wood); // floorboards
		Add(g, {500, -84, 0}, {700, 72, 1}, Surface::Wood);
		Add(g, {666, 70, 1}, {870, 72, 10}, Surface::White); // skirting
		Add(g, {500, -84, 1}, {502, 60, 10}, Surface::White);
		AddDoorLeaf(Place(g, {534, 76, 0}, Pi - 0.13), 106);

		const Frame sofa = Place(g, {830, 250, 0}, Pi);
		Add(sofa, {-34, -95, 14}, {42, 0, 44}, Surface::Fabric);
		Add(sofa, {-34, 1, 14}, {42, 95, 44}, Surface::Fabric);
		Add(sofa, {-40, -100, 14}, {-13, 100, 84}, Surface::Fabric);
		Add(sofa, {-34, -106, 14}, {42, -92, 62}, Surface::Fabric);
		Add(sofa, {-34, 92, 14}, {42, 106, 62}, Surface::Fabric);
		DressAs(Blocks.size() - 5, PropKind::Sofa, Place(sofa, {-40, 0, 0}, -Pi * 0.5), PropPaint::Fabric, {0.96, 0.97, 1});
		Add(Sloped(sofa, {-12, 66, 43}, 0.1, 1.2), {0, -22, -6}, {42, 22, 6}, Surface::White); // cushions
		Add(Sloped(sofa, {-10, -62, 43}, -0.2, 1.0), {0, -22, -6}, {42, 22, 6}, Surface::Drywall);
		Soften(Blocks.size() - 2);
		Add(sofa, {-14, -34, 42}, {47, 24, 45}, Surface::Rubble); // a blanket, thrown off
		Add(Place(sofa, {60, -4, 1}, 0.3), {-16, -26, 0}, {14, 24, 5}, Surface::Rubble);
		Soften(Blocks.size() - 2);

		Add(g, {588, 145, 1}, {772, 348, 2}, Surface::White); // the rug
		Add(g, {594, 151, 2}, {766, 342, 2.6}, Surface::Fabric);
		const Frame tea = Place(g, {738, 262, 2}, Pi * 0.5 + 0.06);
		Add(tea, {-58, -25, 36}, {58, 25, 40}, Surface::Wood);
		for (const double x : {-53.0, 49.0})
		{
			Add(tea, {x, -22, 0}, {x + 4, 22, 36}, Surface::Wood);
		}
		ShowTables(Dress(Blocks.size() - 3), tea, {-58, -25, 0}, {58, 25, 40});
		for (const double x : {-34.0, 24.0})
		{
			Add(tea, {x - 13, -22, 40}, {x + 13, 2, 41.4}, Surface::White);
			Add(tea, {x - 8, -17, 41.4}, {x + 1, -6, 44}, x < 0.0 ? Surface::Wood : Surface::Fabric);
			AddLine(tea, {x + 15, -20, 40.5}, {x + (x < 0.0 ? 15.0 : 9.0), 0, x < 0.0 ? 40.5 : 42.5}, 0.6, Surface::Steel);
			DressAs(Blocks.size() - 3, PropKind::PlaceSetting, Place(tea, {x, -8, 40}));
		}
		Add(tea, {-20, 8, 40}, {-13, 15, 53}, Surface::Glass);
		Add(Place(tea, {38, 12, 40}, 0.6), {-7, -3.5, 0}, {7, 3.5, 7}, Surface::Glass); // the other glass fell over
		Add(tea, {-2, 6, 40}, {6, 14, 62}, Surface::DarkConcrete); // the bottle
		Add(tea, {0.5, 8.5, 62}, {3.5, 11.5, 71}, Surface::DarkConcrete);
		DressAs(Blocks.size() - 2, PropKind::Bottle, Place(tea, {2, 10, 40}), PropPaint::BottleBrown, {1.05, 1.05, 1.03});

		// The television has lost its programme.
		Add(g, {424, 112, 12}, {466, 296, 42}, Surface::Wood);
		Add(g, {428, 120, 1}, {460, 288, 12}, Surface::Asphalt);
		Add(g, {432, 184, 42}, {454, 224, 52}, Surface::Asphalt);
		Add(g, {438, 139, 50}, {443, 269, 124}, Surface::Asphalt);
		DressAs(Blocks.size() - 2, PropKind::Television, Place(g, {441.7, 204, 42}, -Pi * 0.5));
		static constexpr Surface Bars[] = {Surface::White, Surface::WarmLight, Surface::Glass, Surface::Light, Surface::Ember, Surface::Fabric, Surface::Steel};
		for (int n = 0; n < 7; ++n)
		{
			Add(g, {443, 142 + n * 17.7, 70}, {443.6, 142 + (n + 1) * 17.7, 121}, Bars[n]);
		}
		Add(g, {436, 240, 42}, {460, 270, 47}, Surface::DarkConcrete);

		// The kitchen corner.
		Add(g, {430, 334, 3}, {490, 392, 182}, Surface::White);
		Add(g, {430, 333.4, 116}, {490, 334.2, 118}, Surface::Asphalt);
		Add(g, {483, 330, 70}, {485, 334, 110}, Surface::Steel);
		Add(g, {483, 330, 124}, {485, 334, 160}, Surface::Steel);
		DressAs(Blocks.size() - 4, PropKind::Fridge, Place(g, {460, 364.5, 0}, Pi));
		Add(Crooked(Place(g, {452, 333, 142}), 0.08), {-9, 0, -12}, {9, 0.8, 12}, Surface::Drywall); // a child's drawing
		Add(Crooked(Place(g, {452, 333, 142}), 0.08), {-5, -0.4, -6}, {4, 0, 4}, Surface::Fabric);
		Add(g, {494, 344, 0}, {612, 392, 10}, Surface::Asphalt);
		Add(g, {494, 338, 10}, {612, 392, 86}, Surface::White);
		Add(g, {492, 334, 86}, {614, 393, 90}, Surface::Wood);
		for (const double x : {494.0, 553.0})
		{
			Add(g, {x + 58, 337.5, 12}, {x + 59.4, 338.4, 85}, Surface::Asphalt);
			Add(g, {x + 18, 335, 78}, {x + 40, 338, 80}, Surface::Steel);
		}
		ShowUnits(Dress(Blocks.size() - 7), Place(g, {613, 394, 0}, Pi), 120, 60);
		Add(g, {498, 342, 90}, {550, 386, 91}, Surface::Asphalt);
		Add(g, {502, 360, 91}, {524, 382, 104}, Surface::Steel); // the pot
		Add(g, {524, 369, 99}, {540, 373, 101}, Surface::Asphalt);
		DressAs(Blocks.size() - 2, PropKind::Pot, Place(g, {513, 371, 91}), PropPaint::White, {0.92, 0.92, 0.9});
		Add(g, {530, 346, 91}, {546, 362, 91.5}, Surface::Ember);
		Add(g, {570, 345, 90}, {606, 380, 90.6}, Surface::Steel); // the sink
		Add(g, {586, 383, 90}, {589, 386, 114}, Surface::Steel);
		Add(g, {586, 364, 112}, {589, 386, 114}, Surface::Steel);
		DressAs(Blocks.size() - 3, PropKind::Sink, Place(g, {588, 393, 90}, Pi), PropPaint::White, {0.8, 0.95, 0.9});
		Add(g, {494, 360, 152}, {573, 394, 216}, Surface::White); // cupboards, one of them open
		Add(g, {533, 359.4, 153}, {534.4, 360.2, 215}, Surface::Asphalt);
		DressAs(Blocks.size() - 2, PropKind::WallUnit, Place(g, {533.5, 394, 152}, Pi), PropPaint::White, {1.316, 1, 1});
		Add(g, {574, 362, 152}, {612, 394, 216}, Surface::White);
		Add(g, {576, 361.2, 155}, {610, 362.1, 213}, Surface::Asphalt);
		Add(g, {577, 360, 156}, {600, 361.4, 172}, Surface::White);
		Add(Place(g, {612, 361, 152}, -1.9), {0, -1, 0}, {37, 1, 64}, Surface::White);

		const Frame picture = Crooked(OnWall(g, {690, 394, 152}, {0, -1, 0}), 0.09);
		Add(picture, {-42, 0, -28}, {42, 2.5, 28}, Surface::Wood);
		Add(picture, {-38, 2.5, -24}, {38, 3, 24}, Surface::White);
		Add(picture, {-38, 3, -24}, {38, 3.3, -6}, Surface::DarkConcrete);
		Add(picture, {12, 3, 4}, {22, 3.3, 14}, Surface::Fabric);

		// A bookcase with a few books on the floor.
		const size_t bookcase = Blocks.size();
		Add(g, {774, 391, 0}, {868, 394, 186}, Surface::Wood);
		Add(g, {772, 368, 0}, {775, 394, 188}, Surface::Wood);
		Add(g, {866, 368, 0}, {869, 394, 188}, Surface::Wood);
		static constexpr Surface Covers[] = {Surface::Fabric, Surface::White, Surface::DarkConcrete, Surface::Drywall};
		for (int shelf = 0; shelf < 5; ++shelf)
		{
			const double h = 4 + shelf * 45.0;
			Add(g, {775, 369, h}, {866, 391, h + 3}, Surface::Wood);
			for (int n = 0; n < 2 && shelf < 4; ++n)
			{
				const double x = 777 + n * 38.0 + shelf % 2 * 14;
				Add(g, {x, 373, h + 3}, {x + 34 - n * 8, 391, h + 26 + (n * 5 + shelf * 3) % 9}, Covers[(n + shelf) % 4]);
			}
		}
		DressAs(bookcase, PropKind::Bookcase, Place(g, {820.5, 394, 0}, Pi), PropPaint::Wood, {0.746, 0.87, 0.99});

		// Drawn curtains, and the lamp.
		const Frame window = OnWall(g, {870, 250, 0}, {-1, 0, 0});
		AddLine(window, {-118, 6, 252}, {118, 6, 252}, 1.4, Surface::Steel);
		Add(window, {-20, 0, 80}, {26, 1, 246}, Surface::Asphalt);
		Add(window, {1, 0, 80}, {5, 2, 246}, Surface::White);
		AddCurtain(window, -110, -20, 64, 250, 3, Surface::White);
		AddCurtain(window, 26, 110, 64, 250, 3, Surface::White);
		Add(g, {834, 98, 138}, {862, 126, 164}, Surface::WarmLight);
		Add(g, {846, 110, 3}, {850, 114, 138}, Surface::Steel);
		Add(g, {834, 98, 1}, {862, 126, 3}, Surface::Steel);
		DressAs(Blocks.size() - 3, PropKind::FloorLamp, Place(g, {848, 112, 1}), PropPaint::WarmLight, {1, 1, 1.02});
		AddPlant(Place(g, {742, 106, 1}), 78);

		// Coats and shoes at the door.
		Add(g, {697.5, -62, 170}, {700, 44, 178}, Surface::Wood);
		static constexpr Surface Hung[] = {Surface::DarkConcrete, Surface::Fabric, Surface::Rubble};
		for (int n = 0; n < 3; ++n)
		{
			const double y = -42 + n * 33.0, low = n == 1 ? 104 : 78;
			Add(g, {689, y - 13, low}, {697, y + 13, 168}, Hung[n]);
			Add(g, {691, y - 18, low + 14}, {698, y + 18, 160}, Hung[n]); // the sleeves
			Soften(Blocks.size() - 2);
		}
		AddShoe(Place(g, {697, -48, 1}, Pi), Surface::Asphalt);
		AddShoe(Place(g, {697, -36, 1}, Pi - 0.1), Surface::Asphalt);
		AddShoe(Place(g, {698, 4, 1}, Pi + 0.3), Surface::Fabric);
	}

	/** Everybody left this corridor at a run. */
	void FurnishCorridor(const Frame& g)
	{
		constexpr double NorthFace = -310, SouthFace = -90;
		const auto north = [&](double x) { return OnWall(g, {x, NorthFace, 0}, {0, 1, 0}); };
		const auto south = [&](double x) { return OnWall(g, {x, SouthFace, 0}, {0, -1, 0}); };
		Add(g, {-1175, -264, 0}, {870, -136, 0.8}, Surface::WarmCarpet); // the runner
		Add(g, {-1175, NorthFace, 0}, {135, NorthFace + 2, 11}, Surface::Wood);
		Add(g, {275, NorthFace, 0}, {870, NorthFace + 2, 11}, Surface::Wood);
		Add(g, {-1175, SouthFace - 2, 0}, {488, SouthFace, 11}, Surface::Wood);
		Add(g, {712, SouthFace - 2, 0}, {870, SouthFace, 11}, Surface::Wood);
		AddFlatDoor(south(-420), 1, 0.42);
		AddFlatDoor(south(330), -1, 0.0);
		AddFlatDoor(north(-700), -1, 0.5);
		AddFlatDoor(north(-100), -1, 0.3);
		AddFlatDoor(OnWall(g, {870, -200, 0}, {-1, 0, 0}), 1, 0.0); // locked
		for (const double x : {-560.0, 40.0, 420.0})
		{
			AddWallLamp(north(x), x > 0.0);
		}
		AddWallLamp(south(-180), true);
		AddExtinguisher(south(215));
		Add(g, {290, -130, 0}, {370, -95, 1.5}, Surface::Rubble); // doormats
		Add(g, {-140, -305, 0}, {-60, -270, 1.5}, Surface::Rubble);
		for (const double x : {-640.0, 420.0})
		{
			Add(g, {x - 70, -214, 328}, {x + 70, -186, 334}, Surface::Light);
		}

		// A piece of the ceiling came down.
		Add(g, {60, -262, 333.5}, {186, -138, 335}, Surface::Asphalt);
		Add(Sloped(g, {186, -200, 333}, Pi, -0.75), {0, -61, 0}, {124, 61, 2}, Surface::White);
		AddLine(g, {90, -225, 335}, {104, -238, 214}, 0.9, Surface::Asphalt);
		AddLine(g, {130, -160, 335}, {122, -172, 236}, 0.7, Surface::Steel);
		Add(Sloped(g, {-24, -302, 1}, 0.03, 0.0), {0, 0, 0}, {60, 14, 2}, Surface::White);
		Random bits(41);
		for (int n = 0; n < 5; ++n)
		{
			const double r = bits.Range(3, 11);
			const Vec3 at{bits.Range(40, 230), bits.Range(-280, -120), 0.8};
			Add(Place(g, at, bits.Range(0, Pi)), {-r, -r * 0.6, 0}, {r, r * 0.6, bits.Range(1, 4)}, Surface::White);
		}

		// What they dropped: an open suitcase, a shoe, a phone that is still lit.
		const Frame suitcase = Place(g, {20, -116, 0}, 0.1);
		Add(suitcase, {-34, -22, 0}, {34, 20, 13}, Surface::DarkConcrete);
		Add(suitcase, {-34, 17, 13}, {34, 22, 46}, Surface::DarkConcrete);
		Add(suitcase, {-26, -16, 13}, {20, 12, 19}, Surface::Fabric);
		Add(Place(g, {74, -122, 0}, 0.7), {-16, -9, 0}, {16, 12, 3}, Surface::White);
		AddShoe(OnSide(Place(g, {440, -152, 5.3}, 2.5)), Surface::Fabric);
		const Frame phone = Place(g, {345, -228, 0.8}, 0.5);
		Add(phone, {-8, -4, 0}, {8, 4, 0.9}, Surface::Asphalt);
		Add(phone, {-7, -3.5, 0.9}, {7, 3.5, 1.1}, Surface::Light);
		AddFire(g.ToWorld({-930, -170, 0}), 60);
	}

	/** An office, turned over by somebody in a hurry. Low drawers, tall cupboards and a tipped desk give cover. */
	void FurnishNextRoom(const Frame& g)
	{
		Add(g, {30, -1150, 0}, {870, -322, 0.6}, Surface::Carpet);
		Add(g, {30, -324, 0.6}, {140, -322, 11}, Surface::Wood);
		Add(g, {270, -324, 0.6}, {870, -322, 11}, Surface::Wood);
		AddDoorLeaf(Place(g, {137, -328, 0}, -Pi * 0.5 - 0.12), 122);
		AddDoorLeaf(Place(g, {886, -768, 0}, -Pi * 0.5 + 0.12), 122);

		// Beside the way in: drawers to crouch behind.
		Add(g, {276, -386, 0}, {374, -326, 104}, Surface::Steel);
		Add(g, {274, -388, 104}, {375, -326, 107}, Surface::Wood);
		Add(g, {324, -386.6, 3}, {326, -385.8, 102}, Surface::Asphalt);
		for (const double h : {34.0, 69.0})
		{
			Add(g, {278, -386.6, h}, {372, -385.8, h + 1.2}, Surface::Asphalt);
		}
		DressAs(Blocks.size() - 5, PropKind::Filing, Place(g, {325, -356, 0}), PropPaint::Steel, {1.1, 1.24, 0.79});
		Add(Place(g, {301, -354, 107}, 0.2), {-18, -13, 0}, {18, 13, 25}, Surface::Drywall); // a box of files
		DressAs(Blocks.size() - 1, PropKind::Carton, Place(g, {301, -354, 107}, 0.2), PropPaint::Carton, {0.36, 0.26, 0.25});

		// Near the far door: tall cupboards that divide the room, one of them emptied.
		for (int n = 0; n < 3; ++n)
		{
			const double y = -617 + n * 46.0;
			Add(g, {692, y, 0}, {738, y + 45, 196}, Surface::Steel);
			Add(g, {691.2, y + 38, 92}, {692, y + 40, 108}, Surface::White);
			DressAs(Blocks.size() - 2, PropKind::Cupboard, Place(g, {715, y + 22.5, 0}, -Pi * 0.5), PropPaint::Steel, {0.5, 0.92, 0.98});
		}
		Add(g, {691, -523, 8}, {692.2, -482, 190}, Surface::Asphalt);
		for (const double h : {70.0, 130.0})
		{
			Add(g, {690, -522, h}, {692.4, -483, h + 2.5}, Surface::Steel);
		}
		Add(Place(g, {690, -480, 0}, Pi - 0.5), {0, -1, 5}, {42, 1, 193}, Surface::Steel);
		Add(Place(g, {716, -560, 196}, 0.3), {-19, -26, 0}, {17, 24, 28}, Surface::Drywall);
		DressAs(Blocks.size() - 1, PropKind::Carton, Place(Place(g, {716, -560, 196}, 0.3), {-1, -1, 0}), PropPaint::Carton, {0.36, 0.5, 0.28});

		// In the middle: a desk on its side, the top towards the far door, and what stood on it.
		const Frame desk = OnSide(Place(g, {530, -920, 38}, -1.13));
		Add(desk, {-80, -38, 0}, {80, 52, 5}, Surface::Wood);
		Add(desk, {-76, -34, 5}, {-72, 48, 68}, Surface::Steel);
		Add(desk, {72, -34, 5}, {76, 48, 68}, Surface::Steel);
		DressAs(Blocks.size() - 3, PropKind::Table, TopDown(Place(desk, {0, 7, 70})), PropPaint::Wood, {1.6, 0.9, 0.933});
		const Frame monitor = Sloped(g, {606, -940, 4}, 0.9, 0.12);
		Add(monitor, {-28, -17, 0}, {28, 17, 3}, Surface::Asphalt);
		Add(Place(g, {556, -838, 0.6}, 1.9), {-22, -7, 0}, {22, 7, 2.5}, Surface::Asphalt);

		// Along the walls, almost as it was this morning.
		AddWorkplace(Place(g, {150, -1105, 0}));
		AddOfficeChair(Place(g, {175, -1020, 0}, 0.5));
		AddFoldingTable(Place(g, {330, -1040, 0}, 0.2));
		Add(Place(g, {360, -1040, 74}, 0.4), {-20, -16, 0}, {20, 16, 12}, Surface::White); // a tray of paper
		const size_t lockers = Blocks.size();
		Add(g, {40, -760, 0}, {86, -560, 185}, Surface::Steel); // lockers
		for (int n = 1; n < 4; ++n)
		{
			Add(g, {85.8, -760 + n * 50.0 - 0.7, 6}, {86.6, -760 + n * 50.0 + 0.7, 180}, Surface::Asphalt);
		}
		const int lockerSet = Dress(lockers);
		for (int n = 0; n < 2; ++n)
		{
			Show(lockerSet, PropKind::Cupboard, Place(g, {63, -710 + n * 100.0, 0}, Pi * 0.5), PropPaint::Steel, {1.11, 0.92, 0.925});
		}
		Add(Place(g, {87, -600, 0}, 0.6), {0, -1, 6}, {38, 1, 180}, Surface::Steel);
		Add(g, {560, -1165, 0}, {760, -1120, 75}, Surface::Wood);
		Add(g, {590, -1160, 75}, {640, -1122, 104}, Surface::White); // the printer
		Add(g, {596, -1122, 82}, {634, -1104, 84}, Surface::White);
		AddChair(Place(g, {660, -1040, 0}, 0.7), Pose::Side);
		AddChair(Place(g, {330, -520, 0}, 2.0), Pose::Back);
		Add(g, {834, -556, 0}, {868, -522, 98}, Surface::White); // the water cooler
		Add(g, {838, -552, 98}, {864, -526, 140}, Surface::Glass);

		// Files on the west wall, half of them on the floor.
		const size_t files = Blocks.size();
		Add(g, {30, -1050, 0}, {33, -800, 192}, Surface::Wood);
		for (int shelf = 0; shelf < 5; ++shelf)
		{
			const double h = 3 + shelf * 46.0, from = -1046 + shelf * 37 % 60;
			Add(g, {33, -1050, h}, {64, -800, h + 3}, Surface::Wood);
			if (shelf < 4)
			{
				Add(g, {36, from, h + 3}, {62, from + 74, h + 34}, shelf % 2 == 0 ? Surface::White : Surface::DarkConcrete);
				Add(g, {36, from + 96, h + 3}, {62, from + 136 + shelf * 12, h + 34}, shelf % 2 == 0 ? Surface::Fabric : Surface::White);
			}
		}
		const int fileSet = Dress(files);
		for (int n = 0; n < 2; ++n)
		{
			Show(fileSet, PropKind::Bookcase, Place(g, {30, -987.5 + n * 125.0, 0}, -Pi * 0.5), PropPaint::Wood, {0.96, 1.13, 1.01});
		}
		Random spilled(97);
		for (int n = 0; n < 4; ++n)
		{
			const Vec3 at{spilled.Range(84, 170), spilled.Range(-990, -800), 0.6};
			Add(Place(g, at, spilled.Range(0, Pi)), {-15, -13, 0}, {15, 13, 6}, n % 3 == 0 ? Surface::Fabric : n % 3 == 1 ? Surface::White : Surface::DarkConcrete);
		}

		// The whiteboard hangs by one corner.
		const Frame board = Crooked(OnWall(g, {540, -322, 150}, {0, -1, 0}), 0.16);
		Add(board, {-92, 0, -52}, {92, 2, 52}, Surface::Steel);
		Add(board, {-89, 2, -49}, {89, 2.6, 49}, Surface::White);
		Add(board, {-50, 2, -56}, {50, 9, -53}, Surface::Steel);
		for (int n = 0; n < 3; ++n)
		{
			Add(board, {-70 + n * 22.0, 2.6, 8 - n % 2 * 17.0}, {-56 + n * 22.0, 3, 22 - n % 2 * 17.0}, n % 2 == 0 ? Surface::Fabric : Surface::Drywall);
		}
		AddLine(board, {24, 2.8, -20}, {48, 2.8, 14}, 0.6, Surface::Asphalt);
		AddLine(board, {48, 2.8, 14}, {76, 2.8, -8}, 0.6, Surface::Asphalt);

		for (int n = 0; n < 9; ++n)
		{
			Add(Place(g, {Extra.Range(420, 800), Extra.Range(-1000, -420), 0.6}, Extra.Range(0, Pi)), {-10, -14, 0}, {10, 14, 0.8}, Surface::White);
		}
		Add(g, {500, -760, 328}, {640, -732, 334}, Surface::Light);
		Add(g, {330, -780, 333.5}, {450, -660, 335}, Surface::Asphalt); // here too a panel came down
		Add(Sloped(g, {330, -720, 333}, 0.0, -1.1), {0, -59, 0}, {119, 59, 2}, Surface::White);
		AddLine(g, {420, -690, 335}, {428, -702, 226}, 0.9, Surface::Asphalt);
		// Blinds, one of them torn off at one end.
		Add(g, {30, -1172, 230}, {375, -1168, 330}, Surface::Drywall);
		Add(Crooked(Place(g, {430, -1168, 326}), -0.2), {0, -2, -70}, {330, 1, 0}, Surface::Drywall);
	}

	/** The gallery along the windows. One bay of the front is gone, with the burning city behind it. */
	void FurnishWindowSide(const Frame& g)
	{
		const Frame front = OnWall(g, {1172, 0, 0}, {-1, 0, 0}); // x runs south
		// The dark window of the living room, with its curtains drawn.
		Add(g, {882, 146, 72}, {884, 354, 254}, Surface::Drywall);
		Add(g, {882, 236, 76}, {884.6, 266, 250}, Surface::Asphalt);
		for (const double y : {140.0, 354.0})
		{
			Add(g, {882, y, 66}, {889, y + 6, 260}, Surface::Wood);
		}
		Add(g, {882, 140, 254}, {889, 360, 260}, Surface::Wood);
		Add(g, {882, 136, 66}, {894, 364, 72}, Surface::Wood);
		Add(g, {886, 146, 72}, {887, 354, 254}, Surface::Glass);

		// Curtains, still tidy on both sides of the hole.
		for (const double y : {-800.0, -200.0, 600.0})
		{
			const double half = y < -500.0 ? 370.0 : 165.0;
			AddLine(front, {y - half, 7, 318}, {y + half, 7, 318}, 1.6, Surface::Steel);
			AddCurtain(front, y - half, y - half + 42, 6, 316, 2, Surface::White);
			AddCurtain(front, y + half - 42, y + half, 6, 316, 2, Surface::White);
		}
		// This rail holds at one end only.
		AddLine(front, {382, 7, 316}, {138, 28, 128}, 1.6, Surface::Steel);
		const Frame rag = Crooked(Place(front, {250, 17, 214}), -0.25);
		Add(rag, {-26, -2, -96}, {-6, 2, 14}, Surface::White);
		Add(rag, {-6, 1, -74}, {20, 5, 8}, Surface::White);

		// The torn edges, with the steel sticking out.
		static constexpr double Torn[][5] = { // y, z, half width, half height, turn
			{8, 60, 22, 62, 0.12}, {2, 170, 15, 58, -0.2}, {14, 285, 24, 52, 0.15}, {60, 322, 48, 14, -0.12}, {170, 330, 70, 9, 0.08},
			{300, 326, 62, 13, -0.06}, {372, 268, 20, 62, -0.2}, {381, 140, 14, 70, 0.1}, {366, 40, 26, 42, 0.25}, {150, 34, 44, 13, 0.14}};
		for (const auto& t : Torn)
		{
			Add(Crooked(Place(front, {t[0], -14, t[1]}), t[4]), {-t[2], -14, -t[3]}, {t[2], 14, t[3]}, Surface::Rubble);
		}
		static constexpr double Bars[][6] = {{26, 210, 1180, 74, 196, 1176}, {24, 246, 1184, 60, 262, 1200}, {376, 200, 1182, 330, 184, 1168}};
		for (const auto& b : Bars)
		{
			AddLine(g, {b[2], b[0], b[1]}, {b[5], b[3], b[4]}, 0.9, Surface::Steel);
		}

		// Everything the blast threw in.
		Add(Place(g, {1120, -120, 0}, 0.3), {-40, -50, 0}, {40, 50, 30}, Surface::Rubble);
		Add(Sloped(g, {1096, -104, 24}, 1.1, 0.35), {-34, -26, 0}, {34, 26, 13}, Surface::Rubble);
		Add(Place(g, {1120, 335, 0}, -0.4), {-42, -34, 0}, {36, 36, 44}, Surface::Rubble);
		Add(Sloped(g, {1112, 300, 14}, 2.0, -0.5), {-26, -20, 0}, {34, 20, 11}, Surface::Rubble);
		Random blown(63);
		for (int n = 0; n < 6; ++n)
		{
			const double r = blown.Range(4, 15);
			const Vec3 at{blown.Range(900, 1150), blown.Range(-60, 430), 0};
			Add(Place(g, at, blown.Range(0, Pi)), {-r, -r * 0.7, 0}, {r, r * 0.7, blown.Range(2, 9)}, Surface::Rubble);
		}
		for (int n = 0; n < 10; ++n)
		{
			const double r = blown.Range(5, 17);
			const Vec3 at{blown.Range(890, 1150), blown.Range(-140, 470), 0.4};
			Add(Place(g, at, blown.Range(0, Pi)), {-r, -r * 0.35, 0}, {r, r * 0.35, 0.8}, Surface::Glass);
		}
		AddFire(g.ToWorld({1138, 22, 0}), 42);

		// Where people used to sit, and a pram nobody came back for.
		Add(g, {890, 180, 40}, {930, 320, 45}, Surface::Wood);
		for (const double y : {190.0, 304.0})
		{
			Add(g, {892, y, 0}, {928, y + 6, 40}, Surface::Steel);
		}
		ShowTables(Dress(Blocks.size() - 3), g, {890, 180, 0}, {930, 320, 45});
		const Frame pram = Place(g, {908, -300, 0}, Pi * 0.5 - 0.1);
		const size_t pramFrom = Blocks.size();
		Add(pram, {-34, -19, 42}, {30, 19, 48}, Surface::Fabric);
		Add(pram, {-34, -19, 48}, {30, -16, 66}, Surface::Fabric);
		Add(pram, {-34, 16, 48}, {30, 19, 66}, Surface::Fabric);
		Add(pram, {27, -19, 48}, {30, 19, 66}, Surface::Fabric);
		Add(pram, {-37, -20, 48}, {-6, 20, 94}, Surface::Fabric); // the hood
		Add(pram, {-6, -16, 48}, {26, 16, 56}, Surface::White);
		for (const double y : {-19.0, 19.0})
		{
			AddLine(pram, {-26, y, 12}, {24, y, 42}, 1.2, Surface::Steel);
			AddLine(pram, {28, y, 46}, {52, y, 98}, 1.2, Surface::Steel);
			for (const double x : {-28.0, 28.0})
			{
				Add(pram, {x - 10, y - 2, 2}, {x + 10, y + 2, 22}, Surface::Asphalt);
			}
		}
		AddLine(pram, {52, -20, 98}, {52, 20, 98}, 1.6, Surface::Asphalt);
		DressAs(pramFrom, PropKind::Pram, pram, PropPaint::Navy);
	}

	/** The way down. The lift stopped with its doors half open. */
	void FurnishLanding(const Frame& g)
	{
		AddDoorLeaf(Place(g, {866, 533, 0}, -Pi * 0.5 - 0.12), 118);
		const Frame lift = OnWall(g, {620, 406, 0}, {0, 1, 0});
		Add(lift, {-62, 0, 0}, {-50, 9, 212}, Surface::Steel);
		Add(lift, {50, 0, 0}, {62, 9, 212}, Surface::Steel);
		Add(lift, {-62, 0, 212}, {62, 9, 226}, Surface::Steel);
		Add(lift, {-50, 0, 0}, {50, 1, 212}, Surface::Asphalt);
		Add(lift, {-6, 1, 0}, {9, 1.6, 209}, Surface::WarmLight);
		Add(lift, {-50, 1, 1}, {-6, 4, 211}, Surface::DarkConcrete);
		Add(lift, {9, 1, 1}, {50, 4, 211}, Surface::DarkConcrete);
		Add(lift, {74, 0, 96}, {84, 2, 120}, Surface::Steel);
		Add(lift, {77, 2, 110}, {81, 2.8, 114}, Surface::Ember);
		AddWallLamp(OnWall(g, {870, 860, 0}, {-1, 0, 0}), true);

		// A bag and a plant that were run over.
		const Frame bag = Place(g, {760, 470, 0}, 0.4);
		Add(bag, {-26, -13, 0}, {26, 13, 26}, Surface::Fabric);
		AddLine(bag, {-22, 0, 27}, {20, 4, 35}, 1.4, Surface::Asphalt);
		DressAs(Blocks.size() - 2, PropKind::Bag, bag, PropPaint::Mustard);
		Add(Place(g, {716, 496, 0}, 1.0), {-14, -10, 0}, {14, 10, 3}, Surface::White);
		AddPlant(OnBack(Place(g, {790, 800, 17}, 0.5)), 80);
		Add(Place(g, {770, 790, 0}, 0.5), {-24, -20, 0}, {20, 22, 2.5}, Surface::Asphalt);
		AddShoe(Place(g, {700, 690, 0}, 2.0), Surface::Asphalt);
		AddFire(g.ToWorld({930, 1040, 0}), 55);
		Add(g, {560, 586, 328}, {700, 614, 334}, Surface::Light);
	}

	/** The ways into Birch. Those into Alder lead through its long side wing, which is only built with the shells. */
	static void OpenPassages(Region where, std::vector<Storey>& plan)
	{
		for (const Passage& p : Passages)
		{
			for (int j = 0; j < Tiles && p.Tower == where && where == Region::Birch; ++j)
			{
				if (!IsOpened(p, j))
				{
					continue;
				}
				Storey& s = plan[static_cast<size_t>(p.TowerStorey)];
				s.Outer[West][j] = Facade::Open;
				s.Slab[0][j] = s.Slab[1][j] = true;
				s.WallEast[0][j] = false;
				for (int up = 0; up < 2; ++up)
				{
					Storey& home = plan[static_cast<size_t>(p.TowerStorey + up)];
					home.Home[0][j] = home.Home[1][j] = false;
				}
			}
		}
	}

	void EmitStorey(const Frame& f, const Storey& s, int k, Region where)
	{
		const bool upright = where != Region::Wreck;
		const double z = k * StoreyHeight;
		const double ceiling = z + StoreyHeight - SlabThickness;
		for (int i = 0; i < Tiles; ++i)
		{
			for (int j = 0; j < Tiles; ++j)
			{
				const double x0 = TileStart(i), y0 = TileStart(j);
				if (!s.Slab[i][j] && IsDeadEnd(where, k) && Stands(where, k, i, j) && !(upright && IsStair(i, j)))
				{
					// Otherwise a jump through a hole would skip a part of the way.
					Add(f, {x0, y0, z - SlabThickness}, {x0 + Tile, y0 + Tile, z}, Surface::Rubble);
				}
				if (s.Slab[i][j])
				{
					Add(f, {x0, y0, z - SlabThickness}, {x0 + Tile, y0 + Tile, z}, Surface::Concrete);
					AddNode(f.ToWorld({x0 + Tile * 0.5, y0 + Tile * 0.5, z}), where, k);
					if (s.Home[i][j])
					{
						if (where == Region::Alder && k == PartyStorey && i >= 3 && j < 3)
						{
							EmitParty(f, i, j, z);
						}
						else
						{
							EmitHome(f, s, i, j, z);
						}
					}
					else if (upright)
					{
						EmitProps(f, i, j, z);
						if (k > 0 && Rng.Chance(where == Region::Birch ? 0.05 : 0.025))
						{
							AddFire(f.ToWorld({x0 + 80, y0 + 80, z}), Rng.Range(45, 75));
						}
					}
				}
				if (s.Home[i][j])
				{
					if (Rng.Chance(0.45))
					{
						Add(f, {x0 + 180, y0 + 180, ceiling - 14}, {x0 + 220, y0 + 220, ceiling - 1}, Surface::WarmLight);
					}
				}
				else if (Rng.Chance(upright ? 0.08 : 0.05) && Stands(where, k, i, j))
				{
					// Emergency lighting that still has power. From afar these are the lit windows.
					const double lx = x0 + Tile * 0.5, ly = y0 + Tile * 0.5;
					Add(f, {lx - 70, ly - 14, ceiling - 7}, {lx + 70, ly + 14, ceiling - 1}, Surface::Light);
				}
				EmitWall(f, x0 + Tile, y0, z, ceiling, true, PartitionAt(s.WallEast[i][j], i, j, i + 1, j, upright));
				EmitWall(f, x0, y0 + Tile, z, ceiling, false, PartitionAt(s.WallSouth[i][j], i, j, i, j + 1, upright));
			}
		}
		EmitColumns(f, z, ceiling, where, k);
		for (int side = 0; side < 4; ++side)
		{
			for (int n = 0; n < Tiles; ++n)
			{
				const int i = OuterI(side, n), j = OuterJ(side, n);
				if (Stands(where, k, i, j))
				{
					const bool wing = Stands(where, k, i + StepI(side), j + StepJ(side));
					EmitFacade(f, static_cast<Side>(side), i, j, z, !wing ? s.Outer[side][n] : IsWingOpen(where, k) ? Facade::Open : Facade::Solid, where, k, s.Home[i][j]);
				}
			}
		}
		for (int stair = 0; stair < 2 && upright; ++stair)
		{
			if (!HasStairs(where, k, stair))
			{
				continue;
			}
			if (where == Region::Birch && IsDeadEnd(where, k + 1))
			{
				const Random before = Rng;
				EmitBurntStairs(f, stair, z);
				if (k != BurningStorey)
				{
					Rng = before; // added later, and the places that follow were laid out by hand for this city
				}
				continue;
			}
			EmitStairs(f, stair, z, where, k);
		}
		if (s.RampTile >= 0)
		{
			const double x0 = TileStart(s.RampTile), run = Tile * 2.0;
			const double angle = std::atan2(StoreyHeight, run), length = std::hypot(run, StoreyHeight);
			Frame ramp;
			ramp.X = f.X * std::cos(angle) + f.Z * std::sin(angle);
			ramp.Y = f.Y;
			ramp.Z = f.Z * std::cos(angle) - f.X * std::sin(angle);
			ramp.Origin = f.ToWorld({x0, TileCentre(5), z});
			AddSlab(ramp, length, Tile * 0.5 - 30.0, Surface::DarkConcrete);
			AddNode(f.ToWorld({x0 + 40, TileCentre(5), z + 18}), where, k);
			AddNode(f.ToWorld({x0 + run * 0.5, TileCentre(5), z + StoreyHeight * 0.5}), where, k);
			AddNode(f.ToWorld({x0 + run - 40, TileCentre(5), z + StoreyHeight - 18}), where, k);
		}
	}

	/** The outer tile number n of the core on a side, and the step that leads out there. */
	static constexpr int OuterI(int side, int n) { return side == West ? 0 : side == East ? Tiles - 1 : n; }
	static constexpr int OuterJ(int side, int n) { return side == North ? 0 : side == South ? Tiles - 1 : n; }
	static constexpr int StepI(int side) { return side == West ? -1 : side == East ? 1 : 0; }
	static constexpr int StepJ(int side) { return side == North ? -1 : side == South ? 1 : 0; }

	/** Whether a flight leads up from this storey. Both its well and the tile in front of it have to go on above. */
	static bool HasStairs(Region where, int k, int stair)
	{
		const int i = StairI[stair], j = StairJ[stair], front = StairFront[stair];
		return Stands(where, k, i, j) && Stands(where, k, front, j) && Stands(where, k + 1, i, j) && Stands(where, k + 1, front, j);
	}

	enum class Wall { None, Door, Full };

	/** Stairwells are closed on three sides and open towards their front tile. */
	static Wall PartitionAt(bool wanted, int i, int j, int i2, int j2, bool stairwells)
	{
		for (int stair = 0; stair < 2 && stairwells; ++stair)
		{
			const bool first = i == StairI[stair] && j == StairJ[stair];
			const bool second = i2 == StairI[stair] && j2 == StairJ[stair];
			if (first || second)
			{
				const int oi = first ? i2 : i, oj = first ? j2 : j;
				return oi == StairFront[stair] && oj == StairJ[stair] ? Wall::None : Wall::Full;
			}
		}
		return wanted ? Wall::Door : Wall::None;
	}

	/** A partition starting at (x, y), running along y when alongY is set and along x otherwise. */
	void EmitWall(const Frame& f, double x, double y, double z, double top, bool alongY, Wall wall)
	{
		if (wall == Wall::None)
		{
			return;
		}
		const double t = 6.0;
		const auto piece = [&](double a, double b, double lo, double hi, Surface s)
		{
			if (alongY)
			{
				Add(f, {x - t, y + a, lo}, {x + t, y + b, hi}, s);
			}
			else
			{
				Add(f, {x + a, y - t, lo}, {x + b, y + t, hi}, s);
			}
		};
		if (wall == Wall::Full)
		{
			piece(0, Tile, z > 1 ? z - SlabThickness : z, top, Surface::DarkConcrete); // where the next slab is gone one would look through
			return;
		}
		piece(0, 135, z, top, Surface::Drywall);
		piece(265, Tile, z, top, Surface::Drywall);
		piece(135, 265, z + 215, top, Surface::Drywall);
	}

	void EmitColumns(const Frame& f, double z, double top, Region where, int k)
	{
		const double edge = HalfWidth - 25.0;
		for (int a = 0; a <= 3; ++a)
		{
			for (int b = 0; b <= 3; ++b)
			{
				bool held = false;
				for (int n = 0; n < 4; ++n)
				{
					const int i = a * 2 - n % 2, j = b * 2 - n / 2;
					held = held || (i >= 0 && i < Tiles && j >= 0 && j < Tiles && Stands(where, k, i, j));
				}
				if (!held)
				{
					continue;
				}
				const double x = Clamp(-HalfWidth + a * 800.0, -edge, edge), y = Clamp(-HalfWidth + b * 800.0, -edge, edge);
				Add(f, {x - 25, y - 25, z}, {x + 25, y + 25, top}, Surface::Concrete);
			}
		}
	}

	void EmitFacade(const Frame& f, Side side, int i, int j, double z, Facade kind, Region where, int k, bool home)
	{
		const auto piece = [&](double lo, double hi, double thickness, Surface s)
		{
			const double x0 = TileStart(i), y0 = TileStart(j), x1 = x0 + Tile, y1 = y0 + Tile;
			switch (side)
			{
			case West: Add(f, {x0, y0, z + lo}, {x0 + thickness, y1, z + hi}, s); break;
			case East: Add(f, {x1 - thickness, y0, z + lo}, {x1, y1, z + hi}, s); break;
			case North: Add(f, {x0, y0, z + lo}, {x1, y0 + thickness, z + hi}, s); break;
			case South: Add(f, {x0, y1 - thickness, z + lo}, {x1, y1, z + hi}, s); break;
			}
		};
		// Upright pieces between two heights, measured from the left as seen from outside.
		const WallPlan plan = WallPlanOf(LookOf(where), k);
		const Frame wall = WallFrame(f, side, i, j, z);
		const auto upright = [&](double from, double to, double front, double thickness, Surface s)
		{
			if (to - from > 1.0)
			{
				Add(wall, {from, -front - thickness, plan.Sill}, {to, -front, plan.Head}, s);
			}
		};
		const double top = StoreyHeight - SlabThickness;
		WallTile::State state = WallTile::State::Whole;
		switch (kind)
		{
		case Facade::Window:
		{
			const Hurt hurt = HurtOf(k);
			const double left = std::max(0.9 - hurt.Torn - hurt.Stump, 0.01); // neither gone nor blind
			const bool glazed = home || Rng.Chance(where == Region::Alder ? 0.85 : where == Region::Wreck ? 1.0 - hurt.Open / left : 0.6);
			state = glazed ? WallTile::State::Whole : WallTile::State::Open;
			piece(0, plan.Sill, WallThickness, Surface::Concrete);
			if (plan.Head < top)
			{
				piece(plan.Head, top, WallThickness, Surface::Concrete);
			}
			double from = 0.0;
			for (int n = 0; n <= plan.PierCount; ++n)
			{
				const WallPlan::Pier pier = n < plan.PierCount ? plan.Piers[static_cast<size_t>(n)] : WallPlan::Pier{Tile, Tile};
				if (glazed)
				{
					upright(from, pier.From, plan.PierCount == 0 ? 0.0 : plan.Pane, 2.0, Surface::Glass);
				}
				upright(pier.From, pier.To, 0.0, WallThickness, Surface::Concrete);
				from = pier.To;
			}
			break;
		}
		case Facade::Solid:
			state = WallTile::State::Blind;
			piece(0, top, WallThickness, Surface::Concrete);
			break;
		case Facade::Missing:
			state = WallTile::State::Torn;
			if (Rng.Chance(where == Region::Wreck ? HurtOf(k).Stump / (HurtOf(k).Torn + HurtOf(k).Stump) : 0.6))
			{
				state = WallTile::State::Stump;
				piece(0, 20.0 + 55.0 * Luck(wall.Origin, 3), WallThickness, Surface::Rubble); // as high as the model on it, which knows this from Seed
			}
			break;
		case Facade::Open:
			state = WallTile::State::Torn;
			if (k == 0 && where == Region::Alder && !IsLobbyDoor(i, j, side))
			{
				state = WallTile::State::Shut; // BuildLobby lets a shutter down behind it
			}
			else if (k == 0 || k == BirchStoreys)
			{
				state = WallTile::State::Door;
				for (int n = 0; n < plan.PierCount; ++n)
				{
					const WallPlan::Pier& pier = plan.Piers[static_cast<size_t>(n)];
					if (pier.To <= DoorWay::From || pier.From >= DoorWay::To)
					{
						upright(pier.From, pier.To, 0.0, WallThickness, Surface::Concrete);
					}
				}
			}
			break;
		}
		if (Stage != Moment::Before && !Stands(where, k, i + StepI(side), j + StepJ(side)))
		{
			NoteWall(wall, side, i, j, k, where, state, home);
		}
	}

	static constexpr TowerLook LookOf(Region where) { return where == Region::Alder ? TowerLook::Alder : where == Region::Birch ? TowerLook::Birch : TowerLook::Cedar; }

	/** A tile of an outer wall as seen from outside: its lower left corner on the outer plane, x along the wall, y out. */
	static Frame WallFrame(const Frame& f, int side, int i, int j, double z)
	{
		const Vec3 out = f.X * StepI(side) + f.Y * StepJ(side), along = Cross(out, f.Z);
		const Vec3 middle = f.ToWorld({TileCentre(i) + StepI(side) * Tile * 0.5, TileCentre(j) + StepJ(side) * Tile * 0.5, z});
		return {middle - along * (Tile * 0.5), along, out, f.Z};
	}

	/** Writes a tile of an outer wall down for the models that go in front of it. */
	void NoteWall(const Frame& at, int side, int i, int j, int k, Region where, WallTile::State state, bool home)
	{
		WallTile tile;
		tile.At = at;
		tile.Look = LookOf(where);
		tile.Is = state;
		if (k == 0 && where == Region::Alder && state == WallTile::State::Whole && IsLobbyDoor(i + 1, j, side))
		{
			tile.Is = WallTile::State::Shut; // beside the one that opens
		}
		const int di = StepI(side), dj = StepJ(side);
		const auto end = [&](int way)
		{
			const int ni = i + dj * way, nj = j - di * way; // the next tile along the wall
			return !Stands(where, k, ni, nj) ? WallTile::End::Corner : Stands(where, k, ni + di, nj + dj) ? WallTile::End::Nook : WallTile::End::GoesOn;
		};
		tile.Left = end(-1);
		tile.Right = end(1);
		tile.Storey = k;
		tile.Last = !Stands(where, k + 1, i, j);
		tile.Home = home;
		tile.Shaken = where == Region::Wreck ? k <= WreckStump || (k >= WreckBreak - 2 && k <= WreckHead) : where == Region::Birch ? side == West && k >= ServerStorey - 1 && k <= RestaurantStorey + 1
			: side == South && j == 9 && k >= 11;
		tile.Seed = Luck(at.Origin, 3);
		Walls.push_back(tile);
	}

	/** The roofs and terraces of a tower, bay by bay. */
	void NoteDecks(const Frame& f, Region where, int storeys)
	{
		for (int k = 0; k < storeys; ++k)
		{
			for (int i = -4; i < Tiles; i += 2)
			{
				for (int j = 0; j < 10; j += 2)
				{
					if (!Stands(where, k, i, j) || Stands(where, k + 1, i, j))
					{
						continue;
					}
					DeckTile deck;
					deck.At = Place(f, {TileStart(i + 1), TileStart(j + 1), (k + 1) * StoreyHeight});
					deck.Look = LookOf(where);
					deck.Top = k == storeys - 1;
					deck.Edge = {!Stands(where, k, i + 2, j), !Stands(where, k, i, j + 2), !Stands(where, k, i - 2, j), !Stands(where, k, i, j - 2)};
					deck.Shaken = where == Region::Wreck;
					deck.Seed = Luck(deck.At.Origin, 4);
					Decks.push_back(deck);
				}
			}
		}
	}

	/** Two flights of ten steps with a landing between them, 18 by 28 centimetres a step. */
	void EmitStairs(const Frame& f, int stair, double z, Region where, int k)
	{
		const double x0 = TileStart(StairI[stair]), y0 = TileStart(StairJ[stair]);
		const bool eastward = StairFront[stair] < StairI[stair];
		const auto box = [&](double a, double b, double ya, double yb, double lo, double hi)
		{
			const double xa = eastward ? x0 + a : x0 + Tile - b, xb = eastward ? x0 + b : x0 + Tile - a;
			Add(f, {xa, y0 + ya, z + lo}, {xb, y0 + yb, z + hi}, Surface::Concrete);
		};
		for (int step = 0; step < 10; ++step)
		{
			const double rise = (step + 1) * 18.0;
			box(step * 28.0, (step + 1) * 28.0, 8, 196, rise - 36, rise);
			box((9 - step) * 28.0, (10 - step) * 28.0, 204, 392, 180 + rise - 36, 180 + rise);
		}
		box(280, 394, 8, 392, 160, 180);
		const auto node = [&](double a, double y, double height, int storey)
		{
			AddNode(f.ToWorld({eastward ? x0 + a : x0 + Tile - a, y0 + y, z + height}), where, storey);
		};
		node(-45, 102, 0, k);
		node(337, 102, 180, k);
		node(337, 298, 180, k);
		node(-45, 298, StoreyHeight, k + 1);
	}

	/** The flights fell down the shaft, and what is left of the next landing burns. */
	void EmitBurntStairs(const Frame& f, int stair, double z, bool floorBelow = true)
	{
		const double x0 = TileStart(StairI[stair]), y0 = TileStart(StairJ[stair]);
		const double up = z + StoreyHeight;
		Add(f, {x0, y0, up - SlabThickness}, {x0 + Tile, y0 + Tile, up}, Surface::Rubble);
		const size_t heap = Blocks.size();
		Add(f, {x0 + 40, y0 + 30, z + 10}, {x0 + Tile - 60, y0 + 196, z + 95}, Surface::Rubble);
		// Under the upper flight, where nobody has to walk.
		AddFire(f.ToWorld({x0 + Tile * 0.5, y0 + 300, up}), 55);
		AddFire(f.ToWorld({x0 + Tile * 0.5, y0 + 110, z + 95}), 60);
		if (!floorBelow)
		{
			// The flight up to here still stands and the shaft is open: the heap would hang in the air.
			const auto first = Blocks.begin() + static_cast<std::ptrdiff_t>(heap);
			Blocks.erase(first, first + 1);
			Blocks.resize(Blocks.size() - 3);
		}
	}

	/** Furniture and barricades. They stay off the centre lines, which are the walking routes. */
	void EmitProps(const Frame& f, int i, int j, double z)
	{
		const bool front = (i == StairFront[0] && j == StairJ[0]) || (i == StairFront[1] && j == StairJ[1]);
		if (front || !Rng.Chance(0.4))
		{
			return;
		}
		const double cx = TileCentre(i) + (Rng.Chance(0.5) ? 120.0 : -120.0);
		const double cy = TileCentre(j) + (Rng.Chance(0.5) ? 120.0 : -120.0);
		const double kind = Rng.Unit();
		if (kind < 0.45)
		{
			Add(f, {cx - 60, cy - 35, z + 70}, {cx + 60, cy + 35, z + 75}, Surface::Wood);
			Add(f, {cx - 58, cy - 33, z}, {cx - 54, cy + 33, z + 70}, Surface::Wood);
			Add(f, {cx + 54, cy - 33, z}, {cx + 58, cy + 33, z + 70}, Surface::Wood);
			const bool drawers = Luck({cx, cy, z}) < 0.6;
			const Frame desk = Place(f, {cx, cy, z}, Luck({cx, cy, z}, 1) < 0.5 ? 0.0 : Pi);
			if (drawers)
			{
				Add(desk, {26, -30, 4}, {54, 32, 70}, Surface::White);
			}
			const int set = Dress(Blocks.size() - (drawers ? 4 : 3));
			if (drawers)
			{
				Show(set, PropKind::Desk, desk, PropPaint::White, {0.86, 1, 1});
			}
			else
			{
				Show(set, PropKind::Table, Place(f, {cx, cy, z}), PropPaint::Wood, {1.2, 0.7, 1});
			}
		}
		else if (kind < 0.7)
		{
			const bool fit = Luck({cx, cy, z}) < 0.25; // filing cabinets, or somebody who trained at home
			const Frame at = Place(f, {cx, cy, z}, cy > TileCentre(j) ? 0.0 : Pi);
			const size_t from = Blocks.size();
			if (fit)
			{
				AddGymMachine(at);
			}
			else
			{
				Add(f, {cx - 45, cy - 25, z}, {cx + 45, cy + 25, z + 135}, Surface::Steel);
			}
			DressAs(from, fit ? PropKind::GymMachine : PropKind::Filing, at, PropPaint::Steel);
		}
		else
		{
			Add(f, {cx - 65, cy - 14, z}, {cx + 65, cy + 14, z + 110}, Surface::Rubble); // chest-high cover
			DressAs(Blocks.size() - 1, PropKind::BrokenWall, Place(f, {cx, cy, z}), PropPaint::Rubble);
		}
	}

	/** A car burns by itself: what lies about under other fires would stick out over the edge of its roof. */
	void AddFire(const Vec3& at, double size, bool onCar = false)
	{
		Fires.push_back({at, size});
		const Frame world;
		for (int n = 0; n < 3; ++n)
		{
			const Vec3 c = at + Vec3{Rng.Range(-0.5, 0.5) * size, Rng.Range(-0.5, 0.5) * size, 0};
			const double r = Rng.Range(0.15, 0.4) * size, up = Rng.Range(4, 14);
			if (onCar)
			{
				continue;
			}
			Add(world, c - Vec3{r, r, 0}, c + Vec3{r, r, up}, n == 0 ? Surface::Ember : Surface::DarkConcrete);
			if (n > 0)
			{
				ShowInside(Blocks.back(), PropKind::RockA, PropPaint::Asphalt, false);
			}
		}
	}

	/** A room as it was left minutes ago. Like the props it stays off the centre lines that lead somewhere. */
	void EmitHome(const Frame& f, const Storey& s, int i, int j, double z)
	{
		for (int side = 0; side < 4; ++side)
		{
			if (!IsOuter(static_cast<Side>(side), i, j) || s.Outer[side][side == West || side == East ? j : i] == Facade::Open)
			{
				continue;
			}
			// x leads into the room from the window, y along it.
			Frame room = f;
			const double c = HalfWidth - WallThickness;
			room.X = side == West ? f.X : side == East ? f.X * -1.0 : side == North ? f.Y : f.Y * -1.0;
			room.Y = Cross(f.Z, room.X);
			room.Origin = f.ToWorld({side == West ? -c : side == East ? c : TileCentre(i), side == North ? -c : side == South ? c : TileCentre(j), z});
			EmitWindowSide(room);
			return;
		}
		const bool front = (i == StairFront[0] && j == StairJ[0]) || (i == StairFront[1] && j == StairJ[1]);
		if (front)
		{
			return;
		}
		Frame corner = f;
		const double sx = Rng.Chance(0.5) ? 1.0 : -1.0, sy = Rng.Chance(0.5) ? 1.0 : -1.0;
		corner.Origin = f.ToWorld({TileCentre(i) + sx * 115.0, TileCentre(j) + sy * 115.0, z});
		if (Rng.Chance(0.5))
		{
			// A desk with the screen still on, and the chair pushed back.
			const size_t from = Blocks.size();
			Add(corner, {-65, -35, 70}, {65, 35, 74}, Surface::Wood);
			Add(corner, {-63, -33, 0}, {-58, 33, 70}, Surface::Wood);
			Add(corner, {58, -33, 0}, {63, 33, 70}, Surface::Wood);
			Add(corner, {28, -30, 4}, {58, 32, 70}, Surface::White);
			Add(corner, {-28, -14, 84}, {28, -11, 118}, Surface::Steel);
			Add(corner, {-26, -11, 86}, {26, -10, 116}, Surface::Light);
			Add(corner, {-4, -16, 74}, {4, -12, 84}, Surface::Steel);
			Add(corner, {40, 5, 74}, {48, 13, 84}, Surface::White);
			Add(corner, {-30, 45, 0}, {12, 70, 45}, Surface::Fabric);
			const int set = Dress(from);
			Show(set, PropKind::Desk, corner, PropPaint::White, {0.93, 1, 1});
			Show(set, PropKind::Computer, Place(corner, {3, 6.2, -1}));
			Show(set, PropKind::OfficeChair, Place(corner, {-9, 62, 0}, 0.4));
		}
		else
		{
			// A full bookcase and an armchair next to it.
			const size_t from = Blocks.size();
			Add(corner, {-65, -60, 0}, {65, -56, 190}, Surface::Wood);
			for (int shelf = 0; shelf < 4; ++shelf)
			{
				const double h = 10 + shelf * 48.0;
				Add(corner, {-65, -56, h}, {65, -30, h + 3}, Surface::Wood);
				Add(corner, {-60, -54, h + 3}, {Rng.Range(-20, 60), -34, h + Rng.Range(26, 34)}, shelf % 2 == 0 ? Surface::Fabric : Surface::White);
			}
			Add(corner, {-40, 0, 14}, {40, 72, 45}, Surface::Fabric);
			Add(corner, {-32, 42, 45}, {32, 66, 90}, Surface::Fabric);
			const int set = Dress(from);
			Show(set, PropKind::Bookcase, Place(corner, {0, -60, 0}));
			Show(set, PropKind::Armchair, corner, Cloth(corner.Origin));
		}
	}

	/** The party that was going on when it started: strings of lights, a cake, and everything dropped. */
	void EmitParty(const Frame& f, int i, int j, double z)
	{
		Frame tile = f;
		tile.Origin = f.ToWorld({TileCentre(i), TileCentre(j), z});
		for (int bulb = 0; bulb < 6; ++bulb)
		{
			const double x = -170 + bulb * 68.0, sag = 12.0 * std::fabs(bulb - 2.5);
			for (const double y : {-190.0, 10.0})
			{
				Add(tile, {x - 4, y - 4, 255 + sag}, {x + 4, y + 4, 263 + sag}, Surface::WarmLight);
			}
		}
		for (int cup = 0; cup < 3; ++cup)
		{
			const double x = (Rng.Chance(0.5) ? 1.0 : -1.0) * Rng.Range(60, 170), y = Rng.Range(-170, 170);
			Add(tile, {x - 4, y - 6, 0}, {x + 4, y + 6, 8}, cup == 0 ? Surface::Fabric : Surface::White);
		}
		const auto bottle = [&](double x, double y, double h)
		{
			Add(tile, {x - 4, y - 4, h}, {x + 4, y + 4, h + 26}, Surface::Glass);
		};
		switch ((i + j) % 3)
		{
		case 0: // the table with the cake, its candles still burning
			Add(tile, {-160, 65, 72}, {-55, 170, 76}, Surface::Wood);
			Add(tile, {-120, 105, 0}, {-95, 130, 72}, Surface::Wood);
			DressAs(Blocks.size() - 2, PropKind::PedestalTable, Place(tile, {-107.5, 117.5, 0}), PropPaint::Wood, {1.17, 1.17, 1.013});
			Add(tile, {-125, 100, 76}, {-90, 135, 90}, Surface::White);
			DressAs(Blocks.size() - 1, PropKind::Cake, Place(tile, {-107.5, 117.5, 76}));
			for (const double c : {-118.0, -108.0, -98.0})
			{
				Add(tile, {c - 1, 116, 90}, {c + 1, 118, 97}, Surface::White);
				Add(tile, {c - 1, 116, 97}, {c + 1, 118, 100}, Surface::WarmLight);
				DressAs(Blocks.size() - 2, PropKind::Candle, Place(tile, {c, 117, 89}), PropPaint::White, {0.6, 0.6, 0.46});
			}
			bottle(-145, 80, 76);
			bottle(-70, 155, 76);
			break;
		case 1: // presents, some of them already open
			Add(tile, {70, 70, 0}, {115, 110, 32}, Surface::Fabric);
			Add(tile, {90, 68, 32}, {96, 112, 34}, Surface::White);
			Add(tile, {120, 90, 0}, {160, 140, 45}, Surface::White);
			Add(tile, {137, 88, 45}, {143, 142, 47}, Surface::Fabric);
			Add(tile, {75, 120, 0}, {105, 150, 24}, Surface::White);
			{
				const int set = Dress(Blocks.size() - 5);
				Show(set, PropKind::Carton, Place(tile, {92.5, 90, 0}), PropPaint::CarRed, {0.45, 0.4, 0.33});
				Show(set, PropKind::Carton, Place(tile, {140, 115, 0}, Pi * 0.5), PropPaint::CarBlue, {0.5, 0.4, 0.46});
				Show(set, PropKind::Carton, Place(tile, {90, 135, 0}), PropPaint::Mustard, {0.3, 0.3, 0.24});
			}
			Add(tile, {-165, -160, 0}, {-125, -120, 110}, Surface::Steel); // loudspeaker
			break;
		default: // a sofa pushed out of place and a chair knocked over
			Add(tile, {-170, -165, 14}, {-60, -91, 45}, Surface::Fabric);
			Add(tile, {-170, -165, 45}, {-60, -140, 86}, Surface::Fabric);
			DressAs(Blocks.size() - 2, PropKind::Sofa, Place(tile, {-115, -165, 0}), PropPaint::Navy, {0.53, 0.88, 1.02});
			AddDiningChair(OnSide(Place(tile, {100, 104, 21}, 0.2)), PropPaint::Wood);
			bottle(150, 80, 0);
			break;
		}
	}

	void EmitWindowSide(const Frame& room)
	{
		const auto lamp = [&](double x, double y, double stand)
		{
			Add(room, {x - 2, y - 2, stand}, {x + 2, y + 2, stand + 22}, Surface::Steel);
			Add(room, {x - 14, y - 14, stand + 22}, {x + 14, y + 14, stand + 48}, Rng.Chance(0.7) ? Surface::WarmLight : Surface::White);
			const bool tall = stand > 100.0; // its pole was added before
			DressAs(Blocks.size() - (tall ? 3 : 2), tall ? PropKind::FloorLamp : PropKind::TableLamp, Place(room, {x, y, tall ? 0.0 : stand}), PaintOf(Blocks.back().Material), Vec3{1, 1, 1} * (tall ? 0.99 : 1.04));
		};
		switch (static_cast<int>(Rng.Unit() * 4.0))
		{
		case 0: // bedroom, with the covers thrown back
			Add(room, {8, -105, 0}, {128, -95, 96}, Surface::Wood);
			Add(room, {8, -95, 14}, {128, 100, 28}, Surface::Wood);
			Add(room, {10, -102, 28}, {126, 98, 48}, Surface::White);
			Add(room, {25, -98, 48}, {110, -62, 60}, Surface::White);
			Add(room, {8, 0, 48}, {118, 100, 56}, Surface::Fabric);
			DressAs(Blocks.size() - 5, PropKind::Bed, Place(room, {68, -105, 0}), Cloth(room.Origin), {0.68, 1.01, 1});
			Add(room, {8, 112, 0}, {46, 150, 52}, Surface::Wood);
			DressAs(Blocks.size() - 1, PropKind::NightTable, Place(room, {27, 131, 0}, Pi * 0.5), PropPaint::Wood, {0.95, 1, 1.04});
			lamp(27, 131, 52);
			break;
		case 1: // living room
			Add(room, {8, -105, 14}, {95, 85, 45}, Surface::Fabric);
			Add(room, {8, -105, 45}, {37, 85, 86}, Surface::Fabric);
			Add(room, {37, -105, 45}, {95, -94, 62}, Surface::Fabric);
			DressAs(Blocks.size() - 3, PropKind::Sofa, Place(room, {8, -10, 0}, -Pi * 0.5), Cloth(room.Origin), {0.88, 1.02, 1.02});
			Add(room, {112, -60, 34}, {150, 40, 38}, Surface::Wood);
			Add(room, {118, -55, 0}, {144, -50, 34}, Surface::Wood);
			Add(room, {118, 30, 0}, {144, 35, 34}, Surface::Wood);
			ShowTables(Dress(Blocks.size() - 3), room, {112, -60, 0}, {150, 40, 38});
			Add(room, {125, -20, 38}, {133, -12, 48}, Surface::White);
			Add(room, {120, 5, 38}, {141, 20, 40}, Surface::White);
			Add(room, {25, 118, 0}, {29, 122, 130}, Surface::Steel);
			lamp(27, 120, 110);
			break;
		case 2: // kitchen
			Add(room, {4, -150, 0}, {64, 85, 86}, Surface::White);
			Add(room, {4, -150, 86}, {66, 85, 91}, Surface::Wood);
			ShowUnits(Dress(Blocks.size() - 2), Place(room, {4, 85, 0}, -Pi * 0.5), 235, 62);
			Add(room, {4, 90, 0}, {68, 150, 182}, Surface::White);
			DressAs(Blocks.size() - 1, PropKind::Fridge, Place(room, {36, 120, 0}, -Pi * 0.5));
			Add(room, {18, -120, 91}, {46, -92, 108}, Surface::Steel);
			DressAs(Blocks.size() - 1, PropKind::Pot, Place(room, {32, -106, 90}));
			Add(room, {20, -30, 91}, {44, -6, 97}, Surface::White);
			DressAs(Blocks.size() - 1, PropKind::Sink, Place(room, {4, -18, 90}, -Pi * 0.5));
			Add(room, {30, 30, 91}, {38, 38, 118}, Surface::Glass);
			break;
		default: // dinner still on the table
			Add(room, {40, -85, 72}, {125, 85, 76}, Surface::Wood);
			Add(room, {44, -82, 0}, {121, -76, 72}, Surface::Wood);
			Add(room, {44, 76, 0}, {121, 82, 72}, Surface::Wood);
			ShowTables(Dress(Blocks.size() - 3), room, {40, -85, 0}, {125, 85, 76});
			for (const double y : {-50.0, 0.0, 50.0})
			{
				Add(room, {48, y - 12, 76}, {72, y + 12, 78}, Surface::White);
				DressAs(Blocks.size() - 1, PropKind::PlaceSetting, Place(room, {60, y, 76}, -Pi * 0.5));
				Add(room, {78, y + 14, 76}, {84, y + 20, 90}, Surface::Glass);
			}
			Add(room, {95, -14, 76}, {120, 14, 86}, Surface::White);
			DressAs(Blocks.size() - 1, PropKind::Pot, Place(room, {107, 0, 76}), PropPaint::White, {1, 1, 0.8});
			AddDiningChair(Place(room, {26, -51, 0}), PropPaint::Wood);
			AddDiningChair(Place(room, {24, 51, 0}, 0.2), PropPaint::Wood);
			Add(room, {4, 105, 0}, {44, 150, 80}, Surface::Wood);
			DressAs(Blocks.size() - 1, PropKind::NightTable, Place(room, {24, 127, 0}, Pi * 0.5), PropPaint::Wood, {1.1, 1.1, 1.6});
			lamp(24, 128, 80);
			break;
		}
	}

	/** Takes out what was laid out by hand where the L has its inner corner. */
	void CutCorners()
	{
		const auto outside = [this](const Vec3& world)
		{
			const Vec3 p = Alder.ToLocal(world);
			const int k = static_cast<int>(std::floor((p.z + SlabThickness) / StoreyHeight));
			const int i = static_cast<int>(std::floor((p.x + HalfWidth) / Tile)), j = static_cast<int>(std::floor((p.y + HalfWidth) / Tile));
			return k >= 0 && k < AlderStoreys && i >= 0 && i < Tiles && j >= 0 && j < Tiles && !Stands(Region::Alder, k, i, j);
		};
		Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), [&](const Block& b) { return b.Box.Origin.z > 400.0 && outside(b.Box.Origin); }), Blocks.end());
		Nodes.erase(std::remove_if(Nodes.begin(), Nodes.end(), [&](const NavNode& n) { return n.Where == Region::Alder && outside(n.Position); }), Nodes.end());
		Fires.erase(std::remove_if(Fires.begin(), Fires.end(), [&](const Fire& fire) { return fire.Position.z > 400.0 && outside(fire.Position); }), Fires.end());
	}

	/** Everything of the standing towers outside their cores, their roofs and terraces, and Birch's narrow top. */
	void BuildShells()
	{
		const Random before = Rng;
		Rng = Random(4211);
		for (const Region where : {Region::Alder, Region::Birch})
		{
			const Frame& f = FrameOf(where);
			const int storeys = where == Region::Birch ? BirchTop : AlderStoreys, inside = where == Region::Birch ? BirchStoreys : AlderStoreys;
			for (int k = 0; k < storeys; ++k)
			{
				const double z = k * StoreyHeight, top = z + StoreyHeight - SlabThickness;
				for (int i = -4; i < Tiles; ++i)
				{
					for (int j = 0; j < 10; ++j)
					{
						if (Stands(where, k, i, j))
						{
							EmitShellTile(f, where, k, i, j, i >= 0 && j < Tiles && k < inside);
						}
					}
				}
				for (int i = -4; i <= Tiles; i += 2)
				{
					for (int j = 0; j <= 10; j += 2)
					{
						if (i >= 0 && j <= Tiles && k < inside)
						{
							continue; // the core has its own
						}
						int wayX = 0, wayY = 0, held = 0;
						for (int n = 0; n < 4; ++n)
						{
							const int di = n % 2 - 1, dj = n / 2 - 1;
							if (Stands(where, k, i + di, j + dj))
							{
								++held;
								wayX += di * 2 + 1;
								wayY += dj * 2 + 1;
							}
						}
						if (held > 0)
						{
							const auto shifted = [held](double at, int way) { return at + (held == 4 || way == 0 ? 0.0 : way > 0 ? 25.0 : -25.0); };
							const double x = shifted(TileStart(i), wayX), y = shifted(TileStart(j), wayY);
							Add(f, {x - 25, y - 25, z}, {x + 25, y + 25, top}, Surface::Concrete);
						}
					}
				}
			}
		}
		// One flight ends in the shut top of Birch and opens onto the terrace, the other on the terrace itself.
		const double z = BirchStoreys * StoreyHeight;
		for (int stair = 0; stair < 2; ++stair)
		{
			const double x0 = TileStart(StairI[stair]), y0 = TileStart(StairJ[stair]), high = z + (stair == 0 ? StoreyHeight - SlabThickness : 110.0);
			const double back = stair == 0 ? x0 + Tile : x0;
			Add(Birch, {x0, y0 - 6, z}, {x0 + Tile, y0 + 6, high}, Surface::DarkConcrete);
			Add(Birch, {x0, y0 + Tile - 6, z}, {x0 + Tile, y0 + Tile + 6, high}, Surface::DarkConcrete);
			Add(Birch, {back - 6, y0, z}, {back + 6, y0 + Tile, high}, Surface::DarkConcrete);
		}
		NoteDecks(Alder, Region::Alder, AlderStoreys);
		NoteDecks(Birch, Region::Birch, BirchTop);
		NoteDecks(WreckTop, Region::Wreck, WreckStoreys);
		Rng = before;
	}

	void EmitShellTile(const Frame& f, Region where, int k, int i, int j, bool core)
	{
		const double z = k * StoreyHeight, x0 = TileStart(i), y0 = TileStart(j);
		const bool open = IsWingOpen(where, k);
		const auto slab = [&](double level, Surface s) { Add(f, {x0, y0, level - SlabThickness}, {x0 + Tile, y0 + Tile, level}, s); };
		const bool shaft = where == Region::Alder && k >= 9 && i == StairI[0] && j == StairJ[0]; // no stairs up there any more
		if ((!core || shaft) && !(where == Region::Birch && k == BirchStoreys && i == StairI[0] && j == StairJ[0]))
		{
			slab(z, Surface::Concrete);
			if (Rng.Chance(0.08))
			{
				Add(f, {x0 + 130, y0 + 186, z + StoreyHeight - SlabThickness - 7}, {x0 + 270, y0 + 214, z + StoreyHeight - SlabThickness - 1}, Surface::Light);
			}
		}
		if (!core && open)
		{
			AddNode(f.ToWorld({x0 + Tile * 0.5, y0 + Tile * 0.5, z}), where, k);
		}
		for (int side = 0; side < 4; ++side)
		{
			if (Stands(where, k, i + StepI(side), j + StepJ(side)) || (core && IsOuter(static_cast<Side>(side), i, j)))
			{
				continue;
			}
			const double roll = Rng.Unit();
			// Where the fallen tower lies against it nothing can be seen through, so nobody expects a way.
			const bool struck = where == Region::Alder && side == South && j == 9 && k >= 11 && k < 20;
			Facade kind = struck || roll < 0.08 ? Facade::Solid : roll < 0.1 && !open ? Facade::Missing : Facade::Window;
			for (const Passage& p : Passages)
			{
				if (p.Tower == where && where == Region::Alder && p.TowerStorey == k && side == South && j == 9 && IsOpened(p, i))
				{
					kind = Facade::Open;
				}
			}
			if ((where == Region::Birch && k == BirchStoreys && i == StairI[0] && j == StairJ[0] && side == West) || (where == Region::Alder && k == 0 && IsLobbyDoor(i, j, side)))
			{
				kind = Facade::Open;
			}
			EmitFacade(f, static_cast<Side>(side), i, j, z, kind, where, k, false);
		}
		if (Stands(where, k + 1, i, j))
		{
			return;
		}
		const double roof = z + StoreyHeight;
		const bool terrace = where == Region::Birch && k == BirchStoreys - 1;
		if (!(terrace && IsStair(i, j)))
		{
			slab(roof, Surface::Concrete);
			if (terrace)
			{
				AddNode(f.ToWorld({x0 + Tile * 0.5, y0 + Tile * 0.5, roof}), where, k + 1);
			}
		}
		for (int side = 0; side < 4; ++side)
		{
			if (!Stands(where, k, i + StepI(side), j + StepJ(side)))
			{
				const double x1 = x0 + Tile, y1 = y0 + Tile, t = RoofWallThickness;
				const Vec3 lo{side == East ? x1 - t : x0, side == South ? y1 - t : y0, roof}, hi{side == West ? x0 + t : x1, side == North ? y0 + t : y1, roof + RoofWallHeight};
				Add(f, lo, hi, Surface::Concrete);
			}
		}
	}

	/** The doors from the lobby to the court, beside the inner corner of the L. */
	static constexpr bool IsLobbyDoor(int i, int j, int side) { return i == 1 && j == 3 && side == South; }

	/** Whether a spot is in one of the two parts of the fallen tower. */
	bool InsideWreck(const Vec3& world, double margin) const
	{
		const auto within = [&](const Frame& part, int lowest, int end)
		{
			const Vec3 p = part.ToLocal(world);
			return std::fabs(p.x) < HalfWidth + margin && std::fabs(p.y) < HalfWidth + margin && p.z >= lowest * StoreyHeight && p.z < end * StoreyHeight;
		};
		return within(Wreck, WreckStump, WreckBreak) || within(WreckTop, WreckHead, WreckStoreys);
	}

	/**
	 * The way up the wreck. From odd storeys a hanging slab leads south to the next one, from even storeys
	 * another leads north on the other side, so every storey has to be crossed.
	 */
	static bool IsWreckRoute(int k, int i, int j)
	{
		const bool odd = k % 2 == 1;
		for (const Passage& p : Passages)
		{
			if (p.WreckStorey != k)
			{
				continue;
			}
			if (p.Tower == Region::Birch ? i == 5 && (odd ? j >= 2 : j == 5) : (j == 0 && i >= 1 && i <= std::max(p.Row, 2)) || (i == 2 && j <= 2))
			{
				return true;
			}
		}
		return odd ? (j == 2 && i >= 2) || (i == 2 && j <= 2) || (i == 1 && j == 0) : (j == 3 && (i == 1 || i == 2)) || (i == 2 && j >= 2) || (j == 5 && i >= 2 && i <= 4);
	}
	/** Where the slab of this storey broke loose to become the way up from the one below. */
	static bool IsWreckHole(int k, int i, int j)
	{
		if (k == WreckHead)
		{
			return i == 0 && j >= 3; // the way through the break
		}
		return k > WreckStump && (k % 2 == 1 ? i == 4 && (j == 3 || j == 4) : i == 1 && (j == 1 || j == 2));
	}

	void BuildWreck()
	{
		for (int k = WreckStump; k < WreckStoreys; ++k)
		{
			if (k == WreckBreak)
			{
				continue;
			}
			Storey s = PlanStorey(Region::Wreck, k, WreckStoreys);
			const bool broken = k == WreckBreak - 1; // half of it lies open under the sky
			for (int i = 0; i < Tiles; ++i)
			{
				for (int j = 0; j < Tiles; ++j)
				{
					const bool route = IsWreckRoute(k, i, j);
					const bool lies = (k == ColumnsStorey && i == 3 && j == 1) || (k == ShutRoomStorey && i == 2 && j == 3); // the rounds, and where one looks round
					s.Slab[i][j] = !IsWreckHole(k, i, j) && (route || broken || Rng.Chance(0.7) || lies);
					// Doorways are too low to pass at this angle, so nothing may stand across the way up.
					const auto open = [k, broken](int a, int b) { return broken || IsWreckRoute(k, a, b) || IsWreckHole(k + 1, a, b); };
					s.WallEast[i][j] = s.WallEast[i][j] && !open(i, j) && !open(i + 1, j);
					s.WallSouth[i][j] = s.WallSouth[i][j] && !open(i, j) && !open(i, j + 1);
				}
			}
			for (const Passage& p : Passages)
			{
				if (p.WreckStorey == k)
				{
					s.Outer[p.Tower == Region::Alder ? North : East][p.Row] = Facade::Open;
				}
			}
			EmitStorey(FrameOf(Region::Wreck, k), s, k, Region::Wreck);
			if (k + 1 < WreckStoreys && k + 1 != WreckBreak && !broken && !IsDeadEnd(Region::Wreck, k + 1))
			{
				EmitHangingSlab(k);
			}
		}
		BuildBreak();
		for (const Passage& p : Passages)
		{
			EmitPassage(p);
		}
		EmitTornEdges();
	}

	/** One room of 8 by 8 m that came to rest on its own. Its frame lies on the floor. What was pushed out of the break is torn to pieces. */
	void EmitLooseRoom(const Frame& f, bool floor, bool torn)
	{
		const double top = StoreyHeight - SlabThickness;
		LooseRooms.push_back({f, floor, torn});
		if (torn)
		{
			// The half towards the towers held together, the outer one hangs from it in strips.
			for (const double level : {0.0, StoreyHeight})
			{
				double y = -397.0;
				while (y < 380.0)
				{
					const double wide = std::min(Rng.Range(90, 210), 397.0 - y), kept = Rng.Range(-60, 190), hangs = Rng.Range(120, 330), angle = Rng.Range(0.7, 1.5);
					Add(f, {-397, y, level - SlabThickness}, {kept, y + wide, level}, Surface::DarkConcrete);
					if (Rng.Chance(0.7))
					{
						Frame strip;
						strip.Origin = f.ToWorld({kept - 4, y + wide * 0.5, level});
						strip.X = f.X * std::cos(angle) - f.Z * std::sin(angle);
						strip.Y = f.Y;
						strip.Z = Cross(strip.X, strip.Y);
						Add(strip, {0, -wide * 0.46, -SlabThickness}, {hangs, wide * 0.46, 0}, Surface::DarkConcrete);
					}
					for (int n = 0; n < 2; ++n)
					{
						const Vec3 from{kept - 20, y + wide * (0.3 + 0.4 * n), level - 12};
						AddLine(f, from, from + Vec3{Rng.Range(60, 160), Rng.Range(-30, 30), Rng.Range(-110, 10)}, 1.6, Surface::Steel);
					}
					y += wide;
				}
			}
			for (const double y : {-372.0, 372.0})
			{
				Add(f, {-397, y - 25, 0}, {-347, y + 25, top}, Surface::Concrete);
			}
			return;
		}
		if (floor)
		{
			Add(f, {-397, -397, -SlabThickness}, {397, 397, 0}, Surface::DarkConcrete);
		}
		Add(f, {-397, -397, top}, {397, 397, StoreyHeight}, Surface::DarkConcrete);
		for (int n = 0; n < 4; ++n)
		{
			const double x = n % 2 == 0 ? -372 : 372, y = n / 2 == 0 ? -372 : 372;
			Add(f, {x - 25, y - 25, 0}, {x + 25, y + 25, top}, Surface::Concrete);
		}
		for (int side = 0; side < 4; ++side)
		{
			for (int n = 0; n < 2; ++n)
			{
				if (Rng.Chance(0.35))
				{
					continue;
				}
				const double a = n * 397.0 - 397.0, b = a + 397.0, high = Rng.Range(40, 90), in = 372;
				const Vec3 lo = side == West ? Vec3{-397, a, 0} : side == East ? Vec3{in, a, 0} : side == North ? Vec3{a, -397, 0} : Vec3{a, in, 0};
				const Vec3 hi = side == West ? Vec3{-in, b, high} : side == East ? Vec3{397, b, high} : side == North ? Vec3{b, -in, high} : Vec3{b, 397, high};
				Add(f, lo, hi, Surface::Concrete);
			}
		}
	}

	/**
	 * Two thirds up the tower folded: the far side of storeys 12 and 13 was crushed, and what stood above slid back upright. One gets
	 * down from the upper part to the lower one over a slab that hangs from its lowest floor, under the open sky.
	 */
	void BuildBreak()
	{
		struct Lost { Vec3 At, X, Y; bool Floor; };
		static constexpr Lost Rooms[] = {
			// what still stands at the foot
			{{160, 903, -3}, {0, -1, 0}, {1, 0, 0}, false}, {{960, 103, -3}, {0, -1, 0}, {1, 0, 0}, false}, {{960, 903, -3}, {0, -1, 0}, {1, 0, 0}, false},
			{{431, 1087, 350}, {0.0311, -0.9995, 0}, {0.9995, 0.0311, 0}, true}, {{1256, 312, 351}, {0.0311, -0.9995, 0}, {0.9995, 0.0311, 0}, true}, {{1231, 1112, 351}, {0.0311, -0.9995, 0}, {0.9995, 0.0311, 0}, true},
			// what was pushed out of the break and hangs between the neighbours
			{{-2130, -1439, 3706}, {0.0001, -0.9547, -0.2977}, {0.9630, -0.0801, 0.2573}, true}, {{-2130, -2203, 3468}, {0.0001, -0.9546, -0.2978}, {0.9630, -0.0802, 0.2573}, true}, {{-1359, -2267, 3674}, {0.0001, -0.9546, -0.2978}, {0.9630, -0.0802, 0.2573}, true}};
		for (const Lost& room : Rooms)
		{
			Frame f;
			f.Origin = room.At;
			f.X = Normalized(room.X);
			f.Z = Normalized(Cross(f.X, room.Y));
			f.Y = Cross(f.Z, f.X);
			EmitLooseRoom(f, room.Floor, room.At.x < -1000);
		}

		// Storey 12: walls where it broke, and the slab above the rooms that held.
		constexpr int K = WreckBreak - 1;
		const double z = K * StoreyHeight;
		for (int i = 0; i < Tiles; ++i)
		{
			for (int j = 0; j < Tiles; ++j)
			{
				if (!Stands(Region::Wreck, K, i, j))
				{
					continue;
				}
				Add(Wreck, {TileStart(i), TileStart(j), z + StoreyHeight - SlabThickness}, {TileStart(i + 1), TileStart(j + 1), z + StoreyHeight}, Surface::Concrete);
				for (int side = 0; side < 4; ++side)
				{
					if (!IsOuter(static_cast<Side>(side), i, j) && !Stands(Region::Wreck, K, i + StepI(side), j + StepJ(side)))
					{
						const double roll = Rng.Unit();
						const Facade kind = IsWreckHole(K, i, j) ? Facade::Open : roll < 0.5 ? Facade::Solid : Facade::Missing;
						EmitFacade(Wreck, static_cast<Side>(side), i, j, z, kind, Region::Wreck, K, false);
					}
				}
			}
		}
		// Above the highest storey the roof still lies.
		for (int n = 0; n < Tiles * Tiles; ++n)
		{
			const double x = TileStart(n / Tiles), y = TileStart(n % Tiles), roof = WreckStoreys * StoreyHeight;
			Add(WreckTop, {x, y, roof - SlabThickness}, {x + Tile, y + Tile, roof}, Surface::Concrete);
		}

		const Vec3 from = WreckTop.ToWorld({TileCentre(0), 0, WreckHead * StoreyHeight}), to = Wreck.ToWorld({TileCentre(1), 680, z});
		AddSlope(from, to, 165, Surface::DarkConcrete);
		for (const double t : {0.04, 0.35, 0.65, 0.96})
		{
			AddNode(from + (to - from) * t, Region::Wreck, K);
		}
		AddNode(from - Normalized(to - from) * 60.0, Region::Wreck, WreckHead);
		AddNode(to + Normalized(to - from) * 60.0, Region::Wreck, K);

		// What the crushed storeys became.
		Random crushed(4212);
		for (int n = 0; n < 70; ++n)
		{
			const Vec3 at{crushed.Range(-1180, 380), crushed.Range(-380, 1180), z + crushed.Range(-5, 30)};
			if (Stands(Region::Wreck, K, static_cast<int>((at.x + HalfWidth) / Tile), static_cast<int>((at.y + HalfWidth) / Tile)) || (at.x > -1020 && at.x < 120 && at.y < 1000))
			{
				continue; // the ways across stay free
			}
			const double size = crushed.Range(25, 110);
			Add(Sloped(Wreck, at, crushed.Range(0, 2.0 * Pi), crushed.Range(-0.7, 0.7)), {-size, -size * 0.7, -size * 0.14}, {size, size * 0.7, size * 0.14}, n % 5 == 0 ? Surface::DarkConcrete : Surface::Rubble);
		}
	}

	/** A slab between two places, level across. The surface is where the feet are. */
	void AddSlope(const Vec3& from, const Vec3& to, double half, Surface s, bool crossing = false)
	{
		Frame slope;
		slope.Origin = from;
		slope.X = Normalized(to - from);
		slope.Y = Normalized(Cross({0, 0, 1}, slope.X));
		slope.Z = Cross(slope.X, slope.Y);
		AddSlab(slope, Length(to - from), half, s, crossing);
	}

	/** A loose piece of floor. `at` lies on its surface in the middle of one end, x along it. */
	void AddSlab(const Frame& at, double length, double half, Surface s, bool crossing = false)
	{
		const size_t made = Blocks.size();
		Add(at, {0, -half, -SlabThickness}, {length, half, 0}, s);
		Hide(made);
		Slabs.push_back({crossing, at.X.z >= 0.0 ? at : Frame{at.ToWorld({length, 0, 0}), at.X * -1.0, at.Y * -1.0, at.Z}, length, half});
	}

	/** A slope of debris from the wreck's floor onto the floor of the neighbour. */
	void EmitPassage(const Passage& p)
	{
		const bool alder = p.Tower == Region::Alder;
		const Frame& wreck = FrameOf(Region::Wreck, p.WreckStorey);
		const Frame& tower = FrameOf(p.Tower);
		const double z = p.WreckStorey * StoreyHeight, height = p.TowerStorey * StoreyHeight, face = alder ? TileStart(10) : -HalfWidth, way = alder ? -1.0 : 1.0;
		const auto edge = [&](double in) { return wreck.ToWorld(alder ? Vec3{TileCentre(p.Row), -HalfWidth + in, z} : Vec3{HalfWidth - in, TileCentre(p.Row), z}); };
		const Vec3 from = edge(0.0), at = tower.ToLocal(from);
		const double gap = (face - (alder ? at.y : at.x)) * way, run = std::max(gap + 25.0, std::fabs(from.z - height) / 0.62);
		const double end = (alder ? at.y : at.x) + way * run;
		const Vec3 to = tower.ToWorld(alder ? Vec3{p.At, end, height} : Vec3{end, p.At, height});
		AddSlope(from, to, 165, Surface::Rubble, true);
		AddNode(edge(20.0), Region::Wreck, p.WreckStorey);
		const int pieces = std::max(static_cast<int>(std::ceil(run / 450.0)), 2);
		for (int n = 1; n < pieces; ++n)
		{
			AddNode(from + (to - from) * (static_cast<double>(n) / pieces), Region::Wreck, p.WreckStorey);
		}
		AddNode(tower.ToWorld(alder ? Vec3{p.At, end + way * 25.0, height} : Vec3{end + way * 25.0, p.At, height}), p.Tower, p.TowerStorey);
		if (run > 600.0)
		{
			// A piece of floor as long as this only lies there because two girders came down with it.
			const Vec3 along = Normalized(to - from), across = Normalized(Cross({0, 0, 1}, along)), down{0, 0, -SlabThickness - 12.0};
			for (const double side : {-120.0, 120.0})
			{
				AddLine(Frame{}, from - along * 60.0 + across * side + down, to + along * 60.0 + across * side + down, 11, Surface::Steel);
			}
		}
	}

	void EmitHangingSlab(int k)
	{
		const bool south = k % 2 == 1;
		const double run = Tile * 2.0, angle = std::atan2(StoreyHeight, run), z = k * StoreyHeight;
		const double x0 = TileStart(south ? 1 : 4), y0 = south ? TileStart(1) : TileStart(5), way = south ? 1.0 : -1.0;
		Frame slab;
		const Frame& part = FrameOf(Region::Wreck, k);
		slab.Origin = part.ToWorld({x0 + Tile * 0.5, y0, z});
		slab.X = part.Y * (way * std::cos(angle)) + part.Z * std::sin(angle);
		slab.Y = part.X * -way;
		slab.Z = Cross(slab.X, slab.Y);
		AddSlab(slab, std::hypot(run, StoreyHeight), Tile * 0.5 - 30.0, Surface::DarkConcrete);
		for (const double t : {0.06, 0.5, 0.94})
		{
			AddNode(part.ToWorld({x0 + Tile * 0.5, y0 + way * run * t, z + StoreyHeight * t}), Region::Wreck, k);
		}
	}

	static bool Covers(const Block& b, const Vec3& p, double margin = 0.0)
	{
		const Vec3 q = b.Box.ToLocal(p);
		return std::fabs(q.x) <= b.Half.x + margin && std::fabs(q.y) <= b.Half.y + margin && std::fabs(q.z) <= b.Half.z + margin;
	}

	bool Solid(const Vec3& p, size_t before, double margin = 0.0) const
	{
		return std::any_of(Blocks.begin(), Blocks.begin() + static_cast<std::ptrdiff_t>(before), [&](const Block& b) { return b.When != Moment::Before && b.Material != Surface::Glass && Covers(b, p, margin); });
	}

	/** Whether a loose piece sticks in something that was there before it. */
	bool Held(size_t piece) const
	{
		const Block b = Blocks[piece];
		for (int n = 0; n < 125; ++n)
		{
			if (Solid(b.Box.ToWorld({(n % 5 - 2) * 0.5 * b.Half.x, (n / 5 % 5 - 2) * 0.5 * b.Half.y, (n / 25 - 2) * 0.5 * b.Half.z}), piece))
			{
				return true;
			}
		}
		return false;
	}

	/** Whether it reaches into the rooms of a tower that stands. */
	bool InTower(const Block& b) const
	{
		for (int n = 0; n <= 10; ++n)
		{
			if (TowerAt(b.Box.ToWorld({(n - 5) * 0.2 * b.Half.x, 0, 0})) != Region::Street)
			{
				return true;
			}
		}
		return false;
	}

	bool InBuilding(const Vec3& world) const { return TowerAt(world) != Region::Street || InsideWreck(world, 0.0); }

	/** Lamps without a ceiling, fires without a floor and furniture whose floor Cedar took with it. */
	void DropWhatHangs()
	{
		const size_t all = Blocks.size();
		std::vector<char> gone(all, 0);
		const auto lamp = [](const Block& b) { return b.Material == Surface::Light && std::fabs(b.Half.x - 70) < 0.1 && std::fabs(b.Half.y - 14) < 0.1 && std::fabs(b.Half.z - 3) < 0.1; };
		for (size_t i = 0; i < all; ++i)
		{
			gone[i] = lamp(Blocks[i]) && InBuilding(Blocks[i].Box.Origin) && !Solid(Blocks[i].Box.ToWorld({0, 0, 12}), all);
		}
		for (size_t f = Fires.size(); f-- > 0;)
		{
			const Vec3 at = Fires[f].Position;
			bool held = false;
			for (int n = 0; n < 5 && !held; ++n)
			{
				held = Solid(at + Vec3{(n == 1) - (n == 2) + 0.0, (n == 3) - (n == 4) + 0.0, 0.0} * (Fires[f].Size * 0.4) + Vec3{0, 0, -10}, all, 12.0);
			}
			if (held)
			{
				continue;
			}
			for (size_t i = 0; i < all; ++i)
			{
				const Block& b = Blocks[i];
				gone[i] |= (b.Material == Surface::Ember || b.Material == Surface::DarkConcrete) && b.Half.z < 7.1 && b.Half.x <= Fires[f].Size * 0.41 && b.Box.X.x > 0.999
					&& std::fabs(b.Box.Origin.z - b.Half.z - at.z) < 0.1 && std::fabs(b.Box.Origin.x - at.x) <= Fires[f].Size * 0.51 && std::fabs(b.Box.Origin.y - at.y) <= Fires[f].Size * 0.51;
			}
			Fires.erase(Fires.begin() + static_cast<std::ptrdiff_t>(f));
		}
		// Furniture stood on slabs that Cedar tore out.
		std::unordered_set<int> sets;
		for (size_t i = 0; i < all; ++i)
		{
			const Block& b = Blocks[i];
			const double foot = b.Box.Origin.z - b.Half.z;
			const Region where = TowerAt(b.Box.Origin);
			const Vec3 inside = FrameOf(where).ToLocal(b.Box.Origin);
			if (b.Box.Z.z < 0.999 || b.When != Moment::Always || where == Region::Street || std::fabs(inside.x) > HalfWidth - 30 || std::fabs(inside.y) > HalfWidth - 30 || foot < 300
				|| std::fabs(foot - std::round(foot / StoreyHeight) * StoreyHeight) > 1.5 || b.Half.x > 110 || b.Half.y > 110 || b.Half.z > 110 || b.Half.z < 2)
			{
				continue;
			}
			bool held = false;
			for (int n = 0; n < 9 && !held; ++n)
			{
				held = Solid(b.Box.ToWorld({(n % 3 - 1) * 0.95 * b.Half.x, (n / 3 - 1) * 0.95 * b.Half.y, -b.Half.z - 4}), all);
			}
			if (!held)
			{
				gone[i] = 1;
				if (b.Prop >= 0)
				{
					sets.insert(b.Prop);
				}
			}
		}
		// Whatever stood on that, one layer after the other.
		for (int layer = 0; layer < 3; ++layer)
		{
			for (size_t i = 0; i < all; ++i)
			{
				gone[i] |= Blocks[i].Prop >= 0 && sets.count(Blocks[i].Prop) > 0;
			}
		}
		size_t kept = 0;
		for (size_t i = 0; i < all; ++i)
		{
			if (!gone[i])
			{
				Blocks[kept++] = Blocks[i];
			}
		}
		Blocks.resize(kept);
	}

	/** Bent reinforcement and dangling concrete at the break, and pieces jammed in where the towers meet. */
	void EmitTornEdges()
	{
		const auto turned = [this](const Vec3& at)
		{
			Frame f;
			const double yaw = Rng.Range(0, 2.0 * Pi), pitch = Rng.Range(-1.2, 1.2);
			f.X = {std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)};
			f.Y = {-std::sin(yaw), std::cos(yaw), 0};
			f.Z = Cross(f.X, f.Y);
			f.Origin = at;
			return f;
		};
		for (int n = 0; n < 150; ++n)
		{
			// All around both rims of the break, and the lower one of all.
			const int rim = n % 3;
			const bool lengthwise = Rng.Chance(0.5);
			const double along = Rng.Range(-HalfWidth, HalfWidth), edge = Rng.Chance(0.5) ? HalfWidth : -HalfWidth;
			const double level = rim == 0 ? WreckStump * StoreyHeight : rim == 1 ? (WreckBreak - 1) * StoreyHeight : WreckHead * StoreyHeight;
			const Vec3 at = (rim == 2 ? WreckTop : Wreck).ToWorld({lengthwise ? along : edge, lengthwise ? edge : along, level - Rng.Range(-10, 60)});
			const Frame f = turned(at);
			const size_t made = Blocks.size();
			if (n % 4 != 0)
			{
				const double reach = Rng.Range(60, 190);
				Add(f, {-reach, -1.6, -1.6}, {reach, 1.6, 1.6}, Surface::Steel);
			}
			else
			{
				const double size = Rng.Range(30, 120);
				Add(f, {-size, -size * 0.8, -9}, {size, size * 0.8, 9}, Surface::Rubble);
			}
			if (InTower(Blocks.back()) || !Held(made))
			{
				Blocks.pop_back();
			}
		}
		// Pieces jammed in where it lies against the neighbours, away from the ways across.
		for (int n = 0; n < 90; ++n)
		{
			const bool alder = n % 2 == 0;
			const double along = alder ? Rng.Range(420, HalfWidth) : Rng.Range(-HalfWidth, -480), up = Rng.Range(15.0, 20.0) * StoreyHeight, off = Rng.Range(-20, 90);
			const Vec3 at = alder ? Alder.ToWorld({along, TileStart(10) + off, up}) : Birch.ToWorld({-HalfWidth - off, along, up});
			const double size = Rng.Range(25, 130);
			const size_t made = Blocks.size();
			Add(turned(at), {-size, -size * 0.7, -size * 0.12}, {size, size * 0.7, size * 0.12}, Surface::Rubble);
			if (!Held(made))
			{
				Blocks.pop_back();
			}
		}
	}

	/** Cedar as it looked from outside before the blast. Nobody gets in, so there is only a shell with lit windows. */
	void BuildStandingCedar()
	{
		Stage = Moment::Before;
		const Frame& cedar = Cedar;
		for (int k = 0; k <= WreckStoreys; ++k)
		{
			const double z = k * StoreyHeight;
			Add(cedar, {-HalfWidth, -HalfWidth, z - SlabThickness}, {HalfWidth, HalfWidth, z}, Surface::Concrete);
			if (k == WreckStoreys)
			{
				break;
			}
			Add(cedar, {-400, -400, z}, {400, 400, z + StoreyHeight - SlabThickness}, Surface::DarkConcrete);
			for (int side = 0; side < 4; ++side)
			{
				for (int n = 0; n < Tiles; ++n)
				{
					EmitFacade(cedar, static_cast<Side>(side), OuterI(side, n), OuterJ(side, n), z, Facade::Window, Region::Wreck, k, true);
					if (!Rng.Chance(0.4))
					{
						continue;
					}
					const double c = TileCentre(n), at = HalfWidth - 60;
					const double lo = z + 110, hi = z + 300;
					const auto pane = Rng.Chance(0.8) ? Surface::WarmLight : Surface::Light;
					switch (static_cast<Side>(side))
					{
					case West: Add(cedar, {-at, c - 90, lo}, {-at + 4, c + 90, hi}, pane); break;
					case East: Add(cedar, {at - 4, c - 90, lo}, {at, c + 90, hi}, pane); break;
					case North: Add(cedar, {c - 90, -at, lo}, {c + 90, -at + 4, hi}, pane); break;
					case South: Add(cedar, {c - 90, at - 4, lo}, {c + 90, at, hi}, pane); break;
					}
				}
			}
		}
		Stage = Moment::Always;
	}

	void SetPlaces()
	{
		const auto alder = [this](double i, double j) { return Alder.ToWorld({TileStart(0) + i * Tile, TileStart(0) + j * Tile, PartyStorey * StoreyHeight}); };
		Places.Party = Alder;
		Places.Top = Birch;
		Places.PartyStart = alder(3.5, 0.5);
		Places.PartyCentre = alder(4.5, 1.5);
		Places.Cake = alder(4.5 - 107 / Tile, 2.5 + 117 / Tile);
		Places.Doorway = alder(4.5, 3.0);
		Places.PhoneCall = alder(4.85, 3.5);
		Places.NeighbourLamp = Cedar.ToWorld({TileCentre(4), -HalfWidth + 40, PartyStorey * StoreyHeight + 130});
		Places.CedarPivot = Cedar.ToWorld({HalfWidth, -HalfWidth, 0});
	}

	/** A frame standing at a spot of another one, turned by yaw around the vertical. */
	static Frame Place(const Frame& f, const Vec3& at, double yaw = 0.0)
	{
		Frame p;
		p.Origin = f.ToWorld(at);
		p.X = f.X * std::cos(yaw) + f.Y * std::sin(yaw);
		p.Y = f.Y * std::cos(yaw) - f.X * std::sin(yaw);
		p.Z = f.Z;
		return p;
	}
	/** Tipped over sideways: what pointed up now points along -y. */
	static Frame OnSide(const Frame& f) { return {f.Origin, f.X, f.Z, f.Y * -1.0}; }
	/** Tipped over backwards: what pointed up now points along -x. */
	static Frame OnBack(const Frame& f) { return {f.Origin, f.Z, f.Y, f.X * -1.0}; }
	/** Upside down: the top of a table lies at the height of its legs. */
	static Frame TopDown(const Frame& f) { return {f.Origin, f.X, f.Y * -1.0, f.Z * -1.0}; }
	/** A wall seen from in front: x to the right, y out of the wall, z up. */
	static Frame OnWall(const Frame& f, const Vec3& at, const Vec3& out)
	{
		const Vec3 y = f.X * out.x + f.Y * out.y;
		return {f.ToWorld(at), Cross(y, f.Z), y, f.Z};
	}

	/** The middle of a tile on a storey, or a spot off it. */
	static Vec3 Spot(int i, int j, int k, double dx = 0.0, double dy = 0.0)
	{
		return {TileCentre(i) + dx, TileCentre(j) + dy, k * StoreyHeight};
	}

	/** A wire, pole or beam from one point to another, both in the frame. */
	void AddLine(const Frame& f, const Vec3& from, const Vec3& to, double half, Surface s)
	{
		const Vec3 a = f.ToWorld(from), b = f.ToWorld(to);
		Frame line;
		line.Origin = a;
		line.X = Normalized(b - a);
		line.Y = Normalized(Cross(std::fabs(line.X.z) > 0.9 ? Vec3{1, 0, 0} : Vec3{0, 0, 1}, line.X));
		line.Z = Cross(line.X, line.Y);
		Add(line, {0, -half, -half}, {Length(b - a), half, half}, s);
	}

	/** Seven strokes, like on a pocket calculator, on a wall frame with x to the right. */
	void AddDigit(const Frame& f, double x, double z, double w, double h, int digit)
	{
		static constexpr int Strokes[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
		const double t = h * 0.08, mid = z + h * 0.5;
		const auto stroke = [&](int bit, double x0, double z0, double x1, double z1)
		{
			if (Strokes[digit] >> bit & 1)
			{
				Add(f, {x0 - t, 0, z0 - t}, {x1 + t, 0.4, z1 + t}, Surface::Asphalt);
			}
		};
		stroke(0, x, z + h, x + w, z + h);
		stroke(1, x + w, mid, x + w, z + h);
		stroke(2, x + w, z, x + w, mid);
		stroke(3, x, z, x + w, z);
		stroke(4, x, z, x, mid);
		stroke(5, x, mid, x, z + h);
		stroke(6, x, mid, x + w, mid);
	}

	/** Upright, on its back or on its side; the frame's origin is on the floor. */
	/** The seat and the back stop bullets, the thin legs do not. */
	void AddDiningChair(const Frame& f, PropPaint paint)
	{
		Add(f, {-19, -20, 37}, {20, 20, 48}, Surface::Wood);
		Add(f, {-20, -15.5, 48}, {-13, 15.5, 92}, Surface::Wood);
		DressAs(Blocks.size() - 2, PropKind::DiningChair, f, paint);
	}

	/** A tower for pulling weights down, its plates at +y and the seat before them. */
	void AddGymMachine(const Frame& f)
	{
		for (const double x : {-41.0, 41.0})
		{
			Add(f, {x - 3, -24, 0}, {x + 3, 24, 5}, Surface::Steel);
			Add(f, {x - 3, 14, 5}, {x + 3, 20, 128}, Surface::Steel);
		}
		Add(f, {-44, 14, 128}, {44, 20, 135}, Surface::Steel);
		Add(f, {-16, 9, 5}, {16, 23, 53}, Surface::Steel);
		Add(f, {-18, -24, 40}, {18, 8, 49}, Surface::Fabric);
		Add(f, {-4, -18, 0}, {4, -10, 40}, Surface::Steel);
		Add(f, {-20, -24, 54}, {20, -16, 62}, Surface::Fabric);
	}

	enum class Pose { Upright, Back, Side };
	void AddChair(Frame f, Pose pose)
	{
		if (pose != Pose::Upright)
		{
			f = pose == Pose::Back ? OnBack(f) : OnSide(f);
			f.Origin = f.Origin + (pose == Pose::Back ? f.X : f.Y) * 21.0;
		}
		AddDiningChair(f, Luck(f.Origin) < 0.8 ? PropPaint::Wood : PropPaint::White);
	}

	/** Printed pages. The dark lines are names. */
	void AddList(const Frame& f, int names)
	{
		Add(f, {-10, -14, 0}, {10, 14, 0.6}, Surface::White);
		for (int n = 0; n < names; ++n)
		{
			Add(f, {-7, -10 + n * 4.0, 0.6}, {Extra.Range(1, 7), -8.8 + n * 4.0, 0.9}, Surface::Asphalt);
		}
	}

	void AddFoldingTable(const Frame& f)
	{
		const size_t from = Blocks.size();
		Add(f, {-75, -30, 71}, {75, 30, 74}, Surface::White);
		for (const double x : {-67.5, 67.5})
		{
			Add(f, {x - 1.5, -26, 0}, {x + 1.5, -22.5, 71}, Surface::Steel);
			Add(f, {x - 1.5, 22.5, 0}, {x + 1.5, 26, 71}, Surface::Steel);
			Add(f, {x - 1.5, -22.5, 44}, {x + 1.5, 22.5, 47}, Surface::Steel);
		}
		DressAs(from, PropKind::FoldingTable, f);
	}

	void AddStretcher(const Frame& f, bool blanket)
	{
		const size_t from = Blocks.size();
		for (const double x : {-27.0, 27.0})
		{
			Add(f, {x - 2, -90, 14}, {x + 2, 90, 18}, Surface::Steel);
			Add(f, {x - 2, -70, 0}, {x + 2, -64, 14}, Surface::Steel);
			Add(f, {x - 2, 64, 0}, {x + 2, 70, 14}, Surface::Steel);
		}
		Add(f, {-25, -78, 14}, {25, 78, 17}, Surface::DarkConcrete);
		if (blanket)
		{
			Add(f, {-20, -76, 17}, {20, -54, 25}, Surface::White);
			Add(f, {-26, -30, 17}, {24, 76, 22}, Surface::Fabric);
		}
		const int set = Dress(from);
		Show(set, PropKind::Stretcher, f);
		if (blanket)
		{
			Show(set, PropKind::Blanket, f, PropPaint::Olive);
		}
	}

	void AddCrate(const Frame& f)
	{
		const size_t from = Blocks.size();
		Add(f, {-38, -26, 0}, {38, 26, 34}, Surface::Wood);
		Add(f, {-39, -27, 28}, {39, 27, 31}, Surface::Steel);
		Add(f, {-12, 26, 8}, {12, 26.6, 22}, Surface::White);
		DressAs(from, PropKind::Crate, f);
	}

	/** A site lamp on a stand. The glowing side faces the target, and it is big enough for the game to light a room with. */
	void AddWorkLamp(const Frame& f, const Vec3& foot, const Vec3& target)
	{
		const Vec3 head = foot + Vec3{0, 0, 185};
		const size_t from = Blocks.size();
		AddLine(f, foot, head, 1.8, Surface::Steel);
		for (int leg = 0; leg < 3; ++leg)
		{
			const double yaw = leg * 2.0 * Pi / 3.0;
			AddLine(f, foot + Vec3{38 * std::cos(yaw), 38 * std::sin(yaw), 1}, foot + Vec3{0, 0, 60}, 1.3, Surface::Steel);
		}
		DressAs(from, PropKind::WorkLamp, Place(f, foot));
		Frame lamp;
		lamp.Origin = f.ToWorld(head);
		lamp.Z = Normalized(f.ToWorld(foot) - f.ToWorld(target) + Vec3{0, 0, 185});
		lamp.X = Normalized(Cross(Vec3{0, 0, 1}, lamp.Z));
		lamp.Y = Cross(lamp.Z, lamp.X);
		Add(lamp, {-20, -15, -4}, {20, 15, 6}, Surface::Steel);
		DressAs(Blocks.size() - 1, PropKind::WorkLampHead, lamp);
		Add(lamp, {-17, -13, -8}, {17, 13, -4}, Surface::Light);
	}

	/** The places of the second half of the story. They only add to a finished city, with random numbers of their own. */
	void BuildStoryPlaces()
	{
		Stage = Moment::After;
		BuildDrilledColumns();
		BuildShutRoom();
		BuildSorting();
		BuildPartyAfter();
		Stage = Moment::Always;
		BuildOrdinaryLife();
	}

	/** Cedar did not fall by itself: rows of holes for the charges, all wired together and numbered. */
	void BuildDrilledColumns()
	{
		// Columns next to the way down, and the two faces that a person on it sees.
		struct Drilled { int Storey, A, B; Side First, Second; };
		static constexpr Drilled Columns[] = {
			{17, 1, 1, East, North}, {17, 2, 1, West, South}, {17, 1, 0, East, South},
			{16, 2, 2, East, North}, {16, 2, 3, East, North}, {16, 3, 2, West, South}, {16, 2, 1, East, South},
			{15, 1, 1, East, South}, {18, 2, 2, East, North}, {18, 2, 1, East, South}, {18, 3, 1, West, South}};
		const auto at = [](int a, int b, double z)
		{
			const double edge = HalfWidth - 25.0;
			return Vec3{Clamp(-HalfWidth + a * 800.0, -edge, edge), Clamp(-HalfWidth + b * 800.0, -edge, edge), z};
		};
		int number = 13;
		for (const Drilled& c : Columns)
		{
			const double z = c.Storey * StoreyHeight;
			for (const Side side : {c.First, c.Second})
			{
				const Vec3 out = side == West ? Vec3{-1, 0, 0} : side == East ? Vec3{1, 0, 0} : side == North ? Vec3{0, -1, 0} : Vec3{0, 1, 0};
				const Frame face = OnWall(WreckTop, at(c.A, c.B, z) + out * 25.0, out);
				for (int row = 0; row < 5; ++row)
				{
					const double h = 62 + row * 26.0;
					for (const double x : {-15.0, 0.0, 15.0})
					{
						Add(face, {x - 3, -1, h - 3}, {x + 3, 0.5, h + 3}, Surface::Asphalt);
					}
					Add(face, {-15, 0.5, h - 0.7}, {21, 1.9, h + 0.7}, Surface::Fabric);
				}
				Add(face, {20, 0.2, 62}, {21.6, 1.8, 292}, Surface::Fabric);
				// The number is at eye height, above the holes.
				Add(face, {-17, 0, 186}, {13, 1, 212}, Surface::White);
				Frame tag = face;
				tag.Origin = face.ToWorld({0, 1, 0});
				AddDigit(tag, -12, 191, 7, 16, number / 10);
				AddDigit(tag, 1, 191, 7, 16, number % 10);
			}
			++number;
			// Dust from the drill lies on the low side.
			const Vec3 foot = at(c.A, c.B, z);
			if (c.A < 3)
			{
				Add(WreckTop, foot + Vec3{25, -28, 0}, foot + Vec3{46, 22, 3}, Surface::Drywall);
				Add(WreckTop, foot + Vec3{25, -16, 3}, foot + Vec3{36, 12, 7}, Surface::Drywall);
			}
		}
		// From column to column under the ceiling, high enough to walk below.
		const auto wire = [&](int storey, int a, int b, int a2, int b2)
		{
			const Vec3 from = at(a, b, storey * StoreyHeight + 290), to = at(a2, b2, storey * StoreyHeight + 290);
			Vec3 last = from;
			for (int n = 1; n <= 6; ++n)
			{
				const double t = n / 6.0;
				const Vec3 next = from + (to - from) * t - Vec3{0, 0, 120.0 * t * (1.0 - t)};
				AddLine(WreckTop, last, next, 1.0, Surface::Fabric);
				last = next;
			}
		};
		wire(17, 1, 0, 1, 1);
		wire(17, 1, 1, 2, 1);
		wire(16, 2, 1, 2, 2);
		wire(16, 2, 2, 2, 3);
		wire(16, 3, 1, 3, 2);
		wire(18, 2, 1, 3, 1);

		// The open tool case slid down the floor until a column stopped it: a drill, two bits and a reel of wire.
		const Vec3 column = at(2, 1, 17 * StoreyHeight);
		Places.DrilledColumns = WreckTop.ToWorld(column + Vec3{-75, 45, 0});
		const Frame tools = Place(WreckTop, column + Vec3{-62, 0, 0}, 0.2);
		Add(tools, {-22, -34, 0}, {22, 34, 4}, Surface::Steel);
		Add(tools, {-22, -34, 4}, {-20, 34, 13}, Surface::Steel);
		Add(tools, {20, -34, 4}, {22, 34, 13}, Surface::Steel);
		Add(tools, {-26, -34, 4}, {-24, 34, 46}, Surface::Steel); // the lid
		Add(tools, {-14, -28, 4}, {-4, 4, 14}, Surface::Fabric);
		Add(tools, {-12, -14, 4}, {4, -6, 13}, Surface::Fabric);
		Add(tools, {-10.5, 4, 8}, {-7.5, 30, 11}, Surface::White);
		Add(tools, {8, -26, 4}, {11, 8, 7}, Surface::White);
		Add(tools, {2, 14, 4}, {18, 30, 18}, Surface::Fabric);
		AddList(Place(WreckTop, column + Vec3{-110, 55, 0}, 0.5), 5);
	}

	/** An old man's tidy room, two minutes after the floor became a slope. Everything he owned went to the low wall. */
	void BuildShutRoom()
	{
		constexpr int K = ShutRoomStorey;
		const double z = K * StoreyHeight, top = z + StoreyHeight - SlabThickness;
		const double x0 = TileStart(5), low = HalfWidth - WallThickness, y0 = TileStart(2), y1 = TileStart(3);
		Add(Wreck, {x0, y0 - 6, z}, {HalfWidth, y0 + 6, top}, Surface::Drywall);
		Add(Wreck, {x0, y1 - 6, z}, {HalfWidth, y1 + 6, top}, Surface::Drywall);
		// What hangs still hangs straight down, so the room around it looks as crooked as it is.
		const auto plumb = [&](const Vec3& nail)
		{
			Frame f;
			f.Origin = Wreck.ToWorld(nail);
			f.X = Normalized({Wreck.X.x, Wreck.X.y, 0});
			f.Y = Cross(f.Z, f.X);
			return f;
		};
		const double sizes[4][2] = {{17, 44}, {24, 34}, {15, 38}, {21, 30}};
		for (int n = 0; n < 4; ++n)
		{
			const Frame picture = plumb({x0 + 52 + n * 68.0, y0 + 6, z + 212});
			const double w = sizes[n][0], h = sizes[n][1];
			Add(picture, {-0.5, 0, -12}, {0.5, 1, 0}, Surface::Steel);
			Add(picture, {-w, 0, -12 - h}, {w, 3, -12}, Surface::Wood);
			Add(picture, {-w + 3, 3, -9 - h}, {w - 3, 3.6, -15}, Surface::White);
			// Two people in the first, one in the others.
			Add(picture, {-7, 3.6, -9 - h}, {-1, 4, -24}, Surface::DarkConcrete);
			if (n == 0)
			{
				Add(picture, {1, 3.6, -9 - h}, {7, 4, -28}, Surface::Fabric);
			}
		}
		const Frame shade = plumb({x0 + 40, y0 + 200, top});
		Add(shade, {-1, -1, -70}, {1, 1, 0}, Surface::Steel);
		Add(shade, {-20, -20, -92}, {20, 20, -70}, Surface::White);
		// The rug crept downhill and folded up.
		Add(Wreck, {x0 - 60, y0 + 120, z}, {x0 + 150, y0 + 285, z + 1.2}, Surface::Fabric);
		Add(Wreck, {x0 - 52, y0 + 128, z + 1.2}, {x0 + 142, y0 + 277, z + 1.6}, Surface::White);
		Add(Wreck, {x0 - 44, y0 + 136, z + 1.6}, {x0 + 134, y0 + 269, z + 2}, Surface::Fabric);
		for (int fold = 0; fold < 3; ++fold)
		{
			Add(Wreck, {x0 + 150 + fold * 14.0, y0 + 122, z}, {x0 + 158 + fold * 14.0, y0 + 284, z + 5 + fold * 3.0}, Surface::Fabric);
		}

		// The bookcase lies on its back with its head against the low wall.
		Frame shelf = OnBack(Place(Wreck, {low - 196, y1 - 62, z}, Pi));
		shelf.Origin = shelf.Origin + shelf.X * 16.0;
		const size_t shelfFrom = Blocks.size();
		Add(shelf, {-16, -52, 0}, {-13, 52, 190}, Surface::Wood);
		Add(shelf, {-16, -52, 0}, {16, -48, 190}, Surface::Wood);
		Add(shelf, {-16, 48, 0}, {16, 52, 190}, Surface::Wood);
		for (int n = 0; n < 5; ++n)
		{
			const double h = n * 46.5;
			Add(shelf, {-13, -48, h}, {16, 48, h + 3}, Surface::Wood);
			if (n < 4)
			{
				const double a = Extra.Range(-46, -20), b = Extra.Range(-10, 20);
				Add(shelf, {-13, a, h + 3}, {Extra.Range(4, 12), b, h + 30}, n % 2 == 0 ? Surface::Fabric : Surface::White);
				Add(shelf, {-13, b + 2, h + 3}, {Extra.Range(0, 10), b + 20, h + 27}, Surface::DarkConcrete);
			}
		}
		const int shelfSet = Dress(shelfFrom);
		for (int n = 0; n < 12; ++n)
		{
			const Frame book = Place(Wreck, {low - Extra.Range(205, 270), y1 - Extra.Range(15, 110), z}, Extra.Range(0, Pi));
			Add(book, {-8, -11, 0}, {8, 11, 3}, n % 3 == 0 ? Surface::White : n % 3 == 1 ? Surface::Fabric : Surface::DarkConcrete);
		}

		Show(shelfSet, PropKind::Bookcase, Place(shelf, {-16, 0, 0}, -Pi * 0.5), PropPaint::Wood, {0.8, 1, 1});

		// His armchair, still facing the room, with the radio and the tea next to it.
		const Frame chair = Place(Wreck, {low - 50, y0 + 215, z}, Pi + 0.12);
		Add(chair, {-41, -34, 16}, {38, 34, 47}, Surface::Fabric);
		Add(chair, {-40, -34, 47}, {-14, 34, 97}, Surface::Fabric);
		Add(chair, {-41, -44, 16}, {38, -32, 63}, Surface::Fabric);
		Add(chair, {-41, 32, 16}, {38, 44, 63}, Surface::Fabric);
		Add(chair, {-30, -26, 40}, {-18, 26, 66}, Surface::White);
		DressAs(Blocks.size() - 5, PropKind::Armchair, Place(chair, {38, 0, 0}, Pi * 0.5), PropPaint::Olive, {1.08, 1.24, 1.06});
		const Frame radio = Place(Wreck, {low - 116, y0 + 262, z}, -0.4);
		Add(radio, {-12, -21, 0}, {12, 21, 26}, Surface::Wood);
		Add(radio, {-13, -17, 5}, {-12, 3, 21}, Surface::White);
		Add(radio, {-14, 8, 6}, {-12, 14, 12}, Surface::Steel);
		Add(radio, {-13.5, 7, 16}, {-12, 17, 20}, Surface::WarmLight); // the dial still glows
		AddLine(radio, {4, 16, 26}, {-8, 34, 74}, 0.5, Surface::Steel);
		const Frame tray = Place(Wreck, {low - 128, y0 + 166, z}, 0.3);
		Add(tray, {-16, -24, 0}, {16, 24, 2}, Surface::Steel);
		Add(tray, {-6, -14, 2}, {10, 4, 16}, Surface::White);
		Add(tray, {-1, 4, 7}, {4, 12, 11}, Surface::White);
		Add(tray, {0, -7, 16}, {4, -3, 19}, Surface::Wood);
		for (int cup = 0; cup < 3; ++cup)
		{
			const double x = low - 98 + cup * 9.0, y = y0 + 148 - cup * 17.0;
			Add(Wreck, {x, y, z}, {x + 7, y + 8, z + 7}, Surface::White);
			Add(Wreck, {x - 16, y - 8, z}, {x - 2, y + 6, z + 1.2}, Surface::White);
		}

		// The beam came down across his corner, and the door behind it closes the gap he could have crawled through.
		AddLine(Wreck, {low - 196, y0 + 28, z + 26}, {low - 8, y0 + 150, z + 58}, 15, Surface::Concrete);
		AddLine(Wreck, {low - 250, y0 + 14, z + 20}, {low - 190, y0 + 34, z + 36}, 1.2, Surface::Steel);
		AddLine(Wreck, {low - 250, y0 + 34, z + 44}, {low - 190, y0 + 30, z + 34}, 1.2, Surface::Steel);
		Frame door;
		door.Origin = Wreck.ToWorld({low - 178, y0 + 18, z});
		door.X = Normalized(Wreck.X * 170.0 + Wreck.Y * 100.0);
		door.Y = Cross(Wreck.Z, door.X);
		door.Z = Wreck.Z;
		Add(door, {4, -7, 0}, {196, -2, 54}, Surface::Wood); // on its long edge
		Add(door, {180, -2, 24}, {186, 4, 36}, Surface::Steel);
		Add(door, {20, -2, 10}, {92, -1, 44}, Surface::DarkConcrete);
		Add(door, {106, -2, 10}, {172, -1, 44}, Surface::DarkConcrete);

		Places.ShutRoom = Wreck.ToWorld({low - 48, y0 + 52, z});
		// A cushion to sit on and a blanket.
		Add(Wreck, {low - 72, y0 + 28, z}, {low - 24, y0 + 76, z + 9}, Surface::Fabric);
		Soften(Blocks.size() - 1);
		// The lamp stands on what is left of the wall under the window, wedged level, and can be seen from Birch.
		Places.ShutRoomLamp = Wreck.ToWorld({low + 12, y0 + 64, z + 57});
		Frame lamp;
		lamp.Origin = Places.ShutRoomLamp;
		Add(lamp, {-10, -10, -8}, {10, 10, -3}, Surface::Wood);
		Add(lamp, {-9, -9, -3}, {9, 9, 2}, Surface::Steel);
		Add(lamp, {-6, -6, 2}, {6, 6, 22}, Surface::WarmLight);
		Add(lamp, {-8, -8, 22}, {8, 8, 26}, Surface::Steel);
		Add(lamp, {-1, -9, 26}, {1, 9, 35}, Surface::Steel);
	}

	/** People dressed as rescuers compared everybody they found with a list, in somebody's living room. */
	void BuildSorting()
	{
		const auto belongings = [this](const Frame& table, double x)
		{
			// A tray with telephones and keys, and a tag with a number.
			Add(table, {x - 20, -24, 74}, {x + 20, 10, 76}, Surface::Steel);
			for (int n = 0; n < 4; ++n)
			{
				Add(Place(table, {x - 13 + n % 2 * 20.0, -16 + n / 2 * 16.0, 76}, Extra.Range(-0.5, 0.5)), {-3.5, -6, 0}, {3.5, 6, 1.2},
					n == 1 ? Surface::White : Surface::Asphalt);
			}
			Add(table, {x - 8, 14, 74}, {x + 8, 24, 74.6}, Surface::White);
		};
		const auto sign = [this](const Frame& f, Surface s, int strokes)
		{
			Add(f, {-2, -2, 0}, {2, 2, 190}, Surface::Steel);
			Add(f, {-16, -16, 0}, {16, 16, 3}, Surface::Steel);
			Add(f, {-30, 2, 135}, {30, 4, 185}, s);
			for (int n = 0; n < strokes; ++n)
			{
				const double x = (n - (strokes - 1) * 0.5) * 14.0;
				Add(f, {x - 3, 4, 143}, {x + 3, 4.6, 177}, s == Surface::White ? Surface::Asphalt : Surface::White);
			}
		};

		int k = ListsStorey;
		Places.Sorting = Birch.ToWorld(Spot(4, 3, k));
		Frame table = Place(Birch, Spot(4, 3, k, -108, -110));
		AddFoldingTable(table);
		for (int n = 0; n < 5; ++n)
		{
			AddList(Place(table, {-58 + n * 25.0, Extra.Range(-10, 10), 74}, Extra.Range(-0.25, 0.25)), 6);
		}
		Add(table, {58, -22, 74}, {66, -14, 94}, Surface::Asphalt); // a radio set
		Add(table, {60, -20, 94}, {61.5, -18.5, 112}, Surface::Asphalt);
		// Two rows of stretchers: those on the list under the red sign, everybody else under the white one.
		for (int n = 0; n < 4; ++n)
		{
			const bool wanted = n < 2;
			AddStretcher(Place(Birch, Spot(5, 3, k, n % 2 == 0 ? -140 : -65, wanted ? -101 : 101), wanted ? 0.0 : Pi), n != 1);
		}
		sign(Place(Birch, Spot(5, 3, k, -186, -120), Pi * 0.5), Surface::Fabric, 1);
		sign(Place(Birch, Spot(5, 3, k, -186, 105), Pi * 0.5), Surface::White, 2);
		AddCrate(Place(Birch, Spot(3, 3, k, 135, -130)));
		AddCrate(Place(Birch, Spot(3, 3, k, 130, -72), 0.1));
		AddCrate(Place(Birch, Spot(3, 3, k, 132, -104) + Vec3{0, 0, 34}, -0.15));
		AddWorkLamp(Birch, Spot(4, 3, k, -165, 160), Spot(4, 3, k, 40, -60));
		AddWorkLamp(Birch, Spot(4, 3, k, 170, 165), Spot(5, 3, k, -100, 0));
		for (int n = 0; n < 5; ++n)
		{
			AddList(Place(Birch, Spot(4, 4, k, Extra.Range(-60, 150), Extra.Range(-190, -60)), Extra.Range(0, Pi)), 5);
		}

		// One floor down, what they took from people.
		k = ListsStorey - 1;
		table = Place(Birch, Spot(4, 3, k, -108, -110));
		AddFoldingTable(table);
		belongings(table, -46);
		belongings(table, 0);
		belongings(table, 46);
		table = Place(Birch, Spot(4, 3, k, 108, -110));
		AddFoldingTable(table);
		belongings(table, -46);
		for (int n = 0; n < 3; ++n)
		{
			Add(table, {-10 + n * 24.0, -20, 74}, {10 + n * 24.0, 12, 88 + n % 2 * 8.0}, n % 2 == 0 ? Surface::Fabric : Surface::Wood); // handbags
			Add(table, {-5 + n * 24.0, -5, 88 + n % 2 * 8.0}, {5 + n * 24.0, -3, 97 + n % 2 * 8.0}, Surface::Asphalt);
		}
		// Shoes, in pairs, in a very straight line.
		for (int pair = 0; pair < 7; ++pair)
		{
			const double y = -20 + pair * 28.0;
			const Surface leather = pair % 3 == 0 ? Surface::Fabric : pair % 3 == 1 ? Surface::Asphalt : Surface::White;
			const double size = pair == 4 ? 16.0 : 26.0;
			for (const double side : {0.0, 11.0})
			{
				Add(Birch, Spot(4, 3, k, 165 - size, y + side), Spot(4, 3, k, 165, y + side + 8) + Vec3{0, 0, 7}, leather);
				DressAs(Blocks.size() - 1, PropKind::Shoe, Place(Birch, Spot(4, 3, k, 165 - size, y + side + 4)), PaintOf(leather), Vec3{1, 1, 1} * (size / 28.0));
			}
		}
		AddCrate(Place(Birch, Spot(4, 3, k, -150, 68), 0.1));
		AddCrate(Place(Birch, Spot(4, 3, k, -150, 68) + Vec3{0, 0, 34}, -0.1));
		AddWorkLamp(Birch, Spot(4, 3, k, 172, 178), Spot(4, 3, k, 0, -80));

		// They searched on the way down: a panel at each door, with one stroke for every person found behind it.
		for (k = ListsStorey; k > BurningStorey; --k)
		{
			const Storey& s = Plans[static_cast<int>(Region::Birch)][static_cast<size_t>(k)];
			const auto mark = [this](const Vec3& at, const Vec3& out)
			{
				const Frame panel = OnWall(Birch, at, out);
				Add(panel, {-14, 0, 132}, {14, 1, 172}, Surface::Fabric);
				const int found = Extra.Index(4);
				for (int n = 0; n < found; ++n)
				{
					Add(panel, {-8.5 + n * 7.0, 1, 140}, {-5.5 + n * 7.0, 1.5, 164}, Surface::White);
				}
				if (found == 0)
				{
					Add(panel, {-8, 1, 150}, {8, 1.5, 154}, Surface::White);
				}
			};
			if (s.WallSouth[4][3])
			{
				mark(Spot(4, 3, k, 88, 206), {0, 1, 0});
			}
			if (s.WallSouth[4][4])
			{
				mark(Spot(4, 4, k, 88, 194), {0, -1, 0});
			}
			if (s.WallEast[4][4])
			{
				mark(Spot(4, 4, k, 194, -88), {-1, 0, 0});
			}
			if (s.WallSouth[4][2])
			{
				mark(Spot(4, 2, k, 88, 206), {0, 1, 0});
			}
			if (k < ListsStorey - 1 && k % 2 == 0)
			{
				for (int n = 0; n < 2; ++n)
				{
					AddList(Place(Birch, Spot(4, 4, k, Extra.Range(-90, 20), Extra.Range(-150, 150)), Extra.Range(0, Pi)), 4);
				}
			}
		}
		AddCrate(Place(Birch, Spot(4, 4, 23, 130, -140), 0.2));
		AddStretcher(Place(Birch, Spot(4, 4, 21, 118, 60), 0.15), true);
		AddStretcher(OnBack(Place(Birch, Spot(4, 4, 19, 100, 165) + Vec3{0, 0, 28}, Pi * 0.5)), false);
	}

	/** The same room as at the start of the evening. Nobody has touched the cake. */
	void BuildPartyAfter()
	{
		constexpr int K = PartyStorey;
		const Vec3 centre = Spot(4, 2, K);
		Add(Alder, centre + Vec3{-161, 64, 76}, centre + Vec3{-128, 171, 76.8}, Surface::White);
		Add(Alder, centre + Vec3{-161, 63.5, 20}, centre + Vec3{-128, 64.5, 76}, Surface::White);
		Add(Alder, centre + Vec3{-128, 63.5, 44}, centre + Vec3{-112, 64.5, 76}, Surface::White);
		Add(Alder, centre + Vec3{-162, 64, 26}, centre + Vec3{-161, 171, 76}, Surface::White);

		struct Fallen { int I, J; double X, Y, Yaw; Pose How; };
		static constexpr Fallen Chairs[] = {
			{4, 2, -120, -70, 0.5, Pose::Back}, {4, 2, 110, -95, 2.4, Pose::Side}, {4, 1, 120, 100, 1.1, Pose::Back},
			{3, 2, 95, -130, 4.0, Pose::Side}, {5, 1, 70, -110, 5.3, Pose::Back}, {4, 2, -172, 45, 1.6, Pose::Upright}};
		for (const Fallen& c : Chairs)
		{
			AddChair(Place(Alder, Spot(c.I, c.J, K, c.X, c.Y), c.Yaw), c.How);
		}
		// The coat stand went over on the way to the door, and nobody came back for the coats.
		AddLine(Alder, Spot(4, 1, K, -178, 40) + Vec3{0, 0, 5}, Spot(4, 1, K, -178, 170) + Vec3{0, 0, 12}, 2.2, Surface::Wood);
		Add(Place(Alder, Spot(4, 1, K, -178, 38)), {-22, -3, 0}, {22, 3, 24}, Surface::Wood);
		static constexpr double Coats[][3] = {{-120, 130, 0}, {-90, 160, 1}, {-60, 110, 2}, {60, 160, 1}, {20, 150, 0}};
		for (const auto& c : Coats)
		{
			const Surface cloth = c[2] < 0.5 ? Surface::Fabric : c[2] < 1.5 ? Surface::DarkConcrete : Surface::Drywall;
			const Frame coat = Place(Alder, Spot(4, 1, K, c[0], c[1]), Extra.Range(0, 2.0 * Pi));
			Add(coat, {-24, -34, 0}, {22, 30, 7}, cloth);
			Add(coat, {-12, -20, 7}, {16, 18, 12}, cloth);
			Add(Place(coat, {20, -26, 0}, 0.6), {-6, -8, 0}, {34, 8, 6}, cloth);
			Add(Place(coat, {-20, -24, 0}, 2.7), {-6, -8, 0}, {34, 8, 5}, cloth);
			Soften(Blocks.size() - 4);
		}
		// Cups, and glass everywhere: bottles from the table, and splinters from the windows that face Cedar.
		for (int n = 0; n < 9; ++n)
		{
			const Frame cup = Place(Alder, Spot(4, 2, K, Extra.Range(-185, 185), Extra.Range(-190, 30)), Extra.Range(0, Pi));
			Add(cup, {-5, -4, 0}, {5, 4, 8}, n % 3 == 0 ? Surface::Fabric : Surface::White);
		}
		const auto splinters = [this](const Vec3& at, double reachX, double reachY, int count)
		{
			for (int n = 0; n < count; ++n)
			{
				const double size = Extra.Range(2, 9);
				Add(Place(Alder, at + Vec3{Extra.Range(-reachX, reachX), Extra.Range(-reachY, reachY), 0}, Extra.Range(0, Pi)),
					{-size, -size * 0.45, 0}, {size, size * 0.45, 0.8}, Surface::Glass);
			}
		};
		splinters(centre + Vec3{-40, 20, 0}, 60, 60, 18);
		for (int j = 0; j < 3; ++j)
		{
			splinters(Spot(5, j, K, 125, 0), 45, 180, 14);
			// The panes held, but only just.
			const Vec3 hit{HalfWidth - 2.6, TileCentre(j) + Extra.Range(-90, 90), K * StoreyHeight + Extra.Range(170, 260)};
			for (int crack = 0; crack < 7; ++crack)
			{
				const double way = crack * 2.0 * Pi / 7.0 + Extra.Range(-0.3, 0.3);
				Vec3 to = hit + Vec3{0, std::cos(way), std::sin(way)} * Extra.Range(60, 170);
				to.y = Clamp(to.y, TileStart(j) + 4, TileStart(j + 1) - 4);
				to.z = Clamp(to.z, K * StoreyHeight + 92, (K + 1) * StoreyHeight - SlabThickness - 2);
				AddLine(Alder, hit, to, 0.4, Surface::White);
			}
		}
		// Plaster from the ceiling, and one string of lights that came down with it.
		for (int n = 0; n < 9; ++n)
		{
			const double size = Extra.Range(8, 24);
			Add(Place(Alder, Spot(4, 0, K, Extra.Range(-160, 500), Extra.Range(-150, 560)), Extra.Range(0, Pi)), {-size, -size * 0.7, 0}, {size, size * 0.7, 4}, Surface::Drywall);
		}
		Vec3 last = Spot(5, 2, K, -80, -190) + Vec3{0, 0, 330};
		for (int n = 1; n <= 9; ++n)
		{
			const Vec3 next = n < 6 ? Spot(5, 2, K, -80 + n * 12.0, -190 + n * 6.0) + Vec3{0, 0, 330 - n * 65.0}
				: Spot(5, 2, K, -20 + (n - 5) * 34.0, -160 + (n % 2) * 26.0) + Vec3{0, 0, 3};
			AddLine(Alder, last, next, 0.6, Surface::Asphalt);
			Add(Place(Alder, next), {-3, -3, -3}, {3, 3, 4}, Surface::White);
			last = next;
		}
	}

	/** Small things in flats that nobody touched, for people who stop and look. */
	void BuildOrdinaryLife()
	{
		const auto at = [this](Region where, int i, int j, int k, double dx, double dy, double height, double yaw)
		{
			return Place(where == Region::Alder ? Alder : Birch, Spot(i, j, k, dx, dy) + Vec3{0, 0, height}, yaw);
		};
		// Alder 6: a child was measured against the door frame every birthday. The last mark is the highest and has a red sticker.
		const Frame jamb = OnWall(Alder, Spot(4, 4, 6, 72, 194), {0, -1, 0});
		static constexpr double Heights[] = {76, 87, 96, 103, 110, 116, 121};
		for (int year = 0; year < 7; ++year)
		{
			const double h = Heights[year];
			Add(jamb, {-5, 0, h - 0.5}, {5, 0.4, h + 0.5}, Surface::Asphalt);
			AddDigit(jamb, 8, h - 2, 2, 4, year + 1);
		}
		Add(jamb, {-11, 0, 118}, {-7, 0.5, 124}, Surface::Fabric);

		// Alder 6: a game of chess on the coffee table. Nobody finished the last move.
		const Frame board = at(Region::Alder, 5, 4, 6, 175 - 131, 42, 38, 0.0);
		Add(board, {-16, -16, 0}, {16, 16, 1.4}, Surface::White);
		for (int n = 0; n < 32; ++n)
		{
			const double x = -16 + (n % 4 * 2 + n / 4 % 2) * 4.0, y = -16 + n / 4 * 4.0;
			Add(board, {x, y, 1.4}, {x + 4, y + 4, 1.6}, Surface::DarkConcrete);
		}
		static constexpr int Pieces[][4] = {{6, 0, 9, 0}, {4, 1, 7, 0}, {5, 1, 4, 0}, {6, 1, 4, 0}, {3, 3, 4, 0}, {5, 6, 8, 0},
			{7, 7, 9, 1}, {6, 6, 4, 1}, {7, 6, 4, 1}, {2, 4, 4, 1}, {1, 6, 6, 1}};
		for (const auto& p : Pieces)
		{
			const double x = -14 + p[0] * 4.0, y = -14 + p[1] * 4.0;
			Add(board, {x - 1.2, y - 1.2, 1.6}, {x + 1.2, y + 1.2, 1.6 + p[2]}, p[3] == 0 ? Surface::Drywall : Surface::Asphalt);
		}

		// Alder 3: the cat slept through it.
		const Frame cat = at(Region::Alder, 5, 4, 3, 175 - 58, 20, 42, 0.5);
		Add(cat, {-13, -19, 0}, {13, 17, 11}, Surface::Asphalt);
		Add(cat, {-10, -14, 11}, {10, 12, 14}, Surface::Asphalt);
		Add(cat, {4, 10, 2}, {17, 23, 13}, Surface::Asphalt);
		Add(cat, {5, 14, 13}, {8, 18, 17}, Surface::Asphalt);
		Add(cat, {13, 14, 13}, {16, 18, 17}, Surface::Asphalt);
		Add(cat, {9, 23, 3}, {13, 25, 7}, Surface::White);
		Add(cat, {13, -16, 0}, {19, 12, 5}, Surface::Asphalt);
		Soften(Blocks.size() - 7);
		Add(cat, {15, 10, 0}, {21, 16, 4}, Surface::White);

		// Alder 3: a jigsaw puzzle on the floor with one piece missing. It lies across the room.
		const Frame puzzle = at(Region::Alder, 4, 3, 3, 112, -112, 0, 0.1);
		Add(puzzle, {-46, -34, 0}, {46, 34, 1}, Surface::Wood);
		for (int n = 0; n < 35; ++n)
		{
			if (n == 17)
			{
				continue;
			}
			const double x = -42 + n % 7 * 12.0, y = -30 + n / 7 * 12.0;
			const Surface part = n / 7 < 2 ? Surface::White : n / 7 == 2 ? Surface::Drywall : (n % 7 + n / 7) % 3 == 0 ? Surface::Fabric : Surface::DarkConcrete;
			Add(puzzle, {x + 0.3, y + 0.3, 1}, {x + 11.7, y + 11.7, 2}, part);
		}
		Add(at(Region::Alder, 4, 3, 3, -62, 78, 0, 0.7), {-5.7, -5.7, 0}, {5.7, 5.7, 1}, Surface::Drywall);

		// Alder 1: a wooden train stopped just before its station.
		const Frame rails = at(Region::Alder, 4, 3, 1, 110, 112, 0, 0.0);
		for (int n = 0; n < 12; ++n)
		{
			const double way = n * Pi / 6.0;
			Add(Place(rails, {58 * std::cos(way), 58 * std::sin(way), 0}, way), {-5, -15.5, 0}, {5, 15.5, 1.5}, Surface::Wood);
		}
		for (int n = 0; n < 4; ++n)
		{
			const double way = 0.9 + n * 0.36;
			const Frame wagon = Place(rails, {58 * std::cos(way), 58 * std::sin(way), 1.5}, way);
			Add(wagon, {-4, -8, 1}, {4, 8, n == 0 ? 7.0 : 6.0}, n == 0 ? Surface::Fabric : n == 2 ? Surface::White : Surface::Steel);
			if (n == 0)
			{
				Add(wagon, {-4, 0, 7}, {4, 8, 13}, Surface::Fabric);
				Add(wagon, {-1.5, -6, 7}, {1.5, -3, 12}, Surface::Asphalt);
			}
		}
		Add(rails, {-14, -16, 0}, {14, 8, 12}, Surface::White);
		Add(rails, {-17, -19, 12}, {17, 11, 15}, Surface::Fabric);

		// Birch 22: packed for the morning, the tickets on top and a very small suitcase next to the large one.
		const Frame luggage = at(Region::Birch, 4, 3, FlatsStorey, 125, 120, 0, 0.3);
		Add(luggage, {-34, -13, 3}, {34, 13, 52}, Surface::DarkConcrete);
		Add(luggage, {-12, -2, 52}, {12, 2, 57}, Surface::Steel);
		Add(luggage, {-26, -13.6, 3}, {-22, 13.6, 52.6}, Surface::Wood);
		Add(luggage, {22, -13.6, 3}, {26, 13.6, 52.6}, Surface::Wood);
		DressAs(Blocks.size() - 4, PropKind::Suitcase, luggage, PropPaint::Navy);
		Add(luggage, {-20, -11, 52}, {-13, 5, 52.5}, Surface::White);
		Add(luggage, {14, -9, 52}, {21, 7, 52.5}, Surface::White);
		Add(luggage, {-30, -40, 0}, {-2, -26, 27}, Surface::Fabric);
		Add(luggage, {-20, -34, 27}, {-12, -32, 31}, Surface::White);
		DressAs(Blocks.size() - 2, PropKind::Suitcase, Place(luggage, {-16, -33, 0}), PropPaint::CarRed, {0.42, 0.54, 0.51});
		Add(luggage, {8, -44, 0}, {17, -20, 3}, Surface::White);
		Add(luggage, {21, -42, 0}, {30, -18, 3}, Surface::White);
	}

	// ---------------------------------------------------------------- the way down
	//
	// Fire closes one stairwell and then the other, so whole floors have to be crossed. From the top:
	//
	//   Birch 28  the lists (quiet)            down by the southern stairs only
	//   Birch 26  open-plan office             across to the northern stairs
	//   Birch 24  hotel                        back to the southern ones
	//   Birch 22  flats                        across, and down a slab that broke loose, because Cedar tore
	//                                          the northern stairs open below; 21 leads back to the southern ones
	//   Birch 20  restaurant                   across and down a second slab; 19 and 18 lead into Cedar
	//   Cedar 19-16  the drilled columns (quiet), 16 leads out to Birch 15, a ruin
	//   Birch 13  server room                  and into Cedar again, below its own fire
	//   Cedar 10  bar
	//   Cedar 9   the shut room (quiet)
	//   Cedar 6   shop                         4 leads out to Alder 6
	//   Alder 6   untouched flats (quiet)
	//   Alder 2   parking deck                 out over Cedar's foot, or down to
	//   Alder 0   lobby, and the street
	//
	// All of it replaces finished floors and uses random numbers of its own, so nothing else moves.

	struct Gap { double At, Width; };
	struct FlatPoint { double X, Y; };

	void BuildWay()
	{
		const Random before = Rng; // AddFire draws from it
		// From, down to: the stairs between them are gone.
		struct Burnt { Region Where; int Stair, From, To; };
		static constexpr Burnt Shafts[] = {
			{Region::Birch, 0, 26, 24}, {Region::Birch, 1, 24, 22}, {Region::Birch, 0, 22, 20}, {Region::Birch, 0, 20, 19}, {Region::Birch, 1, 20, 19}, {Region::Birch, 1, 18, 17},
			{Region::Birch, 0, 17, 16}, {Region::Birch, 1, 15, 14}, {Region::Birch, 0, 14, 12}, {Region::Alder, 1, 14, 13}, {Region::Alder, 1, 12, 11}, {Region::Alder, 1, 7, 6}, {Region::Alder, 0, 6, 4}, {Region::Alder, 1, 4, 2}, {Region::Alder, 0, 2, 0}};
		for (const Burnt& shaft : Shafts)
		{
			for (int k = shaft.From - 1; k >= shaft.To; --k)
			{
				BlockStairs(shaft.Where, shaft.Stair, k, k > shaft.To || k == 0);
			}
		}
		CloseCedar();
		for (const int k : {25, 23, 21, 19, 17, 13})
		{
			FillHoles(Region::Birch, k, Surface::Rubble); // a jump through a hole would skip a part of the way
		}
		for (const int k : {12, 7, 5, 4, 3, 1})
		{
			FillHoles(Region::Alder, k, Surface::Rubble);
		}

		BuildOffice();
		BuildHotel();
		BuildFlats();
		BuildRestaurant();
		BuildServerRoom();
		BuildBar();
		BuildShop();
		BuildParkingDeck();
		BuildLobby();
		BuildLastStretch();
		LightThePosts();
		PlanWay();
		Rng = before;
	}

	/** A storey, seen from the middle of its floor. */
	Frame FloorOf(Region where, int k) const { return Place(FrameOf(where, k), {0, 0, k * StoreyHeight}); }

	static bool InStairwell(const Vec3& p, double margin)
	{
		for (int stair = 0; stair < 2; ++stair)
		{
			const double x = p.x - TileStart(StairI[stair]), y = p.y - TileStart(StairJ[stair]);
			if (x > -margin && x < Tile + margin && y > -margin && y < Tile + margin)
			{
				return true;
			}
		}
		return false;
	}

	/** Takes one flight out and leaves what EmitBurntStairs leaves. */
	void BlockStairs(Region where, int stair, int k, bool floorBelow)
	{
		const Frame& f = FrameOf(where);
		const double x0 = TileStart(StairI[stair]), y0 = TileStart(StairJ[stair]), z = k * StoreyHeight;
		const auto inFlight = [&](const Vec3& world)
		{
			const Vec3 p = f.ToLocal(world);
			return p.x > x0 + 10 && p.x < x0 + Tile - 10 && p.y > y0 + 10 && p.y < y0 + Tile - 10 && p.z > z - 1 && p.z < z + StoreyHeight - 1;
		};
		Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), [&](const Block& b) { return b.When != Moment::Before && inFlight(b.Box.Origin); }), Blocks.end());
		Nodes.erase(std::remove_if(Nodes.begin(), Nodes.end(), [&](const NavNode& n) { return inFlight(n.Position); }), Nodes.end());
		EmitBurntStairs(f, stair, z, floorBelow);
		Fires.pop_back(); // one fire for each landing is enough
	}

	/** Where a slab hangs down from this storey to the one below. */
	static bool IsWayHole(Region where, int k, int i, int j)
	{
		return where == Region::Wreck ? k != ClosedStorey && IsWreckHole(k, i, j) : where == Region::Birch
			&& ((k == FlatsStorey + 1 && j == 5 && (i == 3 || i == 4)) || (k == FlatsStorey && j == 0 && (i == 2 || i == 3)) || (k == RestaurantStorey && ((j == 0 && (i == 3 || i == 4)) || IsTorn(where, k, i))));
	}

	/** Below this storey Cedar burns too, so one has to go back into Birch for three floors. */
	static constexpr int ClosedStorey = 16;

	void CloseCedar()
	{
		const double z = (ClosedStorey - 1) * StoreyHeight;
		const auto hangs = [&](const Block& b)
		{
			const Vec3 p = WreckTop.ToLocal(b.Box.Origin);
			return b.Material == Surface::DarkConcrete && std::fabs(b.Half.x - (Tile * 0.5 - 30)) < 1 && b.Half.y > Tile && p.z > z && p.z < z + StoreyHeight;
		};
		Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), hangs), Blocks.end());
		Stage = Moment::After;
		FillHoles(Region::Wreck, ClosedStorey, Surface::Rubble);
		const Frame g = FloorOf(Region::Wreck, ClosedStorey);
		AddCollapse(g, {-760, -560, 0}, {-440, -300, 0}, 591);
		AddFire(g.ToWorld({-600, -240, 0}), 70);
		AddFire(g.ToWorld({-560, -640, 0}), 60);
		Stage = Moment::Always;
	}

	/** Breaks two slabs in the northern row of Birch loose and hangs them down to storey k. Everything that stood below them goes. */
	void DropSlab(int k, double lowX, double highX)
	{
		const double z = k * StoreyHeight, from = std::min(lowX, highX), to = std::max(lowX, highX);
		const auto goes = [&](const Vec3& world)
		{
			const Vec3 p = Birch.ToLocal(world);
			return p.x > from - 10 && p.x < to + 10 && p.y < -810 && p.y > -HalfWidth + 35 && p.z > z - 2 && p.z < z + StoreyHeight - 1;
		};
		const auto isColumn = [](const Block& b) { return b.Material == Surface::Concrete && b.Half.z > 100; };
		Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), [&](const Block& b) { return b.When != Moment::Before && !isColumn(b) && goes(b.Box.Origin); }), Blocks.end());
		Nodes.erase(std::remove_if(Nodes.begin(), Nodes.end(), [&](const NavNode& n) { return goes(n.Position); }), Nodes.end());
		Fires.erase(std::remove_if(Fires.begin(), Fires.end(), [&](const Fire& fire) { return goes(fire.Position); }), Fires.end());
		const double run = highX - lowX, length = std::hypot(run, StoreyHeight);
		Frame slab;
		slab.Origin = Birch.ToWorld({lowX, -1000, z});
		slab.X = Normalized(Birch.X * run + Birch.Z * StoreyHeight);
		slab.Y = Birch.Y * (run > 0 ? 1.0 : -1.0);
		slab.Z = Cross(slab.X, slab.Y);
		AddSlab(slab, length, 170, Surface::DarkConcrete);
		const double step = run > 0 ? 40.0 : -40.0;
		for (const double x : {lowX - step, lowX + step, lowX + run * 0.33, lowX + run * 0.66, highX - step, highX + step})
		{
			AddNode(Birch.ToWorld({x, -1000, z + Clamp((x - lowX) / run, 0.0, 1.0) * StoreyHeight}), Region::Birch, k);
		}
	}

	/** Lays the missing slabs of a storey, except where Cedar went through and where a slab hangs down on purpose. */
	void FillHoles(Region where, int k, Surface s)
	{
		const Frame& f = FrameOf(where, k);
		bool there[Tiles][Tiles] = {};
		for (const Block& b : Blocks)
		{
			const Vec3 p = f.ToLocal(b.Box.Origin);
			if (std::fabs(b.Half.x - Tile * 0.5) < 1 && std::fabs(b.Half.y - Tile * 0.5) < 1 && std::fabs(p.z - k * StoreyHeight + SlabThickness * 0.5) < 1
				&& std::fabs(p.x) < HalfWidth && std::fabs(p.y) < HalfWidth && b.When != Moment::Before)
			{
				there[static_cast<int>((p.x + HalfWidth) / Tile)][static_cast<int>((p.y + HalfWidth) / Tile)] = true;
			}
		}
		for (int i = 0; i < Tiles; ++i)
		{
			for (int j = 0; j < Tiles; ++j)
			{
				if (there[i][j] || !Stands(where, k, i, j) || IsWayHole(where, k, i, j) || (where != Region::Wreck && IsStair(i, j)))
				{
					continue;
				}
				const Vec3 lo{TileStart(i), TileStart(j), k * StoreyHeight - SlabThickness}, hi = lo + Vec3{Tile, Tile, SlabThickness};
				Add(f, lo, hi, s);
			}
		}
	}

	/**
	 * Empties a floor and leaves the shell: outer walls, columns, stairs, hanging slabs and everything that fell in at an angle.
	 * What stands within 70 cm of the spot to keep stays too. Then the floor is whole again.
	 */
	void ClearFloor(Region where, int k, const Vec3& keep = {0, 0, -1e6})
	{
		const Frame& f = FrameOf(where, k);
		const double z = k * StoreyHeight, edge = HalfWidth - 35.0;
		const auto inside = [&](const Vec3& world, double low)
		{
			const Vec3 p = f.ToLocal(world);
			return std::fabs(p.x) < edge && std::fabs(p.y) < edge && p.z > z + low && p.z < z + StoreyHeight - SlabThickness - 0.5
				&& !(where != Region::Wreck && InStairwell(p, 8.0)) && Length(world - keep) > 70.0;
		};
		const auto goes = [&](const Block& b)
		{
			const bool column = b.Material == Surface::Concrete && std::fabs(b.Half.x - 25) < 0.1 && std::fabs(b.Half.y - 25) < 0.1;
			return b.When != Moment::Before && !column && Dot(b.Box.Z, f.Z) > 0.999 && inside(b.Box.Origin, 0.0);
		};
		Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), goes), Blocks.end());
		Fires.erase(std::remove_if(Fires.begin(), Fires.end(), [&](const Fire& fire) { return inside(fire.Position, -2.0); }), Fires.end());
		const auto tileNode = [&](const NavNode& n)
		{
			const Vec3 p = f.ToLocal(n.Position);
			const double i = (p.x + HalfWidth) / Tile - 0.5, j = (p.y + HalfWidth) / Tile - 0.5;
			return n.Where == where && n.Storey == k && std::fabs(p.z - z) < 1 && std::fabs(i - std::round(i)) < 0.001 && std::fabs(j - std::round(j)) < 0.001;
		};
		Nodes.erase(std::remove_if(Nodes.begin(), Nodes.end(), tileNode), Nodes.end());
		const auto gone = [&](const Block& b)
		{
			const Vec3 p = f.ToLocal(b.Box.Origin);
			return std::fabs(b.Half.x - Tile * 0.5) < 1 && std::fabs(b.Half.y - Tile * 0.5) < 1 && std::fabs(p.z - z + SlabThickness * 0.5) < 1 && std::fabs(p.x) < HalfWidth && std::fabs(p.y) < HalfWidth
				&& b.When != Moment::Before && IsWayHole(where, k, static_cast<int>((p.x + HalfWidth) / Tile), static_cast<int>((p.y + HalfWidth) / Tile));
		};
		Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), gone), Blocks.end());
		FillHoles(where, k, Surface::Concrete);
	}

	/** A wall up to the ceiling, along x at y or along y at x. The gaps are doorways, or whole missing pieces when it leans: a lintel would be too low there. */
	void AddWall(const Frame& g, bool alongY, double at, double from, double to, std::initializer_list<Gap> gaps = {}, Surface s = Surface::Drywall)
	{
		constexpr double Top = StoreyHeight - SlabThickness;
		const bool level = g.Z.z > 0.999;
		const auto piece = [&](double a, double b, double thick, double lo, double hi, Surface what)
		{
			if (b > a)
			{
				Add(g, alongY ? Vec3{at - thick, a, lo} : Vec3{a, at - thick, lo}, alongY ? Vec3{at + thick, b, hi} : Vec3{b, at + thick, hi}, what);
			}
		};
		double start = from;
		for (const Gap& gap : gaps)
		{
			const double a = gap.At - gap.Width * 0.5, b = gap.At + gap.Width * 0.5;
			piece(start, a, 6, 0, Top, s);
			if (level)
			{
				piece(a, b, 6, 215, Top, s);
				// The frame shows where the opening is. It ends where the drawn one does (PropShapes::DoorFrame, 2.5 of 65 inwards),
				// or guns would rest on air and shots past the edge would hit nothing that can be seen.
				const double lip = gap.Width * 2.5 / 130.0;
				piece(a + lip - 10, a + lip, 9, 0, 219, Surface::Wood);
				piece(b - lip, b - lip + 10, 9, 0, 219, Surface::Wood);
				piece(a - 5, b + 5, 9, 214, 224, Surface::Wood);
			}
			start = b;
		}
		piece(start, to, 6, 0, Top, s);
	}

	void AddWalk(const Frame& g, Region where, int k, std::initializer_list<FlatPoint> spots)
	{
		for (const FlatPoint& p : spots)
		{
			AddNode(g.ToWorld({p.X, p.Y, 0}), where, k);
		}
	}

	void AddCeilingLamp(const Frame& g, double x, double y, bool alongY = false, Surface s = Surface::Light)
	{
		const double a = alongY ? 14 : 70, b = alongY ? 70 : 14;
		Add(g, {x - a, y - b, 328}, {x + a, y + b, 334}, s);
	}

	/** A piece of ceiling with its ducts, down to the floor and too high to climb. */
	void AddCollapse(const Frame& g, const Vec3& lo, const Vec3& hi, uint64_t seed)
	{
		Random fall(seed);
		const Vec3 middle = (lo + hi) * 0.5, half = (hi - lo) * 0.5;
		Add(g, lo, {hi.x, hi.y, 70}, Surface::Rubble);
		// Broken slabs lie on the heap, every one a little smaller and turned further.
		for (int n = 0; n < 5; ++n)
		{
			const double size = 0.9 - n * 0.1;
			const Vec3 at{middle.x + fall.Range(-0.35, 0.35) * half.x, middle.y + fall.Range(-0.35, 0.35) * half.y, 78 + n * 27.0};
			Add(Sloped(g, at, fall.Range(-0.7, 0.7), fall.Range(-0.35, 0.35)), {-half.x * size, -half.y * size, -14}, {half.x * size, half.y * size, 16}, n % 2 == 0 ? Surface::DarkConcrete : Surface::Rubble);
		}
		// And the one that still hangs from the ceiling leans on them.
		const bool wide = half.x > half.y;
		const double reach = std::hypot(wide ? half.x * 1.8 : half.y * 1.8, 140.0), climb = std::atan2(140.0, (wide ? half.x : half.y) * 1.8);
		const Frame hung = Sloped(g, {wide ? lo.x : middle.x, wide ? middle.y : lo.y, 194}, wide ? 0.0 : Pi * 0.5, climb);
		const double across = (wide ? half.y : half.x) * 0.8;
		Add(hung, {0, -across, -10}, {reach, across, 4}, Surface::Concrete);
		AddLine(g, {lo.x, middle.y, 332}, {middle.x, middle.y + 20, 200}, 2.5, Surface::Steel);
		AddLine(g, {hi.x, middle.y - 30, 332}, {middle.x + 30, middle.y, 190}, 1, Surface::Asphalt);
	}

	/** Pages, cups, clothes: flat things that show in which direction people ran. */
	void AddLitter(const Frame& g, const Vec3& lo, const Vec3& hi, int count, uint64_t seed)
	{
		Random spilled(seed);
		static constexpr Surface Kinds[] = {Surface::White, Surface::White, Surface::Drywall, Surface::Fabric, Surface::DarkConcrete};
		for (int n = 0; n < count; ++n)
		{
			const Vec3 at{spilled.Range(lo.x, hi.x), spilled.Range(lo.y, hi.y), 0.5};
			const double size = spilled.Range(7, 15);
			Add(Place(g, at, spilled.Range(0, Pi)), {-size * 0.7, -size, 0}, {size * 0.7, size, 0.8 + n % 5}, Kinds[n % 5]);
		}
	}

	/** Head at the origin against a wall, feet along y. */
	void AddBed(const Frame& f, double half, bool slept)
	{
		const size_t from = Blocks.size();
		Add(f, {-half, 0, 0}, {half, 10, 96}, Surface::Wood);
		Add(f, {-half, 10, 14}, {half, 200, 26}, Surface::Wood);
		Add(f, {-half + 2, 8, 26}, {half - 2, 198, 48}, Surface::White);
		for (const double side : {-0.5, 0.5})
		{
			Add(f, {side * half - 32, 12, 48}, {side * half + 32, 52, 60}, Surface::White);
		}
		Add(slept ? Place(f, {12, 14, 0}, 0.07) : f, {-half, 70, 47}, {half, 202, 55}, Surface::Fabric);
		DressAs(from, PropKind::Bed, f, Cloth(f.Origin), {half / 88.0, 1, 1});
	}

	/** A bedside table with its lamp. */
	void AddNightLamp(const Frame& f, bool lit)
	{
		const size_t from = Blocks.size();
		Add(f, {-20, -18, 0}, {20, 18, 50}, Surface::Wood);
		Add(f, {-2, -2, 50}, {2, 2, 72}, Surface::Steel);
		Add(f, {-13, -13, 72}, {13, 13, 96}, lit ? Surface::WarmLight : Surface::White);
		const int set = Dress(from);
		Show(set, PropKind::NightTable, f);
		Show(set, PropKind::TableLamp, Place(f, {0, 0, 50}), lit ? PropPaint::WarmLight : PropPaint::White);
	}

	void AddCandle(const Frame& f, double height)
	{
		const size_t from = Blocks.size();
		Add(f, {-1.6, -1.6, 0}, {1.6, 1.6, height}, Surface::White);
		Add(f, {-0.9, -0.9, height}, {0.9, 0.9, height + 4}, Surface::WarmLight);
		DressAs(from, PropKind::Candle, f, PropPaint::White, {1, 1, (height + 4) / 24.0});
	}

	/** A plate, a glass and cutlery on a table top; the guest sits at -y. */
	void AddCover(const Frame& f)
	{
		const size_t from = Blocks.size();
		Add(f, {-12, -12, 0}, {12, 12, 1.4}, Surface::White);
		Add(f, {-7, -6, 1.4}, {6, 5, 3.6}, Surface::Fabric);
		Add(f, {15, 6, 0}, {21, 12, 14}, Surface::Glass);
		Add(f, {-17, -10, 0}, {-15, 10, 0.6}, Surface::Steel);
		DressAs(from, PropKind::PlaceSetting, f);
	}

	/** A small restaurant table under its cloth, laid for two. */
	void AddCandleTable(const Frame& f, bool knockedOver)
	{
		Add(f, {-42, -42, 72}, {42, 42, 75}, Surface::White);
		Add(f, {-43, -43, 48}, {43, 43, 74}, Surface::White);
		Add(f, {-5, -5, 0}, {5, 5, 72}, Surface::Steel);
		Add(f, {-24, -24, 0}, {24, 24, 3}, Surface::Steel);
		DressAs(Blocks.size() - 4, PropKind::ClothTable, f, PropPaint::Linen);
		AddCandle(Place(f, {4, 2, 75}), 16);
		AddCover(Place(f, {0, -26, 75}));
		AddCover(Place(f, {0, 26, 75}, Pi));
		AddChair(Place(f, {0, -70, 0}, Pi * 0.5), Pose::Upright);
		AddChair(Place(f, {6, 84, 0}, knockedOver ? 0.6 : -Pi * 0.5), knockedOver ? Pose::Back : Pose::Upright);
	}

	/** Four desks around a cross of screens, high enough to crouch behind. The mask says who left the computer on. */
	void AddDeskGroup(const Frame& f, int filled)
	{
		Add(f, {-160, -3, 0}, {160, 3, 142}, Surface::Fabric);
		Add(f, {-3, -84, 0}, {3, 84, 142}, Surface::Fabric);
		for (const double side : {-1.0, 1.0}) // their metal frames
		{
			Show(-1, PropKind::Plank, Place(f, {0, 0, side > 0 ? 142.0 : 3.0}), PropPaint::Steel, {322, 8, 5});
			Show(-1, PropKind::Plank, Place(f, {0, 0, side > 0 ? 142.0 : 3.0}), PropPaint::Steel, {8, 170, 5});
			Show(-1, PropKind::Plank, Place(f, {side * 160, 0, 71}), PropPaint::Steel, {3, 8, 142});
			Show(-1, PropKind::Plank, Place(f, {0, side * 84, 71}), PropPaint::Steel, {8, 3, 142});
		}
		for (int n = 0; n < 4; ++n)
		{
			const double side = n < 2 ? 1.0 : -1.0, x = n % 2 == 0 ? -80.0 : 80.0;
			const Frame desk = Place(f, {x, side * 40, 0}, side > 0 ? 0.0 : Pi);
			if (filled >> n & 1)
			{
				AddWorkplace(desk);
				AddOfficeChair(Place(desk, {n * 9.0 - 12, 62, 0}, n * 0.7 - 0.8));
			}
			else
			{
				Add(desk, {-70, -35, 71}, {70, 35, 74}, Surface::Wood);
				Add(desk, {-68, -33, 0}, {-65, 33, 71}, Surface::Steel);
				Add(desk, {30, -30, 8}, {68, 32, 71}, Surface::White);
				DressAs(Blocks.size() - 3, PropKind::Desk, desk);
				Add(Place(desk, {-20, 4, 74}, 0.3), {-20, -15, 0}, {20, 15, 6}, Surface::White);
			}
		}
	}

	/** Front along x. Somebody got out and ran, or never got in. The model is 0 to 3 for one that still drives and 3 for a burnt one. */
	void AddCar(const Frame& f, Surface body, bool lit, bool doorOpen, double model = -1.0)
	{
		const size_t from = Blocks.size();
		Add(f, {-222, -88, 30}, {222, 88, 88}, body);
		Add(f, {-125, -78, 88}, {92, 78, 138}, Surface::Glass);
		Add(f, {-112, -80, 138}, {78, 80, 144}, body);
		Add(f, {-24, -79, 88}, {-14, 79, 138}, body);
		for (const double x : {-140.0, 140.0})
		{
			Add(f, {x - 32, -91, 0}, {x + 32, 91, 62}, Surface::Asphalt);
		}
		for (const double y : {-68.0, 68.0})
		{
			Add(f, {221, y - 16, 58}, {224, y + 16, 72}, lit ? Surface::WarmLight : Surface::White);
			Add(f, {-224, y - 16, 62}, {-221, y + 16, 74}, lit ? Surface::Ember : Surface::Fabric);
		}
		if (doorOpen)
		{
			Add(Place(f, {76, -88, 0}, -2.0), {0, -3, 34}, {116, 3, 88}, body); // where the opening of the model is
		}
		DressCar(from, f, body, lit, doorOpen, -1.0, model < 0.0 ? Luck(f.Origin) * 3.0 : model);
	}

	/** Which car stands for these boxes. The side is where the door is open. */
	void DressCar(size_t from, const Frame& f, Surface body, bool lit, bool doorOpen, double side, double model)
	{
		static constexpr PropKind Bodies[] = {PropKind::Sedan, PropKind::Hatch, PropKind::Offroad, PropKind::BurntCar};
		static constexpr PropKind Panes[] = {PropKind::SedanWindows, PropKind::HatchWindows, PropKind::OffroadWindows};
		const size_t which = static_cast<size_t>((doorOpen || lit) && model < 3.0 ? 0.0 : model); // the only real one whose door opens and whose lamps shine
		const bool other = Luck(f.Origin, 1) < 0.5;
		const PropPaint paint = body == Surface::White ? (other ? PropPaint::White : PropPaint::CarCream) : body == Surface::Fabric ? PropPaint::CarRed
			: body == Surface::DarkConcrete ? PropPaint::CarBlue : body == Surface::Asphalt ? PropPaint::CarBlack : (other ? PropPaint::CarSilver : PropPaint::CarGreen);
		const int set = Dress(from), panes = SetCount++;
		for (size_t i = from; i < Blocks.size(); ++i)
		{
			if (Blocks[i].Material == Surface::Glass)
			{
				Blocks[i].Prop = panes;
				++SetSizes[panes];
			}
		}
		Show(set, Bodies[which], f, paint);
		if (which == 3)
		{
			Show(panes, PropKind::HatchWindows, Place(f, {0, 0, -2}), PropPaint::CarBlack); // black with soot
			return;
		}
		Show(panes, Panes[which], f, PropPaint::White);
		static constexpr PropKind Left[] = {PropKind::SedanDoor, PropKind::HatchDoor, PropKind::OffroadDoor}, Right[] = {PropKind::SedanDoorRight, PropKind::HatchDoorRight, PropKind::OffroadDoorRight};
		if (!doorOpen || side > 0.0)
		{
			Show(set, Left[which], f, paint);
		}
		if (!doorOpen || side < 0.0)
		{
			Show(set, Right[which], f, paint);
		}
		if (lit)
		{
			Show(set, PropKind::CarLights, Place(f, {0, 0, which == 2 ? 5.0 : -7.0}));
		}
		if (doorOpen)
		{
			const double up = which == 2 ? 9.0 : 0.0; // it stands higher on its wheels
			Show(set, side < 0 ? PropKind::CarDoor : PropKind::CarDoorRight, side < 0 ? Place(f, {76, -87, up}, -2.0) : Place(f, {76, 87, up}, 1.85), paint);
			Show(set, PropKind::CarDoorway, Place(f, {side < 0 ? 0.0 : 62.0, 0, up}, side < 0 ? 0.0 : Pi));
		}
	}

	void AddSofa(const Frame& f, double half)
	{
		const size_t from = Blocks.size();
		Add(f, {-half, 0, 14}, {half, 84, 44}, Surface::Fabric);
		Add(f, {-half, 0, 14}, {half, 28, 84}, Surface::Fabric);
		Add(f, {-half - 12, 0, 14}, {-half, 84, 62}, Surface::Fabric);
		Add(f, {half, 0, 14}, {half + 12, 84, 62}, Surface::Fabric);
		DressAs(from, PropKind::Sofa, f, Cloth(f.Origin), {half / 98.0, 1, 1});
	}

	/** Shelves with goods on both sides, along x. */
	void AddShopShelf(const Frame& f, double half, uint64_t seed)
	{
		const size_t from = Blocks.size();
		Random goods(seed);
		static constexpr Surface Kinds[] = {Surface::White, Surface::Fabric, Surface::DarkConcrete, Surface::Drywall, Surface::Wood};
		Add(f, {-half, -2, 11}, {half, 2, 190}, Surface::Steel);
		Add(f, {-half, -36, 0}, {half, 36, 11}, Surface::White);
		// How high a shelf lies, how far it reaches to either side and how high its goods stand on the average.
		struct Shelf
		{
			double Z, Deep, Goods;
		};
		static constexpr Shelf Shelves[] = {{11, 36, 30}, {52, 32, 74}, {88, 32, 110}, {122, 28, 138}, {154, 26, 177}};
		for (const Shelf& shelf : Shelves)
		{
			if (shelf.Z > 11)
			{
				Add(f, {-half, -shelf.Deep, shelf.Z - 3}, {half, shelf.Deep, shelf.Z}, Surface::White);
			}
			for (const double side : {-1.0, 1.0}) // one row at the front, nothing behind it
			{
				const double middle = side * (shelf.Deep - 7);
				Add(f, {-half + 3, middle - 5, shelf.Z}, {half - 3, middle + 5, shelf.Goods}, Kinds[goods.Index(5)]);
			}
		}
		DressAs(from, PropKind::ShopShelf, f, PropPaint::Mustard, {half / 160.0, 1, 1});
	}

	/** Birch 26. Down one stair and across to the other: straight through between the desks, by the kitchen and copy room, or by the meeting rooms. */
	void BuildOffice()
	{
		constexpr int K = OfficeStorey;
		ClearFloor(Region::Birch, K);
		const Frame g = FloorOf(Region::Birch, K);
		AddWall(g, false, 400, 400, 1175, {{600, 130}});
		AddWall(g, false, 800, 400, 1175, {{800, 130}});
		AddWall(g, false, 800, -1175, 0, {{-850, 130}});
		AddWall(g, true, 250, 806, 1175, {{895, 110}}, Surface::Glass); // the meeting rooms
		AddWall(g, true, -350, 806, 1175, {{1070, 110}}, Surface::Glass);
		AddWall(g, false, -400, 0, 1175, {{900, 130}});
		AddWall(g, false, -400, -1175, -400, {{-650, 130}});
		AddWall(g, true, 400, -1175, -406, {{-600, 130}});
		AddWall(g, true, -400, -1175, -800, {{-985, 130}});
		AddWalk(g, Region::Birch, K, {{600, 600}, {600, 440}, {600, 260}, {540, 0}, {540, -260}, {900, -290}, {900, -500}, {820, -700}, {500, -600}, {250, -600}, {200, -985}, {-200, -985},
			{-540, -985}, {-600, -700}, {-650, -480}, {-650, -290}, {220, 260}, {-90, 240}, {-90, 0}, {-90, -260}, {220, -270}, {-400, -270}, {-400, 260}, {-730, 270}, {-730, 0}, {800, 700}, {800, 960}, {480, 895},
			{110, 895}, {-190, 1000}, {-300, 1070}, {-500, 1070}, {-850, 940}, {-850, 700}, {-740, 500}, {1080, 200}, {1060, 600}, {-1080, -100}, {-1000, 400}});

		Add(g, {-1170, -392, 0}, {1170, 392, 0.6}, Surface::Carpet);
		Add(g, {-1170, 808, 0}, {1170, 1170, 0.6}, Surface::WarmCarpet);
		AddDeskGroup(Place(g, {800, 0, 0}), 0b1110);
		AddDeskGroup(Place(g, {220, 0, 0}), 0b1001);
		AddDeskGroup(Place(g, {-400, 0, 0}), 0b0111);
		AddDeskGroup(Place(g, {-920, 130, 0}), 0b0100);
		// Tall cupboards at the ends of the aisles, to stand behind.
		for (const double x : {30.0, -600.0})
		{
			Add(g, {x - 24, -392, 0}, {x + 24, -308, 196}, Surface::Steel);
			Add(g, {x - 25, -350.8, 6}, {x + 25, -349.2, 190}, Surface::Asphalt);
		}
		Add(g, {440, 330, 0}, {520, 392, 196}, Surface::Steel);
		for (const double x : {800.0, 220.0, -400.0})
		{
			AddCeilingLamp(g, x, -200);
		}
		AddCeilingLamp(g, -90, 240);
		AddCeilingLamp(g, 700, 600);

		// Outside the window is a fire, and the ceiling came down in front of it.
		AddCollapse(g, {1010, -390, 0}, {1170, -180, 0}, 501);
		AddFire(g.ToWorld({1120, -150, 0}), 55);

		// The kitchen: the coffee is still hot.
		Add(g, {560, -1169, 0}, {980, -1108, 86}, Surface::White);
		Add(g, {558, -1170, 86}, {982, -1104, 90}, Surface::Wood);
		ShowUnits(Dress(Blocks.size() - 2), Place(g, {559, -1172, 0}), 422, 66);
		Add(g, {600, -1160, 90}, {640, -1118, 128}, Surface::Asphalt);
		Add(g, {612, -1128, 92}, {628, -1112, 104}, Surface::Glass);
		Add(g, {1090, -1169, 0}, {1160, -1100, 184}, Surface::White);
		for (const double x : {700.0, 720.0, 744.0})
		{
			Add(g, {x, -1132, 90}, {x + 9, -1123, 100}, Surface::White);
		}
		Add(g, {960, -920, 104}, {1040, -840, 108}, Surface::Wood); // a table to stand at
		Add(g, {996, -884, 0}, {1004, -876, 104}, Surface::Steel);
		DressAs(Blocks.size() - 2, PropKind::PedestalTable, Place(g, {1000, -880, 0}), PropPaint::Wood, {0.92, 0.92, 1.44});
		Add(Place(g, {1000, -880, 108}, 0.3), {-22, -16, 0}, {22, 16, 7}, Surface::Wood); // a cake for somebody, one piece gone
		Add(g, {1100, -640, 0}, {1168, -480, 190}, Surface::Steel); // the snack machine
		Add(g, {1099, -630, 40}, {1100.5, -510, 180}, Surface::Light);
		AddPlant(Place(g, {450, -460, 0}), 110);

		// The copy room.
		Add(g, {60, -780, 0}, {150, -690, 112}, Surface::White);
		Add(g, {150, -760, 74}, {186, -712, 77}, Surface::White);
		Add(g, {20, -1168, 0}, {330, -1120, 200}, Surface::Wood);
		for (const double h : {40.0, 84.0, 128.0, 172.0})
		{
			Add(g, {26, -1119.5, h}, {324, -1118, h + 30}, Surface::White);
		}
		Add(g, {-396, -860, 0}, {-250, -808, 110}, Surface::Steel);
		AddLitter(g, {60, -1060, 0}, {360, -480, 0}, 12, 502);

		// The meeting rooms. In one the slide is still up.
		Add(g, {440, 1035, 72}, {1000, 1125, 76}, Surface::Wood);
		Add(g, {500, 1070, 0}, {940, 1090, 72}, Surface::Steel);
		ShowTables(Dress(Blocks.size() - 2), g, {440, 1035, 0}, {1000, 1125, 76});
		for (const double x : {520.0, 700.0, 900.0})
		{
			AddOfficeChair(Place(g, {x, 1000, 0}, x * 0.01));
		}
		Add(g, {1166, 880, 90}, {1169, 1110, 220}, Surface::Light);
		Add(g, {-150, 1080, 72}, {180, 1165, 76}, Surface::Wood);
		Add(g, {-130, 1110, 0}, {160, 1130, 72}, Surface::Steel);
		ShowTables(Dress(Blocks.size() - 2), g, {-150, 1080, 0}, {180, 1165, 76});
		AddOfficeChair(Place(g, {60, 1040, 0}, 2.4));
		AddOfficeChair(OnSide(Place(g, {-20, 860, 26}, 1.0)));
		AddSofa(Place(g, {-1168, 1000, 0}, -Pi * 0.5), 100);
		AddPlant(Place(g, {-460, 860, 0}), 120);
		AddLitter(g, {-1050, 420, 0}, {-60, 780, 0}, 10, 503);

		// The landing, with the coats of a whole department.
		AddLine(g, {1100, 470, 170}, {1100, 730, 170}, 2, Surface::Steel);
		for (int n = 0; n < 6; ++n)
		{
			Add(g, {1090, 486 + n * 40.0, 72}, {1112, 512 + n * 40.0, 166}, n % 3 == 0 ? Surface::Fabric : n % 3 == 1 ? Surface::DarkConcrete : Surface::Asphalt);
			Soften(Blocks.size() - 1);
		}
		AddExtinguisher(OnWall(g, {420, 406, 0}, {0, 1, 0}));
	}

	/** Birch 24. A corridor that can be watched from end to end, and next to it a row of rooms with doors between them. */
	void BuildHotel()
	{
		constexpr int K = HotelStorey;
		ClearFloor(Region::Birch, K);
		const Frame g = FloorOf(Region::Birch, K);
		constexpr double DoorSide = -400, RoomSide = -190, Gallery = 900;
		AddWall(g, false, -800, -1175, -400);
		AddWall(g, false, DoorSide, -1175, -400, {{-650, 130}});
		AddWall(g, false, DoorSide, 0, 1175);
		AddWall(g, false, RoomSide, -1175, Gallery, {{-800, 110}, {-60, 110}, {640, 110}});
		AddWall(g, true, -1169, RoomSide, 60); // the window beside the bridge
		AddWall(g, true, -400, RoomSide, 400, {{270, 110}});
		AddWall(g, true, 400, RoomSide, 400, {{-100, 110}});
		AddWall(g, true, Gallery, RoomSide, 800, {{280, 110}, {600, 130}});
		AddWall(g, false, 400, -1175, 0);
		AddWall(g, false, 400, 400, Gallery, {{640, 110}});
		AddWall(g, false, 800, 400, 1175);
		// Bathrooms make every room a corner to look round.
		AddWall(g, true, -920, RoomSide, 60);
		AddWall(g, false, 60, -1175, -920);
		AddWall(g, true, -150, RoomSide, 60);
		AddWall(g, false, 60, -400, -150);
		AddFlatDoor(OnWall(g, {-914, -10, 0}, {1, 0, 0}), 1, 0.7);
		AddFlatDoor(OnWall(g, {-144, 0, 0}, {1, 0, 0}), -1, 0.2);
		AddWalk(g, Region::Birch, K, {{-600, -600}, {-650, -460}, {-650, -295}, {-1000, -300}, {-800, -295}, {-300, -270}, {-60, -270}, {200, -295}, {480, -320}, {640, -300}, {850, -300}, {1040, -300}, {1040, -120},
			{-800, -100}, {-760, 100}, {-620, 270}, {-440, 270}, {-320, 270}, {-200, 130}, {-60, 100}, {-60, -110}, {200, -60}, {350, -100}, {460, -100}, {640, -110}, {600, 80}, {620, 290}, {820, 280}, {980, 280},
			{1040, 450}, {960, 600}, {640, 460}, {650, 600}, {1050, 720}});

		// The bend by the windows has fallen in.
		AddCollapse(g, {910, 20, 0}, {1170, 190, 0}, 511);
		AddFire(g.ToWorld({1060, 215, 0}), 45);

		// The corridor: numbers, a lamp at every other door, trays, the trolley of whoever was cleaning.
		Add(g, {-1160, -340, 0}, {1000, -250, 0.8}, Surface::Carpet);
		int number = 1;
		for (const double x : {150.0, 480.0, 960.0})
		{
			const Frame door = OnWall(g, {x, DoorSide + 6, 0}, {0, 1, 0});
			AddFlatDoor(door, 1, x > 400 ? 0.0 : 0.25);
			AddDigit(Place(door, {0, 6, 0}), -9, 150, 6, 11, 2);
			AddDigit(Place(door, {0, 6, 0}), 3, 150, 6, 11, number++);
		}
		AddWallLamp(OnWall(g, {300, DoorSide + 6, 0}, {0, 1, 0}), true);
		AddWallLamp(OnWall(g, {760, DoorSide + 6, 0}, {0, 1, 0}), true);
		AddWallLamp(OnWall(g, {-450, RoomSide - 6, 0}, {0, -1, 0}), true);
		AddCeilingLamp(g, 150, -295);
		AddCeilingLamp(g, -900, -295);
		const Frame trolley = Place(g, {-260, -366, 0});
		Add(trolley, {-52, -24, 14}, {52, 24, 18}, Surface::Steel);
		Add(trolley, {-52, -24, 18}, {-30, 24, 98}, Surface::Fabric); // the laundry sack
		Add(trolley, {-28, -22, 18}, {50, 22, 60}, Surface::White);
		Add(trolley, {-28, -24, 62}, {52, 24, 65}, Surface::Steel);
		Add(trolley, {-24, -18, 65}, {10, 18, 96}, Surface::White);
		Add(trolley, {16, -16, 65}, {44, 16, 84}, Surface::Drywall);
		Add(g, {330, -240, 0}, {420, -197, 188}, Surface::Wood); // the linen cupboard, to stand behind
		Add(g, {329, -241, 60}, {421, -239.5, 62}, Surface::Asphalt);
		const Frame tray = Place(g, {760, -376, 0}, 0.1);
		Add(tray, {-26, -16, 0}, {26, 16, 2}, Surface::Steel);
		AddCover(Place(tray, {-6, 0, 2}));
		Add(tray, {8, -12, 2}, {22, 2, 12}, Surface::White);

		const auto painting = [&](const Vec3& at, const Vec3& out, Surface sky, Surface land)
		{
			const Frame frame = OnWall(g, at, out);
			Add(frame, {-46, 0, -30}, {46, 3, 30}, Surface::Wood);
			Add(frame, {-41, 3, -25}, {41, 3.5, 25}, sky);
			Add(frame, {-41, 3.5, -25}, {41, 3.8, -4}, land);
		};
		painting({-1000, 394, 165}, {0, -1, 0}, Surface::White, Surface::DarkConcrete);
		painting({60, 394, 165}, {0, -1, 0}, Surface::Drywall, Surface::Fabric);
		painting({894, 40, 165}, {-1, 0, 0}, Surface::White, Surface::Glass);
		painting({-900, -794, 160}, {0, 1, 0}, Surface::Drywall, Surface::Wood);
		Add(g, {-1160, 70, 0}, {-410, 390, 0.6}, Surface::WarmCarpet);
		Add(g, {-390, 70, 0}, {390, 390, 0.6}, Surface::WarmCarpet);
		Add(g, {410, -180, 0}, {890, 390, 0.6}, Surface::WarmCarpet);

		// Three rooms. In the first the suitcase is packed, in the second somebody was asleep, the third was just being made.
		AddBed(Place(g, {-1000, 394, 0}, Pi), 88, false);
		AddNightLamp(Place(g, {-1115, 368, 0}), true);
		AddNightLamp(Place(g, {-885, 368, 0}), true);
		Add(Place(g, {-1000, 250, 55}, 0.2), {-34, -22, 0}, {34, 22, 20}, Surface::DarkConcrete);
		const Frame packed = Place(Place(g, {-1000, 250, 55}, 0.2), {0, 22, 10});
		DressAs(Blocks.size() - 1, PropKind::Suitcase, {packed.Origin, packed.X, packed.Z, packed.Y * -1.0}, PropPaint::Fabric, {1, 0.76, 0.78});
		Add(g, {-480, -180, 0}, {-410, 60, 74}, Surface::Wood);
		Add(g, {-436, -150, 80}, {-430, -40, 142}, Surface::Asphalt);
		Add(g, {-1172, 100, 6}, {-1166, 160, 300}, Surface::White);

		AddBed(Place(g, {60, 394, 0}, Pi), 88, true);
		AddNightLamp(Place(g, {-60, 368, 0}), true);
		AddShoe(Place(g, {-40, 160, 0}, 0.4), Surface::Asphalt);
		AddShoe(OnSide(Place(g, {-12, 130, 5}, 1.7)), Surface::Asphalt);
		Add(g, {250, 330, 0}, {392, 394, 74}, Surface::Wood);
		Add(g, {270, 386, 80}, {380, 391, 142}, Surface::Asphalt);
		Add(g, {271, 385, 82}, {379, 386, 140}, Surface::Light); // the television runs on
		Add(g, {180, 100, 13}, {250, 174, 42}, Surface::Fabric);
		Add(g, {186, 144, 42}, {244, 170, 86}, Surface::Fabric);
		DressAs(Blocks.size() - 2, PropKind::Armchair, Place(g, {215, 100, 0}), PropPaint::Olive, {0.88, 1.06, 0.97});

		AddBed(Place(g, {894, 40, 0}, Pi * 0.5), 88, false);
		AddNightLamp(Place(g, {870, 160, 0}), false);
		Add(g, {420, 160, 0}, {490, 380, 74}, Surface::Wood);
		Add(g, {410, 200, 80}, {416, 330, 146}, Surface::Asphalt);
		AddChair(Place(g, {520, 180, 0}, 2.2), Pose::Side);
		for (int n = 0; n < 3; ++n)
		{
			Add(g, {430, 170 + n * 26.0, 74}, {470, 192 + n * 26.0, 82 + n * 3.0}, Surface::White);
		}

		// The landing: the lift, two chairs and a table with this morning's papers.
		AddSofa(Place(g, {-1168, -600, 0}, -Pi * 0.5), 90);
		Add(g, {-1040, -650, 36}, {-960, -560, 40}, Surface::Wood);
		Add(g, {-1010, -615, 0}, {-990, -595, 36}, Surface::Wood);
		DressAs(Blocks.size() - 2, PropKind::PedestalTable, Place(g, {-1000, -605, 0}), PropPaint::Wood, {0.95, 0.95, 0.533});
		Add(Place(g, {-1000, -610, 40}, 0.3), {-14, -20, 0}, {14, 20, 1.5}, Surface::White);
		AddPlant(Place(g, {-1110, -460, 0}), 130);
		AddCeilingLamp(g, -700, -600);
		AddCeilingLamp(g, 700, 600);
		AddPlant(Place(g, {450, 450, 0}), 120);
		AddLitter(g, {-900, -350, 0}, {900, -240, 0}, 10, 512);
	}

	/** Birch 22. Two flats knocked into the way: dinner in one, a child's bedroom in the other. */
	void BuildFlats()
	{
		constexpr int K = FlatsStorey;
		ClearFloor(Region::Birch, K, Birch.ToWorld(Spot(4, 3, K, 125, 120))); // the luggage stays
		const Frame g = FloorOf(Region::Birch, K);
		AddWall(g, false, 400, 400, 1175, {{580, 110}});
		AddWall(g, false, 800, 400, 1175, {{640, 130}}); // the way out from below the hanging slab
		AddWall(g, true, 876, 400, 800);
		AddWall(g, true, 250, -800, 400, {{-600, 100}, {60, 110}});
		AddWall(g, false, -794, 0, 250);
		AddWall(g, false, -200, 250, 1175, {{390, 100}, {980, 110}});
		AddWall(g, true, 640, -700, -200, {{-560, 100}});
		AddWall(g, false, -700, 250, 1175, {{800, 100}});
		AddWall(g, true, 0, -400, 400, {{-250, 120}});
		AddWall(g, false, 400, -1175, 0, {{-850, 120}});
		AddWall(g, false, -400, -1175, -400, {{-700, 120}});
		AddWall(g, true, -400, -1175, -800, {{-985, 120}});
		AddWalk(g, Region::Birch, K, {{640, 600}, {580, 460}, {580, 330}, {580, 60}, {330, 60}, {190, 60}, {390, -130}, {390, -290}, {470, -540}, {580, -560}, {700, -560}, {900, -400}, {980, -270}, {980, -120}, {620, -120},
			{310, -600}, {190, -600}, {125, -250}, {60, -250}, {-480, -985}, {-600, -760}, {-620, -560}, {-700, -460}, {-700, -330}, {-640, -260}, {-300, -260}, {-60, -250}, {-300, 120}, {-250, 270},
			{-760, 220}, {-850, 340}, {-850, 470}, {-700, 600}, {-350, 700}, {-150, 950}, {-800, 950}, {1060, 160}, {980, 330}});

		// Dinner. Five chairs, one of them on the floor, and the candles have hardly burnt down.
		Add(g, {260, -190, 0}, {1165, 390, 1}, Surface::Wood);
		const Frame table = Place(g, {830, 110, 1}, 0.0);
		Add(table, {-115, -48, 72}, {115, 48, 77}, Surface::Wood);
		for (const double x : {-104.0, 98.0})
		{
			Add(table, {x, -40, 0}, {x + 6, -34, 72}, Surface::Wood);
			Add(table, {x, 34, 0}, {x + 6, 40, 72}, Surface::Wood);
		}
		ShowTables(Dress(Blocks.size() - 5), table, {-115, -48, 0}, {115, 48, 77});
		for (const double x : {-65.0, 25.0})
		{
			AddCover(Place(table, {x, -32, 77}));
			AddCover(Place(table, {x + 10, 32, 77}, Pi));
		}
		AddCover(Place(table, {95, 0, 77}, Pi * 0.5));
		Add(table, {-30, -10, 77}, {2, 14, 92}, Surface::Steel); // the roast, and bread
		Add(table, {-24, -5, 92}, {-4, 9, 97}, Surface::Wood);
		Add(table, {48, -8, 77}, {74, 8, 85}, Surface::Wood);
		Add(table, {-52, -4, 77}, {-45, 3, 104}, Surface::Glass);
		AddCandle(Place(table, {14, 2, 77}), 22);
		AddCandle(Place(table, {-38, 4, 77}), 19);
		AddChair(Place(g, {760, 26, 1}, Pi * 0.5), Pose::Upright);
		AddChair(Place(g, {862, 20, 1}, Pi * 0.5 + 0.3), Pose::Upright);
		AddChair(Place(g, {775, 196, 1}, -Pi * 0.5), Pose::Upright);
		AddChair(Place(g, {890, 240, 1}, 0.8), Pose::Back);
		AddChair(Place(g, {1000, 112, 1}, Pi), Pose::Upright);
		Add(Place(g, {700, 210, 1}, 0.9), {-16, -22, 0}, {16, 22, 2}, Surface::White); // a napkin, and a doll
		Add(OnBack(Place(g, {650, 170, 4}, 0.4)), {-3, -4, 0}, {3, 4, 26}, Surface::Fabric);
		AddSofa(Place(g, {700, -192, 1}), 92);
		Add(g, {1130, -60, 1}, {1168, 60, 60}, Surface::Wood);
		Add(g, {1146, -58, 64}, {1150, 58, 130}, Surface::Asphalt);
		Add(g, {1144, -55, 67}, {1146, 55, 127}, Surface::Light);
		Add(g, {260, 200, 1}, {300, 390, 190}, Surface::Wood); // the bookcase beside the door
		Add(g, {300, 206, 100}, {303, 384, 130}, Surface::Fabric);
		Add(g, {300, 206, 146}, {303, 340, 174}, Surface::White);
		DressAs(Blocks.size() - 3, PropKind::Bookcase, Place(g, {260, 295, 1}, -Pi * 0.5), PropPaint::Wood, {1.46, 1.35, 1});
		AddCeilingLamp(g, 830, 110, false, Surface::WarmLight);
		AddPlant(Place(g, {1110, 340, 1}), 100);

		// The kitchen, where something is still on the hob, and the bathroom between it and the hall.
		Add(g, {1105, -690, 0}, {1168, -330, 86}, Surface::White);
		Add(g, {1102, -692, 86}, {1169, -328, 90}, Surface::Wood);
		ShowUnits(Dress(Blocks.size() - 2), Place(g, {1170, -691, 0}, Pi * 0.5), 362, 66);
		Add(g, {1112, -480, 90}, {1160, -420, 91}, Surface::Asphalt);
		Add(g, {1118, -468, 91}, {1142, -444, 106}, Surface::Steel);
		DressAs(Blocks.size() - 1, PropKind::Pot, Place(g, {1130, -456, 91}));
		Add(g, {1140, -474, 91}, {1154, -460, 91.6}, Surface::Ember);
		Add(g, {930, -692, 0}, {1000, -625, 184}, Surface::White);
		Add(g, {648, -400, 0}, {700, -210, 92}, Surface::White);
		ShowUnits(Dress(Blocks.size() - 1), Place(g, {646, -210, 0}, -Pi * 0.5), 190, 56);
		Add(g, {654, -330, 92}, {690, -290, 112}, Surface::Wood);
		Add(g, {258, -400, 0}, {330, -230, 56}, Surface::White); // the bath
		DressAs(Blocks.size() - 1, PropKind::Bathtub, Place(g, {294, -315, 0}));
		Add(g, {266, -392, 50}, {322, -238, 57}, Surface::Glass);
		Add(g, {560, -300, 0}, {630, -230, 84}, Surface::White);
		DressAs(Blocks.size() - 1, PropKind::Washstand, Place(g, {595, -265, 0}));
		AddCeilingLamp(g, 880, -450);

		// Behind the kitchen everything burns.
		AddCollapse(g, {730, -900, 0}, {900, -715, 0}, 521);
		AddFire(g.ToWorld({980, -980, 0}), 90);
		AddFire(g.ToWorld({560, -980, 0}), 75);

		// The hall between the flats.
		AddWallLamp(OnWall(g, {244, -300, 0}, {-1, 0, 0}), true);
		AddExtinguisher(OnWall(g, {6, 200, 0}, {1, 0, 0}));
		const Frame pram = Place(g, {60, -760, 0}, 1.2);
		Add(pram, {-34, -19, 40}, {30, 19, 64}, Surface::Fabric);
		Add(pram, {-37, -20, 64}, {-6, 20, 92}, Surface::Fabric);
		Add(pram, {-30, -19, 0}, {26, 19, 22}, Surface::Asphalt);
		DressAs(Blocks.size() - 3, PropKind::Pram, pram, PropPaint::Olive);
		AddLitter(g, {20, -760, 0}, {230, 350, 0}, 9, 522);
		DropSlab(K - 1, 400, -400);

		// The other flat: a bookcase divides the room, and one can lean round both ends of it.
		Add(g, {-560, -120, 0}, {-520, 150, 192}, Surface::Wood);
		for (const double h : {10.0, 56.0, 102.0, 148.0})
		{
			Add(g, {-562, -112, h}, {-518, 60 + h * 0.4, h + 30}, h > 50 && h < 110 ? Surface::White : Surface::Fabric);
		}
		const int divider = Dress(Blocks.size() - 5);
		for (const double y : {-52.5, 82.5})
		{
			Show(divider, PropKind::Bookcase, Place(g, {-540, y, 0}, -Pi * 0.5), PropPaint::Wood, {1.03, 0.68, 1.01});
			Show(divider, PropKind::Bookcase, Place(g, {-540, y, 0}, Pi * 0.5), PropPaint::Wood, {1.03, 0.68, 1.01});
		}
		AddSofa(Place(g, {-1165, 60, 0}, -Pi * 0.5), 105);
		Add(g, {-1010, -30, 34}, {-930, 130, 38}, Surface::Wood);
		Add(g, {-1000, -20, 0}, {-940, 120, 34}, Surface::Wood);
		ShowTables(Dress(Blocks.size() - 2), g, {-1010, -30, 0}, {-930, 130, 38});
		Add(g, {-985, 30, 38}, {-955, 60, 40}, Surface::White);
		AddNightLamp(Place(g, {-1130, 230, 0}), true);
		Add(g, {-480, 330, 0}, {-60, 392, 78}, Surface::Wood); // a sideboard with photographs
		const int sideboard = Dress(Blocks.size() - 1);
		for (int n = 0; n < 4; ++n)
		{
			Show(sideboard, PropKind::Sideboard, Place(g, {-427.5 + n * 105.0, 361, 0}), PropPaint::Wood, {105 / 90.0, 62 / 45.0, 78 / 75.0});
		}
		for (const double x : {-430.0, -360.0, -200.0})
		{
			Add(Sloped(g, {x, 370, 78}, Pi * 0.5, 0.2), {-1, -11, 0}, {1, 11, 28}, Surface::White);
		}
		AddCeilingLamp(g, -300, 0, false, Surface::WarmLight);
		Add(g, {-460, -60, 0}, {-120, 200, 1}, Surface::Carpet);

		// The bedroom, with a tent of blankets in it. The gun was on top of the wardrobe.
		AddBed(Place(g, {-1168, 660, 0}, -Pi * 0.5), 88, true);
		AddNightLamp(Place(g, {-1140, 800, 0}), true);
		Add(g, {-950, 520, 0}, {-640, 860, 1}, Surface::Drywall);
		Add(g, {-560, 410, 0}, {-300, 470, 206}, Surface::Wood);
		Add(g, {-432, 470, 6}, {-428, 471, 200}, Surface::Asphalt);
		Add(Sloped(g, {-560, 1010, 0}, 0.0, 0.0), {-70, -2, 0}, {70, 2, 4}, Surface::Wood);
		Add(OnWall(g, {-560, 1140, 0}, {0, -1, 0}), {-90, 0, 0}, {90, 4, 120}, Surface::White);
		Add(Sloped(g, {-560, 1075, 118}, Pi * 0.5, -1.05), {0, -85, 0}, {4, 85, 128}, Surface::Fabric);
		Add(g, {-640, 1090, 0}, {-480, 1138, 14}, Surface::White);
		Add(g, {-566, 1104, 14}, {-552, 1118, 26}, Surface::WarmLight); // a night light
		AddLitter(g, {-900, 500, 0}, {-400, 950, 0}, 8, 523);
	}

	/** Birch 20. Every table is laid and every candle burns, and where the western windows were is another tower. */
	void BuildRestaurant()
	{
		constexpr int K = RestaurantStorey;
		ClearFloor(Region::Birch, K);
		const Frame g = FloorOf(Region::Birch, K);
		AddWall(g, false, 400, 400, 1175, {{600, 130}});
		AddWall(g, false, 800, -400, 0); // from 0 to 400 the wall of the stairs stands there already
		AddWall(g, false, 800, 400, 1175);
		// The kitchen stands in the middle: the guests' tables on both sides of it, and a short cut through it.
		AddWall(g, false, -40, 330, 850, {{460, 120}});
		AddWall(g, false, -520, 330, 850, {{720, 120}});
		AddWall(g, true, 330, -520, -40);
		AddWall(g, true, 850, -520, -40);
		AddWalk(g, Region::Birch, K, {{640, 600}, {600, 460}, {600, 330}, {600, 60}, {930, 60}, {930, -250}, {930, -560}, {930, -800}, {262, 60}, {262, -280}, {262, -600}, {600, -600}, {460, 40}, {460, -110}, {600, -280}, {720, -440}, {720, -600},
			{20, 60}, {20, -340}, {-200, -330}, {-220, 60}, {-240, 330}, {60, 330}, {330, 330}, {900, 330}, {1080, 600}, {-150, 600}});

		// Where Cedar came through: the edge of the floor, heaped high enough that nobody walks off it.
		Random torn(531);
		for (int n = 0; n < 10; ++n)
		{
			const double y = -370 + n * 160.0;
			Add(Sloped(g, {-368 + torn.Range(-8, 8), y, 22}, torn.Range(-0.2, 0.2), torn.Range(-0.2, 0.2)), {-32, -torn.Range(78, 95), -26}, {32, torn.Range(78, 95), torn.Range(30, 58)}, n % 4 == 0 ? Surface::DarkConcrete : Surface::Rubble);
		}
		for (const double y : {-250.0, 80.0, 330.0})
		{
			AddLine(g, {-360, y, 60}, {-450, y + 60, 130}, 1.2, Surface::Steel);
		}
		AddFire(g.ToWorld({-340, -200, 0}), 35);

		Add(g, {-330, -390, 0}, {324, 394, 0.6}, Surface::Wood); // boards, but not in the kitchen
		Add(g, {856, -740, 0}, {1170, 394, 0.6}, Surface::Wood);
		Add(g, {330, -34, 0}, {850, 394, 0.6}, Surface::Wood);
		static constexpr double Tables[][3] = {{120, -150, 0}, {-120, -140, 1}, {-90, 200, 0}, {140, 200, 0}, {420, 200, 0}, {1080, 200, 1}, {1085, -90, 0}, {1085, -400, 0}, {120, -640, 0}, {440, -700, 1}, {1090, -700, 0}};
		for (const auto& t : Tables)
		{
			AddCandleTable(Place(g, {t[0], t[1], 0}, t[2] > 0.5 ? 0.3 : 0.0), t[2] > 0.5);
		}
		// Benches back to back are for crouching, the wine shelves for standing.
		Add(g, {-10, 70, 0}, {10, 330, 118}, Surface::Wood);
		Add(g, {-13, 68, 118}, {13, 332, 122}, Surface::Fabric);
		Add(g, {990, -250, 0}, {1168, -234, 118}, Surface::Wood);
		Add(g, {988, -253, 118}, {1169, -231, 122}, Surface::Fabric);
		Add(g, {700, 250, 0}, {740, 393, 200}, Surface::Wood);
		Add(g, {560, -790, 0}, {800, -750, 200}, Surface::Wood);
		for (const double h : {40.0, 100.0, 160.0})
		{
			Add(g, {698, 256, h}, {742, 388, h + 10}, Surface::DarkConcrete);
			Add(g, {566, -792, h}, {794, -748, h + 10}, Surface::DarkConcrete);
		}

		// The desk where one waited to be seated, with the book still open.
		Add(g, {490, 300, 0}, {550, 360, 108}, Surface::Wood);
		Add(Place(g, {520, 330, 108}, 0.2), {-15, -22, 0}, {15, 22, 2}, Surface::White);
		Add(g, {494, 304, 108}, {502, 312, 122}, Surface::WarmLight);
		AddCeilingLamp(g, 620, 600);
		AddCeilingLamp(g, 120, -20, false, Surface::WarmLight);
		AddCeilingLamp(g, 1000, -20, true, Surface::WarmLight);
		AddCeilingLamp(g, 600, -660, false, Surface::WarmLight);

		// The kitchen: steel, steam and a knife stopped halfway through an onion.
		Add(g, {337, -513, 0}, {600, -450, 88}, Surface::Steel);
		for (const double x : {380.0, 460.0, 540.0})
		{
			Add(g, {x - 14, -500, 88}, {x + 14, -472, 110}, Surface::Steel);
			DressAs(Blocks.size() - 1, PropKind::Pot, Place(g, {x, -486, 88}), PropPaint::White, {1.1, 1.1, 1.4});
			Add(g, {x - 10, -466, 88}, {x + 10, -458, 89}, Surface::Ember);
		}
		Add(g, {337, -513, 200}, {600, -440, 250}, Surface::Steel); // the hood
		Add(g, {540, -200, 0}, {760, -140, 88}, Surface::Steel);
		Add(g, {560, -190, 88}, {610, -155, 91}, Surface::Wood);
		Add(g, {578, -180, 91}, {588, -170, 98}, Surface::White);
		Add(g, {780, -510, 0}, {843, -200, 196}, Surface::Steel); // the cold store
		Add(g, {337, -400, 0}, {380, -180, 190}, Surface::Steel);
		AddCeilingLamp(g, 600, -300);

		// The corner beyond the last table burns.
		AddFire(g.ToWorld({1100, -1080, 0}), 60);
		AddLitter(g, {40, -700, 0}, {1100, 350, 0}, 14, 533);
		// Whoever sat here pushed the table over.
		const Frame turned = OnSide(Place(g, {840, 190, 42}, -0.3));
		Add(turned, {-62, -42, 0}, {62, 42, 5}, Surface::Wood);
		Add(turned, {-5, -5, 5}, {5, 5, 66}, Surface::Steel);
		DressAs(Blocks.size() - 2, PropKind::PedestalTable, TopDown(Place(turned, {0, 0, 70})), PropPaint::Wood, {1.3, 0.93, 0.933});
		DropSlab(K - 1, 0, 800);
	}

	/** Birch 13. Everything else in the city is dark, but these fans still run. */
	void BuildServerRoom()
	{
		constexpr int K = ServerStorey;
		ClearFloor(Region::Birch, K);
		const Frame g = FloorOf(Region::Birch, K);
		AddWall(g, false, 400, 400, 1175, {{620, 120}});
		AddWall(g, false, 800, 400, 1175);
		AddWall(g, true, -150, -400, 400, {{-135, 120}, {105, 120}}, Surface::DarkConcrete);
		AddWall(g, false, -400, 0, 1175, {{1000, 120}}, Surface::DarkConcrete);
		AddWall(g, false, -400, -1175, -400, {{-700, 120}});
		AddWall(g, true, -400, -1175, -800, {{-985, 120}});
		AddWall(g, false, 400, -1175, 0, {{-850, 120}});
		AddWalk(g, Region::Birch, K, {{640, 600}, {620, 460}, {620, 332}, {1080, 332}, {1080, 105}, {1080, -135}, {1080, -340}, {620, 105}, {405, 332}, {405, 105}, {405, -135}, {60, 332}, {60, 105}, {60, -135}, {-90, 332}, {-90, 105},
			{-90, -135}, {-215, 105}, {-215, -135}, {620, -135}, {620, -345}, {405, -345}, {-90, -345}, {1000, -470}, {960, -700}, {960, -960}, {560, -1050}, {200, -1050}, {-200, -985}, {-460, -985}, {-600, -700}, {-700, -460}, {-700, -340},
			{-400, 0}, {-400, 220}, {-700, 250}, {-1000, 60}, {-1000, 300}, {-850, 340}, {-850, 470}, {-700, 700}, {-200, 700}, {-150, 950}, {-1000, -200}, {-700, -120}});

		// Three rows with a gap in the middle: two long aisles, and corners everywhere.
		Random blink(541);
		for (const double y : {222.0, -15.0, -245.0})
		{
			for (int n = 0; n < 8; ++n)
			{
				const double x = n < 4 ? -40 + n * 95.0 : 470 + (n - 4) * 125.0, w = n < 4 ? 92 : 122;
				if (n == 6 && y < -200)
				{
					continue; // taken out for repair
				}
				const size_t from = Blocks.size();
				Add(g, {x, y - 46, 0}, {x + w, y + 46, 208}, Surface::Asphalt);
				for (const double side : {-1.0, 1.0})
				{
					Add(g, {x + 8, y + side * 46.6 - 0.6, 14}, {x + w - 8, y + side * 46.6 + 0.6, 196}, Surface::DarkConcrete);
					const double h = 30 + blink.Index(9) * 18.0;
					Add(g, {x + 14, y + side * 47.4 - 0.5, h}, {x + 16.5, y + side * 47.4 + 0.5, h + 44}, blink.Chance(0.8) ? Surface::Light : Surface::Ember);
				}
				DressAs(from, PropKind::ServerRack, Place(g, {x + w * 0.5, y, 0}), PropPaint::White, {w / 92.0, 1, 1});
			}
			Add(g, {-40, y - 30, 290}, {970, y + 30, 296}, Surface::Steel); // the cable tray
		}
		AddLine(g, {700, 0, 292}, {735, -238, 150}, 1.4, Surface::Asphalt);
		// A technician's laptop on a crate, in the row he was working on.
		AddCrate(Place(g, {810, -262, 0}));
		Add(g, {792, -274, 34}, {826, -250, 36}, Surface::Asphalt);
		DressAs(Blocks.size() - 1, PropKind::Laptop, Place(g, {809, -262, 34}, -Pi * 0.5), PropPaint::White, {0.72, 1.4, 1});
		Add(Sloped(g, {792, -262, 36}, 0.0, 0.2), {0, -12, 0}, {1, 12, 22}, Surface::Light);
		AddCeilingLamp(g, 640, 600);
		AddCeilingLamp(g, 405, 105, true);
		AddCeilingLamp(g, 1080, -20, true);

		// The batteries burn. Past them is the way round.
		for (int n = 0; n < 4; ++n)
		{
			const double x = 120 + n * 150.0;
			Add(g, {x, -760, 0}, {x + 110, -680, 170}, n == 1 ? Surface::DarkConcrete : Surface::Steel);
			if (n == 1)
			{
				DressAs(Blocks.size() - 1, PropKind::Cupboard, Place(g, {x + 55, -720, 0}, Pi), PropPaint::DarkConcrete, {110 / 90.0, 1.6, 0.85}); // black from the fire, otherwise like the others
			}
			Add(g, {x + 10, -761, 120}, {x + 100, -759.5, 140}, n == 3 ? Surface::Light : Surface::Asphalt);
		}
		AddFire(g.ToWorld({330, -640, 0}), 70);
		AddCollapse(g, {20, -640, 0}, {200, -440, 0}, 542);
		AddWall(g, true, 760, -1175, -820);
		AddCeilingLamp(g, 980, -700, true);
		Add(g, {480, -1168, 0}, {720, -1118, 190}, Surface::Steel);

		// The security desk and the gates in front of the way out.
		Add(g, {-720, 10, 0}, {-470, 70, 74}, Surface::White);
		Add(g, {-730, 0, 0}, {-460, 10, 112}, Surface::Wood);
		DressAs(Blocks.size() - 2, PropKind::GuardDesk, Place(g, {-595, 0, 0}));
		for (const double x : {-710.0, -640.0}) // the pictures of the cameras
		{
			Add(g, {x - 1.5, 19, 78.5}, {x + 61.5, 23, 111.5}, Surface::Asphalt);
			Add(g, {x, 23, 80}, {x + 60, 23.6, 110}, Surface::Light);
			Add(g, {x + 26, 19, 74}, {x + 34, 22, 78.5}, Surface::Asphalt);
		}
		AddOfficeChair(Place(g, {-600, 140, 0}, 2.8));
		for (const double y : {-300.0, -20.0, 180.0})
		{
			Add(g, {-900, y - 12, 0}, {-780, y + 12, 104}, Surface::Steel);
			DressAs(Blocks.size() - 1, PropKind::SpeedGate, Place(g, {-840, y, 0}), PropPaint::CarSilver);
			Add(g, {-895, y - 1.2, 103}, {-865, y + 1.2, 104.6}, y < -200 ? Surface::Ember : Surface::Light); // a strip in the lid says who may pass
		}
		Add(g, {-330, 300, 0}, {-160, 392, 190}, Surface::Steel); // lockers
		AddPlant(Place(g, {-1090, 330, 0}), 130);
		AddCeilingLamp(g, -500, -120);
		AddCeilingLamp(g, -950, -190, true);

		// The night shift's room.
		AddFoldingTable(Place(g, {-500, 560, 0}, 0.1));
		Add(g, {-530, 545, 74}, {-498, 575, 78}, Surface::Drywall); // pizza
		AddChair(Place(g, {-500, 630, 0}, -1.4), Pose::Upright);
		AddChair(Place(g, {-590, 480, 0}, 0.4), Pose::Side);
		AddSofa(Place(g, {-700, 1168, 0}, Pi), 100);
		AddCeilingLamp(g, -500, 700);
		AddLitter(g, {-1050, -350, 0}, {-200, 330, 0}, 9, 543);
	}

	/** Cedar 10. The counter was bolted to the floor and everything that was not lies along the lower wall. */
	void BuildBar()
	{
		constexpr int K = BarStorey;
		Stage = Moment::After;
		ClearFloor(Region::Wreck, K);
		const Frame g = FloorOf(Region::Wreck, K);
		AddWall(g, true, 60, 130, 740);
		AddWall(g, false, 740, -330, 60);
		AddWall(g, false, 130, -120, 60);
		AddWall(g, true, 860, 250, 700);
		AddWall(g, true, -400, 560, 1175, {{960, 170}});
		AddWall(g, false, 0, 100, 400, {}, Surface::Drywall);
		AddWalk(g, Region::Wreck, K, {{600, 1000}, {200, 1000}, {-150, 960}, {-340, 960}, {-460, 960}, {-600, 800}, {-600, 480}, {-600, 200}, {-300, 480}, {-300, 200}, {-290, 668}, {-160, 668}, {-50, 668}, {-50, 500}, {-240, 60}, {-20, 60}, {200, 80}, {250, 400}, {230, 740}, {1000, 900}, {1000, 500}, {1000, 100},
			{820, -120}, {500, -120}, {100, -160}, {-200, -160}, {-300, 0}, {-600, -220}, {-980, -220}, {200, -600}, {-200, -600}, {600, -600}});

		// Counter, shelves behind it, the last lamps above it hanging plumb.
		Add(g, {-190, 220, 0}, {-130, 600, 108}, Surface::Wood);
		Add(g, {-204, 210, 108}, {-120, 610, 114}, Surface::DarkConcrete);
		Add(g, {-196, 220, 18}, {-192, 600, 22}, Surface::Steel);
		DressAs(Blocks.size() - 3, PropKind::BarCounter, Place(g, {-160, 410, 0}, -Pi * 0.5), PropPaint::Wood, {0.921, 1, 1});
		Random bottles(551);
		for (const double h : {90.0, 135.0, 180.0})
		{
			Add(g, {16, 230, h}, {54, 640, h + 4}, Surface::Wood);
			for (int n = 0; n < 26; ++n) // the row at the back was wedged in
			{
				const Vec3 at{25, 240 + n * 15.4, h + 4};
				if (Luck(at) < 0.8)
				{
					static constexpr PropPaint Drinks[] = {PropPaint::BottleGreen, PropPaint::BottleBrown, PropPaint::Glass, PropPaint::CarBlack, PropPaint::Mustard};
					Show(-1, PropKind::Bottle, Place(g, at), Drinks[static_cast<size_t>(Luck(at, 1) * 5.0)], {1.1, 1.1, 0.9 + 0.35 * Luck(at, 2)});
				}
			}
			for (int n = 0; n < 5; ++n)
			{
				const double y = 250 + n * 78.0 + bottles.Range(-20, 20);
				Add(g, {42, y, h + 4}, {50, y + 9, h + 32}, n % 3 == 0 ? Surface::DarkConcrete : Surface::Glass);
			}
		}
		for (const double y : {280.0, 410.0, 540.0})
		{
			Frame lamp;
			lamp.Origin = g.ToWorld({-160, y, 334});
			Add(lamp, {-0.8, -0.8, -95}, {0.8, 0.8, 0}, Surface::Asphalt);
			Add(lamp, {-13, -13, -115}, {13, 13, -95}, Surface::WarmLight);
			DressAs(Blocks.size() - 2, PropKind::PendantLamp, lamp, PropPaint::WarmLight);
		}
		// A pool table stopped against the wall below it, the balls in its lowest corner.
		const Frame pool = Place(g, {745, -560, 0}, Pi * 0.5 + 0.06);
		Add(pool, {-130, -72, 69}, {130, 72, 87}, Surface::Wood);
		Add(pool, {-118, -60, 86.5}, {118, 60, 87.5}, Surface::DarkConcrete);
		for (const double x : {-93.0, 93.0})
		{
			Add(pool, {x - 9, -58, 0}, {x + 9, 58, 69}, Surface::Wood); // two legs with a board between them
		}
		DressAs(Blocks.size() - 4, PropKind::PoolTable, pool, PropPaint::CarGreen);
		for (int n = 0; n < 7; ++n)
		{
			Add(pool, {60 + n % 4 * 8.0, -56 + n / 4 * 8.0, 85}, {66 + n % 4 * 8.0, -50 + n / 4 * 8.0, 91}, n % 3 == 0 ? Surface::White : n % 3 == 1 ? Surface::Fabric : Surface::Asphalt);
			Soften(Blocks.size() - 1);
		}
		// Tables, stools, glasses and people's coats, all of it at the lower wall.
		for (int n = 0; n < 7; ++n) // further on is the way in
		{
			const double x = 1110 - bottles.Range(0, 60), y = 200 + n * 95.0;
			const Frame heap = Sloped(g, {x, y, 30}, bottles.Range(0, Pi), bottles.Range(-0.6, 0.6));
			if (n % 3 == 0)
			{
				Add(heap, {-45, -45, 0}, {45, 45, 5}, Surface::Wood);
				Add(heap, {-4, -4, 5}, {4, 4, 70}, Surface::Steel);
				DressAs(Blocks.size() - 2, PropKind::PedestalTable, TopDown(Place(heap, {0, 0, 75})), PropPaint::Wood);
				Show(-1, PropKind::Stool, Place(OnBack(Place(heap, {30, 40, -8}, 1.0)), {0, 0, 0}));
			}
			else if (n % 3 == 1)
			{
				AddChair(heap, Pose::Side);
			}
			else
			{
				Add(heap, {-40, -26, -10}, {38, 30, 4}, Surface::Fabric);
				Soften(Blocks.size() - 1);
			}
		}
		for (int n = 0; n < 14; ++n)
		{
			const Vec3 at{1168 - bottles.Range(8, 90), bottles.Range(130, 790), 3};
			Add(Place(g, at, bottles.Range(0, Pi)), {-14, -4, -3}, {14, 4, 5}, n % 2 == 0 ? Surface::Glass : Surface::DarkConcrete);
		}
		// Benches along the wall that is up now: they were screwed down.
		for (const double y : {-640.0, -860.0})
		{
			Add(g, {-1160, y - 90, 0}, {-1105, y + 90, 46}, Surface::Fabric);
			Add(g, {-1172, y - 90, 46}, {-1150, y + 90, 110}, Surface::Fabric);
			DressAs(Blocks.size() - 2, PropKind::Sofa, Place(g, {-1172, y, 0}, -Pi * 0.5), PropPaint::Fabric, {0.82, 0.79, 1.3});
			Add(g, {-1040, y - 45, 70}, {-960, y + 45, 75}, Surface::Wood);
			Add(g, {-1008, y - 8, 0}, {-992, y + 8, 70}, Surface::Steel);
			DressAs(Blocks.size() - 2, PropKind::PedestalTable, Place(g, {-1000, y, 0}), PropPaint::Wood, {0.95, 0.95, 1});
		}
		Add(g, {-460, 250, 0}, {-420, 440, 122}, Surface::Wood); // a bench end, chest high
		AddFire(g.ToWorld({330, 200, 0}), 50);
		AddCeilingLamp(g, -300, 860);
		AddCeilingLamp(g, 900, -120, true);
		Stage = Moment::Always;
	}

	/** Cedar 6. Shelves that fell against each other like dominoes, with room to crawl between and to look round. */
	void BuildShop()
	{
		constexpr int K = ShopStorey;
		Stage = Moment::After;
		ClearFloor(Region::Wreck, K);
		const Frame g = FloorOf(Region::Wreck, K);
		AddWall(g, true, -380, 330, 1175, {{990, 180}});
		AddWall(g, false, 60, -300, 330);
		AddWall(g, true, 850, 200, 700);
		AddWalk(g, Region::Wreck, K, {{600, 1000}, {250, 1010}, {-100, 1010}, {-300, 990}, {-460, 990}, {-600, 750}, {-600, 450}, {-600, 200}, {-440, 180}, {-300, 180}, {0, 160}, {250, 170}, {400, 860}, {1000, 900}, {1000, 500}, {1000, 60},
			{820, -120}, {450, -120}, {100, -120}, {-250, -120}, {-420, 0}, {-900, 200}, {-900, 700}, {-900, -300}, {200, -600}, {-200, -600}, {600, -600}});

		// They fell towards the low side. The first leans on the second, and the last lies on the floor.
		static constexpr double Rows[][3] = {{-290, 640, 0.0}, {-130, 560, 0.34}, {10, 600, 0.52}, {150, 560, 0.66}};
		uint64_t seed = 560;
		for (const auto& r : Rows)
		{
			// Along y, tipped towards +x.
			const Frame shelf = Place(g, {r[0], r[1], 0}, Pi * 0.5);
			Frame tipped = shelf;
			tipped.Y = shelf.Y * std::cos(r[2]) + shelf.Z * std::sin(r[2]);
			tipped.Z = shelf.Z * std::cos(r[2]) - shelf.Y * std::sin(r[2]);
			AddShopShelf(tipped, 160, seed++);
		}
		Random goods(566);
		for (int n = 0; n < 20; ++n)
		{
			const double size = goods.Range(5, 14);
			const Vec3 at{goods.Range(-250, 420), goods.Range(300, 900), 1};
			Add(Place(g, at, goods.Range(0, Pi)), {-size, -size * 0.7, 0}, {size, size * 0.7, size * 0.8}, n % 4 == 0 ? Surface::Fabric : n % 4 == 1 ? Surface::White : n % 4 == 2 ? Surface::Wood : Surface::Drywall);
		}
		// The tills held. The conveyor of one still runs up to a loaf of bread.
		for (const double y : {420.0, 640.0, 860.0})
		{
			Add(g, {-760, y - 28, 0}, {-650, y + 28, 88}, Surface::White);
			Add(g, {-756, y - 20, 88}, {-690, y + 20, 90}, Surface::Asphalt);
			Add(g, {-686, y - 14, 88}, {-656, y + 14, 122}, Surface::DarkConcrete);
			Add(g, {-657, y - 11, 100}, {-655.5, y + 11, 120}, Surface::Light);
			DressAs(Blocks.size() - 4, PropKind::Till, Place(g, {-705, y, 0}));
		}
		Add(g, {-716, 636, 90}, {-698, 664, 100}, Surface::Wood);
		// Trolleys rolled down until the wall stopped them.
		for (int n = 0; n < 5; ++n)
		{
			const Frame trolley = Place(g, {1105 - n % 2 * 20.0, 160 + n * 130.0, 0}, n * 0.6 - 1.0);
			for (const double side : {-26.0, 23.0}) // bullets pass through the wire, its frame stops them
			{
				Add(trolley, {-44, side, 90}, {44, side + 3, 94}, Surface::Steel);
				Add(trolley, {-38, side, 9}, {42, side + 3, 13}, Surface::Steel);
			}
			Add(trolley, {-40, -24, 45}, {40, 24, 47}, Surface::Steel);
			Add(trolley, {-46, -25, 96}, {-42, 25, 100}, Surface::Steel);
			const int basket = Dress(Blocks.size() - 6);
			Show(basket, PropKind::Trolley, trolley);
			Add(trolley, {-20, -18, 47}, {16, 14, 70}, n % 2 == 0 ? Surface::Fabric : Surface::White);
			DressAs(Blocks.size() - 1, PropKind::Carton, Place(trolley, {-2, -2, 47}), n % 2 == 0 ? PropPaint::CarRed : PropPaint::Carton, {0.36, 0.32, 0.23});
			AddLine(trolley, {-40, -24, 10}, {-46, -24, 98}, 1.2, Surface::Steel);
			Blocks.back().Prop = basket; // the handle, part of the model
			++SetSizes[basket];
		}
		// Freezers, open and lit.
		for (const double x : {150.0, 420.0})
		{
			Add(g, {x - 110, -330, 0}, {x + 110, -240, 86}, Surface::White);
			DressAs(Blocks.size() - 1, PropKind::Freezer, Place(g, {x, -285, 0}));
			Add(g, {x - 100, -322, 86}, {x + 100, -248, 88}, Surface::Light);
		}
		AddFire(g.ToWorld({1000, -350, 0}), 60);
		AddCeilingLamp(g, 250, 1000);
		AddCeilingLamp(g, -520, 600, true);
		Stage = Moment::Always;
	}

	/** Alder 2. Bonnets to crouch behind, headlights in the eyes, and no wall that helps for long. */
	void BuildParkingDeck()
	{
		constexpr int K = DeckStorey;
		ClearFloor(Region::Alder, K);
		const Frame g = FloorOf(Region::Alder, K);
		AddWall(g, false, 400, 400, 1175, {{500, 130}, {1020, 140}}, Surface::DarkConcrete);
		AddWall(g, false, -400, -1175, -400, {{-650, 130}}, Surface::DarkConcrete);
		AddWall(g, true, -400, -1175, -800, {{-985, 130}}, Surface::DarkConcrete);
		AddWalk(g, Region::Alder, K, {{-600, -600}, {-650, -460}, {-650, -300}, {-600, -760}, {-540, -985}, {-300, -985}, {-60, -985}, {68, -880}, {68, -640}, {68, -300}, {-300, -250}, {-60, -230}, {300, -230}, {430, -620}, {430, -960}, {430, -210}, {620, -125}, {800, -125}, {1000, -650},
			{1080, -230}, {1040, 0}, {840, 200}, {840, 330}, {400, 100}, {400, 330}, {500, 330}, {500, 470}, {640, 600}, {1020, 320}, {1020, 480}, {900, 640}, {750, -980}, {860, -720}, {900, -480}, {-1080, -230}, {-800, -230}, {-420, 100},
			{-420, 520}, {-420, 760}, {-1090, 300}, {-1000, 700}, {-200, 600}, {-200, 1000}, {380, 1000}, {900, 1000}});
		const Frame down = Place(g, {}, Pi * 0.5); // cars that face south
		struct Parked { double X, Y, Turn; Surface Body; bool Lit, Open; };
		static constexpr Parked Cars[] = {
			{-960, 130, 0.0, Surface::White, false, false}, {-660, 140, 0.03, Surface::Steel, true, true}, {-190, 130, -0.02, Surface::Fabric, false, false}, {150, 120, 0.0, Surface::DarkConcrete, false, true},
			{650, 165, 0.02, Surface::White, false, false}, {220, -600, Pi, Surface::Steel, false, false}, {640, -720, Pi + 0.05, Surface::Fabric, true, true},
			{-700, 960, 0.0, Surface::Asphalt, false, false}, {60, 1040, -1.5, Surface::Steel, false, false}};
		for (const Parked& c : Cars)
		{
			AddCar(Place(down, {c.Y, -c.X, 0}, c.Turn), c.Body, c.Lit, c.Open);
		}
		// Two that met in the middle on the way out. One burns.
		AddCar(Place(g, {640, -335, 0}, 0.25), Surface::White, true, true);
		for (const double x : {-810.0, -520.0, -40.0, 290.0, 500.0, 790.0})
		{
			Add(g, {x - 4, -80, 0}, {x + 4, 370, 0.5}, Surface::White);
		}
		AddCollapse(g, {920, 30, 0}, {1000, 230, 0}, 571);
		AddFire(g.ToWorld({1120, 130, 0}), 65);
		AddFire(g.ToWorld({-60, 1120, 0}), 60);
		for (const double x : {-900.0, 60.0, 860.0})
		{
			AddCeilingLamp(g, x, -230);
		}
		AddCeilingLamp(g, 640, 600);
		AddCeilingLamp(g, 100, -985);
		// The pay machine, a pillar guard and shopping that rolled out of a boot.
		Add(g, {-1168, -380, 0}, {-1110, -320, 170}, Surface::Fabric);
		Add(g, {-1110, -372, 110}, {-1108.5, -330, 140}, Surface::Light);
		for (const double x : {-400.0, 400.0})
		{
			for (const double y : {-400.0, 400.0})
			{
				Add(g, {x - 27, y - 27, 40}, {x + 27, y + 27, 70}, Surface::WarmLight);
				Add(g, {x - 27.5, y - 27.5, 50}, {x + 27.5, y + 27.5, 60}, Surface::Asphalt);
			}
		}
		Add(Place(g, {300, 380, 0}, 0.4), {-20, -14, 0}, {20, 14, 34}, Surface::Wood);
		DressAs(Blocks.size() - 1, PropKind::Carton, Place(g, {300, 380, 0}, 0.4), PropPaint::Carton, {0.4, 0.28, 0.34});
		AddLitter(g, {200, -350, 0}, {1000, -60, 0}, 9, 572);
	}

	/** Alder 0. The near doors are shut or buried, so the hall has to be crossed. */
	void BuildLobby()
	{
		constexpr int K = 0;
		ClearFloor(Region::Alder, K);
		const Frame g = FloorOf(Region::Alder, K);
		// All the old ways out. The one that is left is in the inner corner of the L, towards the court.
		const auto shutter = [&](const Vec3& at, const Vec3& out)
		{
			const Frame front = OnWall(g, at, out);
			Add(front, {-200, -6, 0}, {200, 0, 335}, Surface::Steel);
			for (int n = 0; n < 6; ++n)
			{
				Add(front, {-198, 0, 20 + n * 52.0}, {198, 2, 26 + n * 52.0}, Surface::Asphalt);
			}
		};
		shutter({-600, 1180, 0}, {0, -1, 0});
		shutter({600, 1180, 0}, {0, -1, 0});
		shutter({1180, 600, 0}, {-1, 0, 0});
		shutter({1180, -600, 0}, {-1, 0, 0});
		shutter({-600, -1180, 0}, {0, 1, 0});
		AddCollapse(g, {410, -1190, 0}, {790, -1040, 0}, 581);
		AddFire(g.ToWorld({600, -1010, 0}), 45);

		AddWall(g, false, 400, 400, 876, {{600, 130}});
		AddWall(g, false, 800, 400, 876, {{640, 130}});
		AddWall(g, true, 876, 400, 800);
		AddWall(g, false, -400, 0, 1175, {{250, 130}});  // the post room and the way behind it
		AddWall(g, true, 0, -1175, -800, {{-985, 130}});
		AddWalk(g, Region::Alder, K, {{640, 600}, {600, 470}, {600, 320}, {640, 730}, {640, 880}, {640, 1040}, {200, 960}, {-200, 960}, {-90, 760}, {-90, 560}, {-90, 380}, {-90, 200}, {-100, 0}, {-100, -150}, {-1000, 260}, {-1000, -60}, {-1000, -320}, {-960, -600}, {-600, -960}, {-720, -720}, {-560, -480},
			{-600, -200}, {-600, 200}, {-600, 330}, {-600, 520}, {300, 230}, {300, -80}, {250, -330}, {250, -480}, {200, -700}, {130, -985}, {-140, -985}, {-380, -985}, {0, -240}, {-280, -300}, {-120, 640}, {700, 0}, {1000, 200}, {1000, -200}, {1040, 600}, {980, 980}});

		// The reception desk, an L with a lamp and a cup that still steams.
		Add(g, {-330, -60, 0}, {-280, 330, 110}, Surface::Wood);
		Add(g, {-280, 280, 0}, {-165, 330, 110}, Surface::Wood);
		Add(g, {-344, -70, 110}, {-268, 340, 115}, Surface::White);
		Add(g, {-268, 268, 110}, {-159, 340, 115}, Surface::White);
		const int desk = Dress(Blocks.size() - 4);
		for (int n = 0; n < 4; ++n)
		{
			Show(desk, PropKind::Reception, Place(g, {-306, -18 + n * 102.0, 0}, -Pi * 0.5), PropPaint::White, {1.02, 1, 1});
		}
		Show(desk, PropKind::Reception, Place(g, {-216, 304, 0}, Pi), PropPaint::White, {1.08, 1, 1});
		Add(g, {-316, 120, 115}, {-294, 142, 146}, Surface::WarmLight);
		Add(g, {-316, 40, 115}, {-308, 48, 125}, Surface::White);
		Add(g, {-270, 60, 86}, {-262, 130, 124}, Surface::Light);
		AddOfficeChair(Place(g, {-200, 90, 0}, 1.2));
		// Behind it the wall with the keys and the letter boxes.
		AddWall(g, true, 60, -60, 330);
		for (int row = 0; row < 3; ++row)
		{
			for (int n = 0; n < 5; ++n)
			{
				Add(g, {50, 20 + n * 52.0, 90 + row * 40.0}, {53, 66 + n * 52.0, 124 + row * 40.0}, (row * 5 + n) % 7 == 3 ? Surface::WarmLight : Surface::Steel);
			}
		}
		// Seats, planters to crouch behind, and luggage that nobody will fetch.
		AddSofa(Place(g, {-870, 120, 0}, Pi * 0.5), 110);
		AddSofa(Place(g, {-1155, 120, 0}, -Pi * 0.5), 110);
		Add(g, {-1050, 60, 34}, {-970, 160, 38}, Surface::Glass);
		Add(g, {-1020, 100, 0}, {-1000, 120, 34}, Surface::Steel);
		for (const FlatPoint& p : {FlatPoint{-780, -120}, FlatPoint{-260, 480}, FlatPoint{480, 60}, FlatPoint{-300, 820}})
		{
			Add(g, {p.X - 70, p.Y - 26, 0}, {p.X + 70, p.Y + 26, 72}, Surface::DarkConcrete);
			AddPlant(Place(g, {p.X - 32, p.Y, 50}), 90);
			AddPlant(Place(g, {p.X + 30, p.Y, 50}, 1.1), 80);
		}
		for (int n = 0; n < 4; ++n)
		{
			Add(Place(g, {-1130 + n * 58.0, -860 + n % 2 * 46.0, 0}, n * 0.5), {-26, -13, 0}, {26, 13, 48 + n * 9.0}, n % 2 == 0 ? Surface::DarkConcrete : Surface::Fabric);
			static constexpr PropPaint Leather[] = {PropPaint::Navy, PropPaint::CarRed, PropPaint::CarBlack, PropPaint::Olive};
			DressAs(Blocks.size() - 1, PropKind::Suitcase, Place(g, {-1130 + n * 58.0, -860 + n % 2 * 46.0, 0}, n * 0.5), Leather[n], {0.765, 1, (48 + n * 9.0) / 56.0});
		}
		// The doors to the court are models, see TowerSkin.h. The glass of one lies on the floor.
		Add(g, {-760, 240, 0}, {-440, 350, 1.5}, Surface::Rubble);
		// The post room: parcels to the ceiling.
		Random post(582);
		for (int n = 0; n < 8; ++n)
		{
			const double x = 420 + n % 4 * 110.0, s = post.Range(28, 48);
			Add(Place(g, {x, -470 - n / 4 * 95.0, n / 4 * 0.0}, post.Range(-0.2, 0.2)), {-s, -36, 0}, {s, 36, post.Range(50, 150)}, n % 3 == 0 ? Surface::Drywall : Surface::Wood);
			Frame parcel = Blocks.back().Box;
			const double high = Blocks.back().Half.z * 2.0;
			parcel.Origin = parcel.Origin - parcel.Z * (high * 0.5);
			DressAs(Blocks.size() - 1, PropKind::Carton, parcel, PropPaint::Carton, {s / 50.0, 0.72, high / 100.0});
		}
		Add(g, {40, -640, 0}, {90, -450, 190}, Surface::Steel);
		for (const FlatPoint& p : {FlatPoint{600, 600}, FlatPoint{-600, -240}, FlatPoint{-200, 760}, FlatPoint{240, -620}, FlatPoint{700, 100}})
		{
			AddCeilingLamp(g, p.X, p.Y);
		}
		AddLitter(g, {-1000, -900, 0}, {-400, 380, 0}, 12, 583);
		AddShoe(Place(g, {-560, -820, 0}, 1.9), Surface::Fabric);
	}

	/** The boxes since then get a body, and those of glass among them panes that can break. Returns the set of the body. */
	int DressVehicle(size_t from, const Frame& at, PropKind body, PropPaint paint, PropKind windows)
	{
		const int set = Dress(from), panes = SetCount++;
		for (size_t i = from; i < Blocks.size(); ++i)
		{
			if (Blocks[i].Material == Surface::Glass)
			{
				Blocks[i].Prop = panes;
				++SetSizes[panes];
			}
		}
		Show(set, body, at, paint);
		Show(panes, windows, at);
		return set;
	}
	/** Two wheels to an axle, their outer faces this far from the middle. */
	void ShowWheels(int set, const Frame& f, std::initializer_list<double> axles, double out, double radius)
	{
		const double size = radius / 46.0;
		for (const double x : axles)
		{
			Show(set, PropKind::HeavyWheel, Place(f, {x, out, radius}), PropPaint::White, {size, size, size});
			Show(set, PropKind::HeavyWheel, Place(f, {x, -out, radius}, Pi), PropPaint::White, {size, size, size});
		}
	}
	/** A box on a wall with a lit front, as advertising has it: a headline, a row of houses, small print. It is no white hole. */
	void AddLightBox(const Frame& wall, double half, double low, double high, Surface glow)
	{
		Add(wall, {-half - 4, 0, low - 4}, {half + 4, 7, high + 4}, Surface::Asphalt);
		Add(wall, {-half, 7.2, low}, {half, 8, high}, glow);
		Add(wall, {-half * 0.8, 8, high - 22}, {half * 0.35, 8.6, high - 12}, Surface::DarkConcrete);
		Add(wall, {-half * 0.8, 8, high - 33}, {half * 0.05, 8.6, high - 28}, Surface::DarkConcrete);
		for (int n = 0; n < 6; ++n)
		{
			const double x = -half + n * half / 3.0;
			const double tall = 8 + 26 * Luck(wall.ToWorld({x, 8, low}));
			Add(wall, {x, 8, low}, {x + half / 3.0, 8.6, low + tall}, n % 2 == 0 ? Surface::DarkConcrete : Surface::Fabric);
		}
		for (int n = 0; n < 4; ++n)
		{
			Add(wall, {half * 0.45, 8, high - 40 - n * 9.0}, {half * (n == 3 ? 0.65 : 0.88), 8.6, high - 37 - n * 9.0}, Surface::DarkConcrete);
		}
	}

	/** A cooler or a machine with a glass front, its back at y = 0. What is for sale stands dark before the light. */
	void AddLitCabinet(const Frame& f, double half, double height, Surface glow)
	{
		Add(f, {-half, 0, 0}, {half, 50, height}, Surface::Asphalt);
		Add(f, {-half + 6, 50, 34}, {half - 6, 51, height - 12}, glow);
		int shelf = 0;
		for (double z = 34; z < height - 40; z += 38, ++shelf)
		{
			Add(f, {-half + 6, 51, z - 2}, {half - 6, 54, z + 1}, Surface::Steel);
			for (double x = -half + 12; x < half - 14; x += 11)
			{
				const double luck = Luck(f.ToWorld({x, 51, z}));
				if (luck < 0.45) // much of it fell down when the ground shook
				{
					Add(f, {x, 51, z + 1}, {x + 7, 53.5, z + 11 + luck * 14}, luck < 0.15 ? Surface::Fabric : luck < 0.3 ? Surface::DarkConcrete : Surface::Wood);
				}
			}
		}
	}

	/**
	 * Indoors too the guards themselves get no light: from where the player comes there is something light behind each post, or just
	 * beside it. The lamps hang between him and a pale wall, so his front stays dark. Most of it is glowing panes,
	 * which cost nothing. The lamps are warm ones because those never fail, and because one more cold tube would deal
	 * out the failures of all the others anew.
	 */
	void LightThePosts()
	{
		const Surface warm = Surface::WarmLight, cold = Surface::Light;
		{
			// The office: the plan of the week behind the first, the machine at the end of the aisle, the files behind the second.
			const Frame g = FloorOf(Region::Birch, OfficeStorey);
			Add(g, {-372, -393, 66}, {-6, -389, 204}, Surface::White);
			for (int n = 0; n < 9; ++n)
			{
				const double x = -350 + n * 37.0;
				Add(g, {x, -389, 180 - n % 3 * 34.0}, {x + 26, -388.4, 190 - n % 3 * 34.0}, n % 3 == 0 ? Surface::Fabric : Surface::DarkConcrete);
			}
			AddCeilingLamp(g, -190, -318, false, warm);
			AddLitCabinet(OnWall(g, {-1168, -215, 0}, {1, 0, 0}), 55, 190, cold);
			AddCeilingLamp(g, 175, -1050, false, warm);
		}
		{
			// The hotel: drinks at the end of the corridor, and in the room the lamp over the wardrobe wall.
			const Frame g = FloorOf(Region::Birch, HotelStorey);
			AddLitCabinet(OnWall(g, {1168, -306, 0}, {-1, 0, 0}), 66, 204, cold);
			AddCeilingLamp(g, 316, 40, true, warm);
		}
		{
			// The flats: the lamp over the sideboard with the photographs. The one in the middle of the room lights his face.
			const Frame g = FloorOf(Region::Birch, FlatsStorey);
			AddCeilingLamp(g, -330, 318, false, warm);
		}
		{
			// The restaurant: coolers for the cakes and the wine, and the menu on the wall of the stairs.
			const Frame g = FloorOf(Region::Birch, RestaurantStorey);
			AddLitCabinet(OnWall(g, {1168, -566, 0}, {-1, 0, 0}), 46, 186, warm);
			AddLitCabinet(Place(g, {190, -798, 0}), 52, 186, warm);
			Add(g, {6, -700, 74}, {9, -500, 206}, Surface::White);
			for (int n = 0; n < 12; ++n)
			{
				const double y = n < 6 ? -688 : -592, z = 182 - n % 6 * 18.0;
				Add(g, {9, y, z}, {9.6, y + 40 + 36 * Luck(g.ToWorld({9, y, z})), z + 4}, n % 6 == 0 ? Surface::Fabric : Surface::DarkConcrete);
			}
			AddCeilingLamp(g, 92, -600, true, warm);
		}
		{
			// The ruin: one lamp of the flat behind him still burns.
			const Frame g = FloorOf(Region::Birch, RuinStorey);
			AddCeilingLamp(g, 712, 230, true, warm);
		}
		{
			// The server room: the gate he stands before is framed with light.
			const Frame g = FloorOf(Region::Birch, ServerStorey);
			for (const double y : {-207.0, -79.0})
			{
				Add(g, {-144, y, 20}, {-140, y + 16, 214}, cold);
			}
		}
		Stage = Moment::After;
		{
			// The bar: the jukebox and a poster, bottles along the low wall and in the room, and the cooler that slid away and still runs.
			const Frame g = FloorOf(Region::Wreck, BarStorey);
			AddLitCabinet(OnWall(g, {-700, 1168, 0}, {0, -1, 0}), 48, 150, warm);
			AddLightBox(OnWall(g, {-560, 1166, 0}, {0, -1, 0}), 50, 60, 170, warm);
			AddCeilingLamp(g, -1080, 640, true, warm);
			AddLitCabinet(OnWall(g, {-1168, -330, 0}, {1, 0, 0}), 36, 170, warm);
			for (const double y : {5.0, 83.0}) // these stand in the room, screwed to the floor
			{
				AddLitCabinet(OnWall(g, {-790, y, 0}, {1, 0, 0}), 38, 196, warm);
			}
			AddLitCabinet(Place(g, {66, -346, 0}, 0.75), 98, 186, cold);
		}
		{
			// The shop: coolers along the low wall and across the aisle, and the offers of the week behind the tills.
			const Frame g = FloorOf(Region::Wreck, ShopStorey);
			for (const double y : {-60.0, -240.0})
			{
				AddLitCabinet(OnWall(g, {-1168, y, 0}, {1, 0, 0}), 80, 190, cold);
			}
			AddLitCabinet(Place(g, {60, -480, 0}), 110, 190, cold);
			AddLightBox(OnWall(g, {-1166, 500, 0}, {1, 0, 0}), 82, 34, 198, warm);
			AddLightBox(OnWall(g, {-820, 1166, 0}, {0, -1, 0}), 75, 50, 190, warm);
		}
		Stage = Moment::Always;
		{
			// The quiet crossing: somebody left the light on in the room behind him.
			const Frame g = FloorOf(Region::Alder, QuietStorey);
			AddCeilingLamp(g, -1010, -200, true, warm);
		}
		{
			// The parking deck: the machine for the tickets, the way out on the wall, and the white band round the garage.
			const Frame g = FloorOf(Region::Alder, DeckStorey);
			AddLitCabinet(OnWall(g, {225, -1055, 0}, {-1, 0, 0}), 40, 180, cold);
			AddLightBox(OnWall(g, {-150, -1168, 0}, {0, 1, 0}), 65, 60, 190, warm);
			Add(g, {572, 391.5, 60}, {944, 394, 200}, Surface::White);
			AddCeilingLamp(g, 850, 352, false, warm);
		}
		{
			// The lobby: the boards with the names of the firms, and what the house wants to sell.
			const Frame g = FloorOf(Region::Alder, 0);
			AddLightBox(OnWall(g, {-1166, -245, 0}, {1, 0, 0}), 75, 50, 200, warm);
			const Frame board = OnWall(g, {-684, -440, 0}, {0, 1, 0}); // it stands free, its back to the doors
			Add(board, {-46, -10, 0}, {46, 14, 36}, Surface::DarkConcrete);
			AddLightBox(board, 40, 40, 200, warm);
			AddLightBox(OnWall(g, {-612, 1171, 0}, {0, -1, 0}), 80, 60, 200, warm);
			AddLightBox(OnWall(g, {-1166, 1000, 0}, {1, 0, 0}), 75, 40, 190, cold);
		}
	}

	/** The story of the way in one table. Spots are local to their floor. */
	void PlanWay()
	{
		const auto stop = [this](const char* name, const char* goal, Region where, int k, Tension mood, FlatPoint arrive, FlatPoint look, FlatPoint leave,
			FlatPoint first = {}, FlatPoint second = {})
		{
			const Frame g = where == Region::Street ? Plan.Last : FloorOf(where, k);
			const auto at = [&](const FlatPoint& p) { return g.ToWorld({p.X, p.Y, 0}); };
			const bool two = first.X != 0.0 || first.Y != 0.0;
			Way.push_back({name, goal, where, k, mood, at(arrive), at(look), at(leave), {two ? at(first) : Vec3{}, two ? at(second) : Vec3{}}, {}, {}, g.Z});
		};
		const auto on = [this](FlatPoint p, double height)
		{
			const WayStop& last = Way.back();
			return (last.Where == Region::Street ? Plan.Last : FloorOf(last.Where, last.Storey)).ToWorld({p.X, p.Y, height});
		};
		const auto crew = [&](WeaponId gun, FlatPoint feet, FlatPoint look, FlatPoint rounds, FlatPoint flank)
		{
			Way.back().Crew.push_back({on(feet, 0), on(look, 0), on(rounds, 0), on(flank, 0), gun});
			if (Way.back().Where == Region::Street)
			{
				AddNode(on(feet, 0), Region::Street, 0); // the points out there lie far apart
			}
		};
		const auto rounds = [&](WeaponId gun, int count, FlatPoint p, double height)
		{
			Way.back().Supplies.push_back({SupplyKind::Rounds, on(p, height), gun, count});
		};
		const auto bandage = [&](FlatPoint p, double height)
		{
			Way.back().Supplies.push_back({SupplyKind::Bandage, on(p, height), WeaponId::Count, 1});
		};
		const auto weapon = [&](WeaponId gun, int loaded, FlatPoint p, double height)
		{
			Way.back().Supplies.push_back({SupplyKind::Weapon, on(p, height), gun, loaded});
		};
		using enum WeaponId;

		stop("lists", "Get down to the street.", Region::Birch, ListsStorey, Tension::Quiet, {600, 480}, {600, 200}, {445, 698});
		rounds(Glock17, 17, {492, 90}, 75);
		bandage({530, 60}, 75);

		stop("office", "The stairs are burning. Find the other ones.", Region::Birch, OfficeStorey, Tension::Uneasy, {600, 560}, {600, 260}, {-445, -502}, {-90, -260}, {250, -600});
		crew(MP5A3, {-90, 0}, {540, -260}, {-730, 0}, {220, 260});
		crew(Glock17, {200, -985}, {500, -600}, {820, -700}, {900, -290});
		rounds(Glock17, 10, {860, -1130}, 90);
		bandage({480, 1080}, 76);

		stop("hotel", "This way is blocked too. Cross over.", Region::Birch, HotelStorey, Tension::Fight, {-560, -680}, {-650, -295}, {445, 698}, {200, -295}, {-200, 130});
		crew(MP5A3, {460, -100}, {-650, -295}, {200, -295}, {600, 80});
		crew(MP5A3, {200, -60}, {-60, -110}, {-320, 270}, {-800, -100});
		rounds(MP5A3, 20, {-950, 300}, 55);
		bandage({460, 330}, 74);

		stop("flats", "Go through the flats.", Region::Birch, FlatsStorey, Tension::Uneasy, {620, 560}, {580, 330}, {-480, -985}, {330, 60}, {310, -600});
		crew(Glock17, {-300, 120}, {-60, -250}, {-760, 220}, {125, -250});
		weapon(M870, 6, {-430, 520}, 0);
		rounds(M870, 6, {-480, 500}, 0);
		bandage({600, -250}, 84);

		stop("restaurant", "Get to the other side.", Region::Birch, RestaurantStorey, Tension::Worst, {620, 560}, {600, 330}, {930, -800}, {930, -250}, {262, -280});
		crew(M870, {930, -560}, {600, 60}, {930, 60}, {262, 60});
		crew(MP5A3, {600, -280}, {460, 40}, {720, -440}, {20, 60});
		crew(MP5A3, {262, -600}, {262, 60}, {600, -600}, {600, 60});
		rounds(MP5A3, 20, {700, -170}, 88);
		rounds(M870, 6, {-110, 176}, 75);
		bandage({360, -480}, 88);

		stop("fallen tower", "Cross into the tower that fell.", Region::Birch, CrossingStorey, Tension::Quiet, {600, 600}, {600, 200}, {-600, -200});
		bandage({700, 560}, 0);

		stop("columns", "Climb down through the fallen tower.", Region::Wreck, ColumnsStorey, Tension::Quiet, {-600, -1000}, {-200, -600}, {200, -200});
		rounds(M4A1, 10, {300, -480}, 0);

		stop("ruin", "Back out again. Find stairs that still stand.", Region::Birch, RuinStorey, Tension::Uneasy, {-921, -200}, {-200, -200}, {445, 698});
		crew(M4A1, {600, 200}, {-200, 200}, {200, -200}, {200, 200});
		bandage({-560, -650}, 0);

		stop("server room", "Out through the west side.", Region::Birch, ServerStorey, Tension::Fight, {620, 560}, {620, 332}, {-1000, -200}, {60, 105}, {200, -1050});
		crew(M4A1, {60, -135}, {1080, -135}, {-215, -135}, {60, 105});
		crew(MP5A3, {-400, 0}, {-215, 105}, {-700, 250}, {200, -1050});
		weapon(M4A1, 20, {-520, 40}, 74);
		rounds(M4A1, 10, {-600, 50}, 74);
		bandage({-470, 560}, 74);

		stop("bar", "Keep going down.", Region::Wreck, BarStorey, Tension::Fight, {600, 1000}, {200, 1000}, {-980, -220}, {-340, 960}, {500, -120});
		crew(AKM, {-600, 800}, {-340, 960}, {-600, 200}, {-300, 200});
		crew(M4A1, {-240, 60}, {200, 80}, {-300, 480}, {100, -160});
		rounds(AKM, 15, {-60, 600}, 0);
		weapon(AKM, 15, {-80, 520}, 0);
		bandage({-160, 330}, 114);

		stop("shut room", "Keep going down.", Region::Wreck, ShutRoomStorey, Tension::Quiet, {-600, -1000}, {-200, -600}, {200, -200});
		bandage({560, -300}, 0);

		stop("shop", "Keep going down.", Region::Wreck, ShopStorey, Tension::Fight, {600, 1000}, {250, 1010}, {-600, 200}, {-100, 1010}, {450, -120});
		crew(M870, {-600, 750}, {-300, 990}, {-600, 200}, {-300, 180});
		crew(AKM, {-250, -120}, {450, -120}, {-600, 200}, {0, 160});
		rounds(M870, 6, {-720, 430}, 90);
		bandage({-670, 640}, 0);

		stop("untouched flats", "The other tower still stands. Go down there.", Region::Alder, UntouchedStorey, Tension::Quiet, {1080, 200}, {1000, 600}, {445, 698});
		rounds(MP5A3, 10, {700, 700}, 0);
		bandage({1000, 600}, 0);

		stop("quiet crossing", "Blocked again. Cross over.", Region::Alder, QuietStorey, Tension::Uneasy, {620, 560}, {600, 200}, {-445, -502});
		crew(MP5A3, {-200, -200}, {600, 200}, {-600, -200}, {200, -200});

		stop("parking deck", "Get out of here.", Region::Alder, DeckStorey, Tension::Worst, {-600, -640}, {-650, -300}, {445, 698}, {-300, -250}, {-60, -985});
		crew(M4A1, {430, -210}, {-650, -230}, {400, 100}, {430, -960});
		crew(M870, {0, -860}, {-540, -985}, {68, -640}, {-650, -300});
		crew(AKM, {840, 330}, {430, -210}, {1040, 0}, {500, 470});
		rounds(M4A1, 10, {300, 330}, 0);
		rounds(M870, 4, {-660, -110}, 0);
		rounds(AKM, 10, {1080, -300}, 0);
		bandage({620, 640}, 0);

		stop("lobby", "Out through the front door.", Region::Alder, 0, Tension::Fight, {600, 520}, {600, 320}, {-600, 330}, {300, -80}, {-90, 560});
		crew(MP5A3, {-600, -200}, {300, -80}, {-600, 200}, {-280, -300});
		crew(M4A1, {-200, 1000}, {200, 960}, {-90, 560}, {-600, -200});
		rounds(MP5A3, 10, {-300, 90}, 115);
		bandage({-200, 300}, 115);

		stop("street", "Away from the towers.", Region::Street, 0, Tension::Uneasy, {-3100, 775}, {-2700, -25}, {500, -425}); // past the last tables of the cafe, under a lamp
		// In the open lane, the burning car behind him. South of the bus and the van nobody would see him before he shoots.
		crew(M4A1, {-1150, 325}, {-3100, 775}, {-1100, 775}, {-1900, -25});
		// Among the stopped cars nobody sees the first one well. This one stands by the last of them and has whoever hides there from the front.
		crew(M4A1, {-200, -450}, {-3100, 775}, {-200, -450}, {-200, -450});
		bandage({-2500, 775}, 0);
	}

	// Outdoors, in StreetLayout.h
	void TearOpen(); // in TornLayout.h
	void BuildStreet();
	void CoverTowers();
	void Hide(size_t from);
	void AddBetween(const Vec3& a, const Vec3& b, Surface s);
	void Cover(const Footprint& shape, double low, double top, Surface s);
	void LayGround();
	void BuildHouses();
	void BuildPavements();
	void PaintRoads();
	void AddStreetLamp(const Frame& foot, bool tall, bool lit);
	void LightTheStreets();
	void DressStreets();
	void SetOutCafes();
	void StrewRubble();
	void PileUp();
	void AddVehicle(const VehicleSpec& v, const Frame& at, bool open, bool lit, double paint);
	void AddStoppedCar(const Frame& at, double fate, bool parked);
	void StopTraffic();
	void CloseStreets();
	void BuildLastStretch();
	void LightTheLastPost();

	void LinkNavigation()
	{
		BlockIndex index;
		index.Build(Blocks);
		for (NavNode& n : Nodes)
		{
			double ground = 0.0;
			if (index.FindGround(n.Position.x, n.Position.y, n.Position.z - 40, n.Position.z + 40, ground))
			{
				n.Position.z = ground;
			}
		}
		constexpr double Reach = 575.0;
		constexpr double Room = 36.0; // somebody with weight does not walk along a line, and must not catch on door frames
		std::unordered_map<int64_t, std::vector<int>> grid;
		const auto cell = [](double v) { return static_cast<int64_t>(std::floor(v / Reach)) + 1000; };
		const auto key = [](int64_t x, int64_t y, int64_t z) { return (x << 40) | (y << 20) | z; };
		for (size_t i = 0; i < Nodes.size(); ++i)
		{
			const Vec3& p = Nodes[i].Position;
			grid[key(cell(p.x), cell(p.y), cell(p.z))].push_back(static_cast<int>(i));
		}
		for (size_t i = 0; i < Nodes.size(); ++i)
		{
			const Vec3 p = Nodes[i].Position;
			for (int n = 0; n < 27; ++n)
			{
				const auto it = grid.find(key(cell(p.x) + n % 3 - 1, cell(p.y) + n / 3 % 3 - 1, cell(p.z) + n / 9 - 1));
				if (it == grid.end())
				{
					continue;
				}
				for (const int other : it->second)
				{
					const size_t o = static_cast<size_t>(other);
					if (o <= i || Length(Nodes[o].Position - p) > Reach)
					{
						continue;
					}
					if (index.CanWalk(p, Nodes[o].Position, Room) && index.CanWalk(Nodes[o].Position, p, Room))
					{
						Nodes[i].Links.push_back(other);
						Nodes[o].Links.push_back(static_cast<int>(i));
					}
				}
			}
		}
		KeepReachable();
	}

	/** Fires that ended up on a walking route inside the towers have burnt out and only left embers. */
	void KeepFiresOffRoutes()
	{
		const auto inTheWay = [this](const Fire& fire)
		{
			for (const NavNode& n : Nodes)
			{
				const Vec3 d = n.Position - fire.Position;
				if (n.Where != Region::Street && std::fabs(d.z) < 100.0 && std::hypot(d.x, d.y) < fire.Size)
				{
					return true;
				}
			}
			return false;
		};
		Fires.erase(std::remove_if(Fires.begin(), Fires.end(), inTheWay), Fires.end());
	}

	void KeepReachable()
	{
		std::vector<int> renamed(Nodes.size(), -1);
		std::vector<int> open;
		for (size_t i = 0; i < Nodes.size() && open.empty(); ++i)
		{
			if (Nodes[i].Where == Region::Street && Nodes[i].Links.size() >= 3)
			{
				open.push_back(static_cast<int>(i));
				renamed[i] = 0;
			}
		}
		std::vector<NavNode> kept;
		for (size_t n = 0; n < open.size(); ++n)
		{
			const NavNode& node = Nodes[static_cast<size_t>(open[n])];
			renamed[static_cast<size_t>(open[n])] = static_cast<int>(n);
			kept.push_back(node);
			for (const int next : node.Links)
			{
				if (renamed[static_cast<size_t>(next)] < 0)
				{
					renamed[static_cast<size_t>(next)] = 0;
					open.push_back(next);
				}
			}
		}
		for (NavNode& node : kept)
		{
			for (int& link : node.Links)
			{
				link = renamed[static_cast<size_t>(link)];
			}
		}
		Nodes = std::move(kept);
	}

	static constexpr int PartyStorey = 7, PartyCorner = 1; // faces Cedar

	Frame Alder, Birch, Cedar;  // Cedar is the third tower while it still stood
	Frame Wreck, WreckTop;      // its lower and its upper part now
	Random Rng;
	Random Extra; // for the story places, so that they do not change the rest of the city
	std::vector<Storey> Plans[static_cast<int>(Region::Count)];
	Moment Stage = Moment::Always;
	std::vector<std::pair<PropKind, Frame>> Pictures; // hung so far, and where
	int SetCount = 0;
	std::unordered_map<int, int> SetSizes; // boxes in each set when it was made
	int Unseen = -1; // the set of all boxes behind the models in Outdoor
};
}

#include "StreetLayout.h"
#include "TornLayout.h"
