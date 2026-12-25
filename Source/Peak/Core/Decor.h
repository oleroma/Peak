// What the map has to know about a model that rooms and streets are furnished with by name. DecorModels.h lists them all.
#pragma once

#include <vector>

#include "Ballistics.h"

namespace PeakCore
{
/** Part of a model that stops people and bullets. */
struct ModelBox
{
	Surface Material;
	Vec3 Low, High;
};

/** The light a model gives while there is power. Its strength is a share of ShadeCandela in Lamps.h, none if zero. */
struct ModelLight
{
	Vec3 At; // just outside the bulb
	double Share = 0.0, Reach = 0.0;
	Vec3 Colour{1, 1, 1};
};

/** Centimetres from the point it is placed by: x to the right for whoever looks at it, y towards them, z up. */
struct DecorModel
{
	const char* Id; // its entry in Assets/manifest
	Vec3 Low, High; // all of it
	double Sight;   // how far it is drawn
	bool bShadow;
	std::vector<ModelBox> Solid; // nothing for what is only looked at
	ModelLight Light;
};
}
