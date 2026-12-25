// The city around the plot, and the timing of everything that flickers, flashes or drifts.
//
// Minutes after the attack: most districts are dark, some still have light, and several places burn.
// The ring of blocks that closes the arena belongs to CityLayout. This starts behind it.
//
// All timing is a pure function of a seed and the clock, so nothing has to be stored or kept in step.
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "CityLayout.h"

namespace PeakCore
{
/** The same number between 0 and 1 for the same seed and index. */
inline double Chance01(double seed, double index)
{
	const double s = std::sin(seed * 127.1 + index * 311.7 + 1.7) * 43758.5453;
	return s - std::floor(s);
}

/** Position inside the running slot of a repeating schedule, and which slot it is. */
inline double SlotAge(double time, double seconds, double& slot)
{
	slot = std::floor(time / seconds);
	return time - slot * seconds;
}

// ---------------------------------------------------------------- timing

/** Brightness of a fire. Stays between 0.55 and 1.05. */
inline double FireFlicker(double seed, double time)
{
	return 0.8 + 0.12 * std::sin(time * 11.0 + seed) + 0.08 * std::sin(time * 23.7 + seed * 2.0) + 0.05 * std::sin(time * 4.3 + seed * 3.0);
}

/** What the shock did to a lamp. */
enum class LampFault : uint8_t { None, Buzzing, Stutter, Dying, Dead };

/** Brightness of a lamp, 0 to 1. At 0 the tube is out. */
inline double LampLevel(LampFault fault, double seed, double time)
{
	double slot = 0.0;
	const double step = std::floor(time * 16.0);
	switch (fault)
	{
	case LampFault::Buzzing:
		return 0.7 + 0.3 * Chance01(seed, step);
	case LampFault::Stutter:
	{
		// Mostly on, with a second of trouble now and then.
		const double age = SlotAge(time + seed * 3.7, 5.0, slot);
		return Chance01(seed, slot) < 0.6 && age < 1.1 && Chance01(seed + 0.5, step) < 0.5 ? 0.0 : 1.0;
	}
	case LampFault::Dying:
	{
		// Mostly out. It tries to start, and fails.
		const double age = SlotAge(time + seed * 2.9, 6.5, slot);
		return Chance01(seed, slot) < 0.7 && age < 1.6 && Chance01(seed + 0.5, step) < 0.45 ? 0.35 + 0.4 * age : 0.0;
	}
	case LampFault::Dead:
		return 0.0;
	default:
		return 1.0;
	}
}

constexpr double LampInnerDeg = 30.0, LampOuterDeg = 76.0; // the cone of every lamp

/** How a lamp of the city is drawn, and what the rules make of it. */
struct LampLook
{
	double Brightness;   // of the spot light in PeakCity.cpp
	double Reach;        // of its light, cm
	double Strength;     // for LightField: the same light on a scale where somebody under a ceiling lamp has all of it
	double Sight;        // for LightField: how far from the lamp the light still matters
	Vec3 Colour;         // linear. All of them look about as bright at the same strength
	double Falloff = 2.0; // how fast it fades on the way: at 1 what is near the lamp gets less than twice what the floor gets
};
inline constexpr LampLook CeilingLamp{16.5, 440.0, 1.6, 430.0, {1.0, 0.85, 0.66}, 1.0};
/** A street lamp hangs at 5.5 m, over pale concrete that throws back more than three times as much as a carpet. What is right for a room burns the
 *  pavement out. So there is a pool of light under it, about as bright as an office floor, and the dark before the next lamp. */
inline constexpr LampLook StreetLamp{8.6, 800.0, 1.25, 700.0, {1.0, 0.66, 0.30}}; // sodium
inline constexpr LampLook PavementLamp{5.6, 480.0, 0.7, 430.0, {0.80, 0.84, 0.78}}; // over a shop window or in a bus shelter
inline constexpr LampLook VehicleLamp{14.0, 480.0, 1.2, 430.0, {0.78, 0.84, 0.86}}; // in the bus and the holds, above dark asphalt

/** Everything that hangs level and low, outside the standing towers, is in the street. The third tower leans. */
inline const LampLook& LookOfLamp(const CityLayout& city, const Vec3& at, const Vec3& up)
{
	const auto under = [&at](const Frame& tower)
	{
		return std::max(std::fabs(at.x - tower.Origin.x), std::fabs(at.y - tower.Origin.y)) < CityLayout::HalfWidth;
	};
	if (at.z > 700.0 || up.z < 0.99 || under(city.FrameOf(Region::Alder)) || under(city.FrameOf(Region::Birch)))
	{
		return CeilingLamp;
	}
	constexpr double Pavement = 3130.0; // the long ones start here, measured from the middle of the plot
	return at.z > 400.0 ? StreetLamp : std::fabs(at.y) > Pavement ? PavementLamp : VehicleLamp;
}

/** What falls on level ground below a lamp and to the side of it, as the engine works it out for the spot lights in PeakCity.cpp. */
inline double LightOnGround(const LampLook& lamp, double below, double aside)
{
	const double squared = below * below + aside * aside, cosine = below / std::sqrt(squared);
	const double fade = std::max(1.0 - squared / (lamp.Reach * lamp.Reach), 0.0);
	const double inner = std::cos(LampInnerDeg * Pi / 180.0), outer = std::cos(LampOuterDeg * Pi / 180.0);
	const double cone = Clamp((cosine - outer) / (inner - outer), 0.0, 1.0);
	return lamp.Brightness * std::pow(fade, lamp.Falloff) * cone * cone * cosine;
}

struct FlashState
{
	double Strength = 0.0; // 0 to 1
	int Site = 0;          // where on the horizon
};

constexpr double FlashSlot = 48.0;
constexpr int FlashSiteCount = 5;
constexpr double FlashBearings[FlashSiteCount] = {0.9, 2.1, 3.3, 4.5, 5.8}; // around the plot

/** When the flash of the running slot starts, or -1 when it has none. */
inline double FlashStart(double time, int sites, double& slot)
{
	SlotAge(time, FlashSlot, slot);
	return sites <= 0 || time < 0.0 || Chance01(5.0, slot) > 0.8 ? -1.0 : slot * FlashSlot + 6.0 + 32.0 * Chance01(3.0, slot);
}

/** Which of them the flash of this slot comes from. */
inline int DistantSite(double slot, int sites = FlashSiteCount) { return std::min(static_cast<int>(Chance01(7.0, slot) * sites), sites - 1); }

/** Now and then something far away lights the smoke for a second or two. Nobody ever sees what. */
inline FlashState DistantFlash(double time, int sites)
{
	double slot = 0.0;
	const double began = FlashStart(time, sites, slot), age = time - began;
	FlashState flash;
	if (began < 0.0 || age < 0.0 || age > 3.0)
	{
		return flash;
	}
	const auto pulse = [age](double start, double height)
	{
		const double t = age - start;
		return t <= 0.0 ? 0.0 : height * std::min(t / 0.04, 1.0) * std::exp(-t / 0.3);
	};
	flash.Site = DistantSite(slot, sites);
	flash.Strength = Clamp(pulse(0.0, 1.0) + pulse(0.25 + 0.3 * Chance01(9.0, slot), 0.6) + pulse(0.9, 0.35), 0.0, 1.0) * Ramp(3.0 - age, 0.0, 0.5);
	return flash;
}

constexpr double SparkSeconds = 0.9;

/** Seconds since a cut wire last arced, or -1 while it is quiet. The slot tells one burst from the next. */
inline double SparkAge(double seed, double time, double& slot)
{
	const double age = SlotAge(time + seed * 1.3, 4.5, slot) - 2.0 * Chance01(seed, slot);
	return age >= 0.0 && age < SparkSeconds && Chance01(seed + 0.3, slot) < 0.75 ? age : -1.0;
}

// ---------------------------------------------------------------- what drifts in

/** A torn opening in a facade. */
struct Hole
{
	Frame At; // on the floor below the middle of the opening; X along the facade, Y into the building, Z up
	double Seed = 0.0;
	bool Wire = false; // a cut cable hangs from its ceiling
};

struct Drift
{
	Vec3 Offset;      // in the frame of the hole
	double Yaw = 0.0; // radians
	double Tilt = 0.0;
	double Size = 1.0; // 0 when it is not there
};

/** A sheet of paper that blows in over the broken wall, settles on the floor and lies there. Life runs from 0 to 1. */
inline Drift PaperDrift(double seed, double life)
{
	const double way = Ramp(life, 0.0, 0.6);
	const double side = Chance01(seed, 1.0), deep = Chance01(seed, 2.0), spin = Chance01(seed, 3.0);
	Drift d;
	d.Offset.x = (side - 0.5) * 300.0 + 45.0 * std::sin(way * 7.0 + spin * 6.0) * (1.0 - way);
	d.Offset.y = Lerp(-260.0, 130.0 + 200.0 * deep, way);
	d.Offset.z = 0.6 + (1.0 - way * way) * (275.0 + 20.0 * std::sin(way * 15.0 + side * 6.0));
	d.Yaw = spin * 6.0 + way * 5.0;
	d.Tilt = 1.1 * std::sin(way * 19.0 + deep * 6.0) * std::sqrt(1.0 - way);
	d.Size = Ramp(life, 0.0, 0.04) * Ramp(1.0 - life, 0.0, 0.04);
	return d;
}

/** A flake of ash or dust that hangs in the draught. */
inline Drift DustDrift(double seed, double life)
{
	const double side = Chance01(seed, 1.0), deep = Chance01(seed, 2.0), high = Chance01(seed, 3.0);
	Drift d;
	d.Offset.x = (side - 0.5) * 360.0 + 25.0 * std::sin(life * 9.0 + deep * 6.0);
	d.Offset.y = Lerp(-120.0, 120.0 + 220.0 * deep, life);
	d.Offset.z = Lerp(95.0 + 220.0 * high, 90.0 + 130.0 * high, life) + 8.0 * std::sin(life * 21.0 + side * 6.0);
	d.Size = Ramp(life, 0.0, 0.15) * Ramp(1.0 - life, 0.0, 0.15) * (0.6 + 0.8 * high);
	return d;
}

/** Finds the openings by the stump of broken wall that CityLayout leaves in them. */
inline std::vector<Hole> FindHoles(const CityLayout& city)
{
	std::vector<Hole> holes;
	const double tilt = CityLayout::WreckTiltDeg * DegToRad;
	const Vec3 wreck = Vec3{1000, 0, 0} - Vec3{std::cos(tilt), 0, -std::sin(tilt)} * CityLayout::HalfWidth;
	for (const Block& b : city.Blocks)
	{
		const bool alongX = std::fabs(b.Half.x - CityLayout::Tile * 0.5) < 0.1 && std::fabs(b.Half.y - CityLayout::WallThickness * 0.5) < 0.1;
		const bool alongY = std::fabs(b.Half.y - CityLayout::Tile * 0.5) < 0.1 && std::fabs(b.Half.x - CityLayout::WallThickness * 0.5) < 0.1;
		if (b.Material != Surface::Rubble || (!alongX && !alongY) || b.Half.z < 9.9 || b.Half.z > 37.6)
		{
			continue;
		}
		const bool leaning = b.Box.Z.z < 0.999;
		const Vec3 tower = leaning ? wreck : Vec3{b.Box.Origin.x < 650.0 ? -2430.0 : 3690.0, 0, 0};
		const Vec3 thin = alongX ? b.Box.Y : b.Box.X;
		const double out = Dot(b.Box.Origin - tower, thin);
		if (std::fabs(std::fabs(out) - (CityLayout::HalfWidth - CityLayout::WallThickness * 0.5)) > 1.0)
		{
			continue; // not in an outer wall
		}
		Hole h;
		h.At.Origin = b.Box.Origin - b.Box.Z * b.Half.z;
		h.At.Y = thin * (out > 0.0 ? -1.0 : 1.0);
		h.At.Z = b.Box.Z;
		h.At.X = Cross(h.At.Y, h.At.Z);
		h.Seed = static_cast<double>(holes.size() % 997) * 1.618;
		h.Wire = holes.size() % 4 == 1;
		holes.push_back(h);
	}
	return holes;
}

struct ParkedCar
{
	Frame At; // on the ground below its middle, X forwards
	bool LightsOn = false;
	bool Burning = false;
};

/** Finds the cars by their cabins. */
inline std::vector<ParkedCar> FindCars(const CityLayout& city)
{
	std::vector<ParkedCar> cars;
	for (const Block& b : city.Blocks)
	{
		if (b.Material == Surface::Glass && std::fabs(b.Half.x - 108.5) < 0.1 && std::fabs(b.Half.y - 78.0) < 0.1 && std::fabs(b.Half.z - 25.0) < 0.1)
		{
			ParkedCar car;
			car.At = b.Box;
			car.At.Origin = b.Box.ToWorld({16.5, 0, -113});
			cars.push_back(car);
		}
	}
	for (ParkedCar& car : cars)
	{
		const Vec3 lamp = car.At.ToWorld({222.5, -68, 65});
		for (const Block& b : city.Blocks)
		{
			car.LightsOn = car.LightsOn || (b.Material == Surface::WarmLight && Length(b.Box.Origin - lamp) < 5.0);
		}
		for (const Fire& f : city.Fires)
		{
			car.Burning = car.Burning || std::hypot(f.Position.x - car.At.Origin.x, f.Position.y - car.At.Origin.y) < 60.0;
		}
	}
	return cars;
}

// ---------------------------------------------------------------- the horizon

/** Burning districts show Burning after the blast and Whole before it. */
enum class District : uint8_t { Lit, Dark, Burning, Whole, Count };

/** How a box of the far city is dressed: the strips of Assets/Built/Sky/Facades.png from top to bottom, and the road between the blocks. */
enum class Front : uint8_t { Glass, Ribbon, Grid, Balconies, Flats, Old, Blank, Roof, Street, Count };

/** The air of the whole city in the units of the engine's fog. PeakSky.cpp makes the fog of it, and the shaders of the far city and the sky
 *  have to know what that fog leaves of their light. */
struct CityAir
{
	static constexpr double Density = 0.022, Falloff = 0.05;        // thin enough to see the fires a kilometre away
	static constexpr double DustDensity = 0.05, DustFalloff = 0.25; // still hangs over the street
	static constexpr double Most = 0.96;
};

struct SkyBlock
{
	Vec3 Centre, Half;
	double Lean = 0.0;    // degrees, about X
	double LeanToo = 0.0; // degrees, about Y
	double Yaw = 0.0;     // degrees
	District Kind = District::Dark;
	Front Look = Front::Flats;
	int Seed = 0;               // the same for all boxes of a house
	double StreetLight = 0.0;   // at its foot, negative for white lamps instead of sodium
	Vec3 Fire;                  // x and y point to what burns around, as long as its light is strong. z: how much of that light hangs in the air in front
	double BurningStorey = 0.0; // counted from the foot of the box, 0 for none
};

struct SkyFire
{
	Vec3 Base;
	double Width = 0.0, Height = 0.0; // of the smoke
	double Heat = 1.0;
	double Seed = 0.0;
};

/** Light in the haze over the horizon. */
struct SkyGlow
{
	double Bearing = 0.0;
	double Tight = 0.0; // the greater, the narrower
	double Strength = 0.0;
};

enum class CarLight : uint8_t { White, Red, Hazard, Beacon, Count };

struct SkyLamp
{
	Vec3 At;
	double Size = 50.0;
	CarLight Kind = CarLight::White;
};

class Skyline
{
public:
	static constexpr double Pitch = 6200.0, Street = 1500.0;
	static constexpr double Reach = 125000.0;
	static constexpr double GroundZ = -70.0; // just under the plot's own street
	static constexpr double PlotX = 650.0;
	static constexpr double PlotHalfX = 6850.0, PlotHalfY = 4600.0; // with the ring of blocks around the arena
	static constexpr int FireCount = 9;
	static constexpr int GlowCount = 12;

	std::vector<SkyBlock> Blocks;
	std::vector<SkyBlock> Roads; // one for every lot, with half of the street on each side
	std::vector<SkyFire> Fires;  // whole districts
	std::vector<SkyFire> Smokes; // of single houses with a burning storey
	std::vector<SkyGlow> Glows;
	std::vector<SkyLamp> Lamps;

	explicit Skyline(uint64_t seed = 23) : Rng(seed)
	{
		PlaceFires();
		const int cells = static_cast<int>(Reach / Pitch) + 1;
		for (int i = -cells; i <= cells; ++i)
		{
			for (int j = -cells; j <= cells; ++j)
			{
				FillLot(i, j);
			}
		}
		PlaceTraffic();
		for (SkyBlock& block : Blocks)
		{
			block.Fire = Firelight(block.Centre);
		}
		for (SkyBlock& road : Roads)
		{
			road.Fire = Firelight(road.Centre);
		}
	}

	static Vec3 LotCentre(int i, int j) { return {PlotX + i * Pitch, j * Pitch, GroundZ}; }

	/** True where the plot is, with a street around it. */
	static bool OnPlot(double x, double y, double margin)
	{
		return std::fabs(x - PlotX) < PlotHalfX + margin && std::fabs(y) < PlotHalfY + margin;
	}

	/** Power fails by the district, not by the house. */
	static bool HasPower(int i, int j) { return Chance01(std::floor((i + 40) / 4.0), std::floor((j + 40) / 4.0) + 11.0) < 0.36; }

private:
	/** One house while it is being built. */
	struct Site
	{
		District Kind;
		Front Look;
		int Seed;
		double StreetLight;
		double Distance;    // from the arena
		double Burning = 0; // storey
	};

	void PlaceFires()
	{
		for (int n = 0; n < FireCount; ++n)
		{
			// Spread around the plot, near and far in turn, so that every side has something and nothing repeats.
			const double angle = (n + Rng.Range(0.15, 0.85)) * 2.0 * Pi / FireCount;
			const double distance = n % 3 == 0 ? Rng.Range(21000, 30000) : n % 3 == 1 ? Rng.Range(60000, 80000) : Rng.Range(38000, 52000);
			SkyFire fire;
			fire.Base = {PlotX + std::cos(angle) * distance, std::sin(angle) * distance, GroundZ};
			fire.Height = distance * Rng.Range(0.7, 1.05) + 8000.0;
			fire.Width = fire.Height * Rng.Range(0.65, 0.85);
			fire.Heat = Rng.Range(0.6, 1.2);
			fire.Seed = n * 7.31;
			Fires.push_back(fire);
			Glows.push_back({angle, distance < 32000.0 ? 14.0 : 26.0, 0.017 * fire.Heat});
		}
		// Whole quarters burn beyond what is built here.
		Glows.push_back({0.4, 5.0, 0.020});
		Glows.push_back({2.6, 7.0, 0.014});
		Glows.push_back({4.4, 4.0, 0.028});
	}

	/** What burns around lights the houses, and the smoke between them and the arena. */
	Vec3 Firelight(const Vec3& at) const
	{
		constexpr double Near = 9000.0, Thick = 90000.0;
		constexpr int Steps = 24;
		const Vec3 eye{PlotX, 0, 0}, way = Vec3{at.x, at.y, 0} - eye;
		const double far = Length(way);
		Vec3 light;
		for (const SkyFire& fire : Fires)
		{
			const double dx = fire.Base.x - at.x, dy = fire.Base.y - at.y, gap = std::hypot(dx, dy);
			const double strength = fire.Heat / (1.0 + gap * gap / (Near * Near));
			light.x += dx / std::max(gap, 1.0) * strength;
			light.y += dy / std::max(gap, 1.0) * strength;
			for (int n = 0; n < Steps; ++n)
			{
				const double share = (n + 0.5) / Steps;
				const Vec3 there = eye + way * share;
				const double off = std::hypot(fire.Base.x - there.x, fire.Base.y - there.y);
				light.z += 0.055 * fire.Heat * std::exp(-far * share / Thick) / (1.0 + off * off / (Near * Near)) * far / Steps / (Pi * Near);
			}
		}
		return light;
	}

	static double Near(const Vec3& lot, double x, double y, double radius)
	{
		return 1.0 - Ramp(std::hypot(lot.x - x, lot.y - y), 0.0, radius);
	}

	void FillLot(int i, int j)
	{
		const Vec3 lot = LotCentre(i, j);
		const double distance = std::hypot(lot.x - PlotX, lot.y);
		const double half = (Pitch - Street) * 0.5;
		if (distance > Reach)
		{
			return;
		}
		double toFire = 1e30;
		for (const SkyFire& f : Fires)
		{
			toFire = std::min(toFire, std::hypot(f.Base.x - lot.x, f.Base.y - lot.y));
		}
		const bool ablaze = toFire < 6500.0, lit = !ablaze && HasPower(i, j);
		// Offices stand under white lamps, old and quiet quarters under sodium.
		const double taste = Chance01(std::floor((i + 41) / 3.0) + 60.0, std::floor((j + 41) / 3.0) + 5.0);
		// Three clusters of towers give the horizon a shape, and every side of the arena one to look at.
		const double tall = std::max({Near(lot, 32000, -40000, 25000), Near(lot, -52000, 20000, 27000), Near(lot, 20000, 62000, 24000)});
		const double lamps = lit ? Rng.Range(0.7, 1.2) * (taste < 0.6 && tall < 0.2 ? 1.0 : -1.0) : 0.0;

		SkyBlock road;
		road.Centre = lot - Vec3{0, 0, 20};
		road.Half = {Pitch * 0.5, Pitch * 0.5, 20};
		road.Look = Front::Street;
		road.Seed = static_cast<int>(Roads.size() % 997);
		road.StreetLight = lamps;
		road.Kind = lit ? District::Lit : District::Dark;
		Roads.push_back(road);
		if (OnPlot(lot.x, lot.y, half + 900.0) || Rng.Chance(0.05)) // the odd square or car park
		{
			return;
		}

		Site site{ablaze ? District::Burning : lit ? District::Lit : District::Dark, Front::Flats, 0, lamps, distance};
		const bool close = distance < 19500.0;
		const double what = Rng.Unit();
		if (tall > 0.0 && what < 0.25 + 0.75 * tall)
		{
			AddTower(lot, half, site, tall);
		}
		else if (close ? what < 0.62 : taste < 0.34)
		{
			AddOldQuarter(lot, half, site);
		}
		else if (taste < 0.62)
		{
			AddSlabs(lot, half, site);
		}
		else if (!close && what < 0.09)
		{
			AddTower(lot, half, site, 0.25);
		}
		else
		{
			AddOffices(lot, half, site);
		}
	}

	SkyBlock& Put(const Site& site, const Vec3& foot, double x, double y, double high, Front look)
	{
		SkyBlock b;
		b.Centre = foot + Vec3{0, 0, high * 0.5};
		b.Half = {x, y, high * 0.5};
		b.Kind = site.Kind == District::Burning ? District::Dark : site.Kind; // a house in a burning district that still stands
		b.Look = look;
		b.Seed = site.Seed;
		b.StreetLight = site.StreetLight;
		b.BurningStorey = site.Burning;
		Blocks.push_back(b);
		return Blocks.back();
	}

	int NextSeed() { return static_cast<int>(Rng.Index(997)) + 1; }

	/** Everything that stands on a flat roof: the head of the stairs, machines, a water tank, a mast. */
	void DressRoof(const Site& site, const Vec3& top, double x, double y, bool grand)
	{
		if (site.Distance > 62000.0 && !grand)
		{
			return;
		}
		const double hx = std::max(x * Rng.Range(0.18, 0.4), 160.0), hy = std::max(y * Rng.Range(0.18, 0.4), 160.0);
		const Vec3 at = top + Vec3{(x - hx) * Rng.Range(-0.7, 0.7), 0, 0};
		const double high = Rng.Range(260, 520);
		Put(site, at + Vec3{0, (y - hy) * Rng.Range(-0.7, 0.7), 0}, hx, hy, high, Front::Blank).BurningStorey = 0;
		if (site.Distance > 42000.0)
		{
			return;
		}
		const int machines = Rng.Index(4);
		for (int n = 0; n < machines; ++n)
		{
			const double a = Rng.Range(70, 190), b = Rng.Range(70, 160);
			const double px = (x - a - 60) * Rng.Range(-1, 1), py = (y - b - 60) * Rng.Range(-1, 1);
			Put(site, top + Vec3{px, py, 0}, a, b, Rng.Range(90, 230), Front::Blank).BurningStorey = 0;
		}
		if (site.Look != Front::Glass && x > 500.0 && y > 500.0 && Rng.Chance(0.4))
		{
			// A round water tank on legs: three square ones, turned against each other.
			const Vec3 foot = top + Vec3{(x - 300) * (Rng.Chance(0.5) ? 0.8 : -0.8), (y - 300) * (Rng.Chance(0.5) ? 0.8 : -0.8), 0};
			const double leg = Rng.Range(180, 420), tank = Rng.Range(260, 380);
			for (const double lx : {-1.0, 1.0})
			{
				for (const double ly : {-1.0, 1.0})
				{
					Put(site, foot + Vec3{lx * 105, ly * 105, 0}, 9, 9, leg, Front::Blank).BurningStorey = 0;
				}
			}
			for (int n = 0; n < 3; ++n)
			{
				SkyBlock& side = Put(site, foot + Vec3{0, 0, leg}, 142, 142, tank, Front::Blank);
				side.Yaw = n * 30.0;
				side.BurningStorey = 0;
				SkyBlock& lid = Put(site, foot + Vec3{0, 0, leg + tank}, 88, 88, 55, Front::Blank);
				lid.Yaw = n * 30.0;
				lid.BurningStorey = 0;
			}
		}
		else if (Rng.Chance(0.35))
		{
			const double mast = Rng.Range(400, 1100), px = x * Rng.Range(-0.6, 0.6), py = y * Rng.Range(-0.6, 0.6);
			Put(site, top + Vec3{px, py, 0}, 7, 7, mast, Front::Blank).BurningStorey = 0;
			Put(site, top + Vec3{px, py, mast * 0.8}, 70, 5, 10, Front::Blank).BurningStorey = 0;
			Put(site, top + Vec3{px, py, mast * 0.9}, 50, 5, 8, Front::Blank).BurningStorey = 0;
		}
	}

	void Beacon(const Vec3& at, double distance)
	{
		SkyLamp lamp;
		lamp.At = at;
		lamp.Size = 45.0 + 110.0 * distance / 52000.0;
		lamp.Kind = CarLight::Beacon;
		Lamps.push_back(lamp);
	}

	/** A plain house with a flat roof. In a burning district some are torn open, lean, or burn. */
	void AddHouse(const Vec3& foot, double x, double y, double high, Site site)
	{
		site.Seed = NextSeed();
		const bool ablaze = site.Kind == District::Burning;
		const double fate = Rng.Unit();
		if (!ablaze || fate > 0.45)
		{
			if (fate > (ablaze ? 0.72 : 0.985) && high > 2200.0)
			{
				site.Burning = std::floor(high / 340.0 * Rng.Range(0.35, 0.85)) + 0.5;
				if (site.Distance < 52000.0 && Smokes.size() < 8)
				{
					SkyFire smoke;
					smoke.Base = foot + Vec3{0, 0, site.Burning * 330.0};
					smoke.Width = Rng.Range(5000, 7000);
					smoke.Height = smoke.Width * Rng.Range(2.4, 3.2);
					smoke.Heat = Rng.Range(0.5, 0.8);
					smoke.Seed = 71.0 + static_cast<double>(Smokes.size()) * 5.77;
					Smokes.push_back(smoke);
				}
			}
			Put(site, foot, x, y, high, site.Look);
			DressRoof(site, foot + Vec3{0, 0, high}, x, y, false);
			return;
		}
		Put(site, foot, x, y, high, site.Look).Kind = District::Whole;
		if (fate < 0.12)
		{
			// Still in one piece, but no longer upright. It reaches below the ground, so no edge lifts off.
			SkyBlock& b = Put(site, foot - Vec3{0, 0, 600}, x * 0.9, y * 0.9, high + 600, site.Look);
			b.Kind = District::Burning;
			b.Lean = Rng.Range(-7.0, 7.0);
			b.LeanToo = Rng.Range(-7.0, 7.0);
			return;
		}
		// Torn open: columns of different height stand for the ragged top.
		for (int a = 0; a < 4; ++a)
		{
			for (int b = 0; b < 2; ++b)
			{
				const double left = high * Rng.Range(0.22, 0.95);
				SkyBlock& stump = Put(site, foot + Vec3{(a - 1.5) * x * 0.5, (b - 0.5) * y, 0}, x * 0.25, y * 0.5, left, site.Look);
				stump.Kind = District::Burning;
				stump.BurningStorey = Rng.Chance(0.5) ? std::floor(left / 340.0 * Rng.Range(0.3, 0.9)) + 0.5 : 0.0;
			}
		}
	}

	/** Four to six storeys around a yard, under pitched roofs. */
	void AddOldQuarter(const Vec3& lot, double half, Site site)
	{
		const double deep = Rng.Range(560, 700);
		for (int side = 0; side < 4; ++side)
		{
			const bool alongX = side < 2;
			const double out = side % 2 == 0 ? -1.0 : 1.0, end = alongX ? half : half - deep * 2.0;
			double at = -end;
			while (at < end - 300.0)
			{
				double wide = Rng.Range(900, 1900);
				wide = end - at - wide < 700.0 ? end - at : wide;
				const double high = std::floor(Rng.Range(3.0, 6.99)) * 370.0 + 100.0, middle = at + wide * 0.5, across = out * (half - deep);
				const Vec3 foot = lot + (alongX ? Vec3{middle, across, 0} : Vec3{across, middle, 0});
				site.Look = Rng.Chance(0.72) ? Front::Old : Front::Flats;
				at += wide;
				const double hx = alongX ? wide * 0.5 : deep, hy = alongX ? deep : wide * 0.5;
				if (site.Distance > 47000.0 || site.Kind == District::Burning || Rng.Chance(0.3))
				{
					AddHouse(foot, hx, hy, high, site);
					continue;
				}
				site.Seed = NextSeed();
				Put(site, foot, hx, hy, high, site.Look);
				// Two slabs lean against each other, and an attic closes the gap below them.
				const double pitch = Rng.Range(28.0, 42.0), rise = deep * std::tan(pitch * DegToRad), slope = deep / std::cos(pitch * DegToRad) * 0.5 + 25.0;
				const Vec3 top = foot + Vec3{0, 0, high};
				for (const double way : {-1.0, 1.0})
				{
					const Vec3 centre = top + (alongX ? Vec3{0, way * deep * 0.5, rise * 0.5 - 12.0} : Vec3{way * deep * 0.5, 0, rise * 0.5 - 12.0});
					SkyBlock& slab = Put(site, centre, alongX ? hx : slope, alongX ? slope : hy, 24.0, Front::Roof);
					(alongX ? slab.Lean : slab.LeanToo) = alongX ? way * pitch : -way * pitch;
				}
				Put(site, top, alongX ? hx - 8 : deep * 0.55, alongX ? deep * 0.55 : hy - 8, rise * 0.42, Front::Blank);
				const int stacks = 1 + Rng.Index(3);
				for (int n = 0; n < stacks && site.Distance < 36000.0; ++n)
				{
					const double p = Rng.Range(-0.8, 0.8), q = Rng.Range(-0.3, 0.3);
					Put(site, top + (alongX ? Vec3{p * hx, q * hy, rise * 0.5} : Vec3{q * hx, p * hy, rise * 0.5}), alongX ? 60 : 32, alongX ? 32 : 60, rise * 0.5 + 130.0, Front::Blank);
				}
			}
		}
	}

	/** Long blocks of flats side by side, or a few tall ones. */
	void AddSlabs(const Vec3& lot, double half, Site site)
	{
		site.Look = Rng.Chance(0.66) ? Front::Balconies : Front::Flats;
		const bool alongX = Rng.Chance(0.5);
		if (Rng.Chance(0.65))
		{
			const double thick = Rng.Range(620, 760), high = std::floor(Rng.Range(8.0, 19.0)) * 290.0 + 100.0;
			for (const double way : {-1.0, 1.0})
			{
				const double off = way * (half - thick), reach = half * Rng.Range(0.8, 1.0);
				AddHouse(lot + (alongX ? Vec3{0, off, 0} : Vec3{off, 0, 0}), alongX ? reach : thick, alongX ? thick : reach, high * (Rng.Chance(0.3) ? 0.7 : 1.0), site);
			}
			return;
		}
		for (const double a : {-1.0, 1.0})
		{
			for (const double b : {-1.0, 1.0})
			{
				if (Rng.Chance(0.2))
				{
					continue;
				}
				const double side = Rng.Range(850, 1050), high = std::floor(Rng.Range(9.0, 25.0)) * 290.0 + 100.0;
				AddHouse(lot + Vec3{a * (half - side - 100), b * (half - side - 100), 0}, side, side * 0.9, high, site);
			}
		}
	}

	void AddOffices(const Vec3& lot, double half, Site site)
	{
		const double side = half * 0.5;
		for (const double a : {-1.0, 1.0})
		{
			for (const double b : {-1.0, 1.0})
			{
				const double kind = Rng.Unit();
				site.Look = kind < 0.4 ? Front::Ribbon : kind < 0.72 ? Front::Grid : kind < 0.86 ? Front::Flats : Front::Glass;
				const double x = side * Rng.Range(0.76, 0.97), y = side * Rng.Range(0.76, 0.97);
				double high = std::floor(Rng.Range(5.0, 17.0)) * 370.0 + 100.0;
				high *= Rng.Chance(0.12) ? 1.7 : 1.0;
				const Vec3 foot = lot + Vec3{a * side, b * side, 0};
				if (high > 4200.0 && site.Kind != District::Burning && Rng.Chance(0.5))
				{
					// The upper part stands back.
					site.Seed = NextSeed();
					const double low = std::floor(high / 370.0 * Rng.Range(0.45, 0.8)) * 370.0 + 100.0;
					Put(site, foot, x, y, low, site.Look);
					const double inner = Rng.Range(0.62, 0.8);
					Put(site, foot + Vec3{0, 0, low}, x * inner, y * inner, high - low, site.Look);
					DressRoof(site, foot + Vec3{0, 0, high}, x * inner, y * inner, false);
					continue;
				}
				AddHouse(foot, x, y, high, site);
			}
		}
	}

	/** Thirty to sixty storeys on a broad base, with a crown. */
	void AddTower(const Vec3& lot, double half, Site site, double tall)
	{
		if (site.Kind == District::Burning)
		{
			site.Kind = District::Dark;
		}
		site.Seed = NextSeed();
		const double kind = Rng.Unit();
		site.Look = kind < 0.42 ? Front::Glass : kind < 0.72 ? Front::Ribbon : Front::Grid;
		const double storey = 375.0, base = std::floor(Rng.Range(3.0, 7.0)) * storey + 100.0;
		const double storeys = std::floor(24.0 + 20.0 * tall + Rng.Range(0.0, 10.0 + 18.0 * tall));
		const double high = storeys * storey;
		Put(site, lot, half * 0.96, half * 0.96, base, Rng.Chance(0.5) ? Front::Grid : site.Look);
		double x = half * Rng.Range(0.42, 0.62), y = half * Rng.Range(0.42, 0.62);
		const Vec3 middle = lot + Vec3{half * Rng.Range(-0.2, 0.2), half * Rng.Range(-0.2, 0.2), base};
		if (Rng.Chance(0.06))
		{
			site.Burning = std::floor(storeys * Rng.Range(0.4, 0.8)) + 0.5;
		}
		const double form = Rng.Unit();
		double top = high;
		if (form < 0.34)
		{
			// Setbacks.
			double z = 0.0;
			const int steps = 2 + Rng.Index(3);
			for (int n = 0; n < steps; ++n)
			{
				const double part = n == steps - 1 ? high - z : std::floor((high - z) / storey * Rng.Range(0.4, 0.7)) * storey + 100.0;
				Put(site, middle + Vec3{0, 0, z}, x, y, part, site.Look).BurningStorey = n == 0 ? site.Burning : 0.0;
				z += part;
				if (n < steps - 1)
				{
					x *= Rng.Range(0.68, 0.86);
					y *= Rng.Range(0.68, 0.86);
				}
			}
			top = z;
		}
		else if (form < 0.6)
		{
			// Two slabs of different height, one beside the other, and a core between them.
			const double other = std::floor(storeys * Rng.Range(0.7, 0.9)) * storey + 100.0, wide = y * 0.55;
			Put(site, middle + Vec3{x * 0.10, -wide * 0.95, 0}, x, wide, high, site.Look);
			Put(site, middle + Vec3{-x * 0.10, wide * 0.95, 0}, x * 0.92, wide, other, site.Look).BurningStorey = 0;
			Put(site, middle, x * 0.4, wide * 1.2, high + 500.0, Front::Blank).BurningStorey = 0;
			top = high + 500.0;
			x *= 0.4;
			y = wide;
		}
		else
		{
			Put(site, middle, x, y, high, site.Look);
			if (form < 0.8)
			{
				// Turned by an eighth, the same shaft once more: its corners are cut.
				SkyBlock& turned = Put(site, middle, std::min(x, y) * 1.02, std::min(x, y) * 1.02, high - 100.0, site.Look);
				turned.Yaw = 45.0;
				turned.BurningStorey = 0;
			}
		}
		const Vec3 roof = middle + Vec3{0, 0, top};
		const double plant = Rng.Range(500, 1000);
		Put(site, roof, x * Rng.Range(0.55, 0.85), y * Rng.Range(0.55, 0.85), plant, Front::Blank).BurningStorey = 0;
		double peak = top + plant;
		if (Rng.Chance(0.45))
		{
			const double mast = Rng.Range(1800, 5200), thick = std::max(45.0, site.Distance * 0.0011);
			Put(site, roof + Vec3{0, 0, plant}, thick, thick, mast * 0.55, Front::Blank).BurningStorey = 0;
			Put(site, roof + Vec3{0, 0, plant + mast * 0.55}, thick * 0.55, thick * 0.55, mast * 0.45, Front::Blank).BurningStorey = 0;
			peak += mast;
			Beacon(roof + Vec3{0, 0, plant + mast * 0.55}, site.Distance);
		}
		Beacon({middle.x, middle.y, middle.z + peak + 40.0}, site.Distance);
		if (Rng.Chance(0.3))
		{
			for (const double way : {-1.0, 1.0})
			{
				Beacon(roof + Vec3{way * x * 0.95, way * y * 0.95, 60}, site.Distance);
			}
		}
	}

	/** Everyone tried to leave at once. */
	void PlaceTraffic()
	{
		const int lines = static_cast<int>(52000.0 / Pitch);
		for (int n = 0; n < 230; ++n)
		{
			// A jam: cars nose to tail on one side of a street, the other way or nobody on the other.
			const bool alongX = Rng.Chance(0.5);
			const double line = (Rng.Index(lines * 2) - lines + 0.5) * Pitch;
			const double start = Rng.Range(-52000, 52000), reach = Rng.Range(1500, 9000);
			const double lane = Rng.Chance(0.5) ? 1.0 : -1.0;
			for (double at = start; at < start + reach; at += Rng.Range(620, 1500))
			{
				SkyLamp lamp;
				const double side = lane * (Rng.Chance(0.5) ? 180.0 : 500.0);
				lamp.At = alongX ? Vec3{PlotX + at, line + side, 0} : Vec3{PlotX + line + side, at, 0};
				const double distance = std::hypot(lamp.At.x - PlotX, lamp.At.y);
				if (OnPlot(lamp.At.x, lamp.At.y, 200.0) || distance > 52000.0)
				{
					continue;
				}
				// Bigger with the distance, or it falls between the pixels.
				lamp.Size = 26.0 + 90.0 * distance / 52000.0;
				lamp.At.z = GroundZ + 62.0 + lamp.Size * 0.5;
				lamp.Kind = Rng.Chance(0.07) ? CarLight::Hazard : (lane > 0.0) == alongX ? CarLight::White : CarLight::Red;
				Lamps.push_back(lamp);
				if (distance < 30000.0)
				{
					SkyLamp other = lamp;
					(alongX ? other.At.y : other.At.x) += 125.0;
					Lamps.push_back(other);
				}
			}
		}
	}

	Random Rng;
};
}
