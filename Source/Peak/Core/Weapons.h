// Real weapons described by their real figures. Recoil is derived from momentum, not tuned per gun.
// Part boxes are centimetres, x forward along the bore, y right, z up, origin at the bore over the grip.
#pragma once

#include <vector>

#include "Ballistics.h"

namespace PeakCore
{
enum class FireMode { Semi, Auto, Pump };
enum class WeaponId { M4A1, AKM, MP5A3, Glock17, M870, Count };

struct WeaponPart
{
	Vec3 Center;
	Vec3 Size;
	double PitchDeg;
	int Finish; // 0 black metal, 1 grey metal, 2 wood, 3 polymer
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

inline const WeaponSpec& GetWeapon(WeaponId id)
{
	static const WeaponSpec Specs[] = {
		{"M4A1", {"5.56x45 M855A1", .00402, .00570, 890, .00170, .151, DragModel::G7, 1, 38, 1.1, 580},
			FireMode::Auto, 800, 30, 3.52, 2.3, 6.6, 50.5, 50, 2.0, .24, .24,
			{{{4, 0, -1.5}, {20, 3.4, 6.5}, 0, 0}, {{28, 0, 0}, {29, 5, 5.2}, 0, 0}, {{46, 0, 0}, {9, 1.7, 1.7}, 0, 1},
			 {{10, 0, 4.0}, {38, 2.1, 1.2}, 0, 0}, {{41, 0, 3.6}, {1.2, 1.4, 5.6}, 0, 0}, {{-1, 1.2, 6.6}, {2, .5, 3.2}, 0, 0},
			 {{-1, -1.2, 6.6}, {2, .5, 3.2}, 0, 0}, {{-14, 0, 0}, {18, 2.9, 2.9}, 0, 0}, {{-22, 0, -2.6}, {14, 3.6, 9.5}, 0, 3},
			 {{-1, 0, -9}, {4, 3, 10}, 18, 3}, {{11, 0, -12}, {6.4, 2.4, 17}, -10, 1}}},
		{"AKM", {"7.62x39 57-N-231", .00790, .00792, 715, .00160, .304, DragModel::G1, 1, 70, 1.0, 0},
			FireMode::Auto, 600, 30, 3.93, 2.7, 6.0, 57.0, 50, 4.0, .27, .27,
			{{{4, 0, -2}, {26, 3.6, 6}, 0, 0}, {{2, 0, 2}, {24, 3.4, 2.6}, 0, 0}, {{28, 0, -1}, {20, 4.4, 4.6}, 0, 2},
			 {{27, 0, 3.4}, {17, 3, 2.4}, 0, 2}, {{47, 0, 0}, {20, 1.6, 1.6}, 0, 1}, {{50, 0, 3.2}, {1.4, 1.2, 6}, 0, 0},
			 {{15, 1.1, 5.2}, {6, .5, 1.8}, 0, 0}, {{15, -1.1, 5.2}, {6, .5, 1.8}, 0, 0}, {{-22, 0, -5}, {27, 3.6, 9}, 9, 2},
			 {{-3, 0, -9}, {4, 3, 10}, 20, 2}, {{11, 0, -10}, {7, 2.6, 11}, -12, 1}, {{15.5, 0, -18.5}, {7, 2.6, 11}, -32, 1}}},
		{"MP5A3", {"9x19 124gr FMJ", .00804, .00901, 400, .00040, .150, DragModel::G1, 1, 62, .9, 0},
			FireMode::Auto, 800, 30, 3.10, 2.4, 5.5, 33.0, 25, 4.0, .22, .20,
			{{{4, 0, 0}, {26, 4, 5.4}, 0, 0}, {{23, 0, -1}, {15, 5, 5.6}, 0, 3}, {{31.5, 0, 0}, {3, 1.5, 1.5}, 0, 1},
			 {{21, 0, 3.6}, {20, 1.8, 1.8}, 0, 0}, {{29, 0, 4.6}, {1.4, 1.4, 4}, 0, 0}, {{-4, 1.3, 5.2}, {2.4, .6, 2.6}, 0, 0},
			 {{-4, -1.3, 5.2}, {2.4, .6, 2.6}, 0, 0}, {{-18, 1.6, 0}, {20, .7, 1.6}, 0, 1}, {{-18, -1.6, 0}, {20, .7, 1.6}, 0, 1},
			 {{-28, 0, -3}, {2.4, 3.6, 11}, 0, 3}, {{-1, 0, -8}, {4, 3, 10}, 15, 3}, {{12, 0, -8}, {3.4, 2.4, 11}, -4, 0}, {{14, 0, -17}, {3.4, 2.4, 9}, -16, 0}}},
		{"Glock 17", {"9x19 124gr FMJ", .00804, .00901, 360, .00040, .150, DragModel::G1, 1, 58, .9, 0},
			FireMode::Semi, 450, 17, .91, 1.7, 1.9, 14.0, 25, 5.0, .42, .14,
			{{{4.5, 0, 0}, {18.6, 2.6, 2.7}, 0, 0}, {{5.5, 0, -2.2}, {16, 2.5, 1.9}, 0, 3}, {{-2.5, 0, -7.5}, {5, 2.8, 10}, 14, 3},
			 {{5, 0, -5.4}, {5, 1, .5}, 0, 3}, {{7.4, 0, -4.2}, {.5, 1, 2.6}, 0, 3}, {{13, 0, 1.6}, {.6, .35, .6}, 0, 1},
			 {{-4, .75, 1.6}, {.8, .7, .6}, 0, 1}, {{-4, -.75, 1.6}, {.8, .7, .6}, 0, 1}}},
		{"Remington 870", {"12 ga 00 buck", .00349, .00838, 400, .00200, .047, DragModel::G1, 9, 48, .85, 0},
			FireMode::Pump, 75, 6, 3.60, .62, 3.0, 61.0, 25, 110.0, .34, .28,
			{{{2, 0, -.5}, {22, 3.4, 6.5}, 0, 0}, {{37, 0, 0}, {48, 2.2, 2.2}, 0, 0}, {{32, 0, -3}, {38, 2.4, 2.4}, 0, 1},
			 {{30, 0, -3}, {17, 4.2, 4.2}, 0, 2}, {{60, 0, 1.8}, {.6, .4, 1.6}, 0, 1}, {{-24, 0, -5.5}, {32, 3.6, 9}, 10, 2},
			 {{0, 0, -4.8}, {6, .9, .6}, 0, 0}}}};
	return Specs[static_cast<int>(id)];
}

/** Trigger, chamber and magazine. Reports how many cartridges go off during a tick. */
class WeaponAction
{
public:
	void Equip(WeaponId id)
	{
		Id = id;
		Rounds = GetWeapon(id).MagazineSize + 1;
		Cooldown = ReloadLeft = 0.0;
	}
	WeaponId Current() const { return Id; }
	const WeaponSpec& Spec() const { return GetWeapon(Id); }
	int Ammo() const { return Rounds; }
	bool Reloading() const { return ReloadLeft > 0.0; }

	void StartReload()
	{
		if (!Reloading() && Rounds < Spec().MagazineSize + (Rounds > 0 ? 1 : 0))
		{
			ReloadLeft = Spec().ReloadSeconds;
		}
	}

	/** Handling below 1 slows reloading: a wounded arm works the gun badly. */
	int Update(double dt, bool triggerDown, double handling)
	{
		const WeaponSpec& spec = Spec();
		const bool pulled = triggerDown && !TriggerWasDown;
		TriggerWasDown = triggerDown;
		Cooldown -= dt;
		if (Reloading())
		{
			if (spec.Mode == FireMode::Pump && pulled && Rounds > 0)
			{
				ReloadLeft = 0.0; // stop feeding shells and shoot
			}
			else
			{
				ReloadLeft -= dt * handling;
				if (ReloadLeft <= 0.0)
				{
					FinishReload(spec);
				}
				Cooldown = std::max(Cooldown, 0.0);
				return 0;
			}
		}
		int shots = 0;
		const bool wantsFire = spec.Mode == FireMode::Auto ? triggerDown : pulled;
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
		else
		{
			Rounds = spec.MagazineSize + (Rounds > 0 ? 1 : 0);
		}
	}

	WeaponId Id = WeaponId::M4A1;
	int Rounds = 31;
	double Cooldown = 0.0;
	double ReloadLeft = 0.0;
	bool TriggerWasDown = false;
};
}
