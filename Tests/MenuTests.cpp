#include "Check.h"
#include "MenuRules.h"

using namespace PeakCore;

static void Sliders()
{
	const SliderRange plain{0.8, 1.5, 0.05};
	EXPECT_NEAR(plain.Next(1.0, 1), 1.05, 1e-9);
	EXPECT_NEAR(plain.Next(1.5, 1), 1.5, 1e-9);
	EXPECT_NEAR(plain.At(0.0), 0.8, 1e-9);
	EXPECT_NEAR(plain.At(2.0), 1.5, 1e-9);

	const SliderRange mouse{0.05, 10.0, 0.05, 0.01, 0.5, false};
	EXPECT_NEAR(mouse.Next(0.5, 1), 0.55, 1e-9);
	EXPECT_NEAR(mouse.Next(0.5, -1), 0.49, 1e-9);
	EXPECT_NEAR(mouse.Next(0.49, 1), 0.5, 1e-9);
	EXPECT_NEAR(mouse.Next(0.05, -1), 0.05, 1e-9);
	EXPECT(mouse.Along(1.0) > 0.4 && mouse.Along(1.0) < 0.7); // the usual values are not squeezed into one end
	for (const SliderRange& range : {plain, mouse})
	{
		// Every value up and back down again, and the bar agrees with the value.
		int steps = 0;
		for (double v = range.Lowest; v < range.Highest - 1e-6 && steps < 1000; ++steps)
		{
			const double next = range.Next(v, 1);
			EXPECT(next > v);
			EXPECT_NEAR(range.Next(next, -1), v, 1e-6);
			EXPECT_NEAR(range.At(range.Along(v)), v, 1e-6);
			v = next;
		}
		EXPECT(steps < 1000);
		EXPECT_NEAR(range.Along(range.Lowest), 0.0, 1e-9);
		EXPECT_NEAR(range.Along(range.Highest), 1.0, 1e-9);
	}
}

static void Shape()
{
	std::vector<bool> headings(22, false);
	headings[0] = headings[5] = headings[8] = headings[17] = true;
	const MenuShape shape(headings);
	EXPECT(shape.Top >= 0.0 && shape.Top + shape.Height <= 1080.0); // all of it is on the screen
	for (int i = 0; i < 22; ++i)
	{
		const double top = shape.Rows[static_cast<size_t>(i)];
		EXPECT(shape.RowAt(0.0, top + 1.0) == i);
		EXPECT(shape.RowAt(0.0, top + MenuShape::RowHeight - 1.0) == i);
		EXPECT(shape.RowAt(MenuShape::Width, top + 1.0) == -1);
	}
	EXPECT(shape.RowAt(0.0, shape.Rows[5] - 1.0) == -1); // a heading
	EXPECT(shape.Rows.back() + MenuShape::RowHeight <= shape.HintTop() + 1.0);
	EXPECT_NEAR(MenuShape::BarShare(MenuShape::BarLeft - MenuShape::Width * 0.5), 0.0, 1e-9);
	EXPECT(MenuShape::OnBar(MenuShape::BarLeft - MenuShape::Width * 0.5));
	EXPECT(!MenuShape::OnBar(-MenuShape::Width * 0.5));
}

/** Turns, tilts or rolls a simulated pad and returns what the game made of it. */
static GyroOutput MoveHand(const GyroSettings& settings, const Vec3& axis, double degrees)
{
	constexpr double dt = 1.0 / 250.0, speed = 60.0;
	GyroAim gyro;
	gyro.Settings = settings;
	MotionSample rest;
	rest.DeltaSeconds = dt;
	GyroOutput sum;
	gyro.Update(rest, true);
	Vec3 up{0, 1, 0};
	const int samples = static_cast<int>(std::lround(degrees / speed / dt));
	for (int i = 0; i < samples; ++i)
	{
		up = RotateAround(up, axis, -speed * DegToRad * dt);
		MotionSample motion;
		motion.GyroDegPerSec = axis * speed;
		motion.AccelG = up;
		motion.DeltaSeconds = dt;
		const GyroOutput out = gyro.Update(motion, true);
		sum.YawDeltaDeg += out.YawDeltaDeg;
		sum.PitchDeltaDeg += out.PitchDeltaDeg;
		sum.LeanTargetDeg = out.LeanTargetDeg;
	}
	return sum;
}

/** The numbers in the hints must be what the gyro really does. */
static void Hands()
{
	EXPECT_NEAR(MouseCmPerTurn(1.0, 800.0), 16.33, 0.01);
	EXPECT_NEAR(MouseCmPerTurn(2.0, 800.0), 8.16, 0.01);
	EXPECT(MouseCmPerTurn(0.0, 800.0) < 1e6); // a broken file

	GyroSettings settings;
	for (const double sensitivity : {1.0, 3.0, 6.0})
	{
		settings.YawSensitivity = sensitivity;
		EXPECT_NEAR(std::fabs(MoveHand(settings, {0, 1, 0}, HandDegPerTurn(sensitivity)).YawDeltaDeg), 360.0, 4.0);
	}
	settings.PitchSensitivity = 2.5;
	EXPECT_NEAR(std::fabs(MoveHand(settings, {1, 0, 0}, 20.0).PitchDeltaDeg), 50.0, 1.5);
	for (const LeanMode mode : {LeanMode::Tilt, LeanMode::Rate})
	{
		settings.Mode = mode;
		const double hand = HandDegForFullLean(settings);
		EXPECT_NEAR(std::fabs(MoveHand(settings, {0, 0, 1}, hand - 2.0).LeanTargetDeg), settings.MaxLeanDeg - 2.0 * settings.LeanSensitivity, 1.0);
		EXPECT_NEAR(std::fabs(MoveHand(settings, {0, 0, 1}, hand + 2.0).LeanTargetDeg), settings.MaxLeanDeg, 1e-6);
	}
}

int main()
{
	Sliders();
	Shape();
	Hands();
	return Report();
}
