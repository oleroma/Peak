// What lamps and fires give off on the levels with bounced light: real sizes, real units, light that fades with the square
// of the distance. PeakCity.cpp, PeakEffects.cpp and the cloud preview read the same numbers. The low levels keep the spot
// lights of LampLook in Skyline.h, and LightField in Tactics.h, the rule for who sees whom, reads neither.
//
// The scale is that of the picture and not of a real night, but what stands beside each other is as in a real one: under a street
// lamp there is about as much light as under a ceiling lamp, a fire of a metre gives two thirds of what a lamp does, a shade on a table
// a seventh of it, and all of them far more than the moon. At EV -0.4 a pale wall under a lamp looks as it does in a photo.
// The colours are what a camera shows that is set between lamplight and daylight, or every room would drown in orange.
#pragma once

#include <string_view>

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
		// Few and weak, so that the street stays dark between them. The dust in the air takes their light up too, and stronger ones fill
		// the whole street with one brown cloud.
		light.Candela = tall ? 175.0 : 90.0;
		light.Colour = {1.0, 0.67, 0.28}; // sodium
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
		light.Candela = cosy ? 75.0 : 115.0;
		light.Reach = cosy ? 850.0 : 900.0; // what is left further away is not worth a ray, and each lamp more that reaches a wall is grain on it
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
	Vec3 Along{0, 0, 0}; // its long side, when it has one
};

/** Puts the lamp into a dome that lets nothing through: all of its light goes down, and none of it further out than the edge of the shade allows.
 *  A table below has its own pool of light then, and between two tables the floor is dark. */
inline void UnderDome(LampLight& light, double width, double doorDeg, double doorLength, double stronger)
{
	light.Form = LampLight::Shape::Panel;
	light.Width = light.Length = width;
	light.DoorDeg = doorDeg;
	light.DoorLength = doorLength;
	light.Candela *= stronger;
}

/** The light of a model of the interiors (DecorModels.h). Its strength is 0 when nothing in it shines. */
inline ShadeLamp LampIn(const Placed& place)
{
	ShadeLamp lamp{LightOfShade(), place.At.Origin, place.At.Z * -1.0, Moment::Always};
	const DecorModel* model = FindDecor(place.Model);
	lamp.Light.Candela *= model ? model->Light.Share : 0.0;
	if (lamp.Light.Candela > 0.0)
	{
		const std::string_view id = model->Id;
		if (id == "Interior/PendantMetal")
		{
			UnderDome(lamp.Light, 16.0, 40.0, 18.0, 1.7); // its bulb hangs 10 cm above an edge 39 cm wide, so at 63 degrees the light ends
		}
		else if (id == "Interior/PendantDrum")
		{
			UnderDome(lamp.Light, 38.0, 88.0, 0.0, 1.0); // a white disc closes the cloth at its lower end and gives less and less light to the sides
		}
		Vec3 at = model->Light.At;
		if (id == "Interior/MonitorOn" || id == "Interior/MonitorOnB" || id == "Interior/MonitorCracked")
		{
			// The whole picture shines. A bulb in front of it would burn a white spot into its middle.
			lamp.Light.Form = LampLight::Shape::Panel;
			lamp.Light.Width = 28.0;
			lamp.Light.Length = 50.0;
			lamp.Down = place.At.Y;
			lamp.Along = place.At.X;
			at.y = 3.5; // the glass is at 2.3
		}
		else if (id == "Interior/Aquarium")
		{
			lamp.Light.Form = LampLight::Shape::Panel;
			lamp.Light.Width = 58.0;
			lamp.Light.Length = 116.0;
			lamp.Down = place.At.Y;
			lamp.Along = place.At.X;
			at.y = 45.0; // the glass is at 42.8 and the rim of the cabinet at 44.8
		}
		lamp.Light.Reach = model->Light.Reach > 0.0 ? model->Light.Reach : lamp.Light.Reach;
		lamp.Light.Colour = model->Light.Colour;
		lamp.At = place.At.ToWorld({at.x * place.Scale.x, at.y * place.Scale.y, at.z * place.Scale.z});
	}
	return lamp;
}

/** The same lamp on the levels without bounced light: no shadows, so it ends before the next storey, and not by the square of the distance, as those of
 *  LampLook in Skyline.h. It brightens the table and the wall beside it, which takes next to nothing of the frame. */
struct SimpleLamp
{
	double Brightness, Reach;
	double ConeDeg; // from its middle to its edge. 0: it shines to every side
};
inline SimpleLamp SimpleOf(const LampLight& light)
{
	const double cone = light.Form == LampLight::Shape::Bulb ? 0.0 : light.DoorLength > 0.0 ? 58.0 : 76.0;
	return {8.0 * std::sqrt(light.Candela / ShadeCandela), Clamp(light.Reach * 0.5, 90.0, 330.0), cone};
}

/** The light that a room throws back at people, as a multiple of FillLight in Tactics.h, which is made for the simple lamps. Real ones are that much stronger. */
constexpr double RealRoomFill = 4.0;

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
			UnderDome(light, 22.0, 45.0, 20.0, 2.0);
			break;
		default: continue;
		}
		at = {at.x * prop.Scale.x, at.y * prop.Scale.y, at.z * prop.Scale.z};
		lamps.push_back({light, prop.At.ToWorld(at), prop.At.Z * -1.0, prop.When});
	}
	return lamps;
}

/** The night that comes in where the outer wall is open or has a window. */
struct WindowLight
{
	LampLight Light; // a flat one as large as the opening, along its long side
	Vec3 At, In, Along; // the middle of the opening
	double Back = 0.0; // how far outside of it the light hangs, cm
};

/**
 * The light of the clouds and of the burning city in a window, as if its opening gave off so many cd/m2. The night that one sees behind it is
 * a tenth as bright: films light their nights the same way, so that a dark room has a cold edge of light on its floor, and a man in front of
 * a window an outline. A ceiling lamp makes a pool twenty times as bright.
 */
constexpr double NightGlow = 1.2;
constexpr double WindowReach = 1100.0; // three or four steps into the room there is something to see by, and nothing beyond
/** It does not hang in the opening, where frames and blinds would shine more than the night behind them, but this far outside if there is room for it, and is
 *  so much stronger that WindowDepth inside there is as much light. So the bars of a window fall as shadows on the floor. */
constexpr double WindowBack = 600.0, WindowDepth = 400.0;
constexpr double StreetLevel = 500.0; // up to this height the lamps and fires of the street shine in, and a light outside would lie on the pavement

/** How much of it burns for an eye that is here: all of it on its own storey and the next ones, nothing three metres outside the wall. Seen from the
 *  street its light would lie on the blinds behind the panes, as if there were power. */
inline double WindowShare(const Vec3& at, const Vec3& in, const Vec3& eye)
{
	return Clamp(1.0 + Dot(eye - at, in) / 300.0, 0.0, 1.0) * Clamp((900.0 - std::fabs(eye.z - at.z)) / 200.0, 0.0, 1.0);
}

/** Whether this is inside one of the three towers. */
inline bool InsideTower(const CityLayout& city, const Vec3& p)
{
	if (city.TowerAt(p) != Region::Street)
	{
		return true;
	}
	for (const int part : {0, CityLayout::WreckBreak})
	{
		const Vec3 in = city.FrameOf(Region::Wreck, part).ToLocal(p);
		const int k = static_cast<int>(std::floor(in.z / CityLayout::StoreyHeight));
		const int i = static_cast<int>(std::floor((in.x + CityLayout::HalfWidth) / CityLayout::Tile)), j = static_cast<int>(std::floor((in.y + CityLayout::HalfWidth) / CityLayout::Tile));
		if ((k >= CityLayout::WreckBreak) == (part > 0) && CityLayout::Stands(Region::Wreck, k, i, j))
		{
			return true;
		}
	}
	return false;
}

/** Whether a lamp has to burn for an eye that is here. The engine does not know that floors hide a lamp's light, and pays for all of them in the
 *  direction of view. A lamp of the street always counts. One in a tower counts up to 50 m away, and for an eye that is in a tower itself on its own
 *  storey and those next to it, the further to the side the more, because the fallen tower leans. In the windows of the others the tubes glow on. */
inline bool LampMatters(const Vec3& lamp, bool lampInside, const Vec3& eye, bool eyeInside)
{
	if (!lampInside)
	{
		return true;
	}
	const double aside = std::hypot(lamp.x - eye.x, lamp.y - eye.y), above = std::fabs(lamp.z - eye.z);
	if (aside > 5000.0)
	{
		return false;
	}
	return !eyeInside || above < (aside > 3200.0 ? 2.5 : 1.9) * CityLayout::StoreyHeight + (aside > 3200.0 ? 0.0 : 0.15 * aside);
}

/** How much of the sky and of the city's glow a spot in an outer wall has before it, 1 for all of it. The towers stand close to each other. */
inline double OpenView(const CityLayout& city, const Vec3& at, const Vec3& out)
{
	int open = 0, rays = 0;
	for (const double turn : {-0.7, 0.0, 0.7})
	{
		for (const double rise : {0.0, 0.5})
		{
			const Vec3 side = Cross({0, 0, 1}, out), way = Normalized(out * std::cos(turn) + side * std::sin(turn) + Vec3{0, 0, rise});
			bool free = true;
			for (double far = 150.0; far < 4000.0 && free; far *= 1.5)
			{
				free = !InsideTower(city, at + way * far);
			}
			open += free ? 1 : 0;
			++rays;
		}
	}
	return static_cast<double>(open) / rays;
}

/** How many times as bright a window is while something blows up on the horizon, most of all when it looks that way. */
inline double FlashInWindow(const Vec3& in, const FlashState& flash)
{
	const double bearing = FlashBearings[flash.Site], facing = -(in.x * std::cos(bearing) + in.y * std::sin(bearing));
	return 1.0 + 9.0 * flash.Strength * Clamp(0.2 + 0.8 * facing, 0.0, 1.0);
}

/** One for every opening of 4 m, or for two beside each other. */
inline std::vector<WindowLight> WindowLightsOf(const CityLayout& city)
{
	const auto share = [](const WallTile& tile) // of the light outside that the wall lets in
	{
		switch (tile.Is)
		{
		case WallTile::State::Whole: return tile.Home ? 0.5 : 0.7; // dusty panes, and blinds or curtains beside them
		case WallTile::State::Open: case WallTile::State::Stump: case WallTile::State::Torn: return 1.0;
		case WallTile::State::Door: return 0.4;
		default: return 0.0;
		}
	};
	std::vector<WindowLight> lights;
	for (size_t n = 0; n < city.Walls.size(); ++n)
	{
		const WallTile& tile = city.Walls[n];
		double glow = share(tile);
		if (glow <= 0.0)
		{
			continue;
		}
		Vec3 left = tile.At.Origin;
		double wide = WallPlan::Tile;
		if (n + 1 < city.Walls.size())
		{
			const WallTile& next = city.Walls[n + 1];
			const Vec3 step = next.At.Origin - left;
			if (next.Storey == tile.Storey && share(next) > 0.0 && Dot(next.At.Y, tile.At.Y) > 0.999 && std::fabs(Length(step) - WallPlan::Tile) < 1.0 && std::fabs(Dot(step, tile.At.Y)) < 1.0)
			{
				glow = (glow + share(next)) * 0.5;
				left = Dot(step, tile.At.X) < 0.0 ? next.At.Origin : left;
				wide *= 2.0;
				++n;
			}
		}
		const WallPlan plan = WallPlanOf(tile.Look, tile.Storey);
		const bool gone = tile.Is == WallTile::State::Stump || tile.Is == WallTile::State::Torn;
		const double low = gone ? 0.0 : plan.Sill, high = gone ? WallPlan::Ceiling : plan.Head;
		WindowLight light;
		light.At = left + tile.At.X * (wide * 0.5) + tile.At.Z * ((low + high) * 0.5) - tile.At.Y * 1.0;
		light.In = -tile.At.Y;
		light.Along = tile.At.X;
		if (light.At.z < StreetLevel)
		{
			continue;
		}
		glow *= OpenView(city, light.At, tile.At.Y);
		while (light.Back < WindowBack && !InsideTower(city, light.At + tile.At.Y * (light.Back + 150.0)))
		{
			light.Back += 100.0;
		}
		light.Light.Width = high - low;
		light.Light.Length = wide;
		light.Light.Candela = NightGlow * glow * light.Light.Width * light.Light.Length * 1.0e-4 * std::pow((light.Back + WindowDepth) / WindowDepth, 2.0);
		light.Light.Reach = light.Back + WindowReach;
		light.Light.Colour = {0.50, 0.70, 1.0};
		if (glow > 0.05)
		{
			lights.push_back(light);
		}
	}
	return lights;
}

/** Times as much light as the same fire in a room, where the wall beside it would hide its flames in white. With more, it colours every house and all
 *  the dust in the street, and nothing is left but orange: the fire has to be the only thing that burns. */
constexpr double OpenFire = 1.25;

/** A fire of this radius in cm, as one soft ball of light in the upper half of its flames: any lower, and it burns the ground white. Under a ceiling, which is `above` over it, it stays below it. */
struct FireLight
{
	double Candela, Radius, Height, Reach;
	Vec3 Colour;
};

inline FireLight LightOfFire(double radius, double above = LowRoom)
{
	const double size = radius / 90.0;
	FireLight fire{80.0 * std::pow(size, 1.6), radius * 0.45, std::max(std::min(radius * 1.6, 200.0), radius * 0.9), 900.0 + 900.0 * size, {1.0, 0.42, 0.12}};
	if (above > LowRoom)
	{
		// In the open the flames stand twice as high, and the wet road, the cars and the smoke take up their light from far away.
		fire.Candela *= OpenFire;
		fire.Radius *= 1.5;
		fire.Height *= 1.25;
		fire.Reach *= 2.2;
	}
	fire.Reach = std::min(fire.Reach, 6000.0);
	return fire;
}
}
