// Rooms of the fallen tower where the floor stands at 10 or 23 degrees. What was loose slid to the low side and lies there in heaps, what
// was tall fell over, and what hangs shows which way is down. The big things come from Tumbled.h, where physics put them.
#pragma once

#include "Tumbled.h"

namespace PeakCore::Rooms
{
/** Everything of one list, with (x, y) the corner of its room. What people can climb on or hide behind stops them and bullets. */
inline void LayTumbled(RoomKit& r, const std::vector<Tumbled>& things, double x, double y)
{
	for (const Tumbled& t : things)
	{
		Frame f;
		f.Origin = r.Floor.ToWorld(Vec3{x, y, RoomKit::Ground} + t.At);
		f.X = r.Floor.X * t.X.x + r.Floor.Y * t.X.y + r.Floor.Z * t.X.z;
		f.Z = r.Floor.X * t.Z.x + r.Floor.Y * t.Z.y + r.Floor.Z * t.Z.z;
		f.Y = Cross(f.Z, f.X);
		r.Stand(t.Model, f);
	}
}

/** On a cord below the ceiling, plumb, so that it stands crooked in its room. */
inline Frame HangPlumb(RoomKit& r, const char* model, double x, double y, double turnDeg = 0.0, const Vec3& tint = {1, 1, 1}, double high = RoomKit::StoreyTop - RoomKit::Sheet)
{
	Frame f;
	f.Origin = r.Floor.ToWorld({x, y, high});
	return r.Put(model, RoomKit::Turned(f, {0, 0, 0}, turnDeg * DegToRad), tint);
}

/** A picture on one nail: it stays flat on its wall and turns until it hangs straight down. `nail` is how far the nail is above its middle. */
inline Frame HangOnNail(RoomKit& r, const char* model, double x, double y, double z, Quarter way, double nail, const Vec3& tint = {1, 1, 1}, const Vec3& scale = {1, 1, 1})
{
	const Frame level = r.At(x, y, z + nail, way);
	const Vec3 up{0, 0, 1};
	Frame f = level;
	f.Z = Normalized(up - level.Y * Dot(up, level.Y));
	f.X = Cross(f.Y, f.Z);
	f.Origin = level.Origin + level.Y * RoomKit::Sheet - f.Z * nail;
	return r.Put(model, f, tint, scale);
}

/** Small things that slid until a wall stopped them, from (x, y) to the right as one looks at that wall. `way` is where the wall looks. */
inline void Drift(RoomKit& r, std::initializer_list<const char*> models, double x, double y, Quarter way, double length)
{
	const int count = std::max(1, static_cast<int>(std::lround(length / 150.0)));
	const double wide = length / count;
	const Frame wall = r.At(x, y, RoomKit::Ground, way);
	for (int n = 0; n < count; ++n)
	{
		const char* const model = *(models.begin() + static_cast<size_t>(n) % models.size());
		r.Put(model, RoomKit::Turned(wall, {(n + 0.5) * wide, 0, 0.05 * n}, 0), {1, 1, 1}, {wide / 150.0, 1, 1});
	}
}
}
