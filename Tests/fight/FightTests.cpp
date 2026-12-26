// Whole fights in the real map with the crew's own code: PeakBot.cpp is compiled here as it is, only the engine below it is a stand-in.
// peak_fight_tests             the checks
// peak_fight_tests log PLACE SEED   one fight, half second by half second
// peak_fight_tests peeks      how often a player wins who peeks well, and one who does not
// peak_fight_tests looks      how soon somebody is shot who stays out of his corner
// peak_fight_tests numbers     what the crew does and costs, all places
//                              STUCK=1 in the environment also lists where somebody stood against a wall for more than a second
#include <chrono>
#include <cstring>
#include <string>

#define private public
#define protected public
#include "PeakBot.h"
#undef private
#undef protected

#include "Check.h"
#include "World.h"
#include "Peeker.h"

using namespace PeakCore;

void Fight::OnBulletFlies(APeakCharacter& Shooter, const FVector& From, const FVector& To) { APeakBot::BulletFlies(*APeakGameMode::Only, Shooter, From, To); }

namespace
{
enum class Player
{
	Fights, // with the crew's own mind
	Lasts,  // the same, but nothing hurts him, so that the crew has time to show what it can do
	Hides,  // the same until the first shots, then he runs off and sits somewhere out of sight. Nothing hurts him either
	Peeks,    // out of a corner for half a second, one or two aimed shots, and never twice the same way
	Careless, // the same aim, but he stays out three times as long and always comes from the same place
	Stares    // out for two and a half seconds without a shot, which shows how long a look may last
};

const char* NameOf(const APeakBot& b)
{
	static const char* Errands[] = {"rounds", "search", "hide", "flank", "check"};
	return b.bCoversMate && b.WatchesPlace(*static_cast<APeakCharacter*>(b.Pawn)) && b.Errand != APeakBot::EErrand::Hide ? (b.bSuppress ? "fires for a mate" : "holds for a mate") : b.PeekSide != 0.0 ? (b.bExposed ? "leans out" : "at corner") : b.bSuppress ? "covers" : b.IsPushing() ? "pushes" : Errands[static_cast<int>(b.Errand)];
}
const char* NameOf(CrewMood m)
{
	static const char* Moods[] = {"calm", "suspicious", "fighting", "hunting", "on edge"};
	return Moods[static_cast<int>(m)];
}

/** One time out of the corner, in front of a crew that waits for it. */
struct LookOut
{
	double Began = 0.0, Share = 0.0; // of him that somebody can see who has his gun on that corner
	double Shot = 9.0, Hit = 9.0;    // seconds after he came out
	bool Judged = false;
};

struct Outcome
{
	double Seconds = 0.0, FirstShot = -1.0, FirstHit = -1.0, SeenAt = -1.0, HiddenAt = -1.0, FoundAfter = -1.0;
	double Covered = 0.0;       // places looked at while he was hidden, and those that somebody looked at twice
	double Twice = 0.0;
	bool PlayerDown = false;
	bool Surprised = false;     // the first who saw him suspected nothing
	int Down = 0, Crew = 0, MatesHit = 0, Shots = 0, Hits = 0, Climbed = 0;
	double Longest = 0.0;       // blocked while walking
	double Together = 0.0;      // seconds of all guards who have a mate in the fight
	double Needed = 0.0;        // of those, while a mate ran, reloaded or bandaged himself
	double Held = 0.0;          // of those, with an eye on the player or on where he must be
	double HeldBlind = 0.0;     // the same without seeing him
	int CoverShots = 0;
	const char* DiedAs = "";
	std::vector<LookOut> Looks;
	int Peeks = 0, PlayerShots = 0, PlayerHits = 0;
	double Traces = 0.0;        // a second and guard
	double MicroSeconds = 0.0;  // of thinking, a guard and frame
	int LeftLooks = 0, WrongHand = 0; // times a guard leaned out to the left, and those with the gun not in the left hand
	double WorstFrame = 0.0;    // of all of them together
	std::map<std::string, double> Doing; // seconds
	int Said[static_cast<int>(Bark::Count)] = {};
};

APeakCity* City = nullptr;

class Arena
{
public:
	UWorld World;
	APeakGameMode Mode;
	std::vector<std::unique_ptr<APeakCharacter>> Bodies;
	std::vector<std::unique_ptr<APeakBot>> Minds;

	Arena(int seed)
	{
		FMath::Dice.seed(static_cast<unsigned>(seed));
		GWorld = &World;
		Mode.TheCity = City;
		APeakGameMode::Only = &Mode;
	}
	APeakBot* Add(const Vec3& feet, const Vec3& look, int team, WeaponId gun, const CrewPost* post)
	{
		auto body = std::make_unique<APeakCharacter>();
		double ground = feet.z;
		City->Ground.FindGround(feet.x, feet.y, feet.z - 60.0, feet.z + 60.0, ground);
		body->Place({feet.x, feet.y, ground});
		body->Rotation.Yaw = (Peak::ToUnreal(look) - body->Feet).Rotation().Yaw;
		body->Team = team;
		body->Equip(gun);
		body->Born = World.Time;
		auto mind = std::make_unique<APeakBot>();
		mind->OnPossess(body.get());
		Mode.Everyone.Add(body.get());
		if (post) { Mode.Posts.FindOrAdd(body.get()) = *post; }
		Bodies.push_back(std::move(body));
		Minds.push_back(std::move(mind));
		return Minds.back().get();
	}
};

/** To a place two rooms on that none of the crew can see. */
std::vector<Vec3> WayOut(const Arena& arena)
{
	const std::vector<NavNode>& nodes = City->Layout().Nodes;
	const APeakCharacter& player = *arena.Bodies[0];
	const int start = City->Layout().NearestNode(Peak::ToCore(player.Feet));
	std::vector<int> best;
	double score = 1e30;
	for (size_t i = 0; i < nodes.size(); ++i)
	{
		const double far = Length(nodes[i].Position - Peak::ToCore(player.Feet));
		if (std::fabs(nodes[i].Position.z - player.Feet.Z) > 100.0 || far > 2500.0 || far < 500.0) { continue; }
		bool seen = false;
		for (size_t n = 1; n < arena.Bodies.size(); ++n)
		{
			seen |= APeakBot::ClearLine(GWorld, arena.Bodies[n]->EyeLocation(), Peak::ToUnreal(nodes[i].Position + Vec3{0, 0, 110}), nullptr);
		}
		const double value = std::fabs(far - 1100.0);
		if (seen || value > score) { continue; }
		std::vector<int> way = City->Layout().FindPath(start, static_cast<int>(i));
		if (!way.empty()) { best = way; score = value; }
	}
	std::vector<Vec3> out{Peak::ToCore(player.Feet)};
	for (const int n : best) { out.push_back(nodes[static_cast<size_t>(n)].Position); }
	return out;
}

void RunAlong(APeakCharacter& player, APeakBot& mind, const std::vector<Vec3>& way, size_t& leg)
{
	player.Intent = FPeakIntent();
	while (leg < way.size() && (Peak::ToUnreal(way[leg]) - player.Feet).Size2D() < 50.0) { ++leg; }
	if (leg >= way.size())
	{
		player.Intent.bCrouch = true;
		return;
	}
	mind.Control = FRotator(0.0, (Peak::ToUnreal(way[leg]) - player.Feet).Rotation().Yaw, 0.0);
	player.FaceRotation(mind.Control, 0.0f);
	player.Intent.Move.X = 1.0;
	player.Intent.bSprint = true;
}

/** One fight at a place on the way. The player's body has the same mind as the crew's, see above. */
Outcome Run(const WayStop& stop, int seed, Player how, double most, bool log)
{
	Arena arena(seed);
	Outcome out;
	APeakBot* me = arena.Add(stop.Arrive, stop.LookAt, 0, WeaponId::M4A1, nullptr);
	APeakCharacter& player = *arena.Bodies[0];
	player.Born = -100.0;
	player.bUnhurt = how == Player::Lasts || how == Player::Hides;
	for (const CrewPost& post : stop.Crew) { arena.Add(post.Feet, post.LookAt, 1, post.Gun, &post); }
	out.Crew = static_cast<int>(stop.Crew.size());
	constexpr double Dt = 1.0 / 60.0;
	if (how == Player::Peeks || how == Player::Careless || how == Player::Stares) { for (auto& body : arena.Bodies) { body->Born = -100.0; } } // the grace of a new game is over
	Peeker::Habit habit;
	if (how == Player::Careless) { habit.Out = 1.5; habit.Shots = 5; habit.Varies = false; }
	if (how == Player::Stares) { habit.Out = 2.5; habit.Shots = 0; habit.Varies = false; }
	int lookShots = 0, lookHits = 0;
	Peeker peeker(player, *me, *City, habit, seed);
	const bool scripted = how == Player::Peeks || how == Player::Careless || how == Player::Stares;
	if (scripted && !peeker.Begin()) { return out; } // no corner near them to fight from
	bool warned = false;
	double nextLog = 0.0;
	uint64 traces = 0;
	double spent = 0.0, guardFrames = 0.0;
	std::vector<CrewMood> moodWas(stop.Crew.size() + 1, CrewMood::Searching);
	std::map<int, int> visits;
	std::vector<int> shotsWere(stop.Crew.size() + 1, 0);
	std::vector<char> wasOut(arena.Bodies.size());
	std::vector<int> wasAt(stop.Crew.size() + 1, -1);
	std::vector<Vec3> escape;
	size_t leg = 0;
	for (double t = 0.0; t < most; t += Dt)
	{
		arena.World.Time = t;
		++GFrameCounter;
		if (scripted) { peeker.Tick(t, Dt); }
		else if (escape.empty())
		{
			me->Tick(static_cast<float>(Dt));
			if (how == Player::Hides && player.Shots > 3) { escape = WayOut(arena); }
		}
		else
		{
			RunAlong(player, *me, escape, leg);
			if (leg >= escape.size() && out.HiddenAt < 0.0) { out.HiddenAt = t; }
		}
		if (scripted && t >= 0.5 && !warned)
		{
			warned = true;
			// They have just seen him go behind that corner. Picking off guards who suspect nothing would say little about peeking.
			for (size_t i = 1; i < arena.Minds.size(); ++i)
			{
				APeakBot& mind = *arena.Minds[i];
				mind.Learn(player, player.EyeLocation(), player.Feet, 0.05);
				mind.Mood = CrewMood::Fighting;
				mind.bGunDown = mind.bFreshStart = false;
				mind.MoodSince = mind.LastSeenTime = t;
				mind.ClearRoute();
			}
		}
		const uint64 before = City->Traces;
		const auto from = std::chrono::steady_clock::now();
		int thinking = 0;
		for (size_t i = 1; i < arena.Minds.size(); ++i)
		{
			arena.Minds[i]->Tick(static_cast<float>(Dt));
			thinking += arena.Bodies[i]->IsActive();
		}
		const double micro = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - from).count();
		spent += micro;
		out.WorstFrame = std::max(out.WorstFrame, micro);
		guardFrames += thinking;
		traces += City->Traces - before;
		for (auto& body : arena.Bodies) { body->Step(Dt); }
		int crewShots = 0, crewHits = 0;
		for (size_t i = 1; i < arena.Bodies.size(); ++i)
		{
			crewShots += arena.Bodies[i]->Shots;
			crewHits += arena.Bodies[i]->Hits;
			if (arena.Bodies[i]->IsActive()) { out.Doing[NameOf(*arena.Minds[i])] += Dt; }
			const APeakBot& mind = *arena.Minds[i];
			const bool leftOut = mind.bExposed && mind.PeekSide < 0.0;
			if (leftOut && !wasOut[i])
			{
				++out.LeftLooks;
				out.WrongHand += !arena.Bodies[i]->HandsReadyFor(-1);
			}
			wasOut[i] = leftOut;
			if (arena.Bodies[i]->IsActive() && mind.Enemy.IsValid() && !IsCalm(mind.Mood) && !mind.Partners(*arena.Bodies[i], arena.Mode).IsEmpty())
			{
				out.Together += Dt;
				if (mind.NeedsCover(*arena.Bodies[i], arena.Mode))
				{
					const bool holds = mind.bCoversMate && mind.WatchesPlace(*arena.Bodies[i]) && mind.Errand != APeakBot::EErrand::Hide;
					out.Needed += Dt;
					out.Held += holds || mind.bVisible ? Dt : 0.0;
					out.HeldBlind += holds ? Dt : 0.0;
					out.CoverShots += arena.Bodies[i]->Shots - shotsWere[i];
				}
			}
			shotsWere[i] = arena.Bodies[i]->Shots;
			if (arena.Minds[i]->bVisible && out.SeenAt < 0.0) { out.SeenAt = t; out.Surprised = IsCalm(moodWas[i]) && arena.Bodies[i]->Body().Wounds().empty(); }
			moodWas[i] = arena.Minds[i]->Mood;
		}
		if (how == Player::Stares && peeker.Peeks > 0)
		{
			if (peeker.Peeks != static_cast<int>(out.Looks.size()))
			{
				out.Looks.emplace_back();
				out.Looks.back().Began = t;
				lookShots = crewShots;
				lookHits = crewHits;
			}
			LookOut& look = out.Looks.back();
			const double since = t - look.Began;
			if (!look.Judged && since > 0.2)
			{
				look.Judged = true;
				for (size_t i = 1; i < arena.Minds.size(); ++i)
				{
					const APeakBot& mind = *arena.Minds[i];
					const double off = std::fabs(FRotator::NormalizeAxis((player.EyeLocation() - arena.Bodies[i]->EyeLocation()).Rotation().Yaw - mind.Control.Yaw));
					if (!arena.Bodies[i]->IsActive() || off > 30.0 || !(mind.Mood == CrewMood::Fighting || mind.Mood == CrewMood::Hunting)) { continue; }
					look.Share = std::max(look.Share, APeakBot::VisibleShare(*arena.Bodies[i], player, 24, 0.25, nullptr));
				}
			}
			if (crewShots > lookShots && look.Shot > 8.0) { look.Shot = since; }
			if (crewHits > lookHits && look.Hit > 8.0) { look.Hit = since; }
		}
		if (crewShots > 0 && out.FirstShot < 0.0) { out.FirstShot = t; }
		if (crewHits > 0 && out.FirstHit < 0.0) { out.FirstHit = t; }
		if (out.HiddenAt >= 0.0 && out.FoundAfter < 0.0)
		{
			for (size_t i = 1; i < arena.Minds.size(); ++i)
			{
				if (arena.Minds[i]->bVisible) { out.FoundAfter = t - out.HiddenAt; }
				const int node = City->Layout().NearestNode(Peak::ToCore(arena.Bodies[i]->Feet));
				if (node != wasAt[i] && !IsCalm(arena.Minds[i]->Mood) && arena.Bodies[i]->IsActive()) { wasAt[i] = node; ++visits[node]; }
			}
		}
		if (log && t >= nextLog)
		{
			nextLog += 0.5;
			std::printf("%5.1f", t);
			for (size_t i = 0; i < arena.Bodies.size(); ++i)
			{
				const APeakCharacter& b = *arena.Bodies[i];
				const APeakBot& m = *arena.Minds[i];
				if (!b.IsActive()) { std::printf(" | down"); continue; }
				if (scripted && i == 0) { std::printf(" | %5.0f %5.0f %s%s", b.Feet.X, b.Feet.Y, peeker.Name(), b.Gun.Reloading() ? " reloads" : ""); continue; }
				std::printf(" | %5.0f %5.0f %s %s%s%s", b.Feet.X, b.Feet.Y, NameOf(m.Mood), NameOf(m), m.bVisible ? " sees" : "", b.Intent.bTrigger ? " FIRES" : b.Gun.Reloading() ? " reloads" : "");
			}
			std::printf("\n");
		}
		out.Seconds = t;
		out.PlayerDown = !player.IsActive();
		out.Down = 0;
		for (size_t i = 1; i < arena.Bodies.size(); ++i) { out.Down += !arena.Bodies[i]->IsActive(); }
		if (out.PlayerDown && scripted) { out.DiedAs = peeker.Name(); }
		if (out.PlayerDown || out.Down == out.Crew) { break; }
	}
	for (size_t i = 1; i < arena.Bodies.size(); ++i)
	{
		out.MatesHit += arena.Bodies[i]->MatesHit;
		out.Climbed += arena.Bodies[i]->Climbed;
		out.Shots += arena.Bodies[i]->Shots;
		out.Hits += arena.Bodies[i]->Hits;
		if (std::getenv("STUCK") && arena.Bodies[i]->LongestBlocked > 1.0)
		{
			const APeakCharacter& b = *arena.Bodies[i];
			std::printf("    stuck %.1f s until %.1f, seed %d %s guard %zu at %.0f %.0f\n", b.LongestBlocked, b.StuckAtTime, seed, stop.Name, i, b.StuckPlace.X, b.StuckPlace.Y);
		}
		out.Longest = std::max(out.Longest, arena.Bodies[i]->LongestBlocked);
	}
	out.Peeks = peeker.Peeks;
	out.PlayerShots = player.Shots;
	out.PlayerHits = player.Hits;
	for (const auto& [node, times] : visits) { ++out.Covered; out.Twice += times - 1; }
	std::copy(std::begin(arena.Mode.TheSound.Said), std::end(arena.Mode.TheSound.Said), out.Said);
	out.Traces = static_cast<double>(traces) / std::max(guardFrames * Dt, 0.01);
	out.MicroSeconds = spent / std::max(guardFrames, 1.0);
	return out;
}

/** Somebody who knows the player to be behind a low wall goes over it, and comes down on his feet. */
void Climbing(bool print)
{
	const CityLayout& city = City->Layout();
	int tried = 0, climbed = 0;
	for (const LowWalls::Climb& climb : City->Walls().All())
	{
		const Vec3 from = city.Nodes[static_cast<size_t>(climb.From)].Position, to = city.Nodes[static_cast<size_t>(climb.To)].Position;
		const std::vector<int> round = city.FindPath(climb.From, climb.To);
		double length = 0.0;
		for (size_t i = 1; i < round.size(); ++i) { length += Length(city.Nodes[static_cast<size_t>(round[i])].Position - city.Nodes[static_cast<size_t>(round[i - 1])].Position); }
		if (length < Length(to - from) + 500.0) { continue; }
		Arena arena(1);
		// The player himself is far off, so that nobody shoots.
		arena.Add(city.Way.front().Arrive, city.Way.front().LookAt, 0, WeaponId::M4A1, nullptr);
		arena.Add(from, to, 1, WeaponId::M4A1, nullptr);
		APeakCharacter &player = *arena.Bodies[0], &guard = *arena.Bodies[1];
		APeakBot& mind = *arena.Minds[1];
		const FVector there = Peak::ToUnreal(to);
		mind.Learn(player, there + FVector(0, 0, 165), there, 0.05);
		mind.Mood = CrewMood::Hunting;
		mind.bGunDown = mind.bFreshStart = false;
		mind.Now = mind.NextPath = 0.0;
		mind.Errand = APeakBot::EErrand::Search;
		mind.SetCourse(guard, city, climb.To);
		constexpr double Dt = 1.0 / 60.0;
		double t = 0.0, behind = 0.0;
		for (; t < 12.0 && guard.Climbed == 0; t += Dt)
		{
			arena.World.Time = t;
			++GFrameCounter;
			mind.Tick(static_cast<float>(Dt));
			guard.Step(Dt);
		}
		const double over = t;
		for (; t < over + 3.0; t += Dt)
		{
			arena.World.Time = t;
			++GFrameCounter;
			mind.Tick(static_cast<float>(Dt));
			guard.Step(Dt);
			behind = std::max(behind, FVector::DotProduct(guard.Feet - Peak::ToUnreal(climb.Wall.Middle), Peak::ToUnreal(climb.Wall.Way)));
		}
		++tried;
		climbed += guard.Climbed > 0 && behind > 100.0;
		EXPECT(guard.LongestBlocked < 1.0);
		if (print) { std::printf("  %d to %d: climbed %d after %.1f s, %.0f cm behind it, stuck %.1f s\n", climb.From, climb.To, guard.Climbed, over, behind, guard.LongestBlocked); }
	}
	std::printf("  climbed %d of %d low walls\n", climbed, tried);
	EXPECT(tried > 8 && climbed * 4 >= tried * 3);
}

void Numbers(int only)
{
	for (const Player how : {Player::Fights, Player::Lasts, Player::Hides})
	{
		if (only >= 0 && static_cast<int>(how) != only) { continue; }
		std::printf("the player %s\n", how == Player::Fights ? "fights" : how == Player::Hides ? "shoots and hides" : "cannot be hurt");
		Outcome all;
		std::map<std::string, double> doing;
		int said[static_cast<int>(Bark::Count)] = {};
		double total = 0.0;
		for (const WayStop& stop : City->Layout().Way)
		{
			if (stop.Crew.empty()) { continue; }
			constexpr int Fights = 6;
			double won = 0, down = 0, seconds = 0, reach = 0, traces = 0, micro = 0, worst = 0, stuck = 0, covered = 0, twice = 0, climbs = 0, hid = 0, found = 0, after = 0, mates = 0, shots = 0, hits = 0, seen = 0, together = 0, needed = 0, held = 0, blind = 0, cover = 0;
			for (int seed = 1; seed <= Fights; ++seed)
			{
				const Outcome o = Run(stop, seed, how, 60.0, false);
				won += o.PlayerDown;
				for (size_t i = 0; i < std::size(said); ++i) { said[i] += o.Said[i]; }
				down += static_cast<double>(o.Down) / o.Crew;
				seconds += o.Seconds;
				reach += o.FirstShot >= 0.0 && o.SeenAt >= 0.0 ? o.FirstShot - o.SeenAt : 0.0;
				seen += o.SeenAt;
				traces += o.Traces;
				micro += o.MicroSeconds;
				worst = std::max(worst, o.WorstFrame);
				stuck = std::max(stuck, o.Longest);
				covered += o.Covered;
				twice += o.Twice;
				hid += o.HiddenAt >= 0.0;
				found += o.FoundAfter >= 0.0;
				after += std::max(o.FoundAfter, 0.0);
				mates += o.MatesHit;
				climbs += o.Climbed;
				shots += o.Shots;
				hits += o.Hits;
				together += o.Together; needed += o.Needed; held += o.Held; blind += o.HeldBlind; cover += o.CoverShots;
				for (const auto& [name, s] : o.Doing) { doing[name] += s; total += s; }
			}
			std::printf("  %-22.22s %zu guards: player down %3.0f%%, guards down %3.0f%%, %4.1f s, seen at %4.1f, shot after %4.2f s, %3.0f shots %2.0f%% hit, mates hit %.0f, climbed %.0f times, stuck %.1f s, %4.0f lines/s, %4.1f us, worst %4.0f us\n",
				stop.Name, stop.Crew.size(), 100 * won / Fights, 100 * down / Fights, seconds / Fights, seen / Fights, reach / Fights, shots / Fights, shots > 0 ? 100 * hits / shots : 0.0, mates, climbs, stuck, traces / Fights, micro / Fights, worst);
			if (stop.Crew.size() > 1) { std::printf("      covers a mate %.0f%% of the fight, answered %.0f%% of the calls for it, %.1f shots for him\n", 100 * blind / std::max(together, 0.01), 100 * held / std::max(needed, 0.01), cover / Fights); }
			if (how == Player::Hides) { std::printf("      found %.0f of the %.0f times he got away, after %4.1f s, places visited %4.1f, again %4.1f\n", found, hid, found > 0 ? after / found : 0.0, covered / Fights, twice / Fights); }
		}
		for (const auto& [name, s] : doing) { std::printf("  %s %.0f%%", name.c_str(), 100 * s / total); }
		std::printf("\n  calls:");
		static const char* Calls[] = {"contact", "he reloads", "moving", "reloading", "lost", "man down", "hit", "dying"};
		for (size_t i = 0; i < std::size(said); ++i) { std::printf("  %s %d", Calls[i], said[i]); }
		std::printf("\n");
	}
}

/** How soon a crew that waits for him fires at somebody who comes out of his corner, and how soon it hits. */
struct Danger { double Shot[4], Hit[4]; int Looks; };
constexpr double DangerAt[4] = {0.5, 1.0, 1.5, 2.5};
/** At one place, or at all of them. */
Danger Looks(bool print, bool first, const WayStop* only = nullptr)
{
	Danger d{};
	for (const WayStop& stop : City->Layout().Way)
	{
		if (only && only != &stop) { continue; }
		for (int seed = 1; seed <= 36 && !stop.Crew.empty(); ++seed)
		{
			const Outcome o = Run(stop, seed, Player::Stares, 40.0, false);
			for (size_t n = 0; n < o.Looks.size(); ++n)
			{
				const LookOut& look = o.Looks[n];
				if ((n == 0) != first || look.Share < 0.05) { continue; }
				++d.Looks;
				for (int i = 0; i < 4; ++i) { d.Shot[i] += look.Shot <= DangerAt[i]; d.Hit[i] += look.Hit <= DangerAt[i]; }
			}
		}
	}
	for (int i = 0; i < 4; ++i) { d.Shot[i] *= 100.0 / std::max(d.Looks, 1); d.Hit[i] *= 100.0 / std::max(d.Looks, 1); }
	if (print)
	{
		std::printf("  %s, %s, %d of them:", only ? only->Name : "everywhere", first ? "the first look" : "later looks", d.Looks);
		for (int i = 0; i < 4; ++i) { std::printf("  %.1f s: shot at %.0f%%, hit %.0f%%", DangerAt[i], d.Shot[i], d.Hit[i]); }
		std::printf("\n");
	}
	return d;
}

/** Tries a single guard at every free spot of a place, to find posts from which he is dangerous. */
void Posts(const char* name)
{
	const PeakCore::CityLayout& city = City->Layout();
	for (const WayStop& stop : city.Way)
	{
		if (std::strcmp(stop.Name, name) != 0) { continue; }
		std::vector<Vec3> tried;
		for (const PeakCore::NavNode& n : city.Nodes)
		{
			if (n.Where != stop.Where || n.Storey != stop.Storey || PeakCore::Length(n.Position - stop.Arrive) < 520.0
				|| std::any_of(tried.begin(), tried.end(), [&](const Vec3& t) { return PeakCore::Length(t - n.Position) < 240.0; })) { continue; }
			tried.push_back(n.Position);
			WayStop one = stop;
			one.Crew = {{n.Position, (stop.Arrive + stop.Leave) * 0.5, n.Position, n.Position, WeaponId::M4A1}};
			int looks = 0, hit = 0;
			for (int seed = 1; seed <= 14; ++seed)
			{
				const Outcome o = Run(one, seed, Player::Stares, 12.0, false);
				if (!o.Looks.empty() && o.Looks[0].Share >= 0.05) { ++looks; hit += o.Looks[0].Hit <= 2.5; }
			}
			const Vec3 p = city.FrameOf(stop.Where, stop.Storey).ToLocal(n.Position);
			std::printf("  %.0f, %.0f: %d of %d hit\n", p.x, p.y, hit, looks);
		}
	}
}

/** Peeking short and never twice the same way has to win, and staying out has to lose. */
void Peeking(bool print, double (&wins)[2][3])
{
	constexpr int Fights = 12;
	double won[2][3] = {}, fought[2][3] = {};
	std::map<std::string, int> died[2];
	for (const WayStop& stop : City->Layout().Way)
	{
		if (stop.Crew.empty()) { continue; }
		const size_t crew = std::min<size_t>(stop.Crew.size(), 3) - 1;
		if (print) { std::printf("  %-22.22s %zu:", stop.Name, stop.Crew.size()); }
		for (int kind = 0; kind < 2; ++kind)
		{
			double wonHere = 0, lost = 0, down = 0, seconds = 0, peeks = 0, shots = 0, hits = 0;
			for (int seed = 1; seed <= Fights; ++seed)
			{
				const Outcome o = Run(stop, seed, kind == 0 ? Player::Peeks : Player::Careless, 120.0, false);
				if (o.Seconds == 0.0) { continue; }
				++fought[kind][crew];
				wonHere += !o.PlayerDown && o.Down == o.Crew;
				lost += o.PlayerDown;
				++died[kind][o.DiedAs];
				down += o.Down;
				seconds += o.Seconds;
				peeks += o.Peeks;
				shots += o.PlayerShots;
				hits += o.PlayerHits;
			}
			won[kind][crew] += wonHere;
			if (print) { std::printf("  %s wins %3.0f%%, loses %3.0f%%, %.1f guards down, %3.0f s, %4.1f peeks, %4.1f shots %2.0f%% hit", kind == 0 ? "good" : " | careless", 100 * wonHere / Fights, 100 * lost / Fights, down / Fights, seconds / Fights, peeks / Fights, shots / Fights, 100 * hits / std::max(shots, 1.0)); }
		}
		if (print) { std::printf("\n"); }
	}
	for (int kind = 0; kind < 2; ++kind)
	{
		for (int crew = 0; crew < 3; ++crew) { wins[kind][crew] = 100.0 * won[kind][crew] / std::max(fought[kind][crew], 1.0); }
		std::printf("  %s: wins %.0f%% against one, %.0f%% against two, %.0f%% against three\n", kind == 0 ? "peeks well" : "careless", wins[kind][0], wins[kind][1], wins[kind][2]);
		if (print) { for (const auto& [state, times] : died[kind]) { std::printf("    %s: %d", state.empty() ? "lived" : state.c_str(), times); } std::printf("\n"); }
	}
}

/** Whoever fights here must not shoot his mates, stand at a wall or cost frame time, at any place. */
void Check()
{
	int looks = 0, wrong = 0;
	for (const WayStop& stop : City->Layout().Way)
	{
		for (int seed = 11; seed <= 16 && !stop.Crew.empty(); ++seed)
		{
			const Outcome o = Run(stop, seed, Player::Lasts, 45.0, false);
			const int before = Failures;
			EXPECT(o.MatesHit == 0);
			EXPECT(o.Longest < 1.0);
			looks += o.LeftLooks;
			wrong += o.WrongHand;
			EXPECT(o.Traces < 1100.0); // a second and guard: what their eyes and feet cost. The most is a short fight in the open street, 1035
			EXPECT(!o.Surprised || o.FirstShot < 0.0 || o.FirstShot - o.SeenAt > 0.4);
			if (Failures > before) { std::printf("  %s, seed %d: mates hit %d, stuck %.1f s, %.0f lines\n", stop.Name, seed, o.MatesHit, o.Longest, o.Traces); }
		}
	}
	std::printf("  guards leaned out to the left %d times, %d of them without the gun in the left hand\n", looks, wrong);
	EXPECT(looks > 30 && wrong * 20 <= looks); // a hurt or shocked one does not wait for ever
}
}

int main(int argc, char** argv)
{
	City = new APeakCity;
	if (argc > 1 && !std::strcmp(argv[1], "numbers")) { Numbers(argc > 2 ? std::atoi(argv[2]) : -1); return 0; }
	if (argc > 1 && !std::strcmp(argv[1], "climbs")) { Climbing(true); return Report(); }
	if (argc > 1 && !std::strcmp(argv[1], "looks")) { Looks(true, true); Looks(true, false); return 0; }
	if (argc > 1 && !std::strcmp(argv[1], "peeks")) { double wins[2][3]; Peeking(argc < 3, wins); return 0; }
	if (argc > 2 && !std::strcmp(argv[1], "posts")) { Posts(argv[2]); return 0; }
	if (argc > 3 && !std::strcmp(argv[1], "log"))
	{
		for (const WayStop& stop : City->Layout().Way)
		{
			if (std::strstr(stop.Name, argv[2])) { Run(stop, std::atoi(argv[3]), argc > 4 ? static_cast<Player>(std::atoi(argv[4])) : Player::Fights, 60.0, true); }
		}
		return 0;
	}
	Check();
	Climbing(false);
	// A short look stays cheap, a long one kills.
	const Danger first = Looks(true, true);
	// Whoever stands out for long is hit, at every single place: an average would hide the one where nothing happens.
	Danger all{};
	for (const WayStop& stop : City->Layout().Way)
	{
		if (stop.Crew.empty()) { continue; }
		const Danger here = Looks(true, true, &stop);
		EXPECT(here.Looks >= 12 && here.Hit[3] >= (stop.Where == Region::Street ? 60.0 : 70.0)); // so few looks scatter by 7 of 100: 240 of them gave 80 at the farthest place
		all.Looks += here.Looks;
		for (int i = 0; i < 4; ++i) { all.Hit[i] += here.Hit[i] * here.Looks; }
	}
	EXPECT(all.Looks > 200 && all.Hit[0] < 25.0 * all.Looks && all.Hit[2] > 60.0 * all.Looks);
	return Report();
}
