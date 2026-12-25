// Shooting round a corner with the head hidden. The body leans to the edge and stays there, the picture stands still, and what
// turned the view before now turns the hand with the gun: the controller is the hand, in all three axes.
//
// One rule decides who is steered: a gun that is out round the corner has the controller, and at any other time the eyes have it.
// So aiming, a reload, a wound or walking off give the view back at once, from where it stood, and a button still held takes the
// gun out again afterwards.
//
// On the way in and out nothing jumps: turning is counted from where each of them stands, and a lean that the hands meanwhile
// changed is caught up with by the body in a quarter of a second.
//
// Behind something low the same button means over the top: the body ducks, or comes up a little, until the head is just hidden,
// and the hands lift the gun over it. Who leans to a side means that side, so roll decides between the two.
#pragma once

#include "LowCover.h"
#include "Peek.h"
#include "Tuning.h"

namespace PeakCore
{
namespace CornerTuning
{
inline TunedChoice Start{"Corners", "Shoot round corners", 0, {"Hold the button", "By itself at a corner"}, "What starts it. Aiming always ends it."};
inline Tuned HandSpeed{"Corners", "Hand turns", .6, .1, 2.0, .05, "x", "How fast the hand turns there, against the view."};
inline TunedChoice WristRoll{"Corners", "Roll turns", 0, {"The wrist and the gun", "Nothing"}, "What rolling the controller does there. The body stays as it leaned."};
inline Tuned MostRoll{"Corners", "Wrist rolls", 40.0, 0.0, 80.0, 5.0, "\xC2\xB0", "At most, to each side."};
inline Tuned MostOut{"Corners", "Hand turns away", 35.0, 5.0, 80.0, 1.0, "\xC2\xB0", "At most, away from the wall."};
inline Tuned MostIn{"Corners", "Hand turns in", 45.0, 5.0, 80.0, 1.0, "\xC2\xB0", "At most, back across the corner. A long gun gets less far, because its barrel meets the wall."};
inline Tuned MostUp{"Corners", "Hand turns up", 35.0, 5.0, 80.0, 1.0, "\xC2\xB0", "At most, up or down."};
inline Tuned Reach{"Corners", "Arm reaches past", 22.0, 0.0, 45.0, 1.0, "cm", "How far the gun may come out past the edge, so that its barrel clears the wall when it turns in."};
inline Tuned HideCm{"Corners", "Head stays back", 18.0, 12.0, 30.0, 1.0, "cm", "The least from the eye to the gun at the edge."};
inline Tuned LeanSpeed{"Corners", "Body moves", 160.0, 40.0, 400.0, 10.0, "\xC2\xB0/s", "At most, on the way to the corner and back to the controller's lean."};
inline Tuned HandBack{"Corners", "Hand comes back", .07, .02, .4, .01, "s", "How soon the gun looks where the eyes do again, two thirds of the way."};
}

struct CornerShotInput
{
	bool Held = false;        // the button for it
	bool Aiming = false;
	bool Able = true;         // PeekInput::CanRest
	CornerEdge Edge;          // CornerPeek::Seen
	double Blind = 0.0;       // CornerPeek::Blind
	double SpeedCmS = 0.0;
	double RollDeg = 0.0;     // the lean that the player's hands ask for
	double LeanDeg = 0.0;     // and the one the body has
	double MostLeanDeg = LeanPose::FullLeanDeg;
	Stance Posture;
	double MuzzleForwardCm = 46.0; // from the grip
	// For low cover, see LowCoverInput
	WeaponId Gun = WeaponId::M4A1;
	double OwnCrouch = 0.0;
	bool CanRise = true;
	double ViewPitchDeg = 0.0;
	double GunForwardCm = 30.0;
	double GunSideCm = 13.0;
	double GunRoomCm = 0.0;
};

class CornerShot
{
public:
	/** Fed once a frame after CornerPeek. Trace as in FindCorner, for low cover. */
	template <typename TraceFunction>
	void Update(const CornerShotInput& in, double dt, TraceFunction&& trace)
	{
		using namespace CornerTuning;
		LowCoverInput low;
		low.Gun = in.Gun;
		low.LeanDeg = in.LeanDeg;
		low.Posture = in.Posture;
		low.OwnCrouch = in.OwnCrouch;
		low.CanRise = in.CanRise;
		low.ViewPitchDeg = in.ViewPitchDeg;
		low.GunForwardCm = in.GunForwardCm;
		low.GunSideCm = in.GunSideCm;
		low.GunRoomCm = in.GunRoomCm;
		CoverTop top;
		if (CoverTuning::Over && in.Held && in.Able && !in.Aiming && (Over || !On) && in.SpeedCmS < 170.0)
		{
			top = FindTop(in.LeanDeg, in.Posture, trace);
		}
		double crouch = 0.0;
		const bool hides = top.Found && LowCover::Hides(top, low, crouch);
		SinceTop = hides ? 0.0 : SinceTop + dt;
		const bool byItself = Start == 1;
		const double turning = dt > 0.0 ? std::fabs(in.LeanDeg - LastLean) / dt : 0.0;
		LastLean = in.LeanDeg;
		SinceSeen = in.Edge.Side != 0 && (!On || in.Edge.Side == Edge.Side) ? 0.0 : SinceSeen + dt;
		const bool may = in.Able && !in.Aiming && in.SpeedCmS < (On ? 170.0 : 110.0);
		if (On)
		{
			// By itself it ends as it came, by rolling. A little is allowed, because no hand turns without it.
			On = Over ? may && in.Held && SinceTop < .25 && CoverTuning::Over : may && SinceSeen < .25 && (byItself ? std::fabs(in.RollDeg - RollAt) < 6.0 : in.Held);
			Rested = 0.0;
		}
		else
		{
			Rested = byItself && may && in.Blind > .5 && turning < 60.0 && std::fabs(Lag) < .5 ? Rested + dt : 0.0;
			const bool aside = in.Edge.Side != 0 && in.LeanDeg * in.Edge.Side > 4.0; // leans to an edge and so means that one
			if (may && hides && !aside)
			{
				On = Over = true;
				RollAt = in.RollDeg;
				GivenDeg = GoalDeg = in.LeanDeg;
			}
			else if (may && in.Edge.Side != 0 && (byItself ? Rested >= .12 : in.Held) && Behind(in, in.LeanDeg, GoalDeg))
			{
				On = true;
				Over = false;
				Edge = in.Edge;
				RollAt = in.RollDeg;
				GivenDeg = in.LeanDeg;
			}
		}
		if (On && !Over)
		{
			// The edge is felt for anew in each frame and the picture must not tremble with that. Only somebody who moves leans anew.
			const double out = Edge.Side * (EyeSide(GoalDeg, in.Posture) - Line(in.Edge.Side == Edge.Side ? in.Edge : Edge));
			if (in.Edge.Side == Edge.Side && (out > 5.0 - HideCm || out < -Farthest - 3.0))
			{
				Edge = in.Edge;
				double anew = GoalDeg;
				On = Behind(in, GoalDeg, anew);
				GoalDeg = anew;
			}
		}
		if (On)
		{
			GivenDeg += Eased(GoalDeg - GivenDeg, dt);
			Lag = GivenDeg - in.RollDeg;
			const double inward = MostInward(in.MuzzleForwardCm), left = Over ? MostIn.Now() : Edge.Side > 0 ? inward : MostOut.Now(), right = Over ? MostIn.Now() : Edge.Side > 0 ? MostOut.Now() : inward;
			Yaw = Clamp(Yaw, -left, right);
			Pitch = Clamp(Pitch, -MostUp, MostUp);
			const double roll = WristRoll == 0 ? Clamp(in.RollDeg - RollAt, -MostRoll, MostRoll) : 0.0;
			Roll += (roll - Roll) * (1.0 - std::exp(-40.0 * dt));
			// A barrel that turns in is held farther out, by as much as its muzzle would be in the wall.
			const double need = in.MuzzleForwardCm * std::sin(std::max(-Yaw * Edge.Side, 0.0) * DegToRad) - Clearance;
			Past = Over ? 0.0 : Clamp(need, 0.0, Reach) * Edge.Side;
		}
		else
		{
			Lag -= Eased(Lag, dt);
			Lag = std::fabs(Lag) < .05 ? 0.0 : Lag;
			GivenDeg = in.RollDeg + Lag;
			const double kept = Low.Waits() ? 1.0 : std::exp(-dt / HandBack); // turned back with the view that early it would dip into the cover
			Yaw *= kept;
			Pitch *= kept;
			Roll *= kept;
			Past *= kept;
		}
		double down = Down(in);
		if (On && Over)
		{
			// The view may look down at what hides the head. The barrel only goes so low that it stays clear of the top.
			const double most = CoverTuning::Reach + CoverTuning::HandRoom - PeekTuning::BarrelHalfWidth, steepest = std::asin(Clamp(most / std::max(in.MuzzleForwardCm, 1.0), 0.0, 1.0)) * RadToDeg;
			const double over = std::asin(Clamp(down, -1.0, 1.0)) * RadToDeg - std::min(steepest, MostUp.Now());
			Pitch += Clamp(over, 0.0, 300.0 * dt);
			down = Down(in);
		}
		low.Wanted = On && Over;
		Low.Update(low, hides ? top : KeptTop, down * in.MuzzleForwardCm, dt, trace);
		KeptTop = hides ? top : KeptTop;
	}

	/** What would have turned the view, in degrees of the view, right and up. */
	void Turn(double yaw, double pitch) { Kick(yaw * CornerTuning::HandSpeed, pitch * CornerTuning::HandSpeed); }
	/** The gun turned in the hand by itself. */
	void Kick(double yaw, double pitch)
	{
		if (On)
		{
			Yaw += yaw;
			Pitch += pitch;
		}
	}
	void Reset() { *this = CornerShot(); }

	/** The controller has the hand, and the picture stands still. */
	bool Steers() const { return On; }
	/** The lean for the body: what the hands ask for, except here and for a moment afterwards. */
	double LeanDeg() const { return GivenDeg; }
	/** The hand against the view. */
	double YawDeg() const { return Yaw; }
	double PitchDeg() const { return Pitch; }
	double RollDeg() const { return Roll; }
	/** How far the gun is held out past the edge for that, cm to the right. */
	double PastCm() const { return Past; }

	/** It goes over the top of something low, not round an edge. */
	bool OverTop() const { return On && Over; }
	/** What the body and the hands do for that. */
	const LowCover& Top() const { return Low; }

	/** The most a barrel this long can be turned towards the wall. */
	static double MostInward(double muzzleForwardCm)
	{
		return std::min(CornerTuning::MostIn.Now(), std::asin(Clamp((CornerTuning::Reach + Clearance) / std::max(muzzleForwardCm, 1.0), 0.0, 1.0)) * RadToDeg);
	}

private:
	static constexpr double Clearance = PeekTuning::GunHalfWidth - PeekTuning::BarrelHalfWidth;
	static constexpr double Farthest = PeekTuning::RoundReachCm - 5.0; // what the arms do gladly

	static double Line(const CornerEdge& edge) { return edge.Y + edge.Side * PeekTuning::GunHalfWidth; }
	static double Eased(double left, double dt)
	{
		const double step = std::fabs(left) < .03 ? left : left * (1.0 - std::exp(-14.0 * dt)); // and then it stands still
		return Clamp(step, -CornerTuning::LeanSpeed * dt, CornerTuning::LeanSpeed * dt);
	}

	/** The lean nearest to this one with the head hidden and the edge in reach of the arms. False when there is none. */
	static bool Behind(const CornerShotInput& in, double leanDeg, double& found)
	{
		const double line = Line(in.Edge), side = in.Edge.Side;
		const double out = side * (EyeSide(leanDeg, in.Posture) - line);
		const double wanted = Clamp(out, -Farthest, -CornerTuning::HideCm);
		if (out == wanted)
		{
			found = leanDeg;
			return true;
		}
		const double at = line + side * wanted;
		double low = -in.MostLeanDeg, high = in.MostLeanDeg;
		if (at < EyeSide(low, in.Posture) || at > EyeSide(high, in.Posture))
		{
			return false;
		}
		for (int step = 0; step < 24; ++step)
		{
			const double middle = (low + high) * .5;
			(EyeSide(middle, in.Posture) < at ? low : high) = middle;
		}
		found = low;
		return true;
	}

	/** How much the barrel goes down on its way forwards, 0 level, 1 straight down. */
	double Down(const CornerShotInput& in) const
	{
		return -TurnedFrame({}, {in.ViewPitchDeg, 0.0, in.LeanDeg}).Turn(TurnedFrame({}, {Pitch, Yaw, 0.0}).X).z;
	}

	bool On = false, Over = false;
	LowCover Low;
	CoverTop KeptTop;
	double SinceTop = 1.0;
	CornerEdge Edge;
	double SinceSeen = 1.0, Rested = 0.0;
	double RollAt = 0.0, LastLean = 0.0;
	double GoalDeg = 0.0, GivenDeg = 0.0, Lag = 0.0;
	double Yaw = 0.0, Pitch = 0.0, Roll = 0.0, Past = 0.0;
};
}
