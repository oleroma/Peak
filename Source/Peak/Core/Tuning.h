// Values that can be changed while the game runs, in the floating window (F2, or L1 and Share on a pad). One line makes one:
//
//   inline Tuned HandReach{"Corners", "Hand reach", 32.0, 10.0, 60.0, 1.0, "cm", "How far beside the eye the arms hold a gun."};
//   inline TunedSwitch Line{"Corners", "Helper line", true, "Shows where the hidden barrel points."};
//   inline TunedChoice Start{"Corners", "Shoot round corners", 0, {"Hold the button", "By itself at a corner"}, "What starts it."};
//
// It is then used like the number, the bool or the index it stands for, and is in the window, in the saved file and in the copied
// text without anything else to do. Inside a class it is `static inline`. Reading one costs what reading a double costs.
// Section and name together are the key in saved and copied text: they have to be unique, and a new name forgets saved values.
// Two things a constexpr could do and these cannot: size an array, and be one side of std::max or FMath::Max without Jog.Now().
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace PeakCore
{
/** One line of the window. Use Tuned, TunedSwitch or TunedChoice; TunedLink is for a value that lives somewhere else. */
class Tunable
{
public:
	const char* const Section;
	const char* const Name;
	const char* const Note;
	const char* const Unit;
	const double Default, Lowest, Highest, Step;
	/** Empty for a number that slides. */
	const std::vector<const char*> Choices;

	Tunable(const Tunable&) = delete;
	Tunable& operator=(const Tunable&) = delete;

	virtual double Get() const = 0;
	/** False for what is written to another file already. */
	virtual bool Saved() const { return true; }

	/** Takes the nearest value that is allowed. */
	void Set(double value)
	{
		if (std::isfinite(value))
		{
			Put(std::clamp(Slides() ? value : std::round(value), Lowest, Highest));
		}
	}
	void Reset() { Put(Default); }
	bool Slides() const { return Choices.empty(); }
	bool Changed() const { return std::fabs(Get() - Default) > Step * 1e-3; }
	double Along() const { return Highest > Lowest ? std::clamp((Get() - Lowest) / (Highest - Lowest), 0.0, 1.0) : 0.0; }
	/** To a place on the bar, 0 to 1. The default can always be found again, also where it lies between two steps. */
	void SlideTo(double share)
	{
		const double raw = Lowest + std::clamp(share, 0.0, 1.0) * (Highest - Lowest);
		const double snapped = std::round(raw / Step) * Step;
		Set(std::fabs(raw - Default) < std::fabs(raw - snapped) ? Default : snapped);
	}
	/** One step up (1) or down (-1), or several. Choices go round. */
	void Move(int steps)
	{
		if (!Slides())
		{
			const int count = static_cast<int>(Choices.size());
			Set(((static_cast<int>(std::round(Get())) + steps) % count + count) % count);
			return;
		}
		// The next multiple of the step, except that nothing jumps over the default.
		const double from = Get(), towards = steps > 0 ? 1.0 : -1.0;
		double to = (towards > 0.0 ? std::floor(from / Step + 1e-6) : std::ceil(from / Step - 1e-6)) * Step + steps * Step;
		if ((Default - from) * towards > Step * 1e-3 && (to - Default) * towards > 0.0)
		{
			to = Default;
		}
		Set(to);
	}

	/** The value as it is shown and copied. */
	std::string Text() const { return TextOf(Get()); }
	std::string TextOf(double value) const
	{
		if (!Slides())
		{
			return Choices[static_cast<size_t>(std::clamp(static_cast<int>(std::round(value)), 0, static_cast<int>(Choices.size()) - 1))];
		}
		// As many decimals as the step and the default need.
		int decimals = 0;
		for (double scale = 1.0; decimals < 5 && (Rough(Step * scale) || Rough(Default * scale)); scale *= 10.0)
		{
			++decimals;
		}
		char words[64];
		std::snprintf(words, sizeof(words), "%.*f", decimals, value == 0.0 ? 0.0 : value);
		return words;
	}
	/** Reads what TextOf wrote. False when it means nothing here. */
	bool Read(const std::string& words)
	{
		if (!Slides())
		{
			for (size_t at = 0; at < Choices.size(); ++at)
			{
				if (words == Choices[at])
				{
					Set(static_cast<double>(at));
					return true;
				}
			}
			return false;
		}
		char* end = nullptr;
		const double value = std::strtod(words.c_str(), &end);
		if (end == words.c_str() || !std::isfinite(value))
		{
			return false;
		}
		Set(value);
		return true;
	}

	/** Everything there is, in the order it was made. */
	template <typename Visit>
	static void Each(Visit visit)
	{
		for (Tunable* at = First; at; at = at->Next)
		{
			visit(*at);
		}
	}

protected:
	Tunable(const char* section, const char* name, double value, double lowest, double highest, double step, const char* unit, const char* note,
		std::vector<const char*> choices = {})
		: Section(section), Name(name), Note(note), Unit(unit), Default(value), Lowest(lowest), Highest(highest), Step(step), Choices(std::move(choices))
	{
		Tunable** last = &First;
		while (*last)
		{
			last = &(*last)->Next;
		}
		*last = this;
	}
	~Tunable()
	{
		for (Tunable** at = &First; *at; at = &(*at)->Next)
		{
			if (*at == this)
			{
				*at = Next;
				break;
			}
		}
	}
	virtual void Put(double value) = 0;

private:
	static bool Rough(double value) { return std::fabs(value - std::round(value)) > 1e-6; }

	static inline Tunable* First = nullptr; // set before any code runs, so the order of the files does not matter
	Tunable* Next = nullptr;
};

/** A number. */
class Tuned final : public Tunable
{
public:
	Tuned(const char* section, const char* name, double value, double lowest, double highest, double step, const char* unit = "", const char* note = "")
		: Tunable(section, name, value, lowest, highest, step, unit, note), Value(value) {}
	operator double() const { return Value; }
	double Now() const { return Value; }
	double Get() const override { return Value; }

private:
	void Put(double value) override { Value = value; }
	double Value;
};

class TunedSwitch final : public Tunable
{
public:
	TunedSwitch(const char* section, const char* name, bool on, const char* note = "")
		: Tunable(section, name, on ? 1.0 : 0.0, 0.0, 1.0, 1.0, "", note, {"Off", "On"}), On(on) {}
	operator bool() const { return On; }
	double Get() const override { return On ? 1.0 : 0.0; }

private:
	void Put(double value) override { On = value > 0.5; }
	bool On;
};

/** One of a few, by its place in the list. */
class TunedChoice final : public Tunable
{
public:
	TunedChoice(const char* section, const char* name, int chosen, std::vector<const char*> choices, const char* note = "")
		: Tunable(section, name, chosen, 0.0, static_cast<double>(choices.size()) - 1.0, 1.0, "", note, choices), Index(chosen) {}
	operator int() const { return Index; }
	double Get() const override { return Index; }

private:
	void Put(double value) override { Index = static_cast<int>(value); }
	int Index;
};

/** A value that lives and is saved somewhere else, such as a setting of the menu. It is in the window for as long as this exists. */
class TunedLink final : public Tunable
{
public:
	using Reader = std::function<double()>;
	using Writer = std::function<void(double)>;

	TunedLink(const char* section, const char* name, double value, double lowest, double highest, double step, const char* unit, const char* note,
		Reader read, Writer write, std::vector<const char*> choices = {}, bool saved = false)
		: Tunable(section, name, value, lowest, highest, step, unit, note, std::move(choices)), From(std::move(read)), To(std::move(write)), Keep(saved) {}
	double Get() const override { return From(); }
	bool Saved() const override { return Keep; }

private:
	void Put(double value) override { To(value); }
	Reader From;
	Writer To;
	bool Keep;
};

// ---------------------------------------------------------------- all of them together

namespace Tuning
{
/** The order of the sections in the window. Others follow in the order they turn up. */
inline const std::vector<const char*>& SectionOrder()
{
	static const std::vector<const char*> order{"Corners", "Lean", "Gyro", "Mouse and stick", "Movement", "Recoil", "Aiming", "Hands", "Enemies", "Damage", "Graphics", "Sound", "Cheats", "Views"};
	return order;
}

/** Sorted by section, inside one in the order of the code. */
inline std::vector<Tunable*> Sorted()
{
	std::vector<Tunable*> all;
	std::vector<std::string> order(SectionOrder().begin(), SectionOrder().end());
	const auto place = [&order](const Tunable* one) { return std::find(order.begin(), order.end(), one->Section) - order.begin(); };
	Tunable::Each([&](Tunable& one)
	{
		all.push_back(&one);
		if (place(&one) == static_cast<std::ptrdiff_t>(order.size()))
		{
			order.emplace_back(one.Section);
		}
	});
	std::stable_sort(all.begin(), all.end(), [&](const Tunable* a, const Tunable* b) { return place(a) < place(b); });
	return all;
}

inline Tunable* Find(const std::string& section, const std::string& name)
{
	Tunable* found = nullptr;
	Tunable::Each([&](Tunable& one) { found = !found && section == one.Section && name == one.Name ? &one : found; });
	return found;
}

inline int CountChanged()
{
	int count = 0;
	Tunable::Each([&](const Tunable& one) { count += one.Changed() ? 1 : 0; });
	return count;
}

inline void ResetAll()
{
	Tunable::Each([](Tunable& one) { if (one.Changed()) { one.Reset(); } });
}

inline std::string LineOf(const Tunable& one)
{
	const std::string unit = *one.Unit ? std::string(" ") + one.Unit : std::string();
	return std::string(one.Section) + " / " + one.Name + " = " + one.Text() + unit + " (default " + one.TextOf(one.Default) + ")\n";
}

/** For a message or a file. All of them, or only what is not as it came. */
inline std::string Write(bool all, bool onlySaved = false)
{
	std::string lines;
	int written = 0;
	for (const Tunable* one : Sorted())
	{
		if ((all || one->Changed()) && (!onlySaved || one->Saved()))
		{
			lines += LineOf(*one);
			++written;
		}
	}
	return "Off Kilter tuning, " + std::to_string(written) + (all ? " values, " + std::to_string(CountChanged()) + " changed\n" : written == 1 ? " value changed\n" : " values changed\n") + lines;
}

struct ReadResult
{
	int Taken = 0;
	int Unknown = 0; // lines that look like a value of a name nobody has, or that say nothing it could be
};

/** Takes the values of a text that Write made, also after a messenger went over it. What is not in it stays as it is. */
inline ReadResult Read(const std::string& text)
{
	const auto trimmed = [](const std::string& words)
	{
		const size_t first = words.find_first_not_of(" \t\r*>-"), last = words.find_last_not_of(" \t\r*");
		return first == std::string::npos || last < first ? std::string() : words.substr(first, last - first + 1);
	};
	ReadResult result;
	for (size_t from = 0; from < text.size();)
	{
		const size_t end = std::min(text.find('\n', from), text.size());
		const std::string line = text.substr(from, end - from);
		from = end + 1;
		const size_t slash = line.find(" / "), equals = line.find(" = ");
		if (slash == std::string::npos || equals == std::string::npos || slash > equals)
		{
			continue;
		}
		std::string value = line.substr(equals + 3);
		value = value.substr(0, value.find("(default"));
		const size_t first = value.find_first_not_of(" \t"), last = value.find_last_not_of(" \t\r*");
		value = first == std::string::npos || last < first ? std::string() : value.substr(first, last - first + 1); // a minus stays
		Tunable* one = Find(trimmed(line.substr(0, slash)), trimmed(line.substr(slash + 3, equals - slash - 3)));
		(one && one->Read(value) ? result.Taken : result.Unknown) += 1;
	}
	return result;
}
}
}
