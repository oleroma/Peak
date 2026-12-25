// Corners made of boxes: finding the edge, resting the gun, bringing the head round.
#include <vector>

#include "Anatomy.h"
#include "BodyModels.h"
#include "Check.h"
#include "CornerShot.h"
#include "Exposure.h"
#include "Gait.h"
#include "HandSwap.h"
#include "Peek.h"

using namespace PeakCore;

namespace
{
struct Block { Vec3 Low, High; };

/** The free distance to the nearest box, as the game's line trace gives it. */
struct World
{
	std::vector<Block> Blocks;
	double Plane = 1e9, SlantDeg = 0.0; // and a long wall this far off, square to the view or turned

	double Behind(const Vec3& p) const { return p.x * std::cos(SlantDeg * DegToRad) + p.y * std::sin(SlantDeg * DegToRad) - Plane; }
	double operator()(const Vec3& from, const Vec3& dir, double length) const
	{
		double nearest = length;
		const double closing = Behind(from + dir) - Behind(from);
		if (closing > 1e-9) { nearest = Clamp(-Behind(from) / closing, 0.0, length); }
		for (const Block& b : Blocks)
		{
			double enter = 0.0, leave = length;
			const double o[] = {from.x, from.y, from.z}, d[] = {dir.x, dir.y, dir.z};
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

/** A wall 45 cm ahead whose edge is at y, open to the right (side 1) or left (-1). */
World Wall(double y, int side)
{
	return side > 0 ? World{{{{45, -500, 0}, {65, y, 300}}}} : World{{{{45, y, 0}, {65, 500, 300}}}};
}

void Settle(CornerPeek& peek, const PeekInput& in, const World& world, double seconds = 1.0)
{
	for (double t = 0.0; t < seconds; t += 0.01) { peek.Update(in, 0.01, world); }
}

double EyeY(const PeekInput& in) { return EyeSide(in.LeanDeg, in.Posture); }

/** The player's gun as APeakCharacter::UpdateWeapon carries it, beside the wall of a corner. */
struct Carrier
{
	World Around;
	WeaponId Id = WeaponId::M4A1;
	CornerPeek Peek;
	CornerCarry Way;
	WeaponMotion Handling;
	double Ads = 0.0, Lean = 0.0, Side = 13.0;
	Vec3 Velocity;
	bool Aiming = false;
	double Change = 0.0; // 1 with the gun in the left hand
	Vec3 Grip, Muzzle;
	bool Plays = false;  // a player with a controller, who leans by Roll and may hold the button for round the corner
	bool Button = false;
	double Roll = 0.0;
	CornerShot Shot;
	HandSwap Hands;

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
			out.Blind = Peek.Blind();
			out.SpeedCmS = Length(Velocity);
			out.RollDeg = Roll;
			out.LeanDeg = Lean;
			out.MuzzleForwardCm = spec.MuzzleForwardCm;
			Shot.Update(out, dt);
			Lean = MoveTowards(Lean, Clamp(Shot.LeanDeg(), -32.0, 32.0), 400.0 * dt);
			HandInput hands;
			hands.Gun = Id;
			hands.Corner = Peek.Side();
			hands.Blind = Peek.Blind();
			hands.Round = Shot.Steers();
			hands.Aiming = Aiming;
			Hands.Update(hands, dt);
			Change = Hands.Change();
			in.Round = Shot.Steers() || (Button && !Aiming && CornerTuning::Start == 0);
		}
		in.LeanDeg = Lean;
		in.MuzzleForwardCm = spec.MuzzleForwardCm;
		in.SightHeightCm = spec.SightHeightCm;
		in.SpeedCmS = Length(Velocity);
		in.GunSideCm = Side;
		const double hand = 1.0 - 2.0 * HandSwap::Crossed(Change);
		in.HandSide = hand;
		in.GunRoomCm = Handling.RoomCm();
		in.Aiming = Aiming;
		Peek.Update(in, dt, Around);
		Ads = MoveTowards(Ads, Aiming || Peek.OnSights() ? Peek.AimLimit() : 0.0, dt / spec.AdsSeconds);

		const double share = AimPathAt(Id, Ads).Share * Handling.Level();
		Vec3 carry = HipHold(Id) * (1.0 - share) + SightedHold(Id) * share;
		carry.y *= hand;
		const Vec3 eye = LeanPose{Lean, {}}.Eye();
		Side = carry.y;
		const ShapeFrame canted = TurnedFrame({}, {0, 0, Lean + Peek.CantDeg()});
		const Vec3 aside{0, Peek.GunSlide((eye + canted.Turn({0, carry.y, carry.z + spec.SightHeightCm})).y) + Shot.PastCm() * Peek.Holding(), 0};
		const ShapeFrame turned = TurnedFrame({}, {Shot.PitchDeg(), Shot.YawDeg(), Shot.RollDeg()});
		const Vec3 bore = canted.Turn(turned.X), line = eye + aside + canted.Turn(carry) - bore * carry.x;
		const double reach = carry.x + spec.MuzzleForwardCm + 4.0, far = reach + CornerCarry::SeesCm, ahead = Around(line, bore, far);
		const Vec3 normal{-std::cos(Around.SlantDeg * DegToRad), -std::sin(Around.SlantDeg * DegToRad), 0};
		const bool plane = ahead < far && Around.Plane < 1e8;
		const double hip = HipHold(Id).y * hand, atEye = hip * (1.0 - AimPathAt(Id, Ads).Share), atHip = Handling.Level() < 1.0 ? hip : carry.y;
		const double room = plane ? CornerCarry::Narrowest(ahead, atEye - carry.y, atHip - carry.y, canted.Y, {1, 0, 0}, normal) : ahead < far ? ahead : 1e6;
		Way.Update(Peek, reach, room, plane ? CornerCarry::Closing(Velocity, {1, 0, 0}, normal) : 0.0, spec.MuzzleForwardCm, dt);
		GunInput now;
		now.Wanted = Id;
		now.AimAlpha = Ads;
		now.FreeCm = Way.RoomCm;
		now.AtEdge = Way.AtEdge;
		now.RollDeg = Lean;
		const ShapeFrame held = CarriedOver(Handling.Update(now, dt).Gun, Id, Change, Peek.Holding());
		const ShapeFrame dip = TurnedFrame({}, {Way.DipDeg, 0, 0});
		Grip = eye + aside + canted.Turn(carry + turned.Turn(held.Origin - Vec3{Way.BackCm, 0, 0} - carry));
		Muzzle = Grip + canted.Turn(turned.Turn(dip.Turn(held.X * spec.MuzzleForwardCm)));
	}

	/** How deep the barrel's middle is in the wall. */
	double Inside() const
	{
		double most = 0.0;
		for (int i = 0; i <= 20; ++i)
		{
			const Vec3 p = Grip + (Muzzle - Grip) * (i / 20.0);
			most = std::max(most, Around.Behind(p));
			for (const Block& b : Around.Blocks)
			{
				most = std::max(most, std::min({p.x - b.Low.x, b.High.x - p.x, p.y - b.Low.y, b.High.y - p.y}));
			}
		}
		return most;
	}
};

/**
 * Out and back at every edge, slowly and as fast as a lean goes. Beside what the lean itself does, the gun moves no
 * faster than hands move it, and the barrel stays out of the wall.
 */
void HandsCarryTheGun()
{
	constexpr WeaponId Guns[] = {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870};
	constexpr double Least[] = {30.0, 60.0, 144.0};
	double fastest = 0.0, swing = 0.0, deepest = 0.0, slowest = 0.0;
	for (const WeaponId id : Guns) for (const double hz : Least) for (const double speed : {10.0, 60.0, 400.0}) for (const int side : {1, -1}) for (const double change : {0.0, 1.0})
	{
		for (const double edge : {4.0, 8.0, 15.0, 22.0, 30.0, 36.0}) for (const bool aiming : {true, false})
		{
			Carrier c;
			c.Around = Wall(edge * side, side);
			c.Id = id;
			c.Aiming = aiming;
			c.Change = change;
			const double dt = 1.0 / hz;
			for (double t = 0.0; t < 1.5; t += dt) { c.Step(dt); }
			double lean = 0.0, clearAt = 0.0;
			for (const double goal : {32.0, 0.0})
			{
				for (double t = 0.0; t < 32.0 / speed + 1.0; t += dt)
				{
					const Vec3 grip = c.Grip, muzzle = c.Muzzle, eye = LeanPose{c.Lean, {}}.Eye();
					lean = MoveTowards(lean, goal, speed * dt);
					c.Lean = lean * side;
					c.Step(dt);
					const double carried = Length(LeanPose{c.Lean, {}}.Eye() - eye);
					fastest = std::max(fastest, (Length(c.Grip - grip) - carried) / dt);
					swing = std::max(swing, (Length(c.Muzzle - muzzle) - carried) / dt);
					deepest = std::max(deepest, c.Inside());
					if (goal > 0.0 && c.Muzzle.x < 45.0) { clearAt = t; }
				}
				// It gets there all the same: past the edge and under the eye, to the side by what the lean tilts it.
				if (goal > 0.0 && aiming) { EXPECT(c.Inside() == 0.0 && std::fabs(c.Muzzle.y - LeanPose{c.Lean, {}}.Eye().y) < 5.0); }
			}
			slowest = speed == 400.0 ? std::max(slowest, clearAt) : slowest;
		}
	}
	std::printf("  gun carried round edges: at most %.0f cm/s, its muzzle %.0f, %.1f cm into the wall, muzzle past it within %.2f s of a fast lean\n", fastest, swing, deepest, slowest);
	EXPECT(fastest < 600.0);
	EXPECT(swing < 750.0); // it was 3,500 when the gun was drawn back in one frame
	EXPECT(deepest < 2.5);
	EXPECT(slowest < 0.25);
}

/** The hands change with the gun at the edge and the head behind it: the barrel stays there and out of the wall. */
void HandsChangeAtTheEdge()
{
	double deepest = 0.0, fastest = 0.0, wanders = 0.0;
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870}) for (const double hz : {30.0, 144.0}) for (const int side : {1, -1})
	{
		for (const double edge : {15.0, 22.0, 30.0}) for (const double lean : {6.0, 9.0}) for (const bool toLeft : {true, false})
		{
			Carrier c;
			c.Around = Wall(edge * side, side);
			c.Id = id;
			c.Lean = lean * side;
			c.Change = toLeft ? 0.0 : 1.0;
			const double dt = 1.0 / hz;
			for (double t = 0.0; t < 1.5; t += dt) { c.Step(dt); }
			EXPECT(c.Peek.Holding() == 1.0);
			const Vec3 there = c.Muzzle;
			for (double t = 0.0; t < 1.5; t += dt)
			{
				const Vec3 grip = c.Grip;
				c.Change = MoveTowards(c.Change, toLeft ? 1.0 : 0.0, dt / HandSwap::Seconds(id));
				c.Step(dt);
				deepest = std::max(deepest, c.Inside());
				fastest = std::max(fastest, Length(c.Grip - grip) / dt);
			}
			wanders = std::max(wanders, Length(c.Muzzle - there));
		}
	}
	std::printf("  hands change at an edge: gun at most %.0f cm/s, %.1f cm into the wall, muzzle ends %.1f cm from where it was\n", fastest, deepest, wanders);
	EXPECT(deepest < 1.0);
	EXPECT(fastest < 300.0);
	EXPECT(wanders < 5.0); // a lean of 9 degrees has one hip 4 cm lower than the other
}

/**
 * The whole of it as it is played: hidden, the button, the hand turned every way, aim to come out, the button again, and let go
 * to hide. The picture stands still while the hand is steered, and nothing jumps on any of the ways between.
 */
void PlaysRoundACorner()
{
	for (const int start : {0, 1})
	{
		CornerTuning::Start.Set(start);
		double gunFast = 0.0, headFast = 0.0, turnFast = 0.0, moved = 0.0, deepest = 0.0, ready = 0.0, back = 0.0;
		for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870}) for (const double hz : {30.0, 144.0}) for (const int side : {1, -1})
		{
			for (const double edge : {-5.0, 4.0, 15.0, 22.0, 30.0, 45.0})
			{
				Carrier c;
				c.Plays = true;
				c.Around = Wall(edge * side, side);
				c.Id = id;
				const double dt = 1.0 / hz;
				Vec3 bore;
				bool out = start == 0; // by itself it begins with a lean back behind the edge, which is not looked at here
				c.Roll = 0.0;
				for (double t = 0.0; t < 1.5; t += dt) { c.Step(dt); } // the gun is drawn first
				const auto play = [&](double seconds, double roll, bool button, bool aiming, double yaw, double pitch, bool still)
				{
					for (double t = 0.0; t < seconds; t += dt)
					{
						const Vec3 grip = c.Grip, eye = LeanPose{c.Lean, {}}.Eye();
						c.Roll = MoveTowards(c.Roll, roll * side, 120.0 * dt);
						c.Button = button && start == 0;
						c.Aiming = aiming;
						if (c.Shot.Steers()) { c.Shot.Turn(yaw * side * dt, pitch * dt); }
						c.Step(dt);
						const Vec3 now = Normalized(c.Muzzle - c.Grip);
						const double head = Length(LeanPose{c.Lean, {}}.Eye() - eye);
						if (Length(bore) > 0.0)
						{
							gunFast = std::max(gunFast, (Length(c.Grip - grip) - head) / dt);
							headFast = std::max(headFast, head / dt);
							turnFast = std::max(turnFast, std::asin(Clamp(Length(Cross(bore, now)), 0.0, 1.0)) * RadToDeg / dt);
						}
						bore = now;
						moved = still ? std::max(moved, head) : moved;
						deepest = out ? std::max(deepest, c.Inside()) : deepest;
					}
				};
				const double rolled = start == 0 ? 0.0 : edge < 10.0 ? -14.0 : 5.0; // by itself needs a head that is behind the edge already
				play(1.0, rolled, false, false, 0, 0, false);
				const bool can = start == 0 || c.Shot.Steers();
				for (double t = 0.0; t < 2.0 && start == 0 && !(c.Peek.Settled() && c.Hands.CanFire() && c.Hands.LeftHanded() == (side > 0) && c.Shot.Steers()); t += dt)
				{
					play(dt * .5, rolled, true, false, 0, 0, false);
					ready = std::max(ready, t);
				}
				if (start == 0) { EXPECT(c.Shot.Steers()); }
				if (!can) { continue; } // too far from this edge: it waits for the button or for a deeper lean
				play(.6, rolled, true, false, 0, 0, false);
				out = true;
				// The hand goes to its limits all round, the roll with it. The head does not notice.
				play(1.0, rolled + (start ? 4.0 : 25.0), true, false, 200, 100, true);
				EXPECT_NEAR(c.Shot.YawDeg() * side, CornerTuning::MostOut, 1e-6);
				EXPECT_NEAR(c.Shot.PitchDeg(), CornerTuning::MostUp, 1e-6);
				EXPECT(c.Peek.Blind() > .9 && std::fabs(c.Shot.RollDeg()) <= CornerTuning::MostRoll);
				play(1.0, rolled, true, false, -200, -100, true);
				EXPECT_NEAR(-c.Shot.YawDeg() * side, CornerShot::MostInward(GetWeapon(id).MuzzleForwardCm), 1e-6);
				play(.5, rolled, true, false, 50, 100, true);
				// Aim: the head comes out as far as the controller is rolled, and the gun looks where the eyes do.
				play(.6, 26.0, true, true, 0, 0, false);
				EXPECT(!c.Shot.Steers() && std::fabs(c.Shot.YawDeg()) + std::fabs(c.Shot.PitchDeg()) < .1);
				EXPECT_NEAR(c.Lean * side, 26.0, .1);
				if (start == 0)
				{
					// Button still held: aim let go, and the head goes back behind the edge.
					play(1.0, 26.0, true, false, 60, 0, false);
					EXPECT(c.Shot.Steers() && c.Peek.Blind() > .9);
				}
				// Everything let go, upright again.
				double hidden = 0.0;
				while (hidden < 2.0 && (std::fabs(c.Lean) > .5 || c.Shot.Steers())) { play(dt * .5, 0.0, false, false, 0, 0, false); hidden += dt; }
				back = std::max(back, hidden);
				play(1.0, 0.0, false, false, 0, 0, false);
				EXPECT_NEAR(c.Lean, 0.0, 1e-6);
			}
		}
		std::printf("  round a corner, started %s: ready to fire within %.2f s, picture moves %.3f cm a frame while the hand turns, head %.0f cm/s, gun %.0f cm/s, turning %.0f deg/s, %.1f cm into the wall, upright within %.2f s\n",
			start ? "by itself" : "by button", ready, moved, headFast, gunFast, turnFast, deepest, back);
		EXPECT(moved < .001);
		EXPECT(gunFast < 600.0 && headFast < 420.0);
		EXPECT(deepest < 2.5);
		EXPECT(ready < 1.0);
	}
	CornerTuning::Start.Reset();
	// Nowhere near an edge the button does nothing, and the eyes keep the controller.
	Carrier open;
	open.Plays = open.Button = true;
	for (int i = 0; i < 200; ++i) { open.Roll = 10.0; open.Step(.01); EXPECT(!open.Shot.Steers()); }
	EXPECT_NEAR(open.Lean, 10.0, 1e-6);
}

/** Walking and running into walls, square and at a slant: the gun is up in time, and no faster than arms are. */
void SeesTheWallComing()
{
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870}) for (const bool aiming : {false, true})
	{
		double fastest = 0.0, deepest = 0.0, still = 0.0, restless = 0.0;
		for (const double hz : {30.0, 60.0, 144.0}) for (const double speed : {150.0, 330.0, 600.0}) for (const double slant : {0.0, 45.0, -45.0}) for (const double from : {60.0, 110.0, 400.0})
		{
			Carrier c;
			c.Id = id;
			c.Aiming = aiming;
			c.Around.Plane = from;
			c.Around.SlantDeg = slant;
			const double dt = 1.0 / hz;
			for (double t = 0.0; t < 1.5; t += dt) { c.Step(dt); }
			double standing = 0.0;
			for (double t = 0.0; t < 5.0; t += dt)
			{
				const Vec3 grip = c.Grip;
				c.Velocity.x = MoveTowards(c.Velocity.x, c.Around.Plane > 34.0 ? speed : 0.0, 1400.0 * dt);
				c.Around.Plane = std::max(c.Around.Plane - c.Velocity.x * dt * std::cos(slant * DegToRad), 34.0);
				c.Step(dt);
				fastest = std::max(fastest, Length(c.Grip - grip) / dt);
				deepest = std::max(deepest, c.Inside());
				// It does not go to and fro in front of the wall either.
				standing = c.Velocity.x <= 0.0 && t > 0.1 ? standing + dt : 0.0;
				restless = standing > 1.0 ? std::max(restless, Length(c.Grip - grip) / dt) : restless;
			}
			still = std::max(still, c.Inside());
		}
		std::printf("  walking into a wall, %-14s %s: gun at most %.0f cm/s, %.1f cm into it, %.1f when standing\n", GetWeapon(id).Name, aiming ? "aimed" : "held ", fastest, deepest, still);
		EXPECT(fastest < 400.0);
		EXPECT(deepest < 0.5);
		EXPECT(restless < 3.0);
	}
}

/** Turning to a wall with room for a level gun leaves it level and at the eye, standing still or walking along the wall. */
void TurningKeepsTheGunLevel()
{
	double most = 0.0, least = 1.0;
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870}) for (const double off : {130.0, 160.0, 200.0, 250.0})
	{
		for (const double turning : {60.0, 120.0, 200.0, 360.0, 720.0}) for (const int side : {1, -1}) for (const double walking : {0.0, 330.0})
		{
			Carrier c;
			c.Id = id;
			c.Aiming = true;
			c.Around.Plane = off;
			c.Around.SlantDeg = 80.0 * side;
			constexpr double dt = 1.0 / 144;
			for (double t = 0.0; t < 3.0; t += dt)
			{
				c.Around.SlantDeg = t < 1.5 ? c.Around.SlantDeg : MoveTowards(c.Around.SlantDeg, 0.0, turning * dt);
				c.Velocity = Vec3{std::sin(c.Around.SlantDeg * DegToRad), -std::cos(c.Around.SlantDeg * DegToRad), 0} * (walking * side);
				c.Step(dt);
				if (t > 1.0)
				{
					most = std::max(most, std::fabs(c.Muzzle.z - c.Grip.z));
					least = std::min(least, c.Handling.Level());
				}
			}
		}
	}
	std::printf("  turning to a wall: muzzle at most %.2f cm up\n", most);
	EXPECT(most < 0.1 && least > 0.999);
}

void FindsEdges()
{
	for (const int side : {-1, 1})
	{
		for (const double y : {-30.0, -3.0, 0.0, 7.7, 21.0, 40.0})
		{
			const CornerEdge edge = FindCorner(PeekInput{}, 0, Wall(y * side, side));
			EXPECT(edge.Side == side);
			EXPECT_NEAR(edge.Y, y * side, 0.3);
			EXPECT_NEAR(edge.Depth, 37.0, 0.01);
		}
	}
	EXPECT(FindCorner(PeekInput{}, 0, World{}).Side == 0);
	EXPECT(FindCorner(PeekInput{}, 0, World{{{{45, -500, 0}, {65, 500, 300}}}}).Side == 0); // a plain wall
	EXPECT(FindCorner(PeekInput{}, 0, World{{{{100, -500, 0}, {120, 10, 300}}}}).Side == 0); // out of the gun's reach
	// A wall close beside the body is no edge.
	EXPECT(FindCorner(PeekInput{}, 0, World{{{{-200, 35, 0}, {300, 60, 300}}}}).Side == 0);
	// A post: the lean says which side is meant.
	const World post{{{{45, -20, 0}, {65, 20, 300}}}};
	PeekInput in;
	in.LeanDeg = 10;
	EXPECT(FindCorner(in, 0, post).Side == 1);
	in.LeanDeg = -10;
	EXPECT(FindCorner(in, 0, post).Side == -1);
	// Looking down a stairwell or up at a gallery works the same.
	in = {};
	in.AimPitchDeg = -25;
	EXPECT_NEAR(FindCorner(in, 0, Wall(20, 1)).Y, 20.0, 0.3);
}

void GunGoesFirst()
{
	for (const int side : {-1, 1})
	{
		const World world = Wall(30.0 * side, side);
		const double line = 34.0 * side;
		CornerPeek peek;
		PeekInput in;
		in.LeanDeg = 10.0 * side;
		Settle(peek, in, world);
		EXPECT(peek.Side() == side);
		const double eye = EyeY(in);
		EXPECT(eye * side < 30.0); // the head is behind the wall
		EXPECT_NEAR(eye + peek.GunSlide(eye), line, 0.3); // the gun is not
		EXPECT(peek.Blind() > 0.5);
		// From the hip it is held to the right of the eye. That must not put it into the wall on either side.
		for (const double hip : {-13.0, 13.0}) { EXPECT((eye + hip + peek.GunSlide(eye + hip)) * side > 33.5); }
		EXPECT(peek.ExtraSpreadDeg() > 0.5);
		EXPECT(peek.SwayScale() > 1.0);

		// Leaning on brings the eye to the gun, which stays where it is.
		in.Aiming = true;
		for (double lean = 10.0; EyeSide(lean, in.Posture) < 30.5; lean += 0.25)
		{
			in.LeanDeg = lean * side;
			peek.Update(in, 0.01, world);
			const double at = EyeY(in);
			EXPECT_NEAR(at + peek.GunSlide(at), line, 1.5);
			EXPECT(peek.AimLimit() < 0.5);
		}
		in.LeanDeg = peek.SightLeanDeg(in.Posture);
		Settle(peek, in, world);
		EXPECT_NEAR(EyeY(in), line, 0.3);
		EXPECT_NEAR(peek.Blind(), 0.0, 1e-9);
		EXPECT(peek.Rested() > 0.99);
		EXPECT(peek.SwayScale() < 0.35);
		EXPECT(peek.KickScale() < 0.65);
	}
}

/** With aim held, the front post stands in the ring wherever the eye looks past the edge, and the gun is never in the wall. */
void SightsComeToTheEye()
{
	constexpr double Ring = 0.7; // cm, the M4's
	const double rear = SightedHold(WeaponId::M4A1).x - 5.8, front = rear + 37.0;
	for (const int side : {-1, 1})
	{
		for (const double edge : {8.0, 15.0, 22.0, 30.0, 36.0})
		{
			const World world = Wall(edge * side, side);
			int clear = 0;
			for (double lean = 0.0; lean <= 32.0; lean += 0.5)
			{
				for (const bool button : {true, false})
				{
					CornerPeek peek;
					PeekInput in;
					in.Aiming = button;
					// Rolled there at the speed of a hand, then held for a second.
					for (double at = 0.0; at < lean; at += 2.0) { in.LeanDeg = at * side; peek.Update(in, 1.0 / 60, world); }
					in.LeanDeg = lean * side;
					Settle(peek, in, world);
					const double eye = EyeY(in), off = peek.GunSlide(eye), past = side * eye - edge;
					// Where the barrel is: below the sights, tilted with the gun. A gun on its way in may still be beside the eye.
					const double barrel = eye + off - in.SightHeightCm * std::sin((in.LeanDeg + peek.CantDeg()) * DegToRad);
					if (past > 0.0) { EXPECT(side * barrel - edge > 0.5); }
					if (past < 1.0 || (!button && !peek.OnSights())) { continue; }
					++clear;
					EXPECT(std::fabs(off) * (1.0 - rear / front) < Ring);
					EXPECT(peek.AimLimit() == 1.0);
				}
			}
			EXPECT(clear > 0);
		}
	}
}

/** From cover to full view the eye only ever moves the way the player leans, without steps. */
void OneContinuousAxis()
{
	for (const double y : {-6.0, 5.0, 18.0, 30.0})
	{
		const World world = Wall(y, 1);
		PeekInput in;
		in.Aiming = true;
		in.LeanDeg = -10.0;
		CornerPeek peek;
		Settle(peek, in, world);
		int side0 = peek.Side();
		double eye = EyeY(in), gun = eye + peek.GunSlide(eye), most = 0.0, mostGun = 0.0;
		for (; in.LeanDeg < 32.0; in.LeanDeg += 0.1)
		{
			for (int i = 0; i < 30; ++i) { peek.Update(in, 0.01, world); } // the settled state for every angle
			const double now = EyeY(in), nowGun = now + peek.GunSlide(now);
			EXPECT(now >= eye - 1e-6);
			most = std::max(most, now - eye);
			if (peek.Side() == side0) { mostGun = std::max(mostGun, std::fabs(nowGun - gun)); } // but for going to the edge and letting go
			side0 = peek.Side();
			eye = now;
			gun = nowGun;
		}
		EXPECT(most < 0.6);
		EXPECT(mostGun < 3.4); // once, when the sights come to the eye
	}
	// All the way out nothing holds the body back.
	CornerPeek peek;
	PeekInput in;
	in.Aiming = true;
	in.LeanDeg = 32.0;
	Settle(peek, in, Wall(5, 1));
	EXPECT_NEAR(peek.Rested(), 0.0, 1e-9);
}

void LeavesWalkersAlone()
{
	const World door{{{{45, -500, 0}, {65, -45, 300}}, {{45, 45, 0}, {65, 500, 300}}}};
	CornerPeek peek;
	PeekInput in;
	Settle(peek, in, door);
	EXPECT(peek.Side() == 0);
	in.Aiming = true; // in the middle of a doorway, nothing to rest on
	Settle(peek, in, door);
	EXPECT_NEAR(peek.Rested(), 0.0, 1e-9);
	EXPECT_NEAR(peek.GunSlide(0.0), 0.0, 1e-9);

	Settle(peek, in, Wall(5, 1));
	EXPECT(peek.Rested() > 0.99);
	in.SpeedCmS = 330.0;
	Settle(peek, in, Wall(5, 1), 0.15);
	EXPECT(peek.Side() == 0);
	in.SpeedCmS = 0.0;
	in.CanRest = false; // reloading
	Settle(peek, in, Wall(5, 1));
	EXPECT(peek.Side() == 0);
}

void TouchesOnce()
{
	int touches = 0;
	CornerPeek peek;
	PeekInput in;
	in.Aiming = true;
	for (int i = 0; i < 200; ++i)
	{
		peek.Update(in, 0.01, Wall(5, 1));
		touches += peek.JustTouched();
	}
	EXPECT(touches == 1);
	// To the other side of a post without teleporting the gun.
	const World post{{{{45, -20, 0}, {65, 20, 300}}}};
	in.LeanDeg = 14.0;
	Settle(peek, in, post);
	EXPECT(peek.Side() == 1);
	double last = peek.GunSlide(0.0), most = 0.0;
	in.LeanDeg = -14.0;
	for (int i = 0; i < 100; ++i)
	{
		peek.Update(in, 0.01, post);
		most = std::max(most, std::fabs(peek.GunSlide(0.0) - last));
		last = peek.GunSlide(0.0);
	}
	EXPECT(peek.Side() == -1);
	EXPECT(most < 9.0);
	// A trembling hand does not make it knock again and again, whatever the angle.
	for (double lean = 0.0; lean <= 32.0; lean += 0.25)
	{
		CornerPeek held;
		touches = 0;
		for (int i = 0; i < 300; ++i)
		{
			in.Aiming = false;
			in.LeanDeg = lean + 0.3 * std::sin(i * 0.9);
			held.Update(in, 1.0 / 60, Wall(15, 1));
			touches += held.JustTouched();
		}
		EXPECT(touches <= 1);
	}
}

void RestsOnSills()
{
	CornerPeek peek;
	PeekInput in;
	in.Aiming = true;
	const auto sill = [](double top) { return World{{{{45, -500, 0}, {75, 500, top}}}}; };
	Settle(peek, in, sill(155));
	EXPECT(peek.Rested() > 0.99);
	Settle(peek, in, sill(130));
	EXPECT_NEAR(peek.Rested(), 0.0, 1e-9);
}

void ComesUpBehindLowCover()
{
	const auto cover = [](double top) { return World{{{{45, -500, 0}, {75, 500, top}}}}; };
	const auto eyeAt = [](double crouch) { return Stance{crouch, 0.0}.EyeHeight(); };
	for (const double top : {112.0, 125.0, 140.0, 150.0})
	{
		EXPECT_NEAR(eyeAt(CrouchToShootOver(0.0, 0.0, cover(top))), top + 10.0, 0.5);
	}
	EXPECT_NEAR(CrouchToShootOver(0.0, 0.0, cover(90)), 1.0, 1e-9);  // already over it
	EXPECT_NEAR(CrouchToShootOver(0.0, 0.0, cover(300)), 1.0, 1e-9); // a wall
	EXPECT_NEAR(CrouchToShootOver(0.0, 0.0, World{}), 1.0, 1e-9);
	World low = cover(140);
	low.Blocks.push_back({{-100, -100, 155}, {40, 100, 170}}); // something over the head
	EXPECT_NEAR(CrouchToShootOver(0.0, 0.0, low), 1.0, 1e-9);
	// The gun then lies on the cover.
	PeekInput in;
	in.Aiming = true;
	in.Posture.Crouch = CrouchToShootOver(0.0, 0.0, cover(140));
	CornerPeek peek;
	Settle(peek, in, cover(140));
	EXPECT(peek.Rested() > 0.99);
}

/** Out and back by lean alone, without the aim button. */
void RollIsEnough()
{
	for (const int side : {-1, 1})
	{
		const World world = Wall(18.0 * side, side);
		CornerPeek peek;
		PeekInput in;
		in.LeanDeg = 5.0 * side;
		Settle(peek, in, world);
		EXPECT(!peek.OnSights());
		in.LeanDeg = 18.0 * side;
		Settle(peek, in, world);
		EXPECT(peek.OnSights());
		in.LeanDeg = 32.0 * side; // the hips have let go, the sights are still up
		Settle(peek, in, world);
		EXPECT(peek.OnSights());
			in.LeanDeg = 5.0 * side;
		Settle(peek, in, world);
		EXPECT(!peek.OnSights());
		in.LeanDeg = 24.0 * side;
		Settle(peek, in, world);
		in.LeanDeg = 0.0;
		Settle(peek, in, world);
		EXPECT(!peek.OnSights() && peek.Side() == 0);
	}
}

/** On the edge in under 200 ms, off it in under 100. */
void TakesUpQuickly()
{
	for (const double y : {-6.0, -3.0, 0.0})
	{
		CornerPeek peek;
		PeekInput in;
		in.Aiming = true;
		double seconds = 0.0;
		while (peek.Rested() < 0.95 && seconds < 1.0)
		{
			peek.Update(in, 1.0 / 60, Wall(y, 1));
			seconds += 1.0 / 60;
			}
		EXPECT(seconds < 0.2);
		in.SpeedCmS = 330.0;
		for (seconds = 0.0; peek.Rested() > 0.0 && seconds < 1.0; seconds += 1.0 / 60) { peek.Update(in, 1.0 / 60, Wall(y, 1)); }
		EXPECT(seconds < 0.1);
	}
}

/** Looking along a wall at a slant. Traced as a plane, since the boxes here are square. */
void PlainWallsAreNoCorners()
{
	for (double degrees = 5.0; degrees <= 60.0; degrees += 5.0)
	{
		const double s = std::sin(degrees * DegToRad), c = std::cos(degrees * DegToRad);
		const auto wall = [&](const Vec3& from, const Vec3& dir, double length)
		{
			const double gap = 31.0 - (from.x * s - from.y * c), speed = dir.x * s - dir.y * c;
			return gap <= 0.0 ? 0.0 : speed <= 0.0 ? length : std::min(gap / speed, length);
		};
		EXPECT(FindCorner(PeekInput{}, 0, wall).Side == 0);
	}
}

/** The same place and angle end the same way, however fast the lean was. */
void FastAndSlowEndAlike()
{
	for (const double y : {-5.0, 5.0, 15.0, 25.0})
	{
		for (const double speed : {40.0, 230.0, 420.0})
		{
			CornerPeek peek;
			PeekInput in;
			for (; in.LeanDeg < 32.0; in.LeanDeg = std::min(in.LeanDeg + speed / 30, 32.0)) { peek.Update(in, 1.0 / 30, Wall(y, 1)); }
			double last = EyeY(in);
			for (int i = 0; i < 30; ++i)
			{
				peek.Update(in, 1.0 / 30, Wall(y, 1));
				EXPECT(EyeY(in) >= last - 1e-9);
				last = EyeY(in);
			}
			EXPECT(peek.OnSights());
			in.SpeedCmS = 198.0; // walking off with the sights up
			Settle(peek, in, Wall(y, 1), 0.2);
			EXPECT(!peek.OnSights() && peek.Side() == 0);
		}
	}
}

/** Sights go up once and stay, or stay down, with a hand that trembles and drifts. */
void SightsDoNotFlicker()
{
	for (const double y : {-6.0, 0.0, 8.0, 15.0, 25.0, 35.0})
	{
		for (double lean = 0.0; lean <= 32.0; lean += 0.2)
		{
			CornerPeek peek;
			PeekInput in;
			int changes = 0, limits = 0;
			bool up = false;
			double limit = 1.0;
			for (int i = 0; i < 240; ++i)
			{
				in.LeanDeg = lean + 0.5 * std::sin(i * 0.9) + 0.4 * std::sin(i * 0.03);
				peek.Update(in, 1.0 / 60, Wall(y, 1));
				changes += peek.OnSights() != up;
				up = peek.OnSights();
				limits += peek.AimLimit() != limit;
				limit = peek.AimLimit();
			}
			EXPECT(changes <= 1);
			EXPECT(limits <= 2); // down behind the edge, up at it
		}
	}
}

void TheGunTrails()
{
	for (const double hz : {30.0, 144.0})
	{
		LeanWeight gun;
		double lean = 0.0, least = 0.0, most = 0.0;
		for (double t = 0.0; t < 1.0; t += 1.0 / hz)
		{
			lean = std::min(lean + 130.0 / hz, 25.0);
			gun.Update(lean, 1.0 / hz);
			least = std::min(least, gun.TrailDeg);
			most = std::max(most, gun.TrailDeg);
		}
		EXPECT(least < -3.0 && least >= -7.0); // behind the head
		EXPECT(most > 0.2 && most < 2.0);      // a little past it
		EXPECT_NEAR(gun.TrailDeg, 0.0, 0.02);
	}
}

void KeysMoveABody()
{
	for (const double hz : {30.0, 60.0, 144.0, 240.0})
	{
		KeyLean key;
		double angle = 0.0, seconds = 0.0, last = 0.0;
		while (angle < 31.99 && seconds < 2.0)
		{
			angle = key.Step(angle, 32.0, 230.0, 1.0 / hz);
			seconds += 1.0 / hz;
			EXPECT(angle >= last && angle <= 32.0);
			last = angle;
		}
		EXPECT(seconds > 0.19 && seconds < 0.3);
		for (int i = 0; i < static_cast<int>(hz); ++i) { angle = key.Step(angle, 0.0, 230.0, 1.0 / hz); }
		EXPECT_NEAR(angle, 0.0, 1e-6);
	}
	// Turned round half way it swings on a little, then goes back.
	KeyLean key;
	double angle = 0.0;
	for (int i = 0; i < 15; ++i) { angle = key.Step(angle, 32.0, 200.0, 0.01); }
	const double turned = angle;
	angle = key.Step(angle, -32.0, 200.0, 0.01);
	EXPECT(angle > turned);
	for (int i = 0; i < 100; ++i) { angle = key.Step(angle, -32.0, 200.0, 0.01); }
	EXPECT_NEAR(angle, -32.0, 1e-6);
}

/** Hands that go round a corner can be shot there. */
void HandsCanBeHit()
{
	BodyPose pose;
	const auto before = BodyZones(pose);
	pose.HandsAside = 30.0;
	const auto after = BodyZones(pose);
	EXPECT_NEAR(after[6].A.y, before[6].A.y, 1.0);         // left shoulder
	EXPECT_NEAR(after[7].B.y, before[7].B.y + 30.0, 0.01); // left hand
	EXPECT_NEAR(after[0].A.y, before[0].A.y, 1e-9);        // head
}

/**
 * How much of somebody at a door frame a guard 5 m away sees, with the body and the arms as the game poses them. The
 * edge is so far from the middle of the body, the guard stands so far to the open side of the middle.
 */
struct Doorway
{
	World Frame;
	BodyPose Pose;
	HeldGun Gun;
	Vec3 Guard;

	Doorway(double edge, double leanDeg, double aside, int side, WeaponId Id = WeaponId::M4A1, double crouch = 0.0, bool leftHanded = false, bool aiming = true)
	{
		// Jambs 13 cm deep with 2.4 cm of casing on each face.
		Frame = side > 0 ? World{{{{45, -500, 0}, {62.8, edge, 300}}}} : World{{{{45, -edge, 0}, {62.8, 500, 300}}}};
		Guard = {494, aside * side, 165};
		CornerPeek peek;
		PeekInput in;
		in.LeanDeg = leanDeg * side;
		in.Posture.Crouch = crouch;
		in.Aiming = aiming;
		const double hand = leftHanded ? -1.0 : 1.0;
		in.HandSide = hand;
		in.GunSideCm = (aiming ? SightedHold(Id).y : HipHold(Id).y) * hand;
		Settle(peek, in, Frame);

		Pose.Lean.AngleDeg = in.LeanDeg;
		Pose.Lean.Posture.Crouch = crouch;
		Gait gait;
		GaitInput stand;
		stand.Hold = 1.0;
		stand.Aim = aiming ? 1.0 : 0.0;
		// Somebody left-handed stands as somebody right-handed does at the other corner.
		stand.Corner = peek.Side() * hand;
		Pose = leftHanded ? Mirrored(Pose) : Pose;
		for (int i = 0; i < 120; ++i)
		{
			gait.Update(Pose, stand, 1.0 / 60.0, [](double, double, double) { return GroundPoint{0.0, {0, 0, 1}}; });
		}
		Pose = leftHanded ? Mirrored(Pose) : Pose;
		const double lean = (in.LeanDeg + peek.CantDeg()) * DegToRad;
		const Vec3 eye = Pose.EyePoint(), y{0, std::cos(lean), -std::sin(lean)}, z{0, std::sin(lean), std::cos(lean)};
		Vec3 held = aiming ? SightedHold(Id) : HipHold(Id);
		held.y *= hand;
		GunHold hold;
		hold.Id = Id;
		hold.Firmness = 1.0;
		hold.Gun = {eye + Vec3{held.x, peek.GunSlide((eye + y * held.y + z * (held.z + GetWeapon(Id).SightHeightCm)).y), 0} + y * held.y + z * held.z, {1, 0, 0}, y, z};
		HoldEitherWay(Pose, hold, leftHanded ? 1.0 : 0.0);
		Gun = {hold.Gun.Origin, hold.Gun.Origin + Vec3{GetWeapon(Id).MuzzleForwardCm, 0, 0}};
	}

	bool Sees(const Vec3& point) const
	{
		const Vec3 way = point - Guard;
		const double length = Length(way);
		return Frame(Guard, way * (1.0 / length), length) >= length - 1e-6;
	}

	/** Two looks as PeakBot takes them. */
	double Share() const
	{
		const auto sees = [this](const Vec3& p) { return Sees(p); };
		const auto zones = BodyZones(Pose);
		return 0.5 * (ExposedOutline(zones, Guard, sees, &Gun, 6, 0.25) + ExposedOutline(zones, Guard, sees, &Gun, 6, 0.75));
	}

	/** Counted another way: a ray through every square centimetre, against the shapes that bullets hit. */
	double Counted() const
	{
		auto zones = BodyZones(Pose);
		zones.push_back({Gun.Grip, Gun.Muzzle, HeldGun::Radius, Zone::RightArm});
		int all = 0, seen = 0;
		for (double y = -110.0; y < 110.0; y += 1.0)
		{
			for (double z = 0.0; z < 190.0; z += 1.0)
			{
				const Vec3 way = Normalized(Vec3{0, y, z} - Guard);
				double nearest = 1e9;
				for (const auto& part : zones)
				{
					const Interval in = IntersectCapsule(Guard, way, part.A, part.B, part.Radius);
					nearest = in.Valid() ? std::min(nearest, in.Enter) : nearest;
				}
				if (nearest < 1e8)
				{
					++all;
					seen += Frame(Guard, way, nearest) >= nearest - 1e-6 ? 1 : 0;
				}
			}
		}
		return static_cast<double>(seen) / all;
	}
};

/** The mirror is exact for what a guard sees, and which hand shows less of the player round which corner. */
void WhichHandShowsLess()
{
	for (const bool aiming : {false, true})
	{
		for (const WeaponId id : {WeaponId::M4A1, WeaponId::Glock17})
		{
			struct Place { double Edge, Lean; };
			for (const Place& p : aiming ? std::vector<Place>{{22, 24}, {30, 31}} : std::vector<Place>{{22, 6}, {22, 9}, {30, 12}})
			{
				for (const double crouch : {0.0, 1.0})
				{
					const auto seen = [&](int side, bool left) { return 100.0 * Doorway(p.Edge, p.Lean, 40, side, id, crouch, left, aiming).Counted(); };
					const double rightRight = seen(1, false), rightLeft = seen(1, true), leftLeft = seen(-1, true), leftRight = seen(-1, false);
					EXPECT_NEAR(leftLeft, rightRight, .4);
					EXPECT_NEAR(leftRight, rightLeft, .4);
					std::printf("  %s, %-8s %s, edge %.0f, %2.0f degrees: hand on the corner's side %4.1f %% seen, the other hand %4.1f %%\n", aiming ? "aiming       " : "round the edge", GetWeapon(id).Name,
						crouch > 0.0 ? "kneeling" : "standing", p.Edge, p.Lean, rightRight, rightLeft);
				}
			}
		}
	}
}

/** Kneeling, the lean goes from side to side and the edge with it: the feet stay, nothing jumps. */
void KneelingFeetStay()
{
	Gait gait;
	BodyPose pose;
	pose.Lean.Posture.Crouch = 1.0;
	GaitInput in;
	in.Hold = in.Aim = 1.0;
	const auto ground = [](double, double, double) { return GroundPoint{0.0, {0, 0, 1}}; };
	for (int i = 0; i < 200; ++i) { gait.Update(pose, in, 1.0 / 60.0, ground); }
	const Vec3 feet[] = {pose.Bones.Leg[0][2], pose.Bones.Leg[1][2]};
	double farFoot = 0.0, step = 0.0;
	for (int i = 0; i < 600; ++i)
	{
		const BodyBones before = pose.Bones;
		pose.Lean.AngleDeg = 25.0 * std::sin(i / 60.0 * 3.0);
		in.Corner = pose.Lean.AngleDeg > 5.0 ? 1.0 : pose.Lean.AngleDeg < -5.0 ? -1.0 : 0.0;
		gait.Update(pose, in, 1.0 / 60.0, ground);
		for (int leg = 0; leg < 2; ++leg)
		{
			farFoot = std::max(farFoot, Length(pose.Bones.Leg[leg][2] - feet[leg]));
			for (int joint = 0; joint < 3; ++joint) { step = std::max(step, Length(pose.Bones.Leg[leg][joint] - before.Leg[leg][joint])); }
		}
	}
	EXPECT(farFoot < 2.0);
	EXPECT(step < 3.0);
	std::printf("  kneeling side to side: feet move %.1f cm, fastest joint %.1f cm a frame\n", farFoot, step);
}

void DoorwayShowsWhatTheGameMeasures()
{
	for (const int side : {-1, 1})
	{
		for (const double edge : {22.0, 30.0})
		{
			for (const double lean : {24.0, 31.0})
			{
				double before = 0.0;
				for (const double aside : {0.0, 30.0, 60.0, 90.0})
				{
					const Doorway door(edge, lean, aside, side);
					const double share = door.Share();
					EXPECT_NEAR(share, door.Counted(), 0.04);
					EXPECT(share >= before - 0.01); // the farther he stands to the open side, the more he sees
					before = share;
				}
			}
		}
	}
	// The spread elbows behind a pistol show little more than the arms on a rifle.
	for (const int side : {-1, 1})
	{
		for (const double edge : {22.0, 30.0})
		{
			for (const double lean : {24.0, 31.0})
			{
				for (const double aside : {0.0, 60.0})
				{
					EXPECT(Doorway(edge, lean, aside, side, WeaponId::Glock17).Share() < Doorway(edge, lean, aside, side).Share() + .025);
				}
			}
		}
	}
	// Kneeling, neither side is much the better one to peek from. The left arm holds the gun far out, which costs a little.
	struct Kneeling { double Edge, Lean; };
	for (const Kneeling& k : {Kneeling{8, 11}, Kneeling{15, 17}, Kneeling{22, 24}, Kneeling{30, 31}})
	{
		const double left = Doorway(k.Edge, k.Lean, 0, -1, WeaponId::M4A1, 1.0).Counted(), right = Doorway(k.Edge, k.Lean, 0, 1, WeaponId::M4A1, 1.0).Counted();
		EXPECT_NEAR(left, right, k.Edge < 25.0 ? 0.04 : 0.055);
		std::printf("  kneeling, edge %.0f, %.0f degrees: left %.1f, right %.1f %%\n", k.Edge, k.Lean, 100.0 * left, 100.0 * right);
	}
	// Measured in the game with the aim button held (build 0b6b521), the guard at these places: lean, share seen. With the
	// gun at the hip an upright body shows 1 %; aimed, the gun and the left arm are out at the edge already.
	struct Measured { double Edge, Aside; std::vector<std::pair<double, double>> Seen; };
	const Measured places[] = {
		{22, 37, {{0, 0.10}, {7, 0.17}, {12, 0.19}, {18, 0.24}, {24, 0.32}, {31.5, 0.40}}},
		{30, 45, {{0, 0.00}, {5, 0.08}, {12, 0.10}, {17, 0.11}, {24, 0.17}, {31, 0.24}}}};
	for (const Measured& place : places)
	{
		for (const auto& [lean, seen] : place.Seen)
		{
			// Four points, and one for poses that changed since.
			EXPECT_NEAR(Doorway(place.Edge, lean, place.Aside, 1).Share(), seen, 0.05);
		}
	}
	std::printf("  door, edge 22, 31 degrees: %.0f %% seen from straight ahead, %.0f %% from 60 cm aside\n", 100.0 * Doorway(22, 31, 0, -1).Share(), 100.0 * Doorway(22, 31, 60, -1).Share());
}
}

int main()
{
	DoorwayShowsWhatTheGameMeasures();
	KneelingFeetStay();
	FindsEdges();
	WhichHandShowsLess();
	HandsCarryTheGun();
	HandsChangeAtTheEdge();
	PlaysRoundACorner();
	SeesTheWallComing();
	TurningKeepsTheGunLevel();
	GunGoesFirst();
	SightsComeToTheEye();
	OneContinuousAxis();
	LeavesWalkersAlone();
	TouchesOnce();
	RestsOnSills();
	ComesUpBehindLowCover();
	RollIsEnough();
	TakesUpQuickly();
	TheGunTrails();
	PlainWallsAreNoCorners();
	FastAndSlowEndAlike();
	SightsDoNotFlicker();
	KeysMoveABody();
	HandsCanBeHit();
	return Report();
}
