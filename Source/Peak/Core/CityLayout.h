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
// rendering, collision, bullet penetration, bot navigation and the tests.
#pragma once

#include <cstdint>
#include <queue>
#include <unordered_map>
#include <vector>

#include "Ballistics.h"

namespace PeakCore
{
struct Frame
{
	Vec3 Origin;
	Vec3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};

	Vec3 ToWorld(const Vec3& p) const { return Origin + X * p.x + Y * p.y + Z * p.z; }
	Vec3 ToLocal(const Vec3& p) const
	{
		const Vec3 d = p - Origin;
		return {Dot(d, X), Dot(d, Y), Dot(d, Z)};
	}
};

/** Most of the city is always there. The leaning tower exists after the blast, the standing one before it. */
enum class Moment : uint8_t { Always, Before, After, Count };

struct Block
{
	Frame Box; // origin is the centre
	Vec3 Half;
	Surface Material;
	Moment When = Moment::Always;
};

struct Fire
{
	Vec3 Position; // at the base of the flames
	double Size;   // rough radius
};

enum class Region : uint8_t { Street, Alder, Birch, Wreck, Bridge, Count };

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

	bool CanStand(const Vec3& feet) const
	{
		const double lo = feet.z + StepUp + 4.0, hi = feet.z + BodyHeight;
		return !SegmentBlocked(feet.x, feet.y, lo, hi)
			&& !SegmentBlocked(feet.x + BodyRadius, feet.y, lo, hi) && !SegmentBlocked(feet.x - BodyRadius, feet.y, lo, hi)
			&& !SegmentBlocked(feet.x, feet.y + BodyRadius, lo, hi) && !SegmentBlocked(feet.x, feet.y - BodyRadius, lo, hi);
	}

	/** Walks a straight line in small steps the way a character would. */
	bool CanWalk(const Vec3& from, const Vec3& to) const
	{
		const double distance = std::hypot(to.x - from.x, to.y - from.y);
		const int steps = std::max(static_cast<int>(std::ceil(distance / 15.0)), 1);
		double z = from.z;
		for (int i = 0; i <= steps; ++i)
		{
			const double t = static_cast<double>(i) / steps;
			const double x = Lerp(from.x, to.x, t), y = Lerp(from.y, to.y, t);
			double ground = 0.0;
			if (!FindGround(x, y, z - StepUp, z + StepUp, ground) || !CanStand({x, y, ground}))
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
			return std::fabs(start) <= half;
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

	static constexpr int AlderStoreys = 27;
	static constexpr int BirchStoreys = 30;
	static constexpr int WreckStoreys = 22;
	static constexpr double WreckTiltDeg = 15.0;

	std::vector<Block> Blocks;
	std::vector<NavNode> Nodes;
	std::vector<Fire> Fires;

	/** Spots the story needs, all on the floor. */
	struct Scene
	{
		Vec3 PartyStart, PartyCentre, Cake, Doorway, PhoneCall;
		Vec3 NeighbourLamp;  // in a window of the tower across
		Vec3 CedarPivot;     // the edge the standing Cedar falls over
		// The top floor of Birch, in the order the player gets to them.
		Vec3 WakeUp;
		Vec3 Corner;         // the last place out of the guard's sight
		Vec3 Guard;          // where he stands in the corridor
		Vec3 RoomDoor;       // the way past him, into the next room
		Vec3 Pistol;         // beside the body
		Vec3 Ambush;         // out of sight behind the far door
		Vec3 AmbushDoor;     // in that door
		Vec3 Sorting;        // Birch, storey 28: between the lists and the stretchers
		Vec3 DrilledColumns; // Wreck, storey 17: beside the open tool case, two drilled columns in view
		Vec3 ShutRoom;       // Wreck, storey 9: a corner nobody can reach, behind the fallen beam
		Vec3 ShutRoomLamp;   // Wreck, storey 9: still lit, on the window sill of that room, facing Birch
	} Places;

	/** Fire has taken the stairs from this storey of Birch up to the next. */
	static constexpr int BurningStorey = 17;

	/** Storeys with no way further down. Cedar leads round the first, and only Alder leads round the other two. */
	static bool IsDeadEnd(Region where, int k)
	{
		return where == Region::Birch ? k == BurningStorey + 1 || k == 13 : where == Region::Wreck && k == 4;
	}

	explicit CityLayout(uint64_t seed = 7) : Rng(seed), Extra(seed + 1912)
	{
		Birch.Origin = {3690, 0, 0};
		Alder.Origin = {-2430, 0, 0};
		const double tilt = WreckTiltDeg * DegToRad;
		Wreck.X = {std::cos(tilt), 0, -std::sin(tilt)};
		Wreck.Z = {std::sin(tilt), 0, std::cos(tilt)};
		// The wreck stands on the lower edge of its base.
		const Vec3 lip{1000, 0, 0};
		Wreck.Origin = lip - Wreck.X * HalfWidth;

		BuildStreet();
		BuildTower(Region::Birch, Birch, BirchStoreys);
		BuildTower(Region::Alder, Alder, AlderStoreys);
		Carve(Birch, 15);
		Carve(Alder, 2);
		BuildStandingCedar();
		Stage = Moment::After;
		BuildWreck();
		Stage = Moment::Always;
		BuildBridge();
		SetPlaces();
		BuildStoryPlaces();
		LinkNavigation();
		KeepFiresOffRoutes();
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

private:
	enum class Facade : uint8_t { Window, Solid, Open, Missing };
	enum Side { West, East, North, South };

	/** A way between a storey of the wreck and one of a standing tower, through row j on both sides. */
	struct Passage
	{
		int WreckStorey;
		Region Tower;
		int TowerStorey;
		int J;
	};
	static constexpr Passage Passages[5] = {
		{1, Region::Alder, 2, 0}, {4, Region::Alder, 6, 3},
		{13, Region::Birch, 13, 2}, {16, Region::Birch, 15, 2}, {19, Region::Birch, 18, 2}};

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

	void AddNode(const Vec3& p, Region where, int storey)
	{
		Nodes.push_back({p, where, storey, {}});
	}

	double Damage(Region where, int k) const
	{
		switch (where)
		{
		case Region::Alder: return 0.03;
		case Region::Birch: return k >= 15 && k <= 21 ? 0.2 : 0.06 + 0.005 * k;
		default: return 0.35;
		}
	}

	Storey PlanStorey(Region where, int k, int storeys)
	{
		Storey s;
		const double damage = Damage(where, k);
		for (int i = 0; i < Tiles; ++i)
		{
			for (int j = 0; j < Tiles; ++j)
			{
				s.Slab[i][j] = k == 0 || IsProtected(i, j) || !Rng.Chance(damage);
				if (IsStair(i, j))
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
				s.Outer[side][n] = roll < damage ? Facade::Missing : roll < damage + 0.1 ? Facade::Solid : Facade::Window;
				if (k == 0)
				{
					s.Outer[side][n] = n == 1 || n == 4 ? Facade::Open : Facade::Window;
				}
			}
		}
		// Whole corners of a floor are either untouched or not, so the two meet at a wall.
		const double untouched = where == Region::Alder ? 0.6 : where == Region::Birch && (k < 15 || k > 21) ? 0.4 : 0.0;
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
				if (IsStair(i, j))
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
		const bool canDrop = where == Region::Birch;
		if (canDrop && k + 1 < storeys && k % 3 == 1)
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
			const size_t blocks = Blocks.size(), nodes = Nodes.size(), fires = Fires.size();
			EmitStorey(f, plan[static_cast<size_t>(k)], k, where);
			if (where == Region::Birch && k == storeys - 1)
			{
				// Laid out by hand. The random one is only made so that everything after it stays the same.
				Blocks.resize(blocks);
				Nodes.resize(nodes);
				Fires.resize(fires);
				BuildTopFloor(k);
			}
		}
		EmitRoof(f, storeys, where);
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
		EmitColumns(f, z, top);
		for (int side = 0; side < 4; ++side)
		{
			for (int n = 0; n < Tiles; ++n)
			{
				// One hole in the outer wall, beside the way down: the first look at the burning city.
				EmitFacade(f, static_cast<Side>(side), n, z, side == East && n == 3 ? Facade::Missing : Facade::Window, Region::Birch, side != South);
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
		Add(f, {0, -1.8, 1.5}, {width, 1.8, 210}, Surface::White);
		Add(f, {13, -2.5, 22}, {width - 13, 2.5, 88}, Surface::White);
		Add(f, {13, -2.5, 112}, {width - 13, 2.5, 196}, Surface::White);
		Add(f, {width - 19, -6, 99}, {width - 6, 6, 102}, Surface::Steel); // the handles
	}

	/** The closed or ajar door of another flat, in a deep frame. Behind it is only darkness. The hinge is left (-1) or right (1). */
	void AddFlatDoor(const Frame& wall, double hinge, double open)
	{
		Add(wall, {-47, 0, 0}, {47, 1.2, 212}, Surface::Asphalt);
		Add(wall, {-56, 0, 0}, {-46, 11, 212}, Surface::Wood);
		Add(wall, {46, 0, 0}, {56, 11, 212}, Surface::Wood);
		Add(wall, {-56, 0, 211}, {56, 11, 221}, Surface::Wood);
		AddDoorLeaf(Place(wall, {hinge * 45.0, 3.6, 0}, hinge < 0.0 ? open : Pi - open), 89);
	}

	void AddWallLamp(const Frame& wall, bool lit)
	{
		Add(wall, {-4, 0, 178}, {4, 5, 196}, Surface::Steel);
		Add(wall, {-7, 4, 184}, {7, 12, 206}, lit ? Surface::WarmLight : Surface::White);
	}

	void AddExtinguisher(const Frame& wall)
	{
		Add(wall, {-7, 3, 62}, {7, 17, 108}, Surface::Fabric);
		Add(wall, {-5, 1, 62.5}, {5, 19, 107.5}, Surface::Fabric);
		Add(wall, {-3, 7, 108}, {3, 13, 114}, Surface::Steel);
		Add(wall, {-2, 5, 114}, {2, 20, 117}, Surface::Asphalt);
		AddLine(wall, {3, 10, 112}, {10, 11, 78}, 1.1, Surface::Asphalt);
	}

	/** Heel at the origin, toe along x. */
	void AddShoe(const Frame& f, Surface s)
	{
		Add(f, {0, -4.5, 0}, {28, 4.5, 6}, s);
		Add(f, {0.5, -4, 6}, {13, 4, 11}, s);
	}

	/** A snake plant: stiff upright leaves in a pot. */
	void AddPlant(const Frame& f, double size)
	{
		const double r = 0.17 * size, rim = 0.36 * size;
		Add(f, {-r, -r, 0}, {r, r, rim}, Surface::White);
		Add(f, {-r * 0.85, -r * 0.85, rim}, {r * 0.85, r * 0.85, rim + 1}, Surface::Asphalt);
		for (int leaf = 0; leaf < 6; ++leaf)
		{
			const double yaw = leaf * 2.4, width = 0.055 * size;
			const Frame blade = Sloped(f, {r * 0.4 * std::cos(yaw), r * 0.4 * std::sin(yaw), rim}, yaw, -0.09 - leaf % 3 * 0.09);
			Add(blade, {-0.01 * size, -width, 0}, {0.01 * size, width, (0.5 + leaf * 5 % 7 * 0.05) * size}, Surface::DarkConcrete);
		}
	}

	/** A desk with a computer; the person sits on the side of +y. */
	void AddWorkplace(const Frame& f)
	{
		Add(f, {-70, -35, 71}, {70, 35, 74}, Surface::Wood);
		Add(f, {-68, -33, 0}, {-65, 33, 71}, Surface::Steel);
		Add(f, {30, -30, 8}, {68, 32, 71}, Surface::White); // drawers
		Add(f, {-32, -20, 86}, {26, -17, 120}, Surface::Asphalt);
		Add(f, {-30, -17, 88}, {24, -16.6, 118}, Surface::Light);
		Add(f, {-10, -26, 74}, {4, -14, 88}, Surface::Asphalt);
		Add(f, {-26, 2, 74}, {18, 16, 76}, Surface::DarkConcrete); // keyboard
		Add(f, {44, 0, 74}, {52, 8, 84}, Surface::White);
	}

	void AddOfficeChair(const Frame& f)
	{
		AddLine(f, {-28, 0, 5}, {28, 0, 5}, 2.5, Surface::Asphalt);
		AddLine(f, {0, -28, 5}, {0, 28, 5}, 2.5, Surface::Asphalt);
		Add(f, {-3, -3, 5}, {3, 3, 44}, Surface::Steel);
		Add(f, {-24, -24, 44}, {24, 24, 52}, Surface::DarkConcrete);
		Add(f, {-22, 21, 60}, {22, 27, 104}, Surface::DarkConcrete);
	}

	/** Curtains on a rail, seen from the room: x along the window, y into the room. Each entry is a fold of cloth. */
	void AddCurtain(const Frame& wall, double from, double to, double bottom, double height, int folds, Surface s)
	{
		for (int n = 0; n < folds; ++n)
		{
			const double w = (to - from) / folds, x = from + n * w, deep = n % 2 == 0 ? 2.0 : 5.5;
			Add(wall, {x, deep, bottom}, {x + w, deep + 4.5, height}, s);
		}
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
		Add(sofa, {-34, -95, 4}, {42, 0, 42}, Surface::Fabric);
		Add(sofa, {-34, 1, 4}, {42, 95, 42}, Surface::Fabric);
		Add(sofa, {-40, -100, 0}, {-22, 100, 84}, Surface::Fabric);
		Add(sofa, {-34, -106, 0}, {42, -92, 60}, Surface::Fabric);
		Add(sofa, {-34, 92, 0}, {42, 106, 60}, Surface::Fabric);
		Add(Sloped(sofa, {-12, 66, 43}, 0.1, 1.2), {0, -22, -6}, {42, 22, 6}, Surface::White); // cushions
		Add(Sloped(sofa, {-10, -62, 43}, -0.2, 1.0), {0, -22, -6}, {42, 22, 6}, Surface::Drywall);
		Add(sofa, {-14, -34, 42}, {47, 24, 45}, Surface::Rubble); // a blanket, thrown off
		Add(Place(sofa, {60, -4, 1}, 0.3), {-16, -26, 0}, {14, 24, 5}, Surface::Rubble);

		Add(g, {588, 145, 1}, {772, 348, 2}, Surface::White); // the rug
		Add(g, {594, 151, 2}, {766, 342, 2.6}, Surface::Fabric);
		const Frame tea = Place(g, {738, 262, 2}, Pi * 0.5 + 0.06);
		Add(tea, {-58, -25, 36}, {58, 25, 40}, Surface::Wood);
		for (const double x : {-53.0, 49.0})
		{
			Add(tea, {x, -22, 0}, {x + 4, 22, 36}, Surface::Wood);
		}
		for (const double x : {-34.0, 24.0})
		{
			Add(tea, {x - 13, -22, 40}, {x + 13, 2, 41.4}, Surface::White);
			Add(tea, {x - 8, -17, 41.4}, {x + 1, -6, 44}, x < 0.0 ? Surface::Wood : Surface::Fabric);
			AddLine(tea, {x + 15, -20, 40.5}, {x + (x < 0.0 ? 15.0 : 9.0), 0, x < 0.0 ? 40.5 : 42.5}, 0.6, Surface::Steel);
		}
		Add(tea, {-20, 8, 40}, {-13, 15, 53}, Surface::Glass);
		Add(Place(tea, {38, 12, 40}, 0.6), {-7, -3.5, 0}, {7, 3.5, 7}, Surface::Glass); // the other glass fell over
		Add(tea, {-2, 6, 40}, {6, 14, 62}, Surface::DarkConcrete); // the bottle
		Add(tea, {0.5, 8.5, 62}, {3.5, 11.5, 71}, Surface::DarkConcrete);

		// The television has lost its programme.
		Add(g, {424, 112, 12}, {466, 296, 42}, Surface::Wood);
		Add(g, {428, 120, 1}, {460, 288, 12}, Surface::Asphalt);
		Add(g, {432, 184, 42}, {454, 224, 52}, Surface::Asphalt);
		Add(g, {438, 139, 50}, {443, 269, 124}, Surface::Asphalt);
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
		Add(g, {498, 342, 90}, {550, 386, 91}, Surface::Asphalt);
		Add(g, {502, 360, 91}, {524, 382, 104}, Surface::Steel); // the pot
		Add(g, {524, 369, 99}, {540, 373, 101}, Surface::Asphalt);
		Add(g, {530, 346, 91}, {546, 362, 91.5}, Surface::Ember);
		Add(g, {570, 345, 90}, {606, 380, 90.6}, Surface::Steel); // the sink
		Add(g, {586, 383, 90}, {589, 386, 114}, Surface::Steel);
		Add(g, {586, 364, 112}, {589, 386, 114}, Surface::Steel);
		Add(g, {494, 360, 152}, {573, 394, 216}, Surface::White); // cupboards, one of them open
		Add(g, {533, 359.4, 153}, {534.4, 360.2, 215}, Surface::Asphalt);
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
		AddPlant(Place(g, {742, 106, 1}), 78);

		// Coats and shoes at the door.
		Add(g, {697.5, -62, 170}, {700, 44, 178}, Surface::Wood);
		static constexpr Surface Cloth[] = {Surface::DarkConcrete, Surface::Fabric, Surface::Rubble};
		for (int n = 0; n < 3; ++n)
		{
			const double y = -42 + n * 33.0, low = n == 1 ? 104 : 78;
			Add(g, {689, y - 13, low}, {697, y + 13, 168}, Cloth[n]);
			Add(g, {691, y - 18, low + 14}, {698, y + 18, 160}, Cloth[n]); // the sleeves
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
		Add(g, {-1175, -264, 0}, {870, -136, 0.8}, Surface::Fabric); // the runner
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
		Add(g, {30, -1150, 0}, {870, -322, 0.6}, Surface::DarkConcrete); // carpet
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
		Add(Place(g, {301, -354, 107}, 0.2), {-18, -13, 0}, {18, 13, 25}, Surface::Drywall); // a box of files

		// Near the far door: tall cupboards that divide the room, one of them emptied.
		for (int n = 0; n < 3; ++n)
		{
			const double y = -617 + n * 46.0;
			Add(g, {692, y, 0}, {738, y + 45, 196}, Surface::Steel);
			Add(g, {691.2, y + 38, 92}, {692, y + 40, 108}, Surface::White);
		}
		Add(g, {691, -523, 8}, {692.2, -482, 190}, Surface::Asphalt);
		for (const double h : {70.0, 130.0})
		{
			Add(g, {690, -522, h}, {692.4, -483, h + 2.5}, Surface::Steel);
		}
		Add(Place(g, {690, -480, 0}, Pi - 0.5), {0, -1, 5}, {42, 1, 193}, Surface::Steel);
		Add(Place(g, {716, -560, 196}, 0.3), {-19, -26, 0}, {17, 24, 28}, Surface::Drywall);

		// In the middle: a desk on its side, the top towards the far door, and what stood on it.
		const Frame desk = OnSide(Place(g, {530, -920, 38}, -1.13));
		Add(desk, {-80, -38, 0}, {80, 52, 5}, Surface::Wood);
		Add(desk, {-76, -34, 5}, {-72, 48, 68}, Surface::Steel);
		Add(desk, {72, -34, 5}, {76, 48, 68}, Surface::Steel);
		const Frame monitor = Sloped(g, {606, -940, 4}, 0.9, 0.12);
		Add(monitor, {-28, -17, 0}, {28, 17, 3}, Surface::Asphalt);
		Add(Place(g, {556, -838, 0.6}, 1.9), {-22, -7, 0}, {22, 7, 2.5}, Surface::Asphalt);

		// Along the walls, almost as it was this morning.
		AddWorkplace(Place(g, {150, -1105, 0}));
		AddOfficeChair(Place(g, {175, -1020, 0}, 0.5));
		AddFoldingTable(Place(g, {330, -1040, 0}, 0.2));
		Add(Place(g, {360, -1040, 74}, 0.4), {-20, -16, 0}, {20, 16, 12}, Surface::White); // a tray of paper
		Add(g, {40, -760, 0}, {86, -560, 185}, Surface::Steel); // lockers
		for (int n = 1; n < 4; ++n)
		{
			Add(g, {85.8, -760 + n * 50.0 - 0.7, 6}, {86.6, -760 + n * 50.0 + 0.7, 180}, Surface::Asphalt);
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
		const Frame pram = Place(g, {908, -300, 0}, Pi * 0.5 - 0.1);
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
		Add(Place(g, {716, 496, 0}, 1.0), {-14, -10, 0}, {14, 10, 3}, Surface::White);
		AddPlant(OnBack(Place(g, {790, 800, 17}, 0.5)), 80);
		Add(Place(g, {770, 790, 0}, 0.5), {-24, -20, 0}, {20, 22, 2.5}, Surface::Asphalt);
		AddShoe(Place(g, {700, 690, 0}, 2.0), Surface::Asphalt);
		AddFire(g.ToWorld({930, 1040, 0}), 55);
		Add(g, {560, 586, 328}, {700, 614, 334}, Surface::Light);
	}

	void OpenPassages(Region where, std::vector<Storey>& plan)
	{
		const auto at = [&plan](int k) -> Storey& { return plan[static_cast<size_t>(k)]; };
		at(BridgeStorey).Outer[where == Region::Alder ? East : West][BridgeTile] = Facade::Open;
		for (const Passage& p : Passages)
		{
			if (p.Tower != where)
			{
				continue;
			}
			const bool east = where == Region::Alder; // the side of this tower that faces the wreck
			const int edge = east ? 5 : 0, next = east ? 4 : 1;
			Storey& s = at(p.TowerStorey);
			s.Outer[east ? East : West][p.J] = Facade::Open;
			s.Slab[edge][p.J] = s.Slab[next][p.J] = true;
			s.WallEast[east ? 4 : 0][p.J] = false;
			for (int up = 0; up < 2; ++up)
			{
				at(p.TowerStorey + up).Home[edge][p.J] = at(p.TowerStorey + up).Home[next][p.J] = false;
			}
			if (p.J < 2)
			{
				s.Slab[next][1] = true;
			}
			if (WreckEdge(p).z > p.TowerStorey * StoreyHeight)
			{
				// The rubble slopes down into this storey, and people on it need the height of two.
				at(p.TowerStorey + 1).Slab[edge][p.J] = false;
				at(p.TowerStorey + 1).Outer[east ? East : West][p.J] = Facade::Open;
			}
		}
	}

	/** Where the wreck's floor ends at a passage, in the middle of the row. */
	Vec3 WreckEdge(const Passage& p) const
	{
		const double x = p.Tower == Region::Alder ? -HalfWidth + 20.0 : HalfWidth - 20.0;
		return Wreck.ToWorld({x, TileCentre(p.J), p.WreckStorey * StoreyHeight});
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
				if (!s.Slab[i][j] && IsDeadEnd(where, k) && !(upright && IsStair(i, j)))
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
				else if (Rng.Chance(upright ? 0.08 : 0.05))
				{
					// Emergency lighting that still has power. From afar these are the lit windows.
					const double lx = x0 + Tile * 0.5, ly = y0 + Tile * 0.5;
					Add(f, {lx - 70, ly - 14, ceiling - 7}, {lx + 70, ly + 14, ceiling - 1}, Surface::Light);
				}
				EmitWall(f, x0 + Tile, y0, z, ceiling, true, PartitionAt(s.WallEast[i][j], i, j, i + 1, j, upright));
				EmitWall(f, x0, y0 + Tile, z, ceiling, false, PartitionAt(s.WallSouth[i][j], i, j, i, j + 1, upright));
			}
		}
		EmitColumns(f, z, ceiling);
		for (int side = 0; side < 4; ++side)
		{
			for (int n = 0; n < Tiles; ++n)
			{
				EmitFacade(f, static_cast<Side>(side), n, z, s.Outer[side][n], where,
					s.Home[side == West ? 0 : side == East ? Tiles - 1 : n][side == North ? 0 : side == South ? Tiles - 1 : n]);
			}
		}
		for (int stair = 0; stair < 2 && upright; ++stair)
		{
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
			ramp.X = {std::cos(angle), 0, std::sin(angle)};
			ramp.Z = {-std::sin(angle), 0, std::cos(angle)};
			ramp.Origin = f.ToWorld({x0, TileStart(5), z});
			Add(ramp, {0, 30, -SlabThickness}, {length, Tile - 30, 0}, Surface::DarkConcrete);
			AddNode(f.ToWorld({x0 + 40, TileCentre(5), z + 18}), where, k);
			AddNode(f.ToWorld({x0 + run * 0.5, TileCentre(5), z + StoreyHeight * 0.5}), where, k);
			AddNode(f.ToWorld({x0 + run - 40, TileCentre(5), z + StoreyHeight - 18}), where, k);
		}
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
			piece(0, Tile, z, top, Surface::DarkConcrete);
			return;
		}
		piece(0, 135, z, top, Surface::Drywall);
		piece(265, Tile, z, top, Surface::Drywall);
		piece(135, 265, z + 215, top, Surface::Drywall);
	}

	void EmitColumns(const Frame& f, double z, double top)
	{
		const double edge = HalfWidth - 25.0;
		for (int a = 0; a <= 3; ++a)
		{
			for (int b = 0; b <= 3; ++b)
			{
				const double x = Clamp(-HalfWidth + a * 800.0, -edge, edge), y = Clamp(-HalfWidth + b * 800.0, -edge, edge);
				Add(f, {x - 25, y - 25, z}, {x + 25, y + 25, top}, Surface::Concrete);
			}
		}
	}

	void EmitFacade(const Frame& f, Side side, int n, double z, Facade kind, Region where, bool home)
	{
		const auto piece = [&](double lo, double hi, double thickness, Surface s)
		{
			const double a = TileStart(n), b = a + Tile, outer = HalfWidth, inner = HalfWidth - thickness;
			switch (side)
			{
			case West: Add(f, {-outer, a, z + lo}, {-inner, b, z + hi}, s); break;
			case East: Add(f, {inner, a, z + lo}, {outer, b, z + hi}, s); break;
			case North: Add(f, {a, -outer, z + lo}, {b, -inner, z + hi}, s); break;
			case South: Add(f, {a, inner, z + lo}, {b, outer, z + hi}, s); break;
			}
		};
		const double top = StoreyHeight - SlabThickness;
		switch (kind)
		{
		case Facade::Window:
			piece(0, 90, WallThickness, Surface::Concrete);
			if (home || Rng.Chance(where == Region::Alder ? 0.85 : where == Region::Wreck ? 0.25 : 0.6))
			{
				piece(90, top, 2.0, Surface::Glass);
			}
			break;
		case Facade::Solid:
			piece(0, top, WallThickness, Surface::Concrete);
			break;
		case Facade::Missing:
			if (Rng.Chance(0.6))
			{
				piece(0, Rng.Range(20, 75), WallThickness, Surface::Rubble);
			}
			break;
		case Facade::Open:
			break;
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
	void EmitBurntStairs(const Frame& f, int stair, double z)
	{
		const double x0 = TileStart(StairI[stair]), y0 = TileStart(StairJ[stair]);
		const double up = z + StoreyHeight;
		Add(f, {x0, y0, up - SlabThickness}, {x0 + Tile, y0 + Tile, up}, Surface::Rubble);
		Add(f, {x0 + 40, y0 + 30, z + 10}, {x0 + Tile - 60, y0 + 196, z + 95}, Surface::Rubble); // the way up from below stays open
		// Under the upper flight, where nobody has to walk.
		AddFire(f.ToWorld({x0 + Tile * 0.5, y0 + 300, up}), 55);
		AddFire(f.ToWorld({x0 + Tile * 0.5, y0 + 110, z + 95}), 60);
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
		}
		else if (kind < 0.7)
		{
			Add(f, {cx - 45, cy - 25, z}, {cx + 45, cy + 25, z + 135}, Surface::Steel); // filing cabinets
		}
		else
		{
			Add(f, {cx - 65, cy - 14, z}, {cx + 65, cy + 14, z + 110}, Surface::Rubble); // chest-high cover
		}
	}

	void AddFire(const Vec3& at, double size)
	{
		Fires.push_back({at, size});
		const Frame world;
		for (int n = 0; n < 3; ++n)
		{
			const Vec3 c = at + Vec3{Rng.Range(-0.5, 0.5) * size, Rng.Range(-0.5, 0.5) * size, 0};
			const double r = Rng.Range(0.15, 0.4) * size;
			Add(world, c - Vec3{r, r, 0}, c + Vec3{r, r, Rng.Range(4, 14)}, n == 0 ? Surface::Ember : Surface::DarkConcrete);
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
			Add(corner, {-65, -35, 70}, {65, 35, 74}, Surface::Wood);
			Add(corner, {-63, -33, 0}, {-58, 33, 70}, Surface::Wood);
			Add(corner, {58, -33, 0}, {63, 33, 70}, Surface::Wood);
			Add(corner, {-28, -14, 84}, {28, -11, 118}, Surface::Steel);
			Add(corner, {-26, -11, 86}, {26, -10, 116}, Surface::Light);
			Add(corner, {-4, -16, 74}, {4, -12, 84}, Surface::Steel);
			Add(corner, {40, 5, 74}, {48, 13, 84}, Surface::White);
			Add(corner, {-30, 45, 0}, {12, 70, 45}, Surface::Fabric);
		}
		else
		{
			// A full bookcase and an armchair next to it.
			Add(corner, {-65, -60, 0}, {65, -56, 190}, Surface::Wood);
			for (int shelf = 0; shelf < 4; ++shelf)
			{
				const double h = 10 + shelf * 48.0;
				Add(corner, {-65, -56, h}, {65, -30, h + 3}, Surface::Wood);
				Add(corner, {-60, -54, h + 3}, {Rng.Range(-20, 60), -34, h + Rng.Range(26, 34)}, shelf % 2 == 0 ? Surface::Fabric : Surface::White);
			}
			Add(corner, {-40, 0, 0}, {40, 65, 42}, Surface::Fabric);
			Add(corner, {-40, 50, 42}, {40, 65, 92}, Surface::Fabric);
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
			Add(tile, {-125, 100, 76}, {-90, 135, 90}, Surface::White);
			for (const double c : {-118.0, -108.0, -98.0})
			{
				Add(tile, {c - 1, 116, 90}, {c + 1, 118, 97}, Surface::White);
				Add(tile, {c - 1, 116, 97}, {c + 1, 118, 100}, Surface::WarmLight);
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
			Add(tile, {-165, -160, 0}, {-125, -120, 110}, Surface::Steel); // loudspeaker
			break;
		default: // a sofa pushed out of place and a chair knocked over
			Add(tile, {-170, -165, 0}, {-60, -90, 42}, Surface::Fabric);
			Add(tile, {-170, -165, 42}, {-60, -145, 86}, Surface::Fabric);
			Add(tile, {80, 100, 0}, {125, 104, 45}, Surface::Wood);
			Add(tile, {80, 60, 0}, {84, 100, 42}, Surface::Wood);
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
		};
		switch (static_cast<int>(Rng.Unit() * 4.0))
		{
		case 0: // bedroom, with the covers thrown back
			Add(room, {8, -105, 0}, {128, 100, 28}, Surface::Wood);
			Add(room, {10, -102, 28}, {126, 98, 48}, Surface::White);
			Add(room, {25, -98, 48}, {110, -62, 60}, Surface::White);
			Add(room, {8, 0, 48}, {118, 100, 56}, Surface::Fabric);
			Add(room, {8, 112, 0}, {46, 150, 52}, Surface::Wood);
			lamp(27, 131, 52);
			break;
		case 1: // living room
			Add(room, {8, -105, 0}, {95, 85, 42}, Surface::Fabric);
			Add(room, {8, -105, 42}, {28, 85, 86}, Surface::Fabric);
			Add(room, {28, -105, 42}, {95, -90, 60}, Surface::Fabric);
			Add(room, {112, -60, 34}, {150, 40, 38}, Surface::Wood);
			Add(room, {118, -55, 0}, {144, -50, 34}, Surface::Wood);
			Add(room, {118, 30, 0}, {144, 35, 34}, Surface::Wood);
			Add(room, {125, -20, 38}, {133, -12, 48}, Surface::White);
			Add(room, {120, 5, 38}, {141, 20, 40}, Surface::White);
			Add(room, {25, 118, 0}, {29, 122, 130}, Surface::Steel);
			lamp(27, 120, 110);
			break;
		case 2: // kitchen
			Add(room, {4, -150, 0}, {64, 85, 86}, Surface::White);
			Add(room, {4, -150, 86}, {66, 85, 91}, Surface::Wood);
			Add(room, {4, 90, 0}, {68, 150, 182}, Surface::White);
			Add(room, {18, -120, 91}, {46, -92, 108}, Surface::Steel);
			Add(room, {20, -30, 91}, {44, -6, 97}, Surface::White);
			Add(room, {30, 30, 91}, {38, 38, 118}, Surface::Glass);
			break;
		default: // dinner still on the table
			Add(room, {40, -85, 72}, {125, 85, 76}, Surface::Wood);
			Add(room, {76, -70, 0}, {88, -60, 72}, Surface::Wood);
			Add(room, {76, 60, 0}, {88, 70, 72}, Surface::Wood);
			for (const double y : {-50.0, 0.0, 50.0})
			{
				Add(room, {48, y - 12, 76}, {72, y + 12, 78}, Surface::White);
				Add(room, {78, y + 14, 76}, {84, y + 20, 90}, Surface::Glass);
			}
			Add(room, {95, -14, 76}, {120, 14, 86}, Surface::White);
			Add(room, {4, -70, 0}, {34, -32, 45}, Surface::Wood);
			Add(room, {4, 32, 0}, {34, 70, 45}, Surface::Wood);
			Add(room, {4, 105, 0}, {44, 150, 80}, Surface::Wood);
			lamp(24, 128, 80);
			break;
		}
	}

	void EmitRoof(const Frame& f, int storeys, Region where)
	{
		const double z = storeys * StoreyHeight;
		for (int i = 0; i < Tiles; ++i)
		{
			for (int j = 0; j < Tiles; ++j)
			{
				if (IsStair(i, j))
				{
					continue;
				}
				Add(f, {TileStart(i), TileStart(j), z - SlabThickness}, {TileStart(i) + Tile, TileStart(j) + Tile, z}, Surface::Concrete);
				AddNode(f.ToWorld({TileCentre(i), TileCentre(j), z}), where, storeys);
			}
		}
		for (int stair = 0; stair < 2; ++stair)
		{
			const double x0 = TileStart(StairI[stair]), y0 = TileStart(StairJ[stair]);
			const double front = StairFront[stair] < StairI[stair] ? x0 : x0 + Tile;
			const double back = StairFront[stair] < StairI[stair] ? x0 + Tile : x0;
			Add(f, {x0, y0 - 6, z}, {x0 + Tile, y0 + 6, z + 110}, Surface::DarkConcrete);
			Add(f, {x0, y0 + Tile - 6, z}, {x0 + Tile, y0 + Tile + 6, z + 110}, Surface::DarkConcrete);
			Add(f, {back - 6, y0, z}, {back + 6, y0 + Tile, z + 110}, Surface::DarkConcrete);
			Add(f, {front - 6, y0, z}, {front + 6, y0 + 200, z + 110}, Surface::DarkConcrete);
		}
		for (int side = 0; side < 4; ++side)
		{
			for (int n = 0; n < Tiles; ++n)
			{
				const double a = TileStart(n), b = a + Tile, o = HalfWidth, i = HalfWidth - WallThickness;
				const Vec3 lo = side == West ? Vec3{-o, a, z} : side == East ? Vec3{i, a, z} : side == North ? Vec3{a, -o, z} : Vec3{a, i, z};
				const Vec3 hi = side == West ? Vec3{-i, b, z} : side == East ? Vec3{o, b, z} : side == North ? Vec3{b, -i, z} : Vec3{b, o, z};
				Add(f, lo, hi + Vec3{0, 0, 105}, Surface::Concrete);
			}
		}
		Add(f, {500, -900, z}, {900, -600, z + 220}, Surface::Steel); // plant room
		Add(f, {-900, 700, z}, {-600, 1000, z + 160}, Surface::Steel);
	}

	bool InsideWreck(const Vec3& world, double margin) const
	{
		const Vec3 p = Wreck.ToLocal(world);
		return std::fabs(p.x) < HalfWidth + margin && std::fabs(p.y) < HalfWidth + margin
			&& p.z > 0.0 && p.z < WreckStoreys * StoreyHeight + margin;
	}

	/** Removes everything the wreck went through in a standing tower, above the floor of the given storey. */
	void Carve(const Frame& tower, int storey)
	{
		const auto crushed = [&](const Block& b)
		{
			if (std::fabs(b.Box.Origin.x - tower.Origin.x) > HalfWidth || std::fabs(b.Box.Origin.y) > HalfWidth
				|| b.Box.Origin.z < storey * StoreyHeight)
			{
				return false;
			}
			for (int n = 0; n < 27; ++n)
			{
				const Vec3 corner{(n % 3 - 1) * b.Half.x * 0.95, (n / 3 % 3 - 1) * b.Half.y * 0.95, (n / 9 - 1) * b.Half.z * 0.95};
				if (InsideWreck(b.Box.ToWorld(corner), 5.0))
				{
					return true;
				}
			}
			return false;
		};
		Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), crushed), Blocks.end());
	}

	/**
	 * The way up the wreck. From odd storeys a hanging slab leads south to the next one, from even storeys
	 * another leads north on the other side, so every storey has to be crossed.
	 */
	static bool IsWreckRoute(int k, int i, int j)
	{
		for (const Passage& p : Passages)
		{
			if (p.WreckStorey == k && p.J == j && (p.Tower == Region::Alder ? i <= 1 : i >= 2))
			{
				return true;
			}
		}
		if (k % 2 == 1)
		{
			return (j == 2 && i >= 2) || (i == 2 && j <= 2) || (i == 1 && j == 0) || (k == 1 && i == 5 && j == 3);
		}
		return (j == 3 && (i == 1 || i == 2)) || (i == 2 && j >= 2) || (j == 5 && i >= 2 && i <= 4);
	}
	/** Where the slab of this storey broke loose to become the way up from the one below. */
	static bool IsWreckHole(int k, int i, int j)
	{
		return k % 2 == 1 ? i == 4 && (j == 3 || j == 4) : i == 1 && (j == 1 || j == 2);
	}

	void BuildWreck()
	{
		for (int k = 0; k < WreckStoreys; ++k)
		{
			Storey s = PlanStorey(Region::Wreck, k + 1, WreckStoreys);
			for (int i = 0; i < Tiles; ++i)
			{
				for (int j = 0; j < Tiles; ++j)
				{
					const bool route = IsWreckRoute(k, i, j);
					s.Slab[i][j] = k > 0 && !IsWreckHole(k, i, j) && (route || Rng.Chance(0.7));
					// Doorways are too low to pass at this angle, so nothing may stand across the way up.
					const auto open = [k](int a, int b) { return IsWreckRoute(k, a, b) || IsWreckHole(k + 1, a, b); };
					s.WallEast[i][j] = s.WallEast[i][j] && !open(i, j) && !open(i + 1, j);
					s.WallSouth[i][j] = s.WallSouth[i][j] && !open(i, j) && !open(i, j + 1);
				}
			}
			for (const Passage& p : Passages)
			{
				if (p.WreckStorey == k)
				{
					s.Outer[p.Tower == Region::Alder ? West : East][p.J] = Facade::Open;
				}
			}
			if (k == 0)
			{
				for (auto& side : s.Outer)
				{
					for (Facade& outer : side)
					{
						outer = Rng.Chance(0.25) ? Facade::Solid : Facade::Missing;
					}
				}
			}
			EmitStorey(Wreck, s, k, Region::Wreck);
			if (k > 0 && k + 1 < WreckStoreys && !IsDeadEnd(Region::Wreck, k + 1))
			{
				EmitHangingSlab(k);
			}
		}

		// Up from the street to the first floor that is still there.
		const Vec3 foot{50, 0, 0}, head = Wreck.ToWorld({TileStart(5) + 4.0, 0, StoreyHeight});
		const double angle = std::atan2(head.z - foot.z, head.x - foot.x);
		Frame ramp;
		ramp.Origin = foot;
		ramp.X = {std::cos(angle), 0, std::sin(angle)};
		ramp.Z = {-std::sin(angle), 0, std::cos(angle)};
		Add(ramp, {0, 40, -SlabThickness}, {Length(head - foot), Tile - 40, 0}, Surface::DarkConcrete);
		AddNode({foot.x - 120, Tile * 0.5, 0}, Region::Street, 0);
		AddNode({foot.x + 40, Tile * 0.5, 40 * std::tan(angle)}, Region::Wreck, 0);
		AddNode({(foot.x + head.x) * 0.5, Tile * 0.5, (foot.z + head.z) * 0.5}, Region::Wreck, 0);
		for (const Passage& p : Passages)
		{
			EmitPassage(p);
		}
		EmitTornEdges();
	}

	/** A slope of debris from the wreck's floor onto the floor of the neighbour. */
	void EmitPassage(const Passage& p)
	{
		const double way = p.Tower == Region::Alder ? -1.0 : 1.0;
		const double face = p.Tower == Region::Alder ? Alder.Origin.x + HalfWidth : Birch.Origin.x - HalfWidth;
		Vec3 from = WreckEdge(p);
		AddNode(from, Region::Wreck, p.WreckStorey);
		if (p.Tower == Region::Alder)
		{
			// The floor rises towards its western edge, which would stand out of a slope that begins further in.
			from = Wreck.ToWorld({-HalfWidth, TileCentre(p.J), p.WreckStorey * StoreyHeight});
		}
		const double height = p.TowerStorey * StoreyHeight, gap = (face - from.x) * way;
		const double run = std::max(gap + 25.0, std::fabs(from.z - height) / 0.62);
		const Vec3 to{from.x + way * run, from.y, height};
		Frame slope;
		slope.Origin = from;
		slope.X = Normalized(to - from);
		slope.Y = {0, way, 0};
		slope.Z = Cross(slope.X, slope.Y);
		Add(slope, {0, -165, -SlabThickness}, {Length(to - from), 165, 0}, Surface::Rubble);
		AddNode((from + to) * 0.5, Region::Wreck, p.WreckStorey);
		AddNode(to + Vec3{way * 25.0, 0, 0}, p.Tower, p.TowerStorey);
	}

	void EmitHangingSlab(int k)
	{
		const bool south = k % 2 == 1;
		const double run = Tile * 2.0, angle = std::atan2(StoreyHeight, run), z = k * StoreyHeight;
		const double x0 = TileStart(south ? 1 : 4), y0 = south ? TileStart(1) : TileStart(5), way = south ? 1.0 : -1.0;
		Frame slab;
		slab.Origin = Wreck.ToWorld({x0, y0, z});
		slab.X = Wreck.X;
		slab.Y = Wreck.Y * (way * std::cos(angle)) + Wreck.Z * std::sin(angle);
		slab.Z = Cross(slab.X, slab.Y);
		const double under = south ? -SlabThickness : 0.0;
		Add(slab, {30, 0, under}, {Tile - 30, std::hypot(run, StoreyHeight), under + SlabThickness}, Surface::DarkConcrete);
		for (const double t : {0.06, 0.5, 0.94})
		{
			AddNode(Wreck.ToWorld({x0 + Tile * 0.5, y0 + way * run * t, z + StoreyHeight * t}), Region::Wreck, k);
		}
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
			// All around the lower rim, but clear of the way in.
			const bool lengthwise = Rng.Chance(0.5);
			const double along = Rng.Range(-HalfWidth, HalfWidth), edge = Rng.Chance(0.5) ? HalfWidth : -HalfWidth;
			const Vec3 at = Wreck.ToWorld({lengthwise ? along : edge, lengthwise ? edge : along, Rng.Range(-30, 320)});
			if ((std::fabs(at.y - 200.0) < 330.0 && at.x > -100.0) || (at.y < -600.0 && at.x < -700.0))
			{
				continue;
			}
			const Frame f = turned(at);
			if (n % 3 != 0)
			{
				const double reach = Rng.Range(60, 190);
				Add(f, {-reach, -1.6, -1.6}, {reach, 1.6, 1.6}, Surface::Steel);
			}
			else
			{
				const double size = Rng.Range(30, 120);
				Add(f, {-size, -size * 0.8, -9}, {size, size * 0.8, 9}, Surface::Rubble);
			}
		}
		for (int n = 0; n < 70; ++n)
		{
			const double y = Rng.Range(-HalfWidth, HalfWidth), up = Rng.Range(0, 6.0 * StoreyHeight);
			if (std::fabs(y + 200.0) < 380.0) // the row of the passages
			{
				continue;
			}
			const double size = Rng.Range(25, 130);
			const Vec3 at{Birch.Origin.x - HalfWidth + Rng.Range(-60, 160) + up * 0.27, y, 15 * StoreyHeight + up};
			Add(turned(at), {-size, -size * 0.7, -size * 0.12}, {size, size * 0.7, size * 0.12}, Surface::Rubble);
			if (n % 12 == 0)
			{
				AddFire(at, 100);
			}
		}
	}

	/** The bridge high above the top of the wreck. The blast took its middle, so it leads nowhere. */
	void BuildBridge()
	{
		const double start = Alder.Origin.x + HalfWidth, end = Birch.Origin.x - HalfWidth;
		BuildSpan({start, TileCentre(BridgeTile), BridgeStorey * StoreyHeight}, {1, 0, 0}, end - start);
	}

	/** A walkway 3 metres wide with rails that are missing here and there. */
	void BuildSpan(const Vec3& start, const Vec3& along, double length)
	{
		Frame f;
		f.Origin = start;
		f.X = along;
		f.Y = Cross(f.Z, along);
		const int pieces = static_cast<int>(std::ceil(length / 400.0));
		const double piece = length / pieces;
		const int storey = static_cast<int>(std::lround(start.z / StoreyHeight));
		for (int n = 0; n < pieces; ++n)
		{
			if (n > 2 && n < pieces - 3)
			{
				continue;
			}
			const double a = n * piece, b = a + piece;
			Add(f, {a, -150, -SlabThickness}, {b, 150, 0}, Surface::Concrete);
			for (const double side : {-1.0, 1.0})
			{
				if (Rng.Chance(0.8))
				{
					Add(f, {a, side * 145 - 5, 0}, {b, side * 145 + 5, 110}, Surface::Steel);
				}
			}
			AddNode(f.ToWorld({(a + b) * 0.5, 0, 0}), Region::Bridge, storey);
		}
	}

	/** Cedar as it looked from outside before the blast. Nobody gets in, so there is only a shell with lit windows. */
	void BuildStandingCedar()
	{
		Stage = Moment::Before;
		Frame cedar;
		cedar.Origin = {CedarX, 0, 0};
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
					EmitFacade(cedar, static_cast<Side>(side), n, z, Facade::Window, Region::Alder, true);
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
		Places.PartyStart = alder(3.5, 0.5);
		Places.PartyCentre = alder(4.5, 1.5);
		Places.Cake = alder(4.5, 2.5) + Vec3{-107, 117, 0};
		Places.Doorway = alder(4.5, 3.0);
		Places.PhoneCall = alder(4.85, 3.5);
		Places.NeighbourLamp = {CedarX - HalfWidth + 40, Alder.Origin.y + TileCentre(1), PartyStorey * StoreyHeight + 130};
		Places.CedarPivot = {CedarX + HalfWidth, 0, 0};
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
	/** A wall seen from in front: x to the right, y out of the wall, z up. */
	static Frame OnWall(const Frame& f, const Vec3& at, const Vec3& out)
	{
		return {f.ToWorld(at), Cross(out, f.Z), out, f.Z};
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
	enum class Pose { Upright, Back, Side };
	void AddChair(Frame f, Pose pose)
	{
		if (pose != Pose::Upright)
		{
			f = pose == Pose::Back ? OnBack(f) : OnSide(f);
			f.Origin = f.Origin + (pose == Pose::Back ? f.X : f.Y) * 21.0;
		}
		Add(f, {-21, -21, 43}, {21, 21, 47}, Surface::Wood);
		Add(f, {-21, -21, 60}, {-18, 21, 92}, Surface::Wood);
		for (const double y : {-21.0, 18.0})
		{
			Add(f, {-21, y, 0}, {-18, y + 3, 60}, Surface::Wood);
			Add(f, {18, y, 0}, {21, y + 3, 43}, Surface::Wood);
		}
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
		Add(f, {-75, -30, 71}, {75, 30, 74}, Surface::White);
		for (const double x : {-62.0, 62.0})
		{
			AddLine(f, {x, -26, 0}, {x, 26, 71}, 1.5, Surface::Steel);
			AddLine(f, {x, 26, 0}, {x, -26, 71}, 1.5, Surface::Steel);
		}
	}

	void AddStretcher(const Frame& f, bool blanket)
	{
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
	}

	void AddCrate(const Frame& f)
	{
		Add(f, {-38, -26, 0}, {38, 26, 34}, Surface::Wood);
		Add(f, {-39, -27, 28}, {39, 27, 31}, Surface::Steel);
		Add(f, {-12, 26, 8}, {12, 26.6, 22}, Surface::White);
	}

	/** A site lamp on a stand. The glowing side faces the target, and it is big enough for the game to light a room with. */
	void AddWorkLamp(const Frame& f, const Vec3& foot, const Vec3& target)
	{
		const Vec3 head = foot + Vec3{0, 0, 185};
		AddLine(f, foot, head, 1.8, Surface::Steel);
		for (int leg = 0; leg < 3; ++leg)
		{
			const double yaw = leg * 2.0 * Pi / 3.0;
			AddLine(f, foot + Vec3{38 * std::cos(yaw), 38 * std::sin(yaw), 1}, foot + Vec3{0, 0, 60}, 1.3, Surface::Steel);
		}
		Frame lamp;
		lamp.Origin = f.ToWorld(head);
		lamp.Z = Normalized(f.ToWorld(foot) - f.ToWorld(target) + Vec3{0, 0, 185});
		lamp.X = Normalized(Cross(Vec3{0, 0, 1}, lamp.Z));
		lamp.Y = Cross(lamp.Z, lamp.X);
		Add(lamp, {-20, -15, -4}, {20, 15, 6}, Surface::Steel);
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
			{15, 1, 1, East, South}, {14, 2, 2, East, North}, {13, 2, 1, East, South}, {13, 3, 1, West, South}};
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
				const Frame face = OnWall(Wreck, at(c.A, c.B, z) + out * 25.0, Wreck.X * out.x + Wreck.Y * out.y);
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
				Add(Wreck, foot + Vec3{25, -28, 0}, foot + Vec3{46, 22, 3}, Surface::Drywall);
				Add(Wreck, foot + Vec3{25, -16, 3}, foot + Vec3{36, 12, 7}, Surface::Drywall);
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
				AddLine(Wreck, last, next, 1.0, Surface::Fabric);
				last = next;
			}
		};
		wire(17, 1, 0, 1, 1);
		wire(17, 1, 1, 2, 1);
		wire(16, 2, 1, 2, 2);
		wire(16, 2, 2, 2, 3);
		wire(16, 3, 1, 3, 2);
		wire(13, 2, 1, 3, 1);

		// The open tool case slid down the floor until a column stopped it: a drill, two bits and a reel of wire.
		const Vec3 column = at(2, 1, 17 * StoreyHeight);
		Places.DrilledColumns = Wreck.ToWorld(column + Vec3{-75, 45, 0});
		const Frame tools = Place(Wreck, column + Vec3{-62, 0, 0}, 0.2);
		Add(tools, {-22, -34, 0}, {22, 34, 4}, Surface::Steel);
		Add(tools, {-22, -34, 4}, {-20, 34, 13}, Surface::Steel);
		Add(tools, {20, -34, 4}, {22, 34, 13}, Surface::Steel);
		Add(tools, {-26, -34, 4}, {-24, 34, 46}, Surface::Steel); // the lid
		Add(tools, {-14, -28, 4}, {-4, 4, 14}, Surface::Fabric);
		Add(tools, {-12, -14, 4}, {4, -6, 13}, Surface::Fabric);
		Add(tools, {-10.5, 4, 8}, {-7.5, 30, 11}, Surface::White);
		Add(tools, {8, -26, 4}, {11, 8, 7}, Surface::White);
		Add(tools, {2, 14, 4}, {18, 30, 18}, Surface::Fabric);
		AddList(Place(Wreck, column + Vec3{-110, 55, 0}, 0.5), 5);
	}

	/** An old man's tidy room, two minutes after the floor became a slope. Everything he owned went to the low wall. */
	void BuildShutRoom()
	{
		constexpr int K = 9;
		const double z = K * StoreyHeight, top = z + StoreyHeight - SlabThickness;
		const double x0 = TileStart(5), low = HalfWidth - WallThickness, y0 = TileStart(2), y1 = TileStart(3);
		Add(Wreck, {x0, y0 - 6, z}, {HalfWidth, y0 + 6, top}, Surface::Drywall);
		Add(Wreck, {x0, y1 - 6, z}, {HalfWidth, y1 + 6, top}, Surface::Drywall);
		// What hangs still hangs straight down, so the room around it looks as crooked as it is.
		const auto plumb = [&](const Vec3& nail)
		{
			Frame f;
			f.Origin = Wreck.ToWorld(nail);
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
		for (int n = 0; n < 12; ++n)
		{
			const Frame book = Place(Wreck, {low - Extra.Range(205, 270), y1 - Extra.Range(15, 110), z}, Extra.Range(0, Pi));
			Add(book, {-8, -11, 0}, {8, 11, 3}, n % 3 == 0 ? Surface::White : n % 3 == 1 ? Surface::Fabric : Surface::DarkConcrete);
		}

		// His armchair, still facing the room, with the radio and the tea next to it.
		const Frame chair = Place(Wreck, {low - 50, y0 + 215, z}, Pi + 0.12);
		Add(chair, {-34, -34, 8}, {38, 34, 40}, Surface::Fabric);
		Add(chair, {-44, -40, 0}, {-30, 40, 100}, Surface::Fabric);
		Add(chair, {-34, -44, 0}, {36, -32, 58}, Surface::Fabric);
		Add(chair, {-34, 32, 0}, {36, 44, 58}, Surface::Fabric);
		Add(chair, {-30, -26, 40}, {-18, 26, 66}, Surface::White);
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

		int k = 28;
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
		k = 27;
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
			}
		}
		AddCrate(Place(Birch, Spot(4, 3, k, -150, 68), 0.1));
		AddCrate(Place(Birch, Spot(4, 3, k, -150, 68) + Vec3{0, 0, 34}, -0.1));
		AddWorkLamp(Birch, Spot(4, 3, k, 172, 178), Spot(4, 3, k, 0, -80));

		// They searched on the way down: a panel at each door, with one stroke for every person found behind it.
		for (k = 28; k > BurningStorey; --k)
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
			if (k < 27 && k % 2 == 0)
			{
				for (int n = 0; n < 2; ++n)
				{
					AddList(Place(Birch, Spot(4, 4, k, Extra.Range(-90, 20), Extra.Range(-150, 150)), Extra.Range(0, Pi)), 4);
				}
			}
		}
		AddCrate(Place(Birch, Spot(4, 4, 25, 130, -140), 0.2));
		AddStretcher(Place(Birch, Spot(4, 4, 23, 118, 60), 0.15), true);
		AddStretcher(OnBack(Place(Birch, Spot(4, 4, 20, 100, 165) + Vec3{0, 0, 28}, Pi * 0.5)), false);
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
		const Frame luggage = at(Region::Birch, 4, 3, 22, 125, 120, 0, 0.3);
		Add(luggage, {-34, -13, 3}, {34, 13, 52}, Surface::DarkConcrete);
		Add(luggage, {-12, -2, 52}, {12, 2, 57}, Surface::Steel);
		Add(luggage, {-26, -13.6, 3}, {-22, 13.6, 52.6}, Surface::Wood);
		Add(luggage, {22, -13.6, 3}, {26, 13.6, 52.6}, Surface::Wood);
		Add(luggage, {-20, -11, 52}, {-13, 5, 52.5}, Surface::White);
		Add(luggage, {14, -9, 52}, {21, 7, 52.5}, Surface::White);
		Add(luggage, {-30, -40, 0}, {-2, -26, 27}, Surface::Fabric);
		Add(luggage, {-20, -34, 27}, {-12, -32, 31}, Surface::White);
		Add(luggage, {8, -44, 0}, {17, -20, 3}, Surface::White);
		Add(luggage, {21, -42, 0}, {30, -18, 3}, Surface::White);
	}

	void BuildStreet()
	{
		const Frame world;
		const double x0 = -5000, x1 = 6300, y0 = -3400, y1 = 3400;
		Add(world, {x0, y0, -60}, {x1, y1, -2}, Surface::Asphalt);
		// The surrounding blocks close the arena. Most still have lights on, a few burn at the top.
		const auto block = [&](const Vec3& lo, Vec3 hi, Side towards)
		{
			hi.z = Rng.Range(1400, 4200);
			Add(world, lo, hi, Surface::DarkConcrete);
			const bool alongX = towards == North || towards == South;
			const double face = towards == North ? lo.y : towards == South ? hi.y : towards == West ? lo.x : hi.x;
			const double a = alongX ? lo.x : lo.y, b = alongX ? hi.x : hi.y;
			for (double z = 250; z < hi.z - 250; z += 340)
			{
				for (double c = a + 130; c < b - 200; c += 230)
				{
					if (!Rng.Chance(0.1))
					{
						continue;
					}
					const Surface pane = Rng.Chance(0.75) ? Surface::WarmLight : Surface::Light;
					if (alongX)
					{
						Add(world, {c, face - 2, z}, {c + 110, face + 2, z + 150}, pane);
					}
					else
					{
						Add(world, {face - 2, c, z}, {face + 2, c + 110, z + 150}, pane);
					}
				}
			}
			if (Rng.Chance(0.25))
			{
				AddFire({(lo.x + hi.x) * 0.5, (lo.y + hi.y) * 0.5, hi.z}, 350);
			}
		};
		for (double a = x0; a < x1; a += 1450)
		{
			const double b = std::min(a + 1450, x1);
			block({a, y0 - 1200, -60}, {b, y0, 0}, South);
			block({a, y1, -60}, {b, y1 + 1200, 0}, North);
		}
		for (double a = y0; a < y1; a += 1300)
		{
			const double b = std::min(a + 1300, y1);
			block({x0 - 1200, a, -60}, {x0, b, 0}, East);
			block({x1, a, -60}, {x1 + 1200, b, 0}, West);
		}
		const auto outdoors = [this](double x, double y, double margin)
		{
			for (const Frame* tower : {&Alder, &Birch})
			{
				if (std::fabs(x - tower->Origin.x) < HalfWidth + margin && std::fabs(y - tower->Origin.y) < HalfWidth + margin)
				{
					return false;
				}
			}
			return true;
		};
		for (int n = 0; n < 34; ++n)
		{
			const double x = Rng.Range(x0 + 400, x1 - 400), y = Rng.Range(y0 + 400, y1 - 400), yaw = Rng.Range(0, Pi);
			const bool underWreck = std::fabs(x) < 1700 && std::fabs(y) < 1500;
			if (underWreck || !outdoors(x, y, 420))
			{
				continue;
			}
			Frame car;
			car.Origin = {x, y, 0};
			car.X = {std::cos(yaw), std::sin(yaw), 0};
			car.Y = {-std::sin(yaw), std::cos(yaw), 0};
			const Surface body = Rng.Chance(0.35) ? Surface::White : Surface::Steel;
			Add(car, {-225, -90, 25}, {225, 90, 85}, body);
			Add(car, {-120, -78, 85}, {95, 78, 145}, Surface::Glass);
			Add(car, {-110, -80, 145}, {80, 80, 150}, body);
			const double fate = Rng.Unit();
			if (fate < 0.25)
			{
				AddFire({x, y, 150}, 90);
			}
			else if (fate < 0.7)
			{
				// Left with the lights on and the driver's door open.
				Add(car, {225, -80, 55}, {228, -50, 70}, Surface::WarmLight);
				Add(car, {225, 50, 55}, {228, 80, 70}, Surface::WarmLight);
				Add(car, {30, 90, 30}, {36, 175, 125}, body);
			}
		}
		// Street lamps, most of them still lit.
		for (double x = x0 + 500; x < x1; x += 1100)
		{
			for (const double y : {y0 + 180, y1 - 180})
			{
				const double in = y < 0 ? 1.0 : -1.0;
				Add(world, {x - 6, y - 6, -2}, {x + 6, y + 6, 560}, Surface::Steel);
				Add(world, {x - 5, std::min(y, y + in * 140), 552}, {x + 5, std::max(y, y + in * 140), 560}, Surface::Steel);
				Add(world, {x - 14, y + in * 115 - 25, 544}, {x + 14, y + in * 115 + 25, 552}, Rng.Chance(0.7) ? Surface::WarmLight : Surface::Steel);
			}
		}
		// A pavement cafe on each long side, left in a hurry.
		for (int n = 0; n < 14; ++n)
		{
			const bool north = n < 7;
			const double x = (north ? -1200 : 1500) + n % 7 * 260.0, y = north ? y0 + 420 : y1 - 420;
			Add(world, {x - 35, y - 35, 72}, {x + 35, y + 35, 75}, Surface::White);
			Add(world, {x - 4, y - 4, -2}, {x + 4, y + 4, 72}, Surface::Steel);
			Add(world, {x - 20, y - 18, 75}, {x - 12, y - 10, 85}, Surface::White);
			Add(world, {x + 55, y - 20, -2}, {x + 95, y + 20, 44}, Surface::Wood);
			if (Rng.Chance(0.6))
			{
				Add(world, {x + 5, y + 60, -2}, {x + 40, y + 78, 26}, Surface::Fabric); // a dropped bag
			}
		}
		// Debris around the foot of the leaning tower.
		for (int n = 0; n < 90; ++n)
		{
			const double x = Rng.Range(-1150, Birch.Origin.x - HalfWidth - 150), y = Rng.Range(-1700, 1700);
			const bool wayIn = x < 1100 && y > -100 && y < 500;
			if (wayIn)
			{
				continue;
			}
			const double size = Rng.Range(25, 150), yaw = Rng.Range(0, Pi), pitch = Rng.Range(-0.6, 0.6);
			Frame chunk;
			chunk.X = {std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)};
			chunk.Y = {-std::sin(yaw), std::cos(yaw), 0};
			chunk.Z = Cross(chunk.X, chunk.Y);
			chunk.Origin = {x, y, size * 0.2};
			Add(chunk, {-size, -size * 0.7, -size * 0.3}, {size, size * 0.7, size * 0.3}, Surface::Rubble);
			if (n % 9 == 0)
			{
				AddFire({x, y, size * 0.3}, 80);
			}
		}
		for (double x = x0 + 300; x < x1 - 200; x += 400)
		{
			for (double y = y0 + 300; y < y1 - 200; y += 400)
			{
				if (outdoors(x, y, 60))
				{
					AddNode({x, y, -2}, Region::Street, 0);
				}
			}
		}
	}

	/** Connects nodes that a person can really walk between, then drops whatever the street cannot reach. */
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
					if (index.CanWalk(p, Nodes[o].Position) && index.CanWalk(Nodes[o].Position, p))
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

	static constexpr double CedarX = 400.0; // where Cedar stood
	static constexpr int BridgeStorey = 24;
	static constexpr int BridgeTile = 2;
	static constexpr int PartyStorey = 7, PartyCorner = 1; // faces Cedar

	Frame Alder, Birch, Wreck;
	Random Rng;
	Random Extra; // for the story places, so that they do not change the rest of the city
	std::vector<Storey> Plans[static_cast<int>(Region::Count)];
	Moment Stage = Moment::Always;
};
}
