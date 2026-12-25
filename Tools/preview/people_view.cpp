// Films today's guard as the game moves him, one clip for each scene, so that new animation can be judged against it.
//   Tools/preview/build.sh Tools/preview/people_view.cpp /tmp/people_view
//   /tmp/people_view walk /tmp/walk.mp4
//   /tmp/people_view all /tmp/before       every scene into that folder
// Beside each clip come <name>_strip.png, ten pictures a second with their frame numbers, and <name>.csv, where every joint is in
// every frame. A third word "strip" leaves the clip out, which is six times faster.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "Guard.h"
#include "Stage.h"

using namespace Preview;

namespace
{
constexpr int Rate = 60, Wide = 1280, High = 720;

/** Everything a picture needs from one frame. */
struct Moment
{
	ShapeFrame Body, Gun;
	PersonPose Bones;
	GunPose Work;
	Vec3 Velocity, Middle;
	double Aimed = 0.0, Carried = 0.0;
	bool Planted[2] = {};
};

struct Scene
{
	const char* Name;
	const char* Title;
	double Seconds;
	Vec3 FromSide;    // from the guard to the camera
	int CutWide;      // of the picture, for the strip
	/** What he wants at this frame. Frame 0 also holds for the two seconds before the clip. */
	std::function<Guard::Orders(int frame, Guard& guard)> Script;
};

double Seconds(int frame) { return static_cast<double>(frame) / Rate; }
bool Within(int frame, double from, double to) { return Seconds(frame) >= from && Seconds(frame) < to; }

Guard::Orders Calm() { return {}; }

/** An enemy straight ahead: the gun is up, the feet are quick. */
Guard::Orders Fighting()
{
	Guard::Orders orders;
	orders.Aim = orders.GunUp = orders.Alert = true;
	orders.TurnSpeed = 240.0;
	orders.TurnPush = 1500.0;
	orders.Ease = 9.0;
	return orders;
}

/** Along the points of a route as the bots do it: near a point they take the next one, and they already look at the one after it. */
struct Walker
{
	std::vector<Vec3> Route;
	size_t Next = 0;

	void Lead(Guard::Orders& orders, const Guard& guard, double pace)
	{
		const Vec3 feet = guard.Frame().Origin;
		while (Next < Route.size() && Length(Route[Next] - feet) <= 60.0)
		{
			++Next;
		}
		if (Next < Route.size())
		{
			orders.Way = Normalized(Route[Next] - feet) * pace;
			const Vec3 ahead = Route[std::min(Next + 1, Route.size() - 1)] - feet;
			if (Length(ahead) > 80.0)
			{
				Look = std::atan2(ahead.y, ahead.x) * RadToDeg;
			}
		}
		orders.LookYawDeg = Look;
	}

	double Look = 0.0;
};

/** One shot of a rifle from the front, ten metres away and a little to the side, at a point of the standing body. */
void Shot(Guard& guard, const Vec3& standing, const char* what)
{
	const Vec3 at = guard.Frame().Point(guard.Body().TorsoPoint(standing)), from = guard.Frame().Point({1000.0, 90.0, 150.0});
	const TissueTrack track = guard.TakeBullet(from, at - from);
	std::printf("  the shot at the %s %s\n", what, track.Hit ? "hits" : "MISSES");
}

std::vector<Scene> Scenes()
{
	const Vec3 side{0.0, 570.0, 8.0}, front{520.0, 235.0, 25.0};
	std::vector<Scene> all;
	all.push_back({"stand", "stands and aims", 6.0, side, 480, [](int, Guard&) { return Fighting(); }});
	all.push_back({"idle", "stands with the gun ready", 6.0, side, 480, [](int, Guard&) { return Calm(); }});
	all.push_back({"walk", "walks 180 cm/s and stops", 7.5, side, 480, [](int frame, Guard&)
	{
		Guard::Orders orders = Calm();
		orders.Way = {Within(frame, 1.5, 5.5) ? 180.0 / 330.0 : 0.0, 0, 0};
		return orders;
	}});
	all.push_back({"run", "runs 496 cm/s and stops", 6.0, side, 480, [](int frame, Guard&)
	{
		Guard::Orders orders = Calm();
		orders.Way = {Within(frame, 1.0, 4.2) ? .8 : 0.0, 0, 0};
		orders.Sprint = Within(frame, 1.0, 4.2);
		orders.Ease = 9.0;
		orders.TurnSpeed = 140.0;
		orders.TurnPush = 500.0;
		return orders;
	}});
	{
		Walker walker{{{200, 0, 0}, {400, 0, 0}, {400, -200, 0}, {400, -400, 0}, {600, -400, 0}, {800, -400, 0}, {1000, -400, 0}}};
		all.push_back({"turn", "turns 90 degrees left and right, standing and walking", 12.0, side, 480, [walker](int frame, Guard& guard) mutable
		{
			Guard::Orders orders = Calm();
			orders.LookYawDeg = Within(frame, .6, 2.6) ? -90.0 : 0.0;
			if (Seconds(frame) >= 4.8)
			{
				walker.Lead(orders, guard, 180.0 / 330.0);
			}
			return orders;
		}});
	}
	all.push_back({"strafe", "steps left and right with the gun up", 7.0, front, 480, [](int frame, Guard&)
	{
		Guard::Orders orders = Fighting();
		orders.Way = {0, Within(frame, .8, 2.6) ? -.5 : Within(frame, 3.2, 5.0) ? .5 : Within(frame, 5.0, 6.2) ? -.5 : 0.0, 0};
		return orders;
	}});
	all.push_back({"crouch", "crouches, walks low, gets up", 7.5, side, 480, [](int frame, Guard&)
	{
		Guard::Orders orders = Fighting();
		orders.Crouch = Within(frame, 1.0, 6.0);
		orders.Way = {Within(frame, 2.6, 5.0) ? 1.0 : 0.0, 0, 0};
		return orders;
	}});
	for (const int way : {-1, 1})
	{
		all.push_back({way < 0 ? "peek_left" : "peek_right", way < 0 ? "takes the gun in the left hand and leans out left" : "leans out right", 6.0, Vec3{520.0, 60.0, 25.0}, 480, [way](int frame, Guard&)
		{
			Guard::Orders orders = Fighting();
			orders.LeftHanded = way < 0 && Within(frame, .5, 4.6);
			// APeakBot moves its wish for a lean by 140 degrees a second.
			const double out = std::clamp((Seconds(frame) - 1.4) * 140.0, 0.0, 26.0), back = std::clamp((Seconds(frame) - 3.6) * 140.0, 0.0, 26.0);
			orders.LeanDeg = way * (out - back);
			return orders;
		}});
	}
	all.push_back({"fall_leg", "shot in the leg and unconscious", 5.0, side, 800, [](int frame, Guard& guard)
	{
		if (frame == Rate)
		{
			Shot(guard, {3, 11, 62}, "right leg");
			guard.Faint();
		}
		return Fighting();
	}});
	all.push_back({"fall_chest", "shot in the chest", 5.0, side, 800, [](int frame, Guard& guard)
	{
		if (frame == Rate)
		{
			Shot(guard, {0, 7, 131}, "chest");
		}
		return Fighting();
	}});
	all.push_back({"fall_head", "shot in the head", 5.0, side, 800, [](int frame, Guard& guard)
	{
		if (frame == Rate)
		{
			Shot(guard, {2, 0, 168}, "head");
		}
		return Fighting();
	}});
	all.push_back({"sit_leg", "shot in the leg, sits down and fights on", 5.0, side, 800, [](int frame, Guard& guard)
	{
		if (frame == Rate)
		{
			Shot(guard, {3, 11, 62}, "right leg");
		}
		return Fighting();
	}});
	all.push_back({"fall_run", "shot in the chest while he runs", 5.0, side, 800, [](int frame, Guard& guard)
	{
		if (frame == Rate + 30)
		{
			Shot(guard, {0, 7, 131}, "chest");
		}
		Guard::Orders orders = Calm();
		orders.Way = {.8, 0, 0};
		orders.Sprint = true;
		orders.Ease = 9.0;
		return orders;
	}});
	return all;
}

std::vector<Moment> Play(const Scene& scene)
{
	Guard guard(WeaponId::M4A1, 0, 3);
	const int frames = static_cast<int>(scene.Seconds * Rate);
	std::vector<Moment> out;
	const auto script = scene.Script; // a walker in it begins anew
	Vec3 start;
	for (int frame = -2 * Rate; frame < frames; ++frame)
	{
		guard.Step(script(std::max(frame, 0), guard), 1.0 / Rate);
		if (frame < 0)
		{
			continue;
		}
		Moment now;
		now.Body = guard.Frame();
		now.Gun = guard.GunAt();
		now.Bones = guard.Drawn();
		now.Work = guard.Gunwork();
		now.Velocity = guard.Velocity();
		now.Aimed = guard.Aimed();
		now.Carried = guard.Carried();
		for (int foot = 0; foot < 2; ++foot)
		{
			now.Planted[foot] = guard.Legs().FootPlanted(foot);
		}
		const auto at = [&](int bone) { return now.Body.Point(now.Bones[static_cast<size_t>(bone)].At.Origin); };
		now.Middle = (at(PersonBones::Hips) * 2.0 + at(PersonBones::Head) + at(PersonBones::Of(PersonBones::Foot, 0)) * .5 + at(PersonBones::Of(PersonBones::Foot, 1)) * .5) * .25;
		out.push_back(now);
	}
	return out;
}

/** The camera goes along without the jolts of the body: a mean over the frames around this one, before and after it alike. */
Vec3 Middle(const std::vector<Moment>& moments, int frame)
{
	constexpr double Width = .22 * Rate;
	Vec3 sum;
	double weights = 0.0;
	for (int k = -40; k <= 40; ++k)
	{
		const int at = std::clamp(frame + k, 0, static_cast<int>(moments.size()) - 1);
		const double weight = std::exp(-.5 * (k / Width) * (k / Width));
		sum += moments[static_cast<size_t>(at)].Middle * weight;
		weights += weight;
	}
	sum = sum * (1.0 / weights);
	return {sum.x, sum.y, 0.0};
}

/** The points of the boots' soles in the frame of their bones, to measure how they stand and slide. */
std::vector<Vec3> Sole(int side)
{
	const Model crew = LoadModel("People/Crew");
	const std::string name = PersonBones::Name(PersonBones::Of(PersonBones::Foot, side));
	const size_t bone = static_cast<size_t>(std::find(crew.Bones.begin(), crew.Bones.end(), name) - crew.Bones.begin());
	std::vector<Vec3> out;
	for (size_t v = 0; v < static_cast<size_t>(crew.Vertices()); ++v)
	{
		const float* p = &crew.Points[v * 3];
		if (p[2] < 1.2f && crew.Joints[v * 4] == bone)
		{
			const auto& m = crew.Inverse[bone];
			const auto row = [&](size_t r) { return static_cast<double>(m[r * 4] * p[0] + m[r * 4 + 1] * p[1] + m[r * 4 + 2] * p[2] + m[r * 4 + 3]); };
			out.push_back({row(0), row(1), row(2)});
		}
	}
	return out;
}

/** Every joint in every frame, in the world. For each foot how low its sole is, and how far it slid since the frame before. */
void Measure(const std::vector<Moment>& moments, const std::string& path)
{
	static const std::vector<Vec3> soles[2] = {Sole(0), Sole(1)};
	std::FILE* table = std::fopen(path.c_str(), "w");
	std::fprintf(table, "frame,speed,aimed,carried,yaw,leftPlanted,rightPlanted,leftLow,rightLow,leftSlide,rightSlide,leftHeel,leftToe,rightHeel,rightToe");
	std::vector<int> joints{PersonBones::Hips, PersonBones::Torso, PersonBones::Neck, PersonBones::Head};
	for (int side = 0; side < 2; ++side)
	{
		for (const PersonBones::SideBone bone : {PersonBones::UpperArm, PersonBones::Forearm, PersonBones::Hand, PersonBones::Thigh, PersonBones::Shin, PersonBones::Foot})
		{
			joints.push_back(PersonBones::Of(bone, side));
		}
	}
	for (const int joint : joints)
	{
		const char* name = PersonBones::Name(joint);
		std::fprintf(table, ",%s.x,%s.y,%s.z", name, name, name);
	}
	for (const char* name : {"Body", "Hips.X", "Hips.Y", "Hips.Z", "Torso.X", "Torso.Y", "Torso.Z", "Head.X", "Head.Z", "Gun", "Gun.X", "Gun.Y"})
	{
		std::fprintf(table, ",%s.x,%s.y,%s.z", name, name, name);
	}
	std::fprintf(table, "\n");
	std::vector<Vec3> before[2];
	for (size_t frame = 0; frame < moments.size(); ++frame)
	{
		const Moment& now = moments[frame];
		double low[2], slide[2], heel[2], toe[2];
		for (int side = 0; side < 2; ++side)
		{
			const PersonBone& bone = now.Bones[static_cast<size_t>(PersonBones::Of(PersonBones::Foot, side))];
			std::vector<Vec3> points;
			low[side] = 1e9;
			heel[side] = toe[side] = 1e9;
			slide[side] = 1e9;
			for (size_t k = 0; k < soles[side].size(); ++k)
			{
				const Vec3 point = now.Body.Point(bone.At.Point(soles[side][k]));
				points.push_back(point);
				low[side] = std::min(low[side], point.z);
				(soles[side][k].x < 0.0 ? heel : toe)[side] = std::min((soles[side][k].x < 0.0 ? heel : toe)[side], point.z);
				// Of all points that touch the floor the calmest one tells: a foot that rolls has one that does not move.
				if (!before[side].empty() && point.z < 1.0 && before[side][k].z < 1.0)
				{
					slide[side] = std::min(slide[side], std::hypot(point.x - before[side][k].x, point.y - before[side][k].y));
				}
			}
			slide[side] = slide[side] > 1e8 ? 0.0 : slide[side];
			before[side] = points;
		}
		std::fprintf(table, "%zu,%.2f,%.3f,%.3f,%.2f,%d,%d,%.2f,%.2f,%.3f,%.3f,%.2f,%.2f,%.2f,%.2f", frame, std::hypot(now.Velocity.x, now.Velocity.y), now.Aimed, now.Carried,
			std::atan2(now.Body.X.y, now.Body.X.x) * RadToDeg, now.Planted[0], now.Planted[1], low[0], low[1], slide[0], slide[1], heel[0], toe[0], heel[1], toe[1]);
		const auto put = [&](const Vec3& v) { std::fprintf(table, ",%.3f,%.3f,%.3f", v.x, v.y, v.z); };
		for (const int joint : joints)
		{
			put(now.Body.Point(now.Bones[static_cast<size_t>(joint)].At.Origin));
		}
		put(now.Body.Origin);
		const auto axes = [&](int joint) { return now.Bones[static_cast<size_t>(joint)].At; };
		for (const int joint : {static_cast<int>(PersonBones::Hips), static_cast<int>(PersonBones::Torso)})
		{
			put(now.Body.Turn(axes(joint).X));
			put(now.Body.Turn(axes(joint).Y));
			put(now.Body.Turn(axes(joint).Z));
		}
		put(now.Body.Turn(axes(PersonBones::Head).X));
		put(now.Body.Turn(axes(PersonBones::Head).Z));
		put(now.Gun.Origin);
		put(now.Gun.X);
		put(now.Gun.Y);
		std::fprintf(table, "\n");
	}
	std::fclose(table);
}

void Shoot(Stage& stage, int crew, int rifle, const Scene& scene, const std::string& mp4, bool onlyStrip)
{
	std::printf("%s\n", scene.Name);
	const std::vector<Moment> moments = Play(scene);
	const std::string base = std::filesystem::path(mp4).replace_extension("").string();
	Measure(moments, base + ".csv");
	std::unique_ptr<Film> film;
	if (!onlyStrip)
	{
		film = std::make_unique<Film>(mp4, Wide, High, Rate);
	}
	std::vector<Image> strip;
	for (int frame = 0; frame < static_cast<int>(moments.size()); ++frame)
	{
		const bool inStrip = frame % (Rate / 10) == 0;
		if (onlyStrip && !inStrip)
		{
			continue;
		}
		const Moment& now = moments[static_cast<size_t>(frame)];
		const Vec3 middle = Middle(moments, frame);
		Camera camera;
		camera.At = middle + Vec3{0, 0, 92};
		camera.Eye = camera.At + scene.FromSide;
		stage.Begin();
		stage.Look(camera);
		stage.DrawPerson(crew, now.Body, now.Bones);
		stage.DrawGun(rifle, now.Gun, now.Work);
		Image picture = stage.End();
		if (inStrip)
		{
			strip.push_back(Smaller(Cut(picture, (Wide - scene.CutWide) / 2, 0, scene.CutWide, High), 2));
			WriteOn(strip.back(), 6, 6, std::to_string(frame));
		}
		if (film)
		{
			char words[160];
			WriteOn(picture, 16, 16, "preview, not the game", 2);
			std::snprintf(words, sizeof(words), "%s", scene.Title);
			WriteOn(picture, 16, 38, words, 2);
			std::snprintf(words, sizeof(words), "frame %d   %.0f cm/s", frame, std::hypot(now.Velocity.x, now.Velocity.y));
			WriteOn(picture, 16, High - 30, words, 2);
			film->Add(picture);
		}
	}
	WriteOn(strip.front(), 6, strip.front().Height - 20, "preview, not the game", 1);
	SaveStrip(base + "_strip.png", strip, scene.CutWide > 500 ? 8 : 10);
}
}

int main(int count, char** words)
{
	const std::vector<Scene> scenes = Scenes();
	if (count < 3)
	{
		std::printf("people_view SCENE FILE.mp4 [strip], or people_view all FOLDER [strip]. Scenes:");
		for (const Scene& scene : scenes)
		{
			std::printf(" %s", scene.Name);
		}
		std::printf("\n");
		return 1;
	}
	const bool all = std::strcmp(words[1], "all") == 0, onlyStrip = count > 3 && std::strcmp(words[3], "strip") == 0;
	Stage stage(Wide, High);
	const int crew = stage.Person("Crew"), rifle = stage.Gun(WeaponId::M4A1);
	bool found = false;
	if (all)
	{
		std::filesystem::create_directories(words[2]);
	}
	for (const Scene& scene : scenes)
	{
		if (all || std::strcmp(words[1], scene.Name) == 0)
		{
			found = true;
			Shoot(stage, crew, rifle, scene, all ? std::string(words[2]) + "/" + scene.Name + ".mp4" : words[2], onlyStrip);
		}
	}
	return found ? 0 : 1;
}
