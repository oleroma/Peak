// Pulling the doors of a lift open by hand: hold the button before them, and they give way slowly, then stay where they were left.
#pragma once

#include <vector>

#include "CityLayout.h"

namespace PeakCore
{
struct LiftPull
{
	static constexpr double Wide = 52.0;    // how far each leaf goes, cm
	static constexpr double Stiff = 0.45;   // seconds until they move at all
	static constexpr double Speed = 34.0;   // cm/s once they run
	static constexpr double Across = 62.0;  // the player stands no farther to the side
	static constexpr double Before = 95.0;  // and no farther away

	double Open = 0.0;   // cm, each leaf
	double Effort = 0.0; // seconds the player has been pulling

	bool IsOpen() const { return Open >= Wide; }

	/** True while the leaves move. Nobody holds them back, so what is open stays open. */
	bool Update(bool pulls, double dt)
	{
		Effort = pulls && !IsOpen() ? Effort + dt : 0.0;
		if (Effort <= Stiff)
		{
			return false;
		}
		const double ease = Clamp((Effort - Stiff) / 0.5, 0.15, 1.0); // heavy at first
		Open = std::min(Wide, Open + Speed * ease * dt);
		return true;
	}

	/** Whether somebody there, looking that way, can put the fingers between the leaves. */
	static bool Reaches(const CityLayout::LiftDoor& door, const Vec3& feet, const Vec3& look)
	{
		const Vec3 p = door.At.ToLocal(feet);
		return std::fabs(p.x) < Across && p.y > 0.0 && p.y < Before && std::fabs(p.z) < 60.0 && Dot(look, door.At.Y) < -0.6;
	}
};
}
