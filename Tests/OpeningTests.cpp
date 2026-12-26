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

/** The city turned so that the axes of its top floor are those of the world, because all spots below are written down like that. */
CityLayout LaidStraight()
{
	CityLayout city;
	const Frame top = city.Places.Top;
	const auto turn = [&](const Vec3& v) { return Vec3{Dot(v, top.X), Dot(v, top.Y), Dot(v, top.Z)}; };
	for (Block& b : city.Blocks)
	{
		b.Box = {top.ToLocal(b.Box.Origin), turn(b.Box.X), turn(b.Box.Y), turn(b.Box.Z)};
	}
	for (NavNode& n : city.Nodes)
	{
		n.Position = top.ToLocal(n.Position);
	}
	CityLayout::Scene& p = city.Places;
	for (Vec3* spot : {&p.WakeUp, &p.Corner, &p.Guard, &p.RoomDoor, &p.Pistol, &p.Ambush, &p.AmbushDoor})
	{
		*spot = top.ToLocal(*spot);
	}
	return city;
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

/** The room for the fight: what hides the player, and what a lean out of it shows. */
void TestCover(const CityLayout& city)
{
	const Vec3 floor = city.Places.WakeUp - Vec3{640, 260, 0};
	const Vec3 door = city.Places.AmbushDoor, gallery = floor + Vec3{1010, -300, 0};
	struct Cover { Vec3 Stand, Threat; double Side; };
	const Cover covers[] = {
		{{225, -405, 0}, door, -1},   // the drawers and the column, inside the first doorway
		{{640, -560, 0}, door, -1},   // tall cupboards near the far door
		{{810, -770, 0}, gallery, -1}}; // the far doorway itself, against somebody coming along the windows
	BlockIndex index;
	index.Build(city.Blocks);
	const auto leaning = [&](const Cover& c, double degrees, double crouch)
	{
		LeanPose pose;
		pose.AngleDeg = degrees * c.Side;
		pose.Posture.Crouch = crouch;
		const Vec3 e = pose.Eye(0.0), feet = floor + c.Stand, way = Normalized(c.Threat - feet);
		return feet + Vec3{-way.y * e.y, way.x * e.y, e.z};
	};
	for (const Cover& c : covers)
	{
		EXPECT(index.CanStand(floor + c.Stand));
		for (const double height : {130.0, 165.0})
		{
			EXPECT(!Clear(city, leaning(c, 0, 0), c.Threat + Vec3{0, 0, height}));
			EXPECT(!Clear(city, floor + c.Stand + Vec3{0, 0, 130}, c.Threat + Vec3{0, 0, height}));
			EXPECT(Clear(city, leaning(c, LeanPose::FullLeanDeg, 0), c.Threat + Vec3{0, 0, height}));
		}
	}

	// Behind the tipped desk one can crouch, and shoot over it.
	const Vec3 behind = floor + Vec3{489, -939, 0};
	EXPECT(index.CanStand(behind));
	EXPECT(!Clear(city, behind + Vec3{0, 0, 80}, door + Vec3{0, 0, 130}));
	EXPECT(Clear(city, behind + Vec3{0, 0, 117}, door + Vec3{0, 0, 130}));
}

/** All the furniture leaves a metre or more free along the routes, not only the width of one body. */
void TestRoutesAreWide(const CityLayout& city)
{
	const Vec3 floor = city.Places.WakeUp - Vec3{640, 260, 0};
	BlockIndex index;
	index.Build(city.Blocks);
	static constexpr double Legs[][4] = {
		{640, 200, 600, 0}, {600, 0, 600, -200}, {600, -200, 205, -200}, {205, -200, -150, -200}, {-150, -200, -650, -200}, {205, -200, 205, -430},
		{205, -430, 520, -640}, {520, -640, 760, -700}, {760, -700, 1010, -700}, {1010, -700, 1010, -300}, {1010, -300, 1010, 150},
		{1010, 150, 1010, 600}, {1010, 600, 660, 600}, {520, -640, 300, -950}, {1010, -700, 1010, -1000}};
	for (const auto& leg : Legs)
	{
		const Vec3 from = floor + Vec3{leg[0], leg[1], 0}, to = floor + Vec3{leg[2], leg[3], 0}, way = Normalized(to - from);
		const double aside = leg[0] < 700 && leg[1] > 100 ? 15.0 : 27.0; // plus the radius of a body; the living room door is narrower
		const Vec3 across{-way.y * aside, way.x * aside, 0};
		EXPECT(index.CanWalk(from, to));
		EXPECT(index.CanWalk(from + across, to + across));
		EXPECT(index.CanWalk(from - across, to - across));
	}
	int nodes = 0;
	for (const NavNode& n : city.Nodes)
	{
		nodes += n.Where == Region::Birch && n.Storey == CityLayout::BirchStoreys - 1 ? 1 : 0;
	}
	EXPECT(nodes == 26);
}

void TestFirstSquad()
{
	EXPECT(FirstSquad::Comes(3, 1) == 3 && FirstSquad::Comes(1, 1) == 1); // one death is a lesson
	int left = 3, deaths = 0;
	while (left > 0 && deaths < 20)
	{
		const int next = FirstSquad::Comes(left, ++deaths);
		EXPECT(next <= left && FirstSquad::Waits(deaths + 1) >= FirstSquad::Waits(deaths));
		left = next;
	}
	EXPECT(deaths >= 4 && deaths <= 6); // whoever never hits anybody gets past all the same
	// On the floor he woke up on they come, one landing further down they don't.
	EXPECT(FirstSquad::Meets(9720.0, 9720.0) && !FirstSquad::Meets(9720.0 - 0.5 * CityLayout::StoreyHeight, 9720.0));
}
}

int main()
{
	const CityLayout city = LaidStraight();
	TestPlaces(city);
	TestGuard(city);
	TestCover(city);
	TestRoutesAreWide(city);
	TestFirstSquad();
	return Report();
}
