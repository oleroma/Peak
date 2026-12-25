// Writes what Tests/cover_check.py compares: for one place of every model that people can hide behind, the boxes that stop
// bullets and the models drawn there, both seen from the first model of the set.
#include <cstdio>
#include <map>
#include <set>
#include <vector>

#include "CityLayout.h"
#include "PropRig.h"

using namespace PeakCore;

int main()
{
	const CityLayout city;
	std::map<int, std::vector<const Block*>> boxes;
	std::map<int, std::vector<const PropPlace*>> models;
	for (const Block& b : city.Blocks)
	{
		if (b.Prop >= 0 && b.When != Moment::Before)
		{
			boxes[b.Prop].push_back(&b);
		}
	}
	for (const PropPlace& p : city.Props)
	{
		if (p.Set >= 0)
		{
			models[p.Set].push_back(&p);
		}
	}
	std::set<int> shown, meshes;
	for (const auto& [set, places] : models)
	{
		const auto stops = boxes.find(set);
		const int rig = FindPropRig(places[0]->Kind, places[0]->Paint), key = static_cast<int>(places[0]->Kind) * 100 + rig + 1;
		if (stops == boxes.end() || shown.count(key))
		{
			continue;
		}
		double largest = 0.0;
		for (const Block* b : stops->second)
		{
			largest = std::max(largest, Length(b->Half));
		}
		if (largest < 25.0)
		{
			continue; // nobody hides behind a bottle
		}
		shown.insert(key);
		const Frame& home = places[0]->At;
		std::printf("set %d\n", set);
		for (const Block* b : stops->second)
		{
			std::printf("box");
			for (int c = 0; c < 8; ++c)
			{
				const Vec3 p = home.ToLocal(b->Box.ToWorld({c & 1 ? b->Half.x : -b->Half.x, c & 2 ? b->Half.y : -b->Half.y, c & 4 ? b->Half.z : -b->Half.z}));
				std::printf(" %.2f %.2f %.2f", p.x, p.y, p.z);
			}
			std::printf("\n");
		}
		for (const PropPlace* place : places)
		{
			const int own = FindPropRig(place->Kind, place->Paint), kind = static_cast<int>(place->Kind);
			const Vec3 at = home.ToLocal(place->At.Origin), x = home.ToLocal(home.Origin + place->At.X), y = home.ToLocal(home.Origin + place->At.Y), z = home.ToLocal(home.Origin + place->At.Z);
			std::printf("model %d %s", kind, own >= 0 ? GetPropRig(own).Asset : "-");
			for (const Vec3& v : {at, x, y, z, place->Scale})
			{
				std::printf(" %.5f %.5f %.5f", v.x, v.y, v.z);
			}
			const PropRig rigged = own >= 0 ? GetPropRig(own) : PropRig{place->Kind, "-"};
			std::printf(" %d %.5f %.5f %.5f %.6f %.6f %.6f\n", rigged.HalfTurn ? 1 : 0, rigged.Offset.x, rigged.Offset.y, rigged.Offset.z, rigged.Scale.x, rigged.Scale.y, rigged.Scale.z);
			if (own < 0)
			{
				meshes.insert(kind);
			}
		}
	}
	for (const int kind : meshes)
	{
		const ShapeMesh mesh = MakePropModel(static_cast<PropKind>(kind), true);
		std::printf("mesh %d\n", kind);
		for (const ShapeSection& section : mesh.Sections)
		{
			for (size_t t = 0; t + 2 < section.Indices.size(); t += 3)
			{
				std::printf("t");
				for (int c = 0; c < 3; ++c)
				{
					const Vec3& p = mesh.Vertices[static_cast<size_t>(section.Indices[t + c])].At;
					std::printf(" %.3f %.3f %.3f", p.x, p.y, p.z);
				}
				std::printf("\n");
			}
		}
	}
}
