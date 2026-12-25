// How people who run carry their gun, as others see it: a long one across the chest with the muzzle up to the left, a
// pistol close to the chest, both hands on it. It hangs on the chest, so it goes with the turning shoulders, and it is heavy:
// every step moves it a little and a little late. For the player's own view see Core/Motion.h.
//
// For one person and frame: Update, Gait::Update with Share() in GaitInput::Carry, then Place with the gun where it would
// be if nobody ran, and HoldGun with Share() in GunHold::Carried.
#pragma once

#include "BodyModels.h"
#include "Gait.h"

namespace PeakCore
{
/** Whether somebody who moves like this lets the gun come down from the shoulder. Needed is a gun that has to be up now. */
inline bool CarriesAcross(double speed, bool needed, bool carriedNow)
{
	return !needed && speed > (carriedNow ? 200.0 : 270.0);
}

class RunCarry
{
public:
	/** 0 with the gun at the shoulder, 1 across the chest. */
	double Share() const { return Clamp(Way.X, 0.0, 1.0); }
	/** Up far enough for a shot to go where the eye looks. */
	bool AtShoulder() const { return Way.X < .04; }

	/** Phase is Gait::Phase, speed in cm/s. */
	void Update(bool across, double phase, double speed, double dt)
	{
		dt = Clamp(dt, 1e-5, .25);
		// Down it falls by itself, up it is thrown to the shoulder.
		constexpr double Lowered = 19.0, Raised = 23.0;
		Haste += ((across ? Lowered : Raised) - Haste) * (1.0 - std::exp(-25.0 * dt));
		Way.Step(Wish.Step(across ? 1.0 : 0.0, Haste, dt), Haste, dt); // two in a row: it starts as softly as it ends

		const double size = Ramp(speed, 60, 330) * Lerp(.62, 1.0, Ramp(speed, 330, 620)), turn = 2.0 * Pi * phase;
		const double side = std::cos(turn), step = std::cos(2.0 * turn); // 1 when the right foot lands, 1 when either does
		Follow(Bob, -2.6 * size * step, dt);
		Follow(Aside, 1.9 * size * side, dt);
		Follow(Dips, 5.0 * size * step, dt);
		Follow(Swings, -5.5 * size * side, dt);
		Follow(Rolls, 5.0 * size * side, dt);
	}

	/** The gun in the body frame. Raised is where it is at the shoulder, chest is the one of BodyBones. */
	ShapeFrame Place(const ShapeFrame& raised, const BoneFrame& chest, WeaponId id) const
	{
		const double t = Share();
		if (t <= 0.0)
		{
			return raised;
		}
		const ShapeFrame trunk{chest.Origin, chest.X, chest.Y, chest.Z}, down = trunk.Inside(Swung(Across(id)));
		// The shortest turn from one to the other, and the grip on a flat arc in front of the ribs.
		const Vec3 twice = Cross(raised.X, down.X) + Cross(raised.Y, down.Y) + Cross(raised.Z, down.Z);
		const double sine = Length(twice) * .5, cosine = (Dot(raised.X, down.X) + Dot(raised.Y, down.Y) + Dot(raised.Z, down.Z) - 1.0) * .5;
		const Vec3 axis = Normalized(twice, raised.Z);
		const double angle = std::atan2(sine, cosine) * t;
		return {raised.Origin * (1.0 - t) + down.Origin * t + chest.X * (6.0 * t * (1.0 - t)),
			RotateAround(raised.X, axis, angle), RotateAround(raised.Y, axis, angle), RotateAround(raised.Z, axis, angle)};
	}

	/** Where a gun rests on somebody who runs, in the frame of the upright chest. */
	static ShapeFrame Across(WeaponId id)
	{
		switch (id)
		{
		case WeaponId::Glock17: return Pointing({29.0, 2.0, 130.0}, 30.0, 26.0, 28.0);
		case WeaponId::M870: return Pointing({29.0, 12.5, 130.0}, 62.0, 34.0, 0.0);
		case WeaponId::MP5A3: return Pointing({29.0, 10.5, 130.0}, 64.0, 34.0, 0.0);
		default: return Pointing({29.0, 11.0, 130.0}, 64.0, 34.0, 0.0);
		}
	}

private:
	/** Left and up are where the muzzle points, roll leans the sights out to the front. Degrees. */
	static ShapeFrame Pointing(const Vec3& at, double left, double up, double roll)
	{
		ShapeFrame f{at};
		Turn(f, f.X, roll);
		Turn(f, {0, 1, 0}, -up);
		Turn(f, {0, 0, 1}, -left);
		return f;
	}
	static void Turn(ShapeFrame& f, const Vec3& axis, double degrees)
	{
		const Vec3 about = axis;
		f.X = RotateAround(f.X, about, degrees * DegToRad);
		f.Y = RotateAround(f.Y, about, degrees * DegToRad);
		f.Z = RotateAround(f.Z, about, degrees * DegToRad);
	}
	ShapeFrame Swung(ShapeFrame f) const
	{
		f.Origin += Vec3{.35 * std::fabs(Aside.X), Aside.X, Bob.X};
		Turn(f, {0, 1, 0}, Dips.X);
		Turn(f, {0, 0, 1}, Swings.X);
		Turn(f, {1, 0, 0}, Rolls.X);
		return f;
	}
	static void Follow(GaitSpring& spring, double target, double dt)
	{
		spring.X -= target;
		spring.Step(17.0, .55, dt);
		spring.X += target;
	}

	GaitFollow Wish, Way;
	double Haste = 19.0;
	GaitSpring Bob, Aside, Dips, Swings, Rolls;
};
}
