// How an invader moves: ten times a second it looks through all takes (Takes.h) for the moment that goes on best from how his
// body is now to where he is about to be, and plays on from there. This is known as motion matching. The change from one take to
// another dies away in the joints, feet that stand stay where they are, and aiming and leaning come on top of it.
//
// With a BrickEngine the takes are not played themselves. They are what he is to reach, and the way there is made each time (Bricks.h).
// Until an answer comes, or if none does, he goes on with takes.
//
// For one person and frame: Gait::Update, then Update here, which puts its own joints in place of those of the gait.
#pragma once

#include <array>
#include <optional>

#include "Anatomy.h"
#include "Bricks.h"
#include "StairSteps.h"
#include "Gait.h"
#include "Motion.h"
#include "Shapes.h"
#include "Takes.h"
#include "Vaults.h"

namespace PeakCore
{
/** What is done with a movement after it was made or found. Without all of it he shows what the model says and nothing else. */
struct MoverPolish
{
	bool Smooth = true;  // the model trembles a little from frame to frame, and he doesn't
	bool Joins = true;   // one movement goes over into the next softly
	bool Feet = true;    // a foot that stands stays where it is, on whatever is under it
	bool Steps = true;   // each foot gets its own step of a stair
	bool Posture = true; // he leans into his way and up a stair, and does not run with his knees bent
	bool Rifle = true;   // the gun hangs low while nobody expects anything, and stays below his chin on the run
};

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
	MoverPolish Polish;
	bool Seen = true;        // whether somebody sees him. The others wait longer for the model
	const Vaulting* Over = nullptr; // a wall, along its way and facing it. The ground has to be flat then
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
	/** From now on his movement is made by that model, or by nobody. It has to outlive him. */
	void Use(BrickEngine* model)
	{
		Drop();
		Model = model;
		Steps.Stop(); // or it would go on from where his feet were when he last had it
	}
	/** Captured movement of real people, for what it knows. It has to outlive him. */
	void Learn(const Takes* captures)
	{
		Reset();
		Caught = captures && !captures->Empty() ? captures : nullptr;
	}
	const BrickEngine* Asks() const { return Model; }
	bool Works() const { return All && !All->Empty(); }
	/** So far down to the ground nothing of his movement is left. */
	static constexpr double GoneAt = .7;
	void Reset()
	{
		Started = false;
		Drop();
	}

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
			Steps.Stop();
			Feet[0].Plans = Feet[1].Plans = false;
			Feet[0].Knee = Feet[1].Knee = {};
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

		// Only if the model says nothing useful for this long, he goes by takes for a while.
		Stuck = Model && Started && !in.Over && (Plays == 0 || At > Reel(Plays).Of(At).End() - 2) ? Stuck + dt : 0.0;
		Alone = Stuck > 1.5 && Alone <= 0.0 ? 2.0 : std::max(Alone - dt, 0.0);
		if (Alone > 0.0)
		{
			Stuck = 0.0;
			Drop();
		}
		if (Model)
		{
			Strolls = std::max(speed, std::hypot(in.Wants.x, in.Wants.y)) < 230.0 && std::fabs(Slope) < .1;
			for (const double part : {.5, 1.0})
			{
				const Vec3 there = in.Position + Heading * (speed * 1.3 * part + 30.0);
				Strolls = Strolls && std::fabs(ground(there.x, there.y, in.Position.z).Z - in.Position.z) < 6.0;
			}
			// How high it goes where he will be when the next movement ends, seen past single steps.
			// The model knows nobody who runs up a stair as fast as our men do. It makes it slower, and it is played faster.
			const double steep = Rises / std::max(speed * Leads() / Takes::Rate / Hurry, 30.0);
			const double stairs = 1.0 + (Clamp(speed / 230.0, 1.0, 1.6) - 1.0) * Ramp(std::max(steep, Slope), .12, .35);
			// Nor does it know a sprint: asked for one, it makes somebody who floats.
			// He sets off harder than it knows too, so it is told at once where that will end.
			const double hurry = std::max(stairs, Clamp(std::max(speed, std::hypot(in.Wants.x, in.Wants.y)) / Brisk, 1.0, 1.6));
			Steepens = stairs > 1.15;
			Hurry = hurry > Hurry && !(stairs > 1.0) ? hurry : Hurry + (hurry - Hurry) * (1.0 - std::exp(-dt / .1));
			const double soon = Leads() / Takes::Rate / Hurry;
			Rises = 0.0;
			for (const double by : {-25.0, 0.0, 25.0})
			{
				const Vec3 there = in.Position + in.Velocity * soon + Heading * (speed > 40.0 ? by : 0.0);
				Rises += (ground(there.x, there.y, in.Position.z + Slope * speed * soon).Z - Level) / 3.0;
			}
			Rises = speed > 40.0 ? Clamp(Rises, -140.0, 140.0) : 0.0;
		}
		Smooths = in.Polish.Smooth;
		Watched = in.Seen;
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
	const char* Playing() const { return Works() && Started ? Reel(Plays).Of(At).Name.c_str() : ""; }
	double Frame() const { return At; }
	/** Whether that foot has to stay where it is, 0 for the left one. */
	bool Holds(int foot) const { return Feet[Left ? 1 - foot : foot].Holds; }
	int Changes() const { return Switches; }
	/** The most in cm/s that his legs can do where he is. */
	const StairSteps& OnStairs() const { return Steps; }
	int Thrown = 0; // for tests: so often a boot on a stair had to be held back
	double Fastest(double flat) const { return Model ? Steps.Fastest(flat) : 1e9; }
	/** Whether what he does now was made by the model. */
	bool Made() const { return Plays > 0; }
	/** Whether it is what somebody did who was captured. */
	bool Captured() const { return Real(); }
	/** What keeps the model from making it, if something does. */
	enum class Lack { Nothing, Waits, Late, Full };
	Lack Lacking() const
	{
		return Plays > 0 || !Model ? Lack::Nothing : Alone > 0.0 ? Lack::Late : Asked >= 0 ? Lack::Waits : Refused ? Lack::Full : Lack::Nothing;
	}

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
		double Rises = 0.0, Clear = 0.0, YawDrifts = 0.0;
		Rest Lands;
		Vec3 Knee; // where it pointed last
		Vec3 Goes;           // how fast it goes, as shown
		Vec3 There, Closes;  // over a wall: where the movement has it, and how fast that gap closes
		bool Joins = false; // and it has just begun
		double Falls = 0.0;  // how fast that gap closes, up and down
		double Fresher = 0.0; // 1 when it just came off a stair
		Vec3 Likes, Liked;   // where the movement has its ball, in the world, and how fast that goes
		Vec3 Thigh, Ankle;   // the ends of the leg in the world, as shown
		double Tip = 0.0;    // how far the heel is up over the toes, in degrees
		Vec3 Shown, Gap; // its ball in the world, and how far that is still off where it belongs since the way it moves has changed
		Turning Lies, Twist;  // how it lies in the world, and the same for that
		double Twists = 0.0;
		bool Fades = false;   // since this frame
		bool Plans = false;
		double Air = 0.0, Next = 0.0, Lifts = 0.0, Phase = 0.0; // seconds since it left the ground and until it comes down, and how high it goes
		double Tips = 0.0, Tipped = 0.0, Lifted = 0.0; // how far its heel is up on the run, and how fast that and its height grow
		double Points = 0.0; // the way that its toes point on the run
		double Bends = 0.0;  // how far its toes are bent up on the run
		double Rests = 0.0; // so long it stands at least
		bool Aimed = false; // it is nearly down and goes to this place
		Vec3 Spot;
		double Raises = 0.0, Raised = 0.0; // cm that it is lifted in a short step, and how fast that grows
		bool Strays = false; // it stood too far from where they had theirs, and first comes back there
		double Stills = 60.0; // per second, how fast it comes to rest where it lands
		bool Waits = false; // it would go, but the other one is in the air
		Vec3 From, Flies, Pulls; // where it stood, and how fast it goes and is pulled now
		double Rise = 0.0;   // of the ground there against the floor he is on
		Vec3 Normal{0, 0, 1};
	};
	static constexpr double Stood = 4.6;      // cm that the ball of a foot is up while it stands
	static constexpr double MostAhead = 14.0; // cm that a foot comes down off where his movement has it, at most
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

	/** How far he has to turn from there to where he should face. If that is behind him, he goes round by the side to which he looks. */
	double Round(const MoverInput& in, double from)
	{
		const double away = Wrap(in.FaceDeg - from), look = Wrap(in.YawDeg - from);
		if (std::fabs(away) < 110.0)
		{
			Rounds = 0.0;
			return away;
		}
		if (Rounds == 0.0)
		{
			Rounds = (std::fabs(look) > 20.0 ? look : away) < 0.0 ? -1.0 : 1.0;
		}
		return away * Rounds < 0.0 ? away + 360.0 * Rounds : away;
	}
	/** The fastest in cm/s that the model is asked to run. */
	static constexpr double Brisk = 400.0;
	/** As many as the model makes, see Bricks::Between, or he would have to go faster than he does. How many frames lie between how he is and what he is to reach. Hurrying up a stair he has to know sooner, standing one answer lasts long, and walking it has to last for a whole step. */
	int Leads() const { return Steepens || Ducks || Halted ? 17 : Waiting ? 53 : Strolls ? 37 : 29; }
	static constexpr int ByCapture = 3;
	const Takes& Reel(int number) const { return number == ByCapture ? *Caught : number > 0 ? Reels[number - 1] : *All; }
	/** Whether he moves as somebody did who was captured. */
	bool Real() const { return Plays == ByCapture; }
	void Drop()
	{
		if (Asked >= 0 && Model && !Answer)
		{
			Model->Forget(Asked);
		}
		Answer.reset();
		Asked = -1;
	}

	void Begin(const MoverInput& in)
	{
		At = -1.0;
		Goes = -1.0;
		Plays = GoesOn = 0;
		Drop();
		Yaw = in.FaceDeg;
		Since = 1e9;
		Changed = true;
		Slope = Stairs = Climbs = Lacks = Raised = 0.0;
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
		if (in.Over)
		{
			const bool begins = !Vaults;
			Before = in.Velocity;
			Pushing = {};
			Vaults = Changed = true;
			if (Model && Alone <= 0.0 && At >= 0.0 && SearchOver(in, *in.Over, yaw, begins))
			{
				return;
			}
			if (begins || Over != ByTake)
			{
				Drop();
				Goes = in.Over->Frame();
				GoesOn = 0;
				Over = ByTake;
			}
			return;
		}
		Vaults = false;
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
			wish.YawDeg[i] = Round(in, yaw) * (1.0 - std::exp(-(i + 1) / 3.0 / Lerp(.4, .22, Ramp(std::hypot(in.Velocity.x, in.Velocity.y), 30, 140))));
		}
		Pushing = (in.Velocity - Before) * (1.0 / dt);
		Before = in.Velocity;
		for (int i = 0; i < 3; ++i)
		{
			Soon[i] = {wish.At[i], wish.YawDeg[i]};
		}
		const double speed = std::hypot(in.Velocity.x, in.Velocity.y);
		const int limps = in.Limps < 0 ? Takes::LimpsLeft : Takes::LimpsRight;
		wish.Needs = in.Low ? Takes::Crouched : in.Limps && All->Has(limps) ? limps : in.Carry <= .5 && speed <= 260.0 ? Takes::Aimed : in.Alert ? Takes::Wary : Takes::Carried;
		// On a stair he bends and steps in another way.
		OnStair = std::fabs(Slope) > (OnStair ? .1 : .2) && speed > 30.0;
		if (OnStair && !in.Low && !in.Limps)
		{
			const bool aims = wish.Needs == Takes::Aimed;
			const int stair = Slope > 0.0 ? (aims ? Takes::ClimbsAimed : Takes::Climbs) : aims ? Takes::DescendsAimed : Takes::Descends;
			wish.Needs = All->Has(stair) ? stair : wish.Needs;
		}
		if (!All->Has(wish.Needs))
		{
			wish.Needs = Takes::Aimed | Takes::Carried;
		}
		const bool newly = Changed || Length(in.Wants - Wanted) > 60.0;
		if (Caught && At >= 0.0 && SearchCaptures(in, wish, newly, dt))
		{
			return;
		}
		if (Model && Hurry > 1.01)
		{
			const Takes::Wish real = wish;
			for (int i = 0; i < 3; ++i)
			{
				const double t = (i + 1) / Hurry;
				const int part = std::min(static_cast<int>(t), 2);
				const Vec3 from = part > 0 ? real.At[part - 1] : Vec3{};
				const double yawed = part > 0 ? real.YawDeg[part - 1] : 0.0;
				wish.At[i] = from + (real.At[part] - from) * (t - part);
				wish.YawDeg[i] = yawed + Wrap(real.YawDeg[part] - yawed) * (t - part);
			}
		}
		const bool news = Changed || wish.Needs != Needs || Length(in.Wants - Wanted) > 60.0 || std::fabs(Wrap(in.FaceDeg - Faced)) > 25.0;
		Since += dt;
		const Takes& now = Reel(Plays);
		const bool ends = At < 0.0 || At > now.Of(At).End() - 4;
		const bool nowhere = Length(wish.At[2]) < 8.0;
		if (Model && Alone <= 0.0 && At >= 0.0)
		{
			Waiting = nowhere && std::fabs(wish.YawDeg[2]) < 12.0 && !Real(); // who just came to a stop puts his feet right soon
			Halted = nowhere && Real();
			SearchMade(in, wish, news);
			return;
		}
		const bool rests = At >= 0.0 && (now.Of(At).Is & Takes::Resting) != 0;
		if (!ends && !news && nowhere && rests && std::fabs(wish.YawDeg[2]) < 12.0)
		{
			return; // he stands well
		}
		if (!ends && !news && speed < 30.0 && Length(in.Wants) < 1.0)
		{
			// A turn on the spot that has begun goes on to its end.
			const double misses = Wrap(in.FaceDeg - yaw), turns = now.Turns(At);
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
		const int best = All->Best(wish, now, At, cost, stays);
		if (best < 0 || (cost > stays * .8 - .15 && !ends) || (Plays == 0 && At >= 0.0 && !ends && &All->Of(best) == &All->Of(At) && std::fabs(best - At) < 9.0))
		{
			Changed = false;
			return;
		}
		Goes = best;
		GoesOn = 0;
		Changed = false;
	}

	/**
	 * What people were captured doing he does as they did: setting off, running, coming to a stop. The way he goes is the game's, so it is
	 * only looked for the moment that fits, and Play has it as fast and its steps as long as he needs them. False if they know nothing of it.
	 */
	bool SearchCaptures(const MoverInput& in, Takes::Wish wish, bool news, double dt)
	{
		const double speed = std::hypot(in.Velocity.x, in.Velocity.y), wants = std::hypot(in.Wants.x, in.Wants.y);
		// Nobody turned right round in the middle of a run: there the model has him.
		const bool back = speed > 60.0 && wants > 1.0 && Dot(in.Velocity, in.Wants) < -.1 * speed * wants;
		const bool can = !in.Low && in.Limps == 0 && !OnStair && (!Steps.On() || Steps.Behind()) && (Real() || speed > 80.0 || !Steps.Near()) && std::fabs(Slope) < .1 && in.Polish.Feet;
		const bool walked = Real() && (Caught->Of(At).Is & Takes::Aimed) != 0, ran = Real() && !walked;
		const double run = ran ? 150.0 : 230.0;
		const bool runs = !back && in.Aim < .3 && (wants > run || (speed > run && (ran || wants < 1.0)));
		Halts = ran && back && speed > 220.0 && can; // he brakes first and turns after that
		const bool stops = ran && (wants < 1.0 || Halts);
		Sets = wants > 20.0 ? Sets + dt : 0.0; // a run too begins with a slow moment
		// Nobody was captured stepping calmly to the side away from his gun hand.
		const Vec3 goes = Yawed(wants > 20.0 ? in.Wants : in.Velocity, -Turned);
		const bool aside = goes.y < (walked ? -.85 : -.75) * std::hypot(goes.x, goes.y) && std::hypot(goes.x, goes.y) > 15.0;
		// Ready to shoot he walks as somebody who was captured with his hands on a rifle.
		const bool walks = !runs && !stops && (wish.Needs & (Takes::Aimed | Takes::Wary)) != 0 && Caught->Has(Takes::Aimed) && !aside && std::max(speed, wants) < 260.0 && (wants > 20.0 ? Sets > .06 || walked : walked && !Model); // nobody was captured coming to a stand from every walk, so that is the model's
		StoodFor = speed < 8.0 && wants < 1.0 ? StoodFor + dt : 0.0;
		const bool turns = speed < 30.0 && wants < 1.0 && std::fabs(Wrap(in.FaceDeg - Turned)) > 20.0; // on the spot
		if (!can || !(runs || stops || walks) || turns || StoodFor > (walked ? .05 : .5))
		{
			return false;
		}
		if (Halts)
		{
			const Vec3 way = Yawed({in.Velocity.x, in.Velocity.y, 0}, -Turned);
			for (int i = 0; i < 3; ++i)
			{
				wish.At[i] = way * std::min((i + 1) / 3.0 * .7, .45);
				wish.YawDeg[i] = 0.0;
			}
		}
		Drop();
		const double end = Reel(Plays).Of(At).End();
		const bool ends = At > end - 5.0;
		Since += dt;
		if (Real() && !ends && Since < (news ? .0 : .1))
		{
			return true;
		}
		if (Real() && !news && !ends && stops)
		{
			return true; // a stop that has begun goes on to its end
		}
		Since = 0.0;
		// They ran a little slower than he does.
		const double slower = 1.0 / Clamp(std::max(speed, wants) / (walks ? Strolled : Sprinted), 1.0, 1.5);
		for (Vec3& at : wish.At)
		{
			at = at * slower;
		}
		// Who just runs on goes on in the same even steps.
		const double later = std::hypot(wish.At[2].x - wish.At[1].x, wish.At[2].y - wish.At[1].y) * 3.0;
		const bool even = !walks && speed > 250.0 && std::fabs(later / slower - speed) < 50.0 && std::fabs(wish.At[2].y) < .12 * std::fabs(wish.At[2].x) && std::fabs(wish.YawDeg[2]) < 15.0;
		wish.Needs = walks ? Takes::Aimed : even && Caught->Has(Takes::Steady) ? Takes::Steady : Takes::Carried;
		double cost = 0.0, stays = 0.0;
		Vec3 feet[4];
		if (Steps.On())
		{
			// Behind a stair his feet are where his own steps have them.
			for (int i = 0; i < 2; ++i)
			{
				feet[i] = Yawed(Flat(Feet[i].Shown - in.Position), -Turned) + Vec3{0, 0, Feet[i].Shown.z - in.Position.z};
				feet[i + 2] = Yawed(Flat(Feet[i].Goes - in.Velocity), -Turned) + Vec3{0, 0, Feet[i].Goes.z};
			}
			wish.Feet = feet;
		}
		const int best = Caught->Best(wish, Reel(Plays), At, cost, stays);
		Wanted = in.Wants;
		Faced = in.FaceDeg;
		Needs = Takes::Carried | Takes::Wary; // so that whoever has him next looks at once
		Changed = false;
		if (best < 0)
		{
			return Real() && !ends;
		}
		if (Steps.Behind(.0) && !Steps.Behind(1.5))
		{
			// Behind a stair he goes on by his own steps until the boot that stands also stands in what was captured.
			for (int i = 0; i < 2; ++i)
			{
				const int next = std::min(best + 2, Caught->Size() - 1);
				const Vec3 off = Caught->Ball(next, i) - feet[i];
				const double along = Dot(Flat(off), Normalized(Yawed(Flat(in.Velocity), -Turned)));
				// The one that stands is about where theirs stood, and the other one need not come back.
				if (Feet[i].Holds ? Caught->Raw(next).Pose.Stands[i] < .5 || std::fabs(along) > 24.0 : off.z > 6.0 || off.z < -9.0 || along < -12.0)
				{
					return false;
				}
			}
		}
		if (Real() && !ends && (cost > stays * .7 - .3 || (&Caught->Of(best) == &Caught->Of(At) && std::fabs(best - At) < 9.0)))
		{
			return true;
		}
		Goes = best;
		GoesOn = ByCapture;
		Steps.Stop();
		return true;
	}

	/**
	 * Over a wall the model takes him from the run to the pose with his hand on the wall, and from there to the first step behind it. Both
	 * poses are the take's, and so is the time between them. False if its answer does not come before he jumps.
	 */
	bool SearchOver(const MoverInput& in, const Vaulting& over, double yaw, bool begins)
	{
		const double now = over.Frame();
		if (begins)
		{
			Drop();
			Over = Comes;
		}
		if (Over == ByTake)
		{
			return false;
		}
		if (Asked >= 0 && Over != Lands)
		{
			Waits += Answer ? 0.0 : LastDt;
			Answer = Answer ? Answer : Model->Answered(Asked);
			if (Answer && now >= OverNext - 2.0)
			{
				const std::shared_ptr<const BrickAnswer> answer = Answer;
				Answer.reset();
				Asked = -1;
				if (!SpliceOver(*answer, over))
				{
					return false;
				}
				OverFrom = OverNext;
				Goes = 3.0 + now - OverFrom;
				Over = Over == Comes ? Props : Lands;
				if (Over == Props)
				{
					AskOver(in, over, yaw, OverFrom + Reel(GoesOn).Size() - 4, Reel(GoesOn).Size() - 1, GoesOn);
				}
				return true;
			}
		}
		else if (Over == Comes)
		{
			const double soon = Waited + .02;
			if (over.HandOn() - static_cast<int>(now + soon * over.Rate()) - 1 < Bricks::Between(Bricks::LeastTokens) - 4)
			{
				return false; // so near that his hand is on the wall before anything made for him could bring it there
			}
			AskOver(in, over, yaw, static_cast<int>(now + soon * over.Rate()) + 1, std::min(static_cast<int>(At + soon * Takes::Rate * Paced) + 1, Reel(Plays).Of(At).End() - 1), Plays);
		}
		else if (Over == Lands && Asked < 0 && At > Reel(Plays).Size() - 14)
		{
			// And how he goes on behind it.
			Takes::Wish wish;
			for (int i = 0; i < 3; ++i)
			{
				wish.At[i] = Yawed({in.Velocity.x, in.Velocity.y, 0}, -yaw) * ((i + 1) / 3.0);
			}
			wish.Needs = in.Alert ? Takes::Wary : Takes::Carried;
			double cost = 0.0, stays = 0.0;
			const int best = All->Best(wish, Reel(Plays), At, cost, stays);
			Needs = wish.Needs;
			Waits = 0.0;
			if (best >= 0)
			{
				AskFor(wish, best, 3 + over.Last() - OverFrom);
			}
		}
		// In the air without anything made for it he goes by the take.
		return Over == Lands || (Over == Comes ? !over.InAir() : At < Reel(Plays).Size() - 1.5 || Goes >= 0.0);
	}
	/** Has him brought from that frame of a reel, where the take is at frame `starts`, to the next pose of the take. */
	void AskOver(const MoverInput& in, const Vaulting& over, double yaw, int starts, int from, int reel)
	{
		RootedPose poses[BrickAsk::Poses];
		const Takes& now = Reel(reel);
		Behind(now, from, reel > 0 ? Slopes[reel - 1] : 0.0, poses);
		const int tokens = std::max((over.HandOn() - starts + 9) / 4, Bricks::LeastTokens), ends = starts + Bricks::Between(tokens);
		// The way over the wall, seen from how he will face then.
		OverYaw = Over == Comes ? Wrap(in.FaceDeg - yaw) : 0.0;
		for (int i = 0; i < 4; ++i)
		{
			RootedPose& pose = poses[4 + i];
			const int frame = std::min(ends + i, All->Of(starts).End() - 1);
			pose.Pose = All->Raw(frame).Pose;
			pose.YawDeg = OverYaw;
			pose.At = Yawed({over.Between(starts, frame), 0, 0}, OverYaw);
		}
		Question.emplace(*All, poses);
		Asked = Model->Ask(Pressing(tokens, 0.0)); // a wall does not wait
		OverNext = starts;
		Waits = 0.0;
	}
	bool SpliceOver(const BrickAnswer& answer, const Vaulting& over)
	{
		const std::vector<RootedPose> made = Question->Movement(answer);
		if (made.size() < 20)
		{
			return false;
		}
		std::vector<Takes::Frame> frames(made.size());
		for (size_t i = 0; i < made.size(); ++i)
		{
			// The game brings him over as fast as the take. Where the model is a little ahead or behind, his body is.
			const double goes = over.Between(OverNext, OverNext + static_cast<double>(i) - 3.0);
			const Vec3 off = i < 3 ? Vec3{} : Yawed(made[i].At - Yawed({goes, 0, 0}, OverYaw), -made[i].YawDeg);
			frames[i].Pose = made[i].Pose;
			// The model does not know how high the wall is, and jumps too late. The take knows.
			const double jumps = i < 3 ? 0.0 : (All->Raw(std::min(OverNext + static_cast<int>(i) - 3, All->Of(OverNext).End() - 1)).Pose.Hips.z - made[i].Pose.Hips.z) * Smooth(Ramp(static_cast<double>(i), 3, 15));
			frames[i].Pose.Hips += off + Vec3{0, 0, jumps};
			frames[i].Pose.Gun += off + Vec3{0, 0, jumps};
			frames[i].Step = {over.Between(OverNext + static_cast<double>(i) - 3.0, OverNext + static_cast<double>(i) - 2.0), 0, 0};
			frames[i].Yaw = i + 1 < made.size() ? Wrap(made[i + 1].YawDeg - made[i].YawDeg) : 0.0;
		}
		if (Smooths)
		{
			Calm(frames);
		}
		const int next = Plays == 1 ? 2 : 1;
		Reels[next - 1].Make(*All, frames, Takes::Carried);
		Slopes[next - 1] = 0.0;
		Hurries[next - 1] = 1.0;
		Leant = High = 0.0;
		GoesOn = next;
		return true;
	}

	/** The same for somebody whom the model moves, whatever he does. What it made last goes on until the next is there. */
	void SearchMade(const MoverInput& in, const Takes::Wish& wish, bool news)
	{
		const double left = Plays > 0 ? Reel(Plays).Of(At).End() - 4 - At : 0.0;
		if (Asked >= 0 && news && ((wish.Needs ^ Needs) & Takes::Crouched) != 0)
		{
			Drop(); // he does not wait for what he no longer wants
		}
		if (Asked >= 0)
		{
			Waits += Answer ? 0.0 : LastDt;
			Answer = Answer ? Answer : Model->Answered(Asked);
			if (Answer ? At < AskedFrom - 2.0 && left > 0.0 : Waits < 1.5)
			{
				return; // not made yet, or it begins where he is not yet
			}
			if (Answer)
			{
				Waited += (std::min(Waits, .25) - Waited) * (Waits > Waited ? .5 : .1);
				const std::shared_ptr<const BrickAnswer> answer = Answer;
				Answer.reset();
				Asked = -1;
				if (answer->Tokens == 0)
				{
					Refused = true; // somebody else needed it more
					return;
				}
				if (Splice(*answer, Fails > 1 || left <= 0.0))
				{
					Fails = 0;
					return;
				}
			}
			++Fails;
			Drop();
		}
		// As NVIDIA uses the model: what it made is played nearly to its end, and only then it is asked how he goes on.
		else if (!news && !Changed && Plays > 0 && (Steepens ? Since < .1 && left > 0.0 : left > (Strolls ? 7.0 : 10.0) + Waited * Takes::Rate * Paced))
		{
			return;
		}
		else if (Since < (Changed ? .0 : Refused ? .05 : .1))
		{
			return;
		}
		Since = 0.0;
		Needs = wish.Needs;
		Wanted = in.Wants;
		Faced = in.FaceDeg;
		double cost = 0.0, stays = 0.0;
		const int best = All->Best(wish, Reel(Plays), At, cost, stays);
		// Down and up again he goes quickly.
		Ducks = best >= 0 && ((All->Of(best).Is ^ Reel(Plays).Of(At).Is) & Takes::Crouched) != 0;
		Changed = !(best >= 0 && AskFor(wish, best));
		AskedHurry = Ducks ? 1.5 : AskedHurry;
		Ducks = false;
	}

	/** The four poses up to that frame. The last is the middle of everything. */
	static void Behind(const Takes& now, int from, double slope, RootedPose (&poses)[BrickAsk::Poses])
	{
		const int first = now.Of(from).First;
		for (int i = 3, frame = from; i >= 0; --i)
		{
			RootedPose& pose = poses[i];
			pose.Pose = now.Raw(frame).Pose;
			const int before = std::max(frame - 1, first);
			if (i > 0 && before < frame)
			{
				const Takes::Frame& step = now.Raw(before);
				RootedPose& past = poses[i - 1];
				past.YawDeg = pose.YawDeg - step.Yaw;
				past.At = pose.At - Yawed({step.Step.x, step.Step.y, 0}, past.YawDeg);
				past.At.z = pose.At.z - slope * std::hypot(step.Step.x, step.Step.y);
			}
			else if (i > 0)
			{
				poses[i - 1] = pose;
			}
			frame = before;
		}
	}
	BrickAsk Pressing(int tokens, double within)
	{
		BrickAsk ask = Question->Question(tokens, tokens);
		ask.Within = within;
		ask.Seen = Watched;
		return ask;
	}
	/** Has the way made from how he is in a moment to that frame of the takes and a little further on. */
	bool AskFor(const Takes::Wish& wish, int best, int least = 0)
	{
		const Takes& now = Reel(Plays);
		const Takes::Clip &clip = now.Of(At), &to = All->Of(best);
		// The answer takes a moment. What it makes begins where he will be when it comes.
		const double soon = Waited * Takes::Rate * Paced;
		const int from = std::min(std::max(static_cast<int>(At + soon) + 1, least), clip.End() - 1);
		RootedPose poses[BrickAsk::Poses];
		Behind(now, from, Plays > 0 ? Slopes[Plays - 1] : 0.0, poses);
		// Where he will be, on the way through where he should be after 1/3, 2/3 and 1 second.
		const auto after = [&wish](double seconds)
		{
			const double t = 3.0 * seconds;
			const int part = std::min(static_cast<int>(t), 2);
			const Vec3 a = part > 0 ? wish.At[part - 1] : Vec3{};
			const double yaw = part > 0 ? wish.YawDeg[part - 1] : 0.0;
			RootedPose out;
			out.At = a + (wish.At[part] - a) * (t - part);
			out.YawDeg = yaw + Wrap(wish.YawDeg[part] - yaw) * (t - part);
			return out;
		};
		const double starts = (from - At) / Takes::Rate;
		const RootedPose begin = after(starts);
		RootedPose there = after(starts + Leads() / Takes::Rate);
		there.At = Yawed(there.At - begin.At, -begin.YawDeg);
		there.YawDeg = Wrap(there.YawDeg - begin.YawDeg);
		const double far = std::hypot(there.At.x, there.At.y), climbs = far > 20.0 ? Clamp(Rises / far, 0.0, std::min(std::max(Slope, 0.0) + .35, .8)) : 0.0; // down a stair the model likes to crouch or to roll, so that is made as on flat ground
		there.At.z = climbs * far;
		const Vec3 way = far > 20.0 ? there.At * (1.0 / far) : Vec3{};
		for (int i = 0, frame = std::min(best + Leads(), to.End() - 4); i < 4; ++i, ++frame)
		{
			const Takes::Frame& raw = All->Raw(frame);
			// As fast as he goes, which is not just what the take does.
			const double wants = std::hypot(wish.At[2].x - wish.At[1].x, wish.At[2].y - wish.At[1].y) * 3.0 / Takes::Rate, has = std::hypot(raw.Step.x, raw.Step.y);
			const double scale = climbs < .02 && std::fabs(Slope) < .1 && wants > .5 && has > .5 ? Clamp(wants / has, .5, 2.0) : 1.0;
			poses[4 + i] = there;
			poses[4 + i].Pose = Climbing(raw.Pose, Yawed({way.x, way.y, 0}, -there.YawDeg), climbs);
			there.At += Yawed(Vec3{raw.Step.x, raw.Step.y, 0} * scale, there.YawDeg);
			there.At.z += climbs * std::hypot(raw.Step.x, raw.Step.y);
			there.YawDeg += raw.Yaw;
		}
		// How far his neck is before his hips there and how high they are, which the model does not keep.
		AskedLean = AskedHigh = 0.0;
		constexpr int Looked = 16;
		for (int i = 0; i < Looked; ++i)
		{
			Vec3 joints[TakeJoints::Count];
			All->Joints(All->Raw(std::min(best + i, to.End() - 1)).Pose, joints);
			AskedLean += (joints[TakeJoints::Neck1].x - joints[TakeJoints::Hip].x) / Looked;
			AskedHigh += joints[TakeJoints::Hip].z / Looked;
		}
		Bends = 1.0;
		for (const RootedPose& pose : poses)
		{
			Bends = std::min(Bends, (pose.Pose.Turns[TakeJoints::Spine2] * Vec3{0, 0, 1}).z);
		}
		Question.emplace(*All, poses);
		const int tokens = (Leads() + 7) / 4;
		Asked = Model->Ask(Pressing(tokens, Plays > 0 && !Changed ? std::max(clip.End() - 4 - At, 0.0) / (Takes::Rate * Paced) : 0.0));
		AskedFrom = from;
		Waits = 0.0;
		AskedSlope = climbs;
		AskedHurry = Hurry;
		AskedIs = Waiting ? to.Is : to.Is & ~Takes::Resting;
		Refused = Asked < 0;
		return !Refused;
	}
	/** A pose of flat ground on a slope: each foot is as high over it as before. */
	TakePose Climbing(TakePose pose, const Vec3& way, double slope) const
	{
		using namespace TakeJoints;
		if (std::fabs(slope) < .02)
		{
			return pose;
		}
		Vec3 joints[Count];
		All->Joints(pose, joints);
		for (const int hip : {static_cast<int>(LeftThigh), static_cast<int>(RightThigh)})
		{
			const Vec3 goal = joints[hip + 2] + Vec3{0, 0, slope * Dot(joints[hip + 3] - pose.Hips, way)};
			Vec3 knee, ankle;
			Reach(pose, joints, hip, goal, knee, ankle);
		}
		return pose;
	}
	/** Turns thigh and shin so that the ankle comes there, or as near as it goes. Returns where the knee goes out to. */
	Vec3 Reach(TakePose& pose, const Vec3* joints, int hip, const Vec3& goal, Vec3& middle, Vec3& end, Vec3* sticks = nullptr, double swings = 0.0) const
	{
		const int knee = hip + 1, ankle = hip + 2;
		const double a = Length(All->Place(knee) - All->Place(hip)), b = Length(All->Place(ankle) - All->Place(knee));
		const Vec3 from = joints[hip], reach = goal - from;
		// A leg nears its full length without a snap in the knee.
		const double most = (a + b) * .9992, soft = most * .975, wants = std::max(Length(reach), 26.0);
		const double far = wants > soft ? soft + (most - soft) * (1.0 - std::exp(-(wants - soft) / (most - soft))) : wants;
		// The knee points where it does in the take, seen along the leg.
		const Vec3 along = Normalized(reach), was = Normalized(joints[ankle] - from), front = joints[knee] - from + pose.Turns[hip] * Vec3{1.5, 0, 0};
		Vec3 out = Turning::Between(was, along) * Normalized(front - was * Dot(front, was));
		if (sticks)
		{
			// With the heel up at the seat a knee has no clear side. It does not jump from one to the other.
			const Vec3 last = *sticks - along * Dot(*sticks, along);
			if (Length(last) > .2)
			{
				const Turning over = Turning::Between(Normalized(last), out);
				const double angle = 2.0 * std::acos(Clamp(std::fabs(over.W), 0.0, 1.0));
				out = angle > swings ? over.Share(swings / angle) * Normalized(last) : out;
			}
			*sticks = out;
		}
		const double x = Clamp((a * a - b * b + far * far) / (2.0 * far), -a, a);
		middle = from + along * x + out * std::sqrt(std::max(a * a - x * x, 0.0));
		end = from + along * far;
		pose.Turns[hip] = Turning::Between(joints[knee] - from, middle - from) * pose.Turns[hip];
		const Vec3 lower = pose.Turns[knee] * (All->Place(ankle) - All->Place(knee));
		pose.Turns[knee] = Turning::Between(lower, end - middle) * pose.Turns[knee];
		return out;
	}
	/** Takes out of a movement what no body does: to and fro within a tenth of a second. Its ends stay. */
	static void Calm(std::vector<Takes::Frame>& frames)
	{
		const std::vector<Takes::Frame> was = frames;
		const int size = static_cast<int>(was.size());
		constexpr double Weights[4] = {.32, .24, .08, .02};
		for (int i = 1; i < size - 1; ++i)
		{
			Takes::Frame& frame = frames[static_cast<size_t>(i)];
			const TakePose& own = was[static_cast<size_t>(i)].Pose;
			const int reach = std::min({3, i, size - 1 - i});
			double all = 0.0;
			Vec3 hips, gun, turned, turns[TakeJoints::Count];
			for (int k = -reach; k <= reach; ++k)
			{
				const TakePose& other = was[static_cast<size_t>(i + k)].Pose;
				const double weight = Weights[std::abs(k)];
				all += weight;
				hips += other.Hips * weight;
				gun += other.Gun * weight;
				turned += (other.GunTurn * own.GunTurn.Back()).Vector() * weight;
				for (int joint = 0; joint < TakeJoints::Count; ++joint)
				{
					turns[joint] += (other.Turns[joint] * own.Turns[joint].Back()).Vector() * weight;
				}
			}
			frame.Pose.Hips = hips * (1.0 / all);
			frame.Pose.Gun = gun * (1.0 / all);
			frame.Pose.GunTurn = (Turning::Of(turned * (1.0 / all)) * own.GunTurn).Unit();
			for (int joint = 0; joint < TakeJoints::Count; ++joint)
			{
				frame.Pose.Turns[joint] = (Turning::Of(turns[joint] * (1.0 / all)) * own.Turns[joint]).Unit();
			}
		}
	}
	/** Goes over to what the model made. */
	bool Splice(const BrickAnswer& answer, bool any)
	{
		const std::vector<RootedPose> made = Question->Movement(answer);
		if (made.size() < 20 || (Question->Off(made) > 60.0 && !any))
		{
			return false;
		}
		std::vector<Takes::Frame> frames(made.size());
		std::vector<double> floats(made.size());
		std::vector<std::array<double, 2>> highs(made.size());
		const Vec3 whole = made.back().At - made[3].At;
		const double length = std::hypot(whole.x, whole.y);
		double height = 0.0;
		for (size_t i = 0; i < made.size(); ++i)
		{
			Takes::Frame& frame = frames[i];
			frame.Pose = made[i].Pose;
			frame.Pose.Hips.z -= i > 3 ? height : 0.0;
			frame.Pose.Gun.z -= i > 3 ? height : 0.0;
			// How far the lower foot is over or under the ground, or the slope.
			const Vec3 uphill = length > 20.0 ? Yawed({whole.x / length, whole.y / length, 0}, -made[i].YawDeg) : Vec3{};
			Vec3 joints[TakeJoints::Count];
			All->Joints(frame.Pose, joints);
			const double slope = i > 3 ? AskedSlope : Plays > 0 ? Slopes[Plays - 1] : 0.0;
			const auto over = [&](int toes) { return joints[toes].z - 5.0 - slope * Dot(joints[toes] - frame.Pose.Hips, uphill); };
			highs[i] = {over(TakeJoints::LeftToes), over(TakeJoints::RightToes)};
			floats[i] = std::min(highs[i][0], highs[i][1]);
			if (i + 1 < made.size())
			{
				const Vec3 step = made[i + 1].At - made[i].At;
				frame.Step = Yawed({step.x, step.y, 0}, -made[i].YawDeg);
				frame.Yaw = Wrap(made[i + 1].YawDeg - made[i].YawDeg);
				height += i >= 3 ? AskedSlope * std::hypot(step.x, step.y) : 0.0;
			}
			else
			{
				frame.Step = frames[i - 1].Step;
				frame.Yaw = frames[i - 1].Yaw;
			}
		}
		// Nobody throws a foot up to his back, least of all when he walks.
		const double most = std::min(38.0 + .11 * length * Takes::Rate / static_cast<double>(made.size() - 4) + (AskedSlope > .1 ? 15.0 : 0.0), 64.0);
		for (const auto& high : highs)
		{
			if (std::max(high[0], high[1]) > most && !any)
			{
				return false;
			}
		}
		// And nobody bends down so far while he goes.
		for (const RootedPose& pose : made)
		{
			if ((pose.Pose.Turns[TakeJoints::Spine2] * Vec3{0, 0, 1}).z < std::min(.4, Bends - .15) && !any)
			{
				return false;
			}
		}
		// A foot stands where it hardly moves and is near the ground. On a slope the model lets it glide a little.
		const double going = length * Takes::Rate / static_cast<double>(made.size() - 4);
		const double quiet = std::max(70.0 + 100.0 * std::min(std::fabs(AskedSlope), .6), .33 * going);
		for (int side = 0; side < 2; ++side)
		{
			const int toes = side == 0 ? TakeJoints::LeftToes : TakeJoints::RightToes;
			for (size_t i = 3; i < made.size(); ++i)
			{
				const size_t a = std::max<size_t>(i, 4) - 1, b = std::min(i + 1, made.size() - 1);
				const auto place = [&](size_t k)
				{
					Vec3 joints[TakeJoints::Count];
					All->Joints(made[k].Pose, joints);
					return made[k].At + Yawed(joints[toes], made[k].YawDeg);
				};
				double lowest = 1e9; // of this step
				for (size_t k = std::max<size_t>(i, 11) - 8; k < std::min(i + 9, made.size()); ++k)
				{
					lowest = std::min(lowest, highs[k][side]);
				}
				const double speed = Length(place(b) - place(a)) * Takes::Rate / static_cast<double>(b - a);
				frames[i].Pose.Stands[side] = speed < quiet && highs[i][side] < 14.0 && highs[i][side] < lowest + 5.0 ? 1.0 : 0.0;
			}
		}
		// Who walks always has one foot on the ground: of two that seem to be in the air, the one that moves least and is lowest.
		if (going < 260.0)
		{
			const auto moves = [&](size_t i, size_t side)
			{
				const size_t a = std::max<size_t>(i, 5) - 2, b = std::min(i + 2, made.size() - 1);
				const auto place = [&](size_t k)
				{
					Vec3 joints[TakeJoints::Count];
					All->Joints(made[k].Pose, joints);
					return made[k].At + Yawed(joints[side == 0 ? TakeJoints::LeftToes : TakeJoints::RightToes], made[k].YawDeg);
				};
				return Length(place(b) - place(a)) * Takes::Rate / static_cast<double>(b - a) + 6.0 * std::max(highs[i][side], 0.0);
			};
			for (size_t i = 3; i < made.size(); ++i)
			{
				double(&stands)[2] = frames[i].Pose.Stands;
				if (stands[0] < .5 && stands[1] < .5)
				{
					stands[moves(i, 0) < moves(i, 1) ? 0 : 1] = 1.0;
				}
			}
		}
		for (int side = 0; side < 2; ++side)
		{
			// No foot comes down or up for a moment only.
			for (const double state : {0.0, 1.0})
			{
				for (size_t i = 4; i < frames.size();)
				{
					size_t k = i;
					while (k < frames.size() && frames[k].Pose.Stands[side] == state)
					{
						++k;
					}
					if (k > i && k - i < (going > 260.0 ? 3 : 4) && k < frames.size() && frames[i - 1].Pose.Stands[side] != state)
					{
						for (size_t n = i; n < k; ++n)
						{
							frames[n].Pose.Stands[side] = 1.0 - state;
						}
					}
					i = std::max(k, i + 1);
				}
			}
		}
		// The model likes to float up a stair, or to sink into it. He may only leave the ground as in a run.
		for (int i = 0, size = static_cast<int>(made.size()); i < size; ++i)
		{
			double sum = 0.0, all = 0.0;
			for (int k = std::max(i - 6, 0); k <= std::min(i + 6, size - 1); ++k)
			{
				const double weight = std::exp(-(k - i) * (k - i) / 14.0);
				sum += floats[static_cast<size_t>(k)] * weight;
				all += weight;
			}
			const double off = sum / all, wrong = off - Clamp(off, -1.0, 4.0);
			TakePose& pose = frames[static_cast<size_t>(i)].Pose;
			pose.Hips.z -= wrong;
			pose.Gun.z -= wrong;
		}
		if (Smooths)
		{
			Calm(frames);
		}
		const int next = Plays == 1 ? 2 : 1;
		Reels[next - 1].Make(*All, frames, AskedIs);
		Slopes[next - 1] = AskedSlope;
		Leant = AskedLean;
		High = AskedHigh;
		Hurries[next - 1] = AskedHurry;
		Goes = 3.0 + Clamp(At - AskedFrom, -3.0, 9.0);
		GoesOn = next;
		return true;
	}

	void Play(const MoverInput& in, double yaw, double dt)
	{
		if (Goes >= 0.0)
		{
			const TakePose to = Reel(GoesOn).At(Goes), soon = Reel(GoesOn).At(Goes + 1.0);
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
			Plays = GoesOn;
			Goes = -1.0;
		}
		// He may be a little slower or faster than the one in the take: that goes half into the pace and half into the length of the steps.
		double turns = 0.0;
		const Vec3 going = Reel(Plays).Going(At, turns);
		const double real = std::hypot(in.Velocity.x, in.Velocity.y), theirs = std::hypot(going.x, going.y);
		const double ratio = theirs > 45.0 && real > 45.0 ? Clamp(real / theirs, .6, 1.6) : 1.0;
		Ratio += (ratio - Ratio) * (1.0 - std::exp(-dt / .1));
		// On a stair the steps are short and quick.
		const double steep = Ramp(std::fabs(Slope), .15, .55) * (Plays > 0 && Slopes[Plays - 1] > .1 ? 0.0 : 1.0), hurry = Plays > 0 ? Hurries[Plays - 1] : 1.0;
		Ratio = in.Over ? 1.0 : Ratio;
		double pace = Clamp(std::sqrt(Ratio * hurry) * (1.0 + .3 * steep), .85, 1.2 * hurry + .35 * steep);
		if (Real())
		{
			// As long as a boot stands he goes over it just as fast as they did over theirs, seen in lengths of their steps.
			double around = 0.0;
			for (int i = -6; i <= 6; ++i)
			{
				double unused = 0.0;
				const Vec3 step = Caught->Going(At + i, unused);
				around += std::hypot(step.x, step.y) / 13.0;
			}
			const double longer = around > 60.0 && real > 60.0 ? Clamp(std::sqrt(real / around), .75, 1.2) : 1.0;
			Long += (longer - Long) * (1.0 - std::exp(-dt / .12));
			const double exact = real / std::max(theirs * Long, 1.0);
			pace = Lerp(1.0, Clamp(exact, .5, 1.7), Ramp(std::min(theirs, real), 15, 60));
			Paced = pace;
		}
		else
		{
			Paced = pace;
			Long = Clamp(Ratio / pace, .6, 1.45);
		}
		const Vec3 way = Yawed(in.Velocity, -yaw);
		Along = real > 20.0 ? Normalized(Vec3{way.x, way.y, 0}) : Along;
		At = in.Over && Over == ByTake ? in.Over->Frame() : in.Over && Over != Comes ? std::min(3.0 + in.Over->Frame() - OverFrom, Reel(Plays).Size() - 1.01) : std::min(At + dt * Takes::Rate * pace, Reel(Plays).Of(At).End() - 1.01);

		Then = Now;
		LastDt = dt;
		Now = Reel(Plays).At(At);
		if (!in.Polish.Joins)
		{
			std::fill(Rests, Rests + RestCount, Rest{});
		}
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
		Turned += Clamp((Halts && Real() ? 0.0 : Round(in, Turned)) * (1.0 - std::exp(-dt / (in.Over ? .06 : Lerp(3.0, .16, Ramp(real, 30, 140))))), -480.0 * dt, 480.0 * dt);
		const double look = Wrap(in.YawDeg - Turned);
		Turned += look - Clamp(look, -75.0, 75.0); // nobody twists further
	}

	struct Root { Vec3 At; double YawDeg = 0.0; };
	/** Where his root will be by then, in seconds, as seen from where it was when this frame began. */
	Root After(double seconds) const
	{
		const double t = Clamp(3.0 * seconds, 0.0, 3.0);
		const int part = std::min(static_cast<int>(t), 2);
		const Root from = part > 0 ? Soon[part - 1] : Root{};
		return {from.At + (Soon[part].At - from.At) * (t - part), from.YawDeg + Wrap(Soon[part].YawDeg - from.YawDeg) * (t - part)};
	}
	/** The next step of a foot in the air: when it comes down, and how far from where his movement has it then. */
	struct Landing { bool Known = false; double In = 0.0; Vec3 At, Simply, Goes; double Down = 0.0, Falls = 0.0, OffYaw = 0.0; }; // Simply and Goes: where his movement has it then, and how fast. Down and Falls: what its height is off by then, and how fast his movement has it
	/**
	 * While a foot stands his body goes on in its own way and at its own pace, which is never just that of the movement. So the foot goes
	 * down where the whole time that it stands needs it on average. Then it never has to slip, whatever he is about to do.
	 */
	Landing Foresees(int side, const Vec3& extra, const MoverInput& in) const
	{
		const Takes& now = Reel(Plays);
		const int end = now.Of(At).End() - 1, first = static_cast<int>(At) + 1;
		int down = first;
		while (down < end && now.Raw(down).Pose.Stands[side] < .5)
		{
			++down;
		}
		const int bone = side == 0 ? TakeJoints::LeftFoot : TakeJoints::RightFoot;
		const auto place = [&](int frame, double& yaw)
		{
			const Root root = After((frame - At) / (Takes::Rate * Paced));
			const Vec3 ball = now.Ball(frame, side), hips = now.Raw(frame).Pose.Hips;
			yaw = root.YawDeg + now.Raw(frame).Pose.Turns[bone].YawDeg();
			return root.At + Yawed(ball + Along * (Dot(Vec3{ball.x - hips.x, ball.y - hips.y, 0}, Along) * (Long - 1.0)) + extra, root.YawDeg);
		};
		double yaw = 0.0, yaws = 0.0, unused = 0.0;
		const Vec3 begins = place(down, yaw), before = place(std::max(down - 1, now.Of(At).First), unused);
		const double rate = Takes::Rate * Paced;
		if (down >= end)
		{
			// Further than he knows: under him, and as far ahead as he goes while he stands on it.
			const double in2 = std::max((end - At) / rate, .12);
			const Root root = After(in2), then = After(in2 + .25);
			const Vec3 under = root.At + Yawed(Vec3{extra.x, extra.y + (side == 0 ? -11.0 : 11.0), 0}, root.YawDeg) + (then.At - root.At) * .5;
			return {false, in2, in.Position + Yawed(under, Turned), Flat(in.Position + Yawed(begins, Turned)), {}, Stood - begins.z, 0.0, 0.0};
		}
		Vec3 sum;
		int count = 0;
		for (int i = down; i <= end && count < 20 && now.Raw(i).Pose.Stands[side] > .5; ++i, ++count)
		{
			double turned = 0.0;
			sum += place(i, turned) - begins;
			yaws += Wrap(turned - yaw);
		}
		Vec3 off = sum * (1.0 / count);
		off.z = 0.0;
		const double far = Length(off);
		off = far > MostAhead ? off * (MostAhead / far) : off;
		return {true, (down - At) / rate, in.Position + Yawed(begins + off, Turned), Flat(in.Position + Yawed(begins, Turned)), Flat(Yawed((begins - before) * rate, Turned)), Stood - begins.z, (begins.z - before.z) * rate, Clamp(yaws / count, -25.0, 25.0)};
	}

	/**
	 * On the run a boot comes down in time, whatever the model does with it: its beat is his speed's, a little sooner or later where the
	 * model is. And it comes down so far ahead of him that he is over it in the middle of the time that it stands.
	 */
	Landing Treads(int side, const Vec3& extra, const MoverInput& in, double dt)
	{
		const Landing model = Foresees(side, extra, in);
		if (side != LastDown)
		{
			// A new answer of the model may have it at another time. A boot that is nearly down can't wait or hurry any more.
			const double due2 = model.Known ? Clamp(model.In + SinceDown, .88 * StepTime, 1.12 * StepTime) : StepTime;
			// Whoever brakes puts it down as soon as the other one leaves, instead of flying on.
			const double early = std::max(StandsFor() * StepTime, SinceDown + .05), rate = .3 + 1.2 * Brakes;
			Due += Clamp(Lerp(due2, std::min(early, due2), Brakes) - Due, -rate * dt, .3 * dt);
		}
		const double due = side == LastDown ? Due + StepTime : Due;
		Landing out;
		out.Known = true;
		out.In = std::max(due - SinceDown, 0.0);
		const Root root = After(out.In), then = After(out.In + StepTime * StandsFor());
		// Something may hold him back, and then he does not get as far as he means to.
		const Vec3 comes = Short(root.At, std::hypot(in.Velocity.x, in.Velocity.y) * out.In * 1.25 + 8.0), over = Short((then.At - root.At) * .5, 42.0) + Short(then.At - root.At, 20.0 * Brakes);
		out.At = in.Position + Yawed(comes + Yawed({0, side == 0 ? -7.5 : 7.5, 0}, root.YawDeg) + over, Turned);
		out.Simply = out.At;
		// It still goes ahead when it meets the ground. Would it stop in the air, his leg would stick out in front of him.
		out.Goes = Flat(in.Velocity) * .45;
		const int frame = std::min(static_cast<int>(At + out.In * Takes::Rate * Paced), Reel(Plays).Of(At).End() - 1);
		out.Down = Stood - Reel(Plays).Ball(frame, side).z;
		return out;
	}
	/** The share of a step that his boot stands. */
	double StandsFor() const { return Lerp(.66, .38, Ramp(StepTime, .36, .28)); }

	// How a boot goes through the air while running, at every tenth of its way: how high (1 is the highest) and how far the heel is up. Measured on natural runs with a rifle.
	static constexpr double RunLifts[11] = {.0, .34, .74, 1.0, .84, .52, .3, .3, .36, .26, .0}, RunTips[11] = {40, 56, 64, 64, 60, 48, 28, 8, -8, -13, -8};
	static double Profile(const double (&points)[11], double at)
	{
		const double x = Clamp(at, 0.0, 1.0) * 10.0;
		const int i = std::min(static_cast<int>(x), 9);
		const double u = x - i, a = points[std::max(i - 1, 0)], b = points[i], c = points[i + 1], d = points[std::min(i + 2, 10)];
		return b + .5 * u * (c - a + u * (2.0 * a - 5.0 * b + 4.0 * c - d + u * (3.0 * (b - c) + d - a)));
	}

	static Vec3 Flat(const Vec3& v) { return {v.x, v.y, 0}; }
	static Vec3 Short(const Vec3& v, double most) { return v * std::min(1.0, most / std::max(Length(v), 1e-9)); }
	/** The way to a place that jerks the least, for somebody who is there in so many seconds and moves then as he should. */
	struct Swing
	{
		Vec3 V, A, C, D, E;
		double Seconds;
		Swing(const Vec3& way, const Vec3& speed, const Vec3& pull, const Vec3& ends, double seconds) : V(speed * seconds), A(pull * (seconds * seconds)), Seconds(seconds)
		{
			const Vec3 w = ends * seconds;
			C = way * 10.0 - V * 6.0 - w * 4.0 - A * 1.5;
			D = way * -15.0 + V * 8.0 + w * 7.0 + A * 1.5;
			E = way * 6.0 - V * 3.0 - w * 3.0 - A * .5;
		}
		Vec3 Place(double u) const { return V * u + A * (.5 * u * u) + C * (u * u * u) + D * (u * u * u * u) + E * (u * u * u * u * u); }
		Vec3 Speed(double u) const { return (V + A * u + C * (3.0 * u * u) + D * (4.0 * u * u * u) + E * (5.0 * u * u * u * u)) * (1.0 / Seconds); }
		Vec3 Pull(double u) const { return (A + C * (6.0 * u) + D * (12.0 * u * u) + E * (20.0 * u * u * u)) * (1.0 / (Seconds * Seconds)); }
	};
	/** How long he needs for that at least: a leg can pull only so hard. */
	static double Lasts(const Vec3& way, const Vec3& speed, const Vec3& pull, const Vec3& ends, double seconds)
	{
		constexpr double Hardest = 15000.0; // cm/s2
		for (int i = 0; i < 10; ++i, seconds += .018)
		{
			const Swing swing(way, speed, pull, ends, seconds);
			if (std::max({Length(swing.Pull(.08)), Length(swing.Pull(.25)), Length(swing.Pull(.5)), Length(swing.Pull(.8))}) < Hardest)
			{
				break;
			}
		}
		return seconds;
	}
	/** The same for a number that has to be there with some speed. */
	static void Nears(double& x, double& speed, double to, double with, double seconds, double dt)
	{
		const double u = std::min(dt / seconds, 1.0), v = speed * seconds, w = with * seconds, b = 3.0 * (to - x) - 2.0 * v - w, c = 2.0 * (x - to) + v + w;
		x += v * u + b * u * u + c * u * u * u;
		speed = (v + 2.0 * b * u + 3.0 * c * u * u) / seconds;
	}

	/** Between the two ways of placing his feet they turn over softly. */
	void Untwist(Sole& foot, Turning& sole, double yawDeg, double dt)
	{
		const Turning body = Turning::About({0, 0, 1}, yawDeg), lies = body * sole;
		if (foot.Fades)
		{
			foot.Twist = foot.Lies * lies.Back();
			foot.Twists = 1.0;
		}
		foot.Twists *= std::exp(-dt / .07);
		const Turning was = foot.Lies;
		foot.Lies = (foot.Twist.Share(foot.Twists) * lies).Unit();
		const Turning turns = foot.Lies * was.Back();
		const double far = 2.0 * std::acos(std::min(std::fabs(turns.W), 1.0)) * RadToDeg, most = 1100.0 * dt;
		if (Started && !foot.Fades && far > most)
		{
			// The heel of a boot that hangs or stands nearly upright can point anywhere in the next moment. The boot goes there, but not at once.
			foot.Lies = (turns.Share(most / far) * was).Unit();
			foot.Twist = foot.Lies * lies.Back();
			foot.Twists = 1.0;
		}
		sole = body.Back() * foot.Lies;
	}

	/** A boot of somebody who moves as he was captured: it goes his way, and where it comes down it stays until it leaves again. */
	template <typename Ground>
	void Treading(Sole& foot, const Vec3& ball, Turning& sole, const Turning& turn, const MoverInput& in, double dt, const Ground& ground)
	{
		const int side = &foot == &Feet[0] ? 0 : 1;
		Vec3 there = in.Position + Yawed(ball, in.YawDeg);
		const double over = ball.z - Stood + 1.0;
		there.z = in.Position.z + Stood - 1.0 + .5 * (over + std::sqrt(over * over + 4.0)); // never under the floor
		const GroundPoint below = ground(there.x, Left ? -there.y : there.y, in.Position.z);
		const double lies = Clamp(below.Z - in.Position.z, -25.0, 25.0);
		foot.Rise = WasReal ? foot.Rise - Hops + (lies - foot.Rise + Hops) * (1.0 - std::exp(-dt / .04)) : lies;
		const double floor = in.Position.z + Stood + foot.Rise; // where the ball of a flat boot is
		// A boot that still goes along is not quite down, and one that is pulled away is already up. One that he has to put elsewhere he lifts.
		const double fast = Started ? Length(Flat(foot.Goes)) : 0.0, far = WasReal && !foot.Holds ? Length(Flat(foot.Gap)) : 0.0;
		const double lifts = Lerp(3.6, 2.4, Ramp(std::hypot(in.Velocity.x, in.Velocity.y), 180, 320)) * Ramp(fast, 6, 50) + Clamp(.35 * (far - 2.0), 0.0, 7.0);
		foot.Clear = WasReal ? foot.Clear + (lifts - foot.Clear) * (1.0 - std::exp(-dt / (lifts > foot.Clear ? .02 : .015))) : 0.0;
		there.z += foot.Rise + foot.Clear * (1.0 - .8 * Ramp(over, 3, 12));
		const bool stands = Now.Stands[side] > .5;
		const bool joins = Started && (!WasReal || PlayedIn != Switches);
		if (!Started)
		{
			foot.Gap = foot.Goes = {};
			foot.Joins = false;
		}
		else if (joins || (foot.Holds && !stands))
		{
			foot.Gap = foot.Shown + foot.Goes * dt - there;
			foot.Joins = true;
			foot.Holds = foot.Holds && stands && Length(Flat(foot.Gap)) < 24.0;
		}
		else
		{
			foot.Closes = foot.Joins ? foot.Goes - (there - foot.There) * (1.0 / dt) : foot.Closes;
			foot.Joins = false;
			Rest rest{foot.Gap, foot.Closes};
			Rest up{{0, 0, foot.Gap.z}, {0, 0, foot.Closes.z}};
			rest.Step(11.0, dt);
			up.Step(35.0, dt); // up sooner than along
			rest.X.z = up.X.z;
			rest.V.z = up.V.z;
			foot.Gap = rest.X;
			foot.Closes = rest.V;
		}
		foot.There = there;
		const double yaw = in.YawDeg + turn.YawDeg();
		foot.Fresh = false;
		foot.Strays = foot.Strays && stands;
		if (stands && !foot.Holds && (!Started || (Length(Flat(foot.Goes)) < 320.0 && (!foot.Strays || Length(Flat(foot.Shown - there)) < 12.0)))) // he first brings it to where they had it
		{
			foot.Holds = foot.Fresh = true;
			// It comes to rest within the next few hundredths of a second, and not at once.
			const double soon = Lerp(.019, .027, Ramp(std::hypot(in.Velocity.x, in.Velocity.y), 180, 320));
			foot.Stills = .73 / soon * 2.2;
			foot.At = Started ? foot.Shown + Flat(foot.Goes) * soon : there;
			foot.At.z = floor;
			foot.Lands = Started ? Rest{foot.Shown - foot.At, foot.Goes} : Rest{};
			foot.YawDeg = yaw + foot.OffYaw;
		}
		Vec3 shown = there + foot.Gap;
		if (foot.Holds)
		{
			if (Length(Flat(foot.At - there)) > 26.0)
			{
				foot.Holds = false; // he goes another way than they did
				foot.Strays = true;
				foot.Gap = foot.Shown + foot.Goes * dt - there;
				foot.Joins = true;
				shown = there + foot.Gap;
			}
			else
			{
				foot.Lands.Step(foot.Stills, dt);
				shown = Flat(foot.At + foot.Lands.X) + Vec3{0, 0, floor + foot.Lands.X.z};
			}
		}
		shown.z = std::max(shown.z, floor - .2);
		foot.OffYaw = foot.Holds ? Wrap(foot.YawDeg - yaw) : foot.OffYaw * std::exp(-dt / .06);
		foot.Fades = Started && !WasReal;
		foot.Goes = Started ? (shown - foot.Shown) * (1.0 / dt) : Vec3{};
		foot.Shown = shown;
		foot.Plans = true; // whoever has it next goes on from here
		foot.Late = foot.Steps = false;
		foot.Rises = 0.0;
		sole = Turning::About({0, 0, 1}, foot.OffYaw) * turn;
		Untwist(foot, sole, in.YawDeg, dt);
	}

	static double Smooth(double t) { return t * t * (3.0 - 2.0 * t); }
	/** Nothing below 0, and about as it was far above. */
	static double Soft(double x) { return .5 * (x + std::sqrt(x * x + 36.0)); }

	/** Out of the take into the body frame: aiming, leaning, the feet on the ground, and all of it into the bones. */
	template <typename Ground>
	void Lay(BodyPose& pose, const MoverInput& in, const MoverInput& world, double dt, const Ground& ground)
	{
		using namespace TakeJoints;
		const double off = Wrap(Turned - in.YawDeg);
		const Turning round = Turning::About({0, 0, 1}, off);
		TakePose out = Now;
		// What was made for a slope already climbs.
		Knows += (Heading * (Plays > 0 ? Slopes[Plays - 1] : 0.0) - Knows) * (1.0 - std::exp(-dt / .07));
		const double speed = std::hypot(in.Velocity.x, in.Velocity.y);
		const double unknown = Plays > 0 && std::fabs(Slopes[Plays - 1]) > .1 ? Lerp(.35, 1.0 - .3 * Ramp(speed, 200, 330), OnSteps) : 1.0;
		Stretches += ((Real() || (Model && Steps.On()) ? 0.0 : unknown) * (16.0 * std::max(Slope, 0.0) + 14.0 * Ramp(-Slope, .15, .55)) - Stretches) * (1.0 - std::exp(-dt / .1));
		if (Model)
		{
			StairWalk he;
			he.Position = in.Position;
			he.Speed = std::hypot(in.Velocity.x, in.Velocity.y);
			he.Way = Normalized(Vec3{in.Velocity.x, in.Velocity.y, 0}, {1, 0, 0});
			const bool may = Started && in.Limps == 0 && !in.Over && in.Polish.Steps && in.Polish.Feet;
			he.Speed = may ? he.Speed : 0.0;
			he.Stays = !may || (in.Low && he.Speed <= 25.0);
			he.Wants = std::hypot(in.Wants.x, in.Wants.y);
			he.FaceDeg = Turned;
			he.Heads = he.Wants > 20.0 ? Flat(in.Wants) * (1.0 / he.Wants) : Vec3{};
			for (int i = 0; i < 2; ++i)
			{
				he.Balls[i] = Feet[i].Shown;
				he.Stands[i] = Feet[i].Holds;
				he.Likes[i] = Feet[i].Likes;
				he.LikesToStand[i] = Now.Stands[i] > .5;
				he.Thighs[i] = Feet[i].Thigh;
				he.Ankles[i] = Feet[i].Ankle;
				he.Tips[i] = Feet[i].Tip;
			}
			he.Waits = Caught && in.Aim < .3 && he.Wants > 230.0; // for a moment of a captured run that fits, see SearchCaptures
			// On the run a boot that is nearly down comes down first, or it would stop in the air.
			for (const Sole& foot : Feet)
			{
				he.Stays = he.Stays || (Sprints && !Steps.On() && !foot.Holds && foot.Next < .1) || (!Steps.On() && Steps.Next() > 20.0 + (Steps.Begins() > 0.0 || he.Speed < 200.0 ? .25 : .12) * he.Speed && !foot.Holds && foot.Goes.z < -15.0);
			}
			const double side = Left ? -1.0 : 1.0;
			Steps.Update(he, dt, [&ground, side](double x, double y, double z) { return ground(x, y * side, z).Z; });
		}
		const bool plans = Model && Steps.On();
		OnSteps += ((plans ? 1.0 : 0.0) - OnSteps) * (1.0 - std::exp(-dt / .1));
		const double belongs = plans ? Steps.Hips() : Level + Stretches; // on a stair the lower leg stretches
		if (Started && plans != HadPlan)
		{
			HipGap = {{HipsWere - belongs, 0, 0}, {HipsRise - Slope * std::hypot(in.Velocity.x, in.Velocity.y), 0, 0}};
		}
		HadPlan = plans;
		HipGap.Step(14.0, dt);
		HipGap = Started ? HipGap : Rest{};
		HipsRise = Started ? (belongs + HipGap.X.x - HipsWere) / dt : 0.0;
		HipsWere = belongs + HipGap.X.x;
		// The model likes to run with his knees bent, as if he sat. The takes know how high his hips belong.
		Hangs += (Now.Hips.z - Hangs) * (Started ? 1.0 - std::exp(-dt / .25) : 1.0);
		const double raises = Plays > 0 && !Real() && in.Polish.Feet && !in.Low && !in.Over && !(Reel(Plays).Of(At).Is & Takes::Crouched) ? Clamp(High - Hangs, 0.0, 9.0) * Ramp(speed, 60, 200) * (1.0 - Evens) : 0.0;
		Raised += (raises - Raised) * (1.0 - std::exp(-dt / .15));
		const double low = HipsWere - in.Position.z + Raised;
		Evens += ((plans && !in.Low ? .85 : 0.0) - Evens) * (1.0 - std::exp(-dt / .1));
		// No model knows stairs, so what it lacks there is added even to the movement that is left as it was made otherwise.
		Stairs += ((plans && !in.Low ? 1.0 : 0.0) - Stairs) * (1.0 - std::exp(-dt / .25));
		const double posture = in.Polish.Posture ? 1.0 : Stairs, rifle = in.Polish.Rifle ? 1.0 : .6 * Stairs;
		// People stand up on a stair on a leg that is nearly straight.
		// The hips go evenly up a stair, whatever the feet of the made movement did with them.
		const Vec3 even{Now.Hips.x * .4, Now.Hips.y * .6, All->Place(Hip).z - 2.5 - 2.0 * in.Aim + 5.0 * Ramp(std::fabs(Slope), .15, .5)};
		out.Hips = round * (Now.Hips + (even - Now.Hips) * Evens) + Vec3{0, 0, low};
		// Whoever runs falls onto each leg, sinks into it, and is thrown up again into the next step. The model only bobs, and often the wrong way.
		{
			StepTime = 1.0 / Lerp(2.75, 3.75, Ramp(speed, 300, 620));
			Brakes += (Ramp((SpeedWas - speed) / dt, 250, 600) - Brakes) * (Started ? 1.0 - std::exp(-dt / .04) : 1.0);
			Pushes += (Ramp((speed - SpeedWas) / dt, 250, 700) - Pushes) * (Started ? 1.0 - std::exp(-dt / .04) : 1.0);
			SpeedWas = speed;
			SinceDown += dt;
			Strides = Clamp(SinceDown / std::max(StepTime, .1), 0.0, 1.3);
			const double runs = Ramp(speed, 220, 330) * (1.0 - Evens) * (in.Low || in.Over || plans || !in.Polish.Feet || !Model || Real() ? 0.0 : 1.0) * (1.0 - Ramp(std::fabs(Slope), .04, .14));
			Bounds += (runs - Bounds) * (1.0 - std::exp(-dt / .12));
			// He begins to run with a boot that just came down. Only if none does for too long he begins in the middle of a step.
			const bool fits = Feet[LastDown].Holds && SinceDown < .35 * StepTime;
			// One that is about to land may finish its step first.
			const auto soon = [](const Sole& foot) { return !foot.Holds && foot.Phase > .7 && foot.Next < .12; };
			const bool sprints = Sprints ? Bounds > .3 : Bounds > (fits ? .4 : soon(Feet[0]) || soon(Feet[1]) ? .96 : .8);
			Due = Sprints ? Due : StepTime;
			if (sprints && !Sprints && fits && !Feet[1 - LastDown].Holds)
			{
				// The other leg is under way already, so its first step is a short one. It would hang far out in front of him otherwise.
				const Vec3 way = Normalized(in.Velocity);
				const double left = 37.0 - Dot(Vec3{Feet[1 - LastDown].Shown.x - in.Position.x, Feet[1 - LastDown].Shown.y - in.Position.y, 0}, way);
				Due = Clamp(SinceDown + std::max(left, 0.0) / (1100.0 - speed) * 1.3, .55 * StepTime, StepTime);
			}
			if (sprints && !Sprints && !fits)
			{
				// The beat begins with the step that he is in: one leg carries him, and the other gets as long as it needs to come ahead of him.
				const Vec3 way = Normalized(in.Velocity);
				const auto ahead = [&](int i) { return Dot(Vec3{Feet[i].Shown.x - in.Position.x, Feet[i].Shown.y - in.Position.y, 0}, way); };
				LastDown = Feet[0].Holds != Feet[1].Holds ? (Feet[0].Holds ? 0 : 1) : Feet[0].Holds ? (ahead(0) > ahead(1) ? 0 : 1) : Feet[0].Air < Feet[1].Air ? 0 : 1;
				Sole& other = Feet[1 - LastDown];
				if (!other.Holds && other.Clear < 2.0 && other.Phase > .5 && ahead(1 - LastDown) > -12.0)
				{
					// That one is down already, or as good as.
					SinceDown = .51 * StepTime;
					other.Next = 0.0;
				}
				else
				{
					// One that hangs still takes longer to get there than one that is on its way.
					const double slow = 1.0 - Clamp(Dot(other.Flies, in.Velocity) / speed / 1100.0, 0.0, 1.0);
					const double left = 37.0 - ahead(1 - LastDown);
					// And one that is too far ahead waits until he has come after it.
					SinceDown = StepTime - Clamp(left > 0.0 ? left / (1100.0 - speed) * (1.0 + .8 * slow) : -left / speed, .3 * StepTime, StepTime);
					if (!other.Holds && other.Phase > SinceDown / StepTime)
					{
						// It was nearly down and has to go on after all, so it comes up again instead of dragging.
						other.Phase = SinceDown / StepTime;
						other.Air = 0.0;
						other.From = other.Shown;
					}
				}
			}
			for (Sole& foot : Feet)
			{
				foot.Aimed = foot.Aimed && sprints == Sprints;
				if (!sprints && Sprints && !foot.Holds && foot.Phase > .85)
				{
					// The run is over, and the boot that is nearly down comes down there.
					foot.Aimed = true;
					foot.Spot = Flat(foot.Shown + foot.Flies * (.5 * foot.Next));
				}
			}
			Sprints = sprints;
			const double bounce = -4.2 * std::cos(2.0 * Pi * (Strides - .27));
			Bounce.X.x = Bounce.X.x - bounce;
			Bounce.Step(40.0, dt);
			Bounce.X.x = Bounce.X.x + bounce;
			out.Hips.z += (Hangs + Bounce.X.x - Now.Hips.z) * Bounds;
		}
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

		// Over a wall one arm carries him, so his shoulder comes down to it.
		double lifted = 0.0;
		if (in.Over)
		{
			const double leans = in.Over->Leans();
			lifted = in.Over->Lift(out.Hips.x, true) - 9.0 * leans;
			out.Hips.z += lifted;
			for (int i = Waist; i < Count; ++i)
			{
				if (i <= Head || i == LeftClavicle || i == RightClavicle)
				{
					const double share = i == Waist ? .35 : i == Spine1 ? .7 : i > Spine2 && i <= Head ? .4 : 1.0;
					out.Turns[i] = Turning::About({1, 0, 0}, 33.0 * leans * share) * Turning::About({0, 1, 0}, 20.0 * leans * share) * out.Turns[i];
				}
			}
		}

		// Up a stair he throws his weight over the leg in front, the more the faster he goes. Down one he stays a little back.
		{
			const double fast = Ramp(std::hypot(in.Velocity.x, in.Velocity.y), 100, 230), faces = Clamp(Yawed(Heading, -world.YawDeg).x, 0.0, 1.0);
			const double begins = Model && posture > .0 && !in.Low && speed > 60.0 ? Steps.Begins() * faces : 0.0; // he falls into the first step already
			const double steep = std::max(Clamp(Slope / .6, -1.0, 1.15) * faces, begins);
			const bool bends = Plays > 0 && (Reel(Plays).Of(At).Is & (Takes::Climbs | Takes::ClimbsAimed)) != 0; // made from a take that has most of it
			Climbs += (posture * unknown * (bends ? .35 : 1.0) * steep * (steep > 0.0 ? Lerp(14.0, 24.0, fast) + 12.0 * Aims : 5.0) - Climbs) * (1.0 - std::exp(-dt / .16));
			out.Hips.x += Climbs * .35;
			// The model holds people more upright than the takes that it goes to, and than anybody is who walks with 25 kg on him. What is missing comes back slowly, so that his steps stay in it.
			Vec3 plain[Count];
			All->Joints(Now, plain);
			const double ahead = plain[Neck1].x - plain[Hip].x;
			// At a run he keeps his lean: only what comes with each step stays in it, and he does not rock slowly over several of them.
			const double braced = std::max({Bounds, Pushes, Brakes}); // he leans into the push, and sits back against his feet to brake
			const double quick = Ramp(speed, 150, 210) * std::max(begins, OnSteps); // on a stair the model sits him up within a step
			Ahead += (ahead - Ahead) * (1.0 - std::exp(-dt / Lerp(Lerp(.3, .1, quick), .05, braced)));
			const double leaning = Lerp(std::max(Leant, 5.0 * Ramp(speed, 40, 110) + 6.0 * Ramp(speed, 180, 320)), 12.0 + 2.0 * Ramp(speed, 330, 500) + 4.0 * Pushes - 14.0 * Brakes * (1.0 - std::max(begins, OnSteps)), braced);
			// Those who were captured had no gun before their chest and nothing on their back.
			const double loaded = Clamp(Lerp(6.0, 11.0, Ramp(speed, 60, 350)) - Ahead, 0.0, 9.0) * (1.0 - Brakes);
			Lacks += ((Plays > 0 && !in.Low ? posture * (Real() ? loaded : Clamp(leaning - Ahead, Lerp(-4.0, -20.0, braced), 16.0)) * (1.0 - Aims) : 0.0) - Lacks) * (1.0 - std::exp(-dt / (Real() ? .25 : Lerp(Lerp(.22, .1, quick), .07, braced))));
			const double leans = Climbs + std::asin(Lacks / 52.0) * RadToDeg;
			// Hip, waist, two of the spine and what is above it. With the gun up it comes from the hip.
			const double shares[5] = {.3 + .4 * Aims, .7 + .2 * Aims, .9, 1.0, .6};
			for (int i = 0; i < Count; ++i)
			{
				const bool shoulder = i == LeftClavicle || i == RightClavicle;
				if (i <= Head || shoulder)
				{
					const double share = i == Hip ? shares[0] : i == Waist ? shares[1] : i == Spine1 ? shares[2] : i == Spine2 || shoulder ? shares[3] : i == Head ? 0.0 : shares[4];
					out.Turns[i] = Turning::About({0, 1, 0}, leans * share) * out.Turns[i];
				}
			}
			const Turning chest = Turning::About({0, 1, 0}, leans);
			out.GunTurn = chest * out.GunTurn;
		}

		Vec3 joints[Count];
		All->Joints(out, joints);
		Vec3 ball[2] = {joints[LeftToes], joints[RightToes]}, simply[2];
		{
			Vec3 plain[Count];
			All->Joints(Now, plain);
			for (int i = 0; i < 2; ++i)
			{
				const Vec3& it = plain[i == 0 ? LeftToes : RightToes];
				simply[i] = it + Along * (Dot(Vec3{it.x - Now.Hips.x, it.y - Now.Hips.y, 0}, Along) * (Long - 1.0));
			}
		}
		const Vec3 under{out.Hips.x, out.Hips.y, 0}, along = round * Along;
		for (int i = 0; i < 2; ++i)
		{
			ball[i] += along * (Dot(ball[i] - under, along) * (in.Polish.Feet ? Long - 1.0 : 0.0));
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
			// How people lean round a corner, measured in eight takes: the hips tip over the legs and the chest over the hips, with little
			// in between, and the neck goes along.
			const double rolls[4] = {.66, .76, 1.2, 1.2}, tips = .43;
			double yawed = 0.0, pitched = 0.0, leant = 0.0;
			const double lean = pose.Lean.AngleDeg * (world.Side < 0.0 ? -1.0 : 1.0) * Leans;
			const double bows = Aims * Ramp(-in.PitchDeg, 5.0, 20.0); // the eyes go down along the barrel and not to his feet
			out.Turns[Hip] = Turning::About({1, 0, 0}, -lean * tips) * out.Turns[Hip];
			for (int i = 0, bend = 0; i < Count; ++i)
			{
				if (bend < 4 && i == bends[bend])
				{
					yawed += AimYaw * shares[bend] + Looks * (i == Neck1 ? .45 : .1);
					// Down it is the neck and the arms more than the back.
					pitched += AimPitch * .85 * (AimPitch > 0.0 ? shares[bend] : bend < 3 ? shares[bend] * .5 : .6);
					leant = lean * rolls[bend];
					++bend;
				}
				const bool above = (i >= Waist && i <= Head) || i == LeftClavicle || i == RightClavicle;
				if (above)
				{
					const double extra = i == Head ? Looks * .25 : 0.0;
					const bool shoulder = i == LeftClavicle || i == RightClavicle;
					const double nods = i == Head ? Nods * .7 : i > Spine2 && !shoulder ? Nods * .4 : 0.0;
					const double y = shoulder ? AimYaw * .8 + Looks * .3 : yawed + extra, p = shoulder ? AimPitch * .8 * .85 : Lerp(pitched, std::max(pitched, in.PitchDeg * .6), i == Head ? bows : i > Spine2 ? bows * .6 : 0.0) + nods, l = shoulder ? lean * 1.2 : i == Head ? leant * .92 : leant;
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

		// Whoever was recorded looked at the floor in front of him and nodded with each step. Real heads stay level within three degrees: the eyes
		// are on what may come, and behind the gun he looks along the barrel, only bowed a little to the sights.
		{
			const Vec3 faces = out.Turns[Head] * Vec3{1, 0, 0};
			const double level = std::hypot(faces.x, faces.y), is = std::atan2(faces.z, level) * RadToDeg;
			const double goes = Clamp(in.PitchDeg, -40.0, 45.0);
			Gazes = Started ? Gazes + (goes - Gazes) * (1.0 - std::exp(-dt / .08)) : goes;
			const double holds = std::max(Aims * in.Stock, .85 * posture), sees = Lerp(Gazes - 4.0, in.PitchDeg - HeadBows, Aims * in.Stock);
			const double bowed = Clamp(sees - is, -25.0, 55.0) * holds;
			if (level > .2)
			{
				const Vec3 across{-faces.y / level, faces.x / level, 0};
				for (const auto& [joint, share] : {std::pair{static_cast<int>(Neck1), .2}, {static_cast<int>(Neck2), .55}, {static_cast<int>(Head), 1.0}})
				{
					out.Turns[joint] = Turning::About(across, -bowed * share) * out.Turns[joint];
				}
				All->Joints(out, joints);
			}
		}

		// The takes know nothing of a stock and stand square behind the gun, which would end in his throat. He turns side on, his
		// shoulder goes behind the butt, and the neck brings the head over to the cheek piece. The eye stays where it is.
		const double stock = Aims * in.Stock;
		if (stock > .001)
		{
			const Vec3 looks{8, 0, 165}, sees{looks - All->Place(Head)};
			Vec3 eye = joints[Head] + out.Turns[Head] * sees;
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
			const auto butt = [&] { return eye - barrel * in.Behind - above * in.Below; };
			const auto pocket = [&] { return joints[Spine2] + out.Turns[Spine2] * (Pocket - All->Place(Spine2)); };
			if (std::fabs(pose.Lean.AngleDeg) < .01)
			{
				Beside = (butt().y - pocket().y) * stock;
			}
			// Round a corner his hips stay over his feet and his back bends until the shoulder is behind the stock. Would the hips go out as
			// far as that takes, he would tip over like a plank.
			double bent = 0.0;
			for (int pass = 0; pass < 3; ++pass)
			{
				const double beyond = (butt().y - pocket().y) * stock - Beside, allowed = Clamp(beyond, -8.0, 8.0);
				const double more = Clamp(bent + (beyond - allowed) / 34.0 * RadToDeg, -20.0, 20.0) - bent;
				const double was = pocket().z;
				for (const auto& [joint, share] : {std::pair{static_cast<int>(Waist), .35}, {static_cast<int>(Spine1), .7}, {static_cast<int>(Spine2), 1.0}, {static_cast<int>(LeftClavicle), 1.0}, {static_cast<int>(RightClavicle), 1.0}})
				{
					out.Turns[joint] = Turning::About({1, 0, 0}, -more * share) * out.Turns[joint];
				}
				bent += more;
				All->Joints(out, joints);
				eye.z += pocket().z - was;
			}
			const Vec3 misses = butt() - pocket(), moves = Vec3{misses.x, misses.y, 0} * stock;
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
		const bool stays = (Reel(Plays).Of(At).Is & Takes::Resting) != 0 && std::hypot(in.Velocity.x, in.Velocity.y) < 15.0;
		const double much = stays ? 38.0 : MostAhead;
		// Has he come to stand awkwardly, he moves his feet one after the other, but not while he aims or leans.
		Settles = stays && Aims < .1 && std::fabs(pose.Lean.AngleDeg) < 1.0 ? Settles + dt : 0.0;
		if (Settles > .5 && Feet[0].Holds && Feet[1].Holds)
		{
			const auto away = [this](int i) { return std::hypot(Feet[i].Off.x, Feet[i].Off.y); };
			const int worse = away(0) > away(1) ? 0 : 1;
			if (away(worse) > 9.0)
			{
				Feet[worse].Steps = true;
				Feet[worse].Drifts = {};
				Settles = .2;
			}
		}
		Vec3 goal[2];
		Turning sole[2];
		const Vec3 uphill = Yawed(Knows, -world.YawDeg);
		for (int i = 0; i < 2; ++i)
		{
			Sole& foot = Feet[i];
			const int bone = i == 0 ? LeftFoot : RightFoot;
			const double lifts = low + uphill.x * (ball[i].x - under.x) + uphill.y * (Left ? -1.0 : 1.0) * (ball[i].y - under.y);
			const bool stands = Now.Stands[i] > .5;
			Vec3 at = in.Position + Yawed(ball[i], in.YawDeg);
			foot.Liked = Started ? (at - foot.Likes) * (1.0 / dt) : Vec3{};
			foot.Likes = at;
			if (plans || Real())
			{
				foot.Shown.z += foot.Raises; // whoever has it now goes on from where it was seen
				foot.Raises = foot.Raised = 0.0;
			}
			if (plans)
			{
				// He knows already where it goes.
				const StairSteps::Foot& step = Steps.Of(i);
				const Vec3 there = step.Ball;
				// It goes on from where the foot is, and as fast as it went if he moved as captured until now.
				foot.Gap = !Started ? Vec3{} : WasReal ? foot.Shown + foot.Goes * dt - there : foot.Gap * std::exp(-dt / .05);
				foot.Fades = Started && (!foot.Plans || WasReal);
				foot.Plans = true;
				if (Started)
				{
					// Whatever happens under him, a stair that is broken or a turn in the middle of it: no boot is ever thrown about. What is too
					// much for one moment it makes up for in the next ones.
					const double most = 11.0 * std::max(dt * 60.0, 1.0) * dt * 60.0;
					const Vec3 jumps = there + foot.Gap - foot.Shown - foot.Goes * dt;
					const double far = Length(jumps);
					Thrown += far > most;
					foot.Gap = far > most ? foot.Gap - jumps * (1.0 - most / far) : foot.Gap;
				}
				foot.Goes = Started ? (there + foot.Gap - foot.Shown) * (1.0 / dt) : Vec3{};
				foot.Shown = there + foot.Gap;
				foot.At = foot.Shown;
				if (step.Stands && !foot.Holds)
				{
					// So his run goes on with the right leg behind the stair.
					LastDown = i;
					SinceDown = 0.0;
					Due = StepTime;
				}
				foot.Holds = step.Stands;
				foot.YawDeg = step.YawDeg;
				foot.Off = {foot.Shown.x - at.x, foot.Shown.y - at.y, 0};
				foot.Drifts = {};
				foot.OffYaw = foot.YawDrifts = 0.0;
				foot.Rise = there.z - StairSteps::Sole - in.Position.z;
				foot.Rises = 0.0;
				foot.Late = foot.Steps = foot.Fresh = false;
				sole[i] = Turning::About({0, 0, 1}, Wrap(step.YawDeg - in.YawDeg)) * Turning::About({0, 1, 0}, step.TipDeg);
				Untwist(foot, sole[i], in.YawDeg, dt);
				goal[i] = Yawed(foot.Shown - in.Position, -in.YawDeg);
				goal[i] = goal[i] - sole[i] * (All->Place(bone + 1) - All->Place(bone));
				continue;
			}
			if (Real() && !in.Over)
			{
				Treading(foot, ball[i], sole[i], out.Turns[bone], in, dt, ground);
				goal[i] = Yawed(foot.Shown - in.Position, -in.YawDeg);
				goal[i] = goal[i] - sole[i] * (All->Place(bone + 1) - All->Place(bone));
				if (foot.Holds && !foot.Fresh)
				{
					SinceDown = i != LastDown ? 0.0 : SinceDown;
					LastDown = i;
				}
				continue;
			}
			if (in.Over || !in.Polish.Feet)
			{
				// Exactly as in the take, which is as fast as he is.
				if (in.Over)
				{
					const double over = ball[i].z + in.Over->Lift(ball[i].x) - lifted, least = in.Over->Clear(ball[i].x) + 6.0;
					ball[i].z = std::max(Over == ByTake ? over : least + Soft(over - least), 4.6);
				}
				// It goes on from where it is as fast as it goes, and comes softly to where the movement over the wall has it.
				const Vec3 there = in.Position + Yawed(ball[i], in.YawDeg);
				if (!Started)
				{
					foot.Gap = foot.Goes = {};
				}
				else if (!Vaulted || Plays != Played)
				{
					// Also when a new answer of the model takes over, which may have his feet elsewhere.
					foot.Gap = foot.Shown + foot.Goes * dt - there;
					foot.Joins = true;
				}
				else
				{
					foot.Closes = foot.Joins ? foot.Goes - (there - foot.There) * (1.0 / dt) : foot.Closes;
					foot.Joins = false;
					Rest rest{foot.Gap, foot.Closes};
					rest.Step(16.0, dt);
					foot.Gap = rest.X;
					foot.Closes = rest.V;
				}
				foot.There = there;
				foot.Fades = Started && !Vaulted;
				foot.Plans = true;
				foot.Holds = foot.Late = foot.Steps = foot.Fresh = false;
				foot.OffYaw = foot.Rise = foot.Rises = 0.0;
				goal[i] = ball[i] + Yawed(foot.Gap, -in.YawDeg);
				const Vec3 shown = in.Position + Yawed(goal[i], in.YawDeg);
				foot.Goes = Started ? (shown - foot.Shown) * (1.0 / dt) : Vec3{};
				foot.Shown = shown;
				sole[i] = out.Turns[bone];
				Untwist(foot, sole[i], in.YawDeg, dt);
				goal[i] = goal[i] - sole[i] * (All->Place(bone + 1) - All->Place(bone));
				continue;
			}
			foot.Fades = foot.Plans;
			if (foot.Plans)
			{
				foot.Plans = false;
				foot.Holds = foot.Holds && stands && !Vaulted;
				foot.Flies = Flat(foot.Goes);
				foot.Pulls = {};
				foot.From = foot.Shown;
				foot.Air = foot.Phase = foot.Lifts = 0.0;
				foot.Aimed = foot.Waits = false;
				foot.Next = .15;
				const Vec3 drifts = foot.Goes - foot.Liked;
				foot.Off = Vec3{foot.Shown.x - at.x, foot.Shown.y - at.y, 0} + Vec3{foot.Liked.x, foot.Liked.y, 0} * dt; // so that it goes on as fast as it went
				foot.Drifts = in.Polish.Feet && !Vaulted ? drifts : Vec3{};
				foot.Off.z = Vaulted ? 0.0 : foot.Shown.z - in.Position.z - foot.Rise - (ball[i].z - lifts);
				foot.Gap = {0, 0, 1e9};
			}
			const double yaw = in.YawDeg + out.Turns[bone].YawDeg();
			// The ground under his foot, which is not always where the movement has it.
			const Vec3 lays = !Started ? at : foot.Holds ? foot.At : at + foot.Off, real{lays.x, Left ? -lays.y : lays.y, at.z};
			const GroundPoint below = ground(real.x, real.y, in.Position.z);
			double lies = Clamp(below.Z - in.Position.z, -45.0, 45.0);
			if ((std::fabs(Slope) > .1 || std::max(std::fabs(Feet[0].Rise), std::fabs(Feet[1].Rise)) > 8.0) && (!stands || !foot.Holds))
			{
				// Over the edges of the steps that are in front of the toes and behind the heel.
				// A fast boot has to look further, or it is at the edge before it is up.
				const double soon = 17.0 + Clamp(.1 * Dot(foot.Goes, Heading), 0.0, 45.0);
				for (const double reach : {-15.0, 17.0, soon})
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
			// Who turns where he stands puts a boot down when it is as good as there, and takes another step when that wasn't enough.
			const bool settles = speed < 60.0 && foot.Phase > .5 && foot.Clear < .6 && Length(foot.Flies) < 120.0;
			const bool held = foot.Holds;
			if ((Sprints ? i != LastDown && SinceDown > .5 * StepTime : (stands || settles || (!Sprints && !stays && (foot.Aimed || (!Feet[1 - i].Holds && Feet[1 - i].Air > .08)))) && !foot.Late) && !foot.Holds && (foot.Next <= .5 * dt || settles))
			{
				foot.Holds = foot.Fresh = true;
				foot.Steps = foot.Aimed = false;
				foot.Air = foot.Phase = 0.0;
				foot.Next = .22;
				SinceDown = i != LastDown ? 0.0 : SinceDown;
				Due = i != LastDown ? StepTime : Due;
				LastDown = i;
				// Where it is: his movement may have it elsewhere, and on its way.
				foot.At = Started ? foot.Shown : at;
				foot.YawDeg = Sprints ? Turned + (i == 0 ? -5.0 : 5.0) : yaw + foot.OffYaw;
			}
			if (foot.Holds)
			{
				const Vec3 before = foot.Off;
				// What is left of its height goes at once, but not in one frame.
				const double wants = Stood - (ball[i].z - lifts);
				foot.Lands = foot.Fresh ? Rest{{foot.Off.z - wants, 0, 0}, {foot.Drifts.z, 0, 0}} : foot.Lands;
				foot.Lands.Step(35.0, dt);
				foot.Off = {foot.At.x - at.x, foot.At.y - at.y, wants + foot.Lands.X.x};
				foot.Drifts = foot.Fresh ? Vec3{} : (foot.Off - before) * (1.0 / dt);
				const double wound = Wrap(foot.YawDeg - yaw), turned = Sprints ? Clamp(wound, -30.0, 30.0) : wound; // a foot that hangs straight down has no direction
				foot.YawDrifts = foot.Fresh ? 0.0 : Wrap(turned - foot.OffYaw) / dt;
				foot.Fresh = false;
				foot.OffYaw = turned;
				const double apart = Length(Flat(foot.Shown - in.Position));
				foot.Rests = held ? foot.Rests - dt : .1;
				const bool nears = apart < 90.0 && Dot(Flat(foot.Shown - in.Position), in.Velocity) > 0.0; // he turned round and comes back to it
				const bool lands = foot.Rests > 0.0 && (speed < 60.0 ? !held || nears : (!foot.Late && apart < 75.0) || nears); // it stands for a moment at least, and the next step is a whole one
				const double far = std::hypot(foot.Off.x, foot.Off.y);
				// Who sets off falls forward over his feet, and the one that is further behind catches him. It doesn't wait until he is gone.
				const Vec3 way = Normalized(Flat(in.Velocity));
				const double ahead = Dot(Flat(foot.Shown - in.Position), way), other = Dot(Flat(Feet[1 - i].Shown - in.Position), way);
				const bool falls = Model && Pushes > .5 && speed > 40.0 && !Sprints && Feet[1 - i].Holds && (ahead < other || (ahead == other && i == 0)) && other < 12.0;
				// Too far off where his movement has it, he takes a step. Who doesn't run keeps one boot on the ground meanwhile.
				// Who leans round a corner leaves both where they are: his hips go out between them.
				const bool slow = speed < 60.0, leans = speed < 15.0 && std::fabs(pose.Lean.AngleDeg) > 1.0 && std::fabs(foot.OffYaw) < 75.0, goes = !lands && (!leans || foot.Late) && ((!stands && (!slow || far > 12.0 || std::fabs(foot.OffYaw) > 25.0)) || foot.Late || foot.Steps || falls || far > much + (slow ? 0.0 : 15.0) || std::fabs(foot.OffYaw) > (stays ? 75.0 : 50.0));
				foot.Holds = Sprints ? i == LastDown && (SinceDown < StandsFor() * StepTime || ((speed < 250.0 || Brakes > .5) && !Feet[1 - i].Holds && apart < Lerp(62.0, 50.0, Brakes))) && !foot.Late : !goes || (!Feet[1 - i].Holds && !foot.Late && (speed < 60.0 ? far < 90.0 : apart < 62.0)); // as long as his leg reaches it
				foot.Waits = goes && foot.Holds && !Sprints;
			}
			if (foot.Holds)
			{
				foot.From = foot.Shown;
				foot.Air = foot.Lifts = 0.0;
				foot.Aimed = false;
				foot.Next = foot.Steps ? .3 : .22;
				// Running it is thrown off at once, or his leg would be torn.
				foot.Flies = Sprints ? Flat(in.Velocity) * .08 : Vec3{};
				foot.Pulls = Sprints ? Flat(in.Velocity) * (1.2 / StepTime) : Vec3{};
			}
			else
			{
				foot.Air += dt;
				const double tall = ball[i].z - lifts;
				const Vec3 more = round.Back() * ball[i] - simply[i];
				Landing next = Sprints ? Treads(i, more, in, dt) : Foresees(i, more, in);
				if (stands && !Sprints)
				{
					// It should be down already. That is a step too, and no gliding.
					next.In = std::max(foot.Next - dt, 0.0);
					next.At = foot.Steps ? at : next.At;
					next.Simply = Flat(at);
					next.Goes = {};
					next.Down = Stood - tall;
					next.Falls = 0.0;
				}
				else if (!Sprints)
				{
					// Who walks is never in the air. So the boot that has been up longer comes down now, and none stays up for longer than a step lasts.
					const double lasts = Lerp(Lerp(.75, .55, Ramp(speed, 60, 200)), .3, Pushes), most = !Feet[1 - i].Holds && foot.Air > Feet[1 - i].Air && (Feet[1 - i].Air > .08 || (Model && Feet[1 - i].Air > 0.0)) ? foot.Next - dt : lasts - foot.Air;
					// Nor does he come further over the other leg than it reaches: before that he catches himself with this one.
					const Vec3 gone = Flat(in.Position - Feet[1 - i].Shown);
					const double reaches = Feet[1 - i].Holds && speed > 60.0 ? std::max((48.0 - Dot(gone, in.Velocity) / speed) / speed, .06) : 1e9;
					// Wants the other one to go already, it waits for this one, so this one is quick.
					const double waits = Feet[1 - i].Waits && Feet[1 - i].Holds ? std::max(std::min(foot.Next, .13) - dt, 0.0) : 1e9;
					const double soon2 = std::min({next.In, std::max(most, 0.0), reaches, waits});
					next.At = next.At + Flat(in.Velocity) * (soon2 - next.In);
					next.In = soon2;
				}
				if (!Sprints)
				{
					// Who gets faster is further by then than his movement has him. The boot has to come down ahead of him, or it is torn away again at once.
					const Root lands = After(next.In);
					const Vec3 goes = Yawed(After(next.In + .06).At - lands.At, Turned) * (1.0 / .06), way = Normalized(Flat(goes)), body = in.Position + Yawed(lands.At, Turned);
					const double fast = Length(Flat(goes));
					const double ahead = Dot(Flat(next.At - body), way);
					next.At = next.At + way * (Clamp(ahead, Lerp(.08 * fast, 40.0 * Ramp(fast, 30, 180), Brakes), Lerp(52.0, 36.0, Pushes)) - ahead) * std::max(Ramp(fast, 130, 190), Brakes); // to brake, each foot is set down well in front
					// Nor further than his leg reaches, on any side.
					next.At = body + Short(Flat(next.At - body), 58.0) + Vec3{0, 0, next.At.z - body.z};
				}
				if (!Sprints && !foot.Steps && !foot.Aimed && speed > 20.0 && foot.Goes.z < -15.0 && foot.Shown.z - in.Position.z - foot.Rise < Stood + 6.0)
				{
					// He stops sooner than this step thought. A boot that is nearly down and past its place comes down where it is, and never goes back for it.
					const Vec3 way = Normalized(Flat(in.Velocity)), where = Flat(foot.Shown + foot.Flies * .03);
					if (Dot(Flat(next.At) - Flat(foot.Shown), way) < -3.0 && Dot(where - Flat(in.Position), way) > 0.0 && Length(where - Flat(in.Position)) < 58.0)
					{
						foot.Aimed = true;
						foot.Spot = {where.x, where.y, next.At.z};
						next.In = std::min(next.In, .1);
						foot.Next = next.In + dt;
					}
				}
				if (!foot.Steps)
				{
					// The last moment of a step is not changed any more, or it would go after a place that runs away. It is down soon, and the next one is better.
					if (!foot.Aimed && next.In < (Sprints ? .07 : .12))
					{
						foot.Aimed = true;
						foot.Spot = next.At;
					}
					else if (foot.Aimed)
					{
						next.At = foot.Spot;
						next.In = Sprints ? next.In : std::max(foot.Next - dt, 0.0);
					}
				}
				// A foot goes through the air so that it jerks as little as it can: softly off, and softly down just where and when it shall stand.
				const Vec3 shown{foot.Shown.x, foot.Shown.y, 0}, left = Vec3{next.At.x, next.At.y, 0} - shown, ends = Sprints ? next.Goes : Vec3{};
				if (!Sprints)
				{
					// A boot that is fast and nearly there has no time left, whatever he had in mind: it would swing far over the place and back.
					next.In = std::min(next.In, std::max(3.2 * Length(left) / std::max(Length(foot.Flies), 1.0), .1));
				}
				// On the run the beat does not wait.
				const double flat = Sprints ? std::max(next.In, dt) : Lasts(left, foot.Flies, foot.Pulls, ends, std::max(next.In - .02, dt)), u = std::min(dt / flat, 1.0);
				const Swing swing(left, foot.Flies, foot.Pulls, ends, flat);
				const Vec3 put = shown + swing.Place(u);
				foot.Flies = Short(swing.Speed(u), 1800.0);
				foot.Pulls = Short(swing.Pull(u), 25000.0);
				foot.Off.x = put.x - at.x;
				foot.Off.y = put.y - at.y;
				next.In = std::max(next.In, flat - dt);
				const double within = std::max(next.In, .05);
				Nears(foot.Off.z, foot.Drifts.z, next.Down, -next.Falls, within, dt);
				const double turned = foot.OffYaw;
				Nears(foot.OffYaw, foot.YawDrifts, next.OffYaw, 0.0, within, dt);
				foot.OffYaw = turned + Clamp(foot.OffYaw - turned, -480.0 * dt, 480.0 * dt);
				foot.YawDrifts = Clamp(foot.YawDrifts, -480.0, 480.0);
				if (foot.Phase > .8 && next.In > .1 && !Sprints && Feet[1 - i].Holds)
				{
					// It was nearly down and has to go on: that is another step.
					foot.Phase = 0.0;
					foot.From = foot.Shown;
				}
				foot.Next = next.In;
				// The further it goes, the higher.
				const double far = std::hypot(next.At.x - foot.From.x, next.At.y - foot.From.y);
				foot.Lifts += (Clamp(1.5 + .13 * far, 1.5, 8.0) * (1.0 - Bounds) + Lerp(14.0, 24.0, Ramp(speed, 280, 600)) * Bounds - foot.Lifts) * (1.0 - std::exp(-dt / .03));
			}
			sole[i] = Turning::About({0, 0, 1}, foot.OffYaw) * out.Turns[bone];
			const Vec3 slopes = Yawed(foot.Normal, -in.YawDeg);
			sole[i] = Turning::Between({0, 0, 1}, slopes).Share(Clamp(1.4 - (ball[i].z - lifts - 5.0) / 14.0, 0.0, 1.0)) * sole[i];
			goal[i] = ball[i] + Yawed(foot.Off, -in.YawDeg);
			// The take lies on whatever is under the foot.
			foot.Phase = foot.Holds ? 0.0 : foot.Phase + (1.0 - foot.Phase) * std::min(dt / std::max(foot.Next + dt, dt), 1.0);
			const double swings = foot.Phase, brief = Clamp(22.0 * (foot.Air + foot.Next) * (foot.Air + foot.Next), 0.0, 1.0); // a short step has no time to go high
			// A boot in the air does not drag. On the run its heel swings up behind him first, and then it passes the other leg low and goes ahead low.
			const double arc = std::pow(4.0 * swings * (1.0 - swings), 1.3), kicks = Profile(RunLifts, swings);
			// A step that begins anew close over the ground doesn't throw it up in one frame.
			const double wants = (foot.Lifts * Lerp(arc, kicks * brief, Bounds) - foot.Clear) / dt;
			foot.Lifted = std::min(wants, std::max(foot.Lifted, 0.0) + 9000.0 * dt);
			foot.Clear += foot.Lifted * dt;
			const double over = goal[i].z - lifts - Stood - foot.Clear, soft = .6 * foot.Clear;
			foot.Points = Bounds > .001 ? foot.Points : foot.Holds ? foot.YawDeg : yaw + foot.OffYaw;
			if (Bounds > .001)
			{
				// The sole goes with that: toes down behind him, up a little before they come down.
				// Before it leaves the ground its heel is up already.
				const double tips = foot.Holds ? RunTips[0] * Smooth(Ramp(SinceDown / (StandsFor() * StepTime), .4, 1.0)) * (Sprints ? 1.0 : 0.0) : Profile(RunTips, swings) * Lerp(.5, 1.0, brief);
				const double tip = (tips - foot.Tips) * (1.0 - std::exp(-dt / .02)) / dt, most = std::max(foot.Tipped, 0.0) + 40000.0 * dt;
				foot.Tipped = std::min(tip, most); // the heel doesn't fly up at once either
				foot.Tips += foot.Tipped * dt;
				// As it leaves the ground it turns to where he runs, and not in one frame.
				foot.Points += Clamp(Wrap((foot.Holds ? foot.YawDeg : Turned + (i == 0 ? -5.0 : 5.0)) - foot.Points) * (1.0 - std::exp(-dt / .05)), -600.0 * dt, 600.0 * dt);
				const Turning runs = Turning::About({0, 0, 1}, Wrap(foot.Points - in.YawDeg)) * Turning::About({0, 1, 0}, foot.Tips);
				sole[i] = (runs * sole[i].Back()).Share(Bounds) * sole[i];
			}
			goal[i].z = Stood + foot.Clear + .5 * (over + std::sqrt(over * over + soft * soft)) + foot.Rise;
			if (foot.Gap.z > 1e8)
			{
				foot.Gap = {0, 0, foot.Shown.z - in.Position.z - goal[i].z};
				foot.Falls = Vaulted ? 0.0 : foot.Goes.z;
				foot.Gap.z += foot.Falls * dt;
			}
			else
			{
				Rest rest{{foot.Gap.z, 0, 0}, {foot.Falls, 0, 0}};
				rest.Step(21.0, dt);
				foot.Gap.z = rest.X.x;
				foot.Falls = rest.V.x;
			}
			foot.Gap.x = foot.Gap.y = 0.0;
			foot.Fresher = foot.Fades ? 1.0 : foot.Fresher * std::exp(-dt / .12);
			goal[i].z += foot.Gap.z;
			const Vec3 shown = in.Position + Yawed(goal[i], in.YawDeg);
			foot.Goes = Started ? (shown - foot.Shown) * (1.0 / dt) : Vec3{};
			foot.Shown = shown;
			Untwist(foot, sole[i], in.YawDeg, dt);
			goal[i] = goal[i] - sole[i] * (All->Place(bone + 1) - All->Place(bone)); // the ankle
		}

		Vaulted = in.Over || !in.Polish.Feet;
		Played = Plays;
		PlayedIn = Switches;
		WasReal = Real() && !in.Over && !plans;

		// In short steps the model only skims the ground with his boots. He lifts them as far as anybody would.
		const double slow = plans || Real() || in.Over || !in.Polish.Feet ? 0.0 : 1.0 - Ramp(speed, 150, 260);
		for (int i = 0; i < 2; ++i)
		{
			Sole& foot = Feet[i];
			const double over = foot.Shown.z - in.Position.z - foot.Rise - Stood;
			const double high = foot.Holds ? 0.0 : slow * 4.5 * Ramp(Length(Flat(foot.Goes)), 15, 90) * (1.0 - Ramp(over, 4, 10));
			Rest rest{{foot.Raises - high, 0, 0}, {foot.Raised, 0, 0}};
			rest.Step(foot.Holds ? 70.0 : 45.0, dt);
			foot.Raises = std::max(rest.X.x + high, 0.0);
			foot.Raised = rest.V.x;
			goal[i].z += foot.Raises;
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
			const double lift = plans ? 0.0 : Clamp((lacks(goal[i]) + 2.0) * 3.6, 0.0, 38.0); // on a stair it does as much as it has to already
			Rest heel{{foot.Heel - lift, 0, 0}, {foot.Heels, 0, 0}};
			heel.Step(plans ? 45.0 : Lerp(45.0, 16.0, foot.Fresher), dt);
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
			sinks = std::max(sinks, lack * Lerp(Lerp(.35, 1.0, Now.Stands[i]), foot.Holds ? 1.0 : .1, Brakes)); // a leg that he only draws after him doesn't pull him down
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
			Vec3 middle, end;
			const Vec3 out2 = Reach(out, joints, hip, goal[i], middle, end, Started ? &Feet[i].Knee : nullptr, 14.0 * dt);
			joints[knee] = middle;
			joints[ankle] = end;
			out.Turns[ankle] = sole[i];
			joints[ankle + 1] = end + sole[i] * (All->Place(ankle + 1) - All->Place(ankle));
			// The toes lie flat on the ground as long as they stand.
			out.Turns[ankle + 1] = !plans ? Turning::About({0, 0, 1}, Feet[i].OffYaw) * out.Turns[ankle + 1] : Turning::About({0, 0, 1}, Wrap(Steps.Of(i).YawDeg - in.YawDeg)) * Turning::About({0, 1, 0}, Steps.Of(i).ToesDeg);
			// On the run they bend only as far as the heel is up over them, and in the air they hang straight on the boot.
			Feet[i].Bends += ((Feet[i].Holds ? std::max(Feet[i].Tips, 0.0) + Feet[i].Heel : 0.0) - Feet[i].Bends) * (Feet[i].Holds ? 1.0 : 1.0 - std::exp(-dt / .04));
			out.Turns[ankle + 1] = (sole[i] * Turning::About({0, 1, 0}, -Feet[i].Bends) * out.Turns[ankle + 1].Back()).Share(Bounds) * out.Turns[ankle + 1];
			hinge[i] = Normalized(Cross(out2, end - joints[hip])); // to his right
			Feet[i].Thigh = in.Position + Yawed(joints[hip], in.YawDeg);
			Feet[i].Ankle = in.Position + Yawed(end, in.YawDeg);
			Feet[i].Tip = std::asin(Clamp(-(sole[i] * Vec3{1, 0, 0}).z, -1.0, 1.0)) * RadToDeg;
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
			const double hung = rifle * Calms * .85;
			const Vec3 breast = joints[Spine2] + out.Turns[Spine2] * (Vec3{0, 0, 128} - All->Place(Spine2));
			out.Gun += (breast + Vec3{30, -8, -11} - out.Gun) * hung;
			out.GunTurn = Turning::Between(out.GunTurn * Vec3{1, 0, 0}, {.35, -.53, -.77}).Share(hung) * out.GunTurn;
			const Vec3 barrel = out.GunTurn * Vec3{1, 0, 0}, top{.5, -.6, .62};
			out.GunTurn = Turning::Between(out.GunTurn * Vec3{0, 0, 1}, top - barrel * Dot(top, barrel)).Share(hung) * out.GunTurn;
			// On the run he keeps it below his chin and the muzzle off the horizon.
			const double carried = std::max(rifle * in.Carry, Bounds) * (1.0 - hung) * (1.0 - Aims);
			const double rises = std::asin(Clamp((out.GunTurn * Vec3{1, 0, 0}).z, -1.0, 1.0)) * RadToDeg, high = out.Gun.z - joints[Spine2].z;
			const Vec3 across = Normalized(Vec3{(out.GunTurn * Vec3{0, 1, 0}).x, (out.GunTurn * Vec3{0, 1, 0}).y, 0}, {0, 1, 0});
			out.GunTurn = Turning::About(across, std::max(rises + Lerp(16.0, 32.0, Bounds), 0.0) * Lerp(.8, .9, Bounds) * carried) * out.GunTurn;
			out.Gun.z -= std::max(high - 8.0, 0.0) * .7 * carried;
			if (in.Over)
			{
				// Held in one hand, with the muzzle up and clear of the wall.
				const double up = in.Over->Clears();
				out.GunTurn = Turning::Between(out.GunTurn * Vec3{1, 0, 0}, {.72, -.2, .66}).Share(up) * out.GunTurn;
				const Vec3 muzzle = out.GunTurn * Vec3{1, 0, 0}, above{-.6, -.25, .75};
				out.GunTurn = Turning::Between(out.GunTurn * Vec3{0, 0, 1}, above - muzzle * Dot(above, muzzle)).Share(up) * out.GunTurn;
			}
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
		if (in.Over)
		{
			Prop(bones, *in.Over, Wrap(world.Over->YawDeg() - world.YawDeg));
		}
		// Gait has whoever sits, and whoever is still coming round.
		const double rises = 1.0 - Ramp(std::max(in.Down / GoneAt, pose.Bones.Limp), 0.0, 1.0);
		bones.Limp = pose.Bones.Limp;
		pose.Bones = Gait::Mixed(pose.Bones, bones, rises);
		pose.TurnedDeg *= 1.0 - rises;
		pose.Sway = {};
		pose.Sway = pose.Bones.Head.Point({8, 0, 165}) - pose.EyePoint() - (Left ? Vec3{Off.x, -Off.y, Off.z} : Off);
	}

	/** The arm without the gun: its hand lies flat on the wall and he goes over it. */
	void Prop(BodyBones& bones, const Vaulting& over, double off) const
	{
		const int free = Left ? 1 : 0;
		const double out = Left ? 1.0 : -1.0;
		bones.Swinging = true;
		for (int i = 0; i < 2; ++i)
		{
			const double side = i == 0 ? -1.0 : 1.0;
			bones.Shoulder[i] = bones.Chest.Point({0, 18.5 * side, 141});
			bones.FreeElbow[i] = bones.Chest.Point({-4, 26.0 * side, 117});
			bones.FreeHand[i] = {bones.Chest.Point({18, 24.0 * side, 108}), bones.Chest.Z, bones.Chest.Y, bones.Chest.X * -1.0};
		}
		const Vec3 hand = over.Hand(), ahead = Yawed({1, 0, 0}, off), right = Yawed({0, 1, 0}, off);
		// The palm down, the fingers over the wall and a little outwards.
		const Vec3 fingers = Normalized(ahead + right * (.35 * out)), z = fingers * -1.0, y{0, 0, out}, wrist = ahead * (hand.x - 8.0) + right * (-hand.y * out) + Vec3{0, 0, hand.z + 5.0};
		const Vec3 shoulder = bones.Shoulder[free], line = wrist - shoulder;
		const double far = Clamp(Length(line), 20.0, 50.6), along = (far * far + 26.0 * 26.0 - 25.5 * 25.5) / (2.0 * far);
		const Vec3 way = Normalized(line, {0, 0, -1}), sticks = ahead * -.8 + right * (.6 * out);
		bones.FreeElbow[free] = shoulder + way * along + Normalized(sticks - way * Dot(sticks, way), ahead * -1.0) * std::sqrt(std::max(26.0 * 26.0 - along * along, 0.0));
		bones.FreeHand[free] = {shoulder + way * far, Cross(y, z), y, z};
		bones.Off[free] = over.Leans();
	}

	/** How far he turns side on behind a stock, and the hollow of the shoulder where it goes, on the chest of who stands upright. */
	static constexpr double SideOnDeg = 32.0;
	static constexpr Vec3 Pocket{12.5, 13.5, 140};
	enum { HipPlace = TakeJoints::Count, GunPlace, GunTurns, RestCount };
	static constexpr double HeadBows = 9.0; // degrees, a shooter's head below his barrel
	static constexpr double Sprinted = 385.0, Strolled = 130.0; // cm/s, as fast as they ran and walked in the captures
	const Takes *All = nullptr, *Caught = nullptr;
	bool Halts = false, Halted = false;
	double Gazes = 0.0; // how far up he looks
	double StoodFor = 0.0, Sets = 0.0; // so long he has stood still, in seconds
	bool WasReal = false;
	bool Started = false, Left = false, Changed = true;
	double At = -1.0, Yaw = 0.0, Turned = 0.0, Since = 0.0, LastDt = 1.0 / 60.0, Slope = 0.0, Ratio = 1.0, Long = 1.0, Paced = 1.0;
	double Stairs = 0.0, Aims = 0.0, AimYaw = 0.0, AimPitch = 0.0, Looks = 0.0, Nods = 0.0, Climbs = 0.0, Calms = 0.0, Settles = 0.0, Idles = 0.0, Bored = 0.0, Stretches = 0.0, Own = 0.0, Leans = 1.0, Straight = 0.0, Sinks = 0.0, Faced = 0.0, Level = 0.0, Levels = 0.0, Hops = 0.0;
	int Needs = 0, Switches = 0;
	double Goes = -1.0;
	int Plays = 0, GoesOn = 0;   // which reel: 0 the takes, 1 and 2 what was made last
	Takes Reels[2];
	StairSteps Steps;
	double OnSteps = 0.0, Evens = 0.0;
	double Slopes[3] = {};       // of the ground that they were made for
	int Fails = 0;       // answers in a row that were of no use
	bool Waiting = false, Ducks = false, Steepens = false, Strolls = false; // he stays where he is, or goes down or up
	double Bends = 0.0;  // how upright his back is at the most bent, in what the model is given
	double Stuck = 0.0;  // so long nothing is left of what was made, in seconds
	enum { ByTake, Comes, Props, Lands } Over = ByTake; // over a wall: nothing made yet, on his way to put the hand on it, or down from it
	int OverFrom = 0, OverNext = 0; // the frames of the take where that begins, and where the next will
	double OverYaw = 0.0;
	bool Refused = false; // the model has too much to do
	bool Watched = true, OnStair = false;
	double Alone = 0.0;  // so long he does not ask, in seconds
	double Rounds = 0.0; // the side by which he turns round
	double Hurries[3] = {1.0, 1.0, 1.0}; // how much faster than made they are played
	BrickEngine* Model = nullptr;
	std::optional<Bricks> Question;
	bool Smooths = true, HadPlan = false, Vaults = false, Vaulted = false;
	int Played = 0, PlayedIn = 0; // what moved him in the last frame
	Rest HipGap, Bounce;
	bool Sprints = false; // one boot after the other comes down in the beat of his run
	int LastDown = 0;     // which did last
	double Beside = 0.0; // how far his hips go aside behind the stock when he doesn't lean
	double Strides = 0.0, Bounds = 0.0, StepTime = .3, SinceDown = 0.0, Due = .3, Brakes = 0.0, Pushes = 0.0, SpeedWas = 0.0;
	double HipsWere = 0.0, HipsRise = 0.0;
	std::shared_ptr<const BrickAnswer> Answer;
	double Waits = 0.0, Waited = .08; // for answers, in seconds
	int Asked = -1, AskedFrom = 0, AskedIs = 0;
	double AskedSlope = 0.0, AskedLean = 0.0, Leant = 0.0, AskedHigh = 0.0, High = 0.0, Hangs = 0.0, Raised = 0.0, Ahead = 0.0, Lacks = 0.0, AskedHurry = 1.0, Hurry = 1.0, Rises = 0.0;
	Root Soon[3]; // where he will be in 1/3, 2/3 and 1 second
	Vec3 Knows; // how the ground rises for which his movement was made, in the world
	double Stretch = 1.0;
	Vec3 Reaches, Off, Last, Before, Wanted, Pushing, Heading, Along{1, 0, 0};
	TakePose Now, Then, Shown;
	Rest Rests[RestCount], Sinking;
	Sole Feet[2];
	Vec3 Places[TakeJoints::Count];
	ShapeFrame Gun;
};
}
