// Pavements of the streets as one sees them: concrete flags, granite kerb stones, round corners and the basins that the rain
// runs into. Models that are only looked at, over the boxes of BuildPavements, which stay what people walk on.
//
//     LayPavements(Plan, Outdoor);
//
// Everything follows from the ground plan, so a street that moves takes its pavement along. What lies where depends on the place
// alone: nothing moves when something elsewhere changes, and the city's own dice are not touched.
#pragma once

#include "Placed.h"
#include "StreetPlan.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace PeakCore
{
struct GroundDress
{
	// The sizes that the models have, cm
	static constexpr double Flag = 125.0, Stone = 180.6, FlagTop = 1.2;
	static constexpr double Slice = Pi / 8.0; // of a round corner
	static constexpr double FirstBasin = 420.0, NextBasin = 1310.0; // where BuildPavements puts the drains

	/** Luck that belongs to a place. */
	class Dice
	{
	public:
		Dice(const Vec3& at, uint64_t salt)
			: State(Mix(Mix(static_cast<uint64_t>(std::llround(at.x * 2.0)) * 0x9E3779B97F4A7C15ull + salt) ^ static_cast<uint64_t>(std::llround(at.y * 2.0)) * 0xC2B2AE3D27D4EB4Full))
		{
		}
		double Next()
		{
			State += 0x9E3779B97F4A7C15ull;
			return static_cast<double>(Mix(State) >> 11) / 9007199254740992.0;
		}
		double Range(double low, double high) { return low + (high - low) * Next(); }
		template <size_t N>
		const char* One(const char* const (&of)[N]) { return of[std::min(static_cast<size_t>(Next() * N), N - 1)]; }

	private:
		static uint64_t Mix(uint64_t v)
		{
			v = (v ^ (v >> 30)) * 0xBF58476D1CE4E5B9ull;
			v = (v ^ (v >> 27)) * 0x94D049BB133111EBull;
			return v ^ (v >> 31);
		}
		uint64_t State;
	};

	/** 0 to 1, changing slowly from place to place: what was laid in one year looks alike. */
	static double Slowly(const Vec3& at, double size, uint64_t salt)
	{
		const double u = std::floor(at.x / size), v = std::floor(at.y / size), s = at.x / size - u, t = at.y / size - v;
		const auto knot = [&](double a, double b) { return Dice({(u + a) * 17.0, (v + b) * 17.0, 0}, salt).Next(); };
		const double fs = s * s * (3.0 - 2.0 * s), ft = t * t * (3.0 - 2.0 * t);
		const double low = knot(0, 0) + (knot(1, 0) - knot(0, 0)) * fs, high = knot(0, 1) + (knot(1, 1) - knot(0, 1)) * fs;
		return low + (high - low) * ft;
	}

	static Vec3 Grey(double light, double warm) { return {light * (1.0 + warm), light, light * (1.0 - warm)}; }

	/** A frame that stands upright at this place of another, turned about its z axis. */
	static Frame On(const Frame& f, const Vec3& at, double turn = 0.0)
	{
		const double c = std::cos(turn), s = std::sin(turn);
		return {f.ToWorld(at), f.X * c + f.Y * s, f.Y * c - f.X * s, f.Z};
	}

	/** A straight piece of pavement with its kerb. The frame stands on its top at the foot of the wall: x along it, y to the street. */
	struct Walk
	{
		Frame Wall;
		double From = 0.0, To = 0.0, Depth = 0.0;
		double Basins = 0.0; // where the last one may be. They begin at the corner of the block, not at From
	};

	/** The spot around which the kerb turns at a corner of a block, as in BuildPavements. */
	static Vec3 Pivot(const StreetPlan& plan, const StreetPlan::CityBlock& block, int corner)
	{
		const int before = block.Before(corner);
		const Vec3 a = Outwards(block.Along(before)), b = Outwards(block.Along(corner));
		const double da = WalkOf(plan, block, before) - StreetPlan::Bend, db = WalkOf(plan, block, corner) - StreetPlan::Bend, whole = a.x * b.y - a.y * b.x;
		const Vec3& at = block.At(corner);
		return {at.x + (da * b.y - db * a.y) / whole, at.y + (a.x * db - b.x * da) / whole, StreetPlan::Pavement};
	}
	static double WalkOf(const StreetPlan& plan, const StreetPlan::CityBlock& block, int side)
	{
		const int street = block.StreetOf(side);
		return street < 0 ? 0.0 : plan.Streets[static_cast<size_t>(street)].Walk;
	}

	/** Rows of flags, as many as fit the depth, about as long as they are wide. They lie as far as `near` says yes. */
	template <class Near>
	static void LayFlags(const StreetPlan& plan, const Walk& walk, const Near& near, PlacedList& out)
	{
		static constexpr const char* Whole[] = {"Street/FlagA", "Street/FlagB", "Street/FlagC", "Street/FlagD", "Street/FlagE", "Street/FlagF"};
		static constexpr const char* Cracked[] = {"Street/FlagCrackedA", "Street/FlagCrackedB", "Street/FlagCrackedC"};
		const int deep = std::max(static_cast<int>(std::lround(walk.Depth / Flag)), 1);
		const double sy = walk.Depth / deep;
		const int along = std::max(static_cast<int>(std::lround((walk.To - walk.From) / sy)), 1);
		const double sx = (walk.To - walk.From) / along;
		for (int i = 0; i < along; ++i)
		{
			for (int k = 0; k < deep; ++k)
			{
				Frame at = On(walk.Wall, {walk.From + (i + 0.5) * sx, (k + 0.5) * sy, 0});
				if (!near(at.Origin))
				{
					continue;
				}
				Dice dice(at.Origin, 1);
				const int turn = static_cast<int>(dice.Next() * 4.0) & 3;
				at = On(at, {0, 0, 0}, turn * Pi * 0.5);
				const bool hit = plan.InWreckage(at.Origin), shaken = hit || plan.InWreckage(at.Origin, 500.0);
				const double lean = (hit ? 0.04 : 0.0139) * dice.Next() * dice.Next(), where = dice.Range(0.0, 2.0 * Pi); // up to 0.8 degrees, mostly less
				at.Z = Normalized(at.Z + at.X * (lean * std::cos(where)) + at.Y * (lean * std::sin(where)), {0, 0, 1});
				at.X = Normalized(at.X - at.Z * Dot(at.X, at.Z), at.X);
				at.Y = Cross(at.Z, at.X);
				const double broken = 0.04 + 0.12 * Slowly(at.Origin, 900.0, 2) + (hit ? 0.6 : shaken ? 0.2 : 0.0), luck = dice.Next();
				const double light = 0.80 + 0.20 * Slowly(at.Origin, 520.0, 3) + dice.Range(-0.05, 0.10);
				const char* model = luck < broken ? dice.One(Cracked) : luck > 0.965 ? "Street/FlagPatched" : dice.One(Whole);
				const Vec3 scale = turn % 2 == 0 ? Vec3{sx / Flag, sy / Flag, 1} : Vec3{sy / Flag, sx / Flag, 1};
				out.push_back({model, at, scale, Grey(light, dice.Range(-0.012, 0.022)), dice.Next()});
			}
		}
	}

	template <class Near>
	static void LayKerb(const StreetPlan& plan, const Walk& walk, const Near& near, PlacedList& out)
	{
		static constexpr const char* Stones[] = {"Street/KerbA", "Street/KerbB", "Street/KerbC", "Street/KerbD"};
		const auto set = [&](double s, const char* model, double scale)
		{
			const Frame at = On(walk.Wall, {s, walk.Depth, 0});
			if (near(at.Origin))
			{
				Dice dice(at.Origin, 11);
				out.push_back({model, On(at, {0, dice.Range(-0.35, 0.35), dice.Range(-0.25, 0.1)}, dice.Range(-0.0016, 0.0016)), {scale, 1, 1},
					Grey(0.84 + 0.16 * Slowly(at.Origin, 700.0, 12) + dice.Range(-0.05, 0.09), dice.Range(-0.015, 0.02)), dice.Next()});
			}
		};
		const auto stones = [&](double from, double to)
		{
			const int count = std::max(static_cast<int>(std::lround((to - from) / Stone)), 1);
			const double step = (to - from) / count;
			for (int i = 0; i < count; ++i)
			{
				const double s = from + (i + 0.5) * step;
				set(s, Dice(walk.Wall.ToWorld({s, 0, 0}), 13).One(Stones), step / Stone);
			}
		};
		double from = walk.From;
		for (double s = FirstBasin; s < walk.Basins; s += NextBasin)
		{
			const Vec3 at = walk.Wall.ToWorld({s, walk.Depth, 0});
			if (s - Stone < from || s + Stone > walk.To || plan.InWreckage(at) || plan.InTower(at, 0.0))
			{
				continue;
			}
			stones(from, s - Stone * 0.5);
			set(s, "Street/CatchBasin", 1.0);
			from = s + Stone * 0.5;
		}
		stones(from, walk.To);
	}

	/** Where a narrow pavement meets a wide one, neither reaches the corner of the house. One stone fills what is left between the
	 *  corner at `end` and the spot around which the kerb turns. It lies a little lower, under the edges of the others. */
	template <class Near>
	static void FillNook(const Frame& wall, const Vec3& pivot, double end, bool bends, const Near& near, PlacedList& out)
	{
		const double x = pivot.x - end, in = end > 0.0 ? -x : x;
		if (bends && in > 1.0 && pivot.y > 1.0 && near(wall.ToWorld(pivot)))
		{
			const Vec3 size{in + 8.0, pivot.y + 8.0, 0};
			out.push_back({"Street/FlagA", On(wall, {end + x * 0.5, pivot.y * 0.5, -0.9}), {size.x / Flag, size.y / Flag, 1}, Grey(0.86, 0.005), 0.5});
		}
	}

	/** The round end where two pavements meet: one piece for a right angle, slices for any other. `first` is the way out to the
	 *  street of the pavement before, `turn` how far it is from there to the next one. */
	static void LayCorner(const Vec3& pivot, const Vec3& first, double turn, PlacedList& out)
	{
		static constexpr const char* Slices[] = {"Street/PavementWedgeA", "Street/PavementWedgeB", "Street/PavementWedgeC"};
		Dice dice(pivot, 21);
		const Vec3 up{0, 0, 1};
		const Frame start{pivot, Cross(first, up), first, up}; // y out to the street, as with a kerb
		if (std::fabs(turn - Pi * 0.5) < 0.02)
		{
			const double light = dice.Range(0.84, 0.98);
			out.push_back({"Street/PavementCorner", start, {1, 1, 1}, Grey(light, 0.005), dice.Next()});
			return;
		}
		const int parts = std::max(static_cast<int>(std::lround(turn / Slice)), 1), shift = static_cast<int>(dice.Next() * 3.0);
		const double step = turn / parts, wide = std::tan(step * 0.5) / std::tan(Slice * 0.5);
		for (int n = 0; n < parts; ++n)
		{
			out.push_back({Slices[static_cast<size_t>((n + shift) % 3)], On(start, {0, 0, 0}, -(n + 0.5) * step), {wide, 1, 1}, Grey(dice.Range(0.82, 1.0), dice.Range(-0.01, 0.02)), dice.Next()});
		}
	}
};

/** All pavements up to this far from the player's world, with their kerbs and corners. */
inline void LayPavements(const StreetPlan& plan, PlacedList& out, double reach = 4000.0)
{
	constexpr double Apart = 0.4; // where two pavements overlap at a corner one lies over the other, as their boxes do
	const auto near = [&](const Vec3& at) { return Inside(plan.Play, at, reach) && !plan.InTower(at, -60.0); };
	for (const StreetPlan::CityBlock& block : plan.Blocks)
	{
		for (int side = 0; side < block.Sides(); ++side)
		{
			if (block.StreetOf(side) < 0)
			{
				continue;
			}
			const bool bendsLeft = block.StreetOf(block.Before(side)) >= 0, bendsRight = block.StreetOf(block.After(side)) >= 0;
			GroundDress::Walk walk;
			walk.Wall = block.Axes(side);
			walk.Depth = GroundDress::WalkOf(plan, block, side);
			walk.From = bendsLeft ? walk.Wall.ToLocal(GroundDress::Pivot(plan, block, side)).x : 0.0;
			walk.To = bendsRight ? walk.Wall.ToLocal(GroundDress::Pivot(plan, block, block.After(side))).x : block.LengthOf(side);
			walk.Basins = block.LengthOf(side) - 400.0;
			const Vec3 first = Outwards(block.Along(block.Before(side)));
			const double turn = std::acos(Clamp(Dot(first, walk.Wall.Y), -1.0, 1.0));
			walk.Wall.Origin.z -= Apart * (side + 1 == block.Sides() ? 2 : side % 2);
			GroundDress::LayFlags(plan, walk, near, out);
			GroundDress::LayKerb(plan, walk, near, out);
			for (const bool atEnd : {false, true})
			{
				GroundDress::FillNook(walk.Wall, walk.Wall.ToLocal(GroundDress::Pivot(plan, block, atEnd ? block.After(side) : side)), atEnd ? block.LengthOf(side) : 0.0, atEnd ? bendsRight : bendsLeft, near, out);
			}
			if (bendsLeft && near(GroundDress::Pivot(plan, block, side)))
			{
				GroundDress::LayCorner(GroundDress::Pivot(plan, block, side) - Vec3{0, 0, Apart * 0.5}, first, turn, out);
			}
		}
	}
}
}
