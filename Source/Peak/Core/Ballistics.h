// External ballistics with standard drag functions, and penetration of building materials.
// SI units: metres, seconds, kilograms, joules.
#pragma once

#include "PeakMath.h"

namespace PeakCore
{
enum class DragModel { G1, G7 };

struct Cartridge
{
	const char* Name;
	double MassKg;
	double DiameterM;
	double MuzzleVelocity;
	double PowderKg;
	double BallisticCoefficient; // lb/in^2, against Drag
	DragModel Drag;
	int Projectiles;
	double GelPenetrationCm;     // at muzzle velocity
	double CavityCm;             // permanent wound channel diameter
	double FragmentVelocity;     // breaks up in tissue above this speed, 0 for never
};

inline double DragCoefficient(DragModel model, double mach)
{
	struct Entry { double Mach, Cd; };
	static constexpr Entry G1[] = {
		{0.0, .2629}, {.5, .2032}, {.6, .2034}, {.7, .2165}, {.8, .2546}, {.9, .3415}, {.95, .4084}, {1.0, .4805},
		{1.05, .5427}, {1.1, .5883}, {1.2, .6393}, {1.3, .6589}, {1.4, .6621}, {1.5, .6573}, {1.8, .6210},
		{2.0, .5934}, {2.5, .5397}, {3.0, .5133}, {3.5, .5019}};
	static constexpr Entry G7[] = {
		{0.0, .1198}, {.5, .1194}, {.7, .1194}, {.8, .1242}, {.875, .1368}, {.9, .1464}, {.925, .1660}, {.95, .2054},
		{.975, .2993}, {1.0, .3803}, {1.025, .4015}, {1.05, .4043}, {1.1, .4014}, {1.2, .3884}, {1.3, .3732},
		{1.4, .3580}, {1.5, .3440}, {1.6, .3315}, {1.8, .3117}, {2.0, .2980}, {2.5, .2697}, {3.0, .2424}, {3.5, .2200}};
	const Entry* table = model == DragModel::G1 ? G1 : G7;
	const int count = model == DragModel::G1 ? static_cast<int>(sizeof(G1) / sizeof(Entry)) : static_cast<int>(sizeof(G7) / sizeof(Entry));
	for (int i = 1; i < count; ++i)
	{
		if (mach < table[i].Mach)
		{
			const double t = (mach - table[i - 1].Mach) / (table[i].Mach - table[i - 1].Mach);
			return Lerp(table[i - 1].Cd, table[i].Cd, t);
		}
	}
	return table[count - 1].Cd;
}

struct BulletState
{
	Vec3 Position;
	Vec3 Velocity;
};

inline Vec3 BulletAcceleration(const Cartridge& round, const Vec3& velocity)
{
	constexpr double AirDensity = 1.225, SpeedOfSound = 340.3, KgPerM2 = 703.07;
	const double speed = Length(velocity);
	const double cd = DragCoefficient(round.Drag, speed / SpeedOfSound);
	const double drag = AirDensity * speed * cd * Pi / (8.0 * round.BallisticCoefficient * KgPerM2);
	return velocity * -drag + Vec3{0, 0, -9.80665};
}

/** Midpoint integration step. */
inline void StepBullet(const Cartridge& round, BulletState& b, double dt)
{
	const Vec3 midVelocity = b.Velocity + BulletAcceleration(round, b.Velocity) * (dt * 0.5);
	b.Position += midVelocity * dt;
	b.Velocity += BulletAcceleration(round, midVelocity) * dt;
}

/** Upward angle of the bore, relative to the sight line, that puts the bullet on the crosshair at range. */
inline double ZeroAngleRad(const Cartridge& round, double sightHeightM, double rangeM)
{
	double angle = 0.0;
	for (int pass = 0; pass < 4; ++pass)
	{
		BulletState b{{0, 0, -sightHeightM}, {round.MuzzleVelocity * std::cos(angle), 0, round.MuzzleVelocity * std::sin(angle)}};
		Vec3 last = b.Position;
		while (b.Position.x < rangeM && Length(b.Velocity) > 30.0)
		{
			last = b.Position;
			StepBullet(round, b, 0.001);
		}
		const double t = (rangeM - last.x) / std::max(b.Position.x - last.x, 1e-6);
		angle -= Lerp(last.z, b.Position.z, t) / rangeM;
	}
	return angle;
}

enum class Surface : uint8_t { Concrete, DarkConcrete, Drywall, Glass, Steel, Asphalt, Wood, Rubble, Light, Fabric, White, WarmLight, Ember,
	TileFloor, Carpet, WarmCarpet, Count }; // the last three only lie on floors

/** Energy the material absorbs per swept volume, in pascals. */
inline double PenetrationResistance(Surface s)
{
	switch (s)
	{
	case Surface::Drywall: return 15e6;
	case Surface::Glass:
	case Surface::Light:
	case Surface::WarmLight:
	case Surface::White: return 100e6; // glazed fittings, crockery and thin appliance shells
	case Surface::Carpet:
	case Surface::WarmCarpet:
	case Surface::Fabric: return 8e6;
	case Surface::Wood: return 55e6;
	case Surface::Steel: return 6e9;
	default: return 700e6;
	}
}

/** Returns the exit speed, or 0 when the material stops the bullet. */
inline double SpeedAfterPenetration(const Cartridge& round, double speed, Surface s, double thicknessM)
{
	const double area = Pi * 0.25 * round.DiameterM * round.DiameterM;
	const double energy = 0.5 * round.MassKg * speed * speed - PenetrationResistance(s) * area * thicknessM;
	const double exitSpeed = energy > 0.0 ? std::sqrt(2.0 * energy / round.MassKg) : 0.0;
	return exitSpeed > 50.0 ? exitSpeed : 0.0;
}

/** Hard surfaces struck at a shallow angle deflect the bullet. */
inline bool Ricochets(Surface s, const Vec3& direction, const Vec3& normal)
{
	const bool hard = s != Surface::Drywall && s != Surface::Wood && s != Surface::Glass && s != Surface::Light
		&& s != Surface::Fabric && s != Surface::White && s != Surface::WarmLight && s != Surface::Ember
		&& s != Surface::Carpet && s != Surface::WarmCarpet;
	return hard && std::fabs(Dot(direction, normal)) < 0.21; // about 12 degrees
}
}
