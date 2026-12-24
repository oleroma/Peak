// Builds the map: three towers on a small plot, joined high above the street.
//
//   Alder   30 storeys, standing.
//   Birch   22 storeys, upper corner crushed by the wreck.
//   Cedar   snapped at storey 10. Its upper 15 storeys lie across the gap and rest inside Birch.
//
// The fallen part is the same tower code in a tilted frame. Its former side wall is now a 35 degree
// climb and its former floors are bulkheads with torn openings, which makes the passage between
// Cedar's broken roof and storey 17 of Birch.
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

struct Block
{
	Frame Box; // origin is the centre
	Vec3 Half;
	Surface Material;
};

enum class Region : uint8_t { Street, Alder, Birch, Cedar, Wreck, Bridge, Count };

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

	static constexpr int AlderStoreys = 30;
	static constexpr int BirchStoreys = 22;
	static constexpr int CedarStoreys = 10;
	static constexpr int WreckStoreys = 15;
	static constexpr int WreckLandingStorey = 17; // of Birch
	static constexpr double WreckTiltDeg = 55.0;

	std::vector<Block> Blocks;
	std::vector<NavNode> Nodes;

	explicit CityLayout(uint64_t seed = 7) : Rng(seed)
	{
		Cedar.Origin = {0, 0, 0};
		Birch.Origin = {6000, 0, 0};
		Alder.Origin = {6000, 4800, 0};
		const double tilt = WreckTiltDeg * DegToRad;
		Wreck.X = {std::cos(tilt), 0, -std::sin(tilt)};
		Wreck.Z = {std::sin(tilt), 0, std::cos(tilt)};
		// The inside of the wreck's lower wall starts at the lip of Cedar's roof.
		const Vec3 lip{HalfWidth - 10.0, 0, CedarStoreys * StoreyHeight};
		Wreck.Origin = lip - Wreck.X * (HalfWidth - WallThickness);

		BuildStreet();
		BuildTower(Region::Cedar, Cedar, CedarStoreys);
		BuildTower(Region::Birch, Birch, BirchStoreys);
		CarveBirch();
		BuildTower(Region::Alder, Alder, AlderStoreys);
		BuildWreck();
		BuildBridges();
		LinkNavigation();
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

	struct Storey
	{
		bool Slab[Tiles][Tiles];
		Facade Outer[4][Tiles];
		bool WallEast[Tiles][Tiles] = {};  // between tile i and i + 1
		bool WallSouth[Tiles][Tiles] = {}; // between tile j and j + 1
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
		return j == 2 || (i == 1 && j == 1) || (i == 4 && j >= 2 && j <= 4) || (i == 2 && j >= 2) || (i <= 2 && j == 0) || (i == 1 && j == 3);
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
		case Region::Birch: return k >= WreckLandingStorey ? 0.28 : 0.06 + 0.012 * k;
		case Region::Cedar: return 0.08 + 0.025 * k;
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
		// Slabs that dropped at one end make extra ways up through the damaged towers.
		const bool canDrop = where == Region::Birch || where == Region::Cedar;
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
		OpenBridgeDoors(where, plan);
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
				s.WallEast[i][5] = false;
			}
			above.Slab[r][5] = above.Slab[r + 1][5] = false;
			above.Slab[r + 2][5] = true;
			above.WallEast[r + 1][5] = false;
		}
		for (int k = 0; k < storeys; ++k)
		{
			EmitStorey(f, plan[static_cast<size_t>(k)], k, where, where != Region::Wreck);
		}
		EmitRoof(f, storeys, where);
	}

	void OpenBridgeDoors(Region where, std::vector<Storey>& plan)
	{
		for (const int k : BridgeStoreys)
		{
			if (k < static_cast<int>(plan.size()))
			{
				if (where == Region::Alder)
				{
					plan[static_cast<size_t>(k)].Outer[North][BridgeTile] = Facade::Open;
				}
				if (where == Region::Birch)
				{
					plan[static_cast<size_t>(k)].Outer[South][BridgeTile] = Facade::Open;
				}
			}
		}
		if (where == Region::Cedar)
		{
			plan[SkywayStorey].Outer[South][BridgeTile] = Facade::Open;
		}
		if (where == Region::Alder)
		{
			plan[SkywayStorey].Outer[West][BridgeTile] = Facade::Open;
		}
	}

	void EmitStorey(const Frame& f, const Storey& s, int k, Region where, bool navigable)
	{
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
					if (navigable)
					{
						AddNode(f.ToWorld({x0 + Tile * 0.5, y0 + Tile * 0.5, z}), where, k);
						EmitProps(f, i, j, z);
					}
				}
				EmitWall(f, x0 + Tile, y0, z, ceiling, true, PartitionAt(s.WallEast[i][j], i, j, i + 1, j));
				EmitWall(f, x0, y0 + Tile, z, ceiling, false, PartitionAt(s.WallSouth[i][j], i, j, i, j + 1));
			}
		}
		EmitColumns(f, z, ceiling);
		for (int side = 0; side < 4; ++side)
		{
			for (int n = 0; n < Tiles; ++n)
			{
				EmitFacade(f, static_cast<Side>(side), n, z, s.Outer[side][n], where);
			}
		}
		for (int stair = 0; stair < 2; ++stair)
		{
			EmitStairs(f, stair, z, where, k, navigable);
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
	static Wall PartitionAt(bool wanted, int i, int j, int i2, int j2)
	{
		for (int stair = 0; stair < 2; ++stair)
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

	void EmitFacade(const Frame& f, Side side, int n, double z, Facade kind, Region where)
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
			if (Rng.Chance(where == Region::Alder ? 0.85 : where == Region::Wreck ? 0.25 : 0.6))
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
	void EmitStairs(const Frame& f, int stair, double z, Region where, int k, bool navigable)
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
		if (navigable)
		{
			const auto node = [&](double a, double y, double height, int storey)
			{
				AddNode(f.ToWorld({eastward ? x0 + a : x0 + Tile - a, y0 + y, z + height}), where, storey);
			};
			node(-45, 102, 0, k);
			node(337, 102, 180, k);
			node(337, 298, 180, k);
			node(-45, 298, StoreyHeight, k + 1);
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

	void EmitRoof(const Frame& f, int storeys, Region where)
	{
		const double z = storeys * StoreyHeight;
		const bool broken = where == Region::Cedar;
		for (int i = 0; i < Tiles; ++i)
		{
			for (int j = 0; j < Tiles; ++j)
			{
				if (IsStair(i, j) || (broken && !IsProtected(i, j) && Rng.Chance(0.2)))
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
		if (broken)
		{
			for (int n = 0; n < 14; ++n)
			{
				// Stubs of the columns that snapped.
				const double x = -HalfWidth + 800.0 * Rng.Index(4), y = -HalfWidth + 800.0 * Rng.Index(4);
				const double cx = Clamp(x, -1175, 1175), cy = Clamp(y, -1175, 1175);
				Add(f, {cx - 25, cy - 25, z}, {cx + 25, cy + 25, z + Rng.Range(30, 200)}, Surface::Rubble);
			}
			return;
		}
		for (int side = 0; side < 4; ++side)
		{
			for (int n = 0; n < Tiles; ++n)
			{
				const bool bridge = where == Region::Birch && side == South && n == BridgeTile;
				if (!bridge)
				{
					const double a = TileStart(n), b = a + Tile, o = HalfWidth, i = HalfWidth - WallThickness;
					const Vec3 lo = side == West ? Vec3{-o, a, z} : side == East ? Vec3{i, a, z} : side == North ? Vec3{a, -o, z} : Vec3{a, i, z};
					const Vec3 hi = side == West ? Vec3{-i, b, z} : side == East ? Vec3{o, b, z} : side == North ? Vec3{b, -i, z} : Vec3{b, o, z};
					Add(f, lo, hi + Vec3{0, 0, 105}, Surface::Concrete);
				}
			}
		}
		Add(f, {500, -900, z}, {900, -600, z + 220}, Surface::Steel); // plant room
		Add(f, {-900, 700, z}, {-600, 1000, z + 160}, Surface::Steel);
	}

	bool InsideWreck(const Vec3& world, double margin) const
	{
		const Vec3 p = Wreck.ToLocal(world);
		return p.x > -HalfWidth - margin && p.x < HalfWidth - 50.0 && std::fabs(p.y) < HalfWidth + margin
			&& p.z > 0.0 && p.z < WreckStoreys * StoreyHeight + margin;
	}

	/** Removes everything in Birch that the falling tower went through. */
	void CarveBirch()
	{
		const auto crushed = [this](const Block& b)
		{
			if (b.Box.Origin.x < Birch.Origin.x - HalfWidth || b.Box.Origin.x > Birch.Origin.x + HalfWidth
				|| b.Box.Origin.z < WreckLandingStorey * StoreyHeight || std::fabs(b.Box.Origin.y) > HalfWidth)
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

	void BuildWreck()
	{
		// Where the climbing route runs through each bulkhead.
		int lane[WreckStoreys + 1];
		lane[0] = 2;
		for (int k = 1; k <= WreckStoreys; ++k)
		{
			lane[k] = static_cast<int>(Clamp(lane[k - 1] + Rng.Index(3) - 1, 1, 4));
		}
		const double floorX = HalfWidth - WallThickness; // the old wall that is now underfoot
		const double landing = (Birch.Origin.x - HalfWidth - Wreck.ToWorld({floorX, 0, 0}).x) / Wreck.Z.x;
		const int landingStorey = static_cast<int>(landing / StoreyHeight);

		for (int k = 0; k < WreckStoreys; ++k)
		{
			Storey s = PlanStorey(Region::Wreck, k + 1, WreckStoreys);
			for (int j = 0; j < Tiles; ++j)
			{
				if (j == lane[k] || k > landingStorey || Rng.Chance(0.25))
				{
					s.Slab[5][j] = false;
				}
				s.WallSouth[5][j] = false;
				s.WallEast[4][j] = Rng.Chance(0.5) && k < landingStorey; // hanging deck above the route
				const bool route = j >= std::min(lane[k], lane[k + 1]) && j <= std::max(lane[k], lane[k + 1]);
				s.Outer[East][j] = route || !Rng.Chance(0.4) ? Facade::Solid : Facade::Window;
			}
			for (int j = 0; j < Tiles && k <= landingStorey; ++j)
			{
				if (!s.Slab[5][j])
				{
					// The stump of the torn bulkhead closes the joint between two wall panels.
					Add(Wreck, {floorX, TileStart(j), k * StoreyHeight - SlabThickness}, {HalfWidth, TileStart(j) + Tile, k * StoreyHeight}, Surface::Concrete);
				}
			}
			const size_t firstBlock = Blocks.size();
			EmitStorey(Wreck, s, k, Region::Wreck, false);
			if (k >= landingStorey)
			{
				// Past Birch's outer wall the underside is torn away, so the route steps down onto storey 17.
				const auto torn = [this](const Block& b) { return Wreck.ToLocal(b.Box.Origin).x + b.Half.x > HalfWidth - 60.0; };
				Blocks.erase(std::remove_if(Blocks.begin() + static_cast<std::ptrdiff_t>(firstBlock), Blocks.end(), torn), Blocks.end());
			}
			if (k <= landingStorey)
			{
				const double bottom = k * StoreyHeight;
				const double y0 = TileCentre(lane[k]), y1 = TileCentre(lane[k + 1]);
				AddNode(Wreck.ToWorld({floorX, y0, bottom + (k == 0 ? 5.0 : 0.0)}), Region::Wreck, k);
				if (k < landingStorey)
				{
					AddNode(Wreck.ToWorld({floorX, y0, bottom + 180}), Region::Wreck, k);
					AddNode(Wreck.ToWorld({floorX, y1, bottom + 180}), Region::Wreck, k);
				}
				else
				{
					AddNode(Wreck.ToWorld({floorX, y0, landing - 20}), Region::Wreck, k);
				}
			}
		}
		Add(Wreck, {floorX, -HalfWidth, landingStorey * StoreyHeight}, {HalfWidth, HalfWidth, landing + 12}, Surface::Concrete);
	}

	void BuildBridges()
	{
		const double x = Birch.Origin.x + TileCentre(BridgeTile);
		for (const int k : BridgeStoreys)
		{
			BuildSpan({x, HalfWidth, k * StoreyHeight}, {0, 1, 0}, Alder.Origin.y - 2.0 * HalfWidth);
		}
		const double cornerY = Alder.Origin.y + TileCentre(BridgeTile), z = SkywayStorey * StoreyHeight;
		const double cornerX = Cedar.Origin.x + TileCentre(BridgeTile);
		BuildSpan({cornerX, HalfWidth, z}, {0, 1, 0}, cornerY - HalfWidth - 150.0);
		const Frame corner{{cornerX, cornerY, z}};
		Add(corner, {-150, -150, -SlabThickness}, {150, 150, 0}, Surface::Concrete);
		Add(corner, {-150, -150, 0}, {-140, 150, 110}, Surface::Steel);
		Add(corner, {-150, 140, 0}, {150, 150, 110}, Surface::Steel);
		AddNode(corner.Origin, Region::Bridge, SkywayStorey);
		BuildSpan({cornerX + 150.0, cornerY, z}, {1, 0, 0}, Alder.Origin.x - HalfWidth - cornerX - 150.0);
	}

	/** A walkway 3 metres wide with rails that are missing here and there, and pylons when it is low. */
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
			if (storey == SkywayStorey && n % 3 == 1)
			{
				Add(f, {a - 30, -40, -start.z}, {a + 30, 40, -SlabThickness}, Surface::Steel);
			}
		}
	}

	void BuildStreet()
	{
		const Frame world;
		const double x0 = -2800, x1 = 8800, y0 = -2800, y1 = 7600;
		Add(world, {x0, y0, -60}, {x1, y1, -2}, Surface::Asphalt);
		// The surrounding blocks close the arena.
		for (double a = x0; a < x1; a += 1450)
		{
			const double b = std::min(a + 1450, x1);
			Add(world, {a, y0 - 1200, -60}, {b, y0, Rng.Range(1400, 4200)}, Surface::DarkConcrete);
			Add(world, {a, y1, -60}, {b, y1 + 1200, Rng.Range(1400, 4200)}, Surface::DarkConcrete);
		}
		for (double a = y0; a < y1; a += 1300)
		{
			const double b = std::min(a + 1300, y1);
			Add(world, {x0 - 1200, a, -60}, {x0, b, Rng.Range(1400, 4200)}, Surface::DarkConcrete);
			Add(world, {x1, a, -60}, {x1 + 1200, b, Rng.Range(1400, 4200)}, Surface::DarkConcrete);
		}
		const auto outdoors = [this](double x, double y, double margin)
		{
			for (const Frame* tower : {&Alder, &Birch, &Cedar})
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
			if (!outdoors(x, y, 420))
			{
				continue;
			}
			Frame car;
			car.Origin = {x, y, 0};
			car.X = {std::cos(yaw), std::sin(yaw), 0};
			car.Y = {-std::sin(yaw), std::cos(yaw), 0};
			Add(car, {-225, -90, 25}, {225, 90, 85}, Surface::Steel);
			Add(car, {-120, -78, 85}, {95, 78, 145}, Surface::Glass);
			Add(car, {-110, -80, 145}, {80, 80, 150}, Surface::Steel);
		}
		// Debris under the fallen tower.
		for (int n = 0; n < 90; ++n)
		{
			const double x = Rng.Range(HalfWidth + 150, Birch.Origin.x - HalfWidth - 150), y = Rng.Range(-1500, 1500);
			const double size = Rng.Range(25, 150), yaw = Rng.Range(0, Pi), pitch = Rng.Range(-0.6, 0.6);
			Frame chunk;
			chunk.X = {std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)};
			chunk.Y = {-std::sin(yaw), std::cos(yaw), 0};
			chunk.Z = Cross(chunk.X, chunk.Y);
			chunk.Origin = {x, y, size * 0.2};
			Add(chunk, {-size, -size * 0.7, -size * 0.3}, {size, size * 0.7, size * 0.3}, Surface::Rubble);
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

	static constexpr int BridgeStoreys[3] = {6, 14, 22};
	static constexpr int SkywayStorey = 4;
	static constexpr int BridgeTile = 2;

	Frame Alder, Birch, Cedar, Wreck;
	Random Rng;
};
}
