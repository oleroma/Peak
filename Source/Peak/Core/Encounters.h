// What waits for the player on the way down: where the crew stands, what lies about and where a new life starts.
// Plain data and the rules to read it. CityLayout fills it in, because it knows where the walls are.
#pragma once

#include <algorithm>
#include <vector>

#include "Ballistics.h"
#include "Weapons.h"

namespace PeakCore
{
enum class Region : uint8_t { Street, Alder, Birch, Wreck, Bridge, Count };

/** One of the crew, as he is when the player gets there. All spots are on the floor. */
struct CrewPost
{
	Vec3 Feet;
	Vec3 LookAt;
	Vec3 RoundsTo; // the other end of his walk. The same as Feet for somebody who stands still
	Vec3 Flank;    // the way round to the player's back, for whoever is not the one being shot at
	WeaponId Gun;
};

/** The men who run up the stairs after the first shot. Whoever keeps dying to them meets fewer, later, and in the end none: nobody gets stuck on the first stairs. */
struct FirstSquad
{
	static constexpr int Size = 3;

	/** Who still comes in the next life. Left is who has not been shot yet, deaths counts this one too. */
	static constexpr int Comes(int left, int deaths)
	{
		return std::min(left, deaths < 2 ? Size : deaths < 3 ? 2 : deaths < 5 ? 1 : 0);
	}
	/** Seconds longer than the first time until they come, to find a corner. */
	static constexpr double Waits(int deaths)
	{
		return std::min(4.0 + 3.0 * std::max(deaths - 1, 0), 12.0);
	}
	/** Whether they come at all. Who has taken the stairs already would run into all three on the steps, at arm's length and without a corner. */
	static constexpr bool Meets(double feet, double floor)
	{
		return feet > floor - 100.0;
	}
};

enum class SupplyKind : uint8_t { Rounds, Bandage, Weapon };

struct Supply
{
	SupplyKind Kind;
	Vec3 Position; // where it lies, on a table or on the floor
	WeaponId Gun;  // the weapon it is or fits
	int Count;     // cartridges, bandages, or the cartridges in the weapon
};

/** Quiet places are for looking round. Nobody comes there but those who are already after the player. */
enum class Tension : uint8_t { Quiet, Uneasy, Fight, Worst };

/** A place on the way down, in the order of the way. Reaching it is a checkpoint. */
struct WayStop
{
	const char* Name; // for logs and tests, never shown
	const char* Goal; // what to do, without a reason
	Region Where;
	int Storey;
	Tension Mood;
	Vec3 Arrive; // a new life starts here
	Vec3 LookAt;
	Vec3 Leave;
	Vec3 Ways[2]; // a spot on each of the two ways through. Zero where there is only one
	std::vector<CrewPost> Crew;
	std::vector<Supply> Supplies;
	Vec3 Up;     // out of the floor, which is steep in the fallen tower
	bool bFromBelow = false; // one climbs up to it, so the storeys below do not count as having got there
};

/** The place the way has got to, from the storey the player is on. It never goes back. Before the first place it is -1. */
inline int ReachedStop(const std::vector<WayStop>& way, int current, Region where, int storey)
{
	for (int i = static_cast<int>(way.size()) - 1; i > current; --i)
	{
		const WayStop& stop = way[static_cast<size_t>(i)];
		if (stop.Where == where && (stop.bFromBelow ? storey == stop.Storey : storey <= stop.Storey)) // below it counts too, for whoever fell past it
		{
			return i;
		}
	}
	return current;
}

/** How many opponents there may be before somebody new wanders in. Those who wait at a place count too. */
inline int WanderersWanted(const std::vector<WayStop>& way, int current, Region where, int storey)
{
	if (current < 0)
	{
		return 2; // the top floors, after the alarm
	}
	const WayStop& stop = way[static_cast<size_t>(current)];
	if (stop.Where == Region::Street)
	{
		return 0; // the last stretch gets quieter
	}
	if (stop.Where != where || stop.Storey != storey)
	{
		return 1; // on the stairs between two places nobody is safe
	}
	return stop.Mood == Tension::Quiet ? 0 : stop.Mood == Tension::Uneasy ? 1 : 2;
}

/** What the last screen says about the way down. */
class Tally
{
public:
	double Seconds = 0.0;
	int Deaths = 0;

	/** Cartridges in the player's gun, every frame. A gun that was just changed or refilled says nothing. */
	void Watch(WeaponId gun, int rounds)
	{
		if (gun == Gun && rounds < Rounds)
		{
			ShotCount += Rounds - rounds;
		}
		Gun = gun;
		Rounds = rounds;
	}
	/** A new body comes with full guns. */
	void Forget() { Gun = WeaponId::Count; }
	void Hit() { ++HitCount; }
	int Shots() const { return ShotCount; }
	/** One shell can hit two people, but more hits than shots would look like a mistake. */
	int Hits() const { return std::min(HitCount, ShotCount); }

private:
	WeaponId Gun = WeaponId::Count;
	int Rounds = 0, ShotCount = 0, HitCount = 0;
};

enum class Caliber : uint8_t { Rifle556, Rifle762, Pistol9, Shells, Count };

inline Caliber CaliberOf(WeaponId gun)
{
	switch (gun)
	{
	case WeaponId::M4A1: return Caliber::Rifle556;
	case WeaponId::AKM: return Caliber::Rifle762;
	case WeaponId::M870: return Caliber::Shells;
	default: return Caliber::Pistol9; // the MP5 eats what the pistol eats
	}
}

/** What the player carries besides what is in the guns. */
class SupplyBag
{
public:
	/** Nobody carries more than this. */
	static constexpr int MostRounds = 90, MostBandages = 4;

	void Add(const Supply& found)
	{
		if (found.Kind == SupplyKind::Bandage)
		{
			BandageCount = std::min(BandageCount + found.Count, MostBandages);
		}
		else if (found.Kind == SupplyKind::Rounds)
		{
			AddRounds(found.Gun, found.Count);
		}
	}
	void AddRounds(WeaponId gun, int count)
	{
		int& rounds = Loose[static_cast<int>(CaliberOf(gun))];
		rounds = std::min(rounds + count, MostRounds);
	}
	int Rounds(WeaponId gun) const { return Loose[static_cast<int>(CaliberOf(gun))]; }
	/** For a reload: hands out as many as there are, up to what the gun wants. */
	int TakeRounds(WeaponId gun, int wanted)
	{
		int& rounds = Loose[static_cast<int>(CaliberOf(gun))];
		const int taken = std::max(0, std::min(rounds, wanted));
		rounds -= taken;
		return taken;
	}
	int Bandages() const { return BandageCount; }
	bool TakeBandage()
	{
		if (BandageCount == 0)
		{
			return false;
		}
		--BandageCount;
		return true;
	}

private:
	int Loose[static_cast<int>(Caliber::Count)] = {};
	int BandageCount = 0;
};
}
