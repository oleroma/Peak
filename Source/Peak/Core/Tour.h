// The numbers and lists of the tour through the city (-PeakTour, see PeakTour.cpp): what a run of frames says about speed,
// which changes are measured against the full picture, and who stands where in the speed test.
#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include "CityLayout.h"
#include "Quality.h"

namespace PeakCore
{
/** Frames a second over a run of frames. Stutter shows in the worst shares: the speed during the slowest frames alone. */
struct FrameReport
{
	int Frames = 0;
	double Average = 0.0, Median = 0.0, Worst1 = 0.0, Worst01 = 0.0; // the slowest hundredth and thousandth
	double FrameMs = 0.0, LongestMs = 0.0;
};

inline double MeanOf(const std::vector<double>& values)
{
	double sum = 0.0;
	for (const double value : values)
	{
		sum += value;
	}
	return values.empty() ? 0.0 : sum / static_cast<double>(values.size());
}

/** From the length of every frame in milliseconds. */
inline FrameReport ReportOf(std::vector<double> ms)
{
	FrameReport report;
	if (ms.empty())
	{
		return report;
	}
	std::sort(ms.begin(), ms.end(), std::greater<>());
	const auto speed = [](double length) { return length > 0.0 ? 1000.0 / length : 0.0; };
	const auto slowest = [&](size_t oneIn) // never less than one frame
	{
		const size_t count = std::max<size_t>(1, (ms.size() + oneIn / 2) / oneIn);
		return speed(MeanOf({ms.begin(), ms.begin() + static_cast<std::ptrdiff_t>(count)}));
	};
	const size_t half = ms.size() / 2;
	report.Frames = static_cast<int>(ms.size());
	report.FrameMs = MeanOf(ms);
	report.LongestMs = ms.front();
	report.Average = speed(report.FrameMs);
	report.Median = speed(ms.size() % 2 == 1 ? ms[half] : 0.5 * (ms[half - 1] + ms[half]));
	report.Worst1 = slowest(100);
	report.Worst01 = slowest(1000);
	return report;
}

inline std::string Stripped(const std::string& text)
{
	const char* const space = " \t\r\n";
	const size_t first = text.find_first_not_of(space);
	return first == std::string::npos ? std::string() : text.substr(first, text.find_last_not_of(space) - first + 1);
}

inline std::string Lowered(std::string text)
{
	std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return text;
}

/** "a, b,,c" is a, b and c. */
inline std::vector<std::string> CommaList(const std::string& text)
{
	std::vector<std::string> parts;
	std::istringstream stream(text);
	for (std::string part; std::getline(stream, part, ',');)
	{
		if (part = Stripped(part); !part.empty())
		{
			parts.push_back(part);
		}
	}
	return parts;
}

/** Low to Ultra, or -1 for any other word. */
inline int LevelFromName(const std::string& name)
{
	for (int level = 0; level < QualityLevels; ++level)
	{
		if (Lowered(QualityName(static_cast<QualityLevel>(level))) == Lowered(Stripped(name)))
		{
			return level;
		}
	}
	return -1;
}

/** Which of these places to visit, in the order they are listed, which is the way down. Asked for by the beginning of the name;
 *  nothing asked for is all of them. What fits no name goes to missing. */
inline std::vector<int> TourOrder(const std::vector<std::string>& names, const std::vector<std::string>& only, std::vector<std::string>& missing)
{
	std::vector<char> found(only.size(), 0);
	std::vector<int> order;
	for (size_t i = 0; i < names.size(); ++i)
	{
		bool wanted = only.empty();
		for (size_t k = 0; k < only.size(); ++k)
		{
			if (Lowered(names[i]).rfind(Lowered(only[k]), 0) == 0)
			{
				wanted = true;
				found[k] = 1;
			}
		}
		if (wanted)
		{
			order.push_back(static_cast<int>(i));
		}
	}
	for (size_t k = 0; k < only.size(); ++k)
	{
		if (!found[k])
		{
			missing.push_back(only[k]);
		}
	}
	return order;
}

/** A number for a table. */
inline std::string Rounded(double value, int digits = 1)
{
	char text[64];
	std::snprintf(text, sizeof text, "%.*f", digits, value);
	return text;
}

/** Whether a console variable has this value: 1, 1.0 and true are the same. */
inline bool SameValue(const std::string& a, const std::string& b)
{
	const auto number = [](std::string text, double& value)
	{
		text = Lowered(Stripped(text));
		if (text == "true" || text == "false")
		{
			value = text == "true" ? 1.0 : 0.0;
			return true;
		}
		char* end = nullptr;
		value = std::strtod(text.c_str(), &end);
		return !text.empty() && *end == '\0';
	};
	double x = 0.0, y = 0.0;
	return number(a, x) && number(b, y) ? std::fabs(x - y) < 1.0e-4 : Lowered(Stripped(a)) == Lowered(Stripped(b));
}

/** One cell of a table. Quotes only where a comma would break it. */
inline std::string CsvCell(const std::string& text)
{
	if (text.find_first_of(",\"\r\n") == std::string::npos)
	{
		return text;
	}
	std::string cell = "\"";
	for (const char c : text)
	{
		cell += c == '"' ? "\"\"" : std::string(1, c);
	}
	return cell + "\"";
}

inline std::string CsvRow(const std::vector<std::string>& cells)
{
	std::string row;
	for (size_t i = 0; i < cells.size(); ++i)
	{
		row += (i > 0 ? "," : "") + CsvCell(cells[i]);
	}
	return row + "\n";
}

/** For the name of a file: small letters, numbers and underscores. */
inline std::string FileWord(const std::string& name)
{
	std::string word;
	for (const char c : Lowered(name))
	{
		if (std::isalnum(static_cast<unsigned char>(c)))
		{
			word += c;
		}
		else if (!word.empty() && word.back() != '_')
		{
			word += '_';
		}
	}
	while (!word.empty() && word.back() == '_')
	{
		word.pop_back();
	}
	return word;
}

/** One step of a switch: a console variable and its value, or "hide" and the name of the components that vanish. */
struct TourChange
{
	std::string What;
	std::string Value;

	bool Hides() const { return What == "hide"; }
};

/** Something the picture can do without, to see what it costs. */
struct TourSwitch
{
	std::string Name;
	std::vector<TourChange> Changes;
};

/** Tools/tour/switches.txt. */
struct SwitchList
{
	std::vector<std::string> Spots; // where they are measured, by the beginning of the name
	std::vector<TourSwitch> Switches;
	std::vector<std::string> Problems; // lines that make no sense
};

/** A line is "name: variable value, variable value", "name: hide component" or "spots: s01, s16". # starts a remark. */
inline SwitchList ReadSwitches(const std::string& text)
{
	SwitchList list;
	std::istringstream lines(text.rfind("\xEF\xBB\xBF", 0) == 0 ? text.substr(3) : text);
	int number = 0;
	for (std::string line; std::getline(lines, line);)
	{
		++number;
		line = Stripped(line.substr(0, line.find('#')));
		if (line.empty())
		{
			continue;
		}
		const auto complain = [&](const std::string& why) { list.Problems.push_back("line " + std::to_string(number) + ": " + why); };
		const size_t colon = line.find(':');
		const std::string name = Stripped(line.substr(0, colon));
		const std::vector<std::string> parts = colon == std::string::npos ? std::vector<std::string>() : CommaList(line.substr(colon + 1));
		if (FileWord(name).empty() || parts.empty())
		{
			complain("not \"name: variable value\"");
			continue;
		}
		if (Lowered(name) == "spots")
		{
			list.Spots = parts;
			continue;
		}
		TourSwitch made{name, {}};
		for (const std::string& part : parts)
		{
			const size_t gap = part.find_first_of(" \t=");
			TourChange change{part.substr(0, gap), gap == std::string::npos ? std::string() : part.substr(gap)};
			change.Value.erase(0, change.Value.find_first_not_of(" \t="));
			if (change.What.empty() || change.Value.empty())
			{
				made.Changes.clear();
				complain("no value in \"" + part + "\"");
				break;
			}
			made.Changes.push_back(change);
		}
		const auto same = [&](const TourSwitch& other) { return FileWord(other.Name) == FileWord(name); };
		if (std::any_of(list.Switches.begin(), list.Switches.end(), same))
		{
			complain("a second \"" + name + "\""); // its pictures would replace those of the first
		}
		else if (!made.Changes.empty())
		{
			list.Switches.push_back(made);
		}
	}
	return list;
}

/** Tells when everything has been loaded. One finished shader or texture often asks for the next, so it has to stay quiet for a while. */
class QuietWait
{
public:
	enum class Result { Waiting, Quiet, GaveUp };

	QuietWait() = default;
	QuietWait(int frames, double mostSeconds) : FramesNeeded(frames), MostSeconds(mostSeconds) {}

	/** Once a frame, with the number of things that are still on their way. */
	Result Step(int pending, double seconds)
	{
		Waited += seconds;
		QuietFrames = pending > 0 ? 0 : QuietFrames + 1;
		return QuietFrames >= FramesNeeded ? Result::Quiet : Waited > MostSeconds ? Result::GaveUp : Result::Waiting;
	}
	double Seconds() const { return Waited; }

private:
	int FramesNeeded = 1, QuietFrames = 0;
	double MostSeconds = 0.0, Waited = 0.0;
};

/** The world's clock at each place: always the same, whatever the loading took. A place needs fewer seconds than lie between two. */
constexpr double TourMoment(int place) { return 60.0 + 20.0 * place; }

/** Where the guards of the speed test start: on this storey, a few seconds on foot from the player, not all in one spot. */
inline std::vector<Vec3> FightStarts(const CityLayout& city, const Vec3& player, Region where, int storey, int count)
{
	constexpr double Nearest = 600.0, Farthest = 3000.0;
	struct Place { Vec3 Position; double Way; };
	std::vector<Place> places;
	const int from = city.NearestNode(player);
	for (size_t i = 0; from >= 0 && i < city.Nodes.size(); ++i)
	{
		const NavNode& node = city.Nodes[i];
		const double straight = Length(node.Position - player);
		if (node.Where != where || node.Storey != storey || straight < Nearest || straight > Farthest)
		{
			continue;
		}
		double way = 0.0;
		const std::vector<int> path = city.FindPath(from, static_cast<int>(i));
		for (size_t k = 1; k < path.size(); ++k)
		{
			way += Length(city.Nodes[static_cast<size_t>(path[k])].Position - city.Nodes[static_cast<size_t>(path[k - 1])].Position);
		}
		if (path.size() > 1 && way <= Farthest)
		{
			places.push_back({node.Position, way});
		}
	}
	std::vector<Vec3> starts;
	while (!places.empty() && static_cast<int>(starts.size()) < count)
	{
		// The one furthest from all the others. The first is the nearest to the player.
		size_t best = 0;
		double bestGap = -1e30;
		for (size_t i = 0; i < places.size(); ++i)
		{
			double gap = starts.empty() ? -places[i].Way : 1e30;
			for (const Vec3& taken : starts)
			{
				gap = std::min(gap, Length(places[i].Position - taken));
			}
			if (gap > bestGap)
			{
				best = i;
				bestGap = gap;
			}
		}
		if (!starts.empty() && bestGap < 100.0)
		{
			break; // they would stand in each other
		}
		starts.push_back(places[best].Position);
		places.erase(places.begin() + static_cast<std::ptrdiff_t>(best));
	}
	return starts;
}

/** What the player does in the speed test, the same in every run: steps from side to side, leans, ducks, and fires in bursts. */
struct TourHands
{
	double Right = 0.0;    // -1 to 1
	double LeanDeg = 0.0;
	double AsideDeg = 0.0; // the aim beside a guard. The wall behind takes most of the bullets, and the guards stay on their feet
	bool Crouch = false, Aim = false, Fire = false;
};

inline TourHands HandsAt(double seconds)
{
	const auto during = [&](double every, double from, double to)
	{
		const double t = std::fmod(seconds, every);
		return t >= from && t < to;
	};
	TourHands hands;
	hands.Right = during(3.2, 0.0, 0.8) ? 1.0 : during(3.2, 1.6, 2.4) ? -1.0 : 0.0;
	hands.LeanDeg = during(3.2, 0.8, 1.6) ? 20.0 : during(3.2, 2.4, 3.2) ? -20.0 : 0.0;
	hands.AsideDeg = during(2.0, 0.0, 1.0) ? 5.0 : -5.0;
	hands.Crouch = during(9.0, 6.0, 7.5);
	hands.Aim = during(4.0, 1.5, 4.0);
	hands.Fire = during(1.4, 0.4, 1.0);
	return hands;
}

/** The commit in .git: its own number, or the branch whose file has it. Head is the text of .git/HEAD. */
inline std::string BranchOf(const std::string& head)
{
	const std::string text = Stripped(head);
	return text.rfind("ref: ", 0) == 0 ? Stripped(text.substr(5)) : std::string();
}

/** The same from .git/packed-refs, where git keeps the branches that nobody has changed for a while. */
inline std::string PackedCommit(const std::string& packed, const std::string& branch)
{
	std::istringstream lines(packed);
	for (std::string line; std::getline(lines, line);)
	{
		line = Stripped(line);
		const size_t gap = line.find(' ');
		if (gap != std::string::npos && line.substr(gap + 1) == branch)
		{
			return line.substr(0, gap);
		}
	}
	return {};
}
}
