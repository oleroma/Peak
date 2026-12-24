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
		Vec3 WakeUp, Pistol; // the top floor of Birch
	} Places;

	/** Below this storey of Birch the stairs are gone. */
	static constexpr int BurningStorey = 17;

	explicit CityLayout(uint64_t seed = 7) : Rng(seed)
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
			EmitStorey(f, plan[static_cast<size_t>(k)], k, where);
		}
		EmitRoof(f, storeys, where);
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
			if (where == Region::Birch && k == BurningStorey)
			{
				EmitBurntStairs(f, stair, z);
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
		Add(f, {x0 + 40, y0 + 30, z - SlabThickness}, {x0 + Tile - 60, y0 + Tile - 50, z + 95}, Surface::Rubble);
		// Under the upper flight, where nobody has to walk.
		AddFire(f.ToWorld({x0 + Tile * 0.5, y0 + 300, up}), 55);
		AddFire(f.ToWorld({x0 + Tile * 0.5, y0 + 200, z + 95}), 75);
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
			if (k > 0 && k + 1 < WreckStoreys)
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
		const double top = (BirchStoreys - 1) * StoreyHeight;
		Places.WakeUp = Birch.ToWorld({TileCentre(4), TileCentre(2), top});
		Places.Pistol = Birch.ToWorld({TileCentre(4) + 95, TileCentre(3) - 95, top});
		// A row of blankets and first aid boxes, laid out for people who were told to wait for a helicopter.
		for (int n = 0; n < 5; ++n)
		{
			const double y = TileStart(2) + 45 + n * 62.0;
			Stage = Moment::After;
			Add(Birch, {TileCentre(3) - 150, y, top}, {TileCentre(3) - 55, y + 45, top + 3}, n % 2 == 0 ? Surface::Fabric : Surface::White);
		}
		Add(Birch, {TileCentre(4) + 70, TileCentre(3) - 125, top}, {TileCentre(4) + 120, TileCentre(3) - 65, top + 38}, Surface::White);
		Stage = Moment::Always;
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
	Moment Stage = Moment::Always;
};
}
