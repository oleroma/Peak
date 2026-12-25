// How a body moves: steps that stay where they were put, weight that has to be carried over them, wounds that are
// favoured, and a collapse that keeps the speed it began with. It fills BodyPose::Bones from the head down: the head is
// where the aim puts it, the spine hangs below it, and the legs reach from there to the ground.
// World and body share their axes: x forward, y right, z up, yaw from x to y, centimetres and seconds.
//
// For one person and frame: set Lean, Posture and AimPitchDeg of the pose; Gait::Update; put the eye and the gun at
// BodyPose::EyePoint; HoldGun with the gun in the body frame; then PlaceBody to draw and BodyZones or TraceBody to hit.
#pragma once

#include "Anatomy.h"

namespace PeakCore
{
struct GroundPoint
{
	double Z = 0.0;
	Vec3 Normal{0, 0, 1};
};

/** Whoever means to shoot ducks a little behind the gun, on bent knees: the share of a crouch, for Posture::Crouch. 1 cm is about 2 %. */
inline double DuckBehindGun(double hold, double carry, double aim, double leanDeg)
{
	return hold * (1.0 - carry) * (.19 * Lerp(.6, 1.0, aim) + .12 * Ramp(std::fabs(leanDeg), 0.0, LeanPose::FullLeanDeg)); // deeper to reach round a corner
}

struct GaitInput
{
	Vec3 Position;          // of the body frame in the world: between the feet
	double YawDeg = 0.0;
	Vec3 Velocity;          // in the world
	bool Grounded = true;
	bool Conscious = true;
	double Hold = 0.0;      // 1 with both hands on a gun
	double Aim = 0.0;       // 1 with the eye at the sights
	double Carry = 0.0;     // 1 with the gun across the chest instead of at the shoulder, RunCarry::Share
	double Shouldered = 0.0; // 1 for somebody seen from outside, as in GunHold: leans into the gun when aiming
	double Stance = 0.0;    // for them GunStance of their gun: 1 square behind it, -1 with the left shoulder ahead
	double Side = 1.0;      // the shoulder that has the gun: 1 the right one, -1 the left one, between while it changes. HandSwap::Side
	double Corner = 0.0;    // the side of cover whose edge is at hand, -1 the left one, 1 the right one, 0 none
	double Limp = 0.0;      // 0 sound, 1 can hardly put weight on it
	double LimpSide = 0.0;  // -1 left, 1 right
	double Effort = 0.0;    // 1 out of breath or in pain
	double Stature = 0.0;   // taller or shorter than the zones were measured for, -5 to 2 cm, all of it in the legs
	// The stride of Core/Motion.h, so that a step is seen when it is heard and felt. Without a length the gait keeps its own.
	double StrideCm = 0.0;
	double StridePhase = 0.0; // radians, the right foot lands at half pi
	// Somebody who is hurt.
	bool Alive = true;       // unconscious people breathe, dead ones do not
	bool Grip = false;       // unconscious or dying, with a finger clamped on the trigger
	bool Busy = false;       // both hands are needed: shoots, reloads or bandages
	bool Nurses = false;     // presses a hand to the wound when it is free. Not for the player, whose hands are their own
	double Weak = 0.0;       // 1 about to pass out
	double BloodLoss = 0.0;  // the share that is gone
};

/** A mass on a damped spring, exact for any length of frame. */
struct GaitSpring
{
	double X = 0.0, V = 0.0;

	void Step(double omega, double damping, double dt)
	{
		const double wd = omega * std::sqrt(1.0 - damping * damping), keep = std::exp(-damping * omega * dt);
		const double c = std::cos(wd * dt), s = std::sin(wd * dt), a = X, b = (V + damping * omega * X) / wd;
		X = keep * (a * c + b * s);
		V = keep * ((b * wd - damping * omega * a) * c - (a * wd + damping * omega * b) * s);
	}
};

/** Follows a target without overshooting, exact while the target stands still. */
struct GaitFollow
{
	double X = 0.0, V = 0.0;

	double Step(double target, double omega, double dt)
	{
		const double d = X - target, b = V + omega * d, keep = std::exp(-omega * dt);
		X = target + (d + b * dt) * keep;
		V = (V - omega * b * dt) * keep;
		return X;
	}
};

/** Down to the floor when a leg gives way, and up again. Weight takes its time: slowly at first, never faster than a body falls. */
class Sinking
{
public:
	static constexpr double DownSeconds = .85, UpSeconds = 1.0;

	double Update(bool down, double dt)
	{
		Share = Clamp(Share + (down ? dt / DownSeconds : -dt / UpSeconds), 0.0, 1.0);
		return Depth();
	}
	/** 0 standing, 1 sitting. The knee gives, the hips drop, and the hands take the last of it. */
	double Depth() const
	{
		const double t = Share;
		return t * t * (3.0 - 2.0 * t);
	}

private:
	double Share = 0.0;
};

class Gait
{
public:
	/** How a stride looks at one speed. A stride is two steps, a foot stands for the share Duty of it. */
	struct Stride
	{
		double Length, Duty, Run, Sprint;
	};
	static Stride StrideAt(double speed, double crouch)
	{
		struct Row { double Speed, Length, Duty; };
		static constexpr Row Rows[] = {{0, 55, .72}, {60, 95, .67}, {140, 147, .62}, {200, 180, .55}, {330, 236, .42}, {620, 372, .30}, {900, 480, .27}};
		Stride out{Rows[6].Length, Rows[6].Duty, Ramp(speed, 190, 310) * (1.0 - crouch), Ramp(speed, 400, 620) * (1.0 - crouch)};
		for (int i = 1; i < 7; ++i)
		{
			if (speed <= Rows[i].Speed)
			{
				const double t = Ramp(speed, Rows[i - 1].Speed, Rows[i].Speed);
				out.Length = Lerp(Rows[i - 1].Length, Rows[i].Length, t);
				out.Duty = Lerp(Rows[i - 1].Duty, Rows[i].Duty, t);
				break;
			}
		}
		out.Length *= 1.0 - .26 * crouch;
		out.Duty = Lerp(out.Duty, std::max(out.Duty, .6), crouch);
		return out;
	}

	void Reset() { *this = Gait(); }

	/** The phase of the stride from 0 to 1: the right foot lands at 0, the left halfway. For a view that bobs with the steps. */
	double Phase() const { return Cycle; }
	/** How hard a foot came down in this frame, 0 for not at all. Side 0 is left, 1 right. */
	double Footfall(int side) const { return Feet[side].Landed; }
	Vec3 FootAt(int side) const { return Feet[side].At; }
	bool FootPlanted(int side) const { return !Feet[side].Swing; }
	bool AtRest() const { return Fallen && Asleep; }

	/** A bullet arrives. Direction is the way it flies, in the body frame; force 1 is a rifle round that stays in the body. */
	void Hit(Zone where, const Vec3& direction, double force)
	{
		const double f = Clamp(force, 0.0, 1.6), x = direction.x, y = direction.y;
		const double side = where == Zone::LeftArm || where == Zone::LeftLeg ? -1.0 : 1.0;
		switch (where)
		{
		case Zone::Head: case Zone::Neck:
			HeadBow.V += 420 * f * x;
			HeadRoll.V += 420 * f * y;
			ChestBow.V += 90 * f * x;
			break;
		case Zone::Thorax:
			ChestBow.V += 390 * f * x;
			ChestRoll.V += 340 * f * y;
			ChestYaw.V += 380 * f * (std::fabs(y) > .5 ? y : x);
			HeadBow.V -= 260 * f * x; // the head stays behind for a moment
			break;
		case Zone::Abdomen: case Zone::Pelvis:
			ChestBow.V += 560 * f; // folds over it, whichever way it came
			ChestRoll.V += 180 * f * y;
			Dip.V -= 170 * f;
			break;
		case Zone::LeftArm: case Zone::RightArm:
			ChestYaw.V += 520 * f * x * -side;
			ChestRoll.V += 240 * f * side;
			ArmJerk[side < 0 ? 0 : 1].V += 900 * f * (x < 0 ? -1.0 : 1.0);
			break;
		default:
			Buckle[side < 0 ? 0 : 1].V += 15 * f;
			Dip.V -= 230 * f;
			ChestRoll.V += 330 * f * side;
			ChestBow.V += 300 * f;
			break;
		}
		const bool leg = where == Zone::LeftLeg || where == Zone::RightLeg;
		// The feet have to catch up with a body that was pushed.
		PushX.V += (leg ? 80 : 210) * f * x;
		PushY.V += (leg ? 80 : 210) * f * y;
		Blow = {where, direction * f};
		SinceBlow = 0.0;
		Sore = where;
		SoreFor = 0.0;
		Hurts = true;
	}

	/** The gun kicks into the shoulder. Degrees is what the muzzle rises. */
	void Kick(double degrees)
	{
		ChestBow.V -= 22 * std::min(degrees, 4.0);
		ChestYaw.V += 26 * std::min(degrees, 4.0) * Handed;
		HeadBow.V += 12 * std::min(degrees, 4.0);
		if (Fallen && !Asleep)
		{
			// Nothing holds the gun but a cramped hand: each shot throws the arm.
			++Kicks;
			const double hard = std::min(degrees, 4.0) * 26.0, aside = std::cos(Kicks * 2.4 + Time * 9.0);
			const Vec3 back = Normalized(Heavy[ElbowR].At - Heavy[WristR].At), across = Normalized(Cross(back, {0, 0, 1}), {0, 1, 0});
			const Vec3 push = back * (hard * .8) + across * (hard * aside) + Vec3{0, 0, hard * 1.1};
			Heavy[WristR].Was += push * -Tick;
			Heavy[ElbowR].Was += push * (-.45 * Tick);
			Heavy[ShoulderR].Was += push * (-.15 * Tick);
		}
	}

	/**
	 * Sets pose.Bones for this frame. Lean, stance and aim pitch are read from the pose. Ground is called as
	 * ground(x, y, near) with world coordinates and gives the GroundPoint under it, looking about 60 cm up and down from
	 * the height near: at most twice for each foot in the air, and three times a frame while somebody is falling.
	 */
	template <typename Ground>
	void Update(BodyPose& pose, const GaitInput& in, double dt, const Ground& ground)
	{
		dt = Clamp(dt, 1e-5, .25);
		Outside = in.Shouldered;
		const double side = Clamp(in.Side, -1.0, 1.0);
		if (!Started)
		{
			Trunk = {side, 0.0};
			Asked = side;
			Bound = side < 0.0 ? -1.0 : 1.0;
		}
		SinceSwap = side != Asked ? 0.0 : SinceSwap + dt;
		Bound = side != Asked ? (side < Asked ? -1.0 : 1.0) : Bound;
		Asked = side;
		Handed = Trunk.Step(side, 18.0, dt); // the hands go first
		Under = Vec3{-3, -1, 0} * (1.0 - in.Shouldered) + Vec3{Lerp(-8, -12, in.Aim), -9, 0} * in.Shouldered; // the stock is in the shoulder, so he stands to the left of it
		if (!Started || Length(in.Position - Last) > 250.0) // spawned, or put somewhere else
		{
			const BodyBones none;
			Before = none;
			Begin(pose, in, ground);
		}
		Feet[0].Landed = Feet[1].Landed = 0.0;
		SinceBlow += dt;
		SoreFor += dt;
		Spin += (std::min(std::fabs(Wrap(in.YawDeg - LastYaw)) / dt, 720.0) - Spin) * (1.0 - std::exp(-dt / .08));
		LastYaw = in.YawDeg;
		{
			// What the legs do to the speed right now, quicker to tell than Pull.
			const Vec3 change = Vec3{in.Velocity.x - LastVelocity.x, in.Velocity.y - LastVelocity.y, 0} * (1.0 / dt);
			Push += (change - Push) * (1.0 - std::exp(-40.0 * dt));
			LastVelocity = in.Velocity;
		}
		if (!in.Conscious)
		{
			if (!Fallen)
			{
				Fall(pose.Bones, in, dt);
			}
			Tumble(in, dt, ground);
			Down = std::min(Down + dt / .1, 1.0);
			Last = in.Position;
			BodyBones heap;
			ReadHeap(heap, in, dt);
			if (in.Alive)
			{
				// Out cold, but breathing.
				Breath += dt * .3;
				const Vec3 rise{0, 0, (.5 - .5 * std::cos(2.0 * Pi * Breath)) * 1.1 * Ramp(Falling, 1.0, 3.0)};
				heap.Chest.Origin += rise;
				heap.Shoulder[0] += rise;
				heap.Shoulder[1] += rise;
			}
			pose.Bones = Mixed(Before, heap, Down);
			pose.Bones.Limp = Down;
			return;
		}
		if (Fallen)
		{
			// Coming round: from where the body lies back to where its feet would stand.
			Fallen = false;
			Heap = pose.Bones;
			Begin(pose, in, ground);
		}
		const int steps = std::max(1, static_cast<int>(std::ceil(dt * 90.0 - 1e-6)));
		const Vec3 from = Last;
		for (int i = 0; i < steps; ++i)
		{
			GaitInput part = in;
			const double left = 1.0 - static_cast<double>(i + 1) / steps;
			part.Position = in.Position - (in.Position - from) * left;
			if (in.StrideCm > 0.0)
			{
				part.StridePhase -= 2.0 * Pi * std::hypot(in.Velocity.x, in.Velocity.y) * dt * left / in.StrideCm;
			}
			Advance(pose, part, dt / steps, ground);
		}
		Last = in.Position;
		BodyBones bones;
		Solve(bones, pose, in, dt);
		if (Down > 0.0)
		{
			Down = std::max(Down - dt / 1.1, 0.0);
			const double t = Down * Down * (3.0 - 2.0 * Down);
			pose.Bones = Mixed(bones, Heap, t);
			pose.Bones.Limp = t;
		}
		else
		{
			pose.Bones = bones;
		}
		// For whoever still reads the old numbers.
		pose.StridePhase = 2.0 * Pi * std::fmod(Cycle + .25, 1.0);
		pose.StrideAmount = Moving.X;
		Remember(pose.Bones, in, dt);
	}

private:
	struct Foot
	{
		Vec3 At;                  // the ground under the ankle, in the world, as if the sole were flat
		double Yaw = 0.0;         // degrees in the world
		double Pitch = 0.0;       // degrees, positive with the heel up
		Vec3 Normal{0, 0, 1};
		bool Swing = false;
		Vec3 From, FromNormal{0, 0, 1};
		double FromYaw = 0.0, FromPitch = 0.0, Turned = 0.0;
		double Lift = 0.0;        // height of the arc
		double Done = 0.0;        // share of the swing that is over
		double Start = 0.0;       // phase share at which this swing began
		Vec3 Goal, GoalNormal{0, 0, 1}; // where it will come down, settled halfway
		double Height = 0.0;
		bool Stair = false, Aimed = false;
		double Pace = 0.0;        // shares of the swing in a second when it began
		bool Early = false;       // down before the stride says so, because the body slowed
		double Seconds = 0.0;     // of a single step, 0 while the stride drives the foot
		double Landed = 0.0;
		double Down = 1e9;        // seconds since it came down
		double Fly = 1.0;         // share of the last stand that is over, for rolling over the toes
	};
	struct Tilt
	{
		double Yaw = 0.0, Bow = 0.0, Roll = 0.0; // degrees: to the right, forwards, to the right
	};

	static double Smooth(double t)
	{
		t = Clamp(t, 0.0, 1.0);
		return t * t * (3.0 - 2.0 * t);
	}
	static double Wrap(double degrees) { return degrees - 360.0 * std::floor((degrees + 180.0) / 360.0); }
	static Vec3 Yawed(const Vec3& v, double degrees)
	{
		const double c = std::cos(degrees * DegToRad), s = std::sin(degrees * DegToRad);
		return {v.x * c - v.y * s, v.x * s + v.y * c, v.z};
	}
	static Vec3 Tilted(const Vec3& v, const Tilt& t)
	{
		const double cr = std::cos(t.Roll * DegToRad), sr = std::sin(t.Roll * DegToRad), cb = std::cos(t.Bow * DegToRad), sb = std::sin(t.Bow * DegToRad);
		const Vec3 rolled{v.x, v.y * cr + v.z * sr, v.z * cr - v.y * sr};
		return Yawed({rolled.x * cb + rolled.z * sb, rolled.y, rolled.z * cb - rolled.x * sb}, t.Yaw);
	}
	/** A tilted part of a body that leans besides: around the line of sight, whichever way the part itself is turned. */
	static BoneFrame FrameOf(const Tilt& t, double leanDeg)
	{
		const Tilt lean{0.0, 0.0, leanDeg};
		return {{}, Tilted(Tilted({1, 0, 0}, t), lean), Tilted(Tilted({0, 1, 0}, t), lean), Tilted(Tilted({0, 0, 1}, t), lean)};
	}
	/** Moves a frame so that a point of the upright body ends up at a given place. */
	static void Pin(BoneFrame& frame, const Vec3& standing, const Vec3& place) { frame.Origin = place - frame.Turn(standing); }

	// ------------------------------------------------------------ feet

	/** Where a foot belongs when nobody moves, in the body frame: on both sides of the hips, which Under holds. */
	Vec3 StandingAt(int side, double hold, double crouch, double& yaw) const
	{
		const double s = side == 0 ? -1.0 : 1.0;
		const bool rear = s == Bound; // with a gun the firing side stands back and opens
		yaw = Lerp(side == 0 ? -9 : 11, (rear ? 42 : -6) * s, hold);
		yaw = rear ? Lerp(yaw, 15.0 * s, crouch * Outside) : yaw;
		const Vec3 easy{side == 0 ? 2.5 : -2.5, 10.0 * s, 0}, ready{rear ? -16.0 : 15.0, 15.5 * s, 0};
		const Vec3 kneeling{rear ? -63.0 : 25.0, 11.5 * s, 0};
		return (easy * (1.0 - hold) + (ready + Vec3{Under.x, Under.y * Bound, 0}) * hold) * (1.0 - crouch) + kneeling * crouch;
	}

	template <typename Ground>
	void Begin(const BodyPose& pose, const GaitInput& in, const Ground& ground)
	{
		Started = true;
		Last = in.Position;
		RootZ = {in.Position.z, 0.0};
		Moving = {};
		HipYaw = {};
		for (int i = 0; i < 2; ++i)
		{
			Foot& foot = Feet[i];
			foot = Foot();
			double yaw = 0.0;
			const Vec3 at = in.Position + Yawed(StandingAt(i, in.Hold, pose.Lean.Posture.Crouch, yaw), in.YawDeg);
			const GroundPoint g = ground(at.x, at.y, in.Position.z);
			foot.At = {at.x, at.y, g.Z};
			foot.Normal = g.Normal;
			foot.Yaw = in.YawDeg + yaw;
		}
	}

	void Lift(Foot& foot, double start, double seconds)
	{
		foot.Swing = true;
		foot.From = foot.At;
		foot.FromNormal = foot.Normal;
		foot.FromYaw = foot.Yaw;
		foot.FromPitch = foot.Pitch;
		foot.Turned = 0.0;
		foot.Start = start;
		foot.Done = 0.0;
		foot.Goal.z = foot.At.z;
		foot.Aimed = false;
		foot.Seconds = seconds;
		foot.Pace = Length(Speed) / (Now.Length * (1.0 - Now.Duty));
	}

	/** One part of a frame: the stride goes on, feet leave the ground and come down. */
	template <typename Ground>
	void Advance(const BodyPose& pose, const GaitInput& in, double dt, const Ground& ground)
	{
		Time += dt;
		const double crouch = pose.Lean.Posture.Crouch, sitting = pose.Lean.Posture.Down;
		const double flat = std::hypot(in.Velocity.x, in.Velocity.y);
		const double keep = 1.0 - std::exp(-14.0 * dt);
		const Vec3 before = Speed;
		Speed += (Vec3{in.Velocity.x, in.Velocity.y, 0} - Speed) * keep;
		Pull += ((Speed - before) * (1.0 / dt) - Pull) * (1.0 - std::exp(-9.0 * dt));
		RootZ.Step(in.Position.z, 34.0, dt);
		RootZ.X = Clamp(RootZ.X, in.Position.z - 25.0, in.Position.z + 25.0);
		// With blood gone the breath gets faster, and shallow. See Hurting().
		Breath += dt * std::max(Lerp(.24, .62, Tired), Lerp(.34, .72, Ramp(in.BloodLoss, .05, .4)) * Ramp(sitting, .5, 1.0));
		SinceBusy = in.Busy ? 0.0 : SinceBusy + dt; // not up and down between two bursts
		OnSeat = sitting > .93 ? OnSeat + dt : 0.0;
		Propped.Step(in.Nurses && Hurts && !in.Busy && sitting > .2 && OnSeat < .34 ? 1.0 : 0.0, OnSeat > .3 ? 7.0 : 13.0, dt);
		Pressed.Step(Presses(in, sitting, flat) ? 1.0 : 0.0, 7.0, dt);
		Faint.Step(Clamp(in.Weak, 0.0, 1.0), 5.0, dt);
		if (sitting > .93 && !Sat)
		{
			// The seat comes down, and the trunk nods after it.
			ChestBow.V += 95.0;
			HeadBow.V += 150.0;
			ChestRoll.V += in.LimpSide * 45.0;
		}
		Sat = sitting > .93;
		Tired += (Clamp(std::max(in.Effort, Ramp(flat, 380, 620)), 0.0, 1.0) - Tired) * (1.0 - std::exp(-dt / 2.5));

		const bool afoot = in.Grounded && sitting < .3;
		Brake(in, afoot, flat, crouch, dt);
		const bool going = afoot && flat > (Going ? 14.0 : 24.0) && !Braking;
		Moving.Step(going ? Ramp(flat, 0, 90) : 0.0, 13.0, dt);

		// The hips turn into the way one goes, or away from it when backing off, so the legs pass each other.
		const Vec3 local = Yawed({in.Velocity.x, in.Velocity.y, 0}, -in.YawDeg);
		const double way = flat > 5.0 ? std::atan2(local.y, local.x) * RadToDeg : 0.0, off = std::fabs(way);
		const double turn = off < 90 ? off * .52 : off < 135 ? Lerp(47, -32, Smooth((off - 90) / 45)) : Lerp(-32, 0, Ramp(off, 135, 180));
		const double wanted = going ? std::copysign(turn, way) : 0.0;
		HipYaw.Step(wanted, 9.0, dt);
		const double forwards = flat > 5.0 ? local.x / flat : 1.0, sideways = flat > 5.0 ? std::fabs(local.y) / flat : 0.0;
		Forwards += (forwards - Forwards) * keep;

		Now = StrideAt(flat, crouch);
		Now.Length *= 1.0 - .24 * sideways - .16 * Ramp(-forwards, 0, 1);
		Now.Length *= 1.0 - .22 * in.Limp;
		// Up and down stairs the steps are short, and going down the toes feel for the edge.
		Slope += ((flat > 30.0 ? Clamp(RootZ.V / flat, -1.0, 1.0) : 0.0) - Slope) * (1.0 - std::exp(-6.0 * dt));
		Now.Length *= 1.0 - .52 * Ramp(std::fabs(Slope), .15, .55) * (1.0 - .5 * Now.Run);
		if (in.StrideCm > 0.0)
		{
			Now.Length = in.StrideCm;
		}
		// Behind a gun the feet stay under the body: they leave the ground sooner, so that the hips need not sink between
		// two far feet. Aside and backwards a foot reaches less far than ahead.
		Level = in.Hold * (1.0 - .8 * crouch) * (1.0 - std::max(Now.Sprint, in.Carry));
		Aside = HipShare * pose.Lean.HipShift() * Level;
		const double cover = Lerp(TravelAhead, TravelAside, std::max(sideways, Ramp(-forwards, 0, .7)));
		Now.Duty = Lerp(Now.Duty, std::min(Now.Duty, std::max(cover / Now.Length, .24)), Level * Ramp(flat, 14, 40));
		if (going && !Going)
		{
			// Off with the foot that is already behind, or with the good one's support if one is hurt.
			const double lead = Dot(Feet[1].At - Feet[0].At, {in.Velocity.x / flat, in.Velocity.y / flat, 0});
			const int first = Feet[0].Swing ? 0 : Feet[1].Swing ? 1 : lead > 0.0 ? 0 : 1;
			Cycle = Fraction(DutyOf(first, in) + Lands(first, in));
		}
		Going = going;
		if (going)
		{
			Cycle = Fraction(Cycle + flat / Now.Length * dt);
			if (in.StrideCm > 0.0)
			{
				// The legs catch up or wait, they never step backwards in time: that would leave a foot far behind.
				double late = in.StridePhase / (2.0 * Pi) - .25 - Cycle;
				late -= std::floor(late + .2);
				const double pace = flat / Now.Length * dt;
				Cycle = Fraction(Cycle + Clamp(late * (1.0 - std::exp(-12.0 * dt)), -.7 * pace, 1.5 * pace));
			}
		}

		const bool resting = afoot && !going;
		for (int i = 0; i < 2; ++i)
		{
			Foot& foot = Feet[i];
			const double duty = DutyOf(i, in), at = Fraction(Cycle - Lands(i, in));
			foot.Down += dt;
			if (!in.Grounded)
			{
				Dangle(foot, i, in, crouch, dt);
				continue;
			}
			if (Airborne)
			{
				// Touchdown: the feet stop here, the body goes on into the knees.
				const GroundPoint g = ground(foot.At.x, foot.At.y, in.Position.z);
				foot.At.z = g.Z;
				foot.Normal = g.Normal;
				foot.Swing = false;
				foot.Landed = 1.0;
				foot.Fly = 0.0;
			}
			if (sitting >= .3)
			{
				// They stay where they carried him to the end, only dragged along if the body still goes on. Once he sits, the
				// legs lie as Solve() puts them, and these places wait for the way up.
				foot.Swing = false;
				double yaw = 0.0;
				const Vec3 place = in.Position + Yawed(StandingAt(i, 0.0, 0.0, yaw), in.YawDeg);
				const Vec3 drag{place.x - foot.At.x, place.y - foot.At.y, 0};
				const double slide = sitting > .99 ? 1.0 - std::exp(-9.0 * dt) : std::max(1.0 - 45.0 / std::max(Length(drag), 1e-6), 0.0);
				foot.At += drag * slide;
				foot.At.z += (in.Position.z - foot.At.z) * (1.0 - std::exp(-9.0 * dt));
				foot.Yaw += Wrap(in.YawDeg + yaw - foot.Yaw) * slide;
				foot.Normal = Normalized(foot.Normal + Vec3{0, 0, 9.0 * dt});
				foot.Pitch *= std::exp(-9.0 * dt);
				continue;
			}
			if (going)
			{
				const double behind = Dot(in.Position - foot.At, {in.Velocity.x / flat, in.Velocity.y / flat, 0});
				const bool stretched = (behind > Now.Length * duty * .5 + Lerp(24, 14, Level) && !Feet[1 - i].Swing) || behind > Lerp(68, cover * .5 + 12.0, Level);
				foot.Early = foot.Early && at > duty;
				// Whoever sets off pushes with one leg while the other one swings: a foot that the body has not passed yet stays.
				const bool passed = behind > Now.Length * duty * .3 || Feet[1 - i].Swing == false || Feet[1 - i].Done > .75;
				// The stride may have run on while the legs were catching the body: then the rear foot goes first, whatever the time.
				const bool trails = foot.Early && !Feet[1 - i].Swing && behind > 28.0 && behind > Dot(in.Position - Feet[1 - i].At, {in.Velocity.x / flat, in.Velocity.y / flat, 0}) + 12.0;
				if (!foot.Swing && (trails || ((!foot.Early || (stretched && Level > .5) || behind > 62.0) && ((passed && at > duty && at < duty + (1.0 - duty) * .6) || stretched))))
				{
					Lift(foot, at > duty ? (at - duty) / (1.0 - duty) : 0.0, 0.0);
				}
				if (foot.Swing)
				{
					const double share = at > duty ? (at - duty) / (1.0 - duty) : foot.Done > .35 ? 1.0 : 0.0;
					foot.Seconds = 0.0;
					const double due = share >= 1.0 ? 1.0 : (share - foot.Start) / (1.0 - foot.Start);
					// A leg in the air swings on when the body brakes.
					const double done = Clamp(due, foot.Done + foot.Pace * .85 * dt, foot.Done + std::max(foot.Pace * 1.8, 3.5) * dt);
					Carry(foot, i, in, done, std::min(std::max(share, done), 1.0), crouch, dt, ground);
					foot.Early = !foot.Swing && share < 1.0;
				}
				else
				{
					Stand(foot, Clamp(at / duty, 0.0, 1.0), behind, Dot(in.Position - foot.At, Yawed({1, 0, 0}, foot.Yaw)), crouch, dt);
				}
				continue;
			}
			if (Braking)
			{
				StopOn(foot, i, in, flat, crouch, dt, ground);
				continue;
			}
			// Standing about: a foot steps when it is too far from where it belongs.
			double yaw = 0.0;
			const Vec3 place = in.Position + Yawed(StandingAt(i, in.Hold, crouch, yaw) + Vec3{PushX.X * 1.5, PushY.X * 1.5, 0}, in.YawDeg);
			if (foot.Swing)
			{
				if (foot.Seconds <= 0.0)
				{
					foot.Seconds = .24; // the last step of a walk is finished without the stride
				}
				Carry(foot, i, in, foot.Done + dt / foot.Seconds, -1.0, crouch, dt, ground);
				continue;
			}
			Stand(foot, .3, Dot(in.Position - foot.At, Yawed({1, 0, 0}, foot.Yaw)), 0.0, crouch, dt);
			const double away = std::hypot(place.x - foot.At.x, place.y - foot.At.y), turned = std::fabs(Wrap(in.YawDeg + yaw - foot.Yaw));
			const Foot& other = Feet[1 - i];
			double otherYaw = 0.0;
			const Vec3 otherPlace = in.Position + Yawed(StandingAt(1 - i, in.Hold, crouch, otherYaw), in.YawDeg);
			const double otherAway = std::hypot(otherPlace.x - other.At.x, otherPlace.y - other.At.y) + TurnCost(std::fabs(Wrap(in.YawDeg + otherYaw - other.Yaw)));
			const double error = away + TurnCost(turned);
			const bool loose = Settling && error > 5.0;
			// Changing the stance for the other shoulder, the foot behind comes forward first, and the other one waits until it stands.
			const bool swaps = SinceSwap < .7 && otherAway > 5.0;
			const Vec3 facing = Yawed({1, 0, 0}, in.YawDeg);
			const bool mine = swaps ? Dot(place - foot.At, facing) > Dot(otherPlace - other.At, facing) : error >= otherAway - 1e-9;
			if (resting && sitting <= 0.0 && ((!other.Swing && mine && (error > Lerp(17.0, 20.0, in.Hold) || loose)) || away > (SinceSwap < .7 ? 110.0 : Level > .5 && other.Done > .15 ? 26.0 : 70.0)))
			{
				Settling = true;
				Lift(foot, 0.0, Lerp(.40, .24, Ramp(error, 20, 60)));
			}
			else if (resting && !other.Swing && !loose && otherAway < 5.0)
			{
				Settling = false;
			}
		}
		if (Airborne && in.Grounded)
		{
			Dip.V -= Clamp(-FallSpeed, 0.0, 900.0) * .42;
			ChestBow.V += Clamp(-FallSpeed, 0.0, 900.0) * .22;
		}
		Airborne = !in.Grounded;
		FallSpeed = in.Grounded ? 0.0 : in.Velocity.z;

		for (GaitSpring* spring : {&ChestBow, &ChestRoll, &ChestYaw, &HeadBow, &HeadRoll, &ArmJerk[0], &ArmJerk[1]})
		{
			spring->Step(13.0, .5, dt);
		}
		Dip.Step(12.0, .72, dt);
		Buckle[0].Step(9.0, .8, dt);
		Buckle[1].Step(9.0, .8, dt);
		PushX.Step(5.5, .85, dt);
		PushY.Step(5.5, .85, dt);
	}

	/** The way that somebody at this speed still needs to stand, with the legs of LegDrive in Core/Motion.h. */
	static double StopsIn(double speed)
	{
		const double v = std::min(speed, 900.0);
		if (v < 165.0)
		{
			return .066 * v;
		}
		if (v < 330.0)
		{
			return 10.9 + (v * v - 165.0 * 165.0) / 5000.0;
		}
		// The brake falls from 2500 at a jog to 650 at a sprint.
		const double fast = std::min(v, 620.0);
		return 27.2 - (fast - 330.0) / 6.379 + 113.2 * std::log(2500.0 / (4605.2 - 6.379 * fast)) + (v * v - fast * fast) / 1300.0;
	}

	/** Whoever stops out of a run leaves the stride: the weight stays behind the feet until they have caught it. */
	void Brake(const GaitInput& in, bool afoot, double flat, double crouch, double dt)
	{
		const Vec3 dir = flat > 1.0 ? Vec3{in.Velocity.x / flat, in.Velocity.y / flat, 0} : StopWay;
		const double against = -Dot(Push, dir), size = Length(Push);
		if (!Braking && Going && afoot && flat > 230.0 && crouch < .3 && in.Limp < .3 && against > 500.0 && against > .85 * size)
		{
			Braking = true;
			StopWay = dir;
			Haste = flat;
			for (Foot& foot : Feet)
			{
				foot.Seconds = foot.Swing ? .24 : 0.0;
			}
		}
		else if (Braking && (!afoot || flat < 12.0 || Dot(dir, StopWay) < .7 || (flat > 60.0 && against < 150.0)))
		{
			Braking = false;
			if (afoot && flat < 60.0)
			{
				ChestBow.V += 55.0 * Stopped.X * Yawed(StopWay, -in.YawDeg).x; // the weight comes forward over the front leg
			}
		}
		Stopped.Step(Braking ? Ramp(Haste, 180, 560) * Ramp(flat, 60, 380) : 0.0, Braking ? Lerp(12.0, 20.0, Ramp(flat, 200, 400)) : 10.0, dt);
		StopAt = in.Position + StopWay * StopsIn(flat);
	}

	/** Where a foot of somebody who brakes should come down in so many seconds: where it will stand in the end, or as near as the leg reaches. */
	Vec3 BrakesAt(int side, const GaitInput& in, double flat, double seconds, double& yaw) const
	{
		const Vec3 place = StopAt + Yawed(StandingAt(side, in.Hold, 0.0, yaw), in.YawDeg);
		const double covered = std::min(flat * seconds * (1.0 - .9 * seconds * 1.0), StopsIn(flat));
		const double wanted = Dot(place - in.Position, StopWay), most = covered + 34.0 + 13.0 * Stopped.X;
		return place + StopWay * std::min(most - wanted, 0.0);
	}

	/** One foot is planted far ahead and stays there, the other one takes a shorter step, and the first comes after if it has to. */
	template <typename Ground>
	void StopOn(Foot& foot, int side, const GaitInput& in, double flat, double crouch, double dt, const Ground& ground)
	{
		if (foot.Swing)
		{
			foot.Seconds = foot.Seconds <= 0.0 ? .24 : foot.Seconds;
			Carry(foot, side, in, foot.Done + dt / foot.Seconds, -1.0, crouch, dt, ground);
			return;
		}
		const Foot& other = Feet[1 - side];
		const double behind = Dot(in.Position - foot.At, StopWay), others = Dot(in.Position - other.At, StopWay);
		Stand(foot, .3, behind, Dot(in.Position - foot.At, Yawed({1, 0, 0}, foot.Yaw)), crouch, dt);
		double yaw = 0.0;
		const Vec3 place = BrakesAt(side, in, flat, .2, yaw);
		const double off = Dot(place - foot.At, StopWay);
		double othersYaw = 0.0;
		const double rest = Dot(BrakesAt(1 - side, in, flat, .2, othersYaw) - other.At, StopWay);
		const bool caught = !other.Swing && other.Down > .02 && (off >= rest || behind > others + 25.0);
		if ((caught && off > 14.0 && behind > -8.0) || behind > 58.0)
		{
			Lift(foot, 0.0, Lerp(.17, .22, Ramp(off, 20, 70)));
		}
	}

	/** A twisted foot, in cm out of place. The hips take up the first 50 degrees of a turn, and give them back when it stops. */
	double TurnCost(double degrees) const { return .35 * (1.0 - Ramp(Spin, 15, 45)) * degrees; }
	static double Fraction(double v) { return v - std::floor(v); }
	/** The hurt leg is stood on for a shorter time, and the other one comes down early to relieve it. */
	static bool Hurt(int side, const GaitInput& in) { return in.Limp > 0.0 && (in.LimpSide < 0.0 ? 0 : 1) == side; }
	double DutyOf(int side, const GaitInput& in) const { return Now.Duty * (in.Limp <= 0.0 ? 1.0 : Hurt(side, in) ? 1.0 - .30 * in.Limp : 1.0 + .16 * in.Limp); }
	double Lands(int side, const GaitInput& in) const
	{
		const double early = .11 * in.Limp * (1.0 - Now.Sprint);
		return side == 1 ? (Hurt(0, in) ? 1.0 - early : 0.0) : .5 - (Hurt(1, in) ? early : 0.0);
	}

	/** Whoever keeps their head level over a gun lifts the heel of a foot behind them instead of sinking down to it. */
	double HeelUp(double rear) const { return 58.0 * Ramp(rear, 12, 50) * Level; }

	/** A foot on the ground: rolls from the heel over the ball. Its place does not change. */
	void Stand(Foot& foot, double share, double behind, double rear, double crouch, double dt)
	{
		foot.Fly = share;
		const double walk = 1.0 - Now.Run, back = Ramp(-Forwards, .3, 1.0);
		double pitch = 0.0;
		if (Going)
		{
			const double off = Lerp(Lerp(.55, .42, Now.Run), .3, Now.Sprint), rise = Lerp(Lerp(46, 58, Now.Run), 64, Now.Sprint) * (1.0 - .4 * crouch);
			pitch = rise * std::pow(Ramp(share, off, 1.02), 1.35) * (1.0 - back) + 22.0 * back * (1.0 - Smooth(share / .3));
			pitch *= Moving.X;
			pitch -= 17.0 * walk * (1.0 - Ramp(std::fabs(Slope), .1, .3)) * (1.0 - crouch) * (1.0 - back) * std::max(Forwards, 0.0) * (1.0 - Smooth(share / .16));
		}
		else if (Braking)
		{
			pitch = -16.0 * Stopped.X * std::max(Forwards, 0.0) * (1.0 - Smooth(foot.Down / .09)); // the heel digs in
		}
		else
		{
			const Foot& other = Feet[&foot == &Feet[0] ? 1 : 0];
			pitch = 52.0 * Smooth(crouch * 1.6 - .6) * Ramp(Dot(other.At - foot.At, Yawed({1, 0, 0}, LastYaw)), 15, 60); // on one knee, up on the toes
		}
		if (!Going || Forwards > .3)
		{
			pitch = std::max(pitch, 62.0 * Ramp(behind, 34, 72)); // far behind, only the toes still reach the ground
		}
		if (Going)
		{
			pitch = std::max(pitch, HeelUp(rear));
		}
		foot.Pitch += (pitch - foot.Pitch) * (1.0 - std::exp(-(Going || Braking || behind > 34.0 ? 38.0 : 12.0) * dt));
	}

	/** A foot in the air. Done runs from 0 to 1, share is the place in the stride or -1 for a single step. */
	template <typename Ground>
	void Carry(Foot& foot, int side, const GaitInput& in, double done, double share, double crouch, double dt, const Ground& ground)
	{
		foot.Done = std::min(done, 1.0);
		const double flat = std::hypot(in.Velocity.x, in.Velocity.y), s = side == 0 ? -1.0 : 1.0, t = foot.Done;
		Vec3 target;
		double yaw = 0.0;
		if (share >= 0.0)
		{
			// Where the hip will be when the foot comes down, and half of what the body will cover while it stands.
			const double duty = DutyOf(side, in), left = (1.0 - share) * (1.0 - duty) * Now.Length;
			const double soon = std::min((1.0 - t) * .5 / std::max(foot.Pace, 1.0), .15); // whoever changes direction steps where they will be going
			const Vec3 later = in.Velocity + (Push - in.Velocity * (Dot(Push, in.Velocity) / (flat * flat))) * soon;
			const Vec3 dir = Normalized({later.x, later.y, 0}, {in.Velocity.x / flat, in.Velocity.y / flat, 0});
			const double narrow = Lerp(Lerp(8.5, 6.0, Now.Run), 4.0, Now.Sprint) + 4.0 * crouch + 3.0 * in.Limp;
			const double before = Lerp(Lerp(Lerp(.46, .36, Now.Run), .29, Now.Sprint), .5, Level * (1.0 - std::max(Forwards, 0.0)));
			target = in.Position + dir * (left + Now.Length * Now.Duty * before) + Yawed({0, narrow * s, 0}, in.YawDeg + HipYaw.X) + Yawed({-6.0 * Level, Aside + Under.y * Bound * in.Hold, 0}, in.YawDeg); // under the hips, which a gun in front pushes back
			yaw = in.YawDeg + HipYaw.X * 1.15 + 6.0 * s * (1.0 - Now.Sprint);
		}
		else if (Braking)
		{
			target = BrakesAt(side, in, flat, (1.0 - t) * foot.Seconds, yaw);
			yaw += in.YawDeg;
		}
		else
		{
			target = in.Position + Yawed(StandingAt(side, in.Hold, crouch, yaw) + Vec3{PushX.X * 1.5, PushY.X * 1.5, 0}, in.YawDeg);
			yaw += in.YawDeg;
		}
		if (t < (Braking || Length(Push) > 600.0 ? .8 : .6))
		{
			// The ball and the heel look for the ground, and the higher one gets the weight: on a stair the heel hangs over.
			const Vec3 toe = Yawed({14, 0, 0}, yaw), heel = Yawed({-4, 0, 0}, yaw);
			const GroundPoint front = ground(target.x + toe.x, target.y + toe.y, in.Position.z), rear = ground(target.x + heel.x, target.y + heel.y, in.Position.z);
			const double plane = std::hypot(front.Normal.x, front.Normal.y) / std::max(front.Normal.z, .2) * 18.0; // what a mere slope explains
			foot.Stair = std::fabs(front.Z - rear.Z) > plane + 7.0;
			const double high = foot.Stair ? std::max(front.Z, rear.Z) : (front.Z * 4.0 + rear.Z * 14.0) / 18.0;
			const Vec3 onto = foot.Stair && front.Z > rear.Z ? toe * .35 : Vec3{}; // a whole ball of the foot on the next tread
			// Another wish halfway through the step bends the way of the foot, it does not break it.
			const double take = foot.Aimed ? 1.0 - std::exp(-20.0 * dt) : 1.0;
			foot.Aimed = true;
			foot.Goal = {Lerp(foot.Goal.x, target.x + onto.x, take), Lerp(foot.Goal.y, target.y + onto.y, take), MoveTowards(foot.Goal.z, high, 420.0 * dt)};
			foot.GoalNormal = foot.Stair ? Vec3{0, 0, 1} : front.Normal;
			foot.Height = high;
		}
		else
		{
			foot.Goal.z = MoveTowards(foot.Goal.z, foot.Height, 420.0 * dt);
		}
		if (share >= 0.0)
		{
			// Whoever brakes puts the foot down earlier than they meant to.
			const Vec3 far{foot.Goal.x - in.Position.x, foot.Goal.y - in.Position.y, 0};
			const double most = 43.0 + flat * (1.0 - t) / std::max(foot.Pace, .5), size = Length(far);
			if (size > most)
			{
				foot.Goal.x = in.Position.x + far.x * most / size;
				foot.Goal.y = in.Position.y + far.y * most / size;
			}
		}
		target = foot.Goal;
		const Vec3 normal = foot.GoalNormal;
		const bool step = foot.Stair;

		const double along = Lerp(Smooth(t), t, .12), climb = target.z - foot.From.z;
		foot.At = foot.From + (target - foot.From) * along;
		foot.At.z = foot.From.z + climb * (climb > 0.0 ? Smooth(t * 1.7) : Smooth((t - .3) / .7));
		const double run = share >= 0.0 ? Now.Run : 0.0, sprint = share >= 0.0 ? Now.Sprint : 0.0;
		const double reach = std::hypot(target.x - foot.From.x, target.y - foot.From.y);
		const double height = share >= 0.0 ? Lerp(Lerp(3.5, 13.0, run), 27.0, sprint) * Lerp(.6, 1.0, std::max(Forwards, 0.0)) + 1.5 * crouch : 2.0 + .10 * std::min(reach, 60.0);
		foot.Lift = t < .1 ? height : foot.Lift + (height - foot.Lift) * (1.0 - std::exp(-16.0 * dt));
		foot.At.z += (foot.Lift + (step || std::fabs(climb) > 8.0 ? 4.0 : 0.0)) * std::pow(std::sin(Pi * std::pow(t, .85)), 1.3);
		foot.Normal = Normalized(foot.FromNormal * (1.0 - t) + normal * t);
		foot.Turned += Wrap(yaw - foot.FromYaw - foot.Turned) * (t > .05 ? 1.0 - std::exp(-(Braking ? 16.0 : 25.0) * dt) : 1.0); // the same way round, however far the body turns meanwhile
		foot.Yaw = foot.FromYaw + foot.Turned * Smooth(t * 1.15);

		// Toes trail behind the lifting heel, then come up in front so that they do not catch on anything.
		const double way = std::max(Forwards, 0.0), fast = share >= 0.0 ? 1.0 : .3;
		const double trail = Lerp(Lerp(52, 72, run), 96, sprint) * fast * way * (1.0 - .35 * crouch) + 14.0 * (1.0 - way);
		const double land = share >= 0.0 ? Lerp(Lerp(-19, -7, run), 3, sprint) * way * (1.0 - Ramp(-Slope, .1, .3)) * (1.0 - crouch) + 24.0 * Ramp(-Slope, .15, .5) * way + 22.0 * Ramp(-Forwards, .3, 1.0) : -16.0 * Stopped.X * way;
		const double on = share >= 0.0 ? std::max(land, HeelUp(Dot(in.Position - target, Yawed({1, 0, 0}, yaw)) + (1.0 - share) * (1.0 - DutyOf(side, in)) * Now.Length * Forwards)) : land;
		const double pitch = t < .28 ? Lerp(foot.FromPitch, std::max(trail, foot.FromPitch), Smooth(t / .28)) : Lerp(std::max(trail, foot.FromPitch), on, Smooth((t - .28) / Lerp(.5, .62, run)));
		const double held = pitch * (Hurt(side, in) ? 1.0 - .5 * in.Limp : 1.0);
		foot.Pitch = share >= 0.0 ? held : foot.Pitch + (held - foot.Pitch) * (1.0 - std::exp(-25.0 * dt)); // a stride that ends halfway
		if (t >= 1.0)
		{
			foot.At = target;
			foot.Swing = false;
			foot.Landed = Clamp(.25 + flat / 620.0, .15, 1.0) * (1.0 - .5 * crouch);
			foot.Fly = foot.Down = 0.0;
		}
	}

	/** In the air the legs hang a little bent, one before the other. */
	void Dangle(Foot& foot, int side, const GaitInput& in, double crouch, double dt)
	{
		const Vec3 hang = side == 0 ? Vec3{16, -10, 17} : Vec3{-13, 10, 11};
		const Vec3 place = in.Position + Yawed({hang.x, hang.y, hang.z * Ramp(std::fabs(in.Velocity.z), 0, 120) + 10.0 * crouch}, in.YawDeg);
		const Vec3 carried = foot.At + in.Velocity * dt;
		foot.At = carried + (place - carried) * (1.0 - std::exp(-11.0 * dt));
		foot.Yaw += Wrap(in.YawDeg + (side == 0 ? -6.0 : 10.0) - foot.Yaw) * (1.0 - std::exp(-11.0 * dt));
		foot.Pitch += ((side == 0 ? 8.0 : 34.0) - foot.Pitch) * (1.0 - std::exp(-10.0 * dt));
		foot.Normal = {0, 0, 1};
		foot.Swing = false;
	}

	// ------------------------------------------------------------ the whole body

	struct Sole
	{
		Vec3 Ankle, Toes;
		BoneFrame Frame;
	};
	/** A foot from its place on the ground: it turns over its toes, or on its heel. */
	static Sole SoleAt(const Vec3& ground, const Vec3& normal, double yaw, double pitch)
	{
		const Vec3 ahead = Yawed({1, 0, 0}, yaw), right = Normalized(Cross(normal, ahead)), front = Cross(right, normal);
		const double pivot = pitch > 0.0 ? 15.0 : -5.0, c = std::cos(pitch * DegToRad), s = std::sin(pitch * DegToRad);
		const Vec3 x = front * c - normal * s, z = normal * c + front * s;
		const Vec3 ankle = ground + front * pivot - x * pivot + z * 8.0;
		return {ankle, ankle + x * 15.0 - z * 4.0, {ankle, x, right, z}};
	}

	/** Two bones from hip to ankle. Nearly straight, the knee gives way slowly instead of snapping. */
	static Vec3 Knee(const Vec3& hip, const Vec3& ankle, const Vec3& front, double thigh, double shin, Vec3& hinge)
	{
		constexpr double Easy = .95;
		const Vec3 line = ankle - hip;
		const double full = thigh + shin, r = std::max(Length(line) / full, .2);
		const double bent = r < Easy ? r : Easy + (1.0 - Easy) * (1.0 - std::exp(-(r - Easy) / (1.0 - Easy))), stretch = r / bent;
		const double d = bent * full, x = (thigh * thigh - shin * shin + d * d) / (2.0 * d);
		const Vec3 along = Normalized(line, {0, 0, -1}), out = Normalized(front - along * Dot(front, along), {1, 0, 0});
		hinge = Cross(out, along) ;
		return hip + along * (x * stretch) + out * std::sqrt(std::max(thigh * thigh - x * x, 0.0));
	}

	void Solve(BodyBones& b, const BodyPose& pose, const GaitInput& in, double dt)
	{
		const double crouch = pose.Lean.Posture.Crouch, sit = pose.Lean.Posture.Down, up = 1.0 - sit;
		const double go = Moving.X * up, run = Now.Run * go, sprint = Now.Sprint * go, lean = pose.Lean.AngleDeg, hold = in.Hold;
		// All guns are drawn at one height, so whoever holds one brings their eyes to it, tall or short.
		const double stature = in.Stature * (1.0 - hold);
		const double turn = 2.0 * Pi, right = std::cos(turn * (Cycle + .02)); // 1 with the right leg in front, -1 with the left
		const double stand = std::cos(turn * (Cycle - Now.Duty * .5));        // 1 over the right foot, -1 over the left
		const double twice = std::cos(2.0 * turn * (Cycle - Now.Duty * .5));   // 1 over either foot
		const double breath = std::sin(turn * Breath), deep = Lerp(.5, 1.7, Tired);
		const double idle = (1.0 - go) * up * (1.0 - .6 * crouch);
		const double shift = (std::sin(Time * .47) + .6 * std::sin(Time * .29 + 1.7)) * Handed; // from one leg to the other and back
		const double limp = in.Limp * up, bad = in.LimpSide < 0.0 ? -1.0 : 1.0;
		const double onBad = limp * go * Ramp(stand * bad, -.1, .8);
		const Vec3 pull = Yawed(Pull, -in.YawDeg) * (1.0 / 1700.0);
		const double ahead = Clamp(pull.x, -1.0, 1.0), aside = Clamp(pull.y, -1.0, 1.0);
		const double ready = hold * (1.0 - std::max(sprint, in.Carry)), carry = hold * in.Carry;
		const double stance = Squared.Step(in.Stance * in.Shouldered, 9.0, dt) * ready, isosceles = std::max(stance, 0.0), bladed = std::max(-stance, 0.0);

		// Somebody who means to shoot leans into the gun: weight over the front foot, back round, shoulders up to the ears and
		// the head pushed out over the stock. Before the gun comes up it is half of that already.
		const double into = in.Shouldered * ready * up;

		// Somebody left-handed is the same person in a mirror. While the gun changes shoulders the trunk comes round through square.
		const double toGun = lean * Handed, corner = in.Corner * Handed; // positive on the side of the gun

		// How the trunk is held. The chest turns against the hips and stays quiet behind a gun.
		Tilt chest, hips, head;
		const double steady = 1.0 - .75 * std::max(ready, in.Aim);
		chest.Bow = Lerp(0.0, 3.0, ready) + 2.5 * go + 5.0 * run * Forwards + 10.0 * sprint + 7.5 * ahead * up + 1.4 * run * twice + 15.0 * crouch * (1.0 - sit)
			+ 7.0 * limp + 9.0 * sit - Lerp(.32, .22, ready) * pose.AimPitchDeg * (1.0 - .5 * sit) - .55 * breath * deep + ChestBow.X
			+ carry * go * (5.0 * run + 3.0 * sprint) + into * Lerp(10.0, 17.0, in.Aim) * (1.0 - .6 * crouch);
		chest.Roll = (2.4 * go * (1.0 - run) + 1.2 * run) * stand * steady + 8.0 * aside * up + 6.0 * onBad * bad + .8 * idle * shift + ChestRoll.X;
		chest.Yaw = (17.0 * ready * (1.0 - .35 * sit) + 9.0 * bladed - 14.0 * isosceles) * Handed + (Lerp(5.0, 9.0, Now.Run) + 3.0 * sprint) * go * right * Lerp(.28, 1.0, steady) * (1.0 + .35 * carry) + ChestYaw.X;
		const double twisted = Wrap(Feet[0].Yaw + Wrap(Feet[1].Yaw - Feet[0].Yaw) * .5 - in.YawDeg - Lerp(1, 16.5 * Handed, hold)), turned = Clamp(twisted, -50.0, 50.0) * (1.0 - Ramp(std::fabs(twisted), 110, 180));
		hips.Yaw = 15.0 * ready * Handed + HipYaw.X * go * .8 + turned * .45 * (1.0 - go) * up - (Lerp(5.0, 7.5, Now.Run) + 4.0 * sprint) * go * right * Forwards;
		// Somebody who kneels bows, and with the chest turned right that takes the ribs and the belly out to the left, 5 cm at
		// the waist. At a left corner the chest turns the other way and the front knee comes in, so that they stay behind it as
		// they do at a right one. The feet stay where they are.
		const double tucked = std::max(AtLeft.Step(corner < 0.0 ? 1.0 : 0.0, 14.0, dt), Ramp(-toGun, 0, 14)) * crouch * ready * (1.0 - go) * up;
		chest.Yaw -= 22.0 * tucked * Handed;
		hips.Yaw -= 10.0 * tucked * Handed;
		hips.Roll = -(Lerp(3.2, 4.0, Now.Run) * go * stand) * (1.0 - .6 * crouch) - 2.2 * idle * shift - 5.0 * onBad * bad + (Buckle[1].X - Buckle[0].X) * 11.0;
		hips.Bow = .42 * chest.Bow + 3.0 * run - 16.0 * sit;
		chest.Yaw += (hips.Yaw - 15.0 * ready * Handed) * .22;
		const double square = 1.0 - (1.0 - in.Shouldered) * std::max({AtEdge.Step(corner < 0.0 ? 1.0 : .6 * corner, 14.0, dt), Ramp(-toGun, 0, 14), .6 * Ramp(toGun, 0, 14)}); // 1 with the gun in the shoulder as it should be
		// Seen from outside, the chest squares up behind a stock and moves over to the left under the head, so that the butt
		// stands between collarbone and shoulder and not at the throat, and the head has to tip less to reach the sights.
		const double cheek = in.Shouldered * in.Aim * ready * (1.0 - isosceles), pocket = cheek * square;
		head.Bow = -Lerp(.85, .6, ready) * pose.AimPitchDeg + 3.0 * in.Aim + into * Lerp(6.0, 10.0, in.Aim) + .5 * breath * deep * .3 + HeadBow.X;
		head.Roll = ((7.0 + 9.0 * square * ready) * in.Aim * (1.0 - .85 * isosceles) - 10.5 * pocket) * Handed + HeadRoll.X;
		head.Yaw = 2.0 * in.Aim * Handed;

		// Where the head goes: with the aim, and a little with every step. Over a gun it stays level, because the player
		// looks from there: what hides these eyes from others has to hide the others from the player.
		const double low = RootZ.X - in.Position.z;
		const double wave = (1.5 * (1.0 - Now.Run) - 3.4 * Now.Run - .6 * Now.Sprint) * go * twice * (1.0 - .4 * crouch) * (1.0 - .85 * ready);
		const double sag = (Lerp(1.0, 2.8, sprint) * up * (1.0 - crouch) + (1.2 + 2.2 * Now.Run + 1.8 * Now.Sprint) * go * (1.0 - .5 * crouch)) * (1.0 - ready) + 2.4 * limp * up;
		double height = low + wave - sag - 3.6 * onBad + .25 * breath * deep * up + (Dip.X < 0.0 ? Dip.X : Dip.X * .3) * up + stature * (1.0 - .5 * crouch) * up;
		height -= (Buckle[0].X + Buckle[1].X) * 5.0 * up;
		const Vec3 eye = pose.AimPoint({0, 0, 165});
		Vec3 centre = eye + Vec3{3.0 * in.Aim + 2.5 * ahead * up + (2.0 + 2.0 * carry) * sprint + 7.0 * carry * go * run, (.9 * go * stand + .7 * idle * shift) * steady + 2.0 * onBad * bad, height};
		// The stock runs along the right cheek and not into the mouth. Before it comes up he already stands to its left, see ShoulderedHold.
		centre = centre - (pose.AimPoint({0, 1, 0}) - pose.AimPoint({})) * ((6.0 * pocket + 4.0 * (cheek - pocket) + 6.0 * in.Shouldered * (1.0 - in.Aim) * ready * (1.0 - isosceles)) * Handed);

		// Whoever brakes hard leans back against it and sinks into the knees.
		const Vec3 against = Yawed(StopWay, -in.YawDeg) * (Stopped.X * up * (1.0 - .4 * ready)); // less with the gun up, or the arms would not reach it
		chest.Bow -= 21.0 * against.x;
		chest.Roll -= 16.0 * against.y;
		hips.Bow -= 13.0 * against.x;
		hips.Roll -= 5.0 * against.y;
		head.Bow += 3.0 * against.x;
		const double heavy = Ramp(Haste, 330, 560);
		centre += against * (-5.0 * heavy * hold) + Vec3{0, 0, -11.0 * hold * (1.0 - .4 * ready) * heavy * Stopped.X * up};

		const Suffering pain = Hurting(in, sit);
		chest.Bow += pain.Chest.Bow;
		chest.Roll += pain.Chest.Roll;
		chest.Yaw += pain.Chest.Yaw;
		hips.Roll += pain.Hips.Roll;
		head.Bow += pain.Head.Bow;
		head.Roll += pain.Head.Roll;
		head.Yaw += pain.Head.Yaw;
		centre += pain.Shift;
		// Ribs and gun lean as one, the neck keeps the head a little more level, and the hips take two fifths of it: so do people
		// who were filmed looking round a corner. The waist bends for the rest.
		BoneFrame level = FrameOf(head, lean); // the head as if it leaned as far as the gun, to hang the ribs on
		b.Head = FrameOf(head, lean * .92);
		b.Chest = FrameOf(chest, lean);
		b.Pelvis = FrameOf(hips, lean * .4);
		const Vec3 neck{-1.5, 0, 150}, ribs{-2, 0, 114}, sacrum{-2, 0, 98};
		const double sway = (1.7 * go * (1.0 - .5 * run) * stand + 2.0 * idle * shift + 2.0 * onBad * bad);
		// Over a gun the head nods around its eyes, and the collar hides what that takes from the neck.
		const Vec3 nod = (Vec3{8, 0, 0} - level.Turn({8, 0, 0}) + pose.AimPoint({8, 0, 165}) - eye - Vec3{8, 0, 0}) * ready;
		const Vec3 kept = nod * std::min(1.0, 4.0 / std::max(Length(nod), 1e-9));
		// On the sights the chest comes up behind the stock and the head leans over it, so that the gun ends at a shoulder.
		// The hips hardly go with it, the feet none.
		// At a left corner, and leaning far to the left anywhere, the chest stays behind instead: there it would be the
		// first thing to be seen. To the right it goes less than half as far, so that neither side is much the better one to peek from.
		const double braced = square * in.Aim * ready * (1.0 - isosceles);
		const Vec3 brace = Vec3{-1.0, -7.0 * Handed, 4.0} * braced + Vec3{-1.0, 3.0 * Handed, -2.0} * pocket
			+ Vec3{-3.5 * (cheek - pocket) + .1 * pose.AimPitchDeg * cheek, 0, 0} // leaning or looking up and down, as far from the butt as when level
			+ Vec3{-5.5 + 4.5 * isosceles, 0, Lerp(6.0, 0.0, crouch)} * (into * Lerp(.8, 1.0, in.Aim)); // the neck goes out in front and disappears between the shoulders
		double slide = 0.0; // how far the hips have come down out of the ribs, under the shirt
		const auto hang = [&]
		{
			Pin(b.Head, {0, 0, 165}, centre + nod);
			Pin(level, {0, 0, 165}, centre + nod);
			Pin(b.Chest, neck, level.Point(neck) - kept + b.Chest.Turn(brace));
			// The spine bends evenly between ribs and hips, so the hips are where the chest and the tilt of both put them.
			Pin(b.Pelvis, sacrum, b.Chest.Point(ribs) - Normalized(b.Chest.Z + b.Pelvis.Z) * (ribs.z - sacrum.z + slide) + Vec3{0, sway, 0});
		};
		hang();

		// Feet into the body frame, and the body down to where both of its legs still reach.
		// Behind a stock the chest comes up, and the eyes stay at the height of somebody who stands straight: only a taller man
		// has his heels on the ground then, and his knees bent a little.
		const double tall = (2.4 + 3.4 * Ramp(toGun, 0, LeanPose::FullLeanDeg)) * hold * (1.0 - crouch) * up;
		const double leg = 42.1 + (stature + tall) * .5, calf = 42.2 + (stature + tall) * .5;
		Sole soles[2];
		double drop = 0.0;
		for (int i = 0; i < 2; ++i)
		{
			const Foot& foot = Feet[i];
			const double s = i == 0 ? -1.0 : 1.0;
			Vec3 at = Yawed(foot.At - in.Position, -in.YawDeg);
			const Vec3 normal = Yawed(foot.Normal, -in.YawDeg);
			soles[i] = SoleAt(at, normal, foot.Yaw - in.YawDeg, foot.Pitch);
			if (sit > 0.0)
			{
				// On the floor the hurt leg lies straight and the other is drawn up.
				const bool straight = Hurt(i, in) || (in.Limp <= 0.0 && i == 1);
				const double room = pose.LegRoom, shuffle = 5.0 * Moving.X * std::sin(turn * Cycle) * s;
				const Vec3 out = Vec3{straight ? Lerp(26, 76, room) : Lerp(20, 36, room) + shuffle, (straight ? 15.0 : 17.0) * s, 0} + (straight ? pain.Bad : pain.Good) * room;
				const double turnedOut = (straight ? 24.0 : 8.0) * s + (straight ? pain.Bad.y * 3.0 : 0.0);
				// Both keep touching the floor on the way. The shot one gives way first: the heel comes up, then it slides out in
				// front. The good one bears the weight and folds, and is drawn in when the seat is down.
				const double t = straight ? Smooth((sit - .36) / .64) : Smooth((sit - .66) / .34);
				const double yaw = foot.Yaw - in.YawDeg, lifted = straight ? 48.0 * Smooth(sit / .35) * (1.0 - Smooth((sit - .4) / .3)) : 18.0 * Smooth(sit / .45) * (1.0 - Smooth((sit - .6) / .3));
				const double pitched = foot.Pitch * (1.0 - t) + (straight ? -72.0 * room * Smooth((sit - .6) / .4) : 0.0) + lifted;
				const Sole down = SoleAt(at * (1.0 - t) + out * t, normal, yaw + Wrap(turnedOut - yaw) * t, pitched);
				soles[i] = down;
			}
			const Vec3 hip = b.Pelvis.Point({0, 9.0 * s, 92});
			Vec3 gap = soles[i].Ankle - hip;
			const double full = (leg + calf) * (foot.Swing ? 1.03 : Lerp(.985, 1.0, ready * go));
			const double weight = foot.Swing ? std::max(Smooth(foot.Done * 2.0 - 1.0), 1.0 - Smooth(foot.Done * Lerp(3.0, 5.0, Level))) : 1.0;
			if (ready > 0.0 && sit <= 0.0)
			{
				// Starting, stopping and turning round leave a foot far off. What the waist cannot give then, the heel does.
				const double most = std::sqrt(std::max(full * full - gap.x * gap.x - gap.y * gap.y, 400.0));
				const double lack = std::max(-gap.z - most - Lerp(9.0, WaistGives, go), 0.0) * weight * ready, base = std::max(foot.Pitch, 0.0) * DegToRad;
				if (lack > 0.0 && base < 1.0)
				{
					// The ankle turns over the toes on a radius of 17 cm, and lies 28 degrees up on it with a flat sole.
					const double high = 17.0 * std::sin(base + .49), room = 16.95 - high;
					const double raised = std::asin((high + room * (1.0 - std::exp(-1.3 * lack / room))) / 17.0) - .49 - base;
					soles[i] = SoleAt(at, normal, foot.Yaw - in.YawDeg, foot.Pitch + raised * RadToDeg);
					gap = soles[i].Ankle - hip;
				}
			}
			if (foot.Swing && sit <= 0.0)
			{
				// In the air a foot only goes as far as the leg does.
				const double far = Length(gap), easy = .95 * (leg + calf), most = .045 * (leg + calf);
				if (far > easy)
				{
					const double less = (1.0 - (easy + most * (1.0 - std::exp(-(far - easy) / most))) / far) * (1.0 - .5 * Stopped.X) * (1.0 - Smooth((foot.Done - .8) / .2)) * Smooth(foot.Done * 5.0);
					const Vec3 back = gap * -less;
					soles[i].Ankle += back;
					soles[i].Toes += back;
					soles[i].Frame.Origin += back;
					gap += back;
				}
			}
			const double most = std::sqrt(std::max(full * full - gap.x * gap.x - gap.y * gap.y, 400.0));
			drop = std::max(drop, (-gap.z - most) * weight);
		}
		Drop.Step(std::min(drop, 12.0 + 7.0 * hold * std::max(Stopped.X, Ramp(Length(Push), 700, 1100))), 34.0, dt);
		// The waist gives way before the head does: the hips sink between two steps and the eyes stay where they look from.
		// Standing they are lower too: nobody waits for a fight on locked knees.
		constexpr double Loin = 10.0, Soft = 2.0;
		const double sink = Drop.X + (2.0 + 3.0 * (1.0 - go) * Clamp(1.0 - Drop.X / 5.0, 0.0, 1.0)) * ready * (1.0 - crouch), near = std::max(Soft - std::fabs(sink - Loin), 0.0);
		const double give = (std::min(sink, Loin) - near * near / (4.0 * Soft)) * ready * (1.0 - .5 * Stopped.X * heavy) - 1.8 * ready * (1.0 - go) * (1.0 - crouch);
		centre.z -= (sink - give) * up;
		slide = give * up / std::max(b.Chest.Z.z, .5);
		hang();

		for (int i = 0; i < 2; ++i)
		{
			const double s = i == 0 ? -1.0 : 1.0;
			const Vec3 hip = b.Pelvis.Point({0, 9.0 * s, 92});
			// Bones do not stretch. A foot that is still too far away comes off the ground, along the leg.
			const Vec3 reach = soles[i].Ankle - hip;
			const double far = Length(reach) / (leg + calf);
			if (far > 1.0)
			{
				const double most = 1.0 + .03 * (1.0 - std::exp(-(far - 1.0) / .03)), flat = std::hypot(reach.x, reach.y) / (leg + calf);
				Vec3 back = reach * (most / far - 1.0);
				if (!Feet[i].Swing && sit <= 0.0)
				{
					// One that stands is only raised. It does not slide.
					const double rise = -reach.z - std::sqrt(std::max(most * most - flat * flat, .04)) * (leg + calf), firm = (1.0 - Smooth((flat - .75) / .15)) * Smooth(Feet[i].Down / .12);
					back = back * (1.0 - firm) + Vec3{0, 0, std::max(rise, 0.0)} * firm;
				}
				soles[i].Ankle += back;
				soles[i].Toes += back;
				soles[i].Frame.Origin += back;
			}
			const Vec3 toeing = Yawed({1, 0, 0}, Feet[i].Yaw - in.YawDeg);
			const double rear = Ramp(soles[1 - i].Ankle.x - soles[i].Ankle.x, 15, 60);
			const double fell = Hurt(i, in) ? Smooth(sit / .4) * (1.0 - Smooth((sit - .55) / .45)) : 0.0; // the knee of the shot leg goes down to its side
			// Knees point between hips and toes, out when crouched, and up for someone on the floor.
			const Vec3 front = b.Pelvis.X * .5 + toeing * .6 + b.Pelvis.Y * (s * (.10 + Lerp(.16 - .5 * tucked, -.04, rear) * crouch * (1.0 - go) + .3 * sit + 1.1 * fell)) + Vec3{0, 0, 1.1 * sit * (1.0 - fell)}
				+ Vec3{0, 0, 1.2} * Dot(Normalized(soles[i].Ankle - hip), b.Pelvis.X) // up for a leg stretched forwards, down for one kicked back
				+ Vec3{0, 0, -4.0 * rear * Smooth(crouch * 2.0 - 1.0) * (1.0 - go) * into}; // and onto the floor for one who kneels to shoot
			b.Leg[i][0] = hip;
			b.Leg[i][1] = Knee(hip, soles[i].Ankle, front, leg, calf, b.LegRight[i]);
			b.Leg[i][2] = soles[i].Ankle;
			b.Leg[i][3] = soles[i].Toes;
			b.Foot[i] = soles[i].Frame;
			// The toes stay flat on the floor while the heel comes up, and straighten once the foot is off it.
			const double heel = std::asin(Clamp(-Dot(soles[i].Frame.X, Yawed(Feet[i].Normal, -in.YawDeg)), -1.0, 1.0)) * RadToDeg;
			b.ToeBend[i] = Clamp(heel, 0.0, 52.0) * (Feet[i].Swing ? 1.0 - Smooth(Feet[i].Done * 4.0) : 1.0);
		}
		b.Body = true;
		b.Shrug = into * Lerp(.8, 1.0, in.Aim);
		Swing(b, crouch, sit, go, run, sprint, breath * deep);
		for (int i = 0; i < 2; ++i)
		{
			const double s = i == 0 ? -1.0 : 1.0;
			b.Shoulder[i] += b.Chest.Turn(Vec3{2.5, -1.5 * s, 2.5} * braced + Vec3{1.0, -1.5 * s, 3.5} * pocket) * std::max(Handed * s, 0.0); // comes up to meet the stock
		}
		Nurse(b, in);
	}

	// ------------------------------------------------------------ hurt

	/** Whether the left hand is free to be pressed to the wound. */
	bool Presses(const GaitInput& in, double sitting, double speed) const
	{
		const bool trunk = Sore == Zone::Abdomen || Sore == Zone::Pelvis || Sore == Zone::Thorax;
		return in.Nurses && Hurts && SinceBusy > .7 && in.Aim < .3 && Sore != Zone::LeftArm && ((sitting > .85 && Propped.X < .5) || (trunk && in.Effort > .3 && speed < 120.0 && SoreFor > .35 && (SoreFor < 5.0 || in.Weak > .3)));
	}

	/** What pain does to somebody who is still awake. Nothing here holds still for longer than a breath. */
	struct Suffering
	{
		Tilt Chest, Hips, Head;
		Vec3 Shift, Good, Bad; // of the head, of the foot of the good leg and of the shot one
	};
	Suffering Hurting(const GaitInput& in, double sit) const
	{
		Suffering out;
		const double trunk = Hurts && SoreFor > .2 && sit < .5 ? Pressed.X : 0.0, much = std::max(sit, trunk);
		if (much <= 0.0 && Faint.X <= .001)
		{
			return out;
		}
		const double bad = in.LimpSide < 0.0 ? -1.0 : 1.0, calm = 1.0 - .8 * in.Aim, faint = Faint.X, down = Smooth(sit * 2.0 - 1.0);
		const double breath = std::sin(2.0 * Pi * Breath), shallow = Lerp(1.0, .6, Ramp(in.BloodLoss, .1, .4));
		// Going down: the hip of the leg that gives way drops to its side with the seat behind, the trunk bends over the good
		// leg, and then leans back onto the hand that catches him.
		const double going = 4.0 * sit * (1.0 - sit), caught = Propped.X * Ramp(sit, .45, .95);
		out.Chest.Roll += -15.0 * going * bad - 15.0 * caught;
		out.Chest.Bow += 25.0 * going - 13.0 * caught;
		out.Hips.Roll += 15.0 * going * bad - 4.0 * caught;
		out.Head.Bow += 9.0 * going + 6.0 * caught;
		out.Head.Roll += 7.0 * going * bad;
		out.Shift += Vec3{-5.0, 13.0 * bad, 0} * going + Vec3{-6.0, -9.0, -6.0} * caught;
		// Sitting: the weight goes over to one side and back, the head looks at the leg, at the way ahead, and rolls in pain.
		// Slow waves that never meet in the same way twice, so that it does not look like a machine.
		const double slow = std::sin(Time * .71) * .6 + std::sin(Time * .31 + 1.0) * .7, look = std::sin(Time * .53 + 2.0 + .8 * std::sin(Time * .23)) + .45 * std::sin(Time * 1.07);
		const double wave = Time * .93 + .8 + 1.1 * std::sin(Time * .37), some = .65 + .35 * std::sin(Time * .59 + .5);
		const double pang = std::pow(std::max(std::sin(wave), 0.0), 4.0) * some; // comes in waves
		const double tremble = (std::sin(Time * 57.0) + std::sin(Time * 71.0 + 1.0)) * (.08 + .16 * pang + .12 * Ramp(in.BloodLoss, .05, .3)) * (1.0 - .6 * faint);
		const double act = 1.4 * down * calm;
		out.Chest.Bow += act * (5.0 * breath * shallow + 10.0 * pang + 4.0 * slow + tremble);
		out.Chest.Roll += act * (8.5 * slow - 5.0 * pang * bad);
		out.Chest.Yaw += act * (6.0 * look);
		out.Hips.Roll += act * 5.0 * slow;
		out.Head.Bow += act * (5.0 + 18.0 * std::max(look, -.4) + 12.0 * pang - 3.0 * breath + tremble);
		out.Head.Yaw += act * (19.0 * look * bad);
		out.Head.Roll += act * (7.0 * slow + 9.0 * pang * bad);
		out.Shift += Vec3{-4.0 * pang - 1.8 * breath * shallow, 6.5 * slow, 2.0 * breath * shallow - 2.0 * pang} * act;
		// The good leg pushes against the floor now and then, the shot one only gets drawn along.
		const double push = std::pow(std::max(std::sin(wave - .45), 0.0), 3.0) * some;
		out.Good = Vec3{27.0 * push - 5.0, 0, 0} * (down * (1.0 - .8 * faint) * (1.0 - .5 * in.Aim));
		out.Bad = Vec3{2.0 * push + .1 * tremble, 2.0 * slow + .3 * tremble, 0} * down;
		// On his feet with a hole in the trunk: bent over it.
		out.Chest.Bow += trunk * calm * (24.0 + 3.0 * pang + 1.5 * breath);
		out.Head.Bow += trunk * calm * (4.0 + 4.0 * pang);
		out.Shift += Vec3{0, 0, -7.0} * (trunk * calm);
		// The senses go: the head sinks on the chest, gets caught once more, and sinks again.
		const double nod = faint * (.8 + .2 * std::sin(Time * 3.1)) * calm;
		out.Head.Bow += 30.0 * nod;
		out.Head.Roll += 12.0 * nod * bad;
		out.Chest.Bow += 11.0 * nod;
		out.Chest.Roll += (6.0 * std::sin(Time * 1.7) + 4.0 * bad) * nod;
		out.Shift += Vec3{1.0, 3.0 * std::sin(Time * 1.7), -4.0} * nod;
		return out;
	}

	/** Bends a free arm so that its wrist gets as near to a place as it reaches. */
	static void Reach(BodyBones& b, int side, const Vec3& place, double much)
	{
		const double s = side == 0 ? -1.0 : 1.0;
		const Vec3 shoulder = b.Shoulder[side], wrist = b.FreeHand[side].Origin * (1.0 - much) + place * much, line = wrist - shoulder;
		const double far = Clamp(Length(line), 14.0, 50.6);
		const Vec3 way = Normalized(line, {0, 0, -1}), out = b.Chest.Y * s - b.Chest.X * .35 - b.Chest.Z * .3;
		const double along = (far * far + 26.0 * 26.0 - 25.5 * 25.5) / (2.0 * far);
		const Vec3 bent = shoulder + way * along + Normalized(out - way * Dot(out, way), b.Chest.Y) * std::sqrt(std::max(26.0 * 26.0 - along * along, 0.0));
		b.FreeElbow[side] = bent;
		b.FreeHand[side] = Hanging(shoulder + way * far, bent, b.Chest);
	}

	/** The left hand on the wound, or on the floor to break the fall. */
	void Nurse(BodyBones& b, const GaitInput& in) const
	{
		const double prop = Propped.X * (1.0 - in.Aim);
		const double press = Smooth(Pressed.X) * (1.0 - .45 * Faint.X * Ramp(Faint.X, .5, 1.0)), much = std::max(press, prop);
		b.Off[0] = much;
		if (much <= .0)
		{
			return;
		}
		Vec3 wound = b.Chest.Point({13, 1, 112});
		if (Sore == Zone::LeftLeg || Sore == Zone::RightLeg)
		{
			const int leg = Sore == Zone::LeftLeg ? 0 : 1;
			const Vec3 thigh = b.Leg[leg][1] - b.Leg[leg][0];
			wound = b.Leg[leg][0] + thigh * .52 + Normalized(Cross(thigh, b.LegRight[leg]) * -1.0, {0, 0, 1}) * 0.0 + Vec3{0, 0, 10.5} + b.Chest.Y * -4.0;
		}
		else if (Sore == Zone::Thorax)
		{
			wound = b.Chest.Point({15, 4, 126});
		}
		else if (Sore == Zone::RightArm)
		{
			wound = b.Chest.Point({14, 12, 126});
		}
		const Vec3 floor{-34.0, -36.0, 5.0};
		const double on = Ramp(press, 0.0, .6);
		Reach(b, 0, floor * (1.0 - on) + wound * on, Smooth(much));
		LetHang(b);
	}

	/** Arms without a gun: they hang from the shoulders and swing against the legs. */
	void Swing(BodyBones& b, double crouch, double sit, double go, double run, double sprint, double breath)
	{
		for (int i = 0; i < 2; ++i)
		{
			const double s = i == 0 ? -1.0 : 1.0, wave = -std::cos(2.0 * Pi * (Cycle - .04)) * s, late = -std::cos(2.0 * Pi * (Cycle - .10)) * s;
			const double size = (19.0 + 10.0 * run + 13.0 * sprint) * go * (1.0 - .5 * crouch);
			const double swing = 3.0 - 7.0 * go + size * wave - 6.0 * run + 24.0 * crouch + 20.0 * sit + ArmJerk[i].X * .5 + .5 * breath;
			const double bend = 15.0 + 7.0 * go + (7.0 + 5.0 * run) * go * late + 58.0 * run + 8.0 * sprint + 32.0 * crouch * (1.0 - run) + 22.0 * sit + std::fabs(ArmJerk[i].X) * .6;
			const double out = 8.0 + 5.0 * run + 7.0 * crouch + 5.0 * sit;
			const auto down = [&](double forward, double away) { return Tilted({0, 0, -1}, {0, -forward, -away * s}); };
			const Vec3 upper = down(swing, out), lower = Yawed(down(swing + bend, out - 3.0), -s * (10.0 + 16.0 * run + 8.0 * crouch));
			b.Shoulder[i] = b.Chest.Point({0, 18.5 * s, 141});
			b.FreeElbow[i] = b.Shoulder[i] + b.Chest.Turn(upper) * 26.0;
			const Vec3 wrist = b.FreeElbow[i] + b.Chest.Turn(lower) * 25.5;
			b.FreeHand[i] = Hanging(wrist, b.FreeElbow[i], b.Chest);
		}
		b.Swinging = true;
		LetHang(b);
	}
	static BoneFrame Hanging(const Vec3& wrist, const Vec3& elbow, const BoneFrame& chest)
	{
		const Vec3 z = Normalized(elbow - wrist), y = Normalized(Cross(z, chest.X * .45 + chest.Z), chest.Y);
		return {wrist, Cross(y, z), y, z};
	}
	static void LetHang(BodyBones& b)
	{
		for (int i = 0; i < 2; ++i)
		{
			b.Elbow[i] = b.FreeElbow[i];
			b.Hand[i] = b.FreeHand[i];
			b.Wrist[i] = b.Hand[i].Origin;
			b.Palm[i] = b.Hand[i].Point({0, 0, -4});
		}
		b.Arms = true;
	}

	static BodyBones Mixed(const BodyBones& a, const BodyBones& b, double t)
	{
		if (t >= 1.0 || !a.Body)
		{
			return b;
		}
		BodyBones out = b;
		const auto mix = [t](Vec3& to, const Vec3& from, const Vec3& goal) { to = from * (1.0 - t) + goal * t; };
		out.Head = BoneFrame::Mix(a.Head, b.Head, t, {0, 0, 165});
		out.Chest = BoneFrame::Mix(a.Chest, b.Chest, t, {0, 0, 128});
		out.Pelvis = BoneFrame::Mix(a.Pelvis, b.Pelvis, t, {0, 0, 95});
		for (int i = 0; i < 2; ++i)
		{
			mix(out.Shoulder[i], a.Shoulder[i], b.Shoulder[i]);
			mix(out.FreeElbow[i], a.FreeElbow[i], b.FreeElbow[i]);
			out.FreeHand[i] = BoneFrame::Mix(a.FreeHand[i], b.FreeHand[i], t);
			for (int j = 0; j < 4; ++j)
			{
				mix(out.Leg[i][j], a.Leg[i][j], b.Leg[i][j]);
			}
			out.LegRight[i] = Normalized(a.LegRight[i] * (1.0 - t) + b.LegRight[i] * t, b.LegRight[i]);
			out.Foot[i] = BoneFrame::Mix(a.Foot[i], b.Foot[i], t);
		}
		for (int i = 0; i < 2; ++i)
		{
			out.Off[i] = Lerp(a.Off[i], b.Off[i], t);
		}
		LetHang(out);
		return out;
	}

	// ------------------------------------------------------------ falling
	// Joints as points with weight, held together by their bones. Muscles let go within half a second.

	enum Joint { Skull, ShoulderL, ShoulderR, Waist, HipL, HipR, ElbowL, ElbowR, WristL, WristR, KneeL, KneeR, AnkleL, AnkleR, ToesL, ToesR, Joints };
	struct Point
	{
		Vec3 At, Was;
		GroundPoint Under;
		bool Touching = false;
	};
	struct Bond
	{
		int A, B;
		double Least, Most;
	};
	static constexpr double Tick = 1.0 / 120.0;

	/** The joints of a pose in the world. */
	static void Gather(const BodyBones& b, const GaitInput& in, Vec3 (&out)[Joints])
	{
		Vec3 local[Joints];
		local[Skull] = b.Head.Point({0, 0, 166});
		local[Waist] = (b.Chest.Point({0, 0, 105}) + b.Pelvis.Point({0, 0, 105})) * .5;
		for (int i = 0; i < 2; ++i)
		{
			local[ShoulderL + i] = b.Shoulder[i];
			local[ElbowL + i] = b.Elbow[i];
			local[WristL + i] = b.Wrist[i];
			local[HipL + i] = b.Leg[i][0];
			local[KneeL + i] = b.Leg[i][1];
			local[AnkleL + i] = b.Leg[i][2];
			local[ToesL + i] = b.Leg[i][3];
		}
		for (int i = 0; i < Joints; ++i)
		{
			out[i] = in.Position + Yawed(local[i], in.YawDeg);
		}
	}

	void Remember(const BodyBones& bones, const GaitInput& in, double dt)
	{
		Before = bones;
		Vec3 now[Joints];
		Gather(bones, in, now);
		for (int i = 0; i < Joints; ++i)
		{
			// The speed of each joint over the last frames, so that a runner's legs keep going as they fall.
			const Vec3 speed = Known ? (now[i] - Trail[i]) * (1.0 / dt) : in.Velocity;
			Rates[i] += (speed - Rates[i]) * (1.0 - std::exp(-30.0 * dt));
			Trail[i] = now[i];
		}
		Known = true;
	}

	void Fall(const BodyBones& shown, const GaitInput& in, double dt)
	{
		Fallen = true;
		Asleep = false;
		Falling = Owed = Still = Grounded = OnFloor = Loose = 0.0;
		Clutch = 1.0;
		Grips = in.Grip;
		Lies = {};
		Down = 0.0;
		if (!Known)
		{
			Remember(Before, in, dt);
		}
		if (shown.Arms && shown.Body)
		{
			// The hands were on a gun, which this class knows nothing about: they let go of it from there.
			Vec3 now[Joints];
			Gather(shown, in, now);
			for (int i = 0; i < 2; ++i)
			{
				Before.Shoulder[i] = shown.Shoulder[i];
				Before.FreeElbow[i] = shown.Elbow[i];
				Before.FreeHand[i] = shown.Hand[i];
				Before.FreeHand[i].Origin = shown.Wrist[i];
				for (const int joint : {static_cast<int>(ShoulderL) + i, static_cast<int>(ElbowL) + i, static_cast<int>(WristL) + i})
				{
					Trail[joint] = now[joint];
					Rates[joint] = Rates[Waist];
				}
			}
		}
		const Vec3 blow = Yawed(SinceBlow < .25 ? Blow.Way : Vec3{}, in.YawDeg);
		for (int i = 0; i < Joints; ++i)
		{
			Heavy[i] = {Trail[i], {}, {in.Position.z, {0, 0, 1}}, false};
			Vec3 speed = Rates[i];
			const double fast = Length(speed);
			speed = speed * (.85 * std::min(fast, 700.0) / std::max(fast, 1.0));
			// The upper body is thrown along with the bullet far less than films show, but it is not nothing.
			const double share = i <= ShoulderR ? 60.0 : i <= HipR ? 35.0 : i <= WristR ? 60.0 : 10.0;
			speed += Vec3{blow.x, blow.y, 0} * share;
			Heavy[i].Was = Heavy[i].At - speed * Tick;
		}
		// Nobody falls straight: one knee goes first, and the weight goes over to that side.
		const bool shotLeg = SinceBlow < .25 && (Blow.Where == Zone::LeftLeg || Blow.Where == Zone::RightLeg);
		const int first = shotLeg ? (Blow.Where == Zone::LeftLeg ? 0 : 1) : Fraction(Time * 7.13 + Cycle) < .5 ? 0 : 1;
		const double s = first == 0 ? -1.0 : 1.0;
		Side = s;
		// Some end up on their back, most on a side or half on the front, nearly all with a knee drawn up.
		const double chance = Fraction(Time * 3.77 + Cycle * 1.61 + in.YawDeg * .0137 + blow.x * 5.3 + blow.y * 3.1 + 20.0);
		Facing = chance < .28 ? 1.0 : chance < .74 ? .15 : -.60;
		Upper = Side < 0.0 ? 1 : 0;
		Drawn = Fraction(chance * 7.0) < .2 ? 0.0 : Lerp(.6, 1.05, Fraction(chance * 13.0));
		const Vec3 front = Yawed({1, 0, 0}, in.YawDeg), side = Yawed({0, s, 0}, in.YawDeg);
		const bool low = (Heavy[HipL].At.z + Heavy[HipR].At.z) * .5 < in.Position.z + 32.0;
		First = first;
		Seated = low;
		Lies = low ? Normalized(front * -1.0 + side * .5) : Lies;
		for (int i = 0; i < 2; ++i)
		{
			KneeWas[i] = Yawed(Heavy[KneeL + i].At - in.Position, -in.YawDeg);
			Kneeward[i] = Yawed(Heavy[KneeL + i].At - (Heavy[HipL + i].At + Heavy[AnkleL + i].At) * .5, -in.YawDeg);
		}
		Heavy[KneeL + first].Was += (front * -45.0 - side * 15.0) * Tick;
		Heavy[KneeL + 1 - first].Was += front * (-20.0 * Tick);
		// Muscles let go one after the other, only a hit in the head cuts them all at once. A runner has no legs to stand on.
		const bool cut = SinceBlow < .25 && (Blow.Where == Zone::Head || Blow.Where == Zone::Neck);
		const double pace = Length(Rates[Waist]), vary = Fraction(chance * 23.0);
		Yields = cut ? .46 : Lerp(Lerp(.78, 1.0, vary), .60, Ramp(pace, 150, 450));
		Tone = cut ? .10 : .42;
		Clutch = cut ? 0.0 : 1.0;
		Swift = Ramp(pace, 150, 450);
		// He goes the way he was shoved, or on the way he ran.
		Goes = Vec3{blow.x, blow.y, 0} * .8 + Vec3{Rates[Waist].x, Rates[Waist].y, 0} * .005 + side * .25;
		Goes = Goes * (1.0 / std::max(Length(Goes), 1.0));

		for (const int upper : {static_cast<int>(Skull), static_cast<int>(ShoulderL), static_cast<int>(ShoulderR)})
		{
			Heavy[upper].Was += side * (-38.0 * Tick) - front * ((low ? -135.0 : Length(blow) > .2 ? 0.0 : 30.0) * Tick);
		}
	}

	template <typename Ground>
	void Tumble(const GaitInput& in, double dt, const Ground& ground)
	{
		Owed += dt;
		if (Asleep)
		{
			return;
		}
		for (int k = 0; k < 3; ++k)
		{
			NextLook = (NextLook + 1) % Joints;
			Point& p = Heavy[NextLook];
			const double was = p.Under.Z;
			p.Under = ground(p.At.x, p.At.y, std::min(p.At.z, in.Position.z + 60.0));
			p.Under.Z = Falling > .3 ? std::min(p.Under.Z, was + (NextLook <= HipR ? 8.0 : 1e9)) : p.Under.Z; // the edge of a stair lifts who rolls onto it, it does not throw them
		}
		if (Falling <= 0.0)
		{
			for (Point& p : Heavy)
			{
				p.Under = Heavy[NextLook].Under;
				p.Under.Z = std::max(p.Under.Z, in.Position.z - 5.0);
			}
		}
		Grips = in.Grip;
		int ticks = 0;
		while (Owed >= Tick && ticks++ < 12)
		{
			Owed -= Tick;
			Falling += Tick;
			Loose += Tick * (Falling < Yields ? .95 : 1.0); // the clock of a body that nothing holds up any more
			TickHeap();
		}
		Owed = std::min(Owed, Tick);
		if (Still >= 1.0 || Falling > 6.0)
		{
			Asleep = true;
		}
	}

	double Above(int joint) const { return Heavy[joint].At.z - Heavy[joint].Under.Z; }

	void TickHeap()
	{
		static constexpr double Weight[Joints] = {.55, .32, .32, .25, .28, .28, 1.2, 1.2, 1.8, 1.8, .7, .7, 1.1, 1.1, 2.2, 2.2}; // light ones move more
		static constexpr double Radius[Joints] = {10, 10.5, 10.5, 12, 11.8, 11.8, 5.2, 5.2, 4, 4, 7.2, 7.2, 5.8, 5.8, 4, 4};
		static constexpr Bond Bonds[] = {
			{ShoulderL, ShoulderR, 37, 37}, {ShoulderL, Waist, 40.5, 40.5}, {ShoulderR, Waist, 40.5, 40.5}, {HipL, HipR, 18, 18}, {HipL, Waist, 15.8, 15.8}, {HipR, Waist, 15.8, 15.8},
			{Skull, ShoulderL, 27, 34}, {Skull, ShoulderR, 27, 34}, {Skull, Waist, 50, 61.5},
			{ShoulderL, HipL, 42, 51}, {ShoulderR, HipR, 42, 51}, {ShoulderL, HipR, 46, 58.5}, {ShoulderR, HipL, 46, 58.5},
			{ShoulderL, ElbowL, 26, 26}, {ShoulderR, ElbowR, 26, 26}, {ElbowL, WristL, 25.5, 25.5}, {ElbowR, WristR, 25.5, 25.5}, {ShoulderL, WristL, 27, 50.6}, {ShoulderR, WristR, 27, 50.6},
			{HipL, KneeL, 42.1, 42.1}, {HipR, KneeR, 42.1, 42.1}, {KneeL, AnkleL, 42.2, 42.2}, {KneeR, AnkleR, 42.2, 42.2}, {HipL, AnkleL, 30, 83.4}, {HipR, AnkleR, 30, 83.4},
			{AnkleL, ToesL, 15.5, 15.5}, {AnkleR, ToesR, 15.5, 15.5}, {KneeL, ToesL, 41, 55}, {KneeR, ToesR, 41, 55},
			// Parts that must not pass through each other.
			{KneeL, KneeR, 13, 1e9}, {AnkleL, AnkleR, 11, 1e9}, {KneeL, AnkleR, 11, 1e9}, {KneeR, AnkleL, 11, 1e9}, {ShoulderL, KneeL, 28, 1e9}, {ShoulderR, KneeR, 28, 1e9}, {ElbowL, Waist, 21, 1e9}, {ElbowR, Waist, 21, 1e9},
			{WristL, Waist, 18, 1e9}, {WristR, Waist, 18, 1e9}, {ElbowL, HipL, 14, 1e9}, {ElbowR, HipR, 14, 1e9}, {WristL, HipL, 14, 1e9}, {WristR, HipR, 14, 1e9}, {WristL, Skull, 14, 1e9}, {WristR, Skull, 14, 1e9}, {WristL, WristR, 8, 1e9}};
		static constexpr int Pairs[][2] = {{Skull, Waist}, {ShoulderL, HipL}, {ShoulderR, HipR}, {HipL, AnkleL}, {HipR, AnkleR}, {ShoulderL, WristL}, {ShoulderR, WristR}, {ShoulderL, KneeL}, {ShoulderR, KneeR}, {KneeL, KneeR}, {Skull, ShoulderL}, {Skull, ShoulderR}, {KneeL, ToesL}, {KneeR, ToesR}};
		Vec3 start[Joints];
		for (int i = 0; i < Joints; ++i)
		{
			start[i] = Heavy[i].At;
		}
		const double tone = std::exp(-Falling / Tone), drag = std::exp(-Tick * (Lerp(.5, 7.0, Ramp(Grounded, .05, .45)) + 9.0 * Ramp(Loose, 1.8, 2.5) + 30.0 * Ramp(Loose, 2.8, 3.8))); // what lies there does not thrash about
		for (Point& p : Heavy)
		{
			Vec3 speed = p.At - p.Was;
			speed = {speed.x * drag, speed.y * drag, speed.z > 0.0 ? speed.z * drag : speed.z};
			p.Was = p.At;
			p.At += speed + Vec3{0, 0, -981.0 * Tick * Tick};
		}
		const double borne = 981.0 * Tick * Tick * Carries();
		for (int i = 0; i <= (Tone < .2 ? HipR : WristR); ++i)
		{
			Heavy[i].At.z += borne * (i == HipL + First ? .85 : i > HipR ? .5 : 1.0);
		}
		Unbalance();
		Topple();
		Struggle();
		// Muscles and flesh resist folding: strongly at first, a little for good.
		const double resist = .035 + .30 * tone;
		for (const auto& pair : Pairs)
		{
			Point &a = Heavy[pair[0]], &b = Heavy[pair[1]];
			const Vec3 way = Normalized(b.At - a.At);
			const double closing = Dot((b.At - b.Was) - (a.At - a.Was), way) * resist, wa = Weight[pair[0]], wb = Weight[pair[1]];
			a.At += way * (closing * wa / (wa + wb));
			b.At += way * (-closing * wb / (wa + wb));
		}
		for (int round = 0; round < 7; ++round)
		{
			for (const Bond& bond : Bonds)
			{
				Point &a = Heavy[bond.A], &b = Heavy[bond.B];
				const Vec3 d = b.At - a.At;
				const double square = Dot(d, d);
				if (square >= bond.Least * bond.Least && square <= bond.Most * bond.Most && bond.Least < bond.Most)
				{
					continue;
				}
				const double l = std::max(std::sqrt(square), 1e-6), wa = Weight[bond.A], wb = Weight[bond.B];
				const Vec3 fix = d * ((l - Clamp(l, bond.Least, bond.Most)) / l / (wa + wb));
				a.At += fix * wa;
				b.At += fix * -wb;
			}
			if (round < 6) // bones have the last word
			{
				// What the joints do to each other must not lift, push or spin the body as a whole.
				Vec3 old[Joints], middle, moved, spin, rowX, rowY, rowZ;
				double mass = 0.0;
				for (int i = 0; i < Joints; ++i)
				{
					old[i] = Heavy[i].At;
					middle += old[i] * (1.0 / Weight[i]);
					mass += 1.0 / Weight[i];
				}
				middle = middle * (1.0 / mass);
				BendJoints();
				for (int i = 0; i < Joints; ++i)
				{
					const Vec3 step = Heavy[i].At - old[i], arm = old[i] - middle;
					const double m = 1.0 / Weight[i], square = Dot(arm, arm);
					moved += step * (m / mass);
					spin += Cross(arm, step) * m;
					rowX += Vec3{square - arm.x * arm.x, -arm.x * arm.y, -arm.x * arm.z} * m;
					rowY += Vec3{-arm.y * arm.x, square - arm.y * arm.y, -arm.y * arm.z} * m;
					rowZ += Vec3{-arm.z * arm.x, -arm.z * arm.y, square - arm.z * arm.z} * m;
				}
				const Vec3 yz = Cross(rowY, rowZ), zx = Cross(rowZ, rowX), xy = Cross(rowX, rowY);
				const Vec3 turn = (yz * spin.x + zx * spin.y + xy * spin.z) * (1.0 / std::max(Dot(rowX, yz), 1e-6));
				for (int i = 0; i < Joints; ++i)
				{
					Heavy[i].At += -moved - Cross(turn, old[i] - middle);
					Heavy[i].Was += (Heavy[i].At - old[i]) * .92; // a limit holds a limb, it does not throw it
				}
			}
			for (int i = 0; i < Joints; ++i)
			{
				Point& p = Heavy[i];
				const double over = (p.Under.Z + Radius[i] - p.At.z) * p.Under.Normal.z;
				p.Touching = over > -.3;
				if (over > 0.0)
				{
					p.At += p.Under.Normal * over;
				}
			}
		}
		for (int i = KneeL; i <= ToesR; ++i)
		{
			// Nobody kicks their legs up once they are falling, whatever the joints would like.
			const int side = (i - KneeL) % 2;
			const double over = Above(i) - std::max(Above(HipL + side), i < AnkleL ? 26.0 : 14.0), most = Lerp(2.4, .1, Ramp(over, -14, 8)), rise = Heavy[i].At.z - start[i].z;
			Heavy[i].At.z -= std::max(rise - most, 0.0);
		}
		for (int i = Skull; i <= HipR; ++i)
		{
			// What has come down stays down: nobody gets up again while the heap settles.
			const double most = Lerp(1.2, .03, Ramp(OnFloor, .1, .45) * Ramp(Above(i), 13, 20)), rise = Heavy[i].At.z - start[i].z;
			// And it comes down against knees, hips and arms that fold, not like a stone.
			const double fall = (Tone < .2 ? 230.0 : Lerp(170.0, 212.0, Swift)) * (i == Skull ? 1.15 : 1.0) * Tick;
			Heavy[i].At.z += -std::max(rise - most, 0.0) + std::max(-rise - fall, 0.0);
		}
		for (int i = ElbowL; i <= WristR; ++i)
		{
			const int side = (i - ElbowL) % 2;
			const double over = Above(i) - std::max(Above(ShoulderL + side), 16.0), most = Lerp(4.0, .05, Ramp(over, -4, 12) * Ramp(Falling, .2, .5)), rise = Heavy[i].At.z - start[i].z;
			if (side == 0 || !Grips)
			{
				// Slack arms sink, and away from the body if they stand on it.
				const double sinks = 228.0 * Tick * Ramp(Grounded, .15, .5) * Ramp(Above(i), 9, 22) * (1.0 - Smooth(Still));
				const Vec3 span = (Heavy[ShoulderL].At - Heavy[ShoulderR].At) * (side == 0 ? 1.0 : -1.0), off = (Heavy[i].At - Heavy[ShoulderL + side].At) * .5 + span * .5 + Cross(Heavy[ShoulderR].At - Heavy[ShoulderL].At, Normalized(Heavy[ShoulderL].At - Heavy[HipL].At)); // to the front, where a shoulder lets them
				const Vec3 away = Normalized({off.x, off.y, 0}, {0, 1, 0});
				Heavy[i].At += away * sinks - Vec3{0, 0, std::max(rise - most, 0.0) + sinks};
			}
		}
		for (int i = 0; i < Joints; ++i)
		{
			Heavy[i].At.z = std::max(Heavy[i].At.z, Heavy[i].Under.Z + Radius[i] - .5);
		}
		Rub(start, Weight);
		for (int i = 0; i < Joints; ++i)
		{
			// Joints that sort themselves out in a knot take their time over it.
			const Vec3 step = Heavy[i].At - start[i];
			const double far = Length(step), most = i <= HipR ? 7.0 : Lerp(4.0, 6.2, Swift);
			Heavy[i].At = far > most ? start[i] + step * (most / far) : Heavy[i].At;
		}
		const bool lies = Heavy[ShoulderL].Touching || Heavy[ShoulderR].Touching || Heavy[Skull].Touching || (OnFloor > .25 && std::min(Above(ShoulderL), Above(ShoulderR)) < 24.0) || Loose > 1.3; // or on an arm, or on his own knees
		Grounded += lies ? Tick : 0.0;
		for (int i = 0; i < Joints; ++i)
		{
			Point& p = Heavy[i];
			Vec3 speed = p.At - p.Was;
			if (p.Touching)
			{
				// Cloth on concrete: the speed along the floor is used up, and nothing bounces.
				const double off = Dot(speed, p.Under.Normal);
				const Vec3 slide = speed - p.Under.Normal * off;
				const double l = Length(slide), lose = std::min((i >= AnkleL && Falling < Yields ? Lerp(2200.0, 450.0, Swift) : i >= KneeL ? 450.0 : 1300.0) * Tick * Tick + std::min(l, .5) * .06, l);
				speed = slide * (l > 1e-9 ? (l - lose) / l : 0.0) + p.Under.Normal * (off < 0.0 ? off : off * .16);
			}
			const double l = Length(speed);
			speed = speed * (std::min(l, 8.0) / std::max(l, 1e-9));
			speed.z = std::min(speed.z, (i >= KneeL ? Lerp(1.0, 2.2, Swift) : i >= ElbowL ? 3.0 : 1.0) * Lerp(1.0, .7, Ramp(Loose, .3, .8))); // dead weight does not jump
			p.Was = p.At - speed;
		}
		const Vec3 trunk = (Heavy[ShoulderL].At - Heavy[ShoulderL].Was + Heavy[ShoulderR].At - Heavy[ShoulderR].Was + Heavy[HipL].At - Heavy[HipL].Was + Heavy[HipR].At - Heavy[HipR].Was) * .25;
		// What has come to rest stiffens within a second, or it would creep and twitch for ever.
		const bool settled = OnFloor > 2.2 || (Grounded > .5 && Length(trunk) < 45.0 * Tick && std::max({Above(AnkleL), Above(AnkleR), Above(WristL), Above(WristR)}) < 22.0);
		Still = settled ? Still + Tick : std::max(Still - 3.0 * Tick, 0.0);
		for (int i = 0; i < Joints; ++i)
		{
			const Vec3 held = (Heavy[i].At - start[i]) * -Smooth(Still);
			Heavy[i].At += held;
			Heavy[i].Was += held;
		}
	}

	/**
	 * A floor holds whatever lies on it. Bones and joints pull at each other in every tick, and without this they would
	 * make a body crawl: soon after the hips or the trunk have come down it stays there as a whole, only limbs still move.
	 */
	void Rub(const Vec3 (&start)[Joints], const double (&weight)[Joints])
	{
		bool down = false;
		Vec3 middle, moved;
		double mass = 0.0;
		for (int i = 0; i < Joints; ++i)
		{
			const double m = 1.0 / weight[i];
			down = down || (i <= HipR && Heavy[i].Touching) || Loose > 1.4;
			middle += start[i] * m;
			moved += (Heavy[i].At - start[i]) * m;
			mass += m;
		}
		OnFloor += down ? Tick : 0.0;
		middle = middle * (1.0 / mass);
		moved = moved * (1.0 / mass);
		double spin = 0.0, inertia = 1e-6;
		for (int i = 0; i < Joints; ++i)
		{
			const Vec3 arm = start[i] - middle, step = Heavy[i].At - start[i];
			spin += (arm.x * step.y - arm.y * step.x) / weight[i];
			inertia += (arm.x * arm.x + arm.y * arm.y) / weight[i];
		}
		spin /= inertia;
		const double slowed = std::exp(-OnFloor / .16) * Tick, slide = std::hypot(moved.x, moved.y);
// In the air it goes where it goes, but nobody spins like a top on the way down.
		const bool lies = OnFloor > 0.0;
		const double far = lies ? std::max(1.0 - 380.0 * slowed / std::max(slide, 1e-9), 0.0) : 0.0;
		const double round = std::max(1.0 - (lies ? 3.8 * slowed : 1.6 * Tick) / std::max(std::fabs(spin), 1e-9), 0.0) * spin;
		for (int i = 0; i < Joints; ++i)
		{
			const Vec3 arm = start[i] - middle;
			const Vec3 back{moved.x * far - arm.y * round, moved.y * far + arm.x * round, 0};
			Heavy[i].At += back * -1.0;
		}
	}

	/** The share of the weight that the legs still carry. They give way within Yields, the first knee a moment before the other. */
	double Carries() const { return std::min(Falling < Yields ? .95 * (1.0 - std::pow(Falling / Yields, 1.7)) : 0.0, 1.0); }

	/** A trunk tips over slowly and lands on its length. It does not dive on its head with the legs swinging over it. */
	void Topple()
	{
		const Vec3 hips = (Heavy[HipL].At + Heavy[HipR].At) * .5, neck = (Heavy[ShoulderL].At + Heavy[ShoulderR].At) * .5, spine = Normalized(neck - hips);
		const double dive = 2720.0 * Tick * Tick * Ramp(-spine.z, -.30, .25);
		const Vec3 back = Vec3{0, 0, dive};
		for (int i = 0; i < 2; ++i)
		{
			Heavy[ShoulderL + i].At += back;
			Heavy[HipL + i].At += back * -1.0;
		}
	}

	/** What the muscles still do on the way down: a hand goes for the chest, the other for the floor or stays cramped around the gun. */
	void Struggle()
	{
		const Vec3 hips = (Heavy[HipL].At + Heavy[HipR].At) * .5, neck = (Heavy[ShoulderL].At + Heavy[ShoulderR].At) * .5;
		const Vec3 spine = Normalized(neck - hips), right = Normalized(Heavy[ShoulderR].At - Heavy[ShoulderL].At, {0, 1, 0}), front = Cross(right, spine);
		// It leaves them bit by bit once the body lies there.
		Clutch *= std::exp(-Tick / (Grips ? 2.5 : Grounded > 0.0 ? .30 : 1.1));
		if (Clutch < .02)
		{
			return;
		}
		const auto pull = [&](int joint, const Vec3& to, double hard)
		{
			// Towards the place like on a soft spring, damped against the trunk.
			Point& p = Heavy[joint];
			const Vec3 speed = ((p.At - p.Was) - (Heavy[Waist].At - Heavy[Waist].Was)) * (1.0 / Tick);
			Vec3 push = (to - p.At) * hard - speed * (1.5 * std::sqrt(hard));
			const double size = Length(push);
			push = push * (std::min(size, 3200.0) / std::max(size, 1e-9) * Clutch * Tick * Tick);
			p.At += push;
			// Whatever pulls at a hand holds on to the trunk.
			const double mass = joint == Skull ? 1.8 : .55;
			for (const int j : {static_cast<int>(ShoulderL), static_cast<int>(ShoulderR), static_cast<int>(Waist), static_cast<int>(HipL), static_cast<int>(HipR)})
			{
				Heavy[j].At += push * (-mass / 17.4);
			}
		};
		const Vec3 flat = Normalized({spine.x, spine.y, 0}, front);
		for (int i = 0; i < 2; ++i)
		{
			const double s = i == 0 ? -1.0 : 1.0;
			const Vec3 shoulder = Heavy[ShoulderL + i].At;
			if (i == 1 && Grips)
			{
				pull(WristR, neck - spine * 22.0 + front * 36.0 + right * 15.0, 130.0);
				continue;
			}
			const double tipped = Ramp(1.0 - spine.z, .12, .4) * (1.0 - Ramp(Grounded, 0.0, .1));
			const bool lower = Side * s > 0.0;
			const Vec3 floor{shoulder.x + flat.x * 24.0 + right.x * s * 16.0, shoulder.y + flat.y * 24.0 + right.y * s * 16.0, Heavy[WristL + i].Under.Z + 4.0};
			const Vec3 wound = neck - spine * 20.0 + front * 17.0 + right * (s * 5.0), hang = neck - spine * 34.0 + front * 18.0 + right * (s * 24.0);
			pull(WristL + i, lower && tipped > 0.0 ? floor : !lower || i == 0 ? wound : hang, lower && tipped > 0.0 ? 190.0 * tipped : 90.0);
			if (lower && tipped > 0.0 && Heavy[WristL + i].Touching)
			{
				// The arm takes some of the weight before it folds.
				const Vec3 up = Vec3{0, 0, 430.0 * Tick * Tick * Clutch * Ramp(Above(ShoulderL + i), 12, 30)};
				Heavy[ShoulderL + i].At += up;
			}
		}
		// The neck holds the head back until the shoulders are down: it comes last.
		pull(Skull, neck + spine * 21.0 + front * 7.0 + Vec3{0, 0, 5.0 * (1.0 - spine.z)}, 160.0 * (1.0 - Ramp(Grounded, .05, .25)));
		// Legs twitch.
		const double twitch = 700.0 * Tick * Tick * Clutch * Ramp(Grounded, .1, .3) * std::max(std::sin(Falling * 37.0) * std::sin(Falling * 9.0 + Side), 0.0);
		Heavy[AnkleL + First].At += Vec3{flat.x, flat.y, .3} * twitch;
	}

	/** Points alone can balance in poses that no body rests in. This tips them over: heaps to the side, raised knees outwards. */
	void Unbalance()
	{
		const double push = Tick * Tick * Ramp(Loose, .15, .5) * (1.0 - Ramp(Loose, 3.6, 4.4));
		const Vec3 hips = (Heavy[HipL].At + Heavy[HipR].At) * .5, neck = (Heavy[ShoulderL].At + Heavy[ShoulderR].At) * .5;
		const Vec3 spine = Normalized(neck - hips), right = Normalized(Heavy[ShoulderR].At - Heavy[ShoulderL].At, {0, 1, 0});
		const double upright = Ramp(spine.z, .25, .7);
		const Vec3 behind = Cross(spine, right);
		const Vec3 lean = Seated ? Vec3{behind.x, behind.y, 0} : Vec3{spine.x, spine.y, 0}; // who sits with the legs in front sinks back
		const Vec3 over = Normalized(lean + Vec3{right.x, right.y, 0} * (Side * .23), {1, 0, 0}) * ((Seated ? 1300.0 : 2200.0) * push * upright);
		for (const int i : {static_cast<int>(Skull), static_cast<int>(ShoulderL), static_cast<int>(ShoulderR)})
		{
			Heavy[i].At += over;
		}
		if (Falling < Yields)
		{
			const Vec3 tip = Goes * (230.0 * Tick * Tick * Ramp(Falling, 0.0, .2) * Ramp(spine.z, .5, .8));
			for (int i = Skull; i <= HipR; ++i)
			{
				Heavy[i].At += tip * (i <= ShoulderR ? 1.0 : i == Waist ? 0.0 : -.7);
			}
		}
		// Shoulders and hips turn back to each other, both at once, so that nobody ends up wrung.
		const Vec3 hipsRight = Normalized(Heavy[HipR].At - Heavy[HipL].At, right);
		const double wrung = std::atan2(Dot(Cross(hipsRight, right), spine), Dot(hipsRight, right)), much = wrung - Clamp(wrung, -.35, .35);
		const Vec3 turnTop = Cross(spine, right) * (much * push * -12670.0), turnLow = Cross(spine, hipsRight) * (much * push * 12670.0);
		Heavy[ShoulderR].At += turnTop;
		Heavy[ShoulderL].At += turnTop * -1.0;
		Heavy[HipR].At += turnLow;
		Heavy[HipL].At += turnLow * -1.0;
		// Nobody stays on elbows and knees either.
		const double propped = std::max(Ramp((Above(ShoulderL) + Above(ShoulderR)) * .5, 21, 31) * Ramp(Loose, .5, .8), Ramp((Above(HipL) + Above(HipR)) * .5, 22, 30) * Ramp(Loose, .9, 1.2)) * (1.0 - upright);
		for (const int i : {static_cast<int>(ShoulderL), static_cast<int>(ShoulderR), static_cast<int>(HipL), static_cast<int>(HipR)})
		{
			Heavy[i].At += (Vec3{right.x, right.y, 0} * (Side * 2200.0) + Vec3{0, 0, -900.0}) * (push * propped);
		}
		// Once down, the weight spreads out along the way the body fell instead of staying in a heap.
		if (!Seated && (Grounded <= .04 || Length(Lies) < .5))
		{
			Lies = Normalized({spine.x, spine.y, 0}, Lies);
		}
		const double spread = (Seated ? 1.8 : 2.45) * push * Ramp(Grounded, .04, .25);
		if (Facing < 1.0)
		{
			// Dead weight rolls over the lower shoulder, legs and all: chest and hips each until they look where the body is to look.
			const Vec3 across = Normalized(right + hipsRight, right), middle = (hips + neck) * .5;
			Upper = std::fabs(across.z) > .35 ? (across.z > 0.0 ? 1 : 0) : Upper;
			const double way = std::fabs(across.z) > .2 ? (across.z > 0.0 ? -1.0 : 1.0) : Side;
			const double roll = way * push * Ramp(Grounded, .02, .2) * (1.0 - upright) * 69.0;
			const double top = Clamp((Cross(right, spine).z - Facing) * 1.6, -1.0, 1.0) * roll, low = Clamp((Cross(hipsRight, spine).z - Facing) * 1.6, -1.0, 1.0) * roll;
			for (int i = 0; i < Joints; ++i)
			{
				const Vec3 turn = Cross(spine, Heavy[i].At - middle);
				Heavy[i].At += turn * ((i <= ShoulderR || (i >= ElbowL && i <= WristR) ? top : low) * std::min(20.0 / std::max(Length(turn), 1.0), 1.0));
			}
		}
		for (int i = 0; i < Joints; ++i)
		{
			const bool drawn = i >= KneeL && (i - KneeL) % 2 == Upper;
			const double along = (i <= ShoulderR ? 1500.0 : i == HipL || i == HipR ? -500.0 : i >= AnkleL ? -2300.0 : i >= KneeL ? -2900.0 : 0.0) * (drawn ? 1.0 - Drawn : 1.0);
			Heavy[i].At += Lies * (along * spread) + Vec3{0, 0, -1500.0 * spread * Ramp(Above(i), 13, 28)};
		}
		{
			// The leg on top is the one that is drawn up: it comes forwards over the other and keeps the body on its side. Of who
			// lies on the front it goes out to the side, along the floor.
			Point &hip = Heavy[HipL + Upper], &knee = Heavy[KneeL + Upper], &ankle = Heavy[AnkleL + Upper];
			const Vec3 ahead = Cross(hipsRight, spine), front = Normalized(ahead + hipsRight * ((Upper == 0 ? -1.4 : 1.4) * Ramp(-ahead.z, .3, .9)), ahead);
			const double draw = push * Ramp(Grounded, .02, .2) * (1.0 - upright) * Drawn;
			knee.At += front * (std::max(.75 * Drawn - Dot(Normalized(knee.At - hip.At), front), 0.0) * 7000.0 * draw);
			ankle.At += Normalized(hip.At - ankle.At) * (Ramp(Length(hip.At - ankle.At), 78.0 - 26.0 * Drawn, 84.0 - 18.0 * Drawn) * 8400.0 * draw);
		}
		const double onHead = Ramp(-spine.z, .15, .6) * 1500.0 * push; // somersaults look like a circus
		for (const int i : {static_cast<int>(HipL), static_cast<int>(HipR), static_cast<int>(Waist)})
		{
			Heavy[i].At.z -= onHead;
		}
		for (int i = 0; i < 2; ++i)
		{
			const double s = i == 0 ? -1.0 : 1.0, raised = Heavy[KneeL + i].At.z - Heavy[KneeL + i].Under.Z;
			Heavy[KneeL + i].At += Vec3{right.x, right.y, 0} * (s * (i == 0 ? 900.0 : 700.0) * push * Ramp(raised, 10, 25) * (1.0 - upright));
			for (Point* p : {&Heavy[AnkleL + i], &Heavy[WristL + i]})
			{
				p->At.z -= 1500.0 * push * Ramp(p->At.z - p->Under.Z, 9, 22) * Ramp(Grounded, .1, .4); // no limb stays up in the air
			}
		}
	}

	/** Knees do not bend forwards, backs not far backwards, elbows not behind. */
	void BendJoints()
	{
		const Vec3 hips = (Heavy[HipL].At + Heavy[HipR].At) * .5;
		const Vec3 pelvisUp = Normalized(Heavy[Waist].At - hips), pelvisRight = Normalized(Heavy[HipR].At - Heavy[HipL].At, {0, 1, 0});
		const Vec3 front = Cross(pelvisRight, pelvisUp);
		const Vec3 chestUp = Normalized((Heavy[ShoulderL].At + Heavy[ShoulderR].At) * .5 - Heavy[Waist].At), chestRight = Normalized(Heavy[ShoulderR].At - Heavy[ShoulderL].At, {0, 1, 0});
		const Vec3 chestFront = Cross(chestRight, chestUp);
		const double back = -.22 - Dot(chestUp, front);
		if (back > 0.0)
		{
			for (const int i : {static_cast<int>(ShoulderL), static_cast<int>(ShoulderR), static_cast<int>(Skull)})
			{
				Heavy[i].At += front * (back * 8.0);
			}
			Heavy[HipL].At += chestFront * (back * 3.0);
			Heavy[HipR].At += chestFront * (back * 3.0);
		}
		{
			// A spine twists fifty degrees at most.
			const Vec3 axis = Normalized(chestUp + pelvisUp, chestUp);
			const double twist = std::atan2(Dot(Cross(pelvisRight, chestRight), axis), Dot(pelvisRight, chestRight)), most = twist - Clamp(twist, -.8, .8);
			const Vec3 top = Cross(axis, chestRight) * (most * -3.75), low = Cross(axis, pelvisRight) * (most * 2.25);
			Heavy[ShoulderR].At += top;
			Heavy[ShoulderL].At += -top;
			Heavy[HipR].At += low;
			Heavy[HipL].At += -low;
		}
		const Vec3 neck = (Heavy[ShoulderL].At + Heavy[ShoulderR].At) * .5;
		const double nod = Dot(Normalized(Heavy[Skull].At - neck), chestFront), wrong = nod < -.35 ? -.35 - nod : nod > .62 ? .62 - nod : 0.0;
		Heavy[Skull].At += chestFront * (wrong * 9.0);
		for (int i = 0; i < 2; ++i)
		{
			Point &hip = Heavy[HipL + i], &knee = Heavy[KneeL + i], &ankle = Heavy[AnkleL + i];
			const double s = i == 0 ? -1.0 : 1.0;
			// The knee cap looks to the front of the thigh, and turned out as far as a hip allows.
			const Vec3 thigh = Normalized(knee.At - hip.At);
			const Vec3 cap = Normalized(front + pelvisUp * std::max(Dot(thigh, front), 0.0) + pelvisRight * (s * .35));
			const Vec3 ahead = Normalized(cap - thigh * Dot(cap, thigh), front);
			const double bend = Dot(ankle.At - knee.At, ahead);
			if (bend > -3.0)
			{
				ankle.At += ahead * (-(bend + 3.0) * .35);
				knee.At += ahead * ((bend + 3.0) * .20);
			}
			// Thighs neither go far behind the body, nor across each other, nor up beside the ribs, where the skin of a hip has no
			// shape. All but the crossed ones go back downwards: pushed forwards or inwards, a leg that is too high rises further.
			const Vec3 down = pelvisUp * -1.0, inwards = Normalized(down - pelvisRight * s);
			const double behind = -.30 - Dot(thigh, front), across = -.18 - Dot(thigh, pelvisRight) * s, apart = Dot(thigh, pelvisRight) * s - .62, high = Dot(thigh, pelvisUp) - .10;
			knee.At += (down * (std::max(behind, 0.0) + (Seated ? 1.8 * Ramp(Loose, .8, 1.6) : 1.8) * std::max(high, 0.0)) + inwards * std::max(apart, 0.0) + pelvisRight * (s * std::max(across, 0.0))) * 14.0;
			// Forearms fold to the front.
			Point &shoulder = Heavy[ShoulderL + i], &elbow = Heavy[ElbowL + i], &wrist = Heavy[WristL + i];
			const Vec3 upper = Normalized(elbow.At - shoulder.At);
			const Vec3 inner = Normalized(chestFront * .8 + chestUp * std::max(Dot(upper, chestFront), 0.0) - chestRight * (s * .5));
			const Vec3 fold = Normalized(inner - upper * Dot(inner, upper), chestFront);
			const double hyper = Dot(wrist.At - elbow.At, fold);
			if (hyper < 2.0)
			{
				const double firm = 1.0 - .85 * Ramp(Grounded, .1, .5);
				wrist.At += fold * ((2.0 - hyper) * .3 * firm);
				elbow.At += fold * ((2.0 - hyper) * -.15 * firm);
			}
			const double aback = -.25 - Dot(upper, chestFront);
			elbow.At += chestFront * (std::max(aback, 0.0) * 9.0);
			// Nor does an arm slip through under the back to the other side.
			const Vec3 reach = wrist.At - shoulder.At;
			if (Dot(reach, chestFront) < -4.0)
			{
				wrist.At += (chestRight * s + chestFront * .4) * (Clamp(-2.0 - Dot(reach, chestRight) * s, 0.0, 20.0) * .3);
			}
			// Hands lie beside a head, not in it.
			const Vec3 hand = wrist.At + Normalized(wrist.At - elbow.At) * 9.0 - Heavy[Skull].At;
			wrist.At += Normalized(hand, chestRight * s) * (std::max(18.0 - Length(hand), 0.0) * .5);
			// Out of the ribs.
			for (Point* p : {&elbow, &wrist})
			{
				const Vec3 middle = (neck + Heavy[Waist].At) * .5, gap = p->At - middle;
				const double up = Dot(gap, chestUp), depth = Dot(gap, chestFront), wide = Dot(gap, chestRight);
				if (std::fabs(up) < 20.0)
				{
					const double round = std::sqrt(depth * depth / (15.0 * 15.0) + wide * wide / (21.0 * 21.0));
					if (round < 1.0)
					{
						p->At += (chestFront * depth + chestRight * wide) * ((1.0 / std::max(round, .3) - 1.0) * .5);
					}
				}
			}
		}
	}

	/** From the points back to bones, in the body frame of now. */
	void ReadHeap(BodyBones& b, const GaitInput& in, double dt)
	{
		Vec3 at[Joints];
		for (int i = 0; i < Joints; ++i)
		{
			// Between two ticks, so that it runs as smoothly as the frames do.
			at[i] = Yawed(Heavy[i].At + (Heavy[i].At - Heavy[i].Was) * (Asleep ? 0.0 : Owed / Tick) - in.Position, -in.YawDeg);
		}
		const auto trunk = [](const Vec3& right, const Vec3& up)
		{
			const Vec3 z = Normalized(up), y = Normalized(right - z * Dot(right, z), {0, 1, 0});
			return BoneFrame{{}, Cross(y, z), y, z};
		};
		const Vec3 neck = (at[ShoulderL] + at[ShoulderR]) * .5;
		b.Chest = trunk(at[ShoulderR] - at[ShoulderL], neck - at[Waist]);
		Pin(b.Chest, {0, 0, 141}, neck);
		b.Pelvis = trunk(at[HipR] - at[HipL], at[Waist] - (at[HipL] + at[HipR]) * .5);
		Pin(b.Pelvis, {0, 0, 92}, (at[HipL] + at[HipR]) * .5);
		{
			// Belly, hips and vest are thicker than the points between them: the whole body lies that much higher.
			double deep = 0.0;
			for (const double side : {-1.0, 1.0})
			{
				const double hip = b.Pelvis.Point({0, 7 * side, 98}).z - 12.0, belly = (b.Chest.Point({0, 6 * side, 112}).z + b.Pelvis.Point({0, 6 * side, 112}).z) * .5 - 11.5;
				deep = std::max({deep, Heavy[HipL].Under.Z - in.Position.z - hip, Heavy[Waist].Under.Z - in.Position.z - belly});
			}
			const Vec3 lift{0, 0, Clamp(deep - .6, 0.0, 3.0)};
			for (Vec3& joint : at)
			{
				joint += lift;
			}
			b.Chest.Origin += lift;
			b.Pelvis.Origin += lift;
		}
		// The head rolls over to the side that is lower.
		const Vec3 throat = b.Chest.Point({-1.5, 0, 150});
		const double lying = 1.0 - Ramp(std::fabs(b.Chest.Z.z), .3, .8), tip = b.Chest.Y.z >= 0.0 ? -1.0 : 1.0;
		const double roll = lying * std::fabs(b.Chest.X.z) * 48.0 * tip * DegToRad;
		Vec3 crown = Normalized(at[Skull] - throat);
		const double nod = Dot(crown, b.Chest.Z);
		if (nod < .8)
		{
			const Vec3 aside = Normalized(crown - b.Chest.Z * nod, b.Chest.X);
			crown = b.Chest.Z * .8 + aside * .6; // as far as a neck bends
		}
		b.Head = trunk(RotateAround(b.Chest.Y, b.Chest.Z, roll), crown);
		Pin(b.Head, {-1.5, 0, 150}, throat);
		for (int k = 0; k < 3; ++k)
		{
			const double under = Heavy[Skull].Under.Z - in.Position.z + 10.0 - b.Head.Point({1, 0, 166}).z;
			if (under > 0.0)
			{
				crown = Normalized(crown + Vec3{0, 0, under / 15.0});
				b.Head = trunk(b.Head.Y, crown);
				Pin(b.Head, {-1.5, 0, 150}, throat);
			}
		}
		for (int i = 0; i < 2; ++i)
		{
			b.Shoulder[i] = at[ShoulderL + i];
			b.Off[i] = i == 1 && Grips ? 0.0 : 1.0;
			at[ElbowL + i] = at[ShoulderL + i] + Normalized(at[ElbowL + i] - at[ShoulderL + i]) * 26.0;
			Vec3 fore = Normalized(at[WristL + i] - at[ElbowL + i]);
			// The palm is 4 cm beyond the wrist, and as thick as that.
			const double least = Clamp((Heavy[WristL + i].Under.Z - in.Position.z + 2.8 - at[ElbowL + i].z) / 29.5, -.98, .5);
			if (fore.z < least)
			{
				fore = Normalized({fore.x, fore.y, 0}, b.Chest.X) * std::sqrt(1.0 - least * least) + Vec3{0, 0, least};
			}
			at[WristL + i] = at[ElbowL + i] + fore * 25.5;
			b.FreeElbow[i] = at[ElbowL + i];
			b.FreeHand[i] = Hanging(at[WristL + i], at[ElbowL + i], b.Chest);
			b.Leg[i][0] = at[HipL + i];
			// Points that floor, joints and bones pull at may lie a little apart. Bones do not stretch.
			constexpr double Thigh = 42.1, Shin = 42.2;
			const Vec3 leg = at[AnkleL + i] - at[HipL + i], way = Normalized(leg);
			const double far = Clamp(Length(leg), 12.0, Thigh + Shin - .05), along = (far * far + Thigh * Thigh - Shin * Shin) / (2.0 * far);
			const Vec3 bent = at[KneeL + i] - at[HipL + i], swung = Normalized(bent - way * Dot(bent, way), b.Pelvis.X);
			const double out = std::sqrt(std::max(Thigh * Thigh - along * along, 0.0));
			// A hip turns the leg so far around itself and no farther: more would tear the crotch of the trousers open.
			const Vec3 facing = b.Pelvis.X + b.Pelvis.Z * std::max(Dot(way, b.Pelvis.X), 0.0), straight = Normalized(facing - way * Dot(facing, way), swung);
			const double rolled = std::atan2(Dot(Cross(straight, swung), way), Dot(straight, swung)), free = Lerp(.6, 1.2, Ramp(out, 4, 16));
			// Only a knee that would sink into the floor turns out further, just so far that it lies on it.
			const double floor = Heavy[KneeL + i].Under.Z - in.Position.z + 6.8 - at[HipL + i].z - way.z * along;
			const auto sinks = [&](double angle) { return RotateAround(straight, way, angle).z * out < floor; };
			double turned = Clamp(rolled, -free, free);
			if (turned != rolled && sinks(turned))
			{
				double low = turned, high = rolled;
				for (int k = 0; k < 7; ++k)
				{
					const double middle = (low + high) * .5;
					(sinks(middle) ? low : high) = middle;
				}
				turned = high;
			}
			Vec3 aside = RotateAround(straight, way, turned);
			// A folded leg can turn over in one frame. A knee can not.
			const Vec3 up = Normalized(Vec3{0, 0, 1} - way * way.z, aside);
			for (int k = 0; k < 16 && aside.z * out < floor; ++k)
			{
				aside = Normalized(aside + up * .22, up);
			}
			const Vec3 was = Normalized(Kneeward[i] - way * Dot(Kneeward[i], way), aside);
			const double turns = std::atan2(Dot(Cross(was, aside), way), Dot(was, aside)), fastest = 8.0 * dt;
			aside = std::fabs(turns) > fastest ? RotateAround(was, way, std::copysign(fastest, turns)) : aside;
			Kneeward[i] = aside;
			at[AnkleL + i] = at[HipL + i] + way * far;
			at[KneeL + i] = at[HipL + i] + way * along + aside * out;
			const Vec3 hop = at[KneeL + i] - KneeWas[i];
			at[KneeL + i] = KneeWas[i] + hop * std::min(std::max(14.0, 900.0 * dt) / std::max(Length(hop), 1e-9), 1.0);
			KneeWas[i] = at[KneeL + i];
			b.Leg[i][1] = at[KneeL + i];
			b.Leg[i][2] = at[AnkleL + i];
			b.LegRight[i] = Normalized(Cross(aside, way), b.Pelvis.Y);
			constexpr double Droop = .2606; // the sole is flat while the toes are this much lower than the ankle
			// An ankle nods and hardly turns aside.
			const Vec3 fell = Normalized(at[ToesL + i] - at[AnkleL + i]), shaft = Normalized(at[KneeL + i] - at[AnkleL + i]);
			const Vec3 hinge = Normalized(b.LegRight[i] - shaft * Dot(b.LegRight[i], shaft), b.Pelvis.Y);
			const Vec3 level = Normalized(fell - hinge * Dot(fell, hinge), b.Pelvis.X), front = Cross(hinge, shaft);
			const double point = std::atan2(-Dot(level, shaft), Dot(level, front));
			const auto pointed = [&](double angle) { return front * std::cos(angle) - shaft * std::sin(angle); };
			const auto under = [&](const Vec3& to) { return Heavy[ToesL + i].Under.Z + 3.2 - in.Position.z - at[AnkleL + i].z - to.z * 15.5; };
			// It hangs forty degrees at most, and more where the floor leaves no room for the toes, with a little turn if it must.
			Vec3 ahead = pointed(Clamp(point, -.35, .70));
			if (under(ahead) > 0.0)
			{
				const double most = under(pointed(1.25)) < under(pointed(-.35)) ? 1.25 : -.35, start = Clamp(point, -.35, .70);
				double low = 0.0, high = 1.0;
				for (int k = 0; k < 6; ++k)
				{
					const double middle = (low + high) * .5;
					(under(pointed(Lerp(start, most, middle))) > 0.0 ? low : high) = middle;
				}
				ahead = pointed(Lerp(start, most, high));
				ahead = Normalized(ahead + (fell - level) * Ramp(under(ahead), 0.0, 3.0) * .5);
			}
			if (under(ahead) > .8)
			{
				// Whatever the ankle would like, a foot lies on the floor and not in it.
				const double rise = Clamp(ahead.z + (under(ahead) - .8) / 15.5, -.98, .98);
				const Vec3 flat = Normalized({ahead.x, ahead.y, 0}, b.Pelvis.X);
				ahead = flat * std::sqrt(1.0 - rise * rise) + Vec3{0, 0, rise};
			}
			b.Leg[i][3] = at[AnkleL + i] + ahead * 15.5;
			const Vec3 y = Normalized(hinge - ahead * Dot(ahead, hinge), {0, 1, 0});
			const Vec3 x = RotateAround(ahead, y, -Droop);
			b.Foot[i] = {at[AnkleL + i], x, y, Cross(x, y)};
		}
		b.Body = b.Swinging = true;
		LetHang(b);
	}

	bool Started = false, Going = false, Braking = false, Settling = false, Airborne = false, Fallen = false, Asleep = false, Known = false, Hurts = false, Sat = false, Grips = false, Seated = false;
	double Time = 0.0, Cycle = 0.0, Breath = 0.0, Tired = 0.0, Forwards = 1.0, Slope = 0.0, FallSpeed = 0.0;
	double Level = 0.0;  // 1 upright with a gun, the head kept level
	double Aside = 0.0;  // cm that the feet go to the side with the hips of somebody who leans
	double Outside = 0.0;  // 1 for somebody who is seen from outside, see GaitInput::Shouldered
	GaitFollow Trunk{1.0, 0.0};
	double Handed = 1.0;   // GaitInput::Side, as far as the trunk has come round
	double Asked = 1.0, Bound = 1.0, SinceSwap = 1e9; // that itself, the side where it is going, and the seconds since it last changed
	Vec3 Under{-3, 0, 0}; // where the hips of somebody with a gun are when they stand upright, in the body frame
	static constexpr double TravelAhead = 66.0, TravelAside = 50.0; // cm that a foot stays behind while the body goes on
	static constexpr double HipShare = .9, WaistGives = 3.0;
	Stride Now{95, .67, 0, 0};
	Vec3 Last, Speed, Pull, Push, LastVelocity;
	Vec3 StopWay{1, 0, 0}, StopAt; // the way somebody was going who brakes, and where that will end
	double Haste = 0.0;            // how fast they were
	GaitFollow Stopped;            // 1 while they lean against it
	Foot Feet[2];
	GaitFollow RootZ, Moving, HipYaw, Drop, AtEdge, AtLeft, Squared;
	GaitSpring ChestBow, ChestRoll, ChestYaw, HeadBow, HeadRoll, Dip, PushX, PushY, Buckle[2], ArmJerk[2];
	struct
	{
		Zone Where = Zone::Thorax;
		Vec3 Way;
	} Blow;
	double SinceBlow = 1e9;
	Zone Sore = Zone::Thorax; // where it hurts, and since when
	double SoreFor = 0.0, SinceBusy = 1e9;
	double OnSeat = 0.0;      // seconds on the floor
	GaitFollow Propped;        // 1 with a hand behind him on the floor, or on its way there
	GaitFollow Pressed, Faint; // 1 with a hand on the wound, 1 about to pass out
	double Spin = 0.0, LastYaw = 0.0; // how fast the body turns, degrees a second

	Point Heavy[Joints];
	Vec3 Trail[Joints], Rates[Joints];
	BodyBones Before, Heap;
	Vec3 Lies;         // from the hips to the head of somebody on the floor
	double Side = 1.0; // the one the body tips to
	int Upper = 0; // the leg on top
	double Facing = 1.0, Drawn = 0.0; // where the chest ends up looking, 1 up, 0 to the side, -1 down; how far a knee is drawn up
	double Grounded = 0.0; // seconds since the shoulders or the head came down
	double OnFloor = 0.0;  // seconds since the trunk or the hips did
	double Falling = 0.0, Owed = 0.0, Still = 0.0, Down = 0.0;
	double Yields = .7;    // seconds in which the legs give way
	double Tone = .42;     // and the muscles of the trunk
	double Clutch = 0.0;   // 1 while the arms still want something
	double Swift = 0.0;    // 1 for a runner, whose feet do not stay where they are
	double Loose = 0.0;    // seconds since nothing holds the body up any more
	Vec3 KneeWas[2], Kneeward[2];      // where the knees stood out in the last frame, in the body frame
	Vec3 Goes;             // the way the body tips
	int First = 0, Kicks = 0; // the knee that goes first, shots of a cramped hand
	int NextLook = 0;
};
}
