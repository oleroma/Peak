// Prints one of the generated guns of Core/WeaponModels.h for build_glock.py: a line for each triangle with its part, its
// finish and its corners, in the gun's frame of Weapons.h.
#include <cstdio>
#include <cstdlib>

#include "WeaponModels.h"

int main(int count, char** given)
{
	using namespace PeakCore;
	const WeaponId id = static_cast<WeaponId>(count > 1 ? std::atoi(given[1]) : 3);
	const auto model = MakeGunModel(id);
	for (int part = 0; part < GunPartCount; ++part)
	{
		const ShapeMesh& mesh = model.Parts[part];
		for (const ShapeSection& section : mesh.Sections)
		{
			for (size_t i = 0; i + 2 < section.Indices.size(); i += 3)
			{
				std::printf("%d %d", part, section.Slot);
				for (size_t corner = i; corner < i + 3; ++corner)
				{
					const Vec3& at = mesh.Vertices[section.Indices[corner]].At;
					std::printf(" %.5f %.5f %.5f", at.x, at.y, at.z);
				}
				std::printf("\n");
			}
		}
	}
}
