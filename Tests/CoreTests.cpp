// Tests for the engine-independent game rules. Build with CMake; no Unreal installation needed.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <string>

#include "Check.h"
#include "Exposure.h"
#include "CityLayout.h"
#include "Synth.h"
#include "HitReaction.h"
#include "PadReports.h"
#include "Physiology.h"
#include "Weapons.h"

using namespace PeakCore;

// ---------------------------------------------------------------- gyro

/** A simulated controller: turns by world or body rotations and reports what its sensors would read. */
struct FakePad
{
	Vec3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1}; // controller axes in a world where y is up
	GyroAim Aim;
	double Yaw = 0, Pitch = 0, Lean = 0;
	bool Engaged = true;

	void Feed(const Vec3& worldOmega, double dt)
	{
		MotionSample s;
		s.GyroDegPerSec = {Dot(worldOmega, X), Dot(worldOmega, Y), Dot(worldOmega, Z)};
		s.AccelG = {X.y, Y.y, Z.y};
		s.DeltaSeconds = dt;
		const GyroOutput o = Aim.Update(s, Engaged);
		Yaw += o.YawDeltaDeg;
		Pitch += o.PitchDeltaDeg;
		Lean = o.LeanTargetDeg;
	}
	void Rotate(const Vec3& worldAxis, double degrees, double seconds = 0.4)
	{
		const double dt = 0.004;
		const int steps = static_cast<int>(std::lround(seconds / dt));
		for (int i = 0; i < steps; ++i)
		{
			const double angle = degrees / steps * DegToRad;
			Feed(worldAxis * (degrees / seconds), dt);
			X = RotateAround(X, worldAxis, angle);
			Y = RotateAround(Y, worldAxis, angle);
			Z = RotateAround(Z, worldAxis, angle);
		}
		Feed({}, dt);
	}
	/** Holds the pad tilted up by this angle and makes that the neutral grip. */
	void Grip(double pitchDeg)
	{
		Aim.Settings.YawSensitivity = Aim.Settings.PitchSensitivity = Aim.Settings.LeanSensitivity = 1.0;
		Aim.Settings.LeanDeadzoneDeg = 0.0;
		const double a = pitchDeg * DegToRad;
		Y = RotateAround({0, 1, 0}, {1, 0, 0}, a);
		Z = RotateAround({0, 0, 1}, {1, 0, 0}, a);
		Aim.Recenter();
		Feed({}, 0.004);
		Yaw = Pitch = Lean = 0;
	}
};

static void TestGyroAxes()
{
	const Vec3 up{0, 1, 0}, right{1, 0, 0}, forward{0, 0, -1};
	for (const double grip : {0.0, 25.0, 50.0, 70.0})
	{
		FakePad turn;
		turn.Grip(grip);
		turn.Rotate(up, -20); // clockwise from above is a right turn
		EXPECT_NEAR(turn.Yaw, 20, 0.3);
		EXPECT_NEAR(turn.Pitch, 0, 0.1);
		EXPECT_NEAR(turn.Lean, 0, 0.1);

		FakePad tilt;
		tilt.Grip(grip);
		tilt.Rotate(right, 15);
		EXPECT_NEAR(tilt.Pitch, 15, 0.3);
		EXPECT_NEAR(tilt.Yaw, 0, 0.1);
		EXPECT_NEAR(tilt.Lean, 0, 0.1);

		FakePad roll;
		roll.Grip(grip);
		roll.Rotate(forward, 20); // clockwise as the player sees it
		EXPECT_NEAR(roll.Lean, 20, 0.3);
		EXPECT_NEAR(roll.Yaw, 0, 0.1);
		EXPECT_NEAR(roll.Pitch, 0, 0.1);
		roll.Rotate(forward, -35);
		EXPECT_NEAR(roll.Lean, -15, 0.3);
	}
	// Turning while leaning keeps both: the crosshair stays level with the horizon.
	FakePad both;
	both.Grip(30);
	both.Rotate(forward, 20);
	both.Rotate(up, -30);
	EXPECT_NEAR(both.Yaw, 30, 0.6);
	EXPECT_NEAR(both.Pitch, 0, 0.6);
	EXPECT_NEAR(both.Lean, 20, 0.6);
}

static void TestLeanIsContinuous()
{
	const Vec3 forward{0, 0, -1};
	FakePad pad;
	pad.Grip(30);
	double last = 0, biggestJump = 0;
	std::set<int> levels;
	for (int i = 0; i < 100; ++i)
	{
		pad.Rotate(forward, 0.25, 0.02);
		biggestJump = std::max(biggestJump, std::fabs(pad.Lean - last));
		last = pad.Lean;
		levels.insert(static_cast<int>(std::lround(pad.Lean * 10)));
	}
	EXPECT_NEAR(pad.Lean, 25, 0.4);
	EXPECT(biggestJump < 0.4);
	EXPECT(levels.size() > 90);
	pad.Rotate(forward, 60);
	EXPECT_NEAR(pad.Lean, LeanPose::FullLeanDeg, 1e-9);
}

static void TestClutchAndRateMode()
{
	const Vec3 forward{0, 0, -1}, up{0, 1, 0};
	for (const LeanMode mode : {LeanMode::Tilt, LeanMode::Rate})
	{
		FakePad pad;
		pad.Aim.Settings.Mode = mode;
		pad.Grip(20);
		pad.Aim.Settings.LeanDeadzoneDeg = 1.5;
		pad.Rotate(forward, 15);
		const double held = pad.Lean, yaw = pad.Yaw;
		pad.Engaged = false;
		pad.Rotate(forward, -25);
		pad.Rotate(up, 40);
		pad.Rotate(up, -40);
		EXPECT_NEAR(pad.Lean, held, 1e-9);
		EXPECT_NEAR(pad.Yaw, yaw, 1e-9);
		pad.Engaged = true;
		pad.Feed({}, 0.004);
		EXPECT_NEAR(pad.Lean, held, 0.8);
		if (mode == LeanMode::Rate)
		{
			// Like the other two axes: only what is turned from now on counts.
			pad.Rotate(forward, 8);
			EXPECT_NEAR(pad.Lean, held + 8, 0.5);
			continue;
		}
		// The body glides back to how the controller really is held, and never jumps.
		double last = pad.Lean, fastest = 0.0;
		for (int i = 0; i < 100; ++i)
		{
			pad.Feed({}, 0.004);
			fastest = std::max(fastest, std::fabs(pad.Lean - last) / 0.004);
			last = pad.Lean;
		}
		EXPECT_NEAR(pad.Lean, -8.5, 0.3); // 15 - 25, less the dead zone
		EXPECT(fastest < 165.0);
	}
}

/** The ground decides what upright is: not the grip in which the player recentred, not shaking, and not a drifting sensor. */
static void TestLeanIsLockedToTheGround()
{
	const Vec3 forward{0, 0, -1}, up{0, 1, 0};
	FakePad pad;
	pad.Grip(20);
	pad.Rotate(forward, 20);
	const double lean = pad.Lean;
	EXPECT(lean > 17.0);
	pad.Aim.Recenter();
	pad.Feed({}, 0.004);
	EXPECT_NEAR(pad.Lean, lean, 0.1);
	pad.Rotate(forward, -20);
	EXPECT_NEAR(pad.Lean, 0.0, 0.1);
	pad.Rotate(up, 360); // turning round does not tilt
	EXPECT_NEAR(pad.Lean, 0.0, 0.3);

	// Shaken sideways by up to 1.5 g for ten seconds, with a sensor that turns by itself.
	GyroAim aim;
	double most = 0.0;
	for (int i = 0; i < 2500; ++i)
	{
		most = std::max(most, std::fabs(aim.Update({{0, 0, .3}, {1.5 * std::sin(i * 0.2), 1, 0}, 0.004}, true).LeanTargetDeg));
	}
	std::printf("  shaken level controller: lean at most %.2f degrees\n", most);
	EXPECT(most < 3.0);

	// Pointed straight down and back up, where gravity says nothing about roll: no jump on the way.
	FakePad dive;
	dive.Aim.Settings.LeanDeadzoneDeg = 0.0;
	dive.Grip(0);
	dive.Rotate(forward, 10);
	double last = dive.Lean, jump = 0.0;
	for (const double way : {-1.0, 1.0})
	{
		for (int i = 0; i < 88; ++i)
		{
			dive.Rotate({1, 0, 0}, way, 0.02);
			jump = std::max(jump, std::fabs(dive.Lean - last));
			last = dive.Lean;
		}
	}
	std::printf("  pointed down and up again: lean changes at most %.2f degrees in 20 ms, ends at %.1f\n", jump, dive.Lean);
	EXPECT(jump < 4.0);
	EXPECT_NEAR(dive.Lean, 10.0, 0.5);
}

static void TestSensorBias()
{
	GyroAim aim;
	const Vec3 bias{1.4, -0.9, 0.6};
	double yaw = 0;
	for (int i = 0; i < 250 * 12; ++i)
	{
		const double noise = 0.05 * std::sin(i * 1.7);
		MotionSample s{bias + Vec3{noise, -noise, noise}, {0, 1, 0}, 0.004};
		const GyroOutput o = aim.Update(s, true);
		if (i > 250 * 2)
		{
			yaw += o.YawDeltaDeg;
		}
	}
	EXPECT_NEAR(Length(aim.GyroBias() - bias), 0, 0.03);
	EXPECT_NEAR(yaw, 0, 0.1);

	// A steady slow turn by hand must not be mistaken for sensor bias.
	GyroAim tracking;
	for (int i = 0; i < 250 * 4; ++i)
	{
		const double tremor = 0.7 * std::sin(i * 0.2);
		tracking.Update({{tremor, -4.0 + tremor, 0}, {0, 1, 0}, 0.004}, true);
	}
	EXPECT_NEAR(Length(tracking.GyroBias()), 0, 1e-9);
}

static void PutS16(uint8_t* p, int v)
{
	p[0] = static_cast<uint8_t>(v & 0xFF);
	p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
}

static void TestPadReports()
{
	uint8_t report[78] = {};
	report[0] = 0x01;
	uint8_t* r = report + 1;
	r[0] = 255; r[1] = 0; r[2] = 128; r[3] = 127;
	r[4] = 0; r[5] = 255;
	r[7] = 0x20 | 0x08; // cross, hat released
	r[8] = 0x01 | 0x08; // L1 and R2
	PutS16(r + 15, 100); PutS16(r + 17, -200); PutS16(r + 19, 300);
	PutS16(r + 21, 0); PutS16(r + 23, 8192); PutS16(r + 25, 0);
	r[27] = 0x80; r[28] = 0x01;
	PadCalibration cal;
	for (int i = 0; i < 3; ++i)
	{
		cal.GyroScale[i] = 0.0625;
		cal.AccelScale[i] = 1.0 / 8192;
	}
	PadState s;
	EXPECT(ParsePadReport(PadModel::DualSense, cal, report, 64, s));
	EXPECT_NEAR(s.LeftX, 1, 1e-9);
	EXPECT_NEAR(s.LeftY, 1, 1e-9);
	EXPECT_NEAR(s.RightTrigger, 1, 1e-9);
	EXPECT(s.Buttons == (PadCross | PadL1 | PadR2));
	EXPECT_NEAR(s.GyroDegPerSec.x, 6.25, 1e-9);
	EXPECT_NEAR(s.GyroDegPerSec.y, -12.5, 1e-9);
	EXPECT_NEAR(s.AccelG.y, 1, 1e-9);
	EXPECT(s.SensorTicks == 0x180);

	uint8_t bluetooth[78] = {};
	bluetooth[0] = 0x31;
	std::memcpy(bluetooth + 2, r, 40);
	PadState b;
	EXPECT(ParsePadReport(PadModel::DualSense, cal, bluetooth, 78, b));
	EXPECT_NEAR(b.GyroDegPerSec.z, 18.75, 1e-9);
	EXPECT(b.Buttons == s.Buttons);
	EXPECT(!ParsePadReport(PadModel::DualSense, cal, report, 10, b)); // short Bluetooth report

	uint8_t four[78] = {};
	four[0] = 0x11;
	uint8_t* d = four + 3;
	d[4] = 0x02; // hat right
	d[8] = 255;
	PutS16(d + 12, 160);
	PutS16(d + 20, 8192);
	EXPECT(ParsePadReport(PadModel::DualShock4, cal, four, 78, b));
	EXPECT_NEAR(b.GyroDegPerSec.x, 10, 1e-9);
	EXPECT_NEAR(b.AccelG.y, 1, 1e-9);
	EXPECT_NEAR(b.RightTrigger, 1, 1e-9);
	EXPECT(b.Buttons == PadRight);

	EXPECT_NEAR(SensorSeconds(PadModel::DualSense, 0xFFFFFFF0u, 12000 - 16), 0.004, 1e-9);
	EXPECT_NEAR(SensorSeconds(PadModel::DualShock4, 0xFF00, 0x01EE), 0.004, 1e-5);

	uint8_t calibration[41] = {};
	for (int axis = 0; axis < 3; ++axis)
	{
		PutS16(calibration + 7 + axis * 4, 8640);
		PutS16(calibration + 9 + axis * 4, -8640);
		PutS16(calibration + 23 + axis * 4, 8200);
		PutS16(calibration + 25 + axis * 4, -8184);
	}
	PutS16(calibration + 19, 540);
	PutS16(calibration + 21, 540);
	const PadCalibration read = PadCalibration::FromReport(calibration, 41, false);
	EXPECT_NEAR(read.GyroScale[1], 0.0625, 1e-9);
	EXPECT_NEAR(read.AccelScale[2], 1.0 / 8192, 1e-9);
	EXPECT_NEAR(read.AccelBias[0], 8, 1e-9);
	EXPECT_NEAR(PadCalibration::FromReport(four, 0, false).GyroScale[0], 0.0625, 1e-4);
}

// ---------------------------------------------------------------- lean

static void TestLeanGeometry()
{
	LeanPose pose;
	const Vec3 upright = pose.Eye();
	pose.AngleDeg = 30;
	const Vec3 right = pose.Eye();
	EXPECT(right.y > 35 && right.y < 48); // the eye clears a corner
	EXPECT(right.z < upright.z);
	pose.AngleDeg = -30;
	EXPECT_NEAR(pose.Eye().y, -right.y, 1e-9);
	const Vec3 hip = pose.Torso({0, 0, 100});
	EXPECT_NEAR(hip.z, 100, 1e-9); // the pivot only shifts sideways
	pose.Posture.Crouch = 1;
	EXPECT(pose.Eye().z < upright.z - 40);

	LeanMotion motion;
	motion.Update(12, -32, 32, 400, 1.0 / 30);
	EXPECT_NEAR(motion.AngleDeg, 12, 1e-9); // no lag at normal speeds
	motion.Update(90, -32, 18, 400, 1);
	EXPECT_NEAR(motion.AngleDeg, 18, 1e-9);
}

// ---------------------------------------------------------------- ballistics

static BulletState Fly(const Cartridge& c, double metres, double angle = 0)
{
	BulletState b{{0, 0, 0}, {c.MuzzleVelocity * std::cos(angle), 0, c.MuzzleVelocity * std::sin(angle)}};
	while (b.Position.x < metres)
	{
		StepBullet(c, b, 0.0005);
	}
	return b;
}

static void TestBallistics()
{
	const Cartridge& m4 = GetWeapon(WeaponId::M4A1).Round;
	const Cartridge& ak = GetWeapon(WeaponId::AKM).Round;
	const Cartridge& pistol = GetWeapon(WeaponId::Glock17).Round;
	EXPECT_NEAR(Length(Fly(m4, 300).Velocity), 605, 20);
	EXPECT_NEAR(Length(Fly(ak, 300).Velocity), 465, 30);
	EXPECT_NEAR(Length(Fly(pistol, 50).Velocity), 328, 12);
	EXPECT(Fly(ak, 300).Position.z < Fly(m4, 300).Position.z);

	const double angle = ZeroAngleRad(m4, 0.066, 50);
	BulletState b{{0, 0, -0.066}, {m4.MuzzleVelocity * std::cos(angle), 0, m4.MuzzleVelocity * std::sin(angle)}};
	while (b.Position.x < 50)
	{
		StepBullet(m4, b, 0.0001);
	}
	EXPECT_NEAR(b.Position.z, 0, 0.002);

	EXPECT(SpeedAfterPenetration(pistol, 360, Surface::Drywall, 0.012) > 340);
	EXPECT(SpeedAfterPenetration(m4, 890, Surface::Drywall, 0.12) > 750);
	EXPECT(SpeedAfterPenetration(m4, 890, Surface::Concrete, 0.25) == 0.0);
	EXPECT(SpeedAfterPenetration(ak, 715, Surface::Wood, 0.20) > 200);
	EXPECT(SpeedAfterPenetration(pistol, 360, Surface::Steel, 0.01) == 0.0);
	EXPECT(Ricochets(Surface::Concrete, Normalized({1, 0, -0.1}), {0, 0, 1}));
	EXPECT(!Ricochets(Surface::Concrete, Normalized({1, 0, -1}), {0, 0, 1}));
	EXPECT(!Ricochets(Surface::Drywall, Normalized({1, 0, -0.1}), {0, 0, 1}));
}

static void TestWeapons()
{
	EXPECT(GetWeapon(WeaponId::AKM).MuzzleRiseDeg() > GetWeapon(WeaponId::M4A1).MuzzleRiseDeg());
	EXPECT(GetWeapon(WeaponId::MP5A3).MuzzleRiseDeg() < GetWeapon(WeaponId::M4A1).MuzzleRiseDeg());
	// The rate of fire must not depend on the frame rate.
	for (const double fps : {24.0, 60.0, 144.0})
	{
		WeaponAction gun;
		gun.Equip(WeaponId::M4A1);
		int shots = 0;
		for (int i = 0; i < static_cast<int>(fps * 1.5); ++i)
		{
			shots += gun.Update(1 / fps, true, 1);
		}
		EXPECT(shots >= 20 && shots <= 21);
	}
	WeaponAction semi;
	semi.Equip(WeaponId::Glock17);
	EXPECT(semi.Update(0.01, true, 1) == 1);
	EXPECT(semi.Update(0.5, true, 1) == 0);
	semi.Update(0.01, false, 1);
	EXPECT(semi.Update(0.01, true, 1) == 1);
	semi.StartReload();
	for (int i = 0; i < 300; ++i)
	{
		semi.Update(0.01, false, 1);
	}
	EXPECT(semi.Ammo() == 18); // one stays in the chamber

	WeaponAction pump;
	pump.Equip(WeaponId::M870);
	pump.Update(0.01, true, 1);
	pump.Update(1.0, false, 1);
	pump.Update(0.01, true, 1);
	EXPECT(pump.Ammo() == 5);
	pump.StartReload();
	for (int i = 0; i < 400; ++i)
	{
		pump.Update(0.01, false, 1);
	}
	EXPECT(pump.Ammo() == 7);
}

// ---------------------------------------------------------------- body

static Physiology ShootAt(const BodyPose& pose, const Vec3& target, WeaponId weapon, TissueTrack* out = nullptr)
{
	const Cartridge& c = GetWeapon(weapon).Round;
	const TissueTrack t = TraceBody(pose, target + Vec3{500, 0, 0}, {-1, 0, 0}, 2000, c, c.MuzzleVelocity);
	if (out)
	{
		*out = t;
	}
	Physiology p;
	p.ApplyGunshot(t);
	return p;
}

/** Seconds until the condition holds, or -1 when it does not within the limit. */
template <typename Condition>
static double TimeUntil(Physiology& p, double limit, Condition&& done)
{
	for (double t = 0; t < limit; t += 0.05)
	{
		if (done(p))
		{
			return t;
		}
		p.Update(0.05, 0);
	}
	return -1;
}
static bool IsOut(const Physiology& p) { return !p.Conscious(); }
static bool IsDead(const Physiology& p) { return !p.Alive(); }

static void TestWounds()
{
	const BodyPose pose;
	Physiology head = ShootAt(pose, pose.TorsoPoint({0, 0, 168}), WeaponId::Glock17);
	EXPECT(head.Death() == CauseOfDeath::BrainDestroyed);

	Physiology heart = ShootAt(pose, pose.TorsoPoint({0, -3, 127}), WeaponId::M4A1);
	EXPECT(heart.Dying() && !heart.Conscious() && heart.Alive());
	const double end = TimeUntil(heart, 60, IsDead);
	EXPECT(end > 1 && end < 5);
	EXPECT(heart.Death() == CauseOfDeath::HeartFailure);

	TissueTrack artery;
	Physiology thigh = ShootAt(pose, pose.LegPoint(0, 1) * 0.6 + pose.LegPoint(1, 1) * 0.4 + Vec3{0, -2.6, 0}, WeaponId::AKM, &artery);
	EXPECT(artery.Struck(Organ::RightFemoral));
	Physiology untreated = thigh, treated = thigh;
	const double bleedOut = TimeUntil(untreated, 600, IsOut);
	EXPECT(bleedOut > 20 && bleedOut < 70);
	EXPECT(TimeUntil(untreated, 200, IsDead) >= 0);
	EXPECT(treated.StartTreatment());
	EXPECT(TimeUntil(treated, 600, IsOut) < 0);
	EXPECT(treated.BleedingMlPerSec() < 0.5);
	EXPECT(treated.BloodMl() > 3700);

	TissueTrack lung;
	Physiology chest = ShootAt(pose, pose.TorsoPoint({0, 11, 134}), WeaponId::AKM, &lung);
	EXPECT(lung.Struck(Organ::RightLung) && !lung.Struck(Organ::Heart));
	EXPECT(chest.Dying() && !chest.Conscious() && !chest.StartTreatment());
	const double breath = TimeUntil(chest, 90, IsDead);
	EXPECT(breath > 4 && breath < 10);

	// Between the ribs and the hips a man fights on, worse and worse, until he passes out.
	Physiology belly = ShootAt(pose, pose.TorsoPoint({0, 6, 115}), WeaponId::AKM);
	EXPECT(belly.Conscious() && !belly.Dying() && belly.GetFunction().CanStand);
	TimeUntil(belly, 40, IsOut);
	EXPECT(belly.Conscious());
	EXPECT(belly.GetFunction().SwayDeg > 0.6);
	const double faint = TimeUntil(belly, 600, IsOut);
	EXPECT(faint > 10 && faint < 300);
}

/** Whoever passes out either comes round or dies. Nobody lies there for ever. */
static void TestBlackoutEnds()
{
	const BodyPose pose;
	for (double wait = 0; wait < 90; wait += 5)
	{
		Physiology p = ShootAt(pose, pose.LegPoint(0, 1) * 0.6 + pose.LegPoint(1, 1) * 0.4 + Vec3{0, -2.6, 0}, WeaponId::AKM);
		TimeUntil(p, wait, IsDead);
		p.StartTreatment();
		double out = 0, longest = 0;
		TimeUntil(p, 900, [&](const Physiology& body)
		{
			out = body.Alive() && !body.Conscious() ? out + 0.05 : 0;
			longest = std::max(longest, out);
			return !body.Alive();
		});
		EXPECT(longest < 60);
	}
}

/** Shock passes and leaves the shooter able to fight. Dying does not, and only it moves the finger of the player. */
static void TestHitReaction()
{
	const auto always = [](double value) { return [value] { return value; }; };
	HitReaction light;
	light.Shock(3, true, always(0.99)); // no blind shots with this roll
	EXPECT(light.Shocked() && !light.FingerClamped());
	EXPECT(std::hypot(light.YawDeg(), light.PitchDeg()) > 8);
	light.Update(0.35);
	EXPECT(light.Shocked());
	for (int i = 0; i < 150; ++i)
	{
		light.Update(0.01);
		EXPECT(!light.FingerClamped());
	}
	EXPECT(!light.Shocked() && std::hypot(light.YawDeg(), light.PitchDeg()) < 0.5);

	HitReaction wild, player;
	wild.Shock(3, true, always(0.1));
	player.Shock(3, false, always(0.1));
	bool fired = false;
	for (int i = 0; i < 100; ++i)
	{
		wild.Update(0.01);
		player.Update(0.01);
		fired |= wild.FingerClamped();
		EXPECT(!player.FingerClamped());
	}
	EXPECT(fired && !wild.FingerClamped());

	// Nine pellets are one hit: one flinch, one roll for the finger.
	HitReaction pellets, bullet;
	int rolls = 0;
	const auto counting = [&rolls] { ++rolls; return 0.5; };
	bullet.Shock(3, true, counting);
	const int once = rolls;
	pellets.Shock(3, true, counting);
	for (int i = 0; i < 8; ++i)
	{
		pellets.Shock(3, true, counting);
	}
	EXPECT_NEAR(pellets.YawDeg(), bullet.YawDeg(), 1e-9);
	EXPECT(rolls == 2 * once + 8);
	for (int i = 0; i < 20; ++i)
	{
		pellets.Update(0.11);
		pellets.Shock(3, true, always(0.99));
		EXPECT(std::hypot(pellets.YawDeg(), pellets.PitchDeg()) <= HitReaction::LargestFlinchDeg + 1e-9);
	}

	for (const double roll : {0.0, 0.3, 0.59})
	{
		HitReaction dying;
		dying.Die(always(roll));
		double clamped = 0;
		for (int i = 0; i < 300; ++i)
		{
			dying.Update(0.01);
			clamped += dying.FingerClamped() ? 0.01 : 0;
			EXPECT(std::fabs(dying.YawDeg()) <= HitReaction::LargestThrowDeg);
		}
		EXPECT(clamped > 0.25 && clamped < 1.05); // over soon after he lies on the floor
		EXPECT(std::hypot(dying.YawDeg(), dying.PitchDeg()) > 10);
	}
	HitReaction limp;
	limp.Die(always(0.9));
	limp.Update(0.5);
	EXPECT(!limp.FingerClamped());
	HitReaction head;
	head.Die(always(0.3));
	head.Stop();
	head.Update(0.5);
	EXPECT(!head.FingerClamped());
}

static void TestLimbDamageHinders()
{
	const BodyPose pose;
	const Function healthy = Physiology().GetFunction();
	EXPECT(healthy.CanSprint && healthy.MoveSpeed > 0.99 && healthy.LeanLimit > 0.99);

	// A shot leg puts anyone on the floor, able to shoot and to bandage. Bandaged, they limp.
	Physiology shot = ShootAt(pose, (pose.LegPoint(0, -1) + pose.LegPoint(1, -1)) * 0.5, WeaponId::AKM);
	EXPECT(shot.Conscious() && !shot.GetFunction().CanStand && shot.GetFunction().Handling > 0.3);
	EXPECT_NEAR(shot.GetFunction().LeanLimit, 0.5, 0.1);
	EXPECT(shot.StartTreatment());
	TimeUntil(shot, 60, [](const Physiology& p) { return !p.Treating(); });
	const Function leg = shot.GetFunction();
	EXPECT(!leg.CanSprint && leg.CanStand);
	EXPECT(leg.MoveSpeed < 0.65);
	EXPECT(leg.LimpSide < 0);

	// An arm that bleeds a little waits until the leg is bandaged, also when the leg has nearly stopped bleeding.
	Physiology both = ShootAt(pose, (pose.LegPoint(0, -1) + pose.LegPoint(1, -1)) * 0.5, WeaponId::AKM);
	TimeUntil(both, 300, [](const Physiology&) { return false; });
	TissueTrack graze;
	graze.Hit = true;
	graze.EntryZone = Zone::LeftArm;
	graze.ZoneDamage[static_cast<int>(Zone::LeftArm)] = 40.0;
	both.ApplyGunshot(graze);
	EXPECT(both.LegWoundOpen() && !both.GetFunction().CanStand);
	EXPECT(both.StartTreatment());
	TimeUntil(both, 60, [](const Physiology& p) { return !p.Treating(); });
	EXPECT(!both.LegWoundOpen() && both.GetFunction().CanStand);
	EXPECT(both.StartTreatment()); // now the arm
	EXPECT_NEAR(leg.LeanLimit, 1, 0.1);

	const Vec3 upperArm = (pose.ArmPoint({0, 20, 142}) + pose.ArmPoint({4, 24, 117})) * 0.5;
	const Function arm = ShootAt(pose, upperArm, WeaponId::M4A1).GetFunction();
	EXPECT(arm.Handling < 0.7 * healthy.Handling);
	EXPECT(arm.SwayDeg > 2 * healthy.SwayDeg);
	EXPECT(arm.MoveSpeed > leg.MoveSpeed);

	const Function belly = ShootAt(pose, pose.TorsoPoint({0, -3, 106}), WeaponId::AKM).GetFunction();
	EXPECT(belly.LeanLimit < 0.95);

	Physiology fall;
	fall.ApplyFall(5);
	EXPECT(fall.GetFunction().CanSprint);
	fall.ApplyFall(11);
	EXPECT(!fall.GetFunction().CanSprint && fall.Alive());
	fall.ApplyFall(25);
	EXPECT(fall.Death() == CauseOfDeath::Fall);

	Physiology rested;
	EXPECT(TimeUntil(rested, 600, IsOut) < 0);
	EXPECT_NEAR(rested.BloodMl(), 5000, 1e-9);
}

/** Whatever takes the legs away, there is a wound to bandage, and after that the shooter stands again. */
static void TestNobodySitsForEver()
{
	const auto getsUp = [](Physiology p)
	{
		EXPECT(p.GetFunction().CanStand || p.LegWoundOpen());
		for (int i = 0; i < 20 && !p.GetFunction().CanStand; ++i)
		{
			p.StartTreatment();
			TimeUntil(p, 10, [](const Physiology& b) { return !b.Treating(); });
		}
		return p.GetFunction().CanStand;
	};

	// Falls too small to break a bone add up.
	Physiology falls;
	for (int i = 0; i < 12; ++i)
	{
		falls.ApplyFall(9.0);
		EXPECT(getsUp(falls));
	}

	// One bullet that enters at the hip and breaks both thighs.
	TissueTrack hips;
	hips.Hit = true;
	hips.EntryZone = Zone::Pelvis;
	hips.ZoneDamage[static_cast<int>(Zone::Pelvis)] = 5.0;
	hips.OrganHit[static_cast<int>(Organ::LeftFemur)] = hips.OrganHit[static_cast<int>(Organ::RightFemur)] = true;
	Physiology thighs;
	thighs.ApplyGunshot(hips);
	EXPECT(getsUp(thighs));
}

/** Every degree of a lean shows a little more, never much at once. */
static void TestLeanShowsGradually()
{
	const auto shown = [](double angle)
	{
		BodyPose pose;
		pose.Lean.AngleDeg = angle;
		return ExposedOutline(BodyZones(pose), {900, 0, 160}, [](const Vec3& p) { return p.y > 26; });
	};
	EXPECT_NEAR(ExposedOutline(BodyZones(BodyPose()), {900, 0, 160}, [](const Vec3&) { return true; }), 1, 1e-9);
	EXPECT(shown(0) < 0.05);
	double last = shown(0);
	for (double angle = 1; angle <= LeanPose::FullLeanDeg; angle += 1)
	{
		EXPECT(shown(angle) > last - 0.0005 && shown(angle) < last + 0.04); // the hips coming out behind the edge are the steepest part
		EXPECT(angle < 6 || shown(angle) > shown(angle - 2));
		last = shown(angle);
	}
	EXPECT(last > 0.2 && last < 0.5);
}

/** Sitting on the floor keeps every joint above it and the head within reach of a low wall. */
static void TestSittingPose()
{
	BodyPose down;
	down.Lean.Posture.Down = 1.0;
	EXPECT_NEAR(down.TorsoPoint({8, 0, 165}).z, 83, 1);
	for (const BodyCapsule<Zone>& part : BodyZones(down))
	{
		EXPECT(part.A.z - part.Radius > -1 && part.B.z - part.Radius > -1);
	}
	down.Lean.AngleDeg = LeanPose::FullLeanDeg;
	EXPECT(down.TorsoPoint({8, 0, 165}).y > 30);
}

/** Leaning past a corner exposes the head and shoulder, and nothing that stays behind the wall. */
static void TestLeanExposure()
{
	const Cartridge& c = GetWeapon(WeaponId::M4A1).Round;
	const auto exposed = [&](double lean, double lateral, double height)
	{
		BodyPose pose;
		pose.Lean.AngleDeg = lean;
		return TraceBody(pose, {500, lateral, height}, {-1, 0, 0}, 2000, c, 800).Hit;
	};
	const double corner = 32;
	EXPECT(!exposed(0, corner, 158));
	EXPECT(exposed(30, corner + 8, 158));
	EXPECT(!exposed(30, corner, 50)); // the legs stay in cover
	EXPECT(!exposed(-30, corner, 158));
}

static void TestArmShieldsChest()
{
	// A gap of air between an arm and the chest costs no speed, tissue does.
	const BodyPose pose;
	const Cartridge& c = GetWeapon(WeaponId::Glock17).Round;
	const TissueTrack side = TraceBody(pose, {0, 300, 137}, {0, -1, 0}, 2000, c, c.MuzzleVelocity);
	EXPECT(side.Hit && side.EntryZone == Zone::RightArm);
	EXPECT(side.Struck(Organ::RightLung));
	EXPECT(side.ExitSpeed < 200);
	EXPECT(!TraceBody(pose, {500, 0, 137}, {1, 0, 0}, 2000, c, 360).Hit);
	EXPECT(!TraceBody(pose, {500, 0, 137}, {-1, 0, 0}, 300, c, 360).Hit);
}

// ---------------------------------------------------------------- map

static void TestWalkProbe()
{
	std::vector<Block> blocks;
	const auto add = [&](Vec3 lo, Vec3 hi)
	{
		Block b;
		b.Box.Origin = (lo + hi) * 0.5;
		b.Half = (hi - lo) * 0.5;
		b.Material = Surface::Concrete;
		blocks.push_back(b);
	};
	add({-1000, -1000, -20}, {1000, 1000, 0});
	add({200, -1000, 0}, {220, 0, 300});
	BlockIndex index;
	index.Build(blocks);
	EXPECT(index.CanWalk({0, 500, 0}, {500, 500, 0}));
	EXPECT(!index.CanWalk({0, -500, 0}, {500, -500, 0})); // a wall
	EXPECT(!index.CanWalk({900, 500, 0}, {1100, 500, 0})); // an edge
	EXPECT(!index.CanWalk({0, 10, 0}, {500, 10, 0})); // too close to the wall's end to fit
}

static void TestSynth()
{
	const std::vector<Synth::Clip> clips = {Synth::Thud(1), Synth::Shot(1800, 1), Synth::Shot(500, 1), Synth::Step(1), Synth::Groan(1), Synth::Shout(1), Synth::Shout(2), Synth::Ringing(), Synth::PartyMusic()};
	for (const Synth::Clip& clip : clips)
	{
		int peak = 0;
		double sum = 0.0;
		for (const int16_t v : clip)
		{
			peak = std::max(peak, std::abs(static_cast<int>(v)));
			sum += v;
		}
		EXPECT(clip.size() > 3000);
		EXPECT(peak > 5000 && peak <= 32000);
		EXPECT(std::fabs(sum / static_cast<double>(clip.size())) < 900.0); // no constant offset, which would click
	}
}

static void TestCity()
{
	const CityLayout city;
	std::printf("  %zu blocks, %zu walkable points\n", city.Blocks.size(), city.Nodes.size());
	EXPECT(city.Blocks.size() > 4000 && city.Blocks.size() < 46000);

	std::set<int> reached[static_cast<int>(Region::Count)];
	int perTowerStorey[static_cast<int>(Region::Count)][40] = {};
	for (const NavNode& n : city.Nodes)
	{
		reached[static_cast<int>(n.Where)].insert(n.Storey);
		++perTowerStorey[static_cast<int>(n.Where)][n.Storey];
	}
	const auto storeys = [&](Region r, int lowest, int roof, int minimum)
	{
		for (int k = lowest; k <= roof; ++k)
		{
			if (perTowerStorey[static_cast<int>(r)][k] < minimum)
			{
				std::printf("  region %d storey %d has only %d reachable points\n", static_cast<int>(r), k, perTowerStorey[static_cast<int>(r)][k]);
			}
			EXPECT(perTowerStorey[static_cast<int>(r)][k] >= minimum);
		}
	};
	storeys(Region::Alder, 0, CityLayout::AlderStoreys - 1, 18);
	// What lies below the crossing in Birch is cut off from everything.
	storeys(Region::Birch, CityLayout::CrossingStorey, CityLayout::BirchStoreys, 10);
	EXPECT(reached[static_cast<int>(Region::Birch)].count(CityLayout::CrossingStorey - 1) == 0);
	for (int k = CityLayout::WreckStump; k < CityLayout::WreckStoreys; ++k)
	{
		EXPECT(reached[static_cast<int>(Region::Wreck)].count(k) == (k == CityLayout::WreckBreak ? 0 : 1)); // the climb, end to end
	}

	// The wreck joins the standing towers: no street needed from any tower to any other.
	for (const Region from : {Region::Alder, Region::Birch, Region::Wreck})
	{
		std::vector<bool> seen(city.Nodes.size(), false);
		std::vector<size_t> open;
		for (size_t i = 0; i < city.Nodes.size() && open.empty(); ++i)
		{
			if (city.Nodes[i].Where == from && city.Nodes[i].Storey >= (from == Region::Birch ? 13 : 9))
			{
				open.push_back(i);
				seen[i] = true;
			}
		}
		int met[static_cast<int>(Region::Count)] = {};
		while (!open.empty())
		{
			const NavNode& n = city.Nodes[open.back()];
			open.pop_back();
			++met[static_cast<int>(n.Where)];
			for (const int link : n.Links)
			{
				const Region where = city.Nodes[static_cast<size_t>(link)].Where;
				if (!seen[static_cast<size_t>(link)] && where != Region::Street)
				{
					seen[static_cast<size_t>(link)] = true;
					open.push_back(static_cast<size_t>(link));
				}
			}
		}
		for (const Region to : {Region::Alder, Region::Birch, Region::Wreck})
		{
			EXPECT(met[static_cast<int>(to)] > 100);
		}
	}
	// Every listed passage is usable by itself.
	const auto linked = [&](Region tower, int towerStorey, int wreckStorey)
	{
		for (const NavNode& n : city.Nodes)
		{
			for (const int link : n.Links)
			{
				const NavNode& m = city.Nodes[static_cast<size_t>(link)];
				if (n.Where == Region::Wreck && n.Storey == wreckStorey && m.Where == tower && m.Storey == towerStorey)
				{
					return true;
				}
			}
		}
		return false;
	};
	for (const CityLayout::Passage& p : CityLayout::Passages)
	{
		EXPECT(linked(p.Tower, p.TowerStorey, p.WreckStorey) == !CityLayout::IsShut(p));
	}
	EXPECT(linked(CityLayout::LateSlab.Tower, CityLayout::LateSlab.TowerStorey, CityLayout::LateSlab.WreckStorey));

	// No kerb to catch on where a slope begins or ends.
	BlockIndex index;
	index.Build(city.Blocks);
	for (const NavNode& n : city.Nodes)
	{
		for (const int link : n.Links)
		{
			const NavNode& m = city.Nodes[static_cast<size_t>(link)];
			if (n.Where != Region::Wreck || (m.Where != Region::Alder && m.Where != Region::Birch))
			{
				continue;
			}
			double before = n.Position.z, highestStep = 0.0;
			const Vec3 way = m.Position - n.Position;
			const double length = std::hypot(way.x, way.y);
			for (double along = 5.0; along < length; along += 5.0)
			{
				double ground = 0.0;
				if (index.FindGround(n.Position.x + way.x * along / length, n.Position.y + way.y * along / length, before - 40, before + 45, ground))
				{
					highestStep = std::max(highestStep, ground - before);
					before = ground;
				}
			}
			EXPECT(highestStep < 21.0); // beside its middle, because the floor of the wreck leans two ways
		}
	}

	const int street = city.NearestNode(city.Way.back().Arrive), top = city.NearestNode(city.FrameOf(Region::Alder).ToWorld({0, 0, (CityLayout::AlderStoreys - 1) * CityLayout::StoreyHeight}));
	EXPECT(city.FindPath(street, top).size() > 60);

	// Untouched and burning places on the same map, and no fire where people walk.
	int lamps = 0;
	for (const Block& b : city.Blocks)
	{
		lamps += b.Material == Surface::WarmLight ? 1 : 0;
	}
	EXPECT(lamps > 200);
	EXPECT(city.Fires.size() > 20 && city.Fires.size() < 140);
	int walkableFires = 0;
	for (const Fire& fire : city.Fires)
	{
		for (const NavNode& n : city.Nodes)
		{
			const Vec3 d = n.Position - fire.Position;
			walkableFires += n.Where != Region::Street && std::fabs(d.z) < 100.0 && std::hypot(d.x, d.y) < fire.Size ? 1 : 0;
		}
	}
	EXPECT(walkableFires == 0);

	// The story: the way down through Birch ends at the fire, and Cedar leads out to the street.
	const auto near = [&](const Vec3& p) { return city.NearestNode(p); };
	const auto distance = [&](int node, const Vec3& p) { return Length(city.Nodes[static_cast<size_t>(node)].Position - p); };
	const int wake = near(city.Places.WakeUp), party = near(city.Places.PartyCentre), call = near(city.Places.PhoneCall);
	EXPECT(distance(wake, city.Places.WakeUp) < 100);
	EXPECT(distance(party, city.Places.PartyCentre) < 100);
	EXPECT(distance(near(city.Places.PartyStart), city.Places.PartyStart) < 100);
	EXPECT(city.FindPath(party, call).size() < 6 && !city.FindPath(party, call).empty()); // through the door she stands behind
	const std::vector<int> out = city.FindPath(wake, street);
	EXPECT(!out.empty());
	bool throughWreck = false, throughAlder = false, pastFire = false;
	for (size_t i = 0; i < out.size(); ++i)
	{
		const NavNode& n = city.Nodes[static_cast<size_t>(out[i])];
		throughWreck |= n.Where == Region::Wreck;
		throughAlder |= n.Where == Region::Alder && n.Storey >= 2;
		if (i > 0)
		{
			const NavNode& last = city.Nodes[static_cast<size_t>(out[i - 1])];
			pastFire |= last.Where == Region::Birch && n.Where == Region::Birch && last.Storey > CityLayout::BurningStorey && n.Storey <= CityLayout::BurningStorey;
		}
	}
	EXPECT(throughWreck && throughAlder && !pastFire);

	const CityLayout again;
	EXPECT(again.Blocks.size() == city.Blocks.size() && again.Nodes.size() == city.Nodes.size());
	for (const Block& b : city.Blocks)
	{
		if (!(b.Half.x > 0 && b.Half.y > 0 && b.Half.z > 0))
		{
			EXPECT(false && "block with no volume");
			break;
		}
	}
}

/** Writes the map as JSON for a viewer: centre, half size, axes, material, then walkable points and fires. */
static void ExportCity(const char* file)
{
	const CityLayout city;
	std::ofstream f(file);
	char line[256];
	if (!f)
	{
		std::printf("cannot write %s\n", file);
		return;
	}
	f << "{\"blocks\":[";
	const char* comma = "";
	for (const Block& b : city.Blocks)
	{
		const Frame& x = b.Box;
		std::snprintf(line, sizeof(line), "%s[%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%d,%d]", comma, x.Origin.x, x.Origin.y, x.Origin.z,
			b.Half.x, b.Half.y, b.Half.z, x.X.x, x.X.y, x.X.z, x.Z.x, x.Z.y, x.Z.z, static_cast<int>(b.Material), static_cast<int>(b.When));
		f << line;
		comma = ",";
	}
	f << "],\"nodes\":[";
	comma = "";
	for (const NavNode& n : city.Nodes)
	{
		std::snprintf(line, sizeof(line), "%s[%.1f,%.1f,%.1f,%d,%d]", comma, n.Position.x, n.Position.y, n.Position.z, static_cast<int>(n.Where), n.Storey);
		f << line;
		comma = ",";
	}
	f << "],\"fires\":[";
	comma = "";
	for (const Fire& fire : city.Fires)
	{
		std::snprintf(line, sizeof(line), "%s[%.1f,%.1f,%.1f,%.1f]", comma, fire.Position.x, fire.Position.y, fire.Position.z, fire.Size);
		f << line;
		comma = ",";
	}
	f << "]}\n";
}

int main(int argc, char** argv)
{
	if (argc == 3 && std::string(argv[1]) == "--export-map")
	{
		ExportCity(argv[2]);
		return 0;
	}
	struct Test { const char* Name; void (*Run)(); };
	const Test tests[] = {
		{"gyro axes are independent", TestGyroAxes}, {"lean is continuous", TestLeanIsContinuous},
		{"clutch and rate mode", TestClutchAndRateMode}, {"lean locked to the ground", TestLeanIsLockedToTheGround}, {"sensor bias", TestSensorBias}, {"controller reports", TestPadReports},
		{"lean geometry", TestLeanGeometry}, {"ballistics", TestBallistics}, {"weapons", TestWeapons}, {"wounds", TestWounds},
		{"hit reaction", TestHitReaction}, {"blackouts end", TestBlackoutEnds}, {"sitting on the floor", TestSittingPose}, {"nobody sits for ever", TestNobodySitsForEver}, {"a lean shows gradually", TestLeanShowsGradually},
		{"limb damage hinders", TestLimbDamageHinders}, {"lean exposure", TestLeanExposure}, {"arm in front of chest", TestArmShieldsChest},
		{"walk probe", TestWalkProbe}, {"sounds", TestSynth}, {"city", TestCity}};
	for (const Test& t : tests)
	{
		std::printf("%s\n", t.Name);
		t.Run();
	}
	return Report();
}
