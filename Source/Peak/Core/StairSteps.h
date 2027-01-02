// How he goes on a stair. Movement made for a slope knows no single steps: its feet glide and go through edges. So here he looks at the
// steps before him, takes one, two or three of them at a time as his pace asks for, and picks a place on them for each foot. The leg
// swings there from the hip and the knee, as evenly as it can: in every frame it is asked again how it gets from how it moves now to
// how it has to stand then, and the knee folds as much more as the edges between need. Nothing of it is a recorded movement.
// The rest of him is as made.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "PeakMath.h"

namespace PeakCore
{
struct StairWalk
{
	Vec3 Position;          // he, on whatever step he is
	Vec3 Way{1, 0, 0};      // where he goes, level
	double Speed = 0.0;     // cm/s
	double Wants = 0.0;     // and how fast he is about to go
	double FaceDeg = 0.0;   // where his hips face
	Vec3 Balls[2];          // of his feet, the left one first, as they are shown now
	bool Stands[2] = {};
	Vec3 Thighs[2], Ankles[2]; // the upper and the lower end of his legs, as they are shown now
	double Tips[2] = {};    // how far his heels are up, in degrees
	Vec3 Likes[2];          // where the movement that was made for him has them, and whether they stand there
	bool LikesToStand[2] = {};
	bool Stays = false;     // he is not to go by this now, whatever is under him
	Vec3 Heads;             // where he wants to go, which in a turn is not yet where he goes
	bool Waits = false;     // behind a stair he goes on by his own steps until somebody else takes him
};

class StairSteps
{
public:
	struct Foot
	{
		bool Stands = false;
		Vec3 Ball;            // where it is
		double YawDeg = 0.0;
		double TipDeg = 0.0;  // the heel is up by this
		double ToesDeg = 0.0; // and his toes point down by this
		Vec3 From, Spot;      // where it left and where it goes
		bool Fixed = false;   // it knows its step
		bool Torn = false;    // it left before its time, because the leg could reach no further
	};

	bool On() const { return Goes; }
	/** The last step is behind him, and another movement may have him. */
	bool Behind(double since = .03) const { return Goes && Past > since; }
	/** From 0 to 1 while he comes to the first step of a stair that goes up. */
	double Begins() const { return NearsUp ? 1.0 - Ramp(Nears, 40.0, 150.0) : 0.0; }
	double Next() const { return Nears; }
	/** There is a stair under him or right ahead. */
	bool Near() const { return About; }
	void Stop() { Goes = false; }
	const Foot& Of(int side) const { return Feet[side]; }
	/** So fast in cm/s he goes there who would go that fast on the flat: people walk up step by step, and run up two at a time. */
	double Fastest(double flat) const
	{
		const bool on = Goes && Past < .8;
		if (!on && Nears > 1e8 && !Between)
		{
			return 1e9;
		}
		const double walks = Ramp(flat, 100.0, GuardWalks), runs = Ramp(flat, GuardWalks, 480.0);
		const double there = std::min(flat, Lerp(Lerp(Lerp(66.0, 122.0, walks), FastDown, runs), Lerp(Lerp(60.0, 112.0, walks), FastUp, runs), on ? Climbs : NearsUp ? 1.0 : 0.0));
		// He slows down before the first step, so that the steps that he plans for it are not too long for it.
		if (on || Between)
		{
			return std::min(flat, there + (Between ? 30.0 : 300.0 * Past)); // behind it he gets faster with his next steps, not at once
		}
		return std::min(flat, std::sqrt(there * there + 2.0 * Lerp(200.0, Braking, runs) * std::max(Nears - Lerp(90.0, 65.0, runs), 0.0)));
	}
	/** Of the ground seen past single steps, with the up and down of his own steps in it. */
	double Hips() const { return Height; }
	/** How many steps he takes at a time. */
	int Takes() const { return Count; }
	/** For tests: how often he chose a place for a boot, and how often there was no good one. */
	mutable int Places = 0, Poor = 0;

	/** Each frame. The ground gives the height under a place near a height, and finds nothing that is much higher or lower than that. */
	template <typename High>
	void Update(const StairWalk& walk, double dt, const High& ground)
	{
		StairWalk he = walk;
		// Who stops on a stair brings down the boot that is in the air, and then both stay where they are until he goes on.
		const bool slow = he.Speed <= 25.0, turned = Goes && Halts && !slow && Dot(he.Way, LastWay) < .5;
		he.Way = Goes && slow ? LastWay : he.Way;
		LastWay = he.Way;
		Halts = Goes && slow && Past <= 0.0 && !he.Stays;
		// Several steps ahead the ground is further down or up than anybody looks from here, so he looks along the stair, step by step.
		Passes += dt;
		const auto look = [&](const Vec3& p, double near) { return Seek(p, near, ground); };
		Line[Here] = look(he.Position, he.Position.z);
		for (int i = Here + 1; i < Along; ++i)
		{
			Line[i] = look(he.Position + he.Way * ((i - Here) * Apart), Line[i - 1]);
		}
		for (int i = Here - 1; i >= 0; --i)
		{
			Line[i] = look(he.Position + he.Way * ((i - Here) * Apart), Line[i + 1]);
		}
		Nears = 1e9;
		for (int i = Here + 1; i < Along - 7 && Nears > 1e8; ++i)
		{
			const double rises = Line[i + 7] - Line[i - 1];
			if (std::fabs(Line[i] - Line[i - 1]) > 5.0 && std::fabs(rises) > 24.0)
			{
				Nears = (i - Here) * Apart;
				NearsUp = rises > 0.0;
			}
		}
		// On a landing he comes round to the next flight. He has to be slow there too, and not only when he is round.
		if (Length(he.Heads) > .5 && Dot(he.Heads, he.Way) < .94)
		{
			double last = Line[Here];
			for (int i = 1; i < 20; ++i)
			{
				const double next = look(he.Position + he.Heads * (i * Apart), last);
				if (std::fabs(next - last) > 5.0 && i * Apart < Nears)
				{
					const double more = look(he.Position + he.Heads * ((i + 5) * Apart), look(he.Position + he.Heads * ((i + 2) * Apart), next));
					if (std::fabs(more - last) > 24.0)
					{
						Nears = i * Apart;
						NearsUp = more > last;
						break;
					}
				}
				last = next;
			}
		}
		// Nor does anybody run fast over the few feet between two flights. He remembers the one he left, and sees the other one beside his way.
		Since = Past > 0.0 || !Goes ? Since + dt : 0.0;
		Glances = Glances > 0 ? Glances - 1 : 0;
		if (Since > 0.0 && Since < 2.0 && Nears > 1e8)
		{
			const Vec3 goes = Length(he.Heads) > .5 ? he.Heads : he.Way, aside{-goes.y, goes.x, 0};
			// One look a frame, or it would be hundreds at once.
			{
				const int i = Looked = (Looked + 1) % 10;
				const Vec3 at = he.Position + goes * ((i / 2) * 50.0);
				const double way = i % 2 == 0 ? 1.0 : -1.0;
				double last = Line[Here];
				int ups = 0;
				for (double far = 40.0; far < 170.0; far += 14.0)
				{
					const double next = look(at + aside * (way * far), last), steps = next - last;
					ups += std::fabs(steps) > 8.0 && std::fabs(steps) < 26.0 ? (steps > 0.0 ? 1 : -1) : 0;
					last = next;
				}
				Glances = std::abs(ups) > 2 ? 12 : Glances;
				NearsUp = std::abs(ups) > 2 ? ups > 0 : NearsUp;
			}
		}
		Between = Glances > 0;
		const auto high = [&](const Vec3& p)
		{
			const int at = Here + static_cast<int>(std::lround(Dot(p - he.Position, he.Way) / Apart));
			return look(p, Line[std::clamp(at, 0, Along - 1)]);
		};
		// Is there a stair about him?
		double low = 1e9, top = -1e9, first = 0.0; // and where it begins, he looks at the step behind it too
		const int ahead = std::clamp(static_cast<int>(he.Speed * Sees / 11.0), 7, 17);
		for (int i = -4; i <= ahead + 4; ++i)
		{
			const double here = high(he.Position + he.Way * (i * 11.0));
			first = i == ahead + 1 ? top - low : first;
			low = std::min(low, here);
			top = std::max(top, here);
		}
		top = first > 8.0 ? top : low + first;
		const Vec3 face = Aside(he.FaceDeg, 0.0, 1.0);
		const bool was = Goes && !turned;
		About = top - low > 8.0;
		Goes = !he.Stays && (Halts || he.Speed > (was ? 25.0 : 45.0)) && std::fabs(Dot(face, he.Way)) > .6;
		if (top - low > (was ? 8.0 : 24.0))
		{
			Past = 0.0;
			Came = he.Speed;
		}
		else
		{
			// Behind the last step he goes on like this until his feet are where the other movement has them too.
			Past += dt;
			Came = std::max(Came, he.Speed);
			bool fits = !he.Waits;
			for (int side = 0; side < 2; ++side)
			{
				fits = fits && he.Stands[side] == he.LikesToStand[side] && std::hypot(he.Likes[side].x - he.Balls[side].x, he.Likes[side].y - he.Balls[side].y) < FitCm + FitMore * Past;
			}
			Goes = Goes && was && !fits && Past < PastMost && he.Speed > Came * .9; // who stops there stops by the other one
		}
		if (!was)
		{
			// So he knows how his legs move when he comes to one.
			for (int side = 0; side < 2; ++side)
			{
				const Vec3 thigh = he.Thighs[side] - LastAt, ankle = he.Ankles[side] - LastAt;
				Swings[side].Follow(Bent({Dot(thigh, he.Way), thigh.z}, {Dot(ankle, he.Way), ankle.z}), he.Tips[side], dt);
			}
		}
		LastAt = was ? LastAt : he.Position - he.Way * (he.Speed * dt);
		if (!Goes)
		{
			LastAt = he.Position;
			Swings[0].Was = he.Balls[0];
			Swings[1].Was = he.Balls[1];
			return;
		}
		// Who comes running brakes before he goes up or down, and his steps get shorter in time with that.
		Brakes = was && dt > 0.0 ? Brakes + ((he.Speed - Was) / dt - Brakes) * (1.0 - std::exp(-dt / .04)) : 0.0;
		Was = he.Speed;
		const double slows = std::max(he.Wants, 60.0), fast = Past <= 0.0 && he.Speed > slows + 10.0 ? slows : he.Speed * .6, brakes = he.Speed > fast && fast > he.Speed * .6 ? std::min(Brakes, -500.0) : std::min(Brakes + 60.0, 0.0);
		const Pace pace{he.Speed, fast, brakes};
		const double rises = Level(he.Position + he.Way * 25.0, he.Way, high) - Level(he.Position - he.Way * 25.0, he.Way, high);
		Climbs = Ramp(rises, -15.0, 15.0);
		const double run = Ramp(he.Speed, 150.0, 290.0), up = Clamp(rises / 25.0, -1.0, 1.0);
		Measure(he, high);
		// Whole steps, or every foot would land somewhere else on its step. He does not change his mind for a little.
		const double longest = Past > 0.0 ? 118.0 : 76.0, likes = Clamp(.27 * he.Speed, 20.0, longest) / Tread; // behind the stair his steps get as long as he gets fast
		if (!was || std::fabs(likes - Count) > .62)
		{
			Count = std::clamp(static_cast<int>(std::lround(likes)), 1, std::max(static_cast<int>(longest / Tread), 1));
		}
		const double wanted = Past > 0.0 ? likes * Tread : Count * Tread;
		Long = was ? Long + (wanted - Long) * (1.0 - std::exp(-dt / .09)) : wanted;
		// A leg reaches only so far. Who takes longer steps than that flies in between.
		// Going up it leaves sooner and lands further up. Or his hips would have to come down between them, as if he squatted.
		const double ups = std::max(up, 0.0);
		const double stays = std::min(Lerp(.6, .5, run), (Stay - ups * Lerp(10.0, 22.0, run)) / Long), lead = stays * Long + (up > 0.0 ? Lerp(20.0, 22.0, run) : Lerp(-3.0, -13.0, run)) * std::fabs(up); // down he puts it nearly under him, or he would fall onto it
		if (!was)
		{
			Begin(he, Long, stays, lead, high);
		}
		// He takes a step a little sooner or later when that brings his foot to a better place.
		const double lasts = Halts ? std::min(2.0 * Long / std::max(he.Speed, 30.0), 1.0) : 2.0 * Long / std::max(he.Speed, 30.0);
		Early += ((Halts ? 0.0 : Hurries) - Early) * (1.0 - std::exp(-dt / .08));
		const bool rests = Halts && Feet[0].Stands && Feet[1].Stands;
		Rolls += ((rests ? 0.0 : 1.0) - Rolls) * (1.0 - std::exp(-dt / .12));
		Phase += rests ? 0.0 : dt / lasts * (1.0 + Early);
		Phase -= std::floor(Phase);
		Shifts *= std::exp(-dt / .2);

		// His hips go evenly along the stair. The ground is only felt in some places, so what comes of it goes by little jumps, and he doesn't.
		const double seen = Level(he.Position, he.Way, high), climbs = rises / 50.0 * he.Speed;
		Seen = was ? Seen + climbs * dt : seen;
		Drifts = was ? Drifts : 0.0;
		const double past = Seen - seen, drives = Drifts + past * 16.0, calms = std::exp(-16.0 * dt);
		Seen = seen + (past + drives * dt) * calms;
		Drifts = (Drifts - drives * 16.0 * dt) * calms;
		// He comes up over the leg in front and is lowest just when the next one lands.
		const double sways = Lerp(1.6, 2.4, run);
		const auto bobs = [&](double phase) { return -sways * std::cos(2.0 * Pi * (phase * 2.0 - .1)); };
		// And they are only so high that both legs reach: the one behind until its foot leaves, and the one in front when it lands.
		if (was)
		{
			double lacks = 0.0;
			const double turns = Leaves(run, up) * DegToRad;
			for (int side = 0; side < 2; ++side)
			{
				const double part = PartOf(side);
				const Foot& foot = Feet[side];
				const bool flies = part >= stays || foot.Torn;
				if (flies && foot.Stands)
				{
					continue; // it leaves just now and does not know yet where it goes
				}
				const Vec3& stands = flies ? foot.Spot : foot.Ball;
				const double leaves = pace.Takes((flies ? 1.0 - part + stays : stays - part) * 2.0 * Long), lands = pace.Takes((1.0 - part) * 2.0 * Long), along = Dot(stands - he.Position, he.Way);
				const auto needs = [&](double later, double tip)
				{
					const Vec3 there = he.Position + he.Way * pace.Gone(later);
					const Flat ankle = Ankle(along, stands.z, tip * RadToDeg);
					const double gone = ankle.X - Hangs[side].X - pace.Gone(later);
					return Hangs[side].Z + Level(there, he.Way, high) + bobs(Phase + later / lasts) - ankle.Z - std::sqrt(std::max(Straight * Straight - gone * gone, 100.0));
				};
				lacks = std::max(lacks, needs(leaves, turns));
				lacks = std::max(lacks, flies ? needs(lands, TipLands * std::max(-up, 0.0) * DegToRad) : needs(0.0, foot.TipDeg * DegToRad));
			}
			lacks = Lacks = std::min(lacks, Lerp(18.0, Lerp(6.0, 3.0, run), ups));
			const double off = Drop - lacks, moves = Drops + off * 12.0, fades = std::exp(-12.0 * dt);
			Drop = lacks + (off + moves * dt) * fades;
			Drops = (Drops - moves * 12.0 * dt) * fades;
		}
		else
		{
			Drop = Drops = Lacks = 0.0;
		}
		const auto falls = [&](double later) { return Lacks + (Drop - Lacks + (Drops + (Drop - Lacks) * 12.0) * later) * std::exp(-12.0 * later); };
		Height = Seen + bobs(Phase) - Drop;

		for (int side = 0; side < 2; ++side)
		{
			Foot& foot = Feet[side];
			Swing& swing = Swings[side];
			const double part = Halts && foot.Stands ? std::min(PartOf(side), stays - .001) : PartOf(side);
			// Where the upper end of the leg is against the middle of him.
			const Vec3 thigh = he.Thighs[side] - LastAt;
			const Flat hangs{Dot(thigh, he.Way), he.Thighs[side].z - (was ? LastHeight : Height)};
			Hangs[side] = was ? Hangs[side] + (hangs - Hangs[side]) * (1.0 - std::exp(-dt / .05)) : hangs;
			const Flat hip{Hangs[side].X, Hangs[side].Z + Height};
			const double yaw = he.FaceDeg + (side == 0 ? -6.0 : 6.0);
			swing.Moves = (foot.Ball - swing.Was) * (1.0 / dt); // it begins where it is
			swing.Was = foot.Ball;
			if ((up > 0.0 || swing.Joins) && foot.Stands && part > (swing.Joins ? .2 * stays : run > .3 ? .5 * stays : .45) && part < stays)
			{
				// He may have put it down too early. He takes it along before his leg is stretched.
				const Flat ankle = Ankle(Dot(foot.Ball - he.Position, he.Way), foot.Ball.z, foot.TipDeg), later{hip.X + pace.Gone(.05), hip.Z + climbs * .05};
				foot.Torn = foot.Torn || (ankle.X < later.X - (swing.Joins ? 14.0 : 0.0) && std::hypot(ankle.X - later.X, ankle.Z - later.Z) > Straight - 1.0); // over one in front of him he only comes nearer
			}
			foot.Torn = foot.Torn && part >= .2 * stays && part < stays;
			if (part < stays && !foot.Torn)
			{
				if (!foot.Stands)
				{
					foot.Stands = true;
					foot.Spot = foot.Fixed ? foot.Spot : Place(foot.Ball, he.Way, face, up, high);
					swing.Off = foot.Ball - foot.Spot;
					swing.Slides = swing.Moves * std::min(1.0, 350.0 / std::max(Length(swing.Moves), 1.0)); // or its toes would be in the next step
					swing.Lands = foot.TipDeg;
				}
				// It goes on as fast as it came and is soft at its place.
				const double firm = swing.Joins ? 24.0 : 32.0, fades = std::exp(-firm * dt);
				const Vec3 pulls = swing.Slides + swing.Off * firm;
				swing.Off = (swing.Off + pulls * dt) * fades;
				swing.Slides = (swing.Slides - pulls * (firm * dt)) * fades;
				swing.Off.z = std::max(swing.Off.z, 0.0);
				foot.Ball = foot.Spot + swing.Off;
				// The heel comes up ever faster, and is still on its way when the foot leaves.
				const double done = part / stays, rolls = Ramp(done, .42, 1.0);
				foot.ToesDeg *= std::exp(-dt / .03);
				const double heel = Rolls * Leaves(run, up) * rolls * rolls * Lerp(rolls, 1.0, run); // and is thrown up behind him
				if (swing.Joins)
				{
					// A heel that is up already when he begins with this doesn't come down for it.
					swing.Lands = (was ? swing.Lands : foot.TipDeg - heel) * std::exp(-dt / .15);
				}
				foot.TipDeg = heel + swing.Lands * (swing.Joins ? 1.0 : 1.0 - Soft(Ramp(done, 0.0, .35)));
				foot.YawDeg += std::remainder(yaw - foot.YawDeg, 360.0) * (1.0 - std::exp(-dt / .4));
				swing.Follow(Bent(hip, Ankle(Dot(foot.Ball - he.Position, he.Way), foot.Ball.z, foot.TipDeg)), foot.TipDeg, dt);
				continue;
			}
			const bool leaves = foot.Stands || swing.New;
			if (leaves)
			{
				foot.Fixed = foot.Stands = swing.New = false;
				foot.From = foot.Ball;
				swing.Fold = swing.Throw = 0.0;
				swing.Began = part;
				swing.Keeps = swing.Joins;
				swing.Least = foot.Ball;
				swing.Joins = false;
			}
			const double remains = 1.0 - part, left = remains * 2.0 * Long, time = Halts ? remains * lasts : pace.Takes(left) / (1.0 + Early);
			const double t = Clamp((part - swing.Began) / (1.0 - swing.Began), 0.0, 1.0), whole = std::max((1.0 - swing.Began) * lasts / (1.0 + Early), .05);
			Vec3 comes = he.Position + he.Way * ((Halts ? 0.0 : left) + lead) + Aside(he.FaceDeg, side == 0 ? -9.0 : 9.0, 0.0);
			comes = swing.Keeps ? comes + he.Way * Clamp(Dot(swing.Least - comes, he.Way) + 3.0, 0.0, 40.0) : comes; // a boot that was on its way already does not come back
			bool news = leaves;
			if (!foot.Fixed || std::hypot(comes.x - foot.Spot.x, comes.y - foot.Spot.y) > (Count > 1 ? 1.2 : .62) * Tread + 12.0)
			{
				const Vec3 spot = Whole(comes, Feet[1 - side], he.Way, face, up, high);
				// Once it is on its way another step is only for him who would miss this one by far.
				const bool other = std::fabs(spot.z - foot.Spot.z) > 5.0 && t > (Count > 1 ? .22 : .12) && std::hypot(comes.x - foot.Spot.x, comes.y - foot.Spot.y) < .62 * Tread + 12.0;
				if (leaves || (Length(spot - foot.Spot) > 5.0 && !other))
				{
					foot.Spot = spot;
					news = true;
				}
				foot.Fixed = t > .3;
			}
			if (foot.Fixed && left > .2 * Long)
			{
				Hurries = Clamp(-Dot(foot.Spot - comes, he.Way) / left, -Hurry, Hurry);
			}
			// How the leg has to be when the foot lands, and how it moves then over a foot that stands.
			const double lands = TipLands * std::max(-up, 0.0);
			const auto hipAt = [&](double later)
			{
				const Vec3 there = he.Position + he.Way * pace.Gone(later);
				return Flat{Hangs[side].X + pace.Gone(later), Hangs[side].Z + Level(there, he.Way, high) + (Seen - seen) * std::exp(-8.0 * later) + bobs(Phase + later / lasts) - falls(later)};
			};
			const Flat stands = Ankle(Dot(foot.Spot - he.Position, he.Way), foot.Spot.z, lands);
			const Leg end = Bent(hipAt(time), stands), after = Bent(hipAt(time + .02), stands);
			const Leg goes{Clamp((after.Knee - end.Knee) * 50.0, -500.0, 500.0), (after.Hip - end.Hip) * 50.0};
			// He goes on a little differently than he meant to, so he looks again on the way.
			swing.Since += dt;
			if (news || (swing.Since > Again && time > .05))
			{
				swing.Since = 0.0;
				// The new plan goes on exactly from how the leg is and moves now.
				swing.Carry(1.0, t, whole);
				Plan(foot, swing, he, hipAt, end, goes, lands, time, t, whole, face, high);
				swing.Carry(-1.0, t, whole);
			}
			if (time > 1.5 * dt)
			{
				swing.Knee.Go(end.Knee, goes.Knee, time, dt);
				swing.Hip.Go(end.Hip, goes.Hip, time, dt);
				swing.Tip.Go(lands, 0.0, std::max(time - whole * Settled, 2.0 * dt), dt);
			}
			else
			{
				swing.Knee.X = end.Knee;
				swing.Hip.X = end.Hip;
				swing.Tip.X = lands;
			}
			const double now = Clamp(t + dt / whole, 0.0, 1.0), bump = Bump(now, swing.Skew);
			const double folds = swing.Knee.X + swing.Fold * bump;
			const Flat ankle = Foots(hip, {folds > 130.0 ? 130.0 + 18.0 * (1.0 - std::exp((130.0 - folds) / 18.0)) : folds, swing.Hip.X + swing.Throw * bump}); // no knee bends further than that
			foot.TipDeg = swing.Tip.X;
			foot.ToesDeg += (foot.TipDeg * Limp - foot.ToesDeg) * (1.0 - std::exp(-dt / .06));
			const Flat ball = Ball(ankle, foot.TipDeg);
			// What lies across his way.
			const Vec3 across{-he.Way.y, he.Way.x, 0};
			const double aside = Lerp(Dot(foot.From - he.Position, across), Dot(foot.Spot - he.Position, across), Soft(now));
			foot.Ball = he.Position + he.Way * ball.X + across * aside;
			foot.Ball.z = ball.Z;
			if (time <= 1.5 * dt)
			{
				// It just goes on. What is missing now goes while the foot stands already.
				const Vec3 on = swing.Was + swing.Moves * dt, lacks = foot.Spot - on;
				foot.Ball = on + lacks * Clamp(2.0 / std::max(Length(lacks), .1), .4, 1.0);
				foot.Ball.z = std::max(foot.Ball.z, foot.Spot.z);
			}
			else if (leaves)
			{
				// A leg that was stretched too far doesn't reach where the foot is. The foot still goes on from there. On the run it is off too soon for that.
				swing.Off = swing.Was + swing.Moves * dt - foot.Ball;
				swing.Slides = {};
				swing.Off = swing.Off * Ramp(Length(swing.Off), 6.0, 10.0) * (1.0 - run);
				foot.Ball = foot.Ball + swing.Off;
			}
			else
			{
				const double firm = 18.0, fades = std::exp(-firm * dt);
				const Vec3 pulls = swing.Slides + swing.Off * firm;
				swing.Off = (swing.Off + pulls * dt) * fades;
				swing.Slides = (swing.Slides - pulls * (firm * dt)) * fades;
				foot.Ball = foot.Ball + swing.Off;
			}
			foot.YawDeg += std::remainder(yaw - foot.YawDeg, 360.0) * (1.0 - std::exp(-dt / .06));
		}
		LastHeight = Height;
		LastAt = he.Position;
	}

	static constexpr double Sole = 4.7; // the ball of the foot over the ground

private:
	static constexpr double FastUp = 215.0, FastDown = 235.0, GuardWalks = 330.0;
	static constexpr double Apart = 9.0, Cell = 3.0, Keeps = 1.5;
	static constexpr double Braking = 430.0; // in cm/s²
	static constexpr int Here = 12, Along = 48, Cells = 1024;
	// Of his boot, from under the ball: to the tip of the toes, to the end of the heel, and to the ankle. And his legs.
	static constexpr double Toes = 9.0, Heel = 22.5, AnkleBack = 17.5, AnkleUp = 3.0, Thigh = 43.0, Shin = 41.6, Straight = 83.6;
	static constexpr double TipLands = 18.0; // going down he lands on the ball of the foot
	static constexpr double Sees = .36;     // so many seconds before he comes to a stair he goes by it
	static constexpr double Throws = 600.0; // and so fast his feet go at most when he begins with it, in cm/s
	static constexpr double Least = .16;    // no swing that begins there is shorter than this
	static constexpr double Slowest = .5;   // he takes that step slower by this share at most
	static constexpr double Hurry = .16;    // and every later one sooner or later by this
	static constexpr double Stay = 42.0;    // so far he comes over a foot that stands
	static constexpr double Again = .06;    // he looks again after this time whether a swing still goes as he meant
	static constexpr double FitCm = 8.0, FitMore = 50.0, PastMost = 1.6; // behind the last step: so near to the other movement his feet have to be, more loosely every second
	static constexpr double Limp = .35;    // the toes hang by so much of what the heel is up
	static constexpr double Settled = .25; // the last share of a swing, in which the sole lies already as it lands

	/** What was found there, because every place is asked for again and again. */
	struct Found
	{
		int32_t X = 0, Y = 0;
		double Near = 0.0, Z = 0.0, When = -1e9;
	};
	/** Along his way from him, and how high. */
	struct Flat
	{
		double X = 0.0, Z = 0.0;
		Flat operator+(const Flat& o) const { return {X + o.X, Z + o.Z}; }
		Flat operator-(const Flat& o) const { return {X - o.X, Z - o.Z}; }
		Flat operator*(double k) const { return {X * k, Z * k}; }
	};
	/** How far he comes while he brakes, and when he is so far. */
	struct Pace
	{
		double Speed = 0.0, Least = 0.0, Brakes = 0.0;
		double Until() const { return Brakes < -1.0 ? (Least - Speed) / Brakes : 0.0; }
		double Gone(double later) const
		{
			const double until = Until();
			return Brakes >= -1.0 ? Speed * later : later < until ? (Speed + .5 * Brakes * later) * later : .5 * (Speed + Least) * until + Least * (later - until);
		}
		double Takes(double far) const
		{
			const double until = Until(), first = .5 * (Speed + Least) * until;
			return Brakes >= -1.0 ? far / std::max(Speed, 30.0) : far < first ? (Speed - std::sqrt(std::max(Speed * Speed + 2.0 * Brakes * far, 0.0))) / -Brakes : until + (far - first) / std::max(Least, 30.0);
		}
	};
	/** In degrees: how far the knee is bent, and how far the ankle is ahead of the hip. */
	struct Leg
	{
		double Knee = 0.0, Hip = 0.0;
	};
	/** Something that moves and has to be there, and to move like that, in some time. It gets there with as little jerk as possible. */
	struct Reaching
	{
		double X = 0.0, V = 0.0, A = 0.0;
		static void Ways(double x, double v, double a, double to, double goes, double time, double (&c)[6])
		{
			const double t2 = time * time, t3 = t2 * time, far = to - x - v * time - .5 * a * t2, fast = goes - v - a * time, push = -a;
			c[0] = x;
			c[1] = v;
			c[2] = .5 * a;
			c[3] = (10.0 * far - 4.0 * fast * time + .5 * push * t2) / t3;
			c[4] = (-15.0 * far + 7.0 * fast * time - push * t2) / (t3 * time);
			c[5] = (6.0 * far - 3.0 * fast * time + .5 * push * t2) / (t3 * t2);
		}
		static double At(const double (&c)[6], double t) { return c[0] + t * (c[1] + t * (c[2] + t * (c[3] + t * (c[4] + t * c[5])))); }
		void Go(double to, double goes, double time, double dt)
		{
			double c[6];
			Ways(X, V, A, to, goes, time, c);
			X = At(c, dt);
			V = c[1] + dt * (2.0 * c[2] + dt * (3.0 * c[3] + dt * (4.0 * c[4] + dt * 5.0 * c[5])));
			A = 2.0 * c[2] + dt * (6.0 * c[3] + dt * (12.0 * c[4] + dt * 20.0 * c[5]));
		}
		/** While something else moves it. */
		void Follow(double x, double most, double dt)
		{
			const double v = Clamp((x - X) / dt, -most, most);
			A = Seen > 1 ? Clamp((v - V) / dt, -most * 12.0, most * 12.0) : 0.0;
			V = Seen > 0 ? v : 0.0;
			X = x;
			++Seen;
		}
		int Seen = 0;
	};
	struct Swing
	{
		bool New = false, Joins = false; // it goes on from another movement, in the air or standing
		double Began = 0.0, Since = 0.0; // the last plan
		Reaching Knee, Hip, Tip;
		double Fold = 0.0, Throw = 0.0, Skew = 1.0; // the knee is bent more and the leg thrown ahead on the way, to clear the edges
		int Shape = 2;      // which skew
		Vec3 Least;         // it lands no further back than this
		bool Keeps = false; // if it was on its way already
		double Lands = 0.0; // the heel was up by this when it landed
		Vec3 Off, Slides;   // from where it should have landed, and how fast it still goes there
		Vec3 Moves, Was;    // how fast it goes in the air, and where it was a moment ago
		/** Puts that fold and throw, as far as they are now, into how the leg moves, or takes them out again. */
		void Carry(double much, double t, double whole)
		{
			double b[3];
			Bumps(t, Skew, whole, b);
			Knee.X += much * Fold * b[0];
			Knee.V += much * Fold * b[1];
			Knee.A += much * Fold * b[2];
			Hip.X += much * Throw * b[0];
			Hip.V += much * Throw * b[1];
			Hip.A += much * Throw * b[2];
		}
		void Follow(const Leg& leg, double tip, double dt)
		{
			Knee.Follow(leg.Knee, 600.0, dt);
			Hip.Follow(leg.Hip, 400.0, dt);
			Tip.Follow(tip, 500.0, dt);
		}
	};
	static Flat Ankle(double x, double z, double tipDeg)
	{
		const double c = std::cos(tipDeg * DegToRad), s = std::sin(tipDeg * DegToRad);
		return {x - AnkleBack * c + AnkleUp * s, z + AnkleBack * s + AnkleUp * c};
	}
	static Flat Ball(const Flat& ankle, double tipDeg) { return ankle - Ankle(0.0, 0.0, tipDeg); }
	static Leg Bent(const Flat& hip, const Flat& ankle)
	{
		const Flat leg = ankle - hip;
		const double far = Clamp(std::hypot(leg.X, leg.Z), 24.0, Thigh + Shin - .06);
		return {180.0 - std::acos((Thigh * Thigh + Shin * Shin - far * far) / (2.0 * Thigh * Shin)) * RadToDeg, std::atan2(leg.X, -leg.Z) * RadToDeg};
	}
	static Flat Foots(const Flat& hip, const Leg& leg)
	{
		const double far = std::sqrt(Thigh * Thigh + Shin * Shin + 2.0 * Thigh * Shin * std::cos(std::max(leg.Knee, 2.0) * DegToRad));
		return {hip.X + far * std::sin(leg.Hip * DegToRad), hip.Z - far * std::cos(leg.Hip * DegToRad)};
	}
	template <typename Ground>
	double Seek(const Vec3& p, double near, const Ground& ground)
	{
		const int32_t x = static_cast<int32_t>(std::floor(p.x / Cell)), y = static_cast<int32_t>(std::floor(p.y / Cell));
		Found& found = Known[(static_cast<uint32_t>(x) * 73u + static_cast<uint32_t>(y) * 179u) % Cells];
		if (found.X != x || found.Y != y || std::fabs(found.Near - near) > 24.0 || Passes - found.When > Keeps)
		{
			found = {x, y, near, ground((x + .5) * Cell, (y + .5) * Cell, near), Passes};
		}
		return found.Z;
	}
	/** From 0 to 1, at rest and without a push at both ends. */
	double PartOf(int side) const
	{
		const double part = Phase + (side == 0 ? -Shifts : .5 + Shifts);
		return part - std::floor(part);
	}
	static double Soft(double t) { return t * t * t * (t * (t * 6.0 - 15.0) + 10.0); }
	/** Up from 0 to 1 and down again, sooner or later. */
	static double Bump(double t, double skew)
	{
		const double u = std::pow(t, skew), b = 4.0 * u * (1.0 - u);
		return b * b * b;
	}
	/** That at one moment, how fast it grows and how that changes, for a swing that lasts so many seconds. */
	static void Bumps(double t, double skew, double whole, double (&b)[3])
	{
		constexpr double by = .01;
		const double at = Clamp(t, by, 1.0 - by), low = Bump(at - by, skew), mid = Bump(at, skew), top = Bump(at + by, skew);
		b[0] = Bump(Clamp(t, 0.0, 1.0), skew);
		b[1] = t < by ? 0.0 : (top - low) / (2.0 * by * whole);
		b[2] = t < by ? 0.0 : (top - 2.0 * mid + low) / (by * by * whole * whole);
	}
	/** How far the heel is up when the foot leaves. */
	static double Leaves(double run, double up) { return Lerp(33.0, up > 0.0 ? 40.0 : 37.0, run); }
	/** Turned by a yaw: so far to the side and so far ahead. */
	static Vec3 Aside(double yawDeg, double side, double ahead)
	{
		const double c = std::cos(yawDeg * DegToRad), s = std::sin(yawDeg * DegToRad);
		return {c * ahead - s * side, s * ahead + c * side, 0};
	}
	template <typename High>
	static double Level(const Vec3& p, const Vec3& way, const High& high)
	{
		double sum = 0.0;
		for (int k = -5; k <= 5; ++k)
		{
			sum += high(p + way * (k * 5.6)) / 11.0;
		}
		return sum;
	}
	/** How deep the steps are along his way. */
	template <typename High>
	void Measure(const StairWalk& he, const High& high)
	{
		double first = 0.0, last = 0.0, before = high(he.Position - he.Way * 60.0);
		int edges = 0;
		double rises = 0.0, sign = Climbs > .6 ? 1.0 : Climbs < .4 ? -1.0 : 0.0;
		for (double at = -57.0; at <= 180.0; at += Cell)
		{
			const double here = high(he.Position + he.Way * at), step = here - before, jump = step * (sign == 0.0 ? 1.0 : sign);
			before = here;
			if (sign == 0.0 && std::fabs(step) >= 5.0 && std::fabs(step) <= 45.0)
			{
				sign = step > 0.0 ? 1.0 : -1.0; // still on the flat he knows by the first one
				first = last = at;
				rises = std::fabs(step);
				edges = 1;
				continue;
			}
			if (jump < 5.0 || jump > 45.0 || (edges > 0 && at - last > 60.0))
			{
				continue;
			}
			first = edges == 0 ? at : first;
			last = at;
			rises += jump;
			++edges;
		}
		Rise = edges > 0 ? rises / edges : Rise;
		if (edges > 2)
		{
			const double deep = (last - first) / (edges - 1);
			Tread += (Clamp(deep, 20.0, 60.0) - Tread) * (std::fabs(deep - Tread) > 6.0 ? 1.0 : .1);
		}
	}
	/** The nearest place where the boot has a step under it and neither toes nor heel are in another one. */
	template <typename High>
	Vec3 Place(const Vec3& near, const Vec3& way, const Vec3& face, double up, const High& high) const
	{
		Vec3 best = near;
		double least = 1e9;
		const int reach = static_cast<int>(Tread * .5 / 1.5) + 2;
		for (int k = -reach; k <= reach; ++k)
		{
			const Vec3 at = near + way * (k * 1.5);
			const double here = high(at);
			const auto over = [&](double ahead) { return high(at + face * ahead) - here; };
			// Going up the heel may hang over the edge, going down the toes may.
			const double cost = std::fabs(k * 1.5) + (over(Toes + 1.0) > 3.0 ? 60.0 : 0.0) + (up > 0.0 && over(Toes + 5.0) > 3.0 ? 7.0 : 0.0) + (over(-Heel - 1.5) > 3.0 ? 60.0 : 0.0) + (over(3.5) < -3.0 ? 40.0 : 0.0) + (over(Toes - 2.0) < -3.0 && up >= 0.0 ? 14.0 : 0.0)
				+ (over(-7.0) < -3.0 ? 40.0 : 0.0);
			if (cost < least)
			{
				least = cost;
				best = {at.x, at.y, here + Sole};
			}
		}
		++Places;
		Poor += least >= 60.0;
		return best;
	}
	/** Who takes two stairs at a time does so from the first to the last, and never one or three: so many more than the other foot, or still none of them. */
	template <typename High>
	Vec3 Whole(const Vec3& comes, const Foot& other, const Vec3& way, const Vec3& face, double up, const High& high) const
	{
		const Vec3 near = Place(comes, way, face, up, high);
		const double from = other.Stands || Length(other.Spot - other.Ball) < 130.0 ? other.Spot.z : std::min(other.Ball.z, high(other.Ball) + Sole);
		const auto stairs = [&](const Vec3& at) { return std::lround(std::fabs(at.z - from) / Rise); };
		if (Count < 2 || Rise < 8.0 || stairs(near) == Count || stairs(near) == 0)
		{
			return near;
		}
		Vec3 best = near;
		double least = 1.8 * Tread;
		for (const double by : {-1.0, -.5, .5, 1.0})
		{
			const Vec3 at = Place(comes + way * (by * Tread), way, face, up, high);
			const double off = std::fabs(Dot(at - comes, way)) * (by > 0.0 ? 1.4 : 1.0); // a shorter step is always possible
			if (off < least && (stairs(at) == Count || (stairs(at) == 0 && by < 0.0)))
			{
				least = off;
				best = at;
			}
		}
		return best;
	}
	/** How much more the knee has to fold, and whether the leg is thrown ahead or held back, so that the boot clears the edges with the least effort. */
	template <typename HipAt, typename High>
	static void Plan(const Foot& foot, Swing& swing, const StairWalk& he, const HipAt& hipAt, const Leg& end, const Leg& goes, double lands, double time, double done, double whole, const Vec3& face, const High& high)
	{
		constexpr int Parts = 14;
		double knee[6], hip[6], tip[6];
		Reaching::Ways(swing.Knee.X, swing.Knee.V, swing.Knee.A, end.Knee, goes.Knee, time, knee);
		Reaching::Ways(swing.Hip.X, swing.Hip.V, swing.Hip.A, end.Hip, goes.Hip, time, hip);
		Reaching::Ways(swing.Tip.X, swing.Tip.V, swing.Tip.A, lands, 0.0, time * (1.0 - Settled), tip);
		Flat hips[Parts + 1];
		for (int i = 0; i <= Parts; ++i)
		{
			hips[i] = hipAt(time * i / Parts);
		}
		const Vec3 level{he.Position.x, he.Position.y, 0};
		const double along = Dot(face, he.Way), top = std::max(foot.From.z, foot.Spot.z) - Sole;
		// The ground along there.
		constexpr int Most = 190;
		constexpr double Apiece = 2.0;
		double grounds[Most];
		const double starts = std::min(Dot(foot.From, he.Way), Dot(foot.Spot, he.Way)) - 50.0 - Dot(he.Position, he.Way), rise = (foot.Spot.z - foot.From.z) / std::max(Dot(foot.Spot - foot.From, he.Way), 10.0);
		const Vec3 across{-he.Way.y, he.Way.x, 0}, line = level + across * Dot(foot.Spot - he.Position, across);
		for (int i = 0; i < Most; ++i)
		{
			const double at = starts + i * Apiece;
			grounds[i] = std::min(high(line + he.Way * at + Vec3{0, 0, foot.From.z + rise * (at - starts - 50.0)}), top);
		}
		constexpr double Skews[] = {.55, .75, 1.0, 1.35};
		double bumps[4][Parts + 1];
		for (int k = 0; k < 4; ++k)
		{
			// What is there of it already now is not put on top once more.
			double b[3], has[6];
			Bumps(done, Skews[k], whole, b);
			Reaching::Ways(b[0], b[1], b[2], 0.0, 0.0, time, has);
			for (int i = 0; i <= Parts; ++i)
			{
				bumps[k][i] = Bump(done + (1.0 - done) * i / Parts, Skews[k]) - Reaching::At(has, time * i / Parts);
			}
		}
		double knees[Parts + 1], thighs[Parts + 1], tips[Parts + 1], coss[Parts + 1], sins[Parts + 1], clears[Parts + 1];
		for (int i = 0; i <= Parts; ++i)
		{
			const double later = time * i / Parts;
			knees[i] = Reaching::At(knee, later);
			thighs[i] = Reaching::At(hip, later);
			tips[i] = Reaching::At(tip, std::min(later, time * (1.0 - Settled)));
			coss[i] = std::cos(tips[i] * DegToRad);
			sins[i] = std::sin(tips[i] * DegToRad);
			clears[i] = 2.0 * std::min(1.0, 5.0 * std::min(static_cast<double>(i), static_cast<double>(Parts - i)) / Parts);
		}
		const double goal = Dot(foot.Spot - he.Position, he.Way);
		const double hard = std::pow(Clamp(.33 / time, 1.0, 5.0), 4.0); // the same in less time is a harder jolt
		const auto costs = [&](int skew, double throws, double fold)
		{
			double cost = .02 * throws * throws, sunk = 0.0, bends[Parts + 1], turns[Parts + 1];
			for (int i = 0; i <= Parts; ++i)
			{
				bends[i] = knees[i] + fold * bumps[skew][i];
				turns[i] = thighs[i] + throws * bumps[skew][i];
				cost += bends[i] > 112.0 ? .3 * (bends[i] - 112.0) * (bends[i] - 112.0) : bends[i] < 6.0 ? 3.0 * (6.0 - bends[i]) * (6.0 - bends[i]) : 0.0;
				if (i == 0 || i == Parts)
				{
					continue;
				}
				const Flat ball = Ball(Foots(hips[i], {bends[i], turns[i]}), tips[i]);
				// Nobody reaches over his step to come back to it, nor lifts his boot much higher than he has to.
				const double over = std::max(ball.X - goal - 2.5, 0.0), lifts = std::max(ball.Z - Sole - top - 6.0, 0.0);
				cost += 1.5 * over * over + .15 * lifts * lifts;
				for (const double reach : {Toes, 0.0, -Heel * .5, -Heel})
				{
					const double ground = grounds[std::clamp(static_cast<int>((ball.X + reach * coss[i] * along - starts) / Apiece + .5), 0, Most - 1)];
					const double lacks = ground + clears[i] - (reach > 0.0 ? ball.Z - Sole - reach * sins[i] * Limp : ball.Z - Sole * coss[i] - reach * sins[i]);
					sunk += lacks > 0.0 ? lacks * lacks : 0.0;
				}
			}
			// He must not start into it with a jolt either.
			const double bent = bends[1] - bends[0] - knee[1] * time / Parts, thrown = turns[1] - turns[0] - hip[1] * time / Parts;
			cost += hard * (bent * bent + thrown * thrown);
			for (int i = 1; i < Parts; ++i)
			{
				const double jolt = bends[i + 1] - 2.0 * bends[i] + bends[i - 1], swings = turns[i + 1] - 2.0 * turns[i] + turns[i - 1];
				cost += hard * (jolt * jolt + swings * swings);
			}
			return cost + 20.0 * sunk;
		};
		// First roughly everywhere, and then better and better from the best of them.
		int skew = 2;
		double throws = swing.Throw, fold = swing.Fold, least = 1e18;
		const auto tries = [&](int k, double throwing, double folding)
		{
			const double cost = k >= 0 && k < 4 && std::fabs(throwing) <= 30.0 && folding >= -20.0 && folding <= 120.0 ? costs(k, throwing, folding) : 1e18;
			if (cost < least)
			{
				least = cost;
				skew = k;
				throws = throwing;
				fold = folding;
				return true;
			}
			return false;
		};
		tries(swing.Shape, throws, fold);
		for (int k = 0; k < 4; ++k)
		{
			for (double throwing = -30.0; throwing <= 20.0; throwing += 12.0)
			{
				for (double folding = -20.0; folding <= 120.0; folding += 20.0)
				{
					tries(k, throwing, folding);
				}
			}
		}
		for (double by = 8.0; by > 1.5; by *= .5)
		{
			for (int i = 0; i < 6; ++i)
			{
				const int k = skew;
				const double t = throws, f = fold;
				bool better = false;
				for (const double way : {-1.0, 1.0})
				{
					better = tries(k, t, f + way * by) || better;
					better = tries(k, t + way * by, f) || better;
					better = tries(k, t + way * by, f + by) || better;
					better = tries(k, t + way * by, f - by) || better;
					better = tries(k + (way > 0.0 ? 1 : -1), t, f) || better;
				}
				if (!better)
				{
					break;
				}
			}
		}
		swing.Fold = fold;
		swing.Throw = throws;
		swing.Shape = skew;
		swing.Skew = Skews[skew];
	}
	/** Out of whatever his feet were doing: at the moment of the walk that is most like it and leaves the legs enough time. */
	template <typename High>
	void Begin(const StairWalk& he, double length, double stays, double lead, const High& high)
	{
		constexpr int Parts = 48;
		const double lasts = 2.0 * length / std::max(he.Speed, 30.0);
		double costs[2][Parts], slows[2][Parts];
		// A boot in the air must not be taken for one that stands, it would be torn to the floor. Going down even less.
		const double air = high(he.Position + he.Way * 120.0) < high(he.Position) - 5.0 ? 2500.0 : 1500.0;
		for (int side = 0; side < 2; ++side)
		{
			const double over = he.Balls[side].z - Sole - high(he.Balls[side]), is = Dot(he.Balls[side] - LastAt, he.Way);
			for (int i = 0; i < Parts; ++i)
			{
				const double part = static_cast<double>(i) / Parts;
				double& cost = costs[side][i];
				if (part < stays)
				{
					// It has to be down, and about where it would be.
					const double off = is - (lead - part * 2.0 * length);
					cost = .6 * off * off + (he.Stands[side] ? 0.0 : air + .07 * air * over * over);
					slows[side][i] = 0.0;
				}
				else
				{
					// One that just came down in front of him stays down.
					// It has to get there in time, and no leg is thrown ahead faster than this.
					const double remains = (1.0 - part) * lasts, far = (1.0 - part) * 2.0 * length + lead - is, rises = high(he.Position + he.Way * ((1.0 - part) * 2.0 * length + lead)) - he.Balls[side].z + Sole,
						needs = std::max(far / Throws, Least + .007 * std::max(rises, 0.0)); // onto a step it takes longer
					const double t = (part - stays) / (1.0 - stays), off = is - Lerp(lead - stays * 2.0 * length, lead, Soft(t));
					slows[side][i] = std::max(1.0 - remains / needs, 0.0);
					cost = .3 * off * off + (he.Stands[side] ? 4000.0 * t + 3000.0 * Ramp(is, 5.0, 20.0) : 0.0) + 9000.0 * slows[side][i] * slows[side][i];
				}
			}
		}
		// Each leg begins where it is. If the two are not half a round apart then, they come to it while he goes on.
		double least = 1e18, slower = 0.0;
		for (int i = 0; i < Parts; ++i)
		{
			for (int k = 0; k < Parts; ++k)
			{
				const double apart = std::remainder(static_cast<double>(k - i) / Parts - .5, 1.0), cost = costs[0][i] + costs[1][k] + 60000.0 * apart * apart;
				if (cost < least)
				{
					least = cost;
					slower = std::max(slows[0][i], slows[1][k]);
					Shifts = .5 * apart;
					Phase = static_cast<double>(i) / Parts + Shifts;
				}
			}
		}
		Hurries = Early = -std::min(slower, Slowest);
		for (int side = 0; side < 2; ++side)
		{
			Foot& foot = Feet[side];
			Swing& swing = Swings[side];
			foot = {};
			const double part = PartOf(side);
			foot.Ball = foot.From = foot.Spot = he.Balls[side];
			foot.YawDeg = he.FaceDeg;
			foot.TipDeg = he.Tips[side];
			swing.Lands = he.Tips[side];
			swing.Joins = true;
			swing.New = part >= stays;
			swing.Fold = swing.Throw = 0.0;
		}
	}

	bool Goes = false, Halts = false, About = false;
	double Rolls = 1.0; // the heel comes up as he goes on
	Vec3 LastWay{1, 0, 0};
	double Phase = 0.0; // of the left foot: 0 when it lands
	double Came = 0.0;   // how fast he was on the last step
	double Since = 9.0;  // and since he was among its steps at all
	int Looked = 0, Glances = 0;
	bool Between = false; // on a landing, with the next flight beside his way
	double Past = 0.0;   // since the last step, in seconds
	double Shifts = 0.0; // the left one is later than that by this, and the right one sooner
	double Height = 0.0, Climbs = 0.0, Seen = 0.0, Drifts = 0.0;
	double Tread = 28.0, Long = 56.0, Early = 0.0, Hurries = 0.0;
	int Count = 2;
	double Rise = 0.0; // how high one stair is
	double Nears = 1e9; // so far ahead a stair begins
	bool NearsUp = false;
	Foot Feet[2];
	Swing Swings[2];
	Flat Hangs[2];
	double LastHeight = 0.0, Drop = 0.0, Drops = 0.0, Lacks = 0.0;
	Vec3 LastAt;
	double Passes = 0.0;
	double Brakes = 0.0, Was = 0.0;
	std::array<double, Along> Line{};
	std::array<Found, Cells> Known{};
};
}
