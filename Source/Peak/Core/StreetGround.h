// What lies on the ground of the streets: the worn paint of lanes and crossings, paper from the offices of the fallen tower, glass,
// leaves, rubbish at the walls, and a few things that somebody held in his hand ten minutes ago.
//
//     StreetGround ground(Plan, Outdoor);
//     ground.Paint();
//     ground.Litter(Blocks);   // after everything that stands in the streets, whose boxes it lies around
//
// Nothing of it stops anybody. Where it goes follows from the ground plan, so a street that moves takes it along.
#pragma once

#include "Ballistics.h"
#include "GroundDress.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <vector>

namespace PeakCore
{
class StreetGround
{
public:
	StreetGround(const StreetPlan& plan, PlacedList& out) : Plan(plan), Out(out) {}

	void Paint()
	{
		for (size_t n = 0; n < Plan.Streets.size(); ++n)
		{
			const StreetPlan::Street& street = Plan.Streets[n];
			if (street.Traffic > 0.0)
			{
				PaintLanes(street, static_cast<int>(n));
				PaintCrossings(street, n);
			}
		}
	}

	void Litter(const std::vector<Block>& blocks)
	{
		Remember(blocks);
		Vec3 low{1e30, 1e30, 0}, high{-1e30, -1e30, 0};
		for (const Vec3& at : Plan.Play)
		{
			low = {std::min(low.x, at.x), std::min(low.y, at.y), 0};
			high = {std::max(high.x, at.x), std::max(high.y, at.y), 0};
		}
		constexpr double Cell = 260.0, Around = 2200.0;
		for (double x = low.x - Around; x < high.x + Around; x += Cell)
		{
			for (double y = low.y - Around; y < high.y + Around; y += Cell)
			{
				Scatter({x, y, 0});
			}
		}
		for (const StreetPlan::CityBlock& block : Plan.Blocks)
		{
			for (int side = 0; side < block.Sides(); ++side)
			{
				if (block.StreetOf(side) >= 0)
				{
					AlongWall(block, side);
					AlongKerb(block, side);
				}
			}
		}
		DropThings(low, high);
	}

private:
	using Dice = GroundDress::Dice;
	static constexpr double Far = 4500.0; // around the player's world

	static Vec3 Worn(Dice& dice) { return GroundDress::Grey(dice.Range(0.78, 1.02), dice.Range(0.0, 0.03)); }
	static Vec3 Paper(Dice& dice) { return GroundDress::Grey(dice.Range(0.82, 1.05), dice.Range(0.0, 0.03)); }

	// ------------------------------------------------------------ paint

	void Mark(const char* model, const Frame& at, const Vec3& size, Dice& dice)
	{
		if (Inside(Plan.Play, at.Origin, Far) && !Plan.InTower(at.Origin, 0.0))
		{
			Out.push_back({model, at, size, Worn(dice), dice.Next()});
		}
	}

	/** Dashes between the lanes, an even line before the parked cars, two yellow ones where cars come towards each other. */
	void PaintLanes(const StreetPlan::Street& street, int self)
	{
		const Frame f = street.Axes();
		const std::vector<double> lanes = street.Lanes();
		const double road = street.Road();
		const auto alone = [&](double s, double y) { return Plan.StreetAt(f.ToWorld({s, y, 0}), 430.0, self) < 0; };
		for (double s = 150.0; s < street.Length() - 150.0; s += 300.0)
		{
			for (size_t lane = 0; lane + 1 < lanes.size(); ++lane)
			{
				const bool parking = lane == 0 || lane + 2 == lanes.size();
				const double y = lane == 0 ? 220.0 - road : lane + 2 == lanes.size() ? road - 220.0 : (lanes[lane] + lanes[lane + 1]) * 0.5;
				if (!alone(s - 150.0, y) || !alone(s + 150.0, y))
				{
					continue;
				}
				const Frame at = GroundDress::On(f, {s, y, 0});
				Dice dice(at.Origin, 61);
				if (!street.OneWay && std::fabs(y) < 1.0)
				{
					Mark("Street/MarkYellow", at, {1, 1, 1}, dice);
				}
				else if (parking)
				{
					Mark("Street/MarkLine", at, {1, 0.36, 1}, dice);
				}
				else if (static_cast<int>(s / 300.0) % 3 == 0)
				{
					Mark("Street/MarkDash", at, {300.0 / 280.0, 0.86, 1}, dice);
				}
			}
		}
	}

	/** Bars where people cross, the line where cars wait, and arrows before it. */
	void PaintCrossings(const StreetPlan::Street& street, size_t self)
	{
		const Frame f = street.Axes();
		const double road = street.Road(), length = street.Length();
		const std::vector<double> lanes = street.Lanes();
		for (size_t m = 0; m < Plan.Streets.size(); ++m)
		{
			const StreetPlan::Street& other = Plan.Streets[m];
			const Frame g = other.Axes();
			const double slope = Dot(f.X, g.Y);
			if (m == self || std::fabs(slope) < 0.25)
			{
				continue;
			}
			// How far along this street the kerb of the other one lies, `edge` from its middle.
			const auto reaches = [&](double y, double edge) { return (edge - g.ToLocal(f.ToWorld({0, y, 0})).y) / slope; };
			const auto meets = [&](double s, double y)
			{
				const double over = g.ToLocal(f.ToWorld({s, y, 0})).x;
				return over > 0 && over < other.Length() && s > 0 && s < length;
			};
			for (const double side : {-1.0, 1.0})
			{
				const double away = side * slope > 0 ? 1.0 : -1.0; // which way along this street leads out of the crossing
				for (double y = 60.0 - road; y < road - 40.0; y += 110.0)
				{
					const double from = reaches(y, side * (other.Road() + 45.0)), to = from + away * 300.0;
					if (!meets(from, y) || !meets(to, y))
					{
						continue;
					}
					const Frame at = GroundDress::On(f, {(from + to) * 0.5, y, 0});
					Dice dice(at.Origin, 62);
					double track = 1e9; // from the nearest wheels
					for (const double lane : lanes)
					{
						track = std::min(track, std::fabs(std::fabs(y - lane) - 80.0));
					}
					Mark(track < 30.0 && dice.Next() < 0.8 ? "Street/MarkBarB" : dice.Next() < 0.5 ? "Street/MarkBar" : "Street/MarkBarC", at, {1, 1, 1}, dice);
				}
				for (size_t lane = 1; lane + 1 < lanes.size(); ++lane)
				{
					const double y = lanes[lane], ahead = street.OneWay || y > 0.0 ? 1.0 : -1.0;
					if (ahead == away)
					{
						continue; // these cars drive away from it
					}
					const double stop = reaches(y, side * (other.Road() + 45.0)) + away * 420.0;
					if (!meets(stop, y) || Plan.StreetAt(f.ToWorld({stop + away * 500.0, y, 0}), 0.0, static_cast<int>(self)) >= 0)
					{
						continue;
					}
					const Frame line = GroundDress::On(f, {stop, y, 0}, Pi * 0.5);
					Dice dice(line.Origin, 63);
					Mark("Street/MarkLine", line, {StreetPlan::LaneWidth / 300.0, 1.3, 1}, dice);
					if (stop + away * 700.0 > 0.0 && stop + away * 700.0 < length)
					{
						const bool turns = lane == 1 && dice.Next() < 0.6;
						Mark(turns ? "Street/MarkArrowLeft" : "Street/MarkArrow", GroundDress::On(f, {stop + away * 480.0, y, 0}, ahead > 0.0 ? 0.0 : Pi), {1.3, 1.3, 1}, dice);
					}
				}
			}
		}
	}

	// ------------------------------------------------------------ what lies about

	struct Lump
	{
		Vec3 At, X, Y;
		double Long, Wide;
	};

	/** The boxes that touch the ground, by where they stand. */
	void Remember(const std::vector<Block>& blocks)
	{
		for (const Block& b : blocks)
		{
			const Vec3 x = b.Box.X * b.Half.x, y = b.Box.Y * b.Half.y, z = b.Box.Z * b.Half.z;
			const double tall = std::fabs(x.z) + std::fabs(y.z) + std::fabs(z.z), low = b.Box.Origin.z - tall, high = b.Box.Origin.z + tall;
			const double wide = std::hypot(x.x, x.y) + std::hypot(y.x, y.y) + std::hypot(z.x, z.y);
			if (low > 20.0 || high < 6.0 || wide > 900.0)
			{
				continue;
			}
			// Seen from above: along the two axes that lie flattest.
			const Vec3 axes[] = {x, y, z};
			size_t up = 0;
			for (size_t i = 1; i < 3; ++i)
			{
				up = std::fabs(axes[i].z) * std::max(Length(axes[up]), 1e-9) > std::fabs(axes[up].z) * std::max(Length(axes[i]), 1e-9) ? i : up;
			}
			const Vec3 a{axes[(up + 1) % 3].x, axes[(up + 1) % 3].y, 0}, c{axes[(up + 2) % 3].x, axes[(up + 2) % 3].y, 0};
			const Lump lump{{b.Box.Origin.x, b.Box.Origin.y, 0}, Normalized(a, {1, 0, 0}), Normalized(c, {0, 1, 0}), Length(a), Length(c)};
			const int reach = static_cast<int>(std::ceil(wide / Raster));
			const int u = Column(lump.At.x), v = Column(lump.At.y);
			for (int i = -reach; i <= reach; ++i)
			{
				for (int j = -reach; j <= reach; ++j)
				{
					Lumps[Key(u + i, v + j)].push_back(lump);
				}
			}
		}
	}
	static constexpr double Raster = 300.0;
	static int Column(double at) { return static_cast<int>(std::floor(at / Raster)); }
	static int64_t Key(int u, int v) { return static_cast<int64_t>(u) * 100000 + v; }

	bool Stands(const Vec3& p, double margin) const
	{
		const auto found = Lumps.find(Key(Column(p.x), Column(p.y)));
		return found != Lumps.end() && std::any_of(found->second.begin(), found->second.end(), [&](const Lump& l)
		{
			const Vec3 d{p.x - l.At.x, p.y - l.At.y, 0};
			return std::fabs(Dot(d, l.X)) < l.Long + margin && std::fabs(Dot(d, l.Y)) < l.Wide + margin;
		});
	}

	/** The top of road or paving, false where there is neither. */
	bool Level(const Vec3& p, double& z) const
	{
		if (!Plan.IsOpen(p) || Plan.InTower(p, 20.0))
		{
			return false;
		}
		const double height = Plan.HeightAt(p);
		z = height > StreetPlan::Ground + 1.0 ? height + GroundDress::FlagTop : height;
		return true;
	}
	/** Whether a field this large is level and nothing stands in it. */
	bool Free(const Frame& at, double halfLong, double halfWide) const
	{
		for (const double a : {-1.0, 0.0, 1.0})
		{
			for (const double b : {-1.0, 0.0, 1.0})
			{
				const Vec3 p = at.ToWorld({a * halfLong, b * halfWide, 0});
				double z = 0.0;
				if (!Level(p, z) || std::fabs(z - at.Origin.z) > 0.5 || Stands(p, 6.0))
				{
					return false;
				}
			}
		}
		return true;
	}
	bool Lay(const char* model, Vec3 p, double turn, double halfLong, double halfWide, double size, Dice& dice)
	{
		if (!Level(p, p.z))
		{
			return false;
		}
		const Frame at = GroundDress::On({p, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {0, 0, 0}, turn);
		if (!Free(at, halfLong * size, halfWide * size))
		{
			return false;
		}
		Out.push_back({model, at, {size, size, std::min(size, 0.9)}, Paper(dice), dice.Next()});
		return true;
	}

	/** How far it is to where the tower came down. */
	double FromRuins(const Vec3& p) const
	{
		double nearest = 1e30;
		for (const Footprint& area : Plan.Fallen)
		{
			if (Inside(area, p))
			{
				return 0.0;
			}
			for (size_t i = 0, j = area.size() - 1; i < area.size(); j = i++)
			{
				const Vec3 a{area[j].x, area[j].y, 0}, way = Vec3{area[i].x, area[i].y, 0} - a, q{p.x, p.y, 0};
				nearest = std::min(nearest, Length(a + way * Clamp(Dot(q - a, way) / std::max(Dot(way, way), 1e-9), 0.0, 1.0) - q));
			}
		}
		return nearest;
	}

	/** Paper from hundreds of offices, thick round the fallen tower and thin at the edges, the glass of the towers' windows, and what lies in any street. */
	void Scatter(const Vec3& cell)
	{
		static constexpr const char* Sheets[] = {"Street/PapersA", "Street/PapersC", "Street/PapersF", "Street/PapersB", "Street/PapersD"};
		static constexpr const char* Few[] = {"Street/PapersC", "Street/PapersD", "Street/PapersD", "Street/PapersF"};
		static constexpr const char* Small[] = {"Street/PapersB", "Street/PapersD", "Street/PapersF"};
		static constexpr const char* Dropped[] = {"Street/LitterA", "Street/LitterB", "Street/LitterC", "Street/LitterD"};
		static constexpr const char* Leaves[] = {"Street/LeavesA", "Street/LeavesB"};
		static constexpr const char* Shards[] = {"Street/GlassShardsA", "Street/GlassShardsB"};
		Dice dice(cell, 64);
		const Vec3 p = cell + Vec3{dice.Range(-95, 95), dice.Range(-95, 95), 0};
		double z = 0.0;
		if (!Level(p, z))
		{
			return;
		}
		const double away = FromRuins(p), gusts = GroundDress::Slowly(p, 1100.0, 65), turn = dice.Range(0.0, 2.0 * Pi);
		const double papers = (0.04 + 0.75 * std::exp(-away / 800.0) + 0.32 * std::exp(-away / 3600.0)) * (0.35 + 1.1 * gusts);
		const bool paved = z > StreetPlan::Ground + 1.0;
		if (dice.Next() < papers)
		{
			if (paved)
			{
				Lay(dice.One(Small), p, turn, 95, 80, dice.Range(0.8, 1.05), dice);
			}
			else
			{
				Lay(away < 800.0 && dice.Next() < 0.3 ? "Street/PapersE" : dice.One(Sheets), p, turn, 125, 125, dice.Range(0.85, 1.2), dice);
				if (dice.Next() < 0.55) // a loose handful beside it, or each heap would be an island of the same size
				{
					const double a = dice.Range(0.0, 2.0 * Pi), r = dice.Range(110, 210);
					Lay(dice.One(Few), p + Vec3{std::cos(a) * r, std::sin(a) * r, 0}, a, 90, 90, dice.Range(0.9, 1.25), dice);
				}
			}
		}
		else if (paved && dice.Next() < 0.09)
		{
			Lay(dice.One(Dropped), p, turn, 75, 75, dice.Range(0.8, 0.95), dice);
		}
		else if (paved && dice.Next() < 0.06)
		{
			Lay(dice.One(Leaves), p, turn, 110, 90, dice.Range(0.7, 0.9), dice);
		}
		double tower = 1e30;
		for (const double reach : {150.0, 350.0, 700.0, 1100.0})
		{
			tower = tower > 1e29 && Plan.InTower(p, reach) ? reach : tower;
		}
		if (dice.Next() < 0.6 * std::exp(-std::min(tower, away + 300.0) / 480.0))
		{
			Lay(dice.One(Shards), p + Vec3{dice.Range(-60, 60), dice.Range(-60, 60), 0}, turn, 100, 100, dice.Range(0.75, 1.0), dice);
		}
	}

	/** Paper that the wind has pressed against the houses, and black bags that wait for the morning. */
	void AlongWall(const StreetPlan::CityBlock& block, int side)
	{
		static constexpr const char* Drifts[] = {"Street/PapersDriftA", "Street/PapersDriftB", "Street/PapersDriftC"};
		const Frame wall = block.Axes(side);
		if (block.Square)
		{
			return;
		}
		for (double s = 200.0; s < block.LengthOf(side) - 200.0; s += 215.0)
		{
			Frame at = GroundDress::On(wall, {s, 6.0, GroundDress::FlagTop});
			if (!Inside(Plan.Play, at.Origin, 3000.0) || Plan.InTower(at.Origin, 60.0))
			{
				continue;
			}
			Dice dice(at.Origin, 66);
			if (dice.Next() < 0.05 + 0.35 * std::exp(-FromRuins(at.Origin) / 2600.0) && !Stands(at.ToWorld({0, 30, 0}), 40.0))
			{
				Out.push_back({dice.One(Drifts), at, {1, 1, 0.9}, Paper(dice), dice.Next()});
			}
		}
		// New York puts its rubbish out at the kerb in the evening.
		const double walk = Plan.Streets[static_cast<size_t>(block.StreetOf(side))].Walk;
		Dice dice(wall.ToWorld({block.LengthOf(side) * 0.5, 0, 0}), 67);
		for (double s = 500.0 + dice.Range(0.0, 900.0); s < block.LengthOf(side) - 500.0; s += dice.Range(1500.0, 3600.0))
		{
			const bool first = dice.Next() < 0.5;
			const Frame at = GroundDress::On(wall, {s, walk - 24.0, GroundDress::FlagTop}, Pi);
			const double left = first ? -84.0 : -130.0, right = first ? 133.0 : 50.0;
			bool free = Inside(Plan.Play, at.Origin, 3000.0) && !Plan.InTower(at.Origin, 60.0) && !Plan.InWreckage(at.Origin, 200.0);
			for (double x = left; x <= right + 1.0; x += (right - left) / 4.0)
			{
				free = free && !Stands(at.ToWorld({x, 30, 0}), 14.0) && !Stands(at.ToWorld({x, 80, 0}), 14.0);
			}
			if (free)
			{
				Out.push_back({first ? "Street/BagsA" : "Street/BagsB", at, {1, 1, 1}, {1, 1, 1}, dice.Next()});
			}
		}
	}

	/** What the rain washed against the stone. */
	void AlongKerb(const StreetPlan::CityBlock& block, int side)
	{
		static constexpr const char* Washed[] = {"Street/LitterGutterA", "Street/LitterGutterB", "Street/LitterGutterC"};
		const StreetPlan::Street& street = Plan.Streets[static_cast<size_t>(block.StreetOf(side))];
		const Frame wall = block.Axes(side);
		for (double s = 420.0; s < block.LengthOf(side) - 420.0; s += 205.0)
		{
			const Frame at = GroundDress::On(wall, {s, street.Walk + 0.5, StreetPlan::Ground - StreetPlan::Pavement});
			if (!Inside(Plan.Play, at.Origin, 2500.0) || Plan.InWreckage(at.Origin) || Plan.InTower(at.Origin, 60.0))
			{
				continue;
			}
			Dice dice(at.Origin, 68);
			if (dice.Next() < 0.16 + 0.35 * std::exp(-FromRuins(at.Origin) / 2600.0) && !Stands(at.ToWorld({-70, 15, 0}), 12.0) && !Stands(at.ToWorld({70, 15, 0}), 12.0))
			{
				Out.push_back({dice.One(Washed), at, {1, 1, 0.94}, GroundDress::Grey(dice.Range(0.85, 1.05), 0.0), dice.Next()});
			}
		}
	}

	/** None twice in one place, and none under paper, where nobody would find it. */
	void DropThings(const Vec3& low, const Vec3& high)
	{
		struct Thing
		{
			const char* Model;
			double Half;
			int Count;
		};
		static constexpr Thing Lost[] = {{"Street/LostShoe", 17, 4}, {"Street/LostPhone", 8, 4}, {"Street/LostFolder", 50, 4}, {"Street/LostBriefcase", 65, 2}, {"Street/LostCupTray", 45, 3},
			{"Street/LostHandbag", 50, 3}, {"Street/LostUmbrella", 55, 2}, {"Street/LostPram", 65, 1}};
		std::vector<Vec3> laid;
		uint64_t salt = 70;
		for (const Thing& thing : Lost)
		{
			Dice dice({thing.Half, low.x, 0}, ++salt);
			for (int tries = 0, done = 0; tries < 400 && done < thing.Count; ++tries)
			{
				const Vec3 p{dice.Range(low.x, high.x), dice.Range(low.y, high.y), 0};
				double z = 0.0;
				const bool lonely = std::none_of(laid.begin(), laid.end(), [&](const Vec3& other) { return Length(other - p) < 550.0; });
				if (!Inside(Plan.Play, p) || !lonely || Plan.InWreckage(p, 250.0) || !Level(p, z))
				{
					continue;
				}
				const Frame at = GroundDress::On({{p.x, p.y, z}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {0, 0, 0}, dice.Range(0.0, 2.0 * Pi));
				if (Free(at, thing.Half, thing.Half))
				{
					Out.push_back({thing.Model, at, {1, 1, 1}, {1, 1, 1}, dice.Next()});
					laid.push_back(p);
					++done;
				}
			}
		}
	}

	const StreetPlan& Plan;
	PlacedList& Out;
	std::unordered_map<int64_t, std::vector<Lump>> Lumps;
};
}
