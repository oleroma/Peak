// The way of a sound through doors, holes and stairwells: it is heard from the opening it comes out of.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

#include "Hearing.h"
#include "PeakMath.h"

namespace PeakCore
{
/** How a sound gets round the corners to the ear. All in cm. */
struct SoundWay
{
	bool Known = false;
	double Length = 0.0; // along the way, not through the walls
	double Bends = 0.0;  // quarter turns
	Vec3 Opening;        // the last place on the way that is in view of the ear
};

/** What is left after that many quarter turns. Every corner keeps some of the high tones, bare stairwells carry on. */
inline Muffle MuffleRound(double bends)
{
	Muffle m;
	m.Volume = std::max(std::pow(0.87, bends), 0.35);
	m.CutoffHz = std::max(9500.0 * std::pow(0.80, bends), 1100.0);
	return m;
}

/** Corridors and stairwells keep a sound together, so a detour costs less than the same distance in the open. */
inline double HeardLength(double direct, double along) { return direct + 0.6 * std::max(along - direct, 0.0); }

/**
 * What closed concrete leaves of a sound that has another way. A wall next to the ear leaves hardly anything, so that it
 * tells where the door is; a ceiling passes the thump of the boot on it. Rise in cm.
 */
inline double ThroughShare(double rise) { return Lerp(0.18, 0.45, Ramp(std::fabs(rise), 120.0, 300.0)); }

/** Loudness to compare two ways with: dull sounds carry less. Distance in cm along the way, with what the engine takes off for it. */
inline double Arrives(const Muffle& m, double distance, double falloff)
{
	return m.Volume * std::pow(10.0, -3.0 * std::min(distance / falloff, 1.0)) * std::pow(m.CutoffHz / Muffle::OpenHz, 0.35);
}

/**
 * The network on which people walk is also the one through which sound comes: every door, hole and stair is in it.
 * Node is anything with a Position and Links. One search from the ear, only when it has moved on, serves every sound.
 */
template <typename Node>
class SoundPaths
{
public:
	static constexpr double Reach = 6500.0;   // along the way. Beyond that nobody hears a step
	static constexpr double EarHeight = 150.0; // over the walking surface
	static constexpr double CellSize = 400.0;

	explicit SoundPaths(const std::vector<Node>& nodes) : Nodes(nodes)
	{
		for (size_t n = 0; n < nodes.size(); ++n)
		{
			const Vec3& p = nodes[n].Position;
			Low = n == 0 ? p : Vec3{std::min(Low.x, p.x), std::min(Low.y, p.y), std::min(Low.z, p.z)};
			High = n == 0 ? p : Vec3{std::max(High.x, p.x), std::max(High.y, p.y), std::max(High.z, p.z)};
		}
		Wide = static_cast<int>((High.x - Low.x) / CellSize) + 1;
		Deep = static_cast<int>((High.y - Low.y) / CellSize) + 1;
		Tall = static_cast<int>((High.z - Low.z) / CellSize) + 1;
		Cells.resize(static_cast<size_t>(Wide) * static_cast<size_t>(Deep) * static_cast<size_t>(Tall));
		for (size_t n = 0; n < nodes.size(); ++n)
		{
			const Vec3 at = nodes[n].Position - Low;
			Cells[CellAt(static_cast<int>(at.x / CellSize), static_cast<int>(at.y / CellSize), static_cast<int>(at.z / CellSize))].push_back(static_cast<int>(n));
		}
		Cost.assign(nodes.size(), Far);
		Previous.assign(nodes.size(), -1);
		InView.assign(nodes.size(), 0);
	}

	/** The nearest node to somebody's feet, or -1 with none within a few metres. */
	int Nearest(const Vec3& feet) const
	{
		const Vec3 at = feet - Low;
		const int x = Index(at.x), y = Index(at.y), z = Index(at.z);
		int best = -1;
		double gap = Squared(450.0);
		for (int i = std::max(x - 1, 0); i <= std::min(x + 1, Wide - 1); ++i)
		{
			for (int j = std::max(y - 1, 0); j <= std::min(y + 1, Deep - 1); ++j)
			{
				for (int k = std::max(z - 1, 0); k <= std::min(z + 1, Tall - 1); ++k)
				{
					for (const int n : Cells[CellAt(i, j, k)])
					{
						Vec3 d = Nodes[static_cast<size_t>(n)].Position - feet;
						d.z *= 3.0; // a node one storey up is not nearby
						if (Dot(d, d) < gap)
						{
							gap = Dot(d, d);
							best = n;
						}
					}
				}
			}
		}
		return best;
	}

	/** Where the listener stands. Cheap as long as the nearest node stays the same. */
	void Listen(const Vec3& feet)
	{
		if (Length(feet - Feet) > 60.0)
		{
			Feet = feet;
			std::fill(InView.begin(), InView.end(), static_cast<int8_t>(0)); // around the corner it looks different
			const int nearest = Nearest(feet);
			if (nearest != Start)
			{
				Start = nearest;
				Search();
			}
		}
	}

	/**
	 * The way from somebody's feet to the ear. Sees says whether the ear has a clear line to a point: 1 yes, -1 no, 0 when
	 * there is no time to look. It is asked for about four points of a new way, and not again for those it knows.
	 */
	template <typename Sight>
	SoundWay From(const Vec3& feet, Sight&& sees)
	{
		SoundWay way;
		const int source = Nearest(feet);
		if (Start < 0 || source < 0 || Cost[static_cast<size_t>(source)] >= Far)
		{
			return way;
		}
		Trail.clear();
		for (int n = source; n >= 0; n = Previous[static_cast<size_t>(n)])
		{
			Trail.push_back(n);
		}
		std::reverse(Trail.begin(), Trail.end());
		// What is in view ends somewhere along the way, so halving finds the place.
		size_t seen = 0, hidden = Trail.size();
		while (hidden - seen > 1)
		{
			const size_t middle = (seen + hidden) / 2;
			int8_t& known = InView[static_cast<size_t>(Trail[middle])];
			if (known == 0)
			{
				known = static_cast<int8_t>(sees(At(Trail[middle]) + Vec3{0, 0, EarHeight}));
			}
			(known > 0 ? seen : hidden) = middle;
		}
		// Not the last visible point but just past it: that is the edge of the door the sound bends round.
		const Vec3 last = At(Trail[seen]);
		// With the source at the same node as the ear there is no way to speak of, only a corner: it is heard where it is.
		way.Opening = (hidden < Trail.size() ? (last + At(Trail[hidden])) * 0.5 : Trail.size() > 1 ? (last + feet) * 0.5 : feet) + Vec3{0, 0, EarHeight};
		way.Length = Cost[static_cast<size_t>(source)] + PeakCore::Length(feet - At(source));
		way.Bends = Turns(0, Trail.size() - 1);
		way.Known = true;
		return way;
	}


private:
	static constexpr double Far = 1e30;
	static double Squared(double v) { return v * v; }
	static int Index(double v) { return static_cast<int>(std::floor(v / CellSize)); }
	size_t CellAt(int x, int y, int z) const
	{
		return (static_cast<size_t>(z) * static_cast<size_t>(Deep) + static_cast<size_t>(y)) * static_cast<size_t>(Wide) + static_cast<size_t>(x);
	}
	const Vec3& At(int node) const { return Nodes[static_cast<size_t>(node)].Position; }

	void Search()
	{
		for (const int node : Touched)
		{
			Cost[static_cast<size_t>(node)] = Far;
			Previous[static_cast<size_t>(node)] = -1;
		}
		Touched.clear();
		if (Start < 0)
		{
			return;
		}
		using Entry = std::pair<double, int>;
		std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
		Cost[static_cast<size_t>(Start)] = 0.0;
		Touched.push_back(Start);
		open.push({0.0, Start});
		while (!open.empty())
		{
			const Entry top = open.top();
			open.pop();
			if (top.first > Cost[static_cast<size_t>(top.second)])
			{
				continue;
			}
			for (const int next : Nodes[static_cast<size_t>(top.second)].Links)
			{
				const double cost = top.first + PeakCore::Length(At(next) - At(top.second));
				double& known = Cost[static_cast<size_t>(next)];
				if (cost < known && cost < Reach)
				{
					if (known >= Far)
					{
						Touched.push_back(next);
					}
					known = cost;
					Previous[static_cast<size_t>(next)] = top.second;
					open.push({cost, next});
				}
			}
		}
	}

	/** Quarter turns between two places of the trail. Zigzags of less than a metre and a half are the network's and no corners. */
	double Turns(size_t first, size_t last)
	{
		Corners.clear();
		Corners.push_back(first);
		Straighten(first, last);
		double sum = 0.0;
		for (size_t n = 1; n + 1 < Corners.size(); ++n)
		{
			const Vec3 in = Normalized(At(Trail[Corners[n]]) - At(Trail[Corners[n - 1]])), out = Normalized(At(Trail[Corners[n + 1]]) - At(Trail[Corners[n]]));
			sum += std::acos(Clamp(Dot(in, out), -1.0, 1.0)) / (0.5 * Pi);
		}
		return sum;
	}

	void Straighten(size_t first, size_t last)
	{
		const Vec3 a = At(Trail[first]), line = At(Trail[last]) - a;
		const double length = std::max(Dot(line, line), 1.0);
		double most = 150.0;
		size_t corner = 0;
		for (size_t n = first + 1; n < last; ++n)
		{
			const Vec3 d = At(Trail[n]) - a;
			const double off = PeakCore::Length(d - line * Clamp(Dot(d, line) / length, 0.0, 1.0));
			if (off > most)
			{
				most = off;
				corner = n;
			}
		}
		if (corner > 0)
		{
			Straighten(first, corner);
			Straighten(corner, last);
			return;
		}
		Corners.push_back(last);
	}

	const std::vector<Node>& Nodes;
	std::vector<std::vector<int>> Cells;
	Vec3 Low, High;
	int Wide = 1, Deep = 1, Tall = 1;
	std::vector<double> Cost;
	std::vector<int> Previous, Touched, Trail;
	std::vector<size_t> Corners;
	std::vector<int8_t> InView; // 1 seen, -1 hidden, 0 not looked at from here
	Vec3 Feet{1e9, 1e9, 1e9};
	int Start = -1;
};

/** What arrives of a sound that is out of view, and from where. */
struct HeardFrom
{
	Muffle Left;
	Vec3 At;             // where to play it: the direction of the opening, the distance of the whole way
	bool Around = false; // through doors and not through the wall
};

/** Takes the louder way: round the corners, or what the wall lets through. Falloff is the distance at which the sound is gone. */
inline HeardFrom HearBehind(const Vec3& ear, const Vec3& source, const Muffle& through, const SoundWay& way, double carry, double falloff)
{
	HeardFrom heard{through, source, false};
	if (!way.Known)
	{
		return heard;
	}
	const double direct = Length(source - ear), along = HeardLength(direct, way.Length);
	heard.Left.Volume *= Lerp(ThroughShare(source.z - ear.z), 1.0, Clamp(carry, 0.0, 1.0));
	Muffle round = MuffleRound(way.Bends);
	round.Volume = Lerp(round.Volume, 1.0, 0.5 * Clamp(carry, 0.0, 1.0));
	if (Arrives(round, along, falloff) > Arrives(heard.Left, direct, falloff))
	{
		heard.Left = round;
		// Whoever stands in the opening himself hears where it comes from beyond, or it would jump about around his head.
		const double gap = Length(way.Opening - ear), inside = 1.0 - Ramp(gap, 60.0, 200.0);
		const Vec3 towards = Normalized(way.Opening - ear, {1, 0, 0}) * (1.0 - inside) + Normalized(source - ear, {1, 0, 0}) * inside;
		heard.At = ear + Normalized(towards, Normalized(source - ear, {1, 0, 0})) * std::max(along, gap);
		heard.Around = true;
	}
	return heard;
}
}
