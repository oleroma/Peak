// What lamps and fires give off on the levels with bounced light: real sizes, real units, light that fades with the square
// of the distance. PeakCity.cpp, PeakEffects.cpp and the cloud preview read the same numbers. The low levels keep the spot
// lights of LampLook in Skyline.h, and LightField in Tactics.h, the rule for who sees whom, reads neither.
//
// The scale is that of the picture and not of a real night, but what stands beside each other is as in a real one: under a street
// lamp there is about as much light as under a ceiling lamp, a fire of a metre gives a little more than a lamp, a shade on a table
// a seventh of it, and all of them far more than the moon. At EV -0.4 a pale wall under a lamp looks as it does in a photo.
// The colours are what a camera shows that is set between lamplight and daylight, or every room would drown in orange.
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
	double DoorDeg = 88.0;           // of the four doors around a panel: from this angle on they take its light away, and a little further out all of it
	double DoorLength = 0.0;         // cm. 0: it has none
	double Bounce = 1.0;             // how much of its light walls and floors throw back. 1 is a real room, less leaves the corners dark
};

/** Whether a glowing box is a lamp that hangs level and shines down. Windows, screens and small bulbs only glow. */
inline bool IsPanelLamp(const Block& b)
{
	return (b.Material == Surface::Light || b.Material == Surface::WarmLight) && b.Half.z <= 7.5 && std::min(b.Half.x, b.Half.y) >= 12.5;
}

/** What rooms keep of the light that their walls throw back. In a real one with white walls no corner is dark. */
constexpr double RoomBounce = 0.5;

/** The light under a lamp that is drawn as a box of this size. Flats and hotels have cosy ones. */
inline LampLight LightOfLamp(const LampLook& look, const Vec3& half, bool cosy = false)
{
	LampLight light;
	light.Width = std::min(half.x, half.y) * 2.0;
	light.Length = std::max(half.x, half.y) * 2.0;
	const bool tall = &look == &TallStreetLamp;
	light.Reach = tall ? 2900.0 : &look == &StreetLamp ? 2600.0 : 1050.0; // further, and thirty lights reach some corners: noise, and nothing to see for it
	if (tall || &look == &StreetLamp)
	{
		light.Candela = tall ? 790.0 : 320.0;
		light.Colour = {1.0, 0.72, 0.40}; // sodium
	}
	else if (&look == &PavementLamp)
	{
		light.Candela = 70.0;
		light.Colour = {0.86, 0.92, 0.88};
	}
	else if (&look == &VehicleLamp)
	{
		light.Candela = 55.0;
		light.Colour = {0.86, 0.93, 0.96};
	}
	else
	{
		light.Candela = cosy ? 88.0 : 140.0;
		light.Reach = cosy ? 1050.0 : 1200.0;
		light.Colour = cosy ? Vec3{1.0, 0.76, 0.48} : Vec3{1.0, 0.92, 0.80};
		// Like office lamps with a grid: a pool of light under each, and an edge on the wall above which it gets dark. LightField has it dark
		// from the same angles on, 53 to 76 degrees.
		light.DoorDeg = 50.0;
		light.DoorLength = light.Length * 0.55;
		light.Bounce = RoomBounce;
	}
	return light;
}

/** A lamp with a shade: on a table, on a stand or on a cord. */
constexpr double ShadeCandela = 15.0;
inline LampLight LightOfShade()
{
	LampLight light;
	light.Form = LampLight::Shape::Bulb;
	light.Candela = ShadeCandela;
	light.Radius = 6.0;
	light.Reach = 900.0;
	light.Colour = {1.0, 0.70, 0.40};
	light.Bounce = RoomBounce;
	return light;
}

/** A lamp that is a model of its own, with the place of its light. */
struct ShadeLamp
{
	LampLight Light;
	Vec3 At;
	Vec3 Down; // where a panel shines
	Moment When;
};

/** The light of a model of the interiors (DecorModels.h). Its strength is 0 when nothing in it shines. */
inline ShadeLamp LampIn(const Placed& place)
{
	ShadeLamp lamp{LightOfShade(), place.At.Origin, place.At.Z * -1.0, Moment::Always};
	const DecorModel* model = FindDecor(place.Model);
	lamp.Light.Candela *= model ? model->Light.Share : 0.0;
	if (lamp.Light.Candela > 0.0)
	{
		const Vec3 at = model->Light.At;
		lamp.Light.Reach = model->Light.Reach > 0.0 ? model->Light.Reach : lamp.Light.Reach;
		lamp.Light.Colour = model->Light.Colour;
		lamp.At = place.At.ToWorld({at.x * place.Scale.x, at.y * place.Scale.y, at.z * place.Scale.z});
	}
	return lamp;
}

/** Every lit one of them. The heights are those of the shades in PropModels.h. */
inline std::vector<ShadeLamp> ShadeLampsOf(const CityLayout& city)
{
	std::vector<ShadeLamp> lamps;
	for (const Placed& place : city.Decor)
	{
		if (const ShadeLamp lamp = LampIn(place); lamp.Light.Candela > 0.0)
		{
			lamps.push_back(lamp);
		}
	}
	for (const PropPlace& prop : city.Props)
	{
		if (prop.Paint != PropPaint::WarmLight)
		{
			continue;
		}
		LampLight light = LightOfShade();
		Vec3 at;
		switch (prop.Kind)
		{
		case PropKind::TableLamp: at = {0, 0, 34}; break;
		case PropKind::FloorLamp: at = {0, 0, 146}; break;
		case PropKind::WallLamp:
			at = {0, 20, 195}; // in front of the shade: a hand's breadth from the wall it would burn a hole into the picture
			light.Candela *= 0.5;
			break;
		case PropKind::PendantLamp:
			at = {0, 0, -118}; // the shade is black metal, so all of the light goes down
			light.Form = LampLight::Shape::Panel;
			light.Width = light.Length = 22.0;
			light.DoorDeg = 45.0;
			light.DoorLength = 20.0;
			light.Candela *= 2.0;
			break;
		default: continue;
		}
		at = {at.x * prop.Scale.x, at.y * prop.Scale.y, at.z * prop.Scale.z};
		lamps.push_back({light, prop.At.ToWorld(at), prop.At.Z * -1.0, prop.When});
	}
	return lamps;
}

/** A fire of this radius in cm, as one soft ball of light in the upper half of its flames: any lower, and it burns the ground white. Under a ceiling it stays below it. */
struct FireLight
{
	double Candela, Radius, Height, Reach;
	Vec3 Colour;
};

inline FireLight LightOfFire(double radius)
{
	const double size = radius / 90.0;
	return {130.0 * std::pow(size, 1.6), radius * 0.45, std::max(std::min(radius * 1.6, 200.0), radius * 0.9), std::min(900.0 + 900.0 * size, 6000.0), {1.0, 0.42, 0.12}};
}
}
