// How a body moves: steps that stay where they were put, weight that has to be carried over them, wounds that are
// favoured, and a collapse that keeps the speed it began with. It fills BodyPose::Bones from the head down: the head is
// where the aim puts it, the spine hangs below it, and the legs reach from there to the ground.
// World and body share their axes: x forward, y right, z up, yaw from x to y, centimetres and seconds.
//
// For one person and frame: set Lean, Posture and AimPitchDeg of the pose; Gait::Update; put the eye and the gun at
// BodyPose::EyePoint; HoldGun with the gun in the body frame; then PlaceBody to draw and BodyZones or TraceBody to hit.
#pragma once

#include "Anatomy.h"
#include "Motion.h"
#include "Ragdoll.h"
#include "Strides.h"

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
	return hold * (1.0 - carry) * (.07 * Lerp(.6, 1.0, aim) + .04 * Ramp(std::fabs(leanDeg), 0.0, LeanPose::FullLeanDeg)); // deeper to reach round a corner
}

struct GaitInput
{
	Vec3 Position;          // of the body frame in the world: between the feet
	double YawDeg = 0.0;    // where he looks
	bool Faces = false;     // for somebody seen from outside who looks round without turning to it: FaceDeg is where he stands to
	double FaceDeg = 0.0;
	Vec3 Velocity;          // in the world
	double Wants = 0.0;     // the speed that he wants to have, cm/s: whoever only slows down for a corner stays higher than one who stops
	bool Grounded = true;
	bool Conscious = true;
	double Hold = 0.0;      // 1 with both hands on a gun
	double Aim = 0.0;       // 1 with the eye at the sights
	double Carry = 0.0;     // 1 with the gun across the chest instead of at the shoulder, RunCarry::Share
	double Alert = 1.0;     // 0 for somebody who expects nobody: with the gun down he stands at ease and looks round with his head
	double Shouldered = 0.0; // 1 for somebody seen from outside, as in GunHold: leans into the gun when aiming
	double Stance = 0.0;    // for them GunStance of their gun: 1 square behind it, -1 with the left shoulder ahead
	double Side = 1.0;      // the shoulder that has the gun: 1 the right one, -1 the left one, between while it changes. HandSwap::Side
	double Corner = 0.0;    // the side of cover whose edge is at hand, -1 the left one, 1 the right one, 0 none
	double Hunch = 0.0;     // 1 with the back bent and the head behind the arms, for a gun held round a corner. CornerShot::Hunched
	double Limp = 0.0;      // 0 sound, 1 can hardly put weight on it
	double LimpSide = 0.0;  // -1 left, 1 right
	double Effort = 0.0;    // 1 out of breath or in pain
	double Stature = 0.0;   // taller or shorter than the zones were measured for, -5 to 2 cm, all of it in the legs
	// The stride of Core/Motion.h, so that a step is seen when it is heard and felt. Without a length the gait keeps its own.
	double StrideCm = 0.0;
	double StridePhase = 0.0; // radians, the right foot lands at half pi
	// What a recorded person does who moves like this one, and 1 to do as they do instead of by the rules below.
	const MotionFrame* Recorded = nullptr;
	double Follow = 0.0;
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
	/** The ball of the foot, on which it turns while it bears the weight. */
	Vec3 BallAt(int side) const { return Feet[side].At + Yawed(Ball, Feet[side].Yaw); }
	bool FootPlanted(int side) const { return !Feet[side].Swing; }
	/** How hard somebody seen from outside brakes, 1 as hard as he can. */
	double Brakes() const { return std::max(-Dot(Effort, Heading), 0.0); }
	bool AtRest() const { return Fallen && Heavy.AtRest(); }
	/** The body once nothing holds it up, as it is in the world. */
	const Ragdoll& Fell() const { return Heavy; }

	/** A bullet arrives. Direction is the way it flies, in the body frame; force 1 is a rifle round that stays in the body. */
	void Hit(Zone where, const Vec3& direction, double force, NervesCut cut = NervesCut::None)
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
		Blow = {where, direction, f, cut};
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
		if (Fallen)
		{
			Heavy.Jolt(degrees, Bound < 0.0 ? 0 : 1); // nothing holds the gun but a cramped hand
		}
	}

	/**
	 * Sets pose.Bones for this frame. Lean, stance and aim pitch are read from the pose. Ground is called as
	 * ground(x, y, near) with world coordinates and gives the GroundPoint under it, looking about 60 cm up and down from
	 * the height near: at most twice for each foot in the air. World is what a falling body meets, see Ragdoll::Update.
	 */
	template <typename Ground, typename World>
	void Update(BodyPose& pose, const GaitInput& in, double dt, const Ground& ground, const World& world)
	{
		dt = Clamp(dt, 1e-5, .25);
		if (!Fallen)
		{
			Earlier = Shown;
			Shown = {pose.Bones, Last, LastYaw, LastSeconds};
		}
		LastSeconds = dt;
		Outside = in.Shouldered;
		const double side = Clamp(in.Side, -1.0, 1.0);
		if (!Started)
		{
			Trunk = {side, 0.0};
			Asked = side;
			Bound = side < 0.0 ? -1.0 : 1.0;
		}
		SinceSwap = side != Asked ? 0.0 : SinceSwap + dt;
		const double bound = side != Asked ? (side < Asked ? -1.0 : 1.0) : Bound;
		Rests *= bound * Bound; // the stance is turned over, and with it the leg he likes
		Bound = bound;
		Asked = side;
		Handed = Trunk.Step(side, 18.0, dt); // the hands go first
		Wary = Started ? Wary : GaitFollow{in.Alert, 0.0};
		Wary.Step(in.Alert, in.Alert > Wary.X ? 9.0 : 3.0, dt); // a start goes through the head at once, and the stance opens after it
		const double ease = in.Carry * (1.0 - Wary.X), behind = in.Shouldered * (1.0 - ease);
		Under = Vec3{-3, -1, 0} * (1.0 - behind) + Vec3{Lerp(-8, -20, in.Aim), -9, 0} * behind; // the stock is in the shoulder, so he stands to the left of it, and further back the more he leans into it
		Fights = in.Hold * (1.0 - .8 * ease);
		if (!Started || Length(in.Position - Last) > 250.0) // spawned, or put somewhere else
		{
			Shown = Earlier = {};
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
				if (!Shown.Bones.Body)
				{
					// Nobody has seen him stand yet.
					Advance(pose, in, dt, ground);
					Solve(Shown.Bones, pose, in, dt);
					Shown.At = in.Position;
					Shown.YawDeg = in.YawDeg;
				}
				pose.Bones = Shown.Bones;
				Fall();
			}
			Last = in.Position;
			Heavy.Update(pose, {in.Position, in.YawDeg, in.Grip, Bound < 0.0 ? 0 : 1}, dt, world);
			pose.Bones.Shrug *= std::exp(-dt / .15);
			pose.Bones.ToeBend[0] *= std::exp(-dt / .1);
			pose.Bones.ToeBend[1] *= std::exp(-dt / .1);
			if (in.Alive)
			{
				// Out cold, but breathing.
				Breath += dt * .3;
				const Vec3 rise{0, 0, (.5 - .5 * std::cos(2.0 * Pi * Breath)) * 1.1 * Ramp(Heavy.Falling(), 1.0, 3.0)};
				pose.Bones.Chest.Origin += rise;
				pose.Bones.Shoulder[0] += rise;
				pose.Bones.Shoulder[1] += rise;
			}
			return;
		}
		if (Fallen)
		{
			// Coming round: from where the body lies back to where its feet would stand.
			Fallen = false;
			Heap = pose.Bones;
			Begin(pose, in, ground);
		}
		const int steps = in.Recorded && in.Follow > .5 ? 1 : std::max(1, static_cast<int>(std::ceil(dt * 90.0 - 1e-6))); // a recording comes once a frame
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
	}
	/** The same where the ground is all there is: no walls, no tables. */
	template <typename Ground>
	void Update(BodyPose& pose, const GaitInput& in, double dt, const Ground& ground)
	{
		Update(pose, in, dt, ground, [&ground](const Vec3& at, double reach)
		{
			NearPlanes near;
			const GroundPoint under = ground(at.x, at.y, at.z);
			const double distance = (at.z - under.Z) * under.Normal.z;
			if (distance < reach)
			{
				near.Add(under.Normal, distance);
			}
			return near;
		});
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
		double Heel = 0.0;        // degrees that the heel comes up further, for a leg that would not reach
		bool Stair = false, Aimed = false;
		double Pace = 0.0;        // shares of the swing in a second when it began
		bool Early = false;       // down before the stride says so, because the body slowed
		double Seconds = 0.0;     // of a single step, 0 while the stride drives the foot
		double Landed = 0.0;
		double Down = 1e9;        // seconds since it came down
		double Fly = 1.0;         // share of the last stand that is over, for rolling over the toes
		Vec3 Astray;              // from where the recorded foot is to this one, and how far this one is turned against it
		double AstrayYaw = 0.0, AstrayPitch = 0.0;
		bool First = false;       // off from a stand
		bool Retraces = false;    // it goes after a recorded foot
		Vec3 Aside;               // off its place in the stance, because nobody stands like a statue
		double AsideYaw = 0.0;
		bool Fidgets = false;     // is set down anew though it stands well enough
		bool Opened = false;      // has taken the step of the turn that is going on
		double Waits = 0.0;       // seconds that it has wanted to leave the ground
	};
	static constexpr Vec3 Ball{14, 0, 0}; // from the ankle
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
		yaw = Lerp((side == 0 ? -9 : 11) + 7.0 * s * Outside, (rear ? 42 : -6) * s, hold);
		yaw = rear ? Lerp(yaw, 15.0 * s, crouch * Outside) : yaw;
		const Vec3 easy{side == 0 ? 2.5 : -2.5, Lerp(10.0, 18.5, Outside) * s, 0}, ready{rear ? Lerp(-16.0, -22.0, Outside) : 15.0, 15.5 * s, 0};
		const Vec3 kneeling{rear ? -63.0 : 25.0, 11.5 * s, 0};
		return (easy * (1.0 - hold) + (ready + Vec3{Under.x, Under.y * Bound, 0}) * hold) * (1.0 - crouch) + kneeling * crouch;
	}

	template <typename Ground>
	void Begin(const BodyPose& pose, const GaitInput& in, const Ground& ground)
	{
		Started = true;
		Last = in.Position;
		Looked = in.YawDeg;
		Stance = in.Faces ? Clamp(Wrap(in.FaceDeg - in.YawDeg), -38.0, 38.0) : 0.0;
		ChestLag = HipsLag = {Stance, 0.0};
		Luck = Fraction(std::fabs(in.Position.x) * .137 + std::fabs(in.Position.y) * .071 + .417);
		UntilShift = 4.0 * Luck;
		Rests = .7 * Bound;
		RootZ = {in.Position.z, 0.0};
		Moving = {};
		HipYaw = {};
		for (int i = 0; i < 2; ++i)
		{
			Foot& foot = Feet[i];
			foot = Foot();
			double yaw = 0.0;
			const Vec3 at = in.Position + Yawed(StandingAt(i, Fights, pose.Lean.Posture.Crouch, yaw), in.YawDeg + Stance);
			const GroundPoint g = ground(at.x, at.y, in.Position.z);
			foot.At = {at.x, at.y, g.Z};
			foot.Normal = g.Normal;
			foot.Yaw = in.YawDeg + Stance + yaw;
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
		if (in.Recorded)
		{
			Theirs = *in.Recorded;
		}
		const bool retraces = in.Recorded && in.Follow > .5 && afoot;
		Drive(flat, in.Wants, dt);
		Brake(in, afoot && !retraces, flat, crouch, dt);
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
		if (Outside > .5) // the trunk of somebody seen from outside doesn't change from walking to running at one moment
		{
			Now.Run = Runs.Step(Now.Run, 22.0, dt);
			Now.Sprint = Races.Step(Now.Sprint, 22.0, dt);
		}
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
		// Whoever is seen from outside goes ahead as people do who were recorded. Aside, backwards, on stairs, crouched and limping by the rules below.
		Strides = going && !retraces && Outside > .5 && off < (Strides ? 55.0 : 40.0) && crouch < (Strides ? .45 : .35) && in.Limp < .1 && std::fabs(Slope) < (Strides ? .16 : .1);
		Following.Step(retraces || Strides ? 1.0 : 0.0, 14.0, dt);
		Steady.Step(Strides ? 1.0 : 0.0, 14.0, dt);
		if (Strides)
		{
			// Whoever brakes hard takes short, quick steps, four in a second, and runs them as he ran before.
			const double brakes = Brakes();
			Lasts = std::max(flat, Lasts - Lerp(2500.0, 200.0, brakes) * dt);
			Forms = Form > 0.0 ? Forms : GaitFollow{Lasts, 0.0};
			Forms.Step(Lasts, 24.0, dt);
			Slowed = std::max(brakes, Slowed * std::exp(-dt / .25));
			Form = Lerp(Lasts, Forms.X, std::min(2.0 * Slowed, 1.0)); // out of braking he goes over softly, but whoever sets off has the stride of his speed at once
			Now.Duty = RecordedStrides::Duty(Form);
			Now.Length = Lerp(Now.Length, std::min(std::max(.46 * flat, 40.0), Now.Length), brakes);
		}
		else
		{
			Form = Lasts = 0.0;
		}
		if (going && !Going && !retraces)
		{
			// Off with the foot that is already behind, or with the good one's support if one is hurt. Whoever walks behind his sights
			// feels his way with the front one first.
			const double lead = Dot(Feet[1].At - Feet[0].At, {in.Velocity.x / flat, in.Velocity.y / flat, 0}) * (Strides && in.Aim > .5 && Feet[0].Down > .3 && Feet[1].Down > .3 ? -1.0 : 1.0);
			const int first = Feet[0].Swing ? 0 : Feet[1].Swing ? 1 : lead > 0.0 ? 0 : 1;
			Cycle = Fraction(DutyOf(first, in) + Lands(first, in));
		}
		Going = going && !retraces; // whoever goes on by the rules begins with the foot that is behind
		Twist(in, afoot && !retraces, going, off < 100.0 ? way : 0.0, dt);
		if (going)
		{
			Cycle = Fraction(Cycle + flat / Now.Length * dt);
			if (in.StrideCm > 0.0 && !retraces)
			{
				// The legs catch up or wait, they never step backwards in time: that would leave a foot far behind.
				double late = in.StridePhase / (2.0 * Pi) - .25 - Cycle;
				late -= std::floor(late + .2);
				const double pace = flat / Now.Length * dt;
				Cycle = Fraction(Cycle + Clamp(late * (1.0 - std::exp(-12.0 * dt)), -.7 * pace, 1.5 * pace));
			}
		}

		if (Strides)
		{
			// Their way straight ahead is the way that he goes, and his hips turn into it.
			Theirs = RecordedStrides::At(Form, Now.Length, Cycle);
			for (MotionFrame::Foot& foot : Theirs.Feet)
			{
				foot.At = Yawed({foot.At.x, 0, foot.At.z}, way) + Yawed({0, foot.At.y, 0}, HipYaw.X);
				foot.Yaw += HipYaw.X * 1.15;
			}
			Theirs.Hips.Yaw += HipYaw.X * .8;
		}
		Coast(dt);

		const bool resting = afoot && !going;
		Idle(in, resting && !Braking, crouch, dt);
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
			if (retraces || Strides)
			{
				Retrace(foot, i, in, flat, dt, ground);
				continue;
			}
			if (foot.Retraces)
			{
				// Back to the rules, from wherever the foot is.
				foot.Retraces = false;
				if (foot.Swing)
				{
					Lift(foot, going && at > duty ? (at - duty) / (1.0 - duty) : 0.0, going ? 0.0 : Lerp(.24, .1, foot.Done));
				}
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
			const double stance = in.YawDeg + Stance;
			const Vec3 place = in.Position + Yawed(StandingAt(i, Fights, crouch, yaw) + foot.Aside, stance) + Yawed({PushX.X * 1.5, PushY.X * 1.5, 0}, in.YawDeg);
			yaw += foot.AsideYaw;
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
			const Foot& other = Feet[1 - i];
			const double wrong = Wrap(stance + yaw - foot.Yaw);
			if (Outside > .5 && resting && !other.Retraces && std::fabs(wrong) > (Turns != 0.0 ? 1.0 : 12.0) && (other.Swing || (Turns != 0.0 && other.Opened)))
			{
				Pivot(foot, Clamp(wrong, -160.0, 160.0) * (1.0 - std::exp(-Lerp(5.0, 8.0, Hurry) * dt)));
			}
			if (Turns != 0.0 && other.Opened && !foot.Opened && !other.Swing)
			{
				// One step is enough for a turn: the other foot only turns on its ball, and he stands as he has come to stand.
				const Vec3 left = Yawed(foot.At - place, -stance);
				if (std::hypot(left.x, left.y) < 24.0)
				{
					foot.Aside += Vec3{left.x, left.y, 0};
				}
			}
			const Vec3 goal = in.Position + Yawed(StandingAt(i, Fights, crouch, yaw) + foot.Aside, stance) + Yawed({PushX.X * 1.5, PushY.X * 1.5, 0}, in.YawDeg);
			const double away = std::hypot(goal.x - foot.At.x, goal.y - foot.At.y), turned = std::fabs(wrong);
			double otherYaw = 0.0;
			const Vec3 otherPlace = in.Position + Yawed(StandingAt(1 - i, Fights, crouch, otherYaw) + other.Aside, stance);
			const double otherAway = std::hypot(otherPlace.x - other.At.x, otherPlace.y - other.At.y) + TurnCost(std::fabs(Wrap(stance + otherYaw + other.AsideYaw - other.Yaw)));
			const double error = away + TurnCost(turned);
			const double fits = Lerp(Lerp(5.0, Lerp(8.0, 15.0, Fights), Outside), 20.0, Ramp(Fastest, 60, 200)); // one step is enough after a stop, and nobody lifts a foot again for a hand's breadth
			const bool loose = Settling && error > fits;
			// Changing the stance for the other shoulder, the foot behind comes forward first, and the other one waits until it stands.
			const bool swaps = SinceSwap < .7 && otherAway > 5.0;
			const Vec3 facing = Yawed({1, 0, 0}, in.YawDeg);
			// Whoever sank into the knees to stop catches himself on both feet, and opens the stance on the way up, while the gun comes to the shoulder.
			const bool rises = Sunk.X > .8 && away < 48.0;
			// In a turn the foot on that side opens first, and the other one comes after.
			const bool opens = Turns != 0.0 && std::min(error, otherAway) > 9.0;
			const bool mine = rises ? false : swaps ? Dot(place - foot.At, facing) > Dot(otherPlace - other.At, facing) : opens ? (Turns > 0.0) == (i == 1) : error >= otherAway - 1e-9;
			const bool far = away > (SinceSwap < .7 ? 110.0 : Outside < .5 && Level > .5 && other.Done > .15 ? 26.0 : 70.0);
			if (resting && sitting <= 0.0 && ((!other.Swing && mine && (error > Lerp(17.0, 20.0, in.Hold) || loose || foot.Fidgets)) || far))
			{
				// The weight goes onto the other leg before a foot can leave the ground.
				Leaves = i;
				foot.Waits += dt;
				if (Bears.X * (i == 0 ? 1.0 : -1.0) > Lerp(.4, -.1, Hurry) || foot.Waits > .35 || Outside < .5 || far)
				{
					Settling = true;
					Lift(foot, 0.0, std::max(Lerp(foot.Fidgets ? .5 : .40, Lerp(.34, .24, Hurry), Ramp(error, 20, 60)), .3 * Ramp(Fastest, 100, 200)));
					foot.Fidgets = false;
					foot.Opened = Turns != 0.0;
				}
			}
			else
			{
				foot.Waits = 0.0;
				Leaves = Leaves == i ? -1 : Leaves;
				if (resting && !other.Swing && !loose && otherAway < Lerp(5.0, fits, Outside))
				{
					Settling = false;
				}
			}
		}
		if (Airborne && in.Grounded)
		{
			Dip.V -= Clamp(-FallSpeed, 0.0, 900.0) * .42;
			ChestBow.V += Clamp(-FallSpeed, 0.0, 900.0) * .22;
		}
		Airborne = !in.Grounded;
		FallSpeed = in.Grounded ? 0.0 : in.Velocity.z;

		const double nod = Nods * (1.0 - std::exp(-dt / .06)); // no weight sets off at once
		Nods -= nod;
		ChestBow.V += nod;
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

	/** Whoever leaves the stride doesn't freeze in it: the trunk swings on a little while it goes over to the rules. */
	void Coast(double dt)
	{
		double* const now[] = {&Theirs.Neck.x, &Theirs.Neck.y, &Theirs.Neck.z, &Theirs.Chest.Yaw, &Theirs.Chest.Bow, &Theirs.Chest.Roll,
			&Theirs.Hips.Yaw, &Theirs.Hips.Bow, &Theirs.Hips.Roll, &Theirs.Head.Yaw, &Theirs.Head.Bow, &Theirs.Head.Roll};
		for (size_t i = 0; i < std::size(now); ++i)
		{
			if (Strides)
			{
				Swings[i] = Strode ? (*now[i] - Swung[i]) / std::max(dt, 1e-4) : 0.0;
			}
			else
			{
				Swings[i] *= std::exp(-dt / .07);
				*now[i] += Swings[i] * dt;
			}
			Swung[i] = *now[i];
		}
		Strode = Strides;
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

	/**
	 * Nobody goes faster, slower or round a corner without setting the feet against it: ahead of the body to stop, behind it to get
	 * going, and to the outside of a bend. The trunk leans the other way. How far is measured on recorded people.
	 */
	void Drive(double flat, double wants, double dt)
	{
		Heading = flat > 5.0 ? Vec3{Speed.x, Speed.y, 0} * (1.0 / std::max(std::hypot(Speed.x, Speed.y), 1e-6)) : Heading;
		const Vec3 all = Strides || (Braking && Outside > .5) ? Push * (1.0 / 560.0) : Vec3{};
		const Vec3 now = all * (1.0 / std::max(Length(all), 1.0));
		Effort = {EffortX.Step(now.x, 21.0, dt), EffortY.Step(now.y, 21.0, dt), 0};
		const double along = Dot(Effort, Heading);
		// The last braking step comes down nearly where he will stand.
		Footing = Heading * -(along < 0.0 ? Lerp(8.0, 21.0, Ramp(flat, 80, 420)) * along : 16.0 * along) - (Effort - Heading * along) * 20.0;
		Fastest = std::max(flat, Fastest - 150.0 * dt);
		// The knees take the speed: he is lowest when he comes to a halt, with both feet under him, and only then stands up again.
		// Whoever only slows down for a corner stays up on his legs.
		const double sinks = Brakes() * Ramp(Fastest, 120, 420) * Lerp(1.0, .4, Ramp(wants, 60, 180));
		Sunk.Step(sinks, sinks > Sunk.X ? 13.0 : 7.5, dt);
	}

	/** Whoever stops out of a run leaves the stride: the weight stays behind the feet until they have caught it. */
	void Brake(const GaitInput& in, bool afoot, double flat, double crouch, double dt)
	{
		const Vec3 dir = flat > 1.0 ? Vec3{in.Velocity.x / flat, in.Velocity.y / flat, 0} : StopWay;
		const double against = -Dot(Push, dir), size = Length(Push);
		// Somebody seen from outside keeps to his stride until the last step, see Drive().
		const bool stops = Strides ? flat < 155.0 && flat > 40.0 : flat > 230.0;
		if (!Braking && Going && afoot && stops && crouch < .3 && in.Limp < .3 && against > 500.0 && against > .85 * size)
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
				const double nods = Yawed(StopWay, -in.YawDeg).x; // the weight comes forward over the front leg
				ChestBow.V += Outside > .5 ? 0.0 : 55.0 * Stopped.X * nods;
				Nods = Outside > .5 ? 80.0 * Ramp(Fastest, 60, 450) * nods : 0.0;
			}
		}
		Stopped.Step(Braking ? Ramp(Haste, 180, 560) * Ramp(flat, 60, 380) : 0.0, Braking ? Lerp(12.0, 20.0, Ramp(flat, 200, 400)) : 10.0, dt);
		StopAt = in.Position + StopWay * (Outside > .5 ? GuardLegs::StopsIn(flat) : StopsIn(flat));
	}

	/** Where a foot of somebody who brakes should come down in so many seconds: where it will stand in the end, or as near as the leg reaches. */
	Vec3 BrakesAt(int side, const GaitInput& in, double flat, double seconds, double& yaw) const
	{
		const Vec3 place = StopAt + Yawed(StandingAt(side, Fights, 0.0, yaw), in.YawDeg);
		const double covered = std::min(flat * seconds * (1.0 - .9 * seconds * 1.0), Outside > .5 ? GuardLegs::StopsIn(flat) : StopsIn(flat));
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
	double TurnCost(double degrees) const { return .35 * (Outside > .5 ? 1.0 : 1.0 - Ramp(Spin, 15, 45)) * degrees; }

	/** A foot that bears the weight turns on its ball, which stays where it is. */
	static void Pivot(Foot& foot, double degrees)
	{
		const Vec3 ball = foot.At + Yawed(Ball, foot.Yaw);
		foot.Yaw += degrees;
		foot.At = ball - Yawed(Ball, foot.Yaw);
	}

	/**
	 * Nobody turns like a figure on a plate. The eyes and the head are there first, the shoulders with the gun follow, then the
	 * hips, and a foot opens to the new side. Somebody calm only turns his head to look at something, and the shoulders help when
	 * it is far to the side. All of this in degrees against the look, with which the body frame turns.
	 */
	void Twist(const GaitInput& in, bool afoot, bool going, double way, double dt)
	{
		const double looked = Wrap(in.YawDeg - Looked);
		Looked = in.YawDeg;
		LookRate += (looked / dt - LookRate) * (1.0 - std::exp(-30.0 * dt));
		if (in.Shouldered < .5 || !afoot)
		{
			ChestLag = HipsLag = {};
			ChestTurns = 0.0;
			Stance = Turns = 0.0;
			return;
		}
		ChestLag.X = Clamp(ChestLag.X - looked, -110.0, 110.0);
		HipsLag.X = Clamp(HipsLag.X - looked, -150.0, 150.0);
		Stance = Wrap(Stance - looked);
		const double calm = in.Carry * (1.0 - in.Aim) * (1.0 - in.Alert);
		Hurry = 1.0 - calm;
		// Where the body belongs. Whoever walks about calmly goes on facing his way, whatever he looks at.
		const double base = going ? way * calm : in.Faces ? Clamp(Wrap(in.FaceDeg - in.YawDeg), -120.0, 120.0) : 0.0;
		// The neck gives so much, and the shoulders never go before the eyes.
		const double neck = 38.0 * calm, chest = Clamp(Clamp(base, -neck, neck), std::min(ChestLag.X, 0.0), std::max(ChestLag.X, 0.0));
		ChestLag.Step(chest, Lerp(7.0, Lerp(14.0, 20.0, in.Aim), Hurry), dt);
		const double most = Lerp(75.0, Lerp(15.0, 9.0, in.Aim), Hurry); // an arm at the gun is only so long
		ChestLag.X = Clamp(ChestLag.X, -1.5 * most, 1.5 * most);
		ChestTurns = ChestLag.X * std::pow(1.0 + std::pow(ChestLag.X / most, 4.0), -.25); // and it gives more and more slowly
		const double hips = Lerp(.7 * base + .3 * chest, base, Ramp(std::fabs(Wrap(base - Stance)), 10, 25));
		HipsLag.Step(Clamp(hips, std::min(HipsLag.X, ChestLag.X), std::max(HipsLag.X, ChestLag.X)), Lerp(5.0, 12.0, Hurry), dt);
		HipsLag.X = Clamp(HipsLag.X, ChestLag.X - 42.0, ChestLag.X + 42.0);
		if (going)
		{
			Stance = base;
			Turns = 0.0;
			return;
		}
		// The feet go where the body will face, as soon as the shoulders are on their way there.
		const double off = Wrap(base - Stance);
		if (std::fabs(off) > 14.0 && Wrap(ChestLag.X - Stance) * (off > 0.0 ? 1.0 : -1.0) > Lerp(12.0, 6.0, Hurry))
		{
			Turns = off > 0.0 ? 1.0 : -1.0;
			Stance = base;
			SinceTurn = 0.0;
			for (Foot& foot : Feet)
			{
				foot.Aside = {};
				foot.AsideYaw = 0.0;
				foot.Opened = false;
			}
		}
		SinceTurn += dt;
		Turns = SinceTurn > 1.2 ? 0.0 : Turns;
	}

	/** Standing about: the weight goes from one leg to the other, and now and then a foot is set down anew. */
	void Idle(const GaitInput& in, bool resting, double crouch, double dt)
	{
		const bool idles = Outside > .5 && resting && Turns == 0.0 && Fastest < 100.0 && crouch < .5;
		UntilShift = idles ? UntilShift - dt : std::max(UntilShift, 1.5);
		if (idles && UntilShift <= 0.0)
		{
			const double calm = in.Carry * (1.0 - in.Aim) * (1.0 - in.Alert);
			UntilShift = Lerp(3.0, 8.0, Roll());
			Rests = (Rests * Bound > 0.0 ? -Bound : Bound) * Lerp(.55, 1.0, Roll()) * Lerp(.45, 1.0, calm);
			if (calm > .5 && Roll() < .45)
			{
				Foot& foot = Feet[Rests > 0.0 ? 0 : 1]; // the one without the weight
				foot.Aside = {Lerp(-5.0, 9.0, Roll()), Lerp(0.0, 5.0, Roll()) * (Rests > 0.0 ? -1.0 : 1.0), 0};
				foot.AsideYaw = Lerp(0.0, 14.0, Roll()) * (Rests > 0.0 ? -1.0 : 1.0);
				foot.Fidgets = true;
			}
		}
		const int air = Feet[0].Swing ? 0 : Feet[1].Swing ? 1 : Leaves;
		const double bears = !resting ? 0.0 : air == 0 ? 1.0 : air == 1 ? -1.0 : Rests;
		Bears.Step(Outside > .5 ? bears : 0.0, air >= 0 ? Lerp(9.0, 14.0, Hurry) : 3.2, dt);
	}
	/** Chance, but the same one every time the same thing happens. */
	double Roll()
	{
		Luck = Fraction((Luck + .3719) * 743.17);
		return Luck;
	}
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
			target = in.Position + Yawed(StandingAt(side, Fights, crouch, yaw) + foot.Aside, in.YawDeg + Stance) + Yawed({PushX.X * 1.5, PushY.X * 1.5, 0}, in.YawDeg);
			yaw += in.YawDeg + Stance + foot.AsideYaw;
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
		const double height = share >= 0.0 ? Lerp(Lerp(3.5, 13.0, run), 27.0, sprint) * Lerp(.6, 1.0, std::max(Forwards, 0.0)) + 1.5 * crouch : (2.0 + .10 * std::min(reach, 60.0)) * (1.0 - Ramp(-climb, 1, 8)); // no higher if it is in the air already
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
		const double top = std::max(trail, foot.FromPitch * (share >= 0.0 ? 1.0 : .5)); // a last step is drawn in low
		const double pitch = t < .28 ? Lerp(foot.FromPitch, top, Smooth(t / .28)) : Lerp(top, on, Smooth((t - .28) / Lerp(.5, .62, run)));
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

	/**
	 * A foot does what the recorded one does. Where that one stands this one stays put, even if the body goes a little faster or
	 * slower than theirs, and the next step makes up for it.
	 */
	template <typename Ground>
	void Retrace(Foot& foot, int side, const GaitInput& in, double flat, double dt, const Ground& ground)
	{
		constexpr double Reaches = 70.0; // up or down: whoever goes over an edge does not leave a foot behind up there
		const MotionFrame::Foot& theirs = Theirs.Feet[side];
		const Foot& other = Feet[1 - side];
		const Vec3 hips = Strides ? Seat : Vec3{Under.x, Under.y * Bound + Aside, 0}; // of somebody who stands still, a recording has the rest
		// Bent over a gun he has more of his weight in front of the hips, and so his feet. More still with it hanging on the chest.
		const Vec3 at = in.Position + Yawed({theirs.At.x + hips.x, theirs.At.y + hips.y, 0}, in.YawDeg) + (Strides ? Footing + Heading * (in.Hold * (2.0 * (1.0 - in.Carry) * Lerp(.6, 1.0, in.Aim) + 8.0 * in.Carry)) : Vec3{});
		const double yaw = in.YawDeg + theirs.Yaw, away = std::hypot(foot.At.x - at.x, foot.At.y - at.y);
		const bool stands = theirs.Stands > .5;
		if (!foot.Retraces)
		{
			foot.Retraces = true;
			foot.Seconds = 0.0;
			foot.Height = foot.Swing ? in.Position.z : foot.At.z;
			foot.Astray = foot.At - Vec3{at.x, at.y, foot.Height + theirs.At.z};
			foot.AstrayYaw = Wrap(foot.Yaw - yaw);
			foot.AstrayPitch = foot.Pitch - theirs.Pitch;
		}
		bool fresh = false;
		if (!foot.Swing)
		{
			const bool lost = away > (other.Swing ? 34.0 : 16.0) + .05 * flat + Length(Footing) || (std::fabs(Wrap(foot.Yaw - yaw)) > 40.0 && !other.Swing) || std::fabs(foot.At.z - in.Position.z) > Reaches;
			if (stands && !lost)
			{
				foot.Pitch += (theirs.Pitch - foot.Pitch) * (1.0 - std::exp(-38.0 * dt));
				foot.FromPitch = theirs.Pitch;
				return;
			}
			foot.Swing = true;
			foot.Astray = {foot.At.x - at.x, foot.At.y - at.y, 0};
			foot.AstrayYaw = Wrap(foot.Yaw - yaw);
			foot.AstrayPitch = foot.Pitch - (stands ? theirs.Pitch : foot.FromPitch); // against a moment ago, or the heel would stop for one
			foot.Height = foot.At.z;
			foot.Done = 0.0;
			foot.Seconds = stands ? .26 : 0.0; // a step of its own, to where the recorded foot is
			fresh = true;
			foot.First = !stands && std::hypot(foot.Astray.x, foot.Astray.y) > 10.0 && theirs.Done < .6;
			foot.From = foot.At;
			foot.FromYaw = foot.Yaw;
			foot.FromPitch = foot.Pitch;
			foot.Start = theirs.Done;
		}
		else if (stands && foot.Seconds <= 0.0 && (std::hypot(foot.Astray.x, foot.Astray.y) > 4.0 || foot.At.z > foot.Height + 3.0))
		{
			foot.Astray = {foot.At.x - at.x, foot.At.y - at.y, 0}; // the recording was changed for another one while this foot was in the air
			foot.Seconds = .2;
			foot.Done = .5;
			fresh = true;
		}
		const GroundPoint under = ground(at.x, at.y, in.Position.z);
		foot.Height = Clamp(MoveTowards(foot.Height, under.Z, 420.0 * dt), in.Position.z - Reaches, in.Position.z + Reaches);
		foot.Normal = Normalized(foot.Normal + (under.Normal - foot.Normal) * (1.0 - std::exp(-20.0 * dt)));
		double left = 1.0, high = theirs.At.z * Lerp(1.0, Lerp(.25, 1.0, Ramp(flat, 180, 480)), Strides ? Brakes() : 0.0); // the last steps of a stop go close to the ground
		const auto arc = [&] { return foot.Seconds > 0.0 ? (3.0 + .08 * std::min(away, 60.0)) * std::sin(Pi * foot.Done) : 0.0; };
		if (fresh)
		{
			foot.Astray.z = foot.At.z - foot.Height - high - arc(); // it starts from where it is, also if the recorded one is high up already
		}
		if (foot.Seconds > 0.0)
		{
			const double before = 1.0 - Smooth(foot.Done);
			foot.Done = std::min(foot.Done + dt / foot.Seconds, 1.0);
			left = (1.0 - Smooth(foot.Done)) / std::max(before, 1e-6);
			high += arc();
		}
		else
		{
			left = std::exp(-dt / .09);
			foot.Done = std::max(theirs.Done, stands ? 1.0 : 0.0);
		}
		foot.Astray = foot.Astray * left;
		foot.AstrayYaw *= left;
		foot.AstrayPitch *= left;
		foot.At = {at.x + foot.Astray.x, at.y + foot.Astray.y, foot.Height + std::max(high + foot.Astray.z, 0.0)};
		foot.Yaw = yaw + foot.AstrayYaw;
		foot.Pitch = theirs.Pitch + foot.AstrayPitch;
		if (foot.First)
		{
			// Off from a stand: straight to where the foot will land, and not first back to where a stride would have left it.
			const double done = stands ? 1.0 : Ramp(theirs.Done, foot.Start, 1.0), t = Smooth(done), over = 6.0 * std::sin(Pi * done) * std::sin(Pi * done);
			const double lands = RecordedStrides::At(Form, Now.Length, side == 1 ? 0.0 : .5).Feet[side].At.x, now = Dot(Yawed({theirs.At.x, theirs.At.y, 0}, in.YawDeg), Heading);
			const Vec3 there = at + Heading * (Strides ? lands - now : 0.0);
			foot.At = {Lerp(foot.From.x, there.x, t), Lerp(foot.From.y, there.y, t), Lerp(foot.From.z, foot.Height + high, t) + over};
			foot.Yaw = yaw + Wrap(foot.FromYaw - yaw) * (1.0 - t);
			foot.Pitch = Lerp(foot.FromPitch, theirs.Pitch, t) + 30.0 * std::sin(Pi * done) * std::sin(Pi * done) * (1.0 - done); // the heel comes up first
			foot.Astray = {};
			foot.AstrayYaw = foot.AstrayPitch = 0.0;
			foot.First = done < 1.0;
		}
		if (stands && foot.Done >= 1.0)
		{
			foot.At.z = foot.Height;
			foot.First = false;
			foot.Swing = false;
			foot.Seconds = 0.0;
			foot.Landed = Clamp(.25 + flat / 620.0, .15, 1.0);
			foot.Fly = foot.Down = 0.0;
			if (!Strides)
			{
				Cycle = Fraction(Cycle + (Fraction((side == 1 ? 0.0 : .5) - Cycle + .5) - .5) * .5);
			}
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
	static Vec3 Knee(const Vec3& hip, const Vec3& ankle, const Vec3& front, double thigh, double shin, double relaxed, Vec3& hinge)
	{
		const double Easy = Lerp(.95, .985, relaxed);
		const Vec3 line = ankle - hip;
		const double full = thigh + shin, r = std::max(Length(line) / full, .2);
		const double bent = r < Easy ? r : Easy + (1.0 - Easy) * (1.0 - std::exp(-(r - Easy) / (1.0 - Easy))), stretch = r / bent;
		const double d = bent * full, x = (thigh * thigh - shin * shin + d * d) / (2.0 * d);
		const Vec3 along = Normalized(line, {0, 0, -1}), out = Normalized(front - along * Dot(front, along), {1, 0, 0});
		hinge = Cross(out, along) ;
		return hip + along * (x * stretch) + out * std::sqrt(std::max(thigh * thigh - x * x, 0.0));
	}

	void Solve(BodyBones& b, BodyPose& pose, const GaitInput& in, double dt)
	{
		const double crouch = pose.Lean.Posture.Crouch, sit = pose.Lean.Posture.Down, up = 1.0 - sit;
		// What a recorded person does takes the place of the rules for steps, swaying and leaning into the way.
		const double theirs = Following.X * up, own = 1.0 - theirs, walks = Moving.X * up;
		const double go = walks * own, run = Now.Run * go, sprint = Now.Sprint * go, lean = pose.Lean.AngleDeg, hold = in.Hold;
		// All guns are drawn at one height, so whoever holds one brings their eyes to it, tall or short.
		const double stature = in.Stature * (1.0 - hold);
		const double turn = 2.0 * Pi, right = std::cos(turn * (Cycle + .02)); // 1 with the right leg in front, -1 with the left
		const double stand = std::cos(turn * (Cycle - Now.Duty * .5));        // 1 over the right foot, -1 over the left
		const double twice = std::cos(2.0 * turn * (Cycle - Now.Duty * .5));   // 1 over either foot
		const double breath = std::sin(turn * Breath), deep = Lerp(.5, 1.7, Tired);
		const double idle = (1.0 - walks) * own * up * (1.0 - .6 * crouch);
		const double shift = (std::sin(Time * .47) + .6 * std::sin(Time * .29 + 1.7)) * Handed * (1.0 - .7 * in.Shouldered); // from one leg to the other and back, see also Idle()
		const double limp = in.Limp * up, bad = in.LimpSide < 0.0 ? -1.0 : 1.0;
		const double onBad = limp * go * Ramp(stand * bad, -.1, .8);
		const Vec3 pull = Yawed(Pull, -in.YawDeg) * (1.0 / 1700.0);
		const double leans = 1.0 - theirs * (1.0 - Steady.X); // a stride at an even speed says nothing about getting there
		const double ahead = Clamp(pull.x, -1.0, 1.0) * leans, aside = Clamp(pull.y, -1.0, 1.0) * leans;
		const double ready = hold * (1.0 - std::max(sprint, in.Carry)), carry = hold * in.Carry;
		const double stance = Squared.Step(in.Stance * in.Shouldered, 9.0, dt) * ready, isosceles = std::max(stance, 0.0), bladed = std::max(-stance, 0.0);

		const double relaxed = in.Shouldered * in.Carry * (1.0 - Wary.X) * up * (1.0 - Now.Run * walks) * (1.0 - Sunk.X); // on straight legs, as people stand and walk who have time
		const double poised = in.Shouldered * carry * Wary.X * (1.0 - walks) * up; // waits behind a corner with the gun down, ready to bring it up

		// Somebody who means to shoot leans into the gun: weight over the front foot, back round, the shoulder up
		// behind the stock and the head pushed out over it. Before the gun comes up it is half of that already.
		const double into = in.Shouldered * (ready + poised) * up;

		// Somebody left-handed is the same person in a mirror. While the gun changes shoulders the trunk comes round through square.
		const double toGun = lean * Handed, corner = in.Corner * Handed; // positive on the side of the gun

		// How the trunk is held. The chest turns against the hips and stays quiet behind a gun.
		Tilt chest, hips, head;
		const double steady = 1.0 - .75 * std::max(ready, in.Aim);
		chest.Bow = Lerp(0.0, 3.0, ready) + 2.5 * go + 5.0 * run * Forwards + 10.0 * sprint + 7.5 * ahead * up + 1.4 * run * twice + 15.0 * crouch * (1.0 - sit)
			+ 7.0 * limp + 9.0 * sit - Lerp(.32, .22, ready) * pose.AimPitchDeg * (1.0 - .5 * sit) - .55 * breath * deep + ChestBow.X
			+ carry * go * (5.0 * run + 3.0 * sprint) + into * Lerp(6.0, 9.0, in.Aim) * (1.0 - .6 * crouch) + 34.0 * in.Hunch * up * (1.0 - .6 * crouch);
		chest.Roll = (2.4 * go * (1.0 - run) + 1.2 * run) * stand * steady + 8.0 * aside * up + 6.0 * onBad * bad + .8 * idle * shift + ChestRoll.X;
		chest.Yaw = (17.0 * (ready * (1.0 - .35 * sit) + poised) + 10.0 * (hold - ready - poised) * up * (1.0 - relaxed) + 9.0 * bladed - 14.0 * isosceles) * Handed + (Lerp(5.0, 9.0, Now.Run) + 3.0 * sprint) * go * right * Lerp(.28, 1.0, steady) * (1.0 + .35 * carry) + ChestYaw.X;
		const double twisted = Wrap(Feet[0].Yaw + Wrap(Feet[1].Yaw - Feet[0].Yaw) * .5 - in.YawDeg - Lerp(1, 16.5 * Handed, Fights)), turned = Clamp(twisted, -50.0, 50.0) * (1.0 - Ramp(std::fabs(twisted), 110, 180));
		hips.Yaw = 15.0 * (ready + poised) * Handed + HipYaw.X * go * .8 + turned * .45 * (1.0 - walks) * own * up * (1.0 - in.Shouldered) - (Lerp(5.0, 7.5, Now.Run) + 4.0 * sprint) * go * right * Forwards;
		// Somebody who kneels bows, and with the chest turned right that takes the ribs and the belly out to the left, 5 cm at
		// the waist. At a left corner the chest turns the other way and the front knee comes in, so that they stay behind it as
		// they do at a right one. The feet stay where they are.
		const double tucked = std::max(AtLeft.Step(corner < 0.0 ? 1.0 : 0.0, 14.0, dt), Ramp(-toGun, 0, 14)) * crouch * ready * (1.0 - walks) * up;
		chest.Yaw -= 22.0 * tucked * Handed;
		hips.Yaw -= 10.0 * tucked * Handed;
		hips.Roll = -(Lerp(3.2, 4.0, Now.Run) * go * stand) * (1.0 - .6 * crouch) - 2.2 * idle * shift - 5.0 * onBad * bad + (Buckle[1].X - Buckle[0].X) * 11.0;
		hips.Bow = .42 * chest.Bow + 3.0 * run - 16.0 * sit;
		chest.Yaw += (hips.Yaw - 15.0 * (ready + poised) * Handed) * .22;
		// See Twist().
		const double stands = in.Shouldered * up;
		chest.Yaw += ChestTurns * stands;
		hips.Yaw += HipsLag.X * stands * (1.0 - walks);
		const double square = 1.0 - (1.0 - in.Shouldered) * std::max({AtEdge.Step(corner < 0.0 ? 1.0 : .6 * corner, 14.0, dt), Ramp(-toGun, 0, 14), .6 * Ramp(toGun, 0, 14)}); // 1 with the gun in the shoulder as it should be
		// Seen from outside, the chest squares up behind a stock and moves over to the left under the head, so that the butt
		// stands between collarbone and shoulder and not at the throat, and the head has to tip less to reach the sights.
		const double cheek = in.Shouldered * in.Aim * ready * (1.0 - isosceles), pocket = cheek * square;
		head.Bow = -Lerp(.85, .6, ready) * pose.AimPitchDeg + 3.0 * in.Aim + into * Lerp(6.0, 10.0, in.Aim) + 14.0 * in.Hunch * up + .5 * breath * deep * .3 + HeadBow.X;
		head.Roll = ((7.0 + 9.0 * square * ready) * in.Aim * (1.0 - .85 * isosceles) - 10.5 * pocket) * Handed + HeadRoll.X;
		head.Yaw = 2.0 * in.Aim * Handed + Clamp(LookRate * .07, -18.0, 18.0) * (1.0 - in.Aim) * stands; // the eyes are always a little ahead
		head.Bow += Ramp(std::fabs(LookRate), 40, 240) * 4.0 * (1.0 - in.Aim) * stands;

		// Where the head goes: with the aim, and a little with every step. Over a gun it stays level, because the player
		// looks from there: what hides these eyes from others has to hide the others from the player.
		const double low = RootZ.X - in.Position.z;
		const double wave = (1.5 * (1.0 - Now.Run) - 3.4 * Now.Run - .6 * Now.Sprint) * go * twice * (1.0 - .4 * crouch) * (1.0 - .85 * ready);
		const double sag = (Lerp(1.0 - relaxed, 2.8, sprint) * up * (1.0 - crouch) + (1.2 + 2.2 * Now.Run + 1.8 * Now.Sprint) * go * (1.0 - .5 * crouch)) * (1.0 - ready) + 2.4 * limp * up;
		double height = low + wave - sag - 3.6 * onBad + .25 * breath * deep * up + (Dip.X < 0.0 ? Dip.X : Dip.X * .3) * up + stature * (1.0 - .5 * crouch) * up + 3.2 * relaxed * (1.0 - crouch);
		height -= (Buckle[0].X + Buckle[1].X) * 5.0 * up;
		const Vec3 eye = pose.AimPoint({0, 0, 165});
		Vec3 centre = eye + Vec3{3.0 * in.Aim + 2.5 * ahead * up + (2.0 + 2.0 * carry) * sprint + 7.0 * carry * go * run, (.9 * go * stand + .7 * idle * shift) * steady + 2.0 * onBad * bad, height};
		// The stock runs along the right cheek and not into the mouth. Before it comes up he already stands to its left, see ShoulderedHold.
		centre = centre - (pose.AimPoint({0, 1, 0}) - pose.AimPoint({})) * ((6.0 * pocket + 4.0 * (cheek - pocket) + 6.0 * in.Shouldered * (1.0 - in.Aim) * (ready + poised) * (1.0 - isosceles)) * Handed);

		// Whoever brakes hard leans back against it and sinks into the knees.
		const Vec3 against = Yawed(StopWay, -in.YawDeg) * (Stopped.X * up * (1.0 - .4 * ready)); // less with the gun up, or the arms would not reach it
		chest.Bow -= 21.0 * against.x;
		chest.Roll -= 16.0 * against.y;
		hips.Bow -= 13.0 * against.x;
		hips.Roll -= 5.0 * against.y;
		head.Bow += 3.0 * against.x;
		const double heavy = Ramp(Haste, 330, 560);
		centre += against * (-5.0 * heavy * hold) + Vec3{0, 0, -11.0 * hold * (1.0 - .4 * ready) * heavy * Stopped.X * up};

		// The same for somebody seen from outside, all the way from a run to standing, and from standing to a run.
		const Vec3 effort = Yawed(Effort, -in.YawDeg) * (up * (1.0 - .45 * in.Aim));
		const Vec3 sunk = Yawed(Heading, -in.YawDeg) * (Sunk.X * up); // he stops with his knees and his seat, and the trunk stays bowed over the feet
		const double pushes = Smooth(effort.x * 1.6 + .5); // 0 while he brakes and 1 while he gets faster, and over from one to the other bit by bit
		chest.Bow += Lerp(5.0, 17.0, pushes) * effort.x + 25.0 * sunk.x;
		chest.Roll += 11.0 * effort.y - 5.0 * sunk.y;
		hips.Bow += 4.0 * effort.x + 9.0 * sunk.x;
		head.Bow -= 3.0 * effort.x + 8.0 * sunk.x;
		centre += Vec3{Lerp(2.0, 6.0, pushes) * effort.x, 3.0 * effort.y, -4.0 * Length(effort) - 10.5 * Sunk.X * up};

		const Suffering pain = Hurting(in, sit);
		chest.Bow += pain.Chest.Bow;
		chest.Roll += pain.Chest.Roll;
		chest.Yaw += pain.Chest.Yaw;
		hips.Roll += pain.Hips.Roll;
		head.Bow += pain.Head.Bow;
		head.Roll += pain.Head.Roll;
		head.Yaw += pain.Head.Yaw;
		centre += pain.Shift;
		// The weight on one leg: the hips go over it, and the other side of them hangs down.
		const Vec3 apart = Yawed(Feet[1].At - Feet[0].At, -in.YawDeg);
		const Vec3 over = Vec3{apart.x, apart.y, 0} * (1.0 / std::max(std::hypot(apart.x, apart.y), 12.0) * Bears.X * stands);
		hips.Roll -= 5.0 * Bears.X * stands;
		chest.Roll += 2.2 * Bears.X * stands;
		centre += over * (4.4 * (1.0 - .7 * in.Aim));
		// Ribs and gun lean as one, the neck keeps the head a little more level, and the hips take two fifths of it: so do people
		// who were filmed looking round a corner. The waist bends for the rest.
		BoneFrame level; // the head as if it leaned as far as the gun, to hang the ribs on
		const auto bend = [&]
		{
			// Seen from outside the back arches over, more with every joint: hips and legs stay where they are, and the head ends nearly flat.
			level = FrameOf(head, lean * Lerp(1.0, 1.3, stands));
			b.Head = FrameOf(head, lean * Lerp(.92, 1.75, stands));
			b.Chest = FrameOf(chest, lean * Lerp(1.0, 1.2, stands));
			b.Pelvis = FrameOf(hips, lean * Lerp(.4, .1, stands));
		};
		bend();
		const Vec3 neck{-1.5, 0, 150}, ribs{-2, 0, 114}, sacrum{-2, 0, 98};
		Vec3 sway = over * 3.8 + Vec3{0, 1.7 * go * (1.0 - .5 * run) * stand + 2.0 * idle * shift + 2.0 * onBad * bad, 0};
		const double rushes = in.Shouldered * carry * (1.0 - (1.0 - Now.Run * walks) * (1.0 - Clamp(Sunk.X, 0.0, 1.0))) * up; // runs with the head low and ahead of the shoulders, chin down, the eyes on where he goes
		const double leansBack = relaxed * (1.0 - walks); // only while he stands
		const double strolls = relaxed * walks; // goes his rounds: the ribs a little forward over the belt, the upper back round and the head ahead of it
		head.Bow += 11.0 * rushes - 1.0 * relaxed + 6.0 * strolls;
		chest.Bow += 1.5 * rushes - 2.0 * leansBack + 6.0 * strolls + 5.0 * into * in.Aim * in.Shouldered * (1.0 - crouch) * (1.0 - Ramp(pose.AimPitchDeg, 5, 25)); // who looks up straightens for it
		hips.Bow += 7.0 * leansBack; // after a photo of a soldier: the small of the back is hollow, the vest pulls the shoulders back behind the ears, and the head comes forward over it
		sway.x += 1.5 * leansBack - 5.0 * strolls - 6.0 * rushes; // on the way the hips stay behind the ribs, so that a foot lands in front of them
		centre += Vec3{5.0, 0, 5.5 * (1.0 - std::max(Sunk.X, Clamp(Stopped.X, 0.0, 1.0))) - 1.0} * rushes + Vec3{4.0, 0, -3.0} * strolls; // runs tall, on long legs, and walks with the whole sole on the floor
		bend();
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
			+ Vec3{-5.5 + 4.5 * isosceles, 0, 1.0 - crouch} * (into * Lerp(.8, 1.0, in.Aim)) // the head goes out in front, over the stock
			+ Vec3{-5.0, 0, -1.0} * rushes + Vec3{-5.5, 0, 0} * leansBack + Vec3{-5.0, 0, -.5} * strolls;
		// A head that ends nearly flat would lift the ribs off the belt: the neck gives some of that, and the hips come along a little.
		const double leant = stands * lean / LeanPose::FullLeanDeg * (1.0 - crouch);
		const Vec3 settles{0, 0, -4.0 * std::fabs(leant)};
		sway.y += 1.5 * leant;
		double slide = 0.0; // how far the hips have come down out of the ribs, under the shirt
		const auto hang = [&]
		{
			Pin(b.Head, {0, 0, 165}, centre + nod);
			Pin(level, {0, 0, 165}, centre + nod);
			Pin(b.Chest, neck, level.Point(neck) - kept + b.Chest.Turn(brace) + settles);
			// The spine bends evenly between ribs and hips, so the hips are where the chest and the tilt of both put them.
			Pin(b.Pelvis, sacrum, b.Chest.Point(ribs) - Normalized(b.Chest.Z + b.Pelvis.Z) * (ribs.z - sacrum.z + slide) + sway);
		};
		hang();
		pose.Sway = {};
		pose.TurnedDeg = 0.0;
		if (theirs > 0.0)
		{
			// The recorded person turns and sways around this stance. Their hips go where they went, not where these ribs would hang them.
			const Vec3 standing = b.Pelvis.Point(sacrum);
			const auto add = [](Tilt& to, const MotionFrame::Tilt& more, double share)
			{
				to.Yaw += more.Yaw * share;
				to.Bow += more.Bow * share;
				to.Roll += more.Roll * share;
			};
			// Over an aimed gun the knees and the waist take up the steps.
			const double above = theirs * (1.0 - .65 * in.Aim * Steady.X);
			add(chest, Theirs.Chest, above);
			add(hips, Theirs.Hips, theirs);
			add(head, Theirs.Head, above);
			pose.Sway = Theirs.Neck * above;
			pose.TurnedDeg = Theirs.Chest.Yaw * above * (1.0 - in.Aim) * (1.0 - Steady.X); // somebody who only goes his way points the gun where he looks
			centre += pose.Sway;
			bend();
			hang();
			sway += (standing + Theirs.Middle * theirs - b.Pelvis.Point(sacrum)) * (1.0 - Steady.X);
			hang();
		}

		// Feet into the body frame, and the body down to where both of its legs still reach.
		// Behind a stock the chest comes up, and the eyes stay at the height of somebody who stands straight: only a taller man
		// has his heels on the ground then, and his knees bent a little.
		const double tall = (2.4 + 3.4 * Ramp(toGun, 0, LeanPose::FullLeanDeg)) * hold * (1.0 - crouch) * up;
		const double leg = 42.1 + (stature + tall) * .5, calf = 42.2 + (stature + tall) * .5;
		Sole soles[2];
		double drop = 0.0;
		for (int i = 0; i < 2; ++i)
		{
			Foot& foot = Feet[i];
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
			const double weight = foot.Swing ? std::max(Smooth(foot.Done * 2.0 - 1.0), 1.0 - Smooth(foot.Done * Lerp(3.0, 5.0, Level))) : 1.0;
			const double full = (leg + calf) * Lerp(1.03, Lerp(.985, 1.0, std::max(ready * walks, relaxed)), weight); // from one to the other bit by bit, or the knee flicks as the foot leaves the floor
			const double lifts = std::max(ready, relaxed * walks);
			foot.Heel = foot.Swing ? foot.Heel * std::exp(-dt / .05) : 0.0; // it doesn't drop back in the moment the toes leave the floor
			if (lifts > 0.0 && sit <= 0.0)
			{
				// Starting, stopping and turning round leave a foot far off. What the waist cannot give then, the heel does. So it
				// does at the end of every step of somebody who walks upright.
				const double most = std::sqrt(std::max(full * full - gap.x * gap.x - gap.y * gap.y, 400.0));
				const double lack = std::max(-gap.z - most - Lerp(Lerp(9.0, WaistGives, walks), .3, relaxed), 0.0) * weight * lifts, base = std::max(foot.Pitch, 0.0) * DegToRad;
				if (lack > 0.0 && base < 1.0)
				{
					// The ankle turns over the toes on a radius of 17 cm, and lies 28 degrees up on it with a flat sole.
					const double high = 17.0 * std::sin(base + .49), room = 16.95 - high;
					foot.Heel = std::max(foot.Heel, (std::asin((high + room * (1.0 - std::exp(-1.3 * lack / room))) / 17.0) - .49 - base) * RadToDeg);
				}
			}
			if (foot.Heel > 0.0)
			{
				soles[i] = SoleAt(at, normal, foot.Yaw - in.YawDeg, foot.Pitch + foot.Heel);
				gap = soles[i].Ankle - hip;
			}
			if (foot.Swing && sit <= 0.0)
			{
				// In the air a foot only goes as far as the leg does.
				const double far = Length(gap), easy = .95 * (leg + calf), most = .045 * (leg + calf);
				if (far > easy)
				{
					const double less = (1.0 - (easy + most * (1.0 - std::exp(-(far - easy) / most))) / far) * (1.0 - .5 * Stopped.X) * (1.0 - Smooth((foot.Done - .8) / .2)) * Smooth(foot.Done * Lerp(5.0, 2.6, Outside));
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
		// Whoever runs doesn't bob up between the steps to sink again for the next: the hips stay as low as the longest reach of a stride wants them.
		Low = std::max(drop, Low * std::exp(-dt / 2.0));
		drop = Lerp(drop, Low, std::max(rushes, .7 * strolls));
		Drop.Step(std::min(drop, 12.0 + 7.0 * hold * std::max(Stopped.X, Ramp(Length(Push), 700, 1100))), 34.0, dt);
		// The waist gives way before the head does: the hips sink between two steps and the eyes stay where they look from.
		// Standing they are lower too: nobody waits for a fight on locked knees.
		constexpr double Loin = 10.0, Soft = 2.0;
		const double sink = Drop.X + (2.0 + 3.0 * (1.0 - go) * Clamp(1.0 - Drop.X / 5.0, 0.0, 1.0)) * ready * (1.0 - crouch), near = std::max(Soft - std::fabs(sink - Loin), 0.0);
		const double give = (std::min(sink, Loin) - near * near / (4.0 * Soft)) * ready * (1.0 - .5 * Stopped.X * heavy) - 1.8 * ready * (1.0 - go) * (1.0 - crouch);
		centre.z -= (sink - give) * up;
		slide = give * up / std::max(b.Chest.Z.z, .5);
		hang();
		const Vec3 middle = b.Pelvis.Point({0, 0, 92});
		Seat += (Vec3{middle.x, middle.y, 0} - Seat) * (1.0 - std::exp(-dt / .2));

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
			const Vec3 front = b.Pelvis.X * .5 + toeing * .6 + b.Pelvis.Y * (s * (.10 + Lerp(.16 - .5 * tucked, -.04, rear) * crouch * (1.0 - walks) + .3 * sit + 1.1 * fell)) + Vec3{0, 0, 1.1 * sit * (1.0 - fell)}
				+ Vec3{0, 0, 1.2} * Dot(Normalized(soles[i].Ankle - hip), b.Pelvis.X) // up for a leg stretched forwards, down for one kicked back
				+ Vec3{0, 0, -4.0 * rear * Smooth(crouch * 2.0 - 1.0) * (1.0 - walks) * into}; // and onto the floor for one who kneels to shoot
			b.Leg[i][0] = hip;
			b.Leg[i][1] = Knee(hip, soles[i].Ankle, Normalized(front) * (1.0 - theirs * (1.0 - Steady.X)) + Theirs.Feet[i].Knee * (theirs * (1.0 - Steady.X)), leg, calf, relaxed, b.LegRight[i]);
			b.Leg[i][2] = soles[i].Ankle;
			b.Leg[i][3] = soles[i].Toes;
			b.Foot[i] = soles[i].Frame;
			// The toes stay flat on the floor while the heel comes up, and straighten once the foot is off it.
			const double heel = std::asin(Clamp(-Dot(soles[i].Frame.X, Yawed(Feet[i].Normal, -in.YawDeg)), -1.0, 1.0)) * RadToDeg;
			b.ToeBend[i] = Clamp(heel, 0.0, 52.0) * (Feet[i].Swing ? 1.0 - Smooth(Feet[i].Done * 4.0) : 1.0);
		}
		b.Body = true;
		b.Shrug = into * Lerp(.4, 1.0, in.Aim);
		Swing(b, crouch, sit, walks, Now.Run * walks, Now.Sprint * walks, breath * deep);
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
		const double tremble = (std::sin(Time * 57.0) + std::sin(Time * 71.0 + 1.0)) * (.08 + .16 * pang + .02 * Ramp(in.BloodLoss, .05, .3)) * (1.0 - .6 * faint);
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

public:
	/** A share t of the way from one pose to the other. */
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
			out.ToeBend[i] = Lerp(a.ToeBend[i], b.ToeBend[i], t);
		}
		out.Shrug = Lerp(a.Shrug, b.Shrug, t);
		LetHang(out);
		return out;
	}

private:
	// ------------------------------------------------------------ falling

	/** From here on the body is a heap of heavy parts, see Ragdoll. It starts in the pose and at the speed in which it was last seen. */
	void Fall()
	{
		Fallen = true;
		Down = 1.0;
		RagdollStart start;
		start.Now = Shown.Bones;
		start.Position = Shown.At;
		start.YawDeg = Shown.YawDeg;
		start.Velocity = LastVelocity;
		if (Earlier.Bones.Body && Shown.Seconds > 0.0)
		{
			start.Before = Earlier.Bones;
			start.Seconds = Shown.Seconds;
			start.Velocity = (Shown.At - Earlier.At) * (1.0 / Shown.Seconds);
			start.TurningDeg = Wrap(Shown.YawDeg - Earlier.YawDeg) / Shown.Seconds;
		}
		if (SinceBlow < .25)
		{
			start.Hit = true;
			start.Where = Blow.Where;
			start.Way = Blow.Way;
			start.Force = Blow.Force;
			start.Cut = Blow.Cut;
		}
		// Whatever he did until now decides how he falls.
		start.Seed = static_cast<uint64_t>((Fraction(Time * 7.13 + Cycle) + Fraction(std::fabs(Shown.At.x) * .137 + std::fabs(Shown.At.y) * .071) + Fraction(std::fabs(Shown.YawDeg) * .0137)) * 1e12);
		Heavy.Begin(start);
	}

	bool Started = false, Going = false, Strides = false, Braking = false, Settling = false, Airborne = false, Fallen = false, Hurts = false, Sat = false;
	double Time = 0.0, Cycle = 0.0, Breath = 0.0, Tired = 0.0, Forwards = 1.0, Slope = 0.0, FallSpeed = 0.0;
	double Level = 0.0;  // 1 upright with a gun, the head kept level
	double Fights = 0.0; // 1 with the feet as somebody sets them who may have to shoot, 0 as he stands about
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
	double LastSeconds = 0.0;
	Vec3 StopWay{1, 0, 0}, StopAt; // the way somebody was going who brakes, and where that will end
	double Haste = 0.0;            // how fast they were
	GaitFollow Stopped;            // 1 while they lean against it
	Vec3 Effort;                   // what the legs of somebody seen from outside do to his speed, 1 for all that they can. In the world
	Vec3 Footing;                  // how far from their places his feet come down for it
	Vec3 Heading{1, 0, 0};         // the way that he goes
	double Fastest = 0.0;          // his speed a moment ago
	GaitFollow EffortX, EffortY, Runs, Races, Forms;
	GaitFollow Sunk;               // 1 as deep in his knees as somebody goes who stops out of a run
	double Slowed = 0.0;           // 1 while he brakes hard, and fading after it
	double Lasts = 0.0;            // the same without the soft change at the end of it
	double Form = 0.0;             // the speed whose stride he runs, which is higher than his own while he brakes
	Foot Feet[2];
	GaitFollow RootZ, Moving, HipYaw, Drop, AtEdge, AtLeft, Squared;
	MotionFrame Theirs;            // the recorded person, as last seen
	double Swung[12] = {}, Swings[12] = {}; // the trunk of that person and how fast it moves
	bool Strode = false;
	GaitFollow Following, Steady;  // 1 while this body does as they do, and 1 while that is one stride like the other
	Vec3 Seat{-8, 0, 0};           // where the hips are, in the body frame, without the sway of the steps
	double Nods = 0.0; // the push for the trunk that is still to come, in degrees a second
	double Low = 0.0; // the most that the hips had to come down for a leg lately
	GaitSpring ChestBow, ChestRoll, ChestYaw, HeadBow, HeadRoll, Dip, PushX, PushY, Buckle[2], ArmJerk[2];
	struct
	{
		Zone Where = Zone::Thorax;
		Vec3 Way;
		double Force = 1.0;
		NervesCut Cut = NervesCut::None;
	} Blow;
	double SinceBlow = 1e9;
	Zone Sore = Zone::Thorax; // where it hurts, and since when
	double SoreFor = 0.0, SinceBusy = 1e9;
	double OnSeat = 0.0;      // seconds on the floor
	GaitFollow Propped;        // 1 with a hand behind him on the floor, or on its way there
	GaitFollow Pressed, Faint; // 1 with a hand on the wound, 1 about to pass out
	double Spin = 0.0, LastYaw = 0.0; // how fast the body turns, degrees a second
	double Looked = 0.0, LookRate = 0.0; // where he looked last, in the world, and how fast that turns
	GaitFollow ChestLag, HipsLag;  // where chest and hips face, see Twist()
	double ChestTurns = 0.0;       // how far the chest gets of that
	double Stance = 0.0;           // and where the feet belong to
	double Turns = 0.0, SinceTurn = 1e9; // the side to which he is turning round, and the seconds since that began
	double Hurry = 1.0;            // 0 for somebody who has nothing to fear
	GaitFollow Wary;               // the same as his legs know it
	GaitFollow Bears;              // 1 with the weight on the right leg, -1 on the left one
	double Rests = .7, UntilShift = 2.0, Luck = .5; // the leg that he likes at the moment, as in Bears, and for how long yet
	int Leaves = -1;               // the foot that is about to be lifted

	/** A pose as it was drawn, and where. */
	struct Seen
	{
		BodyBones Bones;
		Vec3 At;
		double YawDeg = 0.0, Seconds = 0.0; // since the one before
	};
	Seen Shown, Earlier; // the last two while he was on his feet
	Ragdoll Heavy;
	BodyBones Heap;      // where he lay when he came round
	double Down = 0.0;   // 1 on the floor, and on the way back to 0 as he gets up
};
}
