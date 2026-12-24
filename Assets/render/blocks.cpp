// Prints the blocks around a point, with what EdgeCover.h finds out about them, for Assets/render/surfaces.py.
#include <cstdio>
#include <cstdlib>

#include "EdgeCover.h"

int main(int argc, char** argv)
{
	using namespace PeakCore;
	if (argc != 5)
	{
		std::fprintf(stderr, "blocks x y z reach (cm)\n");
		return 1;
	}
	const Vec3 at{std::atof(argv[1]), std::atof(argv[2]), std::atof(argv[3])};
	const double reach = std::atof(argv[4]);
	const CityLayout city;
	const EdgeCover cover(city.Blocks);
	for (const Block& b : city.Blocks)
	{
		const Vec3 d = at - b.Box.Origin;
		const Vec3 off{std::max(std::abs(Dot(d, b.Box.X)) - b.Half.x, 0.0), std::max(std::abs(Dot(d, b.Box.Y)) - b.Half.y, 0.0), std::max(std::abs(Dot(d, b.Box.Z)) - b.Half.z, 0.0)};
		if (b.When == Moment::Before || Length(off) > reach)
		{
			continue;
		}
		const EdgeData e = cover.Look(b);
		std::printf("%d %d", static_cast<int>(b.Material), HasOtherFinish(b) ? 1 : 0);
		for (const Vec3& v : {b.Box.Origin, b.Box.X, b.Box.Y, b.Box.Z, b.Half, e.Centre})
		{
			std::printf(" %.5f %.5f %.5f", v.x, v.y, v.z);
		}
		std::printf(" %d %d %d\n", e.Open, e.Corners[0], e.Corners[1]);
	}
}
