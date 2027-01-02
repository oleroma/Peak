// The player's legs as PeakCharacter.cpp runs them, in the world of WalkStage.h. If one of them changes, so must the other.
#pragma once

#include "Clamber.h"
#include "DoorEase.h"
#include "GroundRide.h"
#include "WalkStage.h"

namespace PeakCore
{
struct WalkWish
{
	double Ahead = 0.0, Aside = 0.0; // of the stick
	bool Sprint = false, Crouch = false, Jump = false;
};

struct PlayerLegs
{
	const WalkWorld* World = nullptr;
	bool Before = false; // the legs as they were, to compare
	LegDrive Legs;
	BodyMotion Motion;
	GroundRide Ride;
	Clamber Over;
	DoorEase Door;
	Vec3 Feet, Velocity;
	double Yaw = 0.0, GunKg = 3.5, Aim = 0.0;
	bool Grounded = true, Crouched = false, Landed = false, Jumped = false;
	double Stood = 0.0;
	double Asked = 0.0;   // seconds that a jump still waits for a wall
	double Posture = 0.0; // crouch and landing together, as the pose has it

	bool Under(double x, double y, double from, double to, double& z) const { return World->Top(x, y, from, to, z); }
	double EyeZ() const { return Feet.z + 168.0 - 48.0 * Posture + Motion.HeadShift.z; }

	void Step(const WalkWish& wish, double dt)
	{
		Landed = Jumped = false;
		const double c = std::cos(Yaw * DegToRad), s = std::sin(Yaw * DegToRad);
		const Vec3 ahead{c, s, 0}, aside{-s, c, 0};
		const auto under = [this](double x, double y, double from, double to, double& z) { return Under(x, y, from, to, z); };
		const auto free = [this](const Vec3& from, const Vec3& way, double length) { return World->Free(from, way, length); };
		Vec3 way = ahead * wish.Ahead + aside * wish.Aside;
		const double flat = std::hypot(Velocity.x, Velocity.y);
		bool waits = false;
		Stood = Grounded ? Feet.z : Stood;
		if (!Before)
		{
			Asked = wish.Jump ? Clamber::Patience + 0.05 : std::max(Asked - dt, 0.0);
			if ((Asked > 0.0 || !Grounded) && !Over.Is())
			{
				const Clamber::Answer wall = Over.Begin(Feet, Velocity, way, Grounded, Stood, under, free);
				waits = wall == Clamber::Answer::Soon;
				Asked = waits ? Asked : 0.0;
				Grounded = Grounded && wall != Clamber::Answer::Now;
			}
			// Along the way they want to go, which is not always where they look.
			const double push = std::hypot(way.x, way.y);
			const Vec3 on = push > 0.01 ? way * (1.0 / push) : ahead, right{-on.y, on.x, 0};
			const double aims = Door.Update(flat, Grounded && !wish.Crouch && Aim <= 0.0 && push > 0.8 && wish.Ahead > 0.5, dt,
				[&](double beside, double up, double length) { return World->Free(Feet + right * beside + Vec3{0, 0, up}, on, length); });
			way += right * (aims / std::max(wish.Sprint ? Pace::Sprint.Now() : Pace::Jog.Now(), 1.0));
		}
		if (wish.Jump && !waits && Grounded && !Over.Is())
		{
			Velocity.z = 380.0;
			Grounded = false;
			if (!Before) { Motion.TakeOff(380.0); }
		}
		const bool low = wish.Crouch || Over.Tucked();
		Crouched = low;
		double speed = wish.Crouch ? Pace::Crouch.Now() : wish.Sprint ? Pace::Sprint * Pace::Load(GunKg) : Pace::Jog.Now();
		speed *= Pace::Direction(wish.Ahead, wish.Aside) * Motion.LandingSpeed() * (Before ? 1.0 : Pace::OnSlope(Ride.Rise(), flat));
		if (Over.Is())
		{
			Velocity = Over.Update(Feet, way, dt);
			Feet += Velocity * dt;
			Legs.Reset();
			Vec3 n;
			World->PushOut(Feet, 0.5, 128.0, n);
			if (!Over.Is() && Over.OnTop())
			{
				Grounded = true;
				Velocity.z = 0.0;
			}
		}
		else if (Grounded)
		{
			Legs.Ready = !Before && (Aim > 0.0 || wish.Crouch);
			Velocity = Legs.Update(Velocity, way * speed, GunKg, dt);
			const Vec3 was = Feet;
			Feet += Velocity * dt;
			Vec3 n;
			World->PushOut(Feet, WalkWorld::StepHigh, 178.0, n);
			Velocity = {(Feet.x - was.x) / dt, (Feet.y - was.y) / dt, 0};
			const double z = World->Rest(Feet.x, Feet.y, Feet.z + WalkWorld::StepHigh);
			if (z < Feet.z - WalkWorld::StepHigh) { Grounded = false; } else { Feet.z = z; }
		}
		else
		{
			Legs.Reset();
			const Vec3 faster = Velocity + way * (1700.0 * 0.15 * dt);
			Velocity = std::hypot(faster.x, faster.y) < std::max(flat, speed) ? faster : Velocity;
			Velocity.z -= 980.0 * dt;
			const Vec3 was = Feet;
			Feet += Velocity * dt;
			Vec3 n;
			if (World->PushOut(Feet, Velocity.z < 0.0 ? 9.0 - Velocity.z * dt : 0.5, 178.0, n))
			{
				Velocity.x = (Feet.x - was.x) / dt;
				Velocity.y = (Feet.y - was.y) / dt;
			}
			const double z = World->Rest(Feet.x, Feet.y, Feet.z + 2.0 + std::max(-Velocity.z, 0.0) * dt);
			if (Velocity.z < 0.0 && Feet.z <= z)
			{
				Motion.Land(Before ? -Velocity.z : Motion.FallOfTheHead(-Velocity.z));
				Landed = Grounded = true;
				Feet.z = z;
				Velocity.z = 0.0;
			}
		}
		Ride.Update(Feet, Velocity, Grounded, dt, under);
		MotionInput in;
		in.DeltaSeconds = dt;
		in.Velocity = Velocity;
		in.FeetHeight = Feet.z;
		in.YawDeg = Yaw;
		in.Grounded = Grounded;
		in.Crouched = Crouched;
		in.Sprinting = wish.Sprint && flat > Pace::Jog;
		in.GunKg = GunKg;
		in.Aim = Aim;
		in.GunTrails = false;
		in.Rides = !Before;
		in.Ride = Ride.Eye();
		in.Rise = Ride.Rise();
		in.Climbs = Over.Is();
		Motion.Update(in);
		Posture = std::min(Motion.Crouch + Motion.Landing / 48.0, 1.0);
	}
};
}
