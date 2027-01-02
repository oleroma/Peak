// The player's body in a world of boxes, moved as Unreal's walking moves its capsule: its round foot rolls over every edge that it
// may step onto, slides along what is higher, and falls where nothing is near below. Only for tests and films; the game has Unreal.
#pragma once

#include <vector>

#include "Motion.h"
#include "Playground.h"

namespace PeakCore
{
struct WalkWorld
{
	static constexpr double Radius = 30.0, StepHigh = 45.0;
	std::vector<PlayBox> Boxes;

	/** The first top under a place, from so far above. A start inside something finds its own height, as a ray that begins there. */
	bool Top(double x, double y, double from, double to, double& z) const
	{
		bool found = false;
		for (const PlayBox& b : Boxes)
		{
			if (x > b.Low.x && x < b.High.x && y > b.Low.y && y < b.High.y && b.Low.z < from && b.High.z >= to)
			{
				z = found ? std::max(z, std::min(b.High.z, from)) : std::min(b.High.z, from);
				found = true;
			}
		}
		return found;
	}
	/** How far it is free from there. */
	double Free(const Vec3& from, const Vec3& way, double length) const
	{
		double best = length;
		for (const PlayBox& b : Boxes)
		{
			double enter = 0.0, leave = length;
			const double p[] = {from.x, from.y, from.z}, d[] = {way.x, way.y, way.z}, lo[] = {b.Low.x, b.Low.y, b.Low.z}, hi[] = {b.High.x, b.High.y, b.High.z};
			for (int i = 0; i < 3; ++i)
			{
				if (std::fabs(d[i]) < 1e-9)
				{
					leave = p[i] < lo[i] || p[i] > hi[i] ? -1.0 : leave;
					continue;
				}
				const double a = (lo[i] - p[i]) / d[i], c = (hi[i] - p[i]) / d[i];
				enter = std::max(enter, std::min(a, c));
				leave = std::min(leave, std::max(a, c));
			}
			best = enter <= leave ? std::min(best, enter) : best;
		}
		return best;
	}
	/** Where the round foot of the capsule rests, over everything that is no higher than so much. */
	double Rest(double x, double y, double most) const
	{
		double z = -1e9;
		for (const PlayBox& b : Boxes)
		{
			const double dx = x - Clamp(x, b.Low.x, b.High.x), dy = y - Clamp(y, b.Low.y, b.High.y), d2 = dx * dx + dy * dy;
			if (b.High.z <= most && d2 < Radius * Radius)
			{
				z = std::max(z, b.High.z - Radius + std::sqrt(Radius * Radius - d2));
			}
		}
		return z;
	}
	/** Pushes the capsule out of what stands beside it, from above what it may step onto. */
	bool PushOut(Vec3& feet, double above, double tall, Vec3& normal) const
	{
		bool hit = false;
		for (int pass = 0; pass < 3; ++pass) for (const PlayBox& b : Boxes)
		{
			if (b.High.z <= feet.z + above || b.Low.z >= feet.z + tall)
			{
				continue;
			}
			double dx = feet.x - Clamp(feet.x, b.Low.x, b.High.x), dy = feet.y - Clamp(feet.y, b.Low.y, b.High.y), d = std::hypot(dx, dy), out = Radius;
			// Its foot is round: low things touch it nearer to its middle.
			const double over = b.High.z - feet.z;
			out = over < Radius ? std::sqrt(std::max(Radius * Radius - (Radius - over) * (Radius - over), 0.0)) : Radius;
			if (d >= out || d < 1e-9)
			{
				continue;
			}
			normal = {dx / d, dy / d, 0};
			feet.x += normal.x * (out - d);
			feet.y += normal.y * (out - d);
			hit = true;
		}
		return hit;
	}
};
}
