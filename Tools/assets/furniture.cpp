// Writes every generated prop of Core/PropModels.h as text, for build_shine.py, which furnishes rooms with them.
//   g++ -std=c++20 -O1 -I Source/Peak Tools/assets/furniture.cpp -o furniture && ./furniture FOLDER
// One file per kind: numbers of vertices and sections; place and normal of each vertex; finish and corners of each section.
#include <cstdio>

#include "Core/PropModels.h"

int main(int count, char** arguments)
{
	using namespace PeakCore;
	for (int kind = 0; count > 1 && kind < static_cast<int>(PropKind::Count); ++kind)
	{
		const ShapeMesh model = MakePropModel(static_cast<PropKind>(kind), true);
		char name[512];
		std::snprintf(name, sizeof name, "%s/%03d.txt", arguments[1], kind);
		std::FILE* file = std::fopen(name, "w");
		if (!file)
		{
			std::fprintf(stderr, "%s cannot be written\n", name);
			return 1;
		}
		std::fprintf(file, "%zu %zu\n", model.Vertices.size(), model.Sections.size());
		for (const ShapeVertex& v : model.Vertices)
		{
			std::fprintf(file, "%.3f %.3f %.3f %.3f %.3f %.3f\n", v.At.x, v.At.y, v.At.z, v.Normal.x, v.Normal.y, v.Normal.z);
		}
		for (const ShapeSection& section : model.Sections)
		{
			std::fprintf(file, "%d %zu\n", static_cast<int>(section.Slot), section.Indices.size());
			for (const auto index : section.Indices)
			{
				std::fprintf(file, "%d ", static_cast<int>(index));
			}
			std::fprintf(file, "\n");
		}
		std::fclose(file);
	}
	return 0;
}
