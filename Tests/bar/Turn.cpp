// Prints how far the aimed gun rises while a standing player turns to a long wall that is far enough away for a level gun. Passes or fails nothing.
// g++ -std=c++20 -O2 -I Source/Peak/Core -I Tests Tests/bar/Turn.cpp -o turn && ./turn
#define main PeekTestsMain
#include "PeekTests.cpp"
#undef main
static double Rise(const Carrier& c) { return std::asin(Clamp((c.Muzzle.z - c.Grip.z) / Length(c.Muzzle - c.Grip), -1.0, 1.0)) * RadToDeg; }
int main()
{
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::M870})
	{
		for (const double off : {130.0, 160.0, 200.0, 250.0})
		{
			std::printf("%-14s wall %3.0f cm:", GetWeapon(id).Name, off);
			for (const double speed : {60.0, 120.0, 200.0, 360.0})
			{
				Carrier c;
				c.Id = id;
				c.Aiming = true;
				c.Around.Plane = off;
				c.Around.SlantDeg = 80.0;
				constexpr double Dt = 1.0 / 144;
				for (double t = 0; t < 1.5; t += Dt) { c.Step(Dt); }
				double most = 0, up = 0;
				for (double t = 0; t < 2.0; t += Dt)
				{
					c.Around.SlantDeg = std::max(c.Around.SlantDeg - speed * Dt, 0.0);
					c.Step(Dt);
					const double rise = Rise(c);
					most = std::max(most, rise);
					up += rise > 3.0 ? Dt : 0.0;
				}
				std::printf("  %3.0f deg/s: %4.1f deg up, %.2f s", speed, most, up);
			}
			std::puts("");
		}
	}
}
