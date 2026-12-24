#pragma once

// Hands close to the eye. Separate fingers stuck into a palm look like a doll's, so palm and fingers flow into one surface
// here: every part is a field of distances, the fields melt together at the roots of the fingers, and the mesh is laid
// around the result. Every corner also knows how near it is to a fingernail and to the fold of a joint.

#include "Shapes.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace PeakCore
{
namespace Shapes
{
class SkinSurface
{
public:
	void Add(const std::vector<Slice>& slices, const Vec3& hint, bool digit)
	{
		Part part{slices, hint, digit, {1e9, 1e9, 1e9}, {-1e9, -1e9, -1e9}, {}, {}};
		for (const Slice& s : slices)
		{
			const double r = std::max(s.Side, s.Front) * 1.1;
			part.Low = {std::min(part.Low.x, s.At.x - r), std::min(part.Low.y, s.At.y - r), std::min(part.Low.z, s.At.z - r)};
			part.High = {std::max(part.High.x, s.At.x + r), std::max(part.High.y, s.At.y + r), std::max(part.High.z, s.At.z + r)};
		}
		const size_t n = slices.size();
		for (size_t i = 0; i + 1 < n; ++i)
		{
			const Vec3 axis = slices[i + 1].At - slices[i].At;
			const double length = Length(axis);
			const Vec3 facing = axis * (1.0 / length), front = Normalized(hint - facing * Dot(hint, facing), {1, 0, 0});
			part.Legs.push_back({facing, front, Cross(front, facing), length});
		}
		if (digit && n >= 3)
		{
			const Vec3 last = Normalized(slices[n - 1].At - slices[n - 2].At), before = Normalized(slices[n - 2].At - slices[n - 3].At);
			const Vec3 bend = before - last; // towards the outside of the curled finger
			part.Back = Normalized(bend - last * Dot(bend, last), hint);
		}
		Parts.push_back(part);
	}

	/** Two triangles for every square of this size on the skin. */
	ShapeMesh Mesh(int slot, bool mirror, double size = .34) const
	{
		constexpr int Block = 4;
		Vec3 low{1e9, 1e9, 1e9}, high{-1e9, -1e9, -1e9};
		for (const Part& part : Parts)
		{
			low = {std::min(low.x, part.Low.x), std::min(low.y, part.Low.y), std::min(low.z, part.Low.z)};
			high = {std::max(high.x, part.High.x), std::max(high.y, part.High.y), std::max(high.z, part.High.z)};
		}
		low = low - Vec3{1.2, 1.2, 1.2};
		const auto count = [size](double length) { return (static_cast<int>((length + 1.2) / size) / Block + 1) * Block; };
		const int nx = count(high.x - low.x), ny = count(high.y - low.y), nz = count(high.z - low.z);
		const auto index = [&](int x, int y, int z) { return static_cast<size_t>((z * ny + y) * nx + x); };
		const auto place = [&](int x, int y, int z) { return low + Vec3{x * size, y * size, z * size}; };
		std::vector<float> field(static_cast<size_t>(nx) * static_cast<size_t>(ny) * static_cast<size_t>(nz));
		const double half = (Block - 1) * size * .5, far = half * 1.733 * 1.25 + .3;
		for (int z = 0; z < nz; z += Block)
		{
			for (int y = 0; y < ny; y += Block)
			{
				for (int x = 0; x < nx; x += Block)
				{
					const double middle = Distance(place(x, y, z) + Vec3{half, half, half});
					for (int k = 0; k < Block * Block * Block; ++k)
					{
						const int a = x + k % Block, b = y + k / Block % Block, c = z + k / (Block * Block);
						field[index(a, b, c)] = static_cast<float>(std::fabs(middle) > far ? middle : Distance(place(a, b, c)));
					}
				}
			}
		}

		// One corner in every cell that the skin passes through, moved onto the skin.
		std::vector<int> made(field.size(), -1);
		std::vector<Vec3> points;
		for (int z = 0; z + 1 < nz; ++z)
		{
			for (int y = 0; y + 1 < ny; ++y)
			{
				for (int x = 0; x + 1 < nx; ++x)
				{
					Vec3 sum;
					int crossings = 0;
					for (int axis = 0; axis < 3; ++axis)
					{
						for (int k = 0; k < 4; ++k)
						{
							int from[3] = {0, 0, 0};
							from[(axis + 1) % 3] = k & 1;
							from[(axis + 2) % 3] = k >> 1;
							int to[3] = {from[0], from[1], from[2]};
							to[axis] = 1;
							const double a = field[index(x + from[0], y + from[1], z + from[2])], b = field[index(x + to[0], y + to[1], z + to[2])];
							if ((a < 0.0) != (b < 0.0))
							{
								const Vec3 p = place(x + from[0], y + from[1], z + from[2]), q = place(x + to[0], y + to[1], z + to[2]);
								sum += p + (q - p) * (a / (a - b));
								++crossings;
							}
						}
					}
					if (crossings > 0)
					{
						Vec3 p = sum * (1.0 / crossings);
						constexpr double E = .05;
						const double here = Distance(p);
						const Vec3 slope = Vec3{Distance({p.x + E, p.y, p.z}) - here, Distance({p.x, p.y + E, p.z}) - here, Distance({p.x, p.y, p.z + E}) - here} * (1.0 / E);
						p = p - slope * (here / std::max(Dot(slope, slope), .2));
						// Each corner stays well inside its cell, or two could meet and leave a triangle without a surface.
						const Vec3 corner = place(x, y, z);
						const double least = size * .08, most = size * .92;
						made[index(x, y, z)] = static_cast<int>(points.size());
						points.push_back(corner + Vec3{std::clamp(p.x - corner.x, least, most), std::clamp(p.y - corner.y, least, most), std::clamp(p.z - corner.z, least, most)});
					}
				}
			}
		}

		ShapeMesh mesh;
		mesh.Sections.push_back({slot, {}});
		std::vector<int>& out = mesh.Sections[0].Indices;
		std::vector<Vec3> normals(points.size());
		const auto triangle = [&](int a, int b, int c)
		{
			const Vec3 &p = points[static_cast<size_t>(a)], &q = points[static_cast<size_t>(b)], &r = points[static_cast<size_t>(c)];
			const Vec3 cross = Cross(q - p, r - p);
			for (const int corner : {a, b, c})
			{
				normals[static_cast<size_t>(corner)] += cross;
			}
			out.push_back(a);
			out.push_back(mirror ? c : b);
			out.push_back(mirror ? b : c);
		};
		for (int z = 1; z + 1 < nz; ++z)
		{
			for (int y = 1; y + 1 < ny; ++y)
			{
				for (int x = 1; x + 1 < nx; ++x)
				{
					const bool inside = field[index(x, y, z)] < 0.0f;
					for (int axis = 0; axis < 3; ++axis)
					{
						const int step[3] = {axis == 0, axis == 1, axis == 2};
						if ((field[index(x + step[0], y + step[1], z + step[2])] < 0.0f) == inside)
						{
							continue;
						}
						const auto cell = [&](int u, int v)
						{
							int at[3] = {x, y, z};
							at[(axis + 1) % 3] -= u;
							at[(axis + 2) % 3] -= v;
							return made[index(at[0], at[1], at[2])];
						};
						int quad[4] = {cell(1, 1), cell(0, 1), cell(0, 0), cell(1, 0)};
						if (!inside)
						{
							std::swap(quad[1], quad[3]);
						}
						const auto far2 = [&](int a, int b) { const Vec3 d = points[static_cast<size_t>(quad[a])] - points[static_cast<size_t>(quad[b])]; return Dot(d, d); };
						const int turn = far2(0, 2) <= far2(1, 3) ? 0 : 1;
						triangle(quad[turn], quad[turn + 1], quad[turn + 2]);
						triangle(quad[turn], quad[turn + 2], quad[(turn + 3) % 4]);
					}
				}
			}
		}
		for (size_t i = 0; i < points.size(); ++i)
		{
			ShapeVertex vertex{points[i], Normalized(normals[i])};
			Mark(points[i], vertex);
			if (mirror)
			{
				vertex.At.y = -vertex.At.y;
				vertex.Normal.y = -vertex.Normal.y;
			}
			mesh.Vertices.push_back(vertex);
		}
		// Deep in the furrow between two fingers the skin turns so sharply that a face needs a normal of its own.
		for (size_t t = 0; t + 2 < out.size(); t += 3)
		{
			const auto at = [&](size_t k) -> const ShapeVertex& { return mesh.Vertices[static_cast<size_t>(out[t + k])]; };
			const Vec3 face = Normalized(Cross(at(1).At - at(0).At, at(2).At - at(0).At));
			for (size_t k = 0; k < 3; ++k)
			{
				if (Dot(at(k).Normal, face) < .2)
				{
					ShapeVertex own = at(k);
					own.Normal = Normalized(own.Normal * .5 + face, face);
					out[t + k] = static_cast<int>(mesh.Vertices.size());
					mesh.Vertices.push_back(own);
				}
			}
		}
		std::vector<int> renamed(mesh.Vertices.size(), -1);
		std::vector<ShapeVertex> kept;
		for (int& corner : out)
		{
			int& name = renamed[static_cast<size_t>(corner)];
			if (name < 0)
			{
				name = static_cast<int>(kept.size());
				kept.push_back(mesh.Vertices[static_cast<size_t>(corner)]);
			}
			corner = name;
		}
		mesh.Vertices = std::move(kept);
		return mesh;
	}

private:
	struct Leg { Vec3 Facing, Front, Side; double Length; };
	struct Part
	{
		std::vector<Slice> Slices;
		Vec3 Hint;
		bool Digit;
		Vec3 Low, High;
		Vec3 Back; // the side of the nail
		std::vector<Leg> Legs; // between two slices
	};

	/** How far a point is from one part, and how far along the part from 0 to 1. */
	static double PartDistance(const Part& part, const Vec3& p, double& along)
	{
		double best = 1e9;
		const size_t n = part.Slices.size();
		for (size_t i = 0; i + 1 < n; ++i)
		{
			const Slice &a = part.Slices[i], &b = part.Slices[i + 1];
			const auto& [facing, front, side, length] = part.Legs[i];
			const double t = std::clamp(Dot(p - a.At, facing) / length, 0.0, 1.0);
			const Vec3 q = p - (a.At + facing * (length * t));
			const double widest = std::max({a.Side, a.Front, b.Side, b.Front}) * 1.2;
			if (best < 1e8 && Dot(q, q) > (best + widest) * (best + widest))
			{
				continue; // cannot be nearer
			}
			const double wide = a.Side + (b.Side - a.Side) * t, deep = a.Front + (b.Front - a.Front) * t, power = a.Power + (b.Power - a.Power) * t;
			const double thin = std::min(wide, deep), end = thin * .9;
			const double u = Dot(q, side) / wide, v = Dot(q, front) / deep, w = Dot(q, facing) / end;
			const double r = power < 2.02 ? std::sqrt(u * u + v * v + w * w)
				: std::pow(std::pow(std::fabs(u), power) + std::pow(std::fabs(v), power) + std::pow(std::fabs(w), power), 1.0 / power);
			const double slope = std::sqrt(u * u / (wide * wide) + v * v / (deep * deep) + w * w / (end * end));
			const double d = r < 1e-6 ? -thin : (r - 1.0) * r / std::max(slope, 1e-6);
			if (d < best)
			{
				best = d;
				along = (static_cast<double>(i) + t) / static_cast<double>(n - 1);
			}
		}
		return best;
	}

	double Distance(const Vec3& p) const
	{
		double total = 1e9;
		for (const Part& part : Parts)
		{
			const Vec3 out{std::max({part.Low.x - p.x, p.x - part.High.x, 0.0}), std::max({part.Low.y - p.y, p.y - part.High.y, 0.0}), std::max({part.Low.z - p.z, p.z - part.High.z, 0.0})};
			const double away = Length(out);
			if (away > 1.2 && away > total + 1.2)
			{
				continue;
			}
			double along = 0.0;
			const double d = PartDistance(part, p, along);
			// Fingers grow out of the hand, but their ends only touch what they lie on.
			const double root = std::clamp(along / .3, 0.0, 1.0), melt = part.Digit ? .95 + (.14 - .95) * root * root * (3.0 - 2.0 * root) : 1.1;
			const double h = std::max(melt - std::fabs(total - d), 0.0) / melt;
			total = std::min(total, d) - h * h * melt * .25;
		}
		return total;
	}

	/** The edge of a nail is at one half. A fold is 1 in the middle of a joint. Both fall evenly, so few corners do. */
	void Mark(const Vec3& p, ShapeVertex& vertex) const
	{
		double nearest = 1e9;
		for (const Part& part : Parts)
		{
			double along = 0.0;
			const double d = PartDistance(part, p, along);
			if (d > nearest)
			{
				continue;
			}
			nearest = d;
			vertex.Nail = vertex.Fold = 0.0;
			const size_t n = part.Slices.size();
			if (!part.Digit || n < 3)
			{
				continue;
			}
			const Slice& tip = part.Slices[n - 1];
			const Vec3 forward = Normalized(tip.At - part.Slices[n - 2].At), across = Cross(forward, part.Back);
			const Vec3 q = p - tip.At;
			const double r = tip.Side, x = (Dot(q, forward) - .05 * r) / (.95 * r), y = Dot(q, across) / (.78 * r);
			if (Dot(q, part.Back) > .1 * r)
			{
				vertex.Nail = std::clamp(1.5 - std::pow(std::pow(std::fabs(x), 3.0) + std::pow(std::fabs(y), 3.0), 1.0 / 3.0), 0.0, 1.0);
			}
			for (size_t i = 1; i + 1 < n; ++i)
			{
				const Vec3 through = Normalized(part.Slices[i + 1].At - part.Slices[i - 1].At), from = p - part.Slices[i].At;
				const double radius = part.Slices[i].Side;
				if (Length(from) < 2.0 * radius)
				{
					vertex.Fold = std::max(vertex.Fold, 1.0 - std::fabs(Dot(from, through)) / (.95 * radius));
				}
			}
		}
	}

	std::vector<Part> Parts;
};

/** Collects the parts of a hand: one surface for the player's own, plain solids for everybody else's. */
class HandParts
{
public:
	HandParts(int slot, bool fine, double side) : Slot(slot), Fine(fine), Side(side) {}

	void Palm(const std::vector<Slice>& slices, const Vec3& hint, int around, double roundStart, double roundEnd)
	{
		Fine ? Skin.Add(slices, hint, false) : Put(Limb(slices, hint, around, roundStart, roundEnd));
	}
	void Digit(const std::vector<Vec3>& joints, const std::vector<double>& radii, const Vec3& hint)
	{
		if (!Fine)
		{
			Put(Wire(joints, radii, hint, 5, 0, .8));
			return;
		}
		std::vector<Slice> slices;
		for (size_t i = 0; i < joints.size(); ++i)
		{
			const double r = radii[std::min(i, radii.size() - 1)];
			slices.push_back({joints[i], r, r});
		}
		Skin.Add(slices, hint, true);
	}
	ShapeMesh Result() const { return Fine ? Skin.Mesh(Slot, Side < 0.0) : Plain.Result(); }

private:
	void Put(Solid solid)
	{
		if (Side < 0.0)
		{
			solid.Mirror();
		}
		Plain.Add(solid, Slot, 80);
	}

	SkinSurface Skin;
	ShapeBuilder Plain;
	int Slot;
	bool Fine;
	double Side;
};
}
}
