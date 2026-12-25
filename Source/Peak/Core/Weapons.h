// Real weapons described by their real figures. Recoil is derived from momentum, not tuned per gun.
// Parts are centimetres, x forward along the bore, y right, z up, origin at the bore over the trigger.
#pragma once

#include <vector>

#include "Ballistics.h"

namespace PeakCore
{
enum class FireMode { Semi, Auto, Pump };
enum class WeaponId { M4A1, AKM, MP5A3, Glock17, M870, Count };

/** The character makes this many components, enough for any gun. */
inline constexpr int MaxWeaponParts = 42;

enum class PartShape { Box, Cylinder }; // a cylinder's axis is x, its width and height are the diameters

struct WeaponPart
{
	Vec3 Center;
	Vec3 Size;
	double PitchDeg; // positive lifts the front end
	int Finish;      // 0 black metal, 1 grey metal, 2 wood, 3 polymer, 4 white sight paint
	PartShape Shape = PartShape::Box;
	double YawDeg = 0.0;
	double RollDeg = 0.0; // the engine's order: roll first, then pitch, then yaw
};

struct WeaponSpec
{
	const char* Name;
	Cartridge Round;
	FireMode Mode;
	double RoundsPerMinute;
	int MagazineSize;
	double LoadedMassKg;
	double ReloadSeconds;     // for a pump gun, per shell
	double SightHeightCm;
	double MuzzleForwardCm;   // from the grip
	double ZeroRangeM;
	double DispersionMoa;     // mechanical accuracy, full extreme spread
	double RiseDegPerRecoil;  // degrees of muzzle rise per m/s of recoil velocity, set by the grip and stock
	double AdsSeconds;
	std::vector<WeaponPart> Parts;

	/** Free recoil velocity of the gun in m/s. */
	double RecoilVelocity() const
	{
		constexpr double GasVelocity = 1300.0;
		return (Round.MassKg * Round.Projectiles * Round.MuzzleVelocity + Round.PowderKg * GasVelocity) / LoadedMassKg;
	}
	double MuzzleRiseDeg() const { return RecoilVelocity() * RiseDegPerRecoil; }
};

/**
 * The guns, built from boxes and cylinders at their real measurements. Overall length, barrel length and the
 * distance between the sights are the makers' figures. Rear apertures and notches are wider than the real ones,
 * because the game's eye sits further behind them than a shooter's.
 */
namespace WeaponShapes
{
using Parts = std::vector<WeaponPart>;
enum Finish { Black, Grey, Wood, Polymer, Paint };

/** A box or cylinder given by where it starts and ends, as read off a side view. */
inline WeaponPart Box(double x0, double x1, double z0, double z1, double width, int finish, double y = 0.0)
{
	return {{(x0 + x1) / 2, y, (z0 + z1) / 2}, {x1 - x0, width, z1 - z0}, 0, finish};
}
inline WeaponPart Rod(double x0, double x1, double z, double diameter, int finish, double y = 0.0)
{
	return {{(x0 + x1) / 2, y, z}, {x1 - x0, diameter, diameter}, 0, finish, PartShape::Cylinder};
}
/** A cylinder that is not round: handguards. */
inline WeaponPart Oval(double x0, double x1, double z0, double z1, double width, int finish)
{
	return {{(x0 + x1) / 2, 0, (z0 + z1) / 2}, {x1 - x0, width, z1 - z0}, 0, finish, PartShape::Cylinder};
}
/** A cylinder across the gun: pins, knobs, handles. */
inline WeaponPart Pin(double x, double z, double y0, double y1, double diameter, int finish)
{
	return {{x, (y0 + y1) / 2, z}, {y1 - y0, diameter, diameter}, 0, finish, PartShape::Cylinder, 90};
}
/** A bar between two points of the side view. */
inline WeaponPart Bar(double x0, double z0, double x1, double z1, double thickness, double width, int finish, double y = 0.0)
{
	const double dx = x1 - x0, dz = z1 - z0;
	return {{(x0 + x1) / 2, y, (z0 + z1) / 2}, {std::sqrt(dx * dx + dz * dz), width, thickness}, std::atan2(dz, dx) * RadToDeg, finish};
}
/** A ring to look through, made of eight straight pieces. */
inline void AddRing(Parts& out, double x, double z, double innerRadius, double wall, double depth, int finish)
{
	const double middle = innerRadius + wall / 2;
	for (int i = 0; i < 8; ++i)
	{
		const double angle = i * Pi / 4;
		// The pieces overlap at the outer corners, so the ring has no gaps.
		out.push_back({{x, middle * std::sin(angle), z + middle * std::cos(angle)}, {depth, 2 * (innerRadius + wall) * std::tan(Pi / 8), wall},
			0, finish, PartShape::Box, 0, i * 45.0});
	}
}
/** A magazine that bends forward: straight pieces, each turned further than the one above. */
inline void AddMagazine(Parts& out, double x, double z, double length, double depth, double width, double firstDeg, double stepDeg, int pieces, int finish)
{
	for (int i = 0; i < pieces; ++i)
	{
		const double angle = (firstDeg + stepDeg * i) * DegToRad;
		const double nextX = x + length * std::sin(angle), nextZ = z - length * std::cos(angle);
		const double lap = .5 * depth * std::tan(stepDeg * DegToRad / 2); // closes the wedge at the back of each bend
		const double lapX = lap * std::sin(angle), lapZ = -lap * std::cos(angle);
		out.push_back(Bar(x - lapX, z - lapZ, nextX + lapX, nextZ + lapZ, depth, width, finish));
		x = nextX;
		z = nextZ;
	}
}

inline Parts M4A1()
{
	Parts out = {
		Box(-9, 10.5, -1.4, 1.2, 3.1, Black), Oval(-9, 10.5, -1, 2.5, 3.1, Black),         // upper receiver
		Box(-9, 10.5, 2.2, 2.8, 1.6, Black),                                               // rail
		Box(1, 2.8, 2.8, 3.1, 2.1, Black), Box(4.6, 6.4, 2.8, 3.1, 2.1, Black), Box(8.2, 10, 2.8, 3.1, 2.1, Black),
		Box(-9, 3.6, -4.3, -1.4, 2.5, Black), Box(3.2, 10.2, -7.2, -1.4, 2.9, Black),       // lower receiver, magazine well
		Rod(10.5, 12.3, 0, 4.7, Black), Oval(12.3, 28.4, -2.9, 2.8, 5.2, Polymer),          // delta ring, handguard
		Oval(16.6, 18, -3.05, 2.95, 5.5, Polymer), Oval(22.4, 23.8, -3.05, 2.95, 5.5, Polymer),
		Rod(28.4, 46.2, 0, 1.7, Black), Rod(46.2, 50.5, 0, 2.2, Black),                    // barrel, flash hider
		Box(29.6, 33.4, -1.3, 1.5, 1.8, Black), Bar(29.4, 1.2, 31, 5.4, .7, 1.1, Black), Bar(33, 1.2, 31.2, 5.4, .7, 1.1, Black),
		Box(30.4, 31.6, 4.8, 7, .3, Black, .75), Box(30.4, 31.6, 4.8, 7, .3, Black, -.75), Box(30.9, 31.1, 4.8, 6.6, .22, Grey), Rod(30.78, 30.9, 6.44, .24, Paint),
		Box(-7.6, -4, 2.8, 4, 2.2, Black), Box(-6.1, -5.5, 4, 6, .9, Black),               // rear sight
		Rod(-27.5, -9, .1, 2.9, Black),                                                    // buffer tube
		Oval(-33.3, -16, -2, 2.1, 3.7, Polymer), Bar(-32.4, -7.4, -17.6, -1.6, 3.2, 2.6, Polymer), Box(-33.3, -31.7, -10.6, 1.6, 3.6, Polymer),
		Bar(-4.4, -4, -7.8, -13, 3.5, 2.7, Polymer), Bar(-.3, -4.2, .3, -6.5, .5, .7, Grey), Box(-3.8, 3.6, -7.2, -6.85, 1.1, Black),
		Box(1.6, 7.8, -.7, 1.1, .2, Grey, 1.55)};                                          // ejection port
	AddRing(out, -5.8, 6.6, .7, .16, .5, Black);
	AddMagazine(out, 6.6, -6.6, 6, 6.2, 2.3, 3, 10, 2, Grey);
	return out;
}

inline Parts AKM()
{
	Parts out = {
		Box(-10, 15.5, -4.2, 1.2, 3.2, Black), Oval(-9.6, 12.4, -1, 3.1, 3.3, Black),      // receiver, top cover
		Oval(-6.4, -5.7, -1, 3.3, 3.5, Black), Oval(-1.6, -.9, -1, 3.3, 3.5, Black),       // its ribs
		Box(12.2, 17.4, -3.2, 3.7, 2.7, Black), Bar(17, 3.7, 12.7, 5.1, .35, 1.5, Black),   // sight block, sight leaf
		Box(12.5, 13, 4.8, 6, .6, Black, .55), Box(12.5, 13, 4.8, 6, .6, Black, -.55),
		Oval(16.4, 33, -3.2, 1, 4.3, Wood), Oval(20, 28, -3.4, 1, 4.9, Wood),              // handguard and its swell
		Oval(17.4, 31.5, .9, 3.8, 3.4, Wood), Rod(31.5, 36, 2.4, 1.8, Black),              // upper handguard, gas tube
		Box(33, 34.4, -2.9, 1, 3, Black), Bar(35.4, 2.6, 39.6, .4, 2.3, 1.7, Black),       // handguard cap, gas block
		Rod(33, 54.5, 0, 1.55, Black), Rod(34, 53.5, -1.4, .5, Grey),                      // barrel, cleaning rod
		Rod(54.2, 57, 0, 2.2, Black),                                                      // muzzle brake
		Box(48.8, 52.6, -1.7, 1.2, 1.7, Black), Bar(50, 1, 50.5, 4.8, 1.9, 1.2, Black),    // front sight
		Box(49.9, 51.1, 4.2, 7, .3, Black, .8), Box(49.9, 51.1, 4.2, 7, .3, Black, -.8), Box(50.4, 50.6, 4.6, 6, .24, Grey), Rod(50.28, 50.4, 5.84, .3, Paint),
		Bar(-9.6, -1.9, -30.5, -4.2, 3.9, 3.3, Wood), Bar(-10.5, -2.9, -30.5, -9.3, 3.9, 3.3, Wood), Box(-30.6, -20, -7.8, -4, 3.2, Wood),
		Box(-31, -30.4, -11.6, -2.2, 3.5, Grey),                                           // butt plate
		Bar(-6.2, -4, -9.7, -12.6, 3.3, 2.7, Polymer), Bar(-1.2, -4, -.5, -6.6, .5, .7, Grey),
		Box(-5, 3, -7.4, -7.1, 1.3, Black), Bar(3, -7.3, 3.4, -4, .3, 1.3, Black),
		Box(3.4, 11.8, .7, 2.1, .3, Grey, 1.6), Pin(11, 1.4, 1.6, 4.4, .9, Grey),          // bolt, charging handle
		Bar(-4.4, -1.4, 6.6, -.6, 1.1, .3, Black, 1.7)};                                   // selector
	AddMagazine(out, 7.6, -3.6, 4.1, 6.6, 2.6, 5, 9, 5, Grey);
	return out;
}

inline Parts MP5A3()
{
	Parts out = {
		Box(-14, 14.5, -2, .8, 3.2, Black), Oval(-14, 14.5, -1.8, 2.5, 3.6, Black),        // receiver
		Box(-15, -13.6, -4.4, 2.3, 3.8, Black),                                            // end cap
		Rod(11.5, 28.6, 2.7, 2, Black), Bar(21.8, 2.7, 23.4, 3.3, .8, 2.4, Black, -1.8),   // cocking tube and handle
		Oval(14, 27, -3.4, 1.9, 4.9, Polymer),                                             // handguard
		Rod(27, 33, 0, 1.5, Black), Rod(30, 31, 0, 2.1, Black),                            // barrel, lugs
		Box(26.8, 28.8, -1.2, 4, 1.8, Black), Box(27.7, 27.9, 4, 5.5, .22, Grey), Rod(27.58, 27.7, 5.39, .22, Paint), // front sight
		Box(-8.6, -3.8, 2, 3.4, 2.4, Black), Box(-7.4, -5, 3.4, 4.9, 1.5, Black),          // rear sight
		Box(-12, 3.6, -4.9, -1.8, 3.4, Polymer), Box(3.4, 9.6, -4.4, -1.8, 2.8, Black),    // trigger group, magazine well
		Bar(-6, -4.4, -9, -12.6, 3.6, 3, Polymer), Bar(-1, -4.6, -.3, -7, .5, .8, Grey),
		Box(-4.6, 3.4, -7.9, -7.55, 1.4, Polymer), Bar(3.2, -7.8, 3.6, -4.6, .35, 1.4, Polymer),
		Box(-33.6, -14, .1, 1.5, .6, Grey, 1.75), Box(-33.6, -14, .1, 1.5, .6, Grey, -1.75), Box(-35, -33.4, -9.6, 2.6, 3.8, Polymer),
		Box(3.6, 9, -.2, 1.7, .2, Grey, 1.72)};                                            // ejection port
	AddRing(out, -6.2, 5.5, .7, .16, .6, Black);
	AddRing(out, 27.8, 5.5, 1.1, .22, 1.2, Black);
	AddMagazine(out, 6.6, -4, 5.1, 3.7, 2.2, 3, 8, 3, Grey);
	return out;
}

inline Parts Glock17()
{
	return {
		Box(-4.6, 14, -1.25, .9, 2.55, Black), Box(-4.6, 13.8, .9, 1.35, 2, Black),        // slide
		Box(-4.1, -3.8, -1.2, .8, 2.65, Polymer), Box(-3.4, -3.1, -1.2, .8, 2.65, Polymer),      // grip serrations
		Box(-2.7, -2.4, -1.2, .8, 2.65, Polymer), Box(-2, -1.7, -1.2, .8, 2.65, Polymer),
		Box(3, 6.4, .3, 1.4, 1.7, Grey, .5),                                               // chamber in the ejection port
		Rod(13.2, 14.05, 0, 1.4, Grey), Rod(13.2, 14.05, -1.6, .8, Grey),                  // barrel, recoil spring guide
		Box(-4.6, 13.4, -2.7, -1.25, 2.5, Polymer), Box(-6.4, -4, -2.4, -1.4, 2, Polymer), // frame, beavertail
		Box(-3.4, 8.2, -3.1, -2.6, 2.6, Polymer),
		Bar(-.6, -2.4, -3.6, -11.2, 4.9, 2.9, Polymer), Bar(-1.2, -4.2, -3.2, -9.9, 4, 3.05, Polymer),
		Bar(-3.42, -10.9, -3.75, -11.75, 5.2, 3.1, Black),                                 // magazine floor plate
		Box(-.4, 7.4, -6.1, -5.7, 1.2, Polymer), Bar(7.2, -5.9, 8.2, -5, .45, 1.2, Polymer), Bar(8.05, -5.2, 8.05, -2.6, .45, 1.2, Polymer), // trigger guard
		Bar(4, -3.2, 4.5, -5.2, .5, .7, Black), Bar(4.5, -5, 4.2, -5.6, .4, .7, Black),
		Pin(4.6, -2.2, -1.32, 1.32, .4, Grey), Pin(-2.8, -2.2, -1.32, 1.32, .35, Grey), Box(1.6, 5, -1.7, -1.3, .3, Black, -1.3),
		Box(12.6, 13.2, 1.3, 1.9, .38, Black), Rod(12.52, 12.62, 1.66, .24, Paint),        // front sight and its dot
		Box(-4, -3.2, 1.3, 1.45, 2, Black), Box(-4, -3.2, 1.3, 1.9, .7, Black, .62), Box(-4, -3.2, 1.3, 1.9, .7, Black, -.62),
		Box(-4.05, -3.95, 1.48, 1.86, .09, Paint, .35), Box(-4.05, -3.95, 1.48, 1.86, .09, Paint, -.35), Box(-4.05, -3.95, 1.36, 1.45, .79, Paint)};
}

inline Parts M870()
{
	return {
		Box(-5, 16, -3.9, .9, 3.2, Black), Oval(-5, 16, -1, 2.1, 3.2, Black),              // receiver
		Rod(16, 61, 0, 2.1, Black), Rod(16, 53.5, -2.75, 2.4, Black), Rod(53.5, 55.5, -2.75, 2.7, Grey), // barrel, magazine tube, its cap
		Box(43.6, 45.4, -3.9, .5, 1.5, Black),                                             // clamp
		Oval(22, 40, -5, -.7, 4.7, Wood), Oval(24, 25, -5.15, -.6, 4.95, Wood), Oval(27, 28, -5.15, -.6, 4.95, Wood), // pump
		Oval(30, 31, -5.15, -.6, 4.95, Wood), Oval(33, 34, -5.15, -.6, 4.95, Wood), Oval(36, 37, -5.15, -.6, 4.95, Wood),
		Box(14, 23, -3.1, -2.1, .3, Grey, 1.45), Box(14, 23, -3.1, -2.1, .3, Grey, -1.45), // action bars
		Box(4.4, 11.6, -.5, 1.5, .2, Grey, 1.56),                                          // ejection port
		Box(-5, 4.6, -4.7, -3.8, 2, Black), Box(-3.6, 2.6, -7.3, -6.9, 1.2, Black),        // trigger group
		Bar(2.4, -7.2, 4, -4.5, .4, 1.2, Black), Bar(-3.4, -7.2, -4.4, -4.5, .4, 1.2, Black), Bar(-1.2, -4.5, -.5, -6.6, .5, .7, Grey),
		Bar(-4.6, -1.7, -14, -4.5, 3.6, 3.2, Wood), Bar(-5.4, -3, -14, -6.6, 3.4, 3.1, Wood), // wrist and grip
		Bar(-12.4, -4.4, -35.4, -5, 3.5, 3.5, Wood), Bar(-11, -5.6, -35.4, -10.2, 3.8, 3.5, Wood), Box(-35.4, -24, -9, -5, 3.4, Wood),
		Box(-36.5, -35.3, -12.3, -3.1, 3.7, Polymer),                                      // recoil pad
		Box(20.6, 23.4, .8, 2.3, 1.2, Black), Box(21.8, 22.3, 2, 3, .65, Black, .58), Box(21.8, 22.3, 2, 3, .65, Black, -.58), // rear sight
		Bar(53.6, .9, 58.4, 1.8, .9, 1, Black), Box(57.4, 58.4, 1.6, 3, .26, Black), Rod(57.3, 57.42, 2.72, .24, Paint)};
}
}

inline const WeaponSpec& GetWeapon(WeaponId id)
{
	static const WeaponSpec Specs[] = {
		{"M4A1", {"5.56x45 M855A1", .00402, .00570, 890, .00170, .151, DragModel::G7, 1, 38, 1.1, 580},
			FireMode::Auto, 800, 30, 3.52, 2.3, 6.6, 50.5, 50, 2.0, .24, .24, WeaponShapes::M4A1()},
		{"AKM", {"7.62x39 57-N-231", .00790, .00792, 715, .00160, .304, DragModel::G1, 1, 70, 1.0, 0},
			FireMode::Auto, 600, 30, 3.93, 2.7, 6.0, 57.0, 50, 4.0, .27, .27, WeaponShapes::AKM()},
		{"MP5A3", {"9x19 124gr FMJ", .00804, .00901, 400, .00040, .150, DragModel::G1, 1, 62, .9, 0},
			FireMode::Auto, 800, 30, 3.10, 2.4, 5.5, 33.0, 25, 4.0, .22, .20, WeaponShapes::MP5A3()},
		{"Glock 17", {"9x19 124gr FMJ", .00804, .00901, 360, .00040, .150, DragModel::G1, 1, 58, .9, 0},
			FireMode::Semi, 450, 17, .91, 1.7, 1.9, 14.0, 25, 5.0, .42, .14, WeaponShapes::Glock17()},
		{"Remington 870", {"12 ga 00 buck", .00349, .00838, 400, .00200, .047, DragModel::G1, 9, 48, .85, 0},
			FireMode::Pump, 75, 6, 3.60, .62, 3.0, 61.0, 25, 110.0, .34, .28, WeaponShapes::M870()}};
	return Specs[static_cast<int>(id)];
}

/** Trigger, chamber and magazine. Reports how many cartridges go off during a tick. */
/** The share of a reload after which the new magazine sits and its rounds count. Before a shell is in, nothing counts. */
inline double SeatShare(WeaponId id, bool empty)
{
	switch (id)
	{
	case WeaponId::M4A1: return empty ? .60 : .73;
	case WeaponId::AKM: return empty ? .63 : .73;
	case WeaponId::MP5A3: return .73;
	case WeaponId::Glock17: return empty ? .69 : .74;
	default: return 1.0;
	}
}

class WeaponAction
{
public:
	void Equip(WeaponId id)
	{
		Id = id;
		Rounds = GetWeapon(id).MagazineSize + 1;
		Cooldown = ReloadLeft = BoltLeft = 0.0;
	}
	WeaponId Current() const { return Id; }
	const WeaponSpec& Spec() const { return GetWeapon(Id); }
	int Ammo() const { return Rounds; }
	/** Full again without a reload, for trying things out. */
	void TopUp() { Rounds = std::max(Rounds, Spec().MagazineSize); }
	bool Reloading() const { return ReloadLeft > 0.0; }

	void StartReload()
	{
		if (BoltLeft > 0.0)
		{
			ReloadLeft = BoltLeft; // the magazine sits, the bolt is still to be worked
			BoltLeft = 0.0;
		}
		else if (!Reloading() && Rounds < Spec().MagazineSize + (Rounds > 0 ? 1 : 0))
		{
			ReloadLeft = Spec().ReloadSeconds;
			WasEmpty = Rounds == 0;
			Seated = false;
		}
	}

	/** Breaks a reload off, to run, to fight or to change guns. A magazine that sits already stays in. */
	void CancelReload()
	{
		if (!Reloading())
		{
			return; // a bolt still to be worked stays so
		}
		BoltLeft = Seated && WasEmpty ? ReloadLeft : 0.0;
		ReloadLeft = 0.0;
	}
	/** The chamber was empty when this reload began, so it ends with the bolt. */
	bool Chambering() const { return Reloading() && WasEmpty; }
	/** How far the reload is, from 0 to 1. One that goes on after a break begins behind the seat. */
	double ReloadShare() const { return Reloading() ? 1.0 - ReloadLeft / Spec().ReloadSeconds : 0.0; }

	/** Handling below 1 slows reloading: a wounded arm works the gun badly. */
	int Update(double dt, bool triggerDown, double handling)
	{
		const WeaponSpec& spec = Spec();
		const bool pulled = triggerDown && !TriggerWasDown;
		TriggerWasDown = triggerDown;
		Cooldown -= dt;
		if (BoltLeft > 0.0 && pulled)
		{
			StartReload(); // nothing is in the chamber yet
		}
		if (Reloading())
		{
			if (spec.Mode == FireMode::Pump && pulled && Rounds > 0)
			{
				ReloadLeft = 0.0; // stop feeding shells and shoot
			}
			else if (Seated && !WasEmpty && pulled)
			{
				ReloadLeft = 0.0; // loaded and a round in the chamber: only the hand is still on its way
			}
			else
			{
				ReloadLeft -= dt * handling;
				if (!Seated && spec.Mode != FireMode::Pump && ReloadLeft <= spec.ReloadSeconds * (1.0 - SeatShare(Id, WasEmpty)))
				{
					Seated = true;
					Rounds = spec.MagazineSize + (WasEmpty ? 0 : 1);
				}
				if (ReloadLeft <= 0.0)
				{
					FinishReload(spec);
				}
				Cooldown = std::max(Cooldown, 0.0);
				return 0;
			}
		}
		int shots = 0;
		const bool wantsFire = BoltLeft <= 0.0 && (spec.Mode == FireMode::Auto ? triggerDown : pulled);
		if (wantsFire)
		{
			const double interval = 60.0 / spec.RoundsPerMinute;
			// The leftover cooldown carries over, so the rate of fire does not depend on the frame rate.
			while (Cooldown <= 0.0 && Rounds > 0)
			{
				++shots;
				--Rounds;
				Cooldown = std::max(Cooldown, -dt) + interval;
				if (spec.Mode != FireMode::Auto)
				{
					break;
				}
			}
		}
		if (!triggerDown)
		{
			Cooldown = std::max(Cooldown, 0.0);
		}
		return shots;
	}

private:
	void FinishReload(const WeaponSpec& spec)
	{
		ReloadLeft = 0.0;
		if (spec.Mode == FireMode::Pump)
		{
			++Rounds;
			StartReload();
		}
	}

	WeaponId Id = WeaponId::M4A1;
	int Rounds = 31;
	double Cooldown = 0.0;
	double ReloadLeft = 0.0;
	double BoltLeft = 0.0; // of an empty reload that was broken off after the magazine
	bool WasEmpty = false; // when the reload began
	bool Seated = false;
	bool TriggerWasDown = false;
};
}
