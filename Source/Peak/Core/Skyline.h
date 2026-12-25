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
		if (b.Material == Surface::Glass && std::fabs(b.Half.x - 107.5) < 0.1 && std::fabs(b.Half.y - 78.0) < 0.1 && std::fabs(b.Half.z - 25.5) < 0.1)
		{
			ParkedCar car;
			car.At = b.Box;
			car.At.Origin = b.Box.ToWorld({12.5, 0, -112.5});
			cars.push_back(car);
		}
	}
	for (ParkedCar& car : cars)
	{
		const Vec3 lamp = car.At.ToWorld({226.5, -65, 62.5});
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

struct SkyBlock
{
	Vec3 Centre, Half;
	double Lean = 0.0;    // degrees, about X
	double LeanToo = 0.0; // degrees, about Y
	District Kind = District::Dark;
};

struct SkyFire
{
	Vec3 Base;
	double Width = 0.0, Height = 0.0; // of the smoke
	double Heat = 1.0;
	double Seed = 0.0;
};

enum class CarLight : uint8_t { White, Red, Hazard, Count };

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
	static constexpr double Reach = 105000.0;
	static constexpr double GroundZ = -70.0; // just under the plot's own street
	static constexpr double PlotX = 650.0;
	static constexpr double PlotHalfX = 6850.0, PlotHalfY = 4600.0; // with the ring of blocks around the arena
	static constexpr int FireCount = 9;

	std::vector<SkyBlock> Blocks;
	std::vector<SkyFire> Fires;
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
	}

	static Vec3 LotCentre(int i, int j) { return {PlotX + i * Pitch, j * Pitch, GroundZ}; }

	/** True where the plot is, with a street around it. */
	static bool OnPlot(double x, double y, double margin)
	{
		return std::fabs(x - PlotX) < PlotHalfX + margin && std::fabs(y) < PlotHalfY + margin;
	}

private:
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
			fire.Width = fire.Height * Rng.Range(0.45, 0.6);
			fire.Heat = Rng.Range(0.6, 1.2);
			fire.Seed = n * 7.31;
			Fires.push_back(fire);
		}
	}

	void FillLot(int i, int j)
	{
		const Vec3 lot = LotCentre(i, j);
		const double distance = std::hypot(lot.x - PlotX, lot.y);
		const double half = (Pitch - Street) * 0.5;
		if (distance > Reach || OnPlot(lot.x, lot.y, half + 900.0) || Rng.Chance(0.05)) // the odd square or car park
		{
			return;
		}
		double toFire = 1e30;
		for (const SkyFire& f : Fires)
		{
			toFire = std::min(toFire, std::hypot(f.Base.x - lot.x, f.Base.y - lot.y));
		}
		// Power fails by the district, not by the house.
		const double area = Chance01(std::floor((i + 40) / 4.0), std::floor((j + 40) / 4.0) + 11.0);
		const District kind = toFire < 6500.0 ? District::Burning : area < 0.36 ? District::Lit : District::Dark;

		// Two clusters of tall buildings give the horizon a shape.
		const double tall = std::max(Near(lot, 34000, -46000, 21000), Near(lot, -58000, 22000, 26000));
		const int parts = distance < 45000.0 ? 2 : 1;
		const double side = half / parts;
		for (int a = 0; a < parts; ++a)
		{
			for (int b = 0; b < parts; ++b)
			{
				const Vec3 centre = lot + Vec3{(a * 2 + 1 - parts) * side, (b * 2 + 1 - parts) * side, 0};
				double height = Rng.Range(1500, 5200) + Rng.Range(0, 3500) * Rng.Unit();
				if (Rng.Chance(0.1 + 0.5 * tall))
				{
					height += Rng.Range(3000, 8000) + tall * Rng.Range(4000, 15000);
				}
				AddBuilding(centre, side, height, kind);
			}
		}
	}

	static double Near(const Vec3& lot, double x, double y, double radius)
	{
		return 1.0 - Ramp(std::hypot(lot.x - x, lot.y - y), 0.0, radius);
	}

	void AddBuilding(const Vec3& centre, double side, double height, District kind)
	{
		const double hx = side * Rng.Range(0.72, 0.96), hy = side * Rng.Range(0.72, 0.96);
		const auto box = [this](const Vec3& foot, double x, double y, double tall, District part)
		{
			SkyBlock b;
			b.Centre = foot + Vec3{0, 0, tall * 0.5};
			b.Half = {x, y, tall * 0.5};
			b.Kind = part;
			Blocks.push_back(b);
		};
		if (kind != District::Burning)
		{
			box(centre, hx, hy, height, kind);
			if (height > 9000.0)
			{
				box(centre + Vec3{0, 0, height}, hx * 0.6, hy * 0.6, height * Rng.Range(0.08, 0.2), kind);
			}
			return;
		}
		box(centre, hx, hy, height, District::Whole);
		if (Rng.Chance(0.3))
		{
			// Still in one piece, but no longer upright. It reaches below the ground, so no edge lifts off.
			box(centre - Vec3{0, 0, 600}, hx * 0.9, hy * 0.9, height + 600, kind);
			Blocks.back().Lean = Rng.Range(-6.0, 6.0);
			Blocks.back().LeanToo = Rng.Range(-6.0, 6.0);
			return;
		}
		// Torn open: three stumps of different height stand for the ragged top.
		for (int n = 0; n < 3; ++n)
		{
			box(centre + Vec3{(n - 1) * hx * 0.667, Rng.Range(-0.15, 0.15) * hy, 0}, hx * 0.333, hy * Rng.Range(0.6, 0.85), height * Rng.Range(0.3, 0.95), kind);
		}
	}

	/** Everyone tried to leave at once. */
	void PlaceTraffic()
	{
		const int lines = static_cast<int>(52000.0 / Pitch);
		for (int n = 0; n < 620; ++n)
		{
			const bool alongX = Rng.Chance(0.5);
			const double line = (Rng.Index(lines * 2) - lines + 0.5) * Pitch;
			const double lane = Rng.Chance(0.5) ? 1.0 : -1.0, way = Rng.Range(-52000, 52000);
			SkyLamp lamp;
			lamp.At = alongX ? Vec3{PlotX + way, line + lane * 350.0, 0} : Vec3{PlotX + line + lane * 350.0, way, 0};
			const double distance = std::hypot(lamp.At.x - PlotX, lamp.At.y);
			if (OnPlot(lamp.At.x, lamp.At.y, 200.0) || distance > 52000.0)
			{
				continue;
			}
			// Bigger with the distance, or it falls between the pixels.
			lamp.Size = 40.0 + 110.0 * distance / 52000.0;
			lamp.At.z = GroundZ + 70.0 + lamp.Size * 0.5;
			lamp.Kind = Rng.Chance(0.16) ? CarLight::Hazard : (lane > 0.0) == alongX ? CarLight::White : CarLight::Red;
			Lamps.push_back(lamp);
		}
	}

	Random Rng;
};
}
