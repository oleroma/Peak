// The way from the top floor to the street, place by place: can it be walked, are there two ways, does leaning pay, does the ammunition last?
#include <algorithm>
#include <cstring>

#include "Bars.h"
#include "Check.h"
#include "CityLayout.h"
#include "Lean.h"

using namespace PeakCore;

namespace
{
/** Blocks sorted into cells, because thousands of lines of sight are checked here. */
class SightLines
{
public:
	explicit SightLines(const CityLayout& city) : City(city)
	{
		for (size_t i = 0; i < city.Blocks.size(); ++i)
		{
			const Block& b = city.Blocks[i];
			if (b.When == Moment::Before)
			{
				continue;
			}
			const double r = Length(b.Half);
			Low.push_back(b.Box.Origin.z - r);
			High.push_back(b.Box.Origin.z + r);
			Index.push_back(i);
		}
	}
	bool Clear(const Vec3& from, const Vec3& to) const
	{
		const Vec3 way = to - from;
		const double lo = std::min(from.z, to.z), hi = std::max(from.z, to.z), length = Length(way);
		for (size_t n = 0; n < Index.size(); ++n)
		{
			if (Low[n] > hi || High[n] < lo)
			{
				continue;
			}
			const Block& b = City.Blocks[Index[n]];
			const double along = Clamp(Dot(b.Box.Origin - from, way) / (length * length), 0.0, 1.0);
			if (Length(from + way * along - b.Box.Origin) > Length(b.Half))
			{
				continue;
			}
			if (Hits(b, from, to))
			{
				return false;
			}
		}
		return true;
	}

	/** How far along the line it meets the block, 0 to 1. More than 1 if it misses. */
	static double Distance(const Block& b, const Vec3& from, const Vec3& to)
	{
		const Vec3 a = b.Box.ToLocal(from), d = b.Box.ToLocal(to) - a;
		const double start[3] = {a.x, a.y, a.z}, step[3] = {d.x, d.y, d.z}, half[3] = {b.Half.x, b.Half.y, b.Half.z};
		double low = 0.0, high = 1.0;
		for (int n = 0; n < 3; ++n)
		{
			if (std::fabs(step[n]) < 1e-9)
			{
				if (std::fabs(start[n]) > half[n])
				{
					return 2.0;
				}
				continue;
			}
			const double p = (-half[n] - start[n]) / step[n], q = (half[n] - start[n]) / step[n];
			low = std::max(low, std::min(p, q));
			high = std::min(high, std::max(p, q));
		}
		return high > low ? low : 2.0;
	}

private:
	static bool Hits(const Block& b, const Vec3& from, const Vec3& to) { return Distance(b, from, to) <= 1.0; }

	const CityLayout& City;
	std::vector<double> Low, High;
	std::vector<size_t> Index;
};

const Vec3 Eye{0, 0, 165}, Chest{0, 0, 130};

const NavNode& At(const CityLayout& city, int node) { return city.Nodes[static_cast<size_t>(node)]; }

double GapTo(const CityLayout& city, const Vec3& spot) { return Length(At(city, city.NearestNode(spot)).Position - spot); }

double LengthOf(const CityLayout& city, const std::vector<int>& path)
{
	double length = 0.0;
	for (size_t n = 1; n < path.size(); ++n)
	{
		length += Length(At(city, path[n]).Position - At(city, path[n - 1]).Position);
	}
	return length;
}

/** Can one get there without using certain points? */
template <typename Forbidden>
bool Reaches(const CityLayout& city, int from, int to, Forbidden&& forbidden)
{
	std::vector<bool> seen(city.Nodes.size(), false);
	std::vector<int> open{from};
	seen[static_cast<size_t>(from)] = true;
	while (!open.empty())
	{
		const int node = open.back();
		open.pop_back();
		if (node == to)
		{
			return true;
		}
		for (const int next : At(city, node).Links)
		{
			if (!seen[static_cast<size_t>(next)] && !forbidden(At(city, next)))
			{
				seen[static_cast<size_t>(next)] = true;
				open.push_back(next);
			}
		}
	}
	return false;
}

bool Near(const NavNode& n, const Vec3& spot, double within)
{
	return std::fabs(n.Position.z - spot.z) < 170 && std::hypot(n.Position.x - spot.x, n.Position.y - spot.y) < within;
}

void Named(bool ok, const WayStop& stop, const char* what, int line)
{
	if (!ok)
	{
		std::printf("  %s:\n", stop.Name);
	}
	Expect(ok, what, line);
}
#define EXPECT_AT(stop, cond) Named((cond), (stop), #cond, __LINE__)

/** The walls are thinner than a stride: a way that is only checked now and then can lead through one. */
void TestNoWayThroughWalls(const CityLayout& city)
{
	BlockIndex index;
	index.Build(city.Blocks);
	int links = 0, through = 0;
	for (const NavNode& from : city.Nodes)
	{
		for (const int next : from.Links)
		{
			const Vec3 a = from.Position, b = city.Nodes[static_cast<size_t>(next)].Position;
			const int steps = std::max(static_cast<int>(std::hypot(b.x - a.x, b.y - a.y) / 3.0), 1);
			double z = a.z;
			bool hit = false;
			for (int i = 0; i <= steps && !hit; ++i)
			{
				const double t = static_cast<double>(i) / steps, x = Lerp(a.x, b.x, t), y = Lerp(a.y, b.y, t);
				index.FindGround(x, y, z - BlockIndex::StepUp, z + BlockIndex::StepUp, z);
				hit = index.SegmentBlocked(x, y, z + 100, z + 120);
			}
			++links;
			through += hit;
		}
	}
	std::printf("%d links, %d of them through a wall\n", links, through);
	EXPECT(links > 7500 && through == 0);
}

void TestTheWholeWay(const CityLayout& city)
{
	const int wake = city.NearestNode(city.Places.WakeUp);
	const std::vector<int> all = city.FindPath(wake, city.NearestNode(city.Way.back().Leave));
	EXPECT(!all.empty());
	BlockIndex index;
	index.Build(city.Blocks);
	double total = 0.0;
	int from = wake;
	for (const WayStop& stop : city.Way)
	{
		const int in = city.NearestNode(stop.Arrive), out = city.NearestNode(stop.Leave);
		EXPECT_AT(stop, GapTo(city, stop.Arrive) < 160);
		EXPECT_AT(stop, index.CanStand(stop.Arrive, 50.0)); // a new life must not begin wedged between rubble
		EXPECT_AT(stop, GapTo(city, stop.Leave) < 160);
		const std::vector<int> there = city.FindPath(from, in), through = city.FindPath(in, out);
		EXPECT_AT(stop, !there.empty());
		EXPECT_AT(stop, !through.empty());
		const double before = LengthOf(city, there), inside = LengthOf(city, through);
		std::printf("  %-16s storey %2d  %5.0f m to it, %4.0f m through, %zu crew, %zu supplies\n", stop.Name, stop.Storey, before / 100, inside / 100, stop.Crew.size(), stop.Supplies.size());
		total += before + inside;
		from = out;
		// The shortest way leads through every place.
		EXPECT_AT(stop, stop.Where == Region::Street || std::any_of(all.begin(), all.end(), [&](int n) { return Near(At(city, n), stop.Arrive, 500); }));
		EXPECT_AT(stop, std::any_of(all.begin(), all.end(), [&](int n) { return Near(At(city, n), stop.Leave, 500); }));
	}
	std::printf("  %.0f m in all, %.0f m at the shortest\n", total / 100, LengthOf(city, all) / 100);
	EXPECT(total > 90000 && total < 160000);
	EXPECT(city.Way.back().Where == Region::Street);
}

void TestNoWayRound(const CityLayout& city)
{
	const int street = city.NearestNode(city.Way.back().Leave);
	for (const WayStop& stop : city.Way)
	{
		if (stop.Where != Region::Birch && stop.Where != Region::Alder)
		{
			continue;
		}
		// Without the middle of its floor nobody gets down, so the floor has to be crossed.
		const bool crossed = stop.Storey != CityLayout::ListsStorey;
		const Vec3 middle = (stop.Arrive + stop.Leave) * 0.5;
		const auto onFloor = [&](const NavNode& n)
		{
			return n.Where == stop.Where && std::fabs(n.Position.z - middle.z) < 60 && Length(n.Position - stop.Arrive) > 330 && Length(n.Position - stop.Leave) > 330;
		};
		if (crossed)
		{
			EXPECT_AT(stop, !Reaches(city, city.NearestNode(stop.Arrive), street, onFloor));
		}
		if (Length(stop.Ways[0]) > 0.0)
		{
			for (int way = 0; way < 2; ++way)
			{
				EXPECT_AT(stop, GapTo(city, stop.Ways[way]) < 80);
				EXPECT_AT(stop, Reaches(city, city.NearestNode(stop.Arrive), city.NearestNode(stop.Leave), [&](const NavNode& n) { return Near(n, stop.Ways[way], 190); }));
			}
		}
	}
	// A hole in a floor would be a shortcut. A slab hangs down through the ones that are meant.
	BlockIndex index;
	index.Build(city.Blocks);
	const auto holes = [&](Region where, int k, double fromX)
	{
		int count = 0;
		for (double x = fromX; x < 1150; x += 100)
		{
			for (double y = -1150; y < 1150; y += 100)
			{
				const bool stairs = (x > -410 && x < 10 && y > -810 && y < -390) || (x > -10 && x < 410 && y > 390 && y < 810);
				const bool hangs = where == Region::Birch && ((k == CityLayout::FlatsStorey + 1 && y > 790 && x > -10 && x < 810) || (k == CityLayout::FlatsStorey && y < -790 && std::fabs(x) < 410) || (k == CityLayout::RestaurantStorey && y < -790 && x > -10 && x < 810));
				double ground = 0.0;
				const Vec3 at = city.FrameOf(where).ToWorld({x, y, 0});
				const bool stands = CityLayout::Stands(where, k, static_cast<int>((x + 1200) / 400), static_cast<int>((y + 1200) / 400));
				count += stands && !stairs && !hangs && !CityLayout::InLiftShaft(where, k, {x, y, 0}) && !index.FindGround(at.x, at.y, k * 360.0 - 60, k * 360.0 + 340, ground) ? 1 : 0;
			}
		}
		return count;
	};
	for (int k = CityLayout::RestaurantStorey; k < CityLayout::ListsStorey; ++k)
	{
		EXPECT(holes(Region::Birch, k, k > CityLayout::RestaurantStorey + 1 ? -1150 : -350) == 0);
	}
	EXPECT(holes(Region::Birch, CityLayout::RestaurantStorey - 1, -350) == 0);
	EXPECT(holes(Region::Birch, CityLayout::ServerStorey, -1100) == 0);
	for (const int k : {0, 1, 2, 3, 4, 5, 7})
	{
		EXPECT(holes(Region::Alder, k, -1150) == 0);
	}
}

/** Spots where an upright body is hidden from somebody and a lean shows him, at this distance or more. */
int LeaningSpots(const SightLines& sight, const BlockIndex& index, const CityLayout& city, const WayStop& stop, const Vec3& threat)
{
	int spots = 0;
	for (const NavNode& n : city.Nodes)
	{
		if (n.Where != stop.Where || std::fabs(n.Position.z - threat.z) > 330 || Length(n.Position - threat) < 250 || Length(n.Position - threat) > 1600)
		{
			continue;
		}
		bool found = false;
		for (int step = 0; step < 48 && !found; ++step)
		{
			const double angle = step % 8 * Pi / 4, reach = 35.0 * (step / 8);
			Vec3 feet = n.Position + Vec3{reach * std::cos(angle), reach * std::sin(angle), 0};
			if (!index.FindGround(feet.x, feet.y, feet.z - 60, feet.z + 60, feet.z) || !index.CanWalk(n.Position, feet) || sight.Clear(feet + Eye, threat + Chest) || sight.Clear(feet + Chest, threat + Eye))
			{
				continue;
			}
			for (const double side : {-1.0, 1.0})
			{
				LeanPose pose;
				pose.AngleDeg = side * LeanPose::FullLeanDeg;
				const Vec3 e = pose.Eye(0.0), way = Normalized(Vec3{threat.x - feet.x, threat.y - feet.y, 0});
				const Vec3 out = feet + Vec3{-way.y * e.y, way.x * e.y, e.z};
				found |= sight.Clear(feet + Eye, out) && sight.Clear(out, threat + Chest);
			}
		}
		spots += found ? 1 : 0;
	}
	return spots;
}

void TestCrew(const CityLayout& city)
{
	const SightLines sight(city);
	BlockIndex index;
	index.Build(city.Blocks);
	int all = 0;
	for (const WayStop& stop : city.Way)
	{
		EXPECT_AT(stop, stop.Crew.size() <= 3);
		EXPECT_AT(stop, (stop.Mood == Tension::Quiet) == stop.Crew.empty());
		all += static_cast<int>(stop.Crew.size());
		for (const CrewPost& post : stop.Crew)
		{
			const int here = city.NearestNode(post.Feet);
			EXPECT_AT(stop, GapTo(city, post.Feet) < 80 && index.CanStand(At(city, here).Position));
			for (const Vec3& to : {post.RoundsTo, post.Flank})
			{
				EXPECT_AT(stop, GapTo(city, to) < 80 && !city.FindPath(here, city.NearestNode(to)).empty());
			}
			EXPECT_AT(stop, Length(post.Feet - stop.Arrive) > 500);
			EXPECT_AT(stop, stop.Where == Region::Street || !sight.Clear(stop.Arrive + Eye, post.Feet + Eye)); // nobody shoots at a new life
			const int spots = LeaningSpots(sight, index, city, stop, post.Feet);
			std::printf("  %-14s %zu: %d spots to lean from\n", stop.Name, static_cast<size_t>(&post - stop.Crew.data()), spots);
			EXPECT_AT(stop, spots >= 3);
		}
	}
	EXPECT(all >= 20 && all <= 30);
	// It gets worse and it lets go again: never three hard places in a row, and quiet ones among them.
	int hard = 0, quiet = 0;
	for (const WayStop& stop : city.Way)
	{
		hard = stop.Mood >= Tension::Fight ? hard + 1 : 0;
		quiet += stop.Mood == Tension::Quiet ? 1 : 0;
		EXPECT_AT(stop, hard < 3);
	}
	EXPECT(quiet >= 4);
}

/**
 * The guard in the street has to be found at a glance by whoever comes along the way, from 20 m on, with something light behind him.
 * TestCrew does not ask that: it wants places from which he is hidden. A window counts as a wall here, because behind the
 * panes of a bus nobody is made out.
 */
void TestFoundAtAGlance(const CityLayout& city)
{
	const SightLines sight(city);
	const WayStop& stop = city.Way.back();
	const CrewPost& post = stop.Crew.front();
	std::vector<Vec3> steps;
	const std::vector<int> path = city.FindPath(city.NearestNode(stop.Arrive), city.NearestNode(stop.Leave));
	for (size_t n = 1; n < path.size(); ++n)
	{
		const Vec3 from = At(city, path[n - 1]).Position, way = At(city, path[n]).Position - from;
		for (double t = 0.0; t < 1.0; t += 50.0 / Length(way))
		{
			steps.push_back(from + way * t);
		}
	}
	const auto whole = [&](const Vec3& eye, const Vec3& feet)
	{
		const Vec3 side = Normalized(Vec3{eye.y - feet.y, feet.x - eye.x, 0}) * 18.0;
		return sight.Clear(eye, feet + Eye) && sight.Clear(eye, feet + Chest + side) && sight.Clear(eye, feet + Chest - side) && sight.Clear(eye, feet + Vec3{0, 0, 95});
	};
	const auto lightBehind = [&](const Vec3& eye, const Vec3& body)
	{
		const Vec3 way = Normalized(body - eye);
		for (const Fire& fire : city.Fires)
		{
			const Vec3 to = fire.Position + Vec3{0, 0, 0.6 * fire.Size} - eye;
			const double along = Dot(to, way);
			if (along > Length(body - eye) && along < 4000 && Length(to - way * along) < fire.Size * 1.5)
			{
				return true;
			}
		}
		const Block* first = nullptr;
		double nearest = 4000.0;
		for (const Block& b : city.Blocks)
		{
			if (b.When != Moment::Before && Length(b.Box.Origin - eye) < 4000.0 + Length(b.Half))
			{
				const double at = SightLines::Distance(b, eye, eye + way * 4000.0) * 4000.0;
				if (at < nearest)
				{
					nearest = at;
					first = &b;
				}
			}
		}
		return first && (first->Material == Surface::White || first->Material == Surface::Light || first->Material == Surface::WarmLight);
	};
	const auto look = [&](const char* name, const Vec3& feet, double seenShare, double litShare)
	{
		int all = 0, seen = 0, lit = 0;
		double first = 0.0;
		for (const Vec3& step : steps)
		{
			const double away = Length(step - feet);
			if (away < 500 || away > 2000)
			{
				continue;
			}
			++all;
			if (whole(step + Eye, feet))
			{
				++seen;
				first = std::max(first, away);
				lit += lightBehind(step + Eye, feet + Chest) ? 1 : 0;
			}
		}
		std::printf("  street guard %s: seen from %d of %d steps, first at %.0f m, light behind him %d times\n", name, seen, all, first / 100, lit);
		EXPECT(all > 20 && seen >= seenShare * all && first > 1900 && lit >= litShare * all);
	};
	look("at his post", post.Feet, 0.85, 0.4);
	look("on his rounds", post.RoundsTo, 0.85, 0.0);
	// From where the player starts there is a clear line, but he is far enough away.
	EXPECT(whole(stop.Arrive + Eye, post.Feet) && Length(stop.Arrive - post.Feet) > 1800);
}

/** Walks the shortest way and asks at every point where the story thinks the player is. */
void TestProgress(const CityLayout& city)
{
	const std::vector<WayStop>& way = city.Way;
	const std::vector<int> path = city.FindPath(city.NearestNode(city.Places.WakeUp), city.NearestNode(way.back().Leave));
	int current = -1;
	size_t seen = 0;
	for (const int n : path)
	{
		const NavNode& node = city.Nodes[static_cast<size_t>(n)];
		const int next = ReachedStop(way, current, node.Where, node.Storey);
		EXPECT(next >= current);
		if (next != current)
		{
			// The new life starts on this very floor, not somewhere the player has yet to get to.
			const WayStop& stop = way[static_cast<size_t>(next)];
			EXPECT_AT(stop, next == current + 1);
			EXPECT_AT(stop, node.Storey == stop.Storey);
			++seen;
		}
		current = next;
	}
	EXPECT(seen == way.size());
	EXPECT(current == static_cast<int>(way.size()) - 1);
	for (size_t i = 0; i < way.size(); ++i)
	{
		const NavNode& start = city.Nodes[static_cast<size_t>(city.NearestNode(way[i].Arrive))];
		EXPECT_AT(way[i], ReachedStop(way, static_cast<int>(i) - 1, start.Where, start.Storey) == static_cast<int>(i));
		const int wanderers = WanderersWanted(way, static_cast<int>(i), way[i].Where, way[i].Storey);
		EXPECT_AT(way[i], way[i].Mood == Tension::Quiet || way[i].Where == Region::Street ? wanderers == 0 : wanderers > 0);
	}
	EXPECT(WanderersWanted(way, -1, Region::Birch, CityLayout::BirchStoreys) == 2 && WanderersWanted(way, 0, Region::Birch, CityLayout::ListsStorey - 1) == 1);
}

void TestTally()
{
	Tally tally;
	tally.Watch(WeaponId::Glock17, 18);
	tally.Watch(WeaponId::Glock17, 17);
	tally.Watch(WeaponId::Glock17, 18); // reloaded
	tally.Watch(WeaponId::M870, 7);     // another gun is not eleven shots
	tally.Watch(WeaponId::M870, 6);
	tally.Forget();
	tally.Watch(WeaponId::M870, 2);
	EXPECT(tally.Shots() == 2);
	tally.Hit();
	EXPECT(tally.Hits() == 1);
	tally.Hit();
	tally.Hit();
	EXPECT(tally.Hits() == 2);
}

void TestSupplies(const CityLayout& city)
{
	BlockIndex index;
	index.Build(city.Blocks);
	SupplyBag bag;
	bool owned[static_cast<int>(WeaponId::Count)] = {};
	owned[static_cast<int>(WeaponId::Glock17)] = true;
	const auto usable = [&]
	{
		int most = 0;
		for (const WeaponId gun : {WeaponId::Glock17, WeaponId::M870, WeaponId::M4A1, WeaponId::AKM})
		{
			most += owned[static_cast<int>(gun)] ? bag.Rounds(gun) : 0;
		}
		return most;
	};
	for (const WayStop& stop : city.Way)
	{
		for (const Supply& s : stop.Supplies)
		{
			// Within reach of an arm from where one can walk.
			bool reached = false;
			for (const NavNode& n : city.Nodes)
			{
				if (reached || n.Where != stop.Where || Length(n.Position - s.Position) > 500 || std::fabs(n.Position.z - s.Position.z) > 200)
				{
					continue;
				}
				for (int step = 0; step < 24 && !reached; ++step)
				{
					const double angle = step % 8 * Pi / 4, reach = 45.0 * (step / 8 + 1);
					Vec3 feet{s.Position.x + reach * std::cos(angle), s.Position.y + reach * std::sin(angle), n.Position.z};
					reached = index.FindGround(feet.x, feet.y, s.Position.z - 160, s.Position.z + 25, feet.z) && index.CanStand(feet) && index.CanWalk(n.Position, feet);
				}
			}
			if (!reached)
			{
				std::printf("  out of reach: kind %d of %s\n", static_cast<int>(s.Kind), stop.Name);
			}
			EXPECT_AT(stop, reached);
			double under = 0.0;
			EXPECT_AT(stop, index.FindGround(s.Position.x, s.Position.y, s.Position.z - 6, s.Position.z + 6, under)); // it lies on something
			bag.Add(s);
			if (s.Kind == SupplyKind::Weapon)
			{
				owned[static_cast<int>(s.Gun)] = true;
				bag.AddRounds(s.Gun, s.Count);
			}
		}
		// Somebody who misses three times out of four still gets through, without a single gun from the dead.
		const int needed = 7 * static_cast<int>(stop.Crew.size());
		if (usable() < needed)
		{
			std::printf("  %s: %d rounds for %d\n", stop.Name, usable(), needed);
		}
		EXPECT_AT(stop, usable() >= needed);
		const int before = usable();
		int left = needed;
		for (const WeaponId gun : {WeaponId::Glock17, WeaponId::M870, WeaponId::M4A1, WeaponId::AKM})
		{
			left -= owned[static_cast<int>(gun)] ? bag.TakeRounds(gun, left) : 0;
		}
		std::printf("  %-16s %2d rounds, %2d of them needed\n", stop.Name, before, needed);
		EXPECT_AT(stop, usable() <= 75); // and is never rich
	}
	EXPECT(owned[static_cast<int>(WeaponId::M870)] && owned[static_cast<int>(WeaponId::M4A1)] && owned[static_cast<int>(WeaponId::AKM)]);
}

void TestBag()
{
	SupplyBag bag;
	bag.Add({SupplyKind::Rounds, {}, WeaponId::Glock17, 17});
	EXPECT(bag.Rounds(WeaponId::MP5A3) == 17); // the same cartridge
	EXPECT(bag.TakeRounds(WeaponId::MP5A3, 30) == 17 && bag.TakeRounds(WeaponId::Glock17, 1) == 0);
	bag.AddRounds(WeaponId::AKM, 500);
	EXPECT(bag.Rounds(WeaponId::AKM) == SupplyBag::MostRounds && bag.Rounds(WeaponId::M4A1) == 0);
	EXPECT(!bag.TakeBandage());
	bag.Add({SupplyKind::Bandage, {}, WeaponId::Count, 1});
	EXPECT(bag.Bandages() == 1 && bag.TakeBandage() && !bag.TakeBandage());
}
/** One pushes past loose rods. Whatever carries, closes or covers something stays solid. */
void TestRodsGiveWay(const CityLayout& city)
{
	int rods = 0;
	for (const Block& b : city.Blocks)
	{
		if (GivesWay(b))
		{
			++rods;
			EXPECT(b.Prop >= 0 && b.Material == Surface::Steel);
			// Never as wide as a hand in two directions: nobody could stand on it or hide behind it.
			EXPECT((b.Half.x < 2.2) + (b.Half.y < 2.2) + (b.Half.z < 2.2) >= 2);
		}
	}
	EXPECT(rods > 50);
	Block rod;
	rod.Half = {140, 1.6, 1.6};
	rod.Material = Surface::Steel;
	EXPECT(!GivesWay(rod)); // drawn as the box it is
	rod.Prop = 1;
	EXPECT(GivesWay(rod));
	rod.Half = {140, 1.6, 20};
	EXPECT(!GivesWay(rod));
	rod.Half = {140, 5, 5};
	EXPECT(!GivesWay(rod));
	std::printf("  %d rods one can push past\n", rods);
}

/** Ten steps to a flight, none of them missing. */
void TestEveryStep(const CityLayout& city)
{
	std::vector<Vec3> steps;
	for (const Block& b : city.Blocks)
	{
		if (b.When != Moment::Before && b.Material == Surface::Concrete && std::fabs(b.Half.x - 14) < 0.1 && std::fabs(b.Half.y - 94) < 0.1 && std::fabs(b.Half.z - 18) < 0.1)
		{
			steps.push_back(b.Box.Origin);
		}
	}
	int ends = 0;
	for (const Vec3& a : steps)
	{
		int beside = 0;
		for (const Vec3& b : steps)
		{
			beside += std::fabs(Length(a - b) - std::sqrt(28.0 * 28.0 + 18.0 * 18.0)) < 0.5;
		}
		EXPECT(beside == 1 || beside == 2);
		ends += beside == 1;
	}
	EXPECT(ends > 0 && steps.size() == static_cast<size_t>(ends) * 5);
	std::printf("  %d flights, %zu steps\n", ends / 2, steps.size());
}

/** One looks from the top of the lift shaft to its bottom, and nobody walks into it. */
void TestLiftShaft(const CityLayout& city)
{
	using Well = CityLayout::LiftWell;
	BlockIndex index;
	index.Build(city.Blocks);
	const Vec3 middle = city.FrameOf(Region::Birch).ToWorld({Well::Doors[1], (Well::Front + Well::Back) * 0.5, 0});
	const double top = (CityLayout::BirchStoreys - 1) * CityLayout::StoreyHeight + 150.0;
	double low = top;
	while (low > 0.0 && !index.SegmentBlocked(middle.x, middle.y, low - 30.0, low))
	{
		low -= 30.0;
	}
	std::printf("the lift shaft is open from %.0f m down to %.0f m, %zu doors\n", top / 100.0, low / 100.0, city.LiftDoors.size());
	EXPECT(low < 500.0);
	EXPECT(city.LiftDoors.size() >= 5);
	EXPECT(std::none_of(city.Nodes.begin(), city.Nodes.end(), [&](const NavNode& n) { return n.Where == Region::Birch && CityLayout::InLiftShaft(n.Where, n.Storey, city.FrameOf(n.Where, n.Storey).ToLocal(n.Position)); }));
}

/** Boards or carpet over a hole would look like a floor that one falls through. */
void TestNoFloorOverHoles(const CityLayout& city)
{
	int hanging = 0;
	for (const Region where : {Region::Alder, Region::Birch, Region::Wreck})
	{
		for (int k = 1; k < CityLayout::BirchStoreys; ++k)
		{
			if (where != Region::Birch && k >= CityLayout::WreckStoreys) { break; }
			const Frame& f = city.FrameOf(where, k);
			const double floor = k * CityLayout::StoreyHeight;
			std::vector<const Block*> below;
			for (const Block& b : city.Blocks)
			{
				const Vec3 p = f.ToLocal(b.Box.Origin);
				if (b.When != Moment::Before && p.z > floor - 60 && p.z < floor + 40 && std::fabs(p.x) < 2000 && p.y > -2000 && p.y < 3600) { below.push_back(&b); }
			}
			int here = 0;
			for (const Lining& l : city.Linings)
			{
				const Vec3 p = f.ToLocal(l.Box.Origin);
				if (std::fabs(p.z - floor) > 6 || std::fabs(p.x) > 1250 || p.y < -1250 || p.y > 2850 || l.Half.z > std::min(l.Half.x, l.Half.y) || std::fabs(Dot(l.Box.Z, f.Z)) < 0.99) { continue; }
				for (double x = 25 - l.Half.x; x < l.Half.x; x += 50)
				{
					for (double y = 25 - l.Half.y; y < l.Half.y; y += 50)
					{
						const Vec3 at = l.Box.ToWorld({x, y, 0});
						here += std::none_of(below.begin(), below.end(), [&](const Block* b)
						{
							const Vec3 q = b->Box.ToLocal(at);
							return std::fabs(q.x) < b->Half.x + 2 && std::fabs(q.y) < b->Half.y + 2 && std::fabs(q.z) < b->Half.z + 4;
						}) ? 1 : 0;
					}
				}
			}
			if (here > 0) { std::printf("  %d storey %d: %d pieces of floor lie over a hole\n", static_cast<int>(where), k, here); }
			hanging += here;
		}
	}
	EXPECT(hanging == 0);
}
}

int main()
{
	const CityLayout city;
	std::printf("%zu blocks, %zu points, %zu fires\n", city.Blocks.size(), city.Nodes.size(), city.Fires.size());
	EXPECT(city.Blocks.size() < 46000);
	TestNoWayThroughWalls(city);
	TestTheWholeWay(city);
	TestNoWayRound(city);
	TestCrew(city);
	TestFoundAtAGlance(city);
	TestProgress(city);
	TestTally();
	TestSupplies(city);
	TestBag();
	TestRodsGiveWay(city);
	TestEveryStep(city);
	TestLiftShaft(city);
	TestNoFloorOverHoles(city);
	return Report();
}
