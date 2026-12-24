// What the player hears through walls and floors, and whether the computed sounds are what they claim to be.
#include <complex>
#include <vector>

#include "Check.h"
#include "Hearing.h"
#include "Synth.h"

using namespace PeakCore;

static constexpr double Storey = 360.0;

/** Share of the energy between two tones. Goertzel in steps of 10 Hz is enough for that. */
static double Energy(const Synth::Clip& clip, double fromHz, double toHz, size_t start = 0, size_t length = 0)
{
	const size_t end = length ? std::min(start + length, clip.size()) : clip.size();
	double sum = 0.0;
	for (double hz = fromHz; hz < toHz; hz += 10.0)
	{
		const std::complex<double> turn = std::polar(1.0, -2.0 * Pi * hz / Synth::Rate);
		std::complex<double> at = 1.0, total = 0.0;
		for (size_t i = start; i < end; ++i)
		{
			total += at * static_cast<double>(clip[i]);
			at *= turn;
		}
		sum += std::norm(total);
	}
	return sum;
}

static double Loud(const Synth::Clip& clip, double from, double to)
{
	double sum = 0.0;
	const size_t a = static_cast<size_t>(from * Synth::Rate), b = std::min(static_cast<size_t>(to * Synth::Rate), clip.size());
	for (size_t i = a; i < b; ++i)
	{
		sum += static_cast<double>(clip[i]) * clip[i];
	}
	return std::sqrt(sum / static_cast<double>(std::max(b - a, size_t{1})));
}

/** Pitch of 40 ms, or 0 where there is no voice. */
static double Pitch(const Synth::Clip& clip, size_t start)
{
	constexpr size_t window = Synth::Rate / 25;
	std::vector<double> match(Synth::Rate / 90 + 1, 0.0);
	double best = 0.0;
	for (size_t lag = Synth::Rate / 400; lag < match.size(); ++lag)
	{
		double both = 0.0, one = 1.0, other = 1.0;
		for (size_t i = start; i < start + window - lag; ++i)
		{
			const double a = clip[i], b = clip[i + lag];
			both += a * b;
			one += a * a;
			other += b * b;
		}
		match[lag] = both / std::sqrt(one * other);
		best = std::max(best, match[lag]);
	}
	// The shortest lag that is nearly as good, or half the pitch would win.
	for (size_t lag = Synth::Rate / 400 + 1; best > 0.6 && lag + 1 < match.size(); ++lag)
	{
		if (match[lag] > 0.9 * best && match[lag] >= match[lag - 1] && match[lag] >= match[lag + 1])
		{
			return static_cast<double>(Synth::Rate) / static_cast<double>(lag);
		}
	}
	return 0.0;
}

static void TestClean(const Synth::Clip& clip)
{
	int peak = 0;
	double sum = 0.0;
	for (const int16_t v : clip)
	{
		peak = std::max(peak, std::abs(static_cast<int>(v)));
		sum += v;
	}
	EXPECT(peak > 5000 && peak < 32000);
	EXPECT(std::fabs(sum / static_cast<double>(clip.size())) < 20.0);
	EXPECT(std::abs(static_cast<int>(clip.front())) < 1500 && std::abs(static_cast<int>(clip.back())) < 30); // no click
}

static void TestMuffle()
{
	const Muffle view = MuffleThrough(0.0, false), wall = MuffleThrough(0.0, true), one = MuffleThrough(1.0, true), two = MuffleThrough(2.0, true);
	EXPECT(view.Volume == 1.0 && view.CutoffHz == Muffle::OpenHz);
	EXPECT(wall.Volume > 0.7 && wall.CutoffHz > 2500.0);
	EXPECT(one.Volume > 0.4 && one.Volume < 0.65 && one.CutoffHz > 1000.0 && one.CutoffHz < 2000.0);
	EXPECT(two.Volume > 0.2 && two.Volume < 0.45 && two.CutoffHz > 400.0 && two.CutoffHz < 900.0);
	EXPECT(!view.IsDull() && !wall.IsDull() && one.IsDull() && two.IsDull());

	// Somebody climbs three storeys: no moment may be quieter or duller than the one before.
	Muffle last = MuffleThrough(FloorsApart(0.0, -3.0 * Storey, Storey), true);
	for (double z = -3.0 * Storey; z <= 0.0; z += 10.0)
	{
		const Muffle now = MuffleThrough(FloorsApart(0.0, z, Storey), true);
		EXPECT(now.Volume >= last.Volume && now.CutoffHz >= last.CutoffHz);
		EXPECT(now.Volume - last.Volume < 0.03);
		last = now;
	}
	EXPECT_NEAR(FloorsApart(1000.0, 1000.0 + Storey, Storey), 1.0, 1e-9);
	EXPECT_NEAR(FloorsApart(1000.0, 1000.0 - 2.0 * Storey, Storey), 2.0, 1e-9);
	EXPECT(FloorsApart(1000.0, 1060.0, Storey) == 0.0); // crouching is not another floor

	EXPECT(MuffleThrough(2.0, true, 0.4).Volume > two.Volume);
	EXPECT(MuffleThrough(2.0, true, 1.0).Volume == 1.0);
	EXPECT(MuffleThrough(2.0, true, 1.0).CutoffHz == two.CutoffHz);
	EXPECT(MuffleThrough(30.0, true).CutoffHz >= 200.0 && MuffleThrough(30.0, true).Volume > 0.0);
}

static void TestTraceBudget()
{
	TraceBudget budget;
	int taken = 0;
	for (int frame = 0; frame < 60 * 60; ++frame)
	{
		for (int n = 0; n < 5; ++n)
		{
			taken += budget.Take(frame / 60.0) ? 1 : 0;
		}
	}
	EXPECT(taken > 590 && taken <= 606);
	TraceBudget shy;
	int spare = 0;
	while (shy.Take(0.0, 2.0))
	{
		++spare;
	}
	EXPECT(spare == 3 && shy.Take(0.0)); // the rest is for the urgent ones
}

static void TestVoices()
{
	std::vector<VoiceUse> voices(20);
	const auto start = [&](SoundKind kind, double now, double length)
	{
		const int n = PickVoice(voices.data(), static_cast<int>(voices.size()), now, kind);
		if (n >= 0)
		{
			voices[static_cast<size_t>(n)] = {now + length, kind};
		}
		return n;
	};
	const auto playing = [&](SoundKind kind, double now)
	{
		int count = 0;
		for (const VoiceUse& v : voices)
		{
			count += v.Kind == kind && v.EndsAt > now ? 1 : 0;
		}
		return count;
	};
	const int ringing = start(SoundKind::Ringing, 0.0, 8.0);
	EXPECT(ringing >= 0);
	EXPECT(start(SoundKind::Voice, 0.0, 1.5) >= 0);
	// A firefight with a squad running: the ringing and the shout stay.
	for (int n = 0; n < 100; ++n)
	{
		EXPECT(start(SoundKind::Shot, n * 0.01, 2.2) >= 0);
		start(SoundKind::Step, n * 0.01 + 0.005, 0.6);
	}
	EXPECT(playing(SoundKind::Ringing, 1.0) == 1 && playing(SoundKind::Voice, 1.0) == 1);
	EXPECT(playing(SoundKind::Shot, 1.0) == 9 && playing(SoundKind::Step, 1.0) == 9);
	EXPECT(start(SoundKind::Voice, 1.0, 1.5) >= 0); // takes a step's voice
	EXPECT(playing(SoundKind::Shot, 1.0) == 9 && playing(SoundKind::Step, 1.0) == 8);

	// Everything taken by what matters more: the step stays silent.
	voices.assign(20, {10.0, SoundKind::Voice});
	EXPECT(start(SoundKind::Step, 1.0, 0.5) == -1);
	voices[7].EndsAt = 0.5;
	EXPECT(start(SoundKind::Step, 1.0, 0.5) == 7);
}

static void TestSteps()
{
	for (uint64_t seed = 1; seed <= 4; ++seed)
	{
		const Synth::Clip walk = Synth::Step(seed), run = Synth::Step(seed, true);
		TestClean(walk);
		TestClean(run);
		EXPECT(Loud(run, 0.0, 0.1) > 1.4 * Loud(walk, 0.0, 0.1));
		// Heavier: more of it is low.
		EXPECT(Energy(run, 40, 150) / Energy(run, 40, 6000) > Energy(walk, 40, 150) / Energy(walk, 40, 6000));
		// The stairwell answers, but the next step still stands out from it.
		const double tail = Loud(run, 0.2, 0.3) / Loud(run, 0.0, 0.05);
		EXPECT(tail > 0.01 && tail < 0.25);
		// Small speakers must have something to play.
		EXPECT(Energy(run, 150, 1000) > 0.15 * Energy(run, 40, 6000));
	}
}

static void TestDistantShot()
{
	for (const double joules : {500.0, 1800.0, 3500.0})
	{
		const Synth::Clip crack = Synth::Shot(joules, 1), thump = Synth::DistantShot(joules, 1);
		TestClean(thump);
		EXPECT(Energy(thump, 1000, 8000) < 0.02 * Energy(thump, 30, 8000));
		EXPECT(Energy(crack, 1000, 8000) > 0.1 * Energy(crack, 30, 8000));
		EXPECT(Loud(thump, 1.0, 1.3) > 0.02 * Loud(thump, 0.0, 0.1)); // it rumbles on
		EXPECT(Loud(thump, 0.0, 0.1) > 3.0 * Loud(thump, 1.0, 1.3)); // but the thump comes first
	}
}

static void TestShout()
{
	for (uint64_t seed = 1; seed <= 6; ++seed)
	{
		const Synth::Clip shout = Synth::Shout(seed);
		TestClean(shout);
		EXPECT(shout.size() > Synth::Rate * 4 / 5 && shout.size() < Synth::Rate * 5 / 2);

		std::vector<double> pitches;
		for (size_t at = 0; at + 1000 < shout.size(); at += 480)
		{
			if (Loud(shout, static_cast<double>(at) / Synth::Rate, static_cast<double>(at) / Synth::Rate + 0.04) > 2500.0)
			{
				const double pitch = Pitch(shout, at);
				if (pitch > 0.0)
				{
					pitches.push_back(pitch);
				}
			}
		}
		std::sort(pitches.begin(), pitches.end());
		EXPECT(pitches.size() >= 8);
		if (pitches.size() >= 8)
		{
			const double low = pitches[pitches.size() / 10], middle = pitches[pitches.size() / 2], high = pitches[pitches.size() * 9 / 10];
			EXPECT(middle > 150.0 && middle < 300.0); // a man, and he shouts
			EXPECT(high / low > 1.06); // a buzzer keeps its tone
		}

		// The mouth: most of it around the first formant, something at the second, little above.
		const double all = Energy(shout, 80, 8000);
		EXPECT(Energy(shout, 400, 1000) > 0.5 * all);
		EXPECT(Energy(shout, 1000, 2300) > 0.02 * all && Energy(shout, 1000, 2300) < 0.4 * all);
		EXPECT(Energy(shout, 4000, 8000) < 0.005 * all);

		// Syllables: the loudness goes up at least twice.
		std::vector<double> loud;
		for (double t = 0.0; t + 0.04 < static_cast<double>(shout.size()) / Synth::Rate; t += 0.02)
		{
			loud.push_back(Loud(shout, t, t + 0.04));
		}
		const double top = *std::max_element(loud.begin(), loud.end());
		int syllables = 0;
		double least = 0.0, most = 0.0;
		bool rising = true;
		for (const double v : loud)
		{
			if (rising)
			{
				most = std::max(most, v);
				if (most > 0.15 * top && v < 0.6 * most)
				{
					++syllables;
					rising = false;
					least = v;
				}
			}
			else
			{
				least = std::min(least, v);
				if (v > 1.6 * least && v > 0.15 * top)
				{
					rising = true;
					most = v;
				}
			}
		}
		std::printf("  shout %d: %d syllables, %.0f Hz\n", static_cast<int>(seed), syllables, pitches.empty() ? 0.0 : pitches[pitches.size() / 2]);
		EXPECT(syllables >= 2 && syllables <= 6);
	}
}

int main()
{
	TestMuffle();
	TestTraceBudget();
	TestVoices();
	TestSteps();
	TestDistantShot();
	TestShout();
	return Report();
}
