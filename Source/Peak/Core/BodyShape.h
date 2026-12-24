// What a body looks like: head, clothes, hands and shoes as closed surfaces, drawn close around the zones of Anatomy.h, so
// that what you see is still what can be shot. Every piece moves stiffly, so its mesh is made once and shared by everybody.
// Shapes are given for a man standing upright in the body frame: x forward, y right, z up, centimetres.
#pragma once

#include <functional>
#include <vector>

#include "Anatomy.h"

namespace PeakCore
{
enum class BodyPiece : uint8_t { Head, HoodedHead, Hair, Chest, Hips, Arms, LeftThigh, RightThigh, LeftShin, RightShin, LeftFoot, RightFoot, Count };
enum class BodyFabric : uint8_t { Skin, Hair, Shirt, Trousers, Shoe, Count };

struct ShapeMesh
{
	std::vector<Vec3> Points, Normals;
	std::vector<int> Triangles;      // three each, seen from outside Cross(b - a, c - a) points at you
	std::vector<BodyFabric> Fabrics; // one for each triangle
};

/** Where a piece is in one pose. Its mesh is in this frame; Stretch goes along Z, because a bent leg is a little shorter. */
struct PieceFrame
{
	Vec3 Origin, X, Y, Z;
	double Stretch = 1.0;

	Vec3 Place(const Vec3& local) const { return Origin + X * local.x + Y * local.y + Z * (local.z * Stretch); }
	Vec3 Local(const Vec3& p) const { const Vec3 d = p - Origin; return {Dot(d, X), Dot(d, Y), Dot(d, Z) / Stretch}; }
};

inline PieceFrame FrameOf(BodyPiece piece, const BodyPose& pose)
{
	const int leg = static_cast<int>(piece) - static_cast<int>(BodyPiece::LeftThigh);
	if (leg < 0)
	{
		const auto at = [&](const Vec3& p) { return piece == BodyPiece::Arms ? pose.ArmPoint(p) : pose.TorsoPoint(p); };
		const Vec3 origin = at({});
		return {origin, at({1, 0, 0}) - origin, at({0, 1, 0}) - origin, at({0, 0, 1}) - origin};
	}
	// Z runs up the bone. A leg only bends forwards and backwards, so the body's right fixes the twist around it.
	const int joint = leg / 2;
	const double side = leg % 2 == 0 ? -1.0 : 1.0;
	const Vec3 upper = pose.LegPoint(joint, side), lower = pose.LegPoint(joint + 1, side);
	const Vec3 up = Normalized(upper - lower), right = Normalized(Vec3{0, 1, 0} - up * up.y);
	const BodyPose rest;
	const double length = Length(rest.LegPoint(joint, side) - rest.LegPoint(joint + 1, side));
	return {upper, Cross(right, up), right, up, joint == 2 ? 1.0 : Length(upper - lower) / length};
}

namespace BodyShapes
{
/** Half sizes of a cross-section at one height. The front and the back of a body differ. */
struct Section
{
	double At, Front, Back, Side;
};

struct Tube
{
	Vec3 Origin, Front, Along;       // sections lie at Origin + Along * At
	std::vector<Section> Sections;   // in the direction of Along
	BodyFabric Fabric = BodyFabric::Skin;
	int Around = 20;
	double Step = 2.0;               // between rings
	double Square = 2.0;             // 2 is an ellipse, more has fuller corners
	double Folds = 0.0;              // how deep the creases of loose cloth are
	double Seed = 0.0;
	std::function<double(double, double)> Relief; // of the angle, 0 in front and positive to the right, and of At
};

inline Section Between(const std::vector<Section>& s, double at)
{
	size_t i = 0;
	while (i + 2 < s.size() && at > s[i + 1].At)
	{
		++i;
	}
	const Section &a = s[i], &b = s[i + 1], &before = s[i > 0 ? i - 1 : 0], &after = s[std::min(i + 2, s.size() - 1)];
	const double t = Clamp((at - a.At) / (b.At - a.At), 0.0, 1.0), span = b.At - a.At;
	const auto smooth = [&](double Section::*v)
	{
		const double in = i > 0 ? (b.*v - before.*v) / (b.At - before.At) * span : b.*v - a.*v;
		const double out = i + 2 < s.size() ? (after.*v - a.*v) / (after.At - a.At) * span : b.*v - a.*v;
		const double t2 = t * t, t3 = t2 * t;
		return std::max(a.*v * (2 * t3 - 3 * t2 + 1) + in * (t3 - 2 * t2 + t) + b.*v * (3 * t2 - 2 * t3) + out * (t3 - t2), 0.02);
	};
	return {at, smooth(&Section::Front), smooth(&Section::Back), smooth(&Section::Side)};
}

inline void Add(ShapeMesh& mesh, const Tube& tube)
{
	const Vec3 side = Cross(tube.Along, tube.Front);
	const double low = tube.Sections.front().At, high = tube.Sections.back().At;
	const int rings = std::max(static_cast<int>(std::ceil((high - low) / tube.Step)), 2), around = tube.Around;
	const int first = static_cast<int>(mesh.Points.size());
	for (int ring = 0; ring <= rings; ++ring)
	{
		const double at = low + (high - low) * ring / rings;
		const Section s = Between(tube.Sections, at);
		const double loose = tube.Folds * Clamp(std::min(at - low, high - at) / 4.0, 0.0, 1.0);
		for (int i = 0; i < around; ++i)
		{
			const double a = 2.0 * Pi * i / around, c = std::cos(a), n = std::sin(a);
			const double full = std::pow(std::pow(std::fabs(c), tube.Square) + std::pow(std::fabs(n), tube.Square), -1.0 / tube.Square);
			double out = tube.Relief ? tube.Relief(a > Pi ? a - 2.0 * Pi : a, at) : 0.0;
			out += loose * (.5 * std::sin(3 * a + .33 * at + tube.Seed) + .35 * std::sin(5 * a - .62 * at + 2.1 * tube.Seed) + .4 * std::sin(2 * a + 1.05 * at + .7 * tube.Seed));
			const Vec3 flat = tube.Front * (c * full * (c > 0 ? s.Front : s.Back)) + side * (n * full * s.Side);
			const Vec3 away = tube.Front * c + side * n;
			mesh.Points.push_back(tube.Origin + tube.Along * at + flat + away * out);
		}
	}
	const auto face = [&](int a, int b, int c)
	{
		mesh.Triangles.insert(mesh.Triangles.end(), {a, b, c});
		mesh.Fabrics.push_back(tube.Fabric);
	};
	for (int ring = 0; ring < rings; ++ring)
	{
		for (int i = 0; i < around; ++i)
		{
			const int a = first + ring * around + i, b = first + ring * around + (i + 1) % around;
			face(a, b, b + around);
			face(a, b + around, a + around);
		}
	}
	const int top = first + rings * around;
	for (int i = 1; i + 1 < around; ++i)
	{
		face(first, first + i + 1, first + i);
		face(top, top + i, top + i + 1);
	}
}

/** A rounded limb from a to b. The radii are at a, halfway and at b, and the ends are domes. */
inline void AddLimb(ShapeMesh& mesh, const Vec3& a, const Vec3& b, double ra, double rm, double rb, BodyFabric fabric, int around, double folds = 0.0, double seed = 0.0)
{
	const double length = Length(b - a);
	const Vec3 along = (b - a) * (1.0 / length);
	const Vec3 hint = std::fabs(along.x) > .8 ? Vec3{0, 0, 1} : Vec3{1, 0, 0};
	Tube tube{a, Normalized(hint - along * Dot(hint, along)), along, {}, fabric, around};
	const auto round = [&](double at, double r) { tube.Sections.push_back({at, r, r, r}); };
	round(-ra * .98, ra * .15), round(-ra * .8, ra * .6), round(-ra * .4, ra * .92), round(0, ra);
	round(length * .5, rm);
	round(length, rb), round(length + rb * .4, rb * .92), round(length + rb * .8, rb * .6), round(length + rb * .98, rb * .15);
	tube.Step = std::max(std::min(ra, rb) * .5, .55);
	tube.Folds = folds;
	tube.Seed = seed;
	Add(mesh, tube);
}

inline double Bump(double x, double width) { return std::exp(-x * x / (width * width)); }

/** Nose, brow, eye sockets, mouth and jaw on the round of the head. Bare says whether there is a face to see. */
inline double Face(double angle, double z)
{
	const double a = std::fabs(angle);
	double out = 0.0;
	out += 2.3 * Bump(a, .17) * (z > 160.6 ? Bump(z - 160.6, 3.2) : Bump(z - 160.6, 1.1)); // nose, steep below
	out += .6 * Bump(a - .2, .1) * Bump(z - 160.2, .9);                                     // nostrils
	out -= 1.1 * Bump(a - .44, .2) * Bump(z - 164.8, 1.5);                                  // eyes
	out += .55 * Bump(a - .44, .13) * Bump(z - 164.7, .75);                                 // lids
	out += .45 * Bump(a, .75) * Bump(z - 167.3, 1.1);                                       // brow
	out += .5 * Bump(a - .85, .25) * Bump(z - 162.3, 1.7);                                  // cheekbones
	out += .5 * Bump(a, .3) * (Bump(z - 158.4, .55) + Bump(z - 157.1, .55)) - .3 * Bump(a, .34) * Bump(z - 157.75, .3); // lips
	return out + .4 * Bump(a, .3) * Bump(z - 154.9, 1.0);                                   // chin
}

inline std::vector<Section> HeadSections(double extra = 0.0)
{
	std::vector<Section> s{{143, 5.2, 6.4, 6.6}, {147, 5.3, 6.2, 5.8}, {151, 5.4, 6.4, 5.6}, {152.8, 6.4, 6.9, 5.6}, {154.4, 8.3, 7.6, 5.7}, {157, 8.7, 8.4, 6.5},
		{161, 8.7, 9.2, 7.2}, {165, 8.9, 9.7, 7.6}, {169, 8.9, 9.8, 7.8}, {172.5, 8.0, 9.1, 7.4}, {175.4, 6.0, 7.2, 6.0}, {177.4, 3.4, 4.2, 3.6}, {178.4, .3, .3, .3}};
	for (Section& each : s)
	{
		each.Front += extra, each.Back += extra, each.Side += extra;
	}
	return s;
}

inline ShapeMesh Head(bool hooded)
{
	ShapeMesh mesh;
	Tube head{{.3, 0, 0}, {1, 0, 0}, {0, 0, 1}, HeadSections(), BodyFabric::Skin, hooded ? 24 : 38};
	head.Step = hooded ? 1.8 : .9;
	if (!hooded)
	{
		head.Relief = Face;
		for (const double side : {-1.0, 1.0})
		{
			Tube ear{{-.8, 7.5 * side, 162.4}, {1, 0, 0}, {0, 0, 1}, {{-3, .3, .3, .2}, {-2.2, 1, .9, .7}, {0, 1.3, 1.6, .9}, {2, 1.6, 2, 1.2}, {3, .4, .5, .3}}, BodyFabric::Skin, 10};
			ear.Step = .8;
			Add(mesh, ear);
		}
	}
	Add(mesh, head);
	return mesh;
}

/** A cap of short hair. Where there is none the surface hides just under the skin. */
inline ShapeMesh Hair()
{
	ShapeMesh mesh;
	std::vector<Section> sections = HeadSections(.2);
	sections.erase(sections.begin(), sections.begin() + 3);
	Tube hair{{.3, 0, 0}, {1, 0, 0}, {0, 0, 1}, sections, BodyFabric::Hair, 30};
	hair.Step = 1.2;
	hair.Relief = [](double angle, double z)
	{
		const double a = std::fabs(angle);
		const double line = a < 1.0 ? 171.0 - .6 * a : a < 1.55 ? Lerp(170.4, 163.5, Ramp(a, 1.0, 1.3)) : Lerp(166.5, 154.5, Ramp(a, 1.6, 2.1));
		const double strands = .22 * std::sin(17 * angle + 1.3 * std::sin(.8 * z)) + .16 * std::sin(9 * angle - .9 * z);
		const double brow = .75 * Bump(a - .46, .2) * Bump(z - 167.4 + .8 * (a - .46), .45); // eyebrows, through the skin
		return Lerp(-1.2, .9 + strands, Ramp(z, line - .5, line + .7)) + brow * 2.2;
	};
	Add(mesh, hair);
	return mesh;
}

inline ShapeMesh Chest()
{
	ShapeMesh mesh;
	Tube shirt{{0, 0, 0}, {1, 0, 0}, {0, 0, 1}, {{93.5, 10.8, 10.8, 17.4}, {94.2, 12.2, 12.2, 19}, {98, 12.2, 12.3, 19}, {105, 11.5, 11.6, 17.9}, {112, 11.4, 11.4, 17.3}, {120, 11.8, 11.7, 18.5},
		{127, 12, 12, 19.7}, {134, 11.3, 12.1, 20.3}, {139, 9.9, 11.7, 19.9}, {143, 8.3, 10.4, 16.8}, {146.2, 7.1, 8.8, 11.6}, {148.4, 6.4, 7.6, 7.9}, {150.2, 6.1, 7.2, 6.9}, {151, 5, 6, 5.8}}, BodyFabric::Shirt, 28};
	shirt.Step = 1.9;
	shirt.Square = 2.25;
	shirt.Folds = .55;
	Add(mesh, shirt);
	return mesh;
}

inline ShapeMesh Hips()
{
	ShapeMesh mesh;
	Tube hips{{0, 0, 0}, {1, 0, 0}, {0, 0, 1}, {{84.6, .5, .5, 2}, {86, 5.5, 6, 11}, {89, 9.8, 10.8, 16.6}, {94, 11.7, 12.3, 18.6}, {98, 11.7, 11.8, 18.5}, {102, 11, 11, 17.2}, {103, 9, 9, 15}}, BodyFabric::Trousers, 32};
	hips.Step = 1.5;
	hips.Square = 2.2;
	hips.Folds = .3;
	Add(mesh, hips);
	return mesh;
}

/** A hand closed around something, reaching from the wrist along the forearm. */
inline void AddHand(ShapeMesh& mesh, const Vec3& elbow, const Vec3& hand, double side)
{
	const Vec3 along = Normalized(hand - elbow);
	const Vec3 up = Normalized(Vec3{0, 0, 1} - along * along.z);
	const Vec3 in = Cross(along, up) * side; // where the palm faces
	const Vec3 wrist = hand - along * 5.0;
	Tube palm{wrist, up, along, {{-2, 2.3, 2.3, 2}, {1, 2.7, 2.7, 1.9}, {5, 4, 3.9, 1.7}, {8, 4.1, 4, 1.6}, {9.2, 3, 3, .9}}, BodyFabric::Skin, 14};
	palm.Step = 1.4;
	Add(mesh, palm);
	for (int finger = 0; finger < 4; ++finger)
	{
		const double row = 2.9 - 1.95 * finger, reach = finger == 1 ? .7 : finger == 3 ? -.8 : 0.0;
		const Vec3 knuckle = wrist + along * 7.6 + up * row - in * .3;
		const Vec3 middle = wrist + along * (10.0 + reach) + up * (row * .95) + in * 1.7;
		const Vec3 tip = wrist + along * (8.2 + reach) + up * (row * .92) + in * 3.9;
		AddLimb(mesh, knuckle, middle, 1.0, .95, .9, BodyFabric::Skin, 8);
		AddLimb(mesh, middle, tip, .9, .85, .75, BodyFabric::Skin, 8);
	}
	const Vec3 root = wrist + along * 3.0 + up * 3.0 + in * .8, joint = wrist + along * 6.4 + up * 4.1 + in * 2.6;
	AddLimb(mesh, root, joint, 1.3, 1.15, 1.0, BodyFabric::Skin, 8);
	AddLimb(mesh, joint, joint + along * 2.4 - up * .8 + in * .7, 1.0, .95, .8, BodyFabric::Skin, 8);
}

inline ShapeMesh Arms()
{
	ShapeMesh mesh;
	const std::vector<BodyCapsule<Zone>> zones = BodyZones(BodyPose());
	for (size_t i = 0; i + 1 < zones.size(); ++i)
	{
		const bool upperArm = (zones[i].Id == Zone::LeftArm || zones[i].Id == Zone::RightArm) && zones[i + 1].Id == zones[i].Id;
		if (!upperArm)
		{
			continue;
		}
		const double side = zones[i].Id == Zone::LeftArm ? -1.0 : 1.0;
		const Vec3 shoulder = zones[i].A, elbow = zones[i].B, hand = zones[i + 1].B;
		const Vec3 cuff = hand - Normalized(hand - elbow) * 6.5;
		AddLimb(mesh, shoulder, elbow, 6.1, 5.7, 4.8, BodyFabric::Shirt, 18, .4, side);
		AddLimb(mesh, elbow, cuff, 4.8, 4.5, 3.3, BodyFabric::Shirt, 16, .35, 2 + side);
		AddHand(mesh, elbow, hand, side);
	}
	return mesh;
}

/** The pieces of a leg are made in their own frame: Z runs up the bone from the joint at the top. */
inline ShapeMesh Thigh(double side)
{
	ShapeMesh mesh;
	Tube leg{{}, {1, 0, 0}, {0, 0, 1}, {{-47.6, .8, .8, .8}, {-46, 4, 3.8, 4}, {-42, 6.2, 5.8, 6}, {-36, 6.6, 6.1, 6.3}, {-24, 7.4, 7.2, 7.1}, {-10, 8.4, 8.4, 8.2}, {0, 8.5, 9.4, 8.4}, {4, 7, 8, 7}, {7, 2, 2, 2}}, BodyFabric::Trousers, 18};
	leg.Folds = .5;
	leg.Seed = 3 + side;
	Add(mesh, leg);
	return mesh;
}

inline ShapeMesh Shin(double side)
{
	ShapeMesh mesh;
	Tube leg{{}, {1, 0, 0}, {0, 0, 1}, {{-42.6, 4.2, 4.4, 4.2}, {-41.8, 5.4, 5.8, 5.2}, {-38, 5.2, 5.6, 5}, {-28, 5, 5.8, 5}, {-13, 5.4, 6.8, 5.8}, {-4, 5.8, 6, 5.8}, {0, 6, 5.6, 5.8}, {3.6, 4.2, 4, 4.2}, {5.6, .8, .8, .8}}, BodyFabric::Trousers, 18};
	leg.Folds = .5;
	leg.Seed = 5 + side;
	Add(mesh, leg);
	return mesh;
}

/** A shoe with a flat sole, given for the standing foot and then carried into the frame of the bone. */
inline ShapeMesh Foot(BodyPiece piece, double side)
{
	ShapeMesh mesh;
	const Vec3 ankle = BodyPose().LegPoint(2, side);
	// Along the shoe: Front is up. The sole is the flat back of the section.
	Tube shoe{{ankle.x, ankle.y + .3 * side, 3.4}, {0, 0, 1}, {1, 0, 0}, {{-6, 1.5, 2.4, 1.5}, {-5.2, 4, 3.2, 3.2}, {-2, 5.8, 3.3, 4}, {2, 5.6, 3.3, 4.1}, {7, 3.8, 3.3, 4.5}, {12, 2.6, 3.3, 4.8}, {16, 1.7, 3.2, 4.2}, {18.2, .8, 2.6, 2.4}, {18.9, .2, 1.6, .8}}, BodyFabric::Shoe, 20};
	shoe.Step = 1.4;
	shoe.Square = 3.0;
	Add(mesh, shoe);
	const Vec3 top{ankle.x, ankle.y, ankle.z + 7};
	AddLimb(mesh, {ankle.x, ankle.y, ankle.z - 2}, top, 4.3, 4.2, 3.9, BodyFabric::Shoe, 14);
	const PieceFrame rest = FrameOf(piece, BodyPose());
	for (Vec3& p : mesh.Points)
	{
		p = rest.Local(p);
	}
	return mesh;
}

inline void SmoothNormals(ShapeMesh& mesh)
{
	mesh.Normals.assign(mesh.Points.size(), Vec3{});
	for (size_t i = 0; i + 2 < mesh.Triangles.size(); i += 3)
	{
		const auto at = [&](size_t k) { return static_cast<size_t>(mesh.Triangles[i + k]); };
		const Vec3 n = Cross(mesh.Points[at(1)] - mesh.Points[at(0)], mesh.Points[at(2)] - mesh.Points[at(0)]);
		for (size_t k = 0; k < 3; ++k)
		{
			mesh.Normals[at(k)] += n;
		}
	}
	for (Vec3& n : mesh.Normals)
	{
		n = Length(n) > 1e-9 ? Normalized(n) : Vec3{0, 0, 1};
	}
}
}

/** The surface of one piece, in the frame that FrameOf gives. */
inline ShapeMesh ShapeOf(BodyPiece piece)
{
	const int leg = static_cast<int>(piece) - static_cast<int>(BodyPiece::LeftThigh);
	const double side = leg % 2 == 0 ? -1.0 : 1.0;
	ShapeMesh mesh = piece == BodyPiece::Head ? BodyShapes::Head(false) : piece == BodyPiece::HoodedHead ? BodyShapes::Head(true)
		: piece == BodyPiece::Hair ? BodyShapes::Hair() : piece == BodyPiece::Chest ? BodyShapes::Chest()
		: piece == BodyPiece::Hips ? BodyShapes::Hips() : piece == BodyPiece::Arms ? BodyShapes::Arms()
		: leg < 2 ? BodyShapes::Thigh(side) : leg < 4 ? BodyShapes::Shin(side) : BodyShapes::Foot(piece, side);
	BodyShapes::SmoothNormals(mesh);
	return mesh;
}
}
