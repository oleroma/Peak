// Prints what the movement, the gun handling and the gait do in numbers, for the quality bar. Passes or fails nothing.
// g++ -std=c++20 -O2 -I Source/Peak/Core Tests/bar/Body.cpp -o body && ./body
#include <cstdio>
#include <algorithm>
#include <vector>
#include "BodyModels.h"
#include "Gait.h"
#include "Motion.h"
#include "WeaponMotion.h"
using namespace PeakCore;
constexpr double Hz = 240.0, Dt = 1.0 / Hz;
constexpr WeaponId Guns[] = {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870};
const char* Names[] = {"M4A1", "AKM", "MP5A3", "Glock17", "M870"};

void Legs()
{
	std::puts("LEGS  from rest: first 17 ms, 50 ms, to 95 %; then keys let go: time and distance to 5 cm/s; after 0.2 s still");
	for (const double top : {Pace::Crouch, Pace::Walk, Pace::Jog, Pace::Sprint * Pace::Load(3.52)})
	{
		LegDrive legs; Vec3 v; double t = 0, first = 0, fifty = 0;
		while (v.x < .95 * top) { v = legs.Update(v, {top, 0, 0}, 3.52, Dt); t += Dt; if (t < .0171) first = v.x; if (t < .0501) fifty = v.x; }
		for (int i = 0; i < 480; ++i) v = legs.Update(v, {top, 0, 0}, 3.52, Dt);
		double s = 0, x = 0, at200 = 0;
		while (v.x > 5) { v = legs.Update(v, {}, 3.52, Dt); s += Dt; x += v.x * Dt; if (s < .2001) at200 = v.x; }
		std::printf("  %4.0f cm/s: %3.0f, %3.0f cm/s, %4.0f ms | %4.0f ms %5.1f cm, speed after 0.2 s %3.0f\n", top, first, fifty, t * 1000, s * 1000, x, at200);
	}
	// The step of a peek: out for 60 cm at a jog sideways, then straight back.
	LegDrive legs; Vec3 v; double y = 0, t = 0, most = 0;
	const double side = Pace::Jog * Pace::Sideways;
	while (y < 60) { v = legs.Update(v, {0, side, 0}, 3.52, Dt); y += v.y * Dt; t += Dt; }
	const double out = t;
	while (v.y > 0) { v = legs.Update(v, {0, -side, 0}, 3.52, Dt); y += v.y * Dt; t += Dt; most = std::max(most, y); }
	const double turned = t;
	while (y > 0) { v = legs.Update(v, {0, -side, 0}, 3.52, Dt); y += v.y * Dt; t += Dt; }
	std::printf("  side step peek: 60 cm out %.0f ms, key turned, carries on to %.0f cm for %.0f ms, back at %.0f ms\n", out * 1000, most, (turned - out) * 1000, t * 1000);
}

struct Trail { double Most = 0, Over = 0, Settle = 0; };
template <class F> Trail Flick(F&& gunYaw) // 90 degrees in 0.15 s, then still. gunYaw(viewYaw) returns the gun against the view
{
	Trail r; double yaw = 0;
	for (int i = 0; i < Hz; ++i) gunYaw(0.0);
	for (int i = 1; i <= 36; ++i) { yaw = 2.5 * i; r.Most = std::min(r.Most, gunYaw(yaw)); }
	for (int i = 1; i <= 240; ++i) { const double g = gunYaw(yaw); r.Most = std::min(r.Most, g); r.Over = std::max(r.Over, g); if (std::fabs(g) > .25) r.Settle = i * Dt; }
	return r;
}
double YawOf(const ShapeFrame& f) { return std::atan2(f.X.y, f.X.x) * RadToDeg; }
double PitchOf(const ShapeFrame& f) { return std::asin(Clamp(f.X.z, -1.0, 1.0)) * RadToDeg; }

void Lag()
{
	std::puts("GUN BEHIND A FLICK of 90 degrees in 0.15 s: most behind, past it, settled within 0.25 degrees after the view stops");
	{
		BodyMotion b; MotionInput in; in.DeltaSeconds = Dt;
		const Trail r = Flick([&](double yaw) { in.YawDeg = yaw; b.Update(in); return b.GunYawDeg; });
		std::printf("  BodyMotion, hip     : %5.2f, %4.2f deg, %3.0f ms\n", r.Most, r.Over, r.Settle * 1000);
	}
	for (int g = 0; g < 5; ++g)
		for (const double aim : {0.0, 1.0})
		{
			WeaponMotion w; w.Hold(Guns[g]); GunInput in; in.Wanted = Guns[g]; in.Ammo = 5; in.AimAlpha = aim;
			for (int i = 0; i < 240; ++i) w.Update(in, Dt);
			const double rest = YawOf(w.Pose().Gun);
			const Trail r = Flick([&](double yaw) { in.YawDeg = yaw; return YawOf(w.Update(in, Dt).Gun) - rest; });
			std::printf("  WeaponMotion %-7s %s: %5.2f, %4.2f deg, %3.0f ms\n", Names[g], aim > 0 ? "aimed" : "hip  ", r.Most, r.Over, r.Settle * 1000);
		}
	std::puts("AIMED, bore against view: following at 60 deg/s; stepping sideways from rest; leaning 32 deg in 0.27 s; crouch walk");
	for (int g = 0; g < 5; ++g)
	{
		const auto run = [&](auto&& change)
		{
			WeaponMotion w; w.Hold(Guns[g]); GunInput in; in.Wanted = Guns[g]; in.Ammo = 5; in.AimAlpha = 1;
			for (int i = 0; i < 240; ++i) w.Update(in, Dt);
			const double y0 = YawOf(w.Pose().Gun), p0 = PitchOf(w.Pose().Gun); const double yy = w.Pose().Gun.Origin.y; double most = 0, shift = 0;
			for (int i = 1; i <= 240; ++i) { change(in, i * Dt); w.Update(in, Dt); most = std::max(most, std::hypot(YawOf(w.Pose().Gun) - y0, PitchOf(w.Pose().Gun) - p0)); shift = std::max(shift, std::fabs(w.Pose().Gun.Origin.y - yy)); }
			std::printf("  %.2f deg %.2f cm", most, shift);
		};
		std::printf("  %-7s", Names[g]);
		run([](GunInput& in, double t) { in.YawDeg = 60 * t; });
		LegDrive legs; Vec3 v;
		run([&](GunInput& in, double t) { v = legs.Update(v, {0, 180, 0}, 3.5, Dt); in.Velocity = v; });
		run([](GunInput& in, double t) { in.RollDeg = 32 * std::min(t / .27, 1.0); });
		std::puts("");
	}
}

void Reloads()
{
	std::puts("RELOAD  seconds, magazine out, magazine in (heard), rounds count at the end of the time; hand off the gun");
	for (int g = 0; g < 5; ++g)
		for (const int left : {5, 0})
		{
			const GunHandling::Script s = GunHandling::Reload(Guns[g], left);
			std::printf("  %-7s %s %.2f s:", Names[g], left ? "part " : "empty", s.Seconds);
			for (const auto& e : s.Events) std::printf(" %s %.2f", e.Sound == GunSound::MagazineOut ? "out" : e.Sound == GunSound::MagazineIn ? "in" : e.Sound == GunSound::BoltForward ? "bolt home" : e.Sound == GunSound::BoltBack ? "bolt back" : "shell", e.T * s.Seconds);
			std::puts("");
		}
	std::puts("DRAW seconds up, away before");
	for (int g = 0; g < 5; ++g) std::printf("  %-7s %.2f, %.2f\n", Names[g], GunHandling::DrawScript(Guns[g]).Seconds, GunHandling::HolsterScript(Guns[g]).Seconds);
}

void Wall()
{
	std::puts("NEAR A WALL  gun raised, degrees, by clear cm ahead of the eye (hip / aimed)");
	for (int g = 0; g < 5; ++g)
	{
		std::printf("  %-7s", Names[g]);
		for (const double cm : {120., 100., 90., 80., 70., 60., 50., 40.})
		{
			double p[2];
			for (int a = 0; a < 2; ++a) { WeaponMotion w; w.Hold(Guns[g]); GunInput in; in.Wanted = Guns[g]; in.Ammo = 5; in.AimAlpha = a; in.FreeCm = cm; for (int i = 0; i < 300; ++i) w.Update(in, Dt); p[a] = PitchOf(w.Pose().Gun); }
			std::printf(" %3.0f:%2.0f/%2.0f", cm, p[0], p[1]);
		}
		std::puts("");
	}
	WeaponMotion w; w.Hold(WeaponId::M4A1); GunInput in; in.Ammo = 5; in.AimAlpha = 1; in.FreeCm = 45;
	for (int i = 0; i < 300; ++i) w.Update(in, Dt);
	in.FreeCm = 1e6; double t = 0; while (std::fabs(PitchOf(w.Pose().Gun)) > .5 && t < 3) { w.Update(in, Dt); t += Dt; }
	std::printf("  M4A1 aimed, wall at 45 cm gone: level within 0.5 deg after %.0f ms\n", t * 1000);
}

void Recoils()
{
	std::puts("ONE SHOT, aimed: bore rises, back within 0.25 deg after; and 6 shots at the gun's rate, most");
	for (int g = 0; g < 5; ++g)
	{
		double most = 0, back = 0, row = 0;
		for (int shots : {1, 6})
		{
			WeaponMotion w; w.Hold(Guns[g]); GunInput in; in.Wanted = Guns[g]; in.Ammo = 5; in.AimAlpha = 1;
			for (int i = 0; i < 240; ++i) w.Update(in, Dt);
			const double p0 = PitchOf(w.Pose().Gun); const int gap = static_cast<int>(60.0 / GetWeapon(Guns[g]).RoundsPerMinute * Hz);
			for (int i = 0; i < 480; ++i) { in.Shots = i % gap == 0 && i / gap < shots; w.Update(in, Dt); const double p = std::fabs(PitchOf(w.Pose().Gun) - p0); if (shots == 1) { most = std::max(most, p); if (p > .25) back = i * Dt; } else row = std::max(row, p); }
		}
		std::printf("  %-7s %.2f deg, %3.0f ms, %.2f deg\n", Names[g], most, back * 1000, row);
	}
}

void Turning()
{
	std::puts("TURNING ON THE SPOT: a foot lifts after this much turn");
	for (const double rate : {20., 45., 90., 180., 360.})
	{
		Gait b; BodyPose pose; GaitInput in; in.Hold = 1; double yaw = 0; bool lifted = false;
		const auto ground = [](double, double, double) { return GroundPoint{0, {0, 0, 1}}; };
		for (int i = 0; i < 240; ++i) b.Update(pose, in, Dt, ground);
		while (!lifted && yaw < 360) { yaw += rate * Dt; in.YawDeg = yaw; b.Update(pose, in, Dt, ground); lifted = !b.FootPlanted(0) || !b.FootPlanted(1); }
		std::printf("  %3.0f deg/s: %.0f deg\n", rate, yaw);
	}
	std::puts("STRIDE cm, camera's / legs'");
	for (const double v : {120., 180., 360., 600.}) std::printf("  %3.0f: %.0f / %.0f\n", v, Pace::StrideCm(v, 0), Gait::StrideAt(v, 0).Length);
}
int main() { Legs(); Lag(); Reloads(); Wall(); Recoils(); Turning(); }
