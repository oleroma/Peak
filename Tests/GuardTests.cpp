// How a guard stops, turns, stands about and looks round a corner: the order in which the parts of a body move, and feet that stay where they are.
#include "Check.h"
#include "Gait.h"
#include "RunCarry.h"
#include "Tactics.h"

using namespace PeakCore;

namespace
{
constexpr double Dt = 1.0 / 120.0;

double Off(double a, double b) { return std::fabs(std::remainder(a - b, 360.0)); }
double YawOf(const Vec3& x) { return std::atan2(x.y, x.x) * RadToDeg; }

/** The legs, the look and the gun of a guard as the game moves them. */
struct Guard
{
	Gait Body;
	GaitInput In;
	BodyPose Pose;
	RunCarry Carry;
	LegDrive Legs;
	HeadTurn Neck;
	Vec3 Way;                         // cm/s
	double LookDeg = 0.0, FaceDeg = 0.0, LeanDeg = 0.0;
	double TurnSpeed = 90.0, TurnPush = 260.0;
	GunWish Gun = GunWish::Rests;
	bool Alert = false;
	double Slid = 0.0;                // how far the ball of a planted foot moved
	int Steps[2] = {};
	Vec3 Stood[2];
	bool Down[2] = {};

	Guard()
	{
		In.Hold = In.Shouldered = 1.0;
		Legs.Guard = true;
	}
	double Speed() const { return std::hypot(In.Velocity.x, In.Velocity.y); }
	void Step()
	{
		double yaw = 0.0, pitch = 0.0;
		Neck.Step(std::remainder(LookDeg - In.YawDeg, 360.0), 0.0, TurnSpeed, TurnPush, Dt, yaw, pitch);
		In.YawDeg += yaw;
		In.Velocity = Legs.Update(In.Velocity, Way, 3.5, Dt);
		In.Position += In.Velocity * Dt;
		Carry.Update(CarriesAcross(Gun, Speed(), Body.Brakes(), Carry.Share() > .5), Body.Phase(), Speed(), Dt, Alert);
		In.Aim = MoveTowards(In.Aim, Gun == GunWish::Used ? 1.0 : 0.0, Dt / .3);
		In.Carry = Carry.Share();
		In.Alert = Alert ? 1.0 : 0.0;
		In.Faces = true;
		In.FaceDeg = FaceDeg;
		Pose.Lean.AngleDeg = MoveTowards(Pose.Lean.AngleDeg, LeanDeg, 140.0 * Dt);
		Pose.Lean.Posture.Crouch = DuckBehindGun(1.0, In.Carry, In.Aim, Pose.Lean.AngleDeg);
		Body.Update(Pose, In, Dt, [](double, double, double) { return GroundPoint{}; });
		for (int i = 0; i < 2; ++i)
		{
			const bool down = Body.FootPlanted(i);
			Slid = down && Down[i] ? std::max(Slid, Length(Body.BallAt(i) - Stood[i])) : Slid;
			Stood[i] = down && !Down[i] ? Body.BallAt(i) : Stood[i];
			Steps[i] += Body.Footfall(i) > 0.0 ? 1 : 0;
			Down[i] = down;
		}
	}
	void Wait(double seconds)
	{
		for (int i = 0; i < seconds / Dt; ++i) { Step(); }
	}
	Vec3 Hips() const { return Pose.Bones.Pelvis.Point({0, 0, 92}); }
	double Bow() const { return std::asin(Pose.Bones.Chest.Z.x) * RadToDeg; }
	/** How far the hips are towards the right foot, from the middle between the feet. */
	double Weight() const
	{
		const Vec3 left = Pose.Bones.Leg[0][2], right = Pose.Bones.Leg[1][2], apart{right.x - left.x, right.y - left.y, 0};
		return Dot(Hips() - (left + right) * .5, Normalized(apart));
	}
};

/** Out of a run: two or three steps against the speed, the trunk stays forward, the hips go down, and only who stands takes the gun up. */
void TestStop()
{
	int fewest = 99, most = 0;
	double slid = 0.0, back = 90.0, lowest = 1e9, highest = 0.0, apart = 0.0, first = 1e9, up = 0.0, stands = 0.0;
	for (int phase = 0; phase < 12; ++phase)
	{
		Guard g;
		g.Alert = true;
		g.Way = {GuardLegs::Run * .8, 0, 0};
		g.Wait(2.0 + phase * .05);
		g.Way = {};
		g.Gun = GunWish::Ready;
		g.Steps[0] = g.Steps[1] = 0;
		double still = 0.0, raised = 0.0, low = 1e9;
		int braking = 0;
		for (double t = 0.0; t < 2.6; t += Dt)
		{
			g.Step();
			if (g.Speed() > 12.0)
			{
				still = t;
				braking = g.Steps[0] + g.Steps[1];
				back = std::min(back, g.Bow());
				first = std::min(first, g.Carry.Share());
				apart = Length(g.Pose.Bones.Leg[0][2] - g.Pose.Bones.Leg[1][2]);
			}
			raised = g.Carry.AtShoulder() ? raised : t;
			low = std::min(low, g.Hips().z);
		}
		fewest = std::min(fewest, braking);
		most = std::max(most, braking);
		slid = std::max(slid, g.Slid);
		lowest = std::min(lowest, low);
		highest = std::max(highest, low);
		up = std::max(up, raised - still);
		stands = std::max(stands, still);
		EXPECT(raised > still);          // the gun is not up before he stands
		EXPECT(g.Hips().z > low + 7.0);  // and he gets up again
		EXPECT(apart < 62.0);            // both feet under him when he comes to a halt
	}
	std::printf("  stop: stands after %.2f s with %d to %d steps, feet slide %.2f cm, bows %.0f deg at least, hips down to %.0f to %.0f cm, the gun is up %.2f s later\n", stands, fewest, most, slid, back, lowest, highest, up);
	EXPECT(fewest >= 2 && most <= 4);
	EXPECT(slid < 1.0);
	EXPECT(back > 2.0);                  // never thrown back
	EXPECT(highest < 84.0);
	EXPECT(first > .9);
	EXPECT(up < .7);
}

/** A quarter turn: the head, the shoulders with the gun, the hips, and the foot on that side before the other one. */
void TestTurn()
{
	for (const bool alert : {false, true})
	{
		for (const double way : {90.0, -90.0})
		{
			Guard g;
			g.Alert = alert;
			g.Wait(2.0);
			g.Gun = alert ? GunWish::Used : GunWish::Rests;
			g.LookDeg = g.FaceDeg = way;
			g.TurnSpeed = alert ? 240.0 : 90.0;
			g.TurnPush = alert ? 1500.0 : 260.0;
			g.Slid = 0.0;
			const double start[] = {YawOf(g.Pose.Bones.Head.X), YawOf(g.Pose.Bones.Chest.X), YawOf(g.Pose.Bones.Pelvis.X)};
			double half[3] = {}, lifts[2] = {9, 9}, done = 0.0, shifted = 0.0;
			for (double t = Dt; t < 3.0; t += Dt)
			{
				g.Step();
				const Vec3 parts[] = {g.Pose.Bones.Head.X, g.Pose.Bones.Chest.X, g.Pose.Bones.Pelvis.X};
				for (int i = 0; i < 3; ++i)
				{
					half[i] = half[i] <= 0.0 && Off(g.In.YawDeg + YawOf(parts[i]), start[i]) > 40.0 ? t : half[i];
				}
				for (int i = 0; i < 2; ++i)
				{
					if (lifts[i] > 8.0 && !g.Body.FootPlanted(i))
					{
						lifts[i] = t;
						shifted = lifts[1 - i] > 8.0 ? g.Weight() * (i == 0 ? 1.0 : -1.0) : shifted; // onto the foot that stays
					}
				}
				done = g.Body.FootPlanted(0) && g.Body.FootPlanted(1) ? done : t;
			}
			std::printf("  %s turn of %.0f deg: half round are the head after %.2f s, the chest %.2f, the hips %.2f; the left foot lifts after %.2f, the right one %.2f, both stand after %.2f; the weight is %.1f cm towards the one that stays, feet slide %.2f cm\n",
				alert ? "quick" : "calm", way, half[0], half[1], half[2], lifts[0], lifts[1], done, shifted, g.Slid);
			EXPECT(half[0] > 0.0 && half[0] < half[1] && half[1] < half[2]);
			const int inner = way > 0.0 ? 1 : 0;
			EXPECT(lifts[inner] < lifts[1 - inner]);
			EXPECT(lifts[inner] > half[0] - .1); // the eyes have been there before a foot moves
			EXPECT(done < (alert ? 1.3 : 1.9));
			EXPECT(shifted > 1.5);
			EXPECT(g.Slid < 1.0);
			for (const BoneFrame* part : {&g.Pose.Bones.Head, &g.Pose.Bones.Chest, &g.Pose.Bones.Pelvis})
			{
				EXPECT(Off(g.In.YawDeg + YawOf(part->X), way) < (alert ? 48.0 : 25.0)); // behind a gun the hips are half aside
			}
		}
	}
}

/** Nobody stands like a statue: the weight goes from one leg to the other. And nobody turns his whole body to every sound. */
void TestStands()
{
	Guard g;
	g.Wait(1.0);
	double least = 1e9, most = -1e9, bent = 0.0, before = 1e9;
	bool stood[2] = {true, true};
	for (int i = 0; i < 30.0 / Dt; ++i)
	{
		g.Step();
		least = std::min(least, g.Weight());
		most = std::max(most, g.Weight());
		for (int side = 0; side < 2; ++side)
		{
			const auto& leg = g.Pose.Bones.Leg[side];
			bent = g.Body.FootPlanted(side) ? std::max(bent, std::acos(Clamp(Dot(Normalized(leg[1] - leg[0]), Normalized(leg[2] - leg[1])), -1.0, 1.0)) * RadToDeg) : bent;
			before = stood[side] && !g.Body.FootPlanted(side) ? std::min(before, g.Weight() * (side == 0 ? 1.0 : -1.0)) : before;
			stood[side] = g.Body.FootPlanted(side);
		}
	}
	std::printf("  stands for 30 s: the hips move over %.1f cm, knees bend %.0f deg, %d small steps, before each the weight is %.1f cm off the foot, feet slide %.2f cm\n", most - least, bent, g.Steps[0] + g.Steps[1], before, g.Slid);
	EXPECT(most - least > 6.0 && most - least < 24.0);
	// Seen from the side his back is a curve and no board: hollow above the belt, the shoulders behind the ears, those above the hips.
	const BodyBones& b = g.Pose.Bones;
	const auto bow = [](const BoneFrame& f) { return std::atan2(f.Z.x, f.Z.z) * RadToDeg; };
	const double hollow = bow(b.Pelvis) - bow(b.Chest), behind = b.Head.Point({-1, 0, 163}).x - b.Chest.Point({-1.5, 0, 150}).x;
	std::printf("  his back bends by %.0f deg at the waist, the ears are %.1f cm ahead of the collar\n", hollow, behind);
	EXPECT(hollow > 10.0 && hollow < 24.0);
	EXPECT(behind > 3.0 && behind < 10.0);
	EXPECT(bent < 27.0);
	EXPECT(g.Steps[0] + g.Steps[1] <= 8);
	EXPECT(before > 1.0);
	EXPECT(g.Slid < 1.0);

	// A look to the side is one of the head, and the shoulders help when it is far.
	for (const double look : {35.0, -62.0})
	{
		Guard looks;
		looks.Wait(1.5);
		const double chest = YawOf(looks.Pose.Bones.Chest.X);
		const int steps = looks.Steps[0] + looks.Steps[1];
		looks.LookDeg = look;
		double turned = 0.0;
		for (int i = 0; i < 1.5 / Dt; ++i)
		{
			looks.Step();
			turned = std::max(turned, Off(looks.In.YawDeg + YawOf(looks.Pose.Bones.Chest.X), chest));
		}
		std::printf("  looks %.0f deg aside: the head turns %.0f, the shoulders %.0f\n", look, looks.In.YawDeg + YawOf(looks.Pose.Bones.Head.X), turned);
		EXPECT(Off(looks.In.YawDeg + YawOf(looks.Pose.Bones.Head.X), look) < 8.0);
		EXPECT(turned < (look > 0.0 ? 14.0 : 36.0));
		EXPECT(looks.Steps[0] + looks.Steps[1] == steps);
	}
}

/** Round a corner come the head and the gun. The feet stay, and so do most of the hips. */
void TestPeek()
{
	for (const double side : {1.0, -1.0})
	{
		Guard g;
		g.Alert = true;
		g.In.Side = side;
		g.In.Corner = side;
		g.Wait(2.0);
		const Vec3 feet[] = {g.Body.FootAt(0), g.Body.FootAt(1)};
		const Vec3 hips = g.Hips(), head = g.Pose.Bones.Head.Point({0, 0, 165});
		double strayed = 0.0, hipsOut = 0.0, headOut = 0.0;
		for (int look = 0; look < 3; ++look)
		{
			g.Gun = GunWish::Used;
			g.Wait(.15);
			g.LeanDeg = 28.0 * side;
			for (int i = 0; i < 1.2 / Dt; ++i)
			{
				g.Step();
				strayed = std::max({strayed, Length(g.Body.FootAt(0) - feet[0]), Length(g.Body.FootAt(1) - feet[1])});
				hipsOut = std::max(hipsOut, (g.Hips().y - hips.y) * side);
				headOut = std::max(headOut, (g.Pose.Bones.Head.Point({0, 0, 165}).y - head.y) * side);
			}
			g.LeanDeg = 0.0;
			g.Wait(.4);
			g.Gun = GunWish::Rests;
			g.Wait(1.0);
		}
		std::printf("  looks out to the %s: the head goes %.0f cm, the hips %.0f, the feet %.1f\n", side > 0.0 ? "right" : "left", headOut, hipsOut, strayed);
		EXPECT(strayed < .5);
		EXPECT(headOut > 38.0);
		EXPECT(hipsOut < headOut * .45);
	}
}

/** From room to room: upright on nearly straight legs, with the heel up behind and the gun down. */
void TestPatrol()
{
	for (const double pace : {.4, .5})
	{
		Guard g;
		g.Way = {GuardLegs::Walk * pace, 0, 0};
		g.Wait(2.0);
		g.Steps[0] = g.Steps[1] = 0;
		g.Slid = 0.0;
		const double from = g.In.Position.x;
		double low = 1e9, bow = 0.0, heel = 0.0;
		for (int i = 0; i < 8.0 / Dt; ++i)
		{
			g.Step();
			low = std::min(low, g.Hips().z);
			bow = std::max(bow, std::fabs(g.Bow()));
			heel = std::max(heel, g.Body.FootPlanted(0) ? g.Pose.Bones.Leg[0][2].z : 0.0);
		}
		const double step = (g.In.Position.x - from) / (g.Steps[0] + g.Steps[1]);
		std::printf("  walks at %.0f cm/s: %.0f cm a step, hips never under %.0f cm, bows %.0f deg at most, the heel comes %.0f cm up, feet slide %.2f cm\n", g.Speed(), step, low, bow, heel, g.Slid);
		EXPECT(step > 58.0 && step < 84.0);
		EXPECT(low > 86.0);
		EXPECT(bow < 11.0);
		EXPECT(heel > 14.0);
		EXPECT(g.Slid < 1.0);
		EXPECT(g.Carry.Share() > .95);
	}
}
}

int main()
{
	TestStop();
	TestTurn();
	TestStands();
	TestPeek();
	TestPatrol();
	return Report();
}
