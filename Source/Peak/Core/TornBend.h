// Floors and walls of reinforced concrete that bent before they broke. The bars inside don't let them part cleanly: a slab opens in
// crooked cracks, and where it tore, both sides are ragged and still tied together. The models come from
// Tools/assets/street/build_towers_bend.py, the lists of plates from TiltLayout.h.
#pragma once

#include "TowerTorn.h"

#include <array>

namespace PeakCore
{
namespace TornBend
{
struct Model { const char* Name; double Long; };

/** Lays models end to end along a line, stretched a little to fit. `put(model, middle, stretch, n)`: the middle from 0 to 1. */
template <std::size_t Count, class Lay>
inline void Row(const std::array<Model, Count>& kinds, double length, unsigned seed, const Lay& put)
{
	double least = 1e9;
	for (const Model& m : kinds)
	{
		least = std::min(least, m.Long);
	}
	std::vector<std::size_t> row;
	double sum = 0.0;
	std::size_t last = Count;
	for (unsigned n = 0; sum < length - least * 0.5 || row.empty(); ++n)
	{
		std::size_t kind = std::min(Count - 1, static_cast<std::size_t>(TornParts::Luck(seed, 200u + n) * static_cast<double>(Count)));
		for (std::size_t k = 0; k < Count && (kind == last || kinds[kind].Long > (length - sum) * 1.35); ++k)
		{
			kind = (kind + 1) % Count;
		}
		if (kinds[kind].Long > (length - sum) * 1.35) // only the shortest one still fits
		{
			for (std::size_t k = 0; k < Count; ++k)
			{
				kind = kinds[k].Long < kinds[kind].Long ? k : kind;
			}
		}
		row.push_back(kind);
		sum += kinds[kind].Long;
		last = kind;
	}
	double at = 0.0;
	for (std::size_t n = 0; n < row.size(); ++n)
	{
		const Model& m = kinds[row[n]];
		put(m.Name, (at + m.Long * 0.5) / sum, length / sum, static_cast<unsigned>(n));
		at += m.Long;
	}
}

inline constexpr std::array<Model, 3> Cracks{{{"Street/BendCrack100A", 100}, {"Street/BendCrack100B", 100}, {"Street/BendCrack50", 50}}};
inline constexpr std::array<Model, 2> Ties{{{"Street/BendTieA", 100}, {"Street/BendTieB", 100}}};
inline constexpr std::array<Model, 3> Edges{{{"Street/TornEdge200A", 200}, {"Street/TornEdge100A", 100}, {"Street/TornEdge400A", 400}}}; // those without carpet
inline constexpr std::array<Model, 3> Walls{{{"Street/WallBreak100A", 100}, {"Street/WallBreak100B", 100}, {"Street/WallBreak50", 50}}};

/** x along the line, y as near to `across` as can be, z the third. `from` and `to` in the order that keeps z on the side of `up`. */
inline Frame Along(const Vec3& from, const Vec3& to, const Vec3& across, const Vec3& up)
{
	Frame f;
	f.X = Normalized(to - from);
	f.Y = Normalized(across - f.X * Dot(across, f.X));
	f.Z = Cross(f.X, f.Y);
	if (Dot(f.Z, up) < 0.0)
	{
		f.X = f.X * -1.0;
		f.Z = f.Z * -1.0;
	}
	f.Origin = (from + to) * 0.5;
	return f;
}

/** The ragged end of a slab. `edge`: in the middle of its clean end on top, y out of it, z up. */
inline void Ragged(const Frame& edge, double length, double thick, double far, unsigned seed, PlacedList& out)
{
	Row(Edges, length, seed, [&](const char* model, double at, double stretch, unsigned n)
	{
		TornParts::Put(out, model, TornParts::On(edge, {(at - 0.5) * length, 0, 0}), seed, 10u + n * 5u, {stretch, far, thick / 25.0});
	});
}

/** The broken end of a wall. `edge`: in the middle of its clean end on one face, y out of it, z out of that face. */
inline void RaggedWall(const Frame& edge, double length, double thick, unsigned seed, PlacedList& out)
{
	Row(Walls, length, seed, [&](const char* model, double at, double stretch, unsigned n)
	{
		const double far = 0.7 + 0.6 * TornParts::Luck(seed, 300u + n);
		TornParts::Put(out, model, TornParts::On(edge, {(at - 0.5) * length, 0, 0}), seed, 10u + n * 5u, {stretch, far, thick / 11.0});
	});
}
}

/** Where two plates of a floor meet that bent. On top of the slab, `from` and `to` along the crack, `across` from one plate to the other.
 *  `step`: how much higher the far one lies. Where it isn't torn nothing is higher than 7 cm, because people walk there. */
inline void BendJoint(const Vec3& from, const Vec3& to, const Vec3& up, const Vec3& across, double gap, double step, bool torn, unsigned seed, PlacedList& out)
{
	using namespace TornBend;
	const double length = Length(to - from);
	if (length < 12.0)
	{
		return;
	}
	const Frame f = Along(from, to, across, up);
	const bool towards = Dot(f.Y, across) > 0.0;
	const double rise = towards ? step : -step;
	if (!torn)
	{
		// Not every seam of the plates cracked: it did where the floor bent most, and some stretches of it more than others.
		const auto wave = [](const Vec3& p, double size) { return Exact::Sin(p.x * 6.283 / size + 1.3) * Exact::Sin(p.y * 6.283 / (size * 1.27) + 0.6 + p.z * 0.01); };
		const double hurt = (std::min(gap, 8.0) + std::fabs(step)) * (0.75 + 0.55 * wave(f.Origin, 430.0) + 0.5 * (TornParts::Luck(seed, 6u) - 0.5));
		if (hurt < 2.2)
		{
			return;
		}
		// The lips lie between the heights of both plates, and lean from one to the other.
		const double wide = Clamp(std::max(gap / 16.0, 0.38 + 0.07 * hurt), 0.45, 1.6), lean = Clamp(Exact::Atan2(rise, std::max(gap, 14.0) + 16.0), -0.12, 0.12);
		Row(Cracks, length, seed, [&](const char* model, double at, double stretch, unsigned n)
		{
			// Turned round it is another crack.
			const bool turned = TornParts::Luck(seed, 400u + n) < 0.5;
			const Frame place = TornParts::On(f, {(at - 0.5) * length, 0, rise * 0.5}, 0.0, lean);
			TornParts::Put(out, model, turned ? TornParts::On(place, {0, 0, 0}, Pi) : place, seed, 10u + n * 5u, {stretch, wide, 1});
		});
		if (TornParts::Luck(seed, 1u) < 0.22 && length > 70.0)
		{
			TornParts::Put(out, "Street/BendCrush100", TornParts::On(f, {(TornParts::Luck(seed, 2u) - 0.5) * (length - 70.0), 0, std::max(rise, 0.0)}), seed, 3u, {0.75, 0.9, 0.7});
		}
		return;
	}
	// Torn open: both ends are ragged, what one side lacks the other one has, and the bars go over from here to there.
	const double far = Clamp(gap / 130.0, 0.22, 0.95);
	const Frame near{f.Origin - f.Y * (gap * 0.5), f.X, f.Y, f.Z}, beyond{f.Origin + f.Y * (gap * 0.5) + f.Z * rise, f.X * -1.0, f.Y * -1.0, f.Z};
	Ragged(near, length, 25.0, far, seed + 1u, out);
	Ragged(beyond, length, 25.0, far * (0.75 + 0.3 * TornParts::Luck(seed, 4u)), seed + 2u, out);
	const double reach = Exact::Hypot(gap, rise);
	if (reach > 8.0 && reach < 120.0)
	{
		const Frame tie = TornParts::On(f, {0, 0, rise * 0.5}, 0.0, Exact::Atan2(rise, gap));
		Row(Ties, length, seed + 3u, [&](const char* model, double at, double stretch, unsigned n)
		{
			const double high = TornParts::Luck(seed, 500u + n) * 0.3 + 0.85;
			TornParts::Put(out, model, TornParts::On(tie, {(at - 0.5) * length, 0, 0}), seed + 3u, 10u + n * 5u, {stretch, std::max(reach, 30.0) / 60.0, high});
		});
	}
}

/** The free end of a slab, on top of it, or of a wall, on its face. `out_`: where it goes on into the open. `face`: up, or out of the wall. */
inline void BendRim(const Vec3& from, const Vec3& to, const Vec3& out_, const Vec3& face, double thick, bool wall, unsigned seed, PlacedList& out)
{
	using namespace TornBend;
	const double length = Length(to - from);
	if (length < 12.0)
	{
		return;
	}
	const Frame f = Along(from, to, out_, face);
	if (wall)
	{
		RaggedWall(f, length, thick, seed, out);
	}
	else
	{
		Ragged(f, length, thick, 0.45 + 0.4 * TornParts::Luck(seed, 5u), seed, out);
	}
}

/** All cracks and all free ends of a storey. */
template <class Joints, class Rims>
inline void DressBends(const Joints& joints, const Rims& rims, PlacedList& out)
{
	unsigned seed = 7100;
	for (const auto& j : joints)
	{
		BendJoint(j.From, j.To, j.Up, j.Across, j.Gap, j.Step, j.Torn, seed += 13u, out);
	}
	for (const auto& r : rims)
	{
		BendRim(r.From, r.To, r.Out, r.Face, r.Thick, r.Wall, seed += 13u, out);
	}
}
}
