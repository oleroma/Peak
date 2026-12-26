// Where on the map one climbs over a low wall instead of going round it, and routes that make use of it.
#pragma once

#include <map>
#include <queue>
#include <utility>
#include <vector>

#include "CityLayout.h"
#include "Vaults.h"

namespace PeakCore
{
class LowWalls
{
public:
	/** From a node over a wall to another one. He gets into line at Before and goes on from After. */
	struct Climb
	{
		int From = 0, To = 0;
		LowWall Wall;
		Vec3 Before, After;
	};
	/** A climb takes about as long as so much of a way, or he would leave the open door beside the wall. */
	static constexpr double Costs = 150.0;

	void Build(const CityLayout& city)
	{
		City = &city;
		Climbs.clear();
		Of.assign(city.Nodes.size(), {});
		BlockIndex index;
		index.Build(city.Blocks);
		// Which nodes are near a place.
		std::map<std::pair<int, int>, std::vector<int>> near;
		const auto cell = [](double v) { return static_cast<int>(std::floor(v / Near)); };
		for (size_t i = 0; i < city.Nodes.size(); ++i)
		{
			const Vec3& p = city.Nodes[i].Position;
			near[{cell(p.x), cell(p.y)}].push_back(static_cast<int>(i));
		}
		for (size_t i = 0; i < city.Nodes.size(); ++i)
		{
			for (int k = 0; k < 16; ++k)
			{
				Climb climb;
				climb.From = static_cast<int>(i);
				const double turned = k * 22.5 * DegToRad;
				if (!Look(index, city.Nodes[i].Position, {std::cos(turned), std::sin(turned), 0}, climb))
				{
					continue;
				}
				// The next node from there.
				double best = Near;
				climb.To = -1;
				for (int x = -1; x <= 1; ++x)
				{
					for (int y = -1; y <= 1; ++y)
					{
						const auto found = near.find({cell(climb.After.x) + x, cell(climb.After.y) + y});
						for (const int node : found != near.end() ? found->second : std::vector<int>())
						{
							const Vec3& p = city.Nodes[static_cast<size_t>(node)].Position;
							const double far = Length(p - climb.After);
							const double behind = Dot(p - climb.Wall.Middle, climb.Wall.Way);
							if (far < best && behind > 60.0 && std::fabs(p.z - climb.After.z) < 100.0 && index.CanWalk(climb.After, p))
							{
								best = far;
								climb.To = node;
							}
						}
					}
				}
				if (climb.To >= 0 && Between(climb.From, climb.To) < 0)
				{
					Of[i].push_back(static_cast<int>(Climbs.size()));
					Climbs.push_back(climb);
				}
			}
		}
	}

	const std::vector<Climb>& All() const { return Climbs; }

	/** As CityLayout::FindPath, but also over the walls for which Can says yes. Where two of its nodes lie on either side of one, see Between. */
	template <typename Allowed>
	std::vector<int> FindPath(int from, int to, const Allowed& can) const
	{
		const auto& nodes = City->Nodes;
		const auto place = [&nodes](int i) -> const Vec3& { return nodes[static_cast<size_t>(i)].Position; };
		std::vector<double> cost(nodes.size(), 1e30);
		std::vector<int> previous(nodes.size(), -1);
		using Entry = std::pair<double, int>;
		std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
		cost[static_cast<size_t>(from)] = 0.0;
		open.push({Length(place(from) - place(to)), from});
		while (!open.empty())
		{
			const auto [guess, node] = open.top();
			open.pop();
			if (node == to)
			{
				break;
			}
			const double base = cost[static_cast<size_t>(node)];
			if (guess > base + Length(place(node) - place(to)) + 1e-6)
			{
				continue;
			}
			const auto go = [&](int next, double more)
			{
				const double c = base + Length(place(next) - place(node)) + more;
				if (c < cost[static_cast<size_t>(next)])
				{
					cost[static_cast<size_t>(next)] = c;
					previous[static_cast<size_t>(next)] = node;
					open.push({c + Length(place(next) - place(to)), next});
				}
			};
			for (const int next : nodes[static_cast<size_t>(node)].Links)
			{
				go(next, 0.0);
			}
			for (const int climb : Of[static_cast<size_t>(node)])
			{
				if (can(climb))
				{
					go(Climbs[static_cast<size_t>(climb)].To, Costs);
				}
			}
		}
		std::vector<int> path;
		if (from != to && previous[static_cast<size_t>(to)] < 0)
		{
			return path;
		}
		for (int i = to; i >= 0; i = previous[static_cast<size_t>(i)])
		{
			path.push_back(i);
		}
		std::reverse(path.begin(), path.end());
		return path;
	}

	/** The climb from one node to the next one of a path, or -1. */
	int Between(int from, int to) const
	{
		for (const int climb : Of[static_cast<size_t>(from)])
		{
			if (Climbs[static_cast<size_t>(climb)].To == to)
			{
				return climb;
			}
		}
		return -1;
	}

private:
	static constexpr double Far = 420.0, Near = 400.0, Level = 12.0, Step = 4.0;

	/** Goes that way from a node. True if there is a wall that one can climb, and nothing else in the way. */
	static bool Look(const BlockIndex& index, const Vec3& a, const Vec3& way, Climb& climb)
	{
		const Vec3 side{-way.y, way.x, 0};
		double first = -1.0, last = -1.0, high = 0.0;
		for (double at = 0.0; at <= Far + Vaulting::Deepest; at += Step)
		{
			const Vec3 p = a + way * at;
			double top = 0.0;
			if (!index.FindGround(p.x, p.y, a.z - 30.0, a.z + Vaulting::Highest + 40.0, top))
			{
				return false;
			}
			if (top - a.z > BlockIndex::StepUp)
			{
				if (at > Far)
				{
					return false;
				}
				first = first < 0.0 ? at : first;
				last = at;
				high = std::max(high, top - a.z);
			}
			else if (first >= 0.0)
			{
				break; // over it
			}
		}
		if (first < 0.0 || last - first > Vaulting::Deepest || high < Vaulting::Lowest || high > Vaulting::Highest)
		{
			return false;
		}
		climb.Wall.Way = way;
		climb.Wall.High = high;
		climb.Wall.Middle = a + way * ((first + last) * .5);
		climb.After = climb.Wall.Middle + way * 124.0;
		// Nothing in the way of both legs is higher, nothing hangs above, and there is something under the hand.
		for (const double aside : {-36.0, -18.0, 0.0, 18.0, 36.0})
		{
			for (double at = -110.0; at <= 110.0; at += 10.0)
			{
				const Vec3 p = climb.Wall.Middle + way * at + side * aside;
				double top = 0.0;
				const bool over = aside == -36.0 && at == 0.0; // the hand
				if (!index.FindGround(p.x, p.y, a.z - Level, a.z + high + 60.0, top) || (over ? std::fabs(top - a.z - high) > 7.0 : top - a.z > high + 7.0)
					|| index.SegmentBlocked(p.x, p.y, a.z + high + 12.0, a.z + high + 150.0))
				{
					return false;
				}
			}
		}
		// A straight run before it, and room to come down behind it. How near he gets to it on foot is up to his shoulders.
		const double clear = (last - first) * .5 + BlockIndex::BodyRadius + 14.0;
		const auto flat = [&](const Vec3& p, const Vec3& q)
		{
			for (int i = 0; i <= 8; ++i)
			{
				const Vec3 r = p + (q - p) * (i / 8.0);
				double ground = 0.0;
				if (!index.FindGround(r.x, r.y, a.z - 40.0, a.z + 40.0, ground) || std::fabs(ground - a.z) > Level)
				{
					return false;
				}
			}
			return index.CanWalk(p, q, 30.0);
		};
		if (!flat(climb.Wall.Middle + way * clear, climb.After))
		{
			return false;
		}
		double behind = a.z;
		index.FindGround(climb.After.x, climb.After.y, a.z - 40.0, a.z + 40.0, behind);
		climb.Wall.Rise = behind - a.z;
		// The longer run if there is room for it.
		for (const double run : {215.0, 160.0})
		{
			climb.Before = climb.Wall.Middle - way * run;
			if (flat(climb.Before, climb.Wall.Middle - way * clear) && index.CanWalk(a, climb.Before))
			{
				return true;
			}
		}
		return false;
	}

	const CityLayout* City = nullptr;
	std::vector<Climb> Climbs;
	std::vector<std::vector<int>> Of; // the climbs that begin at each node
};
}
