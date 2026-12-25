// How a fire is drawn and lit, which of the hundred are worth drawing, and what a blast far away does to a building.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "FireBeats.h"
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

/** Where a line that starts here first enters this box, or the limit. A box around the start does not count. */
inline double GapTo(const Block& b, const Vec3& from, const Vec3& way, double limit)
{
	const Vec3 local = b.Box.ToLocal(from);
	const auto along = [&way](const Vec3& axis) { return axis.x * way.x + axis.y * way.y + axis.z * way.z; };
	double enter = 0.0, leave = limit;
	for (const auto& [at, step, half] : {std::array{local.x, along(b.Box.X), b.Half.x}, std::array{local.y, along(b.Box.Y), b.Half.y}, std::array{local.z, along(b.Box.Z), b.Half.z}})
	{
		if (std::fabs(step) < 1.0e-9)
		{
			leave = std::fabs(at) > half ? -1.0 : leave;
			continue;
		}
		const double one = (-half - at) / step, other = (half - at) / step;
		enter = std::max(enter, std::min(one, other));
		leave = std::min(leave, std::max(one, other));
	}
	return enter < leave && enter > 0.0 ? enter : limit;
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
		room = std::min(room, GapTo(b, from, {0.0, 0.0, 1.0}, limit));
	}
	return room;
}

/** The room a fire has: up to the ceiling, and to whatever stands around it. Flames bend away from a wall, they do not go through it. */
struct FireRoom
{
	static constexpr int Ways = 16;
	double Above = 2600.0;
	std::array<double, Ways> Around{}; // cm, first along x, then on towards y
	bool Debris = false;               // it burns on what lies about there, and not on a car or a roof

	/** In the direction of this angle, in radians. The nearer of its two neighbours counts. */
	double Free(double angle) const
	{
		const double turn = angle / (2.0 * Pi) * Ways, whole = std::floor(turn);
		const int first = ((static_cast<int>(whole) % Ways) + Ways) % Ways;
		return std::min(Around[static_cast<size_t>(first)], Around[static_cast<size_t>((first + 1) % Ways)]);
	}
};

constexpr double FireElbow = 400.0; // further away nothing is in the way of a flame, cm

inline FireRoom RoomOf(const CityLayout& city, const Fire& fire)
{
	FireRoom room;
	room.Above = RoomAbove(city, fire.Position, 2600.0);
	room.Around.fill(FireElbow);
	for (const Block& b : city.Blocks)
	{
		const Vec3 away = b.Box.Origin - fire.Position;
		if (b.When == Moment::Before || Length(away) > Length(b.Half) + FireElbow)
		{
			continue;
		}
		if (b.Material == Surface::Ember)
		{
			room.Debris |= std::fabs(away.x) < fire.Size && std::fabs(away.y) < fire.Size && std::fabs(away.z) < 20.0;
			continue;
		}
		// At the height of a knee and of a chest, or a table and the bed of a lorry would be missed.
		for (const double height : {45.0, 130.0})
		{
			for (int way = 0; way < FireRoom::Ways; ++way)
			{
				const double angle = way * 2.0 * Pi / FireRoom::Ways;
				double& gap = room.Around[static_cast<size_t>(way)];
				gap = GapTo(b, fire.Position + Vec3{0.0, 0.0, height}, {std::cos(angle), std::sin(angle), 0.0}, gap);
			}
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

// ---------------------------------------------------------------- the burnt flipbooks

struct SheetFacts
{
	const char* Asset;    // in Assets/manifest/fire.json
	double Width, Height; // what one picture covers, cm
	double Rate;          // pictures a second
	double Bed;           // half as wide as what burns in it, cm
};

inline const SheetFacts& FactsOf(FireSheet sheet)
{
	static constexpr SheetFacts facts[] = {
		{"Fire/GroundFire", 220.0, 220.0, 30.0, 66.0},
		{"Fire/StrongFire", 420.0, 420.0, 30.0, 105.0},
		{"Fire/WideFire", 460.0, 230.0, 30.0, 175.0},
		{"Fire/SmokeColumn", 500.0, 1000.0, 15.0, 70.0},
		{"Fire/RoomSmoke", 560.0, 280.0, 15.0, 60.0},
	};
	static_assert(sizeof(facts) / sizeof(facts[0]) == static_cast<size_t>(FireSheet::Count), "facts for every sheet");
	return facts[static_cast<int>(sheet)];
}

/** One card of flame or smoke that turns with the eye: Side is along the card, Front towards the eye. */
struct FireCard
{
	FireSheet Sheet = FireSheet::Ground;
	double Side = 0.0, Front = 0.0, Up = 0.0; // the middle of its foot, from the foot of the fire, cm
	double Width = 0.0, Height = 0.0;
	double Start = 0.0; // where in the loop it is at the beginning, 0 to 1, negative for a mirrored card
	double Pace = 1.0;  // a fire twice as large moves slower: by the root of its size
};

constexpr int MostCards = 3;     // of flame in a fire
constexpr double HotCar = 75.0;  // from this radius on it is the fire of a car, cm
constexpr double FlameShare = 0.33; // of the width of a card, from its middle to where the flames end

/** Card 0 is the fire itself, 1 low flames in front of it, 2 more of it behind. `across` is where in the world Side points, as an
 *  angle; the eye is a quarter turn back from there. Only the place and the width depend on it. */
inline FireCard FlameOf(double radius, const FireRoom& room, double seed, int number, double across)
{
	const auto luck = [&](int what) { return Chance01(seed + number * 3.7, what); };
	FireCard card;
	card.Sheet = number == 1 ? FireSheet::Wide : radius < HotCar ? FireSheet::Ground : FireSheet::Strong;
	const SheetFacts& facts = FactsOf(card.Sheet);
	double size = radius / facts.Bed * (number == 0 ? 1.0 : number == 1 ? 0.95 + 0.2 * luck(1) : 0.62 + 0.2 * luck(1));
	double tall = 1.0;
	if (facts.Height * size > room.Above) // under a ceiling flames grow no higher, they only spread
	{
		tall = std::max(room.Above / (facts.Height * size), 0.6);
		size = std::min(size, room.Above / (facts.Height * tall));
	}
	card.Width = facts.Width * size;
	card.Height = facts.Height * size * tall;
	card.Side = number == 0 ? 0.0 : (luck(2) - 0.5) * (number == 1 ? 0.3 : 1.1) * radius;
	card.Front = number == 0 ? 0.0 : (number == 1 ? 0.45 : -0.4) * radius;
	card.Start = (0.02 + 0.96 * luck(3)) * (luck(4) < 0.5 ? -1.0 : 1.0);
	card.Pace = 1.0 / std::sqrt(std::max(size, 0.05));

	// Into the room, away from walls and boxes: first aside, and where both sides are close, narrower.
	const double half = card.Width * FlameShare, east = room.Free(across) - 6.0, west = room.Free(across + Pi) - 6.0;
	if (card.Side + half > east || card.Side - half < -west)
	{
		const double fits = std::min(1.0, std::max((east + west) / (2.0 * half), 0.35));
		card.Width *= fits;
		card.Side = fits < 1.0 ? (east - west) * 0.5 : std::max(std::min(card.Side, east - half), half - west);
	}
	const double before = std::max(room.Free(across - Pi * 0.5) - 12.0, 0.0), beyond = std::max(room.Free(across + Pi * 0.5) - 12.0, 0.0);
	card.Front = std::max(std::min(card.Front, before), -beyond);
	return card;
}

/** The smoke of a fire, on one card. */
inline FireCard SmokeOf(const Plume& plume, double seed)
{
	FireCard card;
	const bool under = plume.Height <= LowRoom;
	card.Sheet = under ? FireSheet::Room : FireSheet::Column;
	const SheetFacts& facts = FactsOf(card.Sheet);
	card.Up = plume.Foot;
	card.Height = plume.Height;
	card.Width = under ? std::max(plume.Height * facts.Width / facts.Height, 320.0) : plume.Height * facts.Width / facts.Height;
	card.Front = -5.0; // behind the flames
	card.Start = (0.02 + 0.96 * Chance01(seed, 41)) * (Chance01(seed, 42) < 0.5 ? -1.0 : 1.0);
	card.Pace = std::sqrt(facts.Height / card.Height);
	return card;
}

/** What the flames of this card are doing now: how bright they are and how high their light sits, both 1 on the average. */
inline FireBeat BeatOf(const FireCard& card, double time)
{
	const double loop = time * FactsOf(card.Sheet).Rate * card.Pace / FirePictures + std::fabs(card.Start);
	const double at = (loop - std::floor(loop)) * FirePictures;
	const int now = std::min(static_cast<int>(at), FirePictures - 1);
	const float part = static_cast<float>(at - now);
	const FireBeat &a = FireBeats[static_cast<int>(card.Sheet)][now], &b = FireBeats[static_cast<int>(card.Sheet)][(now + 1) % FirePictures];
	return {a.Power + (b.Power - a.Power) * part, a.Middle + (b.Middle - a.Middle) * part};
}

/** A spark that rides up with the hot gas, from the foot of the fire. */
struct FireSpark
{
	Vec3 At, Speed;    // cm and cm a second
	double Size = 0.0; // 1 when it is fresh, 0 when it is out
};

inline FireSpark SparkOf(double seed, int number, double time, double radius, double above)
{
	const double seconds = 0.8 + 1.4 * Chance01(seed, number), life = time / seconds + Chance01(seed + 1.0, number), round = std::floor(life);
	const double luck = seed + number * 0.37 + std::fmod(round, 1000.0) * 0.113, turn = 2.0 * Pi * Chance01(luck, 1);
	const double out = radius * 0.7 * std::sqrt(Chance01(luck, 2)), rise = 150.0 + 260.0 * Chance01(luck, 3), sway = 4.0 + 14.0 * Chance01(luck, 4);
	const double drift = 2.0 * Pi * Chance01(luck, 5), swing = 5.0 + 6.0 * Chance01(luck, 6);
	const auto place = [&](double t)
	{
		// It leaves with the gas and slows down with it, and the eddies push it about more and more.
		const double loose = std::min(t, 1.0);
		return Vec3{std::cos(turn) * out * (1.0 - 0.4 * loose) + loose * (sway * std::sin(swing * t + drift) + 45.0 * t * std::cos(drift)),
			std::sin(turn) * out * (1.0 - 0.4 * loose) + loose * (sway * std::cos(swing * 0.8 * t + turn) + 45.0 * t * std::sin(drift)), radius * 0.25 + rise * t * (1.0 - 0.16 * t)};
	};
	const double t = (life - round) * seconds;
	FireSpark spark;
	spark.At = place(t);
	spark.Speed = (place(t + 0.01) - spark.At) * 100.0;
	const bool lucky = Chance01(luck, 7) < 0.6; // they come in uneven bursts
	spark.Size = lucky && spark.At.z < above - 15.0 ? std::min(1.0, 2.2 * (1.0 - (life - round))) : 0.0;
	return spark;
}

// ---------------------------------------------------------------- which of them are drawn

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
