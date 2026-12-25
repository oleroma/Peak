// Which edges of the city's blocks are really corners. A wall is made of several blocks, and without this every seam
// between two of them would look like a rounded, chipped edge. No engine code, so it can be tested on its own.
#pragma once

#include "CityLayout.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace PeakCore
{
/** Thin sheets on a floor are floorboards, carpet or tiles rather than furniture of the same material. What is made of
 *  rubble but thin and large is a coat, a blanket or a mat, and what is black but too small for a road is plastic. Tiles are
 *  slabs of stone on the ground floors, wide white sheets are hung ceilings, and the long strips of concrete beside the road are paved. */
inline bool HasOtherFinish(const Block& block)
{
	const Vec3& h = block.Half;
	if (block.Material == Surface::Rubble)
	{
		return std::min({h.x, h.y, h.z}) <= 4.1 && std::max({h.x, h.y, h.z}) >= 17.0;
	}
	if (block.Material == Surface::Asphalt)
	{
		return std::max({h.x, h.y, h.z}) < 150.0;
	}
	if (block.Material == Surface::TileFloor)
	{
		return block.Box.Origin.z < 200.0;
	}
	if (block.Material == Surface::White)
	{
		return h.z <= 0.8 && std::max(h.x, h.y) >= 150.0;
	}
	if (block.Material == Surface::Concrete)
	{
		return h.z <= 12.0 && std::max(h.x, h.y) >= 1000.0 && block.Box.Origin.z < 50.0;
	}
	return h.z <= 0.8 && std::min(h.x, h.y) >= 35.0;
}

/** What M_RealSurface reads per instance, in this order. Content/Python/peak_surface.py explains the bits. */
struct EdgeData
{
	int Open = 4095;            // 12 edges: along axis c, bit c * 4 + (lower other axis > 0) + 2 * (higher other axis > 0)
	std::array<int, 2> Corners{}; // faces -x +x -y | +y -z +z, 4 bits each: something stands on the face at its -a +a -b +b edge
	Vec3 Centre;                // along the block's own axes from `zero`, so blocks of one wall share their texture
};

class EdgeCover
{
public:
	explicit EdgeCover(const std::vector<Block>& blocks)
		: Blocks(blocks)
	{
		for (size_t n = 0; n < Blocks.size(); ++n)
		{
			const Surface s = Blocks[n].Material;
			if (s == Surface::Glass || s == Surface::Light || s == Surface::WarmLight || s == Surface::Ember)
			{
				continue;
			}
			Vec3 low, high;
			Bounds(Blocks[n], low, high);
			for (int x = Cell(low.x); x <= Cell(high.x); ++x)
			{
				for (int y = Cell(low.y); y <= Cell(high.y); ++y)
				{
					for (int z = Cell(low.z); z <= Cell(high.z); ++z)
					{
						Cells[Key(x, y, z)].push_back(static_cast<int>(n));
					}
				}
			}
		}
	}

	EdgeData Look(const Block& block, const Vec3& zero = {}) const
	{
		EdgeData found;
		const Vec3 axes[3] = {block.Box.X, block.Box.Y, block.Box.Z};
		const double half[3] = {block.Half.x, block.Half.y, block.Half.z};
		const Vec3 from = block.Box.Origin - zero;
		found.Centre = {Dot(from, axes[0]), Dot(from, axes[1]), Dot(from, axes[2])};
		found.Open = 0;
		for (int along = 0; along < 3; ++along)
		{
			const int low = along == 0 ? 1 : 0, high = along == 2 ? 1 : 2;
			for (int corner = 0; corner < 4; ++corner)
			{
				const double lowSide = corner & 1 ? 1.0 : -1.0, highSide = corner & 2 ? 1.0 : -1.0;
				int open = 0, onLow = 0, onHigh = 0;
				for (int n = 0; n < Probes; ++n)
				{
					const Vec3 at = block.Box.Origin + axes[along] * (half[along] * (2.0 * (n + 0.5) / Probes - 1.0));
					const auto taken = [&](double lowBy, double highBy)
					{
						return Inside(block, at + axes[low] * (lowSide * (half[low] + lowBy)) + axes[high] * (highSide * (half[high] + highBy)));
					};
					const bool outside = taken(Gap, Gap), beyondLow = taken(Gap, -Gap), beyondHigh = taken(-Gap, Gap);
					open += !outside && !beyondLow && !beyondHigh;
					onLow += outside && !beyondLow;   // free in front of the low face, blocked past its edge
					onHigh += outside && !beyondHigh;
				}
				if (open * 2 > Probes)
				{
					found.Open |= 1 << (along * 4 + corner);
				}
				if (onLow * 2 > Probes)
				{
					Mark(found, low * 2 + (corner & 1), high > 3 - low - high ? 2 + (corner >> 1) : corner >> 1);
				}
				if (onHigh * 2 > Probes)
				{
					Mark(found, high * 2 + (corner >> 1), low > 3 - low - high ? 2 + (corner & 1) : corner & 1);
				}
			}
		}
		return found;
	}

private:
	static constexpr int Probes = 9;
	static constexpr double Gap = 0.7; // cm. Less than the thinnest skirting, more than the cracks between blocks.
	static constexpr double CellSize = 250.0;

	static int Cell(double v) { return static_cast<int>(std::floor(v / CellSize)); }
	static int64_t Key(int x, int y, int z) { return (static_cast<int64_t>(x + 32768) << 32) | (static_cast<int64_t>(y + 32768) << 16) | static_cast<int64_t>(z + 32768); }

	static void Mark(EdgeData& data, int face, int side)
	{
		data.Corners[static_cast<size_t>(face / 3)] |= 1 << (face % 3 * 4 + side);
	}

	static void Bounds(const Block& block, Vec3& low, Vec3& high)
	{
		const auto reach = [&](double x, double y, double z) { return std::abs(x) * block.Half.x + std::abs(y) * block.Half.y + std::abs(z) * block.Half.z; };
		const Frame& b = block.Box;
		const Vec3 r{reach(b.X.x, b.Y.x, b.Z.x), reach(b.X.y, b.Y.y, b.Z.y), reach(b.X.z, b.Y.z, b.Z.z)};
		low = b.Origin - r;
		high = b.Origin + r;
	}

	bool Inside(const Block& self, const Vec3& at) const
	{
		const auto cell = Cells.find(Key(Cell(at.x), Cell(at.y), Cell(at.z)));
		if (cell == Cells.end())
		{
			return false;
		}
		for (const int n : cell->second)
		{
			const Block& other = Blocks[static_cast<size_t>(n)];
			if (&other == &self || (other.When != Moment::Always && other.When != self.When))
			{
				continue;
			}
			const Vec3 d = at - other.Box.Origin;
			if (std::abs(Dot(d, other.Box.X)) <= other.Half.x && std::abs(Dot(d, other.Box.Y)) <= other.Half.y && std::abs(Dot(d, other.Box.Z)) <= other.Half.z)
			{
				return true;
			}
		}
		return false;
	}

	const std::vector<Block>& Blocks;
	std::unordered_map<int64_t, std::vector<int>> Cells;
};
}
