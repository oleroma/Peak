// Prints how much of an aiming player a guard sees at a door frame, per degree of lean, left against right. Passes or fails nothing.
// g++ -std=c++20 -O2 -I Source/Peak/Core -I Tests Tests/bar/Sides.cpp -o sides && ./sides [crouch, 0 to 1]
#define main PeekTestsMain
#include "PeekTests.cpp"
#undef main
int main(int count, char** words)
{
	const double crouch = count > 1 ? std::atof(words[1]) : 0.0;
	for (const double edge : {8.0, 15.0, 22.0, 30.0})
	{
		for (const int side : {-1, 1})
		{
			std::printf("edge %2.0f %s lean 2..32:", edge, side < 0 ? "left " : "right");
			for (double lean = 2; lean <= 32; lean += 3)
			{
				std::printf(" %5.1f", 100 * Doorway(edge, lean, 0, side, WeaponId::M4A1, crouch).Counted());
			}
			std::puts("");
		}
	}
	std::puts("steps of one degree, edge 15 left, per cent");
	for (double lean = 0; lean <= 32; lean += 1)
	{
		std::printf(" %.1f", 100 * Doorway(15, lean, 0, -1, WeaponId::M4A1, crouch).Counted());
	}
	std::puts("");
}
