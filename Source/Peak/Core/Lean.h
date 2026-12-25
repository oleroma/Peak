// Torso lean: everything above the waist swings around the lumbar spine, the legs stay planted.
// Body frame: origin between the feet, x forward, y right, z up, centimetres.
#pragma once

#include "PeakMath.h"
#include "Tuning.h"

namespace PeakCore
{
struct Stance
{
	double Crouch = 0.0; // 0 standing, 1 crouched
	double Down = 0.0;   // 1 sitting on the floor with a shot leg

	double TorsoDrop() const { return Lerp(48.0 * Crouch, 82.0, Down); }
	double PivotHeight() const { return 100.0 - TorsoDrop(); }
	double EyeHeight() const { return 165.0 - TorsoDrop(); }
};

struct LeanPose
{
	static inline Tuned FullLeanDeg{"Lean", "Farthest lean", 32.0, 15.0, 45.0, 1.0, "\xC2\xB0", "How far the body bends, enemies too."};
	static inline Tuned FullHipShift{"Lean", "Hips go along", 9.0, 0.0, 25.0, 1.0, "cm", "Sideways at the farthest lean."};

	double AngleDeg = 0.0; // positive leans right
	Stance Posture;

	double HipShift() const { return FullHipShift * AngleDeg / FullLeanDeg; }

	/** Carries a point of the upright torso to where the lean puts it. */
	Vec3 Torso(const Vec3& upright) const
	{
		const double a = AngleDeg * DegToRad, s = std::sin(a), c = std::cos(a);
		const double pivot = Posture.PivotHeight();
		const double h = upright.z - pivot;
		return {upright.x, HipShift() + upright.y * c + h * s, pivot - upright.y * s + h * c};
	}

	Vec3 Eye(double forward = 8.0) const { return Torso({forward, 0.0, Posture.EyeHeight()}); }
};

struct LeanMotion
{
	static constexpr double Firmness = 80.0; // per second

	double AngleDeg = 0.0;
	double DegPerSec = 0.0;

	/**
	 * Follows the requested lean like a torso with some mass: 2 / Firmness = 25 ms behind the hands, never past the target.
	 * The limits only bound the target, so a wall that comes closer pushes the head back and does not throw it.
	 */
	void Follow(double targetDeg, double minDeg, double maxDeg, double mostDegPerSec, double dt)
	{
		const double goal = Clamp(targetDeg, minDeg, maxDeg);
		const int steps = std::max(static_cast<int>(std::ceil(dt * 480.0 - 1e-6)), 1);
		const double h = dt / steps, fade = std::exp(-Firmness * h);
		for (int n = 0; n < steps; ++n)
		{
			// The exact path of a critically damped spring, and the body's top speed.
			const double away = AngleDeg - goal, push = DegPerSec + Firmness * away;
			const double next = goal + (away + push * h) * fade;
			DegPerSec = Clamp((DegPerSec - Firmness * push * h) * fade, -mostDegPerSec, mostDegPerSec);
			AngleDeg = MoveTowards(AngleDeg, next, mostDegPerSec * h);
		}
	}

	/** One to one, up to the speed a body can manage. For minds that ease their own lean. */
	void Update(double targetDeg, double minDeg, double maxDeg, double degPerSec, double dt)
	{
		AngleDeg = MoveTowards(AngleDeg, Clamp(targetDeg, minDeg, maxDeg), degPerSec * dt);
		DegPerSec = 0.0;
	}
};
}
