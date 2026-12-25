// How a fire is drawn and lit, which of the hundred are worth drawing, and what a blast far away does to a building.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "Skyline.h"

namespace PeakCore
{
constexpr double BigFire = 250.0;   // radius, cm. These burn on the roofs around the arena and never rest
constexpr double FireSight = 6000.0; // small fires further away than this rest
constexpr int FireSlots = 32;       // fires drawn at once
constexpr int MostSheets = 4;       // of flame in a fire, on the highest level

/**
 * The light of a fire. By the square of the distance, a wall beside it burnt out to white while the room stayed dark. This
 * falls off the same way from about three metres on, and never gets much brighter than under a lamp.
 */
struct FireShine
{
	double Brightness, Reach, Falloff;
};

inline FireShine ShineOf(double radius)
{
	if (radius >= BigFire)
	{
		// On a roof, and lights throw no shadow: with more reach it lay evenly over the whole street below, through its own house.
		// This is as far as LightField in Tactics.h says that it goes.
		return {5.4, 1080.0 * std::pow(radius / 90.0, 0.65), 3.0};
	}
	return {15.0, std::max(radius * 12.0, 620.0), 4.6};
}

/** What reaches a surface that faces the fire, as the engine works it out. */
inline double FireLightAt(const FireShine& shine, double distance)
{
	const double share = distance / shine.Reach;
	return share >= 1.0 ? 0.0 : shine.Brightness * std::pow(1.0 - share * share, shine.Falloff);
}

/** How far it is from here straight up to the next ceiling, or the limit. */
inline double RoomAbove(const CityLayout& city, const Vec3& from, double limit)
{
	double room = limit;
	for (const Block& b : city.Blocks)
	{
		if (b.When == Moment::Before || b.Material == Surface::Ember || b.Prop >= 0 || Length(Vec3{b.Box.Origin.x - from.x, b.Box.Origin.y - from.y, 0.0}) > Length(b.Half))
		{
			continue;
		}
		const Vec3 local = b.Box.ToLocal(from);
		const Vec3 up{b.Box.X.z, b.Box.Y.z, b.Box.Z.z};
		double enter = 0.0, leave = limit;
		for (const auto& [at, way, half] : {std::array{local.x, up.x, b.Half.x}, std::array{local.y, up.y, b.Half.y}, std::array{local.z, up.z, b.Half.z}})
		{
			if (std::fabs(way) < 1.0e-9)
			{
				leave = std::fabs(at) > half ? -1.0 : leave;
				continue;
			}
			const double one = (-half - at) / way, other = (half - at) / way;
			enter = std::max(enter, std::min(one, other));
			leave = std::min(leave, std::max(one, other));
		}
		if (enter < leave && enter > 0.0) // what it stands in does not count
		{
			room = std::min(room, enter);
		}
	}
	return room;
}

/** The card of smoke above a fire, from its foot. */
struct Plume
{
	double Foot = 0.0, Width = 0.0, Height = 0.0;
};

constexpr double LowRoom = 480.0; // the material M_Plume takes cards lower than 5 m for smoke in a room

inline Plume PlumeOf(double radius, double room)
{
	const double foot = radius * 0.9;
	if (radius >= BigFire)
	{
		return {foot, 3000.0, 8000.0};
	}
	const double height = room - foot;
	if (height > LowRoom + 40.0)
	{
		return {foot, std::min(height, 2400.0) * 0.42 + 200.0, std::min(height, 2400.0)};
	}
	return {foot, 520.0, std::clamp(height, 60.0, LowRoom)};
}

/** Who burns in which slot. A fire keeps its slot while it is drawn, or its flames would jump when somebody walks past another. */
class FireRoster
{
public:
	/** Distances in cm, negative for a fire that must be drawn wherever it is. True when somebody moved in or out. */
	bool Choose(const std::vector<double>& distances)
	{
		std::vector<int> wanted;
		for (size_t n = 0; n < distances.size(); ++n)
		{
			// Those already drawn stay a little longer, so that nothing goes on and off at the limit.
			const double held = SlotOf(static_cast<int>(n)) >= 0 ? 0.9 : 1.0;
			if (distances[n] * held < FireSight)
			{
				wanted.push_back(static_cast<int>(n));
			}
		}
		std::stable_sort(wanted.begin(), wanted.end(), [&](int a, int b) { return Rank(distances, a) < Rank(distances, b); });
		if (wanted.size() > static_cast<size_t>(FireSlots))
		{
			wanted.resize(FireSlots);
		}
		bool changed = false;
		for (int& fire : Slots)
		{
			if (fire >= 0 && std::find(wanted.begin(), wanted.end(), fire) == wanted.end())
			{
				fire = -1;
				changed = true;
			}
		}
		for (const int fire : wanted)
		{
			if (SlotOf(fire) < 0)
			{
				*std::find(std::begin(Slots), std::end(Slots), -1) = fire;
				changed = true;
			}
		}
		return changed;
	}

	int FireIn(int slot) const { return Slots[slot]; }

	int SlotOf(int fire) const
	{
		const auto* found = std::find(std::begin(Slots), std::end(Slots), fire);
		return found == std::end(Slots) ? -1 : static_cast<int>(found - std::begin(Slots));
	}

	FireRoster() { std::fill(std::begin(Slots), std::end(Slots), -1); }

private:
	double Rank(const std::vector<double>& distances, int fire) const { return distances[static_cast<size_t>(fire)] * (SlotOf(fire) >= 0 ? 0.9 : 1.0); }

	int Slots[FireSlots];
};

// ---------------------------------------------------------------- a blast far away

constexpr double ThunderDelay = 2.8; // seconds for a kilometre
constexpr double TremorSeconds = 2.4;

/** Seconds since the shock of a distant flash went through the building, or -1. */
inline double TremorAge(double time, int sites, double& slot)
{
	const double start = FlashStart(time - ThunderDelay, sites, slot);
	const double age = start < 0.0 ? -1.0 : time - ThunderDelay - start;
	return age >= 0.0 && age < TremorSeconds ? age : -1.0;
}

/** What is left of the power while the building shakes: it sags at once, comes back, and sags once more. Never dark. */
inline double PowerInTremor(double age)
{
	if (age < 0.0)
	{
		return 1.0;
	}
	const auto dip = [age](double at, double depth, double seconds)
	{
		const double t = age - at;
		return t < 0.0 ? 0.0 : depth * std::min(t / 0.03, 1.0) * std::exp(-t / seconds);
	};
	return Clamp(1.0 - dip(0.0, 0.62, 0.16) - dip(0.42, 0.4, 0.12), 0.35, 1.0);
}
}
