// Draws the game's people and guns fast enough for clips, without Unreal and without a graphics card. Tools/preview/build.sh compiles
// a program that uses it, with the flags that make it fast:
//   Tools/preview/build.sh Tools/preview/people_view.cpp /tmp/people_view && /tmp/people_view walk /tmp/walk.mp4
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
#include <chrono>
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
		for (std::vector<float>* plane : {&Color[0], &Color[1], &Color[2], &Ambient, &Distance})
		{
			plane->resize(pixels);
		}
		const size_t half = static_cast<size_t>(HalfWide()) * static_cast<size_t>(HalfHigh());
		for (std::vector<float>* plane : {&HalfDistance, &HalfFacing[0], &HalfFacing[1], &HalfFacing[2], &HalfDark, &HalfSoft})
		{
			plane->resize(half);
		}
		for (int level = 0; level < ShadowLevels; ++level)
		{
			Shadow[level].assign(static_cast<size_t>(ShadowSize >> level) * static_cast<size_t>(ShadowSize >> level), Far);
		}
		ShadowDrawn.assign(static_cast<size_t>(ShadowTiles * ShadowTiles), false);
		ShadowTop.assign(static_cast<size_t>(ShadowBlocks * ShadowBlocks), Far);
		PourConcrete();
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
		using Clock = std::chrono::steady_clock;
		Clock::time_point before = Clock::now();
		const auto took = [&](int step)
		{
			const Clock::time_point now = Clock::now();
			Spent[step] += std::chrono::duration<double, std::milli>(now - before).count();
			before = now;
		};
		Aim();
		PlaceCorners();
		took(0);
		DrawShadow();
		took(1);
		DrawTiles();
		took(2);
		Darken();
		took(3);
		Develop();
		for (const Text& text : Texts)
		{
			Print(text);
		}
		took(4);
		return Picture;
	}

	/** Milliseconds since the start for corners, shadow, tiles, darkening and developing, to see what is worth making faster. */
	const double* Times() const { return Spent; }

private:
	static constexpr int TileSize = 64, Samples = 4, Lanes = 16;
	static constexpr int ShadowSize = 2048, ShadowTile = 256, ShadowTiles = ShadowSize / ShadowTile, ShadowLevels = 3, ShadowBlock = 32, ShadowBlocks = ShadowSize / ShadowBlock;
	static constexpr uint32_t Nothing = 0xFFFFFFFFu;
	static constexpr float Near = 2.0f; // cm
	static constexpr float Far = -1e9f; // of the lamp's picture, where nothing stands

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
	struct alignas(32) Corner
	{
		float X, Y, Z, Nx, Ny, Nz, U, V;
	};
	struct Spot // a corner seen by the camera, in pixels from the middle times the distance W
	{
		float X, Y, W;
	};
	/** A triangle in a picture. Each corner's share divided by its distance is A x + B y + C in pixels, so their sum is 1 / distance. */
	struct alignas(64) Facet
	{
		float A[3], B[3], C[3];
		uint32_t Corners[3];
		uint32_t Run;
		float Detail; // texels for each pixel, as areas, below 0 when it is seen from behind
		uint16_t X0, X1, Y0, Y1; // the pixels it lies in
	};
	/** The same for the lamp, where the sum is 1 and the depth has to be told. */
	struct alignas(64) LampFacet
	{
		float A[3], B[3], C[3], Depth[3];
		uint16_t X0, X1, Y0, Y1;
	};
	// Eight numbers that the processor works on at once.
	typedef float Eight __attribute__((vector_size(32)));
	typedef int32_t EightInts __attribute__((vector_size(32)));
	typedef uint8_t EightBytes __attribute__((vector_size(8)));
	static Eight Load(const void* from)
	{
		Eight out;
		std::memcpy(&out, from, sizeof(out));
		return out;
	}
	static Eight LoadBytes(const uint8_t* from)
	{
		EightBytes bytes;
		std::memcpy(&bytes, from, sizeof(bytes));
		return __builtin_convertvector(__builtin_convertvector(bytes, EightInts), Eight);
	}
	static float Sum(const Eight& v) { return ((v[0] + v[4]) + (v[1] + v[5])) + ((v[2] + v[6]) + (v[3] + v[7])); }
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
			LampFacets.resize(facets);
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
			const Corner* corners = &Corners[run.Of->First];
			const bool both = run.Part->Flags & Model::TwoSided;
			const float sx = F(side.x * each), sy = F(side.y * each), sz = F(side.z * each), ux = F(up.x * each), uy = F(up.y * each), uz = F(up.z * each), lx = F(ToLamp.x), ly = F(ToLamp.y), lz = F(ToLamp.z);
			const float lowX = F(ShadowLow[0] * each), lowY = F(ShadowLow[1] * each);
			uint32_t id = run.FirstFacet + static_cast<uint32_t>(from);
			for (int t = from; t < to; ++t)
			{
				float x[3], y[3], z[3];
				for (int k = 0; k < 3; ++k)
				{
					const Corner& c = corners[index[t * 3 + k]];
					x[k] = c.X * sx + c.Y * sy + c.Z * sz - lowX;
					y[k] = c.X * ux + c.Y * uy + c.Z * uz - lowY;
					z[k] = c.X * lx + c.Y * ly + c.Z * lz;
				}
				const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
				if (both ? std::fabs(area) < 1e-5f : area < 1e-5f)
				{
					continue; // what faces away from the lamp has something in front of it that faces it
				}
				const float left = std::max(std::min({x[0], x[1], x[2]}) - .5f, -1.f), right = std::min(std::max({x[0], x[1], x[2]}) - .5f, ShadowSize - 1.f);
				const float bottom = std::max(std::min({y[0], y[1], y[2]}) - .5f, -1.f), high16 = std::min(std::max({y[0], y[1], y[2]}) - .5f, ShadowSize - 1.f);
				const int x0 = static_cast<int>(left + 1.f), x1 = static_cast<int>(right + 1.f) - 1, y0 = static_cast<int>(bottom + 1.f), y1 = static_cast<int>(high16 + 1.f) - 1; // the first point at or after, the last at or before
				if (x0 > x1 || y0 > y1 || right < 0.f || high16 < 0.f)
				{
					continue;
				}
				LampFacet& f = LampFacets[id];
				const float one = 1.f / area;
				f.Depth[0] = f.Depth[1] = f.Depth[2] = 0.f;
				for (int k = 0; k < 3; ++k)
				{
					// Counted from the first corner, or small numbers would drown in large ones.
					const int p = (k + 1) % 3, q = (k + 2) % 3;
					const float a = (y[p] - y[q]) * one, b = (x[q] - x[p]) * one, c = (k == 0 ? 1.f : 0.f) - a * x[0] - b * y[0];
					f.A[k] = a;
					f.B[k] = b;
					f.C[k] = c + 1e-3f * (std::fabs(a) + std::fabs(b));
					f.Depth[0] += a * z[k];
					f.Depth[1] += b * z[k];
				}
				f.Depth[2] = z[0] - f.Depth[0] * x[0] - f.Depth[1] * y[0];
				f.X0 = static_cast<uint16_t>(x0);
				f.X1 = static_cast<uint16_t>(x1);
				f.Y0 = static_cast<uint16_t>(y0);
				f.Y1 = static_cast<uint16_t>(y1);
				for (int ty = y0 / ShadowTile; ty <= y1 / ShadowTile; ++ty)
				{
					for (int tx = x0 / ShadowTile; tx <= x1 / ShadowTile; ++tx)
					{
						bins[static_cast<size_t>(ty * ShadowTiles + tx)].push_back(id);
					}
				}
				++id;
			}
		});
		std::vector<float> top(ShadowTop.size(), Far);
		Crew.Share(ShadowTiles * ShadowTiles, [&](int job, int)
		{
			const int left = job % ShadowTiles * ShadowTile, first = job / ShadowTiles * ShadowTile;
			bool used = false;
			for (const auto& bins : ShadowBins)
			{
				used = used || !bins[static_cast<size_t>(job)].empty();
			}
			if (!used && !ShadowDrawn[static_cast<size_t>(job)])
			{
				return; // still empty from before
			}
			ShadowDrawn[static_cast<size_t>(job)] = used;
			for (int y = first; y < first + ShadowTile; ++y)
			{
				std::fill_n(&Shadow[0][static_cast<size_t>(y) * ShadowSize + static_cast<size_t>(left)], ShadowTile, Far);
			}
			for (const auto& bins : ShadowBins)
			{
				for (const uint32_t id : bins[static_cast<size_t>(job)])
				{
					DrawLampFacet(LampFacets[id], left, first);
				}
			}
			for (int level = 1; level < ShadowLevels; ++level)
			{
				const int size = ShadowSize >> level, tile = ShadowTile >> level;
				for (int y = first >> level; y < (first >> level) + tile; ++y)
				{
					const float* from = &Shadow[level - 1][static_cast<size_t>(y) * 2 * static_cast<size_t>(size) * 2 + static_cast<size_t>(left >> (level - 1))];
					float* to = &Shadow[level][static_cast<size_t>(y) * static_cast<size_t>(size) + static_cast<size_t>(left >> level)];
					for (int x = 0; x < tile; ++x)
					{
						to[x] = from[2 * x];
					}
				}
			}
			for (int y = first; y < first + ShadowTile; ++y)
			{
				const float* row = &Shadow[0][static_cast<size_t>(y) * ShadowSize + static_cast<size_t>(left)];
				for (int block = 0; block < ShadowTile / ShadowBlock; ++block)
				{
					float most = Far;
					for (int x = 0; x < ShadowBlock; ++x)
					{
						most = row[block * ShadowBlock + x] > most ? row[block * ShadowBlock + x] : most;
					}
					float& kept = top[static_cast<size_t>(y / ShadowBlock * ShadowBlocks + left / ShadowBlock + block)];
					kept = std::max(kept, most);
				}
			}
		});
		// The highest thing in each block and the blocks around it: a point above that needs no closer look.
		for (int y = 0; y < ShadowBlocks; ++y)
		{
			for (int x = 0; x < ShadowBlocks; ++x)
			{
				float most = Far;
				for (int k = 0; k < 9; ++k)
				{
					const int bx = std::min(std::max(x + k % 3 - 1, 0), ShadowBlocks - 1), by = std::min(std::max(y + k / 3 - 1, 0), ShadowBlocks - 1);
					most = std::max(most, top[static_cast<size_t>(by * ShadowBlocks + bx)]);
				}
				ShadowTop[static_cast<size_t>(y * ShadowBlocks + x)] = most;
			}
		}
	}

	void DrawLampFacet(const LampFacet& f, int left, int first)
	{
		const float* depth = f.Depth;
		const int x0 = std::max(left, static_cast<int>(f.X0)) & ~(Lanes - 1), x1 = std::min(left + ShadowTile - 1, static_cast<int>(f.X1));
		const int y0 = std::max(first, static_cast<int>(f.Y0)), y1 = std::min(first + ShadowTile - 1, static_cast<int>(f.Y1));
		for (int y = y0; y <= y1; ++y)
		{
			const float py = static_cast<float>(y) + .5f;
			const float r0 = f.B[0] * py + f.C[0], r1 = f.B[1] * py + f.C[1], r2 = f.B[2] * py + f.C[2], rd = depth[1] * py + depth[2];
			for (int x = x0; x <= x1; x += Lanes)
			{
				float* row = &Shadow[0][static_cast<size_t>(y) * ShadowSize + static_cast<size_t>(x)];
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
	static constexpr float Count16[Lanes] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};

	// ---------------------------------------------------------------- tiles

	/** Points that get their light together, step by step, so that the compiler can work on many at a time. */
	struct Batch
	{
		static constexpr int Most = 256;
		int Count = 0;
		// Which triangle, where in the picture, how much of which pixel, and the place in the picture of half the size or -1.
		uint32_t Id[Most];
		float Px[Most], Py[Most], Share[Most];
		int Pixel[Most], Half[Most];
		// The point itself, in rows of eight: place, normal and place on the textures. The way u grows. What the textures say.
		alignas(64) float Place[Most][8], Along[Most][8], Texel[Most][8];
		struct Fetch // four texels of two levels
		{
			const uint8_t *Fine, *Coarse;
			int FineRight, FineDown, CoarseRight, CoarseDown;
			float FineX, FineY, CoarseX, CoarseY, Part;
		};
		Fetch Fetches[Most];
		alignas(64) float X[Most], Y[Most], Z[Most], Nx[Most], Ny[Most], Nz[Most], Gx[Most], Gy[Most], Gz[Most]; // place, normal with bumps and without
		alignas(64) float R[Most], G[Most], B[Most], Rough[Most], Metal[Most], Hollow[Most], Lit[Most];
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
			uint32_t id = run.FirstFacet + static_cast<uint32_t>(from);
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
				f.X0 = static_cast<uint16_t>(x0);
				f.X1 = static_cast<uint16_t>(x1);
				f.Y0 = static_cast<uint16_t>(y0);
				f.Y1 = static_cast<uint16_t>(y1);
				f.Detail = 1.f;
				if (texels > 0)
				{
					const Corner &p = Corners[corner[0]], &q = Corners[corner[1]], &r = Corners[corner[2]];
					const double cloth = std::fabs((q.U - p.U) * (r.V - p.V) - (r.U - p.U) * (q.V - p.V)) * texels * texels, seen = std::fabs(whole / (w[0] * w[1] * w[2]));
					f.Detail = F(cloth / std::max(seen, 1e-6));
				}
				f.Detail = whole < 0 ? -f.Detail : f.Detail;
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
				++id;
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
			const std::vector<uint32_t>& bin = bins[static_cast<size_t>(job)];
			for (size_t index = 0; index < bin.size(); ++index)
			{
				if (index + 12 < bin.size())
				{
					__builtin_prefetch(&Facets[bin[index + 12]]);
				}
				const uint32_t id = bin[index];
				const Facet& f = Facets[id];
				const Span span{std::max(left, static_cast<int>(f.X0)), std::min(right - 1, static_cast<int>(f.X1)), std::max(top, static_cast<int>(f.Y0)), std::min(bottom - 1, static_cast<int>(f.Y1))};
				if (Runs[f.Run].Part->Flags & Model::Masked)
				{
					FillMasked(tile, f, id, span, left, top, across, down);
				}
				else
				{
					Fill(tile, f, id, span, left, top, across, sub);
				}
			}
		}
		Batch& batch = tile.Points;
		batch.Count = 0;
		const int wide = right - left;
		int empty[TileSize];
		for (int y = top; y < bottom; ++y)
		{
			const uint32_t* seen = &tile.Seen[(y - top) * TileSize * Samples];
			int open = 0;
			for (int x = 0; x < TileSize; ++x)
			{
				empty[x] = (seen[4 * x] == Nothing) + (seen[4 * x + 1] == Nothing) + (seen[4 * x + 2] == Nothing) + (seen[4 * x + 3] == Nothing);
				open += empty[x];
			}
			const size_t row = static_cast<size_t>(y) * static_cast<size_t>(Wide) + static_cast<size_t>(left);
			if (open > 0)
			{
				Ground(row, left, y, wide, empty);
			}
			else
			{
				for (std::vector<float>* plane : {&Color[0], &Color[1], &Color[2], &Ambient})
				{
					std::fill_n(&(*plane)[row], wide, 0.f);
				}
			}
			for (int x = 0; x < wide; ++x)
			{
				if (empty[x] < Samples)
				{
					Resolve(tile, batch, left + x, y, ((y - top) * TileSize + x) * Samples, empty[x]);
				}
			}
		}
		Finish(batch);
	}

	/** The rows and columns of a triangle inside a tile. */
	struct Span
	{
		int X0, X1, Y0, Y1;
	};

	void Fill(Tile& tile, const Facet& f, uint32_t id, const Span& span, int left, int top, const float* across, const float* sub)
	{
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
	void FillMasked(Tile& tile, const Facet& f, uint32_t id, const Span& span, int left, int top, const float* across, const float* down)
	{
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
					const int level = std::min(static_cast<int>(LevelOf(std::fabs(f.Detail))), 2), size = texture.Size >> level;
					const int u = static_cast<int>((a.U * e0 + b.U * e1 + c.U * e2) / d * static_cast<float>(size)) & (size - 1), v = static_cast<int>((a.V * e0 + b.V * e1 + c.V * e2) / d * static_cast<float>(size)) & (size - 1);
					if (texture.File->Data()[texture.Start[level] + (static_cast<size_t>(v) * static_cast<size_t>(size) + static_cast<size_t>(u)) * 8 + 7] > 102)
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
		return std::max(.5f * (static_cast<float>(bits) * (1.f / 8388608.f) - 126.94f) - .5f, 0.f);
	}

	/** Finds the four texels around a place on one level, and calls them from memory. */
	static const uint8_t* Aim4(const Texture& texture, int level, float u, float v, int& right, int& down, float& px, float& py)
	{
		const int size = texture.Size >> level, last = size - 1;
		const float x = u * static_cast<float>(size) - .5f, y = v * static_cast<float>(size) - .5f, fx = std::floor(x), fy = std::floor(y);
		px = x - fx;
		py = y - fy;
		const int x0 = static_cast<int>(fx) & last, y0 = static_cast<int>(fy) & last;
		right = x0 == last ? -last * 8 : 8;
		down = (y0 == last ? -last : 1) * size * 8;
		const uint8_t* at = texture.File->Data() + texture.Start[level] + (static_cast<size_t>(y0) * static_cast<size_t>(size) + static_cast<size_t>(x0)) * 8;
		__builtin_prefetch(at);
		__builtin_prefetch(at + down);
		return at;
	}
	static Eight Mix4(const uint8_t* at, int right, int down, float px, float py)
	{
		const Eight upper = LoadBytes(at) * (1.f - px) + LoadBytes(at + right) * px, lower = LoadBytes(at + down) * (1.f - px) + LoadBytes(at + down + right) * px;
		return upper * (1.f - py) + lower * py;
	}

	// ---------------------------------------------------------------- what a pixel shows

	void Resolve(Tile& tile, Batch& batch, int x, int y, int at, int empty)
	{
		struct Group { uint32_t Id; int Count; float X, Y, Depth; };
		Group groups[Samples];
		int count = 0;
		for (int s = 0; s < Samples; ++s)
		{
			const uint32_t id = tile.Seen[at + s];
			if (id == Nothing)
			{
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
		int most = empty;
		const int pixel = y * Wide + x, half = (x & 1) == 0 && (y & 1) == 0 && x / 2 < HalfWide() && y / 2 < HalfHigh() ? y / 2 * HalfWide() + x / 2 : -1;
		for (int g = 0; g < count; ++g)
		{
			const Group& group = groups[g];
			if (batch.Count == Batch::Most)
			{
				Finish(batch);
			}
			const int i = batch.Count++;
			const float each = 1.f / static_cast<float>(group.Count);
			batch.Id[i] = group.Id;
			batch.Px[i] = static_cast<float>(x) + group.X * each;
			batch.Py[i] = static_cast<float>(y) + group.Y * each;
			batch.Share[i] = static_cast<float>(group.Count) / Samples;
			batch.Pixel[i] = pixel;
			batch.Half[i] = -1;
			if (group.Count > most)
			{
				most = group.Count;
				Distance[static_cast<size_t>(pixel)] = 1.f / group.Depth;
				batch.Half[i] = half;
			}
		}
	}

	/** Smooth spots between -1 and 1 that repeat after some steps. */
	static double Cloud(double x, double y, int steps, uint32_t seed)
	{
		const double fx = std::floor(x), fy = std::floor(y), px = x - fx, py = y - fy, sx = px * px * (3 - 2 * px), sy = py * py * (3 - 2 * py);
		const auto dice = [&](int dx, int dy)
		{
			uint32_t h = static_cast<uint32_t>((static_cast<int>(fx) + dx) % steps) * 374761393u + static_cast<uint32_t>((static_cast<int>(fy) + dy) % steps) * 668265263u + seed * 2246822519u;
			h = (h ^ (h >> 13)) * 1274126177u;
			return static_cast<double>((h ^ (h >> 16)) & 0xFFFF) / 32767.5 - 1.0;
		};
		return Lerp(Lerp(dice(0, 0), dice(1, 0), sx), Lerp(dice(0, 1), dice(1, 1), sx), sy);
	}

	/** A floor to see slipping feet on: light concrete with spots, pores and streaks, 512 cm wide, then it repeats. */
	void PourConcrete()
	{
		Concrete[0].resize(static_cast<size_t>(ConcreteSize) * ConcreteSize);
		Crew.Share(ConcreteSize / 16, [&](int job, int)
		{
			for (int y = job * 16; y < job * 16 + 16; ++y)
			{
				for (int x = 0; x < ConcreteSize; ++x)
				{
					const auto spots = [&](int steps, uint32_t seed) { const double each = static_cast<double>(steps) / ConcreteSize; return Cloud(x * each, y * each, steps, seed); };
					double tone = .075 * spots(4, 1) + .06 * spots(11, 2) + .05 * spots(29, 3) + .035 * spots(83, 4) + .03 * spots(257, 5) + .03 * spots(ConcreteSize, 6);
					const double pore = Cloud(x * 191.0 / ConcreteSize, y * 191.0 / ConcreteSize, 191, 7);
					tone -= .28 * Ramp(pore, .80, .97);
					Concrete[0][static_cast<size_t>(y) * ConcreteSize + static_cast<size_t>(x)] = F(tone);
				}
			}
		});
		for (int level = 1; level < ConcreteLevels; ++level)
		{
			const size_t size = static_cast<size_t>(ConcreteSize >> level);
			Concrete[level].resize(size * size);
			for (size_t y = 0; y < size; ++y)
			{
				for (size_t x = 0; x < size; ++x)
				{
					const float* from = &Concrete[level - 1][y * 2 * size * 2 + x * 2];
					Concrete[level][y * size + x] = (from[0] + from[1] + from[size * 2] + from[size * 2 + 1]) * .25f;
				}
			}
		}
	}

	/** One row of a tile: floor or what is behind it, for the share of each pixel where nothing stands. */
	void Ground(size_t row, int left, int y, int wide, const int* empty)
	{
		const double py = (High / 2.0 - y - .5) / Scale, px = (left + .5 - Wide / 2.0) / Scale;
		const Vec3 first = Ahead + RightWay * px + UpWay * py, step = RightWay * (1.0 / Scale);
		const float wx = F(first.x), wy = F(first.y), wz = F(first.z), dx = F(step.x), dy = F(step.y), dz = F(step.z), ex = F(View.Eye.x), ey = F(View.Eye.y), ez = std::max(F(View.Eye.z), 0.f), small = F(1.0 / Scale);
		alignas(64) float t[TileSize], x[TileSize], z[TileSize], fade[TileSize], line[TileSize], fine[TileSize], lit[TileSize], high[TileSize], gleam[TileSize], tone[TileSize];
		const float lx = F(ToLamp.x), ly = F(ToLamp.y), lz = F(ToLamp.z);
		for (int i = 0; i < TileSize; ++i)
		{
			const float at = static_cast<float>(i), vx = wx + dx * at, vy = wy + dy * at, vz = wz + dz * at, along = 1.f / std::sqrt(vx * vx + vy * vy + vz * vz);
			const float down = vz < -1e-6f ? -vz : 1e-6f, far = ez / down;
			t[i] = far < 1e6f ? far : 1e6f;
			high[i] = vz * along * 1.6f + .25f;
			const float away = (far - 900.f) * (1.f / 2300.f), near = 1.f - (away > 0.f ? away : 0.f);
			fade[i] = vz < -1e-6f && ez > 0.f && near > 0.f ? near : 0.f;
			x[i] = ex + vx * t[i];
			z[i] = ey + vy * t[i];
			// How much of the floor one pixel covers along both axes: far away it is a long strip.
			const float flat = 1.f / std::sqrt(vx * vx + vy * vy + 1e-12f), hx = vx * flat, hy = vy * flat, broad = small * t[i], length = broad / (down * along + 1e-4f);
			const float coverX = std::sqrt(length * length * hx * hx + broad * broad * hy * hy), coverY = std::sqrt(length * length * hy * hy + broad * broad * hx * hx);
			constexpr float Thin = .9f;
			const float offX = std::fabs(x[i] - 100.f * std::floor(x[i] * .01f + .5f)), offY = std::fabs(z[i] - 100.f * std::floor(z[i] * .01f + .5f));
			const float inX = (Thin * .5f + coverX * .5f - offX) / (coverX < Thin ? coverX : Thin), inY = (Thin * .5f + coverY * .5f - offY) / (coverY < Thin ? coverY : Thin);
			const float lineX = (inX < 0.f ? 0.f : inX > 1.f ? 1.f : inX) * (coverX > Thin ? Thin / coverX : 1.f), lineY = (inY < 0.f ? 0.f : inY > 1.f ? 1.f : inY) * (coverY > Thin ? Thin / coverY : 1.f);
			line[i] = lineX > lineY ? lineX : lineY;
			fine[i] = broad * length * ((ConcreteSize / 512.f) * (ConcreteSize / 512.f));
			// Concrete is a little smoother than chalk.
			const float hvx = lx - vx * along, hvy = ly - vy * along, hvz = lz - vz * along, half = 1.f / std::sqrt(hvx * hvx + hvy * hvy + hvz * hvz), nh = hvz * half, base = nh * nh * (.12f - 1.f) + 1.f;
			gleam[i] = .012f / (base * base);
		}
		for (int i = 0; i < wide; ++i)
		{
			tone[i] = fade[i] > 0.f && empty[i] > 0 ? Grain(x[i], z[i], fine[i]) : 0.f;
		}
		ShadeFloor(x, z, fade, empty, wide, lit);
		float *red = &Color[0][row], *green = &Color[1][row], *blue = &Color[2][row], *soft = &Ambient[row], *distance = &Distance[row];
		for (int i = 0; i < wide; ++i)
		{
			const float share = static_cast<float>(empty[i]) * .25f, up = high[i] < 0.f ? 0.f : high[i] > 1.f ? 1.f : high[i];
			const float body = (.40f + tone[i] * .55f) * (1.f - .5f * line[i]), sun = lit[i] * (body * lz * .36f + gleam[i]), sky = body * .62f, some = fade[i], rest = 1.f - some;
			const float r = sun * LampColor[0] + sky * SkyColor[0], g = sun * LampColor[1] + sky * SkyColor[1] * .985f, b = sun * LampColor[2] + sky * SkyColor[2] * .95f;
			red[i] = share * (r * some + (.36f - .20f * up) * rest);
			green[i] = share * (g * some + (.40f - .21f * up) * rest);
			blue[i] = share * (b * some + (.45f - .21f * up) * rest);
			soft[i] = share * some * sky * SkyColor[1] / (g + 1e-4f);
			distance[i] = some > 0.f ? t[i] : 1e6f;
		}
		if ((y & 1) == 0 && y / 2 < HalfHigh())
		{
			const size_t half = static_cast<size_t>(y / 2 * HalfWide() + left / 2);
			const float n[3] = {F(RightWay.z), F(UpWay.z), F(Ahead.z)};
			for (int i = 0; i < std::min(wide / 2, HalfWide() - left / 2); ++i)
			{
				HalfDistance[half + static_cast<size_t>(i)] = distance[2 * i];
				HalfFacing[0][half + static_cast<size_t>(i)] = n[0];
				HalfFacing[1][half + static_cast<size_t>(i)] = n[1];
				HalfFacing[2][half + static_cast<size_t>(i)] = n[2];
			}
		}
	}
	float Grain(float x, float y, float cover) const
	{
		const float level = std::min(std::max(LevelOf(cover) + .3f, 0.f), static_cast<float>(ConcreteLevels - 1));
		const int fine = static_cast<int>(level), size = ConcreteSize >> fine, last = size - 1;
		const float each = static_cast<float>(size) / 512.f, u = x * each - .5f, v = y * each - .5f, fu = std::floor(u), fv = std::floor(v), pu = u - fu, pv = v - fv;
		const int u0 = static_cast<int>(fu) & last, v0 = static_cast<int>(fv) & last, u1 = (u0 + 1) & last, v1 = (v0 + 1) & last;
		const float *a = &Concrete[fine][static_cast<size_t>(v0) * static_cast<size_t>(size)], *b = &Concrete[fine][static_cast<size_t>(v1) * static_cast<size_t>(size)];
		return (a[u0] * (1.f - pu) + a[u1] * pu) * (1.f - pv) + (b[u0] * (1.f - pu) + b[u1] * pu) * pv;
	}

	/** Finds out what the points of a batch are: where, which way they face, colour, roughness and metal. */
	void Describe(Batch& batch)
	{
		// Memory is slow, so every step calls what the next one needs.
		const int count = batch.Count;
		for (int i = 0; i < count; ++i)
		{
			__builtin_prefetch(&Facets[batch.Id[i]]);
		}
		for (int i = 0; i < count; ++i)
		{
			for (const uint32_t corner : Facets[batch.Id[i]].Corners)
			{
				__builtin_prefetch(&Corners[corner]);
			}
		}
		for (int i = 0; i < count; ++i)
		{
			const Facet& f = Facets[batch.Id[i]];
			const Run& run = Runs[f.Run];
			const float px = batch.Px[i], py = batch.Py[i];
			const float e0 = std::max(f.A[0] * px + f.B[0] * py + f.C[0], 0.f), e1 = std::max(f.A[1] * px + f.B[1] * py + f.C[1], 0.f), e2 = std::max(f.A[2] * px + f.B[2] * py + f.C[2], 0.f);
			const float distance = 1.f / std::max(e0 + e1 + e2, 1e-9f);
			const Eight a = Load(&Corners[f.Corners[0]]), b = Load(&Corners[f.Corners[1]]), c = Load(&Corners[f.Corners[2]]);
			const Eight place = (a * e0 + b * e1 + c * e2) * distance;
			std::memcpy(batch.Place[i], &place, sizeof(place));
			// Along the picture's u on this triangle, for the bumps. The last number says which way its v goes.
			const Eight one = b - a, two = c - a;
			const float side = one[6] * two[7] - two[6] * one[7] < 0.f ? -1.f : 1.f;
			Eight along = (one * two[7] - two * one[7]) * side;
			along[7] = f.Detail < 0.f ? -side : side;
			along[6] = f.Detail < 0.f ? -1.f : 1.f;
			std::memcpy(batch.Along[i], &along, sizeof(along));
			Batch::Fetch& fetch = batch.Fetches[i];
			fetch.Fine = nullptr;
			if (run.Part->Texture >= 0)
			{
				const Texture& texture = run.Of->Shape->Textures[static_cast<size_t>(run.Part->Texture)];
				const float level = std::min(LevelOf(std::fabs(f.Detail)), static_cast<float>(texture.Levels - 1));
				const int fine = static_cast<int>(level);
				fetch.Part = level - static_cast<float>(fine);
				fetch.Fine = Aim4(texture, fine, place[6], place[7], fetch.FineRight, fetch.FineDown, fetch.FineX, fetch.FineY);
				fetch.Coarse = Aim4(texture, std::min(fine + 1, texture.Levels - 1), place[6], place[7], fetch.CoarseRight, fetch.CoarseDown, fetch.CoarseX, fetch.CoarseY);
			}
		}
		for (int i = 0; i < count; ++i)
		{
			const Run& run = Runs[Facets[batch.Id[i]].Run];
			const Model::Part& part = *run.Part;
			const Batch::Fetch& fetch = batch.Fetches[i];
			Eight texel{1, 1, 1, 1, .5f, .5f, 1, 1};
			if (fetch.Fine)
			{
				const Eight fine = Mix4(fetch.Fine, fetch.FineRight, fetch.FineDown, fetch.FineX, fetch.FineY), coarse = Mix4(fetch.Coarse, fetch.CoarseRight, fetch.CoarseDown, fetch.CoarseX, fetch.CoarseY);
				texel = (fine + (coarse - fine) * fetch.Part) * (1.f / 255.f);
				texel[7] = part.Flags & Model::Masked ? 0.f : texel[7];
			}
			std::memcpy(batch.Texel[i], &texel, sizeof(texel));
			batch.R[i] = part.Color[0] * F(run.Of->Tint.x);
			batch.G[i] = part.Color[1] * F(run.Of->Tint.y);
			batch.B[i] = part.Color[2] * F(run.Of->Tint.z);
			batch.Rough[i] = part.Rough;
			batch.Metal[i] = part.Metal;
		}
		for (int i = 0; i < count; ++i)
		{
			const float *place = batch.Place[i], *along = batch.Along[i], *texel = batch.Texel[i];
			batch.X[i] = place[0];
			batch.Y[i] = place[1];
			batch.Z[i] = place[2];
			const float behind = along[6], length = behind / std::sqrt(place[3] * place[3] + place[4] * place[4] + place[5] * place[5] + 1e-12f), nx = place[3] * length, ny = place[4] * length, nz = place[5] * length;
			batch.Gx[i] = nx;
			batch.Gy[i] = ny;
			batch.Gz[i] = nz;
			const float same = along[0] * nx + along[1] * ny + along[2] * nz, ax = along[0] - nx * same, ay = along[1] - ny * same, az = along[2] - nz * same;
			const float size = 1.f / std::sqrt(ax * ax + ay * ay + az * az + 1e-20f), tx = ax * size, ty = ay * size, tz = az * size, turn = -along[7];
			const float bx = (ny * tz - nz * ty) * turn, by = (nz * tx - nx * tz) * turn, bz = (nx * ty - ny * tx) * turn;
			const float mx = texel[4] * 2.f - 1.f, my = texel[5] * 2.f - 1.f, left = 1.f - mx * mx - my * my, mz = std::sqrt(left > .04f ? left : .04f);
			const float ox = tx * mx + bx * my + nx * mz, oy = ty * mx + by * my + ny * mz, oz = tz * mx + bz * my + nz * mz, two = 1.f / std::sqrt(ox * ox + oy * oy + oz * oz + 1e-12f);
			batch.Nx[i] = ox * two;
			batch.Ny[i] = oy * two;
			batch.Nz[i] = oz * two;
			// From the picture's coded colours to light.
			batch.R[i] *= texel[0] * (texel[0] * (texel[0] * .305306011f + .682171111f) + .012522878f);
			batch.G[i] *= texel[1] * (texel[1] * (texel[1] * .305306011f + .682171111f) + .012522878f);
			batch.B[i] *= texel[2] * (texel[2] * (texel[2] * .305306011f + .682171111f) + .012522878f);
			batch.Rough[i] *= texel[3];
			batch.Hollow[i] = texel[6];
			batch.Metal[i] *= texel[7];
		}
		for (int i = 0; i < count; ++i)
		{
			if (batch.Half[i] >= 0)
			{
				const size_t half = static_cast<size_t>(batch.Half[i]);
				const Vec3 g{batch.Gx[i], batch.Gy[i], batch.Gz[i]};
				HalfDistance[half] = Distance[static_cast<size_t>(batch.Pixel[i])];
				HalfFacing[0][half] = F(Dot(g, RightWay));
				HalfFacing[1][half] = F(Dot(g, UpWay));
				HalfFacing[2][half] = F(Dot(g, Ahead));
			}
		}
	}

	// ---------------------------------------------------------------- light

	static constexpr float LampColor[3] = {3.3f, 3.1f, 2.8f}, SkyColor[3] = {.62f, .70f, .82f}, EarthColor[3] = {.36f, .345f, .32f};

	/**
	 * How much of the lamp reaches a point, 0 to 1. Place and depth are in the lamp's picture, in its points, and the slopes say how the
	 * surface goes on around it. First what stands in the way is looked for: the farther it is off, the softer is its edge.
	 */
	float Reaches(float x, float y, float depth, float slopeX, float slopeY) const
	{
		const auto window = [&](int level, float& px, float& py)
		{
			const float each = 1.f / static_cast<float>(1 << level);
			const float fx = x * each, fy = y * each;
			const int x0 = static_cast<int>(fx), y0 = static_cast<int>(fy);
			px = fx - static_cast<float>(x0);
			py = fy - static_cast<float>(y0);
			return &Shadow[level][static_cast<size_t>(y0 - 3) * static_cast<size_t>(ShadowSize >> level) + static_cast<size_t>(x0 - 3)];
		};
		static constexpr Eight Steps{-3, -2, -1, 0, 1, 2, 3, 4};
		constexpr int Search = ShadowLevels - 1, Wider = 1 << Search;
		float px, py;
		const float* from = window(Search, px, py);
		Eight counts{}, sums{};
		{
			const Eight right = (Steps - px) * (slopeX * static_cast<float>(Wider)) + depth;
			for (int row = 0; row < 8; ++row)
			{
				const Eight over = Load(from + row * (ShadowSize >> Search)) - (right + slopeY * static_cast<float>(Wider) * (Steps[row] - py));
				counts += over > 0.f ? Eight{1, 1, 1, 1, 1, 1, 1, 1} : Eight{};
				sums += over > 0.f ? over : Eight{};
			}
		}
		const float count = Sum(counts), sum = Sum(sums);
		if (count < .5f || count > 63.5f)
		{
			return count < .5f ? 1.f : 0.f;
		}
		const float radius = std::min(std::max((.35f + .05f * sum / count) / F(ShadowStep), 1.6f), 4.f * static_cast<float>(Wider));
		const int level = radius <= 4.f ? 0 : radius <= 8.f ? 1 : 2;
		const float each = static_cast<float>(1 << level), reach = radius / each;
		from = window(level, px, py);
		const Eight off = Steps - px, wide = reach - (off > 0.f ? off : -off), weight = wide > 0.f ? wide : Eight{}, right = off * (slopeX * each) + depth;
		const float across = Sum(weight);
		Eight lit{};
		float all = 0.f;
		for (int row = 0; row < 8; ++row)
		{
			const float w = reach - std::fabs(Steps[row] - py);
			if (w > 0.f)
			{
				lit += Load(from + row * (ShadowSize >> level)) <= right + slopeY * each * (Steps[row] - py) ? weight * w : Eight{};
				all += w;
			}
		}
		return Sum(lit) / (across * all);
	}
	/** The points of the lamp's picture around which it can be asked. */
	static bool Known(float x, float y) { return x > 20.f && y > 20.f && x < ShadowSize - 24.f && y < ShadowSize - 24.f; }

	void ShadeFloor(const float* x, const float* y, const float* fade, const int* empty, int count, float* lit) const
	{
		const float each = F(1.0 / ShadowStep), sx = F(LampSide.x) * each, sy = F(LampSide.y) * each, ux = F(LampUp.x) * each, uy = F(LampUp.y) * each, lowX = F(ShadowLow[0]) * each + .5f, lowY = F(ShadowLow[1]) * each + .5f;
		const float lx = F(ToLamp.x), ly = F(ToLamp.y);
		// The floor is z = 0: from one point of the lamp's picture to the next it comes closer by this much.
		const float slopeX = F(-LampSide.z / ToLamp.z * ShadowStep), slopeY = F(-LampUp.z / ToLamp.z * ShadowStep), margin = 20.f * (std::fabs(slopeX) + std::fabs(slopeY));
		for (int i = 0; i < count; ++i)
		{
			lit[i] = 1.f;
			if (fade[i] <= 0.f || empty[i] == 0)
			{
				continue;
			}
			const float at = x[i] * sx + y[i] * sy - lowX, up = x[i] * ux + y[i] * uy - lowY, depth = x[i] * lx + y[i] * ly;
			if (Known(at, up) && ShadowTop[static_cast<size_t>(static_cast<int>(up) / ShadowBlock * ShadowBlocks + static_cast<int>(at) / ShadowBlock)] > depth - margin)
			{
				lit[i] = Reaches(at, up, depth + .15f, slopeX, slopeY);
			}
		}
	}

	void Shade(Batch& batch) const
	{
		const float each = F(1.0 / ShadowStep), sx = F(LampSide.x), sy = F(LampSide.y), sz = F(LampSide.z), ux = F(LampUp.x), uy = F(LampUp.y), uz = F(LampUp.z), lx = F(ToLamp.x), ly = F(ToLamp.y), lz = F(ToLamp.z);
		const float lowX = F(ShadowLow[0]) * each + .5f, lowY = F(ShadowLow[1]) * each + .5f, step = F(ShadowStep);
		for (int i = 0; i < batch.Count; ++i)
		{
			const float nx = batch.Gx[i], ny = batch.Gy[i], nz = batch.Gz[i], facing = nx * lx + ny * ly + nz * lz;
			if (facing <= -.2f)
			{
				batch.Lit[i] = 0.f;
				continue;
			}
			const float slant = std::sqrt(std::max(1.f - facing * facing, 0.f)), off = .2f + .5f * slant; // away from its own surface
			const float x = batch.X[i] + nx * off, y = batch.Y[i] + ny * off, z = batch.Z[i] + nz * off;
			const float at = (x * sx + y * sy + z * sz) * each - lowX, up = (x * ux + y * uy + z * uz) * each - lowY, depth = x * lx + y * ly + z * lz + .1f;
			if (!Known(at, up) || ShadowTop[static_cast<size_t>(static_cast<int>(up) / ShadowBlock * ShadowBlocks + static_cast<int>(at) / ShadowBlock)] <= depth - 1.f)
			{
				batch.Lit[i] = 1.f;
				continue;
			}
			const float over = -step / std::max(facing, .3f);
			batch.Lit[i] = Reaches(at, up, depth, (nx * sx + ny * sy + nz * sz) * over, (nx * ux + ny * uy + nz * uz) * over);
		}
	}

	void Finish(Batch& batch)
	{
		if (batch.Count == 0)
		{
			return;
		}
		Describe(batch);
		Shade(batch);
		const float ex = F(View.Eye.x), ey = F(View.Eye.y), ez = F(View.Eye.z), lx = F(ToLamp.x), ly = F(ToLamp.y), lz = F(ToLamp.z);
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
				const float direct = (body * .31831f * nl * (1.f - fresnel) * 3.14159265f * .36f + fresnel * gleam) * LampColor[k] * lit;
				const float around = body * (EarthColor[k] + (SkyColor[k] - EarthColor[k]) * up + second) * .62f * hollow + (f0 * scale + bias) * (EarthColor[k] * .8f + (SkyColor[k] * 1.15f - EarthColor[k] * .8f) * high) * shine;
				out[k][i] = direct + around;
				total += direct + around;
				ambient += around;
			}
			soft[i] = ambient / (total + 1e-6f);
		}
		for (int i = 0; i < count; ++i)
		{
			const size_t pixel = static_cast<size_t>(batch.Pixel[i]);
			for (int k = 0; k < 3; ++k)
			{
				Color[k][pixel] += out[k][i] * batch.Share[i];
			}
			Ambient[pixel] += soft[i] * batch.Share[i];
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
		constexpr int Looks = 14;
		constexpr float Reach = 30.f;
		const float focal = F(Scale) * .5f, middleX = static_cast<float>(Wide) * .25f - .25f, middleY = static_cast<float>(High) * .25f - .25f, each = 1.f / focal;
		alignas(64) float turnX[4][Looks][Lanes], turnY[4][Looks][Lanes]; // for each row of four, each look and the pixels side by side
		for (int phase = 0; phase < 4 * Lanes; ++phase)
		{
			for (int k = 0; k < Looks; ++k)
			{
				const double angle = 2.39996323 * k + 2 * Pi * (((phase / Lanes * 4 + phase % 4) * 7) % 16) / 16.0, far = std::sqrt((k + .5) / Looks);
				turnX[phase / Lanes][k][phase % Lanes] = F(std::cos(angle) * far);
				turnY[phase / Lanes][k][phase % Lanes] = F(std::sin(angle) * far);
			}
		}
		Crew.Share((high + 7) / 8, [&](int job, int)
		{
			const float* field = HalfDistance.data();
			for (int y = job * 8; y < std::min(high, job * 8 + 8); ++y)
			{
				for (int left = 0; left < wide; left += Lanes)
				{
					alignas(64) float d[Lanes], px[Lanes], py[Lanes], nx[Lanes], ny[Lanes], nz[Lanes], radius[Lanes], dark[Lanes] = {};
					float nearest = 1e9f;
					const int count = std::min(Lanes, wide - left);
					const size_t at = static_cast<size_t>(y * wide + left);
					for (int i = 0; i < Lanes; ++i)
					{
						const size_t from = at + static_cast<size_t>(std::min(i, count - 1));
						d[i] = field[from];
						nx[i] = HalfFacing[0][from];
						ny[i] = HalfFacing[1][from];
						nz[i] = HalfFacing[2][from];
						nearest = std::min(nearest, d[i]);
					}
					if (nearest > 2500.f)
					{
						std::fill_n(&HalfDark[at], count, 1.f);
						continue;
					}
					for (int i = 0; i < Lanes; ++i)
					{
						px[i] = (static_cast<float>(left) + Count16[i] - middleX) * each * d[i];
						py[i] = (middleY - static_cast<float>(y)) * each * d[i];
						const float r = Reach * focal / d[i];
						radius[i] = r < 3.f ? 3.f : r > 90.f ? 90.f : r;
					}
					const float lastX = static_cast<float>(wide - 1), lastY = static_cast<float>(high - 1);
					for (int k = 0; k < Looks; ++k)
					{
						const float *aside = turnX[y & 3][k], *down = turnY[y & 3][k];
						for (int i = 0; i < Lanes; ++i)
						{
							const float wantX = std::floor(static_cast<float>(left) + Count16[i] + aside[i] * radius[i] + .5f), wantY = std::floor(static_cast<float>(y) + down[i] * radius[i] + .5f);
							const float sx = wantX < 0.f ? 0.f : wantX > lastX ? lastX : wantX, sy = wantY < 0.f ? 0.f : wantY > lastY ? lastY : wantY;
							const float e = field[static_cast<int>(sy) * wide + static_cast<int>(sx)];
							const float qx = (sx - middleX) * each * e - px[i], qy = (middleY - sy) * each * e - py[i], qz = e - d[i], far = qx * qx + qy * qy + qz * qz;
							const float over = qx * nx[i] + qy * ny[i] + qz * nz[i] - .004f * d[i], fade = 1.f - far * (1.f / (Reach * Reach));
							dark[i] += over > 0.f && fade > 0.f ? over * fade / std::sqrt(far + 2.f) : 0.f;
						}
					}
					for (int i = 0; i < count; ++i)
					{
						const float rest = 1.f - dark[i] * (2.1f / Looks);
						HalfDark[at + static_cast<size_t>(i)] = rest > 0.f ? rest : 0.f;
					}
				}
			}
		});
		// Four by four neighbours take the grain out again, unless they belong to something else.
		Crew.Share((high + 7) / 8, [&](int job, int)
		{
			std::vector<float> sum(static_cast<size_t>(wide)), all(static_cast<size_t>(wide));
			for (int y = job * 8; y < std::min(high, job * 8 + 8); ++y)
			{
				std::fill(sum.begin(), sum.end(), 0.f);
				std::fill(all.begin(), all.end(), 0.f);
				const float* own = &HalfDistance[static_cast<size_t>(y * wide)];
				for (int k = 0; k < 16; ++k)
				{
					const int aside = k % 4 - 1, sy = std::min(std::max(y + k / 4 - 1, 0), high - 1), from = std::max(0, -aside), to = std::min(wide, wide - aside);
					const float *dark = &HalfDark[static_cast<size_t>(sy * wide)], *other = &HalfDistance[static_cast<size_t>(sy * wide)];
					float *s = sum.data(), *a = all.data();
					for (int x = from; x < to; ++x)
					{
						const float same = std::fabs(other[x + aside] - own[x]) < .02f * own[x] + 1.f ? 1.f : .02f;
						s[x] += dark[x + aside] * same;
						a[x] += same;
					}
				}
				for (int x = 0; x < wide; ++x)
				{
					HalfSoft[static_cast<size_t>(y * wide + x)] = sum[static_cast<size_t>(x)] / all[static_cast<size_t>(x)];
				}
			}
		});
	}

	// ---------------------------------------------------------------- the picture

	void Develop()
	{
		const int wide = HalfWide(), high = HalfHigh(), across = Wide;
		Crew.Share((High + 7) / 8, [&](int job, int)
		{
			std::vector<float> keep(static_cast<size_t>(Wide));
			std::vector<int> bytes[3];
			for (auto& row : bytes)
			{
				row.resize(static_cast<size_t>(Wide));
			}
			for (int y = job * 8; y < std::min(High, job * 8 + 8); ++y)
			{
				const size_t row = static_cast<size_t>(y) * static_cast<size_t>(Wide);
				const int upper = std::max((y - 1) >> 1, 0), lower = std::min(upper + 1, high - 1);
				const float *near = &Distance[row], *ambient = &Ambient[row];
				const float *softA = &HalfSoft[static_cast<size_t>(upper * wide)], *softB = &HalfSoft[static_cast<size_t>(lower * wide)], *farA = &HalfDistance[static_cast<size_t>(upper * wide)], *farB = &HalfDistance[static_cast<size_t>(lower * wide)];
				float* kept = keep.data();
				// The four nearest of the coarse picture, those at the same distance count most.
				const auto open = [&](int x, int left, int right)
				{
					const float d = near[x], slack = .01f * d;
					const float a = 1.f / (slack + std::fabs(farA[left] - d)), b = 1.f / (slack + std::fabs(farA[right] - d)), c = 1.f / (slack + std::fabs(farB[left] - d)), e = 1.f / (slack + std::fabs(farB[right] - d));
					const float dark = (softA[left] * a + softA[right] * b + softB[left] * c + softB[right] * e) / (a + b + c + e);
					kept[x] = (1.f - (ambient[x] + (1.f - ambient[x]) * .35f) * (1.f - dark)) * .92f;
				};
				for (int x = 0; x < wide - 1; ++x)
				{
					open(2 * x + 1, x, x + 1);
				}
				for (int x = 0; x < wide - 1; ++x)
				{
					open(2 * x + 2, x, x + 1);
				}
				open(0, 0, 0);
				for (int x = 2 * wide - 1; x < across; ++x)
				{
					open(x, wide - 1, wide - 1);
				}
				for (int k = 0; k < 3; ++k)
				{
					const float* color = &Color[k][row];
					int* out = bytes[k].data();
					for (int x = 0; x < across; ++x)
					{
						const float c = color[x] * kept[x], tone = c * (2.51f * c + .03f) / (c * (2.43f * c + .59f) + .14f), flat = tone < 0.f ? 0.f : tone > 1.f ? 1.f : tone;
						const float s1 = std::sqrt(flat), s2 = std::sqrt(s1), s3 = std::sqrt(s2), coded = .585122381f * s1 + .783140355f * s2 - .368262736f * s3;
						out[x] = static_cast<int>((coded < 0.f ? 0.f : coded > 1.f ? 1.f : coded) * 255.f + .5f);
					}
				}
				uint8_t* to = &Picture.Rgb[row * 3];
				const int *r = bytes[0].data(), *g = bytes[1].data(), *b = bytes[2].data();
				for (int x = 0; x < across; ++x)
				{
					to[3 * x] = static_cast<uint8_t>(r[x]);
					to[3 * x + 1] = static_cast<uint8_t>(g[x]);
					to[3 * x + 2] = static_cast<uint8_t>(b[x]);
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
	std::vector<Facet> Facets;
	std::vector<LampFacet> LampFacets;
	int TilesAcross = 0, TilesDown = 0;
	std::vector<std::vector<std::vector<uint32_t>>> Bins, ShadowBins; // for each thread and tile
	std::vector<std::unique_ptr<Tile>> Scratch;
	double Spent[5] = {};
	std::vector<float> Shadow[ShadowLevels], ShadowTop; // the lamp's picture, then every second and fourth point of it, and the highest of each block
	std::vector<char> ShadowDrawn;
	static constexpr int ConcreteSize = 1024, ConcreteLevels = 9;
	std::vector<float> Concrete[ConcreteLevels];
	std::vector<float> Color[3], Ambient, Distance; // for each pixel. Ambient is the share of its light that comes from all around
	std::vector<float> HalfDistance, HalfFacing[3], HalfDark, HalfSoft; // for every second one: distance, normal in the camera's axes, how open it is
	Image Picture;
};
}
