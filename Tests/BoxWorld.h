// A world of boxes for falls: floors, stairs, kerbs, walls, slopes and the bonnet of a car.
#pragma once

#include <vector>

#include "Gait.h"

namespace PeakCore
{
struct BoxWorld : SolidBoxes
{
	BoxWorld& Box(const Vec3& low, const Vec3& high)
	{
		Boxes.push_back({(low + high) * .5, (high - low) * .5});
		return *this;
	}
	/** The top of it leans by so many degrees, up towards x, and has its middle here. */
	BoxWorld& Slope(const Vec3& top, const Vec3& half, double degrees)
	{
		const double c = std::cos(degrees * DegToRad), s = std::sin(degrees * DegToRad);
		SolidBox box{{}, half, {c, 0, s}, {0, 1, 0}, {-s, 0, c}};
		box.Middle = top - box.Z * half.z;
		Boxes.push_back(box);
		return *this;
	}
	/** Steps up along x from here on, each so deep and so high. A negative height goes down. */
	BoxWorld& Stairs(double from, int count, double deep, double high)
	{
		for (int i = 0; i < count; ++i)
		{
			const double top = high > 0.0 ? high * (i + 1) : high * i;
			Box({from + deep * i, -250, top - 60}, {from + deep * (i + 1), 250, top});
		}
		const double last = high > 0.0 ? high * count : high * count;
		return Box({from + deep * count, -250, last - 60}, {from + deep * count + 600, 250, last});
	}

	/** The topmost floor of all. */
	double Highest(double x, double y) const
	{
		for (double near = 600.0; near > -600.0; near -= 150.0)
		{
			const double z = Under(x, y, near).Z;
			if (z > near - 159.0)
			{
				return z;
			}
		}
		return 0.0;
	}

	/** What Gait asks for: the first floor under a place, from a little above it. */
	GroundPoint Under(double x, double y, double near) const
	{
		GroundPoint ground{near - 160.0, {0, 0, 1}};
		const Vec3 from{x, y, near + 60.0};
		for (const SolidBox& box : Boxes)
		{
			// The ray down against the three slabs.
			const Vec3 at = box.Inside(from), way{-box.X.z, -box.Y.z, -box.Z.z};
			double enter = 0.0, leave = 220.0;
			Vec3 normal{0, 0, 1};
			const double p[] = {at.x, at.y, at.z}, d[] = {way.x, way.y, way.z}, half[] = {box.Half.x, box.Half.y, box.Half.z};
			const Vec3 axes[] = {box.X, box.Y, box.Z};
			for (int i = 0; i < 3; ++i)
			{
				if (std::fabs(d[i]) < 1e-9)
				{
					leave = std::fabs(p[i]) > half[i] ? -1.0 : leave;
					continue;
				}
				const double a = (-std::copysign(half[i], d[i]) - p[i]) / d[i], b = (std::copysign(half[i], d[i]) - p[i]) / d[i];
				if (a > enter)
				{
					enter = a;
					normal = axes[i] * -std::copysign(1.0, d[i]);
				}
				leave = std::min(leave, b);
			}
			if (enter < leave && enter > 0.0 && from.z - enter > ground.Z)
			{
				ground = {from.z - enter, normal};
			}
		}
		return ground;
	}
};
}
