// People who run with a gun: hands that stay on it, wrists that a person has, nothing through the body, no jumps.
#include "Check.h"
#include "PersonRig.h"
#include "RunCarry.h"
#include "WeaponMotion.h"

using namespace PeakCore;

namespace
{
constexpr double Dt = 1.0 / 120.0;

double Away(const Vec3& p, const Vec3& a, const Vec3& b)
{
	const Vec3 axis = b - a;
	return Length(p - a - axis * Clamp(Dot(p - a, axis) / Dot(axis, axis), 0.0, 1.0));
}
double AngleDeg(const Vec3& a, const Vec3& b) { return std::acos(Clamp(Dot(Normalized(a), Normalized(b)), -1.0, 1.0)) * RadToDeg; }

struct Runner
{
	Gait Body;
	BodyPose Pose;
	GaitInput In;
	RunCarry Carry;
	GunHold Hold;
	double Speed = 0.0, Aim = 0.0;

	explicit Runner(WeaponId id)
	{
		Hold.Id = id;
		Hold.Firmness = In.Hold = 1.0;
		In.Shouldered = 1.0;
		In.Stance = GunStance(id);
	}
	void Step(double wanted, bool up, double pitch = 0.0)
	{
		Speed = MoveTowards(Speed, wanted, (wanted < Speed ? 1700.0 : 900.0) * Dt);
		Carry.Update(CarriesAcross(up ? GunWish::Used : GunWish::Rests, Speed, Body.Brakes(), Carry.Share() > .5), Body.Phase(), Speed, Dt);
		Aim = MoveTowards(Aim, up ? 1.0 : 0.0, Dt / .3);
		Pose.AimPitchDeg = pitch;
		In.Aim = Aim;
		In.Carry = Carry.Share();
		In.Velocity = {Speed, 0, 0};
		In.Position += In.Velocity * Dt;
		Body.Update(Pose, In, Dt, [](double, double, double) { return GroundPoint{}; });
		const Vec3 foot = Pose.AimPoint({});
		ShapeFrame view{{}, Pose.AimPoint({1, 0, 0}) - foot, Pose.AimPoint({0, 1, 0}) - foot, Pose.AimPoint({0, 0, 1}) - foot};
		view = PersonRig::Turned(view, view.Y, -pitch * DegToRad);
		view.Origin = Pose.EyePoint() + view.Turn(HipHold(Hold.Id) * (1.0 - Aim) + SightedHold(Hold.Id) * Aim + ShoulderedHold(Hold.Id, Aim) + StockSettled(Hold.Id, Aim, Pose.Lean.Posture.Crouch, Pose.Lean.AngleDeg, 1.0));
		Hold.Shouldered = 1.0;
		Hold.Man = Hold.Soldier = true;
		Hold.Gun = Carry.Place(view, Pose.Bones.Chest, Hold.Id);
		Hold.Carried = Carry.Share();
		Hold.Rests = Carry.Rests();
		HoldGun(Pose, Hold);
	}
};

/** Walks with the gun up, runs, sprints, stops and aims, and looks at each frame. */
void TestWholeWay()
{
	for (int w = 0; w < static_cast<int>(WeaponId::Count); ++w)
	{
		const WeaponId id = static_cast<WeaponId>(w);
		Runner r(id);
		const double muzzle = GetWeapon(id).MuzzleForwardCm, butt = id == WeaponId::Glock17 ? -6.0 : id == WeaponId::MP5A3 ? -34.0 : id == WeaponId::M870 ? -36.0 : -30.0;
		double off = 0.0, stretch = 0.0, gunNear = 1e9, passing = 1e9, stockFar = 0.0, armNear = 1e9, armPassing = 1e9, muzzleSpeed = 0.0, handSpeed = 0.0, elbowSpeed = 0.0, turnSpeed = 0.0, twist = 0.0, before = 0.0;
		double wristUp[2] = {}, wrist[2] = {};
		Vec3 lastMuzzle, lastHand[2], lastElbow[2], lastX, lastZ;
		for (int frame = 0; frame < 840; ++frame)
		{
			const double t = frame * Dt;
			const bool up = t < 1.5 || t >= 5.0;
			r.Step(t < 1.5 ? 180.0 : t < 3.0 ? 330.0 : t < 5.0 ? 620.0 : 0.0, up);
			const BodyBones& b = r.Pose.Bones;
			const PersonPose person = PosePerson(PlaceBody(r.Pose, r.Hold), r.Hold);
			const auto zones = BodyZones(r.Pose);
			for (int i = 0; i < 2; ++i)
			{
				const HandHold grip = HoldOf(id, i == 0);
				const Vec3 apart = b.Hand[i].Origin - r.Hold.Gun.Inside(grip.At).Origin;
				const double along = Dot(apart, r.Hold.Gun.X); // the left one lies where the handguard is widest for it, and goes out to its end while the muzzle hangs
				off = std::max(off, Length(apart - r.Hold.Gun.X * (i == 0 ? Clamp(along, -2.5, 6.0) : 0.0)));
				stretch = std::max(stretch, (Length(b.Shoulder[i] - b.Elbow[i]) + Length(b.Elbow[i] - b.Wrist[i])) / (BodyShapes::UpperArmLength * 1.04 + BodyShapes::ForearmLength * 1.06));
				const double bend = AngleDeg(person[static_cast<size_t>(PersonBones::Of(PersonBones::Hand, i))].At.Z, person[static_cast<size_t>(PersonBones::Of(PersonBones::Forearm, i))].At.Z);
				double& most = r.Carry.Share() < .01 ? wristUp[i] : wrist[i];
				most = std::max(most, r.Carry.Share() < .01 || r.Carry.Share() > .5 ? bend : 0.0);
				if (r.Carry.Share() > .5)
				{
					for (size_t k = 2; k < 6; ++k) // thorax to pelvis against the lower half of the arm
					{
						for (double ahead : {0.0, .5, 1.0})
						{
							double& near = r.Carry.Share() > .9 ? armNear : armPassing;
							near = std::min(near, Away(b.Elbow[i] * (1.0 - ahead) + b.Wrist[i] * ahead, zones[k].A, zones[k].B) - zones[k].Radius);
						}
					}
				}
				if (frame > 1)
				{
					handSpeed = std::max(handSpeed, Length(b.Wrist[i] - lastHand[i]) / Dt);
					elbowSpeed = std::max(elbowSpeed, Length(b.Elbow[i] - lastElbow[i]) / Dt);
				}
				lastHand[i] = b.Wrist[i];
				lastElbow[i] = b.Elbow[i];
			}
			if (id != WeaponId::Glock17)
			{
				stockFar = std::max(stockFar, Length(r.Hold.Gun.Point({butt, 0, -5.0}) - b.Chest.Point({13.0, 10.0, 147.0})));
			}
			if (r.Carry.Share() > .3)
			{
				for (double x = id == WeaponId::Glock17 ? butt : butt + 12.0; x <= muzzle; x += 4.0) // the end of a stock rests on the shoulder
				{
					const Vec3 p = r.Hold.Gun.Point({x, 0, x < -10.0 ? -4.0 : 0.0});
					for (const auto& zone : zones)
					{
						if (zone.Id != Zone::LeftArm && zone.Id != Zone::RightArm)
						{
							double& near = r.Carry.Share() > .9 ? gunNear : passing;
							near = std::min(near, Away(p, zone.A, zone.B) - zone.Radius);
						}
					}
				}
			}
			const Vec3 end = r.Hold.Gun.Point({muzzle, 0, 0});
			if (frame > 1)
			{
				const double turned = std::max(AngleDeg(r.Hold.Gun.X, lastX), AngleDeg(r.Hold.Gun.Z, lastZ)) / Dt;
				muzzleSpeed = std::max(muzzleSpeed, Length(end - lastMuzzle) / Dt);
				twist = std::max(twist, std::fabs(turned - before) / Dt);
				turnSpeed = std::max(turnSpeed, turned);
				before = turned;
			}
			lastMuzzle = end;
			lastX = r.Hold.Gun.X;
			lastZ = r.Hold.Gun.Z;
		}
		std::printf("  gun %d: hands %.2f off, arms %.3f long, gun %.1f (on its way %.1f) and arms %.1f (%.1f) from the body, stock %.1f from its place in the shoulder, wrists %.0f %.0f (at the shoulder %.0f %.0f) deg, muzzle %.0f, hands %.0f, elbows %.0f cm/s, turns %.0f deg/s, %.0f deg/s2\n",
			w, off, stretch, gunNear, passing, armNear, armPassing, stockFar, wrist[0], wrist[1], wristUp[0], wristUp[1], muzzleSpeed, handSpeed, elbowSpeed, turnSpeed, twist);
		EXPECT(off < 1.5);
		EXPECT(wristUp[1] < (id == WeaponId::M870 ? 68.0 : 58.0)); // the shotgun has no grip of its own, the hand goes over its straight neck
		EXPECT(wristUp[0] < (id == WeaponId::Glock17 ? 56.0 : 42.0));
		EXPECT(stretch < 1.01);
		EXPECT(gunNear > 3.0); // a vest is that thick
		EXPECT(passing > 0.0);
		EXPECT(stockFar < 15.5); // it stays at the shoulder of somebody who runs, and of somebody who stops, too
		EXPECT(armNear > 2.5);
		EXPECT(armPassing > 0.5); // for a moment, on the way up from the belt
		EXPECT(std::max(wrist[0], wrist[1]) < (id == WeaponId::Glock17 ? 82.0 : 70.0));
		EXPECT(muzzleSpeed < 680.0);
		EXPECT(handSpeed < 450.0);
		EXPECT(elbowSpeed < 450.0);
		EXPECT(turnSpeed < 550.0);
	}
}

/** Aiming in every posture: wrists, bent but not folded arms, the trunk behind the gun, and the eye where it always is. */
void TestStances()
{
	for (int w = 0; w < static_cast<int>(WeaponId::Count); ++w)
	{
		const WeaponId id = static_cast<WeaponId>(w);
		const bool pistol = id == WeaponId::Glock17;
		double wrist[2] = {};
		for (const Vec3& way : {Vec3{0, 0, 0}, Vec3{1, 0, 0}, Vec3{0, 25, 0}, Vec3{0, -25, 0}, Vec3{0, 0, 25}, Vec3{0, 0, -25}}) // crouch, pitch, lean
		{
			Runner r(id), own(id);
			own.In.Shouldered = 0.0;
			for (Runner* one : {&r, &own})
			{
				one->Pose.Lean.Posture.Crouch = way.x;
				one->Pose.Lean.AngleDeg = way.z;
				for (int i = 0; i < 240; ++i)
				{
					one->Step(0.0, true, way.y);
				}
			}
			EXPECT(Length(r.Pose.EyePoint() - own.Pose.EyePoint()) < 1e-9);
			const BodyBones& b = r.Pose.Bones;
			const PersonPose person = PosePerson(PlaceBody(r.Pose, r.Hold), r.Hold);
			for (int i = 0; i < 2; ++i)
			{
				wrist[i] = std::max(wrist[i], AngleDeg(person[static_cast<size_t>(PersonBones::Of(PersonBones::Hand, i))].At.Z, person[static_cast<size_t>(PersonBones::Of(PersonBones::Forearm, i))].At.Z));
				// as it is drawn: the arms of the figure are longer than the plain bones, and so less bent
				const double elbow = 180.0 - AngleDeg(person[static_cast<size_t>(PersonBones::Of(PersonBones::UpperArmTwist, i))].At.Z, person[static_cast<size_t>(PersonBones::Of(PersonBones::Forearm, i))].At.Z);
				EXPECT(elbow > (pistol ? 118.0 : way.y < 0.0 ? 45.0 : 52.0) && elbow < (id == WeaponId::M870 && way.y > 0.0 ? 172.0 : 166.0)); // a long fore-end held up is a long reach
			}
			if (way.x + std::fabs(way.y) + std::fabs(way.z) == 0.0)
			{
				const double bow = std::asin(b.Chest.Z.x) * RadToDeg;
				EXPECT(bow > 8.0 && bow < 17.0); // into the gun, as people do who expect it to kick
				// Only the shoulder behind the stock comes up, and never to the ear. The other one stays down and goes forward after its hand.
				const double rest = Dot(b.Shoulder[0] - b.Chest.Point({0, -18.5, 141}), b.Chest.Z), firing = Dot(b.Shoulder[1] - b.Chest.Point({0, 18.5, 141}), b.Chest.Z);
				EXPECT(firing < (pistol ? 7.5 : 5.0) && (pistol ? rest < 6.0 : rest > -5.5 && rest < 1.0 && firing > rest + 2.0));
				EXPECT(b.Head.Point({-1.5, 0, 150}).x > b.Chest.Point({-1.5, 0, 150}).x + (pistol ? -2.0 : 2.0)); // the head comes forward to the stock
			}
		}
		std::printf("  gun %d aimed in every posture: wrists %.0f %.0f deg\n", w, wrist[0], wrist[1]);
		EXPECT(wrist[0] < (pistol ? 58.0 : 48.0));
		EXPECT(wrist[1] < (id == WeaponId::M870 ? 76.0 : 72.0)); // aimed far down; the hand is closed high on the grip
	}
}

/** The pouches stay on the vest though the gun is held farther out: the hand that reaches for them gets there. */
void TestPouch()
{
	for (int w = 0; w < static_cast<int>(WeaponId::Count); ++w)
	{
		const WeaponId id = static_cast<WeaponId>(w);
		WeaponMotion motion;
		motion.Hold(id);
		GunInput in;
		in.Wanted = id;
		WeaponAction action;
		action.Equip(id);
		for (int frame = 0; frame < 900; ++frame)
		{
			action.Update(Dt, frame % 60 == 0 && action.Ammo() > 3, 1.0);
		}
		double plain = 1e9, shown = 1e9, speed = 0.0, last = 1.0;
		for (int frame = 0; frame < 1200; ++frame)
		{
			if (frame == 60)
			{
				action.StartReload();
			}
			action.Update(Dt, false, 1.0);
			in.Ammo = action.Ammo();
			in.Reloading = action.Reloading();
			in.Chambering = action.Chambering();
			in.ReloadShare = action.ReloadShare();
			const GunPose& pose = motion.Update(in, Dt);
			const double x = pose.Gun.Point(pose.Left.At.Point(pose.Left.Wrist)).x, out = HeldOut(id, pose);
			plain = std::min(plain, x);
			shown = std::min(shown, x + ShoulderedHold(id, 0.0).x * out);
			speed = std::max(speed, std::fabs(out - last) * ShoulderedHold(id, 0.0).x / Dt);
			last = out;
			if (frame == 0 || frame == 1199)
			{
				EXPECT(out > .99);
			}
		}
		std::printf("  gun %d: the hand at the pouch %.1f cm ahead of the eye, %.1f for the player; the gun comes in at %.0f cm/s\n", w, shown, plain, speed);
		EXPECT(shown - plain < 1.0);
		EXPECT(speed < 150.0);
	}
}

/** Letting the gun down and taking it up makes no other joint jump: not more than running without it does. */
void TestJoints()
{
	double most[2][3] = {};
	for (int carried = 0; carried < 2; ++carried)
	{
		Runner r(WeaponId::M4A1);
		Vec3 last[5];
		for (int i = 0; i < 60; ++i) // stands before he sets off
		{
			if (carried == 0)
			{
				r.In.Hold = 0.0;
			}
			r.Step(0.0, true);
		}
		for (int frame = 0; frame < 840; ++frame)
		{
			const double t = frame * Dt;
			const bool up = t < 1.5 || t >= 5.0;
			if (carried == 0)
			{
				r.In.Hold = 0.0;
			}
			r.Step(t < 1.5 ? 180.0 : t < 3.0 ? 330.0 : t < 5.0 ? 620.0 : 0.0, up);
			const BodyBones& b = r.Pose.Bones;
			const Vec3 now[] = {b.Head.Point({0, 0, 165}), b.Chest.Point({0, 0, 125}), b.Pelvis.Point({0, 0, 92}), b.Leg[0][1], b.Leg[1][1]};
			for (int i = 0; i < 5; ++i)
			{
				double& high = most[carried][i == 0 ? 0 : i < 3 ? 1 : 2];
				high = frame > 1 ? std::max(high, Length(now[i] - last[i]) / Dt) : 0.0;
				last[i] = now[i];
			}
		}
	}
	std::printf("  head %.0f, trunk %.0f, knees %.0f cm/s; with free arms %.0f, %.0f, %.0f\n", most[1][0], most[1][1], most[1][2], most[0][0], most[0][1], most[0][2]);
	EXPECT(most[1][0] < 190.0); // when the legs stop him the head goes on for a moment
	EXPECT(most[1][1] < 200.0);
	EXPECT(most[1][2] < most[0][2] * 1.15);
}

/** Down in a quarter to half a second and up again as quickly, also when somebody changes their mind halfway. */
void TestTimes()
{
	RunCarry carry;
	double down = 0.0, up = 0.0;
	for (int i = 0; i < 120; ++i)
	{
		carry.Update(true, 0.0, 600.0, Dt);
		down += carry.Share() < .95 ? Dt : 0.0;
	}
	EXPECT(!carry.AtShoulder());
	for (int i = 0; i < 120; ++i)
	{
		carry.Update(false, 0.0, 600.0, Dt);
		up += carry.AtShoulder() ? 0.0 : Dt;
	}
	std::printf("  down in %.2f s, up in %.2f s\n", down, up);
	EXPECT(down > .25 && down < .45);
	EXPECT(up > .25 && up < .45);
	EXPECT(carry.AtShoulder());

	double last = carry.Share(), lastRate = 0.0, jerk = 0.0;
	for (int i = 0; i < 480; ++i)
	{
		carry.Update((i / 20) % 2 == 0, 0.0, 600.0, Dt);
		const double rate = (carry.Share() - last) / Dt;
		jerk = std::max(jerk, std::fabs(rate - lastRate));
		last = carry.Share();
		lastRate = rate;
	}
	EXPECT(jerk < 1.2); // of 5 at most

	// The same at any frame rate.
	RunCarry fine, coarse;
	for (int i = 0; i < 40; ++i)
	{
		fine.Update(true, 0.0, 600.0, .005);
	}
	for (int i = 0; i < 6; ++i)
	{
		coarse.Update(true, 0.0, 600.0, .2 / 6.0);
	}
	std::printf("  after 0.2 s %.3f at 200 frames a second and %.3f at 30\n", fine.Share(), coarse.Share());
	EXPECT(std::fabs(fine.Share() - coarse.Share()) < .2);
}

void TestWho()
{
	for (const double speed : {0.0, 165.0, 330.0, 620.0})
	{
		EXPECT(CarriesAcross(GunWish::Rests, speed, 0.0, false)); // whoever expects nobody has it down, however slowly he goes
		EXPECT(!CarriesAcross(GunWish::Used, speed, 1.0, true));  // and whoever aims or fires brings it up, however fast
	}
	EXPECT(CarriesAcross(GunWish::Ready, 620.0, 0.0, false));
	EXPECT(!CarriesAcross(GunWish::Ready, 330.0, 0.0, false)); // whoever walks because somebody may come keeps it up
	EXPECT(CarriesAcross(GunWish::Ready, 360.0, 0.0, true));
	EXPECT(CarriesAcross(GunWish::Ready, 100.0, .8, true));    // it stays down until he has come to a halt
	EXPECT(!CarriesAcross(GunWish::Ready, 100.0, .1, true));
}

/** Steps move the muzzle against the chest, and the shoulders turn against the hips while the head looks ahead. */
void TestLives()
{
	Runner r(WeaponId::M4A1);
	Vec3 low{1e9, 1e9, 1e9}, high{-1e9, -1e9, -1e9};
	double turned = 0.0, bow = 0.0, looks = 0.0;
	for (int frame = 0; frame < 480; ++frame)
	{
		r.Step(620.0, false);
		if (frame < 240)
		{
			continue;
		}
		const BodyBones& b = r.Pose.Bones;
		const Vec3 d = r.Hold.Gun.Point({GetWeapon(WeaponId::M4A1).MuzzleForwardCm, 0, 0}) - b.Chest.Origin, at{Dot(d, b.Chest.X), Dot(d, b.Chest.Y), Dot(d, b.Chest.Z)};
		low = {std::min(low.x, at.x), std::min(low.y, at.y), std::min(low.z, at.z)};
		high = {std::max(high.x, at.x), std::max(high.y, at.y), std::max(high.z, at.z)};
		turned = std::max(turned, AngleDeg({b.Chest.Y.x, b.Chest.Y.y, 0}, {b.Pelvis.Y.x, b.Pelvis.Y.y, 0}));
		bow += std::asin(b.Chest.Z.x) * RadToDeg / 240.0;
		looks = std::max(looks, AngleDeg(b.Head.X, {1, 0, 0}));
	}
	std::printf("  sprinting: muzzle moves %.1f aside and %.1f up and down, shoulders %.0f deg against the hips, bows %.0f deg, head %.1f deg off\n", high.y - low.y, high.z - low.z, turned, bow, looks);
	EXPECT(high.y - low.y > 3.0 && high.y - low.y < 13.0);
	EXPECT(high.z - low.z > 1.5 && high.z - low.z < 11.0);
	EXPECT(turned > 18.0 && turned < 45.0);
	EXPECT(bow > 12.0 && bow < 32.0);
	EXPECT(looks < 15.0); // the chin is down, the eyes are not
}
}

int main()
{
	TestWholeWay();
	TestStances();
	TestPouch();
	TestJoints();
	TestTimes();
	TestWho();
	TestLives();
	return Report();
}
