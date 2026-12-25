// What the crew sees and hears, how sure they are, and how well they shoot. Pure rules, PeakBot.cpp applies them.
#pragma once

#include "PeakMath.h"
#include "Tuning.h"

namespace PeakCore
{
/** Difficulty. Making the crew harder or easier should only need these. */
namespace CrewTuning
{
inline Tuned NoticeSeconds{"Enemies", "Time to notice you", 1.1, 0.2, 5.0, 0.1, "s", "To recognise a whole standing person 10 m ahead."};
inline Tuned SurpriseSeconds{"Enemies", "Time to react", 0.8, 0.0, 3.0, 0.05, "s", "From recognising you to raising the gun."};
/** How far off the aim starts, at least how far that is up close, and how long it takes to shrink to a third. */
struct AimStart { double MissDeg, MissCm, SettleSeconds; };
constexpr AimStart Surprised{4.5, 55.0, 1.1}; // the first burst passes a body by
constexpr AimStart Waiting{1.6, 24.0, 0.35};   // the gun already points at that corner, and it settles with the danger, not with time
constexpr double ExpectedSeconds = 10.0;      // news older than this no longer keeps a gun on the spot
constexpr double ExpectedDeg = 20.0;          // and it has to be about where they look
// How long someone may show how much of themselves to a gun that waits for them. At 1 the trigger is pulled.
inline Tuned DangerPerSecond{"Enemies", "Danger of a peek", 2.8, 0.3, 10.0, 0.1, "/s", "At 1 a waiting gun fires. Whole body in view, 9 m away."};
constexpr double DangerShareExponent = 0.5;   // half of the body is more than half as dangerous
inline Tuned DangerFades{"Enemies", "Danger fades in cover", 0.3, 0.05, 2.0, 0.05, "s", "Until a third of it is left."};
constexpr double DangerMost = 4.0;
constexpr double ShortLook = 0.5, LongLook = 0.9; // seconds out of cover in one go
constexpr double LongLookDanger = 6.0;        // times the usual danger from then on
constexpr double LongLookShare = 0.35;        // with this much of the outline in view, and less with less
constexpr double SleeveShare = 0.06;          // of the outline
constexpr double SamePlaceCm = 60.0;          // across. A head that comes out at the same edge again was waited for
constexpr double SamePlaceSeconds = 20.0;     // and this long nobody forgets it
constexpr double HiddenLeast = 0.12;          // out of view for less than this is no new look
constexpr double HiddenFully = 0.3;           // and from here on it is a whole one
inline Tuned DangerPerRepeat{"Enemies", "Same corner again", 0.9, 0.0, 3.0, 0.1, "x", "Added to the danger for each earlier peek at one place."};
constexpr double WaitingErrorDeg = 0.4;       // what is left of the wander once they have the corner in their sights
constexpr double WaitingPause = 0.2;         // of the usual pause between two bursts: staying out is what kills
inline Tuned FirstMiss{"Enemies", "First shots miss by", 1.0, 0.0, 3.0, 0.1, "x", "How far off their aim starts when they meet you."};
inline Tuned SettledErrorDeg{"Enemies", "Aim wanders", 0.9, 0.0, 4.0, 0.1, "\xC2\xB0", "What is left after aiming for a long time."};
inline Tuned HearingScale{"Enemies", "Hearing", 1.0, 0.0, 3.0, 0.1, "x", "How far they hear steps, reloads and shots."};
inline Tuned MaxShooters{"Enemies", "Shoot at once", 2.0, 0.0, 8.0, 1.0, "", "The others move or wait while this many fire."};
inline Tuned HuntSeconds{"Enemies", "Look for you", 30.0, 5.0, 180.0, 5.0, "s", "Without any news of you."};
}

enum class CrewMood : uint8_t
{
	Searching,  // going from room to room
	Suspicious, // something was heard or glimpsed
	Fighting,
	Hunting,    // the enemy is real but out of sight
	Calming     // back to the rooms, still on edge
};

/** What happened since the last decision, and how long ago the rest was. */
struct CrewFacts
{
	bool SeesEnemy = false;    // recognised, not merely glimpsed
	bool Clue = false;         // a sound or a glimpse
	bool Threat = false;       // was hit, or someone called
	double SinceSeen = 1e9;
	double SinceNews = 1e9;
	double LookedAround = 0.0; // seconds spent at the suspicious place
	double InMood = 0.0;
};

inline CrewMood NextMood(CrewMood mood, const CrewFacts& facts)
{
	constexpr double HoldSeconds = 3.0, LookSeconds = 5.0, GiveUpSeconds = 35.0, CalmSeconds = 15.0;
	if (facts.SeesEnemy)
	{
		return CrewMood::Fighting;
	}
	if (mood == CrewMood::Fighting)
	{
		return facts.SinceSeen > HoldSeconds ? CrewMood::Hunting : mood;
	}
	if (facts.Threat)
	{
		return CrewMood::Hunting;
	}
	switch (mood)
	{
	case CrewMood::Hunting:
		return facts.SinceNews > CrewTuning::HuntSeconds ? CrewMood::Calming : mood;
	case CrewMood::Suspicious:
		// The second limit is for places that cannot be reached.
		return !facts.Clue && (facts.LookedAround > LookSeconds || facts.SinceNews > GiveUpSeconds) ? CrewMood::Calming : mood;
	case CrewMood::Calming:
		return facts.Clue ? CrewMood::Suspicious : facts.InMood > CalmSeconds ? CrewMood::Searching : mood;
	default:
		return facts.Clue ? CrewMood::Suspicious : mood;
	}
}

/** Nothing in particular is on their mind. */
constexpr bool IsCalm(CrewMood mood) { return mood == CrewMood::Searching || mood == CrewMood::Calming; }

// Sight

/**
 * How noticeable a share of the outline is. A head round a corner is a small part of a body but most of what the eye
 * looks for, so little counts for more than its size.
 */
inline double Noticeable(double outlineShare) { return std::sqrt(Clamp(outlineShare, 0.0, 1.0)); }

struct Sighting
{
	double DistanceCm = 0.0;
	double OffAxisDeg = 0.0; // from where the watcher looks
	double Exposed = 1.0;    // 0 to 1
	double SpeedCmS = 0.0;
	bool Low = false;        // crouching
};

constexpr double SightRangeCm = 12000.0;
constexpr double SightEdgeDeg = 62.0;
constexpr double TouchRangeCm = 130.0; // felt without looking
constexpr double GlimpseAt = 0.4;      // awareness that makes someone go and look; at 1 the enemy is recognised

/** Awareness gained per second. */
inline double NoticeRate(const Sighting& s, CrewMood mood)
{
	const bool touching = s.DistanceCm < TouchRangeCm;
	if (s.Exposed <= 0.0 || s.DistanceCm > SightRangeCm || (s.OffAxisDeg > SightEdgeDeg && !touching))
	{
		return 0.0;
	}
	const double alert = mood == CrewMood::Searching ? 1.0 : mood == CrewMood::Calming ? 1.3 : mood == CrewMood::Suspicious ? 1.5 : 2.5;
	const double angle = touching ? 1.0 : Lerp(1.0, 0.15, Ramp(s.OffAxisDeg, 15.0, SightEdgeDeg));
	const double distance = std::min(1000.0 / std::max(s.DistanceCm, 1.0), 4.0);
	const double motion = Lerp(0.7, 1.5, Ramp(s.SpeedCmS, 50.0, 600.0));
	const double rate = alert * angle * distance * motion * Lerp(0.1, 1.0, s.Exposed) * (s.Low ? 0.6 : 1.0) / CrewTuning::NoticeSeconds;
	return std::min(rate, 4.0); // nobody recognises anyone in a single frame
}

/** How often somebody came out at the same edge. High or low, it is the same edge, but a new height is half a surprise. */
struct PlaceMemory
{
	double Repeats = 0.0;

	/** The enemy comes into view, after so many seconds out of it. */
	void Appears(const Vec3& watcher, const Vec3& head, double sinceLast)
	{
		const Vec3 way = Normalized({head.x - watcher.x, head.y - watcher.y, 0.0}, {1, 0, 0}), moved = head - Anchor;
		const double along = std::fabs(Dot(moved, way)), across = std::fabs(moved.x * way.y - moved.y * way.x), up = std::fabs(head.z - LastHeight);
		const bool same = Known && sinceLast < CrewTuning::SamePlaceSeconds && across < CrewTuning::SamePlaceCm && along < 200.0 && std::fabs(moved.z) < 150.0;
		Repeats = same ? Repeats + (up < 25.0 ? 1.0 : 0.5) * std::min(sinceLast / CrewTuning::HiddenFully, 1.0) : 0.0;
		Anchor = same ? Anchor : head; // it does not move along with somebody who walks past posts
		LastHeight = head.z;
		Known = true;
	}
	void Forget() { *this = {}; }

private:
	Vec3 Anchor;
	double LastHeight = 0.0;
	bool Known = false;
};

/**
 * The rule of peeking. A gun already waits at the corner. How much of the body shows, and for how long, add up to one
 * danger: it decides both when the first shot comes and how well it is aimed. Cover makes it fade quickly.
 */
inline double DangerRate(double share, double distanceCm, double repeats)
{
	if (share <= 0.0)
	{
		return 0.0;
	}
	const double distance = Clamp(std::sqrt(900.0 / std::max(distanceCm, 1.0)), 0.5, 1.2);
	return CrewTuning::DangerPerSecond * std::pow(share, CrewTuning::DangerShareExponent) * distance
		* (1.0 + CrewTuning::DangerPerRepeat * std::min(repeats, 5.0));
}

/**
 * A short look costs what DangerRate says. Whoever stays out gives them the time to line it up, and from then on
 * the danger rises several times as fast. The less of him shows, the less it does: a lean that hides nearly all of him stays worth it.
 */
inline double StaysOut(double shownFor, double share)
{
	const double most = Lerp(1.0, CrewTuning::LongLookDanger, std::min(share / CrewTuning::LongLookShare, 1.0));
	return Lerp(1.0, most, Ramp(shownFor, CrewTuning::ShortLook, CrewTuning::LongLook));
}
/** How long somebody has been out. A sleeve past the edge does not count, and behind cover it is soon forgotten. */
inline double StepShown(double shownFor, double share, double dt)
{
	return share > CrewTuning::SleeveShare ? shownFor + dt : std::max(shownFor - 3.0 * dt, 0.0);
}

inline double StepDanger(double danger, double rate, double dt)
{
	return rate > 0.0 ? std::min(danger + rate * dt, CrewTuning::DangerMost) : danger * std::exp(-dt / CrewTuning::DangerFades);
}

/** What the light does for the watcher. 0 to 1 each. */
struct Lighting
{
	double Light = 1.0;   // on the person
	double Flash = 0.0;   // of a shot just fired
	double Backlit = 0.0; // a fire or the open sky behind them
};

/** The light a muzzle leaves in the eye. */
inline double FlashLeft(double sinceShot) { return sinceShot < 0.0 ? 0.0 : 1.0 - Ramp(sinceShot, 0.15, 0.7); }

/**
 * How well somebody stands out: multiplies how fast they are noticed and the danger of peeking. 1 is an ordinary lit room.
 * The dark helps at a distance, not face to face, and a shot gives everyone away.
 */
inline double Clearness(const Lighting& l, double distanceCm)
{
	constexpr double Dark = 0.42, Bright = 1.08, Outline = 1.0, Flash = 1.25;
	const double lit = Lerp(Dark, Bright, Ramp(l.Light, 0.1, 0.8));
	const double shown = Lerp(std::max(lit, 1.0), lit, Ramp(distanceCm, 200.0, 700.0));
	const double outlined = std::max(shown, Lerp(shown, Outline, l.Backlit));
	return std::max(outlined, Lerp(outlined, Flash, l.Flash));
}

/** The dark hides somebody who comes out for the first time. At an edge that is already watched, anything that moves is him. */
inline double WatchedClearness(double clearness, double repeats)
{
	constexpr double Known = 1.0, AfterRepeats = 3.0;
	return Lerp(clearness, std::max(clearness, Known), Ramp(repeats, 0.0, AfterRepeats));
}

/** How much worse the aim is at somebody who hardly shows. */
inline double DarkAim(double clearness) { return Lerp(1.7, 1.0, Ramp(clearness, 0.42, 1.0)); }

/** The danger at which this person fires, a little different every time. */
inline double DangerNeeded(double roll) { return Lerp(0.85, 1.2, roll); }

/** Unseen is the time since any part of the person was last in view. */
inline double StepAwareness(double awareness, double rate, double unseen, double dt)
{
	if (rate > 0.0)
	{
		return std::min(awareness + rate * dt, 1.0);
	}
	return unseen < 1.5 ? awareness : MoveTowards(awareness, 0.0, 0.2 * dt);
}

// Hearing

enum class Noise : uint8_t { Gunshot, Shout, Steps, Reload };

/** Floors between two heights. The leaning tower's floors slope, so less than most of a storey does not count. */
inline int FloorsBetween(double heightA, double heightB, double storeyHeight)
{
	return static_cast<int>(std::fabs(heightA - heightB) / storeyHeight + 0.25);
}

/** How far a noise carries, in cm. The speed only matters for steps. */
inline double HearingRange(Noise noise, int floors, double speed = 0.0, bool low = false)
{
	double range = noise == Noise::Gunshot ? 10000.0 : 2500.0;
	double throughFloor = noise == Noise::Gunshot ? 0.7 : 0.5;
	if (noise == Noise::Steps)
	{
		range = speed < 60.0 ? 0.0 : Lerp(200.0, 2200.0, Ramp(speed, 60.0, 620.0)) * (low ? 0.25 : 1.0);
		throughFloor = 0.45;
	}
	if (noise == Noise::Reload)
	{
		range = 900.0;
		throughFloor = 0.0;
	}
	return range * std::pow(throughFloor, floors) * CrewTuning::HearingScale;
}

/** 0 when it is not heard, up to 1 right beside it. */
inline double Loudness(double distance, double range)
{
	return distance < range ? 1.0 - distance / range : 0.0;
}

/** Error in guessing where a noise came from, as a share of the distance. */
inline double GuessError(double loudness) { return Lerp(0.3, 0.08, loudness); }

// Shooting. Rolls are random numbers from 0 to 1.

/** Someone who knows the enemy is behind that corner has the gun on it already. A guard who suspects nothing does not. */
inline bool IsExpected(CrewMood mood, double sinceNews, double offAimDeg)
{
	return (mood == CrewMood::Fighting || mood == CrewMood::Hunting) && sinceNews < CrewTuning::ExpectedSeconds && offAimDeg < CrewTuning::ExpectedDeg;
}

inline double ReactionSeconds(double roll)
{
	return CrewTuning::SurpriseSeconds * Lerp(0.75, 1.25, roll);
}

/** How far to one side the aim still is. When expected, the track is the danger beyond the first shot. The side is picked once per sighting, so the first shot goes past. */
inline double MissDeg(double trackSeconds, double rangeCm, bool expected)
{
	const CrewTuning::AimStart& start = expected ? CrewTuning::Waiting : CrewTuning::Surprised;
	const double close = std::atan2(start.MissCm, rangeCm) * RadToDeg;
	return CrewTuning::FirstMiss * Clamp(close, start.MissDeg, 14.0) * std::exp(-trackSeconds / start.SettleSeconds);
}

/** The wander that never goes away. Running helps against it. */
inline double WanderDeg(double rangeCm, double targetSpeed, bool onlyHead)
{
	return CrewTuning::SettledErrorDeg * (1.0 + rangeCm / 5000.0) * (1.0 + 0.6 * Ramp(targetSpeed, 100.0, 600.0)) * (onlyHead ? 1.4 : 1.0);
}

/** The same for a gun that was waiting: it settles as the first miss does, and a head alone is no harder. */
inline double WaitingWanderDeg(double trackSeconds, double rangeCm, double targetSpeed)
{
	return Lerp(WanderDeg(rangeCm, targetSpeed, false), CrewTuning::WaitingErrorDeg, 1.0 - std::exp(-trackSeconds / CrewTuning::Waiting.SettleSeconds));
}

/** What is left of the aim after losing sight. */
inline double TrackLeft(double trackSeconds, double unseen) { return trackSeconds * std::exp(-unseen); }

inline int BurstRounds(double rangeCm, double roll)
{
	const double least = rangeCm < 800.0 ? 4.0 : rangeCm < 2500.0 ? 3.0 : 2.0;
	const double most = rangeCm < 800.0 ? 7.0 : rangeCm < 2500.0 ? 5.0 : 3.0;
	return static_cast<int>(std::lround(Lerp(least, most, roll)));
}

inline double BurstPause(double rangeCm, double roll)
{
	return Lerp(0.4, 1.0, Ramp(rangeCm, 500.0, 3000.0)) * Lerp(0.7, 1.4, roll);
}

// The search

/** The crew works in pairs, in the order they came. Returns whom to follow, or -1 for the one in front. */
constexpr int LeaderOf(int index) { return index % 2 == 1 ? index - 1 : -1; }

/** The height of the next floor to search. Orders by radio keep them within a few storeys of the player, never closer than by chance. */
inline double NextFloorHeight(double own, double player, double storeyHeight, double roll)
{
	const double gap = (player - own) / storeyHeight;
	if (std::fabs(gap) > 3.0)
	{
		return player - (gap > 0.0 ? 2.0 : -2.0) * storeyHeight;
	}
	const double towards = gap >= 0.0 ? 1.0 : -1.0;
	return own + (roll < 0.65 ? towards : -towards) * storeyHeight;
}
}
