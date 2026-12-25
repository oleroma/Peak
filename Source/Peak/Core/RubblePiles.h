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
#include <functional>
#include <vector>

namespace PeakCore
{
/** What the rubble comes down on. Both are asked about places of the world. What is left out is flat, or free. */
struct RubbleSite
{
	std::function<double(const Vec3&)> Ground; // how high the ground is there
	std::function<double(const Vec3&)> Room;   // how high something may be that lies there: 0 in a house, 16 on a way that has to stay free, else a lot
};

/** A box that stops people and bullets where rubble lies. `At` is its middle. */
struct RubbleBox
{
	Frame At;
	Vec3 Half;
};
using RubbleBoxes = std::vector<RubbleBox>;

namespace RubbleParts
{
/** A model as a box, full sizes in cm. It lies flat, its middle over the origin, its lowest concrete at z = 0. */
struct Piece
{
	const char* Model;
	double Long, Wide, High;
	double Round = 0.0;  // 0 flat on top, 1 like half a ball: how others come to lie on it
	bool Tipped = false; // a model that stands: it has fallen on its back, so Long is how high it was
	double Open[4] = {0.0, 0.0, 0.0, 0.0}; // a hole in it, from and to, along and across, -1 to 1

	constexpr bool HoleAt(double u, double v) const { return u > Open[0] && u < Open[1] && v > Open[2] && v < Open[3]; }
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

/** The precast window frames of the fallen tower, whole ones and what was left of others. */
inline constexpr Piece Frames[] = {
	{"Street/RubbleFrameWhole", 360, 199, 30, 0.0, false, {-0.42, 0.88, -0.84, 0.84}}, {"Street/RubbleFrameLeg", 360, 91, 30, 0.0, false, {-0.74, 0.74, -0.5, 1.1}},
	{"Street/RubbleFrameHead", 218, 199, 30, 0.0, false, {-0.76, 1.1, -0.84, 0.84}}, {"Street/RubbleFrameFoot", 158, 199, 30, 0.0, false, {0.25, 1.1, -0.84, 1.1}}};

/** What flies or rolls away from a heap: flat pieces and small ones. */
inline constexpr Piece Thrown[] = {
	{"Street/RubbleSlab", 190, 130, 17}, {"Street/RubbleSlabSmall", 110, 80, 14}, {"Street/RubbleLumpG", 104, 70, 24, 0.1}, {"Street/RubbleLumpC", 70, 48, 34, 0.4},
	{"Street/RubbleLumpH", 62, 54, 20, 0.1}, {"Street/RubbleLumpD", 56, 50, 40, 0.6}, {"Street/RubbleLumpE", 44, 30, 24, 0.5}, {"Street/RubbleLumpF", 30, 26, 18, 0.6}};
inline constexpr Piece Metal[] = { // of the glass fronts and the frame
	{"Street/RubbleCurtain", 430, 560, 60, 0.9}, {"Street/RubbleCurtainSmall", 270, 200, 40, 0.8}, {"Street/RubbleBars", 240, 60, 14, 0.8}};
/** What was in the rooms and above their ceilings. Every line covers as much ground, so there are far more chairs than ceilings. */
inline constexpr Piece Things[] = {
	{"Street/RubbleCeiling", 300, 260, 24, 0.7}, {"Street/RubbleCeiling", 300, 260, 24, 0.7}, {"Street/RubbleCeiling", 300, 260, 24, 0.7}, {"Street/RubbleTray", 310, 60, 24, 0.7},
	{"Street/RubbleDuct", 250, 74, 40, 0.3}, {"Street/RubbleDuct", 250, 74, 40, 0.3}, {"Props/OfficeDesk", 74, 140, 70, 0.5, true}, {"Props/FilingCabinet", 135, 90, 50, 0.0, true},
	{"Props/OfficeChair", 104, 56, 56, 0.6, true}};
/** The road, broken into plates. */
inline constexpr Piece Road[] = {{"Street/RubbleRoadA", 290, 200, 22}, {"Street/RubbleRoadB", 190, 150, 22}, {"Street/RubbleRoadC", 122, 96, 22}};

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

/** From about -1 to 1, smooth, with waves of `size` cm: no edge of a heap is a line, and no ridge is level. */
inline double Wander(double x, double y, double size, unsigned seed)
{
	double sum = 0.0;
	for (unsigned k = 0; k < 4; ++k)
	{
		const double w = 2.0 * Pi * TornParts::Luck(seed, 700u + k), shift = 2.0 * Pi * TornParts::Luck(seed, 710u + k);
		sum += Exact::Sin((x * Exact::Cos(w) + y * Exact::Sin(w)) * (0.7 + 0.45 * k) * 2.0 * Pi / size + shift);
	}
	return sum * 0.45;
}

/** The heap while it grows, as heights over a frame. Each piece is let down onto it and then belongs to it. */
class Bed
{
public:
	Bed(const Frame& foot, double halfX, double halfY, unsigned seed, PlacedList& out, const RubbleSite& site = {})
		: Luck(seed), Foot(foot), Out(out), Cell(Clamp(std::max(halfX, halfY) / 110.0, 8.0, 25.0)), HalfX(halfX), HalfY(halfY),
		  Columns(static_cast<int>(2.0 * halfX / Cell) + 2), Rows(static_cast<int>(2.0 * halfY / Cell) + 2),
		  Patches(static_cast<std::size_t>(Columns) * static_cast<std::size_t>(Rows))
	{
		if (site.Ground || site.Room)
		{
			Each([&](Patch& p, double x, double y)
			{
				const Vec3 at = Foot.ToWorld({x, y, 0.0});
				p.Floor = p.High = site.Ground ? site.Ground(at) - at.z : 0.0;
				p.Room = site.Room ? site.Room(at) : p.Room;
			});
		}
	}

	Random Luck;
	double Highest = 0.0; // of the plan
	double Ground = 0.0;  // what the heap covers, square cm
	double Beside = 0.0;  // and what lies beside it, counted the less the farther away it is

	double Height(double x, double y) const
	{
		const double i = Clamp((x + HalfX) / Cell, 0.0, Columns - 1.001), j = Clamp((y + HalfY) / Cell, 0.0, Rows - 1.001);
		const int a = static_cast<int>(i), b = static_cast<int>(j);
		const double u = i - a, v = j - b;
		return Lerp(Lerp(Of(a, b).High, Of(a + 1, b).High, u), Lerp(Of(a, b + 1).High, Of(a + 1, b + 1).High, u), v);
	}

	/** How much higher a place lies than what is around it: loose pieces roll to where this is low. */
	double Sticksout(double x, double y, double around) const
	{
		return Height(x, y) - 0.25 * (Height(x + around, y) + Height(x - around, y) + Height(x, y + around) + Height(x, y - around));
	}

	/** Says how high the heap shall become, by a function of the place in the frame. What has to stay free keeps a slope away from
	 *  it. `run` names how far, in cm, pieces rolled at a place beside the heap: that far away there are a third as many. */
	template <class High, class Run>
	void Plan(const High& high, const Run& run)
	{
		Each([](Patch& p, double, double) { p.Far = p.Room < Low ? 0.0 : 1e9; }); // a heap keeps away from where it may not be
		Measure();
		Each([&](Patch& p, double x, double y)
		{
			p.Want = std::min(high(x, y), p.Far * 0.75);
			Highest = std::max(Highest, p.Want);
		});
		Each([](Patch& p, double, double) { p.Far = p.Want > Least ? 0.0 : 1e9; });
		Measure();
		int k = 0;
		Each([&](Patch& p, double x, double y)
		{
			if (p.Want > Least)
			{
				Inside.push_back(k);
			}
			Beside += p.Room <= 0.0 || p.Far <= 0.0 ? 0.0 : Exact::Exp(-p.Far / run(x, y)) * Cell * Cell;
			Sums.push_back(Beside);
			++k;
		});
		Ground = static_cast<double>(Inside.size()) * Cell * Cell;
	}

	/** A place on the heap, every one as likely as the others. */
	Vec3 Anywhere() { return Inside.empty() ? Vec3{} : Near(Inside[static_cast<std::size_t>(Luck.Unit() * 0.9999 * static_cast<double>(Inside.size()))]); }

	/** A place beside it: the farther away, the less likely. */
	Vec3 Outside()
	{
		const auto at = std::upper_bound(Sums.begin(), Sums.end(), Luck.Unit() * Beside * 0.9999);
		return Near(static_cast<int>(at - Sums.begin()));
	}

	/** Fills the plan with mounds of gravel, where most is missing first. */
	void Mounds()
	{
		for (int k = 0; k < 60; ++k)
		{
			double most = 0.0;
			Vec3 at;
			for (std::size_t n = Luck.Chance(0.5) ? 0 : 3; n < Inside.size(); n += 7)
			{
				const Patch& p = Patches[static_cast<std::size_t>(Inside[n])];
				const double missing = (p.Want - p.High + p.Floor) * Luck.Range(0.85, 1.0);
				if (missing > most)
				{
					most = missing;
					at = Near(Inside[n]);
					at.z = p.Want;
				}
			}
			if (most < std::max(Highest * 0.2, 2.0 * Least))
			{
				return;
			}
			// As wide as fits under the plan.
			double radius = at.z * 1.05;
			for (double wide = 1.25; wide < 2.5 && Above(at.x, at.y, at.z * wide, at.z) < 0.09; wide += 0.2)
			{
				radius = at.z * wide;
			}
			const double floor = Of(at.x, at.y).Floor, height = at.z;
			Raise(at.x, at.y, 0.0, radius, radius, [&](double u, double v) { return floor + height * CoreHeight(Exact::Hypot(u, v)); }, true);
			Put(Core, {at.x, at.y, floor - 1.0}, Luck.Range(0.0, 2.0 * Pi), 0.0, 0.0, {radius * 0.0103, radius * 0.0103, height * 0.0098});
		}
	}

	/** Lays scanned heaps wherever the gravel still shows, the barest places first, and stones where none of them hides it. */
	void Cover(double size)
	{
		std::vector<int> bare;
		for (std::size_t k = 0; k < Patches.size(); ++k)
		{
			if (Patches[k].Shows == 1)
			{
				bare.push_back(static_cast<int>(k));
			}
		}
		const auto some = [&]() { return Near(bare[static_cast<std::size_t>(Luck.Unit() * 0.9999 * static_cast<double>(bare.size()))]); };
		while (!bare.empty())
		{
			Vec3 best;
			int most = -1;
			for (int k = 0; k < 14; ++k)
			{
				const Vec3 at = some();
				int count = 0;
				for (int n = 0; n < 40; ++n)
				{
					const double w = n * 2.39996, far = 190.0 * size * std::sqrt((n + 0.5) / 40.0);
					count += Of(at.x + Exact::Cos(w) * far, at.y + Exact::Sin(w) * far).Shows == 1 ? 1 : 0;
				}
				if (count > most)
				{
					most = count;
					best = at;
				}
			}
			const Blanket& cloth = Blankets[static_cast<std::size_t>(Luck.Unit() * (Field - 0.001))];
			bool laid = false;
			for (double part = Luck.Range(0.85, 1.15); most > 4 && !laid && part * size > 0.2; part *= 0.6) // a smaller one beside what stays free
			{
				laid = Lay(cloth, best.x, best.y, Luck.Range(0.0, 2.0 * Pi), size * part, 16.0 * size * part);
			}
			Each([&](Patch& p, double x, double y) { p.Shows = p.Shows == 1 && Exact::Hypot(x - best.x, y - best.y) < (laid ? 25.0 : 60.0) ? 2 : p.Shows; });
			bare.erase(std::remove_if(bare.begin(), bare.end(), [&](int k) { return Patches[static_cast<std::size_t>(k)].Shows != 1; }), bare.end());
		}
		for (std::size_t k = 0; k < Patches.size(); ++k)
		{
			if (Patches[k].Shows == 2)
			{
				bare.push_back(static_cast<int>(k));
			}
		}
		if (!bare.empty())
		{
			Strew(Lumps, static_cast<double>(bare.size()) * Cell * Cell * 1.5, 110.0, 1.4, some);
		}
	}

	/** Places along the foot of the heap, `apart` from each other. */
	std::vector<Vec3> Border(double apart)
	{
		std::vector<int> line;
		for (std::size_t k = 0; k < Patches.size(); ++k)
		{
			if (Patches[k].Far > 0.0 && Patches[k].Far < 1.5 * Cell && Patches[k].Room >= Low)
			{
				line.push_back(static_cast<int>(k));
			}
		}
		std::vector<Vec3> found;
		for (std::size_t tries = 0; tries < line.size() * 2; ++tries)
		{
			const Vec3 at = Near(line[static_cast<std::size_t>(Luck.Unit() * 0.9999 * static_cast<double>(line.size()))]);
			if (std::none_of(found.begin(), found.end(), [&](const Vec3& other) { return Length(other - at) < apart; }))
			{
				found.push_back(at);
			}
		}
		return found;
	}

	/** The way down and out at the foot of the heap. */
	Vec3 Outwards(double x, double y) const
	{
		const double d = 3.0 * Cell;
		return Normalized({Of(x + d, y).Far - Of(x - d, y).Far, Of(x, y + d).Far - Of(x, y - d).Far, 0.0}, {1, 0, 0});
	}

	/** Lays a scanned heap over the slope, unless it would cover what has to stay free. */
	bool Lay(const Blanket& cloth, double x, double y, double yaw, double scale, double sink)
	{
		// The plane that goes through the ground along the heap's edge best.
		const double c = Exact::Cos(yaw), s = Exact::Sin(yaw), a = cloth.Long * 0.46 * scale, b = cloth.Wide * 0.46 * scale;
		double middle = 0.0, slopeU = 0.0, slopeV = 0.0;
		constexpr int Around = 16;
		std::array<Vec3, Around> edge;
		for (int k = 0; k < Around; ++k)
		{
			const double w = 2.0 * Pi * k / Around, u = Exact::Cos(w), v = Exact::Sin(w), px = c * u * a - s * v * b, py = s * u * a + c * v * b, h = Height(x + px, y + py);
			if (Of(x + px * 0.72, y + py * 0.72).Room < Low) // its edge is thin
			{
				return false;
			}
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
			return u * u + v * v > 1.0 ? -1e9 : middle + slopeU * u * a + slopeV * v * b + h * scale;
		});
		return true;
	}

	/** Lets a plate of the road lean on what pushed it up: its outer side stays on the ground. */
	void Lift(const Piece& piece, double x, double y, double scale, double lean)
	{
		const Vec3 out = Outwards(x, y);
		const double w = Exact::Atan2(out.y, out.x) + 0.5 * Pi + Luck.Range(-0.3, 0.3), half = piece.Wide * 0.5 * scale, thick = piece.High * scale;
		const double rise = Exact::Tan(lean), up = Of(x, y).Floor + half * Exact::Sin(lean) - 4.0;
		Put(piece, {x, y, up}, w, Luck.Range(-0.12, 0.12), rise, scale);
		Raise(x, y, w, piece.Long * 0.47 * scale, half * Exact::Cos(lean), [&](double, double v) { return up + v * half * Exact::Sin(lean) + thick; });
	}

	/** Lets a piece down until it lies on three points around its middle, as a real one would. Where it would slide off, nothing happens. */
	bool Drop(const Piece& piece, double x, double y, double yaw, double scale, double steepest)
	{
		const double c = Exact::Cos(yaw), s = Exact::Sin(yaw), a = piece.Long * 0.47 * scale, b = piece.Wide * 0.47 * scale;
		constexpr int Along = 6, Across = 4, Count = Along * Across;
		double high = 0.0, slopeU = 0.0, slopeV = 0.0, shortU = 1.0, shortV = 1.0;
		for (int round = 0; round < 2; ++round)
		{
			std::array<Vec3, Count> p;
			for (int k = 0; k < Count; ++k)
			{
				const double u = (2.0 * (k % Along) / (Along - 1) - 1.0) * a * shortU, v = (2.0 * (k / Along) / (Across - 1) - 1.0) * b * shortV;
				const double px = x + c * u - s * v, py = y + s * u + c * v;
				if (Of(px, py).Room < piece.High * scale)
				{
					return false;
				}
				p[static_cast<std::size_t>(k)] = {u, v, piece.HoleAt(u / (a * shortU), v / (b * shortV)) ? -1e6 : Height(px, py)};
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
		if (Exact::Hypot(slopeU, slopeV) > steepest)
		{
			return false;
		}
		const double thick = piece.High * scale, sink = std::min(6.0, 1.0 + thick * 0.08);
		Put(piece, {x, y, high - sink}, yaw, slopeU, slopeV, scale);
		if (thick > 22.0 && Of(x, y).Far > 0.0)
		{
			const Frame lies = Lying({x, y, high - sink}, yaw, slopeU, slopeV);
			Boxes.push_back({{lies.ToWorld({0, 0, thick * 0.5}), lies.X, lies.Y, lies.Z}, {a * 0.94, b * 0.94, thick * (0.5 - 0.12 * piece.Round)}});
		}
		const double up = thick * std::sqrt(1.0 + slopeU * slopeU + slopeV * slopeV) - sink;
		Raise(x, y, yaw, a * shortU, b * shortV, [&](double u, double v)
		{
			return piece.HoleAt(u, v) ? -1e9 : high + slopeU * u * a * shortU + slopeV * v * b * shortV + up * (1.0 - piece.Round * 0.5 * (u * u + v * v));
		});
		return true;
	}

	/** Drives a piece into the heap so that it stands out of it at an angle. */
	void Stick(const Piece& piece, double x, double y, double yaw, double scale, double lean, double under)
	{
		const double rise = Exact::Tan(lean), flat = Exact::Cos(lean), a = piece.Long * 0.5 * scale;
		Put(piece, {x + Exact::Cos(yaw) * a * flat * (1.0 - 2.0 * under), y + Exact::Sin(yaw) * a * flat * (1.0 - 2.0 * under), Height(x, y) + a * Exact::Sin(lean) * (1.0 - 2.0 * under)},
			yaw, rise, Luck.Range(-0.2, 0.2), scale);
	}

	/** Puts a model at a place of the frame, turned, with the slopes of the plane it lies in along and across. */
	void Put(const char* model, const Vec3& at, double yaw, double slopeU, double slopeV, const Vec3& scale)
	{
		Placed p;
		p.Model = model;
		p.At = Lying(at, yaw, slopeU, slopeV);
		p.Scale = scale;
		const double shade = Luck.Range(0.84, 1.08);
		p.Tint = {shade, shade * Luck.Range(0.985, 1.0), shade * Luck.Range(0.95, 1.0)};
		p.Seed = Luck.Unit();
		Out.push_back(p);
	}

	void Put(const Piece& piece, const Vec3& at, double yaw, double slopeU, double slopeV, double scale)
	{
		Put(piece.Model, at, yaw, slopeU, slopeV, {scale, scale, scale});
		if (piece.Tipped)
		{
			Placed& p = Out.back();
			const Frame lies = p.At;
			p.At.Origin = lies.Origin + lies.Z * (piece.High * 0.5 * scale) - lies.X * (piece.Long * 0.5 * scale);
			p.At.X = lies.Y;
			p.At.Y = lies.Z;
			p.At.Z = lies.X;
			p.Tint = {1, 1, 1};
		}
	}

	/** Lets pieces of a list fall at places that `place` names, until they have covered so much ground. Every size gets the same
	 *  share, so there are a few large ones and many small ones, and the large ones come first. */
	template <std::size_t Count, class Place>
	void Strew(const Piece (&list)[Count], double ground, double longest, double steepest, const Place& place, bool crumbs = false)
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
			for (int tries = 0; tries < 900 && Luck.Chance(open / (piece.Long * piece.Wide)); ++tries)
			{
				const Vec3 at = place();
				const double scale = Luck.Range(0.82, 1.12);
				const double floor = Height(at.x, at.y);
				if (Drop(piece, at.x, at.y, Luck.Range(0.0, 2.0 * Pi), scale, steepest))
				{
					open -= piece.Long * piece.Wide * scale * scale;
					if (crumbs && piece.Long > 50.0)
					{
						const double wide = (0.35 + piece.Long * 0.0045) * scale;
						const double yaw = Luck.Range(0.0, 2.0 * Pi);
						Put(Luck.Chance(0.5) ? "Street/RubbleCrumbsA" : "Street/RubbleCrumbsB", {at.x, at.y, floor}, yaw, 0.0, 0.0, {wide, wide, wide});
					}
				}
				else
				{
					open -= piece.Long * piece.Wide * 0.12; // here it slides off: not for ever
				}
			}
		}
	}

	/** Patches of crumbs on the ground. */
	template <class Place>
	void Crumbs(int count, double size, const Place& place)
	{
		for (int k = 0; k < count; ++k)
		{
			const Vec3 at = place();
			const double wide = size * Luck.Range(0.75, 1.25);
			const double yaw = Luck.Range(0.0, 2.0 * Pi);
			Put(Luck.Chance(0.6) ? "Street/RubbleCrumbsA" : "Street/RubbleCrumbsB", {at.x, at.y, Height(at.x, at.y)}, yaw, 0.0, 0.0, {wide, wide, wide});
		}
	}

	/** Sheets of paper that the wind carried farther than anything else. They lie on flat ground only. */
	void Papers(int count)
	{
		for (int k = 0; k < count && Beside > 0.0; ++k)
		{
			Vec3 at = Outside();
			for (int n = 0; n < 3; ++n)
			{
				const Vec3 other = Outside();
				at = Of(other.x, other.y).Far > Of(at.x, at.y).Far ? other : at;
			}
			const double wide = Luck.Range(0.7, 1.2), here = Height(at.x, at.y);
			bool flat = true;
			for (int n = 0; n < 8; ++n)
			{
				const double w = 0.7854 * n, far = (n % 2 ? 0.45 : 0.95) * 150.0 * wide;
				const Patch& p = Of(at.x + Exact::Cos(w) * far, at.y + Exact::Sin(w) * far);
				flat = flat && p.Room > 0.0 && std::fabs(p.Floor - here) < 1.0;
			}
			if (flat)
			{
				Put("Street/RubblePapers", {at.x, at.y, here}, Luck.Range(0.0, 2.0 * Pi), 0.0, 0.0, {wide, wide, 1.0});
				Out.back().Tint = {1, 1, 1};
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

	/** What stops people and bullets: for the heap columns as high as most of it is there, neighbours of one height in one box, and a
	 *  box for each larger piece that lies beside it. */
	void Harden(RubbleBoxes& boxes)
	{
		constexpr double Rise = 40.0; // one step
		const int wide = std::max(1, static_cast<int>(std::lround(Clamp(std::sqrt(Ground) / 14.0, 40.0, 125.0) / Cell))), across = Columns / wide, down = Rows / wide;
		std::vector<int> steps;
		for (int j = 0; j < down; ++j)
		{
			for (int i = 0; i < across; ++i)
			{
				std::vector<double> tops;
				for (int k = 0; k < wide * wide; ++k)
				{
					const Patch& p = Of(i * wide + k % wide, j * wide + k / wide);
					tops.push_back(p.Far > 0.0 || p.Room < Low ? 0.0 : p.High - p.Floor);
				}
				const auto most = tops.begin() + static_cast<std::ptrdiff_t>(tops.size() * 2 / 5);
				std::nth_element(tops.begin(), most, tops.end());
				steps.push_back(static_cast<int>(*most / Rise + 0.45));
			}
		}
		const auto at = [&](int i, int j) -> int& { return steps[static_cast<std::size_t>(j) * static_cast<std::size_t>(across) + static_cast<std::size_t>(i)]; };
		for (int j = 0; j < down; ++j)
		{
			for (int i = 0; i < across; ++i)
			{
				const int step = at(i, j);
				if (step <= 0)
				{
					continue;
				}
				int m = 1, n = 1;
				while (i + m < across && at(i + m, j) == step)
				{
					++m;
				}
				const auto same = [&](int row) { for (int k = 0; k < m; ++k) { if (at(i + k, row) != step) { return false; } } return true; };
				while (j + n < down && same(j + n))
				{
					++n;
				}
				for (int k = 0; k < m * n; ++k)
				{
					at(i + k % m, j + k / m) = 0;
				}
				const double low = -20.0, top = Of(i * wide, j * wide).Floor + step * Rise, side = wide * Cell;
				RubbleBox box;
				box.Half = {m * side * 0.5, n * side * 0.5, (top - low) * 0.5};
				box.At = Foot;
				box.At.Origin = Foot.ToWorld({(i * side - HalfX) + box.Half.x - Cell * 0.5, (j * side - HalfY) + box.Half.y - Cell * 0.5, (top + low) * 0.5});
				boxes.push_back(box);
			}
		}
		boxes.insert(boxes.end(), Boxes.begin(), Boxes.end());
	}

private:
	static constexpr double Least = 12.0; // lower than this it is no heap, cm
	static constexpr double Low = 60.0;   // where less than this may lie, no heap comes

	struct Patch
	{
		double Floor = 0.0, High = 0.0, Want = 0.0, Far = 1.0; // Far: how far from the heap, 0 on it
		double Room = 1e9;
		int Shows = 0, Laid = 0; // Shows: 1 the gravel does, 2 and no scanned heap hides it. Laid: how many of those lie here
	};

	const Frame Foot;
	PlacedList& Out;
	const double Cell, HalfX, HalfY;
	const int Columns, Rows;
	std::vector<Patch> Patches;
	std::vector<int> Inside;
	std::vector<double> Sums;
	RubbleBoxes Boxes;

	/** A frame of the world at a place of the foot's, turned by yaw and laid into the plane with these slopes along and across. */
	Frame Lying(const Vec3& at, double yaw, double slopeU, double slopeV) const
	{
		const double c = Exact::Cos(yaw), s = Exact::Sin(yaw);
		const Vec3 x = Normalized({c, s, slopeU}), z = Normalized({-c * slopeU + s * slopeV, -s * slopeU - c * slopeV, 1.0}), y = Cross(z, x);
		const auto turned = [&](const Vec3& v) { return Foot.X * v.x + Foot.Y * v.y + Foot.Z * v.z; };
		return {Foot.ToWorld(at), turned(x), turned(y), turned(z)};
	}

	std::size_t Index(int i, int j) const { return static_cast<std::size_t>(j) * static_cast<std::size_t>(Columns) + static_cast<std::size_t>(i); }
	const Patch& Of(int i, int j) const { return Patches[Index(i, j)]; }
	const Patch& Of(double x, double y) const
	{
		return Of(static_cast<int>(Clamp((x + HalfX) / Cell + 0.5, 0.0, Columns - 1.0)), static_cast<int>(Clamp((y + HalfY) / Cell + 0.5, 0.0, Rows - 1.0)));
	}
	Vec3 Near(int k) { return {(k % Columns + Luck.Range(-0.5, 0.5)) * Cell - HalfX, (k / Columns + Luck.Range(-0.5, 0.5)) * Cell - HalfY, 0.0}; }

	template <class What>
	void Each(const What& what)
	{
		for (int j = 0; j < Rows; ++j)
		{
			for (int i = 0; i < Columns; ++i)
			{
				what(Patches[Index(i, j)], i * Cell - HalfX, j * Cell - HalfY);
			}
		}
	}

	/** Turns Far, 0 in some patches and huge in the others, into the distance to the nearest of those. */
	void Measure()
	{
		static constexpr int Before[4][2] = {{-1, 0}, {0, -1}, {-1, -1}, {1, -1}};
		for (int step : {1, -1})
		{
			for (int m = 0; m < Rows; ++m)
			{
				for (int n = 0; n < Columns; ++n)
				{
					const int i = step > 0 ? n : Columns - 1 - n, j = step > 0 ? m : Rows - 1 - m;
					double& far = Patches[Index(i, j)].Far;
					for (const auto& b : Before)
					{
						const int p = i + b[0] * step, q = j + b[1] * step;
						if (p >= 0 && p < Columns && q >= 0 && q < Rows)
						{
							far = std::min(far, Of(p, q).Far + (b[0] && b[1] ? 1.4142 : 1.0) * Cell);
						}
					}
				}
			}
		}
	}

	/** How far a mound would stand out of the plan, on average and as a share of its height. Far too much where it would reach into
	 *  what stays free. */
	double Above(double x, double y, double radius, double height) const
	{
		for (int k = 0; k < 48; ++k)
		{
			const double w = 2.0 * Pi * k / 48.0, far = (k % 2 ? 0.97 : 0.8) * radius;
			if (Of(x + Exact::Cos(w) * far, y + Exact::Sin(w) * far).Room < Low)
			{
				return 1e9;
			}
		}
		double sum = 0.0, all = 0.0;
		for (int k = 0; k < 40; ++k)
		{
			const double far = 0.2 * (1 + k / 8) - 0.05, w = 0.7854 * k + far;
			const Patch& p = Of(x + Exact::Cos(w) * far * radius, y + Exact::Sin(w) * far * radius);
			sum += far * std::max(0.0, height * CoreHeight(far) - std::max(p.Want, 0.0)) / height;
			all += far;
		}
		return sum / all;
	}

	/** Raises the surface to `top` inside a box; top gets the place in the box, -1 to 1 both ways. */
	template <class Top>
	void Raise(double x, double y, double yaw, double a, double b, const Top& top, bool gravel = false)
	{
		const double c = Exact::Cos(yaw), s = Exact::Sin(yaw), reach = Exact::Hypot(a, b);
		const int i0 = std::max(0, static_cast<int>((x - reach + HalfX) / Cell)), i1 = std::min(Columns - 1, static_cast<int>((x + reach + HalfX) / Cell) + 1);
		const int j0 = std::max(0, static_cast<int>((y - reach + HalfY) / Cell)), j1 = std::min(Rows - 1, static_cast<int>((y + reach + HalfY) / Cell) + 1);
		for (int j = j0; j <= j1; ++j)
		{
			for (int i = i0; i <= i1; ++i)
			{
				const double dx = i * Cell - HalfX - x, dy = j * Cell - HalfY - y, u = (c * dx + s * dy) / a, v = (c * dy - s * dx) / b;
				if (std::fabs(u) > 1.0 || std::fabs(v) > 1.0)
				{
					continue;
				}
				Patch& p = Patches[Index(i, j)];
				const double high = top(u, v);
				if (high > p.High)
				{
					p.High = high;
					p.Shows = gravel && high - p.Floor > 0.5 * Least ? 1 : 0;
				}
				else if (high > -1e8 && !gravel && p.Shows == 1 && ++p.Laid > 2)
				{
					p.Shows = 2;
				}
			}
		}
	}
};

/** A heap of any outline on flat or uneven ground. `high`: how high at a place of the frame, in cm. `run`: how far pieces rolled away
 *  from it there. `road`: the ground was pushed up along its foot. */
template <class High, class Run>
void Heap(const Frame& foot, double halfX, double halfY, const High& high, const Run& run, bool road, unsigned seed, PlacedList& out, const RubbleSite& site, RubbleBoxes* boxes)
{
	Bed bed(foot, halfX, halfY, seed, out, site);
	Random& luck = bed.Luck;
	bed.Plan(high, run);
	const double size = Clamp(bed.Highest / 290.0, 0.28, 1.15), wide = std::sqrt(bed.Ground), longest = wide * 0.58;
	bed.Mounds();
	bed.Cover(size);
	// At its foot it runs out flat.
	for (const Vec3& at : bed.Border(260.0 * size))
	{
		const Vec3 out_ = bed.Outwards(at.x, at.y) * (luck.Range(-0.2, 0.7) * 200.0 * size);
		const double scale = size * luck.Range(0.7, 1.05), yaw = luck.Range(0.0, 2.0 * Pi);
		bed.Lay(Blankets[Field], at.x + out_.x, at.y + out_.y, yaw, scale, 4.0);
	}
	if (road)
	{
		for (const Vec3& at : bed.Border(230.0))
		{
			const std::size_t kind = static_cast<std::size_t>(luck.Unit() * 2.999);
			const Vec3 out_ = bed.Outwards(at.x, at.y) * luck.Range(-40.0, 90.0);
			if (luck.Chance(0.75))
			{
				const double tilt = luck.Range(0.10, 0.65), scale = luck.Range(0.85, 1.15);
				bed.Lift(Road[kind], at.x + out_.x, at.y + out_.y, scale, tilt);
			}
		}
	}
	const auto anywhere = [&]() { return bed.Anywhere(); };
	const auto outside = [&]() { return bed.Outside(); };
	// Whole floors that came down on each other look out of a large heap.
	const int floors = bed.Highest > 250.0 ? static_cast<int>(bed.Ground / 450000.0 + luck.Unit()) : 0;
	for (int k = 0; k < floors; ++k)
	{
		const Vec3 at = bed.Anywhere();
		double yaw = luck.Range(0.0, 2.0 * Pi);
		for (int n = 0; n < 4; ++n)
		{
			const Piece& piece = Plates[n < 3 ? static_cast<std::size_t>(luck.Unit() * 2.999) : 3];
			if (piece.Long < longest * 1.2)
			{
				const double scale = luck.Range(0.85, 1.05), y = at.y + luck.Range(-60, 60), x = at.x + luck.Range(-60, 60);
				bed.Drop(piece, x, y, yaw, scale, 0.8);
			}
			yaw += luck.Range(-0.2, 0.2);
		}
	}
	bed.Strew(Lumps, bed.Ground * 0.10, longest * 0.8, 1.0, anywhere);
	bed.Strew(Plates, bed.Ground * 0.60, longest, 0.95, anywhere);
	bed.Strew(Frames, bed.Ground * 0.24, longest, 1.0, anywhere);
	bed.Strew(Beams, bed.Ground * 0.12, longest, 1.0, anywhere);
	bed.Strew(Metal, bed.Ground * 0.26, longest * 0.8, 0.9, anywhere);
	bed.Strew(Things, bed.Ground * 0.14, longest * 0.7, 1.0, anywhere);
	// Some were driven in and stand out at an angle: that is what one sees of a heap against the sky.
	const int upright = static_cast<int>(1.5 + bed.Ground / 210000.0);
	for (int k = 0; k < upright; ++k)
	{
		const Vec3 at = bed.Anywhere();
		const Piece& piece = luck.Chance(0.33) ? Beams[1 + static_cast<std::size_t>(luck.Unit() * 4.99)] : Plates[4 + static_cast<std::size_t>(luck.Unit() * 5.99)];
		if (piece.Long < longest)
		{
			const double deep = luck.Range(0.32, 0.46), tilt = luck.Range(0.4, 1.05), scale = luck.Range(0.85, 1.1), yaw = luck.Range(0.0, 2.0 * Pi);
			bed.Stick(piece, at.x, at.y, yaw, scale, tilt, deep);
		}
	}
	bed.Strew(Frames, bed.Beside * 0.08, std::min(longest * 0.7, 400.0), 0.8, outside);
	bed.Strew(Things, bed.Beside * 0.05, longest * 0.6, 0.8, outside);
	bed.Strew(Plates, bed.Beside * 0.10, std::min(longest * 0.5, 350.0), 0.8, outside);
	bed.Strew(Lumps, bed.Ground * 0.20, longest * 0.45, 1.2, [&]() { return bed.Hollow(anywhere, 60.0); });
	bed.Crumbs(static_cast<int>(2.0 + bed.Beside / 26000.0), Clamp(size * 1.3, 0.4, 1.4), outside);
	// Each piece that flew off broke once more where it came down.
	bed.Strew(Thrown, bed.Beside * 0.42, longest * 0.4, 1.0, outside, true);
	bed.Papers(static_cast<int>(bed.Beside / 22000.0));
	if (boxes)
	{
		bed.Harden(*boxes);
	}
}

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
		const double uneven = std::max({s.x, s.y, s.z}) / std::min({s.x, s.y, s.z}), cost = std::max(0.0, Exact::Log(uneven) - 0.15) + 0.12 * std::fabs(Exact::Log(s.x * s.y * s.z) / 3.0);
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

/** A heap of what a tower is made of, `width` across and about `height` high, without a border: at its foot lie single pieces.
 *  From 150 to 2000 cm wide; loose rubble is a third to 0.45 as high as it is wide. */
inline void Pile(const Frame& foot, double width, double height, unsigned seed, PlacedList& out, const RubbleSite& site = {}, RubbleBoxes* boxes = nullptr)
{
	using namespace RubbleParts;
	const double reach = width * 0.5, room = reach + 160.0 + reach * 0.5;
	Heap(foot, room, room, [&](double x, double y)
	{
		const double far = Exact::Hypot(x, y), side = far > 1.0 ? reach / far : 0.0; // its outline has bays, whatever its size
		return height * 0.8 * CoreHeight(far / (reach * (0.95 + 0.17 * Wander(x * side, y * side, width * 1.3, seed)))) * (1.0 + 0.2 * Wander(x, y, reach, seed + 1u));
	}, [&](double, double) { return 25.0 + reach * 0.11; }, false, seed, out, site, boxes);
}

/** Rubble that slid out from under something, such as a wall, along the line between two points on the ground. `outwards` is the
 *  way it slid, `reach` how far. At the line it is about half as high as it is wide, at most 520 cm. */
inline void Skirt(const Vec3& from, const Vec3& to, const Vec3& outwards, double reach, unsigned seed, PlacedList& out, const RubbleSite& site = {}, RubbleBoxes* boxes = nullptr)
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
	const double half = Exact::Hypot(to.x - from.x, to.y - from.y) * 0.5, high = std::min(reach * 0.5, 480.0), room = reach * 1.5 + 160.0;
	Heap(foot, half + room, room, [&](double x, double y)
	{
		const double end = std::max(std::fabs(x) - half + reach * 0.25, 0.0);
		return y < -0.3 * reach ? 0.0 : high * CoreHeight(Exact::Hypot(end, y) / (reach * (0.92 + 0.2 * Wander(x, 0.0, reach * 1.6, seed)))) * (0.95 + 0.25 * Wander(x, y, reach, seed + 1u));
	}, [&](double, double) { return 30.0 + reach * 0.13; }, false, seed, out, site, boxes);
}

/** What lies round the foot of a square tower that toppled. `base`: the middle of its foot on the ground, x and y along its sides,
 *  `half` a side. `way`: where it leans. There its lowest floors were crushed and pushed out, `reach` far from its wall, the road
 *  broke and was pushed up, and pieces lie as far as three times that. On the side it rose from there is little. */
inline void Wreckage(const Frame& base, double half, const Vec3& way, double reach, unsigned seed, PlacedList& out, const RubbleSite& site = {}, RubbleBoxes* boxes = nullptr)
{
	using namespace RubbleParts;
	const Vec3 lean = Normalized({Dot(way, base.X), Dot(way, base.Y), 0.0}, {1, 0, 0}), shift = lean * (reach * 0.8);
	Frame foot = base;
	foot.Origin = base.ToWorld(shift);
	const double high = std::min(reach * 0.56, 560.0), room = half + reach * 2.4;
	const auto towards = [&](double x, double y) // 0 on the side it rose from, 1 where it leans
	{
		const double far = Exact::Hypot(x, y);
		return far < 1.0 ? 0.5 : Ramp((x * lean.x + y * lean.y) / far, -0.45, 0.6) * Ramp(x * lean.x + y * lean.y, -0.5 * half, 0.4 * half);
	};
	Heap(foot, room, room, [&](double px, double py)
	{
		const double x = px + shift.x, y = py + shift.y, dx = std::max(std::fabs(x) - half, 0.0), dy = std::max(std::fabs(y) - half, 0.0), k = towards(x, y);
		return high * k * CoreHeight(Exact::Hypot(dx, dy) / (reach * (0.3 + 0.65 * k) * (1.0 + 0.2 * Wander(x, y, reach * 1.7, seed)))) * (1.0 + 0.22 * Wander(x, y, reach, seed + 1u));
	}, [&](double px, double py) { return Lerp(60.0, reach * 0.62, towards(px + shift.x, py + shift.y)); }, true, seed, out, site, boxes);
}

/** Single pieces far from the heap. They thin out from the middle to nothing at `radius`. */
inline void Scatter(const Vec3& centre, double radius, unsigned seed, PlacedList& out, const RubbleSite& site = {}, RubbleBoxes* boxes = nullptr)
{
	using namespace RubbleParts;
	Frame foot;
	foot.Origin = centre;
	Bed bed(foot, radius * 1.05, radius * 1.05, seed, out, site);
	Random& luck = bed.Luck;
	const double ground = Pi * radius * radius;
	const auto thinning = [&]()
	{
		double far = luck.Unit();
		for (int k = 0; k < 6 && luck.Unit() > (1.0 - far) * std::min(1.0, far * 4.0); ++k)
		{
			far = luck.Unit();
		}
		const double w = luck.Range(0.0, 2.0 * Pi);
		return Vec3{Exact::Cos(w) * far * radius, Exact::Sin(w) * far * radius, 0.0};
	};
	const int fields = static_cast<int>(1.0 + ground / 2600000.0);
	for (int k = 0; k < fields; ++k)
	{
		const Vec3 at = thinning();
		const double scale = luck.Range(0.5, 0.8), yaw = luck.Range(0.0, 2.0 * Pi);
		bed.Lay(Blankets[Field], at.x, at.y, yaw, scale, 1.0);
	}
	bed.Crumbs(fields * 3, 1.2, thinning);
	bed.Strew(Plates, ground * 0.022, std::min(radius * 0.5, 350.0), 0.7, thinning);
	bed.Strew(Beams, ground * 0.005, std::min(radius * 0.6, 430.0), 0.7, thinning);
	bed.Strew(Things, ground * 0.005, radius * 0.4, 0.7, thinning);
	bed.Strew(Thrown, ground * 0.034, radius * 0.4, 0.9, thinning, true);
	if (boxes)
	{
		bed.Harden(*boxes);
	}
}

/** What the fall left on a bay of a roof or a terrace, or on a floor whose ceiling is gone. `share` of the ground lies under it. */
inline void Strewn(const DeckTile& bay, double share, PlacedList& out, RubbleBoxes* boxes = nullptr)
{
	using namespace RubbleParts;
	constexpr double Half = 400.0;
	Bed bed(bay.At, Half + 60.0, Half + 60.0, TornParts::SeedOf(bay.Seed, 3u), out);
	Random& luck = bed.Luck;
	const double ground = 4.0 * Half * Half * share;
	// On a floor that leans, most of it slid to the lower side.
	const double slopeX = bay.At.X.z, slopeY = bay.At.Y.z, steep = Exact::Hypot(slopeX, slopeY);
	const auto place = [&]()
	{
		Vec3 at;
		for (int k = 0; k < 8; ++k)
		{
			const auto side = [&](int up, int down) { return luck.Range(bay.Edge[static_cast<std::size_t>(down)] ? -Half + 50.0 : -Half, bay.Edge[static_cast<std::size_t>(up)] ? Half - 50.0 : Half); };
			at = {side(0, 2), side(1, 3), 0.0};
			if (steep < 0.05 || luck.Unit() > 0.5 + 1.2 * (slopeX * at.x + slopeY * at.y) / Half)
			{
				break;
			}
		}
		return at;
	};
	const double scale = luck.Range(0.6, 0.9), yaw = luck.Range(0.0, 2.0 * Pi), y = luck.Range(-120.0, 120.0), x = luck.Range(-120.0, 120.0);
	bed.Lay(Blankets[Field], x, y, yaw, scale, 3.0);
	bed.Strew(Plates, ground * 0.36, 440.0, 0.8, place);
	bed.Strew(Frames, ground * 0.12, 400.0, 0.8, place);
	bed.Strew(Metal, ground * 0.10, 300.0, 0.8, place);
	bed.Strew(Things, ground * 0.10, 320.0, 0.8, place);
	bed.Strew(Lumps, ground * 0.32, 130.0, 1.0, place, true);
	if (boxes)
	{
		bed.Harden(*boxes);
	}
}

/** Whole floor plates that came down on each other, `count` of them, the lowest about `length` long (400 to 800 cm). They lie askew,
 *  because something is always caught between them. */
inline void Stack(const Frame& foot, double length, int count, unsigned seed, PlacedList& out, const RubbleSite& site = {}, RubbleBoxes* boxes = nullptr)
{
	using namespace RubbleParts;
	Bed bed(foot, length * 1.1, length * 1.1, seed, out, site);
	Random& luck = bed.Luck;
	const auto below = [&]() { return Vec3{luck.Range(-0.42, 0.42) * length, luck.Range(-0.32, 0.32) * length, 0.0}; };
	double yaw = luck.Range(-0.4, 0.4), wide = length;
	for (int k = 0; k < count; ++k)
	{
		// What it lies on: more on one side, so that it leans.
		const double side = luck.Chance(0.5) ? 1.0 : -1.0;
		bed.Strew(Lumps, length * length * 0.05, 130.0, 1.0, [&]() { Vec3 at = below(); at.x = std::fabs(at.x) * side; return at; });
		if (length > 500.0 && k == 0)
		{
			const double turned = luck.Range(0.9, 2.2), y = luck.Range(-0.1, 0.1) * length;
			bed.Drop(Beams[3], side * length * 0.3, y, turned, 1.0, 0.8);
		}
		std::size_t kind = 0;
		while (kind < 4 && Plates[kind].Long > wide * 1.18)
		{
			++kind;
		}
		kind = std::min<std::size_t>(kind + (luck.Chance(0.5) ? 1 : 0), 4);
		const double y = luck.Range(-0.07, 0.07) * length, x = luck.Range(-0.07, 0.07) * length;
		bed.Drop(Plates[kind], x, y, yaw, Clamp(wide / Plates[kind].Long, 0.82, 1.18), 0.9);
		yaw += luck.Range(-0.45, 0.45);
		wide *= luck.Range(0.78, 0.96);
	}
	bed.Strew(Lumps, length * length * 0.06, 110.0, 1.0, [&]()
	{
		const double w = luck.Range(0.0, 2.0 * Pi), far = length * luck.Range(0.4, 0.75);
		return Vec3{Exact::Cos(w) * far, Exact::Sin(w) * far, 0.0};
	});
	for (int k = 0; k < 3; ++k)
	{
		const double w = luck.Range(0.0, 2.0 * Pi);
		const Vec3 at{Exact::Cos(w) * length * 0.42, Exact::Sin(w) * length * 0.36, 0.0};
		bed.Put("Street/RubbleCrumbsA", {at.x, at.y, bed.Height(at.x, at.y)}, w, 0.0, 0.0, {1.2, 1.2, 1.2});
	}
	if (boxes)
	{
		bed.Harden(*boxes);
	}
}

/** The torn end of a floor 25 cm thick with bars, cables and pieces of slab that hang from it. `edge` lies on top of the floor in
 *  the middle of its end: x along it, y outwards, z up. */
inline void Hang(const Frame& edge, double length, unsigned seed, PlacedList& out) { TornHang(edge, length, seed, out); }

/** A model for a box that stops bullets, and how to scale it so that it fills the box to within about 5 cm. It lies flat: put its origin at
 *  the middle of the box's lower side. Where that would stretch one axis by more than 1.35 against another, use Fill instead,
 *  which also turns the model and takes several. */
inline const char* FillBox(const Vec3& half, unsigned, Vec3& scale)
{
	double stretch = 1.0;
	return RubbleParts::Fillers[RubbleParts::Nearest(half * 2.0, stretch, scale)].Model;
}

/** Fills a box that stops bullets: turns the model so that it is stretched least, and lays several in a row where the box is long. */
inline void Fill(const Frame& box, const Vec3& half, unsigned seed, PlacedList& out)
{
	using namespace RubbleParts;
	static constexpr int Turns[6][3] = {{0, 1, 2}, {1, 0, 2}, {0, 2, 1}, {2, 0, 1}, {1, 2, 0}, {2, 1, 0}};
	const double size[3] = {half.x * 2.0, half.y * 2.0, half.z * 2.0};
	const Vec3 axes[3] = {box.X, box.Y, box.Z};
	const int longest = size[0] >= size[1] && size[0] >= size[2] ? 0 : size[1] >= size[2] ? 1 : 2;
	Random luck(seed);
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
