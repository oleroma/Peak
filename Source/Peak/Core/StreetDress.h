// What stands on the pavements and lies in the roads: signals, trees, hydrants, bins, signs, manholes. Where each thing goes
// follows from the ground plan and from what New York does, so a street that moves takes its things along.
//
//     StreetDresser dresser(Plan, Outdoor);
//     dresser.Keep(foot, 60);   // something stands there already
//     dresser.Dress();
//
// Only what one sees is made here. SolidsOf() has the boxes of a model that stop people and bullets, StreetLayout.h adds them.
#pragma once

#include "Ballistics.h"
#include "GroundDress.h"

#include <cstring>

namespace PeakCore
{
/** A box of a model in its own frame, as "boxes" in its entry in Assets/manifest or, where that has none, its size. */
struct StreetSolid
{
	const char* Model;
	Vec3 Low, High;
	Surface Material;
};
inline constexpr StreetSolid StreetSolids[] = {
	{"Street/BasketFallen", {-40, -40, 0}, {60, 40, 58}, Surface::Steel},
	{"Street/BasketFull", {-28, -28, 0}, {28, 28, 92}, Surface::Steel},
	{"Street/Bench", {-96, -30, 0}, {96, 30, 46}, Surface::Wood},
	{"Street/Bench", {-96, -37, 46}, {96, -20, 86}, Surface::Wood},
	{"Street/BikeRack", {-45, -5, 0}, {45, 14, 92}, Surface::Steel},
	{"Street/Bollard", {-13, -13, 0}, {13, 13, 99}, Surface::Steel},
	{"Street/BusStop", {-11, -11, 0}, {11, 11, 12}, Surface::Steel},
	{"Street/BusStop", {-5, -5, 12}, {5, 5, 312}, Surface::Steel},
	{"Street/Hydrant", {-16, -14, 0}, {16, 19, 80}, Surface::Steel},
	{"Street/Hydrant", {-58, 0, 0}, {-46, 12, 94}, Surface::Steel},
	{"Street/Hydrant", {48, -2, 0}, {60, 10, 91}, Surface::Steel},
	{"Street/HydrantTorn", {-16, -16, 0}, {16, 16, 9}, Surface::Steel},
	{"Street/HydrantTorn", {0, 20, 0}, {70, 85, 30}, Surface::Steel},
	{"Street/HydrantTorn", {-62, -6, 0}, {-40, 30, 94}, Surface::Steel},
	{"Street/LinkKiosk", {-20, -50, 0}, {20, 50, 292}, Surface::Steel},
	{"Street/LinkKioskDark", {-20, -50, 0}, {20, 50, 292}, Surface::Steel},
	{"Street/MailBox", {-27, -25, 0}, {27, 28, 122}, Surface::Steel},
	{"Street/MuniMeter", {-20, -16, 0}, {20, 16, 190}, Surface::Steel},
	{"Street/NewsBoxes", {-69, -24, 0}, {70, 24, 121}, Surface::Steel},
	{"Street/ParkingMeter", {-5, -5, 0}, {5, 5, 137}, Surface::Steel},
	{"Street/Planter", {-80, -25, 0}, {80, 25, 62}, Surface::Concrete},
	{"Street/RelayBox", {-27, -25, 0}, {27, 26, 122}, Surface::Steel},
	{"Street/SignBent", {-6, -5, 0}, {6, 60, 90}, Surface::Steel},
	{"Street/SignLoading", {-5, -5, 0}, {5, 5, 230}, Surface::Steel},
	{"Street/SignNoStanding", {-5, -5, 0}, {5, 5, 230}, Surface::Steel},
	{"Street/SignOneWay", {-5, -5, 0}, {5, 5, 230}, Surface::Steel},
	{"Street/SignParking", {-5, -5, 0}, {5, 5, 230}, Surface::Steel},
	{"Street/SignStop", {-5, -5, 0}, {5, 5, 230}, Surface::Steel},
	{"Street/SignStreetNames", {-5, -5, 0}, {5, 5, 334}, Surface::Steel},
	{"Street/SignalCabinet", {-46, -29, 0}, {46, 29, 178}, Surface::Steel},
	{"Street/SignalMast", {-20, -20, 0}, {20, 20, 90}, Surface::Steel},
	{"Street/SignalMast", {-10, -10, 90}, {10, 10, 690}, Surface::Steel},
	{"Street/SignalPole", {-10, -10, 0}, {10, 10, 350}, Surface::Steel},
	{"Street/SteamStack", {-32, -32, 0}, {32, 32, 240}, Surface::Steel},
	{"Street/TreePearA", {-14, -14, 0}, {14, 14, 205}, Surface::Wood},
	{"Street/TreePearB", {-10, -10, 0}, {10, 10, 195}, Surface::Wood},
	{"Street/TreePlaneA", {-19, -19, 0}, {19, 19, 270}, Surface::Wood},
	{"Street/UtilityBox", {-31, -26, 0}, {31, 27, 117}, Surface::Steel},
};

class StreetDresser
{
public:
	StreetDresser(const StreetPlan& plan, PlacedList& out) : Plan(plan), Out(out) {}

	/** Nothing else comes this near to a spot. */
	void Keep(const Vec3& at, double radius) { Taken.push_back({{at.x, at.y, 0}, radius}); }

	void Dress()
	{
		for (const StreetPlan::CityBlock& block : Plan.Blocks)
		{
			for (int side = 0; side < block.Sides(); ++side)
			{
				if (block.StreetOf(side) >= 0 && block.StreetOf(block.Before(side)) >= 0)
				{
					DressCorner(block, side);
				}
			}
		}
		for (const StreetPlan::CityBlock& block : Plan.Blocks)
		{
			for (int side = 0; side < block.Sides(); ++side)
			{
				if (block.StreetOf(side) >= 0)
				{
					DressSide(block, side);
				}
			}
		}
		for (const StreetPlan::Street& street : Plan.Streets)
		{
			DressRoad(street);
		}
	}

private:
	using Dice = GroundDress::Dice;
	struct Spot
	{
		Vec3 At;
		double Radius;
	};

	/** Puts a model where nothing else stands yet. */
	bool Stand(const char* model, const Frame& at, double radius, const Vec3& tint = {1, 1, 1})
	{
		const Vec3 foot{at.Origin.x, at.Origin.y, 0};
		if (!Inside(Plan.Play, foot, Far) || Plan.InWreckage(foot, radius) || Plan.InTower(foot, radius + 100.0)
			|| std::any_of(Plan.Kept.begin(), Plan.Kept.end(), [&](const Footprint& way) { return Inside(way, foot, radius); })
			|| std::any_of(Taken.begin(), Taken.end(), [&](const Spot& s) { return Length(s.At - foot) < s.Radius + radius; }))
		{
			return false;
		}
		Out.push_back({model, at, {1, 1, 1}, tint, Dice(foot, 41).Next()});
		Taken.push_back({foot, radius});
		return true;
	}
	/** Something flat, which stands in nobody's way. */
	void Lay(const char* model, const Frame& at, const Vec3& tint = {1, 1, 1})
	{
		if (Inside(Plan.Play, at.Origin, Far) && !Plan.InTower(at.Origin, 60.0))
		{
			Out.push_back({model, at, {1, 1, 1}, tint, Dice(at.Origin, 42).Next()});
		}
	}
	bool Shaken(const Vec3& at) const { return Plan.InWreckage(at, 900.0); }
	static bool Wide(const StreetPlan::Street& street) { return street.Half > 1050.0; }
	const StreetPlan::Street& StreetOf(const StreetPlan::CityBlock& block, int side) const { return Plan.Streets[static_cast<size_t>(block.StreetOf(side))]; }

	/** Signals hang on the far side of a crossing: a mast to the right of those who wait, a pole to their left. Then names, a bin and what else gathers there. */
	void DressCorner(const StreetPlan::CityBlock& block, int side)
	{
		const int before = block.Before(side);
		const StreetPlan::Street &first = StreetOf(block, before), &second = StreetOf(block, side);
		const Vec3 pivot = Plan.Pivot(block, side), a = Outwards(block.Along(before)), b = Outwards(block.Along(side)), up{0, 0, 1};
		const double turn = std::acos(Clamp(Dot(a, b), -1.0, 1.0));
		// On the round corner, by the share of its bend.
		const auto on = [&](double share, double radius)
		{
			const Vec3 out = RotateAround(a, up, -share * turn);
			return Frame{pivot + out * radius, Cross(out, up), out, up};
		};
		Dice dice(pivot, 43);
		if (first.Traffic > 0.0 && second.Traffic > 0.0)
		{
			if (!first.OneWay || Dot(first.Along(), block.Along(before)) < 0.0)
			{
				Stand("Street/SignalMast", {on(0.5, 252).Origin, block.Along(before), a, up}, 30);
			}
			if (!second.OneWay || Dot(second.Along(), block.Along(side)) > 0.0)
			{
				const Vec3 back = block.Along(side) * -1.0;
				Stand("Street/SignalPole", {on(0.86, 240).Origin, back, Outwards(back), up}, 25);
			}
			if (dice.Next() < 0.3)
			{
				Stand("Street/SignalCabinet", GroundDress::On(block.Axes(side), {420.0, Plan.WalkOf(block, side) - 60.0, 0}), 60);
			}
		}
		if (dice.Next() < 0.75)
		{
			Stand("Street/SignStreetNames", {on(0.16, 246).Origin, block.Along(side), b, up}, 14);
		}
		if (dice.Next() < 0.8)
		{
			const Frame at = GroundDress::On(on(0.33, 225), {0, 0, 0}, dice.Range(0.0, 2.0 * Pi));
			Stand(Shaken(pivot) || dice.Next() < 0.25 ? "Street/BasketFallen" : "Street/BasketFull", at, 45);
		}
	}

	/** Along the kerb, from what has its fixed place to what fills the gaps. */
	void DressSide(const StreetPlan::CityBlock& block, int side)
	{
		const StreetPlan::Street& street = StreetOf(block, side);
		const Frame wall = block.Axes(side);
		const double walk = street.Walk, length = block.LengthOf(side), from = 380.0, to = length - 380.0;
		if (to - from < 300.0)
		{
			return;
		}
		const bool avenue = Wide(street), square = block.Square;
		Dice dice(wall.ToWorld({length * 0.5, 0, 0}), 44);
		// y points to the road, as in the models.
		const auto kerb = [&](double s, double back = 48.0, double yaw = 0.0) { return GroundDress::On(wall, {s, walk - back, 0}, yaw); };
		const auto shaken = [&](double s) { return Shaken(kerb(s).Origin); };
		const auto somewhere = [&](double low, double high) { return from + (to - from) * dice.Range(low, high); };

		{
			const double s = somewhere(0.3, 0.7);
			Stand(shaken(s) ? "Street/HydrantTorn" : "Street/Hydrant", kerb(s, 55.0), 80);
		}
		if (dice.Next() < 0.35)
		{
			const double s = from + dice.Range(40.0, 160.0);
			Stand("Street/MailBox", kerb(s, 45.0), 35);
			if (dice.Next() < 0.6)
			{
				Stand("Street/RelayBox", kerb(s + 72.0, 45.0), 35);
			}
		}
		if (dice.Next() < (avenue ? 0.7 : 0.25))
		{
			Stand("Street/NewsBoxes", kerb(to - dice.Range(60.0, 260.0), 42.0), 75);
		}
		if (avenue && to - from > 2500.0)
		{
			const double stop = somewhere(0.12, 0.2);
			Stand("Street/BusStop", kerb(stop, 40.0), 20);
			const double s = somewhere(0.4, 0.6);
			Stand(shaken(s) || dice.Next() < 0.4 ? "Street/LinkKioskDark" : "Street/LinkKiosk", kerb(s, 60.0), 60);
		}
		if (to - from > 1500.0)
		{
			Stand("Street/MuniMeter", kerb(somewhere(0.2, 0.45), 45.0), 25);
		}
		// Every post says something else about parking, and the first who may not stand here at all.
		static constexpr const char* Signs[] = {"Street/SignParking", "Street/SignParking", "Street/SignNoStanding", "Street/SignLoading"};
		for (double s = from + 90.0; s < to - 60.0; s += dice.Range(1300.0, 2100.0))
		{
			const char* sign = shaken(s) ? "Street/SignBent" : s < from + 100.0 ? (street.OneWay && Dot(street.Along(), wall.X) > 0.0 ? "Street/SignOneWay" : "Street/SignNoStanding") : dice.One(Signs);
			Stand(sign, kerb(s, 38.0, dice.Range(-0.12, 0.12)), 14);
		}
		// Some stretches are lined with trees, others have none. Pears where the pavement is narrow, planes where it is wide.
		const double leafy = GroundDress::Slowly(kerb((from + to) * 0.5).Origin, 6000.0, 45);
		for (double s = from + dice.Range(150.0, 500.0); s < to - 100.0 && !square; s += dice.Range(720.0, 980.0))
		{
			const double chance = (avenue ? 0.25 : 0.2) + 0.6 * leafy;
			const char* tree = walk < 300.0 || dice.Next() < 0.35 ? "Street/TreePearB" : "Street/TreePearA";
			if (dice.Next() < chance && !Shaken(kerb(s).Origin))
			{
				Stand(tree, kerb(s, 62.0, dice.Range(0.0, 2.0 * Pi)), 230);
			}
		}
		if (dice.Next() < 0.4 && to - from > 900.0)
		{
			const double s = somewhere(0.2, 0.8);
			for (int n = 0; n < 3; ++n)
			{
				Stand("Street/BikeRack", kerb(s + n * 95.0, 62.0, Pi * 0.5), 40);
			}
		}
		if (dice.Next() < 0.3)
		{
			Stand("Street/UtilityBox", kerb(somewhere(0.1, 0.9), 46.0), 45);
		}
		if (walk > 320.0 && dice.Next() < 0.35)
		{
			const double s = somewhere(0.25, 0.75);
			for (int n = 0; n < 2; ++n)
			{
				Stand("Street/Planter", kerb(s + n * 210.0, 50.0), 85);
			}
		}
		// Lids of what runs below.
		static constexpr const char* Lids[] = {"Street/CoalCover", "Street/CoverGas", "Street/CoverGas", "Street/CoverWater", "Street/CoverWater", "Street/CoverUtility"};
		for (double s = from + dice.Range(0.0, 500.0); s < to; s += dice.Range(350.0, 1100.0))
		{
			Lay(dice.One(Lids), GroundDress::On(wall, {s, walk * dice.Range(0.3, 0.8), GroundDress::FlagTop}, dice.Range(0.0, 2.0 * Pi)));
		}
	}

	/** Manholes, plates over a trench and, on the wide ones, the striped chimneys that let the steam out. */
	void DressRoad(const StreetPlan::Street& street)
	{
		static constexpr const char* Holes[] = {"Street/ManholeA", "Street/ManholeA", "Street/ManholeB", "Street/ManholeC"};
		const Frame f = street.Axes();
		const double road = street.Road();
		Dice dice(street.From, 46);
		for (double s = 700.0 + dice.Range(0.0, 700.0); s < street.Length() - 300.0; s += dice.Range(900.0, 1700.0))
		{
			const double y = dice.Range(-0.6, 0.6) * road, light = dice.Range(0.8, 1.1);
			Lay(dice.One(Holes), GroundDress::On(f, {s, y, 0.3}, dice.Range(0.0, 2.0 * Pi)), {light, light, light});
			if (dice.Next() < 0.16)
			{
				Lay("Street/RoadPlate", GroundDress::On(f, {s + 420.0, y * 0.6, 0.5}, Pi * 0.5 + dice.Range(-0.06, 0.06)));
			}
		}
	}

	static constexpr double Far = 4000.0; // around the player's world

	const StreetPlan& Plan;
	PlacedList& Out;
	std::vector<Spot> Taken;
};
}
