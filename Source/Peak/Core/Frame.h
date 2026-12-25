// A place with its own axes: where something stands and how it is turned.
#pragma once

#include "PeakMath.h"

namespace PeakCore
{
struct Frame
{
	Vec3 Origin;
	Vec3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};

	Vec3 ToWorld(const Vec3& p) const { return Origin + X * p.x + Y * p.y + Z * p.z; }
	Vec3 ToLocal(const Vec3& p) const
	{
		const Vec3 d = p - Origin;
		return {Dot(d, X), Dot(d, Y), Dot(d, Z)};
	}
};
}
