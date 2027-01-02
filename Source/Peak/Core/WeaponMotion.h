// How a gun is handled: what its parts do when it fires, how the hands reload it, and how its weight shows in recoil,
// in turning, near walls and on the way up to the eye. The rules stay in Weapons.h. Whatever is disturbed comes back to
// exactly where the player aims, and AimOff says how far a shot goes astray until then.
// Gun frame as in Weapons.h. View frame: origin at the eye, x along the aim. Turns are pitch, yaw, roll in degrees,
// signed as the engine's.
//
// All of it is made for somebody right-handed, also when the gun is in the left hand: HandSwap.h turns the hands and the gun's
// place over. The gun itself stays as it is built, so with GunInput::Side at the left its catch, handle and port are on the other
// side of whoever holds it, and the reloads reach them in another way. Scripts are written as seen in the mirror, y to the hand
// on the trigger.
#pragma once

#include <vector>

#include "BodyModels.h"
#include "GunSteps.h"
#include "Springs.h"
#include "WeaponModels.h"

namespace PeakCore
{
// ---------------------------------------------------------------- small tools

/** A frame from the engine's pitch, yaw and roll. */
inline ShapeFrame TurnedFrame(const Vec3& origin, const Vec3& turnDeg)
{
	const double sp = std::sin(turnDeg.x * DegToRad), cp = std::cos(turnDeg.x * DegToRad), sy = std::sin(turnDeg.y * DegToRad);
	const double cy = std::cos(turnDeg.y * DegToRad), sr = std::sin(turnDeg.z * DegToRad), cr = std::cos(turnDeg.z * DegToRad);
	return {origin, {cp * cy, cp * sy, sp}, {sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp}, {-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp}};
}

/** From 0 to 1, starting and ending at rest, the way a hand moves between two places. */
inline double HandEase(double t)
{
	t = Clamp(t, 0.0, 1.0);
	return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
}

/** Runs to at most the limit, and there without a corner. */
inline double SoftLimit(double value, double limit) { return limit * std::tanh(value / limit); }

struct MotionKey
{
	double T = 0.0;
	Vec3 At, Turn;
};

/** A smooth way through the keys that never swings past one, so two equal keys are a pause. */
inline MotionKey AlongKeys(const std::vector<MotionKey>& keys, double t)
{
	if (keys.empty())
	{
		return {};
	}
	if (t <= keys.front().T)
	{
		return keys.front();
	}
	if (t >= keys.back().T)
	{
		return keys.back();
	}
	size_t i = 0;
	while (keys[i + 1].T < t)
	{
		++i;
	}
	const MotionKey &k0 = keys[i > 0 ? i - 1 : 0], &k1 = keys[i], &k2 = keys[i + 1], &k3 = keys[std::min(i + 2, keys.size() - 1)];
	const double h = k2.T - k1.T, u = (t - k1.T) / h;
	const auto mix = [&](double a, double b, double c, double d)
	{
		const double before = i > 0 ? (b - a) / (k1.T - k0.T) : 0.0, now = (c - b) / h, after = i + 2 < keys.size() ? (d - c) / (k3.T - k2.T) : 0.0;
		const auto slope = [](double p, double q) { return p * q > 0.0 ? 2.0 * p * q / (p + q) : 0.0; };
		const double m1 = slope(before, now) * h, m2 = slope(now, after) * h, u2 = u * u, u3 = u2 * u;
		return b * (2 * u3 - 3 * u2 + 1) + m1 * (u3 - 2 * u2 + u) + c * (3 * u2 - 2 * u3) + m2 * (u3 - u2);
	};
	const auto mixed = [&](const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d) { return Vec3{mix(a.x, b.x, c.x, d.x), mix(a.y, b.y, c.y, d.y), mix(a.z, b.z, c.z, d.z)}; };
	return {t, mixed(k0.At, k1.At, k2.At, k3.At), mixed(k0.Turn, k1.Turn, k2.Turn, k3.Turn)};
}

// ---------------------------------------------------------------- the works of each gun

/** What the shapes in WeaponModels.h allow, and what the real gun does. */
struct GunWorks
{
	double BoltTravel;      // cm
	double CycleSeconds;    // back and forth, as at the gun's own cyclic rate
	bool StaysOpen;         // after the last round
	double HandleTravel;    // cm, 0 without a handle
	Vec3 Port;              // where cases leave
	Vec3 CaseVelocity;      // cm/s
	Vec3 MagazineOut;       // the way out of the well
	Vec3 MagazinePivot;     // the lug it rocks around
	double MagazineRockDeg; // 0 for one that goes straight in
	Vec3 MagazineGrip;      // where the hand has it
	double MagazineLeanDeg; // of the magazine there, bottom forwards
	Vec3 TriggerPin;
	double TriggerDeg;
	Vec3 Support;           // the shoulder or the wrist that recoil turns the gun around
	double BoreOverSupport; // cm
	double BodyMassKg;      // of shoulder, arms and hands that go along
	double TurnRadiusCm;    // of gun and hands together, for how hard they are to turn
	double DrawSeconds;
};

inline const GunWorks& WorksOf(WeaponId id)
{
	static const GunWorks Works[] = {
		{7.2, .070, true, 0.0, {4.7, 1.7, .2}, {-50, 290, 120}, {-.05, 0, -.9987}, {6.6, 0, -4}, 0, {7.9, 0, -13.0}, 10,
			{-.5, 0, -4.0}, 14, {-29, 0, -5}, 3.0, 1.5, 28, .62},
		{7.3, .092, false, 0.0, {7.5, 1.7, 1.3}, {210, 400, 190}, {.1, 0, -.995}, {10.8, 0, -3.8}, 34, {10.2, 0, -12.6}, 24,
			{-1.2, 0, -3.8}, 14, {-29, 0, -6.5}, 5.0, 1.5, 28, .66},
		{5.2, .072, false, 8.4, {6.4, 1.8, .7}, {130, 390, 170}, {-.05, 0, -.9987}, {6.7, 0, -4}, 0, {8.3, 0, -12.4}, 13,
			{-1.0, 0, -4.4}, 13, {-31, 0, -3.5}, 3.0, 1.5, 27, .56},
		{3.9, .055, true, 0.0, {4.7, 1.0, 1.1}, {-90, 210, 190}, {-.243, 0, -.970}, {-3.0, 0, -7}, 0, {-3.0, 0, -9.6}, -14,
			{4.0, 0, -2.8}, 15, {-7, 0, -5}, 5.0, 1.9, 10.5, .42},
		{7.9, .32, true, 7.9, {8.0, 1.7, .4}, {-30, 190, 60}, {0, 0, -1}, {0, 0, 0}, 0, {0, 0, 0}, 0,
			{-1.2, 0, -4.4}, 13, {-32, 0, -7}, 6.5, 1.5, 30, .68}};
	return Works[static_cast<int>(id)];
}

/** Where the character holds a gun in front of the eye: at the hip, and with the sights on the line of sight. */
inline Vec3 HipHold(WeaponId id) { return {id == WeaponId::Glock17 ? 38.0 : 26.0, 13.0, -17.0}; }
/**
 * The shotgun's stock has no pistol grip: any nearer and the hand behind the trigger fills the view. A ring wants the
 * eye close behind it, or it hides more than it shows.
 */
inline Vec3 SightedHold(WeaponId id)
{
	const double ahead = id == WeaponId::Glock17 ? 48.0 : id == WeaponId::M870 ? 38.0 : id == WeaponId::AKM ? 30.0 : 24.0;
	return {ahead, 0.0, -GetWeapon(id).SightHeightCm};
}

/**
 * How much farther out and lower the gun is on somebody seen from outside, in the frame of the view. Close to the eye as the
 * player's own, it would fold the firing arm. Here the stock stands in the shoulder pocket, and the head comes down to it.
 */
inline Vec3 ShoulderedHold(WeaponId id, double aimed)
{
	const auto between = [aimed](const Vec3& ready, const Vec3& up) { return ready * (1.0 - aimed) + up * aimed; };
	switch (id)
	{
	case WeaponId::Glock17: return between({5, -7, 0}, {8, 0, 0}); // arms nearly straight
	case WeaponId::AKM: return between({0, -6, 0}, {-4, 0, -4});
	case WeaponId::M870: return between({5, -6, 0}, {-6, 0, -4}); // its pump is far away for the other hand
	case WeaponId::MP5A3: return between({4, -6, 0}, {6, 0, -4}); // its stock is longer
	default: return between({0, -6, 0}, {2, 0, -4});
	}
}

/** How much lower than ShoulderedHold the new men aim: the butt sits in the shoulder and not at the collar bone, and the head comes down to it. */
inline constexpr double StockLowerCm = 3.5;

/**
 * How the new men, see GunHold::Man, settle an aimed gun into the shoulder: down from the collar bone, and back until no air is left
 * behind the stock. A coat gives way when they kneel or lean. Measured on their meshes with each gun. The hand is 1 for the right one
 * and -1 for the left one.
 */
inline Vec3 StockSettled(WeaponId id, double aimed, double crouch, double leanDeg, double hand)
{
	struct Air { double Kneels, LeansRight, LeansLeft; };
	const Air air = id == WeaponId::M4A1 ? Air{2.2, 0, 1.3} : id == WeaponId::AKM ? Air{1.4, 0, 2.8} : id == WeaponId::MP5A3 ? Air{1.2, 0, 1.4}
		: id == WeaponId::M870 ? Air{2.4, 0, 2.5} : Air{0, 0, 0};
	const double low = std::min(std::max(crouch, 0.0), 1.0), out = std::min(std::fabs(leanDeg) / 25.0, 1.0), left = std::min(std::max(.5 - .5 * hand, 0.0), 1.0);
	const double stands = id == WeaponId::Glock17 ? 0.0 : id == WeaponId::AKM ? 2.6 : 3.0;
	return Vec3{-stands - std::max(air.Kneels * low, (air.LeansRight * (1.0 - left) + air.LeansLeft * left) * out), 0.0, id == WeaponId::Glock17 ? 0.0 : -StockLowerCm} * aimed;
}

/** From the origin of a long gun to the end of its stock. */
inline double StockCm(WeaponId id) { return id == WeaponId::M4A1 ? 30.2 : id == WeaponId::AKM ? 31.0 : id == WeaponId::MP5A3 ? 35.0 : 36.5; }

/** How far behind the eye that aims the butt ends then, along the barrel and for somebody who stands. Below 0 it is in front of it. None for a pistol. */
inline double ButtBehindEye(WeaponId id)
{
	return StockCm(id) - SightedHold(id).x - ShoulderedHold(id, 1.0).x - StockSettled(id, 1.0, 0.0, 0.0, 1.0).x;
}
/** And how far under the line of sight the middle of the butt is. */
inline double ButtBelowEye(WeaponId id)
{
	const double middle = id == WeaponId::M4A1 ? 5.2 : id == WeaponId::AKM ? 3.3 : id == WeaponId::MP5A3 ? 5.1 : 9.0;
	return middle - SightedHold(id).z - ShoulderedHold(id, 1.0).z - StockSettled(id, 1.0, 0.0, 0.0, 1.0).z;
}

/** How far open the action is, 0 to 1, this long after a shot. The gas throws it back, the spring only pushes it home. */
inline double BoltCycle(WeaponId id, double seconds)
{
	if (seconds < 0.0)
	{
		return 0.0;
	}
	if (id == WeaponId::M870)
	{
		// Worked by the hand, once the worst of the recoil is through.
		return HandEase((seconds - .15) / .15) - HandEase((seconds - .33) / .15);
	}
	const double u = seconds / WorksOf(id).CycleSeconds;
	constexpr double Back = .38, Turn = .46;
	return u < Back ? std::sin(u / Back * Pi / 2) : u < Turn ? 1.0 : u < 1.0 ? 1.0 - std::pow((u - Turn) / (1.0 - Turn), 1.5) : 0.0;
}
/** When the action is fully open and the case flies. */
inline double EjectSeconds(WeaponId id) { return id == WeaponId::M870 ? .29 : WorksOf(id).CycleSeconds * .16; }

/** Up to the eye with some weight: the gun starts slowly, swings up in an arc and settles without a stop. */
struct AimPath
{
	double Share;  // 0 at the hip, 1 on the sights
	double DipCm;  // the muzzle hangs back while the hands lift
	double RollDeg;
	double BackCm; // on its way it comes in to the body
};
inline AimPath AimPathAt(WeaponId id, double alpha)
{
	alpha = Clamp(alpha, 0.0, 1.0);
	const double heavy = Clamp(GetWeapon(id).LoadedMassKg / 3.6, .3, 1.1);
	// Quick to get there and slow to come to rest, heavy ones less so.
	const double share = HandEase(Lerp(alpha, std::sqrt(alpha), .16 + .35 * (1.2 - heavy)));
	// The muzzle is the last to start and the last to arrive.
	const double swing = std::sin(Pi * share), late = std::sin(Pi * std::pow(share, 1.35));
	return {share, 1.9 * heavy * late, 7.0 * heavy * swing, 1.6 * heavy * swing};
}
/** Taking the gun down has less of a hurry than getting it up: this share of the speed. */
constexpr double AimDown = .72;

/** The compressed ready: first the gun comes back to the body, then its muzzle goes up, or down in the hands of the player. */
struct ReadyPose
{
	double BackCm = 0.0, PitchDeg = 0.0;
};
/** For a gun held with the grip this far ahead, so that it ends before something the given distance from the eye. Drawn is for the player's lowered gun where NearDrawing keeps it out of the wall: it stays in the picture, and only says that there is no room to aim. */
inline ReadyPose HighReady(WeaponId id, double gripAhead, double freeCm, bool low = false, bool drawn = false)
{
	constexpr double Margin = 3.0;
	const double MostDeg = drawn ? 52.0 : low ? 70.0 : 64.0;
	const double back = drawn ? 0.0 : id == WeaponId::Glock17 && !low ? 20.0 : 9.0, reach = GetWeapon(id).MuzzleForwardCm;
	const double need = gripAhead + reach + Margin - freeCm;
	ReadyPose out;
	if (need <= 0.0)
	{
		return out;
	}
	out.BackCm = std::min(need, back);
	const double left = reach - (need - out.BackCm), least = reach * std::cos(MostDeg * DegToRad);
	out.PitchDeg = std::acos(Clamp(std::max(left, least) / reach, -1.0, 1.0)) * RadToDeg;
	out.BackCm += drawn ? 0.0 : std::max(least - left, 0.0);
	return out;
}

/**
 * Where the player's lowered gun is moved, against the place it is held at level. Its stock in the shoulder it would be out
 * of the picture, and turned about the grip the stock would come up beside the face. So each gun has a place where it shows
 * in the lower third and leaves the middle free: held at the hip, under the eye, and in front of a wall.
 */
inline Vec3 LoweredPlace(WeaponId id, double underEye, double nearWall, bool openToHand = false)
{
	struct Places { Vec3 Hip, Eye, Wall; };
	static const Places all[] = {
		{{-2, 4, 5}, {-3, -14, -3}, {-4, 5, 5}}, {{-8, 5, 9}, {-6, -9, -3}, {-4, 9, 11}}, {{-4, 7, 6}, {-3, -9, -6}, {-10, -1, 7}},
		{{-6, 6, 6}, {-6, 0, 0}, {0, 4, 4}}, {{-10, -1, 10}, {-6, -9, 0}, {-8, 1, 11}}};
	Places of = all[static_cast<int>(id)];
	of.Eye.y *= openToHand ? -1.0 : 1.0; // to the open side of an edge, and never in behind it
	const Vec3 below{0, 0, -160.0 * underEye * (1.0 - underEye)}; // from the one to the other it passes under the picture, not through it
	return below + (of.Hip * (1.0 - underEye) + of.Eye * underEye) * (1.0 - nearWall) + of.Wall * nearWall;
}

/**
 * While the muzzle of the player's gun goes down or up, its stock comes past the eye, and for a moment there was nothing else to
 * see. So all of it is held lower by so much, which keeps the stock in the lower third of the picture. The gun is as the eye has it.
 */
inline double StockInView(WeaponId id, const ShapeFrame& gun, bool all = false)
{
	static constexpr double Top[] = {3.0, 0.0, 3.0, 0.0, -1.0}; // over the line of the grip, cm
	constexpr int Places = 6;
	const double under = all ? .7 : .19, aside = all ? 3.0 : 1.4, behind = all ? -4.0 : 0.0; // all of it goes out of the picture
	double lower = 0.0;
	for (int i = 1; i <= Places && id != WeaponId::Glock17; ++i)
	{
		const Vec3 p = gun.Point({-StockCm(id) * i / Places, 0, Top[static_cast<int>(id)]});
		const double ahead = std::max(p.x, 3.0);
		lower = std::max(lower, (p.z + under * ahead) * Ramp(p.x, behind, behind + 3.0) * (1.0 - Ramp(std::fabs(p.y) / ahead, 1.0, aside)));
	}
	return lower;
}

/** The same for a gun on its way to an edge or back, which the hands carry past the face: by how much they take it lower. */
class StockPasses
{
public:
	/** The gun against the eye, in the frame of the view. Holding is CornerPeek's, stays is for a gun that lies there or over low cover. */
	double Update(WeaponId id, const ShapeFrame& seen, double holding, bool stays, bool changing, double dt)
	{
		Goes = !stays && (holding > 0.0 || (Goes && changing));
		Share = MoveTowards(Share, Goes ? 1.0 : 0.0, dt / (Goes ? .03 : .15));
		const double lower = stays ? 0.0 : std::min(StockInView(id, seen, true) * Ramp(-seen.X.z, .1, .3), 40.0) * Share;
		Low = MoveTowards(Low, lower, (lower > Low ? 700.0 : 350.0) * dt);
		return Low;
	}

private:
	double Low = 0.0, Share = 0.0;
	bool Goes = false;
};

// ---------------------------------------------------------------- hands

/** The left hand's mesh: as HoldOf wants it, closed around a magazine, or open. */
enum class LeftGrip : uint8_t { Hold, Magazine, Open };

/** Half the depth and width of the grip a magazine makes for a hand, for BodyShapes::Fist. */
struct GripSize
{
	double Deep, Wide;
};
inline GripSize MagazineGripSize(WeaponId id)
{
	return id == WeaponId::Glock17 ? GripSize{2.1, 1.05} : id == WeaponId::MP5A3 ? GripSize{1.95, 1.2} : id == WeaponId::AKM ? GripSize{3.35, 1.4} : GripSize{3.1, 1.3};
}

/** The mesh for LeftGrip::Magazine, for the 870 around a shell. The other two are HandShape's: as HoldOf says, and relaxed. */
inline ShapeMesh MakeMagazineHand(WeaponId id, Attire outfit)
{
	const GripSize size = MagazineGripSize(id);
	const int skin = outfit == Attire::Crew ? static_cast<int>(BodySlot::Rubber) : static_cast<int>(BodySlot::Skin);
	if (id == WeaponId::M870)
	{
		return HandModels::ShellHand(skin, outfit == Attire::Player);
	}
	return BodyShapes::Fist(skin, outfit == Attire::Player, size.Deep, size.Wide, false, -1.0);
}

/** A hand by its wrist, the way to its knuckles and the way its palm looks. This much is the same for every hand mesh. */
struct HandPoint
{
	Vec3 Wrist, Fingers{1, 0, 0}, Palm{0, 1, 0};
	LeftGrip Grip = LeftGrip::Hold;

	HandPoint In(const ShapeFrame& frame) const { return {frame.Point(Wrist), frame.Turn(Fingers), frame.Turn(Palm), Grip}; }
};

namespace GunHandling
{
/** Where wrist, knuckles and palm are in the mesh of a left hand. */
inline HandPoint MeshHand(WeaponId id, LeftGrip grip)
{
	const HandHold hold = HoldOf(id, true);
	switch (grip)
	{
	case LeftGrip::Magazine:
		if (id == WeaponId::M870)
		{
			return {HandModels::ShellWrist, {1, 0, 0}, {0, 0, 1}, grip};
		}
		return {{-MagazineGripSize(id).Deep - 5.7, -2.4, -1.2}, {1, 0, 0}, {0, 1, 0}, grip};
	case LeftGrip::Open: return {{0, 0, 0}, {0, 0, -1}, {0, 1, 0}, grip};
	default: break;
	}
	return hold.Shape == HandShape::Cradle ? HandPoint{hold.Wrist, {.62, .78, 0}, {0, 0, 1}, grip} : HandPoint{hold.Wrist, {1, 0, 0}, {0, 1, 0}, grip};
}

/** Puts a hand mesh where a hand should be. */
inline HandHold ToHold(WeaponId id, const HandPoint& hand)
{
	const HandPoint mesh = MeshHand(id, hand.Grip);
	const auto axes = [](const HandPoint& h)
	{
		const Vec3 f = Normalized(h.Fingers), p = Normalized(h.Palm - f * Dot(h.Palm, f), {0, 0, 1});
		return ShapeFrame{{}, f, p, Cross(f, p)};
	};
	const ShapeFrame to = axes(hand), from = axes(mesh);
	const auto turned = [&](const Vec3& v) { return to.X * Dot(v, from.X) + to.Y * Dot(v, from.Y) + to.Z * Dot(v, from.Z); };
	HandHold out = HoldOf(id, true);
	out.At = {hand.Wrist - turned(mesh.Wrist), turned({1, 0, 0}), turned({0, 1, 0}), turned({0, 0, 1})};
	out.Wrist = mesh.Wrist;
	if (hand.Grip != LeftGrip::Hold)
	{
		out.Shape = HandShape::Relaxed;
	}
	return out;
}

/** The left hand in its usual place, on a gun at rest. */
inline HandPoint RestHand(WeaponId id)
{
	return MeshHand(id, LeftGrip::Hold).In(HoldOf(id, true).At);
}

/** Where a place in the view is for a gun held like this, for what comes from the belt. */
inline Vec3 FromView(const Vec3& inView, const Vec3& gunAt, const Vec3& gunTurn)
{
	const ShapeFrame gun = TurnedFrame(gunAt, gunTurn);
	const Vec3 way = inView - gunAt;
	return {Dot(way, gun.X), Dot(way, gun.Y), Dot(way, gun.Z)};
}

/** The left hand around the magazine, coming from behind and the left, or with a shell between its fingers. */
inline HandPoint MagazineHand(WeaponId id)
{
	const GunWorks& works = WorksOf(id);
	if (id == WeaponId::M870)
	{
		return MeshHand(id, LeftGrip::Magazine);
	}
	const double yaw = 22.0 * DegToRad;
	const ShapeFrame at = TurnedFrame(works.MagazineGrip, {works.MagazineLeanDeg, 0, 0});
	const ShapeFrame turned{at.Origin, at.X * std::cos(yaw) + at.Y * std::sin(yaw), at.Y * std::cos(yaw) - at.X * std::sin(yaw), at.Z};
	return MeshHand(id, LeftGrip::Magazine).In(turned);
}

// ---------------------------------------------------------------- scripts

/** The hand is at a place from one time to another, and goes along with the part it is on. */
struct HandStop
{
	double Arrive, Leave;
	HandPoint At;
	GunPart On = GunPart::Body;
	Vec3 Arc;            // how far the way there swings out
	bool Strike = false; // it arrives with all its speed, as a slap does
	bool Level = false;  // it goes back with the handle and does not turn up with it
};

/** Something the hand pulls open and lets go. */
struct Pull
{
	double Start = 2.0, Full = 2.0, Release = 2.0, Closing = .02;
	double At(double t) const
	{
		return t >= Release ? 1.0 - std::pow(Ramp(t, Release, Release + Closing), 1.6) : Start >= Full ? (t >= Full ? 1.0 : 0.0) : HandEase((t - Start) / (Full - Start));
	}
};
}

enum class GunSound : uint8_t { MagazineOut, MagazineIn, BoltBack, BoltForward, ShellIn, Draw };

namespace GunHandling
{
/** A moment at which something hits something. */
struct Event
{
	double T;
	GunSound Sound;
	Vec3 Push = {}, Twist = {}; // what it does to the gun, cm/s and deg/s
	Vec3 Head = {};        // and to the head of whoever holds it, cm/s
	double HeadRoll = 0.0; // deg/s
	bool Quiet = false;    // felt but not heard
};

/** One thing done with a gun from start to end, over times from 0 to 1. */
struct Script
{
	double Seconds = 1.0;
	std::vector<MotionKey> Gun;     // where the hands want it, added to how it is held. It follows by its weight
	std::vector<HandStop> Hand;
	std::vector<MotionKey> Old, New; // the magazine that goes and the one that comes. At in the gun's frame
	double SwapAt = 2.0;            // from here on the new one
	double DropAt = 2.0;            // the old one falls
	Vec3 Flung, Spin;               // with this speed, cm/s and deg/s
	double FingerAt = 2.0;          // the trigger finger works a catch
	double GoneAt = 2.0;            // the new one is inside and no longer seen
	bool Magazine = true;           // seen before the swap
	double Haste = 1.0;             // how much quicker than usual the gun follows the hands
	bool TakesBolt = false;         // the bolt follows the pull below, not the last shot
	Pull Bolt, Handle;
	std::vector<Event> Events;
};

inline HandStop AtRest(WeaponId id, double arrive, double leave, const Vec3& arc = {})
{
	return {arrive, leave, RestHand(id), id == WeaponId::M870 ? GunPart::Handle : GunPart::Body, arc};
}

/** Pushed home from the mouth of the well: slow at first and fastest when it hits, a hair too deep, and back onto its catch. */
inline void PushHome(std::vector<MotionKey>& way, double from, double seat, const MotionKey& mouth, const Vec3& deeper)
{
	for (const double u : {0.0, .45, .75})
	{
		const double left = 1.0 - std::pow(u, 2.3);
		way.push_back({Lerp(from, seat, u), mouth.At * left, mouth.Turn * left});
	}
	way.push_back({seat, {}, {}});
	way.push_back({seat + .008, deeper, {}});
	way.push_back({seat + .035, {}, {}});
}

/**
 * What the reloads with a magazine have in common. The gun comes up and towards the middle and lies on its right side, so that
 * well and magazine look at the eye. While only one hand holds it, it sinks, and it comes up again to meet the magazine.
 */
struct Bench
{
	WeaponId Id;
	Vec3 Up, Lean;

	MotionKey Gun(double t, const Vec3& more = {}, const Vec3& turn = {}) const { return {t, Up + more, Lean + turn}; }
	/** The magazine where a place of the view is, for one in the hand on its way. */
	MotionKey InView(double t, const Vec3& place, const Vec3& turn) const
	{
		const ShapeFrame tilted = TurnedFrame({}, turn);
		const GunWorks& works = WorksOf(Id);
		return {t, FromView(place, HipHold(Id) + Up, Lean) - works.MagazinePivot - tilted.Turn(works.MagazineGrip * .85 - works.MagazinePivot), turn};
	}
};

/** The hand around a charging handle that sticks out on its own side, and over the top of the gun around one on the far side. */
inline HandPoint BesideHandle(const Vec3& knob) { return {knob + Vec3{-8.1, -3.2, -4.3}, {.78, .30, .52}, {-.2, .95, -.2}, LeftGrip::Magazine}; }
inline HandPoint OverTheTop(const Vec3& knob) { return {knob + Vec3{-2.75, -8.9, 3.85}, {.26, .93, -.24}, {-.66, .02, -.75}, LeftGrip::Magazine}; }

/** The M4: strip, vest, a look for the well, home with the palm, a tug. An empty one is thrown away and the bolt catch slapped. */
inline Script RifleReload(bool empty, bool leftHanded = false)
{
	constexpr WeaponId Id = WeaponId::M4A1;
	const GunWorks& works = WorksOf(Id);
	const Bench bench{Id, {7, -9, 11}, {13, -13, 50}};
	const HandPoint grip = MagazineHand(Id);
	const Vec3 out = works.MagazineOut;
	const double seat = SeatShare(Id, empty); // the rounds count from here on
	Script s;
	s.Seconds = GetWeapon(Id).ReloadSeconds;

	const double take = empty ? .112 : .135, strip = take + .022, vest = empty ? .272 : .318, mouth = seat - .062;
	s.Old = {{strip, {}, {}}, {strip + .024, out * 3.2, {2, 0, 0}}, {strip + .076, out * 11.5 + Vec3{-1, -3, 0}, {-8, 2, 5}}, bench.InView((strip + .076 + vest) / 2, {30, -21, -24}, {-24, 6, 16}),
		bench.InView(vest, {13, -17, -33}, {-30, 8, 24})};
	s.Events = {{strip + .006, GunSound::MagazineOut, {-4, -14, -58}, {-34, 5, 20}, {0, -1, -3}}};
	s.SwapAt = vest + .025;
	s.New = {bench.InView(vest + .03, {13, -17, -33}, {-34, 10, 26}), bench.InView((vest + mouth - .10) / 2, {29, -20, -25}, {-28, 7, 16}), {mouth - .120, out * 13.0 + Vec3{-1.8, -3.4, 0}, {-19, 5, 10}},
		{mouth - .055, out * 9.4 + Vec3{-1.0, -1.7, 0}, {-11, 2, 6}}, {mouth - .010, out * 7.0 + Vec3{-.3, -.4, 0}, {-6, 0, 3}}};
	PushHome(s.New, mouth + .008, seat, {0, out * 6.3, {-3, 0, 1}}, out * -.22);
	s.Events.push_back({mouth, GunSound::MagazineIn, {2, 4, 14}, {10, 5, -8}, {}, 0, true}); // finds the well
	s.Events.push_back({seat - .003, GunSound::MagazineIn, {6, 5, 76}, {52, -10, -46}, {-3, 2, 13}, 5});

	s.Hand = {AtRest(Id, 0, .010), {take, empty ? strip + .076 : seat + .070, grip, GunPart::Magazine, {0, -5, -4}}};
	s.Gun = {{0, {}, {}}, {.035, {-.9, .5, -1.6}, {-3.5, 1.5, -7}}, bench.Gun(take - .005, {0, 0, .4}, {1, 0, 2}), bench.Gun(strip, {.2, 0, .3}, {1, -1, 2}), bench.Gun(strip + .075, {-.6, 1.0, -1.7}, {-4, 3, -5}),
		bench.Gun(vest + .03, {-1.0, 1.7, -2.8}, {-7, 4, -10}), bench.Gun(mouth - .09, {-.1, .3, -.9}, {-1, 1, 0}), bench.Gun(mouth, {.5, -.5, .8}, {3, -2, 6}), bench.Gun(seat + .01, {.4, -.3, .6}, {2, -1, 3})};
	if (!empty)
	{
		s.Events.push_back({seat + .048, GunSound::MagazineOut, {-2, -5, -30}, {-20, 3, 10}, {}, 0, true}); // a tug: it holds
		s.Gun.insert(s.Gun.end(), {bench.Gun(seat + .070, {0, .2, -.2}, {0, 0, -2}), {.885, {2.6, -3.4, 4.2}, {6, -5, 17}}, {.945, {.3, -.2, .3}, {1, -.5, 2}}, {.975, {}, {}}});
	}
	else
	{
		s.DropAt = strip + .076;
		s.Flung = {-20, -120, -20};
		s.Spin = {-170, 60, 120};
		s.Hand.push_back({vest + .01, seat + .030, grip, GunPart::Magazine, {-3, -5, -3}});
		// It rolls back until the catch on its left looks at the eye, and the palm slaps it.
		// In the left hand it is right above the trigger finger, and the other hand goes straight back to the front.
		if (!leftHanded)
		{
			s.Hand.push_back({.742, .768, {{-4.6, -4.7, -5.4}, {.88, -.06, .47}, {.04, .99, .05}, LeftGrip::Open}, GunPart::Body, {-1, -8, -1}, true});
		}
		s.FingerAt = leftHanded ? .744 : 2.0;
		s.TakesBolt = true;
		s.Bolt = {0, 0, .744, .018};
		s.Events.push_back({.745, GunSound::BoltForward, leftHanded ? Vec3{34, 4, 3} : Vec3{34, 26, 3}, leftHanded ? Vec3{-34, 4, 8} : Vec3{-34, 26, 26}, {4, 2, -3}, -4});
		s.Gun.insert(s.Gun.end(), {{seat + .075, {4.4, -7.6, 10.6}, {9, -9, 27}}, {.735, {4.2, -7.8, 11}, {8, -10, 27}}, {.785, {3.8, -7, 10}, {7, -8, 29}}, {.905, {1.6, -2, 2.4}, {4, -3, 10}}, {.95, {.2, -.1, .2}, {.6, 0, 1}}, {.975, {}, {}}});
	}
	const double back = empty && leftHanded ? .860 : .930;
	s.Events.push_back({back, GunSound::Draw, {3, 5, 22}, {17, -5, -14}, {0, 0, 2}, 0, true}); // the palm is back on the handguard
	s.Hand.push_back(AtRest(Id, back, 1.0, {1, -6, -4}));
	return s;
}

/** The AKM: its magazine rocks out around the front lug and in again the same way, and the left hand works the handle on the far side. */
inline Script KalashnikovReload(bool empty, bool leftHanded = false)
{
	constexpr WeaponId Id = WeaponId::AKM;
	const GunWorks& works = WorksOf(Id);
	const Bench bench{Id, {7, -9, 11}, {13, -13, 50}};
	const HandPoint grip = MagazineHand(Id);
	const Vec3 out = works.MagazineOut;
	const double seat = SeatShare(Id, empty), rock = works.MagazineRockDeg;
	Script s;
	s.Seconds = GetWeapon(Id).ReloadSeconds;

	const double take = empty ? .110 : .130, strip = take + .022, vest = empty ? .275 : .318, hook = seat - .075;
	s.Old = {{strip, {}, {}}, {strip + .030, {}, {rock, 0, 0}}, {strip + .065, out * 6.5 + Vec3{0, -3, 0}, {rock * .85, 2, 6}}, bench.InView((strip + .065 + vest) / 2, {30, -21, -23}, {8, 6, 16}),
		bench.InView(vest, {13, -17, -33}, {-10, 8, 24})};
	s.Events = {{strip + .012, GunSound::MagazineOut, {6, -12, -46}, {40, 4, 18}, {0, -1, -2}}};
	s.SwapAt = vest + .025;
	s.New = {bench.InView(vest + .03, {13, -17, -33}, {-6, 10, 26}), bench.InView((vest + hook - .10) / 2, {29, -20, -25}, {12, 7, 16}), {hook - .115, out * 9.0 + Vec3{-.8, -4.2, 0}, {rock * .7, 6, 11}},
		{hook - .050, out * 4.2 + Vec3{-.3, -1.6, 0}, {rock * .95, 3, 6}}, {hook - .012, out * 1.0, {rock * 1.12, 1, 2}}, {hook, {}, {rock * 1.04, 0, 0}}};
	// The lug is in, and the rest is a pull back until the catch snaps.
	for (const double u : {.30, .60, .82})
	{
		s.New.push_back({Lerp(hook, seat, u), {}, {rock * (1.0 - std::pow(u, 2.3)), 0, 0}});
	}
	s.New.insert(s.New.end(), {{seat, {}, {}}, {seat + .008, {}, {-1.2, 0, 0}}, {seat + .035, {}, {}}});
	s.Events.push_back({hook, GunSound::MagazineIn, {-8, 4, 16}, {16, 6, -10}, {}, 0, true});
	s.Events.push_back({seat - .003, GunSound::MagazineIn, {-30, 5, 62}, {-52, -8, -44}, {-5, 2, 11}, 5});

	s.Hand = {AtRest(Id, 0, .010), {take, empty ? strip + .065 : seat + .060, grip, GunPart::Magazine, {0, -5, -4}}};
	s.Gun = {{0, {}, {}}, {.035, {-.9, .5, -1.7}, {-4, 1.5, -7}}, bench.Gun(take - .005, {0, 0, .4}, {1, 0, 2}), bench.Gun(strip + .020, {.3, 0, .2}, {3, -1, 1}), bench.Gun(strip + .090, {-.6, 1.1, -1.9}, {-4, 3, -5}),
		bench.Gun(vest + .03, {-1.0, 1.8, -3.0}, {-7, 4, -10}), bench.Gun(hook - .08, {-.1, .3, -.9}, {0, 1, 0}), bench.Gun(hook, {.5, -.5, .7}, {5, -2, 5}), bench.Gun(seat + .01, {.2, -.3, .6}, {1, -1, 3})};
	if (!empty)
	{
		s.Events.push_back({seat + .040, GunSound::MagazineOut, {4, -5, -26}, {16, 3, 9}, {}, 0, true});
		s.Gun.insert(s.Gun.end(), {bench.Gun(seat + .060, {0, .2, -.2}, {0, 0, -2}), {.885, {2.6, -3.4, 4.2}, {6, -5, 17}}, {.945, {.3, -.2, .3}, {1, -.5, 2}}, {.975, {}, {}}});
	}
	else
	{
		s.DropAt = strip + .065;
		s.Flung = {30, -140, -40};
		s.Spin = {150, 40, 110};
		s.Hand.push_back({vest + .01, seat + .025, grip, GunPart::Magazine, {-3, -5, -3}});
		// Over the top to the handle on the right, back to the stop, and let fly.
		s.Hand.push_back({.755, .842, leftHanded ? BesideHandle({11.35, -4.3, 1.45}) : OverTheTop({11.35, 4.3, 1.45}), GunPart::Bolt, leftHanded ? Vec3{1, -4, 0} : Vec3{3, -7, 6}});
		s.TakesBolt = true;
		s.Bolt = {.768, .825, .842, .014};
		s.Events.push_back({.822, GunSound::BoltBack, {-58, 4, 8}, {34, 6, 24}, {-6, 0, 2}, 4});
		s.Events.push_back({.852, GunSound::BoltForward, {44, -4, -4}, {-36, -6, -16}, {5, 0, -2}, -3});
		if (leftHanded)
		{
			// The handle looks at the eye already.
			s.Gun.insert(s.Gun.end(), {{seat + .075, {4, -9, 10.4}, {8, -4, 22}}, {.755, {3.4, -9, 9.8}, {6, -2, 14}}, {.785, {3.0, -9, 9.6}, {7, -2, 14}}, {.825, {1.4, -8.6, 9.6}, {10, -2, 17}}, {.865, {3.0, -8, 9}, {5, -2, 12}},
				{.935, {.8, -1.8, 1.6}, {2, -1, 3}}, {.980, {}, {}}});
		}
		else
		{
			s.Gun.insert(s.Gun.end(), {{seat + .075, {4, -10, 10.4}, {8, 1, 2}}, {.755, {4.4, -11, 10}, {6, 5, -14}}, {.785, {4.0, -11, 9.8}, {7, 5, -16}}, {.825, {1.8, -10.6, 9.8}, {10, 6, -18}}, {.865, {3.4, -10, 9}, {5, 4, -12}},
				{.935, {.8, -2, 1.6}, {2, 1, -3}}, {.980, {}, {}}});
		}
	}
	s.Events.push_back({empty ? .965 : .930, GunSound::Draw, {3, 5, 22}, {16, -5, -13}, {0, 0, 2}, 0, true});
	s.Hand.push_back(empty ? AtRest(Id, .965, 1.0, {1, -7, 0}) : AtRest(Id, .930, 1.0, {1, -6, -4}));
	return s;
}

/** The MP5: when it is empty its bolt is locked back first, and in the end the flat hand comes down on the handle. */
inline Script SubmachineGunReload(bool empty, bool leftHanded = false)
{
	constexpr WeaponId Id = WeaponId::MP5A3;
	const GunWorks& works = WorksOf(Id);
	const Bench bench{Id, {7, -9, 11}, {13, -13, 50}};
	const HandPoint grip = MagazineHand(Id);
	const Vec3 out = works.MagazineOut;
	const double seat = SeatShare(Id, empty);
	Script s;
	s.Seconds = GetWeapon(Id).ReloadSeconds;

	const double take = empty ? .280 : .135, strip = take + .020, vest = empty ? .440 : .318, mouth = seat - .058;
	s.Old = {{strip, {}, {}}, {strip + .024, out * 3.2, {2, 0, 0}}, {strip + .076, out * 11.5 + Vec3{-1, -3, 0}, {-8, 2, 5}}, bench.InView((strip + .076 + vest) / 2, {30, -21, -24}, {-24, 6, 16}),
		bench.InView(vest, {13, -17, -33}, {-30, 8, 24})};
	s.SwapAt = vest + .025;
	const double search = empty ? .085 : .115; // for the well
	s.New = {bench.InView(vest + .03, {13, -17, -33}, {-34, 10, 26}), bench.InView((vest + mouth - search + .02) / 2, {29, -20, -25}, {-28, 7, 16}), {mouth - search, out * 13.0 + Vec3{-1.8, -3.4, 0}, {-19, 5, 10}},
		{mouth - search * .47, out * 9.4 + Vec3{-1.0, -1.7, 0}, {-11, 2, 6}}, {mouth - .010, out * 7.0 + Vec3{-.3, -.4, 0}, {-6, 0, 3}}};
	PushHome(s.New, mouth + .008, seat, {0, out * 6.3, {-3, 0, 1}}, out * -.22);

	s.Hand = {AtRest(Id, 0, .010)};
	s.Gun = {{0, {}, {}}};
	if (empty)
	{
		// From the far side the palm lies on the rail and the fingers go down to the handle.
		s.Hand.push_back({.080, .172, leftHanded ? OverTheTop({23.5, 4.1, .7}) : BesideHandle({23.5, -3.1, 3.3}), GunPart::Handle, leftHanded ? Vec3{2, -4, 5} : Vec3{1, -4, 2}, false, leftHanded});
		s.TakesBolt = true;
		s.Bolt = s.Handle = {.092, .152, .846, .018};
		s.Events = {{.148, GunSound::BoltBack, {-46, 6, 8}, {26, 6, -22}, {-5, 0, 2}, 3}, {.848, GunSound::BoltForward, {40, 14, -52}, {-46, 12, 18}, {4, 1, -9}, -5}};
		// In the left hand the handle is on the far side.
		const double tip = leftHanded ? -26.0 : 0.0, aside = leftHanded ? -2.0 : 0.0, closer = leftHanded ? 5.0 : 0.0;
		s.Gun.insert(s.Gun.end(), {{.030, {-.8, .4, -1.2}, {-3, 1, -4}}, {.085, {3.4 - closer, -7 + aside, 9.4}, {5, -2, 14 + tip}}, {.150, {1.6 - closer, -6.8 + aside, 9.4}, {9, -2, 18 + tip}}, {.190, {3, -7.2, 9.8}, {7, -4, 22}}});
	}
	else
	{
		s.Gun.push_back({.035, {-.9, .5, -1.5}, {-3.5, 1.5, -7}});
	}
	s.Events.push_back({strip + .006, GunSound::MagazineOut, {-4, -14, -54}, {-32, 5, 20}, {0, -1, -3}});
	s.Events.push_back({mouth, GunSound::MagazineIn, {2, 4, 14}, {10, 5, -8}, {}, 0, true});
	s.Events.push_back({seat - .003, GunSound::MagazineIn, {6, 5, 70}, {50, -10, -44}, {-3, 2, 12}, 5});
	s.Hand.push_back({take, seat + (empty ? .022 : .066), grip, GunPart::Magazine, {0, -5, -4}});
	s.Gun.insert(s.Gun.end(), {bench.Gun(take - .005, {0, 0, .4}, {1, 0, 2}), bench.Gun(strip, {.2, 0, .3}, {1, -1, 2}), bench.Gun(strip + .070, {-.6, 1.0, -1.7}, {-4, 3, -5}), bench.Gun(vest + .03, {-1.0, 1.7, -2.6}, {-7, 4, -10}),
		bench.Gun(mouth - .08, {-.1, .3, -.9}, {-1, 1, 0}), bench.Gun(mouth, {.5, -.5, .8}, {3, -2, 6}), bench.Gun(seat + .01, {.4, -.3, .6}, {2, -1, 3})});
	if (empty)
	{
		// The slap: the arm winds up over the gun and the flat hand comes down on the locked handle.
		s.Hand.push_back({.846, .866, leftHanded ? HandPoint{{7.4, -3.6, 5.6}, {.86, .48, -.04}, {.1, -.1, -.98}, LeftGrip::Open} : HandPoint{{7.6, -6.6, 2.4}, {.86, .40, .18}, {.1, .45, -.88}, LeftGrip::Open}, GunPart::Body, {-2, -4, 11}, true});
		const double tip = leftHanded ? -18.0 : 0.0;
		s.Gun.insert(s.Gun.end(), {{.795, {3.2, -7, 10}, {5, -3, 14 + tip}}, {.838, {3, -7, 10.4}, {6, -3, 12 + tip}}, {.880, {2.4, -5.6, 7}, {2, -2, 10}}, {.940, {.6, -.9, .9}, {1, 0, 2}}, {.980, {}, {}}});
	}
	else
	{
		s.Events.push_back({seat + .045, GunSound::MagazineOut, {-2, -5, -28}, {-18, 3, 10}, {}, 0, true});
		s.Gun.insert(s.Gun.end(), {bench.Gun(seat + .066, {0, .2, -.2}, {0, 0, -2}), {.885, {2.6, -3.4, 4.2}, {6, -5, 17}}, {.945, {.3, -.2, .3}, {1, -.5, 2}}, {.975, {}, {}}});
	}
	s.Events.push_back({empty ? .968 : .930, GunSound::Draw, {3, 5, 20}, {16, -5, -13}, {0, 0, 2}, 0, true});
	s.Hand.push_back(empty ? AtRest(Id, .968, 1.0, {1, -5, -2}) : AtRest(Id, .930, 1.0, {1, -6, -4}));
	return s;
}

/** The pistol lets its magazine fall while the hand is on its way to the next, and gets it home with the flat hand below. */
inline Script PistolReload(bool empty)
{
	constexpr WeaponId Id = WeaponId::Glock17;
	const GunWorks& works = WorksOf(Id);
	const Bench bench{Id, {-3, -8, 15.5}, {16, -14, 46}};
	const HandPoint grip = MagazineHand(Id);
	const Vec3 out = works.MagazineOut;
	const double seat = SeatShare(Id, empty), vest = empty ? .270 : .290, mouth = seat - .120;
	Script s;
	s.Seconds = GetWeapon(Id).ReloadSeconds;

	s.DropAt = empty ? .118 : .128;
	s.Events = {{s.DropAt, GunSound::MagazineOut, {-6, 8, 24}, {34, -8, -50}, {0, 0, 2}}}; // a flick of the wrist helps it out
	s.SwapAt = vest + .025;
	s.New = {bench.InView(vest + .03, {15, -14, -29}, {-26, 8, 20}), bench.InView(vest + (mouth - vest) * .42, {26, -13, -20}, {-20, 6, 14}), {mouth - .085, out * 13.0 + Vec3{-1.6, -3.0, 0}, {-12, 4, 8}},
		{mouth - .012, out * 8.2 + Vec3{-.3, -.5, 0}, {-6, 1, 3}}, {mouth + .010, out * 7.4, {-2, 0, 0}}, {mouth + .050, out * 5.6, {0, 0, 0}}, {seat - .022, out * 5.0, {}}, {seat - .012, out * 3.4, {}}, {seat, {}, {}}, {seat + .010, out * -.2, {}},
		{seat + .040, {}, {}}};
	s.Events.push_back({mouth, GunSound::MagazineIn, {2, 4, 16}, {16, 6, -12}, {}, 0, true});
	s.Events.push_back({seat - .003, GunSound::MagazineIn, {8, 6, 86}, {110, -16, -60}, {-2, 1, 11}, 5});

	// In with the fingers, and home with the flat hand below it: the fist would not fit past the grip.
	const HandPoint push{Vec3{-4.6, 0, -12.6} + Vec3{-5.2, -3.6, -2.6}, {.86, .45, .22}, {-.22, -.05, .97}, LeftGrip::Open};
	s.Hand = {AtRest(Id, 0, .012), {vest, mouth + .040, grip, GunPart::Magazine, {-1, -5, -3}}, {seat - .020, seat + .030, push, GunPart::Magazine, {-1.5, -2, -5.5}, true}};
	s.Gun = {{0, {}, {}}, {.040, {-1.4, .6, -1.4}, {-6, 2, -8}}, bench.Gun(.105, {.5, 0, 1.2}, {4, 0, 3}), bench.Gun(.165, {.3, -.4, 1.4}, {7, -2, 8}), bench.Gun(vest, {-1.4, 1.2, -2.2}, {-6, 3, -10}),
		bench.Gun(mouth - .10, {-.8, .8, -1.5}, {-4, 2, -4}), bench.Gun(mouth, {.3, -.4, .4}, {3, -2, 4}), bench.Gun(seat - .03, {.2, -.2, -.3}, {1, -1, 2}), bench.Gun(seat + .012, {.4, 0, .9}, {3, 0, -2})};
	if (empty)
	{
		s.TakesBolt = true;
		s.Bolt = {0, 0, .845, .022};
		s.Events.push_back({.850, GunSound::BoltForward, {48, 0, -4}, {-90, 6, 14}, {3, 0, -2}, -3});
		s.Gun.insert(s.Gun.end(), {{.790, {-3.6, -5.6, 9.6}, {11, -8, 22}}, {.840, {-4.2, -4.6, 7.6}, {12, -6, 16}}, {.885, {-2.4, -2.4, 3.4}, {4, -3, 8}}, {.945, {-.4, -.2, .4}, {.8, 0, 1}}, {.975, {}, {}}});
	}
	else
	{
		s.Gun.insert(s.Gun.end(), {{.830, {-3.4, -5.0, 9.4}, {10, -8, 24}}, {.900, {-1.6, -1.6, 2.8}, {4, -3, 8}}, {.950, {-.2, -.1, .3}, {.8, 0, 1}}, {.975, {}, {}}});
	}
	const double back = empty ? .930 : .925;
	s.Events.push_back({back, GunSound::Draw, {8, 4, 12}, {26, -10, -12}, {0, 0, 1}, 0, true});
	s.Hand.push_back(AtRest(Id, back, 1.0, {-1, -4, -3}));
	return s;
}

inline Script MagazineReload(WeaponId id, bool empty, bool leftHanded = false)
{
	switch (id)
	{
	case WeaponId::AKM: return KalashnikovReload(empty, leftHanded);
	case WeaponId::MP5A3: return SubmachineGunReload(empty, leftHanded);
	case WeaponId::Glock17: return PistolReload(empty); // its catches are for both hands
	default: return RifleReload(empty, leftHanded);
	}
}

/** One shell. The first into an empty gun goes through the open side straight to the chamber, the others into the tube. */
inline Script ShellReload(int rounds, bool leftHanded = false)
{
	const WeaponId id = WeaponId::M870;
	const bool chamber = rounds == 0, last = rounds >= GetWeapon(id).MagazineSize, first = rounds == 1;
	Script s;
	s.Seconds = GetWeapon(id).ReloadSeconds;
	s.Magazine = false;
	HandPoint shell = MagazineHand(id);
	// The side that is fed looks at the eye: the open ejection port, or the way into the tube below.
	const bool near = chamber && leftHanded; // the port looks at the eye by itself
	const Vec3 up = near ? Vec3{4, -9, 10} : chamber ? Vec3{4, -16, 10} : Vec3{5, -6, 11.5}, lean = near ? Vec3{9, -9, 26} : chamber ? Vec3{9, 12, -34} : Vec3{9, -17, 64};
	const Vec3 belt = FromView({14, -17, -30}, HipHold(id) + up, lean);
	const auto at = [&](double t, const Vec3& more = {}, const Vec3& turn = {}) { return MotionKey{t, up + more, lean + turn}; };
	const auto key = [](double t, const Vec3& place, double pitch, double roll = 0.0) { return MotionKey{t, place, {pitch, 0, roll}}; };
	s.SwapAt = .30;
	if (chamber)
	{
		s.New = {key(.36, belt, 20), key(.49, {-1.0, 4.6, -3.2}, 16, -25), key(.59, {3.6, 3.4, .5}, 4, -30), key(.66, {4.5, 1.0, .4}, 0, -30)};
		if (leftHanded)
		{
			s.New = {key(.36, belt, 20, -30), key(.49, {-1.6, -6.0, -2.4}, 14, -20), key(.59, {3.4, -3.6, .5}, 4, -14), key(.66, {4.5, -1.0, .4}, 0, -10)};
		}
		s.GoneAt = .72;
		s.Hand = {AtRest(id, 0, .005), {.34, .62, shell, GunPart::Magazine, {-1, -3, -4}}, AtRest(id, .82, 1.0, {3, -3, -5})};
		s.TakesBolt = true;
		s.Bolt = s.Handle = {0, 0, .87, .10};
		s.Events = {{.63, GunSound::ShellIn, {2, -16, -18}, {-8, 4, 26}, {0, 0, -2}}, {.82, GunSound::Draw, {-10, 3, 12}, {10, 0, -10}, {}, 0, true}, {.965, GunSound::BoltForward, {58, 0, -6}, {-52, 4, 14}, {6, 0, -3}, -4}};
		s.Gun = {{0, {}, {}}, {.05, {-2.6, .6, -1.6}, {-4, 2, 6}}, at(.24, {-.4, 0, .4}), at(.42, {-.4, .8, -1.2}, {-3, 2, 3}), at(.60, {.2, 0, .6}, {2, 0, -2}), at(.80, {-1, 1, -.4}, {-2, -1, 4}), at(.86, {-3.6, 1.2, -1}, {-1, -2, 7}), at(1.0, {-3.0, 1, -1.5}, {-6, -3, 10})};
		return s;
	}
	// No two shells go in alike.
	const double odd = Wander(.77 * rounds, 3), even = Wander(.61 * rounds + 4.0, 5), turn = 5.0 * odd;
	// The hand comes from below in the view, so the shell is seen going in and not the back of the hand. Its nose finds the
	// way in, and the thumb pushes it past the catch.
	s.New = {key(first ? .36 : .32, belt, 28, -46), key(.47 + .012 * even, {-3.0 + .8 * even, -3.0 + .7 * odd, -14.0}, 22 + turn, -47), key(.565, {-.6, -.5, -7.0}, 15 + .4 * turn, -44), key(.610, {.2, 0, -5.4}, 12, -42),
		key(.655, {2.0, 0, -4.3}, 7, -40), key(.695, {5.0, 0, -3.2}, 2, -37), key(.725, {8.0, 0, -2.9}, 0, -36), key(.80, {8.2, 0, -2.9}, 0, -36)};
	s.GoneAt = .80;
	const HandPoint pocket = shell.In(TurnedFrame(belt, {24, 0, -46}));
	const auto waiting = [&](double arrive, double leave) { return HandStop{arrive, leave, pocket, GunPart::Body, {-4, -5, -4}}; };
	s.Hand = {first ? AtRest(id, 0, .01) : waiting(0, .01), {first ? .34 : .30, .765, shell, GunPart::Magazine, first ? Vec3{-1, -3, -4} : Vec3{}}, last ? AtRest(id, .97, 1.0, {1, -3, -4}) : waiting(1.0, 1.01)};
	s.Events = {{.608, GunSound::ShellIn, {3, 2, 12}, {8, 3, -8}, {}, 0, true}, {.722, GunSound::ShellIn, {26 + 5 * odd, 3, 34 + 6 * even}, {30, -4, -24 + 8 * odd}, {-1, .5, 4}, 2 + odd}};
	s.Gun = {at(.02, {-.3, .3, -.4}, {-1, 0, -2}), at(.30, {-.7, .8 + .3 * odd, -1.8}, {-4, 2, -6 + 2 * even}), at(.52, {-.1, .2, -.6}, {-1, 1, -1}), at(.62, {.3, -.2, .5 + .2 * even}, {2, -1, 3 + 2 * odd}), at(.74, {.8, 0, .7}, {2, 0, 1}), at(.98, {-.3, .3, -.4}, {-1, 0, -2})};
	if (first)
	{
		s.Gun.insert(s.Gun.begin(), {{0, {}, {}}, {.05, {-2.6, .5, -1.4}, {-3, 1, -6}}});
		s.Gun.erase(s.Gun.begin() + 2);
	}
	if (last)
	{
		s.Gun.pop_back();
		s.Gun.insert(s.Gun.end(), {{.80, {.8, -2.0, 4.0}, {4, -5, 26}}, {.87, {}, {}}});
		s.Haste = 1.4;
	}
	return s;
}

inline Script Reload(WeaponId id, int rounds, bool leftHanded = false)
{
	return id == WeaponId::M870 ? ShellReload(rounds, leftHanded) : MagazineReload(id, rounds == 0, leftHanded);
}

/** Up from the sling or the holster. The muzzle leads, the weight carries it a little too high, and the left hand joins it on the way. */
inline Script DrawScript(WeaponId id)
{
	const GunWorks& works = WorksOf(id);
	Script s;
	s.Seconds = works.DrawSeconds;
	const HandPoint free{{-16, -17, -12}, {.8, .3, .5}, {0, .7, .7}, LeftGrip::Open};
	if (id == WeaponId::Glock17)
	{
		// Straight up out of the holster, together at the chest, then pressed out.
		s.Gun = {{0, {-32, 8, -27}, {-58, 6, 14}}, {.20, {-27, 3, -10}, {-24, 1, 16}}, {.44, {-17, -4, .5}, {8, -3, 9}}, {.58, {-13, -3.4, 1}, {8, -2, 6}}, {.86, {}, {}}};
		s.Hand = {{0, .10, free, GunPart::Body, {}}, AtRest(id, .54, 1, {1, -3, -1})};
		s.Events = {{.3, GunSound::Draw, {}, {}}, {.54, GunSound::Draw, {4, 10, 6}, {14, 16, -14}, {}, 0, true}, {.86, GunSound::Draw, {-22, 0, 6}, {12, 0, -6}, {}, 0, true}};
	}
	else
	{
		const double heavy = GetWeapon(id).LoadedMassKg / 3.6;
		s.Gun = {{0, {-14, -4, -27}, {-48, -36, 30}}, {.22, {-6, -4, -11}, {-14, -22, 24}}, {.50, {.6, -.6, 1.4 * heavy}, {6 * heavy, -2, 2}}, {.66, {.5, -.2, .8 * heavy}, {3 * heavy, 0, -3}}, {.84, {}, {}}};
		s.Hand = {{0, .08, free, GunPart::Body, {}}, AtRest(id, .62, 1, {2, -6, -5})};
		s.Events = {{.3, GunSound::Draw, {}, {}}, {.62, GunSound::Draw, {5, 6, 26 * heavy}, {22 * heavy, -8, -18}, {0, 0, 2}, 1, true}};
	}
	return s;
}

/** Away again, quicker than it came. */
inline Script HolsterScript(WeaponId id)
{
	Script s;
	s.Seconds = WorksOf(id).DrawSeconds * .5;
	// It turns over in the hands first and then drops away, so that the eye can follow it.
	s.Gun = id == WeaponId::Glock17 ? std::vector<MotionKey>{{0, {}, {}}, {.22, {-6, 1, -1.0}, {10, 1, 10}}, {.72, {-30, 8, -31}, {-52, 6, 12}}, {1, {-33, 8, -36}, {-62, 6, 14}}}
		: std::vector<MotionKey>{{0, {}, {}}, {.22, {-2, -1.0, .6}, {8, -10, 16}}, {.72, {-11, -4, -31}, {-36, -30, 28}}, {1, {-14, -4, -37}, {-50, -34, 28}}};
	s.Hand = {AtRest(id, 0, .06), {.8, 1, {{-16, -17, -12}, {.8, .3, .5}, {0, .7, .7}, LeftGrip::Open}, GunPart::Body, {}}};
	return s;
}
}

// ---------------------------------------------------------------- everything together

/** What the character knows about this frame. */
struct GunInput
{
	WeaponId Wanted = WeaponId::M4A1;
	bool Armed = true;
	int Shots = 0;            // fired this frame
	int Ammo = 0;             // of the gun that Shown() names, after those shots
	bool Reloading = false;   // of the same gun
	bool Chambering = false; // from WeaponAction, like the next one: they let a broken off reload go on where it was
	double ReloadShare = 0.0;
	bool Trigger = false;
	bool Lowered = false;     // both hands busy with something else
	double AimAlpha = 0.0;    // the character's Ads, 0 to 1
	double Handling = 1.0;
	double Crouch = 0.0;
	double KickScale = 1.0;   // less for a gun that rests on something
	double FreeCm = 1e6;      // clear distance ahead of the eye along the aim
	bool Calm = false;        // nothing but a lean takes it to a wall, so it is raised and levelled at the pace of a carried weight
	bool AtEdge = false;      // beside a corner the gun is raised without haste
	bool Low = false;         // the muzzle goes down before a wall and not up
	double OpenSide = 0.0;    // CornerEdge::Side
	double UnderEye = 0.0;    // LowReady::UnderEye
	bool Carried = true;      // by the body alone, and not at an edge or over low cover
	double Haste = 1.0;       // LowReady::Haste
	double WaitsDeg = 0.0;    // LowReady: so far down although there is room
	double YawDeg = 0.0, PitchDeg = 0.0, RollDeg = 0.0; // the view with its recoil
	Vec3 Velocity;            // of the body, in the view's frame, cm/s
	double Side = 1.0;        // HandSwap::Side: 1 with the gun at the right shoulder, -1 at the left one
};

/** A case that flies off, in the gun's frame. */
struct FlyingCase
{
	Vec3 At, Velocity; // cm, cm/s
	Vec3 SpinDeg;      // per second
	WeaponId From = WeaponId::M4A1;
};

struct GunPose
{
	ShapeFrame Gun;                  // in the view's frame
	ShapeFrame Parts[GunPartCount];  // in the gun's
	bool Seen[GunPartCount] = {true, true, true, true, true};
	HandHold Left;                   // in the gun's frame; for LeftGrip::Hold the shape is HoldOf's
	LeftGrip Grip = LeftGrip::Hold;
	std::vector<FlyingCase> Cases;   // that left this frame
	double AimOffPitch = 0.0, AimOffYaw = 0.0; // where the barrel of the last shot pointed beside the line of sight, still up from the shot before
	std::vector<GunSound> Sounds;    // to be heard this frame
	ArmWork Arms;                    // for the player's own arms
	Vec3 Nudge;                      // the head feels a magazine go home or a bolt slam: cm/s along the view's axes, for BodyMotion::Nudge
	double NudgeRoll = 0.0;          // deg/s
};

/**
 * A finger that pulls while the gun comes down from in front of a wall means the target, not the ceiling: the shot
 * waits until the gun is level, which takes a moment, and then goes off even if the finger has let go.
 */
class PatientTrigger
{
public:
	/** Says whether the gun's own trigger is down. A gun that cannot fire anyway hears every pull, for it may start a reload. */
	bool Update(bool finger, bool levelling, bool canFire, bool automatic)
	{
		const bool pulled = finger && !Was;
		Was = finger;
		if (!canFire)
		{
			Waits = false;
			return finger;
		}
		if (levelling)
		{
			Waits |= pulled;
			return finger && !Waits && !automatic; // held since an earlier shot, which must not become another one
		}
		const bool now = finger || Waits;
		Waits = false;
		return now;
	}

private:
	bool Was = false, Waits = false;
};

class WeaponMotion
{
public:
	/** The gun to draw now. It changes behind the player's back, between putting one away and taking the next. */
	WeaponId Shown() const { return Now; }
	bool InHand() const { return Out; }
	/** It is held short enough for something this far ahead of the eye. */
	double RoomCm() const { return Space.At; }
	/** It is up, or drawn back, as far as the room that was given last asks for. */
	bool Fits() const { return Pitch > Meant - 4.0 && Back > MeantBack - 2.0; }
	/** Raised by so much, or less than 0: lowered. */
	double UpDeg() const { return Down ? -Pitch : Pitch; }
	/** The hands hold it lower by so much then. That is along the body, so a lean would take the gun aside with it: whoever places it holds it plumb. */
	double LoweredCm() const { return std::max(-Lowered.z, 0.0); }
	/** How much of the way to the eye it may go: 1 when it is level, 0 when it is raised in front of a wall. */
	double Level() const { return LevelShare; }
	/** Raised so far in front of a wall that the sights say nothing about where a bullet goes. */
	bool Raised() const { return Pitch > MostAstrayDeg; }
	/** Still raised, but there is room again and it is on its way down. */
	bool Levelling() const { return Raised() && Meant <= MostAstrayDeg; }
	/** In both hands and up: only then can it fire or be reloaded. */
	bool Ready() const { return Out && Doing != Action::Draw && Doing != Action::Holster; }
	const GunPose& Pose() const { return Result; }
	/** The magazine or shell as the hand has it: GunPose::Parts, but in the mirror while the gun is in the left hand. */
	const ShapeFrame& InTheHand() const { return Carried; }

	/** Has the gun in hand at once, for whoever starts with it. */
	void Hold(WeaponId id)
	{
		*this = WeaponMotion();
		Now = id;
		Out = true;
	}

	const GunPose& Update(const GunInput& in, double dt)
	{
		dt = Clamp(dt, 1e-5, .1);
		Result.Cases.clear();
		Result.Sounds.clear();
		Result.Nudge = {};
		Result.NudgeRoll = 0.0;
		Left = in.Side < 0.0;
		Change(in);
		const GunWorks& works = WorksOf(Now);
		const WeaponSpec& spec = GetWeapon(Now);
		const double before = Clock;
		if (Doing != Action::None)
		{
			Clock += dt * std::max(in.Handling, .2) / Plan.Seconds;
			for (const GunHandling::Event& event : Plan.Events)
			{
				if (event.T > before && event.T <= Clock)
				{
					if (!event.Quiet)
					{
						Result.Sounds.push_back(event.Sound);
					}
					Knock(event.Push, event.Twist);
					Result.Nudge += event.Head;
					Result.NudgeRoll += event.HeadRoll;
				}
			}
			if (Doing == Action::Draw && Clock >= 1.0)
			{
				Finish();
			}
		}
		Fire(in, works, spec, dt);
		MoveParts(in, works, dt);
		MoveGun(in, works, dt);
		MoveHand(dt);
		MoveArms(in, dt);
		LastYaw = in.YawDeg;
		LastPitch = in.PitchDeg;
		LastVelocity = in.Velocity;
		Fresh = false;
		return Result;
	}

private:
	enum class Action : uint8_t { None, Reload, Draw, Holster };

	/** What was shown a moment ago dies away over what is shown now, so nothing ever jumps. */
	struct Leftover
	{
		Vec3 From;
		double Age = 1.0;

		Vec3 Next(double dt)
		{
			Age += dt;
			const double x = 20.0 * Age;
			return From * ((1.0 + x) * std::exp(-x));
		}
	};

	void Begin(Action action, GunHandling::Script plan)
	{
		Doing = action;
		Plan = std::move(plan);
		Clock = 0.0;
		Fallen = 0.0;
		Cut = true;
	}
	void Finish()
	{
		Doing = Action::None;
		Plan = {};
		Clock = 0.0;
		Cut = true;
	}

	/** Which of the things that can be done with a gun is being done. */
	void Change(const GunInput& in)
	{
		const bool swap = !in.Armed || in.Wanted != Now;
		if (!Out)
		{
			if (in.Armed)
			{
				Now = in.Wanted;
				Out = true;
				Begin(Action::Draw, GunHandling::DrawScript(Now));
				SinceShot = 10.0;
				Fresh = true; // nothing of the last gun carries over
			}
		}
		else if (swap && Doing != Action::Holster)
		{
			Begin(Action::Holster, GunHandling::HolsterScript(Now));
		}
		else if (Doing == Action::Holster && (Clock >= 1.0 || !swap))
		{
			// Another gun, or a change of mind.
			Out = in.Armed;
			if (Out)
			{
				Fresh = swap;
				Now = in.Wanted;
				Begin(Action::Draw, GunHandling::DrawScript(Now));
				if (Fresh)
				{
					SinceShot = 10.0;
				}
				else
				{
					Clock = .4 * (1.0 - Clamp(-Layer[2].At / 27.0, 0.0, 1.0)); // from where it is
				}
			}
		}
		if (Ready())
		{
			if (in.Reloading && (Doing != Action::Reload || (Now == WeaponId::M870 && in.Ammo != ReloadFrom)))
			{
				ReloadFrom = in.Ammo;
				const bool resumed = in.Chambering && in.ReloadShare > SeatShare(Now, true);
				Begin(Action::Reload, GunHandling::Reload(Now, resumed ? 0 : in.Ammo, in.Side < 0.0));
				Clock = resumed ? in.ReloadShare : 0.0;
			}
			else if (!in.Reloading && Doing == Action::Reload)
			{
				Finish();
			}
		}
	}

	void Kick(const Vec3& push, const Vec3& twist)
	{
		const double all[6] = {push.x, push.y, push.z, twist.x, twist.y, twist.z};
		for (int i = 0; i < 6; ++i)
		{
			Recoil[i].Speed += all[i];
		}
	}

	/** A knock while the gun is handled: a part of it is a hard click, and the rest goes through both arms. */
	void Knock(const Vec3& push, const Vec3& twist)
	{
		constexpr double Click = .55;
		Kick(push * Click, twist * Click);
		const double all[6] = {push.x, push.y, push.z, twist.x, twist.y, twist.z};
		for (int i = 0; i < 6; ++i)
		{
			Layer[i].Speed += all[i] * (1.0 - Click);
		}
		Elbow[0].Speed += 1.6 * Length(push);
		Elbow[1].Speed += 1.1 * Length(push);
	}

	/** The bullet's momentum goes into the gun and whatever holds it: back along the bore, and up around the support below it. */
	void Fire(const GunInput& in, const GunWorks& works, const WeaponSpec& spec, double dt)
	{
		SinceShot += dt;
		const auto eject = [&]
		{
			const Vec3 v = works.CaseVelocity;
			Result.Cases.push_back({works.Port, {v.x * Dice.Range(.8, 1.2), v.y * Dice.Range(.85, 1.15), v.z * Dice.Range(.75, 1.25)},
				{Dice.Range(-900, 900), Dice.Range(900, 2200), Dice.Range(-600, 600)}, Now});
			CaseIn = false;
		};
		for (int shot = 0; shot < in.Shots; ++shot)
		{
			if (CaseIn)
			{
				eject(); // a slow frame held two shots
			}
			const double momentum = spec.RecoilVelocity() * spec.LoadedMassKg, mass = spec.LoadedMassKg + works.BodyMassKg;
			// The same control over the gun as in PeakCharacter's kick of the view.
			const double control = std::pow(std::max(in.Handling, .15), .7) * (1.0 + .18 * in.Crouch) * Lerp(.85, 1.0, in.AimAlpha) / in.KickScale;
			Result.AimOffPitch = SoftLimit(Recoil[3].At, 12.0); // the bullet is gone before its own kick moves anything
			Result.AimOffYaw = SoftLimit(Recoil[4].At, 5.0);
			const double back = PushScale * 100.0 * momentum / mass / control;
			const double radius = works.TurnRadiusCm / 100.0;
			const double turn = (Now == WeaponId::Glock17 ? 1.35 : FlipScale) * momentum * works.BoreOverSupport / 100.0 / (mass * radius * radius) * RadToDeg / control;
			const double side = Dice.Range(-.06, .12);
			Kick({-back, back * side * .12, back * .16}, {turn * Dice.Range(.9, 1.1), turn * side, turn * Dice.Range(-.55, -.15)});
			// What is loose between two hands also rattles, and the elbows take their share.
			const double rattle = Clamp(back / 110.0, .3, 1.6) * Lerp(1.0, .4, in.AimAlpha);
			Rattle[0].Speed += rattle * 10.0 * (Dice.Unit() < .5 ? -1.0 : 1.0);
			Rattle[1].Speed -= rattle * 9.0;
			Rattle[2].Speed += rattle * 75.0 * (Dice.Unit() < .5 ? -1.0 : 1.0);
			Elbow[0].Speed += 70.0 * rattle;
			Elbow[1].Speed += 120.0 * rattle;
			// The arms behind it swing slower than the gun, and stiffen when shot follows shot. From the hip it wanders with them,
			// at the eye they only let it come back and forth a little along the line of sight.
			const double wander = 1.0 - Clamp(in.AimAlpha, 0.0, 1.0), soft = 1.0 - Clamp(-Layer[0].At / 1.1, 0.0, 1.0), limp = (1.0 - Clamp(Layer[3].At / 4.0, 0.0, 1.0)) * wander;
			Layer[0].Speed -= .14 * std::min(back, 200.0) * soft * Lerp(.30, 1.0, wander);
			Layer[2].Speed += .05 * back * limp;
			Layer[3].Speed += .32 * back * limp;
			Layer[4].Speed += Dice.Range(-.14, .12) * back * wander;
			Layer[5].Speed += Dice.Range(-.34, .24) * back * wander;
			SinceShot = 0.0;
			CaseIn = true;
			Pumped = 0;
		}
		if (CaseIn && SinceShot >= EjectSeconds(Now))
		{
			eject();
		}
		if (Now == WeaponId::M870 && SinceShot < 1.0)
		{
			// Pulling the pump shoves the gun back, and slamming it home drags the muzzle down.
			const double moments[2] = {.29, .47};
			if (Pumped < 2 && SinceShot >= moments[Pumped] && (Pumped == 0 || in.Ammo > 0))
			{
				Kick(Pumped == 0 ? Vec3{-34, 0, -6} : Vec3{42, 0, -4}, Pumped == 0 ? Vec3{26, 0, 10} : Vec3{-34, 0, -6});
				Result.Sounds.push_back(Pumped == 0 ? GunSound::BoltBack : GunSound::BoltForward);
				++Pumped;
			}
		}
	}

	void MoveParts(const GunInput& in, const GunWorks& works, double dt)
	{
		const auto part = [&](GunPart p) -> ShapeFrame& { return Result.Parts[static_cast<int>(p)]; };
		const bool pump = Now == WeaponId::M870;
		double open = BoltCycle(Now, SinceShot), handle = pump ? open : 0.0;
		const double rear = pump ? .30 : works.CycleSeconds * .38;
		if (in.Ammo == 0 && works.StaysOpen && SinceShot >= rear)
		{
			open = pump ? 1.0 : .94; // the catch holds it a little short of the end
			handle = pump ? 1.0 : 0.0;
		}
		if (Doing == Action::Reload && Plan.TakesBolt)
		{
			open = Plan.Bolt.At(Clock) * (works.StaysOpen && !pump ? .94 : 1.0);
			handle = Plan.Handle.At(Clock);
		}
		part(GunPart::Bolt) = {{-works.BoltTravel * open, 0, 0}};
		part(GunPart::Handle) = {{-works.HandleTravel * handle, 0, 0}};
		if (Now == WeaponId::MP5A3)
		{
			// At the end it turns up into its notch.
			const ShapeFrame up = TurnedFrame({}, {0, 0, 48.0 * Ramp(handle, .88, 1.0)});
			const Vec3 tube{0, 0, 2.7};
			part(GunPart::Handle) = {tube - up.Turn(tube) + Vec3{-works.HandleTravel * handle, 0, 0}, up.X, up.Y, up.Z};
		}
		Squeeze.Step(in.Trigger && Ready() ? 1.0 : 0.0, 55.0, 1.0, dt);
		part(GunPart::Trigger) = Around(works.TriggerPin, {-works.TriggerDeg * Clamp(Squeeze.At, 0.0, 1.0), 0, 0});

		bool seen = Doing != Action::Reload ? !pump : Clock < Plan.SwapAt ? Plan.Magazine : Clock < Plan.GoneAt;
		ShapeFrame magazine;
		if (Doing == Action::Reload)
		{
			magazine = On(Clock < Plan.SwapAt ? Plan.Old : Plan.New, Clock);
			if (Clock >= Plan.DropAt && Clock < Plan.SwapAt)
			{
				// Out of the well first if it is still in there, rubbing on its walls, then away as it was let go and down, whichever way the gun is held.
				Fallen += dt;
				const double well = Plan.Old.empty() ? 7.0 : 0.0, slide = well > 0.0 ? .2 : 0.0, free = std::max(Fallen - slide, 0.0);
				const double inWell = well > 0.0 ? well * std::pow(std::min(Fallen / slide, 1.0), 1.7) : 0.0, fall = 490.0 * free * free + (well > 0.0 ? 50.0 : 0.0) * free;
				const ShapeFrame view = TurnedFrame({}, {in.PitchDeg, 0, in.RollDeg * (Left ? -1.0 : 1.0)});
				const Vec3 inView = -Vec3{view.X.z, view.Y.z, view.Z.z}, down{Dot(inView, Result.Gun.X), Dot(inView, Result.Gun.Y), Dot(inView, Result.Gun.Z)};
				magazine = On(Plan.Old, Plan.DropAt).Inside(Around(works.MagazineGrip * .7, Plan.Spin * free));
				magazine.Origin += works.MagazineOut * inWell + Plan.Flung * free + down * fall;
				seen = seen && fall < 110.0;
			}
		}
		Carried = magazine;
		part(GunPart::Magazine) = Left ? InMirror(magazine) : magazine;
		Result.Seen[static_cast<int>(GunPart::Magazine)] = seen && Out;
		Result.Seen[static_cast<int>(GunPart::Handle)] = GunHasPart(Now, GunPart::Handle);
	}

	/** Where a magazine is on its way at a time of the plan, in the gun's frame. */
	static ShapeFrame InMirror(const ShapeFrame& f)
	{
		const auto over = [](const Vec3& v) { return Vec3{v.x, -v.y, v.z}; };
		return {over(f.Origin), over(f.X), -over(f.Y), over(f.Z)};
	}
	ShapeFrame On(const std::vector<MotionKey>& way, double time) const
	{
		const MotionKey key = AlongKeys(way, time);
		ShapeFrame frame = Around(Now == WeaponId::M870 ? Vec3{} : WorksOf(Now).MagazinePivot, key.Turn);
		frame.Origin += key.At;
		return frame;
	}

	/** Turned around a point that stays where it is. */
	static ShapeFrame Around(const Vec3& pivot, const Vec3& turnDeg)
	{
		ShapeFrame frame = TurnedFrame({}, turnDeg);
		frame.Origin = pivot - frame.Turn(pivot);
		return frame;
	}

	void MoveGun(const GunInput& in, const GunWorks& works, double dt)
	{
		const bool pistol = Now == WeaponId::Glock17;
		const double mass = GetWeapon(Now).LoadedMassKg;

		// Near a wall. A gun that cannot be levelled is not on the sights either.
		AimPath aim = AimPathAt(Now, in.AimAlpha);
		const Vec3 hip = HipHold(Now), sighted = SightedHold(Now);
		const double free = Clamp(in.FreeCm, 0.0, 400.0);
		if (Fresh)
		{
			Space.At = free;
		}
		// Room that is suddenly gone counts faster than room that is back.
		Space.Step(free, free < Space.At ? (in.AtEdge ? 17.0 : 26.0) * in.Haste : in.Haste > 1.0 ? 30.0 * in.Haste : 9.0, 1.0, dt);
		if (in.Low != Down)
		{
			// Never through level in front of a wall: the muzzle swings across the chest from one to the other.
			Down = in.Low;
			Pitch = -Pitch;
			PitchSpeed = 0.0;
			Crosses = true;
		}
		const bool drawn = Down && in.Carried;
		ReadyPose level = HighReady(Now, Lerp(hip.x, sighted.x, aim.Share), Space.At, Down, drawn);
		const double roomDeg = level.PitchDeg;
		level.PitchDeg = std::max(level.PitchDeg, in.WaitsDeg);
		const ReadyPose meant = HighReady(Now, Lerp(hip.x, sighted.x, aim.Share), free, Down, drawn);
		Meant = meant.PitchDeg;
		// The first centimetres that a level gun is too long take 20 degrees. The wrists need a moment for them, and the arms
		// for the way back.
		const double haste = in.AtEdge || in.Carried ? 1.0 : 2.0;
		const bool weighs = in.Calm && in.Haste <= 1.0;
		const double calm = weighs ? CalmDegPerSec : (level.PitchDeg < Pitch ? in.Haste : std::max(haste, in.Haste)) * 450.0;
		// It sets off and arrives with its weight.
		const double left = level.PitchDeg - Pitch, brakes = std::sqrt(2.0 * PitchBrake * std::fabs(left)), wanted = Clamp(left / dt, -std::min(calm, brakes), std::min(calm, brakes));
		if (weighs && !Weighed)
		{
			PitchSpeed = PitchSpeed * left > 0.0 ? Clamp(PitchSpeed, -calm, calm) : 0.0; // after haste
		}
		Weighed = weighs;
		PitchSpeed = Fresh ? 0.0 : weighs ? MoveTowards(PitchSpeed, wanted, PitchBrake * dt) : wanted;
		const double pitchBefore = Pitch;
		Pitch = Fresh ? level.PitchDeg : weighs ? Pitch + PitchSpeed * dt : MoveTowards(Pitch, level.PitchDeg, calm * dt);
		Crosses = Crosses && !Fresh && Pitch < level.PitchDeg - .5;
		const double across = Crosses ? std::acos(Clamp(std::cos(level.PitchDeg * DegToRad) / std::cos(Pitch * DegToRad), 0.0, 1.0)) * RadToDeg : 0.0;
		Aside = MoveTowards(Aside, across, 600.0 * dt);
		Pitch = Aside < across - 3.0 ? pitchBefore : Pitch; // it waits for the turn across
		// In haste it goes to the eye while it comes up, and not after that.
		Early = MoveTowards(Early, in.Haste > 1.0 ? 1.0 : 0.0, dt / .06);
		LevelShare = 1.0 - HandEase(std::fabs(Pitch) / Lerp(30.0, 75.0, Early));
		aim.Share *= LevelShare;
		const ReadyPose ready = HighReady(Now, Lerp(hip.x, sighted.x, aim.Share), Space.At, Down, drawn);
		MeantBack = HighReady(Now, Lerp(hip.x, sighted.x, aim.Share), free, Down, drawn).BackCm; // where it is held now, or a long gun that is aimed would never count as short enough
		Back = Fresh ? ready.BackCm : MoveTowards(Back, ready.BackCm, std::max(haste, in.Haste) * 300.0 * dt);
		const double raised = Pitch / 64.0;
		// Slower than the muzzle turns, so that it is out of the way of the wall first.
		const Vec3 lowered = LoweredPlace(Now, Clamp(in.UnderEye, 0.0, 1.0), Ramp(roomDeg, 2.0, 25.0), in.OpenSide * in.Side > 0.0) * (Down && in.Carried ? Ramp(Pitch, 0.0, 45.0) : 0.0) - Lowered;
		Lowered += lowered * (Fresh ? 1.0 : std::min(250.0 * (level.PitchDeg < Pitch ? in.Haste : 1.0) * dt / std::max(Length(lowered), 1e-9), 1.0));
		// All of it together no faster than hands carry a gun, however many reasons there are to move it at once.
		const Vec3 place = hip * (1.0 - aim.Share) + sighted * aim.Share + Vec3{-Back - aim.BackCm, (Down ? 0.0 : -3.0) * raised, -aim.DipCm - (Down ? 0.0 : 5.0 * raised)} + Lowered, way = place - Place;
		const double brisk = level.PitchDeg < Pitch ? in.Haste : LevelShare < 1.0 ? std::min(in.Haste, 1.3) : 1.0;
		const double most = 370.0 * brisk * dt, far = Length(way);
		Place = Fresh || far <= most ? place : Place + way * (most / far);
		if (in.AimAlpha > .999 && LastAim <= .999 && LastAim > 0.0 && !in.AtEdge && !Fresh)
		{
			// The weight arrives a moment after the sights: it sinks into the shoulder, and the barrel stays on the target.
			const double heavy = Clamp(mass / 3.6, .3, 1.1);
			Kick({-20.0 * heavy, 0, -15.0 * heavy}, {0, 0, -46.0 * heavy});
			Elbow[0].Speed += 60.0 * heavy;
			Elbow[1].Speed += 60.0 * heavy;
		}
		LastAim = in.AimAlpha;
		Vec3 at = Place;
		Vec3 turn{UpDeg() - aim.DipCm * 1.4, (Down ? 0.0 : 7.0) * raised - Aside, aim.RollDeg - (Down ? 8.0 : 14.0) * raised};

		Low.Step(in.Lowered && Doing != Action::Reload ? 1.0 : 0.0, 11.0, 1.0, dt);
		at += Vec3{-2, 0, -10} * Low.At;
		turn += Vec3{-28, -8, 4} * Low.At;

		// Whatever is being done with it. The hands know where they want it a moment before it is there.
		constexpr double Ahead = .055;
		FollowHands(Doing != Action::None ? AlongKeys(Plan.Gun, Fresh ? 0.0 : Clock + Ahead / Plan.Seconds) : MotionKey(), mass, dt);
		at += Vec3{Layer[0].At, Layer[1].At, Layer[2].At};
		turn += Vec3{Layer[3].At, Layer[4].At, Layer[5].At};

		// Its inertia: it hangs back when the view turns or the body sets off, and swings past once when that stops. On the
		// sights the bore has to stay on the line of sight, so there only cant and shift show the weight.
		const double loose = 1.0 - aim.Share, slow = 15.5 / std::sqrt(Clamp(mass / 3.5, .3, 1.25));
		if (!Fresh)
		{
			const auto turned = [](double from, double to) { return std::remainder(to - from, 360.0); };
			const Vec3 pushed = in.Velocity - LastVelocity;
			Lag[0].At -= turned(LastPitch, in.PitchDeg) * .36;
			Lag[1].At -= turned(LastYaw, in.YawDeg) * in.Side * .40;
			Lag[2].Speed -= pushed.x * .15;
			Lag[3].Speed -= pushed.y * in.Side * .15;
			Lag[4].Speed -= pushed.z * .2;
		}
		for (DampedSpring& spring : Lag)
		{
			spring.Step(0.0, slow, .50, dt);
		}
		const double lagPitch = SoftLimit(Lag[0].At, 7.0) * loose, lagYaw = SoftLimit(Lag[1].At, 8.5) * loose;
		const Vec3 behind{SoftLimit(Lag[2].At, 4.0), SoftLimit(Lag[3].At, 4.0), SoftLimit(Lag[4].At, 5.0)};
		// The muzzle is the far end of the weight: it lags behind the hands as much as they do behind the body.
		at += behind * Lerp(1.0, .3, aim.Share) + Vec3{0.0, .16 * lagYaw, .16 * lagPitch};
		turn += Vec3{lagPitch - .9 * behind.x * loose, lagYaw + .8 * behind.y * loose, SoftLimit(Lag[1].At, 8.0) * .7 * Lerp(1.0, .25, aim.Share) + behind.y * 1.2 * loose};

		// Recoil: the shoulder is a stiff spring, the wrists behind a pistol a softer one.
		const double stiff = pistol ? 27.0 : 26.0;
		for (int i = 0; i < 6; ++i)
		{
			// The barrel is back on the target before the next shot, the arms come forward behind it.
			Recoil[i].Step(0.0, i < 3 || pistol ? stiff : 38.0, i < 3 ? .78 : pistol ? .85 : .7, dt);
		}
		for (DampedSpring& spring : Rattle)
		{
			spring.Step(0.0, 88.0, .24, dt);
		}
		ShapeFrame shaken = Around(works.Support, {SoftLimit(Recoil[3].At, 12.0), SoftLimit(Recoil[4].At, 5.0), SoftLimit(Recoil[5].At, 8.0) + Rattle[2].At});
		shaken.Origin += Vec3{SoftLimit(Recoil[0].At, 7.0), SoftLimit(Recoil[1].At, 3.0) + Rattle[0].At, SoftLimit(Recoil[2].At, 3.0) + Rattle[1].At};
		Result.Gun = TurnedFrame(at, turn).Inside(shaken);
		const double lower = Down && in.Carried ? StockInView(Now, Result.Gun) * Ramp(Pitch, 0.0, 8.0) : 0.0;
		StockLow = Fresh ? lower : MoveTowards(StockLow, lower, 500.0 * dt);
		Result.Gun.Origin.z -= StockLow;
	}

	/** The gun follows the hands by its weight: a little late, past the place and back. So nothing starts or stops together. */
	void FollowHands(const MotionKey& to, double mass, double dt)
	{
		constexpr double Quick[6] = {17.0, 18.5, 16.0, 21.0, 17.5, 23.0}, Firm[6] = {.70, .72, .64, .60, .66, .62};
		const double quick = Plan.Haste / std::sqrt(Clamp(mass / 3.5, .45, 1.15)), want[6] = {to.At.x, to.At.y, to.At.z, to.Turn.x, to.Turn.y, to.Turn.z};
		const int steps = std::max(1, static_cast<int>(std::ceil(dt * 240.0)));
		for (int i = 0; i < 6; ++i)
		{
			for (int step = 1; step <= steps && !Fresh; ++step)
			{
				Layer[i].Step(Lerp(Goal[i], want[i], (step - .5) / steps), Quick[i] * quick, Firm[i], dt / steps);
			}
			if (Fresh)
			{
				Layer[i] = {want[i], 0.0};
			}
			Goal[i] = want[i];
		}
	}

	/** The left hand in the gun's frame at a time of the plan. */
	HandPoint HandAt(double clock) const
	{
		using namespace GunHandling;
		// It does not run after a magazine that falls, it goes for the next.
		const ShapeFrame carried = Doing != Action::Reload ? ShapeFrame() : On(clock < Plan.SwapAt && !Plan.Old.empty() ? Plan.Old : Plan.New, clock);
		const auto placed = [&](const HandStop& stop)
		{
			const ShapeFrame& drawn = Result.Parts[static_cast<int>(stop.On)];
			return stop.At.In(stop.On == GunPart::Magazine ? carried : stop.Level ? ShapeFrame{{-WorksOf(Now).HandleTravel * Plan.Handle.At(Clock), 0, 0}} : Left ? InMirror(drawn) : drawn);
		};
		if (Doing == Action::None || Plan.Hand.empty())
		{
			return placed(AtRest(Now, 0, 1));
		}
		size_t i = 0;
		while (i + 1 < Plan.Hand.size() && clock >= Plan.Hand[i + 1].Arrive)
		{
			++i;
		}
		HandPoint hand = placed(Plan.Hand[i]);
		if (i + 1 < Plan.Hand.size() && clock > Plan.Hand[i].Leave)
		{
			const HandStop& next = Plan.Hand[i + 1];
			const HandPoint to = placed(next);
			const double seconds = std::max((next.Arrive - Plan.Hand[i].Leave) * Plan.Seconds, 1e-3), u = Ramp(clock, Plan.Hand[i].Leave, next.Arrive);
			// Quick to leave and careful to arrive, but a slap has all its speed in the end.
			const double early = u * (1.0 + .38 * (1.0 - u)), share = next.Strike ? Lerp(HandEase(u), std::pow(u, 2.4), .7) : HandEase(early);
			// It has turned the right way before it is there, opens as it leaves and closes on what it takes.
			const double turned = HandEase(1.25 * early), closes = 1.0 - Clamp(.05 / seconds, .06, .30), arc = 4.0 * share * (1.0 - share);
			const LeftGrip grip = u < .05 ? hand.Grip : u > closes ? to.Grip : LeftGrip::Open;
			hand = {hand.Wrist * (1.0 - share) + to.Wrist * share + next.Arc * arc, hand.Fingers * (1.0 - turned) + to.Fingers * turned, hand.Palm * (1.0 - turned) + to.Palm * turned, grip};
		}
		if (clock >= Plan.DropAt && clock < Plan.SwapAt)
		{
			hand.Grip = LeftGrip::Open; // the falling magazine was let go
		}
		return hand;
	}

	void MoveHand(double dt)
	{
		using namespace GunHandling;
		HandPoint hand = HandAt(Clock);
		if (Fresh)
		{
			for (Leftover& left : HandLeft)
			{
				left = {};
			}
		}
		else if (Cut)
		{
			HandLeft[0] = {ShownHand.Wrist - hand.Wrist, 0.0};
			HandLeft[1] = {Normalized(ShownHand.Fingers) - Normalized(hand.Fingers), 0.0};
			HandLeft[2] = {Normalized(ShownHand.Palm) - Normalized(hand.Palm), 0.0};
		}
		Cut = false;
		hand.Wrist += HandLeft[0].Next(dt);
		hand.Fingers = Normalized(hand.Fingers) + HandLeft[1].Next(dt);
		hand.Palm = Normalized(hand.Palm) + HandLeft[2].Next(dt);
		ShownHand = hand;
		Result.Left = ToHold(Now, hand);
		Result.Grip = hand.Grip;
	}

	/** What shoulders, elbows and fingers of the player do beside that. */
	void MoveArms(const GunInput& in, double dt)
	{
		ArmWork& arms = Result.Arms;
		const double heavy = Clamp(GetWeapon(Now).LoadedMassKg / 3.5, .35, 1.15), back = SoftLimit(Recoil[0].At, 7.0), rise = SoftLimit(Recoil[3].At, 12.0);
		// The shoulder sets off before the hand does: it goes with where the hand will be.
		const ShapeFrame held = TurnedFrame(Place, {});
		const Vec3 rest = GunHandling::RestHand(Now).Wrist, away = Doing == Action::None ? Vec3{} : Result.Gun.Point(HandAt(std::min(Clock + .075 / Plan.Seconds, 1.0)).Wrist) - held.Point(rest);
		const double lead[3] = {Clamp(.14 * away.x, -4.5, 3.0), Clamp(.12 * away.y, -3.0, 2.0), Clamp(.12 * away.z, -3.5, 3.0)};
		for (int i = 0; i < 3; ++i)
		{
			Reach[i].Step(Doing == Action::None ? 0.0 : lead[i], 15.0, .72, dt);
			if (Fresh)
			{
				Reach[i] = {lead[i], 0.0};
			}
		}
		arms.Shoulder[0] = {Reach[0].At + .35 * back, Reach[1].At, Reach[2].At - .10 * back};
		// The other one is behind the stock, or behind a straight arm.
		arms.Shoulder[1] = Vec3{.62 * back + .10 * Layer[0].At, .10 * Layer[1].At, -.16 * back + .13 * Layer[2].At};
		Elbow[0].Step(Clamp(-.75 * away.y - .45 * away.z - .25 * away.x, -14.0, 24.0), 11.0, .45, dt);
		Elbow[1].Step(Clamp(.20 * Layer[5].At, -8.0, 12.0), 13.0, .42, dt);
		arms.ElbowDeg[0] = SoftLimit(Elbow[0].At, 34.0);
		arms.ElbowDeg[1] = SoftLimit(Elbow[1].At, 26.0);
		// The support hand gives way a little less than the gun and pulls it down again.
		const double loose = Now == WeaponId::Glock17 ? .06 : .20;
		arms.Slip = {-loose * back, 0.0, -.6 * loose * rise};
		arms.Trigger = Clamp(Squeeze.At, 0.0, 1.0);

		// Fingers settle on what they hold, every few seconds one after the other.
		Alive += dt;
		const double grips = Alive / 5.6 + .35 * Wander(Alive / 5.6, 70), since = (grips - std::floor(grips)) * 5.6;
		for (int side = 0; side < 2; ++side)
		{
			for (int finger = 0; finger < 5; ++finger)
			{
				const double u = (since - .3 - .085 * (4 - finger)) / (side == 0 ? .55 : .45), lift = u > 0.0 && u < 1.0 ? std::sin(Pi * u) * std::sin(Pi * u) : 0.0;
				const double life = 1.1 * Wander(.42 * Alive + .13 * finger, 60 + 10 * side + finger), firmer = 1.4 * Clamp(-back, 0.0, 3.0);
				arms.Bend[side][finger] = (side == 1 && finger == 1 ? .3 : 1.0) * (life + firmer - (side == 0 ? 7.0 : 3.5) * lift * Lerp(1.0, .3, in.AimAlpha));
			}
		}
		arms.Bend[1][2] += .5 * heavy * arms.Trigger;
		const double press = (Clock - Plan.FingerAt) * Plan.Seconds / .12; // out of the guard, up to the catch and back
		arms.Bend[1][1] -= Doing != Action::None && std::fabs(press) < 1.0 ? 16.0 * (1.0 - press * press) * (1.0 - press * press) : 0.0;
	}

	static constexpr double PushScale = 2.1, FlipScale = 2.4; // shoulder and wrists give more than their mass alone would

	GunPose Result;
	ShapeFrame Carried;
	bool Left = false;      // the gun is in the left hand
	WeaponId Now = WeaponId::M4A1;
	bool Out = false;
	Action Doing = Action::None;
	GunHandling::Script Plan;
	double Clock = 0.0;     // of the plan, 0 to 1
	int ReloadFrom = -1;
	double Fallen = 0.0;    // seconds since the magazine was let go
	double SinceShot = 10.0;
	bool Down = false;   // GunInput::Low. Pitch counts that way then
	double Early = 0.0;
	bool Weighed = false;
	Vec3 Lowered; // LoweredPlace, on the way there
	bool Crosses = false; // from up to down or back
	double Aside = 0.0;  // the muzzle on its way across the chest, degrees
	static constexpr double MostAstrayDeg = 10.0;
	static constexpr double CalmDegPerSec = 230.0, PitchBrake = 2200.0; // the latter per second again
	double PitchSpeed = 0.0;
	double MeantBack = 0.0;
	double StockLow = 0.0; // StockInView // and drawn back
	double Meant = 0.0;     // how far up the room there is now wants it
	bool CaseIn = false;    // a fired case is still in the chamber
	int Pumped = 2;
	bool Cut = false;       // the plan changed: what was shown fades out instead of jumping
	bool Fresh = true;

	DampedSpring Recoil[6]; // x, y, z, pitch, yaw, roll
	DampedSpring Rattle[3]; // y, z, roll
	DampedSpring Lag[5];    // pitch, yaw, x, y, z
	DampedSpring Layer[6];  // x, y, z, pitch, yaw, roll of what is done with the gun
	double Goal[6] = {};    // where the hands wanted those a frame ago
	DampedSpring Reach[3], Elbow[2]; // of the left shoulder, and how far each elbow is out
	double Alive = 0.0;     // seconds
	DampedSpring Squeeze, Low, Space;
	double LevelShare = 1.0, Pitch = 0.0, Back = 0.0;
	Vec3 Place;
	double LastYaw = 0.0, LastPitch = 0.0, LastAim = 0.0;
	Vec3 LastVelocity;
	Leftover HandLeft[3];
	HandPoint ShownHand;
	Random Dice{870};
};

/**
 * The share of ShoulderedHold while a gun is handled. The pouches stay on the vest: a hand that reaches for one draws the gun
 * in to the body, and it goes out again as the hand comes back.
 */
inline double HeldOut(WeaponId id, const GunPose& pose)
{
	const double ahead = pose.Gun.Point(pose.Left.At.Point(pose.Left.Wrist)).x; // of the eye
	const double t = Ramp(ahead, 8.0, id == WeaponId::M870 ? 35.0 : 24.0);
	return t * t * (3.0 - 2.0 * t);
}
}
