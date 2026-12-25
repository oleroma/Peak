// How a gun is handled: what its parts do when it fires, how the hands reload it, and how its weight shows in recoil,
// in turning, near walls and on the way up to the eye. The rules stay in Weapons.h. Whatever is disturbed comes back to
// exactly where the player aims, and AimOff says how far a shot goes astray until then.
// Gun frame as in Weapons.h. View frame: origin at the eye, x along the aim. Turns are pitch, yaw, roll in degrees,
// signed as the engine's.
#pragma once

#include <vector>

#include "BodyModels.h"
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

/** A weight on a damped spring, solved exactly, so it moves the same at every frame rate. */
struct DampedSpring
{
	double At = 0.0, Speed = 0.0;

	void Step(double target, double frequency, double damping, double dt)
	{
		const double x = At - target;
		const double fade = std::exp(-damping * frequency * dt);
		if (damping > .999)
		{
			const double c = Speed + frequency * x;
			At = target + (x + c * dt) * fade;
			Speed = (Speed - c * frequency * dt) * fade;
			return;
		}
		const double w = frequency * std::sqrt(1.0 - damping * damping);
		const double b = (Speed + damping * frequency * x) / w, s = std::sin(w * dt), c = std::cos(w * dt);
		At = target + (x * c + b * s) * fade;
		Speed = (Speed * c - (damping * Speed + frequency * x) * frequency / w * s) * fade;
	}
};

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
};
inline AimPath AimPathAt(WeaponId id, double alpha)
{
	alpha = Clamp(alpha, 0.0, 1.0);
	const double heavy = Clamp(GetWeapon(id).LoadedMassKg / 3.6, .3, 1.1);
	const double share = HandEase(Lerp(alpha, std::sqrt(alpha), .35 * (1.2 - heavy)));
	const double swing = std::sin(Pi * share);
	return {share, 1.3 * heavy * swing, 5.0 * heavy * swing};
}

/** The compressed high ready: first the gun comes back to the body, then its muzzle goes up. */
struct ReadyPose
{
	double BackCm = 0.0, PitchDeg = 0.0;
};
/** For a gun held with the grip this far ahead, so that it ends before something the given distance from the eye. */
inline ReadyPose HighReady(WeaponId id, double gripAhead, double freeCm)
{
	constexpr double Margin = 3.0, MostDeg = 64.0;
	const double back = id == WeaponId::Glock17 ? 20.0 : 9.0, reach = GetWeapon(id).MuzzleForwardCm;
	const double need = gripAhead + reach + Margin - freeCm;
	ReadyPose out;
	if (need <= 0.0)
	{
		return out;
	}
	out.BackCm = std::min(need, back);
	const double left = reach - (need - out.BackCm), least = reach * std::cos(MostDeg * DegToRad);
	out.PitchDeg = std::acos(Clamp(std::max(left, least) / reach, -1.0, 1.0)) * RadToDeg;
	out.BackCm += std::max(least - left, 0.0);
	return out;
}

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
	Vec3 Arc; // how far the way there swings out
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
struct Event
{
	double T;
	GunSound Sound;
	Vec3 Push, Twist; // what it does to the gun, cm/s and deg/s
};

/** One thing done with a gun from start to end, over times from 0 to 1. */
struct Script
{
	double Seconds = 1.0;
	std::vector<MotionKey> Gun;     // added to how the gun is held
	std::vector<HandStop> Hand;
	std::vector<MotionKey> Old, New; // the magazine that goes and the one that comes. At in the gun's frame, only pitch turns
	double SwapAt = 2.0;            // from here on the new one
	double DropAt = 2.0;            // the old one falls
	double GoneAt = 2.0;            // the new one is inside and no longer seen
	bool Magazine = true;           // seen before the swap
	bool TakesBolt = false;         // the bolt follows the pull below, not the last shot
	Pull Bolt, Handle;
	std::vector<Event> Events;
};

inline HandStop AtRest(WeaponId id, double arrive, double leave, const Vec3& arc = {})
{
	return {arrive, leave, RestHand(id), id == WeaponId::M870 ? GunPart::Handle : GunPart::Body, arc};
}

/** Off and on again for guns that are fed by magazines. */
inline Script MagazineReload(WeaponId id, bool empty)
{
	const GunWorks& works = WorksOf(id);
	const bool pistol = id == WeaponId::Glock17, akm = id == WeaponId::AKM, mp5 = id == WeaponId::MP5A3, m4 = id == WeaponId::M4A1;
	Script s;
	s.Seconds = GetWeapon(id).ReloadSeconds;
	const HandPoint grip = MagazineHand(id);
	const Vec3 out = works.MagazineOut;
	const double rock = works.MagazineRockDeg;
	// The gun comes up and towards the middle and lies on its right side, so that well and magazine look at the eye.
	const Vec3 up = pistol ? Vec3{-3, -8, 15.5} : Vec3{7, -9, 11}, lean = pistol ? Vec3{16, -14, 46} : Vec3{13, -13, 50};
	const MotionKey pouch{0, FromView(pistol ? Vec3{16, -13, -27} : Vec3{14, -16, -30}, HipHold(id) + up, lean) - (pistol ? works.MagazineGrip : works.MagazineGrip * .8), {-10, 0, 0}};
	const auto key = [](double t, const Vec3& at, double pitch) { return MotionKey{t, at, {pitch, 0, 0}}; };

	// When things happen. The pistol lets its magazine fall while the hand is on its way to the next. An empty magazine
	// is pulled out and thrown away in plain view, one with rounds left goes back to the pouch.
	const double cock = mp5 && empty ? .17 : 0.0; // the MP5's bolt is locked back first
	double take = 0.0, away = 0.0, fetch = .30;
	const double seat = SeatShare(id, empty); // the rounds count from here on
	if (!pistol)
	{
		take = (empty ? .13 : .15) + cock, away = (empty ? .33 : .40) + cock * .85, fetch = away;
	}

	s.Hand.push_back(AtRest(id, 0, .015));
	if (mp5 && empty)
	{
		const HandPoint cocking{{15.4, -6.3, -1.0}, {.78, .30, .52}, {-.2, .95, -.2}, LeftGrip::Open};
		s.Hand.push_back({.085, .165, cocking, GunPart::Handle, {0, -3, 0}});
		s.TakesBolt = true;
		s.Bolt = s.Handle = {.09, .155, .85, .018};
		s.Events.push_back({.15, GunSound::BoltBack, {-22, 0, 4}, {12, 0, -10}});
		s.Events.push_back({.86, GunSound::BoltForward, {24, 6, -18}, {-26, 10, 0}});
	}
	if (pistol)
	{
		s.DropAt = empty ? .12 : .14;
		s.Events.push_back({s.DropAt, GunSound::MagazineOut, {0, 0, 10}, {6, 0, 0}});
	}
	else
	{
		const Vec3 clear = out * (rock > 0 ? 6.0 : 11.0) + Vec3{-1, -3, 0};
		s.Old = {key(take + .02, {}, 0), key(take + .06, rock > 0 ? Vec3{} : out * 3.5, rock), key(take + .115, clear, rock * .8), key(away, pouch.At, pouch.Turn.x)};
		s.Events.push_back({take + .04, GunSound::MagazineOut, {0, -6, -26}, {rock > 0 ? 24.0 : -10.0, 0, 8}});
		if (empty)
		{
			s.DropAt = take + .115;
		}
	}
	s.SwapAt = fetch + .015;
	const double way = seat - fetch;
	s.New = {key(fetch + .03, pouch.At, pouch.Turn.x), key(fetch + .03 + way * .40, out * 12.0 + Vec3{-2, -4, 0}, rock > 0 ? rock * .8 : -7.0), key(seat - way * .19, rock > 0 ? out * 1.5 : out * 7.0, rock),
		key(seat - way * .13, rock > 0 ? Vec3{} : out * 6.2, rock), key(seat, {}, 0)};
	const Vec3 swing{0, -4, -3};
	if (pistol)
	{
		// In with the fingers, and home with the flat hand below it: the fist would not fit past the grip.
		const HandPoint push{Vec3{-4.6, 0, -12.6} + Vec3{-5.2, -3.6, -2.6}, {.86, .45, .22}, {-.22, -.05, .97}, LeftGrip::Open};
		s.Hand.push_back({fetch, seat - way * .19, grip, GunPart::Magazine, swing});
		s.Hand.push_back({seat - way * .06, seat + .03, push, GunPart::Magazine, {-1, -1, -3}});
	}
	else if (empty)
	{
		s.Hand.push_back({take, s.DropAt, grip, GunPart::Magazine, swing});
		s.Hand.push_back({fetch, seat + .03, grip, GunPart::Magazine, {}});
	}
	else
	{
		s.Hand.push_back({take, seat + .03, grip, GunPart::Magazine, swing});
	}
	s.Events.push_back({seat - .008, GunSound::MagazineIn, {4, 3, pistol ? 34.0 : 26.0}, {pistol ? 60.0 : rock > 0 ? -34.0 : 22.0, 0, -12}});

	double back = seat + (empty && !pistol ? .30 : .20);
	if (empty && m4)
	{
		// The palm slaps the bolt catch on the left of the receiver.
		s.Hand.push_back({.715, .75, {{-5.6, -5.0, -4.6}, {.70, .32, .63}, {-.25, .96, -.1}, LeftGrip::Open}, GunPart::Body, {0, -5, -1}});
		s.TakesBolt = true;
		s.Bolt = {0, 0, .728, .018};
		s.Events.push_back({.74, GunSound::BoltForward, {26, 10, 0}, {-14, 16, 8}});
		back = .93;
	}
	if (empty && akm)
	{
		// Over the top to the handle on the right, back, and let fly.
		s.Hand.push_back({.755, .835, {{8.9, -4.3, 5.7}, {.30, .92, -.16}, {-.62, .10, -.78}, LeftGrip::Open}, GunPart::Bolt, {3, -5, 4}});
		s.TakesBolt = true;
		s.Bolt = {.765, .825, .838, .014};
		s.Events.push_back({.815, GunSound::BoltBack, {-34, 0, 4}, {16, 0, 10}});
		s.Events.push_back({.85, GunSound::BoltForward, {30, 0, 0}, {-20, 0, -6}});
		back = .96;
	}
	if (empty && mp5)
	{
		// The slap: the flat hand comes down on the locked handle.
		s.Hand.push_back({.835, .862, {{7.6, -6.6, 2.4}, {.86, .40, .18}, {.1, .45, -.88}, LeftGrip::Open}, GunPart::Body, {-2, -4, 6}});
		back = .965;
	}
	if (empty && pistol)
	{
		s.TakesBolt = true;
		s.Bolt = {0, 0, .87, .018};
		s.Events.push_back({.88, GunSound::BoltForward, {40, 0, 0}, {-46, 0, 0}});
	}
	s.Hand.push_back(AtRest(id, std::min(back, .975), 1.0, {0, -3, -3}));

	const auto also = [&](double t, const Vec3& at, const Vec3& turn) { return MotionKey{t, up + at, lean + turn}; };
	const auto held = [](double t, const Vec3& at, const Vec3& turn) { return MotionKey{t, at, turn}; };
	s.Gun = {{0, {}, {}}, also(std::max(take, .12), {}, {}), also((take + fetch) / 2 + .08, {0, .6, -.8}, {-3, 1, 3}), also(seat - way * .2, {0, 0, .8}, {2, -1, 0}), also(seat, {.5, 0, 1.0}, {2, 0, -2})};
	// For the bolt it rolls back, until the side that is worked can be seen.
	if (empty && m4)
	{
		s.Gun.push_back(held(.74, {4, -7, 11}, {8, -8, 30}));
	}
	if (empty && akm)
	{
		s.Gun.push_back(held(.74, {4, -11, 10}, {6, 5, -14}));
		s.Gun.push_back(held(.85, {3, -11, 10}, {7, 5, -16}));
	}
	if (empty && mp5)
	{
		s.Gun.insert(s.Gun.begin() + 1, held(.09, {3, -7, 9.5}, {6, -2, 16}));
		s.Gun.push_back(held(.84, {3, -7, 9.5}, {5, -2, 10}));
	}
	s.Gun.push_back({pistol ? .93 : .98, {}, {}});
	return s;
}

/** One shell. The first into an empty gun goes through the open side straight to the chamber, the others into the tube. */
inline Script ShellReload(int rounds)
{
	const WeaponId id = WeaponId::M870;
	const bool chamber = rounds == 0, last = rounds >= GetWeapon(id).MagazineSize, first = rounds == 1;
	Script s;
	s.Seconds = GetWeapon(id).ReloadSeconds;
	s.Magazine = false;
	HandPoint shell = MagazineHand(id);
	// The side that is fed looks at the eye: the open ejection port, or the way into the tube below.
	const Vec3 up = chamber ? Vec3{4, -16, 10} : Vec3{5, -6, 11.5}, lean = chamber ? Vec3{9, 12, -34} : Vec3{9, -17, 64};
	const Vec3 belt = FromView({14, -17, -30}, HipHold(id) + up, lean);
	const auto at = [&](double t, const Vec3& more = {}, const Vec3& turn = {}) { return MotionKey{t, up + more, lean + turn}; };
	const auto key = [](double t, const Vec3& place, double pitch, double roll = 0.0) { return MotionKey{t, place, {pitch, 0, roll}}; };
	s.SwapAt = .30;
	if (chamber)
	{
		s.New = {key(.32, belt, 20), key(.48, {-1.0, 4.6, -3.2}, 16, -25), key(.59, {3.6, 3.4, .5}, 4, -30), key(.66, {4.5, 1.0, .4}, 0, -30)};
		s.GoneAt = .72;
		s.Hand = {AtRest(id, 0, .01), {.30, .62, shell, GunPart::Magazine, {-4, -4, -6}}, AtRest(id, .84, 1.0, {4, -3, -5})};
		s.TakesBolt = true;
		s.Bolt = s.Handle = {0, 0, .85, .12};
		s.Events = {{.64, GunSound::ShellIn, {0, -10, -8}, {0, 0, 8}}, {.965, GunSound::BoltForward, {36, 0, 0}, {-26, 0, 0}}};
		s.Gun = {{0, {}, {}}, at(.25), at(.66, {0, 0, .4}), at(.84, {-4, 1, -1}, {-3, -2, 6}), at(1.0, {-4, 1, -1.5}, {-4, -3, 10})};
		return s;
	}
	// The hand comes from below in the view, so the shell is seen going in and not the back of the hand.
	s.New = {key(.32, belt, 24, -46), key(.50, {-1.6, -2.2, -11.5}, 14, -46), key(.63, {.4, 0, -5.6}, 12, -42), key(.80, {7.4, 0, -2.9}, 0, -36)};
	s.GoneAt = .80;
	const HandPoint pocket = shell.In(TurnedFrame(belt, {24, 0, -46}));
	const auto waiting = [&](double arrive, double leave) { return HandStop{arrive, leave, pocket, GunPart::Body, {-3, -4, -3}}; };
	s.Hand = {first ? AtRest(id, 0, .01) : waiting(0, .01), {.30, .78, shell, GunPart::Magazine, first ? Vec3{-4, -4, -6} : Vec3{}}, last ? AtRest(id, .99, 1.0, {2, -4, -5}) : waiting(1.0, 1.01)};
	s.Events = {{.70, GunSound::ShellIn, {12, 0, 14}, {12, 0, -5}}};
	s.Gun = {at(.02), at(.30, {0, 0, -.5}, {-1, 0, 1}), at(.70, {.6, 0, .4}, {1, 0, 0}), at(.98)};
	if (last)
	{
		s.Gun.back() = {1.0, {}, {}};
	}
	return s;
}

inline Script Reload(WeaponId id, int rounds)
{
	return id == WeaponId::M870 ? ShellReload(rounds) : MagazineReload(id, rounds == 0);
}

/** Up from the sling or the holster. The muzzle leads, comes a little too high and settles; the left hand joins it on the way. */
inline Script DrawScript(WeaponId id)
{
	const GunWorks& works = WorksOf(id);
	Script s;
	s.Seconds = works.DrawSeconds;
	const HandPoint free{{-16, -17, -12}, {.8, .3, .5}, {0, .7, .7}, LeftGrip::Open};
	if (id == WeaponId::Glock17)
	{
		// Straight up out of the holster, together at the chest, then pressed out.
		s.Gun = {{0, {-32, 8, -25}, {-58, 4, 6}}, {.14, {-25, 3, -11}, {-20, 0, 10}}, {.42, {-15, -4, 1}, {9, -2, 5}}, {.92, {.6, 0, .5}, {1.5, 0, 0}}, {1, {}, {}}};
		s.Hand = {{0, .12, free, GunPart::Body, {}}, AtRest(id, .56, 1, {0, -2, 0})};
	}
	else
	{
		const double heavy = GetWeapon(id).LoadedMassKg / 3.6;
		s.Gun = {{0, {-14, -4, -26}, {-46, -34, 24}}, {.25, {-5, -3, -8}, {-8, -16, 13}}, {.60, {.8, 0, 2.3 * heavy}, {6.5 * heavy, 1, -4}}, {.86, {-.5, 0, -.5 * heavy}, {-1.2 * heavy, 0, 1}}, {1, {}, {}}};
		s.Hand = {{0, .10, free, GunPart::Body, {}}, AtRest(id, .60, 1, {2, -4, -4})};
	}
	s.Events = {{.3, GunSound::Draw, {}, {}}};
	return s;
}

/** Away again, quicker than it came. */
inline Script HolsterScript(WeaponId id)
{
	Script s;
	s.Seconds = WorksOf(id).DrawSeconds * .5;
	// It turns over in the hands first and then drops away, so that the eye can follow it.
	s.Gun = id == WeaponId::Glock17 ? std::vector<MotionKey>{{0, {}, {}}, {.45, {-7, 1, -2.5}, {8, 1, 8}}, {1, {-30, 8, -25}, {-55, 4, 6}}}
		: std::vector<MotionKey>{{0, {}, {}}, {.45, {-2, -1.5, -1.5}, {4, -13, 14}}, {1, {-12, -4, -26}, {-42, -30, 22}}};
	s.Hand = {AtRest(id, 0, .1), {.8, 1, {{-16, -17, -12}, {.8, .3, .5}, {0, .7, .7}, LeftGrip::Open}, GunPart::Body, {}}};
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
	bool AtEdge = false;      // beside a corner the gun is raised without haste
	double YawDeg = 0.0, PitchDeg = 0.0, RollDeg = 0.0; // the view with its recoil
	Vec3 Velocity;            // of the body, in the view's frame, cm/s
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
	/** How much of the way to the eye it may go: 1 when it is level, 0 when it is raised in front of a wall. */
	double Level() const { return LevelShare; }
	/** Raised so far in front of a wall that the sights say nothing about where a bullet goes. */
	bool Raised() const { return Pitch > MostAstrayDeg; }
	/** Still raised, but there is room again and it is on its way down. */
	bool Levelling() const { return Raised() && Meant <= MostAstrayDeg; }
	/** In both hands and up: only then can it fire or be reloaded. */
	bool Ready() const { return Out && Doing != Action::Draw && Doing != Action::Holster; }
	const GunPose& Pose() const { return Result; }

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
					Result.Sounds.push_back(event.Sound);
					Kick(event.Push, event.Twist);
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
		MoveHand();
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
			}
		}
		if (Ready())
		{
			if (in.Reloading && (Doing != Action::Reload || (Now == WeaponId::M870 && in.Ammo != ReloadFrom)))
			{
				ReloadFrom = in.Ammo;
				const bool resumed = in.Chambering && in.ReloadShare > SeatShare(Now, true);
				Begin(Action::Reload, GunHandling::Reload(Now, resumed ? 0 : in.Ammo));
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
		const Vec3 all[2] = {push, twist};
		for (int i = 0; i < 2; ++i)
		{
			Recoil[i * 3].Speed += all[i].x;
			Recoil[i * 3 + 1].Speed += all[i].y;
			Recoil[i * 3 + 2].Speed += all[i].z;
		}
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
		Carried = {};
		if (Doing == Action::Reload)
		{
			const auto on = [&](const std::vector<MotionKey>& way, double time)
			{
				const MotionKey key = AlongKeys(way, time);
				ShapeFrame frame = Around(pump ? Vec3{} : works.MagazinePivot, key.Turn);
				frame.Origin += key.At;
				return frame;
			};
			magazine = on(Clock < Plan.SwapAt ? Plan.Old : Plan.New, Clock);
			// The hand does not run after one that falls, it goes for the next.
			Carried = Clock < Plan.SwapAt && !Plan.Old.empty() ? magazine : on(Plan.New, Clock);
			if (Clock >= Plan.DropAt && Clock < Plan.SwapAt)
			{
				// Out of the well first if it is still in there, rubbing on its walls, then straight down, whichever way the gun is held.
				Fallen += dt;
				const double well = Plan.Old.empty() ? 7.0 : 0.0, slide = well > 0.0 ? .2 : 0.0, free = std::max(Fallen - slide, 0.0);
				const double inWell = well > 0.0 ? well * std::pow(std::min(Fallen / slide, 1.0), 1.7) : 0.0, fall = 490.0 * free * free + (well > 0.0 ? 50.0 : 0.0) * free;
				const ShapeFrame view = TurnedFrame({}, {in.PitchDeg, 0, in.RollDeg});
				const Vec3 inView = -Vec3{view.X.z, view.Y.z, view.Z.z}, down{Dot(inView, Result.Gun.X), Dot(inView, Result.Gun.Y), Dot(inView, Result.Gun.Z)};
				magazine = on(Plan.Old, Plan.DropAt);
				magazine.Origin += works.MagazineOut * inWell + down * fall;
				seen = seen && fall < 110.0;
			}
		}
		part(GunPart::Magazine) = magazine;
		Result.Seen[static_cast<int>(GunPart::Magazine)] = seen && Out;
		Result.Seen[static_cast<int>(GunPart::Handle)] = GunHasPart(Now, GunPart::Handle);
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
		Space.Step(free, free < Space.At ? (in.AtEdge ? 17.0 : 26.0) : 9.0, 1.0, dt);
		const ReadyPose level = HighReady(Now, Lerp(hip.x, sighted.x, aim.Share), Space.At);
		Meant = HighReady(Now, Lerp(hip.x, sighted.x, aim.Share), free).PitchDeg;
		// The first centimetres that a level gun is too long take 20 degrees. The wrists need a moment for them, and the arms
		// for the way back.
		const double haste = in.AtEdge ? 1.0 : 2.0;
		Pitch = Fresh ? level.PitchDeg : MoveTowards(Pitch, level.PitchDeg, (level.PitchDeg < Pitch ? 1.0 : haste) * 450.0 * dt);
		LevelShare = 1.0 - HandEase(Pitch / 30.0);
		aim.Share *= LevelShare;
		const ReadyPose ready = HighReady(Now, Lerp(hip.x, sighted.x, aim.Share), Space.At);
		Back = Fresh ? ready.BackCm : MoveTowards(Back, ready.BackCm, haste * 300.0 * dt);
		const double raised = Pitch / 64.0;
		// All of it together no faster than hands carry a gun, however many reasons there are to move it at once.
		const Vec3 place = hip * (1.0 - aim.Share) + sighted * aim.Share + Vec3{-Back, -3.0 * raised, -aim.DipCm - 5.0 * raised}, way = place - Place;
		const double most = 370.0 * dt, far = Length(way);
		Place = Fresh || far <= most ? place : Place + way * (most / far);
		if (in.AimAlpha > .999 && LastAim <= .999 && LastAim > 0.0 && !in.AtEdge && !Fresh)
		{
			// The weight arrives a moment after the sights: it sinks into the shoulder, and the barrel stays on the target.
			const double heavy = Clamp(mass / 3.6, .3, 1.1);
			Kick({-16.0 * heavy, 0, -11.0 * heavy}, {0, 0, -34.0 * heavy});
		}
		LastAim = in.AimAlpha;
		Vec3 at = Place;
		Vec3 turn{Pitch - aim.DipCm * 1.4, 7.0 * raised, aim.RollDeg - 14.0 * raised};

		Low.Step(in.Lowered && Doing != Action::Reload ? 1.0 : 0.0, 11.0, 1.0, dt);
		at += Vec3{-2, 0, -10} * Low.At;
		turn += Vec3{-28, -8, 4} * Low.At;

		// Whatever is being done with it.
		MotionKey layer;
		if (Doing != Action::None)
		{
			layer = AlongKeys(Plan.Gun, Clock);
		}
		if (Cut && !Fresh)
		{
			GunAt = {ShownAt - layer.At, 0.0};
			GunTurn = {ShownTurn - layer.Turn, 0.0};
		}
		else if (Fresh)
		{
			GunAt = GunTurn = {};
		}
		layer.At += GunAt.Next(dt);
		layer.Turn += GunTurn.Next(dt);
		ShownAt = layer.At;
		ShownTurn = layer.Turn;
		at += layer.At;
		turn += layer.Turn;

		// Its inertia: it hangs back when the view turns and swings a little past when that stops. On the sights the
		// bore has to stay on the line of sight, so there only cant and shift show the weight.
		const double loose = 1.0 - aim.Share, slow = 22.0 / std::sqrt(Clamp(mass / 3.5, .35, 1.2));
		if (!Fresh)
		{
			const auto turned = [](double from, double to) { return std::remainder(to - from, 360.0); };
			const Vec3 pushed = in.Velocity - LastVelocity;
			Lag[0].At -= turned(LastPitch, in.PitchDeg) * .3;
			Lag[1].At -= turned(LastYaw, in.YawDeg) * .3;
			Lag[2].Speed -= pushed.x * .16;
			Lag[3].Speed -= pushed.y * .16;
			Lag[4].Speed -= pushed.z * .2;
		}
		for (DampedSpring& spring : Lag)
		{
			spring.Step(0.0, slow, .65, dt);
		}
		const double lagPitch = SoftLimit(Lag[0].At, 7.0) * loose, lagYaw = SoftLimit(Lag[1].At, 8.0) * loose;
		at += Vec3{SoftLimit(Lag[2].At, 4.0), SoftLimit(Lag[3].At, 4.0), SoftLimit(Lag[4].At, 5.0)} * Lerp(1.0, .3, aim.Share);
		turn += Vec3{lagPitch, lagYaw, SoftLimit(Lag[1].At, 8.0) * .7 * Lerp(1.0, .25, aim.Share) + SoftLimit(Lag[3].At, 4.0) * 1.2 * loose};

		// Recoil: the shoulder is a stiff spring, the wrists behind a pistol a softer one.
		const double stiff = pistol ? 27.0 : 26.0;
		for (int i = 0; i < 6; ++i)
		{
			// The barrel is back on the target before the next shot, the arms come forward behind it.
			Recoil[i].Step(0.0, i < 3 || pistol ? stiff : 38.0, i < 3 ? .78 : pistol ? .85 : .7, dt);
		}
		ShapeFrame shaken = Around(works.Support, {SoftLimit(Recoil[3].At, 12.0), SoftLimit(Recoil[4].At, 5.0), SoftLimit(Recoil[5].At, 8.0)});
		shaken.Origin += Vec3{SoftLimit(Recoil[0].At, 7.0), SoftLimit(Recoil[1].At, 3.0), SoftLimit(Recoil[2].At, 3.0)};
		Result.Gun = TurnedFrame(at, turn).Inside(shaken);
		LastDt = dt;
	}

	void MoveHand()
	{
		using namespace GunHandling;
		const auto placed = [&](const HandStop& stop) { return stop.At.In(stop.On == GunPart::Magazine ? Carried : Result.Parts[static_cast<int>(stop.On)]); };
		HandPoint hand = placed(AtRest(Now, 0, 1));
		if (Doing != Action::None && !Plan.Hand.empty())
		{
			size_t i = 0;
			while (i + 1 < Plan.Hand.size() && Clock >= Plan.Hand[i + 1].Arrive)
			{
				++i;
			}
			hand = placed(Plan.Hand[i]);
			if (i + 1 < Plan.Hand.size() && Clock > Plan.Hand[i].Leave)
			{
				const HandStop& next = Plan.Hand[i + 1];
				const HandPoint to = placed(next);
				const double u = Ramp(Clock, Plan.Hand[i].Leave, next.Arrive), share = HandEase(u);
				// The hand opens as it leaves and closes just before it arrives.
				const LeftGrip grip = u < .3 ? hand.Grip : u > .72 ? to.Grip : LeftGrip::Open;
				hand = {hand.Wrist * (1.0 - share) + to.Wrist * share + next.Arc * (4.0 * share * (1.0 - share)), hand.Fingers * (1.0 - share) + to.Fingers * share,
					hand.Palm * (1.0 - share) + to.Palm * share, grip};
			}
			if (Clock >= Plan.DropAt && Clock < Plan.SwapAt)
			{
				hand.Grip = LeftGrip::Open; // the falling magazine was let go
			}
		}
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
		hand.Wrist += HandLeft[0].Next(LastDt);
		hand.Fingers = Normalized(hand.Fingers) + HandLeft[1].Next(LastDt);
		hand.Palm = Normalized(hand.Palm) + HandLeft[2].Next(LastDt);
		ShownHand = hand;
		Result.Left = ToHold(Now, hand);
		Result.Grip = hand.Grip;
	}

	static constexpr double PushScale = 2.1, FlipScale = 2.4; // shoulder and wrists give more than their mass alone would

	GunPose Result;
	WeaponId Now = WeaponId::M4A1;
	bool Out = false;
	Action Doing = Action::None;
	GunHandling::Script Plan;
	double Clock = 0.0;     // of the plan, 0 to 1
	int ReloadFrom = -1;
	ShapeFrame Carried;     // the magazine as the hand has it
	double Fallen = 0.0;    // seconds since the magazine was let go
	double SinceShot = 10.0;
	static constexpr double MostAstrayDeg = 10.0;
	double Meant = 0.0;     // how far up the room there is now wants it
	bool CaseIn = false;    // a fired case is still in the chamber
	int Pumped = 2;
	bool Cut = false;       // the plan changed: what was shown fades out instead of jumping
	bool Fresh = true;
	double LastDt = 0.0;

	DampedSpring Recoil[6]; // x, y, z, pitch, yaw, roll
	DampedSpring Lag[5];    // pitch, yaw, x, y, z
	DampedSpring Squeeze, Low, Space;
	double LevelShare = 1.0, Pitch = 0.0, Back = 0.0;
	Vec3 Place;
	double LastYaw = 0.0, LastPitch = 0.0, LastAim = 0.0;
	Vec3 LastVelocity;
	Vec3 ShownAt, ShownTurn;
	Leftover GunAt, GunTurn, HandLeft[3];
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
