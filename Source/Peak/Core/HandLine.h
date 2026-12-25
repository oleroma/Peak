// Where the hand points when the eye cannot follow it. Whoever holds a gun round a corner still feels which way it looks, and
// this line stands for that: it leaves the barrel along the bore and is drawn over everything, the wall as well.
//
// It is only a direction. It is worked out from the gun and nothing else, so it cannot tell what is there: it has the same
// length and the same look over an empty street, a wall and an enemy.
#pragma once

#include <vector>

#include "PeakMath.h"
#include "Tuning.h"

namespace PeakCore
{
namespace HandLineTuning
{
inline TunedSwitch Seen{"Corners", "Helper line", true, "The direction of a gun that the eye cannot see, from the barrel on."};
inline Tuned Length{"Corners", "Line length", 900.0, 100.0, 5000.0, 50.0, "cm", "It fades out on the way. It never shows what is there."};
inline Tuned Bright{"Corners", "Line strength", .75, .1, 1.0, .05, "", "At the barrel."};
inline Tuned Thick{"Corners", "Line thickness", .55, .1, 2.0, .05, "cm", ""};
}

/** One piece of the line on the screen. */
struct HandLinePiece
{
	double X0 = 0.0, Y0 = 0.0, X1 = 0.0, Y1 = 0.0; // from the middle of the picture, right and down, in halves of its width
	double Wide = 0.0;                             // in the same measure
	double Alpha = 0.0;
};

class HandLine
{
public:
	static constexpr double Seconds = .12;    // to come and to go

	/** Blind is CornerPeek::Blind. Who aims, sees for themselves. */
	void Update(double blind, bool aiming, double dt)
	{
		Shown = MoveTowards(Shown, aiming || !HandLineTuning::Seen ? 0.0 : Ramp(blind, .15, .6), dt / Seconds);
	}
	double Strength() const { return Shown; }

	/** The muzzle and the bore as the eye has them: x ahead, y right, z up, cm. The field of view is the one across the picture. */
	std::vector<HandLinePiece> Draw(const Vec3& muzzle, const Vec3& bore, double fovDeg) const
	{
		constexpr double Nearest = 8.0, Thinnest = .0011, Thickest = .0045;
		const double LengthCm = HandLineTuning::Length, ThickCm = HandLineTuning::Thick, Brightest = HandLineTuning::Bright;
		constexpr int Pieces = 28;
		std::vector<HandLinePiece> out;
		if (Shown <= 0.0)
		{
			return out;
		}
		const double scale = 1.0 / std::tan(Clamp(fovDeg, 20.0, 150.0) * .5 * DegToRad);
		const Vec3 way = Normalized(bore, {1, 0, 0});
		double begin = 0.0, end = LengthCm;
		// What is behind the eye has no place on the screen.
		if (muzzle.x < Nearest)
		{
			if (way.x <= 1e-6)
			{
				return out;
			}
			begin = (Nearest - muzzle.x) / way.x;
		}
		if (way.x < 0.0)
		{
			end = std::min(end, (muzzle.x - Nearest) / -way.x);
		}
		if (begin >= end)
		{
			return out;
		}
		// Near pieces are short, because there a centimetre is long on the screen.
		const auto along = [&](int i) { const double t = static_cast<double>(i) / Pieces; return begin + (end - begin) * t * t * t; };
		Vec3 from = muzzle + way * begin;
		for (int i = 0; i < Pieces; ++i)
		{
			const double far = along(i + 1), middle = .5 * (along(i) + far);
			const Vec3 to = muzzle + way * far;
			const double depth = .5 * (from.x + to.x);
			out.push_back({scale * from.y / from.x, -scale * from.z / from.x, scale * to.y / to.x, -scale * to.z / to.x,
				Clamp(scale * ThickCm / depth, Thinnest, Thickest), Brightest * Shown * Ramp(middle, -6.0, 10.0) * std::pow(1.0 - middle / LengthCm, 1.5)});
			from = to;
		}
		return out;
	}

private:
	double Shown = 0.0;
};
}
