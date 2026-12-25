// How people who run carry their gun, as others see it: a long one with the stock in the shoulder and the muzzle low in front,
// as soldiers do who may have to shoot at the next corner, and a pistol close to the chest, both hands on it. It hangs on the
// chest, so it goes with the turning shoulders, and it is heavy: every step moves it a little and a little late. For the
// player's own view see Core/Motion.h.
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
	/** 0 with the gun up at the shoulder, 1 down for running. */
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
		Follow(Bob, -2.6 * size * step, 17.0, dt);
		Follow(Aside, 1.9 * size * side, 17.0, dt);
		// It weighs three or four kilos, so it comes after a chest that turns and nods with every step, and swings back past it.
		const MotionFrame::Tilt turns = RecordedStrides::At(std::max(speed, 60.0), 100.0, phase).Chest;
		Follow(Yaw, turns.Yaw, 30.0, dt);
		Follow(Bow, turns.Bow, 36.0, dt);
		Follow(Roll, turns.Roll, 36.0, dt);
		Late = {Clamp(Yaw.X - turns.Yaw, -8.0, 8.0) * size, Clamp(Bow.X - turns.Bow, -6.0, 6.0) * size, Clamp(Roll.X - turns.Roll, -6.0, 6.0) * size};
	}

	/** The gun in the body frame. Raised is where it is at the shoulder, chest is the one of BodyBones. */
	ShapeFrame Place(const ShapeFrame& raised, const BoneFrame& chest, WeaponId id) const
	{
		const double t = Share();
		if (t <= 0.0)
		{
			return raised;
		}
		const ShapeFrame trunk{chest.Origin, chest.X, chest.Y, chest.Z}, down = trunk.Inside(Swung(RestOf(id)));
		// The shortest turn from one to the other, and the grip on a flat arc in front of the ribs.
		const Vec3 twice = Cross(raised.X, down.X) + Cross(raised.Y, down.Y) + Cross(raised.Z, down.Z);
		const double sine = Length(twice) * .5, cosine = (Dot(raised.X, down.X) + Dot(raised.Y, down.Y) + Dot(raised.Z, down.Z) - 1.0) * .5;
		const Vec3 axis = Normalized(twice, raised.Z);
		const double angle = std::atan2(sine, cosine) * t;
		return {raised.Origin * (1.0 - t) + down.Origin * t + chest.X * (6.0 * t * (1.0 - t)),
			RotateAround(raised.X, axis, angle), RotateAround(raised.Y, axis, angle), RotateAround(raised.Z, axis, angle)};
	}

	/** Where a gun rests on somebody who runs, in the frame of the upright chest. */
	static ShapeFrame Across(WeaponId id) { return Lying(RestOf(id), 0.0, 0.0, 0.0); }

private:
	/** The point of the gun that stays where it is on the chest, the end of the stock or the grip of a pistol, and where the muzzle points. */
	struct Rest
	{
		Vec3 At, Butt;
		double Left, Down, Roll; // degrees, roll leans the sights out to the front
	};
	static Rest RestOf(WeaponId id)
	{
		switch (id)
		{
		case WeaponId::Glock17: return {{35.0, 3.0, 121.0}, {}, 12.0, 20.0, 0.0};
		case WeaponId::AKM: return {{13.0, 11.5, 144.0}, {-31.0, 0, -3.2}, 16.0, 33.0, 0.0};
		case WeaponId::MP5A3: return {{13.0, 11.5, 143.0}, {-35.0, 0, -5.1}, 16.0, 33.0, 0.0};
		case WeaponId::M870: return {{11.5, 11.0, 142.0}, {-36.5, 0, -9.0}, 27.0, 28.0, 0.0};
		default: return {{13.0, 11.5, 143.0}, {-30.2, 0, -5.3}, 16.0, 33.0, 0.0};
		}
	}
	static ShapeFrame Lying(const Rest& rest, double dips, double swings, double rolls)
	{
		ShapeFrame f;
		Turn(f, f.X, rest.Roll);
		Turn(f, {0, 1, 0}, rest.Down + dips);
		Turn(f, {0, 0, 1}, -rest.Left + swings);
		Turn(f, {1, 0, 0}, rolls);
		f.Origin = rest.At - f.Turn(rest.Butt);
		return f;
	}
	static void Turn(ShapeFrame& f, const Vec3& axis, double degrees)
	{
		const Vec3 about = axis;
		f.X = RotateAround(f.X, about, degrees * DegToRad);
		f.Y = RotateAround(f.Y, about, degrees * DegToRad);
		f.Z = RotateAround(f.Z, about, degrees * DegToRad);
	}
	ShapeFrame Swung(Rest rest) const
	{
		// The shoulder holds a stock where it is, so that only the muzzle goes up and down.
		const double loose = Length(rest.Butt) > 0.0 ? .35 : 1.0;
		rest.At += Vec3{.35 * std::fabs(Aside.X), Aside.X, Bob.X} * loose;
		return Lying(rest, Late.Bow, Late.Yaw, -Late.Roll);
	}
	static void Follow(GaitSpring& spring, double target, double quick, double dt)
	{
		spring.X -= target;
		spring.Step(quick, .55, dt);
		spring.X += target;
	}

	GaitFollow Wish, Way;
	double Haste = 19.0;
	GaitSpring Bob, Aside, Yaw, Bow, Roll;
	MotionFrame::Tilt Late; // how far the gun is behind the chest
};
}
