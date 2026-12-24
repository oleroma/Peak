// The city behind the arena, and everything that flickers, flashes or drifts.
#include <algorithm>

#include "Check.h"
#include "Skyline.h"

using namespace PeakCore;

namespace
{
double Share(LampFault fault, double seed)
{
	int on = 0;
	for (int n = 0; n < 6000; ++n)
	{
		on += LampLevel(fault, seed, n * 0.02) > 0.0 ? 1 : 0;
	}
	return on / 6000.0;
}

void Timing()
{
	bool steady = true;
	for (int n = 0; n < 20000; ++n)
	{
		const double level = FireFlicker(n % 7 * 7.31, n * 0.013);
		steady = steady && level > 0.54 && level < 1.06;
	}
	EXPECT(steady); // no fire goes out or explodes
	double stutter = 0.0, dying = 0.0;
	for (int n = 0; n < 20; ++n)
	{
		stutter += Share(LampFault::Stutter, n * 1.37) / 20.0;
		dying += Share(LampFault::Dying, n * 1.37) / 20.0;
	}
	EXPECT(stutter > 0.8 && stutter < 0.99); // a room with one stays readable
	EXPECT(dying > 0.02 && dying < 0.25);
	EXPECT(Share(LampFault::None, 1.0) == 1.0 && Share(LampFault::Buzzing, 1.0) == 1.0 && Share(LampFault::Dead, 1.0) == 0.0);

	// Rare, short, and never all at the same place.
	int flashes = 0, lit = 0, steps = 0;
	bool wasLit = false;
	bool seen[5] = {};
	double strongest = 0.0;
	for (double t = 0.0; t < 3600.0; t += 0.02, ++steps)
	{
		const FlashState f = DistantFlash(t, 5);
		EXPECT(f.Site >= 0 && f.Site < 5 && f.Strength >= 0.0 && f.Strength <= 1.0);
		const bool isLit = f.Strength > 0.001;
		flashes += isLit && !wasLit ? 1 : 0;
		lit += isLit ? 1 : 0;
		seen[f.Site] = seen[f.Site] || isLit;
		strongest = std::max(strongest, f.Strength);
		wasLit = isLit;
	}
	EXPECT(flashes > 40 && flashes < 80);
	EXPECT(lit < steps / 15);
	EXPECT(strongest > 0.8);
	EXPECT(std::all_of(std::begin(seen), std::end(seen), [](bool s) { return s; }));
	EXPECT(DistantFlash(20.0, 0).Strength == 0.0);

	int sparks = 0;
	double burst = 0.0;
	for (int n = 0; n < 10000; ++n)
	{
		const double age = SparkAge(3.2, n * 0.02, burst);
		EXPECT(age < SparkSeconds);
		sparks += age >= 0.0 ? 1 : 0;
	}
	EXPECT(sparks > 500 && sparks < 3000);
}

void Drifting()
{
	for (int seed = 0; seed < 200; ++seed)
	{
		bool clear = true, inRoom = true;
		for (int n = 0; n <= 200; ++n)
		{
			const Drift d = PaperDrift(seed * 0.71, n / 200.0);
			// Over the stump of the wall, which is up to 75 high and 25 thick, and never through floor or ceiling.
			clear = clear && !(d.Offset.y > -25.0 && d.Offset.y < 25.0 && d.Offset.z < 80.0);
			inRoom = inRoom && d.Offset.z > 0.0 && d.Offset.z < CityLayout::StoreyHeight - CityLayout::SlabThickness && d.Offset.y < 340.0;
			const Drift dust = DustDrift(seed * 0.71, n / 200.0);
			inRoom = inRoom && dust.Offset.z > 75.0 && dust.Offset.z < CityLayout::StoreyHeight - CityLayout::SlabThickness && dust.Offset.y < 345.0;
		}
		EXPECT(clear);
		EXPECT(inRoom);
		const Drift rest = PaperDrift(seed * 0.71, 0.8);
		EXPECT(rest.Offset.z < 1.0 && std::fabs(rest.Tilt) < 1e-6 && rest.Offset.y > 25.0);
		EXPECT(PaperDrift(seed * 0.71, 0.0).Size == 0.0 && PaperDrift(seed * 0.71, 1.0).Size == 0.0); // it never pops
	}
}

void Places(const CityLayout& city)
{
	const std::vector<Hole> holes = FindHoles(city);
	int stumps = 0, wires = 0, leaning = 0;
	for (const Hole& h : holes)
	{
		EXPECT_NEAR(Dot(Cross(h.At.X, h.At.Y), h.At.Z), 1.0, 1e-6);
		wires += h.Wire ? 1 : 0;
		leaning += h.At.Z.z < 0.99 ? 1 : 0;
		// Into the building means closer to its middle.
		if (h.At.Z.z > 0.999)
		{
			const Vec3 tower{h.At.Origin.x < 650 ? -2430.0 : 3690.0, 0, h.At.Origin.z};
			EXPECT(Length(h.At.ToWorld({0, 100, 0}) - tower) < Length(h.At.Origin - tower));
		}
	}
	for (const Block& b : city.Blocks)
	{
		stumps += b.Material == Surface::Rubble && b.Half.z < 37.6 && std::fabs(std::max(b.Half.x, b.Half.y) - 200.0) < 0.1
			&& std::fabs(std::min(b.Half.x, b.Half.y) - 12.5) < 0.1 ? 1 : 0;
	}
	std::printf("%zu holes, %d leaning, %d wires\n", holes.size(), leaning, wires);
	EXPECT(static_cast<int>(holes.size()) == stumps); // the tower centres in FindHoles still hold
	EXPECT(holes.size() > 40 && leaning > 10 && wires > 10);

	const std::vector<ParkedCar> cars = FindCars(city);
	const auto count = [&](auto what) { return static_cast<int>(std::count_if(cars.begin(), cars.end(), what)); };
	const int burning = count([](const ParkedCar& c) { return c.Burning; }), lit = count([](const ParkedCar& c) { return c.LightsOn; });
	std::printf("%zu cars, %d burning, %d with their lights on\n", cars.size(), burning, lit);
	EXPECT(burning >= 1 && lit >= 2);
}

void Horizon()
{
	const Skyline sky;
	int kinds[static_cast<int>(District::Count)] = {};
	double tallest = 0.0;
	for (const SkyBlock& b : sky.Blocks)
	{
		++kinds[static_cast<int>(b.Kind)];
		tallest = std::max(tallest, b.Centre.z + b.Half.z);
		EXPECT(b.Half.x > 100.0 && b.Half.y > 100.0 && b.Half.z > 100.0);
		// Nothing may stand in the arena or lean into it.
		const double fall = b.Half.z * 2.0 * std::sin((std::fabs(b.Lean) + std::fabs(b.LeanToo)) * DegToRad);
		EXPECT(!Skyline::OnPlot(b.Centre.x, b.Centre.y, std::max(b.Half.x, b.Half.y) + fall * 0.5));
	}
	std::printf("%zu blocks: %d lit, %d dark, %d burning, %d whole, tallest %.0f, %zu lamps\n", sky.Blocks.size(), kinds[0], kinds[1], kinds[2], kinds[3], tallest, sky.Lamps.size());
	EXPECT(sky.Blocks.size() > 800 && sky.Blocks.size() < 3500);
	EXPECT(kinds[1] > kinds[0] && kinds[0] > 150 && kinds[2] > 15 && kinds[3] > 5);
	EXPECT(sky.Lamps.size() > 200);
	for (const SkyLamp& l : sky.Lamps)
	{
		EXPECT(!Skyline::OnPlot(l.At.x, l.At.y, 0.0));
	}

	// A fire on every side, and never so many columns in one direction that they pile up on the screen.
	EXPECT(sky.Fires.size() == static_cast<size_t>(Skyline::FireCount));
	const Vec3 eye{Skyline::PlotX, 0, 9000};
	for (int look = 0; look < 72; ++look)
	{
		const double angle = look * Pi / 36.0;
		int across = 0;
		bool inView = false;
		for (const SkyFire& f : sky.Fires)
		{
			const Vec3 d = f.Base - eye;
			const double off = std::fabs(std::remainder(std::atan2(d.y, d.x) - angle, 2.0 * Pi));
			inView = inView || off < Pi / 4.0;
			across += off < std::atan(f.Width * 0.5 / std::hypot(d.x, d.y)) ? 1 : 0;
		}
		EXPECT(inView);
		EXPECT(across <= 3);
	}
	const Skyline again;
	EXPECT(again.Blocks.size() == sky.Blocks.size() && again.Blocks.back().Centre.x == sky.Blocks.back().Centre.x);
}
}

int main()
{
	Timing();
	Drifting();
	Places(CityLayout());
	Horizon();
	return Report();
}
