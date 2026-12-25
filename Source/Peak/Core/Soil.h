// How dirty the disaster has left each storey, and where tiles and boards are laid from. No engine code, so it can be tested on its own.
#pragma once

#include "EdgeCover.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace PeakCore
{
/** Counts what broke and what burns. M_RealSurface multiplies dirt, dust, streaks and worn edges by the result. */
class Soil
{
public:
	explicit Soil(const CityLayout& city)
		: Towers{&city.FrameOf(Region::Alder), &city.FrameOf(Region::Birch)}
	{
		for (Storeys& tower : Amount)
		{
			tower.fill(Untouched);
		}
		for (const Block& b : city.Blocks)
		{
			if (b.Material == Surface::Rubble && b.When != Moment::Before && !HasOtherFinish(b))
			{
				Add(b.Box.Origin, 0.06 * 8e-6 * b.Half.x * b.Half.y * b.Half.z);
			}
		}
		for (const Fire& fire : city.Fires)
		{
			Add(fire.Position + Vec3{0, 0, 5}, 0.15);
		}
	}

	/** From nearly 0, where nothing happened, to 1. The same for a whole storey, because a step between two blocks of a wall would show. */
	double Of(const Block& block) const
	{
		int tower = 0, storey = 0;
		return block.Material != Surface::Asphalt && Find(block.Box.Origin, tower, storey) ? std::min(Amount[static_cast<size_t>(tower)][static_cast<size_t>(storey)], 1.0) : 1.0;
	}

	/** In a tower tiles start at its own grid, as the rails of hung ceilings do. The street has to stay where it is, as its map is laid by place. */
	Vec3 ZeroOf(const Block& block) const
	{
		int tower = 0, storey = 0;
		return block.Material != Surface::Asphalt && Find(block.Box.Origin, tower, storey) ? Towers[static_cast<size_t>(tower)]->Origin : Vec3{};
	}

private:
	static constexpr double Untouched = 0.15; // the blasts shook dust loose everywhere
	static constexpr int Levels = 34;
	using Storeys = std::array<double, Levels>;

	bool Find(const Vec3& at, int& tower, int& storey) const
	{
		constexpr double Reach = CityLayout::HalfWidth + 40.0; // with the outer walls
		for (tower = 0; tower < 2; ++tower)
		{
			const Vec3 p = Towers[static_cast<size_t>(tower)]->ToLocal(at);
			storey = static_cast<int>(std::floor((p.z + CityLayout::SlabThickness) / CityLayout::StoreyHeight));
			if (std::fabs(p.x) <= Reach && std::fabs(p.y) <= Reach && storey >= 0 && storey < Levels)
			{
				return true;
			}
		}
		return false;
	}

	void Add(const Vec3& at, double by)
	{
		int tower = 0, storey = 0;
		if (Find(at, tower, storey))
		{
			Amount[static_cast<size_t>(tower)][static_cast<size_t>(storey)] += by;
		}
	}

	std::array<const Frame*, 2> Towers;
	std::array<Storeys, 2> Amount;
};
}
