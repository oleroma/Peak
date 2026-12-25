// What lies around a tower that fell: piles in which every piece rests on others, rubble that slid out from under something,
// torn floor edges, single pieces farther away, and a model for every box of the game that stops bullets. Only for the eye:
// where one stands and what stops a bullet is decided by the boxes of CityLayout.h.
// The models come from Tools/assets/street/build_rubble.py and rubble_scans.py.
#pragma once

#include "Placed.h"
#include "TowerTorn.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace PeakCore
{
namespace RubbleParts
{
/** A model as a box, full sizes in cm. It lies flat, its middle over the origin, its lowest concrete at z = 0. */
struct Piece
{
	const char* Model;
	double Long, Wide, High;
	double Round = 0.0; // 0 flat on top, 1 like half a ball: how others come to lie on it
};

inline constexpr Piece Plates[] = { // large to small
	{"Street/RubbleFloorA", 780, 520, 26}, {"Street/RubbleSlabHuge", 640, 350, 22}, {"Street/RubbleFloorB", 560, 400, 59}, {"Street/RubbleFloorC", 430, 370, 26},
	{"Street/RubbleSlabStub", 340, 250, 30}, {"Street/RubbleSlabTiles", 330, 230, 20}, {"Street/RubbleSlabDeck", 300, 210, 17}, {"Street/RubbleSlabLong", 300, 130, 18},
	{"Street/RubbleSlab", 190, 130, 17}, {"Street/RubbleSlabSmall", 110, 80, 14}};
inline constexpr Piece Beams[] = {
	{"Street/RubbleSteelA", 620, 100, 40}, {"Street/RubbleBeam", 420, 40, 58}, {"Street/RubbleSteelB", 370, 90, 32}, {"Street/RubbleColumn", 290, 46, 46},
	{"Street/RubbleStairs", 264, 118, 34}, {"Street/RubbleBeamShort", 210, 32, 46}};
inline constexpr Piece Lumps[] = {
	{"Street/RubbleLumpA", 120, 92, 56, 0.5}, {"Street/RubbleLumpG", 104, 70, 24, 0.1}, {"Street/RubbleLumpB", 84, 66, 50, 0.5}, {"Street/RubbleLumpC", 70, 48, 34, 0.4},
	{"Street/RubbleLumpH", 62, 54, 20, 0.1}, {"Street/RubbleLumpD", 56, 50, 40, 0.6}, {"Street/RubbleLumpE", 44, 30, 24, 0.5}, {"Street/RubbleLumpF", 30, 26, 18, 0.6}};

/** Heaps from photo scans, open below: they are laid over a slope like a blanket. High are the tops of 10 x 6 fields, in cm. */
struct Blanket
{
	const char* Model;
	double Long, Wide;
	std::array<unsigned char, 60> High;
};
inline constexpr Blanket Blankets[] = {
	{"Street/RubbleHeap", 707, 405,
		{0, 0, 0, 16, 25, 20, 21, 25, 4, 0, 0, 0, 58, 78, 70, 50, 64, 71, 71, 37, 15, 13, 54, 94, 106, 103, 97, 86, 77, 34, 14, 12, 52, 82, 107, 116, 100, 68, 46, 20, 0, 5, 6, 40, 72, 97, 77, 30, 12, 0, 0, 0, 0, 3, 19, 27, 30, 26, 0, 0}},
	{"Street/RubbleMixed", 509, 540,
		{0, 0, 0, 17, 58, 62, 62, 57, 34, 0, 13, 47, 86, 86, 121, 116, 104, 103, 69, 39, 50, 96, 131, 118, 109, 120, 128, 103, 78, 41, 40, 98, 110, 136, 125, 101, 78, 74, 66, 15, 19, 44, 75, 115, 128, 113, 74, 38, 15, 0, 0, 22, 23, 54, 94, 81, 44, 25, 0, 0}},
	{"Street/RubbleStones", 324, 475,
		{0, 17, 23, 18, 31, 51, 30, 22, 17, 0, 6, 31, 45, 74, 87, 91, 94, 64, 65, 38, 13, 36, 67, 103, 113, 115, 93, 69, 50, 16, 32, 56, 87, 110, 111, 116, 101, 94, 68, 22, 14, 36, 70, 80, 92, 89, 78, 52, 22, 12, 0, 0, 23, 26, 41, 40, 25, 16, 0, 0}},
	{"Street/RubbleField", 472, 450,
		{4, 7, 12, 17, 13, 15, 6, 0, 0, 0, 7, 12, 16, 16, 19, 18, 14, 11, 9, 7, 7, 17, 21, 15, 21, 25, 18, 13, 7, 6, 9, 14, 15, 14, 18, 19, 17, 16, 0, 0, 4, 11, 11, 11, 15, 14, 12, 0, 0, 0, 0, 2, 4, 6, 10, 12, 10, 0, 0, 0}},
};
/** Gravel and small pieces on flat ground. */
inline constexpr std::size_t Field = 3;

/** The unseen inside of every pile, a mound of gravel with a radius of 100 cm and as high as that. */
inline constexpr const char* Core = "Street/RubbleCore";
/** Its height from 0 to 1 at a distance from 0 to 1: a cone with a blunt top, as loose stuff falls. */
inline double CoreHeight(double far) { return far >= 1.0 ? 0.0 : (std::sqrt(1.08) - std::sqrt(far * far + 0.08)) / (std::sqrt(1.08) - std::sqrt(0.08)); }

/** Numbers from 0 to 1, always the same for the same seed. */
class Dice
{
public:
	explicit Dice(unsigned seed) : Seed(seed) {}
	double Unit() { return TornParts::Luck(Seed, Count++); }
	double Range(double lo, double hi) { return lo + (hi - lo) * Unit(); }
	bool Chance(double p) { return Unit() < p; }

private:
	unsigned Seed, Count = 0;
};

/** The heap while it grows, as heights over a frame. Each piece is let down onto it and then belongs to it. */
class Bed
{
public:
	Bed(const Frame& foot, double halfX, double halfY, unsigned seed, PlacedList& out)
		: Luck(seed), Foot(foot), Out(out), Cell(std::max(12.0, std::max(halfX, halfY) / 70.0)), HalfX(halfX), HalfY(halfY),
		  Columns(static_cast<int>(2.0 * halfX / Cell) + 2), Rows(static_cast<int>(2.0 * halfY / Cell) + 2),
		  High(static_cast<std::size_t>(Columns) * static_cast<std::size_t>(Rows), 0.0)
	{
	}

	Dice Luck;

	double Height(double x, double y) const
	{
		const double i = Clamp((x + HalfX) / Cell, 0.0, Columns - 1.001), j = Clamp((y + HalfY) / Cell, 0.0, Rows - 1.001);
		const int a = static_cast<int>(i), b = static_cast<int>(j);
		const double u = i - a, v = j - b;
		return Lerp(Lerp(At(a, b), At(a + 1, b), u), Lerp(At(a, b + 1), At(a + 1, b + 1), u), v);
	}

	/** How much higher a place lies than what is around it: loose pieces roll to where this is low. */
	double Sticksout(double x, double y, double around) const
	{
		return Height(x, y) - 0.25 * (Height(x + around, y) + Height(x - around, y) + Height(x, y + around) + Height(x, y - around));
	}

	/** A mound of gravel. The model is drawn a little wider and lower than what the pieces rest on, so that they sit in it. */
	void Mound(double x, double y, double radius, double height)
	{
		Raise(x, y, 0.0, radius, radius, [&](double u, double v) { return height * CoreHeight(std::hypot(u, v)); });
		Put(Core, {x, y, -1.0}, Luck.Range(0.0, 2.0 * Pi), 0.0, 0.0, {radius * 0.0103, radius * 0.0103, height * 0.0098});
	}

	/** Lays a scanned heap over the slope. */
	void Lay(const Blanket& cloth, double x, double y, double yaw, double scale, double sink)
	{
		// The plane that goes through the ground along the heap's edge best.
		const double c = std::cos(yaw), s = std::sin(yaw), a = cloth.Long * 0.46 * scale, b = cloth.Wide * 0.46 * scale;
		double middle = 0.0, slopeU = 0.0, slopeV = 0.0;
		constexpr int Around = 16;
		std::array<Vec3, Around> edge;
		for (int k = 0; k < Around; ++k)
		{
			const double w = 2.0 * Pi * k / Around, u = std::cos(w), v = std::sin(w), h = Height(x + c * u * a - s * v * b, y + s * u * a + c * v * b);
			edge[static_cast<std::size_t>(k)] = {u * a, v * b, h};
			middle += h / Around;
			slopeU += 2.0 * h * u / (Around * a);
			slopeV += 2.0 * h * v / (Around * b);
		}
		// Its edge hangs down by some 35 cm, no gap below it may be larger.
		double gap = 0.0;
		for (const Vec3& e : edge)
		{
			gap = std::max(gap, middle + slopeU * e.x + slopeV * e.y - e.z);
		}
		middle -= std::max(sink, gap - 20.0 * scale);
		Put(cloth.Model, {x, y, middle}, yaw, slopeU, slopeV, {scale, scale, scale});
		Raise(x, y, yaw, a, b, [&](double u, double v)
		{
			const double i = Clamp((u * 0.92 + 1.0) * 5.0 - 0.5, 0.0, 8.999), j = Clamp((v * 0.92 + 1.0) * 3.0 - 0.5, 0.0, 4.999);
			const auto top = [&](int m, int n) { return static_cast<double>(cloth.High[static_cast<std::size_t>(n * 10 + m)]); };
			const int m = static_cast<int>(i), n = static_cast<int>(j);
			const double h = Lerp(Lerp(top(m, n), top(m + 1, n), i - m), Lerp(top(m, n + 1), top(m + 1, n + 1), i - m), j - n);
			return u * u + v * v > 1.0 ? 0.0 : middle + slopeU * u * a + slopeV * v * b + h * scale;
		});
	}

	/** Lets a piece down until it lies on three points around its middle, as a real one would. Where it would slide off, nothing happens. */
	bool Drop(const Piece& piece, double x, double y, double yaw, double scale, double steepest)
	{
		const double c = std::cos(yaw), s = std::sin(yaw), a = piece.Long * 0.47 * scale, b = piece.Wide * 0.47 * scale;
		constexpr int Along = 6, Across = 4, Count = Along * Across;
		double high = 0.0, slopeU = 0.0, slopeV = 0.0, shortU = 1.0, shortV = 1.0;
		for (int round = 0; round < 2; ++round)
		{
			std::array<Vec3, Count> p;
			for (int k = 0; k < Count; ++k)
			{
				const double u = (2.0 * (k % Along) / (Along - 1) - 1.0) * a * shortU, v = (2.0 * (k / Along) / (Across - 1) - 1.0) * b * shortV;
				p[static_cast<std::size_t>(k)] = {u, v, Height(x + c * u - s * v, y + s * u + c * v)};
			}
			high = -1e9;
			for (std::size_t i = 0; i < Count; ++i)
			{
				for (std::size_t j = i + 1; j < Count; ++j)
				{
					for (std::size_t k = j + 1; k < Count; ++k)
					{
						// The triangles around the middle: the one that is highest there carries the piece.
						const double wi = p[j].x * p[k].y - p[k].x * p[j].y, wj = p[k].x * p[i].y - p[i].x * p[k].y, wk = p[i].x * p[j].y - p[j].x * p[i].y, all = wi + wj + wk;
						if (std::fabs(all) < a * b * 0.02 || wi * all < 0.0 || wj * all < 0.0 || wk * all < 0.0)
						{
							continue;
						}
						const double here = (wi * p[i].z + wj * p[j].z + wk * p[k].z) / all;
						if (here > high + 1e-6)
						{
							const Vec3 n = Cross(p[j] - p[i], p[k] - p[i]);
							high = here;
							slopeU = -n.x / n.z;
							slopeV = -n.y / n.z;
						}
					}
				}
			}
			shortU = 1.0 / std::sqrt(1.0 + slopeU * slopeU);
			shortV = 1.0 / std::sqrt(1.0 + slopeV * slopeV);
		}
		if (std::hypot(slopeU, slopeV) > steepest)
		{
			return false;
		}
		const double thick = piece.High * scale, sink = std::min(6.0, 1.0 + thick * 0.08);
		Put(piece.Model, {x, y, high - sink}, yaw, slopeU, slopeV, {scale, scale, scale});
		const double up = thick * std::sqrt(1.0 + slopeU * slopeU + slopeV * slopeV) - sink;
		Raise(x, y, yaw, a * shortU, b * shortV, [&](double u, double v)
		{
			return high + slopeU * u * a * shortU + slopeV * v * b * shortV + up * (1.0 - piece.Round * 0.5 * (u * u + v * v));
		});
		return true;
	}

	/** Drives a piece into the heap so that it stands out of it at an angle. */
	void Stick(const Piece& piece, double x, double y, double yaw, double scale, double lean, double under)
	{
		const double rise = std::tan(lean), flat = std::cos(lean), a = piece.Long * 0.5 * scale;
		Put(piece.Model, {x + std::cos(yaw) * a * flat * (1.0 - 2.0 * under), y + std::sin(yaw) * a * flat * (1.0 - 2.0 * under), Height(x, y) + a * std::sin(lean) * (1.0 - 2.0 * under)},
			yaw, rise, Luck.Range(-0.2, 0.2), {scale, scale, scale});
	}

	/** Puts a model at a place of the frame, turned, with the slopes of the plane it lies in along and across. */
	void Put(const char* model, const Vec3& at, double yaw, double slopeU, double slopeV, const Vec3& scale)
	{
		const double c = std::cos(yaw), s = std::sin(yaw);
		const Vec3 x = Normalized({c, s, slopeU}), z = Normalized({-c * slopeU + s * slopeV, -s * slopeU - c * slopeV, 1.0}), y = Cross(z, x);
		const auto turned = [&](const Vec3& v) { return Foot.X * v.x + Foot.Y * v.y + Foot.Z * v.z; };
		Placed p;
		p.Model = model;
		p.At.Origin = Foot.ToWorld(at);
		p.At.X = turned(x);
		p.At.Y = turned(y);
		p.At.Z = turned(z);
		p.Scale = scale;
		const double shade = Luck.Range(0.84, 1.08);
		p.Tint = {shade, shade * Luck.Range(0.985, 1.0), shade * Luck.Range(0.95, 1.0)};
		p.Seed = Luck.Unit();
		Out.push_back(p);
	}

	/** Lets pieces of a list fall at places that `place` names, until they have covered so much ground. Every size gets the same
	 *  share, so there are a few large ones and many small ones, and the large ones come first. */
	template <std::size_t Count, class Place>
	void Strew(const Piece (&list)[Count], double ground, double longest, double steepest, const Place& place)
	{
		for (std::size_t k = 0; k < Count; ++k)
		{
			const Piece& piece = list[k];
			if (piece.Long > longest)
			{
				continue;
			}
			const double part = ground / static_cast<double>(Count - k);
			double open = part;
			ground -= part;
			for (int tries = 0; tries < 400 && Luck.Chance(open / (piece.Long * piece.Wide)); ++tries)
			{
				const Vec3 at = place();
				const double scale = Luck.Range(0.82, 1.12);
				if (Drop(piece, at.x, at.y, Luck.Range(0.0, 2.0 * Pi), scale, steepest))
				{
					open -= piece.Long * piece.Wide * scale * scale;
				}
				else
				{
					open -= piece.Long * piece.Wide * 0.12; // here it slides off: not for ever
				}
			}
		}
	}

	/** The lowest of a few places: that is where loose pieces come to rest. */
	template <class Place>
	Vec3 Hollow(const Place& place, double around, int tries = 4)
	{
		Vec3 best = place();
		for (int k = 1; k < tries; ++k)
		{
			const Vec3 at = place();
			if (Sticksout(at.x, at.y, around) < Sticksout(best.x, best.y, around))
			{
				best = at;
			}
		}
		return best;
	}

private:
	const Frame Foot;
	PlacedList& Out;
	const double Cell, HalfX, HalfY;
	const int Columns, Rows;
	std::vector<double> High;

	double At(int i, int j) const { return High[static_cast<std::size_t>(j) * static_cast<std::size_t>(Columns) + static_cast<std::size_t>(i)]; }

	/** Raises the surface to `top` inside a box; top gets the place in the box, -1 to 1 both ways. */
	template <class Top>
	void Raise(double x, double y, double yaw, double a, double b, const Top& top)
	{
		const double c = std::cos(yaw), s = std::sin(yaw), reach = std::hypot(a, b);
		const int i0 = std::max(0, static_cast<int>((x - reach + HalfX) / Cell)), i1 = std::min(Columns - 1, static_cast<int>((x + reach + HalfX) / Cell) + 1);
		const int j0 = std::max(0, static_cast<int>((y - reach + HalfY) / Cell)), j1 = std::min(Rows - 1, static_cast<int>((y + reach + HalfY) / Cell) + 1);
		for (int j = j0; j <= j1; ++j)
		{
			for (int i = i0; i <= i1; ++i)
			{
				const double dx = i * Cell - HalfX - x, dy = j * Cell - HalfY - y, u = (c * dx + s * dy) / a, v = (c * dy - s * dx) / b;
				if (std::fabs(u) <= 1.0 && std::fabs(v) <= 1.0)
				{
					double& high = High[static_cast<std::size_t>(j) * static_cast<std::size_t>(Columns) + static_cast<std::size_t>(i)];
					high = std::max(high, top(u, v));
				}
			}
		}
	}
};

/** Pieces that fill the boxes of the game. They stay at most 5 cm behind the sides of these sizes. */
inline constexpr Piece Fillers[] = {
	{"Street/RubbleFillThin", 200, 150, 19}, {"Street/RubbleFillFlat", 200, 150, 32}, {"Street/RubbleFillThick", 200, 150, 54}, {"Street/RubbleFillLump", 170, 125, 74},
	{"Street/RubbleFillSmall", 80, 60, 11}, {"Street/RubbleFillBlock", 80, 60, 22}, {"Street/RubbleFillBeam", 200, 74, 60}, {"Street/RubbleFillLow", 200, 25, 29}, {"Street/RubbleFillWall", 200, 25, 55}, {"Street/RubbleFillHigh", 130, 28, 110}};
inline constexpr std::size_t FirstWall = 7; // from here on they stand, and are broken on top

/** The piece that has to be stretched least to become as large as this, and by how much one axis is stretched against another. */
inline std::size_t Nearest(const Vec3& size, double& stretch, Vec3& scale, bool walls = true)
{
	std::size_t best = 0;
	double least = 1e9;
	for (std::size_t k = 0; k < (walls ? std::size(Fillers) : FirstWall); ++k)
	{
		const Vec3 s{size.x / Fillers[k].Long, size.y / Fillers[k].Wide, size.z / Fillers[k].High};
		const double uneven = std::max({s.x, s.y, s.z}) / std::min({s.x, s.y, s.z}), cost = std::max(0.0, std::log(uneven) - 0.15) + 0.12 * std::fabs(std::log(s.x * s.y * s.z) / 3.0);
		if (cost < least)
		{
			least = cost;
			best = k;
			stretch = uneven;
			scale = s;
		}
	}
	return best;
}
}

/** A heap of what a tower is made of on flat ground, `width` across and about `height` high, without a border: at its foot lie
 *  single pieces. From 150 to 2000 cm wide; loose rubble is a third to 0.45 as high as it is wide. */
inline void Pile(const Frame& foot, double width, double height, unsigned seed, PlacedList& out)
{
	using namespace RubbleParts;
	const double reach = width * 0.5, ground = Pi * reach * reach;
	Bed bed(foot, reach * 1.55, reach * 1.55, seed, out);
	Dice& luck = bed.Luck;
	// No heap is round: smaller ones lean on the first.
	bed.Mound(0, 0, reach * 0.84, height * 0.72);
	const int more = width < 500.0 ? 2 : width < 1000.0 ? 3 : 5;
	const double from = luck.Range(0.0, 2.0 * Pi);
	for (int k = 0; k < more; ++k)
	{
		const double w = from + 2.0 * Pi * (k + luck.Range(-0.3, 0.3)) / more, far = reach * luck.Range(0.40, 0.66);
		bed.Mound(std::cos(w) * far, std::sin(w) * far, reach * luck.Range(0.34, 0.52), height * luck.Range(0.26, 0.52));
	}
	const double size = Clamp(reach / 420.0, 0.28, 1.1);
	const int cloths = std::max(4, static_cast<int>(std::lround(2.1 * ground / (Pi * 230.0 * 230.0 * size * size))));
	for (int k = 0; k < cloths; ++k)
	{
		const double w = from + k * 2.39996, far = reach * 0.86 * std::sqrt((k + 0.4) / cloths);
		bed.Lay(Blankets[static_cast<std::size_t>(k) % Field], std::cos(w) * far, std::sin(w) * far, luck.Range(0.0, 2.0 * Pi), size * luck.Range(0.85, 1.15), 16.0 * size);
	}
	const auto ring = [&](double least, double most, double power)
	{
		const double w = luck.Range(0.0, 2.0 * Pi), far = reach * Lerp(least, most, std::pow(luck.Unit(), power));
		return Vec3{std::cos(w) * far, std::sin(w) * far, 0.0};
	};
	const auto anywhere = [&]() { return ring(0.0, 0.92, 0.55); };
	bed.Strew(Lumps, ground * 0.10, width * 0.4, 1.0, anywhere);
	bed.Strew(Plates, ground * 0.72, width * 0.52, 0.95, anywhere);
	bed.Strew(Beams, ground * 0.12, width * 0.55, 1.0, anywhere);
	// Some were driven in and stand out at an angle: that is what one sees of a heap against the sky.
	static constexpr std::size_t Standing[] = {7, 8, 5, 8, 7, 9};
	const int upright = static_cast<int>(1.5 + reach / 130.0);
	for (int k = 0; k < upright; ++k)
	{
		const Vec3 at = ring(0.15, 0.85, 0.8);
		const double w = std::atan2(at.y, at.x) + luck.Range(-0.9, 0.9);
		const bool beam = luck.Chance(0.35);
		const Piece& piece = beam ? Beams[1 + static_cast<std::size_t>(luck.Unit() * 4.99)] : Plates[Standing[k % 6]];
		if (piece.Long < width * 0.62)
		{
			bed.Stick(piece, at.x, at.y, w, luck.Range(0.85, 1.1), luck.Range(0.4, 0.95), luck.Range(0.34, 0.48));
		}
	}
	bed.Strew(Lumps, ground * 0.26, width * 0.25, 1.2, [&]() { return bed.Hollow(anywhere, 60.0); });
	bed.Strew(Lumps, ground * 0.16, width * 0.2, 1.1, [&]() { return ring(0.80, 1.5, 1.7); });
	const int crumbs = 5 + static_cast<int>(reach / 60.0);
	for (int k = 0; k < crumbs; ++k)
	{
		const Vec3 at = ring(0.90, 1.22, 1.0);
		const double wide = Clamp(reach / 260.0, 0.4, 1.5) * luck.Range(0.8, 1.2);
		bed.Put(luck.Chance(0.6) ? "Street/RubbleCrumbsA" : "Street/RubbleCrumbsB", {at.x, at.y, 0.0}, luck.Range(0.0, 2.0 * Pi), 0.0, 0.0, {wide, wide, wide});
	}
}

/** Rubble that slid out from under something, such as the foot of the fallen tower, along the line between two points on the
 *  ground. `outwards` is the way it slid, `reach` how far. At the line it is about half as high as it is wide, at most 520 cm. */
inline void Skirt(const Vec3& from, const Vec3& to, const Vec3& outwards, double reach, unsigned seed, PlacedList& out)
{
	using namespace RubbleParts;
	Frame foot;
	foot.Origin = (from + to) * 0.5;
	foot.Origin.z = std::min(from.z, to.z);
	foot.X = Normalized({to.x - from.x, to.y - from.y, 0.0}, {1, 0, 0});
	foot.Y = {-foot.X.y, foot.X.x, 0.0};
	if (Dot(foot.Y, outwards) < 0.0)
	{
		foot.X = foot.X * -1.0;
		foot.Y = foot.Y * -1.0;
	}
	const double half = std::hypot(to.x - from.x, to.y - from.y) * 0.5, high = std::min(reach * 0.55, 520.0), ground = 2.0 * half * reach;
	Bed bed(foot, half + reach * 0.6, reach * 1.6, seed, out);
	Dice& luck = bed.Luck;
	const int mounds = std::max(1, static_cast<int>(std::lround(2.0 * half / (reach * 0.62))));
	for (int k = 0; k < mounds; ++k)
	{
		const double x = -half + 2.0 * half * (k + 0.5 + luck.Range(-0.22, 0.22)) / mounds;
		bed.Mound(x, reach * luck.Range(-0.16, 0.04), reach * luck.Range(0.72, 0.98), high * luck.Range(0.62, 0.92));
	}
	const double size = Clamp(reach / 480.0, 0.4, 1.15);
	const int cloths = std::max(2, static_cast<int>(std::lround(1.25 * ground / (Pi * 230.0 * 230.0 * size * size))));
	for (int k = 0; k < cloths; ++k)
	{
		const double x = -half + 2.0 * half * (k + 0.5) / cloths, y = reach * (0.12 + 0.62 * std::fmod(k * 0.618, 1.0));
		bed.Lay(Blankets[static_cast<std::size_t>(k) % Field], x, y, luck.Range(0.0, 2.0 * Pi), size * luck.Range(0.85, 1.15), 16.0 * size);
	}
	const auto strip = [&](double least, double most, double power) { return Vec3{luck.Range(-half, half), reach * Lerp(least, most, std::pow(luck.Unit(), power)), 0.0}; };
	const auto anywhere = [&]() { return strip(0.0, 0.95, 1.25); };
	bed.Strew(Lumps, ground * 0.10, reach * 0.5, 1.0, anywhere);
	bed.Strew(Plates, ground * 0.75, std::min(reach * 1.05, half * 1.6), 0.8, anywhere);
	bed.Strew(Beams, ground * 0.13, std::min(reach * 1.05, half * 1.6), 0.9, anywhere);
	const int upright = static_cast<int>(1.5 + half * 2.0 / 210.0);
	for (int k = 0; k < upright; ++k)
	{
		const Vec3 at = strip(0.05, 0.6, 1.0);
		const Piece& piece = luck.Chance(0.3) ? Beams[1 + static_cast<std::size_t>(luck.Unit() * 4.99)] : Plates[4 + static_cast<std::size_t>(luck.Unit() * 4.99)];
		if (piece.Long < reach * 0.9)
		{
			bed.Stick(piece, at.x, at.y, Pi * 0.5 + luck.Range(-0.9, 0.9), luck.Range(0.85, 1.1), luck.Range(0.5, 1.1), luck.Range(0.30, 0.44));
		}
	}
	bed.Strew(Lumps, ground * 0.20, reach * 0.3, 1.1, [&]() { return bed.Hollow(anywhere, 60.0); });
	bed.Strew(Lumps, ground * 0.06, reach * 0.25, 1.0, [&]() { return strip(0.9, 1.5, 1.8); });
	for (int k = 0; k < cloths; ++k)
	{
		const Vec3 at = strip(0.85, 1.15, 1.0);
		const double wide = size * luck.Range(0.9, 1.4);
		bed.Put(luck.Chance(0.6) ? "Street/RubbleCrumbsA" : "Street/RubbleCrumbsB", {at.x, at.y, 0.0}, luck.Range(0.0, 2.0 * Pi), 0.0, 0.0, {wide, wide, wide});
	}
}

/** Single pieces far from the heap on flat ground. They thin out from the middle to nothing at `radius`. */
inline void Scatter(const Vec3& centre, double radius, unsigned seed, PlacedList& out)
{
	using namespace RubbleParts;
	Frame foot;
	foot.Origin = centre;
	Bed bed(foot, radius * 1.05, radius * 1.05, seed, out);
	Dice& luck = bed.Luck;
	const double ground = Pi * radius * radius;
	const auto thinning = [&]()
	{
		double far = luck.Unit();
		for (int k = 0; k < 6 && luck.Unit() > (1.0 - far) * std::min(1.0, far * 4.0); ++k)
		{
			far = luck.Unit();
		}
		const double w = luck.Range(0.0, 2.0 * Pi);
		return Vec3{std::cos(w) * far * radius, std::sin(w) * far * radius, 0.0};
	};
	const int fields = static_cast<int>(1.0 + ground / 520000.0);
	for (int k = 0; k < fields; ++k)
	{
		const Vec3 at = thinning();
		const double wide = luck.Range(0.8, 1.5);
		if (k % 5 == 4)
		{
			bed.Lay(Blankets[Field], at.x, at.y, luck.Range(0.0, 2.0 * Pi), luck.Range(0.5, 0.8), 1.0);
		}
		else
		{
			bed.Put(k % 5 < 3 ? "Street/RubbleCrumbsA" : "Street/RubbleCrumbsB", {at.x, at.y, 0.0}, luck.Range(0.0, 2.0 * Pi), 0.0, 0.0, {wide, wide, wide});
		}
	}
	bed.Strew(Plates, ground * 0.030, std::min(radius * 0.5, 350.0), 0.7, thinning);
	bed.Strew(Beams, ground * 0.006, std::min(radius * 0.6, 430.0), 0.7, thinning);
	bed.Strew(Lumps, ground * 0.032, radius * 0.4, 0.9, thinning);
}

/** Whole floor plates that came down on each other, `count` of them, the lowest about `length` long (400 to 800 cm). They lie askew,
 *  because something is always caught between them. */
inline void Stack(const Frame& foot, double length, int count, unsigned seed, PlacedList& out)
{
	using namespace RubbleParts;
	Bed bed(foot, length * 1.1, length * 1.1, seed, out);
	Dice& luck = bed.Luck;
	const auto below = [&]() { return Vec3{luck.Range(-0.42, 0.42) * length, luck.Range(-0.32, 0.32) * length, 0.0}; };
	double yaw = luck.Range(-0.4, 0.4), wide = length;
	for (int k = 0; k < count; ++k)
	{
		// What it lies on: more on one side, so that it leans.
		const double side = luck.Chance(0.5) ? 1.0 : -1.0;
		bed.Strew(Lumps, length * length * 0.05, 130.0, 1.0, [&]() { Vec3 at = below(); at.x = std::fabs(at.x) * side; return at; });
		if (length > 500.0 && k == 0)
		{
			bed.Drop(Beams[3], side * length * 0.3, luck.Range(-0.1, 0.1) * length, luck.Range(0.9, 2.2), 1.0, 0.8);
		}
		std::size_t kind = 0;
		while (kind < 4 && Plates[kind].Long > wide * 1.18)
		{
			++kind;
		}
		kind = std::min<std::size_t>(kind + (luck.Chance(0.5) ? 1 : 0), 4);
		bed.Drop(Plates[kind], luck.Range(-0.07, 0.07) * length, luck.Range(-0.07, 0.07) * length, yaw, Clamp(wide / Plates[kind].Long, 0.82, 1.18), 0.9);
		yaw += luck.Range(-0.45, 0.45);
		wide *= luck.Range(0.78, 0.96);
	}
	bed.Strew(Lumps, length * length * 0.06, 110.0, 1.0, [&]()
	{
		const double w = luck.Range(0.0, 2.0 * Pi), far = length * luck.Range(0.4, 0.75);
		return Vec3{std::cos(w) * far, std::sin(w) * far, 0.0};
	});
	for (int k = 0; k < 3; ++k)
	{
		const double w = luck.Range(0.0, 2.0 * Pi);
		bed.Put("Street/RubbleCrumbsA", {std::cos(w) * length * 0.42, std::sin(w) * length * 0.36, 0.0}, w, 0.0, 0.0, {1.2, 1.2, 1.2});
	}
}

/** The torn end of a floor 25 cm thick with bars, cables and pieces of slab that hang from it. `edge` lies on top of the floor in
 *  the middle of its end: x along it, y outwards, z up. */
inline void Hang(const Frame& edge, double length, unsigned seed, PlacedList& out) { TornHang(edge, length, seed, out); }

/** A model for a box that stops bullets, and how to scale it so that it fills the box to within about 5 cm. It lies flat: put its origin at
 *  the middle of the box's lower side. Where that would stretch one axis by more than 1.35 against another, use Fill instead,
 *  which also turns the model and takes several. */
inline const char* FillBox(const Vec3& half, unsigned seed, Vec3& scale)
{
	double stretch = 1.0;
	const std::size_t best = RubbleParts::Nearest(half * 2.0, stretch, scale);
	return RubbleParts::Fillers[best + (seed & 0u)].Model;
}

/** Fills a box that stops bullets: turns the model so that it is stretched least, and lays several in a row where the box is long. */
inline void Fill(const Frame& box, const Vec3& half, unsigned seed, PlacedList& out)
{
	using namespace RubbleParts;
	static constexpr int Turns[6][3] = {{0, 1, 2}, {1, 0, 2}, {0, 2, 1}, {2, 0, 1}, {1, 2, 0}, {2, 1, 0}};
	const double size[3] = {half.x * 2.0, half.y * 2.0, half.z * 2.0};
	const Vec3 axes[3] = {box.X, box.Y, box.Z};
	const int longest = size[0] >= size[1] && size[0] >= size[2] ? 0 : size[1] >= size[2] ? 1 : 2;
	Dice luck(seed);
	std::size_t piece = 0;
	int turn = 0, parts = 1;
	Vec3 scale{1, 1, 1};
	double least = 1e9;
	for (int n = 1; n <= 6; ++n)
	{
		double cut[3] = {size[0], size[1], size[2]};
		cut[longest] /= n;
		for (int k = 0; k < 6; ++k)
		{
			double stretch = 1.0;
			Vec3 s;
			const std::size_t found = Nearest({cut[Turns[k][0]], cut[Turns[k][1]], cut[Turns[k][2]]}, stretch, s, k < 2);
			const double cost = std::max(1.3, stretch) + 0.16 * (n - 1) + (k < 2 ? 0.0 : 0.05);
			if (cost < least - 1e-9)
			{
				least = cost;
				piece = found;
				turn = k;
				parts = n;
				scale = s;
			}
		}
	}
	for (int n = 0; n < parts; ++n)
	{
		Placed p;
		p.Model = Fillers[piece].Model;
		p.At.X = axes[Turns[turn][0]] * (luck.Chance(0.5) ? 1.0 : -1.0);
		p.At.Y = axes[Turns[turn][1]] * (luck.Chance(0.5) ? 1.0 : -1.0);
		p.At.Z = Cross(p.At.X, p.At.Y);
		if (turn < 2 && Dot(p.At.Z, box.Z) < 0.0) // what is broken on top stays on top
		{
			p.At.Y = p.At.Y * -1.0;
			p.At.Z = p.At.Z * -1.0;
		}
		const int up = Turns[turn][2];
		const double high = up == longest ? size[up] / parts : size[up];
		p.At.Origin = box.Origin + axes[longest] * (size[longest] * ((n + 0.5) / parts - 0.5)) - p.At.Z * (high * 0.5);
		p.Scale = scale;
		const double shade = luck.Range(0.84, 1.08);
		p.Tint = {shade, shade * luck.Range(0.985, 1.0), shade * luck.Range(0.95, 1.0)};
		p.Seed = luck.Unit();
		out.push_back(p);
	}
}
}
