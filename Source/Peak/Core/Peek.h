// Working a corner: where its edge is, resting the gun on it, and bringing the head round to the sights.
//
// The gun goes to the edge first and stays there. Leaning then moves the head, not the gun, until the eye is behind
// the sights with nothing but the eye, a shoulder and the gun showing. All of it follows from the lean angle and has
// no buttons and no steps, so the roll of the controller stays one continuous axis from cover to full view.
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
constexpr double GunHalfWidth = 4.0;   // with the hand on it
constexpr double BarrelHalfWidth = 0.8; // when the eye looks past the edge, the hand gives way and the sights come to the eye
constexpr double CantPerSecond = 12.0;
constexpr double JoinPerSecond = 8.0;
constexpr double AimBehindEdge = 0.35; // how far the gun is raised while the eye is still behind the edge: higher it only hides the view
constexpr double ReachCm = 32.0;       // how far beside the eye the arms still hold a gun
constexpr double RoundReachCm = 45.0;  // and with the head left behind on purpose, for a gun that fires round the corner
constexpr double TakeUpPerSecond = 7.0;
constexpr double LetGoPerSecond = 16.0;
constexpr double HandCmPerSecond = 300.0; // the fastest that arms swing four kilograms sideways and stop them again
constexpr double HipSide = 14.0;         // the gun at the hip, beside the eye on the side of the hand that has it
constexpr double SteadyCm = 4.0;       // past the edge the hand still steadies the gun on it, this far fully
constexpr double LetGoCm = 13.0;       // and from here on not at all
constexpr double WatchCm = 20.0;       // the edge is kept in mind for this long, so that the gun is out of the wall when a fast lean comes back
constexpr double RestedSway = 0.3;     // what is left of the sway and the kick with the gun rested
constexpr double RestedKick = 0.6;
constexpr double BlindSway = 3.0;      // and with the gun held out at arm's length, unseen
inline Tuned BlindKick{"Corners", "Gun jumps", 4.5, 1.0, 8.0, .1, "x", "The kick of a long gun that is held out with no shoulder behind it, against the usual."};
/** A pistol never has a shoulder behind it, so holding it out changes less. */
inline double KickHeldOut(bool stock) { return stock ? BlindKick.Now() : Lerp(1.0, BlindKick, .3); }
constexpr double BlindSpreadDeg = 1.6;
constexpr double SightsAtCm = 10.0;    // this close to the gun the eye goes behind the sights by itself
constexpr double FollowCmPerSecond = 250.0;
constexpr double SightsLeanDeg = 6.0;  // in a lean of at least this much
constexpr double UprightDeg = 3.5;     // and it leaves them when the body is about upright again
}

/** The free side of a wall that ends somewhere in front. */
struct CornerEdge
{
	int Side = 0;       // the way to lean to see past it: 1 right, -1 left, 0 there is none
	double Y = 0.0;     // where the view gets free
	double Depth = 0.0; // how far in front of the upright eye the wall is, along the aim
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
 * Looks for the edges of the walls in front. Trace(from, direction, length) gives the free distance in the body frame.
 * The lines run along the aim, so a free one is a line that the barrel can take.
 */
template <typename TraceFunction>
CornerEdge FindCorner(const PeekInput& in, int previousSide, TraceFunction&& trace)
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
		if (in.CanRest && (in.Aiming || in.Round || Sights || std::fabs(in.LeanDeg) > 2.0 || Edge.Side != 0 || GunBehindWall(in, trace)))
		{
			found = FindCorner(in, LastSide, trace);
		}
		LastSide = found.Side != 0 ? found.Side : LastSide;
		LastFound = found.Side != 0;
		InSight = found;
		const double eye = EyeSide(in.LeanDeg, in.Posture);
		PutSightsUp(in, found, eye);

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
		// A gun on the side of the corner is out as soon as the eye is. From the other shoulder it has to be brought.
		SeesPast = Edge.Side * in.HandSide < 0.0 && keep(SeesPast, Edge.Side * (Edge.Y - eye), 0.0, 1.5);
		Meant = in.Aiming || in.Round || Sights || SeesPast || keep(Meant, -in.LeanDeg * Edge.Side, -5.0, -3.0);
		const double carried = HipSide * std::max(-Edge.Side * in.HandSide, 0.0); // a gun at the far hip comes past the edge that much later
		Still = keep(Still, in.SpeedCmS, 110.0, 170.0);
		const double arms = in.Round ? RoundReachCm : ReachCm;
		Reachable = keep(Reachable, -out, arms - 4.0, arms - 1.0) && keep(Reachable, out, WatchCm + carried, WatchCm + carried + 2.0);
		const double wanted = found.Side != 0 && Meant && Still && Reachable ? 1.0 : 0.0;
		// The sights are of use from where the eye looks past the edge.
		const double past = Edge.Side * (eye - Edge.Y);
		Joined = Edge.Side != 0 && (in.Aiming || Sights) && past > (Joined ? -2.5 : 0.8);
		Join = MoveTowards(Join, Joined ? 1.0 : 0.0, JoinPerSecond * dt);
		// In a lean the barrel hangs under the sights towards the wall, 3 cm at 27 degrees. Close to the edge the gun is held
		// more upright than the head, as much as it takes. It turns about the line of sight, so the aim does not notice.
		const double towards = std::max(in.LeanDeg * Edge.Side, 0.0), height = std::max(in.SightHeightCm, 1.0);
		const double bears = std::asin(Clamp((past - BarrelHalfWidth - 0.3) / height, 0.0, 1.0)) * RadToDeg;
		Cant += ((Joined ? -Edge.Side * std::max(towards - bears, 0.0) : 0.0) - Cant) * (1.0 - std::exp(-CantPerSecond * dt));
		Narrow = BarrelHalfWidth + height * std::sin(std::max(towards + Cant * Edge.Side, 0.0) * DegToRad);
		// Behind the wall there is only room for a raised gun. So it goes to an edge raised and is levelled there, and to
		// come back it is raised first.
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
			const double way = std::fabs(GunLine() - eye) + HipSide; // Smooth() is half as fast again in the middle
			Rest = MoveTowards(Rest, wanted, std::min(wanted > Rest ? TakeUpPerSecond : LetGoPerSecond, HandCmPerSecond / (1.5 * way)) * dt);
		}
		Touched = Armed && Rest > 0.6;
		Armed = !Touched && (Armed || Rest < 0.1);
		if (Rest <= 0.0)
		{
			Edge = {};
			Out = Join = 0.0;
			Joined = false;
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
		const double off = GunLine() - gunY;
		const double hold = Smooth(Rest) * (off * Edge.Side > 0.0 ? 1.0 : Ahead());
		return Clamp(off * hold, -PeekTuning::ReachCm - 25.0, PeekTuning::ReachCm + 25.0);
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
	/** The lean has brought the eye to the sights, so the gun is aimed without the aim button. */
	bool OnSights() const { return Sights; }
	/** The gun's roll against the head's, in degrees, about the line of sight. */
	double CantDeg() const { return Cant; }
	/** How far aiming may raise the gun, 0 to 1. With the head still behind the edge there is nothing to look at through the sights. */
	double AimLimit() const { return Edge.Side != 0 && Rest > 0.0 && !Joined ? PeekTuning::AimBehindEdge : 1.0; }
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
	/** Where it is now. */
	double GunLine() const { return Edge.Y + Edge.Side * Lerp(PeekTuning::GunHalfWidth, std::min(Narrow, PeekTuning::GunHalfWidth), Smooth(Join)); }
	/** 1 while the head is behind the gun's line, 0 when it has come round and carries the gun. */
	double Ahead() const { return (1.0 - Ramp(Out, -2.0, 3.0)) * (1.0 - Smooth(Join)); }

	/**
	 * Roll alone is enough: when the head comes round, it is behind the sights. Only the place and the angle decide, so
	 * a fast lean ends as a slow one does. They stay up until the body is upright or back behind the edge, or walks off.
	 */
	void PutSightsUp(const PeekInput& in, const CornerEdge& found, double eye)
	{
		using namespace PeekTuning;
		if (!in.CanRest || in.SpeedCmS > 150.0 || in.LeanDeg * SightsSide < UprightDeg)
		{
			Sights = false;
		}
		if (found.Side == 0 || in.LeanDeg * found.Side < (Sights ? UprightDeg : SightsLeanDeg) || !in.CanRest || (!Sights && in.SpeedCmS > 110.0))
		{
			return;
		}
		const double line = found.Y + found.Side * GunHalfWidth;
		const double out = found.Side * (eye - line), upright = -found.Side * line;
		if (Sights && found.Side == SightsSide)
		{
			Sights = out > -SightsAtCm - 4.0;
		}
		else if (!Sights && out > -SightsAtCm && upright < 12.0) // not for somebody who stood in the open already
		{
			Sights = true;
			SightsSide = found.Side;
		}
	}

	/** The eye looks past an edge and the gun at the hip does not. Two lines, so that nobody pays for a corner search who stands nowhere near one. */
	template <typename TraceFunction>
	static bool GunBehindWall(const PeekInput& in, TraceFunction&& trace)
	{
		const double pitch = in.AimPitchDeg * DegToRad, reach = in.GunForwardCm + in.MuzzleForwardCm;
		const Vec3 along{std::cos(pitch), 0.0, std::sin(pitch)}, eye = LeanPose{in.LeanDeg, in.Posture}.Eye() - Vec3{0, 0, PeekTuning::BelowEye};
		return trace(eye + Vec3{0, PeekTuning::HipSide * in.HandSide, 0}, along, reach) < reach && trace(eye, along, reach) >= reach;
	}

	template <typename TraceFunction>
	void FeelBelow(const PeekInput& in, double dt, TraceFunction&& trace)
	{
		double wanted = 0.0;
		if (in.CanRest && (in.Aiming || Sights))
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
	int LastSide = 0;
	bool LastFound = false;
	double SinceEdge = 1.0;
	int SightsSide = 0;
	double Rest = 0.0;
	double Join = 0.0; // 1 with the sights at the eye
	double Cant = 0.0;
	double Narrow = PeekTuning::GunHalfWidth; // what the barrel needs between the sights and the edge
	double Out = 0.0; // the eye past the gun's line; negative is behind cover
	double Below = 0.0;
	double HomeRoom = 1e6; // ahead of the gun where it goes back to
	bool LettingGo = false;
	bool Meant = false, Still = true, Reachable = false;
	bool SeesPast = false;
	bool Joined = false;
	bool Sights = false;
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
	/** The same for a gun held elsewhere: whether it stays there, whether it is there or on its way, and the room where it goes back to. */
	void Update(bool settled, bool near, double homeRoomCm, double reachCm, double freeCm, double closingCmS, double muzzleForwardCm, double dt)
	{
		constexpr double Most = 34.0, PerSecond = 25.0;
		// Who walks into a wall sees it coming, or the gun would have to be thrown up in front of it.
		constexpr double RaiseSeconds = 0.32;
		const double coming = freeCm - closingCmS * RaiseSeconds;
		// Not more than a gun needs to be level, or raising it again begins late.
		RoomCm = settled ? reachCm + 25.0 : Clamp(std::min(coming, homeRoomCm), 0.0, reachCm + 25.0);
		AtEdge = near;
		const double need = settled ? std::max(reachCm - freeCm, 0.0) : 0.0, back = std::min(need, Most);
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
 * until it is up, and then let it follow the body. So nobody has to throw it up. Fed once a frame.
 */
class EdgeWait
{
public:
	/** Where the gun would be without this, to the right, whether a level gun has room there, and whether the gun is held short enough for that place. */
	void Update(double gunY, bool open, bool fits, double dt)
	{
		constexpr double Farthest = 34.0, BackPerSecond = 260.0;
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
	/** The gun's roll against the leaned body: while it waits it goes straight up beside the wall, not along the body into it. */
	double RollDeg(double leanDeg) const { return -leanDeg * Plumb; }
	bool Waiting() const { return Holds; }

private:
	double Off = 0.0, Kept = 0.0, Plumb = 0.0;
	bool Holds = false, WasOpen = false;
};

/**
 * How far up a gun is raised follows from the room along the aim. That is not the room its muzzle finds up there: looking down
 * tips it forwards, and a lean beside a slanted wall takes it aside to where the wall is nearer. So it goes up more steeply
 * for who looks down, and is drawn back by what is still missing, measured at the muzzle itself. Fed once a frame.
 */
class MuzzleRoom
{
public:
	static constexpr double FeelsFrom = 40.0; // this far behind the muzzle, along the aim

	/** UpDeg as WeaponMotion::UpDeg. Elsewhere is 1 with the gun at an edge or over low cover, where others look after it. Free is a line trace along the aim from there, at least Length() long. */
	void Update(double upDeg, double viewPitchDeg, double elsewhere, double freeCm, double dt)
	{
		constexpr double Most = 18.0;
		Here = 1.0 - elsewhere;
		const double up = Ramp(upDeg, 8.0, 50.0);
		Steeper = MoveTowards(Steeper, .7 * Clamp(-viewPitchDeg, 0.0, 40.0) * up, 200.0 * dt);
		const double need = upDeg > 8.0 ? Clamp(FeelsFrom + BackCm() + Margin - freeCm, 0.0, Most) : 0.0;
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
