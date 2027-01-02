// Corners made of boxes: finding the edge, resting the gun, bringing the head round.
#include <vector>

#include "Anatomy.h"
#include "BodyModels.h"
#include "Check.h"
#include "CornerStage.h"
#include "Exposure.h"
#include "Gait.h"
#include "WeaponModels.h"

using namespace PeakCore;

namespace
{
void Settle(CornerPeek& peek, const PeekInput& in, const World& world, double seconds = 1.0)
{
	for (double t = 0.0; t < seconds; t += 0.01) { peek.Update(in, 0.01, world); }
}

double EyeY(const PeekInput& in) { return EyeSide(in.LeanDeg, in.Posture); }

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
			c.Round = !aiming;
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
	// The worst of these come from a lean at 400 degrees a second, faster than anybody rolls a controller.
	EXPECT(fastest < 1100.0);
	EXPECT(swing < 1700.0); // it was 3,500 when the gun was drawn back in one frame
	EXPECT(deepest < .5);
	EXPECT(slowest < 0.35);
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
			c.Round = true;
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
	{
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
				c.Roll = 0.0;
				for (double t = 0.0; t < 1.5; t += dt) { c.Step(dt); } // the gun is drawn first
				const auto play = [&](double seconds, double roll, bool button, bool aiming, double yaw, double pitch, bool still)
				{
					for (double t = 0.0; t < seconds; t += dt)
					{
						const Vec3 grip = c.Grip, eye = LeanPose{c.Lean, c.Posture()}.Eye();
						c.Roll = MoveTowards(c.Roll, roll * side, 120.0 * dt);
						c.Button = button;
						c.Aiming = aiming;
						if (c.Shot.Steers()) { c.Shot.Turn(yaw * side * dt, pitch * dt); }
						c.Step(dt);
						const Vec3 now = Normalized(c.Muzzle - c.Grip);
						const double head = Length(LeanPose{c.Lean, c.Posture()}.Eye() - eye);
						if (Length(bore) > 0.0)
						{
							gunFast = std::max(gunFast, (Length(c.Grip - grip) - head) / dt);
							headFast = std::max(headFast, head / dt);
							turnFast = std::max(turnFast, std::asin(Clamp(Length(Cross(bore, now)), 0.0, 1.0)) * RadToDeg / dt);
						}
						bore = now;
						moved = still ? std::max(moved, head) : moved;
						deepest = std::max(deepest, c.Inside());
					}
				};
				constexpr double rolled = 0.0;
				play(1.0, rolled, false, false, 0, 0, false);
				for (double t = 0.0; t < 2.0 && !(c.Peek.Settled() && c.Hands.CanFire() && c.Hands.LeftHanded() == (side > 0) && c.Shot.Steers()); t += dt)
				{
					play(dt * .5, rolled, true, false, 0, 0, false);
					ready = std::max(ready, t);
				}
				EXPECT(c.Shot.Steers());
				play(.6, rolled, true, false, 0, 0, false);
				// The hand goes to its limits all round, the roll with it. The head does not notice.
				play(1.0, rolled + 25.0, true, false, 200, 100, true);
				EXPECT_NEAR(c.Shot.YawDeg() * side, CornerTuning::MostOut, 1e-6);
				EXPECT_NEAR(c.Shot.PitchDeg(), CornerTuning::MostUp, 1e-6);
				EXPECT(c.Peek.Blind() > .9 && std::fabs(c.Shot.RollDeg()) <= CornerTuning::MostRoll);
				// The head is down behind the arms, by as much as asked, and the gun less.
				EXPECT_NEAR(c.Posture().TorsoDrop(), CornerTuning::HunchCm, .1);
				EXPECT(c.Shot.Hunched() > .9 && c.Shot.Raised(c.Posture()).z > 5.0);
				play(1.0, rolled, true, false, -200, -100, true);
				EXPECT_NEAR(-c.Shot.YawDeg() * side, CornerShot::MostInward(GetWeapon(id).MuzzleForwardCm), 1e-6);
				play(.5, rolled, true, false, 50, 100, true);
				// Aim: the head comes out as far as the controller is rolled, and the gun looks where the eyes do.
				play(.6, 26.0, true, true, 0, 0, false);
				EXPECT(!c.Shot.Steers() && std::fabs(c.Shot.YawDeg()) + std::fabs(c.Shot.PitchDeg()) < .1);
				EXPECT_NEAR(c.Lean * side, 26.0, .1);
				// Button still held: aim let go, and the head goes back behind the edge.
				play(1.0, 26.0, true, false, 60, 0, false);
				EXPECT(c.Shot.Steers() && c.Peek.Blind() > .9);
				// Everything let go, upright again.
				double hidden = 0.0;
				while (hidden < 2.0 && (std::fabs(c.Lean) > .5 || c.Shot.Steers())) { play(dt * .5, 0.0, false, false, 0, 0, false); hidden += dt; }
				back = std::max(back, hidden);
				play(1.0, 0.0, false, false, 0, 0, false);
				EXPECT_NEAR(c.Lean, 0.0, 1e-6);
				EXPECT_NEAR(c.Posture().Crouch, 0.0, 1e-6);
				EXPECT_NEAR(c.Shot.RollDeg(), 0.0, .1);
			}
		}
		std::printf("  round a corner: ready to fire within %.2f s, picture moves %.3f cm a frame while the hand turns, head %.0f cm/s, gun %.0f cm/s, turning %.0f deg/s, %.1f cm into the wall, upright within %.2f s\n",
			ready, moved, headFast, gunFast, turnFast, deepest, back);
		EXPECT(moved < .001);
		EXPECT(gunFast < 850.0 && headFast < 420.0); // the gun comes up in haste for who aims
		EXPECT(deepest < 1.0);
		EXPECT(ready < .6);
	}
	// Without a turn of the wrist the gun is tilted, its top towards the shooter.
	for (const int side : {1, -1})
	{
		Carrier c;
		c.Plays = c.Button = true;
		c.Around = Wall(22.0 * side, side);
		for (int i = 0; i < 120; ++i) { c.Step(1.0 / 60); }
		EXPECT(c.Shot.Steers());
		EXPECT_NEAR(c.Shot.RollDeg(), -side * CornerTuning::TiltDeg.Now(), .1);
		EXPECT_NEAR(c.Peek.KickScale(), PeekTuning::BlindKick, 1e-6);
	}
	// Under a window that begins just below the eyes the wall has no end for a lower head, so the body stays up.
	Carrier window;
	window.Plays = window.Button = true;
	window.Around = World{{{{45, -500, 0}, {65, 500, 143}}, {{45, -500, 143}, {65, 22, 300}}}};
	for (int i = 0; i < 300; ++i)
	{
		window.Roll = 10.0;
		window.Step(1.0 / 60);
		EXPECT(i < 60 || window.Shot.Steers());
	}
	EXPECT(!window.Shot.OverTop());
	EXPECT_NEAR(window.Posture().Crouch, 0.0, 1e-6);
	// Nowhere near an edge the button does nothing, and the eyes keep the controller.
	Carrier open;
	open.Plays = open.Button = true;
	for (int i = 0; i < 200; ++i) { open.Roll = 10.0; open.Step(.01); EXPECT(!open.Shot.Steers()); }
	EXPECT_NEAR(open.Lean, 10.0, 1e-6);
}

/** Behind something low the same button brings the gun over it: head hidden, barrel clear, picture still, and all of it goes back. */
void PlaysOverLowCover()
{
	double gunFast = 0.0, headFast = 0.0, turnFast = 0.0, moved = 0.0, deepest = 0.0, ready = 0.0, back = 0.0, highest = -1e9, lowest = 1e9;
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870}) for (const double hz : {30.0, 144.0})
	{
		for (const double top : {108.0, 115.0, 130.0, 145.0, 165.0}) for (const double ahead : {36.0, 45.0, 60.0}) for (const double crouch : {0.0, 1.0}) for (const double view : {-25.0, 0.0, 10.0})
		{
			Carrier c;
			c.Plays = true;
			c.Around = Counter(top, ahead);
			c.Id = id;
			c.OwnCrouch = crouch;
			c.View = view;
			const double dt = 1.0 / hz;
			const auto eye = [&] { return LeanPose{c.Lean, c.Posture()}.Eye(); };
			for (double t = 0.0; t < 1.5; t += dt) { c.Step(dt); }
			const double before = c.Inside(); // a long gun has no room at the closest walls, with or without this
			Vec3 bore;
			const auto play = [&](double seconds, double roll, bool button, bool aiming, double yaw, double pitch, bool still)
			{
				for (double t = 0.0; t < seconds; t += dt)
				{
					const Vec3 grip = c.Grip, from = eye();
					c.Roll = MoveTowards(c.Roll, roll, 120.0 * dt);
					c.Button = button;
					c.Aiming = aiming;
					if (c.Shot.Steers()) { c.Shot.Turn(yaw * dt, pitch * dt); }
					c.Step(dt);
					const Vec3 now = Normalized(c.Muzzle - c.Grip);
					const double head = Length(eye() - from);
					if (Length(bore) > 0.0)
					{
						gunFast = std::max(gunFast, (Length(c.Grip - grip) - head) / dt);
						headFast = std::max(headFast, head / dt);
						turnFast = std::max(turnFast, std::asin(Clamp(Length(Cross(bore, now)), 0.0, 1.0)) * RadToDeg / dt);
					}
					bore = now;
					moved = still ? std::max(moved, head) : moved;
					deepest = std::max(deepest, c.Inside() - before);
				}
			};
			double t = 0.0;
			for (; t < 2.0 && !(c.Shot.Top().Settled() && c.Handling.Level() > .95 && top - eye().z > CoverTuning::HideCm - 1.0); t += dt) { play(dt * .5, 0, true, false, 0, 0, false); }
			ready = std::max(ready, t);
			EXPECT(c.Shot.OverTop() && c.Shot.Top().Settled());
			play(.6, 0, true, false, 0, 0, false);
			const double under = top - eye().z;
			EXPECT(under > CoverTuning::HideCm - .3 && under < CoverTuning::FarthestUnder + .3);
			EXPECT(!c.Hands.LeftHanded());
			// All round, wherever the picture looks: the barrel stays clear of the top, and the head does not notice.
			play(1.0, 25, true, false, 200, 150, true);
			EXPECT_NEAR(c.Shot.YawDeg(), CornerTuning::MostIn, 1e-6);
			play(1.2, 0, true, false, -200, -150, true);
			EXPECT(c.Shot.OverTop());
			play(1.0, 0, true, false, 60, 10, true);
			const double lift = c.Grip.z - eye().z;
			highest = std::max(highest, lift);
			lowest = std::min(lowest, lift);
			// Aim gives the view back, and a button still held takes the gun up again.
			play(.9, 0, true, true, 0, 0, false); // it is raised first
			EXPECT(!c.Shot.Steers() && std::fabs(c.Shot.YawDeg()) + std::fabs(c.Shot.PitchDeg()) < .1);
			play(1.2, 0, true, false, 0, 0, false);
			EXPECT(c.Shot.Top().Settled());
			double down = 0.0;
			for (; down < 2.0 && (c.Shot.Top().Near() || std::fabs(c.Shot.Top().DuckBy()) > .01); down += dt) { play(dt * .5, 0, false, false, 0, 0, false); }
			back = std::max(back, down);
			play(.5, 0, false, false, 0, 0, false);
			EXPECT(!c.Shot.Top().Near() && std::fabs(c.Posture().Crouch - crouch) < .01);
		}
	}
	std::printf("  over low cover: ready to fire within %.2f s, picture moves %.3f cm a frame while the hand turns, head %.0f cm/s, gun %.0f cm/s, turning %.0f deg/s, %.1f cm into it, gun %.0f to %.0f cm over the eye, back within %.2f s\n",
		ready, moved, headFast, gunFast, turnFast, deepest, lowest, highest, back);
	EXPECT(ready < .9 && back < .9 && moved < .03);
	EXPECT(headFast < 200.0 && gunFast < 1000.0 && turnFast < 1400.0); // the muzzle has to come up from below first, across the chest
	EXPECT(deepest < 1.0);
	EXPECT(highest < 32.0); // from there on the forearms would have to grow

	// What hides nobody is no cover, and neither is a wall without an end. Nothing happens there.
	for (const World& around : {Counter(80, 45), Counter(300, 45), Counter(120, 120), World{}, World{{{{45, -300, 0}, {65, 300, 120}}, {{45, -300, 135}, {65, 300, 300}}}}})
	{
		Carrier c;
		c.Plays = c.Button = true;
		c.Around = around;
		for (int i = 0; i < 200; ++i) { c.Step(1.0 / 60); }
		EXPECT(!c.Shot.Steers() && c.Posture().Crouch == 0.0);
	}
	// At the end of low cover roll decides: level goes over it, leaning goes round it.
	for (const double roll : {0.0, 12.0})
	{
		Carrier c;
		c.Plays = true;
		c.Around = World{{{{45, -300, 0}, {65, 20, 135}}}};
		c.OwnCrouch = 1.0;
		c.Roll = roll;
		for (int i = 0; i < 120; ++i) { c.Step(1.0 / 60); }
		c.Button = true;
		for (int i = 0; i < 90; ++i) { c.Step(1.0 / 60); }
		EXPECT(c.Shot.Steers() && c.Shot.OverTop() == (roll == 0.0));
		EXPECT(roll == 0.0 || c.Peek.Settled());
	}
	CoverTuning::Over.Set(false);
	Carrier c;
	c.Plays = c.Button = true;
	c.Around = Counter(130, 45);
	for (int i = 0; i < 100; ++i) { c.Step(1.0 / 60); }
	EXPECT(!c.Shot.Steers());
	CoverTuning::Over.Set(true);
}

/**
 * The gun without the button, as trained hands carry it at a corner: down behind the wall, half way up as soon as the line of
 * sight is past the edge, all the way to aim or to fire, and down again before a wall, aimed or not. It never goes to the edge.
 */
void CarriedLowBesideAnEdge()
{
	double deepest = 0.0, passing = 0.0, fastest = 0.0, turning = 0.0, aimed = 0.0, fired = 0.0, nods = 0.0;
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870}) for (const double hz : {30.0, 144.0}) for (const int side : {1, -1}) for (const double change : {0.0, 1.0})
	{
		for (const double edge : {4.0, 10.0, 18.0, 26.0}) for (const double lean : {40.0, 120.0, 300.0})
		{
			Carrier c;
			c.Id = id;
			c.Change = change;
			c.Around = Wall(edge * side, side);
			const double dt = 1.0 / hz;
			const auto down = [&] { return -std::asin(Clamp(c.Gun.X.z, -1.0, 1.0)) * RadToDeg; };
			const auto eye = [&] { return LeanPose{c.Lean, {}}.Eye(); };
			const auto run = [&](double seconds, double to)
			{
				for (double t = 0.0; t < seconds; t += dt)
				{
					const Vec3 grip = c.Grip, from = eye();
					const double was = down();
					c.Lean = MoveTowards(c.Lean, to * side, lean * dt);
					c.Step(dt);
					passing = std::max(passing, c.Inside());
					fastest = std::max(fastest, (Length(c.Grip - grip) - Length(eye() - from)) / dt);
					turning = std::max(turning, std::fabs(down() - was) / dt);
				}
				deepest = std::max(deepest, c.Inside());
			};
			for (double t = 0.0; t < 1.5; t += dt) { c.Step(dt); }
			const bool pistol = id == WeaponId::Glock17;
			EXPECT(down() > (pistol ? 10.0 : 45.0) && c.Peek.Holding() == 0.0); // hidden, though the gun of one hand may have room beside the edge
			c.Aiming = true;
			run(1.0, 0.0);
			EXPECT(down() > (pistol ? 8.0 : 45.0)); // aiming changes nothing about that
			c.Aiming = false;
			// Out: half way up, and there it waits.
			run(1.6, 32.0);
			EXPECT(side * eye().y > edge + 3.0);
			EXPECT_NEAR(c.Handling.UpDeg(), -PeekTuning::ReadyDeg, 2.0);
			EXPECT(c.Peek.Holding() == 0.0);
			// A trembling hand does not make it nod.
			for (int i = 0; i < 100; ++i)
			{
				const double was = down();
				c.Lean += .3 * std::sin(i * .9);
				c.Step(dt);
				nods = std::max(nods, std::fabs(down() - was));
			}
			// Aim: all the way, under the eye.
			c.Aiming = true;
			double t = 0.0;
			for (; t < 2.0 && !(c.Handling.Level() > .99 && c.Ads >= 1.0); t += dt) { run(dt * .5, 32.0); }
			aimed = std::max(aimed, t - GetWeapon(id).AdsSeconds);
			run(.6, 32.0);
			EXPECT(std::fabs(down()) < 1.5 && std::fabs(c.Muzzle.y - eye().y) < 5.0);
			// Back behind the wall with the aim held: down again.
			run(1.5, 0.0);
			EXPECT(down() > (pistol ? 8.0 : 45.0));
			c.Aiming = false;
			// Firing without aiming brings it up as well, and afterwards it waits again.
			run(1.5, 32.0);
			c.Trigger = true;
			for (t = 0.0; t < 2.0 && c.Handling.Raised(); t += dt) { run(dt * .5, 32.0); }
			fired = std::max(fired, t);
			c.Trigger = false;
			run(2.0, 32.0);
			EXPECT_NEAR(c.Handling.UpDeg(), -PeekTuning::ReadyDeg, 2.0);
			run(1.5, 0.0);
			EXPECT(down() > (pistol ? 10.0 : 45.0));
		}
	}
	std::printf("  carried low beside an edge: %.1f cm into the wall at rest, %.1f on the way, gun %.0f cm/s and %.0f deg/s, up %.2f s after the aim button beyond the usual, first shot after %.2f s, nods %.1f deg\n", deepest, passing, fastest, turning, aimed, fired, nods);
	EXPECT(deepest <= 0.0 && passing <= 0.0);
	EXPECT(fastest < 600.0);
	EXPECT(aimed < .25 && fired < .25);
	// In the open nothing lowers it, and walking through a door neither.
	Carrier open;
	for (int i = 0; i < 100; ++i) { open.Lean = 20.0; open.Step(.01); }
	EXPECT(std::fabs(open.Handling.UpDeg()) < .1);
	Carrier door;
	door.Around = Wall(-20.0, 1);
	door.Velocity.x = 330.0;
	for (int i = 0; i < 100; ++i) { door.Step(.01); }
	EXPECT(std::fabs(door.Handling.UpDeg()) < .1);
}

/** With the aim held on the way out the sights are up as the view opens, and never in the wall for that. */
void ComesUpInTimeAtTheEdge()
{
	double longest = 0.0, deepest = 0.0;
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870}) for (const double hz : {60.0, 144.0}) for (const int side : {1, -1})
	{
		for (const bool walks : {false, true}) for (const double speed : walks ? std::vector<double>{100.0, 330.0} : std::vector<double>{60.0, 240.0})
		{
			Carrier c;
			c.Plays = c.Aiming = true;
			c.Id = id;
			double edge = (walks ? 40.0 : 6.0) * side;
			c.Around = Wall(edge, side);
			const double dt = 1.0 / hz;
			for (double t = 0.0; t < 1.5; t += dt) { c.Step(dt); }
			EXPECT(!c.Ready.Free() && c.Handling.UpDeg() < -30.0);
			double clear = -1.0, up = -1.0;
			for (double t = 0.0; t < 2.5 && up < 0.0; t += dt)
			{
				if (walks)
				{
					c.Velocity.y = edge * side > -30.0 ? speed * side : 0.0;
					edge -= c.Velocity.y * dt;
					c.Around = Wall(edge, side);
				}
				else
				{
					c.Roll = MoveTowards(c.Roll, 26.0 * side, speed * dt);
				}
				c.Step(dt);
				deepest = std::max(deepest, c.Inside());
				clear = clear < 0.0 && side * (LeanPose{c.Lean, c.Posture()}.Eye().y - edge) > 0.0 ? t : clear;
				up = clear >= 0.0 && std::fabs(c.Handling.UpDeg()) < 2.0 && c.Ads * c.Handling.Level() > .98 ? t : up;
			}
			EXPECT(up >= 0.0);
			longest = std::max(longest, up - clear);
			// The crosshair says the same as the gun does.
			EXPECT(c.Ready.Free());
		}
	}
	std::printf("  aim held on the way out: sights up at most %.2f s after the view is past the edge, %.1f cm into the wall\n", longest, deepest);
	EXPECT(longest < .19);
	EXPECT(deepest <= 0.0);
}

/** Past the edge of the closest wall the gun is up, whatever is behind that: the block's own side running away, or a wall farther off. */
void OnlyTheClosestWallCounts()
{
	// A block that is seen turned by so many degrees, its near corner at the given place.
	const auto turned = [](double yawDeg, double cornerY, int side, double deep)
	{
		return [=](const Vec3& from, const Vec3& dir, double length)
		{
			const double c = std::cos(yawDeg * DegToRad), s = std::sin(yawDeg * DegToRad) * side;
			const auto into = [&](const Vec3& v) { return Vec3{v.x * c - v.y * s, v.x * s + v.y * c, v.z}; };
			const Vec3 at = into(from - Vec3{45.0, cornerY * side, 0.0});
			const World box = side > 0 ? World{{{{0, -400, 0}, {deep, 0, 300}}}} : World{{{{0, 0, 0}, {deep, 400, 300}}}};
			return box(at, into(dir), length);
		};
	};
	for (const int side : {1, -1}) for (const double yaw : {0.0, -8.0, -20.0, -33.0, -42.0, 8.0, 20.0, 33.0, 42.0}) for (const double corner : {3.0, 11.0, 18.5})
	{
		CornerPeek peek;
		PeekInput in;
		in.Aiming = true;
		peek.Update(in, .01, turned(yaw, corner, side, 100.0));
		EXPECT(peek.Closest().Side == side);
		EXPECT_NEAR(peek.Closest().Y, corner * side, .4);
		EXPECT_NEAR(peek.Closest().Depth, 45.0 - LeanPose{}.Eye().x, 1.5);
	}
	double deepest = 0.0, longest = 0.0;
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870}) for (const int side : {1, -1}) for (const double hz : {60.0, 144.0}) for (const double speed : {60.0, 200.0})
	{
		for (const int kind : {0, 1, 2, 3, 4, 5, 6, 7, 8})
		{
			Carrier c;
			c.Plays = c.Aiming = true;
			c.Id = id;
			const double edge = 8.0, dt = 1.0 / hz;
			c.Around = Wall(edge * side, side);
			if (kind < 3)
			{
				c.Around.Blocks.push_back({{45.0 + 25.0 + 12.0 * kind, -500, 0}, {200, 500, 300}}); // a wall farther off, all the way across
			}
			else
			{
				c.Around.Turned = {(kind == 3 ? -10.0 : kind == 4 ? -20.0 : kind == 5 ? -30.0 : kind == 6 ? 20.0 : -42.0) * side, {45.0, edge * side, 0.0}};
				c.Around.Blocks[0].High.x = kind == 7 ? 65.0 : kind == 8 ? 85.0 : 145.0; // as thin as the walls of the playground, too
			}
			for (double t = 0.0; t < 1.5; t += dt) { c.Step(dt); }
			EXPECT(!c.Ready.Free() && c.Handling.UpDeg() < -8.0);
			double clear = -1.0, up = -1.0;
			for (double t = 0.0; t < 2.0; t += dt)
			{
				c.Roll = MoveTowards(c.Roll, 26.0 * side, speed * dt);
				c.Step(dt);
				deepest = std::max(deepest, c.Inside());
				const double past = side * LeanPose{c.Lean, c.Posture()}.Eye().y - edge;
				clear = clear < 0.0 && past > 0.0 ? t : clear;
				up = up < 0.0 && clear >= 0.0 && std::fabs(c.Handling.UpDeg()) < 2.0 && c.Ads * c.Handling.Level() > .98 ? t : up;
				EXPECT(past < 2.0 || c.Ready.Free());
				EXPECT(up < 0.0 || std::fabs(c.Handling.UpDeg()) < 3.0);
			}
			EXPECT(up >= 0.0);
			longest = std::max(longest, up - clear);
			for (double t = 0.0; t < 1.5; t += dt)
			{
				c.Roll = MoveTowards(c.Roll, 0.0, speed * dt);
				c.Step(dt);
				deepest = std::max(deepest, c.Inside());
			}
			EXPECT(!c.Ready.Free() && c.Handling.UpDeg() < -8.0);
		}
	}
	std::printf("  past the closest wall with another or its own side behind: sights up at most %.2f s after the edge, %.1f cm into anything\n", longest, deepest);
	EXPECT(longest < .25);
	EXPECT(deepest <= 0.0);
}

/** How far the front sight is beside the middle of the picture to the left or right, degrees. */
double SightsAstray(const Carrier& c)
{
	const ShapeFrame look = TurnedFrame({}, {c.View, 0, c.Lean});
	const Vec3 to = c.Muzzle + c.Gun.Z * GetWeapon(c.Id).SightHeightCm - LeanPose{c.Lean, c.Posture()}.Eye();
	return std::fabs(std::atan2(Dot(to, look.Y), Dot(to, look.X))) * RadToDeg;
}

/** Right of the near edge of a block the gun is ready, and a held aim stays up, however far one turns towards the block's side. Left of the edge it is down. */
void TheAimHoldsBesideABlock()
{
	double deepest = 0.0, longest = 0.0, astray = 0.0;
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870}) for (const int side : {1, -1})
	{
		for (const double ahead : {25.0, 35.0, 45.0, 60.0}) for (const double aside : {15.0, 25.0, 40.0}) for (const double deep : {20.0, 40.0, 100.0}) for (const double right : {6.0, 11.0, 16.0})
		{
			// The crosshair is so many degrees past the near edge, on the side of the block or beyond it.
			const double edge = std::atan2(aside, ahead) * RadToDeg, dt = 1.0 / 120.0;
			if (edge < right)
			{
				continue;
			}
			Carrier c;
			c.Id = id;
			c.Plays = true;
			c.Roll = c.Lean = 8.0 * side;
			const Vec3 eye = LeanPose{8.0 * side, {}}.Eye();
			const double near = eye.y - side * aside, far = near - side * 75.0;
			c.Around.Blocks.push_back({{eye.x + ahead, std::min(near, far), 0}, {eye.x + ahead + deep, std::max(near, far), 230}});
			const auto look = [&](double past) { c.Around.Turned = {-side * (edge - past), {eye.x, eye.y, 0}}; };
			const auto ready = [&] { return std::fabs(c.Handling.UpDeg()) < 4.0 && c.Ads * c.Handling.Level() > .93; };
			look(right);
			for (double t = 0.0; t < 1.0; t += dt) { c.Step(dt); }
			c.Aiming = true;
			double up = -1.0;
			for (double t = 0.0; t < 1.5; t += dt)
			{
				c.Step(dt);
				up = up < 0.0 && ready() ? t : up;
				EXPECT(up < 0.0 || ready());
			}
			EXPECT(up >= 0.0);
			longest = std::max(longest, up);
			for (double t = 0.0; t < 3.0; t += dt)
			{
				look(Lerp(5.0, edge, .5 + .5 * std::sin(t * 3.0 + std::asin(Clamp(2.0 * (right - 5.0) / (edge - 5.0) - 1.0, -1.0, 1.0)))));
				c.Step(dt);
				EXPECT(ready() && c.Ready.Free());
				deepest = std::max(deepest, c.Inside());
				astray = t > .5 ? std::max(astray, SightsAstray(c)) : astray;
			}
			if (ahead / std::cos((edge + 15.0) * DegToRad) < 50.0) // or the front is that far off along the view
			{
				for (double past = edge + c.Around.Turned.Deg * side; past > -15.0; past -= 90.0 * dt) { look(past); c.Step(dt); }
				for (double t = 0.0; t < .5; t += dt) { c.Step(dt); }
				EXPECT(!c.Ready.Free());
			}
		}
	}
	std::printf("  aiming past the near edge of a block: up after %.2f s at most, stays up while turning, %.1f cm into it, sights at most %.2f degrees beside the crosshair\n", longest, deepest, astray);
	EXPECT(longest < .45 && deepest <= 0.0);
	EXPECT(astray < .05);
}

/** The gun turns up and down at the edge itself, from any place, angle, lean and view: right of it a held aim never leaves level, left of it the gun is down. */
void TurnsAtTheEdgeItself()
{
	double deepest = 0.0, off = 0.0, astray = 0.0;
	int drops = 0, stays = 0, cases = 0;
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870}) for (const int side : {1, -1})
	{
		for (const double ahead : {20.0, 30.0, 45.0, 60.0, 80.0}) for (const double turn : {0.0, 10.0, 25.0, 40.0, 55.0, -20.0}) for (const double lean : {0.0, 8.0, 20.0, 32.0}) for (const double view : {0.0, 25.0, -25.0})
		{
			Carrier c;
			c.Id = id;
			c.Plays = true;
			c.Roll = lean * side;
			c.View = view;
			const double dt = 1.0 / 120.0;
			// Beside the block, turned towards its side: the eye goes slowly to and fro across the line on which the crosshair meets the edge.
			double turned = 0.0;
			const auto stand = [&](double past)
			{
				const double angle = turned;
				const Vec3 eye = LeanPose{c.Lean, c.Posture()}.Eye();
				c.Around.Turned = {-side * angle, {eye.x, eye.y, 0}};
				// Past is square to the view, and the edge is ahead in the frame of the block.
				const double aside = (past + ahead * std::tan(angle * DegToRad) * std::cos(angle * DegToRad)) / std::cos(angle * DegToRad);
				const double near = eye.y - side * aside, far = near - side * 75.0;
				c.Around.Blocks = {{{eye.x + ahead, std::min(near, far), 0}, {eye.x + ahead + 40.0, std::max(near, far), 330}}};
			};
			const double along = ahead / std::cos(turn * DegToRad) / std::cos(view * DegToRad);
			// From behind it, out, and then turned.
			for (double t = 0.0; t < 1.0; t += dt) { stand(-8.0); c.Step(dt); }
			c.Aiming = true;
			for (double t = 0.0; t < 1.0; t += dt) { stand(Lerp(-8.0, 8.0, t)); c.Step(dt); }
			for (double t = 0.0; t < 1.0; t += dt) { turned = turn * std::min(t * 2.0, 1.0); stand(8.0); c.Step(dt); }
			const auto past = [&] { return c.Peek.Closest().Side * (LeanPose{c.Lean, c.Posture()}.Eye().y - c.Peek.Closest().Y); };
			++cases;
			bool dropped = false, held = false;
			for (double t = 0.0; t < 8.0; t += dt)
			{
				const double at = 4.1 + 3.9 * std::cos(t * 2.0 * Pi / 4.0); // up to .2 cm beside the edge and back
				stand(at);
				c.Step(dt);
				dropped |= !c.Ready.Free() || std::fabs(c.Handling.UpDeg()) > 1.0 || c.Ads * c.Handling.Level() < .98;
				off = along < 60.0 && c.Peek.Closest().Side == side ? std::max(off, std::fabs(past() - at)) : off;
				deepest = std::max(deepest, c.Inside());
				astray = std::max(astray, SightsAstray(c));
			}
			if (along < 48.0)
			{
				for (double t = 0.0; t < .6; t += dt) { stand(-.7); c.Step(dt); held |= t > .05 && c.Ready.Free(); }
				held |= std::fabs(c.Handling.UpDeg()) < 8.0;
				for (double t = 0.0; t < .6; t += dt) { stand(.3); c.Step(dt); }
				dropped |= !c.Ready.Free() || std::fabs(c.Handling.UpDeg()) > 1.0;
			}
			if (dropped || held)
			{
				std::printf("  gun %d side %d, %.0f cm off, turned %.0f, lean %.0f, view %.0f: %s%s\n", static_cast<int>(id), side, ahead, turn, lean, view, dropped ? "drops " : "", held ? "stays up" : "");
			}
			drops += dropped;
			stays += held;
		}
	}
	std::printf("  at the edge itself: %d cases, %d drop right of it, %d stay up left of it, edge found to %.2f cm, %.1f cm into the block, sights at most %.2f degrees beside the crosshair\n", cases, drops, stays, off, deepest, astray);
	EXPECT(drops == 0 && stays == 0);
	EXPECT(off < .2 && deepest <= 0.0);
	EXPECT(astray < .05); // it was 20 close beside a post
}

/** Whoever comes to a block from its open side finds the same: ready on the side of it, down on the front. Walking along it, and turning on the spot. */
void ReadyFromTheOpenSide()
{
	int cases = 0;
	double wrong = 0.0;
	for (const int side : {1, -1}) for (const bool opens : {true, false}) for (const double deep : {20.0, 40.0, 100.0}) for (const double lean : {-15.0, 0.0, 15.0}) for (const double ahead : {25.0, 40.0}) for (const double turn : {5.0, 20.0, 35.0})
	{
		for (const bool walks : {true, false})
		{
			if (!walks && !opens && turn > 30.0) { continue; } // that begins with a look along the front, so steep that either may be it
			Carrier c;
			c.Plays = c.Aiming = true;
			c.Roll = c.Lean = lean * side;
			const Vec3 eye = LeanPose{c.Lean, {}}.Eye();
			const double slope = std::tan(turn * DegToRad), dt = 1.0 / 120.0;
			const auto stand = [&](double aside, double turned)
			{
				const double near = eye.y - side * aside, far = near - side * 90.0;
				c.Around.Turned = {-side * turned, {eye.x, eye.y, 0}};
				c.Around.Blocks = {{{eye.x + ahead, std::min(near, far), 0}, {eye.x + ahead + deep, std::max(near, far), 330}}};
			};
			// From 0, beyond the block, to 1, 20 cm or degrees into its front.
			const double beyond = walks ? (ahead + deep) * slope + 15.0 : std::atan2(ahead * slope, ahead + deep) * RadToDeg - 20.0, into = walks ? ahead * slope - 20.0 : turn + 20.0;
			const double steps = std::fabs(into - beyond) * 2.0;
			for (double step = -100.0; step <= steps; step += 1.0)
			{
				const double at = Clamp(step / steps, 0.0, 1.0), now = Lerp(beyond, into, opens ? at : 1.0 - at);
				stand(walks ? now : ahead * slope, walks ? turn : now);
				c.Step(dt);
				const double angle = (walks ? turn : now) * DegToRad, aside = walks ? now : ahead * slope, past = (aside * std::cos(angle) - ahead * std::sin(angle));
				const double front = ahead / std::cos(angle), face = aside / std::max(std::sin(angle), 1e-6);
				if (step > 30.0 && std::fabs(past) > 1.0 && (past > 0.0 ? face < ahead + deep : front < 55.0))
				{
					++cases;
					wrong += c.Ready.Free() != (past > 0.0);
				}
			}
		}
	}
	std::printf("  to a block from either side: %d frames, in %.1f %% the gun is not as on the way from the other\n", cases, 100.0 * wrong / cases);
	EXPECT(cases > 1000 && wrong / cases < .01);
}

/** The button let go, and then back behind the wall at a walk: the edge overtakes the gun, which is not drawn in it. */
void WalksBackFromTheCorner()
{
	double deepest = 0.0;
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870}) for (const double hz : {30.0, 144.0}) for (const int side : {1, -1})
	{
		for (double edge = -20.0; edge <= 31.0; edge += 3.0) for (const double speed : {60.0, 120.0, 200.0}) for (const bool held : {false, true})
		{
			Carrier c;
			c.Id = id;
			c.Plays = true;
			c.Around = Wall(edge * side, side);
			for (double t = 0.0; t < 2.8; t += 1.0 / hz)
			{
				const bool walks = t > 1.8 && t < 2.4;
				c.Button = t > .6 && (held || t < 1.8);
				c.Velocity = {0.0, walks ? -side * speed : 0.0, 0.0};
				for (Block& b : c.Around.Blocks)
				{
					b.Low.y -= c.Velocity.y / hz;
					b.High.y -= c.Velocity.y / hz;
				}
				c.Step(1.0 / hz);
				deepest = std::max(deepest, c.Inside());
			}
		}
	}
	std::printf("  walking back from a corner: %.1f cm into the wall\n", deepest);
	EXPECT(deepest < 1.0);
}

/** With a wall close beside the body, before it or at an edge: no sleeve that the player sees is in it. */
void ArmsStayOutOfTheWall()
{
	double deepest = 0.0, asHeld = 0.0;
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870}) for (const bool aiming : {false, true}) for (const bool left : {false, true})
	{
		const World places[] = {{{{{-300, 36, 0}, {300, 60, 300}}}}, {{{{-300, -60, 0}, {300, -36, 300}}}}, {{{{20, 24, 0}, {300, 60, 300}}}}, {{{{20, -60, 0}, {300, -24, 300}}}}, Wall(6, 1), Wall(-6, -1), World{{}, 38.0}};
		for (const World& around : places) for (const double lean : {-22.0, 0.0, 22.0})
		{
			Carrier c;
			c.Id = id;
			c.Around = around;
			c.Aiming = aiming;
			c.Change = left ? 1.0 : 0.0;
			Gait gait;
			BodyPose pose;
			const double dt = 1.0 / 60.0;
			for (double t = 0.0; t < 1.6; t += dt)
			{
				c.Lean = MoveTowards(c.Lean, t > .6 ? lean : 0.0, 120.0 * dt);
				c.Step(dt);
				pose.Lean.AngleDeg = c.Lean;
				pose.Lean.Posture = c.Posture();
				pose.HandsAside = c.Aside;
				GaitInput in;
				in.Hold = 1.0;
				in.Aim = c.Ads;
				in.Side = left ? -1.0 : 1.0;
				gait.Update(pose, in, dt, [](double, double, double) { return GroundPoint{0.0, {0, 0, 1}}; });
				BodyPose held = pose;
				GunHold hold;
				const HandHold front = c.Handling.Pose().Left;
				hold.Id = id;
				hold.Firmness = 1.0;
				hold.Gun = c.Gun;
				hold.Left = &front;
				hold.Arms = &c.Handling.Pose().Arms;
				HoldEitherWay(held, hold, c.Change);
				c.Arms = ArmsOf(held.Bones);
				const ShapeFrame tilt = TurnedFrame({}, {0, 0, c.Lean});
				for (int i = 0; i < 2; ++i) for (int step = 0; step <= 8; ++step) for (const Vec3& flesh : {Vec3{0, 4, 0}, Vec3{0, -4, 0}, Vec3{0, 0, 4}, Vec3{0, 0, -4}})
				{
					const Vec3 p = held.Bones.Elbow[i] + (held.Bones.Wrist[i] - held.Bones.Elbow[i]) * (step / 8.0) + flesh, from = p - c.Eye;
					const double ahead = Dot(from, tilt.X);
					if (t < .5 || ahead < 2.0 || std::fabs(Dot(from, tilt.Y)) > ahead || std::fabs(Dot(from, tilt.Z)) > ahead * .5625) { continue; } // not in the picture
					deepest = std::max(deepest, c.Within(c.Near.Place(c.Eye, p)));
					asHeld = std::max(asHeld, c.Within(p));
				}
			}
		}
	}
	std::printf("  arms beside a wall: %.1f cm into it as drawn, %.1f as they are held\n", deepest, asHeld);
	EXPECT(deepest < 1.0);
}

/** From one side of a post to the other with the aim held: the gun goes down behind it, and is up again on the other side. */
void WhipsRoundAPost()
{
	double deepest = 0.0, longest = 0.0, calmest = 0.0;
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870}) for (const double hz : {60.0, 144.0}) for (const double width : {60.0, 75.0, 95.0}) for (const double speed : {60.0, 120.0, 200.0, 300.0, 400.0})
	{
		Carrier c;
		c.Plays = c.Aiming = true;
		c.Id = id;
		c.Around = World{{{{45, -width / 2, 0}, {85, width / 2, 230}}}};
		const double dt = 1.0 / hz;
		for (double t = 0.0; t < 1.2; t += dt) { c.Step(dt); }
		for (double t = 0.0; t < .8; t += dt) { c.Roll = MoveTowards(c.Roll, 32.0, speed * dt); c.Step(dt); }
		for (const int side : {-1, 1, -1})
		{
			double clear = -1.0, up = -1.0;
			for (double t = 0.0; t < 64.0 / speed + .5; t += dt)
			{
				c.Roll = MoveTowards(c.Roll, 32.0 * side, speed * dt);
				c.Step(dt);
				deepest = std::max(deepest, c.Inside());
				if (width > 80.0) { continue; } // hardly to be seen past
				clear = clear < 0.0 && side * LeanPose{c.Lean, c.Posture()}.Eye().y > width / 2 ? t : clear;
				up = up < 0.0 && clear >= 0.0 && std::fabs(c.Handling.UpDeg()) < 2.0 && c.Ads * c.Handling.Level() > .98 ? t : up;
			}
			EXPECT(width > 80.0 || up >= 0.0);
			longest = std::max(longest, up - clear);
			calmest = speed <= 200.0 ? std::max(calmest, up - clear) : calmest;
		}
	}
	std::printf("  whipped from side to side of a post: %.1f cm into it, sights up at most %.2f s after the view is past the other edge, %.2f up to 200 degrees a second\n", deepest, longest, calmest);
	EXPECT(deepest <= 0.0); // it was 20
	EXPECT(longest < .3 && calmest < .22);
}

/** A lowered gun is to be seen in the lower part of the picture, and the middle stays free of it. */
void LoweredGunIsSeen()
{
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870})
	{
		const WeaponModels::GunModel model = MakeGunModel(id);
		double least = 1.0, most = 0.0;
		for (const int side : {1, -1}) for (const double lean : {18.0, 22.0, 26.0})
		{
			Carrier c;
			c.Plays = true;
			c.Id = id;
			c.Around = Wall(22.0 * side, side);
			for (int i = 0; i < 480; ++i)
			{
				c.Roll = i > 120 ? MoveTowards(c.Roll, lean * side, .5) : 0.0;
				c.Step(1.0 / 144);
			}
			EXPECT_NEAR(c.Handling.UpDeg(), -PeekTuning::ReadyDeg, 1.0);
			const ShapeFrame tilt = TurnedFrame({}, {0, 0, c.Lean});
			const Vec3 eye = LeanPose{c.Lean, c.Posture()}.Eye();
			int all = 0, low = 0, middle = 0;
			for (int p = 0; p < GunPartCount; ++p)
			{
				const ShapeFrame part = c.Gun.Inside(c.Handling.Pose().Parts[p]);
				for (const ShapeVertex& v : model.Parts[p].Vertices)
				{
					const Vec3 to = part.Point(v.At) - eye;
					const double ahead = Dot(to, tilt.X), x = Dot(to, tilt.Y) / ahead, y = Dot(to, tilt.Z) / ahead; // 1 is the side of the picture, 9/16 its top
					++all;
					low += ahead > 5.0 && std::fabs(x) < 1.0 && y < -.1875 && y > -.5625 ? 1 : 0;
					middle += ahead > 5.0 && std::fabs(x) < .3 && std::fabs(y) < .16 ? 1 : 0;
				}
			}
			least = std::min(least, static_cast<double>(low) / all);
			most = std::max(most, static_cast<double>(middle) / all);
		}
		std::printf("  lowered past an edge, %-14s: at least %.0f %% of its corners in the lower third, at most %.1f %% in the middle\n", GetWeapon(id).Name, least * 100.0, most * 100.0);
		EXPECT(least > .015);
		EXPECT(most < (id == WeaponId::Glock17 ? .3 : .02)); // the pistol has no stock, and only its slide stands there
	}
}

/** On its way up and down nothing of the gun fills the picture: its stock used to, over two fifths of it for a moment. */
void TheStockStaysOutOfTheView()
{
	constexpr int Across = 64, Down = 36; // of it
	double most = 0.0, round = 0.0;
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::M870}) for (const int side : {1, -1})
	{
		const WeaponModels::GunModel model = MakeGunModel(id);
		Carrier c;
		c.Plays = true;
		c.Id = id;
		c.Around = Wall(12.0 * side, side);
		// Out, aim, back with the aim held, and out and back quickly.
		struct Act { double Until, Roll, Speed; bool Aims, Round = false; };
		double t = 0.0, worst = 0.0, turning = 0.0;
		for (const Act& act : {Act{1.0, 0, 80, false}, Act{1.8, 24, 80, false}, Act{2.6, 24, 80, true}, Act{3.4, 0, 80, true}, Act{4.0, 24, 250, true}, Act{4.6, 0, 250, true},
			Act{5.6, 0, 80, false, true}, Act{6.6, 0, 80, false}, Act{7.6, 0, 80, false, true}, Act{8.4, 24, 80, true, true}, Act{9.4, 24, 80, false, true}, Act{10.4, 0, 80, false}}) for (; t < act.Until; t += 1.0 / 120)
		{
			c.Aiming = act.Aims;
			c.Button = act.Round;
			c.Roll = MoveTowards(c.Roll, act.Roll * side, act.Speed / 120);
			c.Step(1.0 / 120);
			const ShapeFrame look = TurnedFrame({}, {0, 0, c.Lean});
			const Vec3 eye = LeanPose{c.Lean, c.Posture()}.Eye();
			bool covered[Down][Across] = {};
			for (int p = 0; p < GunPartCount; ++p)
			{
				const ShapeFrame part = c.Gun.Inside(c.Handling.Pose().Parts[p]);
				for (const ShapeSection& section : model.Parts[p].Sections) for (size_t i = 0; i + 2 < section.Indices.size(); i += 3)
				{
					double x[3], y[3], ahead = 0.0;
					for (size_t k = 0; k < 3; ++k)
					{
						const Vec3 to = part.Point(model.Parts[p].Vertices[static_cast<size_t>(section.Indices[i + k])].At) - eye;
						const double depth = Dot(to, look.X);
						ahead = depth < 1.5 ? 1e9 : ahead + depth / 3.0;
						x[k] = Across / 2 * (1.0 + Dot(to, look.Y) / depth);
						y[k] = Down / 2 - Across / 2 * Dot(to, look.Z) / depth;
					}
					const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
					if (ahead > 16.0 || std::fabs(area) < 1e-9) { continue; } // only what is that close
					for (int v = static_cast<int>(Clamp(std::min({y[0], y[1], y[2]}), 0.0, Down)); v < Down * 2 / 3 && v <= std::max({y[0], y[1], y[2]}); ++v)
						for (int u = static_cast<int>(Clamp(std::min({x[0], x[1], x[2]}), 0.0, Across)); u < Across && u <= std::max({x[0], x[1], x[2]}); ++u)
						{
							const double a = ((u + .5 - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (v + .5 - y[0])) / area, b = ((x[1] - x[0]) * (v + .5 - y[0]) - (u + .5 - x[0]) * (y[1] - y[0])) / area;
							covered[v][u] = covered[v][u] || (a >= 0.0 && b >= 0.0 && a + b <= 1.0);
						}
				}
			}
			int count = 0;
			for (const auto& row : covered) for (const bool one : row) { count += one; }
			(act.Round || t > 5.6 ? turning : worst) = std::max(act.Round || t > 5.6 ? turning : worst, 100.0 * count / (Across * Down));
		}
		most = std::max(most, worst);
		round = std::max(round, turning);
	}
	std::printf("  on its way up and down the gun covers at most %.1f %% of the picture close to the eye, above its lower third, round a corner and back %.1f\n", most, round);
	EXPECT(most < 5.0 && round < 5.0);
}

/** Leaning from an open edge towards the wall beside it: the gun is raised and levelled as a carried weight, and never in the wall. */
void LeansTowardsTheWall()
{
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870})
	{
		double fastest = 0.0, deepest = 0.0;
		for (const double hz : {30.0, 120.0}) for (const double lean : {40.0, 90.0, 160.0, 320.0}) for (const double edge : {-3.0, -6.0, -10.0})
		{
			Carrier c;
			c.Plays = c.Trigger = true; // or it would only come up half way again
			c.Id = id;
			c.Around = Wall(edge, 1);
			const double dt = 1.0 / hz;
			for (double t = 0.0; t < 1.5; t += dt) { c.Step(dt); }
			EXPECT(c.Inside() <= 0.0);
			const auto up = [&] { return std::asin(Clamp(c.Gun.X.z, -1.0, 1.0)) * RadToDeg; };
			for (double t = 0.0; t < 3.5; t += dt)
			{
				c.Roll = MoveTowards(c.Roll, t < 1.75 ? -30.0 : 0.0, lean * dt);
				const double was = up();
				c.Step(dt);
				fastest = std::max(fastest, std::fabs(up() - was) / dt);
				deepest = std::max(deepest, c.Inside());
			}
			EXPECT(std::fabs(up()) < 1.0); // level again
		}
		std::printf("  leaning towards the wall, %-14s: gun turns at most %.0f deg/s, %.1f cm into it\n", GetWeapon(id).Name, fastest, deepest);
		EXPECT(fastest < 1200.0); // who whips back with the finger on the trigger; without that at most 300
		EXPECT(deepest <= 0.0);
	}
}

/** Before a wall that is too close, square or at a slant, wherever one looks and however one leans: the raised muzzle stays out of it. */
void MuzzleStaysOut()
{
	double steady = 0.0, passing = 0.0;
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::Glock17, WeaponId::M870})
	{
		for (const double wall : {34.0, 45.0, 60.0}) for (const double slant : {0.0, 15.0, -15.0}) for (const double view : {-25.0, -10.0, 0.0, 10.0}) for (const double lean : {-30.0, 30.0})
		{
			Carrier c;
			c.Plays = true;
			c.Id = id;
			c.View = view;
			c.Around.Plane = wall;
			c.Around.SlantDeg = slant;
			for (int i = 0; i < 200; ++i)
			{
				c.Roll = MoveTowards(c.Roll, i > 80 ? lean : 0.0, 2.0);
				c.Step(1.0 / 60);
				passing = i > 80 ? std::max(passing, c.Inside()) : passing;
				steady = i == 80 || i == 199 ? std::max(steady, c.Inside()) : steady;
			}
		}
	}
	std::printf("  raised before a wall: %.1f cm into it at rest, %.1f while leaning\n", steady, passing);
	EXPECT(steady <= 0.0 && passing <= 0.0); // it was 25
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
		EXPECT(fastest < 430.0);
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
		EXPECT(peek.Side() == 0 && peek.Seen().Side == side && peek.GunSlide(0.0) == 0.0); // not without the button
		in.Round = true;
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

void LeavesWalkersAlone()
{
	const World door{{{{45, -500, 0}, {65, -45, 300}}, {{45, 45, 0}, {65, 500, 300}}}};
	CornerPeek peek;
	PeekInput in;
	Settle(peek, in, door);
	EXPECT(peek.Side() == 0);
	in.Round = true; // in the middle of a doorway, nothing to rest on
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
	in.Round = true;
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

/** On the edge in under 200 ms, off it in under 100. */
void TakesUpQuickly()
{
	for (const double y : {-6.0, -3.0, 0.0})
	{
		CornerPeek peek;
		PeekInput in;
		in.Round = true;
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
		stand.Corner = peek.Seen().Side;
		stand.Side = hand;
		for (int i = 0; i < 120; ++i)
		{
			gait.Update(Pose, stand, 1.0 / 60.0, [](double, double, double) { return GroundPoint{0.0, {0, 0, 1}}; });
		}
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
			// Four points, and a little for poses that changed since: people bend sideways from the waist now.
			// In that build the gun went to the edge by itself, before the eye. Now it does not, so there is less to see until the eye is out.
			const double share = Doorway(place.Edge, lean, place.Aside, 1).Share();
			EXPECT(share < seen + 0.055);
			if (EyeSide(lean, {}) > place.Edge) { EXPECT_NEAR(share, seen, 0.055); }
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
	PlaysOverLowCover();
	CarriedLowBesideAnEdge();
	ComesUpInTimeAtTheEdge();
	OnlyTheClosestWallCounts();
	TheAimHoldsBesideABlock();
	TurnsAtTheEdgeItself();
	ReadyFromTheOpenSide();
	WalksBackFromTheCorner();
	ArmsStayOutOfTheWall();
	WhipsRoundAPost();
	LoweredGunIsSeen();
	TheStockStaysOutOfTheView();
	LeansTowardsTheWall();
	MuzzleStaysOut();
	SeesTheWallComing();
	TurningKeepsTheGunLevel();
	GunGoesFirst();
	LeavesWalkersAlone();
	TouchesOnce();
	RestsOnSills();
	ComesUpBehindLowCover();
	TakesUpQuickly();
	TheGunTrails();
	PlainWallsAreNoCorners();
	KeysMoveABody();
	HandsCanBeHit();
	return Report();
}
