// Peeks again and again at one guard who waits, with the looks and the counting as PeakBot::Sense does them. Prints on
// which peek the danger is enough for a shot, over 400 runs. Passes or fails nothing.
// g++ -std=c++20 -O2 -I Source/Peak/Core Tests/bar/Repeats.cpp -o repeats && ./repeats
#include <algorithm>
#include <cstdio>
#include <vector>
#include "CrewSense.h"
using namespace PeakCore;

int main()
{
	Random dice{7};
	std::puts("share, seconds out, seconds in, heights: median peek of the first shot, runs without one in 20 peeks, peeks never seen");
	for (const double share : {.12, .19, .28, .40})
		for (const double out : {.1, .2, .3})
			for (const double in : {.15, .25, .35, 1.0})
				for (const bool mixed : {false, true})
				{
					std::vector<int> first; int none = 0, missed = 0, peeks = 0;
					for (int run = 0; run < 400; ++run)
					{
						PlaceMemory places; double danger = 0, limit = 1, inView = -10, look = dice.Range(0, .05), last = 0; int shot = 0;
						for (int n = 0; n < 20 && !shot; ++n)
						{
							const double start = n * (out + in), end = start + out; bool seen = false; ++peeks;
							for (; look < start + out + in && !shot; )
							{
								const bool shows = look >= start && look < end; const double elapsed = look - last; last = look;
								if (shows)
								{
									const double hidden = look - inView;
									if (hidden > CrewTuning::HiddenLeast && hidden > elapsed + .01) places.Appears({0, 0, 165}, {900, 0, mixed && n % 2 ? 117.0 : 165.0}, hidden);
									if (hidden > CrewTuning::HiddenFully) limit = DangerNeeded(dice.Range(0, 1));
									inView = look; seen = true;
								}
								danger = StepDanger(danger, shows ? DangerRate(share, 900, places.Repeats) : 0.0, elapsed);
								if (shows && danger >= limit) shot = n + 1;
								look += shows ? .04 : .05;
							}
							missed += !seen;
						}
						shot ? first.push_back(shot) : void(++none);
					}
					std::sort(first.begin(), first.end());
					std::printf("%3.0f%% %.1f %.2f %-5s: %2d  %3d of 400  %.0f%%\n", share * 100, out, in, mixed ? "mixed" : "same", first.empty() ? 0 : first[first.size() / 2], none, 100.0 * missed / peeks);
				}
}
