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
			EXPECT(city.TowerAt(h.At.ToWorld({0, 100, 100}), 0) != Region::Street);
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

	int cars = 0, burning = 0, lit = 0;
	for (const Placed& p : city.Outdoor)
	{
		const std::string_view model = p.Model;
		if (Inside(city.Plan.Play, p.At.Origin, 2000.0) && (model.rfind("Street/Car", 0) == 0 || model.rfind("Street/WreckBurnt", 0) == 0))
		{
			const bool part = model.find(':') != std::string_view::npos;
			cars += part ? 0 : 1;
			lit += part && model.substr(model.find(':')) == ":Lamps" ? 1 : 0;
			burning += std::any_of(city.Fires.begin(), city.Fires.end(), [&](const Fire& f) { return Length(f.Position - p.At.Origin) < 130.0; }) && !part ? 1 : 0;
		}
	}
	std::printf("%d cars near by, %d burning, %d with their lights on\n", cars, burning, lit);
	EXPECT(cars > 80 && burning >= 3 && lit > 20);
}

/** A box seen from above, with what a leaning one adds on every side. */
struct Shadow
{
	Vec3 Middle, X, Y;
	double HalfX, HalfY;

	explicit Shadow(const SkyBlock& b) : Middle{b.Centre.x, b.Centre.y, 0}
	{
		const double yaw = b.Yaw * DegToRad, fall = b.Half.z * std::sin((std::fabs(b.Lean) + std::fabs(b.LeanToo)) * DegToRad);
		X = {std::cos(yaw), std::sin(yaw), 0};
		Y = Outwards(X);
		// The slabs of a gable roof are measured along the slope.
		HalfX = b.Half.x * std::cos(b.LeanToo * DegToRad) + fall;
		HalfY = b.Half.y * std::cos(b.Lean * DegToRad) + fall;
	}
	double Along(const Vec3& axis) const { return HalfX * std::fabs(Dot(X, axis)) + HalfY * std::fabs(Dot(Y, axis)); }
	/** Whether it reaches into a rectangle with its own axes, its origin in the middle. */
	bool Touches(const Frame& f, double halfX, double halfY) const
	{
		const Vec3 at = f.ToLocal({Middle.x, Middle.y, f.Origin.z}), gap = Middle - Vec3{f.Origin.x, f.Origin.y, 0};
		return std::fabs(at.x) < halfX + Along(f.X) && std::fabs(at.y) < halfY + Along(f.Y)
			&& std::fabs(Dot(gap, X)) < HalfX + halfX * std::fabs(Dot(f.X, X)) + halfY * std::fabs(Dot(f.Y, X))
			&& std::fabs(Dot(gap, Y)) < HalfY + halfX * std::fabs(Dot(f.X, Y)) + halfY * std::fabs(Dot(f.Y, Y));
	}
	bool Covers(const Vec3& p) const
	{
		const Vec3 gap{p.x - Middle.x, p.y - Middle.y, 0};
		return std::fabs(Dot(gap, X)) <= HalfX + 1.0 && std::fabs(Dot(gap, Y)) <= HalfY + 1.0;
	}
};

/** The streets of the plan go on, and between them and the grid stands a city. */
void Joins(const Skyline& sky, const StreetPlan& plan)
{
	int leave = 0;
	for (const StreetPlan::Street& street : plan.Streets)
	{
		for (const Vec3& end : {street.From, street.To})
		{
			if (Inside(plan.Whole, end, -50.0))
			{
				continue;
			}
			++leave;
			const auto same = [&](const StreetPlan::Street& way)
			{
				const Vec3& near = Length(way.From - end) < Length(way.To - end) ? way.From : way.To;
				return Length(near - end) < 1.0 && way.Half == street.Half && way.Walk == street.Walk && way.Length() > Skyline::GoesOn && std::fabs(std::fabs(Dot(way.Along(), street.Along())) - 1.0) < 1e-9;
			};
			EXPECT(std::any_of(sky.Ways.begin(), sky.Ways.end(), same));
		}
	}
	EXPECT(leave >= 4 && static_cast<int>(sky.Ways.size()) == leave);

	std::vector<Shadow> shadows;
	for (const SkyBlock& b : sky.Blocks)
	{
		shadows.emplace_back(b);
	}
	for (const StreetPlan::Street& way : sky.Ways)
	{
		// Free of houses to its very end, and lined with them on both sides. Eaves and leaning ruins hang over the pavement.
		const double length = way.Length();
		const Frame road{way.Axes().ToWorld({length * 0.5, 0, 0}), way.Along(), Outwards(way.Along()), {0, 0, 1}};
		std::vector<const Shadow*> beside;
		bool free = true;
		for (size_t n = 0; n < shadows.size(); ++n)
		{
			free = free && !shadows[n].Touches(road, length * 0.5, way.Half - (sky.Blocks[n].Kind == District::Burning ? way.Walk : 40.0));
			if (sky.Blocks[n].Centre.z - sky.Blocks[n].Half.z < Skyline::GroundZ + 1.0 && shadows[n].Touches(road, length * 0.5, way.Half + 400.0))
			{
				beside.push_back(&shadows[n]);
			}
		}
		EXPECT(free);
		for (const double side : {-1.0, 1.0})
		{
			int walls = 0, places = 0;
			for (double at = 200.0; at < length - 200.0; at += 100.0)
			{
				// Where two streets meet at a slant there is no room for a house between them.
				const auto taken = [&](double back)
				{
					const Vec3 p = way.Axes().ToWorld({at, side * (way.Half + back), 0});
					return !sky.InGap(p.x, p.y) || std::any_of(sky.Ways.begin(), sky.Ways.end(), [&](const StreetPlan::Street& other)
					{
						const Vec3 there = other.Axes().ToLocal(p);
						return &other != &way && std::fabs(there.y) < other.Half && there.x > 0.0 && there.x < other.Length();
					});
				};
				if (taken(100.0) || taken(600.0) || taken(1300.0))
				{
					continue;
				}
				++places;
				const Vec3 behind = way.Axes().ToWorld({at, side * (way.Half + 300.0), 0});
				walls += std::any_of(beside.begin(), beside.end(), [&behind](const Shadow* s) { return s->Covers(behind); }) ? 1 : 0;
			}
			// The rest are crossings and gaps. A street that runs across the grid leaves corners too sharp to build in.
			const bool slanting = std::fabs(way.Along().x) > 0.3 && std::fabs(way.Along().y) > 0.3;
			EXPECT(places < 60 || walls > places * (slanting ? 0.4 : 0.6));
		}
		int lamps = 0, cars = 0;
		for (const SkyLamp& lamp : sky.Lamps)
		{
			const Vec3 at = way.Axes().ToLocal(lamp.At);
			const bool here = at.x > 0.0 && at.x < length && std::fabs(at.y) < way.Half;
			lamps += here && lamp.Kind == CarLight::Street ? 1 : 0;
			cars += here && lamp.Kind != CarLight::Street ? 1 : 0;
		}
		EXPECT(lamps >= 6 && (cars >= 12 || way.Traffic < 0.5));
	}
}

void Horizon(const StreetPlan& plan)
{
	const Skyline sky(plan);
	int kinds[static_cast<int>(District::Count)] = {}, beside = 0;
	double tallest = 0.0;
	Vec3 low{1e30, 1e30, 0}, high{-1e30, -1e30, 0};
	for (const Vec3& at : plan.Whole)
	{
		low = {std::min(low.x, at.x), std::min(low.y, at.y), 0};
		high = {std::max(high.x, at.x), std::max(high.y, at.y), 0};
	}
	const Frame whole{(low + high) * 0.5};
	for (size_t n = 0; n < sky.Blocks.size(); ++n)
	{
		const SkyBlock& b = sky.Blocks[n];
		++kinds[static_cast<int>(b.Kind)];
		beside += sky.InGap(b.Centre.x, b.Centre.y) ? 1 : 0;
		tallest = std::max(tallest, b.Centre.z + b.Half.z);
		EXPECT(b.Half.x > 3.0 && b.Half.y > 3.0 && b.Half.z > 3.0 && b.Half.x < 6200.0 && b.Half.y < 6200.0);
		EXPECT(!Shadow(b).Touches(whole, (high.x - low.x) * 0.5 + 50.0, (high.y - low.y) * 0.5 + 50.0));
		// On the ground, or on something of the same house that reaches up to it.
		const double foot = b.Centre.z - b.Half.z * std::cos(b.Lean * DegToRad) * std::cos(b.LeanToo * DegToRad);
		bool held = foot < Skyline::GroundZ + 1.0 || b.Look == Front::Roof;
		for (size_t back = 1; back <= 40 && back <= n && !held; ++back)
		{
			const SkyBlock& under = sky.Blocks[n - back];
			// A tank stands on four thin legs, so either may be the wider one.
			held = foot < under.Centre.z + under.Half.z + 1.0 && foot > under.Centre.z - under.Half.z - 1.0 && (Shadow(under).Covers(b.Centre) || Shadow(b).Covers(under.Centre));
		}
		EXPECT(held);
	}
	std::printf("%zu boxes, %d of them between the plan and the grid: %d lit, %d dark, %d burning, %d whole, tallest %.0f, %zu pieces of ground, %zu lamps, %zu streets go on\n", sky.Blocks.size(), beside, kinds[0],
		kinds[1], kinds[2], kinds[3], tallest, sky.Roads.size(), sky.Lamps.size(), sky.Ways.size());
	// Twelve triangles each. The 780M draws them all.
	EXPECT(sky.Blocks.size() > 8000 && sky.Blocks.size() < 14000 && beside > 600);
	EXPECT(kinds[1] > kinds[0] && kinds[0] > 2000 && kinds[2] > 100 && kinds[3] > 20);
	EXPECT(tallest > 20000.0 && tallest < 40000.0);
	EXPECT(sky.Roads.size() > 1000 && sky.Roads.size() < 1500);
	EXPECT(sky.Lamps.size() > 1000 && sky.Lamps.size() < 3000);
	int lamps[static_cast<int>(CarLight::Count)] = {};
	for (const SkyLamp& l : sky.Lamps)
	{
		++lamps[static_cast<int>(l.Kind)];
		EXPECT(!Inside(plan.Whole, l.At, -50.0));
	}
	EXPECT(std::all_of(std::begin(lamps), std::end(lamps), [](int n) { return n > 30; }));
	Joins(sky, plan);

	// A fire on every side, none in the plan, and never so many columns in one direction that they pile up on the screen.
	EXPECT(sky.Fires.size() == static_cast<size_t>(Skyline::FireCount) && sky.Smokes.size() <= 8);
	EXPECT(sky.Glows.size() == static_cast<size_t>(Skyline::GlowCount)); // as many as M_NightSky has room for
	const Vec3 eye{Skyline::PlotX, 0, 9000};
	for (const SkyFire& f : sky.Fires)
	{
		EXPECT(!Inside(plan.Whole, f.Base, 2000.0));
	}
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
	const Skyline again(plan);
	EXPECT(again.Blocks.size() == sky.Blocks.size() && again.Blocks.back().Centre.x == sky.Blocks.back().Centre.x);
}

/** What stands beyond the last street all around does not hang on the plan, so a tower moved today moves no skyline. */
void SameFarAway(const Skyline& a, const Skyline& b)
{
	const auto far = [](const Skyline& sky)
	{
		std::vector<double> places;
		for (const SkyBlock& block : sky.Blocks)
		{
			if (std::max(std::fabs(block.Centre.x), std::fabs(block.Centre.y)) > 40000.0 && block.Kind != District::Burning && block.Kind != District::Whole)
			{
				places.push_back(block.Centre.x * 3.0 + block.Centre.y);
			}
		}
		return places;
	};
	const std::vector<double> one = far(a), other = far(b);
	std::printf("%zu and %zu boxes far away\n", one.size(), other.size());
	EXPECT(std::fabs(static_cast<double>(one.size()) / static_cast<double>(other.size()) - 1.0) < 0.05);
}

void Beams(const CityLayout& city)
{
	const std::vector<Frame> beams = FindBeams(city);
	EXPECT(beams.size() > 10 && beams.size() <= static_cast<size_t>(MostBeams));
	for (size_t n = 0; n < beams.size(); ++n)
	{
		EXPECT_NEAR(Length(beams[n].X), 1.0, 1e-9);
		EXPECT(beams[n].X.z < 0.0 && Inside(city.Plan.Play, beams[n].Origin, 1600.0)); // down on the road
		for (size_t other = 0; other < n; ++other)
		{
			EXPECT(Length(beams[n].Origin - beams[other].Origin) >= 700.0);
		}
	}
}

void Hours()
{
	const auto light = [](const Vec3& colour) { return colour.x * 0.3 + colour.y * 0.59 + colour.z * 0.11; };
	const HourLook night = LookOfHour(0.0), dusk = LookOfHour(1.0);
	EXPECT(night.Moon == 1.0 && night.SkyLight == 1.0 && light(night.High) == 0.0 && light(night.Low) == 0.0 && light(night.Band) == 0.0);
	EXPECT(dusk.Moon == 0.0 && dusk.Photo == 0.0);
	EXPECT(dusk.High.z > dusk.High.y * 2.0 && dusk.High.y > dusk.High.x); // deep blue
	EXPECT(dusk.Band.x > dusk.Band.y * 2.0 && dusk.Band.y > dusk.Band.z * 2.0);
	EXPECT(light(dusk.Low) < 0.15 && light(dusk.High) < 0.05); // a lit window gives 0.5 to 2
	for (double hour = 0.0; hour < 1.0; hour += 0.05)
	{
		const HourLook now = LookOfHour(hour), later = LookOfHour(hour + 0.05);
		EXPECT(later.Moon < now.Moon && later.Photo < now.Photo && later.SkyLight < now.SkyLight);
		EXPECT(light(later.High) > light(now.High) && light(later.Haze) > light(now.Haze) && light(later.Mist) > light(now.Mist) && light(later.Floor) > light(now.Floor));
	}
	EXPECT(LookOfHour(-1.0).Moon == 1.0 && LookOfHour(7.0).Moon == 0.0);

	// How much of a light is left of it in the haze of a street and on the way down from a top floor.
	const auto left = [](double from, double to, double far)
	{
		const auto layer = [&](double density, double falloff)
		{
			const double fall = falloff * (to - from) / 1000.0;
			return density / 1000.0 * std::exp2(-falloff * from / 1000.0) * (std::fabs(fall) > 1e-4 ? (1.0 - std::exp2(-fall)) / (fall * std::log(2.0)) : 1.0) * far;
		};
		return std::exp2(-layer(CityAir::Density, CityAir::Falloff) - layer(CityAir::DustDensity, CityAir::DustFalloff));
	};
	std::printf("the haze leaves %.2f at 100 m down a street, %.2f at 170 m, %.2f of a street 300 m away from the top floor\n", left(165, 165, 10000), left(165, 165, 17000), left(10600, 0, 31800));
	EXPECT(left(165, 165, 4000) > 0.65 && left(165, 165, 10000) < 0.5 && left(165, 165, 17000) < 0.27);
	EXPECT(left(10600, 0, 31800) > 0.37);
}
}

int main()
{
	Timing();
	Drifting();
	Hours();
	const CityLayout city;
	Places(city);
	Beams(city);
	Horizon(city.Plan);
	Horizon(StreetPlan::TheCorner());
	SameFarAway(Skyline(city.Plan), Skyline(StreetPlan::TheCorner()));
	return Report();
}
