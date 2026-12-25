// A number for the shape of a generated model. PeakBake.cpp names assets by it, so that an asset is only used for the very
// shape it was made from.
#pragma once

#include <cmath>
#include <cstdint>

#include "Shapes.h"

namespace PeakCore
{
/** Changes with every vertex, triangle and finish. The same program always gives the same number for the same model. */
inline uint64_t ShapeHash(const ShapeMesh& mesh, uint64_t seed = 1)
{
	uint64_t hash = seed;
	const auto add = [&hash](uint64_t value)
	{
		hash = (hash ^ value) * 0x9E3779B97F4A7C15ull;
		hash ^= hash >> 29;
	};
	for (const ShapeVertex& vertex : mesh.Vertices)
	{
		for (const double part : {vertex.At.x, vertex.At.y, vertex.At.z, vertex.Normal.x, vertex.Normal.y, vertex.Normal.z})
		{
			add(static_cast<uint64_t>(std::llround(part * 1000.0)));
		}
	}
	for (const ShapeSection& section : mesh.Sections)
	{
		add(static_cast<uint64_t>(section.Slot) << 32 | section.Indices.size());
		for (const auto index : section.Indices)
		{
			add(static_cast<uint64_t>(index));
		}
	}
	return hash;
}
}
