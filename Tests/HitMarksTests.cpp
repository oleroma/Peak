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
	return Report();
}
