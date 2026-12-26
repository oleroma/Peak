// The men of the playground get all the way round, up and down its stairs, and into none of its walls.
#include "Playground.h"
#include "Check.h"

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

int main()
{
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
