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
	constexpr double Lean = 22.0, Wedged = 9.0;
	constexpr Vec3 Dusty{0.80, 0.76, 0.70};
	const Toppled* under = nullptr;
	for (const Toppled& t : things)
	{
		const Toppled& place = t.Lies == Toppled::Propped && under ? *under : t;
		const Frame spot = r.At(place.X, place.Y, RoomKit::Ground, Way::East, place.YawDeg);
		double front = t.Deep * 0.5;
		if (t.Lies == Toppled::OnSide) // its side is the floor now, and its height runs along x
		{
			const Frame lies{spot.ToWorld({t.High * 0.5, -t.Deep * 0.5, t.Wide * 0.5}), spot.Z, spot.Y, spot.X * -1.0};
			r.Stand(t.Model, lies, Dusty);
			r.Put("Interior/PlasterPileSmall", RoomKit::Turned(spot, {-t.High * 0.24, 0, t.Wide}, 0.4), Dusty, {0.8, 0.55, 0.7}); // what came down on it
			under = &t;
		}
		else if (t.Lies == Toppled::Propped)
		{
			const double away = place.Deep * 0.5 + place.Wide * Exact::Sin(Lean * DegToRad) / Exact::Cos(Lean * DegToRad) + 1.0;
			r.Stand(t.Model, RoomKit::Tipped(RoomKit::Turned(spot, {t.X, away, 0}, 0), Lean), Dusty);
			front = away + t.Deep;
		}
		else if (t.Lies == Toppled::BackToBack)
		{
			r.Stand(t.Model, {spot.ToWorld({0, 0.5, 0}), spot.X, spot.Y, spot.Z});
			r.Stand(t.Model, {spot.ToWorld({0, -0.5, 0}), spot.X * -1.0, spot.Y * -1.0, spot.Z});
		}
		else
		{
			// It slid until rubble got under its front edge.
			r.Stand(t.Model, RoomKit::Tipped(RoomKit::Turned(spot, {0, -t.Deep * 0.5, 0}, 0), t.Deep > 0 ? Wedged : 0.0), t.Deep > 0 ? Dusty : Vec3{1, 1, 1});
			if (t.Deep > 0)
			{
				r.Put("Interior/PlasterPileSmall", RoomKit::Turned(spot, {0, t.Deep * 0.5 - 4, 0}, 0.2), {1, 1, 1}, {1.2, 0.8, 1.0});
			}
		}
		if (t.Lies != Toppled::Propped && t.Deep > 0) // the way it came
		{
			const Vec3 from = r.Floor.ToLocal(spot.ToWorld({0, 0, 0}));
			r.OnFloor("Marks/DragMarks", from.x, from.y, 190, 130, t.YawDeg, 0.55);
			r.OnFloor("Marks/DustSpread", from.x, from.y, 300, 220, t.YawDeg, 0.9);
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
