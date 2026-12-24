// Decodes raw HID reports from DualSense and DualShock 4 controllers.
// Byte layouts and calibration follow the Linux kernel driver (drivers/hid/hid-playstation.c).
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include "GyroAim.h"

namespace PeakCore
{
enum class PadModel { DualSense, DualShock4 };

enum PadButton : uint32_t
{
	PadCross = 1u << 0, PadCircle = 1u << 1, PadSquare = 1u << 2, PadTriangle = 1u << 3,
	PadL1 = 1u << 4, PadR1 = 1u << 5, PadL2 = 1u << 6, PadR2 = 1u << 7,
	PadShare = 1u << 8, PadOptions = 1u << 9, PadL3 = 1u << 10, PadR3 = 1u << 11,
	PadUp = 1u << 12, PadDown = 1u << 13, PadLeft = 1u << 14, PadRight = 1u << 15,
	PadTouch = 1u << 16
};

struct PadState
{
	double LeftX = 0, LeftY = 0, RightX = 0, RightY = 0; // -1..1, up is positive
	double LeftTrigger = 0, RightTrigger = 0;            // 0..1
	uint32_t Buttons = 0;
	Vec3 GyroDegPerSec;
	Vec3 AccelG{0, 1, 0};
	uint32_t SensorTicks = 0;
};

inline int ReadS16(const uint8_t* p) { return static_cast<int16_t>(static_cast<uint16_t>(p[0] | (p[1] << 8))); }

struct PadCalibration
{
	double GyroScale[3] = {2048.0 / 32767.0, 2048.0 / 32767.0, 2048.0 / 32767.0}; // degrees per second per count
	double AccelScale[3] = {4.0 / 32767.0, 4.0 / 32767.0, 4.0 / 32767.0};         // g per count
	double AccelBias[3] = {0, 0, 0};

	/** Reads the factory calibration feature report. Axes with nonsense values keep the nominal scale. */
	static PadCalibration FromReport(const uint8_t* data, size_t size, bool plusValuesFirst)
	{
		PadCalibration c;
		if (size < 35)
		{
			return c;
		}
		const double speed2x = ReadS16(data + 19) + ReadS16(data + 21);
		for (int axis = 0; axis < 3; ++axis)
		{
			const int bias = ReadS16(data + 1 + axis * 2);
			const int plus = ReadS16(data + (plusValuesFirst ? 7 + axis * 2 : 7 + axis * 4));
			const int minus = ReadS16(data + (plusValuesFirst ? 13 + axis * 2 : 9 + axis * 4));
			const int span = std::abs(plus - bias) + std::abs(minus - bias);
			if (span > 0 && speed2x > 0)
			{
				c.GyroScale[axis] = speed2x / span;
			}
			const int accelPlus = ReadS16(data + 23 + axis * 4);
			const int accelMinus = ReadS16(data + 25 + axis * 4);
			const int range = accelPlus - accelMinus;
			if (range > 0)
			{
				c.AccelScale[axis] = 2.0 / range;
				c.AccelBias[axis] = accelPlus - range / 2.0;
			}
		}
		return c;
	}
};

/** Seconds between two sensor timestamps, allowing for the counter wrapping. */
inline double SensorSeconds(PadModel model, uint32_t previous, uint32_t current)
{
	return model == PadModel::DualSense
		? static_cast<double>(current - previous) / 3000000.0
		: static_cast<double>((current - previous) & 0xFFFFu) * 16.0 / 3000000.0;
}

/** Returns false for reports without motion data, such as the short Bluetooth compatibility report. */
inline bool ParsePadReport(PadModel model, const PadCalibration& cal, const uint8_t* data, size_t size, PadState& out)
{
	const bool sense = model == PadModel::DualSense;
	size_t base = 0;
	if (size >= 64 && size < 78 && data[0] == 0x01)
	{
		base = 1; // USB
	}
	else if (sense && size >= 78 && data[0] == 0x31)
	{
		base = 2; // Bluetooth
	}
	else if (!sense && size >= 78 && data[0] == 0x11)
	{
		base = 3; // Bluetooth
	}
	else
	{
		return false;
	}
	const uint8_t* r = data + base;
	const auto stick = [](uint8_t v) { return Clamp((v - 127.5) / 127.5, -1.0, 1.0); };
	out.LeftX = stick(r[0]);
	out.LeftY = -stick(r[1]);
	out.RightX = stick(r[2]);
	out.RightY = -stick(r[3]);

	const uint8_t* buttons = r + (sense ? 7 : 4);
	const uint8_t* triggers = r + (sense ? 4 : 7);
	const uint8_t* gyro = r + (sense ? 15 : 12);
	const uint8_t* accel = gyro + 6;
	out.LeftTrigger = triggers[0] / 255.0;
	out.RightTrigger = triggers[1] / 255.0;

	uint32_t b = 0;
	const auto map = [&b](uint8_t value, uint8_t mask, PadButton button) { if (value & mask) { b |= button; } };
	map(buttons[0], 0x10, PadSquare);
	map(buttons[0], 0x20, PadCross);
	map(buttons[0], 0x40, PadCircle);
	map(buttons[0], 0x80, PadTriangle);
	map(buttons[1], 0x01, PadL1);
	map(buttons[1], 0x02, PadR1);
	map(buttons[1], 0x04, PadL2);
	map(buttons[1], 0x08, PadR2);
	map(buttons[1], 0x10, PadShare);
	map(buttons[1], 0x20, PadOptions);
	map(buttons[1], 0x40, PadL3);
	map(buttons[1], 0x80, PadR3);
	map(buttons[2], 0x02, PadTouch);
	const int hat = buttons[0] & 0x0F; // 0 is up, then clockwise in 45 degree steps, 8 is released
	if (hat == 7 || hat == 0 || hat == 1) { b |= PadUp; }
	if (hat >= 1 && hat <= 3) { b |= PadRight; }
	if (hat >= 3 && hat <= 5) { b |= PadDown; }
	if (hat >= 5 && hat <= 7) { b |= PadLeft; }
	out.Buttons = b;

	double g[3], a[3];
	for (int axis = 0; axis < 3; ++axis)
	{
		g[axis] = ReadS16(gyro + axis * 2) * cal.GyroScale[axis];
		a[axis] = (ReadS16(accel + axis * 2) - cal.AccelBias[axis]) * cal.AccelScale[axis];
	}
	out.GyroDegPerSec = {g[0], g[1], g[2]};
	out.AccelG = {a[0], a[1], a[2]};
	if (sense)
	{
		const uint8_t* t = r + 27;
		out.SensorTicks = static_cast<uint32_t>(t[0]) | (static_cast<uint32_t>(t[1]) << 8)
			| (static_cast<uint32_t>(t[2]) << 16) | (static_cast<uint32_t>(t[3]) << 24);
	}
	else
	{
		out.SensorTicks = static_cast<uint32_t>(r[9] | (r[10] << 8));
	}
	return true;
}
}
