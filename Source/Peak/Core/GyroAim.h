// Three-axis gyro aiming: yaw and pitch steer the camera, roll drives a continuous torso lean.
//
// Controller frame (right handed, the order DualSense and DualShock 4 report in):
//   x = right, y = up out of the face buttons, z = towards the player.
// Angular velocity follows the right hand rule, in degrees per second. Acceleration is in g and
// reads +1 on y when the controller lies flat and still.
//
// The rotation is split into the three axes the player thinks in: heading about gravity, elevation
// about the horizon, and twist about the direction the controller points. The split is exact, so
// a pure twist leans without dragging the crosshair, and turning or tilting never leans.
#pragma once

#include "PeakMath.h"
#include "Tuning.h"

namespace PeakCore
{
namespace GyroTuning
{
inline Tuned Level{"Lean", "Level is at", 0.0, -20.0, 20.0, .5, "\xC2\xB0", "The controller's tilt that means standing upright, for hands that hold it a little crooked."};
}

struct MotionSample
{
	Vec3 GyroDegPerSec;
	Vec3 AccelG{0, 1, 0};
	double DeltaSeconds = 0.0;
};

enum class LeanMode
{
	/** Lean is the controller's real tilt against the ground. Level always means upright, whatever happened before. The clutch holds the lean and lets it glide back to that. */
	Tilt,
	/** Lean accumulates exactly like yaw and pitch: the clutch takes the hands out of it, and it stays where it was left. */
	Rate
};

struct GyroSettings
{
	double YawSensitivity = 3.0;   // in-game degrees per real degree
	double PitchSensitivity = 2.5;
	double LeanSensitivity = 1.25; // body lean degrees per degree of controller roll
	bool InvertPitch = false;
	bool InvertLean = false;
	LeanMode Mode = LeanMode::Tilt;
	double MaxLeanDeg = 32.0;
	double LeanDeadzoneDeg = 1.5;
	double LevelDeg = 0.0;         // the tilt that counts as level, for hands that always hold it a little crooked
	/** Below this speed motion is scaled down to hide hand tremor. No latency is added. */
	double TighteningDegPerSec = 1.2;
	/** Below this speed motion is averaged over SmoothingSeconds. Faster motion is passed through raw. */
	double SmoothingDegPerSec = 2.5;
	double SmoothingSeconds = 0.06;
};

struct GyroOutput
{
	double YawDeltaDeg = 0.0;   // positive turns right
	double PitchDeltaDeg = 0.0; // positive looks up
	double LeanTargetDeg = 0.0; // positive leans right
};

class GyroAim
{
public:
	GyroSettings Settings;

	/** Makes the way it points now the one for straight ahead. Upright is only set anew where roll accumulates: the ground needs no setting. */
	void Recenter()
	{
		PendingRecenter = true;
	}

	/** Feeds one sensor report. Engaged is false while the player holds the clutch to reposition their hands. */
	GyroOutput Update(const MotionSample& sample, bool engaged) { return Update(sample, engaged, engaged); }
	/** The same for a clutch that leaves the lean to the hand, or the view. */
	GyroOutput Update(const MotionSample& sample, bool engaged, bool leans)
	{
		GyroOutput out;
		const double dt = Clamp(sample.DeltaSeconds, 0.0, 0.1);
		TrackBias(sample, dt);
		const Vec3 omega = sample.GyroDegPerSec - Bias;
		TrackGravity(omega, sample.AccelG, dt);

		if (PendingRecenter)
		{
			// The direction "forward" is the horizontal one, however steeply the controller is held.
			GripPitch = std::atan2(-Up.z, Up.y);
			TiltDeg = RollDeg();
			LeanDeg = Settings.Mode == LeanMode::Rate ? 0.0 : LeanDeg;
			PendingRecenter = false;
		}

		const Vec3 forward = GripForward();
		const Vec3 right{1, 0, 0};
		const double sinElevation = Dot(forward, Up);
		// Solves omega = heading * Up + elevation * horizon + twist * forward.
		const double denom = std::max(1.0 - sinElevation * sinElevation, 0.12);
		const double aboutUp = Dot(omega, Up), aboutForward = Dot(omega, forward);
		const Vec3 horizon = Normalized(Cross(forward, Up), right);
		double yawRate = -(aboutUp - sinElevation * aboutForward) / denom;
		double pitchRate = Dot(omega, horizon);
		const double twistRate = (aboutForward - sinElevation * aboutUp) / denom;

		Steady(yawRate, pitchRate, dt);

		const double invertLean = Settings.InvertLean ? -1.0 : 1.0;
		const double leanGain = std::max(Settings.LeanSensitivity, 0.01) * invertLean;
		TrackTilt(twistRate, dt);
		const double real = Clamp(ApplyDeadzone(std::remainder(TiltDeg - Settings.LevelDeg, 360.0)) * leanGain, -Settings.MaxLeanDeg, Settings.MaxLeanDeg);
		if (engaged)
		{
			out.YawDeltaDeg = yawRate * dt * Settings.YawSensitivity;
			out.PitchDeltaDeg = pitchRate * dt * Settings.PitchSensitivity * (Settings.InvertPitch ? -1.0 : 1.0);
		}
		if (leans)
		{
			if (Settings.Mode == LeanMode::Tilt)
			{
				// What the clutch left over goes within a quarter of a second, and after that the tilt counts alone.
				HeldOver = WasEngaged ? HeldOver : LeanDeg - real;
				HeldOver -= Clamp(HeldOver * (1.0 - std::exp(-14.0 * dt)), -160.0 * dt, 160.0 * dt);
				HeldOver = std::fabs(HeldOver) < .05 ? 0.0 : HeldOver;
				LeanDeg = real + HeldOver;
			}
			else
			{
				LeanDeg += twistRate * dt * leanGain;
			}
			LeanDeg = Clamp(LeanDeg, -Settings.MaxLeanDeg, Settings.MaxLeanDeg);
		}
		WasEngaged = leans;
		out.LeanTargetDeg = LeanDeg;
		return out;
	}

	const Vec3& GravityUp() const { return Up; }
	const Vec3& GyroBias() const { return Bias; }

	/** Controller roll about its pointing direction in degrees, positive clockwise. */
	double RollDeg() const
	{
		const Vec3 gripUp{0, std::cos(GripPitch), -std::sin(GripPitch)};
		return std::atan2(-Up.x, Dot(gripUp, Up)) * RadToDeg;
	}

private:
	Vec3 GripForward() const
	{
		return {0, -std::sin(GripPitch), -std::cos(GripPitch)};
	}

	double ApplyDeadzone(double tilt) const
	{
		const double dz = Settings.LeanDeadzoneDeg;
		return std::copysign(std::max(std::fabs(tilt) - dz, 0.0), tilt);
	}

	/** Gravity says how far it is rolled, except while it points almost straight up or down. There only the gyro knows. */
	void TrackTilt(double twistRate, double dt)
	{
		const Vec3 gripUp{0, std::cos(GripPitch), -std::sin(GripPitch)};
		const double known = Ramp(std::hypot(Up.x, Dot(gripUp, Up)), .2, .5);
		TiltDeg += twistRate * dt;
		TiltDeg += std::remainder(RollDeg() - TiltDeg, 360.0) * (known >= 1.0 ? 1.0 : 1.0 - std::exp(-20.0 * known * dt));
	}

	/** Learns the sensor's resting offset, but only while the controller is provably lying still. */
	void TrackBias(const MotionSample& s, double dt)
	{
		const Vec3& g = s.GyroDegPerSec;
		if (StillTime <= 0.0)
		{
			GyroMin = GyroMax = g;
			AccelMin = AccelMax = s.AccelG;
			GyroSum = {};
			StillSamples = 0;
		}
		GyroMin = {std::min(GyroMin.x, g.x), std::min(GyroMin.y, g.y), std::min(GyroMin.z, g.z)};
		GyroMax = {std::max(GyroMax.x, g.x), std::max(GyroMax.y, g.y), std::max(GyroMax.z, g.z)};
		const Vec3& a = s.AccelG;
		AccelMin = {std::min(AccelMin.x, a.x), std::min(AccelMin.y, a.y), std::min(AccelMin.z, a.z)};
		AccelMax = {std::max(AccelMax.x, a.x), std::max(AccelMax.y, a.y), std::max(AccelMax.z, a.z)};
		GyroSum += g;
		++StillSamples;
		StillTime += dt;
		if (Length(GyroMax - GyroMin) > 0.8 || Length(AccelMax - AccelMin) > 0.03 || Length(g) > 8.0)
		{
			StillTime = 0.0;
			return;
		}
		if (StillTime >= 1.0)
		{
			Bias = GyroSum * (1.0 / StillSamples);
			StillTime = 0.0;
		}
	}

	void TrackGravity(const Vec3& omega, const Vec3& accel, double dt)
	{
		const double accelLength = Length(accel);
		if (!HasGravity)
		{
			if (accelLength > 0.5)
			{
				Up = accel * (1.0 / accelLength);
				HasGravity = true;
			}
			return;
		}
		// A direction fixed in the world turns the opposite way in the controller's frame.
		const double speed = Length(omega);
		if (speed > 1e-6)
		{
			Up = RotateAround(Up, omega * (1.0 / speed), -speed * DegToRad * dt);
		}
		// Trust the accelerometer only when it measures gravity rather than hand movement.
		const double trust = 1.0 - Ramp(std::fabs(accelLength - 1.0), 0.02, 0.2);
		if (trust > 0.0)
		{
			const double rate = Lerp(2.0, 0.4, Ramp(speed, 5.0, 90.0)) * trust;
			Up += (accel * (1.0 / accelLength) - Up) * (1.0 - std::exp(-rate * dt));
		}
		Up = Normalized(Up, {0, 1, 0});
	}

	/** Steadies slow aim and leaves fast aim untouched, so there is no lag on a flick. */
	void Steady(double& yawRate, double& pitchRate, double dt)
	{
		const double speed = std::hypot(yawRate, pitchRate);
		const double direct = Ramp(speed, Settings.SmoothingDegPerSec * 0.5, Settings.SmoothingDegPerSec);
		const double blend = Settings.SmoothingSeconds > 0.0 ? 1.0 - std::exp(-dt / Settings.SmoothingSeconds) : 1.0;
		SmoothYaw += (yawRate * (1.0 - direct) - SmoothYaw) * blend;
		SmoothPitch += (pitchRate * (1.0 - direct) - SmoothPitch) * blend;
		yawRate = yawRate * direct + SmoothYaw;
		pitchRate = pitchRate * direct + SmoothPitch;
		const double steadied = std::hypot(yawRate, pitchRate);
		if (steadied < Settings.TighteningDegPerSec)
		{
			const double scale = steadied / Settings.TighteningDegPerSec;
			yawRate *= scale;
			pitchRate *= scale;
		}
	}

	Vec3 Up{0, 1, 0};
	Vec3 Bias;
	Vec3 GyroMin, GyroMax, AccelMin, AccelMax, GyroSum;
	double StillTime = 0.0;
	int StillSamples = 0;
	double GripPitch = 0.0;
	double TiltDeg = 0.0, HeldOver = 0.0;
	double LeanDeg = 0.0;
	double SmoothYaw = 0.0, SmoothPitch = 0.0;
	bool HasGravity = false;
	bool PendingRecenter = true;
	bool WasEngaged = true;
};
}
