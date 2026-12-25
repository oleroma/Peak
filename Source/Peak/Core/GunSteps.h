// What a body that walks, runs, breathes, crouches and lands does to the gun in its hands, as the eye above it sees it. The
// steps are those of a real person who walks and runs with the hands of a rifleman: "Swat" of the 100STYLE motion capture by
// Ian Mason, Sebastian Starke and Taku Komura, CC BY 4.0. From it: right hand, left hand and chest beside the head, the
// middle stride of 47 walked and 33 run ones, taken apart into waves by Tools/assets/motion/gun_steps.py. What it does not
// have is a gun's weight, so that hangs on springs here.
// Centimetres along the view's axes and pitch, yaw and roll in degrees, signed as the engine's.
#pragma once

#include "Springs.h"

namespace PeakCore
{
/** Where a gun is beside where it is held at rest. */
struct GunDrift
{
	Vec3 At, Turn;

	GunDrift operator+(const GunDrift& o) const { return {At + o.At, Turn + o.Turn}; }
	GunDrift operator*(double s) const { return {At * s, Turn * s}; }
	/** Each of the six by its own factor. */
	GunDrift Scaled(const GunDrift& by) const
	{
		return {{At.x * by.At.x, At.y * by.At.y, At.z * by.At.z}, {Turn.x * by.Turn.x, Turn.y * by.Turn.y, Turn.z * by.Turn.z}};
	}
};

/** Chance that flows: a new value between -1 and 1 at every whole number, the same ones for the same kind, and no corner between them. */
inline double Wander(double t, int kind)
{
	const auto roll = [kind](double whole)
	{
		uint64_t z = static_cast<uint64_t>(static_cast<int64_t>(whole)) * 0x9E3779B97F4A7C15ull + static_cast<uint64_t>(kind) * 0xD1B54A32D192ED03ull + 0x2545F4914F6CDD1Dull;
		z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
		z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
		return static_cast<double>((z ^ (z >> 31)) >> 11) * (2.0 / 9007199254740992.0) - 1.0;
	};
	const double whole = std::floor(t), u = t - whole;
	const double a = roll(whole - 1.0), b = roll(whole), c = roll(whole + 1.0), d = roll(whole + 2.0);
	return b + .5 * u * (c - a + u * (2.0 * a - 5.0 * b + 4.0 * c - d + u * (3.0 * (b - c) + d - a)));
}
inline GunDrift WanderAll(double t, int kind)
{
	return {{Wander(t, kind), Wander(t + .31, kind + 1), Wander(t + .57, kind + 2)}, {Wander(t + .13, kind + 3), Wander(t + .43, kind + 4), Wander(t + .79, kind + 5)}};
}

namespace GunSteps
{
/** Cosine and sine of one, two and three waves a stride, counted from where the right foot lands. */
struct Wave
{
	double Cos1, Sin1, Cos2, Sin2, Cos3, Sin3;

	double At(double sinceRight) const
	{
		return Cos1 * std::cos(sinceRight) + Sin1 * std::sin(sinceRight) + Cos2 * std::cos(2.0 * sinceRight) + Sin2 * std::sin(2.0 * sinceRight)
			+ Cos3 * std::cos(3.0 * sinceRight) + Sin3 * std::sin(3.0 * sinceRight);
	}
};

/** Along, aside, up, pitch, yaw, roll. Walked at 1.0 m/s, 1.15 s a stride. */
inline constexpr Wave Walked[] = {{-.40, .47, -.05, .30, 0, 0}, {.02, .13, .19, -.22, -.10, .01}, {-.04, .02, .05, .01, -.05, 0},
	{.16, .17, -.08, .57, -.04, .01}, {1.26, -1.23, -.08, .36, .10, -.06}, {.19, -.39, -.37, -.28, .25, -.03}};
/** The same, run at 1.4 m/s, .93 s a stride. */
inline constexpr Wave Run[] = {{-1.70, .29, -.24, .34, -.14, -.15}, {.25, -.37, .22, -.05, -.11, -.02}, {-.20, -.19, .15, .13, .01, -.05},
	{.45, .79, -.56, .83, .01, -.03}, {4.42, -.32, .10, .22, .67, .09}, {.19, .12, -.42, -.80, .30, .27}};

inline GunDrift Of(const Wave (&waves)[6], double sinceRight)
{
	return {{waves[0].At(sinceRight), waves[1].At(sinceRight), waves[2].At(sinceRight)}, {waves[3].At(sinceRight), waves[4].At(sinceRight), waves[5].At(sinceRight)}};
}

/** How a gun is carried in a sprint, beside where it is held to fight: a long one low across the body, a pistol close to the chest. */
inline GunDrift Across(double gunKg)
{
	return gunKg < 1.6 ? GunDrift{{-8.0, -6.0, 4.5}, {-9.0, -40.0, -14.0}} : GunDrift{{-1.0, -1.5, -6.0}, {-1.0, -47.0, -15.0}};
}
}

/** What the body does in this moment, for the gun. */
struct CarryInput
{
	double SinceRight = 0.0;  // radians of the stride since the right foot landed
	double StrideRate = 0.0;  // radians a second
	double Speed = 0.0;       // cm/s
	double Stepping = 0.0;    // 0 standing, 1 walking
	double Forwards = 1.0;    // 1 straight ahead or back, 0 sideways
	double Crouch = 0.0;
	double Strain = 0.0;      // 0 rested, 1 gasping
	double GunKg = 3.5;
	double RisePush = 0.0;    // cm/s2 by which crouching and standing up move the eye
	bool Across = false;      // sprints with the gun down
	bool Ready = false;       // it is wanted at the front, now
	bool Grounded = true;
};

/** Follows a body and says where that puts its gun. All of it is for a gun held loosely: at the eye the sights must not move. */
class GunCarriage
{
public:
	/** How much of the sprint's carry the gun is in. */
	double Down() const { return Clamp(LowAt.At, 0.0, 1.0); }

	/** Both feet took a fall this deep. The gun goes on falling until the arms catch it, muzzle first. */
	void Land(double depthCm)
	{
		Heave.Speed -= 11.0 * depthCm;
		Dive.Speed -= 8.5 * depthCm;
		Tip.Speed += 4.0 * depthCm;
	}

	void Step(const CarryInput& in, double dt)
	{
		const double heavy = Clamp(in.GunKg / 3.5, .3, 1.15);
		Strides += in.StrideRate * dt / (2.0 * Pi);
		Seconds += dt;

		// Breath: in quicker than out, then a rest, and no two alike.
		const double deep = Lerp(1.0, .55, Clamp(in.Stepping, 0.0, 1.0));
		Tired += (Clamp(in.Strain, 0.0, 1.0) - Tired) * (1.0 - std::exp(-1.2 * dt));
		Lungs += dt * Lerp(14.0, 40.0, Tired) / 60.0 * (1.0 + .16 * Wander(Lungs, 40));
		const double part = Lungs - std::floor(Lungs), whole = std::floor(Lungs);
		const double full = part < .38 ? Smooth(part / .38) : 1.0 - Smooth((part - .38) / Lerp(.47, .60, Tired));
		Air += (full * (1.0 + .28 * Wander(whole + .5, 41)) * Lerp(1.0, 2.1, Tired) * deep - Air) * (1.0 - std::exp(-16.0 * dt));

		// The trunk rises and falls with every step, and the gun hangs from it on two arms: it comes a little late, and the
		// muzzle, which is the far end of the weight, latest of all.
		const double run = Ramp(in.Speed, 200.0, 330.0), rise = Lerp(1.1, 3.3, run) * Lerp(1.0, .55, in.Crouch) * Clamp(in.Stepping, 0.0, 1.0);
		const double hard = rise * 4.0 * in.StrideRate * in.StrideRate * std::cos(2.0 * in.SinceRight - Lerp(.35, 1.1, run)) * (1.0 + .30 * Wander(2.0 * Strides, 42));
		const double push = -.55 * hard - .30 * in.RisePush, arms = 25.0 / std::sqrt(heavy);
		Heave.Speed += push * dt;
		Heave.Step(in.Grounded ? 0.0 : 1.7, arms, .50, dt);
		Dive.Speed += (.62 * push + (in.Grounded ? 0.0 : 260.0)) * dt;
		Dive.Step(0.0, .82 * arms, .42, dt);
		Tip.Speed += .10 * push * std::cos(in.SinceRight) * dt;
		Tip.Step(0.0, .75 * arms, .45, dt);

		// Down for a sprint the gun falls by its own weight, muzzle first, and swings through. Up again it is thrown.
		const double goal = in.Across ? 1.0 : 0.0, haste = in.Ready ? 26.0 : in.Across ? 10.5 : 12.5;
		LowTurn.Step(goal, haste, in.Ready ? .82 : .66, dt);
		LowAt.Step(goal, .86 * haste, in.Ready ? .85 : .72, dt);
		LowRoll.Step(goal, .74 * haste, in.Ready ? .85 : .60, dt);
	}

	GunDrift Drift(const CarryInput& in) const
	{
		using namespace GunSteps;
		// Every step is a little different, in size as much as in time.
		const double w = in.SinceRight + .16 * Wander(1.4 * Strides, 20), go = Clamp(in.Stepping, 0.0, 1.0), run = Ramp(in.Speed, 190.0, 330.0), low = Clamp(LowAt.At, 0.0, 1.15);
		const GunDrift size = GunDrift{{1, 1, 1}, {1, 1, 1}} + WanderAll(1.1 * Strides, 1) * .36;
		const double walking = Lerp(.75, 1.25, Ramp(in.Speed, 60.0, 190.0)), running = Lerp(.95, 1.45, Ramp(in.Speed, 280.0, 600.0));
		GunDrift steps = Of(Walked, w) * (walking * (1.0 - run)) + Of(Run, w) * (running * run);
		// The shoulders turn against the hips. Someone ready to shoot keeps most of that out of the muzzle, in a sprint nobody does.
		const double across = Lerp(.35, 1.0, in.Forwards), still = Lerp(1.0, .75, in.Crouch);
		const GunDrift held{{.75, 1.15, 1.2}, {.75, Lerp(.75, .48, run), .95}}, carried{{1.15, 2.3, 2.6}, {1.5, 1.05, 2.2}};
		const GunDrift gains = held * (1.0 - low) + carried * low;
		steps = steps.Scaled(size).Scaled(gains) * (go * still);
		steps.At.x *= across;
		steps.Turn.y *= across;
		// And what is left over when the middle stride is taken out of a real walk.
		const GunDrift rest{{.42, .24, .12}, {.42, .80, .50}};
		steps = steps + WanderAll(1.7 * Strides, 10).Scaled(rest) * (go * Lerp(.8, 1.3, run));

		// Somebody who stands is never still: the sway of a body on two legs, slow and small, and the hands that make up for it.
		const double stands = 1.0 - .7 * go;
		const GunDrift slow = WanderAll(.27 * Seconds, 21).Scaled({{.24, .26, .12}, {.30, .42, .32}}), quick = WanderAll(1.15 * Seconds, 30).Scaled({{.03, .05, .035}, {.075, .085, .08}});
		const GunDrift breath{{.16 * Air, .05 * Air, .34 * Air}, {.42 * Air, -.10 * Air, .26 * Air}};

		const GunDrift down = GunSteps::Across(in.GunKg);
		GunDrift out = steps + (slow + quick) * (stands * (1.0 + 1.4 * Tired)) + breath;
		out.At += Vec3{-.10 * std::fabs(Heave.At), 0.0, Heave.At} + down.At * LowAt.At + Vec3{0.0, 0.0, -2.0} * (4.0 * LowAt.At * (1.0 - LowAt.At));
		out.Turn += Vec3{Dive.At + down.Turn.x * LowTurn.At, down.Turn.y * LowTurn.At, Tip.At + down.Turn.z * LowRoll.At};
		return out;
	}

private:
	static double Smooth(double t)
	{
		t = Clamp(t, 0.0, 1.0);
		return t * t * (3.0 - 2.0 * t);
	}

	DampedSpring Heave, Dive, Tip;       // up, pitch and roll of the gun's weight on the arms
	DampedSpring LowAt, LowTurn, LowRoll; // the sprint's carry
	double Strides = 0.0, Seconds = 0.0, Lungs = 0.0, Air = 0.0, Tired = 0.0;
};
}
