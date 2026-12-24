// Torso lean: everything above the waist swings around the lumbar spine, the legs stay planted.
// Body frame: origin between the feet, x forward, y right, z up, centimetres.
#pragma once

#include "PeakMath.h"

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
	static constexpr double FullLeanDeg = 32.0;
	static constexpr double FullHipShift = 9.0;

	double AngleDeg = 0.0; // positive leans right
	Stance Posture;
	double SideShift = 0.0; // the hips giving way to a corner, see Peek.h

	double HipShift() const { return FullHipShift * AngleDeg / FullLeanDeg + SideShift; }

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

/**
 * Follows the requested lean one to one, up to the speed a body can manage. There is no easing, so in
 * normal use lean has the same zero-lag response as yaw and pitch.
 */
struct LeanMotion
{
	double AngleDeg = 0.0;

	void Update(double targetDeg, double minDeg, double maxDeg, double degPerSec, double dt)
	{
		AngleDeg = MoveTowards(AngleDeg, Clamp(targetDeg, minDeg, maxDeg), degPerSec * dt);
	}
};
}
