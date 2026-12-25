// The light and smoke of fires, which of them are drawn, and the shock of a blast far away.
#include "Check.h"
#include "Fires.h"
#include "Tactics.h"

#include <algorithm>

using namespace PeakCore;

namespace
{
void Shine()
{
	for (const double radius : {35.0, 55.0, 90.0})
	{
		const FireShine shine = ShineOf(radius);
		// What it was: by the square of the distance, in candela.
		const double candela = std::pow(radius / 50.0, 1.3) * 45.0, metres = 3.0;
		const double before = candela / (metres * metres), now = FireLightAt(shine, metres * 100.0);
		std::printf("radius %.0f: %.1f beside it, %.2f at %.0f m (was %.2f)\n", radius, FireLightAt(shine, 50.0), now, metres, before);
		EXPECT(FireLightAt(shine, 50.0) < CeilingLamp.Brightness); // no brighter than a lamp, even on a wall beside it
		EXPECT(now > 0.75 * before && now < 1.8 * before);
		EXPECT(FireLightAt(shine, shine.Reach) == 0.0);
	}
	for (const double radius : {35.0, 55.0, 90.0, 350.0})
	{
		EXPECT(std::fabs(ShineOf(radius).Reach - LightField::FireReach(radius)) < 1.0); // drawn as far as the rules say
	}
	EXPECT(FireLightAt(ShineOf(350.0), 2300.0) < 0.1); // from a roof down to the street
}

/** Down in the street, where the player walks round them, no flame hangs in the air. */
void Ground(const CityLayout& city)
{
	int street = 0;
	for (const Fire& fire : city.Fires)
	{
		if (fire.Position.z < -50.0 || fire.Position.z > 200.0)
		{
			continue;
		}
		++street;
		const bool held = fire.Position.z < 10.0 || std::any_of(city.Blocks.begin(), city.Blocks.end(), [&](const Block& b)
		{
			const Vec3 at = b.Box.ToLocal(fire.Position - Vec3{0, 0, 10});
			return b.When != Moment::Before && std::fabs(at.x) <= b.Half.x && std::fabs(at.y) <= b.Half.y && std::fabs(at.z) <= b.Half.z;
		});
		EXPECT(held);
	}
	EXPECT(street > 10);
}

void Smoke(const CityLayout& city)
{
	int rooms = 0, open = 0;
	for (const Fire& fire : city.Fires)
	{
		const double room = RoomAbove(city, fire.Position, 2600.0);
		const Plume plume = PlumeOf(fire.Size, room);
		EXPECT(room > 0.0 && plume.Height >= 60.0 && plume.Width > 0.0);
		if (fire.Size < BigFire && plume.Height < 500.0)
		{
			++rooms;
			EXPECT(plume.Foot + plume.Height <= std::max(room, plume.Foot + 60.0) + 0.1); // not through the ceiling
		}
		else
		{
			++open;
		}
	}
	std::printf("%d fires in rooms, %d in the open\n", rooms, open);
	EXPECT(rooms > 40 && open > 10);
	EXPECT(RoomAbove(city, {650.0, 0.0, 60000.0}, 2600.0) == 2600.0);
}

/** Flames stay in the room they burn in, from wherever one looks at them. */
void Cards(const CityLayout& city)
{
	const auto stands = [&city](const Vec3& at, const Vec3& foot)
	{
		return std::any_of(city.Blocks.begin(), city.Blocks.end(), [&](const Block& b)
		{
			const auto inside = [&b](const Vec3& point)
			{
				const Vec3 local = b.Box.ToLocal(point);
				return std::fabs(local.x) < b.Half.x && std::fabs(local.y) < b.Half.y && std::fabs(local.z) < b.Half.z;
			};
			return b.When != Moment::Before && b.Material != Surface::Ember && inside(at) && !inside({foot.x, foot.y, at.z});
		});
	};
	int ends = 0, cut = 0, bare = 0, debris = 0;
	for (size_t n = 0; n < city.Fires.size(); ++n)
	{
		const Fire& fire = city.Fires[n];
		const FireRoom room = RoomOf(city, fire);
		debris += room.Debris ? 1 : 0;
		EXPECT(room.Above == RoomAbove(city, fire.Position, 2600.0));
		for (int step = 0; step < 8; ++step)
		{
			const double across = step * Pi / 4.0 + 0.2;
			const Vec3 side{std::cos(across), std::sin(across), 0.0}, front{std::sin(across), -std::cos(across), 0.0};
			for (int number = 0; number < MostCards; ++number)
			{
				const FireCard card = FlameOf(fire.Size, room, static_cast<double>(n) * 7.31, number, across);
				const SheetFacts& facts = FactsOf(card.Sheet);
				EXPECT(card.Width > 0.0 && card.Height > 0.0 && std::fabs(card.Start) > 0.0 && std::fabs(card.Start) < 1.0 && card.Pace > 0.2);
				EXPECT(card.Width / card.Height < 1.7 * facts.Width / facts.Height); // spread a little under a ceiling, never squashed flat
				EXPECT(number != 0 || std::fabs(card.Front) < 1.0e-9);
				const FireCard plain = FlameOf(fire.Size, FireRoom{2600.0, [] { std::array<double, FireRoom::Ways> far{}; far.fill(FireElbow); return far; }(), false}, static_cast<double>(n) * 7.31, number, across);
				for (const double end : {-0.9, 0.9})
				{
					const auto at = [&](const FireCard& c) { return fire.Position + side * (c.Side + end * FlameShare * c.Width) + front * c.Front + Vec3{0.0, 0.0, 45.0}; };
					++ends;
					cut += stands(at(card), fire.Position) ? 1 : 0;
					bare += stands(at(plain), fire.Position) ? 1 : 0;
				}
			}
		}
		const Plume plume = PlumeOf(fire.Size, room.Above);
		const FireCard smoke = SmokeOf(plume, 3.0);
		EXPECT(smoke.Height == plume.Height && smoke.Up == plume.Foot && (smoke.Sheet == FireSheet::Room) == (plume.Height <= LowRoom));
	}
	std::printf("%d of %d ends of flames stand in a wall or a box, %d if they did not make way; %d fires on debris\n", cut, ends, bare, debris);
	EXPECT(cut < ends / 50 && debris > 5);
}

/** The lamp of a fire follows the flames one sees. */
void Beats()
{
	for (int sheet = 0; sheet < 3; ++sheet)
	{
		double sum = 0.0, height = 0.0, step = 0.0, low = 9.0, high = 0.0;
		for (int n = 0; n < FirePictures; ++n)
		{
			const FireBeat &a = FireBeats[sheet][n], &b = FireBeats[sheet][(n + 1) % FirePictures];
			sum += static_cast<double>(a.Power);
			height += static_cast<double>(a.Middle);
			step = std::max(step, static_cast<double>(std::fabs(b.Power - a.Power)));
			low = std::min(low, static_cast<double>(a.Power));
			high = std::max(high, static_cast<double>(a.Power));
			EXPECT(a.Middle > 0.5f && a.Middle < 2.0f && a.Power > 0.3f && a.Power < 2.0f);
		}
		std::printf("%s: light between %.2f and %.2f, %.2f at most from picture to picture\n", FactsOf(static_cast<FireSheet>(sheet)).Asset, low, high, step);
		EXPECT(std::fabs(sum / FirePictures - 1.0) < 0.01 && std::fabs(height / FirePictures - 1.0) < 0.01 && step < 0.2); // the last picture leads to the first like any other
	}
	FireCard card;
	card.Sheet = FireSheet::Strong;
	card.Start = -0.4;
	EXPECT(BeatOf(card, 0.0).Power == BeatOf(card, FirePictures / FactsOf(card.Sheet).Rate).Power);
}

void FireSparks()
{
	int flying = 0, seen = 0;
	for (int number = 0; number < 40; ++number)
	{
		FireSpark last;
		for (double time = 0.0; time < 20.0; time += 0.01)
		{
			const FireSpark spark = SparkOf(7.31, number, time, 60.0, 180.0);
			++seen;
			flying += spark.Size > 0.0 ? 1 : 0;
			EXPECT(spark.Size >= 0.0 && spark.Size <= 1.0);
			EXPECT(spark.Size == 0.0 || (spark.At.z < 180.0 && spark.At.z > 0.0 && Length(spark.Speed) < 900.0));
			EXPECT(spark.Size == 0.0 || last.Size < 0.1 || Length(spark.At - last.At) < 9.0); // none jumps while it glows
			last = spark;
		}
	}
	std::printf("%d%% of the sparks glow\n", flying * 100 / seen);
	EXPECT(flying > seen / 5);
}

void Slots(const CityLayout& city)
{
	FireRoster roster;
	std::vector<double> gaps(city.Fires.size());
	int most = 0, moves = 0;
	int before[FireSlots];
	std::fill(std::begin(before), std::end(before), -1);
	for (int step = 0; step < 4000; ++step)
	{
		// Down through all three towers and across the street.
		const Vec3 eye{600.0 - step * 1.5, -4000.0 + step * 1.2 + 900.0 * std::sin(step * 0.01), 10600.0 - step * 2.6};
		int drawn = 0;
		for (size_t n = 0; n < gaps.size(); ++n)
		{
			gaps[n] = city.Fires[n].Size >= BigFire ? -1.0 : Length(city.Fires[n].Position - eye);
		}
		roster.Choose(gaps);
		for (int slot = 0; slot < FireSlots; ++slot)
		{
			const int fire = roster.FireIn(slot);
			drawn += fire >= 0 ? 1 : 0;
			moves += fire != before[slot] ? 1 : 0;
			before[slot] = fire;
			EXPECT(fire < 0 || roster.SlotOf(fire) == slot); // nobody twice
		}
		most = std::max(most, drawn);
		for (size_t n = 0; n < gaps.size(); ++n)
		{
			// Whatever burns close by or on the skyline is there.
			EXPECT(gaps[n] > 2000.0 || roster.SlotOf(static_cast<int>(n)) >= 0);
		}
	}
	std::printf("at most %d fires drawn, %d changes on the way\n", most, moves);
	EXPECT(most <= FireSlots && moves < 400);
}

void Tremor()
{
	int shocks = 0;
	double last = -1.0, lowest = 1.0;
	for (double time = 0.0; time < 3600.0; time += 0.016)
	{
		double slot = 0.0;
		const double age = TremorAge(time, FlashSiteCount, slot);
		if (age >= 0.0)
		{
			// It comes after its flash, never without one.
			double flashSlot = 0.0;
			EXPECT(FlashStart(time - ThunderDelay, FlashSiteCount, flashSlot) >= 0.0 && flashSlot == slot);
			EXPECT(DistantSite(slot) >= 0 && DistantSite(slot) < FlashSiteCount);
			shocks += slot != last ? 1 : 0;
			last = slot;
		}
		const double power = PowerInTremor(age);
		EXPECT(power >= 0.35 && power <= 1.0); // a guard stays visible
		EXPECT(age >= 0.0 || power == 1.0);
		lowest = std::min(lowest, power);
	}
	std::printf("%d shocks in an hour, power down to %.2f\n", shocks, lowest);
	EXPECT(shocks > 40 && shocks < 80 && lowest < 0.6);
	EXPECT(PowerInTremor(TremorSeconds - 0.01) > 0.99); // no jump at the end
}
}

int main()
{
	const CityLayout city;
	Shine();
	Ground(city);
	Smoke(city);
	Cards(city);
	Beats();
	FireSparks();
	Slots(city);
	Tremor();
	return Report();
}
