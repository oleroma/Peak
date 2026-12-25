// A weight on a damped spring: what most of the player's own gun and arms hang on.
#pragma once

#include "PeakMath.h"

namespace PeakCore
{
/** A weight on a damped spring, solved exactly, so it moves the same at every frame rate. */
struct DampedSpring
{
	double At = 0.0, Speed = 0.0;

	void Step(double target, double frequency, double damping, double dt)
	{
		const double x = At - target;
		const double fade = std::exp(-damping * frequency * dt);
		if (damping > .999)
		{
			const double c = Speed + frequency * x;
			At = target + (x + c * dt) * fade;
			Speed = (Speed - c * frequency * dt) * fade;
			return;
		}
		const double w = frequency * std::sqrt(1.0 - damping * damping);
		const double b = (Speed + damping * frequency * x) / w, s = std::sin(w * dt), c = std::cos(w * dt);
		At = target + (x * c + b * s) * fade;
		Speed = (Speed * c - (damping * Speed + frequency * x) * frequency / w * s) * fade;
	}
};
}
