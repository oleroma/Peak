// Firing over low cover with the head behind it: where its top is, how far the body goes down or comes up for that, and how the
// hands lift the gun onto it. Which of the two ways a held button means, and who steers what, is decided in CornerShot.h.
//
// As at the edge of a wall the gun is raised, muzzle up, before it moves, is levelled when it is over the top, and is raised
// again before it comes back, so the barrel is never in what one hides behind.
//
// Body frame as in Lean.h, centimetres.
#pragma once

#include "Peek.h"
#include "Tuning.h"
#include "WeaponMotion.h"

namespace PeakCore
{
namespace CoverTuning
{
inline TunedSwitch Over{"Corners", "Shoot over low cover", true, "The same button behind something low: head down, gun over the top."};
inline Tuned HideCm{"Corners", "Eyes stay under", 10.0, 6.0, 25.0, 1.0, "cm", "The least from the top of low cover down to the eyes."};
inline Tuned Reach{"Corners", "Arms lift past", 8.0, 0.0, 25.0, 1.0, "cm", "How much higher the gun may go, so that its barrel clears the top when it turns down."};
inline Tuned DuckSpeed{"Corners", "Body ducks", 170.0, 60.0, 400.0, 10.0, "cm/s", "At most, on the way down behind low cover and up again."};
constexpr double DeepestCrouch = 1.45; // as in Stance::Crouch: sitting on the heels, eyes at 95 cm
constexpr double FarthestUnder = 14.0; // the eyes under the top: from any lower the arms do not get the gun over it
constexpr double HandRoom = 8.5;       // from the top to the middle of the barrel, with the hand under it
constexpr double AheadCm = 85.0;       // how far off it may be, from the middle of the body
constexpr double Opening = 24.0;       // and what has to be free above it
constexpr double MostBack = 16.0;      // how much nearer than at the hip the gun is held, so that its magazine stays on this side
}

struct CoverTop
{
	bool Found = false;
	double Height = 0.0;
	double Ahead = 0.0; // its front, from the middle of the body
};

/** Looks for something in front that ends below a standing eye with room for a gun above it. The lines are level, whatever the view does. */
template <typename TraceFunction>
CoverTop FindTop(double leanDeg, const Stance& posture, TraceFunction&& trace)
{
	using namespace CoverTuning;
	constexpr double Step = 6.0, Lowest = 60.0;
	constexpr int Lanes = 25;
	const Vec3 eye = LeanPose{leanDeg, posture}.Eye();
	const auto free = [&](double z) { return trace({eye.x, eye.y, z}, Vec3{1, 0, 0}, AheadCm + 30.0); };
	const double farthest = AheadCm - eye.x;
	double below = free(Lowest);
	for (int i = 1; i < Lanes; ++i)
	{
		const double z = Lowest + i * Step, here = free(z);
		if (below > farthest || here < below + PeekTuning::LeastStep)
		{
			below = here;
			continue;
		}
		double shut = z - Step, open = z, wall = below;
		for (int half = 0; half < 6; ++half)
		{
			const double middle = (shut + open) * .5, there = free(middle);
			const bool blocked = there < wall + PeekTuning::LeastStep;
			(blocked ? shut : open) = middle;
			wall = blocked ? there : wall;
		}
		bool room = true;
		for (double up = open + Step; up <= open + Opening && room; up += Step)
		{
			room = free(up) >= wall + PeekTuning::LeastStep;
		}
		if (room)
		{
			return {true, open, eye.x + wall};
		}
		below = here;
	}
	return {};
}

/** How far ahead of the grip the magazine comes, cm. */
inline double MagazineAhead(WeaponId id)
{
	return id == WeaponId::AKM ? 17.7 : id == WeaponId::Glock17 ? 2.0 : id == WeaponId::M870 ? 6.0 : 11.8;
}

struct LowCoverInput
{
	bool Wanted = false;     // the gun goes over the top or stays there
	WeaponId Gun = WeaponId::M4A1;
	double LeanDeg = 0.0;
	Stance Posture;          // as it is in this moment, duck and all
	double OwnCrouch = 0.0;  // without the duck
	bool CanRise = true;     // from a crouch
	double ViewPitchDeg = 0.0;
	double GunForwardCm = 30.0; // PeekInput
	double GunSideCm = 13.0;
	double GunRoomCm = 0.0;
	bool MuzzleDown = false; // it has to come up before the gun goes over the top
};

class LowCover
{
public:
	/** The crouch that hides the head behind it with the gun still in reach of the arms. False when there is none. */
	static bool Hides(const CoverTop& top, const LowCoverInput& in, double& crouch)
	{
		using namespace CoverTuning;
		const auto eye = [&](double c) { return LeanPose{in.LeanDeg, Stance{c, in.Posture.Down}}.Eye().z; };
		const double now = eye(in.OwnCrouch), wanted = Clamp(now, top.Height - FarthestUnder, top.Height - HideCm);
		crouch = in.OwnCrouch;
		if (!top.Found || std::fabs(wanted - now) < .1)
		{
			return top.Found;
		}
		const double drop = eye(0.0) - eye(1.0);
		if (drop < 5.0)
		{
			return false; // sits on the floor
		}
		crouch = (eye(0.0) - wanted) / drop;
		return crouch <= DeepestCrouch && crouch >= (in.CanRise ? 0.0 : in.OwnCrouch);
	}

	/** Fed once a frame. DownCm is by how much the barrel goes down from the grip to the muzzle, cm. */
	template <typename TraceFunction>
	void Update(const LowCoverInput& in, const CoverTop& top, double downCm, double dt, TraceFunction&& trace)
	{
		using namespace CoverTuning;
		if (in.Wanted)
		{
			// Felt for anew in each frame, and the picture must not tremble with that.
			if (!Was || std::fabs(top.Height - Top.Height) > 1.5 || std::fabs(top.Ahead - Top.Ahead) > 3.0)
			{
				Hides(top, in, Goal);
				Top = Top.Found && Rest > 0.0 ? CoverTop{true, MoveTowards(Top.Height, top.Height, 150.0 * dt), MoveTowards(Top.Ahead, top.Ahead, 150.0 * dt)} : top;
			}
			const double turned = Clamp(downCm - HandRoom + PeekTuning::BarrelHalfWidth, 0.0, Reach.Now());
			Past += (turned - Past) * (Was ? 1.0 - std::exp(-40.0 * dt) : 1.0);
		}
		Was = in.Wanted;
		LettingGo = !in.Wanted && Rest > 0.0;
		// On its way to the eye or to the hip a gun sinks a little, and it is still over the top.
		Spare = Rest <= 0.0 ? 0.0 : MoveTowards(Spare, LettingGo ? SpareCm : 0.0, 110.0 * dt);
		if (LettingGo)
		{
			const double pitch = in.ViewPitchDeg * DegToRad, reach = in.GunForwardCm + GetWeapon(in.Gun).MuzzleForwardCm + 4.0;
			Home = trace(LeanPose{in.LeanDeg, in.Posture}.Eye() + Vec3{0, in.GunSideCm, HipHold(in.Gun).z - 2.0}, Vec3{std::cos(pitch), 0.0, std::sin(pitch)}, reach);
			Home = Home < reach ? Home : 1e6;
		}
		if (LettingGo ? in.GunRoomCm <= Home + 3.0 : Rest > 0.0 || !in.MuzzleDown)
		{
			// Share() is half as fast again in the middle, and the gun is levelled or raised on the way.
			const double hip = LeanPose{in.LeanDeg, in.Posture}.Eye().z + HipHold(in.Gun).z, way = std::fabs(Top.Height + HandRoom + Past - hip) + 22.0;
			Rest = MoveTowards(Rest, in.Wanted ? 1.0 : 0.0, PeekTuning::HandCmPerSecond / (1.5 * way) * dt);
		}
		const double left = (in.Wanted ? Goal - in.OwnCrouch : 0.0) - Duck;
		// The hands go ahead: a gun that is over the top already must not come down on it with the shoulders.
		const double most = DuckSpeed / 48.0 * dt * (in.Wanted ? Share() : 1.0); // Stance::TorsoDrop
		Duck += Clamp(std::fabs(left) < .003 ? left : left * (1.0 - std::exp(-11.0 * dt)), -most, most);
		if (Rest <= 0.0)
		{
			Top = {};
			Past = 0.0;
		}
	}

	/** Added to the crouch that the body has by itself. */
	double DuckBy() const { return Duck; }
	/** 0 not at all, 1 with the gun over the top. */
	double Share() const { return Rest * Rest * (3.0 - 2.0 * Rest); }
	/** Lies over the top and stays. */
	bool Settled() const { return Was && Rest >= 1.0; }
	/** It is over the top still and waits until it is raised to come back. */
	bool Waits() const { return LettingGo && Rest >= 1.0; }
	/** The gun goes somewhere or is there. */
	bool Near() const { return Rest > 0.0; }
	/** CornerPeek::RoomFor */
	double RoomFor(double freeCm) const { return LettingGo ? std::min(freeCm, Home) : freeCm; }
	/** From where the hand would have the grip by itself to where it holds it, in the body frame. */
	Vec3 Lifted(const Vec3& grip, WeaponId id) const
	{
		if (!Top.Found)
		{
			return {};
		}
		const double back = Clamp(grip.x + MagazineAhead(id) + 1.0 - Top.Ahead, 0.0, CoverTuning::MostBack);
		return Vec3{-back, 0.0, Top.Height + CoverTuning::HandRoom + Past + Spare - grip.z} * Share();
	}

private:
	CoverTop Top;
	static constexpr double SpareCm = 3.5;
	double Spare = 0.0;
	double Goal = 0.0, Duck = 0.0, Rest = 0.0, Past = 0.0, Home = 1e6;
	bool Was = false, LettingGo = false;
};
}
