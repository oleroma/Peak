// Draws the game's people and guns fast enough for clips, without Unreal and without a graphics card:
//   g++ -std=c++20 -O3 -march=native -fno-math-errno -I Source/Peak/Core -I Tools/preview Tools/preview/people_view.cpp -o people_view -pthread
//
//   Preview::Stage stage(1280, 720);
//   const int guard = stage.Person("Crew"), rifle = stage.Gun(WeaponId::M4A1);
//   Preview::Film film("/tmp/clip.mp4", 1280, 720, 60);
//   for (...)
//   {
//       stage.Begin();
//       stage.Look({{0, 420, 130}, {0, 0, 95}, 40});
//       stage.DrawPerson(guard, body, PosePerson(PlaceBody(pose, hold), hold));
//       stage.DrawGun(rifle, body.Inside(hold.Gun), motion.Pose());
//       stage.Write(16, 16, "preview, not the game");
//       film.Add(stage.End());
//   }
//
// The world has the game's axes: centimetres, x forward, y right, z up, the floor at z 0. A camera at y > 0 that looks back sees
// somebody who walks along x go from left to right. How it works: each frame's corners are moved by their bones, the triangles are
// sorted into tiles of the picture, each tile finds which triangle is nearest at four points of every pixel, and only what is
// seen gets its textures and light. One lamp with a soft shadow, light from sky and ground, and a darkening where things meet.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Film.h"
#include "Letters.h"
#include "Models.h"
#include "PersonRig.h"
#include "WeaponMotion.h"
#include "Workers.h"

namespace Preview
{
/** World, centimetres. FovDeg is the horizontal angle. A positive roll tilts the head to the right. */
struct Camera
{
	Vec3 Eye, At;
	double FovDeg = 40.0, RollDeg = 0.0;
};

class Stage
{
public:
	Stage(int width, int height, int threads = 3) : Wide(width), High(height), Crew(std::max(threads, 1))
	{
		const size_t pixels = static_cast<size_t>(Wide) * static_cast<size_t>(High);
		Picture = {Wide, High, std::vector<uint8_t>(pixels * 3)};
		Color.resize(pixels * 3);
		Ambient.resize(pixels);
		Distance.resize(pixels);
		Facing.resize(pixels * 3);
		const size_t half = static_cast<size_t>(HalfWide()) * static_cast<size_t>(HalfHigh());
		HalfDistance.resize(half);
		HalfFacing.resize(half * 3);
		HalfDark.resize(half);
		HalfSoft.resize(half);
		Shadow.resize(static_cast<size_t>(ShadowSize) * ShadowSize);
		TilesAcross = (Wide + TileSize - 1) / TileSize;
		TilesDown = (High + TileSize - 1) / TileSize;
		Bins.resize(static_cast<size_t>(Crew.Count()));
		ShadowBins.resize(static_cast<size_t>(Crew.Count()));
		for (int thread = 0; thread < Crew.Count(); ++thread)
		{
			Bins[static_cast<size_t>(thread)].resize(static_cast<size_t>(TilesAcross * TilesDown));
			ShadowBins[static_cast<size_t>(thread)].resize(static_cast<size_t>(ShadowTiles * ShadowTiles));
			Scratch.push_back(std::make_unique<Tile>());
		}
	}

	/** Somebody of Assets/Built/People: "Crew" (the guard), "GuestMan", "GuestWoman", "PlayerArms". Gives the number for DrawPerson. */
	int Person(const char* name)
	{
		auto model = std::make_unique<Model>(LoadModel(std::string("People/") + name));
		// Bones that the mesh has and Core does not know yet go along with their neighbour.
		static const std::pair<const char*, const char*> Neighbours[] = {{"Belly", "Torso"}, {"LeftClavicle", "Torso"}, {"RightClavicle", "Torso"}, {"LeftToe", "LeftFoot"}, {"RightToe", "RightFoot"}};
		const auto known = [](const std::string& bone)
		{
			for (int index = 0; index < PersonBones::Count; ++index)
			{
				if (bone == PersonBones::Name(index))
				{
					return index;
				}
			}
			return -1;
		};
		std::vector<int> bones;
		for (const std::string& bone : model->Bones)
		{
			int index = known(bone);
			for (const auto& pair : Neighbours)
			{
				index = index < 0 && bone == pair.first ? known(pair.second) : index;
			}
			bones.push_back(index < 0 ? static_cast<int>(PersonBones::Torso) : index);
		}
		Models.push_back(std::move(model));
		BoneOf.push_back(bones);
		return static_cast<int>(Models.size()) - 1;
	}

	/** The real gun with its moving parts. Gives the number for DrawGun. */
	int Gun(WeaponId id)
	{
		const WeaponRig& rig = GetWeaponRig(id);
		const WeaponModels::GunModel generated = MakeGunModel(id);
		static const Vec3 Colors[8] = {{.045, .045, .05}, {.22, .22, .23}, {.26, .13, .06}, {.06, .06, .058}, {.7, .7, .62}, {.62, .42, .14}, {.45, .06, .04}, {.01, .01, .01}};
		static const double Rough[8] = {.5, .4, .55, .65, .5, .3, .5, 1}, Metal[8] = {.3, .9, 0, 0, 0, 1, 0, 0};
		auto model = std::make_unique<Model>();
		bool real = true;
		try
		{
			*model = LoadModel(rig.Asset);
		}
		catch (const std::exception& problem)
		{
			std::fprintf(stderr, "%s, the generated shape is drawn instead\n", problem.what());
			real = false;
		}
		for (int part = 0; part < GunPartCount; ++part)
		{
			if (!real || KeepsGenerated(id, static_cast<GunPart>(part)))
			{
				AddShape(*model, generated.Parts[part], part, Colors, Rough, Metal);
			}
		}
		// A part moves as one piece, as if it were a bone.
		for (const Model::Part& part : model->Parts)
		{
			for (int index = part.From * 3; index < (part.From + part.Count) * 3; ++index)
			{
				model->Joints[model->Triangles[static_cast<size_t>(index)] * 4] = static_cast<uint8_t>(part.Moves);
			}
		}
		Models.push_back(std::move(model));
		BoneOf.emplace_back();
		return static_cast<int>(Models.size()) - 1;
	}

	/** Scenery that stays until ClearScenery: stairs, kerbs, walls. */
	void Box(const Vec3& low, const Vec3& high, const Vec3& color) { AddBox(Scenery, low, high, color); }
	void ClearScenery() { Scenery = Model(); }

	void Look(const Camera& camera) { View = camera; }
	/** Where the lamp is, seen from the middle of the stage. It stays there when the camera moves. */
	void Lamp(const Vec3& from) { ToLamp = Normalized(from); }

	void Begin()
	{
		Things.clear();
		Loose = Model();
		Texts.clear();
	}

	/** At is the body frame in the world: between the feet, x to where the hips face. */
	void DrawPerson(int person, const ShapeFrame& at, const PersonPose& pose, const Vec3& tint = {1, 1, 1})
	{
		Thing thing{Models[static_cast<size_t>(person)].get(), {}, ~0u, tint, 0};
		const std::vector<int>& bones = BoneOf[static_cast<size_t>(person)];
		for (size_t index = 0; index < bones.size(); ++index)
		{
			const PersonBone& bone = pose[static_cast<size_t>(bones[index])];
			const ShapeFrame frame = at.Inside(bone.At);
			const Vec3 columns[4] = {frame.X, frame.Y, frame.Z * bone.Stretch, frame.Origin};
			const std::array<float, 12>& bind = thing.Shape->Inverse[index];
			std::array<float, 12> move;
			for (size_t c = 0; c < 4; ++c)
			{
				const Vec3 sum = columns[0] * bind[c] + columns[1] * bind[4 + c] + columns[2] * bind[8 + c] + (c == 3 ? columns[3] : Vec3{});
				move[c] = static_cast<float>(sum.x);
				move[4 + c] = static_cast<float>(sum.y);
				move[8 + c] = static_cast<float>(sum.z);
			}
			thing.Moves.push_back(move);
		}
		Things.push_back(std::move(thing));
	}

	/** At is the gun's own frame in the world. Bolt, magazine, pump and trigger are where the pose has them, as ShowHandling in PeakCharacter.cpp does it. */
	void DrawGun(int gun, const ShapeFrame& at, const GunPose& pose)
	{
		Thing thing{Models[static_cast<size_t>(gun)].get(), {}, 0u, {1, 1, 1}, 0};
		for (int part = 0; part < GunPartCount; ++part)
		{
			thing.Moves.push_back(Move(at.Inside(pose.Parts[part])));
			thing.Shown |= pose.Seen[part] ? 1u << part : 0u;
		}
		Things.push_back(std::move(thing));
	}
	/** A gun that nobody works on. */
	void DrawGun(int gun, const ShapeFrame& at) { DrawGun(gun, at, GunPose()); }

	/** Round bars between points. */
	void DrawStick(const std::vector<Vec3>& points, const std::vector<std::pair<int, int>>& bones, const Vec3& color, double radius = 1.5)
	{
		constexpr int Around = 10;
		const size_t from = Loose.Triangles.size() / 3;
		for (const auto& bone : bones)
		{
			const Vec3 a = points[static_cast<size_t>(bone.first)], b = points[static_cast<size_t>(bone.second)];
			const Vec3 along = Normalized(b - a), side = Normalized(Cross(along, std::fabs(along.z) < .9 ? Vec3{0, 0, 1} : Vec3{1, 0, 0})), up = Cross(along, side);
			const uint32_t first = static_cast<uint32_t>(Loose.Vertices());
			for (int k = 0; k < Around; ++k)
			{
				const Vec3 out = side * std::cos(2 * Pi * k / Around) + up * std::sin(2 * Pi * k / Around);
				AddCorner(Loose, a + out * radius, out);
				AddCorner(Loose, b + out * radius, out);
				const uint32_t p = first + 2 * static_cast<uint32_t>(k), q = first + 2 * static_cast<uint32_t>((k + 1) % Around);
				Loose.Triangles.insert(Loose.Triangles.end(), {p, q, p + 1, q, q + 1, p + 1});
			}
		}
		for (const Vec3& p : points)
		{
			AddBall(Loose, p, radius * 1.35);
		}
		Close(Loose, from, color, .6);
	}

	void DrawBall(const Vec3& at, double radius, const Vec3& color)
	{
		const size_t from = Loose.Triangles.size() / 3;
		AddBall(Loose, at, radius);
		Close(Loose, from, color, .5);
	}

	/** Bare shapes of Core, such as a cartridge. */
	void DrawShape(const ShapeMesh& mesh, const ShapeFrame& at, const Vec3& color, double rough = .5)
	{
		const size_t from = Loose.Triangles.size() / 3;
		const uint32_t first = static_cast<uint32_t>(Loose.Vertices());
		for (const ShapeVertex& v : mesh.Vertices)
		{
			AddCorner(Loose, at.Point(v.At), at.Turn(v.Normal));
		}
		for (const ShapeSection& section : mesh.Sections)
		{
			for (const int index : section.Indices)
			{
				Loose.Triangles.push_back(first + static_cast<uint32_t>(index));
			}
		}
		Close(Loose, from, color, rough);
	}

	/** Text in the picture, from the left end of its top row. Size 2 is 14 points high. */
	void Write(int x, int y, const std::string& text, int size = 2) { Texts.push_back({x, y, size, text}); }

	/** Draws everything since Begin. The picture stays valid until the next End. */
	const Image& End()
	{
		if (Scenery.Vertices() > 0)
		{
			Things.push_back({&Scenery, {Still()}, ~0u, {1, 1, 1}, 0});
		}
		if (Loose.Vertices() > 0)
		{
			Things.push_back({&Loose, {Still()}, ~0u, {1, 1, 1}, 0});
		}
		Aim();
		PlaceCorners();
		DrawShadow();
		DrawTiles();
		Darken();
		Develop();
		for (const Text& text : Texts)
		{
			Print(text);
		}
		return Picture;
	}

private:
	static constexpr int TileSize = 64, Samples = 4, ShadowSize = 2048, ShadowTile = 256, ShadowTiles = ShadowSize / ShadowTile, Lanes = 16;
	static constexpr uint32_t Nothing = 0xFFFFFFFFu;
	static constexpr float Near = 2.0f; // cm

	// ---------------------------------------------------------------- what is drawn

	struct Thing // one call of Draw
	{
		const Model* Shape;
		std::vector<std::array<float, 12>> Moves; // of its bones or parts
		uint32_t Shown;                           // a bit for each part of a gun
		Vec3 Tint;
		uint32_t First;                           // of its corners in this frame
	};
	struct Run // triangles of one part of a thing
	{
		const Thing* Of;
		const Model::Part* Part;
		uint32_t FirstFacet;
	};
	struct Corner
	{
		float X, Y, Z, Nx, Ny, Nz, U, V;
	};
	struct Spot // a corner seen by the camera, in pixels from the middle times the distance W
	{
		float X, Y, W;
	};
	/** A triangle in a picture. Each corner's share divided by its distance is A x + B y + C in pixels, so their sum is 1 / distance. */
	struct Facet
	{
		float A[3], B[3], C[3];
		uint32_t Corners[3];
		uint32_t Run;
		float Detail; // texels for each pixel, as areas
	};
	struct Text
	{
		int X, Y, Size;
		std::string Words;
	};

	static std::array<float, 12> Move(const ShapeFrame& f)
	{
		const double m[12] = {f.X.x, f.Y.x, f.Z.x, f.Origin.x, f.X.y, f.Y.y, f.Z.y, f.Origin.y, f.X.z, f.Y.z, f.Z.z, f.Origin.z};
		std::array<float, 12> out;
		std::transform(m, m + 12, out.begin(), [](double v) { return static_cast<float>(v); });
		return out;
	}
	static std::array<float, 12> Still() { return Move({}); }

	static void AddCorner(Model& to, const Vec3& at, const Vec3& normal)
	{
		for (const double v : {at.x, at.y, at.z})
		{
			to.Points.push_back(static_cast<float>(v));
		}
		for (const double v : {normal.x, normal.y, normal.z})
		{
			to.Normals.push_back(static_cast<float>(v));
		}
		to.Uv.insert(to.Uv.end(), {0.f, 0.f});
		to.Weights.insert(to.Weights.end(), {1.f, 0.f, 0.f, 0.f});
		to.Joints.insert(to.Joints.end(), {0, 0, 0, 0});
	}
	static void Close(Model& of, size_t from, const Vec3& color, double rough)
	{
		Model::Part part;
		part.From = static_cast<int>(from);
		part.Count = static_cast<int>(of.Triangles.size() / 3 - from);
		part.Color[0] = static_cast<float>(color.x);
		part.Color[1] = static_cast<float>(color.y);
		part.Color[2] = static_cast<float>(color.z);
		part.Rough = static_cast<float>(rough);
		part.Metal = 0.f;
		of.Parts.push_back(part);
	}
	static void AddBall(Model& to, const Vec3& at, double radius)
	{
		constexpr int Around = 14, Up = 8;
		const uint32_t first = static_cast<uint32_t>(to.Vertices());
		for (int i = 0; i <= Up; ++i)
		{
			for (int k = 0; k < Around; ++k)
			{
				const double high = Pi * i / Up, round = 2 * Pi * k / Around;
				const Vec3 out{std::sin(high) * std::cos(round), std::sin(high) * std::sin(round), std::cos(high)};
				AddCorner(to, at + out * radius, out);
				if (i < Up)
				{
					const uint32_t a = first + static_cast<uint32_t>(i * Around + k), b = first + static_cast<uint32_t>(i * Around + (k + 1) % Around);
					to.Triangles.insert(to.Triangles.end(), {a, a + Around, b, b, a + Around, b + Around});
				}
			}
		}
	}
	static void AddBox(Model& to, const Vec3& low, const Vec3& high, const Vec3& color)
	{
		const size_t from = to.Triangles.size() / 3;
		for (int axis = 0; axis < 3; ++axis)
		{
			for (int side = 0; side < 2; ++side)
			{
				const Vec3 normal{axis == 0 ? side * 2.0 - 1 : 0, axis == 1 ? side * 2.0 - 1 : 0, axis == 2 ? side * 2.0 - 1 : 0};
				const uint32_t first = static_cast<uint32_t>(to.Vertices());
				for (int k = 0; k < 4; ++k)
				{
					double at[3];
					at[axis] = side;
					at[(axis + 1) % 3] = k == 1 || k == 2 ? 1 : 0;
					at[(axis + 2) % 3] = k >= 2 ? 1 : 0;
					AddCorner(to, {Lerp(low.x, high.x, at[0]), Lerp(low.y, high.y, at[1]), Lerp(low.z, high.z, at[2])}, normal);
				}
				if (side == 1)
				{
					to.Triangles.insert(to.Triangles.end(), {first, first + 1, first + 2, first, first + 2, first + 3});
				}
				else
				{
					to.Triangles.insert(to.Triangles.end(), {first, first + 2, first + 1, first, first + 3, first + 2});
				}
			}
		}
		Close(to, from, color, .8);
	}

	// ---------------------------------------------------------------- corners

	void Aim()
	{
		Ahead = Normalized(View.At - View.Eye, {1, 0, 0});
		RightWay = Normalized(Cross(Vec3{0, 0, 1}, Ahead), {0, 1, 0});
		UpWay = Cross(Ahead, RightWay);
		const Vec3 right = RightWay;
		const double c = std::cos(View.RollDeg * DegToRad), s = std::sin(View.RollDeg * DegToRad);
		RightWay = right * c - UpWay * s;
		UpWay = UpWay * c + right * s;
		Scale = Wide / 2.0 / std::tan(Clamp(View.FovDeg, 1.0, 170.0) * DegToRad / 2);
	}

	void PlaceCorners()
	{
		uint32_t corners = 0, facets = 0;
		Runs.clear();
		struct Piece { const Thing* Of; int From, To; };
		std::vector<Piece> pieces;
		for (Thing& thing : Things)
		{
			thing.First = corners;
			for (int from = 0; from < thing.Shape->Vertices(); from += 2048)
			{
				pieces.push_back({&thing, from, std::min(from + 2048, thing.Shape->Vertices())});
			}
			corners += static_cast<uint32_t>(thing.Shape->Vertices());
			for (const Model::Part& part : thing.Shape->Parts)
			{
				if (thing.Shown >> part.Moves & 1u)
				{
					Runs.push_back({&thing, &part, facets});
					facets += static_cast<uint32_t>(part.Count);
				}
			}
		}
		Corners.resize(corners);
		Spots.resize(corners);
		if (Facets.size() < facets)
		{
			Facets.resize(facets);
			ShadowFacets.resize(facets);
		}
		const float eye[3] = {F(View.Eye.x), F(View.Eye.y), F(View.Eye.z)}, focal = F(Scale);
		const float rx = F(RightWay.x) * focal, ry = F(RightWay.y) * focal, rz = F(RightWay.z) * focal, ux = -F(UpWay.x) * focal, uy = -F(UpWay.y) * focal, uz = -F(UpWay.z) * focal;
		const float ax = F(Ahead.x), ay = F(Ahead.y), az = F(Ahead.z);
		Crew.Share(static_cast<int>(pieces.size()), [&](int job, int)
		{
			const Piece& piece = pieces[static_cast<size_t>(job)];
			const Model& shape = *piece.Of->Shape;
			for (int v = piece.From; v < piece.To; ++v)
			{
				const uint8_t* joints = &shape.Joints[static_cast<size_t>(v) * 4];
				const float* w = &shape.Weights[static_cast<size_t>(v) * 4];
				const float *a = piece.Of->Moves[joints[0]].data(), *b = piece.Of->Moves[joints[1]].data(), *c = piece.Of->Moves[joints[2]].data(), *d = piece.Of->Moves[joints[3]].data();
				float m[12];
				for (int k = 0; k < 12; ++k)
				{
					m[k] = w[0] * a[k] + w[1] * b[k] + w[2] * c[k] + w[3] * d[k];
				}
				const float *p = &shape.Points[static_cast<size_t>(v) * 3], *n = &shape.Normals[static_cast<size_t>(v) * 3], *uv = &shape.Uv[static_cast<size_t>(v) * 2];
				Corner& out = Corners[piece.Of->First + static_cast<uint32_t>(v)];
				out.X = m[0] * p[0] + m[1] * p[1] + m[2] * p[2] + m[3];
				out.Y = m[4] * p[0] + m[5] * p[1] + m[6] * p[2] + m[7];
				out.Z = m[8] * p[0] + m[9] * p[1] + m[10] * p[2] + m[11];
				const float nx = m[0] * n[0] + m[1] * n[1] + m[2] * n[2], ny = m[4] * n[0] + m[5] * n[1] + m[6] * n[2], nz = m[8] * n[0] + m[9] * n[1] + m[10] * n[2];
				const float length = 1.f / std::sqrt(nx * nx + ny * ny + nz * nz + 1e-12f);
				out.Nx = nx * length;
				out.Ny = ny * length;
				out.Nz = nz * length;
				out.U = uv[0];
				out.V = uv[1];
				const float x = out.X - eye[0], y = out.Y - eye[1], z = out.Z - eye[2];
				Spots[piece.Of->First + static_cast<uint32_t>(v)] = {x * rx + y * ry + z * rz, x * ux + y * uy + z * uz, x * ax + y * ay + z * az};
			}
		});
	}
	static float F(double v) { return static_cast<float>(v); }

	/** Splits all triangles into jobs of this many. */
	template <typename Work>
	void EachPiece(const Work& work)
	{
		constexpr int Most = 2048;
		struct Piece { uint32_t Which; int From, To; };
		std::vector<Piece> pieces;
		for (uint32_t which = 0; which < Runs.size(); ++which)
		{
			for (int from = 0; from < Runs[which].Part->Count; from += Most)
			{
				pieces.push_back({which, from, std::min(from + Most, Runs[which].Part->Count)});
			}
		}
		Crew.Share(static_cast<int>(pieces.size()), [&](int job, int thread) { work(pieces[static_cast<size_t>(job)].Which, pieces[static_cast<size_t>(job)].From, pieces[static_cast<size_t>(job)].To, thread); });
	}

	// ---------------------------------------------------------------- shadow

	void DrawShadow()
	{
		// The lamp is far away, so its picture is flat. It covers everybody and what is close to them, and moves in whole steps so that edges do not crawl.
		const Vec3 side = Normalized(Cross(Vec3{0, 0, 1}, ToLamp), {0, 1, 0}), up = Cross(ToLamp, side);
		LampSide = side;
		LampUp = up;
		double low[2] = {1e9, 1e9}, high[2] = {-1e9, -1e9};
		const auto cover = [&](const Vec3& p, double more)
		{
			const double at[2] = {Dot(p, side), Dot(p, up)};
			for (int k = 0; k < 2; ++k)
			{
				low[k] = std::min(low[k], at[k] - more);
				high[k] = std::max(high[k], at[k] + more);
			}
		};
		for (const Thing& thing : Things)
		{
			if (thing.Shape != &Scenery)
			{
				const uint32_t count = static_cast<uint32_t>(thing.Shape->Vertices());
				for (uint32_t v = 0; v < count; v += 16)
				{
					const Corner& c = Corners[thing.First + v];
					cover({c.X, c.Y, c.Z}, 12.0);
				}
			}
		}
		if (low[0] > high[0])
		{
			cover(View.At, 300.0);
		}
		const double wide = std::max({high[0] - low[0], high[1] - low[1], 200.0});
		ShadowStep = std::ceil(wide / 25.0) * 25.0 / (ShadowSize - 16);
		ShadowLow[0] = std::floor((low[0] + high[0] - ShadowStep * ShadowSize) * .5 / ShadowStep) * ShadowStep;
		ShadowLow[1] = std::floor((low[1] + high[1] - ShadowStep * ShadowSize) * .5 / ShadowStep) * ShadowStep;
		for (auto& bins : ShadowBins)
		{
			for (auto& bin : bins)
			{
				bin.clear();
			}
		}
		const double each = 1.0 / ShadowStep;
		EachPiece([&](uint32_t which, int from, int to, int thread)
		{
			const Run& run = Runs[which];
			auto& bins = ShadowBins[static_cast<size_t>(thread)];
			const uint32_t* index = &run.Of->Shape->Triangles[static_cast<size_t>(run.Part->From) * 3];
			for (int t = from; t < to; ++t)
			{
				const uint32_t id = run.FirstFacet + static_cast<uint32_t>(t);
				Facet& f = ShadowFacets[id];
				double x[3], y[3], z[3];
				for (int k = 0; k < 3; ++k)
				{
					const Corner& c = Corners[run.Of->First + index[t * 3 + k]];
					x[k] = (c.X * side.x + c.Y * side.y + c.Z * side.z - ShadowLow[0]) * each;
					y[k] = (c.X * up.x + c.Y * up.y + c.Z * up.z - ShadowLow[1]) * each;
					z[k] = c.X * ToLamp.x + c.Y * ToLamp.y + c.Z * ToLamp.z;
				}
				const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
				if (std::fabs(area) < 1e-6)
				{
					continue;
				}
				const int x0 = std::max(0, static_cast<int>(std::ceil(std::min({x[0], x[1], x[2]}) - .5))), x1 = std::min(ShadowSize - 1, static_cast<int>(std::floor(std::max({x[0], x[1], x[2]}) - .5)));
				const int y0 = std::max(0, static_cast<int>(std::ceil(std::min({y[0], y[1], y[2]}) - .5))), y1 = std::min(ShadowSize - 1, static_cast<int>(std::floor(std::max({y[0], y[1], y[2]}) - .5)));
				if (x0 > x1 || y0 > y1)
				{
					continue;
				}
				double plane[3] = {};
				for (int k = 0; k < 3; ++k)
				{
					const int p = (k + 1) % 3, q = (k + 2) % 3;
					const double a = (y[p] - y[q]) / area, b = (x[q] - x[p]) / area, c = (x[p] * y[q] - x[q] * y[p]) / area;
					f.A[k] = F(a);
					f.B[k] = F(b);
					f.C[k] = F(c + 1e-3 * (std::fabs(a) + std::fabs(b)));
					plane[0] += a * z[k];
					plane[1] += b * z[k];
					plane[2] += c * z[k];
				}
				// The corners are not needed any more, their place holds the depth.
				const float depth[3] = {F(plane[0]), F(plane[1]), F(plane[2])};
				std::memcpy(f.Corners, depth, sizeof(depth));
				for (int ty = y0 / ShadowTile; ty <= y1 / ShadowTile; ++ty)
				{
					for (int tx = x0 / ShadowTile; tx <= x1 / ShadowTile; ++tx)
					{
						bins[static_cast<size_t>(ty * ShadowTiles + tx)].push_back(id);
					}
				}
				f.Run = static_cast<uint32_t>(x0) | static_cast<uint32_t>(x1) << 16;
				const uint32_t rows = static_cast<uint32_t>(y0) | static_cast<uint32_t>(y1) << 16;
				std::memcpy(&f.Detail, &rows, 4);
			}
		});
		Crew.Share(ShadowTiles * ShadowTiles, [&](int job, int)
		{
			const int left = job % ShadowTiles * ShadowTile, top = job / ShadowTiles * ShadowTile;
			for (int y = top; y < top + ShadowTile; ++y)
			{
				std::fill_n(&Shadow[static_cast<size_t>(y) * ShadowSize + static_cast<size_t>(left)], ShadowTile, -1e9f);
			}
			for (const auto& bins : ShadowBins)
			{
				for (const uint32_t id : bins[static_cast<size_t>(job)])
				{
					const Facet& f = ShadowFacets[id];
					float depth[3];
					uint32_t rows;
					std::memcpy(depth, f.Corners, sizeof(depth));
					std::memcpy(&rows, &f.Detail, 4);
					const int x0 = std::max(left, static_cast<int>(f.Run & 0xFFFF)) & ~(Lanes - 1), x1 = std::min(left + ShadowTile - 1, static_cast<int>(f.Run >> 16));
					const int y0 = std::max(top, static_cast<int>(rows & 0xFFFF)), y1 = std::min(top + ShadowTile - 1, static_cast<int>(rows >> 16));
					for (int y = y0; y <= y1; ++y)
					{
						const float py = static_cast<float>(y) + .5f;
						const float r0 = f.B[0] * py + f.C[0], r1 = f.B[1] * py + f.C[1], r2 = f.B[2] * py + f.C[2], rd = depth[1] * py + depth[2];
						for (int x = x0; x <= x1; x += Lanes)
						{
							float* row = &Shadow[static_cast<size_t>(y) * ShadowSize + static_cast<size_t>(x)];
							const float px = static_cast<float>(x) + .5f;
							for (int i = 0; i < Lanes; ++i)
							{
								const float at = px + Count16[i], e0 = r0 + f.A[0] * at, e1 = r1 + f.A[1] * at, e2 = r2 + f.A[2] * at, d = rd + depth[0] * at;
								const bool in = (e0 >= 0.f) & (e1 >= 0.f) & (e2 >= 0.f) & (d > row[i]);
								row[i] = in ? d : row[i];
							}
						}
					}
				}
			}
		});
	}
	static constexpr float Count16[Lanes] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};

	// ---------------------------------------------------------------- tiles

	/** Points that get their light together, so that the compiler can work on many at a time. */
	struct Batch
	{
		static constexpr int Most = 256;
		alignas(64) float X[Most], Y[Most], Z[Most], Nx[Most], Ny[Most], Nz[Most], Gx[Most], Gy[Most], Gz[Most]; // place, normal with bumps and without
		alignas(64) float R[Most], G[Most], B[Most], Rough[Most], Metal[Most], Hollow[Most], Share[Most], Lit[Most];
		int Pixel[Most];
		int Count = 0;
	};
	struct Tile
	{
		alignas(64) float Depth[TileSize * TileSize * Samples];
		alignas(64) uint32_t Seen[TileSize * TileSize * Samples];
		Batch Points;
	};

	void DrawTiles()
	{
		for (auto& bins : Bins)
		{
			for (auto& bin : bins)
			{
				bin.clear();
			}
		}
		const double halfWide = Wide / 2.0, halfHigh = High / 2.0;
		EachPiece([&](uint32_t which, int from, int to, int thread)
		{
			const Run& run = Runs[which];
			auto& bins = Bins[static_cast<size_t>(thread)];
			const uint32_t* index = &run.Of->Shape->Triangles[static_cast<size_t>(run.Part->From) * 3];
			const bool both = run.Part->Flags & Model::TwoSided;
			const double texels = run.Part->Texture >= 0 ? run.Of->Shape->Textures[static_cast<size_t>(run.Part->Texture)].Size : 0;
			for (int t = from; t < to; ++t)
			{
				uint32_t corner[3];
				double x[3], y[3], w[3];
				for (int k = 0; k < 3; ++k)
				{
					corner[k] = run.Of->First + index[t * 3 + k];
					const Spot& s = Spots[corner[k]];
					x[k] = s.X;
					y[k] = s.Y;
					w[k] = s.W;
				}
				if (w[0] < Near && w[1] < Near && w[2] < Near)
				{
					continue;
				}
				double a[3], b[3], c[3];
				for (int k = 0; k < 3; ++k)
				{
					const int p = (k + 1) % 3, q = (k + 2) % 3;
					a[k] = y[p] * w[q] - y[q] * w[p];
					b[k] = x[q] * w[p] - x[p] * w[q];
					c[k] = x[p] * y[q] - x[q] * y[p];
				}
				const double whole = x[0] * a[0] + y[0] * b[0] + w[0] * c[0];
				if (both ? std::fabs(whole) < 1e-9 : whole < 1e-9)
				{
					continue;
				}
				int x0 = 0, x1 = Wide - 1, y0 = 0, y1 = High - 1;
				if (w[0] > Near && w[1] > Near && w[2] > Near)
				{
					const double px[3] = {x[0] / w[0], x[1] / w[1], x[2] / w[2]}, py[3] = {y[0] / w[0], y[1] / w[1], y[2] / w[2]};
					const double lowX = std::min({px[0], px[1], px[2]}) + halfWide, highX = std::max({px[0], px[1], px[2]}) + halfWide, lowY = std::min({py[0], py[1], py[2]}) + halfHigh, highY = std::max({py[0], py[1], py[2]}) + halfHigh;
					if (highX < 0 || highY < 0 || lowX >= Wide || lowY >= High)
					{
						continue;
					}
					x0 = std::max(0, static_cast<int>(lowX));
					y0 = std::max(0, static_cast<int>(lowY));
					x1 = std::min(Wide - 1, static_cast<int>(highX));
					y1 = std::min(High - 1, static_cast<int>(highY));
				}
				const uint32_t id = run.FirstFacet + static_cast<uint32_t>(t);
				Facet& f = Facets[id];
				const double each = 1.0 / whole;
				for (int k = 0; k < 3; ++k)
				{
					f.A[k] = F(a[k] * each);
					f.B[k] = F(b[k] * each);
					// Two thousandths of a pixel more on every side, or rounding would leave pinholes between neighbours.
					f.C[k] = F((c[k] - a[k] * halfWide - b[k] * halfHigh) * each + .002 * (std::fabs(a[k]) + std::fabs(b[k])) * std::fabs(each));
					f.Corners[k] = corner[k];
				}
				f.Run = which;
				if (texels > 0)
				{
					const Corner &p = Corners[corner[0]], &q = Corners[corner[1]], &r = Corners[corner[2]];
					const double cloth = std::fabs((q.U - p.U) * (r.V - p.V) - (r.U - p.U) * (q.V - p.V)) * texels * texels, seen = std::fabs(whole / (w[0] * w[1] * w[2]));
					f.Detail = F(cloth / std::max(seen, 1e-6));
				}
				const bool big = x1 - x0 > 2 * TileSize || y1 - y0 > 2 * TileSize;
				for (int ty = y0 / TileSize; ty <= y1 / TileSize; ++ty)
				{
					for (int tx = x0 / TileSize; tx <= x1 / TileSize; ++tx)
					{
						bool out = false;
						for (int k = 0; k < 3 && big; ++k)
						{
							const float px = static_cast<float>((f.A[k] > 0 ? tx + 1 : tx) * TileSize), py = static_cast<float>((f.B[k] > 0 ? ty + 1 : ty) * TileSize);
							out = out || f.A[k] * px + f.B[k] * py + f.C[k] < 0;
						}
						if (!out)
						{
							bins[static_cast<size_t>(ty * TilesAcross + tx)].push_back(id);
						}
					}
				}
			}
		});
		Crew.Share(TilesAcross * TilesDown, [&](int job, int thread) { DrawTile(job, *Scratch[static_cast<size_t>(thread)]); });
	}

	/** Four points in every pixel, none in the same row or column. */
	static constexpr float PointX[4] = {.125f, .375f, .625f, .875f}, PointY[4] = {.625f, .125f, .875f, .375f};

	void DrawTile(int job, Tile& tile)
	{
		const int left = job % TilesAcross * TileSize, top = job / TilesAcross * TileSize, right = std::min(left + TileSize, Wide), bottom = std::min(top + TileSize, High);
		// The floor is in every picture before anything else. Its 1 / distance changes evenly over the picture too.
		const double drop = View.Eye.z > 1e-3 ? -1.0 / View.Eye.z : 0.0;
		const float floorX = F(RightWay.z / Scale * drop), floorY = F(-UpWay.z / Scale * drop), floorC = F(Ahead.z * drop - (RightWay.z * Wide / 2 - UpWay.z * High / 2) / Scale * drop);
		alignas(64) float across[TileSize * Samples], down[Samples];
		for (int i = 0; i < TileSize * Samples; ++i)
		{
			across[i] = static_cast<float>(left + i / Samples) + PointX[i % Samples];
		}
		for (int s = 0; s < Samples; ++s)
		{
			down[s] = PointY[s];
		}
		alignas(64) float sub[Lanes];
		for (int i = 0; i < Lanes; ++i)
		{
			sub[i] = down[i % Samples];
		}
		for (int y = top; y < bottom; ++y)
		{
			float* depth = &tile.Depth[(y - top) * TileSize * Samples];
			for (int i = 0; i < TileSize * Samples; ++i)
			{
				depth[i] = std::max(0.f, floorX * across[i] + floorY * (static_cast<float>(y) + sub[i % Lanes]) + floorC);
			}
		}
		std::fill_n(tile.Seen, TileSize * TileSize * Samples, Nothing);
		for (const auto& bins : Bins)
		{
			for (const uint32_t id : bins[static_cast<size_t>(job)])
			{
				const Facet& f = Facets[id];
				const Run& run = Runs[f.Run];
				if (run.Part->Flags & Model::Masked)
				{
					FillMasked(tile, f, id, left, top, right, bottom, across, down);
				}
				else
				{
					Fill(tile, f, id, left, top, right, bottom, across, sub);
				}
			}
		}
		Batch& batch = tile.Points;
		batch.Count = 0;
		for (int y = top; y < bottom; ++y)
		{
			for (int x = left; x < right; ++x)
			{
				Resolve(tile, batch, x, y, ((y - top) * TileSize + x - left) * Samples);
			}
		}
		Finish(batch);
	}

	/** The rows and columns of a triangle inside a tile. */
	struct Span
	{
		int X0, X1, Y0, Y1;
	};
	Span Extent(const Facet& f, int left, int top, int right, int bottom) const
	{
		float low[2] = {1e9f, 1e9f}, high[2] = {-1e9f, -1e9f};
		for (const uint32_t corner : f.Corners)
		{
			const Spot& s = Spots[corner];
			if (s.W <= Near)
			{
				return {left, right - 1, top, bottom - 1};
			}
			const float x = s.X / s.W + static_cast<float>(Wide) * .5f, y = s.Y / s.W + static_cast<float>(High) * .5f;
			low[0] = std::min(low[0], x);
			high[0] = std::max(high[0], x);
			low[1] = std::min(low[1], y);
			high[1] = std::max(high[1], y);
		}
		return {std::max(left, static_cast<int>(std::max(low[0], 0.f))), static_cast<int>(std::min(high[0], static_cast<float>(right - 1))), std::max(top, static_cast<int>(std::max(low[1], 0.f))), static_cast<int>(std::min(high[1], static_cast<float>(bottom - 1)))};
	}

	void Fill(Tile& tile, const Facet& f, uint32_t id, int left, int top, int right, int bottom, const float* across, const float* sub)
	{
		const Span span = Extent(f, left, top, right, bottom);
		const int first = (span.X0 - left) * Samples / Lanes, last = (span.X1 - left) * Samples / Lanes;
		constexpr float Nearest = 1.f / Near;
		for (int y = span.Y0; y <= span.Y1; ++y)
		{
			for (int block = first; block <= last; ++block)
			{
				const int at = ((y - top) * TileSize) * Samples + block * Lanes;
				float* depth = &tile.Depth[at];
				uint32_t* seen = &tile.Seen[at];
				const float* px = &across[block * Lanes];
				const float row = static_cast<float>(y);
				for (int i = 0; i < Lanes; ++i)
				{
					const float py = row + sub[i];
					const float e0 = f.A[0] * px[i] + f.B[0] * py + f.C[0], e1 = f.A[1] * px[i] + f.B[1] * py + f.C[1], e2 = f.A[2] * px[i] + f.B[2] * py + f.C[2], d = e0 + e1 + e2;
					const bool in = (e0 >= 0.f) & (e1 >= 0.f) & (e2 >= 0.f) & (d > depth[i]) & (d < Nearest);
					depth[i] = in ? d : depth[i];
					seen[i] = in ? id : seen[i];
				}
			}
		}
	}

	/** Hair: only where its mask says so. */
	void FillMasked(Tile& tile, const Facet& f, uint32_t id, int left, int top, int right, int bottom, const float* across, const float* down)
	{
		const Span span = Extent(f, left, top, right, bottom);
		const Run& run = Runs[f.Run];
		const Texture& texture = run.Of->Shape->Textures[static_cast<size_t>(run.Part->Texture)];
		const Corner &a = Corners[f.Corners[0]], &b = Corners[f.Corners[1]], &c = Corners[f.Corners[2]];
		for (int y = span.Y0; y <= span.Y1; ++y)
		{
			for (int x = span.X0; x <= span.X1; ++x)
			{
				for (int s = 0; s < Samples; ++s)
				{
					const int at = ((y - top) * TileSize + x - left) * Samples + s;
					const float px = across[(x - left) * Samples + s], py = static_cast<float>(y) + down[s];
					const float e0 = f.A[0] * px + f.B[0] * py + f.C[0], e1 = f.A[1] * px + f.B[1] * py + f.C[1], e2 = f.A[2] * px + f.B[2] * py + f.C[2], d = e0 + e1 + e2;
					if (e0 < 0.f || e1 < 0.f || e2 < 0.f || d <= tile.Depth[at] || d >= 1.f / Near)
					{
						continue;
					}
					float texel[8];
					Sample(texture, (a.U * e0 + b.U * e1 + c.U * e2) / d, (a.V * e0 + b.V * e1 + c.V * e2) / d, std::min(LevelOf(f.Detail), 2.f), texel);
					if (texel[7] > .4f * 255.f)
					{
						tile.Depth[at] = d;
						tile.Seen[at] = id;
					}
				}
			}
		}
	}

	// ---------------------------------------------------------------- textures

	static float LevelOf(float detail)
	{
		// Half the logarithm of the area, from the bits of the number. Half a level sharper than the rule, because four points smooth it.
		uint32_t bits;
		const float safe = std::max(detail, 1e-6f);
		std::memcpy(&bits, &safe, 4);
		return .5f * (static_cast<float>(bits) * (1.f / 8388608.f) - 126.94f) - .5f;
	}

	/** Eight numbers from 0 to 255. */
	static void Sample(const Texture& texture, float u, float v, float level, float* out)
	{
		const float clamped = std::min(std::max(level, 0.f), static_cast<float>(texture.Levels - 1));
		const int fine = static_cast<int>(clamped);
		const float part = clamped - static_cast<float>(fine);
		Bilinear(texture, fine, u, v, out);
		if (part > .02f && fine + 1 < texture.Levels)
		{
			float coarse[8];
			Bilinear(texture, fine + 1, u, v, coarse);
			for (int k = 0; k < 8; ++k)
			{
				out[k] += (coarse[k] - out[k]) * part;
			}
		}
	}
	static void Bilinear(const Texture& texture, int level, float u, float v, float* out)
	{
		const int size = texture.Size >> level, last = size - 1;
		const float x = u * static_cast<float>(size) - .5f, y = v * static_cast<float>(size) - .5f, fx = std::floor(x), fy = std::floor(y), px = x - fx, py = y - fy;
		const int x0 = static_cast<int>(fx) & last, y0 = static_cast<int>(fy) & last, x1 = (x0 + 1) & last, y1 = (y0 + 1) & last;
		const uint8_t* base = texture.File->Data() + texture.Start[level];
		const uint8_t *a = base + (static_cast<size_t>(y0) * static_cast<size_t>(size) + static_cast<size_t>(x0)) * 8, *b = base + (static_cast<size_t>(y0) * static_cast<size_t>(size) + static_cast<size_t>(x1)) * 8;
		const uint8_t *c = base + (static_cast<size_t>(y1) * static_cast<size_t>(size) + static_cast<size_t>(x0)) * 8, *d = base + (static_cast<size_t>(y1) * static_cast<size_t>(size) + static_cast<size_t>(x1)) * 8;
		const float wa = (1 - px) * (1 - py), wb = px * (1 - py), wc = (1 - px) * py, wd = px * py;
		for (int k = 0; k < 8; ++k)
		{
			out[k] = wa * static_cast<float>(a[k]) + wb * static_cast<float>(b[k]) + wc * static_cast<float>(c[k]) + wd * static_cast<float>(d[k]);
		}
	}

	// ---------------------------------------------------------------- what a pixel shows

	void Resolve(Tile& tile, Batch& batch, int x, int y, int at)
	{
		struct Group { uint32_t Id; int Count; float X, Y, Depth; };
		Group groups[Samples];
		int count = 0, empty = 0;
		for (int s = 0; s < Samples; ++s)
		{
			const uint32_t id = tile.Seen[at + s];
			if (id == Nothing)
			{
				++empty;
				continue;
			}
			const float depth = tile.Depth[at + s];
			int g = 0;
			// Neighbours of one surface share their light: their triangles are often smaller than a pixel.
			while (g < count && !(groups[g].Id == id || (Facets[groups[g].Id].Run == Facets[id].Run && std::fabs(groups[g].Depth - depth) < .01f * depth)))
			{
				++g;
			}
			if (g == count)
			{
				groups[count++] = {id, 0, 0, 0, depth};
			}
			++groups[g].Count;
			groups[g].X += PointX[s];
			groups[g].Y += PointY[s];
		}
		const size_t pixel = static_cast<size_t>(y) * static_cast<size_t>(Wide) + static_cast<size_t>(x);
		float* color = &Color[pixel * 3];
		color[0] = color[1] = color[2] = Ambient[pixel] = 0.f;
		int most = empty;
		Distance[pixel] = 1e6f;
		if (empty > 0)
		{
			Ground(batch, x, y, static_cast<float>(empty) / Samples, pixel);
		}
		for (int g = 0; g < count; ++g)
		{
			const Group& group = groups[g];
			const float share = 1.f / static_cast<float>(group.Count);
			const bool main = group.Count > most;
			most = std::max(most, group.Count);
			Surface(batch, group.Id, static_cast<float>(x) + group.X * share, static_cast<float>(y) + group.Y * share, static_cast<float>(group.Count) / Samples, pixel, main);
		}
	}

	int Next(Batch& batch)
	{
		if (batch.Count == Batch::Most)
		{
			Finish(batch);
		}
		return batch.Count++;
	}

	void Ground(Batch& batch, int x, int y, float share, size_t pixel)
	{
		const double px = (x + .5 - Wide / 2.0) / Scale, py = (High / 2.0 - y - .5) / Scale;
		const Vec3 way = Ahead + RightWay * px + UpWay * py;
		const float high = F(Clamp(way.z / Length(way) * 1.6 + .25, 0.0, 1.0));
		const float back[3] = {Lerped(.36f, .16f, high), Lerped(.40f, .19f, high), Lerped(.45f, .24f, high)};
		float* color = &Color[pixel * 3];
		float* facing = &Facing[pixel * 3];
		const double t = way.z < -1e-6 && View.Eye.z > 0 ? -View.Eye.z / way.z : 1e9;
		const float fade = F(1.0 - Ramp(t, 900.0, 3200.0));
		if (fade <= 0.f)
		{
			for (int k = 0; k < 3; ++k)
			{
				color[k] += back[k] * share;
			}
			facing[0] = facing[1] = 0.f;
			facing[2] = 1.f;
			return;
		}
		const Vec3 at = View.Eye + way * t;
		for (int k = 0; k < 3; ++k)
		{
			color[k] += back[k] * share * (1.f - fade);
		}
		// How much of the floor one pixel covers, along both axes: far away it is a long strip.
		const double small = t / Scale, flat = std::hypot(way.x, way.y), hx = way.x / std::max(flat, 1e-9), hy = way.y / std::max(flat, 1e-9), stretch = small / std::max(-way.z / Length(way), 1e-3);
		const double wideX = std::hypot(stretch * hx, small * hy), wideY = std::hypot(stretch * hy, small * hx);
		const auto line = [](double v, double wide)
		{
			constexpr double Half = .45;
			const double off = std::fabs(std::remainder(v, 100.0));
			return Clamp((Half + wide * .5 - off) / std::max(std::min(wide, 2 * Half), 1e-6), 0.0, 1.0) * std::min(1.0, 2 * Half / wide);
		};
		const double lines = std::max(line(at.x, wideX), line(at.y, wideY));
		const float tone = F((.50 + .05 * Cloud(at.x * .013, at.y * .013) + .035 * Cloud(at.x * .11, at.y * .11) * std::min(1.0, 3.0 / stretch)) * (1.0 - .42 * lines));
		const int i = Next(batch);
		batch.X[i] = F(at.x);
		batch.Y[i] = F(at.y);
		batch.Z[i] = 0.f;
		batch.Nx[i] = batch.Ny[i] = batch.Gx[i] = batch.Gy[i] = 0.f;
		batch.Nz[i] = batch.Gz[i] = 1.f;
		batch.R[i] = tone;
		batch.G[i] = tone * .985f;
		batch.B[i] = tone * .95f;
		batch.Rough[i] = .62f;
		batch.Metal[i] = 0.f;
		batch.Hollow[i] = 1.f;
		batch.Share[i] = share * fade;
		batch.Pixel[i] = static_cast<int>(pixel);
		Distance[pixel] = F(t);
		facing[0] = facing[1] = 0.f;
		facing[2] = 1.f;
	}
	static float Lerped(float a, float b, float t) { return a + (b - a) * t; }
	/** Smooth spots between -1 and 1. */
	static double Cloud(double x, double y)
	{
		const double fx = std::floor(x), fy = std::floor(y), px = x - fx, py = y - fy, sx = px * px * (3 - 2 * px), sy = py * py * (3 - 2 * py);
		const auto dice = [&](int dx, int dy)
		{
			uint32_t h = static_cast<uint32_t>(static_cast<int>(fx) + dx) * 374761393u + static_cast<uint32_t>(static_cast<int>(fy) + dy) * 668265263u;
			h = (h ^ (h >> 13)) * 1274126177u;
			return static_cast<double>((h ^ (h >> 16)) & 0xFFFF) / 32767.5 - 1.0;
		};
		return Lerp(Lerp(dice(0, 0), dice(1, 0), sx), Lerp(dice(0, 1), dice(1, 1), sx), sy);
	}

	void Surface(Batch& batch, uint32_t id, float px, float py, float share, size_t pixel, bool main)
	{
		const Facet& f = Facets[id];
		const Run& run = Runs[f.Run];
		const Corner &a = Corners[f.Corners[0]], &b = Corners[f.Corners[1]], &c = Corners[f.Corners[2]];
		float e0 = std::max(f.A[0] * px + f.B[0] * py + f.C[0], 0.f), e1 = std::max(f.A[1] * px + f.B[1] * py + f.C[1], 0.f), e2 = std::max(f.A[2] * px + f.B[2] * py + f.C[2], 0.f);
		const float distance = 1.f / std::max(e0 + e1 + e2, 1e-9f);
		e0 *= distance;
		e1 *= distance;
		e2 *= distance;
		const int i = Next(batch);
		batch.X[i] = a.X * e0 + b.X * e1 + c.X * e2;
		batch.Y[i] = a.Y * e0 + b.Y * e1 + c.Y * e2;
		batch.Z[i] = a.Z * e0 + b.Z * e1 + c.Z * e2;
		float nx = a.Nx * e0 + b.Nx * e1 + c.Nx * e2, ny = a.Ny * e0 + b.Ny * e1 + c.Ny * e2, nz = a.Nz * e0 + b.Nz * e1 + c.Nz * e2;
		const float ux = b.X - a.X, uy = b.Y - a.Y, uz = b.Z - a.Z, vx = c.X - a.X, vy = c.Y - a.Y, vz = c.Z - a.Z; // two edges
		if (run.Part->Flags & Model::TwoSided)
		{
			const float outX = uy * vz - uz * vy, outY = uz * vx - ux * vz, outZ = ux * vy - uy * vx;
			const float away = outX * (batch.X[i] - F(View.Eye.x)) + outY * (batch.Y[i] - F(View.Eye.y)) + outZ * (batch.Z[i] - F(View.Eye.z)), same = outX * nx + outY * ny + outZ * nz;
			if (away * same > 0.f)
			{
				nx = -nx;
				ny = -ny;
				nz = -nz;
			}
		}
		const float length = 1.f / std::sqrt(nx * nx + ny * ny + nz * nz + 1e-12f);
		nx *= length;
		ny *= length;
		nz *= length;
		batch.Gx[i] = nx;
		batch.Gy[i] = ny;
		batch.Gz[i] = nz;
		const Model::Part& part = *run.Part;
		const Vec3& tint = run.Of->Tint;
		if (part.Texture >= 0)
		{
			const Texture& texture = run.Of->Shape->Textures[static_cast<size_t>(part.Texture)];
			float texel[8];
			Sample(texture, a.U * e0 + b.U * e1 + c.U * e2, a.V * e0 + b.V * e1 + c.V * e2, LevelOf(f.Detail), texel);
			for (float& t : texel)
			{
				t *= 1.f / 255.f;
			}
			const auto linear = [](float s) { return s * (s * (s * .305306011f + .682171111f) + .012522878f); };
			batch.R[i] = linear(texel[0]) * part.Color[0] * F(tint.x);
			batch.G[i] = linear(texel[1]) * part.Color[1] * F(tint.y);
			batch.B[i] = linear(texel[2]) * part.Color[2] * F(tint.z);
			batch.Rough[i] = texel[3] * part.Rough;
			batch.Hollow[i] = texel[6];
			batch.Metal[i] = part.Flags & Model::Masked ? 0.f : texel[7] * part.Metal;
			// Along u and up the picture on this triangle, for the bumps.
			const float du1 = b.U - a.U, dv1 = b.V - a.V, du2 = c.U - a.U, dv2 = c.V - a.V, side = du1 * dv2 - du2 * dv1 < 0 ? -1.f : 1.f;
			float tx = (ux * dv2 - vx * dv1) * side, ty = (uy * dv2 - vy * dv1) * side, tz = (uz * dv2 - vz * dv1) * side;
			const float along = tx * nx + ty * ny + tz * nz;
			tx -= nx * along;
			ty -= ny * along;
			tz -= nz * along;
			const float size = tx * tx + ty * ty + tz * tz;
			if (size > 1e-20f)
			{
				const float one = 1.f / std::sqrt(size);
				tx *= one;
				ty *= one;
				tz *= one;
				float bx = ny * tz - nz * ty, by = nz * tx - nx * tz, bz = nx * ty - ny * tx;
				const float upX = (vx * du1 - ux * du2) * side, upY = (vy * du1 - uy * du2) * side, upZ = (vz * du1 - uz * du2) * side; // the way v grows, which is down
				const float turn = bx * upX + by * upY + bz * upZ > 0.f ? -1.f : 1.f;
				bx *= turn;
				by *= turn;
				bz *= turn;
				const float mx = texel[4] * 2.f - 1.f, my = texel[5] * 2.f - 1.f, mz = std::sqrt(std::max(1.f - mx * mx - my * my, .04f));
				nx = tx * mx + bx * my + nx * mz;
				ny = ty * mx + by * my + ny * mz;
				nz = tz * mx + bz * my + nz * mz;
				const float two = 1.f / std::sqrt(nx * nx + ny * ny + nz * nz + 1e-12f);
				nx *= two;
				ny *= two;
				nz *= two;
			}
		}
		else
		{
			batch.R[i] = part.Color[0] * F(tint.x);
			batch.G[i] = part.Color[1] * F(tint.y);
			batch.B[i] = part.Color[2] * F(tint.z);
			batch.Rough[i] = part.Rough;
			batch.Metal[i] = part.Metal;
			batch.Hollow[i] = 1.f;
		}
		batch.Nx[i] = nx;
		batch.Ny[i] = ny;
		batch.Nz[i] = nz;
		batch.Share[i] = share;
		batch.Pixel[i] = static_cast<int>(pixel);
		if (main)
		{
			Distance[pixel] = distance;
			Facing[pixel * 3] = batch.Gx[i];
			Facing[pixel * 3 + 1] = batch.Gy[i];
			Facing[pixel * 3 + 2] = batch.Gz[i];
		}
	}

	// ---------------------------------------------------------------- light

	/** How much of the lamp reaches each point: the share of 6 x 6 texels around it that are not closer to the lamp, with soft edges. */
	void Shade(Batch& batch)
	{
		const float sx = F(LampSide.x), sy = F(LampSide.y), sz = F(LampSide.z), ux = F(LampUp.x), uy = F(LampUp.y), uz = F(LampUp.z), lx = F(ToLamp.x), ly = F(ToLamp.y), lz = F(ToLamp.z);
		const float each = F(1.0 / ShadowStep), lowX = F(ShadowLow[0]), lowY = F(ShadowLow[1]);
		alignas(64) float at[Batch::Most], up[Batch::Most], depth[Batch::Most];
		for (int i = 0; i < batch.Count; ++i)
		{
			const float facing = batch.Gx[i] * lx + batch.Gy[i] * ly + batch.Gz[i] * lz, slant = std::sqrt(std::max(1.f - facing * facing, 0.f));
			const float off = .25f + .9f * slant; // away from the own surface
			const float x = batch.X[i] + batch.Gx[i] * off, y = batch.Y[i] + batch.Gy[i] * off, z = batch.Z[i] + batch.Gz[i] * off;
			at[i] = (x * sx + y * sy + z * sz - lowX) * each - .5f;
			up[i] = (x * ux + y * uy + z * uz - lowY) * each - .5f;
			depth[i] = x * lx + y * ly + z * lz + .3f;
			batch.Lit[i] = facing;
		}
		for (int i = 0; i < batch.Count; ++i)
		{
			constexpr int Reach = 8;
			if (batch.Lit[i] <= -.25f || !(at[i] > Reach && up[i] > Reach && at[i] < ShadowSize - Reach && up[i] < ShadowSize - Reach))
			{
				batch.Lit[i] = batch.Lit[i] <= -.25f ? 0.f : 1.f;
				continue;
			}
			const int x0 = static_cast<int>(at[i]), y0 = static_cast<int>(up[i]);
			const float fx = at[i] - static_cast<float>(x0), fy = up[i] - static_cast<float>(y0);
			alignas(64) float weight[Lanes / 2], down[Lanes / 2];
			for (int k = 0; k < 8; ++k)
			{
				weight[k] = std::max(0.f, 4.f - std::fabs(static_cast<float>(k - 3) - fx));
				down[k] = std::max(0.f, 4.f - std::fabs(static_cast<float>(k - 3) - fy));
			}
			alignas(64) float sums[8] = {};
			for (int row = 0; row < 8; ++row)
			{
				const float* texel = &Shadow[static_cast<size_t>(y0 + row - 3) * ShadowSize + static_cast<size_t>(x0 - 3)];
				for (int k = 0; k < 8; ++k)
				{
					sums[k] += (texel[k] <= depth[i] ? weight[k] : 0.f) * down[row];
				}
			}
			float sum = 0;
			for (int k = 0; k < 8; ++k)
			{
				sum += sums[k];
			}
			batch.Lit[i] = sum * (1.f / 256.f);
		}
	}

	void Finish(Batch& batch)
	{
		if (batch.Count == 0)
		{
			return;
		}
		Shade(batch);
		const float ex = F(View.Eye.x), ey = F(View.Eye.y), ez = F(View.Eye.z), lx = F(ToLamp.x), ly = F(ToLamp.y), lz = F(ToLamp.z);
		constexpr float Lamp[3] = {3.3f, 3.1f, 2.8f}, Sky[3] = {.62f, .70f, .82f}, Earth[3] = {.36f, .345f, .32f};
		// A weak second lamp from behind the camera's other side keeps the dark side readable.
		const Vec3 fill = Normalized(-Ahead + RightWay * (Dot(ToLamp, RightWay) > 0 ? -.9 : .9) + Vec3{0, 0, .35});
		const float fx = F(fill.x), fy = F(fill.y), fz = F(fill.z);
		alignas(64) float out[3][Batch::Most], soft[Batch::Most];
		const int count = batch.Count;
		for (int i = 0; i < count; ++i)
		{
			float vx = ex - batch.X[i], vy = ey - batch.Y[i], vz = ez - batch.Z[i];
			const float one = 1.f / std::sqrt(vx * vx + vy * vy + vz * vz + 1e-6f);
			vx *= one;
			vy *= one;
			vz *= one;
			const float nx = batch.Nx[i], ny = batch.Ny[i], nz = batch.Nz[i];
			const float nv = std::max(nx * vx + ny * vy + nz * vz, .04f), nl = std::max(nx * lx + ny * ly + nz * lz, 0.f);
			const float hx = vx + lx, hy = vy + ly, hz = vz + lz, half = 1.f / std::sqrt(hx * hx + hy * hy + hz * hz + 1e-6f);
			const float nh = std::max((nx * hx + ny * hy + nz * hz) * half, 0.f), vh = std::max((vx * hx + vy * hy + vz * hz) * half, 0.f);
			const float rough = std::max(batch.Rough[i], .12f), a = rough * rough, a2 = a * a, base = nh * nh * (a2 - 1.f) + 1.f;
			const float bright = a2 / (3.14159265f * base * base), hide = .5f / (nl * std::sqrt(nv * nv * (1.f - a2) + a2) + nv * std::sqrt(nl * nl * (1.f - a2) + a2) + 1e-5f);
			const float rest = 1.f - vh, rest2 = rest * rest, grazing = rest2 * rest2 * rest;
			const float gleam = std::min(bright * hide, 40.f) * nl, lit = batch.Lit[i];
			// What sky and ground give to a rough or smooth surface, after Karis's fit.
			const float r0 = 1.f - rough, r1 = .0425f - .0275f * rough, r2 = 1.04f - .572f * rough, r3 = .022f * rough - .04f;
			const float dim = 1.f - nv, dim2 = dim * dim, a004 = std::min(r0 * r0, dim2 * dim2 * dim2) * r0 + r1, scale = -1.04f * a004 + r2, bias = 1.04f * a004 + r3;
			const float up = nz * .5f + .5f, mirror = 2.f * nv * nz - vz, high = std::min(std::max(mirror * (1.4f - rough) + .5f, 0.f), 1.f);
			const float hollow = batch.Hollow[i], second = std::max(nx * fx + ny * fy + nz * fz, 0.f) * .42f, metal = batch.Metal[i];
			const float shine = std::min(1.f, hollow * hollow + .15f);
			float total = 0.f, ambient = 0.f;
			const float albedo[3] = {batch.R[i], batch.G[i], batch.B[i]};
			for (int k = 0; k < 3; ++k)
			{
				const float f0 = .04f + (albedo[k] - .04f) * metal, body = albedo[k] * (1.f - metal), fresnel = f0 + (1.f - f0) * grazing;
				const float direct = (body * .31831f * nl * (1.f - fresnel) * 3.14159265f * .36f + fresnel * gleam) * Lamp[k] * lit;
				const float around = body * (Earth[k] + (Sky[k] - Earth[k]) * up + second) * .62f * hollow + (f0 * scale + bias) * (Earth[k] * .8f + (Sky[k] * 1.15f - Earth[k] * .8f) * high) * shine;
				out[k][i] = direct + around;
				total += direct + around;
				ambient += around;
			}
			soft[i] = ambient / (total + 1e-6f);
		}
		for (int i = 0; i < count; ++i)
		{
			float* color = &Color[static_cast<size_t>(batch.Pixel[i]) * 3];
			for (int k = 0; k < 3; ++k)
			{
				color[k] += out[k][i] * batch.Share[i];
			}
			Ambient[static_cast<size_t>(batch.Pixel[i])] += soft[i] * batch.Share[i];
		}
		batch.Count = 0;
	}

	// ---------------------------------------------------------------- where things meet

	int HalfWide() const { return Wide / 2; }
	int HalfHigh() const { return High / 2; }

	/** Looks around every second pixel for what stands in front of it within 30 cm. */
	void Darken()
	{
		const int wide = HalfWide(), high = HalfHigh();
		Crew.Share((high + 15) / 16, [&](int job, int)
		{
			for (int y = job * 16; y < std::min(high, job * 16 + 16); ++y)
			{
				for (int x = 0; x < wide; ++x)
				{
					const size_t from = static_cast<size_t>(y * 2) * static_cast<size_t>(Wide) + static_cast<size_t>(x * 2), to = static_cast<size_t>(y * wide + x);
					HalfDistance[to] = Distance[from];
					for (size_t k = 0; k < 3; ++k)
					{
						HalfFacing[to * 3 + k] = Facing[from * 3 + k];
					}
				}
			}
		});
		constexpr int Looks = 14;
		constexpr float Reach = 30.f;
		const float focal = F(Scale) * .5f, middleX = static_cast<float>(Wide) * .25f, middleY = static_cast<float>(High) * .25f;
		// The normals in the camera's axes.
		const float r[3] = {F(RightWay.x), F(RightWay.y), F(RightWay.z)}, u[3] = {F(UpWay.x), F(UpWay.y), F(UpWay.z)}, a[3] = {F(Ahead.x), F(Ahead.y), F(Ahead.z)};
		float turnX[16][Looks], turnY[16][Looks];
		for (int phase = 0; phase < 16; ++phase)
		{
			for (int k = 0; k < Looks; ++k)
			{
				const double angle = 2.39996323 * k + 2 * Pi * ((phase * 7) % 16) / 16.0, far = std::sqrt((k + .5) / Looks);
				turnX[phase][k] = F(std::cos(angle) * far);
				turnY[phase][k] = F(std::sin(angle) * far);
			}
		}
		Crew.Share((high + 7) / 8, [&](int job, int)
		{
			for (int y = job * 8; y < std::min(high, job * 8 + 8); ++y)
			{
				for (int x = 0; x < wide; ++x)
				{
					const size_t at = static_cast<size_t>(y * wide + x);
					const float d = HalfDistance[at];
					if (d > 2500.f)
					{
						HalfDark[at] = 1.f;
						continue;
					}
					const float px = (static_cast<float>(x) + .25f - middleX) / focal * d, py = (middleY - static_cast<float>(y) - .25f) / focal * d;
					const float* n = &HalfFacing[at * 3];
					const float nx = n[0] * r[0] + n[1] * r[1] + n[2] * r[2], ny = n[0] * u[0] + n[1] * u[1] + n[2] * u[2], nz = n[0] * a[0] + n[1] * a[1] + n[2] * a[2];
					const float radius = std::min(std::max(Reach * focal / d, 3.f), 90.f);
					const int phase = (y & 3) * 4 + (x & 3);
					float dark = 0.f;
					for (int k = 0; k < Looks; ++k)
					{
						const int sx = std::min(std::max(x + static_cast<int>(turnX[phase][k] * radius + 100.5f) - 100, 0), wide - 1), sy = std::min(std::max(y + static_cast<int>(turnY[phase][k] * radius + 100.5f) - 100, 0), high - 1);
						const float e = HalfDistance[static_cast<size_t>(sy * wide + sx)];
						const float qx = (static_cast<float>(sx) + .25f - middleX) / focal * e - px, qy = (middleY - static_cast<float>(sy) - .25f) / focal * e - py, qz = e - d;
						const float far = qx * qx + qy * qy + qz * qz, over = std::max(qx * nx + qy * ny + qz * nz - .004f * d, 0.f), fade = std::max(1.f - far / (Reach * Reach), 0.f);
						dark += over * fade / std::sqrt(far + 2.f);
					}
					HalfDark[at] = std::max(0.f, 1.f - dark * (2.1f / Looks));
				}
			}
		});
		// Four by four neighbours take the grain out again, unless they belong to something else.
		Crew.Share((high + 7) / 8, [&](int job, int)
		{
			for (int y = job * 8; y < std::min(high, job * 8 + 8); ++y)
			{
				for (int x = 0; x < wide; ++x)
				{
					const size_t at = static_cast<size_t>(y * wide + x);
					const float d = HalfDistance[at];
					float sum = 0.f, all = 0.f;
					for (int k = 0; k < 16; ++k)
					{
						const int sx = std::min(std::max(x + k % 4 - 1, 0), wide - 1), sy = std::min(std::max(y + k / 4 - 1, 0), high - 1);
						const size_t s = static_cast<size_t>(sy * wide + sx);
						const float same = std::fabs(HalfDistance[s] - d) < .02f * d + 1.f ? 1.f : .02f;
						sum += HalfDark[s] * same;
						all += same;
					}
					HalfSoft[at] = sum / all;
				}
			}
		});
	}

	// ---------------------------------------------------------------- the picture

	void Develop()
	{
		const int wide = HalfWide(), high = HalfHigh();
		Crew.Share((High + 15) / 16, [&](int job, int)
		{
			for (int y = job * 16; y < std::min(High, job * 16 + 16); ++y)
			{
				for (int x = 0; x < Wide; ++x)
				{
					const size_t at = static_cast<size_t>(y) * static_cast<size_t>(Wide) + static_cast<size_t>(x);
					const float d = Distance[at];
					float dark = 0.f, all = 0.f;
					const int hx = std::max((x - 1) >> 1, 0), hy = std::max((y - 1) >> 1, 0);
					for (int k = 0; k < 4; ++k)
					{
						const size_t s = static_cast<size_t>(std::min(hy + k / 2, high - 1) * wide + std::min(hx + k % 2, wide - 1));
						const float same = 1.f / (.01f * d + std::fabs(HalfDistance[s] - d));
						dark += HalfSoft[s] * same;
						all += same;
					}
					dark /= all;
					const float keep = 1.f - (Ambient[at] + (1.f - Ambient[at]) * .35f) * (1.f - dark);
					for (size_t k = 0; k < 3; ++k)
					{
						const float c = Color[at * 3 + k] * keep * .92f;
						const float tone = c * (2.51f * c + .03f) / (c * (2.43f * c + .59f) + .14f), flat = std::min(std::max(tone, 0.f), 1.f);
						const float s1 = std::sqrt(flat), s2 = std::sqrt(s1), s3 = std::sqrt(s2);
						const float coded = .585122381f * s1 + .783140355f * s2 - .368262736f * s3;
						Picture.Rgb[at * 3 + k] = static_cast<uint8_t>(std::min(std::max(coded, 0.f), 1.f) * 255.f + .5f);
					}
				}
			}
		});
	}

	void Print(const Text& text)
	{
		int left = text.X;
		for (const char c : text.Words)
		{
			const unsigned char* rows = Letter(c);
			// A dark edge below and right keeps white letters readable on a light floor.
			for (int pass = 0; pass < 2; ++pass)
			{
				for (int k = 0; k < 35 * text.Size * text.Size; ++k)
				{
					const int px = k % (5 * text.Size), py = k / (5 * text.Size), x = left + px + (pass == 0 ? 1 : 0), y = text.Y + py + (pass == 0 ? 1 : 0);
					if (rows[py / text.Size] >> (4 - px / text.Size) & 1 && x >= 0 && y >= 0 && x < Wide && y < High)
					{
						std::fill_n(&Picture.Rgb[(static_cast<size_t>(y) * static_cast<size_t>(Wide) + static_cast<size_t>(x)) * 3], 3, static_cast<uint8_t>(pass == 0 ? 30 : 245));
					}
				}
			}
			left += 6 * text.Size;
		}
	}

	int Wide, High;
	Workers Crew;
	Camera View;
	Vec3 ToLamp = Normalized({.38, .52, .80}), LampSide, LampUp, Ahead, RightWay, UpWay;
	double Scale = 1.0, ShadowStep = 1.0, ShadowLow[2] = {};
	std::vector<std::unique_ptr<Model>> Models;
	std::vector<std::vector<int>> BoneOf; // for each person the bone of Core for each joint of the mesh
	Model Scenery, Loose;
	std::vector<Thing> Things;
	std::vector<Run> Runs;
	std::vector<Text> Texts;
	std::vector<Corner> Corners;
	std::vector<Spot> Spots;
	std::vector<Facet> Facets, ShadowFacets;
	int TilesAcross = 0, TilesDown = 0;
	std::vector<std::vector<std::vector<uint32_t>>> Bins, ShadowBins; // for each thread and tile
	std::vector<std::unique_ptr<Tile>> Scratch;
	std::vector<float> Shadow, Color, Ambient, Distance, Facing, HalfDistance, HalfFacing, HalfDark, HalfSoft;
	Image Picture;
};
}
