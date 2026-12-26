// Working a corner: where its edge is, resting the gun on it, and bringing the head round to the sights.
//
// The gun goes to an edge only while the button for shooting round it is held (CornerPeek). Without it the gun stays with
// the body and behaves as trained hands carry it (LowReady): muzzle down behind the wall, half way up as soon as the line of
// sight is past the edge, and all the way up to aim or to fire.
//
// Body frame as in Lean.h: origin between the feet, x forward, y right, z up, centimetres.
#pragma once

#include "Lean.h"

namespace PeakCore
{
namespace PeekTuning
{
constexpr double LaneStep = 4.0;       // between the lines that look for an edge
constexpr int LanesPerSide = 18;
constexpr double BelowEye = 10.0;      // the lines run where the gun is
constexpr double LaneLength = 140.0;
constexpr double LeastStep = 25.0;     // an edge is where the wall falls back by this much
constexpr double LeastRise = .4;       // from lane to lane: the wall runs away from the view there, as the side of a block does that is looked at half from the side
constexpr double LeastBend = 5.0;      // and turns away by at least this much where it begins; a right angle always gives 8 or more
constexpr double KeepsCm = 20.0;       // from one frame to the next an edge moves by less
constexpr double ShortBy = 14.0;       // a gun at the eye is drawn back by this much before it is rather held farther out
constexpr double GunHalfWidth = 4.0;   // with the hand on it
constexpr double BarrelHalfWidth = 0.8;
constexpr double CantPerSecond = 12.0;
constexpr double AimBehindEdge = 0.35; // how far the gun is raised while the eye is still behind the edge: higher it only hides the view
constexpr double RoundReachCm = 45.0;  // how far beside the eye the arms still hold a gun that fires round the corner
constexpr double TakeUpPerSecond = 7.0;
constexpr double LetGoPerSecond = 16.0;
constexpr double HandCmPerSecond = 300.0; // the fastest that arms swing four kilograms sideways and stop them again
constexpr double HipSide = 14.0;         // the gun at the hip, beside the eye on the side of the hand that has it
constexpr double SteadyCm = 4.0;       // past the edge the hand still steadies the gun on it, this far fully
constexpr double LetGoCm = 13.0;       // and from here on not at all
constexpr double WatchCm = 20.0;       // the edge is kept in mind for this long, so that the gun is out of the wall when a fast lean comes back
constexpr double RestedSway = 0.3;     // what is left of the sway and the kick with the gun rested
constexpr double RestedKick = 0.6;
constexpr double BlindSway = 1.5;      // and with the gun held out at arm's length, unseen
inline Tuned BlindKick{"Corners", "Gun jumps", 4.5, 1.0, 8.0, .1, "x", "How far a long gun is seen to jump that is held out with no shoulder behind it, against the usual."};
inline Tuned BlindClimb{"Corners", "Aim climbs", 1.4, 0.0, 6.0, .1, "x", "How far such a shot takes the aim with it, against the usual."};
/** A pistol never has a shoulder behind it, so holding it out changes less. */
inline double KickHeldOut(bool stock) { return stock ? BlindKick.Now() : Lerp(1.0, BlindKick, .3); }
inline double ClimbHeldOut(bool stock) { return stock ? BlindClimb.Now() : Lerp(1.0, BlindClimb, .3); }
constexpr double BlindSpreadDeg = .8;
constexpr double FollowCmPerSecond = 250.0;
inline Tuned ReadyDeg{"Corners", "Gun waits at", 45.0, 0.0, 60.0, 1.0, "\xC2\xB0", "Below level, when you look past an edge without aiming."};
inline Tuned RaiseFast{"Corners", "Gun comes up", 1.6, 1.0, 3.0, .1, "x", "How fast a lowered gun comes up when you aim or fire past an edge. Above 1 it also starts a little before you see past it."};
inline TunedSwitch ShowsClear{"Corners", "Crosshair at walls", true, "While the gun is lowered: hollow as long as it has to stay down, bright from the point where aiming brings it up."};
}

/** The free side of a wall that ends somewhere in front. */
struct CornerEdge
{
	int Side = 0;       // the way to lean to see past it: 1 right, -1 left, 0 there is none
	double Y = 0.0;     // where the view gets free
	double Depth = 0.0; // how far in front of the upright eye the wall is, along the aim
};

/** Where the closest wall that is looked at ends. What comes behind it may be its own side running away from the view, or another wall. */
struct FrontEdge : CornerEdge
{
	double GunY = 0.0; // the first line past it that a level gun takes when it is drawn back a little, as far as the arms go; Y itself where going out gains nothing
};

struct PeekInput
{
	double LeanDeg = 0.0;       // the body's present lean
	Stance Posture;
	double AimPitchDeg = 0.0;
	double GunForwardCm = 30.0; // from the eye to the grip
	double MuzzleForwardCm = 46.0;
	double SightHeightCm = 6.6; // over the barrel
	double SpeedCmS = 0.0;
	double GunSideCm = 13.0;    // how far right of the eye the gun is by itself: less on its way to the sights, negative in the left hand
	double HandSide = 1.0;      // HandSwap::Side: 1 with the gun at the right shoulder, -1 at the left one
	double GunRoomCm = 0.0;     // the gun is held short enough for something this far ahead of the eye
	double UnderEye = 0.0;      // LowReady::UnderEye
	bool Aiming = false;        // the player holds the aim button
	bool Round = false;         // the gun goes round the corner and the head stays: the button for it is held, or CornerShot::Steers
	bool CanRest = true;        // both hands free, on the ground, not sprinting
};

/** The eye's distance to the right at a lean. */
inline double EyeSide(double leanDeg, const Stance& posture)
{
	return LeanPose{leanDeg, posture}.Eye().y;
}

/**
 * The edge of the closest wall, out of the free distances along the lanes. Unlike FindCorner it does not ask for an open view
 * behind the edge: for who looks at a block at an angle, that begins only at the far end of its side.
 * Half from the side, either face of a block may be its front. The lean and the eye's distance to both tell which one it is.
 * But whoever has come past an edge stays past it, however far they turn towards that side, until they are back behind it.
 * Was is the edge of the last frame.
 */
template <typename DepthFunction>
FrontEdge FindFront(const PeekInput& in, const FrontEdge& was, const double* depth, int lanes, DepthFunction&& depthAt)
{
	using namespace PeekTuning;
	const double reach = in.GunForwardCm + in.MuzzleForwardCm, eyeNow = EyeSide(in.LeanDeg, in.Posture);
	FrontEdge best;
	double bestScore = 1e9, bestFront = 0.0;
	for (int side = -1; side <= 1; side += 2)
	{
		const auto inside = [&](int i) { return i >= 0 && i < lanes; };
		for (int i = 0; i < lanes; ++i)
		{
			const int next = i + side, before = i - side;
			if (!inside(next) || depth[i] <= 0.0 || depth[i] > LaneLength - LeastStep)
			{
				continue;
			}
			const double rise = depth[next] - depth[i];
			const double later = inside(next + side) ? depth[next + side] - depth[next] : rise; // the edge may be anywhere between this lane and the next
			const double steeper = std::max(rise, later);
			if (depth[next] <= 0.0 || steeper < LeastRise)
			{
				continue;
			}
			const bool goesOn = inside(before) && depth[before] > 0.0;
			const double closer = goesOn ? 0.0 : depthAt((i - LanesPerSide) * LaneStep - side); // cut off there by a wall beside the body, or by the last lane
			const double earlier = goesOn ? depth[i] - depth[before] : closer > 0.0 ? (depth[i] - closer) * LaneStep : steeper;
			if (steeper - earlier < LeastBend)
			{
				continue;
			}
			int last = next;
			while (inside(last + side) && depth[last + side] - depth[last] >= LeastRise)
			{
				last += side;
			}
			if (depth[last] - std::min(depth[i], depth[next]) < (inside(last + side) && depth[last + side] > 0.0 ? LeastStep : LeastStep * .3)) // who knows how far it goes on beside the last lane
			{
				continue; // a ledge
			}
			// The front goes on in a straight line, and the edge is where the wall leaves it. That may be a little before this lane.
			const double lane = (i - LanesPerSide) * LaneStep;
			double blocked = goesOn && std::fabs(earlier) < 16.0 ? lane - side * LaneStep : lane, open = lane + side * LaneStep;
			const double from = blocked, base = depthAt(from);
			const double slope = Clamp(base - depthAt(from - side), -6.0, 4.0);
			const auto left = [&](double y) { return depthAt(y) > base + slope * side * (y - from) + 0.3; };
			open += left(open) ? 0.0 : side * LaneStep;
			for (int step = 0; step < 10; ++step)
			{
				const double middle = (blocked + open) * 0.5;
				(left(middle) ? open : blocked) = middle;
			}
			const double wall = depthAt(blocked), out = side * (eyeNow - open);
			const double kept = side == was.Side ? 1.0 - std::hypot(open - was.Y, wall - was.Depth) / KeepsCm : 0.0;
			const bool stays = kept > 0.0 && out > 0.0;
			const double score = std::fabs(open - eyeNow) + wall - (stays ? 40.0 * kept : side == was.Side ? 3.0 : 0.0);
			const double falls = std::max((depthAt(open + side * 2.0) - depthAt(open)) / 2.0, 0.0);
			const auto away = [&](double rises) { return std::fabs(wall + rises * out) / std::sqrt(1.0 + rises * rises); };
			const double front = .5 * (away(slope) - away(falls)) + (stays ? 1000.0 : kept > 0.0 ? 30.0 : 0.0) + (in.LeanDeg * side > 4.0 ? 48.0 : 0.0);
			const bool same = best.Side == -side && std::fabs(best.Y - open) < 3.0;
			if (wall > 0.0 && (wall <= reach + 8.0 || kept > 0.0) && (same ? front > bestFront : score < bestScore))
			{
				bestScore = score;
				bestFront = front;
				best.Side = side;
				best.Y = best.GunY = open;
				best.Depth = wall;
			}
		}
	}
	double longest = best.Depth + 8.0;
	for (double out = 0.0; best.Side != 0 && out <= 20.0; out += 1.0)
	{
		const double there = depthAt(best.Y + best.Side * out);
		if (out == 0.0 || there > longest)
		{
			longest = std::max(longest, there + 1.0);
			best.GunY = best.Y + best.Side * out;
		}
		if (there >= reach + 4.0 - ShortBy)
		{
			break;
		}
	}
	return best;
}

/**
 * Looks for the edges of the walls in front. Trace(from, direction, length) gives the free distance in the body frame.
 * The lines run along the aim, so a free one is a line that the barrel can take.
 * Front, if given, comes with the edge of the closest wall as it was and gets the present one.
 */
template <typename TraceFunction>
CornerEdge FindCorner(const PeekInput& in, int previousSide, TraceFunction&& trace, FrontEdge* front = nullptr)
{
	using namespace PeekTuning;
	constexpr int Lanes = LanesPerSide * 2 + 1;
	const Vec3 eye{LeanPose{}.Eye().x, 0.0, LeanPose{in.LeanDeg, in.Posture}.Eye().z - BelowEye};
	const double pitch = in.AimPitchDeg * DegToRad;
	const Vec3 along{std::cos(pitch), 0.0, std::sin(pitch)};
	const double roomLeft = trace(eye, Vec3{0, -1, 0}, LanesPerSide * LaneStep);
	const double roomRight = trace(eye, Vec3{0, 1, 0}, LanesPerSide * LaneStep);
	const auto depthAt = [&](double y)
	{
		// Beyond a wall beside the body there is nothing to lean into.
		return y < 1.0 - roomLeft || y > roomRight - 1.0 ? 0.0 : trace(eye + Vec3{0, y, 0}, along, LaneLength);
	};
	double depth[Lanes];
	for (int i = 0; i < Lanes; ++i)
	{
		depth[i] = depthAt((i - LanesPerSide) * LaneStep);
	}

	if (front != nullptr)
	{
		*front = FindFront(in, *front, depth, Lanes, depthAt);
	}
	const double reach = in.GunForwardCm + in.MuzzleForwardCm;
	const double eyeNow = EyeSide(in.LeanDeg, in.Posture);
	CornerEdge best;
	double bestScore = 1e9;
	for (int i = 0; i + 1 < Lanes; ++i)
	{
		if (std::fabs(depth[i + 1] - depth[i]) < LeastStep)
		{
			continue;
		}
		const int side = depth[i + 1] > depth[i] ? 1 : -1;
		double blocked = (i - LanesPerSide) * LaneStep, open = blocked + LaneStep;
		double wall = depth[i], beyond = depth[i + 1];
		if (side < 0)
		{
			std::swap(blocked, open);
			std::swap(wall, beyond);
		}
		if (wall <= 0.0 || wall > reach)
		{
			continue; // the wall beside the body, or one that the muzzle does not get past
		}
		for (int step = 0; step < 9; ++step)
		{
			const double middle = (blocked + open) * 0.5, there = depthAt(middle);
			if (there < beyond - LeastStep * 0.5)
			{
				blocked = middle;
				wall = there > 0.0 ? there : wall;
			}
			else
			{
				open = middle;
			}
		}
		if (depthAt(open) - depthAt(blocked) < LeastStep * 0.5)
		{
			continue; // a plain wall seen at a slant falls back too, but nowhere at once
		}
		const bool leansAway = in.LeanDeg * side < -4.0;
		const double score = std::fabs(open - eyeNow) + (leansAway ? 30.0 : 0.0) - (side == previousSide ? 6.0 : 0.0) + (side * in.HandSide < 0.0 ? 0.5 : 0.0);
		if (score < bestScore)
		{
			bestScore = score;
			best = {side, open, wall};
		}
	}
	return best;
}

/** What the gun and the hands do at a corner. The view is never touched: it follows the lean and nothing else. Fed once a frame, after the lean. */
class CornerPeek
{
public:
	template <typename TraceFunction>
	void Update(const PeekInput& in, double dt, TraceFunction&& trace)
	{
		using namespace PeekTuning;
		CornerEdge found;
		FrontEdge front = Front;
		bool looked = false;
		if (in.CanRest && (in.Aiming || in.Round || std::fabs(in.LeanDeg) > 2.0 || LastFound || Edge.Side != 0 || WallAhead(in, trace)))
		{
			found = FindCorner(in, LastSide, trace, &front);
			looked = true;
		}
		LastSide = found.Side != 0 ? found.Side : LastSide;
		Front = looked ? front : FrontEdge{};
		LastFound = found.Side != 0 || Front.Side != 0;
		InSight = found;
		const double eye = EyeSide(in.LeanDeg, in.Posture);

		// The gun lets go of one edge before it goes to another.
		if (found.Side != 0 && Rest < 0.02)
		{
			Edge = found;
		}
		else if (found.Side != 0 && found.Side == Edge.Side && std::fabs(found.Y - Edge.Y) < 14.0)
		{
			Edge = {found.Side, MoveTowards(Edge.Y, found.Y, FollowCmPerSecond * dt), found.Depth};
		}
		else
		{
			found.Side = 0;
		}
		const double out = Edge.Side * (eye - RestLine());

		// Each of these is a yes or a no with a gap between, so the gun is never left half way, inside the wall.
		const auto keep = [](bool was, double value, double yes, double no) { return value < (was ? no : yes); };
		Still = keep(Still, in.SpeedCmS, 110.0, 170.0);
		const double carried = HipSide * std::max(-Edge.Side * in.HandSide, 0.0) * (1.0 - in.UnderEye); // a gun at the far hip comes past the edge that much later
		Reachable = keep(Reachable, -out, RoundReachCm - 4.0, RoundReachCm - 1.0) && keep(Reachable, out, WatchCm + carried, WatchCm + carried + 2.0);
		const double wanted = found.Side != 0 && in.Round && Still && Reachable ? 1.0 : 0.0;
		// In a lean the barrel hangs under the sights towards the wall, 3 cm at 27 degrees. Who aims close past an edge holds the
		// gun more upright than the head, as much as it takes. It turns about the line of sight, so the aim does not notice.
		const double past = InSight.Side * (eye - InSight.Y), towards = std::max(in.LeanDeg * InSight.Side, 0.0), height = std::max(in.SightHeightCm, 1.0);
		const double bears = std::asin(Clamp((past - BarrelHalfWidth - 0.3) / height, 0.0, 1.0)) * RadToDeg;
		Cant += ((in.Aiming && !in.Round && InSight.Side != 0 && past > 0.0 ? -InSight.Side * std::max(towards - bears, 0.0) : 0.0) - Cant) * (1.0 - std::exp(-CantPerSecond * dt));
		// Behind the wall there is no room for a level gun. So it goes to an edge lowered and is levelled there, and to come
		// back it is lowered first.
		LettingGo = Edge.Side != 0 && wanted < Rest;
		if (LettingGo)
		{
			const double pitch = in.AimPitchDeg * DegToRad, reach = in.GunForwardCm + in.MuzzleForwardCm + 4.0;
			HomeRoom = trace(LeanPose{in.LeanDeg, in.Posture}.Eye() + Vec3{0, in.GunSideCm, -BelowEye}, Vec3{std::cos(pitch), 0.0, std::sin(pitch)}, reach);
			HomeRoom = HomeRoom < reach ? HomeRoom : 1e6;
		}
		if (out > carried + 3.0)
		{
			Rest = wanted; // the head has carried the gun past the edge: there is nothing to move
		}
		else if (!LettingGo || in.GunRoomCm <= HomeRoom + 3.0)
		{
			const double way = std::fabs(RestLine() - eye) + HipSide; // Smooth() is half as fast again in the middle
			Rest = MoveTowards(Rest, wanted, std::min(wanted > Rest ? TakeUpPerSecond : LetGoPerSecond, HandCmPerSecond / (1.5 * way)) * dt);
		}
		Touched = Armed && Rest > 0.6;
		Armed = !Touched && (Armed || Rest < 0.1);
		if (Rest <= 0.0)
		{
			Edge = {};
			Out = 0.0;
		}
		else
		{
			Out = out;
		}
		SinceEdge = LastFound || Edge.Side != 0 ? 0.0 : SinceEdge + dt;
		FeelBelow(in, dt, trace);
	}

	/** How far to push the gun sideways, given where its line of sight would be without a corner. */
	double GunSlide(double gunY) const
	{
		if (Edge.Side == 0)
		{
			return 0.0;
		}
		// A gun on the wall's side of the line always has to come out. One beyond it is drawn to the edge until the head
		// has come round and carries it.
		const double off = RestLine() - gunY;
		const double hold = Smooth(Rest) * (off * Edge.Side > 0.0 ? 1.0 : Ahead());
		return Clamp(off * hold, -PeekTuning::RoundReachCm - 12.0, PeekTuning::RoundReachCm + 12.0);
	}

	/** 0 free, 1 the gun lies on something: an edge beside it or a sill below. */
	double Rested() const { return std::max(Smooth(Rest) * (1.0 - Ramp(Out, PeekTuning::SteadyCm, PeekTuning::LetGoCm)), Below); }
	/** 0 with the eye behind the sights, 1 with the gun round the corner and the head still behind it. */
	double Blind() const { return Edge.Side == 0 ? 0.0 : Smooth(Rest) * Ramp(-Out, 6.0, 18.0); }
	/**
	 * Nobody aims at what they cannot see. With the aim button held and the head still behind the edge a pulled trigger waits
	 * until the eye is past it. Firing round the corner is for a gun that is not aimed.
	 */
	bool WaitsForTheEye(bool aiming) const { return aiming && Blind() > 0.0; }
	/** The side of the corner that is worked, 0 for none. */
	int Side() const { return Edge.Side; }
	/** There is an edge in reach, held or not, or there was one a moment ago. */
	bool Near() const { return SinceEdge < 0.5; }
	const CornerEdge& Corner() const { return Edge; }
	/** The edge that was found in this frame, whether the gun goes there or not. */
	const CornerEdge& Seen() const { return InSight; }
	/** Where the closest wall ends: what decides whether a gun that is carried is up or down. */
	const FrontEdge& Closest() const { return Front; }
	/** The gun's roll against the head's, in degrees, about the line of sight. */
	double CantDeg() const { return Cant; }
	/** How far aiming may raise the gun, 0 to 1. With the head still behind the edge there is nothing to look at through the sights. */
	double AimLimit() const { return Edge.Side != 0 && Rest > 0.0 ? PeekTuning::AimBehindEdge : 1.0; }
	/** 1 with the gun held at an edge, whether the head is behind it or not. */
	double Holding() const { return Smooth(Rest); }
	/** Lies at the edge and stays: whatever is still in front of it there, it is only drawn back from. */
	bool Settled() const { return Edge.Side != 0 && Rest >= 1.0 && !LettingGo; }
	/** The room to hold the gun short for, given what is free ahead of it where it is now. */
	double RoomFor(double freeCm) const { return LettingGo ? std::min(freeCm, HomeRoom) : freeCm; }
	/** The gun came to rest in this frame. */
	bool JustTouched() const { return Touched; }

	double SwayScale() const { return Lerp(Lerp(1.0, PeekTuning::RestedSway, Rested()), PeekTuning::BlindSway, Blind()); }
	double KickScale(bool stock = true) const { return Lerp(Lerp(1.0, PeekTuning::RestedKick, Rested()), PeekTuning::KickHeldOut(stock), Blind()); }
	/** The same for how far a shot takes the aim with it. */
	double ClimbScale(bool stock = true) const { return Lerp(Lerp(1.0, PeekTuning::RestedKick, Rested()), PeekTuning::ClimbHeldOut(stock), Blind()); }
	double ExtraSpreadDeg() const { return PeekTuning::BlindSpreadDeg * Blind(); }

	/** The lean at which the eye comes behind the rested gun, or 0 when there is no corner or it is beyond a lean. */
	double SightLeanDeg(const Stance& posture) const
	{
		if (Edge.Side == 0)
		{
			return 0.0;
		}
		double low = -LeanPose::FullLeanDeg, high = LeanPose::FullLeanDeg;
		if (RestLine() <= EyeSide(low, posture) || RestLine() >= EyeSide(high, posture))
		{
			return 0.0;
		}
		for (int step = 0; step < 20; ++step)
		{
			const double middle = (low + high) * 0.5;
			(EyeSide(middle, posture) < RestLine() ? low : high) = middle;
		}
		return low;
	}

private:
	static double Smooth(double t) { return t * t * (3.0 - 2.0 * t); }
	/** Where the gun lies with the hand between it and the edge. */
	double RestLine() const { return Edge.Y + Edge.Side * PeekTuning::GunHalfWidth; }
	/** 1 while the head is behind the gun's line, 0 when it has come round and carries the gun. */
	double Ahead() const { return 1.0 - Ramp(Out, -2.0, 3.0); }

	/** Something stops the line of sight or a level gun at the hip. Two lines, so that nobody pays for a corner search who stands nowhere near one. */
	template <typename TraceFunction>
	static bool WallAhead(const PeekInput& in, TraceFunction&& trace)
	{
		const double pitch = in.AimPitchDeg * DegToRad, reach = in.GunForwardCm + in.MuzzleForwardCm;
		const Vec3 along{std::cos(pitch), 0.0, std::sin(pitch)}, eye = LeanPose{in.LeanDeg, in.Posture}.Eye() - Vec3{0, 0, PeekTuning::BelowEye};
		return trace(eye, along, reach) < reach || trace(eye + Vec3{0, PeekTuning::HipSide * in.HandSide, 0}, along, reach) < reach;
	}

	template <typename TraceFunction>
	void FeelBelow(const PeekInput& in, double dt, TraceFunction&& trace)
	{
		double wanted = 0.0;
		if (in.CanRest && in.Aiming)
		{
			LeanPose pose{in.LeanDeg, in.Posture};
			const double pitch = in.AimPitchDeg * DegToRad, ahead = in.GunForwardCm + in.MuzzleForwardCm * 0.4;
			const Vec3 eye = pose.Eye();
			const Vec3 along{std::cos(pitch), 0.0, std::sin(pitch)};
			constexpr double Least = 8.5, Near = 13.0, Far = 19.0; // below the line of sight: barrel, hand
			if (trace(eye, along, ahead) >= ahead)
			{
				const double gap = trace(eye + along * ahead, Vec3{0, 0, -1}, Far + 1.0);
				wanted = gap < Least ? 0.0 : (1.0 - Ramp(gap, Near, Far)) * (1.0 - Ramp(in.SpeedCmS, 60.0, 160.0));
			}
		}
		Below = MoveTowards(Below, wanted, (wanted > Below ? PeekTuning::TakeUpPerSecond : PeekTuning::LetGoPerSecond) * dt);
	}

	CornerEdge Edge, InSight;
	FrontEdge Front;
	int LastSide = 0;
	bool LastFound = false;
	double SinceEdge = 1.0;
	double Rest = 0.0;
	double Cant = 0.0;
	double Out = 0.0; // the eye past the gun's line; negative is behind cover
	double Below = 0.0;
	double HomeRoom = 1e6; // ahead of the gun where it goes back to
	bool LettingGo = false;
	bool Still = true, Reachable = false;
	bool Touched = false;
	bool Armed = true; // the next contact is a new one
};

/** Keeps the gun out of the wall on its way to an edge, at it and back. Fed once a frame, after CornerPeek. */
struct CornerCarry
{
	static constexpr double SeesCm = 260.0; // beyond the muzzle of a level gun

	double RoomCm = 1e6; // for the high ready
	bool AtEdge = false; // which it then takes calmly: nothing pushes the gun, it waits at the edge until it is up
	double BackCm = 0.0; // drawn straight back
	double DipDeg = 0.0; // and what the arms cannot take back, the muzzle does by pointing down

	/** In a leaned body the muzzle dips towards the wall that is leaned past. Turned to the right by this, it goes straight down. */
	double PlumbDeg(double leanDeg) const { return -DipDeg * std::sin(leanDeg * DegToRad); }

	/** How fast the body's own steps make the line of the barrel shorter, cm/s. Turning does that too, but it is no way into a wall. */
	static double Closing(const Vec3& velocity, const Vec3& along, const Vec3& wallNormal)
	{
		const double most = Length(velocity) * 1.5;
		return Clamp(-Dot(velocity, wallNormal) / std::max(-Dot(along, wallNormal), 0.2), 0.0, most);
	}

	/**
	 * A gun that is raised also goes back to the hip, and to the eye again once it is level. Beside a slanted wall there is
	 * more room at one of the two, and it would go to and fro between them for ever. So it is raised as soon as either has too
	 * little: what is free ahead of the gun when it moves to the right by the one shift or by the other.
	 */
	static double Narrowest(double freeCm, double oneShift, double otherShift, const Vec3& toTheRight, const Vec3& along, const Vec3& wallNormal)
	{
		const double less = Dot(wallNormal, toTheRight) / std::min(Dot(wallNormal, along), -0.4);
		return freeCm - std::max({oneShift * less, otherShift * less, 0.0});
	}

	/** The muzzle would end at reach ahead of the eye, and the line of the barrel is free for so much and gets shorter by closing. */
	void Update(const CornerPeek& corner, double reachCm, double freeCm, double closingCmS, double muzzleForwardCm, double dt)
	{
		Update(corner.Settled(), corner.Near(), corner.RoomFor(1e6), reachCm, freeCm, closingCmS, muzzleForwardCm, dt);
	}
	/** The same for a gun held elsewhere: whether it stays there, whether it is there or on its way, and the room where it goes back to. Ahead is for a gun past the closest wall: what is farther off only draws it back, on its way up or down too. */
	void Update(bool settled, bool near, double homeRoomCm, double reachCm, double freeCm, double closingCmS, double muzzleForwardCm, double dt, double aheadCm = 1e6)
	{
		constexpr double Most = 34.0, PerSecond = 25.0;
		// Who walks into a wall sees it coming, or the gun would have to be thrown up in front of it.
		constexpr double RaiseSeconds = 0.32;
		const double coming = freeCm - closingCmS * RaiseSeconds;
		// Not more than a gun needs to be level, or raising it again begins late.
		RoomCm = settled ? reachCm + 25.0 : Clamp(std::min(coming, homeRoomCm), 0.0, reachCm + 25.0);
		AtEdge = near;
		const double need = std::max(reachCm - (settled ? std::min(freeCm, aheadCm) : aheadCm), 0.0), back = std::min(need, Most);
		// Along the way of the muzzle, so that it is no faster while it dips.
		const double wanted = back + muzzleForwardCm * std::acos(Clamp(1.0 - (need - back) / muzzleForwardCm, 0.2, 1.0));
		const double most = PeekTuning::HandCmPerSecond * dt;
		Way += Clamp((wanted - Way) * (1.0 - std::exp(-PerSecond * dt)), -most, most);
		BackCm = std::min(Way, Most);
		DipDeg = -(Way - BackCm) / muzzleForwardCm * RadToDeg;
	}

private:
	double Way = 0.0;
};

/**
 * A lean carries a level gun sideways into the wall beside an edge. The hands keep it in the open, where it was free last,
 * until it is up or down, and then let it follow the body. So nobody has to throw it. Fed once a frame.
 */
class EdgeWait
{
public:
	/** Where the gun would be without this, to the right, whether a level gun has room there, and whether the gun is held short enough for that place. */
	void Update(double gunY, bool open, bool fits, double dt)
	{
		constexpr double Farthest = 52.0, BackPerSecond = 260.0;
		// In the frame in which the wall comes the gun has not been told of it yet.
		Holds = !open && (WasOpen || (Holds && !fits)) && std::fabs(Kept - gunY) < Farthest + 20.0;
		Plumb += ((Holds ? 1.0 : 0.0) - Plumb) * (1.0 - std::exp(-14.0 * dt));
		const double most = BackPerSecond * dt;
		const double clear = Kept < gunY ? -4.0 * Plumb : 4.0 * Plumb; // a raised gun swings in a little by itself
		Off = Holds ? Clamp(Kept - gunY + clear, -Farthest, Farthest) : Off - Clamp(Off * (1.0 - std::exp(-18.0 * dt)), -most, most);
		Off = !Holds && std::fabs(Off) < .02 ? 0.0 : Off;
		if (open)
		{
			Kept = gunY + Off;
		}
		WasOpen = open;
	}

	/** Added to the gun's place, cm to the right. */
	double AsideCm() const { return Off; }
	/**
	 * The gun's roll against the leaned body: while it waits it goes straight up or down beside the wall, not along the body into
	 * it. A lowered gun always hangs straight down, or its muzzle would still be behind the edge when the eye is long past it.
	 */
	double RollDeg(double leanDeg, double upDeg) const { return -leanDeg * std::max(Plumb, Ramp(-upDeg, 3.0, 22.0)); }
	bool Waiting() const { return Holds; }

private:
	double Off = 0.0, Kept = 0.0, Plumb = 0.0;
	bool Holds = false, WasOpen = false;
};

/**
 * How far down a gun is lowered follows from the room along the aim. That is not the room its muzzle finds down there: looking
 * up tips it forwards, and a lean beside a slanted wall takes it aside to where the wall is nearer. So it goes down more steeply
 * for who looks up, and is drawn back by what is still missing, measured at the muzzle itself. With a raised gun it is the
 * other way round. For who looks at the floor it goes
 * down less, or it would point at the own feet. Fed once a frame.
 */
class MuzzleRoom
{
public:
	static constexpr double FeelsFrom = 40.0; // this far behind the muzzle, along the aim

	/** UpDeg as WeaponMotion::UpDeg, less than 0 for a lowered gun. Elsewhere is 1 with the gun at an edge or over low cover, where others look after it. Free is a line trace along the aim from there, at least Length() long. */
	void Update(double upDeg, double viewPitchDeg, double elsewhere, double freeCm, double dt)
	{
		constexpr double Most = 18.0, Steepest = 80.0;
		Here = 1.0 - elsewhere;
		const double way = upDeg < 0.0 ? -1.0 : 1.0, far = Ramp(std::fabs(upDeg), 8.0, 50.0), over = std::min(Steepest + viewPitchDeg + upDeg, 0.0);
		Steeper = MoveTowards(Steeper, way * .7 * Clamp(-way * viewPitchDeg, 0.0, 40.0) * far - over, 200.0 * dt);
		const double need = std::fabs(upDeg) > 8.0 ? Clamp(FeelsFrom + BackCm() + Margin - freeCm, 0.0, Most) : 0.0;
		const double most = PeekTuning::HandCmPerSecond * dt;
		Back += Clamp((need - Back) * (1.0 - std::exp(-25.0 * dt)), -most, most);
		Back = need <= 0.0 && Back < .02 ? 0.0 : Back;
	}
	double Length() const { return FeelsFrom + BackCm() + Margin + 1.0; }

	double BackCm() const { return Back * Here; }
	double UpDeg() const { return Steeper * Here; }

private:
	static constexpr double Margin = 1.5;
	double Back = 0.0, Steeper = 0.0, Here = 1.0;
};

/** What LowReady goes by. Places are cm to the right in the body frame. */
struct ReadyInput
{
	FrontEdge Edge;           // CornerPeek::Closest
	double EyeY = 0.0;
	double HipY = 0.0;        // the barrel of a level gun at the hip
	double DrawnY = 0.0;      // where the gun really was in the last frame: on its way it is behind
	double OverFreeCm = 0.0;  // the same from LowReady::Over above the eye
	double EyeFreeCm = 1e6;   // along the line of sight, for a gun that is held under the eye
	double ReachCm = 80.0;    // where the muzzle of a level gun ends
	double LeanDeg = 0.0;
	double SpeedCmS = 0.0;
	bool Aiming = false;
	bool Firing = false;      // the finger is on the trigger
	bool Able = true;         // both hands free, and the gun is not on its way to an edge or over low cover
	bool AtEdge = false;      // the gun is at an edge, on its way or not back yet
	bool OverTop = false;     // the gun is over low cover or on its way
	bool Down = false;        // the gun is lowered as far as the room asks for
};

/**
 * How trained hands carry a gun near a wall, with no button and without ever going to an edge. While the line of sight ends
 * at the closest wall the muzzle stays down, even if the gun itself has room beside it. Once it is past that wall's edge,
 * whatever else is behind it, the gun comes half
 * way up under the eye and waits there, and aiming or firing brings it up at once. Fed once a frame, after CornerPeek.
 */
class LowReady
{
public:
	static constexpr double Over = 30.0;
	static constexpr double UpAt = .1, DownAt = -.4; // cm past the edge: at the edge itself, and a trembling hand does not make the gun nod
	static constexpr double BesideCm = 1.5;          // the barrel is held so far off it

	void Update(const ReadyInput& in, double dt)
	{
		const auto keep = [](bool was, double value, double yes, double no) { return value > (was ? no : yes); };
		const int side = in.Edge.Side;
		const double past = side * (in.EyeY - in.Edge.Y);
		// Who aims or fires on the way out has the gun up as the view opens. So it starts that much earlier, held out to just
		// past the edge, where there is room for it. Only the way counts and not the trembling of a hand.
		const bool wants = in.Able && (in.Aiming || in.Firing);
		Wanted = wants;
		const double pace = side != 0 && side == LastSide && dt > 0.0 && std::fabs(in.Edge.Y - EdgeY) < 8.0 ? Clamp((past - LastPast) / dt, -400.0, 400.0) : 0.0;
		Pace += (pace - Pace) * (1.0 - std::exp(-25.0 * dt));
		LastSide = side;
		LastPast = past;
		EdgeY = in.Edge.Y;
		GunY = in.Edge.GunY;
		const double lead = wants ? Clamp((Pace - 25.0) * .08 * (PeekTuning::RaiseFast - 1.0), 0.0, 16.0) : 0.0;
		const bool stays = Given > 0.0 && !Clear && !in.Down; // who stops short of the edge gets the gun down first, and then back in
		Lead = std::max(lead, stays ? Lead : MoveTowards(Lead, 0.0, 60.0 * dt));
		// By the place of the edge and not by the line alone, or a trembling hand would make the gun nod.
		// What is seen past the edge, the side of the block or a wall farther off, does not count: there the gun is up all the same, held shorter and away from it.
		// Nor does an edge of something that the line of sight passes far ahead of the muzzle.
		const bool open = in.EyeFreeCm >= in.ReachCm + (Clear ? 0.0 : 4.0);
		Clear = side == 0 || (open && (past < -3.0 || in.Edge.Depth >= in.ReachCm)) ? open : keep(Clear, past, UpAt - Lead, DownAt - Lead) && (in.EyeFreeCm >= in.ReachCm || (in.EyeFreeCm > in.Edge.Depth - 6.0 && past < (Clear ? 55.0 : 50.0)));
		Quick = wants && Clear && (side != 0 || Behind);
		// Who whips back behind an edge gets the gun down as fast, or it would be swept through what is there.
		const double flees = wants && !Clear && (side != 0 || Behind) ? Clamp(1.0 + (-Pace - 80.0) / 90.0, 1.0, 2.4) : 1.0;
		Drops = std::max(flees, MoveTowards(Drops, 1.0, 8.0 * dt));
		Given = MoveTowards(Given, Quick || stays ? 1.0 : 0.0, dt / .06);
		// Behind something low the muzzle has to come over the top, so there it goes up.
		Low = !in.OverTop && (in.EyeFreeCm >= in.ReachCm ? Low : in.OverFreeCm < in.ReachCm);
		Room = Clear ? 1e6 : side != 0 && past < BesideCm ? std::min(in.EyeFreeCm, in.Edge.Depth) : in.EyeFreeCm;
		// The hands may still be carrying it out from behind the edge when the eye is there already.
		QuickFor = Quick ? QuickFor + dt : 0.0;
		Room = Quick && side != 0 && QuickFor < .3 && side * (in.DrawnY - in.Edge.Y) < .3 ? in.Edge.Depth : Room;
		SinceEdge = side != 0 ? 0.0 : SinceEdge + dt;
		Behind = !Clear && side != 0 ? true : SinceEdge < .5 && Behind;
		Fired = in.Firing ? 0.0 : Fired + dt;
		// From the far hip it has to be brought in front of the eye. It only goes back there lowered, or where there is room for it.
		HipOut = side == 0 || keep(HipOut, side * (in.HipY - in.Edge.GunY), 6.0, 4.0);
		const bool under = in.Able && ((Clear && !HipOut) || (Under > .5 && !HipOut && !in.Down));
		Under = in.AtEdge ? Under : MoveTowards(Under, under ? 1.0 : 0.0, dt / .16 * Haste()); // it is carried to the edge from where it was
		Slow = keep(Slow, -in.SpeedCmS, -110.0, -170.0);
		Peeks = in.Able && Slow && side != 0 && Clear && past < 45.0 && (Peeks || Behind || in.LeanDeg * side > 5.0);
	}

	/** The line of sight ends at a wall no farther than this, 1e6 when it is free. */
	double RoomCm() const { return Room; }
	/** For GunInput::Low. */
	bool MuzzleDown() const { return Low; }
	/** 1 with the gun held in front of the eye and not at the hip. */
	double UnderEye() const { return Under * Under * (3.0 - 2.0 * Under); }
	/** So far below level it waits, with room to be level. */
	double WaitsDeg(bool aiming) const { return Peeks && !aiming && Fired > 1.2 ? PeekTuning::ReadyDeg.Now() : 0.0; }
	/** How much faster than usual the gun comes up, or goes down, for GunInput::Haste. */
	double Haste() const { return Quick ? PeekTuning::RaiseFast.Now() : Clear ? 1.0 : Drops; }
	/** Aiming or firing would bring it up from here. */
	bool Free() const { return Clear; }
	/** A gun that would be here, to the right, is held out by so much, to be past the edge ahead of the eye. */
	double OutCm(double gunY) const
	{
		const double most = LastSide * (GunY - EdgeY) > 0.0 ? 20.0 : 0.0;
		return LastSide * Given * std::max(Clamp(BesideCm - LastSide * (gunY - EdgeY), 0.0, std::max(Lead, Clear ? 8.0 : 0.0)), Clamp(BesideCm - LastSide * (gunY - GunY), 0.0, most));
	}
	/** The line of a barrel here, to the right, is past the closest wall. What it meets then only draws the gun back. */
	bool Past(double lineY) const { return Clear && Room >= 1e6 && Beyond(lineY); }
	/** The same while it is still on its way up or down. */
	bool Beyond(double lineY) const { return LastSide != 0 && LastSide * (lineY - EdgeY) > 0.0; }
	/** Aiming or firing. */
	bool Wants() const { return Wanted; }
	/** Hidden behind an edge that is in reach of the button. */
	bool Hidden() const { return SinceEdge <= 0.0 && !Clear; }

private:
	bool Clear = true, Behind = false, HipOut = true, Slow = true, Peeks = false, Low = true, Quick = false, Wanted = false;
	int LastSide = 0;
	double LastPast = 0.0, Pace = 0.0, Given = 0.0, Drops = 1.0, QuickFor = 0.0, Lead = 0.0, EdgeY = 0.0, GunY = 0.0;
	double Room = 1e6, SinceEdge = 10.0, Fired = 10.0, Under = 0.0;
};

/**
 * Behind cover lower than a standing man: how much of the crouch is left when somebody who aims comes up just far
 * enough to shoot over it, also while leaning, which lowers the head. 1 stays down.
 */
template <typename TraceFunction>
double CrouchToShootOver(double aimPitchDeg, double leanDeg, TraceFunction&& trace)
{
	constexpr double Ahead = 95.0;
	const double EyeOverTop = 10.0 + LeanPose{}.Eye().z - LeanPose{leanDeg, {}}.Eye().z; // the barrel is lower than the eye and has to clear it too
	const Vec3 down = LeanPose{0.0, Stance{1.0, 0.0}}.Eye(), up = LeanPose{0.0, Stance{}}.Eye();
	const double wall = trace(down - Vec3{0, 0, EyeOverTop}, Vec3{1, 0, 0}, Ahead);
	if (wall >= Ahead || aimPitchDeg > 40.0)
	{
		return 1.0;
	}
	const Vec3 over{down.x + wall + 3.0, 0.0, up.z};
	const double drop = trace(over, Vec3{0, 0, -1}, up.z - down.z + EyeOverTop);
	const double eyeZ = up.z - drop + EyeOverTop;
	if (drop < EyeOverTop || trace(down, Vec3{0, 0, 1}, eyeZ - down.z + 14.0) < eyeZ - down.z + 14.0)
	{
		return 1.0; // too high to look over, or no room for the head
	}
	if (trace({down.x, 0.0, eyeZ}, Vec3{1, 0, 0}, Ahead + 40.0) < Ahead + 40.0)
	{
		return 1.0;
	}
	return Clamp((up.z - eyeZ) / (up.z - down.z), 0.0, 1.0);
}

/**
 * The gun and shoulders have mass: they turn a moment later than the head and swing past it a little. The gun turns
 * about its own line of sight, so the sights and the bullet stay where the player points them.
 */
struct LeanWeight
{
	double TrailDeg = 0.0; // the gun's cant against the head's

	void Update(double leanDeg, double dt)
	{
		constexpr double Stiffness = 22.0, Damping = 0.55, Most = 7.0; // rad/s, share of critical, degrees
		TrailDeg -= leanDeg - LastLean;
		LastLean = leanDeg;
		const int steps = 1 + static_cast<int>(dt / 0.004);
		const double h = dt / steps;
		for (int i = 0; i < steps; ++i)
		{
			Speed += (-Stiffness * Stiffness * TrailDeg - 2.0 * Damping * Stiffness * Speed) * h;
			TrailDeg += Speed * h;
		}
		if (std::fabs(TrailDeg) > Most)
		{
			TrailDeg = std::copysign(Most, TrailDeg);
			Speed = Speed * TrailDeg > 0.0 ? 0.0 : Speed;
		}
	}
	/** The knock of metal on a wall. */
	void Knock(double degPerSec) { Speed += degPerSec; }

private:
	double LastLean = 0.0;
	double Speed = 0.0;
};

/** Lean by key: a body that has to be set moving and stopped again. */
struct KeyLean
{
	double DegPerSec = 0.0;

	/** The next angle on the way to the target. */
	double Step(double fromDeg, double toDeg, double fastest, double dt)
	{
		constexpr double Acceleration = 2400.0;
		const double left = toDeg - fromDeg;
		if (dt <= 0.0)
		{
			return fromDeg;
		}
		if (std::fabs(left) < 0.02 && std::fabs(DegPerSec) < 20.0)
		{
			DegPerSec = 0.0;
			return toDeg;
		}
		// The speed from which it can still stop at the target.
		const double most = std::min(std::sqrt(2.0 * Acceleration * std::fabs(left)), std::fabs(left) / dt);
		const double wanted = std::copysign(std::min(most, fastest), left);
		const double before = DegPerSec;
		DegPerSec = MoveTowards(before, wanted, Acceleration * dt);
		const bool braking = std::fabs(wanted) < std::fabs(before) && wanted * before > 0.0;
		DegPerSec = braking ? wanted : DegPerSec;
		const double next = fromDeg + DegPerSec * dt;
		return (toDeg - next) * left < 0.0 && before * left >= 0.0 ? toDeg : next;
	}
};
}
