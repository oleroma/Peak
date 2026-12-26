// Rooms of the fallen tower where the floor stands at 10 or 23 degrees. What was loose slid to the low side and lies there in heaps, what
// was tall fell over, and what hangs shows which way is down. The big things come from Tumbled.h, where physics put them.
#pragma once

#include "Tumbled.h"

namespace PeakCore::Rooms
{
/** Everything of one list in the frame of its floor. What people can climb on or hide behind stops them and bullets. */
inline void LayTumbled(RoomKit& r, const std::vector<Tumbled>& things, const Frame& room)
{
	for (const Tumbled& t : things)
	{
		Frame f;
		f.Origin = room.ToWorld(t.At);
		f.X = Normalized(room.X * t.X.x + room.Y * t.X.y + room.Z * t.X.z); // the table rounds, so straighten the axes again
		f.Y = Normalized(Cross(room.X * t.Z.x + room.Y * t.Z.y + room.Z * t.Z.z, f.X));
		f.Z = Cross(f.X, f.Y);
		r.Stand(t.Model, f);
	}
}
/** The same with (x, y) the corner of the room, or nothing for a list that has the places of the storey. */
inline void LayTumbled(RoomKit& r, const std::vector<Tumbled>& things, double x = 0.0, double y = 0.0)
{
	LayTumbled(r, things, r.At(x, y, RoomKit::Ground, Quarter::East));
}

/** On a cord below the ceiling, plumb, so that it stands crooked in its room. */
inline Frame HangPlumb(RoomKit& r, const char* model, double x, double y, double turnDeg = 0.0, const Vec3& tint = {1, 1, 1}, double high = RoomKit::StoreyTop - RoomKit::Sheet)
{
	Frame f;
	f.Origin = r.Floor.ToWorld({x, y, high});
	return r.Put(model, RoomKit::Turned(f, {0, 0, 0}, turnDeg * DegToRad), tint);
}

/** A hanging tube or panel that is still lit, with the box of light that LightField in Tactics.h knows. */
inline void HangLamp(RoomKit& r, const char* model, double x, double y, bool warm, double turnDeg = 0.0, double wide = 140.0, double deep = 25.0)
{
	Frame f;
	f.Origin = r.Floor.ToWorld({x, y, RoomKit::StoreyTop - RoomKit::Sheet});
	const std::vector<ModelBox> light{{warm ? Surface::WarmLight : Surface::Light, {-wide * 0.5, -deep * 0.5, -7.0}, {wide * 0.5, deep * 0.5, -1.0}}};
	r.Stand(model, RoomKit::Turned(f, {0, 0, 0}, turnDeg * DegToRad), light);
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

/**
 * A curtain from its rail, straight down: off its wall where the wall leans over it, and lying on the wall where that is below.
 * x and y are the point on the wall below its middle.
 */
inline void HangCurtain(RoomKit& r, const char* model, double x, double y, Quarter way, const Vec3& tint, double wide = 1.0, double high = 1.1)
{
	const double rail = 271.0 * high;
	const Frame level = r.At(x, y, rail, way);
	const Vec3 up{0, 0, 1};
	Frame f = level;
	if (level.Y.z < 0)
	{
		f.Z = up;
		f.X = Normalized(Cross(level.Y, f.Z));
		f.Y = Cross(f.Z, f.X);
	}
	else
	{
		f.Z = Normalized(up - level.Y * level.Y.z);
		f.X = Cross(f.Y, f.Z);
	}
	f.Origin = level.Origin + level.Y * 2.0 - f.Z * rail;
	r.Put(model, f, tint, {wide, 1, high});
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
