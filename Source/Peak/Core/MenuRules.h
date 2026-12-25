// The settings menu without its drawing: where its lines are, how its sliders move, and what the
// sensitivities mean for a real hand. Lengths are pixels on a screen 1080 high.
#pragma once

#include <vector>

#include "GyroAim.h"

namespace PeakCore
{
struct SliderRange
{
	double Lowest = 0.0;
	double Highest = 1.0;
	double Step = 0.05;
	double FineStep = 0.0;  // used below FineBelow
	double FineBelow = 0.0;
	bool Even = true;       // false: the bar gives every doubling the same length

	double Along(double value) const
	{
		const double v = Clamp(value, Lowest, Highest);
		return Even ? (v - Lowest) / (Highest - Lowest) : std::log(v / Lowest) / std::log(Highest / Lowest);
	}
	/** The value at a place on the bar, 0 to 1. */
	double At(double share) const
	{
		const double s = Clamp(share, 0.0, 1.0);
		return Snap(Even ? Lowest + s * (Highest - Lowest) : Lowest * std::pow(Highest / Lowest, s));
	}
	/** One step up (1) or down (-1). */
	double Next(double value, int direction) const
	{
		const bool fine = direction < 0 ? value <= FineBelow + 1e-6 : value < FineBelow - 1e-6;
		const double step = fine ? FineStep : Step;
		return Clamp(std::round(value / step + direction) * step, Lowest, Highest);
	}

private:
	double Snap(double value) const
	{
		const double step = value < FineBelow ? FineStep : Step;
		return Clamp(std::round(value / step) * step, Lowest, Highest);
	}
};

/** One panel in the middle of the screen, its lines from top to bottom, some with a heading above. */
struct MenuShape
{
	static constexpr double Width = 760.0;
	static constexpr double Padding = 30.0;
	static constexpr double RowHeight = 33.0;
	static constexpr double HeadingHeight = 34.0;
	static constexpr double HintHeight = 100.0; // for the hint and the keys
	static constexpr double BarLeft = Width * 0.50;
	static constexpr double BarWidth = Width * 0.28;

	std::vector<double> Rows; // the upper edge of each, from the top of the screen
	double Top = 0.0;
	double Height = 0.0;

	explicit MenuShape(const std::vector<bool>& headings)
	{
		Height = Padding * 0.9 + HintHeight;
		for (const bool heading : headings)
		{
			Height += RowHeight + (heading ? HeadingHeight : 0.0);
		}
		Top = (1080.0 - Height) * 0.5;
		double y = Top + Padding * 0.4;
		for (const bool heading : headings)
		{
			y += heading ? HeadingHeight : 0.0;
			Rows.push_back(y);
			y += RowHeight;
		}
	}

	double HintTop() const { return Top + Height - HintHeight; }

	/** X counts from the middle of the screen. Returns -1 between and beside the lines. */
	int RowAt(double x, double y) const
	{
		for (size_t i = 0; i < Rows.size(); ++i)
		{
			if (std::fabs(x) <= Width * 0.5 && y >= Rows[i] && y < Rows[i] + RowHeight)
			{
				return static_cast<int>(i);
			}
		}
		return -1;
	}
	/** Where X is along the bar: 0 to 1 on it. */
	static double BarShare(double x) { return (x + Width * 0.5 - BarLeft) / BarWidth; }
	/** A little beside the bar still counts, or its ends could not be reached. */
	static bool OnBar(double x)
	{
		const double share = BarShare(x);
		return share > -0.08 && share < 1.08;
	}
};

/** Unreal's mouse axis: this many degrees per count at a sensitivity of 1. */
inline constexpr double MouseDegPerCount = 0.07;

/** Centimetres the mouse moves for one turn in the game. */
inline double MouseCmPerTurn(double sensitivity, double dotsPerInch)
{
	return 360.0 / (MouseDegPerCount * std::max(sensitivity, 0.01)) / dotsPerInch * 2.54;
}

/** Degrees the hand turns for one turn in the game. */
inline double HandDegPerTurn(double sensitivity)
{
	return 360.0 / std::max(sensitivity, 0.01);
}

/** Degrees the hand rolls from upright to the full lean. */
inline double HandDegForFullLean(const GyroSettings& s)
{
	return s.MaxLeanDeg / std::max(s.LeanSensitivity, 0.01) + (s.Mode == LeanMode::Tilt ? s.LeanDeadzoneDeg : 0.0);
}
}
