// Who comes next when several invaders wait for the motion model, which moves one after the other (Bricks.h): whoever has the least
// left of his last movement, and those whom nobody sees after the others.
#pragma once

#include <algorithm>
#include <vector>

#include "Bricks.h"

namespace PeakCore
{
class BrickQueue
{
public:
	static constexpr size_t Most = 4;       // at some 60 ms each; more than that, and the answers would come too late
	static constexpr double Unseen = .5;    // seconds that somebody unseen can wait longer

	struct Asked
	{
		int Number = 0;
		double Ends = 0.0; // when his last movement does
		double Due = 0.0;
		bool Seen = true;
		std::shared_ptr<BrickAsk> Question;
	};

	/** False if there is no room for him. `out` is the number of somebody unseen who had to go for him, or 0. */
	bool Put(int number, const BrickAsk& ask, double now, int& out)
	{
		out = 0;
		if (All.size() >= Most)
		{
			const auto last = std::max_element(All.begin(), All.end(), Before);
			if (!ask.Seen || last->Seen)
			{
				return false;
			}
			out = last->Number;
			All.erase(last);
		}
		const double ends = now + ask.Within;
		All.push_back({number, ends, ends + (ask.Seen ? 0.0 : Unseen), ask.Seen, std::make_shared<BrickAsk>(ask)});
		return true;
	}
	/** False if nobody waits. */
	bool Take(Asked& next)
	{
		if (All.empty())
		{
			return false;
		}
		const auto first = std::min_element(All.begin(), All.end(), Before);
		next = *first;
		All.erase(first);
		return true;
	}
	void Forget(int number)
	{
		std::erase_if(All, [number](const Asked& one) { return one.Number == number; });
	}
	size_t Size() const { return All.size(); }

private:
	static bool Before(const Asked& a, const Asked& b) { return a.Due < b.Due; }

	std::vector<Asked> All;
};
}
