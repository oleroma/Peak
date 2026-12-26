// Large things that came down in the middle of a floor and stayed there: something to get behind on the way through, every four metres or so.
// The places were searched beside the paths, so that no way is shut.
#pragma once

#include <array>
#include <string_view>

#include "Common.h"

namespace PeakCore::Rooms
{
struct Toppled
{
	enum How { Standing, OnSide, BackToBack, Propped }; // propped: fell backwards against the thing before it in the list, which lies on its side
	const char* Model;
	How Lies;
	double X, Y, YawDeg; // of a propped one: only X, how far it is moved along the other
	double Wide, Deep, High; // of the model as it stands
};

/** What falls out of such a thing: nothing for a machine. */
inline std::array<const char*, 3> SpilledFrom(std::string_view model)
{
	const auto is = [&](std::string_view name) { return model.find(name) != std::string_view::npos; };
	if (is("Wardrobe") || is("Dresser")) { return {"Interior/ClothesHeap", "Interior/HoodieFloor", "Interior/JeansDropped"}; }
	if (is("Lockers")) { return {"Interior/SportsBag", "Interior/ShirtDropped", "Interior/JeansDropped"}; }
	if (is("Cabinet") || is("Bookcase")) { return {"Interior/BooksFallen", "Interior/PapersLoose", "Interior/BooksFallen"}; }
	if (is("ShelfSpares")) { return {"Interior/CableSpill", "Interior/PlasterChunks", "Interior/PapersLoose"}; }
	return {};
}

inline void LayToppled(RoomKit& r, std::initializer_list<Toppled> things)
{
	constexpr double Lean = 22.0;
	const Toppled* under = nullptr;
	for (const Toppled& t : things)
	{
		const Toppled& place = t.Lies == Toppled::Propped && under ? *under : t;
		const Frame spot = r.At(place.X, place.Y, RoomKit::Ground, Way::East, place.YawDeg);
		double front = t.Deep * 0.5;
		if (t.Lies == Toppled::OnSide) // its side is the floor now, and its height runs along x
		{
			const Frame lies{spot.ToWorld({t.High * 0.5, -t.Deep * 0.5, t.Wide * 0.5}), spot.Z, spot.Y, spot.X * -1.0};
			r.Stand(t.Model, lies);
			under = &t;
		}
		else if (t.Lies == Toppled::Propped)
		{
			const double away = place.Deep * 0.5 + place.Wide * Exact::Sin(Lean * DegToRad) / Exact::Cos(Lean * DegToRad) + 1.0;
			r.Stand(t.Model, RoomKit::Tipped(RoomKit::Turned(spot, {t.X, away, 0}, 0), Lean));
			front = away + t.Deep;
		}
		else if (t.Lies == Toppled::BackToBack)
		{
			r.Stand(t.Model, {spot.ToWorld({0, 0.5, 0}), spot.X, spot.Y, spot.Z});
			r.Stand(t.Model, {spot.ToWorld({0, -0.5, 0}), spot.X * -1.0, spot.Y * -1.0, spot.Z});
		}
		else
		{
			r.Stand(t.Model, {spot.ToWorld({0, -t.Deep * 0.5, 0}), spot.X, spot.Y, spot.Z});
		}
		// What was in it lies before its doors, and some of it behind.
		const std::array<const char*, 3> spilled = SpilledFrom(t.Model);
		const Vec3 around[] = {{-28, front + 42, 0}, {38, front + 58, 0}, {12, -t.Deep * 0.5 - 40, 0}};
		for (size_t n = 0; n < spilled.size() && t.Deep > 0; ++n)
		{
			const Vec3 at = r.Floor.ToLocal(spot.ToWorld(around[n]));
			const double turn = r.Some(0.0, 360.0);
			if (spilled[n] && r.IsSolid(at.x, at.y, -5) && !r.IsSolid(at.x, at.y, 40))
			{
				r.Put(spilled[n], at.x, at.y, Way::East, turn);
			}
		}
	}
}
}
