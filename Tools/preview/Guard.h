// A guard as the game moves him today, without Unreal: what APeakBot tells the body and what APeakCharacter makes of it, step by
// step, in the same order and with the same numbers, on a flat floor without walls. It is there for honest clips, so nothing in
// here may be kinder than the game. Whoever changes PeakCharacter.cpp changes this too.
//
//   Guard guard(WeaponId::M4A1);
//   Guard::Orders orders;
//   orders.Way = {.545, 0, 0}; // 180 cm/s along x
//   guard.Step(orders, 1.0 / 60.0);
//   stage.DrawPerson(crew, guard.Frame(), guard.Drawn());
//   stage.DrawGun(rifle, guard.GunAt(), guard.Gunwork());
#pragma once

#include <functional>
#include <random>

#include "Gait.h"
#include "HandSwap.h"
#include "HitReaction.h"
#include "Motion.h"
#include "Mover.h"
#include "SoldierMotion.h"
#include "StockRest.h"
#include "PersonRig.h"
#include "Physiology.h"
#include "RunCarry.h"
#include "ShotKick.h"
#include "Tactics.h"
#include "WeaponMotion.h"

namespace Preview
{
using namespace PeakCore;

class Guard
{
public:
	/** What the bot wants of the body in one frame. */
	struct Orders
	{
		Vec3 Way;                                  // level, in the world. Its length is the share of the full speed
		double LookYawDeg = 0.0, LookPitchDeg = 0.0; // the body turns with the look
		double GlanceDeg = 0.0;                    // how far that is off the way he stands or walks
		double TurnSpeed = 90.0, TurnPush = 260.0; // of a calm man. Alert 140 and 500, following an enemy 240 and 1500
		double Ease = 1.1;                         // how fast the wish to move grows, per second. 2.4 on the search, 9 in a hurry and in a fight
		double LeanDeg = 0.0;                      // out of cover, positive to the right
		bool Aim = false, GunUp = false, Crouch = false, Sprint = false, Trigger = false;
		bool Alert = false;                        // knows of an enemy or has heard something
		bool LeftHanded = false;                   // the gun belongs in the left hand
	};

	explicit Guard(WeaponId gun, int look = 0, unsigned seed = 1) : Id(gun), Stature(LookOf(look).Stature), Dice(seed)
	{
		Action.Equip(gun);
		Handling.Hold(gun);
	}

	void Put(const Vec3& place, double yawDeg)
	{
		Place = place;
		LookYaw = yawDeg;
	}

	/** From now on he goes where a recorded person went, and does what they did. A null pointer gives him back to the bot. Waiting, he is held in the first frame. */
	void Retrace(const MotionBank* bank, const MotionBank::Clip* clip, bool waits = false)
	{
		Bank = bank;
		Played = clip;
		Frames = 0.0;
		Waits = waits;
	}

	void Step(const Orders& orders, double dt)
	{
		// APeakBot::Tick. Whoever is down wants nothing.
		Wish = Vitals.Conscious() && !Fainted ? orders : Orders();
		if (Vitals.Conscious() && !Fainted)
		{
			double yaw = 0.0, pitch = 0.0;
			Neck.Step(Played ? 0.0 : std::remainder(orders.LookYawDeg - LookYaw, 360.0), orders.LookPitchDeg - LookPitch, orders.TurnSpeed, orders.TurnPush, dt, yaw, pitch);
			LookYaw += yaw;
			LookPitch += pitch;
			const Vec3 missing = orders.Way - Steps;
			Steps += missing * std::min(orders.Ease * dt / std::max(Length(missing), 1e-9), 1.0);
		}
		else
		{
			Steps = {};
			Neck.Stop();
		}
		const double yaw = LookYaw * DegToRad;
		Ahead = Steps.x * std::cos(yaw) + Steps.y * std::sin(yaw);

		// The movement component, then APeakCharacter::Tick.
		Low = WantsLow;
		if (Played)
		{
			const double passes = Waits ? 0.0 : dt;
			Frames += passes * Bank->FramesPerSecond();
			Theirs = Bank->At(*Played, Frames);
			LookYaw += Theirs.Going.z * passes;
			const double c = std::cos(LookYaw * DegToRad), s = std::sin(LookYaw * DegToRad);
			Moving = {Theirs.Going.x * c - Theirs.Going.y * s, Theirs.Going.x * s + Theirs.Going.y * c, 0};
			Place += Moving * passes;
		}
		else
		{
			Walk(dt);
		}
		const double speed = Speed();
		Vitals.Update(dt, Clamp((speed - 150.0) / (GuardLegs::Run - 150.0), 0.0, 1.0));
		Reaction.Update(dt);
		Function condition = Vitals.GetFunction();
		if (Fainted)
		{
			condition.Conscious = false;
			condition.Vision = 0.0;
		}
		if (!condition.Conscious)
		{
			Wish = Orders();
			Steps = {};
			Ahead = 0.0;
		}
		if (Reaction.Shocked())
		{
			condition.CanSprint = false;
			condition.MoveSpeed *= 0.5;
			condition.Handling *= 0.4;
			Wish.Aim = false;
		}
		Leaning.Update(condition.Conscious ? Wish.LeanDeg : 0.0, -LeanPose::FullLeanDeg, LeanPose::FullLeanDeg, 260.0, dt);
		Pose.Lean.AngleDeg = Leaning.AngleDeg;
		HandInput hands;
		hands.Gun = Id;
		hands.Handling = condition.Handling;
		hands.Asked = Wish.LeftHanded ? -1 : 1;
		hands.Free = condition.Conscious && !Reaction.Shocked() && !Action.Reloading() && Handling.Ready() && Across.AtShoulder();
		Hands.Update(hands, dt);
		UpdateMovement(condition, dt);
		UpdateMotion(condition, dt);
		UpdateGait(condition, dt);
		UpdateView(condition, dt);
		UpdateWeapon(condition, dt);
		UpdateBody(dt);
	}

	/** A bullet of the gun he holds himself, fired from a place in the world. Says what it went through. */
	TissueTrack TakeBullet(const Vec3& from, const Vec3& direction)
	{
		const ShapeFrame body = Frame();
		const auto inside = [&](const Vec3& v) { return Vec3{Dot(v, body.X), Dot(v, body.Y), Dot(v, body.Z)}; };
		const Cartridge& round = GetWeapon(Id).Round;
		const Vec3 way = inside(Normalized(direction));
		const TissueTrack track = TraceBody(Pose, inside(from - body.Origin), way, 3000.0, round, round.MuzzleVelocity);
		if (!track.Hit)
		{
			return track;
		}
		Vitals.ApplyGunshot(track);
		int where = 0;
		double all = 0.0;
		for (int zone = 0; zone < static_cast<int>(Zone::Count); ++zone)
		{
			all += track.ZoneDamage[zone];
			where = track.ZoneDamage[zone] > track.ZoneDamage[where] ? zone : where;
		}
		Stride.Hit(static_cast<Zone>(where), way, Clamp(0.3 + all / 40.0, 0.3, 1.3), CutBy(track));
		const auto roll = [this] { return Roll(); };
		if (!Vitals.Alive())
		{
			Reaction.Stop();
		}
		else if (Vitals.Dying())
		{
			Reaction.Die(roll);
		}
		else
		{
			Reaction.Shock(all, true, roll);
		}
		Recoil.Jerk(Lerp(-4.0, 4.0, Roll()), Lerp(-1.5, 4.0, Roll()));
		return track;
	}

	/** Over a wall that he faces with a run ahead of him. */
	bool Climb(const LowWall& wall) { return Works && Over.Begin(*Works, wall, Place, Speed()); }

	/** Unconscious without a wound that does it, as after much lost blood. */
	void Faint() { Fainted = true; }

	/** The body frame in the world: on the floor between the feet. */
	ShapeFrame Frame() const { return TurnedFrame(Place, {0, LookYaw, 0}); }
	bool Man = true; // false for the older guards, whose hands are larger
	bool Soldier = Man; // false for the men before him
	const PersonPose& Drawn() const { return Bones; }
	const ShapeFrame& GunAt() const { return Gun; }
	const GunPose& Gunwork() const { return Handling.Pose(); }
	const GunHold& Hold() const { return Grip; }
	const BodyPose& Body() const { return Pose; }
	const Gait& Legs() const { return Stride; }
	const Vec3& Velocity() const { return Moving; }
	double Speed() const { return std::hypot(Moving.x, Moving.y); }
	double Aimed() const { return Ads; }
	double Carried() const { return Across.Share(); }
	WeaponId Weapon() const { return Id; }
	/** Moves by whole takes from now on. */
	void Use(BrickEngine* model) { Moves.Use(model); }
	void Use(const Takes* takes, BrickEngine* model = nullptr)
	{
		Works = takes;
		Moves.Use(takes);
		Moves.Use(model);
	}
	/** Captured movement of real people, see Tools/assets/motion/captures.py. */
	void Learn(const Takes* captures) { Moves.Learn(captures); }
	const Mover& Whole() const { return Moves; }
	const StockRest& Rest() const { return Rested; }
	std::function<GroundPoint(double, double)> Floor;
	/** He stands on the round end of a capsule as in the game, and looks no further down for the ground than there. */
	bool Capsule = false;
	MoverPolish Polish;

private:
	GroundPoint Under(double x, double y, double near) const
	{
		const GroundPoint found = Floor ? Floor(x, y) : GroundPoint{0.0, {0, 0, 1}};
		return Capsule && (found.Z > near + 60.0 || found.Z < near - Motion.FootReach()) ? GroundPoint{near, {0, 0, 1}} : found;
	}
	/** How high the capsule stands there. */
	double Stands(const Vec3& at) const
	{
		if (!Floor || !Capsule)
		{
			return Floor ? Floor(at.x, at.y).Z : at.z;
		}
		constexpr double Radius = 30.0, Floats = 2.0;
		double high = -1e9;
		for (double x = -28.0; x <= 28.0; x += 2.0)
		{
			for (double y = -28.0; y <= 28.0; y += 4.0)
			{
				const double out = x * x + y * y;
				if (out < Radius * Radius)
				{
					high = std::max(high, Floor(at.x + x, at.y + y).Z - Radius + std::sqrt(Radius * Radius - out));
				}
			}
		}
		return high + Floats;
	}
	double Roll() { return std::uniform_real_distribution<double>(0.0, 1.0)(Dice); }

	/** What UPeakMovement makes of the wish. */
	void Walk(double dt)
	{
		if (Over.Is())
		{
			Over.Update(dt);
			Place = {Over.Place().x, Over.Place().y, Place.z};
			Moving = Over.Velocity();
			return;
		}
		const double length = Length(Steps);
		Drive.Guard = true;
		Moving = Drive.Update(Moving, Steps * (TopSpeed / std::max(length, 1.0)), GetWeapon(Id).LoadedMassKg, dt);
		Place += Moving * dt;
		Place.z = Stands(Place);
	}

	void UpdateMovement(const Function& condition, double dt)
	{
		const bool low = condition.Conscious ? Wish.Crouch || !condition.CanStand : Low;
		WantsLow = low;
		double& down = Pose.Lean.Posture.Down;
		down = condition.Conscious ? Seat.Update(!condition.CanStand, dt) : down;
		Sprinting = Wish.Sprint && condition.CanSprint && Ahead > 0.5 && !low && !Wish.Aim;
		Breath.Update(Sprinting && Speed() > Pace::Jog, dt);
		TopSpeed = low ? GuardLegs::Crouch : Sprinting ? GuardLegs::Run : GuardLegs::Walk * (Ahead < -0.1 ? 0.75 : 1.0);
		TopSpeed *= condition.MoveSpeed * Lerp(1.0, 0.6, Ads);
		TopSpeed *= 1.0 - 0.45 * condition.Limp * std::max(std::sin(Pose.StridePhase) * (condition.LimpSide < 0.0 ? -1.0 : 1.0), 0.0);
		const double share = Clamp(Length(Steps), .05, 1.0);
		TopSpeed = std::min(TopSpeed, Moves.Fastest(TopSpeed * share) / share);
	}

	double Strain() const { return std::max(Ramp(Vitals.HeartRate(), 75.0, 160.0), 1.0 - Breath.Left); }

	void UpdateMotion(const Function& condition, double dt)
	{
		MotionInput in;
		in.DeltaSeconds = dt;
		in.Velocity = Moving;
		in.FeetHeight = Capsule ? Place.z : 0.0;
		in.YawDeg = LookYaw;
		in.PitchDeg = LookPitch;
		in.LeanDeg = Leaning.AngleDeg;
		in.Crouched = Low;
		in.Sprinting = Sprinting && Speed() > Pace::Jog;
		in.Ready = Wish.Trigger || Wish.Aim;
		in.Aim = Ads;
		in.Strain = Strain();
		in.GunKg = GetWeapon(Id).LoadedMassKg;
		in.CameraMotion = condition.Conscious ? 1.0 : 0.0;
		in.Outside = true;
		in.GunTrails = false;
		Motion.Update(in);
		Pose.AimPitchDeg = LookPitch;
		Pose.Lean.Posture.Crouch = std::min(Motion.Crouch + Motion.Landing / 48.0 + (condition.Conscious ? DuckBehindGun(Grasp, Across.Share(), Ads, Leaning.AngleDeg) * (1.0 - Motion.Crouch) : 0.0), 1.0);
	}

	void UpdateGait(const Function& condition, double dt)
	{
		const bool busy = Action.Reloading() || !Handling.Ready() || Hands.Changing();
		const bool used = Wish.Aim || Wish.Trigger || Low || busy || !condition.Conscious;
		Across.Update(CarriesAcross(used ? GunWish::Used : Wish.GunUp ? GunWish::Ready : GunWish::Rests, Speed(), Stride.Brakes(), Across.Share() > 0.5), Stride.Phase(), Speed(), dt, Wish.Alert);
		GaitInput in;
		in.Position = Place;
		in.YawDeg = LookYaw;
		in.Faces = true;
		in.FaceDeg = Wish.LookYawDeg - Wish.GlanceDeg;
		in.Velocity = Moving;
		in.Wants = Length(Steps) > 0.0 ? TopSpeed * std::min(Length(Steps), 1.0) : 0.0;
		in.Conscious = condition.Conscious;
		in.Hold = Grasp;
		in.Aim = Ads;
		in.Carry = Across.Share();
		in.Alert = Wish.Alert ? 1.0 : 0.0;
		in.Shouldered = 1.0;
		in.Stance = GunStance(Id);
		in.Side = Hands.Side();
		in.Limp = condition.Limp;
		in.LimpSide = condition.LimpSide;
		in.Effort = Strain();
		in.Stature = Stature;
		in.StrideCm = Motion.StrideLength;
		in.StridePhase = Motion.StridePhase;
		in.Recorded = Played ? &Theirs : nullptr;
		in.Follow = Played ? 1.0 : 0.0;
		in.Alive = Vitals.Alive() && !Vitals.Dying();
		in.Grip = !condition.Conscious && Vitals.Dying() && Reaction.Gripping();
		in.Busy = Wish.Trigger || TriggerWas || Reaction.FingerClamped() || busy;
		in.Nurses = true;
		in.Weak = 1.0 - condition.Vision;
		in.BloodLoss = 1.0 - Vitals.BloodMl() / Physiology::FullBloodMl;
		Stride.Update(Pose, in, dt, [this](double x, double y, double near) { return Under(x, y, near); });
		const double sits = Pose.Lean.Posture.Down;
		Moved = condition.Conscious && Moves.Works() && sits < Mover::GoneAt;
		if (!Moved)
		{
			Moves.Reset();
			return;
		}
		MoverInput now;
		now.Polish = Polish;
		now.Position = Place;
		now.YawDeg = LookYaw;
		now.PitchDeg = LookPitch;
		now.FaceDeg = Over.Is() ? Over.YawDeg() : in.FaceDeg;
		now.Over = Over.Is() ? &Over : nullptr;
		now.Velocity = Moving;
		now.Wants = Steps * (TopSpeed / std::max(Length(Steps), 1.0));
		now.Aim = Ads;
		now.Carry = Across.Share();
		now.Side = Hands.Side();
		now.Alert = Wish.Alert;
		now.Low = Low;
		now.Limps = condition.Limp <= 0.0 ? 0 : condition.LimpSide < 0.0 ? -1 : 1;
		now.Down = sits;
		now.Stock = Id == WeaponId::Glock17 ? 0.0 : 1.0;
		now.Behind = ButtBehindEye(Id);
		now.Below = ButtBelowEye(Id);
		Moves.Update(Pose, now, dt, [this](double x, double y, double near) { return Under(x, y, near); });
	}

	void UpdateView(const Function& condition, double dt)
	{
		const ShotKick::Turn thrown = Recoil.Update(dt);
		LookPitch = Clamp(LookPitch + thrown.Pitch, -88.0, 88.0);
		LookYaw += thrown.Yaw;
		SwayTime += dt;
		const double t = SwayTime, size = condition.SwayDeg * (Low ? 0.65 : 1.0);
		SwayYaw = size * (0.6 * std::sin(t * 1.13) + 0.3 * std::sin(t * 2.71 + 1.0) + 0.1 * std::sin(t * 7.3));
		SwayPitch = size * (0.6 * std::sin(t * 1.57 + 2.0) + 0.3 * std::sin(t * 3.19) + 0.1 * std::sin(t * 8.9));
	}

	/** A share of the shortest turn from one frame to the other, at the first one's place. */
	static ShapeFrame Turning(const ShapeFrame& from, const ShapeFrame& to, double share)
	{
		const Vec3 twice = Cross(from.X, to.X) + Cross(from.Y, to.Y) + Cross(from.Z, to.Z);
		const double cosine = (Dot(from.X, to.X) + Dot(from.Y, to.Y) + Dot(from.Z, to.Z) - 1.0) * 0.5;
		const Vec3 axis = Normalized(twice, from.Z);
		const double angle = std::atan2(Length(twice) * 0.5, cosine) * share;
		return {from.Origin, RotateAround(from.X, axis, angle), RotateAround(from.Y, axis, angle), RotateAround(from.Z, axis, angle)};
	}
	static ShapeFrame OnlyTurn(ShapeFrame frame)
	{
		frame.Origin = {};
		return frame;
	}

	void UpdateWeapon(const Function& condition, double dt)
	{
		const WeaponSpec& spec = GetWeapon(Id);
		const bool busy = Action.Reloading() || !Handling.Ready();
		Ads = MoveTowards(Ads, Wish.Aim && !busy ? 1.0 : 0.0, dt * std::max(condition.Handling, 0.2) / spec.AdsSeconds);
		const bool clamped = Reaction.FingerClamped() && (condition.Conscious || Vitals.Dying());
		const bool holds = condition.Conscious || (Vitals.Dying() && Reaction.Gripping());
		Grasp += ((holds && Handling.InHand() ? 1.0 : 0.0) - Grasp) * std::min(8.0 * dt, 1.0);
		const bool trigger = Handling.Ready() && ((Hands.CanFire() && Wish.Trigger && condition.Conscious && Across.AtShoulder()) || clamped);
		const int shots = Action.Update(dt, trigger, condition.Handling);
		if (trigger && Action.Ammo() == 0 && !Action.Reloading() && shots == 0)
		{
			Action.StartReload();
		}
		TriggerWas = trigger;

		const ShapeFrame body = Frame();
		const Vec3 eye = body.Point(Pose.EyePoint() + (Moved ? Vec3{} : Motion.HeadShift));
		const Vec3 look{Clamp(LookPitch + Recoil.PitchDeg(), -89.0, 89.0), LookYaw + Recoil.YawDeg() + Pose.TurnedDeg, Leaning.AngleDeg + Motion.ViewRollDeg};
		const ShapeFrame view = TurnedFrame({}, look);
		const ShapeFrame seen = Pose.Bones.Limp > 0.0 ? Turning(view, OnlyTurn(body.Inside({{}, Pose.Bones.Head.X, Pose.Bones.Head.Y, Pose.Bones.Head.Z})), Pose.Bones.Limp) : view;
		const ShapeFrame aim = seen.Inside(TurnedFrame({}, {SwayPitch + Reaction.PitchDeg(), SwayYaw + Reaction.YawDeg(), 0}));

		const double share = AimPathAt(Id, Ads).Share * Handling.Level();
		const double hand = Hands.Side();
		Vec3 outside = ShoulderedHold(Id, share);
		outside.y *= hand;
		outside += Man ? StockSettled(Id, share, Pose.Lean.Posture.Crouch, Pose.Lean.AngleDeg, hand) : Vec3{};
		GunInput now;
		now.Wanted = Id;
		now.Shots = shots;
		now.Ammo = Action.Ammo();
		now.Reloading = Action.Reloading();
		now.Chambering = Action.Chambering();
		now.ReloadShare = Action.ReloadShare();
		now.Trigger = trigger;
		now.AimAlpha = Ads;
		now.Handling = condition.Handling;
		now.Crouch = Low ? 1.0 : 0.0;
		now.Side = hand;
		now.YawDeg = look.y;
		now.PitchDeg = look.x;
		now.RollDeg = look.z;
		now.Side = hand;
		now.Velocity = {Dot(Moving, view.X), Dot(Moving, view.Y), Dot(Moving, view.Z)};
		const GunPose& held = Handling.Update(now, dt);

		if (!holds)
		{
			DropGun(dt);
		}
		else
		{
			Dropped = false;
			const ShapeFrame inView = CarriedOver(held.Gun, Id, Hands.Change(), 0.0);
			Vec3 offset = inView.Origin + outside * HeldOut(Id, held);
			ShapeFrame carried;
			if (condition.Conscious)
			{
				// With the other hand on a wound the gun sinks until it is needed.
				const double rests = Pose.Bones.Off[0] * (1.0 - Ads);
				offset += Vec3{-3.0, 2.0 * hand, -8.0} * rests;
				carried = TurnedFrame({}, {-26.0 * rests, -12.0 * hand * rests, 0});
			}
			Gun = aim.Inside(carried).Inside(OnlyTurn(inView));
			Gun.Origin = eye + aim.Turn(offset);
			if (Across.Share() > 0.0 || condition.Conscious)
			{
				if (Moved)
				{
					Gun = body.Inside(Moves.CarriedFrom(InBody(Gun), Across.Share()));
				}
				else Gun = body.Inside(Hands.LeftHanded() ? Mirrored(Across.Place(Mirrored(InBody(Gun)), Mirrored(Pose.Bones.Chest), Id)) : Across.Place(InBody(Gun), Pose.Bones.Chest, Id));
			}
			Cramped = condition.Conscious ? 0.0 : std::min(Cramped + dt / 0.2, 1.0);
			if (Cramped > 0.0)
			{
				const ShapeFrame fist = body.Inside(Hands.LeftHanded() ? Mirrored(GunInHand(Mirrored(Pose).Bones, Id, -Reaction.YawDeg(), Reaction.PitchDeg())) : GunInHand(Pose.Bones, Id, Reaction.YawDeg(), Reaction.PitchDeg()));
				const Vec3 at = Gun.Origin * (1.0 - Cramped) + fist.Origin * Cramped;
				Gun = Turning(Gun, fist, Cramped);
				Gun.Origin = at;
			}
		}
		if (shots > 0)
		{
			const double control = std::pow(std::max(condition.Handling, 0.15), 0.7) * (Low ? 1.18 : 1.0) * Lerp(0.85, 1.0, Ads);
			for (int shot = 0; shot < shots; ++shot)
			{
				Recoil.Shot(Id, spec.MuzzleRiseDeg() / control, 0.0, false, [this] { return Roll(); });
				Stride.Kick(spec.MuzzleRiseDeg() / control);
			}
		}
	}

	/** It falls like a stone, muzzle first, stays where it touches the floor and turns onto its side. */
	void DropGun(double dt)
	{
		constexpr double HalfThickness = 3.0;
		if (!Dropped)
		{
			Dropped = true;
			Lies = false;
			Falling = Moving * 0.7;
		}
		if (!Lies)
		{
			Falling.z -= 981.0 * dt;
			Gun.Origin += Falling * dt;
			if (Gun.Origin.z <= HalfThickness)
			{
				Gun.Origin.z = HalfThickness;
				Lies = true;
			}
		}
		Gun = Turning(Gun, TurnedFrame({}, {Lies ? 0.0 : -50.0, std::atan2(Gun.X.y, Gun.X.x) * RadToDeg, 90.0}), 1.0 - std::exp((Lies ? -14.0 : -6.0) * dt));
	}

	ShapeFrame InBody(const ShapeFrame& frame) const
	{
		const ShapeFrame body = Frame();
		const auto inside = [&](const Vec3& v) { return Vec3{Dot(v, body.X), Dot(v, body.Y), Dot(v, body.Z)}; };
		return {inside(frame.Origin - body.Origin), inside(frame.X), inside(frame.Y), inside(frame.Z)};
	}

	void UpdateBody(double dt)
	{
		Grip.Gun = InBody(Gun);
		Grip.Id = Id;
		Grip.Firmness = Grasp;
		Grip.Off[0] = Pose.Bones.Off[0];
		Grip.Off[1] = Pose.Bones.Off[1];
		Grip.Left = &Handling.Pose().Left;
		Grip.Carried = Across.Share();
		Grip.Rests = Across.Rests();
		Grip.Shouldered = 1.0;
		Grip.Man = Man;
		Grip.Soldier = Soldier;
		if (Moved && Soldier)
		{
			Grip.Gun = GunInReach(Pose.Bones, Grip, Hands.LeftHanded());
			Grip.Gun = Rested.Place(Pose, Grip, Hands.Change(), Ads, dt);
			const ShapeFrame body = Frame();
			Gun = {body.Point(Grip.Gun.Origin), body.Turn(Grip.Gun.X), body.Turn(Grip.Gun.Y), body.Turn(Grip.Gun.Z)};
		}
		else
		{
			Grip.Nod = {};
			Grip.ElbowOut = -1.0;
			Rested.Reset();
		}
		const HeldBody both = HoldEitherWay(Pose, Grip, Hands.Change());
		LeftHand.Step(Handling.Pose().Grip, dt);
		Bones = PosePerson(both, LeftHand);
	}

	const MotionBank* Bank = nullptr;
	const MotionBank::Clip* Played = nullptr;
	double Frames = 0.0;
	bool Waits = false;
	MotionFrame Theirs;
	WeaponId Id;
	double Stature;
	std::mt19937 Dice;
	Orders Wish;
	WeaponAction Action;
	WeaponMotion Handling;
	Physiology Vitals;
	HitReaction Reaction;
	SprintBreath Breath;
	Sinking Seat;
	BodyMotion Motion;
	LeanMotion Leaning;
	Gait Stride;
	const Takes* Works = nullptr;
	Vaulting Over;
	Mover Moves;
	LegDrive Drive;
	RunCarry Across;
	ShotKick Recoil;
	HeadTurn Neck;
	HandSwap Hands;
	LeftHandWork LeftHand;
	StockRest Rested;
	BodyPose Pose;
	GunHold Grip;
	PersonPose Bones{};
	ShapeFrame Gun;
	Vec3 Place, Moving, Steps, Falling;
	double LookYaw = 0.0, LookPitch = 0.0, Ahead = 0.0, TopSpeed = 330.0;
	double SwayTime = 0.0, SwayYaw = 0.0, SwayPitch = 0.0, Ads = 0.0, Grasp = 1.0, Cramped = 0.0;
	bool Low = false, WantsLow = false, Sprinting = false, TriggerWas = false, Fainted = false, Dropped = false, Lies = false, Moved = false;
};
}
