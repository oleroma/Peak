// The first moments after a bullet: shock that ruins the aim, and the last spasm of someone who is dying.
// The body itself is in Physiology.h. Rolls are functions that return random numbers from 0 to 1.
#pragma once

#include "PeakMath.h"
#include "Tuning.h"

namespace PeakCore
{
class HitReaction
{
public:
	static inline Tuned WildChance{"Damage", "Fires out of shock", 0.4, 0.0, 1.0, 0.05, "", "Chance that a wounded man pulls the trigger blindly."};
	static inline Tuned ConvulsionChance{"Damage", "Fires while dying", 0.6, 0.0, 1.0, 0.05, "", "Chance of a last burst in a random direction."};
	static constexpr double LargestThrowDeg = 75.0;
	static constexpr double LargestFlinchDeg = 28.0; // of someone who fights on
	static constexpr double SameHitSeconds = 0.1;    // the pellets of one shot count once

	bool Shocked() const { return ShockLeft > 0.0; }
	/** The finger is closed on the trigger, whatever its owner wants. */
	bool FingerClamped() const { return ClampDelay <= 0.0 && ClampLeft > 0.0; }
	/** The same, or about to: whoever dies like that does not drop the gun before. */
	bool Gripping() const { return ClampLeft > 0.0; }
	/** How far the muzzle is thrown off the view, in degrees. */
	double YawDeg() const { return Yaw; }
	double PitchDeg() const { return Pitch; }

	/** A hit that does not kill. Flesh is the tissue destroyed, in cubic cm. */
	template <typename Roll>
	void Shock(double flesh, bool mayFireBlindly, Roll&& roll)
	{
		if (Dying)
		{
			return;
		}
		const bool fresh = SinceHit > SameHitSeconds, wasShocked = Shocked();
		ShockLeft = std::max(ShockLeft, Clamp(0.4 + 0.02 * flesh + 0.4 * roll(), 0.4, 1.2));
		if (!fresh)
		{
			return;
		}
		SinceHit = 0.0;
		const double way = 2.0 * Pi * roll(), size = Lerp(9.0, 20.0, roll());
		Yaw += size * std::cos(way);
		Pitch += 0.7 * size * std::sin(way);
		const double fit = std::min(LargestFlinchDeg / std::max(std::hypot(Yaw, Pitch), 1e-6), 1.0);
		Yaw *= fit;
		Pitch *= fit;
		if (!wasShocked && mayFireBlindly && roll() < WildChance)
		{
			ClampDelay = 0.2 * roll();
			ClampLeft = Lerp(0.1, 0.35, roll());
		}
	}

	/** A hit that kills within seconds. The muscles may have the last word. */
	template <typename Roll>
	void Die(Roll&& roll)
	{
		if (Dying)
		{
			return;
		}
		Dying = true;
		ShockLeft = ClampLeft = ClampDelay = 0.0;
		if (roll() >= ConvulsionChance)
		{
			return;
		}
		// A fall takes about a second. The last shots go off soon after it.
		ClampDelay = Lerp(0.05, 0.3, roll());
		ClampLeft = Lerp(0.3, 1.0, roll());
		const double way = 2.0 * Pi * roll(), speed = Lerp(50.0, 170.0, roll());
		YawRate = speed * std::cos(way);
		PitchRate = 0.6 * speed * std::sin(way);
	}

	/** Shot through the head: nothing moves any more. */
	void Stop()
	{
		Dying = true;
		ShockLeft = ClampLeft = ClampDelay = YawRate = PitchRate = 0.0;
	}

	void Update(double dt)
	{
		SinceHit += dt;
		ShockLeft = std::max(ShockLeft - dt, 0.0);
		if (ClampDelay > 0.0)
		{
			ClampDelay -= dt;
		}
		else
		{
			ClampLeft = std::max(ClampLeft - dt, 0.0);
		}
		if (Dying)
		{
			// The arm jerks to and fro on its way.
			const double jerk = FingerClamped() ? dt : 0.0;
			Spasm += jerk;
			Yaw = Clamp(Yaw + YawRate * dt + 190.0 * std::cos(Spasm * 23.0 + YawRate) * jerk, -LargestThrowDeg, LargestThrowDeg);
			Pitch = Clamp(Pitch + PitchRate * dt + 150.0 * std::cos(Spasm * 31.0 + PitchRate) * jerk, -LargestThrowDeg, LargestThrowDeg);
			return;
		}
		const double keep = std::exp(-dt / (Shocked() ? 0.6 : 0.12));
		Yaw *= keep;
		Pitch *= keep;
	}

private:
	bool Dying = false;
	double ShockLeft = 0.0;
	double SinceHit = 1e9;
	double ClampDelay = 0.0;
	double ClampLeft = 0.0;
	double Yaw = 0.0, Pitch = 0.0;
	double YawRate = 0.0, PitchRate = 0.0;
	double Spasm = 0.0;
};
}
