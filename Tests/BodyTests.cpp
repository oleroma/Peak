// The drawn body against the body that can be shot: neither may stick out of the other by more than clothes and hair do.
#include <algorithm>
#include <map>
#include <vector>

#include "BodyShape.h"
#include "Check.h"

using namespace PeakCore;

namespace
{
double DistanceTo(const BodyCapsule<Zone>& zone, const Vec3& p)
{
	const Vec3 axis = zone.B - zone.A;
	const double square = Dot(axis, axis);
	const double t = square > 1e-9 ? Clamp(Dot(p - zone.A, axis) / square, 0.0, 1.0) : 0.0;
	return Length(p - (zone.A + axis * t)) - zone.Radius;
}

double Outside(const std::vector<BodyCapsule<Zone>>& zones, const Vec3& p)
{
	double least = 1e9;
	for (const auto& zone : zones)
	{
		least = std::min(least, DistanceTo(zone, p));
	}
	return least;
}

std::vector<BodyPose> SomePoses()
{
	std::vector<BodyPose> poses(6);
	poses[1].Lean.AngleDeg = -LeanPose::FullLeanDeg;
	poses[2].Lean.AngleDeg = 20;
	poses[2].Lean.Posture.Crouch = 1;
	poses[3].StrideAmount = 1;
	poses[3].StridePhase = 1.3;
	poses[4].Lean.Posture.Down = 1;
	poses[4].AimPitchDeg = 25;
	poses[5].FallDeg = 88;
	return poses;
}
}

int main()
{
	std::vector<ShapeMesh> meshes;
	size_t triangles = 0;
	for (int i = 0; i < static_cast<int>(BodyPiece::Count); ++i)
	{
		meshes.push_back(ShapeOf(static_cast<BodyPiece>(i)));
		const ShapeMesh& mesh = meshes.back();
		triangles += static_cast<BodyPiece>(i) == BodyPiece::HoodedHead ? 0 : mesh.Fabrics.size();
		EXPECT(mesh.Fabrics.size() * 3 == mesh.Triangles.size());
		EXPECT(mesh.Normals.size() == mesh.Points.size());
		std::map<std::pair<int, int>, int> edges;
		double volume = 0.0;
		for (size_t t = 0; t < mesh.Triangles.size(); t += 3)
		{
			const int corner[3] = {mesh.Triangles[t], mesh.Triangles[t + 1], mesh.Triangles[t + 2]};
			for (int k = 0; k < 3; ++k)
			{
				++edges[{corner[k], corner[(k + 1) % 3]}];
			}
			const auto at = [&](int k) { return mesh.Points[static_cast<size_t>(corner[k])]; };
			volume += Dot(at(0), Cross(at(1), at(2))) / 6.0;
		}
		EXPECT(volume > 0.0); // the right way out
		EXPECT(std::all_of(edges.begin(), edges.end(), [&](const auto& e) { return e.second == 1 && edges.count({e.first.second, e.first.first}) == 1; })); // no holes
	}
	std::printf("%zu triangles in a person\n", triangles);
	EXPECT(triangles < 20000);

	double furthest = 0.0, bare = 0.0;
	for (const BodyPose& pose : SomePoses())
	{
		const auto zones = BodyZones(pose);
		std::vector<Vec3> skin;
		for (size_t i = 0; i < meshes.size(); ++i)
		{
			const PieceFrame frame = FrameOf(static_cast<BodyPiece>(i), pose);
			EXPECT(std::fabs(Dot(Cross(frame.X, frame.Y), frame.Z) - 1.0) < 1e-6);
			double worst = 0.0;
			for (const Vec3& p : meshes[i].Points)
			{
				const Vec3 world = frame.Place(p);
				skin.push_back(world);
				worst = std::max(worst, Outside(zones, world));
			}
			if (worst > 4.0)
			{
				std::printf("piece %zu sticks out %.1f cm\n", i, worst);
			}
			EXPECT(worst <= 4.0);
			furthest = std::max(furthest, worst);
		}
		// And the other way round: a zone that nobody can see would be a hit from nothing.
		for (const auto& zone : zones)
		{
			for (int k = 0; k < 400; ++k)
			{
				const double z = 1.0 - 2.0 * (k + .5) / 400, r = std::sqrt(1.0 - z * z), a = 2.399963 * k;
				const Vec3 p = (k % 2 ? zone.A : zone.B) + Vec3{r * std::cos(a), r * std::sin(a), z} * zone.Radius;
				if (Outside(zones, p) < -.01)
				{
					continue;
				}
				double nearest = 1e9;
				for (const Vec3& s : skin)
				{
					nearest = std::min(nearest, Length(s - p));
				}
				bare = std::max(bare, nearest);
			}
		}
	}
	std::printf("drawn at most %.1f cm outside the zones, zones at most %.1f cm from the drawn surface\n", furthest, bare);
	EXPECT(bare < 5.0);
	return Report();
}
