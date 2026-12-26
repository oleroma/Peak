// The light of the sky between deep night and the blue hour some forty minutes after sunset. The dome, the sky light, the haze, the
// moon and the walls of the far city take their numbers from here, in PeakSky.cpp, PeakSkyline.cpp and the previews of Tools/preview.
//
// Lamps, fires and lit windows know nothing of it: they are as bright at every hour and stand out less, the brighter the sky is.
// LightField in Tactics.h, the rule for who sees whom, does not read it either.
#pragma once

#include "PeakMath.h"

namespace PeakCore
{
/** The air of the whole city in the units of the engine's fog. PeakSky.cpp makes the fog of it, and the shaders of the far city and the sky
 *  have to know what that fog leaves of their light. */
struct CityAir
{
	static constexpr double Density = 0.022, Falloff = 0.05;       // thin enough to see the fires a kilometre away
	/** Dust lies in the streets, not above the roofs. A hundred metres down a street more than half of a house is gone in it,
	 *  and from a top floor the same street is clear. */
	static constexpr double DustDensity = 0.11, DustFalloff = 0.6;
	static constexpr double Most = 0.96;
};

struct HourLook
{
	Vec3 Haze;        // what the air adds on the way to the eye, the colour of the engine's fog
	Vec3 Mist;        // where the sky meets the houses and nothing burns
	double Photo;     // times the photographed night with the moon behind broken clouds
	double Moon;      // what is left of its light, 1 to 0
	Vec3 High, Low;   // the clear sky after sunset, overhead and low down
	Vec3 Band;        // the last of the sun
	Vec3 Walls;       // what the sky gives to a wall, times that of the deep night
	double SkyLight;  // times the strength of the engine's sky light, which has to stand in for less as the sky itself gets brighter
	Vec3 Floor;       // what comes up from the floors, for the lower half of the sky light
	double Windows;   // times what comes in through the windows in the deep night (Lamps.h)
};

/** The sun went down behind the houses in the south-west. */
constexpr double SunsetBearing = 2.86;

/** 0 is deep night, 1 the blue hour. */
inline HourLook LookOfHour(double hour)
{
	// The sky loses half of its light every few minutes, so most of the change is near 1.
	const double late = Clamp(hour, 0.0, 1.0), day = (std::exp(2.5 * late) - 1.0) / (std::exp(2.5) - 1.0);
	const auto blend = [day](const Vec3& night, const Vec3& dusk) { return night + (dusk - night) * day; };
	HourLook look;
	// Brighter than the houses in it, so that they stand out as silhouettes. Concrete dust in moonlight: grey, hardly blue.
	look.Haze = blend({0.0200, 0.0265, 0.0330}, {0.033, 0.047, 0.075});
	look.Mist = blend({0.0225, 0.0255, 0.0290}, {0.040, 0.058, 0.096});
	look.Photo = 0.0185 * (1.0 - late);
	look.Moon = (1.0 - late) * (1.0 - late);
	look.High = Vec3{0.0085, 0.027, 0.088} * day;
	look.Low = Vec3{0.040, 0.076, 0.145} * day;
	look.Band = Vec3{0.80, 0.27, 0.05} * day;
	look.Walls = blend({1.0, 1.0, 1.0}, {1.2, 1.6, 2.4});
	look.SkyLight = 1.0 - 0.6 * day;
	// There is less red in it than in what arrives, because the tint of the sky light comes on top: a warm grey. With as much red
	// as the rest every ceiling in the city is salmon.
	look.Floor = blend({0.0234, 0.0213, 0.0159}, {0.0354, 0.0337, 0.0316});
	look.Windows = 1.0 + 2.0 * day;
	return look;
}
}
