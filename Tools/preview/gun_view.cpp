// Draws what the player sees of their own gun, picture by picture, with the rules and shapes of the game but without Unreal:
//   g++ -std=c++20 -O2 -I Source/Peak/Core Tools/preview/gun_view.cpp -o gun_view
//   gun_view shot 0 OUT.ppm        one shot of gun 0 (M4A1, AKM, MP5A3, Glock 17, 870), aimed, 12 pictures at 60 a second
//   gun_view burst 1 OUT.ppm       the same from the hip, trigger held
//   gun_view reload 3 OUT.ppm      an empty reload in 12 pictures
//   gun_view switch 2 OUT.ppm      from the Glock to gun 2
//   gun_view aim 0 OUT.ppm         up to the sights
// Bare shapes, a plain room and one lamp. It shows timing, places and sizes, not how the game looks.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "ShotKick.h"

using namespace PeakCore;

namespace
{
constexpr int W = 480, H = 270, Across = 6, Down = 2;

struct Picture
{
	std::vector<Vec3> Pixels = std::vector<Vec3>(W * H);
	std::vector<double> Depth = std::vector<double>(W * H, 1e9);
};

struct Lens
{
	double Fov = 90.0;
	double Scale() const { return W / 2.0 / std::tan(Fov * DegToRad / 2); }
};

struct Lamp
{
	Vec3 At;
	double Bright = 0.0;
};

Vec3 ColorOf(int slot, bool hand)
{
	if (hand)
	{
		return {.30, .25, .17};
	}
	static const Vec3 Colors[] = {{.045, .045, .05}, {.22, .22, .23}, {.26, .13, .06}, {.06, .06, .058}, {.7, .7, .62}, {.62, .42, .14}, {.45, .06, .04}, {.01, .01, .01}};
	return Colors[std::min(slot, 7)];
}

void Draw(Picture& out, const Lens& lens, const ShapeMesh& mesh, const ShapeFrame& at, const Lamp& flash, bool hand = false)
{
	const double f = lens.Scale();
	std::vector<Vec3> points, normals;
	for (const ShapeVertex& v : mesh.Vertices)
	{
		points.push_back(at.Point(v.At));
		normals.push_back(at.Turn(v.Normal));
	}
	for (const ShapeSection& section : mesh.Sections)
	{
		const Vec3 color = ColorOf(section.Slot, hand);
		for (size_t i = 0; i + 2 < section.Indices.size(); i += 3)
		{
			const size_t k[3] = {static_cast<size_t>(section.Indices[i]), static_cast<size_t>(section.Indices[i + 1]), static_cast<size_t>(section.Indices[i + 2])};
			double x[3], y[3];
			bool behind = false;
			for (int c = 0; c < 3; ++c)
			{
				const Vec3& p = points[k[c]];
				behind = behind || p.x < 4.0;
				x[c] = W / 2.0 + f * p.y / p.x;
				y[c] = H / 2.0 - f * p.z / p.x;
			}
			const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
			if (behind || std::fabs(area) < 1e-9)
			{
				continue;
			}
			const int x0 = std::max(0, static_cast<int>(std::floor(std::min({x[0], x[1], x[2]})))), x1 = std::min(W - 1, static_cast<int>(std::ceil(std::max({x[0], x[1], x[2]}))));
			const int y0 = std::max(0, static_cast<int>(std::floor(std::min({y[0], y[1], y[2]})))), y1 = std::min(H - 1, static_cast<int>(std::ceil(std::max({y[0], y[1], y[2]}))));
			for (int py = y0; py <= y1; ++py)
			{
				for (int px = x0; px <= x1; ++px)
				{
					const double u = ((x[1] - px) * (y[2] - py) - (x[2] - px) * (y[1] - py)) / area, v = ((x[2] - px) * (y[0] - py) - (x[0] - px) * (y[2] - py)) / area, w = 1.0 - u - v;
					if (u < 0 || v < 0 || w < 0)
					{
						continue;
					}
					const double depth = 1.0 / (u / points[k[0]].x + v / points[k[1]].x + w / points[k[2]].x);
					const size_t pixel = static_cast<size_t>(py * W + px);
					if (depth >= out.Depth[pixel])
					{
						continue;
					}
					out.Depth[pixel] = depth;
					Vec3 n = Normalized(normals[k[0]] * u + normals[k[1]] * v + normals[k[2]] * w);
					const Vec3 p = points[k[0]] * u + points[k[1]] * v + points[k[2]] * w;
					n = Dot(n, p) > 0 ? -n : n;
					const Vec3 sun = Normalized(Vec3{-.4, -.5, .8});
					const Vec3 way = flash.At - p;
					const double lit = .35 + .9 * std::max(Dot(n, sun), 0.0), gleam = std::pow(std::max(Dot(n, Normalized(sun - Normalized(p))), 0.0), 40.0) * .25;
					const double burst = flash.Bright * std::max(Dot(n, Normalized(way)), 0.0) * 900.0 / (Dot(way, way) + 150.0);
					out.Pixels[pixel] = color * lit + Vec3{gleam, gleam, gleam} + Vec3{color.x + .02, color.y + .015, color.z + .01} * burst;
				}
			}
		}
	}
}

/** A room 9 m deep with panels on its walls and somebody at the end of it, for the eye to hold on to. */
void Room(Picture& out, const Lens& lens, const ShapeFrame& view, const Lamp& flash)
{
	const double f = lens.Scale();
	for (int py = 0; py < H; ++py)
	{
		for (int px = 0; px < W; ++px)
		{
			const Vec3 way = Normalized(view.Turn({1.0, (px - W / 2.0) / f, (H / 2.0 - py) / f}));
			double t = 900.0 / std::max(way.x, 1e-3);
			Vec3 color{.34, .34, .32}, normal{-1, 0, 0};
			const auto plane = [&](double d, const Vec3& c, const Vec3& n) { if (d > 0 && d < t) { t = d; color = c; normal = n; } };
			plane(-162.0 / way.z, {.13, .12, .11}, {0, 0, 1});
			plane(120.0 / way.z, {.30, .30, .30}, {0, 0, -1});
			plane(-260.0 / way.y, {.31, .30, .27}, {0, 1, 0});
			plane(260.0 / way.y, {.31, .30, .27}, {0, -1, 0});
			const Vec3 p = way * t;
			const double a = normal.z != 0 ? p.x : normal.y != 0 ? p.x : p.y, b = normal.z != 0 ? p.y : p.z;
			const auto line = [](double v, double each) { const double r = std::fabs(std::remainder(v, each)); return r < 1.6; };
			color = color * (line(a, 130) || line(b + 30, 95) ? .55 : 1.0);
			if (normal.x < 0)
			{
				const double y = p.y + 20.0, z = p.z + 162.0;
				const bool body = std::hypot(y / 11, (z - 168) / 13) < 1 || (std::fabs(y) < 23 && z > 95 && z < 150) || (std::fabs(std::fabs(y) - 11) < 8 && z < 96);
				color = body ? Vec3{.07, .075, .06} : color;
			}
			const Vec3 light = flash.At, to = view.Turn(light) - p;
			const double burst = flash.Bright * std::max(Dot(normal, Normalized(to)), 0.0) * 38000.0 / (Dot(to, to) + 4000.0);
			out.Pixels[static_cast<size_t>(py * W + px)] = color * (.42 + .3 / (1.0 + t / 500.0)) + Vec3{color.x * 1.0, color.y * .72, color.z * .45} * burst;
		}
	}
}

/** M_Flash of init_unreal.py, looking into the muzzle, only roughly. */
void Flame(Picture& out, const Lens& lens, const Vec3& at, double wide, double turn, int petals)
{
	const double f = lens.Scale(), x = W / 2.0 + f * at.y / at.x, y = H / 2.0 - f * at.z / at.x, half = f * wide / 2 / at.x;
	for (int py = 0; py < H; ++py)
	{
		for (int px = 0; px < W; ++px)
		{
			const double u = (px - x) / half, v = (py - y) / half, r = std::hypot(u, v);
			if (r >= 1.0)
			{
				continue;
			}
			const double around = (std::atan2(v, u) + turn) / (2 * Pi) * petals, which = std::floor(around), part = around - which - .5;
			const double reach = .45 + .5 * std::fabs(std::sin(which * 7.3 + turn * 5)), petal = Clamp(((.30 - .24 * std::min(r / reach, 1.0)) - std::fabs(part)) * 5.0, 0.0, 1.0) * (1 - Ramp(r, reach * .35, reach));
			const double heat = petal * (.25 + .75 * std::exp(-r * 4)) + std::exp(-r * r * 60) * 1.3 + .07 * std::exp(-r * r * 6);
			Vec3& pixel = out.Pixels[static_cast<size_t>(py * W + px)];
			if (out.Depth[static_cast<size_t>(py * W + px)] > at.x - 3.0)
			{
				pixel += Vec3{1.2, .30 + .6 * heat, .05 + .35 * heat} * (heat * 3.0);
			}
		}
	}
}

struct FlyCase
{
	Vec3 At, Speed, Spin;
	double Age = 0.0;
};
}

int main(int count, char** given)
{
	if (count < 4)
	{
		std::puts("gun_view shot|burst|reload|switch|aim GUN OUT.ppm");
		return 1;
	}
	const char* what = given[1];
	const WeaponId id = static_cast<WeaponId>(std::atoi(given[2]));
	const bool shot = !std::strcmp(what, "shot"), burst = !std::strcmp(what, "burst"), reload = !std::strcmp(what, "reload"), change = !std::strcmp(what, "switch"), aim = !std::strcmp(what, "aim");
	const WeaponId from = change && id != WeaponId::Glock17 ? WeaponId::Glock17 : change ? WeaponId::M4A1 : id;
	WeaponAction gun;
	gun.Equip(id);
	WeaponMotion motion;
	motion.Hold(from);
	ShotKick kick;
	Random dice(11);
	GunInput in;
	in.Wanted = from;
	in.AimAlpha = shot ? 1.0 : 0.0;
	in.Ammo = gun.Ammo();
	double controlYaw = 0.0, controlPitch = 0.0;
	const double dt = 1.0 / 60;
	std::vector<FlyCase> cases;
	const auto step = [&](bool trigger)
	{
		const ShotKick::Turn turn = kick.Update(dt);
		controlYaw += turn.Yaw;
		controlPitch += turn.Pitch;
		in.Shots = reload && !trigger ? gun.Update(dt, false, 1.0) : gun.Update(dt, trigger, 1.0);
		in.Trigger = trigger;
		in.Ammo = gun.Ammo();
		in.Reloading = gun.Reloading();
		in.Chambering = gun.Chambering();
		in.ReloadShare = gun.ReloadShare();
		motion.Update(in, dt);
		for (FlyCase& c : cases)
		{
			c.At += c.Speed * dt;
			c.Speed.z -= 981 * dt;
			c.Age += dt;
		}
		for (const FlyingCase& c : motion.Pose().Cases)
		{
			cases.push_back({motion.Pose().Gun.Point(c.At), motion.Pose().Gun.Turn(c.Velocity), c.SpinDeg});
		}
	};
	for (int i = 0; i < 40; ++i)
	{
		step(false);
	}
	double seconds = 11 * dt;
	if (reload)
	{
		while (gun.Ammo() > 0)
		{
			step(true);
			step(false);
		}
		for (int i = 0; i < 60; ++i)
		{
			step(false);
		}
		cases.clear();
		gun.StartReload();
		seconds = GetWeapon(id).ReloadSeconds;
	}
	in.Wanted = id;
	seconds = change ? WorksOf(from).DrawSeconds * .5 + WorksOf(id).DrawSeconds + .1 : aim ? GetWeapon(id).AdsSeconds + .15 : seconds;
	if (!burst && !shot)
	{
		kick = ShotKick();
		controlYaw = controlPitch = 0.0;
	}

	std::vector<Vec3> sheet(static_cast<size_t>(W * Across * H * Down));
	const auto model = [](WeaponId g) { return MakeGunModel(g); };
	auto parts = model(from);
	WeaponId loaded = from;
	ShapeMesh left = MakeBodyModel(BodyPiece::LeftHand, Attire::Player, HoldOf(from, true).Shape), right = MakeBodyModel(BodyPiece::RightHand, Attire::Player, HoldOf(from, false).Shape);
	ShapeMesh around = MakeMagazineHand(from, Attire::Player), open = MakeBodyModel(BodyPiece::LeftHand, Attire::Player, HandShape::Relaxed), brass = MakeCartridgeModel(from, true);
	const int frames = static_cast<int>(std::lround(seconds / dt));
	int drawn = 0;
	for (int frame = 0; frame <= frames && drawn < Across * Down; ++frame)
	{
		in.AimAlpha = aim ? std::min(1.0, frame * dt / GetWeapon(id).AdsSeconds) : in.AimAlpha;
		step(burst || (shot && frame == 0));
		if (motion.Shown() != loaded)
		{
			loaded = motion.Shown();
			parts = model(loaded);
			left = MakeBodyModel(BodyPiece::LeftHand, Attire::Player, HoldOf(loaded, true).Shape);
			right = MakeBodyModel(BodyPiece::RightHand, Attire::Player, HoldOf(loaded, false).Shape);
			around = MakeMagazineHand(loaded, Attire::Player);
		}
		if (frame * (Across * Down - 1) >= drawn * frames)
		{
			const GunPose& pose = motion.Pose();
			Picture picture;
			Lens lens{Lerp(90.0, 65.0, AimPathAt(loaded, in.AimAlpha).Share) + kick.WidenDeg()};
			const ShapeFrame view = TurnedFrame({}, {controlPitch + kick.PitchDeg(), controlYaw + kick.YawDeg(), kick.RollDeg()});
			Lamp flash;
			const Vec3 muzzle = pose.Gun.Point({GetWeapon(loaded).MuzzleForwardCm, 0, 0});
			flash.At = muzzle + pose.Gun.X * 12.0;
			flash.Bright = in.Shots > 0 ? 1.0 : 0.0;
			Room(picture, lens, view, flash);
			for (int p = 0; p < GunPartCount; ++p)
			{
				if (pose.Seen[p])
				{
					Draw(picture, lens, parts.Parts[p], pose.Gun.Inside(pose.Parts[p]), flash);
				}
			}
			Draw(picture, lens, pose.Grip == LeftGrip::Magazine ? around : pose.Grip == LeftGrip::Open ? open : left, pose.Gun.Inside(pose.Left.At), flash, true);
			Draw(picture, lens, right, pose.Gun.Inside(HoldOf(loaded, false).At), flash, true);
			for (const FlyCase& c : cases)
			{
				Draw(picture, lens, brass, TurnedFrame(c.At, c.Spin * c.Age), flash);
			}
			if (in.Shots > 0)
			{
				const double power = Clamp(std::pow(.5 * GetWeapon(id).Round.MassKg * GetWeapon(id).Round.Projectiles * GetWeapon(id).Round.MuzzleVelocity * GetWeapon(id).Round.MuzzleVelocity / 1700.0, .4), .5, 1.4);
				Flame(picture, lens, muzzle + pose.Gun.X * 2.5, 17.0 * power, dice.Range(0, 6), 3 + dice.Index(3));
			}
			for (int y = 0; y < H; ++y)
			{
				for (int x = 0; x < W; ++x)
				{
					sheet[static_cast<size_t>((drawn / Across * H + y) * W * Across + drawn % Across * W + x)] = x == 0 || y == 0 ? Vec3{} : picture.Pixels[static_cast<size_t>(y * W + x)];
				}
			}
			++drawn;
		}
		for (int s = 0; s < in.Shots; ++s)
		{
			kick.Shot(id, GetWeapon(id).MuzzleRiseDeg() / Lerp(.85, 1.0, in.AimAlpha), 0.0, true, [&dice] { return dice.Unit(); });
		}
	}
	std::FILE* file = std::fopen(given[3], "wb");
	if (!file)
	{
		return 1;
	}
	std::fprintf(file, "P6\n%d %d\n255\n", W * Across, H * Down);
	for (const Vec3& p : sheet)
	{
		const auto byte = [](double v) { return static_cast<unsigned char>(255 * std::pow(Clamp(v / (1 + .25 * v) * 1.1, 0.0, 1.0), 1 / 2.2)); };
		const unsigned char rgb[3] = {byte(p.x), byte(p.y), byte(p.z)};
		std::fwrite(rgb, 1, 3, file);
	}
	std::fclose(file);
	return 0;
}
