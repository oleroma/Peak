// Writes everything that can be seen from one place of the city to a file, for draw.py: boxes with their surfaces, models,
// panes, lamps and fires with the light of Core/Lamps.h, the lights of the cars, and how bright moon, sky and haze are.
//
//     g++ -std=c++20 -O2 -ISource/Peak/Core Tools/preview/city/dump.cpp -o dump
//     ./dump --list
//     ./dump out.json s01_office_1 3000 0        a place of Core/Spots.h, how far to look, cm, and the hour of Core/Hour.h
//     ./dump out.json x y z x y z fov 3000 0     eye, what it looks at, degrees across
//
// It decides what is drawn and what is lit the way PeakCity.cpp and PeakProps.cpp do. A change there belongs here too.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>

#include "Bars.h"
#include "EdgeCover.h"
#include "Fires.h"
#include "Hour.h"
#include "Lamps.h"
#include "PropRig.h"
#include "Quality.h"
#include "Skyline.h"
#include "Soil.h"
#include "Spots.h"

using namespace PeakCore;

namespace
{
std::FILE* Out = nullptr;

/** Writes JSON. A comma goes before everything but the first in its list. */
struct Writer
{
	bool First = true;
	void Comma()
	{
		if (!First)
		{
			std::fputc(',', Out);
		}
		First = false;
	}
	void Open(char bracket) { Comma(); std::fputc(bracket, Out); First = true; }
	void Close(char bracket) { std::fputc(bracket, Out); First = false; }
	void Key(const char* name) { Comma(); std::fprintf(Out, "\"%s\":", name); First = true; }
	void Number(double v)
	{
		Comma();
		std::fprintf(Out, "%.6g", v == 0.0 ? 0.0 : v);
	}
	/** Places in the world need more digits than %.6g has. */
	void Far(double v)
	{
		Comma();
		std::fprintf(Out, "%.4f", v);
	}
	void Whole(long v) { Comma(); std::fprintf(Out, "%ld", v); }
	void Text(const std::string& v)
	{
		Comma();
		std::fputc('"', Out);
		for (const char c : v)
		{
			if (c == '"' || c == '\\')
			{
				std::fputc('\\', Out);
			}
			std::fputc(c, Out);
		}
		std::fputc('"', Out);
	}
	void Way(const Vec3& v) { Number(v.x); Number(v.y); Number(v.z); }
	void Place(const Vec3& v) { Far(v.x); Far(v.y); Far(v.z); }
	void Axes(const Frame& f)
	{
		Place(f.Origin);
		for (const Vec3& axis : {f.X, f.Y, f.Z})
		{
			Comma();
			std::fprintf(Out, "%.8g,%.8g,%.8g", axis.x, axis.y, axis.z);
		}
	}
	void KeyWay(const char* name, const Vec3& v) { Key(name); Open('['); Way(v); Close(']'); }
	void KeyPlace(const char* name, const Vec3& v) { Key(name); Open('['); Place(v); Close(']'); }
	void KeyNumber(const char* name, double v) { Key(name); Number(v); First = false; }
	void KeyText(const char* name, const std::string& v) { Key(name); Text(v); First = false; }
};

double AwayFrom(const Vec3& at, const Frame& box, const Vec3& half)
{
	const Vec3 d = at - box.Origin;
	return Length({std::max(std::fabs(Dot(d, box.X)) - half.x, 0.0), std::max(std::fabs(Dot(d, box.Y)) - half.y, 0.0), std::max(std::fabs(Dot(d, box.Z)) - half.z, 0.0)});
}

/** The numbers of the engine's FRandomStream, which decides in PeakCity.cpp which lamps are broken. */
struct EngineRandom
{
	uint32_t Seed;
	float Unit()
	{
		Seed = Seed * 196314165u + 907633515u;
		const uint32_t bits = 0x3F800000u | (Seed >> 9);
		float value;
		std::memcpy(&value, &bits, sizeof value);
		return value - 1.0f;
	}
};

struct Lamp
{
	size_t Block;
	Vec3 At, Down, Along; // the long side of the panel
	LampLight Light;
	double Level; // 0 when it is broken
};

/** APeakCity::AddLamps. Lamps of each layer, moment and kind are counted on their own, because their faults are drawn from one stream each. */
std::vector<Lamp> CityLamps(const CityLayout& city)
{
	std::vector<Lamp> lamps;
	for (const bool warm : {false, true})
	{
		for (int layer = 0; layer < 4; ++layer)
		{
			for (const Moment when : {Moment::Always, Moment::Before, Moment::After})
			{
				EngineRandom random{11};
				for (size_t n = 0; n < city.Blocks.size(); ++n)
				{
					const Block& b = city.Blocks[n];
					if (b.Material != (warm ? Surface::WarmLight : Surface::Light) || b.When != when || (GivesWay(b) ? 3 : b.Prop >= 0 ? 2 : HasOtherFinish(b) ? 1 : 0) != layer
						|| b.Half.z > 7.5 || std::min(b.Half.x, b.Half.y) < 12.5)
					{
						continue;
					}
					const float luck = random.Unit();
					random.Unit(); // the seed of its flicker
					const bool tilted = b.Box.Z.z < 0.99, needed = when != Moment::Always || Length(b.Box.Origin - city.Places.Guard) < 1500.0;
					const LampFault fault = warm ? LampFault::None : tilted
						? (luck < 0.15f ? LampFault::Dead : luck < 0.3f ? LampFault::Dying : luck < 0.65f && luck >= 0.55f ? LampFault::Buzzing : LampFault::None)
						: (luck < 0.04f ? LampFault::Dead : luck < 0.07f ? LampFault::Dying : luck < 0.17f && luck >= 0.13f ? LampFault::Buzzing : LampFault::None);
					Lamp lamp;
					lamp.Block = n;
					lamp.Level = (fault == LampFault::Dead || fault == LampFault::Dying) && !needed ? 0.0 : fault == LampFault::Buzzing ? 0.85 : 1.0;
					const LampLook& look = LookOfLamp(city, b.Box.Origin, b.Box.Z);
					lamp.Light = LightOfLamp(look, b.Half, warm && look.Falloff < 1.5);
					lamp.Down = -b.Box.Z;
					lamp.At = b.Box.Origin + lamp.Down * (b.Half.z + 0.5);
					lamp.Along = b.Half.x >= b.Half.y ? b.Box.X : b.Box.Y;
					if (when != Moment::Before)
					{
						lamps.push_back(lamp);
					}
				}
			}
		}
	}
	return lamps;
}

/** PeakCityMeshes::SootAt of PeakCity.cpp. */
double SootAt(const CityLayout& city, const Vec3& place)
{
	double most = 0.0;
	for (const Fire& flames : city.Fires)
	{
		Vec3 away = place - flames.Position;
		away.z *= away.z > 0.0 ? 0.45 : 1.5;
		most = std::max(most, 1.3 * (1.0 - Length(away) / (150.0 + 3.0 * flames.Size)));
	}
	return std::min(most, 1.0);
}

bool IsShade(PropKind kind) { return kind == PropKind::TableLamp || kind == PropKind::FloorLamp || kind == PropKind::PendantLamp || kind == PropKind::WallLamp; }

/** The middle of the shade or bulb, which is the part in the colour of the placement. */
Vec3 MiddleOfShade(PropKind kind)
{
	const ShapeMesh mesh = MakePropModel(kind, true);
	Vec3 low{1e9, 1e9, 1e9}, high{-1e9, -1e9, -1e9};
	for (const ShapeSection& section : mesh.Sections)
	{
		if (section.Slot != static_cast<int>(PropFinish::Paint))
		{
			continue;
		}
		for (const auto index : section.Indices)
		{
			const Vec3& p = mesh.Vertices[static_cast<size_t>(index)].At;
			low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
			high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
		}
	}
	return (low + high) * 0.5;
}

void WriteLight(Writer& w, const LampLight& light, double level)
{
	w.KeyText("form", light.Form == LampLight::Shape::Panel ? "panel" : "bulb");
	w.KeyNumber("candela", light.Candela * level);
	w.KeyNumber("width", light.Width);
	w.KeyNumber("length", light.Length);
	w.KeyNumber("radius", light.Radius);
	w.KeyNumber("reach", light.Reach);
	w.KeyNumber("door", light.DoorDeg);
	w.KeyNumber("door_length", light.DoorLength);
	w.KeyNumber("bounce", light.Bounce);
	w.KeyWay("colour", light.Colour);
}

void WriteLook(Writer& w, const PropLook& look)
{
	w.Open('[');
	w.Text(look.Material);
	w.Number(look.Red);
	w.Number(look.Green);
	w.Number(look.Blue);
	w.Number(look.Roughness);
	w.Number(look.Metallic);
	w.Close(']');
}

void WriteModel(Writer& w, const ShapeMesh& mesh)
{
	w.Open('{');
	w.Key("points");
	w.Open('[');
	for (const ShapeVertex& v : mesh.Vertices)
	{
		w.Way(v.At);
	}
	w.Close(']');
	w.Key("normals");
	w.Open('[');
	for (const ShapeVertex& v : mesh.Vertices)
	{
		w.Way(v.Normal);
	}
	w.Close(']');
	w.Key("parts");
	w.Open('[');
	for (const ShapeVertex& v : mesh.Vertices)
	{
		for (const double beside : PartOf(v))
		{
			w.Number(beside);
		}
	}
	w.Close(']');
	w.Key("sections");
	w.Open('[');
	for (const ShapeSection& section : mesh.Sections)
	{
		w.Open('{');
		w.KeyNumber("finish", section.Slot);
		w.Key("corners");
		w.Open('[');
		for (const auto index : section.Indices)
		{
			w.Whole(static_cast<long>(index));
		}
		w.Close(']');
		w.Close('}');
	}
	w.Close(']');
	w.Close('}');
}

/** The haze and the light of the sky at an hour, as PeakSky.cpp sets them. */
void WriteSky(Writer& w, double hour)
{
	const HourLook look = LookOfHour(hour);
	w.Key("sky");
	w.Open('{');
	w.KeyWay("haze", look.Haze);
	w.KeyWay("floor", look.Floor);
	w.KeyNumber("moon", look.Moon);
	w.KeyNumber("sky_light", look.SkyLight);
	w.KeyNumber("most_fog", CityAir::Most);
	w.Key("fogs"); // density and falloff, both per 1000 cm as the engine has them
	w.Open('[');
	for (const auto& [density, falloff] : {std::pair{CityAir::Density, CityAir::Falloff}, std::pair{CityAir::DustDensity, CityAir::DustFalloff}})
	{
		w.Open('[');
		w.Number(density);
		w.Number(falloff);
		w.Close(']');
	}
	w.Close(']');
	w.Close('}');
}

/** The lights of the cars in the street, as APeakSkyline::AddCars and ShareBeams have them on a level of High. */
void WriteCars(Writer& w, const CityLayout& city)
{
	w.Key("bulbs"); // kind, frame (12), size (3)
	w.Open('[');
	int number = 0;
	for (const ParkedCar& car : FindCars(city))
	{
		++number;
		const auto bulb = [&w, &car](const Vec3& at, const Vec3& size, CarLight kind)
		{
			Frame place = car.At;
			place.Origin = car.At.ToWorld(at);
			w.Open('[');
			w.Whole(static_cast<long>(kind));
			w.Axes(place);
			w.Way(size);
			w.Close(']');
		};
		if (car.Burning)
		{
			continue;
		}
		if (car.LightsOn || number % 2 == 0)
		{
			for (const double end : {-222.0, 222.0})
			{
				bulb({end, -84, 72}, {10, 14, 9}, CarLight::Hazard);
				bulb({end, 84, 72}, {10, 14, 9}, CarLight::Hazard);
			}
		}
		if (car.LightsOn)
		{
			bulb({-226, -62, 62}, {4, 30, 12}, CarLight::Red);
			bulb({-226, 62, 62}, {4, 30, 12}, CarLight::Red);
		}
	}
	w.Close(']');
	w.Key("beams"); // of headlights that really light the street: from where and which way
	w.Open('[');
	const std::vector<Frame> beams = FindBeams(city);
	for (size_t n = 0; n < beams.size() && n < static_cast<size_t>(ProfileOf(QualityLevel::High).HeadLights); ++n)
	{
		w.Open('[');
		w.Place(beams[n].Origin);
		w.Way(beams[n].X);
		w.Close(']');
	}
	w.Close(']');
}

/** The cards with flames and smoke that APeakEffects::ShowSheets puts around a fire, half a minute after they began. */
void WriteCards(Writer& w, const CityLayout& city, const Fire& fire, double seed, const Vec3& eye)
{
	const FireRoom room = RoomOf(city, fire);
	const Vec3 front = Normalized({eye.x - fire.Position.x, eye.y - fire.Position.y, 0.0}), side{-front.y, front.x, 0.0};
	w.Key("cards"); // sheet, foot (3), width, height, how far it leans back, picture, mirrored, brightness
	w.Open('[');
	const auto write = [&w](const FireCard& card, const Vec3& foot, double back, double power)
	{
		const double loop = 30.0 * FactsOf(card.Sheet).Rate * card.Pace / FirePictures + std::fabs(card.Start);
		w.Open('[');
		w.Whole(static_cast<long>(card.Sheet));
		w.Place(foot);
		w.Number(card.Width);
		w.Number(card.Height);
		w.Number(back);
		w.Whole(static_cast<long>((loop - std::floor(loop)) * FirePictures));
		w.Whole(card.Start < 0.0 ? 1 : 0);
		w.Number(power);
		w.Close(']');
	};
	const FireCard smoke = SmokeOf(PlumeOf(fire.Size, room.Above), seed);
	write(smoke, fire.Position + front * smoke.Front + Vec3{0.0, 0.0, smoke.Up}, 0.3, 1.0);
	for (int number = MostCards - 1; number >= 0; --number)
	{
		const FireCard flame = FlameOf(fire.Size, room, seed, number, std::atan2(side.y, side.x));
		write(flame, fire.Position + side * flame.Side + front * flame.Front, 0.5, number == 2 ? 0.8 : 1.0);
	}
	w.Close(']');
}

/** What stands in the streets and on the houses by the name of its model: name, frame, scale, tint, chance. */
void WritePlaced(Writer& w, const char* key, const PlacedList& list, const Spot& spot, double reach)
{
	w.Key(key);
	w.Open('[');
	for (const Placed& place : list)
	{
		if (Length(place.At.Origin - spot.Eye) > reach + 1000.0)
		{
			continue;
		}
		w.Open('[');
		w.Text(place.Model);
		w.Axes(place.At);
		w.Way(place.Scale);
		w.Way(place.Tint);
		w.Number(place.Seed);
		w.Close(']');
	}
	w.Close(']');
}

/** Paint, paper and floors, and what use and fire left on them, see Core/Indoors.h. */
void WriteCovers(Writer& w, const CityLayout& city, const Spot& spot, double reach)
{
	const Soil dirt(city);
	w.Key("linings"); // finish, frame (12), half (3), centre (3), soil
	w.Open('[');
	for (const Lining& sheet : city.Linings)
	{
		if (AwayFrom(spot.Eye, sheet.Box, sheet.Half) > reach)
		{
			continue;
		}
		const Block like{sheet.Box, sheet.Half, Surface::White};
		const Vec3 at = sheet.Box.Origin - dirt.ZeroOf(like);
		w.Open('[');
		w.Text(sheet.Finish);
		w.Axes(sheet.Box);
		w.Way(sheet.Half);
		w.Place({Dot(at, sheet.Box.X), Dot(at, sheet.Box.Y), Dot(at, sheet.Box.Z)});
		w.Number(dirt.Of(like));
		w.Close(']');
	}
	w.Close(']');
	w.Key("marks"); // name, frame (12), width, height, repeats, strength, tint (3)
	w.Open('[');
	for (const Blemish& mark : city.Marks)
	{
		if (Length(mark.At.Origin - spot.Eye) > reach + 300.0)
		{
			continue;
		}
		w.Open('[');
		w.Text(mark.Id);
		w.Axes(mark.At);
		w.Number(mark.Wide);
		w.Number(mark.High);
		w.Number(mark.Along);
		w.Number(mark.Strength);
		w.Way(mark.Tint);
		w.Close(']');
	}
	w.Close(']');
}

void WriteCity(const CityLayout& city, const Spot& spot, double reach, double hour)
{
	Writer w;
	w.Open('{');
	w.KeyText("name", spot.Name);
	w.KeyPlace("eye", spot.Eye);
	w.KeyPlace("at", spot.At);
	w.KeyNumber("fov", spot.Fov);
	w.KeyNumber("reach", reach);
	w.KeyNumber("car_lights", static_cast<double>(PropKind::CarLights));
	w.KeyNumber("glass_finish", static_cast<double>(PropFinish::Glass));
	w.KeyNumber("glow_finish", static_cast<double>(PropFinish::Glow));
	w.Key("shades");
	w.Open('[');
	for (int kind = 0; kind < static_cast<int>(PropKind::Count); ++kind)
	{
		if (IsShade(static_cast<PropKind>(kind)))
		{
			w.Whole(kind);
		}
	}
	w.Close(']');

	const std::vector<Lamp> lamps = CityLamps(city);
	std::map<size_t, double> levels; // of the lamp blocks
	for (const Lamp& lamp : lamps)
	{
		levels[lamp.Block] = lamp.Level;
	}

	// kind, finish, frame (12), half (3), centre (3), edges (3), 1 for a lamp with a light of its own, how bright it glows or how
	// much soot is on a pane, how far the disaster has reached it
	const EdgeCover cover(city.Blocks);
	const Soil dirt(city);
	w.Key("blocks");
	w.Open('[');
	for (size_t n = 0; n < city.Blocks.size(); ++n)
	{
		const Block& b = city.Blocks[n];
		if (b.When == Moment::Before || b.Prop >= 0 || AwayFrom(spot.Eye, b.Box, b.Half) > reach)
		{
			continue;
		}
		const auto level = levels.find(n);
		const EdgeData edge = cover.Look(b, dirt.ZeroOf(b));
		w.Open('[');
		w.Whole(static_cast<long>(b.Material));
		w.Whole(HasOtherFinish(b) ? 1 : 0);
		w.Axes(b.Box);
		w.Way(b.Half);
		w.Place(edge.Centre);
		w.Whole(edge.Open);
		w.Whole(edge.Corners[0]);
		w.Whole(edge.Corners[1]);
		w.Whole(level != levels.end());
		w.Number(level != levels.end() ? level->second : b.Material == Surface::Glass ? SootAt(city, b.Box.Origin) : 1.0);
		w.Number(dirt.Of(b));
		w.Close(']');
	}
	w.Close(']');

	std::set<PropKind> generated, shades;
	w.Key("props");
	w.Open('[');
	for (const PropPlace& place : city.Props)
	{
		const double away = Length(place.At.Origin - spot.Eye);
		if (place.When == Moment::Before || away > std::min(reach + 1000.0, PropSight(place.Kind)))
		{
			continue;
		}
		const int line = FindPropRig(place.Kind, place.Paint);
		if (line >= 0 && GetPropRig(line).Nothing)
		{
			continue;
		}
		w.Open('{');
		w.KeyNumber("kind", static_cast<double>(place.Kind));
		w.Key("paint");
		WriteLook(w, LookOf(place.Paint, place.Kind));
		w.KeyNumber("vehicle", IsVehicle(place.Kind));
		w.Key("frame");
		w.Open('[');
		w.Axes(place.At);
		w.Close(']');
		w.KeyWay("scale", place.Scale);
		if (line >= 0)
		{
			const PropRig& rig = GetPropRig(line);
			w.KeyText("asset", rig.Asset);
			w.KeyText("part", rig.Part);
			w.KeyNumber("half_turn", rig.HalfTurn);
			w.KeyWay("offset", rig.Offset);
			w.KeyWay("fit", rig.Scale);
			w.KeyNumber("one_paint", rig.Only != PropPaint::Count);
		}
		generated.insert(place.Kind); // also those with a real model, for when that is missing
		w.Close('}');
	}
	w.Close(']');

	WritePlaced(w, "outdoor", city.Outdoor, spot, reach);
	WritePlaced(w, "decor", city.Decor, spot, reach);
	WriteCovers(w, city, spot, reach);

	w.Key("models");
	w.Open('{');
	for (const PropKind kind : generated)
	{
		w.Key(std::to_string(static_cast<int>(kind)).c_str());
		WriteModel(w, MakePropModel(kind, true));
	}
	w.Close('}');
	w.Key("finishes");
	w.Open('[');
	for (int n = 0; n < static_cast<int>(PropFinish::Count); ++n)
	{
		WriteLook(w, LookOf(static_cast<PropFinish>(n)));
	}
	w.Close(']');

	w.Key("lamps");
	w.Open('[');
	for (const Lamp& lamp : lamps)
	{
		if (lamp.Level <= 0.0 || Length(lamp.At - spot.Eye) > reach + lamp.Light.Reach)
		{
			continue;
		}
		w.Open('{');
		w.KeyPlace("at", lamp.At);
		w.KeyWay("down", lamp.Down);
		w.KeyWay("along", lamp.Along);
		WriteLight(w, lamp.Light, lamp.Level);
		w.Close('}');
	}
	for (const Placed& place : city.Decor)
	{
		const ShadeLamp lamp = LampIn(place);
		if (lamp.Light.Candela <= 0.0 || Length(lamp.At - spot.Eye) > reach + lamp.Light.Reach)
		{
			continue;
		}
		w.Open('{');
		w.KeyPlace("at", lamp.At);
		w.KeyWay("down", lamp.Down);
		w.KeyWay("along", place.At.X);
		WriteLight(w, lamp.Light, 1.0);
		w.Close('}');
	}
	for (const WindowLight& window : WindowLightsOf(city))
	{
		const double share = WindowShare(window.At, window.In, spot.Eye);
		if (share <= 0.0 || Length(window.At - spot.Eye) > 4500.0)
		{
			continue;
		}
		w.Open('{');
		w.KeyPlace("at", window.At - window.In * window.Back);
		w.KeyWay("down", window.In);
		w.KeyWay("along", window.Along);
		WriteLight(w, window.Light, LookOfHour(hour).Windows * share);
		w.Close('}');
	}
	for (const PropPlace& place : city.Props)
	{
		if (place.When == Moment::Before || !IsShade(place.Kind) || place.Paint != PropPaint::WarmLight || Length(place.At.Origin - spot.Eye) > reach + LightOfShade().Reach)
		{
			continue;
		}
		static std::map<PropKind, Vec3> middles;
		if (!middles.contains(place.Kind))
		{
			middles[place.Kind] = MiddleOfShade(place.Kind);
		}
		const Vec3 in = middles[place.Kind];
		w.Open('{');
		w.KeyPlace("at", place.At.ToWorld({in.x * place.Scale.x, in.y * place.Scale.y, in.z * place.Scale.z}));
		w.KeyWay("down", -place.At.Z);
		w.KeyWay("along", place.At.X);
		WriteLight(w, LightOfShade(), 1.0);
		w.Close('}');
	}
	w.Close(']');

	w.Key("fires");
	w.Open('[');
	for (const Fire& fire : city.Fires)
	{
		const FireLight light = LightOfFire(fire.Size, RoomAbove(city, fire.Position, 2600.0));
		if (Length(fire.Position - spot.Eye) > reach + light.Reach)
		{
			continue;
		}
		w.Open('{');
		w.KeyPlace("at", fire.Position);
		w.KeyNumber("size", fire.Size);
		w.KeyNumber("candela", light.Candela);
		w.KeyNumber("radius", light.Radius);
		w.KeyNumber("height", light.Height);
		w.KeyNumber("reach", light.Reach);
		w.KeyWay("colour", light.Colour);
		WriteCards(w, city, fire, static_cast<double>(&fire - city.Fires.data() + 1) * 7.31, spot.Eye);
		w.Close('}');
	}
	w.Close(']');
	WriteSky(w, hour);
	WriteCars(w, city);
	w.Close('}');
}
}

int main(int argc, char** argv)
{
	const CityLayout city;
	const std::vector<Spot> spots = PictureSpots(city);
	if (argc == 2 && std::string(argv[1]) == "--list")
	{
		for (const Spot& spot : spots)
		{
			std::printf("%-26s eye %.0f %.0f %.0f  at %.0f %.0f %.0f  fov %.0f\n", spot.Name.c_str(), spot.Eye.x, spot.Eye.y, spot.Eye.z, spot.At.x, spot.At.y, spot.At.z, spot.Fov);
		}
		return 0;
	}
	Spot spot;
	if (argc == 5)
	{
		for (const Spot& one : spots)
		{
			if (one.Name == argv[2])
			{
				spot = one;
			}
		}
		if (spot.Name.empty())
		{
			std::fprintf(stderr, "no place is called %s, see --list\n", argv[2]);
			return 1;
		}
	}
	else if (argc == 11)
	{
		spot = {"here", {std::atof(argv[2]), std::atof(argv[3]), std::atof(argv[4])}, {std::atof(argv[5]), std::atof(argv[6]), std::atof(argv[7])}, std::atof(argv[8])};
	}
	else
	{
		std::fprintf(stderr, "dump --list | dump file place reach hour | dump file x y z x y z fov reach hour\n");
		return 1;
	}
	Out = std::fopen(argv[1], "wb");
	if (!Out)
	{
		std::fprintf(stderr, "%s cannot be written\n", argv[1]);
		return 1;
	}
	WriteCity(city, spot, std::atof(argv[argc - 2]), std::atof(argv[argc - 1]));
	return std::fclose(Out) == 0 ? 0 : 1;
}
