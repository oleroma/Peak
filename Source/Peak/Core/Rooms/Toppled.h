// Large things that came down in the middle of a floor and stayed there: something to get behind on the way through, every four metres or so.
// The places were searched beside the paths, so that no way is shut.
#pragma once

#include "Common.h"

namespace PeakCore::Rooms
{
struct Toppled
{
	enum How { Standing, OnSide, BackToBack };
	const char* Model;
	How Lies;
	double X, Y, YawDeg;
	double Wide, Deep, High; // of the model as it stands
};

inline void LayToppled(RoomKit& r, std::initializer_list<Toppled> things)
{
	for (const Toppled& t : things)
	{
		const Frame spot = r.At(t.X, t.Y, RoomKit::Ground, Way::East, t.YawDeg);
		if (t.Lies == Toppled::OnSide) // its side is the floor now, and its height runs along x
		{
			const Frame lies{spot.ToWorld({t.High * 0.5, -t.Deep * 0.5, t.Wide * 0.5}), spot.Z, spot.Y, spot.X * -1.0};
			r.Stand(t.Model, lies);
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
	}
}
}
