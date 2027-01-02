// Films what the player sees while walking over stairs, through a door and over a low wall, before and after the work on the
// player's legs, side by side with the same buttons. The body is the one of Tests/PlayerStage.h, arms and gun those of arms_view.cpp.
//   Tools/preview/build.sh Tools/preview/walk_view.cpp walk_view -I Tests
//   walk_view OUT.mp4 [SCENE [STRIP.png EVERY]]      SCENE: up, down, door, wall
#define main arms_view_main
#include "arms_view.cpp"
#undef main

#include "PlayerStage.h"

namespace
{
struct Walker : Player
{
	PlayerLegs Body3;

	Walker(const WalkWorld& world, bool before, const Vec3& at, double yaw) : Player(WeaponId::M4A1)
	{
		Body3.World = &world;
		Body3.Before = before;
		Body3.Feet = At = at;
		Body3.Yaw = Yaw = yaw;
		Pitch = -4.0;
		LookedYaw = Yaw;
		LookedPitch = Pitch;
	}
	void Go(const WalkWish& wish, double dt)
	{
		// As fine as the game runs.
		for (int n = 0; n < 2; ++n)
		{
			WalkWish each = wish;
			each.Jump = wish.Jump && n == 0;
			Body3.Yaw = Yaw;
			Body3.Step(each, dt * 0.5);
		}
		At = Body3.Feet;
		Velocity = Body3.Velocity;
		Grounded = Body3.Grounded;
		Crouched = Body3.Crouched;
		Sprinting = wish.Sprint;
		Motion = Body3.Motion;
		Pose.AimPitchDeg = Pitch;
		Pose.Lean.Posture.Crouch = Body3.Posture;
		Vitals.Update(dt, 0.3);
		Wish hands;
		Look(hands, Vitals.GetFunction(), dt);
		Handle(hands, Vitals.GetFunction(), dt);
		// Legs are not in the picture, and the trunk is where the head is.
		GaitInput walk;
		walk.Position = At;
		walk.YawDeg = Yaw;
		walk.Velocity = Velocity;
		walk.Grounded = Grounded;
		walk.Hold = Grasp;
		walk.Stance = GunStance(Shown);
		walk.StrideCm = Motion.StrideLength;
		walk.StridePhase = Motion.StridePhase;
		const double floor = At.z;
		Stride.Update(Pose, walk, dt, [floor](double, double, double) { return GroundPoint{floor, {0, 0, 1}}; });
		Draw(dt);
	}
};

struct Way
{
	const char* Name;
	const char* Says;
	double Seconds;
	Vec3 At;
	double Yaw;
	std::function<WalkWish(double, const Vec3&, bool&)> Does; // the bool remembers that the button was pressed
};
}

int main(int argc, char** argv)
{
	if (argc < 2)
	{
		std::fprintf(stderr, "walk_view OUT.mp4 [SCENE [STRIP.png EVERY]]\n");
		return 1;
	}
	const std::string wanted = argc > 2 ? argv[2] : "", strip = argc > 3 ? argv[3] : "";
	const double every = argc > 4 ? std::atof(argv[4]) : 0.25;
	WalkWorld world;
	world.Boxes = Playground::Boxes();
	world.Boxes.push_back({{-900, 0, 0}, {-880, 145, 280}, .45}); // a wall with a door, 110 wide
	world.Boxes.push_back({{-900, 255, 0}, {-880, 420, 280}, .45});
	world.Boxes.push_back({{-900, 145, 215}, {-880, 255, 280}, .45});
	const auto runs = [](double from, bool sprint) { return [=](double t, const Vec3&, bool&) { WalkWish w; w.Ahead = t > from ? 1.0 : 0.0; w.Sprint = sprint; return w; }; };
	const std::vector<Way> ways = {
		{"up", "stairs up", 3.2, {80, -300, 0}, 0, runs(.3, false)},
		{"down", "stairs down", 3.2, {960, 300, Playground::Deck}, 180, runs(.3, false)},
		{"door", "running through a door, 18 cm off", 2.6, {-1500, 243, 0}, 0, runs(.3, true)},
		{"wall", "low wall, same button at the same place", 3.0, {-1250, -1000, 0}, 0, [](double t, const Vec3& at, bool& done) { WalkWish w; w.Ahead = t > .3 ? 1.0 : 0.0; w.Jump = !done && at.x > -825.0; done |= w.Jump; return w; }},
	};
	constexpr int Wide = 960, High = 720, Rate = 60;
	Preview::Film film(argv[1], Wide * 2, High, Rate);
	std::vector<Preview::Image> pictures;
	Preview::Stage left(Wide, High, 2), right(Wide, High, 2);
	Preview::Stage* stages[] = {&left, &right};
	int arms[2], guns[2];
	for (int i = 0; i < 2; ++i)
	{
		arms[i] = stages[i]->Person("PlayerArms");
		guns[i] = stages[i]->Gun(WeaponId::M4A1);
		for (const PlayBox& b : world.Boxes)
		{
			const double s = b.Shade;
			stages[i]->Box(b.Low, b.High, {s, s * .97, s * .92});
		}
		// Lines on the floor, or nobody sees that it goes past.
		for (int k = -9; k <= 9; ++k)
		{
			stages[i]->Box({k * 200.0 - 1, -Playground::Long, 0}, {k * 200.0 + 1, Playground::Long, .3}, {.34, .33, .31});
		}
		for (int k = -7; k <= 7; ++k)
		{
			stages[i]->Box({-Playground::Wide, k * 200.0 - 1, 0}, {Playground::Wide, k * 200.0 + 1, .3}, {.34, .33, .31});
		}
		stages[i]->Lamp({-.35, .55, .85});
	}
	for (const Way& way : ways)
	{
		if (!wanted.empty() && wanted != way.Name)
		{
			continue;
		}
		Walker who[] = {Walker(world, true, way.At, way.Yaw), Walker(world, false, way.At, way.Yaw)};
		bool done[] = {false, false};
		for (Walker& each : who) { for (int i = 0; i < 90; ++i) { each.Go({}, 1.0 / Rate); } }
		double next = 0.0;
		for (int frame = 0; frame < way.Seconds * Rate; ++frame)
		{
			const double t = static_cast<double>(frame) / Rate;
			Preview::Image both{Wide * 2, High, std::vector<uint8_t>(static_cast<size_t>(Wide * 2 * High * 3))};
			for (int i = 0; i < 2; ++i)
			{
				Walker& me = who[i];
				me.Go(way.Does(t, me.At, done[i]), 1.0 / Rate);
				Preview::Stage& stage = *stages[i];
				stage.Begin();
				Preview::Camera camera;
				camera.Eye = me.Eye.Origin;
				camera.At = me.Eye.Origin + me.Eye.X * 100.0;
				camera.FovDeg = me.Fov;
				camera.RollDeg = std::atan2(-me.Eye.Y.z, me.Eye.Z.z) * RadToDeg;
				stage.Look(camera);
				stage.DrawPerson(arms[i], me.Body, me.Bones);
				stage.DrawGun(guns[i], me.Gun, me.Handling.Pose());
				char speed[80];
				std::snprintf(speed, sizeof(speed), "%.1f m/s", std::hypot(me.Velocity.x, me.Velocity.y) / 100.0);
				stage.Write(16, 16, i == 0 ? "BEFORE" : "NOW", 3);
				stage.Write(16, 50, way.Says);
				stage.Write(16, 72, speed);
				stage.Write(16, High - 28, "preview, not the game");
				const Preview::Image& one = stage.End();
				for (int y = 0; y < High; ++y)
				{
					std::memcpy(&both.Rgb[static_cast<size_t>((y * Wide * 2 + i * Wide) * 3)], &one.Rgb[static_cast<size_t>(y * Wide * 3)], static_cast<size_t>(Wide * 3));
				}
			}
			film.Add(both);
			if (!strip.empty() && t >= next - 1e-9)
			{
				pictures.push_back(Preview::Smaller(both, 3));
				next += every;
			}
		}
	}
	if (!strip.empty())
	{
		Preview::SaveStrip(strip, pictures, 2);
	}
	return 0;
}
