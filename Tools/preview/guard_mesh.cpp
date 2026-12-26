// Guards as the game draws them, for the pictures of Tools/preview/city/draw.py, which compiles and calls this by itself:
//
//     guard_mesh OUT EYE_X EYE_Y EYE_Z  X Y YAW POSE  [X Y YAW POSE ...]
//
// Each one stands on the floor below the height of the eye and moves for two seconds as Guard.h has him. Then the corners of
// his body and his gun, already moved by their bones, go to OUT in the axes and centimetres of the game: for every mesh
//
//     char name[64]                        as in the manifests: "People/SoldierBlack", "Weapons/M4A1"
//     float at[3], fill                    where the points are measured from; FillLight of Tactics.h, which APeakCharacter::UpdateFill gives him
//     uint32 corners, triangles, parts
//     {char material[64]; uint32 count;}   of each part, in triangles, one part after the other
//     float points[corners][3], normals[corners][3], uv[corners][2]
//     uint32 triangles[triangles][3]
//
// YAW is in degrees from east towards south, or "eye" for somebody who looks at the eye. POSE is one of Poses below.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "Guard.h"
#include "Lamps.h"
#include "Models.h"

using namespace Preview;

namespace
{
constexpr double Rate = 60.0, Settles = 2.0;

struct Pose
{
	const char* Name;
	bool Fights;    // the gun is up and he aims
	double LeanDeg; // positive to the right. To the left he has the gun in the left hand, as guards do at left corners
	double Speed;   // cm/s, straight on
};
constexpr Pose Poses[] = {
	{"aim", true, 0.0, 0.0},
	{"carry", false, 0.0, 0.0},
	{"walk", false, 0.0, 180.0},
	{"leanleft", true, -26.0, 0.0},
	{"leanright", true, 26.0, 0.0},
};

const Pose* PoseCalled(const char* name)
{
	for (const Pose& pose : Poses)
	{
		if (std::strcmp(name, pose.Name) == 0)
		{
			return &pose;
		}
	}
	return nullptr;
}

/** The highest thing to stand on under this point. Furniture does not count. */
double FloorUnder(const CityLayout& city, const Vec3& from)
{
	double best = -1e9;
	for (const Block& b : city.Blocks)
	{
		if (b.When == Moment::Before || b.Prop >= 0 || b.Box.Z.z < 0.7)
		{
			continue;
		}
		const Vec3 top = b.Box.Origin + b.Box.Z * b.Half.z, away = from - top;
		const double z = top.z - (away.x * b.Box.Z.x + away.y * b.Box.Z.y) / b.Box.Z.z;
		const Vec3 on = Vec3{from.x, from.y, z} - top;
		if (z < from.z && z > best && std::fabs(Dot(on, b.Box.X)) <= b.Half.x && std::fabs(Dot(on, b.Box.Y)) <= b.Half.y && std::min(b.Half.x, b.Half.y) > 12.0)
		{
			best = z;
		}
	}
	return best;
}

/** From the mesh as it was modelled to the world, row by row. */
using Move = std::array<double, 12>;

Move MoveOf(const ShapeFrame& frame, double stretch, const std::array<float, 12>& bind)
{
	const Vec3 columns[4] = {frame.X, frame.Y, frame.Z * stretch, frame.Origin};
	Move move;
	for (size_t c = 0; c < 4; ++c)
	{
		const Vec3 sum = columns[0] * bind[c] + columns[1] * bind[4 + c] + columns[2] * bind[8 + c] + (c == 3 ? columns[3] : Vec3{});
		move[c] = sum.x;
		move[4 + c] = sum.y;
		move[8 + c] = sum.z;
	}
	return move;
}

/** Somebody who was moved at the origin of the world, and where he belongs. */
struct Figure
{
	const Guard& Man;
	Vec3 At;
	double Fill;
};

void Write(std::FILE* out, const char* name, const Figure& figure, const Model& model, const std::vector<Move>& moves)
{
	const auto text = [out](const std::string& what)
	{
		char room[64] = {};
		std::snprintf(room, sizeof(room), "%s", what.c_str());
		std::fwrite(room, 1, sizeof(room), out);
	};
	const auto whole = [out](size_t number)
	{
		const uint32_t value = static_cast<uint32_t>(number);
		std::fwrite(&value, 4, 1, out);
	};
	const auto numbers = [out](const std::vector<float>& list) { std::fwrite(list.data(), 4, list.size(), out); };
	const size_t corners = static_cast<size_t>(model.Vertices());
	std::vector<float> points(corners * 3), normals(corners * 3);
	for (size_t v = 0; v < corners; ++v)
	{
		Move move{};
		for (size_t n = 0; n < 4; ++n)
		{
			for (size_t k = 0; k < move.size(); ++k)
			{
				move[k] += model.Weights[v * 4 + n] * moves[model.Joints[v * 4 + n]][k];
			}
		}
		const float *p = &model.Points[v * 3], *way = &model.Normals[v * 3];
		const auto turned = [&](size_t row, const float* a) { return move[row * 4] * a[0] + move[row * 4 + 1] * a[1] + move[row * 4 + 2] * a[2]; };
		const Vec3 normal = Normalized({turned(0, way), turned(1, way), turned(2, way)});
		const double outside[3] = {normal.x, normal.y, normal.z};
		for (size_t row = 0; row < 3; ++row)
		{
			points[v * 3 + row] = static_cast<float>(turned(row, p) + move[row * 4 + 3]);
			normals[v * 3 + row] = static_cast<float>(outside[row]);
		}
	}
	text(name);
	numbers({static_cast<float>(figure.At.x), static_cast<float>(figure.At.y), static_cast<float>(figure.At.z), static_cast<float>(figure.Fill)});
	whole(corners);
	whole(model.Triangles.size() / 3);
	whole(model.Parts.size());
	for (const Model::Part& part : model.Parts)
	{
		text(part.Name);
		whole(static_cast<size_t>(part.Count));
	}
	numbers(points);
	numbers(normals);
	numbers(model.Uv);
	std::fwrite(model.Triangles.data(), 4, model.Triangles.size(), out);
}

void WriteBody(std::FILE* out, const char* name, const Figure& figure, const Model& crew)
{
	std::vector<Move> moves;
	for (size_t bone = 0; bone < crew.Bones.size(); ++bone)
	{
		int ours = 0;
		while (ours < PersonBones::Count && crew.Bones[bone] != PersonBones::Name(ours))
		{
			++ours;
		}
		const PersonBone& at = figure.Man.Drawn()[static_cast<size_t>(ours < PersonBones::Count ? ours : static_cast<int>(PersonBones::Torso))];
		moves.push_back(MoveOf(figure.Man.Frame().Inside(at.At), at.Stretch, crew.Inverse[bone]));
	}
	Write(out, name, figure, crew, moves);
}

/** Every moving part is a bone of its own. */
void WriteGun(std::FILE* out, const Figure& figure, Model gun)
{
	for (const Model::Part& part : gun.Parts)
	{
		for (int index = part.From * 3; index < (part.From + part.Count) * 3; ++index)
		{
			gun.Joints[gun.Triangles[static_cast<size_t>(index)] * 4] = static_cast<uint8_t>(part.Moves);
		}
	}
	std::vector<Move> moves;
	for (const ShapeFrame& part : figure.Man.Gunwork().Parts)
	{
		moves.push_back(MoveOf(figure.Man.GunAt().Inside(part), 1.0, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}));
	}
	Write(out, GetWeaponRig(figure.Man.Weapon()).Asset, figure, gun, moves);
}
}

int main(int count, char** words)
{
	if (count < 9 || (count - 5) % 4 != 0)
	{
		std::fprintf(stderr, "guard_mesh OUT EYE_X EYE_Y EYE_Z  X Y YAW|eye POSE  [X Y YAW POSE ...]\n");
		return 1;
	}
	const Vec3 eye{std::atof(words[2]), std::atof(words[3]), std::atof(words[4])};
	const CityLayout city;
	LightField light;
	light.Build(city);
	// The darkest first, whom one has to make out in a dark room before all others.
	static constexpr const char* Looks[] = {"People/SoldierBlack", "People/SoldierOlive", "People/SoldierGrey", "People/SoldierTan", "People/SoldierBrown"};
	const Model rifle = LoadModel(GetWeaponRig(WeaponId::M4A1).Asset);
	std::FILE* out = std::fopen(words[1], "wb");
	if (!out)
	{
		std::fprintf(stderr, "%s cannot be written\n", words[1]);
		return 1;
	}
	for (int at = 5, number = 0; at < count; at += 4, ++number)
	{
		const Pose* pose = PoseCalled(words[at + 3]);
		if (!pose)
		{
			std::fprintf(stderr, "no pose is called %s\n", words[at + 3]);
			return 1;
		}
		Vec3 feet{std::atof(words[at]), std::atof(words[at + 1]), eye.z};
		feet.z = FloorUnder(city, feet);
		const Vec3 way = eye - (feet + Vec3{0, 0, 165.0});
		const bool atEye = std::strcmp(words[at + 2], "eye") == 0;

		// The crew has three looks, PeakShapes::LooksOf. Under their masks only the height is left of them.
		Guard guard(WeaponId::M4A1, number % 3, static_cast<unsigned>(number + 1));
		Guard::Orders orders;
		orders.LookYawDeg = atEye ? std::atan2(way.y, way.x) * RadToDeg : std::atof(words[at + 2]);
		orders.LookPitchDeg = atEye ? std::atan2(way.z, std::hypot(way.x, way.y)) * RadToDeg : 0.0;
		orders.Aim = orders.GunUp = pose->Fights;
		orders.LeanDeg = pose->LeanDeg;
		orders.LeftHanded = pose->LeanDeg < 0.0;
		const double yaw = orders.LookYawDeg * DegToRad;
		const Vec3 ahead{std::cos(yaw), std::sin(yaw), 0.0};
		orders.Way = ahead * (pose->Speed / 330.0);
		guard.Put({}, orders.LookYawDeg);
		for (int step = 0; step < static_cast<int>(Settles * Rate); ++step)
		{
			guard.Step(orders, 1.0 / Rate);
		}
		// He may have walked away from there.
		const Vec3 shift = feet - guard.Frame().Origin, chest = shift + guard.Frame().Point(guard.Body().TorsoPoint({0.0, 0.0, 130.0}));
		const double lit = light.At(chest), far = Length(chest - eye);
		const Figure figure{guard, shift, FillLight(lit, far) * RealRoomFill};
		std::printf("guard %d, %s: on the floor at %.0f %.0f %.0f, %.1f m from the eye. The rules call the light there %.2f, so his fill is %.3f\n", number + 1, pose->Name, feet.x, feet.y, feet.z, far * 0.01, lit, figure.Fill);
		const char* look = Looks[number % 5];
		WriteBody(out, look, figure, LoadModel(look));
		WriteGun(out, figure, rifle);
	}
	return std::fclose(out) == 0 ? 0 : 1;
}
