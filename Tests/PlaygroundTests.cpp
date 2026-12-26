// The men of the playground get all the way round, up and down its stairs, and into none of its walls.
#include "Playground.h"
#include "Check.h"
#include "CornerStage.h"

using namespace PeakCore;

namespace
{
struct Walker
{
	Vec3 Feet, Velocity;
	double Yaw = 0.0;
	LegDrive Legs;

	/** The highest thing under his feet that he can step onto. Hits says that he stands in something higher. */
	bool Go(const PlayWish& wish, const std::vector<PlayBox>& boxes, double dt)
	{
		Yaw += Clamp(std::remainder(wish.YawDeg - Yaw, 360.0), -240.0 * dt, 240.0 * dt);
		Legs.Guard = true;
		Velocity = Legs.Update(Velocity, wish.Move * (wish.Runs ? GuardLegs::Run : GuardLegs::Walk), 3.5, dt);
		Feet += Velocity * dt;
		double under = -1000.0;
		bool hits = false;
		for (const PlayBox& box : boxes)
		{
			if (Feet.x > box.Low.x && Feet.x < box.High.x && Feet.y > box.Low.y && Feet.y < box.High.y)
			{
				under = box.High.z <= Feet.z + 45.0 ? std::max(under, box.High.z) : under;
			}
			// With his shoulders.
			const bool inside = Feet.x > box.Low.x - 25.0 && Feet.x < box.High.x + 25.0 && Feet.y > box.Low.y - 25.0 && Feet.y < box.High.y + 25.0;
			hits |= inside && box.High.z > Feet.z + 60.0 && box.Low.z < Feet.z + 150.0;
		}
		Feet.z = under;
		return hits;
	}
};
}

namespace
{
/** Nobody comes near a cover on his round, and one gets past every one of them. */
void CoversAreOutOfTheWay()
{
	const std::vector<PlayBox> covers = Playground::Covers();
	double nearest = 1e9;
	for (const std::vector<PlayPoint>& round : Playground::Rounds()) for (size_t i = 0; i < round.size(); ++i)
	{
		const Vec3 from = round[i].At, to = round[(i + 1) % round.size()].At;
		for (int part = 0; part <= 100; ++part)
		{
			const Vec3 at = from + (to - from) * (part / 100.0);
			for (const PlayBox& box : covers)
			{
				nearest = std::min(nearest, std::hypot(at.x - Clamp(at.x, box.Low.x, box.High.x), at.y - Clamp(at.y, box.Low.y, box.High.y)));
			}
		}
	}
	std::printf("covers at least %.0f cm off everybody's round\n", nearest);
	EXPECT(nearest > 85.0);
	for (const PlayBox& box : covers)
	{
		EXPECT(box.High.x > box.Low.x && box.High.y > box.Low.y && box.High.z > box.Low.z);
		EXPECT(std::fabs(box.Low.y) < Playground::Long - 70.0 && std::fabs(box.High.y) < Playground::Long - 70.0 && box.High.x < Playground::Wide - 70.0);
	}
}

/** Behind the first post nobody is seen, and a lean alone brings the eye past either side of it, with the sights up. */
void PostIsPeekedFromBothSides()
{
	const Playground::PlayPost post = Playground::Posts[0];
	EXPECT(post.Wide > 62.0);
	World around;
	for (const PlayBox& box : Playground::Boxes())
	{
		// The place 45 cm in front of it is the middle of the world.
		const Vec3 off{Playground::CoverAt - 45.0, post.Y, 0};
		around.Blocks.push_back({box.Low - off, box.High - off});
	}
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870})
	{
		Carrier c;
		c.Plays = c.Aiming = true;
		c.Id = id;
		c.Around = around;
		const double dt = 1.0 / 144;
		for (double t = 0.0; t < 1.2; t += dt) { c.Step(dt); }
		EXPECT(!c.Ready.Free());
		for (int peek = 0; peek < 6; ++peek)
		{
			const int side = peek % 2 == 0 ? 1 : -1;
			for (double t = 0.0; t < .5; t += dt)
			{
				c.Roll = MoveTowards(c.Roll, 32.0 * side, 300.0 * dt);
				c.Step(dt);
			}
			EXPECT((side * LeanPose{c.Lean, c.Posture()}.Eye().y > post.Wide * .5 + 3.0));
			EXPECT(c.Ready.Free() && std::fabs(c.Handling.UpDeg()) < 2.0 && c.Ads * c.Handling.Level() > .98);
			EXPECT(c.Inside() < .5);
		}
	}
}
}

int main()
{
	CoversAreOutOfTheWay();
	PostIsPeekedFromBothSides();
	constexpr double Step = 1.0 / 60.0;
	const std::vector<PlayBox> boxes = Playground::Boxes();
	for (const std::vector<PlayPoint>& round : Playground::Rounds())
	{
		Walker he;
		he.Feet = round.back().At;
		PlayRunner mind(round);
		size_t next = 0;
		int hits = 0, climbs = 0;
		bool over = false;
		for (int frame = 0; frame < 120 * 60 && next < 2 * round.size(); ++frame)
		{
			const PlayWish wish = mind.Update(he.Feet, he.Yaw, over, Step);
			climbs += wish.Climbs && !over ? 1 : 0;
			const double beyond = Dot(he.Feet - Playground::Wall().Middle, Playground::Wall().Way);
			over = wish.Climbs || (over && beyond < 60.0);
			hits += he.Go(wish, boxes, Step) && !over ? 1 : 0;
			const Vec3 gap = round[next % round.size()].At - he.Feet;
			next += std::hypot(gap.x, gap.y) < 62.0 && std::fabs(gap.z) < 60.0 ? 1 : 0;
		}
		EXPECT(next == 2 * round.size());
		EXPECT(hits == 0);
		int walls = 0;
		for (const PlayPoint& point : round)
		{
			walls += point.Over ? 2 : 0;
		}
		std::printf("next %d of %d, hits %d, climbs %d\n", static_cast<int>(next), static_cast<int>(2 * round.size()), hits, climbs);
		EXPECT(climbs == walls);
	}

	// Somebody runs up the stair, round and down again, and the other one is behind him all the way.
	Walker first, second;
	first.Feet = Playground::Rounds()[0].back().At;
	second.Feet = first.Feet + Vec3{-300, 0, 0};
	PlayRunner leads(Playground::Rounds()[0]);
	PlayFollower follows;
	double farthest = 0.0;
	int hits = 0;
	for (int frame = 0; frame < 60 * 60; ++frame)
	{
		first.Go(leads.Update(first.Feet, first.Yaw, false, Step), boxes, Step);
		hits += second.Go(follows.Update(second.Feet, first.Feet, second.Yaw), boxes, Step) ? 1 : 0;
		farthest = std::max(farthest, Length(first.Feet - second.Feet));
	}
	std::printf("follower at most %.0f behind, hits %d\n", farthest, hits);
	EXPECT(farthest < 1100.0);
	EXPECT(hits == 0);
	return Report();
}
