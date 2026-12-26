// How an invader moves: ten times a second it looks through all takes (Takes.h) for the moment that goes on best from how his
// body is now to where he is about to be, and plays on from there. This is known as motion matching. The change from one take to
// another dies away in the joints, feet that stand stay where they are, and aiming and leaning come on top of it.
//
// For one person and frame: Gait::Update, then Update here, which puts its own joints in place of those of the gait.
#pragma once

#include "Anatomy.h"
#include "Gait.h"
#include "Motion.h"
#include "Shapes.h"
#include "Takes.h"

namespace PeakCore
{
struct MoverInput
{
	Vec3 Position;           // of the body frame in the world, on the floor
	double YawDeg = 0.0, PitchDeg = 0.0; // where he looks
	double FaceDeg = 0.0;    // where he is turning to
	Vec3 Velocity, Wants;    // in the world, cm/s: now, and what he is about to do
	double Aim = 0.0;        // 1 with the eye at the sights
	double Carry = 0.0;      // 1 with the gun down in front of him
	double Side = 1.0;       // the hand that has the gun, -1 the left one
	bool Alert = false;
	bool Low = false;        // crouched
	int Limps = 0;           // with a shot leg, -1 the left one
	double Stock = 0.0;      // how much of a gun with a stock he has at the shoulder when he aims, 0 for a pistol
	double Behind = 7.5, Below = 19.0; // how far behind and below his eye the stock ends then, see ButtBehindEye
	double Down = 0.0;       // 1 sitting on the ground, which is Gait's
};

class Mover
{
public:
	explicit Mover(const Takes* takes = nullptr) : All(takes) {}
	void Use(const Takes* takes)
	{
		All = takes;
		Reset();
	}
	bool Works() const { return All && !All->Empty(); }
	/** So far down to the ground nothing of his movement is left. */
	static constexpr double GoneAt = .7;
	void Reset() { Started = false; }

	/** Ground(x, y, z) gives the GroundPoint near that height. */
	template <typename Ground>
	void Update(BodyPose& pose, const MoverInput& in, double dt, const Ground& ground)
	{
		dt = Clamp(dt, 1e-5, .1);
		const bool left = in.Side < 0.0;
		if (!Started || Length(in.Position - Last) > 250.0)
		{
			Begin(in);
		}
		else if (left != Left)
		{
			// The same person in a mirror: he comes round through the change like through any other.
			Yaw = 2.0 * in.YawDeg - Yaw;
			Changed = true;
		}
		Hops = Started ? in.Position.z - Last.z : 0.0;
		Left = left;
		Last = in.Position;
		const MoverInput of = left ? Mirrored(in) : in; // from here on he is right-handed
		const double yaw = left ? -Yaw : Yaw;           // Yaw is kept as in the world

		// Up or down stairs, seen a step ahead.
		const double speed = std::hypot(in.Velocity.x, in.Velocity.y);
		if (speed > 40.0)
		{
			const Vec3 way = Vec3{in.Velocity.x, in.Velocity.y, 0} * (1.0 / speed);
			Heading = way;
			const double early = std::min(speed * .1, 45.0);
			const Vec3 front = in.Position + way * (45.0 + early), back = in.Position - way * (45.0 - early);
			const double rise = (ground(front.x, front.y, in.Position.z).Z - ground(back.x, back.y, in.Position.z).Z) / 90.0;
			Slope += (Clamp(rise, -1.0, 1.0) - Slope) * (1.0 - std::exp(-dt / .12));
		}
		else
		{
			Slope *= std::exp(-dt / .2);
		}

		// He is put up onto a step from one frame to the next. His body follows as if on a slope.
		if (Started)
		{
			const double climbs = Slope * speed;
			Rest level{{Level + climbs * dt - in.Position.z, 0, 0}, {Levels - climbs, 0, 0}};
			level.Step(9.0, dt);
			Levels = level.V.x + climbs;
			Level = Clamp(level.X.x, -45.0, 45.0) + in.Position.z;
		}
		else
		{
			Level = in.Position.z;
			Levels = 0.0;
		}

		Search(of, yaw, dt);
		Play(of, yaw, dt);
		Yaw = left ? -Turned : Turned;
		Lay(pose, of, in, dt, ground);
		Started = true;
	}

	/** The joints of the soldier's skeleton in the body frame: turns away from his rest pose, and where they are. */
	const Turning& TurnOf(int joint) const { return Shown.Turns[joint]; }
	const Vec3& PlaceOf(int joint) const { return Places[joint]; }
	/** The gun as the take has it, in the body frame: for one that is carried and not aimed. */
	const ShapeFrame& Carried() const { return Gun; }
	/** On the way down to there from where he aims it. */
	ShapeFrame CarriedFrom(const ShapeFrame& raised, double share) const
	{
		const Vec3 x = Normalized(raised.X * (1.0 - share) + Gun.X * share, Gun.X), up = raised.Z * (1.0 - share) + Gun.Z * share;
		const Vec3 z = Normalized(up - x * Dot(up, x), Gun.Z);
		return {raised.Origin * (1.0 - share) + Gun.Origin * share, x, Cross(z, x), z};
	}
	const char* Playing() const { return Works() && Started ? All->Of(At).Name.c_str() : ""; }
	double Frame() const { return At; }
	/** Whether that foot has to stay where it is, 0 for the left one. */
	bool Holds(int foot) const { return Feet[Left ? 1 - foot : foot].Holds; }
	int Changes() const { return Switches; }

private:
	/** What is left of the difference between two takes: it is gone after about .3 s, without a jolt. */
	struct Rest
	{
		Vec3 X, V;
		void Step(double omega, double dt)
		{
			const Vec3 push = V + X * omega;
			const double fade = std::exp(-omega * dt);
			X = (X + push * dt) * fade;
			V = (V - push * (omega * dt)) * fade;
		}
	};
	struct Sole
	{
		bool Holds = false;
		Vec3 At;             // of the ball of the foot in the world while it stands
		double YawDeg = 0.0; // that the foot has in the world while it stands
		Vec3 Off, Drifts;    // from where the take has it to where it is, and how fast that grows
		double OffYaw = 0.0;
		double Heel = 0.0, Heels = 0.0;   // degrees that the heel is up further than in the take
		bool Late = false, Fresh = false;
		bool Steps = false;  // he stands and puts it where it is more comfortable
		double Rises = 0.0, Clear = 0.0;
		double Rise = 0.0;   // of the ground there against the floor he is on
		Vec3 Normal{0, 0, 1};
	};
	static constexpr double Quick = 13.0; // per second, how fast the difference between two takes goes

	static double Wrap(double degrees) { return std::remainder(degrees, 360.0); }
	static Vec3 Yawed(const Vec3& v, double degrees)
	{
		const double c = std::cos(degrees * DegToRad), s = std::sin(degrees * DegToRad);
		return {v.x * c - v.y * s, v.x * s + v.y * c, v.z};
	}
	static MoverInput Mirrored(MoverInput in)
	{
		in.Position.y *= -1.0;
		in.Velocity.y *= -1.0;
		in.Wants.y *= -1.0;
		in.YawDeg *= -1.0;
		in.FaceDeg *= -1.0;
		in.Side = 1.0;
		in.Limps = -in.Limps;
		return in;
	}

	void Begin(const MoverInput& in)
	{
		At = -1.0;
		Yaw = in.FaceDeg;
		Since = 1e9;
		Changed = true;
		Slope = Climbs = 0.0;
		for (Rest& rest : Rests)
		{
			rest = {};
		}
		Feet[0] = Feet[1] = {};
		Aims = in.Aim;
		Own = std::fmod(in.Position.x * .013 + in.Position.y * .029, 2.0 * Pi);
		Calms = in.Carry > .5 && !in.Alert ? 1.0 : 0.0;
		Sinks = 0.0;
		Started = false;
	}

	void Search(const MoverInput& in, double yaw, double dt)
	{
		Takes::Wish wish;
		// As the legs will really do it: see LegDrive.
		LegDrive drive;
		drive.Guard = true;
		drive.Push = Pushing;
		Vec3 v = in.Velocity, at;
		for (int i = 0; i < 3; ++i)
		{
			for (int k = 0; k < 5; ++k)
			{
				v = drive.Update(v, in.Wants, 3.5, 1.0 / 15.0);
				at += v * (1.0 / 15.0);
			}
			wish.At[i] = Yawed({at.x, at.y, 0}, -yaw);
			wish.YawDeg[i] = Wrap(in.FaceDeg - yaw) * (1.0 - std::exp(-(i + 1) / 3.0 / Lerp(.4, .22, Ramp(std::hypot(in.Velocity.x, in.Velocity.y), 30, 140))));
		}
		Pushing = (in.Velocity - Before) * (1.0 / dt);
		Before = in.Velocity;
		const double speed = std::hypot(in.Velocity.x, in.Velocity.y);
		const int limps = in.Limps < 0 ? Takes::LimpsLeft : Takes::LimpsRight;
		wish.Needs = in.Low ? Takes::Crouched : in.Limps && All->Has(limps) ? limps : in.Carry <= .5 && speed <= 260.0 ? Takes::Aimed : in.Alert ? Takes::Wary : Takes::Carried;
		if (!All->Has(wish.Needs))
		{
			wish.Needs = Takes::Aimed | Takes::Carried;
		}
		const bool news = Changed || wish.Needs != Needs || Length(in.Wants - Wanted) > 60.0 || std::fabs(Wrap(in.FaceDeg - Faced)) > 25.0;
		Since += dt;
		const bool ends = At < 0.0 || At > All->Of(At).End() - 4;
		if (!ends && !news && Length(wish.At[2]) < 8.0 && std::fabs(wish.YawDeg[2]) < 12.0 && (All->Of(At).Is & Takes::Resting) != 0)
		{
			return; // he stands well
		}
		if (!ends && !news && speed < 30.0 && Length(in.Wants) < 1.0)
		{
			// A turn on the spot that has begun goes on to its end.
			const double misses = Wrap(in.FaceDeg - yaw), turns = All->Turns(At);
			if (std::fabs(turns) > 10.0 && turns * misses > 0.0 && std::fabs(turns) < std::fabs(misses) + 45.0)
			{
				return;
			}
		}
		if (Since < (Changed ? .0 : news ? .15 : .1) && !ends)
		{
			return;
		}
		Since = 0.0;
		Needs = wish.Needs;
		Wanted = in.Wants;
		Faced = in.FaceDeg;
		double cost = 0.0, stays = 0.0;
		const int best = All->Best(wish, At, cost, stays);
		if (best < 0 || (cost > stays * .8 - .15 && !ends) || (At >= 0.0 && !ends && &All->Of(best) == &All->Of(At) && std::fabs(best - At) < 9.0))
		{
			Changed = false;
			return;
		}
		Goes = best;
		Changed = false;
	}

	void Play(const MoverInput& in, double yaw, double dt)
	{
		if (Goes >= 0)
		{
			const TakePose to = All->At(Goes), soon = All->At(Goes + 1);
			if (At >= 0.0)
			{
				// From how he is held, and moves, now.
				const auto turn = [&](Rest& rest, const Turning& now, const Turning& then, const Turning& a, const Turning& b)
				{
					rest.X = (now * a.Back()).Vector();
					rest.V = (now * then.Back()).Vector() * (1.0 / LastDt) - (b * a.Back()).Vector() * (Takes::Rate * Paced);
				};
				for (int i = 0; i < TakeJoints::Count; ++i)
				{
					turn(Rests[i], Now.Turns[i], Then.Turns[i], to.Turns[i], soon.Turns[i]);
				}
				turn(Rests[GunTurns], Now.GunTurn, Then.GunTurn, to.GunTurn, soon.GunTurn);
				Rests[HipPlace] = {Now.Hips - to.Hips, (Now.Hips - Then.Hips) * (1.0 / LastDt) - (soon.Hips - to.Hips) * (Takes::Rate * Paced)};
				Rests[GunPlace] = {Now.Gun - to.Gun, (Now.Gun - Then.Gun) * (1.0 / LastDt) - (soon.Gun - to.Gun) * (Takes::Rate * Paced)};
				++Switches;
			}
			At = Goes;
			Goes = -1;
		}
		// He may be a little slower or faster than the one in the take: that goes half into the pace and half into the length of the steps.
		double turns = 0.0;
		const Vec3 going = All->Going(At, turns);
		const double real = std::hypot(in.Velocity.x, in.Velocity.y), theirs = std::hypot(going.x, going.y);
		const double ratio = theirs > 45.0 && real > 45.0 ? Clamp(real / theirs, .6, 1.6) : 1.0;
		Ratio += (ratio - Ratio) * (1.0 - std::exp(-dt / .1));
		// On a stair the steps are short and quick.
		const double steep = Ramp(std::fabs(Slope), .15, .55), pace = Clamp(std::sqrt(Ratio) * (1.0 + .3 * steep), .85, 1.2 + .35 * steep);
		Paced = pace;
		Long = Clamp(Ratio / pace, .6, 1.45);
		const Vec3 way = Yawed(in.Velocity, -yaw);
		Along = real > 20.0 ? Normalized(Vec3{way.x, way.y, 0}) : Along;
		At = std::min(At + dt * Takes::Rate * pace, All->Of(At).End() - 1.01);

		Then = Now;
		LastDt = dt;
		Now = All->At(At);
		for (Rest& rest : Rests)
		{
			rest.Step(Quick, dt);
		}
		for (int i = 0; i < TakeJoints::Count; ++i)
		{
			Now.Turns[i] = (Turning::Of(Rests[i].X) * Now.Turns[i]).Unit();
		}
		Now.GunTurn = (Turning::Of(Rests[GunTurns].X) * Now.GunTurn).Unit();
		Now.Hips += Rests[HipPlace].X;
		Now.Gun += Rests[GunPlace].X;

		// He turns as the take does. What is missing to where he should face comes with the steps, or slowly while he stands.
		Turned = yaw + turns * pace * dt;
		const double away = Wrap(in.FaceDeg - Turned), look = Wrap(in.YawDeg - Turned);
		Turned += away * (1.0 - std::exp(-dt / Lerp(3.0, .16, Ramp(real, 30, 140))));
		Turned += look - Clamp(look, -75.0, 75.0); // nobody twists further
	}

	/** Out of the take into the body frame: aiming, leaning, the feet on the ground, and all of it into the bones. */
	template <typename Ground>
	void Lay(BodyPose& pose, const MoverInput& in, const MoverInput& world, double dt, const Ground& ground)
	{
		using namespace TakeJoints;
		const double off = Wrap(Turned - in.YawDeg);
		const Turning round = Turning::About({0, 0, 1}, off);
		TakePose out = Now;
		Stretches += (16.0 * std::max(Slope, 0.0) + 14.0 * Ramp(-Slope, .15, .55) - Stretches) * (1.0 - std::exp(-dt / .1));
		const double low = Level - in.Position.z + Stretches; // on a stair the lower leg stretches
		out.Hips = round * Now.Hips + Vec3{0, 0, low};
		out.Gun = round * Now.Gun;
		out.GunTurn = round * Now.GunTurn;
		for (Turning& turn : out.Turns)
		{
			turn = round * turn;
		}
		Aims += (in.Aim - Aims) * (1.0 - std::exp(-dt / .07));
		const double pace = std::hypot(in.Velocity.x, in.Velocity.y);
		// On his round or at his post, and nobody expected.
		Calms += ((in.Carry > .5 && !in.Alert && !in.Low && pace < 260.0 ? 1.0 : 0.0) - Calms) * (1.0 - std::exp(-dt / .25));
		// Whoever aims leans out in front of his feet: his hips stay a little behind the middle.
		out.Hips.x -= 9.0 * Aims;
		// At his post the weight goes over from one leg to the other, and his eyes are not on one spot. No two do it together.
		Idles += dt;
		Bored += (Calms * (1.0 - Ramp(pace, 15, 80)) - Bored) * (1.0 - std::exp(-dt / .2));
		out.Hips.y += Bored * 3.2 * std::sin(Idles * .62 + Own + .8 * std::sin(Idles * .23 + Own));

		// Up a stair he throws his weight over the leg in front, the more the faster he goes. Down one he stays a little back.
		{
			const double fast = Ramp(std::hypot(in.Velocity.x, in.Velocity.y), 120, 430), ahead = Clamp(Yawed(Heading, -world.YawDeg).x, 0.0, 1.0);
			const double steep = Clamp(Slope / .6, -1.0, 1.15) * ahead;
			Climbs += (steep * (steep > 0.0 ? Lerp(14.0, 24.0, fast) + 6.0 * Aims : 5.0) - Climbs) * (1.0 - std::exp(-dt / .16));
			out.Hips.x += Climbs * .35;
			// Hip, waist, two of the spine and what is above it. With the gun up it comes from the hip.
			const double shares[5] = {.3 + .4 * Aims, .7 + .2 * Aims, .9, 1.0, .6};
			for (int i = 0; i < Count; ++i)
			{
				const bool shoulder = i == LeftClavicle || i == RightClavicle;
				if (i <= Head || shoulder)
				{
					const double share = i == Hip ? shares[0] : i == Waist ? shares[1] : i == Spine1 ? shares[2] : i == Spine2 || shoulder ? shares[3] : i == Head ? 0.0 : shares[4];
					out.Turns[i] = Turning::About({0, 1, 0}, Climbs * share) * out.Turns[i];
				}
			}
			const Turning chest = Turning::About({0, 1, 0}, Climbs);
			out.GunTurn = chest * out.GunTurn;
		}

		Vec3 joints[Count];
		All->Joints(out, joints);
		Vec3 ball[2] = {joints[LeftToes], joints[RightToes]};
		const Vec3 under{out.Hips.x, out.Hips.y, 0}, along = round * Along;
		for (int i = 0; i < 2; ++i)
		{
			ball[i] += along * (Dot(ball[i] - under, along) * (Long - 1.0));
			const double closer = .2 * Bored; // who waits for hours does not straddle
			ball[i] = ball[i] - Vec3{ball[i].x - under.x, ball[i].y - under.y, 0} * closer;
		}

		// The trunk. Its joints share what is missing between the gun of the take and where he looks.
		{
			const double gunYaw = out.GunTurn.YawDeg(), gunPitch = std::asin(Clamp((out.GunTurn * Vec3{1, 0, 0}).z, -1.0, 1.0)) * RadToDeg;
			const double up = Lerp(1.0 - in.Carry, 1.0, Aims) * (1.0 - in.Carry);
			const double sideways = Clamp(Wrap(-gunYaw), -80.0, 80.0) * up, upwards = Clamp(in.PitchDeg - gunPitch, -70.0, 70.0) * up;
			// With the gun down only the head goes ahead to where he looks.
			const double looks = Clamp(-off + Bored * 26.0 * std::sin(Idles * .47 + 2.0 * Own) * std::sin(Idles * .19 + Own), -65.0, 65.0) * in.Carry;
			AimYaw += (sideways - AimYaw) * (1.0 - std::exp(-dt / .05));
			AimPitch += (upwards - AimPitch) * (1.0 - std::exp(-dt / .05));
			Looks += (looks - Looks) * (1.0 - std::exp(-dt / .09));
			// And up a stair or down it, where whoever comes would come from.
			Nods += (Clamp(in.PitchDeg, -30.0, 35.0) * in.Carry - Nods) * (1.0 - std::exp(-dt / .12));
			const double shares[4] = {.2, .3, .3, .2};
			const int bends[4] = {Waist, Spine1, Spine2, Neck1};
			double yawed = 0.0, pitched = 0.0, leant = 0.0;
			const double lean = pose.Lean.AngleDeg * (world.Side < 0.0 ? -1.0 : 1.0) * Leans;
			const double bows = Aims * Ramp(-in.PitchDeg, 5.0, 20.0); // the eyes go down along the barrel and not to his feet
			for (int i = 0, bend = 0; i < Count; ++i)
			{
				if (bend < 4 && i == bends[bend])
				{
					yawed += AimYaw * shares[bend] + Looks * (i == Neck1 ? .45 : .1);
					// Down it is the neck and the arms more than the back.
					pitched += AimPitch * .85 * (AimPitch > 0.0 ? shares[bend] : bend < 3 ? shares[bend] * .5 : .6);
					leant += lean * (i == Neck1 ? .1 : .4);
					++bend;
				}
				const bool above = (i >= Waist && i <= Head) || i == LeftClavicle || i == RightClavicle;
				if (above)
				{
					const double extra = i == Head ? Looks * .25 : 0.0;
					const bool shoulder = i == LeftClavicle || i == RightClavicle;
					const double nods = i == Head ? Nods * .7 : i > Spine2 && !shoulder ? Nods * .4 : 0.0;
					const double y = shoulder ? AimYaw * .8 + Looks * .3 : yawed + extra, p = shoulder ? AimPitch * .8 * .85 : Lerp(pitched, std::max(pitched, in.PitchDeg * .6), i == Head ? bows : i > Spine2 ? bows * .6 : 0.0) + nods, l = shoulder ? lean * 1.2 : leant;
					out.Turns[i] = Turning::About({1, 0, 0}, -l) * Turning::About({0, 1, 0}, -p) * Turning::About({0, 0, 1}, y) * out.Turns[i];
				}
			}
			All->Joints(out, joints);
			if (std::fabs(lean) > .01)
			{
				// The eye ends exactly where the lean of the game has it to the side, so that he shows as much as he sees.
				const double wanted = pose.AimPoint({8, 0, 165}).y * (world.Side < 0.0 ? -1.0 : 1.0);
				const double has = joints[Head].y + (out.Turns[Head] * Vec3{8, 0, 6}).y - Straight;
				Leans = Clamp(Leans * Clamp(wanted / (std::fabs(has) > 1.0 ? has : std::copysign(1.0, lean)), .8, 1.25), .5, 1.6);
			}
			else
			{
				Straight = joints[Head].y + (out.Turns[Head] * Vec3{8, 0, 6}).y;
				Leans = 1.0;
			}
		}

		// The takes know nothing of a stock and stand square behind the gun, which would end in his throat. He turns side on, his
		// shoulder goes behind the butt, and the neck brings the head over to the cheek piece. The eye stays where it is.
		const double stock = Aims * in.Stock;
		if (stock > .001)
		{
			const Vec3 looks{8, 0, 165}, sees{looks - All->Place(Head)}, eye = joints[Head] + out.Turns[Head] * sees;
			const double already = Clamp(-out.Turns[Spine2].YawDeg(), -60.0, 60.0);
			const double turns = std::max(SideOnDeg + already, 0.0) * stock;
			const auto side = [&](int joint, double share) { out.Turns[joint] = Turning::About({0, 0, 1}, turns * share) * out.Turns[joint]; };
			side(Hip, .45);
			side(Waist, .65);
			side(Spine1, .85);
			side(Spine2, 1.0);
			side(LeftClavicle, 1.0);
			side(RightClavicle, 1.0);
			All->Joints(out, joints);
			// The gun points where he looks and cants as he leans.
			const double up = in.PitchDeg * DegToRad, cant = pose.Lean.AngleDeg * (world.Side < 0.0 ? -1.0 : 1.0) * DegToRad;
			const Vec3 barrel{std::cos(up), 0, std::sin(up)}, upright{-std::sin(up), 0, std::cos(up)};
			const Vec3 above = upright * std::cos(cant) + Vec3{0, std::sin(cant), 0}, beside = Vec3{0, std::cos(cant), 0} - upright * std::sin(cant);
			const Vec3 butt = eye - barrel * in.Behind - above * in.Below, pocket = joints[Spine2] + out.Turns[Spine2] * (Pocket - All->Place(Spine2));
			const Vec3 moves = Vec3{butt.x - pocket.x, butt.y - pocket.y, 0} * stock;
			out.Hips += moves;
			ball[0] += moves;
			ball[1] += moves;
			All->Joints(out, joints);
			// The neck, as far as it goes.
			Off = (above - beside) * (5.9 * stock); // so the head comes to the gun, see CheekOnTheStock
			const Vec3 head = eye + Off - out.Turns[Head] * sees, nape = joints[Neck1];
			const Turning over = Turning::Between(joints[Head] - nape, head - nape).Share(stock);
			out.Turns[Neck1] = over * out.Turns[Neck1];
			out.Turns[Neck2] = over * out.Turns[Neck2];
			All->Joints(out, joints);
			Stretch = Length(head - nape) / Length(joints[Head] - nape);
			Reaches = (head - joints[Head]) * stock;
		}
		else Reaches = Off = {};

		// The feet: where one stands it stays, and what it is off by goes while it is in the air.
		// Who stands and has nowhere to go leaves his feet where they are, also where the take has them a little differently.
		const bool stays = (All->Of(At).Is & Takes::Resting) != 0 && std::hypot(in.Velocity.x, in.Velocity.y) < 15.0;
		const double much = stays ? 38.0 : 9.0;
		// Has he come to stand awkwardly, he moves his feet one after the other, but not while he aims or leans.
		Settles = stays && Aims < .1 && std::fabs(pose.Lean.AngleDeg) < 1.0 ? Settles + dt : 0.0;
		if (Settles > .5 && Feet[0].Holds && Feet[1].Holds)
		{
			const int worse = Length(Feet[0].Off) > Length(Feet[1].Off) ? 0 : 1;
			if (Length(Feet[worse].Off) > 9.0)
			{
				Feet[worse].Steps = true;
				Feet[worse].Drifts = {};
				Settles = .2;
			}
		}
		Vec3 goal[2];
		Turning sole[2];
		for (int i = 0; i < 2; ++i)
		{
			Sole& foot = Feet[i];
			const int bone = i == 0 ? LeftFoot : RightFoot;
			const bool stands = Now.Stands[i] > .5;
			Vec3 at = in.Position + Yawed(ball[i], in.YawDeg);
			const double yaw = in.YawDeg + out.Turns[bone].YawDeg();
			const Vec3 real = Left ? Vec3{at.x, -at.y, at.z} : at;
			const GroundPoint below = ground(real.x, real.y, in.Position.z);
			double lies = Clamp(below.Z - in.Position.z, -45.0, 45.0);
			if (std::fabs(Slope) > .1 && (!stands || !foot.Holds))
			{
				// Over the edges of the steps that are in front of the toes and behind the heel.
				for (const double reach : {-15.0, 17.0})
				{
					const GroundPoint edge = ground(real.x + Heading.x * reach, real.y + Heading.y * reach, in.Position.z);
					lies = std::max(lies, Clamp(edge.Z - in.Position.z, -45.0, 45.0));
				}
			}
			const Vec3 normal = Left ? Vec3{below.Normal.x, -below.Normal.y, below.Normal.z} : below.Normal;
			const double follows = 1.0 - std::exp(-dt / .045);
			if (Started)
			{
				// The body frame itself jumps from step to step, and the foot does not.
				Rest rise{{foot.Rise - Hops - lies, 0, 0}, {foot.Rises, 0, 0}};
				rise.Step(26.0, dt);
				foot.Rise = rise.X.x + lies;
				foot.Rises = rise.V.x;
			}
			else
			{
				foot.Rise = lies;
				foot.Rises = 0.0;
			}
			foot.Normal = Started ? Normalized(foot.Normal + (normal - foot.Normal) * follows) : normal;
			if (!Started)
			{
				foot.Holds = false;
				foot.Off = foot.Drifts = {};
				foot.OffYaw = 0.0;
			}
			foot.Steps = foot.Steps && stays && std::hypot(foot.Off.x, foot.Off.y) > 1.5;
			if (stands && !foot.Holds && !foot.Late && !foot.Steps && std::hypot(foot.Off.x, foot.Off.y) < much + 5.0)
			{
				foot.Holds = foot.Fresh = true;
				foot.At = at + foot.Off;
				foot.YawDeg = yaw + foot.OffYaw;
			}
			if (foot.Holds)
			{
				const Vec3 before = foot.Off;
				foot.Off = {foot.At.x - at.x, foot.At.y - at.y, 0};
				foot.Drifts = foot.Fresh ? Vec3{} : (foot.Off - before) * (1.0 / dt);
				foot.Fresh = false;
				foot.OffYaw = Wrap(foot.YawDeg - yaw);
				const double far = std::hypot(foot.Off.x, foot.Off.y);
				if (!stands || foot.Late || foot.Steps || far > much + 15.0 || std::fabs(foot.OffYaw) > (stays ? 75.0 : 50.0))
				{
					foot.Holds = false;
				}
				else if (far > much)
				{
					// Pulled along, but softly: a boot does slip.
					const double slip = (far - much) * (1.0 - std::exp(-dt / .12)) / far;
					foot.At = foot.At - foot.Off * slip;
				}
			}
			if (!foot.Holds)
			{
				Rest rest{foot.Off, foot.Drifts};
				rest.Step(foot.Steps ? 11.0 : stands ? 24.0 : 18.0, dt);
				foot.Off = rest.X;
				foot.Drifts = rest.V;
				foot.OffYaw *= std::exp(-dt / .085);
			}
			sole[i] = Turning::About({0, 0, 1}, foot.OffYaw) * out.Turns[bone];
			const Vec3 slopes = Yawed(foot.Normal, -in.YawDeg);
			sole[i] = Turning::Between({0, 0, 1}, slopes).Share(Clamp(1.4 - (ball[i].z - low - 5.0) / 14.0, 0.0, 1.0)) * sole[i];
			goal[i] = ball[i] + Yawed(foot.Off, -in.YawDeg);
			// The take lies on whatever is under the foot.
			foot.Clear += ((foot.Steps ? std::min(std::hypot(foot.Off.x, foot.Off.y) * .5, 6.0) : stands || foot.Holds ? 0.0 : 3.0) - foot.Clear) * (1.0 - std::exp(-dt / .05)); // a boot in the air does not drag
			goal[i].z = std::max(goal[i].z - low, 4.6 + foot.Clear) + foot.Rise;
			goal[i] = goal[i] - sole[i] * (All->Place(bone + 1) - All->Place(bone)); // the ankle
		}

		// The hips come down to where both legs reach.
		const double thigh = Length(All->Place(LeftCalf) - All->Place(LeftThigh)), shin = Length(All->Place(LeftFoot) - All->Place(LeftCalf)), full = (thigh + shin) * .992;
		double sinks = 0.0;
		// Running on a stair he pushes himself off and is gone, instead of sitting down on the leg behind him.
		const double springs = Ramp(std::fabs(Slope), .15, .5) * Ramp(std::hypot(in.Velocity.x, in.Velocity.y), 150, 380);
		for (int i = 0; i < 2; ++i)
		{
			Sole& foot = Feet[i];
			const int bone = i == 0 ? LeftFoot : RightFoot;
			const Vec3 from = joints[i == 0 ? LeftThigh : RightThigh], sits = goal[i] + sole[i] * (All->Place(bone + 1) - All->Place(bone)); // the ball
			const auto lacks = [&](const Vec3& ankle)
			{
				const Vec3 gap = ankle - from;
				return -gap.z - std::sqrt(std::max(full * full - gap.x * gap.x - gap.y * gap.y, 100.0));
			};
			// First the heel comes up over the ball of the foot, and only then the hips come down.
			const double lift = Clamp((lacks(goal[i]) + 2.0) * 3.6, 0.0, 38.0);
			Rest heel{{foot.Heel - lift, 0, 0}, {foot.Heels, 0, 0}};
			heel.Step(45.0, dt);
			foot.Heel = heel.X.x + lift;
			foot.Heels = heel.V.x;
			if (foot.Heel > .1)
			{
				const Vec3 across = Normalized(Vec3{(sole[i] * Vec3{0, 1, 0}).x, (sole[i] * Vec3{0, 1, 0}).y, 0});
				sole[i] = Turning::About(across, foot.Heel) * sole[i];
				goal[i] = sits - sole[i] * (All->Place(bone + 1) - All->Place(bone));
			}
			const double lack = lacks(goal[i]);
			foot.Late = foot.Holds && lack > 7.0 + 25.0 * std::fabs(Slope) * (1.0 - springs); // too far behind: it goes
			sinks = std::max(sinks, lack * Lerp(.35, 1.0, Now.Stands[i]));
		}
		sinks = std::min(sinks, Lerp(14.0 + .5 * std::fabs(Feet[0].Rise - Feet[1].Rise), 5.0, springs));
		if (Started)
		{
			Sinking.X.z -= sinks;
			Sinking.Step(sinks > Sinks ? 18.0 : 11.0, dt);
			Sinking.X.z += sinks;
		}
		else
		{
			Sinking = {{0, 0, sinks}, {}};
		}
		Sinks = Sinking.X.z;
		out.Hips.z -= Sinks;
		for (Vec3& joint : joints)
		{
			joint.z -= Sinks;
		}
		Vec3 hinge[2];
		for (int i = 0; i < 2; ++i)
		{
			const int hip = i == 0 ? LeftThigh : RightThigh, knee = hip + 1, ankle = hip + 2;
			const double a = Length(All->Place(knee) - All->Place(hip)), b = Length(All->Place(ankle) - All->Place(knee));
			const Vec3 from = joints[hip], reach = goal[i] - from;
			// A leg nears its full length without a snap in the knee.
			const double most = (a + b) * .9992, soft = most * .975, wants = std::max(Length(reach), 12.0);
			const double far = wants > soft ? soft + (most - soft) * (1.0 - std::exp(-(wants - soft) / (most - soft))) : wants;
			// The knee points where it does in the take, seen along the leg.
			const Vec3 along2 = Normalized(reach), was = Normalized(joints[ankle] - from), front = joints[knee] - from + out.Turns[hip] * Vec3{1.5, 0, 0};
			const Vec3 out2 = Turning::Between(was, along2) * Normalized(front - was * Dot(front, was));
			const double x = Clamp((a * a - b * b + far * far) / (2.0 * far), -a, a);
			const Vec3 middle = from + along2 * x + out2 * std::sqrt(std::max(a * a - x * x, 0.0)), end = from + along2 * far;
			out.Turns[hip] = Turning::Between(joints[knee] - from, middle - from) * out.Turns[hip];
			const Vec3 lower = out.Turns[knee] * (All->Place(ankle) - All->Place(knee));
			out.Turns[knee] = Turning::Between(lower, end - middle) * out.Turns[knee];
			joints[knee] = middle;
			joints[ankle] = end;
			out.Turns[ankle] = sole[i];
			joints[ankle + 1] = end + sole[i] * (All->Place(ankle + 1) - All->Place(ankle));
			// The toes lie flat on the ground as long as they stand.
			out.Turns[ankle + 1] = Turning::About({0, 0, 1}, Feet[i].OffYaw) * out.Turns[ankle + 1];
			hinge[i] = Normalized(Cross(out2, along2)); // to his right
		}
		for (int i = 1; i < Count; ++i)
		{
			if (i <= Head || i == LeftClavicle || i == RightClavicle)
			{
				joints[i] = joints[Above(i)] + out.Turns[Above(i)] * (All->Place(i) - All->Place(Above(i)));
			}
		}

		// The gun hangs on the ribs.
		{
			Vec3 plain[Count];
			All->Joints(Now, plain);
			const Turning back = Now.Turns[Spine2].Back();
			const Vec3 hangs = back * (Now.Gun - plain[Spine2]);
			out.Gun = joints[Spine2] + out.Turns[Spine2] * hangs;
			out.GunTurn = out.Turns[Spine2] * back * Now.GunTurn;
			// Nobody about: it hangs low across his body, and what the take does with it stays as a little life.
			const double hung = Calms * .85;
			const Vec3 breast = joints[Spine2] + out.Turns[Spine2] * (Vec3{0, 0, 128} - All->Place(Spine2));
			out.Gun += (breast + Vec3{30, -8, -11} - out.Gun) * hung;
			out.GunTurn = Turning::Between(out.GunTurn * Vec3{1, 0, 0}, {.35, -.53, -.77}).Share(hung) * out.GunTurn;
			const Vec3 barrel = out.GunTurn * Vec3{1, 0, 0}, top{.5, -.6, .62};
			out.GunTurn = Turning::Between(out.GunTurn * Vec3{0, 0, 1}, top - barrel * Dot(top, barrel)).Share(hung) * out.GunTurn;
		}

		Vec3 kept[Count];
		std::copy(joints, joints + Count, kept);
		if (Left)
		{
			out = out.Mirrored();
			for (int i = 0; i < Count; ++i)
			{
				const Vec3& v = joints[OtherSide(i)];
				kept[i] = {v.x, -v.y, v.z};
			}
			const Vec3 first = hinge[0];
			hinge[0] = Vec3{-hinge[1].x, hinge[1].y, -hinge[1].z};
			hinge[1] = Vec3{-first.x, first.y, -first.z};
		}
		Shown = out;
		std::copy(kept, kept + Count, Places);
		Gun = {out.Gun, out.GunTurn * Vec3{1, 0, 0}, out.GunTurn * Vec3{0, 1, 0}, out.GunTurn * Vec3{0, 0, 1}};

		BodyBones bones;
		bones.Body = true;
		const auto frame = [&](int joint)
		{
			const Turning& t = out.Turns[joint];
			return BoneFrame{kept[joint] - t * All->Place(joint), t * Vec3{1, 0, 0}, t * Vec3{0, 1, 0}, t * Vec3{0, 0, 1}};
		};
		bones.Head = frame(Head);
		bones.Head.Origin += Left ? Vec3{Reaches.x, -Reaches.y, Reaches.z} : Reaches; // the last bit that the neck does not reach
		bones.Chest = frame(Spine2);
		bones.Pelvis = frame(Hip);
		for (int i = 0; i < 2; ++i)
		{
			const int hip = i == 0 ? LeftThigh : RightThigh;
			for (int k = 0; k < 4; ++k)
			{
				bones.Leg[i][k] = kept[hip + k];
			}
			bones.LegRight[i] = hinge[i];
			const Turning& t = out.Turns[hip + 2];
			bones.Foot[i] = {kept[hip + 2], t * Vec3{1, 0, 0}, t * Vec3{0, 1, 0}, t * Vec3{0, 0, 1}};
			bones.ToeBend[i] = std::max((t.Back() * out.Turns[hip + 3]).Vector().y * -RadToDeg, 0.0);
		}
		bones.Shrug = Aims * .5;
		bones.Off[0] = pose.Bones.Off[0];
		bones.Off[1] = pose.Bones.Off[1];
		// Gait has whoever sits, and whoever is still coming round.
		const double rises = 1.0 - Ramp(std::max(in.Down / GoneAt, pose.Bones.Limp), 0.0, 1.0);
		bones.Limp = pose.Bones.Limp;
		pose.Bones = Gait::Mixed(pose.Bones, bones, rises);
		pose.TurnedDeg *= 1.0 - rises;
		pose.Sway = {};
		pose.Sway = pose.Bones.Head.Point({8, 0, 165}) - pose.EyePoint() - (Left ? Vec3{Off.x, -Off.y, Off.z} : Off);
	}

	/** How far he turns side on behind a stock, and the hollow of the shoulder where it goes, on the chest of who stands upright. */
	static constexpr double SideOnDeg = 32.0;
	static constexpr Vec3 Pocket{12.5, 13.5, 140};
	enum { HipPlace = TakeJoints::Count, GunPlace, GunTurns, RestCount };
	const Takes* All = nullptr;
	bool Started = false, Left = false, Changed = true;
	double At = -1.0, Yaw = 0.0, Turned = 0.0, Since = 0.0, LastDt = 1.0 / 60.0, Slope = 0.0, Ratio = 1.0, Long = 1.0, Paced = 1.0;
	double Aims = 0.0, AimYaw = 0.0, AimPitch = 0.0, Looks = 0.0, Nods = 0.0, Climbs = 0.0, Calms = 0.0, Settles = 0.0, Idles = 0.0, Bored = 0.0, Stretches = 0.0, Own = 0.0, Leans = 1.0, Straight = 0.0, Sinks = 0.0, Faced = 0.0, Level = 0.0, Levels = 0.0, Hops = 0.0;
	int Goes = -1, Needs = 0, Switches = 0;
	double Stretch = 1.0;
	Vec3 Reaches, Off, Last, Before, Wanted, Pushing, Heading, Along{1, 0, 0};
	TakePose Now, Then, Shown;
	Rest Rests[RestCount], Sinking;
	Sole Feet[2];
	Vec3 Places[TakeJoints::Count];
	ShapeFrame Gun;
};
}
