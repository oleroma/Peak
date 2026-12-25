// Smooth solids made from a few numbers: what guns and people are drawn with instead of boxes.
// Same axes as the rest of Core: x forward, y right, z up, centimetres.
// Winding: for a triangle a, b, c the outside is where Cross(b - a, c - a) points, by numbers. Unreal wants the
// opposite order, and PeakShapes.cpp turns it around there.
#pragma once

#include <array>
#include <vector>

#include "PeakMath.h"

namespace PeakCore
{
// ---------------------------------------------------------------- the finished mesh

struct ShapeVertex
{
	Vec3 At;
	Vec3 Normal;
	double Nail = 0.0, Fold = 0.0; // see SkinSurface.h
	Vec3 Part{1, 1, 1}; // how long, wide and high the solid is that it belongs to
};

/** Triangles of one finish, three indices each. */
struct ShapeSection
{
	int Slot = 0;
	std::vector<int> Indices;
};

struct ShapeMesh
{
	std::vector<ShapeVertex> Vertices;
	std::vector<ShapeSection> Sections; // one per finish, in the order they were first used

	int Triangles() const
	{
		size_t count = 0;
		for (const ShapeSection& section : Sections)
		{
			count += section.Indices.size() / 3;
		}
		return static_cast<int>(count);
	}
};

/** Where a mesh goes: its origin and axes. */
struct ShapeFrame
{
	Vec3 Origin;
	Vec3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};

	Vec3 Turn(const Vec3& v) const { return X * v.x + Y * v.y + Z * v.z; }
	Vec3 Point(const Vec3& p) const { return Origin + Turn(p); }
	ShapeFrame Inside(const ShapeFrame& child) const
	{
		return {Point(child.Origin), Turn(child.X), Turn(child.Y), Turn(child.Z)};
	}
};

// ---------------------------------------------------------------- closed solids
// In a namespace of their own: with names as short as these they would hide or be hidden all over the game.

namespace Shapes
{
/** A closed surface. Neighbouring faces share their points, so it has no gaps. */
struct Solid
{
	std::vector<Vec3> Points;
	std::vector<std::array<int, 3>> Faces;

	double Volume() const
	{
		double sum = 0.0;
		for (const auto& f : Faces)
		{
			sum += Dot(Points[static_cast<size_t>(f[0])], Cross(Points[static_cast<size_t>(f[1])], Points[static_cast<size_t>(f[2])]));
		}
		return sum / 6.0;
	}

	/** Along each axis, from the first point to the last. */
	Vec3 Size() const
	{
		Vec3 low = Points.empty() ? Vec3{} : Points.front(), high = low;
		for (const Vec3& p : Points)
		{
			low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
			high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
		}
		return high - low;
	}

	/** Every primitive ends with this, so none of them has to think about winding. */
	Solid& FaceOutwards()
	{
		if (Volume() < 0.0)
		{
			for (auto& f : Faces)
			{
				std::swap(f[1], f[2]);
			}
		}
		return *this;
	}

	/** Moves every point. A mirroring change is fine, the faces are put right again. */
	template <typename Change>
	Solid& Warp(const Change& change)
	{
		for (Vec3& p : Points)
		{
			p = change(p);
		}
		return FaceOutwards();
	}
	Solid& Move(const Vec3& by)
	{
		return Warp([&](const Vec3& p) { return p + by; });
	}
	/** Around the y axis through a point: positive lifts the front, as a pitch does. */
	Solid& Pitch(double degrees, const Vec3& around = {})
	{
		return Warp([&](const Vec3& p) { return around + RotateAround(p - around, {0, -1, 0}, degrees * DegToRad); });
	}
	Solid& Mirror()
	{
		return Warp([](const Vec3& p) { return Vec3{p.x, -p.y, p.z}; });
	}
	Solid& Into(const ShapeFrame& frame)
	{
		return Warp([&](const Vec3& p) { return frame.Point(p); });
	}
};

/** A corner of an outline: x and z of a side view, or y and z of a section. */
struct Corner
{
	double u = 0.0, v = 0.0;
};
using Outline = std::vector<Corner>;

namespace Detail
{
inline double Area2(const Corner& a, const Corner& b, const Corner& c)
{
	return (b.u - a.u) * (c.v - a.v) - (b.v - a.v) * (c.u - a.u);
}

inline double SignedArea(const Outline& outline)
{
	double sum = 0.0;
	for (size_t i = 0; i < outline.size(); ++i)
	{
		const Corner& a = outline[i];
		const Corner& b = outline[(i + 1) % outline.size()];
		sum += a.u * b.v - a.v * b.u;
	}
	return sum / 2.0;
}

/** Triangles of a polygon that may have dents, best shaped ear first, so no slivers are left where they can be avoided. */
inline std::vector<std::array<int, 3>> Triangulate(const Outline& outline)
{
	std::vector<int> left;
	for (size_t i = 0; i < outline.size(); ++i)
	{
		left.push_back(static_cast<int>(i));
	}
	const double sign = SignedArea(outline) < 0.0 ? -1.0 : 1.0;
	const auto at = [&](int i) -> const Corner& { return outline[static_cast<size_t>(i)]; };
	std::vector<std::array<int, 3>> out;
	while (left.size() > 3)
	{
		size_t best = 0;
		double bestShape = -1e30;
		for (size_t i = 0; i < left.size(); ++i)
		{
			const int ia = left[(i + left.size() - 1) % left.size()], ib = left[i], ic = left[(i + 1) % left.size()];
			const Corner &a = at(ia), &b = at(ib), &c = at(ic);
			const double area = sign * Area2(a, b, c);
			const auto square = [](const Corner& p, const Corner& q) { return (p.u - q.u) * (p.u - q.u) + (p.v - q.v) * (p.v - q.v); };
			double shape = area / std::max({square(a, b), square(b, c), square(c, a), 1e-12});
			if (area > 0.0)
			{
				for (const int other : left)
				{
					const Corner& p = at(other);
					if (other != ia && other != ib && other != ic && sign * Area2(a, b, p) >= 0.0 && sign * Area2(b, c, p) >= 0.0 && sign * Area2(c, a, p) >= 0.0)
					{
						shape = -1e20; // something is inside this ear
						break;
					}
				}
			}
			if (shape > bestShape)
			{
				bestShape = shape;
				best = i;
			}
		}
		out.push_back({left[(best + left.size() - 1) % left.size()], left[best], left[(best + 1) % left.size()]});
		left.erase(left.begin() + static_cast<std::ptrdiff_t>(best));
	}
	out.push_back({left[0], left[1], left[2]});
	return out;
}

/** The outline moved inwards by a distance, corner by corner. */
inline Outline Inset(const Outline& outline, double distance)
{
	const double sign = SignedArea(outline) < 0.0 ? -1.0 : 1.0;
	const size_t n = outline.size();
	Outline out;
	for (size_t i = 0; i < n; ++i)
	{
		const Corner &a = outline[(i + n - 1) % n], &b = outline[i], &c = outline[(i + 1) % n];
		const double l1 = std::hypot(b.u - a.u, b.v - a.v), l2 = std::hypot(c.u - b.u, c.v - b.v);
		const double n1u = -(b.v - a.v) / l1 * sign, n1v = (b.u - a.u) / l1 * sign;
		const double n2u = -(c.v - b.v) / l2 * sign, n2v = (c.u - b.u) / l2 * sign;
		const double scale = distance / std::max(1.0 + n1u * n2u + n1v * n2v, .4); // a very sharp corner is cut short
		out.push_back({b.u + (n1u + n2u) * scale, b.v + (n1v + n2v) * scale});
	}
	return out;
}

/** An outline for the ends of a loft: seen along the direction the ring faces most. */
inline Outline Flatten(const std::vector<Vec3>& ring)
{
	Vec3 normal;
	for (size_t i = 0; i < ring.size(); ++i)
	{
		normal += Cross(ring[i] - ring[0], ring[(i + 1) % ring.size()] - ring[0]);
	}
	const double x = std::fabs(normal.x), y = std::fabs(normal.y), z = std::fabs(normal.z);
	Outline out;
	for (const Vec3& p : ring)
	{
		out.push_back(x >= y && x >= z ? Corner{p.y, p.z} : y >= z ? Corner{p.x, p.z} : Corner{p.x, p.y});
	}
	return out;
}
}

using ShapeRing = std::vector<Vec3>;

/**
 * Skin over a row of rings with the same number of points. A ring may be a single point: the solid ends in a tip.
 * The ends are closed, or joined to each other when the row runs in a circle.
 */
inline Solid Loft(const std::vector<ShapeRing>& rings, bool circle = false)
{
	Solid out;
	std::vector<int> first;
	size_t around = 1;
	for (const ShapeRing& ring : rings)
	{
		first.push_back(static_cast<int>(out.Points.size()));
		out.Points.insert(out.Points.end(), ring.begin(), ring.end());
		around = std::max(around, ring.size());
	}
	const int n = static_cast<int>(around);
	const size_t bands = circle ? rings.size() : rings.size() - 1;
	for (size_t i = 0; i < bands; ++i)
	{
		const size_t j = (i + 1) % rings.size();
		const int a = first[i], b = first[j];
		for (int k = 0; k < n; ++k)
		{
			const int next = (k + 1) % n;
			if (rings[i].size() == 1)
			{
				out.Faces.push_back({a, b + k, b + next});
			}
			else if (rings[j].size() == 1)
			{
				out.Faces.push_back({a + k, b, a + next});
			}
			else
			{
				// The shorter diagonal follows a twist or a bend better.
				const auto p = [&](int index) { return out.Points[static_cast<size_t>(index)]; };
				if (Length(p(a + k) - p(b + next)) <= Length(p(a + next) - p(b + k)))
				{
					out.Faces.push_back({a + k, b + k, b + next});
					out.Faces.push_back({a + k, b + next, a + next});
				}
				else
				{
					out.Faces.push_back({a + k, b + k, a + next});
					out.Faces.push_back({a + next, b + k, b + next});
				}
			}
		}
	}
	if (!circle)
	{
		for (const size_t end : {size_t{0}, rings.size() - 1})
		{
			if (rings[end].size() < 3)
			{
				continue;
			}
			const Outline flat = Detail::Flatten(rings[end]);
			// The bands run backwards along the first ring and forwards along the last, a lid has to run against them.
			for (const auto& t : Detail::Triangulate(flat))
			{
				const int f = first[end];
				out.Faces.push_back({f + t[0], f + t[end == 0 ? 1 : 2], f + t[end == 0 ? 2 : 1]});
			}
		}
	}
	return out.FaceOutwards();
}

// ---------------------------------------------------------------- primitives

/** A box between two corners with every edge cut off, which catches the light the way a machined edge does. */
inline Solid BevelBox(const Vec3& low, const Vec3& high, double bevel)
{
	const Vec3 middle = (low + high) * .5, half = (high - low) * .5;
	bevel = std::min(bevel, .49 * 2.0 * std::min({half.x, half.y, half.z}));
	Solid out;
	// Three points at each corner, one on every face that meets there.
	for (int corner = 0; corner < 8; ++corner)
	{
		const Vec3 s{corner & 1 ? 1.0 : -1.0, corner & 2 ? 1.0 : -1.0, corner & 4 ? 1.0 : -1.0};
		for (int face = 0; face < 3; ++face)
		{
			out.Points.push_back({middle.x + s.x * (half.x - (face == 0 ? 0.0 : bevel)), middle.y + s.y * (half.y - (face == 1 ? 0.0 : bevel)),
				middle.z + s.z * (half.z - (face == 2 ? 0.0 : bevel))});
		}
	}
	const auto add = [&](int a, int b, int c)
	{
		const auto p = [&](int i) { return out.Points[static_cast<size_t>(i)]; };
		const bool outside = Dot(Cross(p(b) - p(a), p(c) - p(a)), p(a) + p(b) + p(c) - middle * 3.0) > 0.0;
		out.Faces.push_back(outside ? std::array<int, 3>{a, b, c} : std::array<int, 3>{a, c, b});
	};
	for (int axis = 0; axis < 3; ++axis)
	{
		const int bit = 1 << axis, u = 1 << (axis + 1) % 3, v = 1 << (axis + 2) % 3;
		for (int side = 0; side < 2; ++side)
		{
			const int base = side * bit;
			add(base * 3 + axis, (base | u) * 3 + axis, (base | u | v) * 3 + axis);
			add(base * 3 + axis, (base | u | v) * 3 + axis, (base | v) * 3 + axis);
		}
		// The four edges that run along this axis.
		for (int edge = 0; edge < 4; ++edge)
		{
			const int from = (edge & 1 ? u : 0) | (edge & 2 ? v : 0), to = from | bit;
			const int fu = (axis + 1) % 3, fv = (axis + 2) % 3;
			add(from * 3 + fu, to * 3 + fu, to * 3 + fv);
			add(from * 3 + fu, to * 3 + fv, from * 3 + fv);
		}
	}
	for (int corner = 0; corner < 8; ++corner)
	{
		add(corner * 3, corner * 3 + 1, corner * 3 + 2);
	}
	return out;
}

/** A plain box, for what is too small or too flat for its edges to show. */
inline Solid SharpBox(const Vec3& low, const Vec3& high)
{
	return Loft({{{low.x, low.y, low.z}, {high.x, low.y, low.z}, {high.x, high.y, low.z}, {low.x, high.y, low.z}},
		{{low.x, low.y, high.z}, {high.x, low.y, high.z}, {high.x, high.y, high.z}, {low.x, high.y, high.z}}});
}

/** A side view given thickness: the outline is x and z, the solid reaches from y0 to y1. */
inline Solid Plate(const Outline& side, double y0, double y1, double bevel)
{
	const Outline inner = bevel > 0.0 ? Detail::Inset(side, bevel) : side;
	const auto ring = [](const Outline& outline, double y)
	{
		ShapeRing out;
		for (const Corner& c : outline)
		{
			out.push_back({c.u, y, c.v});
		}
		return out;
	};
	return bevel > 0.0 ? Loft({ring(inner, y0), ring(side, y0 + bevel), ring(side, y1 - bevel), ring(inner, y1)}) : Loft({ring(side, y0), ring(side, y1)});
}

/** A section drawn along the gun: the outline is y and z, the solid reaches from x0 to x1. */
inline Solid Bar(const Outline& section, double x0, double x1, double bevel)
{
	Solid out = Plate(section, x0, x1, bevel);
	return out.Warp([](const Vec3& p) { return Vec3{p.y, p.x, p.z}; });
}

/** A section that is the same on both sides, from its right half listed from the bottom to the top. */
inline Outline Symmetric(const Outline& right)
{
	Outline out = right;
	for (size_t i = right.size(); i-- > 0;)
	{
		if (right[i].u > 1e-9)
		{
			out.push_back({-right[i].u, right[i].v});
		}
	}
	return out;
}

/**
 * Turned on a lathe around the x axis: the outline is x and radius. Radius 0 at an end closes it in a point, otherwise
 * it is closed flat. With a circle the outline is a closed loop: a ring, or a tube with a hole.
 */
inline Solid Lathe(const Outline& outline, int around, bool circle = false, double scaleY = 1.0, double scaleZ = 1.0)
{
	std::vector<ShapeRing> rings;
	for (const Corner& c : outline)
	{
		ShapeRing ring;
		const int n = c.v < 1e-6 ? 1 : around;
		for (int i = 0; i < n; ++i)
		{
			// Half a step off, so the ring is flat on top and its sides are straight up.
			const double a = 2.0 * Pi * (i + .5) / n;
			ring.push_back({c.u, c.v * std::sin(a) * scaleY, c.v * std::cos(a) * scaleZ});
		}
		rings.push_back(ring);
	}
	return Loft(rings, circle);
}

/** A round bar along x with its ends chamfered. */
inline Solid Rod(double x0, double x1, double radius, double bevel, int around)
{
	return Lathe({{x0, radius - bevel}, {x0 + bevel, radius}, {x1 - bevel, radius}, {x1, radius - bevel}}, around);
}

/** The end of a barrel: a rod with a hole that is as deep as anyone can see. */
inline Solid Tube(double x0, double x1, double radius, double bore, double depth, double bevel, int around)
{
	return Lathe({{x0, radius}, {x1 - bevel, radius}, {x1, radius - bevel}, {x1, bore}, {x1 - depth, bore}, {x1 - depth, 0}}, around);
}

/** One slice of a limb, a grip or a stock. Power 2 is an ellipse, more is squarer. */
struct Slice
{
	Vec3 At;
	double Side = 1.0; // half the size across the hint
	double Front = 1.0; // half the size along the hint
	double Power = 2.0;
	Vec3 Facing{0, 0, 0}; // normal of the slice, zero to follow the row
	double FrontOnly = 1.0; // stretches the half towards the hint, for a shin, a calf or a chest
};

/** Skin over a row of slices. Front points along the hint. Rounded ends swell out by the given share of the radius. */
inline Solid Limb(const std::vector<Slice>& slices, const Vec3& hint, int around, double roundStart = 0.0, double roundEnd = 0.0)
{
	std::vector<ShapeRing> rings;
	const size_t n = slices.size();
	const auto ringOf = [&](const Slice& s, const Vec3& facing, const Vec3& centre, double scale)
	{
		const Vec3 front = Normalized(hint - facing * Dot(hint, facing), {1, 0, 0});
		const Vec3 side = Cross(front, facing);
		ShapeRing ring;
		for (int i = 0; i < around; ++i)
		{
			const double a = 2.0 * Pi * (i + .5) / around, c = std::cos(a), d = std::sin(a);
			const double u = std::copysign(std::pow(std::fabs(d), 2.0 / s.Power), d) * s.Side * scale;
			const double v = std::copysign(std::pow(std::fabs(c), 2.0 / s.Power), c) * s.Front * scale * (c > 0.0 ? s.FrontOnly : 1.0);
			ring.push_back(centre + side * u + front * v);
		}
		return ring;
	};
	for (size_t i = 0; i < n; ++i)
	{
		const Slice& s = slices[i];
		Vec3 facing = s.Facing;
		if (Length(facing) < 1e-9)
		{
			facing = slices[std::min(i + 1, n - 1)].At - slices[i > 0 ? i - 1 : 0].At;
		}
		facing = Normalized(facing);
		const double reach = std::min(s.Side, s.Front);
		// Thin things like fingers do with one ring less at a rounded end.
		const std::vector<double> steps = around > 10 ? std::vector<double>{.45, .85} : std::vector<double>{.72};
		if (i == 0 && roundStart > 0.0)
		{
			rings.push_back({s.At - facing * (reach * roundStart)});
			for (const double step : steps)
			{
				rings.push_back(ringOf(s, facing, s.At - facing * (reach * roundStart * std::sqrt(1.0 - step * step)), step));
			}
		}
		rings.push_back(ringOf(s, facing, s.At, 1.0));
		if (i == n - 1 && roundEnd > 0.0)
		{
			for (size_t k = steps.size(); k-- > 0;)
			{
				rings.push_back(ringOf(s, facing, s.At + facing * (reach * roundEnd * std::sqrt(1.0 - steps[k] * steps[k])), steps[k]));
			}
			rings.push_back({s.At + facing * (reach * roundEnd)});
		}
	}
	return Loft(rings);
}

/** A round wire or finger through a row of points. */
inline Solid Wire(const std::vector<Vec3>& path, const std::vector<double>& radii, const Vec3& hint, int around, double roundStart = 0.0, double roundEnd = 0.0)
{
	std::vector<Slice> slices;
	for (size_t i = 0; i < path.size(); ++i)
	{
		const double r = radii[std::min(i, radii.size() - 1)];
		slices.push_back({path[i], r, r});
	}
	return Limb(slices, hint, around, roundStart, roundEnd);
}

/** A flat strip bent along a path in the side view: trigger guards, triggers, the edges of a magazine. */
inline Solid Strip(const Outline& path, double thickness, double y0, double y1)
{
	std::vector<ShapeRing> rings;
	const size_t n = path.size();
	const double w = std::min(thickness * .25, (y1 - y0) * .25);
	for (size_t i = 0; i < n; ++i)
	{
		const Corner &a = path[i > 0 ? i - 1 : 0], &b = path[i], &c = path[std::min(i + 1, n - 1)];
		const auto unit = [](const Corner& p, const Corner& q)
		{
			const double l = std::hypot(q.u - p.u, q.v - p.v);
			return l > 1e-9 ? Corner{(q.u - p.u) / l, (q.v - p.v) / l} : Corner{0, 0};
		};
		const Corner d1 = unit(a, b), d2 = unit(b, c);
		const double len = std::hypot(d1.u + d2.u, d1.v + d2.v);
		const double tu = (d1.u + d2.u) / len, tv = (d1.v + d2.v) / len;
		const double miter = i > 0 && i + 1 < n ? 1.0 / std::max(len / 2.0, .6) : 1.0; // keeps the strip as thick around a bend
		const double nu = -tv * thickness / 2.0 * miter, nv = tu * thickness / 2.0 * miter;
		const double in = 1.0 - 2.0 * w / thickness;
		rings.push_back({{b.u - nu, y0 + w, b.v - nv}, {b.u - nu, y1 - w, b.v - nv}, {b.u - nu * in, y1, b.v - nv * in}, {b.u + nu * in, y1, b.v + nv * in},
			{b.u + nu, y1 - w, b.v + nv}, {b.u + nu, y0 + w, b.v + nv}, {b.u + nu * in, y0, b.v + nv * in}, {b.u - nu * in, y0, b.v - nv * in}});
	}
	return Loft(rings);
}

/** An egg. */
inline Solid Ball(const Vec3& centre, const Vec3& radii, int around, int rows)
{
	std::vector<ShapeRing> rings;
	for (int row = 0; row <= rows; ++row)
	{
		const double polar = Pi * row / rows;
		ShapeRing ring;
		const int n = row == 0 || row == rows ? 1 : around;
		for (int i = 0; i < n; ++i)
		{
			const double a = 2.0 * Pi * (i + .5) / around, s = n == 1 ? 0.0 : std::sin(polar);
			ring.push_back({centre.x + radii.x * s * std::cos(a), centre.y + radii.y * s * std::sin(a), centre.z + radii.z * std::cos(polar)});
		}
		rings.push_back(ring);
	}
	return Loft(rings);
}

// ---------------------------------------------------------------- from solids to a mesh

class ShapeBuilder
{
public:
	/**
	 * Adds a solid in one finish. Faces that meet at less than the crease angle shade as one round surface. Large faces
	 * weigh more, so a flat side stays flat and only the narrow bevel next to it looks round.
	 */
	ShapeBuilder& Add(const Solid& solid, int slot, double creaseDeg = 56.0)
	{
		const size_t faces = solid.Faces.size();
		std::vector<Vec3> normals(faces);
		std::vector<std::vector<int>> around(solid.Points.size());
		for (size_t f = 0; f < faces; ++f)
		{
			const auto& t = solid.Faces[f];
			const Vec3 &a = Point(solid, t[0]), &b = Point(solid, t[1]), &c = Point(solid, t[2]);
			normals[f] = Cross(b - a, c - a);
			for (const int corner : t)
			{
				around[static_cast<size_t>(corner)].push_back(static_cast<int>(f));
			}
		}
		WeighFlats(solid, normals, around);
		const Vec3 part = solid.Size();
		ShapeSection& section = SectionOf(slot);
		const double limit = std::cos(creaseDeg * DegToRad);
		std::vector<std::vector<int>> made(solid.Points.size());
		for (size_t f = 0; f < faces; ++f)
		{
			const Vec3 own = Normalized(normals[f]);
			for (const int corner : solid.Faces[f])
			{
				const size_t p = static_cast<size_t>(corner);
				Vec3 sum;
				for (const int other : around[p])
				{
					const Vec3& weighted = normals[static_cast<size_t>(other)];
					if (Dot(Normalized(weighted), own) >= limit)
					{
						sum += weighted;
					}
				}
				const Vec3 normal = Normalized(sum, own);
				int index = -1;
				for (const int candidate : made[p])
				{
					if (Dot(Mesh.Vertices[static_cast<size_t>(candidate)].Normal, normal) > .9999)
					{
						index = candidate;
						break;
					}
				}
				if (index < 0)
				{
					index = static_cast<int>(Mesh.Vertices.size());
					Mesh.Vertices.push_back({solid.Points[p], normal, 0.0, 0.0, part});
					made[p].push_back(index);
				}
				section.Indices.push_back(index);
			}
		}
		return *this;
	}

	/** The solid and its mirror image on the other side of the gun or the body. */
	ShapeBuilder& AddBoth(Solid solid, int slot, double creaseDeg = 56.0)
	{
		Add(solid, slot, creaseDeg);
		return Add(solid.Mirror(), slot, creaseDeg);
	}

	const ShapeMesh& Result() const { return Mesh; }

private:
	static const Vec3& Point(const Solid& solid, int index) { return solid.Points[static_cast<size_t>(index)]; }

	/** A flat side counts as one face however it was cut into triangles, or its shading would show the cuts. */
	static void WeighFlats(const Solid& solid, std::vector<Vec3>& normals, const std::vector<std::vector<int>>& around)
	{
		const size_t faces = normals.size();
		std::vector<Vec3> units(faces);
		std::vector<bool> seen(faces, false);
		for (size_t f = 0; f < faces; ++f)
		{
			units[f] = Normalized(normals[f]);
		}
		std::vector<size_t> flat;
		for (size_t first = 0; first < faces; ++first)
		{
			if (seen[first])
			{
				continue;
			}
			flat.assign(1, first);
			seen[first] = true;
			double area = 0.0;
			for (size_t i = 0; i < flat.size(); ++i)
			{
				area += Length(normals[flat[i]]);
				for (const int corner : solid.Faces[flat[i]])
				{
					for (const int other : around[static_cast<size_t>(corner)])
					{
						const size_t o = static_cast<size_t>(other);
						if (!seen[o] && Dot(units[o], units[first]) > .99999)
						{
							seen[o] = true;
							flat.push_back(o);
						}
					}
				}
			}
			for (const size_t f : flat)
			{
				units[f] = units[f] * (area / static_cast<double>(flat.size()));
			}
		}
		normals = units;
	}

	ShapeSection& SectionOf(int slot)
	{
		for (ShapeSection& section : Mesh.Sections)
		{
			if (section.Slot == slot)
			{
				return section;
			}
		}
		Mesh.Sections.push_back({slot, {}});
		return Mesh.Sections.back();
	}

	ShapeMesh Mesh;
};
}
}
