// The fight that is not ours: the company's own guards against the invaders, somewhere else in the towers.
// It follows the story: a dull knock far below at the start, then nearer and louder, twice silent, and all around at the end.
#pragma once

#include <algorithm>
#include <cmath>

#include "CityLayout.h"

namespace PeakCore
{
/** How hard they fight and where, for somebody at that place. */
struct FightStage
{
	double Strength = 0.0; // 0 is silence, 10 the loudest moment of the game
	Region Where = Region::Alder;
	int Storey = 0; // their floor, for the direction
};

/**
 * One line for each part of the way down, from the list "The other fight" in the story. Change a number here and it is changed.
 * From is the highest storey of the part; it goes on down to the next line of the same tower.
 */
struct FightPart
{
	Region Ours;
	int From;
	FightStage Theirs;
};

inline FightStage FightAt(Region ours, int storey)
{
	static constexpr FightPart Parts[] = {
		{Region::Birch, 99, {1.0, Region::Alder, 10}},  // wake-up: it could be a door
		{Region::Birch, 26, {2.0, Region::Alder, 10}},  // the numbered chairs
		{Region::Birch, 23, {1.0, Region::Alder, 10}},  // hotel
		{Region::Birch, 21, {3.0, Region::Alder, 10}},  // flats
		{Region::Birch, 18, {4.0, Region::Alder, 10}},  // restaurant and clinic: two sides that answer each other
		{Region::Wreck, 99, {5.0, Region::Alder, 10}},  // the city and the radio
		{Region::Wreck, 16, {7.0, Region::Alder, 11}},  // school, gym, bar: the last stand of the lab's guards
		{Region::Alder, 99, {0.0, Region::Alder, 10}},  // nobody fights any more
		{Region::Alder, 10, {2.0, Region::Alder, 7}},   // the lab: single shots deep in the shaft
		{Region::Alder, 9, {5.0, Region::Wreck, 6}},    // shaft and crack
		{Region::Wreck, 12, {7.0, Region::Wreck, 6}},   // number seven: through the floor under our feet
		{Region::Wreck, 7, {10.0, Region::Wreck, 4}},   // the tower moves
		{Region::Wreck, 3, {3.0, Region::Street, 0}}};  // everybody runs
	FightStage found = {3.0, Region::Street, 0}; // the street
	int nearest = 1000;
	for (const FightPart& part : Parts)
	{
		if (part.Ours == ours && storey <= part.From && part.From < nearest)
		{
			nearest = part.From;
			found = part.Theirs;
		}
	}
	return found;
}

/** Which tower somebody is in, and on which floor. The folded one has two parts that lean differently. */
inline FightStage FightAt(const CityLayout& city, const Vec3& world)
{
	constexpr double Storey = CityLayout::StoreyHeight;
	const auto floorOf = [](double z) { return static_cast<int>(std::floor((z + 20.0) / Storey)); };
	const Region tower = city.TowerAt(world);
	if (tower == Region::Birch || tower == Region::Alder)
	{
		return FightAt(tower, floorOf(city.FrameOf(tower).ToLocal(world).z));
	}
	for (const bool lower : {true, false})
	{
		const Vec3 p = city.FrameOf(Region::Wreck, lower ? 0 : CityLayout::WreckStoreys).ToLocal(world);
		const int k = floorOf(p.z);
		const bool inside = std::max(std::fabs(p.x), std::fabs(p.y)) < CityLayout::HalfWidth + 100.0;
		if (inside && (lower ? k >= 0 && k <= CityLayout::WreckBreak : k > CityLayout::WreckBreak && k <= CityLayout::WreckStoreys))
		{
			return FightAt(Region::Wreck, k);
		}
	}
	return FightAt(Region::Street, 0);
}

/** When which side shoots. They fight in rounds: some shots, an answer, then nothing for a while. */
class OtherFight
{
public:
	enum class Event { None, Guards, Invaders, Grenade }; // the guards fire calm pairs, the invaders long bursts

	explicit OtherFight(uint64_t seed) : Rng(seed), Wait(Rng.Range(15.0, 30.0)) {}

	/** Nobody shoots for so long, not even in the middle of a round. */
	void Pause(double seconds)
	{
		Left = 0;
		Wait = std::max(Wait, seconds);
	}

	Event Update(double dt, double strength)
	{
		const double power = Clamp(strength / 10.0, 0.0, 1.0);
		if (strength <= 0.0)
		{
			Pause(6.0);
			return Event::None;
		}
		if (power > Before + 0.15)
		{
			Wait = std::min(Wait, 8.0); // the next part begins before the player has run through it
		}
		Before = power;
		Wait -= dt;
		if (Wait > 0.0)
		{
			return Event::None;
		}
		if (Left <= 0)
		{
			Left = power < 0.15 ? 1 : 2 + Rng.Index(1 + static_cast<int>(12.0 * power));
			Invaders = Rng.Chance(0.6);
		}
		const bool grenade = power > 0.55 && Rng.Chance(0.10 * power);
		const Event now = grenade ? Event::Grenade : Invaders ? Event::Invaders : Event::Guards;
		Invaders = !Invaders || Rng.Chance(0.2);
		--Left;
		if (Left > 0)
		{
			Wait = Rng.Range(0.5, 1.2) + Rng.Unit() * Lerp(4.0, 0.7, power); // the harder they fight, the more they talk over each other
		}
		else
		{
			const double pause = 50.0 * std::pow(1.0 - 0.93 * power, 1.6);
			Wait = Rng.Range(0.6, 1.5) * pause + 1.0;
		}
		return now;
	}

	/** At the ear, before the walls around the player. */
	static double Volume(double strength) { return Lerp(0.26, 0.62, Clamp(strength / 10.0, 0.0, 1.0)); }
	/** What the floors between leave of it: from a knock that could be a door to shots on the same floor. */
	static double CutoffHz(double strength) { return 320.0 * std::pow(15.0, Clamp(strength / 10.0, 0.0, 1.0)); }

private:
	Random Rng;
	double Wait, Before = 0.0;
	int Left = 0; // rounds to come in this exchange
	bool Invaders = false;
};
}
