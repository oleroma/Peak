// Prints how far the drawn head and hit head are from the eye that looks, sideways and up, with the gait's bones. Passes or fails nothing.
// g++ -std=c++20 -O2 -I Source/Peak/Core Tests/bar/Head.cpp -o head && ./head
#include <cstdio>
#include "BodyModels.h"
#include "Gait.h"
using namespace PeakCore;
int main()
{
	const auto ground = [](double, double, double) { return GroundPoint{0, {0, 0, 1}}; };
	std::puts("eyes of the drawn head against the player's eye, cm (forward, right, up), over 3 s: mean and worst sideways");
	for (const double speed : {0.0, 150.0, 330.0})
		for (const double crouch : {0.0, 1.0})
			for (const double aim : {0.0, 1.0})
				for (const double lean : {-32.0, -16.0, 0.0, 16.0, 32.0})
				{
					Gait gait; BodyPose pose; GaitInput in; in.Hold = 1; in.Aim = aim;
					pose.Lean.AngleDeg = lean; pose.Lean.Posture.Crouch = crouch;
					Vec3 sum; double worst = 0, up = 0; int n = 0;
					for (int i = 0; i < 480; ++i)
					{
						in.Velocity = {0, speed, 0}; in.Position += in.Velocity * (1 / 120.0);
						gait.Update(pose, in, 1 / 120.0, ground);
						if (i < 120) continue;
						const Vec3 off = pose.Bones.Head.Point({8, 0, 165}) - pose.EyePoint();
						sum += off; ++n; worst = std::max(worst, std::fabs(off.y)); up = std::max(up, std::fabs(off.z));
					}
					std::printf("  %3.0f cm/s %s %s lean %4.0f: %5.1f %5.1f %5.1f, worst %4.1f side %4.1f up\n", speed, crouch > 0 ? "low " : "tall", aim > 0 ? "aim" : "hip", lean, sum.x / n, sum.y / n, sum.z / n, worst, up);
				}
}
