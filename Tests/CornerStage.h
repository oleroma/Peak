// A wall with an edge and somebody with a gun at it, as APeakCharacter moves them, for tests and for Tools/preview/corner_view.cpp.
#pragma once

#include <vector>

#include "CornerShot.h"
#include "HandSwap.h"
#include "WeaponMotion.h"

namespace PeakCore
{
struct Block { Vec3 Low, High; };

/** The boxes seen by who looks past them at an angle: turned about an upright line. */
struct TurnedStage
{
	double Deg = 0.0;
	Vec3 About;
	Vec3 Way(const Vec3& v) const { const double c = std::cos(Deg * DegToRad), s = std::sin(Deg * DegToRad); return {v.x * c - v.y * s, v.x * s + v.y * c, v.z}; }
	Vec3 Place(const Vec3& p) const { return Deg == 0.0 ? p : Way(p - About) + About; }
};

/** The free distance to the nearest box, as the game's line trace gives it. */
struct World
{
	std::vector<Block> Blocks;
	double Plane = 1e9, SlantDeg = 0.0; // and a long wall this far off, square to the view or turned
	TurnedStage Turned{};

	double Behind(const Vec3& p) const { return p.x * std::cos(SlantDeg * DegToRad) + p.y * std::sin(SlantDeg * DegToRad) - Plane; }
	double operator()(const Vec3& from, const Vec3& dir, double length) const
	{
		double nearest = length;
		const double closing = Behind(from + dir) - Behind(from);
		if (closing > 1e-9) { nearest = Clamp(-Behind(from) / closing, 0.0, length); }
		const Vec3 start = Turned.Place(from), way = Turned.Way(dir);
		for (const Block& b : Blocks)
		{
			double enter = 0.0, leave = length;
			const double o[] = {start.x, start.y, start.z}, d[] = {way.x, way.y, way.z};
			const double lo[] = {b.Low.x, b.Low.y, b.Low.z}, hi[] = {b.High.x, b.High.y, b.High.z};
			for (int i = 0; i < 3; ++i)
			{
				if (std::fabs(d[i]) < 1e-12)
				{
					if (o[i] < lo[i] || o[i] > hi[i]) { leave = -1.0; }
					continue;
				}
				const double t0 = (lo[i] - o[i]) / d[i], t1 = (hi[i] - o[i]) / d[i];
				enter = std::max(enter, std::min(t0, t1));
				leave = std::min(leave, std::max(t0, t1));
			}
			if (enter <= leave) { nearest = std::min(nearest, enter); }
		}
		return nearest;
	}
};

/** Something low, this far ahead of the body and this deep. */
inline World Counter(double top, double ahead, double deep = 40.0) { return World{{{{ahead, -300, 0}, {ahead + deep, 300, top}}}}; }

/** A wall 45 cm ahead whose edge is at y, open to the right (side 1) or left (-1). */
inline World Wall(double y, int side)
{
	return side > 0 ? World{{{{45, -500, 0}, {65, y, 300}}}} : World{{{{45, y, 0}, {65, 500, 300}}}};
}

/** The player's gun as APeakCharacter::UpdateWeapon carries it, beside the wall of a corner. */
struct Carrier
{
	World Around;
	WeaponId Id = WeaponId::M4A1;
	CornerPeek Peek;
	CornerCarry Way;
	EdgeWait Waits;
	MuzzleRoom Tip;
	LowReady Ready;
	WeaponMotion Handling;
	double Ads = 0.0, Lean = 0.0, Side = 13.0;
	Vec3 Velocity;
	bool Aiming = false;
	double Change = 0.0; // 1 with the gun in the left hand
	Vec3 Grip, Muzzle;
	ShapeFrame Gun;      // all of it, in the body frame
	double Aside = 0.0;  // BodyPose::HandsAside
	int Shots = 0;       // in this step
	bool Plays = false;  // a player with a controller, who leans by Roll and may hold the button for round the corner
	bool Button = false;
	bool Round = false;  // without a player: the gun goes to the edge
	bool Trigger = false;
	double OwnCrouch = 0.0, View = 0.0; // the player's own crouch, and where the picture looks, up
	double Roll = 0.0;
	CornerShot Shot;
	HandSwap Hands;
	PeekSide Looks;

	void Step(double dt)
	{
		const WeaponSpec& spec = GetWeapon(Id);
		PeekInput in;
		if (Plays)
		{
			CornerShotInput out;
			out.Held = Button;
			out.Aiming = Aiming;
			out.Edge = Peek.Seen();
			out.SpeedCmS = Length(Velocity);
			out.RollDeg = Roll;
			out.LeanDeg = Lean;
			out.MuzzleForwardCm = spec.MuzzleForwardCm;
			out.Posture = Posture();
			out.HandSide = 1.0 - 2.0 * HandSwap::Crossed(Change);
			out.GunLevel = Handling.Level();
			out.Gun = Id;
			out.OwnCrouch = OwnCrouch;
			out.ViewPitchDeg = View;
			out.GunForwardCm = SightedHold(Id).x;
			out.GunSideCm = Side;
			out.GunRoomCm = Handling.RoomCm();
			out.MuzzleDown = Handling.UpDeg() < -8.0;
			Shot.Update(out, dt, Around);
			Lean = MoveTowards(Lean, Clamp(Shot.LeanDeg(), -32.0, 32.0), 400.0 * dt);
			HandInput hands;
			hands.Gun = Id;
			hands.Corner = Peek.Side();
			hands.Blind = Peek.Blind();
			hands.Round = Shot.Steers();
			hands.Aiming = Aiming;
			const FrontEdge& front = Peek.Closest();
			hands.Peek = Looks.Update(front.Side, front.Y, LeanPose{Lean, Posture()}.Eye().y, Lean, Length(Velocity), dt);
			Hands.Update(hands, dt);
			Change = Hands.Change();
			Round = (Shot.Steers() || (Button && !Aiming)) && !Shot.OverTop();
			in.CanRest = !Shot.Top().Near();
			in.Posture = Posture();
			in.AimPitchDeg = View;
		}
		in.LeanDeg = Lean;
		in.GunForwardCm = SightedHold(Id).x;
		in.MuzzleForwardCm = spec.MuzzleForwardCm;
		in.SightHeightCm = spec.SightHeightCm;
		in.SpeedCmS = Length(Velocity);
		in.GunSideCm = Side;
		const double hand = 1.0 - 2.0 * HandSwap::Crossed(Change);
		in.HandSide = hand;
		in.GunRoomCm = Handling.RoomCm();
		in.Aiming = Aiming;
		in.Round = Round;
		in.UnderEye = Ready.UnderEye();
		Peek.Update(in, dt, Around);
		Ads = MoveTowards(Ads, Aiming ? Peek.AimLimit() : 0.0, dt / spec.AdsSeconds);

		const double share = AimPathAt(Id, Ads).Share * Handling.Level();
		Vec3 carry = HipHold(Id) * (1.0 - share) + SightedHold(Id) * share;
		carry.y *= hand;
		const Vec3 eye = LeanPose{Lean, Posture()}.Eye();
		Side = carry.y;
		const ShapeFrame canted = TurnedFrame({}, {View, 0, Lean + Peek.CantDeg()});
		const LowCover& top = Shot.Top();
		const bool carried = !top.Near() && Peek.Holding() <= 0.0, still = carried && Length(Velocity) < 60.0;
		const auto natural = [&](double s) { Vec3 at = HipHold(Id) * (1.0 - s) + SightedHold(Id) * s; at.y *= hand; return canted.Turn(at).y; };
		ReadyInput low;
		low.Edge = Peek.Closest();
		low.EyeY = eye.y;
		low.HipY = eye.y + natural(0.0);
		low.DrawnY = Grip.y;
		low.ReachCm = carry.x + spec.MuzzleForwardCm + 4.0;
		low.EyeFreeCm = Around(eye + Vec3{0, 0, canted.Turn(carry).z}, canted.X, low.ReachCm + CornerCarry::SeesCm);
		low.OverFreeCm = Around(eye + Vec3{0, 0, LowReady::Over}, canted.X, low.ReachCm);
		low.OverTop = top.Near() || Shot.OverTop();
		low.AtEdge = Peek.Holding() > 0.0;
		low.LeanDeg = Lean;
		low.SpeedCmS = Length(Velocity);
		low.Aiming = Aiming;
		low.Firing = Trigger;
		low.Able = carried;
		low.Down = Handling.Fits() && Handling.UpDeg() < -30.0;
		Ready.Update(low, dt);
		const double under = Ready.UnderEye() * (share * natural(1.0) - natural(share)), out = under + Ready.OutCm(eye.y + natural(share) + under);
		Vec3 aside{0, out + Peek.GunSlide((eye + canted.Turn({0, carry.y, carry.z + spec.SightHeightCm})).y + out) + Shot.PastCm() * Peek.Holding(), 0};
		aside += Shot.Raised(Posture());
		aside += Shot.Top().Lifted(eye + aside + canted.Turn(carry), Id);
		const ShapeFrame turned = TurnedFrame({}, {Shot.PitchDeg(), Shot.YawDeg(), Shot.RollDeg()});
		const Vec3 bore = canted.Turn(turned.X), line = eye + aside + canted.Turn(carry) - bore * carry.x;
		const double reach = carry.x + spec.MuzzleForwardCm + 4.0, far = reach + CornerCarry::SeesCm, ahead = Around(line, bore, far);
		const Vec3 normal{-std::cos(Around.SlantDeg * DegToRad), -std::sin(Around.SlantDeg * DegToRad), 0};
		const bool plane = ahead < far && Around.Plane < 1e8;
		const double hip = HipHold(Id).y * hand, atEye = hip * (1.0 - AimPathAt(Id, Ads).Share), atHip = Handling.Level() < 1.0 ? hip : carry.y;
		const double room = plane ? CornerCarry::Narrowest(ahead, atEye - carry.y, atHip - carry.y, canted.Y, {1, 0, 0}, normal) : ahead < far ? ahead : 1e6;
		const bool past = carried && Ready.Past(line.y);
		const double lags = Grip.y - line.y; // held beside the edge on the way back, it is still where the farther wall is
		const bool beyond = carried && Ready.Beyond(Grip.y) && (Ready.Wants() || Handling.UpDeg() > -30.0);
		const double over = still && !Waits.Waiting() && room >= reach ? Handling.LeansOver(Lean + Waits.RollDeg(Lean, Handling.UpDeg())) : 0.0;
		const double beside = std::fabs(over) > 1.0 ? std::min(room, Around(line + Vec3{0, over, 0}, bore, reach)) : room;
		const double given = carried ? std::min(beside, Ready.RoomCm()) : beside;
		const double closing = plane ? CornerCarry::Closing(Velocity, {1, 0, 0}, normal) : 0.0;
		Way.Update(top.Near() ? top.Settled() : Peek.Settled() || past, top.Near() || Peek.Near(), top.Near() ? top.RoomFor(1e6) : Peek.RoomFor(1e6), reach, past ? ahead : given, closing, spec.MuzzleForwardCm, dt, beyond ? Around(line + Vec3{0, lags, 0}, bore, far) : 1e6);
		Waits.Update((eye + aside + canted.Turn(carry)).y, !still || past || room >= reach, Handling.Fits(), dt);
		aside.y += Waits.AsideCm();
		const bool raised = std::fabs(Handling.UpDeg()) > 8.0;
		Tip.Update(raised ? Handling.UpDeg() : 0.0, View, std::max(Peek.Holding(), top.Share()), raised ? Around(Muzzle - bore * MuzzleRoom::FeelsFrom, bore, Tip.Length()) : 1e6, dt);
		GunInput now;
		now.Wanted = Id;
		now.AimAlpha = Ads;
		now.FreeCm = Way.RoomCm;
		now.AtEdge = Way.AtEdge;
		now.Low = Ready.MuzzleDown();
		now.OpenSide = Peek.Seen().Side;
		now.UnderEye = Ready.UnderEye();
		now.Carried = carried;
		now.Haste = Ready.Haste();
		now.WaitsDeg = Ready.WaitsDeg(Aiming);
		now.Calm = still && !Button;
		now.AsideCm = Waits.AsideCm();
		now.RollDeg = Lean;
		now.Shots = Shots;
		now.KickScale = KickHeld();
		now.Side = hand;
		const ShapeFrame held = CarriedOver(Handling.Update(now, dt).Gun, Id, Change, Peek.Holding());
		const ShapeFrame dip = TurnedFrame({}, {Way.DipDeg + Tip.UpDeg(), carried ? Way.PlumbDeg(Lean) : 0.0, Waits.RollDeg(Lean, Handling.UpDeg())});
		Grip = eye + aside + canted.Turn(carry + turned.Turn(held.Origin - Vec3{Way.BackCm + Tip.BackCm(), 0, 0} - carry)) + Vec3{0, Handling.LoweredCm() * canted.Z.y, 0};
		const auto held3 = [&](const Vec3& axis) { return canted.Turn(turned.Turn(dip.Turn(axis))); };
		Gun = {Grip, held3(held.X), held3(held.Y), held3(held.Z)};
		Aside = aside.y;
		Muzzle = Grip + canted.Turn(turned.Turn(dip.Turn(held.X * spec.MuzzleForwardCm)));
	}

	double ClimbHeld() const { return Lerp(Peek.ClimbScale(Id != WeaponId::Glock17), PeekTuning::ClimbHeldOut(Id != WeaponId::Glock17), Shot.Top().Share()); }
	double KickHeld() const { return Lerp(Peek.KickScale(Id != WeaponId::Glock17), PeekTuning::KickHeldOut(Id != WeaponId::Glock17), Shot.Top().Share()); }
	Stance Posture() const { return {OwnCrouch + Shot.DuckBy(), 0.0}; }

	/** How deep the barrel's middle is in the wall. */
	double Inside() const
	{
		double most = 0.0;
		for (int i = 0; i <= 20; ++i)
		{
			const Vec3 p = Grip + (Muzzle - Grip) * (i / 20.0);
			most = std::max(most, Around.Behind(p));
			const Vec3 q = Around.Turned.Place(p);
			for (const Block& b : Around.Blocks)
			{
				most = std::max(most, std::min({q.x - b.Low.x, b.High.x - q.x, q.y - b.Low.y, b.High.y - q.y, b.High.z - q.z}));
			}
		}
		return most;
	}
};
}
