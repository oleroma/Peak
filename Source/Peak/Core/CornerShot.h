// Shooting round a corner with the head hidden. The body leans to the edge and stays there, the picture stands still, and what
// turned the view before now turns the hand with the gun: the controller is the hand, in all three axes.
//
// One rule decides who is steered: a gun that is out round the corner has the controller, and at any other time the eyes have it.
// So aiming, a reload, a wound or walking off give the view back at once, from where it stood, and a button still held takes the
// gun out again afterwards.
//
// On the way in and out nothing jumps: turning is counted from where each of them stands, and a lean that the hands meanwhile
// changed is caught up with by the body in a quarter of a second.
#pragma once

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
};

class CornerShot
{
public:
	/** Fed once a frame after CornerPeek. */
	void Update(const CornerShotInput& in, double dt)
	{
		using namespace CornerTuning;
		const bool byItself = Start == 1;
		const double turning = dt > 0.0 ? std::fabs(in.LeanDeg - LastLean) / dt : 0.0;
		LastLean = in.LeanDeg;
		SinceSeen = in.Edge.Side != 0 && (!On || in.Edge.Side == Edge.Side) ? 0.0 : SinceSeen + dt;
		const bool may = in.Able && !in.Aiming && in.SpeedCmS < (On ? 170.0 : 110.0);
		if (On)
		{
			// By itself it ends as it came, by rolling. A little is allowed, because no hand turns without it.
			On = may && SinceSeen < .25 && (byItself ? std::fabs(in.RollDeg - RollAt) < 6.0 : in.Held);
			Rested = 0.0;
		}
		else
		{
			Rested = byItself && may && in.Blind > .5 && turning < 60.0 && std::fabs(Lag) < .5 ? Rested + dt : 0.0;
			if (may && in.Edge.Side != 0 && (byItself ? Rested >= .12 : in.Held) && Behind(in, in.LeanDeg, GoalDeg))
			{
				On = true;
				Edge = in.Edge;
				RollAt = in.RollDeg;
				GivenDeg = in.LeanDeg;
			}
		}
		if (On)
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
			const double inward = MostInward(in.MuzzleForwardCm), left = Edge.Side > 0 ? inward : MostOut.Now(), right = Edge.Side > 0 ? MostOut.Now() : inward;
			Yaw = Clamp(Yaw, -left, right);
			Pitch = Clamp(Pitch, -MostUp, MostUp);
			const double roll = WristRoll == 0 ? Clamp(in.RollDeg - RollAt, -MostRoll, MostRoll) : 0.0;
			Roll += (roll - Roll) * (1.0 - std::exp(-40.0 * dt));
			// A barrel that turns in is held farther out, by as much as its muzzle would be in the wall.
			const double need = in.MuzzleForwardCm * std::sin(std::max(-Yaw * Edge.Side, 0.0) * DegToRad) - Clearance;
			Past = Clamp(need, 0.0, Reach) * Edge.Side;
		}
		else
		{
			Lag -= Eased(Lag, dt);
			Lag = std::fabs(Lag) < .05 ? 0.0 : Lag;
			GivenDeg = in.RollDeg + Lag;
			const double kept = std::exp(-dt / HandBack);
			Yaw *= kept;
			Pitch *= kept;
			Roll *= kept;
			Past *= kept;
		}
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

	bool On = false;
	CornerEdge Edge;
	double SinceSeen = 1.0, Rested = 0.0;
	double RollAt = 0.0, LastLean = 0.0;
	double GoalDeg = 0.0, GivenDeg = 0.0, Lag = 0.0;
	double Yaw = 0.0, Pitch = 0.0, Roll = 0.0, Past = 0.0;
};
}
