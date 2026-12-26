// What bullets leave behind: every surface has its mark, stronger rounds make bigger ones, and blood spreads and stops.
#include "Check.h"
#include "HitMarks.h"

using namespace PeakCore;

int main()
{
	EXPECT(MarkKindOf(Surface::Concrete) == MarkKind::Stone && MarkKindOf(Surface::Asphalt) == MarkKind::Stone && MarkKindOf(Surface::TileFloor) == MarkKind::Stone);
	EXPECT(MarkKindOf(Surface::Drywall) == MarkKind::Plaster && MarkKindOf(Surface::Wood) == MarkKind::Wood);
	EXPECT(MarkKindOf(Surface::Steel) == MarkKind::Steel && MarkKindOf(Surface::Fabric) == MarkKind::Cloth && MarkKindOf(Surface::Carpet) == MarkKind::Cloth);
	for (int i = 0; i < static_cast<int>(Surface::Count); ++i)
	{
		const Surface made = static_cast<Surface>(i);
		const double rifle = MarkHalfCm(made, 1700, false), pistol = MarkHalfCm(made, 520, false), spent = MarkHalfCm(made, 0, false);
		EXPECT(rifle > pistol && pistol > spent && spent > .5);
		EXPECT(rifle < 6.0 && MarkHalfCm(made, 1700, true) > rifle && MarkHalfCm(made, 1e9, true) < 8.0);
	}
	// Concrete breaks out the most, and no two kinds look alike.
	for (int i = 1; i < static_cast<int>(MarkKind::Count); ++i)
	{
		EXPECT(LookOf(MarkKind::Stone).HalfCm > LookOf(static_cast<MarkKind>(i)).HalfCm);
	}
	double last = -1.0;
	for (double ml = 0.0; ml < 3000.0; ml += 50.0)
	{
		const double radius = PoolRadiusCm(ml);
		EXPECT(radius >= last && radius <= 42.0);
		last = radius;
	}
	EXPECT_NEAR(PoolRadiusCm(170.0), 16.4, .5);

	// A man is hit, falls 80 cm back in most of a second and lies there. The pool is where he lies, and none is left where he stood.
	{
		BloodPool pool;
		const double dt = 1.0 / 90;
		double at3 = 0, at15 = 0;
		int begun = 0;
		for (int i = 0; i < 20 * 90; ++i)
		{
			const double t = i * dt, down = std::min(t / .8, 1.0);
			const Vec3 wound{-80 * down, 0, 130 - 115 * down * down};
			const bool pooled = pool.Step(dt, wound, true, false, 0);
			EXPECT(!pooled || t > .8);
			if (pool.Starts())
			{
				++begun;
				EXPECT_NEAR(pool.Middle().x, -80, 6.0);
			}
			at3 = t < 3 ? pool.Volume() : at3;
			at15 = t < 15 ? pool.Volume() : at15;
		}
		EXPECT(begun == 1);
		EXPECT(PoolRadiusCm(at3) > 14 && PoolRadiusCm(at3) < 24);
		EXPECT(PoolRadiusCm(at15) > 32 && PoolRadiusCm(at15) < 41); // wider than the body that lies on it
		EXPECT(pool.Volume() <= BloodPool::DeadMl + 1);
		// Pushed half a metre on, he bleeds there, and one who gets up again starts anew.
		for (int i = 0; i < 90; ++i)
		{
			pool.Step(dt, {-130, 0, 15}, true, false, 0);
		}
		EXPECT(pool.Starts() && pool.Middle().x == -130 && pool.Volume() < 100);
		EXPECT(!pool.Step(dt, {-130, 0, 15}, false, true, 0) && pool.Volume() == 0);
	}
	// Out cold but alive, only what his wounds give runs into it.
	{
		BloodPool pool;
		for (int i = 0; i < 200; ++i)
		{
			pool.Step(.01, {0, 0, 15}, true, true, .05);
		}
		EXPECT(pool.Volume() > 5 && pool.Volume() < 10.1);
	}
	return Report();
}
