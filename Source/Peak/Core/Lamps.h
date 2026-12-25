// What lamps and fires give off on the levels with bounced light: real sizes, real units, light that fades with the square
// of the distance. PeakCity.cpp, PeakEffects.cpp and the cloud preview read the same numbers. The low levels keep the spot
// lights of LampLook in Skyline.h, and LightField in Tactics.h, the rule for who sees whom, reads neither.
//
// The scale is that of the picture and not of a real night: at EV 0 a grey card looks grey under about four lux, so four lux
// stand for a dim living room.
#pragma once

#include "Fires.h"
#include "Skyline.h"

namespace PeakCore
{
struct LampLight
{
	enum class Shape : uint8_t { Panel, Bulb }; // a flat one shines down, a bulb to every side
	Shape Form = Shape::Panel;
	double Candela = 0.0;            // straight out of a panel, to every side of a bulb
	double Width = 0.0, Length = 0.0; // of a panel, cm
	double Radius = 0.0;             // of a bulb, cm
	double Reach = 0.0;              // where the light is cut off, cm
	Vec3 Colour{1, 1, 1};            // linear
};

/** The light under a lamp that is drawn as a box of this size. */
inline LampLight LightOfLamp(const LampLook& look, const Vec3& half)
{
	LampLight light;
	light.Width = std::min(half.x, half.y) * 2.0;
	light.Length = std::max(half.x, half.y) * 2.0;
	light.Colour = look.Colour;
	light.Candela = &look == &StreetLamp ? 150.0 : &look == &PavementLamp ? 26.0 : &look == &VehicleLamp ? 22.0 : 36.0;
	light.Reach = &look == &StreetLamp ? 2600.0 : 1400.0;
	return light;
}

/** A lamp with a shade: on a table, on a stand or on a cord. */
constexpr double ShadeCandela = 7.0;
inline LampLight LightOfShade()
{
	return {LampLight::Shape::Bulb, ShadeCandela, 0.0, 0.0, 6.0, 700.0, {1.0, 0.62, 0.32}};
}

/** A fire of this radius in cm, as one soft ball of light above its foot. */
struct FireLight
{
	double Candela, Radius, Height, Reach;
	Vec3 Colour;
};

inline FireLight LightOfFire(double radius)
{
	const double size = radius / 90.0;
	return {55.0 * std::pow(size, 1.6), radius * 0.45, radius * 0.9, std::min(900.0 + 900.0 * size, 6000.0), {1.0, 0.42, 0.12}};
}
}
