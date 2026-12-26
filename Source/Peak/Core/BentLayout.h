// Rooms of the angled part that came off their storey. Poured concrete does not part in clean cuts: the slab bends towards the room in
// cracked plates that the bars still hold, and only on its worst side it tore open. Walls stand on the plates in pieces and lean with
// them. A part of CityLayout. TornLayout.h dresses the joints and the torn edges that are listed here.
#pragma once

#include "Exact.h"

namespace PeakCore
{
/** Turns a frame about its x, then about its y axis, in degrees. */
inline Frame Rolled(const Frame& f, double aboutX, double aboutY)
{
	const double a = aboutX * DegToRad, b = aboutY * DegToRad;
	const Frame g{f.Origin, f.X, f.Y * Exact::Cos(a) + f.Z * Exact::Sin(a), f.Z * Exact::Cos(a) - f.Y * Exact::Sin(a)};
	return {g.Origin, g.X * Exact::Cos(b) - g.Z * Exact::Sin(b), g.Y, g.Z * Exact::Cos(b) + g.X * Exact::Sin(b)};
}

/** A room that came off: its floor lies in a plane of its own, and the slab round it bends there. */
struct BentRoom
{
	Frame At;                 // the middle of its floor, on top
	double Wide, Deep, High;  // inside, along x, y and z
	double Doors[4];          // middle of the gap in the walls at -x, +x, -y and +y, along the wall. NoDoor where there is none
	double Low[4];            // how high these walls still are
	double DoorWide;          // the steeper it lies, the wider: people stand upright in it
	bool Ceiling;
	const char* Walls;
	const char* Floor;
	const char* Outside;      // of its walls
	double X0, Y0, X1, Y1;    // whole tiles of the storey that bend with it
	bool Torn[4];             // the sides where the slab did not bend but tore, in the order of the doors
	const char* Around;       // the floor outside the room
	const char* West = nullptr; // the same beyond x = -400, where that is another room
	double Bend = 170.0;      // over what length the slab comes back to the storey's own floor
	bool There[6][6] = {};    // its tiles, see TakeBent: those of its field where there was a floor and no other room took it
	bool Next[6][6] = {};     // tiles of the storey that belong to others
	static constexpr double NoDoor = 1e6, Thick = 11.0;
};

/** One surface, as high as `f` says above the floor `g`: what a plate there lies on. */
template <typename Height>
Frame OnBent(const Frame& g, double x, double y, const Height& f)
{
	constexpr double Step = 25.0;
	const double z = f(x, y), dx = (f(x + Step, y) - f(x - Step, y)) / (2 * Step), dy = (f(x, y + Step) - f(x, y - Step)) / (2 * Step);
	Frame at;
	at.Origin = g.ToWorld({x, y, z});
	at.X = Normalized(g.X + g.Z * dx);
	at.Z = Normalized(Cross(at.X, g.Y + g.Z * dy));
	at.Y = Cross(at.Z, at.X);
	return at;
}

/** Takes the floor out that bends with a room. Before KitFor(), or that covers it. */
inline void CityLayout::TakeBent(int k, BentRoom& room)
{
	const Frame g = FloorOf(Region::Wreck, k);
	for (const Block& b : Blocks)
	{
		const Vec3 p = g.ToLocal(b.Box.Origin);
		if (b.When != Moment::Before && std::fabs(b.Half.x - Tile * 0.5) < 1 && std::fabs(b.Half.y - Tile * 0.5) < 1 && std::fabs(p.z + SlabThickness * 0.5) < 1 && std::fabs(p.x) < HalfWidth && std::fabs(p.y) < HalfWidth)
		{
			const bool mine = p.x > room.X0 && p.x < room.X1 && p.y > room.Y0 && p.y < room.Y1;
			(mine ? room.There : room.Next)[static_cast<int>((p.x + HalfWidth) / Tile)][static_cast<int>((p.y + HalfWidth) / Tile)] = true;
		}
	}
	for (const int tile : BentTiles)
	{
		if (tile / 100 == k)
		{
			room.Next[tile / 10 % 10][tile % 10] = true;
		}
	}
	for (int n = 0; n < Tiles * Tiles; ++n)
	{
		if (room.There[n / Tiles][n % Tiles])
		{
			BentTiles.push_back(k * 100 + n / Tiles * 10 + n % Tiles);
		}
	}
	TakeTiles(k, room.X0, room.X1, room.Y0, room.Y1);
}

inline void CityLayout::AddBentRoom(int k, const BentRoom& s, RoomKit& kit, uint64_t seed)
{
	const Frame g = FloorOf(Region::Wreck, k);
	const double wide = s.Wide * 0.5, deep = s.Deep * 0.5, t = BentRoom::Thick;
	Random luck(seed);
	const size_t made = Blocks.size();

	// ---------------------------------------------------------------- the surface
	const Vec3 normal{Dot(s.At.Z, g.X), Dot(s.At.Z, g.Y), Dot(s.At.Z, g.Z)}, middle = g.ToLocal(s.At.Origin);
	const auto plane = [&](double x, double y) { return middle.z - ((x - middle.x) * normal.x + (y - middle.y) * normal.y) / normal.z; };
	const auto inRoom = [&](double x, double y) { return s.At.ToLocal(g.ToWorld({x, y, plane(x, y)})); };
	const auto apart = [](double x, double y, int i, int j) // from a tile
	{
		return Exact::Hypot(std::max({TileStart(i) - x, x - TileStart(i + 1), 0.0}), std::max({TileStart(j) - y, y - TileStart(j + 1), 0.0}));
	};
	const auto near = [&](double x, double y)
	{
		double least = 1e9;
		for (int n = 0; n < Tiles * Tiles; ++n)
		{
			least = s.Next[n / Tiles][n % Tiles] ? std::min(least, apart(x, y, n / Tiles, n % Tiles)) : least;
		}
		return Clamp(least / 85.0, 0.0, 1.0);
	};
	const auto droop = [&](double x, double y) // towards the hole in the middle the slab lost its hold
	{
		double least = 1e9;
		for (const int i : {2, 3})
		{
			for (const int j : {2, 3})
			{
				least = s.Next[i][j] || s.There[i][j] ? least : std::min(least, apart(x, y, i, j));
			}
		}
		const double off = Clamp(1.0 - least / 210.0, 0.0, 1.0);
		return -20.0 * off * off * near(x, y);
	};
	const auto sag = [&](const Vec3& p) { return -7.0 * std::max(0.0, 1.0 - p.x * p.x / (wide * wide)) * std::max(0.0, 1.0 - p.y * p.y / (deep * deep)); };
	const auto inside = [&](const Vec3& p) { return std::fabs(p.x) <= wide + t && std::fabs(p.y) <= deep + t; };
	const auto high = [&](double x, double y)
	{
		const Vec3 p = inRoom(x, y);
		return plane(x, y) + sag(p);
	};
	const auto round = [&](double x, double y) // the slab outside the room
	{
		const Vec3 p = inRoom(x, y);
		const double overX = std::max(std::fabs(p.x) - wide - t, 0.0), overY = std::max(std::fabs(p.y) - deep - t, 0.0);
		const int side = overX >= overY ? (p.x < 0 ? 0 : 1) : (p.y < 0 ? 2 : 3);
		const double off = Clamp(Exact::Hypot(overX, overY) / s.Bend, 0.0, 1.0);
		double held = 1.0 - off * off * (3.0 - 2.0 * off);
		if (s.Torn[side])
		{
			held *= 0.12; // a lip, bent a little before it broke
		}
		// Where the rest of the storey begins the slab is back on its own height. At the outer walls it hangs free.
		return held * near(x, y) * plane(x, y) + droop(x, y);
	};

	// ---------------------------------------------------------------- the plates, in rows with crack lines of their own
	struct Laid { double X0, X1, Y0, Y1; bool In; Frame At; };
	std::vector<Laid> laid;
	const auto split = [&](double from, double to, double about)
	{
		std::vector<double> lines{from};
		const int count = std::max(static_cast<int>(std::lround((to - from) / about)), 1);
		for (int n = 1; n < count; ++n)
		{
			const double shift = luck.Range(-0.24, 0.24);
			lines.push_back(from + (to - from) * (n + shift) / count);
		}
		lines.push_back(to);
		return lines;
	};
	// Tiles that stayed as they were are one plate each.
	bool whole[Tiles][Tiles] = {};
	for (int n = 0; n < Tiles * Tiles; ++n)
	{
		const int i = n / Tiles, j = n % Tiles;
		whole[i][j] = s.There[i][j];
		for (int spot = 0; spot < 81 && whole[i][j]; ++spot)
		{
			const double x = TileStart(i) + Tile * (spot % 9) / 8.0, y = TileStart(j) + Tile * (spot / 9) / 8.0;
			whole[i][j] = !inside(inRoom(x, y)) && std::fabs(round(x, y)) < 1.0;
		}
		if (whole[i][j])
		{
			const Vec3 lo{TileStart(i), TileStart(j), -SlabThickness}, hi = lo + Vec3{Tile, Tile, SlabThickness};
			Add(g, lo, hi, Surface::Concrete);
			kit.Board("ConcreteFracture", g, lo, {hi.x, hi.y, -1.0});
			kit.Board(s.West && i < 2 ? s.West : s.Around, g, {lo.x, lo.y, -1.0}, hi);
		}
	}
	const std::vector<double> rows = split(s.Y0, s.Y1, 104);
	for (size_t r = 0; r + 1 < rows.size(); ++r)
	{
		const std::vector<double> lines = split(s.X0, s.X1, 108);
		for (size_t n = 0; n + 1 < lines.size(); ++n)
		{
			const double x = (lines[n] + lines[n + 1]) * 0.5, y = (rows[r] + rows[r + 1]) * 0.5;
			const int i = std::min(static_cast<int>((x + HalfWidth) / Tile), Tiles - 1), j = std::min(static_cast<int>((y + HalfWidth) / Tile), Tiles - 1);
			const double twist = luck.Range(-1.0, 1.0), roll = luck.Range(-1.0, 1.0), turn = luck.Range(-0.02, 0.02), up = luck.Range(-1.2, 1.2);
			if (!s.There[i][j] || whole[i][j])
			{
				continue;
			}
			const bool in = inside(inRoom(x, y));
			Frame at = in ? OnBent(g, x, y, high) : OnBent(g, x, y, round);
			const bool still = !in && std::fabs(round(x, y)) < 0.5;
			at = still ? at : Rolled(Place(at, {0, 0, up}, turn), twist, roll);
			const Vec3 half{(lines[n + 1] - lines[n]) * 0.5 / std::max(Dot(at.X, g.X), 0.5) + 1.0, (rows[r + 1] - rows[r]) * 0.5 / std::max(Dot(at.Y, g.Y), 0.5) + 1.0, SlabThickness * 0.5};
			Add(at, {-half.x, -half.y, -SlabThickness}, {half.x, half.y, 0}, Surface::Concrete);
			kit.Board("ConcreteFracture", at, {-half.x, -half.y, -SlabThickness}, {half.x, half.y, -1.0});
			kit.Board(in ? s.Floor : s.West && x < -Tile ? s.West : s.Around, at, {-half.x, -half.y, -1.0}, {half.x, half.y, 0});
			laid.push_back({lines[n], lines[n + 1], rows[r], rows[r + 1], in, at});
			Plates.push_back({at, half.x, half.y, k});
		}
	}
	// What lies between two of them.
	for (size_t a = 0; a < laid.size(); ++a)
	{
		for (size_t b = a + 1; b < laid.size(); ++b)
		{
			const Laid &p = laid[a], &q = laid[b];
			const bool beside = std::fabs(p.X1 - q.X0) < 0.1 && std::fabs(p.Y0 - q.Y0) < 0.1, behind = std::fabs(p.Y1 - q.Y0) < 0.1;
			const double from = std::max(p.X0, q.X0), to = std::min(p.X1, q.X1);
			if (!beside && !(behind && to - from > 12))
			{
				continue;
			}
			const auto at = [&](const Laid& l, double x, double y)
			{
				const Vec3 mid{(l.X0 + l.X1) * 0.5, (l.Y0 + l.Y1) * 0.5, 0};
				return l.At.ToWorld({x - mid.x, y - mid.y, 0});
			};
			const double x0 = beside ? p.X1 : from, x1 = beside ? p.X1 : to, y0 = beside ? p.Y0 : p.Y1, y1 = p.Y1;
			const Vec3 pa = at(p, x0, y0), pb = at(p, x1, y1), qa = at(q, x0, y0), qb = at(q, x1, y1), off = ((qa - pa) + (qb - pb)) * 0.5;
			const double step = Dot(off, g.Z);
			Joint joint;
			joint.From = (pa + qa) * 0.5;
			joint.To = (pb + qb) * 0.5;
			joint.Up = Normalized(p.At.Z + q.At.Z);
			joint.Across = beside ? g.X : g.Y;
			joint.Step = step;
			joint.Gap = Length(off - g.Z * step);
			joint.Torn = std::fabs(step) > 10.0;
			joint.Storey = k;
			Joints.push_back(joint);
		}
	}

	// ---------------------------------------------------------------- the walls, in pieces that lean with it
	const auto rim = [&](const Frame& f, const Vec3& from, const Vec3& to, const Vec3& out, const Vec3& face, double thick, bool wall)
	{
		const auto way = [&](const Vec3& v) { return f.X * v.x + f.Y * v.y + f.Z * v.z; };
		Rims.push_back({f.ToWorld(from), f.ToWorld(to), way(out), way(face), thick, wall, k});
	};
	for (int side = 0; side < 4; ++side)
	{
		const bool alongY = side < 2;
		const double out = side % 2 == 0 ? -1.0 : 1.0, reach = alongY ? deep : wide + t, face = alongY ? wide : deep, door = s.Doors[side], top = s.Low[side];
		if (top < 1)
		{
			continue;
		}
		// Seen from the room: x along the wall, y out of the room, z up.
		const Frame wall = alongY ? Frame{s.At.ToWorld({face * out, 0, 0}), s.At.Y * -out, s.At.X * out, s.At.Z} : Frame{s.At.ToWorld({0, face * out, 0}), s.At.X * out, s.At.Y * out, s.At.Z};
		const double gap = door > BentRoom::NoDoor * 0.5 ? BentRoom::NoDoor : door * (alongY ? -out : out), half = s.DoorWide * 0.5;
		const auto run = [&](double from, double to, double low, double least)
		{
			if (to - from < 4)
			{
				return;
			}
			const std::vector<double> lines = split(from, to, 118);
			for (size_t n = 0; n + 1 < lines.size(); ++n)
			{
				const double x = (lines[n] + lines[n + 1]) * 0.5, wideHalf = (lines[n + 1] - lines[n]) * 0.5;
				const double lean = luck.Range(-1.6, 1.6), crooked = luck.Range(-1.4, 1.4), shift = luck.Range(-1.5, 1.5), broken = luck.Range(-26, 14), sunk = luck.Range(-3, 0);
				const double highest = top < s.High - 1 ? std::max(top + broken, low + least) : top;
				if (highest - low < 5)
				{
					continue;
				}
				const Frame f = Rolled(Place(wall, {x, shift, sunk}, 0.0), lean, crooked);
				Add(f, {-wideHalf, 0, low > 0 ? low : -5.0}, {wideHalf, t, highest}, Surface::Drywall);
				const Vec3 lo{-wideHalf, 0, low > 0 ? low : -5.0}, hi{wideHalf, t, highest};
				kit.Board(s.Walls, f, lo, {hi.x, 1.2, hi.z});
				kit.Board(s.Outside, f, {lo.x, 1.2, lo.z}, hi);
				if (!s.Ceiling || highest < s.High - 1)
				{
					rim(f, {lo.x, 0, hi.z}, {hi.x, 0, hi.z}, {0, 0, 1}, {0, -1, 0}, t, true);
				}
			}
		};
		if (gap > BentRoom::NoDoor * 0.5)
		{
			run(-reach, reach, 0, 30);
			continue;
		}
		run(-reach, gap - half, 0, 30);
		run(gap + half, reach, 0, 30);
		run(std::max(gap - half, -reach), std::min(gap + half, reach), 214, 0);
	}
	if (s.Ceiling)
	{
		const std::vector<double> lines = split(-deep - t, deep + t, 125);
		for (size_t n = 0; n + 1 < lines.size(); ++n)
		{
			const double lean = luck.Range(-1.5, 1.5), roll = luck.Range(-1.5, 1.5), up = luck.Range(0, 5), half = (lines[n + 1] - lines[n]) * 0.5 + 1;
			const Frame f = Rolled(Place(s.At, {0, (lines[n] + lines[n + 1]) * 0.5, s.High + up}, 0.0), lean, roll);
			Add(f, {-wide - t, -half, 0}, {wide + t, half, 12}, Surface::Concrete);
			kit.Board("ConcreteFracture", f, {-wide - t, -half, 1}, {wide + t, half, 12});
			kit.Board("CeilingWhite", f, {-wide - t, -half, 0}, {wide + t, half, 1});
		}
	}
	Hide(made);
}
}
