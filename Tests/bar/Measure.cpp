// Prints the numbers the quality bar (docs/quality-bar.md) is judged by. It passes or fails nothing.
// g++ -std=c++20 -O2 -I Source/Peak/Core Tests/bar/Measure.cpp -o measure && ./measure
#include <cstdio>
#include <initializer_list>

#include "Anatomy.h"
#include "CrewSense.h"
#include "Exposure.h"
#include "GyroAim.h"
#include "Weapons.h"

using namespace PeakCore;

namespace
{
constexpr double WallAhead = 40.0;  // cm from the feet to the corner's edge
constexpr double EnemyAt = 900.0;

/** Sideways place of a point, moved along the enemy's line of sight into the plane of the corner. The enemy looks along the wall's edge. */
double AtCorner(const Vec3& p, double edge)
{
	const double part = (EnemyAt - WallAhead) / (EnemyAt - p.x);
	return edge + (p.y - edge) * part;
}

/** Share of the capsule silhouette past the edge. Painted on a 1 cm grid, so overlaps count once. */
double Silhouette(const BodyPose& pose, double edge, bool all, bool arms)
{
	int seen = 0;
	const auto zones = BodyZones(pose);
	for (int y = -80; y < 120; ++y)
	{
		for (int z = 0; z < 190; ++z)
		{
			for (const auto& part : zones)
			{
				if (!arms && (part.Id == Zone::LeftArm || part.Id == Zone::RightArm))
				{
					continue;
				}
				const Vec3 a{0, part.A.y, part.A.z}, b{0, part.B.y, part.B.z}, p{0, y + .5, z + .5};
				const Vec3 ab = b - a;
				const double t = Dot(ab, ab) > 0 ? Clamp(Dot(p - a, ab) / Dot(ab, ab), 0.0, 1.0) : 0.0;
				if (Length(p - (a + ab * t)) < part.Radius)
				{
					seen += all || AtCorner({(part.A.x + part.B.x) / 2, p.y, p.z}, edge) > edge ? 1 : 0;
					break;
				}
			}
		}
	}
	return seen;
}

/** What the enemy's own rule makes of it. */
double Samples(const BodyPose& pose, double edge)
{
	return ExposedOutline(BodyZones(pose), {EnemyAt, edge, 165}, [&](const Vec3& p) { return AtCorner(p, edge) > edge; });
}

/** Unreal's walking rule: friction turns the velocity, braking stops it. */
void Walk(double friction, double accel, double braking, double from, double to, const char* what)
{
	constexpr double dt = 1.0 / 240.0, brakingFrictionFactor = 2.0;
	double v = from, way = 0, t = 0;
	const double goal = to == 0 ? 1.0 : 0.95 * to;
	while (t < 5 && (to > from ? v < goal : v > goal))
	{
		if (to == 0)
		{
			v = std::max(v - (friction * brakingFrictionFactor * v + braking) * dt, 0.0);
		}
		else
		{
			const double dir = to > 0 ? 1 : -1;
			v -= (v - dir * std::fabs(v)) * std::min(dt * friction, 1.0);
			v = Clamp(v + dir * accel * dt, -std::fabs(to), std::fabs(to));
		}
		way += v * dt;
		t += dt;
	}
	std::printf("  %-34s %4.0f ms  %5.1f cm\n", what, t * 1000, way);
}
}

int main()
{
	std::puts("LEAN, standing, body hidden upright behind a right-hand corner 40 cm ahead, enemy 9 m away");
	std::puts("edge = how far the wall's edge is to the right of the body's middle");
	std::puts("edge  angle  eye y  drop   eye past  body(caps) +arms  by rule  first shot after");
	for (const double edge : {22.0, 30.0, 38.0})
	{
		for (double a = 0; a <= 32; a += 4)
		{
			BodyPose pose;
			pose.Lean.AngleDeg = a;
			const Vec3 eye = pose.Lean.Eye();
			const double body = Silhouette(pose, edge, false, false) / Silhouette(pose, edge, true, false);
			const double withArms = Silhouette(pose, edge, false, true) / Silhouette(pose, edge, true, true);
			const double s = Samples(pose, edge);
			const double rate = DangerRate(s, EnemyAt, 0);
			std::printf("%4.0f %5.0f  %6.1f %5.1f  %7.1f  %7.0f%% %7.0f%% %6.0f%%   ", edge, a, eye.y, 165 - eye.z, AtCorner(eye, edge) - edge, body * 100, withArms * 100, s * 100);
			rate > 0 ? std::printf("%.2f-%.2f s\n", .85 / rate, 1.2 / rate) : std::puts("never");
		}
	}

	std::puts("\nTHE SAME VIEW BY STEPPING OUT (eye 5 cm past an edge at 30)");
	BodyPose stepped;
	std::printf("  step: body %.0f%% with arms %.0f%%\n", 100 * Silhouette(stepped, 30 - 35, false, false) / Silhouette(stepped, 0, true, false), 100 * Silhouette(stepped, 30 - 35, false, true) / Silhouette(stepped, 0, true, true));
	for (double a = 0; a <= 32; a += .1)
	{
		BodyPose pose;
		pose.Lean.AngleDeg = a;
		if (AtCorner(pose.Lean.Eye(), 30) > 35)
		{
			std::printf("  lean %.1f deg: body %.0f%% with arms %.0f%%\n", a, 100 * Silhouette(pose, 30, false, false) / Silhouette(pose, 30, true, false), 100 * Silhouette(pose, 30, false, true) / Silhouette(pose, 30, true, true));
			break;
		}
	}

	std::puts("\nPEEK TIMING");
	for (const double speed : {420.0})
	{
		std::printf("  body limit %.0f deg/s: 0 to 32 deg in %.0f ms, head at %.1f m/s, reached and left with no ramp\n", speed, 32000 / speed, speed * DegToRad * .65 + 9.0 / 32 * speed / 100);
	}
	const GyroSettings g;
	std::printf("  gyro tilt for the full lean: %.1f deg of controller roll, dead zone %.1f deg\n", g.MaxLeanDeg / g.LeanSensitivity + g.LeanDeadzoneDeg, g.LeanDeadzoneDeg);

	std::puts("\nTHE JIGGLE: out for T, in for P, ten times, the enemy already on the corner. Shots drawn (0 = free)");
	for (const double share : {.19, .28, .45})
	{
		for (const double out : {.25, .3, .35, .45})
		{
			for (const double in : {.3, .6})
			{
				double danger = 0;
				int drawn = 0;
				for (int i = 0; i < 10; ++i)
				{
					for (double t = 0; t < out; t += .01) danger = StepDanger(danger, DangerRate(share, EnemyAt, i), .01);
					drawn += danger >= DangerNeeded(.5) ? 1 : 0;
					for (double t = 0; t < in; t += .01) danger = StepDanger(danger, 0, .01);
				}
				std::printf("  share %.2f  out %.2f s  in %.1f s  shot at on %d of 10\n", share, out, in, drawn);
			}
		}
	}

	std::puts("\nMOVEMENT, Unreal's walking rule with friction 7, acceleration 1700, braking 1500");
	Walk(7, 1700, 1500, 0, 330, "walk from standing, to 95 %");
	Walk(7, 1700, 1500, 0, 620, "sprint from standing, to 95 %");
	Walk(7, 1700, 1500, 330, 0, "walk to standing");
	Walk(7, 1700, 1500, 620, 0, "sprint to standing");
	Walk(7, 1700, 1500, 330, -330, "strafe right to left, to 95 %");

	std::puts("\nGUNS                rise/shot  aim time  reload");
	for (int i = 0; i < static_cast<int>(WeaponId::Count); ++i)
	{
		const WeaponSpec& w = GetWeapon(static_cast<WeaponId>(i));
		std::printf("  %-16s %7.2f deg  %4.0f ms  %.2f s\n", w.Name, w.MuzzleRiseDeg(), w.AdsSeconds * 1000, w.ReloadSeconds);
	}
}
