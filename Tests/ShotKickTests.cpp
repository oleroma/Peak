// What a shot does to the view: hard and quick up, slower back, each gun in its own way and nearly the same every time.
#include <algorithm>
#include <cstdio>

#include "Check.h"
#include "ShotKick.h"

using namespace PeakCore;

namespace
{
constexpr WeaponId AllGuns[] = {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870};

struct Track
{
	double Yaw = 0.0, Pitch = 0.0;           // of the view, with the kick
	double MostPitch = 0.0, PeakAt = 0.0;
	double SettledAt = 0.0;                  // when the last 10 % of what comes back is left
	double MostRoll = 0.0, MostWide = 0.0;
	double Lowest = 1e9;                     // after the peak
};

/** Shoots a burst as fast as the gun can, with nobody working against it, and watches the view. */
Track Shoot(WeaponId id, int shots, double fps, uint64_t seed, double lean = 0.0, double seconds = 3.0)
{
	ShotKick kick;
	Random dice(seed);
	const double dt = 1.0 / fps, between = 60.0 / GetWeapon(id).RoundsPerMinute;
	Track out;
	double yaw = 0.0, pitch = 0.0, next = 0.0;
	std::vector<double> way;
	int fired = 0;
	for (double t = 0.0; t < seconds; t += dt)
	{
		if (fired < shots && t >= next - 1e-9)
		{
			kick.Shot(id, GetWeapon(id).MuzzleRiseDeg(), lean, true, [&dice] { return dice.Unit(); });
			next += between;
			++fired;
		}
		const ShotKick::Turn turn = kick.Update(dt);
		yaw += turn.Yaw;
		pitch += turn.Pitch;
		out.Yaw = yaw + kick.YawDeg();
		out.Pitch = pitch + kick.PitchDeg();
		way.push_back(out.Pitch);
		if (out.Pitch > out.MostPitch)
		{
			out.MostPitch = out.Pitch;
			out.PeakAt = t + dt;
			out.Lowest = 1e9;
		}
		out.Lowest = std::min(out.Lowest, out.Pitch);
		out.MostRoll = std::max(out.MostRoll, std::fabs(kick.RollDeg()));
		out.MostWide = std::max(out.MostWide, kick.WidenDeg());
	}
	for (size_t i = 0; i < way.size(); ++i)
	{
		if (std::fabs(way[i] - out.Pitch) > .1 * std::fabs(out.MostPitch - out.Pitch))
		{
			out.SettledAt = static_cast<double>(i + 1) * dt;
		}
	}
	return out;
}

void TestOneShot()
{
	std::printf("gun            rise   aside  peak ms  settled ms  stays  roll  wider | burst of 10: rise  aside\n");
	double roll[5] = {}, settled[5] = {};
	for (const WeaponId id : AllGuns)
	{
		const Track one = Shoot(id, 1, 480, 7);
		const Track ten = Shoot(id, 10, 480, 7, 0.0, 14.0);
		const int i = static_cast<int>(id);
		std::printf("%-13s %5.2f  %+5.2f  %6.0f  %9.0f  %6.2f  %4.2f  %5.2f | %17.2f  %+5.2f\n", GetWeapon(id).Name, one.MostPitch, one.Yaw / one.Pitch, 1000 * one.PeakAt,
			1000 * one.SettledAt, one.Pitch, one.MostRoll, one.MostWide, ten.MostPitch, ten.Yaw);
		EXPECT(one.PeakAt <= .040);                               // a hard push
		EXPECT(one.SettledAt > .10 && one.SettledAt < .45);       // then a slower way back
		EXPECT(one.Pitch > .12 * one.MostPitch && one.Pitch < .6 * one.MostPitch); // the rest is the hands' work
		EXPECT(one.Lowest > one.Pitch - .06 * one.MostPitch);     // it does not bounce
		EXPECT(one.MostRoll < 2.5 && one.MostWide < 3.2);
		roll[i] = one.MostRoll;
		settled[i] = one.SettledAt;
	}
	EXPECT(roll[4] > roll[1] && roll[1] > roll[0] && roll[0] > roll[2]);
	EXPECT(settled[4] > settled[1] && settled[1] > settled[0] && settled[0] > settled[2]);
}

/** Whoever has learned a gun can rely on it: two bursts go the same way, and two guns do not. */
void TestCanBeLearned()
{
	for (const WeaponId id : AllGuns)
	{
		const Track first = Shoot(id, 10, 240, 1, 0.0, 12.0);
		for (uint64_t seed = 2; seed < 30; ++seed)
		{
			const Track other = Shoot(id, 10, 240, seed, 0.0, 12.0);
			EXPECT(std::hypot(other.Yaw - first.Yaw, other.Pitch - first.Pitch) < .12 * std::hypot(first.Yaw, first.Pitch));
		}
	}
	const Track akm = Shoot(WeaponId::AKM, 10, 240, 1), mp5 = Shoot(WeaponId::MP5A3, 10, 240, 1);
	EXPECT(akm.Yaw / akm.Pitch > .2 && mp5.Yaw / mp5.Pitch < .05);
	// The body braces against a long burst.
	EXPECT(Bracing(9.0) < .8 && Bracing(1.0) > 1.0);
}

void TestFrameRates()
{
	for (const WeaponId id : AllGuns)
	{
		const Track fine = Shoot(id, 1, 960, 3), coarse = Shoot(id, 1, 60, 3);
		EXPECT_NEAR(coarse.Pitch, fine.Pitch, 1e-3);
		EXPECT(std::fabs(coarse.MostPitch - fine.MostPitch) < .12 * fine.MostPitch);
	}
}

/** A lean turns the whole kick with the gun. */
void TestLean()
{
	const Track upright = Shoot(WeaponId::AKM, 1, 240, 5), leaning = Shoot(WeaponId::AKM, 1, 240, 5, 30.0);
	EXPECT_NEAR(std::hypot(upright.Yaw, upright.Pitch), std::hypot(leaning.Yaw, leaning.Pitch), 1e-9);
	EXPECT_NEAR(std::atan2(leaning.Yaw, leaning.Pitch) - std::atan2(upright.Yaw, upright.Pitch), 30.0 * DegToRad, 1e-9);
}

/** Hands that pull the sights back onto the target find them there afterwards. */
void TestHandsWorkAgainstIt()
{
	for (const double fps : {60.0, 240.0})
	{
		ShotKick kick;
		const double dt = 1.0 / fps;
		double control = 0.0;
		kick.Shot(WeaponId::Glock17, 1.6, 0.0, true, [] { return .5; });
		double lowest = 1e9;
		for (int i = 0; i < static_cast<int>(1.5 * fps); ++i)
		{
			const double seen = control + kick.PitchDeg();
			const double pull = i > static_cast<int>(.04 * fps) ? -std::min(seen, 12.0 * dt) : 0.0; // 12 degrees a second, never past the target
			control += pull;
			const double before = control + kick.PitchDeg();
			control += kick.Answer(0.0, pull).Pitch;
			EXPECT_NEAR(control + kick.PitchDeg(), before, 1e-12); // the hands get what they asked for
			control += kick.Update(dt).Pitch;
			lowest = std::min(lowest, control + kick.PitchDeg());
		}
		EXPECT(lowest > -.05);
		EXPECT(std::fabs(control + kick.PitchDeg()) < .05);
	}
	// Turning along with the kick, or without one, is nothing to answer.
	ShotKick still;
	EXPECT(still.Answer(5.0, -8.0).Pitch == 0.0 && still.Answer(5.0, -8.0).Yaw == 0.0);
}
}

int main()
{
	TestOneShot();
	TestCanBeLearned();
	TestFrameRates();
	TestLean();
	TestHandsWorkAgainstIt();
	return Report();
}
