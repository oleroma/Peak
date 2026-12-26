// Walks over the angled part of the fallen tower as a person would, from the crack on storey 9, and prints a plan of every storey:
// # one gets there, o one could stand there but does not get there, . nothing to stand on. Run it after furniture was laid.
//     g++ -std=c++20 -O2 -ISource/Peak/Core Tools/assets/decor/flood.cpp -o /tmp/flood && /tmp/flood [storey x y]
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#define private public
#include "CityLayout.h"
using namespace PeakCore;

int main(int count, char** words)
{
	const CityLayout city;
	BlockIndex index;
	index.Build(city.Blocks);
	constexpr double Cell = 30.0;
	const int from = count > 3 ? std::atoi(words[1]) : 9;
	const double x = count > 3 ? std::atof(words[2]) : 170, y = count > 3 ? std::atof(words[3]) : -1000;
	const Vec3 start = city.FloorOf(Region::Wreck, from).ToWorld({x, y, 0});
	using Key = std::tuple<int, int, int>;
	std::map<Key, Vec3> seen;
	std::deque<Vec3> open;
	const auto key = [&](const Vec3& p) { return Key{static_cast<int>(std::lround((p.x - start.x) / Cell)), static_cast<int>(std::lround((p.y - start.y) / Cell)), static_cast<int>(std::floor(p.z / 90.0))}; };
	double ground = 0;
	if (!index.FindGround(start.x, start.y, start.z - 60, start.z + 60, ground) || !index.CanStand({start.x, start.y, ground}))
	{
		std::printf("nobody can stand at the start\n");
		return 1;
	}
	open.push_back({start.x, start.y, ground});
	seen[key(open.front())] = open.front();
	while (!open.empty())
	{
		const Vec3 p = open.front();
		open.pop_front();
		for (int n = 0; n < 8; ++n)
		{
			static constexpr int X[] = {1, -1, 0, 0, 1, 1, -1, -1}, Y[] = {0, 0, 1, -1, 1, -1, 1, -1};
			const double u = p.x + X[n] * Cell, v = p.y + Y[n] * Cell;
			// The same height that people step up and down in Motion.h
			if (!index.FindGround(u, v, p.z - 46, p.z + 46, ground) || !index.CanStand({u, v, ground}) || seen.count(key({u, v, ground})))
			{
				continue;
			}
			seen[key({u, v, ground})] = {u, v, ground};
			open.push_back({u, v, ground});
		}
	}
	for (int k = 9; k >= 2; --k)
	{
		const Frame g = city.FloorOf(Region::Wreck, k);
		std::set<std::pair<int, int>> here;
		for (const auto& [_, p] : seen)
		{
			const Vec3 q = g.ToLocal(p);
			if (q.z > -45 && q.z < 90 && std::fabs(q.x) < 1200 && std::fabs(q.y) < 1200)
			{
				here.insert({static_cast<int>(std::floor((q.x + 1200) / 60)), static_cast<int>(std::floor((q.y + 1200) / 60))});
			}
		}
		std::printf("storey %d: %d places. Down the page x from -1200, to the right y from -1200, 60 cm each\n", k, static_cast<int>(here.size()));
		for (int i = 0; i < 40; ++i)
		{
			for (int j = 0; j < 40; ++j)
			{
				const Vec3 p = g.ToWorld({-1170 + i * 60.0, -1170 + j * 60.0, 0});
				const bool stands = index.FindGround(p.x, p.y, p.z - 50, p.z + 60, ground) && index.CanStand({p.x, p.y, ground});
				std::putchar(here.count({i, j}) ? '#' : stands ? 'o' : '.');
			}
			std::putchar('\n');
		}
	}
	return 0;
}
