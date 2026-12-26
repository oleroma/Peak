// What lay on a floor that bent: boards that sprang up along the cracks, splintered ends over a step, carpet tiles that came off.
#pragma once

#include "Common.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace PeakCore::Rooms
{
enum class Cover { None, Boards, Tiles };

/**
 * Lays it along the cracks of one storey. `Joints` is CityLayout::Joints, `cover` says what lies at a place (x, y) of the storey. Pieces of a
 * crack that follow each other in one line get one model, and a crack that hardly shows gets none.
 */
template <typename JointList, typename CoverAt>
void CoverCracks(RoomKit& r, const JointList& joints, int storey, const CoverAt& cover)
{
	struct Line
	{
		Vec3 From, To, Up, Across;
		double Step;
	};
	std::vector<Line> lines;
	for (const auto& j : joints)
	{
		if (j.Storey != storey || std::fabs(j.Step) < 3.5)
		{
			continue;
		}
		const auto next = std::find_if(lines.begin(), lines.end(), [&](const Line& l) {
			return Length(l.To - j.From) < 14 && Length(l.To - l.From) < 170 && Dot(Normalized(l.To - l.From), Normalized(j.To - j.From)) > 0.985 && (l.Step > 0) == (j.Step > 0) && (std::fabs(l.Step) > 14) == (std::fabs(j.Step) > 14);
		});
		if (next == lines.end())
		{
			lines.push_back({j.From, j.To, j.Up, j.Across, j.Step});
		}
		else
		{
			next->To = j.To;
		}
	}
	int laid = 0;
	for (const Line& l : lines)
	{
		const double length = Length(l.To - l.From);
		const Vec3 middle = (l.From + l.To) * 0.5, at = r.Floor.ToLocal(middle);
		const Cover what = cover(at.x, at.y);
		if (length < 75 || what == Cover::None)
		{
			continue;
		}
		const bool step = std::fabs(l.Step) > 14;
		Frame f;
		f.Origin = middle;
		f.X = Normalized(l.To - l.From);
		f.Z = Normalized(l.Up - f.X * Dot(l.Up, f.X));
		f.Y = Cross(f.Z, f.X);
		const Vec3 down = l.Across * (l.Step > 0 ? -1.0 : 1.0); // the side that lies lower
		if (Dot(f.Y, down) < 0)
		{
			f.X = f.X * -1.0;
			f.Y = f.Y * -1.0;
		}
		const double wide = Clamp(length / 240.0, 0.5, 1.0);
		if (step)
		{
			if (what == Cover::Boards)
			{
				f.Origin = middle + f.Z * (std::fabs(l.Step) * 0.5 + 0.2);
				r.Put(++laid % 2 ? "Interior/FloorSplintered" : "Interior/FloorSplinteredB", f, {1, 1, 1}, {wide, Clamp(wide * 1.2, 0.6, 1.0), 1});
			}
			continue;
		}
		if (what == Cover::Tiles)
		{
			f.Origin = middle + f.Z * (std::fabs(l.Step) * 0.5);
			r.Put("Interior/CarpetTilesLoose", f, {1, 1, 1}, {wide, wide, 1});
		}
		else if (std::fabs(l.Step) > 4.2)
		{
			r.Put("Interior/FloorBuckled", f, {1, 1, 1}, {wide, Clamp(wide * 1.15, 0.6, 1.0), Clamp(std::fabs(l.Step) / 7.0, 0.7, 1.3)});
		}
	}
}
}
