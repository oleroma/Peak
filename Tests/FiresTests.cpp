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
		const Vec3 eye{3690.0 - step * 1.5, 900.0 * std::sin(step * 0.01), 10600.0 - step * 2.6};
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
	Slots(city);
	Tremor();
	return Report();
}
