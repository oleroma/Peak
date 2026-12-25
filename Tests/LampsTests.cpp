#include "Check.h"
#include "Lamps.h"

using namespace PeakCore;

static bool Inside(const Block& b, const Vec3& p)
{
	const Vec3 in = b.Box.ToLocal(p);
	return std::fabs(in.x) < b.Half.x && std::fabs(in.y) < b.Half.y && std::fabs(in.z) < b.Half.z;
}

/** Whether something solid stands around this point, so that the light in it would light nothing. */
static bool Buried(const CityLayout& city, const Vec3& p, Moment when, const Block* lamp)
{
	for (const Block& b : city.Blocks)
	{
		const bool together = b.When == Moment::Always || when == Moment::Always || b.When == when;
		if (&b != lamp && together && b.Material != Surface::Glass && Inside(b, p))
		{
			return true;
		}
	}
	return false;
}

static void Panels(const CityLayout& city)
{
	int lamps = 0, buried = 0, street = 0;
	for (const Block& b : city.Blocks)
	{
		if (!IsPanelLamp(b))
		{
			continue;
		}
		++lamps;
		const Vec3 below = b.Box.Origin - b.Box.Z * 8.0; // where PeakCity.cpp hangs the light
		buried += Buried(city, below, b.When, &b) ? 1 : 0;
		const LampLook& look = LookOfLamp(city, b.Box.Origin, b.Box.Z);
		const LampLight light = LightOfLamp(look, b.Half);
		const bool outdoors = &look == &StreetLamp || &look == &TallStreetLamp;
		street += outdoors ? 1 : 0;
		EXPECT(light.Form == LampLight::Shape::Panel && light.Width > 0.0 && light.Length >= light.Width);
		EXPECT((light.Candela > 200.0) == outdoors);
		// At the edge of its reach a lamp is dimmer than moonlight, or one would see where its light is cut off.
		// Where it is cut off there is next to nothing left. Rooms are 3 m high, so a lamp with doors shines that far only past their edge.
		const double aside = light.DoorLength > 0.0 ? std::cos(light.DoorDeg * DegToRad) : 1.0;
		EXPECT(light.Candela * aside * 1.0e4 / (light.Reach * light.Reach) < 1.0);
	}
	EXPECT(lamps > 300 && street > 10);
	EXPECT(buried <= lamps / 50);
	std::printf("%d panels, %d of them in the street, %d behind something\n", lamps, street, buried);

	// Straight under a street lamp there is as much light as under a ceiling lamp, from twice as high.
	const LampLight office = LightOfLamp(CeilingLamp, {70, 14, 3}), road = LightOfLamp(StreetLamp, {14, 25, 4}), wide = LightOfLamp(TallStreetLamp, {14, 25, 4});
	EXPECT_NEAR(office.Candela * 1.0e4 / (330.0 * 330.0), 12.5, 2.5);
	EXPECT_NEAR(road.Candela * 1.0e4 / (540.0 * 540.0), 11.0, 2.5);
	EXPECT_NEAR(wide.Candela * 1.0e4 / (850.0 * 850.0), 11.0, 2.5);
}

static void Shades(const CityLayout& city)
{
	const std::vector<ShadeLamp> lamps = ShadeLampsOf(city);
	int buried = 0, domes = 0;
	for (const ShadeLamp& lamp : lamps)
	{
		if (lamp.Light.Form == LampLight::Shape::Panel && lamp.Light.DoorLength > 0.0) // under a dome that lets nothing through
		{
			const double edge = lamp.Light.DoorDeg * DegToRad, beside = lamp.Light.Width + lamp.Light.DoorLength * std::sin(edge), below = lamp.Light.DoorLength * std::cos(edge);
			EXPECT(std::atan2(beside, below) < 72.0 * DegToRad); // steps away from the table the floor is dark
			EXPECT(lamp.Down.z < -0.9);
			++domes;
		}
		EXPECT(lamp.Light.Candela > 0.0 && lamp.Light.Candela < 35.0 && lamp.Light.Reach >= 200.0); // a candle or a screen lights its table and the faces round it
		EXPECT(lamp.Light.Form == LampLight::Shape::Panel ? lamp.Light.Width > 0.0 : lamp.Light.Radius > 0.0);
		// Without shadows it must not reach through more than one floor, and it stays weaker than two ceiling lamps.
		const SimpleLamp simple = SimpleOf(lamp.Light);
		EXPECT(simple.Reach <= 330.0 && simple.Brightness > 1.0 && simple.Brightness < 2.0 * CeilingLamp.Brightness);
		EXPECT((simple.ConeDeg > 0.0) == (lamp.Light.Form == LampLight::Shape::Panel) && simple.ConeDeg < 80.0);
		// The glowing box of the lamp itself is around the light. Nothing else may be.
		for (const Block& b : city.Blocks)
		{
			if (b.Prop < 0 && b.Material != Surface::Glass && (b.When == Moment::Always || b.When == lamp.When) && Inside(b, lamp.At))
			{
				++buried;
			}
		}
	}
	EXPECT(lamps.size() > 100);
	EXPECT(domes >= 10); // most of them over the tables of the restaurant
	EXPECT(buried <= static_cast<int>(lamps.size()) / 50);
	std::printf("%d lamps with a shade, %d of them domes, %d behind something\n", static_cast<int>(lamps.size()), domes, buried);
}

/** The night comes in through every window, from outside of the wall into the room behind it. */
static void Windows(const CityLayout& city)
{
	const std::vector<WindowLight> lights = WindowLightsOf(city);
	int astray = 0, shaded = 0;
	for (const WindowLight& window : lights)
	{
		const LampLight& light = window.Light;
		const double whole = NightGlow * light.Width * light.Length * 1.0e-4, inside = light.Candela * 1.0e4 / std::pow(window.Back + WindowDepth, 2.0); // lux, some steps into the room
		EXPECT(window.Back >= 0.0 && window.Back <= WindowBack && (window.Back == 0.0 || !InsideTower(city, window.At - window.In * window.Back)));
		EXPECT(light.Form == LampLight::Shape::Panel && inside > 0.0 && inside <= whole * 1.0e4 / (WindowDepth * WindowDepth) + 1.0e-9);
		EXPECT(inside < 2.1); // a sixth of what lies under a ceiling lamp, before the widest gaps
		EXPECT(light.Length >= light.Width && light.Length <= 800.0 && light.Reach > light.Length);
		EXPECT_NEAR(Length(window.In), 1.0, 1.0e-6);
		EXPECT_NEAR(Dot(window.In, window.Along), 0.0, 1.0e-6);
		if (window.Along.z == 0.0 && window.In.z == 0.0) // of a tower that stands upright
		{
			astray += city.TowerAt(window.At + window.In * 60.0) == Region::Street ? 1 : 0;
		}
		shaded += inside < whole * 0.35e4 / (WindowDepth * WindowDepth) ? 1 : 0;
	}
	EXPECT(lights.size() > 600 && lights.size() < 1500);
	EXPECT(astray == 0);
	EXPECT(shaded > 20); // another tower stands before them
	const FlashState quiet, blast{1.0, 2};
	const Vec3 towards{-std::cos(FlashBearings[2]), -std::sin(FlashBearings[2]), 0.0}; // into a room whose window looks at it
	EXPECT(FlashInWindow(towards, quiet) == 1.0);
	EXPECT_NEAR(FlashInWindow(towards, blast), 10.0, 1.0e-6);
	EXPECT(FlashInWindow(towards * -1.0, blast) < 1.5);
	const Vec3 at{0, 0, 5000}, in{1, 0, 0};
	EXPECT(WindowShare(at, in, {50, 900, 5160}) == 1.0 && WindowShare(at, in, {400, 0, 4640}) == 1.0); // in the room, and one storey below
	EXPECT(WindowShare(at, in, {-310, 0, 5000}) == 0.0 && WindowShare(at, in, {900, 0, 150}) == 0.0); // outside before it, and in the street behind the tower
	std::printf("%d windows let the night in, %d of them with a tower before them\n", static_cast<int>(lights.size()), shaded);
}

static void Shadows()
{
	// What throws a shadow by moonlight does so by lamplight. What glows and what is made of glass never does.
	for (int index = 0; index < static_cast<int>(PropKind::Count); ++index)
	{
		const PropKind kind = static_cast<PropKind>(index);
		EXPECT(!PropShadow(kind) || PropShadowOfLamps(kind));
	}
	for (const PropKind kind : {PropKind::TableLamp, PropKind::FloorLamp, PropKind::WallLamp, PropKind::PendantLamp, PropKind::Bulb, PropKind::Candle, PropKind::SedanWindows, PropKind::Portrait})
	{
		EXPECT(!PropShadowOfLamps(kind));
	}
	EXPECT(PropShadowOfLamps(PropKind::Table) && PropShadowOfLamps(PropKind::OfficeChair) && PropShadowOfLamps(PropKind::Bookcase));
}

static void Burning()
{
	EXPECT_NEAR(LightOfFire(90.0).Candela, 80.0, 0.1);
	for (double radius = 20.0; radius < 400.0; radius += 20.0)
	{
		const FireLight small = LightOfFire(radius), large = LightOfFire(radius + 20.0);
		EXPECT(large.Candela > small.Candela && large.Radius > small.Radius && large.Reach >= small.Reach && small.Height > small.Radius);
	}
}

static void Sleeping(const CityLayout& city)
{
	const Vec3 eye{0, 0, 5000};
	EXPECT(LampMatters({900, 0, 5150}, true, eye, true) && LampMatters({900, 0, 5150 + CityLayout::StoreyHeight}, true, eye, true)); // this storey and the next
	EXPECT(!LampMatters({300, 0, 5150 + 3 * CityLayout::StoreyHeight}, true, eye, true));
	EXPECT(LampMatters({300, 0, 5150 + 3 * CityLayout::StoreyHeight}, true, eye, false)); // from outside through the windows
	EXPECT(LampMatters({0, 9000, 300}, false, eye, true) && !LampMatters({0, 9000, 300}, true, eye, true));
	// Every lamp of every tower, for an eye beside each of them: it burns itself, and most others sleep.
	std::vector<Vec3> all;
	for (const Block& block : city.Blocks)
	{
		if (IsPanelLamp(block) && InsideTower(city, block.Box.Origin))
		{
			all.push_back(block.Box.Origin);
		}
	}
	double awake = 0.0;
	for (const Vec3& from : all)
	{
		EXPECT(LampMatters(from, true, from, true));
		awake += static_cast<double>(std::count_if(all.begin(), all.end(), [&](const Vec3& lamp) { return LampMatters(lamp, true, from, true); }));
	}
	awake /= static_cast<double>(all.size() * all.size());
	std::printf("%d ceiling lamps in the towers, %.0f %% of them awake\n", static_cast<int>(all.size()), awake * 100.0);
	EXPECT(awake < 0.5);
}

int main()
{
	const CityLayout city;
	Panels(city);
	Sleeping(city);
	Shades(city);
	Windows(city);
	Shadows();
	Burning();
	return Report();
}
