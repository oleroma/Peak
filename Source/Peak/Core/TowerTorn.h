// What is left of a storey of the towers whose outer wall is gone: the torn edge of its floor, what hangs from its ceiling and
// what lies at the brink. Only for the eye: where one stands and what stops a bullet is decided by the boxes of CityLayout.h.
// The models come from Tools/assets/street/build_towers_torn.py and towers_torn_hang.py.
#pragma once

#include "TowerWalls.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <iterator>

namespace PeakCore
{
namespace TornParts
{
constexpr double Storey = 360.0;

/** A number from 0 to 1, always the same for the same seed and question. */
inline double Luck(unsigned seed, unsigned question)
{
	unsigned h = seed * 2654435761u ^ (question + 1u) * 2246822519u;
	h = (h ^ (h >> 15)) * 3266489917u;
	h = (h ^ (h >> 13)) * 668265263u;
	return (h ^ (h >> 16)) / 4294967296.0;
}

inline unsigned SeedOf(double seed, unsigned what) { return static_cast<unsigned>(seed * 4000000.0) * 13u + what * 7919u + 17u; }

/** A place in another frame, turned about its z axis by an angle and then tipped about its own x axis, both in radians. */
inline Frame On(const Frame& f, const Vec3& at, double turn = 0.0, double tip = 0.0)
{
	const double c = Exact::Cos(turn), s = Exact::Sin(turn), ct = Exact::Cos(tip), st = Exact::Sin(tip);
	const Vec3 aside = f.Y * c - f.X * s;
	Frame g;
	g.Origin = f.ToWorld(at);
	g.X = f.X * c + f.Y * s;
	g.Y = aside * ct + f.Z * st;
	g.Z = f.Z * ct - aside * st;
	return g;
}

/** How things hang at an edge of a tower that leans: along it as before, but straight down. */
inline Frame Plumb(const Frame& edge)
{
	const Vec3 up{0, 0, 1}, z = up - edge.X * Dot(up, edge.X);
	if (Length(z) < 0.3)
	{
		return edge;
	}
	const Vec3 down = Normalized(z);
	return {edge.Origin, edge.X, Cross(down, edge.X), down};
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

/** Broken floor along an edge of any length. The pieces come 400, 200 and 100 cm long and are stretched a little to fit. They reach
 *  up to 90 cm out over the edge, times `far`. */
inline void Floor(const Frame& edge, double length, unsigned seed, PlacedList& out, double far = 1.0)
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
		Put(out, model, On(edge, {-length * 0.5 + (done + size * 0.5) * 100.0 * stretch, 0, 0}), seed, k * 5u + 2u, {stretch, far, 1});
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

/** Broken floor along any edge, such as a hole or the end of the fallen tower, with bars, cables and pieces of slab on it.
 *  `edge` as the frames above, its origin in the middle of the length. */
inline void TornHang(const Frame& edge, double length, unsigned seed, PlacedList& out)
{
	double open = 1.1 * length / 100.0;
	TornParts::Floor(edge, length, seed, out);
	TornParts::Hang(TornParts::FromFloor, TornParts::Plumb(edge), length, seed + 3u, open, out);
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

/** A tile whose outer wall is gone, of any of the three towers: the torn end of its floor with what hangs from it, what hangs from the
 *  storey above, and what lies at the brink. Behind the line of the wall nothing hangs lower than 210 above the floor, and in an
 *  upright tower at least two thirds of the opening stay free. */
inline void TornTile(const WallTile& tile, PlacedList& out)
{
	using namespace TornParts;
	const unsigned seed = SeedOf(tile.Seed, 1u);
	const Frame floor = On(tile.At, {WallPlan::Tile * 0.5, 0, 0}), above = On(floor, {0, 0, Storey});
	TornHang(floor, WallPlan::Tile, seed, out);
	double open = 3.0;
	Hang(FromCeiling, Plumb(above), WallPlan::Tile, seed + 7u, open, out);
	if (Luck(seed, 2u) < 0.42)
		Put(out, "Street/TornCeiling", above, seed, 3u);
	const auto across = [&](unsigned question, double far) { return (Luck(seed, question) * 2.0 - 1.0) * far; };
	const double turn = across(10u, 3.1), brink = Luck(seed, 20u);
	if (floor.Z.z < 0.97)
		return; // too steep: all that was loose slid away
	if (Luck(seed, 11u) < 0.60)
		Put(out, "Street/TornPapers", On(floor, {across(12u, 45), -108.0, 0.2}, Luck(seed, 13u) < 0.5 ? 0.0 : 3.14159), seed, 14u);
	if (Luck(seed, 15u) < 0.34)
		Put(out, "Street/TornBinders", On(floor, {across(16u, 120), -92.0, 0.2}, turn), seed, 17u);
	// Over the brink, where nobody can walk: one thing at most.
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

/** The columns at the corners of a bay whose storey is gone, above or below it. Bays beside each other share theirs. */
template <class Column>
inline void TornColumns(const DeckTile& bay, const Column& column)
{
	const auto place = [&](int n) { return bay.Edge[static_cast<std::size_t>(n)] ? 366.0 : 400.0; };
	column(Vec3{-place(2), -place(3), 0}, 0u);
	if (bay.Edge[0])
		column(Vec3{place(0), -place(3), 0}, 1u);
	if (bay.Edge[1])
		column(Vec3{-place(2), place(1), 0}, 2u);
	if (bay.Edge[0] && bay.Edge[1])
		column(Vec3{place(0), place(1), 0}, 3u);
}

/** The floor of a bay from below, where the storey under it is gone: coffers, the ends of burst columns, pipes, ducts and cables that
 *  still hang there. `bay` as for a roof: its middle on top of the floor, and the sides on which that floor ends. Where people
 *  pass close below, `low` keeps the ribs shallow. */
inline void TornBelow(const DeckTile& bay, PlacedList& out, bool low = false)
{
	using namespace TornParts;
	const double ribs = low ? -31.0 : -61.0; // how deep the coffers are
	const unsigned seed = SeedOf(bay.Seed, 2u);
	const double quarter = std::floor(Luck(seed, 1u) * 4.0) * 1.5707963;
	const char* floor = Luck(seed, 2u) < 0.5 && !low ? "Street/CedarFloorBelowBroken" : "Street/CedarFloorBelow";
	Put(out, floor, On(bay.At, {0, 0, low ? -19.6 : 0.0}, quarter), seed, 3u, {1, 1, low ? 0.2 : 1.0});
	TornColumns(bay, [&](const Vec3& at, unsigned n) { TornColumnEnd(On(bay.At, at + Vec3{0, 0, ribs}), true, seed + n, out); });
	static constexpr const char* Hanging[] = {"Street/TornDuct", "Street/TornTray", "Street/TornPipe", "Street/TornCables", "Street/TornCeiling", "Street/TornBars", "Street/TornPipe", "Street/TornCables"};
	for (unsigned k = 0; k < 4u; ++k)
	{
		const Vec3 at{(k % 2u ? 1.0 : -1.0) * (60.0 + 240.0 * Luck(seed, 20u + k)), (k / 2u ? 1.0 : -1.0) * (60.0 + 240.0 * Luck(seed, 30u + k)), ribs + 25.0};
		const Frame place = On(bay.At, at, Luck(seed, 40u + k) * 6.283);
		const int kind = static_cast<int>(Luck(seed, 50u + k) * 7.999);
		Put(out, Hanging[kind], kind == 4 ? place : Plumb(place), seed, 60u + k * 3u);
	}
}

/** A piece of floor that broke loose and is walked on: plates that cracked apart and hang together by their bars. `at` lies on its
 *  surface in the middle of one end, x along it. `half` to both sides. `was`: what people walked on where it fell from. */
enum class Trodden { Carpet, Boards, Other };
inline void TornWalk(const Frame& at, double length, double half, unsigned seed, Trodden was, PlacedList& out)
{
	using namespace TornParts;
	// Offices leave some carpet behind, flats some boards.
	static constexpr const char* Carpeted[] = {"Street/TornWalkA", "Street/TornWalkB", "Street/TornWalkC", "Street/TornWalkD", "Street/TornWalkE"};
	static constexpr const char* Boarded[] = {"Street/TornWalkF", "Street/TornWalkG", "Street/TornWalkC"};
	static constexpr const char* Bare[] = {"Street/TornWalkA", "Street/TornWalkC", "Street/TornWalkE"};
	const char* const* plates = was == Trodden::Carpet ? Carpeted : was == Trodden::Boards ? Boarded : Bare;
	const int kinds = was == Trodden::Carpet ? 5 : 3;
	constexpr double Long = 219.25, Half = 170.0;
	const int count = std::max(1, static_cast<int>(std::lround(length / Long)));
	const double each = length / count;
	int last = -1;
	for (int n = 0; n < count; ++n)
	{
		const unsigned question = 10u + static_cast<unsigned>(n) * 7u;
		int kind = std::min(kinds - 1, static_cast<int>(Luck(seed, question) * kinds));
		if (kind == last)
		{
			kind = (kind + 1 + static_cast<int>(Luck(seed, question + 1u) * (kinds - 1.001))) % kinds;
		}
		last = kind;
		// It sagged a little where it cracked. Turned round, a plate fits just as well.
		const double sink = (n == 0 || n == count - 1 ? 0.0 : -1.2 * Luck(seed, question + 2u));
		Frame place = On(at, {(n + 0.5) * each, 0, sink}, Luck(seed, question + 3u) < 0.5 ? 0.0 : 3.14159265);
		place = On(place, {0, 0, 0}, 0.0, (Luck(seed, question + 4u) - 0.5) * 0.008);
		Put(out, plates[kind], place, seed, question + 5u, {each / Long, half / Half, 1});
	}
}

/** Crushed concrete where such a piece ran out on a floor. `at` on that floor, x up the slab. */
inline void TornFoot(const Frame& at, double half, unsigned seed, PlacedList& out)
{
	TornParts::Put(out, "Street/TornWalkFoot", TornParts::On(at, {0, 0, 0}), seed, 80u, {1, half / 170.0, 1});
}

/** How far down each hanging piece reaches from where it hangs, cm. 0 for everything else. */
inline double HangsDown(const char* model)
{
	struct Reach { const char* Model; double Far; };
	static constexpr Reach Pieces[] = {
		{"Street/TornSlabHang110", 182}, {"Street/TornSlabHang180", 182}, {"Street/TornSlabHang280", 209}, {"Street/TornBars", 132}, {"Street/TornCables", 202},
		{"Street/TornInsulation", 163}, {"Street/TornDuct", 158}, {"Street/TornTray", 160}, {"Street/TornPipe", 135}, {"Street/TornFrame", 220}, {"Street/TornCurtain", 186},
		{"Street/TornBlind", 201}, {"Street/TornCeiling", 147}, {"Street/TornMonitor", 122}, {"Street/TornRadiator", 134}, {"Street/CedarFrameHung", 348}, {"Street/TornEdge400B", 75}, {"Street/TornEdge200B", 77}};
	for (const Reach& piece : Pieces)
	{
		if (std::strcmp(piece.Model, model) == 0)
		{
			return piece.Far;
		}
	}
	return 0.0;
}
}
