// Finds how a body really gets through the leaning storeys of Cedar and writes the points that join them: Core/WayPoints.h.
// Run it again when walls or furniture there have moved (about 40 s):
//   g++ -std=c++20 -O2 -ISource/Peak/Core Tools/route/ways.cpp -o /tmp/ways && /tmp/ways > /tmp/w.h && mv /tmp/w.h Source/Peak/Core/WayPoints.h
// Prints a leg without a way to stderr and ends with 1.
#include <algorithm>
#include <cstdio>
#include <queue>
#include <unordered_map>
#include <vector>

#include "CityLayout.h"

using namespace PeakCore;

namespace
{
struct Place { int Storey; double X, Y; };
struct Leg { Place From, To; };

// The main way first, then the ways round.
constexpr Leg Legs[] = {
	{{18, 1140, 990}, {18, 600, 1000}}, {{18, 600, 1000}, {19, 600, -100}}, {{19, 600, -100}, {19, -600, -900}}, {{19, -600, -900}, {20, -600, 100}}, {{20, -600, 100}, {20, -100, -1000}}, {{20, -100, -1000}, {19, 900, -1000}},
	{{19, 900, -1000}, {19, 900, -600}}, {{19, 900, -600}, {18, -100, -560}}, {{18, -100, -560}, {18, -600, 60}}, {{18, -600, 60}, {17, -600, -900}},
	{{17, -600, -900}, {17, 600, -60}}, {{17, 600, -60}, {16, 600, 950}}, {{16, 600, 950}, {16, -600, 60}}, {{16, -600, 60}, {16, 700, -200}}, {{16, -600, 60}, {15, -700, -900}}, {{15, -700, -900}, {15, 600, -60}},
	{{15, -700, -900}, {15, -900, 900}}, {{15, -900, 900}, {15, 1000, 600}}, {{15, 600, -60}, {14, 600, 1000}}, {{14, 600, 1000}, {14, -600, -1000}},
	{{9, 200, -1000}, {10, -600, 300}}, {{10, -600, 300}, {10, 1000, -70}}, {{10, 1000, -70}, {9, 1000, 1000}}, {{10, -600, 300}, {10, 600, 1000}}, {{10, 600, 1000}, {11, 600, -200}}, {{9, 1000, 1000}, {9, 600, -150}},
	{{9, 600, -150}, {8, 600, 1000}}, {{8, 600, 1000}, {8, -900, 900}}, {{8, -900, 900}, {8, -600, 60}}, {{8, 600, 1000}, {8, 600, -900}}, {{8, 600, -900}, {8, 0, -900}}, {{8, 0, -900}, {8, -900, -900}}, {{8, -900, -900}, {8, -900, 900}},
	{{8, -600, 60}, {7, -600, -900}}, {{7, -600, -900}, {7, 600, 100}}, {{7, 600, 100}, {7, 900, -900}}, {{7, 600, 100}, {5, 700, -200}},
	{{5, 700, -200}, {5, 600, 950}}, {{5, 700, -200}, {5, -900, -900}}, {{5, -900, -900}, {5, -900, 900}}, {{5, 600, 950}, {4, 600, -100}}, {{4, 600, -100}, {4, 1000, -700}}, {{4, 1000, -700}, {4, -900, -950}}, {{4, 600, -100}, {4, 1000, 900}},
	{{4, 1000, 900}, {4, -1000, 900}}, {{4, -1000, 900}, {4, -1000, -950}}, {{4, -1000, 900}, {3, -1000, -900}}, {{3, -1000, -900}, {3, -1000, 900}}, {{3, -1000, 900}, {3, 572, 960}}, {{3, 572, 960}, {2, 200, 900}},
	{{2, 200, 900}, {2, -900, 900}}, {{2, -900, 900}, {2, -1050, -1100}}};

struct Cell { Vec3 At; int From; double Cost; bool Done; };
constexpr double Step = 25.0, Room = 36.0, Climb = 46.0, Longest = 560.0;

int64_t KeyOf(const Vec3& p) { return (std::lround(p.x / Step) + 4000) * 100000000LL + (std::lround(p.y / Step) + 4000) * 10000LL + static_cast<int64_t>((p.z + 2000) / 50); }

std::vector<Vec3> Find(const BlockIndex& index, const Vec3& from, const Vec3& to)
{
	std::vector<Cell> cells{{from, -1, 0.0, false}};
	std::unordered_map<int64_t, int> known{{KeyOf(from), 0}};
	using Entry = std::pair<double, int>;
	std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
	open.push({0.0, 0});
	while (!open.empty())
	{
		const auto [cost, i] = open.top();
		open.pop();
		if (cells[static_cast<size_t>(i)].Done)
		{
			continue;
		}
		cells[static_cast<size_t>(i)].Done = true;
		const Vec3 p = cells[static_cast<size_t>(i)].At;
		if (Length(p - to) < 45.0)
		{
			std::vector<Vec3> way;
			for (int n = i; n >= 0; n = cells[static_cast<size_t>(n)].From)
			{
				way.push_back(cells[static_cast<size_t>(n)].At);
			}
			std::reverse(way.begin(), way.end());
			return way;
		}
		if (cost > 9000.0)
		{
			break;
		}
		for (int m = 0; m < 4; ++m)
		{
			Vec3 next = p + Vec3{m == 0 ? Step : m == 1 ? -Step : 0.0, m == 2 ? Step : m == 3 ? -Step : 0.0, 0.0};
			if (!index.FindGround(next.x, next.y, p.z - Climb, p.z + Climb, next.z) || !index.CanStand(next, Room) || !index.CanWalk(p, next, Room) || !index.CanWalk(next, p, Room))
			{
				continue;
			}
			const double there = cost + Step * (1.0 + (index.CanStand(next, 50.0) ? 0.0 : 1.5) + (index.CanStand(next, 65.0) ? 0.0 : 1.0)) + (index.IsEasy(p, next) ? 0.0 : 60.0); // off the walls, and not over the side of a slab
			auto it = known.find(KeyOf(next));
			it = it == known.end() ? known.find(KeyOf(next) + 1) : it;
			it = it == known.end() ? known.find(KeyOf(next) - 1) : it;
			if (it == known.end())
			{
				known[KeyOf(next)] = static_cast<int>(cells.size());
				open.push({there, static_cast<int>(cells.size())});
				cells.push_back({next, i, there, false});
			}
			else if (Cell& old = cells[static_cast<size_t>(it->second)]; !old.Done && old.Cost > there)
			{
				old.Cost = there;
				old.From = i;
				open.push({there, it->second});
			}
		}
	}
	return {};
}
}

int main()
{
	const CityLayout city;
	BlockIndex index;
	index.Build(city.Blocks);
	const auto spot = [&](const Place& p)
	{
		Vec3 at = city.FrameOf(Region::Wreck, p.Storey).ToWorld({p.X, p.Y, p.Storey * CityLayout::StoreyHeight});
		index.FindGround(at.x, at.y, at.z - 80, at.z + 80, at.z);
		return at;
	};
	std::printf("// Written by Tools/route/ways.cpp. Points on the leaning storeys of Cedar, in its frame.\n#pragma once\n\nnamespace PeakCore\n{\nstruct WayPoint { int Storey; double X, Y, Z; };\ninline constexpr WayPoint WayPoints[] = {\n");
	bool all = true;
	std::vector<Vec3> made;
	const auto put = [&](const Vec3& p)
	{
		if (std::any_of(made.begin(), made.end(), [&](const Vec3& q) { return Length(p - q) < 20.0; }))
		{
			return;
		}
		made.push_back(p);
		int storey = 2;
		for (int k = 2; k < CityLayout::WreckStoreys; ++k)
		{
			storey = k != CityLayout::WreckBreak && city.FrameOf(Region::Wreck, k).ToLocal(p).z > k * CityLayout::StoreyHeight - 30.0 ? k : storey;
		}
		const Vec3 l = city.FrameOf(Region::Wreck, storey).ToLocal(p);
		std::printf("\t{%d, %.0f, %.0f, %.0f},\n", storey, l.x, l.y, l.z - storey * CityLayout::StoreyHeight);
	};
	for (const Leg& leg : Legs)
	{
		const std::vector<Vec3> way = Find(index, spot(leg.From), spot(leg.To));
		if (way.empty())
		{
			std::fprintf(stderr, "no way from %d (%.0f, %.0f) to %d (%.0f, %.0f)\n", leg.From.Storey, leg.From.X, leg.From.Y, leg.To.Storey, leg.To.X, leg.To.Y);
			all = false;
			continue;
		}
		put(way.front());
		for (size_t i = 0; i + 1 < way.size();)
		{
			size_t next = std::min(way.size() - 1, i + 60);
			while (next > i + 1 && (Length(way[next] - way[i]) > Longest || !index.CanWalk(way[i], way[next], Room) || !index.CanWalk(way[next], way[i], Room)))
			{
				--next;
			}
			for (size_t easy = next; easy > i + 1; --easy) // rather two points than a line that cuts a corner
			{
				if (index.IsEasy(way[i], way[easy]) && index.IsEasy(way[easy], way[i]))
				{
					next = easy;
					break;
				}
			}
			put(way[next]);
			i = next;
		}
	}
	std::printf("};\n}\n");
	return all ? 0 : 1;
}
