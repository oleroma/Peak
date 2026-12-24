// The first minutes: can the guard be watched and passed, and is there only one way on?
#include "Check.h"
#include "CityLayout.h"
#include "Lean.h"
#include "Patrol.h"

#include <algorithm>

using namespace PeakCore;

namespace
{
/** True when no block is between two points. */
bool Clear(const CityLayout& city, const Vec3& from, const Vec3& to)
{
	const Vec3 way = to - from;
	return std::none_of(city.Blocks.begin(), city.Blocks.end(), [&](const Block& b)
	{
		if (b.When == Moment::Before || Length(b.Box.Origin - from) > Length(way) + Length(b.Half))
		{
			return false;
		}
		const Vec3 a = b.Box.ToLocal(from), d = b.Box.ToLocal(to) - a;
		double low = 0.0, high = 1.0;
		const double start[3] = {a.x, a.y, a.z}, step[3] = {d.x, d.y, d.z}, half[3] = {b.Half.x, b.Half.y, b.Half.z};
		for (int n = 0; n < 3; ++n)
		{
			if (std::fabs(step[n]) < 1e-9)
			{
				if (std::fabs(start[n]) > half[n])
				{
					return false;
				}
				continue;
			}
			const double p = (-half[n] - start[n]) / step[n], q = (half[n] - start[n]) / step[n];
			low = std::max(low, std::min(p, q));
			high = std::min(high, std::max(p, q));
		}
		return high > low;
	});
}

constexpr double Dt = 1.0 / 60.0;

void TestPlaces(const CityLayout& city)
{
	const CityLayout::Scene& p = city.Places;
	const Vec3 eye{0, 0, 165}, chest{0, 0, 130};
	EXPECT(!Clear(city, p.WakeUp + eye, p.Guard + eye));

	// Facing him at the corner: upright he is hidden, a lean to the right shows him, a small one is not enough.
	const auto leaning = [&](double degrees)
	{
		LeanPose pose;
		pose.AngleDeg = degrees;
		const Vec3 e = pose.Eye(0.0); // he stands to the west: right is north
		return p.Corner + Vec3{0, -e.y, e.z};
	};
	EXPECT(!Clear(city, leaning(0), p.Guard + chest));
	EXPECT(!Clear(city, leaning(5), p.Guard + chest));
	EXPECT(Clear(city, leaning(LeanPose::FullLeanDeg), p.Guard + chest));
	EXPECT(!Clear(city, p.Corner + Vec3{0, 0, 92}, p.Guard + eye)); // the hips stay covered

	EXPECT(!Clear(city, p.Guard + eye, p.Pistol + chest));
	EXPECT(!Clear(city, p.Pistol + eye, p.Ambush + chest));
	EXPECT(Clear(city, p.Pistol + eye, p.AmbushDoor + chest));
	EXPECT(!Clear(city, p.Pistol + Vec3{-300, 0, 165}, p.Ambush + chest));

	// The only way down leads past him and through the next room.
	const int wake = city.NearestNode(p.WakeUp), street = city.NearestNode({0, 3000, 0});
	const std::vector<int> way = city.FindPath(wake, street);
	const auto passes = [&](const Vec3& spot, double within)
	{
		return std::any_of(way.begin(), way.end(), [&](int n) { return Length(city.Nodes[static_cast<size_t>(n)].Position - spot) < within; });
	};
	EXPECT(!way.empty());
	EXPECT(passes(p.RoomDoor, 140) && passes(p.Pistol, 200) && passes(p.AmbushDoor, 200));
	EXPECT(!passes(p.Guard, 200));
}

/** Walks from the corner to the door of the next room, starting when he has just looked away. */
bool GetsPast(const CityLayout& city, double speed, bool low, double startAt)
{
	const CityLayout::Scene& p = city.Places;
	const Vec3 stops[] = {p.Corner, p.Corner + Vec3{0, -150, 0}, {p.RoomDoor.x, p.Corner.y - 160, p.Corner.z}, p.RoomDoor + Vec3{0, -120, 0}};
	SentryWatch guard;
	guard.Begin();
	for (double t = 0.0; t < SentryWatch::FirstLookAway + 2.0 * SentryWatch::Turning + SentryWatch::Watching + startAt; t += Dt)
	{
		guard.Update(0.0, 0.0, Dt);
	}
	Vec3 here = stops[0];
	for (int n = 1; n < 4; ++n)
	{
		while (Length(stops[n] - here) > speed * Dt)
		{
			here = here + Normalized(stops[n] - here) * (speed * Dt);
			const Vec3 eye = p.Guard + Vec3{0, 0, 165}, body = here + Vec3{0, 0, low ? 80.0 : 130.0};
			Sighting view;
			view.DistanceCm = Length(body - eye);
			// Looking away he faces west, the player is in the east.
			view.OffAxisDeg = 180.0 * (1.0 - guard.Turn());
			view.Exposed = Clear(city, eye, body) ? 1.0 : 0.0;
			view.SpeedCmS = speed;
			view.Low = low;
			guard.Update(SentryWatch::Rate(view), Loudness(view.DistanceCm, HearingRange(Noise::Steps, 0, speed, low)), Dt);
			if (guard.HasSpotted())
			{
				return false;
			}
		}
	}
	return true;
}

void TestGuard(const CityLayout& city)
{
	SentryWatch idle;
	for (int n = 0; n < 6000; ++n)
	{
		idle.Update(0.0, 0.0, Dt);
	}
	EXPECT(idle.IsLookingAway() && idle.Turn() == 0.0); // waits until the player has seen him

	EXPECT(GetsPast(city, 165, false, 0.2)); // the slow walk of the first minutes
	EXPECT(GetsPast(city, 170, true, 0.2));  // crouching
	EXPECT(GetsPast(city, 170, true, 2.0));
	EXPECT(!GetsPast(city, 165, false, 5.5)); // too late

	// Seconds until he recognises a head and chest at the corner, and a whole person in the corridor.
	const auto seconds = [](double exposed)
	{
		SentryWatch guard;
		Sighting view;
		view.DistanceCm = 720;
		view.Exposed = exposed;
		double t = 0.0;
		for (; t < 60.0 && !guard.HasSpotted(); t += Dt)
		{
			guard.Update(SentryWatch::Rate(view), 0.0, Dt);
		}
		return t;
	};
	std::printf("  spotted after %.1f s leaning, %.1f s in the open\n", seconds(0.55), seconds(1.0));
	EXPECT(seconds(0.55) > SentryWatch::Watching * 0.9);
	EXPECT(seconds(1.0) > 0.6 && seconds(1.0) < 2.0);
}
}

int main()
{
	const CityLayout city;
	TestPlaces(city);
	TestGuard(city);
	return Report();
}
