// What came down inside the fallen tower: the middles of its floors, which lean on each other from storey to storey, and the crack in its
// outer wall. Both only put models and give the boxes that stop people and bullets. TiltLayout.h says where.
#pragma once

#include "RubblePiles.h"
#include "TowerTorn.h"

#include <vector>

namespace PeakCore
{
namespace TornMiddle
{
/** Lays a piece of RubbleParts from one place to another. Both lie on its top, in the middle of its ends. `roll` turns it about that line. */
inline void Span(const Frame& g, const RubbleParts::Piece& piece, const Vec3& from, const Vec3& to, double wide, double roll, unsigned seed, PlacedList& out, RubbleBoxes* boxes)
{
	const Vec3 a = g.ToWorld(from), b = g.ToWorld(to);
	Frame f;
	f.X = Normalized(b - a);
	f.Y = Normalized(Cross(g.Z, f.X));
	f.Z = Cross(f.X, f.Y);
	const Vec3 y = f.Y * Exact::Cos(roll) + f.Z * Exact::Sin(roll), z = f.Z * Exact::Cos(roll) - f.Y * Exact::Sin(roll);
	f.Y = y;
	f.Z = z;
	const double along = Length(b - a) / piece.Long, across = wide / piece.Wide, thick = Clamp(along, 0.8, 1.15);
	f.Origin = (a + b) * 0.5 - f.Z * (piece.High * thick);
	// Turned round it is another piece.
	Frame lies = f;
	if (TornParts::Luck(seed, 1u) < 0.5)
	{
		lies.X = f.X * -1.0;
		lies.Y = f.Y * -1.0;
	}
	TornParts::Put(out, piece.Model, lies, seed, 2u, {along, across, thick});
	if (boxes)
	{
		const double high = piece.High * thick * 0.5;
		boxes->push_back({{f.Origin + f.Z * high, f.X, f.Y, f.Z}, {Length(b - a) * 0.46, wide * 0.44, high}});
	}
}

/** The bars by which a plate still hangs from a rim: out of the rim at `from`, down into the plate that begins at `top` and goes on
 *  towards `end`. All on top of the concrete; `wide` along the rim. */
inline void Hold(const Frame& g, const Vec3& from, const Vec3& top, const Vec3& end, double wide, unsigned seed, PlacedList& out)
{
	const Vec3 a = g.ToWorld(from), b = g.ToWorld(top + Normalized(end - top) * 42.0);
	Frame f;
	f.Y = Normalized(b - a);
	f.X = Normalized(Cross(f.Y, g.Z));
	f.Z = Cross(f.X, f.Y);
	f.Origin = (a + b) * 0.5;
	const int count = std::max(1, static_cast<int>(std::lround(wide / 105.0)));
	for (int n = 0; n < count; ++n)
	{
		const unsigned question = 40u + static_cast<unsigned>(n) * 6u;
		const bool turned = TornParts::Luck(seed, question) < 0.5;
		const Frame at = TornParts::On(f, {((n + 0.5) / count - 0.5) * wide, 0, 0}, turned ? Pi : 0.0);
		TornParts::Put(out, TornParts::Luck(seed, question + 1u) < 0.5 ? "Street/BendTieA" : "Street/BendTieB", at, seed, question + 2u, {wide / (count * 100.0), Length(b - a) / 60.0, 1});
	}
}
}

/** The middle of a floor, 8 by 8 m, that fell in. `floor`: the frame of that storey, z up. The pieces fill the hole down to the storey
 *  below and stay within 4 m of the middle in x and y. `lands`: the floor below still has its middle, and a heap lies on it;
 *  otherwise the pieces are jammed between both rims and one looks past them further down. They slope towards `down`, 0 for +x and 1 for -y. */
inline void FallenMiddle(const Frame& floor, unsigned seed, bool lands, int down, PlacedList& out, RubbleBoxes* boxes = nullptr)
{
	using namespace RubbleParts;
	constexpr double Storey = TornParts::Storey, Rim = 394.0;
	Frame g = floor;
	if (down == 1)
	{
		g.X = floor.Y * -1.0;
		g.Y = floor.X;
	}
	Random luck(seed);
	const double flip = luck.Chance(0.5) ? 1.0 : -1.0;
	const auto at = [&](double x, double y, double z) { return Vec3{x, y * flip, z}; };
	const double foot = lands ? -Storey + 130.0 : -Storey + 6.0;

	// The larger half broke off along the high rim, went down like a flap and still hangs there by its bars.
	const double reach = luck.Range(20.0, 90.0), aside = luck.Range(-215.0, -185.0), skew = luck.Range(-30.0, 30.0);
	TornMiddle::Span(g, Plates[2], at(-Rim + 34.0, aside, -8.0), at(reach, aside + skew, -Storey + 45.0), 385.0, luck.Range(-0.05, 0.05), seed + 1u, out, boxes);
	TornMiddle::Hold(g, at(-Rim - 4.0, aside, -2.0), at(-Rim + 34.0, aside, -8.0), at(reach, aside + skew, -Storey + 45.0), 330.0, seed + 21u, out);
	// The next plate lies with its upper end on that one and stands on the low rim of the floor below.
	const double upper = luck.Range(-170.0, -110.0), slope = (Storey - 49.0) / (Rim + reach);
	TornMiddle::Span(g, Plates[1], at(upper, aside + luck.Range(20.0, 60.0), -4.0 - slope * (upper + Rim) + 24.0), at(Rim - 6.0, aside + luck.Range(0.0, 50.0), foot), 345.0, luck.Range(-0.09, 0.09), seed + 2u, out, boxes);
	// Beside them a part of the floor hangs almost straight down.
	const double hangs = luck.Range(235.0, 300.0), sway = luck.Range(70.0, 150.0), beside = luck.Range(190.0, 215.0);
	TornMiddle::Span(g, Plates[4], at(-Rim + 34.0, beside, -8.0), at(-Rim + 30.0 + sway, beside + luck.Range(-20.0, 20.0), -6.0 - hangs), 300.0, luck.Range(-0.12, 0.12), seed + 3u, out, boxes);
	TornMiddle::Hold(g, at(-Rim - 4.0, beside, -2.0), at(-Rim + 34.0, beside, -8.0), at(-Rim + 30.0 + sway, beside, -6.0 - hangs), 250.0, seed + 23u, out);
	// A plate that turned over the other way, from the side rim across to the low one.
	const double low = luck.Range(-270.0, -215.0);
	const double sideX = luck.Range(110.0, 170.0), lowX = luck.Range(215.0, 285.0), lowY = luck.Range(105.0, 150.0);
	TornMiddle::Span(g, Plates[6], at(sideX, Rim - 24.0, -10.0), at(lowX, lowY, low), 225.0, luck.Range(-0.15, 0.15), seed + 4u, out, boxes);
	TornMiddle::Hold(g, at(sideX, Rim + 4.0, -2.0), at(sideX, Rim - 24.0, -10.0), at(lowX, lowY, low), 180.0, seed + 24u, out);
	// What held the floor.
	const double beamX = luck.Range(-120.0, 40.0), beamY = luck.Range(40.0, 110.0);
	TornMiddle::Span(g, Beams[0], at(-Rim + 10.0, 330.0, -34.0), at(Rim - 30.0, beamY, foot + 30.0), 100.0, luck.Range(-0.4, 0.4), seed + 5u, out, boxes);
	TornMiddle::Span(g, Beams[1], at(beamX, Rim - 14.0, -30.0), at(beamX + luck.Range(60.0, 150.0), 40.0, -Storey + 70.0), 40.0, luck.Range(-0.3, 0.3), seed + 6u, out, boxes);
	if (luck.Chance(0.6))
	{
		TornMiddle::Span(g, Beams[3], at(Rim - 20.0, luck.Range(-330.0, -290.0), -48.0), at(luck.Range(190.0, 260.0), luck.Range(-250.0, -170.0), -Storey + 85.0), 46.0, 0.0, seed + 7u, out, boxes);
	}
	// Bars, trays and ducts were pulled down with them.
	TornMiddle::Span(g, Things[3], at(-60.0, Rim - 8.0, -26.0), at(luck.Range(-10.0, 60.0), 150.0, -Storey * 0.72), 60.0, 0.4, seed + 8u, out, nullptr);
	TornMiddle::Span(g, Metal[2], at(reach - 150.0, aside + skew, -4.0 - slope * (reach - 150.0 + Rim) + 3.0), at(reach + 70.0, aside + skew, -4.0 - slope * (reach + 70.0 + Rim) + 40.0), 70.0, 0.1, seed + 9u, out, nullptr);

	if (!lands)
	{
		return;
	}
	Frame below = g;
	below.Origin = g.ToWorld({0, 0, -Storey});
	RubbleSite site;
	site.Room = [below](const Vec3& world)
	{
		const Vec3 p = below.ToLocal(world);
		return std::max(std::fabs(p.x), std::fabs(p.y)) < 385.0 ? 1000.0 : 0.0;
	};
	// It slid towards the low side before it came to rest.
	Heap(below, 400.0, 400.0, [&](double x, double y)
	{
		const double far = Exact::Hypot((x - 70.0) / 330.0, y / 350.0) * (1.0 + 0.16 * Wander(x, y, 330.0, seed));
		return 190.0 * CoreHeight(far) * (1.0 + 0.25 * Wander(x, y, 210.0, seed + 1u));
	}, [](double, double) { return 40.0; }, false, seed + 11u, out, site, boxes);
}

/** A crack through an outer wall of the fallen tower. `wall`: on the line of the wall, x along it, y out of the building, z up from the
 *  floor of the lowest storey that is open. The tiles in the crack are left out; this puts back what is left of their windows, so that it
 *  runs through the frames and not along the tiles. */
struct WallCrack
{
	struct Storey
	{
		double From, To;    // the tiles that are left out, along the wall
		double Left, Right; // how wide it is open at the foot of this storey
	};
	std::vector<Storey> Open;    // from the lowest up
	double Left = 0, Right = 0;  // the same at the foot of the storey above the last one
};

inline void TornCrack(const Frame& wall, const WallCrack& crack, unsigned seed, PlacedList& out, RubbleBoxes* boxes = nullptr)
{
	constexpr double High = TornParts::Storey, Bay = 200.0; // one window
	const auto put = [&](const char* model, double x, double z, unsigned question)
	{
		TornParts::Put(out, model, TornParts::On(wall, {x, 0, z}), seed, question);
	};
	const auto parapet = [&](double x, double z, double high, unsigned question) // the wall under a window, from inside
	{
		const RubbleBox box{{wall.ToWorld({x + Bay * 0.5, -13.0, z + high * 0.5}), wall.X, wall.Y, wall.Z}, {Bay * 0.5, 11.0, high * 0.5}};
		Fill(box.At, box.Half, seed + question, out);
		if (boxes)
		{
			boxes->push_back(box);
		}
	};
	for (size_t k = 0; k < crack.Open.size(); ++k)
	{
		const WallCrack::Storey& s = crack.Open[k];
		const bool last = k + 1 == crack.Open.size();
		const double foot = static_cast<double>(k) * High, left = last ? crack.Left : crack.Open[k + 1].Left, right = last ? crack.Right : crack.Open[k + 1].Right;
		const auto open = [&](double x, double from, double to) { return Clamp((std::min(x + Bay, to) - std::max(x, from)) / Bay, 0.0, 1.0); }; // how much of a window
		const int count = static_cast<int>((s.To - s.From) / Bay + 0.5);
		std::vector<int> stands(static_cast<size_t>(count), 0); // 0 gone, 1 up to the knee, 2 all of it
		for (int n = 0; n < count; ++n)
		{
			const double x = s.From + n * Bay, below = open(x, s.Left, s.Right), above = open(x, left, right);
			const unsigned question = 1000u + static_cast<unsigned>(k) * 100u + static_cast<unsigned>(n) * 10u;
			const double luck = TornParts::Luck(seed, question);
			if (below < 0.35 && above < 0.35)
			{
				stands[static_cast<size_t>(n)] = 2;
				put(n % 2 == 0 ? "Street/CedarFrameCrackL" : "Street/CedarFrameCrackR", x, foot, question + 1u);
				if (luck < 0.6)
				{
					put(n % 2 == 0 ? "Street/CedarShardsL" : "Street/CedarShardsR", x, foot, question + 2u);
				}
				parapet(x, foot, 88.0, question + 3u);
			}
			else if (below < 0.6)
			{
				stands[static_cast<size_t>(n)] = 1;
				put(luck < 0.4 ? "Street/CedarStumpA" : luck < 0.7 ? "Street/CedarStumpB" : "Street/CedarStumpC", x, foot, question + 1u);
				parapet(x, foot, 45.0 + 30.0 * luck, question + 3u);
			}
			else if (above < 0.6)
			{
				put("Street/CedarFrameHung", x, foot + High, question + 1u);
			}
		}
		// Where a window that is left stands beside the crack, the wall is broken off.
		for (int n = 0; n <= count; ++n)
		{
			const int before = n > 0 ? stands[static_cast<size_t>(n - 1)] : 2, after = n < count ? stands[static_cast<size_t>(n)] : 2;
			if (before == after || std::max(before, after) == 0)
			{
				continue;
			}
			const double to = after < before ? 1.0 : -1.0, x = s.From + n * Bay; // towards the crack
			const unsigned question = 1500u + static_cast<unsigned>(k) * 100u + static_cast<unsigned>(n) * 10u;
			const auto edge = [&](const char* model, double z, double longer, double far, unsigned more)
			{
				const Frame f{wall.ToWorld({x, -1.0, foot + z}), wall.Z * to, wall.X * to, wall.Y};
				TornParts::Put(out, model, f, seed, question + more, {longer, far, 1});
			};
			const double luck = TornParts::Luck(seed, question);
			if (std::min(before, after) == 0)
			{
				edge("Street/TornEdge100A", 45.0, 0.9, 0.5 + 0.4 * luck, 1u);
			}
			if (std::max(before, after) == 2)
			{
				edge(luck < 0.5 ? "Street/TornEdge200A" : "Street/TornEdge200B", 205.0, 1.15, 0.35 + 0.3 * luck, 2u);
			}
		}
		// The floors end there too.
		const double from = std::max(s.From, s.Left - 40.0), to = std::min(s.To, s.Right + 40.0);
		TornHang(TornParts::On(wall, {(from + to) * 0.5, 0, foot}), to - from, seed + 100u + static_cast<unsigned>(k), out);
	}
}
}
