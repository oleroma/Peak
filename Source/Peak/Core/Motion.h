// How a heavy body moves: what the legs can push, brake and turn, and what every step does to the head and the gun.
// The body is 85 kg with its gear and an M4. Centimetres, seconds, degrees.
// Nothing here turns the view. Yaw and pitch belong to the hands; the head only shifts and tilts around the line of sight.
#pragma once

#include <algorithm>
#include <cmath>

#include "GunSteps.h"
#include "PeakMath.h"
#include "Tuning.h"

namespace PeakCore
{
/** Critically damped: gets there as fast as it can without passing it. Solved exactly, so any frame rate gives the same path. */
struct MassSpring
{
	double X = 0.0, V = 0.0;

	void Update(double target, double omega, double dt)
	{
		const double fade = std::exp(-omega * dt), away = X - target, push = V + omega * away;
		X = target + (away + push * dt) * fade;
		V = (V - omega * push * dt) * fade;
	}
	/** The speed that takes a resting spring this far before it turns back. */
	static double KickFor(double distance, double omega) { return distance * omega * std::exp(1.0); }
};

/** All of these are a second long at most and small, so slow frames are cut into steps instead of being solved. */
constexpr double MotionStep = 1.0 / 240.0;
inline int MotionSteps(double dt) { return std::max(static_cast<int>(std::ceil(dt / MotionStep - 1e-6)), 1); }

namespace Pace
{
constexpr double Walk = 180.0; // half a stick, or aiming
inline Tuned Jog{"Movement", "Walking speed", 330.0, 150.0, 550.0, 10.0, "cm/s", "With the stick pushed all the way."};
inline Tuned Sprint{"Movement", "Sprint speed", 620.0, 400.0, 900.0, 10.0, "cm/s", "With empty hands and fresh lungs. A gun takes its share."};
inline Tuned Crouch{"Movement", "Crouched speed", 170.0, 60.0, 350.0, 10.0, "cm/s"};
inline Tuned Sideways{"Movement", "Sideways", 0.85, 0.4, 1.0, 0.05, "x", "Share of the speed to the sides."};
inline Tuned Backwards{"Movement", "Backwards", 0.70, 0.4, 1.0, 0.05, "x", "Share of the speed walking back."};
constexpr double BodyKg = 81.5; // without the gun

/** Share of the full speed towards x forward, y right. Changes smoothly on the way round. */
inline double Direction(double x, double y)
{
	const double size = std::sqrt(x * x + y * y);
	if (size < 1e-6)
	{
		return 1.0;
	}
	const double along = x / size * (x < 0.0 ? Backwards : 1.0), across = y / size * Sideways;
	return std::sqrt(along * along + across * across);
}

/** The gun takes its share of a sprint. An M4 leaves 6.0 m/s of the 6.2. */
inline double Load(double gunKg) { return 1.0 - 0.01 * std::max(gunKg, 0.0); }

/** Two steps, one with each foot. 1.6 m at a walk, 2.4 at a jog, 3.6 at a sprint. */
inline double StrideCm(double speed, double crouch) { return (75.0 + 0.47 * speed) * Lerp(1.0, 0.75, crouch); }
}

/** What a pair of legs can do at one speed, in cm/s2: go faster, stop, slow down a little, and hold sideways. */
struct LegLimits { double Push, Brake, Coast, Grip; };

/**
 * The legs of a guard. He is seen from outside, and whoever stops from a run within one step looks like a toy: he gets no more
 * than people can do, so that he takes two or three steps to stop and is slower round a corner. Small steps stay exact.
 */
struct GuardLegs
{
	static constexpr double Walk = 330.0, Run = 620.0, Crouch = 170.0; // the most in cm/s, he mostly takes a share of it
	static constexpr double Grip = 850.0, Slows = 520.0;
	static constexpr double TurnsOff = 60.0; // how far before a corner he begins to turn

	/** As people with a rifle do it: more than half a second and nearly two metres into a run, and as much out of it. */
	static LegLimits At(double speed)
	{
		return {Lerp(1000.0, 290.0, Ramp(speed, 60.0, 560.0)), Lerp(1100.0, 540.0, Ramp(speed, 110.0, 330.0)), Slows, Grip};
	}
	/** The fastest that he gets round a corner without being carried past the new way. Degrees is by how much the way turns. */
	static double RoundCorner(double degrees) { return std::sqrt(Grip * TurnsOff / std::max(std::sin(Clamp(degrees, 0.0, 180.0) * 0.5 * DegToRad), 0.05)); }
	/** The way that he still needs to stand. */
	static double StopsIn(double speed)
	{
		const double v = speed * speed;
		return speed < 86.0 ? 0.063 * speed : speed < 110.0 ? 5.4 + (v - 7400.0) / 1900.0 : speed < 220.0 ? 7.9 + (v - 12100.0) / 1680.0 : speed < 330.0 ? 29.5 + (v - 48400.0) / 1220.0 : 79.1 + (v - 108900.0) / 1062.0;
	}
	/** The most speed so far from a place where it has to be down to another one. */
	static double Before(double distance, double after) { return std::sqrt(after * after + 2.0 * Slows * std::max(distance, 0.0)); }
};

/** How a guard leans out of cover and back: quickly, but his head and chest have weight, so he gets going and slows down again. 20 degrees take a fifth of a second. */
struct GuardLean
{
	static constexpr double Push = 2200.0; // degrees/s2

	double Deg = 0.0, Speed = 0.0;

	double Step(double goal, double dt)
	{
		if (dt <= 0.0)
		{
			return Deg;
		}
		const double left = goal - Deg, each = Push * dt;
		// The most speed that still comes to rest at the goal, in steps of this length.
		const double most = each * 0.5 * (std::sqrt(1.0 + 8.0 * std::fabs(left) / (each * dt)) - 1.0);
		Speed = MoveTowards(Speed, std::copysign(std::min(most, std::fabs(left) / dt), left), each * 1.001);
		Deg += Speed * dt;
		return Deg;
	}
};

/**
 * Turns the speed somebody wants into the speed a heavy body gets. The push itself builds up within about 17 ms, so the
 * answer to the stick is immediate and only the speed is late.
 */
struct LegDrive
{
	static inline Tuned PushStep{"Movement", "Push from standing", 2000.0, 500.0, 6000.0, 100.0, "cm/s\xC2\xB2", "The first steps out of cover. Less feels heavier."};
	static inline Tuned PushRun{"Movement", "Push into a sprint", 1000.0, 300.0, 4000.0, 50.0, "cm/s\xC2\xB2", "Above walking speed, falling as the legs get faster."};
	static inline Tuned Brake{"Movement", "Stopping from a walk", 2500.0, 500.0, 6000.0, 100.0, "cm/s\xC2\xB2", "When one foot is enough. Less slides farther."};
	static inline Tuned BrakeRun{"Movement", "Stopping from a sprint", 650.0, 200.0, 4000.0, 50.0, "cm/s\xC2\xB2", "This is most of the inertia: less takes more steps."};
	static inline Tuned Coast{"Movement", "Slowing down", 520.0, 100.0, 3000.0, 20.0, "cm/s\xC2\xB2", "With the stick let go only partly."};
	static inline Tuned Grip{"Movement", "Grip in turns", 1050.0, 300.0, 4000.0, 50.0, "cm/s\xC2\xB2", "What the boots hold sideways. Less makes wider turns."};
	static inline Tuned Digs{"Movement", "Braking to aim", 1700.0, 500.0, 5000.0, 50.0, "cm/s\xC2\xB2", "Out of a sprint, when you aim or crouch. Less carries you farther."};
	static constexpr double PushDelay = 0.0165; // how long muscles take
	static constexpr double Settle = 0.066;   // four times PushDelay, or it would swing past the wanted speed

	Vec3 Push;          // cm/s2, on the ground plane
	bool Guard = false; // the legs of a guard and not of the player
	bool Ready = false; // he aims or goes down: the heels dig in, and the run is over sooner

	/** The new velocity. Heights are left alone. */
	Vec3 Update(const Vec3& velocity, const Vec3& wanted, double gunKg, double dt)
	{
		const int steps = MotionSteps(dt);
		const double h = dt / steps, blend = 1.0 - std::exp(-h / PushDelay);
		const double strength = (Pace::BodyKg + 3.5) / (Pace::BodyKg + std::max(gunKg, 0.0));
		Vec3 v = velocity;
		for (int n = 0; n < steps; ++n)
		{
			const Vec3 missing{wanted.x - v.x, wanted.y - v.y, 0.0};
			const Vec3 pull = Limit(missing * (1.0 / Settle), v, wanted, strength, Guard, Ready && !Guard);
			const Vec3 before = Push;
			Push += (pull - Push) * blend;
			v += (before + Push) * (0.5 * h);
		}
		if (std::hypot(wanted.x, wanted.y) < 1.0 && std::hypot(v.x, v.y) < 4.0)
		{
			v.x = v.y = 0.0; // both feet are down
			Push = {};
		}
		return v;
	}
	void Reset() { Push = {}; }
	/** The faster the body goes, the more steps it takes to stop or to turn round. Careful steps at a corner stay exact. */
	static double Stopping(double speed) { return Lerp(Brake, BrakeRun, Ramp(speed, Pace::Jog, Pace::Sprint)); }
	static double Pushing(double speed) { return Lerp(PushStep, PushRun * (1.0 - 0.72 * std::min(speed / Pace::Sprint, 1.0)), Ramp(speed, Pace::Walk, Pace::Jog + 60.0)); }
	static LegLimits At(double speed) { return {Pushing(speed), Stopping(speed), Coast, Grip}; }

private:
	static Vec3 Limit(const Vec3& pull, const Vec3& v, const Vec3& wanted, double strength, bool guard, bool digs)
	{
		const double speed = std::hypot(v.x, v.y);
		const double size = std::hypot(pull.x, pull.y);
		if (size < 1e-6)
		{
			return pull;
		}
		// From a standstill every direction is forward.
		const Vec3 ahead = speed > 1.0 ? Vec3{v.x / speed, v.y / speed, 0.0} : pull * (1.0 / size);
		const double along = Dot(pull, ahead);
		const Vec3 across = pull - ahead * along;
		const double kept = Clamp(Dot(wanted, ahead) / std::max(speed, 1.0), 0.0, 1.0);
		const LegLimits can = guard ? GuardLegs::At(speed) : At(speed);
		const double slows = Lerp(can.Brake, can.Coast, kept), most = along >= 0.0 ? can.Push : digs ? std::max(slows, Digs.Now()) : slows;
		// One pair of legs does both, so whoever turns hard has less left to speed up or stop with.
		const double use = std::hypot(along / (most * strength), Length(across) / (can.Grip * strength));
		return use > 1.0 ? pull * (1.0 / use) : pull;
	}
};

/** Breath for sprinting. It never takes the sprint away, a tired runner is only slower. */
struct SprintBreath
{
	double Left = 1.0;

	void Update(bool sprinting, double dt)
	{
		Rest = sprinting ? 0.0 : Rest + dt;
		// About a hundred metres. Breath comes back once the first gasps are over.
		Left = Clamp(Left + (sprinting ? -dt / 16.0 : Rest > 0.8 ? dt / 11.0 : 0.0), 0.0, 1.0);
	}
	double Speed() const { return Lerp(0.85, 1.0, Ramp(Left, 0.0, 0.4)); }

private:
	double Rest = 10.0;
};

namespace Pace
{
inline TunedSwitch AutoSprint{"Movement", "Auto sprint", true, "With the stick pushed all the way forwards you run, without a button. Not while you aim, fire, reload or crouch."};
}

struct AutoSprintInput
{
	double Forward = 0.0, Right = 0.0; // the stick, 1 all the way
	bool Busy = false;   // aims, fires, holds the button for round a corner, reloads, treats a wound
	bool Low = false;    // crouched
};

/** Runs whenever the stick is all the way forwards, without a button. The hands' work goes first. */
class AutoSprinter
{
public:
	static constexpr double After = .06, AfterBusy = .25; // seconds that he wants nothing else: a stick thrown to the side passes the front too

	bool Update(const AutoSprintInput& in, double dt)
	{
		const bool forwards = std::hypot(in.Forward, in.Right) > (Runs ? .75 : .9) && in.Forward > .7 && std::fabs(in.Right) < (Runs ? .9 : .65) * in.Forward;
		Quiet = in.Busy ? 0.0 : Quiet + dt;
		Pushed = forwards && !in.Busy && !in.Low ? Pushed + dt : 0.0;
		Runs = Pace::AutoSprint && Pushed > 0.0 && (Runs || (Pushed >= After && Quiet >= AfterBusy));
		return Runs;
	}

private:
	bool Runs = false;
	double Pushed = 0.0, Quiet = 10.0;
};

/** What the body did this frame. */
struct MotionInput
{
	double DeltaSeconds = 0.0;
	Vec3 Velocity;              // in the world
	double FeetHeight = 0.0;    // in the world
	double YawDeg = 0.0;        // of the view and the body
	double PitchDeg = 0.0;
	double LeanDeg = 0.0;
	bool Grounded = true;
	bool Crouched = false;
	bool Sprinting = false;
	bool Ready = false;         // the gun is wanted at the front, now
	double Aim = 0.0;           // 0 at the hip, 1 at the eye
	double Strain = 0.0;        // 0 rested, 1 gasping
	double GunKg = 3.5;
	double CameraMotion = 1.0;  // 0 keeps the head still, for those it makes sick
	bool Outside = false;       // seen by others, whose heads give way to a step, and not a camera that lets it be felt
	bool Rides = false;         // the two below are known, from Core/GroundRide.h. Without it the steps of a stair are only smoothed
	double Ride = 0.0;          // the eye above where the capsule carries it, over uneven ground
	double Rise = 0.0;          // of the ground, cm for each cm ahead
	bool Climbs = false;        // gets over a low wall, with the gun out of the way
	bool GunTrails = true; // off for whoever has Core/WeaponMotion.h, which knows the weight of every gun
};

struct FootPlant
{
	double Side = 0.0;     // -1 left, 1 right, 0 both after a jump
	double Strength = 0.0; // 0..1, 1 at a full sprint
};

/**
 * Follows the walking body and says where that puts the head, the torso and the gun.
 * Steps come from the distance walked: whoever stands still does not step, at any frame rate.
 */
class BodyMotion
{
public:
	static constexpr int MaxPlants = 4;
	static constexpr double LandingOmega = 9.0;
	static constexpr double DeepestLanding = 38.0;
	static constexpr double Kneels = 48.0; // cm from standing to crouched, as in Core/Lean.h

	// The walk. Everything that moves legs should take its phase from here.
	Vec3 Velocity;                // in the world
	Vec3 Acceleration;            // body frame: x forward, y right
	double Speed = 0.0;           // over the ground
	double Distance = 0.0;        // walked so far
	double StridePhase = 0.0;     // radians, one turn is two steps. The right foot lands at half pi, the left one at one and a half
	double StrideAmount = 0.0;    // 0 standing, 1 running
	double StrideLength = 75.0;
	bool Grounded = true;
	double AirSeconds = 0.0;
	FootPlant Plants[MaxPlants];  // of this frame
	int PlantCount = 0;

	// The posture
	double Crouch = 0.0;          // 0 standing, 1 crouched
	double Landing = 0.0;         // how far the legs have given way after a fall
	double TorsoPitchDeg = 0.0;   // forwards while speeding up, back while braking
	double TorsoRollDeg = 0.0;    // into the turn, positive right

	// The view. The head's shift is along the body's axes, the gun's along the view's.
	Vec3 HeadShift;
	double ViewRollDeg = 0.0;     // around the line of sight
	Vec3 GunShift;                // all of the gun's go to zero at the eye, where the sights must not lag
	double GunYawDeg = 0.0, GunPitchDeg = 0.0, GunRollDeg = 0.0;

	/** To be called when the feet touch down, with the speed of the fall. The legs take it, the injury is somebody else's rule. */
	void Land(double fallSpeed)
	{
		const double depth = LandingDepth(fallSpeed);
		if (depth > 0.0)
		{
			Blow += MassSpring::KickFor(depth, LandingOmega);
			Hands.Land(depth);
			LandedWith = Clamp(fallSpeed / 700.0, 0.1, 1.0);
		}
	}
	/** The legs throw the body up. The head comes a moment later than the hips, and the gun after it. */
	void TakeOff(double upSpeed)
	{
		const double push = Clamp(upSpeed, 0.0, 450.0);
		Jolt.V -= 0.36 * push;
		Hands.Land(0.009 * push);
	}
	/**
	 * Hands that do something hard shake the shoulders and what stands on them: a magazine that sits, a bolt that slams. The head
	 * gives by a few millimetres and comes back, never on the sights, and where it looks stays the same. In cm/s along the
	 * body's axes and degrees a second around the line of sight.
	 */
	void Nudge(const Vec3& push, double roll)
	{
		NudgeX.Speed += push.x;
		NudgeY.Speed += push.y;
		NudgeZ.Speed += push.z;
		NudgeRoll.Speed += roll;
	}
	/** How fast the head comes down with feet that fall this fast: legs that are still reaching for the floor take their part of it. */
	double FallOfTheHead(double fallSpeed) const { return std::max(fallSpeed + Kneels * std::min(CrouchMass.V, 0.0), 0.0); }
	/** 2 cm for a kerb, 13 after a jump on the spot, 30 from two and a half metres. */
	static double LandingDepth(double fallSpeed)
	{
		return fallSpeed < 100.0 ? 0.0 : std::min(2.35 * std::pow(fallSpeed / 100.0, 1.3), DeepestLanding);
	}
	/** Legs that absorb a fall cannot run at the same time. */
	double LandingSpeed() const { return 1.0 - 0.6 * Clamp(Give.X / DeepestLanding, 0.0, 1.0); }

	void Update(const MotionInput& in)
	{
		PlantCount = 0;
		if (in.DeltaSeconds <= 0.0)
		{
			return;
		}
		if (!Started)
		{
			Started = true;
			Crouch = CrouchMass.X = in.Crouched ? 1.0 : 0.0;
			Velocity = in.Velocity;
			Remember(in);
		}
		const double dt = in.DeltaSeconds;
		const int steps = MotionSteps(dt);
		const double h = dt / steps;

		// A wall stops the body within one frame. What the head feels of it has a limit.
		Vec3 rate = (in.Velocity - Velocity) * (1.0 / dt);
		rate.z = 0.0;
		const double size = Length(rate);
		rate = rate * (size > HardestShove ? HardestShove / size : 1.0);
		const double yaw = in.YawDeg * DegToRad, c = std::cos(yaw), s = std::sin(yaw);
		Acceleration = in.Grounded ? Vec3{rate.x * c + rate.y * s, rate.y * c - rate.x * s, 0.0} : Vec3{};

		const Turn turned{Wrap(in.YawDeg - LastYaw) / dt, (in.PitchDeg - LastPitch) / dt, (in.LeanDeg - LastLean) / dt};
		const double climbed = in.FeetHeight - LastHeight;
		if (std::fabs(climbed) > 60.0)
		{
			Stairs = {}; // carried somewhere else
			Slope = 0.0;
		}
		const double climb = in.Grounded && Grounded && std::fabs(climbed) <= 60.0 ? climbed / dt : 0.0;
		AirSeconds = in.Grounded ? 0.0 : AirSeconds + dt;
		Grounded = in.Grounded;
		if (LandedWith > 0.0)
		{
			AddPlant(0.0, LandedWith);
			LandedWith = 0.0;
		}
		// One's own head is still coming down in the frame in which the feet arrive, and the knees take over in the next one.
		const double late = in.Rides ? Blow : 0.0;
		Give.V += Blow - late;
		Blow = 0.0;
		const Vec3 from = Velocity;
		for (int n = 1; n <= steps; ++n)
		{
			const double share = static_cast<double>(n) / steps;
			Speed = std::hypot(Lerp(from.x, in.Velocity.x, share), Lerp(from.y, in.Velocity.y, share));
			Walk(in, h);
			Carry(in, turned, climb, h);
		}
		Give.V += late;
		Velocity = in.Velocity;
		Remember(in);
		Show(in);
	}

	/** How far below the body a foot has to look for the ground: down a stair it lands well ahead, several treads lower. */
	double FootReach() const { return 60.0 + Clamp(-Slope * 0.3, 0.0, 70.0); }

private:
	static constexpr double HardestShove = 1400.0;
	static constexpr double SlopeSeconds = 0.25;
	struct Turn { double Yaw, Pitch, Lean; }; // degrees a second

	static double Wrap(double degrees) { return std::remainder(degrees, 360.0); }

	void Remember(const MotionInput& in)
	{
		LastYaw = in.YawDeg;
		LastPitch = in.PitchDeg;
		LastLean = in.LeanDeg;
		LastHeight = in.FeetHeight;
	}

	void AddPlant(double side, double strength)
	{
		if (PlantCount < MaxPlants)
		{
			Plants[PlantCount++] = {side, strength};
		}
	}

	void Walk(const MotionInput& in, double h)
	{
		const double low = in.Crouched ? 1.0 : 0.0;
		if (in.Rides)
		{
			// One's own knees fold and push no harder than knees can, and slow down in time. Nobody drops faster than they fall, and a little more with a pull.
			const double most = (in.Crouched ? 1.35 : 1.25) * 981.0 / Kneels, left = low - CrouchMass.X;
			const double wants = std::copysign(std::min(std::sqrt(1.5 * most * std::fabs(left)), 16.0 * std::fabs(left)), left);
			CrouchMass.V = MoveTowards(CrouchMass.V, wants, most * h);
			CrouchMass.X += CrouchMass.V * h;
		}
		else
		{
			CrouchMass.Update(low, in.Crouched ? 13.0 : 10.5, h); // down is easier than up
		}
		Crouch = Clamp(CrouchMass.X, 0.0, 1.0);
		// Two or three treads at a time on a stair, not five.
		StrideLength = Pace::StrideCm(Speed, Crouch) * (1.0 - 0.38 * Ramp(std::fabs(Slope) / std::max(Speed, 60.0), 0.15, 0.55));
		Amount.Update(Grounded ? Clamp(Speed / 450.0, 0.0, 1.0) : 0.0, 14.0, h);
		StrideAmount = Clamp(Amount.X, 0.0, 1.0);
		if (!Grounded)
		{
			return;
		}
		Distance += Speed * h;
		const double before = StridePhase + Pi / 2.0; // now a foot lands at every whole pi
		const double after = before + 2.0 * Pi * Speed * h / StrideLength;
		StridePhase = std::fmod(after - Pi / 2.0, 2.0 * Pi);
		if (std::floor(after / Pi) > std::floor(before / Pi) && Speed > 40.0)
		{
			const double side = static_cast<int>(std::floor(after / Pi)) % 2 != 0 ? 1.0 : -1.0;
			const double strength = Clamp(Speed / Pace::Sprint, 0.1, 1.0);
			AddPlant(side, strength);
			const double drops = in.Rides ? 1.0 + 0.25 * Clamp(-in.Rise / 0.64, 0.0, 1.2) : 1.0; // downstairs the body falls onto every foot
			Thumps += MassSpring::KickFor(Lerp(0.25, 0.9, strength) * drops, JoltOmega);
			Open = true;
		}
		// Whoever stops in the middle of a step brings the other foot down beside the first one.
		Still = Speed < 20.0 ? Still + h : 0.0;
		if (Open && Still > 0.12)
		{
			const double part = after / Pi - std::floor(after / Pi);
			if (part > 0.25)
			{
				AddPlant(static_cast<int>(std::floor(after / Pi)) % 2 != 0 ? -1.0 : 1.0, 0.1);
			}
			Open = false;
		}
	}

	void Carry(const MotionInput& in, const Turn& turned, double climb, double h)
	{
		const double loose = 1.0 - Clamp(in.Aim, 0.0, 1.0);
		const Vec3& push = Acceleration;
		Shown += (Clamp(in.CameraMotion, 0.0, 1.0) - Shown) * (1.0 - std::exp(-10.0 * h));

		// The feet start first and the head follows. On stopping it is the other way round.
		HeadX.Update(-0.0022 * push.x, 13.0, h);
		HeadY.Update(-0.0016 * push.y, 13.0, h);
		HeadZ.Update(-0.0009 * std::hypot(push.x, push.y), 12.0, h);
		Roll.Update(0.0014 * push.y, 11.0, h);
		TorsoX.Update(0.008 * push.x + 0.012 * Speed, 10.0, h);
		TorsoY.Update(0.009 * push.y, 10.0, h);
		const double thump = Thumps * (in.Outside ? 1.0 - std::exp(-h / 0.05) : in.Rides ? 1.0 - std::exp(-h / 0.04) : 1.0); // heel, knee and back give before the head feels it, as much at any frame rate
		Thumps -= thump;
		Jolt.V -= thump;
		Jolt.Update(0.0, in.Rides ? 20.0 : JoltOmega, h);
		Give.Update(0.0, LandingOmega, h);
		for (DampedSpring* nudged : {&NudgeX, &NudgeY, &NudgeZ, &NudgeRoll})
		{
			nudged->Step(0.0, 24.0, 0.55, h);
		}

		// The steps of a stair come all at once, and the knees make a slope of them.
		// The eye goes on at the climb of the last steps, so on a long stair it does not fall behind and only the unevenness is left to take up.
		if (in.Rides)
		{
			Slope = in.Rise * Speed;
			Stairs = {};
		}
		else
		{
			Slope += (climb - Slope) * (1.0 - std::exp(-h / SlopeSeconds));
			Stairs.X = Clamp(Stairs.X - (climb - Slope) * h, -40.0, 40.0);
			Stairs.Update(0.0, 15.0, h);
		}

		const double strain = Clamp(in.Strain, 0.0, 1.0);
		Tired.Update(strain, 1.5, h);
		Breath = std::fmod(Breath + 2.0 * Pi * Lerp(13.0, 40.0, Tired.X) / 60.0 * h, 2.0 * Pi);
		Idle += h;

		// The hands let the gun trail behind the view. A heavier one takes longer to come round.
		const double wrist = 18.0 - 1.2 * Clamp(in.GunKg, 0.5, 6.0);
		const auto trail = [&](MassSpring& gun, double rate, double most)
		{
			gun.X = Clamp(gun.X - 0.2 * rate * h, -most, most);
			gun.Update(0.0, wrist, h);
		};
		const double trails = in.GunTrails ? 1.0 : 0.0;
		trail(GunYaw, trails * turned.Yaw, 9.0);
		trail(GunPitch, trails * turned.Pitch, 7.0);
		trail(GunRoll, trails * turned.Lean, 9.0);
		GunX.Update(-0.0026 * trails * push.x, 9.0, h);
		GunY.Update(-0.0028 * trails * push.y, 9.0, h);

		const double ahead = in.YawDeg * DegToRad, along = Velocity.x * std::cos(ahead) + Velocity.y * std::sin(ahead);
		Carried.SinceRight = StridePhase - Pi / 2.0;
		Carried.StrideRate = Grounded ? 2.0 * Pi * Speed / StrideLength : 0.0;
		Carried.Speed = Speed;
		Carried.Stepping = Ramp(Amount.X, 0.0, 0.35);
		Carried.Forwards = Speed > 1.0 ? std::fabs(along) / std::max(Length(Velocity), 1.0) : Carried.Forwards;
		Carried.Crouch = Crouch;
		Carried.Strain = in.Strain;
		Carried.GunKg = in.GunKg;
		Carried.RisePush = -Kneels * (CrouchMass.V - LastKneel) / h;
		Carried.Across = ((in.Sprinting && Grounded) || in.Climbs) && !in.Ready && loose > 0.0;
		Carried.Ready = in.Ready || in.Aim > 0.0;
		Carried.Grounded = Grounded;
		LastKneel = CrouchMass.V;
		Hands.Step(Carried, h);
	}

	void Show(const MotionInput& in)
	{
		const double loose = 1.0 - Clamp(in.Aim, 0.0, 1.0);
		const double pace = Clamp(Speed / Pace::Sprint, 0.0, 1.0);
		const double stepping = Ramp(Amount.X, 0.0, 0.35) * Lerp(0.5, 1.0, loose); // aimed steps are careful ones
		const double sinceRight = StridePhase - Pi / 2.0;
		// A walker's head is lowest as the foot lands, a runner's when the knee has given way.
		const double bob = -std::cos(2.0 * sinceRight - Lerp(0.35, 1.1, pace)) * stepping;
		const double side = -std::cos(StridePhase) * stepping; // over the foot that carries
		const double works = in.Rides ? 1.0 - 0.5 * Clamp(std::fabs(in.Rise) / 0.64, 0.0, 1.0) : 1.0; // the short steps of a stair come faster, so each moves the head less

		const double still = 1.0 - 0.7 * Clamp(Amount.X, 0.0, 1.0);
		const double breath = std::sin(Breath) * Lerp(0.2, 1.0, Clamp(Tired.X, 0.0, 1.0)) * still;
		const double swayX = (0.6 * std::sin(Idle * 0.83) + 0.4 * std::sin(Idle * 1.71 + 1.0)) * 0.3 * still;
		const double swayY = (0.6 * std::sin(Idle * 0.67 + 2.0) + 0.4 * std::sin(Idle * 1.37)) * 0.4 * still;

		const double on = Shown;
		HeadShift.x = on * (HeadX.X + swayX);
		HeadShift.y = on * (HeadY.X + swayY + Lerp(0.8, 1.2, pace) * side);
		HeadShift.z = on * (HeadZ.X + Jolt.X + breath * 0.8 + Lerp(0.7, 1.8, pace) * bob * works) + Stairs.X + (in.Rides ? in.Ride : 0.0); // smooth stairs make nobody sick
		HeadShift += Vec3{NudgeX.At, NudgeY.At, NudgeZ.At} * (on * loose);
		ViewRollDeg = on * (Roll.X + 0.2 * side + NudgeRoll.At * loose);
		Landing = on * Clamp(Give.X, 0.0, DeepestLanding);
		TorsoPitchDeg = TorsoX.X;
		TorsoRollDeg = TorsoY.X;

		// The steps, the breath, the run and the weight of the gun itself: Core/GunSteps.h.
		const double free = on * loose;
		const GunDrift drift = Hands.Drift(Carried);
		GunShift = (drift.At + Vec3{GunX.X, GunY.X, 0.0}) * free;
		GunPitchDeg = free * (Soft(GunPitch.X, 3.5) + drift.Turn.x);
		GunYawDeg = free * (Soft(GunYaw.X, 4.5) + drift.Turn.y);
		GunRollDeg = free * (Soft(GunRoll.X, 4.0) + drift.Turn.z);
	}

	/** Never more than the limit, and no edge on the way there. */
	static double Soft(double value, double limit) { return limit * std::tanh(value / limit); }

	static constexpr double JoltOmega = 26.0;
	double Slope = 0.0; // cm a second that the ground has been rising lately
	MassSpring CrouchMass, Amount, HeadX, HeadY, HeadZ, Roll, TorsoX, TorsoY, Jolt, Give, Stairs, Tired;
	MassSpring GunYaw, GunPitch, GunRoll, GunX, GunY;
	DampedSpring NudgeX, NudgeY, NudgeZ, NudgeRoll;
	GunCarriage Hands;
	CarryInput Carried;
	double LastKneel = 0.0;
	double LastYaw = 0.0, LastPitch = 0.0, LastLean = 0.0, LastHeight = 0.0;
	double Blow = 0.0;
	double Thumps = 0.0; // the push of a step that Jolt has still to get
	double Breath = 0.0, Idle = 0.0, Shown = 0.0, Still = 0.0, LandedWith = 0.0;
	bool Started = false;
	bool Open = false; // a step has been taken that needs the other foot to follow
};
}
