// What the player hears through walls and floors, and whether the computed sounds are what they claim to be.
#include <chrono>
#include <complex>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "Check.h"
#include "CityLayout.h"
#include "Hearing.h"
#include "SoundPaths.h"
#include "SoundPlaces.h"
#include "OtherFight.h"
#include "SoundBank.h"
#include "Synth.h"
#include "WavFile.h"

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

/** Two rooms side by side with one door at the far end, and the same two one storey up, joined by a stair behind the door. */
static void TestPaths()
{
	struct Spot { Vec3 Position; std::vector<int> Links; };
	std::vector<Spot> spots;
	const auto add = [&](double x, double y, double z, int from)
	{
		const int n = static_cast<int>(spots.size());
		spots.push_back({{x, y, z}, {}});
		if (from >= 0)
		{
			spots[static_cast<size_t>(n)].Links.push_back(from);
			spots[static_cast<size_t>(from)].Links.push_back(n);
		}
		return n;
	};
	// The ear's room lies along x at y = 0, the guard's at y = 400. The door is at x = 1200.
	int last = -1;
	for (double x = 0.0; x <= 1200.0; x += 200.0) last = add(x, 0.0, 0.0, last);
	const int door = last;
	last = add(1200.0, 400.0, 0.0, last);
	const int beyond = last;
	for (double x = 1000.0; x >= 0.0; x -= 200.0) last = add(x, 400.0, 0.0, last);
	last = add(1600.0, 400.0, 180.0, beyond);
	last = add(1200.0, 400.0, Storey, last);
	for (double x = 1000.0; x >= 0.0; x -= 200.0) last = add(x, 400.0, Storey, last);
	SoundPaths<Spot> paths(spots);
	const Vec3 ear{0, 0, 160}, feet{0, 0, 0}, guard{0, 400, 0}, above{0, 400, Storey}, head{0, 0, 160};
	paths.Listen(feet);
	int asked = 0;
	const auto sees = [&](const Vec3& p) { ++asked; return p.y < 100.0 ? 1 : -1; };
	const SoundWay way = paths.From(guard, sees);
	EXPECT(way.Known && std::fabs(way.Length - 2800.0) < 1.0);
	EXPECT(std::fabs(way.Bends - 2.0) < 0.05);
	EXPECT(way.Opening.x > 1100.0 && way.Opening.y <= 200.0); // at the door, not at the wall
	EXPECT(asked <= 5);
	paths.From(guard, sees);
	EXPECT(asked <= 5); // remembered
	EXPECT(door > 0);

	// Behind the wall he comes from the door, though he stands right there. Upstairs it is the boot on the ceiling.
	const HeardFrom same = HearBehind(ear, guard + head, MuffleThrough(0.0, true), way, 0.0, 9000.0);
	const SoundWay up = paths.From(above, sees);
	const HeardFrom over = HearBehind(ear, above + head, MuffleThrough(1.0, true), up, 0.0, 9000.0);
	EXPECT(up.Known && up.Length > way.Length + 700.0 && up.Bends > way.Bends);
	std::printf("  next room: %s, %.2f, %.0f Hz; one floor up: %s, %.2f, %.0f Hz\n", same.Around ? "door" : "wall", same.Left.Volume, same.Left.CutoffHz,
		over.Around ? "stairs" : "ceiling", over.Left.Volume, over.Left.CutoffHz);
	EXPECT(same.Around && same.At.x > 1000.0 && same.Left.CutoffHz > 4000.0);
	EXPECT(!over.Around && over.At.z > 400.0 && over.Left.IsDull());

	// Three metres off behind a corner, nearest to the same spot as the ear: from where he is, not from that spot.
	SoundPaths<Spot> corner(spots);
	const Vec3 stand{40, 30, 0};
	corner.Listen(stand);
	for (const Vec3 off : {Vec3{300, 0, 0}, Vec3{-300, 0, 0}, Vec3{0, -300, 0}})
	{
		const SoundWay shared = corner.From(stand + off * 0.3, [](const Vec3&) { return 1; });
		const HeardFrom shot = HearBehind(stand + head, stand + off * 0.3 + head, MuffleThrough(0.0, true, 0.4), shared, 0.4, 40000.0);
		EXPECT(shared.Known && Dot(Normalized(shot.At - stand - head, {}), Normalized(off, {})) > 0.95);
	}
	// In the doorway itself a sound beyond it comes from ahead, wherever the middle of the door is.
	for (const double aside : {-30.0, 0.0, 30.0})
	{
		const HeardFrom shot = HearBehind({0, 0, 160}, {500, 0, 160}, MuffleThrough(0.0, true, 0.4), {true, 520.0, 0.2, {-10, aside, 150}}, 0.4, 40000.0);
		EXPECT(shot.Around && shot.At.x > 400.0 && std::fabs(shot.At.y) < 100.0);
	}

	// He walks up to the door: louder and clearer with every step, and from the door as soon as that is the better way.
	double before = 0.0;
	for (double x = 0.0; x <= 1200.0; x += 200.0)
	{
		const Vec3 at{x, 400, 0};
		const SoundWay nearer = paths.From(at, sees);
		const HeardFrom heard = HearBehind({900, 0, 160}, at + head, MuffleThrough(0.0, true), {true, nearer.Length - 900.0, nearer.Bends, nearer.Opening}, 0.0, 9000.0);
		const double loud = Arrives(heard.Left, Length(heard.At - Vec3{900, 0, 160}), 9000.0);
		EXPECT(loud >= before && heard.Around);
		before = loud;
	}

	// In the real towers: every guard on the player's floor is found, and quickly.
	const CityLayout city;
	SoundPaths<NavNode> real(city.Nodes);
	Random rng(5);
	int found = 0, floors = 0, looks = 0;
	const auto start = std::chrono::steady_clock::now();
	for (int n = 0; n < 400; ++n)
	{
		const NavNode& here = city.Nodes[static_cast<size_t>(rng.Index(static_cast<int>(city.Nodes.size())))];
		real.Listen(here.Position);
		for (const NavNode& there : city.Nodes)
		{
			if (there.Where == here.Where && there.Storey == here.Storey && Length(there.Position - here.Position) < 1500.0)
			{
				++floors;
				const SoundWay found1 = real.From(there.Position, [&](const Vec3& p) { ++looks; return Length(p - here.Position) < 500.0 ? 1 : -1; });
				found += found1.Known ? 1 : 0;
				EXPECT(!found1.Known || found1.Length + 1.0 >= Length(there.Position - here.Position));
			}
		}
	}
	const double micros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / floors;
	std::printf("  %d of %d ways found, %.2f us and %.1f looks each\n", found, floors, micros, static_cast<double>(looks) / floors);
	EXPECT(found > floors * 95 / 100);
	EXPECT(micros < 20.0);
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
		EXPECT(shout.size() > Synth::Rate / 4 && shout.size() <= Synth::Rate * 7 / 10);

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

/** Milliseconds until the loudness of 10 ms has fallen by that many dB for good. */
static double FallsIn(const Synth::Clip& clip, double db)
{
	double top = 0.0, last = 0.0, at = 0.0;
	for (double t = 0.0; t + 0.01 < static_cast<double>(clip.size()) / Synth::Rate; t += 0.005)
	{
		const double loud = Loud(clip, t, t + 0.01);
		if (loud > top)
		{
			top = loud;
			at = t;
		}
		if (loud > top * std::pow(10.0, -db / 20.0))
		{
			last = t;
		}
	}
	return (last - at) * 1000.0;
}

static double Share(const Synth::Clip& clip, double fromHz, double toHz) { return Energy(clip, fromHz, toHz) / Energy(clip, 30, 11000); }

/** One clear fault where the recordings are missing, in place of a list of odd ones. */
static bool HasRecordings()
{
	static const bool here = []
	{
		const std::string credits = PEAK_CREDITS;
		std::ifstream file(credits.substr(0, credits.rfind("/Assets/")) + "/Content/Sounds/M4A1_1.wav", std::ios::binary);
		char head[4] = {};
		file.read(head, 4);
		const bool isWave = std::string(head, 4) == "RIFF";
		if (!isWave)
		{
			std::printf("  run git lfs pull: Content/Sounds holds only pointers to the recordings\n");
		}
		EXPECT(isWave);
		return isWave;
	}();
	return here;
}

/** The recorded steps and voices are all there, as loud as the invaders' hearing goes by, and nobody makes a speech. */
static void TestRecorded(const SoundBank& bank, int count)
{
	if (!HasRecordings())
	{
		return;
	}
	EXPECT(count == 269);
	// The softest and the loudest take in dB: a man must not seem to jump nearer and further with every step or call.
	const auto span = [](const std::vector<Synth::Clip>& takes)
	{
		std::pair<double, double> out{1e9, -1e9};
		for (const Synth::Clip& take : takes)
		{
			const double loud = 20.0 * std::log10(Synth::Loudness(take));
			out = {std::min(out.first, loud), std::max(out.second, loud)};
		}
		return out;
	};
	for (int gait = 0; gait < SoundBank::Gaits; ++gait)
	{
		const double carpet = span(bank.Steps[static_cast<int>(StepGround::Carpet)][gait]).second, concrete = span(bank.Steps[static_cast<int>(StepGround::Concrete)][gait]).first;
		EXPECT(concrete - carpet > 4.0 && concrete - carpet < 6.0);
	}
	for (int ground = 0; ground < SoundBank::Grounds; ++ground)
	{
		const auto& gaits = bank.Steps[ground];
		for (int gait = 1; gait < SoundBank::Gaits; ++gait)
		{
			EXPECT(span(gaits[gait]).first > span(gaits[gait - 1]).second);
		}
		for (const SoundBank::Clips& gait : gaits)
		{
			EXPECT(gait.size() == 5);
			EXPECT(span(gait).second - span(gait).first < 1.5);
			for (const Synth::Clip& step : gait)
			{
				EXPECT(step.size() < Synth::Rate * 8 / 10); // the next foot is already on its way
			}
		}
	}
	for (const auto& man : bank.Voices)
	{
		for (int bark = 0; bark < SoundBank::Barks; ++bark)
		{
			EXPECT(man[bark].size() == 2 || (man[bark].size() == 3 && static_cast<Bark>(bark) == Bark::Hurt)); // two men have a real cry more
			EXPECT(std::fabs(20.0 * std::log10(Synth::Loudness(man[bark][0]) / Synth::Loudness(bank.Voices[0][bark][1]))) < 1.5);
			EXPECT(span(man[bark]).second - span(man[bark]).first < 1.5);
			for (const Synth::Clip& call : man[bark])
			{
				EXPECT(call.size() > Synth::Rate / 4 && call.size() < Synth::Rate * 38 / 10);
				// In the middle of a fight nobody makes a speech.
				EXPECT(static_cast<Bark>(bark) == Bark::Doubt || static_cast<Bark>(bark) == Bark::Dying || static_cast<Bark>(bark) == Bark::Hurt || call.size() <= Synth::Rate * 16 / 10);
			}
		}
	}
	EXPECT(bank.Creaks.size() == 6 && bank.Slips.size() == 4 && bank.Snaps.size() == 4 && !bank.LiftPulls.empty() && !bank.LiftStops.empty());
}

static void TestBank()
{
	SoundBank bank;
	const auto start = std::chrono::steady_clock::now();
	const int recordings = bank.Load([](const std::string& name)
	{
		const std::string credits = PEAK_CREDITS;
		std::ifstream file(credits.substr(0, credits.rfind("/Assets/")) + "/Content/Sounds/" + name + ".wav", std::ios::binary);
		const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		return ReadWav(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), Synth::Rate);
	});
	const std::vector<std::function<void()>> jobs = bank.Plan();
	for (const std::function<void()>& job : jobs)
	{
		job();
	}
	const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
	size_t samples = 0;
	const auto check = [&samples](const Synth::Clip& clip)
	{
		samples += clip.size();
		int peak = 0;
		double sum = 0.0;
		for (const int16_t v : clip)
		{
			peak = std::max(peak, std::abs(static_cast<int>(v)));
			sum += v;
		}
		EXPECT(clip.size() > 3000 && peak > 2000 && peak <= 32000); // creeping on a carpet is the softest
		EXPECT(std::fabs(sum / static_cast<double>(clip.size())) < 40.0);
	};
	const auto single = [&check](const SoundBank::Clips& clips)
	{
		for (const Synth::Clip& clip : clips)
		{
			check(clip);
			EXPECT(std::abs(static_cast<int>(clip.front())) < 1500 && std::abs(static_cast<int>(clip.back())) < 60); // no click
		}
		EXPECT(clips.size() < 2 || clips[0] != clips[1]);
	};
	for (int n = 0; n < SoundBank::Guns; ++n)
	{
		single(bank.Shots[n]);
		single(bank.DistantShots[n]);
		single(bank.FarShots[n]);
		single(bank.GunDrops[n]);
		single(bank.GunTouches[n]);
		single(bank.Handling[n]);
		single(bank.Cases[n]);
	}

	for (const auto& ground : bank.Steps)
	{
		for (const SoundBank::Clips& gait : ground)
		{
			single(gait);
		}
	}
	for (const SoundBank::Clips& hits : bank.Hits)
	{
		single(hits);
	}
	for (const SoundBank::Clips* clips : {&bank.Cracks, &bank.Whizzes, &bank.Ricochets, &bank.Groans, &bank.BodyFalls, &bank.Bandages, &bank.Fights, &bank.Helicopters, &bank.Blasts, &bank.Creaks, &bank.Debris, &bank.Sirens, &bank.Alarms})
	{
		single(*clips);
	}
	for (const auto& man : bank.Voices)
	{
		for (const SoundBank::Clips& voices : man)
		{
			single(voices);
		}
	}
	for (const SoundBank::Clips* clips : {&bank.Slips, &bank.Snaps, &bank.LiftPulls, &bank.LiftStops, &bank.GuardVolleys, &bank.InvaderVolleys})
	{
		single(*clips);
	}
	for (const auto& way : bank.Breaths)
	{
		for (const SoundBank::Clips& breaths : way)
		{
			single(breaths);
		}
	}
	for (const Synth::Clip* clip : {&bank.Thud, &bank.Ringing, &bank.Music, &bank.Heart})
	{
		check(*clip);
	}
	// A loop goes on where it began: its seam is no bigger a step than those inside it.
	for (const Synth::Clip* clip : {&bank.Fire, &bank.Hum, &bank.Tinnitus})
	{
		check(*clip);
		int largest = 0;
		for (size_t i = 1; i < clip->size(); ++i)
		{
			largest = std::max(largest, std::abs((*clip)[i] - (*clip)[i - 1]));
		}
		EXPECT(std::abs(clip->front() - clip->back()) <= largest);
	}
	for (const std::vector<int16_t>* pair : {&bank.WindPair, &bank.CityPair})
	{
		samples += pair->size();
		int64_t both = 0, left = 0, right = 0;
		int largest = 0;
		for (size_t i = 2; i + 1 < pair->size(); i += 2)
		{
			const int l = (*pair)[i], r = (*pair)[i + 1];
			both += l * r;
			left += l * l;
			right += r * r;
			largest = std::max(largest, std::abs(l - (*pair)[i - 2]));
		}
		EXPECT(pair->size() > Synth::Rate * 8 && pair->size() % 2 == 0);
		EXPECT(std::abs((*pair)[0] - (*pair)[pair->size() - 2]) <= 2 * largest);
		// Around the head and not in the middle of it.
		EXPECT(std::fabs(static_cast<double>(both)) < 0.4 * std::sqrt(static_cast<double>(left) * static_cast<double>(right)));
	}
	const double megabytes = static_cast<double>(samples * sizeof(int16_t)) / 1048576.0;
	std::printf("  %zu sounds, %.1f MB, %.2f s on one core\n", jobs.size(), megabytes, seconds);
	EXPECT(megabytes < 64.0);
	TestRecorded(bank, recordings);
	EXPECT(seconds < 5.0); // side by side on a player's machine it is a fraction of that
}

/** The echo is what folding means, stereo, and as loud as the room was. */
static void TestEcho()
{
	Random rng(3);
	Synth::Clip dry(700);
	for (int16_t& v : dry)
	{
		v = static_cast<int16_t>(rng.Range(-20000, 20000));
	}
	RoomAnswer room;
	for (int n = 0; n < 900; ++n)
	{
		room.Left.push_back(static_cast<float>(rng.Range(-0.1, 0.1)));
		room.Right.push_back(static_cast<float>(rng.Range(-0.05, 0.05)));
	}
	const StereoClip got = Echo::Fold(dry, room);
	EXPECT(got.Samples.size() % 2 == 0 && got.Samples.size() / 2 <= dry.size() + room.Left.size());
	double worst = 0.0;
	for (size_t n = 0; n + 1100 < got.Samples.size() / 2; ++n) // the last fiftieth of a second is faded
	{
		for (size_t ear = 0; ear < 2; ++ear)
		{
			const std::vector<float>& answer = ear == 0 ? room.Left : room.Right;
			double sum = 0.0;
			for (size_t k = 0; k <= n && k < answer.size(); ++k)
			{
				sum += n - k < dry.size() ? static_cast<double>(answer[k]) * dry[n - k] : 0.0;
			}
			worst = std::max(worst, std::fabs(sum - got.Gain * got.Samples[2 * n + ear]));
		}
	}
	EXPECT(worst < 8.0);
	const std::vector<int16_t> aside = Echo::Pan({10000, -10000}, 1.0), ahead = Echo::Pan({10000, -10000}, 0.0);
	EXPECT(aside.size() == 4 && std::abs(aside[0]) < 2 && std::abs(aside[1] - 10000) < 2 && ahead[0] == ahead[1] && std::abs(ahead[3] + 7071) < 2);
	EXPECT(Echo::Fold({}, room).Samples.empty() && Echo::Fold(dry, {}).Samples.empty() && Echo::Fold(Synth::Clip(500, 0), room).Samples.empty());

	// Rooms fall silent as fast as they should, each ear hears its own, and a shaft answers for longer than the stairs beside it.
	const auto falls = [](const std::vector<float>& ear)
	{
		double all = 0.0, left = 0.0;
		for (const float v : ear)
		{
			all += static_cast<double>(v) * v;
		}
		left = all;
		double first = 0.0;
		for (size_t n = 0; n < ear.size(); ++n)
		{
			left -= static_cast<double>(ear[n]) * ear[n];
			const double db = 10.0 * std::log10(std::max(left, 1e-12) / all);
			first = db > -5.0 ? static_cast<double>(n) : first;
			if (db < -25.0)
			{
				return 3.0 * (static_cast<double>(n) - first) / Synth::Rate; // from 20 dB on to 60
			}
		}
		return 0.0;
	};
	struct Fall { RoomKind Room; double Least, Most; };
	for (const Fall& wanted : {Fall{RoomKind::Closet, 0.2, 0.4}, Fall{RoomKind::Room, 0.4, 0.6}, Fall{RoomKind::Corridor, 0.8, 1.2}, Fall{RoomKind::Hall, 1.0, 1.5}, Fall{RoomKind::Stairwell, 2.0, 3.0}})
	{
		const RoomAnswer answer = RoomAnswer::Of(wanted.Room);
		const double left = falls(answer.Left), right = falls(answer.Right);
		std::printf("  room %d: silent after %.2f and %.2f s\n", static_cast<int>(wanted.Room), left, right);
		EXPECT(left > wanted.Least && left < wanted.Most && right > wanted.Least && right < wanted.Most);
		double both = 0.0, l = 0.0, r = 0.0;
		for (size_t n = 0; n < answer.Left.size(); ++n)
		{
			both += static_cast<double>(answer.Left[n]) * answer.Right[n];
			l += static_cast<double>(answer.Left[n]) * answer.Left[n];
			r += static_cast<double>(answer.Right[n]) * answer.Right[n];
		}
		EXPECT(both < 0.6 * std::sqrt(l * r) && std::sqrt(0.5 * (l + r)) < 1.01 && std::sqrt(0.5 * (l + r)) > 0.3);
	}
	EXPECT(RoomAnswer::Of(RoomKind::Shaft).Left.size() > RoomAnswer::Of(RoomKind::Stairwell).Left.size() + static_cast<size_t>(Synth::Rate) * 4 / 10);
}

/** The company's guards against the invaders: as loud as the story has it, and silent where it is. */
static void TestOtherFight()
{
	const auto strength = [](Region where, int storey) { return FightAt(where, storey).Strength; };
	EXPECT(strength(Region::Birch, 27) == 1.0 && strength(Region::Birch, 26) == 2.0 && strength(Region::Birch, 22) == 1.0 && strength(Region::Birch, 20) == 3.0 && strength(Region::Birch, 18) == 4.0 && strength(Region::Birch, 16) == 4.0);
	EXPECT(strength(Region::Wreck, 20) == 5.0 && strength(Region::Wreck, 17) == 5.0 && strength(Region::Wreck, 16) == 7.0 && strength(Region::Wreck, 14) == 7.0);
	EXPECT(strength(Region::Alder, 12) == 0.0 && strength(Region::Alder, 11) == 0.0 && strength(Region::Alder, 10) == 2.0 && strength(Region::Alder, 8) == 5.0);
	EXPECT(strength(Region::Wreck, 9) == 7.0 && strength(Region::Wreck, 8) == 7.0 && strength(Region::Wreck, 4) == 10.0 && strength(Region::Wreck, 2) == 3.0 && strength(Region::Street, 0) == 3.0);

	const CityLayout city;
	const auto at = [&](Region where, int storey) { return FightAt(city, city.FrameOf(where, storey).ToWorld({0.0, 0.0, storey * CityLayout::StoreyHeight + 160.0})).Strength; };
	EXPECT(at(Region::Birch, 27) == 1.0 && at(Region::Birch, 18) == 4.0 && at(Region::Alder, 12) == 0.0 && at(Region::Alder, 10) == 2.0);
	EXPECT(at(Region::Wreck, 14) == 7.0 && at(Region::Wreck, 18) == 5.0 && at(Region::Wreck, 8) == 7.0 && at(Region::Wreck, 4) == 10.0);

	const auto shots = [](double power, double seconds)
	{
		OtherFight fight(5);
		int count = 0;
		for (double t = 0.0; t < seconds; t += 0.02)
		{
			count += fight.Update(0.02, power) != OtherFight::Event::None ? 1 : 0;
		}
		return count;
	};
	EXPECT(shots(0.0, 600.0) == 0);
	EXPECT(shots(1.0, 600.0) >= 6 && shots(1.0, 600.0) <= 24); // now and then a knock
	int before = 0;
	for (const double power : {1.0, 3.0, 5.0, 7.0, 10.0})
	{
		const int now = shots(power, 1200.0);
		EXPECT(now > before);
		before = now;
	}
	EXPECT(shots(10.0, 60.0) > 25);
	EXPECT(OtherFight::Volume(1.0) < OtherFight::Volume(5.0) && OtherFight::CutoffHz(1.0) < 500.0 && OtherFight::CutoffHz(10.0) > 3000.0);
	OtherFight fight(5);
	for (double t = 0.0; t < 20.0; t += 0.02)
	{
		fight.Update(0.02, 10.0);
	}
	fight.Pause(12.0);
	bool quiet = true;
	for (double t = 0.0; t < 11.9; t += 0.02)
	{
		quiet = quiet && fight.Update(0.02, 10.0) == OtherFight::Event::None;
	}
	EXPECT(quiet);
}

/** A gun as the game plays it: the recording with what the game adds. Computed where Git LFS has not brought the file. */
static Synth::Clip Played(WeaponId id, uint64_t seed)
{
	static constexpr const char* Names[] = {"M4A1", "AKM", "MP5A3", "Glock17", "M870"};
	static int missing = 0;
	const std::string credits = PEAK_CREDITS;
	std::ifstream file(credits.substr(0, credits.rfind("/Assets/")) + "/Content/Sounds/" + Names[static_cast<int>(id)] + "_" + std::to_string(seed) + ".wav", std::ios::binary);
	std::vector<char> bytes;
	if (file)
	{
		bytes.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
	}
	const Synth::Clip recorded = ReadWav(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), Synth::Rate);
	if (recorded.empty() && missing++ == 0)
	{
		std::printf("  the recordings in Content/Sounds are not here, only their Git LFS pointers: run git lfs pull\n");
	}
	return recorded.empty() ? Synth::Shot(VoiceOf(id), seed) : Synth::Dress(recorded, VoiceOf(id), seed);
}

static void TestShots()
{
	if (!HasRecordings()) // the limits below are those of the recordings, not of the computed shots
	{
		return;
	}
	const auto shot = [](WeaponId id) { return Played(id, 1); };
	for (int n = 0; n < SoundBank::Guns; ++n)
	{
		const Synth::Clip clip = Played(static_cast<WeaponId>(n), 1);
		size_t top = 0;
		for (size_t i = 0; i < clip.size(); ++i)
		{
			top = std::abs(static_cast<int>(clip[i])) > std::abs(static_cast<int>(clip[top])) ? i : top;
		}
		EXPECT(static_cast<double>(top) / Synth::Rate < 0.020); // the first 5 ms are checked in TestGunsApart: a blast is there at once
		EXPECT(FallsIn(clip, 20.0) < 230.0); // the rest belongs to the room
		EXPECT(Share(clip, 500, 6000) > 0.2); // and it cracks instead of only booming
	}
	// The bigger the charge, the deeper and longer. The M4 is the sharpest rifle.
	EXPECT(Share(shot(WeaponId::M870), 30, 150) > Share(shot(WeaponId::AKM), 30, 150));
	EXPECT(Share(shot(WeaponId::AKM), 30, 150) > Share(shot(WeaponId::M4A1), 30, 150));
	EXPECT(Share(shot(WeaponId::M4A1), 2000, 11000) > Share(shot(WeaponId::AKM), 2000, 11000));
	EXPECT(FallsIn(shot(WeaponId::M870), 20.0) > FallsIn(shot(WeaponId::Glock17), 20.0));

	EXPECT(FallsIn(Synth::Tail(RoomKind::Closet, 1), 30.0) < FallsIn(Synth::Tail(RoomKind::Room, 1), 30.0));
	EXPECT(FallsIn(Synth::Tail(RoomKind::Room, 1), 30.0) < FallsIn(Synth::Tail(RoomKind::Hall, 1), 30.0));

	// A full shot on a full tail bends and never wraps round.
	Synth::Clip out;
	Synth::Blend(Synth::Clip(100, 31000), Synth::Clip(200, 31000), 1.0, out);
	EXPECT(out.size() == 200 && out[0] > 28000 && out[0] < 32001 && out[150] > 28000);
	Synth::Blend(Synth::Clip(100, -20000), Synth::Clip(200, 1000), 0.5, out);
	EXPECT(out[0] == -19500 && out[150] == 500);
}

/** How far apart two sounds are: loudness in eight bands, each in dB against the whole. */
static double Apart(const Synth::Clip& a, const Synth::Clip& b)
{
	static constexpr double Edges[] = {30, 90, 180, 400, 900, 2000, 4500, 9000, 18000};
	double sum = 0.0;
	for (int n = 0; n < 8; ++n)
	{
		const auto band = [n](const Synth::Clip& c) { return 10.0 * std::log10(Energy(c, Edges[n], Edges[n + 1], 0, 4800) / Energy(c, 30, 18000, 0, 4800) + 1e-5); };
		sum += std::fabs(band(a) - band(b));
	}
	return sum / 8.0;
}

/** Five guns are five sounds, two shots of one are not the same one, and far away the boom is left. */
static void TestGunsApart()
{
	if (!HasRecordings()) // the limits below are those of the recordings, not of the computed shots
	{
		return;
	}
	double same = 0.0, other = 1e9;
	for (int a = 0; a < SoundBank::Guns; ++a)
	{
		const GunVoice& gun = VoiceOf(static_cast<WeaponId>(a));
		const Synth::Clip shot = Played(static_cast<WeaponId>(a), 1), far = Synth::FarShot(gun, 1);
		same = std::max(same, Apart(shot, Played(static_cast<WeaponId>(a), 2)));
		for (int b = a + 1; b < SoundBank::Guns; ++b)
		{
			const double gap = Apart(shot, Played(static_cast<WeaponId>(b), 1));
			std::printf("  guns %d and %d: %.1f dB\n", a, b, gap);
			other = std::min(other, gap);
		}
		EXPECT(Loud(shot, 0.0, 0.005) > 0.7 * Loud(shot, 0.005, 0.03)); // hard from the first moment
		EXPECT(Share(far, 2000, 11000) < 0.4 * Share(shot, 2000, 11000));
		EXPECT(FallsIn(far, 34.0) > 700.0); // it rolls between the towers
	}
	std::printf("  two shots of a gun: up to %.1f dB apart, two guns: at least %.1f dB\n", same, other);
	EXPECT(other > 1.4 * same);

	EXPECT(ShotLevel(0.5) == 1.0);
	double last = 1.0;
	for (double metres = 1.0; metres < 300.0; metres += 1.0)
	{
		EXPECT(ShotLevel(metres) <= last);
		last = ShotLevel(metres);
	}
	EXPECT(ShotLevel(10.0) < 0.5 && ShotLevel(10.0) > 0.3); // the player's own is the loudest by far
}

static void TestWav()
{
	const auto file = [](uint32_t rate, int channels)
	{
		std::vector<uint8_t> f;
		const auto text = [&f](const char* t) { f.insert(f.end(), t, t + 4); };
		const auto put = [&f](uint32_t v, int n) { for (int i = 0; i < n; ++i) f.push_back(static_cast<uint8_t>(v >> (8 * i) & 255)); };
		text("RIFF"); put(0, 4); text("WAVE"); text("LIST"); put(3, 4); put(0, 4); // an odd chunk is padded
		text("fmt "); put(16, 4); put(1, 2); put(static_cast<uint32_t>(channels), 2); put(rate, 4); put(rate * 2, 4); put(2, 2); put(16, 2);
		text("data"); put(4, 4); put(0xFFFE, 2); put(1234, 2);
		return f;
	};
	const std::vector<uint8_t> good = file(48000, 1), wide = file(48000, 2), slow = file(44100, 1);
	EXPECT((ReadWav(good.data(), good.size(), 48000) == std::vector<int16_t>{-2, 1234}));
	EXPECT(ReadWav(wide.data(), wide.size(), 48000).empty() && ReadWav(slow.data(), slow.size(), 48000).empty());
	for (size_t cut = 0; cut < good.size(); ++cut)
	{
		EXPECT(ReadWav(good.data(), cut, 48000).empty()); // never reads past the end
	}
}

static void TestFootsteps()
{
	const auto step = [](StepGround ground, StepGait gait, uint64_t seed = 1) { return Synth::Footstep(ground, gait, seed); };
	for (int n = 0; n < SoundBank::Grounds; ++n)
	{
		const StepGround ground = static_cast<StepGround>(n);
		const double creep = Loud(step(ground, StepGait::Creep), 0.0, 0.2), walk = Loud(step(ground, StepGait::Walk), 0.0, 0.2);
		const double run = Loud(step(ground, StepGait::Run), 0.0, 0.2), land = Loud(step(ground, StepGait::Land), 0.0, 0.2);
		EXPECT(creep < 0.75 * walk && walk < 0.8 * run && run < land);
		EXPECT(Share(step(ground, StepGait::Run), 150, 6000) > 0.3); // small speakers have no bass
		EXPECT(Share(step(ground, StepGait::Land), 30, 150) > 0.2);  // and big ones have the weight
	}
	// Heel and sole are two knocks when walking, a tenth of a second apart.
	const Synth::Clip walk = step(StepGround::Concrete, StepGait::Walk);
	EXPECT(Loud(walk, 0.0, 0.02) > 2.0 * Loud(walk, 0.05, 0.075));
	EXPECT(Loud(walk, 0.08, 0.13) > 1.5 * Loud(walk, 0.05, 0.075));
	// One can hear what it is.
	for (uint64_t seed = 1; seed <= 5; ++seed)
	{
		const Synth::Clip carpet = step(StepGround::Carpet, StepGait::Walk, seed), concrete = step(StepGround::Concrete, StepGait::Walk, seed);
		const Synth::Clip glass = step(StepGround::Glass, StepGait::Walk, seed), metal = step(StepGround::Metal, StepGait::Walk, seed);
		EXPECT(Share(carpet, 1500, 11000) < 0.4 * Share(concrete, 1500, 11000));
		EXPECT(Share(glass, 5000, 11000) > 1.5 * Share(concrete, 5000, 11000));
		EXPECT(Loud(metal, 0.25, 0.4) > 2.0 * Loud(concrete, 0.25, 0.4)); // rings on
	}
}

static void TestSpace()
{
	// Out of a doorway, step by step: never a jump.
	Muffle last = MuffleBehind(0.0, 1.0);
	for (double hidden = 1.0; hidden >= 0.0; hidden -= 0.05)
	{
		const Muffle now = MuffleBehind(0.0, hidden);
		EXPECT(now.Volume >= last.Volume && now.CutoffHz >= last.CutoffHz && now.CutoffHz < 1.2 * last.CutoffHz);
		last = now;
	}
	EXPECT_NEAR(MuffleBehind(2.0, 1.0, 0.4).Volume, MuffleThrough(2.0, true, 0.4).Volume, 1e-9);
	EXPECT(MuffleBehind(0.0, 0.0).CutoffHz == Muffle::OpenHz);
	EXPECT(CutoffAfter(5.0) == Muffle::OpenHz && CutoffAfter(100.0) < 6000.0 && CutoffAfter(5000.0) >= 900.0);

	Vec3 at;
	EXPECT(PassesEar({0, 100, 0}, {1000, 100, 0}, {500, 0, 0}, 300.0, at) && std::fabs(at.x - 500.0) < 1e-9);
	EXPECT(!PassesEar({0, 10, 0}, {1000, 10, 0}, {-5, 0, 0}, 300.0, at)); // the player's own bullet leaves
	EXPECT(!PassesEar({0, 100, 0}, {400, 100, 0}, {500, 0, 0}, 300.0, at) && PassesEar({400, 100, 0}, {800, 100, 0}, {500, 0, 0}, 300.0, at)); // once, not twice
	EXPECT(!PassesEar({0, 400, 0}, {1000, 400, 0}, {500, 0, 0}, 300.0, at));

	// A box of width x depth around the ear, height above it.
	const auto room = [](double width, double depth, double above, bool hard, int open = 0, double below = 1.6)
	{
		RoomProbe probe;
		EXPECT(probe.Kind() == RoomKind::Room); // nothing known yet
		for (int n = 0; n < RoomProbe::Directions; ++n)
		{
			const Vec3 d = probe.Direction();
			const double metres = d.z > 0.5 ? above : d.z < -0.5 ? below : std::min(0.5 * width / std::max(std::fabs(d.x), 1e-6), 0.5 * depth / std::max(std::fabs(d.y), 1e-6));
			probe.Report(n < open ? RoomProbe::Reach : std::min(metres, RoomProbe::Reach), hard);
		}
		return probe;
	};
	EXPECT(room(2.0, 2.0, 1.7, false).Kind() == RoomKind::Closet);
	EXPECT(room(5.0, 6.0, 1.7, false).Kind() == RoomKind::Room);
	EXPECT(room(2.0, 20.0, 1.7, false).Kind() == RoomKind::Corridor);
	EXPECT(room(20.0, 22.0, 1.7, true).Kind() == RoomKind::Hall);
	EXPECT(room(3.7, 3.7, 1.7, true).Kind() == RoomKind::Stairwell);
	EXPECT(room(60.0, 20.0, 30.0, true).Kind() == RoomKind::Street);
	EXPECT(room(3.3, 3.5, 30.0, true, 0, 30.0).Kind() == RoomKind::Shaft);
	EXPECT(room(3.3, 3.5, 1.7, true, 0, 14.0).Kind() == RoomKind::Shaft); // on what got stuck in it
	EXPECT(room(12.0, 3.5, 30.0, true).Kind() == RoomKind::Street);       // an alley
	EXPECT(room(5.0, 6.0, 1.7, false).Openness() == 0.0 && Length(room(5.0, 6.0, 1.7, false).Hole()) == 0.0);
	EXPECT(room(5.0, 6.0, 1.7, false, 2).Openness() == 0.25 && room(5.0, 6.0, 1.7, false, 2).Hole().x > 0.7);
}

static void TestEars()
{
	EarStrain ears;
	EXPECT(ears.CutoffHz() == Muffle::OpenHz && ears.Ring() == 0.0);
	ears.Blast(1.0, RoomKind::Street);
	EXPECT(ears.CutoffHz() == Muffle::OpenHz); // one shot in the open does nothing
	for (int n = 0; n < 30; ++n)
	{
		ears.Blast(1.0, RoomKind::Corridor);
		ears.Update(0.075);
	}
	EXPECT(ears.CutoffHz() < 6000.0 && ears.CutoffHz() > 2000.0 && ears.Ring() > 0.2); // a magazine in a corridor
	ears.Update(20.0);
	EXPECT(ears.CutoffHz() == Muffle::OpenHz && ears.Ring() == 0.0);

	Ducker duck;
	duck.Push(1.0);
	EXPECT(duck.Gain() < 0.4);
	duck.Update(0.05);
	EXPECT(duck.Gain() < 0.4);
	duck.Update(1.5);
	EXPECT(duck.Gain() > 0.95);

	EXPECT(SafeGain(0.5) == 1.0 && SafeGain(4.0) * 4.0 < 1.0);
}

static void TestBody()
{
	const auto count = [](double exertion, double heart, double hurt, int event)
	{
		BodyClock body;
		int total = 0;
		for (int n = 0; n < 60 * 60; ++n)
		{
			total += body.Update(1.0 / 60.0, exertion, heart, hurt) & event ? 1 : 0;
		}
		return total;
	};
	EXPECT(count(0.0, 70, 0.0, BodyClock::In) == 0 && count(0.0, 70, 0.0, BodyClock::Beat) == 0); // at rest one hears neither
	EXPECT(count(1.0, 140, 0.0, BodyClock::In) >= 40 && count(1.0, 140, 0.0, BodyClock::In) <= 43);
	EXPECT(std::abs(count(1.0, 140, 0.0, BodyClock::Out) - count(1.0, 140, 0.0, BodyClock::In)) <= 1);
	EXPECT(count(0.2, 120, 0.8, BodyClock::Beat) >= 118 && count(0.2, 120, 0.8, BodyClock::Beat) <= 120);
}

static void TestPlace()
{
	int fading = 0, sirens = 0;
	for (uint64_t seed = 1; seed <= 20; ++seed)
	{
		PlaceClock clock(seed);
		for (double t = 0.0; t < 1800.0; t += 0.05)
		{
			const bool siren = clock.Update(0.05) == PlaceClock::Event::Siren;
			sirens += siren ? 1 : 0;
			fading += siren ? (t < 600.0 ? 1 : -2) : 0; // twice the time, so chance alone would give -3 of 5
		}
	}
	std::printf("  %d sirens in 20 half hours, balance %d\n", sirens, fading);
	EXPECT(sirens > 40 && fading > -sirens / 2); // they die out
	PlaceClock place(5);
	int events[static_cast<int>(PlaceClock::Event::Count)] = {};
	double last = 0.0, quietest = 1e9, longest = 0.0;
	for (double t = 0.0; t < 1800.0; t += 0.05)
	{
		const PlaceClock::Event event = place.Update(0.05);
		if (event != PlaceClock::Event::None)
		{
			++events[static_cast<int>(event)];
			quietest = last > 0.0 ? std::min(quietest, t - last) : quietest;
			longest = std::max(longest, t - last);
			last = t;
		}
	}
	std::printf("  half an hour: %d sirens, %d alarms, %d thuds, %d creaks, %d falls, %d fights, %d helicopters\n", events[1], events[2], events[3], events[4], events[5], events[6], events[7]);
	EXPECT(events[3] > 0 && events[4] > 0 && events[5] > 0 && events[6] > 0 && events[7] > 0);
	EXPECT(quietest > 10.0 && longest > 40.0);
}

/** Where the building hangs on its last bars it speaks often, and the lift shafts are where the map has them. */
static void TestStrained()
{
	const auto speaks = [](double strained)
	{
		PlaceClock clock(11);
		int count = 0;
		for (double t = 0.0; t < 1800.0; t += 0.05)
		{
			const PlaceClock::Event event = clock.Update(0.05, strained);
			count += event == PlaceClock::Event::Creak || event == PlaceClock::Event::Debris ? 1 : 0;
		}
		return count;
	};
	std::printf("  concrete heard in half an hour: %d times where it stands firm, %d in the leaning part, %d at the fold\n", speaks(0.0), speaks(0.65), speaks(1.0));
	EXPECT(speaks(0.65) > 2 * speaks(0.0) && speaks(1.0) > speaks(0.65) && speaks(1.0) < 180); // not a haunted house

	const CityLayout city;
	const auto at = [&](Region where, int k, double x, double y) { return city.FrameOf(where, k).ToWorld({x, y, k * CityLayout::StoreyHeight + 150.0}); };
	EXPECT(InShaft(city, at(Region::Birch, 20, 988, 980)) && !InShaft(city, at(Region::Birch, 20, 988, 700)));
	EXPECT(InShaft(city, at(Region::Alder, 9, 988, 980)) && !InShaft(city, at(Region::Alder, 3, 988, 980)));
	EXPECT(InShaft(city, at(Region::Wreck, 18, 990, -200)) && InShaft(city, at(Region::Wreck, 6, 990, -200)) && !InShaft(city, at(Region::Wreck, 9, 990, -200)));
	for (const CityLayout::LiftDoor& door : city.LiftDoors)
	{
		EXPECT(InShaft(city, door.At.ToWorld({0, -60, 110})) && !InShaft(city, door.At.ToWorld({0, 60, 110})));
	}
	EXPECT(StrainAt(city, at(Region::Birch, 24, 0, 0)) == 0.0 && StrainAt(city, at(Region::Alder, 9, 0, 0)) == 0.0);
	EXPECT(StrainAt(city, at(Region::Wreck, 4, 0, 0)) >= 0.65 && StrainAt(city, at(Region::Wreck, 11, 0, 0)) > 0.8 && StrainAt(city, at(Region::Wreck, 19, 0, 0)) >= 0.5);
	EXPECT(SlipChance(1.0) == 0.0 && SlipChance(std::cos(23.0 * Pi / 180.0)) > 0.45 && SlipChance(0.2) == 0.0);

	EXPECT(FallsIn(Synth::Tail(RoomKind::Stairwell, 1), 30.0) < FallsIn(Synth::Tail(RoomKind::Shaft, 1), 30.0));
}

static void TestReload()
{
	for (int n = 0; n < SoundBank::Guns; ++n)
	{
		const WeaponId id = static_cast<WeaponId>(n);
		std::vector<GunStage> heard;
		for (int frame = 0; frame < 100; ++frame)
		{
			const GunStage stage = ReloadStage(id, frame / 100.0, (frame + 1) / 100.0);
			if (stage != GunStage::Count)
			{
				heard.push_back(stage);
			}
		}
		EXPECT(id == WeaponId::M870 ? heard == std::vector<GunStage>{GunStage::ShellIn} : heard.size() >= 3 && heard[0] == GunStage::MagOut && heard[1] == GunStage::MagIn);
	}
}

int main()
{
	TestEcho();
	TestOtherFight();
	TestBank();
	TestShots();
	TestGunsApart();
	TestWav();
	TestFootsteps();
	TestSpace();
	TestEars();
	TestBody();
	TestPlace();
	TestStrained();
	TestReload();
	TestMuffle();
	TestTraceBudget();
	TestPaths();
	TestVoices();
	TestSteps();
	TestDistantShot();
	TestShout();
	return Report();
}
