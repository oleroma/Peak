// How guns are handled: that nothing jumps, that everything ends where it belongs, and that the drawing keeps up with
// the rules in Weapons.h at any frame rate.
#include <algorithm>
#include <map>
#include <set>
#include <tuple>

#include "Check.h"
#include "WeaponMotion.h"

using namespace PeakCore;

namespace
{
constexpr WeaponId AllGuns[] = {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870};
constexpr int Of(GunPart part) { return static_cast<int>(part); }

/** A gun with its rules and its motion, driven as PeakCharacter does it. */
struct Shooter
{
	WeaponAction Gun;
	WeaponMotion Motion;
	GunInput In;
	int Cases = 0, Shots = 0;
	std::vector<GunSound> Heard;

	explicit Shooter(WeaponId id)
	{
		Gun.Equip(id);
		Motion.Hold(id);
		In.Wanted = id;
	}
	void Step(double dt, bool trigger = false)
	{
		In.Shots = Gun.Update(dt, trigger, In.Handling);
		In.Trigger = trigger;
		In.Ammo = Gun.Ammo();
		In.Reloading = Gun.Reloading();
		In.Chambering = Gun.Chambering();
		In.ReloadShare = Gun.ReloadShare();
		Motion.Update(In, dt);
		Shots += In.Shots;
		Cases += static_cast<int>(Motion.Pose().Cases.size());
		Heard.insert(Heard.end(), Motion.Pose().Sounds.begin(), Motion.Pose().Sounds.end());
	}
	void Run(double seconds, double dt = 1.0 / 60, bool trigger = false)
	{
		for (double t = 0.0; t < seconds - 1e-9; t += dt)
		{
			Step(dt, trigger);
		}
	}
	/** Shoots until the given number of rounds is left. */
	void Empty(int left)
	{
		while (Gun.Ammo() > left)
		{
			Step(1.0 / 60, true);
			Step(1.0 / 60, Gun.Spec().Mode == FireMode::Auto && Gun.Ammo() > left);
		}
		Run(1.5);
	}
	Vec3 Wrist() const { return Motion.Pose().Gun.Point(Motion.Pose().Left.At.Point(Motion.Pose().Left.Wrist)); }
	bool WasHeard(GunSound sound) const { return std::find(Heard.begin(), Heard.end(), sound) != Heard.end(); }
};

double Off(const ShapeFrame& a, const ShapeFrame& b)
{
	return Length(a.Origin - b.Origin) + 10.0 * (Length(a.X - b.X) + Length(a.Y - b.Y) + Length(a.Z - b.Z));
}
bool Upright(const ShapeFrame& f)
{
	return std::fabs(Length(f.X) - 1.0) < 1e-6 && std::fabs(Length(f.Y) - 1.0) < 1e-6 && std::fabs(Length(f.Z) - 1.0) < 1e-6 && Length(Cross(f.X, f.Y) - f.Z) < 1e-6;
}

void TestSprings()
{
	for (const double damping : {.5, .8, 1.0})
	{
		DampedSpring coarse{3.0, -40.0}, fine = coarse;
		coarse.Step(1.0, 20.0, damping, .1);
		for (int i = 0; i < 100; ++i)
		{
			fine.Step(1.0, 20.0, damping, .001);
		}
		EXPECT_NEAR(coarse.At, fine.At, 1e-9);
		EXPECT_NEAR(coarse.Speed, fine.Speed, 1e-7);
		coarse.Step(1.0, 20.0, damping, 3.0);
		EXPECT_NEAR(coarse.At, 1.0, 1e-6);
	}
	// Keys are met, never overshot, and equal ones are a pause.
	const std::vector<MotionKey> keys{{0, {0, 0, 0}, {}}, {.3, {5, 1, 0}, {}}, {.5, {5, 3, 0}, {}}, {1, {0, 4, 0}, {}}};
	for (double t = 0.0; t <= 1.0; t += .01)
	{
		const Vec3 at = AlongKeys(keys, t).At;
		EXPECT(at.x >= -1e-9 && at.x <= 5.0 + 1e-9 && (t < .3 || t > .5 || at.x > 5.0 - 1e-9));
	}
	EXPECT_NEAR(AlongKeys(keys, .5).At.y, 3.0, 1e-9);
	// The engine's signs: pitch lifts, yaw turns right, roll tips the top to the right.
	EXPECT(TurnedFrame({}, {30, 0, 0}).X.z > .4 && TurnedFrame({}, {0, 30, 0}).X.y > .4 && TurnedFrame({}, {0, 0, 30}).Z.y > .4);
	EXPECT(Upright(TurnedFrame({}, {20, -50, 70})));
}

void TestParts()
{
	for (const WeaponId id : AllGuns)
	{
		const auto model = MakeGunModel(id);
		int triangles = 0;
		for (int i = 0; i < GunPartCount; ++i)
		{
			const ShapeMesh& mesh = model.Parts[i];
			EXPECT((mesh.Triangles() > 0) == GunHasPart(id, static_cast<GunPart>(i)));
			triangles += mesh.Triangles();
			// Closed, and no vertex in two finishes, which the one-slot meshes rely on.
			std::map<std::tuple<long, long, long>, int> points;
			std::map<std::pair<int, int>, int> edges;
			std::map<int, int> slots;
			const auto point = [&](int index)
			{
				const Vec3& p = mesh.Vertices[static_cast<size_t>(index)].At;
				return points.emplace(std::make_tuple(std::lround(p.x * 1e5), std::lround(p.y * 1e5), std::lround(p.z * 1e5)), static_cast<int>(points.size())).first->second;
			};
			bool single = true, known = true;
			for (const ShapeSection& section : mesh.Sections)
			{
				known = known && section.Slot >= 0 && section.Slot < static_cast<int>(GunFinish::Count) && PlainFinish(section.Slot) < 5;
				for (size_t k = 0; k < section.Indices.size(); k += 3)
				{
					for (size_t c = 0; c < 3; ++c)
					{
						single = single && slots.emplace(section.Indices[k + c], section.Slot).first->second == section.Slot;
						const int a = point(section.Indices[k + c]), b = point(section.Indices[k + (c + 1) % 3]);
						++edges[{a, b}];
						--edges[{b, a}];
					}
				}
			}
			EXPECT(single && known);
			EXPECT(std::all_of(edges.begin(), edges.end(), [](const auto& edge) { return edge.second == 0; }));
		}
		EXPECT(triangles <= 6000);
		for (const bool fired : {false, true})
		{
			EXPECT(MakeCartridgeModel(id, fired).Triangles() < 400);
		}
	}
}

void TestAtRest()
{
	for (const WeaponId id : AllGuns)
	{
		Shooter s(id);
		s.Run(1.0);
		EXPECT(Off(s.Motion.Pose().Gun, {HipHold(id)}) < 1e-6);
		EXPECT(Off(s.Motion.Pose().Left.At, HoldOf(id, true).At) < 1e-6);
		EXPECT(s.Motion.Pose().Left.Shape == HoldOf(id, true).Shape && s.Motion.Pose().Grip == LeftGrip::Hold);
		for (int i = 0; i < GunPartCount; ++i)
		{
			EXPECT(Off(s.Motion.Pose().Parts[i], {}) < 1e-6);
		}
		// Aimed, the sights are exactly on the line of sight, or shots would not go where they point.
		s.In.AimAlpha = 1.0;
		s.Run(1.0);
		EXPECT(Off(s.Motion.Pose().Gun, {SightedHold(id)}) < 1e-6);
	}
	double last = 0.0;
	for (double a = 0.0; a <= 1.0; a += .02)
	{
		const double share = AimPathAt(WeaponId::AKM, a).Share;
		EXPECT(share >= last - 1e-12);
		last = share;
	}
	EXPECT(AimPathAt(WeaponId::AKM, .15).Share < AimPathAt(WeaponId::Glock17, .15).Share); // heavy guns start slower
}

void TestFire()
{
	double most[5] = {}, lift[5] = {};
	for (const WeaponId id : AllGuns)
	{
		const int i = static_cast<int>(id);
		Shooter s(id);
		s.In.AimAlpha = 1.0;
		s.Run(.5);
		const Vec3 rest = s.Motion.Pose().Gun.Origin;
		double open = 0.0;
		for (int k = 0; k < 480; ++k)
		{
			s.Step(1.0 / 480, k == 0);
			most[i] = std::max(most[i], rest.x - s.Motion.Pose().Gun.Origin.x);
			lift[i] = std::max(lift[i], std::asin(s.Motion.Pose().Gun.X.z) * RadToDeg);
			open = std::max(open, -s.Motion.Pose().Parts[Of(GunPart::Bolt)].Origin.x);
		}
		EXPECT(s.Shots == 1 && s.Cases == 1);
		EXPECT_NEAR(open, WorksOf(id).BoltTravel, WorksOf(id).BoltTravel * .03);
		EXPECT(most[i] > .6 && most[i] < 7.2);
		EXPECT(lift[i] > .15 && lift[i] < 9.0);
		EXPECT(Off(s.Motion.Pose().Gun, {rest}) < .05); // back on the aim
		EXPECT_NEAR(s.Motion.Pose().Parts[Of(GunPart::Bolt)].Origin.x, 0.0, 1e-9);
	}
	std::printf("  a shot at the eye pushes back %.1f, %.1f, %.1f, %.1f and %.1f cm and lifts %.1f, %.1f, %.1f, %.1f and %.1f degrees\n", most[0], most[1], most[2], most[3], most[4], lift[0], lift[1], lift[2], lift[3], lift[4]);
	// Momentum over mass: the shotgun kicks hardest, the AKM more than the M4, the MP5 least. The pistol flips.
	EXPECT(most[4] > most[1] && most[1] > most[0] && most[0] > most[2]);
	EXPECT(lift[3] > lift[1] && lift[1] > lift[0]);

	// The cycle fits between two shots, and every case comes out, also in a long burst at a low frame rate.
	for (const WeaponId id : AllGuns)
	{
		EXPECT(id == WeaponId::M870 ? BoltCycle(id, 60.0 / GetWeapon(id).RoundsPerMinute) < 1e-9 : WorksOf(id).CycleSeconds <= 60.0 / GetWeapon(id).RoundsPerMinute);
		for (double t = 0.0; t < .6; t += .0005)
		{
			EXPECT(std::fabs(BoltCycle(id, t + .0005) - BoltCycle(id, t)) < .08);
		}
	}
	for (const double dt : {1.0 / 20, 1.0 / 60, 1.0 / 240})
	{
		Shooter s(WeaponId::M4A1);
		double back = 0.0;
		while (s.Gun.Ammo() > 0)
		{
			s.Step(dt, true);
			back = std::max(back, HipHold(WeaponId::M4A1).x - s.Motion.Pose().Gun.Origin.x);
		}
		s.Run(.5);
		EXPECT(s.Cases == 31 && back < 7.0);
	}
	// The last round leaves some guns open.
	for (const WeaponId id : AllGuns)
	{
		Shooter s(id);
		s.Empty(0);
		const double bolt = -s.Motion.Pose().Parts[Of(GunPart::Bolt)].Origin.x;
		EXPECT(WorksOf(id).StaysOpen ? bolt > .9 * WorksOf(id).BoltTravel : bolt == 0.0);
	}
}

/** In a burst the barrel is still up from the shot before, and the bullet goes where it points. */
void TestShotsFollowTheSights()
{
	for (const WeaponId id : AllGuns)
	{
		Shooter s(id), resting(id);
		s.In.AimAlpha = resting.In.AimAlpha = 1.0;
		resting.In.KickScale = .5;
		s.Run(.5);
		resting.Run(.5);
		Vec3 along = s.Motion.Pose().Gun.X;
		double most = 0.0, rested = 0.0;
		int shots = 0;
		for (int i = 0; i < 240 && shots < 6; ++i)
		{
			const bool trigger = GetWeapon(id).Mode == FireMode::Auto || i % 34 < 2;
			s.Step(1.0 / 240, trigger);
			resting.Step(1.0 / 240, trigger);
			if (s.In.Shots > 0)
			{
				const GunPose& pose = s.Motion.Pose();
				EXPECT_NEAR(std::asin(along.z) * RadToDeg, pose.AimOffPitch, .06);
				EXPECT_NEAR(std::atan2(along.y, along.x) * RadToDeg, pose.AimOffYaw, .06);
				EXPECT(shots > 0 || (std::fabs(pose.AimOffPitch) < 1e-6 && std::fabs(pose.AimOffYaw) < 1e-6)); // the first one is true
				most = std::max(most, pose.AimOffPitch);
				rested = std::max(rested, resting.Motion.Pose().AimOffPitch);
				++shots;
			}
			along = s.Motion.Pose().Gun.X;
		}
		std::printf("%s: up to %.2f degrees off, %.2f resting\n", GetWeapon(id).Name, most, rested);
		EXPECT(id == WeaponId::M870 ? most < .05 : most > .10 && most < 1.2);
		EXPECT(id == WeaponId::M870 || rested < .6 * most);
	}
}

/** Arriving on the sights the weight can be seen, and the barrel stays on the target. */
void TestArrivesWithWeight()
{
	for (const WeaponId id : AllGuns)
	{
		Shooter s(id);
		s.Run(.3);
		double sunk = 0.0, astray = 0.0, after = 0.0;
		for (int i = 0; i < 240; ++i)
		{
			s.In.AimAlpha = std::min(1.0, s.In.AimAlpha + 1.0 / 240 / GetWeapon(id).AdsSeconds);
			s.Step(1.0 / 240);
			if (s.In.AimAlpha >= 1.0)
			{
				const ShapeFrame gun = s.Motion.Pose().Gun;
				sunk = std::max(sunk, SightedHold(id).z - gun.Origin.z);
				after += 1.0 / 240;
				if (after > .02)
				{
					astray = std::max(astray, std::hypot(gun.X.y, gun.X.z) * RadToDeg);
				}
				if (after > .25)
				{
					EXPECT(Length(gun.Origin - SightedHold(id)) < .03);
				}
			}
		}
		EXPECT(sunk > .03 && sunk < .6);
		EXPECT(astray < .3);
	}
}

/** Runs one reload and looks at every frame of it. */
void CheckReload(WeaponId id, int left, double dt, double handling, double side)
{
	Shooter s(id);
	s.In.Side = side;
	s.Empty(left);
	s.In.Handling = handling;
	s.Heard.clear();
	s.Gun.StartReload();
	constexpr double Limit = 700.0; // cm/s, quick hands
	Vec3 wrist = s.Wrist(), gun = s.Motion.Pose().Gun.Origin;
	double wristFast = 0.0, gunFast = 0.0, reach = 0.0, away = 0.0;
	bool upright = true, together = true, hidden = false, closed = false;
	int frames = 0;
	const Vec3 shoulder{-8, -20, -23}; // seen from the eye
	while (s.Gun.Reloading() && ++frames < 20000)
	{
		s.Step(dt);
		const GunPose& pose = s.Motion.Pose();
		const ShapeFrame& magazine = s.Motion.InTheHand();
		upright = upright && Upright(pose.Gun) && Upright(pose.Left.At) && Upright(magazine);
		wristFast = std::max(wristFast, Length(s.Wrist() - wrist) / dt);
		gunFast = std::max(gunFast, Length(pose.Gun.Origin - gun) / dt);
		wrist = s.Wrist();
		gun = pose.Gun.Origin;
		reach = std::max(reach, Length(wrist - shoulder));
		away = std::max(away, Length(wrist - pose.Gun.Point(HoldOf(id, true).At.Point(HoldOf(id, true).Wrist))));
		hidden = hidden || !pose.Seen[Of(GunPart::Magazine)] || Length(magazine.Origin) > 15.0;
		closed = closed || pose.Grip != LeftGrip::Hold;
		if (id != WeaponId::M870 && pose.Grip == LeftGrip::Magazine && Length(magazine.Origin) > 3.0 && Length(magazine.Origin) < 24.0)
		{
			// A magazine on its way is in the hand. A pistol's slips a little as the hand opens to push from below.
			const Vec3 palm = pose.Left.At.Point({0, 0, 0});
			together = together && Length(palm - magazine.Point(WorksOf(id).MagazineGrip)) < (id == WeaponId::Glock17 ? 2.0 : 1.0);
		}
	}
	EXPECT(upright && together && hidden && closed);
	EXPECT(dt > .02 || wristFast < Limit);
	EXPECT(dt > .02 || gunFast < 260.0);
	EXPECT(reach < 62.0);  // as far as an arm goes
	EXPECT(away > 14.0);   // the hand really goes somewhere
	EXPECT(id == WeaponId::M870 ? s.WasHeard(GunSound::ShellIn) : s.WasHeard(GunSound::MagazineIn) && s.WasHeard(GunSound::MagazineOut));
	EXPECT(s.WasHeard(GunSound::BoltForward) == (left == 0));
	EXPECT(s.Gun.Ammo() == GetWeapon(id).MagazineSize + (left > 0 || id == WeaponId::M870 ? 1 : 0));
	// When the rules are through, so is the drawing.
	EXPECT(Off(s.Motion.Pose().Gun, {HipHold(id)}) < 2.0);
	s.Run(.5);
	EXPECT(Off(s.Motion.Pose().Gun, {HipHold(id)}) < .05);
	EXPECT(Off(s.Motion.Pose().Left.At, HoldOf(id, true).At) < .05);
	EXPECT(s.Motion.Pose().Seen[Of(GunPart::Magazine)] == (id != WeaponId::M870));
	EXPECT(Off(s.Motion.Pose().Parts[Of(GunPart::Magazine)], {}) < 1e-6 && Off(s.Motion.Pose().Parts[Of(GunPart::Bolt)], {}) < 1e-6);
}

/** Whether a point of the gun can be seen at the default field of view, 90 degrees across a 16:9 picture. */
bool InPicture(const Vec3& inView)
{
	return inView.x > 10.0 && std::fabs(inView.y) < inView.x && std::fabs(inView.z) < inView.x * 9.0 / 16.0;
}

/** A stranger has to see what is done: the well, the old magazine leaving it and the new one coming, for long enough. */
void TestReloadIsSeen()
{
	for (const WeaponId id : AllGuns)
	{
		for (const int left : {0, 3, -1, -4}) // below zero: the same in the left hand, one round more
		{
			Shooter s(id);
			s.In.Side = left < 0 ? -1.0 : 1.0;
			s.Empty(left < 0 ? -1 - left : left);
			s.Gun.StartReload();
			const bool shells = id == WeaponId::M870;
			const Vec3 middle = shells ? Vec3{4, 0, 0} : WorksOf(id).MagazineGrip;
			double well = 0.0, old = 0.0, fresh = 0.0, seconds = 0.0;
			bool changed = false;
			double before = 0.0;
			while (s.Gun.Reloading())
			{
				s.Step(1.0 / 240);
				seconds += 1.0 / 240;
				const GunPose& pose = s.Motion.Pose();
				const ShapeFrame& magazine = s.Motion.InTheHand();
				const double off = Length(magazine.Origin);
				// The old one goes away, then one comes from somewhere else.
				changed = changed || off < before - .02;
				before = off;
				const bool seen = pose.Seen[Of(GunPart::Magazine)] && off > 2.0 && InPicture(pose.Gun.Point(magazine.Point(middle)));
				(changed || shells ? fresh : old) += seen ? 1.0 / 240 : 0.0;
				well += InPicture(pose.Gun.Point(shells ? Vec3{6, 0, -4} : Vec3{8, 0, -4})) ? 1.0 / 240 : 0.0;
			}
			EXPECT(well > .7 * seconds);
			EXPECT(shells || old > .11);
			EXPECT(fresh > .13);
		}
	}
}

/** Broken off at any moment, and taken up again at the bolt, neither gun nor hand jumps. */
void TestCancel()
{
	for (const WeaponId id : AllGuns)
	{
		for (const int left : {0, 3})
		{
			for (double share = .1; share < .95; share += .1)
			{
				Shooter s(id);
				s.Empty(left);
				s.Gun.StartReload();
				s.Run(share * GetWeapon(id).ReloadSeconds, 1.0 / 240);
				s.Gun.CancelReload();
				Vec3 wrist = s.Wrist(), gun = s.Motion.Pose().Gun.Origin;
				double hand = 0.0, body = 0.0;
				for (int i = 0; i < 240; ++i)
				{
					if (i == 60)
					{
						s.Gun.StartReload();
					}
					s.Step(1.0 / 240);
					hand = std::max(hand, Length(s.Wrist() - wrist) * 240);
					body = std::max(body, Length(s.Motion.Pose().Gun.Origin - gun) * 240);
					wrist = s.Wrist();
					gun = s.Motion.Pose().Gun.Origin;
				}
				EXPECT(hand < 1000.0 && body < 300.0);
			}
		}
	}
}

void TestReload()
{
	for (const WeaponId id : AllGuns)
	{
		for (const int left : {0, 3})
		{
			for (const double side : {1.0, -1.0})
			{
				CheckReload(id, left, 1.0 / 240, 1.0, side);
				CheckReload(id, left, 1.0 / 60, 1.0, side);
				CheckReload(id, left, 1.0 / 25, .45, side);
			}
		}
	}
	// A shot in the middle of feeding shells: the hand flows back to the pump.
	Shooter s(WeaponId::M870);
	s.Empty(2);
	s.Gun.StartReload();
	s.Run(.4, 1.0 / 240);
	Vec3 wrist = s.Wrist();
	double fast = 0.0;
	for (int i = 0; i < 480; ++i)
	{
		s.Step(1.0 / 240, i == 0);
		fast = std::max(fast, Length(s.Wrist() - wrist) * 240);
		wrist = s.Wrist();
	}
	EXPECT(s.Gun.Ammo() == 1 && fast < 900.0);
	EXPECT(Off(s.Motion.Pose().Left.At, HoldOf(WeaponId::M870, true).At) < .1);
}

void TestSwap()
{
	for (const WeaponId from : AllGuns)
	{
		for (const WeaponId to : AllGuns)
		{
			if (from == to)
			{
				continue;
			}
			Shooter s(from);
			s.Run(.3);
			s.In.Wanted = to;
			double seconds = 0.0, fast = 0.0;
			bool low = true;
			while (s.Motion.Shown() != to || !s.Motion.Ready())
			{
				const Vec3 was = s.Motion.Pose().Gun.Origin;
				const WeaponId shown = s.Motion.Shown();
				if (shown == to)
				{
					s.Gun.Equip(to);
				}
				s.Step(1.0 / 240);
				if (shown != s.Motion.Shown())
				{
					low = low && was.z < -40.0 && s.Motion.Pose().Gun.Origin.z < -40.0; // nobody sees one gun turn into another
				}
				else
				{
					fast = std::max(fast, Length(s.Motion.Pose().Gun.Origin - was) * 240);
				}
				seconds += 1.0 / 240;
			}
			EXPECT(low && fast < 450.0);
			EXPECT(seconds > .4 && seconds < 1.2);
			s.Run(.5);
			EXPECT(Off(s.Motion.Pose().Gun, {HipHold(to)}) < .05);
		}
	}
	Shooter s(WeaponId::AKM);
	s.In.Armed = false;
	s.Run(1.0);
	EXPECT(!s.Motion.InHand() && !s.Motion.Ready());
	s.In.Armed = true;
	s.Run(1.0);
	EXPECT(s.Motion.Ready());
}

void TestWalls()
{
	for (const WeaponId id : AllGuns)
	{
		const double reach = GetWeapon(id).MuzzleForwardCm;
		ReadyPose before;
		for (double free = 160.0; free > 25.0; free -= .5)
		{
			const double ahead = HipHold(id).x;
			const ReadyPose pose = HighReady(id, ahead, free);
			EXPECT(ahead - pose.BackCm + reach * std::cos(pose.PitchDeg * DegToRad) <= free - 2.9);
			EXPECT(pose.PitchDeg >= before.PitchDeg - 1e-9 && pose.BackCm >= before.BackCm - 1e-9 && pose.PitchDeg < 65.0);
			before = pose;
		}
		Shooter s(id);
		s.In.AimAlpha = 1.0;
		s.Run(.5);
		s.In.FreeCm = SightedHold(id).x + reach * .5;
		s.Run(1.0);
		const ShapeFrame gun = s.Motion.Pose().Gun;
		EXPECT(gun.Point({reach, 0, 0}).x < s.In.FreeCm);
		s.In.FreeCm = 1e6;
		s.Run(1.5);
		EXPECT(Off(s.Motion.Pose().Gun, {SightedHold(id)}) < .05);
	}
}

void TestRaisedGun()
{
	for (const WeaponId id : AllGuns)
	{
		Shooter s(id);
		s.Run(.5);
		EXPECT(!s.Motion.Raised() && !s.Motion.Levelling());
		s.In.FreeCm = HipHold(id).x + GetWeapon(id).MuzzleForwardCm * .5;
		s.Run(1.0);
		const bool raised = s.Motion.Raised(); // a pistol may be short enough drawn back
		EXPECT(raised == (HighReady(id, HipHold(id).x, s.In.FreeCm).PitchDeg > 10.0));
		EXPECT(!s.Motion.Levelling()); // there it stays, and fires where it points
		s.In.FreeCm = 1e6;
		s.Run(.02);
		EXPECT(s.Motion.Levelling() == raised);
		double waits = 0.0;
		while (s.Motion.Levelling() && waits < 1.0)
		{
			s.Run(.01);
			waits += .01;
		}
		std::printf("%s: a shot waits %.2f s at most for the gun to be level\n", GetWeapon(id).Name, waits);
		EXPECT(waits < .3 && !s.Motion.Raised());
	}

	const auto fires = [](WeaponId id, std::initializer_list<std::pair<bool, bool>> frames)
	{
		WeaponAction gun;
		gun.Equip(id);
		PatientTrigger patience;
		int shots = 0;
		for (const auto& [finger, levelling] : frames)
		{
			for (int i = 0; i < 20; ++i)
			{
				shots += gun.Update(.01, patience.Update(finger, levelling, gun.Ammo() > 0, gun.Spec().Mode == FireMode::Auto), 1.0);
			}
		}
		return shots;
	};
	for (const WeaponId id : {WeaponId::Glock17, WeaponId::M870})
	{
		EXPECT(fires(id, {{true, false}, {false, false}}) == 1);
		EXPECT(fires(id, {{false, true}, {true, true}}) == 0);
		EXPECT(fires(id, {{true, true}, {false, true}, {false, false}, {false, false}}) == 1); // a tap is not lost
		EXPECT(fires(id, {{true, true}, {true, false}, {true, false}}) == 1);
		EXPECT(fires(id, {{true, false}, {true, true}, {true, false}, {true, false}}) == 1); // and one pull is one shot
	}
	EXPECT(fires(WeaponId::M4A1, {{true, true}}) == 0);
	EXPECT(fires(WeaponId::M4A1, {{true, true}, {true, false}}) > 1);
	EXPECT(fires(WeaponId::M4A1, {{true, true}, {false, false}, {false, false}}) == 1);
}

void TestInertia()
{
	double behind[5] = {};
	for (const WeaponId id : AllGuns)
	{
		Shooter s(id), aimed(id);
		aimed.In.AimAlpha = 1.0;
		s.Run(.5);
		aimed.Run(.5);
		double past = 0.0, off = 0.0;
		for (int i = 0; i < 240; ++i)
		{
			const double turn = i < 60 ? 200.0 / 240 : 0.0;
			s.In.YawDeg += turn;
			aimed.In.YawDeg += turn;
			s.Step(1.0 / 240);
			aimed.Step(1.0 / 240);
			const double yaw = std::atan2(s.Motion.Pose().Gun.X.y, s.Motion.Pose().Gun.X.x) * RadToDeg;
			behind[static_cast<int>(id)] = std::min(behind[static_cast<int>(id)], yaw);
			past = std::max(past, yaw);
			off = std::max(off, std::fabs(std::atan2(aimed.Motion.Pose().Gun.X.y, aimed.Motion.Pose().Gun.X.x) * RadToDeg));
		}
		EXPECT(behind[static_cast<int>(id)] < -1.0 && past > .1);
		EXPECT(off < .8); // the sights stay with the eye
		s.In.YawDeg += 360.0;
		s.Step(1.0 / 60); // the same direction again
		EXPECT(std::fabs(s.Motion.Pose().Gun.X.y) < .02);
		s.In.Velocity = {0, 0, 0};
		s.Run(1.0);
		EXPECT(Off(s.Motion.Pose().Gun, {HipHold(id)}) < .05);
	}
	EXPECT(behind[1] < behind[3]); // more gun, more lag
}
}

Vec3 Over(const Vec3& v) { return {v.x, -v.y, v.z}; }

/** With the gun in the left hand the gun is still the same gun: its handle, catch and port stay where they are built. */
void TestLeftHandedReload()
{
	for (const WeaponId id : AllGuns)
	{
		for (const int left : {0, 3})
		{
			Shooter one(id), other(id);
			other.In.Side = -1.0;
			for (Shooter* s : {&one, &other})
			{
				s->Empty(left);
				s->Heard.clear();
				s->Gun.StartReload();
			}
			// Where a handle is, with the gun at rest. The palm has to come this near to it while it is pulled.
			const Vec3 knob = id == WeaponId::AKM ? Vec3{11.35, 4.3, 1.45} : Vec3{23.5, -3.1, 3.3};
			const GunPart handle = id == WeaponId::AKM ? GunPart::Bolt : GunPart::Handle;
			double nearest = 1e9, part = 0.0, finger = 0.0, asleep = 0.0;
			while (one.Gun.Reloading() || other.Gun.Reloading())
			{
				one.Step(1.0 / 240);
				other.Step(1.0 / 240);
				const GunPose& a = one.Motion.Pose();
				const GunPose& b = other.Motion.Pose();
				// The drawn magazine is the one in the hand, seen in the mirror; both hands move the works at the same time.
				const ShapeFrame& held = other.Motion.InTheHand();
				const ShapeFrame& drawn = b.Parts[Of(GunPart::Magazine)];
				EXPECT(Upright(drawn) && Length(Over(held.Point({1, 2, 3})) - drawn.Point({1, -2, 3})) < 1e-9);
				part = std::max(part, Length(a.Parts[Of(GunPart::Bolt)].Origin - b.Parts[Of(GunPart::Bolt)].Origin));
				finger = std::max(finger, std::fabs(a.Arms.Bend[1][1] - b.Arms.Bend[1][1]));
				const ShapeFrame& works = b.Parts[Of(handle)];
				if (works.Origin.x < -3.0)
				{
					nearest = std::min(nearest, Length(b.Left.At.Point({0, 0, 0}) - Over(works.Point(knob))));
					asleep += b.Grip == LeftGrip::Hold ? 1.0 : 0.0;
				}
			}
			EXPECT(part < 1e-9);
			EXPECT(one.Heard == other.Heard);
			if (left == 0 && (id == WeaponId::AKM || id == WeaponId::MP5A3))
			{
				EXPECT(nearest < 11.0);
			}
			// Only the M4 has its catch above the trigger finger.
			EXPECT((id == WeaponId::M4A1 && left == 0) == (finger > 10.0));
		}
	}
	// Turning and stepping aside swing the gun the other way in the mirror.
	Shooter one(WeaponId::M4A1), other(WeaponId::M4A1);
	other.In.Side = -1.0;
	for (int i = 0; i < 240; ++i)
	{
		one.In.YawDeg = i * .8;
		other.In.YawDeg = -one.In.YawDeg;
		one.In.RollDeg = 12.0 * std::sin(i * .05);
		other.In.RollDeg = -one.In.RollDeg;
		one.In.Velocity = {200, i > 100 ? 300.0 : 0.0, 0};
		other.In.Velocity = Over(one.In.Velocity);
		one.Step(1.0 / 60);
		other.Step(1.0 / 60);
		EXPECT(Off(one.Motion.Pose().Gun, other.Motion.Pose().Gun) < 1e-9);
	}
}

int main()
{
	TestSprings();
	TestParts();
	TestAtRest();
	TestFire();
	TestShotsFollowTheSights();
	TestArrivesWithWeight();
	TestReload();
	TestReloadIsSeen();
	TestLeftHandedReload();
	TestCancel();
	TestSwap();
	TestWalls();
	TestRaisedGun();
	TestInertia();
	return Report();
}
