// Which edges of a block are corners, which run on, and where something stands on a face.
#include <chrono>

#include "Check.h"
#include "EdgeCover.h"
#include "Soil.h"

using namespace PeakCore;

namespace
{
Block Box(const Vec3& low, const Vec3& high, Moment when = Moment::Always)
{
	Block b;
	b.Box.Origin = (low + high) * 0.5;
	b.Half = (high - low) * 0.5;
	b.Material = Surface::Drywall;
	b.When = when;
	return b;
}

bool Open(const EdgeData& e, int along, int low, int high) { return (e.Open >> (along * 4 + low + 2 * high)) & 1; }
bool Corner(const EdgeData& e, int face, int side) { return (e.Corners[static_cast<size_t>(face / 3)] >> (face % 3 * 4 + side)) & 1; }
}

int main()
{
	// A floor, and a wall of two blocks on it, one behind the other in x.
	const std::vector<Block> blocks{Box({-500, -500, -20}, {500, 500, 0}), Box({-100, 0, 0}, {0, 10, 250}), Box({0, 0, 0}, {100, 10, 250}), Box({200, 0, 0}, {250, 50, 50}, Moment::Before)};
	const EdgeCover cover(blocks);
	const EdgeData wall = cover.Look(blocks[1]);
	EXPECT(Open(wall, 2, 0, 0) && Open(wall, 2, 0, 1)); // the free end of the wall
	EXPECT(!Open(wall, 2, 1, 0) && !Open(wall, 2, 1, 1)); // the seam to the next block
	EXPECT(Open(wall, 0, 0, 1) && Open(wall, 0, 1, 1)); // along the top
	EXPECT(!Open(wall, 0, 0, 0)); // where it stands
	EXPECT(Corner(wall, 2, 2) && Corner(wall, 3, 2)); // the foot of both sides (faces -y and +y, their -z edge)
	EXPECT(!Corner(wall, 2, 3) && !Corner(wall, 2, 1)); // neither the top nor the seam
	EXPECT_NEAR(wall.Centre.x, -50, 1e-9);

	const EdgeData box = cover.Look(blocks[3]);
	EXPECT(Open(box, 0, 1, 1) && Corner(box, 0, 2));
	EXPECT(cover.Look(blocks[0]).Open == 4095);

	// Leaning with everything around it changes nothing.
	std::vector<Block> leaning = blocks;
	const double c = std::cos(0.26), s = std::sin(0.26);
	for (Block& b : leaning)
	{
		const auto turn = [&](const Vec3& v) { return Vec3{c * v.x + s * v.z, v.y, -s * v.x + c * v.z}; };
		b.Box = {turn(b.Box.Origin), turn(b.Box.X), turn(b.Box.Y), turn(b.Box.Z)};
	}
	const EdgeData tilted = EdgeCover(leaning).Look(leaning[1]);
	EXPECT(tilted.Open == wall.Open && tilted.Corners == wall.Corners);
	EXPECT_NEAR(tilted.Centre.x, wall.Centre.x, 1e-6);

	// The whole city, in the time the game has for it.
	const CityLayout city;
	const auto start = std::chrono::steady_clock::now();
	const EdgeCover all(city.Blocks);
	size_t open = 0, others = 0;
	for (const Block& b : city.Blocks)
	{
		const EdgeData e = all.Look(b);
		EXPECT(e.Open >= 0 && e.Open < 4096 && e.Corners[0] < 4096 && e.Corners[1] < 4096);
		open += static_cast<size_t>(e.Open == 4095);
		others += static_cast<size_t>(HasOtherFinish(b));
	}
	const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
	std::printf("%zu blocks in %.0f ms, %zu free on all sides, %zu with another finish\n", city.Blocks.size(), ms, open, others);
	EXPECT(ms < 1500);

	// Which blocks get another finish, how dirty they are, and where their tiles start.
	const Soil soil(city);
	size_t paved = 0, slabs = 0, panels = 0, clean = 0, filthy = 0;
	for (const Block& b : city.Blocks)
	{
		const bool other = HasOtherFinish(b);
		paved += static_cast<size_t>(other && b.Material == Surface::Concrete);
		slabs += static_cast<size_t>(other && b.Material == Surface::TileFloor);
		panels += static_cast<size_t>(other && b.Material == Surface::White);
		const double dirt = soil.Of(b);
		EXPECT(dirt > 0.0 && dirt <= 1.0);
		clean += static_cast<size_t>(dirt < 0.25);
		filthy += static_cast<size_t>(dirt >= 1.0);
		if (b.Material == Surface::Asphalt)
		{
			EXPECT(dirt >= 1.0 && Dot(soil.ZeroOf(b), soil.ZeroOf(b)) == 0.0);
		}
	}
	EXPECT(paved >= 4 && slabs > 0 && panels > 20);
	EXPECT(clean > 1000 && filthy > 1000);
	const auto at = [&](Region where, const Vec3& place)
	{
		Block b;
		b.Box.Origin = city.FrameOf(where).ToWorld(place);
		b.Material = Surface::Drywall;
		return b;
	};
	const Block here = at(Region::Birch, {-900, 300, 5 * 360.0 + 100}), there = at(Region::Birch, {1100, -1100, 5 * 360.0 + 300}), above = at(Region::Birch, {-900, 300, 20 * 360.0 + 100});
	EXPECT(soil.Of(here) == soil.Of(there) && soil.Of(above) > soil.Of(here));
	EXPECT(soil.Of(at(Region::Birch, {-3000, 0, 100})) >= 1.0); // the street
	EXPECT_NEAR(cover.Look(blocks[1], {-50, 0, 0}).Centre.x, 0, 1e-9);
	EXPECT_NEAR(soil.ZeroOf(here).x, city.FrameOf(Region::Birch).Origin.x, 1e-9);
	EXPECT(open < city.Blocks.size() / 2 && others > 5);
	return Report();
}
