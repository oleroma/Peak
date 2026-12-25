// What is left of a storey of the towers whose outer wall is gone: the torn edge of its floor, what hangs from its ceiling and
// what lies at the brink. Only for the eye: where one stands and what stops a bullet is decided by the boxes of CityLayout.h.
// The models come from Tools/assets/street/build_towers_torn.py and towers_torn_hang.py.
#pragma once

#include "Placed.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>

namespace PeakCore
{
namespace TornParts
{
// The same numbers as in CityLayout.h.
constexpr double Half = 1200.0, Tile = 400.0, Storey = 360.0;

/** A number from 0 to 1, always the same for the same seed and question. */
inline double Luck(unsigned seed, unsigned question)
{
	unsigned h = seed * 2654435761u ^ (question + 1u) * 2246822519u;
	h = (h ^ (h >> 15)) * 3266489917u;
	h = (h ^ (h >> 13)) * 668265263u;
	return (h ^ (h >> 16)) / 4294967296.0;
}

inline unsigned SeedOf(int which, int side, int n, int storey) { return static_cast<unsigned>(which * 7919 + side * 1301 + n * 211 + storey * 31 + 17); }

/** The middle of the outer edge of a tile, on top of its floor: x along the edge, y out of the building, z up. */
inline Frame EdgeOf(const Frame& tower, int side, int n, int storey)
{
	const double along = -Half + (n + 0.5) * Tile, up = storey * Storey;
	const bool westEast = side < 2;
	const double sign = side == 0 || side == 2 ? -1.0 : 1.0; // west and north look the other way
	const Vec3 at = westEast ? Vec3{sign * Half, along, up} : Vec3{along, sign * Half, up};
	Frame f;
	f.Origin = tower.ToWorld(at);
	f.X = westEast ? tower.Y * -sign : tower.X * sign;
	f.Y = westEast ? tower.X * sign : tower.Y * sign;
	f.Z = tower.Z;
	return f;
}

/** A place in another frame, turned about its z axis by an angle and then tipped about its own x axis, both in radians. */
inline Frame On(const Frame& f, const Vec3& at, double turn = 0.0, double tip = 0.0)
{
	const double c = std::cos(turn), s = std::sin(turn), ct = std::cos(tip), st = std::sin(tip);
	const Vec3 aside = f.Y * c - f.X * s;
	Frame g;
	g.Origin = f.ToWorld(at);
	g.X = f.X * c + f.Y * s;
	g.Y = aside * ct + f.Z * st;
	g.Z = f.Z * ct - aside * st;
	return g;
}

inline void Put(PlacedList& out, const char* model, const Frame& at, unsigned seed, unsigned question, Vec3 scale = {1, 1, 1})
{
	Placed p;
	p.Model = model;
	p.At = at;
	p.Scale = scale;
	const double shade = 0.90 + 0.16 * Luck(seed, question + 900u); // no two storeys have the same dust on them
	p.Tint = {shade, shade, shade * (0.97 + 0.05 * Luck(seed, question + 901u))};
	p.Seed = Luck(seed, question + 902u);
	out.push_back(p);
}

/** Broken floor along an edge of any length. The pieces come 400, 200 and 100 cm long and are stretched a little to fit. */
inline void Floor(const Frame& edge, double length, unsigned seed, PlacedList& out)
{
	static constexpr const char* Long[] = {"Street/TornEdge400A", "Street/TornEdge400B", "Street/TornEdge400C"};
	static constexpr const char* Middle[] = {"Street/TornEdge200A", "Street/TornEdge200B", "Street/TornEdge200C"};
	if (length < 45.0)
		return;
	const int hundreds = std::max(1, static_cast<int>(std::lround(length / 100.0)));
	const double stretch = length / (hundreds * 100.0);
	int done = 0, last = -1;
	for (unsigned k = 0; done < hundreds; ++k)
	{
		const int left = hundreds - done;
		const double luck = Luck(seed, k * 5u);
		const int size = left >= 4 && luck < 0.55 ? 4 : left >= 2 && luck < 0.85 ? 2 : 1;
		int kind = std::min(2, static_cast<int>(Luck(seed, k * 5u + 1u) * 3.0));
		if (kind == last)
			kind = (kind + 1) % 3; // never the same one twice in a row
		last = size == 1 ? -1 : kind;
		const char* model = size == 4 ? Long[kind] : size == 2 ? Middle[kind] : "Street/TornEdge100A";
		Put(out, model, On(edge, {-length * 0.5 + (done + size * 0.5) * 100.0 * stretch, 0, 0}), seed, k * 5u + 2u, {stretch, 1, 1});
		done += size;
	}
}

/** A piece that hangs: how far it reaches to both sides, how many square metres of the view it takes, how often it is chosen. */
struct Kind
{
	const char* Model;
	double Left, Right, Closes, Often;
};
inline constexpr Kind FromFloor[] = { // from the broken end of a slab, where nothing else is
	{"Street/TornSlabHang110", -66, 70, 1.1, 0.30}, {"Street/TornSlabHang180", -108, 106, 2.3, 0.26}, {"Street/TornSlabHang280", -168, 150, 3.9, 0.12},
	{"Street/TornBars", -60, 72, 0.3, 0.55}, {"Street/TornCables", -24, 172, 0.4, 0.45}, {"Street/TornInsulation", -98, 90, 1.7, 0.16}};
inline constexpr Kind FromCeiling[] = { // from under a ceiling with rooms behind it
	{"Street/TornDuct", -42, 64, 0.8, 0.34}, {"Street/TornTray", -168, 134, 0.9, 0.30}, {"Street/TornPipe", -164, 128, 0.3, 0.36},
	{"Street/TornFrame", -68, 90, 0.9, 0.26}, {"Street/TornCurtain", -72, 70, 2.0, 0.20}, {"Street/TornBlind", -50, 60, 1.1, 0.20}};

/** Hangs pieces of a list side by side along the edge until `open` square metres are used up. */
template <std::size_t Count>
inline void Hang(const Kind (&kinds)[Count], const Frame& edge, double length, unsigned seed, double& open, PlacedList& out)
{
	double from = -length * 0.5 + 10.0 + 70.0 * Luck(seed, 50u);
	for (unsigned k = 0; k < 40u && from < length * 0.5 - 60.0; ++k)
	{
		const Kind& kind = kinds[std::min(Count - 1, static_cast<std::size_t>(Luck(seed, 60u + k * 4u) * static_cast<double>(Count)))];
		const double wide = kind.Right - kind.Left;
		if (Luck(seed, 61u + k * 4u) < kind.Often && kind.Closes <= open && from + wide <= length * 0.5 + 4.0)
		{
			Put(out, kind.Model, On(edge, {from - kind.Left, 0, 0}), seed, 62u + k * 4u);
			open -= kind.Closes;
			from += wide;
		}
		from += 20.0 + 60.0 * Luck(seed, 63u + k * 4u);
	}
}
}

/** The torn end of the floor of tile n (0 to 5) on a side (as in CityLayout: west, east, north, south) of a storey. */
inline void TornEdge(const Frame& tower, int which, int side, int n, int storey, PlacedList& out)
{
	TornParts::Floor(TornParts::EdgeOf(tower, side, n, storey), TornParts::Tile, TornParts::SeedOf(which, side, n, storey), out);
}

/** What hangs into the opening of a tile whose outer wall is gone, from the slab above it, and what lies on its floor if it
 *  still has one. Behind the line of the wall nothing hangs lower than 210 cm above the floor, and outside at least two
 *  thirds of the opening stay free. */
inline void TornOpening(const Frame& tower, int which, int side, int n, int storey, bool floorBelow, PlacedList& out)
{
	using namespace TornParts;
	const unsigned seed = SeedOf(which, side, n, storey) + 40000u;
	const Frame above = EdgeOf(tower, side, n, storey + 1), floor = EdgeOf(tower, side, n, storey);
	double open = 4.3;
	const double luck = Luck(seed, 1u);
	if (luck < 0.62)
		Hang(FromFloor, above, Tile, seed, open, out);
	if (luck > 0.38)
		Hang(FromCeiling, above, Tile, seed + 7u, open, out);
	if (Luck(seed, 2u) < 0.42)
		Put(out, "Street/TornCeiling", above, seed, 3u);
	if (!floorBelow)
		return;

	const auto across = [&](unsigned question, double far) { return (Luck(seed, question) * 2.0 - 1.0) * far; };
	const double turn = across(10u, 3.1);
	if (Luck(seed, 11u) < 0.60)
		Put(out, "Street/TornPapers", On(floor, {across(12u, 45), -108.0, 0.2}, Luck(seed, 13u) < 0.5 ? 0.0 : 3.14159), seed, 14u);
	if (Luck(seed, 15u) < 0.34)
		Put(out, "Street/TornBinders", On(floor, {across(16u, 120), -92.0, 0.2}, turn), seed, 17u);
	// Over the brink, where nobody can walk: one thing at most.
	const double brink = Luck(seed, 20u);
	if (brink < 0.20)
		Put(out, "Props/OfficeChair", On(floor, {across(21u, 130), 12.0, 27.0}, turn, 1.52), seed, 22u);
	else if (brink < 0.34)
		Put(out, "Props/OfficeDesk", On(floor, {across(21u, 90), 22.0, 6.0}, across(23u, 0.35), -0.42), seed, 22u);
	else if (brink < 0.52)
		Put(out, "Street/TornMonitor", On(floor, {across(21u, 140), 0, 0}), seed, 22u);
	else if (brink < 0.66)
		Put(out, "Street/TornRadiator", On(floor, {across(21u, 130), 0, 0}), seed, 22u);
	else if (brink < 0.76)
		Put(out, "Props/FilingCabinet", On(floor, {across(21u, 120), 10.0, 26.0}, across(23u, 0.4), -1.45), seed, 22u);
}

/** Broken floor along any edge, such as a hole or the end of the fallen tower, with bars, cables and pieces of slab on it.
 *  `edge` as the frames above, its origin in the middle of the length. */
inline void TornHang(const Frame& edge, double length, unsigned seed, PlacedList& out)
{
	double open = 1.1 * length / 100.0;
	TornParts::Floor(edge, length, seed, out);
	TornParts::Hang(TornParts::FromFloor, edge, length, seed + 3u, open, out);
}

/** The end of a column of 50 x 50 that broke off about 80 cm above a floor, or hangs from a ceiling: `at` is the middle of its
 *  clean end, z up. */
inline void TornColumnEnd(const Frame& at, bool hanging, unsigned seed, PlacedList& out)
{
	Frame f = TornParts::On(at, {0, 0, 0}, std::floor(TornParts::Luck(seed, 1u) * 4.0) * 1.5707963);
	if (hanging)
		f.Y = f.Y * -1.0, f.Z = f.Z * -1.0;
	TornParts::Put(out, "Street/TornColumn", f, seed, 2u);
}
}
