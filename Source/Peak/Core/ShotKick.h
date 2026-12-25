// What a shot does to the shooter's view. A hard push that is over within 40 ms, then a slower way back that the hands
// can work against. How far it throws follows from the momentum in Weapons.h; where to is each gun's own habit, and
// nearly the same every time, so that it can be learned.
// Degrees, yaw to the right and pitch up.
#pragma once

#include "Weapons.h"
#include "WeaponMotion.h"

namespace PeakCore
{
/** On top of what each gun does. */
namespace KickTuning
{
inline Tuned Climb{"Recoil", "View climbs", 1.0, 0.0, 3.0, 0.05, "x", "How far a shot turns the view, for all guns."};
inline Tuned Aside{"Recoil", "View goes aside", 1.0, 0.0, 3.0, 0.05, "x", "The sideways part of each gun's own habit."};
inline Tuned Throw{"Recoil", "View jumps", 1.0, 0.0, 3.0, 0.05, "x", "The part of the kick that comes back by itself."};
inline Tuned Settle{"Recoil", "View settles", 1.0, 0.3, 3.0, 0.05, "x", "How fast it comes back."};
inline Tuned Shake{"Recoil", "Head shake", 1.0, 0.0, 3.0, 0.1, "x", "The roll and the wider view for a moment."};
}

/** How a gun behaves in the hands, beyond how hard it kicks. */
struct KickHabit
{
	double Aside;     // sideways per degree of rise, always the same way
	double Weave;     // and swinging from side to side
	double WeaveShots; // once around in this many shots
	double Throw;     // how much more than the barrel one's own view jumps, all of which comes back
	double Settle;    // how fast the view comes back, per second
	double Returns;   // the share that comes back by itself, the rest is the shooter's work
	double RollDeg;   // the head is knocked over a little
	double WidenDeg;  // and back: the field of view opens for a moment
};

inline const KickHabit& HabitOf(WeaponId id)
{
	static const KickHabit Habits[] = {
		{.10, .16, 9, 1.9, 14.0, .60, .60, 1.0},    // M4A1: straight and quick, wanders a little
		{.34, .20, 7, 1.9, 11.0, .55, 1.10, 1.5},   // AKM: climbs up and to the right, and rolls
		{-.06, .09, 12, 1.7, 17.0, .65, .32, .55},  // MP5: hardly leaves its place
		{.10, .10, 5, 1.4, 12.5, .70, .80, .80},    // Glock: flips up and drops back
		{.16, .08, 3, 1.8, 8.0, .78, 2.10, 2.9}};   // 870: one long shove
	return Habits[static_cast<int>(id)];
}

/** A light gun wanders more and quicker in the hands than a heavy one, and one without a stock most of all. */
struct HandSway
{
	double Size, Tempo;
};
inline HandSway SwayOf(WeaponId id)
{
	static const HandSway Sways[] = {{1.0, 1.0}, {1.08, .92}, {.92, 1.06}, {1.22, 1.16}, {1.12, .88}};
	return Sways[static_cast<int>(id)];
}

/** The body braces: the first shots of a burst throw most, then it leans into the gun. */
inline double Bracing(double shotsBefore)
{
	return shotsBefore < 2.0 ? 1.0 + .05 * shotsBefore : Lerp(1.1, .78, Ramp(shotsBefore, 2.0, 8.0));
}

class ShotKick
{
public:
	/** Rise is in degrees and already holds everything about the shooter. The lean turns the kick with the gun. Rolls go from 0 to 1. */
	template <typename Roll>
	void Shot(WeaponId id, double riseDeg, double leanDeg, bool ownEyes, Roll&& roll)
	{
		if (id != Gun)
		{
			Gun = id;
			Burst = 0.0;
		}
		const KickHabit& habit = HabitOf(id);
		const double up = riseDeg * KickTuning::Climb * Bracing(Burst) * Lerp(.94, 1.06, roll());
		const double side = KickTuning::Aside * up * (habit.Aside + habit.Weave * std::sin(2.0 * Pi * Fired / habit.WeaveShots) + Lerp(-.06, .06, roll()));
		Fired = std::fmod(Fired + 1.0, habit.WeaveShots);
		Burst = std::min(Burst + 1.0, 12.0);
		SinceShot = 0.0;
		const double lean = leanDeg * DegToRad, yaw = up * std::sin(lean) + side * std::cos(lean), pitch = up * std::cos(lean) - side * std::sin(lean);
		const double back = habit.Returns * (ownEyes ? habit.Throw * KickTuning::Throw : 1.0);
		Yaw.At += yaw * back;
		Pitch.At += pitch * back;
		OwedYaw += yaw * (1.0 - habit.Returns);
		OwedPitch += pitch * (1.0 - habit.Returns);
		const double hard = KickTuning::Shake * (GetWeapon(id).MuzzleRiseDeg() > 0.0 ? riseDeg / GetWeapon(id).MuzzleRiseDeg() : 1.0);
		RollBy.Speed += habit.RollDeg * RollRate * std::exp(1.0) * hard * (side < 0.0 ? -1.0 : 1.0);
		Widen.At = std::min(Widen.At + habit.WidenDeg * hard, 1.6 * habit.WidenDeg);
	}

	/** The head is thrown by something else, a hit. */
	void Jerk(double yaw, double pitch)
	{
		Yaw.At += yaw;
		Pitch.At += pitch;
	}

	struct Turn
	{
		double Yaw = 0.0, Pitch = 0.0;
	};

	/** Moves on, and says how far the view itself has to be turned this frame: that part stays until the hands take it back. */
	Turn Update(double dt)
	{
		SinceShot += dt;
		if (SinceShot > Pause)
		{
			Burst = 0.0;
			Fired = 0.0; // every burst begins the same way
		}
		const double settle = HabitOf(Gun).Settle * KickTuning::Settle, share = 1.0 - std::exp(-Push * dt);
		Yaw.Step(0.0, settle, .8, dt);
		Pitch.Step(0.0, settle, .8, dt);
		RollBy.Step(0.0, RollRate, 1.0, dt);
		Widen.Step(0.0, settle, 1.0, dt);
		Shown.Yaw += (Yaw.At - Shown.Yaw) * share;
		Shown.Pitch += (Pitch.At - Shown.Pitch) * share;
		ShownWiden += (Widen.At - ShownWiden) * share;
		const Turn now{OwedYaw * share, OwedPitch * share};
		OwedYaw -= now.Yaw;
		OwedPitch -= now.Pitch;
		return now;
	}

	/**
	 * The hands turned the view this much. What they took back of the kick must not come back a second time, or the sights
	 * would sink below the target. Says how far to turn the view so that this frame looks exactly as the hands want it.
	 */
	Turn Answer(double yaw, double pitch)
	{
		return {Take(Yaw, Shown.Yaw, yaw), Take(Pitch, Shown.Pitch, pitch)};
	}

	double YawDeg() const { return Shown.Yaw; }
	double PitchDeg() const { return Shown.Pitch; }
	double RollDeg() const { return RollBy.At; }
	double WidenDeg() const { return ShownWiden; }

private:
	static constexpr double Push = 110.0;    // per second: the way up
	static constexpr double RollRate = 26.0;
	static constexpr double Pause = .24;     // seconds without a shot that end a burst

	static double Take(DampedSpring& spring, double& shown, double turned)
	{
		const double sign = shown < 0.0 ? -1.0 : 1.0;
		const double most = std::min(shown * sign, spring.At * sign), taken = Clamp(-turned * sign, 0.0, std::max(most, 0.0)) * sign;
		shown -= taken;
		spring.At -= taken;
		return taken;
	}

	DampedSpring Yaw, Pitch, RollBy, Widen;
	Turn Shown;
	double ShownWiden = 0.0, OwedYaw = 0.0, OwedPitch = 0.0;
	double Burst = 0.0, Fired = 0.0, SinceShot = 10.0;
	WeaponId Gun = WeaponId::M4A1;
};
}
