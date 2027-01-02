// Over a low wall instead of round it. The take was made for a wall of 78 cm. Whoever goes over one follows it frame by frame along a
// straight line, so that his feet and the hand on the wall stay where they are, and is lifted or lowered on top by what is missing.
#pragma once

#include <algorithm>
#include <cmath>

#include "Takes.h"

namespace PeakCore
{
/** A wall that can be climbed over, and the straight way across it. */
struct LowWall
{
	Vec3 Middle;       // on the floor, half way through it
	Vec3 Way{1, 0, 0}; // level
	double High = 78.0;
	double Rise = 0.0; // of the floor behind it against the one before it
};

class Vaulting
{
public:
	/** How much of a run he needs before the middle of the wall, and the least of it. */
	static constexpr double Run = 256.0, Least = 146.0;
	static constexpr double Lowest = 52.0, Highest = 108.0, Deepest = 86.0;

	/** Where he goes on from, on the floor. False if the takes have none for this. */
	bool Begin(const Takes& takes, const LowWall& wall, const Vec3& feet, double speed)
	{
		const Takes::Clip* const clip = takes.First(Takes::Vaults);
		if (!clip || clip->Count <= Ends)
		{
			return false;
		}
		All = &takes;
		First = clip->First;
		Wall = wall;
		const Vec3 from = feet - wall.Middle;
		const double before = -Dot(from, wall.Way);
		At = 1.0;
		while (At < Latest && Middle - Along(At) > before)
		{
			At += .1;
		}
		Pace = Clamp(speed / ((Along(At + .5) - Along(At - .5)) * Takes::Rate), .55, 1.2);
		On = true;
		Missing = feet - Line();
		Missing.z = 0.0;
		Brakes = wall.Way * speed - Velocity();
		Floor = feet.z;
		Wall.High -= Floor - wall.Middle.z;
		Wall.Rise -= Floor - wall.Middle.z;
		Lasts = 0.0;
		return true;
	}
	void Stop() { On = false; }
	void Update(double dt)
	{
		if (On)
		{
			// He takes up speed for it.
			Pace += (1.08 - Pace) * (1.0 - std::exp(-dt / .16));
			At += dt * Takes::Rate * Pace;
			Lasts += dt;
			// He comes faster than the take, and nobody brakes at once.
			const double firm = 12.0, fades = std::exp(-firm * dt);
			const Vec3 pulls = Brakes + Missing * firm;
			Missing = (Missing + pulls * dt) * fades;
			Brakes = (Brakes - pulls * (firm * dt)) * fades;
			On = At < Ends;
		}
	}
	bool Is() const { return On; }
	const LowWall& Over() const { return Wall; }
	/** On the floor under him, though he is in the air. */
	Vec3 Place() const
	{
		const Vec3 at = Line() + Missing;
		return {at.x, at.y, Floor + Risen()};
	}
	/** Between the last step before the wall and the first one behind it. */
	bool InAir() const { return On && At > 15.0 && At < 38.5; }
	Vec3 Velocity() const { return Wall.Way * ((Along(At + .5) - Along(At - .5)) * Takes::Rate * Pace) + Brakes; }
	double YawDeg() const { return std::atan2(Wall.Way.y, Wall.Way.x) * RadToDeg; }
	/** In all takes. */
	double Frame() const { return First + At; }
	/** The frame in which his hand is on the wall. */
	int HandOn() const { return First + 25; }
	/** How many frames of the take he does in a second. */
	double Rate() const { return Takes::Rate * Pace; }
	/** How far the take goes from one frame of it to another. */
	double Between(double from, double to) const { return Along(to - First) - Along(from - First); }

	/** How much higher than in the take something is that far along from his middle. The hips come down sooner than the boots, or he would fall faster than one can. */
	double Lift(double ahead, bool hips = false) const
	{
		const double x = Along(At) + ahead - Middle;
		return (Wall.High - Risen() - Made) * Smooth(Ramp(x, -122.0, -60.0)) * (1.0 - Smooth(Ramp(x, hips ? -8.0 : 44.0, 114.0)));
	}
	/** How high something so far along from his middle has to be to come over the wall. */
	double Clear(double ahead) const
	{
		const double x = Along(At) + ahead - Middle;
		return (Wall.High - Risen()) * Smooth(Ramp(x, -72.0, -26.0)) * (1.0 - Smooth(Ramp(x, 26.0, 72.0)));
	}
	/** The frame in which he is on his way again. */
	int Last() const { return First + static_cast<int>(Ends); }
	/** How much of his weight is on the hand on the wall. */
	double Leans() const { return Smooth(Ramp(At, 15.0, 22.0)) * (1.0 - Smooth(Ramp(At, 29.0, 36.0))) * Smooth(Ramp(Lasts, 0.0, .2)); }
	/** How far the gun is up out of the way of the wall. */
	double Clears() const { return Smooth(Ramp(At, 8.0, 15.0)) * (1.0 - Smooth(Ramp(At, 34.0, 42.0))) * Smooth(Ramp(Lasts, 0.0, .26)); }
	/** Where that hand is, seen from him: ahead, to his right, over the floor. */
	Vec3 Hand() const { return {Middle - Along(At) + 1.0, -30.0, Wall.High - Risen()}; }

private:
	static double Smooth(double t) { return t * t * (3.0 - 2.0 * t); }
	static constexpr double Made = 69.0, Middle = 266.0; // height of the wall in the take, a little less so that his knees clear it, and how far into it that stands
	static constexpr double Latest = 12.4, Ends = 43.0;

	double Risen() const { return Wall.Rise * Smooth(Ramp(At, 17.0, 37.0)); }
	Vec3 Line() const { return Wall.Middle + Wall.Way * (Along(At) - Middle); }
	/** How far he has come by that frame. */
	double Along(double frame) const
	{
		double sum = 0.0;
		int i = 0;
		for (; i + 1 <= frame; ++i)
		{
			sum += All->Raw(First + i).Step.x;
		}
		return sum + All->Raw(First + i).Step.x * (frame - i);
	}

	const Takes* All = nullptr;
	LowWall Wall;
	Vec3 Missing, Brakes; // from where the take has him, and how much faster he is
	double At = 0.0, Pace = 1.0, Floor = 0.0, Lasts = 0.0;
	int First = 0;
	bool On = false;
};
}
