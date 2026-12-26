// How he goes on a stair. Movement made for a slope knows no single steps: its feet glide and go through edges. So here every foot gets a
// step to stand on before it lands, stays on it until he has passed, and swings over the edges to the next. The rest of him is as made.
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
	double FaceDeg = 0.0;   // where his hips face
	Vec3 Balls[2];          // of his feet, the left one first, as they are shown now
	bool Stands[2] = {};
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
		Vec3 From, Spot, Aim; // where it left, where it goes and what of that it has taken in so far
		double Arc = 0.0;     // how far it swings up on its way
		Vec3 Minds;           // how fast its aim changes, and its arc
		double Arcs = 0.0;
		bool Fixed = false;   // it knows its step
	};

	bool On() const { return Goes; }
	void Stop() { Goes = false; }
	const Foot& Of(int side) const { return Feet[side]; }
	/** The most in cm/s that he runs there: three steps at a time, and nobody's legs do more. */
	double Fastest() const { return Goes ? Lerp(370.0, 340.0, Climbs) : 1e9; }
	/** Of the ground seen past single steps, with the up and down of his own steps in it. */
	double Hips() const { return Height; }

	/** Each frame. The ground gives the height under a place near a height, and finds nothing that is much higher or lower than that. */
	template <typename High>
	void Update(const StairWalk& he, double dt, const High& ground)
	{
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
		const auto high = [&](const Vec3& p)
		{
			const int at = Here + static_cast<int>(std::lround(Dot(p - he.Position, he.Way) / Apart));
			return look(p, Line[std::clamp(at, 0, Along - 1)]);
		};
		// Is there a stair about him?
		double low = 1e9, top = -1e9;
		for (int i = -4; i <= 7; ++i)
		{
			const double here = high(he.Position + he.Way * (i * 11.0));
			low = std::min(low, here);
			top = std::max(top, here);
		}
		const Vec3 face = Aside(he.FaceDeg, 0.0, 1.0);
		const bool was = Goes;
		Goes = he.Speed > (was ? 25.0 : 45.0) && top - low > (was ? 8.0 : 24.0) && std::fabs(Dot(face, he.Way)) > .6;
		if (!Goes)
		{
			return;
		}
		const double rises = Level(he.Position + he.Way * 25.0, he.Way, high) - Level(he.Position - he.Way * 25.0, he.Way, high);
		Climbs = Ramp(rises, -15.0, 15.0);
		const double run = Ramp(he.Speed, 190.0, 330.0), up = Clamp(rises / 25.0, -1.0, 1.0);
		// Three steps at a time are the most that a leg gets up without folding under him.
		Steep = was ? Steep + (std::fabs(rises) - Steep) * (1.0 - std::exp(-dt / .05)) : std::fabs(rises);
		const double length = Clamp(24.0 + .195 * he.Speed, 34.0, Lerp(110.0, Strides, Ramp(Steep, 6.0, 26.0))), stays = Lerp(.62, .5, run), lead = stays * length + (up > 0.0 ? 11.0 : 3.0) * std::fabs(up);
		if (!was)
		{
			Begin(he, length, stays, lead);
		}
		Phase += he.Speed * dt / (2.0 * length);
		Phase -= std::floor(Phase);
		for (int side = 0; side < 2; ++side)
		{
			Foot& foot = Feet[side];
			double part = Phase + .5 * side;
			part -= std::floor(part);
			const double yaw = he.FaceDeg + (side == 0 ? -6.0 : 6.0);
			const double leaves = Lerp(26.0, 42.0, run);
			if (part < stays)
			{
				if (!foot.Stands)
				{
					foot.Stands = true;
					foot.Spot = foot.Fixed ? foot.Spot : Tread(foot.Ball, he.Way, face, high);
				}
				foot.Ball += (foot.Spot - foot.Ball) * (1.0 - std::exp(-dt / .025));
				const double done = part / stays;
				foot.TipDeg = leaves * Soft(Ramp(done, .5, 1.0)) + (up < 0.0 ? 14.0 * (1.0 - Ramp(done, 0.0, .25)) * -up : 0.0);
				continue;
			}
			if (foot.Stands)
			{
				foot.Stands = foot.Fixed = false;
				foot.From = foot.Ball;
				foot.Aim = {};
				foot.Arc = 0.0;
			}
			const double t = (part - stays) / (1.0 - stays), left = (1.0 - t) * (1.0 - stays) * 2.0 * length;
			const Vec3 comes = he.Position + he.Way * (left + lead) + Aside(he.FaceDeg, side == 0 ? -9.0 : 9.0, 0.0);
			const bool first = foot.Aim.x == 0.0 && foot.Aim.y == 0.0;
			if (!foot.Fixed || std::hypot(comes.x - foot.Spot.x, comes.y - foot.Spot.y) > 34.0)
			{
				foot.Spot = Tread(comes, he.Way, face, high);
				foot.Fixed = t > .4;
			}
			// He may change his mind on the way, but a leg has weight and gets there without a jerk.
			const double fade = std::exp(-Mind * dt);
			const Vec3 off = first ? Vec3{} : foot.Aim - foot.Spot, push = (first ? Vec3{} : foot.Minds) + off * Mind;
			foot.Aim = foot.Spot + (off + push * dt) * fade;
			foot.Minds = ((first ? Vec3{} : foot.Minds) - push * (Mind * dt)) * fade;
			// Over the edges between here and there.
			const double most = std::max(foot.Aim.z - foot.From.z, 0.0);
			double arc = Lerp(7.0, 11.0, run);
			for (int i = 1; i < 10; ++i)
			{
				const double s = i / 10.0;
				const Vec3 at = Swing(foot, s, 0.0);
				const double edge = std::max(high(at), std::max(high(at + face * 11.0), high(at - face * 11.0)));
				arc = std::max(arc, (std::min(edge, std::max(foot.From.z, foot.Aim.z) - Sole + 2.0) + Sole + 3.0 - at.z) / std::sin(Pi * s));
			}
			arc = std::min(arc, 22.0 + .5 * most);
			const double lower = first ? 0.0 : foot.Arc - arc, pushes = (first ? 0.0 : foot.Arcs) + lower * Mind;
			foot.Arc = arc + (lower + pushes * dt) * fade;
			foot.Arcs = ((first ? 0.0 : foot.Arcs) - pushes * Mind * dt) * fade;
			foot.Ball = Swing(foot, t, foot.Arc);
			foot.YawDeg += std::remainder(yaw - foot.YawDeg, 360.0) * (1.0 - std::exp(-dt / .06));
			const double lands = up < 0.0 ? -14.0 * up : -5.0;
			foot.TipDeg = Lerp(leaves + 7.0 * (1.0 - std::cos(2.0 * Pi * std::min(t * 2.0, 1.0))), lands, Soft(Ramp(t, .15, .85)));
		}
		// He comes up over the leg in front and is lowest just when the next one lands.
		const double beat = Phase * 2.0 - std::floor(Phase * 2.0);
		// The ground is only felt in some places, so what comes of it goes by little jumps, and he doesn't.
		const double seen = Level(he.Position, he.Way, high), climbs = rises / 50.0 * he.Speed;
		Seen = was ? Seen + climbs * dt : seen;
		Drifts = was ? Drifts : 0.0;
		const double past = Seen - seen, drives = Drifts + past * 16.0, calms = std::exp(-16.0 * dt);
		Seen = seen + (past + drives * dt) * calms;
		Drifts = (Drifts - drives * 16.0 * dt) * calms;
		Height = Seen - Lerp(2.0, 2.6, run) * std::cos(2.0 * Pi * (beat - .1));
	}

	static constexpr double Sole = 4.7; // the ball of the foot over the ground

private:
	static constexpr double Eager = .7, Mind = 34.0, Strides = 80.0;
	static constexpr double Apart = 9.0, Cell = 3.0, Keeps = 1.5;
	static constexpr int Here = 12, Along = 36, Cells = 1024;
	/** What was found there, because every place is asked for again and again. */
	struct Found
	{
		int32_t X = 0, Y = 0;
		double Near = 0.0, Z = 0.0, When = -1e9;
	};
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
	static double Soft(double t) { return t * t * (3.0 - 2.0 * t); }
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
	static Vec3 Swing(const Foot& foot, double t, double arc)
	{
		// A boot has weight: it gets going, and is still on its way when it lands.
		t = t * Lerp(t * (2.0 - t), 1.0, Eager);
		Vec3 out = foot.From + (foot.Aim - foot.From) * Lerp(t, Soft(t), .6);
		// Up first and then ahead, and down only when it is there.
		const double climbs = foot.Aim.z > foot.From.z ? t * (1.7 - .7 * t) : t * (.3 + .7 * t);
		out.z = Lerp(foot.From.z, foot.Aim.z, climbs) + arc * std::sin(Pi * t);
		return out;
	}
	/** The nearest place where the ball of the foot has a step under it and neither toes nor heel are in another one. */
	template <typename High>
	static Vec3 Tread(const Vec3& near, const Vec3& way, const Vec3& face, const High& high)
	{
		Vec3 best = near;
		double least = 1e9;
		for (int k = -8; k <= 8; ++k)
		{
			const Vec3 at = near + way * (k * 2.0);
			const double here = high(at);
			const double cost = std::fabs(k * 2.0) + (high(at + face * 9.0) - here > 3.0 ? 30.0 : 0.0) + (high(at - face * 17.0) - here > 3.0 ? 30.0 : 0.0) + (here - high(at + face * 8.0) > 3.0 ? 14.0 : 0.0) + (here - high(at + face * 3.0) > 3.0 ? 14.0 : 0.0) + (here - high(at - face * 7.0) > 3.0 ? 20.0 : 0.0);
			if (cost < least)
			{
				least = cost;
				best = {at.x, at.y, here + Sole};
			}
		}
		return best;
	}
	/** Out of whatever his feet were doing: at the moment of the walk that is most like it. */
	void Begin(const StairWalk& he, double length, double stays, double lead)
	{
		double least = 1e18;
		for (int i = 0; i < 40; ++i)
		{
			double cost = 0.0;
			for (int side = 0; side < 2; ++side)
			{
				double part = i / 40.0 + .5 * side;
				part -= std::floor(part);
				const bool stands = part < stays;
				const double behind = lead - stays * 2.0 * length;
				const double at = stands ? lead - part * 2.0 * length : Lerp(behind, lead, Soft((part - stays) / (1.0 - stays)));
				const double off = Dot(he.Balls[side] - he.Position, he.Way) - at;
				cost += off * off + (stands != he.Stands[side] ? 300.0 : 0.0);
			}
			if (cost < least)
			{
				least = cost;
				Phase = i / 40.0;
			}
		}
		for (int side = 0; side < 2; ++side)
		{
			Foot& foot = Feet[side];
			foot = {};
			double part = Phase + .5 * side;
			part -= std::floor(part);
			foot.Ball = foot.From = foot.Spot = he.Balls[side];
			foot.Stands = part < stays;
			foot.YawDeg = he.FaceDeg;
		}
	}

	bool Goes = false;
	double Phase = 0.0; // of the left foot: 0 when it lands
	double Height = 0.0, Climbs = 0.0, Seen = 0.0, Drifts = 0.0, Steep = 0.0;
	Foot Feet[2];
	double Passes = 0.0;
	std::array<double, Along> Line{};
	std::array<Found, Cells> Known{};
};
}
